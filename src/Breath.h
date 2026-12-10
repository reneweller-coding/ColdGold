/**
 * @file Breath.h
 * @brief Breath in the cold: little clouds in front of the mouth, one with every breath out. Calm and slow at rest,
 *        quick, deep and big after an effort; they leave the mouth, slow down in the still air, grow, rise a little
 *        and fade (soft billboards, see Puff.h).
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"
#include "Rng.h"

#include <vector>

namespace coldgold
{

/** @brief One athlete's breath. */
class Breath
{
public:
    /**
     * @brief Breathes on.
     * @param[in] mouth     where the mouth is
     * @param[in] forward   where the head looks
     * @param[in] velocity  how the athlete moves (the clouds stay behind in the air)
     * @param[in] effort    0 at rest .. 1 out of breath (below 0: no breath shows, the clouds there fade)
     * @param[in] dt        seconds
     */
    void update( Vector3 mouth, Vector3 forward, Vector3 velocity, float effort, float dt );

    /**
     * @brief Draws the clouds (inside the 3D pass, after the solid scene).
     * @param[in] camera  the view
     * @param[in] light   the light (their brightness, the sun behind them)
     */
    void draw( const Camera3D &camera, const LightS &light ) const;

    /** @brief No clouds (a new run, the replay). */
    void clear() { m_puffs.clear(); }

private:
    /** @brief A little cloud. */
    struct PuffS
    {
        Vector3 m_pos;            ///< its middle
        Vector3 m_vel;            ///< how it drifts
        float   m_age = 0.0f;     ///< seconds since it left the mouth
        float   m_life = 1.5f;    ///< seconds it lasts
        float   m_size = 0.3f;    ///< its full diameter (m)
        float   m_alpha = 0.3f;   ///< its opacity at the thickest
    };
    std::vector<PuffS> m_puffs;            ///< the clouds in the air
    Rng                m_rng{ 9071u };     ///< randomness
    float              m_phase = 0.0f;     ///< through the breath, 0 .. 1 (the breath out in the first part)
    float              m_effort = 0.0f;    ///< the breathing's effort, smoothed
    float              m_emit = 0.0f;      ///< seconds to the next cloud of this breath
};

}   // namespace coldgold
