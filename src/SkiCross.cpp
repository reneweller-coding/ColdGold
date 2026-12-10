/**
 * @file SkiCross.cpp
 * @brief Ski cross: four at once over rollers, banked turns and jumps (still to come: a stand-in).
 * @author Rene Weller
 */
#include "SkiCross.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places ski cross has */
int skiCrossInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string skiCrossInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> skiCrossInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Skicross", "Ski cross" );
}

}   // namespace

const SportInfoS &skiCrossInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SKICROSS;
        i.m_nameDe = "Skicross";
        i.m_nameEn = "Ski cross";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = skiCrossInfoPlaces;
        i.m_placeName = skiCrossInfoPlaceName;
        i.m_make = skiCrossInfoMake;
        i.m_suite = "skicross";
        return i;
    }();
    return info;
}

}   // namespace coldgold
