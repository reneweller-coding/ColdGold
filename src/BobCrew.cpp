/**
 * @file BobCrew.cpp
 * @brief The sled athletes posed by hand (the library of BobCrew.h), and the bob's, the skeleton's and the luge's
 *        athletes through their runs: the start, the jump in, the ride, the finish.
 * @author Rene Weller
 */
#include "BobCrew.h"
#include "StrideCurves.h"

#include "Bob.h"
#include "Physics.h"

#include <string>

namespace coldgold
{

namespace
{

/**
 * @brief The fraction of a number.
 * @param[in] x  the number
 * @return x minus the whole number below it (0..1)
 */
float fracf( float x )
{
    return x - std::floor( x );
}

/**
 * @brief A direction of the foot: so far below the sole's line, pointing along z.
 * @param[in] down  the angle (rad)
 * @param[in] dir   +1 the toes forward, -1 back
 * @return ankle to ball
 */
Vector3 footing( float down, float dir )
{
    return { 0.0f, -std::sin( down ), dir * std::cos( down ) };
}

}   // namespace

CrewPoseS mixPose( const CrewPoseS &a, const CrewPoseS &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    CrewPoseS p;
    p.m_pelvis = Vector3Lerp( a.m_pelvis, b.m_pelvis, t );
    p.m_pitch = lerpf( a.m_pitch, b.m_pitch, t );
    p.m_yaw = lerpf( a.m_yaw, b.m_yaw, t );
    p.m_roll = lerpf( a.m_roll, b.m_roll, t );
    p.m_lean = lerpf( a.m_lean, b.m_lean, t );
    p.m_side = lerpf( a.m_side, b.m_side, t );
    p.m_round = lerpf( a.m_round, b.m_round, t );
    p.m_twist = lerpf( a.m_twist, b.m_twist, t );
    p.m_nod = lerpf( a.m_nod, b.m_nod, t );
    p.m_tilt = lerpf( a.m_tilt, b.m_tilt, t );
    p.m_turn = lerpf( a.m_turn, b.m_turn, t );
    p.m_fist = lerpf( a.m_fist, b.m_fist, t );
    for ( int s = 0; s < 2; ++s )
    {
        p.m_shrug[s] = lerpf( a.m_shrug[s], b.m_shrug[s], t );
        p.m_hand[s] = Vector3Lerp( a.m_hand[s], b.m_hand[s], t );
        p.m_elbow[s] = Vector3Lerp( a.m_elbow[s], b.m_elbow[s], t );
        p.m_foot[s] = Vector3Lerp( a.m_foot[s], b.m_foot[s], t );
        p.m_knee[s] = Vector3Lerp( a.m_knee[s], b.m_knee[s], t );
        p.m_toes[s] = Vector3Lerp( a.m_toes[s], b.m_toes[s], t );
    }
    return p;
}

CrewRigS crewRig( const SkinModel &m, int tpose )
{
    CrewRigS r;
    if ( tpose < 0 ) return r;
    m.sample( tpose, 0.0f, r.m_base );
    r.m_pelvis = m.bone( "pelvis" );
    r.m_spine[0] = m.bone( "spine_01" );
    r.m_spine[1] = m.bone( "spine_02" );
    r.m_spine[2] = m.bone( "spine_03" );
    r.m_neck = m.bone( "neck_01" );
    r.m_head = m.head();
    bool ok = r.m_pelvis >= 0 && r.m_spine[0] >= 0 && r.m_spine[1] >= 0 && r.m_spine[2] >= 0 && r.m_neck >= 0;
    const char *const sides[2] = { "_l", "_r" };
    const char *const fingers[4] = { "index", "middle", "ring", "pinky" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        r.m_clavicle[s] = m.bone( "clavicle" + sfx );
        r.m_upper[s] = m.bone( "upperarm" + sfx );
        r.m_lower[s] = m.bone( "lowerarm" + sfx );
        r.m_hand[s] = m.bone( "hand" + sfx );
        r.m_thigh[s] = m.bone( "thigh" + sfx );
        r.m_calf[s] = m.bone( "calf" + sfx );
        r.m_foot[s] = m.bone( "foot" + sfx );
        r.m_ball[s] = m.bone( "ball" + sfx );
        for ( int i : { r.m_clavicle[s], r.m_upper[s], r.m_lower[s], r.m_hand[s], r.m_thigh[s], r.m_calf[s], r.m_foot[s],
                        r.m_ball[s] } )
            ok = ok && i >= 0;
        // The fingers are only for closing the hands: a body without them keeps its hands open.
        for ( int f = 0; f < 4; ++f )
            for ( int k = 0; k < 3; ++k )
                r.m_finger[s][f][k] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( k + 1 ) + sfx );
        for ( int k = 0; k < 3; ++k ) r.m_thumb[s][k] = m.bone( "thumb_0" + std::to_string( k + 1 ) + sfx );
    }
    if ( !ok || r.m_base.empty() ) return r;
    const std::vector<Transform> &b = r.m_base;
    auto d = [&]( int i, int j ) { return Vector3Distance( b[i].translation, b[j].translation ); };
    r.m_leg = d( r.m_thigh[0], r.m_calf[0] ) + d( r.m_calf[0], r.m_foot[0] );
    r.m_arm = d( r.m_upper[0], r.m_lower[0] ) + d( r.m_lower[0], r.m_hand[0] );
    r.m_back = d( r.m_pelvis, r.m_neck );
    r.m_hipDrop = b[r.m_pelvis].translation.y - b[r.m_thigh[0]].translation.y;
    r.m_footLen = std::max( d( r.m_foot[0], r.m_ball[0] ), 0.05f );
    const float drop = b[r.m_foot[0]].translation.y - b[r.m_ball[0]].translation.y;
    r.m_footDown = std::asin( clampf( drop / r.m_footLen, -0.9f, 0.9f ) );
    r.m_ballLift = std::max( b[r.m_ball[0]].translation.y, 0.0f );
    r.m_ok = true;
    return r;
}

void poseCrew( const SkinModel &m, const CrewRigS &r, const CrewPoseS &p, std::vector<Transform> &P )
{
    P = r.m_base;
    if ( !r.m_ok ) return;
    // The pelvis: placed, tipped, turned.
    m.shift( P, r.m_pelvis, p.m_pelvis - P[r.m_pelvis].translation );
    const Quaternion hips =
        QuaternionMultiply( QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, p.m_yaw ),
                            QuaternionMultiply( QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, p.m_roll ),
                                                QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, p.m_pitch ) ) );
    m.turn( P, r.m_pelvis, hips, p.m_pelvis );

    // The back: its line aimed from the lowest vertebra, the shoulders turned about it, the upper back curled.
    const int s1 = r.m_spine[0], s2 = r.m_spine[1], s3 = r.m_spine[2], neck = r.m_neck;
    {
        const Vector3 now = Vector3Normalize( P[neck].translation - P[s1].translation );
        const float   cs = std::cos( p.m_side );
        const Vector3 want = { std::sin( p.m_side ), cs * std::cos( p.m_lean ), cs * std::sin( p.m_lean ) };
        m.turn( P, s1, QuaternionFromVector3ToVector3( now, want ), P[s1].translation );
    }
    if ( p.m_twist != 0.0f )
    {
        const Vector3 axis = Vector3Normalize( P[neck].translation - P[s2].translation );
        m.turn( P, s2, QuaternionFromAxisAngle( axis, p.m_twist ), P[s2].translation );
    }
    const Vector3 lateral = Vector3Normalize( P[r.m_upper[0]].translation - P[r.m_upper[1]].translation );
    if ( p.m_round != 0.0f ) m.turn( P, s3, QuaternionFromAxisAngle( lateral, p.m_round ), P[s3].translation );

    // The head: bowed, turned, tilted.
    m.turn( P, neck, QuaternionFromAxisAngle( lateral, p.m_nod ), P[neck].translation );
    {
        const Vector3 up = Vector3Normalize( P[r.m_head].translation - P[neck].translation );
        const Vector3 fwd = Vector3Normalize( Vector3CrossProduct( lateral, up ) );
        if ( p.m_turn != 0.0f ) m.turn( P, neck, QuaternionFromAxisAngle( up, p.m_turn ), P[neck].translation );
        if ( p.m_tilt != 0.0f ) m.turn( P, neck, QuaternionFromAxisAngle( fwd, -p.m_tilt ), P[neck].translation );
    }

    // The shoulders drawn up for arms overhead.
    const Vector3 back = Vector3Normalize( P[neck].translation - P[s1].translation );
    const Vector3 chest = Vector3Normalize( Vector3CrossProduct( lateral, back ) );
    for ( int s = 0; s < 2; ++s )
        if ( p.m_shrug[s] != 0.0f )
            m.turn( P, r.m_clavicle[s], QuaternionFromAxisAngle( chest, ( s == 0 ? 1.0f : -1.0f ) * p.m_shrug[s] ),
                    P[r.m_clavicle[s]].translation );

    // The legs to their ankles, the feet pointing where they should.
    for ( int s = 0; s < 2; ++s )
    {
        m.reach( P, r.m_thigh[s], r.m_calf[s], r.m_foot[s], p.m_foot[s], p.m_knee[s] );
        if ( Vector3Length( p.m_toes[s] ) > 1e-3f )
        {
            const Vector3 now = Vector3Normalize( P[r.m_ball[s]].translation - P[r.m_foot[s]].translation );
            m.turn( P, r.m_foot[s], QuaternionFromVector3ToVector3( now, Vector3Normalize( p.m_toes[s] ) ),
                    P[r.m_foot[s]].translation );
        }
    }
    // The arms to their wrists.
    for ( int s = 0; s < 2; ++s ) m.reach( P, r.m_upper[s], r.m_lower[s], r.m_hand[s], p.m_hand[s], p.m_elbow[s] );

    // The hands closed round a bar: each finger curled at its three joints about the line of the knuckles.
    if ( p.m_fist > 0.01f )
        for ( int s = 0; s < 2; ++s )
        {
            const int index = r.m_finger[s][0][0], pinky = r.m_finger[s][3][0];
            if ( index < 0 || pinky < 0 ) continue;
            const Vector3 across = Vector3Normalize( P[index].translation - P[pinky].translation );
            const float   sign = s == 0 ? -1.0f : 1.0f;
            const float   bend[3] = { 1.15f, 1.35f, 0.9f };
            for ( int f = 0; f < 4; ++f )
                for ( int k = 0; k < 3; ++k )
                {
                    const int j = r.m_finger[s][f][k];
                    if ( j >= 0 )
                        m.turn( P, j, QuaternionFromAxisAngle( across, sign * bend[k] * p.m_fist ), P[j].translation );
                }
            for ( int k = 1; k < 3; ++k )
            {
                const int j = r.m_thumb[s][k];
                if ( j >= 0 )
                    m.turn( P, j, QuaternionFromAxisAngle( across, sign * 0.5f * p.m_fist ), P[j].translation );
            }
        }
}

Matrix crewHelmet( const SkinModel &m, const CrewRigS &rig, const std::vector<Transform> &pose )
{
    // The helmet's centre a little above the head bone, turned with the head (the visor goes on its front).
    const int        head = rig.m_head;
    const Quaternion turn = QuaternionMultiply( pose[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
    const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
    const Vector3    left = Vector3CrossProduct( up, fwd );
    const Vector3    hc = pose[head].translation + up * 0.09f + fwd * 0.005f;
    const float      size = 1.12f;   // a little bigger than the head: the ears and the jaw stay inside
    Matrix           h = MatrixIdentity();
    h.m0 = left.x * size, h.m1 = left.y * size, h.m2 = left.z * size;
    h.m4 = up.x * size, h.m5 = up.y * size, h.m6 = up.z * size;
    h.m8 = fwd.x * size, h.m9 = fwd.y * size, h.m10 = fwd.z * size;
    h.m12 = hc.x, h.m13 = hc.y, h.m14 = hc.z;
    return h;
}

Matrix crewNeck( const CrewRigS &rig, const std::vector<Transform> &pose )
{
    const Vector3 a = pose[rig.m_neck].translation, b = pose[rig.m_head].translation;
    const Vector3 y = b - a;
    Vector3       x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
    if ( Vector3Length( x ) < 1e-4f ) x = Vector3CrossProduct( y, { 1.0f, 0.0f, 0.0f } );
    x = Vector3Normalize( x );
    const Vector3 z = Vector3Normalize( Vector3CrossProduct( x, y ) );
    Matrix        m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = a.x, m.m13 = a.y, m.m14 = a.z;
    return m;
}

namespace
{

/**
 * @brief A measured curve at a place between its samples (Catmull-Rom, the ends held).
 * @tparam    N  its samples, evenly spaced
 * @param[in] c  the samples
 * @param[in] u  0..1
 * @return the value there
 */
template<size_t N> float curve( const float ( &c )[N], float u )
{
    const float x = clampf( u, 0.0f, 1.0f ) * ( N - 1 );
    const int   last = static_cast<int>( N ) - 1;
    const int   i = std::min( static_cast<int>( x ), last - 1 );
    const float t = x - i, a = c[std::max( i - 1, 0 )], b = c[i], d = c[i + 1], e = c[std::min( i + 2, last )];
    return b + 0.5f * t * ( d - a + t * ( 2.0f * a - 5.0f * b + 4.0f * d - e + t * ( 3.0f * ( b - d ) + e - a ) ) );
}

}   // namespace

void sprintLegs( const CrewRigS &r, CrewPoseS &p, const StrideS &s )
{
    const float T = std::max( s.m_period, 0.2f );
    const float v = std::max( s.m_speed, 0.3f );
    // The stance: the ball of the foot on the ice while the body runs over it, as long a step as the leg allows;
    // the faster the sled, the shorter a part of the stride the foot is down (and the longer it flies).
    const float reach = std::min( s.m_reach, v * 0.55f * T );
    const float duty = clampf( reach / ( v * T ), 0.12f, 0.55f );
    const float S = duty * v * T;   // the ball moves back exactly as fast as the sled goes: no sliding
    // How much of the recorded run there is: none in the set position, all of it from the first quick steps on.
    const float run = clampf( s.m_lift / 0.12f, 0.0f, 1.0f );
    // The hips lowest in the middle of each stance, twice a stride; the pelvis turned and tilted by the legs as the
    // runners' was, the shoulders held where the hands are.
    const float mid = s.m_phase - 0.5f * duty;
    p.m_pelvis.y += s.m_bounce / 0.045f * curve( stride::HipHeight, fracf( s.m_phase ) );
    const float yaw = run * 1.3f * curve( stride::HipYaw, fracf( s.m_phase ) );
    const float roll = run * 0.8f * curve( stride::HipRoll, fracf( s.m_phase ) );
    p.m_yaw += yaw;
    p.m_roll += roll;
    p.m_twist -= 0.8f * ( yaw * std::cos( p.m_lean ) + roll * std::sin( p.m_lean ) );
    p.m_lean += 0.03f * run * std::cos( 4.0f * Pi * mid );
    const float footA = r.m_footDown;
    const float toes = 0.14f;   // spikes: a sprinter comes down on the ball of the foot, the heel a little up
    for ( int k = 0; k < 2; ++k )
    {
        const float q = fracf( s.m_phase + ( k == 0 ? 0.0f : 0.5f ) );
        const float side = k == 0 ? 1.0f : -1.0f;
        const float x = p.m_pelvis.x + side * s.m_width;
        const float ice = iceAt( x, s.m_radius );
        const float landZ = p.m_pelvis.z + s.m_land;   // where the ball comes down
        const float offZ = landZ - S;                  // where it leaves the ice
        auto        ankleOn = [&]( float ballZ, float down ) {
            const float a = footA + down;
            return Vector3{ x, ice + r.m_ballLift + r.m_footLen * std::sin( a ), ballZ - r.m_footLen * std::cos( a ) };
        };
        float down = 0.0f;   // the foot's angle on top of standing flat
        if ( q < duty )
        {
            // Down on the ball, rolling over it, the heel up to push.
            const float u = q / duty;
            down = curve( stride::StandPitch, u ) + toes * ( 1.0f - u );
            p.m_foot[k] = ankleOn( landZ - u * S, down );
        }
        else
        {
            // In the air as in the recordings: the heel on up behind towards the seat while the knee already drives
            // forward, the shin swinging out under it, the foot drawn back again just before it comes down.
            const float   u = ( q - duty ) / ( 1.0f - duty );
            const Vector3 from = ankleOn( offZ, stride::StandPitch[std::size( stride::StandPitch ) - 1] );
            const Vector3 to = ankleOn( landZ, toes );
            const float   way = lerpf( smooth01( u ), curve( stride::AirWay, u ), run );
            Vector3       a = { lerpf( from.x, to.x, u ), lerpf( from.y, to.y, u ), lerpf( from.z, to.z, way ) };
            a.y += s.m_lift / 0.41f * curve( stride::AirHeight, u );
            a.x += side * 0.5f * run * r.m_leg * curve( stride::AirSide, u );
            down = curve( stride::AirPitch, u ) + toes * u;
            // The toes never through the ice, however low the lift.
            a.y = std::max( a.y, ice + r.m_ballLift + r.m_footLen * std::sin( footA + down ) );
            p.m_foot[k] = a;
        }
        p.m_toes[k] = footing( footA + down, 1.0f );
        p.m_knee[k] = { side * 0.15f, 0.0f, 1.0f };
    }
}

// ------------------------------------------------------------------------------------------------------------------
// The bob's, the skeleton's and the luge's athletes.

namespace
{

/** @brief The pilot's push bar at the front left: the outer hand at its end, the inner one nearer the sled. */
const Vector3 PilotGrip[2] = { { 0.585f, 0.60f, 0.63f }, { 0.475f, 0.515f, 0.63f } };
/** @brief The brakeman's handles at the tail (the left one; the right one mirrored). */
const Vector3 RearGrip = { 0.216f, 0.645f, -1.55f };
/** @brief The steering rings in front of the pilot (the left one). */
const Vector3 Ring = { 0.13f, 0.40f, 0.70f };
/** @brief The luge's start handles: so far along the channel from the sled's start, so high, so far out. */
const Vector3 LugeHandles = { 0.33f, 0.58f, 0.55f };

/**
 * @brief Where a runner's pelvis goes along the sled so that the hands reach their grips, the arms nearly straight.
 * @param[in] r       the body
 * @param[in] hipY    the pelvis's height
 * @param[in] lean    the back's lean
 * @param[in] grip    where the hands hold (the middle between them)
 * @param[in] shoulX  the shoulders' middle across
 * @param[in] stretch how straight the arms are (0..1)
 * @return the pelvis's z
 */
float runnerZ( const CrewRigS &r, float hipY, float lean, Vector3 grip, float shoulX, float stretch )
{
    const float back = r.m_back * 0.93f;   // the shoulders a little under the neck
    const float dy = hipY + back * std::cos( lean ) - grip.y, dx = shoulX - grip.x;
    const float reach = r.m_arm * stretch;
    const float dz = std::sqrt( std::max( reach * reach - dy * dy - dx * dx, 0.01f ) );
    return grip.z - dz - back * std::sin( lean );
}

/**
 * @brief Arms up in joy above a body sitting more or less upright, fists pumping.
 * @param[in,out] p     the posture
 * @param[in]     r     the body
 * @param[in]     k     0..1 how far up
 * @param[in]     time  seconds (the pumping)
 */
void armsUp( CrewPoseS &p, const CrewRigS &r, float k, float time )
{
    if ( k <= 0.0f ) return;
    const Vector3 line = { std::sin( p.m_side ), std::cos( p.m_lean ), std::sin( p.m_lean ) };
    const Vector3 neck = p.m_pelvis + line * r.m_back;
    for ( int s = 0; s < 2; ++s )
    {
        const float   side = s == 0 ? 1.0f : -1.0f;
        const float   pump = 0.06f * std::sin( time * 8.5f + side );
        const Vector3 up = neck + Vector3{ side * 0.30f, 0.52f + pump, 0.06f };
        p.m_hand[s] = Vector3Lerp( p.m_hand[s], up, k );
        p.m_elbow[s] = Vector3Lerp( p.m_elbow[s], { side * 1.0f, 0.0f, -0.4f }, k );
        p.m_shrug[s] += 0.4f * k;
    }
    p.m_fist = std::max( p.m_fist, k );
    p.m_nod = lerpf( p.m_nod, -0.35f, k );
}

}   // namespace

void Bob::stride( bool press, float since, float dt )
{
    // One stride a press, at the player's own cadence (the time between the last presses); a press pulls the strides
    // round so that the next step lands on it: early ones run a little slower, late ones catch up, none go back.
    if ( press )
    {
        m_beatSeen = lerpf( m_beatSeen, clampf( since, 0.3f, 0.8f ), 0.6f );
        const float f = fracf( m_stride );
        m_strideFix = clampf( f > 0.5f ? 1.0f - f : -f, -0.35f, 0.35f );
    }
    const float rate = 1.0f / clampf( m_beatSeen, 0.3f, 0.8f );
    const float fix = std::max( m_strideFix * std::min( 1.0f, dt / 0.2f ), -0.6f * rate * dt );
    m_stride += rate * dt + fix;
    m_strideFix -= fix;
}

RideFeelS Bob::feel() const
{
    RideFeelS f;
    if ( m_replay )
    {
        // The replay: the curve and the speed from the tape.
        const ChannelS c = at( m_replayFrame.m_progress );
        const float    centripetal = m_replayV * m_replayV * c.m_curve;
        f.m_curve = c.m_curve;
        f.m_v = m_replayV;
        f.m_g = std::sqrt( Gravity * Gravity + centripetal * centripetal ) / Gravity;
        f.m_phi = m_replayFrame.m_a;
        return f;
    }
    f.m_g = m_run == RunE::RIDE || m_run == RunE::FINISHED ? m_g : 1.0f;
    f.m_curve = at( m_s ).m_curve;
    f.m_phi = m_phi;
    f.m_phiRate = m_phiRate;
    f.m_v = m_v;
    f.m_steer = m_run == RunE::RIDE ? m_steerShown : 0.0f;
    f.m_bump = m_bump;
    return f;
}

void Bob::rideLife( CrewS &cm, const RideFeelS &f, float dt )
{
    // Into the curve: the body leans to its inside with the load and sways against the sled's rocking.
    const float inside = f.m_curve > 0.002f ? 1.0f : f.m_curve < -0.002f ? -1.0f : 0.0f;
    const float want = inside * clampf( ( f.m_g - 1.0f ) * 0.11f, 0.0f, 0.32f ) - 0.07f * f.m_phiRate;
    cm.m_curve = approach( cm.m_curve, clampf( want, -0.34f, 0.34f ), 5.0f, dt );
    // The seat: a stiff spring that sags as the load rises, knocked by the joints in the ice and by the walls.
    const float sagWant = -0.012f * std::max( f.m_g - 1.0f, 0.0f );
    cm.m_sagRate += ( ( sagWant - cm.m_sag ) * 260.0f - cm.m_sagRate * 11.0f ) * dt - f.m_bump * 2.2f * dt;
    cm.m_sag = clampf( cm.m_sag + cm.m_sagRate * dt, -0.06f, 0.04f );
    // The head under the load: pressed down as the g grows into a curve, a little late, and nodding back up past
    // where it was when the load eases at the exit (a spring under critical damping: it overshoots once).
    const float headWant = 0.075f * clampf( f.m_g - 1.0f, 0.0f, 4.0f );
    cm.m_headRate += ( ( headWant - cm.m_head ) * 90.0f - cm.m_headRate * 10.0f ) * dt;
    cm.m_head = clampf( cm.m_head + cm.m_headRate * dt, -0.15f, 0.40f );
}

void Bob::updateCrew( const Figure &figure, float dt )
{
    if ( !figure.ready() ) return;
    if ( !m_rigged )
    {
        for ( int b = 0; b < 2; ++b ) m_rig[b] = crewRig( figure.body( b ), figure.clip( b, "A_TPose" ) );
        m_rigged = true;
    }
    static thread_local std::vector<Transform> pose;
    const RunE      shown = m_replay ? RunE::RIDE : m_run;
    const RideFeelS f = feel();
    // A joint in the ice every few metres: a knock through the seats, the harder the faster.
    m_joint += f.m_v * dt;
    const bool knock = m_joint > 4.5f && ( shown == RunE::RIDE || shown == RunE::FINISHED );
    if ( m_joint > 4.5f ) m_joint = std::fmod( m_joint, 4.5f );
    for ( int who = 0; who < crewCount(); ++who )
    {
        CrewS &cm = m_crew[who];
        // Into the sled at the mark, as quick as the jump takes; out again for the next run.
        const bool  going = m_replay || ( m_run == RunE::PUSH ? m_s >= cm.m_boardAt : m_run != RunE::READY );
        const float jump = m_luge ? 0.5f : m_skeleton ? 0.45f : who == 0 ? 0.55f : 0.6f;
        cm.m_board = m_replay ? 1.0f : going ? std::min( 1.0f, cm.m_board + dt / jump ) : 0.0f;
        if ( knock ) cm.m_sagRate -= m_crewRng.range( 0.03f, 0.09f ) * clampf( f.m_v / 35.0f, 0.0f, 1.0f );
        rideLife( cm, f, dt );
        const CrewRigS &rig = m_rig[cm.m_body];
        if ( !rig.m_ok )
        {
            cm.m_bones.clear();
            continue;
        }
        const SkinModel &m = figure.body( cm.m_body );
        const CrewPoseS  p = m_luge ? lugePose( rig, f, shown, dt ) : m_skeleton ? skeletonPose( rig, f, shown, dt )
                                                                     : bobPose( who, rig, f, shown, dt );
        poseCrew( m, rig, p, pose );
        // A luge's or a skeleton's crash: the athlete thrown off the sled (Tumble.h), live or on the replay's tape.
        const float fallT = !m_skeleton || !m_fall[who].on() ? -1.0f
                            : m_replay ? ( m_crashClock >= 0.0f ? m_replayFrame.m_t - m_crashClock : -1.0f )
                            : m_run == RunE::CRASHED ? m_runTime : -1.0f;
        cm.m_off = fallT >= 0.0f;
        if ( cm.m_off )
        {
            m_fall[who].at( fallT );
            m_fall[who].pose( m, pose );
            cm.m_away = MatrixMultiply( m_fall[who].frame(), channelToWorld( m_fall[who].frame().m14 ) );
        }
        // The motion layer: the feet on the ice or the sled's floor and the hands on the bars and handles always (the
        // crew is fixed to the sled); it adds the head kept steady through the knocks (in the bob also turned into the
        // curves and the upper body swaying a little), and eases what the poses switch. Lying on the sled (the luge,
        // the skeleton) the body does not tip and the head does not turn: the sled carries them.
        {
            static const MotionTuneS bob = []()
            {
                MotionTuneS t;
                t.m_sway = 0.2f;
                t.m_swing = 0.0f;
                t.m_give = 0.3f;
                t.m_lead = 0.5f;
                return t;
            }();
            static const MotionTuneS lying = []()
            {
                MotionTuneS t;
                t.m_sway = 0.0f;
                t.m_swing = 0.0f;
                t.m_give = 0.0f;
                t.m_lead = 0.0f;
                t.m_steady = 0.6f;
                return t;
            }();
            const MotionTuneS &tune = m_luge || m_skeleton ? lying : bob;
            MotionCueS cue;
            cue.m_world = MatrixMultiply( cm.m_local, m_replay ? m_replayFrame.m_m
                                                                : MatrixMultiply( MatrixTranslate( 0.0f, 0.0f, m_rock ),
                                                                                  sledMatrix() ) );
            cue.m_clock = m_clock;
            cue.m_tune = &tune;
            cue.m_hands[0] = cue.m_hands[1] = 1.0f;
            // (Running they come down hard; the first step out of the set position is eased.)
            if ( m_run == RunE::PUSH && !going && m_runTime > 0.25f ) cue.m_slide = 0.0f;
            if ( cm.m_off )
            {
                cue.m_world = cm.m_away;
                m_fall[who].cue( cue, cm.m_away );
            }
            cm.m_motion.apply( m, pose, cue );
        }
        m.skin( pose, cm.m_bones );
        cm.m_local = MatrixIdentity();
        // The doubles luge's top athlete: seated behind the bottom one at the start, then lying on him, a hand's width up.
        if ( m_doubles && who == 1 )
        {
            const float lie = smooth01( cm.m_board );
            cm.m_local = MatrixTranslate( 0.0f, 0.17f * lie, lerpf( -0.42f, -0.12f, lie ) );
        }
        cm.m_helmetAt = crewHelmet( m, rig, pose );
        cm.m_neckAt = crewNeck( rig, pose );
    }
}

CrewPoseS Bob::bobPose( int who, const CrewRigS &r, const RideFeelS &f, RunE shown, float dt )
{
    (void)dt;
    CrewS      &cm = m_crew[who];
    const bool  pilot = who == 0;
    const float v = shown == RunE::READY ? 0.0f : m_v;
    const float quick = clampf( v / 12.0f, 0.0f, 1.0f );

    // The sprint: bent hard over the bars, a little more upright as the sled gets going; the pilot beside the nose
    // with both hands on the push bar, the brakeman behind the tail on its two handles. Before the go they stand
    // set, the left foot forward, rocking with the sled.
    CrewPoseS sprint;
    {
        const bool  set = shown == RunE::READY;
        const float x = pilot ? 0.64f : 0.0f;
        const float lean = set ? 1.22f : lerpf( 1.18f, 1.0f, quick );
        const float hipY = ( set ? 0.74f : lerpf( 0.80f, 0.86f, quick ) ) + iceAt( x, at( m_s ).m_radius );
        sprint.m_lean = lean;
        sprint.m_pitch = 0.5f * lean;   // bent at the hips, not only in the back
        if ( pilot )
        {
            const Vector3 grip = Vector3Lerp( PilotGrip[0], PilotGrip[1], 0.5f );
            sprint.m_pelvis = { x, hipY, runnerZ( r, hipY, lean, grip, x - 0.05f, 0.92f ) };
            sprint.m_yaw = -0.12f;   // turned a little towards the sled
            sprint.m_nod = -0.55f;   // the eyes down the track
            sprint.m_hand[0] = PilotGrip[0];
            sprint.m_hand[1] = PilotGrip[1];
            sprint.m_elbow[0] = { 0.6f, 0.3f, -1.0f };
            sprint.m_elbow[1] = { -0.1f, 0.3f, -1.0f };
        }
        else
        {
            sprint.m_pelvis = { 0.0f, hipY, runnerZ( r, hipY, lean, { 0.0f, RearGrip.y, RearGrip.z }, 0.0f, 0.92f ) };
            sprint.m_nod = -0.2f;   // the head down over the tail
            sprint.m_round = 0.12f;
            sprint.m_hand[0] = RearGrip;
            sprint.m_hand[1] = { -RearGrip.x, RearGrip.y, RearGrip.z };
            sprint.m_elbow[0] = { 0.8f, 0.2f, -1.0f };
            sprint.m_elbow[1] = { -0.8f, 0.2f, -1.0f };
        }
        sprint.m_fist = 1.0f;
        StrideS st;
        st.m_radius = at( m_s ).m_radius;
        if ( set )
        {
            // Set: the strides' start, standing (no lift, no bounce); the crew rocks the sled a hand to and fro.
            st.m_phase = -0.04f;
            st.m_speed = 3.0f;
            st.m_period = 0.6f;
            st.m_lift = 0.0f;
            st.m_bounce = 0.0f;
            const float rock = std::sin( m_runTime * 4.2f );
            sprint.m_pelvis.z += 0.04f * rock;
            sprint.m_pelvis.y -= 0.015f * rock;
            sprint.m_lean += 0.04f * rock;
        }
        else
        {
            st.m_phase = m_stride + cm.m_offset;
            st.m_speed = m_v;
            st.m_period = clampf( m_beatSeen, 0.3f, 0.8f );
            st.m_lift = lerpf( 0.16f, 0.35f, quick );
            st.m_bounce = lerpf( 0.015f, 0.032f, quick );
        }
        sprintLegs( r, sprint, st );
    }

    // Seated: the pilot upright enough to see over the cowling, the hands on the steering rings (the stick pulls
    // one back, the shoulders turn with it); the brakeman folded low behind him, the head down, the hands on the
    // brake levers.
    CrewPoseS seat;
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        if ( pilot )
        {
            // The stick pulls one ring back (its rope steers the front runners), the other hand gives a little.
            const float pull = side * f.m_steer < 0.0f ? -0.09f * std::fabs( f.m_steer ) : 0.04f * std::fabs( f.m_steer );
            seat.m_hand[s] = { side * Ring.x, Ring.y, Ring.z + pull };
            seat.m_elbow[s] = { side * ( 0.6f + 2.0f * std::max( 0.0f, -pull ) ), -1.0f, -0.1f };
            seat.m_foot[s] = { side * 0.13f, 0.18f, 0.98f };
            seat.m_knee[s] = { side * 0.4f, 1.0f, 0.2f };
        }
        else
        {
            const float a = leverAngle();
            seat.m_hand[s] = { side * BobLeverPivot.x, BobLeverPivot.y + BobLeverLength * std::cos( a ) + 0.03f,
                               BobLeverPivot.z + BobLeverLength * std::sin( a ) };
            seat.m_elbow[s] = { side * 0.35f, -1.0f, -0.2f };
            seat.m_foot[s] = { side * 0.14f, 0.17f, -0.10f };
            seat.m_knee[s] = { side * 0.5f, 1.0f, 0.3f };
        }
        seat.m_toes[s] = footing( r.m_footDown + 0.3f, 1.0f );
    }
    if ( pilot )
    {
        seat.m_pelvis = { 0.0f, 0.30f, 0.24f };
        seat.m_pitch = -0.25f;
        seat.m_lean = 0.42f;
        seat.m_round = 0.12f;
        seat.m_nod = -0.35f;
        seat.m_twist = -0.16f * f.m_steer;
    }
    else
    {
        seat.m_pelvis = { 0.0f, 0.28f, -0.70f };
        seat.m_pitch = -0.1f;
        seat.m_lean = 1.10f;
        seat.m_round = 0.45f;
        seat.m_nod = 0.55f;
    }
    seat.m_fist = 1.0f;
    // The ride: leaning into the curve with the load, the heads furthest, pressed down as the load grows, sagging
    // over the joints in the ice, shaking at speed.
    {
        const float load = clampf( f.m_g - 1.0f, 0.0f, 4.0f );
        const float shake = 0.005f * clampf( ( f.m_v - 12.0f ) / 28.0f, 0.0f, 1.0f ) + 0.015f * f.m_bump;
        const float ph = who * 2.1f;
        seat.m_side = cm.m_curve;
        seat.m_tilt = cm.m_curve * ( pilot ? 0.9f : 0.5f );
        seat.m_lean += 0.05f * load;
        seat.m_nod += cm.m_head * ( pilot ? 1.0f : 0.8f ) - cm.m_sag * 4.0f + 4.0f * shake * std::sin( m_clock * 53.0f + ph );
        (void)load;
        seat.m_tilt += 4.0f * shake * std::sin( m_clock * 37.0f + ph );
        seat.m_pelvis.y += cm.m_sag + shake * std::sin( m_clock * 47.0f + ph );
        seat.m_pelvis.x += 0.6f * shake * std::sin( m_clock * 31.0f + ph );
    }

    // The jump in: the pilot hops in from the side, the inner leg first, the knees drawn up over the rim; the
    // brakeman a few strides later from behind, over the tail between his handles, ducking down as he lands.
    CrewPoseS p = seat;
    const float u = cm.m_board;
    if ( u < 1.0f )
    {
        const float k = smooth01( u );
        p = mixPose( sprint, seat, k );
        const float hop = pilot ? 0.30f : 0.38f;
        p.m_pelvis.x = lerpf( sprint.m_pelvis.x, seat.m_pelvis.x, smooth01( u * 1.3f ) );
        p.m_pelvis.y = lerpf( sprint.m_pelvis.y, seat.m_pelvis.y, k ) +
                       hop * std::sin( Pi * std::min( 1.0f, u * 1.15f ) );
        if ( !pilot ) p.m_lean -= 0.35f * std::sin( Pi * u );
        for ( int s = 0; s < 2; ++s )
        {
            const float   side = s == 0 ? 1.0f : -1.0f;
            const float   us = pilot ? clampf( ( u - ( s == 0 ? 0.18f : 0.0f ) ) / 0.82f, 0.0f, 1.0f ) : u;
            const Vector3 tuck = p.m_pelvis + Vector3{ side * ( pilot ? 0.12f : 0.09f ), -0.30f, 0.26f };
            p.m_foot[s] = us < 0.5f ? Vector3Lerp( sprint.m_foot[s], tuck, smooth01( us / 0.5f ) )
                                    : Vector3Lerp( tuck, seat.m_foot[s], smooth01( ( us - 0.5f ) / 0.5f ) );
            p.m_knee[s] = { side * 0.3f, 0.6f, 1.0f };
            // The hands push off on the bar or the handles, then go to the rings or the levers.
            const float uh = smooth01( ( u - 0.3f ) / 0.6f );
            p.m_hand[s] = Vector3Lerp( sprint.m_hand[s], seat.m_hand[s], uh );
            p.m_elbow[s] = Vector3Lerp( sprint.m_elbow[s], seat.m_elbow[s], uh );
        }
    }
    if ( shown == RunE::READY || ( shown == RunE::PUSH && u <= 0.0f ) ) p = sprint;

    // After the line: the brakeman sits up and hauls the brake levers back, the pilot sits up; arms up for a best
    // time or a win.
    if ( shown == RunE::FINISHED )
    {
        const float t = m_runTime;
        if ( pilot )
        {
            const float up = smooth01( ( t - 0.5f ) / 0.8f );
            p.m_lean = lerpf( p.m_lean, 0.10f, up );
            p.m_round = lerpf( p.m_round, 0.0f, up );
            p.m_nod = lerpf( p.m_nod, -0.12f, up );
            if ( !m_celebrate )
            {
                // The hands off the rings onto the cowling's rim.
                const float off = smooth01( ( t - 1.8f ) / 0.5f );
                for ( int s = 0; s < 2; ++s )
                    p.m_hand[s] = Vector3Lerp( p.m_hand[s], { ( s == 0 ? 1.0f : -1.0f ) * 0.31f, 0.56f, 0.50f }, off );
            }
        }
        else
        {
            CrewPoseS upright = p;
            upright.m_pelvis = { 0.0f, 0.30f, -0.74f };
            upright.m_lean = -0.15f;
            upright.m_round = 0.05f;
            upright.m_nod = -0.12f;
            upright.m_side = 0.0f;
            for ( int s = 0; s < 2; ++s ) upright.m_elbow[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.6f, -0.2f, -1.0f };
            p = mixPose( p, upright, smooth01( ( t - 0.3f ) / 0.4f ) );
        }
        armsUp( p, r, m_celebrate ? smooth01( ( t - ( pilot ? 1.5f : 2.1f ) ) / 0.35f ) : 0.0f, t );
    }
    return p;
}

CrewPoseS Bob::skeletonPose( const CrewRigS &r, const RideFeelS &f, RunE shown, float dt )
{
    (void)dt;
    CrewS      &cm = m_crew[0];
    const float v = shown == RunE::READY ? 0.0f : m_v;
    const float quick = clampf( v / 11.0f, 0.0f, 1.0f );

    // The sprint: bent double beside the sled's left, the right hand on its handle, the left arm swinging against
    // the legs; set before the go.
    const Vector3 handle = { 0.21f, 0.23f, 0.33f };   // the wrist over the handle, the fingers round it
    CrewPoseS     sprint;
    {
        const bool  set = shown == RunE::READY;
        const float lean = set ? 1.50f : lerpf( 1.50f, 1.40f, quick );
        const float hipY = ( set ? 0.74f : lerpf( 0.76f, 0.82f, quick ) ) + iceAt( 0.42f, at( m_s ).m_radius );
        const float phase = set ? -0.04f : m_stride;
        sprint.m_lean = lean;
        sprint.m_pitch = 0.5f * lean;
        sprint.m_pelvis = { 0.42f, hipY, runnerZ( r, hipY, lean, handle, 0.30f, 0.95f ) };
        sprint.m_yaw = -0.08f;
        sprint.m_twist = 0.32f;   // the right shoulder down to the sled
        sprint.m_shrug[1] = -0.25f;
        sprint.m_nod = -1.0f;     // the eyes down the track
        sprint.m_hand[1] = handle;
        sprint.m_elbow[1] = { -0.2f, 0.3f, -1.0f };
        const float   back = r.m_back * 0.93f;
        const Vector3 shoulder = sprint.m_pelvis + Vector3{ 0.17f, back * std::cos( lean ), back * std::sin( lean ) };
        const float   swing = set ? 0.0f : -std::cos( 2.0f * Pi * phase );
        sprint.m_hand[0] = shoulder + Vector3{ 0.07f, -0.24f + 0.05f * std::fabs( swing ), 0.30f * swing };   // bent
        sprint.m_elbow[0] = { 0.4f, 0.3f, -1.0f };
        sprint.m_fist = 0.7f;
        StrideS st;
        st.m_radius = at( m_s ).m_radius;
        st.m_phase = phase;
        st.m_speed = set ? 3.0f : m_v;
        st.m_period = set ? 0.6f : clampf( m_beatSeen, 0.3f, 0.8f );
        st.m_lift = set ? 0.0f : lerpf( 0.16f, 0.32f, quick );
        st.m_bounce = set ? 0.0f : lerpf( 0.012f, 0.03f, quick );
        st.m_land = 0.22f;
        st.m_reach = 0.72f;
        sprintLegs( r, sprint, st );
    }

    // Face down on the sled: the chin a hand over the ice at its front, the eyes ahead, the arms tight along the
    // body, the legs together behind it with the toes pointed. The stick dips a shoulder and presses the other
    // side's knee into the sled's back (its lower leg comes up); the load presses the body down.
    CrewPoseS prone;
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        prone.m_hand[s] = { side * 0.19f, 0.16f, -0.16f };
        prone.m_elbow[s] = { side * 0.5f, 1.0f, 0.0f };
        prone.m_foot[s] = { side * 0.10f, 0.13f, -1.02f };
        prone.m_knee[s] = { 0.0f, -1.0f, 0.0f };
        prone.m_toes[s] = { 0.0f, -0.3f, -0.95f };
    }
    prone.m_pelvis = { 0.0f, 0.215f, -0.20f };
    prone.m_pitch = Pi * 0.5f - 0.1f;
    prone.m_lean = Pi * 0.5f + 0.03f;
    prone.m_nod = -1.25f;
    prone.m_fist = 0.4f;
    {
        const float st = f.m_steer, amount = std::fabs( st );
        const int   knee = st > 0.0f ? 0 : 1;
        // Steering: one shoulder pressed down onto the sled's front, the other side's knee onto its back (that lower
        // leg comes up), the head a little into the turn.
        prone.m_twist = 0.36f * st - 0.7f * cm.m_curve;
        prone.m_side = -0.08f * st;
        prone.m_foot[knee].y += 0.17f * amount;
        prone.m_foot[knee].z += 0.14f * amount;
        prone.m_knee[knee] = { ( knee == 0 ? 0.3f : -0.3f ) * amount, -1.0f, 0.0f };
        prone.m_turn = -0.16f * st;
        prone.m_tilt = 0.10f * st;
        const float load = clampf( f.m_g - 1.0f, 0.0f, 4.0f );
        const float shake = 0.004f * clampf( ( f.m_v - 12.0f ) / 28.0f, 0.0f, 1.0f ) + 0.012f * f.m_bump;
        prone.m_pelvis.y += -0.004f * load + 0.5f * cm.m_sag + shake * std::sin( m_clock * 47.0f );
        prone.m_nod += 0.6f * cm.m_head - 3.0f * cm.m_sag + 4.0f * shake * std::sin( m_clock * 53.0f );
        prone.m_lean += 0.015f * load;
        prone.m_twist += 3.0f * shake * std::sin( m_clock * 37.0f );
    }

    // The dive: both hands to the sled's sides, the body flies forward onto it with the legs stretched back, then
    // the arms go back along the body.
    CrewPoseS   p = prone;
    const float u = cm.m_board;
    if ( u < 1.0f )
    {
        const float k = smooth01( u );
        p = mixPose( sprint, prone, k );
        p.m_pelvis.x = lerpf( sprint.m_pelvis.x, prone.m_pelvis.x, smooth01( u * 1.4f ) );
        p.m_pelvis.y = lerpf( sprint.m_pelvis.y, prone.m_pelvis.y, k ) + 0.10f * std::sin( Pi * u );
        const float in = smooth01( u / 0.35f ), out = smooth01( ( u - 0.6f ) / 0.4f );
        for ( int s = 0; s < 2; ++s )
        {
            const float   side = s == 0 ? 1.0f : -1.0f;
            const Vector3 grip = { side * 0.19f, 0.18f, 0.28f };
            p.m_hand[s] = Vector3Lerp( Vector3Lerp( sprint.m_hand[s], grip, in ), prone.m_hand[s], out );
            const Vector3 reach = Vector3Lerp( sprint.m_elbow[s], { side * 0.8f, 0.6f, -0.2f }, in );
            p.m_elbow[s] = Vector3Lerp( reach, prone.m_elbow[s], out );
            p.m_foot[s].y += 0.18f * std::sin( Pi * u );
        }
    }
    if ( shown == RunE::READY || ( shown == RunE::PUSH && u <= 0.0f ) ) p = sprint;

    // After the line: the head up, the toes dragged on the ice to brake; slow, up onto the knees; arms up for a best
    // time or a win.
    if ( shown == RunE::FINISHED )
    {
        const float t = m_runTime, look = smooth01( ( t - 0.15f ) / 0.4f );
        p.m_nod = lerpf( p.m_nod, -1.6f, look );
        p.m_lean = lerpf( p.m_lean, Pi * 0.5f - 0.15f, look );
        p.m_twist *= 1.0f - look;
        CrewPoseS kneel = p;
        kneel.m_pelvis = { 0.0f, 0.52f, -0.34f };
        kneel.m_pitch = 0.15f;
        kneel.m_lean = 0.2f;
        kneel.m_nod = -0.05f;
        kneel.m_turn = 0.0f;
        kneel.m_fist = 0.5f;
        for ( int s = 0; s < 2; ++s )
        {
            const float side = s == 0 ? 1.0f : -1.0f;
            p.m_foot[s] = Vector3Lerp( p.m_foot[s], { side * 0.13f, 0.075f, -0.98f }, m_brake );
            p.m_toes[s] = Vector3Lerp( p.m_toes[s], { 0.0f, -0.85f, -0.5f }, m_brake );
            kneel.m_foot[s] = { side * 0.13f, 0.09f, -0.86f };
            kneel.m_knee[s] = { side * 0.1f, -1.0f, 1.0f };
            kneel.m_toes[s] = { 0.0f, -0.2f, -1.0f };
            kneel.m_hand[s] = { side * 0.18f, 0.42f, -0.08f };
            kneel.m_elbow[s] = { side * 1.0f, 0.0f, -1.0f };
        }
        p = mixPose( p, kneel, smooth01( m_sitUp ) );
        armsUp( p, r, m_celebrate ? m_cheerArms : 0.0f, t );
    }
    return p;
}

CrewPoseS Bob::lugePose( const CrewRigS &r, const RideFeelS &f, RunE shown, float dt )
{
    (void)dt;
    CrewS      &cm = m_crew[0];
    const float radius = at( m_s ).m_radius;

    // Seated at the start, the feet in the runners' bows.
    CrewPoseS sit;
    sit.m_pelvis = { 0.0f, 0.30f, -0.22f };
    sit.m_pitch = -0.35f;
    sit.m_lean = 0.30f;
    sit.m_nod = -0.2f;
    sit.m_fist = 1.0f;
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        sit.m_foot[s] = { side * 0.15f, 0.22f, 0.56f };
        sit.m_knee[s] = { side * 0.3f, 1.0f, 0.3f };
        sit.m_toes[s] = { 0.0f, -0.15f, 1.0f };
        sit.m_elbow[s] = { side * 1.0f, -0.3f, -0.6f };
    }
    // The start handles stay where they are on the ice while the sled rocks to and fro under the athlete and then
    // leaves them: rocked back the arms stretch and the body folds forward; the pull throws it back.
    const float hz = LugeHandles.z - m_s - m_rock;
    CrewPoseS   hold = sit;
    {
        const float back = shown == RunE::READY ? clampf( -m_rock / 0.16f, 0.0f, 1.0f ) : 0.0f;
        const float pull = shown == RunE::READY ? 0.0f : smooth01( m_s / 0.75f );
        hold.m_lean = shown == RunE::READY ? 0.20f + 0.45f * back : lerpf( 0.65f, -0.30f, pull );
        hold.m_nod = shown == RunE::READY ? -0.25f - 0.2f * back : lerpf( -0.4f, 0.1f, pull );
        for ( int s = 0; s < 2; ++s ) hold.m_hand[s] = { ( s == 0 ? 1.0f : -1.0f ) * LugeHandles.x, LugeHandles.y, hz };
    }
    // The strokes: folded forward over the legs, the head low, the spiked gloves punch into the ice beside the knees
    // on the beat and pull back along it to beside the hips, the trunk rocking up a little with the pull; then up off
    // the ice and forward again, the body folding down into the next reach.
    CrewPoseS paddle = sit;
    {
        const float q = fracf( m_stride );
        const float iceY = iceAt( 0.36f, radius ) + 0.04f;
        const float dig = 0.45f;
        for ( int s = 0; s < 2; ++s )
        {
            const float side = s == 0 ? 1.0f : -1.0f;
            if ( q < dig )
            {
                const float k = q / dig;
                paddle.m_hand[s] = { side * 0.36f, iceY + 0.03f * k, lerpf( 0.44f, -0.10f, 0.4f * k + 0.6f * smooth01( k ) ) };
            }
            else
            {
                const float u = ( q - dig ) / ( 1.0f - dig );
                paddle.m_hand[s] = { side * 0.37f, iceY + 0.03f + 0.26f * std::sin( Pi * u ),
                                     lerpf( -0.10f, 0.44f, smooth01( u ) ) };
            }
            paddle.m_elbow[s] = { side * 0.8f, 0.6f, -0.4f };
        }
        const float forward = q < dig ? 1.0f - q / dig : smooth01( ( q - dig ) / ( 1.0f - dig ) );
        paddle.m_pitch = -0.15f + 0.20f * forward;
        paddle.m_lean = lerpf( 0.80f, 1.12f, forward );
        paddle.m_round = 0.15f + 0.10f * forward;
        paddle.m_nod = -0.55f;
    }
    const CrewPoseS start = shown == RunE::READY ? hold : mixPose( hold, paddle, smooth01( ( m_s - 0.75f ) / 0.5f ) );

    // Lying back, feet first: the head lifted just enough to see over the feet, the legs straight and together with
    // the calves on the bows and the toes pointed, the arms along the body on the sled's handles. The stick presses
    // one calf against its runner (that knee bends out a little) and pushes the other shoulder down.
    CrewPoseS lie;
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        lie.m_hand[s] = { side * 0.23f, 0.19f, -0.28f };
        lie.m_elbow[s] = { side * 1.0f, 0.3f, 0.0f };
        lie.m_foot[s] = { side * 0.12f, 0.22f, 0.57f };
        lie.m_knee[s] = { 0.0f, 1.0f, 0.0f };
        lie.m_toes[s] = { 0.0f, 0.12f, 1.0f };
    }
    lie.m_pelvis = { 0.0f, 0.26f, -0.30f };
    lie.m_pitch = -Pi * 0.5f + 0.12f;
    lie.m_lean = -1.40f;
    lie.m_round = 0.25f;
    lie.m_nod = 0.55f;
    lie.m_fist = 1.0f;
    {
        const float st = f.m_steer, amount = std::fabs( st );
        const int   calf = st > 0.0f ? 1 : 0;
        const float side = calf == 0 ? 1.0f : -1.0f;
        // Steering: one calf presses its runner's bow (the knee gives and comes up a little, out to its side), the
        // other shoulder is pushed down into the seat, the head tilts with it.
        lie.m_twist = 0.26f * st + 0.7f * cm.m_curve;
        lie.m_side = 0.07f * st;
        lie.m_tilt = -0.10f * st;
        lie.m_foot[calf].x -= side * 0.03f * amount;
        lie.m_foot[calf].y -= 0.02f * amount;
        lie.m_foot[calf].z -= 0.07f * amount;
        lie.m_knee[calf] = { side * 0.8f * amount, 1.0f, 0.0f };
        const float load = clampf( f.m_g - 1.0f, 0.0f, 4.0f );
        const float shake = 0.004f * clampf( ( f.m_v - 12.0f ) / 28.0f, 0.0f, 1.0f ) + 0.012f * f.m_bump;
        lie.m_pelvis.y += -0.004f * load + 0.5f * cm.m_sag + shake * std::sin( m_clock * 47.0f );
        lie.m_nod += -0.8f * cm.m_head + 3.0f * cm.m_sag + 4.0f * shake * std::sin( m_clock * 53.0f );
        lie.m_twist += 3.0f * shake * std::sin( m_clock * 37.0f );
    }
    CrewPoseS p = lie;
    if ( cm.m_board < 1.0f ) p = mixPose( start, lie, smooth01( cm.m_board ) );

    // After the line: up to sitting, the feet off the bows down onto the ice to brake, arms up for a best time or a
    // win.
    if ( shown == RunE::FINISHED )
    {
        const float t = m_runTime;
        CrewPoseS   up = sit;
        up.m_pelvis = { 0.0f, 0.30f, -0.26f };
        up.m_pitch = -0.3f;
        up.m_lean = 0.12f;
        up.m_nod = -0.05f;
        for ( int s = 0; s < 2; ++s )
        {
            const float side = s == 0 ? 1.0f : -1.0f;
            up.m_hand[s] = { side * 0.26f, 0.24f, -0.20f };
            up.m_elbow[s] = { side * 1.0f, 0.0f, -1.0f };
            up.m_foot[s] = Vector3Lerp( sit.m_foot[s], { side * 0.30f, 0.10f, 0.62f }, m_brake );
            up.m_toes[s] = Vector3Lerp( sit.m_toes[s], { 0.0f, 0.6f, 0.8f }, m_brake );
            up.m_knee[s] = { side * 0.6f, 1.0f, 0.2f };
        }
        p = mixPose( p, up, smooth01( ( t - 0.3f ) / 0.8f ) );
        armsUp( p, r, m_celebrate ? m_cheerArms : 0.0f, t );
    }
    return p;
}

}   // namespace coldgold
