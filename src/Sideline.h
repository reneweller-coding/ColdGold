/**
 * @file Sideline.h
 * @brief Life at the edge ("Leben am Rand"): people beside the course who do something - the starter at the start who
 *        raises his arm through the countdown and drops it at the go, the coaches who clap and shout their athlete on
 *        (and throw up their arms at a good run), the course marshals waving big flags whose cloth flutters in the
 *        wind, the course workers side-slipping the slope on their skis between the runs with a rake over the
 *        shoulder.
 *
 * Each is the game's skinned body in an official's jacket and a beanie, posed from BodyPlan.h (no clips, a few
 * numbers a frame), turned towards the athlete; far from the camera they are not posed at all and beyond sight not
 * drawn. A sport places them once (never on the course, never between its key cameras and the athlete) and tells
 * them every frame where the athlete is and what happens.
 *
 * @author Rene Weller
 */
#pragma once

#include "BodyPlan.h"
#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief What a person at the edge does. */
enum class SidelineE
{
    STARTER,   ///< at the start: the arm up through the countdown, dropped at the go
    COACH,     ///< claps, shouts the athlete on, throws up the arms at a good run
    FLAG,      ///< waves a big flag
    WORKER,    ///< side-slips the slope on skis between the runs, a rake over the shoulder
    BENCH,     ///< the coach on the kiss and cry's bench, the athlete on the left beside: waits, then reacts
    SCOPE      ///< a coach bent to a spotting scope on its tripod (the biathlon range), looking where the shots go;
               ///< up and clapping at a clean series (m_excite above 0.8)
};

/** @brief What happens, for the people at the edge (each frame). */
struct SidelineCueS
{
    Vector3 m_focus{};          ///< where the athlete is (they turn to look)
    float   m_excite = 0.0f;    ///< 0 calm .. 1 the athlete passes, a good run (the coaches, the flags go wild)
    float   m_signal = -1.0f;   ///< the start: below 0 nothing, 0..1 the countdown, 1 and above the go (s since it)
    bool    m_between = true;   ///< between the runs: the workers side-slip
    Vector3 m_wind{ 1.0f, 0.0f, 0.0f };   ///< the wind (m/s; the flags' cloth)
    float   m_mood = 0.0f;   ///< the score (the bench's coach, m_signal its seconds since): -1 poor .. 1 great
};

/** @brief The people at the edge of one venue. */
class Sideline
{
public:
    Sideline() = default;
    Sideline( const Sideline & ) = delete;
    Sideline &operator=( const Sideline & ) = delete;
    ~Sideline();

    /** @brief Takes everybody away. */
    void clear() { m_people.clear(); }

    /**
     * @brief The surface they stand on (the workers slide on it).
     * @param[in] ground   its height at a point
     * @param[in] context  its data (kept)
     */
    void setGround( MotionGroundF ground, const void *context )
    {
        m_ground = ground;
        m_groundOf = context;
    }

    /**
     * @brief Places a person.
     * @param[in] kind    what they do
     * @param[in] at      where they stand (the feet; a worker's start at the top of their stretch)
     * @param[in] faceTo  where they look when nothing happens (a worker: the way down they side-slip)
     * @param[in] seed    their looks
     * @param[in] jacket  their jacket's colour (an official's, a team's)
     */
    void add( SidelineE kind, Vector3 at, Vector3 faceTo, unsigned seed, Color jacket );

    /**
     * @brief Moves them on.
     * @param[in] figure  the bodies
     * @param[in] cue     what happens
     * @param[in] camera  where the camera is (the far ones are left alone)
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, const SidelineCueS &cue, Vector3 camera, float dt );

    /**
     * @brief Draws those near enough to be seen.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /** @brief Frees the meshes. */
    void unload();

    /** @return how many people there are */
    int count() const { return static_cast<int>( m_people.size() ); }

private:
    /** @brief One person. */
    struct PersonS
    {
        SidelineE              m_kind = SidelineE::COACH;    ///< what they do
        Vector3                m_home{};                     ///< where they were placed
        Vector3                m_at{};                       ///< where they stand now (the feet)
        Vector3                m_rest{};                     ///< where they look at rest
        float                  m_yaw = 0.0f;                 ///< which way they face (rad about y, 0: +z)
        float                  m_phase = 0.0f;               ///< their own offset in time (s)
        float                  m_time = 0.0f;                ///< their clock (s)
        float                  m_slid = 0.0f;                ///< a worker: metres side-slipped
        int                    m_body = 0;                   ///< 0 male, 1 female
        Color                  m_jacket{};                   ///< the jacket
        Color                  m_trousers{};                 ///< the trousers
        Color                  m_hat{};                      ///< the beanie
        Color                  m_flag{};                     ///< a flag's colour ...
        Color                  m_flag2{};                    ///< ... its stripe
        bool                   m_near = false;               ///< posed this frame (near enough)
        bool                   m_seen = false;               ///< drawn (in sight)
        std::vector<Transform> m_pose;                       ///< the pose
        std::vector<Matrix>    m_bones;                      ///< its skin matrices
        Matrix                 m_world = MatrixIdentity();   ///< where it is drawn
        Matrix                 m_hatAt = MatrixIdentity();   ///< the beanie (the figure's frame)
        Matrix  m_stickAt = MatrixIdentity();                ///< a flag's stick, a rake (the figure's frame, along +y)
        Matrix  m_skiAt[2] = {};                             ///< a worker's skis (the figure's frame)
        Matrix  m_legAt[3] = {};                             ///< a scope's tripod legs (the figure's frame)
        bool    m_scoped = false;                            ///< ... the scope is set up (m_stickAt holds it)
        Vector3 m_clothAt[6][4]{};                           ///< a flag's cloth: its points (the figure's frame)
        Mesh    m_cloth = {};                                ///< ... as a mesh of its own (its points move every frame)
    };

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the surface's height there
     */
    float height( float x, float z ) const { return m_ground ? m_ground( m_groundOf, x, z ) : 0.0f; }

    /**
     * @brief The posture of one person now.
     * @param[in,out] p    the person (its clock, its place)
     * @param[in]     cue  what happens
     * @return the posture
     */
    BodyPlanS planOf( PersonS &p, const SidelineCueS &cue ) const;

    /** @brief Builds the meshes (once, with a window). */
    void build();

    std::vector<PersonS> m_people;               ///< everybody
    MotionGroundF        m_ground = nullptr;     ///< the surface
    const void          *m_groundOf = nullptr;   ///< ... its data
    Mesh                 m_stick = {};           ///< a stick (radius 1.5 cm, 1 m along +y from the origin)
    Mesh                 m_box = {};             ///< a unit cube about the origin
    Mesh                 m_beanie = {};          ///< a beanie (a half sphere)
    bool                 m_built = false;        ///< the meshes are built
};

}   // namespace coldgold
