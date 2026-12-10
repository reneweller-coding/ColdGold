/**
 * @file EisstockLook.h
 * @brief What the ice stock sport's files share about its looks: the teams' colours, the way from the ice to the
 *        world, the swing's timing.
 * @author Rene Weller
 */
#pragma once

#include "EisstockPlay.h"

namespace coldgold
{

namespace eisstock
{

/** @brief The Hauben of the stocks: blue for the first team, red for the second, grey for a Zielstock. */
const Color CapColor[3] = { { 34, 86, 196, 255 }, { 196, 40, 34, 255 }, { 150, 152, 160, 255 } };
/** @brief The markers on the Stiel (IER 306: luminous green and luminous red), white on a Zielstock. */
const Color MarkColor[3] = { { 120, 255, 60, 255 }, { 255, 40, 70, 255 }, { 240, 240, 240, 255 } };
/** @brief The teams' jackets (main, stripe, trousers); the referee in black. */
const Color SuitA[3] = { { 28, 60, 140, 255 }, { 140, 26, 34, 255 }, { 26, 26, 30, 255 } };
const Color SuitB[3] = { { 236, 236, 240, 255 }, { 236, 196, 70, 255 }, { 220, 220, 220, 255 } };   ///< stripes
const Color SuitC[3] = { { 36, 40, 52, 255 }, { 44, 34, 34, 255 }, { 30, 30, 34, 255 } };           ///< trousers
const Color HatColor[3] = { { 226, 230, 240, 255 }, { 120, 24, 30, 255 }, { 40, 40, 44, 255 } };    ///< knitted caps

/** @brief The backswing's time to its top (s): the longer the hold, the higher it goes, slower near the top. */
constexpr float SwingTop = 2.2f;

/**
 * @param[in] difficulty  0 easy .. 2 hard
 * @return how quickly the backswing rises (its time constant, s; quicker is harder to time)
 */
inline float swingTau( int difficulty )
{
    const float tau[3] = { 1.0f, 0.8f, 0.65f };
    return tau[difficulty < 0 ? 0 : difficulty > 2 ? 2 : difficulty];
}

/**
 * @param[in] t    seconds held
 * @param[in] tau  the backswing's time constant
 * @return the backswing reached 0 .. 1 (rising quickly at first, slowing like a pendulum near its top)
 */
inline float swingAt( float t, float tau )
{
    const float top = 1.0f - std::exp( -SwingTop / tau );
    return clampf( ( 1.0f - std::exp( -t / tau ) ) / top, 0.0f, 1.0f );
}

/**
 * @param[in] p    a backswing 0 .. 1
 * @param[in] tau  the backswing's time constant
 * @return how long the action is held to reach it (the inverse of swingAt)
 */
inline float holdFor( float p, float tau )
{
    const float top = 1.0f - std::exp( -SwingTop / tau );
    return -tau * std::log( std::max( 1.0f - clampf( p, 0.0f, 1.0f ) * top, 1e-4f ) );
}

/**
 * @param[in] p  a point on the ice
 * @param[in] y  the height
 * @return the point in the world (y up)
 */
inline Vector3 onIce( Vector2 p, float y = 0.0f )
{
    return { p.x, y, p.y };
}

}   // namespace eisstock

}   // namespace coldgold
