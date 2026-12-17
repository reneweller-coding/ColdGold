/**
 * @file BigAir.cpp
 * @brief Snowboard big air: one big kicker, three runs, a trick each. Still a stand-in: the entry returns the placeholder; the discipline's own files replace it.
 * @author Rene Weller
 */
#include "BigAir.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places there are (one, until the discipline has its own) */
int bigAirPlaces()
{
    return 1;
}

/**
 * @param[in] place  a place
 * @return its name
 */
std::string bigAirPlaceName( int place )
{
    ( void )place;
    return L( "Big-Air-Schanze", "Big air kicker" );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the stand-in
 */
std::unique_ptr<Sport> bigAirMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Snowboard Big Air", "Snowboard Big Air" );
}

/**
 * @param[in] s      the settings
 * @param[in] place  the place
 * @return the menu's line on it
 */
std::string bigAirLine( const SettingsS &s, int place )
{
    ( void )s;
    ( void )place;
    return L( "kommt bald: ein Sprung, drei Versuche, Tricks im Takt", "coming soon: one kicker, three runs, tricks on the beat" );
}

}   // namespace

const SportInfoS &bigAirInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_BIGAIR;
        i.m_nameDe = "Snowboard Big Air";
        i.m_nameEn = "Snowboard Big Air";
        i.m_placeDe = "Anlage";
        i.m_placeEn = "Venue";
        i.m_placeCount = bigAirPlaces;
        i.m_placeName = bigAirPlaceName;
        i.m_make = bigAirMake;
        i.m_info = bigAirLine;
        return i;
    }();
    return info;
}

}   // namespace coldgold
