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

/** @brief Every nation of the fields (Athletes.cpp); the first, Germany, is the players' own. */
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
    { "CAN", FlagE::LEAF, { { 216, 6, 33, 255 }, White, White }, { { 210, 20, 40, 255 }, White, { 30, 30, 34, 255 } } }
};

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
    { 12, { 210, 20, 40, 255 }, White, { 30, 30, 34, 255 }, White, { 210, 20, 40, 255 } } };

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
