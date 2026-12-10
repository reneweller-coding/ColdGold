/**
 * @file Slalom.cpp
 * @brief Slalom, the night slalom and the parallel slalom (still to come: a stand-in).
 * @author Rene Weller
 */
#include "Slalom.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places slalom has */
int slalomInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string slalomInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> slalomInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Slalom", "Slalom" );
}

/** @return how many places parallel slalom has */
int parallelInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string parallelInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> parallelInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Parallelslalom", "Parallel slalom" );
}

}   // namespace

const SportInfoS &slalomInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SLALOM;
        i.m_nameDe = "Slalom";
        i.m_nameEn = "Slalom";
        i.m_placeDe = "Hang";
        i.m_placeEn = "Slope";
        i.m_placeCount = slalomInfoPlaces;
        i.m_placeName = slalomInfoPlaceName;
        i.m_make = slalomInfoMake;
        i.m_suite = "slalom";
        return i;
    }();
    return info;
}

const SportInfoS &parallelInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_PARALLEL;
        i.m_nameDe = "Parallelslalom";
        i.m_nameEn = "Parallel slalom";
        i.m_placeDe = "Hang";
        i.m_placeEn = "Slope";
        i.m_placeCount = parallelInfoPlaces;
        i.m_placeName = parallelInfoPlaceName;
        i.m_make = parallelInfoMake;
        return i;
    }();
    return info;
}

}   // namespace coldgold
