/**
 * @file LightBeams.h
 * @brief The floodlights' beams at night: soft cones of light from each lamp head down through the haze and the falling
 *        snow, brightest at the lamp, fading along the beam and towards its edges (a cone seen side-on is thin at its
 *        rim and thick through its middle), stronger the more snow and haze there is in the air.
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"

#include <vector>

namespace coldgold
{

/** @brief One floodlight's beam. */
struct BeamS
{
    Vector3 m_from;            ///< the lamp head (the cone's tip)
    Vector3 m_to;              ///< where its middle meets the ground
    float   m_radius = 8.0f;   ///< its radius there (m)
};

/**
 * @brief Draws the beams (inside the 3D pass, after the solid scene and the particles): added light, behind what
 *        hides them, writing no depth.
 * @param[in] beams    the beams
 * @param[in] camera   the view
 * @param[in] light    the light (only at night; the haze and the snow make them stronger)
 * @param[in] quality  the graphics level (0 low: coarser cones)
 * @param[in] near     over how many metres from the camera a beam's wall fades in (close by it would sweep over the
 *                     whole picture)
 */
void drawBeams( const std::vector<BeamS> &beams, const Camera3D &camera, const LightS &light, int quality,
                float near = 28.0f );

/**
 * @param[in] beams  the beams
 * @param[in] p      a point
 * @return how much it lies in a beam's light (0 outside .. 1 on its axis near the lamp)
 */
float beamLight( const std::vector<BeamS> &beams, Vector3 p );

}   // namespace coldgold
