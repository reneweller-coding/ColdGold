/**
 * @file SkiCrossScenery.cpp
 * @brief The ski cross course's scenery.
 * @author Rene Weller
 */
#include "SkiCrossScenery.h"

#include "Boards.h"

#include "MeshBuilder.h"
#include "Props.h"
#include "Renderer.h"
#include "Rng.h"

#include <algorithm>

namespace coldgold
{

namespace
{

const Color Snow = { 244, 247, 252, 255 };   ///< snow
const Color Steel = { 70, 72, 80, 255 };     ///< masts, posts

/** @brief The snow walls' profile beside the track: out from its edge, up from the edge's height (m). */
constexpr float WallOut[7] = { 0.0f, 0.35f, 0.8f, 1.5f, 2.2f, 2.9f, 3.4f };
constexpr float WallUp[7] = { 0.0f, 0.55f, 0.95f, 1.05f, 0.6f, -0.6f, -1.8f };

/**
 * @brief Adds a grid of points as triangles with smooth normals from the grid.
 * @param[in,out] mb     the mesh
 * @param[in]     p      the points, rows of cols
 * @param[in]     rows   rows
 * @param[in]     cols   points per row
 * @param[in]     color  per point (null: snow)
 * @param[in]     flip   wind the other way (the rows run the other way round)
 */
void addGrid( MeshBuilder &mb, const std::vector<Vector3> &p, int rows, int cols, const std::vector<Color> *color,
              bool flip )
{
    auto at = [&]( int r, int c )
    { return p[static_cast<size_t>( std::clamp( r, 0, rows - 1 ) ) * cols + std::clamp( c, 0, cols - 1 )]; };
    std::vector<Vector3> n( p.size() );
    for ( int r = 0; r < rows; ++r )
        for ( int c = 0; c < cols; ++c )
        {
            const Vector3 a = at( r + 1, c ) - at( r - 1, c ), b = at( r, c + 1 ) - at( r, c - 1 );
            Vector3       v = Vector3CrossProduct( b, a );
            if ( flip ) v = v * -1.0f;
            if ( v.y < 0.0f ) v = v * -1.0f;
            n[static_cast<size_t>( r ) * cols + c] = Vector3Normalize( v );
        }
    auto put = [&]( int r, int c )
    {
        const size_t i = static_cast<size_t>( r ) * cols + c;
        mb.vertex( p[i], n[i], color ? ( *color )[i] : Snow );
    };
    for ( int r = 0; r + 1 < rows; ++r )
        for ( int c = 0; c + 1 < cols; ++c )
        {
            const bool up = Vector3CrossProduct( at( r, c + 1 ) - at( r, c ), at( r + 1, c ) - at( r, c ) ).y > 0.0f;
            if ( up )
            {
                put( r, c ), put( r, c + 1 ), put( r + 1, c + 1 );
                put( r, c ), put( r + 1, c + 1 ), put( r + 1, c );
            }
            else
            {
                put( r, c ), put( r + 1, c + 1 ), put( r, c + 1 );
                put( r, c ), put( r + 1, c ), put( r + 1, c + 1 );
            }
        }
}

/**
 * @brief A box whatever the handedness of its axes (MeshBuilder's faces need a right-handed set).
 * @param[in,out] mb     the mesh
 * @param[in]     c      its middle
 * @param[in]     x      half extent and direction
 * @param[in]     y      half extent and direction
 * @param[in]     z      half extent and direction
 * @param[in]     color  colour
 */
void rbox( MeshBuilder &mb, Vector3 c, Vector3 x, Vector3 y, Vector3 z, Color color )
{
    if ( Vector3DotProduct( Vector3CrossProduct( x, y ), z ) < 0.0f ) z = z * -1.0f;
    mb.box( c, x, y, z, color );
}

/**
 * @brief A quad seen from both sides.
 * @param[in,out] mb     the mesh
 * @param[in]     a      corner
 * @param[in]     b      corner
 * @param[in]     c      corner
 * @param[in]     d      corner
 * @param[in]     color  colour
 */
void quad2( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color )
{
    mb.quad( a, b, c, d, color );
    mb.quad( d, c, b, a, color );
}

}   // namespace

void SxSceneryS::build( const SxCourse &c, bool night, const ResortS *resort, int quality )
{
    unload();
    const float back = SxCourse::Back, end = c.end();
    Rng         rng( 4242u + c.spec().m_seed * 31u );

    // The track: rows every metre (the profile's own spacing), twelve strips across; uv along and across in metres
    // for the piste's shader (the corduroy, the blue edge lines, the finish line).
    {
        MeshBuilder mb;
        const int   cols = 13;
        for ( float s = back; s < end - 1.0f; s += 1.0f )
        {
            for ( int k = 0; k + 1 < cols; ++k )
            {
                auto v = [&]( float ss, int kk )
                {
                    const float hw = c.halfWidth( ss );
                    const float u = hw * ( 1.0f - 2.0f * kk / ( cols - 1.0f ) );
                    mb.vertex2( c.point( ss, u ), c.normal( ss, u ), Snow, { ss, u }, { hw, 0.0f } );
                };
                v( s, k ), v( s + 1.0f, k + 1 ), v( s + 1.0f, k );
                v( s, k ), v( s, k + 1 ), v( s + 1.0f, k + 1 );
            }
        }
        m_track = mb.build();
    }
    // Round a lip the walls give way to the kicker's own sides: the kicker stands out of the snow, its lip a step
    // above the ground beside it.
    auto kickerSide = [&]( float s )
    {
        float k = 0.0f;
        for ( const SxLipS &lip : c.lips() )
            k = std::max( k, smooth01( ( s - ( lip.m_s - ( lip.m_big ? 12.0f : 7.0f ) ) ) / 5.0f ) *
                                 ( 1.0f - smooth01( ( s - lip.m_s - 1.0f ) / 5.0f ) ) );
        return k;
    };
    // The snow walls on both sides: up from the track's edge, a rounded top, down outside below the ground.
    {
        MeshBuilder mb;
        for ( float side : { -1.0f, 1.0f } )
        {
            std::vector<Vector3> pts;
            int                  rows = 0;
            for ( float s = back; s <= end - 1.0f; s += 1.0f, ++rows )
            {
                const float   hw = c.halfWidth( s ), y = c.ground( s, side * hw );
                const Vector3 l = c.left( s ), e = c.point( s, side * hw );
                const float   kick = kickerSide( s );
                for ( int k = 0; k < 7; ++k )
                {
                    const Vector3 p = e + l * ( side * WallOut[k] );
                    const float drop = k == 0 ? 0.0f : -0.6f - 0.9f * WallOut[k];   // the kicker's flank, falling away
                    pts.push_back( { p.x, y + lerpf( WallUp[k], drop, kick ), p.z } );
                }
            }
            addGrid( mb, pts, rows, 7, nullptr, false );
        }
        m_walls = mb.build();
    }
    // The ground near the course from the course's grid, skirted at its edge; the mountains beyond it on a coarse
    // grid with a hole where the fine one lies.
    const SxCourse::GridS &g = c.grid();
    {
        MeshBuilder          mb;
        std::vector<Vector3> pts( g.m_h.size() );
        std::vector<Color>   col( g.m_h.size() );
        for ( int j = 0; j < g.m_nz; ++j )
            for ( int i = 0; i < g.m_nx; ++i )
            {
                const size_t k = static_cast<size_t>( j ) * g.m_nx + i;
                pts[k] = { g.m_x0 + i * g.m_step, g.m_h[k], g.m_z0 + j * g.m_step };
                // Trampled grey snow close to the fences, clean further out.
                col[k] =
                    mixColor( Snow, { 222, 226, 234, 255 }, smooth01( 1.0f - ( g.m_dist[k] - 3.0f ) / 10.0f ) * 0.6f );
            }
        addGrid( mb, pts, g.m_nz, g.m_nx, &col, false );
        // The skirt round the edge.
        auto skirt = [&]( Vector3 a, Vector3 b )
        {
            mb.quad( a, b, b - Vector3{ 0, 10, 0 }, a - Vector3{ 0, 10, 0 }, Snow );
            mb.quad( b, a, a - Vector3{ 0, 10, 0 }, b - Vector3{ 0, 10, 0 }, Snow );
        };
        for ( int i = 0; i + 1 < g.m_nx; ++i )
        {
            skirt( pts[i], pts[i + 1] );
            const size_t last = static_cast<size_t>( g.m_nz - 1 ) * g.m_nx;
            skirt( pts[last + i], pts[last + i + 1] );
        }
        for ( int j = 0; j + 1 < g.m_nz; ++j )
        {
            skirt( pts[static_cast<size_t>( j ) * g.m_nx], pts[static_cast<size_t>( j + 1 ) * g.m_nx] );
            skirt( pts[static_cast<size_t>( j ) * g.m_nx + g.m_nx - 1],
                   pts[static_cast<size_t>( j + 1 ) * g.m_nx + g.m_nx - 1] );
        }
        m_terrain = mb.build();
    }
    {
        MeshBuilder mb;
        const float step = 40.0f;
        const float gx1 = g.m_x0 + ( g.m_nx - 1 ) * g.m_step, gz1 = g.m_z0 + ( g.m_nz - 1 ) * g.m_step;
        const float x0 = g.m_x0 - 60.0f * step, x1 = gx1 + 60.0f * step, z0 = g.m_z0 - 60.0f * step,
                    z1 = gz1 + 60.0f * step;
        auto        put = [&]( float x, float z )
        {
            const float   e = 3.0f;
            const Vector3 n = Vector3Normalize( { c.farHeight( x - e, z ) - c.farHeight( x + e, z ), 2.0f * e,
                                                  c.farHeight( x, z - e ) - c.farHeight( x, z + e ) } );
            const float   rock = smooth01( ( 0.80f - n.y ) / 0.2f );
            const float   woods = smooth01( ( fbm( x * 0.002f, z * 0.002f ) - 0.45f ) * 6.0f );
            const Color   col =
                mixColor( mixColor( Snow, { 58, 72, 66, 255 }, woods * 0.8f ), { 104, 102, 108, 255 }, rock * 0.8f );
            mb.vertex( { x, c.farHeight( x, z ), z }, n, col );
        };
        for ( float x = x0; x < x1 - 1.0f; x += step )
            for ( float z = z0; z < z1 - 1.0f; z += step )
            {
                if ( x >= g.m_x0 - 1.0f && x + step <= gx1 + 1.0f && z >= g.m_z0 - 1.0f && z + step <= gz1 + 1.0f )
                    continue;
                put( x, z ), put( x + step, z + step ), put( x + step, z );
                put( x, z ), put( x, z + step ), put( x + step, z + step );
            }
        m_far = mb.build();
        // The mountains painted beyond them: their foot at their rim, seen from above the middle of the course.
        m_panoramaY = panoramaGround( c.point( c.finish() * 0.5f, 0.0f, 25.0f ), std::max( x1 - x0, z1 - z0 ) * 0.5f,
                                      [&]( float x, float z )
                                      { return x > x0 && x < x1 && z > z0 && z < z1 ? c.farHeight( x, z ) : -1e6f; } );
    }

    // The forest round the course: in clumps, not too close to the fences, not in the arenas. In a resort it is the
    // resort's (its density, its mix of trees, none above its tree line); a narrow course runs through thicker wood.
    {
        const float forestCut = ( resort ? 0.40f + 0.30f * ( 1.0f - resort->m_treeDensity ) : 0.47f ) -
                                ( c.spec().m_width < 0.9f ? 0.10f : 0.0f );
        const float lineY = resort ? c.centreY( c.finish() ) + resort->m_treeLine : 1e6f;
        MeshBuilder trees;
        for ( int j = 0; j < g.m_nz; j += 2 )
            for ( int i = 0; i < g.m_nx; i += 2 )
            {
                const size_t k = static_cast<size_t>( j ) * g.m_nx + i;
                const float  d = g.m_dist[k];
                if ( d < ( c.spec().m_width < 0.9f ? 9.0f : 13.0f ) ) continue;
                const float x = g.m_x0 + i * g.m_step + rng.range( -3.5f, 3.5f ),
                            z = g.m_z0 + j * g.m_step + rng.range( -3.5f, 3.5f );
                if ( fbm( x * 0.012f + 3.0f, z * 0.012f ) < forestCut - 0.06f * smooth01( ( d - 13.0f ) / 40.0f ) )
                    continue;
                float s = 0.0f, u = 0.0f;
                c.locate( { x, 0.0f, z }, s, u );
                if ( ( s > c.finish() - 40.0f && d < 75.0f ) || ( s < 25.0f && d < 35.0f ) ) continue;
                if ( resort && c.terrain( x, z ) > lineY + 40.0f * ( fbm( x * 0.01f, z * 0.01f ) - 0.5f ) ) continue;
                if ( resort )
                    addTree( trees, { x, c.terrain( x, z ) - 0.3f, z }, rng.range( 7.0f, 17.0f ), rng, resort->m_mix );
                else
                    addTree( trees, { x, c.terrain( x, z ) - 0.3f, z }, rng.range( 7.0f, 17.0f ), rng );
            }
        m_trees = trees.build();
    }
    // The resort's own dressing at both ends: houses, hotels, lifts, forest and lamps round the start house and the
    // finish arena, the course's corridor kept free.
    if ( resort )
    {
        std::vector<Vector2> path;
        for ( float s = back; s < end; s += 30.0f )
        {
            const Vector3 p = c.point( s, 0.0f );
            path.push_back( { p.x, p.z } );
        }
        auto dressAt = [&]( std::unique_ptr<ResortDressing> &dress, float s, float radius, float inner, unsigned seed )
        {
            const Vector3 mid = c.point( s, 0.0f );
            DressAreaS    area;
            area.m_centre = { mid.x, c.centreY( s ), mid.z };
            area.m_view = area.m_centre;
            area.m_inner = inner;
            area.m_radius = radius;
            area.m_ground = [&c]( float x, float z ) { return c.terrain( x, z ); };
            area.keepOutPath( path, 26.0f );
            dress = std::make_unique<ResortDressing>();
            dress->build( *resort, area, std::min( quality, 1 ), night, seed );
        };
        m_zoneFinish = c.point( c.finish(), 0.0f );
        m_zoneStart = c.point( 0.0f, 0.0f );
        dressAt( m_dressFinish, c.finish() + 20.0f, 260.0f, 55.0f, c.spec().m_seed );
        dressAt( m_dressStart, 10.0f, 220.0f, 45.0f, c.spec().m_seed + 101u );
    }

    MeshBuilder props, lamps, lines, signs;
    m_spectators.clear();
    // The fences on the walls' tops: orange netting on posts, now and then a banner.
    for ( float side : { -1.0f, 1.0f } )
        for ( float s = 1.0f; s < end - 3.0f; s += 2.5f )
        {
            auto top = [&]( float ss )
            {
                const float   hw = c.halfWidth( ss );
                const Vector3 p = c.point( ss, side * ( hw + 1.2f ) );
                return Vector3{ p.x, c.ground( ss, side * hw ) + 1.0f, p.z };
            };
            if ( kickerSide( s ) > 0.05f || kickerSide( s + 2.5f ) > 0.05f ) continue;
            const Vector3 a = top( s ), b = top( s + 2.5f );
            const int     block = static_cast<int>( s / 12.5f );
            const bool    banner = s > c.finish() - 160.0f || ( block % 5 == 2 );
            const float   tall = banner ? 0.9f : 1.1f;
            if ( banner )
                addSign( signs, a + Vector3{ 0, 0.1f, 0 }, b + Vector3{ 0, 0.1f, 0 }, { 0.0f, tall - 0.1f, 0.0f },
                         signCell( SignE::SPONSOR, venueSponsor( c.spec().m_seed, block + ( side > 0 ? 3 : 0 ) ) ) );
            else
                quad2( props, a + Vector3{ 0, 0.1f, 0 }, b + Vector3{ 0, 0.1f, 0 }, b + Vector3{ 0, tall, 0 },
                       a + Vector3{ 0, tall, 0 }, { 240, 110, 30, 255 } );
            props.tube( a - Vector3{ 0, 0.3f, 0 }, a + Vector3{ 0, tall + 0.05f, 0 }, 0.03f, 4, Steel );
        }
    // The turns' gate panels on the outside wall: blue to the left, red to the right, every few metres.
    for ( float s = 5.0f; s < c.finish(); s += 7.0f )
    {
        const float k = c.curvature( s );
        if ( std::fabs( k ) < 0.02f ) continue;
        const float   out = k > 0.0f ? -1.0f : 1.0f, hw = c.halfWidth( s );
        const Vector3 base = c.point( s, out * ( hw + 0.5f ) ) + Vector3{ 0.0f, 0.55f, 0.0f };
        const Vector3 t = c.tangent( s );
        const Color   col = k > 0.0f ? Color{ 30, 70, 200, 255 } : Color{ 215, 30, 35, 255 };
        props.tube( base - Vector3{ 0, 0.5f, 0 }, base + Vector3{ 0, 1.3f, 0 }, 0.02f, 4, { 230, 230, 230, 255 } );
        const Vector3 p0 = base + Vector3{ 0, 1.25f, 0 }, p1 = base + Vector3{ 0, 0.45f, 0 },
                      p2 = base + t * 0.75f + Vector3{ 0, 1.25f, 0 };
        props.triangle( p0, p1, p2, col );
        props.triangle( p0, p2, p1, col );
    }
    // Blue dye across the lips (the riders see where the kicker ends), and the start line.
    for ( const SxLipS &lip : c.lips() )
    {
        const float s = lip.m_s - 0.2f, hw = c.halfWidth( s );
        for ( int k = 0; k < 8; ++k )
        {
            const float   u0 = hw * ( 1.0f - k / 4.0f ), u1 = hw * ( 1.0f - ( k + 1 ) / 4.0f );
            const Vector3 lift = { 0, 0.02f, 0 };
            lines.quad( c.point( s - 0.15f, u0 ) + lift, c.point( s - 0.15f, u1 ) + lift,
                        c.point( s + 0.15f, u1 ) + lift, c.point( s + 0.15f, u0 ) + lift, { 30, 70, 200, 255 } );
        }
    }

    // The start house over the gates: a steel frame, a roof with the race's red, boards between the lanes, the gates'
    // handles and posts; flags beside it.
    {
        const float   hw = c.halfWidth( -1.0f ) + 1.0f, y = c.ground( -1.0f, 0.0f );
        const Vector3 t = c.tangent( 0.0f ), l = c.left( 0.0f );
        auto          at = [&]( float s, float u, float up )
        { return c.point( 0.0f, 0.0f ) + t * s + l * u + Vector3{ 0, up + y - c.ground( 0.0f, 0.0f ), 0 }; };
        const Color red = { 200, 28, 38, 255 }, white = { 240, 240, 244, 255 }, dark = { 40, 42, 50, 255 };
        for ( float s : { -11.0f, -5.5f, 0.6f } )
            for ( float side : { -1.0f, 1.0f } )
                props.tube( at( s, side * hw, -1.0f ), at( s, side * hw, 3.6f ), 0.09f, 6, Steel );
        rbox( props, at( -5.2f, 0.0f, 3.75f ), t * 6.4f, Vector3{ 0, 0.15f, 0 }, l * ( hw + 0.6f ), white );
        rbox( props, at( 0.75f, 0.0f, 3.3f ), t * 0.05f, Vector3{ 0, 0.38f, 0 }, l * ( hw + 0.6f ), red );
        rbox( props, at( 0.8f, 0.0f, 3.3f ), t * 0.02f, Vector3{ 0, 0.18f, 0 }, l * 1.6f, dark );
        // The back wall and the sides, waist high.
        rbox( props, at( -11.0f, 0.0f, 0.6f ), t * 0.06f, Vector3{ 0, 0.6f, 0 }, l * hw, red );
        for ( float side : { -1.0f, 1.0f } )
            rbox( props, at( -5.5f, side * hw, 0.6f ), t * 5.5f, Vector3{ 0, 0.6f, 0 }, l * 0.05f, red );
        // The lanes' boards and each gate's two handle posts.
        for ( float u : { -2.2f, 0.0f, 2.2f } )
            rbox( props, at( -1.4f, u, 0.22f ), t * 1.4f, Vector3{ 0, 0.22f, 0 }, l * 0.03f, { 245, 196, 36, 255 } );
        for ( float lane : SxGateLanes )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float u = lane + side * 0.40f;
                props.tube( at( 0.02f, u, -0.1f ), at( 0.02f, u, 0.80f ), 0.025f, 6, Steel );
                props.tube( at( 0.02f, u, 0.80f ), at( -0.30f, u, 0.80f ), 0.03f, 6, dark );
            }
        const Color flags[] = {
            { 210, 30, 40, 255 }, { 30, 80, 190, 255 }, { 245, 200, 40, 255 }, { 30, 140, 80, 255 }
        };
        for ( int i = 0; i < 4; ++i )
        {
            const float   side = i < 2 ? -1.0f : 1.0f;
            const Vector3 p = at( -8.0f + ( i % 2 ) * 4.0f, side * ( hw + 2.5f ), 0.0f );
            const float   gy = c.terrain( p.x, p.z );
            props.tube( { p.x, gy - 0.2f, p.z }, { p.x, gy + 7.5f, p.z }, 0.05f, 5, { 210, 210, 215, 255 } );
            rbox( props, Vector3{ p.x, gy + 6.8f, p.z } + t * 0.75f, t * 0.7f, { 0, 0.5f, 0 }, l * 0.01f, flags[i] );
        }
    }
    {
        // One gate: a padded bar on two arms, hinged at the snow; it stands up closed and falls forward open.
        MeshBuilder gate;
        gate.box( { 0.0f, 0.38f, 0.0f }, { 0.36f, 0, 0 }, { 0, 0.07f, 0 }, { 0, 0, 0.06f }, { 245, 196, 36, 255 } );
        gate.box( { 0.0f, 0.38f, 0.065f }, { 0.30f, 0, 0 }, { 0, 0.035f, 0 }, { 0, 0, 0.008f }, { 20, 20, 24, 255 } );
        for ( float x : { -0.34f, 0.34f } )
            gate.box( { x, 0.19f, 0.0f }, { 0.025f, 0, 0 }, { 0, 0.19f, 0 }, { 0, 0, 0.025f }, Steel );
        m_gateBar = gate.build();
    }

    // The finish: an arch over the line, the clock beside it, the stands along the run-out with the crowd, the fans
    // in front of them.
    m_fanSpots.clear();
    m_fanLook.clear();
    {
        const float   f = c.finish(), hw = c.halfWidth( f ) + 1.6f;
        const Vector3 t = c.tangent( f ), l = c.left( f );
        const float   y = c.ground( f, 0.0f );
        const Color   red = { 210, 30, 40, 255 };
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 p = c.point( f, side * hw );
            rbox( props, { p.x, y + 3.0f, p.z }, t * 0.6f, { 0, 4.0f, 0 }, l * 0.6f, red );
        }
        const Vector3 mid = c.point( f, 0.0f );
        rbox( props, { mid.x, y + 6.4f, mid.z }, t * 0.5f, { 0, 0.8f, 0 }, l * ( hw + 0.6f ), { 235, 235, 240, 255 } );
        rbox( props, Vector3{ mid.x, y + 6.4f, mid.z } - t * 0.52f, t * 0.02f, { 0, 0.5f, 0 }, l * ( hw - 1.0f ), red );
        // ZIEL over the line, facing the racers; the event's banner on the far side.
        const Vector3 face = Vector3{ mid.x, y + 5.9f, mid.z } - t * 0.56f,
                      rear = Vector3{ mid.x, y + 5.9f, mid.z } + t * 0.52f;
        addSign( signs, face + l * 4.0f, face - l * 4.0f, { 0.0f, 1.0f, 0.0f }, signCell( SignE::BANNER, B_FINISH ) );
        addSign( signs, rear - l * 4.0f, rear + l * 4.0f, { 0.0f, 1.0f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
        const Vector3 board = c.point( f + 6.0f, hw + 3.0f );
        rbox( props, { board.x, y + 4.2f, board.z }, t * 0.2f, { 0, 1.4f, 0 }, l * 2.6f, { 20, 22, 28, 255 } );
        rbox( lamps, Vector3{ board.x, y + 4.4f, board.z } - t * 0.22f, t * 0.01f, { 0, 0.5f, 0 }, l * 2.2f,
              { 255, 150, 40, 255 } );
        for ( float side : { -1.0f, 1.0f } )
            for ( int r = 0; r < 9; ++r )
            {
                const float s0 = f + 18.0f, s1 = f + 72.0f;
                for ( float s = s0; s < s1; s += 3.0f )
                {
                    const float   hwS = c.halfWidth( s ) + 4.5f + r * 0.95f;
                    const Vector3 a = c.point( s, side * hwS ), b = c.point( s + 3.0f, side * hwS );
                    const float   top = c.ground( s, 0.0f ) + 1.4f + 0.5f * r;
                    quad2( props, { a.x, top, a.z }, { b.x, top, b.z }, Vector3{ b.x, top, b.z } + l * ( side * 0.95f ),
                           Vector3{ a.x, top, a.z } + l * ( side * 0.95f ), { 168, 168, 172, 255 } );
                    quad2( props, { a.x, top, a.z }, { a.x, top - 0.5f, a.z }, { b.x, top - 0.5f, b.z },
                           { b.x, top, b.z }, { 140, 140, 146, 255 } );
                    for ( float u = 0.4f; u < 3.0f; u += 0.75f )
                        if ( rng.uniform() < 0.8f )
                            addSpectator( m_spectators, Vector3{ a.x, top, a.z } + t * u + l * ( side * 0.45f ),
                                          c.point( s - 25.0f, 0.0f ), rng );
                }
            }
        for ( float s = f + 6.0f; s < f + 60.0f; s += 3.2f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 p = c.point( s, side * ( c.halfWidth( s ) + 3.2f ) );
                m_fanSpots.push_back(
                    { p.x, std::max( c.terrain( p.x, p.z ), c.ground( s, side * c.halfWidth( s ) ) ), p.z } );
                m_fanLook.push_back( c.point( s - 25.0f, 0.0f ) );
            }
    }
    // Spectators behind the fences: along the start, round the big jumps' landings, on the last stretch.
    auto standAlong = [&]( float from, float to, float side, float density )
    {
        for ( float s = from; s < to; s += 0.8f )
        {
            if ( rng.uniform() > density ) continue;
            const float   hw = c.halfWidth( s );
            const float   off = hw + 3.6f + rng.range( 0.0f, 2.8f );
            const Vector3 p = c.point( s, side * off );
            const float   gy = std::max( c.terrain( p.x, p.z ), c.ground( s, side * hw ) - 0.5f );
            addSpectator( m_spectators, { p.x, gy, p.z }, c.point( s - 15.0f, 0.0f ), rng );
        }
    };
    standAlong( 3.0f, 40.0f, 1.0f, 0.6f );
    standAlong( 3.0f, 40.0f, -1.0f, 0.6f );
    int n = 0;
    for ( const SxLipS &lip : c.lips() )
        if ( lip.m_big ) standAlong( lip.m_s - 10.0f, lip.m_land + 5.0f, ( n++ % 2 ) ? 1.0f : -1.0f, 0.75f );
    standAlong( c.finish() - 170.0f, c.finish() - 2.0f, 1.0f, 0.8f );
    standAlong( c.finish() - 170.0f, c.finish() - 2.0f, -1.0f, 0.8f );

    // At night floodlight masts beside the course, left and right in turn.
    m_zone = { c.bounds().x - 80.0f, c.bounds().y + 120.0f,
               std::max( std::fabs( c.bounds().z ), std::fabs( c.bounds().w ) ) + 60.0f };
    m_floods.clear();
    if ( night )
    {
        int k = 0;
        for ( float s = 10.0f; s < end - 20.0f; s += 42.0f, ++k )
        {
            const float   side = k % 2 ? 1.0f : -1.0f;
            const Vector3 p = c.point( s, side * ( c.halfWidth( s ) + 6.5f ) );
            const float   gy = c.terrain( p.x, p.z );
            const Vector3 l = c.left( s ) * -side;   // towards the track
            props.tube( { p.x, gy - 0.5f, p.z }, { p.x, gy + 16.0f, p.z }, 0.16f, 6, { 128, 132, 142, 255 } );
            rbox( props, { p.x, gy + 16.2f, p.z }, c.tangent( s ) * 0.9f, { 0, 0.45f, 0 }, l * 0.25f, Steel );
            rbox( lamps, Vector3{ p.x, gy + 16.2f, p.z } + l * 0.27f, c.tangent( s ) * 0.8f, { 0, 0.38f, 0 }, l * 0.02f,
                  { 255, 246, 220, 255 } );
            m_floods.push_back( { Vector3{ p.x, gy + 16.2f, p.z } + l * 0.4f, c.point( s + 4.0f, side * c.halfWidth( s ) * 0.15f ), 8.5f } );
        }
    }
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_lines = lines.build();

    // The TV: the video wall at the run-out's end looking back up the course (the stands see it, and the racers
    // as they stop); a crane beside the last metres before the line; cameramen on platforms beside the big jumps'
    // landings (the TV picture comes from the one nearest the leader); photographers just past the arch.
    {
        const float   f = c.finish(), we = c.end() - 1.0f;
        const Vector3 wall = c.point( we, 0.0f );
        m_tv.wall( { wall.x, c.ground( we, 0.0f ), wall.z }, c.tangent( we ) * -1.0f, 11.0f, 2.8f, c.spec().m_name );
        const float   cs = f - 12.0f;
        const Vector3 cr = c.point( cs, -( c.halfWidth( cs ) + 9.0f ) );
        m_tv.crane( { cr.x, c.terrain( cr.x, cr.z ), cr.z }, 7.5f, c.point( f - 50.0f, 0.0f ) );
        int k = 0;
        for ( const SxLipS &lip : c.lips() )
        {
            if ( !lip.m_big || k >= 3 ) continue;
            const float   side = k++ % 2 ? -1.0f : 1.0f;
            const Vector3 p = c.point( lip.m_land, side * ( c.halfWidth( lip.m_land ) + 7.5f ) );
            m_tv.cameraman( { p.x, c.terrain( p.x, p.z ), p.z }, c.point( lip.m_s, 0.0f ), 1.8f );
        }
        for ( int i = 0; i < 4; ++i )
        {
            const float   s = f + 3.0f + ( i / 2 ) * 2.5f, side = i % 2 ? 1.0f : -1.0f;
            const Vector3 p = c.point( s, side * ( c.halfWidth( s ) + 2.4f ) );
            m_tv.photographer( { p.x, std::max( c.terrain( p.x, p.z ), c.ground( s, side * c.halfWidth( s ) ) ), p.z },
                               c.point( f - 30.0f, 0.0f ) );
        }
        m_tv.avoid( m_trees );
        m_tv.build();
    }
}

void SxSceneryS::drawDressing( Renderer &r, Vector3 eye ) const
{
    const float reach = 520.0f;
    if ( m_dressFinish && std::hypot( eye.x - m_zoneFinish.x, eye.z - m_zoneFinish.z ) < reach ) m_dressFinish->draw( r );
    if ( m_dressStart && std::hypot( eye.x - m_zoneStart.x, eye.z - m_zoneStart.z ) < reach ) m_dressStart->draw( r );
}

void SxSceneryS::unload()
{
    for ( Mesh *m : { &m_track, &m_walls, &m_terrain, &m_far, &m_trees, &m_props, &m_lines, &m_lamps, &m_gateBar,
                      &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_tv.unload();
    *this = SxSceneryS{};
}

}   // namespace coldgold
