/**
 * @file Tumble.h
 * @brief A real fall ("ein echter Sturz"), shared by every sport: the body thrown with the run's momentum, tumbling,
 *        rolling and sliding on the snow or the ice with simple physics until it comes to rest, lying still a moment,
 *        then rolling onto its back, sitting up, drawing the legs under it and standing up, and a gesture that all is
 *        well (a wave, the hand on the helmet, the snow brushed off). No injury drama.
 *
 * The body is a rigid body for the physics (its mass and its spread of points: head, shoulders, hips, knees, boots,
 * hands; the skis' tips and tails with their edges that grip across and glide along, which throws a body that catches
 * one over), on the surface the sport gives (a height at a point; a wall such as the safety net or the padding can
 * hold it). Its limbs are posed on top (BodyPlan.h) from what it does: flung out while it tumbles, spread to brake
 * while it slides on its back or its front, slack when it lies still. A ski can come off at a hard blow and slides on
 * by itself. The getting up is posed: the body's frame turns onto the back about its hips, rises into the seat, and the
 * legs, planted on the real surface, carry it up.
 *
 * Everything is a function of the seconds since the fall (the physics is stepped ahead as it is asked for and kept),
 * so a replay shows the same fall at any speed. The sport's "ground space" is any space with y up in which it can give
 * the surface's height: its world (most) or its course's own coordinates (x across, z along), mapped to the world by
 * the sport itself.
 *
 * A sport hooks it in with a few lines: start() when its athlete falls; in its posing, pose() over its own pose, the
 * things on the body moved with carry(), the figure drawn with frame() (mapped to the world), the motion layer told
 * with cue(); stop() at the next run.
 *
 * To look at falls: COLDGOLD_FALL=seconds throws the athlete down after so many seconds of a run (the ski jump, the
 * aerials and big air at every landing); COLDGOLD_FALL_LOG=1 prints the body's physics as it steps.
 *
 * @author Rene Weller
 */
#pragma once

#include "BodyPlan.h"
#include "Motion.h"
#include "MathUtil.h"
#include "Skin.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief What the athlete wears on the feet. */
enum class TumbleGearE
{
    SKIS,     ///< two skis: the edges catch across, they glide along; one may come off
    BOARD,    ///< a snowboard across under both feet
    SKATES,   ///< blades (the ice: a long slide)
    NONE      ///< boots, a sled left behind
};

/** @brief How the fall began (the first spin of the body). */
enum class TumbleCauseE
{
    EDGE,     ///< an edge caught: over the side and forward
    BACK,     ///< a landing in the back seat: thrown onto the back
    SIDE,     ///< the feet gone sideways (a slip on the ice, a touch): onto the hip
    FORWARD   ///< over the tips: head first
};

/** @brief Where a fall is. */
enum class TumblePhaseE
{
    NONE,      ///< no fall
    TUMBLE,    ///< thrown, tumbling, sliding
    STILL,     ///< lying still
    ROLL,      ///< rolling onto the back
    SIT,       ///< sitting up
    RISE,      ///< standing up
    GESTURE,   ///< showing that all is well
    STAND      ///< standing
};

/**
 * @brief A wall the body cannot pass (the safety net, the padding).
 * @param[in] context  the sport's data
 * @param[in] p        a point (ground space)
 * @return how far it has to go back to be inside (zero: inside)
 */
using TumbleWallF = Vector3 ( * )( const void *context, Vector3 p );

/** @brief The moment of the fall. */
struct TumbleStartS
{
    Matrix       m_frame = MatrixIdentity();     ///< the figure's frame then (its model space to ground space)
    Vector3      m_vel{};                        ///< the body's velocity (ground space, m/s)
    float        m_side = 1.0f;                  ///< thrown to its left (+1) or right (-1)
    TumbleCauseE m_cause = TumbleCauseE::EDGE;   ///< how it began
    TumbleGearE  m_gear = TumbleGearE::SKIS;     ///< on the feet
    float        m_grip = 1.0f;                  ///< the surface's grip: 1 snow, 0.35 ice
    unsigned     m_seed = 1u;                    ///< the fall's own randomness (a ski lost, which gesture)
    bool         m_quick = false;                ///< up at once and on (a race goes on): a short rest, no gesture
    bool         m_keepSkis = false;             ///< the skis stay on whatever happens
    Vector3      m_face{};                       ///< which way to stand up (ground space; zero: across the slope)
    float        m_spin = 1.0f;                  ///< how hard it is thrown about (0.5 a soft fall .. 1.5 a wild one)
    float        m_upBy = 0.0f;                  ///< standing again by then at the latest (s; 0: whenever; a race that
                                                 ///< goes on: the body is brought to rest early enough)
};

/** @brief A fall, for one athlete (it keeps its physics: one per athlete, never shared). */
class Tumble
{
public:
    /**
     * @brief Starts a fall.
     * @param[in] s        the moment
     * @param[in] ground   the surface's height (ground space)
     * @param[in] context  ... its data (kept: it must live as long as the fall is shown)
     * @param[in] wall     a wall that holds the body (null: none)
     */
    void start( const TumbleStartS &s, MotionGroundF ground, const void *context, TumbleWallF wall = nullptr );

    /** @brief Ends the fall (the next run). */
    void stop();

    /** @return a fall is being shown */
    bool on() const { return m_on; }

    /**
     * @brief The moment to show (the physics is stepped on to it if it is not yet there).
     * @param[in] t  seconds since the fall (a replay gives its own)
     */
    void at( float t );

    /** @return the moment shown */
    float time() const { return m_t; }

    /** @return where the fall is now */
    TumblePhaseE phase() const;

    /** @return when the athlete stands again (s since the fall; before the body has come to rest: an estimate) */
    float upAt() const;

    /** @return when it is all over, the gesture too (s since the fall) */
    float doneAt() const;

    /** @return the athlete stands again */
    bool up() const { return m_t >= upAt(); }

    /** @return the figure's frame now: its model space to ground space */
    Matrix frame() const { return m_frame; }

    /**
     * @brief The figure's frame moved so that the point under the body is where the sport has its athlete (a sport
     *        that slides its athlete on by itself: the fall's turns and bounces on its path).
     * @param[in] spot  where the sport's athlete is (ground space, on the surface)
     * @return the frame there
     */
    Matrix frameAt( Vector3 spot ) const
    {
        Matrix m = m_frame;
        m.m12 += spot.x - m_spot.x, m.m13 += spot.y - m_spot.y, m.m14 += spot.z - m_spot.z;
        return m;
    }

    /** @return the body's middle now (ground space) */
    Vector3 centre() const { return m_centre; }

    /** @return the point on the surface under the body now (ground space; where the sport's athlete is) */
    Vector3 spot() const { return m_spot; }

    /** @return the body's velocity now (ground space, m/s) */
    Vector3 velocity() const { return m_velocity; }

    /** @return 0..1 how hard the snow is thrown up now (sliding, a blow) */
    float spray() const { return m_spray; }

    /**
     * @brief Poses the body for the moment set by at(), over the sport's pose.
     * @param[in]     m  the body
     * @param[in,out] P  in: the sport's pose (its fingers round the grips stay); out: the fall's
     */
    void pose( const SkinModel &m, std::vector<Transform> &P );

    /**
     * @brief Moves a thing the sport hung on a bone of its pose to that bone in the fall's.
     * @param[in] thing  its matrix (the figure's frame) on the sport's pose
     * @param[in] bone   the bone
     * @return its matrix on the fall's pose
     */
    Matrix carry( const Matrix &thing, int bone ) const;

    /**
     * @brief carry() for a point.
     * @param[in] p     a point on the sport's pose
     * @param[in] bone  the bone
     * @return where it is on the fall's pose
     */
    Vector3 carry( Vector3 p, int bone ) const;

    /**
     * @brief A ski: on the boot, or lost and lying on its own.
     * @param[in] s       0 left, 1 right
     * @param[in] onBoot  its matrix on the boot (the figure's frame, the binding at the origin, the tip at +z)
     * @return where to draw it (the figure's frame)
     */
    Matrix ski( int s, const Matrix &onBoot ) const;

    /**
     * @param[in] s  0 left, 1 right
     * @return the ski has come off (now)
     */
    bool skiOff( int s ) const;

    /**
     * @brief A snowboard under the boots (TumbleGearE::BOARD): its frame in the figure's (x along it towards the
     *        figure's left, y its top, z the toe edge; the middle of its base at the origin).
     * @param[in] goofy  the nose on the figure's right (the frame turned round about its top)
     * @return the board's frame
     */
    Matrix board( bool goofy ) const { return goofy ? MatrixMultiply( MatrixRotateY( Pi ), m_board ) : m_board; }

    /**
     * @brief Tells the motion layer about the fall: its frame (mapped to the world), the feet free while the body is
     *        down and planted when it stands, no swing of the body (the fall's own) until it is up.
     * @param[in,out] cue    the sport's cue (its clock and its ground stay)
     * @param[in]     world  the fall's frame in the world (frame() as the sport maps it)
     */
    void cue( MotionCueS &cue, const Matrix &world ) const;

    /**
     * @brief The figure's frame in the world for a sport whose ground space is its world (with a lift off the surface
     *        where a limb would go into it).
     * @return frame() as it is
     */
    Matrix world() const { return m_frame; }

    /** @brief One step of the body's physics: its state. */
    struct StateS
    {
        Vector3    m_pos{};                           ///< the middle of the mass (ground space)
        Vector3    m_vel{};                           ///< its velocity (m/s)
        Quaternion m_rot{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< the body's turn (model axes to ground space)
        Vector3    m_spin{};                          ///< its angular velocity (rad/s, ground space)
    };

    /** @brief A moment of the physics kept for showing (sixty a second). */
    struct SampleS
    {
        Vector3    m_pos{};                           ///< the middle of the mass
        Quaternion m_rot{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< the turn
        Vector3    m_vel{};                           ///< the velocity
        float      m_spin = 0.0f;                     ///< how fast it turns (rad/s, smoothed)
        float      m_ground = 0.0f;                   ///< 0..1 touching the surface (smoothed)
        float      m_blow = 0.0f;                     ///< 0..1 a hard blow just now
        Vector3    m_ski[2]{};                        ///< a lost ski's middle
        Quaternion m_skiRot[2]{ { 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } };   ///< ... its turn
    };

private:
    /** @brief Steps the physics on until the samples reach a moment (or the body is at rest). */
    void simulate( float until );

    /**
     * @brief One step of the body.
     * @param[in] dt  seconds
     * @return the body touched the surface
     */
    bool stepBody( float dt );

    /**
     * @brief One step of a lost ski.
     * @param[in] s   0 left, 1 right
     * @param[in] dt  seconds
     */
    void stepSki( int s, float dt );

    /**
     * @param[in] x  ground space x
     * @param[in] z  ground space z
     * @return the surface's height there
     */
    float height( float x, float z ) const;

    /**
     * @param[in] x  ground space x
     * @param[in] z  ground space z
     * @return the surface's normal there
     */
    Vector3 normal( float x, float z ) const;

    /**
     * @brief The physics' moment at a time, between the samples.
     * @param[in] t  seconds since the fall (clamped to what is simulated)
     * @return it
     */
    SampleS sample( float t ) const;

    /** @brief Settles the getting up once the body has come to rest: which way it rolls, sits, faces. */
    void plan();

    /** @brief The posture and the frame for the moment (m_t): fills m_frame, m_plan, m_centre, m_spot. */
    void place();

    /**
     * @brief place() while the body is thrown about and slides.
     * @param[in] s     the physics' moment
     * @param[in] back  0 on the front .. 1 on the back
     */
    void placeDown( const SampleS &s, float back );

    /**
     * @brief place() while it lies still and rolls onto its back.
     * @param[in] front  it came to rest on its front
     */
    void placeLying( bool front );

    /** @brief place() while it sits up. */
    void placeSitting();

    /** @brief place() while it stands up, gestures and stands. */
    void placeUp();

    /** @brief For a snowboard: the board where the posture has the feet, both boots in its bindings. */
    void boardFeet();

    MotionGroundF        m_ground = nullptr;                ///< the surface
    const void          *m_groundOf = nullptr;              ///< ... its data
    TumbleWallF          m_wall = nullptr;                  ///< a wall
    TumbleStartS         m_start;                           ///< the moment of the fall
    bool                 m_on = false;                      ///< a fall is shown
    float                m_t = 0.0f;                        ///< the moment shown (s)
    float                m_simT = 0.0f;                     ///< the physics' time (s)
    StateS               m_body;                            ///< the body now (the physics')
    StateS               m_skiBody[2];                      ///< the lost skis
    bool                 m_skiWill[2] = {};                 ///< a ski comes off at the first hard blow
    bool                 m_skiLost[2] = {};                 ///< a ski has come off ...
    float                m_skiLostAt[2] = { 1e9f, 1e9f };   ///< ... when (s)
    float                m_skiStill[2] = {};                ///< ... seconds it has lain still
    Vector3              m_skiHold[2]{};                 ///< ... its binding in the model's space then (to blend from)
    Vector3              m_com{ 0.0f, 0.98f, -0.03f };   ///< the middle of the mass in the model's space
    Vector3              m_comStart{};                   ///< ... in the sport's posture at the fall
    std::vector<SampleS> m_samples;                      ///< the physics, sixty a second
    float                m_spinSmooth = 0.0f;            ///< the spin, smoothed while stepping
    float                m_groundSmooth = 1.0f;          ///< the contact, smoothed while stepping
    float                m_blow = 0.0f;                  ///< the last hard blow, fading
    float                m_still = 0.0f;                 ///< seconds the body has been nearly still
    float                m_restAt = -1.0f;               ///< the body came to rest (s; below 0 not yet)
    float                m_maxTumble = 6.5f;             ///< ... by then at the latest (s)
    unsigned             m_rng = 1u;                     ///< the fall's random numbers
    // The getting up, settled at rest.
    float      m_rollAngle = 0.0f;                    ///< the roll onto the back about the body's long axis (rad)
    Quaternion m_restRot{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< the body's turn at rest
    Quaternion m_rolled{ 0.0f, 0.0f, 0.0f, 1.0f };    ///< ... after rolling onto the back
    Vector3    m_restPos{};                           ///< its middle at rest
    float      m_lieYaw = 0.0f;                       ///< the way the feet point lying on the back (ground space yaw)
    float      m_standYaw = 0.0f;                     ///< the way it stands up
    Vector3    m_seat{};                              ///< where the pelvis sits (ground space)
    Vector3    m_feetAt{};                            ///< where the feet stand (ground space, on the surface)
    int        m_gesture = 0;                         ///< 0 a wave, 1 the hand on the helmet, 2 the snow brushed off
    float      m_tRoll = 0.0f;                        ///< the phases' starts (s since the fall)
    float      m_tSit = 0.0f;                         ///< ...
    float      m_tRise = 0.0f;                        ///< ...
    float      m_tGesture = 0.0f;                     ///< ...
    float      m_tStand = 0.0f;                       ///< ...
    // The moment shown.
    Matrix                 m_frame = MatrixIdentity();   ///< the figure's frame
    BodyPlanS              m_plan;                       ///< its posture
    float                  m_lift = 0.0f;                ///< the frame raised where a limb went into the surface (m)
    Vector3                m_centre{};                   ///< the body's middle
    Vector3                m_spot{};                     ///< the surface under it
    Vector3                m_velocity{};                 ///< its velocity
    float                  m_spray = 0.0f;               ///< the snow thrown up
    float                  m_feetDown = 0.0f;            ///< the feet planted (0..1)
    float                  m_upright = 0.0f;   ///< 0 the body down .. 1 standing (the motion layer's swing comes back)
    Matrix                 m_board = MatrixIdentity();   ///< a snowboard's frame under the boots
    std::vector<Transform> m_from;                       ///< the sport's pose of this frame (carry() moves from it)
    std::vector<Transform> m_to;                         ///< the fall's pose
    std::vector<Transform> m_first;   ///< the sport's pose at the fall (the first moments blend from it)
};

/**
 * @brief For looking at falls without waiting for one: the seconds into a run after which the sports throw their
 *        athlete down (COLDGOLD_FALL=seconds; below 0: never, the game as it is).
 * @return the seconds, or -1
 */
float tumbleForcedAt();

}   // namespace coldgold
