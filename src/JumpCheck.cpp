/**
 * @file JumpCheck.cpp
 * @brief The checks of the ski jumping's second round (--sim --check --suite jumping): the hills and their resorts, the
 *        Nordic combined's venues, and a simulated coarse human on every hill - one who presses the button where the ring
 *        closes, 0.12 s off at the worst, holds the stick back for the V and leans against a tipping body with nothing but
 *        a full stick left or right, never a fine angle - who must land every hill on the beginner's and the normal
 *        difficulty without a fall and reach the field's mid, while one who does nothing does clearly worse.
 * @author Rene Weller
 */
#include "JumpAssist.h"

#include "Autopilot.h"
#include "Competition.h"
#include "Hill.h"
#include "Jumper.h"
#include "JumpVenue.h"
#include "MeshBuilder.h"
#include "Physics.h"
#include "Rng.h"
#include "SportRegistry.h"
#include "Wind.h"
#include "World.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief One simulated jump of the coarse human. */
struct CoarseS
{
    JumpReportS m_report;   ///< what the judges saw
};

/**
 * @brief A coarse human's jump: inputs only where the HUD shows the moment, no fine stick work.
 * @param[in] hill   the hill
 * @param[in] level  the difficulty
 * @param[in] seed   his luck (the wind, the track's unrest, how far off his timing is)
 * @param[in] idle   he presses nothing at all (the game's own help still does what it does for a beginner)
 * @return the jump
 */
CoarseS coarseJump( const Hill &hill, int level, unsigned seed, bool idle )
{
    const DifficultyS &diff = difficulty( level );
    SettingsS          settings;   // the options as they come: the help on the beginner's difficulty
    const JumpAssistS  assist = jumpAssist( settings, level );
    Rng                rng( seed * 2654435761u + 99u );
    Wind               wind;
    wind.reset( hill.spec(), seed * 131u + 7u, diff.m_windScale );
    Jumper j;
    j.reset( hill, diff, seed * 977u + 3u );
    j.start();
    // How far off the moments he is: up to 0.12 s either way (0.15 for his hands on the landing's ring).
    const float takeoffErr = rng.range( -0.12f, 0.12f );
    const float landErr = rng.range( -0.12f, 0.15f );
    const float vDelay = rng.range( 0.2f, 0.4f );
    const float reaction = rng.range( 0.16f, 0.28f );   // how long he takes to see the body tip and to answer
    bool        pressed = false, landed = false;
    float       seenTilt = 0.0f, stick = 0.0f;
    float       held[64] = {};   // the tilt seen a reaction time ago, one entry a frame
    int         head = 0;
    const float frame = 1.0f / 60.0f;
    for ( float t = 0.0f; j.phase() != PhaseE::STOPPED && t < 60.0f; t += frame )
    {
        JumpInputS in;
        if ( !idle )
        {
            if ( j.phase() == PhaseE::INRUN )
            {
                // The ring closes on the best moment before the edge; he presses where he sees it, a little off.
                if ( !pressed && j.timeToEdge() <= -TakeoffBestOffset - takeoffErr )
                {
                    in.m_action = true;
                    pressed = true;
                }
            }
            else if ( j.phase() == PhaseE::FLIGHT && !j.tookOff() )
            {
                if ( !pressed && j.phaseTime() >= takeoffErr + TakeoffBestOffset )
                {
                    in.m_action = true;
                    pressed = true;
                }
            }
            else if ( j.phase() == PhaseE::FLIGHT )
            {
                // The V: the stick pulled back and held until it is open (a hold, not an angle).
                if ( j.airTime() >= vDelay && j.vOpen() < 1.0f ) in.m_posture = 1.0f;
                // The body tipping: he sees it late and answers with the stick full over to the other side until it is
                // back, nothing in between.
                held[head] = j.tilt();
                head = ( head + 1 ) % 64;
                const int lag = std::clamp( static_cast<int>( reaction / frame ), 1, 60 );
                seenTilt = held[( head + 64 - lag ) % 64];
                // Three positions of the stick, no more: half over, full over, or let go.
                const float a = std::fabs( seenTilt );
                const float sign = seenTilt > 0.0f ? -1.0f : 1.0f;
                if ( a > 0.42f )
                    stick = sign;
                else if ( a > 0.17f )
                    stick = 0.5f * sign;
                else if ( a < 0.07f )
                    stick = 0.0f;
                in.m_balance = stick;
                // The telemark: where the ring closes.
                if ( !landed && j.airTime() > 0.6f && j.timeToImpact() <= LandIdeal + landErr )
                {
                    in.m_action = true;
                    landed = true;
                }
            }
        }
        in = assistedInput( in, j, assist );
        for ( int s = 0; s < 4; ++s )
        {
            JumpInputS sub = in;
            sub.m_action = in.m_action && s == 0;
            wind.update( PhysicsStep );
            j.step( sub, wind );
        }
    }
    return { j.report() };
}

/** @brief What a group of simulated jumps came to. */
struct TotalS
{
    int   m_n = 0;           ///< jumps
    int   m_falls = 0;       ///< ... that ended in a fall
    float m_metres = 0.0f;   ///< the distances added up (a fall counts as no distance)
    int   m_perfect = 0;     ///< take-offs that were perfect

    /** @return the mean distance */
    float mean() const { return m_n > 0 ? m_metres / static_cast<float>( m_n ) : 0.0f; }
};

/** @brief The computer field's distances on a hill at a difficulty: a competition's ten, as it jumps them. */
std::vector<float> fieldDistances( const Hill &hill, int level )
{
    Competition comp;
    comp.start( level, false, 5u, 1 );
    comp.jumpOthers( hill, level );
    std::vector<float> d;
    for ( const CompetitorS &c : comp.field() )
        if ( c.m_human < 0 ) d.push_back( c.m_fell[0] ? 0.0f : c.m_distance[0] );
    std::sort( d.begin(), d.end() );
    return d;
}

/**
 * @brief The inrun's faces as the culling sees them (inrunShape()): the deck, the grooves and the walls' tops wound
 *        to face up, the walls' inner faces into the track, their outer faces out, the slab's underside down. A face
 *        wound the other way vanishes with the back faces culled: the left groove of the new hills once did, as the
 *        right one mirrored without its winding turned round.
 * @param[in]  hill     the hill
 * @param[out] grooves  the grooves' faces found facing up, left and right
 * @return the faces wound the wrong way
 */
int inrunFacesWrong( const Hill &hill, int grooves[2] )
{
    MeshBuilder mb;
    inrunShape( mb, hill );
    const std::vector<float> &p = mb.positions();
    // The inrun every quarter metre, for the frame a face lies in (the slope's normal where it is).
    std::vector<InrunPointS> line;
    for ( float u = -12.0f; u <= hill.inrunLength(); u += 0.25f ) line.push_back( hill.inrunAt( u ) );
    int wrong = 0;
    grooves[0] = grooves[1] = 0;
    for ( size_t t = 0; t + 8 < p.size(); t += 9 )
    {
        const Vector3 a = { p[t], p[t + 1], p[t + 2] }, b = { p[t + 3], p[t + 4], p[t + 5] }, c = { p[t + 6], p[t + 7], p[t + 8] };
        const Vector3 cross = Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) );
        if ( Vector3Length( cross ) < 1e-8f ) continue;
        const Vector3      n = Vector3Normalize( cross );
        const Vector3      m = Vector3Scale( Vector3Add( Vector3Add( a, b ), c ), 1.0f / 3.0f );
        const InrunPointS *q = &line.front();
        for ( const InrunPointS &l : line )
            if ( std::fabs( l.m_pos.x - m.x ) < std::fabs( q->m_pos.x - m.x ) ) q = &l;
        const Vector3 up = { std::sin( q->m_angle ), std::cos( q->m_angle ), 0.0f };
        const float   height = ( m.x - q->m_pos.x ) * up.x + ( m.y - q->m_pos.y ) * up.y;
        const float   facing = Vector3DotProduct( n, up );
        if ( std::fabs( facing ) > 0.9f )
        {
            // Lying flat: up on the deck and above it, down under the slab.
            const bool below = height < -0.3f;
            if ( below ? facing > 0.0f : facing < 0.0f ) ++wrong;
            const float z = std::fabs( m.z );
            if ( !below && facing > 0.0f && height > 0.005f && height < 0.02f && z > 0.04f && z < 0.18f ) ++grooves[m.z > 0.0f ? 1 : 0];
        }
        else if ( std::fabs( n.z ) > 0.9f )
        {
            // Standing: a wall's inner face looks into the track, its outer face away from it.
            const bool inner = std::fabs( m.z ) < InrunDeckHalf + 0.1f;
            if ( ( inner ? -1.0f : 1.0f ) * n.z * m.z <= 0.0f ) ++wrong;
        }
    }
    return wrong;
}

}   // namespace

void checkJumpControls( VerdictS &v )
{
    static const char *const Names[3] = { "beginner", "normal", "pro" };
    const std::vector<HillSpecS> &hills = hillSpecs();
    const int                     n = static_cast<int>( hills.size() );
    std::printf( "\nJump hills and venues: %d hills\n", n );
    v.fail( n < 12, "fewer than 12 hills", static_cast<float>( n ) );
    std::set<std::string> names;
    int                   resorts = 0, flying = 0, night = 0, water = 0, forest = 0;
    for ( int i = 0; i < n; ++i )
    {
        const HillSpecS &h = hills[i];
        v.fail( !names.insert( h.m_name ).second, h.m_name + ": the hill's name is not unique", static_cast<float>( i ) );
        const ResortS *r = hillResort( h );
        v.fail( !h.m_resort.empty() && !r, h.m_name + ": the resort's key is unknown", static_cast<float>( i ) );
        v.fail( hillResortColumn( i ).empty(), h.m_name + ": no resort for the place chooser", static_cast<float>( i ) );
        resorts += r ? 1 : 0;
        flying += h.m_k >= 185.0f ? 1 : 0;
        night += r && h.m_light == LightE::NIGHT ? 1 : 0;
        water += r && h.m_water != WaterE::NONE ? 1 : 0;
        forest += r && h.m_treeDensity >= 0.9f ? 1 : 0;
        // The inrun's faces wound for the culling, both grooves there.
        Hill hill;
        hill.build( h );
        int       grooves[2];
        const int wrong = inrunFacesWrong( hill, grooves );
        v.fail( wrong > 0, h.m_name + ": inrun faces wound the wrong way (they vanish with the back faces culled)", static_cast<float>( wrong ) );
        v.fail( grooves[0] == 0 || grooves[1] == 0, h.m_name + ": an inrun groove is missing or faces down",
                static_cast<float>( std::min( grooves[0], grooves[1] ) ) );
        if ( i == 0 || wrong > 0 ) std::printf( "  %s: inrun grooves %d / %d faces up, %d faces wound wrong\n", h.m_name.c_str(), grooves[0], grooves[1], wrong );
    }
    std::printf( "  %d in a resort of the pool, %d flying hills, %d night hills in a resort, %d over water, %d forest hills\n", resorts, flying, night, water,
                 forest );
    v.fail( resorts < 8, "too few hills in resorts", static_cast<float>( resorts ) );
    v.fail( flying < 5, "fewer than five flying hills", static_cast<float>( flying ) );
    v.fail( night < 1, "no floodlit hill in a resort", static_cast<float>( night ) );
    v.fail( water < 2, "fewer than two hills above water", static_cast<float>( water ) );
    v.fail( forest < 1, "no forest hill", static_cast<float>( forest ) );

    // The Nordic combined: a venue for every hill, the loop in the hill's resort, a race that can be run.
    const int nordic = nordicVenueCount();
    std::printf( "\nNordic combined venues: %d\n", nordic );
    v.fail( nordic < 12, "the Nordic combined has fewer than 12 venues", static_cast<float>( nordic ) );
    int nordicResorts = 0;
    for ( int i = 0; i < nordic; ++i )
    {
        const BiathlonVenueS venue = nordicVenue( i );
        nordicResorts += venue.m_resort ? 1 : 0;
        const bool same = ( venue.m_resort ? std::string( venue.m_resort ) : std::string() ) == hills[i].m_resort;
        v.fail( !same, hills[i].m_name + ": the loop is not in the hill's resort", static_cast<float>( i ) );
        const BiathlonRunS run = Biathlon::simulate( 0, true, true, &venue );
        std::printf( "  %-14s %-18s lap %.0f m, climb %.0f m, %.0f s\n", venue.m_name, venue.m_resort ? venue.m_resort : "classic", run.m_lap, run.m_climb,
                     run.m_time );
        v.fail( !run.m_finished || run.m_time < 200.0f || run.m_time > 900.0f, hills[i].m_name + ": the Nordic combined's race time (s)", run.m_time );
        v.fail( run.m_maxGrade > 0.22f, hills[i].m_name + ": the loop has a wall in it (grade)", run.m_maxGrade );
        v.fail( run.m_snowAbove > 0.0f, hills[i].m_name + ": the snow rises above the track (m)", run.m_snowAbove );
        v.fail( run.m_minRadius < 12.0f, hills[i].m_name + ": a bend of the loop is too tight (m)", run.m_minRadius );
        v.fail( run.m_crossing < 1.5f, hills[i].m_name + ": the loop runs through the banners (m)", run.m_crossing );
    }
    v.fail( nordicResorts < 8, "too few Nordic combined loops in resorts", static_cast<float>( nordicResorts ) );

    // The Nordic combined's records: a hill's own; an old one of a biathlon loop (until 0.3.0) on the eight old hills,
    // the better of the two; not on the newer hills; a record of one hill not on another.
    {
        SettingsS s;
        s.record( "nordic", "Hochmoor" ).m_time = 400.0f;
        s.record( "nordic", "Gamsalm" ).m_time = 420.0f;
        s.record( "nordic", hills[1].m_name ).m_time = 390.0f;
        s.record( "nordic", hills[2].m_name ).m_time = 410.0f;
        s.record( "nordic", hills[9].m_name ).m_time = 380.0f;
        const float b0 = nordicBest( s, 0 ), b1 = nordicBest( s, 1 ), b2 = nordicBest( s, 2 ), b9 = nordicBest( s, 9 ), b10 = nordicBest( s, 10 );
        std::printf( "  Nordic records: old hill %.0f, own better %.0f, own worse %.0f, new hill %.0f, new hill without %.0f\n", b0, b1, b2, b9, b10 );
        v.fail( b0 != 400.0f || b1 != 390.0f || b2 != 400.0f || b9 != 380.0f || b10 != 0.0f, "the Nordic combined's old records are not shown", b0 );
    }

    // The coarse human on the cross-country loops: a push on the beat, 0.12 s off at the worst, left and right in turn, no
    // tuck. On the beginner's and the normal difficulty he finishes every loop, mid-field (the field runs 6 to 16 % slower
    // than its reference on the beginner's, 2 to 9 % on the normal), and a skier who does nothing does not move.
    for ( int level = 0; level < 2; ++level )
    {
        float worst = 0.0f, best = 9.0f, sum = 0.0f, beat = 0.0f, sour = 0.0f;
        int   runs = 0, strokes = 0, onBeat = 0, unfinished = 0, idleMoved = 0;
        for ( int i = 0; i < nordic; ++i )
        {
            const BiathlonVenueS venue = nordicVenue( i );
            const float          ref = Biathlon::nordicReference( venue, level );
            for ( int k = 0; k < 3; ++k )
            {
                BiathlonHumanS h;
                h.m_difficulty = level;
                h.m_seed = static_cast<unsigned>( 7 + 13 * k + 101 * level + 5 * i );
                h.m_assist = level == 0;
                const BiathlonRunS r = Biathlon::simulateHuman( venue, h );
                unfinished += r.m_finished ? 0 : 1;
                ++runs;
                strokes += r.m_strokes;
                onBeat += r.m_onBeat;
                sour += r.m_sourTime;
                if ( r.m_finished )
                {
                    const float q = r.m_time / std::max( ref, 1.0f );
                    sum += q;
                    worst = std::max( worst, q );
                    best = std::min( best, q );
                }
            }
            BiathlonHumanS idle;
            idle.m_difficulty = level;
            idle.m_idle = true;
            idleMoved += Biathlon::simulateHuman( venue, idle ).m_finished ? 1 : 0;
        }
        const int   done = runs - unfinished;
        const float mean = done > 0 ? sum / static_cast<float>( done ) : 0.0f;
        std::printf( "cross-country, coarse human, %s: %d of %d loops finished, %.1f%% of the computer's time (%.1f%% to %.1f%%), %d%% of the pushes on the beat, "
                     "%.1f s gone sour a race; doing nothing: %d finish\n",
                     Names[level], done, runs, mean * 100.0f, best * 100.0f, worst * 100.0f, 100 * onBeat / std::max( strokes, 1 ),
                     sour / static_cast<float>( std::max( runs, 1 ) ), idleMoved );
        (void)beat;
        const std::string tag = std::string( "cross-country: a coarse human on " ) + Names[level] + " ";
        v.fail( unfinished > 0, tag + "does not finish every loop", static_cast<float>( unfinished ) );
        const float lo = level == 0 ? 1.06f : 1.018f, hi = level == 0 ? 1.16f : 1.09f;
        v.fail( mean < lo || mean > hi, tag + "is not mid-field (his share of the field's reference time)", mean );
        v.fail( sour / static_cast<float>( std::max( runs, 1 ) ) > 15.0f, tag + "goes sour for long (s a race)", sour );
        v.fail( idleMoved > 0, tag + ": doing nothing gets round the loop", static_cast<float>( idleMoved ) );
    }

    // The coarse human on every hill.
    constexpr int Seeds = 8;
    for ( int level = 0; level < 2; ++level )
    {
        TotalS all, idleAll;
        int    underField = 0;
        for ( int i = 0; i < n; ++i )
        {
            Hill hill;
            hill.build( hills[i] );
            TotalS total, idle;
            for ( int k = 0; k < Seeds + 1; ++k )
            {
                const bool   doNothing = k == Seeds;
                const CoarseS c = coarseJump( hill, level, static_cast<unsigned>( 31 + 17 * k + 101 * level + 7 * i ), doNothing );
                TotalS      &t = doNothing ? idle : total;
                ++t.m_n;
                t.m_falls += c.m_report.m_landing == LandingE::FALL ? 1 : 0;
                t.m_metres += c.m_report.m_landing == LandingE::FALL ? 0.0f : c.m_report.m_distance;
                t.m_perfect += c.m_report.m_takeoff == TakeoffE::PERFECT ? 1 : 0;
            }
            // Doing nothing: a few seeds more, it is a single jump that says little.
            for ( int k = 1; k < 4; ++k )
            {
                const CoarseS c = coarseJump( hill, level, static_cast<unsigned>( 500 + k + 13 * i ), true );
                ++idle.m_n;
                idle.m_falls += c.m_report.m_landing == LandingE::FALL ? 1 : 0;
                idle.m_metres += c.m_report.m_landing == LandingE::FALL ? 0.0f : c.m_report.m_distance;
            }
            const std::vector<float> field = fieldDistances( hill, level );
            const float              median = field.empty() ? 0.0f : field[field.size() / 2], low = field.empty() ? 0.0f : field[field.size() / 4];
            const float              share = 100.0f * total.mean() / std::max( hills[i].m_hs, 1.0f );
            std::printf( "%-13s %-8s coarse human: %d falls in %d, mean %5.1f m (%3.0f%% of HS, field: low quartile %5.1f, median %5.1f), doing nothing %5.1f m, %d falls\n",
                         hills[i].m_name.c_str(), Names[level], total.m_falls, total.m_n, total.mean(), share, low, median, idle.mean(), idle.m_falls );
            const std::string tag = hills[i].m_name + " (" + Names[level] + "): ";
            v.fail( total.m_falls > 0, tag + "a coarse human falls", static_cast<float>( total.m_falls ) );
            // On normal he is in the field, not behind it: within a few metres of its low quartile or past it, and never short
            // of seven tenths of the hill size.
            if ( level == 1 )
            {
                v.fail( total.mean() < low - 0.08f * hills[i].m_hs, tag + "the coarse human is behind the field's low quartile (m)", total.mean() );
                v.fail( total.mean() < 0.70f * hills[i].m_hs, tag + "the coarse human is short of seven tenths of the hill size (m)", total.mean() );
                underField += total.mean() < median ? 1 : 0;
            }
            // Doing nothing does clearly worse: it falls, or is much shorter.
            v.fail( !( idle.m_falls > 0 || idle.mean() < 0.85f * total.mean() ), tag + "doing nothing does as well as playing (m)", idle.mean() );
            all.m_n += total.m_n;
            all.m_falls += total.m_falls;
            all.m_metres += total.m_metres;
            all.m_perfect += total.m_perfect;
            idleAll.m_n += idle.m_n;
            idleAll.m_metres += idle.m_metres;
            idleAll.m_falls += idle.m_falls;
        }
        std::printf( "all hills, %s: coarse human %d falls in %d jumps, %.0f%% of the take-offs perfect, mean %.1f m; doing nothing %.1f m\n", Names[level],
                     all.m_falls, all.m_n, 100.0f * static_cast<float>( all.m_perfect ) / static_cast<float>( std::max( all.m_n, 1 ) ), all.mean(),
                     idleAll.mean() );
        (void)underField;
    }
}

}   // namespace coldgold
