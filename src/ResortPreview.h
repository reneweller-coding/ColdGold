/**
 * @file ResortPreview.h
 * @brief A small preview of the resort pool and the ice halls, started from main.cpp before the game: a camera orbits a
 *        resort's dressed surroundings or an ice hall (or the open-air rink), for screenshots and a frame-time measure.
 *        It does not touch the game.
 *
 * Command line (the usual --size, --graphics, --screenshot FILE --shot-at S [--shot-every T], --quit-after S, --bench,
 * --weather N, --lang de|en work as for the game):
 *
 *     --resort N|KEY|all   a resort: its panorama, terrain, village, lifts, forest, lamps (all: every resort in turn,
 *                          one picture each, FILE_NNN.png)
 *     --hall K|all         an ice hall: 0 old wooden, 1 modern steel, 2 club, 3 open air (all: every kind and rink)
 *     --rink R             its rink: 0 oval, 1 short track, 2 curling, 3 eisstock (default 0)
 *     --view V             0 orbit, 1 low along the ice, 2 across from the stand (halls)
 *     --night              floodlit night (a resort: weather 2; open air: lit)
 *     --angle DEG, --dist M, --height M   the camera (an orbit turns 20 degrees a second unless --angle is given)
 *     --resort-check       the pool's checks without a window (unique keys, nations, panoramas ...)
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

namespace coldgold
{

/**
 * @param[in] argc  the command line
 * @param[in] argv  ... its words
 * @return a preview option (--resort, --hall) is there
 */
bool resortPreviewRequested( int argc, char **argv );

/**
 * @param[in] argc  the command line
 * @param[in] argv  ... its words
 * @return --resort-check is there
 */
bool resortCheckRequested( int argc, char **argv );

/**
 * @brief Runs the pool's checks (no window).
 * @return 0 when all is well
 */
int runResortCheck();

/**
 * @brief Runs the preview (the window and the graphics context exist).
 * @param[in] argc    the command line
 * @param[in] argv    ... its words
 * @param[in] launch  its common options
 * @return the program's exit code
 */
int runResortPreview( int argc, char **argv, const LaunchS &launch );

}   // namespace coldgold
