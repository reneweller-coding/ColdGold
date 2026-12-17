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

/** @brief The kinds of trees addTree() plants (each a shape of its own). */
enum TreeKindE : int
{
    TREE_SPRUCE_A = 0,   ///< a Norway spruce, heavy with snow
    TREE_SPRUCE_B = 1,   ///< a narrower spruce, less snow, the green showing
    TREE_FIR = 2,        ///< a silver fir: flatter layers, a rounder top
    TREE_YOUNG = 3,      ///< a young spruce, bushy down to the snow
    TREE_DEAD = 4,       ///< a dead spruce: grey wood, bare twigs, a broken top
    TreeKinds = 5
};

/** @brief The box a kind's far picture is baked in and drawn on, in units of the tree's height. */
struct TreePictureS
{
    float m_halfWidth = 0.32f;   ///< half its width
    float m_height = 1.28f;      ///< its height
    float m_below = 0.03f;       ///< how far it reaches below the foot
};

/**
 * @brief The near look of a kind of tree, one unit high, its foot at the origin: the trunk and the cards of its
 *        branches and its top (textured from the trees' atlas, see SurfaceE::TREE for the vertex colours' alpha).
 * @param[in,out] mb    the mesh
 * @param[in]     kind  a TreeKindE
 */
void buildTreeShape( MeshBuilder &mb, int kind );

/**
 * @param[in] kind  a TreeKindE
 * @return the box its far picture is baked in
 */
TreePictureS treePicture( int kind );

/**
 * @brief Plants a snowy conifer: mostly spruces, some firs, now and then a young or a dead one.
 * @param[in,out] mb    the forest's mesh (draw it with SurfaceE::TREE)
 * @param[in]     base  its foot on the ground
 * @param[in]     tall  its height (m; a young tree stays smaller)
 * @param[in,out] rng   randomness (kind, shape, turn; three draws, as the old cones took)
 */
void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng );

/**
 * @brief The shares of the kinds addTree() plants (what is left after the four is the narrow spruce): the defaults are
 *        the mix every venue's forest had before. A resort's forest shifts them (Resort.h): more firs in the pre-Alps,
 *        more dead grey trees where bare broadleaf woods are meant, young bushy ones at a tree line.
 */
struct TreeMixS
{
    float m_dead = 0.05f;      ///< dead spruces (grey wood, bare twigs)
    float m_young = 0.09f;     ///< young spruces (bushy, small)
    float m_fir = 0.18f;       ///< silver firs
    float m_spruceA = 0.34f;   ///< heavy-snow Norway spruces (the rest, 0.34 by default: the narrow ones)
};

/**
 * @brief Plants a snowy conifer with a mix of its own.
 * @param[in,out] mb    the forest's mesh (draw it with SurfaceE::TREE)
 * @param[in]     base  its foot on the ground
 * @param[in]     tall  its height (m; a young tree stays smaller)
 * @param[in,out] rng   randomness (three draws, as addTree() above takes)
 * @param[in]     mix   the shares of the kinds
 */
void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng, const TreeMixS &mix );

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
