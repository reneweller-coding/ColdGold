/**
 * @file SkiCrossPose.h
 * @brief The ski cross racer's body: the athletic stance (knees and hips bent, the hands forward, the poles back), the
 *        tuck, the legs folding over the rollers and before a lip, arms forward in the air, the crouch in the gate
 *        rocking with the starter's cadence, the pull out of it, the pole pushes and the skating steps, the hips
 *        angulating into a berm, a stumble, a fall, the arms up for a win.
 *
 * One function poses a racer from a handful of numbers (SxPoseInS), so the posing stays apart from the sport and
 * could be shared.
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Cheer.h"
#include "Motion.h"
#include "Tumble.h"

#include <vector>

namespace coldgold
{

/** @brief What a ski cross racer's body shows in a frame. */
struct SxPoseInS
{
    int   m_body = 0;        ///< 0 male, 1 female
    float m_stance = 1.0f;   ///< 0 standing up .. 1 the race stance
    float m_tuck = 0.0f;     ///< 0 the stance .. 1 the tuck
    float m_comp = 0.0f;     ///< the legs folded: a roller absorbed, the pre-jump, a landing (0 .. 1)
    float m_air = 0.0f;      ///< flying: the arms forward (0 .. 1)
    float m_gate = 0.0f;     ///< in the gate: crouched, the hands on the handles (0 .. 1)
    float m_rock = 0.0f;     ///< ... rocking with the cadence (-1 back .. 1 forward)
    float m_pull = -1.0f;    ///< the pull out of the gate (0 .. 1 through it; below 0 none)
    float m_pole = -1.0f;    ///< a double-pole push (0 .. 1 through it; below 0 none)
    float m_skate = -1.0f;   ///< a skating step (0 .. 1 through it; below 0 none)
    int   m_skateSide = 1;   ///< its pushing leg (1 left, -1 right)
    float m_lean = 0.0f;     ///< into the turn (rad, positive left): the hips angulate, the upper body stays up
    float m_wobble = 0.0f;   ///< the arms flailing after a hard landing or a bump (0 .. 1)
    float m_fall = 0.0f;     ///< down (0 .. 1)
    float m_cheer = 0.0f;    ///< the arms up (0 .. 1)
    float m_time = 0.0f;     ///< seconds (the idle's breathing, the flailing)
    float m_speed = 0.0f;    ///< m/s (the planted poles' tips stay behind)
    float m_fallT = -1.0f;   ///< seconds since a real fall began (SxPoseOutS::m_tumble; below 0: none)
    float m_cheerT = -1.0f;  ///< seconds of the feelings after the heat (Cheer.h; below 0: none) ...
    int   m_place = 0;       ///< ... the place in the heat (1 .. 4)
};

/** @brief The posed racer in its own frame (x left, y up from the snow, z forward along the skis). */
struct SxPoseOutS
{
    std::vector<Matrix> m_bones;                ///< the body's skin matrices
    Matrix              m_skiL{}, m_skiR{};     ///< the skis (binding at the origin, tip towards +z)
    Matrix              m_poleL{}, m_poleR{};   ///< the poles (grip at the origin, along -y)
    Matrix              m_helmet{};             ///< the helmet's middle
    Matrix              m_goggles{};            ///< the goggles
    Motion              m_motion;               ///< the motion layer's springs (this racer's)
    Tumble              m_tumble;               ///< a real fall (the sport starts it, m_fallT shows it)
    bool                m_tumbling = false;     ///< ... shown now: the racer is drawn at m_fallAt
    Matrix              m_fallAt{};             ///< ... the fall's frame in the world
    Cheer               m_cheerUp;              ///< the feelings after the heat
    float               m_lift = 0.0f;          ///< ... the goggles pushed up meanwhile (0 .. 1)
};

/**
 * @brief Poses a ski cross racer.
 * @param[in]     figure  the bodies and their clips
 * @param[in]     in      what the body shows
 * @param[in,out] out     the pose (its motion layer remembers the last frames)
 * @param[in]     world   where the racer is drawn (null: the posture as it is, without the motion layer)
 */
void poseSkiCross( const Figure &figure, const SxPoseInS &in, SxPoseOutS &out, const Matrix *world = nullptr );

/** @brief The racer's gear: skis, poles and goggles, as meshes. */
struct SxGearS
{
    Mesh m_ski = {};       ///< one ski (binding at the origin, tip towards +z)
    Mesh m_pole = {};      ///< one pole (grip at the origin, along -y, 1.18 m)
    Mesh m_goggles = {};   ///< the goggles' lens

    /** @brief Builds them. */
    void build();
    /** @brief Frees them. */
    void unload();
};

/**
 * @brief Draws a posed racer.
 * @param[in,out] r       the renderer
 * @param[in]     figure  the bodies
 * @param[in]     gear    the gear's meshes
 * @param[in]     pose    the pose
 * @param[in]     world   the racer's frame in the world (a real fall draws in its own)
 * @param[in]     body    0 male, 1 female
 * @param[in]     outfit  the colours (suit with the bib's panels, helmet, skis)
 */
void drawSkiCross( Renderer &r, const Figure &figure, const SxGearS &gear, const SxPoseOutS &pose, const Matrix &world,
                   int body, const OutfitS &outfit );

}   // namespace coldgold
