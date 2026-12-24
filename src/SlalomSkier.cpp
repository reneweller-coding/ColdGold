/**
 * @file SlalomSkier.cpp
 * @brief The slalom racer: physics, gates, poles, the computer's driving, the posture.
 * @author Rene Weller
 */
#include "SlalomSkier.h"

#include "BootLeg.h"
#include "Gear.h"
#include "Cue.h"

#include "Input.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Physics.h"
#include "Puff.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <deque>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;   ///< the physics' step (s)
constexpr float Mass = 85.0f;         ///< kg with the gear
constexpr float DragArea = 0.42f;     ///< Cd A, compact and low (m^2)
constexpr float Friction = 0.035f;    ///< skis on hard, watered snow
constexpr float EdgeGrip = 20.0f;     ///< the most a set edge holds on the ice of a slalom (m/s^2, near 1.9 g)
constexpr float FlatGrip = 3.5f;      ///< flat skis: they slide (m/s^2)
constexpr float TurnLoss = 0.16f;     ///< a carved turn costs too: the edge cuts the snow (per m/s^2 of the turn)
constexpr float SlipLoss = 2.4f;      ///< sliding sideways brakes (1/s at a right angle)
constexpr float OverLoss = 0.9f;      ///< an edge pushed past its grip chatters and brakes (1/s)
constexpr float CrossLoss = 3.0f;     ///< both edges set: the skis cross and brake (1/s)
constexpr float Across = 1.05f;       ///< the stick full: the skis this far across the fall line (rad)
constexpr float WideRadius = 24.0f;   ///< a light edge carves this wide (m)
constexpr float TightRadius = 5.5f;   ///< the edge full: this tight (m; slalom skis have a 12.5 m sidecut)
constexpr float Straddle = 0.12f;     ///< a pole closer than this to the feet's middle passes between the skis (m)
constexpr float BeatLead = 0.0f;      ///< the beat lies this far before the line's inflection (m): the edge needs a moment
constexpr float FineReach = 0.30f;    ///< the stick held into the turn moves the line this far inside (m)
constexpr float PoleLength = 1.25f;   ///< a slalom racer's poles (m)

/** @brief The racers' gear: skis, poles with hand guards, goggles, the slalom helmet's chin guard. */
struct GearS
{
    Mesh m_ski = {};       ///< one ski (binding at the origin, tip towards +z)
    Mesh m_pole = {};      ///< a pole (the grip at the origin, along -y)
    Mesh m_goggles = {};   ///< goggles
    Mesh m_guard = {};     ///< the chin guard (from the helmet's middle)
    Mesh m_collar = {};    ///< the suit's collar up the neck (white: tinted with the suit)
    int  m_users = 0;      ///< sports holding it
};

GearS g_gear;   ///< shared by every racer

/**
 * @brief One ski: the binding at the origin, the tip bent up at +z.
 * @return the mesh (white: tinted)
 */
Mesh buildSki()
{
    MeshBuilder mb;
    const float w = 0.034f, t = 0.012f;
    const Color top = WHITE, side = { 150, 150, 150, 255 }, sole = { 30, 30, 34, 255 };
    const float z[] = { -1.05f, 1.30f, 1.40f, 1.48f, 1.55f, 1.60f };
    const float y[] = { 0.0f, 0.0f, 0.012f, 0.035f, 0.07f, 0.11f };
    // A slalom ski's waist: wide at tip and tail, narrow under the binding.
    auto width = [&]( float zz ) { return w * ( 1.0f + 0.35f * clampf( std::fabs( zz - 0.1f ) / 1.2f, 0.0f, 1.0f ) ); };
    for ( int i = 0; i + 1 < 6; ++i )
    {
        const Vector3 a = { 0, y[i], z[i] }, b = { 0, y[i + 1], z[i + 1] };
        const Vector3 la = { width( z[i] ), 0, 0 }, lb = { width( z[i + 1] ), 0, 0 }, up = { 0, t, 0 };
        // Each face counter-clockwise seen from outside (the top up, the sole down).
        mb.quad( b - lb + up, b + lb + up, a + la + up, a - la + up, top );
        mb.quad( a + la - up, b + lb - up, b - lb - up, a - la - up, sole );
        mb.quad( a + la + up, b + lb + up, b + lb - up, a + la - up, side );
        mb.quad( b - lb - up, b - lb + up, a - la + up, a - la - up, side );
    }
    mb.quad( { -w, t, -1.05f }, { w, t, -1.05f }, { w, -t, -1.05f }, { -w, -t, -1.05f }, side );
    mb.quad( { -0.010f, t + 0.001f, 1.25f }, { 0.010f, t + 0.001f, 1.25f }, { 0.010f, t + 0.001f, -1.0f },
             { -0.010f, t + 0.001f, -1.0f }, { 20, 20, 24, 255 } );
    addBinding( mb, { 0.0f, t, -0.02f }, 0.17f, 0.06f, BindingE::ALPINE );
    return mb.build();
}

/**
 * @brief A slalom pole: the grip, the hand guard in front of it (what knocks the gates away), the shaft, the basket.
 * @return the mesh (grey: tinted)
 */
Mesh buildPole()
{
    MeshBuilder mb;
    const Color shaft = WHITE, grip = { 60, 60, 66, 255 }, guard = { 230, 230, 236, 255 };
    mb.tube( { 0, 0.08f, 0 }, { 0, -0.12f, 0 }, 0.016f, 6, grip );
    mb.box( { 0, -0.01f, 0.055f }, { 0.035f, 0, 0 }, { 0, 0.07f, 0 }, { 0, 0, 0.012f }, guard );
    mb.tube( { 0, -0.12f, 0 }, { 0, -PoleLength, 0 }, 0.009f, 6, shaft );
    mb.frustum( { 0, -PoleLength + 0.09f, 0 }, 0.012f, 0.03f, 0.03f, 8, grip, grip, true );
    return mb.build();
}

/**
 * @brief The chin guard of a slalom helmet: a bar before the chin on two arms from the helmet's sides.
 * @return the mesh (white: tinted with the helmet's colour)
 */
Mesh buildGuard()
{
    MeshBuilder mb;
    mb.tube( { -0.05f, -0.19f, 0.135f }, { 0.05f, -0.19f, 0.135f }, 0.012f, 6, WHITE );
    for ( float s : { -1.0f, 1.0f } )
        mb.tube( { s * 0.11f, -0.08f, 0.05f }, { s * 0.05f, -0.19f, 0.135f }, 0.008f, 5, WHITE );
    return mb.build();
}

/** @brief Loads the gear if no sport holds it yet. */
void holdGear()
{
    if ( g_gear.m_users++ > 0 ) return;
    g_gear.m_ski = buildSki();
    g_gear.m_pole = buildPole();
    g_gear.m_goggles = gearGoggles();
    g_gear.m_guard = buildGuard();
    // The race suit's high collar: a short cone up the neck to the jaw, wide over the collarbones (the body's own
    // neck shows down to a V on the chest; a racer's suit closes right under the chin).
    MeshBuilder collar;
    collar.frustum( { 0, -0.8f, 0 }, 1.65f, 0.135f, 0.06f, 14, WHITE, WHITE );
    g_gear.m_collar = collar.build();
}

/** @brief Frees the gear when the last sport lets it go. */
void releaseGear()
{
    if ( g_gear.m_users <= 0 || --g_gear.m_users > 0 ) return;
    for ( Mesh *m : { &g_gear.m_ski, &g_gear.m_pole, &g_gear.m_goggles, &g_gear.m_guard, &g_gear.m_collar } )
        if ( m->vertexCount ) UnloadMesh( *m );
    g_gear = GearS{};
}

}   // namespace

void loadSlalomGear()
{
    holdGear();
}

void unloadSlalomGear()
{
    releaseGear();
}

float SlalomSkier::radius( float p )
{
    return lerpf( WideRadius, TightRadius, std::pow( clampf( p, 0.0f, 1.0f ), 0.85f ) );
}

float SlalomSkier::pressureFor( float r )
{
    return std::pow( clampf( ( WideRadius - r ) / ( WideRadius - TightRadius ), 0.0f, 1.0f ), 1.0f / 0.85f );
}

float SlalomSkier::limit() const
{
    const float v = std::max( speed(), 0.5f );
    return pressureFor( v * v / EdgeGrip );
}

void SlalomSkier::reset( const SlalomSlope &slope, int lane )
{
    m_motion.reset();
    m_cheerUp.stop();
    m_cheerT = -1.0f;
    m_state = SkierE::START;
    m_out = OutE::NONE;
    m_lane = lane;
    const float z = slope.courseZ( 0.0f ) + slope.laneOffset( lane );
    m_pos = { 0.3f, slope.height( 0.3f, z ), z };
    m_vel = { 0.0f, 0.0f, 0.0f };
    m_up = slope.normal( m_pos.x, m_pos.z );
    m_fall = std::atan2( m_up.z, m_up.x );
    m_yaw = m_fall;
    m_yawRate = 0.0f;
    m_edge = 0.0f;
    m_side = 0;
    m_pend = 0;
    m_tapX.assign( slope.turns( lane ).size(), 0.0f );
    m_apex.clear();
    m_tapDev.assign( slope.turns( lane ).size(), 0.0f );
    m_tapPre.assign( slope.turns( lane ).size(), 0.0f );
    m_sinceTap = 9.0f;
    m_fine = 0.0f;
    m_asked = { 0.0f, 0.0f };
    m_skid = 0.0f;
    m_over = 0.0f;
    m_lean = 0.0f;
    m_time = 0.0f;
    m_stateTime = 0.0f;
    m_splits[0] = m_splits[1] = 0.0f;
    m_next = 0;
    m_turn = 0;
    m_sinceEdge = 9.0f;
    m_block = 0.0f;
    m_blockTurn = -1;
    m_clear = 9.0f;
    m_hits = 0;
    m_onBeat = 0;
    m_edgesSet = 0;
    m_knocked.assign( slope.poles().size(), 0 );
    m_events = {};
}

void SlalomSkier::go()
{
    if ( m_state != SkierE::START ) return;
    // A push with both poles over the wand and a skating step: out at 3.5 m/s down the steep ramp.
    m_state = SkierE::RACE;
    m_stateTime = 0.0f;
    m_vel = Vector3{ std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) } * 3.5f;
    m_sinceEdge = 9.0f;
}

void SlalomSkier::disqualify( OutE why )
{
    if ( m_state != SkierE::RACE ) return;
    m_state = SkierE::OUT;
    m_out = why;
    m_stateTime = 0.0f;
    m_events.m_out = true;
}

void SlalomSkier::step( SlalomSlope &slope, const SlalomInputS &control )
{
    if ( m_state == SkierE::START ) return;
    const float   dt = Step;
    const Vector3 from = m_pos;
    const Vector3 n = slope.normal( m_pos.x, m_pos.z );
    m_up = n;
    m_fall = std::atan2( n.z, n.x );
    const float  speedNow = Vector3Length( m_vel );
    const bool   racing = m_state == SkierE::RACE;
    SlalomInputS in = racing ? control : SlalomInputS{};
    // A player is assisted: the racer carves his line himself, the taps only set the turns' moments.
    if ( racing && control.m_assist ) in = assist( slope, control );

    // The line: the stick points it (full: 60 degrees across the fall line).
    const float aim = m_fall + in.m_stick * Across;
    const float want = wrapAngle( aim - m_yaw );
    float       pl = in.m_left, pr = in.m_right;
    // Checking the speed: both edges brushed, the skis sliding across a little.
    if ( in.m_check > 0.0f )
    {
        const float brush = 0.3f * clampf( in.m_check, 0.0f, 1.0f );
        if ( pr >= pl ) pr = std::max( pr, brush + ( pr > 0.05f ? 0.03f : 0.0f ) );
        if ( pl >= pr ) pl = std::max( pl, brush + ( pl > 0.05f ? 0.03f : 0.0f ) );
        pl = std::max( pl, brush );
        pr = std::max( pr, brush );
    }
    m_asked = { pl, pr };
    const float p = std::max( pl, pr ), cross = std::min( pl, pr );
    int         side = pr > pl + 0.02f ? 1 : pl > pr + 0.02f ? -1 : 0;
    if ( p < 0.05f ) side = 0;

    // The next turn of the course (the rhythm's reference).
    const std::vector<TurnS> &turns = slope.turns( m_lane );
    while ( m_turn < static_cast<int>( turns.size() ) && turns[m_turn].m_x < m_pos.x - 0.3f ) ++m_turn;

    // An edge set: the knees roll the skis over from one edge to the other.
    if ( racing && side != 0 && side != m_side && p > 0.12f )
    {
        // (A player's taps are the events: the racer's own edge changes only pose him.)
        if ( !control.m_assist )
        {
            m_events.m_edge = true;
            m_events.m_edgeDir = side;
            m_events.m_edgeTiming = 9.0f;
            if ( m_turn < static_cast<int>( turns.size() ) && turns[m_turn].m_dir == side &&
                 turns[m_turn].m_edgeX > 0.0f )
            {
                const float dtEdge = ( m_pos.x - turns[m_turn].m_edgeX ) / std::max( m_vel.x, 3.0f );
                m_events.m_edgeTiming = dtEdge;
                if ( std::fabs( dtEdge ) < 0.1f ) ++m_onBeat;
            }
            ++m_edgesSet;
        }
        m_sinceEdge = 0.0f;
        m_plantSide = side;
    }
    if ( side != 0 ) m_side = side;
    m_sinceEdge += dt;

    // The edge carves its own radius, as long as the skis have not come round to where the stick points; without an
    // edge the stick only pivots the flat skis, and they slide.
    m_edge = approach( m_edge, side != 0 ? p : 0.0f, 30.0f, dt );
    const float carve = smooth01( ( m_edge - 0.06f ) / 0.14f );
    const float room = side == 0 ? 0.0f : clampf( side * want / 0.15f, 0.0f, 1.0f );
    float       wantRate =
        side * speedNow / radius( m_edge ) * carve * room + clampf( want * 3.0f, -1.6f, 1.6f ) * ( 1.0f - carve );
    if ( !racing )
    {
        // Over the line or out: the skis thrown across the slope, sliding to a stop.
        const float across = wrapAngle( m_yaw - m_fall ) >= 0.0f ? 1.0f : -1.0f;
        wantRate = clampf( wrapAngle( m_fall + across * 1.45f - m_yaw ) * 4.0f, -3.0f, 3.0f );
    }
    m_yawRate = approach( m_yawRate, wantRate, 28.0f, dt );
    m_yaw += m_yawRate * dt;

    // Along the snow: the edges turn the velocity towards the skis as far as they hold; past that they slide.
    const Vector3 heading = { std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) };
    const Vector3 h = Vector3Normalize( heading - n * Vector3DotProduct( heading, n ) );
    Vector3       v = m_vel - n * Vector3DotProduct( m_vel, n );
    const float   sp = Vector3Length( v );
    float         lateral = 0.0f, turnLoss = 0.0f;
    m_over = 0.0f;
    if ( sp > 0.3f )
    {
        const Vector3 dir = v * ( 1.0f / sp );
        const float   alpha = std::acos( clampf( Vector3DotProduct( dir, h ), -1.0f, 1.0f ) );
        const float   grip = lerpf( FlatGrip, racing ? EdgeGrip : FlatGrip, carve );
        const float   turn = std::min( alpha, grip / sp * dt );
        Vector3       axis = Vector3CrossProduct( dir, h );
        if ( Vector3Length( axis ) > 1e-6f )
        {
            axis = Vector3Normalize( axis );
            v = Vector3RotateByAxisAngle( v, axis, turn );
            lateral = ( Vector3DotProduct( axis, n ) < 0.0f ? 1.0f : -1.0f ) * sp * turn / dt;
        }
        // Past the grip the edge chatters, the tails break away and brake; sliding sideways brakes hard.
        m_over = racing ? clampf( sp * std::fabs( m_yawRate ) / EdgeGrip - 1.0f, 0.0f, 1.0f ) * carve : 0.0f;
        m_skid = approach( m_skid, std::max( clampf( ( alpha - 0.05f ) / 0.45f, 0.0f, 1.0f ), m_over ), 12.0f, dt );
        const float slip = std::sin( std::min( alpha, 1.5f ) );
        v = v * std::max( 0.0f, 1.0f - ( SlipLoss * slip * slip + OverLoss * m_over + CrossLoss * cross ) * dt );
        turnLoss = TurnLoss * std::fabs( lateral );
    }
    else
        m_skid = approach( m_skid, 0.0f, 12.0f, dt );
    const Vector3 g = { 0.0f, -Gravity, 0.0f };
    const Vector3 gt = g - n * Vector3DotProduct( g, n );
    const float   sp2 = Vector3Length( v );
    const float   drag = 0.5f * AirDensity * DragArea * sp2 * sp2 / Mass;
    const float   fric = Friction * m_glide * Gravity * std::max( 0.0f, n.y );
    if ( !racing && sp2 < 0.6f )
        v = { 0.0f, 0.0f, 0.0f };   // standing still on the run-out
    else
    {
        const Vector3 dec = sp2 > 0.05f ? v * ( -( drag + fric + turnLoss ) / sp2 ) : Vector3{ 0.0f, 0.0f, 0.0f };
        v = v + ( gt + dec ) * dt;
        if ( !racing ) v = v * std::exp( -1.3f * dt );
    }
    Vector3 next = m_pos + v * dt;
    // The fences beside the piste stop a racer who runs off it.
    const float edgeZ = slope.halfWidth( next.x ) + 2.0f, offZ = next.z - slope.courseZ( next.x );
    if ( std::fabs( offZ ) > edgeZ )
    {
        next.z = slope.courseZ( next.x ) + ( offZ > 0.0f ? edgeZ : -edgeZ );
        v.z *= -0.2f;
        v = v * 0.9f;
    }
    next.y = slope.height( next.x, next.z );
    m_vel = v;
    m_pos = next;
    // The body leans into the turn as far as the turn pulls.
    m_lean = approach( m_lean, clampf( std::atan( lateral / Gravity ), -1.15f, 1.15f ), 14.0f, dt );

    if ( racing )
    {
        m_time += dt;
        judge( slope, from );
        if ( m_state == SkierE::RACE ) knockPoles( slope );
        if ( m_state == SkierE::RACE && m_pos.x >= slope.finish() )
        {
            m_state = SkierE::FINISHED;
            m_stateTime = 0.0f;
            m_events.m_finish = true;
        }
    }
}

const AssistS &assistFor( int difficulty )
{
    // Beginner: a wide window, the line runs on wide and gets back by itself, a strong pull back on it. Pro: a narrow
    // window, a late tap is as late as it is, a perfect one is worth speed.
    // The windows (perfect, good, open) equal cueWindow()'s (Cue.h); the "cue" check keeps them so.
    static const AssistS table[3] = { { 0.35f, 0.5f, 0.8f, 0.10f, 0.22f, 3.0f, 0.015f, 0.60f },
                                      { 0.60f, 0.8f, 0.5f, 0.08f, 0.17f, 3.0f, 0.03f, 0.50f },
                                      { 1.00f, 1.2f, 0.1f, 0.05f, 0.11f, 3.0f, 0.07f, 0.45f } };
    return table[std::clamp( difficulty, 0, 2 )];
}

int SlalomTaps::read( const SlalomInputS &raw )
{
    // A flick of the stick, an arrow or the d-pad (the stick's axis) or a squeezed trigger: past 0.6 it taps, and it
    // must come back below 0.3 before it taps again, so a held direction taps once.
    const float side[2] = { std::max( -raw.m_stick, raw.m_left ), std::max( raw.m_stick, raw.m_right ) };
    int         tap = 0;
    for ( int k = 0; k < 2; ++k )
    {
        if ( side[k] < 0.3f )
            m_armed[k] = true;
        else if ( side[k] > 0.6f && m_armed[k] )
        {
            m_armed[k] = false;
            tap = k == 1 ? 1 : -1;
        }
    }
    return tap;
}

float SlalomSkier::beatX( const SlalomSlope &slope, int turn ) const
{
    // The line's inflection (where its curvature changes sign: one turn ends, the next begins), a moment before.
    const std::vector<Vector2> &l = slope.line( m_lane );
    const size_t                i = static_cast<size_t>( turn ) + 1;
    if ( i >= l.size() ) return 0.0f;
    return 0.5f * ( l[i - 1].x + l[i].x ) - BeatLead;
}

SlalomInputS SlalomSkier::demoHand( const SlalomSlope &slope, float late ) const
{
    SlalomInputS in;
    in.m_assist = true;
    const std::vector<TurnS> &turns = slope.turns( m_lane );
    if ( m_state == SkierE::RACE && m_pend < static_cast<int>( turns.size() ) && untilBeat( slope ) <= -late )
        in.m_tap = turns[m_pend].m_dir;
    return in;
}

float SlalomSkier::untilBeat( const SlalomSlope &slope ) const
{
    if ( m_state != SkierE::RACE || m_pend >= static_cast<int>( slope.turns( m_lane ).size() ) ) return 9.0f;
    return ( beatX( slope, m_pend ) - m_pos.x ) / std::max( m_vel.x, 3.0f );
}

float SlalomSkier::baseLine( const SlalomSlope &slope, int turn, float x ) const
{
    const std::vector<Vector2> &l = slope.line( m_lane );
    const Vector2               a = l[static_cast<size_t>( turn )], b = l[static_cast<size_t>( turn ) + 1];
    const float az = turn >= 1 && turn - 1 < static_cast<int>( m_apex.size() ) ? m_apex[turn - 1] : a.y;
    const float u = clampf( ( x - a.x ) / std::max( b.x - a.x, 1e-3f ), 0.0f, 1.0f );
    return lerpf( az, b.y, u < 0.5f ? 2.0f * u * u : 1.0f - 2.0f * ( 1.0f - u ) * ( 1.0f - u ) );
}

float SlalomSkier::assistLine( const SlalomSlope &slope, float x ) const
{
    const std::vector<Vector2> &l = slope.line( m_lane );
    if ( l.size() < 2 ) return slope.lineZ( m_lane, x );
    if ( x <= l.front().x ) return l.front().y;
    if ( x >= l.back().x ) return l.back().y;
    const auto it = std::upper_bound( l.begin(), l.end(), x, []( float v, const Vector2 &q ) { return v < q.x; } );
    // The segment into turn i - 1 (the last runs out past the finish), from where the last turn's line really reached
    // its extreme: the computer's half cosines, L. Until the tap comes the line is L up to the beat, then the racer
    // runs on as he is going (the tangent): more and more off the line the later the tap. The tap brings the line back
    // to L by the apex (or, run wide, to the extreme as far as the assist lets it be kept).
    const int turn = static_cast<int>( it - l.begin() ) - 1, count = static_cast<int>( slope.turns( m_lane ).size() );
    if ( turn > m_pend || turn >= count ) return baseLine( slope, turn, x );
    const AssistS &as = assistFor( m_assistLevel );
    const bool     tapped = turn < m_pend && turn < static_cast<int>( m_tapX.size() ) && m_tapX[turn] > 0.0f;
    if ( !tapped ) return baseLine( slope, turn, x ) + holdOffset( slope, turn, m_pos.x );
    const float xt = m_tapX[turn], b = l[static_cast<size_t>( turn ) + 1].x;
    const float w = smooth01( ( x - xt ) / std::max( b - xt, 0.5f ) );
    // A tap that came early cuts in: the line moves ahead of the racer over the next moments, not at once.
    const float pre = m_tapPre[turn], dev = pre + ( m_tapDev[turn] - pre ) * ( turn == m_pend - 1 ? smooth01( m_sinceTap / 0.15f ) : 1.0f );
    return baseLine( slope, turn, x ) + dev * ( 1.0f - w ) + as.m_wide * m_tapDev[turn] * w;
}

float SlalomSkier::holdOffset( const SlalomSlope &slope, int turn, float at ) const
{
    // The racer who has not tapped runs on as he is going from the beat: straight (the tangent of the computer's line
    // there) instead of round the turn, off the line by more and more the later he is.
    const float xb = beatX( slope, turn );
    if ( at <= xb ) return 0.0f;
    const std::vector<Vector2> &l = slope.line( m_lane );
    const Vector2               a = l[static_cast<size_t>( turn )], b = l[static_cast<size_t>( turn ) + 1];
    const float                 az = baseLine( slope, turn, a.x ), len = std::max( b.x - a.x, 1e-3f );
    const float                 u = clampf( ( xb - a.x ) / len, 0.0f, 1.0f );
    const float slopeAt = ( b.y - az ) * ( u < 0.5f ? 4.0f * u : 4.0f * ( 1.0f - u ) ) / len;
    const float off = assistFor( m_assistLevel ).m_dev * ( baseLine( slope, turn, xb ) + slopeAt * ( at - xb ) - baseLine( slope, turn, at ) );
    return clampf( off, -3.5f, 3.5f );
}

SlalomInputS SlalomSkier::assist( const SlalomSlope &slope, const SlalomInputS &in )
{
    const AssistS             &a = assistFor( m_assistLevel );
    const std::vector<TurnS>  &turns = slope.turns( m_lane );
    const std::vector<Vector2> &l = slope.line( m_lane );
    const int                  count = static_cast<int>( turns.size() );
    if ( static_cast<int>( m_tapX.size() ) != count )
    {
        m_tapX.assign( count, 0.0f );
        m_tapDev.assign( count, 0.0f );
        m_tapPre.assign( count, 0.0f );
        m_pend = 0;
        m_apex.clear();
    }
    if ( m_apex.empty() )
        for ( int k = 0; k < count; ++k ) m_apex.push_back( l[static_cast<size_t>( k ) + 1].y );
    const float vx = std::max( m_vel.x, 3.0f );
    m_sinceTap += Step;
    // A turn nobody tapped: its apex came; the line ran on as far as it got.
    while ( m_pend < count && m_pos.x >= turns[m_pend].m_x )
    {
        m_apex[m_pend] = assistLine( slope, turns[m_pend].m_x - 0.01f );
        ++m_pend;
    }
    // A tap on the next turn's side, not too early (a tap further ahead of the beat is not taken: no use in tapping
    // on and on), sets the turn's moment.
    if ( in.m_tap != 0 && m_pend < count && turns[m_pend].m_dir == in.m_tap &&
         ( m_pend == 0 || m_pos.x >= turns[m_pend - 1].m_x ) )
    {
        const float e = ( m_pos.x - beatX( slope, m_pend ) ) / vx;
        if ( e >= -a.m_open )
        {
            // Where the racer's line is against the computer's now: off it by the hold (late), or the computer's line
            // ahead of him (early: he cuts in).
            const float base = baseLine( slope, m_pend, m_pos.x );
            const float pre = holdOffset( slope, m_pend, m_pos.x );
            const float dev = e >= 0.0f ? pre : a.m_early * ( baseLine( slope, m_pend, m_pos.x - e * vx ) - base );
            m_tapX[m_pend] = m_pos.x;
            m_tapDev[m_pend] = dev;
            m_tapPre[m_pend] = pre;
            m_sinceTap = 0.0f;
            m_apex[m_pend] = l[static_cast<size_t>( m_pend ) + 1].y + a.m_wide * dev;
            ++m_pend;
            const float miss = std::fabs( e );
            m_events.m_edge = true;
            m_events.m_edgeDir = in.m_tap;
            m_events.m_edgeTiming = e;
            m_events.m_grade = miss <= a.m_perfect ? GradeE::PERFECT
                               : miss <= a.m_good  ? GradeE::GOOD
                               : e < 0.0f          ? GradeE::EARLY
                                                   : GradeE::LATE;
            ++m_edgesSet;
            if ( miss <= a.m_good ) ++m_onBeat;
            // The racer pushes off the new edge: a perfect turn is worth a little speed.
            if ( miss < a.m_perfect ) m_vel = m_vel * ( 1.0f + a.m_bonus * ( 1.0f - miss / a.m_perfect ) );
            m_sinceEdge = 0.0f;
            m_plantSide = in.m_tap;
        }
    }
    // The stick held into the turn: a little tighter (out of it: looser). Never needed.
    int dir = 0;
    for ( int k = 0; k < count; ++k )
        if ( turns[k].m_x >= m_pos.x - 0.3f )
        {
            dir = turns[k].m_dir;
            break;
        }
    m_fine = approach( m_fine, clampf( in.m_stick * static_cast<float>( dir ), -1.0f, 1.0f ), 6.0f, Step );
    const float inside = FineReach * m_fine * static_cast<float>( dir );
    SlalomInputS out =
        follow( [&]( float x ) { return assistLine( slope, x ) + inside; }, a.m_catch, 1.0f, nullptr );
    out.m_check = in.m_check;
    return out;
}

void SlalomSkier::judge( const SlalomSlope &slope, Vector3 from )
{
    const std::vector<SlalomGateS> &gates = slope.gates( m_lane );
    const int                       count = static_cast<int>( gates.size() );
    while ( m_next < count && m_state == SkierE::RACE )
    {
        const SlalomGateS &g = gates[m_next];
        bool               passed = false;
        OutE               why = OutE::NONE;
        if ( !g.m_closed )
        {
            // An open gate: where the racer crosses its line, beyond the turning pole and inside the outside one.
            if ( !( from.x < g.m_a.x && m_pos.x >= g.m_a.x ) ) break;
            const float u = ( g.m_a.x - from.x ) / std::max( m_pos.x - from.x, 1e-5f );
            const float zc = lerpf( from.z, m_pos.z, u );
            const float s = g.m_side * ( zc - g.m_a.y ), w = std::fabs( g.m_b.y - g.m_a.y );
            if ( s > -Straddle ) m_clear = std::min( m_clear, s );
            if ( s >= Straddle && s <= w + 0.35f )
                passed = true;
            else
                why = std::fabs( s ) < Straddle ? OutE::STRADDLE : OutE::MISSED;
        }
        else
        {
            // A closed gate: the racer crosses the fall line between its two poles (above it he is still coming).
            const float zf = g.m_a.y, d0 = from.z - zf, d1 = m_pos.z - zf;
            if ( d0 * d1 <= 0.0f && d0 != d1 )
            {
                const float xc = lerpf( from.x, m_pos.x, d0 / ( d0 - d1 ) );
                if ( xc > g.m_a.x + Straddle && xc < g.m_b.x - Straddle )
                    passed = true;
                else if ( std::fabs( xc - g.m_a.x ) <= Straddle || std::fabs( xc - g.m_b.x ) <= Straddle )
                    why = OutE::STRADDLE;
                else if ( xc > g.m_b.x )
                    why = OutE::MISSED;
            }
            if ( !passed && why == OutE::NONE && m_pos.x > g.m_b.x + 0.6f ) why = OutE::MISSED;
            if ( !passed && why == OutE::NONE ) break;
        }
        if ( why != OutE::NONE )
        {
            m_state = SkierE::OUT;
            m_out = why;
            m_stateTime = 0.0f;
            m_events.m_out = true;
            break;
        }
        ++m_next;
        m_events.m_gate = true;
        // Intermediate times after a third and two thirds of the gates.
        for ( int k = 0; k < 2; ++k )
            if ( m_next == ( count * ( k + 1 ) ) / 3 && m_splits[k] == 0.0f )
            {
                m_splits[k] = m_time;
                m_events.m_split = true;
            }
    }
}

void SlalomSkier::knockPoles( SlalomSlope &slope )
{
    std::vector<PoleS> &poles = slope.poles();
    if ( m_knocked.size() != poles.size() ) m_knocked.assign( poles.size(), 0 );
    const float   sp = speed();
    const Vector3 right = { -std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    // The outside hand reaches the pole a moment before the body does: it is looked for a tenth of a second ahead.
    const Vector3 ahead = m_pos + m_vel * 0.1f;
    for ( size_t i = 0; i < poles.size(); ++i )
    {
        const PoleS &p = poles[i];
        if ( m_knocked[i] || p.m_lane != m_lane || std::fabs( p.m_base.x - m_pos.x ) > 2.6f ) continue;
        const Vector2 d = { p.m_base.x - ahead.x, p.m_base.z - ahead.z };
        const float   dist = Vector2Length( d );
        // Leaning into the turn the racer's hand, shin and hip pass over a pole on the inside: it goes down. One on
        // the outside only the boots and the skis touch.
        const float side = d.x * right.x + d.y * right.z;
        const bool  inside = side * m_lean > 0.0f;
        const float reach = inside ? 0.35f + 0.75f * clampf( std::fabs( m_lean ) / 0.9f, 0.0f, 1.0f ) : 0.32f;
        if ( dist > reach ) continue;
        // Knocked forward along the racer's way and away from him: down under the leaning body, up again behind it.
        Vector2     along = { m_vel.x, m_vel.z };
        const float l = Vector2Length( along );
        along = l > 0.1f ? along * ( 1.0f / l ) : Vector2{ 1.0f, 0.0f };
        const Vector2 away = dist > 0.05f ? d * ( 1.0f / dist ) : Vector2{ 0.0f, side >= 0.0f ? 1.0f : -1.0f };
        slope.knock( static_cast<int>( i ), Vector2Normalize( along * 0.9f + away * 0.45f ), 9.0f + 0.6f * sp );
        m_knocked[i] = 1;
        ++m_hits;
        m_events.m_hit = true;
        m_events.m_hitStrength = clampf( sp / 14.0f, 0.2f, 1.0f );
        if ( !inside ) m_vel = m_vel * 0.985f;   // caught with the body, not cleared: it costs a little
    }
}

SlalomInputS SlalomSkier::autopilot( const SlalomSlope &slope, float pace, const Ghost *ref ) const
{
    return follow( [&]( float x ) { return slope.lineZ( m_lane, x ); }, 3.0f, pace, ref );
}

SlalomInputS SlalomSkier::follow( const std::function<float( float )> &line, float catchUp, float pace,
                                  const Ghost *ref ) const
{
    SlalomInputS in;
    if ( m_state != SkierE::RACE ) return in;
    // Along its line: the line's own direction a moment ahead, turned towards the line by how far off it is, and
    // into the line's own turn there.
    const float sp = std::max( speed(), 2.0f );
    const float xm = m_pos.x + sp * 0.1f;
    const float z0 = line( xm - 0.5f ), z1 = line( xm ), z2 = line( xm + 0.5f );
    const float d1 = z2 - z0, d2 = ( z2 - 2.0f * z1 + z0 ) * 4.0f;
    const float kappa = d2 / std::pow( 1.0f + d1 * d1, 1.5f );
    const float off = line( m_pos.x ) - m_pos.z;
    const float head = std::atan( d1 ) + std::atan2( catchUp * off, sp );
    const float rate = wrapAngle( head - m_yaw ) * 9.0f + sp * kappa * 0.8f;
    int         side = rate > 0.02f ? 1 : rate < -0.02f ? -1 : 0;
    // The stick: where the skis are to point in a moment; the trigger: the edge that carves that turn, no more than
    // the snow holds.
    float target = m_yaw + rate * 0.3f;
    float p = side != 0 ? std::min( pressureFor( sp / std::max( std::fabs( rate ), 0.05f ) ), limit() * 0.97f ) : 0.0f;
    // Its speed: no faster than the tightest bit of its line in the next second lets it carve. Faster, it checks.
    float tight = 1e6f;
    for ( float ax = 1.0f; ax < sp * 1.1f; ax += 1.5f )
    {
        const float a = m_pos.x + ax;
        const float za = line( a - 1.0f ), zb = line( a ), zc = line( a + 1.0f );
        const float k = std::fabs( zc - 2.0f * zb + za ) / std::pow( 1.0f + 0.25f * ( zc - za ) * ( zc - za ), 1.5f );
        tight = std::min( tight, 1.0f / std::max( k, 1e-4f ) );
    }
    float check = clampf( ( sp - std::sqrt( 0.9f * EdgeGrip * tight ) - 0.2f ) / 1.5f, 0.0f, 1.0f );
    // A slower racer checks its speed too while it is ahead of its pace.
    if ( ref && pace > 1.0f )
    {
        const float due = ref->timeAt( m_pos.x );
        if ( due > 0.0f && m_time < due * pace - 0.02f ) check = std::max( check, 0.6f );
    }
    in.m_stick = clampf( wrapAngle( target - m_fall ) / Across, -1.0f, 1.0f );
    if ( side > 0 ) in.m_right = p;
    if ( side < 0 ) in.m_left = p;
    // Checking: the other edge set lightly as well, the skis brushing sideways (it brakes without turning).
    const float brush = 0.28f * check;
    if ( side >= 0 ) in.m_left = std::max( in.m_left, brush );
    if ( side <= 0 ) in.m_right = std::max( in.m_right, brush );
    if ( side > 0 && in.m_right < brush + 0.03f ) in.m_right = brush + 0.03f;
    if ( side < 0 && in.m_left < brush + 0.03f ) in.m_left = brush + 0.03f;
    return in;
}

Matrix SlalomSkier::world() const
{
    // (Gliding over to the rival after a duel: shown on the way to the meeting place, turned towards it.)
    const float   w = m_meetW;
    const float   yaw = m_meetTurn > 0.0f ? m_yaw + wrapAngle( m_meetYaw - m_yaw ) * m_meetTurn : m_yaw;
    const Vector3 pos = w > 0.0f ? Vector3Lerp( m_pos, m_meetAt, w ) : m_pos;
    const Vector3 n = m_up;
    const Vector3 heading = { std::cos( yaw ), 0.0f, std::sin( yaw ) };
    const Vector3 f0 = Vector3Normalize( heading - n * Vector3DotProduct( heading, n ) );
    const Vector3 u = n, l = Vector3CrossProduct( u, f0 );
    // Into the turn about the skis' axis.
    const float   roll = -m_lean * ( 1.0f - m_meetTurn );
    const Vector3 u2 = u * std::cos( roll ) + l * std::sin( roll );
    const Vector3 l2 = l * std::cos( roll ) - u * std::sin( roll );
    const Vector3 f = Vector3CrossProduct( l2, u2 );
    Matrix        m = MatrixIdentity();
    m.m0 = l2.x, m.m1 = l2.y, m.m2 = l2.z;
    m.m4 = u2.x, m.m5 = u2.y, m.m6 = u2.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = pos.x, m.m13 = pos.y, m.m14 = pos.z;
    return m;
}

GhostFrameS SlalomSkier::frameNow() const
{
    return { m_time, m_pos.x, world(), wrapAngle( m_yaw - m_fall ), -m_lean };
}

void SlalomSkier::pose( const Figure &figure, const SlalomSlope &slope, float cheer )
{
    // The cross-block: a turn's pole on the inside, a fraction of a second away. Once begun it is that pole's until the
    // hand is back: passed, the pole lies on any side of the skis, and the next one waits for the hand.
    auto weight = []( float eta ) { return smooth01( ( 0.36f - eta ) / 0.17f ) * smooth01( ( eta + 0.30f ) / 0.26f ); };
    float want = 0.0f;
    const float since = clampf( m_poseClock - m_blockClock, 0.0f, 0.1f );
    m_blockClock = m_poseClock;
    const std::vector<TurnS> &turns = slope.turns( m_lane );
    const Vector3             right = { -std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    auto away = [&]( const TurnS &t ) { return ( t.m_x - m_pos.x ) / std::max( m_vel.x, 2.0f ); };
    if ( m_blockTurn >= static_cast<int>( turns.size() ) || m_state != SkierE::RACE ) m_blockTurn = -1;
    if ( m_blockTurn >= 0 )
    {
        want = weight( away( turns[m_blockTurn] ) );
        if ( want <= 0.0f && m_block < 0.02f ) m_blockTurn = -1;
    }
    if ( m_state == SkierE::RACE && m_blockTurn < 0 )
        for ( int k = std::max( 0, m_turn - 1 ); k < std::min( static_cast<int>( turns.size() ), m_turn + 2 ); ++k )
        {
            const TurnS &t = turns[k];
            const float  eta = away( t );
            if ( eta < 0.0f || eta > 0.36f || std::fabs( t.m_pole.y - m_pos.z ) > 1.5f ) continue;
            const float side =
                ( t.m_pole.x - m_pos.x ) * right.x + ( t.m_pole.y - m_pos.z ) * right.z >= 0.0f ? 1.0f : -1.0f;
            if ( static_cast<int>( side ) != t.m_dir ) continue;
            const float w = weight( eta );
            if ( w > want )
            {
                want = w;
                m_blockTurn = k;
                m_blockSide = t.m_dir;
            }
        }
    m_block += clampf( want - m_block, -11.0f * since, 11.0f * since );
    // Standing up once stopped after the line (or out); in the start gate crouched over the poles.
    float stand = 0.0f;
    if ( ( m_state == SkierE::FINISHED || m_state == SkierE::OUT ) && speed() < 2.5f )
        stand = smooth01( ( m_stateTime - 0.6f ) / 0.9f );
    const float delta = m_state == SkierE::START ? 0.0f : wrapAngle( m_yaw - m_fall );
    // (The feelings after the run, Cheer.h, in place of the plain arms up.)
    posture( figure, -m_lean, delta, stand, m_cheerT >= 0.0f && m_cheerUp.on() ? 0.0f : cheer, true );
}

void SlalomSkier::poseRecorded( const Figure &figure, const GhostFrameS &g )
{
    posture( figure, g.m_b, g.m_a, 0.0f, 0.0f, false );
}

void SlalomSkier::posture( const Figure &figure, float rho, float delta, float stand, float cheer, bool live )
{
    if ( !figure.ready() ) return;
    const int                                  body = m_outfit.m_female ? 1 : 0;
    const SkinModel                           &m = figure.body( body );
    const int                                  tpose = figure.clip( body, "A_TPose" );
    static thread_local std::vector<Transform> P;
    m.sample( tpose >= 0 ? tpose : figure.idleClip( body ), 0.0f, P );
    const int pelvis = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" ), head = m.head();
    const int ul = m.bone( "upperarm_l" ), ur = m.bone( "upperarm_r" );
    if ( pelvis < 0 || spine < 0 || neck < 0 || ul < 0 || ur < 0 ) return;
    // The hands closed round the grips: each finger curled at its three joints towards the palm (in the T-pose the
    // fingers point out along x, the palms down), the thumb under them.
    for ( int s = 0; s < 2; ++s )
    {
        const char *side = s == 0 ? "_l" : "_r";
        const float curl = s == 0 ? -1.0f : 1.0f;
        for ( const char *finger : { "index", "middle", "ring", "pinky" } )
        {
            const float angles[3] = { 1.25f, 1.35f, 0.9f };
            for ( int j = 0; j < 3; ++j )
            {
                const int b = m.bone( std::string( finger ) + "_0" + std::to_string( j + 1 ) + side );
                if ( b >= 0 )
                    m.turn( P, b, QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, curl * angles[j] ), P[b].translation );
            }
        }
        const int thumb = m.bone( std::string( "thumb_01" ) + side );
        if ( thumb >= 0 )
            m.turn( P, thumb,
                    QuaternionMultiply( QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -0.5f ),
                                        QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, curl * 0.35f ) ),
                    P[thumb].translation );
    }
    const bool  gate = live && m_state == SkierE::START;
    const float r = clampf( rho, -1.15f, 1.15f ) * ( 1.0f - stand );
    const float in = r >= 0.0f ? 1.0f : -1.0f;   // the turn's inside in the model (+1 left)
    const float ar = std::fabs( r ), tr = std::tan( r );
    // The knees dip through the edge change and stretch into the new turn.
    const float dip = live && m_sinceEdge < 0.3f ? std::sin( Pi * m_sinceEdge / 0.3f ) : 0.0f;
    const float crouch = gate ? 1.0f : 0.0f;

    // The hips low over the feet, a little behind them and into the turn: a compact, athletic stance, the knees and
    // the hips well bent.
    const float   hipY = lerpf( 0.77f - 0.05f * dip - 0.03f * ar - 0.10f * crouch, 0.95f, stand );
    const Vector3 hip = { in * 0.06f * smooth01( ar / 0.8f ), hipY, lerpf( -0.10f - 0.08f * crouch, -0.03f, stand ) };
    m.shift( P, pelvis, hip - P[pelvis].translation );
    // The upper body down the hill whichever way the skis point (the hips go a third of the way), bent forward over
    // the knees and tilted back towards the world's up out of the turn (angulation): the legs lean, the shoulders
    // stay nearly level.
    const float d = clampf( delta, -1.1f, 1.1f ) * ( 1.0f - stand );
    m.turn( P, pelvis, QuaternionFromAxisAngle( { 0, 1, 0 }, 0.30f * d ), P[pelvis].translation );
    const float lean = lerpf( 0.56f + 0.30f * crouch, 0.12f, stand );
    const float ang = 0.62f * r;
    Vector3     want = { -std::sin( ang ) * std::cos( lean ), std::cos( ang ) * std::cos( lean ), std::sin( lean ) };
    want = Vector3RotateByAxisAngle( want, { 0, 1, 0 }, 0.72f * d );
    m.turn( P, spine, QuaternionFromAxisAngle( { 0, 1, 0 }, 0.42f * d ), P[spine].translation );
    {
        const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
        m.turn( P, spine, QuaternionFromVector3ToVector3( now, Vector3Normalize( want ) ), P[spine].translation );
    }
    // The head up, the eyes on the next gates, held nearly level.
    m.turn( P, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, -0.80f * lean ), P[neck].translation );
    m.turn( P, neck, QuaternionFromAxisAngle( { 0, 0, 1 }, 0.35f * ( r - ang ) ), P[neck].translation );

    // The legs: both skis on the snow, which in the leaning body lies higher on the inside, so the outside leg is long
    // and the inside one folded; the inside foot a little ahead, the knees forward and into the turn.
    const char *sfx[2] = { "_l", "_r" };
    for ( int s = 0; s < 2; ++s )
    {
        const float   sx = s == 0 ? 1.0f : -1.0f;
        // (Ahead and back through the edge change, not at once: r is 0 between the turns.)
        const float   first = sx * in * smooth01( ar / 0.45f );   // 1 the inside foot .. -1 the outside one
        const float   fx = sx * 0.12f;
        const Vector3 target = { fx, 0.095f + fx * tr, gate ? 0.0f : 0.015f + 0.055f * first };
        // The shin upright across the ski, as the boot holds it, in a turn a few degrees further in than the ski.
        const float   inward = in * 0.08f * smooth01( ar / 0.6f );
        const Vector3 across = { std::cos( inward ), -std::sin( inward ), 0.0f };
        const int thigh = m.bone( std::string( "thigh" ) + sfx[s] ), calf = m.bone( std::string( "calf" ) + sfx[s] );
        const int foot = m.bone( std::string( "foot" ) + sfx[s] ), ball = m.bone( std::string( "ball" ) + sfx[s] );
        if ( thigh < 0 || calf < 0 || foot < 0 ) continue;
        reachInBoot( m, P, thigh, calf, foot, target, across, { 0.0f, 0.0f, 1.0f } );
        if ( ball >= 0 )
        {
            const Vector3 along = { 0.0f, -0.445f, 0.896f };
            const Vector3 now = Vector3Normalize( P[ball].translation - P[foot].translation );
            m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
        }
        const Vector3 ankle = P[foot].translation;
        ( s == 0 ? m_skiL : m_skiR ) = MatrixMultiply( MatrixScale( 1.0f, 1.0f, 0.64f ),
                                                       MatrixTranslate( ankle.x, ankle.x * tr, ankle.z + 0.02f ) );
    }

    // The arms before the body, wide, ready. With each edge set the inside hand of the new turn plants its pole;
    // at a pole on the inside the outside hand comes across before the body and knocks it away (the cross-block)
    // while the inside hand stays low.
    // The hands' frame: the model's up, ahead along the skis turned with the upper body, across the shoulders.
    const Vector3 axis = Vector3Normalize( P[neck].translation - P[pelvis].translation );
    const Vector3 lateral = Vector3Normalize( P[ul].translation - P[ur].translation );
    const Vector3 ahead = Vector3RotateByAxisAngle( { 0.0f, 0.0f, 1.0f }, { 0.0f, 1.0f, 0.0f }, 0.72f * d );
    const Vector3 down = { 0.0f, -1.0f, 0.0f };
    const float   plant = live && m_sinceEdge < 0.34f && !gate ? std::sin( Pi * m_sinceEdge / 0.34f ) : 0.0f;
    const float   ps = -static_cast<float>( m_blockSide );   // the blocked pole's side in the model (+1 left)
    const float   block = live ? m_block : 0.0f;
    Vector3       grips[2] = {};
    for ( int s = 0; s < 2; ++s )
    {
        const float sx = s == 0 ? 1.0f : -1.0f;
        const int   upper = s == 0 ? ul : ur;
        const int lower = m.bone( std::string( "lowerarm" ) + sfx[s] ), hand = m.bone( std::string( "hand" ) + sfx[s] );
        if ( lower < 0 || hand < 0 ) continue;
        const Vector3 sh = P[upper].translation;
        // Ready: well before the body, a little above the hips' height, wide, the forearms pointing forward (never
        // hanging beside the knees); the inside hand a little higher and ahead.
        const float lead = sx == in ? smooth01( ar / 0.35f ) : 0.0f;
        Vector3     target =
            sh + down * ( 0.31f - 0.05f * lead ) + ahead * ( 0.40f + 0.08f * lead ) + lateral * ( sx * 0.19f );
        const bool planting = ( m_plantSide > 0 ) == ( sx < 0.0f );   // a right turn: the right hand (model -x)
        if ( planting )
            target = Vector3Lerp( target, sh + down * 0.38f + ahead * 0.52f + lateral * ( sx * 0.22f ), plant );
        if ( sx == -ps )
        {
            // The outside hand across before the chest, at the shoulder's height, punching the pole away.
            const Vector3 shIn = P[ps > 0.0f ? ul : ur].translation;
            target = Vector3Lerp( target, shIn + down * 0.10f + ahead * 0.42f + lateral * ( ps * 0.12f ), block );
        }
        else
            target = Vector3Lerp( target, sh + down * 0.48f + ahead * 0.22f + lateral * ( sx * 0.12f ), block * 0.6f );
        if ( gate ) target = sh + down * 0.30f + ahead * 0.48f + lateral * ( sx * 0.06f );
        target = Vector3Lerp( target, sh - axis * 0.52f + ahead * 0.12f + lateral * ( sx * 0.18f ), stand );
        if ( cheer > 0.0f ) target = Vector3Lerp( target, sh + Vector3{ sx * 0.18f, 0.62f, 0.10f }, cheer );
        m.reach( P, upper, lower, hand, target,
                 Vector3Normalize( ahead * -1.0f + lateral * ( sx * 0.5f ) + down * 0.2f ) );
        grips[s] = P[hand].translation;
    }

    // The motion layer (the live racer's): the skis planted, the hands on the poles in the gate; the edge set, the
    // player's tap, shows at once. The skis and the grips go with the feet and the hands; the poles are aimed from
    // where the grips are now.
    // The feelings after the run (Cheer.h) over the standing racer: the skis with the feet; the poles, built below from
    // the grips as they were, are carried onto the hands afterwards.
    const bool cheering = live && m_cheerT >= 0.0f && m_cheerUp.on();
    if ( cheering )
    {
        m_cheerUp.pose( m, m_cheerT, P );
        m_skiL = m_cheerUp.carry( m_skiL, m.bone( "foot_l" ) );
        m_skiR = m_cheerUp.carry( m_skiR, m.bone( "foot_r" ) );
    }
    // The handshake with the rival after a duel (Embrace.h) over it: the upper body only, the poles hang on.
    const bool embracing = live && m_embraceT >= 0.0f && m_embrace.on();
    if ( embracing ) m_embrace.pose( m, m_embraceT, m_partner, P );
    if ( live )
    {
        MotionCueS cue;
        cue.m_world = world();
        cue.m_clock = m_poseClock;
        cue.m_hands[0] = cue.m_hands[1] = gate ? 1.0f : 0.0f;
        cue.m_snap = m_sinceEdge < 0.2f ? 1.0f : 0.0f;
        if ( cheering ) m_cheerUp.cue( cue );
        if ( embracing ) m_embrace.cue( cue );
        m_motion.apply( m, P, cue );
        if ( m_motion.active() )
        {
            m_skiL = m_motion.carry( m_skiL, m.bone( "foot_l" ) );
            m_skiR = m_motion.carry( m_skiR, m.bone( "foot_r" ) );
            if ( !cheering && !embracing )
                for ( int s = 0; s < 2; ++s )
                    grips[s] = m_motion.carry( grips[s], m.bone( s == 0 ? "hand_l" : "hand_r" ) );
        }
    }
    m.skin( P, m_bones );

    // The poles from the grips: trailing back with the tips near the snow; a plant stabs the tip in ahead beside the
    // inside ski, where it stays while the body passes it; in the start gate both ahead over the wand.
    for ( int s = 0; s < 2; ++s )
    {
        const float sx = s == 0 ? 1.0f : -1.0f;
        Vector3     dir = Vector3Normalize( down * 0.78f + ahead * -0.60f + lateral * ( sx * 0.18f ) );
        float       len = PoleLength;
        const bool  planting = ( m_plantSide > 0 ) == ( sx < 0.0f ) && plant > 0.05f;
        Vector3     tip = {};
        bool        aimed = false;
        if ( gate )
        {
            tip = { sx * 0.30f, 0.0f, 0.80f };
            aimed = true;
        }
        else if ( planting )
        {
            const float tx = sx * 0.42f;
            tip = { tx, tx * tr, 0.62f - m_sinceEdge * speed() };
            aimed = true;
        }
        else if ( stand > 0.5f )
        {
            tip = { sx * 0.30f, sx * 0.30f * tr, 0.10f };
            aimed = true;
        }
        if ( aimed )
        {
            const Vector3 to = tip - grips[s];
            const float   dist = Vector3Length( to );
            if ( dist > 0.2f )
            {
                const Vector3 aim = to * ( 1.0f / dist );
                const float   wgt = gate || stand > 0.5f ? 1.0f : plant;
                dir = Vector3Normalize( Vector3Lerp( dir, aim, wgt ) );
                len = clampf( dist, 0.9f, PoleLength );
            }
        }
        if ( cheer > 0.5f ) dir = Vector3Normalize( Vector3{ sx * 0.3f, 1.0f, 0.2f } );
        // The tip never into the snow.
        const float above = grips[s].y - grips[s].x * tr, sink = dir.y - dir.x * tr;
        if ( sink < -0.01f ) len = std::min( len, std::max( 0.4f, ( above - 0.02f ) / -sink ) );
        const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, -1.0f, 0.0f }, dir );
        ( s == 0 ? m_poleL : m_poleR ) =
            MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len / PoleLength, 1.0f ), QuaternionToMatrix( q ) ),
                            MatrixTranslate( grips[s].x, grips[s].y, grips[s].z ) );
    }

    if ( cheering || embracing )
        for ( int s = 0; s < 2; ++s )
        {
            const int hand = m.bone( s == 0 ? "hand_l" : "hand_r" );
            Matrix   &pole = s == 0 ? m_poleL : m_poleR;
            if ( cheering ) pole = m_cheerUp.carry( pole, hand );
            if ( embracing ) pole = m_embrace.carry( pole, hand );
            if ( m_motion.active() ) pole = m_motion.carry( pole, hand );
            pole = polePastHead( pole, -1.0f, P[head].translation + Vector3{ 0.0f, 0.10f, 0.0f }, s == 0 );
        }

    // Helmet, goggles and the chin guard ride on the head.
    {
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fw = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( up, fw );
        const Vector3    centre = P[head].translation + up * 0.10f + fw * 0.01f;
        Matrix b = MatrixIdentity();
        b.m0 = left.x, b.m1 = left.y, b.m2 = left.z;
        b.m4 = up.x, b.m5 = up.y, b.m6 = up.z;
        b.m8 = fw.x, b.m9 = fw.y, b.m10 = fw.z;
        b.m12 = centre.x, b.m13 = centre.y, b.m14 = centre.z;
        m_helmetAt = b;   // (the shell turns with the head)
        m_guardAt = b;
        const Vector3 gpos = centre + fw * 0.115f - up * 0.02f;
        b.m12 = gpos.x, b.m13 = gpos.y, b.m14 = gpos.z;
        m_gogglesAt = b;
    }
    // The suit's collar round the neck, from its root to the head (y scaled to the neck's length).
    {
        const Vector3 a = P[neck].translation, y = P[head].translation - a;
        Vector3       x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
        if ( Vector3Length( x ) < 1e-4f ) x = Vector3CrossProduct( y, { 1.0f, 0.0f, 0.0f } );
        x = Vector3Normalize( x );
        const Vector3 z = Vector3Normalize( Vector3CrossProduct( x, y ) );
        Matrix        c = MatrixIdentity();
        c.m0 = x.x, c.m1 = x.y, c.m2 = x.z;
        c.m4 = y.x, c.m5 = y.y, c.m6 = y.z;
        c.m8 = z.x, c.m9 = z.y, c.m10 = z.z;
        c.m12 = a.x, c.m13 = a.y, c.m14 = a.z;
        m_neckAt = c;
    }
    m_posed = true;
}

void SlalomSkier::draw( Renderer &r, const Figure &figure, const Matrix &world ) const
{
    if ( !figure.ready() || !m_posed || g_gear.m_users <= 0 ) return;
    const SkinModel &m = figure.body( m_outfit.m_female ? 1 : 0 );
    r.setSuit( m_outfit.m_suitA, m_outfit.m_suitB, m_outfit.m_suitC, m_outfit.m_layout, m_outfit.m_accent );
    // The racer's height about the skis' soles, the build on the bones (the gear below scales along).
    const Matrix               at = heightAbout( world, m_outfit.m_looks );
    const std::vector<Matrix> &bones = withBuild( m, m_bones, m_outfit.m_looks );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], bones.data(),
                       static_cast<int>( bones.size() ), at );
    }
    r.draw( g_gear.m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiL, at ), m_outfit.m_skis );
    r.draw( g_gear.m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiR, at ), m_outfit.m_skis );
    r.draw( g_gear.m_collar, SurfaceE::PLAIN, MatrixMultiply( m_neckAt, at ), m_outfit.m_suitA );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( m_helmetAt, at ), m_outfit.m_helmet );
    r.draw( g_gear.m_guard, SurfaceE::PLAIN, MatrixMultiply( m_guardAt, at ), scaleColor( m_outfit.m_helmet, 0.8f ) );
    r.draw( g_gear.m_goggles, SurfaceE::PLAIN, MatrixMultiply( gogglesOn( m_gogglesAt, 0.0f ), at ),
            lensColor( static_cast<int>( m_outfit.m_looks.m_seed % 6u ) ) );
    r.draw( g_gear.m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleL, at ), { 70, 72, 82, 255 } );
    r.draw( g_gear.m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleR, at ), { 70, 72, 82, 255 } );
}

SlalomRunS simulateRun( SlalomSlope &slope, int lane, Ghost *ghost, std::vector<TurnS> *turns, PilotE pilot,
                        const HumanS *human )
{
    SlalomSkier s;
    s.reset( slope, lane );
    s.setAssist( human ? human->m_difficulty : 1 );
    s.go();
    SlalomRunS r;
    r.m_gates = static_cast<int>( slope.gates( lane ).size() );
    // The coarse player: when the beat of a turn comes he reacts (0.15 to 0.25 s), off by up to 0.15 s either way,
    // with a full flick of the stick towards the turn, held for a tenth of a second.
    const std::vector<TurnS> &course = slope.turns( lane );
    Rng                       rng( human ? human->m_seed : 1u );
    SlalomTaps                reader;
    int                       flick = 0, flickDir = 0, armed = -1, done = -1;
    float                     tapAt = 0.0f;
    std::vector<Vector2>      edges;   // where the edges were set (x) and which way
    float                     way = 0.0f;
    Vector3                   last = s.pos();
    for ( int i = 0; s.state() == SkierE::RACE && i < 240 * 180; ++i )
    {
        SlalomInputS in;
        if ( pilot == PilotE::COMPUTER )
            in = s.autopilot( slope );
        else
        {
            in.m_assist = true;
            if ( pilot == PilotE::HUMAN )
            {
                const int p = s.pendingTurn();
                if ( p < static_cast<int>( course.size() ) )
                {
                    if ( human->m_fixed )
                    {
                        // The tuning scan: every tap the same distance from the beat (negative: early).
                        if ( done != p && ( s.pos().x - s.beatX( slope, p ) ) / std::max( s.vel().x, 3.0f ) >= human->m_delayLo )
                        {
                            done = armed = p;
                            tapAt = 0.0f;
                            flick = 25;
                            flickDir = course[p].m_dir;
                        }
                    }
                    else if ( armed != p && s.pos().x >= s.beatX( slope, p ) )
                    {
                        armed = p;
                        tapAt = s.time() + rng.range( human->m_delayLo, human->m_delayHi ) +
                                rng.range( -human->m_error, human->m_error );
                    }
                    if ( !human->m_fixed && armed == p && done != p && s.time() >= tapAt )
                    {
                        done = p;
                        flick = 25;
                        flickDir = course[p].m_dir;
                    }
                }
                SlalomInputS raw;
                raw.m_stick = flick > 0 ? static_cast<float>( flickDir ) : 0.0f;
                if ( flick > 0 ) --flick;
                in.m_tap = reader.read( raw );
                in.m_stick = raw.m_stick;
            }
        }
        s.step( slope, in );
        SkierEventsS &e = s.events();
        if ( e.m_edge && pilot == PilotE::COMPUTER ) edges.push_back( { s.pos().x, static_cast<float>( e.m_edgeDir ) } );
        if ( e.m_edge && pilot != PilotE::COMPUTER )
        {
            ++r.m_taps;
            r.m_onBeat += e.m_grade == GradeE::PERFECT || e.m_grade == GradeE::GOOD;
            r.m_timings.push_back( e.m_edgeTiming < 9.0f ? e.m_edgeTiming : 0.5f );
        }
        e = {};
        if ( ghost ) ghost->record( s.frameNow() );
        r.m_topSpeed = std::max( r.m_topSpeed, s.speed() );
        r.m_skids += s.over() > 0.05f;
        way += Vector3Distance( s.pos(), last );
        last = s.pos();
    }
    r.m_finished = s.state() == SkierE::FINISHED;
    r.m_out = s.out();
    r.m_time = s.time();
    r.m_passed = s.nextGate();
    r.m_splits[0] = s.splits()[0];
    r.m_splits[1] = s.splits()[1];
    r.m_meanSpeed = way / std::max( s.time(), 0.1f );
    r.m_clear = s.clearance();
    r.m_hits = s.hits();
    if ( ghost ) ghost->finish( s.time() );
    // The computer's edges into the turns they began: the rhythm's pulse for the players.
    if ( turns )
    {
        size_t k = 0;
        for ( const Vector2 &e : edges )
        {
            while ( k < turns->size() &&
                    ( ( *turns )[k].m_x <= e.x || ( *turns )[k].m_dir != static_cast<int>( e.y ) ) )
                ++k;
            if ( k >= turns->size() ) break;
            if ( ( *turns )[k].m_x - e.x < 14.0f ) ( *turns )[k].m_edgeX = e.x;
        }
    }
    slope.restPoles();
    return r;
}

SlalomInputS slalomControls( const InputS &in )
{
    SlalomInputS s;
    s.m_stick = clampf( in.m_jump.m_balance, -1.0f, 1.0f );
    s.m_left = in.m_triggerLeft;
    s.m_right = in.m_triggerRight;
    s.m_check = clampf( ( in.m_jump.m_posture - 0.3f ) / 0.7f, 0.0f, 1.0f );
    s.m_assist = true;
    return s;
}

void SnowMarks::mark( const SlalomSkier &s, int who, Rng &rng )
{
    if ( s.state() == SkierE::START || who < 0 || who >= 4 ) return;
    const Vector3 p = s.pos();
    if ( Vector3Distance( p, m_last[who] ) > 0.4f )
    {
        const Matrix  mm = s.world();
        const Vector3 left = { mm.m0, mm.m1, mm.m2 };
        PointS        t;
        t.m_left = p + left * 0.11f;
        t.m_right = p - left * 0.11f;
        t.m_left.y = p.y + 0.03f;
        t.m_right.y = p.y + 0.03f;
        t.m_skid = s.skid();
        t.m_who = who;
        m_points.push_back( t );
        if ( m_points.size() > 12000 ) m_points.erase( m_points.begin(), m_points.begin() + 2000 );
        m_last[who] = p;
    }
    // Over the line the racer stops with a hockey stop: once, a wide sheet of snow; a hard carve sprays off the
    // outside edge (SnowFx).
    const bool over = s.state() == SkierE::FINISHED || s.state() == SkierE::OUT;
    if ( over && !m_stopped[who] && s.skid() > 0.3f && s.speed() > 5.0f )
    {
        m_fx.hockeyStop( p, s.vel() );
        m_stopped[who] = true;
    }
    else if ( !over )
        m_stopped[who] = false;
    if ( s.state() == SkierE::RACE )
    {
        const Vector3 across = { -std::sin( s.yaw() ), 0.0f, std::cos( s.yaw() ) };
        m_fx.carve( p, across * ( s.lean() > 0.0f ? -1.0f : 1.0f ), s.vel(),
                    s.edge() * clampf( ( std::fabs( s.lean() ) - 0.15f ) / 0.55f, 0.0f, 1.0f ),
                    std::min( GetFrameTime(), 0.05f ) );   // (marked once a frame)
    }
    // Spray where the skis slide and where an edge bites hard; a cloud in a hockey stop.
    const float sp = s.speed();
    const float amount = std::max( s.skid(), s.edge() * 0.35f * clampf( std::fabs( s.lean() ) / 0.8f, 0.0f, 1.0f ) );
    if ( sp > 4.0f && amount > 0.12f )
    {
        const int     n = amount > 0.5f ? 3 : 1;
        const Vector3 side = { -std::sin( s.yaw() ), 0.0f, std::cos( s.yaw() ) };
        const float   out = s.lean() > 0.0f ? -1.0f : 1.0f;   // the snow flies off the outside
        for ( int i = 0; i < n; ++i )
        {
            PuffS f;
            f.m_pos = p + Vector3{ rng.range( -0.3f, 0.3f ), 0.08f, rng.range( -0.3f, 0.3f ) };
            f.m_vel = s.vel() * 0.45f + side * ( out * rng.range( 1.0f, 4.0f ) ) +
                      Vector3{ 0.0f, rng.range( 0.8f, 2.8f ), 0.0f };
            f.m_life = rng.range( 0.35f, 0.8f );
            m_spray.push_back( f );
        }
    }
}

void SnowMarks::update( float dt )
{
    m_fx.update( dt );
    for ( PuffS &f : m_spray )
    {
        f.m_vel.y -= 7.0f * dt;
        f.m_vel = f.m_vel * std::exp( -2.2f * dt );
        f.m_pos = f.m_pos + f.m_vel * dt;
        f.m_life -= dt;
    }
    std::erase_if( m_spray, []( const PuffS &f ) { return f.m_life <= 0.0f; } );
    if ( m_spray.size() > 900 ) m_spray.erase( m_spray.begin(), m_spray.begin() + 150 );
}

void SnowMarks::draw( const Camera3D &cam, const LightS &light, int quality )
{
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    m_fx.setQuality( quality );
    // The tracks: two thin grooves per pair of points, a little darker than the snow; skidded ones wider.
    rlBegin( RL_QUADS );
    for ( size_t i = 1; i < m_points.size(); ++i )
    {
        const PointS &a = m_points[i - 1], &b = m_points[i];
        if ( a.m_who != b.m_who || Vector3Distance( a.m_left, b.m_left ) > 1.5f ) continue;
        if ( Vector3DistanceSqr( b.m_left, cam.position ) > 140.0f * 140.0f ) continue;
        rlColor4ub( 105, 120, 150, static_cast<unsigned char>( 50 + 70 * b.m_skid ) );
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 p0 = k == 0 ? a.m_left : a.m_right, p1 = k == 0 ? b.m_left : b.m_right;
            Vector3       side = Vector3CrossProduct( Vector3Normalize( p1 - p0 ), { 0, 1, 0 } );
            side = side * ( 0.02f + 0.07f * b.m_skid );
            rlVertex3f( p0.x - side.x, p0.y, p0.z - side.z );
            rlVertex3f( p0.x + side.x, p0.y, p0.z + side.z );
            rlVertex3f( p1.x + side.x, p1.y, p1.z + side.z );
            rlVertex3f( p1.x - side.x, p1.y, p1.z - side.z );
        }
    }
    rlEnd();
    beginPuffs();
    for ( const PuffS &f : m_spray )
    {
        const unsigned char a = static_cast<unsigned char>( clampf( f.m_life * 2.2f, 0.0f, 1.0f ) * 150.0f );
        drawPuff( cam, f.m_pos, 0.20f + 0.45f * clampf( 1.0f - f.m_life, 0.0f, 1.0f ), { 246, 249, 255, a }, sun );
    }
    endPuffs();
    m_fx.draw( cam, light );
}

std::string tapHelp( bool gamepad, int line )
{
    if ( line == 0 )
        return gamepad ? L( "Jede Kurve antippen: Stick zur Seite oder ", "Tap every turn: flick the stick sideways or " ) +
                             triggerName( false ) + "/" + triggerName( true ) +
                             L( " \xE2\x80\x93 wenn sich der Ring am Tor schlie\xC3\x9F"
                                "t",
                                " \xE2\x80\x93 as the ring at the gate closes" )
                       : std::string( L( "Jede Kurve antippen: Pfeil links/rechts, wenn sich der Ring am Tor schlie\xC3\x9F"
                                         "t",
                                         "Tap every turn: left/right arrow as the ring at the gate closes" ) );
    if ( line == 1 )
        return L( "Im Takt: schnell und sauber  \xC2\xB7  zu fr\xC3\xBC"
                  "h: eng und langsam  \xC2\xB7  zu sp\xC3\xA4t: weit, das Tor in Gefahr",
                  "On the beat: fast and clean  \xC2\xB7  early: tight and slow  \xC2\xB7  late: wide, the gate at risk" );
    return gamepad ? L( "Stick in die Kurve gehalten: enger  \xC2\xB7  Stick zur\xC3\xBC"
                        "ck: bremsen",
                        "Stick held into the turn: tighter  \xC2\xB7  stick back: check the speed" )
                   : L( "Pfeil gehalten: enger  \xC2\xB7  Pfeil runter: bremsen",
                        "Arrow held: tighter  \xC2\xB7  arrow down: check the speed" );
}

std::string tapHint( bool gamepad, int dir, GradeE last )
{
    const std::string turn = dir > 0 ? std::string( L( "Rechtskurve: ", "Right turn: " ) )
                                     : std::string( L( "Linkskurve: ", "Left turn: " ) );
    const std::string how =
        gamepad ? ( dir > 0 ? L( "Stick rechts oder ", "stick right or " ) : L( "Stick links oder ", "stick left or " ) ) +
                      triggerName( dir > 0 )
                : std::string( dir > 0 ? L( "Pfeil rechts", "right arrow" ) : L( "Pfeil links", "left arrow" ) );
    if ( last == GradeE::LATE )
        return std::string( L( "Zu sp\xC3\xA4t \xE2\x80\x93 ", "Late \xE2\x80\x93 " ) ) + how +
               L( " schon beim Schlie\xC3\x9F"
                  "en des Rings",
                  " as the ring closes, not after" );
    if ( last == GradeE::EARLY )
        return std::string( L( "Zu fr\xC3\xBC"
                               "h \xE2\x80\x93 ",
                               "Early \xE2\x80\x93 " ) ) +
               how + L( " erst, wenn sich der Ring schlie\xC3\x9F"
                        "t",
                        " only as the ring closes" );
    return turn + how + L( " antippen, wenn sich der Ring schlie\xC3\x9F"
                           "t",
                           ", tap as the ring closes" );
}

void drawRhythm( const Ui &ui, const SlalomSlope &slope, const SlalomSkier &s, const RhythmFeedS &feed, float cx,
                 float y, float scale, bool gamepad )
{
    const float k = Ui::scale() * scale;
    const int   turn = s.pendingTurn();
    const auto &turns = slope.turns( s.lane() );
    const bool  next = s.state() == SkierE::RACE && turn < static_cast<int>( turns.size() );
    const Color glass = { 10, 18, 34, 150 }, ink = { 235, 240, 248, 230 }, dim = { 190, 200, 215, 200 };
    const Color good = colorBlind() ? Color{ 120, 190, 255, 240 } : Color{ 110, 235, 150, 240 };
    const Color warn = { 255, 170, 50, 240 }, bad = { 255, 110, 70, 240 };
    const Vector2 mid = { cx, y + 44.0f * k };
    DrawRectangleRounded( { cx - 152.0f * k, y - 6.0f * k, 304.0f * k, 100.0f * k }, 0.3f, 8, glass );
    const AssistS &a = assistFor( s.assistLevel() );
    // The next turn's side: its marker lit, the other one dim.
    const int due = next ? turns[turn].m_dir : 0;
    for ( int side = -1; side <= 1; side += 2 )
    {
        const float x = mid.x + side * 98.0f * k;
        const bool  lit = due == side;
        DrawRectangleRounded( { x - 40.0f * k, mid.y - 16.0f * k, 80.0f * k, 32.0f * k }, 0.5f, 6,
                              lit ? Color{ 255, 255, 255, 90 } : Color{ 255, 255, 255, 18 } );
        const std::string label = gamepad ? triggerName( side > 0 )
                                          : std::string( side < 0 ? L( "links", "left" ) : L( "rechts", "right" ) );
        ui.text( label, x, mid.y - 11.0f * k, 19.0f * k, lit ? ink : Color{ 150, 160, 178, 200 }, AlignE::CENTER );
    }
    if ( next )
    {
        // The ring closes in on the target over the last 0.8 s; the ring is green while the tap would be perfect.
        CueS cue;
        cue.m_centre = mid;
        cue.m_scale = k;
        cue.m_until = s.untilBeat( slope );
        cue.m_lead = 0.8f;
        cue.m_perfect = a.m_perfect;
        cue.m_late = a.m_good;
        cue.m_target = 18.0f;
        cue.m_spread = 28.0f;
        drawCue( cue );
        // The turn's direction as an arrow in the middle.
        const float d = static_cast<float>( due ), q = 9.0f * k;
        DrawTriangle( { mid.x + d * q, mid.y }, { mid.x - d * q * 0.7f, mid.y + q }, { mid.x - d * q * 0.7f, mid.y - q },
                      d > 0 ? Color{ 235, 240, 248, 200 } : Color{ 235, 240, 248, 200 } );
    }
    // The verdict of the last tap above it.
    if ( feed.m_grade != GradeE::NONE && feed.m_age < 1.1f )
    {
        const CueVerdictE v = feed.m_grade == GradeE::PERFECT ? CueVerdictE::PERFECT
                              : feed.m_grade == GradeE::GOOD  ? CueVerdictE::GOOD
                              : feed.m_grade == GradeE::EARLY ? CueVerdictE::EARLY
                                                              : CueVerdictE::LATE;
        drawCueVerdict( ui, v, feed.m_age, mid.x, y - 40.0f * k, k );
    }
}

void drawPulse( const SlalomSlope &slope, const SlalomSkier &s, float flash )
{
    if ( s.state() != SkierE::RACE ) return;
    const std::vector<TurnS> &turns = slope.turns( s.lane() );
    if ( s.pendingTurn() >= static_cast<int>( turns.size() ) ) return;
    const TurnS &t = turns[s.pendingTurn()];
    // The ring closes in on the pole over the last 0.6 s, then lies small and bright round it until the tap comes.
    drawCueRing3D( t.m_pole.x, t.m_pole.y, slope.height( t.m_pole.x, t.m_pole.y ), s.untilBeat( slope ), 0.6f, flash > 0.0f,
                   [&slope]( float x, float z ) { return slope.height( x, z ); } );
}

}   // namespace coldgold
