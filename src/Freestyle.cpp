/**
 * @file Freestyle.cpp
 * @brief Freestyle skiing: aerials and moguls (still to come: a stand-in).
 * @author Rene Weller
 */
#include "Freestyle.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places aerials has */
int aerialsInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string aerialsInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> aerialsInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Aerials", "Aerials" );
}

/** @return how many places moguls has */
int mogulsInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string mogulsInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> mogulsInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Buckelpiste", "Moguls" );
}

}   // namespace

const SportInfoS &aerialsInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_AERIALS;
        i.m_nameDe = "Aerials";
        i.m_nameEn = "Aerials";
        i.m_placeDe = "Schanze";
        i.m_placeEn = "Kicker";
        i.m_placeCount = aerialsInfoPlaces;
        i.m_placeName = aerialsInfoPlaceName;
        i.m_make = aerialsInfoMake;
        i.m_suite = "freestyle";
        return i;
    }();
    return info;
}

const SportInfoS &mogulsInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_MOGULS;
        i.m_nameDe = "Buckelpiste";
        i.m_nameEn = "Moguls";
        i.m_placeDe = "Piste";
        i.m_placeEn = "Course";
        i.m_placeCount = mogulsInfoPlaces;
        i.m_placeName = mogulsInfoPlaceName;
        i.m_make = mogulsInfoMake;
        return i;
    }();
    return info;
}

}   // namespace coldgold
