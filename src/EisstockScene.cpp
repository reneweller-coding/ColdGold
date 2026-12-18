/**
 * @file EisstockScene.cpp
 * @brief Eisstockschießen's pictures: the frozen mountain lake and the village pond at night, the lane of clear
 *        natural ice with its painted fields and rings, the stock (sole, steel ring, Haube, Stiel and grip) and the
 *        Daube, the drawing of a frame and the camera.
 * @author Rene Weller
 */
#include "Eisstock.h"

#include "EisstockLook.h"
#include "IceHall.h"
#include "Props.h"
#include "Puff.h"

#include <rlgl.h>

#include <algorithm>

namespace coldgold
{

using namespace eisstock;

namespace
{

/** @brief The ice's uv lie far off the curling sheet's markings, so the SHEET surface paints none of them. */
constexpr float UvOff = 100.0f;

/**
 * @param[in] hall  a hall (or null)
 * @param[in] p     a camera position
 * @return the position kept under the hall's roof and inside its walls (an open-air rink: unchanged)
 */
Vector3 insideHall( const IceHall *hall, Vector3 p )
{
    if ( !hall || !hall->indoor() ) return p;
    const HallStatsS &st = hall->stats();
    const Vector2     mid = hall->spec().m_rink.m_centre;
    p.y = std::min( p.y, std::max( st.m_height - 0.8f, 2.0f ) );
    p.x = clampf( p.x, mid.x - st.m_halfX + 0.8f, mid.x + st.m_halfX - 0.8f );
    p.z = clampf( p.z, mid.y - st.m_halfZ + 0.8f, mid.y + st.m_halfZ - 0.8f );
    return p;
}

/**
 * @brief Turns a profile about the y axis (a lathe): its segments' normals point away from the solid when the
 *        profile runs from the bottom's middle out, up and in again.
 * @param[in,out] mb      the mesh
 * @param[in]     pts     the profile (radius, height)
 * @param[in]     colors  one colour per segment
 * @param[in]     around  sides
 * @param[in]     bend    the profile's points shifted along x by this (x per height above 0.30 m: the grip's bend)
 */
void lathe( MeshBuilder &mb, const std::vector<Vector2> &pts, const std::vector<Color> &colors, int around,
            float bend = 0.0f )
{
    auto shift = [&]( float y ) { return y > 0.30f ? bend * ( y - 0.30f ) * ( y - 0.30f ) / 0.0169f : 0.0f; };
    for ( size_t k = 0; k + 1 < pts.size(); ++k )
    {
        const Vector2 a = pts[k], b = pts[k + 1];
        Vector2       n = { b.y - a.y, -( b.x - a.x ) };
        n = Vector2Length( n ) > 1e-6f ? Vector2Normalize( n ) : Vector2{ 1.0f, 0.0f };
        const Color col = colors[std::min( k, colors.size() - 1 )];
        for ( int j = 0; j < around; ++j )
        {
            const float   t0 = 2.0f * Pi * j / around, t1 = 2.0f * Pi * ( j + 1 ) / around;
            const float   c0 = std::cos( t0 ), s0 = std::sin( t0 ), c1 = std::cos( t1 ), s1 = std::sin( t1 );
            const Vector3 p00 = { a.x * c0 + shift( a.y ), a.y, a.x * s0 },
                          p01 = { a.x * c1 + shift( a.y ), a.y, a.x * s1 };
            const Vector3 p10 = { b.x * c0 + shift( b.y ), b.y, b.x * s0 },
                          p11 = { b.x * c1 + shift( b.y ), b.y, b.x * s1 };
            const Vector3 n0 = { n.x * c0, n.y, n.x * s0 }, n1 = { n.x * c1, n.y, n.x * s1 };
            mb.vertex( p00, n0, col );
            mb.vertex( p10, n0, col );
            mb.vertex( p11, n1, col );
            mb.vertex( p00, n0, col );
            mb.vertex( p11, n1, col );
            mb.vertex( p01, n1, col );
        }
    }
}

/**
 * @brief A painted stripe in the ice from one point to another.
 * @param[in,out] mb   the paint
 * @param[in]     a    one end
 * @param[in]     b    the other
 * @param[in]     w    its width
 * @param[in]     col  its colour
 */
void stripe( MeshBuilder &mb, Vector2 a, Vector2 b, float w, Color col )
{
    const Vector2 d = Vector2Normalize( b - a ), s = Vector2{ -d.y, d.x } * ( 0.5f * w );
    const Vector3 n = { 0.0f, 1.0f, 0.0f };
    const Vector2 uv = { UvOff, UvOff };
    const Vector3 p[4] = { onIce( a - s, 0.004f ), onIce( b - s, 0.004f ), onIce( b + s, 0.004f ),
                           onIce( a + s, 0.004f ) };
    for ( int k : { 0, 2, 1, 0, 3, 2 } ) mb.vertex( p[k], n, col, uv );
}

/**
 * @brief A painted ring (or a filled annulus) in the ice, only where it lies in a rectangle.
 * @param[in,out] mb     the paint
 * @param[in]     c      its middle
 * @param[in]     r0     its inner radius
 * @param[in]     r1     its outer radius
 * @param[in]     col    its colour
 * @param[in]     clip   the rectangle (x0, z0, x1, z1)
 * @param[in]     y      its height over the ice
 */
void annulus( MeshBuilder &mb, Vector2 c, float r0, float r1, Color col, Vector4 clip, float y = 0.004f )
{
    const int     n = 72;
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    const Vector2 uv = { UvOff, UvOff };
    for ( int k = 0; k < n; ++k )
    {
        const float   a0 = 2.0f * Pi * k / n, a1 = 2.0f * Pi * ( k + 1 ) / n, am = 0.5f * ( a0 + a1 );
        const Vector2 mid = c + Vector2{ std::cos( am ), std::sin( am ) } * ( 0.5f * ( r0 + r1 ) );
        if ( mid.x < clip.x || mid.x > clip.z || mid.y < clip.y || mid.y > clip.w ) continue;
        auto at = [&]( float a, float r ) { return onIce( c + Vector2{ std::cos( a ), std::sin( a ) } * r, y ); };
        const Vector3 p[4] = { at( a0, r0 ), at( a1, r0 ), at( a1, r1 ), at( a0, r1 ) };
        for ( int q : { 0, 1, 2, 0, 2, 3 } ) mb.vertex( p[q], up, col, uv );
    }
}

/**
 * @brief A house of the village: walls, a pitched roof with snow on it, lit windows, a chimney.
 * @param[in,out] props  the solid parts
 * @param[in,out] lamps  the lit windows
 * @param[in]     at     its foot's middle
 * @param[in]     yaw    turned about y (its front faces +x turned by this)
 * @param[in]     size   half length, half width, wall height
 * @param[in]     wall   the walls' colour
 * @param[in,out] rng    which windows are lit
 */
void addHouse( MeshBuilder &props, MeshBuilder &lamps, Vector3 at, float yaw, Vector3 size, Color wall, Rng &rng )
{
    const Vector3 ax = { std::cos( yaw ) * size.x, 0.0f, -std::sin( yaw ) * size.x };
    const Vector3 az = { std::sin( yaw ) * size.y, 0.0f, std::cos( yaw ) * size.y };
    const Vector3 ux = Vector3Normalize( ax ), uz = Vector3Normalize( az );
    props.box( at + Vector3{ 0.0f, size.z * 0.5f, 0.0f }, ax, { 0.0f, size.z * 0.5f, 0.0f }, az, wall );
    // The roof over the long side, its snow a little lighter at the ridge.
    const float   ridge = size.z + size.y * 0.75f, over = 0.5f;
    const Vector3 e = ux * ( size.x + over ), s = uz * ( size.y + over );
    const Vector3 top = at + Vector3{ 0.0f, ridge, 0.0f };
    const Color   snow = { 240, 244, 250, 255 }, wood = { 96, 66, 46, 255 };
    // Each face wound towards where it is seen from (the two sides mirror each other): the snow up and out, the wood
    // of the overhang under it down and in, the eave's edge out, the gables out at the ends.
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 eave = at + s * side + Vector3{ 0.0f, size.z - 0.25f, 0.0f };
        const Vector3 out = uz * side + Vector3{ 0.0f, 1.0f, 0.0f };
        props.quadFacing( eave - e, eave + e, top + e, top - e, out, snow );
        props.quadFacing( eave - e, eave + e, top + e, top - e, out * -1.0f, wood );
        props.quadFacing( eave - e + Vector3{ 0, -0.12f, 0 }, eave + e + Vector3{ 0, -0.12f, 0 }, eave + e, eave - e,
                          uz * side, wood );
    }
    for ( float end : { -1.0f, 1.0f } )
    {
        const Vector3 g0 = at + ux * ( size.x * end ) + uz * size.y + Vector3{ 0, size.z, 0 };
        const Vector3 g1 = top + ux * ( size.x * end );
        const Vector3 g2 = at + ux * ( size.x * end ) - uz * size.y + Vector3{ 0, size.z, 0 };
        if ( end > 0.0f )
            props.triangle( g2, g1, g0, wall );
        else
            props.triangle( g0, g1, g2, wall );
    }
    props.box( at + ux * ( size.x * 0.5f ) + uz * ( size.y * 0.3f ) + Vector3{ 0, ridge - 0.2f, 0 }, ux * 0.25f,
               { 0, 0.6f, 0 }, uz * 0.25f, { 120, 70, 60, 255 } );
    // Windows on both long sides: warm light in most, a dark pane in some.
    for ( float side : { -1.0f, 1.0f } )
        for ( float f = -0.6f; f <= 0.61f; f += 0.4f )
            for ( float h : { 1.3f, size.z - 1.2f } )
            {
                if ( h < 1.0f ) continue;
                const Vector3 w = at + ux * ( size.x * f ) + uz * ( ( size.y + 0.02f ) * side ) + Vector3{ 0, h, 0 };
                const bool    lit = rng.uniform() < 0.7f;
                ( lit ? lamps : props )
                    .box( w, ux * 0.35f, { 0, 0.45f, 0 }, uz * 0.02f,
                          lit ? Color{ 255, 196, 120, 255 } : Color{ 40, 46, 60, 255 } );
                props.box( w + uz * ( 0.02f * side ), ux * 0.4f, { 0, 0.04f, 0 }, uz * 0.03f, wood );
            }
}

}   // namespace

void Eisstock::buildGear()
{
    // The stock (IER Abb. 7 - 11): a rubber winter sole, the steel ring with its bevel, the plastic Haube rising to
    // the Stiel, the Stiel with its fitting and the bent grip at the top. The stock's own x axis is the grip's bend.
    {
        MeshBuilder base;
        const Color rubber = { 34, 34, 38, 255 }, sole = { 150, 196, 40, 255 }, steel = { 196, 200, 208, 255 };
        const Color steelDark = { 120, 124, 132, 255 }, stiel = { 40, 40, 46, 255 }, grip = { 70, 50, 38, 255 };
        lathe( base,
               { { 0.0f, 0.003f },
                 { 0.060f, 0.003f },
                 { 0.070f, 0.0f },
                 { 0.126f, 0.0f },
                 { 0.133f, 0.004f },
                 { 0.1345f, 0.0134f },
                 { 0.1372f, 0.0170f },
                 { 0.1372f, 0.0410f },
                 { 0.1310f, 0.0460f },
                 { 0.1240f, 0.0460f } },
               { rubber, rubber, rubber, rubber, sole, steelDark, steel, steel, steelDark }, 28 );
        lathe( base,
               { { 0.0f, 0.096f },
                 { 0.0168f, 0.096f },
                 { 0.0168f, 0.125f },
                 { 0.0120f, 0.150f },
                 { 0.0105f, 0.160f },
                 { 0.0100f, 0.300f } },
               { stiel, stiel, stiel, stiel, stiel }, 10 );
        lathe( base,
               { { 0.0100f, 0.300f },
                 { 0.0150f, 0.320f },
                 { 0.0185f, 0.350f },
                 { 0.0195f, 0.380f },
                 { 0.0180f, 0.410f },
                 { 0.0130f, 0.428f },
                 { 0.0f, 0.432f } },
               { grip, grip, grip, grip, grip, grip }, 10, 0.035f );
        m_stockBase = base.build();
        MeshBuilder cap;
        lathe( cap,
               { { 0.1240f, 0.0455f },
                 { 0.1120f, 0.0560f },
                 { 0.0920f, 0.0690f },
                 { 0.0680f, 0.0820f },
                 { 0.0450f, 0.0930f },
                 { 0.0275f, 0.0990f },
                 { 0.0160f, 0.0990f } },
               { WHITE }, 28 );
        m_stockCap = cap.build();
        MeshBuilder mark;
        lathe( mark, { { 0.0108f, 0.158f }, { 0.0136f, 0.160f }, { 0.0136f, 0.186f }, { 0.0103f, 0.188f } }, { WHITE },
               10 );
        m_stockMark = mark.build();
    }
    // The Daube (IER Abb. 12): a thick black rubber ring, 12 cm across, its studded underside yellow.
    {
        MeshBuilder daube;
        const Color black = { 30, 30, 33, 255 }, yellow = { 236, 192, 34, 255 };
        lathe( daube,
               { { 0.0295f, 0.0f },
                 { 0.0600f, 0.0f },
                 { 0.0600f, 0.0070f },
                 { 0.0600f, 0.0380f },
                 { 0.0560f, 0.0425f },
                 { 0.0300f, 0.0425f },
                 { 0.0295f, 0.0f } },
               { yellow, yellow, black, black, black, black }, 24 );
        m_daube = daube.build();
    }
    // A knitted cap: a sphere, flattened where it is worn.
    {
        MeshBuilder cap;
        const int   rings = 8, around = 14;
        for ( int i = 0; i < rings; ++i )
            for ( int j = 0; j < around; ++j )
            {
                auto p = [&]( int a, int b )
                {
                    const float th = Pi * a / rings, ph = 2.0f * Pi * b / around;
                    return Vector3{ std::sin( th ) * std::cos( ph ), std::cos( th ), std::sin( th ) * std::sin( ph ) };
                };
                const Vector3 q[4] = { p( i, j ), p( i + 1, j ), p( i + 1, j + 1 ), p( i, j + 1 ) };
                // Counter-clockwise seen from outside (the other way round the cap showed its inside from above).
                for ( int k : { 0, 2, 1, 0, 3, 2 } ) cap.vertex( q[k], q[k], WHITE );
            }
        m_cap = cap.build();
    }
}

void Eisstock::buildScene()
{
    Rng         rng( 5150 + m_spec.m_seed * 31u );
    const bool  hall = m_spec.m_hall >= 0;   // the new places: the IceHall's building or lake, not this file's scenery
    const bool  village = m_spec.m_village;
    const float midX = 0.5f * ( NearSill + FarSill );
    // The frozen water: a wide mountain lake, or the village's small pond.
    const Vector2 radii = village ? Vector2{ 34.0f, 15.0f } : Vector2{ 125.0f, 80.0f };
    auto          water = [&]( float x, float z )
    {
        const float dx = ( x - midX ) / radii.x, dz = ( z - ( village ? 0.0f : 6.0f ) ) / radii.y;
        return std::sqrt( dx * dx + dz * dz );
    };
    auto groundAt = [&]( float x, float z )
    {
        const float e = water( x, z );
        if ( e < 1.0f ) return -0.05f;
        const float out = ( e - 1.0f ) * ( village ? radii.x / 70.0f : 1.0f );
        if ( village )
        {
            // Meadows round the village, rising gently; mountains far beyond.
            const float far = smooth01( ( std::sqrt( x * x + z * z ) - 260.0f ) / 260.0f );
            const float hills = ( fbm( x * 0.006f + 3.0f, z * 0.006f ) - 0.4f ) * 26.0f * smooth01( out / 1.5f );
            return -0.05f + 1.2f * out + std::max( hills, 0.0f ) +
                   far * ( 120.0f + 220.0f * fbm( x * 0.003f, z * 0.003f + 7.0f ) );
        }
        const float hills =
            ( fbm( x * 0.004f + m_spec.m_seed, z * 0.004f ) - 0.5f ) * 260.0f * smooth01( ( out - 0.6f ) / 3.0f );
        return -0.05f + 18.0f * out + 70.0f * out * out + std::max( hills, -30.0f * out );
    };
    if ( !hall )
    {
        const float        step = 14.0f, extent = 900.0f;
        const int          n = static_cast<int>( 2.0f * extent / step ) + 1;
        std::vector<float> grid( static_cast<size_t>( n ) * n );
        for ( int k = 0; k < n; ++k )
            for ( int i = 0; i < n; ++i )
                grid[static_cast<size_t>( k ) * n + i] = groundAt( midX - extent + i * step, -extent + k * step );
        auto g = [&]( int i, int k )
        { return grid[static_cast<size_t>( std::clamp( k, 0, n - 1 ) ) * n + std::clamp( i, 0, n - 1 )]; };
        MeshBuilder ground;
        // Close to the water a finer grid, so the shore is round (the village pond is small).
        const float fine = village ? 2.0f : step;
        for ( int k = 0; k + 1 < n; ++k )
            for ( int i = 0; i + 1 < n; ++i )
            {
                const float x0 = midX - extent + i * step, z0 = -extent + k * step;
                const bool  near =
                    village && std::fabs( x0 + 0.5f * step - midX ) < 70.0f && std::fabs( z0 + 0.5f * step ) < 45.0f;
                const int   sub = near ? static_cast<int>( step / fine ) : 1;
                const float s = step / sub;
                for ( int b = 0; b < sub; ++b )
                    for ( int a = 0; a < sub; ++a )
                    {
                        Vector3     p[4], nn[4];
                        const float cx[4] = { 0, 1, 1, 0 }, cz[4] = { 0, 0, 1, 1 };
                        for ( int q = 0; q < 4; ++q )
                        {
                            const float x = x0 + ( a + cx[q] ) * s, z = z0 + ( b + cz[q] ) * s;
                            const float y = sub > 1 ? groundAt( x, z )
                                                    : g( i + static_cast<int>( cx[q] ), k + static_cast<int>( cz[q] ) );
                            p[q] = { x, y, z };
                            float dx, dz;
                            if ( sub > 1 )
                            {
                                const float e = 0.5f * s;
                                dx = ( groundAt( x + e, z ) - groundAt( x - e, z ) ) / ( 2.0f * e );
                                dz = ( groundAt( x, z + e ) - groundAt( x, z - e ) ) / ( 2.0f * e );
                            }
                            else
                            {
                                const int gi = i + static_cast<int>( cx[q] ), gk = k + static_cast<int>( cz[q] );
                                dx = ( g( gi + 1, gk ) - g( gi - 1, gk ) ) / ( 2.0f * step );
                                dz = ( g( gi, gk + 1 ) - g( gi, gk - 1 ) ) / ( 2.0f * step );
                            }
                            nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
                        }
                        for ( int o : { 0, 2, 1, 0, 3, 2 } )
                        {
                            const float onWater = 1.0f - smooth01( ( water( p[o].x, p[o].z ) - 0.97f ) / 0.06f );
                            const float rock = smooth01( ( 0.80f - nn[o].y ) / 0.2f );
                            const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.42f ) * 5.0f ) *
                                                ( 1.0f - onWater );
                            Color       col = mixColor( { 242, 246, 252, 255 }, { 214, 226, 240, 255 }, onWater );
                            col = mixColor( col, { 58, 72, 66, 255 }, woods * ( village ? 0.35f : 0.75f ) );
                            ground.vertex( p[o], nn[o], mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
                        }
                    }
            }
        m_ground = ground.build();
        // The mountains painted beyond: their foot at the rim of these, seen from the ice.
        m_panoramaY = panoramaGround(
            { midX, 3.0f, 0.0f }, extent - 20.0f, [&]( float x, float z )
            { return std::fabs( x - midX ) < extent && std::fabs( z ) < extent ? groundAt( x, z ) : -1e6f; } );
    }

    // The lane: clear, dark natural ice, a little lighter where air froze into it, frost towards the banks.
    {
        MeshBuilder   ice;
        const Vector3 up = { 0.0f, 1.0f, 0.0f };
        const float   cell = 0.5f, x0 = NearSill - 1.0f, x1 = FarSill + 1.0f;
        auto          tone = [&]( float x, float z )
        {
            const float bubbles = smooth01( ( fbm( x * 0.35f + m_spec.m_seed, z * 0.5f ) - 0.45f ) * 4.0f );
            const float frost = smooth01( ( std::fabs( z ) - ( BankZ - 0.9f ) ) / 0.8f );
            Color       c = hall ? Color{ 176, 202, 224, 255 } : village ? Color{ 104, 128, 150, 255 } : Color{ 96, 128, 150, 255 };
            c = mixColor( c, { 176, 196, 214, 255 }, bubbles * 0.5f );
            return mixColor( c, { 230, 238, 248, 255 }, frost * 0.85f );
        };
        for ( float x = x0; x < x1 - 1e-3f; x += cell )
            for ( float z = -BankZ; z < BankZ - 1e-3f; z += cell )
            {
                const Vector2 q[4] = { { x, z }, { x + cell, z }, { x + cell, z + cell }, { x, z + cell } };
                for ( int k : { 0, 2, 1, 0, 3, 2 } )
                    ice.vertex( onIce( q[k] ), up, tone( q[k].x, q[k].y ), { q[k].x + UvOff, q[k].y + UvOff } );
            }
        // The lake has a second lane cleared beside this one (not played on today).
        if ( !village && !hall )
            for ( float x = x0; x < x1 - 1e-3f; x += 2.0f )
            {
                const Vector2 q[4] = {
                    { x, 8.2f - BankZ }, { x + 2.0f, 8.2f - BankZ }, { x + 2.0f, 8.2f + BankZ }, { x, 8.2f + BankZ }
                };
                for ( int k : { 0, 2, 1, 0, 3, 2 } )
                    ice.vertex( onIce( q[k] ), up, tone( q[k].x, q[k].y - 8.2f ), { q[k].x + UvOff, q[k].y + UvOff } );
            }
        m_iceMesh = ice.build();
    }

    // The paint: both Zielfelder's lines, their Mittelkreuze, the Abspielstellen, dashes along the lane; for the
    // Zielschießen the rings and the Zielstock's circles on the far field (IER Abb. 2 and 4).
    {
        MeshBuilder paint;
        const Color line = { 26, 44, 120, 255 }, dark = { 22, 22, 28, 255 }, red = { 170, 30, 36, 255 };
        for ( float lane : { 0.0f, 8.2f } )
        {
            if ( lane > 0.0f && ( village || hall ) ) break;
            for ( int dir : { 1, -1 } )
            {
                const FieldS f = fieldFor( dir );
                const float  h = FieldHalf;
                // The lines lie inside the field: their outer edge is its boundary (IER 205).
                const float in = 0.025f;
                stripe( paint, { f.m_x0, lane - h + in }, { f.m_x1, lane - h + in }, 0.05f, line );
                stripe( paint, { f.m_x0, lane + h - in }, { f.m_x1, lane + h - in }, 0.05f, line );
                stripe( paint, { f.m_x0 + in, lane - h }, { f.m_x0 + in, lane + h }, 0.05f, line );
                stripe( paint, { f.m_x1 - in, lane - h }, { f.m_x1 - in, lane + h }, 0.05f, line );
                const Vector2 cross = f.cross() + Vector2{ 0.0f, lane };
                stripe( paint, cross - Vector2{ 0.175f, 0.0f }, cross + Vector2{ 0.175f, 0.0f }, 0.03f, dark );
                stripe( paint, cross - Vector2{ 0.0f, 0.175f }, cross + Vector2{ 0.0f, 0.175f }, 0.03f, dark );
                const float spot = dir > 0 ? NearSpot : FarSpot;
                stripe( paint, { spot, lane - 0.125f }, { spot, lane + 0.125f }, 0.03f, dark );
            }
            for ( float x = fieldFor( -1 ).m_x1 + 0.25f; x < fieldFor( 1 ).m_x0 - 0.3f; x += 1.0f )
                for ( float side : { -1.0f, 1.0f } )
                    stripe( paint, { x, lane + side * FieldHalf }, { x + 0.5f, lane + side * FieldHalf }, 0.03f, line );
        }
        if ( m_target )
        {
            const FieldS  f = fieldFor( 1 );
            const Vector4 clip = { f.m_x0, -FieldHalf, f.m_x1, FieldHalf };
            const Vector2 centres[3] = { f.cross(),
                                         { f.m_x1 - 0.6f, -FieldHalf + 0.15f },
                                         { f.m_x1 - 0.6f, FieldHalf - 0.15f } };
            const float   rings[5] = { 0.1f, 0.4f, 0.7f, 1.0f, 1.3f };
            for ( const Vector2 &c : centres )
            {
                // Shaded bands between the rings, the rings themselves dark blue.
                for ( int k = 0; k < 5; ++k )
                    if ( k % 2 == 1 ) annulus( paint, c, rings[k - 1], rings[k], { 196, 212, 236, 255 }, clip, 0.003f );
                annulus( paint, c, 0.0f, rings[0], { 226, 70, 60, 255 }, clip, 0.003f );
                for ( float r : rings ) annulus( paint, c, r - 0.015f, r + 0.015f, line, clip );
            }
            // The Zielstock's circles, found through the tasks that use them (each once).
            std::string drawn;
            for ( int round : { 1, 3 } )
                for ( int k = 0; k < 6; ++k )
                {
                    const ZielTaskS t = zielTask( round, k );
                    if ( !t.m_stock || drawn.find( t.m_mark ) != std::string::npos ) continue;
                    drawn += t.m_mark;
                    annulus( paint, t.m_stockAt, 0.138f, 0.160f, red, { -100, -100, 100, 100 } );
                }
        }
        m_paint = paint.build();
    }

    MeshBuilder             props, lamps, trees;
    std::vector<SpectatorS> crowd;
    std::vector<Vector3> fanSpots, fanLook;
    const Color          wood = { 150, 104, 66, 255 }, darkWood = { 96, 68, 46, 255 }, snow = { 242, 246, 252, 255 };
    const Color          metal = { 70, 72, 80, 255 };
    // Snow banks along the lane (cleared off the ice), the wooden sills at both ends, the rubber mats at the
    // Abspielstellen.
    for ( float lane : { 0.0f, 8.2f } )
    {
        if ( lane > 0.0f && ( village || hall ) ) break;
        // Snow banks on the sides (a hall has boards of its own to the lane: a low plank along each side instead).
        for ( float side : { -1.0f, 1.0f } )
        {
            const float z = lane + side * ( BankZ + 0.45f );
            if ( hall )
            {
                props.box( { midX, 0.09f, lane + side * ( BankZ + 0.06f ) }, { 0.5f * ( FarSill - NearSill ) + 0.1f, 0, 0 },
                           { 0, 0.09f, 0 }, { 0, 0, 0.06f }, darkWood );
                continue;
            }
            props.box( { midX, 0.12f, z }, { 0.5f * ( FarSill - NearSill ) + 1.6f, 0, 0 }, { 0, 0.16f, 0 },
                       { 0, 0, 0.5f }, snow );
            props.box( { midX, 0.30f, z + side * 0.12f }, { 0.5f * ( FarSill - NearSill ) + 1.4f, 0, 0 },
                       { 0, 0.07f, 0 }, { 0, 0, 0.3f }, snow );
        }
        for ( float x : { NearSill - 0.06f, FarSill + 0.06f } )
            props.box( { x, 0.06f, lane }, { 0.06f, 0, 0 }, { 0, 0.07f, 0 }, { 0, 0, BankZ }, darkWood );
        if ( !hall )
            for ( float x : { NearSill - 1.1f, FarSill + 1.1f } )
                props.box( { x, 0.15f, lane }, { 1.0f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, BankZ + 0.9f }, snow );
        for ( int dir : { 1, -1 } )
        {
            const float spot = dir > 0 ? NearSpot : FarSpot;
            props.box( { spot - dir * 0.1f, 0.006f, lane - dir * 0.19f }, { 0.15f, 0, 0 }, { 0, 0.006f, 0 },
                       { 0, 0, 0.1f }, { 44, 46, 52, 255 } );
        }
    }
    // A rack of spare soles and a bench at each end.
    for ( int dir : { 1, -1 } )
    {
        const float x = dir > 0 ? NearSpot - 2.2f : FarSpot + 2.2f, z = -dir * ( BankZ + 1.6f );
        props.box( { x, 0.45f, z }, { 0.9f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.22f }, wood );
        for ( float dx : { -0.75f, 0.75f } )
            props.box( { x + dx, 0.21f, z }, { 0.05f, 0, 0 }, { 0, 0.21f, 0 }, { 0, 0, 0.2f }, darkWood );
        for ( int k = 0; k < 4; ++k )
            props.box( { x - 0.4f + k * 0.26f, 0.62f, z - dir * 0.05f }, { 0.11f, 0, 0 }, { 0, 0.13f, 0 },
                       { 0, 0, 0.012f }, k % 2 ? Color{ 60, 120, 210, 255 } : Color{ 150, 196, 40, 255 } );
    }

    if ( hall )
    {
        // A hall or the resort's lake round the lane: the building, the stands, the crowd and the village are the IceHall's.
        // At a lake with a hut: a counter under a lit awning at the lane's far end, lanterns, fans with their mugs.
        buildHallIce();
        if ( m_spec.m_hut )
        {
            const Vector3 hut = { FarSill + 5.5f, 0.0f, -2.2f };
            props.box( hut + Vector3{ 0, 1.25f, -0.8f }, { 2.4f, 0, 0 }, { 0, 1.25f, 0 }, { 0, 0, 1.4f }, wood );
            props.quad( hut + Vector3{ -2.9f, 2.7f, 1.3f }, hut + Vector3{ 2.9f, 2.7f, 1.3f },
                        hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ -2.9f, 3.6f, -0.8f }, snow );
            props.quad( hut + Vector3{ 2.9f, 2.7f, -2.9f }, hut + Vector3{ -2.9f, 2.7f, -2.9f },
                        hut + Vector3{ -2.9f, 3.6f, -0.8f }, hut + Vector3{ 2.9f, 3.6f, -0.8f }, snow );
            // The roof's boards underneath, seen from the counter and from the ends (the snow alone vanished there).
            props.quad( hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ 2.9f, 2.7f, 1.3f },
                        hut + Vector3{ -2.9f, 2.7f, 1.3f }, hut + Vector3{ -2.9f, 3.6f, -0.8f }, darkWood );
            props.quad( hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ -2.9f, 3.6f, -0.8f },
                        hut + Vector3{ -2.9f, 2.7f, -2.9f }, hut + Vector3{ 2.9f, 2.7f, -2.9f }, darkWood );
            props.box( hut + Vector3{ 0, 1.05f, 0.75f }, { 2.3f, 0, 0 }, { 0, 0.06f, 0 }, { 0, 0, 0.25f }, darkWood );
            props.box( hut + Vector3{ 0, 0.5f, 0.62f }, { 2.3f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.05f }, wood );
            lamps.box( hut + Vector3{ 0, 1.85f, 0.61f }, { 2.0f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 0.02f }, { 255, 190, 110, 255 } );
            for ( float x : { -2.6f, 2.6f } )
            {
                props.tube( hut + Vector3{ x, 2.2f, 1.2f }, hut + Vector3{ x, 2.5f, 1.2f }, 0.015f, 4, metal );
                lamps.cube( hut + Vector3{ x, 2.08f, 1.2f }, { 0.16f, 0.22f, 0.16f }, { 255, 206, 130, 255 } );
            }
            for ( int k = 0; k < 7; ++k )
            {
                const float x = hut.x - 2.8f + k * 0.8f + rng.range( -0.2f, 0.2f );
                fanSpots.push_back( { x, 0.0f, hut.z + 2.0f + rng.range( 0.0f, 1.0f ) } );
                fanLook.push_back( { x + rng.range( -3.0f, 3.0f ), 0.0f, 0.0f } );
            }
        }
    }
    else if ( !village )
    {
        // The lake: a club hut with a bench on the shore end, a flag, fans along the lane, a few further off.
        const Vector3 hut = { -9.0f, 0.0f, -10.0f };
        props.box( hut + Vector3{ 0, 1.3f, 0 }, { 2.6f, 0, 0 }, { 0, 1.3f, 0 }, { 0, 0, 2.0f }, wood );
        props.quad( hut + Vector3{ -3.1f, 2.5f, -2.5f }, hut + Vector3{ -3.1f, 2.5f, 2.5f },
                    hut + Vector3{ 0.0f, 3.9f, 2.5f }, hut + Vector3{ 0.0f, 3.9f, -2.5f }, snow );
        props.quad( hut + Vector3{ 3.1f, 2.5f, 2.5f }, hut + Vector3{ 3.1f, 2.5f, -2.5f },
                    hut + Vector3{ 0.0f, 3.9f, -2.5f }, hut + Vector3{ 0.0f, 3.9f, 2.5f }, snow );
        // The roof's boards underneath (the eaves are seen from below), the gables facing out at both ends.
        props.quad( hut + Vector3{ 0.0f, 3.9f, -2.5f }, hut + Vector3{ 0.0f, 3.9f, 2.5f },
                    hut + Vector3{ -3.1f, 2.5f, 2.5f }, hut + Vector3{ -3.1f, 2.5f, -2.5f }, darkWood );
        props.quad( hut + Vector3{ 0.0f, 3.9f, 2.5f }, hut + Vector3{ 0.0f, 3.9f, -2.5f },
                    hut + Vector3{ 3.1f, 2.5f, -2.5f }, hut + Vector3{ 3.1f, 2.5f, 2.5f }, darkWood );
        for ( float end : { -2.0f, 2.0f } )
        {
            const Vector3 l = hut + Vector3{ -2.6f, 2.6f, end }, top = hut + Vector3{ 0.0f, 3.8f, end };
            const Vector3 r = hut + Vector3{ 2.6f, 2.6f, end };
            if ( end < 0.0f )
                props.triangle( l, top, r, wood );
            else
                props.triangle( l, r, top, wood );
        }
        props.box( hut + Vector3{ 2.62f, 1.0f, 0.0f }, { 0.03f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.5f }, darkWood );
        props.box( hut + Vector3{ 2.62f, 1.6f, 1.3f }, { 0.03f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.45f },
                   { 60, 70, 90, 255 } );
        props.box( hut + Vector3{ 3.3f, 0.45f, 0.0f }, { 0.25f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 1.6f }, wood );
        props.tube( { -4.0f, -0.05f, -7.0f }, { -4.0f, 7.0f, -7.0f }, 0.05f, 6, { 220, 220, 226, 255 } );
        props.quad( { -4.0f, 6.9f, -7.0f }, { -4.0f, 6.9f, -5.6f }, { -4.0f, 6.1f, -5.6f }, { -4.0f, 6.1f, -7.0f },
                    { 230, 40, 40, 255 } );
        props.quad( { -4.0f, 6.1f, -7.0f }, { -4.0f, 6.1f, -5.6f }, { -4.0f, 5.3f, -5.6f }, { -4.0f, 5.3f, -7.0f },
                    { 245, 245, 245, 255 } );
        for ( float x = 3.0f; x < 27.0f; x += 1.7f )
            if ( rng.uniform() < 0.7f )
            {
                fanSpots.push_back(
                    { x + rng.range( -0.3f, 0.3f ), 0.0f, -( BankZ + 1.6f + rng.range( 0.0f, 0.8f ) ) } );
                fanLook.push_back( { x + 2.0f, 0.0f, 0.0f } );
            }
        for ( float x = -6.0f; x < 34.0f; x += 0.8f )
            if ( rng.uniform() < 0.5f )
                addSpectator( crowd, { x, -0.05f, -( 14.0f + rng.range( 0.0f, 3.0f ) ) }, { x + 2.0f, 0.0f, 0.0f }, rng );
        for ( float x = -160.0f; x < 210.0f; x += 8.0f )
            for ( float z = -150.0f; z < 160.0f; z += 8.0f )
            {
                const float px = x + rng.range( -3.5f, 3.5f ), pz = z + rng.range( -3.5f, 3.5f );
                const float e = water( px, pz );
                if ( e < 1.04f || e > 2.6f || fbm( px * 0.02f + 5.0f, pz * 0.02f ) < 0.40f ) continue;
                addTree( trees, { px, groundAt( px, pz ) - 0.3f, pz }, rng.range( 8.0f, 17.0f ), rng );
            }
        m_zone = { -12.0f, 42.0f, 14.0f, 14.0f };
    }
    else
    {
        // The village: houses round the pond, the church, the hut with mulled wine, fairy lights over the lane.
        const Color walls[] = {
            { 236, 226, 206, 255 }, { 226, 210, 186, 255 }, { 210, 200, 190, 255 }, { 190, 150, 110, 255 }
        };
        struct HouseS
        {
            Vector3 m_at;
            float   m_yaw;
            Vector3 m_size;
        };
        const HouseS houses[] = { { { -24.0f, 0, -14.0f }, 0.3f, { 5.0f, 4.0f, 5.5f } },
                                  { { -18.0f, 0, 22.0f }, -0.4f, { 6.0f, 4.5f, 6.0f } },
                                  { { 6.0f, 0, 26.0f }, 0.05f, { 5.5f, 4.0f, 5.0f } },
                                  { { 26.0f, 0, 24.0f }, 0.2f, { 6.0f, 4.0f, 6.5f } },
                                  { { 52.0f, 0, 14.0f }, 1.3f, { 5.0f, 4.0f, 5.5f } },
                                  { { 50.0f, 0, -16.0f }, -1.2f, { 6.5f, 4.5f, 6.0f } },
                                  { { 30.0f, 0, -27.0f }, 0.1f, { 5.0f, 4.0f, 5.0f } },
                                  { { -6.0f, 0, -30.0f }, -0.2f, { 6.0f, 4.5f, 6.5f } },
                                  { { 72.0f, 0, 2.0f }, 1.5f, { 5.0f, 4.0f, 5.0f } },
                                  { { -44.0f, 0, 4.0f }, 1.6f, { 5.5f, 4.0f, 6.0f } } };
        int          wallPick = 0;
        for ( const HouseS &h : houses )
        {
            const Vector3 at = { h.m_at.x, groundAt( h.m_at.x, h.m_at.z ) - 0.2f, h.m_at.z };
            addHouse( props, lamps, at, h.m_yaw, h.m_size, walls[wallPick++ % 4], rng );
        }
        // The church: a white nave, the tower with its onion dome and a lit clock.
        {
            const Vector3 at = { 12.0f, groundAt( 12.0f, 42.0f ) - 0.2f, 42.0f };
            addHouse( props, lamps, at, 0.0f, { 9.0f, 5.5f, 8.0f }, { 244, 240, 232, 255 }, rng );
            const Vector3 tw = at + Vector3{ -11.5f, 0.0f, 0.0f };
            props.box( tw + Vector3{ 0, 9.0f, 0 }, { 2.4f, 0, 0 }, { 0, 9.0f, 0 }, { 0, 0, 2.4f },
                       { 244, 240, 232, 255 } );
            props.frustum( tw + Vector3{ 0, 18.0f, 0 }, 1.2f, 2.5f, 2.7f, 10, { 60, 90, 70, 255 },
                           { 60, 90, 70, 255 } );
            props.frustum( tw + Vector3{ 0, 19.2f, 0 }, 1.6f, 2.7f, 0.6f, 10, { 70, 100, 80, 255 },
                           { 70, 100, 80, 255 } );
            props.frustum( tw + Vector3{ 0, 20.8f, 0 }, 2.0f, 0.6f, 0.05f, 8, { 70, 100, 80, 255 },
                           { 70, 100, 80, 255 } );
            props.tube( tw + Vector3{ 0, 22.6f, 0 }, tw + Vector3{ 0, 24.0f, 0 }, 0.05f, 4, { 220, 190, 90, 255 } );
            lamps.box( tw + Vector3{ 0, 15.0f, -2.42f }, { 0.8f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.02f },
                       { 255, 226, 160, 255 } );
        }
        // The hut beside the lane: a counter under a lit awning, lanterns, a bench, fans with their mugs.
        {
            const Vector3 hut = { 14.0f, 0.0f, -( BankZ + 5.2f ) };
            props.box( hut + Vector3{ 0, 1.25f, -0.8f }, { 2.4f, 0, 0 }, { 0, 1.25f, 0 }, { 0, 0, 1.4f }, wood );
            props.quad( hut + Vector3{ -2.9f, 2.7f, 1.3f }, hut + Vector3{ 2.9f, 2.7f, 1.3f },
                        hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ -2.9f, 3.6f, -0.8f }, snow );
            props.quad( hut + Vector3{ 2.9f, 2.7f, -2.9f }, hut + Vector3{ -2.9f, 2.7f, -2.9f },
                        hut + Vector3{ -2.9f, 3.6f, -0.8f }, hut + Vector3{ 2.9f, 3.6f, -0.8f }, snow );
            // The roof's boards underneath, seen from the counter and from the ends (the snow alone vanished there).
            props.quad( hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ 2.9f, 2.7f, 1.3f },
                        hut + Vector3{ -2.9f, 2.7f, 1.3f }, hut + Vector3{ -2.9f, 3.6f, -0.8f }, darkWood );
            props.quad( hut + Vector3{ 2.9f, 3.6f, -0.8f }, hut + Vector3{ -2.9f, 3.6f, -0.8f },
                        hut + Vector3{ -2.9f, 2.7f, -2.9f }, hut + Vector3{ 2.9f, 2.7f, -2.9f }, darkWood );
            props.box( hut + Vector3{ 0, 1.05f, 0.75f }, { 2.3f, 0, 0 }, { 0, 0.06f, 0 }, { 0, 0, 0.25f }, darkWood );
            props.box( hut + Vector3{ 0, 0.5f, 0.62f }, { 2.3f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.05f }, wood );
            lamps.box( hut + Vector3{ 0, 1.85f, 0.61f }, { 2.0f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 0.02f },
                       { 255, 190, 110, 255 } );
            for ( float x : { -2.6f, 2.6f } )
            {
                props.tube( hut + Vector3{ x, 2.2f, 1.2f }, hut + Vector3{ x, 2.5f, 1.2f }, 0.015f, 4, metal );
                lamps.cube( hut + Vector3{ x, 2.08f, 1.2f }, { 0.16f, 0.22f, 0.16f }, { 255, 206, 130, 255 } );
            }
            for ( int k = 0; k < 10; ++k )
            {
                const float x = hut.x - 3.6f + k * 0.8f + rng.range( -0.2f, 0.2f );
                fanSpots.push_back( { x, 0.0f, hut.z + 2.0f + rng.range( 0.0f, 1.2f ) } );
                fanLook.push_back( { x + rng.range( -3.0f, 3.0f ), 0.0f, 0.0f } );
            }
            for ( int k = 0; k < 8; ++k )
            {
                const float x = 4.0f + k * 3.2f + rng.range( -0.4f, 0.4f );
                fanSpots.push_back( { x, 0.0f, BankZ + 1.5f + rng.range( 0.0f, 0.6f ) } );
                fanLook.push_back( { x + 1.0f, 0.0f, 0.0f } );
            }
        }
        // Fairy lights on poles along both banks and across the ends: sagging wires, warm and coloured bulbs.
        const Color bulbs[] = { { 255, 226, 170, 255 },
                                { 255, 180, 90, 255 },
                                { 255, 110, 90, 255 },
                                { 140, 220, 140, 255 },
                                { 150, 180, 255, 255 } };
        auto        string = [&]( Vector3 a, Vector3 b, int count, float sag )
        {
            Vector3 last = a;
            for ( int k = 1; k <= count; ++k )
            {
                const float   t = static_cast<float>( k ) / count;
                const Vector3 p = Vector3Lerp( a, b, t ) - Vector3{ 0.0f, 4.0f * sag * t * ( 1.0f - t ), 0.0f };
                props.tube( last, p, 0.008f, 3, { 30, 30, 34, 255 } );
                if ( k < count )
                    lamps.cube( p - Vector3{ 0, 0.05f, 0 }, { 0.07f, 0.09f, 0.07f },
                                bulbs[( k + static_cast<int>( a.x * 3.0f ) ) % 5] );
                last = p;
            }
        };
        for ( float side : { -1.0f, 1.0f } )
        {
            const float z = side * ( BankZ + 1.15f );
            for ( float x = -3.0f; x < 33.0f; x += 6.0f )
            {
                props.tube( { x, -0.05f, z }, { x, 3.9f, z }, 0.05f, 5, darkWood );
                if ( x + 6.0f < 33.0f ) string( { x, 3.8f, z }, { x + 6.0f, 3.8f, z }, 10, 0.45f );
            }
        }
        for ( float x : { 9.0f, 21.0f } )
            string( { x, 3.8f, -( BankZ + 1.15f ) }, { x, 3.8f, BankZ + 1.15f }, 12, 0.7f );
        // Street lamps on the shore path.
        for ( float x : { -14.0f, 0.0f, 28.0f, 44.0f } )
        {
            const float z = x < 10.0f ? -19.0f : 19.0f;
            props.tube( { x, groundAt( x, z ) - 0.1f, z }, { x, groundAt( x, z ) + 3.2f, z }, 0.06f, 6, metal );
            lamps.cube( { x, groundAt( x, z ) + 3.35f, z }, { 0.3f, 0.35f, 0.3f }, { 255, 214, 150, 255 } );
        }
        for ( int k = 0; k < 40; ++k )
        {
            const float a = rng.range( 0.0f, 2.0f * Pi ), d = rng.range( 1.15f, 2.4f );
            const float px = midX + std::cos( a ) * radii.x * d, pz = std::sin( a ) * radii.y * d * 1.6f;
            if ( std::fabs( pz ) < 16.0f && std::fabs( px - midX ) < 40.0f ) continue;
            addTree( trees, { px, groundAt( px, pz ) - 0.3f, pz }, rng.range( 7.0f, 14.0f ), rng );
        }
        for ( float x = -160.0f; x < 200.0f; x += 10.0f )
            for ( float z = -160.0f; z < 160.0f; z += 10.0f )
            {
                const float px = x + rng.range( -4.0f, 4.0f ), pz = z + rng.range( -4.0f, 4.0f );
                if ( std::sqrt( ( px - midX ) * ( px - midX ) + pz * pz ) < 80.0f ||
                     fbm( px * 0.015f, pz * 0.015f ) < 0.5f )
                    continue;
                addTree( trees, { px, groundAt( px, pz ) - 0.3f, pz }, rng.range( 9.0f, 16.0f ), rng );
            }
        m_zone = { -10.0f, 40.0f, 12.0f, 10.0f };
    }
    m_props = props.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_fans.build( fanSpots, 77 + m_spec.m_seed, fanLook, crowd );
}

void Eisstock::drawStock( Renderer &r, const Matrix &at, int team ) const
{
    const int t = std::clamp( team, 0, 2 );
    r.draw( m_stockBase, SurfaceE::PLAIN, at );
    r.draw( m_stockCap, SurfaceE::PLAIN, at, CapColor[t] );
    r.draw( m_stockMark, SurfaceE::PLAIN, at, MarkColor[t] );
}

void Eisstock::chips( Vector3 at, int count, float speed )
{
    for ( int k = 0; k < count && m_chips.size() < 160; ++k )
    {
        const float a = m_rng.range( 0.0f, 2.0f * Pi );
        m_chips.push_back( at );
        m_chipVel.push_back( { std::cos( a ) * speed * m_rng.range( 0.3f, 1.0f ), speed * m_rng.range( 0.6f, 1.6f ),
                               std::sin( a ) * speed * m_rng.range( 0.3f, 1.0f ) } );
        m_chipLife.push_back( m_rng.range( 0.3f, 0.7f ) );
    }
}

void Eisstock::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    if ( m_light.m_night > 0.5f ) r.setLampLevel( 0.7f );
    const FieldS f = field();

    auto scene = [&]( bool shadow )
    {
        r.draw( m_ground, SurfaceE::SNOW );
        // The lane's ice lies flat at y = 0: the call site for the renderer's mirror reflections once it offers them
        // (turn them on here for m_iceMesh and m_paint, the plane y = 0, so stocks, Daube and people mirror in it).
        r.draw( m_iceMesh, SurfaceE::SHEET );
        if ( m_iceRest.vertexCount ) r.draw( m_iceRest, SurfaceE::SHEET );
        r.draw( m_paint, SurfaceE::SHEET );
        r.draw( m_props, SurfaceE::BUILT );
        r.draw( m_lamps, SurfaceE::GLOW );
        r.draw( m_trees, SurfaceE::TREE );
        m_fans.draw( r, c.m_figure );
        if ( m_hall ) m_hall->draw( r, c.m_figure );

        // The Daube, the stocks on the ice, the dead ones in a row beside the field.
        int aside[3] = {};
        for ( size_t i = 0; i < m_bodies.size(); ++i )
        {
            const IceBodyS &b = m_bodies[i];
            if ( b.m_team < 0 )
            {
                r.draw( m_daube, SurfaceE::PLAIN, MatrixTranslate( b.m_pos.x, 0.0f, b.m_pos.y ) );
                continue;
            }
            Vector2 p = b.m_pos;
            if ( b.m_dead )
            {
                const int   t = std::clamp( b.m_team, 0, 2 );
                const float side = ( t == 0 ? -1.0f : 1.0f ) * static_cast<float>( m_dir );
                p = { f.front() + static_cast<float>( m_dir ) * ( 0.4f + 0.34f * aside[t]++ ),
                      side * ( BankZ - 0.22f ) };
            }
            else if ( static_cast<int>( i ) == m_current )
                p = p + m_releaseShift;
            drawStock( r, MatrixMultiply( MatrixRotateY( b.m_yaw ), MatrixTranslate( p.x, 0.0f, p.y ) ), b.m_team );
        }
        // The stocks still to be thrown stand beside their throwers; the thrower's hangs from his hand.
        if ( !m_target )
            for ( int t = 0; t < 2; ++t )
                for ( int k = m_thrown[t]; k < 4; ++k )
                {
                    const EisPersonS &p = m_people[t][k];
                    if ( !p.m_shown || ( t == m_throwerTeam && k == m_throwerSlot ) ) continue;
                    const Vector3 foot = Vector3Transform( { -0.32f, 0.0f, 0.12f }, p.m_world );
                    drawStock(
                        r,
                        MatrixMultiply( MatrixRotateY( p.m_yaw - 0.5f * Pi ), MatrixTranslate( foot.x, 0.0f, foot.z ) ),
                        t );
                }
        if ( m_current < 0 && ( m_phase == PhaseE::AIM || m_phase == PhaseE::SWING ) ) drawStock( r, m_inHand, m_team );

        // The people.
        if ( c.m_figure.ready() )
            for ( const auto &team : m_people )
                for ( const EisPersonS &p : team )
                {
                    if ( !p.m_shown || p.m_bones.empty() ) continue;
                    const int        look = std::clamp( p.m_team, 0, 2 );
                    const SkinModel &m = c.m_figure.body( p.m_body );
                    r.setSuit( SuitA[look], SuitB[look], SuitC[look] );
                    for ( int i = 0; i < m.m_body.meshCount; ++i )
                    {
                        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]],
                                       p.m_bones.data(), static_cast<int>( p.m_bones.size() ), p.m_world );
                    }
                    drawFace( r, m, p.m_bones.data(), static_cast<int>( p.m_bones.size() ), p.m_world,
                              looksOf( "eis" + std::to_string( static_cast<int>( &p - &team[0] ) + 10 * look ), p.m_body == 1 ) );
                    r.draw( m_cap, SurfaceE::PLAIN, MatrixMultiply( p.m_hatAt, p.m_world ), HatColor[look] );
                }
        if ( shadow ) return;

        // On the ice: the line's mark at the Mittelkreuz's distance while aiming, the easy level's path, and at the
        // count the measure from the Daube to each stock that scores.
        rlBegin( RL_QUADS );
        auto mark = [&]( Vector2 p, float size, Color col )
        {
            rlColor4ub( col.r, col.g, col.b, col.a );
            const Vector3 q = onIce( p, 0.006f );
            rlVertex3f( q.x - size, q.y, q.z );
            rlVertex3f( q.x, q.y, q.z + size );
            rlVertex3f( q.x + size, q.y, q.z );
            rlVertex3f( q.x, q.y, q.z - size );
        };
        auto band = [&]( Vector2 a, Vector2 b, float w, Color col )
        {
            const Vector2 d = Vector2Normalize( b - a ), s = Vector2{ -d.y, d.x } * ( 0.5f * w );
            rlColor4ub( col.r, col.g, col.b, col.a );
            for ( Vector2 q : { a - s, a + s, b + s, b - s } ) rlVertex3f( q.x, 0.007f, q.y );
        };
        for ( size_t i = 0; i < m_path.size(); i += 2 ) mark( m_path[i], 0.045f, { 40, 220, 120, 200 } );
        if ( m_phase == PhaseE::AIM || ( m_phase == PhaseE::SWING && m_swing == SwingE::BACK ) )
        {
            const Vector2 at = { m_drill ? m_drillAt : f.cross().x, static_cast<float>( m_dir ) * m_aim.m_aim };
            const Color   col = { 255, 220, 60, 235 };
            band( at - Vector2{ 0.3f, 0.0f }, at + Vector2{ 0.3f, 0.0f }, 0.05f, col );
            band( at - Vector2{ 0.0f, 0.3f }, at + Vector2{ 0.0f, 0.3f }, 0.05f, col );
            for ( int k = 0; k < 20; ++k )
            {
                const float a0 = 2.0f * Pi * k / 20.0f, a1 = 2.0f * Pi * ( k + 1 ) / 20.0f;
                band( at + Vector2{ std::cos( a0 ), std::sin( a0 ) } * 0.2f,
                      at + Vector2{ std::cos( a1 ), std::sin( a1 ) } * 0.2f, 0.035f, col );
            }
            // A slim pin standing on it, so the line reads from far down the lane.
            rlColor4ub( col.r, col.g, col.b, col.a );
            for ( Vector2 w : { Vector2{ 0.018f, 0.0f }, Vector2{ 0.0f, 0.018f }, Vector2{ -0.018f, 0.0f },
                                Vector2{ 0.0f, -0.018f } } )
            {
                // Each side once in either winding, so it shows from everywhere.
                rlVertex3f( at.x - w.x, 0.0f, at.y - w.y );
                rlVertex3f( at.x + w.x, 0.0f, at.y + w.y );
                rlVertex3f( at.x + w.x, 0.5f, at.y + w.y );
                rlVertex3f( at.x - w.x, 0.5f, at.y - w.y );
            }
        }
        if ( m_phase == PhaseE::COUNT && !m_target && m_count.m_team >= 0 )
        {
            const IceBodyS &d = m_bodies[0];
            for ( const IceBodyS &s : m_bodies )
            {
                if ( s.m_dead || s.m_team != m_count.m_team || !touches( s, f ) ) continue;
                if ( gapTo( s, d ) >= m_count.m_best[1 - m_count.m_team] - 0.001f ) continue;
                const Vector2 dir = Vector2Normalize( s.m_pos - d.m_pos );
                band( d.m_pos + dir * DaubeR, s.m_pos - dir * StockR, 0.02f, { 255, 230, 80, 240 } );
            }
        }
        rlEnd();

        // Ice chips glinting.
        if ( !m_chips.empty() )
        {
            beginPuffs();
            const Vector3 sun = Vector3Normalize( m_light.m_sunDir );
            for ( size_t i = 0; i < m_chips.size(); ++i )
                drawPuff( m_cam, m_chips[i], 0.03f + 0.02f * m_chipLife[i],
                          { 240, 246, 255, static_cast<unsigned char>( 160 * std::min( 1.0f, m_chipLife[i] * 3.0f ) ) },
                          sun );
            endPuffs();
        }
        m_snowfall.draw( m_cam );
    };
    // The shadow map round what the camera looks at: sharp at the throw close up, wider over the field.
    const float spread = clampf( Vector3Distance( m_cam.position, m_cam.target ) * 0.7f, 6.0f, 30.0f );
    // Each place its own mountains: the mountain lake under glaciers, the village pond in its valley, the other lake
    // before the foothills.
    static constexpr int Panoramas[] = { P_ALPINE, P_VALLEY, P_PREALPS };
    if ( m_hall )
        m_hall->setPanorama( r );
    else
        r.setPanorama( Panoramas[m_place % 3], m_panoramaY, 2.0f + 1.6f * m_place );
    r.shadowPass( m_cam.target, spread, m_light, [&]() { scene( true ); } );
    // The ice mirrors the players, the stocks and the lights.
    r.reflectionPass( m_cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z, m_zone.w );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    scene( false );
    r.end();
    drawHud( c );
}

void Eisstock::updateCamera( float dt )
{
    const float   d = static_cast<float>( m_dir );
    const Vector2 spot = { m_dir > 0 ? NearSpot : FarSpot, 0.0f }, fwd = { d, 0.0f }, right = { 0.0f, d };
    const FieldS  f = field();
    const Vector2 cross = m_drill ? Vector2{ m_drillAt, 0.0f } : f.cross();   // the drill's Daube lies anywhere on the lane
    const Vector2 root = spot - fwd * 0.1f - right * 0.31f;
    Vector3       pos{}, at{};
    float         fov = 40.0f;
    // The field from high in front of it, and from above.
    const Vector3 fieldFrom = onIce( cross - fwd * 6.5f, 5.2f ), fieldAt = onIce( cross + fwd * 0.6f, 0.0f );
    const Vector3 aboveFrom = onIce( cross - fwd * 1.6f, 8.0f ), aboveAt = onIce( cross + fwd * 0.15f, 0.0f );
    // The throw close up: beside the thrower on the side of the stock, a little in front of him; the computer's
    // throws a little more from the front, so both kinds look different.
    const bool    cpu = computerThrows();
    const Vector3 closeFrom =
        onIce( root + right * ( cpu ? 2.6f : 3.3f ) + fwd * ( cpu ? 3.0f : 1.9f ), cpu ? 1.3f : 1.05f );
    const Vector3 closeAt = onIce( root + fwd * 0.45f + right * 0.15f, 0.66f );
    switch ( m_phase )
    {
    case PhaseE::AIM:
        // A long lens from high behind the Abspielstelle down the lane to the Moar at the field.
        pos = onIce( spot - fwd * 8.0f + right * 1.0f, 6.0f );
        at = onIce( cross + fwd * 0.5f, 0.55f );
        fov = 10.0f;
        if ( m_hall && m_hall->indoor() )
        {
            // Under a roof the long lens down the lane would look straight into the scoreboard hanging at the end: the
            // field from high in front of it instead, the line's mark and the Moar in the middle of the picture.
            pos = onIce( cross - fwd * 7.5f + right * 1.5f, 4.6f );
            at = onIce( cross + fwd * 0.4f, 0.3f );
            fov = 34.0f;
        }
        else if ( !m_closeup && !m_drill && !m_target && m_thrown[0] + m_thrown[1] == 0 && m_phaseTime < 3.2f )
        {
            // An open-air venue's establishing shot at the start of each end: low behind the Abspielstelle, the lane running
            // away under a wide lens to the village, the trees and the mountains of the place; the long lens then comes
            // down on the field as the camera drifts on (the AIM camera's approach does the move).
            const float rise = smooth01( m_phaseTime / 3.2f );
            pos = onIce( spot - fwd * 5.5f + right * 0.9f, 1.7f + 0.6f * rise );
            at = onIce( cross + fwd * 22.0f, 4.5f + 3.0f * rise );
            fov = 56.0f;
            if ( m_phaseTime < 2.0f * dt ) m_cut = true;
        }
        if ( m_closeup && !m_target && m_thrown[m_team] > 0 )
        {
            // --closeup: the Moar pointing out the line, seen close from the field's front corner.
            const Vector2 moar = m_people[m_team][0].m_at;
            pos = onIce( moar - fwd * 3.6f + right * 2.2f, 1.5f );
            at = onIce( moar - fwd * 0.8f, 0.7f );
            fov = 40.0f;
        }
        break;
    case PhaseE::SWING:
        pos = closeFrom;
        at = closeAt;
        fov = 36.0f;
        break;
    case PhaseE::TRAVEL:
    {
        const IceBodyS &s = m_bodies[std::clamp( m_current, 0, static_cast<int>( m_bodies.size() ) - 1 )];
        const float     along = ( s.m_pos.x - spot.x ) * d;
        const float     hold = m_closeup ? 2.4f : 0.7f;
        if ( m_phaseTime < hold )
        {
            pos = closeFrom;
            at = Vector3Lerp( closeAt, onIce( s.m_pos, 0.1f ), smooth01( m_phaseTime / hold ) );
            fov = 36.0f;
            break;
        }
        // From the thrower a cut to the stock's chase (a slow swing over would lose it for a moment).
        if ( m_phaseTime - dt < hold ) m_cut = true;
        Vector2 dir = Vector2LengthSqr( s.m_vel ) > 1e-4f ? Vector2Normalize( s.m_vel ) : fwd;
        dir = Vector2Normalize( Vector2Lerp( fwd, dir, 0.4f ) );
        const Vector3 chaseFrom = onIce( s.m_pos - dir * 4.5f, 1.7f ), chaseAt = onIce( s.m_pos + dir * 7.0f, 0.0f );
        const float   k = smooth01( ( along - ( ( m_drill ? m_drillAt : Reach ) - 11.0f ) ) / 6.0f );
        pos = Vector3Lerp( chaseFrom, fieldFrom, k );
        at = Vector3Lerp( chaseAt, fieldAt, k );
        fov = lerpf( 44.0f, 38.0f, k );
        break;
    }
    case PhaseE::SETTLE:
    {
        // From above, close over the Daube and the stocks round it (the Zielschießen: over the rings that count).
        const Vector2 near = m_target ? ( m_task.m_kind == ZielE::KNOCK ? cross : m_task.m_rings )
                                      : Vector2Lerp( cross, m_bodies[0].m_pos, 0.8f );
        pos = onIce( near - fwd * 1.2f, m_target ? 6.5f : 5.0f );
        at = onIce( near + fwd * 0.1f, 0.0f );
        fov = 42.0f;
        break;
    }
    case PhaseE::COUNT:
        pos = aboveFrom;
        at = aboveAt;
        fov = m_target ? 46.0f : 42.0f;
        if ( !m_target )
        {
            // The Daube and the measured stocks above the board in the middle of the screen.
            const Vector2 daube = m_bodies[0].m_pos;
            pos = onIce( daube - fwd * 3.6f, 7.0f );
            at = onIce( daube - fwd * 1.2f, 0.0f );
        }
        break;
    case PhaseE::OVER:
        pos = onIce( cross - fwd * 14.0f - right * 9.0f, 5.0f );
        at = onIce( cross - fwd * 4.0f, 0.6f );
        fov = 48.0f;
        break;
    }
    pos = insideHall( m_hall.get(), pos );
    at = insideHall( m_hall.get(), at );
    const bool cut = m_cut || m_camPos.y == 0.0f ||
                     ( m_camShown != m_phase && ( m_phase == PhaseE::SWING || m_phase == PhaseE::OVER ) );
    m_camShown = m_phase;
    m_cut = false;
    if ( cut )
    {
        m_camPos = pos;
        m_camTarget = at;
        m_fov = fov;
    }
    m_camPos = approach3( m_camPos, pos, 4.5f, dt );
    m_camTarget = approach3( m_camTarget, at, 6.0f, dt );
    m_fov = approach( m_fov, fov, 4.0f, dt );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Eisstock::buildHallIce()
{
    // The rink's ice outside the lane's (its uv far off the markings of the ice's surface, as the lane's own): four patches
    // round the lane, so that nothing lies on top of anything.
    const RinkS   rk = m_hall->spec().m_rink;
    const float   x0 = rk.m_centre.x - rk.m_halfX, x1 = rk.m_centre.x + rk.m_halfX, z0 = -rk.m_halfZ, z1 = rk.m_halfZ;
    const float   lx0 = NearSill - 1.0f, lx1 = FarSill + 1.0f;
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    const Color   col = { 182, 206, 226, 255 };
    MeshBuilder   rest;
    auto          patch = [&]( float xa, float xb, float za, float zb )
    {
        if ( xb <= xa || zb <= za ) return;
        const int nx = std::max( 1, static_cast<int>( ( xb - xa ) / 4.0f ) ), nz = std::max( 1, static_cast<int>( ( zb - za ) / 4.0f ) );
        for ( int i = 0; i < nx; ++i )
            for ( int k = 0; k < nz; ++k )
            {
                const float   a0 = xa + ( xb - xa ) * i / nx, a1 = xa + ( xb - xa ) * ( i + 1 ) / nx;
                const float   b0 = za + ( zb - za ) * k / nz, b1 = za + ( zb - za ) * ( k + 1 ) / nz;
                const Vector2 q[4] = { { a0, b0 }, { a1, b0 }, { a1, b1 }, { a0, b1 } };
                for ( int o : { 0, 2, 1, 0, 3, 2 } ) rest.vertex( onIce( q[o] ), up, col, { q[o].x + UvOff, q[o].y + UvOff } );
            }
    };
    patch( x0, x1, z0, -BankZ );
    patch( x0, x1, BankZ, z1 );
    patch( x0, lx0, -BankZ, BankZ );
    patch( lx1, x1, -BankZ, BankZ );
    m_iceRest = rest.build();
}

}   // namespace coldgold
