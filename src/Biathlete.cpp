/**
 * @file Biathlete.cpp
 * @brief The biathlete's figure: the rig, laying it onto the skeleton, skating, the range, the finish.
 * @author Rene Weller
 */
#include "Biathlete.h"

#include "MathUtil.h"
#include "MeshBuilder.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace coldgold
{

namespace
{

constexpr Vector3 Side = { 1.0f, 0.0f, 0.0f };   ///< the body's left
constexpr Vector3 Up = { 0.0f, 1.0f, 0.0f };     ///< up
constexpr Vector3 Fwd = { 0.0f, 0.0f, 1.0f };    ///< ahead
constexpr float   AnkleH = 0.105f;               ///< the ankle above the ski's sole, standing on it (m)
constexpr float   PoleLen = 1.50f;               ///< from the fist's middle to the tip (m)
constexpr float   FistAlong = 0.08f;             ///< the fist's middle from the wrist along the hand (m)
constexpr float   FistIn = 0.025f;               ///< ... towards the palm (m)

/** @return the unit vector (or zero for a zero one) */
Vector3 norm( Vector3 v )
{
    const float l = Vector3Length( v );
    return l > 1e-6f ? v * ( 1.0f / l ) : Vector3{ 0.0f, 0.0f, 0.0f };
}

/** @return v turned by q */
Vector3 rot( Quaternion q, Vector3 v )
{
    return Vector3RotateByQuaternion( v, q );
}

/** @return the turn by a about the axis */
Quaternion axisAngle( Vector3 axis, float a )
{
    return QuaternionFromAxisAngle( norm( axis ), a );
}

/** @return the shortest turn from one direction to another (also for opposite ones) */
Quaternion fromTo( Vector3 a, Vector3 b )
{
    a = norm( a );
    b = norm( b );
    if ( Vector3DotProduct( a, b ) < -0.9999f )
    {
        const Vector3 axis = std::fabs( a.x ) < 0.9f ? Vector3CrossProduct( a, Side ) : Vector3CrossProduct( a, Up );
        return axisAngle( axis, Pi );
    }
    return QuaternionFromVector3ToVector3( a, b );
}

/** @return the turn that takes the pair (f0, t0) onto (f, t): f exactly, t as near as it can */
Quaternion frameTo( Vector3 f0, Vector3 t0, Vector3 f, Vector3 t )
{
    const Quaternion q1 = fromTo( f0, f );
    const Vector3    fn = norm( f );
    Vector3          a = rot( q1, t0 );
    a = norm( a - fn * Vector3DotProduct( a, fn ) );
    const Vector3 b = norm( t - fn * Vector3DotProduct( t, fn ) );
    if ( Vector3Length( a ) < 0.5f || Vector3Length( b ) < 0.5f ) return q1;
    const float ang = std::atan2( Vector3DotProduct( Vector3CrossProduct( a, b ), fn ), Vector3DotProduct( a, b ) );
    return QuaternionMultiply( axisAngle( fn, ang ), q1 );
}

/** @return the turn of yaw (about up), then pitch (forward about the side), then roll (+ the right side up) */
Quaternion ypr( float yaw, float pitch, float roll )
{
    return QuaternionMultiply( axisAngle( Up, yaw ),
                               QuaternionMultiply( axisAngle( Side, pitch ), axisAngle( Fwd, -roll ) ) );
}

/** @return a ski's turn: its heading, its tip down (+), its top tilted to its right (+) */
Quaternion skiTurn( float yaw, float pitch, float roll )
{
    return QuaternionMultiply( axisAngle( Up, yaw ),
                               QuaternionMultiply( axisAngle( Side, pitch ), axisAngle( Fwd, roll ) ) );
}

/** @return the quadratic Bezier curve through a (t 0), towards b, to c (t 1) */
Vector3 bezier( Vector3 a, Vector3 b, Vector3 c, float t )
{
    const float s = 1.0f - t;
    return a * ( s * s ) + b * ( 2.0f * s * t ) + c * ( t * t );
}

/** @return 0 before a, 1 after b, smooth between */
float window( float t, float a, float b )
{
    return smooth01( ( t - a ) / std::max( b - a, 1e-4f ) );
}

/** @return a bump: 0 at a and b, 1 halfway */
float bump( float t, float a, float b )
{
    if ( t <= a || t >= b ) return 0.0f;
    return std::sin( Pi * ( t - a ) / ( b - a ) );
}

/** @return half smoothstep, half straight: keeps moving through keyframes without stopping dead */
float glideEase( float t )
{
    t = clampf( t, 0.0f, 1.0f );
    return 0.5f * t + 0.5f * smooth01( t );
}

/** @return the turn of a bone now against the T-pose */
Quaternion turnOf( const std::vector<Transform> &a, const std::vector<Transform> &t, int b )
{
    return QuaternionMultiply( a[b].rotation, QuaternionInvert( t[b].rotation ) );
}

/** @return the matrix of a turn and a place */
Matrix placed( Quaternion q, Vector3 p )
{
    return MatrixMultiply( QuaternionToMatrix( q ), MatrixTranslate( p.x, p.y, p.z ) );
}

}   // namespace

// ----------------------------------------------------------------------------------------------------------------
// Meshes
// ----------------------------------------------------------------------------------------------------------------

Mesh Biathlete::buildRifle()
{
    // A small-bore biathlon rifle, about a metre long, from the butt plate (the origin) along +z: the dark stock with
    // its high comb, the pistol grip, the action with the bolt's handle on the right, the diopter sight on it, the
    // barrel with the front sight's tunnel and the snow cap, under the fore-end the hand stop, four spare magazines
    // in the stock.
    MeshBuilder r;
    const Color stock = { 52, 40, 34, 255 }, metal = { 34, 35, 40, 255 }, steel = { 120, 124, 132, 255 };
    const Color mag = { 210, 160, 40, 255 }, pad = { 24, 24, 28, 255 };
    r.box( { 0.0f, -0.045f, 0.012f }, { 0.021f, 0, 0 }, { 0, 0.075f, 0 }, { 0, 0, 0.012f }, pad );      // butt plate
    r.box( { 0.0f, -0.045f, 0.12f }, { 0.019f, 0, 0 }, { 0, 0.065f, 0 }, { 0, 0, 0.10f }, stock );      // butt stock
    r.box( { 0.0f, 0.040f, 0.14f }, { 0.017f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.085f }, stock );      // high comb
    r.box( { 0.0f, -0.085f, 0.27f }, { 0.016f, 0, 0 }, { 0, 0.05f, 0 }, { 0, 0, 0.022f }, stock );      // pistol grip
    r.box( { 0.0f, -0.005f, 0.28f }, { 0.019f, 0, 0 }, { 0, 0.032f, 0 }, { 0, 0, 0.07f }, stock );      // wrist
    r.box( { 0.0f, -0.025f, 0.52f }, { 0.022f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.15f }, stock );       // fore-end
    r.box( { 0.0f, 0.022f, 0.40f }, { 0.014f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.09f }, metal );       // action
    r.box( { -0.024f, 0.028f, 0.42f }, { 0.012f, 0, 0 }, { 0, 0.008f, 0 }, { 0, 0, 0.008f }, steel );   // bolt handle
    r.box( { 0.0f, -0.045f, 0.31f }, { 0.004f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.004f }, steel );     // trigger
    r.box( { 0.0f, 0.052f, 0.31f }, { 0.010f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.016f }, metal );      // diopter's mount
    r.tube( { 0.0f, 0.076f, 0.29f }, { 0.0f, 0.076f, 0.33f }, 0.013f, 10, metal );                         // ... its eyepiece
    r.tube( { 0.0f, 0.076f, 0.284f }, { 0.0f, 0.076f, 0.29f }, 0.018f, 10, pad );                          // ... its rubber eyecup
    r.tube( { 0.0f, 0.03f, 0.45f }, { 0.0f, 0.03f, 0.95f }, 0.0095f, 8, metal );                          // barrel
    r.box( { 0.0f, 0.050f, 0.93f }, { 0.006f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.012f }, metal );       // front sight's post
    r.tube( { 0.0f, 0.072f, 0.905f }, { 0.0f, 0.072f, 0.955f }, 0.013f, 10, metal );                       // ... its tunnel
    r.box( { 0.0f, 0.03f, 0.94f }, { 0.014f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.012f }, metal );       // snow cap
    r.box( { 0.0f, -0.058f, 0.33f }, { 0.012f, 0, 0 }, { 0, 0.003f, 0 }, { 0, 0, 0.035f }, metal );     // trigger guard
    r.box( { 0.0f, -0.040f, 0.295f }, { 0.012f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.003f }, metal );
    r.box( { 0.0f, 0.062f, 0.13f }, { 0.016f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.06f }, pad );        // cheek piece's pad
    for ( float z : { 0.20f, 0.62f } )                                                                      // the harness's hooks
        r.box( { 0.0f, -0.072f, z }, { 0.006f, 0, 0 }, { 0, 0.008f, 0 }, { 0, 0, 0.006f }, steel );
    r.box( { 0.0f, -0.064f, 0.60f }, { 0.012f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.02f }, metal );      // hand stop
    for ( int i = 0; i < 4; ++i )
        r.box( { 0.026f, -0.03f, 0.47f + i * 0.03f }, { 0.006f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.011f }, mag );
    r.box( { 0.0f, -0.028f, 0.38f }, { 0.012f, 0, 0 }, { 0, 0.022f, 0 }, { 0, 0, 0.016f }, mag );   // the magazine in
    return r.build();
}

Mesh Biathlete::buildPole()
{
    // A skating pole from the middle of the fist down: the grip round it, the carbon shaft, the small basket a
    // little above the tip, the steel tip.
    MeshBuilder p;
    const Color shaft = { 46, 48, 56, 255 }, grip = { 24, 24, 28, 255 }, basket = { 30, 30, 36, 255 };
    p.tube( { 0, 0.05f, 0 }, { 0, -0.11f, 0 }, 0.018f, 8, grip );
    p.tube( { 0, -0.11f, 0 }, { 0, -PoleLen + 0.02f, 0 }, 0.0095f, 6, shaft );
    p.tube( { 0, -PoleLen + 0.02f, 0 }, { 0, -PoleLen, 0 }, 0.004f, 4, { 150, 150, 156, 255 } );
    for ( int k = 0; k < 8; ++k )
    {
        const float a = 2.0f * Pi * k / 8.0f, b = 2.0f * Pi * ( k + 1 ) / 8.0f;
        const float y = -PoleLen + 0.07f;
        // A half basket: a wedge only behind the shaft (it leaves the snow freely).
        if ( std::cos( a ) > 0.2f ) continue;
        p.triangle( { 0, y, 0 }, { 0.035f * std::cos( b ), y - 0.01f, 0.035f * std::sin( b ) },
                    { 0.035f * std::cos( a ), y - 0.01f, 0.035f * std::sin( a ) }, basket );
        p.triangle( { 0, y, 0 }, { 0.035f * std::cos( a ), y - 0.01f, 0.035f * std::sin( a ) },
                    { 0.035f * std::cos( b ), y - 0.01f, 0.035f * std::sin( b ) }, basket );
    }
    return p.build();
}

Mesh Biathlete::buildStrap()
{
    MeshBuilder s;
    s.box( { 0.0f, 0.5f, 0.0f }, { 0.015f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.003f }, { 30, 30, 36, 255 } );
    return s.build();
}

// ----------------------------------------------------------------------------------------------------------------
// The body and the rig
// ----------------------------------------------------------------------------------------------------------------

void Biathlete::measure( const SkinModel &m, const Figure &figure, int body )
{
    BodyS    &b = m_measured[body];
    const int tpose = figure.clip( body, "A_TPose" );
    m.sample( tpose >= 0 ? tpose : figure.idleClip( body ), 0.0f, b.m_tpose );
    b.m_pelvis = m.bone( "pelvis" );
    b.m_spine[0] = m.bone( "spine_01" );
    b.m_spine[1] = m.bone( "spine_02" );
    b.m_spine[2] = m.bone( "spine_03" );
    b.m_neck = m.bone( "neck_01" );
    b.m_head = m.head();
    bool ok = b.m_pelvis >= 0 && b.m_spine[0] >= 0 && b.m_spine[1] >= 0 && b.m_spine[2] >= 0 && b.m_neck >= 0;
    static const char *const fingers[4] = { "index", "middle", "ring", "pinky" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string x = s == 0 ? "_l" : "_r";
        b.m_clavicle[s] = m.bone( "clavicle" + x );
        b.m_upper[s] = m.bone( "upperarm" + x );
        b.m_lower[s] = m.bone( "lowerarm" + x );
        b.m_hand[s] = m.bone( "hand" + x );
        b.m_thigh[s] = m.bone( "thigh" + x );
        b.m_calf[s] = m.bone( "calf" + x );
        b.m_foot[s] = m.bone( "foot" + x );
        b.m_ball[s] = m.bone( "ball" + x );
        for ( int f = 0; f < 4; ++f )
            for ( int j = 0; j < 3; ++j )
            {
                b.m_finger[s][f][j] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( j + 1 ) + x );
                ok = ok && b.m_finger[s][f][j] >= 0;
            }
        for ( int j = 0; j < 3; ++j )
        {
            b.m_thumb[s][j] = m.bone( "thumb_0" + std::to_string( j + 1 ) + x );
            ok = ok && b.m_thumb[s][j] >= 0;
        }
        ok = ok && b.m_clavicle[s] >= 0 && b.m_upper[s] >= 0 && b.m_lower[s] >= 0 && b.m_hand[s] >= 0 &&
             b.m_thigh[s] >= 0 && b.m_calf[s] >= 0 && b.m_foot[s] >= 0 && b.m_ball[s] >= 0;
    }
    if ( !ok || b.m_tpose.empty() ) return;
    const std::vector<Transform> &t = b.m_tpose;
    const Vector3                 toBall = t[b.m_ball[0]].translation - t[b.m_foot[0]].translation;
    b.m_footLen = Vector3Length( toBall );
    b.m_footPitch = std::asin( clampf( -toBall.y / std::max( b.m_footLen, 1e-3f ), -1.0f, 1.0f ) );
    b.m_leg = Vector3Distance( t[b.m_thigh[0]].translation, t[b.m_calf[0]].translation ) +
              Vector3Distance( t[b.m_calf[0]].translation, t[b.m_foot[0]].translation );
    for ( int s = 0; s < 2; ++s )
    {
        const Vector3 h = t[b.m_hand[s]].translation;
        b.m_handF[s] = norm( t[b.m_finger[s][1][0]].translation - h );
        Vector3 th = t[b.m_finger[s][0][0]].translation - t[b.m_finger[s][3][0]].translation;
        b.m_handT[s] = norm( th - b.m_handF[s] * Vector3DotProduct( th, b.m_handF[s] ) );
    }
    // The right eye, from the head bone (the bodies are of a size: scaled by the head's height).
    const float scale = t[b.m_head].translation.y / 1.60f;
    b.m_eye = Vector3{ -0.032f, 0.099f, 0.090f } * scale;
    b.m_hip = t[b.m_pelvis].translation.y;
    b.m_ready = true;
}

Biathlete::RigS Biathlete::mix( const RigS &a, const RigS &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    RigS r = b;
    r.m_pelvis = Vector3Lerp( a.m_pelvis, b.m_pelvis, t );
    r.m_yaw = lerpf( a.m_yaw, b.m_yaw, t );
    r.m_pitch = lerpf( a.m_pitch, b.m_pitch, t );
    r.m_roll = lerpf( a.m_roll, b.m_roll, t );
    r.m_bend = lerpf( a.m_bend, b.m_bend, t );
    r.m_side = lerpf( a.m_side, b.m_side, t );
    r.m_twist = lerpf( a.m_twist, b.m_twist, t );
    r.m_breath = lerpf( a.m_breath, b.m_breath, t );
    r.m_shrug = lerpf( a.m_shrug, b.m_shrug, t );
    r.m_neck = lerpf( a.m_neck, b.m_neck, t );
    r.m_headYaw = lerpf( a.m_headYaw, b.m_headYaw, t );
    r.m_headRoll = lerpf( a.m_headRoll, b.m_headRoll, t );
    for ( int s = 0; s < 2; ++s )
    {
        FootS       &f = r.m_foot[s];
        const FootS &fa = a.m_foot[s], &fb = b.m_foot[s];
        f.m_at = Vector3Lerp( fa.m_at, fb.m_at, t );
        f.m_knee = Vector3Lerp( fa.m_knee, fb.m_knee, t );
        f.m_ski = QuaternionSlerp( fa.m_ski, fb.m_ski, t );
        f.m_heel = lerpf( fa.m_heel, fb.m_heel, t );
        f.m_toes = Vector3Lerp( fa.m_toes, fb.m_toes, t );
        HandS       &h = r.m_hand[s];
        const HandS &ha = a.m_hand[s], &hb = b.m_hand[s];
        h.m_at = Vector3Lerp( ha.m_at, hb.m_at, t );
        h.m_elbow = Vector3Lerp( ha.m_elbow, hb.m_elbow, t );
        h.m_fingers = Vector3Lerp( ha.m_fingers, hb.m_fingers, t );
        h.m_thumb = Vector3Lerp( ha.m_thumb, hb.m_thumb, t );
        h.m_grip = lerpf( ha.m_grip, hb.m_grip, t );
        // A rifle point blends in and out through its hold.
        const float holdA = ha.m_rifle >= 0 ? ha.m_hold : 0.0f, holdB = hb.m_rifle >= 0 ? hb.m_hold : 0.0f;
        h.m_rifle = hb.m_rifle >= 0 ? hb.m_rifle : ha.m_rifle;
        h.m_rifleB = hb.m_rifle >= 0 ? hb.m_rifleB : ha.m_rifleB;
        h.m_toB = hb.m_rifle >= 0 ? hb.m_toB : ha.m_toB;
        if ( ha.m_rifle >= 0 && hb.m_rifle >= 0 && ha.m_rifle != hb.m_rifle )
        {
            // From one point to another: the first as the second's alternative.
            h.m_rifle = ha.m_rifle;
            h.m_rifleB = hb.m_rifle;
            h.m_toB = t;
        }
        h.m_hold = lerpf( holdA, holdB, t );
        h.m_cuff = lerpf( ha.m_cuff, hb.m_cuff, t );
        r.m_poleLie[s] = Vector3Lerp( a.m_poleLie[s], b.m_poleLie[s], t );
    }
    r.m_poles = lerpf( a.m_poles, b.m_poles, t );
    r.m_rifleBack = lerpf( a.m_rifleBack, b.m_rifleBack, t );
    r.m_rifleAim = lerpf( a.m_rifleAim, b.m_rifleAim, t );
    r.m_rifleAt = Vector3Lerp( a.m_rifleAt, b.m_rifleAt, t );
    r.m_rifleRot = QuaternionSlerp( a.m_rifleRot, b.m_rifleRot, t );
    r.m_kick = lerpf( a.m_kick, b.m_kick, t );
    r.m_sling = lerpf( a.m_sling, b.m_sling, t );
    return r;
}

Vector3 Biathlete::riflePoint( int i, bool left, Vector3 &fingers, Vector3 &thumb )
{
    switch ( i )
    {
    case RIFLE_GRIP:
        // Round the pistol grip from the right, the thumb side up the grip.
        fingers = left ? Vector3{ -1.0f, 0.0f, 0.0f } : Vector3{ 1.0f, 0.0f, 0.15f };
        thumb = norm( { 0.0f, 0.85f, 0.45f } );
        return { 0.0f, -0.09f, 0.268f };
    case RIFLE_FORE:
        // The fore-end lies on the palm before the hand stop, the thumb along it, the fingers round its right side.
        fingers = left ? Vector3{ -1.0f, 0.25f, 0.0f } : Vector3{ 1.0f, 0.25f, 0.0f };
        thumb = { 0.0f, 0.0f, 1.0f };
        return { 0.015f, -0.07f, 0.57f };
    case RIFLE_MAG:
        // Standing: the rifle rests on the fist under the magazine, the knuckles up.
        fingers = { 0.0f, 1.0f, 0.2f };
        thumb = { -0.3f, 0.0f, 1.0f };
        return { 0.0f, -0.085f, 0.40f };
    case RIFLE_BOLT:
        fingers = { 0.3f, 0.0f, 1.0f };
        thumb = { 0.0f, 1.0f, 0.0f };
        return { -0.05f, 0.03f, 0.42f };
    default:
        // Round the barrel near the muzzle, the thumb towards the muzzle.
        fingers = left ? Vector3{ -1.0f, 0.0f, 0.0f } : Vector3{ 1.0f, 0.0f, 0.0f };
        thumb = { 0.0f, 0.0f, 1.0f };
        return { 0.0f, 0.01f, 0.72f };
    }
}

void Biathlete::apply( const SkinModel &m, const RigS &r, std::vector<Transform> &a )
{
    const BodyS                  &b = m_measured[m_body];
    const std::vector<Transform> &t = b.m_tpose;
    a = t;
    auto turned = [&]( int bone ) { return turnOf( a, t, bone ); };

    // The hips: placed, turned.
    m.shift( a, b.m_pelvis, r.m_pelvis - a[b.m_pelvis].translation );
    m.turn( a, b.m_pelvis, ypr( r.m_yaw, r.m_pitch, r.m_roll ), r.m_pelvis );

    // The spine bent, leant, turned, shared over its three bones (the lower back takes most); the breath lifts the
    // chest.
    static const float share[3] = { 0.42f, 0.33f, 0.25f };
    for ( int i = 0; i < 3; ++i )
    {
        const int        s = b.m_spine[i];
        const Quaternion now = turned( s );
        const float      bend = r.m_bend * share[i] - ( i == 2 ? 0.06f * r.m_breath : 0.0f );
        const Quaternion q = QuaternionMultiply( axisAngle( rot( now, Up ), r.m_twist * share[i] ),
                                                 QuaternionMultiply( axisAngle( rot( now, Fwd ), -r.m_side * share[i] ),
                                                                     axisAngle( rot( now, Side ), bend ) ) );
        m.turn( a, s, q, a[s].translation );
    }
    // The shoulders drawn up (and with the breath).
    {
        const Quaternion chest = turned( b.m_spine[2] );
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            const int   c = b.m_clavicle[s];
            m.turn( a, c, axisAngle( rot( chest, Fwd ), sg * ( r.m_shrug + 0.05f * r.m_breath ) ), a[c].translation );
        }
    }
    // The head: bowed and turned over the neck and the head, tilted at the head.
    for ( int k = 0; k < 2; ++k )
    {
        const int        bone = k == 0 ? b.m_neck : b.m_head;
        const Quaternion now = turned( bone );
        Quaternion       q = QuaternionMultiply( axisAngle( rot( now, Up ), r.m_headYaw * 0.5f ),
                                                 axisAngle( rot( now, Side ), r.m_neck * 0.5f ) );
        if ( k == 1 ) q = QuaternionMultiply( axisAngle( rot( QuaternionMultiply( q, now ), Fwd ), r.m_headRoll ), q );
        m.turn( a, bone, q, a[bone].translation );
    }
    const Quaternion headTurn = turned( b.m_head );
    m_eyeAt = a[b.m_head].translation + rot( headTurn, b.m_eye );

    // The shoulder girdle follows a reach up or forward (in the chest's frame); a hand on the rifle leaves it.
    {
        const Quaternion chest = turned( b.m_spine[2] );
        for ( int s = 0; s < 2; ++s )
        {
            const float   sg = s == 0 ? 1.0f : -1.0f;
            const HandS  &h = r.m_hand[s];
            const float   free = h.m_rifle >= 0 ? 1.0f - h.m_hold : 1.0f;
            const int     cl = b.m_clavicle[s];
            const Vector3 d = h.m_at - a[b.m_upper[s]].translation;
            const float   raise = clampf( Vector3DotProduct( d, rot( chest, Up ) ) * 0.45f, -0.05f, 0.30f ) * free;
            const float   ahead = clampf( Vector3DotProduct( d, rot( chest, Fwd ) ) * 0.35f, -0.12f, 0.25f ) * free;
            m.turn( a, cl,
                    QuaternionMultiply( axisAngle( rot( chest, Up ), -sg * ahead ),
                                        axisAngle( rot( chest, Fwd ), sg * raise ) ),
                    a[cl].translation );
        }
    }

    // The rifle: on the back (rigid with the middle of the back, the muzzle up over the right shoulder, the sights
    // outward), held where the rig says, or at the cheek: the butt plate in the pocket of the right shoulder, level
    // towards the targets, the head bowed and tilted onto the comb so the right eye looks along the sights; kicked
    // up and back by a shot.
    {
        // Along the back as it is bent: from the small of the back up past the right shoulder.
        const Quaternion chest = turned( b.m_spine[2] );
        const Vector3    lo = a[b.m_spine[0]].translation, spineUp = norm( a[b.m_neck].translation - lo );
        const Vector3    left = rot( chest, Side );
        Vector3          out = rot( chest, Fwd ) * -1.0f;
        out = norm( out - spineUp * Vector3DotProduct( out, spineUp ) );
        const Vector3    along = norm( spineUp - left * 0.32f );
        const Quaternion qBack = frameTo( Fwd, Up, along, out );
        const Vector3    pBack = lo + out * 0.15f + left * 0.10f - spineUp * 0.16f;
        const Quaternion qAim =
            QuaternionMultiply( axisAngle( Up, r.m_sway.x ), axisAngle( Side, -r.m_sway.y - 0.07f * r.m_kick ) );
        const Vector3 eyeOnRifle = { 0.0f, 0.10f, 0.14f }, buttOnRifle = { 0.0f, -0.06f, 0.0f };
        Vector3       pAim = m_rifleP;
        if ( r.m_rifleAim > 0.0f )
        {
            // The right shoulder drawn up to the stock; the pocket inside and in front of its joint.
            const int cl = b.m_clavicle[1];
            m.turn( a, cl, axisAngle( rot( chest, Fwd ), -0.22f * r.m_rifleAim ), a[cl].translation );
            const Vector3 pocket =
                a[b.m_upper[1]].translation + left * 0.07f + rot( chest, Fwd ) * 0.06f - rot( chest, Up ) * 0.01f;
            const Vector3 pButt = pocket - rot( qAim, buttOnRifle ) - Fwd * ( 0.03f * r.m_kick );
            const Vector3 eyeWant = pButt + rot( qAim, eyeOnRifle );
            // The head down to the stock: the neck turned so the eye goes towards the sight line.
            const int     neck = b.m_neck;
            const Vector3 n = a[neck].translation;
            Quaternion    q = fromTo( m_eyeAt - n, eyeWant - n );
            const float   most = 0.42f;   // the neck bends no further (the rifle does the rest)
            const float   ang = 2.0f * std::acos( clampf( std::fabs( q.w ), 0.0f, 1.0f ) );
            q = QuaternionSlerp( QuaternionIdentity(), q,
                                 clampf( r.m_rifleAim, 0.0f, 1.0f ) * std::min( 1.0f, most / std::max( ang, 1e-4f ) ) );
            m.turn( a, neck, q, n );
            m_eyeAt = a[b.m_head].translation + rot( turned( b.m_head ), b.m_eye );
            // What the neck could not do, the rifle does (mostly up or down at the shoulder).
            pAim = pButt + ( m_eyeAt - eyeWant ) * 0.8f;
        }
        Quaternion q = QuaternionSlerp( r.m_rifleRot, qAim, r.m_rifleAim );
        Vector3    p = Vector3Lerp( r.m_rifleAt, pAim, r.m_rifleAim );
        q = QuaternionSlerp( q, qBack, r.m_rifleBack );
        p = Vector3Lerp( p, pBack, r.m_rifleBack );
        m_rifleQ = q;
        m_rifleP = p;
        m_rifle = placed( q, p );
    }

    // The legs: each ankle to its place (no further than the straight leg reaches, sliding in along the snow if it
    // would), the knee the way asked; the foot flat on its ski (or the toes as asked), the ski under the ball.
    for ( int s = 0; s < 2; ++s )
    {
        const FootS  &f = r.m_foot[s];
        const Vector3 hip = a[b.m_thigh[s]].translation;
        Vector3       to = f.m_at - hip;
        const float   L = b.m_leg * 0.995f;
        if ( Vector3Length( to ) > L )
        {
            const float flat = std::sqrt( to.x * to.x + to.z * to.z );
            const float can = std::sqrt( std::max( 0.0f, L * L - to.y * to.y ) );
            if ( flat > 1e-4f )
            {
                to.x *= can / flat;
                to.z *= can / flat;
            }
        }
        // The knee over its ski: skis in a V take the knees with them, most of the way.
        Vector3 bend = f.m_knee;
        if ( bend.z > 0.5f && Vector3Length( f.m_toes ) < 0.1f )
        {
            const Vector3 along = rot( f.m_ski, Fwd );
            if ( along.z > 0.3f ) bend.x += 0.75f * bend.z * along.x / along.z;
        }
        m.reach( a, b.m_thigh[s], b.m_calf[s], b.m_foot[s], hip + to, bend );
        const int     foot = b.m_foot[s], ball = b.m_ball[s];
        const bool    toes = Vector3Length( f.m_toes ) > 0.1f;
        const float   ang = b.m_footPitch + f.m_heel;
        const Vector3 want = toes ? norm( f.m_toes ) : rot( f.m_ski, { 0.0f, -std::sin( ang ), std::cos( ang ) } );
        m.turn( a, foot, fromTo( a[ball].translation - a[foot].translation, want ), a[foot].translation );
        // Its roll: the foot's side the ski's side.
        const Vector3 latNow = rot( turned( foot ), Side ), latWant = rot( f.m_ski, Side );
        const Vector3 pa = norm( latNow - want * Vector3DotProduct( latNow, want ) );
        const Vector3 pb = norm( latWant - want * Vector3DotProduct( latWant, want ) );
        if ( Vector3Length( pa ) > 0.5f && Vector3Length( pb ) > 0.5f )
        {
            const float roll =
                std::atan2( Vector3DotProduct( Vector3CrossProduct( pa, pb ), want ), Vector3DotProduct( pa, pb ) );
            m.turn( a, foot, axisAngle( want, roll ), a[foot].translation );
        }
        // The ski hangs at the ball: its binding's pin under the ball of the foot.
        const Vector3 pin = { 0.0f, AnkleH - b.m_footLen * std::sin( b.m_footPitch ),
                              b.m_footLen * std::cos( b.m_footPitch ) };
        const Vector3 origin = a[ball].translation - rot( f.m_ski, pin );
        m_ski[s] = placed( f.m_ski, origin );
    }

    // The arms: the shoulder drawn forward and up towards a high, far reach; the wrist behind the fist; the hand
    // turned so the fist closes round what it holds (the pole runs through it along the thumb side); the fingers
    // closed.
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        HandS       h = r.m_hand[s];
        if ( h.m_rifle >= 0 && h.m_hold > 0.0f )
        {
            Vector3       fa, ta, fb, tb;
            const Vector3 pa = riflePoint( h.m_rifle, s == 0, fa, ta );
            Vector3       pr = pa, fr = fa, tr = ta;
            if ( h.m_rifleB >= 0 && h.m_toB > 0.0f )
            {
                const Vector3 pb = riflePoint( h.m_rifleB, s == 0, fb, tb );
                pr = Vector3Lerp( pa, pb, h.m_toB );
                fr = norm( Vector3Lerp( fa, fb, h.m_toB ) );
                tr = norm( Vector3Lerp( ta, tb, h.m_toB ) );
            }
            h.m_at = Vector3Lerp( h.m_at, m_rifleP + rot( m_rifleQ, pr ), h.m_hold );
            h.m_fingers = Vector3Lerp( h.m_fingers, rot( m_rifleQ, fr ), h.m_hold );
            h.m_thumb = Vector3Lerp( h.m_thumb, rot( m_rifleQ, tr ), h.m_hold );
        }
        if ( s == 1 && h.m_cuff > 0.0f )
        {
            // The sling's cuff: the right fist on the outside of the left upper arm (posed already), pulling it up.
            const Vector3 lu = a[b.m_upper[0]].translation, ll = a[b.m_lower[0]].translation;
            const Vector3 axis = norm( ll - lu ), mid = Vector3Lerp( lu, ll, 0.45f );
            Vector3       outward = mid - a[b.m_spine[2]].translation;
            outward = norm( outward - axis * Vector3DotProduct( outward, axis ) );
            const Vector3 cuff = mid + outward * 0.07f - axis * ( 0.04f * h.m_cuff );
            h.m_at = Vector3Lerp( h.m_at, cuff, clampf( h.m_cuff, 0.0f, 1.0f ) );
            h.m_thumb = Vector3Lerp( h.m_thumb, Vector3{}, h.m_cuff );
            h.m_fingers = Vector3Lerp( h.m_fingers, Vector3{}, h.m_cuff );
        }
        const int     up = b.m_upper[s], lo = b.m_lower[s], hand = b.m_hand[s];
        const Vector3 shoulder = a[up].translation;
        Vector3       thumb = norm( h.m_thumb );
        Vector3       fingers = h.m_fingers;
        const bool    framed = Vector3Length( thumb ) > 0.5f;
        Vector3       wrist;
        if ( framed )
        {
            if ( Vector3Length( fingers ) < 0.1f ) fingers = h.m_at - shoulder;
            fingers = norm( fingers - thumb * Vector3DotProduct( fingers, thumb ) );
            if ( Vector3Length( fingers ) < 0.5f ) fingers = norm( Vector3CrossProduct( thumb, Side ) );
            const Vector3 palm = Vector3CrossProduct( fingers, thumb ) * sg;
            wrist = h.m_at - fingers * FistAlong - palm * FistIn;
        }
        else
            wrist = h.m_at - norm( h.m_at - shoulder ) * FistAlong;
        // A free hand passes the shoulder at a distance: an arm folded up altogether has no side its elbow goes to.
        if ( h.m_rifle < 0 && h.m_cuff <= 0.0f )
        {
            const Vector3 d = wrist - shoulder;
            const float   l = Vector3Length( d ), full = 0.30f, least = 0.22f;
            if ( l < full && l > 1e-3f ) wrist = shoulder + d * ( ( least + ( full - least ) * ( l / full ) * ( l / full ) ) / l );
        }
        m.reach( a, up, lo, hand, wrist, h.m_elbow );
        if ( framed )
        {
            const Quaternion want = frameTo( b.m_handF[s], b.m_handT[s], fingers, thumb );
            m.turn( a, hand, QuaternionMultiply( want, QuaternionInvert( turned( hand ) ) ), a[hand].translation );
        }
        // The fingers round the grip, the thumb over them.
        const Quaternion   ht = turned( hand );
        const Vector3      fNow = rot( ht, b.m_handF[s] ), tNow = rot( ht, b.m_handT[s] );
        const Vector3      palmNow = Vector3CrossProduct( fNow, tNow ) * sg;
        const Vector3      curlAxis = Vector3CrossProduct( fNow, palmNow );
        static const float curl[3] = { 1.05f, 1.25f, 0.75f };
        // Round the pistol grip the whole hand closes, the index finger with the rest (it stuck out straight there).
        const bool  onGrip = h.m_rifle == RIFLE_GRIP && h.m_hold > 0.5f;
        const float closed = onGrip ? std::max( h.m_grip, 1.2f ) : h.m_grip;
        for ( int f = 0; f < 4; ++f )
            for ( int j = 0; j < 3; ++j )
            {
                const int bone = b.m_finger[s][f][j];
                m.turn( a, bone, axisAngle( curlAxis, closed * curl[j] * ( f == 0 && !onGrip ? 0.9f : 1.0f ) ),
                        a[bone].translation );
            }
        m.turn( a, b.m_thumb[s][0], axisAngle( fNow * sg, 0.55f * h.m_grip ), a[b.m_thumb[s][0]].translation );
        for ( int j = 1; j < 3; ++j )
            m.turn( a, b.m_thumb[s][j], axisAngle( curlAxis, 0.45f * h.m_grip ), a[b.m_thumb[s][j]].translation );
        // The fist's middle and the pole through it.
        const Vector3 fist = a[hand].translation + fNow * FistAlong + palmNow * FistIn;
        m_poles[s].m_fist = fist;
        const Vector3 poleUp = framed ? rot( ht, b.m_handT[s] ) : Up;
        const Matrix  held = placed( fromTo( Up, poleUp ), fist );
        const Matrix  lying = placed( fromTo( Up, { 0.0f, 0.0f, 1.0f } ), r.m_poleLie[s] );
        if ( r.m_poles >= 0.999f )
            m_pole[s] = held;
        else
        {
            const float      w = clampf( r.m_poles, 0.0f, 1.0f );
            const Quaternion q = QuaternionSlerp( fromTo( Up, Fwd ), fromTo( Up, poleUp ), w );
            m_pole[s] = placed( q, Vector3Lerp( r.m_poleLie[s], fist, w ) );
        }
        (void)lying;
    }

    // The sling: from the left upper arm (above the elbow) to the swivel under the fore-end.
    m_strapCount = 0;
    if ( r.m_sling > 0.05f )
    {
        const Vector3 arm = Vector3Lerp( a[b.m_upper[0]].translation, a[b.m_lower[0]].translation, 0.6f ) +
                            Vector3{ 0.0f, 0.02f, 0.0f };
        const Vector3 swivel = m_rifleP + rot( m_rifleQ, { 0.0f, -0.07f, 0.615f } );
        const Vector3 from = Vector3Lerp( swivel, arm, clampf( r.m_sling, 0.0f, 1.0f ) );
        const Vector3 d = from - swivel;
        const float   len = Vector3Length( d );
        if ( len > 0.02f )
            m_straps[m_strapCount++] =
                MatrixMultiply( MatrixScale( 1.0f, len, 1.0f ), placed( fromTo( Up, d ), swivel ) );
    }

    m_hips = a[b.m_pelvis].translation.y;

    // The hat on the head, turned with it: pulled down at the back, its brim over the brows, the eyes free.
    const Quaternion ht = turned( b.m_head );
    const float      sc = t[b.m_head].translation.y / 1.60f;
    m_hat = placed( ht, a[b.m_head].translation + rot( ht, { 0.0f, 0.135f * sc, -0.028f * sc } ) );
}

// ----------------------------------------------------------------------------------------------------------------
// Activities
// ----------------------------------------------------------------------------------------------------------------

void Biathlete::breathe( RigS &r, float amount ) const
{
    // Each breath lifts the chest and the shoulders; heavier breathing shows more, a spent athlete hunches. Held for
    // the shot, the breath stops half out and the chest stays still.
    const float b = lerpf( m_breathDepth * ( 0.5f + 0.5f * std::sin( m_breathPhase ) ), 0.3f * m_breathDepth, m_held );
    r.m_breath += b * amount;
    r.m_shrug += 0.03f * b * amount;
}

Biathlete::RigS Biathlete::stand( const BiathleteInS &in, float ready )
{
    // Upright on the skis side by side, the knees soft; ready for the start the body sinks and leans over the poles,
    // planted beside the boots.
    const BodyS &b = m_measured[m_body];
    RigS         r;
    const float  g = in.m_grade;
    r.m_pelvis = { 0.0f, b.m_hip - 0.04f - 0.10f * ready, -0.05f - 0.04f * ready };
    r.m_pitch = 0.08f + 0.22f * ready;
    r.m_bend = 0.06f + 0.30f * ready;
    r.m_neck = -0.05f - 0.30f * ready;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        const float z = 0.02f;
        r.m_foot[s].m_at = { sg * 0.11f, g * z + AnkleH, z };
        r.m_foot[s].m_ski = skiTurn( sg * 0.03f, -std::atan( g ), 0.0f );
        r.m_foot[s].m_knee = { -sg * 0.1f, 0.0f, 1.0f };
        // The hands on the grips, the poles in the snow beside the boots, leaning back a little.
        HandS &h = r.m_hand[s];
        h.m_at =
            Vector3{ sg * lerpf( 0.27f, 0.25f, ready ), lerpf( 1.12f, 1.22f, ready ), lerpf( 0.22f, 0.36f, ready ) } *
            ( b.m_hip / 0.949f );
        const float   dy = h.m_at.y;
        const Vector3 tip = { h.m_at.x + sg * 0.07f, 0.0f,
                              h.m_at.z - std::sqrt( std::max( 0.01f, PoleLen * PoleLen - dy * dy - 0.0049f ) ) };
        h.m_thumb = norm( h.m_at - tip );
        h.m_elbow = { sg * 0.6f, -0.6f, -0.5f };
        h.m_grip = 0.85f;
        PoleS &p = m_poles[s];
        p.m_planted = true;
        p.m_tip = tip;
        p.m_plant = h.m_at;
        p.m_k = 0.0f;
        p.m_dir = norm( tip - h.m_at );
    }
    return r;
}

Biathlete::RigS Biathlete::skate( const BiathleteInS &in, float dt )
{
    const BodyS &b = m_measured[m_body];
    const float  v = in.m_v, g = in.m_grade;
    const float  tired = clampf( in.m_tired, 0.0f, 1.0f );
    const bool   arriving = in.m_act == BiathleteActE::ARRIVE;
    const float  size = b.m_hip / 0.949f;   // the hands' places are a man's: smaller for a smaller body

    // The technique by the slope ahead, changing over a second: V2 on the flat, V1 uphill, short steps on the steep;
    // the tuck when asked, plain gliding when no push has come for a while (or rolling onto the mat).
    m_v1 = approach( m_v1, window( in.m_gradeAhead, 0.02f, 0.05f ), 2.0f, dt );
    m_steep = approach( m_steep, window( in.m_gradeAhead, 0.07f, 0.11f ), 2.0f, dt );
    m_tuck = approach( m_tuck, in.m_tuck ? 1.0f : 0.0f, 6.0f, dt );
    const bool noPush = in.m_sinceStroke > in.m_beat * 1.4f + 0.3f || ( arriving && in.m_toStop < 6.0f );
    m_glide = approach( m_glide, noPush ? 1.0f : 0.0f, 3.0f, dt );
    m_turn = approach( m_turn, in.m_curve * v, 4.0f, dt );
    m_dp = approach( m_dp, window( -in.m_gradeAhead, 0.012f, 0.035f ) * window( v, 5.5f, 7.0f ) * ( 1.0f - m_tuck ),
                     2.0f, dt );
    const float w1 = m_v1 * ( 1.0f - m_steep ), ws = m_steep, w2 = 1.0f - m_v1;

    // The stride: both strides in one phase, 0 .. 1 gliding on the left ski, 1 .. 2 on the right.
    const float u = clampf( in.m_sinceStroke / std::max( in.m_beat, 0.2f ), 0.0f, 1.0f );
    const float gs = in.m_side > 0 ? -1.0f : 1.0f;   // the gliding ski in the body's space (+1 the left)
    const float phi = u + ( gs > 0.0f ? 0.0f : 1.0f );

    // The technique's numbers, blended: the V's half angle, the hips' sway, how deep they sink when the weight comes
    // onto the ski and how high they rise, how far the gliding ski drifts out and the push reaches out and back,
    // how high the swinging ski lifts, where it is set down, when the glide ends, the trunk's lean.
    auto        blend3 = [&]( float a2, float a1, float as ) { return a2 * w2 + a1 * w1 + as * ws; };
    const float vAngle = blend3( clampf( 0.30f - 0.013f * ( v - 4.0f ), 0.20f, 0.30f ), 0.36f, 0.50f );
    const float sway = blend3( 0.17f, 0.20f, 0.11f ) * ( 1.0f - 0.25f * tired ) * ( 1.0f - m_dp );
    const float sink = blend3( 0.21f, 0.23f, 0.25f ) + 0.03f * tired;
    const float rise = blend3( 0.11f, 0.13f, 0.18f ) + 0.03f * tired;
    const float out = blend3( 0.29f, 0.31f, 0.28f );
    const float reach = blend3( 0.62f, 0.58f, 0.46f ) * ( 1.0f - 0.12f * tired );
    const float behind = blend3( 0.24f, 0.20f, 0.10f ) * ( 1.0f - 0.2f * tired );
    const float lift = blend3( 0.07f, 0.09f, 0.12f ) * ( 1.0f - 0.3f * tired );
    const float ahead = blend3( 0.10f, 0.12f, 0.16f );
    const float glideEnd = blend3( 0.68f, 0.62f, 0.48f );
    const float lean = blend3( 0.60f, 0.64f, 0.72f ) + 0.12f * tired;

    // The hips sway over the gliding ski: across quickly while the weight changes, resting over it while it glides.
    auto swayAt = [&]( float p )
    { return sway * std::tanh( 2.4f * std::sin( Pi * ( p + 0.06f ) ) ) / std::tanh( 2.4f ); };
    const float H = swayAt( phi );
    const float over = H / std::max( sway, 1e-3f );   // -1 .. 1: over the right .. left ski

    RigS        r;
    const float hipY = b.m_hip - lerpf( rise, sink, 0.5f + 0.5f * std::cos( 2.0f * Pi * ( u - 0.06f ) ) );
    r.m_pelvis = { H, hipY, -0.06f - 0.05f * m_crunch };
    r.m_yaw = over * vAngle * 0.35f + w1 * -0.12f;
    r.m_roll = -0.07f * over;
    r.m_pitch = 0.32f + 0.08f * m_crunch;
    r.m_bend = lean - 0.32f + blend3( 0.45f, 0.30f, 0.22f ) * m_crunch * ( 1.0f - 0.3f * tired );
    r.m_side = 0.10f * over;
    r.m_twist = -r.m_yaw * 0.8f - w1 * 0.22f;
    // The eyes on the track ten metres ahead; the head goes down with each push, more when tired.
    m_nod = approach( m_nod, m_crunch, 10.0f, dt );
    r.m_neck = 0.10f - ( r.m_pitch + r.m_bend * 0.9f ) + ( 0.10f + 0.10f * tired ) * m_nod + 0.15f * tired;

    // The legs. One leg's phase psi (0 .. 2): gliding until glideEnd, pushing out and back until 1.15, off the snow
    // until 1.32, swinging in under the body until 1.9, set down at the V's angle by 2.
    auto leg = [&]( float psi, float sg, FootS &f )
    {
        float       x, z, up = 0.0f, edge = 0.05f, tipUp = 0.0f;
        const float yaw = sg * vAngle;
        if ( psi < glideEnd )
        {
            const float k = psi / glideEnd;
            x = sg * lerpf( 0.11f, out, k );
            z = lerpf( ahead, 0.0f, k );
        }
        else if ( psi < 1.15f )
        {
            const float k = smooth01( ( psi - glideEnd ) / ( 1.15f - glideEnd ) );
            x = sg * lerpf( out, reach, k );
            z = lerpf( 0.0f, -behind, k );
            edge = lerpf( 0.05f, 0.50f, k );
        }
        else if ( psi < 1.32f )
        {
            const float k = smooth01( ( psi - 1.15f ) / 0.17f );
            x = sg * lerpf( reach, reach - 0.08f, k );
            z = lerpf( -behind, -behind + 0.03f, k );
            up = lift * k;
            edge = 0.50f * ( 1.0f - k );
            tipUp = 0.10f * k;
        }
        else if ( psi < 1.9f )
        {
            const float k = smooth01( ( psi - 1.32f ) / 0.58f );
            // In under the body, beside the gliding boot (which sways the other way meanwhile).
            const float inX = swayAt( psi - 1.0f + ( sg > 0.0f ? 0.0f : 0.0f ) ) * 0.0f + H + sg * 0.14f;
            x = lerpf( sg * ( reach - 0.08f ), inX, k );
            z = lerpf( -behind + 0.03f, ahead + 0.04f, k );
            up = lift * ( 1.0f - 0.45f * k );
            tipUp = 0.10f * ( 1.0f - k );
        }
        else
        {
            const float k = smooth01( ( psi - 1.9f ) / 0.1f );
            x = lerpf( H + sg * 0.14f, sg * 0.11f, k );
            z = ahead + 0.04f * ( 1.0f - k );
            up = lift * 0.55f * ( 1.0f - k );
        }
        f.m_at = { x, g * z + AnkleH * std::cos( edge ) + 0.02f * std::sin( edge ) + up, z };
        f.m_ski =
            skiTurn( yaw, -std::atan( g * std::cos( yaw ) ) - tipUp, sg * edge - std::atan( g * std::sin( yaw ) ) );
        f.m_knee = { -sg * 0.15f, 0.0f, 1.0f };
    };
    leg( std::fmod( phi, 2.0f ), 1.0f, r.m_foot[0] );
    leg( std::fmod( phi + 1.0f, 2.0f ), -1.0f, r.m_foot[1] );

    // The poles. A new push plants them: in V2 both with every push, in V1 and on the steep only with the strong
    // (right) ski, not in the tuck; planted, the fist moves along its push as the athlete passes the tip, so the
    // pole keeps its length; let go, it trails, then swings forward to be planted at the next push due.
    const bool fresh = in.m_strokes != m_strokes;
    m_strokes = in.m_strokes;
    const bool  v1 = m_v1 > 0.5f;
    const bool  plants = m_tuck < 0.5f && m_glide < 0.5f && ( !v1 || in.m_side > 0 );
    const float toNext = std::max( 0.0f, in.m_beat - in.m_sinceStroke );
    const float untilPlant = v1 && in.m_side > 0 ? toNext + in.m_beat : toNext;
    float       crunch = 0.0f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        const bool  strong = s == 1;   // the right side leads in V1
        PoleS      &p = m_poles[s];
        HandS      &h = r.m_hand[s];
        // Where the fist plants, pushes to and lets go, by the technique (V1: the strong side high and close in,
        // the other lower and further out; on the steep both lower and shorter; tired: lower and shorter).
        const Vector3 plant2 = { sg * 0.25f + H * 0.6f, 1.32f, 0.72f };
        const Vector3 plant1 =
            strong ? Vector3{ sg * 0.16f + H * 0.5f, 1.36f, 0.64f } : Vector3{ sg * 0.31f + H * 0.5f, 1.18f, 0.46f };
        const Vector3 plantS =
            strong ? Vector3{ sg * 0.18f + H * 0.5f, 1.16f, 0.48f } : Vector3{ sg * 0.30f + H * 0.5f, 1.04f, 0.30f };
        Vector3       plan = plant2 * w2 + plant1 * w1 + plantS * ws + Vector3{ 0.0f, -0.12f * tired, -0.06f * tired };
        const Vector3 relax = { sg * 0.27f + H * 0.5f, 0.98f, 0.22f };
        plan = Vector3Lerp( plan, relax, m_glide ) * size;
        const Vector3 release = Vector3{ sg * 0.24f + H * 0.6f, blend3( 0.82f, 0.86f, 0.86f ),
                                         blend3( -0.26f, -0.16f, -0.16f ) + 0.08f * tired } *
                                size;
        auto          tipFor = [&]( Vector3 fist )
        {
            const float dy = fist.y - g * fist.z;
            const float back = std::sqrt( std::max( 0.0f, PoleLen * PoleLen - dy * dy - 0.0064f ) );
            const float z = fist.z - back;
            return Vector3{ fist.x + sg * 0.08f, g * z, z };
        };
        if ( fresh && plants )
        {
            // In it goes: the fist where it is, the tip on the snow below and behind it.
            p.m_planted = true;
            p.m_plant = Vector3Length( p.m_fist ) > 0.1f ? p.m_fist : plan;
            p.m_tip = tipFor( p.m_plant );
            p.m_k = 0.0f;
        }
        if ( p.m_planted && ( m_tuck > 0.5f || m_glide > 0.7f ) )
        {
            p.m_planted = false;
            p.m_from = p.m_fist;
            p.m_fromDir = p.m_dir;
            p.m_free = 0.0f;
            p.m_swing = 0.0f;
        }
        Vector3 fist, dir;
        if ( p.m_planted )
        {
            // The athlete passes the tip (and turns about it in a bend); the fist goes along its push as far as the
            // pole's length asks; at the push's end the pole leaves the snow.
            p.m_tip.z -= v * dt;
            const float turn = -m_turn * dt;
            p.m_tip = { p.m_tip.x * std::cos( turn ) + p.m_tip.z * std::sin( turn ), 0.0f,
                        -p.m_tip.x * std::sin( turn ) + p.m_tip.z * std::cos( turn ) };
            p.m_tip.y = g * p.m_tip.z;
            // (Down before the body first, then back past the hip: through the shoulder's height the arm would have to
            // fold up and the elbow would flip over.)
            const Vector3 mid = { lerpf( p.m_plant.x, release.x, 0.5f ), release.y - 0.17f * size,
                                  lerpf( p.m_plant.z, release.z, 0.4f ) };
            auto          gap = [&]( float k )
            { return Vector3Distance( bezier( p.m_plant, mid, release, k ), p.m_tip ) - PoleLen; };
            float k = std::min( 1.0f, p.m_k + dt / 1.2f );
            if ( gap( 1.0f ) > 0.0f )
                k = 1.0f;
            else if ( gap( k ) > 0.0f )
            {
                float lo = k, hi = 1.0f;
                for ( int i = 0; i < 12; ++i )
                {
                    const float m = 0.5f * ( lo + hi );
                    ( gap( m ) > 0.0f ? lo : hi ) = m;
                }
                k = hi;
            }
            p.m_k = k;
            fist = bezier( p.m_plant, mid, release, k );
            dir = norm( p.m_tip - fist );
            crunch = std::max( crunch, smooth01( k * 1.2f ) );
            if ( k >= 1.0f )
            {
                p.m_planted = false;
                p.m_from = fist;
                p.m_fromDir = dir;
                p.m_free = 0.0f;
                p.m_swing = 0.0f;
            }
        }
        else
        {
            // Let go: the arm follows through behind for a moment, then swings forward to the plant due; the pole
            // trails, then comes round, its tip just over the snow.
            p.m_free += dt;
            const Vector3 trail = norm( { sg * 0.06f, -0.50f, -0.86f } );
            const Vector3 follow = p.m_from + Vector3{ 0.0f, 0.12f, -0.14f } * ( 1.0f - 0.5f * tired );
            if ( p.m_free < 0.12f )
            {
                const float k = smooth01( p.m_free / 0.12f );
                fist = Vector3Lerp( p.m_from, follow, k );
                dir = norm( Vector3Lerp( p.m_fromDir, trail, k ) );
                crunch = std::max( crunch, 1.0f );
            }
            else
            {
                // Forward in time for the plant, a little early rather than late.
                const float rem = std::max( untilPlant * 0.8f - 0.03f, 0.02f );
                p.m_swing += ( 1.0f - p.m_swing ) * std::min( 1.0f, dt / rem );
                const float   k = glideEase( p.m_swing );
                const Vector3 low = Vector3{ sg * 0.25f + H * 0.5f, 0.42f, 0.14f } * size;   // the arm swings long, past the hip
                fist = bezier( follow, low, plan, k );
                const Vector3 plantDir = norm( tipFor( plan ) - plan );
                dir = norm(
                    Vector3Lerp( trail, Vector3Lerp( plantDir, norm( { sg * 0.08f, -0.62f, -0.78f } ), m_glide ), k ) );
                crunch = std::max( crunch, 1.0f - smooth01( p.m_swing * 1.6f ) );
            }
            // The tip stays over the snow.
            const float tipY = fist.y + dir.y * PoleLen, snow = g * ( fist.z + dir.z * PoleLen ) + 0.04f;
            if ( tipY < snow )
            {
                const float want = clampf( ( snow - fist.y ) / PoleLen, -1.0f, 0.0f );
                const float flat = std::sqrt( std::max( 0.0f, 1.0f - want * want ) );
                const float l = std::sqrt( dir.x * dir.x + dir.z * dir.z );
                if ( l > 1e-4f ) dir = { dir.x / l * flat, want, dir.z / l * flat };
            }
        }
        p.m_dir = dir;
        h.m_at = fist;
        h.m_thumb = dir * -1.0f;
        h.m_elbow = { sg * 0.35f, -0.5f, -0.8f };
        h.m_grip = p.m_planted ? 0.9f : 0.7f;
    }
    m_crunch = approach( m_crunch, crunch * ( 1.0f - m_glide ), 14.0f, dt );

    // Double poling where it runs fast and a little downhill: the skis parallel at hip width, no leg push; tall at the
    // plant (the hips forward, the hands high), then the whole body falls onto the poles: the trunk goes down nearly
    // level, the knees give a little, the arms drive past the hips; up again while the arms swing forward.
    if ( m_dp > 0.01f )
    {
        RigS        dp = r;
        const float c = m_crunch;
        dp.m_pelvis = { 0.0f, b.m_hip - 0.05f - 0.13f * c, -0.03f - 0.12f * c };
        dp.m_yaw = dp.m_roll = dp.m_side = dp.m_twist = 0.0f;
        dp.m_pitch = 0.20f + 0.42f * c;
        dp.m_bend = 0.10f + 0.62f * c * ( 1.0f - 0.25f * tired );
        dp.m_neck = 0.10f - ( dp.m_pitch + dp.m_bend * 0.9f ) + 0.30f * c;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            const float z = 0.04f - 0.03f * c;
            dp.m_foot[s].m_at = { sg * 0.11f, g * z + AnkleH, z };
            dp.m_foot[s].m_ski = skiTurn( sg * 0.015f, -std::atan( g ), 0.0f );
            dp.m_foot[s].m_knee = { -sg * 0.08f, 0.0f, 1.0f };
        }
        r = mix( r, dp, m_dp );
    }

    // Gliding without pushing: both skis under the body, parallel, the knees soft, upright, the arms relaxed.
    if ( m_glide > 0.01f )
    {
        RigS gl = r;
        gl.m_pelvis = { 0.0f, b.m_hip - 0.10f, -0.05f };
        gl.m_yaw = gl.m_roll = gl.m_side = gl.m_twist = 0.0f;
        gl.m_pitch = 0.22f;
        gl.m_bend = 0.20f;
        gl.m_neck = 0.25f - 0.40f;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            gl.m_foot[s].m_at = { sg * 0.11f, g * 0.02f + AnkleH, 0.02f };
            gl.m_foot[s].m_ski = skiTurn( sg * 0.02f, -std::atan( g ), 0.0f );
            gl.m_foot[s].m_knee = { -sg * 0.1f, 0.0f, 1.0f };
        }
        r = mix( r, gl, m_glide );
    }

    // The tuck: the skis parallel at hip width, the knees deep, the back flat, the head up, the fists before the
    // knees, the poles under the arms pointing back. In a bend the skis step round it: the inner one lifted and
    // opened into the bend, set down, the outer one brought beside it.
    const float turnW = window( std::fabs( m_turn ), 0.12f, 0.40f );
    if ( m_tuck > 0.01f )
    {
        RigS tk = r;
        tk.m_pelvis = { 0.0f, b.m_hip - 0.40f + 0.06f * turnW, -0.24f };
        tk.m_yaw = tk.m_roll = tk.m_side = tk.m_twist = 0.0f;
        tk.m_pitch = 0.62f;
        tk.m_bend = 0.62f;
        tk.m_neck = 0.20f - ( tk.m_pitch + tk.m_bend * 0.9f );
        m_stepClock += dt * 2.3f * turnW;
        const float ph = m_stepClock - std::floor( m_stepClock );
        const float dirn = m_turn > 0.0f ? 1.0f : -1.0f;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            const bool  inner = sg * dirn > 0.0f;
            const float stepUp = inner ? bump( ph, 0.0f, 0.5f ) : bump( ph, 0.5f, 1.0f );
            const float open = inner ? 0.30f * bump( ph, 0.0f, 0.62f ) + 0.08f : 0.10f * bump( ph, 0.5f, 1.0f );
            const float yaw = sg * 0.01f + dirn * open * turnW;
            tk.m_foot[s].m_at = { sg * 0.11f + ( inner ? dirn * 0.06f * stepUp * turnW : 0.0f ),
                                  g * 0.04f + AnkleH + 0.07f * stepUp * turnW, 0.04f };
            tk.m_foot[s].m_ski = skiTurn( yaw, -std::atan( g ), 0.0f );
            tk.m_foot[s].m_knee = { -sg * 0.05f, 0.1f, 1.0f };
            HandS &h = tk.m_hand[s];
            h.m_at = { sg * 0.13f, b.m_hip - 0.32f, 0.44f };
            h.m_thumb = norm( { -sg * 0.03f, -0.12f, 1.0f } );
            h.m_fingers = { 0.0f, 0.0f, 0.0f };
            h.m_elbow = { sg * 0.5f, -0.6f, -0.2f };
            h.m_grip = 0.9f;
        }
        r = mix( r, tk, m_tuck );
        if ( m_tuck > 0.5f )
            for ( PoleS &p : m_poles ) p.m_swing = 0.0f;
    }
    if ( turnW > 0.0f && m_tuck < 0.99f )
    {
        // Skating through a bend: the V turned into it, the inner ski stepped further round each time it is set
        // down (the step turn), the outer one pushing.
        const float dirn = m_turn > 0.0f ? 1.0f : -1.0f;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            const float step = sg * dirn > 0.0f ? 0.16f : 0.0f;
            r.m_foot[s].m_ski = QuaternionMultiply(
                axisAngle( Up, dirn * ( 0.12f + step ) * turnW * ( 1.0f - m_tuck ) ), r.m_foot[s].m_ski );
        }
    }

    // The lunge at the line: one boot thrown forward, the other back, the body low, the arms back.
    if ( in.m_toLine < 6.0f )
    {
        const float lw = window( 1.0f - in.m_toLine / std::max( 0.6f, v * 0.45f ), 0.0f, 1.0f );
        if ( lw > 0.0f ) r = mix( r, lunge( in ), lw );
    }

    // The rifle stays on the back.
    r.m_rifleBack = 1.0f;
    r.m_poles = 1.0f;
    if ( arriving && in.m_toStop < 1.5f ) r = mix( r, stand( in, 0.0f ), window( 1.5f - in.m_toStop, 0.0f, 1.2f ) );
    return r;
}

Biathlete::RigS Biathlete::lunge( const BiathleteInS &in ) const
{
    const BodyS &b = m_measured[m_body];
    const float  g = in.m_grade;
    const float  front = in.m_side > 0 ? -1.0f : 1.0f;   // the gliding ski goes ahead
    RigS         r;
    r.m_pelvis = { 0.0f, b.m_hip - 0.30f, -0.02f };
    r.m_pitch = 0.10f;
    r.m_bend = 0.35f;
    r.m_neck = 0.20f - 0.45f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        const bool  ahead = sg == front;
        const float z = ahead ? 0.68f : -0.66f;
        r.m_foot[s].m_at = { sg * 0.10f, g * z + AnkleH + ( ahead ? 0.0f : 0.06f ), z };
        r.m_foot[s].m_ski = skiTurn( sg * 0.02f, -std::atan( g ), 0.0f );
        r.m_foot[s].m_heel = ahead ? 0.0f : 0.45f;
        r.m_foot[s].m_knee = { 0.0f, ahead ? 0.2f : -0.6f, 1.0f };
        HandS &h = r.m_hand[s];
        h.m_at = { sg * 0.30f, b.m_hip - 0.12f, -0.40f };
        h.m_thumb = norm( { 0.0f, 0.55f, 0.83f } );
        h.m_elbow = { sg * 0.3f, 0.2f, -1.0f };
        h.m_grip = 0.7f;
    }
    return r;
}

Biathlete::RigS Biathlete::kneel( const BiathleteInS &in, float sitBack ) const
{
    // On both knees on the skis, the toes at the bindings, the heels up; sitBack lowers the hips towards the heels.
    const BodyS &b = m_measured[m_body];
    (void)in;
    RigS r;
    r.m_pelvis = { 0.0f, lerpf( 0.53f, 0.36f, sitBack ) * b.m_hip / 0.95f, lerpf( 0.06f, -0.12f, sitBack ) };
    r.m_pitch = lerpf( 0.05f, 0.25f, sitBack );
    r.m_bend = 0.15f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        r.m_foot[s].m_at = { sg * 0.13f, 0.13f, -0.38f };
        r.m_foot[s].m_ski = skiTurn( sg * 0.05f, 0.0f, 0.0f );
        r.m_foot[s].m_toes = { 0.0f, -0.85f, -0.45f };
        r.m_foot[s].m_knee = { 0.0f, -0.4f, 1.0f };
    }
    return r;
}

Biathlete::RigS Biathlete::aimProne( const BiathleteInS &in ) const
{
    // Lying on the mat at a slant to the line of fire, the legs spread (the right one out to the side), the chest up
    // on the elbows, the head lifted to the sights, the cheek on the stock; the left fist under the fore-end, the
    // sling from the left arm, the right fist on the grip.
    const BodyS &b = m_measured[m_body];
    (void)in;
    RigS r;
    r.m_pelvis = { 0.05f, 0.14f, -0.60f };
    r.m_yaw = 0.16f;
    r.m_pitch = Pi * 0.5f - 0.04f;
    r.m_roll = 0.08f;
    r.m_bend = -0.52f;
    r.m_side = 0.05f;
    r.m_twist = -0.08f;
    r.m_neck = -1.05f;
    r.m_headYaw = -0.16f;
    r.m_headRoll = 0.22f;
    const float legs[2][3] = { { 0.02f, 0.10f, -1.48f }, { -0.50f, 0.10f, -1.34f } };
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        r.m_foot[s].m_at = { legs[s][0], legs[s][1], legs[s][2] };
        r.m_foot[s].m_toes = norm( { sg * 0.15f, -0.75f, -0.65f } );
        r.m_foot[s].m_ski = skiTurn( Pi + sg * 0.30f, 0.0f, 0.0f );
        r.m_foot[s].m_knee = { -sg * 0.3f, -1.0f, 0.0f };
    }
    r.m_hand[0].m_rifle = RIFLE_FORE;
    r.m_hand[0].m_hold = 1.0f;
    r.m_hand[0].m_elbow = { 0.15f, -1.0f, 0.0f };
    r.m_hand[0].m_grip = 0.6f;
    r.m_hand[1].m_rifle = RIFLE_GRIP;
    r.m_hand[1].m_hold = 1.0f;
    r.m_hand[1].m_elbow = { -1.0f, -0.8f, 0.0f };
    r.m_hand[1].m_grip = 0.8f;
    r.m_rifleBack = 0.0f;
    r.m_rifleAim = 1.0f;
    r.m_rifleAt = { -0.08f, 0.28f, 0.02f };
    r.m_rifleRot = frameTo( Fwd, Up, norm( { 0.05f, 0.10f, 1.0f } ), Up );
    r.m_sling = 1.0f;
    r.m_poles = 0.0f;
    (void)b;
    return r;
}

Biathlete::RigS Biathlete::aimStanding( const BiathleteInS &in ) const
{
    // Side on to the targets, the left shoulder towards them, the feet apart along the line of fire, the hips
    // pushed towards the targets and the trunk leaning back away from them, so the left elbow rests on the hip under
    // the rifle; the head turned to the sights, the cheek down on the stock, the right elbow out.
    const BodyS     &b = m_measured[m_body];
    RigS             r;
    const float      yaw = -1.32f;
    const Quaternion body = axisAngle( Up, yaw );
    r.m_pelvis = rot( body, { 0.085f, 0.0f, 0.0f } ) + Vector3{ 0.0f, b.m_hip - 0.035f, 0.0f };
    r.m_yaw = yaw;
    r.m_roll = -0.09f;
    r.m_bend = -0.10f;
    r.m_side = -0.27f;
    r.m_twist = 0.20f;
    r.m_neck = 0.12f;
    r.m_headYaw = 1.05f;
    r.m_headRoll = 0.30f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        r.m_foot[s].m_at = rot( body, { sg * 0.20f, 0.0f, 0.02f } ) + Vector3{ 0.0f, AnkleH + in.m_grade * 0.0f, 0.0f };
        r.m_foot[s].m_ski = skiTurn( yaw + sg * 0.04f, 0.0f, 0.0f );
        r.m_foot[s].m_knee = rot( body, { -sg * 0.1f, 0.0f, 1.0f } );
    }
    r.m_hand[0].m_rifle = RIFLE_MAG;
    r.m_hand[0].m_hold = 1.0f;
    r.m_hand[0].m_elbow = { 0.0f, -1.0f, -0.2f };
    r.m_hand[0].m_grip = 0.9f;
    r.m_hand[1].m_rifle = RIFLE_GRIP;
    r.m_hand[1].m_hold = 1.0f;
    r.m_hand[1].m_elbow = { -0.4f, 0.4f, -1.0f };
    r.m_hand[1].m_grip = 0.8f;
    r.m_rifleBack = 0.0f;
    r.m_rifleAim = 1.0f;
    // Where the rifle comes from on its way up (a blend towards the aim passes through here, not the feet).
    r.m_rifleAt = { -0.22f, b.m_hip + 0.32f, 0.22f };
    r.m_rifleRot = frameTo( Fwd, Up, norm( { 0.30f, 0.30f, 0.90f } ), Up );
    r.m_poles = 0.0f;
    return r;
}

Biathlete::RigS Biathlete::range( const BiathleteInS &in )
{
    // Getting down (the stage's first seconds), aiming and shooting, getting up (after the fifth shot), as
    // keyframes of the rig blended in time; the poles go down onto the snow on the left and are taken up again.
    const BodyS &b = m_measured[m_body];
    const bool   prone = in.m_act == BiathleteActE::PRONE;
    const float  T = std::max( in.m_ready, 0.01f );
    const float  t = in.m_actTime;
    const RigS   aim = prone ? aimProne( in ) : aimStanding( in );

    // The keyframes, in order from standing with the poles to the aim.
    const float size = b.m_hip / 0.949f;
    RigS        k0 = stand( in, 0.0f );
    for ( PoleS &p : m_poles ) p.m_planted = false;
    // The poles off; the left hand opens the harness at the chest while the right one reaches up over the right
    // shoulder to the barrel, the shoulders turning a little to the left with it.
    RigS k1 = k0;
    k1.m_poles = 0.0f;
    k1.m_hand[1].m_rifle = RIFLE_BARREL;
    k1.m_hand[1].m_hold = 1.0f;
    k1.m_hand[1].m_elbow = { -0.6f, 0.2f, -0.6f };
    k1.m_hand[0].m_at = { -0.05f * size, b.m_hip + 0.36f * size, 0.17f * size };
    k1.m_hand[0].m_elbow = { 1.0f, -0.5f, -0.1f };
    k1.m_hand[0].m_thumb = { 0.0f, 0.0f, 0.0f };
    k1.m_hand[0].m_grip = 0.5f;
    k1.m_twist = 0.12f;
    k1.m_side = 0.05f;
    k1.m_neck = 0.10f;
    // The rifle swung off over the right shoulder: upright beside the right side, the butt behind the hip (so it
    // passes behind the body and not through it), the left arm slipping out of its strap and coming forward to it.
    RigS k1b = k0;
    k1b.m_poles = 0.0f;
    k1b.m_rifleBack = 0.0f;
    k1b.m_rifleAt = { -0.30f * size, b.m_hip - 0.02f, -0.10f * size };
    k1b.m_rifleRot = frameTo( Fwd, Up, norm( { 0.12f, 0.90f, 0.40f } ), { -1.0f, 0.0f, 0.2f } );
    k1b.m_hand[1].m_rifle = RIFLE_BARREL;
    k1b.m_hand[1].m_hold = 1.0f;
    k1b.m_hand[1].m_elbow = { -0.8f, -0.4f, -0.3f };
    k1b.m_hand[0].m_at = { 0.04f * size, b.m_hip + 0.12f * size, 0.30f * size };
    k1b.m_hand[0].m_elbow = { 0.8f, -0.6f, -0.2f };
    k1b.m_hand[0].m_thumb = { 0.0f, 0.0f, 0.0f };
    k1b.m_hand[0].m_grip = 0.4f;
    k1b.m_twist = -0.10f;
    k1b.m_neck = 0.15f;
    // The rifle round to the front, both hands on it.
    RigS k2 = k0;
    k2.m_poles = 0.0f;
    k2.m_rifleBack = 0.0f;
    k2.m_rifleAt = { -0.20f, b.m_hip + 0.10f, 0.12f };
    k2.m_rifleRot = frameTo( Fwd, Up, norm( { 0.55f, 0.25f, 0.80f } ), Up );
    k2.m_hand[0].m_rifle = RIFLE_FORE;
    k2.m_hand[0].m_hold = 1.0f;
    k2.m_hand[1].m_rifle = RIFLE_GRIP;
    k2.m_hand[1].m_hold = 1.0f;
    k2.m_hand[0].m_elbow = { 0.6f, -0.8f, 0.0f };
    k2.m_hand[1].m_elbow = { -0.6f, -0.8f, -0.2f };
    for ( RigS *k : { &k1, &k1b, &k2 } )
    {
        k->m_poleLie[0] = { 0.78f, 0.015f, 0.70f };
        k->m_poleLie[1] = { 0.90f, 0.015f, 0.62f };
    }
    // Putting it back on: the rifle on the back again, the right hand letting go above the right shoulder, the left
    // arm reaching back into its strap behind the left hip.
    RigS back = k1;
    back.m_hand[1].m_rifle = -1;
    back.m_hand[1].m_hold = 0.0f;
    back.m_rifleBack = 1.0f;
    back.m_hand[1].m_at = { -0.30f, b.m_hip + 0.40f, -0.05f };
    back.m_hand[0].m_at = { 0.25f * size, b.m_hip - 0.02f, -0.15f * size };
    back.m_hand[0].m_elbow = { 1.0f, 0.0f, 0.4f };
    back.m_twist = 0.15f;
    back.m_side = -0.06f;
    // Bent down to the poles on the snow, then up with them.
    RigS pick = k0;
    pick.m_pelvis.y -= 0.30f;
    pick.m_pitch = 0.45f;
    pick.m_bend = 0.65f;
    pick.m_hand[0].m_at = k1.m_poleLie[0] + Vector3{ 0.0f, 0.0f, -0.05f };
    pick.m_hand[1].m_at = k1.m_poleLie[1] + Vector3{ -0.02f, 0.0f, -0.12f };
    pick.m_poles = 0.0f;
    pick.m_poleLie[0] = k1.m_poleLie[0];
    pick.m_poleLie[1] = k1.m_poleLie[1];
    for ( HandS &h : pick.m_hand ) h.m_thumb = { 0.0f, 0.0f, 1.0f };
    const RigS end = k0;
    RigS       r;
    if ( prone )
    {
        // Down on the knees, the rifle in the right hand, the left hand forward to the mat.
        RigS k3 = kneel( in, 0.0f );
        k3.m_poles = 0.0f;
        k3.m_rifleBack = 0.0f;
        k3.m_rifleAt = { -0.16f, 0.62f, 0.10f };
        k3.m_rifleRot = frameTo( Fwd, Up, norm( { 0.15f, 0.10f, 1.0f } ), Up );
        k3.m_hand[1].m_rifle = RIFLE_GRIP;
        k3.m_hand[1].m_hold = 1.0f;
        k3.m_hand[1].m_elbow = { -0.6f, -0.8f, -0.2f };
        k3.m_hand[0].m_at = { 0.16f, 0.30f, 0.55f };
        k3.m_hand[0].m_elbow = { 0.6f, -0.5f, -0.4f };
        k3.m_hand[0].m_grip = 0.2f;
        k3.m_bend = 0.55f;
        k3.m_neck = -0.30f;
        // Lying down: the body forward onto the left forearm, the rifle going forward.
        RigS k4 = mix( k3, aim, 0.6f );
        k4.m_rifleAim = 0.0f;
        k4.m_rifleAt = { -0.10f, 0.22f, -0.10f };
        k4.m_rifleRot = frameTo( Fwd, Up, norm( { 0.05f, 0.05f, 1.0f } ), Up );
        k4.m_hand[0].m_rifle = -1;
        k4.m_hand[0].m_hold = 0.0f;
        k4.m_hand[0].m_at = { 0.14f, 0.12f, 0.40f };
        k4.m_sling = 0.0f;
        // On the elbows, the fore-end laid on the left fist: the right hand lets go of the grip and pulls the sling's
        // cuff up the left upper arm; the head still up, looking at the targets.
        RigS k5 = mix( k4, aim, 0.75f );
        k5.m_rifleAim = 0.0f;
        k5.m_rifleAt = { -0.07f, 0.27f, -0.02f };
        k5.m_rifleRot = frameTo( Fwd, Up, norm( { 0.05f, 0.10f, 1.0f } ), Up );
        k5.m_hand[0] = aim.m_hand[0];
        k5.m_hand[1].m_rifle = -1;
        k5.m_hand[1].m_hold = 0.0f;
        k5.m_hand[1].m_cuff = 1.0f;
        k5.m_hand[1].m_elbow = { -1.0f, -0.6f, -0.3f };
        k5.m_hand[1].m_grip = 0.7f;
        k5.m_sling = 0.85f;
        k5.m_neck = aim.m_neck + 0.15f;
        for ( RigS *k : { &k3, &k4, &k5 } )
        {
            k->m_poleLie[0] = k1.m_poleLie[0];
            k->m_poleLie[1] = k1.m_poleLie[1];
        }
        const RigS *keys[8] = { &k0, &k1, &k1b, &k2, &k3, &k4, &k5, &aim };
        const float at[8] = { 0.0f, 0.25f, 0.45f, 0.65f, 1.05f, 1.48f, 1.90f, 2.30f };
        r = keyframes( keys, at, 8, t * 2.6f / T );
        if ( in.m_upAt >= 0.0f )
        {
            // Up again: the cuff off the arm, onto the knees, the rifle round over the right shoulder onto the back,
            // the left arm into its strap; the poles taken up from the snow at the end.
            const float u = ( t - in.m_upAt ) * 1.6f / std::max( in.m_upTime, 0.01f );
            RigS        k5u = k5;
            k5u.m_hand[0].m_rifle = -1;
            k5u.m_hand[0].m_hold = 0.0f;
            k5u.m_hand[0].m_at = { 0.14f, 0.10f, 0.42f };
            k5u.m_rifleAt = k4.m_rifleAt;
            k5u.m_rifleRot = k4.m_rifleRot;
            k5u.m_hand[1].m_cuff = 0.0f;
            k5u.m_hand[1].m_rifle = RIFLE_GRIP;
            k5u.m_hand[1].m_hold = 1.0f;
            k5u.m_hand[1].m_elbow = k3.m_hand[1].m_elbow;
            k5u.m_sling = 0.0f;
            RigS cuffOff = k5;
            cuffOff.m_hand[1].m_cuff = 1.0f;
            cuffOff.m_sling = 0.6f;
            const RigS *ups[8] = { &aim, &cuffOff, &k5u, &k3, &k1b, &back, &pick, &end };
            const float upAt[8] = { 0.0f, 0.18f, 0.36f, 0.62f, 0.92f, 1.10f, 1.34f, 1.60f };
            r = keyframes( ups, upAt, 8, u );
            if ( u > 1.34f ) r.m_poles = window( u, 1.34f, 1.48f );
        }
    }
    else
    {
        // Standing: the feet stepping round to stand side on while the rifle comes round; up to the shoulder.
        RigS k3 = mix( k2, aim, 0.65f );
        k3.m_rifleAim = 0.4f;
        k3.m_neck = 0.0f;
        k3.m_headRoll = 0.0f;
        const RigS *keys[6] = { &k0, &k1, &k1b, &k2, &k3, &aim };
        const float at[6] = { 0.0f, 0.22f, 0.40f, 0.62f, 1.05f, 1.45f };
        const float tt = t * 1.6f / T;
        r = keyframes( keys, at, 6, tt );
        // The steps: each foot lifted in turn while the body turns.
        for ( int s = 0; s < 2; ++s ) r.m_foot[s].m_at.y += 0.06f * bump( tt, 0.55f + 0.2f * s, 0.95f + 0.2f * s );
        if ( in.m_upAt >= 0.0f )
        {
            const float u = ( t - in.m_upAt ) * 1.6f / std::max( in.m_upTime, 0.01f );
            const RigS *ups[6] = { &aim, &k2, &k1b, &back, &pick, &end };
            const float upAt[6] = { 0.0f, 0.38f, 0.62f, 0.85f, 1.25f, 1.60f };
            r = keyframes( ups, upAt, 6, u );
            if ( u > 1.25f ) r.m_poles = window( u, 1.25f, 1.42f );
            for ( int s = 0; s < 2; ++s ) r.m_foot[s].m_at.y += 0.06f * bump( u, 0.05f + 0.2f * s, 0.40f + 0.2f * s );
        }
    }

    // Aiming: the rifle sways a little with the pulse; each shot kicks it; between shots the right hand works the
    // bolt (back and forward) and goes back to the grip.
    const float aiming = window( t * 2.6f / T, prone ? 2.0f : 1.2f, prone ? 2.3f : 1.45f ) *
                         ( in.m_upAt >= 0.0f ? 1.0f - window( t - in.m_upAt, 0.0f, 0.25f ) : 1.0f );
    r.m_sway = { in.m_sway.x * 0.0007f * aiming, in.m_sway.y * 0.0007f * aiming };
    if ( in.m_sinceShot >= 0.0f )
    {
        const float s = in.m_sinceShot;
        r.m_kick = ( s < 0.03f ? s / 0.03f : std::exp( -( s - 0.03f ) / 0.07f ) ) * aiming;
        if ( in.m_shots < 5 && in.m_upAt < 0.0f )
        {
            const float bolt = window( s, 0.10f, 0.20f ) * ( 1.0f - window( s, 0.36f, 0.48f ) );
            if ( bolt > 0.0f )
            {
                r.m_hand[1].m_rifle = RIFLE_GRIP;
                r.m_hand[1].m_rifleB = RIFLE_BOLT;
                r.m_hand[1].m_toB = bolt;
                r.m_hand[1].m_hold = 1.0f;
                // The handle drawn back and pushed home.
                r.m_hand[1].m_at = r.m_hand[1].m_at;
            }
        }
    }
    m_muzzle = in.m_sinceShot >= 0.0f && in.m_sinceShot < 0.08f ? in.m_sinceShot : -1.0f;
    r.m_neck += 0.04f * r.m_kick;
    // The kick goes through the shoulder into the body: the trunk rocks back a little, the shoulders jolt.
    r.m_bend -= ( prone ? 0.02f : 0.05f ) * r.m_kick;
    r.m_shrug += 0.03f * r.m_kick;
    return r;
}

Biathlete::RigS Biathlete::keyframes( const RigS *const *keys, const float *at, int n, float t )
{
    if ( t <= at[0] ) return *keys[0];
    for ( int i = 0; i + 1 < n; ++i )
        if ( t < at[i + 1] ) return mix( *keys[i], *keys[i + 1], glideEase( ( t - at[i] ) / ( at[i + 1] - at[i] ) ) );
    return *keys[n - 1];
}

Biathlete::RigS Biathlete::finish( const BiathleteInS &in )
{
    // Over the line: the lunge held a moment, up again gliding out, down on the knees, sitting back, onto the back,
    // the chest heaving.
    const BodyS &b = m_measured[m_body];
    // (A good race's feelings are shown while he glides out: the glide is held for them.)
    float t = in.m_actTime;
    if ( in.m_feel >= 0 && in.m_feelLen > 0.0f && t > 0.9f ) t = t < 0.9f + in.m_feelLen ? 0.9f : t - in.m_feelLen;
    const RigS   lg = lunge( in );
    RigS         glide = stand( in, 0.0f );
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        glide.m_hand[s].m_at = { sg * 0.30f, b.m_hip - 0.02f, 0.05f };
        glide.m_hand[s].m_thumb = norm( { 0.0f, 0.55f, 0.83f } );
        glide.m_hand[s].m_grip = 0.5f;
        m_poles[s].m_planted = false;
    }
    glide.m_bend = 0.35f;
    glide.m_neck = 0.30f;
    RigS knees = kneel( in, 0.0f );
    knees.m_bend = 0.70f;
    knees.m_neck = 0.45f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        knees.m_hand[s].m_at = { sg * 0.16f, 0.42f, 0.30f };
        knees.m_hand[s].m_thumb = { 0.0f, 0.0f, 0.0f };
        knees.m_hand[s].m_grip = 0.3f;
        knees.m_hand[s].m_elbow = { sg * 0.5f, -0.2f, -0.8f };
        knees.m_poleLie[s] = { sg * 0.75f, 0.015f, -0.10f };
    }
    knees.m_poles = 0.0f;
    // Still on the knees, the rifle off over the right shoulder and down on the snow beside him.
    RigS off = knees;
    off.m_hand[1].m_rifle = RIFLE_BARREL;
    off.m_hand[1].m_hold = 1.0f;
    off.m_hand[1].m_elbow = { -0.6f, 0.2f, -0.6f };
    RigS down = knees;
    down.m_rifleBack = 0.0f;
    down.m_rifleAt = { -0.62f, 0.045f, -0.55f };
    down.m_rifleRot = QuaternionMultiply( axisAngle( Up, 0.15f ), axisAngle( Fwd, -Pi * 0.5f ) );
    down.m_hand[1].m_rifle = RIFLE_BARREL;
    down.m_hand[1].m_hold = 1.0f;
    down.m_bend = 0.95f;
    down.m_side = -0.25f;
    RigS sit = knees;
    sit.m_rifleBack = 0.0f;
    sit.m_rifleAt = down.m_rifleAt;
    sit.m_rifleRot = down.m_rifleRot;
    sit.m_pelvis = { 0.0f, 0.20f, -0.30f };
    sit.m_pitch = -0.55f;
    sit.m_bend = 0.25f;
    sit.m_neck = 0.20f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        sit.m_foot[s].m_at = { sg * 0.16f, AnkleH, 0.38f };
        sit.m_foot[s].m_toes = { 0.0f, 0.0f, 0.0f };
        sit.m_foot[s].m_ski = skiTurn( sg * 0.10f, 0.0f, 0.0f );
        sit.m_foot[s].m_knee = { sg * 0.2f, 1.0f, 0.3f };
        sit.m_hand[s].m_at = { sg * 0.30f, 0.06f, -0.62f };
        sit.m_hand[s].m_elbow = { sg * 0.4f, 0.2f, -1.0f };
    }
    RigS lie = sit;
    lie.m_pelvis = { 0.0f, 0.13f, -0.36f };
    lie.m_pitch = -Pi * 0.5f + 0.06f;
    lie.m_bend = 0.05f;
    lie.m_neck = 0.35f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        lie.m_foot[s].m_at = { sg * 0.20f, AnkleH, 0.32f };
        lie.m_hand[s].m_at = { sg * 0.80f, 0.06f, -0.85f };
        lie.m_hand[s].m_elbow = { sg * 0.2f, 1.0f, 0.2f };
        lie.m_hand[s].m_grip = 0.15f;
    }
    const RigS *keys[8] = { &lg, &lg, &glide, &knees, &off, &down, &sit, &lie };
    const float at[8] = { 0.0f, 0.30f, 0.90f, 2.10f, 2.70f, 3.30f, 4.10f, 5.00f };
    RigS        r = keyframes( keys, at, 8, t );
    if ( t > 1.5f && t < 2.1f ) r.m_poles = 1.0f - window( t, 1.5f, 1.9f );
    // The chest heaves.
    r.m_breath += 0.6f * window( t, 2.0f, 3.0f ) * ( 0.5f + 0.5f * std::sin( m_breathPhase ) );
    return r;
}

// ----------------------------------------------------------------------------------------------------------------
// The frame
// ----------------------------------------------------------------------------------------------------------------

void Biathlete::update( const Figure &figure, const BiathleteInS &in, float dt )
{
    if ( !figure.ready() ) return;
    m_body = std::clamp( in.m_body, 0, 1 );
    const SkinModel &m = figure.body( m_body );
    if ( !m_measured[m_body].m_ready ) measure( m, figure, m_body );
    if ( !m_measured[m_body].m_ready ) return;
    m_clock += dt;

    // The breath: quicker and deeper with the pulse (a quarter of a breath a second at rest, one at the limit).
    // Held for the shot it stops (and goes on from there).
    const float rate = clampf( ( in.m_pulse - 50.0f ) / 120.0f, 0.22f, 1.05f );
    m_held = approach( m_held, in.m_holding ? 1.0f : 0.0f, 5.0f, dt );
    m_breathPhase = std::fmod( m_breathPhase + 2.0f * Pi * rate * dt * ( 1.0f - m_held ), 2.0f * Pi );
    m_breathDepth = approach( m_breathDepth, clampf( 0.25f + ( in.m_pulse - 90.0f ) / 95.0f, 0.2f, 1.0f ), 1.0f, dt );

    // What he does; a new act is blended in from the last pose.
    if ( in.m_act != m_lastAct )
    {
        m_from = m_last;
        m_fromTime = 0.0f;
        m_lastAct = in.m_act;
    }
    m_fromTime += dt;
    RigS r;
    switch ( in.m_act )
    {
    case BiathleteActE::START: r = stand( in, 1.0f ); break;
    case BiathleteActE::SKATE:
    case BiathleteActE::ARRIVE: r = skate( in, dt ); break;
    case BiathleteActE::PRONE:
    case BiathleteActE::STANDING: r = range( in ); break;
    case BiathleteActE::FINISH: r = finish( in ); break;
    }
    const bool atRange = in.m_act == BiathleteActE::PRONE || in.m_act == BiathleteActE::STANDING;
    if ( !atRange ) m_muzzle = -1.0f;
    // At the range, still, the breath shows most: the chest and the shoulders, the rifle with them.
    breathe( r, atRange ? 1.6f : 1.0f );
    r.m_shrug += 0.05f * clampf( in.m_tired, 0.0f, 1.0f );
    if ( m_snap )
    {
        m_from = r;
        m_fromTime = 1.0f;
        m_smooth = r;
    }
    if ( m_fromTime < 0.4f ) r = mix( m_from, r, smooth01( m_fromTime / 0.4f ) );
    m_last = r;
    // A quick smoothing over the rig takes the jolt out of a push that comes early.
    m_smooth = m_snap ? r : mix( m_smooth, r, 1.0f - std::exp( -dt * 20.0f ) );
    m_snap = false;

    static thread_local std::vector<Transform> a;
    apply( m, m_smooth, a );

    // The feelings after the race (Cheer.h) over the body, the skis, the poles, the rifle on the back and the hat
    // carried with it; faded out again at their end (the finish's own sinking to the knees goes on from there).
    const bool feeling = in.m_feel >= 0 && in.m_feelT >= 0.0f;
    if ( !feeling ) m_cheer.stop();
    if ( feeling )
    {
        const BodyS &b = m_measured[m_body];
        if ( !m_cheer.on() )
            m_cheer.start( static_cast<CheerResultE>( in.m_feel ),
                           static_cast<unsigned>( in.m_pos.x * 3.0f ) + static_cast<unsigned>( in.m_body ) * 5u + 3u, true );
        static thread_local std::vector<Transform> before;
        before = a;
        m_cheer.pose( m, in.m_feelT, a );
        const float w = in.m_feelLen > 0.0f ? 1.0f - smooth01( ( in.m_feelT - ( in.m_feelLen - 0.5f ) ) / 0.5f ) : 1.0f;
        // A thing carried onto the reaction's pose, as far as it is shown.
        auto blend = [w]( const Matrix &from, const Matrix &to )
        {
            if ( w >= 0.999f ) return to;
            const Quaternion qa = QuaternionFromMatrix( from ), qb = QuaternionFromMatrix( to );
            Matrix           r = QuaternionToMatrix( QuaternionSlerp( qa, qb, w ) );
            const float      sa = Vector3Length( { from.m0, from.m1, from.m2 } ),
                        sb = Vector3Length( { to.m0, to.m1, to.m2 } );
            r = MatrixMultiply( MatrixScale( lerpf( sa, sb, w ), lerpf( sa, sb, w ), lerpf( sa, sb, w ) ), r );
            r.m12 = lerpf( from.m12, to.m12, w ), r.m13 = lerpf( from.m13, to.m13, w ), r.m14 = lerpf( from.m14, to.m14, w );
            return r;
        };
        for ( int s = 0; s < 2; ++s )
        {
            m_ski[s] = blend( m_ski[s], m_cheer.carry( m_ski[s], b.m_foot[s] ) );
            m_pole[s] = blend( m_pole[s], m_cheer.carry( m_pole[s], b.m_hand[s] ) );
            const Vector3 f = m_poles[s].m_fist;
            const Matrix  fm = m_cheer.carry( MatrixTranslate( f.x, f.y, f.z ), b.m_hand[s] );
            m_poles[s].m_fist = Vector3Lerp( f, { fm.m12, fm.m13, fm.m14 }, w );
        }
        if ( m_smooth.m_rifleBack > 0.5f ) m_rifle = blend( m_rifle, m_cheer.carry( m_rifle, b.m_spine[2] ) );
        for ( int i = 0; i < m_strapCount; ++i ) m_straps[i] = blend( m_straps[i], m_cheer.carry( m_straps[i], b.m_spine[2] ) );
        m_hat = blend( m_hat, m_cheer.carry( m_hat, b.m_head ) );
        if ( w < 0.999f )
        {
            SkinModel::mix( before, a, w );
            a = before;
        }
    }

    // A fall (Tumble.h): thrown out of the bend, tumbling and sliding, up again; the skis, the poles, the rifle on the
    // back and the hat carried onto its pose (a ski that came off lies where it slid).
    const bool falling = in.m_fallT >= 0.0f && in.m_ground;
    if ( !falling && m_fall.on() ) m_fall.stop();
    if ( falling )
    {
        const BodyS &b = m_measured[m_body];
        if ( !m_fall.on() )
        {
            TumbleStartS ts;
            ts.m_frame = m_world;   // the last frame's: where he was as the skis went
            ts.m_vel = in.m_fallVel;
            ts.m_side = in.m_fallSide;
            ts.m_cause = TumbleCauseE::SIDE;   // the skis gone out of the bend: onto the hip, not head over heels
            ts.m_gear = TumbleGearE::SKIS;
            ts.m_keepSkis = true;
            ts.m_seed = static_cast<unsigned>( std::fabs( in.m_pos.x ) * 7.0f + std::fabs( in.m_pos.z ) * 3.0f ) + 1u;
            ts.m_quick = true;
            ts.m_upBy = in.m_fallUpBy;
            ts.m_spin = 0.5f;
            ts.m_face = { std::sin( in.m_yaw ), 0.0f, std::cos( in.m_yaw ) };   // up facing on along the track
            m_fall.start( ts, in.m_ground, in.m_groundOf );
        }
        m_fall.at( in.m_fallT );
        m_fall.pose( m, a );
        for ( int s = 0; s < 2; ++s )
        {
            m_ski[s] = m_fall.ski( s, m_fall.carry( m_ski[s], b.m_foot[s] ) );
            m_pole[s] = m_fall.carry( m_pole[s], b.m_hand[s] );
            m_poles[s].m_fist = m_fall.carry( m_poles[s].m_fist, b.m_hand[s] );
        }
        m_rifle = m_fall.carry( m_rifle, b.m_spine[2] );
        for ( int i = 0; i < m_strapCount; ++i ) m_straps[i] = m_fall.carry( m_straps[i], b.m_spine[2] );
        m_hat = m_fall.carry( m_hat, b.m_head );
    }

    // Into the world: leaning into the bend (as the speed and the bend ask), turned to the heading. Down, the fall's
    // frame where the race has him (it slides him on along the track).
    const float want = in.m_act == BiathleteActE::SKATE && !falling
                           ? clampf( -std::atan( in.m_v * m_turn / 9.81f ) * 0.85f, -0.42f, 0.42f )
                           : 0.0f;
    m_bank = approach( m_bank, want, 4.0f, dt );
    m_world = falling ? m_fall.frameAt( in.m_pos )
                      : MatrixMultiply( QuaternionToMatrix( axisAngle( Fwd, m_bank ) ),
                                        MatrixMultiply( MatrixRotateY( in.m_yaw ), MatrixTranslate( in.m_pos.x, in.m_pos.y, in.m_pos.z ) ) );

    // The motion layer: a ski lifted in the stride free, the hands kept on the poles and the rifle they hold; at the
    // range only the springs and the contacts (the eye stays at the sights). The skis, the poles, the rifle on the
    // back, the sling and the hat go with their bones.
    {
        const BodyS &b = m_measured[m_body];
        MotionCueS   cue;
        cue.m_world = m_world;
        cue.m_clock = m_clock;
        for ( int s = 0; s < 2; ++s )
        {
            cue.m_feet[s] = 1.0f - smooth01( ( m_smooth.m_foot[s].m_at.y - AnkleH ) / 0.05f );
            // (The fists stay round the poles they hold: the poles hang on the hands' turn, which the sport sets.)
            const HandS &h = m_smooth.m_hand[s];
            const float  rifle = h.m_rifle >= 0 ? clampf( h.m_hold, 0.0f, 1.0f ) : 0.0f;
            cue.m_hands[s] = std::max( rifle, clampf( m_smooth.m_poles, 0.0f, 1.0f ) );
        }
        const bool range = in.m_act == BiathleteActE::PRONE || in.m_act == BiathleteActE::STANDING;
        cue.m_detail = range ? 1 : 2;
        if ( falling ) m_fall.cue( cue, m_world );
        m_motion.apply( m, a, cue );
        if ( m_motion.active() )
        {
            for ( int s = 0; s < 2; ++s )
            {
                m_ski[s] = m_motion.carry( m_ski[s], b.m_foot[s] );
                // A pole in the fist goes with it; one lying on the snow stays there (carried by the hand's turn
                // it would swing up into the air).
                const Matrix held = m_motion.shift( m_pole[s], b.m_hand[s] );
                const float  w = clampf( m_smooth.m_poles, 0.0f, 1.0f );
                m_pole[s].m12 = lerpf( m_pole[s].m12, held.m12, w );
                m_pole[s].m13 = lerpf( m_pole[s].m13, held.m13, w );
                m_pole[s].m14 = lerpf( m_pole[s].m14, held.m14, w );
                m_poles[s].m_fist = m_motion.carry( m_poles[s].m_fist, b.m_hand[s] );
            }
            if ( m_smooth.m_rifleBack > 0.5f ) m_rifle = m_motion.carry( m_rifle, b.m_spine[2] );
            for ( int i = 0; i < m_strapCount; ++i ) m_straps[i] = m_motion.carry( m_straps[i], b.m_spine[2] );
            m_hat = m_motion.carry( m_hat, b.m_head );
            m_hips = a[b.m_pelvis].translation.y;
        }
    }
    if ( feeling && m_smooth.m_poles > 0.5f )
        for ( int s = 0; s < 2; ++s )
            m_pole[s] = polePastHead( m_pole[s], -1.0f, a[m_measured[m_body].m_head].translation + Vector3{ 0.0f, 0.10f, 0.0f }, s == 0 );
    m.skin( a, m_bones );
}

}   // namespace coldgold
