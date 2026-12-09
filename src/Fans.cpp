/**
 * @file Fans.cpp
 * @brief The animated fans.
 * @author Rene Weller
 */
#include "Fans.h"

#include "Rng.h"

#include <algorithm>
#include <utility>

namespace coldgold
{

namespace
{

/** @brief Jackets and hats: bright winter colours. */
const Color Bright[] = { { 210, 40, 40, 255 },  { 30, 90, 200, 255 },  { 245, 200, 40, 255 }, { 30, 150, 90, 255 },
                         { 235, 120, 30, 255 }, { 140, 50, 160, 255 }, { 240, 240, 240, 255 }, { 40, 40, 48, 255 } };
/** @brief Trousers: dark. */
const Color Dark[] = { { 30, 30, 36, 255 }, { 40, 50, 80, 255 }, { 60, 50, 44, 255 }, { 70, 72, 78, 255 } };

/** @brief How far fans are drawn (m). */
constexpr float FanReach = 170.0f;
int             g_budget = 80;   ///< at most so many fans move and are drawn

}   // namespace

void Fans::build( const std::vector<Vector3> &spots, unsigned seed, const std::vector<Vector3> &faceTo )
{
    unload();
    Rng rng( seed * 977u + 5u );
    m_fans.clear();
    for ( size_t i = 0; i < spots.size(); ++i )
    {
        const Vector3 &s = spots[i];
        FanS           f;
        f.m_pos = s;
        // They face the hill, turned a little up it, to where the jumpers come from - or what they were told to.
        const float toward = s.z > 0.0f ? -1.0f : 1.0f;
        f.m_yaw = std::atan2( -0.45f + rng.range( -0.2f, 0.2f ), toward * 0.9f );
        if ( i < faceTo.size() )
            f.m_yaw = std::atan2( faceTo[i].x - s.x, faceTo[i].z - s.z ) + rng.range( -0.25f, 0.25f );
        f.m_body = rng.uniform() < 0.4f ? 1 : 0;
        f.m_jacket = Bright[rng.below( 8 )];
        f.m_stripe = Bright[rng.below( 8 )];
        f.m_trousers = Dark[rng.below( 4 )];
        f.m_hat = Bright[rng.below( 8 )];
        f.m_phase = rng.range( 0.0f, 6.28f );
        f.m_clip = rng.range( 0.0f, 10.0f );
        f.m_zeal = rng.range( 0.6f, 1.0f );
        m_fans.push_back( f );
    }
    m_hat = GenMeshSphere( 1.0f, 10, 12 );
}

void Fans::unload()
{
    if ( m_hat.vertexCount ) UnloadMesh( m_hat );
    m_hat = Mesh{};
}

void Fans::update( const Figure &figure, float excite, Vector3 camera, float dt )
{
    if ( !figure.ready() ) return;
    m_time += dt;
    m_excite = excite;
    static thread_local std::vector<Transform> pose;
    // The nearest ones within reach, at most the budget (a bob track packs many curves with fans into a small area).
    static thread_local std::vector<std::pair<float, size_t>> near;
    near.clear();
    for ( size_t i = 0; i < m_fans.size(); ++i )
    {
        const float d = Vector3Distance( m_fans[i].m_pos, camera );
        m_fans[i].m_near = false;
        if ( d < FanReach ) near.push_back( { d, i } );
    }
    if ( static_cast<int>( near.size() ) > g_budget )
    {
        std::nth_element( near.begin(), near.begin() + g_budget, near.end() );
        near.resize( static_cast<size_t>( g_budget ) );
    }
    for ( const auto &n : near ) m_fans[n.second].m_near = true;
    for ( FanS &f : m_fans )
    {
        if ( !f.m_near ) continue;
        const SkinModel &m = figure.body( f.m_body );
        f.m_clip += dt;
        SkinState s;
        s.m_clip = figure.idleClip( f.m_body );
        s.m_prev = -1;
        s.m_time = f.m_clip;
        m.posed( s, pose );
        // Cheering: the arms go up and wave, the shoulders with them.
        const float cheer = clampf( excite * 1.3f * f.m_zeal, 0.0f, 1.0f );
        if ( cheer > 0.02f )
        {
            const char *sides[2] = { "_l", "_r" };
            for ( int k = 0; k < 2; ++k )
            {
                const std::string sfx = sides[k];
                const float       side = k == 0 ? 1.0f : -1.0f;
                const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx );
                const int hand = m.bone( "hand" + sfx ), clavicle = m.bone( "clavicle" + sfx );
                m.turn( pose, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, side * 20.0f * DegToRad * cheer ),
                        pose[clavicle].translation );
                const float   w = m_time * ( 7.0f + f.m_zeal * 3.0f ) + f.m_phase + k * 1.3f;
                const Vector3 up = pose[upper].translation +
                                   Vector3{ side * ( 0.16f + 0.12f * std::sin( w ) ), 0.52f, 0.06f + 0.05f * std::cos( w ) };
                const Vector3 target = Vector3Lerp( pose[hand].translation, up, cheer );
                m.reach( pose, upper, lower, hand, target, { side, 0.0f, -0.5f } );
            }
        }
        m.skin( pose, f.m_bones );
        // The bobble hat on the head.
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( pose[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    hu = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    c = pose[head].translation + hu * 0.12f;
        f.m_hatAt = MatrixMultiply( MatrixScale( 0.115f, 0.10f, 0.115f ), MatrixTranslate( c.x, c.y, c.z ) );
        const Vector3 b = c + hu * 0.11f;
        f.m_bobbleAt = MatrixMultiply( MatrixScale( 0.045f, 0.045f, 0.045f ), MatrixTranslate( b.x, b.y, b.z ) );
    }
}

void setFanBudget( int count )
{
    g_budget = std::max( count, 0 );
}

void Fans::draw( Renderer &r, const Figure &figure ) const
{
    if ( !figure.ready() ) return;
    for ( const FanS &f : m_fans )
    {
        if ( !f.m_near || f.m_bones.empty() ) continue;
        if ( r.inShadowPass() && !r.inShadowArea( f.m_pos ) ) continue;   // its shadow falls outside the map
        const SkinModel &m = figure.body( f.m_body );
        // Jumping for joy: the whole fan lifts off now and then.
        const float bounce = clampf( m_excite * 1.3f * f.m_zeal - 0.3f, 0.0f, 1.0f ) * 0.16f *
                             std::fabs( std::sin( m_time * ( 5.5f + 2.0f * f.m_zeal ) + f.m_phase ) );
        Matrix      world = MatrixMultiply( MatrixRotateY( f.m_yaw ), MatrixTranslate( f.m_pos.x, f.m_pos.y + bounce, f.m_pos.z ) );
        r.setSuit( f.m_jacket, f.m_stripe, f.m_trousers );
        for ( int i = 0; i < m.m_body.meshCount; ++i )
        {
            if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
            r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], f.m_bones.data(),
                           static_cast<int>( f.m_bones.size() ), world );
        }
        r.draw( m_hat, SurfaceE::PLAIN, MatrixMultiply( f.m_hatAt, world ), f.m_hat );
        r.draw( m_hat, SurfaceE::PLAIN, MatrixMultiply( f.m_bobbleAt, world ), f.m_stripe );
    }
}

}   // namespace coldgold
