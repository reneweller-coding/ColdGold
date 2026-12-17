/**
 * @file PhotoFinish.cpp
 * @brief The photo finish: the slow replay and the line-scan Zielfoto (see PhotoFinish.h).
 * @author Rene Weller
 */
#include "PhotoFinish.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Race.h"

#include <rlgl.h>

#include <algorithm>
#include <cstring>

namespace coldgold
{

namespace
{

constexpr float PhotoHold = 3.5f;   ///< seconds the computer's picture stays

}   // namespace

void PhotoFinish::clear()
{
    if ( m_built ) UnloadTexture( m_photo );
    m_photo = {};
    m_built = false;
    m_strips.clear();
}

void PhotoFinish::begin( const CloseFinishS &info, bool demo )
{
    clear();
    m_info = info;
    m_demo = demo;
    m_time = 0.0f;
    m_stageTime = 0.0f;
    m_stage = StageE::REPLAY;
    // The band of the picture that is kept: the middle of the frame, where the athletes are.
    m_band = std::max( 8, static_cast<int>( static_cast<float>( GetRenderHeight() ) * 0.40f ) );
}

void PhotoFinish::end()
{
    clear();
    m_stage = StageE::NONE;
}

void PhotoFinish::update( const InputS &in, float dt )
{
    if ( m_stage == StageE::NONE ) return;
    m_stageTime += dt;
    const bool press = ( in.m_accept || in.m_camera || in.m_back ) && m_stageTime > 0.4f;
    if ( m_stage == StageE::REPLAY )
    {
        m_time += dt * speed();
        if ( m_time >= m_info.m_span || press )
        {
            m_time = std::min( m_time, m_info.m_span );
            build();
            m_stage = columns() > 4 && !( press && m_stageTime < 0.8f ) ? StageE::PHOTO : StageE::NONE;
            m_stageTime = 0.0f;
            if ( m_stage == StageE::NONE ) clear();
        }
    }
    else if ( ( press && m_stageTime > 0.9f ) || ( m_demo && m_stageTime > PhotoHold ) )
        end();
}

void PhotoFinish::capture( const Camera3D &cam, Vector3 line )
{
    if ( m_stage != StageE::REPLAY || m_time < m_info.m_scanFrom || m_time > m_info.m_scanTo || columns() > 2400 ) return;
    const int w = GetRenderWidth(), h = GetRenderHeight();
    // The column of the line on the screen (the render size may differ from the window's on a high-DPI screen).
    const Vector2 at = GetWorldToScreen( line, cam );
    const int     x = std::clamp( static_cast<int>( at.x * static_cast<float>( w ) / static_cast<float>( GetScreenWidth() ) ), 0, w - 1 );
    unsigned char *pixels = static_cast<unsigned char *>( rlReadScreenPixels( w, h ) );
    if ( !pixels ) return;
    // The band of rows: from a little over the athletes' heads (the line's foot is on the ice) to a little under the ice.
    const int band = std::min( static_cast<int>( static_cast<float>( h ) * 0.40f ), h );
    const int groundY = static_cast<int>( at.y * static_cast<float>( h ) / static_cast<float>( GetScreenHeight() ) );
    const int y0 = std::clamp( groundY - static_cast<int>( static_cast<float>( band ) * 0.72f ), 0, h - band );
    const size_t base = m_strips.size();
    m_strips.resize( base + static_cast<size_t>( band ) * 4 );
    for ( int y = 0; y < band; ++y )
    {
        const unsigned char *p = pixels + ( static_cast<size_t>( std::clamp( y0 + y, 0, h - 1 ) ) * w + x ) * 4;
        unsigned char       *q = m_strips.data() + base + static_cast<size_t>( y ) * 4;
        q[0] = p[0];
        q[1] = p[1];
        q[2] = p[2];
        q[3] = 255;
    }
    RL_FREE( pixels );
    m_band = band;
}

void PhotoFinish::build()
{
    if ( m_built || m_strips.empty() || m_band <= 0 ) return;
    const int n = columns();
    // The columns side by side in time order: a picture n wide and band high (pixel (i, y) is column i, row y).
    Image img = GenImageColor( n, m_band, BLACK );
    unsigned char *dst = static_cast<unsigned char *>( img.data );
    for ( int i = 0; i < n; ++i )
        for ( int y = 0; y < m_band; ++y )
            std::memcpy( dst + ( static_cast<size_t>( y ) * n + i ) * 4, m_strips.data() + ( static_cast<size_t>( i ) * m_band + y ) * 4, 4 );
    m_photo = LoadTextureFromImage( img );
    UnloadImage( img );
    SetTextureFilter( m_photo, TEXTURE_FILTER_BILINEAR );
    m_built = true;
}

int PhotoFinish::columns() const
{
    return m_band > 0 ? static_cast<int>( m_strips.size() ) / ( m_band * 4 ) : 0;
}

void PhotoFinish::draw( const Ui &ui, const SettingsS &s, bool gamepad )
{
    if ( m_stage == StageE::NONE ) return;
    const float k = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string press = actionName( gamepad, s );
    if ( m_stage == StageE::REPLAY )
    {
        drawReplayBadge( ui, press + L( ": \xC3\xBC" "berspringen", ": skip" ) );
        ui.text( L( "Zielfoto", "Photo finish" ), w * 0.5f, 96 * k, 30 * k, { 255, 196, 40, 255 }, AlignE::CENTER );
        return;
    }
    // The Zielfoto: a dark card with the strip, the margin and the names.
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 4, 8, 16, 215 } );
    ui.text( L( "ZIELFOTO", "PHOTO FINISH" ), w * 0.5f, 56 * k, 54 * k, { 255, 196, 40, 255 }, AlignE::CENTER );
    const float stripW = std::min( w - 80 * k, static_cast<float>( columns() ) * m_info.m_stretch * k );
    const float stripH = std::min( h * 0.42f, stripW * static_cast<float>( m_band ) / std::max( 1.0f, static_cast<float>( columns() ) * m_info.m_stretch ) );
    const Rectangle dest = { w * 0.5f - stripW * 0.5f, h * 0.5f - stripH * 0.5f + 10 * k, stripW, stripH };
    if ( m_built )
    {
        DrawRectangle( static_cast<int>( dest.x - 6 * k ), static_cast<int>( dest.y - 6 * k ), static_cast<int>( dest.width + 12 * k ),
                       static_cast<int>( dest.height + 12 * k ), { 230, 235, 242, 255 } );
        DrawTexturePro( m_photo, { 0, 0, static_cast<float>( m_photo.width ), static_cast<float>( m_photo.height ) }, dest, { 0, 0 }, 0.0f, WHITE );
        // The finish line of the scan: a thin line at the picture's middle and ticks along the time axis.
        for ( int i = 0; i <= 10; ++i )
        {
            const float x = dest.x + dest.width * static_cast<float>( i ) / 10.0f;
            DrawRectangle( static_cast<int>( x ), static_cast<int>( dest.y + dest.height - ( i % 5 == 0 ? 18 : 10 ) * k ), std::max( 1, static_cast<int>( k ) ),
                           static_cast<int>( ( i % 5 == 0 ? 18 : 10 ) * k ), { 255, 255, 255, 200 } );
        }
    }
    const float ty = dest.y + dest.height + 28 * k;
    ui.text( m_info.m_nameA + "   " + raceClock( m_info.m_timeA ), w * 0.5f, ty, 30 * k, { 250, 250, 252, 255 }, AlignE::CENTER );
    ui.text( m_info.m_nameB + "   " + raceClock( m_info.m_timeB ), w * 0.5f, ty + 36 * k, 26 * k, { 190, 200, 215, 255 }, AlignE::CENTER );
    ui.text( std::string( L( "Abstand ", "Margin " ) ) + number( m_info.m_margin, 3 ) + " s", w * 0.5f, ty + 76 * k, 26 * k, { 255, 196, 40, 255 },
             AlignE::CENTER );
    ui.text( press + L( ": weiter", ": continue" ), w * 0.5f, h - 54 * k, 20 * k, { 170, 182, 200, 255 }, AlignE::CENTER );
}

}   // namespace coldgold
