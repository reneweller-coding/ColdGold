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

/** @return aerials' "Erste Schritte" (FreestyleTutorial.cpp) */
const TutorialS *aerialsTutorial();

/** @return moguls' "Erste Schritte" (FreestyleTutorial.cpp) */
const TutorialS *mogulsTutorial();

/**
 * @brief The aerials' checks with a simulated coarse human (FreestyleCheck.cpp): every venue, taps only at the moments the
 *        rings show and a little off, the beginner's helps, and a player who does nothing.
 * @param[in,out] v  the verdict
 */
void checkAerialsHuman( VerdictS &v );

/**
 * @brief The moguls' checks with a simulated coarse human (FreestyleCheck.cpp): every course, a ring per pair of bumps and
 *        the two jumps' rings, the helps, and a player who does nothing.
 * @param[in,out] v  the verdict
 */
void checkMogulsHuman( VerdictS &v );

}   // namespace coldgold
