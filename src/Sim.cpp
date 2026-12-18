/**
 * @file Sim.cpp
 * @brief The physics check.
 * @author Rene Weller
 */
#include "Sim.h"

#include "Autopilot.h"
#include "Achievements.h"
#include "Biathlon.h"
#include "Career.h"
#include "Party.h"
#include "Athletes.h"
#include "Competition.h"
#include "Bob.h"
#include "Curling.h"
#include "Downhill.h"
#include "Game.h"
#include "Hill.h"
#include "Input.h"
#include "Jumper.h"
#include "Lang.h"
#include "Physics.h"
#include "Race.h"
#include "Scoring.h"
#include "SportRegistry.h"
#include "Training.h"
#include "Wind.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <sstream>
#include <vector>

namespace coldgold
{

/** @brief The biathlon places' checks (BiathlonCheck.cpp). */
void checkBiathlonPlaces( VerdictS &v );

namespace
{

/** @brief A finished jump. */
struct OutcomeS
{
    JumpReportS m_report;   ///< what happened
};

/**
 * @brief Plays one jump to the end.
 * @param[in]     hill   the hill
 * @param[in]     diff   the difficulty
 * @param[in,out] wind   the wind (moves on)
 * @param[in]     skill  the computer jumper's skill
 * @param[in]     seed   seed
 * @return the jump
 */
OutcomeS jump( const Hill &hill, const DifficultyS &diff, Wind &wind, float skill, unsigned seed )
{
    return { simulateJump( hill, diff, wind, skill, seed ) };
}

/**
 * @brief The best computer jumper in calm air, with a part of the controls left alone.
 * @param[in] hill          the hill
 * @param[in] diff          the difficulty
 * @param[in] vAfter        the stick is pulled back only this long after the take-off (s; large: the V stays closed)
 * @param[in] handsOffTrack the stick is left alone in the inrun
 * @param[in] seed          seed
 * @return the jump
 */
JumpReportS jumpWithout( const Hill &hill, const DifficultyS &diff, float vAfter, bool handsOffTrack, unsigned seed )
{
    Wind wind;
    wind.setSteady( 0.0f );
    Jumper j;
    j.reset( hill, diff, seed );
    Autopilot pilot( 1.0f, seed * 31u + 7u );
    j.start();
    const float frame = 1.0f / 60.0f;
    for ( float t = 0.0f; j.phase() != PhaseE::STOPPED && t < 60.0f; t += frame )
    {
        JumpInputS in = pilot.input( j, frame );
        if ( j.airTime() < vAfter ) in.m_posture = 0.0f;
        if ( handsOffTrack && j.phase() == PhaseE::INRUN ) in.m_balance = 0.0f;
        for ( int s = 0; s < 4; ++s )
        {
            JumpInputS sub = in;
            sub.m_action = in.m_action && s == 0;
            wind.update( PhysicsStep );
            j.step( sub, wind );
        }
    }
    return j.report();
}

/**
 * @brief A percentile of sorted values.
 * @param[in] v  values, sorted
 * @param[in] p  0..1
 * @return the value
 */
float percentile( const std::vector<float> &v, float p )
{
    if ( v.empty() ) return 0.0f;
    return v[std::min( v.size() - 1, static_cast<size_t>( p * ( v.size() - 1 ) + 0.5f ) )];
}

const char *landingName( LandingE l )
{
    switch ( l )
    {
    case LandingE::TELEMARK: return "telemark";
    case LandingE::EARLY_TELEMARK: return "early telemark";
    case LandingE::TWO_FOOTED: return "two-footed";
    case LandingE::UNCLEAN: return "unclean";
    case LandingE::FALL: return "FALL";
    default: return "-";
    }
}

/**
 * @param[in] t  a take-off's verdict
 * @return its name for the check's output
 */
const char *takeoffName( TakeoffE t )
{
    switch ( t )
    {
    case TakeoffE::PERFECT: return "perfect";
    case TakeoffE::GOOD_EARLY: return "good, early";
    case TakeoffE::GOOD_LATE: return "good, late";
    case TakeoffE::EARLY: return "early";
    case TakeoffE::LATE: return "late";
    case TakeoffE::MISSED: return "MISSED";
    default: return "-";
    }
}

/** @brief How the button is worked in a scripted take-off by releasing. */
enum class ReleaseE
{
    HOLD,      ///< held on from the start at the gate, let go at the best moment
    TAP,       ///< only the tap that started at the gate, then left alone
    EDGE_TAP   ///< the tap at the start, then a quick tap (three frames) that comes up at the best moment
};

/**
 * @brief A jump with the take-off by releasing, the button scripted at 60 frames a second as the game reads it.
 * @param[in]  hill  the hill
 * @param[in]  diff  the difficulty
 * @param[in]  how   how the button is worked
 * @param[out] deep  the tuck's depth in the frame before the release
 * @return the jump
 */
JumpReportS releaseJump( const Hill &hill, const DifficultyS &diff, ReleaseE how, float &deep )
{
    Wind wind;
    wind.setSteady( 0.0f );
    Jumper j;
    j.reset( hill, diff, 11u );
    j.setTakeoffByRelease( true );
    j.start();
    const float frame = 1.0f / 60.0f, best = -TakeoffBestOffset;
    bool        hold = true;   // the press that started at the gate, still down
    int         tap = -1;      // frames of the tap at the edge so far (-1: not begun)
    deep = 0.0f;
    for ( float t = 0.0f; !j.tookOff() && t < 60.0f; t += frame )
    {
        JumpInputS in;
        in.m_balance = clampf( -3.0f * j.balance(), -1.0f, 1.0f );
        // The release in the frame closest to the best moment.
        const bool due = j.phase() == PhaseE::INRUN && j.timeToEdge() <= best + 0.5f * frame;
        if ( how == ReleaseE::HOLD && due && hold )
        {
            deep = j.pose().m_deep;
            hold = false;
        }
        if ( how != ReleaseE::HOLD && t >= 0.15f && tap < 0 ) hold = false;   // the start's tap comes up
        if ( how == ReleaseE::EDGE_TAP && tap < 0 && j.phase() == PhaseE::INRUN && j.timeToEdge() <= best + 3.5f * frame )
        {
            in.m_action = true;   // down three frames before the release
            hold = true;
            tap = 0;
        }
        if ( tap >= 0 && ++tap > 3 ) hold = false;
        in.m_hold = hold;
        for ( int s = 0; s < 4; ++s )
        {
            JumpInputS sub = in;
            sub.m_action = in.m_action && s == 0;
            wind.update( PhysicsStep );
            j.step( sub, wind );
        }
    }
    return j.report();
}

/** @brief Every hill: the best jumper in steady wind, every skill on every difficulty in the hill's own wind. */
void checkJumping( VerdictS &verdict )
{
    const bool check = verdict.m_check;
    auto       fail = [&]( bool bad, const char *what, float value ) { verdict.fail( bad, what, value ); };
    // The perfect take-off can be hit by eye: at least three frames wide at 60 frames a second.
    for ( int d = 0; d < DifficultyCount; ++d )
        fail( check && 2.0f * difficulty( d ).m_takeoffPerfect < 3.0f / 60.0f, "the perfect take-off window is too narrow (s)",
              2.0f * difficulty( d ).m_takeoffPerfect );
    for ( const HillSpecS &spec : hillSpecs() )
    {
        Hill hill;
        hill.build( spec );
        const Vector2 k = hill.pointAtDistance( spec.m_k );
        const Vector2 hs = hill.pointAtDistance( spec.m_hs );
        std::printf( "\n=== %s %s K%.0f HS%.0f ===\n", spec.m_name.c_str(), spec.m_kind.c_str(), spec.m_k, spec.m_hs );
        std::printf( "inrun speed %.1f km/h, reference %.1f m, highest over the slope %.1f m\n",
                     hill.referenceSpeed() * 3.6f, hill.referenceDistance(), hill.maxClearance() );
        std::printf( "K at x %.1f y %.1f (h/n %.2f), slope %.1f deg; HS at x %.1f y %.1f, slope %.1f deg\n", k.x, k.y,
                     -k.y / k.x, hill.angleAtDistance( spec.m_k ) * RadToDeg, hs.x, hs.y,
                     hill.angleAtDistance( spec.m_hs ) * RadToDeg );
        std::printf( "transition ends %.0f m, outrun ends %.0f m, profile %.0f m; slope at 10 m %.1f, 40 m %.1f deg\n",
                     hill.transitionEnd(), hill.outrunEnd(), hill.profileLength(),
                     hill.angleAtDistance( 10.0f ) * RadToDeg, hill.angleAtDistance( 40.0f ) * RadToDeg );
        const Vector2 gate = hill.inrunAt( 0.0f ).m_pos;
        std::printf( "gate at x %.1f y %.1f; outrun %.1f m below the edge\n", gate.x, gate.y,
                     -hill.pointAtDistance( hill.transitionEnd() ).y );

        // The best jumper in steady wind.
        const DifficultyS &normal = difficulty( 1 );
        std::printf( "best jumper, steady wind:\n" );
        float bestCalm = 0.0f;
        for ( float head : { -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f } )
        {
            Wind wind;
            wind.setSteady( head );
            const OutcomeS     o = jump( hill, normal, wind, 1.0f, 5u );
            const JumpReportS &r = o.m_report;
            std::printf( "  wind %+4.1f: %6.1f m  %-14s impact %.1f m/s  air %.2f s  %.0f km/h  tilt %.2f  V %.2f s\n",
                         head, r.m_distance, landingName( r.m_landing ), r.m_impact, r.m_flightTime,
                         r.m_landingSpeed * 3.6f, r.m_postureMean, r.m_vOpenTime );
            if ( head == 0.0f ) bestCalm = r.m_distance;
            if ( head == 3.0f )
                fail( check && r.m_distance < spec.m_hs, "3 m/s headwind stays short of HS", r.m_distance );
        }
        fail( check && ( bestCalm < spec.m_k + 0.2f * ( spec.m_hs - spec.m_k ) || bestCalm > spec.m_hs + 3.0f ),
              "best calm jump out of range", bestCalm );

        // The V carries: without it the same jumper lands clearly shorter. The track's grooves hold a jumper who
        // leaves the stick alone in the inrun near the middle on the easier levels.
        const JumpReportS closed = jumpWithout( hill, normal, 99.0f, false, 5u );
        const JumpReportS late = jumpWithout( hill, normal, 0.8f, false, 5u );
        std::printf( "without the V: %.1f m (%.0f%% of the calm jump), V after 0.8 s: %.1f m\n", closed.m_distance,
                     100.0f * closed.m_distance / std::max( bestCalm, 1.0f ), late.m_distance );
        fail( check && closed.m_distance > 0.93f * bestCalm, "the V makes too little difference (m)", closed.m_distance );
        // A gate lower (0.45 m down the inrun) costs the best jumper a few metres: the measure of its compensation.
        Wind calm0, calm3;
        calm0.setSteady( 0.0f );
        calm3.setSteady( 0.0f );
        const float perGate = ( simulateJump( hill, normal, calm0, 1.0f, 1u ).m_distance -
                                simulateJump( hill, normal, calm3, 1.0f, 1u, 3.0f * 0.45f ).m_distance ) / 3.0f;
        std::printf( "a gate lower costs %.1f m (%.1f points)\n", perGate, perGate * spec.m_meterValue );
        fail( check && ( perGate < 1.0f || perGate > 6.0f ), "a gate costs an odd distance (m)", perGate );
        for ( int d = 0; d < DifficultyCount; ++d )
        {
            float off = 0.0f;
            for ( unsigned i = 0; i < 20; ++i ) off += jumpWithout( hill, difficulty( d ), 0.0f, true, 300u + i ).m_balanceError;
            off /= 20.0f;
            std::printf( "hands off in the track, %s: mean |balance| %.2f\n", difficulty( d ).m_name, off );
            if ( d < 2 ) fail( check && off > 0.20f, "the track is too restless with the stick left alone", off );
        }

        // Every skill on every difficulty, in the hill's own changing wind.
        std::printf( "skill  difficulty   mean    p10    p90  falls  telemark  takeoff  points\n" );
        for ( int d = 0; d < DifficultyCount; ++d )
        {
            for ( float skill : { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f } )
            {
                std::vector<float> dist;
                int                falls = 0, telemarks = 0;
                float              quality = 0.0f, points = 0.0f;
                const int          n = 200;
                Rng                judges( 99 );
                for ( int i = 0; i < n; ++i )
                {
                    Wind wind;
                    wind.reset( spec, 1000u + i, difficulty( d ).m_windScale );
                    const OutcomeS o = jump( hill, difficulty( d ), wind, skill, 2000u + i * 17u + d );
                    dist.push_back( o.m_report.m_distance );
                    falls += o.m_report.m_landing == LandingE::FALL;
                    telemarks += o.m_report.m_landing == LandingE::TELEMARK;
                    quality += o.m_report.m_takeoffQuality;
                    points += scoreJump( o.m_report, spec, judges ).m_total;
                }
                std::sort( dist.begin(), dist.end() );
                float mean = 0.0f;
                for ( float v : dist ) mean += v;
                mean /= n;
                std::printf( "%5.1f  %-10s %6.1f %6.1f %6.1f  %4.1f%%  %6.1f%%   %5.2f  %6.1f\n", skill,
                             difficulty( d ).m_name, mean, percentile( dist, 0.1f ), percentile( dist, 0.9f ),
                             100.0f * falls / n, 100.0f * telemarks / n, quality / n, points / n );
                if ( d == 1 && skill == 1.0f )
                    fail( check && 100.0f * falls / n > 4.0f, "the best fall too often (%)", 100.0f * falls / n );
                if ( d == 0 && skill == 0.4f )
                    fail( check && mean < 0.6f * spec.m_k, "beginners on the easy level jump too short", mean );
            }
        }
    }
}

/** @brief The team competition: eight teams of four, the standings add up, the players' team is one of them. */
void checkTeams( VerdictS &v )
{
    std::printf( "\n=== Team event ===\n" );
    Hill hill;
    hill.build( hillSpecs()[1] );
    Competition comp;
    comp.startTeams( 1, false, 77u, 1 );
    int humans = 0;
    for ( const CompetitorS &c : comp.field() ) humans += c.m_human >= 0;
    v.fail( comp.field().size() != 32 || comp.teamCount() != 8, "teams: not eight teams of four", static_cast<float>( comp.field().size() ) );
    v.fail( humans != 1, "teams: the players' jumpers", static_cast<float>( humans ) );
    for ( int r = 0; r < Rounds; ++r )
    {
        comp.jumpOthers( hill, 1 );
        JumpReportS rep;
        rep.m_distance = 120.0f;
        rep.m_landing = LandingE::TELEMARK;
        ScoreS sc;
        sc.m_total = 120.0f;
        comp.playerJumped( rep, sc, 0 );
        comp.nextRound();
    }
    float sum = 0.0f;
    for ( int t = 0; t < comp.teamCount(); ++t ) sum += comp.teamTotal( t );
    float all = 0.0f;
    for ( size_t i = 0; i < comp.field().size(); ++i ) all += comp.total( static_cast<int>( i ) );
    const std::vector<int> order = comp.teamStandings();
    std::printf( "winner Team %s %.1f, last Team %s %.1f, players' team place %d\n", comp.teamNation( order.front() ),
                 comp.teamTotal( order.front() ), comp.teamNation( order.back() ), comp.teamTotal( order.back() ), comp.playerPlace( 0 ) );
    v.fail( std::fabs( sum - all ) > 0.5f, "teams: the team totals do not add up", sum - all );
    v.fail( !comp.finished() || comp.podium().m_count != 3, "teams: no podium", static_cast<float>( comp.podium().m_count ) );
    // Two players taking turns in a competition: both in the field, each jump goes to its jumper, two places.
    Competition two;
    two.start( 1, false, 9u, 2 );
    for ( int r = 0; r < Rounds; ++r )
    {
        two.jumpOthers( hill, 1 );
        JumpReportS a, b;
        a.m_distance = 130.0f;
        b.m_distance = 95.0f;
        ScoreS sa, sb;
        sa.m_total = 140.0f;
        sb.m_total = 80.0f;
        two.playerJumped( a, sa, 0 );
        two.playerJumped( b, sb, 1 );
        two.nextRound();
    }
    int i0 = -1, i1 = -1;
    for ( size_t i = 0; i < two.field().size(); ++i )
    {
        if ( two.field()[i].m_human == 0 ) i0 = static_cast<int>( i );
        if ( two.field()[i].m_human == 1 ) i1 = static_cast<int>( i );
    }
    std::printf( "two players: places %d and %d, totals %.1f and %.1f\n", two.playerPlace( 0 ), two.playerPlace( 1 ), i0 >= 0 ? two.total( i0 ) : 0.0f,
                 i1 >= 0 ? two.total( i1 ) : 0.0f );
    v.fail( i0 < 0 || i1 < 0 || two.total( i0 ) != 280.0f || two.total( i1 ) != 160.0f, "two players: the jumps go to the wrong jumper", 0.0f );
    v.fail( two.playerPlace( 0 ) >= two.playerPlace( 1 ), "two players: the better player is not ahead", static_cast<float>( two.playerPlace( 0 ) ) );
    // The Nordic combined jumps one round only.
    Competition nordic;
    nordic.start( 1, false, 4u, 1, 1 );
    nordic.jumpOthers( hill, 1 );
    nordic.nextRound();
    v.fail( !nordic.finished(), "Nordic combined: more than one round of jumping", static_cast<float>( nordic.round() ) );
    for ( const char *n : { "AUT", "NOR", "GER", "POL", "SLO", "JPN", "FIN", "SUI" } )
        for ( bool female : { false, true } )
        {
            const std::vector<std::string> names = teamNames( n, female, 4, 5u );
            const bool distinct = names[0] != names[1] && names[1] != names[2] && names[2] != names[3] && names[0] != names[3];
            v.fail( names.size() != 4 || !distinct, std::string( "teams: names of " ) + n, static_cast<float>( names.size() ) );
        }
}

/** @brief The take-off by releasing: on time it is perfect, the tap that started is none, a quick tap still jumps. */
void checkRelease( VerdictS &v )
{
    std::printf( "\n=== Take-off by releasing ===\n" );
    Hill hill;
    hill.build( hillSpecs()[1] );
    for ( int d = 0; d < DifficultyCount; ++d )
    {
        float             deep = 0.0f, unused = 0.0f;
        const JumpReportS held = releaseJump( hill, difficulty( d ), ReleaseE::HOLD, deep );
        const JumpReportS tap = releaseJump( hill, difficulty( d ), ReleaseE::TAP, unused );
        const JumpReportS edge = releaseJump( hill, difficulty( d ), ReleaseE::EDGE_TAP, unused );
        std::printf( "%-10s held, let go on time: %s (%+.3f s, tuck %.2f deep)  start's tap only: %s  quick tap at the edge: %s (%+.3f s)\n",
                     difficulty( d ).m_name, takeoffName( held.m_takeoff ), held.m_takeoffOffset - TakeoffBestOffset, deep,
                     takeoffName( tap.m_takeoff ), takeoffName( edge.m_takeoff ), edge.m_takeoffOffset - TakeoffBestOffset );
        v.fail( held.m_takeoff != TakeoffE::PERFECT, std::string( "release: let go at the best moment is not perfect, " ) + difficulty( d ).m_name,
                held.m_takeoffOffset - TakeoffBestOffset );
        v.fail( deep < 0.8f, "release: the held button does not take the tuck deeper", deep );
        v.fail( tap.m_takeoff != TakeoffE::MISSED, "release: the tap that started jumps", tap.m_takeoffOffset );
        v.fail( edge.m_takeoff != TakeoffE::PERFECT, "release: a quick tap at the edge is not perfect", edge.m_takeoffOffset - TakeoffBestOffset );
    }
}

/**
 * @brief The ski jump's drills: the take-off drill starts in the inrun three seconds before the edge at a full run's
 *        speed, the landing drill in the air 2.5 s before the snow; a scripted try of each; a series' summary.
 */
void checkTraining( VerdictS &v )
{
    std::printf( "\n=== Training drills ===\n" );
    Hill hill;
    hill.build( hillSpecs()[1] );
    const DifficultyS &diff = difficulty( 1 );
    Wind               calm;
    calm.setSteady( 0.0f );
    // Clean controls, as the drills' starts run ahead with them: the balance held, the V open, the body level.
    auto clean = []( const Jumper &j )
    {
        JumpInputS in;
        if ( j.phase() == PhaseE::INRUN ) in.m_balance = clampf( -3.0f * j.balance(), -1.0f, 1.0f );
        if ( j.phase() == PhaseE::FLIGHT && j.tookOff() )
        {
            in.m_posture = 1.0f;
            in.m_balance = clampf( -( 3.6f * j.tilt() + 0.4f * j.tiltRate() ), -1.0f, 1.0f );
        }
        return in;
    };
    // The take-off drill, pressed at the best moment, against the same jumper from the bar.
    Jumper edge, bar;
    edge.reset( hill, diff, 21u );
    edge.startNearEdge( 3.0f );
    bar.reset( hill, diff, 21u );
    bar.start();
    const bool  inrun = edge.phase() == PhaseE::INRUN && !edge.takeoffPressed();
    const float startSpeed = edge.speed(), startTime = edge.time();
    float       toEdge = 0.0f;   // the time from the start to the edge, as it passes
    for ( Jumper *j : { &edge, &bar } )
        for ( int n = 0; n < 240 * 30 && !j->tookOff(); ++n )
        {
            JumpInputS in = clean( *j );
            in.m_action = j->phase() == PhaseE::INRUN && j->timeToEdge() <= -TakeoffBestOffset;
            j->step( in, calm );
            if ( j == &edge && toEdge == 0.0f && j->phase() != PhaseE::INRUN ) toEdge = j->time() - startTime;
        }
    const JumpReportS &te = edge.report();
    std::printf( "take-off drill: starts %.2f s before the edge at %.1f km/h, %.1f km/h at the edge (from the bar %.1f), %s\n", toEdge,
                 startSpeed * 3.6f, te.m_inrunSpeed * 3.6f, bar.report().m_inrunSpeed * 3.6f, takeoffName( te.m_takeoff ) );
    v.fail( !inrun || std::fabs( toEdge - 3.0f ) > 0.05f, "drills: the take-off drill does not start 3 s before the edge (s)", toEdge );
    v.fail( std::fabs( te.m_inrunSpeed - bar.report().m_inrunSpeed ) > 0.3f, "drills: the take-off drill is slower than a full run (m/s)",
            te.m_inrunSpeed - bar.report().m_inrunSpeed );
    v.fail( te.m_takeoff != TakeoffE::PERFECT, "drills: a press at the best moment in the take-off drill is not perfect", te.m_takeoffOffset );

    // The landing drill: flown on clean it lands 2.5 s later; a telemark set 0.45 s before the snow is clean.
    auto fly = [&]( float pressAt, JumpReportS &out )
    {
        Jumper j;
        j.reset( hill, diff, 23u );
        j.startInFlight( 2.5f );
        const bool ok = j.phase() == PhaseE::FLIGHT && j.tookOff() && !j.landingPressed() && j.report().m_takeoff == TakeoffE::PERFECT;
        float      t = 0.0f;
        for ( bool pressed = false; j.phase() == PhaseE::FLIGHT && t < 10.0f; t += PhysicsStep )
        {
            JumpInputS in = clean( j );
            in.m_action = pressAt >= 0.0f && !pressed && t >= pressAt;
            pressed = pressed || in.m_action;
            j.step( in, calm );
        }
        out = j.report();
        return ok ? t : -1.0f;
    };
    JumpReportS plain, telemark;
    const float flown = fly( -1.0f, plain );
    fly( 2.5f - 0.45f, telemark );
    std::printf( "landing drill: %.2f s in the air to the snow, a telemark set 0.45 s before it: %s, %.2f s before the snow\n", flown,
                 landingName( telemark.m_landing ), telemark.m_landingLead );
    v.fail( std::fabs( flown - 2.5f ) > 0.05f, "drills: the landing drill does not start 2.5 s before the snow (s)", flown );
    v.fail( !cleanTelemark( telemark ), "drills: a telemark on time in the landing drill is not clean", telemark.m_landingLead );

    // A series: ten tries at most, the best (the lowest or the highest), the mean, the perfect ones.
    DrillSeries series;
    for ( int i = 0; i < 12; ++i ) series.add( { static_cast<float>( i % 5 ), 0.5f, i % 5 == 0, "" } );
    std::printf( "series: %d tries, best %d / %d, mean %.2f, %d perfect\n", series.count(), series.best( true ), series.best( false ),
                 series.mean(), series.perfect() );
    v.fail( !series.full() || series.count() != DrillTries, "drills: a series is not ten tries", static_cast<float>( series.count() ) );
    v.fail( series.best( true ) != 0 || series.best( false ) != 4 || std::fabs( series.mean() - 2.0f ) > 1e-4f || series.perfect() != 2,
            "drills: a series' summary is wrong", series.mean() );

    // The daily challenges of the other disciplines: everything follows from the date and the discipline, so it is the
    // same for everybody; the days and the disciplines differ; every place and both sexes come up.
    int               withDaily = 0;
    std::set<unsigned> seeds;
    for ( int d = 0; d <= D_FIGURESKATING; ++d )
    {
        if ( !hasDaily( d ) ) continue;
        ++withDaily;
        seeds.insert( dailySportSeed( 20261215, d ) );
        std::set<int> places;
        int           women = 0;
        bool          steady = true, inRange = true;
        for ( int day = 0; day < 90; ++day )
        {
            const int date = 20261001 + day % 30 + 100 * ( day / 30 );
            const int a = dailySportPlace( date, d, 6 ), b = dailySportPlace( date, d, 6 );
            steady = steady && a == b && dailySportSeed( date, d ) == dailySportSeed( date, d ) && dailySportFemale( date, d ) == dailySportFemale( date, d );
            inRange = inRange && a >= 0 && a < 6 && dailySportPlace( date, d, 1 ) == 0;
            places.insert( a );
            women += dailySportFemale( date, d ) ? 1 : 0;
        }
        v.fail( !steady, "daily: the day's challenge is not the same on every call, discipline", static_cast<float>( d ) );
        v.fail( !inRange, "daily: a place is outside the list, discipline", static_cast<float>( d ) );
        v.fail( places.size() < 5, "daily: not every place comes up in three months, discipline", static_cast<float>( d ) );
        v.fail( women < 25 || women > 65, "daily: the women's and the men's field do not alternate, discipline", static_cast<float>( d ) );
        v.fail( dailySportKey( 20261215, d, "tries" ) == dailySportKey( 20261215, d, "place" ), "daily: keys of the day are alike", static_cast<float>( d ) );
    }
    std::printf( "daily challenges: %d disciplines, %zu different seeds on one day\n", withDaily, seeds.size() );
    v.fail( withDaily != 22, "daily: not every discipline with a race has a daily challenge", static_cast<float>( withDaily ) );
    v.fail( static_cast<int>( seeds.size() ) != withDaily, "daily: two disciplines have the same seed on a day", static_cast<float>( seeds.size() ) );
    v.fail( hasDaily( D_JUMP ) || hasDaily( D_GAMES ) || hasDaily( D_SEASON ) || hasDaily( D_NORDIC ), "daily: a programme has a daily challenge of its own", 0.0f );
    v.fail( dailySportKey( 20261215, D_SKICROSS, "tries" ) == dailySportKey( 20261215, D_SLALOM, "tries" ), "daily: two disciplines share a key", 0.0f );
    int drills = 0;
    for ( int d = 0; d <= D_EISSTOCK; ++d ) drills += hasDrill( d ) ? 1 : 0;
    v.fail( drills != 8, "drills: not every discipline with a drill is in the menu", static_cast<float>( drills ) );
}

/** @brief Every downhill course: the computer racer finishes through every gate in a plausible time. */
void checkDownhill( VerdictS &v )
{
    std::printf( "\n=== Downhill ===\n" );
    const std::vector<CourseS> &courses = downhillCourses();
    for ( int i = 0; i < static_cast<int>( courses.size() ); ++i )
    {
        const DownhillRunS r = Downhill::simulate( i );
        const std::string  name = courses[i].m_name;
        std::printf( "%-16s %5.0f m  %6.2f s  %d of %d gates missed  top %5.1f km/h  splits %.1f %.1f %.1f  jumps %d "
                     "(longest %.0f m, hardest landing %.1f m/s)%s%s\n",
                     name.c_str(), r.m_length, r.m_time, r.m_missed, r.m_gates, r.m_topSpeed * 3.6f, r.m_splits[0],
                     r.m_splits[1], r.m_splits[2], r.m_flights, r.m_longest, r.m_hardest, r.m_crashed ? "  CRASHED" : "",
                     r.m_finished ? "" : "  not finished" );
        v.fail( !r.m_finished, name + ": the computer racer does not finish", r.m_length );
        v.fail( r.m_missed > 0, name + ": gates missed", static_cast<float>( r.m_missed ) );
        v.fail( r.m_gates < 4, name + ": too few gates", static_cast<float>( r.m_gates ) );
        // Like real World Cup downhills: close to two minutes, top speeds up to about 160 km/h.
        v.fail( r.m_time < 90.0f || r.m_time > 170.0f, name + ": run time out of range (s)", r.m_time );
        v.fail( r.m_topSpeed * 3.6f < 110.0f || r.m_topSpeed * 3.6f > 162.0f, name + ": top speed out of range (km/h)",
                r.m_topSpeed * 3.6f );
        v.fail( !( r.m_splits[0] > 0.0f && r.m_splits[0] < r.m_splits[1] && r.m_splits[1] < r.m_splits[2] &&
                   r.m_splits[2] < r.m_time ),
                name + ": split times out of order", r.m_splits[2] );
        // Every jump flown, the longest at least 25 m, landed softly (a fall is past 9.5 m/s into the slope).
        // No short courses: 3.4 km at least.
        v.fail( r.m_flights < static_cast<int>( courses[i].m_jumps.size() ), name + ": jumps not flown",
                static_cast<float>( r.m_flights ) );
        v.fail( r.m_longest < 25.0f, name + ": the jumps are too short (m)", r.m_longest );
        v.fail( r.m_hardest > 8.0f, name + ": the computer racer lands too hard (m/s)", r.m_hardest );
        v.fail( r.m_length < 3400.0f, name + ": a short course (m)", r.m_length );
    }
    std::printf( "\nGiant slalom\n" );
    for ( int i = 0; i < static_cast<int>( courses.size() ); ++i )
    {
        const DownhillRunS r = Downhill::simulate( i, nullptr, true );
        const std::string  name = std::string( courses[i].m_name ) + " GS";
        std::printf( "%-19s %5.0f m  %6.2f s  %d of %d gates missed  top %5.1f km/h%s%s\n", name.c_str(), r.m_length, r.m_time,
                     r.m_missed, r.m_gates, r.m_topSpeed * 3.6f, r.m_crashed ? "  CRASHED" : "", r.m_finished ? "" : "  not finished" );
        // Like real giant slaloms: a run of about 60 to 80 s, 60 to 90 km/h.
        v.fail( !r.m_finished, name + ": the computer racer does not finish", r.m_length );
        v.fail( r.m_missed > 0, name + ": gates missed", static_cast<float>( r.m_missed ) );
        v.fail( r.m_time < 55.0f || r.m_time > 100.0f, name + ": run time out of range (s)", r.m_time );
        v.fail( r.m_topSpeed * 3.6f < 55.0f || r.m_topSpeed * 3.6f > 115.0f, name + ": top speed out of range (km/h)",
                r.m_topSpeed * 3.6f );
    }
    checkAlpineDownhill( v );   // the venues and the coarse human (AlpineCheck.cpp)
}

/** @brief Every bob track: the channel never comes near itself, the computer crew gets down in a plausible time. */
void checkBob( VerdictS &v )
{
    std::printf( "\n=== Bobsleigh ===\n" );
    const std::vector<BobTrackS> &tracks = bobTracks();
    for ( int i = 0; i < static_cast<int>( tracks.size() ); ++i )
    {
        const BobRunS     r = Bob::simulate( i );
        const std::string name = tracks[i].m_name;
        std::printf( "%-16s %5.0f m  closest %5.1f m  push %.2f s  run %6.2f s  top %5.1f km/h  %.1f g%s%s\n",
                     name.c_str(), r.m_length, r.m_closest, r.m_start, r.m_time, r.m_topSpeed * 3.6f, r.m_maxG,
                     r.m_crashed ? "  CRASHED" : "", r.m_finished ? "" : "  not finished" );
        v.fail( r.m_closest < 14.0f, name + ": the channel comes too near itself (m)", r.m_closest );
        v.fail( r.m_length < 1200.0f || r.m_length > 1850.0f, name + ": a track of 1.2 to 1.8 km (m)", r.m_length );
        v.fail( !r.m_finished, name + ": the computer crew does not finish", r.m_length );
        v.fail( r.m_crashed, name + ": the computer crew crashes at (m)", r.m_crashAt );
        v.fail( r.m_start < 4.0f || r.m_start > 9.0f, name + ": push time out of range (s)", r.m_start );
        // Like real two-man runs: 45 to 60 s (a short track 40), up to about 150 km/h.
        v.fail( r.m_time < 40.0f || r.m_time > 68.0f, name + ": run time out of range (s)", r.m_time );
        v.fail( r.m_topSpeed * 3.6f < 95.0f || r.m_topSpeed * 3.6f > 158.0f, name + ": top speed out of range (km/h)",
                r.m_topSpeed * 3.6f );
        v.fail( r.m_maxG > 6.5f, name + ": too many g in a curve", r.m_maxG );
    }
    std::printf( "\nSkeleton\n" );
    for ( int i = 0; i < static_cast<int>( tracks.size() ); ++i )
    {
        const BobRunS     r = Bob::simulate( i, nullptr, true );
        const std::string name = std::string( tracks[i].m_name ) + " SK";
        std::printf( "%-19s %5.0f m  push %.2f s  run %6.2f s  top %5.1f km/h  %.1f g%s\n", name.c_str(), r.m_length, r.m_start,
                     r.m_time, r.m_topSpeed * 3.6f, r.m_maxG, r.m_finished ? "" : "  not finished" );
        // Like real skeleton runs: a little slower than the two-man bob, 120 to 140 km/h.
        v.fail( !r.m_finished, name + ": the computer athlete does not finish", r.m_length );
        v.fail( r.m_time < 42.0f || r.m_time > 74.0f, name + ": run time out of range (s)", r.m_time );
        v.fail( r.m_topSpeed * 3.6f < 90.0f || r.m_topSpeed * 3.6f > 158.0f, name + ": top speed out of range (km/h)",
                r.m_topSpeed * 3.6f );
    }
    std::printf( "\nLuge\n" );
    for ( int i = 0; i < static_cast<int>( tracks.size() ); ++i )
    {
        const BobRunS     r = Bob::simulate( i, nullptr, false, true );
        const BobRunS     sk = Bob::simulate( i, nullptr, true );
        const std::string name = std::string( tracks[i].m_name ) + " LU";
        std::printf( "%-19s %5.0f m  start %.2f s  run %6.2f s  top %5.1f km/h  %.1f g%s\n", name.c_str(), r.m_length, r.m_start, r.m_time,
                     r.m_topSpeed * 3.6f, r.m_maxG, r.m_finished ? "" : "  not finished" );
        // Luge is the fastest of the three on ice (feet first, flat): quicker than the skeleton, up to about 150 km/h.
        v.fail( !r.m_finished, name + ": the computer athlete does not finish", r.m_length );
        v.fail( r.m_time >= sk.m_time, name + ": not quicker than the skeleton (s)", r.m_time - sk.m_time );
        v.fail( r.m_topSpeed * 3.6f < 95.0f || r.m_topSpeed * 3.6f > 158.0f, name + ": top speed out of range (km/h)", r.m_topSpeed * 3.6f );
    }
    checkBobSleds( v );   // the venues and the coarse human (BobCheck.cpp)
}

/** @brief Curling: the stones' physics, the rules, and two computer games (its best and the easy level). */
void checkCurling( VerdictS &v )
{
    std::printf( "\n=== Curling ===\n" );
    for ( int level : { 2, 0 } )
    {
        const CurlingCheckS r = Curling::simulate( level, 11u + level );
        if ( level == 2 )
        {
            std::printf( "draws: largest miss %.3f m; curl %+.2f / %+.2f m; sweeping +%.2f m; takeout %s; momentum %.3f; "
                         "hog rule %s; counting %s\n",
                         r.m_drawMiss, r.m_curl[0], r.m_curl[1], r.m_sweepGain, r.m_takeout ? "ok" : "FAILS",
                         r.m_momentum, r.m_hogRule ? "ok" : "WRONG", r.m_counting ? "ok" : "WRONG" );
            v.fail( r.m_drawMiss > 0.15f, "curling: a lone draw misses its spot (m)", r.m_drawMiss );
            v.fail( r.m_curl[0] * r.m_curl[1] >= 0.0f, "curling: both turns curl to the same side", r.m_curl[0] );
            v.fail( std::fabs( r.m_curl[0] ) < 0.3f || std::fabs( r.m_curl[0] ) > 2.5f, "curling: curl out of range (m)",
                    r.m_curl[0] );
            v.fail( std::fabs( std::fabs( r.m_curl[0] ) - std::fabs( r.m_curl[1] ) ) > 0.1f,
                    "curling: the turns curl unequally (m)", r.m_curl[0] + r.m_curl[1] );
            v.fail( r.m_sweepGain < 1.0f || r.m_sweepGain > 10.0f, "curling: sweeping gains out of range (m)",
                    r.m_sweepGain );
            v.fail( !r.m_takeout, "curling: a hit does not clear the button", 0.0f );
            v.fail( r.m_momentum < 0.9f || r.m_momentum > 1.01f, "curling: a head-on hit loses or makes momentum",
                    r.m_momentum );
            v.fail( !r.m_hogRule, "curling: hog line rule wrong", 0.0f );
            v.fail( !r.m_counting, "curling: house counted wrong", 0.0f );
        }
        std::printf( "game, second team %s: %d ends, %d:%d, %d points scored; draws %d / %d, median miss %.2f / %.2f m\n",
                     level == 2 ? "at its best" : "on the easy level", r.m_ends, r.m_score[0], r.m_score[1], r.m_inHouse,
                     r.m_draws[0], r.m_draws[1], r.m_drawMedian[0], r.m_drawMedian[1] );
        v.fail( r.m_ends < 4 || r.m_ends > 8, "curling: the game has a wrong number of ends",
                static_cast<float>( r.m_ends ) );
        v.fail( r.m_score[0] + r.m_score[1] != r.m_inHouse, "curling: score and counted ends differ",
                static_cast<float>( r.m_score[0] + r.m_score[1] ) );
        v.fail( r.m_score[0] + r.m_score[1] < 1, "curling: nobody scores in a whole game", 0.0f );
        v.fail( r.m_draws[0] < 4, "curling: the computer hardly draws", static_cast<float>( r.m_draws[0] ) );
        v.fail( r.m_drawMedian[0] > 0.6f, "curling: the best computer draws too far off (m)", r.m_drawMedian[0] );
    }
    checkCurlingHuman( v );   // the coarse human and the venues (CurlingCheck.cpp)
}

/** @brief Every biathlon venue: the lap's length and climbs, the computer athlete's race and pulse. */
void checkBiathlon( VerdictS &v )
{
    std::printf( "\n=== Biathlon ===\n" );
    const std::vector<BiathlonVenueS> &venues = biathlonVenues();
    for ( int i = 0; i < static_cast<int>( venues.size() ); ++i )
    {
        const BiathlonRunS r = Biathlon::simulate( i, true );
        const std::string  name = venues[i].m_name;
        std::printf( "%-12s lap %4.0f m  climb %4.1f m  steepest %4.1f %%  race %6.1f s (skiing %5.1f s, %4.1f km/h)  pulse %3.0f%s\n",
                     name.c_str(), r.m_lap, r.m_climb, r.m_maxGrade * 100.0f, r.m_time, r.m_ski, r.m_meanSpeed * 3.6f, r.m_maxPulse,
                     r.m_finished ? "" : "  not finished" );
        // A super sprint: three laps of 750 m or so, a little over six minutes with two clean shootings.
        v.fail( !r.m_finished, name + ": the computer athlete does not finish", r.m_time );
        v.fail( r.m_lap < 650.0f || r.m_lap > 850.0f, name + ": lap length out of range (m)", r.m_lap );
        v.fail( r.m_maxGrade > 0.22f, name + ": too steep (rise over run)", r.m_maxGrade );
        v.fail( r.m_climb < 4.0f, name + ": no climbs", r.m_climb );
        v.fail( r.m_time < 300.0f || r.m_time > 520.0f, name + ": race time out of range (s)", r.m_time );
        v.fail( r.m_meanSpeed * 3.6f < 18.0f || r.m_meanSpeed * 3.6f > 32.0f, name + ": mean speed out of range (km/h)", r.m_meanSpeed * 3.6f );
        v.fail( r.m_maxPulse > 196.0f, name + ": the pulse goes too high", r.m_maxPulse );
        std::printf( "%-12s snow above the track %+.3f m  tightest bend %.1f m  nearest banner %.1f m\n", name.c_str(),
                     r.m_snowAbove, r.m_minRadius, r.m_crossing );
        v.fail( r.m_snowAbove > 0.0f, name + ": the snow rises above the track (m)", r.m_snowAbove );
        v.fail( r.m_minRadius < 12.0f, name + ": a bend too tight (m)", r.m_minRadius );
        v.fail( r.m_crossing < 1.5f, name + ": the lap runs through the banners (m)", r.m_crossing );
        // The Nordic combined on the same course: whole laps, no range; quicker than the biathlon race.
        const BiathlonRunS n = Biathlon::simulate( i, false, true );
        std::printf( "%-12s Nordic combined race %6.1f s\n", name.c_str(), n.m_time );
        v.fail( !n.m_finished || n.m_time >= r.m_time || n.m_time < 200.0f, name + ": the Nordic combined race (s)", n.m_time );
    }
    // A pursuit: the start delays are in the totals.
    Race race;
    race.start( 1, 400.0f, 1, 1, false, 3u );
    const std::vector<float> delays = { 0.0f, 5.0f, 10.0f, 15.0f, 20.0f, 25.0f, 30.0f, 35.0f, 40.0f, 45.0f };
    race.setPursuit( std::vector<std::string>( 10, "X" ), std::vector<std::string>( 10, "GER" ), delays, { 12.0f } );
    race.humanFinished( 400.0f );
    const int me = race.racerOf( 0 );
    std::printf( "pursuit: the player %.1f s in total (12 s behind at the start), place %d\n", race.total( me ), race.place( 0 ) );
    v.fail( std::fabs( race.total( me ) - 412.0f ) > 0.01f, "pursuit: the start delay is not in the total", race.total( me ) );

    checkBiathlonPlaces( v );   // the venues, the range, the relay and the coarse human (BiathlonCheck.cpp)
}

/** @brief The achievements: given once, kept through the settings file, none in the demo. */
void checkAchievements( VerdictS &v )
{
    std::printf( "\n=== Achievements ===\n" );
    SettingsS s;
    achievementsEnable( false );
    v.fail( unlockAchievement( s, "FIRST_JUMP" ), "achievements: given in the demo", 1.0f );
    achievementsEnable( true );
    v.fail( !unlockAchievement( s, "FIRST_JUMP" ), "achievements: not given", 0.0f );
    v.fail( unlockAchievement( s, "FIRST_JUMP" ), "achievements: given twice", 1.0f );
    v.fail( unlockAchievement( s, "NO_SUCH_THING" ), "achievements: an unknown one given", 1.0f );
    int toast = -1, toasts = 0;
    while ( nextAchievementToast( toast ) ) ++toasts;
    v.fail( toasts != 1, "achievements: not shown exactly once", static_cast<float>( toasts ) );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    v.fail( back.m_achievements.count( "FIRST_JUMP" ) != 1, "achievements: lost in the settings file", 0.0f );
    // Every id once; the nine newer sports each with a win and a feat, German and English text, Steam's API names kept
    // to the scheme (capitals, digits and underscores); every sport's win is there.
    std::set<std::string> seen;
    for ( int i = 0; i < achievementCount(); ++i )
    {
        const AchievementS &a = achievements()[i];
        bool                scheme = a.m_id[0] != '\0';
        for ( const char *p = a.m_id; *p; ++p ) scheme = scheme && ( ( *p >= 'A' && *p <= 'Z' ) || ( *p >= '0' && *p <= '9' ) || *p == '_' );
        v.fail( !scheme, std::string( "achievements: an id is not in capitals and underscores: " ) + a.m_id, static_cast<float>( i ) );
        v.fail( !seen.insert( a.m_id ).second, std::string( "achievements: an id twice: " ) + a.m_id, static_cast<float>( i ) );
        v.fail( !a.m_name[0] || !a.m_nameEn[0] || !a.m_how[0] || !a.m_howEn[0], std::string( "achievements: a text is missing: " ) + a.m_id,
                static_cast<float>( i ) );
    }
    for ( const char *sport : { "SLALOM", "PARALLEL", "SKICROSS", "SPEEDSKATE", "SHORTTRACK", "AERIALS", "MOGULS", "SKIMO", "EISSTOCK" } )
    {
        int n = 0;
        for ( const std::string &id : seen )
            if ( id.compare( 0, std::strlen( sport ), sport ) == 0 && id[std::strlen( sport )] == '_' ) ++n;
        v.fail( !seen.count( std::string( sport ) + "_WIN" ), std::string( "achievements: no win for " ) + sport, 0.0f );
        v.fail( n < 2 || n > 3, std::string( "achievements: not two or three for " ) + sport, static_cast<float>( n ) );
    }
    std::printf( "%d achievements, round trip ok\n", achievementCount() );
}

/** @brief The race module: two players taking turns, a fall in the first run, the standings and the field's times. */
void checkRace( VerdictS &v )
{
    std::printf( "\n=== Race ===\n" );
    Race r;
    r.start( 2, 40.0f, 1, 2, false, 5u );
    const int p0 = r.racerOf( 0 ), p1 = r.racerOf( 1 );
    v.fail( r.field().size() != 12 || p0 < 0 || p1 < 0, "race: the field is not ten and two players",
            static_cast<float>( r.field().size() ) );
    float slowest = 0.0f, fastest = 1e9f;
    for ( const RacerS &c : r.field() )
        if ( c.m_human < 0 && c.m_runs[0] > 0.0f )
        {
            slowest = std::max( slowest, c.m_runs[0] );
            fastest = std::min( fastest, c.m_runs[0] );
        }
    v.fail( fastest < 40.0f * 0.99f || slowest > 40.0f * 1.13f, "race: the normal field's times out of range (s)", fastest );
    v.fail( r.humanUp() != 0 || r.counted() != 0, "race: player one does not start", static_cast<float>( r.humanUp() ) );
    r.humanFinished( 39.0f );
    v.fail( r.humanUp() != 1 || r.run() != 0 || r.counted() != 1, "race: player two is not up after player one",
            static_cast<float>( r.humanUp() ) );
    r.humanFinished( -1.0f );   // player two falls
    v.fail( r.run() != 1 || r.humanUp() != 0, "race: the second run does not start with player one", static_cast<float>( r.run() ) );
    r.humanFinished( 39.5f );   // player two, out, does not start again
    v.fail( !r.finished(), "race: a fallen player starts again", static_cast<float>( r.run() ) );
    v.fail( std::fabs( r.total( p0 ) - 78.5f ) > 1e-3f, "race: player one's total wrong (s)", r.total( p0 ) );
    v.fail( r.place( 1 ) != 0 || r.field()[p1].m_runs[1] >= 0.0f, "race: the fallen player has a place", static_cast<float>( r.place( 1 ) ) );
    const std::vector<int> order = r.standings();
    v.fail( r.total( order.back() ) >= 0.0f, "race: the out are not last", r.total( order.back() ) );
    std::printf( "player one %s place %d, player two out; field %.2f .. %.2f s\n", raceClock( r.total( p0 ) ).c_str(),
                 r.place( 0 ), fastest, slowest );

    // The jumping competition with two players: both in the field, each jump goes to its jumper.
    Hill hill;
    hill.build( hillSpecs()[1] );
    Competition comp;
    comp.start( 1, false, 7u, 2 );
    comp.jumpOthers( hill, 1 );
    JumpReportS a, b;
    a.m_distance = 130.0f;
    b.m_distance = 110.0f;
    ScoreS sa, sb;
    sa.m_total = 140.0f;
    sb.m_total = 100.0f;
    comp.playerJumped( a, sa, 0 );
    comp.playerJumped( b, sb, 1 );
    int humans = 0;
    for ( const CompetitorS &c : comp.field() ) humans += c.m_human >= 0;
    v.fail( humans != 2 || comp.field().size() != 12, "competition: not ten and two players", static_cast<float>( humans ) );
    v.fail( comp.playerPlace( 0 ) >= comp.playerPlace( 1 ), "competition: the better player is not ahead",
            static_cast<float>( comp.playerPlace( 0 ) ) );
    std::printf( "competition with two players: places %d and %d\n", comp.playerPlace( 0 ), comp.playerPlace( 1 ) );
}

/** @brief The settings file: records by name survive a write and a read; old numbered records find their places. */
void checkSettings( VerdictS &v )
{
    std::printf( "\n=== Settings ===\n" );
    const std::string hill0 = hillSpecs()[0].m_name, hillLast = hillSpecs().back().m_name;
    const std::string course1 = downhillCourses()[1].m_name, track5 = bobTracks()[5].m_name;
    // The format until now: records numbered by the place's position in its list (a number past the list is dropped).
    std::istringstream old( "hill=3\nrecord_0=131.5\npoints_0=140.2\nrecord_" + std::to_string( hillSpecs().size() - 1 ) +
                            "=210\ndownhill_best_1=70.25\ndownhill_split_1_2=50.5\nbob_best_5=63.4\nrecord_99=99\n"
                            "record:hill:Zukunftsschanze:distance=88\n" );
    SettingsS s;
    readSettings( old, s );
    const RecordS h0 = s.best( "hill", hill0 ), hl = s.best( "hill", hillLast );
    const RecordS c1 = s.best( "downhill", course1 ), t5 = s.best( "bob", track5 );
    v.fail( s.m_hill != 3, "settings: a plain setting is lost", static_cast<float>( s.m_hill ) );
    v.fail( h0.m_distance != 131.5f, "settings: an old hill record is lost", h0.m_distance );
    v.fail( h0.m_points != 140.2f, "settings: old hill points are lost", h0.m_points );
    v.fail( hl.m_distance != 210.0f, "settings: the last hill's old record is lost", hl.m_distance );
    v.fail( c1.m_time != 70.25f, "settings: an old downhill time is lost", c1.m_time );
    v.fail( c1.m_splits[2] != 50.5f, "settings: an old split time is lost", c1.m_splits[2] );
    v.fail( t5.m_time != 63.4f, "settings: an old bob time is lost", t5.m_time );
    v.fail( s.best( "hill", "Zukunftsschanze" ).m_distance != 88.0f, "settings: a record of an unknown place is lost",
            s.best( "hill", "Zukunftsschanze" ).m_distance );
    v.fail( s.m_records.size() != 5, "settings: records from nowhere", static_cast<float>( s.m_records.size() ) );
    // Written and read again: the same records, under names only.
    std::ostringstream out;
    writeSettings( out, s );
    const std::string  text = out.str();
    std::istringstream again( text );
    SettingsS          s2;
    readSettings( again, s2 );
    bool same = s2.m_records.size() == s.m_records.size();
    for ( const auto &[key, r] : s.m_records )
    {
        const auto it = s2.m_records.find( key );
        same = same && it != s2.m_records.end() && it->second.m_distance == r.m_distance &&
               it->second.m_points == r.m_points && it->second.m_time == r.m_time &&
               it->second.m_splits[2] == r.m_splits[2];
    }
    std::printf( "%d records read from the old format, written and read back %s\n",
                 static_cast<int>( s.m_records.size() ), same ? "unchanged" : "CHANGED" );
    v.fail( !same, "settings: records change when written and read", static_cast<float>( s2.m_records.size() ) );
    v.fail( text.find( "record_" ) != std::string::npos || text.find( "bob_best_" ) != std::string::npos,
            "settings: the old numbered keys are written again", 0.0f );
    // The ski jump's options come back as they were set.
    SettingsS o;
    o.m_flightSlow = 2;
    o.m_gateChoice = true;
    o.m_takeoffRelease = true;
    o.m_guide = false;
    o.m_recap = false;
    o.m_colorBlind = true;
    o.m_music = false;
    o.count( "jumps", 3.0f );
    o.m_design = 5;
    o.logRecord( "hill:Talblick", 90.0f );
    o.logRecord( "hill:Talblick", 95.5f );
    std::ostringstream oo;
    writeSettings( oo, o );
    std::istringstream oi( oo.str() );
    SettingsS o2;
    readSettings( oi, o2 );
    v.fail( o2.m_flightSlow != 2 || !o2.m_gateChoice || !o2.m_takeoffRelease || o2.m_guide || o2.m_recap || !o2.m_colorBlind || o2.m_music || o2.stat( "jumps" ) != 3.0f || o2.m_design != 5 ||
                o2.m_recordLog["hill:Talblick"].size() != 2 || o2.m_recordLog["hill:Talblick"].back() != 95.5f,
            "settings: options, statistics or a record's history are lost",
            static_cast<float>( o2.m_flightSlow ) );
    // The recap after a competition: on out of the box, and on for a file written before it was an option.
    std::istringstream older( "format=2\nhill=1\n" );
    SettingsS          o3;
    readSettings( older, o3 );
    v.fail( !SettingsS{}.m_recap || !o3.m_recap, "settings: the recap after a competition is not on by default", 0.0f );

    // The gamepad: its bindings and the stick's dead zone and sensitivity come back; a binding to a button no action
    // can go on (here the d-pad's down) is not taken.
    SettingsS p;
    p.m_pad = { 9, 6, 13, 15, 7 };
    p.m_deadZone = 25;
    p.m_stickSens = 130;
    std::ostringstream po;
    writeSettings( po, p );
    std::istringstream pi( po.str() + "pad_1=3\npad_sensitivity=400\n" );
    SettingsS          p2;
    readSettings( pi, p2 );
    const bool padSame = p2.m_pad == p.m_pad && p2.m_deadZone == 25 && p2.m_stickSens == 150;
    std::printf( "gamepad bindings, dead zone and sensitivity written and read back %s\n", padSame ? "unchanged" : "CHANGED" );
    v.fail( !padSame, "settings: the gamepad's bindings or its stick are lost", static_cast<float>( p2.m_deadZone ) );
    v.fail( SettingsS{}.m_pad != defaultPad() || SettingsS{}.m_deadZone != 12 || SettingsS{}.m_stickSens != 100,
            "settings: the gamepad is not as it was out of the box", 0.0f );
    std::istringstream twice( "pad_0=9\npad_4=9\n" );   // two actions on one button: back to the buttons out of the box
    SettingsS          p3;
    readSettings( twice, p3 );
    v.fail( p3.m_pad != defaultPad(), "settings: two gamepad actions share a button", static_cast<float>( p3.m_pad[0] ) );

    // The stick out of the box as it always was (12 % dead zone, straight); the sensitivity bends the middle, full
    // deflection stays full.
    const float before = ( 0.5f - 0.12f ) / 0.88f;
    std::printf( "stick at half: %.3f (straight), %.3f (150 %%), %.3f (50 %%)\n", stickAxis( 0.5f, 12, 100 ), stickAxis( 0.5f, 12, 150 ),
                 stickAxis( 0.5f, 12, 50 ) );
    v.fail( std::fabs( stickAxis( 0.5f, 12, 100 ) - before ) > 1e-5f || stickAxis( -0.1f, 12, 100 ) != 0.0f, "settings: the stick's default shape changed",
            stickAxis( 0.5f, 12, 100 ) );
    v.fail( std::fabs( stickAxis( -1.0f, 30, 50 ) + 1.0f ) > 1e-5f || std::fabs( stickAxis( 1.0f, 0, 150 ) - 1.0f ) > 1e-5f,
            "settings: full deflection is not full", stickAxis( 1.0f, 0, 150 ) );
    v.fail( !( stickAxis( 0.3f, 0, 150 ) > 0.4f && stickAxis( 0.3f, 0, 50 ) < 0.2f ), "settings: the sensitivity does not bend the stick",
            stickAxis( 0.3f, 0, 150 ) );

    // The controllers by their names, and the name of the bottom button on each.
    struct PadNameS
    {
        const char *m_name;     ///< as the system gives it
        PadStyleE   m_style;    ///< the kind expected
        const char *m_bottom;   ///< the bottom face button's name expected (German)
    };
    const PadNameS names[] = { { "Wireless Xbox Controller", PadStyleE::XBOX, "A" },
                               { "Xbox Controller", PadStyleE::XBOX, "A" },
                               { "Microsoft X-Box 360 pad", PadStyleE::XBOX, "A" },
                               { "Steam Virtual Gamepad", PadStyleE::XBOX, "A" },
                               { "Steam Deck", PadStyleE::DECK, "A" },
                               { "Wireless Controller", PadStyleE::PLAYSTATION, "Kreuz" },
                               { "DualSense Wireless Controller", PadStyleE::PLAYSTATION, "Kreuz" },
                               { "Sony Interactive Entertainment Wireless Controller", PadStyleE::PLAYSTATION, "Kreuz" },
                               { "PS4 Controller", PadStyleE::PLAYSTATION, "Kreuz" },
                               { "Pro Controller", PadStyleE::NINTENDO, "B" },
                               { "Nintendo Switch Pro Controller", PadStyleE::NINTENDO, "B" } };
    const LangE     lang = language();
    const PadStyleE style = padStyle();
    setLanguage( LangE::DE );
    int wrong = 0;
    for ( const PadNameS &n : names )
    {
        setPadStyle( padStyleOf( n.m_name ) );
        if ( padStyle() != n.m_style || padButtonName( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) != n.m_bottom ) ++wrong;
    }
    setPadStyle( PadStyleE::NINTENDO );
    wrong += padButtonName( GAMEPAD_BUTTON_RIGHT_FACE_RIGHT ) != "A" || triggerName( true ) != "ZR";
    setPadStyle( PadStyleE::PLAYSTATION );
    wrong += padButtonName( GAMEPAD_BUTTON_RIGHT_FACE_UP ) != "Dreieck" || padButtonName( GAMEPAD_BUTTON_LEFT_TRIGGER_1 ) != "L1";
    setLanguage( LangE::EN );
    wrong += padButtonName( GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) != "Square";
    setLanguage( lang );
    setPadStyle( style );
    std::printf( "%d gamepad names told apart, %d wrong\n", static_cast<int>( sizeof( names ) / sizeof( names[0] ) ), wrong );
    v.fail( wrong > 0, "settings: a gamepad's kind or a button's name is wrong", static_cast<float>( wrong ) );
}

}   // namespace

/** @brief The shared framework's checks (CoreCheck.cpp). */
void checkFramework( VerdictS &v );

/** @brief The jumping's hills, the Nordic combined's venues and the coarse human on every hill (JumpCheck.cpp). */
void checkJumpControls( VerdictS &v );

int runSimulation( bool check, const std::string &suite )
{
    SetTraceLogLevel( LOG_WARNING );
    VerdictS   v;
    v.m_check = check;
    const bool all = suite.empty();
    bool known = all || suite == "jumping" || suite == "downhill" || suite == "bob" || suite == "curling" || suite == "settings" ||
                 suite == "race" || suite == "biathlon" || suite == "career" || suite == "party" || suite == "core" || suite == "jumpctl";
    for ( const SportInfoS *s : newSports() ) known = known || ( s->m_suite && suite == s->m_suite );
    if ( !known )
    {
        std::printf( "unknown suite %s (jumping, downhill, bob, curling, settings, race, biathlon, career, core)\n", suite.c_str() );
        return 2;
    }
    if ( all || suite == "jumping" ) checkJumping( v );
    if ( all || suite == "jumping" ) checkTeams( v );
    if ( all || suite == "jumping" ) checkRelease( v );
    if ( all || suite == "jumping" ) checkTraining( v );
    if ( all || suite == "jumping" || suite == "jumpctl" ) checkJumpControls( v );
    if ( all || suite == "downhill" ) checkDownhill( v );
    if ( all || suite == "bob" ) checkBob( v );
    if ( all || suite == "curling" ) checkCurling( v );
    if ( all || suite == "settings" ) checkSettings( v );
    if ( all || suite == "race" ) checkRace( v );
    if ( all || suite == "biathlon" ) checkBiathlon( v );
    if ( all || suite == "career" ) checkCareer( v );
    if ( all || suite == "party" ) checkParty( v );
    if ( all || suite == "settings" ) checkAchievements( v );
    if ( all || suite == "core" ) checkFramework( v );
    // The disciplines in their own files bring their own checks.
    for ( const SportInfoS *s : newSports() )
        if ( s->m_suite && s->m_check && ( all || suite == s->m_suite ) ) s->m_check( v );
    std::printf( "\n%s\n", v.m_failures ? "CHECK FAILED" : "ok" );
    return v.m_failures ? 1 : 0;
}

}   // namespace coldgold
