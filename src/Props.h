/**
 * @file Props.h
 * @brief Things every venue has: snowy spruces and spectators of boxes (whose arms the shader raises when they
 *        cheer, see the crowd mode of the lit shader).
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Rng.h"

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

/**
 * @brief Adds a spectator: legs, jacket, head with a cap, two arms for cheering, now and then a flag.
 * @param[in,out] mb    the mesh (draw it in the crowd mode)
 * @param[in]     feet  where they stand
 * @param[in,out] rng   randomness (clothes, size, rhythm)
 */
void addSpectator( MeshBuilder &mb, Vector3 feet, Rng &rng );

}   // namespace coldgold
