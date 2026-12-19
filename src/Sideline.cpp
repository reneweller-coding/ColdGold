/**
 * @file Sideline.cpp
 * @brief The people at the edge: their postures, their props, the flags' cloth.
 * @author Rene Weller
 */
#include "Sideline.h"

#include "MathUtil.h"
#include "Rng.h"

#include <raymath.h>
#include <rlgl.h>

#include <cmath>
#include <cstdlib>
#include <cstring>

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
 * @brief The standing clip of a coach: one of the library's people who wait, by their own phase.
 * @param[in] m  the body
 * @param[in] p  the person (the phase decides)
 * @return the clip, or -1 (the library is not there)
 */
int coachIdle( const SkinModel &m, float phase )
{
    static const char *names[4] = { "Idle_ArmsFolded_Loop", "Idle_Akimbo_Loop", "Idle_Cold_Loop", "Idle_HandsInPockets_Loop" };
    return m.clip( names[static_cast<int>( phase * 7.0f ) & 3] );
}

constexpr float PoseNear = 75.0f;      ///< posed within this distance of the camera (m)
constexpr float SeenFar = 150.0f;      ///< drawn within this (m)
constexpr float FlagLength = 1.9f;     ///< a flag's stick (m)
constexpr float ClothWide = 1.05f;     ///< its cloth: out from the stick (m) ...
constexpr float ClothHigh = 0.70f;     ///< ... down the stick (m)
constexpr int   ClothCols = 6;         ///< the cloth's points out from the stick
constexpr int   ClothRows = 4;         ///< ... down it
constexpr float SlipSpeed = 0.45f;     ///< a worker side-slips this fast (m/s) ...
constexpr float SlipStretch = 36.0f;   ///< ... this far, then waits

/** @brief The colours of the marshals' flags (a colour and a stripe). */
const Color FlagColours[4][2] = { { { 250, 200, 30, 255 }, { 240, 240, 240, 255 } },
                                  { { 210, 40, 40, 255 }, { 245, 245, 245, 255 } },
                                  { { 30, 90, 200, 255 }, { 250, 210, 40, 255 } },
                                  { { 40, 150, 70, 255 }, { 245, 245, 245, 255 } } };

/**
 * @brief A frame from three axes and an origin.
 * @param[in] x  first axis
 * @param[in] y  second
 * @param[in] z  third
 * @param[in] o  origin
 * @return the matrix
 */
Matrix frameOf( Vector3 x, Vector3 y, Vector3 z, Vector3 o )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = o.x, m.m13 = o.y, m.m14 = o.z;
    return m;
}

/**
 * @brief Builds a flag's cloth mesh: a grid of ClothCols x ClothRows points, both sides, striped.
 * @param[in] a  the colour
 * @param[in] b  the stripe's
 * @return the mesh (dynamic: its points are updated each frame)
 */
Mesh buildCloth( Color a, Color b )
{
    Mesh      m = {};
    const int points = ClothCols * ClothRows;
    const int quads = ( ClothCols - 1 ) * ( ClothRows - 1 );
    m.vertexCount = points * 2;
    m.triangleCount = quads * 4;
    m.vertices = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.normals = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.colors = static_cast<unsigned char *>( MemAlloc( 4 * m.vertexCount ) );
    m.indices = static_cast<unsigned short *>( MemAlloc( sizeof( unsigned short ) * 3 * m.triangleCount ) );
    for ( int side = 0; side < 2; ++side )
        for ( int j = 0; j < ClothRows; ++j )
            for ( int i = 0; i < ClothCols; ++i )
            {
                const int   v = side * points + j * ClothCols + i;
                const bool  stripe = j == 1 || j == 2 ? ( i >= 2 && i <= 3 ) : false;
                const Color c = stripe ? b : a;
                m.colors[v * 4 + 0] = c.r, m.colors[v * 4 + 1] = c.g, m.colors[v * 4 + 2] = c.b,
                                 m.colors[v * 4 + 3] = 255;
            }
    int t = 0;
    for ( int side = 0; side < 2; ++side )
        for ( int j = 0; j + 1 < ClothRows; ++j )
            for ( int i = 0; i + 1 < ClothCols; ++i )
            {
                const unsigned short o = static_cast<unsigned short>( side * points );
                const unsigned short p00 = static_cast<unsigned short>( o + j * ClothCols + i ), p10 = p00 + 1,
                                     p01 = static_cast<unsigned short>( p00 + ClothCols ), p11 = p01 + 1;
                const unsigned short tri[2][3] = { { p00, p01, p10 }, { p10, p01, p11 } };
                for ( int k = 0; k < 2; ++k )
                {
                    if ( side == 0 )
                        for ( int q = 0; q < 3; ++q ) m.indices[t * 3 + q] = tri[k][q];
                    else
                    {
                        m.indices[t * 3 + 0] = tri[k][0];
                        m.indices[t * 3 + 1] = tri[k][2];
                        m.indices[t * 3 + 2] = tri[k][1];
                    }
                    ++t;
                }
            }
    std::memset( m.vertices, 0, sizeof( float ) * 3 * m.vertexCount );
    std::memset( m.normals, 0, sizeof( float ) * 3 * m.vertexCount );
    UploadMesh( &m, true );
    return m;
}

}   // namespace

Sideline::~Sideline()
{
    unload();
}

void Sideline::unload()
{
    if ( !m_built ) return;
    UnloadMesh( m_stick );
    UnloadMesh( m_box );
    UnloadMesh( m_beanie );
    for ( PersonS &p : m_people )
        if ( p.m_cloth.vertexCount )
        {
            UnloadMesh( p.m_cloth );
            p.m_cloth = {};
        }
    m_built = false;
}

void Sideline::build()
{
    if ( m_built || !IsWindowReady() ) return;
    m_built = true;
    m_stick = GenMeshCylinder( 0.015f, 1.0f, 6 );
    m_box = GenMeshCube( 1.0f, 1.0f, 1.0f );
    m_beanie = GenMeshHemiSphere( 0.115f, 8, 12 );
}

void Sideline::add( SidelineE kind, Vector3 at, Vector3 faceTo, unsigned seed, Color jacket )
{
    PersonS p;
    Rng     rng( seed * 2654435761ull + 77u );
    p.m_kind = kind;
    p.m_home = p.m_at = at;
    p.m_rest = faceTo;
    p.m_yaw = std::atan2( faceTo.x - at.x, faceTo.z - at.z );
    p.m_phase = rng.range( 0.0f, 10.0f );
    p.m_body = rng.uniform() < 0.3f ? 1 : 0;
    p.m_jacket = jacket;
    const unsigned char dark = static_cast<unsigned char>( rng.range( 25.0f, 55.0f ) );
    p.m_trousers = { dark, dark, static_cast<unsigned char>( dark + 10 ), 255 };
    const Color hats[4] = { { 20, 20, 26, 255 }, jacket, { 230, 230, 235, 255 }, { 180, 30, 40, 255 } };
    p.m_hat = hats[rng.below( 4 )];
    const int f = rng.below( 4 );
    p.m_flag = FlagColours[f][0];
    p.m_flag2 = FlagColours[f][1];
    m_people.push_back( std::move( p ) );
}

BodyPlanS Sideline::planOf( PersonS &p, const SidelineCueS &cue ) const
{
    BodyPlanS   b = standingPlan();
    const float t = p.m_time + p.m_phase;
    b.m_nod += 0.03f * std::sin( t * 1.6f );
    switch ( p.m_kind )
    {
    case SidelineE::STARTER:
    {
        // At rest the hands behind the back; through the countdown the right arm up, the palm to the athlete; at the
        // go it sweeps down ahead, then rests.
        for ( int s = 0; s < 2; ++s )
        {
            b.m_hand[s] = { -0.04f, -0.40f, -0.14f };
            b.m_elbow[s] = { 0.6f, 0.0f, -1.0f };
            b.m_palm[s] = { 0.0f, 0.0f, -1.0f };
        }
        if ( cue.m_signal >= 0.0f && cue.m_signal < 1.0f )
        {
            const float up = clip( cue.m_signal * 4.0f, 0.0f, 1.0f );
            b.m_hand[1] = Vector3Lerp( b.m_hand[1], { 0.06f, 0.47f, 0.14f }, up );
            b.m_elbow[1] = { 1.0f, 0.0f, -0.2f };
            b.m_palm[1] = { 0.0f, 0.0f, 1.0f };
        }
        else if ( cue.m_signal >= 1.0f && cue.m_signal < 2.2f )
        {
            const float down = clip( ( cue.m_signal - 1.0f ) / 0.25f, 0.0f, 1.0f );
            const float back = clip( ( cue.m_signal - 1.6f ) / 0.6f, 0.0f, 1.0f );
            b.m_hand[1] = Vector3Lerp( Vector3Lerp( { 0.06f, 0.47f, 0.14f }, { 0.10f, -0.05f, 0.46f }, down ),
                                       b.m_hand[1], back );
            b.m_elbow[1] = { 0.6f, 0.0f, -0.6f };
            b.m_lean = 0.12f * down * ( 1.0f - back );
        }
        break;
    }
    case SidelineE::COACH:
        if ( cue.m_excite > 0.8f )
        {
            // A good run: both arms up.
            for ( int s = 0; s < 2; ++s )
            {
                b.m_hand[s] = { 0.18f, 0.46f + 0.03f * std::sin( t * 10.0f + s ), 0.08f };
                b.m_elbow[s] = { 1.0f, 0.2f, -0.2f };
                b.m_palm[s] = { 0.0f, 0.0f, 1.0f };
            }
            b.m_nod = -0.3f;
        }
        else if ( cue.m_excite > 0.25f )
        {
            // Clapping and shouting the athlete on, the hands cupped round the mouth now and then.
            const bool shout = std::fmod( t, 2.4f ) > 1.5f;
            for ( int s = 0; s < 2; ++s )
            {
                if ( shout )
                {
                    b.m_hand[s] = { -0.11f, 0.15f, 0.20f };
                    b.m_elbow[s] = { 1.0f, -0.2f, 0.2f };
                    b.m_palm[s] = { -1.0f, 0.0f, 0.3f };
                }
                else
                {
                    const float apart = 0.5f + 0.5f * std::cos( t * 2.0f * Pi * 2.4f );
                    b.m_hand[s] = { -0.17f + 0.14f * apart, -0.04f, 0.34f };
                    b.m_elbow[s] = { 0.8f, -0.4f, -0.4f };
                    b.m_palm[s] = { -1.0f, 0.0f, 0.0f };
                }
            }
            b.m_lean = shout ? 0.18f : 0.06f;
            b.m_nod = shout ? -0.12f : 0.0f;
        }
        else
        {
            // Waiting, the arms folded.
            for ( int s = 0; s < 2; ++s )
            {
                b.m_hand[s] = { -0.22f, -0.22f + 0.04f * s, 0.20f };
                b.m_elbow[s] = { 0.8f, -0.3f, 0.1f };
                b.m_palm[s] = { 0.0f, 1.0f, 0.0f };
            }
        }
        break;
    case SidelineE::FLAG:
    {
        // The stick in both hands before the chest, swung from side to side in long arcs (quicker when the athlete
        // comes); the hands go where the stick is.
        const float   rate = 2.0f + 1.6f * cue.m_excite;
        const float   a = 0.85f * std::sin( t * rate ) + 0.15f * std::sin( t * rate * 2.0f );
        const Vector3 base = { 0.0f, 1.08f, 0.32f };
        const Vector3 d = Vector3Normalize( { std::sin( a ), std::cos( a ), 0.25f } );
        const Vector3 high = base + d * 0.38f;
        b.m_handAt[0] = { high.x, high.y, high.z };    // the left hand high on the stick ...
        b.m_handAt[1] = { -base.x, base.y, base.z };   // ... the right one low (x out: mirrored)
        for ( int s = 0; s < 2; ++s )
        {
            b.m_handFix[s] = 1.0f;
            b.m_elbow[s] = { 0.8f, -0.4f, -0.2f };
            b.m_palm[s] = { s == 0 ? 1.0f : -1.0f, 0.0f, 0.0f };
        }
        b.m_twist = -0.25f * a;
        b.m_side = -0.08f * a;
        p.m_stickAt = frameOf( Vector3Normalize( Vector3CrossProduct( d, { 0.0f, 0.0f, 1.0f } ) ), d * FlagLength,
                               { 0.0f, 0.0f, 1.0f }, base - d * 0.30f );
        break;
    }
    case SidelineE::WORKER:
        // Side-slipping, the knees bent and the hips into the hill, a rake over the right shoulder.
        b.m_pelvis = { 0.0f, 0.84f, -0.06f };
        b.m_hipPitch = 0.25f;
        b.m_lean = 0.22f;
        for ( int s = 0; s < 2; ++s )
        {
            b.m_foot[s] = { 0.12f, 0.086f, 0.02f };
            b.m_knee[s] = { 0.1f, 0.0f, 1.0f };
        }
        b.m_hand[1] = { 0.02f, 0.10f, 0.05f };
        b.m_elbow[1] = { 0.6f, -1.0f, 0.0f };
        b.m_palm[1] = { -1.0f, 0.0f, 0.0f };
        b.m_hand[0] = { 0.10f, -0.30f, 0.20f };
        b.m_nod = 0.15f;
        // (The shaft from the right hand before the shoulder back up over it.)
        p.m_stickAt = frameOf( { 1.0f, 0.0f, 0.0f }, Vector3Normalize( { 0.02f, 0.45f, -0.9f } ) * 1.7f,
                               Vector3Normalize( { 0.0f, 0.9f, 0.45f } ), { -0.20f, 1.36f, 0.26f } );
        break;
    case SidelineE::SCOPE:
        if ( cue.m_excite > 0.8f )
        {
            // A clean series: up from the scope, clapping.
            for ( int s = 0; s < 2; ++s )
            {
                const float apart = 0.5f + 0.5f * std::cos( t * 2.0f * Pi * 2.2f );
                b.m_hand[s] = { -0.17f + 0.14f * apart, -0.02f, 0.34f };
                b.m_elbow[s] = { 0.8f, -0.4f, -0.4f };
                b.m_palm[s] = { -1.0f, 0.0f, 0.0f };
            }
            b.m_nod = -0.1f;
        }
        else
        {
            // Bent to the eyepiece, the knees a little bent, the head up level with the scope; one hand on its barrel,
            // the other turning the focus now and then.
            b.m_pelvis = { 0.0f, 0.90f, -0.10f };
            b.m_hipPitch = 0.30f;
            b.m_lean = 0.62f;
            b.m_round = 0.12f;
            b.m_nod = -0.55f;
            for ( int s = 0; s < 2; ++s )
            {
                b.m_knee[s] = { 0.12f, 0.0f, 1.0f };
                b.m_elbow[s] = { 0.7f, -0.6f, -0.2f };
                b.m_palm[s] = { -1.0f, 0.0f, 0.0f };
            }
            b.m_hand[0] = { -0.06f, -0.14f, 0.36f };
            b.m_hand[1] = { -0.04f, -0.12f + 0.015f * std::sin( t * 3.0f ), 0.30f };
        }
        break;
    case SidelineE::BENCH:
    {
        // On the bench beside the athlete. Waiting: leant forward, the forearms on the thighs, the hands together,
        // the eyes up at the board. The score in: a great one, both arms up and then a clap; a good one, clapping;
        // a poor one, the left hand on the athlete's shoulder and a nod.
        b = benchPlan();
        const float since = cue.m_signal;
        if ( since < 0.0f )
        {
            b.m_lean = 0.42f;
            b.m_round = 0.10f;
            b.m_nod = -0.55f + 0.05f * std::sin( t * 0.7f );
            for ( int s = 0; s < 2; ++s )
            {
                b.m_handAt[s] = { 0.03f, 0.66f, 0.40f + 0.02f * s };
                b.m_elbow[s] = { 0.7f, -0.6f, 0.1f };
                b.m_palm[s] = { -1.0f, 0.0f, 0.0f };
            }
        }
        else if ( cue.m_mood > 0.45f && since < 2.4f )
        {
            const float up = clip( since / 0.35f, 0.0f, 1.0f );
            b.m_lean = 0.10f - 0.12f * up;
            b.m_nod = -0.35f;
            for ( int s = 0; s < 2; ++s )
            {
                b.m_handFix[s] = 1.0f - up;
                b.m_hand[s] = { 0.18f, 0.46f + 0.03f * std::sin( t * 10.0f + s ), 0.08f };
                b.m_elbow[s] = { 1.0f, 0.2f, -0.2f };
                b.m_palm[s] = { 0.0f, 0.0f, 1.0f };
            }
        }
        else if ( cue.m_mood > -0.3f )
        {
            const float apart = 0.5f + 0.5f * std::cos( since * 2.0f * Pi * 2.2f );
            const float calm = clip( ( since - 4.0f ) / 1.0f, 0.0f, 1.0f );
            for ( int s = 0; s < 2; ++s )
            {
                b.m_handFix[s] = calm;
                b.m_hand[s] = { -0.17f + 0.14f * apart, -0.10f, 0.32f };
                b.m_elbow[s] = { 0.8f, -0.4f, -0.4f };
                b.m_palm[s] = { -1.0f, 0.0f, 0.0f };
            }
            b.m_nod = -0.10f;
        }
        else
        {
            const float reach = clip( since / 0.6f, 0.0f, 1.0f );
            b.m_handAt[0] = Vector3Lerp( b.m_handAt[0], { 0.45f, 1.00f, 0.02f }, reach );
            b.m_elbow[0] = { 0.3f, -0.4f, -0.8f };
            b.m_palm[0] = { 0.0f, -1.0f, 0.0f };
            b.m_side = 0.10f * reach;
            b.m_look = 0.45f * reach;
            b.m_nod = 0.15f + 0.08f * std::sin( since * 3.0f ) * ( 1.0f - clip( since - 1.5f, 0.0f, 1.0f ) );
        }
        break;
    }
    }
    return b;
}

void Sideline::update( const Figure &figure, const SidelineCueS &cue, Vector3 camera, float dt )
{
    if ( m_people.empty() || !figure.ready() ) return;
    build();
    for ( size_t k = 0; k < m_people.size(); ++k )
    {
        PersonS &p = m_people[k];
        p.m_time += dt;
        // The workers side-slip down their stretch between the runs; back at the top when nobody looks.
        if ( p.m_kind == SidelineE::WORKER )
        {
            Vector3 down = p.m_rest - p.m_home;
            down.y = 0.0f;
            down = Vector3Length( down ) > 1e-3f ? Vector3Normalize( down ) : Vector3{ 1.0f, 0.0f, 0.0f };
            if ( cue.m_between && p.m_slid < SlipStretch ) p.m_slid += SlipSpeed * dt;
            if ( p.m_slid >= SlipStretch && Vector3Distance( camera, p.m_at ) > 90.0f &&
                 Vector3Distance( camera, p.m_home ) > 90.0f )
                p.m_slid = 0.0f;
            p.m_at = p.m_home + down * p.m_slid;
            // Across the slope: the skis along the contour, the body facing along them.
            p.m_yaw = std::atan2( -down.z, down.x );
        }
        p.m_at.y = height( p.m_at.x, p.m_at.z );
        const float dist = Vector3Distance( camera, p.m_at );
        p.m_seen = dist < SeenFar && ( p.m_kind != SidelineE::WORKER || cue.m_between );   // off the course in a run
        p.m_near = dist < PoseNear;
        // Turned towards the athlete while near, else to where they look at rest.
        if ( p.m_kind != SidelineE::WORKER && p.m_kind != SidelineE::BENCH && p.m_kind != SidelineE::SCOPE )
        {
            const Vector3 to = Vector3Distance( cue.m_focus, p.m_at ) < 140.0f ? cue.m_focus : p.m_rest;
            const float   want = std::atan2( to.x - p.m_at.x, to.z - p.m_at.z );
            float         d = std::fmod( want - p.m_yaw + 3.0f * Pi, 2.0f * Pi ) - Pi;
            d = clip( d, -2.5f * dt, 2.5f * dt );
            p.m_yaw += d;
        }
        // The frame: upright, turned; a worker leans with the slope.
        Matrix world = MatrixMultiply( MatrixRotateY( p.m_yaw ), MatrixTranslate( p.m_at.x, p.m_at.y, p.m_at.z ) );
        if ( p.m_kind == SidelineE::WORKER )
        {
            const float e = 0.3f;
            const float hl = height( p.m_at.x + world.m0 * e, p.m_at.z + world.m2 * e );
            const float hr = height( p.m_at.x - world.m0 * e, p.m_at.z - world.m2 * e );
            world = MatrixMultiply(
                MatrixMultiply( MatrixRotateZ( 0.5f * std::atan2( hl - hr, 2.0f * e ) ), MatrixRotateY( p.m_yaw ) ),
                MatrixTranslate( p.m_at.x, p.m_at.y, p.m_at.z ) );
        }
        p.m_world = world;
        if ( !p.m_near && !p.m_bones.empty() ) continue;   // far: the last pose stands

        const SkinModel &m = figure.body( p.m_body );
        const BodyRigS  &br = bodyRig( m );
        if ( !br.m_ok ) continue;
        p.m_pose = br.m_rest;
        const BodyPlanS plan = planOf( p, cue );
        // A coach stands as the motion library's people do (the arms folded, the hands on the hips or rubbed against
        // the cold) and claps and cheers with its clips; the others are posed by hand.
        const int idle = p.m_kind == SidelineE::COACH ? coachIdle( m, p.m_phase ) : -1;
        if ( idle >= 0 )
        {
            static thread_local std::vector<Transform> layerPose;
            m.sample( idle, std::fmod( p.m_time + p.m_phase, std::max( m.length( idle ), 0.5f ) ), p.m_pose );
            const int clap = m.clip( "Clap_Loop" ), up = m.clip( "Cheer_ArmsUp" );
            const float w = clip( ( cue.m_excite - 0.25f ) / 0.15f, 0.0f, 1.0f );
            const float u = clip( ( cue.m_excite - 0.80f ) / 0.10f, 0.0f, 1.0f );
            if ( w > 0.0f && clap >= 0 )
            {
                m.sample( clap, std::fmod( p.m_time + p.m_phase, m.length( clap ) ), layerPose );
                m.layer( p.m_pose, layerPose, w, 1.0f );
            }
            if ( u > 0.0f && up >= 0 )
            {
                m.sample( up, std::fmod( p.m_time + p.m_phase, m.length( up ) ), layerPose );
                m.layer( p.m_pose, layerPose, u, 1.0f );
            }
        }
        else
            poseBody( m, plan, p.m_pose );
        // The coach on the bench claps and cheers the score with the clips, too (a poor one stays as it was).
        if ( p.m_kind == SidelineE::BENCH && cue.m_signal >= 0.0f && cue.m_mood > -0.3f && m.clip( "Clap_Loop" ) >= 0 )
        {
            static thread_local std::vector<Transform> layerPose;
            const bool  great = cue.m_mood > 0.45f && cue.m_signal < 2.4f;
            const int   c = m.clip( great ? "Cheer_ArmsUp" : "Clap_Loop" );
            const float in = clip( cue.m_signal / 0.4f, 0.0f, 1.0f );
            m.sample( c, std::fmod( cue.m_signal, std::max( m.length( c ), 0.5f ) ), layerPose );
            m.layer( p.m_pose, layerPose, in, 1.0f );
        }
        m.skin( p.m_pose, p.m_bones );
        // The beanie on the head.
        {
            const int        head = br.m_rig.m_head;
            const Quaternion turn =
                QuaternionMultiply( p.m_pose[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
            const Vector3 up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn ),
                          fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
            const Vector3 c = p.m_pose[head].translation + up * 0.10f - fwd * 0.01f;
            p.m_hatAt = frameOf( Vector3CrossProduct( up, fwd ), up, fwd, c );
        }
        if ( p.m_kind == SidelineE::SCOPE && ( !p.m_scoped || cue.m_excite <= 0.8f ) )
        {
            // The scope where the eye is when bent to it (kept there while the coach stands up to clap): its barrel
            // level towards the targets, its tripod's three legs down to the snow.
            const int        head = br.m_rig.m_head;
            const Quaternion turn =
                QuaternionMultiply( p.m_pose[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
            const Vector3 eye = p.m_pose[head].translation + Vector3RotateByQuaternion( { 0.0f, 0.07f, 0.13f }, turn );
            p.m_stickAt = frameOf( { 2.6f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.44f }, { 0.0f, -2.6f, 0.0f }, eye );
            const Vector3 top = eye + Vector3{ 0.0f, -0.06f, 0.24f };
            for ( int j = 0; j < 3; ++j )
            {
                const float   a = 2.0f * Pi * static_cast<float>( j ) / 3.0f + 0.5f;
                const Vector3 foot = { top.x + 0.32f * std::cos( a ), 0.0f, top.z + 0.32f * std::sin( a ) };
                const Vector3 leg = foot - top;
                const Vector3 x = Vector3Normalize( Vector3CrossProduct( leg, { 0.0f, 0.0f, 1.0f } ) );
                p.m_legAt[j] = frameOf( x, leg, Vector3Normalize( Vector3CrossProduct( x, leg ) ), top );
            }
            p.m_scoped = true;
        }
        if ( p.m_kind == SidelineE::WORKER )
            for ( int s = 0; s < 2; ++s )
            {
                const Vector3 a = p.m_pose[br.m_rig.m_foot[s]].translation;
                p.m_skiAt[s] =
                    MatrixMultiply( MatrixScale( 0.075f, 0.02f, 1.70f ), MatrixTranslate( a.x, 0.01f, a.z + 0.06f ) );
            }
        // A flag's cloth: from the stick's top out with the wind, rippling, sagging where the wind is weak.
        if ( p.m_kind == SidelineE::FLAG )
        {
            Mesh &c = p.m_cloth;
            if ( !c.vertexCount ) c = buildCloth( p.m_flag, p.m_flag2 );
            const Vector3 axis = Vector3Normalize( { p.m_stickAt.m4, p.m_stickAt.m5, p.m_stickAt.m6 } );
            const Vector3 top = Vector3Transform( { 0.0f, 1.0f, 0.0f }, p.m_stickAt );
            // The wind in the figure's frame, square to the stick.
            const Matrix inv = MatrixInvert( p.m_world );
            Vector3 w = Vector3Subtract( Vector3Transform( cue.m_wind, inv ), Vector3Transform( { 0, 0, 0 }, inv ) );
            const float strength = clip( Vector3Length( w ) / 6.0f, 0.15f, 1.0f );
            w = w - axis * Vector3DotProduct( w, axis );
            // (The swing of the stick throws the cloth out to the side it comes from.)
            const float   swing = std::cos( ( p.m_time + p.m_phase ) * ( 2.0f + 1.6f * cue.m_excite ) );
            Vector3       out = Vector3Length( w ) > 1e-3f ? Vector3Normalize( w ) : Vector3{ 1.0f, 0.0f, 0.0f };
            const Vector3 side = Vector3Normalize( Vector3CrossProduct( axis, { 0.0f, 0.0f, 1.0f } ) );
            out = Vector3Normalize( out * strength + side * ( -0.8f * swing ) );
            const Vector3 n = Vector3Normalize( Vector3CrossProduct( axis, out ) );
            const float   tt = ( p.m_time + p.m_phase ) * ( 6.0f + 6.0f * strength );
            for ( int j = 0; j < ClothRows; ++j )
                for ( int i = 0; i < ClothCols; ++i )
                {
                    const float u = static_cast<float>( i ) / ( ClothCols - 1 ),
                                v = static_cast<float>( j ) / ( ClothRows - 1 );
                    const float ripple = 0.13f * u * std::sin( 3.2f * u * Pi - tt + 0.6f * v );
                    const float sag = 0.30f * ( 1.0f - strength ) * u * u;
                    p.m_clothAt[i][j] = top - axis * ( ClothHigh * v + sag ) +
                                        out * ( ClothWide * u * ( 1.0f - 0.25f * ( 1.0f - strength ) * u ) ) +
                                        n * ripple;
                }
            // Into the mesh: both sides, the normals from the grid.
            const int points = ClothCols * ClothRows;
            for ( int j = 0; j < ClothRows; ++j )
                for ( int i = 0; i < ClothCols; ++i )
                {
                    const Vector3 a = p.m_clothAt[i][j];
                    const Vector3 du =
                        p.m_clothAt[i < ClothCols - 1 ? i + 1 : i][j] - p.m_clothAt[i > 0 ? i - 1 : i][j];
                    const Vector3 dv =
                        p.m_clothAt[i][j < ClothRows - 1 ? j + 1 : j] - p.m_clothAt[i][j > 0 ? j - 1 : j];
                    Vector3 nn = Vector3CrossProduct( dv, du );
                    nn = Vector3Length( nn ) > 1e-6f ? Vector3Normalize( nn ) : n;
                    for ( int s = 0; s < 2; ++s )
                    {
                        const int v = s * points + j * ClothCols + i;
                        c.vertices[v * 3 + 0] = a.x, c.vertices[v * 3 + 1] = a.y, c.vertices[v * 3 + 2] = a.z;
                        const Vector3 o = s == 0 ? nn : nn * -1.0f;
                        c.normals[v * 3 + 0] = o.x, c.normals[v * 3 + 1] = o.y, c.normals[v * 3 + 2] = o.z;
                    }
                }
            UpdateMeshBuffer( c, 0, c.vertices, static_cast<int>( sizeof( float ) ) * 3 * c.vertexCount, 0 );
            UpdateMeshBuffer( c, 2, c.normals, static_cast<int>( sizeof( float ) ) * 3 * c.vertexCount, 0 );
        }
    }
}

void Sideline::draw( Renderer &r, const Figure &figure ) const
{
    if ( !m_built || !figure.ready() ) return;
    for ( size_t k = 0; k < m_people.size(); ++k )
    {
        const PersonS &p = m_people[k];
        if ( !p.m_seen || p.m_bones.empty() ) continue;
        const SkinModel &m = figure.body( p.m_body );
        r.setSuit( p.m_jacket, p.m_jacket, p.m_trousers, 0, p.m_jacket );
        for ( int i = 0; i < m.m_body.meshCount; ++i )
        {
            if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
            r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], p.m_bones.data(),
                           static_cast<int>( p.m_bones.size() ), p.m_world );
        }
        drawFace( r, m, p.m_bones.data(), static_cast<int>( p.m_bones.size() ), p.m_world,
                  looksOf( "side" + std::to_string( k ), p.m_body == 1 ) );
        r.draw( m_beanie, SurfaceE::PLAIN, MatrixMultiply( p.m_hatAt, p.m_world ), p.m_hat );
        if ( p.m_kind == SidelineE::FLAG || p.m_kind == SidelineE::WORKER )
            r.draw( m_stick, SurfaceE::PLAIN, MatrixMultiply( p.m_stickAt, p.m_world ),
                    p.m_kind == SidelineE::FLAG ? Color{ 200, 200, 205, 255 } : Color{ 150, 110, 70, 255 } );
        if ( p.m_kind == SidelineE::FLAG && p.m_cloth.vertexCount )
            r.draw( p.m_cloth, SurfaceE::PLAIN, p.m_world, WHITE );
        if ( p.m_kind == SidelineE::WORKER )
            for ( int s = 0; s < 2; ++s )
                r.draw( m_box, SurfaceE::PLAIN, MatrixMultiply( p.m_skiAt[s], p.m_world ), { 40, 40, 46, 255 } );
        if ( p.m_kind == SidelineE::SCOPE && p.m_scoped )
        {
            r.draw( m_stick, SurfaceE::PLAIN, MatrixMultiply( p.m_stickAt, p.m_world ), { 52, 56, 62, 255 } );
            for ( const Matrix &leg : p.m_legAt )
                r.draw( m_stick, SurfaceE::PLAIN, MatrixMultiply( leg, p.m_world ), { 30, 30, 34, 255 } );
        }
    }
}

}   // namespace coldgold
