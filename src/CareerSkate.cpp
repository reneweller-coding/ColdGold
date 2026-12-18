/**
 * @file CareerSkate.cpp
 * @brief Keeps the career's numbers for the speed skating places (Career.h) true to the sport's own enum. They live in a file
 *        of their own because SpeedSkating.h and Curling.h (which the pool includes) both declare a struct of the name FootS.
 * @author Rene Weller
 */
#include "Career.h"
#include "SpeedSkating.h"

namespace coldgold
{

static_assert( CareerSkatePlaces == static_cast<int>( SpeedPlaces ), "the speed skating places changed: Career.h follows them" );
static_assert( CareerSkateTeam == static_cast<int>( SP_TEAM ), "the team pursuit's place changed: Career.h follows it" );
static_assert( CareerSkate500 == static_cast<int>( SP_500 ), "the 500 m's place changed: Career.h follows it" );

}   // namespace coldgold
