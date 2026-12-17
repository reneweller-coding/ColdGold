/**
 * @file BigAirInternal.h
 * @brief What the big air's files share: its numbers and the lists the trick's menu goes through.
 * @author Rene Weller
 */
#pragma once

#include "Snowboard.h"

#include <vector>

namespace coldgold
{

constexpr float BigAirComHeight = 0.80f;        ///< the centre of mass above the board, the rider upright (m)
constexpr float BigAirKickerLength = 13.0f;     ///< the curve into the lip (m)
constexpr float BigAirDragK = 0.0024f;          ///< the open body's drag in the air (1/m)
constexpr float BigAirAmplitudeReach = 8.5f;    ///< the height above the lip that earns the full amplitude (m)

/**
 * @param[in] f  a family
 * @return the turns the menu offers for it
 */
const std::vector<int> &bigAirDegrees( BoardFamilyE f );

/**
 * @param[in] f    a family
 * @param[in] deg  a turn
 * @return the turn of the family's list nearest to it
 */
int bigAirNearestDegrees( BoardFamilyE f, int deg );

/**
 * @param[in] t           a trick
 * @param[in] difficulty  0 .. 2
 * @return the trick is within what the level calls safe
 */
bool bigAirSafe( const BoardTrickS &t, int difficulty );

}   // namespace coldgold
