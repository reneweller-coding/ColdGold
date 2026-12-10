/**
 * @file Skating.h
 * @brief Speed skating on the 400 m oval and short track.
 * @author Rene Weller
 */
#pragma once

#include "SportRegistry.h"

namespace coldgold
{

/** @return speed skating: its entry for the menu, the game and the checks */
const SportInfoS &speedSkatingInfo();

/** @return short track: its entry for the menu, the game and the checks */
const SportInfoS &shortTrackInfo();

}   // namespace coldgold
