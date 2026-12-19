/**
 * @file Biathlete.h
 * @brief The biathlete's figure: skating by the terrain, the effort in the body, the range and the finish.
 *
 * Every frame the race tells the figure what the athlete does (BiathleteInS); the figure poses the skeleton by hand
 * from it. A rig (the hips, the spine, the head and the ends of the arms and legs) is filled by the activity, blended
 * between activities and laid onto the bones by turns and two-bone IK:
 *  - skating by the terrain: V2 on the flat (a double pole push with every leg push), V1 uphill (the poles together
 *    with the strong ski only, the strong side's pole steep and close, the other one further back), short quick
 *    steps with a wide V on the steep, double poling with the skis parallel where it runs fast and a little downhill,
 *    the tuck downhill with the skis parallel, steps into the bends; the hips over
 *    the gliding ski, the upper body forward, the pushing leg extended out to the side and back, the arms high to
 *    the plant and through behind;
 *  - the effort: the chest and the shoulders lift with every breath (quicker and deeper with the pulse), the head
 *    nods with the push, the motion shorter and heavier when the athlete is spent;
 *  - the range: gliding onto the mat, the poles down, the left hand opening the harness while the right one takes
 *    the rifle off over the shoulder, lying down onto the left forearm (the right hand pulls the sling's cuff up the
 *    left arm) or turning side on to stand (the left elbow on the hip, the trunk leaning back), the rifle at the
 *    cheek rising and falling with the breath until it is held, a kick per shot through the shoulder, the bolt
 *    worked, up again, the rifle on the back, the arm into the harness, the poles taken up;
 *  - the finish: the lunge with one boot thrown forward at the line, then down on the knees and onto the back.
 * The skis hang on the boots, the poles from the fists (planted they stay where they went into the snow while the
 * athlete passes them), the rifle on the back, in the hands or at the cheek.
 *
 * @author Rene Weller
 */
#pragma once

#include "Cheer.h"
#include "Figure.h"
#include "Motion.h"
#include "Tumble.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief What the athlete does. */
enum class BiathleteActE
{
    START,      ///< at the start line, ready
    SKATE,      ///< on the skis (the lap, the penalty loop, to and from the range)
    ARRIVE,     ///< off the track onto the mat: skating in, gliding, stopping
    PRONE,      ///< at the mat, lying
    STANDING,   ///< at the mat, standing
    FINISH      ///< over the line
};

/** @brief What the race tells the figure every frame. */
struct BiathleteInS
{
    BiathleteActE m_act = BiathleteActE::START;   ///< what he does
    float         m_actTime = 0.0f;               ///< seconds he has done it
    Vector3       m_pos{};                        ///< his feet (world)
    float         m_yaw = 0.0f;                   ///< his heading
    int           m_body = 0;                     ///< 0 male, 1 female

    // On the skis.
    float m_v = 0.0f;             ///< speed (m/s)
    float m_grade = 0.0f;         ///< the slope under him (rise over run)
    float m_gradeAhead = 0.0f;    ///< ... a few metres ahead (the technique changes before the climb)
    float m_curve = 0.0f;         ///< how the track turns (rad per metre, + to the left)
    float m_sinceStroke = 1.0f;   ///< seconds since the last push-off
    float m_beat = 0.7f;          ///< seconds one push-off takes now
    int   m_side = 0;             ///< the ski the weight went onto last: -1 left, +1 right (0 none yet)
    int   m_strokes = 0;          ///< push-offs so far (a new one starts the next stride)
    bool  m_tuck = false;         ///< the downhill tuck
    float m_toStop = 99.0f;       ///< arriving: metres to the mat
    float m_toLine = 99.0f;       ///< the last lap: metres to the finish line

    // The body.
    float m_pulse = 80.0f;   ///< heart rate (bpm)
    float m_tired = 0.0f;    ///< how spent he is (0 fresh .. 1 gone sour)

    // After the line.
    int   m_feel = -1;        ///< the feelings after the race: what it was worth (CheerResultE; -1 none)
    float m_feelT = -1.0f;    ///< ... seconds since they began (below 0: not yet)
    float m_feelLen = 0.0f;   ///< ... how long they last, then they fade (0: held); the finish's glide waits for them

    // At the range.
    float   m_ready = 2.6f;        ///< seconds from the mat to the rifle at the cheek
    float   m_upAt = -1.0f;        ///< the act's time when he gets up again (-1 not yet)
    float   m_upTime = 1.6f;       ///< seconds getting up takes
    int     m_shots = 0;           ///< shots fired at this stage
    float   m_sinceShot = -1.0f;   ///< seconds since the last shot (-1 none yet)
    Vector2 m_sway{};              ///< the crosshair's sway (mm on the plate)
    bool    m_holding = false;     ///< the breath held for the shot (the chest still)

    // A fall (a downhill bend too fast in the tuck): Tumble.h on the figure, up again and on.
    float         m_fallT = -1.0f;      ///< seconds since it began (below 0: none)
    float         m_fallUpBy = 3.0f;    ///< standing again by then (s)
    Vector3       m_fallVel{};          ///< the body's velocity at the fall (world)
    float         m_fallSide = 1.0f;    ///< thrown to his left (+1) or right (-1): out of the bend
    MotionGroundF m_ground = nullptr;   ///< the snow's height (world; null: no fall shown)
    const void   *m_groundOf = nullptr;   ///< ... its data
};

/** @brief The biathlete's figure. */
class Biathlete
{
public:
    /**
     * @brief The rifle (along +z from the butt plate, the sights on top), its reference points match the hands.
     * @return the mesh
     */
    static Mesh buildRifle();

    /**
     * @brief A skating pole (along -y from the middle of the fist: the grip above, the basket and the tip below).
     * @return the mesh
     */
    static Mesh buildPole();

    /**
     * @brief A strap (along +y from 0 to 1, 3 cm wide): the sling and the harness, stretched between two points.
     * @return the mesh
     */
    static Mesh buildStrap();

    /** @brief The next frame starts the pose afresh, without blending from the last one (a new race, a new stage). */
    void snap()
    {
        m_snap = true;
        m_motion.reset();
    }

    /**
     * @brief Poses the figure.
     * @param[in] figure  the bodies
     * @param[in] in      what the athlete does
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, const BiathleteInS &in, float dt );

    std::vector<Matrix> m_bones;                      ///< skin matrices
    Matrix              m_world = MatrixIdentity();   ///< the body's space to the world
    Matrix              m_ski[2] = {};                ///< the skis (left, right) in the body's space
    Matrix              m_pole[2] = {};               ///< the poles (left, right) in the body's space
    Matrix              m_rifle = MatrixIdentity();   ///< the rifle in the body's space
    Matrix              m_hat = MatrixIdentity();     ///< the hat's middle in the body's space
    Tumble              m_fall;                       ///< a real fall (BiathleteInS::m_fallT shows it)
    Matrix              m_straps[6] = {};             ///< the sling and the harness straps in the body's space
    int                 m_strapCount = 0;             ///< how many of them show
    float               m_muzzle = -1.0f;             ///< seconds since the muzzle flashed (-1 none)
    float               m_hips = 0.9f;                ///< the hips' height now (the close camera looks there)

private:
    /** @brief A hand's target. */
    struct HandS
    {
        Vector3 m_at{};                          ///< the fist's middle (the body's space)
        Vector3 m_elbow{ 0.0f, -0.3f, -1.0f };   ///< which way the elbow points
        Vector3 m_fingers{};                     ///< where the fingers point (zero: along the forearm)
        Vector3 m_thumb{};                       ///< where the thumb side of the fist points (the pole's way up)
        float   m_grip = 0.6f;                   ///< the fist closed 0 .. 1
        int     m_rifle = -1;                    ///< at a point of the rifle (RifleE), -1 none
        int     m_rifleB = -1;                   ///< ... on the way to another point (-1 none)
        float   m_toB = 0.0f;                    ///< ... how far (0 .. 1)
        float   m_hold = 0.0f;                   ///< how much at the rifle (0 .. 1, blended from m_at)
        float   m_cuff = 0.0f;                   ///< the right hand at the sling's cuff on the left upper arm (0 .. 1)
    };

    /** @brief A leg's target. */
    struct FootS
    {
        Vector3    m_at{};                            ///< the ankle (the body's space)
        Vector3    m_knee{ 0.0f, 0.0f, 1.0f };        ///< which way the knee points
        Quaternion m_ski{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< the ski's turn (the boot flat on it, +z its tip)
        float      m_heel = 0.0f;                     ///< the heel lifted off the ski (rad, about the toe)
        Vector3    m_toes{};                          ///< the ankle-to-ball line (zero: flat on the ski)
    };

    /** @brief The rig: everything a pose is made of; activities fill it, blends mix it. */
    struct RigS
    {
        Vector3    m_pelvis{ 0.0f, 0.95f, -0.04f };        ///< where the pelvis bone goes
        float      m_yaw = 0.0f;                           ///< the hips turned (+ to the left)
        float      m_pitch = 0.0f;                         ///< ... tipped forward
        float      m_roll = 0.0f;                          ///< ... tilted (+ the right hip up)
        float      m_bend = 0.0f;                          ///< the spine bent forward over the hips
        float      m_side = 0.0f;                          ///< ... sideways (+ to the left)
        float      m_twist = 0.0f;                         ///< ... turned (+ the shoulders to the left)
        float      m_breath = 0.0f;                        ///< the chest lifted (0 .. 1)
        float      m_shrug = 0.0f;                         ///< the shoulders drawn up (rad)
        float      m_neck = 0.0f;                          ///< the head bowed (+ down, rad)
        float      m_headYaw = 0.0f;                       ///< ... turned (+ to the left)
        float      m_headRoll = 0.0f;                      ///< ... tilted (+ the right ear down)
        FootS      m_foot[2];                              ///< left, right
        HandS      m_hand[2];                              ///< left, right
        float      m_rifleBack = 1.0f;                     ///< the rifle on the back (1) or held (0)
        float      m_rifleAim = 0.0f;                      ///< held: at the cheek (1) or as m_rifleAt says (0)
        Vector3    m_rifleAt{};                            ///< held: the butt plate (the body's space)
        Quaternion m_rifleRot{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< ... its turn
        float      m_kick = 0.0f;                          ///< the shot's recoil now (0 .. 1)
        Vector2    m_sway{};                               ///< the aim's sway (rad: yaw, pitch)
        float      m_sling = 0.0f;                         ///< the sling on the arm (0 .. 1)
        float      m_poles = 1.0f;                         ///< the poles in the hands (1) or lying on the snow (0)
        Vector3    m_poleLie[2] = { { 0.75f, 0.015f, 0.6f }, { 0.87f, 0.015f, 0.6f } };   ///< ... where (the grips)
    };

    /** @brief A pole in the stride: planted in the snow, or swinging. */
    struct PoleS
    {
        bool    m_planted = false;   ///< the tip is in the snow
        Vector3 m_tip{};             ///< where it went in (the body's space: moves back as the athlete skis on)
        Vector3 m_plant{};           ///< the fist at the plant
        float   m_k = 0.0f;          ///< how far along the push the fist is (0 .. 1)
        float   m_swing = 1.0f;      ///< after letting go: how far forward again (0 .. 1)
        float   m_free = 0.0f;       ///< seconds since let go
        Vector3 m_fist{};            ///< the fist now
        Vector3 m_dir{ 0.0f, -1.0f, 0.0f };   ///< the pole's way down from the fist now
        Vector3 m_from{};                     ///< the fist when let go
        Vector3 m_fromDir{};                  ///< the pole then
    };

    /** @brief What is measured on a body once. */
    struct BodyS
    {
        bool                   m_ready = false;                                            ///< measured
        int                    m_pelvis = -1, m_spine[3] = {}, m_neck = -1, m_head = -1;   ///< the trunk's bones
        int                    m_clavicle[2] = {}, m_upper[2] = {}, m_lower[2] = {}, m_hand[2] = {};   ///< the arms'
        int                    m_thigh[2] = {}, m_calf[2] = {}, m_foot[2] = {}, m_ball[2] = {};        ///< the legs'
        int                    m_finger[2][4][3] = {};   ///< index, middle, ring, pinky: three joints each
        int                    m_thumb[2][3] = {};       ///< the thumbs
        std::vector<Transform> m_tpose;                  ///< the T-pose (straight, symmetric)
        float                  m_footPitch = 0.46f;      ///< the ankle-to-ball line below the level (rad)
        float                  m_footLen = 0.16f;        ///< the ankle to the ball (m)
        float                  m_leg = 0.88f;            ///< the hip joint to the ankle, straight (m)
        float                  m_hip = 0.95f;            ///< the pelvis bone's height standing straight (m)
        Vector3                m_eye{};                  ///< the right eye from the head bone (T-pose)
        Vector3                m_handF[2] = {};          ///< the fingers' way in the T-pose
        Vector3                m_handT[2] = {};          ///< the thumb side's way in the T-pose
    };

    /** @brief Points of the rifle (its space: the butt plate at the origin, +z to the muzzle, +y up). */
    enum RifleE
    {
        RIFLE_GRIP = 0,   ///< the pistol grip (the right fist)
        RIFLE_FORE,       ///< under the fore-end at the hand stop (the left fist)
        RIFLE_BOLT,       ///< the bolt's handle (the right fist reloading)
        RIFLE_BARREL,     ///< round the barrel near the muzzle (carrying it)
        RIFLE_MAG,        ///< under the magazine (the left fist standing)
        RIFLE_POINTS      ///< how many
    };

    /**
     * @brief Measures a body: its bones, its proportions.
     * @param[in] m  the body
     * @param[in] figure  for the T-pose clip
     * @param[in] body  0 male, 1 female
     */
    void measure( const SkinModel &m, const Figure &figure, int body );

    /**
     * @brief Lays a rig onto the skeleton and places the skis, the poles, the rifle, the hat, the straps.
     * @param[in]  m  the body
     * @param[in]  r  the rig
     * @param[out] a  each bone's place (the body's space)
     */
    void apply( const SkinModel &m, const RigS &r, std::vector<Transform> &a );

    /**
     * @brief The rig of skating (or the tuck, or gliding) now; moves the poles on.
     * @param[in] in  what the athlete does
     * @param[in] dt  seconds
     * @return the rig
     */
    RigS skate( const BiathleteInS &in, float dt );

    /**
     * @brief The rig at the range now: down, aiming, shooting, up.
     * @param[in] in  what the athlete does
     * @return the rig
     */
    RigS range( const BiathleteInS &in );

    /**
     * @brief The rig after the line: the lunge, gliding out, down on the knees, onto the back.
     * @param[in] in  what the athlete does
     * @return the rig
     */
    RigS finish( const BiathleteInS &in );

    /**
     * @brief The lunge at the line: one boot thrown forward (the gliding one), the other back, the arms back.
     * @param[in] in  what the athlete does
     * @return the rig
     */
    RigS lunge( const BiathleteInS &in ) const;

    /**
     * @brief On both knees, the skis under the shins.
     * @param[in] in       what the athlete does
     * @param[in] sitBack  0 upright on the knees .. 1 sitting on the heels
     * @return the rig
     */
    RigS kneel( const BiathleteInS &in, float sitBack ) const;

    /**
     * @brief Lying at the mat, the rifle at the cheek on the sling.
     * @param[in] in  what the athlete does
     * @return the rig
     */
    RigS aimProne( const BiathleteInS &in ) const;

    /**
     * @brief Standing side on at the mat, the rifle at the cheek, the left elbow on the hip.
     * @param[in] in  what the athlete does
     * @return the rig
     */
    RigS aimStanding( const BiathleteInS &in ) const;

    /**
     * @brief A rig between keyframes.
     * @param[in] keys  the rigs
     * @param[in] at    their times (rising)
     * @param[in] n     how many
     * @param[in] t     the time now
     * @return the blend
     */
    static RigS keyframes( const RigS *const *keys, const float *at, int n, float t );

    /**
     * @brief Standing on the skis, the poles in the hands (the start, the range before and after).
     * @param[in] in     what the athlete does
     * @param[in] ready  0 upright .. 1 crouched for the start
     * @return the rig
     */
    RigS stand( const BiathleteInS &in, float ready );

    /**
     * @brief The breath and the effort laid over a rig: the chest, the shoulders, the head.
     * @param[in,out] r       the rig
     * @param[in]     amount  how much of it shows (0 .. 1)
     */
    void breathe( RigS &r, float amount ) const;

    /**
     * @param[in] a  one rig
     * @param[in] b  another
     * @param[in] t  0: a .. 1: b
     * @return the blend
     */
    static RigS mix( const RigS &a, const RigS &b, float t );

    /**
     * @param[in] i  a point of the rifle (RifleE)
     * @param[in] left  for the left hand
     * @param[out] fingers  where the fingers point round it (the rifle's space)
     * @param[out] thumb    where the thumb side points (the rifle's space)
     * @return the fist's middle there (the rifle's space)
     */
    static Vector3 riflePoint( int i, bool left, Vector3 &fingers, Vector3 &thumb );

    BodyS                  m_measured[2];                        ///< both bodies
    int                    m_body = 0;                           ///< the one in use
    PoleS                  m_poles[2];                           ///< left, right
    int                    m_strokes = -1;                       ///< the push-offs seen
    float                  m_v1 = 0.0f;                          ///< the share of V1 (uphill) in the technique now
    float                  m_steep = 0.0f;                       ///< ... of the short steps on the steep
    float                  m_tuck = 0.0f;                        ///< ... of the tuck
    float                  m_glide = 0.0f;                       ///< ... of plain gliding (no push for a while)
    float                  m_dp = 0.0f;                          ///< ... of double poling (fast, a little downhill)
    float                  m_held = 0.0f;                        ///< the breath held (0 .. 1, eased)
    float                  m_turn = 0.0f;                        ///< the bend now (yaw rate, rad/s, smoothed)
    float                  m_bank = 0.0f;                        ///< the body leaning into the bend (rad)
    float                  m_stepClock = 0.0f;                   ///< the step turn's rhythm
    float                  m_breathPhase = 0.0f;                 ///< the breath's rhythm (rad)
    float                  m_breathDepth = 0.3f;                 ///< ... depth (0 .. 1)
    float                  m_nod = 0.0f;                         ///< the head's nod with the push now
    float                  m_crunch = 0.0f;                      ///< the trunk's crunch with the poles now
    float                  m_clock = 0.0f;                       ///< seconds
    bool                   m_snap = true;                        ///< no blending from the last pose
    BiathleteActE          m_lastAct = BiathleteActE::START;     ///< the act last frame
    RigS                   m_from{};                             ///< the rig when the act changed (blended out)
    RigS                   m_last{};                             ///< the rig last frame
    RigS                   m_smooth{};                           ///< the rig shown (smoothed)
    float                  m_fromTime = 1.0f;                    ///< seconds since the act changed
    std::vector<Transform> m_pose;                               ///< the pose last frame (smoothing)
    Vector3                m_eyeAt{};                            ///< the right eye this frame (the body's space)
    Matrix                 m_rifleFrame = MatrixIdentity();      ///< the rifle this frame (also for the hands)
    Motion                 m_motion;                             ///< the motion layer
    Cheer                  m_cheer;                              ///< the feelings after the race
    Quaternion             m_rifleQ{ 0.0f, 0.0f, 0.0f, 1.0f };   ///< ... its turn
    Vector3                m_rifleP{};                           ///< ... its butt plate
};

}   // namespace coldgold
