/**
 * @file Puff.cpp
 * @brief Soft particles.
 * @author Rene Weller
 */
#include "Puff.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

/** @return the puff's picture: white, its opacity falling off softly from the middle (made on first use) */
const Texture2D &puffTexture()
{
    static Texture2D texture = {};
    if ( texture.id == 0 )
    {
        Image image = GenImageColor( 64, 64, BLANK );
        for ( int y = 0; y < 64; ++y )
            for ( int x = 0; x < 64; ++x )
            {
                const float dx = ( static_cast<float>( x ) + 0.5f ) / 32.0f - 1.0f, dy = ( static_cast<float>( y ) + 0.5f ) / 32.0f - 1.0f;
                const float r = std::sqrt( dx * dx + dy * dy );
                const float a = r >= 1.0f ? 0.0f : ( 1.0f - r * r ) * ( 1.0f - r * r );
                ImageDrawPixel( &image, x, y, { 255, 255, 255, static_cast<unsigned char>( a * 255.0f ) } );
            }
        texture = LoadTextureFromImage( image );
        UnloadImage( image );
        SetTextureFilter( texture, TEXTURE_FILTER_BILINEAR );
    }
    return texture;
}

}   // namespace

void beginPuffs()
{
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
}

void drawPuff( const Camera3D &camera, Vector3 pos, float size, Color color, Vector3 sunDir )
{
    // Against the light the spray lights up: the sun shining through it towards the camera.
    const Vector3 view = Vector3Normalize( pos - camera.position );
    const float   back = std::pow( std::max( 0.0f, Vector3DotProduct( view, sunDir ) ), 3.0f );
    const float   lift = 1.0f + 0.35f * back;
    const Color   c = { static_cast<unsigned char>( std::min( 255.0f, color.r * lift ) ),
                        static_cast<unsigned char>( std::min( 255.0f, color.g * lift ) ),
                        static_cast<unsigned char>( std::min( 255.0f, color.b * lift ) ),
                        static_cast<unsigned char>( std::min( 255.0f, color.a * ( 1.0f + 0.3f * back ) ) ) };
    DrawBillboard( camera, puffTexture(), pos, size, c );
}

void endPuffs()
{
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

}   // namespace coldgold
