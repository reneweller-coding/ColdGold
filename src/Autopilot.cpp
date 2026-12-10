/**
 * @file Autopilot.cpp
 * @brief A computer jumper.
 * @author Rene Weller
 */
#include "Autopilot.h"

#include "Physics.h"

namespace coldgold
{

Autopilot::Autopilot( float skill, unsigned seed ) : m_skill( clampf( skill, 0.0f, 1.0f ) ), m_rng( seed )
{
    // Its timing spread: wide enough that the take-off window (several frames since December 2026) does not make the
    // whole field perfect; the field jumps as far as it did with the narrow window.
    m_takeoffPlan = TakeoffBestOffset + m_rng.normal() * lerpf( 0.155f, 0.011f, m_skill );
    m_landingPlan = clampf( 0.45f + m_rng.normal() * lerpf( 0.30f, 0.04f, m_skill ), 0.0f, 2.0f );
    m_vDelay = lerpf( 0.30f, 0.03f, m_skill ) + std::fabs( m_rng.normal() ) * lerpf( 0.15f, 0.01f, m_skill );
}

JumpInputS Autopilot::input( const Jumper &j, float dt )
{
    JumpInputS  in;
    const float lag = lerpf( 6.0f, 18.0f, m_skill );   // how quickly it sees (1/s)
    m_noise += ( -m_noise / 0.5f ) * dt + ( 1.0f - m_skill ) * 0.5f * std::sqrt( 2.0f * dt / 0.5f ) * m_rng.normal();
    switch ( j.phase() )
    {
    case PhaseE::INRUN:
    {
        m_seenBalance = approach( m_seenBalance, j.balance(), lag, dt );
        const float gain = lerpf( 1.2f, 3.5f, m_skill );
        in.m_balance = clampf( -gain * m_seenBalance + m_noise * 0.4f, -1.0f, 1.0f );
        if ( !m_jumped && m_takeoffPlan < 0.0f && j.timeToEdge() <= -m_takeoffPlan )
        {
            in.m_action = true;
            m_jumped = true;
        }
        break;
    }
    case PhaseE::FLIGHT:
    {
        if ( !j.tookOff() )
        {
            if ( !m_jumped && j.phaseTime() >= m_takeoffPlan )
            {
                in.m_action = true;
                m_jumped = true;
            }
            break;
        }
        // Pulls back to open the V once it has felt the take-off, then holds the body level.
        if ( j.airTime() >= m_vDelay && j.vOpen() < 1.0f ) in.m_posture = 1.0f;
        m_seenTilt = approach( m_seenTilt, j.tilt(), lag, dt );
        m_seenRate = approach( m_seenRate, j.tiltRate(), lag, dt );
        const float dead = lerpf( 0.30f, 0.02f, m_skill );
        const float kp = lerpf( 1.2f, 3.6f, m_skill );
        const float kd = lerpf( 0.10f, 0.40f, m_skill );
        float       e = m_seenTilt;
        e = std::fabs( e ) < dead ? 0.0f : e - std::copysign( dead, e );
        in.m_balance = clampf( -( kp * e + kd * m_seenRate ) + m_noise * 0.5f, -1.0f, 1.0f );
        if ( !m_landed && j.airTime() > 0.6f && j.timeToImpact() <= m_landingPlan )
        {
            in.m_action = true;
            m_landed = true;
        }
        break;
    }
    default: break;
    }
    return in;
}

JumpReportS simulateJump( const Hill &hill, const DifficultyS &diff, Wind &wind, float skill, unsigned seed, float gate )
{
    Jumper j;
    j.reset( hill, diff, seed );
    j.setGate( gate );
    Autopilot pilot( skill, seed * 31u + 7u );
    j.start();
    const float frame = 1.0f / 60.0f;
    for ( float t = 0.0f; j.phase() != PhaseE::STOPPED && t < 60.0f; t += frame )
    {
        const JumpInputS in = pilot.input( j, frame );
        for ( int s = 0; s < 4; ++s )
        {
            JumpInputS sub = in;
            sub.m_action = in.m_action && s == 0;
            wind.update( PhysicsStep );
            j.step( sub, wind );
        }
    }
    return j.report();
}

}   // namespace coldgold
