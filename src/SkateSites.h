/**
 * @file SkateSites.h
 * @brief Where the skaters race: the venues of speed skating (400 m ovals) and of short track (60 by 30 m rinks), each in
 *        a resort of the pool (Resort.h): big modern steel arenas, old wooden halls, small club halls, and open-air
 *        ovals on natural ice (a frozen lake, a fjord, a glacier valley, a floodlit city, a mountain plateau). The
 *        first venue of each sport is the classic one the game started with (a valley's outdoor oval, a night rink).
 *
 * A place of the menu is a venue and a distance in one number: venue * distances + distance. The old places (the
 * distances alone, 0 .. 4) are therefore still the distances at the first venue, and every record is kept per distance
 * (the ice's speed is part of the venue: a fast hall breaks records more easily).
 * @author Rene Weller
 */
#pragma once

#include "IceHall.h"
#include "Resort.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief One venue of the skating sports. */
struct SkateSiteS
{
    const char *m_key;       ///< stable key (never renamed or reordered; only appended)
    const char *m_nameDe;    ///< its name, German (UTF-8)
    const char *m_nameEn;    ///< ... English
    const char *m_resort;    ///< the resort it lies in (Resort.h key: nation, altitude, panorama, village)
    HallKindE   m_hall;      ///< the building (OPEN_AIR: natural ice in the resort's landscape)
    int         m_weather;   ///< open air: its own weather and light (WeatherE; W_NIGHT: floodlit)
    float       m_fill;      ///< how full the stands are 0 .. 1
    float       m_pace;      ///< the ice's own pace (1 plain; steel halls with tempered ice above, natural ice below)
    bool        m_classic;   ///< the game's first venue: its own valley and rink, the code in SkateVenue
};

/** @return the speed skating venues (the 400 m oval) */
const std::vector<SkateSiteS> &longSites();

/** @return the short track venues */
const std::vector<SkateSiteS> &shortSites();

/**
 * @param[in] s  a venue
 * @return its resort
 */
const ResortS &siteResort( const SkateSiteS &s );

/**
 * @param[in] s  a venue
 * @return its ice's speed: its own pace times what the altitude's thin air gives (glideFactor)
 */
float siteIcePace( const SkateSiteS &s );

/**
 * @param[in] s  a venue
 * @return its name in the language of the game
 */
std::string siteName( const SkateSiteS &s );

/**
 * @param[in] s  a venue
 * @return its resort and nation for the picker's column ("Silverpass, AUT")
 */
std::string siteResortColumn( const SkateSiteS &s );

/** @return the stands' quality tier for the crowd (0 low .. 2 high) from the settings' graphics level */
int siteQuality( int graphics );

}   // namespace coldgold
