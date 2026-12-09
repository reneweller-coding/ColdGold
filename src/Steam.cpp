/**
 * @file Steam.cpp
 * @brief Steamworks, or nothing.
 * @author Rene Weller
 */
#include "Steam.h"

#ifdef COLDGOLD_STEAM
#include <steam/steam_api.h>
#endif

namespace coldgold
{

#ifdef COLDGOLD_STEAM

namespace
{
bool g_steam = false;   ///< SteamAPI_Init went through
}

bool steamInit()
{
    g_steam = SteamAPI_Init();
    if ( g_steam && SteamUserStats() ) SteamUserStats()->RequestCurrentStats();
    return g_steam;
}

void steamShutdown()
{
    if ( g_steam ) SteamAPI_Shutdown();
    g_steam = false;
}

void steamUpdate()
{
    if ( g_steam ) SteamAPI_RunCallbacks();
}

void steamUnlock( const char *id )
{
    if ( !g_steam || !SteamUserStats() ) return;
    SteamUserStats()->SetAchievement( id );
    SteamUserStats()->StoreStats();
}

void steamScore( const std::string &board, int score, bool isTime )
{
    // Finding the board is asynchronous; the call result uploads the score when it comes.
    if ( !g_steam || !SteamUserStats() ) return;
    struct UploadS
    {
        int                                          m_score;
        CCallResult<UploadS, LeaderboardFindResult_t> m_found;
        void found( LeaderboardFindResult_t *r, bool failed )
        {
            if ( !failed && r->m_bLeaderboardFound )
                SteamUserStats()->UploadLeaderboardScore( r->m_hSteamLeaderboard, k_ELeaderboardUploadScoreMethodKeepBest, m_score, nullptr, 0 );
            delete this;
        }
    };
    UploadS *u = new UploadS{ score, {} };
    u->m_found.Set( SteamUserStats()->FindOrCreateLeaderboard( board.c_str(),
                                                               isTime ? k_ELeaderboardSortMethodAscending : k_ELeaderboardSortMethodDescending,
                                                               isTime ? k_ELeaderboardDisplayTypeTimeMilliSeconds : k_ELeaderboardDisplayTypeNumeric ),
                    u, &UploadS::found );
}

#else

bool steamInit()
{
    return false;
}

void steamShutdown() {}

void steamUpdate() {}

void steamUnlock( const char * ) {}

void steamScore( const std::string &, int, bool ) {}

#endif

}   // namespace coldgold
