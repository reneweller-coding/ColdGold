/**
 * @file Input.cpp
 * @brief Device reading.
 * @author Rene Weller
 */
#include "Input.h"

#include "Lang.h"
#include "MathUtil.h"

#include <cctype>
#include <cmath>

namespace coldgold
{

namespace
{

PadStyleE g_padStyle = PadStyleE::XBOX;   ///< the kind of the gamepad in use

/**
 * @brief A trigger as 0 released .. 1 fully pressed, with a small rest at the bottom.
 * @param[in]     raw   raylib's axis: -1 released .. 1 fully pressed
 * @param[in,out] seen  the trigger has been seen released; until then it counts as released (a pad without a mapping
 *                      reports 0 on every axis, which would be a trigger half pressed)
 * @return 0 .. 1
 */
float trigger( float raw, bool &seen )
{
    if ( raw < -0.9f ) seen = true;
    if ( !seen ) return 0.0f;
    const float rest = 0.04f;
    return clampf( ( ( raw + 1.0f ) * 0.5f - rest ) / ( 1.0f - rest ), 0.0f, 1.0f );
}

}   // namespace

PadStyleE padStyleOf( const std::string &name )
{
    std::string n = name;
    for ( char &ch : n ) ch = static_cast<char>( std::tolower( static_cast<unsigned char>( ch ) ) );
    auto has = [&]( const char *word ) { return n.find( word ) != std::string::npos; };
    // Xbox first: its pads are called "Wireless Xbox Controller" and the like.
    if ( has( "xbox" ) || has( "x-box" ) || has( "x360" ) || has( "xinput" ) ) return PadStyleE::XBOX;
    if ( has( "steam deck" ) ) return PadStyleE::DECK;
    if ( has( "playstation" ) || has( "dualsense" ) || has( "dualshock" ) || has( "wireless controller" ) || has( "sony" ) ||
         has( "ps3" ) || has( "ps4" ) || has( "ps5" ) )
        return PadStyleE::PLAYSTATION;
    if ( has( "nintendo" ) || has( "pro controller" ) || has( "switch" ) || has( "joy-con" ) ) return PadStyleE::NINTENDO;
    return PadStyleE::XBOX;
}

void setPadStyle( PadStyleE style )
{
    g_padStyle = style;
}

PadStyleE padStyle()
{
    return g_padStyle;
}

const char *padStyleName()
{
    switch ( g_padStyle )
    {
    case PadStyleE::DECK: return "Steam Deck";
    case PadStyleE::PLAYSTATION: return "PlayStation";
    case PadStyleE::NINTENDO: return "Nintendo";
    default: return "Xbox";
    }
}

std::string padButtonName( int button )
{
    // raylib names the buttons by their place (the bottom one is "RIGHT_FACE_DOWN"); the labels on them differ.
    const bool ps = g_padStyle == PadStyleE::PLAYSTATION, nin = g_padStyle == PadStyleE::NINTENDO;
    const bool deck = g_padStyle == PadStyleE::DECK;
    switch ( button )
    {
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN: return ps ? L( "Kreuz", "Cross" ) : nin ? "B" : "A";
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT: return ps ? L( "Kreis", "Circle" ) : nin ? "A" : "B";
    case GAMEPAD_BUTTON_RIGHT_FACE_LEFT: return ps ? L( "Quadrat", "Square" ) : nin ? "Y" : "X";
    case GAMEPAD_BUTTON_RIGHT_FACE_UP: return ps ? L( "Dreieck", "Triangle" ) : nin ? "X" : "Y";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1: return ps || deck ? "L1" : nin ? "L" : "LB";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1: return ps || deck ? "R1" : nin ? "R" : "RB";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_2: return ps || deck ? "L2" : nin ? "ZL" : "LT";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_2: return ps || deck ? "R2" : nin ? "ZR" : "RT";
    case GAMEPAD_BUTTON_MIDDLE_RIGHT: return ps ? "Options" : nin ? "Plus" : "Start";
    case GAMEPAD_BUTTON_MIDDLE_LEFT: return ps ? "Share" : nin ? "Minus" : "Select";
    default: return L( "Knopf ", "button " ) + std::to_string( button );
    }
}

std::string triggerName( bool right )
{
    return padButtonName( right ? GAMEPAD_BUTTON_RIGHT_TRIGGER_2 : GAMEPAD_BUTTON_LEFT_TRIGGER_2 );
}

float stickAxis( float raw, int deadZone, int sensitivity )
{
    const float dead = clampf( static_cast<float>( deadZone ) / 100.0f, 0.0f, 0.9f );
    const float a = std::fabs( raw );
    if ( a <= dead ) return 0.0f;
    const float u = clampf( ( a - dead ) / ( 1.0f - dead ), 0.0f, 1.0f );
    if ( sensitivity == 100 ) return std::copysign( u, raw );
    // A curve through 0 and 1: 150 % lifts the middle (a quarter deflection gives a half), 50 % lowers it as much.
    const float bend = std::exp2( static_cast<float>( 100 - sensitivity ) / 50.0f );
    return std::copysign( std::pow( u, bend ), raw );
}

int Input::pressedPadButton() const
{
    if ( m_pad < 0 ) return -1;
    for ( int b : PadButtons )
        if ( IsGamepadButtonPressed( m_pad, b ) ) return b;
    return -1;
}

std::string keyName( int key )
{
    if ( ( key >= KEY_A && key <= KEY_Z ) || ( key >= KEY_ZERO && key <= KEY_NINE ) ) return std::string( 1, static_cast<char>( key ) );
    if ( key >= KEY_F1 && key <= KEY_F12 ) return "F" + std::to_string( key - KEY_F1 + 1 );
    if ( key >= KEY_KP_0 && key <= KEY_KP_9 ) return "Num " + std::to_string( key - KEY_KP_0 );
    switch ( key )
    {
    case KEY_SPACE: return L( "Leertaste", "Space" );
    case KEY_LEFT_SHIFT: return "Shift";
    case KEY_RIGHT_SHIFT: return L( "Shift rechts", "right Shift" );
    case KEY_LEFT_CONTROL: return L( "Strg", "Ctrl" );
    case KEY_RIGHT_CONTROL: return L( "Strg rechts", "right Ctrl" );
    case KEY_LEFT_ALT: return "Alt";
    case KEY_RIGHT_ALT: return "Alt Gr";
    case KEY_TAB: return "Tab";
    case KEY_ENTER: return "Enter";
    case KEY_LEFT: return L( "Pfeil links", "Left arrow" );
    case KEY_RIGHT: return L( "Pfeil rechts", "Right arrow" );
    case KEY_UP: return L( "Pfeil hoch", "Up arrow" );
    case KEY_DOWN: return L( "Pfeil runter", "Down arrow" );
    case KEY_COMMA: return ",";
    case KEY_PERIOD: return ".";
    case KEY_MINUS: return "-";
    case KEY_SLASH: return "/";
    case KEY_SEMICOLON: return ";";
    case KEY_APOSTROPHE: return "'";
    case KEY_LEFT_BRACKET: return "[";
    case KEY_RIGHT_BRACKET: return "]";
    case KEY_BACKSLASH: return "#";
    case KEY_GRAVE: return "^";
    case KEY_INSERT: return L( "Einfg", "Insert" );
    case KEY_DELETE: return L( "Entf", "Delete" );
    case KEY_HOME: return L( "Pos1", "Home" );
    case KEY_END: return L( "Ende", "End" );
    case KEY_PAGE_UP: return L( "Bild hoch", "Page up" );
    case KEY_PAGE_DOWN: return L( "Bild runter", "Page down" );
    default: return "#" + std::to_string( key );
    }
}

InputS Input::read( float dt )
{
    InputS     in;
    // The bound keys, the arrow keys always as well; Shift counts on both sides.
    auto down = [&]( int a, int fixed ) {
        const int k = m_keys[a];
        return IsKeyDown( k ) || ( fixed && IsKeyDown( fixed ) ) || ( k == KEY_LEFT_SHIFT && IsKeyDown( KEY_RIGHT_SHIFT ) );
    };
    auto pressed = [&]( int a, int fixed ) { return IsKeyPressed( m_keys[a] ) || ( fixed && IsKeyPressed( fixed ) ); };
    const bool alt = IsKeyDown( KEY_LEFT_ALT ) || IsKeyDown( KEY_RIGHT_ALT );
    in.m_jump.m_balance = ( down( KA_RIGHT, KEY_RIGHT ) ? 1.0f : 0.0f ) - ( down( KA_LEFT, KEY_LEFT ) ? 1.0f : 0.0f );
    in.m_jump.m_posture = ( down( KA_DOWN, KEY_DOWN ) ? 1.0f : 0.0f ) - ( down( KA_UP, KEY_UP ) ? 1.0f : 0.0f );
    in.m_jump.m_action = pressed( KA_ACTION, 0 ) || ( IsKeyPressed( KEY_ENTER ) && !alt );
    in.m_actionButton = in.m_jump.m_action;
    in.m_hold = down( KA_ACTION, 0 );
    in.m_holdButton = in.m_hold;
    in.m_alt = down( KA_SECOND, 0 );
    in.m_up = pressed( KA_UP, KEY_UP );
    in.m_down = pressed( KA_DOWN, KEY_DOWN );
    in.m_left = pressed( KA_LEFT, KEY_LEFT );
    in.m_right = pressed( KA_RIGHT, KEY_RIGHT );
    in.m_accept = pressed( KA_ACTION, 0 ) || ( IsKeyPressed( KEY_ENTER ) && !alt ) || IsKeyPressed( KEY_KP_ENTER );
    in.m_back = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACKSPACE );
    in.m_pause = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_P );
    in.m_camera = pressed( KA_CAMERA, 0 );
    in.m_fullscreen = IsKeyPressed( KEY_F11 ) || ( alt && IsKeyPressed( KEY_ENTER ) );

    int pad = -1;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) )
        {
            pad = i;
            break;
        }
    in.m_gamepad = pad >= 0;
    if ( pad != m_pad ) m_triggerSeen[0] = m_triggerSeen[1] = false;   // another pad: its triggers seen anew
    m_pad = pad;
    if ( pad < 0 ) return in;

    // Its kind, for the buttons' names: found again when another pad comes. Steam Input shows any pad on the Steam
    // Deck as an Xbox pad; there the Deck's own names.
    const char *name = GetGamepadName( pad );
    if ( name && m_padName != name )
    {
        m_padName = name;
        static const bool deck = runningOnSteamDeck();
        const PadStyleE   style = padStyleOf( m_padName );
        setPadStyle( deck && style == PadStyleE::XBOX ? PadStyleE::DECK : style );
    }

    // The left stick with the options' dead zone and sensitivity; the menus go by the dead zone alone, so the stick
    // reaches them at the same deflection whatever the sensitivity.
    const float rawX = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ), rawY = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y );
    const float sx = stickAxis( rawX, m_deadZone, m_sensitivity ), sy = stickAxis( rawY, m_deadZone, m_sensitivity );
    const float mx = stickAxis( rawX, m_deadZone, 100 ), my = stickAxis( rawY, m_deadZone, 100 );
    if ( std::fabs( sx ) > std::fabs( in.m_jump.m_balance ) ) in.m_jump.m_balance = sx;
    if ( std::fabs( sy ) > std::fabs( in.m_jump.m_posture ) ) in.m_jump.m_posture = sy;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) in.m_jump.m_balance = -1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) in.m_jump.m_balance = 1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_UP ) ) in.m_jump.m_posture = -1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN ) ) in.m_jump.m_posture = 1.0f;
    // The buttons as the player has bound them.
    const bool a = IsGamepadButtonPressed( pad, m_buttons[PA_ACTION] );
    // The triggers as analog values; past a tenth of raylib's axis they also count as buttons (the right one as the
    // action, the left one as the second button), as they always did.
    in.m_triggerLeft = trigger( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER ), m_triggerSeen[0] );
    in.m_triggerRight = trigger( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER ), m_triggerSeen[1] );
    const bool rt = IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    in.m_actionButton = in.m_actionButton || a;
    in.m_jump.m_action = in.m_jump.m_action || a || rt;
    in.m_accept = in.m_accept || a || rt;
    in.m_holdButton = in.m_holdButton || IsGamepadButtonDown( pad, m_buttons[PA_ACTION] );
    in.m_hold = in.m_holdButton || in.m_hold || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    in.m_back = in.m_back || IsGamepadButtonPressed( pad, m_buttons[PA_BACK] );
    in.m_alt = in.m_alt || IsGamepadButtonDown( pad, m_buttons[PA_SECOND] ) || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2 );
    in.m_pause = in.m_pause || IsGamepadButtonPressed( pad, m_buttons[PA_PAUSE] );
    in.m_camera = in.m_camera || IsGamepadButtonPressed( pad, m_buttons[PA_CAMERA] );
    in.m_up = in.m_up || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_UP );
    in.m_down = in.m_down || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN );
    in.m_left = in.m_left || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT );
    in.m_right = in.m_right || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT );

    // The stick moves through the menus too, with a repeat.
    int dir = 0;
    if ( my < -0.6f )
        dir = 1;
    else if ( my > 0.6f )
        dir = 2;
    else if ( mx < -0.6f )
        dir = 3;
    else if ( mx > 0.6f )
        dir = 4;
    m_repeat -= dt;
    if ( dir != 0 && ( dir != m_stickDir || m_repeat <= 0.0f ) )
    {
        m_repeat = dir != m_stickDir ? 0.4f : 0.15f;
        in.m_up = in.m_up || dir == 1;
        in.m_down = in.m_down || dir == 2;
        in.m_left = in.m_left || dir == 3;
        in.m_right = in.m_right || dir == 4;
    }
    m_stickDir = dir;
    return in;
}

}   // namespace coldgold
