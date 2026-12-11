/**
 * @file SkiCross.h
 * @brief Ski cross: four at once over rollers, banked turns and jumps.
 * @author Rene Weller
 */
#pragma once

#include "SportRegistry.h"

namespace coldgold
{

/** @return ski cross: its entry for the menu, the game and the checks */
const SportInfoS &skiCrossInfo();

/**
 * @brief The ski cross checks (SkiCrossCheck.cpp).
 * @param[in,out] v  the verdict
 */
void skiCrossCheck( VerdictS &v );

}   // namespace coldgold
