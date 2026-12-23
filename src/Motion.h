/**
 * @file Motion.h
 * @brief The motion layer ("die Bewegungsschicht"): what every athlete's body does between the sport's posture and the
 *        skinning, so that it moves like a body and not like a row of poses.
 *
 * A sport sets its posture on the skeleton as it always did (pure functions of its state); then Motion::apply() takes
 * that pose as the target and gives back the pose shown:
 *  - **Weiche Uebergaenge:** every joint follows its target through a critically damped spring on the offset
 *    (inertialisation): a joint that turns no faster than a body can passes straight through (a stride, a sport's own
 *    blend, the player's timed action), a jump of the target (a phase switching hard) is taken up and eased out over
 *    0.12 .. 0.3 s. The legs and the hips are stiff, the spine softer, the arms and the head the loosest.
 *  - **Nachschwingen:** the body's real motion (taken from the frame it is drawn in) acts on it: the upper body leans
 *    into a turn and back against braking and is jolted forward when the braking starts, the arms lag behind like the
 *    pendulums they are, a landing or a bump presses the hips down into the knees and the spine, and all of it settles.
 *  - **Gewicht:** where a sport has steps the hips go over the standing leg, the free side's hip drops a little.
 *  - **Kopf:** the head keeps the gaze level against the shaking of the body, looks into a turn and at what the sport
 *    names (the course, the landing, the camera), within what a neck can do.
 *  - **Kontakt:** at last the planted feet (skis, boards, blades, boots) are put back where the sport put them by the
 *    legs' two-bone IK (a foot the sport moves elsewhere from one frame to the next slides over, it does not jump),
 *    and onto the real surface where the sport gives one (no ski in the air, none in the snow); hands holding
 *    something (a bar, a broom, a stone) go back onto it.
 * Everything is exact in time (closed-form springs, the same at 30, 60 or 90 frames a second), deterministic, and
 * starts afresh on a cut. The things the sport hangs on bones (skis, poles, helmets) follow with carry().
 *
 * The environment variable COLDGOLD_MOTION=0 switches the layer off: apply() then leaves the pose exactly as the
 * sport made it (to compare).
 *
 * @author Rene Weller
 */
#pragma once

#include "Skin.h"

#include <raylib.h>
#include <raymath.h>

#include <string>
#include <vector>

namespace coldgold
{

/** @brief How the layer moves a sport's athletes (fixed per sport). */
struct MotionTuneS
{
    float m_legs = 0.040f;    ///< the springs' half-life for the hips and the legs (s)
    float m_spine = 0.060f;   ///< ... for the spine
    float m_arms = 0.080f;    ///< ... for the shoulders and the arms
    float m_head = 0.070f;    ///< ... for the neck and the head
    float m_pass = 6.0f;      ///< a leg's joint turning slower than this follows the sport at once (rad/s; the arms
                              ///< pass more, the spine and the head less)
    float m_jump = 18.0f;     ///< ... faster than this the change is a jump and is eased in full (rad/s)
    float m_hipPass = 1.2f;   ///< the hips moving slower than this follow at once (m/s)
    float m_hipJump = 4.0f;   ///< ... faster: eased in full (m/s)
    float m_sway = 1.0f;      ///< the upper body leaning with the body's motion (0 not at all)
    float m_swing = 1.0f;     ///< the arms lagging behind it
    float m_give = 1.0f;      ///< landings and bumps pressing the hips down
    float m_weight = 0.0f;    ///< the hips over the standing leg (sports with steps)
    float m_steady = 1.0f;    ///< the head keeping the gaze level
    float m_lead = 1.0f;      ///< the head looking into a turn
};

/**
 * @brief The surface under an athlete: its height at a point of the world.
 * @param[in] context  the sport's data
 * @param[in] x        world x
 * @param[in] z        world z
 * @return the surface's height there (world y)
 */
using MotionGroundF = float ( * )( const void *context, float x, float z );

/** @brief What a sport tells the layer about its athlete this frame. */
struct MotionCueS
{
    Matrix             m_world = MatrixIdentity();   ///< the figure's model space to the world, as it is drawn
    float              m_clock = 0.0f;   ///< the athlete's own seconds (a replay's slow motion slows them): the steps
    float              m_feet[2] = { 1.0f, 1.0f };   ///< left, right: 0 free .. 1 planted where the sport put it
    float              m_hands[2] = {};  ///< left, right: 0 free .. 1 holding where the sport put it
    float              m_snap = 0.0f;    ///< 0..1 this frame's change of the posture passes at once (a timed action; only what no body
                                         ///< can do in a frame is still eased, within a few hundredths of a second)
    float              m_slide = 1.0f;   ///< a planted foot set down elsewhere at once slides over (0: a runner's, who comes
                                         ///< down hard and stands)
    bool               m_cut = false;    ///< a cut, a new run, a replay's start: nothing eased from before
    Vector3            m_lookAt{};       ///< where the eyes go (world) ...
    float              m_look = 0.0f;    ///< ... how much 0..1
    float              m_base = 0.0f;    ///< the surface under the figure in its model space (y; ground below)
    MotionGroundF      m_ground = nullptr;   ///< the real surface (null: the model's plane y = m_base is the surface)
    const void        *m_groundOf = nullptr;   ///< ... its context
    const MotionTuneS *m_tune = nullptr;     ///< the sport's tuning (null: the defaults)
    int                m_detail = 2;     ///< 2 everything, 1 the springs and the contacts only, 0 none (far away)
};

/** @brief The layer for one athlete (its springs remember the last frames: one per figure, never shared). */
class Motion
{
public:
    /** @return the layer is on (COLDGOLD_MOTION is not "0") */
    static bool enabled();

    /**
     * @brief Moves a sport's pose into the shown one.
     * @param[in]     m     the body (its skeleton)
     * @param[in,out] pose  in: the sport's posture (the model's space); out: the pose to skin
     * @param[in]     cue   the frame
     */
    void apply( const SkinModel &m, std::vector<Transform> &pose, const MotionCueS &cue );

    /** @brief The next apply() starts afresh (a cut). */
    void reset() { m_fresh = true; }

    /**
     * @brief Moves a thing the sport hung on a bone of its posture to where the bone is now.
     * @param[in] thing  its matrix in the model's space, as the sport placed it
     * @param[in] bone   the bone it rides on
     * @return its matrix on the shown pose (unchanged if the layer did nothing)
     */
    Matrix carry( const Matrix &thing, int bone ) const;

    /**
     * @brief Moves a thing with a bone without turning it: for what the sport aims itself (a pole held in a fist keeps
     *        the direction the sport gave it while the hand carries it along).
     * @param[in] thing  its matrix in the model's space, as the sport placed it
     * @param[in] bone   the bone it rides on
     * @return its matrix on the shown pose, its origin carried, its turn kept
     */
    Matrix shift( const Matrix &thing, int bone ) const;

    /**
     * @brief carry() for a point.
     * @param[in] p     a point in the model's space, as the sport placed it
     * @param[in] bone  the bone it rides on
     * @return where it is on the shown pose
     */
    Vector3 carry( Vector3 p, int bone ) const;

    /** @return the last apply() changed the pose (carry() has something to do) */
    bool active() const { return m_active; }

    /** @brief The named bones the layer works with (found once per body). */
    struct RigS
    {
        const void      *m_model = nullptr;      ///< the body it was found on
        int              m_root = -1;            ///< root
        int              m_pelvis = -1;          ///< pelvis
        int              m_spine[3] = { -1, -1, -1 };   ///< spine_01 .. 03
        int              m_neck = -1;            ///< neck_01
        int              m_head = -1;            ///< Head
        int              m_clavicle[2] = { -1, -1 };    ///< left, right
        int              m_upper[2] = { -1, -1 };       ///< upper arms
        int              m_lower[2] = { -1, -1 };       ///< forearms
        int              m_hand[2] = { -1, -1 };        ///< hands
        int              m_thigh[2] = { -1, -1 };       ///< thighs
        int              m_calf[2] = { -1, -1 };        ///< shins
        int              m_foot[2] = { -1, -1 };        ///< feet
        std::vector<int> m_parent;               ///< per bone
        std::vector<int> m_order;                ///< the bones, every parent before its children
        std::vector<int> m_group;                ///< per bone: 0 not sprung, 1 legs, 2 spine, 3 arms, 4 head
        std::vector<std::vector<int>> m_below;   ///< per bone: it and every bone hanging on it
        Quaternion       m_headBind{ 0.0f, 0.0f, 0.0f, 1.0f };    ///< the head's turn in the rest pose
        Quaternion       m_chestBind{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< spine_03's
        bool             m_ok = false;           ///< the bones were found
    };

    /**
     * @brief Finds the bones of a skeleton by their names (Quaternius' rig: pelvis, spine_01, thigh_l, Head ...).
     * @param[in] names    per bone
     * @param[in] parents  per bone (-1 the root)
     * @param[in] bind     the rest pose, per bone (the model's space)
     * @return the rig (m_ok false if a bone the layer needs is missing)
     */
    static RigS rigOf( const std::vector<std::string> &names, const std::vector<int> &parents,
                       const std::vector<Transform> &bind );

    /**
     * @brief apply() on a skeleton given by its rig (the checks use one without a model).
     * @param[in]     rig   the rig (kept until another is given)
     * @param[in,out] pose  in: the posture; out: the pose to skin
     * @param[in]     cue   the frame
     */
    void apply( const RigS &rig, std::vector<Transform> &pose, const MotionCueS &cue );

private:
    /**
     * @brief The layer's work on the rig in m_rig.
     * @param[in,out] pose  in: the posture; out: the pose to skin
     * @param[in]     cue   the frame
     */
    void run( std::vector<Transform> &pose, const MotionCueS &cue );

    /**
     * @brief run() without measuring its cost.
     * @param[in,out] pose  in: the posture; out: the pose to skin
     * @param[in]     cue   the frame
     */
    void work( std::vector<Transform> &pose, const MotionCueS &cue );

    /**
     * @brief Turns a bone and all on it about a point (as SkinModel::turn).
     * @param[in,out] pose   the pose
     * @param[in]     bone   the bone
     * @param[in]     q      the turn (the model's space)
     * @param[in]     pivot  about this point
     */
    void turn( std::vector<Transform> &pose, int bone, Quaternion q, Vector3 pivot ) const;

    /**
     * @brief Bends a limb so that its end reaches a point, the joint staying on its side (as SkinModel::reach).
     * @param[in,out] pose    the pose
     * @param[in]     upper   the upper bone
     * @param[in]     lower   the lower bone
     * @param[in]     end     its end
     * @param[in]     target  where the end goes
     */
    void reach( std::vector<Transform> &pose, int upper, int lower, int end, Vector3 target ) const;

    /**
     * @brief Puts a hand back onto what it holds, the elbow going round to its new side no faster than an arm turns.
     * @param[in,out] pose    the skeleton
     * @param[in]     s       which hand (0 left, 1 right)
     * @param[in]     target  where it goes
     */
    void reachHand( std::vector<Transform> &pose, int s, Vector3 target ) const;

    /**
     * @brief The way from the line shoulder to hand to the elbow.
     * @param[in] pose  the skeleton
     * @param[in] s     which arm
     * @return the direction (unit; none: a straight arm)
     */
    Vector3 elbowSide( const std::vector<Transform> &pose, int s ) const;

    /**
     * @brief How far a limb's joint stands off the line from its root to its end in the sport's posture.
     * @param[in] upper  the upper bone
     * @param[in] lower  the lower bone
     * @param[in] end    its end
     * @return from the line to the joint (m, the model's space)
     */
    Vector3 bendOf( int upper, int lower, int end ) const;

    /**
     * @brief Starts afresh from a target.
     * @param[in] pose  the sport's posture
     * @param[in] cue   the frame
     */
    void start( const std::vector<Transform> &pose, const MotionCueS &cue );

    /**
     * @brief The head: looks where the sport asks and into the turn, keeps the gaze steady in the world.
     * @param[in,out] pose  the shown pose
     * @param[in]     cue   the frame
     * @param[in]     tune  the sport's tuning
     * @param[in]     dt    seconds
     */
    void head( std::vector<Transform> &pose, const MotionCueS &cue, const MotionTuneS &tune, float dt );

    /**
     * @brief Puts planted feet and holding hands back where the sport put them (and the feet onto the surface).
     * @param[in,out] pose  the shown pose
     * @param[in]     cue   the frame
     */
    void contact( std::vector<Transform> &pose, const MotionCueS &cue );

    RigS                    m_rig;                ///< the bones
    bool                    m_fresh = true;       ///< the next apply() starts afresh
    bool                    m_started = false;    ///< this apply() started afresh
    bool                    m_active = false;     ///< the last apply() changed the pose
    bool                    m_velKnown = false;   ///< the body's velocity has been measured since the start
    float                   m_clock = 0.0f;       ///< the last frame's clock
    std::vector<Transform>  m_target;             ///< this frame's posture (the sport's)
    std::vector<Transform>  m_shown;              ///< this frame's shown pose
    std::vector<Quaternion> m_prevLocal;          ///< the last posture's joints (each in its parent's frame)
    std::vector<Vector3>    m_off;                ///< per joint: the offset still being eased out (rotation vector)
    std::vector<Vector3>    m_offVel;             ///< ... its rate (rad/s)
    std::vector<Quaternion> m_local;              ///< scratch: this posture's joints
    Vector3                 m_hipPrev{};          ///< the last posture's hips (model space)
    Vector3                 m_hipOff{};           ///< ... the offset being eased out (m)
    Vector3                 m_hipVel{};           ///< ... its rate (m/s)
    Vector3                 m_posPrev{};          ///< the frame's origin last frame (world)
    Quaternion              m_rotPrev{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< ... its turn
    Vector3                 m_vel{};              ///< the body's velocity, smoothed (world, m/s)
    Vector3                 m_acc{};              ///< its acceleration, quick (world, m/s^2)
    Vector3                 m_accSlow{};          ///< ... slow (the lean follows it)
    float                   m_yawRate = 0.0f;     ///< the frame turning about its up (rad/s, smoothed)
    float                   m_spin = 0.0f;        ///< how fast the frame turns at all (rad/s, smoothed)
    Vector2                 m_sway{};             ///< the upper body tipped to the left (x) and forward (y) (rad)
    Vector2                 m_swayVel{};          ///< ... its rate
    Vector2                 m_swing{};            ///< the arms swung to the left (x) and forward (y) (rad)
    Vector2                 m_swingVel{};         ///< ... its rate
    float                   m_give = 0.0f;        ///< the hips pressed down (m)
    float                   m_giveVel = 0.0f;     ///< ... its rate
    float                   m_shift = 0.0f;       ///< the weight over the left (1) or the right (-1) leg
    float                   m_shiftVel = 0.0f;    ///< ... its rate
    float                   m_lead = 0.0f;        ///< the head turned into the turn (rad)
    float                   m_leadVel = 0.0f;     ///< ... its rate
    Vector3                 m_steadyOff{};        ///< the head's world turn still lagging behind (rotation vector)
    Vector3                 m_steadyVel{};        ///< ... its rate
    Quaternion              m_headPrev{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< the head's world turn last frame (unsteadied)
    Vector3                 m_look{ 0.0f, 0.0f, 1.0f };   ///< where the eyes look now (model space, unit)
    Vector3                 m_lookVel{};          ///< ... its rate
    float                   m_lookW = 0.0f;       ///< how much the head looks there (eased)
    float                   m_feet[2] = { 1.0f, 1.0f };   ///< the feet's contact (eased)
    Vector3                 m_footPrev[2] = {};   ///< the last posture's feet (model space)
    Vector3                 m_footRaw[2] = {};    ///< ... how fast they moved there (m/s)
    Vector3                 m_footRate[2] = {};   ///< ... without their jumps
    Vector3                 m_footOff[2] = {};    ///< ... the jumps still being eased out (m)
    Vector3                 m_footVel[2] = {};    ///< ... their rate (m/s)
    Quaternion              m_soleQ[2] = { { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } };   ///< ... their turn
    Vector3                 m_soleOff[2] = {};    ///< ... its jumps still being eased out (rotation vector)
    Vector3                 m_soleVel[2] = {};    ///< ... their rate (rad/s)
    float                   m_hands[2] = {};      ///< the hands' grips (eased)
    Vector3                 m_elbowSide[2] = {};  ///< the shown elbows' sides last frame (elbowSide())
    float                   m_step = 0.0f;        ///< this frame's time (s)
};

}   // namespace coldgold
