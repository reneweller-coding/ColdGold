/**
 * @file XcSprint.cpp
 * @brief The cross-country sprint: a short loop, qualification and heats. Still a stand-in: the entry returns the placeholder; the discipline's own files replace it.
 * @author Rene Weller
 */
#include "XcSprint.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places there are (one, until the discipline has its own) */
int xcSprintPlaces()
{
    return 1;
}

/**
 * @param[in] place  a place
 * @return its name
 */
std::string xcSprintPlaceName( int place )
{
    ( void )place;
    return L( "Sprintstrecke", "Sprint course" );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the stand-in
 */
std::unique_ptr<Sport> xcSprintMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Langlauf-Sprint", "Cross-country sprint" );
}

/**
 * @param[in] s      the settings
 * @param[in] place  the place
 * @return the menu's line on it
 */
std::string xcSprintLine( const SettingsS &s, int place )
{
    ( void )s;
    ( void )place;
    return L( "kommt bald: Qualifikation und K.-o.-Runden auf der Sprintstrecke", "coming soon: qualifying and knock-out heats on the sprint course" );
}

}   // namespace

const SportInfoS &xcSprintInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_XC_SPRINT;
        i.m_nameDe = "Langlauf-Sprint";
        i.m_nameEn = "Cross-country sprint";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = xcSprintPlaces;
        i.m_placeName = xcSprintPlaceName;
        i.m_make = xcSprintMake;
        i.m_info = xcSprintLine;
        return i;
    }();
    return info;
}

}   // namespace coldgold
