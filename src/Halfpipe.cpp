/**
 * @file Halfpipe.cpp
 * @brief Snowboard halfpipe: runs up and down the pipe, tricks over the walls. Still a stand-in: the entry returns the placeholder; the discipline's own files replace it.
 * @author Rene Weller
 */
#include "Halfpipe.h"

#include "Lang.h"

namespace coldgold
{

namespace
{

/** @return how many places there are (one, until the discipline has its own) */
int halfpipePlaces()
{
    return 1;
}

/**
 * @param[in] place  a place
 * @return its name
 */
std::string halfpipePlaceName( int place )
{
    ( void )place;
    return L( "Halfpipe", "Halfpipe" );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the stand-in
 */
std::unique_ptr<Sport> halfpipeMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Snowboard Halfpipe", "Snowboard Halfpipe" );
}

/**
 * @param[in] s      the settings
 * @param[in] place  the place
 * @return the menu's line on it
 */
std::string halfpipeLine( const SettingsS &s, int place )
{
    ( void )s;
    ( void )place;
    return L( "kommt bald: die Rinne hinauf und hinunter, Tricks an den Kanten", "coming soon: up and down the pipe, tricks at the walls" );
}

}   // namespace

const SportInfoS &halfpipeInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_HALFPIPE;
        i.m_nameDe = "Snowboard Halfpipe";
        i.m_nameEn = "Snowboard Halfpipe";
        i.m_placeDe = "Anlage";
        i.m_placeEn = "Venue";
        i.m_placeCount = halfpipePlaces;
        i.m_placeName = halfpipePlaceName;
        i.m_make = halfpipeMake;
        i.m_info = halfpipeLine;
        return i;
    }();
    return info;
}

}   // namespace coldgold
