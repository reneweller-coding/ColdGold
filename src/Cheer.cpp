/**
 * @file Cheer.cpp
 * @brief The library of reactions after a run and their sequences.
 * @author Rene Weller
 */
#include "Cheer.h"

#include "MathUtil.h"

#include <raymath.h>

#include <cmath>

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

constexpr float Blend = 0.35f;    ///< one reaction blends into the next (s)
constexpr float Arrive = 0.45f;   ///< the first blends out of the sport's posture (s)

/** @brief Both hands on the hips, the elbows out. */
void handsOnHips( BodyPlanS &p )
{
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { -0.06f, -0.40f, 0.02f };
        p.m_elbow[s] = { 1.0f, 0.0f, -0.3f };
        p.m_palm[s] = { -1.0f, 0.0f, 0.0f };
    }
}

/** @brief Both arms up in a V, the hands a little forward. */
void armsUp( BodyPlanS &p, float t )
{
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.18f, 0.46f + 0.03f * std::sin( t * 11.0f + s * 1.7f ), 0.07f };
        p.m_elbow[s] = { 1.0f, 0.2f, -0.2f };
        p.m_palm[s] = { 0.0f, 0.0f, 1.0f };
        p.m_shrug[s] = 0.12f;
    }
}

/** @brief A clip of the motion library that plays a reaction. */
struct ClipPickS
{
    const char *m_name;   ///< the clip (null: the reaction is posed by hand)
    int         m_hand;   ///< the hand it is made for: 1 the right, -1 the left, 0 both or none
};

/**
 * @param[in] kind  the reaction
 * @param[in] var   which of its clips (from the seed)
 * @param[in] big   a win or a record (the exuberant ones are allowed)
 * @return the library's clip for it
 */
ClipPickS clipOf( CheerKindE kind, unsigned var, bool big )
{
    switch ( kind )
    {
    case CheerKindE::ARMS_UP: return { "Cheer_ArmsUp", 0 };
    case CheerKindE::FIST_PUMP: return { "Cheer_FistPump", 1 };
    case CheerKindE::HOP: return { "Cheer_JumpJoy", 0 };
    case CheerKindE::SKY: return { "Cheer_FistsSky", 0 };
    case CheerKindE::CLAP: return { "Clap_Loop", 0 };
    case CheerKindE::WAVE:
    {
        static const ClipPickS waves[4] = { { "Wave_Crowd", 1 }, { "Wave_Hello", 1 }, { "Wave_LeftHand", -1 }, { "Wave_BothArms", 0 } };
        return waves[var % ( big ? 4u : 3u )];
    }
    case CheerKindE::HEAD_DOWN: return { "Sad_HeadDown", 0 };
    case CheerKindE::SHRUG: return var % 2u ? ClipPickS{ "Shrug_Small", 0 } : ClipPickS{ "Shrug", 0 };
    default: return { nullptr, 0 };
    }
}

}   // namespace

BodyPlanS Cheer::planOf( CheerKindE kind, float t, float side, float &drop, float &hop )
{
    BodyPlanS p = standingPlan();
    drop = 0.0f;
    hop = 0.0f;
    const int a = side > 0.0f ? 1 : 0;         // the active arm
    const int o = 1 - a;                       // ... the other
    p.m_nod += 0.03f * std::sin( t * 1.9f );   // breathing
    switch ( kind )
    {
    case CheerKindE::ARMS_UP:
        // Both arms up, shaking with joy, the head back, bouncing on the knees.
        armsUp( p, t );
        p.m_lean = -0.08f;
        p.m_nod = -0.30f;
        drop = 0.03f + 0.04f * std::sin( t * 2.0f * Pi * 1.7f ) * ( 1.0f - rise( t, 2.0f, 2.6f ) );
        break;
    case CheerKindE::FIST_PUMP:
    {
        // A fist pumped down hard three times, the body going with it; then held up.
        const float ph = std::fmod( t, 0.6f ) / 0.6f;
        const float pump = t < 1.8f ? std::pow( std::sin( Pi * ph ), 2.0f ) : 0.0f;
        const float hold = rise( t, 1.7f, 2.1f );
        p.m_hand[a] = Vector3Lerp( Vector3Lerp( { 0.20f, 0.12f, 0.30f }, { 0.14f, -0.22f, 0.24f }, pump ),
                                   { 0.15f, 0.42f, 0.12f }, hold );
        p.m_elbow[a] = { 0.9f, -0.2f, -0.4f };
        p.m_palm[a] = { -1.0f, 0.0f, 0.0f };
        p.m_hand[o] = { 0.12f, -0.24f, 0.20f };
        p.m_elbow[o] = { 0.6f, -0.3f, -0.8f };
        p.m_lean = 0.10f + 0.18f * pump - 0.12f * hold;
        p.m_nod = -0.15f + 0.22f * pump - 0.15f * hold;
        p.m_twist = side * -0.10f * pump;
        drop = 0.02f + 0.07f * pump;
        break;
    }
    case CheerKindE::HOP:
    {
        // Twice a hop for joy: down into the knees, up off the snow, landed soft; the arms up all the while.
        armsUp( p, t );
        p.m_nod = -0.25f;
        if ( t < 1.8f )
        {
            const float c = std::fmod( t, 0.9f );
            const float crouch = rise( c, 0.0f, 0.22f ) * ( 1.0f - rise( c, 0.22f, 0.36f ) );
            const float air = c > 0.32f && c < 0.68f ? std::sin( Pi * ( c - 0.32f ) / 0.36f ) : 0.0f;
            const float land = rise( c, 0.66f, 0.74f ) * ( 1.0f - rise( c, 0.74f, 0.9f ) );
            drop = 0.15f * crouch + 0.11f * land - 0.04f * air;
            hop = 0.17f * air;
            p.m_lean = 0.25f * crouch + 0.15f * land - 0.10f * air;
        }
        break;
    }
    case CheerKindE::SKY:
        // Both fists high to the sky, the head back, the chest open.
        for ( int s = 0; s < 2; ++s )
        {
            p.m_hand[s] = { 0.06f, 0.50f, 0.14f };
            p.m_elbow[s] = { 1.0f, 0.0f, -0.1f };
            p.m_palm[s] = { -1.0f, 0.0f, 0.0f };
            p.m_shrug[s] = 0.15f;
        }
        p.m_lean = -0.15f;
        p.m_nod = -0.55f;
        drop = 0.02f;
        break;
    case CheerKindE::HELMET_JOY:
    {
        // The hands on the helmet: can it be? Then up with them.
        const float up = rise( t, 1.3f, 1.7f );
        BodyPlanS   h = p;
        for ( int s = 0; s < 2; ++s )
        {
            h.m_hand[s] = { -0.12f, 0.30f, 0.05f };
            h.m_elbow[s] = { 1.0f, 0.5f, 0.2f };
            h.m_palm[s] = { 0.0f, -1.0f, 0.0f };
        }
        h.m_nod = -0.25f;
        h.m_lean = -0.05f;
        BodyPlanS u = p;
        armsUp( u, t );
        u.m_nod = -0.35f;
        p = mixPlan( h, u, up );
        drop = 0.02f + 0.03f * up;
        break;
    }
    case CheerKindE::CLAP:
        // Clapping to the crowd, the head turning to them.
        for ( int s = 0; s < 2; ++s )
        {
            const float apart = 0.5f + 0.5f * std::cos( t * 2.0f * Pi * 2.3f );
            p.m_hand[s] = { -0.17f + 0.14f * apart, -0.06f, 0.33f };
            p.m_elbow[s] = { 0.8f, -0.4f, -0.4f };
            p.m_palm[s] = { -1.0f, 0.0f, 0.0f };
        }
        p.m_look = side * -0.30f * std::sin( t * 0.9f );
        p.m_nod = -0.05f;
        break;
    case CheerKindE::WAVE:
        // One arm up, the open hand waving, the head turned to the crowd.
        p.m_hand[a] = { 0.30f + 0.11f * std::sin( t * 2.0f * Pi * 2.0f ), 0.44f, 0.16f };
        p.m_elbow[a] = { 1.0f, 0.0f, -0.2f };
        p.m_palm[a] = { 0.0f, 0.0f, 1.0f };
        p.m_shrug[a] = 0.15f;
        p.m_look = side * -0.30f;
        p.m_nod = -0.08f;
        p.m_side = side * -0.05f;
        break;
    case CheerKindE::HEAD_DOWN:
        // The head down, the hands on the hips, breathing hard.
        handsOnHips( p );
        p.m_nod = 0.65f;
        p.m_lean = 0.22f + 0.03f * std::sin( t * 2.6f );
        p.m_round = 0.25f;
        drop = 0.02f;
        break;
    case CheerKindE::HELMET_SAD:
        // The hands on the helmet, the head shaking slowly.
        for ( int s = 0; s < 2; ++s )
        {
            p.m_hand[s] = { -0.12f, 0.28f, 0.06f };
            p.m_elbow[s] = { 1.0f, 0.3f, 0.3f };
            p.m_palm[s] = { 0.0f, -1.0f, 0.0f };
        }
        p.m_nod = 0.25f;
        p.m_lean = 0.10f;
        p.m_look = 0.28f * std::sin( t * 2.0f * Pi * 0.7f );
        break;
    case CheerKindE::SHRUG:
    {
        // The shoulders up, the palms open: what can you do.
        const float s = rise( t, 0.15f, 0.45f ) * ( 1.0f - rise( t, 1.2f, 1.7f ) );
        for ( int k = 0; k < 2; ++k )
        {
            p.m_hand[k] = Vector3Lerp( p.m_hand[k], { 0.22f, -0.22f, 0.26f }, s );
            p.m_elbow[k] = { 0.3f, -0.3f, -1.0f };
            p.m_palm[k] = Vector3Lerp( p.m_palm[k], { 0.0f, 1.0f, 0.2f }, s );
            p.m_shrug[k] = 0.28f * s;
        }
        p.m_tilt = 0.20f * s;
        p.m_nod = 0.15f - 0.25f * s;
        break;
    }
    case CheerKindE::POLE_TAP:
        // A pole's tip tapped on the snow before the skis, the head down.
        p.m_hand[a] = { 0.10f, -0.38f + 0.08f * std::fabs( std::sin( t * Pi * 2.2f ) ), 0.30f };
        p.m_elbow[a] = { 0.4f, -0.2f, -1.0f };
        p.m_palm[a] = { -1.0f, 0.0f, 0.0f };
        p.m_nod = 0.50f;
        p.m_lean = 0.20f;
        break;
    case CheerKindE::BOARD:
        // Looking up at the scoreboard, the hands on the hips, shifting a little.
        handsOnHips( p );
        p.m_nod = -0.28f;
        p.m_look = side * 0.45f;
        p.m_side = 0.03f * std::sin( t * 0.9f );
        break;
    }
    return p;
}

void Cheer::start( CheerResultE result, unsigned seed, bool poles, float wait, bool seated )
{
    m_on = true;
    m_seated = seated;
    m_result = result;
    // (Seated, the arm away from the coach: the kiss and cry has the athlete on the coach's left, KissCry.h.)
    m_side = seated ? -1.0f : ( seed / 7u ) % 2u ? 1.0f : -1.0f;
    m_var = seed / 13u;
    m_count = 0;
    auto add = [this]( CheerKindE k, float len )
    {
        if ( m_count < 3 )
        {
            m_seq[m_count] = k;
            m_len[m_count] = len;
            ++m_count;
        }
    };
    // (A reaction and the one held after it.)
    auto two = [&add]( CheerKindE first, float len, CheerKindE then )
    {
        add( first, len );
        add( then, 9.0f );
    };
    if ( wait > 0.0f ) add( CheerKindE::BOARD, wait );
    using K = CheerKindE;
    const unsigned pick = seed % 4u;
    switch ( result )
    {
    case CheerResultE::WIN:
        if ( pick == 0 )
            two( K::ARMS_UP, 2.2f, K::WAVE );
        else if ( pick == 1 )
            two( K::FIST_PUMP, 1.9f, K::ARMS_UP );
        else if ( pick == 2 )
            two( K::HOP, 1.9f, K::SKY );
        else
            two( K::HELMET_JOY, 2.4f, K::WAVE );
        break;
    case CheerResultE::RECORD:
        if ( pick == 0 || pick == 3 )
            two( K::HELMET_JOY, 2.4f, K::ARMS_UP );
        else if ( pick == 1 )
            two( K::SKY, 2.0f, K::WAVE );
        else
            two( K::HOP, 1.9f, K::ARMS_UP );
        break;
    case CheerResultE::PODIUM:
        if ( pick == 0 )
            two( K::FIST_PUMP, 1.9f, K::WAVE );
        else if ( pick == 1 )
            two( K::ARMS_UP, 1.8f, K::CLAP );
        else if ( pick == 2 )
            two( K::CLAP, 2.2f, K::WAVE );
        else
            two( K::FIST_PUMP, 1.9f, K::CLAP );
        break;
    case CheerResultE::GOOD:
        if ( pick == 0 )
            two( K::CLAP, 2.2f, K::WAVE );
        else if ( pick == 1 )
            two( K::FIST_PUMP, 1.9f, K::CLAP );
        else
            add( K::WAVE, 9.0f );
        break;
    case CheerResultE::POOR:
        if ( pick == 0 )
            two( K::HELMET_SAD, 2.4f, K::HEAD_DOWN );
        else if ( pick == 1 )
            two( K::SHRUG, 1.8f, K::HEAD_DOWN );
        else if ( pick == 2 && poles )
            two( K::POLE_TAP, 2.4f, K::HEAD_DOWN );
        else
            add( K::HEAD_DOWN, 9.0f );
        break;
    case CheerResultE::WAIT: add( K::BOARD, 30.0f ); break;
    }
}

void Cheer::reaction( const SkinModel &m, int i, float t, std::vector<Transform> &out, float &hop ) const
{
    const BodyRigS     &br = bodyRig( m );
    const Motion::RigS &g = br.m_rig;
    const CheerKindE    kind = m_seq[i];
    out = m_from;
    float     drop = 0.0f;
    hop = 0.0f;
    BodyPlanS plan;

    // The library's clip for it, if the body has it: its upper body, and the hips' sinking and rising for the legs.
    static thread_local std::vector<Transform> first, now;
    int  clipIndex = -1;
    bool mirrored = false;
    {
        const bool      big = m_result == CheerResultE::WIN || m_result == CheerResultE::RECORD;
        const ClipPickS pick = clipOf( kind, m_var, big );
        if ( pick.m_name ) clipIndex = m.clip( pick.m_name );
        if ( clipIndex >= 0 )
        {
            const float length = m.length( clipIndex );
            m.sample( clipIndex, length > 0.1f ? std::fmod( t, length ) : 0.0f, now );   // (the last one held plays again)
            m.sample( clipIndex, 0.0f, first );
            const float dy = now[g.m_pelvis].translation.y - first[g.m_pelvis].translation.y;
            const float lift = std::min( now[g.m_foot[0]].translation.y - first[g.m_foot[0]].translation.y,
                                         now[g.m_foot[1]].translation.y - first[g.m_foot[1]].translation.y );
            hop = clip( lift, 0.0f, 0.25f );
            drop = clip( hop - dy, -0.12f, 0.22f );
            // (A clip made for one hand shows the other by mirroring.)
            mirrored = pick.m_hand != 0 && ( pick.m_hand > 0 ) != ( m_side > 0.0f );
            if ( mirrored ) m.mirror( now );
        }
    }
    if ( clipIndex < 0 ) plan = planOf( kind, t, m_side, drop, hop );
    if ( m_seated ) drop = hop = 0.0f;   // (on a bench the legs stay as the sport has them)

    // The legs: the hips sink (or rise), the feet stay where the sport has them (lifted off the snow in a hop), the
    // knees bend to it.
    if ( std::fabs( drop ) > 1e-4f || hop > 1e-4f )
    {
        Vector3    ankle[2];
        Quaternion foot[2];
        for ( int s = 0; s < 2; ++s )
        {
            ankle[s] = out[g.m_foot[s]].translation + Vector3{ 0.0f, hop, 0.0f };
            foot[s] = out[g.m_foot[s]].rotation;
        }
        m.shift( out, g.m_pelvis, { 0.0f, hop - drop, 0.0f } );
        for ( int s = 0; s < 2; ++s )
        {
            const int th = g.m_thigh[s], ca = g.m_calf[s], ft = g.m_foot[s];
            if ( th < 0 || ca < 0 || ft < 0 ) continue;
            // The knee bends over the toes, the way the foot points on the snow (not the way the thigh leans: with the
            // hips over one foot both thighs lean one way, and both knees went that way).
            const int ball = m.bone( s == 0 ? "ball_l" : "ball_r" );
            Vector3   toes = ball >= 0 ? out[ball].translation - out[ft].translation : Vector3{ 0.0f, 0.0f, 1.0f };
            toes.y = 0.0f;
            if ( Vector3Length( toes ) < 1e-3f ) toes = { 0.0f, 0.0f, 1.0f };
            m.reach( out, th, ca, ft, ankle[s], Vector3Normalize( toes ) );
            m.turn( out, ft, QuaternionMultiply( foot[s], QuaternionInvert( out[ft].rotation ) ), out[ft].translation );
        }
    }
    // The upper body as the reaction has it.
    if ( clipIndex >= 0 )
        m.layer( out, now, 1.0f, 1.0f );
    else
        poseBody( m, plan, out, false );
}

void Cheer::pose( const SkinModel &m, float t, std::vector<Transform> &P )
{
    if ( !m_on || m_count == 0 ) return;
    const BodyRigS &br = bodyRig( m );
    if ( !br.m_ok || static_cast<int>( P.size() ) != m.bones() ) return;
    m_from = P;

    // Where the sequence is: the reaction now, blended out of the one before.
    t = t > 0.0f ? t : 0.0f;
    int   i = 0;
    float start = 0.0f;
    while ( i + 1 < m_count && t >= start + m_len[i] )
    {
        start += m_len[i];
        ++i;
    }
    float hop = 0.0f;
    reaction( m, i, t - start, m_to, hop );
    if ( i > 0 && t - start < Blend )
    {
        static thread_local std::vector<Transform> before;
        float                                      h0 = 0.0f;
        reaction( m, i - 1, t - start + m_len[i - 1], before, h0 );
        const float w = ease( ( t - start ) / Blend );
        SkinModel::mix( before, m_to, w );
        m_to = before;
        hop = lerpf( h0, hop, w );
    }
    m_hop = hop;
    // Out of the sport's posture at first.
    const float w = ease( t / Arrive );
    P = m_from;
    SkinModel::mix( P, m_to, w );
    m_to = P;
}

Matrix polePastHead( const Matrix &pole, float tip, Vector3 head, bool left )
{
    constexpr float Clear = 0.25f, Far = 1.3f;   // the helmet with a hand's width of air; the pole's length (m)
    const Vector3   grip = { pole.m12, pole.m13, pole.m14 };
    Vector3         dir = Vector3{ pole.m4, pole.m5, pole.m6 } * tip;
    if ( Vector3Length( dir ) < 1e-4f ) return pole;
    dir = Vector3Normalize( dir );
    const Vector3 to = head - grip;
    const float   along = clampf( Vector3DotProduct( to, dir ), 0.0f, Far );
    const Vector3 off = dir * along - to;   // from the head to the shaft's nearest point
    const float   d = Vector3Length( off );
    if ( along < 0.05f || d >= Clear ) return pole;
    // Straight through the middle: past it on the hand's own side, behind.
    const Vector3 side = Vector3Normalize( { left ? 1.0f : -1.0f, 0.3f, -0.4f } );
    const Vector3 away = Vector3Normalize( off + side * ( 0.25f * ( Clear - d ) ) );
    const Vector3 past = head + away * Clear - grip;
    if ( Vector3Length( past ) < 1e-3f ) return pole;
    Matrix r = MatrixMultiply( MatrixTranslate( -grip.x, -grip.y, -grip.z ),
                               QuaternionToMatrix( QuaternionFromVector3ToVector3( dir, Vector3Normalize( past ) ) ) );
    r = MatrixMultiply( r, MatrixTranslate( grip.x, grip.y, grip.z ) );
    return MatrixMultiply( pole, r );
}

Matrix Cheer::carry( const Matrix &thing, int bone ) const
{
    if ( !m_on || bone < 0 || bone >= static_cast<int>( m_to.size() ) || m_from.size() != m_to.size() ) return thing;
    return carryOn( thing, m_from[bone], m_to[bone] );
}

void Cheer::cue( MotionCueS &cue ) const
{
    if ( m_hop > 0.01f ) cue.m_feet[0] = cue.m_feet[1] = 0.0f;
    cue.m_look = 0.0f;
}

}   // namespace coldgold
