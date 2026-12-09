/**
 * @file Input.h
 * @brief Keyboard and gamepad (the Steam Deck's controls through Steam Input) read into what the game needs.
 * @author Rene Weller
 */
#pragma once

#include "Jumper.h"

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
    bool       m_hold = false;         ///< the action button is held (the downhill's tuck)
    bool       m_alt = false;          ///< the second button held (X, Shift: the biathlete holds his breath)
    bool       m_gamepad = false;      ///< a gamepad is there
};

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

private:
    int   m_stickDir = 0;    ///< menu direction of the stick last frame
    float m_repeat = 0.0f;   ///< menu repeat timer
};

}   // namespace coldgold
