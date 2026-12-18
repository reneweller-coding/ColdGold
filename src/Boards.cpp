/**
 * @file Boards.cpp
 * @brief The atlas's cells and the quads that carry them.
 * @author Rene Weller
 */
#include "Boards.h"

#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Atlas = 2048.0f;   ///< the atlas's size (pixels; tools/make_boards.py)
constexpr float Inset = 3.0f;      ///< the cells taken in by this much (pixels): their mipmaps keep to them

/** @brief The flags in the atlas, in Nations.cpp's order (the nations of the fields; not the guests after them). */
const char *const FlagCodes[] = { "GER", "AUT", "SLO", "ITA", "FRA", "NOR", "FIN", "SWE",
                                  "JPN", "SUI", "POL", "CZE", "USA", "CAN", "KOR", "CHN" };
constexpr int     Flags = static_cast<int>( sizeof( FlagCodes ) / sizeof( FlagCodes[0] ) );

/**
 * @param[in] x  the cell's left (pixels)
 * @param[in] y  its top
 * @param[in] w  its width
 * @param[in] h  its height
 * @return its texture coordinates, taken in a little
 */
Vector4 rect( float x, float y, float w, float h )
{
    return { ( x + Inset ) / Atlas, ( y + Inset ) / Atlas, ( x + w - Inset ) / Atlas, ( y + h - Inset ) / Atlas };
}

/**
 * @param[in] i  a number
 * @param[in] n  how many there are
 * @return it wrapped to 0 .. n - 1
 */
int wrap( int i, int n )
{
    return ( ( i % n ) + n ) % n;
}

/**
 * @param[in] h  a number
 * @return it well mixed
 */
unsigned mix( unsigned h )
{
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
}

}   // namespace

Vector4 signCell( SignE kind, int index )
{
    switch ( kind )
    {
    case SignE::SPONSOR:
    {
        const int i = wrap( index, SponsorCells );
        return rect( ( i % 4 ) * 512.0f, ( i / 4 ) * 128.0f, 512.0f, 128.0f );
    }
    case SignE::BANNER:
    {
        const int i = wrap( index, 8 );
        return rect( ( i % 2 ) * 1024.0f, 1024.0f + ( i / 2 ) * 128.0f, 1024.0f, 128.0f );
    }
    case SignE::FLAG:
    {
        const int i = wrap( index, Flags );
        return rect( ( i % 10 ) * 192.0f, 1536.0f + ( i / 10 ) * 128.0f, 192.0f, 128.0f );
    }
    default:
    {
        const int i = wrap( index, FanCells );
        return rect( ( i % 4 ) * 512.0f, 1792.0f + ( i / 4 ) * 128.0f, 512.0f, 128.0f );
    }
    }
}

Vector4 flagCell( const std::string &code )
{
    for ( int i = 0; i < Flags; ++i )
        if ( code == FlagCodes[i] ) return signCell( SignE::FLAG, i );
    return signCell( SignE::FLAG, 0 );
}

int venueSponsor( unsigned seed, int k )
{
    // A venue has its own few sponsors (seven of the boards, a name may come twice in other colours) that take turns
    // along its fences, as at a real race: not every board a different one.
    int picks[7];
    int n = 0;
    for ( unsigned t = 0; n < 7; ++t )
    {
        const int c = static_cast<int>( mix( seed * 2654435761U + t * 40503U + 17U ) % SponsorCells );
        bool      taken = false;
        for ( int j = 0; j < n; ++j ) taken = taken || picks[j] == c;
        if ( !taken ) picks[n++] = c;
    }
    return picks[wrap( k, 7 )];
}

void addSign( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 up, Vector4 cell, Color tint )
{
    // uv2.x: the cell's left and right summed, the shader's way to mirror it back on the far side.
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, up ) );
    const Vector2 flip = { cell.x + cell.z, 1.0f };
    const Vector3 p[4] = { a, b, b + up, a + up };
    const Vector2 uv[4] = { { cell.x, cell.w }, { cell.z, cell.w }, { cell.z, cell.y }, { cell.x, cell.y } };
    for ( int k : { 0, 1, 2, 0, 2, 3 } ) mb.vertex2( p[k], n, tint, uv[k], flip );
}

void addSignPart( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 up, Vector4 cell, float t0, float t1 )
{
    const float   u0 = cell.x + ( cell.z - cell.x ) * t0, u1 = cell.x + ( cell.z - cell.x ) * t1;
    const Vector3 n = Vector3Normalize( Vector3CrossProduct( b - a, up ) );
    const Vector2 flip = { cell.x + cell.z, 1.0f };
    const Vector3 p[4] = { a, b, b + up, a + up };
    const Vector2 uv[4] = { { u0, cell.w }, { u1, cell.w }, { u1, cell.y }, { u0, cell.y } };
    for ( int k : { 0, 1, 2, 0, 2, 3 } ) mb.vertex2( p[k], n, WHITE, uv[k], flip );
}

void addFlag( MeshBuilder &mb, Vector3 top, Vector3 along, float length, const std::string &code, float phase )
{
    // In strips from the hoist to the fly: folds across it that grow towards the fly, the fly sagging a little. Seen
    // from behind a flag is its mirror image, as a real one (no mirroring back: uv2.x 0).
    const Vector4 cell = flagCell( code );
    const Vector3 dir = Vector3Normalize( { along.x, 0.0f, along.z } );
    const Vector3 side = { -dir.z, 0.0f, dir.x };
    const float   height = length * 2.0f / 3.0f;
    constexpr int Strips = 6;
    auto          at = [&]( float t, float v )
    {
        const float fold = std::sin( phase + t * 7.5f ) * 0.07f * length * ( 0.25f + t );
        const float sag = 0.10f * length * t * t;
        return top + dir * ( t * length * ( 1.0f - 0.04f * std::fabs( std::sin( phase + t * 7.5f ) ) ) ) + side * fold -
               Vector3{ 0.0f, v * height + sag, 0.0f };
    };
    for ( int i = 0; i < Strips; ++i )
    {
        const float   t0 = static_cast<float>( i ) / Strips, t1 = static_cast<float>( i + 1 ) / Strips;
        const Vector3 p[4] = { at( t0, 1.0f ), at( t1, 1.0f ), at( t1, 0.0f ), at( t0, 0.0f ) };
        const float   u0 = cell.x + ( cell.z - cell.x ) * t0, u1 = cell.x + ( cell.z - cell.x ) * t1;
        const Vector2 uv[4] = { { u0, cell.w }, { u1, cell.w }, { u1, cell.y }, { u0, cell.y } };
        const Vector3 n = Vector3Normalize( Vector3CrossProduct( p[1] - p[0], p[3] - p[0] ) );
        for ( int k : { 0, 1, 2, 0, 2, 3 } ) mb.vertex2( p[k], n, WHITE, uv[k], { 0.0f, 1.0f } );
    }
}

}   // namespace coldgold
