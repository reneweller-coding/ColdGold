/**
 * @file Sim.h
 * @brief The physics check without a window: builds every hill, lets computer jumpers of every skill jump, prints the
 *        numbers and (with check) fails when a hill does not jump as it should.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/**
 * @brief Runs the check.
 * @param[in] check  fail (return 1) when a number is out of its range
 * @return 0 when all is well
 */
int runSimulation( bool check );

}   // namespace coldgold
