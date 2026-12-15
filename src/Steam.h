/**
 * @file Steam.h
 * @brief Steamworks, when the game is built with it (COLDGOLD_STEAM and the SDK); otherwise these do nothing.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace coldgold
{

/** @return Steam is there and running (always false without the SDK) */
bool steamInit();

/** @brief Lets Steam go. */
void steamShutdown();

/** @brief Steam's callbacks, once a frame. */
void steamUpdate();

/**
 * @brief Hands an achievement to Steam (the same API names as in achievements()).
 * @param[in] id  its id
 */
void steamUnlock( const char *id );

/**
 * @brief Hands a best time or distance to a Steam leaderboard (made on the first score if it is not there yet).
 * @param[in] board   the leaderboard's name, e.g. "downhill:Teufelsgrat #2"
 * @param[in] score   the score: a time in milliseconds, a distance in centimetres
 * @param[in] isTime  a time (lower is better, shown as a time) or a distance (higher is better)
 */
void steamScore( const std::string &board, int score, bool isTime );

/**
 * @return Steam Cloud is on for the account and for the game (the settings, the records, the career and the ghosts are
 *         kept by Steam's Auto-Cloud, see docs/STEAM.md); always false without the SDK
 */
bool steamCloudActive();

/**
 * @brief Prints what has to be entered in Steamworks for this build: every achievement (id, names and texts in German
 *        and English, tab separated) and the leaderboards the game makes; the state of Steam if it is there
 *        (--steam-list). Works without the SDK too.
 * @return the program's exit code
 */
int steamPrintSetup();

}   // namespace coldgold
