/**
 * @file FigSkateBody.h
 * @brief The figure skater's body: the postures of the sport (stroking and crossovers forward and backward, the jumps'
 *        take-off off the toe pick or the edge, the tight rotation in the air, the landing backwards on one foot with the
 *        free leg extended and the arms out, the falls, the spins' positions (upright with the arms over the head at the
 *        end, the deep sit spin, the camel with torso and free leg level, their combination), the steps' turns and
 *        twizzles, the spiral and the spread eagle, the opening and closing poses, the bow, the kiss and cry) as data
 *        that blend into each other; the costume (a skirt that flares with the spin for the women, the men's shirt and
 *        trousers), the hair and the white or black boots with their blades and toe picks.
 *
 * A posture gives the hips, the back's lean, bend and twist, the ankles with the knees' direction and the feet's, and
 * the hands in the chest's own frame (so that "arms out" stays out when the back lies level in a camel spin). The
 * pose is built from the T-pose by the limbs' two-bone reach; the motion layer (Motion.h) then smooths it and keeps the
 * blades on the ice. The things on the body (blades, hair, skirt) are built in the rest pose and drawn with their bone's
 * skin matrix, so they follow every pose exactly.
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "FigSkateRules.h"
#include "Motion.h"
#include "Renderer.h"

#include <memory>
#include <vector>

namespace coldgold
{

/** @brief A posture: what the body does in its own frame (x left, y up from the ice, z forward). */
struct FsPostureS
{
    Vector3 m_hip{ 0.0f, 0.97f, 0.0f };   ///< the pelvis
    float   m_pitch = 0.0f;               ///< the pelvis tipped forward (rad)
    float   m_lean = 0.12f;               ///< the back leaned forward from upright (rad; below 0 arched back)
    float   m_side = 0.0f;                ///< the back bent to the left (rad)
    float   m_twist = 0.0f;               ///< the shoulders turned to the left against the hips (rad)
    Vector3 m_ankle[2] = { { 0.10f, 0.146f, 0.0f }, { 0.10f, 0.146f, 0.0f } };   ///< left, right: x outward from the middle
    Vector3 m_knee[2] = { { 0.2f, 0.0f, 1.0f }, { 0.2f, 0.0f, 1.0f } };          ///< which way each knee bends (x outward)
    Vector3 m_toe[2] = { { 0.1f, 0.0f, 1.0f }, { 0.1f, 0.0f, 1.0f } };           ///< where each foot points (x outward)
    Vector3 m_hand[2] = { { 0.32f, -0.40f, 0.10f }, { 0.32f, -0.40f, 0.10f } };  ///< from each shoulder in the chest's frame (x outward, y up the back, z out of the chest)
    Vector3 m_elbow[2] = { { 0.3f, -0.2f, -0.5f }, { 0.3f, -0.2f, -0.5f } };     ///< which way each elbow bends (chest frame, x outward)
    float   m_headPitch = 0.0f;           ///< the head tipped down (rad) beyond keeping the gaze level
    float   m_headYaw = 0.0f;             ///< ... turned to the left
    float   m_headRoll = 0.0f;            ///< ... tilted to the left
    float   m_feet[2] = { 1.0f, 1.0f };   ///< each blade on the ice (the motion layer's contact)
};

/**
 * @brief Two postures blended.
 * @param[in] a  the one
 * @param[in] b  the other
 * @param[in] t  0 a .. 1 b
 * @return the blend
 */
FsPostureS blendPosture( const FsPostureS &a, const FsPostureS &b, float t );

/** @brief What the skater does (the postures' families). */
enum class FsMoveE : int
{
    STAND = 0,   ///< the opening pose: still, gathered, the head down
    GLIDE,       ///< stroking and crossovers, forward or backward
    PREP,        ///< a jump's take-off: the edge, the knee loading, the toe pick reaching back
    AIR,         ///< the rotation in the air
    LAND,        ///< the landing and its run-out
    FALL,        ///< down on the ice, sliding, up again
    SPIN,        ///< a spin
    STEP,        ///< the step sequence's turns
    SPIRAL,      ///< a spiral (sub 0) or a spread eagle (sub 1)
    FINAL,       ///< the closing pose
    BOW,         ///< the bow to the judges
    CHEER        ///< the arms up after a fine programme
};

/** @brief Everything the postures need of a moment (the sport fills it). */
struct FsMomentS
{
    FsMoveE m_move = FsMoveE::GLIDE;   ///< the family
    float   m_t = 0.0f;           ///< seconds into the move
    float   m_u = 0.0f;           ///< 0 .. 1 through it where it has a length (the flight, the take-off's approach)
    float   m_stroke = 0.0f;      ///< the stroking's phase (one cycle: a push of each foot)
    float   m_back = 0.0f;        ///< 0 forward .. 1 backward
    float   m_curve = 0.0f;       ///< the path's curvature (1/m, + turning left)
    float   m_speed = 0.0f;       ///< m/s
    float   m_load = 0.0f;        ///< a take-off's knee loaded by the held action (0 .. 1)
    float   m_open = 0.0f;        ///< the flight opening up for the landing (0 .. 1)
    FsJumpE m_jump = FsJumpE::TOE;   ///< the jump
    FsLandE m_land = FsLandE::CLEAN; ///< how it came down
    FsSpinE m_spin = FsSpinE::UPRIGHT;   ///< the spin
    int     m_stage = 0;          ///< the spin's position (a combination's 0 camel, 1 sit, 2 upright; else 1 its variation)
    float   m_stageT = 9.0f;      ///< seconds since the position changed
    float   m_rate = 0.0f;        ///< the spin's revolutions a second
    float   m_in = 1.0f;          ///< 0 .. 1 into the spin from its entry, the spiral from its start
    int     m_side = 0;           ///< a step's foot (0 left, 1 right); the spiral's kind (0 spiral, 1 spread eagle)
    bool    m_accent = false;     ///< the step is a twizzle
    float   m_flair = 0.0f;       ///< the arms' style (0 .. 1, varies per element)
    bool    m_female = false;     ///< the women's arms and lines
};

/**
 * @brief The posture of a moment.
 * @param[in] m  the moment
 * @return the posture
 */
FsPostureS postureOf( const FsMomentS &m );

/** @brief The costume and the hair of a skater. */
struct FsLookS
{
    Color m_main = { 30, 40, 120, 255 };     ///< the costume's colour
    Color m_second = { 220, 200, 120, 255 }; ///< its trim (sequins)
    Color m_legs = { 20, 20, 26, 255 };      ///< trousers (men), tights (women)
    Color m_hair = { 70, 46, 30, 255 };      ///< the hair
    Color m_boot = { 245, 245, 242, 255 };   ///< the boots (white for the women, black for the men)
    bool  m_female = false;                  ///< the body
    bool  m_bun = true;                      ///< a bun (the women)
    bool  m_skirt = true;                    ///< a skirt (the women)
    int   m_style = 13;                      ///< the suit shader's layout (13 the costume; 0 a plain suit)
    LooksS m_looks;                          ///< the face: the brows in the hair's colour, the blinks
};

/**
 * @param[in] female  the body
 * @param[in] seed    which look
 * @return a costume (the computer's skaters, the players' second look)
 */
FsLookS fsLook( bool female, unsigned seed );

/** @brief A skater's body drawn: its pose, its springs, its gear. */
class FsBody
{
public:
    FsBody() = default;
    FsBody( const FsBody & ) = delete;
    FsBody &operator=( const FsBody & ) = delete;
    ~FsBody() { unload(); }

    /**
     * @brief Builds the gear for both bodies (once the figure is loaded).
     * @param[in] figure  the bodies
     */
    void load( const Figure &figure );
    /** @brief Frees it. */
    void unload();

    /**
     * @brief Poses the body.
     * @param[in] figure  the bodies
     * @param[in] look    the costume (the body to use)
     * @param[in] post    the posture
     * @param[in] world   the body's frame on the ice (its origin between the feet, on the ice)
     * @param[in] clock   seconds (the motion layer's)
     * @param[in] snap    the posture's change passes at once (a timed action)
     * @param[in] cut     nothing eased from before
     * @param[in] lookAt  where the eyes go (world)
     * @param[in] flare   the skirt's flare (0 hanging .. 1 straight out)
     */
    void pose( const Figure &figure, const FsLookS &look, const FsPostureS &post, const Matrix &world, float clock, float snap,
               bool cut, Vector3 lookAt, float flare );

    /**
     * @brief Poses the body from a clip (the kiss and cry's bench, the coach): sitting or standing about.
     * @param[in] figure  the bodies
     * @param[in] look    the body
     * @param[in] clip    the clip's name ("Sitting_Idle_Loop")
     * @param[in] t       seconds into it
     * @param[in] world   where
     * @param[in] wave    the right arm waving to the camera (0 .. 1)
     */
    void poseClip( const Figure &figure, const FsLookS &look, const char *clip, float t, const Matrix &world, float wave );

    /**
     * @brief Draws it (in the shadow pass too).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     look    the costume
     * @param[in]     skates  with the boots and the blades (not the judges and the coach)
     */
    void draw( Renderer &r, const Figure &figure, const FsLookS &look, bool skates = true ) const;

    /**
     * @param[in] side  0 left, 1 right
     * @return where the blade touches the ice (world), the middle of its edge
     */
    Vector3 bladePoint( int side ) const;
    /**
     * @param[in] side  0 left, 1 right
     * @return the toe pick's tip (world)
     */
    Vector3 toePoint( int side ) const;
    /** @return the head's place (world) */
    Vector3 headPoint() const;
    /** @return the hips' place (world) */
    Vector3 hipPoint() const;
    /** @return the springs start afresh at the next pose */
    void reset() { m_motion.reset(); }

private:
    /** @brief The gear of one body, built in its rest pose. */
    struct GearS
    {
        Mesh m_boot[2] = {};    ///< each foot's boot (on its foot's bone)
        Mesh m_blade[2] = {};   ///< ... its blade with the toe pick
        Mesh m_hair = {};    ///< the hair (on the head)
        Mesh m_bun = {};     ///< a bun
        Mesh m_skirt = {};   ///< the skirt's rings (flared by the pose: built hanging)
        Mesh m_flared = {};  ///< ... flared out
        int  m_foot[2] = { -1, -1 };   ///< the feet's bones
        int  m_head = -1;    ///< the head's bone
        int  m_pelvis = -1;  ///< the pelvis
        Vector3 m_blade0[2]; ///< each blade's middle under the foot (rest pose)
        Vector3 m_toe0[2];   ///< each toe pick's tip (rest pose)
    };
    /**
     * @brief The skirt's panels moved onto the pose just made: hanging from the waist, flared by the spin, off the thighs.
     * @param[in] figure  the bodies
     * @param[in] look    the costume (no skirt: nothing)
     */
    void updateSkirt( const Figure &figure, const FsLookS &look );

    GearS               m_gear[2];        ///< per body (male, female)
    bool                m_loaded = false; ///< built
    std::vector<Matrix> m_bones;          ///< skin matrices of the last pose
    Matrix              m_world = MatrixIdentity();   ///< ... its frame
    int                 m_body = 0;       ///< ... its body
    float               m_flare = 0.0f;   ///< ... the skirt's flare
    Motion              m_motion;         ///< the springs
    std::vector<Transform> m_pose;        ///< the last pose (model space)
};

}   // namespace coldgold
