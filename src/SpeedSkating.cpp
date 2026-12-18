/**
 * @file SpeedSkating.cpp
 * @brief Speed skating: the distances in pairs and the mass start on the outdoor oval; the field, the start, the lane
 *        changes, the sprints' points, the coaches, camera, sound, HUD, the checks' simulation.
 * @author Rene Weller
 */
#include "SpeedSkating.h"

#include "Achievements.h"
#include "Broadcast.h"
#include "Commentary.h"
#include "Highlights.h"

#include "Athletes.h"
#include "Lang.h"
#include "Race.h"
#include "Skating.h"
#include "SkateSites.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr int   FieldPairs = 8;     ///< pairs of a distance's field
constexpr int   MassField = 14;     ///< skaters of the mass start
constexpr int   MassLaps = 16;      ///< its laps
constexpr int   SprintLaps[3] = { 4, 8, 12 };              ///< the intermediate sprints after these laps
constexpr int   SprintPoints[3] = { 3, 2, 1 };             ///< ... their points
constexpr int   FinalPoints[6] = { 60, 40, 20, 10, 6, 3 }; ///< the final sprint's
constexpr float SimStep = 1.0f / 60.0f;                    ///< the hidden races' step (s)
constexpr float PairWideEasy = 1.9f;   ///< a pair's player: how far (m) a fully bad rhythm carries him out of the inner line (easy)
constexpr float PairWideNormal = 2.7f; ///< ... (normal)
constexpr float PairWideHard = 4.8f;   ///< ... (hard: a very bad rhythm reaches the lane's line)
constexpr float PairSafeLine = 3.45f; ///< ... the farthest out the easier levels ever go (the lane's line is at 4.3 m)
constexpr float PairWarnLine = 3.6f;  ///< ... where the hardest level warns before the line

/**
 * @param[in] place  a distance
 * @return its own light: the sprint and the mass start under floodlights, the 1500 m in the evening sun
 */
int ownLight( int place )
{
    switch ( place )
    {
    case SP_500:
    case SP_MASS: return W_NIGHT;
    case SP_1500: return W_SUNSET;
    default: return W_DAY;
    }
}

/**
 * @brief The computer's effort in a pair: all out off the line, then its distance's pace, harder when its legs have
 *        more left than the race still asks of them, easier when less; what is left for the last 200 m.
 * @param[in] place    the distance
 * @param[in] female   the women's
 * @param[in] s        the skater
 * @param[in] finishP  its metres of t to the finish
 * @param[in] clock    seconds since the gun
 * @return 0..1
 */
float aiEffort( int place, bool female, const SkaterS &s, float finishP, float clock )
{
    if ( clock < 4.0f ) return 1.0f;
    const float f = clampf( s.m_p / finishP, 0.0f, 1.0f );
    float       base = 1.0f;
    switch ( place )
    {
    case SP_1000: base = female ? 0.915f : 0.93f; break;
    case SP_1500: base = female ? 0.855f : 0.875f; break;
    case SP_LONG: base = female ? 0.77f : 0.745f; break;
    default: break;
    }
    float e = base + 0.3f * ( s.m_reserve / s.m_reserveMax - ( 0.12f + 0.88f * ( 1.0f - f ) ) );
    // The kick: as long a one as the legs have left for.
    const float toGo = finishP - s.m_p;
    if ( toGo < 220.0f && s.m_reserve > ( 0.05f + 0.9f * toGo / 1000.0f ) * s.m_reserveMax ) e = 1.0f;
    return clampf( e, 0.55f, 1.0f );
}

/**
 * @param[in] level  a computer skater's strength
 * @return its timing's spread against the beat
 */
inline float aiSpread( float level )
{
    return clampf( 0.03f + ( 1.0f - level ) * 0.6f, 0.03f, 0.09f );
}

/**
 * @param[in] place   the distance
 * @param[in] female  the women's
 * @return a player's push as a share of the full power without the sprint: the pace the computer holds over the
 *         distance (the legs hold on to the end), so that tapping steadily finishes without going sour
 */
float humanCruise( int place, bool female )
{
    switch ( place )
    {
    case SP_500: return 1.08f;
    case SP_1000: return 0.97f;
    case SP_1500: return 0.91f;
    case SP_LONG: return female ? 0.775f : 0.79f;
    case SP_TEAM: return female ? 0.87f : 0.82f;   // in the team's draft the same taps go further
    default: return 0.75f;   // the mass start: the pack's steady pace
    }
}

/** @brief Skaters of a team pursuit's team. */
constexpr int TeamSize = 3;
/** @brief Teams in a team pursuit's field. */
constexpr int TeamField = 8;
/** @brief Metres between the skaters of a team at the start. */
constexpr float TeamGap = 1.9f;

/**
 * @brief Puts a team on the oval: three skaters in a line on the inner lane, the first at its start line.
 * @param[in,out] pack      the race
 * @param[in]     o         the oval
 * @param[in]     tFinish   the finish line (team 0 starts and finishes there, team 1 half a lap on)
 * @param[in]     team      0 or 1
 * @param[in]     humanIn   the player skating the first place (-1: the computer's)
 * @param[in]     female    the women's
 * @param[in]     level     the computer's strength
 * @param[in]     goal      metres of t to skate
 * @param[in]     names     names of the three
 * @param[in]     nation    the team's nation (the suits)
 */
void addTeam( PackRace &pack, const OvalS &o, float tFinish, int team, int humanIn, bool female, float level, float goal, const std::string names[TeamSize],
              const std::string &nation )
{
    for ( int i = 0; i < TeamSize; ++i )
    {
        SkaterS s;
        setEngine( s, female, i == 0 && humanIn >= 0 ? 1.0f : level );
        resetSkater( s );
        s.m_name = names[i];
        s.m_nation = humanIn >= 0 && i == 0 ? "" : nation;
        s.m_human = i == 0 ? humanIn : -1;
        s.m_team = team;
        s.m_goal = goal;
        s.m_t0 = team == 0 ? tFinish : wrapT( o, tFinish + 0.5f * o.lap() );
        s.m_p = -TeamGap * static_cast<float>( i );
        s.m_d = 0.85f;
        s.m_stance = StanceE::STAND;
        nationSuit( s.m_nation, s );
        PackAiS ai;
        ai.m_spread = aiSpread( level );
        pack.add( s, ai );
    }
}

/**
 * @brief One step of a pair's race: both skaters' strides and speed, their lines in the lanes, the lane change on the
 *        crossing straight (the one from the inner lane gives way when level), the blocks, the laps and the finish.
 * @param[in,out] r        the pair
 * @param[in]     o        the oval
 * @param[in]     place    the distance
 * @param[in]     female   the women's
 * @param[in]     zone     the crossing zone: from, to (track coordinates)
 * @param[in]     tFinish  the finish line
 * @param[in]     in       the players' controls (by player)
 * @param[in]     demo     the computer skates the players' skaters
 * @param[in,out] rng      randomness
 * @param[in]     dt       seconds
 * @param[in]     body     keep the bodies' state (for drawing)
 * @param[out]    events   what happened
 */
void pairStep( PairRaceS &r, const OvalS &o, int place, bool female, Vector2 zone, float tFinish, const SkateInputS in[2], bool demo, Rng &rng,
               float dt, bool body, std::vector<PairEventS> &events )
{
    r.m_clock += dt;
    const float lap = o.lap();
    for ( int i = 0; i < 2; ++i )
    {
        SkaterS    &s = r.m_sk[i];
        const bool  human = s.m_human >= 0 && !demo;
        const bool  done = s.m_finish >= 0.0f || s.m_out;
        const float t = trackOf( o, s );
        const float k = curveBlend( o, t, 6.0f, 5.0f );
        SkateInputS cmd{};
        if ( done )
        {
            if ( s.m_stance == StanceE::SKATE ) s.m_stance = StanceE::COAST, s.m_stanceTime = 0.0f;
        }
        else if ( human )
        {
            // A player taps; the arms are on the back on the straights unless he sprints (the action held).
            cmd = in[s.m_human];
            s.m_stride.m_tap = true;
            cmd.m_sprint = cmd.m_hold;
            cmd.m_hold = !cmd.m_sprint && k < 0.5f;
        }
        else
        {
            const float effort = aiEffort( place, female, s, r.m_start[i].m_finishP, r.m_clock );
            autoStride( s, effort, k, aiSpread( s.m_level ), rng, cmd );
            cmd.m_hold = k < 0.5f && effort < 0.97f && r.m_clock > 4.0f;
        }
        if ( s.m_stance == StanceE::START && r.m_clock > 0.0f ) s.m_stance = StanceE::SKATE, s.m_stanceTime = 0.0f;
        const float work = s.m_stance == StanceE::SKATE && !done ? strideStep( s, cmd, k, dt ) : 0.0f;
        skateMove( s, work, dt );
        // The lane change: begun on entering the crossing zone, done at its end. The skater from the inner lane gives
        // way to the one from the outer lane when they come level.
        if ( r.m_crossing[i] < 0 && r.m_armed[i] && t > zone.x && t < zone.y && !done )
        {
            r.m_crossing[i] = s.m_lane;
            r.m_armed[i] = false;
            r.m_delay[i] = 0.0f;
            const SkaterS &other = r.m_sk[1 - i];
            if ( s.m_lane == 0 && !other.m_out && other.m_finish < 0.0f && other.m_lane == 1 )
            {
                float g = trackOf( o, other ) - t;
                if ( g > lap * 0.5f ) g -= lap;
                if ( g < -lap * 0.5f ) g += lap;
                if ( g > -3.0f && g < 2.5f )
                {
                    r.m_delay[i] = std::min( 22.0f, ( g + 3.0f ) * 4.0f + 6.0f );
                    s.m_v *= 0.975f;
                    events.push_back( { 0, i } );
                }
            }
        }
        if ( r.m_crossing[i] >= 0 && ( t >= zone.y || t < zone.x ) )
        {
            s.m_lane = 1 - r.m_crossing[i];
            r.m_crossing[i] = -1;
        }
        if ( ovalPart( o, t ) == 3 ) r.m_armed[i] = true;
        float base = 4.0f * s.m_lane;
        if ( r.m_crossing[i] >= 0 )
        {
            const float from = zone.x + r.m_delay[i];
            const float u = smooth01( ( t - from ) / std::max( 10.0f, zone.y - from ) );
            base = lerpf( 4.0f * r.m_crossing[i], 4.0f * ( 1 - r.m_crossing[i] ), u );
        }
        // The line in the lane. The computer holds near the inner edge. A player crosses over on the inner line by
        // himself: his rhythm of strokes in the curve decides how far he is carried wide (a longer path, lost time);
        // the stick into the curve may tighten the line a little, with the risk of the blocks.
        float &dl = r.m_dl[i];
        if ( human && !done )
        {
            if ( inCurve( o, t ) )
            {
                const float slop = clampf( 1.0f - s.m_stride.m_hold, 0.0f, 1.0f );
                const float tighten = std::max( 0.0f, -cmd.m_steer );
                float       want = ( 0.55f + ( s.m_pull < 0.7f ? PairWideEasy : s.m_pull < 0.95f ? PairWideNormal : PairWideHard ) * slop ) * ( 1.0f - 0.85f * tighten );
                want = std::min( want, s.m_pull < 0.95f ? PairSafeLine : 5.2f );   // the easier levels never reach the line
                s.m_dVel = clampf( ( want - dl ) * 1.1f, -0.7f, 0.7f );
            }
            else
            {
                s.m_dVel = clampf( ( 0.8f - dl ) * 0.5f, -0.4f, 0.4f );
                r.m_warned[i] = false;
            }
        }
        else
        {
            const float want = inCurve( o, t + 3.0f ) ? 0.45f : 0.8f;
            s.m_dVel = clampf( ( want - dl ) * 1.2f, -0.6f, 0.6f );
        }
        dl += s.m_dVel * dt;
        r.m_blockCool[i] += dt;
        if ( inCurve( o, t ) && !done )
        {
            // Too far in: a blade clips the rubber blocks.
            if ( dl < 0.2f )
            {
                dl = 0.38f;
                s.m_dVel = 0.0f;
                if ( r.m_blockCool[i] > 1.0f )
                {
                    s.m_spray = 0.0f;
                    s.m_v = std::max( 0.0f, s.m_v - 0.35f );
                    r.m_blockCool[i] = 0.0f;
                    events.push_back( { 1, i } );
                }
            }
            // Nearly out over the lane's line (the hardest level only): a warning first.
            if ( human && dl > PairWarnLine && !r.m_warned[i] )
            {
                r.m_warned[i] = true;
                events.push_back( { 4, i } );
            }
            // Out over the lane's line in a curve: disqualified.
            if ( dl > 4.3f && r.m_crossing[i] < 0 )
            {
                s.m_out = true;
                events.push_back( { 2, i } );
            }
        }
        dl = clampf( dl, 0.12f, 4.6f );
        s.m_d = base + dl;
        advanceOnOval( s, o, dt );
        if ( body )
            updateBody( s, o, cmd.m_hold, dt );
        else
            updateHold( s, o, cmd.m_hold, dt );
        // The lunge: the player's press in the last metres; the computer's just before the line.
        const float toGo = r.m_start[i].m_finishP - s.m_p;
        if ( !done && s.m_lunge < 0.0f )
        {
            if ( human && ( ( cmd.m_press && toGo < 14.0f ) || ( s.m_autoLunge && toGo < 0.30f * std::max( s.m_v, 1.0f ) + 0.4f ) ) ) s.m_lunge = 0.0f;
            if ( !human && toGo < 0.12f * s.m_v + 0.5f ) s.m_lunge = 0.0f;
        }
        // The laps: each pass of the finish line.
        const float first = wrapT( o, tFinish - s.m_t0 );
        const float next = ( first < 1.0f ? lap : first ) + r.m_laps[i] * lap;
        if ( s.m_p >= next && !done )
        {
            r.m_lastLap[i] = r.m_clock - r.m_lapStart[i];
            r.m_lapStart[i] = r.m_clock;
            ++r.m_laps[i];
            events.push_back( { 3, i } );
        }
        // Over the line: the leading blade's tip.
        if ( !done && s.m_p + bladeLead( s ) >= r.m_start[i].m_finishP )
        {
            const float over = s.m_p + bladeLead( s ) - r.m_start[i].m_finishP;
            s.m_finish = r.m_clock - over / std::max( s.m_v, 1.0f );
            s.m_stance = StanceE::COAST;
            s.m_stanceTime = 0.0f;
        }
    }
}

/**
 * @brief Puts a pair on its start lines.
 * @param[in,out] r         the pair (its skaters' engines and looks set)
 * @param[in]     o         the oval
 * @param[in]     distance  metres
 * @param[in]     tFinish   the finish line
 */
void pairOnLine( PairRaceS &r, const OvalS &o, float distance, float tFinish )
{
    const LaneStartS a = SpeedSkating::laneStart( o, distance, tFinish, 0 ), b = SpeedSkating::laneStart( o, distance, tFinish, 1 );
    // The inner starter is the one whose walk back from the line ends in the inner lane.
    r.m_start[0] = a.m_lane == 0 ? a : b;
    r.m_start[1] = a.m_lane == 0 ? b : a;
    for ( int i = 0; i < 2; ++i )
    {
        SkaterS &s = r.m_sk[i];
        resetSkater( s );
        s.m_t0 = r.m_start[i].m_t0;
        s.m_lane = i;
        s.m_d = 4.0f * i + 0.8f;
        r.m_crossing[i] = -1;
        r.m_armed[i] = true;
        r.m_delay[i] = 0.0f;
        r.m_dl[i] = 0.8f;
        r.m_laps[i] = 0;
        r.m_lapStart[i] = 0.0f;
        r.m_lastLap[i] = 0.0f;
        r.m_blockCool[i] = 9.0f;
        r.m_warned[i] = false;
    }
    r.m_clock = 0.0f;
}

}   // namespace

// ---- The distances ----

std::string SpeedSkating::recordKey( int place, bool female )
{
    static const char *const names[SpeedPlaces] = { "500 m", "1000 m", "1500 m", "5000 m", "Massenstart", "Teamverfolgung" };
    if ( place == SP_LONG && female ) return "3000 m (F)";
    return std::string( names[std::clamp( place, 0, SpeedPlaces - 1 )] ) + ( female ? " (F)" : "" );
}

float SpeedSkating::distanceOf( int place, bool female )
{
    switch ( place )
    {
    case SP_500: return 500.0f;
    case SP_1000: return 1000.0f;
    case SP_1500: return 1500.0f;
    case SP_LONG: return female ? 3000.0f : 5000.0f;
    case SP_TEAM: return ( female ? 6.0f : 8.0f ) * 400.0f;
    default: return MassLaps * 400.0f;
    }
}

LaneStartS SpeedSkating::laneStart( const OvalS &o, float distance, float tFinish, int lane )
{
    // Walk back from the finish along the lanes' measured lines (half a metre in from the lane's inner edge), changing
    // lane at the middle of every crossing zone, until the distance is skated.
    const float L = o.m_straight, C = o.curve();
    const float mid = L + C + 55.0f;
    const float step = 0.02f;
    LaneStartS  r;
    float       t = tFinish;
    int         now = lane;
    while ( r.m_skated < distance )
    {
        const float before = t;
        t = wrapT( o, t - step );
        r.m_finishP += step;
        r.m_skated += step * ovalStretch( o, t, 0.5f + 4.0f * now );
        if ( before >= mid && t < mid )
        {
            now = 1 - now;
            ++r.m_crossings;
        }
    }
    r.m_t0 = t;
    r.m_lane = now;
    return r;
}

// ---- The check ----

SpeedCheckS SpeedSkating::simulate( int place, bool female )
{
    SpeedCheckS out;
    const OvalS o = longOval();
    const float L = o.m_straight, C = o.curve(), tF = L - 10.0f;
    const Vector2 zone = { L + C + 20.0f, L + C + 90.0f };
    const float distance = distanceOf( place, female );
    out.m_laps = distance / o.lap();
    Rng rng( 4242u + static_cast<unsigned>( place ) );
    std::vector<PairEventS> events;
    const SkateInputS none[2] = {};
    if ( place != SP_MASS )
    {
        const LaneStartS a = laneStart( o, distance, tF, 0 ), b = laneStart( o, distance, tF, 1 );
        out.m_crossings = a.m_crossings;
        out.m_skated[0] = a.m_lane == 0 ? a.m_skated : b.m_skated;
        out.m_skated[1] = a.m_lane == 0 ? b.m_skated : a.m_skated;
        float stagger = ( a.m_lane == 0 ? b.m_t0 - a.m_t0 : a.m_t0 - b.m_t0 );
        if ( stagger > o.lap() * 0.5f ) stagger -= o.lap();
        if ( stagger < -o.lap() * 0.5f ) stagger += o.lap();
        out.m_stagger = stagger;
        // The best against the best; then the hard field's slowest.
        for ( int run = 0; run < 2; ++run )
        {
            PairRaceS r;
            for ( int i = 0; i < 2; ++i )
            {
                setEngine( r.m_sk[i], female, run == 0 ? 1.0f : 0.945f );
                r.m_sk[i].m_human = -1;
            }
            pairOnLine( r, o, distance, tF );
            for ( int i = 0; i < 2; ++i ) r.m_sk[i].m_stance = StanceE::SKATE;
            float split = 0.0f;
            while ( r.m_clock < 900.0f && ( r.m_sk[0].m_finish < 0.0f || r.m_sk[1].m_finish < 0.0f ) && !r.m_sk[0].m_out && !r.m_sk[1].m_out )
            {
                pairStep( r, o, place, female, zone, tF, none, false, rng, SimStep, false, events );
                if ( split == 0.0f && r.m_laps[0] > 0 ) split = r.m_lastLap[0];
                if ( run == 0 && r.m_sk[0].m_sour && out.m_sourAt >= 1.0f ) out.m_sourAt = r.m_sk[0].m_p / r.m_start[0].m_finishP;
            }
            if ( run == 0 ) out.m_split = split;
            const float best = std::min( r.m_sk[0].m_finish, r.m_sk[1].m_finish );
            if ( run == 0 )
            {
                out.m_best = best;
                out.m_reserve = r.m_sk[0].m_reserve / r.m_sk[0].m_reserveMax;
                out.m_onBeat = r.m_sk[0].m_stride.m_pushes > 0 ? static_cast<float>( r.m_sk[0].m_stride.m_onBeat ) / r.m_sk[0].m_stride.m_pushes : 0.0f;
            }
            else
                out.m_slowest = std::max( r.m_sk[0].m_finish, r.m_sk[1].m_finish );
        }
        return out;
    }
    // The mass start: the whole pack, the sprints' points.
    PackRace pack;
    pack.start( o, false, MassLaps * o.lap(), 77u + ( female ? 1u : 0u ) );
    pack.setPace( 0.64f, 0.68f, 0.76f, 0.3f );
    const std::vector<AthleteS> names = pickAthletes( female, MassField, 31u );
    for ( int i = 0; i < MassField; ++i )
    {
        SkaterS s;
        setEngine( s, female, 1.0f - 0.004f * i );
        resetSkater( s );
        s.m_name = names[i].m_name;
        s.m_t0 = tF;
        s.m_p = -1.6f * ( i / 7 );
        s.m_d = 0.6f + 1.05f * ( i % 7 );
        s.m_stance = StanceE::SKATE;
        PackAiS ai;
        ai.m_line = 0.5f + 0.4f * ( i % 3 );
        ai.m_attack = 0.86f + 0.01f * ( i % 8 );
        ai.m_aggression = 0.3f + 0.05f * ( i % 10 );
        ai.m_sprinter = i % 5 == 2;
        pack.add( s, ai );
    }
    std::vector<PackEventS> pev;
    std::vector<int>        sprint[3];
    std::vector<int>        laps( MassField, 0 );
    while ( pack.clock() < 900.0f && !pack.allDone() )
    {
        float lead = 0.0f;
        for ( const SkaterS &s : pack.skaters() ) lead = std::max( lead, s.m_p );
        const float into = std::fmod( lead, o.lap() );
        const int   lapNo = static_cast<int>( lead / o.lap() );
        pack.setSprint( ( lapNo + 1 == 4 || lapNo + 1 == 8 || lapNo + 1 == 12 ) && into > o.lap() - 300.0f );
        pack.step( none, SimStep, false, pev );
        for ( int i = 0; i < MassField; ++i )
        {
            const int now = static_cast<int>( std::floor( pack.skaters()[i].m_p / o.lap() ) );
            while ( laps[i] < now )
            {
                ++laps[i];
                for ( int k = 0; k < 3; ++k )
                    if ( laps[i] == SprintLaps[k] ) sprint[k].push_back( i );
            }
        }
    }
    std::vector<int> points( MassField, 0 );
    for ( int k = 0; k < 3; ++k )
        for ( int j = 0; j < 3 && j < static_cast<int>( sprint[k].size() ); ++j ) points[sprint[k][j]] += SprintPoints[j];
    const std::vector<int> order = pack.order();
    for ( int j = 0; j < 6 && j < static_cast<int>( order.size() ); ++j ) points[order[j]] += FinalPoints[j];
    out.m_best = pack.skaters()[order[0]].m_finish;
    out.m_slowest = 0.0f;
    for ( const SkaterS &s : pack.skaters() ) out.m_slowest = std::max( out.m_slowest, s.m_finish );
    for ( int p : points ) out.m_points += p;
    out.m_ranked = static_cast<int>( order.size() );
    // The sprints' points went to the first three over each line, and the final's to the first six.
    out.m_pointsOk = sprint[0].size() >= 3 && sprint[1].size() >= 3 && sprint[2].size() >= 3 && points[order[0]] >= 60;
    out.m_reserve = pack.skaters()[order[0]].m_reserve / pack.skaters()[order[0]].m_reserveMax;
    return out;
}

SpeedCheckS SpeedSkating::simulateTeam( bool female, float level, unsigned seed )
{
    SpeedCheckS out;
    const OvalS o = longOval();
    const float goal = ( female ? 6.0f : 8.0f ) * o.lap();
    PackRace    pack;
    pack.start( o, false, goal, seed );
    pack.setTeams( true );
    const std::string names[TeamSize] = { "A", "B", "C" };
    addTeam( pack, o, o.m_straight - 10.0f, 0, -1, female, level, goal, names, "NED" );
    for ( SkaterS &s : pack.skaters() ) s.m_stance = StanceE::SKATE;
    std::vector<PackEventS> events;
    const SkateInputS       none[2] = {};
    int                     changes = 0;
    out.m_sourAt = 1.0f;
    while ( pack.clock() < 900.0f && pack.teamTime( 0 ) < 0.0f )
    {
        events.clear();
        pack.step( none, SimStep * 2.0f, false, events );
        for ( const PackEventS &e : events ) changes += e.m_kind == 4 ? 1 : 0;
        for ( const SkaterS &s : pack.skaters() )
            if ( s.m_sour ) out.m_sourAt = std::min( out.m_sourAt, s.m_p / goal );
    }
    out.m_best = pack.teamTime( 0 );
    out.m_laps = goal / o.lap();
    out.m_crossings = changes;
    float last = 1e9f;
    for ( const SkaterS &s : pack.skaters() ) last = std::min( last, s.m_reserve / s.m_reserveMax );
    out.m_reserve = last;
    return out;
}

// ---- The sport ----

int speedSkatingLight( int place )
{
    // The classic oval keeps the light of its distances; the other venues have their own (indoors: plain day).
    const int         sites = static_cast<int>( longSites().size() );
    const SkateSiteS &site = longSites()[static_cast<size_t>( std::clamp( place / SpeedPlaces, 0, sites - 1 ) )];
    return site.m_classic ? ownLight( std::clamp( place, 0, SpeedPlaces * sites - 1 ) % SpeedPlaces ) : site.m_weather;
}

DrillTryS judgeSkateDrill( float time, bool reached, int pushes, int onBeat )
{
    DrillTryS t;
    t.m_value = reached ? time : SkateDrillLimit;
    t.m_perfect = reached && pushes >= 4 && onBeat == pushes;
    t.m_quality = pushes > 0 ? static_cast<float>( onBeat ) / static_cast<float>( pushes ) : 0.0f;
    if ( !reached ) t.m_quality *= 0.3f;
    const std::string beat = std::to_string( onBeat ) + L( " von ", " of " ) + std::to_string( pushes ) + L( " Schritten im Takt", " strokes on the beat" );
    t.m_text = reached ? number( time, 2 ) + " s  \xC2\xB7  " + beat
                       : std::string( L( "Nicht angekommen  \xC2\xB7  ", "Did not get there  \xC2\xB7  " ) ) + beat;
    return t;
}

namespace
{

/**
 * @brief A skater that pushes in turn, each push a share of the beat after its time (the start drill's checks).
 * @param[in]  s      the skater
 * @param[in]  late   the share of the beat (0 exactly on it)
 * @param[in]  curve  the skater is in a curve (0 .. 1: the beat is quicker there)
 * @param[out] out    the triggers
 */
void beatPilot( const SkaterS &s, float late, float curve, SkateInputS &out )
{
    const StrideS &st = s.m_stride;
    out = SkateInputS{};
    for ( int f = 0; f < 2; ++f )
        if ( st.m_foot[f].m_state == FootE::DRIVE ) ( f == 0 ? out.m_pushL : out.m_pushR ) = 1.0f;
    const int next = st.m_last == 1 ? 0 : 1;
    if ( st.m_foot[next].m_state != FootE::DRIVE && st.m_armed[next] && st.m_since >= strideBeat( s.m_v, curve ) * ( 1.0f + late ) )
        ( next == 0 ? out.m_pushL : out.m_pushR ) = 1.0f;
}

}   // namespace

DrillTryS SpeedSkating::simulateDrill( float late )
{
    const OvalS   o = longOval();
    const float   tF = o.m_straight - 10.0f;
    const Vector2 zone = { o.m_straight + o.curve() + 20.0f, o.m_straight + o.curve() + 90.0f };
    PairRaceS     r;
    for ( int i = 0; i < 2; ++i )
    {
        setEngine( r.m_sk[i], false, i == 0 ? 1.0f : 0.95f );
        r.m_sk[i].m_human = i == 0 ? 0 : -1;
        r.m_sk[i].m_stride.m_window = 0.14f;
    }
    pairOnLine( r, o, 500.0f, tF );
    for ( SkaterS &s : r.m_sk )
    {
        s.m_stance = StanceE::START;
        s.m_stride.m_window = 0.14f;
        s.m_pull = 0.8f;
    }
    Rng                     rng( 99u );
    std::vector<PairEventS> events;
    float                   at = SkateDrillLimit;
    bool                    reached = false;
    while ( r.m_clock < SkateDrillLimit && !r.m_sk[0].m_out )
    {
        SkateInputS in[2] = {};
        if ( late > -1.0f && r.m_clock > 0.0f ) beatPilot( r.m_sk[0], late, curveBlend( o, trackOf( o, r.m_sk[0] ), 6.0f, 5.0f ), in[0] );
        pairStep( r, o, SP_500, false, zone, tF, in, false, rng, SimStep, false, events );
        if ( r.m_sk[0].m_p >= SkateDrillMetres )
        {
            reached = true;
            at = r.m_clock;
            break;
        }
    }
    const StrideS &st = r.m_sk[0].m_stride;
    return judgeSkateDrill( at, reached, st.m_pushes, st.m_onBeat );
}

HumanRunS SpeedSkating::simulateHuman( int place, bool female, int difficulty, float error, float miss, float sprintMetres, unsigned seed )
{
    HumanRunS     out;
    const OvalS   o = longOval();
    const float   L = o.m_straight, C = o.curve(), tF = L - 10.0f;
    const Vector2 zone = { L + C + 20.0f, L + C + 90.0f };
    const float   distance = distanceOf( place, female );
    const float   best = difficulty == 0 ? 0.935f : difficulty == 1 ? 0.97f : 1.0f;
    const float   window = difficulty == 0 ? 0.20f : difficulty == 1 ? 0.14f : 0.10f;
    const float   pull = difficulty == 0 ? 0.55f : difficulty == 1 ? 0.8f : 1.0f;
    Rng           rng( seed );
    TapPilotS     pilot;
    pilot.m_error = error;
    pilot.m_miss = miss;
    if ( place == SP_TEAM )
    {
        // Two teams of three, the player leading his: the computer's teams alone give the field's best and last.
        const float goal = distance;
        for ( int end = 0; end < 2; ++end )
        {
            const SpeedCheckS t = simulateTeam( female, end == 0 ? best : best - 0.055f, 500u + seed );
            ( end == 0 ? out.m_best : out.m_last ) = t.m_best;
        }
        PackRace pack;
        pack.start( o, false, goal, 91u + seed );
        pack.setTeams( true );
        pack.setHelp( difficulty == 0, difficulty );
        pack.setTeamPace( female ? 0.74f : 0.78f );
        const std::string names[TeamSize] = { "A", "B", "C" };
        addTeam( pack, o, tF, 0, 0, female, best - 0.02f, goal, names, "GER" );
        addTeam( pack, o, tF, 1, -1, female, best - 0.0275f, goal, names, "NED" );
        for ( SkaterS &k : pack.skaters() )
        {
            k.m_stance = StanceE::SKATE;
            k.m_stride.m_window = window;
            k.m_pull = 1.0f;
            k.m_cruise = humanCruise( SP_TEAM, female );
            k.m_autoLunge = k.m_human >= 0 && difficulty == 0;
        }
        std::vector<PackEventS> pev;
        SkateInputS             in[2] = {};
        PassPilotS              passer;
        passer.m_error = error;
        while ( pack.clock() < 1400.0f && pack.teamTime( 0 ) < 0.0f && !pack.skaters()[0].m_out )
        {
            const SkaterS &me = pack.skaters()[0];
            const float    toGo = goal - me.m_p;
            const bool     sprint = sprintMetres < 0.0f || toGo < sprintMetres;
            tapPilot( me, pilot, rng, curveBlend( o, trackOf( o, me ), 6.0f, 5.0f ), sprint, SimStep, in[0] );
            in[0].m_press = pilot.m_miss <= 1.5f && passPilot( pack.cueOf( 0 ), passer, rng );
            pack.step( in, SimStep, false, pev );
            for ( const PackEventS &e : pev ) out.m_dlMax += e.m_kind == 4 && e.m_a == 0 ? 1.0f : 0.0f;
            pev.clear();
        }
        out.m_time = std::max( 0.0f, pack.teamTime( 0 ) );
        out.m_finished = out.m_time > 0.0f;
        out.m_onBeat = pack.skaters()[0].m_stride.m_pushes > 0 ? static_cast<float>( pack.skaters()[0].m_stride.m_onBeat ) / pack.skaters()[0].m_stride.m_pushes : 0.0f;
        out.m_rank = 1;
        if ( out.m_finished )
            for ( int i = 0; i < 7; ++i )
                if ( out.m_best + ( out.m_last - out.m_best ) * static_cast<float>( i ) / 6.0f < out.m_time ) ++out.m_rank;
        if ( !out.m_finished ) out.m_rank = 8;
        return out;
    }
    if ( place == SP_MASS )
    {
        // The pack: the player among fourteen, sat in the middle of the grid.
        PackRace pack;
        pack.start( o, false, MassLaps * o.lap(), 77u + seed );
        pack.setPace( 0.64f, 0.68f, 0.76f, 0.3f );
        const std::vector<AthleteS> names = pickAthletes( female, MassField, 31u );
        for ( int i = 0; i < MassField; ++i )
        {
            SkaterS s;
            const float level = best - 0.055f * static_cast<float>( i ) / static_cast<float>( MassField - 1 );
            setEngine( s, female, i == 6 ? 1.0f : level );
            resetSkater( s );
            s.m_name = names[i].m_name;
            s.m_human = i == 6 ? 0 : -1;
            s.m_t0 = tF;
            s.m_p = -1.7f * static_cast<float>( i / 7 );
            s.m_d = 0.6f + 1.05f * static_cast<float>( i % 7 );
            s.m_stance = StanceE::SKATE;
            s.m_stride.m_window = window;
            s.m_pull = i == 6 ? pull : 1.0f;
            s.m_cruise = humanCruise( SP_MASS, female );
            s.m_autoLunge = i == 6 && difficulty == 0;
            PackAiS ai;
            ai.m_line = 0.5f + 0.4f * static_cast<float>( i % 3 );
            ai.m_attack = 0.84f + 0.11f * rng.uniform();
            ai.m_aggression = 0.2f + 0.6f * rng.uniform();
            ai.m_spread = aiSpread( level );
            ai.m_sprinter = i != 6 && rng.uniform() < 0.3f;
            pack.add( s, ai );
        }
        std::vector<PackEventS> pev;
        SkateInputS             in[2] = {};
        pack.setHelp( difficulty == 0, difficulty );
        PassPilotS passer;
        passer.m_error = error;
        while ( pack.clock() < 1400.0f && !pack.allDone() )
        {
            float lead = 0.0f;
            for ( const SkaterS &k : pack.skaters() ) lead = std::max( lead, k.m_p );
            const int lapNo = static_cast<int>( lead / o.lap() );
            pack.setSprint( ( lapNo + 1 == 4 || lapNo + 1 == 8 || lapNo + 1 == 12 ) && std::fmod( lead, o.lap() ) > o.lap() - 300.0f );
            const SkaterS &me = pack.skaters()[6];
            const float    toGo = pack.finishP() - me.m_p;
            const bool     sprint = sprintMetres < 0.0f || toGo < sprintMetres;
            tapPilot( me, pilot, rng, curveBlend( o, trackOf( o, me ), 6.0f, 5.0f ), sprint, SimStep, in[0] );
            in[0].m_press = pilot.m_miss <= 1.5f && passPilot( pack.cueOf( 6 ), passer, rng );
            pack.step( in, SimStep, false, pev );
        }
        const SkaterS &me = pack.skaters()[6];
        out.m_finished = me.m_finish >= 0.0f;
        out.m_out = me.m_out;
        out.m_time = out.m_finished ? me.m_finish : 0.0f;
        const std::vector<int> order = pack.order();
        for ( size_t k = 0; k < order.size(); ++k )
            if ( order[k] == 6 ) out.m_rank = static_cast<int>( k ) + 1;
        out.m_onBeat = me.m_stride.m_pushes > 0 ? static_cast<float>( me.m_stride.m_onBeat ) / me.m_stride.m_pushes : 0.0f;
        return out;
    }
    // The field: the computer's best and last on this level (a pair each: two skaters of the same strength).
    for ( int end = 0; end < 2; ++end )
    {
        const float level = end == 0 ? best : best - 0.055f;
        PairRaceS   r;
        for ( int i = 0; i < 2; ++i )
        {
            setEngine( r.m_sk[i], female, level );
            r.m_sk[i].m_human = -1;
        }
        pairOnLine( r, o, distance, tF );
        for ( SkaterS &s : r.m_sk ) s.m_stance = StanceE::SKATE;
        std::vector<PairEventS> events;
        const SkateInputS       none[2] = {};
        Rng                     fieldRng( 4242u + static_cast<unsigned>( place ) );
        while ( r.m_clock < 900.0f && ( r.m_sk[0].m_finish < 0.0f || r.m_sk[1].m_finish < 0.0f ) )
            pairStep( r, o, place, female, zone, tF, none, false, fieldRng, SimStep * 2.0f, false, events );
        ( end == 0 ? out.m_best : out.m_last ) = 0.5f * ( r.m_sk[0].m_finish + r.m_sk[1].m_finish );
    }
    // The player in the inner lane against a computer skater of the field's middle.
    PairRaceS r;
    setEngine( r.m_sk[0], female, 1.0f );
    setEngine( r.m_sk[1], female, best - 0.0275f );
    r.m_sk[0].m_human = 0;
    r.m_sk[1].m_human = -1;
    pairOnLine( r, o, distance, tF );
    for ( SkaterS &s : r.m_sk ) s.m_stance = StanceE::SKATE;
    SkaterS &me = r.m_sk[0];
    me.m_stride.m_window = window;
    me.m_pull = pull;
    me.m_cruise = humanCruise( place, female );
    me.m_autoLunge = difficulty == 0;
    std::vector<PairEventS> events;
    SkateInputS             in[2] = {};
    while ( r.m_clock < 900.0f && me.m_finish < 0.0f && !me.m_out )
    {
        const float toGo = r.m_start[0].m_finishP - me.m_p;
        const bool  sprint = sprintMetres < 0.0f || toGo < sprintMetres;
        tapPilot( me, pilot, rng, curveBlend( o, trackOf( o, me ), 6.0f, 5.0f ), sprint, SimStep, in[0] );
        pairStep( r, o, place, female, zone, tF, in, false, rng, SimStep, false, events );
        out.m_dlMax = std::max( out.m_dlMax, r.m_dl[0] );
        for ( const PairEventS &e : events )
            if ( e.m_kind == 4 && e.m_who == 0 ) out.m_warned = true;
        events.clear();
    }
    out.m_finished = me.m_finish >= 0.0f;
    out.m_out = me.m_out;
    out.m_time = out.m_finished ? me.m_finish : 0.0f;
    out.m_onBeat = me.m_stride.m_pushes > 0 ? static_cast<float>( me.m_stride.m_onBeat ) / me.m_stride.m_pushes : 0.0f;
    // His place among the sixteen: the computer's fifteen run evenly from the best to the last.
    out.m_rank = 1;
    if ( out.m_finished )
        for ( int i = 0; i < 15; ++i )
            if ( out.m_best + ( out.m_last - out.m_best ) * static_cast<float>( i ) / 14.0f < out.m_time ) ++out.m_rank;
    if ( !out.m_finished ) out.m_rank = 16;
    return out;
}

SpeedSkating::SpeedSkating( SportContextS &c, int place )
{
    m_drill = c.m_drill;
    // A place is a venue and a distance in one number (SkateSites.h): the old places, the distances alone, are the
    // classic venue's.
    const int sites = static_cast<int>( longSites().size() );
    m_site = std::clamp( place / SpeedPlaces, 0, sites - 1 );
    m_place = std::clamp( place, 0, SpeedPlaces * sites - 1 ) % SpeedPlaces;
    const SkateSiteS &site = longSites()[m_site];
    if ( m_drill && ( m_place == SP_MASS || m_place == SP_TEAM ) ) m_place = SP_500;   // the drill is a start: it needs a pair, not the pack
    m_mass = m_place == SP_MASS;
    m_team = m_place == SP_TEAM;
    m_packed = m_mass || m_team;
    if ( m_drill && m_team ) m_place = SP_500, m_team = m_packed = false;
    m_female = c.m_settings.m_female;
    m_distance = distanceOf( m_place, m_female );
    m_assistPass = assist( c, AssistE::SECOND );
    setSkatingTutorialMode( m_team ? 2 : m_mass ? 1 : 0 );
    m_title = m_mass ? std::string( L( "Massenstart", "Mass start" ) )
              : m_team ? std::string( L( "Teamverfolgung ", "Team pursuit " ) ) + std::to_string( static_cast<int>( m_distance / 400.0f ) ) + L( " Runden", " laps" )
                       : std::to_string( static_cast<int>( m_distance ) ) + " m";
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    if ( m_drill ) m_players = 1;
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_assistLunge = assist( c, AssistE::LUNGE );
    m_demo = c.m_launch.m_demo;
    m_event = c.m_event;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    if ( c.m_launch.m_tv ) m_view = 1;   // --tv: the television's tracking camera from the start
    m_design = c.m_settings.m_design;
    m_gamepad = c.m_gamepad;
    m_rng.reseed( static_cast<unsigned>( GetTime() * 1000.0 ) + 7u + static_cast<unsigned>( m_place ) * 131u );
    if ( m_demo || c.m_launch.m_quitAfter > 0.0f ) m_rng.reseed( 1234u + static_cast<unsigned>( m_place ) );
    if ( c.m_weatherSeed ) m_rng.reseed( c.m_weatherSeed + static_cast<unsigned>( m_place ) * 131u );   // a day's challenge: the same field
    m_oval = longOval();
    const float L = m_oval.m_straight, C = m_oval.curve();
    m_tFinish = L - 10.0f;
    m_crossFrom = L + C + 20.0f;
    m_crossTo = L + C + 90.0f;
    // The classic oval keeps the light of its distances; the other venues have their own, indoors the hall's.
    const int  weather = site.m_classic ? weatherOf( c, ownLight( m_place ) ) : weatherOf( c, site.m_weather );
    m_indoor = !site.m_classic && site.m_hall != HallKindE::OPEN_AIR;
    m_night = !m_indoor && weather == W_NIGHT;
    if ( m_night ) commentary().venue( VenueE::NIGHT );   // under the lights: the electronic beat
    // The lines on the ice: the finish across both lanes; the start lines of the distances in each lane.
    std::vector<CrossLineS> lines;
    lines.push_back( { m_tFinish, 0.0f, 8.0f, 0.10f, { 200, 30, 36, 255 } } );
    if ( m_team ) lines.push_back( { wrapT( m_oval, m_tFinish + 0.5f * m_oval.lap() ), 0.0f, 8.0f, 0.10f, { 200, 30, 36, 255 } } );   // the second team's line
    for ( float dist : { 500.0f, 1000.0f, 1500.0f } )
        for ( int lane = 0; lane < 2; ++lane )
        {
            const LaneStartS s = laneStart( m_oval, dist, m_tFinish, lane );
            lines.push_back( { s.m_t0, 4.0f * s.m_lane + 0.05f, 4.0f * s.m_lane + 3.95f, 0.05f, { 30, 32, 40, 255 } } );
        }
    const std::string title = std::string( coldgold::L( "Eisschnelllauf \xC2\xB7 ", "Speed skating \xC2\xB7 " ) ) + m_title;
    if ( site.m_classic )
    {
        m_light = lightPreset( weather );
        m_venue.buildLong( m_oval, lines, 3u + static_cast<unsigned>( m_place ), m_night );
        m_venue.buildTv( m_oval, m_tFinish, title );
        setIcePace( 1.0f );
    }
    else
    {
        m_venue.buildLongSite( site, m_oval, lines, 11u + static_cast<unsigned>( m_site ) * 7u, m_night, siteQuality( c.m_settings.m_graphics ) );
        m_light = m_venue.hallLight( m_indoor ? -1 : weather );
        m_venue.buildTv( m_oval, m_tFinish, title, site.m_hall != HallKindE::CLUB );
        setIcePace( siteIcePace( site ) );
    }
    m_meshes.build();
    placeCoaches();
    newRace();
    c.m_audio.setWind( 0.0f, 0.0f );
}

SpeedSkating::~SpeedSkating()
{
    setIcePace( 1.0f );
    m_venue.unload();
    m_meshes.unload();
}

void SpeedSkating::placeCoaches()
{
    m_coaches.clear();
    int k = 0;
    for ( const auto &[at, look] : m_venue.coachSpots() )
    {
        CoachS co;
        co.m_pos = at;
        co.m_yaw = std::atan2( look.x - at.x, look.z - at.z );
        co.m_body = k++ % 3 == 1 ? 1 : 0;
        m_coaches.push_back( co );
    }
}

SkaterS *SpeedSkating::skaterOf( int human )
{
    if ( m_packed )
    {
        for ( SkaterS &s : m_pack.skaters() )
            if ( s.m_human == human ) return &s;
        return nullptr;
    }
    for ( SkaterS &s : m_duo.m_sk )
        if ( s.m_human == human ) return &s;
    return nullptr;
}

const SkaterS *SpeedSkating::skaterOf( int human ) const
{
    return const_cast<SpeedSkating *>( this )->skaterOf( human );
}

void SpeedSkating::say( const std::string &text, int player )
{
    m_message = text;
    m_messageTime = 0.0f;
    m_messageFor = player;
}

void SpeedSkating::newRace()
{
    m_field.clear();
    m_ring.clear();
    m_closeReady = false;
    m_replayT = -1.0f;
    m_lungeNoted[0] = m_lungeNoted[1] = m_curveNoted[0] = m_curveNoted[1] = false;
    m_phase = PhaseE::INTRO;
    m_phaseTime = 0.0f;
    if ( !m_drill ) commentary().go( GoE::MARKS );
    m_raceTime = 0.0f;
    m_counted = false;
    m_newBest[0] = m_newBest[1] = false;
    m_falseStarts[0] = m_falseStarts[1] = 0;
    m_sprintsDone = 0;
    for ( auto &v : m_sprintOrder ) v.clear();
    m_message.clear();
    m_messageTime = -1.0f;
    if ( m_team )
    {
        newTeams();
        lineUp();
        return;
    }
    // The field: invented skaters, the best of them as strong as the difficulty asks, the rest a few per cent behind.
    const int  total = m_mass ? MassField : 2 * FieldPairs;
    const int  others = total - m_players;
    const float best = m_difficulty == 0 ? 0.935f : m_difficulty == 1 ? 0.97f : 1.0f;
    // Who of them is how strong follows the nations' strength on the long track (with chance).
    const unsigned        pick = m_rng.below( 100000 ) + 3u;
    std::vector<AthleteS> names = pickAthletes( m_female, others, pick );
    orderByNation( names, NationSportE::LONG_TRACK, pick );
    std::vector<SpeedEntryS> comp;
    for ( int i = 0; i < others; ++i )
    {
        SpeedEntryS e;
        e.m_name = names[i].m_name;
        e.m_nation = names[i].m_nation;
        e.m_level = best - 0.055f * static_cast<float>( i ) / std::max( 1, others - 1 ) + m_rng.range( -0.004f, 0.004f );
        comp.push_back( e );
    }
    // Pairs: the weaker skate first, the strongest last; the players in the sixth of eight pairs.
    std::sort( comp.begin(), comp.end(), []( const SpeedEntryS &a, const SpeedEntryS &b ) { return a.m_level < b.m_level; } );
    m_pairs = FieldPairs;
    m_humanPair = m_mass ? 0 : 5;
    for ( const SpeedEntryS &e : comp ) m_field.push_back( e );
    for ( int h = 0; h < m_players; ++h )
    {
        SpeedEntryS e;
        e.m_name = Race::humanName( h, m_players );
        e.m_human = h;
        e.m_level = 1.0f;
        m_field.push_back( e );
    }
    if ( !m_mass )
    {
        // The pairs: the computer's in order of strength; the players' pair takes one computer skater (or both players).
        std::vector<int> cpu;
        for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
            if ( m_field[i].m_human < 0 ) cpu.push_back( i );
        int        next = 0;
        const bool laneSwap = m_rng.uniform() < 0.5f;
        for ( int p = 0; p < m_pairs; ++p )
        {
            int a = -1, b = -1;
            if ( p == m_humanPair )
            {
                a = static_cast<int>( m_field.size() ) - m_players;
                b = m_players > 1 ? a + 1 : cpu[next++];
                if ( m_players == 1 && laneSwap ) std::swap( a, b );
            }
            else
            {
                a = cpu[next++];
                b = cpu[next++];
            }
            m_field[a].m_pair = m_field[b].m_pair = p;
            m_field[a].m_lane = 0;
            m_field[b].m_lane = 1;
            if ( p == m_humanPair )
            {
                m_duoEntry[0] = a;
                m_duoEntry[1] = b;
            }
        }
        if ( !m_drill ) raceOthers( false );
    }
    lineUp();
}

void SpeedSkating::newTeams()
{
    // Eight teams: the players' (or both players' own) and the computer's of the nations. The computer's are raced without
    // being seen (a team alone on the oval: nobody is in anybody's way), except the one that skates against the players.
    const float best = m_difficulty == 0 ? 0.935f : m_difficulty == 1 ? 0.97f : 1.0f;
    const int   others = TeamField - m_players;
    const std::vector<AthleteS> pool = pickAthletes( m_female, 24, m_rng.below( 100000 ) + 3u );
    // The nations of the field, the Netherlands always among them; the strongest on the long track mostly ahead.
    std::vector<std::string> nations = { "NED" };
    for ( const AthleteS &a : pool )
        if ( std::find( nations.begin(), nations.end(), a.m_nation ) == nations.end() ) nations.push_back( a.m_nation );
    orderNations( nations, NationSportE::LONG_TRACK, static_cast<unsigned>( nations.size() ) * 31u + static_cast<unsigned>( m_rng.below( 1000 ) ) );
    std::vector<SpeedEntryS> comp;
    for ( int i = 0; i < others; ++i )
    {
        SpeedEntryS e;
        e.m_nation = nations[static_cast<size_t>( i ) % nations.size()];
        e.m_name = e.m_nation + ( i >= static_cast<int>( nations.size() ) ? " II" : "" );
        e.m_level = best - 0.055f * static_cast<float>( i ) / static_cast<float>( std::max( 1, others - 1 ) ) + m_rng.range( -0.004f, 0.004f );
        comp.push_back( e );
    }
    std::sort( comp.begin(), comp.end(), []( const SpeedEntryS &a, const SpeedEntryS &b ) { return a.m_level < b.m_level; } );
    for ( const SpeedEntryS &e : comp ) m_field.push_back( e );
    for ( int h = 0; h < m_players; ++h )
    {
        SpeedEntryS e;
        e.m_name = m_players > 1 ? Race::humanName( h, m_players ) + L( " und Team", " and team" ) : ( Race::humanName( 0, 1 ) == L( "Du", "You" ) ? std::string( L( "Du und dein Team", "You and your team" ) ) : Race::humanName( 0, 1 ) + L( " und Team", " and team" ) );
        e.m_human = h;
        e.m_level = 1.0f;
        m_field.push_back( e );
    }
    m_pairs = 4;
    // Who is on the ice: the players' team(s); against a computer team of the field's upper middle.
    const int firstHuman = static_cast<int>( m_field.size() ) - m_players;
    m_teamEntry[0] = firstHuman;
    m_teamEntry[1] = m_players > 1 ? firstHuman + 1 : std::min( static_cast<int>( comp.size() ) - 1, static_cast<int>( comp.size() ) * 2 / 3 );
    m_humanPair = 3;
    for ( size_t i = 0; i < m_field.size(); ++i )
        m_field[i].m_pair = static_cast<int>( std::min<size_t>( 3, i * 4 / m_field.size() ) );
    // The others: each alone on the oval, a hair different every time.
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
    {
        SpeedEntryS &e = m_field[i];
        if ( i == m_teamEntry[0] || i == m_teamEntry[1] ) continue;
        const SpeedCheckS r = simulateTeam( m_female, e.m_level, m_rng.below( 100000 ) + 7u );
        e.m_time = r.m_best * ( 1.0f + m_rng.normal() * 0.004f );
    }
}

void SpeedSkating::stepTeam( float dt )
{
    std::vector<PackEventS> events;
    SkateInputS             in[2] = { m_in[0], m_in[1] };
    if ( m_demo ) in[0] = in[1] = SkateInputS{};
    std::vector<SkaterS> &sk = m_pack.skaters();
    // In the demo the players' skaters are skated by the computer: hand them over for the step.
    if ( m_demo )
        for ( SkaterS &s : sk ) s.m_human = -1;
    m_pack.step( in, dt, true, events );
    if ( m_demo )
        for ( size_t i = 0; i < sk.size(); ++i ) sk[i].m_human = i % TeamSize == 0 ? m_field[m_teamEntry[i / TeamSize]].m_human : -1;
    for ( int t = 0; t < 2; ++t )
    {
        const float tt = m_pack.teamTime( t );
        if ( tt > 0.0f && m_field[m_teamEntry[t]].m_time <= 0.0f ) m_field[m_teamEntry[t]].m_time = tt;
    }
    for ( const PackEventS &e : events )
    {
        const int h = e.m_a >= 0 && e.m_a < static_cast<int>( sk.size() ) ? sk[e.m_a].m_human : -1;
        if ( h < 0 || m_demo ) continue;
        if ( e.m_kind == 4 ) m_evSwing = true;
        if ( e.m_kind == 4 ) say( e.m_strength > 0.9f ? L( "Wechsel! Hinten einreihen", "Change! Fall in at the back" ) : L( "Wechsel \xE2\x80\x93 holprig, die L\xC3\xBC" "cke wird gro\xC3\x9F", "Change \xE2\x80\x93 ragged, the gap grows" ), h );
        if ( e.m_kind == 3 ) say( e.m_strength > 0.5f ? L( "Vorbei! Der Schwung tr\xC3\xA4gt", "Past! The momentum carries" ) : L( "Ausgeschert", "Swung out" ), h );
    }
}

void SpeedSkating::updateDrill( bool press, float dt )
{
    // The summary waits for a press (the demo presses by itself); else the hundredth metre is judged, and after a look
    // at the verdict the skaters are back on the line.
    auto again = [this]()
    {
        lineUp();
        m_phase = PhaseE::INTRO;
        m_phaseTime = 0.0f;
        m_raceTime = 0.0f;
        m_drillJudged = false;
        m_falseStarts[0] = m_falseStarts[1] = 0;
        m_message.clear();
        m_messageTime = -1.0f;
    };
    if ( m_book.m_summary )
    {
        m_book.tick( dt );
        if ( ( press || ( m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
        {
            m_book.restart();
            again();
        }
        return;
    }
    const SkaterS *sk = skaterOf( 0 );
    if ( sk && !m_drillJudged && m_phase == PhaseE::RACE )
    {
        const bool reached = sk->m_p >= SkateDrillMetres;
        if ( reached || m_raceTime > SkateDrillLimit || sk->m_out )
        {
            m_drillJudged = true;
            // The moment the hundredth metre was passed, from the speed over the last step.
            const float at = reached ? m_raceTime - ( sk->m_p - SkateDrillMetres ) / std::max( sk->m_v, 1.0f ) : m_raceTime;
            const DrillTryS t = judgeSkateDrill( at, reached, sk->m_stride.m_pushes, sk->m_stride.m_onBeat );
            m_book.add( t );
            if ( t.m_perfect ) haptic( HapticE::CUE_PERFECT );
        }
    }
    if ( m_book.tick( dt ) ) again();
}

void SpeedSkating::simulatePair( SpeedEntryS &a, SpeedEntryS &b )
{
    PairRaceS r;
    setEngine( r.m_sk[0], m_female, a.m_level );
    setEngine( r.m_sk[1], m_female, b.m_level );
    pairOnLine( r, m_oval, m_distance, m_tFinish );
    for ( SkaterS &s : r.m_sk ) s.m_stance = StanceE::SKATE;
    std::vector<PairEventS> events;
    const SkateInputS       none[2] = {};
    const Vector2           zone = { m_crossFrom, m_crossTo };
    while ( r.m_clock < 900.0f && ( ( r.m_sk[0].m_finish < 0.0f && !r.m_sk[0].m_out ) || ( r.m_sk[1].m_finish < 0.0f && !r.m_sk[1].m_out ) ) )
        pairStep( r, m_oval, m_place, m_female, zone, m_tFinish, none, false, m_rng, SimStep * 2.0f, false, events );
    // The form of the day: a few tenths either way; now and then a fall or a lane line overstepped.
    for ( int i = 0; i < 2; ++i )
    {
        SpeedEntryS &e = i == 0 ? a : b;
        e.m_time = r.m_sk[i].m_finish * ( 1.0f + m_rng.normal() * 0.004f );
        if ( m_rng.uniform() < 0.025f )
        {
            e.m_time = -1.0f;
            e.m_note = L( "gest\xC3\xBCrzt", "fell" );
        }
    }
}

void SpeedSkating::raceOthers( bool after )
{
    for ( int p = 0; p < m_pairs; ++p )
    {
        if ( p == m_humanPair || ( p > m_humanPair ) != after ) continue;
        int a = -1, b = -1;
        for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
            if ( m_field[i].m_pair == p ) ( m_field[i].m_lane == 0 ? a : b ) = i;
        if ( a >= 0 && b >= 0 ) simulatePair( m_field[a], m_field[b] );
    }
}

void SpeedSkating::lineUp()
{
    if ( m_team )
    {
        const float goal = m_distance;   // metres of t: the laps
        m_pack.start( m_oval, false, goal, m_rng.below( 100000 ) + 1u );
        m_pack.setTeams( true );
        m_pack.setHelp( m_assistPass, m_difficulty );
        m_pack.setTeamPace( m_female ? 0.74f : 0.78f );
        m_packEntry.clear();
        const float                 best = m_difficulty == 0 ? 0.935f : m_difficulty == 1 ? 0.97f : 1.0f;
        const std::vector<AthleteS> mates = pickAthletes( m_female, 6, m_rng.below( 100000 ) + 11u );
        for ( int t = 0; t < 2; ++t )
        {
            const SpeedEntryS &e = m_field[m_teamEntry[t]];
            std::string        names[TeamSize] = { mates[t * 3].m_name, mates[t * 3 + 1].m_name, mates[t * 3 + 2].m_name };
            if ( e.m_human >= 0 ) names[0] = Race::humanName( e.m_human, m_players );
            addTeam( m_pack, m_oval, m_tFinish, t, e.m_human, m_female, e.m_human >= 0 ? best - 0.02f : e.m_level, goal, names, e.m_nation.empty() ? "GER" : e.m_nation );
            for ( size_t k = m_pack.skaters().size() - TeamSize; k < m_pack.skaters().size(); ++k )
            {
                SkaterS &s = m_pack.skaters()[k];
                if ( e.m_human >= 0 )
                {
                    // The players' team in the players' colours: the first player's look, the second's red and white.
                    if ( e.m_human == 0 )
                    {
                        const OutfitS look = designOutfit( m_design, m_female, false );
                        s.m_suitA = look.m_suitA;
                        s.m_suitB = look.m_suitB;
                        s.m_suitC = look.m_suitC;
                    }
                    else
                    {
                        s.m_suitA = { 200, 30, 40, 255 };
                        s.m_suitB = { 245, 245, 245, 255 };
                        s.m_suitC = { 40, 40, 46, 255 };
                    }
                }
                s.m_stride.m_window = m_difficulty == 0 ? 0.20f : m_difficulty == 1 ? 0.14f : 0.10f;
                s.m_pull = 1.0f;
                s.m_cruise = humanCruise( SP_TEAM, m_female );
                s.m_autoLunge = s.m_human >= 0 && m_assistLunge;
                m_packEntry.push_back( m_teamEntry[t] );
            }
        }
        return;
    }
    if ( !m_mass )
    {
        for ( int i = 0; i < 2; ++i )
        {
            const SpeedEntryS &e = m_field[m_duoEntry[i]];
            SkaterS           &s = m_duo.m_sk[i];
            s = SkaterS{};
            s.m_name = e.m_name;
            s.m_nation = e.m_nation;
            s.m_human = e.m_human;
            setEngine( s, m_female, e.m_human >= 0 ? 1.0f : e.m_level );
            if ( e.m_human == 0 )
            {
                const OutfitS look = designOutfit( m_design, m_female, false );
                s.m_suitA = look.m_suitA;
                s.m_suitB = look.m_suitB;
                s.m_suitC = look.m_suitC;
            }
            else if ( e.m_human == 1 )
            {
                s.m_suitA = { 200, 30, 40, 255 };
                s.m_suitB = { 245, 245, 245, 255 };
                s.m_suitC = { 40, 40, 46, 255 };
            }
            else
                nationSuit( e.m_nation, s );
            s.m_stride.m_window = m_difficulty == 0 ? 0.20f : m_difficulty == 1 ? 0.14f : 0.10f;
        }
        pairOnLine( m_duo, m_oval, m_distance, m_tFinish );
        m_passAt[0].clear();
        m_passAt[1].clear();
        for ( SkaterS &s : m_duo.m_sk )
        {
            s.m_stance = StanceE::STAND;
            s.m_stride.m_window = m_difficulty == 0 ? 0.20f : m_difficulty == 1 ? 0.14f : 0.10f;
            s.m_pull = s.m_human >= 0 ? ( m_difficulty == 0 ? 0.55f : m_difficulty == 1 ? 0.8f : 1.0f ) : 1.0f;
            s.m_cruise = m_drill ? 1.0f : humanCruise( m_place, m_female );
            s.m_autoLunge = s.m_human >= 0 && m_assistLunge;
        }
        m_duo.m_clock = -100.0f;
        return;
    }
    // The mass start: two rows behind the line, across both lanes.
    m_pack.start( m_oval, false, MassLaps * m_oval.lap(), m_rng.below( 100000 ) + 1u );
    m_pack.setPace( 0.64f, 0.68f, 0.76f, 0.3f );
    m_pack.setHelp( m_assistPass, m_difficulty );
    m_packEntry.clear();
    std::vector<int> grid( m_field.size() );
    for ( size_t i = 0; i < grid.size(); ++i ) grid[i] = static_cast<int>( i );
    for ( size_t i = grid.size() - 1; i > 0; --i ) std::swap( grid[i], grid[m_rng.below( static_cast<int>( i ) + 1 )] );
    for ( size_t k = 0; k < grid.size(); ++k )
    {
        const SpeedEntryS &e = m_field[grid[k]];
        SkaterS            s;
        s.m_name = e.m_name;
        s.m_nation = e.m_nation;
        s.m_human = e.m_human;
        setEngine( s, m_female, e.m_human >= 0 ? 1.0f : e.m_level );
        resetSkater( s );
        if ( e.m_human == 0 )
        {
            const OutfitS look = designOutfit( m_design, m_female, false );
            s.m_suitA = look.m_suitA;
            s.m_suitB = look.m_suitB;
            s.m_suitC = look.m_suitC;
        }
        else if ( e.m_human == 1 )
        {
            s.m_suitA = { 200, 30, 40, 255 };
            s.m_suitB = { 245, 245, 245, 255 };
            s.m_suitC = { 40, 40, 46, 255 };
        }
        else
            nationSuit( e.m_nation, s );
        s.m_t0 = m_tFinish;
        s.m_p = -1.7f * static_cast<float>( k / 7 );
        s.m_d = 0.6f + 1.05f * static_cast<float>( k % 7 );
        s.m_stance = StanceE::STAND;
        s.m_stride.m_window = m_difficulty == 0 ? 0.20f : m_difficulty == 1 ? 0.14f : 0.10f;
        s.m_pull = e.m_human >= 0 ? ( m_difficulty == 0 ? 0.55f : m_difficulty == 1 ? 0.8f : 1.0f ) : 1.0f;
        s.m_cruise = humanCruise( SP_MASS, m_female );
        s.m_autoLunge = e.m_human >= 0 && m_assistLunge;
        PackAiS ai;
        ai.m_line = 0.5f + 0.4f * static_cast<float>( k % 3 );
        ai.m_attack = 0.84f + 0.11f * m_rng.uniform();
        ai.m_aggression = 0.2f + 0.6f * m_rng.uniform();
        ai.m_spread = aiSpread( e.m_level );
        ai.m_sprinter = e.m_human < 0 && m_rng.uniform() < 0.3f;
        m_pack.add( s, ai );
        m_packEntry.push_back( grid[k] );
    }
}

std::vector<int> SpeedSkating::standings() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    if ( m_mass )
    {
        // Points first; then the order over the line.
        std::stable_sort( idx.begin(), idx.end(),
                          [this]( int a, int b )
                          {
                              const SpeedEntryS &x = m_field[a], &y = m_field[b];
                              if ( ( x.m_time < 0.0f ) != ( y.m_time < 0.0f ) ) return y.m_time < 0.0f;
                              if ( x.m_points != y.m_points ) return x.m_points > y.m_points;
                              const int ox = x.m_over > 0 ? x.m_over : 999, oy = y.m_over > 0 ? y.m_over : 999;
                              return ox < oy;
                          } );
        return idx;
    }
    std::stable_sort( idx.begin(), idx.end(),
                      [this]( int a, int b )
                      {
                          const SpeedEntryS &x = m_field[a], &y = m_field[b];
                          const int          kx = x.m_time > 0.0f ? 0 : x.m_time == 0.0f ? 1 : 2, ky = y.m_time > 0.0f ? 0 : y.m_time == 0.0f ? 1 : 2;
                          if ( kx != ky ) return kx < ky;
                          return kx == 0 ? x.m_time < y.m_time : x.m_pair < y.m_pair;
                      } );
    return idx;
}

PodiumS SpeedSkating::podium() const
{
    PodiumS p;
    if ( m_phase != PhaseE::RESULT ) return p;
    for ( int i : standings() )
    {
        const SpeedEntryS &e = m_field[i];
        if ( p.m_count >= 3 || e.m_time <= 0.0f ) break;
        p.m_name[p.m_count] = e.m_name;
        p.m_nation[p.m_count] = e.m_nation;
        p.m_human[p.m_count] = e.m_human;
        ++p.m_count;
    }
    return p;
}

int SpeedSkating::humanPlace( int human ) const
{
    if ( m_phase != PhaseE::RESULT ) return 0;
    const std::vector<int> order = standings();
    for ( size_t k = 0; k < order.size(); ++k )
        if ( m_field[order[k]].m_human == human ) return m_field[order[k]].m_time > 0.0f ? static_cast<int>( k ) + 1 : 0;
    return 0;
}

std::string SpeedSkating::guide( const SportContextS &c ) const
{
    if ( m_demo ) return "";
    const bool        pad = m_controls.padOf( 0 );
    const std::string push = pushKeys( pad, m_players, 0 ), hold = holdKey( pad, c.m_settings, m_players, 0 );
    const SkaterS    *s = skaterOf( 0 );
    switch ( m_phase )
    {
    case PhaseE::INTRO: return hold + L( ": an den Start", ": to the start" );
    case PhaseE::READY:
        return L( "Ruhig halten bis zum Schuss \xE2\x80\x93 dann ", "Keep still until the gun \xE2\x80\x93 then " ) + push +
               L( " im Wechsel antippen", " in turn, a tap each" );
    case PhaseE::RACE:
    {
        if ( !s || s->m_finish >= 0.0f || s->m_out ) return "";
        if ( m_team && m_pack.cueOf( static_cast<int>( s - m_pack.skaters().data() ) ).m_on )
            return hold + L( " auf dem Ring: nach hinten durchwechseln", " on the ring: swing out and drop back" );
        if ( m_packed && !m_team && m_pack.cueOf( static_cast<int>( s - m_pack.skaters().data() ) ).m_on )
            return hold + L( " auf dem Ring: ausscheren und vorbei", " on the ring: swing out and past" );
        const float toGo = m_packed ? m_pack.finishP() - s->m_p : m_duo.m_start[s == &m_duo.m_sk[0] ? 0 : 1].m_finishP - s->m_p;
        if ( toGo < 40.0f )
            return m_assistLunge ? std::string( L( "Gleich ist das Ziel \xE2\x80\x93 die Kufe wirft der L\xC3\xA4ufer selbst vor", "The line is near \xE2\x80\x93 the blade goes forward by itself" ) )
                                     : hold + L( " noch einmal dr\xC3\xBC" "cken, wenn \xE2\x80\x9E" "Jetzt\xE2\x80\x9C erscheint: Kufe vor", " pressed again when \xE2\x80\x9CNow\xE2\x80\x9D shows: blade forward" );
        if ( s->m_curve > 0.5f )
            return L( "In der Kurve weiter im Takt antippen \xE2\x80\x93 die Linie h\xC3\xA4lt der L\xC3\xA4ufer selbst; aus dem Takt wird er weit getragen",
                      "Keep tapping in rhythm through the curve \xE2\x80\x93 the skater holds the line himself; out of rhythm he is carried wide" );
        if ( m_raceTime < 8.0f )
            return push + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F"
                             "t",
                             " in turn as the ring closes" );
        if ( m_mass ) return L( "Im Windschatten fahren spart Kraft; nach Runde 4, 8 und 12 gibt es Sprintpunkte", "Riding in the slipstream saves strength; sprint points after laps 4, 8 and 12" );
        return hold + L( " halten: Sprint \xE2\x80\x93 mehr Kraft, aber die Beine werden schneller m\xC3\xBC" "de", " held: sprint \xE2\x80\x93 more power, but the legs tire faster" );
    }
    default: return "";
    }
}

void SpeedSkating::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( m_messageTime >= 0.0f ) m_messageTime += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    if ( in.m_camera ) m_view = ( m_view + 1 ) % 3;
    m_controls.read( in, c.m_settings, m_players, m_in );
    m_gamepad = c.m_gamepad;
    // Only the action (or Enter) moves on: the triggers push, a push must never start or skip anything.
    const bool anyPress = m_in[0].m_press || m_in[1].m_press;
    switch ( m_phase )
    {
    case PhaseE::INTRO:
        // To the start: the skaters stand at their lines; a press (or a moment in the demo) and they go down.
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "intro" );
        if ( ( anyPress && m_phaseTime > 0.6f ) || ( m_demo && m_phaseTime > 2.5f ) || m_phaseTime > 12.0f ||
             ( m_drill && !m_book.m_summary && m_phaseTime > 0.8f ) )
        {
            m_phase = PhaseE::READY;
            tutorialEvent( c, "ready" );
            m_phaseTime = 0.0f;
            m_gunAt = 1.1f + 0.6f * m_rng.uniform();
            c.m_audio.beep( false );
            if ( !m_drill ) commentary().go( GoE::SET );
            if ( m_packed )
                for ( SkaterS &s : m_pack.skaters() ) s.m_stance = StanceE::START, s.m_stanceTime = 0.0f;
            else
                for ( SkaterS &s : m_duo.m_sk ) s.m_stance = StanceE::START, s.m_stanceTime = 0.0f;
        }
        break;
    case PhaseE::READY:
    {
        // A push before the gun is a false start; the second one of the same skater is out.
        int jumped = -1;
        if ( !m_demo && m_phaseTime > 0.25f )
            for ( int h = 0; h < m_players; ++h )
                if ( m_in[h].m_pushL > 0.35f || m_in[h].m_pushR > 0.35f ) jumped = h;
        if ( jumped >= 0 )
        {
            ++m_falseStarts[jumped];
            say( m_falseStarts[jumped] > 1 ? L( "Zweiter Fehlstart \xE2\x80\x93 disqualifiziert", "Second false start \xE2\x80\x93 disqualified" )
                                           : L( "Fehlstart! Noch einmal \xE2\x80\x93 beim zweiten ist man raus", "False start! Once more \xE2\x80\x93 the second one is out" ),
                 jumped );
            rumble( 0.3f, 0.2f, 0.25f );
            if ( m_falseStarts[jumped] > 1 )
            {
                if ( SkaterS *s = skaterOf( jumped ) ) s->m_out = true;
            }
            m_phase = PhaseE::INTRO;
            m_phaseTime = -1.5f;
            if ( m_packed )
                for ( SkaterS &s : m_pack.skaters() ) s.m_stance = StanceE::STAND;
            else
                for ( SkaterS &s : m_duo.m_sk ) s.m_stance = s.m_out ? StanceE::STAND : StanceE::STAND;
            break;
        }
        if ( m_phaseTime >= m_gunAt )
        {
            m_phase = PhaseE::RACE;
            tutorialEvent( c, "gun" );
            m_phaseTime = 0.0f;
            m_raceTime = 0.0f;
            m_duo.m_clock = 0.0f;
            c.m_audio.thump( 0.8f );
            c.m_audio.beep( true );
            if ( !m_drill ) commentary().go( GoE::QUIET );
            if ( !m_demo ) rumble( 0.35f, 0.0f, 0.12f );
            if ( !m_packed )
                for ( SkaterS &s : m_duo.m_sk )
                    if ( s.m_out ) s.m_stance = StanceE::STAND;
            if ( m_packed )
                for ( SkaterS &s : m_pack.skaters() ) s.m_stance = s.m_out ? StanceE::STAND : StanceE::SKATE, s.m_stanceTime = 0.0f;
        }
        break;
    }
    case PhaseE::RACE:
    {
        m_raceTime += dt;
        if ( m_mass )
            stepMass( dt );
        else if ( m_team )
            stepTeam( dt );
        else
        {
            stepPair( dt );
            // The last seconds of the pair, for the photo finish's replay.
            if ( !m_drill )
            {
                m_ring.emplace_back();
                m_ring.back().m_t = m_duo.m_clock;
                m_ring.back().m_sk[0] = m_duo.m_sk[0];
                m_ring.back().m_sk[1] = m_duo.m_sk[1];
                while ( m_ring.size() > 2 && m_ring.front().m_t < m_duo.m_clock - 3.0f ) m_ring.pop_front();
            }
        }
        if ( m_drill )
        {
            updateDrill( anyPress, dt );
            break;
        }
        // A competition's recap: the last curve, leaning in at full speed, and the blade thrown at the line, the player's
        // (each of two).
        for ( int h = 0; h < m_players; ++h )
            if ( const SkaterS *s = skaterOf( h ) )
            {
                const float toGo = m_packed ? m_pack.finishP() - s->m_p : m_duo.m_start[s == &m_duo.m_sk[0] ? 0 : 1].m_finishP - s->m_p;
                if ( s->m_curve > 0.9f && toGo < 220.0f && toGo > 40.0f && !s->m_out && !m_curveNoted[h] )
                {
                    m_curveNoted[h] = true;
                    highlights().noteEvent( HighlightE::SCENE, L( "Die letzte Kurve", "The last curve" ), number( s->m_v * 3.6f, 0 ) + " km/h",
                                            0.0f, m_players > 1 ? Race::humanName( h, m_players ) : std::string() );
                }
                if ( s->m_lunge >= 0.2f && !s->m_out && !m_lungeNoted[h] )
                {
                    m_lungeNoted[h] = true;
                    highlights().noteEvent( HighlightE::SCENE, L( "Kufe vor an der Linie", "Blade to the line" ),
                                            number( s->m_v * 3.6f, 0 ) + " km/h", 0.0f,
                                            m_players > 1 ? Race::humanName( h, m_players ) : std::string() );
                }
            }
        // Over when everybody on the ice is over the line (or out), a moment later.
        bool over = true;
        if ( m_packed )
            over = m_pack.allDone();
        else
            for ( const SkaterS &s : m_duo.m_sk ) over = over && ( s.m_finish >= 0.0f || s.m_out );
        // A player out before the end: the race goes on without him; all players out and only the computer left:
        // its race is decided at once.
        if ( over && m_phaseTime > 0.5f )
        {
            tutorialEvent( c, "finish" );
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
            finishRace( c );
        }
        break;
    }
    case PhaseE::RESULT:
        if ( m_mass )
            stepMass( dt );
        else if ( m_team )
            stepTeam( dt );
        else
            stepPair( dt );
        if ( ( anyPress && m_phaseTime > 1.5f ) || ( m_demo && m_phaseTime > 7.0f ) )
        {
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newRace();
        }
        break;
    }
    // The skaters standing or crouched at the line keep their bodies up to date too.
    if ( m_phase == PhaseE::INTRO || m_phase == PhaseE::READY )
    {
        if ( m_packed )
            for ( SkaterS &s : m_pack.skaters() ) updateBody( s, m_oval, false, dt );
        else
            for ( SkaterS &s : m_duo.m_sk ) updateBody( s, m_oval, false, dt );
    }
    // The tutorial: the first player's pushes, the curve, the lunge's moment.
    if ( c.m_tutor && m_phase == PhaseE::RACE )
        if ( const SkaterS *me = skaterOf( 0 ) )
        {
            if ( me->m_stride.m_pushes > m_tutPushes ) tutorialEvent( c, "push" );
            if ( me->m_stride.m_onBeat > m_tutOnBeat ) tutorialEvent( c, "pushGood" );
            m_tutPushes = me->m_stride.m_pushes;
            m_tutOnBeat = me->m_stride.m_onBeat;
            if ( me->m_curve > 0.5f ) tutorialEvent( c, "curve" );
            const float toGo = m_packed ? m_pack.finishP() - me->m_p : m_duo.m_start[me == &m_duo.m_sk[0] ? 0 : 1].m_finishP - me->m_p;
            if ( me->m_lunge < 0.0f && toGo < 0.62f * me->m_v + 1.0f && toGo > 0.08f * me->m_v ) tutorialEvent( c, "lungeDue" );
            if ( me->m_lunge >= 0.0f ) tutorialEvent( c, "lunge" );
        }
    // The tutorial: the ring that asks for the overtake or the lead change, and what the player did with it.
    if ( c.m_tutor && m_phase == PhaseE::RACE && m_packed )
        if ( const SkaterS *me = skaterOf( 0 ) )
            if ( m_pack.cueOf( static_cast<int>( me - m_pack.skaters().data() ) ).m_on ) tutorialEvent( c, m_team ? "swingDue" : "passDue" );
    if ( m_evPass ) tutorialEvent( c, "passed" );
    if ( m_evSwing ) tutorialEvent( c, "swung" );
    m_evPass = m_evSwing = false;
    // The pad ticks when a player's beat window opens; knocks on a slip.
    if ( !m_demo && m_phase == PhaseE::RACE )
        for ( int h = 0; h < m_players; ++h )
        {
            const SkaterS *s = skaterOf( h );
            if ( !s || s->m_finish >= 0.0f || s->m_out ) continue;
            const StrideS &st = s->m_stride;
            const float    T = strideBeat( s->m_v, s->m_curve );
            if ( st.m_last >= 0 && st.m_since > T * ( 1.0f - st.m_window ) && st.m_since < T )
            {
                if ( m_beatFelt[h] == 0.0f ) rumble( 0.0f, 0.12f, 0.05f );
                m_beatFelt[h] = 1.0f;
            }
            else
                m_beatFelt[h] = 0.0f;
            if ( st.m_slip >= 0.0f && st.m_slip < dt * 1.5f ) rumble( 0.25f, 0.4f, 0.2f );
        }
    // The crowd, the coaches, the camera, the sound.
    const SkaterS *focus = skaterOf( 0 );
    if ( !focus ) focus = m_packed ? &m_pack.skaters()[0] : &m_duo.m_sk[0];
    float want = 0.15f;
    if ( m_phase == PhaseE::RACE && focus )
    {
        const float toGo = m_packed ? m_pack.finishP() - focus->m_p : m_duo.m_start[focus == &m_duo.m_sk[0] ? 0 : 1].m_finishP - focus->m_p;
        want = toGo < 400.0f ? 0.5f + 0.5f * ( 1.0f - toGo / 400.0f ) : 0.3f;
    }
    if ( m_phase == PhaseE::RESULT && m_phaseTime < 4.0f ) want = 1.0f;
    if ( c.m_launch.m_cheer ) want = 1.0f;
    m_cheer = approach( m_cheer, want, 1.2f, dt );
    updateCoaches( c.m_figure, dt );
    if ( m_packed )
        for ( SkaterS &s : m_pack.skaters() )
        {
            s.m_poseAge += dt;
            if ( Vector3Distance( s.m_pos, m_cam.position ) < 70.0f || s.m_poseAge > 0.2f ) poseSkater( c.m_figure, s, m_clock );
        }
    else
        for ( SkaterS &s : m_duo.m_sk ) poseSkater( c.m_figure, s, m_clock );
    // The blades' marks in the ice: the first four skaters (a pair: both).
    {
        int who = 0;
        if ( m_packed )
            for ( const SkaterS &s : m_pack.skaters() )
            {
                if ( who >= 4 ) break;
                iceMarks( m_iceFx, s, who, m_iceStop[who] );
                ++who;
            }
        else
            for ( const SkaterS &s : m_duo.m_sk )
            {
                iceMarks( m_iceFx, s, who, m_iceStop[who] );
                ++who;
            }
        m_iceFx.update( dt );
    }
    updateCamera( dt );
    m_venue.update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float fast = focus ? clampf( focus->m_v / 16.0f, 0.0f, 1.0f ) : 0.0f;
    const float push = focus && focus->m_stride.m_last >= 0 && focus->m_stride.m_foot[focus->m_stride.m_last].m_state == FootE::DRIVE ? 0.25f : 0.0f;
    c.m_audio.setSkis( m_phase == PhaseE::RACE || m_phase == PhaseE::RESULT ? 0.08f + 0.30f * fast + push * fast : 0.0f, 1.0f );
    // The wind rises with the speed, whistling higher.
    c.m_audio.setWind( 0.04f + 0.55f * fast * fast, 0.25f + 0.6f * fast );
    // Every push scrapes the blade over the ice, in time, on its side; a post streaming by gives a swish.
    if ( focus && m_phase == PhaseE::RACE && focus->m_chips == 0.0f )
    {
        const StrideS &st = focus->m_stride;
        c.m_audio.scrape( ( 0.35f + 0.65f * fast ) * ( 0.5f + 0.5f * st.m_force ), st.m_last == 0 ? -0.6f : 0.6f );
    }
    if ( focus && m_phase == PhaseE::RACE && focus->m_v > 7.0f )
    {
        const float post = std::floor( focus->m_dist / 25.0f ) * 25.0f;
        if ( post > m_swishAt )
        {
            m_swishAt = post;
            c.m_audio.swish( 0.3f + 0.7f * fast, -0.7f );
        }
    }
    if ( m_phase != PhaseE::RACE ) m_swishAt = 0.0f;
    c.m_audio.setCrowd( 0.35f, m_cheer );
}

void SpeedSkating::stepPair( float dt )
{
    std::vector<PairEventS> events;
    const Vector2           zone = { m_crossFrom, m_crossTo };
    pairStep( m_duo, m_oval, m_place, m_female, zone, m_tFinish, m_in, m_demo, m_rng, dt, true, events );
    for ( const PairEventS &e : events )
    {
        const int h = m_duo.m_sk[e.m_who].m_human;
        if ( e.m_kind == 3 )
        {
            // A pass of the line: the opening split (100, 200 or 300 m), then whole laps. The television holds the skater
            // against his pair's partner at the same pass, else against the best time so far, laid out evenly over the distance.
            m_passAt[e.m_who].push_back( m_duo.m_clock );
            const size_t n = m_passAt[e.m_who].size();
            if ( h >= 0 )
            {
                const int         opening = static_cast<int>( m_distance ) % 400;
                const float       metres = opening > 0 ? static_cast<float>( opening ) + 400.0f * static_cast<float>( n - 1 ) : 400.0f * static_cast<float>( n );
                if ( metres < m_distance - 1.0f )
                {
                    const int         other = 1 - e.m_who;
                    float             reference = 0.0f;
                    std::string       who;
                    if ( m_passAt[other].size() >= n )
                    {
                        reference = m_passAt[other][n - 1];
                        who = m_field[static_cast<size_t>( m_duoEntry[other] )].m_name;
                    }
                    else
                        for ( const SpeedEntryS &f : m_field )
                            if ( f.m_time > 0.0f && ( reference <= 0.0f || f.m_time * metres / m_distance < reference ) )
                            {
                                // (A standing start: the first metres take about three seconds more than an even pace.)
                                const float frac = metres / m_distance;
                                reference = f.m_time * frac + 3.4f * ( 1.0f - frac );
                                who = f.m_name;
                            }
                    const std::string label = opening > 0 && n == 1 ? number( metres, 0 ) + " m"
                                                                    : std::string( L( "Runde ", "Lap " ) ) + std::to_string( n ) + "  \xC2\xB7  " + number( metres, 0 ) + " m";
                    tvSplit( label, m_duo.m_clock, reference, who );
                }
            }
        }
        if ( h < 0 || m_demo ) continue;
        switch ( e.m_kind )
        {
        case 0: say( L( "Vorfahrt f\xC3\xBCr den L\xC3\xA4" "ufer von au\xC3\x9F" "en \xE2\x80\x93 zur\xC3\xBC" "ckgenommen", "Right of way to the skater from outside \xE2\x80\x93 you held back" ), h ); break;
        case 1:
            say( L( "Bl\xC3\xB6" "ckchen getroffen \xE2\x80\x93 zu weit innen", "Hit a block \xE2\x80\x93 too far in" ), h );
            rumble( 0.2f, 0.3f, 0.15f );
            break;
        case 2:
            say( L( "\xC3\x9C" "ber die Bahnlinie \xE2\x80\x93 disqualifiziert", "Over the lane line \xE2\x80\x93 disqualified" ), h );
            rumble( 0.5f, 0.3f, 0.4f );
            commentary().react( ReactE::OUT );
            break;
        case 4:
            say( L( "Achtung: Bahnlinie! Im Takt \xC3\xBC" "bersetzen", "Careful: the lane line! Cross over in rhythm" ), h );
            rumble( 0.15f, 0.2f, 0.15f );
            break;
        default: break;
        }
    }
}

void SpeedSkating::stepMass( float dt )
{
    // The sprinters go for it over the last 300 m before an intermediate sprint's line.
    float lead = 0.0f;
    for ( const SkaterS &s : m_pack.skaters() ) lead = std::max( lead, s.m_p );
    const float lap = m_oval.lap();
    const int   lapNo = static_cast<int>( lead / lap );
    commentary().lap( lapNo, MassLaps );
    m_pack.setSprint( ( lapNo + 1 == 4 || lapNo + 1 == 8 || lapNo + 1 == 12 ) && std::fmod( lead, lap ) > lap - 300.0f );
    std::vector<PackEventS> events;
    SkateInputS             in[2] = { m_in[0], m_in[1] };
    if ( m_demo ) in[0] = in[1] = SkateInputS{};
    // In the demo the players' skaters are skated by the computer: hand them over for the race.
    if ( m_demo )
        for ( SkaterS &s : m_pack.skaters() ) s.m_human = -1;
    m_pack.step( in, dt, true, events );
    for ( const PackEventS &e : events )
    {
        const int h = e.m_a >= 0 && e.m_a < static_cast<int>( m_pack.skaters().size() ) ? m_pack.skaters()[e.m_a].m_human : -1;
        if ( e.m_kind != 3 || h < 0 || m_demo ) continue;
        m_evPass = true;
        say( e.m_strength > 0.5f ? L( "Vorbei! Der Schwung tr\xC3\xA4gt", "Past! The momentum carries" ) : L( "Ausgeschert", "Swung out" ), h );
    }
    // The intermediate sprints: the first three over the line after laps 4, 8 and 12.
    std::vector<SkaterS> &sk = m_pack.skaters();
    for ( int i = 0; i < static_cast<int>( sk.size() ); ++i )
    {
        const int laps = static_cast<int>( std::floor( sk[i].m_p / lap ) );
        for ( int k = 0; k < 3; ++k )
        {
            std::vector<int> &got = m_sprintOrder[k];
            const int         entry = m_packEntry[i];
            if ( laps >= SprintLaps[k] && std::find( got.begin(), got.end(), entry ) == got.end() )
            {
                got.push_back( entry );
                if ( got.size() <= 3 )
                {
                    m_field[entry].m_points += SprintPoints[got.size() - 1];
                    if ( m_field[entry].m_human >= 0 && !m_demo )
                        say( std::string( L( "Sprintwertung: ", "Sprint: " ) ) + std::to_string( SprintPoints[got.size() - 1] ) + L( " Punkte", " points" ),
                             m_field[entry].m_human );
                }
                m_sprintsDone = std::max( m_sprintsDone, k + 1 );
            }
        }
        // Over the line: the final sprint's order.
        if ( sk[i].m_finish >= 0.0f && m_field[m_packEntry[i]].m_over == 0 )
        {
            int place = 1;
            for ( const SpeedEntryS &e : m_field ) place += e.m_over > 0;
            m_field[m_packEntry[i]].m_over = place;
            m_field[m_packEntry[i]].m_time = sk[i].m_finish;
            if ( place <= 6 ) m_field[m_packEntry[i]].m_points += FinalPoints[place - 1];
        }
    }
    if ( m_demo )
        for ( size_t i = 0; i < sk.size(); ++i ) sk[i].m_human = m_field[m_packEntry[i]].m_human;
}

void SpeedSkating::finishRace( SportContextS &c )
{
    if ( m_counted ) return;
    m_counted = true;
    if ( m_team )
    {
        for ( int t = 0; t < 2; ++t )
        {
            SpeedEntryS &e = m_field[m_teamEntry[t]];
            const float  tt = m_pack.teamTime( t );
            e.m_time = tt > 0.0f ? tt : -1.0f;
        }
    }
    else if ( !m_mass )
    {
        for ( int i = 0; i < 2; ++i )
        {
            const SkaterS &s = m_duo.m_sk[i];
            SpeedEntryS   &e = m_field[m_duoEntry[i]];
            e.m_time = s.m_out ? -1.0f : s.m_finish;
            if ( s.m_out ) e.m_note = L( "disqualifiziert", "disqualified" );
        }
        raceOthers( true );
    }
    else
        for ( size_t i = 0; i < m_pack.skaters().size(); ++i )
            if ( m_pack.skaters()[i].m_out ) m_field[m_packEntry[i]].m_time = -1.0f;
    // The players' best times.
    for ( int h = 0; h < m_players && !m_demo; ++h )
        for ( const SpeedEntryS &e : m_field )
            if ( e.m_human == h && e.m_time > 0.0f )
            {
                const std::string key = recordKey( m_place, m_female );
                RecordS          &rec = c.m_settings.record( "speedskate", key );
                m_newBest[h] = rec.m_time <= 0.0f || e.m_time < rec.m_time;
                if ( m_newBest[h] )
                {
                    rec.m_time = e.m_time;
                    c.m_settings.logRecord( "speedskate:" + key, e.m_time );
                    steamScore( "speedskate:" + key, static_cast<int>( e.m_time * 1000.0f ), true );
                    c.m_audio.fanfare( false );
                }
            }
    // Two over the line within a hair of each other: the photo finish.
    if ( !m_packed && !m_drill && m_ring.size() > 8 && !m_duo.m_sk[0].m_out && !m_duo.m_sk[1].m_out && m_duo.m_sk[0].m_finish > 0.0f &&
         m_duo.m_sk[1].m_finish > 0.0f )
    {
        const SkaterS &a = m_duo.m_sk[0], &b = m_duo.m_sk[1];
        const int      first = a.m_finish <= b.m_finish ? 0 : 1;
        const SkaterS &f = m_duo.m_sk[first], &l = m_duo.m_sk[1 - first];
        const float    margin = l.m_finish - f.m_finish;
        if ( margin < PhotoFinishMargin || c.m_launch.m_photoFinish )
        {
            m_close = {};
            m_close.m_margin = margin;
            m_close.m_nameA = m_field[m_duoEntry[first]].m_name;
            m_close.m_nameB = m_field[m_duoEntry[1 - first]].m_name;
            m_close.m_timeA = f.m_finish;
            m_close.m_timeB = l.m_finish;
            m_closeFrom = std::max( f.m_finish - 0.9f, m_ring.front().m_t );
            m_close.m_span = ( l.m_finish + 0.6f ) - m_closeFrom;
            m_close.m_scanFrom = f.m_finish - 0.05f - m_closeFrom;
            m_close.m_scanTo = l.m_finish + 0.30f - m_closeFrom;
            m_close.m_stretch = 8.0f;
            m_closeReady = true;
        }
    }
    c.m_audio.cowbells( 4.0f );
    // The achievement: nine of ten pushes on the beat over a whole race.
    for ( int h = 0; h < m_players; ++h )
        if ( const SkaterS *s = skaterOf( h ) )
            if ( !s->m_out && s->m_finish > 0.0f && s->m_stride.m_pushes >= 20 && s->m_stride.m_onBeat * 10 >= s->m_stride.m_pushes * 9 )
                unlockAchievement( c.m_settings, "SPEEDSKATE_RHYTHM" );
    for ( int h = 0; h < m_players; ++h )
        if ( SkaterS *s = skaterOf( h ) )
        {
            // The winner's joy; the others' feelings by their place as they glide out (Cheer.h).
            const int place = humanPlace( h );
            if ( place == 1 && s->m_finish >= 0.0f )
                s->m_stance = StanceE::CHEER, s->m_stanceTime = 0.0f;
            else if ( s->m_finish >= 0.0f && !s->m_out )
            {
                s->m_feelT = 0.0f;
                s->m_feelKind = static_cast<int>( place <= 3 ? CheerResultE::PODIUM : place <= 8 ? CheerResultE::GOOD : CheerResultE::POOR );
            }
        }
    // The announcer: the first player's time and place, a best; the commentator's verdict (or the disqualification).
    for ( const SpeedEntryS &e : m_field )
        if ( e.m_human == 0 )
        {
            if ( e.m_time > 0.0f )
                commentary().finish( e.m_time, UnitE::TIME, humanPlace( 0 ), static_cast<int>( m_field.size() ),
                                     m_newBest[0] ? BestE::TIME : BestE::NONE );
            else
                commentary().between( true );
        }
}

void SpeedSkating::updateCoaches( const Figure &figure, float dt )
{
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> P;
    for ( size_t k = 0; k < m_coaches.size(); ++k )
    {
        CoachS          &co = m_coaches[k];
        const SkinModel &m = figure.body( co.m_body );
        // A skater of the players' pair close by: the coach calls out, an arm up with the stopwatch.
        bool near = false;
        for ( int h = 0; h < 2; ++h )
            if ( const SkaterS *s = skaterOf( h ) ) near = near || ( m_phase == PhaseE::RACE && Vector3Distance( s->m_pos, co.m_pos ) < 16.0f );
        co.m_shout = approach( co.m_shout, near ? 1.0f : 0.0f, 4.0f, dt );
        m.sample( figure.idleClip( co.m_body ), m_clock + k * 1.3f, P );
        if ( co.m_shout > 0.01f )
        {
            const int     hand = m.bone( "hand_r" );
            const Vector3 up = { -0.30f, 1.95f + 0.05f * std::sin( m_clock * 9.0f ), 0.25f };
            m.reach( P, m.bone( "upperarm_r" ), m.bone( "lowerarm_r" ), hand, Vector3Lerp( P[hand].translation, up, co.m_shout ), { -0.6f, 0.0f, -0.6f } );
        }
        m.skin( P, co.m_bones );
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    at = P[head].translation + Vector3RotateByQuaternion( { 0, 1, 0 }, turn ) * 0.10f;
        co.m_capAt = MatrixMultiply( MatrixScale( 1.0f, 0.7f, 1.0f ), MatrixTranslate( at.x, at.y, at.z ) );
        co.m_world = MatrixMultiply( MatrixRotateY( co.m_yaw ), MatrixTranslate( co.m_pos.x, co.m_pos.y, co.m_pos.z ) );
    }
}

void SpeedSkating::updateCamera( float dt )
{
    // The player's skater (or the leader of the pack in the demo); both players framed together.
    const SkaterS *a = skaterOf( 0 ), *b = m_players > 1 ? skaterOf( 1 ) : nullptr;
    if ( !a || m_demo )
    {
        if ( m_mass )
        {
            const std::vector<int> order = m_pack.order();
            a = &m_pack.skaters()[order.empty() ? 0 : order[std::min<size_t>( 2, order.size() - 1 )]];
        }
        else if ( m_team )
            a = &m_pack.skaters()[0];
        else
            a = &m_duo.m_sk[0];
        b = m_packed ? nullptr : &m_duo.m_sk[1];
    }
    if ( a && a->m_out && b ) std::swap( a, b );
    Vector3       focus = a->m_pos;
    const Vector3 fwd = a->m_fwd;
    const Vector3 out = { -fwd.z, 0.0f, fwd.x };
    float         spread = 0.0f;
    if ( b && !b->m_out )
    {
        spread = Vector3Distance( a->m_pos, b->m_pos );
        if ( spread < 60.0f ) focus = Vector3Lerp( a->m_pos, b->m_pos, 0.5f );
    }
    Vector3 wantPos{}, wantTarget{};
    float   wantFov = 50.0f, rate = 4.0f, posRate = 0.0f;
    const int view = m_players > 1 && m_view == 0 ? 1 : m_view;
    // The followed skater's speed in km/h and how hard it is accelerating (the camera lags on a burst).
    const float kmh = a->m_v * 3.6f;
    ChaseSubjectS subject;
    subject.m_pos = a->m_pos;
    subject.m_fwd = fwd;
    subject.m_speed = a->m_v;
    subject.m_sway = a->m_sway;
    subject.m_roll = a->m_roll;
    ChaseSpecS spec;   // the defaults are this sport's: low and close, the view opening from 20 to 52 km/h
    spec.m_up = m_mass ? 1.95f : 1.2f;
    spec.m_back = m_mass ? 4.3f : 3.0f;
    spec.m_side = m_mass ? 1.1f : 0.9f;
    spec.m_lookUp = m_mass ? 0.55f : 0.45f;
    (void)kmh;
    const ChaseWantS chase = m_chase.follow( spec, subject, dt );
    float            bank = 0.0f, sway = 0.0f;
    if ( m_phase == PhaseE::INTRO || m_phase == PhaseE::READY )
    {
        // At the line: from the side, low, the skaters crouched.
        wantPos = focus - out * 7.5f + fwd * 4.0f + Vector3{ 0.0f, 1.6f, 0.0f };
        wantTarget = focus + Vector3{ 0.0f, 0.6f, 0.0f };
        wantFov = m_mass ? 55.0f : 42.0f;
        rate = 3.0f;
    }
    else if ( view == 0 )
    {
        // Close behind the skater, low and a little to the outside, so that the ice runs by under the lens; the pack
        // from a little higher. The skater's weight shifting sways it, a burst pulls it back, the curves bank it (the
        // chase camera of SpeedFeel.h).
        wantPos = chase.m_pos;
        wantTarget = chase.m_target;
        wantFov = chase.m_fov;
        rate = chase.m_rate;
        posRate = chase.m_posRate;
        bank = chase.m_bank;
        if ( m_phase == PhaseE::RACE ) sway = chase.m_sway;
    }
    else if ( view == 1 )
    {
        // The television's tracking camera: a metre above the ice at the edge of the oval, running along with the
        // pair, the boards and the stands streaming by behind them.
        const float   t = trackOf( m_oval, *a );
        const Vector3 rail = ovalPoint( m_oval, t + 2.5f, -3.0f ) + Vector3{ 0.0f, 1.0f, 0.0f };
        wantPos = rail;
        wantTarget = focus + fwd * 1.5f + Vector3{ 0.0f, 0.8f, 0.0f };
        const float dist = Vector3Distance( rail, focus );
        wantFov = clampf( 2.0f * std::atan( ( 3.0f + spread * 0.55f ) / std::max( dist, 1.0f ) ) * RadToDeg, 28.0f, 62.0f );
        rate = 10.0f;
        posRate = 12.0f;
    }
    else
    {
        wantPos = focus - fwd * 16.0f - out * 10.0f + Vector3{ 0.0f, 11.0f, 0.0f };
        wantTarget = focus + fwd * 6.0f;
        wantFov = 50.0f;
        rate = 3.0f;
    }
    if ( m_phase == PhaseE::RESULT && m_phaseTime > 1.0f && view == 0 )
    {
        wantPos = a->m_pos + fwd * 6.0f - out * 3.0f + Vector3{ 0.0f, 1.8f, 0.0f };
        wantTarget = a->m_pos + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 45.0f;
        rate = 2.0f;
    }
    if ( m_closeup )
    {
        // Round the skater, or from one side only (--angle: 0 behind, 90 the inside, 180 the front); the body a little
        // above the middle, its blades clear of the panel at the bottom.
        const float orbit = m_closeAngle != 0.0f ? ( m_closeAngle + 90.0f ) * DegToRad : m_clock * 0.35f;
        wantPos = a->m_pos + ( out * std::cos( orbit ) - fwd * std::sin( orbit ) ) * 3.2f + Vector3{ 0.0f, 1.0f, 0.0f };
        wantTarget = a->m_pos + Vector3{ 0.0f, 0.45f, 0.0f };
        wantFov = 42.0f;
        rate = 30.0f;
        posRate = 30.0f;
    }
    ChaseWantS want;
    want.m_pos = wantPos;
    want.m_target = wantTarget;
    want.m_fov = wantFov;
    want.m_bank = bank;
    want.m_rate = rate;
    want.m_posRate = posRate;
    want.m_sway = sway;
    want.m_out = out;
    m_chase.update( want, dt );
    m_cam = m_chase.camera();
}

void SpeedSkating::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    // Under the floodlights the ice should still look like night, not like noon.
    if ( m_night ) r.setLampLevel( 0.66f );
    // The timing tower shows the race clock (in the photo finish's replay the clock of that moment).
    m_venue.setClock( m_replayT >= 0.0f ? m_closeFrom + m_replayT : m_packed ? m_pack.clock() : m_duo.m_clock );
    auto scene = [&]( bool shadow )
    {
        m_venue.draw( r, c.m_figure );
        // The photo finish's replay shows its own copies of the two skaters.
        const SkaterS *pair = m_replayT >= 0.0f ? m_replaySk : m_duo.m_sk;
        if ( m_packed )
        {
            for ( const SkaterS &s : m_pack.skaters() )
                if ( !shadow || r.inShadowArea( s.m_pos ) ) drawSkater( r, c.m_figure, s, m_meshes );
        }
        else
            for ( int i = 0; i < 2; ++i ) drawSkater( r, c.m_figure, pair[i], m_meshes );
        // The coaches: dark team jackets, caps.
        if ( c.m_figure.ready() )
            for ( const CoachS &co : m_coaches )
            {
                if ( co.m_bones.empty() ) continue;
                r.setSuit( { 30, 40, 70, 255 }, { 200, 40, 40, 255 }, { 30, 30, 36, 255 } );
                const SkinModel &m = c.m_figure.body( co.m_body );
                for ( int i = 0; i < m.m_body.meshCount; ++i )
                {
                    if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                    r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], co.m_bones.data(), static_cast<int>( co.m_bones.size() ),
                                   co.m_world );
                }
                drawFace( r, m, co.m_bones.data(), static_cast<int>( co.m_bones.size() ), co.m_world,
                          looksOf( "coach" + std::to_string( static_cast<int>( &co - m_coaches.data() ) ), co.m_body == 1 ) );
                r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, MatrixMultiply( co.m_capAt, co.m_world ), { 30, 40, 70, 255 } );
            }
        if ( shadow ) return;
        const Vector3 sunTo = Vector3Normalize( m_light.m_sunDir );
        if ( m_packed )
            for ( const SkaterS &s : m_pack.skaters() ) drawIceSpray( m_cam, s, sunTo );
        else
            for ( int i = 0; i < 2; ++i ) drawIceSpray( m_cam, pair[i], sunTo );
        m_iceFx.setQuality( c.m_settings.m_graphics );
        m_iceFx.draw( m_cam, m_light );
        m_snowfall.draw( m_cam );
    };
    const Vector3 look = Vector3Normalize( m_cam.target - m_cam.position );
    m_venue.setPanorama( r );
    r.shadowPass( m_cam.position + look * 14.0f, 30.0f, m_light, [&]() { scene( true ); } );
    // The ice mirrors the skaters, the boards and the lamps.
    r.reflectionPass( m_cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( true ); } );
    // The live TV picture of the video wall: the player's skater (the pack's leader in the mass start).
    {
        const SkaterS *on = skaterOf( 0 );
        if ( m_packed && !m_pack.skaters().empty() ) on = &m_pack.skaters().front();
        m_venue.tv().capture( r, m_cam, on ? on->m_pos : Vector3{}, m_light, m_clock, [&]() { scene( true ); } );
    }
    r.begin( m_cam, m_light, m_clock );
    const Vector4 zone = m_venue.lampZone();
    r.setLampZone( zone.x, zone.y, zone.z, zone.w );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    scene( false );
    const SkaterS *me = skaterOf( 0 );
    // The ice runs by: a blur towards the edges, clearly there from about 35 km/h, never a smear.
    const SkaterS *seen = me ? me : ( m_packed ? nullptr : &m_duo.m_sk[0] );
    if ( seen && ( m_view == 0 || m_view == 1 ) && m_phase == PhaseE::RACE ) r.setMotionBlur( speedBlur( seen->m_v ) );
    r.end();
    if ( m_replayT < 0.0f ) drawHud( c );
}

bool SpeedSkating::takeCloseFinish( CloseFinishS &out )
{
    if ( !m_closeReady ) return false;
    m_closeReady = false;
    out = m_close;
    return true;
}

Vector3 SpeedSkating::finishLinePoint() const
{
    return ovalPoint( m_oval, m_tFinish, 0.5f * ( m_duo.m_sk[0].m_d + m_duo.m_sk[1].m_d ) );
}

void SpeedSkating::replayAt( SportContextS &c, float t )
{
    ( void )c;
    if ( t < 0.0f || m_ring.size() < 2 )
    {
        if ( m_replayT >= 0.0f ) m_chase.reset();   // the live camera comes back from where it was
        m_replayT = -1.0f;
        return;
    }
    m_replayT = t;
    // The two recorded moments the time falls between.
    const float at = m_closeFrom + t;
    size_t      i = 1;
    while ( i + 1 < m_ring.size() && m_ring[i].m_t < at ) ++i;
    const PoseFrameS &p = m_ring[i - 1], &q = m_ring[i];
    const float       f = clampf( ( at - p.m_t ) / std::max( q.m_t - p.m_t, 1e-4f ), 0.0f, 1.0f );
    for ( int k = 0; k < 2; ++k ) m_replaySk[k] = blendSkater( p.m_sk[k], q.m_sk[k], f );
    // The camera: at the line, from the infield side, low, the finish line across the picture's middle.
    const Vector3 line = finishLinePoint();
    Vector3       fwd = { 1.0f, 0.0f, 0.0f };
    ovalPoint( m_oval, m_tFinish, 0.5f * ( m_duo.m_sk[0].m_d + m_duo.m_sk[1].m_d ), &fwd );
    const Vector3 out = { -fwd.z, 0.0f, fwd.x };
    m_cam.position = line - out * 9.0f + Vector3{ 0.0f, 1.1f, 0.0f };
    m_cam.target = line + Vector3{ 0.0f, 0.85f, 0.0f };
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = 34.0f;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void SpeedSkating::drawPlayerPanel( SportContextS &c, int human, float x )
{
    Ui            &ui = c.m_ui;
    const float    s = Ui::scale();
    const float    h = static_cast<float>( GetScreenHeight() );
    const SkaterS *sk = skaterOf( human );
    if ( !sk ) return;
    const bool     pad = m_controls.padOf( human );
    const Color    glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const float    pw = 470 * s, ph = 170 * s, py = h - 186 * s, px = x - pw * 0.5f;
    ui.panel( { px, py, pw, ph }, glass );
    if ( m_players > 1 ) ui.text( Race::humanName( human, m_players ), px + 14 * s, py + 6 * s, 18 * s, human == 0 ? Color{ 120, 190, 255, 255 } : Color{ 255, 120, 110, 255 } );
    // The speed, large.
    ui.text( number( sk->m_v * 3.6f, 0 ), px + pw - 84 * s, py + 2 * s, 46 * s, ink, AlignE::RIGHT );
    ui.text( "km/h", px + pw - 78 * s, py + 22 * s, 20 * s, dim );
    // How far out of the line a bad rhythm has carried a pair's skater.
    float wide = 0.0f;
    if ( !m_packed && sk->m_curve > 0.3f && sk->m_finish < 0.0f )
        wide = clampf( ( m_duo.m_dl[sk == &m_duo.m_sk[0] ? 0 : 1] - 1.7f ) / 1.8f, 0.0f, 1.0f );
    drawStrokeCue( ui, *sk, sk->m_curve, px + pw * 0.5f, py + 40 * s, s, pad, m_players, human, wide );
    // The legs' strength, and the sprint.
    const float rw = pw - 28 * s, ry = py + ph - 30 * s, share = sk->m_reserve / std::max( 1.0f, sk->m_reserveMax );
    DrawRectangleRec( { px + 14 * s, ry, rw, 8 * s }, { 30, 36, 50, 220 } );
    const Color rc = sk->m_sour ? badColor() : share < 0.3f ? warnColor() : goodColor();
    DrawRectangleRec( { px + 14 * s, ry, rw * share, 8 * s }, rc );
    ui.text( sk->m_sour ? L( "Beine sauer!", "Legs gone sour!" ) : L( "Kraft", "Strength" ), px + 14 * s, ry + 11 * s, 16 * s, sk->m_sour ? badColor() : dim );
    const std::string act = holdKey( pad, c.m_settings, m_players, human );
    if ( sk->m_sprint )
        ui.text( L( "SPRINT", "SPRINT" ), px + pw - 14 * s, ry + 11 * s, 16 * s, accent, AlignE::RIGHT );
    else
        ui.text( act + L( " halten: Sprint", " held: sprint" ), px + pw - 14 * s, ry + 11 * s, 16 * s, dim, AlignE::RIGHT );
}

void SpeedSkating::drawStandings( const Ui &ui, Rectangle area ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    const TvReveal reveal( this, area );   // built up as on television
    ui.panel( area, { 10, 18, 34, 225 } );
    const bool over = m_phase == PhaseE::RESULT;
    ui.text( over ? L( "Ergebnis", "Result" ) : L( "Zwischenstand", "Standings" ), area.x + area.width * 0.5f, area.y + 10 * s, 28 * s, ink, AlignE::CENTER );
    const std::vector<int> order = standings();
    float                  leader = 0.0f;
    for ( int i : order )
        if ( m_field[i].m_time > 0.0f )
        {
            leader = m_field[i].m_time;
            break;
        }
    std::vector<int> rows;
    for ( size_t k = 0; k < order.size() && rows.size() < 10; ++k ) rows.push_back( static_cast<int>( k ) );
    for ( size_t k = 10; k < order.size(); ++k )
        if ( m_field[order[k]].m_human >= 0 )
        {
            rows.back() = static_cast<int>( k );
            std::sort( rows.begin(), rows.end() );
        }
    const float top = area.y + 52 * s, step = std::min( 31 * s, ( area.height - 62 * s ) / static_cast<float>( rows.size() ) );
    const float x0 = area.x + 18 * s, x1 = area.x + area.width - 18 * s;
    for ( size_t rIdx = 0; rIdx < rows.size(); ++rIdx )
    {
        const int          k = rows[rIdx];
        const SpeedEntryS &e = m_field[order[k]];
        const float        y = top + rIdx * step;
        const bool         me = e.m_human >= 0;
        if ( me ) ui.panel( { area.x + 6 * s, y - 3 * s, area.width - 12 * s, step }, { 255, 196, 40, 40 } );
        const bool ranked = m_mass ? e.m_time > 0.0f : e.m_time > 0.0f;
        if ( k < 3 && ranked && over )
            DrawCircleV( { x0 + 10 * s, y + step * 0.42f }, 9 * s, medal[k] );
        else
            ui.text( ranked ? std::to_string( k + 1 ) : "", x0 + 10 * s, y, 20 * s, dim, AlignE::CENTER );
        ui.text( e.m_name, x0 + 30 * s, y, 20 * s, me ? accent : ink );
        ui.text( e.m_nation, x0 + area.width * 0.50f, y, 18 * s, dim );
        std::string right;
        if ( e.m_time < 0.0f )
            right = e.m_note.empty() ? std::string( L( "ausgeschieden", "out" ) ) : e.m_note;
        else if ( e.m_time == 0.0f )
            right = m_mass ? std::to_string( e.m_points ) + L( " Pkt.", " pts" )
                    : m_team ? std::string( L( "auf der Bahn", "on the ice" ) ) : std::string( L( "Paar ", "pair " ) ) + std::to_string( e.m_pair + 1 );
        else if ( m_mass )
            right = std::to_string( e.m_points ) + L( " Pkt.  ", " pts  " ) + raceClock( e.m_time );
        else if ( leader > 0.0f && e.m_time > leader )
            right = raceClock( e.m_time ) + "  +" + raceClock( e.m_time - leader );
        else
            right = raceClock( e.m_time );
        ui.text( right, x1, y, 20 * s, me ? accent : ink, AlignE::RIGHT );
    }
}

void SpeedSkating::drillHud( SportContextS &c )
{
    Ui                &ui = c.m_ui;
    const float        s = Ui::scale();
    const float        w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color        glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string  act = holdKey( m_controls.padOf( 0 ), c.m_settings, m_players, 0 ), back = backName( c.m_gamepad, c.m_settings );
    const std::string  title = std::string( L( "Training: Anlauf ", "Training: start " ) ) + "\xC3\x97" "10";
    ui.panel( { 24 * s, 24 * s, 430 * s, 84 * s }, glass );
    ui.text( std::string( L( "Eisschnelllauf \xC2\xB7 ", "Speed skating \xC2\xB7 " ) ) + m_title, 40 * s, 30 * s, 28 * s, ink );
    ui.text( title, 40 * s, 70 * s, 20 * s, accent );
    const SkaterS *me = skaterOf( 0 );
    if ( !m_book.m_summary )
    {
        if ( m_phase == PhaseE::INTRO || m_phase == PhaseE::READY )
        {
            ui.panel( { w * 0.5f - 360 * s, h - 190 * s, 720 * s, 130 * s }, glass );
            if ( m_phase == PhaseE::READY )
                ui.text( L( "Ready \xE2\x80\xA6", "Ready \xE2\x80\xA6" ), w * 0.5f, h - 180 * s, 40 * s, accent, AlignE::CENTER );
            else
                ui.text( L( "Zum Start", "Go to the start" ), w * 0.5f, h - 176 * s, 32 * s, ink, AlignE::CENTER );
            ui.text( pushKeys( m_controls.padOf( 0 ), m_players, 0 ) + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F" "t", " in turn as the ring closes" ),
                     w * 0.5f, h - 120 * s, 19 * s, dim, AlignE::CENTER );
            ui.text( L( "Nach dem Schuss: die ersten 100 m", "After the gun: the first 100 m" ), w * 0.5f, h - 92 * s, 19 * s, accent, AlignE::CENTER );
        }
        else if ( m_phase == PhaseE::RACE && me )
        {
            ui.panel( { w - 264 * s, 24 * s, 240 * s, 96 * s }, glass );
            ui.text( number( std::min( me->m_p, SkateDrillMetres ), 0 ) + " / " + number( SkateDrillMetres, 0 ) + " m", w - 144 * s, 28 * s, 34 * s, ink, AlignE::CENTER );
            ui.text( number( m_raceTime, 2 ) + " s", w - 144 * s, 72 * s, 26 * s, dim, AlignE::CENTER );
            drawPlayerPanel( c, 0, w * 0.5f );
        }
    }
    if ( m_messageTime >= 0.0f && m_messageTime < 2.8f && !m_message.empty() )
        ui.text( m_message, w * 0.5f, h * 0.30f, 30 * s, accent, AlignE::CENTER );
    drawDrillHud( ui, m_book, title, L( "Zeit auf 100 m", "Time to 100 m" ), true,
                  std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 2 ) + " s",
                  L( "Alle Schritte im Takt", "Every stroke on the beat" ),
                  act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ), 120 * s );
}

void SpeedSkating::drawHud( SportContextS &c )
{
    if ( m_drill )
    {
        drillHud( c );
        return;
    }
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = holdKey( m_controls.padOf( 0 ), c.m_settings, m_players, 0 );
    const SkaterS    *me = skaterOf( 0 );
    if ( m_demo ) me = m_packed ? nullptr : &m_duo.m_sk[0];

    // Where: the distance, the laps to go.
    ui.panel( { 24 * s, 24 * s, 430 * s, 84 * s }, glass );
    ui.text( std::string( L( "Eisschnelllauf \xC2\xB7 ", "Speed skating \xC2\xB7 " ) ) + m_title, 40 * s, 30 * s, 28 * s, ink );
    std::string sub;
    if ( m_mass )
    {
        float lead = 0.0f;
        for ( const SkaterS &k : m_pack.skaters() ) lead = std::max( lead, k.m_p );
        const int lapNow = std::clamp( static_cast<int>( lead / m_oval.lap() ) + 1, 1, MassLaps );
        sub = std::string( L( "Runde ", "Lap " ) ) + std::to_string( lapNow ) + " / " + std::to_string( MassLaps );
        int nextSprint = -1;
        for ( int k = 0; k < 3; ++k )
            if ( lapNow <= SprintLaps[k] )
            {
                nextSprint = SprintLaps[k];
                break;
            }
        sub += nextSprint > 0 ? std::string( L( "  \xC2\xB7  Sprint nach Runde ", "  \xC2\xB7  sprint after lap " ) ) + std::to_string( nextSprint )
                              : std::string( L( "  \xC2\xB7  Schlusssprint", "  \xC2\xB7  final sprint" ) );
    }
    else if ( m_team )
    {
        float lead0 = -1e9f, lead1 = -1e9f;
        for ( const SkaterS &k : m_pack.skaters() ) ( k.m_team == 0 ? lead0 : lead1 ) = std::max( k.m_team == 0 ? lead0 : lead1, k.m_p );
        const float toGo = std::max( 0.0f, m_distance - lead0 );
        sub = toGo > 1.0f ? std::string( L( "noch ", "" ) ) + number( toGo / m_oval.lap(), 1 ) + L( " Runden", " laps to go" ) : std::string( L( "im Ziel", "finished" ) );
        if ( me && me->m_finish < 0.0f )
        {
            int rank = 1;
            for ( const SkaterS &k : m_pack.skaters() )
                if ( k.m_team == me->m_team && k.m_finish < 0.0f && k.m_leadSwing < 0.0f && k.m_p > me->m_p ) ++rank;
            sub += "  \xC2\xB7  " + std::string( me->m_leadSwing >= 0.0f ? L( "du wechselst nach hinten", "dropping back" ) : rank == 1 ? L( "du f\xC3\xBChrst", "you lead" ) : rank == 2 ? L( "du f\xC3\xA4hrst zweiter", "you ride second" ) : L( "du f\xC3\xA4hrst dritter", "you ride third" ) );
        }
        const float gap = lead0 - lead1;
        sub += "  \xC2\xB7  " + m_field[m_teamEntry[1]].m_name + " " + ( gap >= 0.0f ? "-" : "+" ) + number( std::fabs( gap ), 0 ) + " m";
    }
    else
    {
        const int   i = me == &m_duo.m_sk[1] ? 1 : 0;
        const float toGo = me ? std::max( 0.0f, m_duo.m_start[i].m_finishP - me->m_p ) : m_distance;
        sub = std::string( L( "Paar ", "Pair " ) ) + std::to_string( m_humanPair + 1 ) + L( " von ", " of " ) + std::to_string( m_pairs ) + "  \xC2\xB7  " +
              ( toGo > 1.0f ? std::string( L( "noch ", "" ) ) + number( toGo / m_oval.lap(), 2 ) + L( " Runden", " laps to go" ) : std::string( L( "im Ziel", "finished" ) ) );
    }
    const float best = c.m_settings.best( "speedskate", recordKey( m_place, m_female ) ).m_time;
    if ( best > 0.0f ) sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    ui.text( sub, 40 * s, 70 * s, 18 * s, accent );

    // The clock, the last lap; against the pair's other skater.
    if ( m_phase == PhaseE::RACE || m_phase == PhaseE::RESULT )
    {
        ui.panel( { w - 264 * s, 24 * s, 240 * s, 96 * s }, glass );
        const float clock = me && me->m_finish >= 0.0f ? me->m_finish : m_raceTime;
        ui.text( raceClock( clock ), w - 144 * s, 28 * s, 46 * s, ink, AlignE::CENTER );
        if ( !m_packed && me )
        {
            const int i = me == &m_duo.m_sk[1] ? 1 : 0;
            if ( m_duo.m_laps[i] > 0 )
            {
                // The first pass of the line is the opening split (100, 200 or 300 m), then whole laps.
                const int opening = static_cast<int>( m_distance ) % 400;
                const std::string what = m_duo.m_laps[i] == 1 && opening > 0 ? std::to_string( opening ) + " m: " : std::string( L( "Runde: ", "Lap: " ) );
                ui.text( what + raceClock( m_duo.m_lastLap[i] ),
                         w - 144 * s, 82 * s, 20 * s, dim, AlignE::CENTER );
            }
        }
    }

    // The pack: the leaders and the points.
    if ( m_mass && m_phase != PhaseE::RESULT )
    {
        const std::vector<int> order = m_pack.order();
        const float            px = w - 264 * s, py = 132 * s;
        ui.panel( { px, py, 240 * s, 30 * s + 26 * s * std::min<size_t>( 6, order.size() ) }, glass );
        ui.text( L( "Feld \xC2\xB7 Punkte", "Pack \xC2\xB7 points" ), px + 120 * s, py + 4 * s, 18 * s, dim, AlignE::CENTER );
        int shown = 0;
        for ( size_t k = 0; k < order.size() && shown < 6; ++k, ++shown )
        {
            int i = order[k];
            if ( shown == 5 )
                for ( size_t j = 5; j < order.size(); ++j )
                    if ( m_pack.skaters()[order[j]].m_human == 0 ) i = order[j], k = j;
            const SpeedEntryS &e = m_field[m_packEntry[i]];
            const float        y = py + 28 * s + shown * 26 * s;
            const bool         mine = e.m_human >= 0;
            ui.text( std::to_string( k + 1 ) + ". " + e.m_name, px + 12 * s, y, 17 * s, mine ? accent : ink );
            ui.text( std::to_string( e.m_points ), px + 228 * s, y, 17 * s, mine ? accent : ink, AlignE::RIGHT );
        }
    }

    // The start: three short lines on what the hands do.
    if ( m_phase == PhaseE::INTRO || m_phase == PhaseE::READY )
    {
        ui.panel( { w * 0.5f - 380 * s, h - 276 * s, 760 * s, 222 * s }, glass );
        if ( m_phase == PhaseE::READY )
            ui.text( L( "Ready \xE2\x80\xA6", "Ready \xE2\x80\xA6" ), w * 0.5f, h - 268 * s, 40 * s, accent, AlignE::CENTER );
        else
            ui.text( m_demo ? std::string( L( "Zum Start", "Go to the start" ) ) : act + L( ": an den Start", ": go to the start" ), w * 0.5f, h - 268 * s, 32 * s, ink, AlignE::CENTER );
        const bool pad = m_controls.padOf( 0 );
        ui.text( pushKeys( pad, m_players, 0 ) + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F" "t", " in turn as the ring closes" ), w * 0.5f, h - 216 * s, 20 * s,
                 ink, AlignE::CENTER );
        ui.text( act + L( " halten: Sprint \xE2\x80\x93 kostet Kraft", " held: sprint \xE2\x80\x93 costs strength" ), w * 0.5f, h - 190 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( m_assistLunge ? L( "Vor dem Ziel: die Kufe wirft er selbst vor", "Before the line: the blade goes forward by itself" )
                                   : L( "Vor dem Ziel: Kufe vor, wenn es angezeigt wird", "Before the line: lunge when it is shown" ),
                 w * 0.5f, h - 164 * s, 20 * s, dim, AlignE::CENTER );
        if ( m_team )
        {
            ui.text( m_players > 1 ? std::string( L( "Zwei Teams, je ein Spieler vorn", "Two teams, a player in front of each" ) )
                                   : std::string( L( "Du f\xC3\xBChrst dein Team \xE2\x80\x93 gegen ", "You lead your team \xE2\x80\x93 against " ) ) + m_field[m_teamEntry[1]].m_name,
                     w * 0.5f, h - 130 * s, 20 * s, accent, AlignE::CENTER );
            ui.text( m_assistPass ? std::string( L( "Nach etwa einer Runde wechselt das Team von selbst durch", "After about a lap the team swaps the lead by itself" ) )
                                  : act + L( " auf dem Ring: nach hinten durchwechseln", " on the ring: swing out and drop back" ),
                     w * 0.5f, h - 100 * s, 20 * s, ink, AlignE::CENTER );
        }
        else if ( !m_mass )
        {
            const SpeedEntryS &other = m_field[m_duoEntry[m_field[m_duoEntry[0]].m_human >= 0 ? 1 : 0]];
            const std::string  lane = m_field[m_duoEntry[0]].m_human == 0 ? L( "Du startest innen", "You start in the inner lane" ) : L( "Du startest au\xC3\x9F" "en", "You start in the outer lane" );
            ui.text( m_players > 1 ? std::string( L( "Spieler 1 innen, Spieler 2 au\xC3\x9F" "en", "Player 1 inside, player 2 outside" ) )
                                   : lane + L( " \xE2\x80\x93 neben dir: ", " \xE2\x80\x93 beside you: " ) + other.m_name + " (" + other.m_nation + ")",
                     w * 0.5f, h - 130 * s, 20 * s, accent, AlignE::CENTER );
            const std::vector<int> order = standings();
            if ( !order.empty() && m_field[order[0]].m_time > 0.0f )
                ui.text( std::string( L( "Zu schlagen: ", "To beat: " ) ) + raceClock( m_field[order[0]].m_time ) + "  (" + m_field[order[0]].m_name + ")", w * 0.5f, h - 100 * s,
                         20 * s, ink, AlignE::CENTER );
        }
        else
            ui.text( L( "16 Runden im Feld \xC2\xB7 Sprintpunkte nach Runde 4, 8, 12 (3/2/1) \xC2\xB7 Schlusssprint 60/40/20/10/6/3",
                        "16 laps in a pack \xC2\xB7 sprint points after laps 4, 8, 12 (3/2/1) \xC2\xB7 final sprint 60/40/20/10/6/3" ),
                     w * 0.5f, h - 128 * s, 18 * s, accent, AlignE::CENTER );
    }

    // The players' panels during the race (the demo shows them too: the computer's skater's cue), the first strokes'
    // big word near the skater, the lunge's prompt.
    if ( m_phase == PhaseE::RACE )
    {
        for ( int hIdx = 0; hIdx < m_players; ++hIdx )
        {
            const float cx = m_players > 1 ? ( hIdx == 0 ? 0.27f : 0.73f ) * w : 0.5f * w;
            drawPlayerPanel( c, hIdx, cx );
            const SkaterS *sk = skaterOf( hIdx );
            if ( !sk || sk->m_finish >= 0.0f || sk->m_out ) continue;
            const bool        pad = m_controls.padOf( hIdx );
            const StrideS    &st = sk->m_stride;
            if ( st.m_pushes < 6 )
            {
                const int next = st.m_last == 0 ? 1 : 0;
                ui.text( next == 0 ? L( "Links!", "Left!" ) : L( "Rechts!", "Right!" ), cx, h * 0.27f, 64 * s, accent, AlignE::CENTER );
                ui.text( sideName( next, pad, m_players, hIdx ), cx, h * 0.27f + 68 * s, 26 * s, ink, AlignE::CENTER );
            }
            if ( m_packed )
            {
                const size_t at = static_cast<size_t>( sk - m_pack.skaters().data() );
                drawPackCue( ui, m_pack.cueOf( static_cast<int>( at ) ), cx, h * 0.44f, s, holdKey( pad, c.m_settings, m_players, hIdx ), m_difficulty );
            }
            const float toGo = m_packed ? m_pack.finishP() - sk->m_p : m_duo.m_start[sk == &m_duo.m_sk[0] ? 0 : 1].m_finishP - sk->m_p;
            if ( sk->m_lunge < 0.0f && !sk->m_autoLunge && toGo < 0.62f * sk->m_v + 1.0f && toGo > 0.08f * sk->m_v )
                ui.text( L( "Jetzt: ", "Now: " ) + holdKey( pad, c.m_settings, m_players, hIdx ) + L( " \xE2\x80\x93 Kufe vor!", " \xE2\x80\x93 blade forward!" ), cx, h * 0.27f, 46 * s, accent,
                         AlignE::CENTER );
        }
    }

    // A word.
    if ( m_messageTime >= 0.0f && m_messageTime < 2.8f && !m_message.empty() )
    {
        const std::string who = m_players > 1 && m_messageFor >= 0 ? Race::humanName( m_messageFor, m_players ) + ": " : "";
        ui.text( who + m_message, w * 0.5f, h * 0.30f, 30 * s, accent, AlignE::CENTER );
    }

    // The result.
    if ( m_phase == PhaseE::RESULT && m_phaseTime > 1.2f )
    {
        const float pw = 380 * s, tw = 600 * s, gap = 24 * s, ph = 430 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = h * 0.5f - ph * 0.5f, cx = px + pw * 0.5f;
        const TvReveal reveal( "speedskating:race", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        float y = py + 20 * s;
        for ( int hIdx = 0; hIdx < m_players; ++hIdx )
        {
            const SpeedEntryS *e = nullptr;
            for ( const SpeedEntryS &k : m_field )
                if ( k.m_human == hIdx ) e = &k;
            if ( !e ) continue;
            if ( m_players > 1 ) ui.text( Race::humanName( hIdx, m_players ), cx, y, 22 * s, dim, AlignE::CENTER ), y += 28 * s;
            ui.text( e->m_time > 0.0f ? raceClock( e->m_time ) : e->m_note.empty() ? std::string( L( "ausgeschieden", "out" ) ) : e->m_note, cx, y, m_players > 1 ? 40 * s : 56 * s,
                     m_newBest[hIdx] ? accent : ink, AlignE::CENTER );
            y += m_players > 1 ? 48 * s : 66 * s;
            if ( m_newBest[hIdx] ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, y, 22 * s, accent, AlignE::CENTER ), y += 30 * s;
            const int place = humanPlace( hIdx );
            if ( place > 0 )
            {
                static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
                static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
                std::string line = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
                if ( place <= 3 ) line += "  \xC2\xB7  " + std::string( L( medalDe[place - 1], medalEn[place - 1] ) );
                if ( m_mass ) line += "  \xC2\xB7  " + std::to_string( e->m_points ) + L( " Punkte", " points" );
                ui.text( line, cx, y, 30 * s, place <= 3 ? accent : ink, AlignE::CENTER );
                y += 44 * s;
            }
        }
        if ( me && !m_packed && m_players == 1 )
        {
            const StrideS &st = me->m_stride;
            if ( st.m_pushes > 0 )
                ui.text( std::to_string( st.m_onBeat * 100 / st.m_pushes ) + L( " % der Abdr\xC3\xBC" "cke im Takt", " % of the pushes on the beat" ), cx, y, 20 * s, dim, AlignE::CENTER );
        }
        drawStandings( ui, { px + pw + gap, py, tw, ph } );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        const std::string next = m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                                         : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
        ui.text( next, w * 0.5f, py + ph + 14 * s, 24 * s, ink, AlignE::CENTER );
    }
}

}   // namespace coldgold
