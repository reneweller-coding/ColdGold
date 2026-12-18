/**
 * @file SkiCrossRacer.cpp
 * @brief The ski cross heat: the start's rhythm, the racers' physics, contact, and the computer racers.
 * @author Rene Weller
 */
#include "SkiCrossRacer.h"

#include "Career.h"
#include "Cue.h"

#include "Lang.h"
#include "Physics.h"

#include <algorithm>
#include <numeric>

namespace coldgold
{

namespace
{

constexpr float Mass = 85.0f;             ///< racer with the gear (kg)
constexpr float StanceDrag = 0.50f;       ///< Cd A in the race stance, the loose suit flapping (m^2)
constexpr float TuckDrag = 0.27f;         ///< ... in the tuck
constexpr float FlightDrag = 0.42f;       ///< ... in the air, arms forward
constexpr float CourseFriction = 0.05f;   ///< skis on the hard, watered course
constexpr float Grip = 0.72f;             ///< the edges' sideways grip on hard snow
constexpr float HardLanding = 6.0f;       ///< into the slope faster than this (m/s): a stumble
constexpr float CrashLanding = 9.2f;      ///< ... a fall
constexpr float BodyHalf = 0.45f;         ///< a racer's body as a capsule along his heading: half its length (m) ...
constexpr float BodyRadius = 0.36f;       ///< ... and its radius: the shoulders, the arms, the lean (two touch at 0.72 m)

/** @brief What tells a snowboarder from a skier on the same course (SxHeat::setBoard()). */
struct GearS
{
    float m_stanceDrag;   ///< Cd A in the race stance (m^2)
    float m_tuckDrag;     ///< ... in the lowest crouch
    float m_flightDrag;   ///< ... in the air
    float m_grip;         ///< the edges' sideways grip
    float m_pumpWin;      ///< pushing down the back of a wave: speed won per unit of its slope
    float m_pumpLose;     ///< ... pushing against its front: lost
};

/** @brief Skis: a narrow racer, a deep tuck, two edges each. */
constexpr GearS SkiGear = { StanceDrag, TuckDrag, FlightDrag, Grip, 2.6f, 1.2f };
/** @brief A board: the rider sideways (his chest and the loose jacket in the wind), a crouch that is no tuck, one long
 *         edge that slides a little sooner in a berm, and the whole body pumping the waves. */
constexpr GearS BoardGear = { 0.56f, 0.35f, 0.47f, 0.68f, 3.4f, 1.3f };

/** @brief A point on the snow: along the course and across it (m). */
struct PlaneS
{
    float m_s = 0.0f;   ///< along
    float m_u = 0.0f;   ///< across (positive left)
};

/**
 * @brief The nearest points of two segments in the plane (the capsules' axes).
 * @param[in]  p1  first segment's start
 * @param[in]  q1  ... its end
 * @param[in]  p2  second segment's start
 * @param[in]  q2  ... its end
 * @param[out] c1  the nearest point on the first
 * @param[out] c2  ... on the second
 * @return the distance between them (m)
 */
float segmentsNearest( PlaneS p1, PlaneS q1, PlaneS p2, PlaneS q2, PlaneS &c1, PlaneS &c2 )
{
    const PlaneS d1 = { q1.m_s - p1.m_s, q1.m_u - p1.m_u }, d2 = { q2.m_s - p2.m_s, q2.m_u - p2.m_u };
    const PlaneS r = { p1.m_s - p2.m_s, p1.m_u - p2.m_u };
    const float  a = d1.m_s * d1.m_s + d1.m_u * d1.m_u, e = d2.m_s * d2.m_s + d2.m_u * d2.m_u;
    const float  f = d2.m_s * r.m_s + d2.m_u * r.m_u;
    float        s = 0.0f, t = 0.0f;
    const float  c = d1.m_s * r.m_s + d1.m_u * r.m_u;
    const float  b = d1.m_s * d2.m_s + d1.m_u * d2.m_u;
    const float  denom = a * e - b * b;
    if ( denom > 1e-6f ) s = clampf( ( b * f - c * e ) / denom, 0.0f, 1.0f );
    t = ( b * s + f ) / e;
    if ( t < 0.0f )
    {
        t = 0.0f;
        s = clampf( -c / a, 0.0f, 1.0f );
    }
    else if ( t > 1.0f )
    {
        t = 1.0f;
        s = clampf( ( b - c ) / a, 0.0f, 1.0f );
    }
    c1 = { p1.m_s + d1.m_s * s, p1.m_u + d1.m_u * s };
    c2 = { p2.m_s + d2.m_s * t, p2.m_u + d2.m_u * t };
    return std::hypot( c1.m_s - c2.m_s, c1.m_u - c2.m_u );
}

}   // namespace

DrillTryS judgeStartDrill( const SxRacerS &r )
{
    // Every beat from the gate's to the last: right on it (within 0.05 s) is worth a whole, close a share, late or
    // missed nothing; perfect is all of them on the spot.
    constexpr int beats = SxLastBeat - SxGoBeat + 1;
    int           spot = 0;
    float         sum = 0.0f;
    for ( int k = SxGoBeat; k <= SxLastBeat; ++k )
    {
        const float q = std::max( r.m_beatQ[k], 0.0f );
        sum += q;
        spot += q >= 1.0f ? 1 : 0;
    }
    DrillTryS t;
    t.m_value = 100.0f * sum / beats;
    t.m_quality = sum / beats;
    t.m_perfect = spot == beats;
    t.m_text = std::to_string( spot ) + L( " von ", " of " ) + std::to_string( beats ) + L( " auf den Punkt  \xC2\xB7  ", " on the spot  \xC2\xB7  " ) +
               number( r.m_v * 3.6f, 0 ) + " km/h";
    return t;
}

float sxBodyDistance( const SxRacerS &a, const SxRacerS &b )
{
    const float ca = std::cos( a.m_psi ), sa = std::sin( a.m_psi ), cb = std::cos( b.m_psi ), sb = std::sin( b.m_psi );
    PlaneS      na, nb;
    return segmentsNearest( { a.m_s - ca * BodyHalf, a.m_u - sa * BodyHalf }, { a.m_s + ca * BodyHalf, a.m_u + sa * BodyHalf },
                            { b.m_s - cb * BodyHalf, b.m_u - sb * BodyHalf }, { b.m_s + cb * BodyHalf, b.m_u + sb * BodyHalf }, na, nb );
}

const char *beatName( int beat, bool board )
{
    if ( beat <= SxGoBeat ) return L( "Zug", "Pull" );
    if ( board ) return beat <= SxGoBeat + 3 ? L( "Paddeln", "Paddle" ) : L( "Pumpen", "Pump" );
    if ( beat <= SxGoBeat + 2 ) return L( "Stockschub", "Poles" );
    return L( "Skating", "Skate" );
}

void SxHeat::start( const SxCourse *course, const std::vector<SxRacerS> &racers, unsigned seed )
{
    m_course = course;
    m_clock = 0.0f;
    m_over = false;
    m_firstFinish = -1.0f;
    m_rng.reseed( seed * 2654435761u + 17u );
    m_racers.clear();
    for ( size_t i = 0; i < racers.size() && i < 4; ++i )
    {
        SxRacerS r;
        r.m_entry = racers[i].m_entry;
        r.m_human = racers[i].m_human;
        r.m_bib = racers[i].m_bib;
        r.m_skill = racers[i].m_skill;
        r.m_s = -0.45f;
        r.m_u = SxGateLanes[i];
        r.m_y = course->ground( r.m_s, r.m_u );
        for ( float &q : r.m_beatQ ) q = -1.0f;
        plan( r );
        m_racers.push_back( r );
    }
}

void SxHeat::plan( SxRacerS &r )
{
    // The skill sets how exactly it times, how often it gets a feature wrong, how it tucks and pumps.
    SxBrainS   &b = r.m_brain;
    const float k = clampf( r.m_skill, 0.0f, 1.0f );
    b.m_sigma = lerpf( 0.11f, 0.022f, k );
    b.m_mistake = lerpf( 0.20f, 0.03f, k );
    b.m_tuckUse = lerpf( 0.55f, 1.0f, k );
    b.m_pumpSkill = lerpf( 0.45f, 0.97f, k );
    b.m_aggression = m_rng.range( 0.25f, 0.95f );
    b.m_lane = m_rng.range( -1.0f, 1.0f );
    b.m_target = r.m_u;
    b.m_choice = 0;
    b.m_beatAt.fill( -1.0f );
    for ( int beat = SxGoBeat; beat <= SxLastBeat; ++beat )
    {
        float t = beatTime( beat ) + 0.012f + m_rng.normal() * b.m_sigma;
        if ( m_rng.uniform() < b.m_mistake * 0.5f ) t = -1.0f;   // a beat missed
        b.m_beatAt[beat] = t;
    }
    if ( m_rng.uniform() < b.m_mistake * 0.25f )
        b.m_beatAt[SxGoBeat] = beatTime( SxGoBeat ) - 0.32f;   // against the bar
    const size_t lips = m_course->lips().size();
    b.m_preAt.assign( lips, 0.2f );
    b.m_prePressed.assign( lips, false );
    for ( float &p : b.m_preAt )
    {
        const float u = m_rng.uniform();
        if ( u < b.m_mistake * 0.3f )
            p = -1.0f;   // forgets it: big air
        else if ( u < b.m_mistake * 0.7f )
            p = 0.03f;   // late, at the lip
        else if ( u < b.m_mistake * 1.2f )
            p = 0.5f;   // too early
        else
            p = clampf( 0.2f + m_rng.normal() * b.m_sigma * 1.3f, 0.03f, 0.6f );
    }
    b.m_rollerSection = -1;
}

void SxHeat::beatPress( SxRacerS &r )
{
    const float t = m_clock;
    // Before the gate drops the bar is in the way: the racer leans on it and is late out.
    if ( r.m_state == SxStateE::GATE && t < goTime() - 0.12f )
    {
        r.m_events |= SX_GATE_BUMP;
        r.m_gateHold = goTime() + 0.30f;
        return;
    }
    if ( r.m_state == SxStateE::GATE && t < r.m_gateHold ) return;
    int   best = -1;
    float bestD = 1e9f;
    for ( int k = r.m_nextBeat; k <= SxLastBeat; ++k )
    {
        const float d = std::fabs( t - beatTime( k ) );
        if ( d < bestD )
        {
            bestD = d;
            best = k;
        }
    }
    if ( best < 0 || bestD > 0.25f ) return;   // out of the rhythm: nothing
    for ( int k = r.m_nextBeat; k < best; ++k ) r.m_beatQ[k] = 0.0f;
    const CueWindowS win = cueWindow( m_difficulty );
    const float      q = bestD <= win.m_perfect ? 1.0f : bestD <= win.m_good ? 0.6f : 0.25f;
    r.m_beatQ[best] = q;
    r.m_nextBeat = best + 1;
    r.m_events |= q >= 1.0f ? SX_BEAT_PERFECT : q >= 0.6f ? SX_BEAT_GOOD : SX_BEAT_MISS;
    if ( r.m_state == SxStateE::GATE )
    {
        r.m_state = SxStateE::RACE;
        r.m_stateTime = 0.0f;
        r.m_events |= SX_GO;
        r.m_v = 0.5f;
        r.m_pullT = 0.0f;
    }
    // The pull on the handles throws the body out, the pole pushes and the skating steps add less, the faster
    // the racer already is. A snowboarder paddles with both hands on the snow three times (the poles' and the first
    // skating step's beats) and pumps the start's first waves on the last two (the body's pump: m_skateT).
    const int paddles = m_board ? 3 : 2;
    if ( best > SxGoBeat && best <= SxGoBeat + paddles ) r.m_poleT = 0.0f;
    if ( best > SxGoBeat + paddles )
    {
        r.m_skateT = 0.0f;
        r.m_skateSide = -r.m_skateSide;
    }
    const float boost = best == SxGoBeat ? 1.1f : best <= SxGoBeat + paddles ? ( m_board ? 0.56f : 0.65f ) : ( m_board ? 0.42f : 0.4f );
    r.m_v += boost * q * clampf( ( 15.0f - r.m_v ) / 8.0f, 0.15f, 1.0f );
}

void SxHeat::missBeats()
{
    for ( SxRacerS &r : m_racers )
        while ( r.m_nextBeat <= SxLastBeat && m_clock > beatTime( r.m_nextBeat ) + 0.25f &&
                r.m_state != SxStateE::GATE )
        {
            r.m_beatQ[r.m_nextBeat++] = 0.0f;
            r.m_events |= SX_BEAT_MISS;
        }
}

void SxHeat::crash( SxRacerS &r )
{
    if ( r.m_state != SxStateE::RACE ) return;
    r.m_state = SxStateE::CRASH;
    r.m_stateTime = 0.0f;
    r.m_events |= SX_CRASH;
    r.m_crashSpin = 0.0f;
    r.m_preQ = 0.0f;
    r.m_preLip = -1.0f;
}

void SxHeat::move( SxRacerS &r, const SxControlS &c )
{
    const SxCourse &k = *m_course;
    const GearS    &gear = m_board ? BoardGear : SkiGear;
    const float     dt = SxStep;
    r.m_stateTime += dt;
    r.m_bumpCool -= dt;
    r.m_wobble = std::max( 0.0f, r.m_wobble - dt * 1.3f );
    for ( float *t : { &r.m_poleT, &r.m_skateT, &r.m_pullT } )
        if ( *t >= 0.0f && ( *t += dt ) > 0.6f ) *t = -1.0f;

    if ( r.m_state == SxStateE::GATE )
    {
        r.m_y = k.ground( r.m_s, r.m_u );
        if ( c.m_press ) beatPress( r );
        // Nobody pressed: out a moment after the bar has gone, without the pull.
        if ( r.m_state == SxStateE::GATE && m_clock >= goTime() + 0.35f && m_clock >= r.m_gateHold )
        {
            r.m_state = SxStateE::RACE;
            r.m_stateTime = 0.0f;
            r.m_events |= SX_GO | SX_BEAT_MISS;
            r.m_beatQ[SxGoBeat] = 0.0f;
            r.m_nextBeat = SxGoBeat + 1;
            r.m_v = 0.8f;
            r.m_pullT = 0.0f;
        }
        return;
    }
    const bool startPhase = r.m_nextBeat <= SxLastBeat && m_clock < beatTime( SxLastBeat ) + 0.25f;
    if ( c.m_press && r.m_state == SxStateE::RACE )
    {
        if ( startPhase )
            beatPress( r );
        else if ( const SxLipS *lip = k.nextLip( r.m_s ); lip && !r.m_air )
        {
            // The pre-jump: just before the lip (a tenth to a third of a second) is right; earlier helps less, at
            // the very lip still a little.
            const float tau = ( lip->m_s - r.m_s ) / std::max( r.m_v, 2.0f );
            if ( tau < 0.6f )
            {
                r.m_preQ = tau < 0.08f    ? lerpf( 0.5f, 1.0f, tau / 0.08f )
                           : tau <= 0.32f ? 1.0f
                                          : lerpf( 1.0f, 0.25f, ( tau - 0.32f ) / 0.28f );
                r.m_preLip = lip->m_s;
            }
        }
    }

    if ( r.m_state == SxStateE::CRASH )
    {
        // Tumbling and sliding to a stop, then up again and on.
        r.m_v *= std::exp( -1.4f * dt );
        r.m_s += r.m_v * dt;
        r.m_air = false;
        r.m_psi = approach( r.m_psi, 0.0f, 2.0f, dt );
        r.m_y = k.ground( r.m_s, r.m_u );
        r.m_vy = 0.0f;
        r.m_crashSpin += dt * 7.0f * std::exp( -r.m_stateTime * 1.1f );
        r.m_comp = 0.0f;
        if ( r.m_stateTime > 3.0f )
        {
            r.m_state = SxStateE::RACE;
            r.m_stateTime = 3.0f;   // the start's rhythm is long over
            r.m_v = std::max( r.m_v, 1.5f );
            r.m_wobble = 0.8f;
        }
        return;
    }

    const float kc = k.curvature( r.m_s );
    const float lane = std::max( 0.4f, 1.0f - kc * r.m_u );
    const float kLane = kc / lane;
    r.m_tuck = approach( r.m_tuck, r.m_state == SxStateE::FINISHED ? 0.0f : clampf( c.m_tuck, 0.0f, 1.0f ), 5.0f, dt );
    r.m_ext = approach( r.m_ext, c.m_hold ? 1.0f : 0.0f, 10.0f, dt );

    if ( r.m_air )
    {
        // Flying: the heading stays where it was in the world while the course may turn under it; a little steering.
        r.m_airTime += dt;
        const float cda = lerpf( gear.m_flightDrag, gear.m_tuckDrag + 0.05f, r.m_tuck );
        r.m_vh -= 0.5f * AirDensity * cda * r.m_vh * r.m_vh / Mass * dt;
        r.m_vy -= Gravity * dt;
        r.m_psi = clampf( r.m_psi - kLane * r.m_vh * dt - c.m_steer * 0.25f * dt, -0.8f, 0.8f );
        r.m_s += r.m_vh * std::cos( r.m_psi ) / lane * dt;
        r.m_u += r.m_vh * std::sin( r.m_psi ) * dt;
        r.m_y += r.m_vy * dt;
        // The knees come up after the pre-jump, the legs reach for the landing.
        r.m_comp = approach( r.m_comp, r.m_airTime < 0.35f && r.m_preQ < 0.0f ? 0.85f : 0.25f, 4.0f, dt );
        const float g = k.ground( r.m_s, r.m_u );
        if ( r.m_y <= g )
        {
            const float dsdl = std::cos( r.m_psi ) / lane, dudl = std::sin( r.m_psi );
            const float gl = k.slopeS( r.m_s, r.m_u ) * dsdl + k.slopeU( r.m_s, r.m_u ) * dudl;
            const float root = std::sqrt( 1.0f + gl * gl );
            const float into = ( r.m_vh * gl - r.m_vy ) / root;
            const float along = ( r.m_vh + r.m_vy * gl ) / root;
            r.m_v = std::max( 0.0f, along ) *
                    ( 1.0f - ( k.rollerStretch( r.m_s ) >= 0 ? 0.005f : 0.012f ) * std::max( 0.0f, into ) );
            r.m_y = g;
            r.m_air = false;
            r.m_flight = r.m_s - r.m_takeoffS;
            r.m_into = into;
            r.m_comp = clampf( into / 7.0f, 0.35f, 1.0f );
            r.m_preQ = 0.0f;
            r.m_events |= SX_LAND;
            // Bounced over the rollers a racer stumbles at worst; off a jump into the flat he may go down.
            const float limit = k.rollerStretch( r.m_s ) >= 0
                                    ? 1e9f
                                    : CrashLanding + ( r.m_human >= 0 ? 0.0f : ( r.m_skill - 0.5f ) * 2.0f );
            if ( into > limit )
                crash( r );
            else if ( into > HardLanding && k.rollerStretch( r.m_s ) < 0 )
            {
                r.m_v *= 0.88f;
                r.m_wobble = 1.0f;
                r.m_events |= SX_HARD;
            }
        }
    }
    else
    {
        // Steering turns the skis against the course; left alone they settle along it. The grip and the ground's
        // tilt across (a berm leans into the turn) limit how tight the line can be: asked for more, the racer
        // slides out (higher up a berm, where it is steeper) and loses speed.
        const float rate = lerpf( 1.35f, 0.8f, r.m_tuck );
        float       want = -clampf( c.m_steer, -1.0f, 1.0f ) * rate;
        if ( std::fabs( c.m_steer ) < 0.08f ) want -= r.m_psi * 1.6f;
        r.m_psiRate = approach( r.m_psiRate, want, 9.0f, dt );
        const float v = std::max( r.m_v, 1.0f );
        const float dydu = k.slopeU( r.m_s, r.m_u );
        const float mu = lerpf( gear.m_grip, gear.m_grip * 0.8f, r.m_tuck );
        const float kMax = Gravity * ( mu - dydu ) / ( v * v ), kMin = -Gravity * ( mu + dydu ) / ( v * v );
        const float kWant = kLane + r.m_psiRate / v;
        const float kap = clampf( kWant, kMin, kMax );
        const float excess = std::fabs( kWant - kap ) * v * v;
        r.m_psiRate = ( kap - kLane ) * v;
        r.m_psi = clampf( r.m_psi + r.m_psiRate * dt, -0.8f, 0.8f );
        // The lean against the snow: what the turn asks, less what the berm already leans.
        r.m_lean = approach( r.m_lean, clampf( std::atan( v * v * kap / Gravity ) + std::atan( dydu ), -0.9f, 0.9f ),
                             7.0f, dt );

        // Along: the slope, the air (less in the tuck, less in a slipstream), the snow, sliding sideways, braking,
        // the legs on the rollers.
        const float dsdl = std::cos( r.m_psi ) / lane, dudl = std::sin( r.m_psi );
        const float gl = k.slopeS( r.m_s, r.m_u ) * dsdl + dydu * dudl;
        const float cosg = 1.0f / std::sqrt( 1.0f + gl * gl ), sing = gl * cosg;
        const float cda = lerpf( gear.m_stanceDrag, gear.m_tuckDrag, r.m_tuck ) * ( 1.0f - 0.45f * r.m_draft );
        const float glide = r.m_human >= 0 ? careerBoost().m_glide : 1.0f;   // a career's wax under the player's skis
        float       a = -Gravity * sing - 0.5f * AirDensity * cda * r.m_v * r.m_v / Mass - CourseFriction * glide * Gravity * cosg;
        a -= 0.6f * excess + 0.025f * v * v * std::fabs( kap );
        a -= 3.5f * clampf( c.m_brake, 0.0f, 1.0f );
        if ( r.m_state == SxStateE::FINISHED ) a -= 2.8f;
        // The rollers: pushing the skis down the back of a wave wins speed, pushing against its front loses it;
        // soft legs neither win nor lose.
        const int stretch = k.rollerStretch( r.m_s );
        if ( stretch != r.m_rollers )
        {
            if ( r.m_rollers >= 0 ) r.m_events |= SX_PUMP_DONE;
            if ( stretch >= 0 ) r.m_pumpGain = 0.0f;
            r.m_rollers = stretch;
        }
        if ( stretch >= 0 )
        {
            const float ws = k.waveSlope( r.m_s ) * dsdl;
            const float pump = ( ws < 0.0f ? gear.m_pumpWin * -ws : -gear.m_pumpLose * ws ) * r.m_ext * clampf( r.m_v / 15.0f, 0.3f, 1.3f );
            a += pump;
            r.m_pumpGain += pump * dt;
        }
        // Slow (after a fall, or stopped on a kicker): the racer skates and poles on (a snowboarder pushes with his back
        // foot out of the binding's reach: the same push, a little weaker).
        if ( r.m_state == SxStateE::RACE && r.m_v < 4.0f && r.m_stateTime > 1.2f )
            a += ( ( m_board ? 1.2f : 1.4f ) + std::max( 0.0f, Gravity * sing ) ) * clampf( ( 4.0f - r.m_v ) / 2.0f, 0.0f, 1.0f );
        if ( r.m_passT > 0.0f )
        {
            // The burst out of the slipstream: a push that fades.
            a += 2.6f * r.m_passQ * clampf( r.m_passT / 0.6f, 0.0f, 1.0f );
            r.m_passT -= dt;
        }
        r.m_v = std::max( 0.0f, r.m_v + a * dt );

        // On along the snow; where the ground falls away faster than a free fall (a lip, a stiff racer over the
        // crest of a roller) the racer flies.
        const float dl = r.m_v * cosg * dt;
        const float sN = r.m_s + dl * dsdl, uN = r.m_u + dl * dudl;
        const float yN = k.ground( sN, uN );
        // The vertical speed the snow gave the racer in the last step (on a kicker upwards to its lip).
        // (Its height now from the snow where it is: a push across or the wall's stop between the steps moves it, the
        // snow carries it up or down with that, which is no speed of its own.)
        const float yNow = k.ground( r.m_s, r.m_u );
        const float vyG = clampf( r.m_vy, -r.m_v, r.m_v );
        const float yFree = yNow + vyG * dt - 0.5f * Gravity * dt * dt;
        // On the rollers only stiff legs still pushing while the wave rises to its crest kick the racer off it; soft
        // ones fold over it, and pushing down its back keeps the skis on the snow.
        const bool soft = stretch >= 0 && ( r.m_ext < 0.5f || k.waveSlope( r.m_s ) < 0.03f );
        r.m_s = sN;
        r.m_u = uN;
        if ( r.m_v > 6.0f && !soft && yFree > yN + 0.003f )
        {
            r.m_air = true;
            r.m_airTime = 0.0f;
            r.m_takeoffS = r.m_s;
            r.m_vh = r.m_v * cosg;
            r.m_vy = vyG;
            r.m_y = yFree;
            r.m_events |= SX_TAKEOFF;
            const SxLipS *lip = nullptr;
            for ( const SxLipS &l : k.lips() )
                if ( std::fabs( l.m_s - r.m_s ) < 2.0f ) lip = &l;
            if ( lip && r.m_preLip > 0.0f && std::fabs( r.m_preLip - lip->m_s ) < 0.5f && r.m_preQ > 0.0f )
            {
                // Pre-jumped: over the lip low, the kicker's lift soaked up.
                r.m_vy = ( r.m_vy > 0.0f ? r.m_vy * ( 1.0f - 0.85f * r.m_preQ ) : r.m_vy ) - 0.3f * r.m_preQ;
                if ( r.m_preQ > 0.6f ) r.m_events |= SX_PREJUMP;
                r.m_preQ = -1.0f;   // the knees come up in the air
            }
            else
            {
                if ( lip && lip->m_big ) r.m_events |= SX_BIG_AIR;
                r.m_preQ = 0.0f;
            }
            r.m_preLip = -1.0f;
        }
        else
        {
            r.m_vy = ( yN - yNow ) / dt;
            r.m_y = yN;
        }
        // The legs: soft over the crests of the rollers, folded before a lip with the pre-jump armed, back to the
        // stance after a landing.
        float fold = 0.0f;
        if ( stretch >= 0 ) fold = ( 1.0f - r.m_ext ) * clampf( k.wave( r.m_s ) / 0.9f, 0.0f, 1.0f ) * 0.9f;
        if ( r.m_preLip > 0.0f && r.m_preLip - r.m_s < r.m_v * 0.3f ) fold = 0.95f;
        r.m_comp = approach( r.m_comp, fold, r.m_comp > fold ? 3.0f : 10.0f, dt );
    }

    // The side walls: a racer pushed into one scrapes along it.
    const float lim = k.halfWidth( r.m_s ) - 0.4f;
    if ( std::fabs( r.m_u ) > lim )
    {
        const float side = r.m_u > 0.0f ? 1.0f : -1.0f;
        r.m_u = side * lim;
        if ( r.m_psi * side > 0.0f )
        {
            const float hit = std::fabs( std::sin( r.m_psi ) ) * r.m_v;
            r.m_v = std::max( 0.0f, r.m_v - 0.25f * hit );
            r.m_psi = -r.m_psi * 0.3f;
            if ( hit > 1.5f )
            {
                r.m_events |= SX_WALL;
                r.m_wobble = std::max( r.m_wobble, 0.6f );
            }
        }
        if ( !r.m_air ) r.m_v *= 1.0f - 0.6f * dt;
    }
    r.m_topSpeed = std::max( r.m_topSpeed, r.m_v );

    // Over the line: the time, then braking in the run-out.
    if ( r.m_state == SxStateE::RACE && r.m_s >= k.finish() )
    {
        const float vs = std::max( 1.0f, ( r.m_air ? r.m_vh : r.m_v ) * std::cos( r.m_psi ) );
        r.m_finish = raceTime() - ( r.m_s - k.finish() ) / vs - r.m_lungeGain;
        r.m_state = SxStateE::FINISHED;
        r.m_stateTime = 0.0f;
        r.m_events |= SX_FINISH;
    }
    if ( r.m_s > k.end() - 4.0f )
    {
        r.m_s = k.end() - 4.0f;
        r.m_v = 0.0f;
        r.m_vh = 0.0f;
    }
}

void SxHeat::contacts()
{
    // Every racer is a capsule on the snow plane: an axis along his heading, a radius for shoulders and arms. Two that
    // come closer than both radii are pushed apart along the line between their nearest points (so a tight pack
    // cannot be driven through, side by side or tip to tail), and what they were closing at across that line is taken
    // out of their speeds with a little spring left: the bump.
    // (Six passes: pushing one pair apart can push another together in a pack of four; the later passes only move.)
    const int n = static_cast<int>( m_racers.size() );
    for ( int pass = 0; pass < 6; ++pass )
        for ( int i = 0; i < n; ++i )
        for ( int j = i + 1; j < n; ++j )
        {
            SxRacerS &a = m_racers[i], &b = m_racers[j];
            if ( a.m_state != SxStateE::RACE || b.m_state != SxStateE::RACE ) continue;
            if ( std::fabs( a.m_y - b.m_y ) > 0.9f ) continue;
            if ( std::fabs( b.m_s - a.m_s ) > 2.0f || std::fabs( b.m_u - a.m_u ) > 1.6f ) continue;
            const float ca = std::cos( a.m_psi ), sa = std::sin( a.m_psi ), cb = std::cos( b.m_psi ), sb = std::sin( b.m_psi );
            PlaneS      na, nb;
            const float dist = segmentsNearest( { a.m_s - ca * BodyHalf, a.m_u - sa * BodyHalf }, { a.m_s + ca * BodyHalf, a.m_u + sa * BodyHalf },
                                                { b.m_s - cb * BodyHalf, b.m_u - sb * BodyHalf }, { b.m_s + cb * BodyHalf, b.m_u + sb * BodyHalf }, na, nb );
            const float reach = 2.0f * BodyRadius;
            if ( dist >= reach ) continue;
            // The line from a to b (side by side: across; one behind the other: along). Dead on each other: across.
            PlaneS nrm = { nb.m_s - na.m_s, nb.m_u - na.m_u };
            if ( dist > 1e-4f )
            {
                nrm.m_s /= dist;
                nrm.m_u /= dist;
            }
            else
                nrm = { 0.0f, b.m_u >= a.m_u ? 1.0f : -1.0f };
            const float overlap = reach - dist;
            a.m_s -= nrm.m_s * overlap * 0.5f;
            a.m_u -= nrm.m_u * overlap * 0.5f;
            b.m_s += nrm.m_s * overlap * 0.5f;
            b.m_u += nrm.m_u * overlap * 0.5f;
            if ( pass > 0 ) continue;
            // Their speeds along that line: closing is what hurts.
            const float closing = -( ( b.m_v * cb - a.m_v * ca ) * nrm.m_s + ( b.m_v * sb - a.m_v * sa ) * nrm.m_u );
            if ( closing > 0.0f )
            {
                const float push = closing * 0.6f;   // half each, with 20 % spring
                a.m_v = std::max( 0.0f, a.m_v - push * ( ca * nrm.m_s + sa * nrm.m_u ) );
                b.m_v = std::max( 0.0f, b.m_v + push * ( cb * nrm.m_s + sb * nrm.m_u ) );
            }
            const bool  cool = a.m_bumpCool <= 0.0f && b.m_bumpCool <= 0.0f;
            const float side = nrm.m_u >= 0.0f ? 1.0f : -1.0f;
            // Turned away from each other across the line.
            a.m_psi -= side * std::fabs( nrm.m_u ) * 0.05f;
            b.m_psi += side * std::fabs( nrm.m_u ) * 0.05f;
            // Tips on the tails: the one behind runs into the other's skis.
            if ( std::fabs( nrm.m_s ) > 0.8f )
            {
                SxRacerS &back = nrm.m_s > 0.0f ? a : b, &front = nrm.m_s > 0.0f ? b : a;
                if ( closing > 0.8f && cool )
                {
                    back.m_events |= SX_BUMP;
                    front.m_events |= SX_BUMP;
                    ++back.m_bumps;
                    back.m_wobble = std::max( back.m_wobble, 0.7f );
                    back.m_bumpCool = front.m_bumpCool = 0.5f;
                    if ( !back.m_air && m_rng.uniform() < clampf( ( closing - 1.2f ) * 0.12f, 0.0f, 0.3f ) *
                                                              smooth01( ( raceTime() - 4.0f ) / 4.0f ) )
                        crash( back );
                }
                continue;
            }
            // Shoulder to shoulder: hard in a tight pack, one of them may go down.
            if ( !cool ) continue;
            const float strength = overlap * 2.0f + std::max( 0.0f, closing ) * 0.5f;
            if ( strength < 0.25f ) continue;
            for ( SxRacerS *r : { &a, &b } )
            {
                r->m_events |= SX_BUMP;
                ++r->m_bumps;
                r->m_v *= 1.0f - 0.015f * strength;
                r->m_wobble = std::max( r->m_wobble, clampf( 0.5f * strength, 0.0f, 1.0f ) );
                r->m_bumpCool = 0.45f;
            }
            int pack = 0;
            for ( int k = 0; k < n; ++k )
                if ( k != i && k != j && std::fabs( m_racers[k].m_s - a.m_s ) < 3.0f &&
                     std::fabs( m_racers[k].m_u - a.m_u ) < 2.5f )
                    ++pack;
            // (Out of the gate the four sort themselves out on the wide ramp: shoulders touch, nobody falls yet.)
            const float settled = smooth01( ( raceTime() - 4.0f ) / 4.0f );
            const float p = clampf( ( strength - 0.9f ) * 0.12f * ( pack > 0 ? 1.6f : 1.0f ), 0.0f, 0.3f ) * settled;
            if ( m_rng.uniform() < p )
            {
                // The less steady of the two: the tucked, the wobbling, the less skilled.
                auto steady = [&]( const SxRacerS &r )
                {
                    return ( r.m_human >= 0 ? 0.7f : r.m_skill ) - 0.3f * r.m_tuck - 0.3f * r.m_wobble +
                           m_rng.range( 0.0f, 0.5f );
                };
                SxRacerS &down = steady( a ) < steady( b ) ? a : b;
                if ( !down.m_air ) crash( down );
            }
        }
}

void SxHeat::step( const SxControlS *controls, bool autoAll )
{
    m_clock += SxStep;
    // Slipstreams: close behind someone on about the same line.
    for ( SxRacerS &r : m_racers )
    {
        r.m_draft = 0.0f;
        if ( r.m_state != SxStateE::RACE || r.m_air )
        {
            r.m_passClock = 0.0f;
            continue;
        }
        for ( const SxRacerS &o : m_racers )
        {
            if ( &o == &r || o.m_state != SxStateE::RACE ) continue;
            const float gap = o.m_s - r.m_s, du = std::fabs( o.m_u - r.m_u );
            if ( gap > 1.2f && gap < 14.0f && du < 1.3f )
                r.m_draft = std::max( r.m_draft, ( 1.0f - ( gap - 1.2f ) / 12.8f ) * ( 1.0f - du / 1.3f ) );
        }
        r.m_passClock = r.m_draft > 0.25f ? r.m_passClock + SxStep : 0.0f;
    }
    SxControlS c[4];
    for ( size_t i = 0; i < m_racers.size(); ++i )
        c[i] = m_racers[i].m_human >= 0 && !autoAll && controls && !controls[i].m_auto
                   ? humanControls( static_cast<int>( i ), controls[i] )
                   : think( static_cast<int>( i ) );
    for ( size_t i = 0; i < m_racers.size(); ++i ) move( m_racers[i], c[i] );
    missBeats();
    contacts();
    // Nobody stays put; the heat is over when all four are through (or long after the first, the rest by distance).
    bool all = true;
    for ( SxRacerS &r : m_racers )
    {
        if ( r.m_state == SxStateE::RACE && r.m_v < 0.5f )
            r.m_still += SxStep;
        else if ( r.m_state == SxStateE::RACE )
            r.m_still = 0.0f;
        if ( r.m_state == SxStateE::FINISHED && m_firstFinish < 0.0f ) m_firstFinish = m_clock;
        all = all && r.m_state == SxStateE::FINISHED;
    }
    if ( all || ( m_firstFinish >= 0.0f && m_clock > m_firstFinish + 45.0f ) || m_clock > 400.0f ) m_over = true;
}

void SxHeat::runToEnd( float limit )
{
    while ( !m_over && m_clock < limit ) step( nullptr, true );
    m_over = true;
}

std::vector<int> SxHeat::order() const
{
    std::vector<int> o( m_racers.size() );
    std::iota( o.begin(), o.end(), 0 );
    std::stable_sort( o.begin(), o.end(),
                      [&]( int a, int b )
                      {
                          const SxRacerS &p = m_racers[a], &q = m_racers[b];
                          const bool      pf = p.m_finish >= 0.0f, qf = q.m_finish >= 0.0f;
                          if ( pf != qf ) return pf;
                          if ( pf ) return p.m_finish < q.m_finish;
                          return p.m_s > q.m_s;
                      } );
    return o;
}

float SxHeat::turnSpeed( int i ) const
{
    const SxRacerS &r = m_racers[i];
    const SxCourse &k = *m_course;
    float           dist = 0.0f;
    const int       side = k.nextTurn( r.m_s, 40.0f, dist );
    if ( side == 0 ) return 99.0f;
    // The berm's tightest point some way in, at the line the racer wants.
    float kMax = 0.0f, at = r.m_s + dist;
    for ( float d = dist; d < dist + 40.0f; d += 2.0f )
        if ( std::fabs( k.curvature( r.m_s + d ) ) > kMax )
        {
            kMax = std::fabs( k.curvature( r.m_s + d ) );
            at = r.m_s + d;
        }
    const float u = r.m_brain.m_target;
    const float radius = std::max( 6.0f, 1.0f / std::max( kMax, 1e-3f ) - side * u );
    const float help = -k.slopeU( at, u ) * side;
    return std::sqrt( Gravity * std::max( 0.2f, ( m_board ? BoardGear.m_grip : Grip ) + help ) * radius );
}

SxControlS SxHeat::think( int i )
{
    SxRacerS       &r = m_racers[i];
    SxBrainS       &b = r.m_brain;
    const SxCourse &k = *m_course;
    SxControlS      c;
    // The start: a press on each beat as planned.
    for ( int beat = SxGoBeat; beat <= SxLastBeat; ++beat )
        if ( b.m_beatAt[beat] >= 0.0f && m_clock >= b.m_beatAt[beat] && m_clock - SxStep < b.m_beatAt[beat] )
            c.m_press = true;
    if ( r.m_state == SxStateE::GATE || r.m_state == SxStateE::CRASH ) return c;
    const float v = std::max( r.m_v, 3.0f );
    if ( r.m_state == SxStateE::FINISHED )
    {
        // Through: apart into the run-out, braking.
        const float want = ( 1.5f - r.m_bib ) * 2.6f;
        c.m_steer = clampf( -( ( want - r.m_u ) * 0.4f - r.m_psi * 2.0f ), -1.0f, 1.0f );
        return c;
    }
    if ( r.m_air )
    {
        c.m_tuck = 0.3f;
        return c;
    }
    // The line: the course's, its own beside it, and where the others are. Three choices: on it, or a pass on
    // either side; a racer in the way costs, more so a slower one close ahead; the inside of the coming berm is
    // worth a little to an aggressive racer; it keeps its choice unless another is clearly better.
    float       dist = 0.0f;
    const int   side = k.nextTurn( r.m_s, 45.0f, dist );
    const float la = r.m_s + 3.0f + v * 0.5f;
    const float hw = k.halfWidth( la );
    const float base = k.line( la ) + b.m_lane * ( side != 0 && dist < 15.0f ? 0.4f : 1.0f );
    float       best = base, bestScore = -1e9f;
    const float cands[4] = { base, base + 1.9f, base - 1.9f,
                             side != 0 ? side * 0.4f * hw : base + ( base > 0.0f ? -3.0f : 3.0f ) };
    for ( float cand : cands )
    {
        cand = clampf( cand, -hw + 0.9f, hw - 0.9f );
        float score = -std::fabs( cand - base ) * 0.35f;
        if ( std::fabs( cand - b.m_target ) < 0.5f ) score += 0.4f;
        for ( size_t j = 0; j < m_racers.size(); ++j )
        {
            const SxRacerS &o = m_racers[j];
            if ( static_cast<int>( j ) == i || o.m_state == SxStateE::FINISHED ) continue;
            const float gap = o.m_s - r.m_s;
            if ( gap > -2.0f && gap < 9.0f )
            {
                const float du = std::fabs( cand - o.m_u );
                if ( du < 1.5f )
                {
                    const float cost = o.m_state == SxStateE::CRASH ? 4.0f : r.m_v > o.m_v - 0.3f ? 2.2f : 0.8f;
                    score -= ( 1.5f - du ) * cost * ( gap < 2.5f ? 2.0f : 1.0f );
                }
            }
            if ( gap > 2.0f && gap < 14.0f && side == 0 && std::fabs( cand - o.m_u ) < 0.6f ) score += 0.5f;
        }
        if ( side != 0 && dist < 30.0f && ( cand - base ) * side > 0.5f ) score += 0.3f * b.m_aggression;
        if ( score > bestScore )
        {
            bestScore = score;
            best = cand;
        }
    }
    // Closing the door: someone close behind on the inside before a berm.
    for ( const SxRacerS &o : m_racers )
    {
        if ( &o == &r || o.m_state != SxStateE::RACE ) continue;
        const float behind = r.m_s - o.m_s;
        if ( side != 0 && dist < 25.0f && behind > 0.5f && behind < 5.0f && ( o.m_u - r.m_u ) * side > 0.6f &&
             b.m_aggression > 0.55f )
            best = lerpf( best, clampf( o.m_u, -hw + 0.9f, hw - 0.9f ), 0.6f );
    }
    // A burst past (a player's tap in the overtaking ring): out of the slipstream to the free side of the racer ahead.
    if ( r.m_passT > 0.0f )
        for ( const SxRacerS &o : m_racers )
        {
            const float gap = o.m_s - r.m_s;
            if ( &o == &r || o.m_state != SxStateE::RACE || gap < -1.5f || gap > 14.0f || std::fabs( o.m_u - r.m_u ) > 1.8f )
                continue;
            const float up = clampf( o.m_u + 1.9f, -hw + 0.9f, hw - 0.9f ), down = clampf( o.m_u - 1.9f, -hw + 0.9f, hw - 0.9f );
            const float room = std::fabs( up - o.m_u ) - std::fabs( down - o.m_u );
            const int   toSide = r.m_passSide != 0 ? r.m_passSide : room >= 0.0f ? 1 : -1;
            best = toSide > 0 ? up : down;
            break;
        }
    b.m_target = approach( b.m_target, best, 3.0f, SxStep );
    // Alongside someone: a little room between the shoulders (they lean on each other only when they mean to).
    for ( const SxRacerS &o : m_racers )
    {
        if ( &o == &r || o.m_state != SxStateE::RACE ) continue;
        const float gap = o.m_s - r.m_s, du = r.m_u - o.m_u;
        if ( std::fabs( gap ) < 1.8f && std::fabs( du ) < 1.2f && b.m_aggression < 0.85f )
            b.m_target =
                clampf( b.m_target + ( du >= 0.0f ? 1.0f : -1.0f ) * ( 1.2f - std::fabs( du ) ) * 2.0f * SxStep * 8.0f,
                        -hw + 0.6f, hw - 0.6f );
    }
    c.m_steer = clampf( -( ( b.m_target - r.m_u ) * 0.55f - r.m_psi * 2.4f ), -1.0f, 1.0f );

    // Tucked where it is calm; braked before a berm too fast for the line.
    const SxZoneE z = k.zone( r.m_s );
    const bool    calm = z != SxZoneE::ROLLERS && z != SxZoneE::START && ( side == 0 || dist > 20.0f + v );
    c.m_tuck = calm ? b.m_tuckUse : 0.15f;
    const float vmax = turnSpeed( i );
    if ( v > vmax + 1.0f && dist < 28.0f )
    {
        c.m_brake = clampf( ( v - vmax - 1.0f ) / 5.0f, 0.0f, 0.8f );
        c.m_tuck = 0.0f;
    }
    // Not into someone's tails.
    for ( const SxRacerS &o : m_racers )
        if ( &o != &r && o.m_state == SxStateE::RACE && o.m_s - r.m_s > 0.3f && o.m_s - r.m_s < 2.6f &&
             std::fabs( o.m_u - r.m_u ) < 0.6f && r.m_v > o.m_v + 0.3f )
            c.m_brake = std::max( c.m_brake, 0.4f );

    // The rollers: each stretch pumped or not as planned, the timing a little early or late.
    const int stretch = k.rollerStretch( r.m_s + v * 0.2f );
    if ( stretch >= 0 && stretch != b.m_rollerSection )
    {
        b.m_rollerSection = stretch;
        b.m_pumpsHere = m_rng.uniform() < b.m_pumpSkill;
        b.m_pumpLead = 0.05f + m_rng.normal() * b.m_sigma;
    }
    if ( stretch >= 0 && b.m_pumpsHere ) c.m_hold = k.waveSlope( r.m_s + v * b.m_pumpLead ) < -0.02f;

    // The pre-jump as planned for the next lip.
    const std::vector<SxLipS> &lips = k.lips();
    for ( size_t l = 0; l < lips.size(); ++l )
    {
        if ( lips[l].m_s <= r.m_s ) continue;
        const float tau = ( lips[l].m_s - r.m_s ) / v;
        if ( !b.m_prePressed[l] && b.m_preAt[l] > 0.0f && tau <= b.m_preAt[l] )
        {
            c.m_press = true;
            b.m_prePressed[l] = true;
        }
        break;
    }
    return c;
}


void SxHeat::tapped( SxRacerS &r, SxTapE kind, float until )
{
    r.m_tapKind = static_cast<int>( kind );
    r.m_tapUntil = until;
    ++r.m_tapSeq;
    r.m_events |= SX_TAP;
}

SxHeat::CueInfoS SxHeat::cue( int i ) const
{
    const SxRacerS &r = m_racers[static_cast<size_t>( i )];
    const SxCourse &k = *m_course;
    CueInfoS        out;
    float           best = 1e9f;
    auto            offer = [&]( SxTapE kind, float until, float lead )
    {
        if ( until > -0.25f && until < best )
        {
            best = until;
            out.m_kind = kind;
            out.m_until = until;
            out.m_lead = lead;
        }
    };
    if ( r.m_state == SxStateE::GATE || ( r.m_nextBeat <= SxLastBeat && m_clock < beatTime( SxLastBeat ) + 0.25f &&
                                          r.m_state == SxStateE::RACE ) )
    {
        if ( r.m_nextBeat <= SxLastBeat ) offer( SxTapE::START, beatTime( r.m_nextBeat ) - m_clock, 0.5f );
        return out;
    }
    if ( r.m_state != SxStateE::RACE || r.m_air ) return out;
    const float v = std::max( r.m_v, 2.0f );
    if ( const SxLipS *lip = k.nextLip( r.m_s ) )
        offer( SxTapE::JUMP, ( lip->m_s - r.m_s ) / v - SxPreJumpAt, 0.9f );
    if ( !r.m_lunged && r.m_s > k.finish() - SxLungeReach * 2.0f && r.m_s < k.finish() )
        offer( SxTapE::LUNGE, ( k.finish() - r.m_s ) / v, 0.9f );
    const std::vector<Vector2> &spans = k.rollerSpans();
    for ( size_t j = 0; j < spans.size(); ++j )
        if ( r.m_s < spans[j].x + 6.0f && r.m_pumpTapped != static_cast<int>( j ) )
        {
            offer( SxTapE::PUMP, ( spans[j].x + 6.0f - r.m_s ) / v, 0.9f );
            break;
        }
    if ( r.m_draft > 0.25f && r.m_passClock > 0.0f ) offer( SxTapE::PASS, SxPassCycle - std::fmod( r.m_passClock, SxPassCycle ), 1.0f );
    return out;
}

SxControlS SxHeat::humanControls( int i, const SxControlS &c )
{
    SxRacerS       &r = m_racers[static_cast<size_t>( i )];
    const SxCourse &k = *m_course;
    SxControlS      out = c;
    out.m_press = false;
    const CueWindowS win = cueWindow( m_difficulty );
    const float      v = std::max( r.m_v, 2.0f );
    bool             press = c.m_press;

    // The start's rhythm (the gate, the pull, the pole pushes, the skating steps): a press is a beat; the helps take the
    // beats after the gate's by themselves.
    const bool startPhase = r.m_nextBeat <= SxLastBeat && m_clock < beatTime( SxLastBeat ) + 0.25f;
    if ( r.m_state == SxStateE::GATE || ( r.m_state == SxStateE::RACE && startPhase ) )
    {
        if ( press )
        {
            float bestD = 1e9f, until = 0.0f;
            for ( int b = r.m_nextBeat; b <= SxLastBeat; ++b )
                if ( std::fabs( beatTime( b ) - m_clock ) < bestD )
                {
                    bestD = std::fabs( beatTime( b ) - m_clock );
                    until = beatTime( b ) - m_clock;
                }
            if ( bestD < 0.30f ) tapped( r, SxTapE::START, until );
            out.m_press = true;
        }
        if ( r.m_state == SxStateE::RACE && c.m_helpStart && r.m_nextBeat > SxGoBeat && r.m_nextBeat <= SxLastBeat &&
             m_clock >= beatTime( r.m_nextBeat ) + 0.01f )
            out.m_press = true;
        press = false;
    }

    if ( r.m_state == SxStateE::RACE && !r.m_air )
    {
        // What the tap is for: the pre-jump before a lip, the lunge at the line, the rollers' first crest, the burst
        // out of a slipstream.
        const SxLipS *lip = k.nextLip( r.m_s );
        const float   tauLip = lip ? ( lip->m_s - r.m_s ) / v : 9.0f;
        const float   tauLine = ( k.finish() - r.m_s ) / v;
        int           pumpSpan = -1;
        const std::vector<Vector2> &spans = k.rollerSpans();
        for ( size_t j = 0; j < spans.size(); ++j )
            if ( r.m_s < spans[j].x + 6.0f && r.m_pumpTapped != static_cast<int>( j ) )
            {
                pumpSpan = static_cast<int>( j );
                break;
            }
        const float tauPump = pumpSpan >= 0 ? ( spans[static_cast<size_t>( pumpSpan )].x + 6.0f - r.m_s ) / v : 9.0f;
        const float passUntil = SxPassCycle - std::fmod( r.m_passClock, SxPassCycle );
        auto        setPump = [&]( float q, float until )
        {
            r.m_pumpTapped = pumpSpan;
            r.m_pumpQ = q;
            r.m_crests = 0;
            tapped( r, SxTapE::PUMP, until );
        };
        auto setPass = [&]( float until, int side )
        {
            const CueVerdictE ver = cueJudge( until, win );
            tapped( r, SxTapE::PASS, until );
            if ( ver == CueVerdictE::PERFECT || ver == CueVerdictE::GOOD )
            {
                r.m_passT = 1.8f;
                r.m_passQ = ver == CueVerdictE::PERFECT ? 1.0f : 0.65f;
                r.m_passSide = side;
                r.m_events |= SX_PASS;
            }
            else
            {
                r.m_v *= 0.985f;   // a tap off the beat: out of the slipstream's rhythm, a stumble
                r.m_wobble = std::max( r.m_wobble, 0.45f );
            }
            r.m_passClock = 0.0f;
        };
        if ( press )
        {
            if ( lip && tauLip < 0.6f )
            {
                out.m_press = true;
                tapped( r, SxTapE::JUMP, tauLip - SxPreJumpAt );
            }
            else if ( !r.m_lunged && tauLine < 0.6f && tauLine > -0.1f )
            {
                const CueVerdictE ver = cueJudge( tauLine, win );
                r.m_lunged = true;
                r.m_lungeGain = ver == CueVerdictE::PERFECT ? 0.04f : ver == CueVerdictE::GOOD ? 0.02f : 0.0f;
                if ( r.m_lungeGain > 0.0f ) r.m_events |= SX_LUNGE;
                tapped( r, SxTapE::LUNGE, tauLine );
            }
            else if ( pumpSpan >= 0 && tauPump < 0.7f && tauPump > -0.35f )
            {
                const CueVerdictE ver = cueJudge( tauPump, win );
                setPump( ver == CueVerdictE::PERFECT ? 1.0f : ver == CueVerdictE::GOOD ? 0.75f : 0.4f, tauPump );
            }
            else if ( r.m_draft > 0.25f && r.m_passClock > 0.0f )
            {
                const float since = std::fmod( r.m_passClock, SxPassCycle );
                const bool  lateOk = r.m_passClock > SxPassCycle && since < 0.3f;
                if ( passUntil < 0.7f || lateOk )
                    setPass( lateOk ? -since : passUntil, std::fabs( c.m_steer ) > 0.5f ? ( c.m_steer > 0.0f ? -1 : 1 ) : 0 );
            }
        }
        // The helps (Einsteiger): each at its best moment.
        if ( c.m_helpJump && lip && r.m_preLip != lip->m_s && tauLip <= SxPreJumpAt && tauLip > 0.05f ) out.m_press = true;
        if ( c.m_helpPump && pumpSpan >= 0 && tauPump <= 0.0f ) setPump( 0.85f, 0.0f );
        if ( c.m_helpLunge && !r.m_lunged && tauLine <= 0.03f )
        {
            r.m_lunged = true;
            r.m_lungeGain = 0.02f;
        }
        if ( c.m_helpPass && r.m_draft > 0.25f && r.m_passClock > SxPassCycle && std::fmod( r.m_passClock, SxPassCycle ) < 0.02f )
            setPass( 0.05f, 0 );

        // The rollers: after the tap the legs push down the back of each wave it asks for (a perfect tap: all of them).
        const int stretch = k.rollerStretch( r.m_s );
        if ( stretch >= 0 && r.m_pumpTapped == stretch )
        {
            const float ws = k.waveSlope( r.m_s + v * 0.03f );
            if ( r.m_prevWave >= 0.0f && ws < 0.0f ) ++r.m_crests;
            r.m_prevWave = ws;
            const float q = r.m_pumpQ;
            const bool  waveOn = static_cast<int>( std::floor( r.m_crests * q ) ) > static_cast<int>( std::floor( ( r.m_crests - 1 ) * q ) );
            out.m_hold = c.m_hold || ( ws < -0.02f && waveOn );
        }
        else
            r.m_prevWave = 0.0f;
    }

    // The stick and the triggers are optional: left alone, the autopilot keeps the line, tucks where it is calm and
    // brakes before a berm.
    if ( c.m_autoLine && r.m_state != SxStateE::GATE )
    {
        const SxControlS ai = think( i );
        if ( std::fabs( c.m_steer ) < 0.15f ) out.m_steer = ai.m_steer;
        if ( c.m_tuck < 0.05f ) out.m_tuck = ai.m_tuck;
        if ( c.m_brake < 0.05f ) out.m_brake = ai.m_brake;
    }
    return out;
}

}   // namespace coldgold
