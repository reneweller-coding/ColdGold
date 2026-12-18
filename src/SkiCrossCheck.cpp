/**
 * @file SkiCrossCheck.cpp
 * @brief The ski cross checks without a window (--sim --check --suite skicross): every course's length, height and
 *        heat times on every difficulty, every heat ending with four placed racers and nobody stuck, the bracket of a
 *        whole competition, and that the skills pay: the start's rhythm, pumping, the pre-jump, the slipstream.
 * @author Rene Weller
 */
#include "SkiCross.h"

#include "Cue.h"
#include "Rng.h"
#include "SkiCrossCup.h"
#include "SkiCrossRacer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace coldgold
{

namespace
{

bool g_board = false;   ///< the checks race snowboarders (crossCourseChecks() for snowboard cross)

/**
 * @brief Races a heat of the cup with the computer on every racer.
 * @param[in]  course  the course
 * @param[in]  cup     the competition
 * @param[in]  h       the heat
 * @param[in]  seed    randomness
 * @param[out] heat    the raced heat
 */
int raceCupHeat( const SxCourse &course, const SxCup &cup, const SxHeatS &h, unsigned seed, SxHeat &heat )
{
    std::vector<SxRacerS> racers( 4 );
    for ( int k = 0; k < 4; ++k )
    {
        racers[k].m_entry = h.m_entries[k];
        racers[k].m_bib = k;
        racers[k].m_skill = cup.field()[h.m_entries[k]].m_skill;
    }
    heat.setBoard( g_board );
    heat.start( &course, racers, seed );
    // Overtakes: the order on the course every half second, after the start's scramble.
    int              passes = 0;
    std::vector<int> last;
    float            next = heat.goTime() + 12.0f;
    while ( !heat.over() && heat.clock() < 240.0f )
    {
        heat.step( nullptr, true );
        if ( heat.clock() < next ) continue;
        next += 0.5f;
        std::vector<int> now = heat.order();
        if ( !last.empty() )
            for ( int k = 0; k < 4; ++k )
                if ( now[k] != last[k] && heat.racers()[now[k]].m_finish < 0.0f ) ++passes;
        last = now;
    }
    return passes / 2;
}

/**
 * @brief One racer alone down the course, the computer's lines, with a skill switched off.
 * @param[in] course  the course
 * @param[in] what    0 all on, 1 no pumping, 2 pumping the wrong way, 3 no pre-jump, 4 no start beats
 * @param[out] topSpeed  fastest (m/s)
 * @param[out] crashes   how often it fell
 * @return its time (s)
 */
float soloRun( const SxCourse &course, int what, float &topSpeed, int &crashes )
{
    std::vector<SxRacerS> racers( 1 );
    racers[0].m_skill = 1.0f;
    racers[0].m_human = 0;
    SxHeat heat;
    heat.setBoard( g_board );
    heat.start( &course, racers, 5u );
    SxRacerS &r = heat.racers()[0];
    r.m_brain.m_mistake = 0.0f;
    r.m_brain.m_sigma = 0.0f;
    for ( int b = SxGoBeat; b <= SxLastBeat; ++b ) r.m_brain.m_beatAt[b] = heat.beatTime( b );
    for ( float &p : r.m_brain.m_preAt ) p = what == 3 ? -1.0f : 0.2f;
    r.m_brain.m_pumpSkill = 1.0f;
    while ( !heat.over() && heat.clock() < 200.0f )
    {
        SxControlS c = heat.think( 0 );
        c.m_autoLine = false;   // (the computer's own controls: no autopilot over them)
        if ( what == 4 && heat.clock() < heat.beatTime( SxLastBeat ) + 0.3f ) c.m_press = false;
        if ( course.rollerStretch( r.m_s ) >= 0 )
        {
            if ( what == 1 ) c.m_hold = false;
            if ( what == 2 ) c.m_hold = course.waveSlope( r.m_s ) > 0.02f;
        }
        const bool wasAir = r.m_air;
        heat.step( &c, false );
        crashes += ( r.m_events & SX_CRASH ) != 0;
        // SXTRACE=n: what the n-th of the runs does (the flights, the walls, the brakes), to tune the courses.
        static const char *trace = std::getenv( "SXTRACE" );
        if ( trace && std::atoi( trace ) == what + 1 )
        {
            if ( wasAir && !r.m_air )
                std::printf( "    %6.1f m  flight %4.1f m from %.1f, into %.1f m/s, now %.1f km/h\n", r.m_s, r.m_flight,
                             r.m_takeoffS, r.m_into, r.m_v * 3.6f );
            if ( !wasAir && r.m_air )
                std::printf( "    %6.1f m  takeoff vh %.1f vy %.2f (%s), ground %.2f, y %.2f\n", r.m_s, r.m_vh, r.m_vy,
                             ( r.m_events & SX_PREJUMP ) ? "pre-jumped" : "", course.ground( r.m_s, r.m_u ), r.m_y );
            if ( r.m_events & ( SX_WALL | SX_HARD | SX_CRASH ) )
                std::printf( "    %6.1f m  event %x\n", r.m_s, r.m_events );
            static float last = 0.0f;
            if ( heat.clock() - last > 2.0f || heat.clock() < last )
            {
                last = heat.clock();
                std::printf( "    t %5.1f  s %6.1f  u %5.1f  %5.1f km/h  zone %d  brake %.2f  tuck %.2f  limit %.1f\n",
                             heat.raceTime(), r.m_s, r.m_u, r.m_v * 3.6f, static_cast<int>( course.zone( r.m_s ) ),
                             c.m_brake, c.m_tuck, heat.turnSpeed( 0 ) * 3.6f );
            }
        }
        r.m_events = 0;
    }
    topSpeed = r.m_topSpeed;
    return r.m_finish;
}

/**
 * @brief The start drill's try with a player: every beat pressed the given time after its moment, or never.
 * @param[in] course  the course
 * @param[in] late    seconds after each beat (a press); below -1: no press at all
 * @return the drill's judgement
 */
DrillTryS startDrillTry( const SxCourse &course, float late )
{
    std::vector<SxRacerS> racers( 4 );
    for ( int k = 0; k < 4; ++k )
    {
        racers[k].m_bib = k;
        racers[k].m_skill = 0.7f;
    }
    racers[1].m_human = 0;
    SxHeat heat;
    heat.setBoard( g_board );
    heat.start( &course, racers, 17u );
    int next = SxGoBeat;
    while ( heat.raceTime() < SxBeat * ( SxLastBeat - SxGoBeat ) + 0.45f )
    {
        SxControlS c[4];
        if ( late > -1.0f && next <= SxLastBeat && heat.clock() >= heat.beatTime( next ) + late )
        {
            c[1].m_press = true;
            ++next;
        }
        heat.step( c, false );
    }
    return judgeStartDrill( heat.racers()[1] );
}

/**
 * @brief How deep two racers' bodies are inside each other: their axes (along the heading) closer than 0.60 m, where
 *        the contact keeps 0.72 (the slack is for a pack of four shoved together).
 * @param[in] a  a racer
 * @param[in] b  another
 * @return the depth (m; 0 apart, or not on the snow together)
 */
float bodyOverlap( const SxRacerS &a, const SxRacerS &b )
{
    if ( a.m_state != SxStateE::RACE || b.m_state != SxStateE::RACE || std::fabs( a.m_y - b.m_y ) > 0.9f ) return 0.0f;
    return std::max( 0.0f, 0.60f - sxBodyDistance( a, b ) );
}

/** @brief What one simulated human heat came to. */
struct HumanRunS
{
    int   m_place = 4;          ///< the human's place in the heat (1 .. 4)
    float m_time = 0.0f;        ///< his time (s; 0 not over the line)
    bool  m_finished = false;   ///< over the line
    int   m_crashes = 0;        ///< falls
    int   m_taps = 0;           ///< taps made
    int   m_good = 0;           ///< ... perfect or good
};

/**
 * @brief A coarse human in a heat with three computer racers: he presses the action button only where a ring is shown,
 *        a tenth of a second or so early or late (up to 0.13 s either way), never works the stick, and leaves a few of
 *        the overtaking rings alone. With the helps (the beginner's difficulty) he taps the start's gate only.
 * @param[in] course      the course
 * @param[in] difficulty  0 beginner (the helps on), 1 normal, 2 pro
 * @param[in] seed        the heat's randomness
 * @param[in] lazy        he does nothing at all
 * @return what came of it
 */
HumanRunS coarseHeat( const SxCourse &course, int difficulty, unsigned seed, bool lazy )
{
    SxCup cup;
    cup.start( 1, false, difficulty, seed * 17u + 3u );
    const SxHeatS &h = cup.heat( 0, 1 + static_cast<int>( seed % 6u ) );
    const int      me = static_cast<int>( seed % 4u );
    std::vector<SxRacerS> racers( 4 );
    for ( int k = 0; k < 4; ++k )
    {
        racers[k].m_entry = h.m_entries[k];
        racers[k].m_bib = k;
        racers[k].m_skill = cup.field()[h.m_entries[k]].m_skill;
    }
    racers[me].m_human = 0;
    racers[me].m_skill = 0.95f;
    SxHeat heat;
    heat.setBoard( g_board );
    heat.setDifficulty( difficulty );
    heat.start( &course, racers, seed * 31u + 7u );
    Rng        rng( seed * 977u + 5u );
    HumanRunS  out;
    const bool help = difficulty == 0;
    int        lastKind = -1;
    float      lastUntil = 0.0f, err = 0.0f;
    bool       done = true;
    unsigned   seq = 0;
    SxControlS others[4];   // (the computer's racers ignore theirs)
    while ( !heat.over() && heat.clock() < 240.0f )
    {
        SxControlS c;
        c.m_helpStart = c.m_helpPump = c.m_helpJump = c.m_helpPass = c.m_helpLunge = help;
        if ( !lazy )
        {
            const SxHeat::CueInfoS cu = heat.cue( me );
            const int              kind = static_cast<int>( cu.m_kind );
            const SxRacerS        &r = heat.racers()[me];
            const bool             automatic = help && cu.m_kind != SxTapE::START;
            const bool             afterGo = cu.m_kind == SxTapE::START && help && r.m_nextBeat > SxGoBeat;
            if ( cu.m_kind != SxTapE::NONE && !automatic && !afterGo )
            {
                if ( kind != lastKind || cu.m_until > lastUntil + 0.15f )
                {
                    err = rng.range( -0.13f, 0.13f );
                    done = cu.m_kind == SxTapE::PASS && rng.uniform() < 0.4f;   // some passes are left alone
                }
                lastKind = kind;
                lastUntil = cu.m_until;
                if ( !done && cu.m_until < cu.m_lead && cu.m_until <= err )
                {
                    c.m_press = true;
                    done = true;
                }
            }
            else
                lastKind = -1;
        }
        std::vector<SxControlS> all( 4, SxControlS{} );
        all[static_cast<size_t>( me )] = c;
        heat.step( all.data(), false );
        for ( int k = 0; k < 4; ++k )
        {
            SxRacerS &r = heat.racers()[k];
            if ( k == me )
            {
                out.m_crashes += ( r.m_events & SX_CRASH ) != 0;
                if ( r.m_tapSeq != seq )
                {
                    seq = r.m_tapSeq;
                    ++out.m_taps;
                    out.m_good += std::fabs( r.m_tapUntil ) <= cueWindow( difficulty ).m_good;
                }
            }
            r.m_events = 0;
        }
    }
    const std::vector<int> order = heat.order();
    out.m_place = static_cast<int>( std::find( order.begin(), order.end(), me ) - order.begin() ) + 1;
    out.m_time = std::max( heat.racers()[static_cast<size_t>( me )].m_finish, 0.0f );
    out.m_finished = out.m_time > 0.0f;
    return out;
}

/**
 * @brief The coarse human on every course.
 * @param[in]     specs  the courses
 * @param[in,out] v      the verdict
 */
void coarseChecks( const std::vector<SxCourseSpecS> &specs, VerdictS &v )
{
    std::printf( "\n=== %s: a coarse human (rings only, +-0.13 s, no stick) ===\n", g_board ? "Snowboard cross" : "Ski cross" );
    static const char *names3[3] = { "beginner", "normal", "pro" };
    for ( const SxCourseSpecS &spec : specs )
    {
        SxCourse course;
        course.build( spec );
        for ( int d = 0; d < 2; ++d )
        {
            float  placeSum = 0.0f, timeSum = 0.0f, lazyPlace = 0.0f, lazyTime = 0.0f;
            int    finished = 0, crashes = 0, taps = 0, good = 0, runs = 0, lazyFinished = 0;
            for ( unsigned seed = 1; seed <= 8; ++seed )
            {
                const HumanRunS a = coarseHeat( course, d, seed, false ), z = coarseHeat( course, d, seed, true );
                ++runs;
                placeSum += static_cast<float>( a.m_place );
                finished += a.m_finished;
                timeSum += a.m_time;
                crashes += a.m_crashes;
                taps += a.m_taps;
                good += a.m_good;
                lazyPlace += static_cast<float>( z.m_place );
                lazyTime += z.m_time;
                lazyFinished += z.m_finished;
            }
            const float place = placeSum / runs, lPlace = lazyPlace / runs;
            const float time = finished ? timeSum / finished : 0.0f, lTime = lazyFinished ? lazyTime / lazyFinished : 0.0f;
            std::printf( "%-16s %-8s: place %.2f, %.1f s, %d of %d over the line, %d falls, taps %d (%d on the beat) | doing "
                         "nothing: place %.2f, %.1f s\n",
                         spec.m_name, names3[d], place, time, finished, runs, crashes, taps, good, lPlace, lTime );
            const std::string tag = std::string( spec.m_name ) + ": a coarse human on " + names3[d] + " ";
            v.fail( finished != runs, tag + "does not finish every heat", static_cast<float>( finished ) );
            v.fail( crashes > runs, tag + "falls too often", static_cast<float>( crashes ) );
            if ( d == 1 ) v.fail( place < 1.6f || place > 3.6f, tag + "is not in the middle of the field", place );
            // Doing nothing must do clearly worse (on the beginner's difficulty the helps carry him most of the way:
            // there it must not be better).
            if ( d == 0 )
                v.fail( lTime < time - 1.2f, tag + "does better doing nothing (s)", lTime - time );
            else
                v.fail( lPlace < place + 0.25f && lTime < time + 0.8f, tag + "does as well doing nothing", lPlace - place );
        }
    }
}

/**
 * @brief Every course: its length and height, heats on every difficulty (times, flights, crashes, overtakes, nobody
 *        inside another or stuck), a shoved pack, and that every skill pays alone on the course.
 * @param[in]     specs  the courses
 * @param[in,out] v      the verdict
 */
void courseChecks( const std::vector<SxCourseSpecS> &specs, VerdictS &v )
{
    // (Snowboarders are a little slower than skiers on the same course: their heats may take a few seconds longer, their
    // flights are a little shorter.)
    const float slowest = g_board ? 92.0f : 84.0f;
    for ( size_t ci = 0; ci < specs.size(); ++ci )
    {
        SxCourse course;
        course.build( specs[ci] );
        const std::string name = specs[ci].m_name;
        int               big = 0;
        for ( const SxLipS &l : course.lips() ) big += l.m_big;
        std::printf( "%-14s %6.0f m  %5.0f m down  %zu lips (%d big)  %zu roller stretches\n", name.c_str(),
                     course.finish(), course.drop(), course.lips().size(), big, course.rollerSpans().size() );
        if ( const char *prof = std::getenv( "SXPROFILE" ) )
        {
            // SXPROFILE=from: the ground every metre from there on (the jumps' shapes).
            const float from = static_cast<float>( std::atof( prof ) );
            for ( float s = from; s < from + 50.0f; s += 1.0f )
                std::printf( "    %6.1f  y %8.2f  slope %6.1f deg  zone %d\n", s, course.ground( s, 0.0f ),
                             std::atan( -course.slopeS( s, 0.0f ) ) * RadToDeg, static_cast<int>( course.zone( s ) ) );
        }
        v.fail( course.finish() < 950.0f || course.finish() > 1300.0f, name + ": length out of range (m)",
                course.finish() );
        v.fail( course.drop() < 170.0f || course.drop() > 260.0f, name + ": height out of range (m)", course.drop() );
        for ( int d = 0; d < 3; ++d )
        {
            float sum = 0.0f, lo = 1e9f, hi = 0.0f, top = 0.0f, longest = 0.0f, hardest = 0.0f, still = 0.0f, inside = 0.0f;
            int   crashes = 0, landCrashes = 0, bumps = 0, heats = 0, changes = 0;
            for ( unsigned seed = 1; seed <= 6; ++seed )
            {
                SxCup cup;
                cup.start( 1, seed % 2 == 0, d, seed * 31u + ci );
                SxHeat heat;
                changes += raceCupHeat( course, cup, cup.heat( 0, static_cast<int>( seed ) % 8 ), seed * 7u + d, heat );
                const std::vector<int> order = heat.order();
                const SxRacerS        &win = heat.racers()[order[0]];
                ++heats;
                sum += win.m_finish;
                lo = std::min( lo, win.m_finish );
                hi = std::max( hi, win.m_finish );
                int placed = 0;
                for ( const SxRacerS &r : heat.racers() )
                {
                    placed += r.m_finish > 0.0f;
                    top = std::max( top, r.m_topSpeed );
                    bumps += r.m_bumps;
                    still = std::max( still, r.m_still );
                }
                v.fail( placed != 4, name + ": a heat ends without four racers over the line",
                        static_cast<float>( placed ) );
                v.fail( order.size() != 4, name + ": a heat without four places", static_cast<float>( order.size() ) );
            }
            // Flights and crashes from a few more heats of the course.
            for ( unsigned seed = 1; seed <= 4; ++seed )
            {
                SxCup cup;
                cup.start( 1, false, d, seed * 101u + ci );
                std::vector<SxRacerS> racers( 4 );
                for ( int k = 0; k < 4; ++k )
                {
                    racers[k].m_bib = k;
                    racers[k].m_skill = cup.field()[k * 7].m_skill;
                }
                SxHeat heat;
                heat.setBoard( g_board );
                heat.start( &course, racers, seed );
                float wasAir[4] = {};
                while ( !heat.over() && heat.clock() < 240.0f )
                {
                    heat.step( nullptr, true );
                    for ( int k = 0; k < 4; ++k )
                        for ( int j = k + 1; j < 4; ++j ) inside = std::max( inside, bodyOverlap( heat.racers()[k], heat.racers()[j] ) );
                    for ( int k = 0; k < 4; ++k )
                    {
                        SxRacerS &r = heat.racers()[k];
                        if ( r.m_events & SX_CRASH ) ++crashes;
                        if ( ( r.m_events & SX_CRASH ) && ( r.m_events & SX_LAND ) ) ++landCrashes;
                        if ( wasAir[k] > 0.0f && !r.m_air )
                        {
                            if ( std::getenv( "SXTRACE" ) && r.m_flight > 40.0f )
                                std::printf( "    a %.1f m flight from %.1f (%.1f km/h, into %.1f)\n", r.m_flight,
                                             r.m_takeoffS, r.m_v * 3.6f, r.m_into );
                            longest = std::max( longest, r.m_flight );
                            hardest = std::max( hardest, r.m_into );
                        }
                        wasAir[k] = r.m_air ? 1.0f : 0.0f;
                        r.m_events = 0;
                    }
                }
            }
            const float mean = sum / std::max( heats, 1 );
            std::printf(
                "  difficulty %d: winner %5.1f s (%5.1f .. %5.1f)  top %5.1f km/h  longest flight %4.1f m  hardest landing %4.1f m/s  "
                "crashes %d in 16 runs (%d landing)  contacts %d  stuck %.1f s  overtakes %d  deepest body overlap %.3f m\n",
                d, mean, lo, hi, top * 3.6f, longest, hardest, crashes, landCrashes, bumps, still, changes, inside );
            v.fail( inside > 0.02f, name + ": racers' bodies pass through each other (m)", inside );
            v.fail( lo < 58.0f || hi > slowest, name + ": heat time out of range (s)", lo < 58.0f ? lo : hi );
            v.fail( still > 6.0f, name + ": a racer got stuck (s)", still );
            v.fail( longest < ( g_board ? 15.0f : 18.0f ), name + ": the big jumps fly too short (m)", longest );
            v.fail( crashes > 6, name + ": too many crashes", static_cast<float>( crashes ) );
            v.fail( changes < 3, name + ": the computer racers hardly overtake", static_cast<float>( changes ) );
        }
        // A tight pack: for a few seconds the four are shoved onto one line, a hand's width apart across and a body's length
        // along, every step; afterwards no two are inside each other.
        {
            SxCup cup;
            cup.start( 1, false, 1, 5u + static_cast<unsigned>( ci ) );
            std::vector<SxRacerS> racers( 4 );
            for ( int k = 0; k < 4; ++k )
            {
                racers[k].m_bib = k;
                racers[k].m_skill = cup.field()[k * 7].m_skill;
            }
            SxHeat heat;
            heat.setBoard( g_board );
            heat.start( &course, racers, 3u );
            float squeezed = 0.0f;
            int   bumpsSeen = 0;
            while ( !heat.over() && heat.clock() < heat.goTime() + 16.0f )
            {
                const bool pack = heat.clock() > heat.goTime() + 9.0f;
                if ( pack )
                {
                    float mean = 0.0f, ahead = -1e9f;
                    for ( const SxRacerS &r : heat.racers() )
                    {
                        mean += 0.25f * r.m_u;
                        ahead = std::max( ahead, r.m_s );
                    }
                    for ( int k = 0; k < 4; ++k )
                    {
                        SxRacerS &r = heat.racers()[k];
                        if ( r.m_state != SxStateE::RACE || r.m_air ) continue;
                        r.m_u = mean + ( k - 1.5f ) * 0.10f;
                        r.m_s = ahead - ( k % 2 ) * 0.3f - 0.2f * k;
                    }
                }
                heat.step( nullptr, true );
                for ( int k = 0; k < 4; ++k )
                {
                    for ( int j = k + 1; j < 4; ++j )
                        if ( pack ) squeezed = std::max( squeezed, bodyOverlap( heat.racers()[k], heat.racers()[j] ) );
                    bumpsSeen += ( heat.racers()[k].m_events & SX_BUMP ) ? 1 : 0;
                    heat.racers()[k].m_events = 0;
                }
            }
            std::printf( "  tight pack: deepest body overlap %.3f m, %d contact steps\n", squeezed, bumpsSeen );
            v.fail( squeezed > 0.02f, name + ": a shoved pack's bodies pass through each other (m)", squeezed );
            v.fail( bumpsSeen == 0, name + ": a shoved pack does not bump", 0.0f );
        }
        // The skills pay: every one of them makes the run faster.
        float       top = 0.0f;
        int         falls[5] = {};
        const float all = soloRun( course, 0, top, falls[0] ), noPump = soloRun( course, 1, top, falls[1] );
        const float badPump = soloRun( course, 2, top, falls[2] ), noPre = soloRun( course, 3, top, falls[3] );
        const float noStart = soloRun( course, 4, top, falls[4] );
        std::printf(
            "  alone: %.2f s, without pumping +%.2f, pumping wrong +%.2f, without pre-jumps +%.2f, without the start's beats +%.2f "
            "(falls %d %d %d %d %d)\n",
            all, noPump - all, badPump - all, noPre - all, noStart - all, falls[0], falls[1], falls[2], falls[3],
            falls[4] );
        v.fail( falls[0] > 0, name + ": the clean run falls", static_cast<float>( falls[0] ) );
        v.fail( noPump - all < 0.15f, name + ": pumping gains too little (s)", noPump - all );
        v.fail( badPump - noPump < 0.15f, name + ": pumping the wrong way costs too little (s)", badPump - noPump );
        v.fail( noPre - all < 0.15f, name + ": the pre-jump gains too little (s)", noPre - all );
        v.fail( noStart - all < 0.15f, name + ": the start's rhythm gains too little (s)", noStart - all );
    }
}

}   // namespace

void crossCourseChecks( const std::vector<SxCourseSpecS> &specs, bool board, VerdictS &v )
{
    g_board = board;
    courseChecks( specs, v );
    // The start drill on a board: the pull, three paddles, two pumps on the beat are perfect, late or none are not.
    if ( board && !specs.empty() )
    {
        SxCourse course;
        course.build( specs[0] );
        const DrillTryS exact = startDrillTry( course, 0.0f ), slow = startDrillTry( course, 0.2f ),
                        none = startDrillTry( course, -2.0f );
        std::printf( "board start drill: on the beat %.0f %% (%s), 0.2 s late %.0f %%, no press %.0f %%\n", exact.m_value,
                     exact.m_text.c_str(), slow.m_value, none.m_value );
        v.fail( !exact.m_perfect, "board start drill: a player on every beat is not perfect", exact.m_value );
        v.fail( slow.m_perfect || slow.m_value > 70.0f, "board start drill: pressing 0.2 s late is not told", slow.m_value );
        v.fail( none.m_perfect || none.m_value > 5.0f, "board start drill: no press does not score badly", none.m_value );
    }
    coarseChecks( specs, v );
    g_board = false;
}

void skiCrossCheck( VerdictS &v )
{
    std::printf( "\n=== Ski cross ===\n" );
    const std::vector<SxCourseSpecS> &specs = skiCrossCourses();
    courseChecks( specs, v );

    // A whole competition: the bracket from the 1/8 finals to the final, every place given once.
    {
        SxCourse course;
        course.build( specs[0] );
        SxCup cup;
        cup.start( 2, false, 1, 99u );
        int heats = 0;
        while ( !cup.over() )
        {
            const int r = cup.round();
            for ( int h = 0; h < SxCup::heats( r ); ++h )
            {
                SxHeat heat;
                raceCupHeat( course, cup, cup.heat( r, h ), 1000u + heats, heat );
                const std::vector<int> order = heat.order();
                int                    o[4];
                float                  t[4];
                for ( int k = 0; k < 4; ++k )
                {
                    o[k] = order[k];
                    t[k] = heat.racers()[order[k]].m_finish;
                }
                cup.result( h, o, t );
                ++heats;
                // Both players start in the same heat.
                if ( r == 0 )
                {
                    int players = 0;
                    for ( int e : cup.heat( 0, h ).m_entries ) players += cup.field()[e].m_human >= 0;
                    v.fail( players == 1, "the players are not in one heat", static_cast<float>( h ) );
                }
            }
            if ( r < 3 )
            {
                // The best two of each heat go on.
                std::set<int> next, best;
                cup.advance();
                for ( int h = 0; h < SxCup::heats( r ); ++h )
                    for ( int k = 0; k < ( r == 2 ? 4 : 2 ); ++k ) best.insert( cup.heat( r, h ).m_order[k] );
                for ( int h = 0; h < SxCup::heats( r + 1 ); ++h )
                    for ( int e : cup.heat( r + 1, h ).m_entries ) next.insert( e );
                v.fail( best != next, "the bracket does not take the best two on", static_cast<float>( r ) );
            }
            else
                cup.advance();
        }
        std::set<int> places;
        for ( const SxEntryS &e : cup.field() ) places.insert( e.m_place );
        std::printf( "competition: %d heats, %zu different places, winner %s (%s), final %s, %s, %s\n", heats,
                     places.size(), cup.field()[cup.ranking()[0]].m_name.c_str(),
                     cup.field()[cup.ranking()[0]].m_nation.c_str(), cup.field()[cup.ranking()[1]].m_name.c_str(),
                     cup.field()[cup.ranking()[2]].m_name.c_str(), cup.field()[cup.ranking()[3]].m_name.c_str() );
        v.fail( heats != 16, "a competition has not 16 heats", static_cast<float>( heats ) );
        v.fail( places.size() != 32 || *places.begin() != 1 || *places.rbegin() != 32,
                "the places are not 1 to 32 once each", static_cast<float>( places.size() ) );
        const SxHeatS &fin = cup.heat( 3, 1 );
        for ( int k = 0; k < 4; ++k )
            v.fail( cup.field()[fin.m_order[k]].m_place != k + 1, "the final's order is not the podium",
                    static_cast<float>( k ) );
        v.fail( cup.podium().m_count != 3, "no podium", static_cast<float>( cup.podium().m_count ) );
    }

    // Three and four players: all of them in one heat of the 1/8 finals, raced by the computer's hands (the demo), all
    // four over the line and ranked; the best two of them go on together.
    for ( int humans = 3; humans <= 4; ++humans )
    {
        SxCourse course;
        course.build( specs[0] );
        SxCup cup;
        cup.start( humans, humans == 3, 1, 4711u + humans );
        const int heatOf = cup.humanHeat();
        v.fail( heatOf < 0, "multi: the players have no heat", static_cast<float>( humans ) );
        if ( heatOf < 0 ) continue;
        const SxHeatS &h = cup.heat( 0, heatOf );
        int            inHeat = 0;
        for ( int e : h.m_entries ) inHeat += cup.field()[e].m_human >= 0;
        v.fail( inHeat != humans, "multi: not every player is in the one heat", static_cast<float>( inHeat ) );
        std::vector<SxRacerS> racers( 4 );
        for ( int k = 0; k < 4; ++k )
        {
            racers[k].m_entry = h.m_entries[k];
            racers[k].m_bib = k;
            racers[k].m_human = cup.field()[h.m_entries[k]].m_human;
            racers[k].m_skill = cup.field()[h.m_entries[k]].m_human >= 0 ? 0.95f : cup.field()[h.m_entries[k]].m_skill;
        }
        SxHeat heat;
        heat.start( &course, racers, 77u + humans );
        SxControlS auto4[4];
        for ( SxControlS &c : auto4 ) c.m_auto = true;   // the players without a pad
        while ( !heat.over() && heat.clock() < 240.0f ) heat.step( auto4, false );
        int placed = 0;
        for ( const SxRacerS &r : heat.racers() ) placed += r.m_finish > 0.0f;
        const std::vector<int> order = heat.order();
        std::set<int>          ranked( order.begin(), order.end() );
        std::printf( "%d players in one heat: %d over the line, %zu ranked, winner %.1f s\n", humans, placed,
                     ranked.size(), heat.racers()[order[0]].m_finish );
        v.fail( placed != 4, "multi: a heat of players ends without four over the line", static_cast<float>( placed ) );
        v.fail( ranked.size() != 4, "multi: a heat of players does not rank four", static_cast<float>( ranked.size() ) );
    }

    // The slipstream: behind another on its line a racer closes in on the straight.
    {
        SxCourse course;
        course.build( specs[0] );
        std::vector<SxRacerS> racers( 2 );
        SxHeat                heat;
        heat.start( &course, racers, 3u );
        for ( int k = 0; k < 2; ++k )
        {
            SxRacerS &r = heat.racers()[k];
            r.m_state = SxStateE::RACE;
            r.m_stateTime = 10.0f;
            r.m_s = k == 0 ? 6.0f : 0.0f;
            r.m_u = 0.0f;
            r.m_v = 14.0f;
            r.m_nextBeat = SxLastBeat + 1;
        }
        heat.racers()[1].m_s = 0.0f;
        heat.racers()[0].m_s = 6.0f;
        SxControlS c[2];
        c[0].m_tuck = c[1].m_tuck = 1.0f;
        float gap0 = 6.0f, gap1 = 0.0f;
        for ( int i = 0; i < 240; ++i )
        {
            heat.step( c, false );
            gap1 = heat.racers()[0].m_s - heat.racers()[1].m_s;
        }
        std::printf( "slipstream: the gap from %.1f m to %.1f m in two seconds\n", gap0, gap1 );
        v.fail( gap1 > gap0 - 0.3f, "the slipstream does not pull (m)", gap1 );
    }

    // The start drill: a player on every beat scores perfect, one who presses late or not at all does not.
    {
        SxCourse course;
        course.build( specs[0] );
        const DrillTryS exact = startDrillTry( course, 0.0f ), slow = startDrillTry( course, 0.2f ),
                        none = startDrillTry( course, -2.0f );
        std::printf( "start drill: on the beat %.0f %% (%s), 0.2 s late %.0f %%, no press %.0f %%\n", exact.m_value,
                     exact.m_text.c_str(), slow.m_value, none.m_value );
        v.fail( !exact.m_perfect, "the start drill: a player on every beat is not perfect", exact.m_value );
        v.fail( slow.m_perfect || slow.m_value > 70.0f, "the start drill: pressing 0.2 s late is not told", slow.m_value );
        v.fail( none.m_perfect || none.m_value > 5.0f, "the start drill: no press does not score badly", none.m_value );
    }

    // The team format: nations of three (the players' with their team mates), the same bracket, a team ranking from the
    // places.
    for ( int humans = 1; humans <= 3; ++humans )
    {
        SxCourse course;
        course.build( specs[3] );
        SxCup cup;
        cup.start( humans, false, 1, 31u + humans, true );
        int ger = 0, singles = 0;
        for ( const SxEntryS &e : cup.field() ) ger += e.m_nation == SxCup::humanNation();
        v.fail( ger != 3, "team: the players' nation has not three skiers", static_cast<float>( ger ) );
        for ( const SxEntryS &e : cup.field() )
        {
            int same = 0;
            for ( const SxEntryS &o : cup.field() ) same += o.m_nation == e.m_nation;
            singles += same < 2;
        }
        int heats = 0;
        while ( !cup.over() )
        {
            const int r = cup.round();
            for ( int h = 0; h < SxCup::heats( r ); ++h )
            {
                SxHeat heat;
                raceCupHeat( course, cup, cup.heat( r, h ), 2000u + heats++, heat );
                const std::vector<int> order = heat.order();
                int                    o[4];
                float                  t[4];
                for ( int k = 0; k < 4; ++k )
                {
                    o[k] = order[k];
                    t[k] = heat.racers()[order[k]].m_finish;
                }
                cup.result( h, o, t );
            }
            cup.advance();
        }
        const std::vector<SxTeamS> teams = cup.teams();
        std::printf( "team format, %d player(s): %zu teams, %d single starters, winner %s with %d points; the players' team is %d of %zu\n",
                     humans, teams.size(), singles, teams.empty() ? "-" : teams[0].m_nation.c_str(),
                     teams.empty() ? 0 : teams[0].m_points, [&] { for ( size_t i = 0; i < teams.size(); ++i ) if ( teams[i].m_human ) return static_cast<int>( i ) + 1; return 0; }(),
                     teams.size() );
        v.fail( teams.size() != 10, "team: not ten teams", static_cast<float>( teams.size() ) );
        v.fail( singles != 5, "team: not five single starters", static_cast<float>( singles ) );
        bool sorted = true, human = false;
        for ( size_t i = 0; i + 1 < teams.size(); ++i ) sorted = sorted && teams[i].m_points >= teams[i + 1].m_points;
        for ( const SxTeamS &t : teams ) human = human || t.m_human;
        v.fail( !sorted, "team: the ranking is not by points", 0.0f );
        v.fail( !human, "team: the players' team is not ranked", 0.0f );
    }

    coarseChecks( specs, v );
}

}   // namespace coldgold
