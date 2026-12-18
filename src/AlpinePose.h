/**
 * @file AlpinePose.h
 * @brief The alpine racer's body: the skinned figure posed as a World Cup racer from a few numbers of the run (the
 *        downhill and the giant slalom use it, the slalom and the other alpine disciplines can).
 *
 * The racer is posed by hand on the skeleton, as the figure of the ski jump is, but every posture of the sport has its
 * own shape: the deep egg (the thighs level, the back flat, the hands together before the chin, the poles under the
 * arms), the turn with real angulation (the knees and the hips inside, the upper body upright and turned down the
 * hill, the outside leg long, the inside one short, the inside hand forward), the jump (absorbed at the lip, compact
 * in the air, the legs reaching for the snow, the impact taken in the knees, the arms circling when it goes wrong), the
 * start (coiled over the wand, the poles planted beyond it, the explosion out, skating steps with double-pole pushes),
 * the finish (a hockey stop in a cloud of snow, standing up, the poles raised for a best time, the head down when it
 * was slow) and a fall (thrown, slammed onto the snow, sliding and rolling, lying still).
 *
 * The caller hands over AlpineStateS every frame; the poser keeps its own easing, so whatever the numbers do, the body
 * blends from one posture into the next and never pops. Skis, poles, goggles and the helmet are drawn with the body.
 *
 * The figure's frame is the ski frame of the caller: x left, y up from the skis (the racer's whole lean into the turn
 * already in it, as the physics leans the racer), z forward along the skis, the origin 3.5 cm above the snow under the
 * feet. A hockey stop and a fall turn and lay down the body on top of it: draw with world().
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"
#include "Cheer.h"
#include "SuitDecal.h"
#include "Tumble.h"

#include <vector>

namespace coldgold
{

/** @brief Where an alpine run is, for the body. */
enum class AlpinePhaseE
{
    GATE,     ///< in the start house, behind the wand
    RACE,     ///< on the snow: out of the start (pushing), turning, tucked
    AIR,      ///< flying off a crest or a kicker
    FINISH,   ///< over the line: the stop, standing, the result
    FALL      ///< crashed: thrown, sliding, lying
};

/** @brief The discipline: the skis, the poles, the stance. */
enum class AlpineKindE
{
    DOWNHILL,   ///< long skis, poles bent round the body, the egg
    GIANT,      ///< giant slalom: shorter skis, straight poles, the inside hand may brush the snow in a big turn
    SLALOM      ///< slalom: short skis, straight poles, a chin guard on the helmet, the gates cleared with a hand
};

/** @brief What the run is doing now: everything the body is posed from. */
struct AlpineStateS
{
    AlpinePhaseE m_phase = AlpinePhaseE::RACE;   ///< where the run is
    float        m_time = 0.0f;      ///< seconds in the phase (GATE: waiting, FINISH: since the line, FALL: since it)
    float        m_speed = 0.0f;     ///< m/s
    float        m_tuck = 0.0f;      ///< 0 upright .. 1 the deep egg (the trigger's travel, eased)
    float        m_lean = 0.0f;      ///< the lean into the turn (rad, positive: a right turn), as the frame is rolled
    float        m_skid = 0.0f;      ///< 0 carved .. 1 the skis slide sideways
    float        m_brake = 0.0f;     ///< 0..1 braking
    float        m_stroke = -1.0f;   ///< seconds since the last push out of the start (below 0: not pushing)
    int          m_strokes = 0;      ///< pushes so far (1: the gate opened)
    bool         m_moreStrokes = false;   ///< more pushes may come (still near the start)
    float        m_toLip = 99.0f;         ///< seconds until a jump's lip ahead (large: none near)
    float        m_height = 0.0f;         ///< AIR: the feet above the snow (m)
    float m_sink = 0.0f;      ///< AIR: how fast the racer comes down onto the slope below (m/s; above 7 it goes wrong)
    float m_landed = 99.0f;   ///< seconds since the skis touched the snow again
    float m_impact = 0.0f;    ///< ... how hard (0..1)
    AlpineKindE m_kind = AlpineKindE::DOWNHILL;   ///< the discipline
    float       m_block = 0.0f;   ///< SLALOM: 0..1 the outside hand punching a gate pole away (0 to 1 and back)
    bool        m_best = false;   ///< FINISH: a new best time
    bool        m_slow = false;   ///< FINISH: a disappointing run (head down)
    float       m_side = 1.0f;    ///< FINISH: the hockey stop turns this way (+1 left, -1 right); FALL: thrown this way
};

/** @brief Poses and draws an alpine racer. */
class AlpinePose
{
public:
    AlpinePose() = default;
    ~AlpinePose();
    AlpinePose( const AlpinePose & ) = delete;
    AlpinePose &operator=( const AlpinePose & ) = delete;

    /**
     * @brief Poses the racer for this frame.
     * @param[in] figure  the game's figure (its bodies, its T-pose, its helmet)
     * @param[in] s       the run now
     * @param[in] outfit  which body (male, female)
     * @param[in] dt      seconds since the last call (0: no easing, the posture as it is now)
     * @param[in] racer   the caller's ski frame this frame: the motion layer moves the body (null: without it)
     */
    void update( const Figure &figure, const AlpineStateS &s, const OutfitS &outfit, float dt,
                 const Matrix *racer = nullptr );

    /** @brief The next update() takes its posture at once, without blending (a new run, a cut). */
    void snap()
    {
        m_fresh = true;
        m_motion.reset();
    }

    /**
     * @brief The body's frame: the caller's ski frame with the hockey stop's turn and a fall's tumbling on it.
     * @param[in] racer  the caller's ski frame (model to world)
     * @return model to world for the body, the skis and the poles
     */
    Matrix world( const Matrix &racer ) const { return MatrixMultiply( m_local, racer ); }

    /**
     * @brief Draws the racer (body, skis, poles, helmet, goggles).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the game's figure
     * @param[in]     racer   the caller's ski frame (world() is applied inside)
     * @param[in]     outfit  colours
     */
    void draw( Renderer &r, const Figure &figure, const Matrix &racer, const OutfitS &outfit, const SuitSnow *snow = nullptr ) const;

    /** @return the body in use (0 male, 1 female) */
    int body() const { return m_body; }

    /** @return the racer's real fall (Tumble.h): the sport starts it, a FALL phase shows it at its m_time */
    Tumble &tumble() { return m_fall; }

    /** @return the racer's feelings after the run (Cheer.h): the sport starts them, a FINISH phase shows them once
     *          the racer has stopped */
    Cheer &cheer() { return m_cheer; }

    /** @return this frame's skeleton (the snow on the suit finds where the body touches the snow) */
    const std::vector<Transform> &posed() const { return m_posed; }

    /**
     * @brief Where the eyes are, behind the goggles, and where the head looks.
     * @param[in]  racer  the caller's ski frame
     * @param[out] eye    the eyes
     * @param[out] look   the head's forward direction
     */
    void eyes( const Matrix &racer, Vector3 &eye, Vector3 &look ) const;

    /**
     * @brief Where the mouth is, under the goggles, and where the head looks (the breath's clouds).
     * @param[in]  racer  the caller's ski frame
     * @param[out] mouth  the mouth
     * @param[out] look   the head's forward direction
     */
    void mouth( const Matrix &racer, Vector3 &mouth, Vector3 &look ) const;

    /**
     * @brief The middle of the body (the chest), for a camera to look at.
     * @param[in] racer  the caller's ski frame
     * @return in the world
     */
    Vector3 centre( const Matrix &racer ) const { return Vector3Transform( m_centre, world( racer ) ); }

    /** @return 0..1 how much snow the edges throw up now (the hockey stop's cloud) */
    float spray() const { return m_falling ? 0.0f : m_spray; }   // (a fall throws none: the sport throws its spray
                                                                    // every frame, a long slide would bury the frame)

    /**
     * @brief Where the edges throw the snow: the middle under the skis and the way it flies.
     * @param[in]  racer  the caller's ski frame
     * @param[out] at     under the skis
     * @param[out] away   which way (unit, along the snow)
     */
    void sprayAt( const Matrix &racer, Vector3 &at, Vector3 &away ) const;

    /** @brief A body posture, every number of it eased (see AlpinePose.cpp). */
    struct PlanS
    {
        Vector3 m_pelvis{ 0.0f, 0.92f, -0.04f };   ///< the pelvis bone (ski frame)
        float   m_hipPitch = 0.0f;                 ///< the pelvis tipped forward (rad)
        float   m_hipYaw = 0.0f;                   ///< the pelvis turned to the left (rad)
        float   m_lean = 0.0f;                     ///< the upper body leaning forward (rad)
        float   m_side = 0.0f;                     ///< ... tilted to the left (rad)
        float   m_twist = 0.0f;                    ///< ... turned to the left (rad)
        float   m_round = 0.0f;                    ///< the upper back rounded forward (rad)
        float   m_nod = 0.0f;                      ///< the head nodding down (rad)
        float   m_look = 0.0f;                     ///< ... turned to the left (rad)
        float   m_tilt = 0.0f;                     ///< ... tilted to the left (rad)
        Vector3 m_ski[2] = { { 0.12f, 0.0f, 0.0f }, { -0.12f, 0.0f, 0.0f } };   ///< the skis' middles (left, right)
        float   m_skiYaw[2] = {};     ///< the skis turned, tips to the left (rad)
        float   m_skiEdge[2] = {};    ///< ... rolled onto the right edge (rad)
        float   m_skiPitch[2] = {};   ///< ... tips up (rad)
        Vector3 m_hand[2] = { { 0.3f, -0.4f, 0.2f },
                              { 0.3f, -0.4f, 0.2f } };   ///< hands in the torso's frame (out, up, front)
        Vector3 m_handAt[2] = {};                        ///< hands in the ski frame
        float   m_handFix[2] = {};                       ///< 0 m_hand .. 1 m_handAt
        Vector3 m_elbow{ 0.5f, -0.3f, -0.6f };           ///< which way the elbows go, torso's frame (out, up, front)
        Vector3 m_pole[2] = { { 0.1f, -0.6f, -0.8f },
                              { 0.1f, -0.6f, -0.8f } };   ///< poles from the grips, torso's frame
        Vector3 m_tip[2] = {};                            ///< planted pole tips, ski frame
        float   m_plant[2] = {};                          ///< 0 m_pole .. 1 m_tip
        float   m_knees = 0.0f;                           ///< the knees pushed to the left (the inside of a turn)
        float   m_turn = 0.0f;     ///< everything turned about the ski frame's up (rad, the hockey stop)
        float   m_roll = 0.0f;     ///< everything rolled about the skis' axis (rad, the hockey stop's lean, a fall)
        float   m_pitch = 0.0f;    ///< everything tipped back (rad, a fall)
        float   m_drop = 0.0f;     ///< the pivot's height above the snow while tumbling (m)
        float   m_fallen = 0.0f;   ///< 0..1 the tumbling's pivot is in use
    };

private:
    /**
     * @brief The posture the run asks for now (and the hockey stop's spray).
     * @param[in]  s     the run
     * @param[out] mode  its kind (a change of kind blends)
     * @return the posture (not eased)
     */
    PlanS target( const AlpineStateS &s, int &mode );

    /**
     * @brief Bends the skeleton into a posture, places skis, boots, poles, helmet and goggles.
     * @param[in] figure  the game's figure
     * @param[in] p       the posture
     */
    void build( const Figure &figure, const PlanS &p );

    /** @brief Builds the skis, the poles and the goggles (once, with a window). */
    void buildMeshes();

    bool                   m_fresh = true;           ///< the next posture is taken at once
    int                    m_mode = -1;              ///< the last kind of posture (a change blends)
    int                    m_strokes = 0;            ///< the pushes the last time (a new one blends)
    PlanS                  m_shown;                  ///< the posture shown
    PlanS                  m_from;                   ///< ... blended from
    float                  m_blend = 1.0f;           ///< 0..1 through the blend
    float                  m_blendTime = 0.3f;       ///< seconds the blend takes
    float                  m_clock = 0.0f;           ///< seconds (breathing, rocking)
    float                  m_comp = 0.0f;            ///< the legs' give: how far a landing pressed the body down (m)
    float                  m_compVel = 0.0f;         ///< ... its speed
    float                  m_landedBefore = 99.0f;   ///< the last frame's seconds since a landing
    float                  m_spray = 0.0f;           ///< the snow thrown up (0..1)
    float                  m_leanBefore = 0.0f;      ///< the last frame's lean
    float                  m_leanRate = 0.0f;        ///< how fast the lean changes (rad/s, eased)
    int                    m_body = 0;               ///< 0 male, 1 female
    std::vector<Transform> m_posed;                  ///< this frame's skeleton
    std::vector<Matrix>    m_bones;                  ///< its skin matrices
    Matrix                 m_local = MatrixIdentity();       ///< the body's frame in the ski frame
    Matrix                 m_skiAt[2] = {};                  ///< the skis (with the boots' lower shells)
    Matrix                 m_cuffAt[2] = {};                 ///< the boots' cuffs round the shins
    Matrix                 m_poleAt[2] = {};                 ///< the poles
    Vector3                m_centre{ 0.0f, 0.8f, 0.0f };     ///< the chest in the body's frame
    Matrix                 m_helmetAt = MatrixIdentity();    ///< the helmet
    Matrix                 m_gogglesAt = MatrixIdentity();   ///< the goggles
    Matrix                 m_neckAt = MatrixIdentity();      ///< the suit's collar (y along the neck, its length)
    AlpineKindE            m_kind = AlpineKindE::DOWNHILL;   ///< the skis' length, the poles, the chin guard
    Mesh                   m_ski = {};            ///< a ski: the base under the binding at the origin, the tip at +z
    Mesh                   m_plate = {};          ///< its plate, the binding, the boot's shell (not tinted)
    Mesh                   m_cuff = {};           ///< a boot's cuff (along +y from the ankle)
    Mesh                   m_poleBent = {};       ///< a downhill pole, bent round the body (from the grip down +y)
    Mesh                   m_poleStraight = {};   ///< a giant slalom pole
    Mesh                   m_goggles = {};        ///< the goggles' lens and frame
    Mesh                   m_chin = {};           ///< the slalom helmet's chin guard
    Mesh                   m_collar = {};         ///< the suit's collar up the neck (tinted with the suit)
    bool                   m_meshes = false;      ///< built
    Motion                 m_motion;              ///< the motion layer
    const Matrix          *m_racer = nullptr;     ///< update()'s ski frame, while it builds the body
    float                  m_plant[2] = {};       ///< the poles planted now (the hands keep their grips)
    bool                   m_pushing = false;     ///< a push out of the start now (the player's: shown at once)
    bool                   m_flying = false;      ///< in the air or falling (no skis on the snow)
    Tumble                 m_fall;                ///< the real fall
    bool                   m_falling = false;     ///< ... shown this frame
    Cheer                  m_cheer;               ///< the feelings after the run
    float                  m_cheerT = -1.0f;      ///< ... the moment shown this frame (s; below 0: none)
};

}   // namespace coldgold
