/**
 * @file CrowdPose.cpp
 * @brief The crowd's clips: the animation library's standing, talking and phoning, and on top of its standing the
 *        arms set by hand (two-bone IK) for clapping, cheering, jumping, the flags, the banners and the wave.
 *
 * Every hand-made clip repeats on a beat that divides its length, so its loop closes; the far pictures show a few
 * frames of one beat (Crowd.h).
 *
 * @author Rene Weller
 */
#include "Crowd.h"

#include <map>

namespace coldgold
{

namespace
{

/** @brief The bones the crowd's poses move. */
struct RigS
{
    int   m_root = 0;                   ///< the root (everything hangs on it)
    int   m_spine = -1;                 ///< spine_03
    int   m_head = -1;                  ///< the head
    int   m_clavicle[2] = { -1, -1 };   ///< left, right
    int   m_upper[2] = { -1, -1 };      ///< upper arms
    int   m_lower[2] = { -1, -1 };      ///< forearms
    int   m_hand[2] = { -1, -1 };       ///< hands
    int   m_thigh[2] = { -1, -1 };      ///< thighs
    int   m_calf[2] = { -1, -1 };       ///< shins
    int   m_foot[2] = { -1, -1 };       ///< feet
    float m_shoulder = 1.455f;          ///< the shoulders' height in the rest pose (m)
};

/**
 * @param[in] m  a body
 * @return its bones (looked up once)
 */
const RigS &rigOf( const SkinModel &m )
{
    static std::map<const SkinModel *, RigS> rigs;
    auto                                     it = rigs.find( &m );
    if ( it != rigs.end() ) return it->second;
    RigS        r;
    const char *sfx[2] = { "_l", "_r" };
    r.m_root = std::max( m.bone( "root" ), 0 );
    r.m_spine = m.bone( "spine_03" );
    r.m_head = m.head();
    for ( int k = 0; k < 2; ++k )
    {
        const std::string s = sfx[k];
        r.m_clavicle[k] = m.bone( "clavicle" + s );
        r.m_upper[k] = m.bone( "upperarm" + s );
        r.m_lower[k] = m.bone( "lowerarm" + s );
        r.m_hand[k] = m.bone( "hand" + s );
        r.m_thigh[k] = m.bone( "thigh" + s );
        r.m_calf[k] = m.bone( "calf" + s );
        r.m_foot[k] = m.bone( "foot" + s );
    }
    if ( r.m_upper[0] >= 0 ) r.m_shoulder = m.bindPose( r.m_upper[0] ).translation.y;
    return rigs.emplace( &m, r ).first->second;
}

/**
 * @brief The turn that takes one frame of two directions onto another.
 * @param[in] a1  the first direction before
 * @param[in] a2  the second before (not along the first)
 * @param[in] b1  the first after
 * @param[in] b2  the second after
 * @return the turn
 */
Quaternion frameTurn( Vector3 a1, Vector3 a2, Vector3 b1, Vector3 b2 )
{
    const Vector3    n = Vector3Normalize( b1 );
    const Quaternion q1 = QuaternionFromVector3ToVector3( Vector3Normalize( a1 ), n );
    const Vector3    r = Vector3RotateByQuaternion( a2, q1 );
    const Vector3    p = Vector3Normalize( r - n * Vector3DotProduct( r, n ) );
    const Vector3    t = Vector3Normalize( b2 - n * Vector3DotProduct( b2, n ) );
    const float angle = std::atan2( Vector3DotProduct( Vector3CrossProduct( p, t ), n ), Vector3DotProduct( p, t ) );
    return QuaternionMultiply( QuaternionFromAxisAngle( n, angle ), q1 );
}

/**
 * @brief Turns a hand (and its fingers) so that it stands turned so from its rest pose.
 * @param[in]     m     the body
 * @param[in,out] pose  the pose
 * @param[in]     hand  the hand's bone
 * @param[in]     turn  the turn from the rest pose
 */
void orientHand( const SkinModel &m, std::vector<Transform> &pose, int hand, Quaternion turn )
{
    const Quaternion want = QuaternionMultiply( turn, m.bindPose( hand ).rotation );
    m.turn( pose, hand, QuaternionMultiply( want, QuaternionInvert( pose[hand].rotation ) ), pose[hand].translation );
}

/**
 * @brief An arm to a point (the elbow out and down).
 * @param[in]     m       the body
 * @param[in]     r       its bones
 * @param[in,out] pose    the pose
 * @param[in]     k       0 left, 1 right
 * @param[in]     target  where the hand goes (the model's space)
 */
void armTo( const SkinModel &m, const RigS &r, std::vector<Transform> &pose, int k, Vector3 target )
{
    const float side = k == 0 ? 1.0f : -1.0f;
    m.reach( pose, r.m_upper[k], r.m_lower[k], r.m_hand[k], target, { side, -0.6f, -0.35f } );
}

/**
 * @brief Both clavicles lifted (the shoulders go up with arms raised high).
 * @param[in]     m     the body
 * @param[in]     r     its bones
 * @param[in,out] pose  the pose
 * @param[in]     lift  0 .. 1
 */
void shrug( const SkinModel &m, const RigS &r, std::vector<Transform> &pose, float lift )
{
    for ( int k = 0; k < 2; ++k )
    {
        const float side = k == 0 ? 1.0f : -1.0f;
        if ( r.m_clavicle[k] < 0 ) continue;
        m.turn( pose, r.m_clavicle[k], QuaternionFromAxisAngle( { 0, 0, 1 }, side * 22.0f * DegToRad * lift ),
                pose[r.m_clavicle[k]].translation );
    }
}

/**
 * @brief The whole body up (a hop) with the feet kept on the ground while it crouches before.
 * @param[in]     m     the body
 * @param[in]     r     its bones
 * @param[in,out] pose  the pose
 * @param[in]     up    how far up (m; below zero: down, the knees bend)
 */
void hop( const SkinModel &m, const RigS &r, std::vector<Transform> &pose, float up )
{
    Vector3 feet[2];
    for ( int k = 0; k < 2; ++k ) feet[k] = pose[r.m_foot[k]].translation;
    m.shift( pose, r.m_root, { 0.0f, up, 0.0f } );
    if ( up >= 0.0f ) return;
    for ( int k = 0; k < 2; ++k )
        m.reach( pose, r.m_thigh[k], r.m_calf[k], r.m_foot[k], feet[k], { 0.0f, 0.0f, 1.0f } );
}

}   // namespace

void crowdPose( const SkinModel &m, const int clips[4], CrowdClipE clip, float time, std::vector<Transform> &pose )
{
    const RigS &r = rigOf( m );
    // The library's clips as they are.
    switch ( clip )
    {
    case CrowdClipE::CHAT: m.sample( clips[1], time, pose ); return;
    case CrowdClipE::FOLD: m.sample( clips[2], time, pose ); return;
    case CrowdClipE::CALL: m.sample( clips[3], time, pose ); return;
    default: m.sample( clips[0], time, pose ); break;
    }
    if ( clip == CrowdClipE::IDLE ) return;
    // The rest on the idle stance; sizes from the shoulders, so both bodies fit.
    const float   k = r.m_shoulder / 1.455f;
    const Vector3 chest = { 0.0f, r.m_shoulder - 0.17f * k, 0.0f };
    const float   tau = 2.0f * Pi;
    switch ( clip )
    {
    case CrowdClipE::CLAP:
    {
        // Hands together in front of the chest twice a second, the elbows out.
        const float beat = time / 0.5f, close = 0.5f - 0.5f * std::cos( beat * tau );
        const float gap = 0.035f + 0.16f * ( 1.0f - close );
        for ( int s = 0; s < 2; ++s )
            armTo( m, r, pose, s, chest + Vector3{ ( s == 0 ? 1.0f : -1.0f ) * gap, 0.04f * close * k, 0.30f * k } );
        return;
    }
    case CrowdClipE::CHEER:
    case CrowdClipE::JUMP:
    case CrowdClipE::WAVE:
    {
        float lift = 1.0f, beat = time / 0.625f;
        if ( clip == CrowdClipE::WAVE )
        {
            // Up in half a second, a moment at the top, down again.
            lift = smooth01( time / 0.45f ) * ( 1.0f - smooth01( ( time - 0.75f ) / 0.8f ) );
            beat = 0.0f;
            m.shift( pose, r.m_root, { 0.0f, 0.05f * lift, 0.0f } );
        }
        if ( clip == CrowdClipE::JUMP )
        {
            // A hop on every beat: down into the knees, off the ground, landing.
            const float s = std::sin( beat * tau );
            hop( m, r, pose, s > 0.0f ? 0.17f * s * k : 0.07f * s * k );
        }
        shrug( m, r, pose, lift );
        for ( int s = 0; s < 2; ++s )
        {
            const float   side = s == 0 ? 1.0f : -1.0f;
            const float   w = beat * tau + s * 1.3f;
            const Vector3 shoulder = pose[r.m_upper[s]].translation;
            const float   wave = clip == CrowdClipE::WAVE ? 0.0f : 1.0f;
            const Vector3 up = shoulder + Vector3{ side * ( 0.14f + 0.12f * std::sin( w ) * wave ), 0.52f * k,
                                                   0.06f + 0.05f * std::cos( w ) * wave };
            armTo( m, r, pose, s, Vector3Lerp( pose[r.m_hand[s]].translation, up, lift ) );
        }
        return;
    }
    case CrowdClipE::FILM:
    {
        // The phone held up before the eyes in landscape, panning a little after the action.
        const float   pan = std::sin( time / 2.5f * tau ) * 0.05f;
        const Vector3 eyes = pose[r.m_head].translation + Vector3{ 0.0f, 0.08f * k, 0.0f };
        armTo( m, r, pose, 1, eyes + Vector3{ -0.05f + pan, -0.03f, 0.30f * k } );
        orientHand( m, pose, r.m_hand[1], frameTurn( { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 } ) );
        armTo( m, r, pose, 0, eyes + Vector3{ 0.06f + pan, -0.07f, 0.27f * k } );
        return;
    }
    case CrowdClipE::FLAG_HOLD:
    case CrowdClipE::FLAG_WAVE:
    {
        Vector3 hand, pole;
        if ( clip == CrowdClipE::FLAG_HOLD )
        {
            // Upright before the chest, swaying a little.
            const float s = std::sin( time / 2.5f * tau );
            hand = chest + Vector3{ -0.10f, -0.10f * k, 0.26f * k };
            pole = Vector3Normalize( { 0.10f + 0.08f * s, 1.0f, 0.12f } );
        }
        else
        {
            // Swung over the head from side to side, the other arm up too.
            const float s = std::sin( time / 1.25f * tau );
            hand = pose[r.m_upper[1]].translation + Vector3{ -0.05f + 0.10f * s, 0.50f * k, 0.12f };
            pole = Vector3Normalize( { 0.95f * s, 1.0f, 0.15f } );
            shrug( m, r, pose, 0.6f );
            const Vector3 left = pose[r.m_upper[0]].translation + Vector3{ 0.16f, 0.48f * k, 0.08f };
            armTo( m, r, pose, 0, left + Vector3{ 0.0f, 0.0f, 0.05f * std::cos( time / 1.25f * tau ) } );
        }
        armTo( m, r, pose, 1, hand );
        // The fist round the pole: the thumb along it, the palm to the body's left.
        const Vector3 palm = Vector3Normalize( Vector3CrossProduct( pole, { 0.0f, 0.0f, 1.0f } ) );
        orientHand( m, pose, r.m_hand[1], frameTurn( { 0, 0, 1 }, { 0, -1, 0 }, pole, palm ) );
        return;
    }
    case CrowdClipE::HOLD2:
    case CrowdClipE::RAISE2:
    {
        // Both hands keep their rest turn, so the banner between them hangs straight; held before the chest, or
        // over the head swaying from side to side.
        Vector3 l, rr;
        if ( clip == CrowdClipE::HOLD2 )
        {
            const float bob = 0.02f * std::sin( time / 2.5f * tau );
            l = chest + Vector3{ 0.30f * k, -0.05f * k + bob, 0.30f * k };
            rr = chest + Vector3{ -0.30f * k, -0.05f * k + bob, 0.30f * k };
        }
        else
        {
            const float s = std::sin( time / 1.25f * tau );
            shrug( m, r, pose, 0.8f );
            const Vector3 top = { 0.12f * s, r.m_shoulder + 0.50f * k, 0.10f };
            l = top + Vector3{ 0.36f * k, 0.07f * s, 0.0f };
            rr = top + Vector3{ -0.36f * k, -0.07f * s, 0.0f };
        }
        armTo( m, r, pose, 0, l );
        armTo( m, r, pose, 1, rr );
        orientHand( m, pose, r.m_hand[0], QuaternionIdentity() );
        orientHand( m, pose, r.m_hand[1], QuaternionIdentity() );
        return;
    }
    default: return;
    }
}

}   // namespace coldgold
