/**
 * @file Slalom.h
 * @brief Slalom, the night slalom and the parallel slalom.
 * @author Rene Weller
 */
#pragma once

#include "SportRegistry.h"

namespace coldgold
{

/** @return slalom: its entry for the menu, the game and the checks */
const SportInfoS &slalomInfo();

/** @return parallel slalom: its entry for the menu, the game and the checks */
const SportInfoS &parallelInfo();

}   // namespace coldgold
