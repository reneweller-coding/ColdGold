/**
 * @file SportRegistry.h
 * @brief The disciplines that live in their own files: what the menu, the game and the checks need of each one, so
 *        that a new discipline touches little outside its own files.
 * @author Rene Weller
 */
#pragma once

#include "Sport.h"

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The verdict of the checks (--sim --check): numbers out of range fail and are printed. */
struct VerdictS
{
    bool m_check = false;   ///< numbers out of range fail
    int  m_failures = 0;    ///< how many failed

    /**
     * @brief One check.
     * @param[in] bad    it failed
     * @param[in] what   what was checked
     * @param[in] value  the number found
     */
    void fail( bool bad, const std::string &what, float value )
    {
        if ( !m_check || !bad ) return;
        std::printf( "  !! %s: %.2f\n", what.c_str(), value );
        ++m_failures;
    }
};

/** @brief A discipline in its own files: its names, its places, how it starts, its menu lines and its checks. */
struct SportInfoS
{
    int         m_discipline = -1;     ///< its DisciplineE
    const char *m_nameDe = "";         ///< its name, German
    const char *m_nameEn = "";         ///< its name, English
    const char *m_placeDe = "Ort";     ///< what the menu calls its places ("Piste", "Strecke", "Bahn"), German
    const char *m_placeEn = "Venue";   ///< ... English
    int ( *m_placeCount )() = nullptr;                                          ///< how many places (at least one)
    std::string ( *m_placeName )( int place ) = nullptr;                        ///< a place's name on the screen
    std::unique_ptr<Sport> ( *m_make )( SportContextS &c, int place ) = nullptr;   ///< the discipline, ready to go
    std::string ( *m_info )( const SettingsS &s, int place ) = nullptr;   ///< the menu's line on the place (length, best)
    std::string ( *m_help )( bool gamepad, const SettingsS &s ) = nullptr;   ///< the menu's line on the controls
    const char *m_suite = nullptr;               ///< the suite of its checks (--sim --check --suite NAME), or none
    void ( *m_check )( VerdictS &v ) = nullptr;   ///< its checks
    std::string ( *m_placeResort )( int place ) = nullptr;   ///< a place's resort and nation for the place chooser ("Gamskar, AUT"), or none
    int         m_placeSub = 0;                  ///< more than 1: the places are venue * m_placeSub + sub (the chooser lists the venues, left/right picks the sub: a distance)
    std::string ( *m_placeVenue )( int place ) = nullptr;     ///< with m_placeSub: the venue's name alone
    std::string ( *m_placeSubName )( int place ) = nullptr;   ///< with m_placeSub: the sub's name alone ("1000 m")
    const TutorialS *( *m_tutorial )() = nullptr;   ///< its "Erste Schritte" (Tutorial.h), or none: the menu hides the entry
    int ( *m_placeLight )( int place ) = nullptr;   ///< a place's own light (WeatherE) as its sport takes it: the slate, the ceremony, the career's snow (none: sunny)
    bool ( *m_placeIndoor )( int place ) = nullptr;   ///< a place under a roof (a hall: the slate names no weather), or none: all outdoors
};

/** @return the disciplines in their own files, in DisciplineE order */
const std::vector<const SportInfoS *> &newSports();

/**
 * @param[in] discipline  a DisciplineE
 * @return its entry, or null (the first ones, which the game knows itself, and the series)
 */
const SportInfoS *sportInfo( int discipline );

/**
 * @brief A discipline still to come: its name on a quiet picture, back to the menu with any button.
 * @param[in] c       the context
 * @param[in] nameDe  its name, German
 * @param[in] nameEn  its name, English
 * @return the stand-in
 */
std::unique_ptr<Sport> makePlaceholder( SportContextS &c, const char *nameDe, const char *nameEn );

}   // namespace coldgold
