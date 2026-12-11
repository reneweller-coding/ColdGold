/**
 * @file Props.cpp
 * @brief Spruces and the spectators' places.
 * @author Rene Weller
 */
#include "Props.h"

#include <cmath>

namespace coldgold
{

void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng )
{
    const float r = tall * rng.range( 0.24f, 0.30f );
    const Color green = mixColor( { 30, 54, 40, 255 }, { 46, 70, 50, 255 }, rng.uniform() );
    const Color snowy = mixColor( green, { 214, 222, 228, 255 }, rng.range( 0.45f, 0.75f ) );
    mb.setPivot( base );   // uv2: from the foot (SurfaceE::TREE sways the higher parts)
    mb.frustum( base, tall * 0.2f, tall * 0.035f, tall * 0.03f, 5, { 70, 52, 40, 255 }, { 70, 52, 40, 255 } );
    mb.frustum( base + Vector3{ 0, tall * 0.15f, 0 }, tall * 0.50f, r, 0.0f, 6, green, snowy );
    mb.frustum( base + Vector3{ 0, tall * 0.40f, 0 }, tall * 0.42f, r * 0.74f, 0.0f, 6, green, snowy );
    mb.frustum( base + Vector3{ 0, tall * 0.62f, 0 }, tall * 0.38f, r * 0.48f, 0.0f, 6, green, snowy );
    mb.clearPivot();
}

void addSpectator( std::vector<SpectatorS> &crowd, Vector3 feet, Vector3 look, Rng &rng )
{
    SpectatorS s;
    s.m_feet = feet;
    s.m_yaw = std::atan2( look.x - feet.x, look.z - feet.z ) + rng.range( -0.22f, 0.22f );
    s.m_seed = static_cast<unsigned>( rng.next() >> 32 );
    crowd.push_back( s );
}

}   // namespace coldgold
