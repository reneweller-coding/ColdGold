/**
 * @file SpeedFeel.cpp
 * @brief The chase camera and the speed curves (see SpeedFeel.h).
 * @author Rene Weller
 */
#include "SpeedFeel.h"

#include "MathUtil.h"

#include <raymath.h>

#include <cmath>

namespace coldgold
{

ChaseWantS ChaseCam::follow( const ChaseSpecS &spec, const ChaseSubjectS &s, float dt )
{
    // How hard the athlete is accelerating: the camera lags back and the view opens on a burst.
    m_accel = approach( m_accel, dt > 0.0f ? ( s.m_speed - m_lastSpeed ) / dt : 0.0f, 2.5f, dt );
    m_lastSpeed = s.m_speed;
    const float burst = clampf( m_accel, 0.0f, 5.0f );
    const float wide =
        lerpf( spec.m_fovSlow, spec.m_fovFast, clampf( ( s.m_speed - spec.m_vSlow ) / std::max( spec.m_vFast - spec.m_vSlow, 0.1f ), 0.0f, 1.0f ) );
    const Vector3 out = { -s.m_fwd.z, 0.0f, s.m_fwd.x };
    ChaseWantS    w;
    w.m_pos = s.m_pos - s.m_fwd * ( spec.m_back + spec.m_backBurst * burst ) + out * spec.m_side + Vector3{ 0.0f, spec.m_up, 0.0f };
    w.m_target = s.m_pos + s.m_fwd * spec.m_lookAhead + Vector3{ 0.0f, spec.m_lookUp, 0.0f };
    w.m_fov = wide + spec.m_fovBurst * burst;
    w.m_rate = spec.m_rate;
    w.m_posRate = spec.m_posRate;
    w.m_bank = s.m_roll * spec.m_bank;
    w.m_sway = s.m_sway * spec.m_sway;
    w.m_out = out;
    return w;
}

void ChaseCam::update( const ChaseWantS &want, float dt )
{
    if ( !m_placed )
    {
        m_pos = want.m_pos;
        m_target = want.m_target;
        m_fov = want.m_fov;
        m_placed = true;
    }
    // A fast camera follows tightly (a loose one would let the ground crawl); the sway is added after the smoothing.
    m_pos = approach3( m_pos, want.m_pos, want.m_posRate > 0.0f ? want.m_posRate : want.m_rate, dt );
    m_target = approach3( m_target, want.m_target, want.m_rate * 1.4f, dt );
    m_fov = approach( m_fov, want.m_fov, 4.0f, dt );
    m_bank = approach( m_bank, want.m_bank, 4.0f, dt );
    // The shake: two wobbles of different pitch, fading out.
    m_clock += dt;
    m_shake = approach( m_shake, 0.0f, 2.2f, dt );
    const float amp = m_shake * m_shake;
    const Vector3 wobble = { std::sin( m_clock * 47.0f ) * 0.045f, std::sin( m_clock * 61.0f + 1.3f ) * 0.06f, std::sin( m_clock * 39.0f + 2.1f ) * 0.045f };
    m_cam.position = m_pos + want.m_out * want.m_sway + wobble * amp;
    m_cam.target = m_target + wobble * ( amp * 0.6f );
    m_cam.up = Vector3Normalize( Vector3{ 0.0f, 1.0f, 0.0f } - want.m_out * std::sin( m_bank ) );
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void ChaseCam::bump( float strength )
{
    m_shake = std::max( m_shake, clampf( strength, 0.0f, 1.0f ) );
}

float speedBlur( float v, float from, float full, float amount )
{
    return amount * smooth01( ( v - from ) / std::max( full - from, 0.1f ) );
}

float snowStreaks( float v, float from, float full )
{
    return smooth01( ( v - from ) / std::max( full - from, 0.1f ) );
}

}   // namespace coldgold
