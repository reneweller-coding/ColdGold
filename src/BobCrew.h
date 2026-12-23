/**
 * @file BobCrew.h
 * @brief The sled athletes' bodies, posed by hand: the bob crew, the skeleton slider and the luger.
 *
 * A posture is a handful of numbers in the sled's frame: where the hips are, how far the back bends and to which
 * side, where the head looks, where hands and feet go and which way elbows and knees point. Postures blend number by
 * number, so a jump into the bob is a path from the sprint into the seat and not a crossfade of bones. The body is
 * built from the symmetric T-pose: the pelvis is placed and tipped, the spine aimed, the head turned, and arms and
 * legs reach their targets by two-bone IK; hands can close round a bar.
 *
 * The sprint's legs come from the stride's phase: a foot lands ahead of the hips, its ball stays on the ice while the
 * body runs over it (it moves back exactly as fast as the sled goes), it pushes off on the toes and swings through
 * with the heel high behind; the hips bob twice a stride.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Skin.h"

#include <vector>

namespace coldgold
{

/** @brief A posture in the sled's frame (x to the sled's left, y up, z forward; its runners on the ice at y 0). */
struct CrewPoseS
{
    Vector3 m_pelvis{ 0.0f, 0.95f, 0.0f };   ///< the pelvis bone
    float   m_pitch = 0.0f;                  ///< the pelvis tipped forward (rad; face down pi/2, on the back -pi/2)
    float   m_yaw = 0.0f;                    ///< the pelvis turned to its left (rad)
    float   m_roll = 0.0f;                   ///< the pelvis tilted, its left side up (rad)
    float   m_lean = 0.0f;                   ///< the back's line (pelvis to neck) from upright towards forward (rad)
    float   m_side = 0.0f;                   ///< ... and towards the left (rad)
    float   m_round = 0.0f;                  ///< the upper back curled forward on top of that (rad)
    float   m_twist = 0.0f;                  ///< the shoulders turned about the back's line (rad, right-hand rule)
    float   m_nod = 0.0f;                    ///< the head bowed (rad; negative: chin up)
    float   m_tilt = 0.0f;                   ///< the head tilted to its left (rad)
    float   m_turn = 0.0f;                   ///< the head turned to its left (rad)
    float   m_shrug[2] = {};                 ///< the shoulders drawn up (rad; arms overhead), left and right
    Vector3 m_hand[2] = {};                  ///< the wrists, left and right
    Vector3 m_elbow[2] = {};                 ///< which way the elbows point
    Vector3 m_foot[2] = {};                  ///< the ankles
    Vector3 m_knee[2] = {};                  ///< which way the knees point
    Vector3 m_toes[2] = {};                  ///< where the feet point (ankle to ball; zero: as the shin leaves them)
    float   m_fist = 0.0f;                   ///< 0 open hands .. 1 fists round a bar or a handle
};

/**
 * @brief Blends two postures number by number.
 * @param[in] a  at t = 0
 * @param[in] b  at t = 1
 * @param[in] t  0..1
 * @return the posture between
 */
CrewPoseS mixPose( const CrewPoseS &a, const CrewPoseS &b, float t );

/** @brief A body's bones and measures, found once. */
struct CrewRigS
{
    bool                   m_ok = false;     ///< the body has every bone the postures need
    int                    m_pelvis = -1;    ///< pelvis
    int                    m_spine[3] = {};  ///< spine_01 .. spine_03
    int                    m_neck = -1;      ///< neck_01
    int                    m_head = -1;      ///< the head
    int                    m_clavicle[2] = {};   ///< left, right
    int                    m_upper[2] = {};      ///< upper arms
    int                    m_lower[2] = {};      ///< forearms
    int                    m_hand[2] = {};       ///< hands
    int                    m_thigh[2] = {};      ///< thighs
    int                    m_calf[2] = {};       ///< shins
    int                    m_foot[2] = {};       ///< feet (the ankles)
    int                    m_ball[2] = {};       ///< balls of the feet
    int                    m_finger[2][4][3] = {};   ///< index, middle, ring, pinky: three joints each
    int                    m_thumb[2][3] = {};       ///< the thumbs
    float                  m_leg = 0.9f;         ///< hip joint to ankle, the leg straight (m)
    float                  m_arm = 0.55f;        ///< shoulder to wrist, the arm straight (m)
    float                  m_back = 0.5f;        ///< pelvis to the neck (m)
    float                  m_hipDrop = 0.05f;    ///< the hip joints under the pelvis bone (m)
    float                  m_footLen = 0.15f;    ///< ankle to the ball of the foot (m)
    float                  m_footDown = 0.45f;   ///< the angle ankle to ball below the sole's line, standing (rad)
    float                  m_ballLift = 0.03f;   ///< the ball's joint above the sole (m)
    std::vector<Transform> m_base;               ///< the T-pose the postures start from
};

/**
 * @brief Finds a body's bones and measures it.
 * @param[in] m      the body
 * @param[in] tpose  its T-pose clip
 * @return the rig (m_ok false if a bone is missing)
 */
CrewRigS crewRig( const SkinModel &m, int tpose );

/**
 * @brief Builds a body in a posture.
 * @param[in]  m    the body
 * @param[in]  rig  its rig
 * @param[in]  p    the posture
 * @param[out] out  each bone's place in the sled's frame
 */
void poseCrew( const SkinModel &m, const CrewRigS &rig, const CrewPoseS &p, std::vector<Transform> &out );

/**
 * @brief Where the helmet sits on a posed body.
 * @param[in] m     the body
 * @param[in] rig   its rig
 * @param[in] pose  the posed bones
 * @return the helmet's centre and the head's turn as a matrix (the body's space; z the face's way)
 */
Matrix crewHelmet( const SkinModel &m, const CrewRigS &rig, const std::vector<Transform> &pose );

/**
 * @brief Where the suit's collar goes round the neck of a posed body.
 * @param[in] rig   the body's rig
 * @param[in] pose  the posed bones
 * @return y along the neck (from its root to the head), scaled to its length (the body's space)
 */
Matrix crewNeck( const CrewRigS &rig, const std::vector<Transform> &pose );

/** @brief A sprint beside the sled. */
struct StrideS
{
    float m_phase = 0.0f;    ///< strides (cycles); the left foot lands at whole numbers
    float m_speed = 0.0f;    ///< the sled's speed (m/s): a foot on the ice moves back this fast
    float m_period = 0.6f;   ///< seconds a stride (one press of the push)
    float m_land = 0.30f;    ///< how far ahead of the pelvis a foot lands (m)
    float m_reach = 0.85f;   ///< the longest stance: how far the body runs over a foot on the ice (m)
    float m_width = 0.11f;   ///< the feet's distance from the middle (m)
    float m_lift = 0.3f;     ///< how high the heel comes up behind (m; 0: standing, no run)
    float m_bounce = 0.03f;  ///< how much the hips rise and fall (m)
    float m_radius = 1.5f;   ///< the channel's cross-section: the feet stand on its curved floor
};

/**
 * @brief The legs of a sprint: sets the feet, the toes, the knees, bobs the hips, turns and tilts the pelvis (the
 *        shoulders stay with the hands on the sled). How a leg gets from one step to the next is measured from
 *        recordings of runners (StrideCurves.h); where it stands and how long follows from the sled's speed.
 * @param[in]     rig  the body's rig (its leg and foot)
 * @param[in,out] p    the posture (its pelvis is where the runner is; the legs are set)
 * @param[in]     s    the stride
 */
void sprintLegs( const CrewRigS &rig, CrewPoseS &p, const StrideS &s );

/** @brief The bob's brake lever: its pivot beside the brakeman's hip (the left one; the right one mirrored). */
inline constexpr Vector3 BobLeverPivot = { 0.25f, 0.14f, -0.30f };
/** @brief ... its length to the grip (m). */
inline constexpr float BobLeverLength = 0.40f;

/**
 * @brief The channel's floor under a point beside the middle of the sled (the channel is round across).
 * @param[in] x       metres from the middle
 * @param[in] radius  the cross-section's radius
 * @return its height over the lowest line
 */
inline float iceAt( float x, float radius )
{
    const float r = std::max( radius, std::fabs( x ) + 0.01f );
    return r - std::sqrt( r * r - x * x );
}

}   // namespace coldgold
