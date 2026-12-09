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
 * @brief Once per frame: mixes knocks and hum and sends them to the pads.
 * @param[in] dt  seconds
 */
void rumbleUpdate( float dt );

}   // namespace coldgold
