/**
 * @file SkimoBody.h
 * @brief A ski mountaineer's body: the skinned figure posed for what it does (striding on skins, the kick turn,
 *        the transitions, climbing the steps with the skis on the backpack, the descent), and its kit: the short race
 *        skis with their skins, the poles, the backpack, the helmet.
 *
 * The pose comes from SkimoLookS alone, so a recorded run is posed exactly as it was raced. The feet go where the
 * race put them on the snow (the legs reach them by two-bone IK), the hips between them; the arms swing against the
 * legs and the poles stay where they went into the snow while the body passes them.
 *
 * @author Rene Weller
 */
#pragma once

#include "Cheer.h"
#include "Tumble.h"
#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"
#include "SkimoRacer.h"

#include <vector>

namespace coldgold
{

/** @brief A racer posed for drawing. */
struct SkimoPoseS
{
    std::vector<Matrix> m_bones;                     ///< skin matrices
    Matrix              m_world = MatrixIdentity();  ///< the body's space to the world
    Matrix              m_ski[2] = { MatrixIdentity(), MatrixIdentity() };    ///< the skis (body's space)
    float               m_skin[2] = { 1.0f, 1.0f };  ///< how much of each skin is still on its ski (from the tail)
    bool                m_strip[2] = {};             ///< a ripped skin in the hand
    Vector3             m_stripA[2] = {};            ///< ... from here (body's space)
    Vector3             m_stripB[2] = {};            ///< ... to here
    Matrix              m_pole[2] = { MatrixIdentity(), MatrixIdentity() };   ///< the poles (body's space)
    Matrix              m_pack = MatrixIdentity();   ///< the backpack (body's space)
    Matrix              m_hat = MatrixIdentity();    ///< the helmet (body's space)
    Vector3             m_head{};                    ///< the head (world; the camera looks at it)
    bool                m_ready = false;             ///< posed
    Motion              m_motion;                    ///< the motion layer (this racer's)
    Cheer               m_cheer;                     ///< the feelings after the line (Cheer.h)
    Tumble              m_fall;                      ///< a fall on the descent (SkimoLookS::m_fallT shows it)
};

/** @brief The bodies' kit and their posing. */
class SkimoBody
{
public:
    /** @brief Builds the kit's meshes. */
    void build();
    /** @brief Frees them. */
    void unload();

    /**
     * @brief Poses a racer.
     * @param[in]  figure  the bodies and clips
     * @param[in]  body    0 male, 1 female
     * @param[in]  look    what it does
     * @param[in,out] out   the pose (its motion layer remembers the last frames)
     */
    void pose( const Figure &figure, int body, const SkimoLookS &look, SkimoPoseS &out ) const;

    /**
     * @brief Draws a posed racer.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     body    0 male, 1 female
     * @param[in]     p       the pose
     * @param[in]     suit    suit, stripes, legs
     * @param[in]     skins   the skins on the skis (the climb)
     * @param[in]     layout  the suit's layout (0 the players' own, else a nation's: suitLayout())
     * @param[in]     accent  its accent
     * @param[in]     looks   the face (from the name)
     */
    void draw( Renderer &r, const Figure &figure, int body, const SkimoPoseS &p, const Color suit[3], bool skins,
               int layout = 0, Color accent = { 245, 245, 245, 255 }, const LooksS &looks = {} ) const;

private:
    Mesh m_ski = {};    ///< a race ski (binding at the origin, tip towards +z, base at y = 0)
    Mesh m_skin = {};   ///< a skin: a strip one metre long from z = 0, under a ski's base
    Mesh m_pole = {};   ///< a pole (along -y from the grip, 1.35 m)
    Mesh m_pack = {};   ///< the race backpack (centred)
    Mesh m_box = {};    ///< a unit cube (a ripped skin in the hand)
};

}   // namespace coldgold
