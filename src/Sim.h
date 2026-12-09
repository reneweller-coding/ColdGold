/**
 * @file Sim.h
 * @brief The checks without a window: every hill with computer jumpers of every skill, every downhill course and bob
 *        track with the computer racer and crew, curling's physics, rules and a computer game, the settings file.
 *        Prints the numbers and (with check) fails when one is out of its range.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace coldgold
{

/**
 * @brief Runs the checks.
 * @param[in] check  fail (return 1) when a number is out of its range
 * @param[in] suite  only this part: jumping, downhill, bob, curling or settings ("" all)
 * @return 0 when all is well
 */
int runSimulation( bool check, const std::string &suite = "" );

}   // namespace coldgold
