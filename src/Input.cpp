/**
 * @file Input.cpp
 * @brief Device reading.
 * @author Rene Weller
 */
#include "Input.h"

#include "MathUtil.h"

namespace coldgold
{

namespace
{

/**
 * @brief A stick axis with a dead zone, rescaled to the full range.
 * @param[in] v  raw -1..1
 * @return shaped -1..1
 */
float shaped( float v )
{
    const float dead = 0.12f;
    if ( std::fabs( v ) < dead ) return 0.0f;
    return clampf( ( v - std::copysign( dead, v ) ) / ( 1.0f - dead ), -1.0f, 1.0f );
}

}   // namespace

InputS Input::read( float dt )
{
    InputS     in;
    const bool alt = IsKeyDown( KEY_LEFT_ALT ) || IsKeyDown( KEY_RIGHT_ALT );
    const bool left = IsKeyDown( KEY_LEFT ) || IsKeyDown( KEY_A );
    const bool right = IsKeyDown( KEY_RIGHT ) || IsKeyDown( KEY_D );
    const bool up = IsKeyDown( KEY_UP ) || IsKeyDown( KEY_W );
    const bool down = IsKeyDown( KEY_DOWN ) || IsKeyDown( KEY_S );
    in.m_jump.m_balance = ( right ? 1.0f : 0.0f ) - ( left ? 1.0f : 0.0f );
    in.m_jump.m_posture = ( down ? 1.0f : 0.0f ) - ( up ? 1.0f : 0.0f );
    in.m_jump.m_action = IsKeyPressed( KEY_SPACE ) || ( IsKeyPressed( KEY_ENTER ) && !alt );
    in.m_hold = IsKeyDown( KEY_SPACE );
    in.m_alt = IsKeyDown( KEY_LEFT_SHIFT ) || IsKeyDown( KEY_RIGHT_SHIFT );
    in.m_up = IsKeyPressed( KEY_UP ) || IsKeyPressed( KEY_W );
    in.m_down = IsKeyPressed( KEY_DOWN ) || IsKeyPressed( KEY_S );
    in.m_left = IsKeyPressed( KEY_LEFT ) || IsKeyPressed( KEY_A );
    in.m_right = IsKeyPressed( KEY_RIGHT ) || IsKeyPressed( KEY_D );
    in.m_accept = IsKeyPressed( KEY_SPACE ) || ( IsKeyPressed( KEY_ENTER ) && !alt ) || IsKeyPressed( KEY_KP_ENTER );
    in.m_back = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACKSPACE );
    in.m_pause = IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_P );
    in.m_camera = IsKeyPressed( KEY_C );
    in.m_fullscreen = IsKeyPressed( KEY_F11 ) || ( alt && IsKeyPressed( KEY_ENTER ) );

    int pad = -1;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) )
        {
            pad = i;
            break;
        }
    in.m_gamepad = pad >= 0;
    if ( pad < 0 ) return in;

    const float sx = shaped( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ) );
    const float sy = shaped( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_Y ) );
    if ( std::fabs( sx ) > std::fabs( in.m_jump.m_balance ) ) in.m_jump.m_balance = sx;
    if ( std::fabs( sy ) > std::fabs( in.m_jump.m_posture ) ) in.m_jump.m_posture = sy;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) in.m_jump.m_balance = -1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) in.m_jump.m_balance = 1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_UP ) ) in.m_jump.m_posture = -1.0f;
    if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN ) ) in.m_jump.m_posture = 1.0f;
    const bool a = IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN );
    in.m_jump.m_action = in.m_jump.m_action || a || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    in.m_accept = in.m_accept || a;
    in.m_hold = in.m_hold || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) ||
                IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    in.m_back = in.m_back || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT );
    in.m_alt = in.m_alt || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) ||
               IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2 );
    in.m_pause = in.m_pause || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_MIDDLE_RIGHT );
    in.m_camera = in.m_camera || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_RIGHT_FACE_UP );
    in.m_up = in.m_up || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_UP );
    in.m_down = in.m_down || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_DOWN );
    in.m_left = in.m_left || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT );
    in.m_right = in.m_right || IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT );

    // The stick moves through the menus too, with a repeat.
    int dir = 0;
    if ( sy < -0.6f )
        dir = 1;
    else if ( sy > 0.6f )
        dir = 2;
    else if ( sx < -0.6f )
        dir = 3;
    else if ( sx > 0.6f )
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
