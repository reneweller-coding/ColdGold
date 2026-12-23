/**
 * @file MenuArt.cpp
 * @brief The menu's pictures: loading, fading, the tiles.
 * @author Rene Weller
 */
#include "MenuArt.h"

#include "Config.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float FadeTime = 0.40f;     ///< seconds from one picture to the next
constexpr float Patience = 0.18f;     ///< a picture is loaded once it was asked for this long (not each one the cursor passes)
constexpr size_t Kept = 4;            ///< pictures kept
constexpr int   SheetColumns = 6;     ///< the tiles' sheet: this many beside each other
constexpr float TileW = 256.0f;       ///< a tile's width in the sheet
constexpr float TileH = 144.0f;       ///< ... and its height

/** @brief A picture over the whole screen, cut to its shape, moving very slowly. */
void drawCover( const Texture2D &t, float time, float alpha )
{
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float tw = static_cast<float>( t.width ), th = static_cast<float>( t.height );
    const float zoom = 1.045f + 0.030f * std::sin( time * 0.11f );
    const float scale = std::max( w / tw, h / th ) * zoom;
    const float sw = w / scale, sh = h / scale;
    const float x = ( tw - sw ) * ( 0.5f + 0.40f * std::sin( time * 0.07f ) ), y = ( th - sh ) * ( 0.5f + 0.35f * std::cos( time * 0.09f ) );
    DrawTexturePro( t, { x, y, sw, sh }, { 0.0f, 0.0f, w, h }, { 0.0f, 0.0f }, 0.0f,
                    { 255, 255, 255, static_cast<unsigned char>( 255.0f * clampf( alpha, 0.0f, 1.0f ) ) } );
}

}   // namespace

int MenuArt::slotOf( const std::string &name )
{
    for ( size_t i = 0; i < m_slots.size(); ++i )
        if ( m_slots[i].m_name == name ) return static_cast<int>( i );
    SlotS             s;
    const std::string path = assetsDir() + "/textures/menu/" + name + ".jpg";
    s.m_name = name;
    if ( FileExists( path.c_str() ) )
    {
        s.m_texture = LoadTexture( path.c_str() );
        if ( s.m_texture.id > 0 )
        {
            SetTextureFilter( s.m_texture, TEXTURE_FILTER_BILINEAR );
            SetTextureWrap( s.m_texture, TEXTURE_WRAP_CLAMP );
        }
    }
    if ( m_slots.size() < Kept )
    {
        m_slots.push_back( s );
        return static_cast<int>( m_slots.size() ) - 1;
    }
    // The one not shown for the longest gives its place (never the two on the screen).
    int oldest = -1;
    for ( size_t i = 0; i < m_slots.size(); ++i )
        if ( static_cast<int>( i ) != m_now && static_cast<int>( i ) != m_was && ( oldest < 0 || m_slots[i].m_used < m_slots[oldest].m_used ) )
            oldest = static_cast<int>( i );
    if ( m_slots[oldest].m_texture.id > 0 ) UnloadTexture( m_slots[oldest].m_texture );
    m_slots[oldest] = s;
    return oldest;
}

void MenuArt::show( const std::string &name, float dt )
{
    if ( name != m_wanted )
    {
        m_wanted = name;
        m_wantedFor = 0.0f;
    }
    else
        m_wantedFor += dt;
    m_fade = std::min( 1.0f, m_fade + dt / FadeTime );
    if ( m_now >= 0 ) m_slots[m_now].m_used = ++m_tick;
    if ( m_now >= 0 && m_slots[m_now].m_name == name ) return;
    if ( m_now >= 0 && ( m_wantedFor < Patience || m_fade < 1.0f ) ) return;
    const int next = slotOf( name );
    m_was = m_now;
    m_now = next;
    m_slots[m_now].m_used = ++m_tick;
    m_fade = m_was < 0 ? 1.0f : 0.0f;
}

bool MenuArt::covers() const
{
    if ( m_now < 0 || m_slots[m_now].m_texture.id == 0 ) return false;
    return m_fade >= 1.0f || ( m_was >= 0 && m_slots[m_was].m_texture.id > 0 );
}

void MenuArt::draw( float time ) const
{
    const int w = GetScreenWidth(), h = GetScreenHeight();
    if ( m_was >= 0 && m_fade < 1.0f && m_slots[m_was].m_texture.id > 0 ) drawCover( m_slots[m_was].m_texture, time, 1.0f );
    if ( m_now >= 0 && m_slots[m_now].m_texture.id > 0 ) drawCover( m_slots[m_now].m_texture, time, smooth01( m_fade ) );
    // Darker at the top, where the page's name stands, at the foot and on the left behind the list.
    DrawRectangleGradientV( 0, 0, w, h * 22 / 100, { 6, 12, 26, 205 }, { 6, 12, 26, 0 } );
    DrawRectangleGradientV( 0, h * 84 / 100, w, h - h * 84 / 100, { 6, 12, 26, 0 }, { 6, 12, 26, 220 } );
    DrawRectangleGradientH( 0, 0, w * 60 / 100, h, { 6, 12, 26, 130 }, { 6, 12, 26, 0 } );
}

bool MenuArt::tile( int index, Rectangle to, Color tint )
{
    if ( !m_sheetTried )
    {
        m_sheetTried = true;
        const std::string path = assetsDir() + "/textures/menu/tiles.jpg";
        if ( FileExists( path.c_str() ) )
        {
            m_sheet = LoadTexture( path.c_str() );
            if ( m_sheet.id > 0 )
            {
                GenTextureMipmaps( &m_sheet );
                SetTextureFilter( m_sheet, TEXTURE_FILTER_TRILINEAR );
            }
        }
    }
    if ( m_sheet.id == 0 || index < 0 ) return false;
    const float cx = static_cast<float>( index % SheetColumns ) * TileW, cy = static_cast<float>( index / SheetColumns ) * TileH;
    if ( cy + TileH > static_cast<float>( m_sheet.height ) + 0.5f ) return false;
    // Cut to the place's shape, a pixel inside so that the neighbours do not show.
    float       sw = TileW - 2.0f, sh = TileH - 2.0f;
    const float want = to.width / std::max( to.height, 1.0f );
    if ( sw / sh > want )
        sw = sh * want;
    else
        sh = sw / want;
    DrawTexturePro( m_sheet, { cx + ( TileW - sw ) * 0.5f, cy + ( TileH - sh ) * 0.5f, sw, sh }, to, { 0.0f, 0.0f }, 0.0f, tint );
    return true;
}

void MenuArt::unload()
{
    for ( SlotS &s : m_slots )
        if ( s.m_texture.id > 0 ) UnloadTexture( s.m_texture );
    m_slots.clear();
    m_now = m_was = -1;
    if ( m_sheet.id > 0 ) UnloadTexture( m_sheet );
    m_sheet = {};
    m_sheetTried = false;
}

}   // namespace coldgold
