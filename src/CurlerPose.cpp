/**
 * @file CurlerPose.cpp
 * @brief The curlers' bodies: the feet that step or glide over the ice, the bent back, the look, the hands on the
 *        broom, the gestures.
 * @author Rene Weller
 */
#include "CurlerPose.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace curler
{

namespace
{

/** @return a vector of the sheet's plane as a point of the world at a height */
inline Vector3 lift( Vector2 p, float y )
{
    return { p.x, y, p.y };
}

/** @return the middle of a closed hand: a little beyond the wrist along the forearm */
Vector3 gripOf( const SkinModel &m, const std::vector<Transform> &P, const std::string &sfx )
{
    const Vector3 wrist = P[m.bone( "hand" + sfx )].translation;
    const Vector3 elbow = P[m.bone( "lowerarm" + sfx )].translation;
    return wrist + Vector3Normalize( wrist - elbow ) * 0.075f;
}

}   // namespace

void place( CurlerS &cu )
{
    cu.m_world = MatrixMultiply( MatrixRotateY( cu.m_yaw ), MatrixTranslate( cu.m_pos.x, cu.m_pos.y, cu.m_pos.z ) );
}

Vector2 forward( const CurlerS &cu )
{
    return { std::sin( cu.m_yaw ), std::cos( cu.m_yaw ) };
}

float facing( Vector2 dir )
{
    return std::atan2( dir.x, dir.y );
}

float turnTowards( float from, float to, float rate, float dt )
{
    float d = std::fmod( to - from, 2.0f * Pi );
    if ( d > Pi ) d -= 2.0f * Pi;
    if ( d < -Pi ) d += 2.0f * Pi;
    return from + d * ( 1.0f - std::exp( -rate * dt ) );
}

Vector3 toModel( const CurlerS &cu, Vector3 p )
{
    const Vector3 d = p - cu.m_pos;
    const float   c = std::cos( cu.m_yaw ), s = std::sin( cu.m_yaw );
    return { c * d.x - s * d.z, d.y, s * d.x + c * d.z };
}

Vector3 toWorld( const CurlerS &cu, Vector3 p )
{
    const float c = std::cos( cu.m_yaw ), s = std::sin( cu.m_yaw );
    return Vector3{ c * p.x + s * p.z, p.y, -s * p.x + c * p.z } + cu.m_pos;
}

void hips( const SkinModel &m, std::vector<Transform> &P, Vector3 at )
{
    const int pelvis = m.bone( "pelvis" );
    m.shift( P, pelvis, at - P[pelvis].translation );
}

void bend( const SkinModel &m, std::vector<Transform> &P, float lean, float tilt, float twist )
{
    const int     spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
    const Vector3 want =
        Vector3Normalize( { std::sin( tilt ), std::cos( lean ) * std::cos( tilt ), std::sin( lean ) } );
    m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
    if ( std::fabs( twist ) > 1e-4f ) m.turn( P, spine, QuaternionFromAxisAngle( want, twist ), P[spine].translation );
}

void look( const SkinModel &m, std::vector<Transform> &P, Vector3 at, float weight )
{
    const int        head = m.head(), neck = m.bone( "neck_01" );
    const Quaternion turned = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    now = Vector3Normalize( Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, turned ) );
    const Vector3    want = Vector3Normalize( at - P[head].translation );
    // The neck turns so far and no further; the eyes do the rest.
    const float angle = std::acos( clampf( Vector3DotProduct( now, want ), -1.0f, 1.0f ) );
    const float most = 70.0f * DegToRad;
    const float share = clampf( weight, 0.0f, 1.0f ) * ( angle > most ? most / angle : 1.0f );
    const Quaternion q = QuaternionSlerp( QuaternionIdentity(), QuaternionFromVector3ToVector3( now, want ), share );
    m.turn( P, neck, q, P[neck].translation );
}

void foot( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 ankle, Vector3 knee,
           Vector3 along )
{
    const int thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), f = m.bone( "foot" + sfx );
    const int ball = m.bone( "ball" + sfx );
    m.reach( P, thigh, calf, f, ankle, knee );
    const Vector3 now = Vector3Normalize( P[ball].translation - P[f].translation );
    m.turn( P, f, QuaternionFromVector3ToVector3( now, Vector3Normalize( along ) ), P[f].translation );
}

void grip( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 at, Vector3 elbow )
{
    const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
    const int clavicle = m.bone( "clavicle" + sfx );
    // Reaching far, the shoulder blade comes along.
    const float far = Vector3Distance( P[upper].translation, at );
    const float k = clampf( ( far - 0.45f ) / 0.35f, 0.0f, 1.0f ) * 0.2f;
    if ( k > 0.0f )
    {
        const Vector3 base = P[clavicle].translation;
        const Quaternion q = QuaternionFromVector3ToVector3( Vector3Normalize( P[upper].translation - base ),
                                                             Vector3Normalize( at - base ) );
        m.turn( P, clavicle, QuaternionSlerp( QuaternionIdentity(), q, k ), base );
    }
    const Vector3 wrist = at - Vector3Normalize( at - P[upper].translation ) * 0.075f;
    m.reach( P, upper, lower, hand, wrist, elbow );
}

Vector3 handGrip( const SkinModel &m, const std::vector<Transform> &P, const std::string &sfx )
{
    return gripOf( m, P, sfx );
}

void layBroom( CurlerS &cu, Vector3 pad, Vector3 through )
{
    const Vector3 pivot = pad + Vector3{ 0.0f, 0.04f, 0.0f };
    Vector3       y = through - pivot;
    y = Vector3Length( y ) < 1e-4f ? Vector3{ 0.0f, 1.0f, 0.0f } : Vector3Normalize( y );
    // The handle: any roll will do, it is round.
    Vector3 x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
    if ( Vector3Length( x ) < 1e-3f ) x = Vector3CrossProduct( y, { 1.0f, 0.0f, 0.0f } );
    x = Vector3Normalize( x );
    Vector3 z = Vector3CrossProduct( x, y );
    Matrix  h = MatrixIdentity();
    h.m0 = x.x, h.m1 = x.y, h.m2 = x.z;
    h.m4 = y.x, h.m5 = y.y, h.m6 = y.z;
    h.m8 = z.x, h.m9 = z.y, h.m10 = z.z;
    h.m12 = pivot.x, h.m13 = pivot.y, h.m14 = pivot.z;
    cu.m_handleAt = h;
    // The pad lies flat on its swivel, its long side across the handle.
    Vector2 across = { y.z, -y.x };
    if ( Vector2Length( across ) < 1e-3f )
    {
        const Vector2 f = forward( cu );
        across = { f.y, -f.x };
    }
    across = Vector2Normalize( across );
    Matrix p = MatrixIdentity();
    p.m0 = across.x, p.m1 = 0.0f, p.m2 = across.y;
    p.m4 = 0.0f, p.m5 = 1.0f, p.m6 = 0.0f;
    p.m8 = -across.y, p.m9 = 0.0f, p.m10 = across.x;
    p.m12 = pad.x, p.m13 = pad.y, p.m14 = pad.z;
    cu.m_padAt = p;
    cu.m_padPos = pad;
}

void sweepGrip( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, Vector3 pad, Vector3 upper )
{
    const Vector3 pivot = pad + Vector3{ 0.0f, 0.04f, 0.0f };
    const Vector3 dir = Vector3Normalize( upper - pivot );
    const float   reach = clampf( Vector3Distance( upper, pivot ), 0.8f, HandleLength - 0.08f );
    const Vector3 high = pivot + dir * reach, low = pivot + dir * 0.5f;
    layBroom( cu, pad, high );
    // The hand on the side of the pad holds the handle low, the other one near its end.
    const bool    padLeft = toModel( cu, pad ).x > 0.0f;
    const float   sl = padLeft ? 1.0f : -1.0f;
    grip( m, P, padLeft ? "_l" : "_r", toModel( cu, low ), { sl * 0.8f, -0.1f, -0.6f } );
    grip( m, P, padLeft ? "_r" : "_l", toModel( cu, high ), { -sl * 0.9f, 0.2f, -0.8f } );
}

void holdBroom( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, const std::string &sfx, Vector3 pad,
                Vector3 hand, Vector3 elbow )
{
    layBroom( cu, pad, hand );
    grip( m, P, sfx, toModel( cu, hand ), elbow );
}

void walk( CurlerS &cu, float dt, float stance )
{
    const Vector2 p = { cu.m_pos.x, cu.m_pos.z };
    const Vector2 fwd = forward( cu ), left = { fwd.y, -fwd.x };
    const float   speed = Vector2Length( cu.m_vel );
    const float   stepT = clampf( 0.34f - 0.06f * speed, 0.17f, 0.34f );
    Vector2       home[2];
    for ( int i = 0; i < 2; ++i )
        home[i] = p + left * ( ( i == 0 ? 0.5f : -0.5f ) * stance ) + fwd * ( i == 0 ? 0.03f : -0.03f );
    if ( !cu.m_placed )
    {
        for ( int i = 0; i < 2; ++i ) cu.m_feet[i] = { home[i], home[i], 1.0f, 0.0f };
        cu.m_placed = true;
        return;
    }
    // Moving fast to one side the leading foot rides on its slider and the other one pushes.
    const float   sideways = Vector2DotProduct( cu.m_vel, left );
    const int     glider = speed > 0.9f && std::fabs( sideways ) > 0.6f * speed ? ( sideways > 0.0f ? 0 : 1 ) : -1;
    const Vector2 lead = cu.m_vel * ( stepT * 0.5f );
    bool          stepping = false;
    for ( int i = 0; i < 2; ++i )
    {
        FootS &f = cu.m_feet[i];
        if ( i == glider )
        {
            f.m_at = f.m_at + cu.m_vel * dt;
            f.m_at = Vector2Lerp( f.m_at, home[i] + lead * 0.4f, 1.0f - std::exp( -10.0f * dt ) );
            f.m_step = 1.0f;
            f.m_lift = approach( f.m_lift, 0.0f, 20.0f, dt );
            continue;
        }
        if ( f.m_step < 1.0f )
        {
            f.m_step = std::min( 1.0f, f.m_step + dt / stepT );
            f.m_at = Vector2Lerp( f.m_from, home[i] + lead, smooth01( f.m_step ) );
            f.m_lift = std::sin( Pi * f.m_step ) * clampf( 0.035f + 0.02f * speed, 0.035f, 0.08f );
            stepping = true;
        }
        else
            f.m_lift = 0.0f;
    }
    if ( stepping ) return;
    // The next step: the feet take turns, each when the body has left it behind.
    const float need = glider >= 0 ? 0.2f + 0.05f * speed : ( speed > 0.15f ? 0.08f + 0.05f * speed : 0.13f );
    float       off[2];
    for ( int i = 0; i < 2; ++i ) off[i] = Vector2Distance( cu.m_feet[i].m_at, home[i] + lead );
    int which = 1 - cu.m_lastFoot;
    if ( which == glider ) which = 1 - which;
    if ( off[which] < need )
    {
        const int other = 1 - which;
        which = other != glider && off[other] > need * 1.5f ? other : -1;
    }
    if ( which < 0 ) return;
    FootS &f = cu.m_feet[which];
    f.m_from = f.m_at;
    f.m_step = 0.0f;
    cu.m_lastFoot = which;
}

void legs( const SkinModel &m, std::vector<Transform> &P, const CurlerS &cu, float height, float back )
{
    Vector3 ankle[2];
    for ( int i = 0; i < 2; ++i ) ankle[i] = toModel( cu, lift( cu.m_feet[i].m_at, 0.10f + cu.m_feet[i].m_lift ) );
    // The hips over the feet, leaning a little towards the one that carries, lower while a foot is in the air.
    const float   air = std::max( cu.m_feet[0].m_lift, cu.m_feet[1].m_lift );
    const Vector3 mid = ( ankle[0] + ankle[1] ) * 0.5f;
    const Vector3 carry = cu.m_feet[0].m_lift > cu.m_feet[1].m_lift ? ankle[1] : ankle[0];
    const Vector3 over = Vector3Lerp( mid, carry, air > 0.005f ? 0.25f : 0.0f );
    hips( m, P, { over.x * 0.5f, height - air * 0.35f, over.z * 0.5f - back } );
    foot( m, P, "_l", ankle[0], { 0.25f, 0.0f, 1.0f }, { 0.12f, -0.5f, 0.86f } );
    foot( m, P, "_r", ankle[1], { -0.25f, 0.0f, 1.0f }, { -0.12f, -0.5f, 0.86f } );
}

float fistPump( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, float t )
{
    if ( t <= 0.0f || t >= 1.7f ) return 0.0f;
    const float s = sfx == "_l" ? 1.0f : -1.0f;
    // Up beside the head, pulled down hard, up, down again, held, and let go.
    float down = 0.0f;
    if ( t < 0.22f ) down = 0.0f;
    else if ( t < 0.34f ) down = smooth01( ( t - 0.22f ) / 0.12f );
    else if ( t < 0.62f ) down = 1.0f - smooth01( ( t - 0.34f ) / 0.28f );
    else if ( t < 0.74f ) down = smooth01( ( t - 0.62f ) / 0.12f );
    else down = 1.0f;
    const float   in = smooth01( t / 0.22f ) * ( 1.0f - smooth01( ( t - 1.3f ) / 0.4f ) );
    const Vector3 shoulder = P[m.bone( "upperarm" + sfx )].translation;
    const Vector3 top = shoulder + Vector3{ s * 0.06f, 0.2f, 0.2f };
    const Vector3 bottom = shoulder + Vector3{ s * 0.02f, -0.3f, 0.26f };
    const Vector3 at = Vector3Lerp( gripOf( m, P, sfx ), Vector3Lerp( top, bottom, down ), in );
    grip( m, P, sfx, at, { s * 0.6f, -1.0f, -0.1f } );
    return in;
}

void handOnHead( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, float w )
{
    if ( w <= 0.0f ) return;
    const float s = sfx == "_l" ? 1.0f : -1.0f;
    // The head drops a little first, then the hand lies on top of it.
    const int neck = m.bone( "neck_01" );
    m.turn( P, neck, QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, 0.3f * w ), P[neck].translation );
    const int        head = m.head();
    const Quaternion turned = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, turned );
    const Vector3    side = Vector3RotateByQuaternion( { s, 0.0f, 0.0f }, turned );
    const Vector3    top = P[head].translation + up * 0.17f + side * 0.05f;
    grip( m, P, sfx, Vector3Lerp( gripOf( m, P, sfx ), top, w ), { s * 1.0f, 0.4f, 0.3f } );
}

void finish( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu )
{
    // The motion layer: the feet on the ice but one lifted in a step, the hands on the broom (and the stone): the
    // brooms and the stone are placed from them. The weight goes over the standing foot.
    static const MotionTuneS tune = []()
    {
        MotionTuneS t;
        t.m_weight = 0.6f;
        return t;
    }();
    MotionCueS cue;
    cue.m_world = cu.m_world;
    cue.m_clock = cu.m_clock;
    cue.m_tune = &tune;
    const int feet[2] = { m.bone( "foot_l" ), m.bone( "foot_r" ) };
    for ( int s = 0; s < 2; ++s )
    {
        cue.m_feet[s] = feet[s] >= 0 ? 1.0f - smooth01( ( P[feet[s]].translation.y - 0.14f ) / 0.06f ) : 1.0f;
        cue.m_hands[s] = 1.0f;
    }
    cu.m_motion.apply( m, P, cue );
    m.skin( P, cu.m_bones );
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
    const Vector3    at = P[head].translation + up * 0.11f;
    cu.m_hatAt = MatrixMultiply( MatrixScale( 1.02f, 0.78f, 1.02f ), MatrixTranslate( at.x, at.y, at.z ) );
    cu.m_headAt = toWorld( cu, P[head].translation + up * 0.22f );
}

}   // namespace curler

}   // namespace coldgold
