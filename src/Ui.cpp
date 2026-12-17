/**
 * @file Ui.cpp
 * @brief Text and panels.
 * @author Rene Weller
 */
#include "Ui.h"

#include "Assets.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace coldgold
{

namespace
{

bool g_colorBlind = false;   ///< see setColorBlind()

}   // namespace

void setColorBlind( bool on )
{
    g_colorBlind = on;
}

bool colorBlind()
{
    return g_colorBlind;
}

Color goodColor()
{
    return g_colorBlind ? Color{ 96, 186, 255, 255 } : Color{ 80, 220, 120, 255 };
}

Color warnColor()
{
    return g_colorBlind ? Color{ 240, 228, 66, 255 } : Color{ 250, 190, 50, 255 };
}

Color badColor()
{
    return g_colorBlind ? Color{ 236, 110, 20, 255 } : Color{ 240, 80, 70, 255 };
}

void Ui::init()
{
    int                  size = 0;
    const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &size );
    std::vector<int>     cps;
    for ( int c = 32; c < 127; ++c ) cps.push_back( c );
    for ( int c = 0xA0; c <= 0xFF; ++c ) cps.push_back( c );     // Latin-1: umlauts and the names of the field
    for ( int c = 0x100; c <= 0x17F; ++c ) cps.push_back( c );   // Latin Extended-A: the Czech, Polish, Slovene names
    for ( int c : { 0x2013, 0x2212, 0x2026, 0x2039, 0x203A, 0x2248 } ) cps.push_back( c );
    if ( data && size > 0 )
    {
        m_font = LoadFontFromMemory( ".ttf", data, size, 72, cps.data(), static_cast<int>( cps.size() ) );
        GenTextureMipmaps( &m_font.texture );
        SetTextureFilter( m_font.texture, TEXTURE_FILTER_TRILINEAR );
        m_loaded = m_font.texture.id > 0;
    }
    if ( !m_loaded ) m_font = GetFontDefault();
}

void Ui::shutdown()
{
    if ( m_loaded ) UnloadFont( m_font );
    m_loaded = false;
}

namespace
{

int g_hudScale = 100;   ///< the option "HUD size" (%)

}   // namespace

float Ui::scale()
{
    return GetScreenHeight() / 800.0f * static_cast<float>( g_hudScale ) / 100.0f;
}

float Ui::menuScale()
{
    return GetScreenHeight() / 800.0f * std::min( static_cast<float>( g_hudScale ), 110.0f ) / 100.0f;
}

void Ui::setHudScale( int percent )
{
    g_hudScale = std::clamp( percent, 90, 130 );
}

int Ui::hudScale()
{
    return g_hudScale;
}

float Ui::width( const std::string &text, float size ) const
{
    return MeasureTextEx( m_font, text.c_str(), size, 0.0f ).x;
}

void Ui::text( const std::string &text, float x, float y, float size, Color color, AlignE align, bool shadow ) const
{
    if ( align != AlignE::LEFT )
    {
        const float w = width( text, size );
        x -= align == AlignE::CENTER ? w * 0.5f : w;
    }
    if ( shadow )
    {
        const float o = std::max( 1.0f, size * 0.05f );
        DrawTextEx( m_font, text.c_str(), { x + o, y + o }, size, 0.0f,
                    { 0, 0, 0, static_cast<unsigned char>( color.a * 0.55f ) } );
    }
    DrawTextEx( m_font, text.c_str(), { x, y }, size, 0.0f, color );
}

void Ui::panel( Rectangle r, Color fill ) const
{
    DrawRectangleRounded( r, 0.18f, 8, fill );
}

void drawReplayBadge( const Ui &ui, const std::string &hint )
{
    // The broadcast's replay tag at the top, in its look (Broadcast.h; its bug in the corner says it too): the gold
    // box with the rewind sign, the word on the night-blue glass, the slow motion under it in gold.
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string word = L( "WIEDERHOLUNG", "REPLAY" ), slow = L( "Zeitlupe", "slow motion" );
    const float       tw = std::max( ui.width( word, 28 * s ), ui.width( slow, 16 * s ) ) + 34 * s;
    const float       bw = 50 * s, bh = 58 * s, x = w * 0.5f - ( bw + tw ) * 0.5f, y = 22 * s;
    const Color       navy = { 16, 22, 34, 255 };
    ui.panel( { x + bw - 8 * s, y, tw + 8 * s, bh }, { 10, 18, 34, 210 } );
    DrawRectangleRec( { x, y, bw, bh }, { 255, 196, 40, 255 } );
    for ( int k = 0; k < 2; ++k )
    {
        const float tx = x + 12 * s + static_cast<float>( k ) * 12 * s, ty = y + bh * 0.5f;
        DrawTriangle( { tx, ty }, { tx + 14 * s, ty + 11 * s }, { tx + 14 * s, ty - 11 * s }, navy );
    }
    ui.text( word, x + bw + 16 * s, y + 5 * s, 28 * s, { 250, 250, 252, 255 }, AlignE::LEFT, false );
    ui.text( slow, x + bw + 16 * s, y + 35 * s, 16 * s, { 255, 196, 40, 255 }, AlignE::LEFT, false );
    ui.text( hint, w * 0.5f, h - 46 * s, 22 * s, { 190, 200, 215, 255 }, AlignE::CENTER );
}

std::string number( float v, int decimals, bool sign )
{
    char buf[64];
    // What rounds to zero is zero (no "-0,0").
    if ( std::fabs( v ) < 0.5f * std::pow( 10.0f, static_cast<float>( -decimals ) ) ) v = 0.0f;
    std::snprintf( buf, sizeof( buf ), sign ? "%+.*f" : "%.*f", decimals, v );
    std::string s = buf;
    if ( language() == LangE::DE )
        for ( char &c : s )
            if ( c == '.' ) c = ',';
    // A real minus sign.
    if ( !s.empty() && s[0] == '-' ) s = "\xE2\x88\x92" + s.substr( 1 );
    return s;
}

}   // namespace coldgold
