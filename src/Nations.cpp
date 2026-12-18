/**
 * @file Nations.cpp
 * @brief The nations' flags and colours.
 * @author Rene Weller
 */
#include "Nations.h"

#include "MathUtil.h"

#include <algorithm>
#include <map>

namespace coldgold
{

namespace
{

constexpr Color White = { 246, 246, 248, 255 };

/**
 * @brief Every nation of the fields (Athletes.cpp, the single sports' own lists); the first, Germany, is the players' own.
 *        Appended only: the crowd keeps the index of a fan's nation (the first sixteen, fanNationCount()).
 */
const NationS Nations[] = {
    { "GER",
      FlagE::BANDS,
      { { 22, 22, 24, 255 }, { 221, 0, 0, 255 }, { 255, 206, 0, 255 } },
      { { 34, 34, 38, 255 }, { 250, 200, 30, 255 }, { 24, 24, 28, 255 } } },
    { "AUT",
      FlagE::BANDS,
      { { 200, 16, 46, 255 }, White, { 200, 16, 46, 255 } },
      { { 200, 30, 45, 255 }, White, { 120, 15, 25, 255 } } },
    { "SLO",
      FlagE::BANDS,
      { White, { 0, 92, 175, 255 }, { 237, 28, 36, 255 } },
      { { 20, 80, 170, 255 }, White, { 14, 40, 96, 255 } } },
    { "ITA",
      FlagE::PALES,
      { { 0, 146, 70, 255 }, White, { 206, 43, 55, 255 } },
      { { 30, 90, 190, 255 }, White, { 20, 50, 110, 255 } } },
    { "FRA",
      FlagE::PALES,
      { { 0, 35, 149, 255 }, White, { 237, 41, 57, 255 } },
      { { 20, 50, 150, 255 }, White, { 15, 25, 80, 255 } } },
    { "NOR",
      FlagE::CROSS,
      { { 186, 12, 47, 255 }, White, { 0, 32, 91, 255 } },
      { { 190, 20, 45, 255 }, White, { 20, 35, 90, 255 } } },
    { "FIN",
      FlagE::CROSS,
      { White, { 0, 47, 108, 255 }, { 0, 47, 108, 255 } },
      { { 20, 60, 140, 255 }, White, { 15, 35, 80, 255 } } },
    { "SWE",
      FlagE::CROSS,
      { { 0, 106, 167, 255 }, { 254, 204, 0, 255 }, { 254, 204, 0, 255 } },
      { { 0, 95, 160, 255 }, { 254, 204, 0, 255 }, { 10, 45, 90, 255 } } },
    { "JPN", FlagE::DISC, { White, { 188, 0, 45, 255 }, White }, { { 200, 20, 50, 255 }, White, { 60, 60, 70, 255 } } },
    { "SUI",
      FlagE::SWISS,
      { { 218, 41, 28, 255 }, White, White },
      { { 215, 35, 35, 255 }, White, { 100, 20, 20, 255 } } },
    { "POL",
      FlagE::HALVES,
      { White, { 220, 20, 60, 255 }, White },
      { { 240, 240, 244, 255 }, { 215, 25, 50, 255 }, { 150, 20, 35, 255 } } },
    { "CZE",
      FlagE::WEDGE,
      { White, { 215, 20, 26, 255 }, { 17, 69, 126, 255 } },
      { { 25, 70, 150, 255 }, { 215, 20, 26, 255 }, { 20, 40, 90, 255 } } },
    { "USA",
      FlagE::STRIPES,
      { { 178, 34, 52, 255 }, White, { 60, 59, 110, 255 } },
      { { 30, 40, 90, 255 }, { 200, 30, 45, 255 }, { 20, 25, 55, 255 } } },
    { "CAN", FlagE::LEAF, { { 216, 6, 33, 255 }, White, White }, { { 210, 20, 40, 255 }, White, { 30, 30, 34, 255 } } },
    { "KOR",
      FlagE::TAEGUK,
      { White, { 205, 46, 58, 255 }, { 0, 71, 160, 255 } },
      { { 242, 242, 246, 255 }, { 0, 71, 160, 255 }, { 20, 32, 80, 255 } } },
    { "CHN",
      FlagE::STARS,
      { { 238, 28, 37, 255 }, { 255, 222, 0, 255 }, { 238, 28, 37, 255 } },
      { { 210, 25, 30, 255 }, { 255, 205, 0, 255 }, { 130, 15, 20, 255 } } },
    // The guests: nations of single sports' fields (skating, ski cross, ski mountaineering, curling), no fans of theirs.
    { "NED",
      FlagE::BANDS,
      { { 174, 28, 40, 255 }, White, { 33, 70, 139, 255 } },
      { { 240, 110, 20, 255 }, White, { 200, 80, 10, 255 } } },
    { "HUN",
      FlagE::BANDS,
      { { 205, 42, 62, 255 }, White, { 67, 111, 77, 255 } },
      { { 200, 40, 55, 255 }, White, { 40, 95, 60, 255 } } },
    { "SVK",
      FlagE::SHIELD,
      { White, { 11, 78, 162, 255 }, { 238, 28, 37, 255 } },
      { { 20, 70, 160, 255 }, White, { 200, 30, 40, 255 } } },
    { "ESP",
      FlagE::WIDE,
      { { 170, 21, 27, 255 }, { 241, 191, 0, 255 }, { 170, 21, 27, 255 } },
      { { 200, 28, 36, 255 }, { 250, 200, 30, 255 }, { 90, 20, 24, 255 } } },
    { "AND",
      FlagE::CREST,
      { { 16, 6, 159, 255 }, { 254, 223, 0, 255 }, { 213, 0, 50, 255 } },
      { { 30, 60, 160, 255 }, { 250, 210, 40, 255 }, { 200, 30, 40, 255 } } },
    { "GBR",
      FlagE::UNION,
      { { 1, 33, 105, 255 }, White, { 200, 16, 46, 255 } },
      { { 30, 40, 100, 255 }, { 210, 30, 40, 255 }, { 20, 25, 60, 255 } } },
    { "AUS",
      FlagE::ENSIGN,
      { { 1, 33, 105, 255 }, White, { 228, 0, 43, 255 } },
      { { 0, 120, 60, 255 }, { 255, 200, 30, 255 }, { 0, 70, 40, 255 } } }
};

constexpr int FanNations = 16;   ///< the fields' own nations, Germany .. China: their fans come to the venues

/** @brief The team suits, in the order of Nations. */
const SuitDesignS Designs[] = {
    // GER: black, a chevron of gold with red along it.
    { 1, { 34, 34, 38, 255 }, { 250, 200, 30, 255 }, { 24, 24, 28, 255 }, { 221, 0, 0, 255 }, { 34, 34, 38, 255 } },
    // AUT: red, a white band round the chest and the arms.
    { 2, { 200, 30, 45, 255 }, White, { 120, 15, 25, 255 }, White, { 200, 30, 45, 255 } },
    // SLO: blue, a white sash edged in red.
    { 3, { 20, 80, 170, 255 }, White, { 14, 40, 96, 255 }, { 237, 28, 36, 255 }, White },
    // ITA: azure, white side panels piped in green.
    { 4, { 30, 100, 200, 255 }, White, { 20, 50, 110, 255 }, { 0, 146, 70, 255 }, { 30, 100, 200, 255 } },
    // FRA: navy, the tricolour's pales on the chest.
    { 5, { 24, 40, 110, 255 }, { 0, 85, 200, 255 }, { 15, 25, 80, 255 }, { 237, 41, 57, 255 }, White },
    // NOR: red, the white cross with the blue inside.
    { 6, { 190, 20, 45, 255 }, White, { 20, 35, 90, 255 }, { 0, 32, 91, 255 }, { 190, 20, 45, 255 } },
    // FIN: white, the blue cross.
    { 6, { 240, 240, 244, 255 }, { 0, 47, 108, 255 }, { 15, 35, 80, 255 }, { 0, 47, 108, 255 }, White },
    // SWE: blue, the yellow cross.
    { 6, { 0, 95, 160, 255 }, { 254, 204, 0, 255 }, { 10, 45, 90, 255 }, { 254, 204, 0, 255 }, { 0, 95, 160, 255 } },
    // JPN: white, the red disc, red sleeves.
    { 7, { 244, 244, 246, 255 }, { 188, 0, 45, 255 }, { 60, 60, 70, 255 }, { 188, 0, 45, 255 }, White },
    // SUI: red, the white cross.
    { 8, { 215, 35, 35, 255 }, White, { 100, 20, 20, 255 }, White, { 215, 35, 35, 255 } },
    // POL: white above, red below.
    { 9, White, { 215, 25, 50, 255 }, { 150, 20, 35, 255 }, { 215, 25, 50, 255 }, White },
    // CZE: white above, red below, the blue wedge.
    { 10, White, { 215, 20, 26, 255 }, { 20, 40, 90, 255 }, { 17, 69, 126, 255 }, { 17, 69, 126, 255 } },
    // USA: navy, red and white stripes on the arms and legs.
    { 11, { 30, 40, 90, 255 }, { 200, 30, 45, 255 }, { 20, 25, 55, 255 }, White, { 30, 40, 90, 255 } },
    // CAN: red, a white yoke and white sides.
    { 12, { 210, 20, 40, 255 }, White, { 30, 30, 34, 255 }, White, { 210, 20, 40, 255 } },
    // KOR: white, a blue sash edged in red, navy legs.
    { 3, { 242, 242, 246, 255 }, { 0, 71, 160, 255 }, { 20, 32, 80, 255 }, { 205, 46, 58, 255 }, White },
    // CHN: red, a chevron of gold.
    { 1, { 210, 25, 30, 255 }, { 255, 205, 0, 255 }, { 130, 15, 20, 255 }, { 255, 205, 0, 255 }, { 210, 25, 30, 255 } },
    // NED: orange, a white band edged in blue.
    { 2, { 240, 110, 20, 255 }, White, { 30, 40, 90, 255 }, { 33, 70, 139, 255 }, { 240, 110, 20, 255 } },
    // HUN: red, white side panels piped in green, green legs.
    { 4, { 200, 40, 55, 255 }, White, { 40, 95, 60, 255 }, { 67, 111, 77, 255 }, { 200, 40, 55, 255 } },
    // SVK: white, a blue band edged in red.
    { 2, White, { 11, 78, 162, 255 }, { 20, 40, 90, 255 }, { 238, 28, 37, 255 }, White },
    // ESP: red, a yellow band.
    { 2, { 200, 28, 36, 255 }, { 250, 200, 30, 255 }, { 90, 20, 24, 255 }, { 250, 200, 30, 255 }, { 200, 28, 36, 255 } },
    // AND: blue, the pales in yellow and red.
    { 5, { 30, 60, 160, 255 }, { 250, 210, 40, 255 }, { 20, 30, 90, 255 }, { 213, 0, 50, 255 }, { 30, 60, 160, 255 } },
    // GBR: navy, a red chevron edged in white.
    { 1, { 30, 40, 100, 255 }, { 210, 30, 40, 255 }, { 20, 25, 60, 255 }, White, { 30, 40, 100, 255 } },
    // AUS: green, gold side panels.
    { 4, { 0, 120, 60, 255 }, { 255, 200, 30, 255 }, { 0, 70, 40, 255 }, { 255, 200, 30, 255 }, { 0, 120, 60, 255 } } };

static_assert( sizeof( Nations ) / sizeof( Nations[0] ) == sizeof( Designs ) / sizeof( Designs[0] ), "a suit for every nation" );

/**
 * @brief Whether a point lies in a star.
 * @param[in] x       the point, across
 * @param[in] y       ... down
 * @param[in] cx      the star's middle, across
 * @param[in] cy      ... down
 * @param[in] r       its outer radius (to the tips)
 * @param[in] points  its tips
 * @param[in] inner   its inner radius (to the notches) against the outer
 * @param[in] tip     the direction of one tip (rad; 0 across, -Pi / 2 up)
 * @return inside
 */
bool inStar( float x, float y, float cx, float cy, float r, int points, float inner, float tip )
{
    const float dx = x - cx, dy = y - cy, d = std::hypot( dx, dy );
    if ( d >= r ) return false;
    // Folded into half a point: from the tip (r, 0) to the notch at half a sector; inside on the middle's side of that edge.
    const float sector = 2.0f * Pi / static_cast<float>( points );
    const float t = std::fabs( std::remainder( std::atan2( dy, dx ) - tip, sector ) );
    const float bx = r * inner * std::cos( sector * 0.5f ), by = r * inner * std::sin( sector * 0.5f );
    const float px = d * std::cos( t ), py = d * std::sin( t );
    return ( bx - r ) * py - by * ( px - r ) > 0.0f;
}

/**
 * @brief The Union Flag's colour at a point: the red cross edged in white over the saltires, the red one offset (in the
 *        upper hoist the broad white lies above it, the four turning like a pinwheel).
 * @param[in] x      across from the middle (-halfW .. halfW, in half heights)
 * @param[in] y      down from the middle (-1 .. 1)
 * @param[in] halfW  half the field's width against half its height
 * @param[in] c      blue, white, red
 * @return the colour there
 */
Color unionAt( float x, float y, float halfW, const Color *c )
{
    constexpr float U = 1.0f / 15.0f;   // the flag's own unit: thirty to its height
    if ( std::fabs( x ) < 3.0f * U || std::fabs( y ) < 3.0f * U ) return c[2];
    if ( std::fabs( x ) < 5.0f * U || std::fabs( y ) < 5.0f * U ) return c[1];
    // The diagonal of this quarter, towards its corner; the side across it (positive: clockwise as seen).
    const float cx = x < 0.0f ? -halfW : halfW, cy = y < 0.0f ? -1.0f : 1.0f, n = std::hypot( cx, cy );
    const float side = ( cx * y - cy * x ) / n;
    if ( side < 0.0f && side > -2.0f * U ) return c[2];
    if ( std::fabs( side ) < 3.0f * U ) return c[1];
    return c[0];
}

/**
 * @brief A shield: square above, round below.
 * @param[in] dx   across from its middle line
 * @param[in] dy   down from its top
 * @param[in] hw   half its width
 * @param[in] h    its height
 * @return inside
 */
bool inShield( float dx, float dy, float hw, float h )
{
    if ( dy < 0.0f || dy > h || std::fabs( dx ) > hw ) return false;
    const float knee = h * 0.55f;
    if ( dy < knee ) return true;
    const float ex = dx / hw, ey = ( dy - knee ) / ( h - knee );
    return ex * ex + ey * ey < 1.0f;
}

/**
 * @brief The flag's colour at a point.
 * @param[in] n  the nation
 * @param[in] u  across, 0 at the hoist .. 1 at the fly
 * @param[in] v  down, 0 at the top .. 1 at the bottom
 * @return the colour there
 */
Color flagAt( const NationS &n, float u, float v )
{
    const Color *c = n.m_colors;
    // In units of a 3:2 flag (x 0..3, y 0..2) for the shapes that keep their proportions.
    const float x = u * 3.0f, y = v * 2.0f;
    switch ( n.m_flag )
    {
    case FlagE::BANDS: return v < 1.0f / 3.0f ? c[0] : v < 2.0f / 3.0f ? c[1] : c[2];
    case FlagE::PALES: return u < 1.0f / 3.0f ? c[0] : u < 2.0f / 3.0f ? c[1] : c[2];
    case FlagE::CROSS:
    {
        // The Nordic cross of a 22 x 16 flag: its upright at 8, two units wide, the inner one half as wide.
        const float fx = u * 22.0f, fy = v * 16.0f;
        const float d = std::min( std::fabs( fx - 8.0f ), std::fabs( fy - 8.0f ) );
        return d < 1.0f ? c[2] : d < 2.0f ? c[1] : c[0];
    }
    case FlagE::DISC: return std::hypot( x - 1.5f, y - 1.0f ) < 0.6f ? c[1] : c[0];
    case FlagE::SWISS:
    {
        const float dx = std::fabs( x - 1.5f ), dy = std::fabs( y - 1.0f );
        return ( dx < 0.18f && dy < 0.6f ) || ( dy < 0.18f && dx < 0.6f ) ? c[1] : c[0];
    }
    case FlagE::HALVES: return v < 0.5f ? c[0] : c[1];
    case FlagE::WEDGE:
        if ( x < 1.5f * ( 1.0f - std::fabs( v - 0.5f ) * 2.0f ) ) return c[2];
        return v < 0.5f ? c[0] : c[1];
    case FlagE::STRIPES:
    {
        // Thirteen stripes, the canton over seven of them with rows of small stars.
        if ( u < 0.4f && v < 7.0f / 13.0f )
        {
            const float sx = u / 0.4f * 6.0f, sy = v / ( 7.0f / 13.0f ) * 5.0f;
            const float dx = sx - std::floor( sx ) - 0.5f, dy = sy - std::floor( sy ) - 0.5f;
            return dx * dx + dy * dy < 0.06f ? c[1] : c[2];
        }
        return static_cast<int>( v * 13.0f ) % 2 == 0 ? c[0] : c[1];
    }
    case FlagE::LEAF:
    {
        if ( u < 0.25f || u > 0.75f ) return c[0];
        // A maple leaf, roughly: five lobes above a short stem.
        const float dx = x - 1.5f, dy = 1.0f - y + 0.08f;
        const float a = std::atan2( dy, dx ), r = std::hypot( dx, dy );
        const float lobes = 0.30f + 0.17f * std::pow( std::fabs( std::cos( ( a - Pi * 0.5f ) * 2.5f ) ), 3.0f );
        const bool  leaf = r < lobes && dy > -0.22f;
        const bool  stem = std::fabs( dx ) < 0.025f && dy < 0.0f && dy > -0.42f;
        return leaf || stem ? c[0] : c[1];
    }
    case FlagE::TAEGUK:
    {
        // The circle half the flag's height across, its parts divided along the diagonal from the upper hoist: red above,
        // blue below, the red swelling down on the hoist's side and the blue up on the fly's (two small circles on the
        // diagonal). The trigrams on the diagonals, a quarter of the height from the circle: three bars each, a sixth of
        // the height deep, broken in the middle where the trigram says so.
        const float   px = x - 1.5f, py = y - 1.0f;
        const float   len = std::hypot( 3.0f, 2.0f );
        const Vector2 d1 = { 3.0f / len, 2.0f / len }, d2 = { 3.0f / len, -2.0f / len };
        if ( px * px + py * py < 0.25f )
        {
            const float ax = px + 0.25f * d1.x, ay = py + 0.25f * d1.y;   // the hoist's small circle
            const float bx = px - 0.25f * d1.x, by = py - 0.25f * d1.y;   // the fly's
            if ( ax * ax + ay * ay < 0.0625f ) return c[1];
            if ( bx * bx + by * by < 0.0625f ) return c[2];
            return d1.x * py - d1.y * px < 0.0f ? c[1] : c[2];
        }
        constexpr Color Black = { 18, 18, 20, 255 };
        // Upper hoist: three whole bars (geon); lower fly: three broken (gon); upper fly: broken, whole, broken (gam);
        // lower hoist: whole, broken, whole (ri).
        const float along1 = px * d1.x + py * d1.y, across1 = px * d1.y - py * d1.x;
        const float along2 = px * d2.x + py * d2.y, across2 = px * d2.y - py * d2.x;
        const bool  first = std::fabs( along1 ) > std::fabs( along2 );
        const float along = first ? along1 : along2, across = first ? across1 : across2;
        const float s = std::fabs( along ) - 0.75f;
        if ( s < 0.0f || s > 1.0f / 3.0f || std::fabs( across ) > 0.25f ) return c[0];
        const int bar = static_cast<int>( s / 0.125f );
        if ( s - static_cast<float>( bar ) * 0.125f > 1.0f / 12.0f ) return c[0];   // the gap between two bars
        bool broken = false;
        if ( first )
            broken = along > 0.0f;   // gon below the fly, geon above the hoist
        else
            broken = along > 0.0f ? bar != 1 : bar == 1;   // gam above the fly, ri below the hoist
        if ( broken && std::fabs( across ) < 1.0f / 48.0f ) return c[0];
        return Black;
    }
    case FlagE::STARS:
    {
        // On a field of 30 x 20: the large star at 5, 5 (radius 3), the four small ones (radius 1) round it, each with a
        // tip towards its middle.
        const float fx = u * 30.0f, fy = v * 20.0f;
        if ( inStar( fx, fy, 5.0f, 5.0f, 3.0f, 5, 0.382f, -Pi * 0.5f ) ) return c[1];
        const float small[4][2] = { { 10.0f, 2.0f }, { 12.0f, 4.0f }, { 12.0f, 7.0f }, { 10.0f, 9.0f } };
        for ( const auto &p : small )
            if ( inStar( fx, fy, p[0], p[1], 1.0f, 5, 0.382f, std::atan2( 5.0f - p[1], 5.0f - p[0] ) ) ) return c[1];
        return c[0];
    }
    case FlagE::WIDE: return v < 0.25f || v >= 0.75f ? c[0] : c[1];
    case FlagE::SHIELD:
    {
        // The arms towards the hoist: a white-edged red shield, the white double cross on three blue hills.
        const float top = 0.5f, h = 1.05f, hw = 0.4f, dx = x - 1.0f, dy = y - top;
        if ( inShield( dx, dy, hw, h ) )
        {
            if ( !inShield( dx, dy - 0.05f, hw - 0.05f, h - 0.1f ) ) return White;
            const float hill = std::min( { std::hypot( dx, dy - h * 0.95f ) - h * 0.24f,
                                           std::hypot( dx - 0.2f, dy - h * 1.02f ) - h * 0.2f,
                                           std::hypot( dx + 0.2f, dy - h * 1.02f ) - h * 0.2f } );
            if ( hill < 0.0f ) return c[1];
            const bool upright = std::fabs( dx ) < 0.045f && dy > h * 0.12f;
            const bool upper = std::fabs( dy - h * 0.3f ) < 0.04f && std::fabs( dx ) < 0.17f;
            const bool lower = std::fabs( dy - h * 0.5f ) < 0.045f && std::fabs( dx ) < 0.25f;
            return upright || upper || lower ? White : c[2];
        }
        return v < 1.0f / 3.0f ? c[0] : v < 2.0f / 3.0f ? c[1] : c[2];
    }
    case FlagE::CREST:
    {
        // The pales 8 : 9 : 8, in the middle the crest: a quartered shield in a golden frame.
        const float dx = x - 1.5f, dy = y - 0.62f, hw = 0.27f, h = 0.78f;
        if ( inShield( dx, dy, hw, h ) )
        {
            constexpr Color Gold = { 196, 140, 20, 255 };
            if ( !inShield( dx, dy - 0.04f, hw - 0.04f, h - 0.08f ) ) return Gold;
            const bool  right = dx > 0.0f, lower = dy > h * 0.48f;
            const float pale = std::fmod( ( dx + hw ) / ( hw * 2.0f ) * 9.0f, 2.0f );
            if ( !right && !lower ) return std::hypot( dx + hw * 0.5f, dy - h * 0.26f ) < 0.08f ? c[1] : c[2];   // the mitre
            if ( right != lower ) return pale < 1.0f ? c[2] : c[1];                                      // the pales
            return std::fabs( dy - h * 0.66f ) < 0.035f && std::fabs( dx - hw * 0.5f ) < 0.1f ? c[2] : c[1];   // the cows
        }
        return u < 0.32f ? c[0] : u < 0.68f ? c[1] : c[2];
    }
    case FlagE::UNION: return unionAt( x - 1.5f, y - 1.0f, 1.5f, c );
    case FlagE::ENSIGN:
    {
        // The Union Flag in the upper hoist; the Commonwealth Star under it; the Southern Cross on the fly (as on the
        // 2 : 1 flag, by its fractions).
        if ( u < 0.5f && v < 0.5f ) return unionAt( ( u * 4.0f - 1.0f ) * 1.5f, v * 4.0f - 1.0f, 1.5f, c );
        if ( inStar( x, y, 0.75f, 1.5f, 0.3f, 7, 0.444f, -Pi * 0.5f ) ) return c[1];
        const float cross[4][2] = { { 0.75f, 0.8333f }, { 0.75f, 0.1667f }, { 0.6389f, 0.4083f }, { 0.8653f, 0.3653f } };
        for ( const auto &p : cross )
            if ( inStar( x, y, p[0] * 3.0f, p[1] * 2.0f, 0.143f, 7, 0.444f, -Pi * 0.5f ) ) return c[1];
        if ( inStar( x, y, 0.8f * 3.0f, 0.5625f * 2.0f, 0.083f, 5, 0.42f, -Pi * 0.5f ) ) return c[1];
        return c[0];
    }
    }
    return c[0];
}

}   // namespace

const NationS &nation( const std::string &code )
{
    for ( const NationS &n : Nations )
        if ( code == n.m_code ) return n;
    return Nations[0];
}

const SuitDesignS &suitDesign( const std::string &code )
{
    for ( size_t i = 0; i < sizeof( Nations ) / sizeof( Nations[0] ); ++i )
        if ( code == Nations[i].m_code ) return Designs[i];
    return Designs[0];
}

int suitLayout( const std::string &code )
{
    if ( code.empty() ) return 0;
    for ( size_t i = 0; i < sizeof( Nations ) / sizeof( Nations[0] ); ++i )
        if ( code == Nations[i].m_code ) return Designs[i].m_layout;
    unsigned h = 7u;
    for ( char ch : code ) h = h * 31u + static_cast<unsigned char>( ch );
    return 1 + static_cast<int>( h % 12u );
}

Color suitAccent( const std::string &code )
{
    for ( size_t i = 0; i < sizeof( Nations ) / sizeof( Nations[0] ); ++i )
        if ( code == Nations[i].m_code ) return Designs[i].m_accent;
    return White;
}

int nationCount()
{
    return static_cast<int>( sizeof( Nations ) / sizeof( Nations[0] ) );
}

int fanNationCount()
{
    return std::min( FanNations, nationCount() );
}

const NationS &nationAt( int i )
{
    return Nations[std::clamp( i, 0, nationCount() - 1 )];
}

void paintFlag( Image &image, Rectangle area, const std::string &code )
{
    const NationS &n = nation( code );
    const int      x0 = static_cast<int>( area.x ), y0 = static_cast<int>( area.y );
    const int      w = static_cast<int>( area.width ), h = static_cast<int>( area.height );
    if ( w <= 0 || h <= 0 ) return;
    Color *pixels = static_cast<Color *>( image.data );
    for ( int j = 0; j < h; ++j )
        for ( int i = 0; i < w; ++i )
        {
            const int px = x0 + i, py = y0 + j;
            if ( px < 0 || py < 0 || px >= image.width || py >= image.height ) continue;
            // Four looks a pixel: the round and slanted edges stay smooth.
            int r = 0, g = 0, b = 0;
            for ( int s = 0; s < 4; ++s )
            {
                const float u =
                    ( static_cast<float>( i ) + 0.25f + 0.5f * static_cast<float>( s % 2 ) ) / static_cast<float>( w );
                const float v =
                    ( static_cast<float>( j ) + 0.25f + 0.5f * static_cast<float>( s / 2 ) ) / static_cast<float>( h );
                const Color c = flagAt( n, u, v );
                r += c.r;
                g += c.g;
                b += c.b;
            }
            pixels[py * image.width + px] = { static_cast<unsigned char>( r / 4 ), static_cast<unsigned char>( g / 4 ),
                                              static_cast<unsigned char>( b / 4 ), 255 };
        }
}

const Texture2D &flagTexture( const std::string &code )
{
    static std::map<std::string, Texture2D> cache;
    const std::string                       key = nation( code ).m_code;
    auto                                    it = cache.find( key );
    if ( it != cache.end() ) return it->second;
    Image image = GenImageColor( 144, 96, WHITE );
    paintFlag( image, { 0.0f, 0.0f, 144.0f, 96.0f }, key );
    Texture2D t = LoadTextureFromImage( image );
    UnloadImage( image );
    GenTextureMipmaps( &t );
    SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
    return cache.emplace( key, t ).first->second;
}

}   // namespace coldgold
