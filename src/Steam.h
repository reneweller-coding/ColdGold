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

}   // namespace coldgold
