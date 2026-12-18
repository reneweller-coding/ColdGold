/**
 * @file CareerInternal.h
 * @brief What the career's files share and the outside does not need: the places of the rivals in an event, the goals'
 *        bookkeeping, the choice of the headline.
 * @author Rene Weller
 */
#pragma once

#include "Career.h"

namespace coldgold
{

/**
 * @brief The places of the ten rivals in an event, their points and the head-to-head, and the table the career screen shows.
 *        The rivals race by their strength in the sport, with the luck of the day, beside strangers of the field; the
 *        player is where he finished.
 * @param[in,out] c           the career (the rivals' points and head-to-head; m_last's table)
 * @param[in]     ev          the event
 * @param[in]     eventIndex  its number in the calendar
 * @param[in]     place       the player's place (0: did not finish)
 * @param[in]     field       how many raced
 * @param[out]    rivalPlace  the place of each rival
 */
void careerPlaceRivals( CareerS &c, const CalEventS &ev, int eventIndex, int place, int field, std::vector<int> &rivalPlace );

/**
 * @brief The goals of the season look at the event.
 * @param[in,out] c             the career (the goals; the looks they unlock)
 * @param[in]     ev            the event
 * @param[in]     place         the player's place (0: none)
 * @param[in]     rivalPlace    the places of the rivals
 * @param[in]     perfectEnd    ski jumping: the perfect take-offs at the end of this event's jumps, in a row
 * @param[in]     perfectAll    ... every jump of the event was perfect (the run in a row goes on from the last event)
 */
void careerUpdateGoals( CareerS &c, const CalEventS &ev, int place, const std::vector<int> &rivalPlace, int perfectEnd, bool perfectAll );

/**
 * @brief Chooses the headline of the event that was just run (the most newsworthy thing about it).
 * @param[in]  c           the career (after the event)
 * @param[in]  ev          the event
 * @param[in]  place       the player's place
 * @param[in]  tookLead    the player is now first in the World Cup (and was not)
 * @param[in]  rivalPlace  the places of the rivals
 * @return the headline
 */
NewsS careerChooseNews( const CareerS &c, const CalEventS &ev, int place, bool tookLead, const std::vector<int> &rivalPlace );

/**
 * @param[in] c  the career
 * @param[in] g  a goal
 * @return its numbers as one number, for a headline (the kind, the discipline and the target)
 */
int careerGoalCode( const GoalS &g );

}   // namespace coldgold
