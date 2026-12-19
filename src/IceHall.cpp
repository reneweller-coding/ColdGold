/**
 * @file IceHall.cpp
 * @brief The ice halls and the frozen lake. A hall is built from its pieces - rink boards, stands with their crowd and
 *        banners, the shell of walls and roof of its kind, the light grid, the video cube - each into a mesh of its
 *        own kind (buildings, boards' signs, banners, glowing lights); the roof and its lights stay out of the shadow
 *        pass. The lake is a terrain bowl with the ice in its middle, snow banks, temporary stands, string lights and
 *        the resort's village on the shore.
 * @author Rene Weller
 */
#include "IceHall.h"

#include "Assets.h"
#include "Boards.h"
#include "Config.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Resort.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

RinkS rinkOf( RinkKindE kind )
{
    RinkS r;
    switch ( kind )
    {
    case RinkKindE::OVAL: r.m_halfX = 93.6f; r.m_halfZ = 38.4f; r.m_corner = 38.4f; break;
    case RinkKindE::SHORT_TRACK: r.m_halfX = 30.0f; r.m_halfZ = 15.0f; r.m_corner = 8.5f; break;
    case RinkKindE::CURLING: r.m_halfX = 31.0f; r.m_halfZ = 10.0f; r.m_corner = 0.0f; break;
    case RinkKindE::EISSTOCK: r.m_halfX = 21.0f; r.m_halfZ = 6.0f; r.m_corner = 0.0f; break;
    case RinkKindE::Rinks: break;
    }
    return r;
}

namespace
{

constexpr int BannerCells = 24;   ///< banners in the atlas (tools/make_hall_banners.py)

Texture2D g_banners = {};   ///< the banners' atlas (loaded at the first build)

/** @brief The banners' atlas, loaded once. */
const Texture2D &bannerAtlas()
{
    if ( g_banners.id == 0 )
    {
        const std::string path = assetsDir() + "/textures/hall/banners.png";
        if ( FileExists( path.c_str() ) )
        {
            g_banners = LoadTexture( path.c_str() );
            GenTextureMipmaps( &g_banners );
            SetTextureFilter( g_banners, TEXTURE_FILTER_TRILINEAR );
            SetTextureWrap( g_banners, TEXTURE_WRAP_CLAMP );
        }
        else
            TraceLog( LOG_WARNING, "ICEHALL: %s is missing, the banners stay out", path.c_str() );
    }
    return g_banners;
}

/** @brief A rounded rectangle's outline, walked by arc length from the middle of the +x side, counter-clockwise. */
struct RoundRectS
{
    Vector2 m_ctr{};     ///< middle
    float   m_hx = 1.0f;   ///< half length
    float   m_hz = 1.0f;   ///< half width
    float   m_c = 0.0f;    ///< corner radius

    /** @return the outline's length (at distance 0) */
    float perimeter() const { return 4.0f * ( m_hx - m_c ) + 4.0f * ( m_hz - m_c ) + 2.0f * Pi * m_c; }

    /**
     * @param[in]  s    arc length along the outline
     * @param[in]  d    distance out from it
     * @param[out] n    the outward normal (may be null)
     * @param[out] t    the direction of travel (may be null)
     * @return the point on the ground (y 0)
     */
    Vector3 point( float s, float d, Vector3 *n = nullptr, Vector3 *t = nullptr ) const
    {
        const float cx = m_hx - m_c, cz = m_hz - m_c, arc = 0.5f * Pi * m_c, per = perimeter();
        const float seg[8] = { 2.0f * cz, arc, 2.0f * cx, arc, 2.0f * cz, arc, 2.0f * cx, arc };
        s = std::fmod( s, per );
        if ( s < 0.0f ) s += per;
        int k = 0;
        while ( k < 7 && s >= seg[k] )
        {
            s -= seg[k];
            ++k;
        }
        Vector2     p{}, nn{}, tt{};
        const float th0[4] = { 0.0f, 0.5f * Pi, Pi, 1.5f * Pi };
        const Vector2 cen[4] = { { cx, cz }, { -cx, cz }, { -cx, -cz }, { cx, -cz } };
        switch ( k )
        {
        case 0: p = { m_hx + d, -cz + s }; nn = { 1, 0 }; tt = { 0, 1 }; break;
        case 2: p = { cx - s, m_hz + d }; nn = { 0, 1 }; tt = { -1, 0 }; break;
        case 4: p = { -m_hx - d, cz - s }; nn = { -1, 0 }; tt = { 0, -1 }; break;
        case 6: p = { -cx + s, -m_hz - d }; nn = { 0, -1 }; tt = { 1, 0 }; break;
        default:
        {
            const int   q = k / 2;
            const float th = th0[q] + ( m_c > 1e-4f ? s / m_c : 0.0f );
            nn = { std::cos( th ), std::sin( th ) };
            tt = { -std::sin( th ), std::cos( th ) };
            p = { cen[q].x + nn.x * ( m_c + d ), cen[q].y + nn.y * ( m_c + d ) };
            break;
        }
        }
        if ( n ) *n = { nn.x, 0.0f, nn.y };
        if ( t ) *t = { tt.x, 0.0f, tt.y };
        return { m_ctr.x + p.x, 0.0f, m_ctr.y + p.y };
    }
};

/** @brief Everything one build collects. */
struct BuildS
{
    MeshBuilder             ground, floor, ice, props, shell, signs, lamps, lights, banners, screens;
    std::vector<SpectatorS> crowd;       ///< the stands' people
    std::vector<Vector3>    fanSpots;    ///< fans standing by the rink
    std::vector<Vector3>    fanLook;     ///< ... what they face
    std::vector<Vector3>    centres;     ///< the stands' middles
    Rng                     rng;         ///< randomness
    int                     quality = 2; ///< 0 .. 2
    unsigned                seed = 1u;   ///< the venue's
    bool                    night = false;   ///< open air lit
    int                     lights_n = 0;    ///< lights built
    int                     banners_n = 0;   ///< banners built
    int                     bannerK = 0;     ///< the next banner
    float                   fill = 0.7f;     ///< how full the stands are

    explicit BuildS( unsigned s ) : rng( 4177ull + s * 131ull ), seed( s ) {}

    /** @return the next banner's cell (neighbours differ, each hall its own order) */
    int nextBanner()
    {
        const int k = bannerK++;
        return static_cast<int>( ( static_cast<unsigned>( k ) * 7u + seed * 5u + static_cast<unsigned>( k / 3 ) * 11u ) % 20u );
    }
};

/** @brief A quad wound to face a side. */
void quadOut( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 hint, Color col )
{
    if ( Vector3DotProduct( Vector3CrossProduct( b - a, c - a ), hint ) < 0.0f ) mb.quad( a, d, c, b, col );
    else
        mb.quad( a, b, c, d, col );
}

/** @brief A long member between two points: a box whose x runs along it, as high and as wide as given. */
void beam( MeshBuilder &mb, Vector3 a, Vector3 b, float hh, float hw, Color col, Vector3 hint = { 0, 1, 0 } )
{
    const Vector3 d = b - a;
    const float   len = Vector3Length( d );
    if ( len < 1e-4f ) return;
    const Vector3 t = d / len;
    if ( std::fabs( Vector3DotProduct( t, hint ) ) > 0.95f ) hint = { 1, 0, 0 };
    const Vector3 z0 = Vector3Normalize( Vector3CrossProduct( t, hint ) );
    const Vector3 y0 = Vector3CrossProduct( z0, t );
    mb.box( ( a + b ) * 0.5f, t * ( len * 0.5f ), y0 * hh, z0 * hw, col );
}

/** @brief A banner: the cell's picture on a quad (its left to its right as the viewer sees it). */
void bannerQuad( BuildS &b, int cell, Vector3 centre, Vector3 right, float w, float h )
{
    const int   c = std::clamp( cell, 0, BannerCells - 1 );
    const float u0 = static_cast<float>( c % 4 ) * 0.25f + 0.002f, u1 = u0 + 0.25f - 0.004f;
    const float v0 = static_cast<float>( c / 4 ) / 6.0f + 0.003f, v1 = v0 + 1.0f / 6.0f - 0.006f;
    const Vector3 up = { 0, 1, 0 };
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( right, up ) );
    const Vector3 lb = centre - right * ( w * 0.5f ) - up * ( h * 0.5f ), rb = centre + right * ( w * 0.5f ) - up * ( h * 0.5f );
    const Vector3 rt = rb + up * h, lt = lb + up * h;
    MeshBuilder  &mb = b.banners;
    mb.vertex( lb, n, WHITE, { u0, v1 } );
    mb.vertex( rb, n, WHITE, { u1, v1 } );
    mb.vertex( rt, n, WHITE, { u1, v0 } );
    mb.vertex( lb, n, WHITE, { u0, v1 } );
    mb.vertex( rt, n, WHITE, { u1, v0 } );
    mb.vertex( lt, n, WHITE, { u0, v0 } );
    ++b.banners_n;
}

/** @brief A face of the video cube or scoreboard: the picture (render texture: its top at v = 1) on a quad. */
void screenFace( BuildS &b, Vector3 centre, Vector3 right, float w, float h )
{
    const Vector3 up = { 0, 1, 0 };
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( right, up ) );
    const Vector3 lb = centre - right * ( w * 0.5f ) - up * ( h * 0.5f ), rb = centre + right * ( w * 0.5f ) - up * ( h * 0.5f );
    const Vector3 rt = rb + up * h, lt = lb + up * h;
    MeshBuilder  &mb = b.screens;
    mb.vertex( lb, n, WHITE, { 0, 0 } );
    mb.vertex( rb, n, WHITE, { 1, 0 } );
    mb.vertex( rt, n, WHITE, { 1, 1 } );
    mb.vertex( lb, n, WHITE, { 0, 0 } );
    mb.vertex( rt, n, WHITE, { 1, 1 } );
    mb.vertex( lt, n, WHITE, { 0, 1 } );
}

/** @brief A wall from a to c (ground points) between two heights, wound to face the hint. */
void wallQuad( MeshBuilder &mb, Vector3 a, Vector3 c, float y0, float y1, Color col, Vector3 hint )
{
    quadOut( mb, a + Vector3{ 0, y0, 0 }, c + Vector3{ 0, y0, 0 }, c + Vector3{ 0, y1, 0 }, a + Vector3{ 0, y1, 0 }, hint, col );
}

/** @brief The ice: a fan of rings from the middle to the boards, lying flat (SHEET). */
void buildIce( BuildS &b, const RoundRectS &rr )
{
    const Color  sheet = { 204, 220, 240, 255 };
    const float  per = rr.perimeter();
    const int    n = std::max( 48, static_cast<int>( per / 2.5f ) );
    const int    rings = std::clamp( static_cast<int>( std::max( rr.m_hx, rr.m_hz ) / 10.0f ) + 2, 3, 10 );
    auto         uv = []( Vector3 p ) { return Vector2{ -10.0f - ( p.x + 100.0f ) * 0.2f, p.z * 0.2f }; };
    auto         tri = [&]( Vector3 p, Vector3 q, Vector3 r )
    {
        if ( Vector3CrossProduct( q - p, r - p ).y < 0.0f ) std::swap( q, r );
        for ( Vector3 v : { p, q, r } ) b.ice.vertex( v, { 0, 1, 0 }, sheet, uv( v ) );
    };
    const Vector3 mid = { rr.m_ctr.x, 0.0f, rr.m_ctr.y };
    for ( int i = 0; i < n; ++i )
    {
        const Vector3 a = rr.point( per * static_cast<float>( i ) / static_cast<float>( n ), 0.0f );
        const Vector3 c = rr.point( per * static_cast<float>( i + 1 ) / static_cast<float>( n ), 0.0f );
        for ( int k = 0; k < rings; ++k )
        {
            const float   u0 = static_cast<float>( k ) / static_cast<float>( rings ), u1 = static_cast<float>( k + 1 ) / static_cast<float>( rings );
            const Vector3 a0 = Vector3Lerp( mid, a, u0 ), a1 = Vector3Lerp( mid, a, u1 );
            const Vector3 c0 = Vector3Lerp( mid, c, u0 ), c1 = Vector3Lerp( mid, c, u1 );
            if ( k == 0 ) tri( mid, a1, c1 );
            else
            {
                tri( a0, a1, c1 );
                tri( a0, c1, c0 );
            }
        }
    }
}

/** @brief The rink's boards: a low wall round the ice with the sponsors on it (the kind sets its height). */
void buildBoards( BuildS &b, const RoundRectS &rr, RinkKindE kind, bool open )
{
    const float per = rr.perimeter();
    const float step = per / std::max( 8.0f, std::floor( per / 3.0f ) );
    float       h = 0.55f;
    Color       body = { 238, 240, 244, 255 }, top = { 196, 36, 40, 255 };
    if ( kind == RinkKindE::SHORT_TRACK )
    {
        h = 0.95f;
        body = { 34, 86, 184, 255 };
        top = { 240, 242, 247, 255 };
    }
    else if ( kind == RinkKindE::CURLING || kind == RinkKindE::EISSTOCK )
        h = 0.28f;
    if ( open )
    {
        // Natural ice: a low rim of planks, no sponsors.
        h = 0.22f;
        body = { 150, 112, 74, 255 };
    }
    const bool signs = h > 0.5f && !open;
    int        k = 0;
    for ( float s = 0.0f; s < per - 1e-3f; s += step, ++k )
    {
        Vector3       n{}, t{};
        const Vector3 a = rr.point( s, 0.0f ), c = rr.point( s + step - 0.04f, 0.0f );
        const Vector3 mid = rr.point( s + step * 0.5f, 0.0f, &n, &t );
        const float   half = Vector3Distance( a, c ) * 0.5f;
        b.props.box( mid + n * 0.06f + Vector3{ 0, h * 0.5f, 0 }, n * 0.06f, { 0, h * 0.5f, 0 }, t * half, body );
        if ( h > 0.4f ) b.props.box( mid + n * 0.06f + Vector3{ 0, h + 0.03f, 0 }, n * 0.075f, { 0, 0.03f, 0 }, t * half, top );
        if ( signs )
        {
            const Vector4 cell = signCell( SignE::SPONSOR, venueSponsor( b.seed, k / 2 ) );
            addSign( b.signs, a - n * 0.015f, c - n * 0.015f, { 0, h * 0.78f, 0 }, cell );
        }
    }
}

/** @brief The look of a stand. */
enum class StandE : int
{
    TIMBER = 0,    ///< an old hall's benches on timber terraces
    SEATS = 1,     ///< a modern arena's coloured seats on concrete
    SCAFFOLD = 2   ///< a club's or a lake's stand: steel scaffold, plank benches
};

/** @brief A stand's seats for the crowd's budget. */
int standSeats( float length, int rows )
{
    return rows * std::max( 0, static_cast<int>( ( length - 1.0f ) / 0.9f ) );
}

/**
 * @brief A stand: terraces, seats, a fascia with banners, rails, the people.
 * @param[in,out] b       the build
 * @param[in]     front   the middle of the first row's front edge (on the floor)
 * @param[in]     along   the stand's direction (horizontal, unit)
 * @param[in]     back    away from the rink (horizontal, unit)
 * @param[in]     length  its length (m)
 * @param[in]     rows    how many rows
 * @param[in]     style   its look
 */
void buildStand( BuildS &b, Vector3 front, Vector3 along, Vector3 back, float length, int rows, StandE style )
{
    const float   rowD = 0.85f, rise = 0.45f;
    const Vector3 up = { 0, 1, 0 };
    const Vector3 third = Vector3CrossProduct( along, up );   // the boxes' z (their sign does not matter)
    const Color   riser = style == StandE::SEATS ? Color{ 172, 174, 180, 255 } : style == StandE::TIMBER ? Color{ 118, 84, 54, 255 } : Color{ 120, 126, 134, 255 };
    const Color   seatPal[4] = { { 44, 84, 168, 255 }, { 232, 236, 242, 255 }, { 196, 52, 52, 255 }, { 40, 140, 150, 255 } };
    const Color   plank = style == StandE::TIMBER ? Color{ 170, 126, 84, 255 } : Color{ 188, 160, 118, 255 };
    const float   sect = b.quality >= 2 ? 5.5f : 22.0f;
    b.centres.push_back( front + back * ( rows * rowD * 0.5f ) + up * ( 0.6f + rows * rise * 0.5f ) );
    for ( int i = 0; i < rows; ++i )
    {
        const float top = 0.6f + rise * static_cast<float>( i );
        const Vector3 c = front + back * ( rowD * static_cast<float>( i ) + rowD * 0.5f );
        b.props.box( c + up * ( top * 0.5f ), along * ( length * 0.5f ), up * ( top * 0.5f ), third * ( rowD * 0.5f ), riser );
        // The seats: coloured sections (modern), one plank (the others).
        const float sy = top + 0.1f;
        if ( style == StandE::SEATS && b.quality >= 1 )
        {
            const int sections = std::max( 1, static_cast<int>( length / sect ) );
            for ( int s = 0; s < sections; ++s )
            {
                const float   x0 = -length * 0.5f + length * static_cast<float>( s ) / static_cast<float>( sections );
                const float   x1 = x0 + length / static_cast<float>( sections ) - ( s % 4 == 3 ? 1.4f : 0.0f );
                const Color   col = seatPal[( static_cast<unsigned>( s / 2 ) * 3u + static_cast<unsigned>( i / 6 ) + b.seed ) % 4u];
                b.props.box( c + up * sy + along * ( ( x0 + x1 ) * 0.5f ) + back * 0.1f, along * ( ( x1 - x0 ) * 0.5f ), up * 0.1f, third * 0.24f, col );
            }
        }
        else
            b.props.box( c + up * sy + back * 0.1f, along * ( length * 0.5f - 0.2f ), up * 0.06f, third * 0.2f, plank );
        // The people.
        for ( float x = -length * 0.5f + 0.5f; x < length * 0.5f - 0.4f; x += 0.9f )
        {
            if ( style == StandE::SEATS )
            {
                // The aisle at the end of every fourth section.
                const float secLen = length / std::max( 1.0f, std::floor( length / sect ) ), at = x + length * 0.5f;
                const int   si = static_cast<int>( at / secLen );
                if ( si % 4 == 3 && at - static_cast<float>( si ) * secLen > secLen - 1.4f ) continue;
            }
            if ( b.rng.uniform() > b.fill ) continue;
            const Vector3 feet = front + along * ( x + b.rng.range( -0.1f, 0.1f ) ) + back * ( rowD * static_cast<float>( i ) + 0.55f ) + up * ( top + 0.02f );
            addSpectator( b.crowd, feet, feet - back * 12.0f + along * ( b.rng.range( -4.0f, 4.0f ) ) - up * ( top - 1.0f ), b.rng );
        }
    }
    // The fascia: a wall under the first row, banners on it (facing the rink).
    const Color steel = { 120, 126, 136, 255 };
    b.props.box( front - back * 0.06f + up * 0.3f, along * ( length * 0.5f ), up * 0.3f, third * 0.05f, style == StandE::SEATS ? Color{ 40, 48, 70, 255 } : Color{ 232, 232, 236, 255 } );
    if ( bannerAtlas().id != 0 )
    {
        const Vector3 right = Vector3CrossProduct( back, up );   // as the viewer in the rink sees it
        const float   bw = 4.8f, bh = bw / 8.0f;
        const int     count = std::max( 1, static_cast<int>( length / ( bw + 0.2f ) ) );
        for ( int k = 0; k < count; ++k )
        {
            const float x = ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( count ) * length - length * 0.5f;
            bannerQuad( b, b.nextBanner(), front + along * x - back * 0.12f + up * 0.33f, right, bw, bh );
        }
    }
    // Rails along the front of the seating, posts under the rail.
    if ( b.quality >= 1 )
    {
        const Vector3 r0 = front + back * ( rowD * 0.15f ) + up * 1.2f;
        b.props.tube( r0 - along * ( length * 0.5f ), r0 + along * ( length * 0.5f ), 0.035f, 5, steel );
        for ( float x = -length * 0.5f; x <= length * 0.5f + 0.1f; x += 6.0f )
            b.props.tube( r0 + along * x - up * 0.6f, r0 + along * x, 0.03f, 4, steel );
    }
    // Scaffolding under a temporary stand: posts and braces on its back.
    if ( style == StandE::SCAFFOLD )
    {
        const float topY = 0.6f + rise * static_cast<float>( rows );
        const Vector3 rear = front + back * ( rowD * static_cast<float>( rows ) );
        for ( float x = -length * 0.5f; x <= length * 0.5f + 0.1f; x += 3.0f )
        {
            b.props.tube( rear + along * x, rear + along * x + up * topY, 0.05f, 5, steel );
            b.props.tube( rear + along * x + up * topY * 0.2f, front + along * ( x + 1.5f ) + up * 0.3f, 0.03f, 4, steel );
        }
    }
}

// ------------------------------------------------------------------------------------------- the halls' shells

/** @brief The numbers a hall is laid out with. */
struct LayoutS
{
    float hx = 100.0f;      ///< the hall's inside, half its length (m)
    float hz = 50.0f;       ///< ... half its width
    float wallH = 9.0f;     ///< the walls' height (m)
    float roofH = 20.0f;    ///< the highest point (m)
    float standTop = 6.0f;  ///< the stands' highest row (m)
    int   rowsLong = 10;    ///< rows along the long sides
    int   rowsEnd = 6;      ///< rows at the ends
    bool  endStands = true; ///< stands at the ends
    bool  bothSides = true; ///< stands on both long sides
    float cx = 0.0f;        ///< the hall's middle (x)
    float cz = 0.0f;        ///< ... (z)
};

/** @brief An old hall: a barrel vault of timber arches over timber-clad walls, brass pendant lamps. */
void shellOldWood( BuildS &b, const LayoutS &l, RinkKindE rk )
{
    const float bay = rk == RinkKindE::OVAL ? 9.0f : 6.0f;
    const int   arches = std::max( 3, static_cast<int>( std::ceil( 2.0f * l.hx / bay ) ) + 1 );
    const float rise = l.roofH - l.wallH;
    const int   N = b.quality >= 2 ? 16 : b.quality == 1 ? 12 : 8;
    const Color wood = { 150, 106, 66, 255 }, woodDark = { 118, 82, 52, 255 }, deck = { 184, 138, 90, 255 }, deck2 = { 168, 124, 80, 255 };
    auto        vy = [&]( float z ) { const float u = ( z - l.cz ) / l.hz; return l.wallH + rise * ( 1.0f - u * u ); };
    // The arches and the deck between them.
    for ( int i = 0; i < arches; ++i )
    {
        const float x = l.cx - l.hx + 2.0f * l.hx * static_cast<float>( i ) / static_cast<float>( arches - 1 );
        for ( int j = 0; j < N; ++j )
        {
            const float z0 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
            const float z1 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j + 1 ) / static_cast<float>( N );
            beam( b.shell, { x, vy( z0 ) - 0.4f, z0 }, { x, vy( z1 ) - 0.4f, z1 }, 0.5f, 0.22f, wood );
        }
        // The tie beam across at the eaves and its hangers.
        if ( b.quality >= 1 )
        {
            b.shell.tube( { x, l.wallH - 0.6f, l.cz - l.hz }, { x, l.wallH - 0.6f, l.cz + l.hz }, 0.05f, 4, { 70, 72, 78, 255 } );
            if ( b.quality >= 2 )
                for ( float u : { -0.5f, -0.25f, 0.0f, 0.25f, 0.5f } )
                    b.shell.tube( { x, l.wallH - 0.6f, l.cz + u * l.hz }, { x, vy( l.cz + u * l.hz ) - 0.9f, l.cz + u * l.hz }, 0.025f, 4, { 70, 72, 78, 255 } );
        }
    }
    for ( int j = 0; j < N; ++j )
    {
        const float z0 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
        const float z1 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j + 1 ) / static_cast<float>( N );
        quadOut( b.shell, { l.cx - l.hx, vy( z0 ), z0 }, { l.cx + l.hx, vy( z0 ), z0 }, { l.cx + l.hx, vy( z1 ), z1 }, { l.cx - l.hx, vy( z1 ), z1 }, { 0, -1, 0 }, j % 2 ? deck : deck2 );
    }
    // Purlins along the vault.
    if ( b.quality >= 1 )
        for ( int j = 1; j < N; j += 2 )
        {
            const float z = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
            beam( b.shell, { l.cx - l.hx, vy( z ) - 0.55f, z }, { l.cx + l.hx, vy( z ) - 0.55f, z }, 0.14f, 0.14f, woodDark );
        }
    // Walls: plank-clad; the ends follow the vault.
    const Vector3 c00 = { l.cx - l.hx, 0, l.cz - l.hz }, c10 = { l.cx + l.hx, 0, l.cz - l.hz }, c11 = { l.cx + l.hx, 0, l.cz + l.hz }, c01 = { l.cx - l.hx, 0, l.cz + l.hz };
    wallQuad( b.shell, c00, c10, 0.0f, l.wallH, { 150, 112, 76, 255 }, { 0, 0, 1 } );
    wallQuad( b.shell, c11, c01, 0.0f, l.wallH, { 150, 112, 76, 255 }, { 0, 0, -1 } );
    for ( float sx : { -1.0f, 1.0f } )
        for ( int j = 0; j < N; ++j )
        {
            const float z0 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
            const float z1 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j + 1 ) / static_cast<float>( N );
            const float x = l.cx + sx * l.hx;
            quadOut( b.shell, { x, 0, z0 }, { x, 0, z1 }, { x, vy( z1 ) - 0.4f, z1 }, { x, vy( z0 ) - 0.4f, z0 }, { -sx, 0, 0 }, ( j % 2 ) ? Color{ 150, 112, 76, 255 } : Color{ 140, 102, 68, 255 } );
        }
    // Clerestory windows high on the long walls, tall windows in the ends (all lit: the hall's light).
    const Color glass = { 214, 224, 238, 255 };
    for ( float sz : { -1.0f, 1.0f } )
        for ( float x = l.cx - l.hx + 4.0f; x < l.cx + l.hx - 2.0f; x += 6.0f )
        {
            const float z = l.cz + sz * ( l.hz - 0.05f );
            quadOut( b.lamps, { x, l.wallH - 3.0f, z }, { x + 2.6f, l.wallH - 3.0f, z }, { x + 2.6f, l.wallH - 0.9f, z }, { x, l.wallH - 0.9f, z }, { 0, 0, -sz }, glass );
        }
    for ( float sx : { -1.0f, 1.0f } )
        for ( float u : { -0.45f, 0.0f, 0.45f } )
        {
            const float x = l.cx + sx * ( l.hx - 0.05f ), z = l.cz + u * l.hz;
            quadOut( b.lamps, { x, 4.0f, z - 2.6f }, { x, 4.0f, z + 2.6f }, { x, l.wallH + 3.0f, z + 2.6f }, { x, l.wallH + 3.0f, z - 2.6f }, { -sx, 0, 0 }, glass );
        }
    // Pendant lamps: a brass shade on a rod, a bright disc under it, in rows along the vault.
    const int perRow = std::max( 2, static_cast<int>( 2.0f * l.hx / bay ) );
    const int rowsZ = b.quality >= 2 ? 6 : b.quality == 1 ? 4 : 2;
    for ( int rz = 0; rz < rowsZ; ++rz )
    {
        const float u = ( static_cast<float>( rz ) + 0.5f ) / static_cast<float>( rowsZ ) * 2.0f - 1.0f;
        const float z = l.cz + u * l.hz * 0.8f;
        for ( int k = 0; k < perRow; ++k )
        {
            const float x = l.cx - l.hx + ( static_cast<float>( k ) + 0.5f ) * 2.0f * l.hx / static_cast<float>( perRow );
            const float yTop = vy( z ) - 0.9f, yLamp = std::max( l.standTop + 3.5f, yTop - 5.5f );
            b.shell.tube( { x, yTop, z }, { x, yLamp + 0.5f, z }, 0.03f, 4, { 70, 60, 40, 255 } );
            b.shell.frustum( { x, yLamp, z }, 0.55f, 1.0f, 0.15f, 8, { 150, 118, 60, 255 }, { 180, 140, 70, 255 } );
            b.lights.frustum( { x, yLamp - 0.06f, z }, 0.06f, 0.92f, 0.92f, 8, { 255, 244, 220, 255 }, { 255, 244, 220, 255 }, true );
            // The disc's face to the ice below (the frustum closes only its top: from below the light was open and,
            // with the back faces culled, dark).
            for ( int s = 0; s < 8; ++s )
            {
                const float a0 = 2.0f * Pi * static_cast<float>( s ) / 8.0f, a1 = 2.0f * Pi * static_cast<float>( s + 1 ) / 8.0f;
                const Vector3 c = { x, yLamp - 0.06f, z };
                b.lights.triangle( c, c + Vector3{ std::cos( a0 ) * 0.92f, 0.0f, std::sin( a0 ) * 0.92f },
                                   c + Vector3{ std::cos( a1 ) * 0.92f, 0.0f, std::sin( a1 ) * 0.92f }, { 255, 244, 220, 255 } );
            }
            ++b.lights_n;
        }
    }
}

/** @brief A modern arena: steel trusses with deck above, a grid of light panels under them, glass end walls. */
void shellModern( BuildS &b, const LayoutS &l, RinkKindE rk )
{
    const float bay = rk == RinkKindE::OVAL ? 10.0f : 7.0f;
    const int   trusses = std::max( 3, static_cast<int>( std::ceil( 2.0f * l.hx / bay ) ) + 1 );
    const float camber = l.roofH - l.wallH - 2.0f;
    const int   N = b.quality >= 2 ? 14 : b.quality == 1 ? 10 : 6;
    const Color chord = { 214, 218, 224, 255 }, diag = { 190, 196, 204, 255 }, deck = { 62, 68, 78, 255 };
    auto        yb = [&]( float z ) { const float u = ( z - l.cz ) / l.hz; return l.wallH + camber * ( 1.0f - u * u ); };
    const float depth = 2.0f;
    for ( int i = 0; i < trusses; ++i )
    {
        const float x = l.cx - l.hx + 2.0f * l.hx * static_cast<float>( i ) / static_cast<float>( trusses - 1 );
        for ( int j = 0; j < N; ++j )
        {
            const float z0 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
            const float z1 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j + 1 ) / static_cast<float>( N );
            beam( b.shell, { x, yb( z0 ), z0 }, { x, yb( z1 ), z1 }, 0.16f, 0.16f, chord );
            beam( b.shell, { x, yb( z0 ) + depth, z0 }, { x, yb( z1 ) + depth, z1 }, 0.16f, 0.16f, chord );
            if ( b.quality >= 1 )
            {
                if ( j % 2 == 0 ) beam( b.shell, { x, yb( z0 ), z0 }, { x, yb( z1 ) + depth, z1 }, 0.08f, 0.08f, diag );
                else
                    beam( b.shell, { x, yb( z0 ) + depth, z0 }, { x, yb( z1 ), z1 }, 0.08f, 0.08f, diag );
            }
        }
    }
    // The deck above the trusses (dark), seen between them; purlins along.
    for ( int j = 0; j < N; ++j )
    {
        const float z0 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j ) / static_cast<float>( N );
        const float z1 = l.cz - l.hz + 2.0f * l.hz * static_cast<float>( j + 1 ) / static_cast<float>( N );
        quadOut( b.shell, { l.cx - l.hx, yb( z0 ) + depth + 0.2f, z0 }, { l.cx + l.hx, yb( z0 ) + depth + 0.2f, z0 }, { l.cx + l.hx, yb( z1 ) + depth + 0.2f, z1 },
                 { l.cx - l.hx, yb( z1 ) + depth + 0.2f, z1 }, { 0, -1, 0 }, deck );
        if ( b.quality >= 1 && j % 2 == 0 )
            beam( b.shell, { l.cx - l.hx, yb( z0 ) + depth, z0 }, { l.cx + l.hx, yb( z0 ) + depth, z0 }, 0.12f, 0.12f, diag );
    }
    // Walls: a concrete base to the stands' top, above it a band of glass (lit) with mullions; the ends all glass.
    const Vector3 c00 = { l.cx - l.hx, 0, l.cz - l.hz }, c10 = { l.cx + l.hx, 0, l.cz - l.hz }, c11 = { l.cx + l.hx, 0, l.cz + l.hz }, c01 = { l.cx - l.hx, 0, l.cz + l.hz };
    const float   base = l.standTop + 1.5f;
    const Color   concrete = { 184, 186, 192, 255 }, glass = { 190, 208, 232, 255 }, mull = { 96, 102, 112, 255 };
    wallQuad( b.shell, c00, c10, 0.0f, base, concrete, { 0, 0, 1 } );
    wallQuad( b.shell, c11, c01, 0.0f, base, concrete, { 0, 0, -1 } );
    wallQuad( b.lamps, c00 + Vector3{ 0, 0, 0.05f }, c10 + Vector3{ 0, 0, 0.05f }, base, l.wallH + 1.0f, glass, { 0, 0, 1 } );
    wallQuad( b.lamps, c11 - Vector3{ 0, 0, 0.05f }, c01 - Vector3{ 0, 0, 0.05f }, base, l.wallH + 1.0f, glass, { 0, 0, -1 } );
    for ( float sx : { -1.0f, 1.0f } )
    {
        const float x = l.cx + sx * l.hx;
        quadOut( b.shell, { x, 0, l.cz - l.hz }, { x, 0, l.cz + l.hz }, { x, 4.0f, l.cz + l.hz }, { x, 4.0f, l.cz - l.hz }, { -sx, 0, 0 }, concrete );
        quadOut( b.lamps, { x - sx * 0.05f, 4.0f, l.cz - l.hz }, { x - sx * 0.05f, 4.0f, l.cz + l.hz }, { x - sx * 0.05f, yb( l.cz + l.hz ) + depth + 0.2f, l.cz + l.hz },
                 { x - sx * 0.05f, yb( l.cz - l.hz ) + depth + 0.2f, l.cz - l.hz }, { -sx, 0, 0 }, glass );
        if ( b.quality >= 1 )
            for ( float z = l.cz - l.hz + 5.0f; z < l.cz + l.hz - 2.0f; z += 8.0f )
                b.shell.box( { x - sx * 0.12f, ( 4.0f + yb( z ) + depth ) * 0.5f, z }, { 0.1f, 0, 0 }, { 0, ( yb( z ) + depth - 4.0f ) * 0.5f, 0 }, { 0, 0, 0.12f }, mull );
    }
    if ( b.quality >= 1 )
        for ( float sz : { -1.0f, 1.0f } )
            for ( float x = l.cx - l.hx + 5.0f; x < l.cx + l.hx - 2.0f; x += 10.0f )
                b.shell.box( { x, ( base + l.wallH + 1.0f ) * 0.5f, l.cz + sz * ( l.hz - 0.12f ) }, { 0.12f, 0, 0 }, { 0, ( l.wallH + 1.0f - base ) * 0.5f, 0 }, { 0, 0, 0.1f }, mull );
    // The grid of light panels: rows along the hall, bright and even, hanging under the lower chords.
    const int rowsZ = std::max( 2, static_cast<int>( 2.0f * l.hz / ( b.quality >= 2 ? 7.0f : b.quality == 1 ? 10.0f : 16.0f ) ) );
    const int perRow = std::max( 3, static_cast<int>( 2.0f * l.hx / ( b.quality >= 2 ? 8.0f : 12.0f ) ) );
    for ( int rz = 0; rz < rowsZ; ++rz )
    {
        const float z = l.cz - l.hz + ( static_cast<float>( rz ) + 0.5f ) * 2.0f * l.hz / static_cast<float>( rowsZ );
        for ( int k = 0; k < perRow; ++k )
        {
            const float x = l.cx - l.hx + ( static_cast<float>( k ) + 0.5f ) * 2.0f * l.hx / static_cast<float>( perRow );
            const float y = yb( z ) - 0.7f;
            b.shell.box( { x, y + 0.5f, z }, { 3.1f, 0, 0 }, { 0.0f, 0.1f, 0 }, { 0, 0, 0.9f }, { 120, 126, 136, 255 } );
            b.lights.box( { x, y, z }, { 3.0f, 0, 0 }, { 0.0f, 0.06f, 0 }, { 0, 0, 0.8f }, { 255, 255, 250, 255 } );
            ++b.lights_n;
        }
    }
}

/** @brief A small club hall: a flat ceiling on beams, strip lights, corrugated walls with ribbon windows. */
void shellClub( BuildS &b, const LayoutS &l )
{
    const float y = l.wallH;
    const Color beamCol = { 120, 128, 140, 255 }, ceil1 = { 232, 234, 238, 255 }, ceil2 = { 216, 220, 226, 255 };
    const int   bays = std::max( 3, static_cast<int>( 2.0f * l.hx / 6.0f ) );
    for ( int i = 0; i <= bays; ++i )
    {
        const float x = l.cx - l.hx + 2.0f * l.hx * static_cast<float>( i ) / static_cast<float>( bays );
        beam( b.shell, { x, y - 0.3f, l.cz - l.hz }, { x, y - 0.3f, l.cz + l.hz }, 0.3f, 0.12f, beamCol );
    }
    for ( int i = 0; i < bays; ++i )
    {
        const float x0 = l.cx - l.hx + 2.0f * l.hx * static_cast<float>( i ) / static_cast<float>( bays );
        const float x1 = l.cx - l.hx + 2.0f * l.hx * static_cast<float>( i + 1 ) / static_cast<float>( bays );
        quadOut( b.shell, { x0, y + 0.1f, l.cz - l.hz }, { x1, y + 0.1f, l.cz - l.hz }, { x1, y + 0.1f, l.cz + l.hz }, { x0, y + 0.1f, l.cz + l.hz }, { 0, -1, 0 }, i % 2 ? ceil1 : ceil2 );
    }
    if ( b.quality >= 1 )
        for ( float u : { -0.66f, -0.22f, 0.22f, 0.66f } )
            beam( b.shell, { l.cx - l.hx, y - 0.1f, l.cz + u * l.hz }, { l.cx + l.hx, y - 0.1f, l.cz + u * l.hz }, 0.1f, 0.1f, beamCol );
    // Walls: corrugated, two-tone, with a lit ribbon of windows.
    const Vector3 c00 = { l.cx - l.hx, 0, l.cz - l.hz }, c10 = { l.cx + l.hx, 0, l.cz - l.hz }, c11 = { l.cx + l.hx, 0, l.cz + l.hz }, c01 = { l.cx - l.hx, 0, l.cz + l.hz };
    const Color   lowC = { 96, 126, 162, 255 }, upC = { 226, 228, 232, 255 }, glass = { 206, 218, 234, 255 };
    for ( int side = 0; side < 4; ++side )
    {
        const Vector3 a = side == 0 ? c00 : side == 1 ? c10 : side == 2 ? c11 : c01;
        const Vector3 c = side == 0 ? c10 : side == 1 ? c11 : side == 2 ? c01 : c00;
        const Vector3 hint = side == 0 ? Vector3{ 0, 0, 1 } : side == 1 ? Vector3{ -1, 0, 0 } : side == 2 ? Vector3{ 0, 0, -1 } : Vector3{ 1, 0, 0 };
        wallQuad( b.shell, a, c, 0.0f, 3.2f, lowC, hint );
        wallQuad( b.shell, a, c, 3.2f, y, upC, hint );
        const Vector3 d = c - a;
        const float   len = Vector3Length( d );
        const Vector3 t = d / len;
        for ( float s = 4.0f; s < len - 4.0f; s += 7.0f )
            quadOut( b.lamps, a + t * s + hint * 0.05f + Vector3{ 0, 3.5f, 0 }, a + t * ( s + 4.0f ) + hint * 0.05f + Vector3{ 0, 3.5f, 0 },
                     a + t * ( s + 4.0f ) + hint * 0.05f + Vector3{ 0, 5.2f, 0 }, a + t * s + hint * 0.05f + Vector3{ 0, 5.2f, 0 }, hint, glass );
    }
    // Strip lights: rows of long fluorescent tubes on the ceiling.
    const int rows = b.quality >= 2 ? 4 : 3;
    for ( int rz = 0; rz < rows; ++rz )
    {
        const float z = l.cz - l.hz + ( static_cast<float>( rz ) + 0.5f ) * 2.0f * l.hz / static_cast<float>( rows );
        for ( float x = l.cx - l.hx + 3.0f; x < l.cx + l.hx - 2.0f; x += 5.0f )
        {
            b.lights.box( { x, y - 0.05f, z }, { 1.7f, 0, 0 }, { 0, 0.05f, 0 }, { 0, 0, 0.14f }, { 255, 255, 248, 255 } );
            b.shell.box( { x, y + 0.02f, z }, { 1.8f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.22f }, { 110, 114, 122, 255 } );
            ++b.lights_n;
        }
    }
}

/** @brief The big banners over the stands: on the walls, facing the rink. */
void hallBanners( BuildS &b, const LayoutS &l, float y )
{
    if ( bannerAtlas().id == 0 ) return;
    const float bw = 12.0f, bh = bw / 8.0f;
    for ( float sz : { -1.0f, 1.0f } )
    {
        if ( sz < 0.0f && !l.bothSides ) continue;
        const int count = std::max( 1, static_cast<int>( l.hx * 2.0f / ( bw + 6.0f ) ) );
        for ( int k = 0; k < count; ++k )
        {
            const float x = l.cx - l.hx + ( static_cast<float>( k ) + 0.5f ) * 2.0f * l.hx / static_cast<float>( count );
            // Facing the rink: the viewer inside looks toward the wall, along +sz.
            bannerQuad( b, b.nextBanner(), { x, y, l.cz + sz * ( l.hz - 0.2f ) }, Vector3CrossProduct( { 0, 0, sz }, { 0, 1, 0 } ), bw, bh );
        }
    }
    if ( l.endStands )
        for ( float sx : { -1.0f, 1.0f } )
            bannerQuad( b, b.nextBanner(), { l.cx + sx * ( l.hx - 0.2f ), y, l.cz }, Vector3CrossProduct( { sx, 0, 0 }, { 0, 1, 0 } ), bw, bh );
}

/** @brief The video cube (modern), the box scoreboard (old) or the wall scoreboard (club) and its fittings. */
void scoreboard( BuildS &b, const LayoutS &l, HallKindE kind )
{
    const Vector3 up = { 0, 1, 0 };
    if ( kind == HallKindE::MODERN_STEEL )
    {
        // A cube of four screens on a steel frame, hung on four cables.
        const float w = 7.2f, h = 4.4f, y = l.roofH - 8.0f - h * 0.5f;
        const Vector3 c = { l.cx, y, l.cz };
        b.shell.box( c, { w * 0.5f - 0.05f, 0, 0 }, { 0, h * 0.5f - 0.05f, 0 }, { 0, 0, w * 0.5f - 0.05f }, { 24, 28, 36, 255 } );
        b.shell.box( c - up * ( h * 0.5f + 0.15f ), { w * 0.5f, 0, 0 }, { 0, 0.15f, 0 }, { 0, 0, w * 0.5f }, { 80, 86, 96, 255 } );
        b.shell.box( c + up * ( h * 0.5f + 0.15f ), { w * 0.5f, 0, 0 }, { 0, 0.15f, 0 }, { 0, 0, w * 0.5f }, { 80, 86, 96, 255 } );
        for ( float sx : { -1.0f, 1.0f } )
            for ( float sz : { -1.0f, 1.0f } )
                b.shell.tube( c + Vector3{ sx * w * 0.45f, h * 0.5f, sz * w * 0.45f }, { l.cx + sx * 3.0f, l.roofH - 0.4f, l.cz + sz * 3.0f }, 0.04f, 4, { 70, 72, 78, 255 } );
        // Each face's right as the viewer outside sees it (the up vector crossed with the outward normal).
        screenFace( b, c + Vector3{ 0, 0, w * 0.5f + 0.02f }, { 1, 0, 0 }, w - 0.3f, h - 0.3f );
        screenFace( b, c + Vector3{ 0, 0, -w * 0.5f - 0.02f }, { -1, 0, 0 }, w - 0.3f, h - 0.3f );
        screenFace( b, c + Vector3{ w * 0.5f + 0.02f, 0, 0 }, { 0, 0, -1 }, w - 0.3f, h - 0.3f );
        screenFace( b, c + Vector3{ -w * 0.5f - 0.02f, 0, 0 }, { 0, 0, 1 }, w - 0.3f, h - 0.3f );
    }
    else if ( kind == HallKindE::OLD_WOOD )
    {
        // A box scoreboard on a timber frame over the rink's end, two faces, hung from the vault.
        const float w = 6.0f, h = 3.4f, y = l.roofH - 9.0f - h * 0.5f;
        const Vector3 c = { l.cx, y, l.cz };
        b.shell.box( c, { 0.45f, 0, 0 }, { 0, h * 0.5f, 0 }, { 0, 0, w * 0.5f + 0.15f }, { 96, 68, 44, 255 } );
        b.shell.box( c, { 0.5f, 0, 0 }, { 0, h * 0.5f + 0.15f, 0 }, { 0, 0, w * 0.5f }, { 120, 86, 56, 255 } );
        for ( float sz : { -1.0f, 1.0f } ) b.shell.tube( c + Vector3{ 0, h * 0.5f, sz * w * 0.42f }, { l.cx, l.roofH - 1.2f, l.cz + sz * w * 0.42f }, 0.05f, 4, { 70, 60, 40, 255 } );
        screenFace( b, c + Vector3{ 0.52f, 0, 0 }, { 0, 0, -1 }, w - 0.3f, h - 0.3f );
        screenFace( b, c + Vector3{ -0.52f, 0, 0 }, { 0, 0, 1 }, w - 0.3f, h - 0.3f );
    }
    else
    {
        // A board on the end wall above the stand-less end.
        const float w = 5.0f, h = 2.8f;
        const Vector3 c = { l.cx - l.hx + 0.35f, l.wallH - 2.0f, l.cz };
        b.shell.box( c, { 0.3f, 0, 0 }, { 0, h * 0.5f + 0.1f, 0 }, { 0, 0, w * 0.5f + 0.1f }, { 40, 44, 52, 255 } );
        screenFace( b, c + Vector3{ 0.33f, 0, 0 }, { 0, 0, -1 }, w, h );
    }
}

/** @brief The text of the video cube: the venue's name, a time, a line (drawn once, the sport may draw over it). */
void drawCubePicture( RenderTexture2D &rt, const std::string &name )
{
    int                  bytes = 0;
    const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &bytes );
    Font                 font = GetFontDefault();
    bool                 own = false;
    if ( data && bytes > 0 )
    {
        std::vector<int> cps;
        for ( int c = 32; c < 256; ++c ) cps.push_back( c );
        int  n = 0;
        int *more = LoadCodepoints( name.c_str(), &n );
        for ( int i = 0; i < n; ++i )
            if ( more[i] >= 256 ) cps.push_back( more[i] );
        UnloadCodepoints( more );
        font = LoadFontFromMemory( ".ttf", data, bytes, 96, cps.data(), static_cast<int>( cps.size() ) );
        SetTextureFilter( font.texture, TEXTURE_FILTER_BILINEAR );
        own = true;
    }
    BeginTextureMode( rt );
    ClearBackground( { 10, 22, 56, 255 } );
    DrawRectangleGradientV( 0, 0, rt.texture.width, rt.texture.height, { 16, 40, 100, 255 }, { 6, 12, 36, 255 } );
    auto centred = [&]( const std::string &t, float y, float size, Color col )
    {
        Vector2 m = MeasureTextEx( font, t.c_str(), size, size * 0.04f );
        const float w = static_cast<float>( rt.texture.width );
        if ( m.x > w * 0.92f )
        {
            size *= w * 0.92f / m.x;
            m = MeasureTextEx( font, t.c_str(), size, size * 0.04f );
        }
        DrawTextEx( font, t.c_str(), { ( w - m.x ) * 0.5f, y - m.y * 0.5f }, size, size * 0.04f, col );
    };
    centred( name, 54.0f, 70.0f, { 246, 248, 252, 255 } );
    DrawRectangle( 40, 104, rt.texture.width - 80, 4, { 214, 170, 60, 255 } );
    centred( "0:37.62", 196.0f, 128.0f, { 255, 214, 90, 255 } );
    centred( "WELTCUP  \xC2\xB7  WORLD CUP", 288.0f, 34.0f, { 170, 200, 240, 255 } );
    EndTextureMode();
    SetTextureFilter( rt.texture, TEXTURE_FILTER_BILINEAR );
    if ( own ) UnloadFont( font );
}

// ----------------------------------------------------------------------------------------------- the open-air rink

/** @brief A mound ring of snow round the ice (the lake's banks). */
void snowBank( BuildS &b, const RoundRectS &rr, Color snow )
{
    const float per = rr.perimeter();
    const int   n = static_cast<int>( per / 1.6f );
    const float dd[4] = { 0.0f, 1.3f, 2.6f, 4.2f };
    const float yy[4] = { 0.14f, 0.85f, 0.7f, 0.0f };
    auto        noise = [&]( float s ) { return 0.8f + 0.5f * valueNoise( s * 0.11f, 3.7f ) + 0.25f * valueNoise( s * 0.4f, 1.3f ); };
    for ( int i = 0; i < n; ++i )
    {
        const float s0 = per * static_cast<float>( i ) / static_cast<float>( n ), s1 = per * static_cast<float>( i + 1 ) / static_cast<float>( n );
        for ( int k = 0; k < 3; ++k )
        {
            const Vector3 a0 = rr.point( s0, dd[k] ) + Vector3{ 0, yy[k] * noise( s0 ), 0 }, a1 = rr.point( s0, dd[k + 1] ) + Vector3{ 0, yy[k + 1] * noise( s0 ), 0 };
            const Vector3 b0 = rr.point( s1, dd[k] ) + Vector3{ 0, yy[k] * noise( s1 ), 0 }, b1 = rr.point( s1, dd[k + 1] ) + Vector3{ 0, yy[k + 1] * noise( s1 ), 0 };
            const Color   col = mixColor( snow, { 226, 234, 246, 255 }, k == 2 ? 0.3f : 0.0f );
            auto t3 = [&]( Vector3 p, Vector3 q, Vector3 r )
            {
                Vector3 nn = Vector3CrossProduct( q - p, r - p );
                if ( Vector3Length( nn ) < 1e-6f ) return;
                if ( nn.y < 0.0f )
                {
                    std::swap( q, r );
                    nn = nn * -1.0f;
                }
                nn = Vector3Normalize( nn );
                for ( Vector3 v : { p, q, r } ) b.floor.vertex( v, nn, col );
            };
            t3( a0, a1, b1 );
            t3( a0, b1, b0 );
        }
    }
}

}   // namespace

float IceHall::groundAt( float x, float z ) const
{
    if ( indoor() ) return 0.0f;
    const float d = std::hypot( ( x - m_spec.m_rink.m_centre.x ) / m_lakeX, ( z - m_spec.m_rink.m_centre.y ) / m_lakeZ );
    if ( d <= 1.0f ) return 0.0f;
    const float t = d - 1.0f;
    const float s = static_cast<float>( m_shoreSeed % 811u );
    const float n = fbm( x * 0.004f + s, z * 0.004f );
    float       h = m_relief * ( std::pow( t, 1.3f ) * 75.0f + n * 45.0f * smooth01( t * 1.5f ) );
    h += 1.4f * smooth01( t * 8.0f ) * ( 1.0f - smooth01( t * 2.0f ) );
    return std::min( h, m_relief * 260.0f );
}

void IceHall::build( const HallSpecS &specIn )
{
    unload();
    m_spec = specIn;
    HallSpecS &sp = m_spec;
    sp.m_quality = std::clamp( sp.m_quality, 0, 2 );
    BuildS b( sp.m_seed );
    b.quality = sp.m_quality;
    b.night = sp.m_night;
    RoundRectS rr;
    rr.m_ctr = sp.m_rink.m_centre;
    rr.m_hx = sp.m_rink.m_halfX;
    rr.m_hz = sp.m_rink.m_halfZ;
    rr.m_c = std::min( sp.m_rink.m_corner, std::min( rr.m_hx, rr.m_hz ) );
    const bool  open = sp.m_kind == HallKindE::OPEN_AIR;
    const float gap = 2.4f;
    // The stands' plan: rows by the kind and the rink's size.
    LayoutS    l;
    const float scale = std::min( 1.0f, ( rr.m_hz + 8.0f ) / 46.0f );
    const int   baseLong = sp.m_kind == HallKindE::OLD_WOOD ? 10 : sp.m_kind == HallKindE::MODERN_STEEL ? 14 : sp.m_kind == HallKindE::CLUB ? 5 : 6;
    const int   baseEnd = sp.m_kind == HallKindE::OLD_WOOD ? 6 : sp.m_kind == HallKindE::MODERN_STEEL ? 9 : sp.m_kind == HallKindE::CLUB ? 0 : 3;
    l.rowsLong = std::max( 3, static_cast<int>( std::lround( baseLong * scale ) ) );
    l.rowsEnd = baseEnd == 0 ? 0 : std::max( 2, static_cast<int>( std::lround( baseEnd * scale ) ) );
    l.endStands = l.rowsEnd > 0 && ( rr.m_hz > 5.0f );
    l.bothSides = sp.m_kind != HallKindE::CLUB && sp.m_kind != HallKindE::OPEN_AIR;
    l.cx = rr.m_ctr.x;
    l.cz = rr.m_ctr.y;
    const float depthLong = static_cast<float>( l.rowsLong ) * 0.85f + 4.0f;
    const float depthEnd = l.endStands ? static_cast<float>( l.rowsEnd ) * 0.85f + 4.0f : 5.0f;
    l.hz = rr.m_hz + gap + std::max( depthLong, 5.0f );
    l.hx = rr.m_hx + gap + depthEnd;
    l.standTop = 0.6f + 0.45f * static_cast<float>( l.rowsLong );
    switch ( sp.m_kind )
    {
    case HallKindE::OLD_WOOD:
        l.wallH = std::max( 9.0f, l.standTop + 4.5f );
        l.roofH = l.wallH + 0.22f * l.hz + 2.0f;
        break;
    case HallKindE::MODERN_STEEL:
        l.wallH = std::max( 14.0f, l.standTop + 7.0f );
        l.roofH = l.wallH + 0.06f * l.hz + 4.0f;
        break;
    case HallKindE::CLUB:
        l.wallH = std::max( 7.5f, l.standTop + 3.5f );
        l.roofH = l.wallH + 0.5f;
        break;
    default: break;
    }
    // How full: the kind's own, thinned to the crowd's budget (the stands are long).
    const float kindFill = sp.m_kind == HallKindE::MODERN_STEEL ? 0.82f : sp.m_kind == HallKindE::OLD_WOOD ? 0.72f : sp.m_kind == HallKindE::CLUB ? 0.5f : 0.55f;
    b.fill = sp.m_fill >= 0.0f ? sp.m_fill : kindFill;
    {
        const float longLen = 2.0f * ( rr.m_hx - rr.m_c * 0.35f ), endLen = 2.0f * rr.m_hz * 0.8f;
        const int   seats = standSeats( longLen, l.rowsLong ) * ( l.bothSides ? 2 : 1 ) + ( l.endStands ? 2 * standSeats( endLen, l.rowsEnd ) : 0 );
        const int   budget = sp.m_quality == 2 ? 2200 : sp.m_quality == 1 ? 1300 : 600;
        if ( seats > 0 ) b.fill = std::min( b.fill, static_cast<float>( budget ) / static_cast<float>( seats ) );
    }
    m_lakeX = rr.m_hx + 85.0f;
    m_lakeZ = rr.m_hz + 85.0f;
    m_shoreSeed = sp.m_seed * 7919u + 13u;

    const StandE standStyle = sp.m_kind == HallKindE::OLD_WOOD ? StandE::TIMBER : sp.m_kind == HallKindE::MODERN_STEEL ? StandE::SEATS : StandE::SCAFFOLD;
    // The ice and its boards.
    if ( sp.m_iceMesh ) buildIce( b, rr );
    if ( sp.m_boards ) buildBoards( b, rr, sp.m_rinkKind, open );
    // The stands.
    {
        const float longLen = 2.0f * ( rr.m_hx - rr.m_c * 0.35f ), endLen = 2.0f * rr.m_hz * 0.8f;
        for ( float sz : { 1.0f, -1.0f } )
        {
            if ( sz < 0.0f && !l.bothSides ) continue;
            buildStand( b, { l.cx, 0.0f, l.cz + sz * ( rr.m_hz + gap ) }, { 1, 0, 0 }, { 0, 0, sz }, longLen, l.rowsLong, standStyle );
        }
        if ( l.endStands )
            for ( float sx : { 1.0f, -1.0f } )
            {
                if ( open && sx < 0.0f ) continue;
                buildStand( b, { l.cx + sx * ( rr.m_hx + gap ), 0.0f, l.cz }, { 0, 0, 1 }, { sx, 0, 0 }, endLen, l.rowsEnd, standStyle );
            }
    }

    if ( !open )
    {
        // The shell of the kind, the banners over the stands, the scoreboard.
        switch ( sp.m_kind )
        {
        case HallKindE::OLD_WOOD: shellOldWood( b, l, sp.m_rinkKind ); break;
        case HallKindE::MODERN_STEEL: shellModern( b, l, sp.m_rinkKind ); break;
        default: shellClub( b, l ); break;
        }
        hallBanners( b, l, l.standTop + 2.4f );
        scoreboard( b, l, sp.m_kind );
        // The floor: concrete round the ice, under the stands.
        const Color concrete = sp.m_kind == HallKindE::OLD_WOOD ? Color{ 128, 120, 108, 255 } : Color{ 150, 152, 158, 255 };
        quadOut( b.floor, { l.cx - l.hx, -0.03f, l.cz - l.hz }, { l.cx + l.hx, -0.03f, l.cz - l.hz }, { l.cx + l.hx, -0.03f, l.cz + l.hz }, { l.cx - l.hx, -0.03f, l.cz + l.hz }, { 0, 1, 0 }, concrete );
        m_zone = { l.cx - l.hx, l.cx + l.hx, l.hz, 40.0f };
        m_stats.m_halfX = l.hx;
        m_stats.m_halfZ = l.hz;
        m_stats.m_height = l.roofH;
        m_panoramaY = 0.0f;
    }
    else
    {
        // The lake: banks, the shore, string lights, floods, a marquee, huts, braziers; the resort's village.
        const ResortS *res = nullptr;
        if ( sp.m_resort >= 0 ) res = &resort( sp.m_resort );
        else
        {
            std::vector<int> pool;
            for ( RegionE g : { RegionE::NORDIC_FOREST, RegionE::LAPLAND, RegionE::VALLEY_TOWN, RegionE::PRE_ALPS, RegionE::FJORD } )
                for ( int i : resortsOfRegion( g ) ) pool.push_back( i );
            res = &resort( pool[sp.m_seed % pool.size()] );
        }
        sp.m_resort = resortIndex( res->m_key );
        m_relief = res->m_relief;
        const Color snow = res->m_snow;
        snowBank( b, rr, snow );
        // The lake's plain and the shore: a grid like the valleys'.
        {
            const float step = 20.0f, extent = 900.0f;
            const int   n = static_cast<int>( 2.0f * extent / step ) + 1;
            std::vector<float> grid( static_cast<size_t>( n ) * n );
            for ( int k = 0; k < n; ++k )
                for ( int i = 0; i < n; ++i ) grid[static_cast<size_t>( k ) * n + i] = groundAt( -extent + static_cast<float>( i ) * step, -extent + static_cast<float>( k ) * step );
            m_panoramaY = panoramaGround( { 0.0f, 4.0f, 0.0f }, extent - 20.0f, [&]( float x, float z ) { return std::fabs( x ) < extent && std::fabs( z ) < extent ? groundAt( x, z ) : -1e6f; } );
            auto g = [&]( int i, int k ) { return grid[static_cast<size_t>( std::clamp( k, 0, n - 1 ) ) * n + std::clamp( i, 0, n - 1 )]; };
            for ( int k = 0; k + 1 < n; ++k )
                for ( int i = 0; i + 1 < n; ++i )
                {
                    const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
                    Vector3   p[4], nn[4];
                    for ( int q = 0; q < 4; ++q )
                    {
                        p[q] = { -extent + static_cast<float>( ci[q] ) * step, g( ci[q], ck[q] ) - 0.06f, -extent + static_cast<float>( ck[q] ) * step };
                        const float dx = ( g( ci[q] + 1, ck[q] ) - g( ci[q] - 1, ck[q] ) ) / ( 2.0f * step );
                        const float dz = ( g( ci[q], ck[q] + 1 ) - g( ci[q], ck[q] - 1 ) ) / ( 2.0f * step );
                        nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
                    }
                    const int order[6] = { 0, 2, 1, 0, 3, 2 };
                    for ( int o : order )
                    {
                        const float rock = smooth01( ( 0.76f - nn[o].y ) / 0.2f );
                        const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.45f ) * 5.0f ) * smooth01( p[o].y / 12.0f ) * res->m_treeDensity;
                        const Color col = mixColor( snow, { 58, 72, 66, 255 }, woods * 0.6f );
                        b.ground.vertex( p[o], nn[o], mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
                    }
                }
        }
        // The packed snow round the ice: trodden walkways.
        {
            const float per = rr.perimeter();
            const int   n = static_cast<int>( per / 2.0f );
            for ( int i = 0; i < n; ++i )
            {
                const float s0 = per * static_cast<float>( i ) / static_cast<float>( n ), s1 = per * static_cast<float>( i + 1 ) / static_cast<float>( n );
                const Vector3 a0 = rr.point( s0, 4.2f ), a1 = rr.point( s0, 12.0f ), b0 = rr.point( s1, 4.2f ), b1 = rr.point( s1, 12.0f );
                const Color   trod = mixColor( snow, { 206, 214, 228, 255 }, 0.55f );
                // Wound to face up (the outline runs counter-clockwise, so the outer edge is on the left of the way).
                for ( Vector3 v : { a0 + Vector3{ 0, 0.01f, 0 }, b1 + Vector3{ 0, 0.01f, 0 }, a1 + Vector3{ 0, 0.01f, 0 }, a0 + Vector3{ 0, 0.01f, 0 }, b0 + Vector3{ 0, 0.01f, 0 }, b1 + Vector3{ 0, 0.01f, 0 } } )
                    b.floor.vertex( v, { 0, 1, 0 }, trod );
            }
        }
        const Color  warm = b.night ? res->m_lamp : Color{ 168, 170, 176, 255 };
        const float  per = rr.perimeter();
        // String lights: poles round the rink at 6 m out, a wire between them hung with bulbs.
        {
            const int   poles = std::max( 8, static_cast<int>( per / 14.0f ) );
            const float ph = 4.6f;
            Vector3     firstTop{}, prevTop{};
            for ( int i = 0; i <= poles; ++i )
            {
                const float   s = per * static_cast<float>( i % poles ) / static_cast<float>( poles );
                Vector3       nrm{};
                const Vector3 base = rr.point( s, 6.0f, &nrm );
                const Vector3 top = base + Vector3{ 0, ph, 0 };
                if ( i < poles )
                {
                    b.props.tube( base, top, 0.07f, 5, { 96, 70, 46, 255 } );
                    b.props.tube( top - nrm * 0.0f, top + Vector3{ 0, 0.12f, 0 }, 0.09f, 5, { 80, 58, 40, 255 } );
                }
                if ( i == 0 ) firstTop = top;
                if ( i > 0 )
                {
                    const Vector3 endTop = i == poles ? firstTop : top;
                    const int     bulbs = b.quality >= 2 ? 8 : b.quality == 1 ? 5 : 3;
                    Vector3       prev = prevTop;
                    for ( int k = 1; k <= bulbs; ++k )
                    {
                        const float u = static_cast<float>( k ) / static_cast<float>( bulbs );
                        Vector3     p = Vector3Lerp( prevTop, endTop, u );
                        p.y -= 0.9f * 4.0f * u * ( 1.0f - u );
                        if ( b.quality >= 1 ) b.props.tube( prev, p, 0.012f, 3, { 30, 30, 34, 255 } );
                        prev = p;
                        if ( k < bulbs )
                        {
                            b.lamps.box( p - Vector3{ 0, 0.14f, 0 }, { 0.1f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 0.1f }, warm );
                            ++b.lights_n;
                        }
                    }
                }
                prevTop = top;
            }
        }
        // Floodlight masts at the corners and the middle of the long sides.
        {
            const float pts[6][2] = { { 0.0f, 1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f }, { 0.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, -1.0f } };
            for ( const auto &q : pts )
            {
                const Vector3 base = { rr.m_ctr.x + q[0] * ( rr.m_hx * 0.8f ), 0.0f, rr.m_ctr.y + q[1] * ( rr.m_hz + 12.0f ) };
                const Vector3 aim = { rr.m_ctr.x + q[0] * rr.m_hx * 0.5f, 0.0f, rr.m_ctr.y };
                const Vector3 to = Vector3Normalize( Vector3{ aim.x - base.x, 0.0f, aim.z - base.z } );
                const Vector3 side = { -to.z, 0.0f, to.x };
                b.props.tube( base, base + Vector3{ 0, 15.0f, 0 }, 0.18f, 6, { 100, 104, 112, 255 } );
                const Vector3 head = base + Vector3{ 0, 15.4f, 0 } + to * 0.4f;
                b.props.box( head, side * 1.6f, { 0, 0.8f, 0 }, to * 0.22f, { 70, 72, 80, 255 } );
                b.lamps.box( head + to * 0.24f, side * 1.5f, { 0, 0.7f, 0 }, to * 0.02f, b.night ? Color{ 255, 246, 226, 255 } : Color{ 190, 194, 200, 255 } );
                ++b.lights_n;
            }
        }
        // Braziers round the rink: an iron bowl on legs with a glow of embers.
        for ( int i = 0; i < std::max( 6, static_cast<int>( per / 24.0f ) ); ++i )
        {
            const float   s = ( static_cast<float>( i ) + 0.5f ) * per / static_cast<float>( std::max( 6, static_cast<int>( per / 24.0f ) ) );
            const Vector3 p = rr.point( s, 8.0f );
            b.props.tube( p, p + Vector3{ 0, 0.8f, 0 }, 0.05f, 4, { 40, 40, 44, 255 } );
            b.props.frustum( p + Vector3{ 0, 0.8f, 0 }, 0.4f, 0.22f, 0.4f, 8, { 50, 50, 54, 255 }, { 60, 60, 64, 255 } );
            b.lamps.box( p + Vector3{ 0, 1.2f, 0 }, { 0.3f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.3f }, b.night ? Color{ 255, 150, 50, 255 } : Color{ 90, 60, 50, 255 } );
        }
        // Huts and a marquee on the far (-z) side: timber huts with a lit hatch, a tent with striped canvas.
        for ( int k = 0; k < 3; ++k )
        {
            const float x = rr.m_ctr.x - rr.m_hx * 0.55f + static_cast<float>( k ) * 7.0f, z = rr.m_ctr.y - rr.m_hz - 17.0f;
            b.props.box( { x, 1.4f, z }, { 2.2f, 0, 0 }, { 0, 1.4f, 0 }, { 0, 0, 1.8f }, { 138, 98, 62, 255 } );
            quadOut( b.props, { x - 2.7f, 2.8f, z - 2.2f }, { x + 2.7f, 2.8f, z - 2.2f }, { x + 2.7f, 3.5f, z }, { x - 2.7f, 3.5f, z }, { 0, 1, -1 }, mixColor( { 78, 66, 60, 255 }, snow, 0.8f ) );
            quadOut( b.props, { x - 2.7f, 3.5f, z }, { x + 2.7f, 3.5f, z }, { x + 2.7f, 2.8f, z + 2.2f }, { x - 2.7f, 2.8f, z + 2.2f }, { 0, 1, 1 }, mixColor( { 78, 66, 60, 255 }, snow, 0.8f ) );
            // The gables under the roof's ends (open, the roof was seen from below through them) and the roof's underside.
            for ( float sx : { -1.0f, 1.0f } )
            {
                const float xe = x + sx * 2.2f;
                quadOut( b.props, { xe, 2.75f, z - 1.8f }, { xe, 2.75f, z + 1.8f }, { xe, 3.42f, z }, { xe, 3.42f, z }, { sx, 0, 0 }, { 128, 90, 56, 255 } );
            }
            quadOut( b.props, { x - 2.7f, 2.78f, z - 2.2f }, { x + 2.7f, 2.78f, z - 2.2f }, { x + 2.7f, 3.48f, z }, { x - 2.7f, 3.48f, z }, { 0, -1, 1 }, { 70, 54, 40, 255 } );
            quadOut( b.props, { x - 2.7f, 3.48f, z }, { x + 2.7f, 3.48f, z }, { x + 2.7f, 2.78f, z + 2.2f }, { x - 2.7f, 2.78f, z + 2.2f }, { 0, -1, -1 }, { 70, 54, 40, 255 } );
            quadOut( b.lamps, { x - 1.2f, 1.3f, z + 1.84f }, { x + 1.2f, 1.3f, z + 1.84f }, { x + 1.2f, 2.3f, z + 1.84f }, { x - 1.2f, 2.3f, z + 1.84f }, { 0, 0, 1 }, b.night ? res->m_lamp : Color{ 64, 70, 84, 255 } );
        }
        {
            const float x = rr.m_ctr.x + rr.m_hx * 0.3f, z = rr.m_ctr.y - rr.m_hz - 20.0f;
            for ( int k = 0; k < 8; ++k )
            {
                const float a0 = static_cast<float>( k ) * 0.25f * Pi, a1 = a0 + 0.25f * Pi;
                const Vector3 apex = { x, 7.4f, z };
                const Vector3 p0 = { x + std::cos( a0 ) * 7.0f, 3.2f, z + std::sin( a0 ) * 7.0f }, p1 = { x + std::cos( a1 ) * 7.0f, 3.2f, z + std::sin( a1 ) * 7.0f };
                b.props.triangle( p0, apex, p1, k % 2 ? Color{ 244, 244, 248, 255 } : Color{ 196, 40, 44, 255 } );
                b.props.tube( p0 - Vector3{ 0, 3.2f, 0 }, p0, 0.07f, 5, { 150, 154, 160, 255 } );
                // The walls between the poles, lit from inside at night.
                quadOut( b.lamps, p0 + Vector3{ 0, -3.2f, 0 }, p1 + Vector3{ 0, -3.2f, 0 }, p1, p0, { std::cos( a0 + 0.125f * Pi ), 0, std::sin( a0 + 0.125f * Pi ) }, b.night ? Color{ 255, 226, 170, 255 } : Color{ 232, 232, 238, 255 } );
            }
        }
        // The scoreboard: two poles at the far end facing the ice.
        {
            const float x = rr.m_ctr.x - rr.m_hx - 9.0f, z = rr.m_ctr.y;
            for ( float sz : { -1.0f, 1.0f } ) b.props.tube( { x, 0, z + sz * 3.0f }, { x, 6.5f, z + sz * 3.0f }, 0.12f, 5, { 96, 70, 46, 255 } );
            b.props.box( { x - 0.1f, 5.4f, z }, { 0.25f, 0, 0 }, { 0, 1.7f, 0 }, { 0, 0, 3.4f }, { 30, 34, 44, 255 } );
            screenFace( b, { x + 0.17f, 5.4f, z }, { 0, 0, -1 }, 6.4f, 3.2f );
        }
        // Standing fans along the banks.
        for ( float s = 0.0f; s < per; s += 2.2f )
            if ( b.rng.uniform() < 0.3f )
            {
                b.fanSpots.push_back( rr.point( s + b.rng.range( -0.5f, 0.5f ), 5.0f + b.rng.range( 0.0f, 1.2f ) ) );
                b.fanLook.push_back( rr.point( s + 6.0f, -2.0f ) );
            }
        m_zone = { rr.m_ctr.x - rr.m_hx - 30.0f, rr.m_ctr.x + rr.m_hx + 30.0f, rr.m_hz + 30.0f, 40.0f };
        // The village, lifts and forest of the resort.
        DressAreaS area;
        area.m_centre = { rr.m_ctr.x, 0.0f, rr.m_ctr.y };
        area.m_inner = std::max( m_lakeX, m_lakeZ ) * 0.95f;
        area.m_radius = 640.0f;
        area.m_view = area.m_centre;
        area.m_ground = [this]( float x, float z ) { return groundAt( x, z ); };
        area.keepOutBox( rr.m_ctr, rr.m_hx + 40.0f, rr.m_hz + 40.0f );
        m_dress = std::make_unique<ResortDressing>();
        m_dress->build( *res, area, sp.m_quality, sp.m_night, sp.m_seed );
        m_stats.m_halfX = area.m_radius;
        m_stats.m_halfZ = area.m_radius;
        m_stats.m_height = 0.0f;
    }

    m_stats.m_standTop = l.standTop;
    m_stats.m_standRows = l.rowsLong;
    // The crowd, the meshes, the picture.
    m_fans.build( b.fanSpots, 53u + sp.m_seed, b.fanLook, b.crowd );
    m_centres = b.centres;
    m_ground = b.ground.build();
    m_floor = b.floor.build();
    m_ice = b.ice.build();
    m_props = b.props.build();
    m_shell = b.shell.build();
    m_signs = b.signs.build();
    m_banners = b.banners.build();
    m_lamps = b.lamps.build();
    m_lights = b.lights.build();
    m_screens = b.screens.build();
    if ( m_screens.vertexCount > 0 )
    {
        rlDrawRenderBatchActive();
        m_cubePicture = LoadRenderTexture( 512, 320 );
        drawCubePicture( m_cubePicture, sp.m_name );
    }
    m_stats.m_spectators = static_cast<int>( b.crowd.size() ) + static_cast<int>( b.fanSpots.size() );
    m_stats.m_lights = b.lights_n;
    m_stats.m_banners = b.banners_n;
    m_stats.m_vertices = m_ground.vertexCount + m_floor.vertexCount + m_ice.vertexCount + m_props.vertexCount + m_shell.vertexCount + m_signs.vertexCount +
                         m_banners.vertexCount + m_lamps.vertexCount + m_lights.vertexCount + m_screens.vertexCount + ( m_dress ? m_dress->stats().m_vertices : 0 );
    TraceLog( LOG_INFO, "ICEHALL: %s %s: %d vertices, %d spectators, %d lights, %d banners", open ? "open air" : "hall", sp.m_name.c_str(), m_stats.m_vertices,
              m_stats.m_spectators, m_stats.m_lights, m_stats.m_banners );
}

void IceHall::unload()
{
    for ( Mesh *m : { &m_ground, &m_floor, &m_ice, &m_props, &m_shell, &m_signs, &m_banners, &m_lamps, &m_lights, &m_screens } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_ground = m_floor = m_ice = m_props = m_shell = m_signs = m_banners = m_lamps = m_lights = m_screens = Mesh{};
    if ( m_cubePicture.id ) UnloadRenderTexture( m_cubePicture );
    m_cubePicture = {};
    m_fans.unload();
    m_dress.reset();
    m_centres.clear();
}

void IceHall::draw( Renderer &r, const Figure &figure ) const
{
    const bool shadow = r.inShadowPass();
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_floor, indoor() ? SurfaceE::BUILT : SurfaceE::SNOW );
    r.draw( m_ice, SurfaceE::SHEET );
    r.draw( m_props, SurfaceE::BUILT );
    if ( !shadow )
    {
        r.draw( m_shell, SurfaceE::BUILT );
        r.draw( m_lights, SurfaceE::GLOW );
    }
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    if ( m_banners.vertexCount > 0 && g_banners.id != 0 ) r.drawScreen( m_banners, g_banners );
    if ( m_screens.vertexCount > 0 ) r.drawScreen( m_screens, m_cubePicture.texture );
    if ( m_dress ) m_dress->draw( r );
    m_fans.draw( r, figure );
}

LightS IceHall::light( int weather ) const
{
    if ( !indoor() ) return resortLight( resort( m_spec.m_resort ), weather >= 0 ? weather : m_spec.m_night ? W_NIGHT : -1 );
    // Indoors: the roof hides the sky; the light comes evenly from everywhere above (a grid of lamps), a little warmer
    // in the old hall, cooler in the arena, plain in the club.
    LightS l = lightPreset( W_DAY );
    const bool old = m_spec.m_kind == HallKindE::OLD_WOOD, club = m_spec.m_kind == HallKindE::CLUB;
    l.m_sunDir = { 0.12f, 1.0f, 0.18f };
    l.m_sunColor = old ? Vector3{ 0.42f, 0.36f, 0.28f } : club ? Vector3{ 0.34f, 0.35f, 0.37f } : Vector3{ 0.36f, 0.38f, 0.42f };
    l.m_skyAmbient = old ? Vector3{ 0.56f, 0.50f, 0.44f } : club ? Vector3{ 0.50f, 0.54f, 0.60f } : Vector3{ 0.54f, 0.58f, 0.66f };
    l.m_groundAmbient = old ? Vector3{ 0.42f, 0.38f, 0.34f } : Vector3{ 0.44f, 0.46f, 0.52f };
    l.m_fogColor = old ? Vector3{ 0.36f, 0.32f, 0.28f } : Vector3{ 0.34f, 0.37f, 0.44f };
    l.m_fogDensity = old ? 0.0007f : 0.0004f;
    l.m_zenith = l.m_horizon = l.m_fogColor;
    l.m_night = 0.0f;
    l.m_clouds = 0.0f;
    l.m_snow = 0.0f;
    l.m_wind = 0.0f;
    l.m_gale = 0.0f;
    l.m_bank = 0.0f;
    l.m_cloudShadow = 0.0f;
    l.m_moon = -1.0f;
    l.m_aurora = 0.0f;
    l.m_alpenglow = 0.0f;
    l.m_shadow = 0.55f;
    l.m_grade = { { 0.0f, 0.004f, 0.012f }, { 1.0f, 1.0f, 1.0f }, 1.04f, 1.03f, 0.2f };
    return l;
}

void IceHall::setPanorama( Renderer &r ) const
{
    if ( indoor() ) r.setPanorama( P_NONE, 0.0f );
    else
    {
        const ResortS &res = resort( m_spec.m_resort );
        r.setPanorama( res.m_panorama, m_panoramaY, res.m_panoramaTurn );
    }
}

void releaseHallTextures()
{
    if ( g_banners.id != 0 ) UnloadTexture( g_banners );
    g_banners = {};
}

}   // namespace coldgold
