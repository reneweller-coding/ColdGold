/**
 * @file ResortLife.cpp
 * @brief The resort's living parts: the gondolas and chairs riding their ropes, the chimneys' smoke drifting off with
 *        the wind, a snow groomer crawling up and down a slope beside a lift (its lamps and beacon lit at night), and at
 *        a big event or a floodlit night a television helicopter crossing the sky now and then. Everything moves with
 *        the renderer's time and the venue's seed, so a venue looks the same every time at the same moment.
 * @author Rene Weller
 */
#include "ResortDress.h"

#include "MathUtil.h"
#include "Puff.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

bool g_bigEvent = false;   ///< see setBigEvent()

/// The wind's way over the ground (x, z): the renderer's (RendererInternal.h), the trees lean the same way.
constexpr Vector2 Wind = { 0.80f, 0.60f };

/**
 * @param[in] h  a number
 * @return a value 0 .. 1 mixed from it
 */
float hash01( uint32_t h )
{
    h ^= h >> 16;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return static_cast<float>( h & 0xFFFFFFu ) / static_cast<float>( 0x1000000 );
}

/**
 * @brief A frame from its axes and its place (local x right, y up, z ahead).
 * @param[in] right  local x
 * @param[in] up     local y
 * @param[in] ahead  local z
 * @param[in] at     the origin
 * @return the transform
 */
Matrix frameOf( Vector3 right, Vector3 up, Vector3 ahead, Vector3 at )
{
    return { right.x, up.x, ahead.x, at.x, right.y, up.y, ahead.y, at.y, right.z, up.z, ahead.z, at.z, 0.0f, 0.0f, 0.0f, 1.0f };
}

/**
 * @brief The groomer: a red body on two broad tracks, the cab in front with its glass all round and a white roof, the
 *        blade ahead, the tiller that combs the snow behind; its lamps (a bar on the roof, two headlights, the amber
 *        beacon) in their own mesh.
 * @param[out] body  the machine
 * @param[out] lit   its lamps
 * @param[in]  night the lamps burn
 */
void groomerShape( MeshBuilder &body, MeshBuilder &lit, bool night )
{
    const Color red = { 192, 42, 36, 255 }, dark = { 42, 44, 48, 255 }, steel = { 168, 172, 178, 255 };
    const Color glass = { 38, 50, 64, 255 }, white = { 236, 238, 240, 255 };
    for ( float x : { -1.25f, 1.25f } )
    {
        body.box( { x, 0.45f, 0.0f }, { 0.38f, 0, 0 }, { 0, 0.45f, 0 }, { 0, 0, 2.3f }, dark );
        // The track's cleats: pale bars across it on top.
        for ( float z = -2.0f; z <= 2.01f; z += 0.5f )
            body.box( { x, 0.92f, z }, { 0.40f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.06f }, steel );
    }
    body.box( { 0.0f, 1.25f, -0.2f }, { 1.15f, 0, 0 }, { 0, 0.42f, 0 }, { 0, 0, 2.0f }, red );
    body.box( { 0.0f, 2.05f, 0.75f }, { 1.0f, 0, 0 }, { 0, 0.40f, 0 }, { 0, 0, 0.95f }, red );
    body.box( { 0.0f, 2.25f, 0.75f }, { 1.03f, 0, 0 }, { 0, 0.26f, 0 }, { 0, 0, 0.98f }, glass );
    body.box( { 0.0f, 2.58f, 0.75f }, { 1.06f, 0, 0 }, { 0, 0.06f, 0 }, { 0, 0, 1.02f }, white );
    // The blade ahead on two arms, the tiller behind.
    body.box( { 0.0f, 0.62f, 2.85f }, { 2.2f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 0.08f }, steel );
    for ( float x : { -0.7f, 0.7f } ) body.tube( { x, 1.0f, 1.75f }, { x, 0.7f, 2.8f }, 0.08f, 4, dark );
    body.box( { 0.0f, 0.5f, -2.95f }, { 2.3f, 0, 0 }, { 0, 0.30f, 0 }, { 0, 0, 0.45f }, { 70, 72, 76, 255 } );
    body.box( { 0.0f, 0.18f, -3.55f }, { 2.3f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.22f }, { 96, 98, 102, 255 } );
    // The lamps: at night burning warm white, the beacon amber; by day grey glass and a dull orange.
    const Color lamp = night ? Color{ 255, 246, 226, 255 } : Color{ 150, 154, 160, 255 };
    const Color amber = night ? Color{ 255, 150, 40, 255 } : Color{ 196, 110, 44, 255 };
    for ( float x : { -0.6f, -0.2f, 0.2f, 0.6f } )
        lit.box( { x, 2.72f, 1.62f }, { 0.13f, 0, 0 }, { 0, 0.08f, 0 }, { 0, 0, 0.05f }, lamp );
    for ( float x : { -0.85f, 0.85f } ) lit.box( { x, 1.45f, 1.83f }, { 0.16f, 0, 0 }, { 0, 0.10f, 0 }, { 0, 0, 0.04f }, lamp );
    lit.box( { 0.0f, 2.74f, 0.25f }, { 0.12f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 0.12f }, amber );
}

/**
 * @brief The helicopter: a deep blue cabin with a pale band and a dark nose of glass, the boom to the fin, two skids, the
 *        camera's ball under the nose; its lights (a red beacon on the fin, the strobe below) in their own mesh, its
 *        rotor's two blades in a third (they turn).
 * @param[out] body   the machine
 * @param[out] lit    its lights
 * @param[out] rotor  the blades (round the mast's foot, at the origin)
 */
void heliShape( MeshBuilder &body, MeshBuilder &lit, MeshBuilder &rotor )
{
    // (A deep blue body: dark against the sky, and no white the buildings' shader would take for snow.)
    const Color white = { 226, 222, 196, 255 }, blue = { 30, 56, 120, 255 }, glass = { 30, 40, 56, 255 };
    const Color grey = { 90, 94, 100, 255 };
    body.box( { 0.0f, 1.30f, 0.2f }, { 0.78f, 0, 0 }, { 0, 0.68f, 0 }, { 0, 0, 1.45f }, blue );
    body.box( { 0.0f, 1.04f, 0.2f }, { 0.80f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 1.47f }, white );
    body.box( { 0.0f, 1.30f, 1.75f }, { 0.70f, 0, 0 }, { 0, 0.52f, 0 }, { 0, 0, 0.32f }, glass );
    body.tube( { 0.0f, 1.55f, -1.1f }, { 0.0f, 1.85f, -6.2f }, 0.22f, 6, blue );
    body.box( { 0.0f, 2.35f, -6.2f }, { 0.05f, 0, 0 }, { 0, 0.70f, 0 }, { 0, 0, 0.42f }, white );
    body.box( { 0.0f, 1.85f, -6.2f }, { 0.75f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.25f }, white );
    for ( float x : { -0.85f, 0.85f } )
    {
        body.tube( { x, 0.05f, -1.3f }, { x, 0.05f, 1.5f }, 0.05f, 4, grey );
        for ( float z : { -0.7f, 0.8f } ) body.tube( { x, 0.05f, z }, { x * 0.6f, 0.70f, z }, 0.04f, 4, grey );
    }
    body.box( { 0.0f, 0.48f, 1.55f }, { 0.24f, 0, 0 }, { 0, 0.24f, 0 }, { 0, 0, 0.24f }, { 50, 52, 58, 255 } );
    body.tube( { 0.0f, 1.95f, 0.2f }, { 0.0f, 2.45f, 0.2f }, 0.10f, 4, grey );
    lit.box( { 0.0f, 3.08f, -6.2f }, { 0.10f, 0, 0 }, { 0, 0.10f, 0 }, { 0, 0, 0.10f }, { 255, 40, 30, 255 } );
    lit.box( { 0.0f, 0.58f, -0.4f }, { 0.12f, 0, 0 }, { 0, 0.06f, 0 }, { 0, 0, 0.12f }, { 255, 255, 255, 255 } );
    const Color blade = { 48, 50, 54, 255 };
    rotor.box( { 0.0f, 0.0f, 0.0f }, { 5.2f, 0, 0 }, { 0, 0.025f, 0 }, { 0, 0, 0.16f }, blade );
    rotor.box( { 0.0f, 0.0f, 0.0f }, { 0.16f, 0, 0 }, { 0, 0.025f, 0 }, { 0, 0, 5.2f }, blade );
}

/**
 * @brief The chimneys' smoke: soft puffs rising and drifting off with the wind, growing and thinning as they go,
 *        lit by the day's light (grey-blue and dim at night), fading into the haze far away.
 * @param[in] r         the renderer (its camera, light and time)
 * @param[in] chimneys  the tops (x, y, z) and their phases
 * @param[in] quality   1 medium (four puffs a chimney), 2 high (seven)
 */
void drawSmoke( const Renderer &r, const std::vector<Vector4> &chimneys, int quality )
{
    const Camera3D &cam = r.camera();
    const LightS   &l = r.light();
    const float     t = r.time();
    const Vector3   look = Vector3Normalize( cam.target - cam.position );
    const Vector3   sun = Vector3Normalize( l.m_sunDir );
    const float     day = 1.0f - l.m_night;
    // Its colour: wood smoke's blue-grey in the sky's light and some of the sun's (darker than the snow it drifts
    // over, paler than the forest), dim and cold at night.
    const Vector3 lit = l.m_skyAmbient * ( 0.62f * day + 0.30f * l.m_night ) + l.m_sunColor * ( 0.22f * day );
    const Vector3 fog = l.m_fogColor;
    const float   push = 1.2f + 4.0f * std::min( l.m_wind, 1.5f );
    const int     n = quality >= 2 ? 9 : 5;
    beginPuffs();
    for ( const Vector4 &c : chimneys )
    {
        const Vector3 top = { c.x, c.y, c.z };
        const Vector3 rel = top - cam.position;
        const float   dist = Vector3Length( rel );
        if ( dist > 480.0f || Vector3DotProduct( rel, look ) < -12.0f ) continue;
        const float haze = 1.0f - std::exp( -dist * l.m_fogDensity * 1.2f );
        for ( int i = 0; i < n; ++i )
        {
            // Each puff lives some twelve seconds from the chimney's top up and away, the next one following.
            const float u = std::fmod( t * 0.085f + c.w + static_cast<float>( i ) / static_cast<float>( n ), 1.0f );
            const float drift = push * ( 2.5f * u + 9.0f * u * u );
            const float wob = 0.35f * std::sin( t * 0.6f + c.w * 20.0f + static_cast<float>( i ) * 1.7f );
            const Vector3 p = top + Vector3{ Wind.x * drift - Wind.y * wob, 9.0f * u, Wind.y * drift + Wind.x * wob };
            const float   a = 235.0f * smooth01( u / 0.05f ) * std::pow( 1.0f - u, 1.3f ) * ( 1.0f - 0.7f * haze ) *
                          ( 0.55f + 0.45f * day );
            const Vector3 col = Vector3Lerp( lit * 0.95f, fog, haze * 0.8f );
            const Color   cc = { static_cast<unsigned char>( clampf( col.x, 0.0f, 1.0f ) * 255.0f ),
                                 static_cast<unsigned char>( clampf( col.y, 0.0f, 1.0f ) * 255.0f ),
                                 static_cast<unsigned char>( clampf( col.z, 0.0f, 1.0f ) * 255.0f ),
                                 static_cast<unsigned char>( clampf( a, 0.0f, 255.0f ) ) };
            // (Far off a little larger, so a plume still reads as one from the course.)
            drawPuff( cam, p, ( 1.3f + 5.0f * u ) * ( 1.0f + dist / 300.0f ), cc, sun );
        }
    }
    endPuffs();
}

}   // namespace

void setBigEvent( bool big )
{
    g_bigEvent = big;
}

Vector3 ResortDressing::ropeAt( const RopeS &rope, float s )
{
    const size_t n = rope.m_points.size();
    if ( n == 0 ) return {};
    const float total = std::max( rope.m_at.back(), 1e-3f );
    s = std::fmod( s, total );
    if ( s < 0.0f ) s += total;
    const size_t  i = std::min( static_cast<size_t>( std::upper_bound( rope.m_at.begin(), rope.m_at.end() - 1, s ) - rope.m_at.begin() ),
                                n ) - 1;
    const Vector3 a = rope.m_points[i], b = rope.m_points[( i + 1 ) % n];
    const float   len = rope.m_at[i + 1] - rope.m_at[i];
    const float   u = len > 1e-3f ? clampf( ( s - rope.m_at[i] ) / len, 0.0f, 1.0f ) : 0.0f;
    Vector3       p = Vector3Lerp( a, b, u );
    p.y -= 0.012f * len * 4.0f * u * ( 1.0f - u );   // the sag between two masts, as the cable is drawn
    return p;
}

void ResortDressing::buildLife( Vector3 centre )
{
    // The groomer's way: the length along it.
    if ( m_groomPath.size() >= 2 )
    {
        float len = 0.0f;
        m_groomAt.push_back( 0.0f );
        for ( size_t i = 1; i < m_groomPath.size(); ++i )
        {
            len += Vector3Distance( m_groomPath[i - 1], m_groomPath[i] );
            m_groomAt.push_back( len );
        }
        MeshBuilder body, lit;
        groomerShape( body, lit, m_lifeNight );
        m_groomer = body.build();
        m_groomerLit = lit.build();
    }
    // The helicopter: over a floodlit night or a big event, high over the venue.
    if ( m_lifeQuality >= 1 && ( m_lifeNight || g_bigEvent ) )
    {
        MeshBuilder body, lit, rotor;
        heliShape( body, lit, rotor );
        m_heli = body.build();
        m_heliLit = lit.build();
        m_rotor = rotor.build();
        m_heliCentre = centre;
        m_heliReach = 950.0f;
    }
}

void ResortDressing::drawLife( Renderer &r ) const
{
    const float t = r.time();
    // The carriers to where their ropes have taken them (once a frame: the passes share the time).
    if ( m_rides.vertexCount > 0 && m_rides.vertices && !m_rideList.empty() )
    {
        if ( t != m_rideTime )
        {
            m_rideTime = t;
            float *v = m_rides.vertices;
            for ( const RideS &ride : m_rideList )
            {
                const RopeS  &rope = m_ropes[static_cast<size_t>( ride.m_rope )];
                const Vector3 d = ropeAt( rope, ride.m_s0 + rope.m_speed * t ) - ride.m_hang0;
                for ( int k = ride.m_first; k < ride.m_first + ride.m_count; ++k )
                {
                    const size_t i = static_cast<size_t>( k ) * 3;
                    v[i] = m_rideBase[i] + d.x;
                    v[i + 1] = m_rideBase[i + 1] + d.y;
                    v[i + 2] = m_rideBase[i + 2] + d.z;
                }
            }
            UpdateMeshBuffer( m_rides, 0, v, m_rides.vertexCount * 3 * static_cast<int>( sizeof( float ) ), 0 );
        }
        r.draw( m_rides, SurfaceE::BUILT );
    }
    // The groomer: up the slope at a walking pace, a pause at the top to turn, back down, a pause at the bottom.
    if ( m_groomer.vertexCount > 0 && m_groomAt.size() >= 2 )
    {
        const float len = m_groomAt.back(), speed = 2.2f, pause = 9.0f, leg = len / speed;
        const float k = std::fmod( t + 97.0f * hash01( m_lifeSeed + 5u ), 2.0f * ( leg + pause ) );
        float       s = 0.0f, turn = 0.0f;   // turn: 0 facing up the slope .. 1 facing down
        if ( k < leg ) s = k * speed;
        else if ( k < leg + pause )
        {
            s = len;
            turn = smooth01( ( k - leg ) / pause );
        }
        else if ( k < 2.0f * leg + pause )
        {
            s = len - ( k - leg - pause ) * speed;
            turn = 1.0f;
        }
        else
            turn = 1.0f - smooth01( ( k - 2.0f * leg - pause ) / pause );
        const size_t i = std::min( static_cast<size_t>( std::upper_bound( m_groomAt.begin(), m_groomAt.end(), s ) - m_groomAt.begin() ),
                                   m_groomAt.size() - 1 );
        const size_t  i0 = i == 0 ? 0 : i - 1, i1 = std::max<size_t>( i, 1 );
        const Vector3 a = m_groomPath[i0], b = m_groomPath[i1];
        const float   segLen = std::max( m_groomAt[i1] - m_groomAt[i0], 1e-3f );
        const Vector3 at = Vector3Lerp( a, b, clampf( ( s - m_groomAt[i0] ) / segLen, 0.0f, 1.0f ) );
        // Facing along the way (turning round on the spot at the ends), tilted with the slope.
        const Vector3 dir = b - a;
        const float   flat = std::max( std::hypot( dir.x, dir.z ), 1e-3f );
        const float   yaw = std::atan2( dir.x, dir.z ) + Pi * turn;
        const Vector3 aheadH = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
        const float   grade = dir.y / flat * ( aheadH.x * dir.x + aheadH.z * dir.z ) / flat;
        const Vector3 ahead = Vector3Normalize( aheadH + Vector3{ 0.0f, grade, 0.0f } );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, ahead ) );
        const Vector3 up = Vector3CrossProduct( ahead, right );
        const Matrix  m = frameOf( right, up, ahead, at );
        r.draw( m_groomer, SurfaceE::BUILT, m );
        r.draw( m_groomerLit, m_lifeNight ? SurfaceE::GLOW : SurfaceE::BUILT, m );
    }
    // The helicopter: every 80 s a crossing of some 35 s along a chord of the venue's sky, each time from another side.
    if ( m_heliReach > 0.0f && m_heli.vertexCount > 0 )
    {
        const float    period = 80.0f, cross = 35.0f;
        const float    shifted = t + 31.0f * hash01( m_lifeSeed + 11u );
        const uint32_t round = static_cast<uint32_t>( std::max( 0.0f, std::floor( shifted / period ) ) );
        const float    u = std::fmod( std::max( shifted, 0.0f ), period ) / cross;
        if ( u < 1.0f )
        {
            const uint32_t h = m_lifeSeed * 2654435761u + round * 40503u;
            const float    heading = hash01( h ) * 2.0f * Pi;
            const Vector3  dirH = { std::cos( heading ), 0.0f, std::sin( heading ) };
            const Vector3  side = { -dirH.z, 0.0f, dirH.x };
            const float    off = ( hash01( h + 7u ) - 0.5f ) * 0.7f * m_heliReach;
            const float    high = 130.0f + 60.0f * hash01( h + 13u );
            // A gentle curve: it banks into it a little.
            const float   bend = 0.18f * ( hash01( h + 17u ) - 0.5f );
            const float   along = ( u * 2.0f - 1.0f ) * m_heliReach;
            const Vector3 at = m_heliCentre + dirH * along + side * ( off + bend * along * along / m_heliReach ) +
                               Vector3{ 0.0f, high, 0.0f };
            const Vector3 tangent = Vector3Normalize( dirH + side * ( 2.0f * bend * along / m_heliReach ) );
            const float   pitch = 0.14f, bank = -bend * 1.6f;
            const Vector3 rightH = Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, tangent );
            const Vector3 ahead = Vector3Normalize( tangent * std::cos( pitch ) - Vector3{ 0.0f, std::sin( pitch ), 0.0f } );
            Vector3       up = Vector3CrossProduct( ahead, rightH );
            up = Vector3Normalize( up * std::cos( bank ) + rightH * std::sin( bank ) );
            const Vector3 right = Vector3Normalize( Vector3CrossProduct( up, ahead ) );
            const Matrix  m = frameOf( right, up, ahead, at );
            r.draw( m_heli, SurfaceE::BUILT, m );
            const Matrix spin = MatrixMultiply( MatrixMultiply( MatrixRotateY( t * 23.0f ), MatrixTranslate( 0.0f, 2.48f, 0.2f ) ), m );
            r.draw( m_rotor, SurfaceE::BUILT, spin );
            // Its lights at night: the red beacon on the fin and the white one below.
            if ( m_lifeNight ) r.draw( m_heliLit, SurfaceE::GLOW, m );
        }
    }
    // The chimneys' smoke after the solid scene (see-through).
    if ( !m_chimneys.empty() && m_lifeQuality >= 1 )
    {
        const ResortDressing *self = this;
        Renderer             *rr = &r;
        r.later( [self, rr]() { drawSmoke( *rr, self->m_chimneys, self->m_lifeQuality ); } );
    }
}

}   // namespace coldgold
