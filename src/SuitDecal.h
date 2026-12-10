/**
 * @file SuitDecal.h
 * @brief What lies on an athlete's suit: the start number's bib in the nation's colours (over the chest and the back)
 *        and the snow a fall has pressed into it. Both are pictures the body's shader lays over the suit by the rest
 *        pose's position (the BODY mode in Shaders.h): the bib from the second texture, the snow from the third.
 *
 * Any sport that draws a body can wear them: Figure::draw() does it for its athlete (OutfitS::m_bib, m_nation), a
 * sport with bodies of its own hands SuitMaterial( material, number, nation, female ) to Renderer::drawSkinned()
 * instead of the body's material.
 *
 * @author Rene Weller
 */
#pragma once

#include "Skin.h"

#include <raymath.h>

#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The snow a fall leaves on one athlete's suit, kept until the next run. */
class SuitSnow
{
public:
    SuitSnow() = default;
    SuitSnow( const SuitSnow & ) = delete;
    SuitSnow &operator=( const SuitSnow & ) = delete;
    ~SuitSnow();

    /** @brief A clean suit (a new run). */
    void clear();

    /**
     * @brief The body in the snow: where a part of it lies on the ground, snow sticks to that side of it (the longer,
     *        the more).
     * @param[in] model   the body
     * @param[in] pose    its pose this frame, bone by bone in the model's space
     * @param[in] world   the model's matrix
     * @param[in] ground  the snow's height under a point (x, z)
     * @param[in] dt      seconds
     */
    void touch( const SkinModel &model, const std::vector<Transform> &pose, const Matrix &world,
                const std::function<float( float x, float z )> &ground, float dt );

    /** @return some snow lies on the suit */
    bool any() const { return m_any; }

    /** @return the snow as a picture (front left, back right; brought up to date first) */
    const Texture2D &texture() const;

private:
    std::vector<unsigned char> m_mask;            ///< 256 x 128: how much snow lies there (0 .. 255)
    mutable Texture2D          m_texture = {};    ///< ... on the graphics card
    mutable bool               m_dirty = false;   ///< changed since it went up
    bool                       m_any = false;     ///< something lies there
    unsigned                   m_seed = 1u;       ///< the patches' shapes

    /**
     * @brief Presses snow onto the suit.
     * @param[in] x       across the body in the rest pose (m)
     * @param[in] y       up (m)
     * @param[in] back    on its back (else its front)
     * @param[in] radius  how far (m)
     * @param[in] amount  how much (0 .. 1, added)
     */
    void splat( float x, float y, bool back, float radius, float amount );
};

/** @brief A body's material with the bib and the snow on the suit (a temporary: hand it straight to the drawing). */
class SuitMaterial
{
public:
    /**
     * @brief The material.
     * @param[in] body    the body's own material
     * @param[in] bib     the start number (0: no bib)
     * @param[in] nation  the nation's three letters ("": the players', Germany)
     * @param[in] female  the female body (its bib a little narrower)
     * @param[in] snow    the snow on the suit (null: none)
     */
    SuitMaterial( const Material &body, int bib, const std::string &nation, bool female,
                  const SuitSnow *snow = nullptr );
    SuitMaterial( const SuitMaterial & ) = delete;
    SuitMaterial &operator=( const SuitMaterial & ) = delete;

    /** @return the material */
    operator const Material &() const { return m_material; }

private:
    static constexpr int MapCount = 12;           ///< raylib's MAX_MATERIAL_MAPS (DrawMesh() looks at that many)
    MaterialMap          m_maps[MapCount] = {};   ///< the body's maps and the two pictures
    Material             m_material = {};         ///< pointing at them
};

}   // namespace coldgold
