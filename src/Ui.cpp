/**
 * @file Ui.cpp
 * @brief Text and panels.
 * @author Rene Weller
 */
#include "Ui.h"

#include "Assets.h"
#include "Lang.h"
#include "ResultBoard.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>

namespace coldgold
{

namespace
{

bool g_colorBlind = false;   ///< see setColorBlind()

/** @return the file COLDGOLD_FIT_LOG names: every text wider than the panel under it goes there once (null: no log) */
const char *fitLog()
{
    static const char *path = std::getenv( "COLDGOLD_FIT_LOG" );
    return path && *path ? path : nullptr;
}

Rectangle g_panels[24] = {};   ///< the panels drawn last (only with the log)
int       g_panelNext = 0;     ///< ... the next one's place

std::vector<Rectangle> g_drawn;   ///< the panels since the last takePanels()

/**
 * @brief Notes a text that sticks out of the panel it stands on (or out of the window).
 * @param[in] text  the text
 * @param[in] r     where it is drawn
 */
void noteFit( const std::string &text, Rectangle r )
{
    float     over = std::max( -r.x, r.x + r.width - static_cast<float>( GetScreenWidth() ) );
    Rectangle on = {};
    // The panel drawn last under the text's middle is the one it stands on.
    const Vector2 mid = { r.x + 0.5f * r.width, r.y + 0.5f * r.height };
    for ( int i = 0; i < 24 && on.width <= 0.0f; ++i )
    {
        const Rectangle &p = g_panels[( g_panelNext + 23 - i ) % 24];
        if ( p.width > 0.0f && CheckCollisionPointRec( mid, p ) ) on = p;
    }
    if ( on.width > 0.0f ) over = std::max( { over, on.x - r.x, r.x + r.width - ( on.x + on.width ) } );
    if ( over < 2.0f ) return;
    static std::set<std::string> seen;
    if ( !seen.insert( text ).second ) return;
    if ( FILE *f = std::fopen( fitLog(), "ab" ) )
    {
        std::fprintf( f, "%s\t%dx%d\t%.0f px\t%s\n", languageCode( language() ), GetScreenWidth(), GetScreenHeight(), over, text.c_str() );
        std::fclose( f );
    }
}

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

void Ui::textIn( const std::string &text, float x, float y, float size, float room, Color color, AlignE align ) const
{
    const float wide = width( text, size ), k = wide > room && wide > 0.0f ? room / wide : 1.0f;
    this->text( text, x, y + 0.5f * size * ( 1.0f - k ), size * k, color, align );
}

void Ui::text( const std::string &text, float x, float y, float size, Color color, AlignE align, bool shadow ) const
{
    if ( align != AlignE::LEFT )
    {
        const float w = width( text, size );
        x -= align == AlignE::CENTER ? w * 0.5f : w;
    }
    if ( fitLog() && color.a > 20 ) noteFit( text, { x, y, width( text, size ), size } );
    if ( shadow )
    {
        const float o = std::max( 1.0f, size * 0.05f );
        DrawTextEx( m_font, text.c_str(), { x + o, y + o }, size, 0.0f,
                    { 0, 0, 0, static_cast<unsigned char>( color.a * 0.55f ) } );
    }
    DrawTextEx( m_font, text.c_str(), { x, y }, size, 0.0f, color );
}

std::vector<Rectangle> Ui::takePanels()
{
    std::vector<Rectangle> all;
    all.swap( g_drawn );
    return all;
}

void Ui::panel( Rectangle r, Color fill ) const
{
    if ( fill.a > 24 && g_drawn.size() < 128 ) g_drawn.push_back( r );
    if ( fitLog() )
    {
        g_panels[g_panelNext] = r;
        g_panelNext = ( g_panelNext + 1 ) % 24;
    }
    // The corners' radius grows with a small panel and then stays: a large one is no pillow.
    const float smaller = std::max( std::min( r.width, r.height ), 1.0f );
    DrawRectangleRounded( r, std::min( 0.18f, 28.0f * scale() / smaller ), 8, fill );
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
    drawBoardFoot( ui, hint, w * 0.5f, h - 46 * s, 21 * s );
}

std::string number( float v, int decimals, bool sign )
{
    char buf[64];
    // What rounds to zero is zero (no "-0,0").
    if ( std::fabs( v ) < 0.5f * std::pow( 10.0f, static_cast<float>( -decimals ) ) ) v = 0.0f;
    std::snprintf( buf, sizeof( buf ), sign ? "%+.*f" : "%.*f", decimals, v );
    std::string s = buf;
    if ( decimalComma() )
        for ( char &c : s )
            if ( c == '.' ) c = ',';
    // A real minus sign.
    if ( !s.empty() && s[0] == '-' ) s = "\xE2\x88\x92" + s.substr( 1 );
    return s;
}

}   // namespace coldgold
