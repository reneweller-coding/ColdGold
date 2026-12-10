/**
 * @file Input.h
 * @brief Keyboard and gamepad (the Steam Deck's controls through Steam Input) read into what the game needs.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Jumper.h"

#include <array>
#include <string>

namespace coldgold
{

/** @brief What the player does in a frame. */
struct InputS
{
    JumpInputS m_jump;                 ///< the jump's controls
    bool       m_up = false;           ///< menu up
    bool       m_down = false;         ///< menu down
    bool       m_left = false;         ///< menu left
    bool       m_right = false;        ///< menu right
    bool       m_accept = false;       ///< accept (A, Enter, Space)
    bool       m_back = false;         ///< back (B, Escape)
    bool       m_pause = false;        ///< pause (Start, P, Escape)
    bool       m_camera = false;       ///< change the view (Y, C)
    bool       m_fullscreen = false;   ///< F11, Alt+Enter
    bool       m_hold = false;         ///< the action button is held, or the right trigger as a button (curling's sweep)
    bool       m_holdButton = false;   ///< the action held by its key or button alone (the downhill's full tuck)
    bool       m_actionButton = false; ///< the action pressed by its key or button alone, not the trigger (the biathlon's shot)
    bool       m_alt = false;          ///< the second button held (X, Shift: the biathlete holds his breath)
    float      m_triggerLeft = 0.0f;   ///< the left trigger: 0 released .. 1 fully pressed (brake, the left steering rope)
    float      m_triggerRight = 0.0f;  ///< the right trigger: 0 released .. 1 fully pressed (tuck, the right rope, the shot)
    bool       m_gamepad = false;      ///< a gamepad is there
};

/**
 * @param[in] key  a raylib key code
 * @return its name on the screen ("Leertaste" / "Space", "Shift", "F5", "K" ...)
 */
std::string keyName( int key );

/** @brief The kind of gamepad, for its buttons' names (the numbers are --pad's order). */
enum class PadStyleE : int
{
    XBOX = 0,      ///< Xbox and the like: A B X Y, LB RB, LT RT
    DECK = 1,      ///< the Steam Deck: A B X Y, L1 R1, L2 R2
    PLAYSTATION,   ///< PlayStation: Kreuz/Cross, Kreis/Circle, Quadrat/Square, Dreieck/Triangle, L1 R1, L2 R2
    NINTENDO       ///< Nintendo: the letters the other way round (B at the bottom, A on the right), L R, ZL ZR
};

/**
 * @param[in] name  the gamepad's name as the system gives it (GetGamepadName)
 * @return its kind (Xbox when the name tells nothing)
 */
PadStyleE padStyleOf( const std::string &name );

/**
 * @brief The kind of the gamepad in use, for the buttons' names (Input::read sets it).
 * @param[in] style  its kind
 */
void setPadStyle( PadStyleE style );

/** @return the kind of the gamepad in use */
PadStyleE padStyle();

/** @return its kind's name on the screen ("Xbox", "Steam Deck", "PlayStation", "Nintendo") */
const char *padStyleName();

/**
 * @param[in] button  raylib's GamepadButton
 * @return its name on the gamepad in use ("A", "Kreuz" / "Cross", "RB", "R1" ...)
 */
std::string padButtonName( int button );

/**
 * @brief A stick axis: the dead zone cut out of the middle, the rest stretched to the full range, then bent by the
 *        sensitivity (full deflection stays full).
 * @param[in] raw          -1 .. 1
 * @param[in] deadZone     % of the travel that counts as the middle
 * @param[in] sensitivity  % (100 straight; above it a small deflection gives more, below it less)
 * @return -1 .. 1
 */
float stickAxis( float raw, int deadZone, int sensitivity );

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return what to press for the action: the pad's bound button, or the bound key
 */
inline std::string actionName( bool gamepad, const SettingsS &s )
{
    return gamepad ? padButtonName( s.m_pad[PA_ACTION] ) : keyName( s.m_keys[KA_ACTION] );
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return what to press for the second button: the pad's bound button, or the bound key
 */
inline std::string secondName( bool gamepad, const SettingsS &s )
{
    return gamepad ? padButtonName( s.m_pad[PA_SECOND] ) : keyName( s.m_keys[KA_SECOND] );
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return what to press for the view and the replay: the pad's bound button, or the bound key
 */
inline std::string cameraName( bool gamepad, const SettingsS &s )
{
    return gamepad ? padButtonName( s.m_pad[PA_CAMERA] ) : keyName( s.m_keys[KA_CAMERA] );
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return what to press to go back: the pad's bound button, or Esc
 */
inline std::string backName( bool gamepad, const SettingsS &s ) { return gamepad ? padButtonName( s.m_pad[PA_BACK] ) : "Esc"; }

/**
 * @param[in] s  the settings (the gamepad's bindings)
 * @return the pad's View button opens the photo mode (no action is bound to it)
 */
inline bool photoPadFree( const SettingsS &s )
{
    for ( int b : s.m_pad )
        if ( b == 13 ) return false;   // GAMEPAD_BUTTON_MIDDLE_LEFT
    return true;
}

/**
 * @param[in] right  the right trigger (else the left one)
 * @return its name on the gamepad in use (RT, R2, ZR ...)
 */
std::string triggerName( bool right );

/** @brief Reads the devices. */
class Input
{
public:
    /**
     * @brief Reads this frame.
     * @param[in] dt  seconds
     * @return the controls
     */
    InputS read( float dt );

    /**
     * @brief The keyboard's bindings.
     * @param[in] keys  raylib key codes by KeyActionE
     */
    void setKeys( const std::array<int, KA_COUNT> &keys ) { m_keys = keys; }

    /**
     * @brief The gamepad's bindings.
     * @param[in] buttons  raylib's GamepadButton by PadActionE
     */
    void setPad( const std::array<int, PA_COUNT> &buttons ) { m_buttons = buttons; }

    /**
     * @brief The left stick's shaping (the options).
     * @param[in] deadZone     % of the travel that counts as the middle
     * @param[in] sensitivity  % (100 straight)
     */
    void setStick( int deadZone, int sensitivity )
    {
        m_deadZone = deadZone;
        m_sensitivity = sensitivity;
    }

    /** @return the bindable gamepad button pressed this frame (raylib's GamepadButton; -1 none) */
    int pressedPadButton() const;

private:
    std::array<int, KA_COUNT> m_keys = defaultKeys();   ///< the bindings
    std::array<int, PA_COUNT> m_buttons = defaultPad(); ///< the gamepad's bindings
    int   m_deadZone = 12;       ///< the left stick's dead zone (%)
    int   m_sensitivity = 100;   ///< the left stick's sensitivity (%)
    int   m_stickDir = 0;    ///< menu direction of the stick last frame
    float m_repeat = 0.0f;   ///< menu repeat timer
    int   m_pad = -1;        ///< the gamepad read last frame (-1 none)
    std::string m_padName;   ///< its name (its kind is found again when it changes)
    bool  m_triggerSeen[2] = {};   ///< each trigger (left, right) has been seen released on this pad
};

}   // namespace coldgold
