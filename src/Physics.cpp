/**
 * @file Physics.cpp
 * @brief Inrun, take-off and flight physics.
 * @author Rene Weller
 */
#include "Physics.h"

namespace coldgold
{

float flightEfficiency( float tilt )
{
    const float x = tilt / PostureWidth;
    return std::exp( -x * x );
}

AeroS flightAero( float vOpen, float tilt, float landing )
{
    const float eta = flightEfficiency( tilt );
    vOpen = clampf( vOpen, 0.0f, 1.0f );
    AeroS a;
    // The open V and the body laid flat over it carry; parallel skis under an upright body brake and carry less.
    a.m_lift = FlightLiftArea * ( 0.72f + 0.28f * eta ) * lerpf( ClosedLift, 1.0f, vOpen );
    a.m_drag = FlightDragArea * ( 1.0f + 0.35f * ( 1.0f - eta ) ) * lerpf( 1.03f, 1.0f, vOpen );
    if ( std::fabs( tilt ) > BrokenPosture )
    {
        a.m_lift *= 0.55f;
        a.m_drag *= 1.35f;
    }
    landing = clampf( landing, 0.0f, 1.0f );
    a.m_lift *= 1.0f - 0.30f * landing;
    a.m_drag *= 1.0f + 0.25f * landing;
    return a;
}

Vector2 slopeWind( float headwind, float slope )
{
    const float w = WindEffect * headwind;
    return Vector2{ -std::cos( slope ), std::sin( slope ) } * w;
}

Vector2 flightAccel( Vector2 vel, Vector2 air, const AeroS &aero )
{
    // The flow the jumper feels: its own velocity against the moving air.
    const Vector2 rel = vel - air;
    const float   speed = Vector2Length( rel );
    Vector2       acc = { 0.0f, -Gravity };
    if ( speed < 1e-3f ) return acc;
    const float   q = 0.5f * AirDensity * speed * speed / JumperMass;
    const Vector2 dir = rel * ( 1.0f / speed );
    const Vector2 up = { -dir.y, dir.x };   // the flow turned by 90 degrees towards above
    acc = acc + dir * ( -q * aero.m_drag ) + up * ( q * aero.m_lift );
    return acc;
}

float slopeAccel( float speed, float angle, float curvature, float friction, float dragArea, float headwind )
{
    const float normal = Gravity * std::cos( angle ) + speed * speed * curvature;
    const float rel = speed + headwind;
    const float drag = 0.5f * AirDensity * dragArea * rel * std::fabs( rel ) / JumperMass;
    return Gravity * std::sin( angle ) - friction * std::max( normal, 0.0f ) - drag;
}

float takeoffQuality( float offset, float perfect, float sigma )
{
    // A plateau around the best moment counts as perfect: several frames wide, so a press can be timed by eye.
    const float d = std::max( 0.0f, std::fabs( offset - TakeoffBestOffset ) - perfect ) / sigma;
    return std::exp( -0.5f * d * d );
}

float takeoffImpulse( float quality )
{
    return TakeoffBaseImpulse + ( TakeoffMaxImpulse - TakeoffBaseImpulse ) * clampf( quality, 0.0f, 1.0f );
}

}   // namespace coldgold
