/**
 * @file Props.h
 * @brief Things every venue has: snowy spruces and the spectators' places (the crowd itself is Fans: skinned bodies
 *        near, instanced bodies further off, pictures far away).
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Rng.h"

#include <vector>

namespace coldgold
{

/**
 * @brief Adds a snowy spruce.
 * @param[in,out] mb    the mesh
 * @param[in]     base  its foot on the ground
 * @param[in]     tall  its height (m)
 * @param[in,out] rng   randomness (shape and colour)
 */
void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng );

/** @brief A spectator's place in a stand or by the course (Fans dresses and animates them). */
struct SpectatorS
{
    Vector3  m_feet{};       ///< where they stand
    float    m_yaw = 0.0f;   ///< facing (rad about y; 0 looks along +z)
    unsigned m_seed = 0u;    ///< their looks
};

/**
 * @brief Adds a spectator.
 * @param[in,out] crowd  the venue's spectators (hand them to Fans::build())
 * @param[in]     feet   where they stand
 * @param[in]     look   what they watch (they face it, a little turned each)
 * @param[in,out] rng    randomness (their looks)
 */
void addSpectator( std::vector<SpectatorS> &crowd, Vector3 feet, Vector3 look, Rng &rng );

}   // namespace coldgold
