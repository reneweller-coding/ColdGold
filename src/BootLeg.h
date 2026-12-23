/**
 * @file BootLeg.h
 * @brief The leg in a ski boot, for every sport on skis: where the knee goes when the boot holds the shin.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>
#include <vector>

namespace coldgold
{

class SkinModel;

/**
 * @brief Where a knee goes in a ski boot: the boot leans the shin forward but holds it upright across the ski, so the
 *        knee lies over its ski, and skis on edge take the knees into the turn with them. Of the circle the knee can
 *        lie on (about the line from the hip to the ankle) the point where the shin stands upright across the ski, on
 *        the side the ski points to.
 * @param[in] hip     the hip joint
 * @param[in] ankle   where the ankle goes
 * @param[in] thigh   the thigh's length (hip to knee)
 * @param[in] shin    the shin's length (knee to ankle)
 * @param[in] across  the ski's axis across (the shin stands square to it)
 * @param[in] ahead   the side the knee bends to (the ski's forward)
 * @param[in] most    how far the knee may leave the forward direction for it (the sine of the angle about the leg): a
 *                    foot far out would otherwise fold the knee sideways
 * @return the direction for SkinModel::reach(), from the hip-ankle line to the knee
 */
Vector3 bootKnee( Vector3 hip, Vector3 ankle, float thigh, float shin, Vector3 across, Vector3 ahead, float most = 1.0f );

/**
 * @brief Puts a leg's foot in its place, the knee where the boot holds the shin.
 * @param[in]     m       the body
 * @param[in,out] pose    its joints
 * @param[in]     thigh   the thigh's bone
 * @param[in]     calf    the shin's bone
 * @param[in]     foot    the foot's bone
 * @param[in]     ankle   where the ankle goes
 * @param[in]     across  the ski's axis across
 * @param[in]     ahead   the ski's forward
 */
void reachInBoot( const SkinModel &m, std::vector<Transform> &pose, int thigh, int calf, int foot, Vector3 ankle, Vector3 across, Vector3 ahead );

}   // namespace coldgold
