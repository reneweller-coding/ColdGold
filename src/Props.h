/**
 * @file Props.h
 * @brief Things every venue has: snowy conifers and spectators of boxes (whose arms the shader raises when they
 *        cheer, see the crowd mode of the lit shader).
 *
 * A tree has two looks: near the camera its shape (a trunk with bark, layers of branch cards painted with needles and
 * snow, see tools/make_trees.py), one of a few shapes turned and scaled into place; farther off a picture of that
 * shape, baked once at the start (Renderer), on a card that turns to face the view. addTree() writes both into a
 * venue's forest mesh, a part each (MeshBuilder::beginPart()); the renderer picks per cell and per tree which look is
 * drawn and blends the one into the other over a few metres.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Rng.h"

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
 * @brief Adds a spectator: legs, jacket, head with a cap, two arms for cheering, now and then a flag.
 * @param[in,out] mb    the mesh (draw it in the crowd mode)
 * @param[in]     feet  where they stand
 * @param[in,out] rng   randomness (clothes, size, rhythm)
 */
void addSpectator( MeshBuilder &mb, Vector3 feet, Rng &rng );

}   // namespace coldgold
