/**
 * @file JumpAssist.h
 * @brief What the game does for a ski jumper who has not got the hands for it (the option "Hilfen": on the beginner's
 *        difficulty by default): the V opens by itself right after the take-off, the body is held level in the track and
 *        in the air, and the landing position is taken at the best moment when the player has not pressed by then. What
 *        stays the player's is the one clear task of the jump: the take-off, pressed when the ring on the bar closes.
 *
 * Also the timing of the landing's cue, shared by the HUD and the checks: the telemark is best set LandIdeal seconds
 * before the snow; the judges find no fault from CleanTelemarkLate to CleanTelemarkEarly (Jumper.h).
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "Jumper.h"
#include "Sport.h"

namespace coldgold
{

/** @brief The telemark's best moment: seconds before the skis meet the snow. */
constexpr float LandIdeal = 0.46f;

/** @brief Which of the jump's secondary actions the game does. */
struct JumpAssistS
{
    bool m_v = false;       ///< the V opens by itself
    bool m_level = false;   ///< the balance in the track and the body in the air are held level
    bool m_land = false;    ///< the telemark is set at the best moment if the player has not
};

/**
 * @param[in] s           the settings (the option)
 * @param[in] difficulty  the difficulty
 * @return what the game does for the player
 */
JumpAssistS jumpAssist( const SettingsS &s, int difficulty );

/**
 * @brief The controls with the game's help added (the player's own always count).
 * @param[in] in  what the player does
 * @param[in] j   the jump so far
 * @param[in] a   the help
 * @return the controls for the next step
 */
JumpInputS assistedInput( const JumpInputS &in, const Jumper &j, const JumpAssistS &a );

/**
 * @param[in] level  the difficulty: 0 beginner, 1 normal, 2 expert
 * @return the windows of the take-off's cue: perfect is the physics' perfect window, good the range that still jumps well
 */
CueWindowS takeoffCueWindow( int level );

/** @return the windows of the landing's cue: perfect and good are what the judges find no fault with */
CueWindowS landingCueWindow();

/**
 * @param[in] t  how the take-off went
 * @return the word the cue says
 */
CueVerdictE takeoffVerdict( TakeoffE t );

/**
 * @param[in] r  a landed jump
 * @return the word the cue says for the telemark (NONE: no jump yet)
 */
CueVerdictE landingVerdict( const JumpReportS &r );

}   // namespace coldgold
