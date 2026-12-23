/**
 * @file Motion.cpp
 * @brief The motion layer: the joints' springs, the body's swing, the weight, the head and the contacts.
 * @author Rene Weller
 */
#include "Motion.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

namespace
{

constexpr float Ln2 = 0.69314718f;   ///< ln 2
constexpr float Gravity = 9.81f;     ///< m/s^2

/**
 * @param[in] halflife  a spring's half-life (s)
 * @return the rate of its critically damped decay (1/s)
 */
inline float rateOf( float halflife )
{
    return 2.0f * Ln2 / std::max( halflife, 1e-4f );
}

/**
 * @brief A critically damped spring of an offset towards zero, exact over any step (so 30 and 90 frames a second
 *        give the same curve).
 * @param[in,out] x         the offset
 * @param[in,out] v         its rate
 * @param[in]     halflife  the spring (s)
 * @param[in]     dt        the step (s)
 */
inline void settle( float &x, float &v, float halflife, float dt )
{
    const float y = rateOf( halflife ), j1 = v + x * y, e = std::exp( -y * dt );
    x = e * ( x + j1 * dt );
    v = e * ( v - j1 * y * dt );
}

/** @brief settle() for a vector. */
inline void settle( Vector3 &x, Vector3 &v, float halflife, float dt )
{
    const float   y = rateOf( halflife ), e = std::exp( -y * dt );
    const Vector3 j1 = v + x * y;
    x = ( x + j1 * dt ) * e;
    v = ( v - j1 * ( y * dt ) ) * e;
}

/**
 * @brief A critically damped spring towards a goal (held over the step).
 * @param[in,out] x         the value
 * @param[in,out] v         its rate
 * @param[in]     goal      where it goes
 * @param[in]     halflife  the spring (s)
 * @param[in]     dt        the step (s)
 */
inline void follow( float &x, float &v, float goal, float halflife, float dt )
{
    float d = x - goal;
    settle( d, v, halflife, dt );
    x = goal + d;
}

/** @brief follow() for a pair. */
inline void follow( Vector2 &x, Vector2 &v, Vector2 goal, float halflife, float dt )
{
    follow( x.x, v.x, goal.x, halflife, dt );
    follow( x.y, v.y, goal.y, halflife, dt );
}

/** @brief follow() for a vector. */
inline void follow( Vector3 &x, Vector3 &v, Vector3 goal, float halflife, float dt )
{
    Vector3 d = x - goal;
    settle( d, v, halflife, dt );
    x = goal + d;
}

/**
 * @param[in] q  a turn
 * @return it as a rotation vector (the axis times the angle), the short way round
 */
Vector3 logOf( Quaternion q )
{
    if ( q.w < 0.0f ) q = { -q.x, -q.y, -q.z, -q.w };
    const float s = std::sqrt( q.x * q.x + q.y * q.y + q.z * q.z );
    if ( s < 1e-7f ) return { 2.0f * q.x, 2.0f * q.y, 2.0f * q.z };
    const float a = 2.0f * std::atan2( s, q.w ) / s;
    return { q.x * a, q.y * a, q.z * a };
}

/**
 * @param[in] r  a rotation vector
 * @return it as a turn
 */
Quaternion expOf( Vector3 r )
{
    const float a = std::sqrt( r.x * r.x + r.y * r.y + r.z * r.z );
    if ( a < 1e-7f ) return QuaternionNormalize( { 0.5f * r.x, 0.5f * r.y, 0.5f * r.z, 1.0f } );
    const float s = std::sin( 0.5f * a ) / a;
    return { r.x * s, r.y * s, r.z * s, std::cos( 0.5f * a ) };
}

/**
 * @param[in] q  a turn
 * @param[in] w  the share
 * @return that share of it
 */
Quaternion part( Quaternion q, float w )
{
    return expOf( logOf( q ) * w );
}

/**
 * @param[in] r     a rotation vector
 * @param[in] most  the largest angle (rad)
 * @return it, no larger
 */
Vector3 limit( Vector3 r, float most )
{
    const float a = Vector3Length( r );
    return a > most ? r * ( most / a ) : r;
}

/**
 * @param[in] x     a value
 * @param[in] from  0 below this
 * @param[in] to    1 above this
 * @return the smooth step between
 */
inline float ramp( float x, float from, float to )
{
    return smooth01( ( x - from ) / std::max( to - from, 1e-4f ) );
}

/**
 * @param[in] m  a matrix (a frame, maybe scaled)
 * @return its turn
 */
Quaternion turnOf( const Matrix &m )
{
    const Vector3 x = Vector3Normalize( { m.m0, m.m1, m.m2 } ), y = Vector3Normalize( { m.m4, m.m5, m.m6 } ),
                  z = Vector3Normalize( { m.m8, m.m9, m.m10 } );
    Matrix r = MatrixIdentity();
    r.m0 = x.x, r.m1 = x.y, r.m2 = x.z;
    r.m4 = y.x, r.m5 = y.y, r.m6 = y.z;
    r.m8 = z.x, r.m9 = z.y, r.m10 = z.z;
    return QuaternionNormalize( QuaternionFromMatrix( r ) );
}

/**
 * @param[in] names  the bones' names
 * @param[in] name   one
 * @return its index, or -1
 */
int find( const std::vector<std::string> &names, const char *name )
{
    for ( size_t i = 0; i < names.size(); ++i )
        if ( names[i] == name ) return static_cast<int>( i );
    return -1;
}

/**
 * @param[in] s       a name
 * @param[in] prefix  its start
 * @return the name starts so
 */
bool starts( const std::string &s, const char *prefix )
{
    return s.rfind( prefix, 0 ) == 0;
}

}   // namespace

namespace
{

/** @return the layer writes what it does, a line a frame and figure (COLDGOLD_MOTION_LOG=1; to tune it) */
bool logging()
{
    static const bool on = std::getenv( "COLDGOLD_MOTION_LOG" ) != nullptr;
    return on;
}

/** @brief What the layer cost, summed and written at the end (COLDGOLD_MOTION_TIME=1; to measure it). */
struct CostS
{
    bool   m_on = std::getenv( "COLDGOLD_MOTION_TIME" ) != nullptr;   ///< measuring
    long   m_calls = 0;                                               ///< apply()s that ran the layer
    double m_seconds = 0.0;                                           ///< ... their time
    ~CostS()
    {
        if ( m_on && m_calls > 0 )
            std::printf( "MOTION cost: %ld calls, %.3f ms in all, %.1f us a call\n", m_calls, m_seconds * 1000.0,
                         m_seconds * 1e6 / static_cast<double>( m_calls ) );
    }
};

/** @return the cost's sums */
CostS &cost()
{
    static CostS c;
    return c;
}

}   // namespace

bool Motion::enabled()
{
    static const bool on = []()
    {
        const char *e = std::getenv( "COLDGOLD_MOTION" );
        return !( e && e[0] == '0' );
    }();
    return on;
}

Motion::RigS Motion::rigOf( const std::vector<std::string> &names, const std::vector<int> &parents,
                            const std::vector<Transform> &bind )
{
    RigS      r;
    const int n = static_cast<int>( names.size() );
    if ( static_cast<int>( parents.size() ) != n || static_cast<int>( bind.size() ) != n ) return r;
    r.m_parent = parents;
    // Every parent before its children (the glTF lists them so; checked, not trusted).
    std::vector<char> done( n, 0 );
    for ( int pass = 0; pass < n && static_cast<int>( r.m_order.size() ) < n; ++pass )
        for ( int b = 0; b < n; ++b )
            if ( !done[b] && ( parents[b] < 0 || done[parents[b]] ) )
            {
                done[b] = 1;
                r.m_order.push_back( b );
            }
    r.m_root = find( names, "root" );
    r.m_pelvis = find( names, "pelvis" );
    r.m_spine[0] = find( names, "spine_01" );
    r.m_spine[1] = find( names, "spine_02" );
    r.m_spine[2] = find( names, "spine_03" );
    r.m_neck = find( names, "neck_01" );
    r.m_head = find( names, "Head" );
    const char *sfx[2] = { "_l", "_r" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string x = sfx[s];
        r.m_clavicle[s] = find( names, ( "clavicle" + x ).c_str() );
        r.m_upper[s] = find( names, ( "upperarm" + x ).c_str() );
        r.m_lower[s] = find( names, ( "lowerarm" + x ).c_str() );
        r.m_hand[s] = find( names, ( "hand" + x ).c_str() );
        r.m_thigh[s] = find( names, ( "thigh" + x ).c_str() );
        r.m_calf[s] = find( names, ( "calf" + x ).c_str() );
        r.m_foot[s] = find( names, ( "foot" + x ).c_str() );
    }
    // The springs' groups: the hips and legs stiff, the spine softer, the arms and the head the loosest; the fingers
    // and the toes ride on their hands and feet as the sport set them.
    r.m_group.assign( n, 0 );
    for ( int b = 0; b < n; ++b )
    {
        const std::string &s = names[b];
        if ( b == r.m_pelvis || starts( s, "thigh" ) || starts( s, "calf" ) || starts( s, "foot" ) )
            r.m_group[b] = 1;
        else if ( starts( s, "spine" ) )
            r.m_group[b] = 2;
        else if ( starts( s, "clavicle" ) || starts( s, "upperarm" ) || starts( s, "lowerarm" ) || s == "hand_l" ||
                  s == "hand_r" )
            r.m_group[b] = 3;
        else if ( b == r.m_neck || b == r.m_head )
            r.m_group[b] = 4;
    }
    r.m_below.assign( n, {} );
    for ( int b = 0; b < n; ++b )
        for ( int a = b, guard = 0; a >= 0 && guard < n; a = parents[a], ++guard ) r.m_below[a].push_back( b );
    r.m_ok = static_cast<int>( r.m_order.size() ) == n && r.m_pelvis >= 0 && r.m_spine[0] >= 0 && r.m_neck >= 0 &&
             r.m_head >= 0;
    for ( int s = 0; s < 2; ++s )
        r.m_ok = r.m_ok && r.m_upper[s] >= 0 && r.m_lower[s] >= 0 && r.m_hand[s] >= 0 && r.m_thigh[s] >= 0 &&
                 r.m_calf[s] >= 0 && r.m_foot[s] >= 0;
    if ( r.m_head >= 0 ) r.m_headBind = bind[r.m_head].rotation;
    const int chest = r.m_spine[2] >= 0 ? r.m_spine[2] : r.m_spine[0];
    if ( chest >= 0 ) r.m_chestBind = bind[chest].rotation;
    return r;
}

void Motion::apply( const SkinModel &m, std::vector<Transform> &pose, const MotionCueS &cue )
{
    m_active = false;
    if ( !enabled() || cue.m_detail <= 0 )
    {
        m_fresh = true;
        return;
    }
    if ( m_rig.m_model != &m )
    {
        const int                n = m.bones();
        std::vector<std::string> names( n );
        std::vector<int>         parents( n );
        std::vector<Transform>   bind( n );
        for ( int b = 0; b < n; ++b )
        {
            names[b] = m.boneName( b );
            parents[b] = m.parent( b );
            bind[b] = m.bindPose( b );
        }
        m_rig = rigOf( names, parents, bind );
        m_rig.m_model = &m;
        m_fresh = true;
    }
    run( pose, cue );
}

void Motion::apply( const RigS &rig, std::vector<Transform> &pose, const MotionCueS &cue )
{
    m_active = false;
    if ( !enabled() || cue.m_detail <= 0 )
    {
        m_fresh = true;
        return;
    }
    if ( m_rig.m_model != rig.m_model || m_rig.m_parent.size() != rig.m_parent.size() )
    {
        m_rig = rig;
        m_fresh = true;
    }
    run( pose, cue );
}

void Motion::start( const std::vector<Transform> &pose, const MotionCueS &cue )
{
    const RigS &g = m_rig;
    const int   n = static_cast<int>( pose.size() );
    m_prevLocal.assign( n, QuaternionIdentity() );
    m_off.assign( n, Vector3{} );
    m_offVel.assign( n, Vector3{} );
    m_local.assign( n, QuaternionIdentity() );
    for ( int b = 0; b < n; ++b )
    {
        const int p = g.m_parent[b];
        m_prevLocal[b] =
            p < 0 ? pose[b].rotation : QuaternionMultiply( QuaternionInvert( pose[p].rotation ), pose[b].rotation );
    }
    const int pv = g.m_pelvis, rt = g.m_parent[pv];
    m_hipPrev = rt < 0 ? pose[pv].translation
                       : Vector3RotateByQuaternion( pose[pv].translation - pose[rt].translation,
                                                    QuaternionInvert( pose[rt].rotation ) );
    m_hipOff = m_hipVel = Vector3{};
    m_posPrev = { cue.m_world.m12, cue.m_world.m13, cue.m_world.m14 };
    m_rotPrev = turnOf( cue.m_world );
    m_velKnown = false;
    m_vel = Vector3{};
    m_acc = m_accSlow = { 0.0f, Gravity, 0.0f };
    m_yawRate = m_spin = 0.0f;
    m_sway = m_swayVel = m_swing = m_swingVel = Vector2{};
    m_give = m_giveVel = m_shift = m_shiftVel = m_lead = m_leadVel = 0.0f;
    m_steadyOff = m_steadyVel = Vector3{};
    m_headPrev = QuaternionMultiply( m_rotPrev, pose[g.m_head].rotation );
    const Quaternion face = QuaternionMultiply( pose[g.m_head].rotation, QuaternionInvert( g.m_headBind ) );
    m_look = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, face );
    m_lookVel = Vector3{};
    m_lookW = clampf( cue.m_look, 0.0f, 1.0f );
    for ( int s = 0; s < 2; ++s )
    {
        m_feet[s] = clampf( cue.m_feet[s], 0.0f, 1.0f );
        m_hands[s] = clampf( cue.m_hands[s], 0.0f, 1.0f );
        m_elbowSide[s] = Vector3{};
        m_footPrev[s] = pose[g.m_foot[s]].translation;
        m_soleQ[s] = pose[g.m_foot[s]].rotation;
        m_footRaw[s] = m_footRate[s] = m_footOff[s] = m_footVel[s] = m_soleOff[s] = m_soleVel[s] = Vector3{};
    }
    m_clock = cue.m_clock;
    m_fresh = false;
    m_started = true;
}

void Motion::run( std::vector<Transform> &pose, const MotionCueS &cue )
{
    if ( cost().m_on )
    {
        const auto t0 = std::chrono::steady_clock::now();
        work( pose, cue );
        cost().m_seconds += std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
        ++cost().m_calls;
    }
    else
        work( pose, cue );
}

void Motion::work( std::vector<Transform> &pose, const MotionCueS &cue )
{
    const RigS &g = m_rig;
    const int   n = static_cast<int>( pose.size() );
    if ( !g.m_ok || n != static_cast<int>( g.m_parent.size() ) )
    {
        m_fresh = true;
        return;
    }
    const MotionTuneS tune = cue.m_tune ? *cue.m_tune : MotionTuneS{};
    const Vector3     at = { cue.m_world.m12, cue.m_world.m13, cue.m_world.m14 };
    const Quaternion  rot = turnOf( cue.m_world );
    float             dt = cue.m_clock - m_clock;
    // A cut, a clock that went back (a replay's start) or stood still too long, a frame that leapt: afresh.
    const bool leap = !m_fresh && Vector3Distance( at, m_posPrev ) > 3.0f + 60.0f * std::max( dt, 0.0f );
    if ( m_fresh || cue.m_cut || dt < 0.0f || dt > 0.5f || leap || static_cast<int>( m_off.size() ) != n )
    {
        start( pose, cue );
        dt = 0.0f;
    }
    m_clock = cue.m_clock;
    m_step = dt;
    m_target = pose;
    const bool full = cue.m_detail >= 2;

    // The body's motion in the world: its velocity (smoothed: the physics' steps fall unevenly into the frames), the
    // force it feels (the acceleration less gravity: nothing in the air, its weight standing still), quick and slow,
    // and how fast its frame turns.
    if ( dt > 0.0f )
    {
        const Vector3 v = ( at - m_posPrev ) / dt;
        if ( !m_velKnown )
        {
            m_vel = v;
            m_velKnown = true;
        }
        else
        {
            const Vector3 before = m_vel;
            m_vel = Vector3Lerp( m_vel, v, 1.0f - std::exp( -dt / 0.06f ) );
            const Vector3 f = ( m_vel - before ) / dt + Vector3{ 0.0f, Gravity, 0.0f };
            m_acc = Vector3Lerp( m_acc, f, 1.0f - std::exp( -dt / 0.05f ) );
            m_accSlow = Vector3Lerp( m_accSlow, f, 1.0f - std::exp( -dt / 0.30f ) );
        }
        const Vector3 w = logOf( QuaternionMultiply( rot, QuaternionInvert( m_rotPrev ) ) ) / dt;
        const Vector3 up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, rot );
        m_yawRate = lerpf( m_yawRate, Vector3DotProduct( w, up ), 1.0f - std::exp( -dt / 0.12f ) );
        m_spin = lerpf( m_spin, Vector3Length( w ), 1.0f - std::exp( -dt / 0.08f ) );
        for ( int s = 0; s < 2; ++s )
        {
            const float f = clampf( cue.m_feet[s], 0.0f, 1.0f ), h = clampf( cue.m_hands[s], 0.0f, 1.0f );
            m_feet[s] = approach( m_feet[s], f, f > m_feet[s] ? 40.0f : 14.0f, dt );
            m_hands[s] = approach( m_hands[s], h, h > m_hands[s] ? 40.0f : 14.0f, dt );
        }
    }
    m_posPrev = at;
    m_rotPrev = rot;

    // The joints: what turns no faster than a body turns passes at once; what jumps is taken into the offset, and
    // the offset is eased out by its spring.
    // (A jump is told by the speed: the legs pass what a stride does, the arms what a swing or a punch does; the spine
    // and the head turn slower.)
    const float mult[5] = { 0.0f, 1.0f, 0.65f, 1.6f, 0.65f };
    const float half[5] = { 0.0f, tune.m_legs, tune.m_spine, tune.m_arms, tune.m_head };
    for ( int b : g.m_order )
    {
        const int        p = g.m_parent[b];
        const Quaternion local =
            p < 0 ? pose[b].rotation : QuaternionMultiply( QuaternionInvert( pose[p].rotation ), pose[b].rotation );
        m_local[b] = local;
        const int k = g.m_group[b];
        if ( k > 0 && dt > 0.0f )
        {
            const Vector3 d = logOf( QuaternionMultiply( local, QuaternionInvert( m_prevLocal[b] ) ) );
            const float   speed = Vector3Length( d ) / dt;
            // (A timed action passes at once, but not what no body can do: the posture switched. That is eased out quickly.)
            const float   sudden = k == 3 ? 12.0f : 16.0f;
            const float   pass = std::max( cue.m_snap * ( 1.0f - ramp( speed, sudden, 1.5f * sudden ) ),
                                           1.0f - ramp( speed, tune.m_pass * mult[k], tune.m_jump * mult[k] ) );
            const float   ease = lerpf( half[k], std::min( half[k], 0.05f ), cue.m_snap );
            // (Half of the change is taken in before the step's decay and half after it: the jump fell somewhere into
            // the frame, and so 30 and 90 frames a second ease it alike.)
            const Quaternion taken = expOf( d * ( -0.5f * ( 1.0f - pass ) ) );
            if ( pass < 1.0f ) m_off[b] = logOf( QuaternionMultiply( expOf( m_off[b] ), taken ) );
            settle( m_off[b], m_offVel[b], ease, dt );
            if ( pass < 1.0f ) m_off[b] = logOf( QuaternionMultiply( expOf( m_off[b] ), taken ) );
            m_off[b] = limit( m_off[b], 2.5f );
        }
        m_prevLocal[b] = local;
    }
    // The hips' place, in the root's frame (a sport turning the whole skeleton turns it along).
    const int pv = g.m_pelvis, rt = g.m_parent[pv];
    {
        const Vector3 hip = rt < 0 ? pose[pv].translation
                                   : Vector3RotateByQuaternion( pose[pv].translation - pose[rt].translation,
                                                                QuaternionInvert( pose[rt].rotation ) );
        if ( dt > 0.0f )
        {
            const Vector3 d = hip - m_hipPrev;
            const float   pass =
                std::max( cue.m_snap, 1.0f - ramp( Vector3Length( d ) / dt, tune.m_hipPass, tune.m_hipJump ) );
            m_hipOff = m_hipOff - d * ( 0.5f * ( 1.0f - pass ) );
            settle( m_hipOff, m_hipVel, tune.m_legs, dt );
            m_hipOff = m_hipOff - d * ( 0.5f * ( 1.0f - pass ) );
            m_hipOff = limit( m_hipOff, 0.5f );
        }
        m_hipPrev = hip;
    }

    // The feet's places, which the contact holds: a foot set down elsewhere from one frame to the next (another step,
    // the other ski ahead) slides over. A jump is told by how far the foot leaves its own path, not by its speed: a
    // foot running back under the body keeps its pace.
    for ( int s = 0; s < 2; ++s )
    {
        const Transform &f = pose[g.m_foot[s]];
        if ( dt > 0.0f )
        {
            const Vector3 raw = ( f.translation - m_footPrev[s] ) / dt;
            const Vector3 a = raw - m_footRate[s], b = raw - m_footRaw[s];
            const Vector3 off = ( Vector3Length( a ) < Vector3Length( b ) ? a : b ) * dt;
            const float   least = 0.012f + 60.0f * dt * dt;
            const float   take = ( 1.0f - cue.m_snap ) * cue.m_slide * ramp( Vector3Length( off ), least, 2.0f * least );
            m_footOff[s] = m_footOff[s] - off * ( 0.5f * take );
            settle( m_footOff[s], m_footVel[s], tune.m_legs, dt );
            m_footOff[s] = limit( m_footOff[s] - off * ( 0.5f * take ), 0.5f );
            m_footRate[s] = raw - off * ( take / dt );
            m_footRaw[s] = raw;
            const Vector3 w = logOf( QuaternionMultiply( f.rotation, QuaternionInvert( m_soleQ[s] ) ) );
            const float   part = ( 1.0f - cue.m_snap ) * cue.m_slide * ramp( Vector3Length( w ) / dt, 2.0f * tune.m_pass, 2.0f * tune.m_jump );
            const Quaternion taken = expOf( w * ( -0.5f * part ) );
            if ( part > 0.0f ) m_soleOff[s] = logOf( QuaternionMultiply( expOf( m_soleOff[s] ), taken ) );
            settle( m_soleOff[s], m_soleVel[s], tune.m_legs, dt );
            if ( part > 0.0f ) m_soleOff[s] = logOf( QuaternionMultiply( expOf( m_soleOff[s] ), taken ) );
            m_soleOff[s] = limit( m_soleOff[s], 2.5f );
        }
        m_footPrev[s] = f.translation;
        m_soleQ[s] = f.rotation;
    }

    // The body's swing, from the change of the force it feels (its frame's): the upper body tips away from a new
    // acceleration (forward as the braking starts, out of a turn as it begins) and comes back over the hips; the arms
    // swing the same way, further and slower; a landing or a bump presses the hips down. The weight goes over the
    // standing leg, the head turns into the turn.
    if ( full && dt > 0.0f )
    {
        const Quaternion back = QuaternionInvert( rot );
        const Vector3    jolt = Vector3RotateByQuaternion( m_acc, back ) - Vector3RotateByQuaternion( m_accSlow, back );
        const Vector2    sway = { clampf( -0.020f * jolt.x * tune.m_sway, -0.22f, 0.22f ),
                                  clampf( -0.020f * jolt.z * tune.m_sway, -0.22f, 0.22f ) };
        const Vector2    swing = { clampf( -0.035f * jolt.x * tune.m_swing, -0.40f, 0.40f ),
                                   clampf( -0.035f * jolt.z * tune.m_swing, -0.40f, 0.40f ) };
        const float      give = clampf( 0.006f * std::max( jolt.y, 0.0f ) * tune.m_give, 0.0f, 0.14f );
        follow( m_sway, m_swayVel, sway, 0.10f, dt );
        follow( m_swing, m_swingVel, swing, 0.13f, dt );
        follow( m_give, m_giveVel, give, 0.07f, dt );
        m_give = clampf( m_give, -0.02f, 0.16f );
        // (The planted foot carries; of two, the lower one.)
        const float lower = ( pose[g.m_foot[1]].translation.y - pose[g.m_foot[0]].translation.y ) / 0.06f;
        const float support =
            clampf( clampf( cue.m_feet[0] - cue.m_feet[1], -1.0f, 1.0f ) + 0.5f * clampf( lower, -1.0f, 1.0f ), -1.0f,
                    1.0f );
        follow( m_shift, m_shiftVel, support * tune.m_weight, 0.09f, dt );
        follow( m_lead, m_leadVel, clampf( 0.30f * m_yawRate, -0.40f, 0.40f ) * tune.m_lead, 0.15f, dt );
    }

    // The shown pose, from the root out: the joints with their offsets, the hips with theirs, the swing on the spine
    // and the shoulders.
    std::vector<Transform> &out = m_shown;
    out.resize( n );
    const Quaternion swayQ = QuaternionMultiply( QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, m_sway.y ),
                                                 QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, -m_sway.x ) );
    const Quaternion swingQ = QuaternionMultiply( QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -m_swing.y ),
                                                  QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, m_swing.x ) );
    const float      spineShare[3] = { 0.45f, 0.35f, 0.20f };
    for ( int b : g.m_order )
    {
        const int  p = g.m_parent[b];
        Quaternion local = m_local[b];
        if ( g.m_group[b] > 0 ) local = QuaternionMultiply( expOf( m_off[b] ), local );
        Transform t = pose[b];
        if ( p >= 0 )
        {
            const Vector3 rel = Vector3RotateByQuaternion( pose[b].translation - pose[p].translation,
                                                           QuaternionInvert( pose[p].rotation ) );
            t.rotation = QuaternionNormalize( QuaternionMultiply( out[p].rotation, local ) );
            t.translation = out[p].translation + Vector3RotateByQuaternion( rel, out[p].rotation );
        }
        if ( b == pv )
        {
            const Vector3 off = rt < 0 ? m_hipOff : Vector3RotateByQuaternion( m_hipOff, out[rt].rotation );
            t.translation = t.translation + off + Vector3{ 0.035f * m_shift, -m_give, -0.25f * m_give };
            if ( std::fabs( m_shift ) > 1e-4f )
                t.rotation = QuaternionMultiply( QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, 0.07f * m_shift ),
                                                 t.rotation );
        }
        else
        {
            for ( int k = 0; k < 3; ++k )
                if ( b == g.m_spine[k] )
                {
                    Quaternion q = part( swayQ, spineShare[k] );
                    if ( k == 0 )
                    {
                        // The lower back gives with the hips and keeps the shoulders level over a shifted pelvis.
                        const Quaternion give = QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, 1.6f * m_give );
                        const Quaternion level = QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, -0.056f * m_shift );
                        q = QuaternionMultiply( q, QuaternionMultiply( give, level ) );
                    }
                    t.rotation = QuaternionNormalize( QuaternionMultiply( q, t.rotation ) );
                }
            for ( int s = 0; s < 2; ++s )
                if ( b == g.m_upper[s] ) t.rotation = QuaternionNormalize( QuaternionMultiply( swingQ, t.rotation ) );
        }
        out[b] = t;
    }

    if ( full ) head( out, cue, tune, dt );
    contact( out, cue );
    if ( logging() && dt > 0.0f )
    {
        // The largest joint offset, the hips' offset, the swing, the give, the head's steadying and how far the
        // contacts had to move the feet (all against the sport's posture).
        float joint = 0.0f, feet = 0.0f;
        int   worst = 0;
        for ( int b = 0; b < n; ++b )
            if ( g.m_group[b] > 0 && Vector3Length( m_off[b] ) > joint )
            {
                joint = Vector3Length( m_off[b] );
                worst = b;
            }
        for ( int s = 0; s < 2; ++s )
            feet = std::max( feet, Vector3Distance( out[g.m_foot[s]].translation, m_target[g.m_foot[s]].translation ) );
        std::printf( "MOTION %p t=%.3f dt=%.4f joint=%.1f hip=%.1f sway=%.1f,%.1f swing=%.1f,%.1f give=%.1f shift=%.2f "
                     "lead=%.1f steady=%.1f feet=%.1f hand=%.1f v=%.1f bone=%d\n",
                     static_cast<const void *>( this ), cue.m_clock, dt, joint / DegToRad,
                     Vector3Length( m_hipOff ) * 100.0f, m_sway.x / DegToRad, m_sway.y / DegToRad, m_swing.x / DegToRad,
                     m_swing.y / DegToRad, m_give * 100.0f, m_shift, m_lead / DegToRad,
                     Vector3Length( m_steadyOff ) / DegToRad, feet * 100.0f,
                     Vector3Distance( out[g.m_hand[0]].translation, m_target[g.m_hand[0]].translation ) * 100.0f,
                     Vector3Length( m_vel ), worst );
    }
    pose = out;
    m_active = true;
    m_started = false;
}

void Motion::head( std::vector<Transform> &P, const MotionCueS &cue, const MotionTuneS &tune, float dt )
{
    const RigS      &g = m_rig;
    const int        nk = g.m_neck, hd = g.m_head;
    const Quaternion bindInv = QuaternionInvert( g.m_headBind );
    auto             face = [&]()
    { return Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, QuaternionMultiply( P[hd].rotation, bindInv ) ); };
    const int        chestBone = g.m_spine[2] >= 0 ? g.m_spine[2] : g.m_spine[0];
    const Quaternion chest = QuaternionMultiply( P[chestBone].rotation, QuaternionInvert( g.m_chestBind ) );
    const Vector3    cf = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, chest ),
                  cu = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, chest ), cl = Vector3CrossProduct( cu, cf );
    Vector3 want = face();

    // Where the sport asks the eyes to go, as far as a neck turns (to the side, up and down from the chest).
    if ( dt > 0.0f ) m_lookW = approach( m_lookW, clampf( cue.m_look, 0.0f, 1.0f ), 6.0f, dt );
    if ( m_lookW > 1e-3f )
    {
        Vector3 d = Vector3Transform( cue.m_lookAt, MatrixInvert( cue.m_world ) ) - P[hd].translation;
        if ( Vector3Length( d ) > 1e-3f )
        {
            d = Vector3Normalize( d );
            const float   yaw =
                clampf( std::atan2( Vector3DotProduct( d, cl ), Vector3DotProduct( d, cf ) ), -1.2f, 1.2f );
            const float   pitch = clampf( std::asin( clampf( Vector3DotProduct( d, cu ), -1.0f, 1.0f ) ), -0.7f, 0.6f );
            const Vector3 aim = cf * ( std::cos( pitch ) * std::cos( yaw ) ) +
                                cl * ( std::cos( pitch ) * std::sin( yaw ) ) + cu * std::sin( pitch );
            if ( m_started )
                m_look = aim;
            else if ( dt > 0.0f )
            {
                follow( m_look, m_lookVel, aim, 0.09f, dt );
                if ( Vector3Length( m_look ) > 1e-4f ) m_look = Vector3Normalize( m_look );
            }
            want = Vector3Normalize( Vector3Lerp( want, m_look, m_lookW ) );
        }
    }
    // Into the turn.
    if ( std::fabs( m_lead ) > 1e-4f ) want = Vector3RotateByQuaternion( want, QuaternionFromAxisAngle( cu, m_lead ) );
    // The neck takes a part of the turn, the head the rest.
    if ( Vector3DotProduct( face(), want ) < 0.99999f )
    {
        turn( P, nk, part( QuaternionFromVector3ToVector3( face(), want ), 0.4f ), P[nk].translation );
        turn( P, hd, QuaternionFromVector3ToVector3( face(), want ), P[hd].translation );
    }

    // The gaze kept steady: the head's turn in the world, but for the turn about the frame's up (the sport's, the
    // turn's), follows only through a spring; the lag (a few degrees at most) is the shaking taken out. A body spinning
    // in a flip or a fall takes the head with it.
    const Quaternion world = turnOf( cue.m_world );
    const Quaternion h = QuaternionMultiply( world, P[hd].rotation );
    if ( dt > 0.0f )
    {
        Vector3       d = logOf( QuaternionMultiply( h, QuaternionInvert( m_headPrev ) ) );
        const Vector3 up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, world );
        d = d - up * Vector3DotProduct( d, up );
        m_steadyOff = logOf( QuaternionMultiply( expOf( m_steadyOff ), expOf( d * -1.0f ) ) );
        settle( m_steadyOff, m_steadyVel, 0.06f, dt );
        m_steadyOff = limit( m_steadyOff, 0.14f );
    }
    m_headPrev = h;
    const float w = clampf( tune.m_steady, 0.0f, 1.0f ) * ( 1.0f - ramp( m_spin, 2.0f, 5.0f ) );
    if ( w > 1e-3f && Vector3Length( m_steadyOff ) > 1e-5f )
    {
        const Quaternion c =
            QuaternionMultiply( QuaternionMultiply( QuaternionInvert( world ), expOf( m_steadyOff * w ) ), world );
        turn( P, nk, part( c, 0.35f ), P[nk].translation );
        turn( P, hd, part( c, 0.65f ), P[hd].translation );
    }
}

void Motion::contact( std::vector<Transform> &P, const MotionCueS &cue )
{
    const RigS      &g = m_rig;
    const Quaternion world = turnOf( cue.m_world ), back = QuaternionInvert( world );
    Vector3          goal[2];
    Quaternion       turnTo[2];
    for ( int s = 0; s < 2; ++s )
    {
        const int ft = g.m_foot[s];
        goal[s] = m_target[ft].translation + m_footOff[s];
        turnTo[s] = QuaternionMultiply( expOf( m_soleOff[s] ), m_target[ft].rotation );
        if ( !cue.m_ground || m_feet[s] < 1e-3f ) continue;
        // The real surface under the foot against the model's plane: the ski tipped to the surface's slope along it
        // (about the ankle), then the foot lifted or lowered until the sole under the ankle sits on the surface.
        const Vector3 base = Vector3Transform( { goal[s].x, cue.m_base, goal[s].z }, cue.m_world );
        const Vector3 fwd = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, world );
        const float   reach = 0.6f;
        const Vector3 tip = base + fwd * reach, tail = base - fwd * reach;
        const float   a = cue.m_ground( cue.m_groundOf, tip.x, tip.z ) - tip.y;
        const float   b = cue.m_ground( cue.m_groundOf, tail.x, tail.z ) - tail.y;
        const float   pitch = clampf( std::atan2( a - b, 2.0f * reach ), -0.35f, 0.35f );
        const Quaternion tip2 = QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -pitch );
        turnTo[s] = QuaternionMultiply( tip2, turnTo[s] );
        const Vector3 sole =
            Vector3Transform( goal[s] + Vector3RotateByQuaternion( { 0.0f, cue.m_base - goal[s].y, 0.0f }, tip2 ),
                              cue.m_world );
        const float dy = clampf( cue.m_ground( cue.m_groundOf, sole.x, sole.z ) - sole.y, -0.3f, 0.3f );
        goal[s] = goal[s] + Vector3RotateByQuaternion( { 0.0f, dy, 0.0f }, back );
    }
    // Where a planted leg cannot reach its foot any more (the springs, the give or the surface took it away), the
    // hips come down to it.
    Vector3 pull = {};
    for ( int s = 0; s < 2; ++s )
    {
        if ( m_feet[s] < 1e-3f ) continue;
        const int     th = g.m_thigh[s], ca = g.m_calf[s], ft = g.m_foot[s];
        const float   limb = Vector3Distance( m_target[th].translation, m_target[ca].translation ) +
                           Vector3Distance( m_target[ca].translation, m_target[ft].translation );
        const float   most =
            std::max( 0.997f * limb, Vector3Distance( m_target[th].translation, m_target[ft].translation ) + 1e-4f );
        const Vector3 want = Vector3Lerp( P[ft].translation, goal[s], m_feet[s] );
        const Vector3 d = want - P[th].translation;
        const float   l = Vector3Length( d );
        if ( l > most && l > 1e-4f )
        {
            const Vector3 need = d * ( ( l - most ) / l );
            if ( Vector3Length( need ) > Vector3Length( pull ) ) pull = need;
        }
    }
    if ( Vector3Length( pull ) > 1e-5f )
        for ( int i : g.m_below[g.m_pelvis] ) P[i].translation = P[i].translation + pull;
    // (Where the shown limb is already there, it is left alone: a straight leg stays as straight as the sport set it.)
    for ( int s = 0; s < 2; ++s )
    {
        if ( m_feet[s] < 1e-3f ) continue;
        const int     ft = g.m_foot[s];
        const Vector3 want = Vector3Lerp( P[ft].translation, goal[s], m_feet[s] );
        if ( Vector3Distance( want, P[ft].translation ) > 2e-4f ) reach( P, g.m_thigh[s], g.m_calf[s], ft, want );
        const Quaternion q = QuaternionSlerp( P[ft].rotation, turnTo[s], m_feet[s] );
        turn( P, ft, QuaternionMultiply( q, QuaternionInvert( P[ft].rotation ) ), P[ft].translation );
    }
    // Hands holding something go back onto it.
    for ( int s = 0; s < 2; ++s )
    {
        if ( m_hands[s] < 1e-3f ) continue;
        const int     hd = g.m_hand[s];
        const Vector3 want = Vector3Lerp( P[hd].translation, m_target[hd].translation, m_hands[s] );
        if ( Vector3Distance( want, P[hd].translation ) > 2e-4f ) reachHand( P, s, want );
        const Quaternion q = QuaternionSlerp( P[hd].rotation, m_target[hd].rotation, m_hands[s] );
        turn( P, hd, QuaternionMultiply( q, QuaternionInvert( P[hd].rotation ) ), P[hd].translation );
    }
    for ( int s = 0; s < 2; ++s ) m_elbowSide[s] = elbowSide( P, s );
}

Vector3 Motion::elbowSide( const std::vector<Transform> &pose, int s ) const
{
    const Vector3 a = pose[m_rig.m_upper[s]].translation, b = pose[m_rig.m_lower[s]].translation - a,
                  c = pose[m_rig.m_hand[s]].translation - a;
    const float   l = Vector3DotProduct( c, c );
    if ( l < 1e-6f ) return {};
    const Vector3 side = b - c * ( Vector3DotProduct( b, c ) / l );
    return Vector3Length( side ) < 0.01f ? Vector3{} : Vector3Normalize( side );
}

void Motion::reachHand( std::vector<Transform> &pose, int s, Vector3 target ) const
{
    const int     upper = m_rig.m_upper[s], hand = m_rig.m_hand[s];
    reach( pose, upper, m_rig.m_lower[s], hand, target );
    const Vector3 a = pose[upper].translation, u = Vector3Normalize( pose[hand].translation - a );
    const Vector3 now = elbowSide( pose, s ), was = m_elbowSide[s] - u * Vector3DotProduct( m_elbowSide[s], u );
    if ( m_step <= 0.0f || Vector3Length( now ) < 0.5f || Vector3Length( was ) < 0.3f ) return;
    // The arm turned about the line shoulder to hand: the hand stays where it is.
    const Vector3 from = Vector3Normalize( was );
    const float   angle = std::atan2( Vector3DotProduct( Vector3CrossProduct( from, now ), u ), Vector3DotProduct( from, now ) );
    const float   most = 10.0f * m_step;
    if ( std::fabs( angle ) <= most ) return;
    turn( pose, upper, QuaternionFromAxisAngle( u, ( angle > 0.0f ? most : -most ) - angle ), a );
}

void Motion::turn( std::vector<Transform> &pose, int bone, Quaternion q, Vector3 pivot ) const
{
    for ( int i : m_rig.m_below[bone] )
    {
        pose[i].translation = pivot + Vector3RotateByQuaternion( pose[i].translation - pivot, q );
        pose[i].rotation = QuaternionNormalize( QuaternionMultiply( q, pose[i].rotation ) );
    }
}

void Motion::reach( std::vector<Transform> &pose, int upper, int lower, int end, Vector3 target ) const
{
    // As SkinModel::reach: the joint where the two lengths meet, on the side it is on now.
    const Vector3 a = pose[upper].translation, b = pose[lower].translation, c = pose[end].translation;
    const Vector3 to = target - a;
    const float   la = Vector3Distance( a, b ), lb = Vector3Distance( b, c ), len = Vector3Length( to );
    if ( la < 1e-4f || lb < 1e-4f || len < 1e-4f ) return;
    const float   d = clampf( len, std::fabs( la - lb ) + 1e-3f, la + lb - 1e-3f );
    const Vector3 u = to / len;
    // (Together with the side the sport has it on: a limb hardly bent would go over to the other side with every breath.)
    Vector3       side = ( b - a ) + bendOf( upper, lower, end ) * 0.5f;
    side = side - u * Vector3DotProduct( side, u );
    if ( Vector3Length( side ) < 1e-4f ) return;
    const Vector3 v = Vector3Normalize( side );
    const float   cosA = clampf( ( la * la + d * d - lb * lb ) / ( 2.0f * la * d ), -1.0f, 1.0f );
    const Vector3 joint = a + u * ( la * cosA ) + v * ( la * std::sqrt( 1.0f - cosA * cosA ) );
    turn( pose, upper, QuaternionFromVector3ToVector3( Vector3Normalize( b - a ), Vector3Normalize( joint - a ) ), a );
    const Vector3 nb = pose[lower].translation, nc = pose[end].translation, goal = a + u * d;
    turn( pose, lower, QuaternionFromVector3ToVector3( Vector3Normalize( nc - nb ), Vector3Normalize( goal - nb ) ),
          nb );
}

Vector3 Motion::bendOf( int upper, int lower, int end ) const
{
    const Vector3 a = m_target[upper].translation, b = m_target[lower].translation - a, c = m_target[end].translation - a;
    const float   l = Vector3DotProduct( c, c );
    return l < 1e-6f ? Vector3{} : b - c * ( Vector3DotProduct( b, c ) / l );
}

Matrix Motion::carry( const Matrix &thing, int bone ) const
{
    if ( !m_active || bone < 0 || bone >= static_cast<int>( m_shown.size() ) ) return thing;
    const Transform &a = m_target[bone];
    const Matrix     undo = MatrixMultiply( MatrixTranslate( -a.translation.x, -a.translation.y, -a.translation.z ),
                                            QuaternionToMatrix( QuaternionInvert( a.rotation ) ) );
    return MatrixMultiply( MatrixMultiply( thing, undo ), SkinModel::matrix( m_shown[bone] ) );
}

Matrix Motion::shift( const Matrix &thing, int bone ) const
{
    const Vector3 at = { thing.m12, thing.m13, thing.m14 }, to = carry( at, bone );
    Matrix        out = thing;
    out.m12 = to.x, out.m13 = to.y, out.m14 = to.z;
    return out;
}

Vector3 Motion::carry( Vector3 p, int bone ) const
{
    if ( !m_active || bone < 0 || bone >= static_cast<int>( m_shown.size() ) ) return p;
    const Transform &a = m_target[bone], &b = m_shown[bone];
    const Vector3 local = Vector3RotateByQuaternion( p - a.translation, QuaternionInvert( a.rotation ) );
    return b.translation + Vector3RotateByQuaternion( local, b.rotation );
}

}   // namespace coldgold
