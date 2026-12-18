/**
 * @file SnowboardBody.h
 * @brief The snowboarder: the figure's body posed by hand on a board (sideways stance, both boots in the bindings, regular
 *        or goofy), in loose trousers and a wide jacket, helmet and goggles, with the grabs (a hand on the board's edge),
 *        the board's own graphics (four original designs, no brands) and the poses of riding, of the air and of a fall.
 *
 * A pose is given in the rider's own frame (x left, y up from the board's middle, z the way his chest faces): where the
 * hips, the boots, the hands and the board are. The board lies along x, its nose towards the left for a regular rider,
 * towards the right for a goofy one; its toe edge is on the side the toes point to (+z). The sport turns the whole rider
 * in the world (the spins and flips about the body's centre of mass, which com() gives).
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"
#include "Cheer.h"
#include "Tumble.h"
#include "Snowboard.h"

#include <vector>

namespace coldgold
{

/** @brief How the rider is posed (the rider's frame: x left, y up, z facing). */
struct BoardPoseS
{
    Vector3 m_pelvis = { 0.0f, 0.90f, -0.04f };   ///< the hips
    float   m_lean = 0.20f;                       ///< the spine's lean forward (rad)
    float   m_side = 0.0f;                        ///< the spine bent to the left (rad)
    float   m_twist = 0.35f;                      ///< the shoulders turned to the left (rad)
    float   m_nod = 0.0f;                         ///< the head nodded forward (rad; below 0 up)
    float   m_headTurn = 0.0f;                    ///< the head turned to the left (rad)
    Vector3 m_foot[2] = { { 0.27f, 0.115f, 0.0f }, { -0.27f, 0.115f, 0.0f } };   ///< the ankles: left, right
    Vector3 m_knee[2] = { { 0.1f, 0.0f, 1.0f }, { -0.1f, 0.0f, 1.0f } };         ///< which way each knee bends
    Vector3 m_hand[2] = { { 0.5f, 1.0f, 0.2f }, { -0.5f, 1.0f, 0.2f } };         ///< the hands
    Vector3 m_elbow[2] = { { 0.6f, -0.3f, -0.6f }, { -0.6f, -0.3f, -0.6f } };    ///< which way each elbow bends
    float   m_fist = 0.0f;                        ///< 0 open hands .. 1 fists
    int     m_grabHand = -1;                      ///< the hand that closes on the board (0 left, 1 right; -1 none)
    Vector3 m_grabFingers{};                      ///< ... where its fingers point (round the edge or over the tip)
    Vector3 m_grabPalm{};                         ///< ... which way its palm faces (towards the board)
    Vector3 m_boardAt = { 0.0f, 0.0f, 0.0f };     ///< the board's middle
    Vector3 m_boardUp = { 0.0f, 1.0f, 0.0f };     ///< its top
    Vector3 m_boardToe = { 0.0f, 0.0f, 1.0f };    ///< across it, towards the toe edge
    bool    m_goofy = false;                      ///< the nose is on the right
};

/** @brief What the pose should look like (poseOf() makes a BoardPoseS of it). */
struct BoardLookS
{
    bool   m_goofy = false;       ///< right foot forward
    float  m_flex = 0.3f;         ///< 0 tall .. 1 deep down
    float  m_arms = 0.0f;         ///< 0 out for balance .. 1 held in tight (a fast spin)
    float  m_grab = 0.0f;         ///< 0 no grab .. 1 the hand on the board
    GrabE  m_grabKind = GrabE::MELON;   ///< which grab
    float  m_lean = 0.0f;         ///< extra lean of the chest forward (rad)
    float  m_roll = 0.0f;         ///< the board on its edge: the toe edge down for above 0 (rad)
    float  m_pitch = 0.0f;        ///< the board's nose up for above 0 (rad)
    float  m_lift = 0.0f;         ///< the board pulled up under the body (m)
    float  m_headTurn = 0.5f;     ///< the head turned along the board (rad)
    float  m_wind = 0.0f;         ///< the shoulders wound up against a spin or leading it (rad, + to the left), the
                                  ///< arms swinging with them (the head stays)
    float  m_twist = 0.35f;       ///< the shoulders turned along the board (rad)
    bool   m_fall = false;        ///< fallen: sprawled
};

/**
 * @param[in] l  the look
 * @return the pose
 */
BoardPoseS poseOf( const BoardLookS &l );

/**
 * @param[in] a  one pose
 * @param[in] b  another
 * @param[in] t  0 .. 1
 * @return the mix of the two
 */
BoardPoseS mixBoardPose( const BoardPoseS &a, const BoardPoseS &b, float t );

/** @brief The snowboarder's body, posed and drawn. */
class SnowboardBody
{
public:
    /** @brief Builds the boards, the goggles and the loose clothes' shapes. */
    void load();
    /** @brief Frees them. */
    void unload();

    /**
     * @brief Poses the body.
     * @param[in] figure  the bodies
     * @param[in] body    0 male, 1 female
     * @param[in] p       the pose
     * @param[in] cue     the motion layer's frame (where the rider is, its clock; the feet stay on the board, a
     *                    grabbing hand on it; null: the pose as it is)
     */
    void update( const Figure &figure, int body, const BoardPoseS &p, const MotionCueS *cue = nullptr );

    /**
     * @brief Draws it.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     world   the rider's frame in the world
     * @param[in]     outfit  colours
     * @param[in]     design  the board's graphics (0 .. BoardDesigns - 1)
     */
    void draw( Renderer &r, const Figure &figure, const Matrix &world, const OutfitS &outfit, int design ) const;

    /** @return the centre of mass in the rider's frame (the spins turn about it) */
    Vector3 com() const { return m_com; }
    /** @return built */
    bool ready() const { return m_ready; }

    static constexpr int BoardDesigns = 4;   ///< the boards' graphics

    /** @return the athlete's real fall (Tumble.h): the sport starts it, fallAt() shows it */
    Tumble &tumble() { return m_fall; }

    /**
     * @brief The moment of a real fall to show at the next update().
     * @param[in] t  seconds since the fall (below 0: none, the sport's own pose)
     */
    void fallAt( float t ) { m_fallT = t; }

    /** @return the rider's feelings after the run (Cheer.h): the sport starts them, cheerAt() shows them */
    Cheer &cheer() { return m_cheer; }

    /**
     * @brief The moment of the feelings after the run to show at the next update() (the board stays under the boots;
     *        a hop lifts it with them).
     * @param[in] t  seconds since they began (below 0: none, the sport's own pose)
     */
    void cheerAt( float t ) { m_cheerT = t; }

    /**
     * @brief Seated on a bench at the next update() (the kiss and cry, KissCry.h): the sport's frame is the seat's, the
     *        board strapped on and flat on the floor before it.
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
        bool m_found = false;         ///< looked up
    };

    /** @brief A loose piece of clothing between two joints. */
    struct LimbS
    {
        Vector3 m_a{};         ///< one end (the wide one)
        Vector3 m_b{};         ///< the other
        float   m_radius = 0.1f;   ///< at the wide end
        int     m_part = 0;    ///< 0 trousers, 1 jacket, 2 sleeves, 3 cuffs and collar
        float   m_squash = 1.0f;   ///< how much narrower across than wide
    };

    std::vector<Transform> m_posed;            ///< this frame's pose
    std::vector<Matrix>    m_bones;            ///< skin matrices
    BonesS                 m_rig[2];           ///< per body
    int                    m_body = 0;         ///< the body in use
    Matrix                 m_boardAt{};        ///< the board in the rider's frame
    Matrix                 m_bindAt[2]{};      ///< the bindings
    Matrix                 m_helmetAt{};       ///< the helmet
    Matrix                 m_gogglesAt{};      ///< the goggles
    Vector3                m_com{ 0.0f, 0.95f, 0.0f };   ///< the centre of mass
    Motion                 m_motion;                     ///< the motion layer
    Tumble                 m_fall;             ///< a real fall
    float                  m_fallT = -1.0f;    ///< ... the moment shown (s; below 0 none)
    bool                   m_tumbling = false; ///< ... shown now: drawn in m_fallAt
    Matrix                 m_fallAt{};         ///< ... the fall's frame in the world
    Cheer                  m_cheer;            ///< the feelings after the run
    float                  m_cheerT = -1.0f;   ///< ... the moment shown (s; below 0 none)
    bool                   m_seated = false;   ///< on the kiss and cry's bench
    std::vector<Transform> m_stance;           ///< the pose before it was seated (the board is carried from it)
    std::vector<LimbS>     m_limbs;            ///< the loose clothes
    Mesh                   m_boards[BoardDesigns] = {};   ///< the boards with their bindings
    Mesh                   m_binding = {};     ///< a binding with its highback
    Mesh                   m_goggles = {};     ///< goggles
    Mesh                   m_tube = {};        ///< a unit tube along +y (clothes)
    Mesh                   m_cone = {};        ///< a unit tube narrowing towards its top (sleeves, the jacket)
    bool                   m_ready = false;    ///< built

public:
    /** @brief What draw() shows at a moment (a replay keeps one a frame, TrickReplay.h). */
    struct ShotS
    {
        std::vector<Matrix> m_bones;               ///< skin matrices
        std::vector<LimbS>  m_limbs;               ///< the loose clothes
        int                 m_body = 0;            ///< the body
        Matrix              m_boardAt{};           ///< the board
        Matrix              m_bindAt[2]{};         ///< the bindings
        Matrix              m_helmetAt{};          ///< the helmet
        Matrix              m_gogglesAt{};         ///< the goggles
        bool                m_tumbling = false;    ///< a fall: drawn in ...
        Matrix              m_fallAt{};            ///< ... its own frame
    };

    /** @return what draw() shows now */
    ShotS shot() const;

    /**
     * @brief Shows a moment kept before (the replay); the next update() poses the body anew.
     * @param[in] s  the moment
     */
    void show( const ShotS &s );
};

}   // namespace coldgold
