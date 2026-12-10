/**
 * @file Puff.h
 * @brief Soft particles: powder snow thrown up as little clouds, ice chips as glints, each a soft round billboard
 *        facing the camera; brighter with the sun behind them.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

namespace coldgold
{

/**
 * @brief Before a batch of puffs: they blend over each other without hiding one another.
 */
void beginPuffs();

/**
 * @brief One puff.
 * @param[in] camera  the view
 * @param[in] pos     its middle
 * @param[in] size    its diameter (m)
 * @param[in] color   its colour and opacity
 * @param[in] sunDir  towards the sun (normalized; a puff between the camera and the sun glows)
 */
void drawPuff( const Camera3D &camera, Vector3 pos, float size, Color color, Vector3 sunDir );

/** @brief After a batch of puffs. */
void endPuffs();

}   // namespace coldgold
