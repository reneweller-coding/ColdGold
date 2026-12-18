/**
 * @file Rumble.h
 * @brief The gamepad's vibration. raylib's desktop platform (GLFW) has none, so it is done here: XInput on Windows,
 *        force feedback (evdev) on Linux and the Steam Deck. Short knocks fade out by themselves; a steady hum is
 *        asked for every frame.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/** @brief Finds the gamepads that can vibrate. */
void rumbleInit();

/** @brief Stops and lets them go. */
void rumbleShutdown();

/**
 * @brief Turns the vibration on or off (the options).
 * @param[in] on  on
 */
void rumbleEnable( bool on );

/**
 * @brief A knock: strong at once, fading out.
 * @param[in] strong   the big motor 0..1 (deep)
 * @param[in] weak     the small motor 0..1 (buzzing)
 * @param[in] seconds  how long it fades
 */
void rumble( float strong, float weak, float seconds );

/**
 * @brief A steady hum for this frame (ask again every frame).
 * @param[in] strong  the big motor 0..1
 * @param[in] weak    the small motor 0..1
 */
void rumbleHold( float strong, float weak );

/**
 * @brief The game's small vocabulary of knocks: every sport says what happened, the pad says it the same way
 *        everywhere (so a player learns the language once). The numbers live in haptic().
 */
enum class HapticE : int
{
    START,         ///< the start signal: a firm, short knock
    LAUNCH,        ///< leaving the ground (take-off, a jump's edge)
    CUE_PERFECT,   ///< a timing cue hit perfectly: a fine buzz
    CUE_GOOD,      ///< ... hit well: a lighter one
    CUE_MISS,      ///< ... missed: a dull, faint tick
    CONTACT_SOFT,  ///< a gate touched, a pole, a brush with a rival
    CONTACT_HARD,  ///< a gate missed, a wall, a collision
    LANDING_SOFT,  ///< a clean landing (scaled by the amount)
    LANDING_HARD,  ///< a hard landing (scaled by the amount)
    FALL,          ///< a fall or a crash: the long deep one
    FINISH,        ///< over the line
    WIN,           ///< the win: finish with a second, lighter echo
    RECORD         ///< a record: two rising knocks
};

/**
 * @brief A knock of the vocabulary (never in the demo: the pads are off there, see Game).
 * @param[in] kind    what happened
 * @param[in] amount  0..1, how strong within its kind (a landing's impact); 1 the usual
 */
void haptic( HapticE kind, float amount = 1.0f );

/**
 * @brief Once per frame: mixes knocks and hum and sends them to the pads.
 * @param[in] dt  seconds
 */
void rumbleUpdate( float dt );

}   // namespace coldgold
