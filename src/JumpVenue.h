/**
 * @file JumpVenue.h
 * @brief What the ski jumping hills and the Nordic combined's cross-country loops share with the resort pool: the resort
 *        of a hill (its panorama, village, forest and lamps come from it), the place chooser's resort column, and the
 *        Nordic combined's venue: the hill and the loop in the very same resort, so the scenery of the jump and of the
 *        race match.
 * @author Rene Weller
 */
#pragma once

#include "Biathlon.h"
#include "Hill.h"
#include "Resort.h"

#include <string>

namespace coldgold
{

/**
 * @param[in] spec  a hill
 * @return its resort, or null for a classic hill (its own scenery)
 */
const ResortS *hillResort( const HillSpecS &spec );

/**
 * @param[in] index  a hill's number
 * @return its resort and nation for the place chooser ("Outer Harbour, NOR"), a dash for a classic hill
 */
std::string hillResortColumn( int index );

/**
 * @param[in] spec     a hill
 * @param[in] weather  a WeatherE, or below 0 for the hill's own
 * @return the light of the hill in that weather (a resort hill's: the resort's haze and tint)
 */
LightS hillLight( const HillSpecS &spec, int weather = -1 );

/** @return how many Nordic combined venues there are (one for every hill) */
int nordicVenueCount();

/**
 * @param[in] hill  a hill's number
 * @return the venue of the Nordic combined's race on that hill's resort: the loop's shape, climb, light and resort
 */
BiathlonVenueS nordicVenue( int hill );

/**
 * @brief The Nordic combined's best race on a hill (the race alone, 3 x 750 m): its own record ("nordic:" and the hill's
 *        name). Until version 0.3.0 the race ran on the biathlon loop chosen in the biathlon's menu, whatever the hill,
 *        and its record was kept under the loop's name ("nordic:Hochmoor"); such an old record counts on the eight hills
 *        there were then, when it is the better one.
 * @param[in] s     the settings
 * @param[in] hill  a hill's number
 * @return the best time (s), 0 when there is none
 */
float nordicBest( const SettingsS &s, int hill );

}   // namespace coldgold
