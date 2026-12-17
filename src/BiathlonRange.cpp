/**
 * @file BiathlonRange.cpp
 * @brief The shooting at the range (see BiathlonRange.h).
 * @author Rene Weller
 */
#include "BiathlonRange.h"

#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Pi2 = 6.2831853f;   ///< a full turn

/** @return the swell of the breath cycle at a clock reading: 0 at the calm moment .. 1 at the height of the swell */
float swellAt( float cycle )
{
    return 0.5f - 0.5f * std::cos( Pi2 * cycle / RangeS::CycleSeconds );
}

}   // namespace

void RangeS::begin( int stage, AimModeE mode, bool autoBreath, int rounds, Rng &rng )
{
    m_stage = stage;
    m_mode = mode;
    m_autoBreath = autoBreath;
    m_rounds = rounds;
    for ( bool &h : m_hit ) h = false;
    m_shots = 0;
    m_lastHit = false;
    m_breath = m_breathRest = 0.0f;
    m_wait = 0.0f;
    m_age = 0.0f;
    // The breath cycle starts a little before a calm moment (the ring has just begun to close for the first shot).
    m_cycle = CycleSeconds * 0.62f;
    m_aim = { -330.0f, -140.0f };
    const float mag = stage == 0 ? 27.0f : 68.0f;
    m_off = mode == AimModeE::LINED_UP ? Vector2{ 0.0f, 0.0f } : Vector2{ rng.range( -mag, mag ), rng.range( -mag, mag ) * 0.6f };
    m_sway = { 0.0f, 0.0f };
}

int RangeS::next() const
{
    for ( int i = 0; i < 5; ++i )
        if ( !m_hit[i] ) return i;
    return 4;
}

int RangeS::hits() const
{
    int n = 0;
    for ( bool h : m_hit ) n += h ? 1 : 0;
    return n;
}

float RangeS::until() const
{
    // The nearest calm moment: ahead (positive) or just gone by.
    const float u = m_cycle / CycleSeconds;
    return ( std::round( u ) - u ) * CycleSeconds;
}

float RangeS::swell() const
{
    return 0.22f + 0.78f * swellAt( m_cycle );
}

bool RangeS::step( float dt, const RangeInputS &in, float pulse, bool ready, Rng &rng )
{
    m_age += dt;
    m_cycle += dt;
    m_wait -= dt;
    // The aim.
    if ( ready )
    {
        const Vector2 goal = target( next() );
        if ( m_mode == AimModeE::FREE )
        {
            const float speed = m_stage == 0 ? 75.0f : 105.0f;
            m_aim = m_aim + in.m_stick * ( speed * dt );
        }
        else
        {
            // It settles on the next target by itself; in the nudged mode the stick shifts the offset a little.
            if ( m_mode == AimModeE::NUDGED )
            {
                m_off = m_off + in.m_stick * ( 40.0f * dt );
                m_off.x = clampf( m_off.x, -60.0f, 60.0f );
                m_off.y = clampf( m_off.y, -60.0f, 60.0f );
            }
            const Vector2 want = goal + m_off;
            const float   k = 1.0f - std::exp( -5.0f * dt );
            m_aim = m_aim + ( want - m_aim ) * k;
        }
        m_aim.x = clampf( m_aim.x, -420.0f, 420.0f );
        m_aim.y = clampf( m_aim.y, -220.0f, 220.0f );
    }
    // The breath: held, it calms the sway for four seconds, then the air runs out and it grows again until he breathes.
    bool hold = ready && ( in.m_hold || ( m_autoBreath && m_wait < 0.4f ) );
    float calm = 1.0f;
    m_breathRest = std::max( 0.0f, m_breathRest - dt );
    if ( hold && m_breathRest <= 0.0f )
    {
        m_breath += dt;
        calm = m_breath < 4.0f ? 0.45f : 1.7f;
    }
    else if ( m_breath > 0.0f )
    {
        m_breath = 0.0f;
        m_breathRest = 1.5f;
    }
    const float amp = ( m_stage == 0 ? 12.0f : 34.0f ) * ( 0.45f + ( pulse - 60.0f ) / 85.0f ) * swell() * calm;
    const float t = m_age;
    m_sway = { amp * ( 0.8f * std::sin( 1.7f * t ) + 0.4f * std::sin( 4.3f * t + 0.7f ) ),
               amp * ( 0.7f * std::sin( 1.3f * t + 1.1f ) + 0.4f * std::sin( 3.1f * t ) ) };
    if ( !ready || !in.m_fire || m_wait > 0.0f || over() ) return false;
    // The shot: the nearest target still up falls if the crosshair is within its hit zone.
    const Vector2 shot = cross();
    int           best = -1;
    float         bestD = 1e9f;
    for ( int i = 0; i < 5; ++i )
    {
        const float d = Vector2Distance( shot, target( i ) );
        if ( !m_hit[i] && d < bestD )
        {
            bestD = d;
            best = i;
        }
    }
    m_lastHit = best >= 0 && bestD <= radius();
    if ( m_lastHit ) m_hit[best] = true;
    ++m_shots;
    // The bolt (a spare round is loaded by hand: longer), the recoil.
    m_wait = m_shots >= 5 ? 1.15f : 0.55f;
    m_aim = m_aim + Vector2{ rng.range( -14.0f, 14.0f ), 55.0f };
    // The next target is taken up afresh: a new offset (the stick may have nudged the last one).
    if ( m_mode == AimModeE::NUDGED )
    {
        const float mag = m_stage == 0 ? 27.0f : 68.0f;
        m_off = { rng.range( -mag, mag ), rng.range( -mag, mag ) * 0.6f };
    }
    return true;
}

}   // namespace coldgold
