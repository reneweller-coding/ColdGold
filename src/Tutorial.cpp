/**
 * @file Tutorial.cpp
 * @brief The tutorial's state machine and its panel (see Tutorial.h).
 * @author Rene Weller
 */
#include "Tutorial.h"

#include "Curling.h"

#include "Bob.h"
#include "Downhill.h"

#include "Cue.h"
#include "Lang.h"
#include "SportRegistry.h"

#include <raylib.h>

#include <algorithm>
#include <cstring>

namespace coldgold
{

namespace
{

constexpr float EndShown = 4.5f;   ///< seconds the closing message stays up

/**
 * @param[in] ui    text
 * @param[in] text  UTF-8
 * @param[in] size  height in pixels
 * @param[in] width the line's width
 * @return the text broken into lines at spaces
 */
std::vector<std::string> wrap( const Ui &ui, const std::string &text, float size, float width )
{
    std::vector<std::string> lines;
    std::string              line;
    size_t                   at = 0;
    while ( at < text.size() )
    {
        size_t to = text.find( ' ', at );
        if ( to == std::string::npos ) to = text.size();
        const std::string word = text.substr( at, to - at );
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if ( !line.empty() && ui.width( tryLine, size ) > width )
        {
            lines.push_back( line );
            line = word;
        }
        else
            line = tryLine;
        at = to + 1;
    }
    if ( !line.empty() ) lines.push_back( line );
    return lines;
}

/** @brief The name a press goes by on the screen, for the key cap beside the text. */
std::string capOf( TutInputE in, bool gamepad, const SettingsS &s )
{
    switch ( in )
    {
    case TutInputE::ACTION: return actionName( gamepad, s );
    case TutInputE::SECOND: return secondName( gamepad, s );
    case TutInputE::CAMERA: return cameraName( gamepad, s );
    case TutInputE::LEFT: return gamepad ? triggerName( false ) : std::string( L( "Pfeil links", "Left arrow" ) );
    case TutInputE::RIGHT: return gamepad ? triggerName( true ) : std::string( L( "Pfeil rechts", "Right arrow" ) );
    default: return "";
    }
}

}   // namespace

void Tutor::begin( const TutorialS *t )
{
    m_tutorial = t && !t->m_steps.empty() ? t : nullptr;
    m_step = 0;
    m_shown = false;
    m_time = 0.0f;
    m_endTime = 0.0f;
    m_events.clear();
    m_wasLeft = m_wasRight = m_wasAction = m_wasSecond = m_wasCamera = true;   // a key held from the menu does not count
}

void Tutor::end()
{
    m_tutorial = nullptr;
    m_shown = false;
    m_events.clear();
}

float Tutor::timeScale() const
{
    if ( !m_shown || finished() ) return 1.0f;
    return current().m_freeze ? 0.0f : current().m_slow;
}

void Tutor::report( const char *event )
{
    if ( m_tutorial && event && *event ) m_events.push_back( event );
}

void Tutor::skipTo( const char *event )
{
    if ( !m_tutorial || !event ) return;
    for ( int k = m_step + 1; k < static_cast<int>( m_tutorial->m_steps.size() ); ++k )
        if ( std::string( m_tutorial->m_steps[k].m_show ) == event )
        {
            m_step = k;
            m_shown = false;
            m_time = 0.0f;
            return;
        }
}

void Tutor::advance()
{
    ++m_step;
    m_shown = false;
    m_time = 0.0f;
}

bool Tutor::update( const InputS &in, float dt, bool gamepad )
{
    if ( !m_tutorial ) return false;
    // Tab (the right stick's button) ends it.
    if ( IsKeyPressed( KEY_TAB ) || ( gamepad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_THUMB ) ) )
    {
        end();
        return true;
    }
    // The player's presses of this frame (edges).
    const bool left = in.m_left || in.m_triggerLeft > 0.6f || in.m_jump.m_balance < -0.6f;
    const bool right = in.m_right || in.m_triggerRight > 0.6f || in.m_jump.m_balance > 0.6f;
    const bool action = in.m_accept || in.m_actionButton;
    const bool second = in.m_alt;
    const bool camera = in.m_camera;
    const bool pLeft = left && !m_wasLeft, pRight = right && !m_wasRight, pAction = action && !m_wasAction;
    const bool pSecond = second && !m_wasSecond, pCamera = camera && !m_wasCamera;
    m_wasLeft = left;
    m_wasRight = right;
    m_wasAction = action;
    m_wasSecond = second;
    m_wasCamera = camera;

    if ( finished() )
    {
        m_shown = true;
        m_endTime += dt;
        if ( m_endTime > EndShown ) end();
        m_events.clear();
        return false;
    }
    auto has = [&]( const char *name ) { return std::find( m_events.begin(), m_events.end(), name ) != m_events.end(); };
    // A step done by an event may let the next one appear with the same events (the start's "ready" ends the step
    // before and shows the one after); a step that has just appeared is not done by this frame's presses or events.
    for ( int round = 0; round < 3 && !finished(); ++round )
    {
        const TutorialStepS &s = current();
        bool                 justShown = false;
        if ( !m_shown && ( !*s.m_show || has( s.m_show ) ) )
        {
            m_shown = true;
            m_time = 0.0f;
            justShown = true;
        }
        if ( !m_shown ) break;
        // A frozen step does not count its time: it waits for the player.
        if ( round == 0 && !s.m_freeze && !justShown ) m_time += dt;
        if ( justShown ) break;
        const bool pressed = round == 0 && ( ( s.m_input == TutInputE::ACTION && pAction ) || ( s.m_input == TutInputE::SECOND && pSecond ) ||
                                             ( s.m_input == TutInputE::LEFT && pLeft ) || ( s.m_input == TutInputE::RIGHT && pRight ) ||
                                             ( s.m_input == TutInputE::CAMERA && pCamera ) ||
                                             ( s.m_input == TutInputE::ANY && ( pLeft || pRight || pAction || pSecond || pCamera ) ) );
        const bool event = *s.m_done && has( s.m_done );
        const bool message = !*s.m_done && s.m_input == TutInputE::NONE && s.m_time > 0.0f && m_time >= s.m_time;
        const bool stuck = !s.m_freeze && m_time >= std::max( s.m_timeout, s.m_time );
        if ( !( pressed || event || message || stuck ) ) break;
        advance();
    }
    m_events.clear();
    return false;
}

std::string Tutor::expand( const std::string &text, bool gamepad, const SettingsS &s )
{
    struct PairS
    {
        const char *m_key;
        std::string m_value;
    };
    const PairS pairs[] = { { "{action}", actionName( gamepad, s ) },
                            { "{second}", secondName( gamepad, s ) },
                            { "{camera}", cameraName( gamepad, s ) },
                            { "{back}", backName( gamepad, s ) },
                            { "{left}", gamepad ? triggerName( false ) : std::string( L( "Pfeil links", "left arrow" ) ) },
                            { "{right}", gamepad ? triggerName( true ) : std::string( L( "Pfeil rechts", "right arrow" ) ) },
                            { "{stick}", gamepad ? std::string( "Stick" ) : std::string( L( "Pfeile", "arrows" ) ) } };
    std::string out = text;
    for ( const PairS &p : pairs )
        for ( size_t at = out.find( p.m_key ); at != std::string::npos; at = out.find( p.m_key, at + p.m_value.size() ) )
            out.replace( at, std::strlen( p.m_key ), p.m_value );
    return out;
}

void Tutor::draw( const Ui &ui, const SettingsS &s, bool gamepad ) const
{
    if ( !m_tutorial || !m_shown ) return;
    const float k = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() );
    const bool  done = finished();
    const float panelW = std::min( 660.0f * k, w - 40.0f * k );
    const float x = w * 0.5f - panelW * 0.5f, y = 104.0f * k;
    const int   steps = static_cast<int>( m_tutorial->m_steps.size() );
    const std::string text =
        done ? std::string( L( "Geschafft! Du kannst jetzt weiterfahren oder mit ", "Done! Carry on, or leave with " ) ) +
                   backName( gamepad, s ) + L( " zur\xC3\xBC" "ck ins Men\xC3\xBC.", " back to the menu." )
             : expand( L( current().m_de, current().m_en ), gamepad, s );
    const TutInputE cap = done ? TutInputE::NONE : current().m_input;
    const float     capW = cap == TutInputE::NONE ? 0.0f : 104.0f * k;
    const float     size = 23.0f * k, textW = panelW - 36.0f * k - capW;
    const std::vector<std::string> lines = wrap( ui, text, size, textW );
    const float panelH = 50.0f * k + static_cast<float>( lines.size() ) * size * 1.2f + 12.0f * k;
    ui.panel( { x, y, panelW, panelH }, { 10, 18, 34, 225 } );
    const std::string head = std::string( L( m_tutorial->m_nameDe, m_tutorial->m_nameEn ) ) +
                             ( done ? "" : "  \xC2\xB7  " + std::to_string( m_step + 1 ) + "/" + std::to_string( steps ) );
    ui.text( head, x + 18.0f * k, y + 8.0f * k, 17.0f * k, { 255, 196, 40, 255 } );
    ui.text( std::string( "Tab" ) + L( ": beenden", ": end" ), x + panelW - 18.0f * k, y + 8.0f * k, 15.0f * k,
             { 170, 182, 200, 220 }, AlignE::RIGHT );
    for ( size_t i = 0; i < lines.size(); ++i )
        ui.text( lines[i], x + 18.0f * k + capW, y + 36.0f * k + static_cast<float>( i ) * size * 1.2f, size, { 250, 250, 252, 255 } );
    if ( cap != TutInputE::NONE )
    {
        // The key cap of the press asked for, pulsing a little.
        const float pulse = 0.5f + 0.5f * std::sin( static_cast<float>( GetTime() ) * 6.0f );
        const Vector2 at = { x + 18.0f * k + capW * 0.5f - 6.0f * k, y + panelH * 0.5f + 6.0f * k };
        drawCueGlyph( ui, at, k, capOf( cap, gamepad, s ), pulse > 0.3f, 88.0f );
    }
}

const TutorialS *tutorialOf( int discipline )
{
    // The first disciplines the game knows itself have no registry entry; the alpine two keep theirs in Downhill.cpp.
    if ( discipline == D_DOWNHILL ) return downhillTutorial();
    if ( discipline == D_GIANT ) return giantTutorial();
    if ( discipline == D_BOB ) return bobTutorial();
    if ( discipline == D_SKELETON ) return skeletonTutorial();
    if ( discipline == D_LUGE ) return lugeTutorial();
    if ( discipline == D_CURLING ) return curlingTutorial();
    if ( discipline == D_JUMP ) return jumpTutorial();
    if ( discipline == D_NORDIC ) return nordicTutorial();
    if ( discipline == D_BIATHLON ) return biathlonTutorial();
    const SportInfoS *info = sportInfo( discipline );
    return info && info->m_tutorial ? info->m_tutorial() : nullptr;
}

}   // namespace coldgold
