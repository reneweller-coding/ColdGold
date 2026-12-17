/**
 * @file Skating.h
 * @brief Speed skating on the 400 m oval and short track.
 * @author Rene Weller
 */
#pragma once

#include "SportRegistry.h"

namespace coldgold
{

/**
 * @brief Tells which "Erste Schritte" speed skating shows: the sport sets it when it is made, the menu asks for the
 *        tutorial after that.
 * @param[in] mode  0 the pairs' distances, 1 the mass start, 2 the team pursuit
 */
void setSkatingTutorialMode( int mode );

/** @return speed skating: its entry for the menu, the game and the checks */
const SportInfoS &speedSkatingInfo();

/** @return short track: its entry for the menu, the game and the checks */
const SportInfoS &shortTrackInfo();

}   // namespace coldgold
