/**
 * @file SnowboardCross.h
 * @brief Snowboard cross: ski cross's courses, heats, cup and camera, ridden by snowboarders. Out of the gate with a
 *        pull on the bars, three paddles with the hands on the snow and two pumps over the start's first waves, all on
 *        the starter's beat; then the board's ride: sideways in a low stance, the rollers pumped, the berms on the edge,
 *        the overtaking and the pre-jump on their rings. Twelve venues on the ski cross courses (real snowboard and ski
 *        cross share their courses), each with its own name, light and weather, and a team format.
 * @author Rene Weller
 */
#pragma once

#include "SkiCrossCourse.h"
#include "SkiCrossPose.h"
#include "SnowboardBody.h"
#include "SportRegistry.h"

namespace coldgold
{

/** @return snowboard cross: its entry for the menu, the game and the checks */
const SportInfoS &snowboardCrossInfo();

/** @return the snowboard cross venues: the ski cross courses under their own names, light and weather (appended only) */
const std::vector<SxCourseSpecS> &snowboardCrossCourses();

/**
 * @brief A snowboarder's body from what ski cross would show of a skier: the crouch in the gate with both hands on the
 *        bars, the pull, the paddles (both hands down on the snow beside the board's nose), the pumps, the low race
 *        stance and its deeper crouch, the legs folding over a roller, the arms out in the air, a stumble, a fall, the
 *        arms up for a win.
 * @param[in] in     what the body shows (ski cross' numbers: m_pole is a paddle, m_skate a pump)
 * @param[in] goofy  right foot forward
 * @return the pose in the rider's frame (SnowboardBody.h)
 */
BoardPoseS boardCrossPose( const SxPoseInS &in, bool goofy );

/**
 * @brief The snowboard cross checks (SnowboardCross.cpp): the venues, a heat on each, the coarse human.
 * @param[in,out] v  the verdict
 */
void snowboardCrossCheck( VerdictS &v );

}   // namespace coldgold
