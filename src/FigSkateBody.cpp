/**
 * @file FigSkateBody.cpp
 * @brief The figure skater's postures, the pose built from them, the motion layer's tuning, the costume, the hair and the
 *        skates.
 * @author Rene Weller
 */
#include "FigSkateBody.h"

#include "MathUtil.h"
#include "MeshBuilder.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float AnkleIce = 0.146f;   ///< the ankle above the ice on a standing blade (the male body; m)
constexpr float BladeLow = 0.060f;   ///< the blade's edge below the sole (m)

/** @return a point or direction with its x mirrored (the other side) */
inline Vector3 flipX( Vector3 v )
{
    return { -v.x, v.y, v.z };
}

/**
 * @brief The same posture with left and right swapped (a mirror image through the body's middle).
 * @param[in] p  the posture
 * @return its mirror
 */
FsPostureS mirrored( const FsPostureS &p )
{
    FsPostureS m = p;
    m.m_hip.x = -p.m_hip.x;
    m.m_side = -p.m_side;
    m.m_twist = -p.m_twist;
    m.m_headYaw = -p.m_headYaw;
    m.m_headRoll = -p.m_headRoll;
    for ( int s = 0; s < 2; ++s )
    {
        m.m_ankle[s] = p.m_ankle[1 - s];
        m.m_knee[s] = p.m_knee[1 - s];
        m.m_toe[s] = p.m_toe[1 - s];
        m.m_hand[s] = p.m_hand[1 - s];
        m.m_elbow[s] = p.m_elbow[1 - s];
        m.m_feet[s] = p.m_feet[1 - s];
    }
    return m;
}

/** @return a bump 0 .. 1 .. 0 over [0, 1] */
inline float bump( float u )
{
    return u <= 0.0f || u >= 1.0f ? 0.0f : std::sin( Pi * u );
}

/** @return 0 .. 1 over [a, b], smoothly */
inline float ramp( float x, float a, float b )
{
    return smooth01( ( x - a ) / std::max( b - a, 1e-4f ) );
}

/**
 * @brief Standing on both feet, upright and easy: the base the others start from.
 * @return the posture
 */
FsPostureS standing()
{
    FsPostureS p;
    p.m_hip = { 0.0f, 0.975f, 0.0f };
    p.m_lean = 0.06f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_ankle[s] = { 0.09f, AnkleIce, 0.02f };
        p.m_knee[s] = { 0.15f, 0.0f, 1.0f };
        p.m_toe[s] = { 0.15f, 0.0f, 1.0f };
        p.m_hand[s] = { 0.18f, -0.46f, 0.06f };
        p.m_elbow[s] = { 0.4f, -0.1f, -0.5f };
    }
    return p;
}

/**
 * @brief Stroking or crossing over: one cycle is a push of each foot. On a curve the outside foot crosses over the
 *        inside one (forwards in front, backwards too), the shoulders turn into the circle, the inside arm back.
 * @param[in] m  the moment
 * @return the posture
 */
FsPostureS glide( const FsMomentS &m )
{
    FsPostureS  p = standing();
    const float back = clampf( m.m_back, 0.0f, 1.0f );
    const float power = clampf( ( m.m_speed - 1.0f ) / 5.0f, 0.15f, 1.0f );
    // The curve's inside in the body's frame: moving forward round a left curve the left side; backward, the right.
    const float turn = m.m_curve * ( back > 0.5f ? -1.0f : 1.0f );
    const float cross = clampf( ( std::fabs( m.m_curve ) - 0.025f ) / 0.04f, 0.0f, 1.0f );
    const float ph = m.m_stroke - std::floor( m.m_stroke );
    const float dir = back > 0.5f ? -1.0f : 1.0f;   // the push goes against the way of travel
    p.m_hip.y = 0.945f - 0.03f * power;
    p.m_knee[0] = p.m_knee[1] = { 0.30f, 0.0f, 1.0f };
    p.m_lean = lerpf( 0.20f, 0.10f, back ) + 0.06f * power;

    // Straight stroking: the feet push in turn, out and back (backwards: out and forward, the C-cut), lift and come
    // back under the body.
    FsPostureS straight = p;
    {
        const int   skate = ph < 0.5f ? 0 : 1, push = 1 - skate;
        const float u = ph < 0.5f ? ph * 2.0f : ph * 2.0f - 1.0f;
        straight.m_ankle[skate] = { 0.05f, AnkleIce, 0.03f * dir };
        Vector3 f;
        if ( u < 0.45f )
        {
            const float k = u / 0.45f;
            f = Vector3Lerp( { 0.07f, AnkleIce, 0.0f }, { 0.24f * power + 0.08f, AnkleIce + 0.01f, -0.30f * power * dir }, smooth01( k ) );
            straight.m_feet[push] = 1.0f;
        }
        else if ( u < 0.78f )
        {
            const float k = ( u - 0.45f ) / 0.33f;
            f = Vector3Lerp( { 0.24f * power + 0.08f, AnkleIce + 0.01f, -0.30f * power * dir }, { 0.10f, AnkleIce + 0.16f * power, -0.24f * power * dir }, smooth01( k ) );
            straight.m_feet[push] = 0.0f;
        }
        else
        {
            const float k = ( u - 0.78f ) / 0.22f;
            f = Vector3Lerp( { 0.10f, AnkleIce + 0.16f * power, -0.24f * power * dir }, { 0.07f, AnkleIce + 0.01f, 0.02f * dir }, smooth01( k ) );
            straight.m_feet[push] = k > 0.8f ? 1.0f : 0.0f;
        }
        straight.m_ankle[push] = f;
        straight.m_toe[push] = { 0.35f, u > 0.45f && u < 0.78f ? -0.35f : 0.0f, 1.0f };
        straight.m_hip.x = ( skate == 0 ? 1.0f : -1.0f ) * 0.045f * power;
        straight.m_side = ( skate == 0 ? -1.0f : 1.0f ) * 0.04f * power;
        for ( int s = 0; s < 2; ++s )
        {
            // The arms easy and a little out; the push's side a little back.
            straight.m_hand[s] = { 0.30f + 0.04f * power, -0.36f, ( s == push ? -0.02f : 0.16f ) * dir + 0.06f };
            straight.m_elbow[s] = { 0.4f, -0.2f, -0.5f };
        }
        if ( back > 0.5f ) straight.m_headYaw = 0.0f;
    }

    // Crossovers for a left-hand inside (mirrored for the right): the inside foot glides on its outside edge, the
    // outside foot pushes, lifts and crosses over in front; then the inside foot pushes underneath, out to the other side.
    FsPostureS over = p;
    {
        const int   in = 0, out = 1;
        const float u = ph;
        Vector3     fi, fo;
        float       feetI = 1.0f, feetO = 1.0f;
        if ( u < 0.5f )
        {
            const float k = u / 0.5f;
            fi = { 0.06f, AnkleIce, 0.0f };
            // Out, up, over.
            if ( k < 0.4f )
                fo = Vector3Lerp( { 0.02f, AnkleIce, 0.02f }, { 0.34f, AnkleIce + 0.01f, -0.18f * dir }, smooth01( k / 0.4f ) );
            else
            {
                const float q = ( k - 0.4f ) / 0.6f;
                fo = Vector3Lerp( { 0.34f, AnkleIce + 0.01f, -0.18f * dir }, { -0.13f, AnkleIce, 0.10f * dir }, smooth01( q ) );
                fo.y += 0.16f * bump( q );
                feetO = q > 0.85f ? 1.0f : 0.0f;
            }
        }
        else
        {
            const float k = ( u - 0.5f ) / 0.5f;
            fo = Vector3Lerp( { -0.13f, AnkleIce, 0.10f * dir }, { 0.02f, AnkleIce, 0.02f }, smooth01( k ) );
            // The inside foot pushes underneath to the outside, lifts and comes back.
            if ( k < 0.55f )
                fi = Vector3Lerp( { 0.06f, AnkleIce, 0.0f }, { -0.20f, AnkleIce + 0.01f, -0.10f * dir }, smooth01( k / 0.55f ) );
            else
            {
                const float q = ( k - 0.55f ) / 0.45f;
                fi = Vector3Lerp( { -0.20f, AnkleIce + 0.01f, -0.10f * dir }, { 0.06f, AnkleIce, 0.0f }, smooth01( q ) );
                fi.y += 0.12f * bump( q );
                feetI = q > 0.85f ? 1.0f : 0.0f;
            }
        }
        over.m_ankle[in] = fi;
        over.m_ankle[out] = fo;
        over.m_feet[in] = feetI;
        over.m_feet[out] = feetO;
        over.m_knee[in] = { 0.1f, 0.0f, 1.0f };
        over.m_knee[out] = { -0.2f, 0.0f, 1.0f };
        over.m_toe[in] = { 0.05f, 0.0f, 1.0f };
        over.m_toe[out] = { -0.05f, 0.0f, 1.0f };
        over.m_hip.x = 0.05f;
        over.m_hip.y = 0.90f;
        over.m_twist = 0.32f * dir;
        over.m_side = 0.05f;
        // The inside arm back and out, the outside arm across in front: the shoulders square to the circle.
        over.m_hand[in] = { 0.42f, -0.14f, -0.22f };
        over.m_hand[out] = { 0.02f, -0.12f, 0.42f };
        over.m_elbow[in] = { 0.3f, -0.3f, -0.4f };
        over.m_elbow[out] = { 0.5f, -0.4f, -0.2f };
        over.m_headYaw = 0.35f;
        if ( turn < 0.0f ) over = mirrored( over );
    }
    FsPostureS out = blendPosture( straight, over, cross );
    // Backwards the head looks over the shoulder the skater travels towards.
    if ( back > 0.5f ) out.m_headYaw += ( turn >= 0.0f ? 1.0f : -1.0f ) * 0.55f * back;
    return out;
}

/** @brief Which foot a jump takes off from, which one picks, whether it goes forward. */
struct TakeoffS
{
    int  m_edge;      ///< the foot on the ice (0 left, 1 right)
    int  m_pick;      ///< the toe pick's foot (-1: an edge jump)
    bool m_forward;   ///< the Axel
};

/**
 * @param[in] k  a jump
 * @return its take-off
 */
TakeoffS takeoffOf( FsJumpE k )
{
    switch ( k )
    {
    case FsJumpE::TOE: return { 1, 0, false };
    case FsJumpE::SALCHOW: return { 0, -1, false };
    case FsJumpE::LOOP: return { 1, -1, false };
    case FsJumpE::FLIP: return { 0, 1, false };
    case FsJumpE::LUTZ: return { 0, 1, false };
    default: return { 0, -1, true };
    }
}

/**
 * @brief The take-off's approach: on the edge, the knee loading with the held action, the toe jumps' free leg
 *        reaching back to plant its pick, the arms winding up.
 * @param[in] m  the moment (u: through the last second before the take-off; load: the hold)
 * @return the posture
 */
FsPostureS prep( const FsMomentS &m )
{
    FsPostureS     p = standing();
    const TakeoffS t = takeoffOf( m.m_jump );
    const int      e = t.m_edge, f = 1 - e;
    const float    u = clampf( m.m_u, 0.0f, 1.0f );
    const float    load = clampf( std::max( m.m_load, 0.35f * u ), 0.0f, 1.0f );
    p.m_hip = { ( e == 0 ? 1.0f : -1.0f ) * 0.05f, 0.95f - 0.20f * load, -0.03f };
    p.m_lean = 0.16f + 0.22f * load;
    p.m_ankle[e] = { 0.04f, AnkleIce, 0.04f };
    p.m_knee[e] = { 0.1f, 0.0f, 1.0f };
    p.m_toe[e] = { 0.05f, 0.0f, 1.0f };
    p.m_feet[f] = 0.0f;
    if ( t.m_pick >= 0 )
    {
        // The free leg straight out behind, the pick about to strike the ice behind the skater.
        const float reach = ramp( u, 0.35f, 0.95f );
        p.m_ankle[f] = Vector3Lerp( { 0.10f, AnkleIce + 0.20f, -0.10f }, { 0.07f, AnkleIce + 0.06f, -0.66f }, reach );
        p.m_toe[f] = Vector3Lerp( { 0.1f, -0.3f, 1.0f }, { 0.0f, -0.9f, -0.35f }, reach );
        p.m_knee[f] = { 0.1f, -0.2f, 1.0f };
        p.m_feet[f] = u > 0.92f ? 1.0f : 0.0f;
    }
    else if ( t.m_forward )
    {
        // The Axel: forward on the left outside edge, the right leg behind, about to swing through.
        p.m_ankle[f] = { 0.08f, AnkleIce + 0.18f, -0.42f };
        p.m_toe[f] = { 0.1f, -0.4f, -1.0f };
        p.m_knee[f] = { 0.1f, -0.3f, 1.0f };
    }
    else if ( m.m_jump == FsJumpE::SALCHOW )
    {
        // The Salchow: the free leg sweeps round from behind.
        p.m_ankle[f] = Vector3Lerp( { 0.30f, AnkleIce + 0.10f, -0.30f }, { 0.22f, AnkleIce + 0.14f, 0.10f }, ramp( u, 0.6f, 1.0f ) );
        p.m_toe[f] = { 0.4f, -0.3f, 0.6f };
    }
    else
    {
        // The loop: the free leg crossed in front.
        p.m_ankle[f] = { -0.06f, AnkleIce + 0.10f, 0.16f };
        p.m_toe[f] = { -0.2f, -0.3f, 1.0f };
        p.m_knee[f] = { -0.1f, 0.0f, 1.0f };
    }
    // The arms wind up against the rotation to come: back and out, then they swing in at the take-off.
    const float wind = ramp( u, 0.2f, 0.9f );
    p.m_hand[0] = Vector3Lerp( { 0.40f, -0.20f, 0.20f }, { 0.30f, -0.22f, t.m_forward ? -0.40f : 0.42f }, wind );
    p.m_hand[1] = Vector3Lerp( { 0.40f, -0.20f, 0.20f }, { 0.42f, -0.10f, t.m_forward ? -0.30f : -0.36f }, wind );
    p.m_elbow[0] = p.m_elbow[1] = { 0.4f, -0.3f, -0.3f };
    p.m_twist = ( t.m_forward ? -0.25f : -0.40f ) * wind;
    return p;
}

/**
 * @brief In the air: the take-off leg still stretched as it leaves, then the rotation's tight shape (the landing leg
 *        straight, the free leg crossed in front of it at the shin, the arms pulled to the chest), at the end opening for
 *        the landing.
 * @param[in] m  the moment (u through the flight, open: the opening)
 * @return the posture
 */
FsPostureS air( const FsMomentS &m )
{
    FsPostureS  p = standing();
    const float u = clampf( m.m_u, 0.0f, 1.0f );
    const float in = ramp( u, 0.0f, 0.16f );
    p.m_hip = { -0.01f, 0.985f, 0.0f };
    p.m_lean = 0.04f;
    p.m_ankle[1] = { 0.02f, AnkleIce, 0.01f };                 // the landing leg, straight
    p.m_ankle[0] = Vector3Lerp( { 0.12f, AnkleIce + 0.08f, -0.25f }, { -0.07f, AnkleIce + 0.10f, 0.07f }, in );   // crossed over it
    p.m_toe[0] = p.m_toe[1] = { 0.0f, -0.55f, 0.85f };
    p.m_knee[0] = { -0.1f, 0.0f, 1.0f };
    p.m_knee[1] = { 0.1f, 0.0f, 1.0f };
    p.m_feet[0] = p.m_feet[1] = 0.0f;
    // The arms: from the wind-up into a tight wrap round the chest.
    const Vector3 wrap = { -0.20f, -0.20f, 0.16f };
    p.m_hand[0] = Vector3Lerp( { 0.30f, -0.15f, 0.30f }, wrap, in );
    p.m_hand[1] = Vector3Lerp( { 0.36f, -0.10f, 0.10f }, wrap + Vector3{ 0.02f, 0.03f, 0.02f }, in );
    p.m_elbow[0] = p.m_elbow[1] = { 0.5f, -0.6f, -0.1f };
    p.m_headPitch = -0.05f;
    return p;
}

/**
 * @brief The landing: backwards on the right foot, its knee taking the blow, the free leg extended behind, the arms
 *        out to the side and a little forward, the chin up; a step-out or two feet put the free foot down.
 * @param[in] m  the moment (t since the blade came down)
 * @return the posture
 */
FsPostureS land( const FsMomentS &m )
{
    FsPostureS  p = standing();
    const float t = m.m_t;
    const float give = std::exp( -t / 0.16f ) * ramp( t, -0.02f, 0.06f );
    p.m_hip = { -0.04f, 0.93f - 0.14f * give, 0.02f };
    p.m_lean = 0.22f + 0.12f * give;
    p.m_ankle[1] = { 0.03f, AnkleIce, 0.02f };
    p.m_knee[1] = { 0.1f, 0.0f, 1.0f };
    p.m_toe[1] = { 0.0f, 0.0f, 1.0f };
    const float stretch = ramp( t, 0.0f, 0.35f );
    p.m_ankle[0] = Vector3Lerp( { 0.0f, AnkleIce + 0.12f, -0.12f }, { 0.10f, AnkleIce + 0.30f, -0.70f }, stretch );
    p.m_toe[0] = { 0.05f, -0.30f, -1.0f };
    p.m_knee[0] = { 0.1f, -1.0f, 0.0f };
    p.m_feet[0] = 0.0f;
    const float open = ramp( t, -0.08f, 0.25f );
    p.m_hand[0] = Vector3Lerp( { -0.15f, -0.18f, 0.18f }, { 0.58f, 0.04f, 0.18f }, open );
    p.m_hand[1] = Vector3Lerp( { -0.15f, -0.18f, 0.18f }, { 0.56f, 0.00f, 0.06f }, open );
    p.m_elbow[0] = p.m_elbow[1] = { 0.2f, -0.6f, -0.4f };
    p.m_headPitch = -0.12f;
    if ( m.m_land == FsLandE::STEPOUT || m.m_land == FsLandE::TWOFOOT )
    {
        // Out of balance: the free foot comes down (beside or behind), an arm flails up.
        const float down = ramp( t, 0.0f, 0.12f );
        const Vector3 foot = m.m_land == FsLandE::TWOFOOT ? Vector3{ 0.12f, AnkleIce, -0.04f } : Vector3{ 0.24f, AnkleIce, -0.30f };
        p.m_ankle[0] = Vector3Lerp( p.m_ankle[0], foot, down );
        p.m_toe[0] = { 0.3f, 0.0f, 1.0f };
        p.m_knee[0] = { 0.2f, 0.0f, 1.0f };
        p.m_feet[0] = down > 0.6f ? 1.0f : 0.0f;
        p.m_hip.y -= 0.05f;
        p.m_hand[0] = { 0.30f, 0.45f, 0.20f };
        p.m_side = -0.12f;
    }
    return p;
}

/**
 * @brief A fall: the knee gives, the skater sits down on the ice and slides, the hands behind; then up again.
 * @param[in] m  the moment (t since the fall)
 * @return the posture
 */
FsPostureS fall( const FsMomentS &m )
{
    FsPostureS p = standing();
    const float t = m.m_t;
    FsPostureS down = p;
    down.m_hip = { 0.0f, 0.17f, -0.22f };
    down.m_lean = -0.25f;
    for ( int s = 0; s < 2; ++s )
    {
        down.m_ankle[s] = { 0.16f, 0.10f, 0.32f };
        down.m_knee[s] = { 0.2f, 1.0f, 0.3f };
        down.m_toe[s] = { 0.1f, 0.4f, 1.0f };
        down.m_hand[s] = { 0.22f, -0.50f, -0.30f };
        down.m_elbow[s] = { 0.3f, 0.0f, -1.0f };
        down.m_feet[s] = 0.0f;
    }
    down.m_headPitch = 0.15f;
    // Going down (a quarter of a second), sitting and sliding, then onto a knee and up.
    FsPostureS kneel = p;
    kneel.m_hip = { 0.0f, 0.55f, -0.05f };
    kneel.m_lean = 0.35f;
    kneel.m_ankle[0] = { 0.10f, 0.12f, -0.45f };
    kneel.m_toe[0] = { 0.1f, -0.9f, -0.3f };
    kneel.m_knee[0] = { 0.1f, -1.0f, 0.2f };
    kneel.m_ankle[1] = { 0.12f, AnkleIce, 0.30f };
    kneel.m_knee[1] = { 0.1f, 0.0f, 1.0f };
    kneel.m_hand[1] = { 0.05f, -0.55f, 0.25f };
    kneel.m_feet[0] = 0.0f;
    if ( t < 0.28f ) return blendPosture( p, down, smooth01( t / 0.28f ) );
    if ( t < 1.0f ) return down;
    if ( t < 1.35f ) return blendPosture( down, kneel, smooth01( ( t - 1.0f ) / 0.35f ) );
    return blendPosture( kneel, p, smooth01( ( t - 1.35f ) / 0.4f ) );
}

/**
 * @brief A spin's position on the left foot (turning to the left).
 * @param[in] kind       upright, sit or camel
 * @param[in] variation  the variation (the arms over the head, the hands on the knee, the arms back)
 * @param[in] rate       the spin's speed (the arms come in as it quickens)
 * @param[in] female     the women's lines
 * @return the posture
 */
FsPostureS spinPosition( FsSpinE kind, bool variation, float rate, bool female )
{
    FsPostureS p = standing();
    const float pull = ramp( rate, 2.0f, 3.6f );
    p.m_feet[1] = 0.0f;
    switch ( kind )
    {
    case FsSpinE::SIT:
        p.m_hip = { 0.03f, 0.48f, -0.14f };
        p.m_lean = 0.55f;
        p.m_pitch = 0.15f;
        p.m_ankle[0] = { 0.03f, AnkleIce, 0.08f };
        p.m_knee[0] = { 0.25f, 0.2f, 1.0f };
        p.m_toe[0] = { 0.05f, 0.0f, 1.0f };
        p.m_ankle[1] = { 0.06f, 0.36f, 0.74f };
        p.m_knee[1] = { 0.1f, 1.0f, 0.2f };
        p.m_toe[1] = { 0.05f, 0.25f, 1.0f };
        // The arms reach forward along the free leg (the variation: the hands clasped on its shin).
        p.m_hand[0] = variation ? Vector3{ -0.10f, -0.22f, 0.38f } : Vector3{ 0.06f, -0.12f, 0.46f };
        p.m_hand[1] = variation ? Vector3{ -0.12f, -0.20f, 0.40f } : Vector3{ 0.10f, -0.10f, 0.46f };
        p.m_elbow[0] = p.m_elbow[1] = { 0.6f, -0.3f, 0.0f };
        p.m_headPitch = -0.15f;
        break;
    case FsSpinE::CAMEL:
        p.m_hip = { 0.04f, 0.975f, 0.0f };
        p.m_pitch = 0.55f;
        p.m_lean = 1.45f;
        p.m_ankle[0] = { 0.04f, AnkleIce, 0.02f };
        p.m_knee[0] = { 0.1f, 0.0f, 1.0f };
        p.m_toe[0] = { 0.05f, 0.0f, 1.0f };
        p.m_ankle[1] = { 0.12f, 0.95f, -0.80f };
        p.m_knee[1] = { 0.0f, -1.0f, 0.0f };
        p.m_toe[1] = { 0.05f, 0.05f, -1.0f };
        p.m_hand[0] = p.m_hand[1] = variation ? Vector3{ 0.22f, -0.42f, -0.16f } : Vector3{ 0.60f, 0.02f, -0.02f };
        p.m_elbow[0] = p.m_elbow[1] = { 0.1f, 0.6f, -0.6f };
        p.m_headPitch = -0.45f;
        break;
    default:
    {
        // Upright: the free leg crossed in front of the skating shin; the arms come in as the spin quickens, at the end
        // they reach over the head.
        p.m_hip = { 0.04f, 0.975f, 0.0f };
        p.m_lean = 0.02f;
        p.m_ankle[0] = { 0.02f, AnkleIce, 0.02f };
        p.m_ankle[1] = { -0.07f, 0.40f, 0.10f };
        p.m_knee[1] = { 0.6f, 0.0f, 1.0f };
        p.m_toe[1] = { -0.1f, -0.85f, 0.4f };
        if ( variation )
        {
            // The hands meet over the head, the elbows a little out.
            p.m_hand[0] = { -0.15f, 0.40f, 0.07f };
            p.m_hand[1] = { -0.16f, 0.41f, 0.05f };
            p.m_elbow[0] = p.m_elbow[1] = { 0.7f, 0.1f, 0.0f };
            p.m_headPitch = -0.12f;
            p.m_ankle[1] = { -0.04f, 0.30f, 0.05f };
        }
        else
        {
            const Vector3 wide = { 0.50f, -0.06f, 0.26f }, tight = { -0.17f, -0.16f, 0.17f };
            p.m_hand[0] = Vector3Lerp( wide, tight, pull );
            p.m_hand[1] = Vector3Lerp( wide, tight + Vector3{ 0.02f, 0.03f, 0.02f }, pull );
            p.m_elbow[0] = p.m_elbow[1] = { 0.5f, -0.4f, -0.2f };
        }
        break;
    }
    }
    if ( female && kind == FsSpinE::UPRIGHT && !variation ) p.m_lean = -0.05f;
    return p;
}

/**
 * @brief A step of the sequence: a turn on the tapped side's foot, the free foot behind its heel, the arms changing
 *        lead with each step; a twizzle pulls the arms in and the free foot to the knee.
 * @param[in] m  the moment
 * @return the posture
 */
FsPostureS stepPose( const FsMomentS &m )
{
    FsPostureS  p = standing();
    const int   s = std::clamp( m.m_side, 0, 1 ), f = 1 - s;
    const float t = m.m_t;
    const float rise = bump( clampf( t / 0.42f, 0.0f, 1.0f ) );
    p.m_hip = { 0.05f, 0.93f + 0.03f * rise, 0.0f };
    p.m_lean = 0.12f;
    p.m_side = -0.10f;
    p.m_ankle[s] = { 0.03f, AnkleIce, 0.02f };
    p.m_ankle[f] = { 0.00f, AnkleIce + 0.16f, -0.16f };
    p.m_toe[f] = { 0.1f, -0.6f, 0.6f };
    p.m_knee[f] = { 0.2f, -0.2f, 1.0f };
    p.m_feet[f] = 0.0f;
    const float fl = m.m_flair;
    p.m_hand[f] = { 0.28f + 0.08f * fl, 0.18f + 0.18f * fl, 0.36f };
    p.m_hand[s] = { 0.52f, -0.10f + 0.10f * fl, -0.04f };
    p.m_elbow[f] = { 0.4f, -0.4f, -0.3f };
    p.m_elbow[s] = { 0.2f, -0.5f, -0.4f };
    p.m_twist = 0.22f;
    p.m_headYaw = 0.25f;
    if ( m.m_accent )
    {
        const float in = bump( clampf( t / 0.45f, 0.0f, 1.0f ) );
        FsPostureS  tw = p;
        tw.m_ankle[f] = { -0.04f, 0.42f, 0.06f };
        tw.m_toe[f] = { -0.1f, -0.85f, 0.3f };
        tw.m_knee[f] = { 0.8f, 0.0f, 0.6f };
        tw.m_hand[0] = { -0.17f, -0.16f, 0.17f };
        tw.m_hand[1] = { -0.15f, -0.13f, 0.19f };
        tw.m_twist = 0.0f;
        tw.m_hip.y = 0.97f;
        p = blendPosture( p, tw, in );
    }
    if ( s == 1 ) p = mirrored( p );
    p.m_hip.x = ( s == 0 ? 1.0f : -1.0f ) * 0.05f;
    return p;
}

/**
 * @brief A spiral (the free leg high behind, the torso level, the arms out) or a spread eagle (the feet turned out
 *        heel to heel, the back arched, the arms wide).
 * @param[in] m  the moment (side: 0 spiral, 1 spread eagle; in: how far into it)
 * @return the posture
 */
FsPostureS spiralPose( const FsMomentS &m )
{
    FsPostureS p = standing();
    if ( m.m_side == 0 )
    {
        p.m_hip = { 0.04f, 0.96f, 0.02f };
        p.m_pitch = 0.45f;
        p.m_lean = 1.20f;
        p.m_ankle[0] = { 0.03f, AnkleIce, 0.05f };
        p.m_ankle[1] = { 0.08f, 1.42f, -0.60f };
        p.m_knee[1] = { 0.0f, -1.0f, 0.0f };
        p.m_toe[1] = { 0.05f, 0.35f, -1.0f };
        p.m_feet[1] = 0.0f;
        p.m_hand[0] = { 0.26f, 0.08f, 0.46f };
        p.m_hand[1] = { 0.60f, 0.04f, 0.0f };
        p.m_elbow[0] = p.m_elbow[1] = { 0.2f, 0.5f, -0.5f };
        p.m_headPitch = -0.40f;
    }
    else
    {
        p.m_hip = { 0.0f, 0.90f, 0.0f };
        p.m_lean = -0.38f;
        for ( int s = 0; s < 2; ++s )
        {
            p.m_ankle[s] = { 0.36f, AnkleIce, 0.0f };
            p.m_toe[s] = { 1.0f, 0.0f, -0.15f };
            p.m_knee[s] = { 1.0f, 0.0f, 0.2f };
            p.m_hand[s] = { 0.56f, 0.26f, -0.04f };
            p.m_elbow[s] = { 0.1f, 0.6f, -0.6f };
        }
        p.m_headPitch = -0.30f;
    }
    return p;
}

/** @return the opening pose: feet together, the arms wrapped round the body, the head down */
FsPostureS opening()
{
    FsPostureS p = standing();
    p.m_ankle[0] = p.m_ankle[1] = { 0.07f, AnkleIce, 0.0f };
    p.m_ankle[1].z = -0.06f;
    p.m_toe[1] = { 0.6f, 0.0f, 0.8f };
    p.m_hand[0] = { -0.18f, -0.10f, 0.18f };
    p.m_hand[1] = { -0.16f, -0.16f, 0.20f };
    p.m_elbow[0] = p.m_elbow[1] = { 0.5f, -0.6f, -0.1f };
    p.m_headPitch = 0.50f;
    p.m_headYaw = 0.15f;
    return p;
}

/** @return the closing pose: the right foot back on its pick, the left arm high, the right out, the chin up */
FsPostureS closing()
{
    FsPostureS p = standing();
    p.m_hip = { 0.03f, 0.965f, -0.03f };
    p.m_lean = -0.10f;
    p.m_ankle[0] = { 0.03f, AnkleIce, 0.05f };
    p.m_ankle[1] = { 0.14f, AnkleIce + 0.07f, -0.40f };
    p.m_toe[1] = { 0.05f, -0.9f, -0.25f };
    p.m_knee[1] = { 0.1f, -0.3f, 1.0f };
    p.m_hand[0] = { 0.24f, 0.58f, 0.18f };
    p.m_hand[1] = { 0.56f, -0.14f, 0.12f };
    p.m_elbow[0] = { 0.4f, 0.2f, -0.4f };
    p.m_elbow[1] = { 0.2f, -0.5f, -0.4f };
    p.m_headPitch = -0.22f;
    p.m_headYaw = 0.30f;
    return p;
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The postures.

FsPostureS blendPosture( const FsPostureS &a, const FsPostureS &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    FsPostureS p;
    p.m_hip = Vector3Lerp( a.m_hip, b.m_hip, t );
    p.m_pitch = lerpf( a.m_pitch, b.m_pitch, t );
    p.m_lean = lerpf( a.m_lean, b.m_lean, t );
    p.m_side = lerpf( a.m_side, b.m_side, t );
    p.m_twist = lerpf( a.m_twist, b.m_twist, t );
    for ( int s = 0; s < 2; ++s )
    {
        p.m_ankle[s] = Vector3Lerp( a.m_ankle[s], b.m_ankle[s], t );
        p.m_knee[s] = Vector3Lerp( a.m_knee[s], b.m_knee[s], t );
        p.m_toe[s] = Vector3Lerp( a.m_toe[s], b.m_toe[s], t );
        p.m_hand[s] = Vector3Lerp( a.m_hand[s], b.m_hand[s], t );
        p.m_elbow[s] = Vector3Lerp( a.m_elbow[s], b.m_elbow[s], t );
        p.m_feet[s] = lerpf( a.m_feet[s], b.m_feet[s], t );
    }
    p.m_headPitch = lerpf( a.m_headPitch, b.m_headPitch, t );
    p.m_headYaw = lerpf( a.m_headYaw, b.m_headYaw, t );
    p.m_headRoll = lerpf( a.m_headRoll, b.m_headRoll, t );
    return p;
}

FsPostureS postureOf( const FsMomentS &m )
{
    switch ( m.m_move )
    {
    case FsMoveE::STAND: return opening();
    case FsMoveE::GLIDE: return glide( m );
    case FsMoveE::PREP: return prep( m );
    case FsMoveE::AIR:
    {
        FsPostureS a = air( m );
        if ( m.m_open > 0.0f )
        {
            FsMomentS l = m;
            l.m_t = -0.05f;
            a = blendPosture( a, land( l ), clampf( m.m_open, 0.0f, 1.0f ) * 0.7f );
        }
        return a;
    }
    case FsMoveE::LAND: return land( m );
    case FsMoveE::FALL: return fall( m );
    case FsMoveE::SPIN:
    {
        // The combination goes camel, sit, upright; a single position holds its own (its variation at stage 1). Each
        // change takes a third of a second; the entry comes out of a backward glide on the right foot.
        FsSpinE kind = m.m_spin;
        bool    variation = m.m_stage > 0;
        FsSpinE before = kind;
        bool    beforeVar = false;
        if ( m.m_spin == FsSpinE::COMBO )
        {
            static constexpr FsSpinE Order[3] = { FsSpinE::CAMEL, FsSpinE::SIT, FsSpinE::UPRIGHT };
            const int st = std::clamp( m.m_stage, 0, 2 );
            kind = Order[st];
            before = Order[std::max( st - 1, 0 )];
            variation = st == 2 && m.m_stageT > 1.2f;
            beforeVar = false;
        }
        FsPostureS p = spinPosition( kind, variation, m.m_rate, m.m_female );
        if ( m.m_stageT < 0.35f && ( before != kind || beforeVar != variation ) )
            p = blendPosture( spinPosition( before, beforeVar, m.m_rate, m.m_female ), p, smooth01( m.m_stageT / 0.35f ) );
        if ( m.m_in < 1.0f )
        {
            FsMomentS g = m;
            g.m_move = FsMoveE::GLIDE;
            g.m_speed = 2.0f;
            g.m_curve = 0.0f;
            p = blendPosture( glide( g ), p, smooth01( m.m_in ) );
        }
        return p;
    }
    case FsMoveE::STEP: return stepPose( m );
    case FsMoveE::SPIRAL:
    {
        FsMomentS g = m;
        g.m_move = FsMoveE::GLIDE;
        return blendPosture( glide( g ), spiralPose( m ), smooth01( m.m_in ) );
    }
    case FsMoveE::FINAL: return closing();
    case FsMoveE::BOW:
    {
        FsPostureS p = closing();
        FsPostureS b = standing();
        b.m_lean = 0.62f;
        b.m_hip.z = -0.06f;
        b.m_ankle[1] = { 0.10f, AnkleIce, -0.20f };
        b.m_hand[1] = { -0.16f, -0.18f, 0.16f };
        b.m_hand[0] = { 0.50f, -0.32f, 0.24f };
        b.m_headPitch = 0.55f;
        return blendPosture( p, b, bump( clampf( m.m_t / 2.2f, 0.0f, 1.0f ) ) );
    }
    case FsMoveE::CHEER:
    {
        FsPostureS p = standing();
        const float up = smooth01( m.m_t / 0.3f );
        p.m_hand[0] = Vector3Lerp( p.m_hand[0], { 0.16f, 0.62f, 0.12f }, up );
        p.m_hand[1] = Vector3Lerp( p.m_hand[1], { 0.18f, 0.60f, 0.10f }, up );
        p.m_elbow[0] = p.m_elbow[1] = { 0.6f, 0.0f, -0.3f };
        p.m_headPitch = -0.25f;
        p.m_lean = -0.08f;
        return p;
    }
    }
    return standing();
}

FsLookS fsLook( bool female, unsigned seed )
{
    // Deep jewel colours and pale ones, each with a trim; the hair from black to fair (Face.h).
    static const Color Main[] = { { 22, 36, 112, 255 },  { 120, 16, 40, 255 },  { 16, 82, 72, 255 },   { 78, 30, 110, 255 },
                                  { 214, 222, 236, 255 }, { 188, 60, 92, 255 }, { 24, 24, 30, 255 },   { 40, 110, 170, 255 },
                                  { 230, 186, 70, 255 },  { 150, 196, 210, 255 } };
    static const Color Trim[] = { { 226, 200, 120, 255 }, { 240, 240, 250, 255 }, { 200, 210, 230, 255 }, { 250, 210, 120, 255 },
                                  { 120, 150, 210, 255 }, { 250, 230, 240, 255 }, { 200, 40, 50, 255 },   { 240, 240, 255, 255 },
                                  { 120, 60, 20, 255 },   { 40, 60, 120, 255 } };
    FsLookS l;
    const unsigned k = seed * 2654435761u;
    l.m_female = female;
    l.m_main = Main[( k >> 3 ) % 10];
    l.m_second = Trim[( k >> 3 ) % 10];
    // The face's looks from the same seed; the brows and the hair in one colour.
    l.m_looks = looksOf( "skater" + std::to_string( seed ), female );
    l.m_hair = hairColor( l.m_looks.m_hair );
    l.m_bun = female;
    l.m_skirt = female;
    // The women in skin-toned tights and white boots, the men in dark trousers and black boots.
    l.m_legs = female ? Color{ 222, 182, 152, 255 } : Color{ 22, 22, 28, 255 };
    l.m_boot = female ? Color{ 246, 246, 242, 255 } : Color{ 26, 26, 30, 255 };
    if ( !female && ( k >> 13 ) % 3 == 0 ) l.m_legs = { 30, 34, 52, 255 };
    return l;
}

// ---------------------------------------------------------------------------------------------------------------------
// The body.

namespace
{

/**
 * @brief Builds the pose from a posture: the hips, the back, the head, the legs and the arms by their reach.
 * @param[in]     m     the body
 * @param[in,out] P     in: the T-pose; out: the pose
 * @param[in]     q     the posture
 * @param[in]     drop  how much lower the body's ankles sit than the male body's (m)
 */
void build( const SkinModel &m, std::vector<Transform> &P, const FsPostureS &q, float drop )
{
    const int pelvis = m.bone( "pelvis" ), neck = m.bone( "neck_01" ), head = m.head();
    const int spine[3] = { m.bone( "spine_01" ), m.bone( "spine_02" ), m.bone( "spine_03" ) };
    if ( pelvis < 0 || neck < 0 || head < 0 || spine[0] < 0 || spine[2] < 0 ) return;
    // The hips, tipped forward.
    m.shift( P, pelvis, Vector3{ q.m_hip.x, q.m_hip.y - drop, q.m_hip.z } - P[pelvis].translation );
    if ( std::fabs( q.m_pitch ) > 1e-4f ) m.turn( P, pelvis, QuaternionFromAxisAngle( { 1, 0, 0 }, q.m_pitch ), P[pelvis].translation );
    // The back: rounded over its three bones towards the lean and the bend.
    const Vector3 want = Vector3Normalize( { std::sin( q.m_side ), std::cos( q.m_lean ), std::sin( q.m_lean ) } );
    const float   share[3] = { 0.6f, 0.75f, 1.0f };
    for ( int k = 0; k < 3; ++k )
    {
        if ( spine[k] < 0 ) continue;
        const Vector3 now = Vector3Normalize( P[neck].translation - P[spine[k]].translation );
        m.turn( P, spine[k], QuaternionSlerp( QuaternionIdentity(), QuaternionFromVector3ToVector3( now, want ), share[k] ), P[spine[k]].translation );
    }
    // The twist of the shoulders about the back.
    if ( std::fabs( q.m_twist ) > 1e-4f )
    {
        const Vector3 axis = Vector3Normalize( P[neck].translation - P[spine[0]].translation );
        if ( spine[1] >= 0 ) m.turn( P, spine[1], QuaternionFromAxisAngle( axis, q.m_twist * 0.45f ), P[spine[1]].translation );
        m.turn( P, spine[2], QuaternionFromAxisAngle( axis, q.m_twist * 0.55f ), P[spine[2]].translation );
    }
    // The chest's frame.
    const int     upper[2] = { m.bone( "upperarm_l" ), m.bone( "upperarm_r" ) };
    const int     lower[2] = { m.bone( "lowerarm_l" ), m.bone( "lowerarm_r" ) };
    const int     hand[2] = { m.bone( "hand_l" ), m.bone( "hand_r" ) };
    Vector3       left = Vector3Normalize( P[upper[0]].translation - P[upper[1]].translation );
    Vector3       up = Vector3Normalize( P[neck].translation - P[spine[0]].translation );
    up = Vector3Normalize( up - left * Vector3DotProduct( up, left ) );
    const Vector3 fwd = Vector3CrossProduct( left, up );
    // The head: the gaze kept near level against the lean (a turn about the chest's left axis tips forward), then the
    // posture's own tilt (down) and turn.
    m.turn( P, neck, QuaternionFromAxisAngle( left, -q.m_lean * 0.28f + 0.4f * q.m_headPitch ), P[neck].translation );
    m.turn( P, head, QuaternionFromAxisAngle( left, -q.m_lean * 0.27f + 0.6f * q.m_headPitch ), P[head].translation );
    if ( std::fabs( q.m_headYaw ) > 1e-4f ) m.turn( P, neck, QuaternionFromAxisAngle( up, q.m_headYaw ), P[neck].translation );
    if ( std::fabs( q.m_headRoll ) > 1e-4f ) m.turn( P, head, QuaternionFromAxisAngle( fwd, -q.m_headRoll ), P[head].translation );
    // The legs: each ankle where the posture puts it, the knee to its side, the foot along its blade.
    for ( int s = 0; s < 2; ++s )
    {
        const float       sg = s == 0 ? 1.0f : -1.0f;
        const std::string sfx = s == 0 ? "_l" : "_r";
        const int         thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx );
        if ( thigh < 0 || calf < 0 || foot < 0 ) continue;
        const Vector3 ankle = { sg * q.m_ankle[s].x, q.m_ankle[s].y - drop, q.m_ankle[s].z };
        const Vector3 knee = { sg * q.m_knee[s].x, q.m_knee[s].y, q.m_knee[s].z };
        m.reach( P, thigh, calf, foot, ankle, knee );
        const Quaternion turn = QuaternionMultiply( P[foot].rotation, QuaternionInvert( m.bindPose( foot ).rotation ) );
        const Vector3    sole = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, turn );
        const Vector3    toe = Vector3Normalize( { sg * q.m_toe[s].x, q.m_toe[s].y, q.m_toe[s].z } );
        m.turn( P, foot, QuaternionFromVector3ToVector3( sole, toe ), P[foot].translation );
    }
    // The arms: the hands where the posture puts them in the chest's frame.
    for ( int s = 0; s < 2; ++s )
    {
        if ( upper[s] < 0 || lower[s] < 0 || hand[s] < 0 ) continue;
        const float   sg = s == 0 ? 1.0f : -1.0f;
        const Vector3 out = left * sg;
        const Vector3 h = q.m_hand[s], e = q.m_elbow[s];
        const Vector3 target = P[upper[s]].translation + out * h.x + up * h.y + fwd * h.z;
        const Vector3 bend = out * e.x + up * e.y + fwd * e.z;
        m.reach( P, upper[s], lower[s], hand[s], target, bend );
    }
}

/**
 * @brief Adds a ring of quads between two loops of points.
 * @param[in,out] mb     the mesh
 * @param[in]     a      the upper loop
 * @param[in]     b      the lower loop
 * @param[in]     color  the colour
 */
void band( MeshBuilder &mb, const std::vector<Vector3> &a, const std::vector<Vector3> &b, Color color )
{
    const size_t n = a.size();
    for ( size_t i = 0; i < n; ++i )
    {
        const size_t j = ( i + 1 ) % n;
        mb.quad( a[i], a[j], b[j], b[i], color );
    }
}

/**
 * @brief The hair on a head: a cap over the skull down to a hairline (high on the forehead, to the ears at the sides,
 *        into the neck behind), and for the women a bun at the back of the crown.
 * @param[in] centre  the skull's middle (rest pose)
 * @param[in] r       its radii
 * @param[in] bun     with a bun
 * @param[in] skull   the head's own points as seen from the middle: the hair lies on them (none: on the radii)
 * @return the mesh
 */
Mesh hairMesh( Vector3 centre, Vector3 r, bool bun, const std::vector<Vector3> &skull )
{
    // How far the head reaches in a direction: its furthest point within a narrow cone (the ears cut off).
    auto reaches = [&]( Vector3 d )
    {
        const float round = 1.0f / Vector3Length( { d.x / r.x, d.y / r.y, d.z / r.z } );
        if ( skull.empty() ) return round;
        float far = 0.0f;
        for ( const Vector3 &v : skull )
        {
            const float along = Vector3DotProduct( v, d );
            if ( along > far && along * along > 0.975f * Vector3LengthSqr( v ) ) far = Vector3Length( v );
        }
        return clampf( far + 0.003f, 0.88f * round, 1.14f * round );
    };
    MeshBuilder mb;
    const Color c = WHITE;
    constexpr int Az = 28, Rows = 9;
    std::vector<std::vector<Vector3>> rows( Rows + 1, std::vector<Vector3>( Az ) );
    for ( int a = 0; a < Az; ++a )
    {
        const float th = 2.0f * Pi * static_cast<float>( a ) / Az;   // 0 the front (+z), going to the left (+x)
        const float front = 0.5f + 0.5f * std::cos( th );           // 1 at the forehead, 0 at the nape
        // The hairline's height on the sphere (sine of the latitude): the forehead high, the sides at the ears, the nape low.
        const float lowest = lerpf( -0.58f, 0.30f, std::pow( front, 1.6f ) ) + 0.10f * std::pow( std::fabs( std::sin( th ) ), 4.0f );
        for ( int k = 0; k <= Rows; ++k )
        {
            const float lat = lerpf( Pi * 0.5f, std::asin( clampf( lowest, -0.95f, 0.95f ) ), static_cast<float>( k ) / Rows );
            const Vector3 d = { std::cos( lat ) * std::sin( th ), std::sin( lat ), std::cos( lat ) * std::cos( th ) };
            // Combed strands: fine ridges running from the forehead back, a little more volume over the crown and at
            // the back, the hair thinning to the skin at its line (the last ring sits on the skull).
            const float edge = static_cast<float>( k ) / Rows;
            const float strands = 1.0f + 0.008f * std::sin( 17.0f * th + 2.0f * lat ) * ( 1.0f - edge );
            const float volume = 1.0f + 0.05f * std::max( 0.0f, d.y ) * ( 1.0f - 0.6f * front ) - 0.045f * edge * edge;
            const float thin = skull.empty() ? 0.0f : 0.006f * ( 1.0f - edge * edge );
            rows[static_cast<size_t>( k )][static_cast<size_t>( a )] = centre + d * ( ( reaches( d ) + thin ) * strands * ( skull.empty() ? volume : std::max( volume, 1.0f ) ) );
        }
    }
    // (Each band from the lower loop up: counter-clockwise seen from outside.)
    for ( int k = 0; k < Rows; ++k ) band( mb, rows[static_cast<size_t>( k ) + 1], rows[static_cast<size_t>( k )], c );
    if ( bun )
    {
        // A round bun high at the back of the head.
        const Vector3 at = centre + Vector3{ 0.0f, r.y * 0.62f, -r.z * 0.92f };
        constexpr int Seg = 10, Ring = 7;
        std::vector<std::vector<Vector3>> b( Ring + 1, std::vector<Vector3>( Seg ) );
        for ( int k = 0; k <= Ring; ++k )
            for ( int a = 0; a < Seg; ++a )
            {
                const float lat = Pi * ( 0.5f - static_cast<float>( k ) / Ring ), th = 2.0f * Pi * static_cast<float>( a ) / Seg;
                b[static_cast<size_t>( k )][static_cast<size_t>( a )] =
                    at + Vector3{ std::cos( lat ) * std::sin( th ) * 0.052f, std::sin( lat ) * 0.046f, std::cos( lat ) * std::cos( th ) * 0.046f };
            }
        for ( int k = 0; k < Ring; ++k ) band( mb, b[static_cast<size_t>( k ) + 1], b[static_cast<size_t>( k )], c );
    }
    return mb.build();
}

}   // namespace

void FsBody::load( const Figure &figure )
{
    unload();
    if ( !figure.ready() ) return;
    for ( int b = 0; b < 2; ++b )
    {
        const SkinModel &m = figure.body( b );
        GearS           &g = m_gear[b];
        g.m_foot[0] = m.bone( "foot_l" );
        g.m_foot[1] = m.bone( "foot_r" );
        g.m_head = m.head();
        g.m_pelvis = m.bone( "pelvis" );
        // The boots and the blades: built round each foot in the rest pose (its ankle, its ball).
        for ( int s = 0; s < 2; ++s )
        {
            MeshBuilder boots, blades;
            const int ball = m.bone( s == 0 ? "ball_l" : "ball_r" );
            if ( g.m_foot[s] < 0 || ball < 0 ) continue;
            const Vector3 ankle = m.bindPose( g.m_foot[s] ).translation, toes = m.bindPose( ball ).translation;
            const float   x = ankle.x, sole = 0.0f;
            const float   heel = ankle.z - 0.075f, tip = toes.z + 0.085f;
            const Color   white = WHITE;
            // The boot: slim leather round the foot, narrowing to a rounded toe, a low heel, the shaft round the
            // ankle a little wider than the shin, its padded collar.
            const float mid = 0.5f * ( heel + tip );
            boots.box( { x, sole + 0.008f, mid + 0.01f }, { 0.033f, 0, 0 }, { 0, 0.008f, 0 }, { 0, 0, 0.5f * ( tip - heel ) - 0.012f }, white );
            boots.box( { x, sole + 0.026f, heel + 0.042f }, { 0.031f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.036f }, white );
            boots.box( { x, sole + 0.040f, toes.z + 0.010f }, { 0.034f, 0, 0 }, { 0, 0.026f, 0 }, { 0, 0, 0.058f }, white );
            boots.box( { x, sole + 0.030f, tip - 0.024f }, { 0.027f, 0, 0 }, { 0, 0.020f, 0 }, { 0, 0, 0.022f }, white );
            boots.frustum( { x, sole + 0.02f, ankle.z - 0.012f }, ankle.y + 0.085f - sole, 0.050f, 0.040f, 10, white, white );
            boots.frustum( { x, ankle.y + 0.085f, ankle.z - 0.008f }, 0.016f, 0.043f, 0.043f, 10, white, white );
            // The blade: two stanchions under heel and ball, the steel's thin runner with its rocker, the toe pick's teeth.
            const float bz0 = heel + 0.005f, bz1 = tip - 0.005f, low = sole - BladeLow;
            blades.box( { x, sole - 0.012f, heel + 0.04f }, { 0.018f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.035f }, white );
            blades.box( { x, sole - 0.012f, toes.z + 0.01f }, { 0.018f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.045f }, white );
            constexpr int Pieces = 8;
            for ( int k = 0; k < Pieces; ++k )
            {
                const float u0 = static_cast<float>( k ) / Pieces, u1 = static_cast<float>( k + 1 ) / Pieces;
                const float z0 = lerpf( bz0, bz1, u0 ), z1 = lerpf( bz0, bz1, u1 );
                // The rocker: the edge curves up at both ends (a radius of about two metres).
                const float y0 = low + 0.010f * std::pow( 2.0f * u0 - 1.0f, 2.0f ) + ( u0 > 0.8f ? 0.03f * ( u0 - 0.8f ) / 0.2f : 0.0f );
                const float y1 = low + 0.010f * std::pow( 2.0f * u1 - 1.0f, 2.0f ) + ( u1 > 0.8f ? 0.03f * ( u1 - 0.8f ) / 0.2f : 0.0f );
                const float top = sole - 0.022f;
                blades.box( { x, 0.5f * ( 0.5f * ( y0 + y1 ) + top ), 0.5f * ( z0 + z1 ) }, { 0.0022f, 0, 0 }, { 0, 0.5f * ( top - 0.5f * ( y0 + y1 ) ), 0 },
                            { 0, 0, 0.5f * ( z1 - z0 ) + 0.001f }, white );
            }
            for ( int k = 0; k < 3; ++k )
            {
                const float z = bz1 + 0.006f - 0.009f * static_cast<float>( k ), y = low + 0.028f + 0.008f * static_cast<float>( k );
                blades.box( { x, y, z }, { 0.003f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.005f }, white );
            }
            g.m_blade0[s] = { x, low + 0.004f, 0.5f * ( bz0 + bz1 ) };
            g.m_toe0[s] = { x, low + 0.026f, bz1 + 0.01f };
            g.m_boot[s] = boots.build();
            g.m_blade[s] = blades.build();
        }
        // The hair: the skull's middle a little above and behind the head bone.
        if ( g.m_head >= 0 )
        {
            const Vector3 h = m.bindPose( g.m_head ).translation;
            const float   k = b == 1 ? 0.95f : 1.0f;
            const Vector3 middle = h + Vector3{ 0.0f, 0.112f * k, 0.004f };
            // The head as it is (each body's has its own shape): its points round the skull's middle.
            std::vector<Vector3> skull;
            for ( int i = 0; i < m.m_body.meshCount; ++i )
                for ( int v = 0; v < m.m_body.meshes[i].vertexCount; ++v )
                {
                    const float  *p = m.m_body.meshes[i].vertices + 3 * v;
                    const Vector3 at = Vector3{ p[0], p[1], p[2] } - middle;
                    if ( at.y > -0.13f && Vector3Length( at ) < 0.20f ) skull.push_back( at );
                }
            g.m_hair = hairMesh( middle, Vector3{ 0.098f, 0.112f, 0.116f } * k, false, skull );
            g.m_bun = hairMesh( middle, Vector3{ 0.099f, 0.114f, 0.118f } * k, true, skull );
        }
        // The skirt: one ring of panels, moved each frame (UpdateMeshBuffer).
        {
            MeshBuilder   sk;
            constexpr int Seg = 24;
            std::vector<Vector3> top( Seg ), mid( Seg ), hem( Seg );
            for ( int a = 0; a < Seg; ++a )
            {
                const float th = 2.0f * Pi * static_cast<float>( a ) / Seg;
                top[static_cast<size_t>( a )] = { std::sin( th ) * 0.16f, 0.0f, std::cos( th ) * 0.13f };
                mid[static_cast<size_t>( a )] = { std::sin( th ) * 0.18f, -0.08f, std::cos( th ) * 0.15f };
                hem[static_cast<size_t>( a )] = { std::sin( th ) * 0.20f, -0.16f, std::cos( th ) * 0.17f };
            }
            band( sk, top, mid, WHITE );
            band( sk, mid, hem, WHITE );
            // ... and its inside, so that it shows from below when it flares.
            band( sk, mid, top, WHITE );
            band( sk, hem, mid, WHITE );
            g.m_skirt = sk.build();
        }
    }
    m_loaded = true;
}

void FsBody::unload()
{
    if ( !m_loaded ) return;
    for ( GearS &g : m_gear )
        for ( Mesh *mesh : { &g.m_boot[0], &g.m_boot[1], &g.m_blade[0], &g.m_blade[1], &g.m_hair, &g.m_bun, &g.m_skirt, &g.m_flared } )
            if ( mesh->vertexCount ) UnloadMesh( *mesh );
    m_gear[0] = GearS{};
    m_gear[1] = GearS{};
    m_loaded = false;
}

void FsBody::pose( const Figure &figure, const FsLookS &look, const FsPostureS &post, const Matrix &world, float clock, float snap,
                   bool cut, Vector3 lookAt, float flare )
{
    if ( !figure.ready() ) return;
    if ( !m_loaded ) load( figure );
    m_body = look.m_female ? 1 : 0;
    const SkinModel &m = figure.body( m_body );
    const int        tpose = figure.clip( m_body, "A_TPose" );
    m.sample( tpose >= 0 ? tpose : figure.idleClip( m_body ), 0.0f, m_pose );
    // The women's body stands on shorter legs: its ankles 1.5 cm lower above the ice.
    const int   foot = m.bone( "foot_l" );
    const float drop = foot >= 0 ? clampf( 0.086f - m.bindPose( foot ).translation.y, 0.0f, 0.03f ) : 0.0f;
    build( m, m_pose, post, drop );
    // The motion layer: two tunings, gliding (the head into the curve, the arms swinging) and turning fast (a spin or a
    // jump: nothing that would lag behind the turn).
    static const MotionTuneS glideTune = []()
    {
        MotionTuneS t;
        t.m_weight = 0.25f;
        t.m_lead = 0.6f;
        t.m_swing = 0.6f;
        t.m_sway = 0.6f;
        return t;
    }();
    static const MotionTuneS spinTune = []()
    {
        MotionTuneS t;
        t.m_lead = 0.0f;
        t.m_swing = 0.15f;
        t.m_sway = 0.25f;
        t.m_steady = 0.0f;
        t.m_arms = 0.05f;
        return t;
    }();
    MotionCueS cue;
    cue.m_world = world;
    cue.m_clock = clock;
    cue.m_tune = flare > 0.05f || snap > 0.5f ? &spinTune : &glideTune;
    cue.m_feet[0] = post.m_feet[0];
    cue.m_feet[1] = post.m_feet[1];
    cue.m_snap = snap;
    cue.m_cut = cut;
    cue.m_lookAt = lookAt;
    cue.m_look = flare > 0.05f ? 0.0f : 0.5f;
    m_motion.apply( m, m_pose, cue );
    m.skin( m_pose, m_bones );
    m_world = world;
    m_flare = flare;

    updateSkirt( figure, look );
}

void FsBody::updateSkirt( const Figure &figure, const FsLookS &look )
{
    const SkinModel &m = figure.body( m_body );
    const float      flare = m_flare;
    // The skirt hangs from the waist: each panel down, flared out by the spin, lifted off the thighs where they rise.
    GearS &g = m_gear[m_body];
    if ( look.m_skirt && g.m_skirt.vertexCount > 0 && g.m_pelvis >= 0 )
    {
        const Transform &pv = m_pose[static_cast<size_t>( g.m_pelvis )];
        const Vector3    waist = pv.translation + Vector3RotateByQuaternion( { 0.0f, 0.09f, 0.015f },
                                                                             QuaternionMultiply( pv.rotation, QuaternionInvert( m.bindPose( g.m_pelvis ).rotation ) ) );
        const Quaternion turn = QuaternionMultiply( pv.rotation, QuaternionInvert( m.bindPose( g.m_pelvis ).rotation ) );
        const int        thighs[2] = { m.bone( "thigh_l" ), m.bone( "thigh_r" ) }, calves[2] = { m.bone( "calf_l" ), m.bone( "calf_r" ) };
        constexpr int    Seg = 24;
        Vector3          top[Seg], mid[Seg], hem[Seg];
        const Vector3    down = Vector3RotateByQuaternion( { 0.0f, -1.0f, 0.0f }, turn );
        for ( int a = 0; a < Seg; ++a )
        {
            const float   th = 2.0f * Pi * static_cast<float>( a ) / Seg;
            const Vector3 rim = Vector3RotateByQuaternion( { std::sin( th ) * 0.155f, 0.0f, std::cos( th ) * 0.125f }, turn );
            const Vector3 outw = Vector3Normalize( rim );
            top[a] = waist + rim;
            // Hanging (with a little flare of its own), or out like a bell when the spin is fast.
            const float   f = clampf( 0.18f + 0.75f * flare, 0.0f, 0.95f );
            Vector3       dir = Vector3Normalize( down * ( 1.0f - f ) + outw * f );
            Vector3       end = top[a] + dir * 0.17f;
            // Off the thighs: a panel whose hem would lie inside a thigh rides on top of it.
            for ( int s = 0; s < 2; ++s )
            {
                if ( thighs[s] < 0 || calves[s] < 0 ) continue;
                const Vector3 p0 = m_pose[static_cast<size_t>( thighs[s] )].translation, p1 = m_pose[static_cast<size_t>( calves[s] )].translation;
                const Vector3 ax = p1 - p0;
                const float   len2 = std::max( Vector3DotProduct( ax, ax ), 1e-6f );
                const float   u = clampf( Vector3DotProduct( end - p0, ax ) / len2, 0.0f, 1.0f );
                const Vector3 c = p0 + ax * u;
                const Vector3 off = end - c;
                const float   d = Vector3Length( off ), r = 0.095f;
                if ( d < r ) end = c + ( d > 1e-4f ? off / d : outw ) * r;
            }
            dir = Vector3Normalize( end - top[a] );
            hem[a] = top[a] + dir * 0.17f;
            mid[a] = top[a] + dir * 0.085f + outw * 0.008f;
        }
        // The panels' corners in the order band() built them.
        std::vector<float> verts;
        verts.reserve( static_cast<size_t>( g.m_skirt.vertexCount ) * 3 );
        std::vector<float> norms;
        norms.reserve( verts.capacity() );
        auto quad = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d )
        {
            // MeshBuilder::quad's two triangles: a b c, a c d.
            const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, c - a ) );
            for ( Vector3 v : { a, b, c, a, c, d } )
            {
                verts.insert( verts.end(), { v.x, v.y, v.z } );
                norms.insert( norms.end(), { n.x, n.y, n.z } );
            }
        };
        for ( int a = 0; a < Seg; ++a ) quad( top[a], top[( a + 1 ) % Seg], mid[( a + 1 ) % Seg], mid[a] );
        for ( int a = 0; a < Seg; ++a ) quad( mid[a], mid[( a + 1 ) % Seg], hem[( a + 1 ) % Seg], hem[a] );
        for ( int a = 0; a < Seg; ++a ) quad( mid[a], mid[( a + 1 ) % Seg], top[( a + 1 ) % Seg], top[a] );
        for ( int a = 0; a < Seg; ++a ) quad( hem[a], hem[( a + 1 ) % Seg], mid[( a + 1 ) % Seg], mid[a] );
        if ( static_cast<int>( verts.size() ) == g.m_skirt.vertexCount * 3 )
        {
            UpdateMeshBuffer( g.m_skirt, 0, verts.data(), static_cast<int>( verts.size() * sizeof( float ) ), 0 );
            UpdateMeshBuffer( g.m_skirt, 2, norms.data(), static_cast<int>( norms.size() * sizeof( float ) ), 0 );
        }
    }
}

void FsBody::poseClip( const Figure &figure, const FsLookS &look, const char *clip, float t, const Matrix &world, float wave )
{
    if ( !figure.ready() ) return;
    if ( !m_loaded ) load( figure );
    m_body = look.m_female ? 1 : 0;
    const SkinModel &m = figure.body( m_body );
    const int        c = figure.clip( m_body, clip );
    m.sample( c >= 0 ? c : figure.idleClip( m_body ), t, m_pose );
    if ( wave > 0.01f )
    {
        // The right hand up and waving to the camera.
        const int upper = m.bone( "upperarm_r" ), lower = m.bone( "lowerarm_r" ), hand = m.bone( "hand_r" );
        if ( upper >= 0 && lower >= 0 && hand >= 0 )
        {
            const Vector3 sh = m_pose[static_cast<size_t>( upper )].translation;
            const Vector3 target = sh + Vector3{ -0.22f + 0.08f * std::sin( t * 7.0f ), 0.30f, 0.20f };
            m.reach( m_pose, upper, lower, hand, Vector3Lerp( m_pose[static_cast<size_t>( hand )].translation, target, wave ), { -0.6f, -0.4f, -0.2f } );
        }
    }
    m.skin( m_pose, m_bones );
    m_world = world;
    m_flare = 0.0f;
    m_motion.reset();
    updateSkirt( figure, look );
}

void FsBody::draw( Renderer &r, const Figure &figure, const FsLookS &look, bool skates ) const
{
    if ( !figure.ready() || m_bones.empty() || !m_loaded ) return;
    const SkinModel &m = figure.body( m_body );
    const GearS     &g = m_gear[m_body];
    // The costume: the body in the costume's colour, its trim, the legs in trousers or tights.
    r.setSuit( look.m_main, look.m_second, look.m_legs, look.m_style, look.m_second );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;   // (the eyes and brows after it)
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(), static_cast<int>( m_bones.size() ), m_world );
    }
    drawFace( r, m, m_bones.data(), static_cast<int>( m_bones.size() ), m_world, look.m_looks );
    auto on = [&]( int bone ) { return MatrixMultiply( m_bones[static_cast<size_t>( bone )], m_world ); };
    if ( g.m_head >= 0 ) r.draw( look.m_bun ? g.m_bun : g.m_hair, SurfaceE::PLAIN, on( g.m_head ), look.m_hair );
    if ( look.m_skirt && g.m_skirt.vertexCount ) r.draw( g.m_skirt, SurfaceE::PLAIN, m_world, look.m_main );
    for ( int s = 0; s < 2 && skates; ++s )
    {
        if ( g.m_foot[s] < 0 ) continue;
        r.draw( g.m_boot[s], SurfaceE::PLAIN, on( g.m_foot[s] ), look.m_boot );
        if ( !r.inShadowPass() ) r.draw( g.m_blade[s], SurfaceE::PLAIN, on( g.m_foot[s] ), { 205, 210, 218, 255 } );
    }
}

Vector3 FsBody::bladePoint( int side ) const
{
    const GearS &g = m_gear[m_body];
    if ( m_bones.empty() || g.m_foot[side] < 0 ) return { m_world.m12, m_world.m13, m_world.m14 };
    return Vector3Transform( g.m_blade0[side], MatrixMultiply( m_bones[static_cast<size_t>( g.m_foot[side] )], m_world ) );
}

Vector3 FsBody::toePoint( int side ) const
{
    const GearS &g = m_gear[m_body];
    if ( m_bones.empty() || g.m_foot[side] < 0 ) return { m_world.m12, m_world.m13, m_world.m14 };
    return Vector3Transform( g.m_toe0[side], MatrixMultiply( m_bones[static_cast<size_t>( g.m_foot[side] )], m_world ) );
}

Vector3 FsBody::headPoint() const
{
    const GearS &g = m_gear[m_body];
    if ( m_pose.empty() || g.m_head < 0 ) return { m_world.m12, m_world.m13 + 1.6f, m_world.m14 };
    return Vector3Transform( m_pose[static_cast<size_t>( g.m_head )].translation, m_world );
}

Vector3 FsBody::hipPoint() const
{
    const GearS &g = m_gear[m_body];
    if ( m_pose.empty() || g.m_pelvis < 0 ) return { m_world.m12, m_world.m13 + 0.95f, m_world.m14 };
    return Vector3Transform( m_pose[static_cast<size_t>( g.m_pelvis )].translation, m_world );
}

}   // namespace coldgold
