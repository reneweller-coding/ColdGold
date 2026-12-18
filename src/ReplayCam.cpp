/**
 * @file ReplayCam.cpp
 * @brief The replay's director: the drone, the cable camera, the super slow motion round the key moments.
 * @author Rene Weller
 */
#include "ReplayCam.h"

#include "Broadcast.h"
#include "Lang.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstdlib>
#include <string>

namespace coldgold
{

namespace
{

/**
 * @param[in] kind  a camera
 * @return its name on the screen
 */
const char *cameraTitle( ReplayCamE kind )
{
    switch ( kind )
    {
    case ReplayCamE::DRONE: return L( "Drohne", "Drone" );
    case ReplayCamE::CABLE: return L( "Seilkamera", "Cable cam" );
    default: return L( "TV-Kameras", "TV cameras" );
    }
}

/**
 * @brief A camera looking from one place at another, its lens as wide as the subject asks.
 * @param[in] eye   where it is
 * @param[in] look  what it looks at
 * @param[in] size  how much of the scene round the subject should fill the picture (m)
 * @return the camera
 */
Camera3D lookFrom( Vector3 eye, Vector3 look, float size )
{
    Camera3D c{};
    c.position = eye;
    c.target = look;
    c.up = { 0.0f, 1.0f, 0.0f };
    c.fovy = clampf( 2.0f * std::atan( size / std::max( Vector3Distance( eye, look ), 0.5f ) ) * RadToDeg, 8.0f, 60.0f );
    c.projection = CAMERA_PERSPECTIVE;
    return c;
}

}   // namespace

void ReplayDirector::start( ReplayCamE first, std::vector<float> keys )
{
    // (COLDGOLD_REPLAY_CAM=tv|drone|cable or 0|1|2: every replay starts on that camera, for the store's pictures and the trailer.)
    static const int forced = []
    {
        const char *e = std::getenv( "COLDGOLD_REPLAY_CAM" );
        const std::string v = e ? e : "";
        if ( v == "tv" || v == "0" ) return 0;
        if ( v == "drone" || v == "1" ) return 1;
        if ( v == "cable" || v == "2" ) return 2;
        return -1;
    }();
    m_kind = forced >= 0 ? static_cast<ReplayCamE>( forced ) : first;
    m_keys = std::move( keys );
    m_fresh = true;
    m_orbit = 0.0f;
}

void ReplayDirector::next()
{
    m_kind = static_cast<ReplayCamE>( ( static_cast<int>( m_kind ) + 1 ) % static_cast<int>( ReplayCamE::Kinds ) );
    m_fresh = true;
    tvInsert( cameraTitle( m_kind ), L( "Wiederholung", "Replay" ), "", 1.8f );
}

float ReplayDirector::nearKey( float t ) const
{
    float best = 0.0f;
    for ( float k : m_keys ) best = std::max( best, 1.0f - smooth01( ( std::fabs( t - k ) - 0.25f ) / 0.55f ) );
    return best;
}

float ReplayDirector::pace( float t ) const
{
    return lerpf( 1.0f, 0.25f, nearKey( t ) );
}

float ReplayDirector::blur( float t ) const
{
    return 0.45f * nearKey( t );
}

Camera3D ReplayDirector::drone( Vector3 subject, Vector3 heading, const std::function<float( float, float )> &ground, float dt )
{
    // Behind the athlete to start with, then round him at some 9 degrees a second, 9 m off and 3.5 m up.
    Vector3 h = { heading.x, 0.0f, heading.z };
    if ( Vector3Length( h ) < 1e-3f ) h = { 1.0f, 0.0f, 0.0f };
    h = Vector3Normalize( h );
    m_orbit += dt * 0.16f;
    const float   a = Pi + m_orbit;
    const Vector3 off = { h.x * std::cos( a ) - h.z * std::sin( a ), 0.0f, h.x * std::sin( a ) + h.z * std::cos( a ) };
    Vector3       eye = subject + off * 9.0f + Vector3{ 0.0f, 3.5f, 0.0f };
    eye.y = std::max( eye.y, ground( eye.x, eye.z ) + 2.5f );
    const Vector3 look = subject + Vector3{ 0.0f, 0.3f, 0.0f };
    // A drone's flight: it follows smoothly, never jerking (a quick athlete runs a little ahead of it).
    const float k = m_fresh ? 1.0f : 1.0f - std::exp( -dt * 4.0f );
    m_eye = Vector3Lerp( m_eye, eye, k );
    m_look = Vector3Lerp( m_look, look, m_fresh ? 1.0f : 1.0f - std::exp( -dt * 9.0f ) );
    m_fresh = false;
    return lookFrom( m_eye, m_look, 3.4f );
}

Camera3D ReplayDirector::cable( Vector3 subject, Vector3 heading, const std::function<float( float, float )> &ground, float dt )
{
    // On its wire over the edge of the course: 7 m to the side, 11 m above the snow, running a little behind.
    Vector3 h = { heading.x, 0.0f, heading.z };
    if ( Vector3Length( h ) < 1e-3f ) h = { 1.0f, 0.0f, 0.0f };
    h = Vector3Normalize( h );
    const Vector3 side = { -h.z, 0.0f, h.x };
    Vector3       eye = subject - h * 7.0f + side * 7.0f;
    eye.y = std::max( subject.y, ground( eye.x, eye.z ) ) + 11.0f;
    const Vector3 look = subject + h * 2.0f;
    // The wire's camera glides: it lags behind a change of the way and keeps its height steady.
    const float k = m_fresh ? 1.0f : 1.0f - std::exp( -dt * 2.5f );
    m_eye = Vector3Lerp( m_eye, eye, k );
    m_look = Vector3Lerp( m_look, look, m_fresh ? 1.0f : 1.0f - std::exp( -dt * 6.0f ) );
    m_fresh = false;
    return lookFrom( m_eye, m_look, 4.5f );
}

}   // namespace coldgold
