/**
 * @file Breath.cpp
 * @brief Breath in the cold.
 * @author Rene Weller
 */
#include "Breath.h"

#include "Puff.h"

namespace coldgold
{

void Breath::update( Vector3 mouth, Vector3 forward, Vector3 velocity, float effort, float dt )
{
    // The clouds in the air: they leave with the athlete's speed and the breath's, the still air stops them within a
    // moment; the warm breath rises a little as it mixes with the cold.
    for ( PuffS &p : m_puffs )
    {
        p.m_age += dt;
        p.m_vel = p.m_vel * std::exp( -4.0f * dt );
        p.m_vel.y += 0.22f * dt;
        p.m_pos = p.m_pos + p.m_vel * dt;
    }
    std::erase_if( m_puffs, []( const PuffS &p ) { return p.m_age >= p.m_life; } );
    if ( effort < 0.0f )
    {
        // No breath shows now (at speed, in the air): the next one starts afresh with a breath out.
        m_phase = 0.0f;
        m_emit = 0.0f;
        return;
    }
    // Calm, a breath every three and a half seconds; out of breath more than one a second, deep and quick.
    m_effort = approach( m_effort, clampf( effort, 0.0f, 1.0f ), 1.2f, dt );
    const float period = lerpf( 3.6f, 1.1f, m_effort );
    m_phase += dt / period;
    if ( m_phase >= 1.0f )
    {
        m_phase -= std::floor( m_phase );
        m_emit = 0.0f;
    }
    // The breath out is the first two fifths of a breath, strongest at its start; a little cloud every 50 ms of it.
    constexpr float Out = 0.4f;
    if ( m_phase >= Out ) return;
    m_emit -= dt;
    const Vector3 blow = Vector3Normalize( forward + Vector3{ 0.0f, -0.2f, 0.0f } );
    while ( m_emit <= 0.0f )
    {
        const float   strength = 1.0f - m_phase / Out;
        const Vector3 jitter = { m_rng.range( -1.0f, 1.0f ), m_rng.range( -1.0f, 1.0f ), m_rng.range( -1.0f, 1.0f ) };
        PuffS         p;
        p.m_pos = mouth + forward * 0.05f + jitter * 0.015f;
        p.m_vel = velocity + blow * ( ( 0.6f + 1.0f * m_effort ) * ( 0.35f + 0.65f * strength ) ) + jitter * 0.10f;
        p.m_life = lerpf( 1.5f, 2.4f, m_effort ) * m_rng.range( 0.8f, 1.2f );
        p.m_size = lerpf( 0.34f, 0.62f, m_effort ) * ( 0.6f + 0.4f * strength ) * m_rng.range( 0.85f, 1.15f );
        p.m_alpha = lerpf( 0.34f, 0.5f, m_effort ) * ( 0.5f + 0.5f * strength );
        m_puffs.push_back( p );
        m_emit += 0.045f;
    }
    if ( m_puffs.size() > 160 ) m_puffs.erase( m_puffs.begin(), m_puffs.begin() + 40 );
}

void Breath::draw( const Camera3D &camera, const LightS &light ) const
{
    if ( m_puffs.empty() ) return;
    // As bright as the snow around them in this light: white in the sun, grey under clouds, the floodlights' at night.
    const float   sky = ( light.m_skyAmbient.x + light.m_skyAmbient.y + light.m_skyAmbient.z ) / 3.0f;
    const float   sun = ( light.m_sunColor.x + light.m_sunColor.y + light.m_sunColor.z ) / 3.0f;
    const float   lit = clampf( 0.45f * sky + 0.7f * sun, 0.35f, 1.0f );
    const Color   tint = { static_cast<unsigned char>( 238.0f * lit ), static_cast<unsigned char>( 243.0f * lit ),
                           static_cast<unsigned char>( 252.0f * lit ), 255 };
    const Vector3 sunDir = Vector3Normalize( light.m_sunDir );
    beginPuffs();
    for ( const PuffS &p : m_puffs )
    {
        const float t = clampf( p.m_age / p.m_life, 0.0f, 1.0f );
        // Out of the mouth it swells quickly, then slower; it thins out towards its end.
        const float grow = 0.22f + 0.78f * ( 1.0f - ( 1.0f - t ) * ( 1.0f - t ) );
        const float fade = smooth01( p.m_age / 0.10f ) * std::pow( 1.0f - t, 1.3f );
        // Right in front of the lens (the helmet camera) a cloud would fill the picture: it fades away there.
        const float near = smooth01( ( Vector3Distance( p.m_pos, camera.position ) - 0.35f ) / 0.6f );
        const float a = p.m_alpha * fade * near;
        if ( a < 0.004f ) continue;
        Color c = tint;
        c.a = static_cast<unsigned char>( clampf( a, 0.0f, 1.0f ) * 255.0f );
        drawPuff( camera, p.m_pos, p.m_size * grow, c, sunDir );
    }
    endPuffs();
}

}   // namespace coldgold
