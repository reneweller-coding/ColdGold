/**
 * @file RendererInternal.h
 * @brief What the renderer's files (Renderer.cpp, RendererDraw.cpp, RendererForest.cpp, RendererGpuTimes.cpp,
 *        RendererLight.cpp, RendererPasses.cpp, RendererPost.cpp, RendererTargets.cpp) share: the GPU's time per
 *        stage, the wind's way, a view's frustum and the loader of a render target. It was the anonymous
 *        namespace of the one big Renderer.cpp; only the renderer's own files include it.
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"

namespace coldgold
{

// The GPU's time per stage (RendererGpuTimes.cpp).

/** @return the GPU's time per stage is being measured (COLDGOLD_GPU_TIMES and a driver with time stamps) */
bool gpuOn();

/** @brief Starts measuring if asked for (COLDGOLD_GPU_TIMES) and the driver has time stamps. */
void gpuInit();

/** @brief The frame's drawing begins (once a frame; later calls do nothing). */
void gpuStart();

/**
 * @brief A stage has ended.
 * @param[in] stage  its name
 */
void gpuMark( const char *stage );

/** @brief The frame has ended: the next slot, whose stamps (made a few frames ago) are read now if they are ready. */
void gpuEnd();

/** @brief The means per stage, printed (one line, like the --bench line), and the queries freed. */
void gpuPrint();

// The light (RendererLight.cpp).

/// The wind's way over the ground (x, z): the trees lean, the clouds and their shadows drift, the snow drives along it.
constexpr Vector2 WindDir = { 0.80f, 0.60f };

/**
 * @param[in] light  the light
 * @param[in] time   seconds
 * @return how much the trees sway now (its wind, in a storm with the gusts)
 */
float swayNow( const LightS &light, float time );

// What a view can see (RendererDraw.cpp).

/** @brief The six planes of a view's frustum (a, b, c, d: inside where a x + b y + c z + d >= 0). */
struct FrustumS
{
    Vector4 m_planes[6];   ///< left, right, below, above, near, far
};

/**
 * @param[in] vp  the view and projection (raylib's order: the view first)
 * @return its frustum's planes
 */
FrustumS frustumOf( const Matrix &vp );

/**
 * @param[in] f       a frustum
 * @param[in] centre  a sphere's middle
 * @param[in] radius  its radius
 * @return some of the sphere is inside
 */
bool sphereIn( const FrustumS &f, Vector3 centre, float radius );

// The render targets (RendererTargets.cpp).

/**
 * @brief A render target, in half floats where the driver has them (light above white survives till the tone curve).
 * @param[in] w      width
 * @param[in] h      height
 * @param[in] depth  with a depth buffer
 * @param[in] hdr    half floats (else 8 bits a channel)
 * @return the target (id 0: failed)
 */
RenderTexture2D loadTarget( int w, int h, bool depth, bool hdr );

}   // namespace coldgold
