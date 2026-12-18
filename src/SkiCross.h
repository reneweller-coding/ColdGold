/**
 * @file SkiCross.h
 * @brief Ski cross: four at once over rollers, banked turns and jumps.
 * @author Rene Weller
 */
#pragma once

#include "SkiCrossCourse.h"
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

/**
 * @brief Ski cross or snowboard cross at a place (the sport is the same: courses, heats, cup, camera).
 * @param[in,out] c      the context
 * @param[in]     place  a place of the discipline (its courses, then the same in the team format)
 * @param[in]     board  snowboard cross (snowboardCrossCourses(), the riders on boards)
 * @return the discipline
 */
std::unique_ptr<Sport> makeCrossSport( SportContextS &c, int place, bool board );

/**
 * @brief The checks of every course (length, height, heats, flights, crashes, a shoved pack, the skills alone) and the
 *        coarse human on them (SkiCrossCheck.cpp); snowboard cross runs them with its riders.
 * @param[in]     specs  the courses
 * @param[in]     board  snowboarders race (and the board's start drill is checked)
 * @param[in,out] v      the verdict
 */
void crossCourseChecks( const std::vector<SxCourseSpecS> &specs, bool board, VerdictS &v );

}   // namespace coldgold
