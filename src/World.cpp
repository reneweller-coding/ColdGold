/**
 * @file World.cpp
 * @brief The scenery of a hill.
 * @author Rene Weller
 */
#include "World.h"

#include "Boards.h"
#include "MeshBuilder.h"
#include "Props.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <unordered_map>

namespace coldgold
{

namespace
{

constexpr float NearStep = 4.0f;      ///< grid of the near terrain (m)
constexpr float FarStep = 60.0f;      ///< grid of the mountains (m)
constexpr float FarReach = 4200.0f;   ///< how far the mountains go (m)

const Color Snow = { 240, 244, 252, 255 };
const Color Rock = { 104, 102, 108, 255 };
const Color Forest = { 58, 72, 66, 255 };
const Color Steel = { 120, 126, 136, 255 };
const Color Concrete = { 168, 168, 172, 255 };


}   // namespace

void World::build( const Hill &hill, int quality, bool night )
{
    unload();
    m_hill = &hill;
    m_dressQuality = std::clamp( quality, 0, 2 );
    m_dressNight = night;
    // A hill in a resort of the pool: its panorama, forest, village and lamps, its own relief and water.
    const HillSpecS &spec = hill.spec();
    m_resort = nullptr;
    m_reliefScale = 1.0f;
    m_waterKind = WaterE::NONE;
    if ( !spec.m_resort.empty() )
    {
        const int i = resortIndex( spec.m_resort );
        if ( i >= 0 ) m_resort = &resort( i );
    }
    if ( m_resort )
    {
        const float relief = spec.m_relief >= 0.0f ? spec.m_relief : m_resort->m_relief;
        m_reliefScale = 0.3f + 0.95f * relief;
    }
    m_inrunXY.clear();
    for ( float u = -14.0f; u <= hill.inrunLength() + 1e-3f; u += 0.5f ) m_inrunXY.push_back( hill.inrunAt( u ).m_pos );
    const float gateX = hill.inrunAt( 0.0f ).m_pos.x;
    m_xMin = gateX - 260.0f;
    m_xMax = hill.pointAtDistance( hill.profileLength() ).x + 320.0f;
    m_zMax = 520.0f;
    buildWater();
    buildBenches();
    buildTerrain();
    buildSlope();
    buildStructures();
    buildTrees();
    buildCrowd();
    buildDressing();
    buildTv();
    buildPanorama();
}

void World::buildWater()
{
    // The valley beyond the outrun holds water: a frozen lake in a round bowl, or the long dark arm of a fjord. The terrain
    // is cut into a bowl there (terrainY()), the surface lies in it a few metres under the outrun's floor.
    const HillSpecS &spec = m_hill->spec();
    m_waterKind = m_resort ? spec.m_water : WaterE::NONE;
    if ( m_waterKind == WaterE::NONE ) return;
    const Vector2 end = m_hill->pointAtDistance( m_hill->profileLength() );
    m_waterY = end.y - 3.5f;
    m_waterR = m_waterKind == WaterE::FJORD ? Vector2{ 520.0f, 175.0f } : Vector2{ 215.0f, 190.0f };
    m_waterC = { end.x + 90.0f + m_waterR.x, 0.0f };
}

void World::buildBenches()
{
    // Where a resort's hamlets can stand: beside the cleared strip, out of the water, on benches cut into the slope.
    m_terraces.clear();
    if ( !m_resort ) return;
    const Hill   &h = *m_hill;
    const Vector2 end = h.pointAtDistance( h.profileLength() );
    for ( float dx : { -70.0f, 40.0f, 190.0f } )
        for ( float side : { -1.0f, 1.0f } )
        {
            const float x = end.x + dx;
            const float z = side * ( clearHalfWidth( x ) + 16.0f + 62.0f );
            if ( m_waterKind != WaterE::NONE )
            {
                const float ux = ( x - m_waterC.x ) / ( m_waterR.x + 60.0f ), uz = z / ( m_waterR.y + 60.0f );
                if ( ux * ux + uz * uz < 1.0f ) continue;
            }
            m_terraces.push_back( { x, terrainRaw( x, z ), z } );
        }
}

void World::buildPanorama()
{
    // Each hill its own mountains behind the valley's rim, turned so that their finest part stands ahead of the jump
    // (down the hill, +x) or round it.
    struct PickS
    {
        unsigned m_seed;   ///< the hill (HillSpecS::m_seed)
        int      m_id;     ///< its panorama
        float    m_turn;   ///< turned (radians)
    };
    static constexpr PickS Picks[] = {
        { 11, P_VALLEY, 0.3f },      // Talblick: the view down a broad valley
        { 23, P_ALPINE, 2.2f },      // Silberkamm: glaciers
        { 37, P_DOLOMITES, 4.1f },   // Himmelsleiter: the flying hill below pale towers
        { 53, P_ALPINE, 0.9f },      // Bergsee: the evening's alpenglow on the high peaks
        { 67, P_PREALPS, 1.4f },     // Lichterberg: gentle hills round the floodlit arena
        { 79, P_DOLOMITES, 1.0f },   // Adlerwand: rock walls in the snowfall
        { 89, P_PREALPS, 3.3f },     // Wiesenbuehl: meadows and forests
        { 97, P_NORDIC, 0.0f },      // Polarstern: the fells of the north under the stars
    };
    m_panorama = P_ALPINE;
    m_panoramaTurn = 0.0f;
    for ( const PickS &p : Picks )
        if ( p.m_seed == m_hill->spec().m_seed )
        {
            m_panorama = p.m_id;
            m_panoramaTurn = p.m_turn;
        }
    if ( m_resort )
    {
        m_panorama = m_resort->m_panorama;
        m_panoramaTurn = m_resort->m_panoramaTurn;
    }
    // Its foot at the rim of the mountains round the valley, seen from above the K point (the valley's sides rise
    // steeply, its ends lower).
    const Hill   &h = *m_hill;
    const Vector2 k = h.pointAtDistance( h.spec().m_k );
    const float   cx = 0.5f * ( m_xMin + m_xMax );
    m_panoramaY = panoramaGround( { k.x, k.y + 30.0f, 0.0f }, FarReach - 50.0f,
                                  [&]( float x, float z )
                                  {
                                      // Beyond the mountains' mesh nothing stands.
                                      if ( std::fabs( x - cx ) > FarReach || std::fabs( z ) > FarReach ) return -1e6f;
                                      return terrainY( x, z );
                                  } );
}

void World::buildDressing()
{
    m_dress.unload();
    if ( m_water.vertexCount ) UnloadMesh( m_water );
    m_water = Mesh{};
    if ( !m_resort ) return;
    const Hill      &h = *m_hill;
    const HillSpecS &spec = h.spec();
    const Vector2    end = h.pointAtDistance( h.profileLength() ), k = h.pointAtDistance( spec.m_k );
    DressAreaS       area;
    area.m_centre = { end.x - 60.0f, terrainY( end.x - 60.0f, 0.0f ), 0.0f };
    area.m_inner = 30.0f;
    area.m_radius = 650.0f;
    area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
    area.m_view = { k.x, k.y, 0.0f };
    // The strip of the hill - the start hut, the inrun, the landing hill with its stands, the outrun - stays free, as
    // wide as the cleared ground with the boards, masts and the TV beside it.
    for ( float x = m_inrunXY.front().x - 30.0f; x < end.x + 60.0f; x += 24.0f )
    {
        float hw = 0.0f;
        for ( float xx = x; xx <= x + 24.0f; xx += 6.0f ) hw = std::max( hw, clearHalfWidth( xx ) );
        area.m_keepOut.push_back( { { x, 0.0f }, { x + 24.0f, 0.0f }, hw + 16.0f } );
    }
    // The hamlets stand on the benches, the nearest first.
    std::vector<Vector3> benches = m_terraces;
    std::sort( benches.begin(), benches.end(),
               [&]( const Vector3 &a, const Vector3 &b ) { return std::hypot( a.x - end.x, a.z ) < std::hypot( b.x - end.x, b.z ); } );
    for ( const Vector3 &b : benches ) area.m_hamletSites.push_back( { b.x, b.z } );
    const float   d0 = spec.m_k * 0.55f;
    const Vector2 tower = { h.pointAtDistance( d0 ).x, h.widthAt( d0 ) * 0.5f + 20.0f };
    area.m_keepOut.push_back( { tower, tower, 18.0f } );
    area.m_keepOut.push_back( { { tower.x, -tower.y }, { tower.x, -tower.y }, 18.0f } );
    // The water and its shore.
    if ( m_waterKind != WaterE::NONE )
        for ( int i = -4; i <= 4; ++i )
        {
            const float t = 0.22f * static_cast<float>( i );
            const float r = m_waterR.y * std::sqrt( std::max( 0.0f, 1.0f - t * t ) ) + 12.0f;
            const Vector2 c = { m_waterC.x + t * m_waterR.x, 0.0f };
            area.m_keepOut.push_back( { c, c, r } );
        }
    ResortS r = *m_resort;
    if ( spec.m_treeDensity >= 0.0f ) r.m_treeDensity = spec.m_treeDensity;
    m_dress.build( r, area, m_dressQuality, m_dressNight, spec.m_seed );
    const DressStatsS &st = m_dress.stats();
    TraceLog( LOG_INFO, "COLDGOLD: %s in %s: %d houses, %d hotels, %d masts, %d trees, %d lamps, %d hamlets on %d benches", spec.m_name.c_str(),
              r.m_key.c_str(), st.m_houses, st.m_hotels, st.m_masts, st.m_trees, st.m_lamps, static_cast<int>( m_dress.hamletCentres().size() ),
              static_cast<int>( m_terraces.size() ) );

    // The water's surface: the ellipse's fan.
    if ( m_waterKind != WaterE::NONE )
    {
        MeshBuilder  mb;
        const Color  c = m_waterKind == WaterE::FJORD ? Color{ 34, 62, 84, 255 } : Color{ 202, 218, 234, 255 };
        const Vector3 up = { 0.0f, 1.0f, 0.0f };
        const int     n = 96;
        for ( int i = 0; i < n; ++i )
        {
            const float a = 2.0f * Pi * static_cast<float>( i ) / static_cast<float>( n ), b = 2.0f * Pi * static_cast<float>( i + 1 ) / static_cast<float>( n );
            const Vector3 p0 = { m_waterC.x, m_waterY, m_waterC.y }, p1 = { m_waterC.x + m_waterR.x * std::cos( a ), m_waterY, m_waterR.y * std::sin( a ) },
                          p2 = { m_waterC.x + m_waterR.x * std::cos( b ), m_waterY, m_waterR.y * std::sin( b ) };
            mb.vertex( p0, up, c );
            mb.vertex( p2, up, c );
            mb.vertex( p1, up, c );
        }
        m_water = mb.build();
    }
}

void World::dress( int quality, bool night )
{
    quality = std::clamp( quality, 0, 2 );
    if ( !m_resort || ( quality == m_dressQuality && night == m_dressNight ) ) return;
    m_dressQuality = quality;
    m_dressNight = night;
    buildDressing();
    m_tv.avoid( m_dress.forest() );
}

void World::unload()
{
    for ( Mesh &m : m_meshes )
        if ( m.vertexCount ) UnloadMesh( m );
    m_meshes.clear();
    for ( Mesh *m : { &m_terrain, &m_far, &m_slope, &m_flag, &m_lamps, &m_patch, &m_gateBar, &m_signs, &m_banners } )
    {
        if ( m->vertexCount ) UnloadMesh( *m );
        *m = Mesh{};
    }
    m_flagPoles.clear();
    m_tv.unload();
    m_spectators.clear();
    m_dress.unload();
    if ( m_water.vertexCount ) UnloadMesh( m_water );
    m_water = Mesh{};
}

float World::baseY( float x ) const
{
    const Hill   &h = *m_hill;
    const float   s = h.spec().m_tableHeight;
    const Vector2 end = h.pointAtDistance( h.profileLength() );
    if ( x >= 0.0f && x <= end.x ) return h.groundY( x );
    if ( x > end.x ) return end.y + ( x - end.x ) * 0.06f;
    // Under the inrun: the ground falls away from it towards the top, where the start stands on a tower.
    auto inrunY = [&]( float px )
    {
        if ( px <= m_inrunXY.front().x )
        {
            const Vector2 a = m_inrunXY[0], b = m_inrunXY[1];
            return a.y + ( px - a.x ) * ( b.y - a.y ) / ( b.x - a.x );
        }
        for ( size_t i = 1; i < m_inrunXY.size(); ++i )
            if ( m_inrunXY[i].x >= px )
            {
                const Vector2 a = m_inrunXY[i - 1], b = m_inrunXY[i];
                return lerpf( a.y, b.y, ( px - a.x ) / std::max( b.x - a.x, 1e-4f ) );
            }
        return m_inrunXY.back().y;
    };
    const float top = m_inrunXY.front().x;
    if ( x >= top ) return inrunY( x ) - ( s + 0.10f * -x );
    const float yTop = inrunY( top ) - ( s + 0.10f * -top );
    return yTop + ( top - x ) * 0.42f;
}

float World::clearHalfWidth( float x ) const
{
    const Hill &h = *m_hill;
    if ( x < 0.0f ) return x < m_inrunXY.front().x + 4.0f ? 9.0f : 5.0f;
    const float d = h.distanceAt( x );
    float       hw = h.widthAt( d ) * 0.5f + 3.5f;
    // The outrun: room for the stands.
    hw += 24.0f * smooth01( ( d - ( h.transitionEnd() - 45.0f ) ) / 30.0f );
    const Vector2 end = h.pointAtDistance( h.profileLength() );
    if ( x > end.x ) hw += ( x - end.x ) * 0.35f;
    return hw;
}

float World::terrainRaw( float x, float z ) const
{
    const float b = baseY( x );
    const float hw = clearHalfWidth( x );
    const float az = std::fabs( z );
    const float d = std::max( 0.0f, az - hw );
    const float big = ( fbm( x * 0.0035f + 3.1f, z * 0.0035f - 1.7f ) - 0.5f ) * 120.0f * m_reliefScale * smooth01( d / 120.0f );
    const float mid = ( fbm( x * 0.011f - 7.3f, z * 0.011f + 2.9f ) - 0.5f ) * 34.0f * m_reliefScale * smooth01( d / 45.0f );
    const float small = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 7.0f * smooth01( d / 25.0f );
    const float cx = 0.5f * ( m_xMin + m_xMax );
    // The valley's walls, running out in ridges towards its ends.
    const float side = ( 0.12f * d + 0.0013f * d * d ) * ( 1.0f - smooth01( ( std::fabs( x - cx ) - 900.0f ) / 2700.0f ) );
    const float r = std::hypot( x - cx, z );
    // The mountains far off, rising from the valley's floor (without d they stood beside the cleared strip as a cliff of
    // hundreds of metres: seen along it from the outrun an upright edge against the sky).
    const float far = 0.00006f * std::max( 0.0f, r - 600.0f ) * std::max( 0.0f, r - 600.0f ) * smooth01( d / 1300.0f );
    const float h = b + side + big + mid + small + far;
    // Inside the cleared strip the ground hides just below the hill's own surfaces.
    const float t = smooth01( ( az - hw + 1.5f ) / 3.0f );
    return lerpf( b - 0.6f, h, t );
}

float World::terrainY( float x, float z ) const
{
    float land = terrainRaw( x, z );
    // The hamlets' benches: level ground of a round shape, eased into the slope round it.
    for ( const Vector3 &b : m_terraces )
    {
        const float m = 1.0f - smooth01( ( std::hypot( x - b.x, z - b.z ) - 42.0f ) / 46.0f );
        if ( m > 0.0f ) land = lerpf( land, b.y, m );
    }
    if ( m_waterKind == WaterE::NONE ) return land;
    // The water's bowl: inside its ellipse the land sinks below the surface, smoothly towards the shore.
    const float ux = ( x - m_waterC.x ) / m_waterR.x, uz = z / m_waterR.y;
    const float in = smooth01( ( 1.0f - ( ux * ux + uz * uz ) ) / 0.35f );
    return lerpf( land, std::min( land, m_waterY - 3.0f ), in );
}

void World::buildTerrain()
{
    // The near terrain on a grid of heights, normals from the neighbours.
    const int          nx = static_cast<int>( ( m_xMax - m_xMin ) / NearStep ) + 1;
    const int          nz = static_cast<int>( 2.0f * m_zMax / NearStep ) + 1;
    std::vector<float> hgt( static_cast<size_t>( nx ) * nz );
    auto               at = [&]( int i, int k ) -> float               &{ return hgt[static_cast<size_t>( k ) * nx + i]; };
    for ( int k = 0; k < nz; ++k )
        for ( int i = 0; i < nx; ++i ) at( i, k ) = terrainY( m_xMin + i * NearStep, -m_zMax + k * NearStep );
    auto normal = [&]( int i, int k )
    {
        const int   i0 = std::max( i - 1, 0 ), i1 = std::min( i + 1, nx - 1 );
        const int   k0 = std::max( k - 1, 0 ), k1 = std::min( k + 1, nz - 1 );
        const float dx = ( at( i1, k ) - at( i0, k ) ) / ( ( i1 - i0 ) * NearStep );
        const float dz = ( at( i, k1 ) - at( i, k0 ) ) / ( ( k1 - k0 ) * NearStep );
        return Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
    };
    auto colour = []( Vector3 n, float x, float z )
    {
        const float rock = smooth01( ( 0.80f - n.y ) / 0.18f ) * ( 0.6f + 0.4f * valueNoise( x * 0.05f, z * 0.05f ) );
        return mixColor( Snow, Rock, rock );
    };
    MeshBuilder mb;
    for ( int k = 0; k + 1 < nz; ++k )
        for ( int i = 0; i + 1 < nx; ++i )
        {
            Vector3   p[4];
            Vector3   n[4];
            const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
            for ( int c = 0; c < 4; ++c )
            {
                p[c] = { m_xMin + ci[c] * NearStep, at( ci[c], ck[c] ), -m_zMax + ck[c] * NearStep };
                n[c] = normal( ci[c], ck[c] );
            }
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order ) mb.vertex( p[o], n[o], colour( n[o], p[o].x, p[o].z ) );
        }
    m_terrain = mb.build();

    // The mountains: a coarse grid of the same heights around it, sunk below the near terrain where they overlap.
    const float cx = 0.5f * ( m_xMin + m_xMax );
    const int   n = static_cast<int>( 2.0f * FarReach / FarStep );
    MeshBuilder far;
    auto        inside = [&]( float x, float z )
    { return x > m_xMin + 2.0f && x < m_xMax - 2.0f && std::fabs( z ) < m_zMax - 2.0f; };
    auto height = [&]( float x, float z )
    {
        float y = terrainY( x, z );
        if ( inside( x, z ) ) y -= 30.0f;
        return y;
    };
    auto farColour = [&]( Vector3 nrm, float x, float z, float y )
    {
        const float rock = smooth01( ( 0.82f - nrm.y ) / 0.2f );
        const float woods =
            smooth01( ( fbm( x * 0.002f, z * 0.002f ) - 0.45f ) * 6.0f ) * smooth01( ( 380.0f - y ) / 120.0f );
        Color c = mixColor( Snow, Forest, woods * 0.85f );
        return mixColor( c, Rock, rock * 0.8f );
    };
    // A node of the grid belongs to up to four cells (six corners): its point, normal (four more looks at the terrain)
    // and colour are made once.
    struct NodeS
    {
        Vector3 m_p;   ///< the point
        Vector3 m_n;   ///< its normal
        Color   m_c;   ///< its colour
    };
    std::unordered_map<std::uint64_t, NodeS> nodes;
    nodes.reserve( static_cast<size_t>( n + 1 ) * static_cast<size_t>( n + 1 ) );
    auto node = [&]( float x, float z ) -> const NodeS &
    {
        std::uint32_t xBits, zBits;
        std::memcpy( &xBits, &x, sizeof xBits );
        std::memcpy( &zBits, &z, sizeof zBits );
        const std::uint64_t key = ( static_cast<std::uint64_t>( xBits ) << 32 ) | zBits;
        auto                at = nodes.find( key );
        if ( at != nodes.end() ) return at->second;
        NodeS       made;
        made.m_p = { x, height( x, z ), z };
        const float e = FarStep * 0.5f;
        const float dx = ( terrainY( x + e, z ) - terrainY( x - e, z ) ) / ( 2.0f * e );
        const float dz = ( terrainY( x, z + e ) - terrainY( x, z - e ) ) / ( 2.0f * e );
        made.m_n = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
        made.m_c = farColour( made.m_n, x, z, made.m_p.y );
        return nodes.emplace( key, made ).first->second;
    };
    for ( int k = 0; k < n; ++k )
        for ( int i = 0; i < n; ++i )
        {
            const float x0 = cx - FarReach + i * FarStep, z0 = -FarReach + k * FarStep;
            const float x1 = x0 + FarStep, z1 = z0 + FarStep;
            if ( inside( x0, z0 ) && inside( x1, z0 ) && inside( x0, z1 ) && inside( x1, z1 ) ) continue;
            const float xs[4] = { x0, x1, x1, x0 }, zs[4] = { z0, z0, z1, z1 };
            const int   order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const NodeS &nd = node( xs[o], zs[o] );
                far.vertex( nd.m_p, nd.m_n, nd.m_c );
            }
        }
    m_far = far.build();
}

void World::buildSlope()
{
    const Hill &h = *m_hill;
    MeshBuilder mb;
    const float step = 1.0f;
    // Across: the landing surface (-1..1 of the half width), then a bank of snow on either side.
    const float across[] = { -1.0f - 3.0f, -1.0f, -0.66f, -0.33f, 0.0f, 0.33f, 0.66f, 1.0f, 1.0f + 3.0f };
    const int   cols = sizeof( across ) / sizeof( across[0] );
    auto        point = [&]( float d, int c, Vector3 &p, Vector3 &n, Vector2 &uv )
    {
        const Vector2 q = h.pointAtDistance( d );
        const float   a = h.angleAtDistance( d );
        const float   hw = h.widthAt( d ) * 0.5f;
        const float   v = across[c];
        float         z, lift = 0.0f;
        if ( std::fabs( v ) <= 1.0f )
            z = v * hw;
        else
        {
            z = std::copysign( hw + ( std::fabs( v ) - 1.0f ), v );
            lift = 0.7f;
        }
        p = { q.x, q.y + lift, z };
        n = { std::sin( a ), std::cos( a ), 0.0f };
        if ( lift > 0.0f ) n = Vector3Normalize( n + Vector3{ 0.0f, 0.0f, -std::copysign( 0.25f, v ) } );
        uv = { d, z / hw };
    };
    for ( float d = 0.0f; d < h.profileLength() - 1e-3f; d += step )
    {
        const float d1 = std::min( d + step, h.profileLength() );
        for ( int c = 0; c + 1 < cols; ++c )
        {
            Vector3 p[4], n[4];
            Vector2 uv[4];
            point( d, c, p[0], n[0], uv[0] );
            point( d1, c, p[1], n[1], uv[1] );
            point( d1, c + 1, p[2], n[2], uv[2] );
            point( d, c + 1, p[3], n[3], uv[3] );
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order ) mb.vertex( p[o], n[o], Snow, uv[o] );
        }
    }
    m_slope = mb.build();
}

void inrunShape( MeshBuilder &mb, const Hill &h )
{
    const float L = h.inrunLength();
    const float deckHalf = InrunDeckHalf;
    // The deck with its ice track, the walls, the slab below.
    for ( float u = -12.0f; u < L - 1e-3f; u += 1.0f )
    {
        const float       u1 = std::min( u + 1.0f, L );
        const InrunPointS a = h.inrunAt( u ), b = h.inrunAt( u1 );
        const Vector3     na = { std::sin( a.m_angle ), std::cos( a.m_angle ), 0.0f };
        const Vector3     nb = { std::sin( b.m_angle ), std::cos( b.m_angle ), 0.0f };
        auto              at = [&]( const InrunPointS &p, const Vector3 &n, float z, float up )
        { return Vector3{ p.m_pos.x, p.m_pos.y, z } + n * up; };
        const Color deck = { 226, 232, 240, 255 };
        mb.quad( at( a, na, -deckHalf, 0 ), at( a, na, deckHalf, 0 ), at( b, nb, deckHalf, 0 ),
                 at( b, nb, -deckHalf, 0 ), deck );
        for ( float side : { -1.0f, 1.0f } )
        {
            // The left side is the right one mirrored: its faces are wound the other way round, so that they still face
            // up and inwards (with the back faces culled a mirrored quad would vanish: the left groove did, at the resort
            // hills, where the culling is on when the inrun is drawn).
            auto face = [&]( Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Color col )
            {
                if ( side > 0.0f )
                    mb.quad( p0, p1, p2, p3, col );
                else
                    mb.quad( p3, p2, p1, p0, col );
            };
            // The two grooves of the track, right under the skis (their centres 0.11 m from the middle).
            const float z0 = side * 0.040f, z1 = side * 0.180f;
            const Color ice = { 92, 122, 170, 255 };
            face( at( a, na, z0, 0.012f ), at( a, na, z1, 0.012f ), at( b, nb, z1, 0.012f ), at( b, nb, z0, 0.012f ), ice );
            // Walls.
            const float zw = side * deckHalf, zo = side * ( deckHalf + 0.2f );
            const Color wall = { 205, 208, 214, 255 };
            face( at( a, na, zw, 0 ), at( a, na, zw, 0.4f ), at( b, nb, zw, 0.4f ), at( b, nb, zw, 0 ), wall );
            face( at( a, na, zw, 0.4f ), at( a, na, zo, 0.4f ), at( b, nb, zo, 0.4f ), at( b, nb, zw, 0.4f ), wall );
            face( at( a, na, zo, 0.4f ), at( a, na, zo, -0.6f ), at( b, nb, zo, -0.6f ), at( b, nb, zo, 0.4f ),
                  { 150, 154, 162, 255 } );
        }
        mb.quad( at( a, na, -deckHalf - 0.2f, -0.6f ), at( b, nb, -deckHalf - 0.2f, -0.6f ),
                 at( b, nb, deckHalf + 0.2f, -0.6f ), at( a, na, deckHalf + 0.2f, -0.6f ), { 90, 94, 102, 255 } );
    }
}

void World::buildStructures()
{
    const Hill      &h = *m_hill;
    const HillSpecS &spec = h.spec();
    const float      L = h.inrunLength();
    MeshBuilder      mb, signs;
    const float      deckHalf = InrunDeckHalf;
    const unsigned   seed = spec.m_seed;

    // The inrun: the deck with its ice track, walls, the slab below (inrunShape()), rails.
    inrunShape( mb, h );
    // Sponsors' boards on the inrun's outer walls, from a quarter of the way down to the table, both sides.
    for ( float u = std::floor( L * 0.25f ); u + 4.0f < L - spec.m_tableLength - 4.0f; u += 4.5f )
    {
        const InrunPointS a = h.inrunAt( u ), b = h.inrunAt( u + 4.0f );
        const Vector3     na = { std::sin( a.m_angle ), std::cos( a.m_angle ), 0.0f };
        const Vector4     cell = signCell( SignE::SPONSOR, venueSponsor( seed + 5u, static_cast<int>( u / 4.5f ) ) );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float z = side * ( deckHalf + 0.215f );
            addSign( signs, Vector3{ a.m_pos.x, a.m_pos.y, z } - na * 0.55f,
                     Vector3{ b.m_pos.x, b.m_pos.y, z } - na * 0.55f, na * 0.85f, cell );
        }
    }
    // The edge: a blue line across the table, the table's block down to the ground.
    {
        const InrunPointS e = h.inrunAt( L - 0.25f );
        const Vector3     n = { std::sin( e.m_angle ), std::cos( e.m_angle ), 0.0f };
        const Vector3     t = { std::cos( e.m_angle ), -std::sin( e.m_angle ), 0.0f };
        mb.box( Vector3{ e.m_pos.x, e.m_pos.y, 0.0f } + n * 0.02f, t * 0.12f, n * 0.02f, { 0, 0, deckHalf },
                { 24, 60, 170, 255 } );
        const float s = spec.m_tableHeight;
        const float tx = h.inrunAt( L - spec.m_tableLength - 6.0f ).m_pos.x;
        for ( float x = tx; x < -0.05f; x += 1.0f )
        {
            const float x1 = std::min( x + 1.0f, 0.0f );
            const float y0 = h.inrunAt( L + x / std::cos( spec.m_tableAngle * DegToRad ) ).m_pos.y - 0.6f;
            const float y1 = h.inrunAt( L + x1 / std::cos( spec.m_tableAngle * DegToRad ) ).m_pos.y - 0.6f;
            const float g0 = baseY( x ) - 0.5f, g1 = baseY( x1 ) - 0.5f;
            for ( float z : { -deckHalf - 0.2f, deckHalf + 0.2f } )
                mb.quadFacing( { x, g0, z }, { x1, g1, z }, { x1, y1, z }, { x, y0, z }, { 0.0f, 0.0f, z }, Concrete );
        }
        mb.quad( { 0.0f, -0.6f, -deckHalf - 0.2f }, { 0.0f, -0.6f, deckHalf + 0.2f },
                 { 0.0f, -s - 0.5f, deckHalf + 0.2f }, { 0.0f, -s - 0.5f, -deckHalf - 0.2f }, Concrete );
    }
    // Pillars under the inrun, braced.
    for ( float u = 3.0f; u < L - spec.m_tableLength - 6.0f; u += 9.0f )
    {
        const InrunPointS p = h.inrunAt( u );
        const float       top = p.m_pos.y - 0.6f;
        const float       ground = baseY( p.m_pos.x ) - 0.5f;
        if ( top - ground < 0.5f ) continue;
        for ( float z : { -1.4f, 1.4f } )
            mb.box( { p.m_pos.x, 0.5f * ( top + ground ), z }, { 0.18f, 0, 0 }, { 0, 0.5f * ( top - ground ), 0 },
                    { 0, 0, 0.18f }, Steel );
        for ( float y = top - 3.0f; y > ground + 1.0f; y -= 5.0f )
        {
            mb.tube( { p.m_pos.x, y, -1.4f }, { p.m_pos.x, y - 2.5f, 1.4f }, 0.06f, 5, Steel );
            mb.tube( { p.m_pos.x, y - 2.5f, -1.4f }, { p.m_pos.x, y, 1.4f }, 0.06f, 5, Steel );
        }
    }
    // Rails along the inrun.
    for ( float u = -10.0f; u < L - spec.m_tableLength - 2.0f; u += 2.5f )
    {
        const InrunPointS a = h.inrunAt( u ), b = h.inrunAt( u + 2.5f );
        const Vector3     na = { std::sin( a.m_angle ), std::cos( a.m_angle ), 0.0f };
        const Vector3     nb = { std::sin( b.m_angle ), std::cos( b.m_angle ), 0.0f };
        for ( float z : { -2.05f, 2.05f } )
        {
            const Vector3 pa = Vector3{ a.m_pos.x, a.m_pos.y, z } + na * 0.4f;
            const Vector3 pb = Vector3{ b.m_pos.x, b.m_pos.y, z } + nb * 0.4f;
            mb.tube( pa, pa + na * 0.9f, 0.03f, 4, { 175, 180, 190, 255 } );
            mb.tube( pa + na * 0.9f, pb + nb * 0.9f, 0.035f, 4, { 175, 180, 190, 255 } );
        }
    }
    // The start: the bar the jumper sits on, the start hut behind it on its platform.
    {
        const InrunPointS g = h.inrunAt( 0.0f );
        const Vector3     n = { std::sin( g.m_angle ), std::cos( g.m_angle ), 0.0f };
        // The bar a little above the gate, where the jumper sits (his feet are at the gate itself): low enough for
        // a seat with the knees bent about a right angle (Figure's posture on the bar keeps to it).
        const InrunPointS b = h.inrunAt( -0.58f );
        const Vector3     c = Vector3{ b.m_pos.x, b.m_pos.y, 0.0f } + n * 0.40f;
        mb.tube( c + Vector3{ 0, 0, -deckHalf }, c + Vector3{ 0, 0, deckHalf }, 0.045f, 6, { 210, 50, 40, 255 } );
        for ( float z : { -deckHalf, deckHalf } )
            mb.tube( Vector3{ b.m_pos.x, b.m_pos.y, z }, c + Vector3{ 0, 0, z }, 0.05f, 6, { 70, 70, 76, 255 } );
        const InrunPointS top = h.inrunAt( -12.0f );
        const Vector3     base = { top.m_pos.x - 4.0f, top.m_pos.y, 0.0f };
        mb.cube( base + Vector3{ 0.0f, -0.3f, 0.0f }, { 12.0f, 0.6f, 9.0f }, Concrete );
        mb.cube( base + Vector3{ -1.5f, 1.8f, 0.0f }, { 6.0f, 3.6f, 6.5f }, { 150, 96, 62, 255 } );
        // START on both its sides.
        for ( float side : { -1.0f, 1.0f } )
            addSign( signs, base + Vector3{ -4.2f, 2.55f, side * 3.27f }, base + Vector3{ 1.2f, 2.55f, side * 3.27f },
                     { 0.0f, 0.68f, 0.0f }, signCell( SignE::BANNER, B_START ) );
        mb.box( base + Vector3{ -1.5f, 3.9f, 0.0f }, { 3.6f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, 3.9f },
                { 64, 64, 74, 255 } );
        mb.cube( base + Vector3{ 1.52f, 2.0f, 0.0f }, { 0.06f, 1.2f, 4.0f }, { 40, 60, 90, 255 } );
        const float ground = baseY( base.x ) - 1.0f;
        for ( float dx : { -5.0f, 1.0f } )
            for ( float z : { -3.5f, 3.5f } )
                mb.box( { base.x + dx, 0.5f * ( base.y - 0.6f + ground ), z }, { 0.25f, 0, 0 },
                        { 0, 0.5f * ( base.y - 0.6f - ground ), 0 }, { 0, 0, 0.25f }, Steel );
    }
    // The judges' tower beside the landing hill.
    {
        const float   d = spec.m_k * 0.55f;
        const Vector2 q = h.pointAtDistance( d );
        const float   z = h.widthAt( d ) * 0.5f + 20.0f;
        const float   ground = terrainY( q.x, z ) - 1.0f;
        const float   height = std::max( 12.0f, q.y + 8.0f - ground );
        mb.box( { q.x, ground + height * 0.5f, z }, { 4.0f, 0, 0 }, { 0, height * 0.5f, 0 }, { 0, 0, 3.5f },
                { 206, 206, 200, 255 } );
        mb.box( { q.x, ground + height - 2.2f, z - 3.55f }, { 3.8f, 0, 0 }, { 0, 1.1f, 0 }, { 0, 0, 0.05f },
                { 36, 56, 86, 255 } );
        mb.box( { q.x, ground + height + 0.25f, z }, { 4.6f, 0, 0 }, { 0, 0.25f, 0 }, { 0, 0, 4.2f },
                { 70, 70, 80, 255 } );
        // The timekeeper's banner under the judges' windows, facing the hill.
        addSign( signs, { q.x - 3.6f, ground + height - 4.05f, z - 3.52f },
                 { q.x + 3.6f, ground + height - 4.05f, z - 3.52f }, { 0.0f, 0.9f, 0.0f },
                 signCell( SignE::BANNER, B_TIMING ) );
    }
    // Boards along the landing hill and the outrun, distance posts, floodlight masts, flag poles.
    const float boardEnd = h.outrunEnd() - 2.0f;
    int         seg = 0;
    for ( float d = 2.0f; d < boardEnd; d += 3.0f, ++seg )
    {
        const Vector2 a = h.pointAtDistance( d ), b = h.pointAtDistance( d + 3.0f );
        const float   ha = h.widthAt( d ) * 0.5f + 0.4f, hb = h.widthAt( d + 3.0f ) * 0.5f + 0.4f;
        const float   tall = 0.85f;
        // The sponsors take turns, two boards each; the event's own banner now and then.
        const Vector4 cell = seg % 14 == 13 ? signCell( SignE::BANNER, B_EVENT )
                                            : signCell( SignE::SPONSOR, venueSponsor( seed, seg / 2 ) );
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 pa = { a.x, a.y + 0.45f, side * ha }, pb = { b.x, b.y + 0.45f, side * hb };
            addSign( signs, pa, pb, { 0, tall, 0 }, cell );
            mb.quadFacing( pa + Vector3{ 0, tall, 0 }, pb + Vector3{ 0, tall, 0 }, pb + Vector3{ 0, tall, side * 0.08f },
                           pa + Vector3{ 0, tall, side * 0.08f }, { 0, 1, 0 }, { 220, 220, 225, 255 } );
        }
    }
    for ( float d = std::floor( spec.m_k * 0.5f / 10.0f ) * 10.0f; d <= spec.m_hs + 10.0f; d += 10.0f )
    {
        const Vector2 q = h.pointAtDistance( d );
        const float   z = h.widthAt( d ) * 0.5f + 1.4f;
        const bool    key = std::fabs( d - spec.m_k ) < 5.0f || std::fabs( d - spec.m_hs ) < 5.0f;
        for ( float side : { -1.0f, 1.0f } )
        {
            mb.tube( { q.x, q.y + 0.6f, side * z }, { q.x, q.y + 2.4f, side * z }, 0.04f, 4, Steel );
            mb.box( { q.x, q.y + 2.6f, side * z }, { 0.5f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.04f },
                    key ? Color{ 210, 30, 30, 255 } : Color{ 24, 50, 140, 255 } );
        }
    }
    // Floodlight masts along the hill; their lamps are a mesh of their own (they glow at night).
    MeshBuilder lamps;
    const Color lampColor = { 255, 246, 220, 255 };
    m_beams.clear();
    for ( float share : { 0.15f, 0.55f, 0.95f, 1.35f } )
    {
        const float   d = spec.m_k * share;
        const Vector2 q = h.pointAtDistance( d );
        for ( float side : { -1.0f, 1.0f } )
        {
            const float z = side * ( h.widthAt( d ) * 0.5f + 11.0f );
            const float ground = terrainY( q.x, z ) - 0.5f;
            mb.tube( { q.x, ground, z }, { q.x, ground + 30.0f, z }, 0.3f, 6, Steel );
            mb.box( { q.x, ground + 30.5f, z + side * 0.25f }, { 1.7f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.2f },
                    { 60, 62, 70, 255 } );
            lamps.box( { q.x, ground + 30.5f, z - side * 0.05f }, { 1.5f, 0, 0 }, { 0, 0.85f, 0 }, { 0, 0, 0.05f },
                       lampColor );
            // Its beam: across the hill and a little down it, onto the far half of the snow.
            const float   tx = h.pointAtDistance( std::min( d + 12.0f, h.profileLength() ) ).x;
            const Vector3 to = { tx, h.groundY( tx ), -side * 4.0f };
            m_beams.push_back( { { q.x, ground + 30.2f, z - side * 0.3f }, to, 11.0f } );
        }
    }
    // The last two masts light the outrun as well, where the jumpers come to a stop (wide, so no cone shows in the haze).
    m_floods = m_beams;
    {
        const float x0 = h.pointAtDistance( h.transitionEnd() ).x, x1 = h.pointAtDistance( h.profileLength() ).x;
        for ( float share : { 0.20f, 0.60f, 1.0f } )
            for ( size_t k = m_beams.size() - 2; k < m_beams.size(); ++k )
            {
                const Vector3 from = m_beams[k].m_from;
                const float   x = lerpf( x0, x1, share );
                m_floods.push_back( { from, { x, h.groundY( x ), from.z * 0.25f }, 0.34f * std::max( x - from.x, 40.0f ) } );
            }
    }
    // Small lamps along the inrun's rails.
    for ( float u = 4.0f; u < L - spec.m_tableLength; u += 12.0f )
    {
        const InrunPointS p = h.inrunAt( u );
        const Vector3     n = { std::sin( p.m_angle ), std::cos( p.m_angle ), 0.0f };
        for ( float z : { -2.05f, 2.05f } )
            lamps.box( Vector3{ p.m_pos.x, p.m_pos.y, z } + n * 1.45f, { 0.12f, 0, 0 }, { 0, 0.08f, 0 },
                       { 0, 0, 0.12f }, lampColor );
    }
    m_lamps = lamps.build();
    int flagIndex = 0;
    for ( float share : { 0.30f, 0.45f, 0.60f, 0.75f, 0.90f, 1.05f } )
    {
        const float   d = spec.m_k * share;
        const Vector2 q = h.pointAtDistance( d );
        const float   side = ( flagIndex++ % 2 ) ? 1.0f : -1.0f;
        const float   z = side * ( h.widthAt( d ) * 0.5f + 2.2f );
        mb.tube( { q.x, q.y + 0.5f, z }, { q.x, q.y + 5.0f, z }, 0.04f, 5, { 200, 200, 205, 255 } );
        m_flagPoles.push_back( { q.x, q.y + 5.0f, z } );
    }
    m_meshes.push_back( mb.build() );
    m_signs = signs.build();

    // The wind flags turn with the wind: seen from either side, so both sides are built.
    MeshBuilder flag;
    flag.sheet( { 0.0f, -0.5f, 0.0f }, { 0.5f, -0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f }, { 0.0f, 0.5f, 0.0f },
                { 220, 30, 30, 255 } );
    flag.sheet( { 0.5f, -0.5f, 0.0f }, { 1.0f, -0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f }, { 0.5f, 0.5f, 0.0f },
                { 245, 245, 245, 255 } );
    m_flag = flag.build();

    MeshBuilder patch;
    patch.quad( { 0.0f, 0.0f, -0.5f }, { 0.0f, 0.0f, 0.5f }, { 1.0f, 0.0f, 0.5f }, { 1.0f, 0.0f, -0.5f }, WHITE );
    m_patch = patch.build();

    // Like the top gate's bar in buildStructures(): red, 0.40 m over the deck, on two grey posts at the walls.
    MeshBuilder bar;
    const float half = 1.8f;
    bar.tube( { 0.0f, 0.40f, -half }, { 0.0f, 0.40f, half }, 0.045f, 6, { 210, 50, 40, 255 } );
    for ( float z : { -half, half } ) bar.tube( { 0.0f, 0.0f, z }, { 0.0f, 0.40f, z }, 0.05f, 6, { 70, 70, 76, 255 } );
    m_gateBar = bar.build();
}

void World::drawGateBar( Renderer &r, float u ) const
{
    const InrunPointS b = m_hill->inrunAt( u - 0.58f );
    const Vector3     t = { std::cos( b.m_angle ), -std::sin( b.m_angle ), 0.0f };
    const Vector3     n = { std::sin( b.m_angle ), std::cos( b.m_angle ), 0.0f };
    Matrix            m = MatrixIdentity();
    m.m0 = t.x, m.m1 = t.y, m.m2 = 0.0f;
    m.m4 = n.x, m.m5 = n.y, m.m6 = 0.0f;
    m.m12 = b.m_pos.x, m.m13 = b.m_pos.y, m.m14 = 0.0f;
    r.draw( m_gateBar, SurfaceE::PLAIN, m );
}

void World::drawTableZone( Renderer &r, float from, float to, Color tint, bool glow ) const
{
    const Hill &h = *m_hill;
    const float L = h.inrunLength();
    from = clampf( from, 0.0f, h.spec().m_tableLength );
    to = clampf( to, 0.0f, from );
    if ( from - to < 0.02f ) return;
    const InrunPointS a = h.inrunAt( L - from ), b = h.inrunAt( L - to );
    const Vector3     n = { std::sin( a.m_angle ), std::cos( a.m_angle ), 0.0f };
    const Vector3     p = Vector3{ a.m_pos.x, a.m_pos.y, 0.0f } + n * 0.02f;
    // The square stretched along the table, across the deck between the walls.
    Matrix m = MatrixIdentity();
    m.m0 = b.m_pos.x - a.m_pos.x, m.m1 = b.m_pos.y - a.m_pos.y, m.m2 = 0.0f;
    m.m4 = n.x, m.m5 = n.y, m.m6 = 0.0f;
    m.m8 = 0.0f, m.m9 = 0.0f, m.m10 = 2.8f;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    r.draw( m_patch, glow ? SurfaceE::GLOW : SurfaceE::PLAIN, m, tint );
}

void World::buildTrees()
{
    // A resort's forest and village come with its dressing (buildDressing()).
    if ( m_resort ) return;
    Rng           rng( m_hill->spec().m_seed * 101u + 3u );
    MeshBuilder   mb;
    const float   cell = 8.0f;
    const float   d0 = m_hill->spec().m_k * 0.55f;
    const Vector2 tower = { m_hill->pointAtDistance( d0 ).x, m_hill->widthAt( d0 ) * 0.5f + 20.0f };
    // Beyond the outrun the valley floor is forest and a village, with a road through the middle.
    const float          valley = m_hill->pointAtDistance( m_hill->profileLength() ).x + 30.0f;
    std::vector<Vector2> houses;
    for ( int i = 0; i < 40; ++i )
    {
        const float hx = valley + 40.0f + rng.range( 0.0f, 240.0f );
        const float hz = rng.range( -90.0f, 90.0f );
        if ( std::fabs( hz ) < 10.0f ) continue;
        bool free = true;
        for ( const Vector2 &o : houses ) free = free && std::hypot( o.x - hx, o.y - hz ) > 16.0f;
        if ( !free ) continue;
        houses.push_back( { hx, hz } );
        const float y = terrainY( hx, hz );
        const float w = rng.range( 7.0f, 12.0f ), l = rng.range( 9.0f, 15.0f ), wall = rng.range( 4.0f, 6.5f );
        const Color walls[] = { { 236, 228, 210, 255 }, { 150, 100, 66, 255 }, { 210, 196, 170, 255 } };
        const Color c = walls[rng.below( 3 )];
        mb.cube( { hx, y + wall * 0.5f - 0.5f, hz }, { l, wall + 1.0f, w }, c );
        // The roof: two snowy slopes and the gables.
        const float   top = y - 0.5f + wall + w * 0.35f;
        const Vector3 a = { hx - l * 0.55f, y - 0.5f + wall, hz - w * 0.6f },
                      b = { hx + l * 0.55f, y - 0.5f + wall, hz - w * 0.6f };
        const Vector3 c2 = { hx + l * 0.55f, top, hz }, d2 = { hx - l * 0.55f, top, hz };
        const Vector3 e = { hx - l * 0.55f, y - 0.5f + wall, hz + w * 0.6f },
                      f = { hx + l * 0.55f, y - 0.5f + wall, hz + w * 0.6f };
        const Color   roof = { 236, 240, 248, 255 };
        // (Each slope wound to face up and out: the other way round they vanished from above with the back faces culled.)
        const float rise = top - a.y;
        mb.quadFacing( a, b, c2, d2, { 0.0f, w * 0.6f, -rise }, roof );
        mb.quadFacing( f, e, d2, c2, { 0.0f, w * 0.6f, rise }, roof );
        mb.triangle( { hx - l * 0.5f, y - 0.5f + wall, hz - w * 0.5f },
                     { hx - l * 0.5f, y - 0.5f + wall, hz + w * 0.5f }, { hx - l * 0.5f, top, hz }, c );
        mb.triangle( { hx + l * 0.5f, y - 0.5f + wall, hz + w * 0.5f },
                     { hx + l * 0.5f, y - 0.5f + wall, hz - w * 0.5f }, { hx + l * 0.5f, top, hz }, c );
    }
    for ( float x = m_xMin + 10.0f; x < m_xMax - 10.0f; x += cell )
        for ( float z = -m_zMax + 10.0f; z < m_zMax - 10.0f; z += cell )
        {
            const float px = x + rng.range( -3.5f, 3.5f ), pz = z + rng.range( -3.5f, 3.5f );
            const float d = px > valley ? std::fabs( pz ) - 8.0f : std::fabs( pz ) - clearHalfWidth( px );
            bool        nearHouse = false;
            for ( const Vector2 &o : houses ) nearHouse = nearHouse || std::hypot( o.x - px, o.y - pz ) < 12.0f;
            if ( nearHouse ) continue;
            if ( d < 5.0f ) continue;
            const float dense = fbm( px * 0.012f + 5.0f, pz * 0.012f );
            if ( dense < 0.42f - 0.05f * smooth01( ( 30.0f - d ) / 25.0f ) ) continue;
            if ( std::hypot( px - tower.x, std::fabs( pz ) - tower.y ) < 14.0f ) continue;
            const float y = terrainY( px, pz );
            const float e = 2.0f;
            const float slope = std::hypot( terrainY( px + e, pz ) - terrainY( px - e, pz ),
                                            terrainY( px, pz + e ) - terrainY( px, pz - e ) ) /
                                ( 2.0f * e );
            if ( slope > 1.1f ) continue;
            addTree( mb, { px, y - 0.3f, pz }, rng.range( 9.0f, 21.0f ), rng );
        }
    m_meshes.push_back( mb.build() );
    m_treeMesh = static_cast<int>( m_meshes.size() ) - 1;
}

void World::buildCrowd()
{
    const Hill &h = *m_hill;
    Rng         rng( h.spec().m_seed * 211u + 9u );
    MeshBuilder    stands, banners;
    const unsigned seedOf = h.spec().m_seed;
    // A spectator's place (Fans dresses them), watching the outrun a little up the hill, where the jumpers land.
    m_spectators.clear();
    auto person = [&]( Vector3 feet ) { addSpectator( m_spectators, feet, { feet.x - 25.0f, feet.y, 0.0f }, rng ); };
    // The stands on both sides of the outrun, terraced; where the outrun climbs a counter hill the crowd stands
    // on its slopes instead.
    const float d0 = h.transitionEnd() - 25.0f, d1 = h.outrunEnd() - 15.0f;
    if ( h.spec().m_counterHill > 0.0f )
    {
        for ( float d = d0; d < h.profileLength() - 6.0f; d += 0.75f )
            for ( float side : { -1.0f, 1.0f } )
                for ( int r = 0; r < 9; ++r )
                {
                    if ( rng.uniform() > 0.7f ) continue;
                    const Vector2 q = h.pointAtDistance( d + rng.range( -0.25f, 0.25f ) );
                    const float   z = side * ( h.widthAt( d ) * 0.5f + 3.6f + r * 0.95f + rng.range( -0.2f, 0.2f ) );
                    person( { q.x, terrainY( q.x, z ) - 0.05f + r * 0.12f, z } );
                }
    }
    else
    {
        const int rows = 12;
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( int r = 0; r < rows; ++r )
            {
                const float   z = side * ( h.spec().m_widthOutrun * 0.5f + 3.0f + r * 0.95f + 0.475f );
                const Vector2 a = h.pointAtDistance( d0 ), b = h.pointAtDistance( d1 );
                const float   top = std::max( a.y, b.y ) + 0.45f * ( r + 1 );
                const float   bottom = std::min( a.y, b.y ) - 1.0f;
                stands.box( { 0.5f * ( a.x + b.x ), 0.5f * ( top + bottom ), z }, { 0.5f * ( b.x - a.x ), 0, 0 },
                            { 0, 0.5f * ( top - bottom ), 0 }, { 0, 0, 0.475f }, Concrete );
                for ( float x = a.x + 1.0f; x < b.x - 1.0f; x += 0.72f )
                    if ( rng.uniform() < 0.78f ) person( { x + rng.range( -0.15f, 0.15f ), top, z } );
            }
            // On the stands' front the fans' banners and the event's, hung below the first row; on the top row the
            // flags of the nations, on poles.
            const Vector2 a = h.pointAtDistance( d0 ), b = h.pointAtDistance( d1 );
            const float   front = side * ( h.spec().m_widthOutrun * 0.5f + 3.0f - 0.03f );
            const float   top = std::max( a.y, b.y ) + 0.45f;
            int           k = 0;
            for ( float x = a.x + 3.0f; x + 3.0f < b.x - 2.0f; x += 7.0f, ++k )
            {
                // (Not from the crowd's random numbers: the spectators stay where they were.)
                const bool    event = k % 4 == 2;
                const float   len = event ? 6.0f : 2.4f + 0.1f * static_cast<float>( k % 5 );
                const float   drop = event ? 0.8f : 0.6f + 0.03f * static_cast<float>( k % 4 );
                const Vector4 cell =
                    event ? signCell( SignE::BANNER, B_EVENT )
                          : signCell( SignE::FAN, k * 3 + ( side > 0.0f ? 1 : 0 ) + static_cast<int>( seedOf ) );
                addSign( banners, { x, top - 0.12f - drop, front }, { x + len, top - 0.12f - drop, front },
                         { 0.0f, drop, 0.0f }, cell );
            }
            static const char *const Codes[] = { "GER", "AUT", "SLO", "ITA", "FRA", "NOR", "FIN",
                                                 "SWE", "JPN", "SUI", "POL", "CZE", "USA", "CAN" };
            const float              back = side * ( h.spec().m_widthOutrun * 0.5f + 3.0f + rows * 0.95f - 0.2f );
            const float              high = top + 0.45f * ( rows - 1 );
            int                      f = side > 0.0f ? 0 : 7;
            for ( float x = a.x + 4.0f; x < b.x - 2.0f; x += 9.0f, ++f )
            {
                stands.tube( { x, high - 0.5f, back }, { x, high + 5.0f, back }, 0.05f, 5, { 205, 208, 214, 255 } );
                addFlag( banners, { x, high + 4.9f, back }, { 0.3f, 0.0f, -side }, 1.6f, Codes[f % 14], x * 0.37f );
            }
        }
    }
    // The places of the real fans: in front of the stands along the outrun, and beside the landing area.
    m_fanSpots.clear();
    for ( float d = h.transitionEnd() - 18.0f; d < h.transitionEnd() + 34.0f; d += 3.2f )
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector2 q = h.pointAtDistance( d + rng.range( -0.8f, 0.8f ) );
            const float   z = side * ( h.widthAt( d ) * 0.5f + 1.75f );
            m_fanSpots.push_back( { q.x, q.y + 0.42f, z } );
        }
    for ( float d = h.spec().m_k - 12.0f; d < h.spec().m_hs + 6.0f; d += 7.0f )
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector2 q = h.pointAtDistance( d + rng.range( -1.5f, 1.5f ) );
            const float   z = side * ( h.widthAt( d ) * 0.5f + 2.95f );
            m_fanSpots.push_back( { q.x, q.y + 0.68f, z } );
        }
    // Along the landing hill, standing in the snow behind the boards.
    for ( float d = h.spec().m_k * 0.6f; d < h.spec().m_hs + 8.0f; d += 0.8f )
        for ( float side : { -1.0f, 1.0f } )
            for ( int r = 0; r < 3; ++r )
            {
                if ( rng.uniform() > 0.45f ) continue;
                const Vector2 q = h.pointAtDistance( d + rng.range( -0.3f, 0.3f ) );
                const float   z = side * ( h.widthAt( d ) * 0.5f + 4.0f + r * 1.1f + rng.range( -0.3f, 0.3f ) );
                person( { q.x, terrainY( q.x, z ) - 0.05f, z } );
            }
    const Vector2 mid = h.pointAtDistance( 0.5f * ( d0 + d1 ) );
    m_crowdCentre = { mid.x, mid.y + 3.0f, h.spec().m_widthOutrun * 0.5f + 8.0f };
    m_meshes.push_back( stands.build() );
    m_banners = banners.build();
}

void World::buildTv()
{
    // The video wall beyond the outrun's end, looking up the hill (the stands and the jumper coming down see it);
    // a crane before the stands looking at the landing, another in the outrun's corner; cameramen on platforms
    // behind the fans beside the landing hill (the knoll, the K point, past it), photographers kneeling inside the
    // boards where the outrun's transition ends.
    const Hill   &h = *m_hill;
    const float   end = h.profileLength(), half = h.spec().m_widthOutrun * 0.5f;
    const Vector2 e = h.pointAtDistance( end );
    const float   wx = e.x + 14.0f;
    m_tv.wall( { wx, terrainY( wx, 0.0f ), 0.0f }, { -1.0f, 0.0f, 0.0f }, 14.0f, 3.0f, h.spec().m_name );
    auto onHill = [&]( float d, float z )
    {
        const Vector2 q = h.pointAtDistance( d );
        return Vector3{ q.x, terrainY( q.x, z ), z };
    };
    const Vector2 k = h.pointAtDistance( h.spec().m_k );
    const Vector3 landing = { k.x, k.y, 0.0f };
    const float   dc = h.transitionEnd() - 34.0f;
    m_tv.crane( onHill( dc, -( h.widthAt( dc ) * 0.5f + 7.0f ) ), 7.5f, landing );
    const Vector2 o = h.pointAtDistance( end - 12.0f );
    m_tv.crane( { o.x, terrainY( o.x, half - 5.0f ), half - 5.0f }, 7.0f, onHill( h.transitionEnd(), 0.0f ) );
    int n = 0;
    for ( float d : { h.spec().m_k * 0.5f, h.spec().m_k - 1.5f, h.spec().m_hs + 12.0f } )
    {
        // Right behind the boards on a low platform (the fans stand further out, between the animated ones at the
        // landing; the forest, whose crowns would fill the picture, further still).
        const float   side = n++ % 2 ? 1.0f : -1.0f, z = side * ( h.widthAt( d ) * 0.5f + 2.2f );
        const Vector2 q = h.pointAtDistance( d );
        m_tv.cameraman( { q.x, std::max( terrainY( q.x, z ), q.y + 0.4f ), z }, onHill( d - 25.0f, 0.0f ), 1.2f );
    }
    for ( int i = 0; i < 6; ++i )
    {
        const float   d = h.transitionEnd() + 4.0f + ( i / 2 ) * 2.2f, side = i % 2 ? 1.0f : -1.0f;
        const Vector2 q = h.pointAtDistance( d );
        const float   z = side * ( h.widthAt( d ) * 0.5f - 1.2f );
        m_tv.photographer( { q.x, q.y, z }, landing );
    }
    if ( m_treeMesh >= 0 )
        m_tv.avoid( m_meshes[m_treeMesh] );
    else if ( m_resort )
        m_tv.avoid( m_dress.forest() );
    m_tv.build();
}

void World::draw( Renderer &r, bool night ) const
{
    r.draw( m_far, SurfaceE::SNOW );
    r.draw( m_terrain, SurfaceE::SNOW );
    if ( m_water.vertexCount ) r.draw( m_water, SurfaceE::PLAIN );
    if ( m_resort ) m_dress.draw( r );
    r.draw( m_slope, SurfaceE::HILL );
    for ( size_t i = 0; i < m_meshes.size(); ++i )
        r.draw( m_meshes[i], static_cast<int>( i ) == m_treeMesh ? SurfaceE::TREE : SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_banners, SurfaceE::SIGN );
    if ( night )
        r.draw( m_lamps, SurfaceE::GLOW );
    else
        r.draw( m_lamps, SurfaceE::PLAIN, MatrixIdentity(), { 90, 92, 100, 255 } );
    m_tv.draw( r );
}

Vector3 World::lampZone() const
{
    const Hill &h = *m_hill;
    return { h.inrunAt( -14.0f ).m_pos.x - 10.0f, h.pointAtDistance( h.profileLength() ).x + 10.0f,
             h.spec().m_widthOutrun * 0.5f + 30.0f };
}

void World::drawFlags( Renderer &r, const Wind &wind, float time ) const
{
    for ( size_t i = 0; i < m_flagPoles.size(); ++i )
    {
        const Vector3 top = m_flagPoles[i];
        // The air moves against the jump for a headwind: the flags point up the hill.
        const float ax = -wind.headAt( top.x ), az = wind.side();
        const float speed = std::hypot( ax, az );
        const float yaw = std::atan2( -az, ax ) + 0.15f * std::sin( time * 7.0f + i * 1.7f ) * smooth01( speed / 2.0f );
        const float droop = ( 1.0f - smooth01( speed / 4.0f ) ) * 70.0f * DegToRad;
        Matrix      m = MatrixScale( 1.3f, 0.75f, 1.0f );
        m = MatrixMultiply( m, MatrixRotateZ( -droop ) );
        m = MatrixMultiply( m, MatrixRotateY( yaw ) );
        m = MatrixMultiply( m, MatrixTranslate( top.x, top.y - 0.4f, top.z ) );
        r.draw( m_flag, SurfaceE::PLAIN, m );
    }
}

}   // namespace coldgold
