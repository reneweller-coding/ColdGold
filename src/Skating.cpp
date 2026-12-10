/**
 * @file Skating.cpp
 * @brief Speed skating on the 400 m oval and short track (still to come: a stand-in).
 * @author Rene Weller
 */
#include "Skating.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places speed skating has */
int speedSkatingInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string speedSkatingInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> speedSkatingInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Eisschnelllauf", "Speed skating" );
}

/** @return how many places short track has */
int shortTrackInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string shortTrackInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> shortTrackInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Shorttrack", "Short track" );
}

}   // namespace

const SportInfoS &speedSkatingInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SPEEDSKATE;
        i.m_nameDe = "Eisschnelllauf";
        i.m_nameEn = "Speed skating";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Distance";
        i.m_placeCount = speedSkatingInfoPlaces;
        i.m_placeName = speedSkatingInfoPlaceName;
        i.m_make = speedSkatingInfoMake;
        i.m_suite = "skating";
        return i;
    }();
    return info;
}

const SportInfoS &shortTrackInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SHORTTRACK;
        i.m_nameDe = "Shorttrack";
        i.m_nameEn = "Short track";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Distance";
        i.m_placeCount = shortTrackInfoPlaces;
        i.m_placeName = shortTrackInfoPlaceName;
        i.m_make = shortTrackInfoMake;
        return i;
    }();
    return info;
}

}   // namespace coldgold
