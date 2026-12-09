/**
 * @file Achievements.h
 * @brief The achievements: kept in the settings, shown when they come, handed on to Steam when it is there.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <string>

namespace coldgold
{

/** @brief One achievement. */
struct AchievementS
{
    const char *m_id;       ///< stable name (the settings, Steam's API name)
    const char *m_name;     ///< shown name (German)
    const char *m_nameEn;   ///< ... English
    const char *m_how;      ///< how to get it (German)
    const char *m_howEn;    ///< ... English
};

/** @return all of them, in the order they are shown */
const AchievementS *achievements();

/** @return how many there are */
int achievementCount();

/**
 * @brief Allows them or not (not in the demo, where the computer plays).
 * @param[in] on  allowed
 */
void achievementsEnable( bool on );

/**
 * @brief Gives one, once: kept in the settings, shown, and handed to Steam.
 * @param[in,out] s   the settings
 * @param[in]     id  its id
 * @return it is new
 */
bool unlockAchievement( SettingsS &s, const char *id );

/**
 * @brief The next one to show.
 * @param[out] index  its index in achievements()
 * @return there is one (it is taken from the queue)
 */
bool nextAchievementToast( int &index );

}   // namespace coldgold
