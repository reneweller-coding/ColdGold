/**
 * @file Snowfall.cpp
 * @brief The flakes around the camera.
 * @author Rene Weller
 */
#include "Snowfall.h"

#include "Physics.h"
#include "Rng.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

constexpr float Box = 30.0f;   ///< half size of the box around the camera (m)

}   // namespace

void Snowfall::update( Vector3 camera, float density, Vector3 drift, float dt )
{
    const int want = static_cast<int>( 650.0f * density );
    if ( static_cast<int>( m_flakes.size() ) != want )
    {
        Rng rng( m_seed );
        m_flakes.clear();
        for ( int i = 0; i < want; ++i )
            m_flakes.push_back( camera + Vector3{ rng.range( -Box, Box ), rng.range( -Box, Box ), rng.range( -Box, Box ) } );
    }
    const Vector3 fall = drift + Vector3{ 0.0f, -1.0f, 0.0f };
    for ( Vector3 &f : m_flakes )
    {
        f = f + fall * dt;
        float      *v[3] = { &f.x, &f.y, &f.z };
        const float c[3] = { camera.x, camera.y, camera.z };
        for ( int a = 0; a < 3; ++a )
        {
            if ( *v[a] < c[a] - Box ) *v[a] += 2.0f * Box;
            if ( *v[a] > c[a] + Box ) *v[a] -= 2.0f * Box;
        }
    }
}

void Snowfall::draw( const Camera3D &camera ) const
{
    const Vector3 view = Vector3Normalize( camera.target - camera.position );
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( view, camera.up ) );
    const Vector3 above = Vector3CrossProduct( right, view );
    rlBegin( RL_QUADS );
    for ( const Vector3 &f : m_flakes )
    {
        const Vector3 rel = f - camera.position;
        const float   d = Vector3DotProduct( rel, view );
        if ( d < 1.0f ) continue;
        const float         s = 0.024f;
        // Fainter far away, and the ones brushing past the lens fade out instead of filling the screen.
        const float         near = clampf( ( d - 1.0f ) / 2.0f, 0.0f, 1.0f );
        const unsigned char a = static_cast<unsigned char>( 210.0f * near * clampf( 1.0f - d / Box, 0.0f, 1.0f ) );
        const Vector3       r = right * s, u = above * s;
        rlColor4ub( 255, 255, 255, a );
        const Vector3 p0 = f - r - u, p1 = f + r - u, p2 = f + r + u, p3 = f - r + u;
        rlVertex3f( p0.x, p0.y, p0.z );
        rlVertex3f( p1.x, p1.y, p1.z );
        rlVertex3f( p2.x, p2.y, p2.z );
        rlVertex3f( p3.x, p3.y, p3.z );
    }
    rlEnd();
}

}   // namespace coldgold
