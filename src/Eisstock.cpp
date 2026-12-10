/**
 * @file Eisstock.cpp
 * @brief Eisstockschießen (ice stock sport) (still to come: a stand-in).
 * @author Rene Weller
 */
#include "Eisstock.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places ice stock sport has */
int eisstockInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string eisstockInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> eisstockInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Eisstockschie\xC3\x9F" "en", "Ice stock sport" );
}

}   // namespace

const SportInfoS &eisstockInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_EISSTOCK;
        i.m_nameDe = "Eisstockschie\xC3\x9F" "en";
        i.m_nameEn = "Ice stock sport";
        i.m_placeDe = "Bewerb";
        i.m_placeEn = "Event";
        i.m_placeCount = eisstockInfoPlaces;
        i.m_placeName = eisstockInfoPlaceName;
        i.m_make = eisstockInfoMake;
        i.m_suite = "eisstock";
        return i;
    }();
    return info;
}

}   // namespace coldgold
