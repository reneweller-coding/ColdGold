/**
 * @file Embrace.cpp
 * @brief The gestures of two: where the hands go on the partner, the upper body turned to him, the timing.
 * @author Rene Weller
 */
#include "Embrace.h"

#include "MathUtil.h"

#include <raymath.h>

#include <cmath>
#include <string>

namespace coldgold
{

namespace
{

/**
 * @brief A value held within bounds by plain comparisons (see Tumble.cpp: MSVC 14.52 miscompiled clampf() there).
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
 * @brief Smoothstep of a parameter held to [0, 1].
 * @param[in] t  parameter
 * @return 0..1 with zero slope at both ends
 */
inline float ease( float t )
{
    t = clip( t, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/** @return a smooth step that rises from a to b */
inline float rise( float t, float a, float b )
{
    return ease( ( t - a ) / ( b - a > 1e-4f ? b - a : 1e-4f ) );
}

// The shoulder joints of a standing body (the figure's frame; the bodies are much of a size, each partner's own size
// comes in through its frame).
constexpr float ShoulderX = 0.17f;    ///< out from the middle
constexpr float ShoulderY = 1.41f;    ///< over the soles
constexpr float ShoulderZ = -0.02f;   ///< before the hips' middle

/**
 * @param[in] s  0 left, 1 right
 * @return that shoulder's joint (the figure's frame)
 */
inline Vector3 shoulderOf( int s )
{
    return { s == 0 ? ShoulderX : -ShoulderX, ShoulderY, ShoulderZ };
}

/**
 * @param[in] partner  the partner's frame in one's own
 * @param[in] p        a point on the partner (its frame)
 * @return the point in one's own
 */
inline Vector3 onPartner( const Matrix &partner, Vector3 p )
{
    return Vector3Transform( p, partner );
}

/** @return where the partner stands (one's own frame) */
inline Vector3 partnerAt( const Matrix &partner )
{
    return { partner.m12, partner.m13, partner.m14 };
}

/** @return where one stands in the partner's frame */
inline Vector3 selfInPartner( const Matrix &partner )
{
    return Vector3Transform( { 0.0f, 0.0f, 0.0f }, MatrixInvert( partner ) );
}

/**
 * @brief The arm used alone, seen from someone whose partner stands at q (a high five, arm in arm, a handshake).
 * @param[in] kind  the gesture
 * @param[in] q     the partner (one's own frame)
 * @return 0 left, 1 right
 */
inline int armFor( EmbraceE kind, Vector3 q )
{
    if ( kind == EmbraceE::HUG || kind == EmbraceE::HANDSHAKE ) return 1;
    const bool beside = kind == EmbraceE::SHOULDERS || std::fabs( q.x ) > 0.6f * std::fabs( q.z );
    return beside ? ( q.x > 0.0f ? 0 : 1 ) : 1;
}

/**
 * @brief A target of the gesture for one arm, put into a posture by a weight.
 * @param[in,out] p       the posture
 * @param[in]     s       the arm
 * @param[in]     target  the wrist (the figure's frame)
 * @param[in]     elbow   which way the elbow points (upper body: out, up, front)
 * @param[in]     palm    which way the palm faces (upper body: out, up, front)
 * @param[in]     w       0 the posture's arm .. 1 the gesture's
 */
void reachArm( BodyPlanS &p, int s, Vector3 target, Vector3 elbow, Vector3 palm, float w )
{
    if ( w <= 0.0f ) return;
    const float   side = s == 0 ? 1.0f : -1.0f;
    const Vector3 at = { side * target.x, target.y, target.z };   // ("x out", as the plans have it)
    p.m_handAt[s] = p.m_handFix[s] > 0.001f ? Vector3Lerp( p.m_handAt[s], at, w ) : at;
    p.m_handFix[s] = lerpf( p.m_handFix[s], 1.0f, w );
    p.m_elbow[s] = Vector3Lerp( p.m_elbow[s], elbow, w );
    const Vector3 was = Vector3Length( p.m_palm[s] ) > 1e-3f ? p.m_palm[s] : Vector3{ 0.0f, -1.0f, 0.0f };
    p.m_palm[s] = Vector3Lerp( was, palm, w );
}

/**
 * @brief One arm's part at full weight (armTo() and planOf() weigh it).
 * @param[in,out] p        the posture
 * @param[in]     s        the arm
 * @param[in]     kind     the gesture
 * @param[in]     role     0 or 1
 * @param[in]     t        seconds since the start
 * @param[in]     length   seconds until let go
 * @param[in]     partner  the partner's frame in one's own
 * @param[in]     w        the weight
 */
void armWith( BodyPlanS &p, int s, EmbraceE kind, int role, float t, float length, const Matrix &partner, float w )
{
    const float side = s == 0 ? 1.0f : -1.0f;
    const int   arm = armFor( kind, partnerAt( partner ) );
    switch ( kind )
    {
    case EmbraceE::HUG:
    {
        // Round the partner's back: the one over the shoulders (the hands on the shoulder blades), the other under
        // the arms (on the small of the back). The left hand goes round the partner's right side.
        Vector3 on = role == 0 ? ( s == 0 ? Vector3{ -0.09f, 1.35f, -0.14f } : Vector3{ 0.10f, 1.29f, -0.15f } )
                               : ( s == 0 ? Vector3{ -0.11f, 1.09f, -0.13f } : Vector3{ 0.12f, 1.14f, -0.13f } );
        // A pat on the back now and then (the one's right hand, the other's left).
        if ( s == ( role == 0 ? 1 : 0 ) && t > 0.8f && t < length - 0.7f )
            on.z -= 0.035f * std::pow( std::max( 0.0f, std::sin( 2.0f * Pi * 1.9f * ( t - 0.8f ) ) ), 2.0f );
        const Vector3 elbow = role == 0 ? Vector3{ 1.0f, 0.05f, 0.25f } : Vector3{ 1.0f, -0.6f, 0.1f };
        reachArm( p, s, onPartner( partner, on ), elbow, { -0.25f, 0.0f, -1.0f }, w );
        break;
    }
    case EmbraceE::HIGH_FIVE:
    {
        if ( s != arm ) break;
        // Where the two hands meet: above the middle between the two shoulders of the slapping arms (each reckons it
        // from the same two, so they meet); the palms against each other.
        const Vector3 self = selfInPartner( partner );
        const int     other = armFor( kind, self );
        const Vector3 a = shoulderOf( s ), b = onPartner( partner, shoulderOf( other ) );
        Vector3       across = { b.x - a.x, 0.0f, b.z - a.z };
        const float   len = Vector3Length( across );
        across = len > 1e-3f ? across * ( 1.0f / len ) : Vector3{ 0.0f, 0.0f, 1.0f };
        const Vector3 meet = ( a + b ) * 0.5f + Vector3{ 0.0f, 0.52f, 0.0f } - across * 0.035f;
        // Drawn back and up, slapped in, held a moment, bounced off and down.
        const Vector3 wind = a + Vector3{ 0.0f, 0.36f, 0.0f } - across * 0.10f + Vector3{ 0.0f, 0.0f, -0.04f };
        const Vector3 after = meet - across * 0.10f - Vector3{ 0.0f, 0.10f, 0.0f };
        const float   at = Embrace::contactAt( kind );
        Vector3       to = Vector3Lerp( wind, meet, rise( t, at - 0.18f, at ) );
        to = Vector3Lerp( to, after, rise( t, at + 0.12f, at + 0.42f ) );
        const Vector3 palm = { side * across.x, 0.15f, across.z };
        reachArm( p, s, to, { 1.0f, -0.5f, -0.25f }, palm, w );
        break;
    }
    case EmbraceE::HANDSHAKE:
        if ( s == 1 )
        {
            // The right hands meet half way, at the waist's height, and are shaken three times.
            const Vector3 b = onPartner( partner, shoulderOf( 1 ) );
            Vector3       meet = ( shoulderOf( 1 ) + b ) * 0.5f;
            meet.y = ShoulderY - 0.44f;
            const float at = Embrace::contactAt( kind );
            if ( t > at )
                meet.y +=
                    0.035f * std::sin( 2.0f * Pi * 2.3f * ( t - at ) ) * ( 1.0f - rise( t, at + 1.0f, at + 1.4f ) );
            reachArm( p, s, meet, { 0.35f, -1.0f, -0.3f }, { -1.0f, 0.0f, 0.15f }, w );
        }
        else if ( role == 0 )
        {
            // The free hand on the partner's arm, above the elbow, for a moment.
            const float hold = rise( t, 0.45f, 0.85f ) * ( 1.0f - rise( t, length - 0.8f, length - 0.35f ) );
            reachArm( p, s, onPartner( partner, { -0.22f, 1.24f, 0.03f } ), { 0.6f, -1.0f, 0.0f },
                      { -0.5f, 0.0f, 1.0f }, w * hold );
        }
        break;
    case EmbraceE::SHOULDERS:
    {
        if ( s != arm ) break;
        // Behind the partner: the one's arm across the shoulders, the hand on the far shoulder blade; the other's round
        // the waist, the hand on the small of the back.
        const float far = selfInPartner( partner ).x > 0.0f ? -1.0f : 1.0f;   // the partner's side away from one
        if ( role == 0 )
            reachArm( p, s, onPartner( partner, { far * 0.08f, 1.37f, -0.12f } ), { 0.3f, -0.3f, -1.0f },
                      { 0.0f, -0.3f, 1.0f }, w );
        else
            reachArm( p, s, onPartner( partner, { far * 0.03f, 1.10f, -0.13f } ), { 0.2f, -1.0f, -0.6f },
                      { -0.3f, 0.0f, 1.0f }, w );
        break;
    }
    }
}

/**
 * @brief The upper body's part at a weight (trunkTo() and planOf() weigh it).
 * @param[in,out] p        the posture
 * @param[in]     kind     the gesture
 * @param[in]     role     0 or 1
 * @param[in]     t        seconds since the start
 * @param[in]     partner  the partner's frame in one's own
 * @param[in]     w        the weight
 */
void trunkWith( BodyPlanS &p, EmbraceE kind, int role, float t, const Matrix &partner, float w )
{
    const Vector3 q = partnerAt( partner );
    const float   toward = clip( std::atan2( q.x, std::max( q.z, 0.05f ) ), -1.2f, 1.2f );   // the partner's way
    switch ( kind )
    {
    case EmbraceE::HUG:
        // Leaning into it, the head beside the partner's (each to its right), rocking a little together.
        p.m_lean += 0.12f * w;
        p.m_look = lerpf( p.m_look, -0.55f, w );
        p.m_tilt += -0.08f * w;
        p.m_nod += 0.06f * w;
        p.m_side += 0.05f * std::sin( 2.0f * Pi * 0.55f * t ) * ( role == 0 ? 1.0f : -1.0f ) * w;
        if ( role == 0 ) p.m_shrug[0] += 0.08f * w, p.m_shrug[1] += 0.08f * w;
        break;
    case EmbraceE::HIGH_FIVE:
    {
        // Turned to the partner, the eyes on the hands, the chin up for the slap.
        const float at = Embrace::contactAt( kind );
        const float slap = rise( t, at - 0.25f, at ) * ( 1.0f - rise( t, at + 0.2f, at + 0.6f ) );
        p.m_twist += 0.45f * clip( toward, -0.9f, 0.9f ) * w;
        p.m_look += 0.35f * clip( toward, -0.9f, 0.9f ) * w;
        p.m_nod += -0.25f * slap * w;
        p.m_lean += -0.05f * w;
        break;
    }
    case EmbraceE::HANDSHAKE:
    {
        // A slight bow and a nod at the grip, then the eyes on the partner.
        const float at = Embrace::contactAt( kind );
        const float bow = rise( t, at - 0.1f, at + 0.25f ) * ( 1.0f - rise( t, at + 0.5f, at + 1.0f ) );
        p.m_lean += ( 0.08f + 0.08f * bow ) * w;
        p.m_nod += 0.22f * bow * w;
        p.m_look += 0.4f * clip( toward, -0.6f, 0.6f ) * w;
        break;
    }
    case EmbraceE::SHOULDERS:
        // Leaning into the partner a little, swaying together.
        p.m_side += ( q.x > 0.0f ? 0.06f : -0.06f ) * w;
        p.m_look += 0.12f * ( q.x > 0.0f ? 1.0f : -1.0f ) * w * std::sin( 0.7f * t );
        break;
    }
}

}   // namespace

float Embrace::gapOf( EmbraceE kind )
{
    switch ( kind )
    {
    case EmbraceE::HUG: return 0.38f;
    case EmbraceE::HIGH_FIVE: return 0.85f;
    case EmbraceE::HANDSHAKE: return 0.92f;
    case EmbraceE::SHOULDERS: return 0.50f;
    }
    return 0.8f;
}

float Embrace::contactAt( EmbraceE kind )
{
    switch ( kind )
    {
    case EmbraceE::HUG: return 0.5f;
    case EmbraceE::HIGH_FIVE: return 0.5f;
    case EmbraceE::HANDSHAKE: return 0.55f;
    case EmbraceE::SHOULDERS: return 0.6f;
    }
    return 0.5f;
}

float Embrace::weightAt( EmbraceE kind, float t, float length )
{
    const float in = kind == EmbraceE::HIGH_FIVE ? 0.3f : kind == EmbraceE::SHOULDERS ? 0.6f : 0.5f;
    const float out = kind == EmbraceE::HIGH_FIVE ? 0.45f : 0.5f;
    return rise( t, 0.0f, in ) * ( 1.0f - rise( t, length - out, length ) );
}

int Embrace::armOf( EmbraceE kind, const Matrix &partner )
{
    return armFor( kind, partnerAt( partner ) );
}

void Embrace::armTo( BodyPlanS &p, int s, EmbraceE kind, int role, float t, float length, const Matrix &partner )
{
    armWith( p, s, kind, role, t, length, partner, weightAt( kind, t, length ) );
}

void Embrace::trunkTo( BodyPlanS &p, EmbraceE kind, int role, float t, float length, const Matrix &partner,
                       float share )
{
    trunkWith( p, kind, role, t, partner, weightAt( kind, t, length ) * share );
}

BodyPlanS Embrace::planOf( EmbraceE kind, int role, float t, float length, const Matrix &partner )
{
    // (At full weight: pose() blends the whole of it in and out.)
    BodyPlanS p = standingPlan();
    trunkWith( p, kind, role, t, partner, 1.0f );
    for ( int s = 0; s < 2; ++s ) armWith( p, s, kind, role, t, length, partner, 1.0f );
    return p;
}

void Embrace::openHand( const SkinModel &m, std::vector<Transform> &P, int s, float w )
{
    const BodyRigS &br = bodyRig( m );
    if ( w <= 0.001f || !br.m_ok || static_cast<int>( P.size() ) != m.bones() ) return;
    const std::vector<Transform> &R = br.m_rest;
    const char                   *side = s == 0 ? "_l" : "_r";
    // Each joint from the knuckle out turned to stand to its parent as in the T-pose (the parents first: they carry
    // the joints beyond).
    for ( const char *finger : { "thumb", "index", "middle", "ring", "pinky" } )
        for ( int j = 1; j <= 3; ++j )
        {
            const int b = m.bone( std::string( finger ) + "_0" + std::to_string( j ) + side );
            if ( b < 0 ) continue;
            const int pb = m.parent( b );
            if ( pb < 0 ) continue;
            const Quaternion rel = QuaternionMultiply( QuaternionInvert( R[pb].rotation ), R[b].rotation );
            const Quaternion want = QuaternionMultiply( P[pb].rotation, rel );
            const Quaternion to = QuaternionSlerp( P[b].rotation, want, w );
            m.turn( P, b, QuaternionMultiply( to, QuaternionInvert( P[b].rotation ) ), P[b].translation );
        }
}

void Embrace::start( EmbraceE kind, int role, float length )
{
    m_on = true;
    m_kind = kind;
    m_role = role;
    m_length = std::max( length, 1.0f );
}

void Embrace::pose( const SkinModel &m, float t, const Matrix &partner, std::vector<Transform> &P )
{
    if ( !m_on ) return;
    const BodyRigS &br = bodyRig( m );
    if ( !br.m_ok || static_cast<int>( P.size() ) != m.bones() ) return;
    m_from = P;
    m_to = P;
    t = t > 0.0f ? t : 0.0f;
    const BodyPlanS p = planOf( m_kind, m_role, t, m_length, partner );
    poseBody( m, p, m_to, false );
    const float w = weightAt( m_kind, t, m_length );
    P = m_from;
    SkinModel::mix( P, m_to, w );
    m_to = P;
}

Matrix Embrace::carry( const Matrix &thing, int bone ) const
{
    if ( !m_on || bone < 0 || bone >= static_cast<int>( m_to.size() ) || m_from.size() != m_to.size() ) return thing;
    return carryOn( thing, m_from[bone], m_to[bone] );
}

Vector3 Embrace::carry( Vector3 p, int bone ) const
{
    if ( !m_on || bone < 0 || bone >= static_cast<int>( m_to.size() ) || m_from.size() != m_to.size() ) return p;
    return carryOn( p, m_from[bone], m_to[bone] );
}

void Embrace::cue( MotionCueS &cue ) const
{
    if ( !m_on ) return;
    cue.m_look = 0.0f;
    cue.m_hands[0] = cue.m_hands[1] = 1.0f;
}

}   // namespace coldgold
