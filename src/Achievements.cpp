/**
 * @file Achievements.cpp
 * @brief The achievements.
 * @author Rene Weller
 */
#include "Achievements.h"

#include "Steam.h"

#include <cstring>
#include <deque>

namespace coldgold
{

namespace
{

const AchievementS List[] = {
    { "FIRST_JUMP", "Abgehoben", "Lift-off", "Einen Sprung gestanden", "Land a jump on your feet" },
    { "K_POINT", "\xC3\x9C" "ber den K-Punkt", "Past the K point", "Hinter dem K-Punkt gelandet und gestanden",
      "Land beyond the K point and stay up" },
    { "HILL_SIZE", "Hill Size", "Hill size", "Hinter der Hill Size gestanden", "Land beyond the hill size and stay up" },
    { "FLYING_200", "Skiflieger", "Ski flyer", "200 Meter weit gestanden", "Land a 200-metre jump" },
    { "PERFECT_JUMP", "Lehrbuchsprung", "Textbook jump", "Perfekter Absprung und sauberer Telemark",
      "A perfect take-off and a clean telemark" },
    { "JUMP_WIN", "Schanzensieg", "Hill winner", "Einen Skisprung-Wettkampf gewonnen", "Win a ski jumping competition" },
    { "TOUR_WIN", "Tourneesieger", "Tour winner", "Die Tournee \xC3\xBC" "ber vier Schanzen gewonnen", "Win the four-hill tour" },
    { "DOWNHILL_WIN", "Abfahrtsk\xC3\xB6nig", "Downhill king", "Ein Abfahrtsrennen gewonnen", "Win a downhill race" },
    { "GIANT_WIN", "Torj\xC3\xA4" "ger", "Gate keeper", "Einen Riesenslalom gewonnen", "Win a giant slalom" },
    { "BOB_WIN", "Eiskanal", "Ice channel", "Ein Bobrennen gewonnen", "Win a bobsleigh race" },
    { "SKELETON_WIN", "Kopf voran", "Head first", "Ein Skeletonrennen gewonnen", "Win a skeleton race" },
    { "BIATHLON_WIN", "Ausdauer", "Stamina", "Ein Biathlonrennen gewonnen", "Win a biathlon race" },
    { "BIATHLON_CLEAN", "Null Fehler", "Clean sheet", "Ein Biathlonrennen ohne Fehlschuss", "A biathlon race without a miss" },
    { "CURLING_WIN", "Hammer", "Hammer", "Ein Curlingspiel gewonnen", "Win a curling game" },
    { "GAMES_GOLD3", "Goldregen", "Golden rain", "Drei Goldmedaillen bei einmal Winterspielen", "Three golds in one winter games" },
    { "GAMES_HERO", "Medaillenspiegel", "Top of the table", "Winterspiele an der Spitze des Medaillenspiegels beendet",
      "Finish the winter games top of the medal table" },
};

bool              g_enabled = true;   ///< not in the demo
std::deque<int>   g_toasts;           ///< new ones to show

}   // namespace

const AchievementS *achievements()
{
    return List;
}

int achievementCount()
{
    return static_cast<int>( sizeof( List ) / sizeof( List[0] ) );
}

void achievementsEnable( bool on )
{
    g_enabled = on;
}

bool unlockAchievement( SettingsS &s, const char *id )
{
    if ( !g_enabled ) return false;
    int index = -1;
    for ( int i = 0; i < achievementCount(); ++i )
        if ( std::strcmp( List[i].m_id, id ) == 0 ) index = i;
    if ( index < 0 || !s.m_achievements.insert( id ).second ) return false;
    g_toasts.push_back( index );
    steamUnlock( id );
    return true;
}

bool nextAchievementToast( int &index )
{
    if ( g_toasts.empty() ) return false;
    index = g_toasts.front();
    g_toasts.pop_front();
    return true;
}

}   // namespace coldgold
