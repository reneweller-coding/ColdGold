/**
 * @file Steam.cpp
 * @brief Steamworks, or nothing. Everything that needs the SDK sits between #ifdef COLDGOLD_STEAM and its #else, in one
 *        place, and is small: the default build (without the flag) compiles only the empty functions below it.
 * @author Rene Weller
 */
#include "Steam.h"

#include "Achievements.h"

#include <cstdio>

#ifdef COLDGOLD_STEAM
#include <steam/steam_api.h>

#include <set>
#include <string>
#endif

namespace coldgold
{

#ifdef COLDGOLD_STEAM

namespace
{

bool                  g_steam = false;        ///< SteamAPI_Init went through
bool                  g_statsReady = false;   ///< Steam has sent the user's stats: achievements can be set now
std::set<std::string> g_pending;              ///< achievements earned before the stats came (Steam would refuse them)

/**
 * @brief Sets one achievement (once: Steam keeps what it has).
 * @param[in] id  its API name
 * @return something new was set (the stats want storing)
 */
bool setAchievement( const std::string &id )
{
    bool already = false;
    if ( !SteamUserStats()->GetAchievement( id.c_str(), &already ) ) return false;   // not in the app's list: nothing to set
    return !already && SteamUserStats()->SetAchievement( id.c_str() );
}

/** @brief Steam's callbacks the game listens to. */
class HooksC
{
public:
    HooksC() : m_received( this, &HooksC::onStatsReceived ) {}

    /** @brief The user's stats and achievements are there: what was earned meanwhile is handed over, in one store. */
    void onStatsReceived( UserStatsReceived_t *r )
    {
        if ( r->m_eResult != k_EResultOK || CGameID( r->m_nGameID ).AppID() != SteamUtils()->GetAppID() ) return;
        g_statsReady = true;
        bool fresh = false;
        for ( const std::string &id : g_pending ) fresh = setAchievement( id ) || fresh;
        g_pending.clear();
        if ( fresh ) SteamUserStats()->StoreStats();
    }

    CCallback<HooksC, UserStatsReceived_t, false> m_received;   ///< the stats' arrival
};

HooksC *g_hooks = nullptr;   ///< made after SteamAPI_Init

}   // namespace

bool steamInit()
{
    g_steam = SteamAPI_Init();
    if ( g_steam && SteamUserStats() )
    {
        g_hooks = new HooksC;
        SteamUserStats()->RequestCurrentStats();
    }
    return g_steam;
}

void steamShutdown()
{
    delete g_hooks;
    g_hooks = nullptr;
    if ( g_steam ) SteamAPI_Shutdown();
    g_steam = false;
    g_statsReady = false;
}

void steamUpdate()
{
    if ( g_steam ) SteamAPI_RunCallbacks();
}

void steamUnlock( const char *id )
{
    if ( !g_steam || !SteamUserStats() ) return;
    if ( !g_statsReady )
    {
        g_pending.insert( id );
        return;
    }
    if ( setAchievement( id ) ) SteamUserStats()->StoreStats();
}

void steamScore( const std::string &board, int score, bool isTime )
{
    // Finding the board is asynchronous; the call result uploads the score when it comes. A board that is not there yet
    // is made (sorted and shown as the call says); one made in Steamworks beforehand with the same name is used as is.
    if ( !g_steam || !SteamUserStats() ) return;
    struct UploadS
    {
        int                                           m_score;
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

bool steamCloudActive()
{
    return g_steam && SteamRemoteStorage() && SteamRemoteStorage()->IsCloudEnabledForAccount() && SteamRemoteStorage()->IsCloudEnabledForApp();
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

bool steamCloudActive()
{
    return false;
}

#endif

int steamPrintSetup()
{
    // Tab separated, so it can be pasted into a spreadsheet or the Steamworks pages.
    std::printf( "# Achievements: API name, name DE, name EN, description DE, description EN\n" );
    for ( int i = 0; i < achievementCount(); ++i )
    {
        const AchievementS &a = achievements()[i];
        std::printf( "%s\t%s\t%s\t%s\t%s\n", a.m_id, a.m_name, a.m_nameEn, a.m_how, a.m_howEn );
    }
    std::printf( "\n# Leaderboards (made on the first record; a board made in Steamworks with the same name is used): name pattern, sort, unit\n" );
    const char *const boards[][3] = {
        { "hill:<hill>", "descending", "distance in centimetres" },
        { "downhill:<course #version>, giant:<...>, slalom:<...>, parallel:<...>, skicross:<...>", "ascending", "time in milliseconds" },
        { "bob:<track #version>, skeleton:<...>, luge:<...>", "ascending", "time in milliseconds" },
        { "biathlon:<venue>, skimo:<course>, speedskate:<venue key>, shorttrack:<venue key>", "ascending", "time in milliseconds" },
        { "aerials:<venue>, moguls:<course>", "descending", "judges' points times 100" },
        { "eisstock:<place key>", "descending", "points of a game or of the target shooting" },
        { "career:season", "descending", "World Cup points of the best career season" } };
    for ( const auto &b : boards ) std::printf( "%s\t%s\t%s\n", b[0], b[1], b[2] );
    std::printf( "\n# Steam: %s, Cloud: %s\n", steamInit() ? "running" : "not running (or built without COLDGOLD_STEAM)", steamCloudActive() ? "on" : "off" );
    steamShutdown();
    return 0;
}

}   // namespace coldgold
