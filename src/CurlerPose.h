/**
 * @file CurlerPose.h
 * @brief The curlers' bodies: a player on the ice with its broom, its feet that step or glide after it over the ice,
 *        and the pieces its postures are built from (a bent back, a head that looks somewhere, hands on the broom's
 *        handle, a fist pump, hands on the head, a high five).
 *
 * The figures are Quaternius' base bodies; a posture starts from a clip's frame (the breathing of the idle clip), the
 * hips are placed, the spine bent, and arms and legs reach their targets by two-bone IK. Model space: x to the left,
 * y up, z forward.
 *
 * @author Rene Weller
 */
#pragma once

#include "Motion.h"
#include "Skin.h"

#include <raylib.h>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief A foot of a curler: planted on the ice, on its way to the next spot, or gliding on the slider. */
struct FootS
{
    Vector2 m_at{};        ///< where its ankle is above the ice (x along the sheet, y across)
    Vector2 m_from{};      ///< where its step began
    float   m_step = 1.0f; ///< 0..1 through a step (1: on the ice)
    float   m_lift = 0.0f; ///< how high it is off the ice now (m)
};

/** @brief One of the players on the ice. */
struct CurlerS
{
    int                 m_body = 0;        ///< 0 male, 1 female
    Vector3             m_pos{};           ///< feet (world)
    float               m_yaw = 0.0f;      ///< facing (rad about y; 0 looks along +z)
    Vector2             m_vel{};           ///< how it moves over the ice (m/s; the sheet's x and y)
    FootS               m_feet[2];         ///< left, right
    int                 m_lastFoot = 1;    ///< the foot that stepped last
    bool                m_placed = false;  ///< its feet are on the ice (false: they are set under it at once)
    float               m_stroke = 0.0f;   ///< the broom's strokes (rad)
    float               m_effort = 0.0f;   ///< 0 the broom lifted .. 1 sweeping hard
    float               m_bob = 0.0f;      ///< the hips' bounce with the steps (rad)
    float               m_react = 0.0f;    ///< seconds into its reaction to a shot
    std::vector<Matrix> m_bones;           ///< skin matrices
    Matrix              m_world{};         ///< model to world
    Matrix              m_hatAt{};         ///< the cap (model space)
    Matrix              m_padAt{};         ///< the broom's pad (world; flat, its long side along x)
    Matrix              m_handleAt{};      ///< the broom's handle (world; along +y from the pad)
    Vector3             m_padPos{};        ///< where the pad is (world)
    Vector3             m_headAt{};        ///< the top of the head (world; where a call is shown)
    bool                m_broom = true;    ///< holds a broom
    Motion              m_motion;          ///< the motion layer
    float               m_clock = 0.0f;    ///< its seconds (the game's, a time lapse's quicker)
};

namespace curler
{

/** @brief The broom: from the pad's middle to the handle's end (m). */
constexpr float HandleLength = 1.25f;

/**
 * @brief Builds a figure's world matrix from its place and facing.
 * @param[in,out] cu  the figure
 */
void place( CurlerS &cu );

/**
 * @param[in] cu  a figure
 * @return its forward direction on the sheet
 */
Vector2 forward( const CurlerS &cu );

/**
 * @param[in] dir  a direction on the sheet
 * @return the yaw that makes a figure face along it
 */
float facing( Vector2 dir );

/**
 * @brief Turns the yaw towards another the short way round.
 * @param[in] from  the yaw now
 * @param[in] to    the wanted yaw
 * @param[in] rate  1/s
 * @param[in] dt    seconds
 * @return the new yaw
 */
float turnTowards( float from, float to, float rate, float dt );

/**
 * @brief Sets the hips: the pelvis moved to a point of the model space, its tilt kept.
 * @param[in]     m    the body
 * @param[in,out] P    its pose
 * @param[in]     at   where the pelvis goes
 */
void hips( const SkinModel &m, std::vector<Transform> &P, Vector3 at );

/**
 * @brief Bends the back: the spine from the waist to the neck points forward by a lean, sideways by a tilt, and the
 *        chest turns about it.
 * @param[in]     m      the body
 * @param[in,out] P      its pose
 * @param[in]     lean   forward from upright (rad)
 * @param[in]     tilt   to the left (rad; negative to the right)
 * @param[in]     twist  the chest turned to the left (rad)
 */
void bend( const SkinModel &m, std::vector<Transform> &P, float lean, float tilt = 0.0f, float twist = 0.0f );

/**
 * @brief Turns the head (at the neck) to look at a point; at most so far.
 * @param[in]     m       the body
 * @param[in,out] P       its pose
 * @param[in]     at      the point (model space)
 * @param[in]     weight  how much of the way 0..1
 */
void look( const SkinModel &m, std::vector<Transform> &P, Vector3 at, float weight = 1.0f );

/**
 * @brief Sets a foot: the ankle on a point, the knee bending to one side, the foot along a direction (ankle to ball).
 * @param[in]     m      the body
 * @param[in,out] P      its pose
 * @param[in]     sfx    "_l" or "_r"
 * @param[in]     ankle  where the ankle goes (model space)
 * @param[in]     knee   which way the knee goes
 * @param[in]     along  the foot's direction
 */
void foot( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 ankle, Vector3 knee,
           Vector3 along );

/**
 * @brief Puts a hand's grip (the middle of the closed hand) on a point; the shoulder comes forward a little when the
 *        arm has to reach far.
 * @param[in]     m      the body
 * @param[in,out] P      its pose
 * @param[in]     sfx    "_l" or "_r"
 * @param[in]     grip   the point (model space)
 * @param[in]     elbow  which way the elbow goes
 */
void grip( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 grip, Vector3 elbow );

/**
 * @param[in] m    the body
 * @param[in] P    its pose
 * @param[in] sfx  "_l" or "_r"
 * @return the middle of that closed hand (model space)
 */
Vector3 handGrip( const SkinModel &m, const std::vector<Transform> &P, const std::string &sfx );

/**
 * @brief The broom lies where it is held: its pad flat (on the ice or above it), its handle from the pad up through a
 *        point.
 * @param[in,out] cu       the figure (m_padAt, m_handleAt, m_padPos are written)
 * @param[in]     pad      the pad's middle (world)
 * @param[in]     through  a point of the handle (world)
 */
void layBroom( CurlerS &cu, Vector3 pad, Vector3 through );

/**
 * @brief Both hands on the handle: the pad on a point, the upper hand on another; the hand on the pad's side holds it
 *        low.
 * @param[in]     m      the body
 * @param[in,out] P      its pose
 * @param[in,out] cu     the figure (its world matrix set; the broom is laid)
 * @param[in]     pad    the pad (world)
 * @param[in]     upper  the upper hand (world)
 */
void sweepGrip( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, Vector3 pad, Vector3 upper );

/**
 * @brief One hand holds the broom at a point, the pad at another.
 * @param[in]     m      the body
 * @param[in,out] P      its pose
 * @param[in,out] cu     the figure (its world matrix set; the broom is laid)
 * @param[in]     sfx    the hand
 * @param[in]     pad    the pad (world)
 * @param[in]     hand   where the hand holds the handle (world)
 * @param[in]     elbow  which way the elbow goes (model space)
 */
void holdBroom( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, const std::string &sfx, Vector3 pad,
                Vector3 hand, Vector3 elbow );

/**
 * @brief The feet follow the body over the ice. A planted foot stays until the body has moved on from it, then it
 *        steps to its place under the body; moving fast to one side, the leading foot glides on its slider and the
 *        other one pushes.
 * @param[in,out] cu      the figure (m_pos, m_yaw, m_vel are read)
 * @param[in]     dt      seconds
 * @param[in]     stance  how wide the feet stand (m)
 */
void walk( CurlerS &cu, float dt, float stance );

/**
 * @brief Puts the legs on the feet that walk() moved; the hips at a height, bouncing a little with the steps.
 * @param[in]     m       the body
 * @param[in,out] P       its pose
 * @param[in]     cu      the figure (its world matrix set)
 * @param[in]     height  the pelvis's height
 * @param[in]     back    the pelvis set back behind the feet (m; sitting into the knees)
 */
void legs( const SkinModel &m, std::vector<Transform> &P, const CurlerS &cu, float height, float back );

/**
 * @brief A fist pump: the fist pulled down hard from beside the head, twice.
 * @param[in]     m    the body
 * @param[in,out] P    its pose
 * @param[in]     sfx  the arm
 * @param[in]     t    seconds into it
 * @return how far it is done (0 before and after)
 */
float fistPump( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, float t );

/**
 * @brief A hand on the head (dismay); the head drops a little.
 * @param[in]     m    the body
 * @param[in,out] P    its pose
 * @param[in]     sfx  the arm
 * @param[in]     w    0..1 how far up
 */
void handOnHead( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, float w );

/**
 * @brief Moves the posture through the motion layer (the feet on the ice but a lifted one, the hands on what they
 *        hold), skins it, places its cap and remembers the top of its head.
 * @param[in]     m   the body
 * @param[in,out] P   its pose (the posture in, the pose shown out)
 * @param[in,out] cu  the figure
 */
void finish( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu );

/**
 * @param[in] cu  a figure
 * @param[in] p   a point of the world
 * @return it in the figure's model space
 */
Vector3 toModel( const CurlerS &cu, Vector3 p );

/**
 * @param[in] cu  a figure
 * @param[in] p   a point of the figure's model space
 * @return it in the world
 */
Vector3 toWorld( const CurlerS &cu, Vector3 p );

}   // namespace curler

}   // namespace coldgold
