/**
 * @file AlpineVenue.cpp
 * @brief The dressing of an alpine venue in its resort: a corridor along the course stays free, the finish arena too.
 * @author Rene Weller
 */
#include "AlpineVenue.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

void buildAlpineDressing( ResortDressing &dress, const ResortS &r, const AlpineAreaS &a, int quality, bool night, unsigned seed )
{
    DressAreaS area;
    const float cx = a.m_centreX;
    area.m_centre = { cx, a.m_courseY( cx ), a.m_courseZ( cx ) };
    area.m_inner = a.m_inner;
    area.m_radius = a.m_radius;
    area.m_ground = a.m_ground;
    area.m_view = area.m_centre;
    // The course: a capsule chain along its line, as wide as the piste with the nets, boards and lamps beside it.
    std::vector<Vector2> path;
    for ( float x = a.m_from; x <= a.m_to; x += 30.0f ) path.push_back( { x, a.m_courseZ( x ) } );
    path.push_back( { a.m_to, a.m_courseZ( a.m_to ) } );
    float hw = 0.0f;
    for ( float x = a.m_from; x <= a.m_to; x += 30.0f ) hw = std::max( hw, a.m_halfWidth( x ) );
    area.keepOutPath( path, hw + a.m_free );
    if ( a.m_arenaHalfX > 0.0f ) area.keepOutBox( { a.m_arenaX, a.m_courseZ( a.m_arenaX ) }, a.m_arenaHalfX, a.m_arenaHalfZ );
    dress.build( r, area, quality, night, seed );
}

std::string resortColumn( const ResortS &r )
{
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

const ResortS *alpineResort( const char *key )
{
    if ( !key || !*key ) return nullptr;
    const int i = resortIndex( key );
    return i < 0 ? nullptr : &resort( i );
}

}   // namespace coldgold
