/**
 * @file Physics.h
 * @brief The physics of a ski jump: the inrun (gravity, friction on the ice track, air drag in the tuck), the take-off
 *        impulse and the flight (lift and drag of the V-style, as wind-tunnel measurements of jumpers give them).
 *
 * Everything is in the vertical plane of the hill: x along the jump (forward), y up, metres and seconds. The flight's
 * aerodynamics depend on how far the jumper has opened the V (closed skis carry less) and how level he lies in the
 * air: the tilt e is 0 when level, positive when he hangs over to the right, negative to the left; a tilted body
 * loses lift and drifts sideways.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

namespace coldgold
{

constexpr float Gravity = 9.81f;               ///< m/s^2
constexpr float AirDensity = 1.10f;            ///< kg/m^3 (a hill at about 1000 m)
constexpr float JumperMass = 68.0f;            ///< kg with suit, boots and skis
constexpr float PhysicsStep = 1.0f / 240.0f;   ///< the fixed step of every simulation (s)

constexpr float TuckDragArea = 0.24f;     ///< drag area (Cd A) in the inrun's tuck (m^2)
constexpr float TrackFriction = 0.024f;   ///< ski on the ice track
constexpr float SnowFriction = 0.045f;    ///< ski on the landing hill's snow
constexpr float StandDragArea = 0.55f;    ///< drag area standing up in the outrun (m^2)

constexpr float FlightLiftArea = 0.80f;   ///< lift area (Cl A) of a clean V-style (m^2)
constexpr float FlightDragArea = 0.48f;   ///< drag area (Cd A) of a clean V-style (m^2)
constexpr float PostureWidth = 0.70f;     ///< tilt at which the flight has lost much of its lift
constexpr float WindEffect = 0.55f;       ///< share of the measured wind that reaches the jumper's flow
constexpr float BrokenPosture = 1.30f;    ///< beyond this tilt the flight breaks off (the jumper flails)
constexpr float MaxPosture = 1.80f;       ///< the tilt is clamped here
constexpr float TiltAngle = 0.35f;        ///< the body's bank per unit of tilt (rad, about 20 degrees)
constexpr float VOpenTime = 0.30f;        ///< seconds to open the V with the stick pulled fully back
constexpr float ClosedLift = 0.95f;       ///< share of the lift with the skis still parallel

constexpr float TakeoffBaseImpulse = 1.00f;   ///< perpendicular take-off speed of a jumper who does not jump (m/s)
constexpr float TakeoffMaxImpulse = 3.00f;    ///< perpendicular take-off speed of a perfect take-off (m/s)
constexpr float TakeoffBestOffset = -0.02f;   ///< the best moment to jump, relative to reaching the edge (s)

/** @brief Lift and drag areas of the body in the air. */
struct AeroS
{
    float m_lift = 0.0f;   ///< Cl A (m^2)
    float m_drag = 0.0f;   ///< Cd A (m^2)
};

/**
 * @brief The aerodynamic areas of a jumper in flight.
 * @param[in] vOpen    0..1 how far the V is open (0: skis parallel, the body still upright from the take-off)
 * @param[in] tilt     tilt e (0 level, positive right, negative left)
 * @param[in] landing  0..1 how far the landing position is taken (it gives up lift for control)
 * @return lift and drag areas
 */
AeroS flightAero( float vOpen, float tilt, float landing );

/**
 * @brief How clean the flight position is.
 * @param[in] tilt  tilt e
 * @return 1 when level, falling towards 0
 */
float flightEfficiency( float tilt );

/**
 * @brief The air's velocity over a slope: the wind follows the terrain, so a headwind blows up the slope (and lifts
 *        the jumper), a tailwind down it.
 * @param[in] headwind  measured wind against the jump (m/s; negative: tailwind)
 * @param[in] slope     the slope's angle below (rad, positive downhill)
 * @return the air's velocity in the hill's plane (m/s)
 */
Vector2 slopeWind( float headwind, float slope );

/**
 * @brief The acceleration of a jumper in the air.
 * @param[in] vel   velocity (m/s)
 * @param[in] air   the air's velocity (m/s)
 * @param[in] aero  lift and drag areas
 * @return acceleration (m/s^2), gravity included
 */
Vector2 flightAccel( Vector2 vel, Vector2 air, const AeroS &aero );

/**
 * @brief The acceleration along a track or slope (gravity, friction with the curve's extra pressure, air drag).
 * @param[in] speed      speed along the slope (m/s, >= 0)
 * @param[in] angle      slope angle (rad, positive downhill)
 * @param[in] curvature  1/radius of a concave curve (1/m, 0 on a straight)
 * @param[in] friction   friction coefficient
 * @param[in] dragArea   Cd A (m^2)
 * @param[in] headwind   wind against the run (m/s)
 * @return acceleration (m/s^2)
 */
float slopeAccel( float speed, float angle, float curvature, float friction, float dragArea, float headwind );

/**
 * @brief The quality of a take-off by its timing.
 * @param[in] offset   when the jumper jumped, relative to reaching the edge (s; negative: before)
 * @param[in] perfect  half the width of the window that counts as perfect (s)
 * @param[in] sigma    how quickly the quality falls off outside it (s)
 * @return 0..1 (1 perfect)
 */
float takeoffQuality( float offset, float perfect, float sigma );

/**
 * @brief The speed a take-off adds perpendicular to the table.
 * @param[in] quality  0..1
 * @return m/s
 */
float takeoffImpulse( float quality );

}   // namespace coldgold
