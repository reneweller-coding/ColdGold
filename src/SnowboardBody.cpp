/**
 * @file SnowboardBody.cpp
 * @brief The snowboarder's body, board and clothes.
 * @author Rene Weller
 */
#include "SnowboardBody.h"

#include "Gear.h"

#include "MeshBuilder.h"

namespace coldgold
{

namespace
{

/**
 * @param[in] x  first axis
 * @param[in] y  second axis
 * @param[in] z  third axis
 * @param[in] p  place
 * @return the matrix of that frame
 */
Matrix frame( Vector3 x, Vector3 y, Vector3 z, Vector3 p )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

/**
 * @param[in] v  a vector
 * @return it normalized (up for a vanishing one)
 */
Vector3 unit( Vector3 v )
{
    return Vector3Length( v ) < 1e-5f ? Vector3{ 0.0f, 1.0f, 0.0f } : Vector3Normalize( v );
}

/** @brief How one grab looks: which hand, where on the board, how the board is pulled. */
struct GrabSpecS
{
    bool  m_front;   ///< the front hand (else the back one)
    float m_along;   ///< where along the board: +1 the nose .. -1 the tail
    float m_edge;    ///< across: +1 the toe edge, -1 the heel edge
    float m_roll;    ///< the board rolled by this (rad; heel edge up for above 0)
    float m_pitch;   ///< the nose up by this (rad)
    float m_lean;    ///< the chest leans back (negative) or forward
};

/**
 * @param[in] g  a grab
 * @return its spec
 */
GrabSpecS grabSpec( GrabE g )
{
    static const GrabSpecS specs[GrabCount] = {
        { true, 0.06f, -1.0f, 0.30f, 0.0f, 0.10f },     // melon
        { false, -0.04f, 1.0f, -0.28f, 0.0f, 0.10f },   // indy
        { false, -0.34f, -1.0f, 0.36f, -0.10f, 0.05f }, // stalefish
        { false, -0.92f, 0.0f, 0.0f, -0.42f, 0.0f },    // tail
        { true, 0.92f, 0.0f, 0.0f, 0.42f, 0.05f },      // nose
        { true, 0.14f, -1.0f, 0.48f, -0.06f, -0.22f }   // method: the board kicked out, the back arched
    };
    return specs[std::clamp( static_cast<int>( g ), 0, GrabCount - 1 )];
}

/**
 * @brief A board's colour at a place on its top.
 * @param[in] design  which graphics
 * @param[in] s       along the board, -1 tail .. 1 nose
 * @param[in] v       across, -1 .. 1
 * @return the colour
 */
Color boardTop( int design, float s, float v )
{
    const float as = std::fabs( s ), av = std::fabs( v );
    auto        band = []( float x, float period, float width ) { return std::fmod( std::fabs( x ), period ) < width; };
    switch ( design )
    {
    case 0:
    {
        // Sunburst: orange, chevrons of yellow pointing at the nose, a white tail and nose, a cream stripe down the middle.
        Color c = { 238, 98, 28, 255 };
        if ( band( av * 0.9f - s * 1.7f, 0.55f, 0.20f ) ) c = { 255, 206, 44, 255 };
        if ( av < 0.07f ) c = { 252, 240, 214, 255 };
        if ( as > 0.88f ) c = { 250, 246, 238, 255 };
        return c;
    }
    case 1:
    {
        // Wave: deep blue with turquoise bands that ripple across, white tips.
        Color c = { 22, 62, 166, 255 };
        if ( band( s * 5.2f + std::sin( v * 3.0f ) * 0.9f, 1.0f, 0.34f ) ) c = { 40, 200, 214, 255 };
        if ( as > 0.90f ) c = { 244, 248, 252, 255 };
        return c;
    }
    case 2:
    {
        // Mint with a dark checker band between the feet and a magenta edge line.
        Color c = { 122, 226, 184, 255 };
        const int check = ( static_cast<int>( std::floor( s * 7.0f ) ) + static_cast<int>( std::floor( v * 2.4f ) ) ) & 1;
        if ( as < 0.52f && check ) c = { 30, 96, 96, 255 };
        if ( av > 0.86f ) c = { 224, 52, 138, 255 };
        return c;
    }
    default:
    {
        // Night shards: near black with magenta and cyan diagonals.
        Color c = { 22, 24, 34, 255 };
        const float d = s * 2.6f + v * 1.1f;
        if ( band( d, 1.0f, 0.16f ) ) c = { 232, 44, 142, 255 };
        else if ( band( d + 0.5f, 1.0f, 0.10f ) ) c = { 40, 222, 240, 255 };
        if ( as > 0.93f ) c = { 236, 236, 242, 255 };
        return c;
    }
    }
}

/**
 * @brief A board, 1.56 m, nose towards +x: a gentle sidecut, the tips rocked up and rounded, the graphics on its top, a dark
 *        base and bright edges, two bindings' mounts left to draw separately.
 * @param[in] design  which graphics
 * @return the mesh
 */
Mesh buildBoard( int design )
{
    MeshBuilder mb;
    const int   n = 40, m = 6;
    const float half = 0.78f, thick = 0.014f;
    auto        width = [&]( float s )
    {
        const float as = std::fabs( s );
        float       w = 0.131f + 0.012f * std::cos( s * Pi * 1.7f ) * 0.0f + 0.014f * ( as * as );
        if ( as > 0.93f ) w *= std::sqrt( std::max( 0.0f, 1.0f - ( as - 0.93f ) / 0.0715f ) );
        return w;
    };
    auto rocker = [&]( float s )
    {
        const float as = std::fabs( s );
        return as < 0.62f ? 0.0f : 0.075f * std::pow( ( as - 0.62f ) / 0.38f, 2.0f );
    };
    const Color edge = { 196, 202, 212, 255 }, base = { 26, 28, 34, 255 };
    for ( int i = 0; i < n; ++i )
    {
        const float s0 = -1.0f + 2.0f * static_cast<float>( i ) / n, s1 = -1.0f + 2.0f * static_cast<float>( i + 1 ) / n;
        const float x0 = s0 * half, x1 = s1 * half, y0 = rocker( s0 ), y1 = rocker( s1 ), w0 = width( s0 ), w1 = width( s1 );
        for ( int j = 0; j < m; ++j )
        {
            const float v0 = -1.0f + 2.0f * static_cast<float>( j ) / m, v1 = -1.0f + 2.0f * static_cast<float>( j + 1 ) / m;
            const Color c = boardTop( design, 0.5f * ( s0 + s1 ), 0.5f * ( v0 + v1 ) );
            mb.quad( { x0, y0 + thick, v1 * w0 }, { x1, y1 + thick, v1 * w1 }, { x1, y1 + thick, v0 * w1 }, { x0, y0 + thick, v0 * w0 }, c );
        }
        // The base and the two edges (each face counter-clockwise seen from outside: the top up, the base down).
        mb.quad( { x0, y0, -w0 }, { x1, y1, -w1 }, { x1, y1, w1 }, { x0, y0, w0 }, base );
        mb.quad( { x1, y1, w1 }, { x1, y1 + thick, w1 }, { x0, y0 + thick, w0 }, { x0, y0, w0 }, edge );
        mb.quad( { x1, y1 + thick, -w1 }, { x1, y1, -w1 }, { x0, y0, -w0 }, { x0, y0 + thick, -w0 }, edge );
    }
    // The tips' round ends.
    mb.quad( { half, rocker( 1.0f ) + thick, 0.01f }, { half, rocker( 1.0f ), 0.01f }, { half, rocker( 1.0f ), -0.01f },
             { half, rocker( 1.0f ) + thick, -0.01f }, edge );
    return mb.build();
}

/**
 * @brief A binding: the base plate on its disc (the screws' ring), the heel cup round the back of the boot, the
 *        highback curving up behind the calf, a padded ankle strap and a toe cap over the boot, each with its ratchet.
 * @return the mesh (the foot at the origin, toe edge towards +z, heel towards -z)
 */
Mesh buildBinding()
{
    MeshBuilder mb;
    const Color dark = { 34, 36, 44, 255 }, strap = { 60, 64, 76, 255 }, pad = { 46, 48, 58, 255 };
    const Color accent = { 240, 240, 244, 255 }, metal = { 176, 180, 190, 255 };
    // The base plate and its disc.
    mb.box( { 0.0f, 0.016f, 0.0f }, { 0.088f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.118f }, dark );
    mb.frustum( { 0.0f, 0.020f, 0.0f }, 0.006f, 0.058f, 0.056f, 14, strap, strap, true );
    // The heel cup and the highback: a curved shell round the back of the boot (about the heel's middle), rising
    // and leaning back, a stripe down its middle.
    const Vector3 heel = { 0.0f, 0.0f, -0.03f };
    constexpr int Seg = 8;
    auto          shell = [&]( float phi, float y )
    {
        const float r = 0.095f + 0.02f * y;   // a little wider up the calf
        return heel + Vector3{ std::sin( phi ) * r, y, -std::cos( phi ) * r - 0.2f * y };
    };
    for ( int i = 0; i < Seg; ++i )
    {
        // From the inner side (-90 degrees) round the back (0) to the outer side; the sides low (the heel cup), the
        // middle high (the highback).
        const float   f0 = -0.5f * Pi + Pi * static_cast<float>( i ) / Seg, f1 = -0.5f * Pi + Pi * static_cast<float>( i + 1 ) / Seg;
        const float   h0 = 0.06f + 0.18f * std::pow( std::cos( f0 ), 1.5f ), h1 = 0.06f + 0.18f * std::pow( std::cos( f1 ), 1.5f );
        const Vector3 out = { std::sin( 0.5f * ( f0 + f1 ) ), 0.0f, -std::cos( 0.5f * ( f0 + f1 ) ) };
        const Color   c = i == Seg / 2 || i == Seg / 2 - 1 ? accent : dark;
        mb.quadFacing( shell( f0, 0.02f ), shell( f1, 0.02f ), shell( f1, h1 ), shell( f0, h0 ), out, c );
        mb.quadFacing( shell( f0, 0.02f ), shell( f1, 0.02f ), shell( f1, h1 ), shell( f0, h0 ), out * -1.0f, pad );
    }
    // The ankle strap over the instep: padded, arched over the boot, its ratchet on the outside.
    for ( int i = 0; i < 6; ++i )
    {
        const float a0 = Pi * static_cast<float>( i ) / 6.0f, a1 = Pi * static_cast<float>( i + 1 ) / 6.0f;
        auto at = [&]( float a, float dz ) { return Vector3{ std::cos( a ) * 0.075f, 0.055f + std::sin( a ) * 0.06f, 0.0f + dz }; };
        const Vector3 n = { std::cos( 0.5f * ( a0 + a1 ) ), std::sin( 0.5f * ( a0 + a1 ) ), 0.0f };
        mb.quadFacing( at( a0, -0.04f ), at( a1, -0.04f ), at( a1, 0.04f ), at( a0, 0.04f ), n, strap );
        mb.quadFacing( at( a0, -0.04f ), at( a1, -0.04f ), at( a1, 0.04f ), at( a0, 0.04f ), n * -1.0f, pad );
    }
    mb.box( { 0.076f, 0.07f, 0.0f }, { 0.006f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.012f }, metal );
    // The toe cap over the boot's front, its ratchet.
    for ( int i = 0; i < 6; ++i )
    {
        const float a0 = Pi * static_cast<float>( i ) / 6.0f, a1 = Pi * static_cast<float>( i + 1 ) / 6.0f;
        auto at = [&]( float a, float dz ) { return Vector3{ std::cos( a ) * 0.07f, 0.03f + std::sin( a ) * 0.035f, 0.125f + dz - 0.02f * std::sin( a ) }; };
        const Vector3 n = Vector3Normalize( Vector3{ std::cos( 0.5f * ( a0 + a1 ) ), std::sin( 0.5f * ( a0 + a1 ) ), 0.35f } );
        mb.quadFacing( at( a0, -0.02f ), at( a1, -0.02f ), at( a1, 0.02f ), at( a0, 0.02f ), n, strap );
        mb.quadFacing( at( a0, -0.02f ), at( a1, -0.02f ), at( a1, 0.02f ), at( a0, 0.02f ), n * -1.0f, pad );
    }
    mb.box( { 0.072f, 0.04f, 0.115f }, { 0.005f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.01f }, metal );
    return mb.build();
}

}   // namespace

BoardPoseS poseOf( const BoardLookS &l )
{
    BoardPoseS p;
    p.m_goofy = l.m_goofy;
    const float side = l.m_goofy ? -1.0f : 1.0f;   // +1: the nose is on the left
    const float g = clampf( l.m_grab, 0.0f, 1.0f );
    const GrabSpecS spec = grabSpec( l.m_grabKind );

    // The board: rolled, pitched, lifted by the grab.
    const float roll = l.m_roll + spec.m_roll * g;
    const float pitch = ( l.m_pitch + spec.m_pitch * g ) * side;
    const Matrix R = MatrixMultiply( MatrixRotateX( roll ), MatrixRotateZ( pitch ) );
    p.m_boardUp = unit( Vector3Transform( { 0.0f, 1.0f, 0.0f }, R ) );
    p.m_boardToe = unit( Vector3Transform( { 0.0f, 0.0f, 1.0f }, R ) );
    p.m_boardAt = { 0.0f, 0.03f + l.m_lift + 0.30f * g, 0.0f };
    const Vector3 a = Vector3CrossProduct( p.m_boardUp, p.m_boardToe );   // towards the left side of the rider
    const Vector3 n = a * side;                                           // the nose
    for ( int s = 0; s < 2; ++s ) p.m_foot[s] = p.m_boardAt + a * ( s == 0 ? 0.27f : -0.27f ) + p.m_boardUp * 0.115f;

    // The hips sink and go back as the knees bend.
    const float flex = clampf( l.m_flex, 0.0f, 1.0f );
    p.m_pelvis = { 0.0f, lerpf( 0.88f, 0.52f, flex ) + 0.10f * g, lerpf( -0.03f, -0.14f, flex ) };
    p.m_lean = 0.14f + 0.40f * flex + l.m_lean + spec.m_lean * g;
    p.m_nod = -0.3f * p.m_lean;
    p.m_twist = l.m_twist * side * ( 1.0f - 0.6f * l.m_arms ) + l.m_wind;
    p.m_headTurn = l.m_headTurn * side;
    p.m_knee[0] = { 0.12f, 0.0f, 1.0f };
    p.m_knee[1] = { -0.12f, 0.0f, 1.0f };

    // The arms: out for balance, in tight for a fast spin; one hand takes the board's edge for a grab.
    const float shoulder = p.m_pelvis.y + 0.40f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_hand[s] = { sg * lerpf( 0.60f, 0.30f, l.m_arms ), shoulder - lerpf( 0.02f, 0.06f, l.m_arms ), lerpf( 0.12f, 0.27f, l.m_arms ) };
        p.m_elbow[s] = { sg * 0.7f, -0.4f, -0.5f };
        if ( l.m_fall ) p.m_hand[s] = { sg * 0.70f, shoulder + 0.10f, -0.25f };
    }
    // Wound up against a spin (or leading it off the lip): the arms swing round with the shoulders, a little further.
    if ( std::fabs( l.m_wind ) > 1e-3f && !l.m_fall )
    {
        const Matrix  turn = MatrixRotateY( 1.3f * l.m_wind );
        const Vector3 pivot = { 0.0f, shoulder, p.m_pelvis.z };
        for ( int s = 0; s < 2; ++s )
        {
            p.m_hand[s] = pivot + Vector3Transform( p.m_hand[s] - pivot, turn );
            p.m_elbow[s] = Vector3Transform( p.m_elbow[s], turn );
        }
    }
    const int   gi = spec.m_front == ( side > 0.0f ) ? 0 : 1;   // the left hand is the front one for a regular rider
    // The wrist just outside the edge the hand takes (or over the tip), the fingers down round it, the palm against
    // it: the fist closes under the edge.
    Vector3 target, inward;
    if ( spec.m_edge != 0.0f )
    {
        target = p.m_boardAt + n * ( spec.m_along * 0.78f ) + p.m_boardToe * ( spec.m_edge * 0.175f ) + p.m_boardUp * 0.05f;
        inward = p.m_boardToe * -spec.m_edge;
    }
    else
    {
        const float tip = spec.m_along > 0.0f ? 1.0f : -1.0f;
        target = p.m_boardAt + n * ( tip * 0.80f ) + p.m_boardUp * 0.13f;
        inward = n * -tip;
    }
    p.m_grabFingers = unit( p.m_boardUp * -0.85f + inward * 0.35f );
    p.m_grabPalm = inward;
    p.m_hand[gi] = Vector3Lerp( p.m_hand[gi], target, g );
    p.m_elbow[gi] = Vector3Lerp( p.m_elbow[gi], { gi == 0 ? 0.4f : -0.4f, -0.6f, -0.4f }, g );
    p.m_fist = 0.9f * smooth01( ( g - 0.1f ) / 0.5f );
    p.m_grabHand = g > 0.1f ? gi : -1;

    if ( l.m_fall )
    {
        // Sprawled: hips low and back, the chest thrown back, the board flung off to one side.
        p.m_pelvis = { 0.0f, 0.34f, -0.22f };
        p.m_lean = -0.55f;
        p.m_nod = 0.2f;
        p.m_twist = 0.0f;
        p.m_headTurn = 0.0f;
    }
    return p;
}

BoardPoseS mixBoardPose( const BoardPoseS &a, const BoardPoseS &b, float t )
{
    t = clampf( t, 0.0f, 1.0f );
    BoardPoseS p;
    p.m_pelvis = Vector3Lerp( a.m_pelvis, b.m_pelvis, t );
    p.m_lean = lerpf( a.m_lean, b.m_lean, t );
    p.m_side = lerpf( a.m_side, b.m_side, t );
    p.m_twist = lerpf( a.m_twist, b.m_twist, t );
    p.m_nod = lerpf( a.m_nod, b.m_nod, t );
    p.m_headTurn = lerpf( a.m_headTurn, b.m_headTurn, t );
    p.m_fist = lerpf( a.m_fist, b.m_fist, t );
    p.m_boardAt = Vector3Lerp( a.m_boardAt, b.m_boardAt, t );
    p.m_boardUp = unit( Vector3Lerp( a.m_boardUp, b.m_boardUp, t ) );
    p.m_boardToe = unit( Vector3Lerp( a.m_boardToe, b.m_boardToe, t ) );
    p.m_goofy = t < 0.5f ? a.m_goofy : b.m_goofy;
    p.m_grabHand = t < 0.5f ? a.m_grabHand : b.m_grabHand;
    p.m_grabFingers = t < 0.5f ? a.m_grabFingers : b.m_grabFingers;
    p.m_grabPalm = t < 0.5f ? a.m_grabPalm : b.m_grabPalm;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_foot[s] = Vector3Lerp( a.m_foot[s], b.m_foot[s], t );
        p.m_knee[s] = unit( Vector3Lerp( a.m_knee[s], b.m_knee[s], t ) );
        p.m_hand[s] = Vector3Lerp( a.m_hand[s], b.m_hand[s], t );
        p.m_elbow[s] = unit( Vector3Lerp( a.m_elbow[s], b.m_elbow[s], t ) );
    }
    return p;
}

void SnowboardBody::load()
{
    if ( m_ready ) return;
    for ( int d = 0; d < BoardDesigns; ++d ) m_boards[d] = buildBoard( d );
    m_binding = buildBinding();
    m_goggles = gearGoggles();
    MeshBuilder mb;
    mb.frustum( { 0, 0, 0 }, 1.0f, 1.0f, 1.0f, 12, WHITE, WHITE, true );
    m_tube = mb.build();
    MeshBuilder mc;
    mc.frustum( { 0, 0, 0 }, 1.0f, 1.0f, 0.78f, 12, WHITE, WHITE, true );
    m_cone = mc.build();
    m_ready = true;
}

void SnowboardBody::unload()
{
    if ( !m_ready ) return;
    for ( Mesh &b : m_boards ) UnloadMesh( b );
    UnloadMesh( m_binding );
    UnloadMesh( m_goggles );
    UnloadMesh( m_tube );
    UnloadMesh( m_cone );
    m_ready = false;
}

void SnowboardBody::update( const Figure &figure, int body, const BoardPoseS &p, const MotionCueS *cue )
{
    if ( !figure.ready() || !m_ready ) return;
    m_body = std::clamp( body, 0, 1 );
    const SkinModel &m = figure.body( m_body );
    BonesS          &b = m_rig[m_body];
    if ( !b.m_found )
    {
        b.m_pelvis = m.bone( "pelvis" );
        b.m_spine = m.bone( "spine_01" );
        b.m_spine2 = m.bone( "spine_02" );
        b.m_neck = m.bone( "neck_01" );
        b.m_head = m.head();
        const char *sfx[2] = { "_l", "_r" };
        for ( int s = 0; s < 2; ++s )
        {
            const std::string x = sfx[s];
            b.m_thigh[s] = m.bone( "thigh" + x );
            b.m_calf[s] = m.bone( "calf" + x );
            b.m_foot[s] = m.bone( "foot" + x );
            b.m_ball[s] = m.bone( "ball" + x );
            b.m_upper[s] = m.bone( "upperarm" + x );
            b.m_lower[s] = m.bone( "lowerarm" + x );
            b.m_hand[s] = m.bone( "hand" + x );
            const char *fingers[4] = { "index", "middle", "ring", "pinky" };
            for ( int f = 0; f < 4; ++f )
                for ( int k = 0; k < 3; ++k )
                    b.m_finger[s][f][k] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( k + 1 ) + x );
            for ( int k = 0; k < 3; ++k ) b.m_thumb[s][k] = m.bone( "thumb_0" + std::to_string( k + 1 ) + x );
        }
        b.m_found = true;
    }
    if ( b.m_pelvis < 0 || b.m_spine < 0 || b.m_neck < 0 ) return;
    const int tpose = figure.clip( m_body, "A_TPose" );
    m.sample( tpose >= 0 ? tpose : figure.idleClip( m_body ), 0.0f, m_posed );
    std::vector<Transform> &P = m_posed;
    m.shift( P, b.m_pelvis, p.m_pelvis - P[b.m_pelvis].translation );

    // The spine in two parts (a round back), the shoulders turned along the board, the head turned and nodded.
    const float lower = b.m_spine2 >= 0 ? 0.6f : 1.0f;
    {
        const float   l = p.m_lean * lower;
        const Vector3 now = Vector3Normalize( P[b.m_neck].translation - P[b.m_spine].translation );
        const Vector3 want = Vector3Normalize( { std::sin( p.m_side ), std::cos( l ) * std::cos( p.m_side ), std::sin( l ) * std::cos( p.m_side ) } );
        m.turn( P, b.m_spine, QuaternionFromVector3ToVector3( now, want ), P[b.m_spine].translation );
    }
    const int upperSpine = b.m_spine2 >= 0 ? b.m_spine2 : b.m_spine;
    if ( b.m_spine2 >= 0 )
        m.turn( P, b.m_spine2, QuaternionFromAxisAngle( { 1, 0, 0 }, p.m_lean * ( 1.0f - lower ) ), P[b.m_spine2].translation );
    {
        const Vector3 axis = Vector3Normalize( P[b.m_neck].translation - P[upperSpine].translation );
        m.turn( P, upperSpine, QuaternionFromAxisAngle( axis, p.m_twist ), P[upperSpine].translation );
    }
    if ( b.m_upper[0] >= 0 && b.m_upper[1] >= 0 )
    {
        const Vector3 lateral = Vector3Normalize( P[b.m_upper[0]].translation - P[b.m_upper[1]].translation );
        m.turn( P, b.m_neck, QuaternionFromAxisAngle( lateral, p.m_nod ), P[b.m_neck].translation );
        m.turn( P, b.m_neck, QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, p.m_headTurn - p.m_twist ), P[b.m_neck].translation );
    }

    // The board in the rider's frame: its nose a little towards the rider's left (regular) or right (goofy).
    const Vector3 u = unit( p.m_boardUp );
    const Vector3 t = unit( p.m_boardToe - u * Vector3DotProduct( p.m_boardToe, u ) );
    const Vector3 a = Vector3CrossProduct( u, t );
    const Vector3 nose = p.m_goofy ? a * -1.0f : a;
    m_boardAt = frame( nose, u, Vector3CrossProduct( nose, u ), p.m_boardAt );
    // The boots across the board, the front one turned a little to the nose, the back one a little to the tail.
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_thigh[s] < 0 || b.m_calf[s] < 0 || b.m_foot[s] < 0 ) continue;
        m.reach( P, b.m_thigh[s], b.m_calf[s], b.m_foot[s], p.m_foot[s], p.m_knee[s] );
        const bool    front = ( s == 0 ) == !p.m_goofy;
        const float   turn = front ? 0.26f : -0.16f;
        Vector3       f = t * std::cos( turn ) + nose * std::sin( turn );
        f = unit( f - u * Vector3DotProduct( f, u ) );
        if ( b.m_ball[s] >= 0 )
        {
            const Vector3 along = Vector3Normalize( f * 0.896f - u * 0.445f );
            const Vector3 now = Vector3Normalize( P[b.m_ball[s]].translation - P[b.m_foot[s]].translation );
            m.turn( P, b.m_foot[s], QuaternionFromVector3ToVector3( now, along ), P[b.m_foot[s]].translation );
        }
        const Vector3 ankle = P[b.m_foot[s]].translation;
        m_bindAt[s] = frame( Vector3CrossProduct( u, f ), u, f, ankle - u * 0.115f );
    }

    // The arms reach the hands; the fingers curl for a grab.
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_upper[s] < 0 || b.m_lower[s] < 0 || b.m_hand[s] < 0 ) continue;
        m.reach( P, b.m_upper[s], b.m_lower[s], b.m_hand[s], p.m_hand[s], p.m_elbow[s] );
        const int index = b.m_finger[s][0][0], middle = b.m_finger[s][1][0], pinky = b.m_finger[s][3][0];
        if ( s == p.m_grabHand && p.m_fist > 0.01f && index >= 0 && middle >= 0 && pinky >= 0 &&
             Vector3Length( p.m_grabFingers ) > 0.5f )
        {
            // The hand turned so its fingers go down round the edge and its palm lies against it (the curl below then
            // closes the fist under the edge), as far as the grab has come.
            const Vector3 hand = P[b.m_hand[s]].translation;
            const Vector3 f0 = unit( P[middle].translation - hand );
            const Vector3 t0 = unit( P[index].translation - P[pinky].translation );
            const float   sg = s == 0 ? -1.0f : 1.0f;   // the curl's sign: the palm is sg * (t x f)
            const Vector3 F = unit( p.m_grabFingers );
            Vector3       I = p.m_grabPalm - F * Vector3DotProduct( p.m_grabPalm, F );
            if ( Vector3Length( I ) > 1e-3f )
            {
                I = unit( I );
                const Vector3    T = unit( Vector3CrossProduct( F, I * sg ) );
                const Quaternion q1 = QuaternionFromVector3ToVector3( f0, F );
                Vector3          a1 = Vector3RotateByQuaternion( t0, q1 );
                a1 = unit( a1 - F * Vector3DotProduct( a1, F ) );
                const float ang = std::atan2( Vector3DotProduct( Vector3CrossProduct( a1, T ), F ), Vector3DotProduct( a1, T ) );
                const Quaternion q = QuaternionMultiply( QuaternionFromAxisAngle( F, ang ), q1 );
                m.turn( P, b.m_hand[s], QuaternionSlerp( QuaternionIdentity(), q, clampf( p.m_fist, 0.0f, 1.0f ) ), hand );
            }
        }
        if ( p.m_fist > 0.01f && index >= 0 && middle >= 0 && pinky >= 0 && s == p.m_grabHand )
        {
            const Vector3 across = Vector3Normalize( P[index].translation - P[pinky].translation );
            const float   sign = s == 0 ? -1.0f : 1.0f;
            const float   bend[3] = { 1.15f, 1.35f, 0.9f };
            for ( int f = 0; f < 4; ++f )
                for ( int k = 0; k < 3; ++k )
                {
                    const int j = b.m_finger[s][f][k];
                    if ( j >= 0 ) m.turn( P, j, QuaternionFromAxisAngle( across, sign * bend[k] * p.m_fist ), P[j].translation );
                }
        }
    }

    // Seated on the kiss and cry's bench (KissCry.h): the whole body sat down, the feet wide in the bindings, the board
    // carried along with the leading boot.
    if ( m_seated )
    {
        m_stance = P;
        poseBody( m, benchPlan( 0.115f, 0.27f ), P );
        for ( int s = 0; s < 2; ++s )
            if ( b.m_foot[s] >= 0 ) m_bindAt[s] = carryOn( m_bindAt[s], m_stance[b.m_foot[s]], P[b.m_foot[s]] );
        if ( b.m_foot[0] >= 0 && b.m_foot[1] >= 0 )
        {
            // The board flat on the floor under both boots, across before the bench (its nose as the stance has it).
            const Vector3 mid = ( P[b.m_foot[0]].translation + P[b.m_foot[1]].translation ) * 0.5f;
            const Vector3 ahead = { p.m_goofy ? -1.0f : 1.0f, 0.0f, 0.0f }, top = { 0.0f, 1.0f, 0.0f };
            m_boardAt = frame( ahead, top, Vector3CrossProduct( ahead, top ), { mid.x, 0.0f, mid.z } );
        }
    }

    // A real fall (Tumble.h) over the pose, on the rider's own slide: the board under both boots as the fall lays it,
    // the bindings on the boots.
    m_tumbling = cue && m_fallT >= 0.0f && m_fall.on() && !m_seated;
    if ( m_tumbling )
    {
        m_fall.at( m_fallT );
        m_fall.pose( m, P );
        m_boardAt = m_fall.board( p.m_goofy );
        for ( int s = 0; s < 2; ++s ) m_bindAt[s] = m_fall.carry( m_bindAt[s], b.m_foot[s] );
        m_fallAt = m_fall.frameAt( { cue->m_world.m12, cue->m_world.m13, cue->m_world.m14 } );
    }
    // The feelings after the run (Cheer.h) over the standing rider: the legs stay in the bindings, the board under
    // them (a hop lifts both).
    const bool cheering = !m_tumbling && m_cheerT >= 0.0f && m_cheer.on();
    if ( cheering )
    {
        m_cheer.pose( m, m_cheerT, P );
        const int lead = b.m_foot[0] >= 0 ? b.m_foot[0] : b.m_foot[1];
        if ( lead >= 0 ) m_boardAt = m_cheer.carry( m_boardAt, lead );
        for ( int s = 0; s < 2; ++s )
            if ( b.m_foot[s] >= 0 ) m_bindAt[s] = m_cheer.carry( m_bindAt[s], b.m_foot[s] );
    }

    // The motion layer: the feet stay in the bindings, a grabbing hand on the board. (The clothes, the helmet and the
    // centre of mass follow the pose it leaves.)
    if ( cue )
    {
        MotionCueS c = *cue;
        c.m_feet[0] = c.m_feet[1] = 1.0f;
        if ( p.m_grabHand >= 0 && p.m_grabHand < 2 )
            c.m_hands[p.m_grabHand] = std::max( c.m_hands[p.m_grabHand], p.m_fist );
        if ( m_tumbling ) m_fall.cue( c, m_fallAt );
        if ( cheering )
        {
            m_cheer.cue( c );
            c.m_hands[0] = c.m_hands[1] = 0.0f;
        }
        m_motion.apply( m, P, c );
    }

    // The loose clothes follow the joints: wide trousers, a boxy jacket, sleeves, cuffs.
    m_limbs.clear();
    auto joint = [&]( int bone ) { return bone >= 0 ? P[bone].translation : Vector3{ 0, 0, 0 }; };
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_thigh[s] < 0 || b.m_calf[s] < 0 || b.m_foot[s] < 0 ) continue;
        const Vector3 hip = joint( b.m_thigh[s] ), knee = joint( b.m_calf[s] ), ankle = joint( b.m_foot[s] );
        m_limbs.push_back( { hip + Vector3{ 0, 0.03f, 0 }, knee, 0.135f, 0, 1.0f } );
        m_limbs.push_back( { knee, ankle - u * 0.02f, 0.128f, 0, 1.0f } );
        m_limbs.push_back( { ankle + ( knee - ankle ) * 0.16f, ankle - u * 0.04f, 0.138f, 3, 1.0f } );   // the cuff over the boot
        if ( b.m_upper[s] < 0 || b.m_lower[s] < 0 || b.m_hand[s] < 0 ) continue;
        const Vector3 sh = joint( b.m_upper[s] ), el = joint( b.m_lower[s] ), wr = joint( b.m_hand[s] );
        m_limbs.push_back( { sh, el, 0.092f, 2, 1.0f } );
        m_limbs.push_back( { el, wr + ( el - wr ) * 0.1f, 0.082f, 2, 1.0f } );
    }
    {
        const Vector3 pelvis = joint( b.m_pelvis ), s1 = joint( b.m_spine ), s2 = joint( b.m_spine2 >= 0 ? b.m_spine2 : b.m_spine ), neck = joint( b.m_neck );
        const Vector3 down = Vector3Normalize( pelvis - s1 );
        m_limbs.push_back( { pelvis + down * 0.12f, s1, 0.215f, 1, 0.80f } );
        m_limbs.push_back( { s1, s2, 0.222f, 1, 0.82f } );
        m_limbs.push_back( { s2, neck + ( neck - s2 ) * 0.05f, 0.232f, 1, 0.78f } );
        m_limbs.push_back( { neck - ( neck - s2 ) * 0.05f, neck + Vector3{ 0, 0.07f, 0 }, 0.092f, 3, 1.0f } );   // the collar
    }

    // Helmet and goggles ride on the head.
    {
        const int        head = b.m_head;
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    hu = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    hf = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( hu, hf );
        const Vector3    centre = P[head].translation + hu * 0.10f + hf * 0.01f;
        m_helmetAt = frame( left, hu, hf, centre );   // (the shell turns with the head)
        m_gogglesAt = frame( left, hu, hf, centre + hf * 0.115f - hu * 0.02f );
    }

    // The centre of mass: the hips and the trunk carry most, the legs with the board a good share.
    Vector3 feet = { 0, 0, 0 }, hands = { 0, 0, 0 };
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_foot[s] >= 0 ) feet = feet + P[b.m_foot[s]].translation * 0.5f;
        if ( b.m_hand[s] >= 0 ) hands = hands + P[b.m_hand[s]].translation * 0.5f;
    }
    const Vector3 knees = b.m_calf[0] >= 0 && b.m_calf[1] >= 0 ? ( P[b.m_calf[0]].translation + P[b.m_calf[1]].translation ) * 0.5f : feet;
    m_com = P[b.m_pelvis].translation * 0.38f + P[b.m_neck].translation * 0.22f + P[b.m_head].translation * 0.06f + hands * 0.08f + knees * 0.14f + feet * 0.12f;
    m.skin( P, m_bones );
}

void SnowboardBody::draw( Renderer &r, const Figure &figure, const Matrix &at, const OutfitS &outfit, int design ) const
{
    if ( !figure.ready() || !m_ready || m_bones.empty() ) return;
    // A fall's own frame; the rider's height about the board (the loose clothes hide a build: none here).
    const Matrix     world = heightAbout( shown( at ), outfit.m_looks );
    const SkinModel &m = figure.body( m_body );
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC, outfit.m_layout, outfit.m_accent );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(), static_cast<int>( m_bones.size() ), world );
    }
    // The loose clothes: each a tube between two joints, a little wider than the limb inside.
    const Color parts[4] = { outfit.m_suitC, outfit.m_suitA, outfit.m_suitA, outfit.m_suitB };
    for ( const LimbS &l : m_limbs )
    {
        const Vector3 d = l.m_b - l.m_a;
        const float   len = Vector3Length( d );
        if ( len < 1e-3f ) continue;
        const Vector3 y = d / len;
        Vector3       x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
        x = Vector3Length( x ) < 1e-3f ? Vector3{ 1, 0, 0 } : Vector3Normalize( x );
        const Vector3 z = Vector3CrossProduct( x, y );
        const Matrix  local = frame( x * l.m_radius, y * len, z * ( l.m_radius * l.m_squash ), l.m_a );
        r.draw( l.m_part == 2 || l.m_part == 1 ? m_cone : m_tube, SurfaceE::PLAIN, MatrixMultiply( local, world ), parts[l.m_part] );
    }
    const Color base = { 255, 255, 255, 255 };
    r.draw( m_boards[std::clamp( design, 0, BoardDesigns - 1 )], SurfaceE::PLAIN, MatrixMultiply( m_boardAt, world ), base );
    for ( int s = 0; s < 2; ++s ) r.draw( m_binding, SurfaceE::PLAIN, MatrixMultiply( m_bindAt[s], world ), WHITE );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( m_helmetAt, world ), outfit.m_helmet );
    r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( gogglesOn( m_gogglesAt, 0.0f ), world ), outfit.m_skis );
}

SnowboardBody::ShotS SnowboardBody::shot() const
{
    ShotS s;
    s.m_bones = m_bones;
    s.m_limbs = m_limbs;
    s.m_body = m_body;
    s.m_boardAt = m_boardAt;
    s.m_bindAt[0] = m_bindAt[0];
    s.m_bindAt[1] = m_bindAt[1];
    s.m_helmetAt = m_helmetAt;
    s.m_gogglesAt = m_gogglesAt;
    s.m_tumbling = m_tumbling;
    s.m_fallAt = m_fallAt;
    return s;
}

void SnowboardBody::show( const ShotS &s )
{
    if ( s.m_bones.empty() ) return;
    m_bones = s.m_bones;
    m_limbs = s.m_limbs;
    m_body = s.m_body;
    m_boardAt = s.m_boardAt;
    m_bindAt[0] = s.m_bindAt[0];
    m_bindAt[1] = s.m_bindAt[1];
    m_helmetAt = s.m_helmetAt;
    m_gogglesAt = s.m_gogglesAt;
    m_tumbling = s.m_tumbling;
    m_fallAt = s.m_fallAt;
}

}   // namespace coldgold
