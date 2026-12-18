/**
 * @file Tumble.cpp
 * @brief The fall: the body's physics, its postures while it tumbles and slides, the getting up and the gesture.
 * @author Rene Weller
 */
#include "Tumble.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace coldgold
{

namespace
{

/**
 * @brief A value held within bounds by plain comparisons. (MSVC 14.52 miscompiled the std::min / std::max of clampf()
 *        in this file: it read the address of a bound from a slot it had never written.)
 * @param[in] v   the value
 * @param[in] lo  lower bound
 * @param[in] hi  upper bound
 * @return v within [lo, hi]
 */
inline float clip( float v, float lo, float hi )
{
    return v < lo ? lo : ( v > hi ? hi : v );
}

/**
 * @brief Smoothstep of a parameter held to [0, 1] (as smooth01(), with clip()).
 * @param[in] t  parameter
 * @return 0..1 with zero slope at both ends
 */
inline float ease( float t )
{
    t = clip( t, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

constexpr float Step = 1.0f / 240.0f;                 ///< the physics' step (s): stiff contacts want small ones
constexpr float Rate = 60.0f;                         ///< samples kept a second
constexpr float MaxTumble = 6.5f;                     ///< the body is brought to rest by then at the latest (s)
constexpr float Mass = 80.0f;                         ///< the body (kg)
constexpr float Gravity = 9.81f;                      ///< m/s^2
constexpr float Stiff = 30000.0f;                     ///< a point's contact spring (N/m)
constexpr float Damp = 1500.0f;                       ///< ... its damper (N s/m)
const Vector3   Inertia = { 13.0f, 1.6f, 13.5f };     ///< about the model's axes (kg m^2): head over heels, the long
                                                      ///< axis, a cartwheel
const Vector3   ComOffset = { 0.0f, 0.03f, 0.01f };   ///< the middle of the mass from the pelvis bone (lying straight)
constexpr float SkiMass = 2.5f;                       ///< a ski (kg)
const Vector3   SkiInertia = { 0.45f, 0.45f, 0.04f };   ///< about its axes (across, up, along)
const Vector3   SitPelvis = { 0.0f, 0.15f, -0.42f };    ///< the pelvis bone sitting on the snow, the feet drawn up
                                                        ///< under the knees at the model's origin

/** @brief A point of the body for the physics (the model's space, upright). */
struct PointS
{
    Vector3 m_at;       ///< where
    float   m_radius;   ///< how round
    int     m_kind;     ///< 0 the body, 1 a ski's end (left, right by m_side), 2 a board's end, 3 a blade
    int     m_side;     ///< 0 left, 1 right
};

/** @brief The body's points: head, chest, shoulders, hips, knees, boots, hands (the arms half out). */
const PointS BodyPoints[] = { { { 0.0f, 1.62f, 0.0f }, 0.12f, 0, 0 },    { { 0.0f, 1.30f, 0.0f }, 0.15f, 0, 0 },
                              { { 0.20f, 1.42f, -0.03f }, 0.09f, 0, 0 }, { { -0.20f, 1.42f, -0.03f }, 0.09f, 0, 1 },
                              { { 0.13f, 0.93f, -0.03f }, 0.12f, 0, 0 }, { { -0.13f, 0.93f, -0.03f }, 0.12f, 0, 1 },
                              { { 0.13f, 0.52f, 0.05f }, 0.07f, 0, 0 },  { { -0.13f, 0.52f, 0.05f }, 0.07f, 0, 1 },
                              { { 0.13f, 0.10f, 0.03f }, 0.08f, 0, 0 },  { { -0.13f, 0.10f, 0.03f }, 0.08f, 0, 1 },
                              { { 0.55f, 1.15f, 0.12f }, 0.05f, 0, 0 },  { { -0.55f, 1.15f, 0.12f }, 0.05f, 0, 1 } };

/** @brief The skis' tips and tails. */
const PointS SkiPoints[] = { { { 0.13f, 0.03f, 0.95f }, 0.03f, 1, 0 },
                             { { 0.13f, 0.03f, -0.72f }, 0.03f, 1, 0 },
                             { { -0.13f, 0.03f, 0.95f }, 0.03f, 1, 1 },
                             { { -0.13f, 0.03f, -0.72f }, 0.03f, 1, 1 } };

/** @brief A board's nose, tail and edges' middles (across under the rider, along the model's x: the boarder faces
 *         the toe edge). */
const PointS    BoardPoints[] = { { { 0.74f, 0.03f, 0.0f }, 0.04f, 2, 0 },
                                  { { -0.74f, 0.03f, 0.0f }, 0.04f, 2, 0 },
                                  { { 0.0f, 0.03f, 0.12f }, 0.03f, 2, 0 },
                                  { { 0.0f, 0.03f, -0.12f }, 0.03f, 2, 1 } };
constexpr float BoardStance = 0.27f;   ///< the bindings from the board's middle (m)

/** @brief The blades under the boots. */
const PointS BladePoints[] = { { { 0.13f, 0.0f, 0.22f }, 0.02f, 3, 0 },
                               { { 0.13f, 0.0f, -0.20f }, 0.02f, 3, 0 },
                               { { -0.13f, 0.0f, 0.22f }, 0.02f, 3, 1 },
                               { { -0.13f, 0.0f, -0.20f }, 0.02f, 3, 1 } };

/** @brief A lost ski's points (its own frame: x across, y up, z along; the binding at the origin). */
const PointS LooseSki[] = { { { 0.0f, 0.0f, 0.95f }, 0.025f, 1, 0 },
                            { { 0.0f, 0.0f, -0.78f }, 0.025f, 1, 0 },
                            { { 0.04f, 0.0f, 0.1f }, 0.02f, 1, 0 },
                            { { -0.04f, 0.0f, 0.1f }, 0.02f, 1, 0 } };

/** @brief The binding of each ski in the model's space (as the boots stand in the physics). */
const Vector3 Binding[2] = { { 0.13f, 0.03f, 0.0f }, { -0.13f, 0.03f, 0.0f } };

/**
 * @brief The fall's random numbers: a small generator of its own (the same fall every time from the same seed).
 * @param[in,out] s  its state
 * @return uniform in [0, 1)
 */
float random01( unsigned &s )
{
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return static_cast<float>( s & 0xffffffu ) / 16777216.0f;
}

/** @return the turn of a matrix's axes (scale taken out) */
Quaternion turnOf( const Matrix &m )
{
    const Vector3 x = Vector3Normalize( { m.m0, m.m1, m.m2 } );
    Vector3       y = { m.m4, m.m5, m.m6 };
    y = Vector3Normalize( y - x * Vector3DotProduct( x, y ) );
    const Vector3 z = Vector3CrossProduct( x, y );
    Matrix        r = MatrixIdentity();
    r.m0 = x.x, r.m1 = x.y, r.m2 = x.z;
    r.m4 = y.x, r.m5 = y.y, r.m6 = y.z;
    r.m8 = z.x, r.m9 = z.y, r.m10 = z.z;
    return QuaternionNormalize( QuaternionFromMatrix( r ) );
}

/**
 * @brief A frame: a turn about a pivot moved to a place.
 * @param[in] at     where the pivot goes
 * @param[in] q      the turn
 * @param[in] pivot  the pivot in the model's space
 * @return the model's space to ground space
 */
Matrix frameOf( Vector3 at, Quaternion q, Vector3 pivot )
{
    Matrix m = MatrixMultiply( MatrixTranslate( -pivot.x, -pivot.y, -pivot.z ), QuaternionToMatrix( q ) );
    m.m12 += at.x, m.m13 += at.y, m.m14 += at.z;
    return m;
}

/**
 * @brief Steps a rotation by an angular velocity.
 * @param[in] q   the rotation
 * @param[in] w   the angular velocity (rad/s, the outer frame)
 * @param[in] dt  seconds
 * @return the rotation after
 */
Quaternion spinOn( Quaternion q, Vector3 w, float dt )
{
    const float a = Vector3Length( w ) * dt;
    if ( a < 1e-7f ) return q;
    return QuaternionNormalize( QuaternionMultiply( QuaternionFromAxisAngle( Vector3Normalize( w ), a ), q ) );
}

/**
 * @brief Applies the inverse of a body's inertia (diagonal in its own axes) to a torque.
 * @param[in] q        the body's turn
 * @param[in] inertia  its moments about its axes
 * @param[in] torque   the torque (outer frame)
 * @return the angular acceleration (outer frame)
 */
Vector3 angular( Quaternion q, Vector3 inertia, Vector3 torque )
{
    const Vector3 local = Vector3RotateByQuaternion( torque, QuaternionInvert( q ) );
    const Vector3 a = { local.x / inertia.x, local.y / inertia.y, local.z / inertia.z };
    return Vector3RotateByQuaternion( a, q );
}

/** @return a smooth step that rises from a to b */
float rise( float t, float a, float b )
{
    return ease( ( t - a ) / std::fmax( b - a, 1e-4f ) );
}

/** @return a yaw (rad) of a horizontal direction (0: +z, positive towards +x) */
float yawOf( Vector3 d )
{
    return std::atan2( d.x, d.z );
}

/** @return the shortest way from one angle to another (rad) */
float angleTo( float from, float to )
{
    float d = std::fmod( to - from + Pi, 2.0f * Pi );
    if ( d < 0.0f ) d += 2.0f * Pi;
    return d - Pi;
}

/** @return a matrix between two (the places blended, the turns slerped) */
Matrix blendMatrix( const Matrix &a, const Matrix &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    const Quaternion q = QuaternionSlerp( turnOf( a ), turnOf( b ), t );
    Matrix           m = QuaternionToMatrix( q );
    m.m12 = lerpf( a.m12, b.m12, t ), m.m13 = lerpf( a.m13, b.m13, t ), m.m14 = lerpf( a.m14, b.m14, t );
    return m;
}

// ---- The postures ---------------------------------------------------------------------------------------------------

/**
 * @brief Thrown about: curled a little, the arms flung out and grabbing at the air, the legs bent and apart.
 * @param[in] t     seconds (the arms move)
 * @param[in] seed  the fall's own (a different flailing each time)
 * @return the posture
 */
BodyPlanS flailPlan( float t, float seed )
{
    BodyPlanS p;
    p.m_hipPitch = 0.25f;
    p.m_lean = 0.35f;
    p.m_round = 0.30f;
    p.m_nod = 0.30f;
    for ( int s = 0; s < 2; ++s )
    {
        const float w = t * ( 6.5f + 1.3f * s ) + seed * 3.0f + s * 2.1f;
        p.m_hand[s] = { 0.36f + 0.06f * std::sin( w * 0.7f ), 0.16f + 0.16f * std::sin( w ),
                        0.10f + 0.12f * std::cos( w ) };
        p.m_elbow[s] = { 0.7f, 0.3f, -0.5f };
        p.m_palm[s] = { 0.0f, 0.0f, 1.0f };
        p.m_foot[s] = { 0.20f, 0.36f + 0.06f * std::sin( w * 0.5f + 1.0f ), -0.02f };
        p.m_knee[s] = { 0.35f, 0.0f, 1.0f };
        p.m_flat[s] = 0.0f;
    }
    return p;
}

/**
 * @brief Sliding on the back: the head up (the chin to the chest), the arms spread on the snow to brake, the knees up.
 * @return the posture
 */
BodyPlanS slideBackPlan()
{
    BodyPlanS p;
    p.m_hipPitch = 0.15f;
    p.m_lean = 0.25f;
    p.m_nod = 0.55f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.42f, -0.05f, -0.22f };
        p.m_elbow[s] = { 0.4f, -0.2f, -0.9f };
        p.m_palm[s] = { 0.0f, 0.0f, -1.0f };
        p.m_foot[s] = { 0.17f, 0.70f, -0.10f };
        p.m_knee[s] = { 0.25f, 0.0f, 1.0f };
        p.m_flat[s] = 0.0f;
        p.m_toesTo[s] = { 0.1f, -1.0f, 0.0f };
        p.m_soleTo[s] = { 0.0f, 0.0f, -1.0f };
        p.m_footFix[s] = 1.0f;
    }
    return p;
}

/**
 * @brief Sliding on the front: the back arched, the head up, the arms reaching out over the head, the shins raised.
 * @return the posture
 */
BodyPlanS slideFrontPlan()
{
    BodyPlanS p;
    p.m_hipPitch = -0.10f;
    p.m_lean = -0.30f;
    p.m_nod = -0.45f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.34f, 0.30f, 0.16f };
        p.m_elbow[s] = { 0.6f, -0.3f, 0.3f };
        p.m_palm[s] = { 0.0f, 0.0f, 1.0f };
        p.m_foot[s] = { 0.15f, 0.56f, -0.36f };
        p.m_knee[s] = { 0.2f, 0.0f, 1.0f };
        p.m_flat[s] = 0.0f;
        p.m_toesTo[s] = { 0.1f, -1.0f, 0.0f };
        p.m_soleTo[s] = { 0.0f, 0.0f, -1.0f };
        p.m_footFix[s] = 1.0f;
    }
    return p;
}

/**
 * @brief Lying slack on the back (front: on the front): the arms out loosely, the legs nearly straight.
 * @param[in] front  on the front
 * @return the posture
 */
BodyPlanS limpPlan( bool front )
{
    BodyPlanS p;
    p.m_hipPitch = 0.05f;
    p.m_lean = front ? -0.05f : 0.08f;
    p.m_nod = front ? -0.15f : 0.15f;
    p.m_look = front ? 0.6f : 0.0f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = front ? Vector3{ 0.36f, 0.12f, 0.10f } : Vector3{ 0.40f, -0.22f, -0.12f };
        p.m_elbow[s] = { 0.5f, -0.3f, front ? 0.4f : -0.8f };
        p.m_palm[s] = { 0.0f, 0.0f, front ? 1.0f : -1.0f };
        // (On the back the knees up and the shins square to the snow: the boots stand on it and the skis lie flat; on
        // the front the shins a little up.)
        p.m_foot[s] = front ? Vector3{ 0.15f + 0.02f * s, 0.58f, -0.36f } : Vector3{ 0.15f + 0.02f * s, 0.72f, -0.12f };
        p.m_knee[s] = { 0.3f, 0.0f, 1.0f };
        p.m_flat[s] = 0.0f;
        p.m_toesTo[s] = { 0.1f, -1.0f, 0.0f };
        p.m_soleTo[s] = { 0.0f, 0.0f, -1.0f };
        p.m_footFix[s] = 1.0f;
    }
    return p;
}

/**
 * @brief Lying on the back, the arms by the sides, the knees up and the boots on the snow (to roll, to sit up from).
 * @return the posture
 */
BodyPlanS straightPlan()
{
    BodyPlanS p;
    p.m_nod = 0.35f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.16f, -0.44f, -0.04f };
        p.m_elbow[s] = { 0.5f, 0.0f, -0.8f };
        p.m_palm[s] = { -0.3f, 0.0f, -1.0f };
        p.m_foot[s] = { 0.14f, 0.70f, -0.12f };
        p.m_knee[s] = { 0.2f, 0.0f, 1.0f };
        p.m_flat[s] = 0.0f;
        p.m_toesTo[s] = { 0.1f, -1.0f, 0.0f };
        p.m_soleTo[s] = { 0.0f, 0.0f, -1.0f };
        p.m_footFix[s] = 1.0f;
    }
    return p;
}

/**
 * @brief Sitting on the snow: the legs drawn up, the skis flat before the seat, the hands behind on the snow.
 * @return the posture
 */
BodyPlanS sitPlan()
{
    BodyPlanS p;
    p.m_pelvis = SitPelvis;
    p.m_hipPitch = -0.25f;
    p.m_lean = 0.25f;
    p.m_round = 0.15f;
    p.m_nod = 0.25f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.30f, -0.36f, -0.12f };
        p.m_elbow[s] = { 0.5f, 0.0f, -1.0f };
        p.m_palm[s] = { 0.0f, -1.0f, 0.0f };
        p.m_foot[s] = { 0.14f, 0.09f, -0.04f };
        p.m_knee[s] = { 0.3f, 0.3f, 1.0f };
    }
    return p;
}

/**
 * @brief Crouched over the feet on the way up: the weight forward, the eyes ahead.
 * @return the posture
 */
BodyPlanS squatPlan()
{
    BodyPlanS p;
    p.m_pelvis = { 0.0f, 0.52f, -0.22f };
    p.m_hipPitch = 0.5f;
    p.m_lean = 0.75f;
    p.m_round = 0.2f;
    p.m_nod = -0.15f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.22f, -0.30f, 0.30f };
        p.m_elbow[s] = { 0.6f, 0.0f, -0.8f };
        p.m_palm[s] = { 0.0f, -1.0f, 0.0f };
        p.m_foot[s] = { 0.14f, 0.09f, -0.04f };
        p.m_knee[s] = { 0.25f, 0.0f, 1.0f };
    }
    return p;
}

/**
 * @brief Up again and showing that all is well.
 * @param[in] kind  0 a wave to the crowd, 1 the hand on the helmet and a thumb up, 2 the snow brushed off the legs
 *                  and the head shaken
 * @param[in] t     seconds into it
 * @param[in] len   its length
 * @return the posture
 */
BodyPlanS gesturePlan( int kind, float t, float len )
{
    BodyPlanS   p = standingPlan();
    const float in = rise( t, 0.0f, 0.35f ) * ( 1.0f - rise( t, len - 0.45f, len ) );
    p.m_nod += 0.04f * std::sin( t * 1.7f );
    if ( kind == 0 )
    {
        // The right arm up, the open hand waving, the head turned a little to the crowd.
        BodyPlanS w = p;
        w.m_hand[1] = { 0.30f + 0.11f * std::sin( t * 2.0f * Pi * 2.1f ), 0.44f, 0.16f };
        w.m_elbow[1] = { 1.0f, 0.0f, -0.2f };
        w.m_palm[1] = { 0.0f, 0.0f, 1.0f };
        w.m_shrug[1] = 0.15f;
        w.m_look = -0.25f;
        w.m_nod = -0.05f;
        w.m_side = 0.05f;
        p = mixPlan( p, w, in );
    }
    else if ( kind == 1 )
    {
        // The left hand on top of the helmet, the right one held out with the thumb up.
        BodyPlanS   w = p;
        const float helmet = rise( t, 0.0f, 0.3f ) * ( 1.0f - rise( t, 0.9f, 1.25f ) );
        const float thumb = rise( t, 0.45f, 0.8f ) * ( 1.0f - rise( t, len - 0.45f, len ) );
        BodyPlanS   h = p;
        h.m_hand[0] = { -0.10f, 0.30f, 0.04f };
        h.m_elbow[0] = { 1.0f, 0.3f, 0.2f };
        h.m_palm[0] = { 0.0f, -1.0f, 0.0f };
        h.m_nod = 0.2f;
        w = mixPlan( p, h, helmet );
        w.m_hand[1] = Vector3Lerp( w.m_hand[1], { 0.10f, -0.16f, 0.36f }, thumb );
        w.m_elbow[1] = Vector3Lerp( w.m_elbow[1], { 0.4f, -0.4f, -0.6f }, thumb );
        w.m_palm[1] = Vector3Lerp( w.m_palm[1], { -1.0f, 0.0f, 0.0f }, thumb );
        p = w;
    }
    else
    {
        // Bent over the legs, the hands brushing the snow off the thighs twice; then up and a shake of the head.
        BodyPlanS   w = p;
        const float brush = rise( t, 0.0f, 0.3f ) * ( 1.0f - rise( t, len - 0.8f, len - 0.45f ) );
        const float stroke = std::fabs( std::sin( t * Pi * 2.4f ) );
        w.m_lean = 0.35f;
        w.m_round = 0.15f;
        w.m_nod = 0.45f;
        w.m_pelvis.y -= 0.04f;
        for ( int s = 0; s < 2; ++s )
        {
            w.m_hand[s] = { 0.02f, -0.28f - 0.20f * stroke, 0.20f };
            w.m_elbow[s] = { 0.7f, 0.0f, -0.6f };
            w.m_palm[s] = { -0.4f, 0.0f, -1.0f };
        }
        p = mixPlan( p, w, brush );
        const float shake = rise( t, len - 0.85f, len - 0.6f ) * ( 1.0f - rise( t, len - 0.25f, len ) );
        p.m_look += 0.28f * std::sin( t * 2.0f * Pi * 2.2f ) * shake;
    }
    return p;
}

/** @brief The phases' lengths (s). */
struct TimesS
{
    float m_still;     ///< lying still
    float m_roll;      ///< rolling onto the back
    float m_sit;       ///< sitting up
    float m_rise;      ///< standing up
    float m_gesture;   ///< the gesture
};

/** @brief The tunings of the motion layer: while down (the fall moves the body itself) and standing again. */
const MotionTuneS DownTune = []()
{
    MotionTuneS t;
    t.m_legs = 0.05f;
    t.m_spine = 0.07f;
    t.m_arms = 0.10f;
    t.m_head = 0.08f;
    t.m_pass = 3.0f;
    t.m_jump = 14.0f;
    t.m_sway = 0.0f;
    t.m_swing = 0.0f;
    t.m_give = 0.0f;
    t.m_steady = 0.0f;
    t.m_lead = 0.0f;
    return t;
}();

/** @brief ... standing again. */
const MotionTuneS UpTune = []()
{
    MotionTuneS t;
    t.m_sway = 0.4f;
    t.m_swing = 0.5f;
    t.m_give = 0.3f;
    t.m_steady = 0.5f;
    t.m_lead = 0.0f;
    return t;
}();

}   // namespace

float tumbleForcedAt()
{
    static const float at = []()
    {
        const char *v = std::getenv( "COLDGOLD_FALL" );
        return v && *v ? static_cast<float>( std::atof( v ) ) : -1.0f;
    }();
    return at;
}

void Tumble::start( const TumbleStartS &s, MotionGroundF ground, const void *context, TumbleWallF wall )
{
    m_start = s;
    m_ground = ground;
    m_groundOf = context;
    m_wall = wall;
    m_on = true;
    m_t = 0.0f;
    m_simT = 0.0f;
    m_samples.clear();
    m_still = 0.0f;
    m_restAt = -1.0f;
    // (A race that goes on: the body comes to rest early enough to be up in time; the quick getting up takes 1.5 s.)
    m_maxTumble = s.m_upBy > 0.0f ? clip( s.m_upBy - 1.6f, 0.7f, MaxTumble ) : MaxTumble;
    m_blow = 0.0f;
    m_spinSmooth = 0.0f;
    m_groundSmooth = 1.0f;
    m_rng = s.m_seed * 2654435761u + 12345u;
    if ( m_rng == 0u ) m_rng = 1u;
    m_first.clear();
    for ( int k = 0; k < 2; ++k )
    {
        m_skiLost[k] = false;
        m_skiLostAt[k] = 1e9f;
        m_skiStill[k] = 0.0f;
    }

    // The body at the fall: the figure's frame and the middle of its mass, the run's velocity, the first spin the
    // fall gives it (in the body's own axes: x head over heels forward, z over to the right side), a little pop up.
    const Quaternion q = turnOf( s.m_frame );
    m_com = Vector3{ 0.0f, 0.95f, -0.04f } + ComOffset;
    m_body.m_rot = q;
    m_body.m_pos = Vector3Transform( m_com, s.m_frame );
    m_body.m_vel = s.m_vel;
    const float side = s.m_side >= 0.0f ? 1.0f : -1.0f;
    Vector3     w{}, pop{};
    switch ( s.m_cause )
    {
    case TumbleCauseE::EDGE:
        w = { 1.6f, 0.8f * side, -2.6f * side };
        pop = { 0.0f, 1.4f, 0.0f };
        break;
    case TumbleCauseE::BACK:
        w = { -2.6f, 0.3f * side, -0.7f * side };
        pop = { 0.0f, 0.8f, 0.0f };
        break;
    case TumbleCauseE::SIDE:
        w = { 0.3f, 0.4f * side, -3.0f * side };
        pop = { 0.0f, 0.3f, 0.0f };
        break;
    case TumbleCauseE::FORWARD:
        w = { 3.4f, 0.3f * side, -0.6f * side };
        pop = { 0.0f, 1.2f, 0.0f };
        break;
    }
    const float wild = clip( s.m_spin, 0.2f, 2.0f ) * ( 0.85f + 0.3f * random01( m_rng ) );
    m_body.m_spin = Vector3RotateByQuaternion( w * wild, q );
    m_body.m_vel =
        m_body.m_vel + Vector3RotateByQuaternion( pop, q ) * clip( Vector3Length( s.m_vel ) / 12.0f, 0.3f, 1.0f );
    m_skiBody[0] = m_skiBody[1] = m_body;
    // Which ski would come off at a hard blow (a third of the falls lose one, a few both); the gesture after it.
    const float lose = random01( m_rng ), which = random01( m_rng );
    const bool  skis = s.m_gear == TumbleGearE::SKIS && !s.m_keepSkis;
    m_skiWill[0] = skis && ( lose < 0.06f || ( lose < 0.32f && which < 0.5f ) );
    m_skiWill[1] = skis && ( lose < 0.06f || ( lose < 0.32f && which >= 0.5f ) );
    m_gesture = static_cast<int>( random01( m_rng ) * 3.0f ) % 3;
    simulate( 0.0f );
    at( 0.0f );
}

void Tumble::stop()
{
    m_on = false;
    m_samples.clear();
    m_first.clear();
    m_t = 0.0f;
}

float Tumble::height( float x, float z ) const
{
    return m_ground ? m_ground( m_groundOf, x, z ) : 0.0f;
}

Vector3 Tumble::normal( float x, float z ) const
{
    const float e = 0.25f;
    const float hx = height( x - e, z ) - height( x + e, z ), hz = height( x, z - e ) - height( x, z + e );
    return Vector3Normalize( { hx, 2.0f * e, hz } );
}

bool Tumble::stepBody( float dt )
{
    StateS     &b = m_body;
    const float grip = clip( m_start.m_grip, 0.1f, 1.5f );
    const float late = rise( m_simT, m_maxTumble - 1.2f, m_maxTumble );   // brought to rest at last
    Vector3     force = { 0.0f, -Gravity * Mass, 0.0f }, torque{};
    bool        touched = false;
    float       hardest = 0.0f;
    auto        contact = [&]( const PointS &pt )
    {
        const Vector3 r = Vector3RotateByQuaternion( pt.m_at - m_com, b.m_rot );
        const Vector3 x = b.m_pos + r;
        const float   h = height( x.x, x.z );
        float         depth = h + pt.m_radius - x.y;
        Vector3       wallPush{};
        if ( m_wall ) wallPush = m_wall( m_groundOf, x );
        if ( depth <= 0.0f && Vector3LengthSqr( wallPush ) < 1e-8f ) return;
        const Vector3 v = b.m_vel + Vector3CrossProduct( b.m_spin, r );
        Vector3       f{};
        if ( depth > 0.0f )
        {
            const Vector3 n = normal( x.x, x.z );
            depth *= n.y;
            const float vn = Vector3DotProduct( v, n );
            // (A ski, a board or a blade carries little: the legs fold under the body's weight, they are no stilts
            // to hold it up off the snow; they catch and turn it.)
            const float   carry = pt.m_kind == 0 ? 1e9f : 240.0f;
            const float   fn = clip( Stiff * depth - Damp * vn, 0.0f, carry );
            const Vector3 vt = v - n * vn;
            const float   sp = Vector3Length( vt );
            // Friction: a body on the snow brakes harder the slower it slides (it sinks in, it digs in its hands); a
            // ski or a blade glides along and grips across with its edge.
            Vector3 ft{};
            if ( pt.m_kind == 0 )
            {
                const float mu = ( 0.42f + 0.55f * std::exp( -sp / 1.6f ) ) * grip;
                ft = vt * ( -mu * fn / std::fmax( sp, 0.12f ) );
            }
            else
            {
                Vector3 along = Vector3RotateByQuaternion(
                    pt.m_kind == 2 ? Vector3{ 1.0f, 0.0f, 0.0f } : Vector3{ 0.0f, 0.0f, 1.0f }, b.m_rot );
                along = Vector3Normalize( along - n * Vector3DotProduct( along, n ) );
                const float   va = Vector3DotProduct( vt, along );
                const Vector3 across = vt - along * va;
                const float   muA = pt.m_kind == 3 ? 0.02f : 0.06f;
                const float   muX = ( pt.m_kind == 3 ? 0.45f : 0.55f ) * grip;
                ft = along * ( -muA * fn * va / std::fmax( std::fabs( va ), 0.12f ) ) +
                     across * ( -muX * fn / std::fmax( Vector3Length( across ), 0.12f ) );
                if ( pt.m_kind == 1 && fn > hardest ) hardest = fn;
                // A hard blow on a ski's end can tear it off its binding.
                if ( pt.m_kind == 1 && fn > 2600.0f && m_simT > 0.12f && !m_skiLost[pt.m_side] && !m_start.m_keepSkis &&
                     m_skiWill[pt.m_side] )
                {
                    const int     k = pt.m_side;
                    StateS       &s = m_skiBody[k];
                    const Vector3 rb = Vector3RotateByQuaternion( Binding[k] - m_com, b.m_rot );
                    s.m_pos = b.m_pos + rb;
                    s.m_rot = b.m_rot;
                    s.m_vel = b.m_vel + Vector3CrossProduct( b.m_spin, rb ) +
                              Vector3{ random01( m_rng ) * 3.0f - 1.5f, 1.0f + 1.5f * random01( m_rng ),
                                       random01( m_rng ) * 3.0f - 1.5f };
                    s.m_spin =
                        b.m_spin * 0.5f + Vector3{ random01( m_rng ) * 8.0f - 4.0f, random01( m_rng ) * 6.0f - 3.0f,
                                                   random01( m_rng ) * 8.0f - 4.0f };
                    m_skiLost[k] = true;
                    m_skiLostAt[k] = m_simT;
                }
            }
            f = n * fn + ft;
            touched = true;
            hardest = std::fmax( hardest, fn * ( pt.m_kind == 0 ? 1.0f : 0.5f ) );
        }
        // A wall (the net, the padding) pushes back what has gone through it and brakes what slides along it.
        if ( Vector3LengthSqr( wallPush ) > 1e-8f )
        {
            const float   d = Vector3Length( wallPush );
            const Vector3 n = wallPush * ( 1.0f / d );
            const float   vn = Vector3DotProduct( v, n );
            const float   fn = std::fmax( 0.0f, 8000.0f * d - 900.0f * vn );
            const Vector3 vt = v - n * vn;
            f = f + n * fn - vt * ( 0.5f * fn / std::fmax( Vector3Length( vt ), 0.2f ) );
        }
        force = force + f;
        torque = torque + Vector3CrossProduct( r, f );
    };
    for ( const PointS &p : BodyPoints ) contact( p );
    switch ( m_start.m_gear )
    {
    case TumbleGearE::SKIS:
        for ( const PointS &p : SkiPoints )
            if ( !m_skiLost[p.m_side] ) contact( p );
        break;
    case TumbleGearE::BOARD:
        for ( const PointS &p : BoardPoints ) contact( p );
        break;
    case TumbleGearE::SKATES:
        for ( const PointS &p : BladePoints ) contact( p );
        break;
    case TumbleGearE::NONE: break;
    }
    // A body is no plank: touching the snow and not thrown about, it goes slack and lies down flat on it.
    if ( touched )
    {
        const Vector3 a = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, b.m_rot );
        const Vector3 n = normal( b.m_pos.x, b.m_pos.z );
        const Vector3 k = Vector3CrossProduct( a, n );
        const float   slack = 1.0f - clip( ( Vector3Length( b.m_spin ) - 2.0f ) / 3.0f, 0.0f, 1.0f );
        if ( Vector3Length( k ) > 1e-3f )
            torque = torque - Vector3Normalize( k ) * ( 260.0f * slack * Vector3DotProduct( a, n ) );
        // A hand or a heel digging in more on one side turns a sliding body slowly round.
        torque = torque + n * ( ( m_start.m_side >= 0.0f ? 30.0f : -30.0f ) * slack *
                                clip( Vector3Length( b.m_vel ) / 8.0f, 0.0f, 1.0f ) );
    }
    // Air drag, a little; the snow damps the turning while the body touches it; at the last the body is brought to
    // rest gently (on the flat it has long stopped, on a steep slope it would slide on to the nets).
    const float speed = Vector3Length( b.m_vel );
    force = force - b.m_vel * ( 0.25f * speed );
    b.m_vel = b.m_vel + force * ( dt / Mass );
    if ( touched ) b.m_vel = b.m_vel * std::exp( -dt * 2.5f * late );
    b.m_pos = b.m_pos + b.m_vel * dt;
    b.m_spin = b.m_spin + angular( b.m_rot, Inertia, torque ) * dt;
    b.m_spin = b.m_spin * std::exp( -dt * ( touched ? 1.2f + 3.0f * late : 0.2f ) );
    b.m_rot = spinOn( b.m_rot, b.m_spin, dt );
    m_blow = std::fmax( m_blow * std::exp( -dt * 6.0f ), clip( ( hardest - 1500.0f ) / 4000.0f, 0.0f, 1.0f ) );
    return touched;
}

void Tumble::stepSki( int k, float dt )
{
    StateS &s = m_skiBody[k];
    Vector3 force = { 0.0f, -Gravity * SkiMass, 0.0f }, torque{};
    bool    touched = false;
    for ( const PointS &pt : LooseSki )
    {
        const Vector3 r = Vector3RotateByQuaternion( pt.m_at, s.m_rot );
        const Vector3 x = s.m_pos + r;
        const float   h = height( x.x, x.z );
        float         depth = h + pt.m_radius - x.y;
        if ( depth <= 0.0f ) continue;
        const Vector3 n = normal( x.x, x.z );
        depth *= n.y;
        const Vector3 v = s.m_vel + Vector3CrossProduct( s.m_spin, r );
        const float   vn = Vector3DotProduct( v, n );
        const float   fn = std::fmax( 0.0f, 2500.0f * depth - 60.0f * vn );
        Vector3       along = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, s.m_rot );
        along = Vector3Normalize( along - n * Vector3DotProduct( along, n ) );
        const Vector3 vt = v - n * vn;
        const float   va = Vector3DotProduct( vt, along );
        const Vector3 across = vt - along * va;
        const Vector3 ft = along * ( -0.08f * fn * va / std::fmax( std::fabs( va ), 0.1f ) ) +
                           across * ( -0.6f * fn / std::fmax( Vector3Length( across ), 0.1f ) );
        const Vector3 f = n * fn + ft;
        force = force + f;
        torque = torque + Vector3CrossProduct( r, f );
        touched = true;
    }
    s.m_vel = s.m_vel + force * ( dt / SkiMass );
    s.m_pos = s.m_pos + s.m_vel * dt;
    s.m_spin = s.m_spin + angular( s.m_rot, SkiInertia, torque ) * dt;
    s.m_spin = s.m_spin * std::exp( -dt * ( touched ? 3.0f : 0.1f ) );
    s.m_rot = spinOn( s.m_rot, s.m_spin, dt );
}

void Tumble::simulate( float until )
{
    // The physics runs on until a sample past the moment asked for exists, or the body and a lost ski have come to
    // rest (the body is held where it lay; a ski may still slide on).
    auto settled = [this]()
    {
        if ( m_restAt < 0.0f ) return false;
        for ( int k = 0; k < 2; ++k )
            if ( m_skiLost[k] && m_skiStill[k] < 0.3f ) return false;
        return true;
    };
    while ( !settled() && static_cast<float>( m_samples.size() ) / Rate <= until + 2.0f / Rate &&
            static_cast<float>( m_samples.size() ) / Rate < m_maxTumble + 4.0f )
    {
        // One sample's worth of steps.
        const float end = static_cast<float>( m_samples.size() ) / Rate;
        const bool  moving = m_restAt < 0.0f;
        bool        touched = false;
        while ( m_simT < end - 1e-6f )
        {
            if ( moving ) touched = stepBody( Step ) || touched;
            for ( int k = 0; k < 2; ++k )
                if ( m_skiLost[k] && m_skiStill[k] < 0.3f ) stepSki( k, Step );
            m_simT += Step;
        }
        const float dt = 1.0f / Rate;
        if ( moving )
        {
            m_spinSmooth = lerpf( m_spinSmooth, Vector3Length( m_body.m_spin ), 1.0f - std::exp( -dt / 0.15f ) );
            m_groundSmooth = lerpf( m_groundSmooth, touched ? 1.0f : 0.0f, 1.0f - std::exp( -dt / 0.12f ) );
        }
        SampleS s;
        s.m_pos = m_body.m_pos;
        s.m_rot = m_body.m_rot;
        s.m_vel = moving ? m_body.m_vel : Vector3{};
        s.m_spin = m_spinSmooth;
        s.m_ground = m_groundSmooth;
        s.m_blow = m_blow;
        for ( int k = 0; k < 2; ++k )
        {
            s.m_ski[k] = m_skiBody[k].m_pos;
            s.m_skiRot[k] = m_skiBody[k].m_rot;
            if ( m_skiLost[k] )
                m_skiStill[k] =
                    Vector3Length( m_skiBody[k].m_vel ) < 0.25f && Vector3Length( m_skiBody[k].m_spin ) < 0.6f
                        ? m_skiStill[k] + dt
                        : 0.0f;
        }
        m_samples.push_back( s );
        if ( std::getenv( "COLDGOLD_FALL_LOG" ) && m_samples.size() % 6 == 0 )
        {
            const Vector3 ax = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, m_body.m_rot );
            const Vector3 fr = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, m_body.m_rot );
            TraceLog( LOG_INFO, "FALL %.2f h %.2f axis %.2f front %.2f v %.1f w %.1f touch %d", end,
                      m_body.m_pos.y - height( m_body.m_pos.x, m_body.m_pos.z ), ax.y, fr.y,
                      Vector3Length( m_body.m_vel ), Vector3Length( m_body.m_spin ), touched ? 1 : 0 );
        }
        if ( !moving ) continue;
        // At rest: hardly moving, touching, for a while (or brought to rest at the latest).
        const bool calm = Vector3Length( m_body.m_vel ) < 0.35f && Vector3Length( m_body.m_spin ) < 0.6f && touched;
        m_still = calm ? m_still + dt : 0.0f;
        if ( ( m_still > 0.35f && end > 0.6f ) || ( end >= m_maxTumble && touched ) ||
             end >= m_maxTumble + ( m_start.m_upBy > 0.0f ? 0.3f : 2.0f ) )
        {
            m_restAt = end;
            plan();
        }
    }
}

Tumble::SampleS Tumble::sample( float t ) const
{
    if ( m_samples.empty() ) return SampleS{};
    const float    f = clip( t * Rate, 0.0f, static_cast<float>( m_samples.size() - 1 ) );
    const int      i = std::min( static_cast<int>( f ), static_cast<int>( m_samples.size() ) - 1 );
    const int      j = std::min( i + 1, static_cast<int>( m_samples.size() ) - 1 );
    const float    u = f - static_cast<float>( i );
    const SampleS &a = m_samples[i], &b = m_samples[j];
    SampleS        s;
    s.m_pos = Vector3Lerp( a.m_pos, b.m_pos, u );
    s.m_rot = QuaternionSlerp( a.m_rot, b.m_rot, u );
    s.m_vel = Vector3Lerp( a.m_vel, b.m_vel, u );
    s.m_spin = lerpf( a.m_spin, b.m_spin, u );
    s.m_ground = lerpf( a.m_ground, b.m_ground, u );
    s.m_blow = lerpf( a.m_blow, b.m_blow, u );
    for ( int k = 0; k < 2; ++k )
    {
        s.m_ski[k] = Vector3Lerp( a.m_ski[k], b.m_ski[k], u );
        s.m_skiRot[k] = QuaternionSlerp( a.m_skiRot[k], b.m_skiRot[k], u );
    }
    return s;
}

void Tumble::plan()
{
    // How the body lies: which way the front faces (the back on the snow: up), the long axis, the feet.
    const SampleS last = sample( m_restAt );
    m_restRot = last.m_rot;
    m_restPos = last.m_pos;
    const Vector3 n = normal( m_restPos.x, m_restPos.z );
    const Vector3 front = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, m_restRot );
    const Vector3 left = Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, m_restRot );
    const Vector3 head = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, m_restRot );
    // The roll about the long axis that turns the front up (the body rolls the short way round).
    m_rollAngle = std::atan2( Vector3DotProduct( left, n ), Vector3DotProduct( front, n ) );
    Vector3 feet = head * -1.0f;
    feet.y = 0.0f;
    if ( Vector3Length( feet ) < 1e-3f )
        feet = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, turnOf( m_start.m_frame ) );
    feet.y = 0.0f;
    feet = Vector3Normalize( feet );
    m_lieYaw = yawOf( feet );
    // Lying on the back with the feet that way: the front up, the head behind.
    m_rolled = QuaternionMultiply( QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, m_lieYaw ),
                                   QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -Pi * 0.5f ) );
    // Standing up: the way the sport asks, or across the slope (the skis must not run off), the side nearer the feet.
    float want = m_lieYaw;
    if ( Vector3Length( Vector3{ m_start.m_face.x, 0.0f, m_start.m_face.z } ) > 1e-3f )
        want = yawOf( m_start.m_face );
    else
    {
        const Vector3 down = { n.x, 0.0f, n.z };
        if ( Vector3Length( down ) > 0.04f )
        {
            const Vector3 across = Vector3Normalize( { -down.z, 0.0f, down.x } );
            const float   a = yawOf( across ), b = yawOf( across * -1.0f );
            want = std::fabs( angleTo( m_lieYaw, a ) ) < std::fabs( angleTo( m_lieYaw, b ) ) ? a : b;
        }
    }
    m_standYaw = m_lieYaw + angleTo( m_lieYaw, want );
    // The seat: where the pelvis lies, on the surface.
    const Vector3 pelvis = m_restPos - Vector3RotateByQuaternion( ComOffset, m_restRot );
    m_seat = { pelvis.x, height( pelvis.x, pelvis.z ) + 0.13f, pelvis.z };
    // The phases.
    const bool   quick = m_start.m_quick;
    const bool   roll = std::fabs( m_rollAngle ) > 0.5f;
    const TimesS T = quick ? TimesS{ 0.15f, roll ? 0.40f : 0.2f, 0.45f, 0.55f, 0.0f }
                           : TimesS{ 0.9f, roll ? 0.85f : 0.45f, 1.05f, 1.2f, 1.9f };
    m_tRoll = m_restAt + T.m_still;
    m_tSit = m_tRoll + T.m_roll;
    m_tRise = m_tSit + T.m_sit;
    m_tGesture = m_tRise + T.m_rise;
    m_tStand = m_tGesture + T.m_gesture;
    // Where the feet stand: as the seat leaves them when it is up (the frame of the rise has its floor there).
    const Quaternion up = QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, m_standYaw );
    m_feetAt = m_seat - Vector3RotateByQuaternion( SitPelvis, up );
}

float Tumble::upAt() const
{
    return m_restAt < 0.0f ? std::fmax( m_simT, m_t ) + 4.0f : m_tGesture;
}

float Tumble::doneAt() const
{
    return m_restAt < 0.0f ? std::fmax( m_simT, m_t ) + 6.0f : m_tStand;
}

TumblePhaseE Tumble::phase() const
{
    if ( !m_on ) return TumblePhaseE::NONE;
    if ( m_restAt < 0.0f || m_t < m_restAt ) return TumblePhaseE::TUMBLE;
    if ( m_t < m_tRoll ) return TumblePhaseE::STILL;
    if ( m_t < m_tSit ) return TumblePhaseE::ROLL;
    if ( m_t < m_tRise ) return TumblePhaseE::SIT;
    if ( m_t < m_tGesture ) return TumblePhaseE::RISE;
    if ( m_t < m_tStand ) return TumblePhaseE::GESTURE;
    return TumblePhaseE::STAND;
}

bool Tumble::skiOff( int s ) const
{
    return s >= 0 && s < 2 && m_on && m_skiLost[s] && m_t >= m_skiLostAt[s];
}

void Tumble::at( float t )
{
    if ( !m_on ) return;
    m_t = std::fmax( t, 0.0f );
    simulate( m_t );
    place();
}

void Tumble::place()
{
    const bool    resting = m_restAt >= 0.0f && m_t >= m_restAt;
    const SampleS s = sample( resting ? m_restAt : m_t );
    m_velocity = resting ? Vector3{} : s.m_vel;
    m_spray = resting ? 0.0f : clip( s.m_ground * Vector3Length( s.m_vel ) / 16.0f + 0.6f * s.m_blow, 0.0f, 1.0f );
    m_feetDown = 0.0f;
    m_upright = 0.0f;
    // (Which way the front faces: up lying on the back, down on the front.)
    const Vector3 up = normal( s.m_pos.x, s.m_pos.z );
    const float   faceUp = Vector3DotProduct( Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, s.m_rot ), up );
    const float   back = clip( 0.5f + faceUp * 1.2f, 0.0f, 1.0f );
    if ( !resting )
        placeDown( s, back );
    else if ( m_t < m_tSit )
        placeLying( back < 0.5f );
    else if ( m_t < m_tRise )
        placeSitting();
    else
        placeUp();
    if ( m_start.m_gear == TumbleGearE::BOARD ) boardFeet();
    m_centre = Vector3Transform( m_plan.m_pelvis + ComOffset, m_frame );
    m_spot = { m_centre.x, height( m_centre.x, m_centre.z ), m_centre.z };
}

void Tumble::boardFeet()
{
    // The board lies where the posture has the feet, across under the body (along the model's x), flat as the soles
    // are asked to be; both boots stand in its bindings.
    BodyPlanS    &p = m_plan;
    const Vector3 f0 = { p.m_foot[0].x, p.m_foot[0].y, p.m_foot[0].z },
                  f1 = { -p.m_foot[1].x, p.m_foot[1].y, p.m_foot[1].z };
    const Vector3 mid = Vector3Lerp( f0, f1, 0.5f );
    const float   fix = 0.5f * ( p.m_footFix[0] + p.m_footFix[1] );
    Vector3       up =
        fix > 0.5f ? Vector3{ -p.m_soleTo[0].x, -p.m_soleTo[0].y, -p.m_soleTo[0].z } : Vector3{ 0.0f, 1.0f, 0.0f };
    const Vector3 a = { 1.0f, 0.0f, 0.0f };
    up = Vector3Normalize( up - a * Vector3DotProduct( up, a ) );
    const Vector3 toe = Vector3CrossProduct( a, up );
    m_board = MatrixIdentity();
    m_board.m0 = a.x, m_board.m1 = a.y, m_board.m2 = a.z;
    m_board.m4 = up.x, m_board.m5 = up.y, m_board.m6 = up.z;
    m_board.m8 = toe.x, m_board.m9 = toe.y, m_board.m10 = toe.z;
    const Vector3 at = mid - up * 0.115f;
    m_board.m12 = at.x, m_board.m13 = at.y, m_board.m14 = at.z;
    for ( int k = 0; k < 2; ++k )
    {
        const float   sd = k == 0 ? 1.0f : -1.0f;
        const Vector3 f = mid + a * ( sd * BoardStance );
        p.m_foot[k] = { sd * f.x, f.y, f.z };
        p.m_toesTo[k] = { sd * toe.x, toe.y, toe.z };
        p.m_soleTo[k] = { -sd * up.x, -up.y, -up.z };
        p.m_footFix[k] = 1.0f;
        const Vector3 kn = toe + up * 0.4f;
        p.m_knee[k] = { sd * kn.x + 0.15f, kn.y, kn.z };
    }
}

void Tumble::placeDown( const SampleS &s, float back )
{
    // Thrown about while it spins or flies; spread to brake while it slides; slack as it slows.
    const float     seed = static_cast<float>( m_start.m_seed % 97u ) * 0.13f;
    const float     spin = clip( ( s.m_spin - 1.4f ) / 3.0f, 0.0f, 1.0f ), air = 0.8f * ( 1.0f - s.m_ground );
    const float     flail = spin > air ? spin : air;
    const float     slide = clip( Vector3Length( s.m_vel ) / 2.5f, 0.0f, 1.0f );
    const BodyPlanS sliding = mixPlan( slideFrontPlan(), slideBackPlan(), back );
    const BodyPlanS limp = mixPlan( limpPlan( true ), limpPlan( false ), back );
    m_plan = mixPlan( mixPlan( limp, sliding, slide ), flailPlan( m_t, seed ), flail );
    m_frame = frameOf( s.m_pos, s.m_rot, m_plan.m_pelvis + ComOffset );
}

void Tumble::placeLying( bool front )
{
    if ( m_t < m_tRoll )
    {
        // Lying still; the head comes up and looks at what happened.
        BodyPlanS   p = limpPlan( front );
        const float look = rise( m_t, m_restAt + 0.3f, m_tRoll );
        p.m_nod += ( front ? -0.35f : 0.40f ) * look;
        p.m_lean += ( front ? -0.10f : 0.15f ) * look;
        m_plan = p;
        m_frame = frameOf( m_restPos, m_restRot, p.m_pelvis + ComOffset );
        return;
    }
    // Rolling onto the back about the long axis, the arms drawn in; the pelvis drifts low in the model's space (the
    // frame keeps the body where it lies), ready to sit up.
    const float u = rise( m_t, m_tRoll, m_tSit );
    BodyPlanS   p = mixPlan( limpPlan( front ), straightPlan(), ease( u * 1.6f ) );
    p.m_pelvis = Vector3Lerp( p.m_pelvis, SitPelvis, u );
    const Quaternion turned =
        QuaternionMultiply( m_restRot, QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, m_rollAngle * u ) );
    const Quaternion rot = QuaternionSlerp( turned, m_rolled, ease( u ) );
    const Vector3 at = Vector3Lerp( m_restPos, m_seat + Vector3RotateByQuaternion( ComOffset, m_rolled ), ease( u ) );
    m_plan = p;
    m_frame = frameOf( at, rot, p.m_pelvis + ComOffset );
}

void Tumble::placeSitting()
{
    // Sitting up: the body's frame turns up about the pelvis (and round to the way it will stand), the legs stay on
    // the snow and draw up, the hands come down beside the hips to push.
    const float      u = rise( m_t, m_tSit, m_tRise );
    const float      lift = ease( u );
    const Quaternion upright = QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, m_standYaw );
    const Quaternion rot = QuaternionSlerp( m_rolled, upright, lift );
    BodyPlanS        p = mixPlan( straightPlan(), sitPlan(), ease( u * 1.3f ) );
    p.m_pelvis = SitPelvis;
    m_frame = frameOf( m_seat + Vector3RotateByQuaternion( ComOffset, rot ), rot, p.m_pelvis + ComOffset );
    // The feet on the snow, from straight out to drawn up before the seat (ground space, then into the model's).
    const float      yaw = lerpf( m_lieYaw, m_standYaw, lift );
    const Vector3    fwd = { std::sin( yaw ), 0.0f, std::cos( yaw ) }, lat = { fwd.z, 0.0f, -fwd.x };
    const Matrix     inv = MatrixInvert( m_frame );
    const Quaternion back = QuaternionInvert( rot );
    const Vector3    knee = Vector3RotateByQuaternion( Vector3{ 0.0f, 1.0f, 0.0f } + fwd * 0.6f, back );
    for ( int k = 0; k < 2; ++k )
    {
        const float sd = k == 0 ? 1.0f : -1.0f;
        Vector3     g = m_seat + fwd * lerpf( 0.30f, 0.46f, ease( u * 1.2f ) ) + lat * ( sd * 0.14f );
        g.y = height( g.x, g.z ) + 0.10f;
        const Vector3 f = Vector3Transform( g, inv );
        p.m_foot[k] = { sd * f.x, f.y, f.z };
        p.m_knee[k] = { sd * knee.x + 0.2f, knee.y, knee.z };
        // (The skis flat on the snow before the seat, pointing away from it.)
        const Vector3 n = normal( g.x, g.z );
        const Vector3 toes =
            Vector3RotateByQuaternion( Vector3Normalize( fwd - n * Vector3DotProduct( fwd, n ) ), back );
        const Vector3 sole = Vector3RotateByQuaternion( n * -1.0f, back );
        p.m_toesTo[k] = { sd * toes.x, toes.y, toes.z };
        p.m_soleTo[k] = { sd * sole.x, sole.y, sole.z };
        p.m_footFix[k] = 1.0f;
        // The hands beside the hips, planted on the snow.
        Vector3 h = m_seat - fwd * 0.18f + lat * ( sd * 0.30f );
        h.y = height( h.x, h.z ) + 0.05f;
        const Vector3 hm = Vector3Transform( h, inv );
        p.m_handAt[k] = { sd * hm.x, hm.y, hm.z };
        p.m_handFix[k] = rise( u, 0.45f, 0.9f );
    }
    m_plan = p;
}

void Tumble::placeUp()
{
    // Up: the floor at the feet, the frame upright the way it stands.
    const Quaternion upright = QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, m_standYaw );
    m_frame = frameOf( m_feetAt, upright, { 0.0f, 0.0f, 0.0f } );
    const Matrix inv = MatrixInvert( m_frame );
    BodyPlanS    p;
    if ( m_t < m_tGesture )
    {
        // Rising: pushed off the hands into a squat over the skis, then up.
        const float u = rise( m_t, m_tRise, m_tGesture );
        p = u < 0.45f ? mixPlan( sitPlan(), squatPlan(), ease( u / 0.45f ) )
                      : mixPlan( squatPlan(), standingPlan(), ease( ( u - 0.45f ) / 0.55f ) );
        for ( int k = 0; k < 2; ++k )
        {
            const float sd = k == 0 ? 1.0f : -1.0f;
            Vector3     h = m_seat + Vector3RotateByQuaternion( { sd * 0.30f, 0.0f, -0.18f }, upright );
            h.y = height( h.x, h.z ) + 0.05f;
            const Vector3 hm = Vector3Transform( h, inv );
            p.m_handAt[k] = { sd * hm.x, hm.y, hm.z };
            p.m_handFix[k] = 1.0f - rise( u, 0.25f, 0.6f );
        }
        m_upright = rise( u, 0.6f, 1.0f );
    }
    else
    {
        p = m_start.m_quick ? standingPlan() : gesturePlan( m_gesture, m_t - m_tGesture, m_tStand - m_tGesture );
        m_upright = 1.0f;
    }
    m_feetDown = 1.0f;
    // The feet planted on the real surface.
    for ( int k = 0; k < 2; ++k )
    {
        const float   sd = k == 0 ? 1.0f : -1.0f;
        const Vector3 nominal = Vector3Transform( Vector3{ sd * p.m_foot[k].x, 0.0f, p.m_foot[k].z }, m_frame );
        const Vector3 g = { nominal.x, height( nominal.x, nominal.z ) + p.m_foot[k].y, nominal.z };
        const Vector3 f = Vector3Transform( g, inv );
        p.m_foot[k] = { sd * f.x, f.y, f.z };
        // The skis on the slope: edged into it across the fall line.
        const Vector3 n = Vector3RotateByQuaternion( normal( g.x, g.z ), QuaternionInvert( upright ) );
        const Vector3 ahead = Vector3Normalize( Vector3{ 0.0f, 0.0f, 1.0f } - n * n.z );
        p.m_toesTo[k] = { sd * ahead.x, ahead.y, ahead.z };
        p.m_soleTo[k] = { -sd * n.x, -n.y, -n.z };
        p.m_footFix[k] = 1.0f;
    }
    m_plan = p;
}

void Tumble::pose( const SkinModel &m, std::vector<Transform> &P )
{
    if ( !m_on ) return;
    m_from = P;
    if ( m_first.empty() ) m_first = P;
    m_to = P;
    poseBody( m, m_plan, m_to );
    // The first moments blend out of the sport's posture at the fall.
    const float w = ease( m_t / 0.22f );
    if ( w < 1.0f )
    {
        std::vector<Transform> first = m_first;
        SkinModel::mix( first, m_to, w );
        m_to.swap( first );
    }
    // Nothing of the body in the surface: where a limb would go in, the whole frame is lifted out.
    const BodyRigS &br = bodyRig( m );
    float           lift = 0.0f;
    if ( br.m_ok )
    {
        const Motion::RigS &g = br.m_rig;
        const int           bones[] = { g.m_head,     g.m_spine[2], g.m_pelvis,  g.m_hand[0], g.m_hand[1], g.m_lower[0],
                                        g.m_lower[1], g.m_calf[0],  g.m_calf[1], g.m_foot[0], g.m_foot[1] };
        const float         radius[] = { 0.12f, 0.13f, 0.11f, 0.04f, 0.04f, 0.05f, 0.05f, 0.06f, 0.06f, 0.07f, 0.07f };
        for ( size_t i = 0; i < sizeof( bones ) / sizeof( bones[0] ); ++i )
        {
            if ( bones[i] < 0 ) continue;
            const Vector3 x = Vector3Transform( m_to[bones[i]].translation, m_frame );
            lift = std::fmax( lift, height( x.x, x.z ) + radius[i] - x.y );
        }
    }
    m_lift = std::fmin( lift, 0.6f );
    m_frame.m13 += m_lift;
    P = m_to;
}

Matrix Tumble::carry( const Matrix &thing, int bone ) const
{
    if ( !m_on || bone < 0 || bone >= static_cast<int>( m_to.size() ) || m_from.size() != m_to.size() ) return thing;
    return carryOn( thing, m_from[bone], m_to[bone] );
}

Vector3 Tumble::carry( Vector3 p, int bone ) const
{
    if ( !m_on || bone < 0 || bone >= static_cast<int>( m_to.size() ) || m_from.size() != m_to.size() ) return p;
    return carryOn( p, m_from[bone], m_to[bone] );
}

Matrix Tumble::ski( int s, const Matrix &onBoot ) const
{
    if ( !skiOff( s ) ) return onBoot;
    // The lost ski's frame in ground space, into the figure's: blended in from the boot over a moment.
    const SampleS a = sample( m_t );
    Matrix        w = QuaternionToMatrix( a.m_skiRot[s] );
    w.m12 = a.m_ski[s].x, w.m13 = a.m_ski[s].y, w.m14 = a.m_ski[s].z;
    const Matrix local = MatrixMultiply( w, MatrixInvert( m_frame ) );
    return blendMatrix( onBoot, local, ease( ( m_t - m_skiLostAt[s] ) / 0.12f ) );
}

void Tumble::cue( MotionCueS &cue, const Matrix &world ) const
{
    cue.m_world = world;
    const bool up = m_upright > 0.5f;
    cue.m_tune = up ? &UpTune : &DownTune;
    for ( int s = 0; s < 2; ++s )
    {
        cue.m_feet[s] = m_feetDown;
        cue.m_hands[s] = 0.0f;
    }
    if ( !up ) cue.m_look = 0.0f;
}

}   // namespace coldgold
