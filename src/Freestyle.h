/**
 * @file Freestyle.h
 * @brief Freestyle skiing: aerials and moguls.
 * @author Rene Weller
 */
#pragma once

#include "SportRegistry.h"

namespace coldgold
{

/** @return aerials: its entry for the menu, the game and the checks */
const SportInfoS &aerialsInfo();

/** @return moguls: its entry for the menu, the game and the checks */
const SportInfoS &mogulsInfo();

}   // namespace coldgold
