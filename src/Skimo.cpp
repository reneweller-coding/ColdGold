/**
 * @file Skimo.cpp
 * @brief The ski mountaineering sprint (still to come: a stand-in).
 * @author Rene Weller
 */
#include "Skimo.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places ski mountaineering has */
int skimoInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string skimoInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> skimoInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Skibergsteigen", "Ski mountaineering" );
}

}   // namespace

const SportInfoS &skimoInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SKIMO;
        i.m_nameDe = "Skibergsteigen";
        i.m_nameEn = "Ski mountaineering";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = skimoInfoPlaces;
        i.m_placeName = skimoInfoPlaceName;
        i.m_make = skimoInfoMake;
        i.m_suite = "skimo";
        return i;
    }();
    return info;
}

}   // namespace coldgold
