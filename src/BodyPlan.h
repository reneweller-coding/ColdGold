/**
 * @file BodyPlan.h
 * @brief A posture of the whole body ("eine Haltung") as a handful of numbers, and the skeleton bent into it: the
 *        shared ground of the falls (Tumble.h) and of the feelings after a run (Cheer.h).
 *
 * A plan names where the hips are and how they are tipped, how the upper body leans, bends sideways and turns against
 * them, the head's nod and turn, where the hands and the feet go and which way the elbows and the knees point. The
 * skeleton is bent into it from the T-pose by turning the trunk's bones and reaching the hands and the feet by two-bone
 * IK; what a plan does not name (the fingers round a pole's grip, the toes) stays as the sport had it. Plans blend into
 * each other number by number (mixPlan), so a sequence of a few of them moves like a body and never pops.
 *
 * The figure's frame is the sports': x to the figure's left, y up, z forward, the soles at y = 0. A hand is given from
 * its shoulder in the upper body's frame (x out to its own side, y up along the spine, z to the chest's front), or fixed
 * in the figure's frame; a foot in the figure's frame (x out to its own side), its sole flat on the floor or carried by
 * the shin like a ski boot.
 *
 * @author Rene Weller
 */
#pragma once

#include "Motion.h"
#include "Skin.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief A posture (every angle in radians, every place in metres). */
struct BodyPlanS
{
    Vector3 m_pelvis{ 0.0f, 0.95f, -0.04f };   ///< the pelvis bone (the figure's frame)
    float   m_hipPitch = 0.0f;                 ///< the pelvis tipped forward
    float   m_hipRoll = 0.0f;                  ///< ... rolled, its left side down
    float   m_hipYaw = 0.0f;                   ///< ... turned to the left
    float   m_lean = 0.0f;                     ///< the upper body leaning forward (from the figure's up)
    float   m_side = 0.0f;                     ///< ... bent to the left
    float   m_twist = 0.0f;                    ///< ... turned to the left
    float   m_round = 0.0f;                    ///< the upper back rounded forward
    float   m_nod = 0.0f;                      ///< the head nodding down (against the upper body)
    float   m_look = 0.0f;                     ///< ... turned to the left
    float   m_tilt = 0.0f;                     ///< ... tilted to the left
    float   m_shrug[2] = {};                   ///< the shoulders raised (left, right)
    Vector3 m_hand[2] = { { 0.06f, -0.47f, 0.04f },
                          { 0.06f, -0.47f, 0.04f } };   ///< the wrists from the shoulders (upper body: out, up, front)
    Vector3 m_handAt[2] = {};                           ///< ... fixed in the figure's frame (x out)
    float   m_handFix[2] = {};                          ///< 0 m_hand .. 1 m_handAt
    Vector3 m_elbow[2] = { { 0.3f, 0.0f, -1.0f },
                           { 0.3f, 0.0f, -1.0f } };   ///< which way the elbows point (upper body: out, up, front)
    Vector3 m_palm[2] = {};   ///< which way the palms face (upper body: out, up, front; zero: down, on from the arm)
    Vector3 m_foot[2] = { { 0.12f, 0.086f, -0.06f },
                          { 0.12f, 0.086f, -0.06f } };   ///< the ankles (the figure's frame, x out)
    Vector3 m_knee[2] = { { 0.15f, 0.0f, 1.0f },
                          { 0.15f, 0.0f, 1.0f } };   ///< which way the knees point (the figure's frame, x out)
    float   m_flat[2] = { 1.0f, 1.0f };   ///< the feet: 1 flat on the floor (toes forward), 0 carried by the shin
    float   m_toes[2] = {};               ///< ... the toes raised from there
    float   m_toesOut[2] = {};            ///< ... turned out
    Vector3 m_toesTo[2] = { { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.0f } };     ///< the toes this way (the figure's
                                                                              ///< frame, x out) ...
    Vector3 m_soleTo[2] = { { 0.0f, -1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } };   ///< ... the sole facing this way
    float   m_footFix[2] = {};   ///< 0 the feet as above .. 1 turned exactly so (a ski on a slope)
};

/**
 * @brief Blends two postures number by number.
 * @param[in] a  the one
 * @param[in] b  the other
 * @param[in] t  0 a .. 1 b
 * @return the blend
 */
BodyPlanS mixPlan( const BodyPlanS &a, const BodyPlanS &b, float t );

/** @return the plain standing posture (the arms hanging, the feet flat, a little give in the knees) */
BodyPlanS standingPlan();

/**
 * @brief Sitting on a bench (the kiss and cry, the coach beside the athlete): the seat 0.46 m over the floor, the
 *        thighs level, the shins down to the feet flat on the floor before it, the hands on the knees.
 * @param[in] feetY  the ankles over the floor (0.086 in shoes; a board or skis under the boots lift them)
 * @param[in] feetX  ... out from the middle (a snowboard's bindings keep them wide apart)
 * @return the posture
 */
BodyPlanS benchPlan( float feetY = 0.086f, float feetX = 0.15f );

/** @brief A body's bones for the plans (found once per body). */
struct BodyRigS
{
    Motion::RigS           m_rig;          ///< the named bones (the motion layer's finder)
    std::vector<Transform> m_rest;         ///< the T-pose (the plans' zero)
    bool                   m_ok = false;   ///< found
};

/**
 * @brief The bones of a body (looked up once and kept for the life of the game).
 * @param[in] m  the body
 * @return its rig (m_ok false: the plans leave its poses alone)
 */
const BodyRigS &bodyRig( const SkinModel &m );

/**
 * @brief Bends a skeleton into a posture.
 * @param[in]     m      the body
 * @param[in]     p      the posture
 * @param[in,out] P      in: a pose of the sport (what the plan does not name stays: the fingers, the toes); out: the
 *                       plan's
 * @param[in]     whole  false: the upper body only (the spine, the head, the arms), the hips and the legs stay the
 *                       sport's (a celebration on skis that stay planted)
 */
void poseBody( const SkinModel &m, const BodyPlanS &p, std::vector<Transform> &P, bool whole = true );

/**
 * @brief Turns a whole pose about a point (every bone: what hangs where stays as it is).
 * @param[in,out] P      the pose
 * @param[in]     q      the turn
 * @param[in]     pivot  about this point
 */
void turnPose( std::vector<Transform> &P, Quaternion q, Vector3 pivot );

/**
 * @brief Moves a thing hung on a bone of one pose to where that bone is in another (as Motion::carry).
 * @param[in] thing  its matrix (the figure's frame) on the first pose
 * @param[in] from   the bone in the first pose
 * @param[in] to     ... in the second
 * @return its matrix on the second pose
 */
Matrix carryOn( const Matrix &thing, const Transform &from, const Transform &to );

/**
 * @brief carryOn() for a point.
 * @param[in] p     a point (the figure's frame) on the first pose
 * @param[in] from  the bone in the first pose
 * @param[in] to    ... in the second
 * @return where it is on the second pose
 */
Vector3 carryOn( Vector3 p, const Transform &from, const Transform &to );

}   // namespace coldgold
