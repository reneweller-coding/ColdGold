/**
 * @file Wind.cpp
 * @brief The wind on the hill.
 * @author Rene Weller
 */
#include "Wind.h"

namespace coldgold
{

void Wind::reset( const HillSpecS &spec, unsigned seed, float scale )
{
    m_rng.reseed( seed * 7919u + 13u );
    m_mean = spec.m_windMean + m_rng.normal() * spec.m_windSpread * 0.6f * scale;
    m_mean = clampf( m_mean, -1.8f, 2.6f );
    m_spread = spec.m_windSpread * 0.45f * scale;
    m_gustiness = spec.m_gustiness * scale;
    m_drift = m_rng.normal() * m_spread;
    m_gust = 0.0f;
    m_side = m_rng.normal() * 1.2f;
    m_phase = m_rng.range( 0.0f, 6.28f );
    m_time = 0.0f;
    m_shown = m_mean + m_drift;
}

void Wind::setSteady( float head )
{
    m_mean = head;
    m_spread = m_gustiness = 0.0f;
    m_drift = m_gust = m_side = 0.0f;
    m_shown = head;
}

void Wind::update( float dt )
{
    m_time += dt;
    // Ornstein-Uhlenbeck processes: the drift over some seconds, the gusts within one.
    auto ou = [&]( float &x, float tau, float sigma )
    { x += -x / tau * dt + sigma * std::sqrt( 2.0f * dt / tau ) * m_rng.normal(); };
    ou( m_drift, 6.0f, m_spread );
    ou( m_gust, 0.7f, m_gustiness );
    float side = m_side;
    ou( side, 8.0f, 1.0f );
    m_side = side;
    m_shown = approach( m_shown, m_mean + m_drift, 1.5f, dt );
}

float Wind::headAt( float x ) const
{
    // Along the hill the wind is not the same: a slow pattern of +-20 % of the gustiness.
    const float pattern = std::sin( x / 38.0f + m_phase + m_time * 0.15f ) * ( 0.2f + 0.4f * m_gustiness );
    return m_mean + m_drift + m_gust + pattern;
}

}   // namespace coldgold
