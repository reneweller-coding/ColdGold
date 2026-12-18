/**
 * @file SkateVenue.cpp
 * @brief The 400 m oval in its valley and the short track rink: ice, lines, blocks, banks, boards, stands, lamps,
 *        mountains, forest, a village.
 * @author Rene Weller
 */
#include "SkateVenue.h"

#include "Boards.h"
#include "MeshBuilder.h"
#include "Props.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @return the ice's texture coordinates: small numbers, away from the curling sheet's marks (the SHEET shader) */
inline Vector2 iceUv( Vector3 p )
{
    return { -10.0f - ( p.x + 100.0f ) * 0.2f, p.z * 0.2f };
}

/**
 * @brief A triangle lying on the ice, wound so that it faces up.
 * @param[in,out] mb   the mesh
 * @param[in]     a    corner
 * @param[in]     b    corner
 * @param[in]     c    corner
 * @param[in]     col  colour
 */
void flatTri( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Color col )
{
    const Vector3 n = Vector3CrossProduct( b - a, c - a );
    if ( n.y < 0.0f ) std::swap( b, c );
    for ( Vector3 p : { a, b, c } ) mb.vertex( p, { 0.0f, 1.0f, 0.0f }, col, iceUv( p ) );
}

/**
 * @brief A triangle lying on the ice with its own texture coordinates (the long track's: metres along and across), wound
 *        so that it faces up.
 * @param[in,out] mb   the mesh
 * @param[in]     a    corner
 * @param[in]     b    corner
 * @param[in]     c    corner
 * @param[in]     ua   its texture coordinates
 * @param[in]     ub   ...
 * @param[in]     uc   ...
 * @param[in]     col  colour
 */
void flatTriUv( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector2 ua, Vector2 ub, Vector2 uc, Color col )
{
    const Vector3 n = Vector3CrossProduct( b - a, c - a );
    if ( n.y < 0.0f )
    {
        std::swap( b, c );
        std::swap( ub, uc );
    }
    mb.vertex( a, { 0.0f, 1.0f, 0.0f }, col, ua );
    mb.vertex( b, { 0.0f, 1.0f, 0.0f }, col, ub );
    mb.vertex( c, { 0.0f, 1.0f, 0.0f }, col, uc );
}

/**
 * @brief A quad standing up (a board, a banner), seen from both sides.
 * @param[in,out] mb   the mesh
 * @param[in]     a    bottom, one end
 * @param[in]     b    bottom, the other end
 * @param[in]     h    height
 * @param[in]     col  colour
 */
void wall( MeshBuilder &mb, Vector3 a, Vector3 b, float h, Color col )
{
    const Vector3 up = { 0.0f, h, 0.0f };
    mb.quad( a, b, b + up, a + up, col );
    mb.quad( b, a, a + up, b + up, col );
}

/** @brief The long banners round the short track's rink, in turn. */
const int RinkBanners[] = { B_EVENT, B_SKIS, B_WATER, B_TIMING, B_RADIO, B_GAMES };

/**
 * @brief The lanes' ice: a grid along the oval (columns along t, rows across d); the lines are rows and columns of their
 *        own colour, so every line is part of the one flat sheet.
 * @param[in] o      the oval
 * @param[in] lines  the start and finish lines
 * @return the mesh (SHEET)
 */
Mesh laneIce( const OvalS &o, const std::vector<CrossLineS> &lines )
{
    const float L = o.m_straight, C = o.curve(), lap = o.lap();
    MeshBuilder        ice;
    std::vector<float> cols;
    // The columns run from each part's start in steps that divide the divider's dashes (2 m), so that the dashes
    // begin and end on column edges.
    const float partStart[4] = { 0.0f, L, L + C, 2.0f * L + C }, partEnd[4] = { L, L + C, 2.0f * L + C, lap };
    for ( int part = 0; part < 4; ++part )
    {
        const float step = part % 2 == 1 ? 1.0f : 2.0f;
        for ( float t = partStart[part]; t < partEnd[part] - 1e-3f; t += step ) cols.push_back( t );
    }
    for ( const CrossLineS &l : lines )
    {
        cols.push_back( wrapT( o, l.m_t - 0.5f * l.m_width ) );
        cols.push_back( wrapT( o, l.m_t + 0.5f * l.m_width ) );
    }
    std::sort( cols.begin(), cols.end() );
    cols.erase( std::unique( cols.begin(), cols.end(), []( float a, float b ) { return std::fabs( a - b ) < 1e-3f; } ), cols.end() );
    cols.push_back( lap );
    struct RowS
    {
        float m_d0, m_d1;
        Color m_col;
        int   m_kind;   // 0 ice, 1 a line along, 2 the dashed divider
    };
    const Color race = { 214, 228, 244, 255 }, warm = { 206, 221, 240, 255 };
    const Color blue = { 34, 64, 150, 255 }, red = { 196, 36, 40, 255 };
    const RowS rows[] = { { -5.0f, -0.03f, warm, 0 }, { -0.03f, 0.03f, blue, 1 }, { 0.03f, 3.97f, race, 0 }, { 3.97f, 4.03f, blue, 2 },
                          { 4.03f, 7.97f, race, 0 },  { 7.97f, 8.03f, red, 1 },    { 8.03f, 9.2f, race, 0 } };
    for ( size_t c = 0; c + 1 < cols.size(); ++c )
    {
        const float ta = cols[c], tb = cols[c + 1], tm = 0.5f * ( ta + tb );
        const int   part = tm < L ? 0 : tm < L + C ? 1 : tm < 2.0f * L + C ? 2 : 3;
        for ( const RowS &row : rows )
        {
            Color col = row.m_col;
            // The divider is dashed all round, as it is where the skaters change lanes.
            if ( row.m_kind == 2 && static_cast<int>( ( tm - partStart[part] ) / 2.0f ) % 2 == 1 ) col = race;
            const float dm = 0.5f * ( row.m_d0 + row.m_d1 );
            for ( const CrossLineS &l : lines )
                if ( std::fabs( wrapT( o, tm - l.m_t + lap * 0.5f ) - lap * 0.5f ) < 0.5f * l.m_width && dm > l.m_d0 && dm < l.m_d1 )
                    col = l.m_color;
            const Vector3 p00 = ovalPoint( o, ta, row.m_d0 ), p10 = ovalPoint( o, tb, row.m_d0 );
            const Vector3 p11 = ovalPoint( o, tb, row.m_d1 ), p01 = ovalPoint( o, ta, row.m_d1 );
            // uv: metres along (far off the curling sheet's marks) and across, for the SHEET shader's scratches.
            const Vector2 u00 = { -200.0f - ta, row.m_d0 }, u10 = { -200.0f - tb, row.m_d0 }, u11 = { -200.0f - tb, row.m_d1 }, u01 = { -200.0f - ta, row.m_d1 };
            flatTriUv( ice, p00, p11, p10, u00, u11, u10, col );
            flatTriUv( ice, p00, p01, p11, u00, u01, u11, col );
        }
    }
    return ice.build();
}

/**
 * @brief The rubber blocks of the curves (along the inner edge and the lane divider) and the distance boards on the
 *        infield side every 50 m (the 100 m ones in red). The board at the finish line is left out: the photo finish's
 *        camera stands right behind it.
 * @param[in,out] props    where they go
 * @param[in]     o        the oval
 * @param[in]     finishT  the finish line (track coordinate)
 */
void addOvalDetails( MeshBuilder &props, const OvalS &o, float finishT )
{
    const float L = o.m_straight, C = o.curve(), lap = o.lap();
    // The rubber blocks: along the inner edge and the lane divider through the curves, every few metres.
    for ( int part : { 1, 3 } )
    {
        const float start = part == 1 ? L : 2.0f * L + C;
        for ( float u = 0.0f; u <= C + 0.01f; u += C / 30.0f )
            for ( float d : { 0.0f, 4.0f } )
            {
                // Rubber blocks: a cone's worth of black rubber with a lighter, worn top, every three metres.
                const Vector3 p = ovalPoint( o, start + u, d );
                props.frustum( p, 0.085f, 0.10f, 0.065f, 8, { 30, 30, 36, 255 }, { 66, 68, 78, 255 }, true );
            }
    }
    // Distance boards on the infield side of the ice, every 50 m (the 100 m ones in red): low white boards that stream by
    // close to the skaters.
    for ( int k = 0; k < static_cast<int>( lap / 50.0f ); ++k )
    {
        if ( std::fabs( wrapT( o, k * 50.0f - finishT + lap * 0.5f ) - lap * 0.5f ) < 4.0f ) continue;
        Vector3       fwd{};
        const Vector3 at = ovalPoint( o, k * 50.0f, -1.5f, &fwd );
        const Vector3 out = { -fwd.z, 0.0f, fwd.x };
        const Color   top = k % 2 == 0 ? Color{ 196, 36, 40, 255 } : Color{ 34, 64, 150, 255 };
        props.box( at + Vector3{ 0.0f, 0.27f, 0.0f }, fwd * 0.38f, { 0.0f, 0.22f, 0.0f }, out * 0.025f, { 240, 242, 247, 255 } );
        props.box( at + Vector3{ 0.0f, 0.52f, 0.0f }, fwd * 0.38f, { 0.0f, 0.04f, 0.0f }, out * 0.028f, top );
        props.tube( at + out * 0.0f, at + Vector3{ 0.0f, 0.06f, 0.0f }, 0.03f, 6, { 90, 94, 104, 255 } );
    }
}

/**
 * @brief The timing tower by the finish line: a dark box, a display with the clock's digits (lit segments, never an empty
 *        glowing pane) and the timekeeper's board round it.
 * @param[in,out] props    the box
 * @param[in,out] lamps    the digits (they glow)
 * @param[in,out] signs    the board
 * @param[in]     o        the oval
 * @param[in]     finishT  the finish line
 * @return where the tower stands (the clock's digits are placed from it)
 */
Vector3 addTower( MeshBuilder &props, MeshBuilder &lamps, MeshBuilder &signs, const OvalS &o, float finishT )
{
    const Vector3 tower = ovalPoint( o, finishT, 15.0f );
    props.box( tower + Vector3{ 0, 2.5f, 0 }, { 1.4f, 0, 0 }, { 0, 2.5f, 0 }, { 0, 0, 1.4f }, { 40, 44, 52, 255 } );
    // The display faces -z, where the viewer's right is -x: the digits run towards -x (set by setClock(), drawn separately).
    props.box( tower + Vector3{ 0, 4.3f, -1.405f }, { 1.25f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.01f }, { 10, 10, 14, 255 } );
    const Color lit = { 255, 168, 40, 255 };
    // The point between the seconds and the hundredths, the colon after the minute (mirrored like the digits).
    lamps.box( tower + Vector3{ -0.275f, 4.14f, -1.42f }, { 0.03f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.012f }, lit );
    for ( float dy : { 4.22f, 4.38f } ) lamps.box( tower + Vector3{ 0.725f, dy, -1.42f }, { 0.025f, 0, 0 }, { 0, 0.025f, 0 }, { 0, 0, 0.012f }, lit );
    // The timekeeper's board round the tower under its clock.
    const Vector3 c[4] = { { -1.42f, 0, -1.42f }, { 1.42f, 0, -1.42f }, { 1.42f, 0, 1.42f }, { -1.42f, 0, 1.42f } };
    for ( int k = 0; k < 4; ++k )
        addSign( signs, tower + c[k] + Vector3{ 0, 3.0f, 0 }, tower + c[( k + 1 ) % 4] + Vector3{ 0, 3.0f, 0 }, { 0.0f, 0.7f, 0.0f }, signCell( SignE::SPONSOR, 8 ) );
    return tower;
}

}   // namespace

float SkateVenue::groundAt( float x, float z ) const
{
    if ( m_hall ) return m_hall->groundAt( x, z );
    // The valley's floor round the venue, the slopes rising beyond it and steepening into mountains.
    const float dx = x / m_flat, dz = z / m_flatZ;
    const float e = std::sqrt( dx * dx + dz * dz );
    if ( e < 1.0f ) return -0.02f;
    const float out = e - 1.0f;
    const float hills = ( fbm( x * 0.0035f + m_seed * 1.7f, z * 0.0035f ) - 0.5f ) * 300.0f * smooth01( ( out - 0.5f ) / 2.5f );
    return -0.02f + 26.0f * out + 120.0f * out * out + std::max( hills, -30.0f * out );
}

void SkateVenue::buildValley( MeshBuilder &props, MeshBuilder &lamps, bool night, Rng &rng )
{
    // The ground: a grid round the venue, snow everywhere, rock on the steep, forest in dark patches.
    {
        const float step = 16.0f, extent = 1100.0f;
        const int   n = static_cast<int>( 2.0f * extent / step ) + 1;
        std::vector<float> grid( static_cast<size_t>( n ) * n );
        for ( int k = 0; k < n; ++k )
            for ( int i = 0; i < n; ++i ) grid[static_cast<size_t>( k ) * n + i] = groundAt( -extent + i * step, -extent + k * step );
        // The mountains painted beyond: their foot at the rim of these, seen from the ice.
        m_panoramaY =
            panoramaGround( { 0.0f, 4.0f, 0.0f }, extent - 20.0f, [&]( float x, float z )
                            { return std::fabs( x ) < extent && std::fabs( z ) < extent ? groundAt( x, z ) : -1e6f; } );
        auto g = [&]( int i, int k ) { return grid[static_cast<size_t>( std::clamp( k, 0, n - 1 ) ) * n + std::clamp( i, 0, n - 1 )]; };
        MeshBuilder ground;
        for ( int k = 0; k + 1 < n; ++k )
            for ( int i = 0; i + 1 < n; ++i )
            {
                const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
                Vector3   p[4], nn[4];
                for ( int q = 0; q < 4; ++q )
                {
                    p[q] = { -extent + ci[q] * step, g( ci[q], ck[q] ), -extent + ck[q] * step };
                    const float dx = ( g( ci[q] + 1, ck[q] ) - g( ci[q] - 1, ck[q] ) ) / ( 2.0f * step );
                    const float dz = ( g( ci[q], ck[q] + 1 ) - g( ci[q], ck[q] - 1 ) ) / ( 2.0f * step );
                    nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
                }
                // Under the venue the ice and its own snow lie: no ground there.
                if ( std::fabs( p[0].x ) < 150.0f && std::fabs( p[0].z ) < 90.0f && std::fabs( p[2].x ) < 150.0f && std::fabs( p[2].z ) < 90.0f )
                    continue;
                const int order[6] = { 0, 2, 1, 0, 3, 2 };
                for ( int o : order )
                {
                    const float rock = smooth01( ( 0.78f - nn[o].y ) / 0.2f );
                    const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.45f ) * 5.0f ) * smooth01( p[o].y / 20.0f );
                    Color col = mixColor( { 242, 246, 252, 255 }, { 58, 72, 66, 255 }, woods * 0.7f );
                    ground.vertex( p[o], nn[o], mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
                }
            }
        m_ground = ground.build();
    }
    // Forest on the slopes and in groups on the valley's floor.
    MeshBuilder trees;
    // Kept modest: the forest is drawn twice a frame (into the shadow map too).
    for ( float x = -650.0f; x < 650.0f; x += 15.0f )
        for ( float z = -560.0f; z < 560.0f; z += 15.0f )
        {
            const float px = x + rng.range( -5.5f, 5.5f ), pz = z + rng.range( -5.5f, 5.5f );
            const float dx = px / m_flat, dz = pz / m_flatZ, e = std::sqrt( dx * dx + dz * dz );
            if ( e < 0.85f || e > 2.6f ) continue;
            if ( fbm( px * 0.012f + 3.0f, pz * 0.012f ) < ( e < 1.0f ? 0.58f : 0.47f ) ) continue;
            const float y = groundAt( px, pz );
            if ( y > 330.0f ) continue;   // above the tree line
            addTree( trees, { px, y - 0.3f, pz }, rng.range( 9.0f, 19.0f ), rng );
        }
    m_trees = trees.build();
    // A village on the valley's floor: chalets with pitched roofs, their windows warm at night; a church.
    const Color wood = { 150, 104, 66, 255 }, roof = { 72, 64, 62, 255 }, wall0 = { 236, 228, 214, 255 };
    const Color window = night ? Color{ 255, 206, 130, 255 } : Color{ 60, 70, 86, 255 };
    for ( int i = 0; i < 16; ++i )
    {
        const float   a = -2.4f + i * 0.13f + rng.range( -0.03f, 0.03f );
        const float   rr = rng.range( 0.80f, 0.95f );
        const Vector3 at = { std::cos( a ) * m_flat * rr, 0.0f, std::sin( a ) * m_flatZ * rr };
        const float   w = rng.range( 4.0f, 6.0f ), d = rng.range( 5.0f, 8.0f ), h = rng.range( 4.5f, 6.5f );
        props.box( at + Vector3{ 0, h * 0.5f, 0 }, { w, 0, 0 }, { 0, h * 0.5f, 0 }, { 0, 0, d }, i % 3 ? wood : wall0 );
        // The roof's two slopes, each wound to face up and out, a darker underside under the eaves (wound the other way
        // they showed only their undersides, and from above nothing, with the back faces culled).
        for ( float s : { -1.0f, 1.0f } )
        {
            const Vector3 e0 = at + Vector3{ s * ( w + 0.8f ), h, -d - 0.8f }, r0 = at + Vector3{ 0.0f, h + 3.2f, -d - 0.8f };
            const Vector3 r1 = at + Vector3{ 0.0f, h + 3.2f, d + 0.8f }, e1 = at + Vector3{ s * ( w + 0.8f ), h, d + 0.8f };
            const Vector3 out = { s * 3.2f, w + 0.8f, 0.0f };
            props.quadFacing( e0, r0, r1, e1, out, roof );
            props.quadFacing( e0, r0, r1, e1, out * -1.0f, scaleColor( wood, 0.6f ) );
        }
        props.triangle( at + Vector3{ -w, h, d }, at + Vector3{ w, h, d }, at + Vector3{ 0, h + 3.0f, d }, i % 3 ? wood : wall0 );
        props.triangle( at + Vector3{ w, h, -d }, at + Vector3{ -w, h, -d }, at + Vector3{ 0, h + 3.0f, -d }, i % 3 ? wood : wall0 );
        for ( float wx : { -0.5f, 0.5f } )
            for ( float wz : { -1.0f, 1.0f } )
                lamps.box( at + Vector3{ wx * w, h * 0.55f, wz * ( d + 0.02f ) }, { 0.6f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 0.02f }, window );
    }
    {
        const Vector3 church = { std::cos( -1.5f ) * m_flat * 0.9f, 0.0f, std::sin( -1.5f ) * m_flatZ * 0.9f };
        props.box( church + Vector3{ 0, 5.0f, 0 }, { 6.0f, 0, 0 }, { 0, 5.0f, 0 }, { 0, 0, 11.0f }, wall0 );
        props.box( church + Vector3{ 0, 11.0f, -12.0f }, { 2.6f, 0, 0 }, { 0, 11.0f, 0 }, { 0, 0, 2.6f }, wall0 );
        props.frustum( church + Vector3{ 0, 22.0f, -12.0f }, 9.0f, 3.0f, 0.2f, 8, { 70, 90, 80, 255 }, { 70, 90, 80, 255 } );
        lamps.box( church + Vector3{ 0, 17.0f, -9.38f }, { 1.0f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.02f }, night ? Color{ 255, 236, 190, 255 } : Color{ 230, 220, 200, 255 } );
    }
}

void SkateVenue::buildLong( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night )
{
    m_seed = seed;
    m_flat = 270.0f;
    m_flatZ = 200.0f;
    Rng         rng( 7177u + seed * 31u );
    const float L = o.m_straight, Lh = 0.5f * L, C = o.curve(), lap = o.lap();

    m_ice = laneIce( o, lines );

    MeshBuilder             props, lamps, ground;
    std::vector<SpectatorS> crowd;
    std::vector<Vector3> fanSpots, fanLook;
    // The infield: snow inside the warm-up lane; the bank outside the ice, rounded, a little higher than a skater's
    // knee; the snow beyond it out to the boards and the stands.
    {
        auto ring = [&]( float d0, float d1, float y0, float y1, Color col, float step )
        {
            for ( float t = 0.0f; t < lap - 1e-3f; t += step )
            {
                const float   t1 = std::min( t + step, lap );
                const Vector3 a0 = ovalPoint( o, t, d0 ) + Vector3{ 0, y0, 0 }, b0 = ovalPoint( o, t1, d0 ) + Vector3{ 0, y0, 0 };
                const Vector3 a1 = ovalPoint( o, t, d1 ) + Vector3{ 0, y1, 0 }, b1 = ovalPoint( o, t1, d1 ) + Vector3{ 0, y1, 0 };
                Vector3       tri[6] = { a0, a1, b1, a0, b1, b0 };
                for ( int k = 0; k < 6; k += 3 )
                {
                    // Each triangle its own normal, facing up; one squeezed to nothing (the curves' middle) is left out.
                    Vector3 &p = tri[k], &q = tri[k + 1], &r = tri[k + 2];
                    Vector3  n = Vector3CrossProduct( q - p, r - p );
                    if ( Vector3Length( n ) < 1e-6f ) continue;
                    if ( n.y < 0.0f )
                    {
                        std::swap( q, r );
                        n = n * -1.0f;
                    }
                    n = Vector3Normalize( n );
                    for ( int j = 0; j < 3; ++j ) ground.vertex( tri[k + j], n, col );
                }
            }
        };
        const Color snow = { 240, 244, 251, 255 }, trodden = { 226, 232, 242, 255 };
        // The infield: from the centre out to the warm-up lane, in rings.
        ring( -o.m_radius + 0.5f, -12.0f, -0.02f, -0.02f, snow, 4.0f );
        ring( -12.0f, -5.0f, -0.02f, -0.02f, trodden, 2.0f );
        ring( 9.2f, 9.9f, 0.0f, 0.32f, snow, 1.3f );
        ring( 9.9f, 10.8f, 0.32f, 0.55f, snow, 1.3f );
        ring( 10.8f, 12.0f, 0.55f, 0.40f, snow, 1.3f );
        ring( 12.0f, 26.0f, 0.10f, -0.02f, trodden, 2.6f );
        ring( 26.0f, 60.0f, -0.02f, -0.02f, snow, 4.0f );
    }
    addOvalDetails( props, o, lines.empty() ? L - 10.0f : lines[0].m_t );
    // The boards outside the bank, all round: white, the sponsors printed on both faces.
    MeshBuilder signs;
    {
        const float d = 12.4f, step = 3.0f;
        int         k = 0;
        for ( float t = 0.0f; t < lap - 1e-3f; t += step, ++k )
        {
            const Vector3 a = ovalPoint( o, t, d ), b = ovalPoint( o, std::min( t + step - 0.1f, lap ), d );
            const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, { 0, 1, 0 } ) );
            props.box( Vector3Lerp( a, b, 0.5f ) + Vector3{ 0, 0.5f, 0 }, ( b - a ) * 0.5f, { 0, 0.5f, 0 }, n * 0.04f,
                       { 236, 238, 242, 255 } );
            const Vector4 cell = signCell( SignE::SPONSOR, venueSponsor( seed, k / 2 ) );
            for ( float face : { -0.046f, 0.046f } )
                addSign( signs, a + n * face + Vector3{ 0, 0.14f, 0 }, b + n * face + Vector3{ 0, 0.14f, 0 },
                         { 0, 0.72f, 0 }, cell );
        }
    }
    // The stands: a long one with a roof along the home straight, a smaller one along the back straight.
    const Color seatA = { 70, 90, 130, 255 }, seatB = { 90, 110, 150, 255 }, steel = { 120, 126, 136, 255 };
    auto stand = [&]( float zFront, float dir, int rowsN, float half, float fill )
    {
        for ( int row = 0; row < rowsN; ++row )
        {
            const float z = zFront + dir * ( row * 0.85f ), top = 0.6f + row * 0.45f;
            props.box( { 0.0f, 0.5f * top, z + dir * 0.42f }, { half, 0, 0 }, { 0, 0.5f * top, 0 }, { 0, 0, 0.43f }, row % 2 ? seatA : seatB );
            for ( float x = -half + 0.5f; x < half - 0.4f; x += 0.85f )
                if ( rng.uniform() < fill )
                    addSpectator( crowd, { x + rng.range( -0.1f, 0.1f ), top, z + dir * 0.45f }, { x, top, 0.0f }, rng );
        }
        const float back = zFront + dir * ( rowsN * 0.85f + 0.3f ), height = 0.6f + rowsN * 0.45f + 3.2f;
        for ( float x = -half; x <= half + 0.1f; x += half / 4.0f )
            props.tube( { x, 0.0f, back }, { x, height, back }, 0.12f, 6, steel );
        props.quad( { -half, height, back }, { half, height, back }, { half, height - 0.9f, zFront - dir * 1.5f }, { -half, height - 0.9f, zFront - dir * 1.5f },
                    { 200, 206, 214, 255 } );
        props.quad( { half, height, back }, { -half, height, back }, { -half, height - 0.9f, zFront - dir * 1.5f }, { half, height - 0.9f, zFront - dir * 1.5f },
                    { 160, 166, 176, 255 } );
        props.box( { 0.0f, height * 0.5f, back + dir * 0.15f }, { half, 0, 0 }, { 0, height * 0.5f, 0 }, { 0, 0, 0.1f }, { 150, 156, 166, 255 } );
    };
    const float rOut = o.m_radius + 14.0f;
    stand( rOut + 1.0f, 1.0f, 9, 52.0f, 0.72f );
    stand( -( rOut + 1.0f ), -1.0f, 5, 34.0f, 0.5f );
    // Fans standing by the boards, round the curves and along the straights beside the stands.
    for ( float t = 0.0f; t < lap; t += 1.7f )
    {
        const bool curve = inCurve( o, t );
        if ( !curve && std::fabs( ovalPoint( o, t, 0.0f ).x ) < 55.0f ) continue;
        if ( rng.uniform() < ( curve ? 0.55f : 0.35f ) )
        {
            fanSpots.push_back( ovalPoint( o, t, 13.1f + rng.range( 0.0f, 1.2f ) ) );
            fanLook.push_back( ovalPoint( o, t + 6.0f, 4.0f ) );
        }
    }
    // The floodlight masts round the oval, their lamps turned to the ice.
    for ( int i = 0; i < 10; ++i )
    {
        const float   t = ( i + 0.5f ) * lap / 10.0f;
        Vector3       base = ovalPoint( o, t, 21.0f );
        const Vector3 aim = ovalPoint( o, t, 4.0f );
        const Vector3 to = Vector3Normalize( Vector3{ aim.x - base.x, 0.0f, aim.z - base.z } );
        const float   hgt = 26.0f;
        props.tube( base, base + Vector3{ 0, hgt, 0 }, 0.22f, 6, { 130, 134, 144, 255 } );
        const Vector3 headAt = base + Vector3{ 0, hgt + 0.6f, 0 } + to * 0.4f;
        const Vector3 side = { -to.z, 0.0f, to.x };
        props.box( headAt, side * 2.0f, { 0, 0.9f, 0 }, to * 0.25f, { 70, 72, 80, 255 } );
        lamps.box( headAt + to * 0.27f, side * 1.85f, { 0, 0.78f, 0 }, to * 0.02f, night ? Color{ 255, 246, 222, 255 } : Color{ 200, 204, 210, 255 } );
    }
    // The infield: team tents by the home straight, a timing tower at the finish (the video wall facing the main
    // stand is the TV's, buildTv()).
    {
        const Color tents[] = { { 200, 40, 40, 255 }, { 30, 80, 170, 255 }, { 240, 120, 30, 255 }, { 245, 245, 245, 255 } };
        for ( int i = 0; i < 4; ++i )
        {
            const Vector3 at = { -36.0f + i * 15.0f, 0.0f, 8.0f };
            props.box( at + Vector3{ 0, 1.1f, 0 }, { 2.6f, 0, 0 }, { 0, 1.1f, 0 }, { 0, 0, 2.6f }, tents[i] );
            // A pointed roof over the box, its eaves a little out.
            const Vector3 apex = at + Vector3{ 0, 3.5f, 0 };
            const Vector3 c[4] = { at + Vector3{ -2.9f, 2.15f, -2.9f }, at + Vector3{ 2.9f, 2.15f, -2.9f }, at + Vector3{ 2.9f, 2.15f, 2.9f },
                                   at + Vector3{ -2.9f, 2.15f, 2.9f } };
            for ( int k = 0; k < 4; ++k ) props.triangle( c[k], apex, c[( k + 1 ) % 4], scaleColor( tents[i], k % 2 ? 0.92f : 1.0f ) );
        }
        m_towerAt = addTower( props, lamps, signs, o, lines.empty() ? L - 10.0f : lines[0].m_t );
    }
    // The coaches' places: in the infield by the inner edge of both straights.
    m_coaches.clear();
    for ( float t : { L * 0.45f, L * 0.62f, L + C + L * 0.4f, L + C + L * 0.58f } )
    {
        const Vector3 at = ovalPoint( o, t, -6.2f );
        m_coaches.push_back( { at, ovalPoint( o, t, 4.0f ) } );
    }
    buildValley( props, lamps, night, rng );
    // The valley's grid leaves out the venue's middle: the snow round the venue out to there.
    {
        const Color snow = { 240, 244, 251, 255 };
        for ( float x = -150.0f; x < 150.0f; x += 16.0f )
            for ( float z = -90.0f; z < 90.0f; z += 16.0f )
            {
                // Only outside the oval's outer snow ring (which reaches 60 m out from the inner edge).
                bool inside = true;
                for ( float cx : { 0.0f, 16.0f } )
                    for ( float cz : { 0.0f, 16.0f } )
                    {
                        const float px = x + cx, pz = z + cz;
                        const float qx = std::max( 0.0f, std::fabs( px ) - Lh );
                        inside = inside && std::sqrt( qx * qx + pz * pz ) < o.m_radius + 59.0f;
                    }
                if ( inside ) continue;
                const Vector3 a = { x, -0.03f, z }, b = { x + 16.0f, -0.03f, z }, c = { x + 16.0f, -0.03f, z + 16.0f }, d = { x, -0.03f, z + 16.0f };
                for ( Vector3 p : { a, c, b, a, d, c } ) ground.vertex( p, { 0, 1, 0 }, snow );
            }
    }
    m_venueSnow = ground.build();
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_fans.build( fanSpots, 53u + seed, fanLook, crowd );
    m_zone = { -( Lh + o.m_radius + 20.0f ), Lh + o.m_radius + 20.0f, o.m_radius + 22.0f, 45.0f };
    TraceLog( LOG_INFO, "SKATING: venue vertices: ice %d, ground %d, snow %d, props %d, lamps %d, trees %d; %d spectators", m_ice.vertexCount,
              m_ground.vertexCount, m_venueSnow.vertexCount, m_props.vertexCount, m_lamps.vertexCount, m_trees.vertexCount,
              static_cast<int>( crowd.size() ) );
}

void SkateVenue::buildShort( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed )
{
    buildShortBody( o, lines, seed, nullptr, true, 2 );
}

void SkateVenue::buildShortBody( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, const SkateSiteS *site, bool night, int quality )
{
    m_seed = seed;
    m_flat = 170.0f;
    m_flatZ = 140.0f;
    Rng         rng( 9431u + seed * 13u );
    const float halfX = 30.0f, halfZ = 15.0f, corner = 8.5f, pad = 0.45f;
    // The rink's outline: a rectangle with rounded corners (the padding's inside face lies on it).
    auto outline = [&]( float a, float inset ) -> Vector3
    {
        // a: 0..1 round the rink, counter-clockwise from the middle of the +x end.
        const float cx = halfX - corner, cz = halfZ - corner, r = corner - inset;
        const float straightX = 2.0f * cx, straightZ = 2.0f * cz, arc = 0.5f * Pi * r;
        const float total = 2.0f * straightX + 2.0f * straightZ + 4.0f * arc;
        float       s = a * total;
        // From (+x end, z 0) going towards -z first.
        const float segs[8] = { cz, arc, straightX, arc, straightZ, arc, straightX, arc };
        Vector3     p = { halfX - inset, 0.0f, 0.0f };
        float       acc = 0.0f;
        for ( int k = 0; k < 9; ++k )
        {
            const float len = k == 8 ? cz : segs[k];
            if ( s <= acc + len || k == 8 )
            {
                const float u = s - acc;
                switch ( k )
                {
                case 0: return { halfX - inset, 0.0f, -u };
                case 1:
                {
                    const float th = u / r;
                    return { cx + r * std::cos( th ), 0.0f, -cz - r * std::sin( th ) };
                }
                case 2: return { cx - u, 0.0f, -( halfZ - inset ) };
                case 3:
                {
                    const float th = u / r;
                    return { -cx - r * std::sin( th ), 0.0f, -cz - r * std::cos( th ) };
                }
                case 4: return { -( halfX - inset ), 0.0f, -cz + u };
                case 5:
                {
                    const float th = u / r;
                    return { -cx - r * std::cos( th ), 0.0f, cz + r * std::sin( th ) };
                }
                case 6: return { -cx + u, 0.0f, halfZ - inset };
                case 7:
                {
                    const float th = u / r;
                    return { cx + r * std::sin( th ), 0.0f, cz + r * std::cos( th ) };
                }
                default: return { halfX - inset, 0.0f, cz - u };
                }
            }
            acc += len;
        }
        return p;
    };
    // The ice: a fan from the middle to the outline, its lines (start, finish) laid on it a few millimetres up.
    {
        MeshBuilder ice;
        const Color sheet = { 214, 226, 242, 255 };
        const int   n = 160;
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 a = outline( static_cast<float>( i ) / n, pad ), b = outline( static_cast<float>( i + 1 ) / n, pad );
            // In rings, so the triangles stay small for the light.
            for ( int k = 0; k < 4; ++k )
            {
                const float u0 = k / 4.0f, u1 = ( k + 1 ) / 4.0f;
                const Vector3 a0 = a * u0, a1 = a * u1, b0 = b * u0, b1 = b * u1;
                if ( k == 0 )
                    flatTri( ice, { 0, 0, 0 }, a1, b1, sheet );
                else
                {
                    flatTri( ice, a0, a1, b1, sheet );
                    flatTri( ice, a0, b1, b0, sheet );
                }
            }
        }
        for ( const CrossLineS &l : lines )
            for ( float d = l.m_d0; d < l.m_d1 - 1e-3f; d += 0.5f )
            {
                const float   d1 = std::min( d + 0.5f, l.m_d1 );
                const Vector3 a = ovalPoint( o, l.m_t - 0.5f * l.m_width, d ) + Vector3{ 0, 0.004f, 0 };
                const Vector3 b = ovalPoint( o, l.m_t + 0.5f * l.m_width, d ) + Vector3{ 0, 0.004f, 0 };
                const Vector3 c = ovalPoint( o, l.m_t + 0.5f * l.m_width, d1 ) + Vector3{ 0, 0.004f, 0 };
                const Vector3 e = ovalPoint( o, l.m_t - 0.5f * l.m_width, d1 ) + Vector3{ 0, 0.004f, 0 };
                flatTri( ice, a, c, b, l.m_color );
                flatTri( ice, a, e, c, l.m_color );
            }
        // Faint marks of the other block positions: small dots round each curve.
        for ( int part : { 1, 3 } )
        {
            const float start = part == 1 ? o.m_straight : 2.0f * o.m_straight + o.curve();
            for ( float dd : { -1.0f, 1.0f, 2.0f } )
                for ( int k = 0; k <= 6; ++k )
                {
                    const Vector3 p = ovalPoint( o, start + o.curve() * k / 6.0f, dd ) + Vector3{ 0, 0.004f, 0 };
                    flatTri( ice, p + Vector3{ -0.06f, 0, -0.06f }, p + Vector3{ 0.06f, 0, 0.06f }, p + Vector3{ 0.06f, 0, -0.06f }, { 60, 80, 140, 255 } );
                    flatTri( ice, p + Vector3{ -0.06f, 0, -0.06f }, p + Vector3{ -0.06f, 0, 0.06f }, p + Vector3{ 0.06f, 0, 0.06f }, { 60, 80, 140, 255 } );
                }
        }
        m_ice = ice.build();
    }
    MeshBuilder             props, lamps, ground, signs;
    std::vector<SpectatorS> crowd;
    std::vector<Vector3> fanSpots, fanLook;
    // The blocks: seven round each curve on the radius of 8 m.
    for ( int part : { 1, 3 } )
    {
        const float start = part == 1 ? o.m_straight : 2.0f * o.m_straight + o.curve();
        for ( int k = 0; k <= 6; ++k )
            props.frustum( ovalPoint( o, start + o.curve() * k / 6.0f, 0.0f ), 0.08f, 0.09f, 0.06f, 10, { 26, 26, 30, 255 }, { 50, 50, 56, 255 }, true );
    }
    // The padding: thick mats along the boards, blue and white in turn; the boards behind them, banners on them.
    {
        const int n = 96;
        for ( int i = 0; i < n; ++i )
        {
            const Vector3 a = outline( static_cast<float>( i ) / n, pad ), b = outline( static_cast<float>( i + 1 ) / n, pad );
            const Vector3 a2 = outline( static_cast<float>( i ) / n, 0.0f ), b2 = outline( static_cast<float>( i + 1 ) / n, 0.0f );
            const Color   mat = i % 2 ? Color{ 30, 90, 200, 255 } : Color{ 240, 242, 246, 255 };
            const Vector3 up = { 0, 0.85f, 0 };
            // The face towards the ice, the top up (wound so whichever way the outline runs: the other way round both
            // vanished with the back faces culled, and the ice showed the mats' insides).
            props.quadFacing( a, b, b + up, a + up, a - a2, mat );
            props.quadFacing( a + up, b + up, b2 + up, a2 + up, { 0.0f, 1.0f, 0.0f }, scaleColor( mat, 0.92f ) );
            const Vector3 a3 = outline( static_cast<float>( i ) / n, -0.25f ), b3 = outline( static_cast<float>( i + 1 ) / n, -0.25f );
            wall( props, a2 + up, b2 + up, 0.35f, { 236, 238, 242, 255 } );
            // The long banners over the padding, each over three of its pieces, facing the ice.
            const Vector3 a4 = outline( static_cast<float>( i ) / n, 0.015f ),
                          b4 = outline( static_cast<float>( i + 1 ) / n, 0.015f );
            addSignPart( signs, a4 + up, b4 + up, { 0.0f, 0.35f, 0.0f },
                         signCell( SignE::BANNER, RinkBanners[( i / 3 + seed ) % 6] ), ( i % 3 ) / 3.0f,
                         ( i % 3 + 1 ) / 3.0f );
            props.quadFacing( a2 + up + Vector3{ 0, 0.35f, 0 }, b2 + up + Vector3{ 0, 0.35f, 0 }, b3 + up + Vector3{ 0, 0.35f, 0 },
                              a3 + up + Vector3{ 0, 0.35f, 0 }, { 0.0f, 1.0f, 0.0f }, { 230, 232, 236, 255 } );
        }
    }
    if ( !site )
    {
        // The floor round the rink: trodden snow; the stands on both long sides; fans at the ends.
        {
            const Color trodden = { 222, 228, 238, 255 };
            for ( float x = -60.0f; x < 60.0f; x += 6.0f )
                for ( float z = -50.0f; z < 50.0f; z += 6.0f )
                {
                    const Vector3 a = { x, -0.02f, z }, b = { x + 6.0f, -0.02f, z }, c = { x + 6.0f, -0.02f, z + 6.0f }, d = { x, -0.02f, z + 6.0f };
                    for ( Vector3 p : { a, c, b, a, d, c } ) ground.vertex( p, { 0, 1, 0 }, trodden );
                }
        }
        const Color seatA = { 70, 90, 130, 255 }, seatB = { 90, 110, 150, 255 }, steel = { 120, 126, 136, 255 };
        for ( float dir : { 1.0f, -1.0f } )
        {
            const float zFront = dir * ( halfZ + 2.5f );
            const int   rowsN = 8;
            const float half = 26.0f;
            for ( int row = 0; row < rowsN; ++row )
            {
                const float z = zFront + dir * ( row * 0.85f ), top = 0.7f + row * 0.45f;
                props.box( { 0.0f, 0.5f * top, z + dir * 0.42f }, { half, 0, 0 }, { 0, 0.5f * top, 0 }, { 0, 0, 0.43f }, row % 2 ? seatA : seatB );
                for ( float x = -half + 0.5f; x < half - 0.4f; x += 0.7f )
                    if ( rng.uniform() < 0.85f )
                        addSpectator( crowd, { x + rng.range( -0.1f, 0.1f ), top, z + dir * 0.45f }, { x, top, 0.0f }, rng );
            }
            const float back = zFront + dir * ( rowsN * 0.85f + 0.3f ), height = 0.7f + rowsN * 0.45f + 3.0f;
            for ( float x = -half; x <= half + 0.1f; x += half / 3.0f ) props.tube( { x, 0.0f, back }, { x, height, back }, 0.12f, 6, steel );
            props.quad( { -half, height, back }, { half, height, back }, { half, height - 0.8f, zFront - dir * 1.2f }, { -half, height - 0.8f, zFront - dir * 1.2f },
                        { 200, 206, 214, 255 } );
            props.quad( { half, height, back }, { -half, height, back }, { -half, height - 0.8f, zFront - dir * 1.2f }, { half, height - 0.8f, zFront - dir * 1.2f },
                        { 160, 166, 176, 255 } );
            props.box( { 0.0f, height * 0.5f, back + dir * 0.15f }, { half, 0, 0 }, { 0, height * 0.5f, 0 }, { 0, 0, 0.1f }, { 150, 156, 166, 255 } );
        }
        for ( float x : { -1.0f, 1.0f } )
            for ( float z = -10.0f; z <= 10.0f; z += 1.1f )
                if ( rng.uniform() < 0.7f )
                {
                    fanSpots.push_back( { x * ( halfX + 1.6f + rng.range( 0.0f, 1.5f ) ), 0.0f, z + rng.range( -0.2f, 0.2f ) } );
                    fanLook.push_back( { 0.0f, 0.0f, z * 0.5f } );
                }
        // The floodlights: four masts at the corners, two over the stands' roofs.
        for ( Vector3 base : { Vector3{ -38.0f, 0, -26.0f }, Vector3{ 38.0f, 0, -26.0f }, Vector3{ -38.0f, 0, 26.0f }, Vector3{ 38.0f, 0, 26.0f } } )
        {
            const float   hgt = 20.0f;
            const Vector3 to = Vector3Normalize( Vector3{ -base.x, 0.0f, -base.z } );
            props.tube( base, base + Vector3{ 0, hgt, 0 }, 0.2f, 6, { 130, 134, 144, 255 } );
            const Vector3 headAt = base + Vector3{ 0, hgt + 0.6f, 0 } + to * 0.4f, side = { -to.z, 0.0f, to.x };
            props.box( headAt, side * 1.8f, { 0, 0.9f, 0 }, to * 0.25f, { 70, 72, 80, 255 } );
            lamps.box( headAt + to * 0.27f, side * 1.65f, { 0, 0.78f, 0 }, to * 0.02f, { 255, 246, 222, 255 } );
        }
        // Strings of lights over the rink's ends, for the night.
        const Color bulbs[] = { { 255, 236, 190, 255 }, { 255, 190, 90, 255 }, { 255, 110, 90, 255 }, { 140, 220, 140, 255 }, { 140, 180, 255, 255 } };
        for ( float x : { -halfX - 1.0f, halfX + 1.0f } )
        {
            Vector3 last = { x, 6.0f, -halfZ - 3.0f };
            for ( int k = 1; k <= 16; ++k )
            {
                const float   u = k / 16.0f;
                const Vector3 p = { x, 6.0f - 1.6f * 4.0f * u * ( 1.0f - u ), -halfZ - 3.0f + u * ( 2.0f * halfZ + 6.0f ) };
                props.tube( last, p, 0.01f, 3, { 30, 30, 34, 255 } );
                lamps.cube( p - Vector3{ 0, 0.07f, 0 }, { 0.09f, 0.11f, 0.09f }, bulbs[k % 5] );
                last = p;
            }
            for ( float z : { -halfZ - 3.0f, halfZ + 3.0f } ) props.tube( { x, 0.0f, z }, { x, 6.1f, z }, 0.07f, 5, { 90, 70, 50, 255 } );
        }
    }
    // The coaches by the boards at the start's straight.
    m_coaches.clear();
    for ( float x : { -6.0f, -3.5f, 6.0f } ) m_coaches.push_back( { { x, 0.0f, halfZ + 1.0f }, { x * 0.5f, 0.0f, 0.0f } } );
    if ( !site ) buildValley( props, lamps, true, rng );
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_venueSnow = ground.build();
    if ( site )
    {
        HallSpecS spec;
        spec.m_kind = site->m_hall;
        spec.m_rinkKind = RinkKindE::SHORT_TRACK;
        spec.m_rink = rinkOf( RinkKindE::SHORT_TRACK );
        spec.m_name = siteName( *site );
        spec.m_seed = seed;
        spec.m_resort = resortIndex( site->m_resort );
        spec.m_boards = false;   // the padding and its banners are the rink's own
        spec.m_iceMesh = false;
        spec.m_fill = site->m_fill;
        spec.m_night = night;
        spec.m_quality = quality;
        m_hall = std::make_unique<IceHall>();
        m_hall->build( spec );
        // The floor under the padding and outside the ice's edge is the hall's; the ice fills the outline.
    }
    else
    {
        m_fans.build( fanSpots, 71u + seed, fanLook, crowd );
        m_zone = { -halfX - 15.0f, halfX + 15.0f, halfZ + 14.0f, 22.0f };
    }
}

void SkateVenue::buildShortSite( const SkateSiteS &site, const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night, int quality )
{
    buildShortBody( o, lines, seed, &site, night, quality );
}

void SkateVenue::buildLongSite( const SkateSiteS &site, const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night, int quality )
{
    m_seed = seed;
    const float L = o.m_straight, C = o.curve();
    m_ice = laneIce( o, lines );
    // The ice outside the lanes: the infield out to the warm-up lane and the margin up to the boards, one sheet with the
    // lanes (the hall's own ice mesh is left out, so that nothing lies on top of anything).
    {
        MeshBuilder fill;
        auto        ring = [&]( float d0, float d1, float step )
        {
            for ( float t = 0.0f; t < o.lap() - 1e-3f; t += step )
            {
                const float t1 = std::min( t + step, o.lap() );
                const Vector3 a0 = ovalPoint( o, t, d0 ), b0 = ovalPoint( o, t1, d0 ), a1 = ovalPoint( o, t, d1 ), b1 = ovalPoint( o, t1, d1 );
                const Color   ice = { 206, 221, 240, 255 };
                const Vector2 ua = { -200.0f - t, d0 }, ub = { -200.0f - t1, d0 }, uc = { -200.0f - t1, d1 }, ud = { -200.0f - t, d1 };
                if ( Vector3Length( Vector3CrossProduct( a1 - a0, b1 - a0 ) ) > 1e-6f ) flatTriUv( fill, a0, b1, b0, ua, uc, ub, ice );
                if ( Vector3Length( Vector3CrossProduct( a1 - a0, b1 - a0 ) ) > 1e-6f ) flatTriUv( fill, a0, a1, b1, ua, ud, uc, ice );
            }
        };
        ring( -o.m_radius + 0.4f, -12.0f, 4.0f );
        ring( -12.0f, -5.0f, 2.0f );
        ring( 9.2f, 12.4f, 2.0f );
        m_iceFill = fill.build();
    }
    MeshBuilder props, lamps, signs;
    addOvalDetails( props, o, lines.empty() ? L - 10.0f : lines[0].m_t );
    m_towerAt = addTower( props, lamps, signs, o, lines.empty() ? L - 10.0f : lines[0].m_t );
    // The team benches in the infield by the home straight (as at the classic oval), in the club's colours.
    {
        const Color tents[] = { { 200, 40, 40, 255 }, { 30, 80, 170, 255 }, { 240, 120, 30, 255 }, { 245, 245, 245, 255 } };
        for ( int i = 0; i < 3; ++i )
        {
            const Vector3 at = { -30.0f + i * 14.0f, 0.0f, 8.5f };
            props.box( at + Vector3{ 0, 0.5f, 0 }, { 2.4f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.5f }, tents[( i + seed ) % 4] );
            props.box( at + Vector3{ 0, 1.25f, 0.5f }, { 2.4f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.8f }, scaleColor( tents[( i + seed ) % 4], 0.85f ) );
        }
    }
    m_coaches.clear();
    for ( float t : { L * 0.45f, L * 0.62f, L + C + L * 0.4f, L + C + L * 0.58f } )
        m_coaches.push_back( { ovalPoint( o, t, -6.2f ), ovalPoint( o, t, 4.0f ) } );
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    HallSpecS spec;
    spec.m_kind = site.m_hall;
    spec.m_rinkKind = RinkKindE::OVAL;
    spec.m_rink = rinkOf( RinkKindE::OVAL );
    spec.m_name = siteName( site );
    spec.m_seed = seed;
    spec.m_resort = resortIndex( site.m_resort );
    spec.m_boards = true;
    spec.m_iceMesh = false;
    spec.m_fill = site.m_fill;
    spec.m_night = night;
    spec.m_quality = quality;
    m_hall = std::make_unique<IceHall>();
    m_hall->build( spec );
}

void SkateVenue::unload()
{
    for ( Mesh *m : { &m_ice, &m_iceFill, &m_ground, &m_venueSnow, &m_props, &m_lamps, &m_trees, &m_signs, &m_clockLamps } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_ice = m_iceFill = m_ground = m_venueSnow = m_props = m_lamps = m_trees = m_signs = m_clockLamps = Mesh{};
    m_clockShown = -1;
    m_hall.reset();
    m_fans.unload();
    m_tv.unload();
}

void SkateVenue::buildTv( const OvalS &o, float tFinish, const std::string &name, bool cranes )
{
    // The wall where the plain screen stood: in the infield, facing the main stand across the home straight. The
    // cranes: one in the infield by the finish (its boom over the warm-up lane), one behind the fans of the first
    // curve; cameramen in both curves' infield and on a platform between the boards and the main stand; the
    // photographers kneel in that gap past the line.
    const float L = o.m_straight, C = o.curve();
    m_tv.wall( { 0.0f, 0.0f, -8.0f }, { 0.0f, 0.0f, 1.0f }, 12.0f, 3.2f, name );
    m_tv.crane( ovalPoint( o, tFinish + 6.0f, -10.0f ), 7.0f, ovalPoint( o, tFinish - 25.0f, 2.0f ) );
    if ( cranes ) m_tv.crane( ovalPoint( o, L + C * 0.5f, 18.0f ), 7.5f, ovalPoint( o, L + C * 0.5f, 2.0f ) );
    for ( float t : { L + C * 0.5f, 2.0f * L + C * 1.5f } )
        m_tv.cameraman( ovalPoint( o, t, -7.0f ), ovalPoint( o, t - 25.0f, 2.0f ) );
    m_tv.cameraman( ovalPoint( o, tFinish - 22.0f, 13.6f ), ovalPoint( o, tFinish - 50.0f, 2.0f ), 1.4f );
    for ( int i = 0; i < 4; ++i )
        m_tv.photographer( ovalPoint( o, tFinish + 3.0f + i * 1.6f, 13.3f + ( i % 2 ) * 0.5f ),
                           ovalPoint( o, tFinish - 30.0f, 2.0f ) );
    m_tv.avoid( m_trees );
    m_tv.build();
}

void SkateVenue::setClock( float seconds )
{
    // "M:SS.hh" in seven-segment digits on the timing tower's display, rebuilt only when a hundredth has gone by.
    if ( m_towerAt.y < 0.0f ) return;
    const int hundredths = std::clamp( static_cast<int>( std::max( seconds, 0.0f ) * 100.0f ), 0, 9 * 6000 + 5999 );
    if ( hundredths == m_clockShown ) return;
    m_clockShown = hundredths;
    const int           sec = hundredths / 100;
    const int           digits[5] = { sec / 60, ( sec % 60 ) / 10, sec % 10, ( hundredths / 10 ) % 10, hundredths % 10 };
    const unsigned char seg[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };   // gfedcba
    const Color         lit = { 255, 168, 40, 255 };
    MeshBuilder         lamps;
    for ( int i = 0; i < 5; ++i )
    {
        const float x = -0.95f + 0.45f * static_cast<float>( i ) + ( i >= 2 ? 0.1f : 0.0f ), w = 0.13f, h = 0.17f, y = 4.3f, z = -1.42f;
        const unsigned char m = seg[digits[i]];
        auto bar = [&]( float cx, float cy, float hw, float hh ) { lamps.box( m_towerAt + Vector3{ -( x + cx ), y + cy, z }, { hw, 0, 0 }, { 0, hh, 0 }, { 0, 0, 0.012f }, lit ); };
        if ( m & 0x01 ) bar( 0.0f, h, w, 0.025f );
        if ( m & 0x08 ) bar( 0.0f, -h, w, 0.025f );
        if ( m & 0x40 ) bar( 0.0f, 0.0f, w, 0.025f );
        if ( m & 0x20 ) bar( -w, h * 0.5f, 0.025f, h * 0.5f );
        if ( m & 0x02 ) bar( w, h * 0.5f, 0.025f, h * 0.5f );
        if ( m & 0x10 ) bar( -w, -h * 0.5f, 0.025f, h * 0.5f );
        if ( m & 0x04 ) bar( w, -h * 0.5f, 0.025f, h * 0.5f );
    }
    if ( m_clockLamps.vertexCount ) UnloadMesh( m_clockLamps );
    m_clockLamps = lamps.build();
}

void SkateVenue::draw( Renderer &r, const Figure &figure ) const
{
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_venueSnow, SurfaceE::SNOW );
    // The ice: glossy, flat, its lines in it. (The renderer's mirrored reflections go here once it has them.)
    r.draw( m_ice, SurfaceE::SHEET );
    if ( m_iceFill.vertexCount ) r.draw( m_iceFill, SurfaceE::SHEET );
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    if ( m_clockLamps.vertexCount ) r.draw( m_clockLamps, SurfaceE::GLOW );
    r.draw( m_trees, SurfaceE::TREE );
    m_fans.draw( r, figure );
    if ( m_hall ) m_hall->draw( r, figure );
    m_tv.draw( r );
}

}   // namespace coldgold
