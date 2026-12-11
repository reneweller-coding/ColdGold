/**
 * @file Snowfall.cpp
 * @brief The flakes around the camera.
 * @author Rene Weller
 */
#include "Snowfall.h"

#include "Physics.h"
#include "Renderer.h"
#include "Rng.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

constexpr float Box = 30.0f;       ///< half size of the box around the camera (m)
constexpr float DustBox = 12.0f;   ///< ... of the dust's box (m)
constexpr int   DustMost = 420;    ///< dust specks at full speed

/** @brief Keeps a point in the box around the camera: what leaves it comes back on the far side. */
void wrap( Vector3 &f, Vector3 camera, float box )
{
    float      *v[3] = { &f.x, &f.y, &f.z };
    const float c[3] = { camera.x, camera.y, camera.z };
    for ( int a = 0; a < 3; ++a )
    {
        if ( *v[a] < c[a] - box ) *v[a] += 2.0f * box;
        if ( *v[a] > c[a] + box ) *v[a] -= 2.0f * box;
    }
}

}   // namespace

void Snowfall::update( Vector3 camera, float density, Vector3 drift, float dt )
{
    // In a storm the flakes crowd round the camera (the driving snow hides what lies further off anyway).
    const float box = Vector3Length( stormDrift() ) > 1.0f ? 13.0f : Box;
    const int   want = static_cast<int>( 650.0f * density );
    if ( static_cast<int>( m_flakes.size() ) != want || box != m_box )
    {
        Rng rng( m_seed );
        m_box = box;
        m_flakes.clear();
        for ( int i = 0; i < want; ++i )
        {
            const Vector3 at = { rng.range( -box, box ), rng.range( -box, box ), rng.range( -box, box ) };
            m_flakes.push_back( camera + at );
        }
    }
    const Vector3 fall = drift + stormDrift() + Vector3{ 0.0f, -1.0f, 0.0f };
    m_fall = fall;
    for ( Vector3 &f : m_flakes )
    {
        f = f + fall * dt;
        wrap( f, camera, m_box );
    }
    // The dust: always the full set, in a smaller box; only its share is drawn (no new pattern when the speed changes).
    if ( m_dust.empty() )
    {
        Rng rng( m_seed + 5u );
        for ( int i = 0; i < DustMost; ++i )
            m_dust.push_back( camera + Vector3{ rng.range( -DustBox, DustBox ), rng.range( -DustBox, DustBox ), rng.range( -DustBox, DustBox ) } );
    }
    for ( Vector3 &f : m_dust )
    {
        f = f + ( ( drift + stormDrift() ) * 0.5f + Vector3{ 0.0f, -0.2f, 0.0f } ) * dt;
        wrap( f, camera, DustBox );
    }
}

void Snowfall::stream( Vector3 velocity, float dust )
{
    m_velocity = velocity;
    m_amount = clampf( dust, 0.0f, 1.0f );
}

void Snowfall::draw( const Camera3D &camera ) const
{
    const Vector3 view = Vector3Normalize( camera.target - camera.position );
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( view, camera.up ) );
    const Vector3 above = Vector3CrossProduct( right, view );
    // A speck moving fast past the camera is a streak: where it was a moment ago seen from the camera, as the eye (and
    // a lens) smear it. That is the camera's speed against the speck's own drift: at speed the flakes stream past, in a
    // storm they streak along the wind.
    const Vector3 flakeBack = ( m_velocity - m_fall ) * 0.045f;
    const Vector3 dustBack = ( m_velocity - ( m_fall - Vector3{ 0.0f, -1.0f, 0.0f } ) * 0.5f ) * 0.045f;
    float         speed = 0.0f;
    Vector3       back{};
    auto          speck = [&]( Vector3 f, float s, float alpha, unsigned char r0, unsigned char g0, unsigned char b0 )
    {
        const Vector3 rel = f - camera.position;
        const float   d = Vector3DotProduct( rel, view );
        if ( d < 0.6f ) return;
        const Vector3 tail = f + back;
        Vector3       across = Vector3CrossProduct( Vector3Normalize( rel ), back );
        const float   len = Vector3Length( across );
        across = len > 1e-4f && speed > 3.0f ? across * ( s / len ) : right * s;
        const Vector3 u = speed > 3.0f ? Vector3{} : above * s;
        const unsigned char a = static_cast<unsigned char>( clampf( alpha, 0.0f, 255.0f ) );
        const Vector3 p0 = f - across - u, p1 = f + across - u, p2 = tail + across + u, p3 = tail - across + u;
        rlColor4ub( r0, g0, b0, a );
        rlVertex3f( p0.x, p0.y, p0.z );
        rlVertex3f( p1.x, p1.y, p1.z );
        rlColor4ub( r0, g0, b0, speed > 3.0f ? 0 : a );
        rlVertex3f( p2.x, p2.y, p2.z );
        rlVertex3f( p3.x, p3.y, p3.z );
    };
    rlBegin( RL_QUADS );
    back = flakeBack;
    speed = Vector3Length( back ) / 0.045f;
    for ( const Vector3 &f : m_flakes )
    {
        // Fainter far away, and the ones brushing past the lens fade out instead of filling the screen.
        const float d = Vector3DotProduct( f - camera.position, view );
        // A storm's streaks are thin and keep further off the lens (close by they would be bars across the picture).
        const bool  storm = m_box < Box;
        const float near = clampf( ( d - ( storm ? 2.5f : 1.0f ) ) / ( storm ? 3.0f : 2.0f ), 0.0f, 1.0f );
        speck( f, storm ? 0.014f : 0.024f, 210.0f * near * clampf( 1.0f - d / m_box, 0.0f, 1.0f ), 255, 255, 255 );
    }
    // The dust: a cool grey, so it shows against the snow as well as against the trees and the sky.
    const int dust = static_cast<int>( m_amount * static_cast<float>( m_dust.size() ) );
    back = dustBack;
    speed = Vector3Length( back ) / 0.045f;
    for ( int i = 0; i < dust; ++i )
    {
        const Vector3 &f = m_dust[i];
        const float    d = Vector3DotProduct( f - camera.position, view );
        const float    near = clampf( ( d - 0.6f ) / 1.5f, 0.0f, 1.0f );
        speck( f, 0.010f, 170.0f * near * clampf( 1.0f - d / DustBox, 0.0f, 1.0f ), 214, 226, 240 );
    }
    rlEnd();
}

}   // namespace coldgold
