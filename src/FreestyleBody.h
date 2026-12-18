/**
 * @file FreestyleBody.h
 * @brief The freestyle skier: the figure's body posed by hand for aerials and moguls (the crouch on the inrun, the
 *        pop, the layout, the tuck and the pike in the air, the arms in for a twist, grabs and spreads, the deep
 *        landing, the knees pumping over the bumps under a quiet upper body, the pole plant on every bump), with its
 *        own twin-tip skis, poles, helmet and goggles.
 *
 * A pose is given in the skier's own frame (x left, y up from the snow under the boots, z forward along the skis):
 * where the hips, the ankles and the hands go, how the spine leans and turns, which way the skis point. The sport
 * turns the whole skier in the world (the flips and twists about the body's centre of mass, which com() gives).
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"
#include "Cheer.h"
#include "Tumble.h"

#include <vector>

namespace coldgold
{

/** @brief How the skier is posed (the skier's frame: x left, y up from the snow, z forward). */
struct SkierPoseS
{
    Vector3 m_pelvis = { 0.0f, 0.90f, -0.04f };                            ///< the hips
    float   m_lean = 0.20f;                                                ///< the spine's lean forward (rad)
    float   m_side = 0.0f;                                                 ///< the spine bent to the left (rad)
    float   m_twist = 0.0f;                                                ///< the shoulders turned to the left (rad)
    float   m_nod = 0.0f;                                                  ///< the head nodded forward (rad; below 0 up)
    Vector3 m_foot[2] = { { 0.10f, 0.095f, 0.0f }, { -0.10f, 0.095f, 0.0f } };   ///< the ankles: left, right
    Vector3 m_skiFwd[2] = { { 0, 0, 1 }, { 0, 0, 1 } };                    ///< each ski's tip direction
    Vector3 m_skiUp[2] = { { 0, 1, 0 }, { 0, 1, 0 } };                     ///< each ski's top
    Vector3 m_knee[2] = { { 0.15f, 0.0f, 1.0f }, { -0.15f, 0.0f, 1.0f } };       ///< which way each knee bends
    Vector3 m_hand[2] = { { 0.32f, 0.95f, 0.30f }, { -0.32f, 0.95f, 0.30f } };   ///< the hands
    Vector3 m_elbow[2] = { { 0.6f, -0.3f, -0.6f }, { -0.6f, -0.3f, -0.6f } };    ///< which way each elbow bends
    Vector3 m_pole[2] = { { 0.40f, 0.0f, -0.45f }, { -0.40f, 0.0f, -0.45f } };   ///< where the poles' tips point
    float   m_fist = 0.0f;                                                 ///< 0 open hands .. 1 fists round the grips
};

/**
 * @brief Mixes two poses.
 * @param[in] a  the pose at t = 0
 * @param[in] b  the pose at t = 1
 * @param[in] t  0 .. 1
 * @return the mix (directions normalized)
 */
SkierPoseS mixPose( const SkierPoseS &a, const SkierPoseS &b, float t );

/**
 * @brief The skier standing on the skis (the inrun, the outrun, the moguls), the knees bent by flex.
 * @param[in] flex  0 tall .. 1 deep down
 * @return the pose (the hands forward, the poles back)
 */
SkierPoseS skiingPose( float flex );

/** @brief The skier's body, posed and drawn. */
class SkierBody
{
public:
    /** @brief Builds the skis, the poles and the goggles. */
    void load();
    /** @brief Frees them. */
    void unload();

    /**
     * @brief Poses the body.
     * @param[in] figure  the bodies
     * @param[in] body    0 male, 1 female
     * @param[in] p       the pose
     * @param[in] cue     the motion layer's frame (where the skier is, its clock, the skis on the snow; null: the
     *                    pose as it is)
     */
    void update( const Figure &figure, int body, const SkierPoseS &p, const MotionCueS *cue = nullptr );

    /**
     * @brief Draws it.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     world   the skier's frame in the world
     * @param[in]     outfit  colours
     * @param[in]     poles   with poles (moguls; the aerialists fly without)
     */
    void draw( Renderer &r, const Figure &figure, const Matrix &world, const OutfitS &outfit, bool poles ) const;

    /** @return the centre of mass in the skier's frame (the flips turn about it) */
    Vector3 com() const { return m_com; }
    /**
     * @param[in] side  0 left, 1 right
     * @return where the hand is in the skier's frame
     */
    Vector3 hand( int side ) const { return m_handAt[side]; }
    /**
     * @param[in] side  0 left, 1 right
     * @return where the pole's tip is in the skier's frame
     */
    Vector3 poleTip( int side ) const { return m_tipAt[side]; }
    /** @return built */
    bool ready() const { return m_ready; }

    /** @return the athlete's real fall (Tumble.h): the sport starts it, fallAt() shows it */
    Tumble &tumble() { return m_fall; }

    /**
     * @brief The moment of a real fall to show at the next update().
     * @param[in] t  seconds since the fall (below 0: none, the sport's own pose)
     */
    void fallAt( float t ) { m_fallT = t; }

    /** @return the skier's feelings after the run (Cheer.h): the sport starts them, cheerAt() shows them */
    Cheer &cheer() { return m_cheer; }

    /**
     * @brief The moment of the feelings after the run to show at the next update() (the skis stay under the boots, the
     *        poles in the hands).
     * @param[in] t  seconds since they began (below 0: none, the sport's own pose)
     */
    void cheerAt( float t ) { m_cheerT = t; }

    /**
     * @brief Seated on a bench at the next update() (the kiss and cry, KissCry.h): the sport's frame is the seat's, the
     *        skis on and flat on the floor before it.
     * @param[in] on  seated
     */
    void seated( bool on ) { m_seated = on; }

    /** @return seated on the bench */
    bool isSeated() const { return m_seated; }

    /**
     * @brief Where the body is drawn: the sport's frame, or a fall's own.
     * @param[in] world  the sport's frame
     * @return the frame the body is drawn in
     */
    const Matrix &shown( const Matrix &world ) const { return m_tumbling ? m_fallAt : world; }

private:
    /** @brief The bones a pose moves, looked up once per body. */
    struct BonesS
    {
        int m_pelvis = -1, m_spine = -1, m_spine2 = -1, m_neck = -1, m_head = -1;   ///< the trunk
        int m_thigh[2] = { -1, -1 }, m_calf[2] = { -1, -1 }, m_foot[2] = { -1, -1 }, m_ball[2] = { -1, -1 };   ///< legs
        int m_upper[2] = { -1, -1 }, m_lower[2] = { -1, -1 }, m_hand[2] = { -1, -1 };   ///< arms
        int m_finger[2][4][3] = {};   ///< index, middle, ring, pinky: three joints each (-1: none)
        int m_thumb[2][3] = {};       ///< the thumbs' joints
        bool m_found = false;   ///< looked up
    };

    std::vector<Transform> m_posed;            ///< this frame's pose
    std::vector<Matrix>    m_bones;            ///< skin matrices
    BonesS                 m_rig[2];           ///< per body
    int                    m_body = 0;         ///< the body in use
    Matrix                 m_ski[2]{};         ///< the skis in the skier's frame
    Matrix                 m_poleAt[2]{};      ///< the poles
    Matrix                 m_helmetAt{};       ///< the helmet
    Matrix                 m_gogglesAt{};      ///< the goggles
    Vector3                m_com{ 0.0f, 0.95f, 0.0f };   ///< the centre of mass
    Vector3                m_handAt[2]{};      ///< the hands
    Vector3                m_tipAt[2]{};       ///< the poles' tips
    Motion                 m_motion;           ///< the motion layer
    Tumble                 m_fall;             ///< a real fall
    float                  m_fallT = -1.0f;    ///< ... the moment shown (s; below 0 none)
    bool                   m_tumbling = false; ///< ... shown now: drawn in m_fallAt
    Matrix                 m_fallAt{};         ///< ... the fall's frame in the world
    Cheer                  m_cheer;            ///< the feelings after the run
    float                  m_cheerT = -1.0f;   ///< ... the moment shown (s; below 0 none)
    bool                   m_seated = false;   ///< on the kiss and cry's bench
    std::vector<Transform> m_stance;           ///< the pose before it was seated (the poles are carried from it)
    Mesh                   m_skiMesh = {};     ///< a twin-tip ski (binding at the origin, tip towards +z)
    Mesh                   m_poleMesh = {};    ///< a pole (grip at the origin, tip down -y)
    Mesh                   m_goggles = {};     ///< goggles
    bool                   m_ready = false;    ///< built
};

}   // namespace coldgold
