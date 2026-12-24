/**
 * @file SlalomSlope.h
 * @brief A slalom slope: the ground (a steep, short slope of 160 to 220 m of height for the slalom, a shorter one with
 *        two courses side by side for the parallel slalom), the course setting (single hinged poles in red and blue:
 *        open gates, delays, hairpins and flushes, a new setting for each run), the poles that flex away when a racer
 *        knocks them and spring back, and the scenery: piste, forest, start house, finish arena, the crowd, at night
 *        the floodlights.
 *
 * The slope runs down along +x, z goes across (+z is a racer's right), y is up, as on the downhill's mountain.
 *
 * @author Rene Weller
 */
#pragma once

#include "AlpineVenue.h"
#include "LightBeams.h"
#include "VideoWall.h"
#include "Fans.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "Sideline.h"
#include "Rng.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief A slope: its profile, its light, its crowd. */
struct SlopeSpecS
{
    const char *m_name;          ///< shown name
    const char *m_note;          ///< one line about it, German
    const char *m_noteEn;        ///< ... English
    float       m_drop;          ///< height from the start to the finish line (m)
    float       m_slope;         ///< mean steepness (degrees)
    float       m_pitch;         ///< the steep pitch: this much steeper (degrees)
    float       m_pitchAt;       ///< ... its middle (share of the course)
    float       m_width;         ///< half width of the piste (m)
    float       m_swing;         ///< how far the slope's line swings across (m)
    int         m_light;         ///< its own light (WeatherE)
    float       m_crowd;         ///< 0 a few spectators .. 1 a night slalom's arena
    unsigned    m_seed;          ///< ground, forest, course setting
    int         m_version = 1;   ///< changed slopes get a new number: their records start anew
    const char *m_resort = nullptr;   ///< the resort it lies in (Resort.h key): panorama, village, trees, snow; none: the classic look
    const char *m_place = "";         ///< the picker's resort column of a classic slope

    /** @return the name the records and the ghosts are kept under */
    std::string key() const
    {
        return m_version > 1 ? std::string( m_name ) + " #" + std::to_string( m_version ) : m_name;
    }
    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @return the slalom's slopes: a classic one, a steep one, the night slalom, a gentle one */
const std::vector<SlopeSpecS> &slalomSlopes();

/** @return the parallel slalom's slopes */
const std::vector<SlopeSpecS> &parallelSlopes();

/** @brief What a gate belongs to. */
enum class FigureE : int
{
    OPEN = 0,      ///< an open gate: the poles across the slope
    DELAY = 1,     ///< an open gate far out: a longer, rounder turn that breaks the rhythm
    HAIRPIN = 2,   ///< two closed gates in a row
    FLUSH = 3      ///< three or four closed gates in a row (a vertical)
};

/** @brief A gate: two poles of one colour; the racer passes between them. */
struct SlalomGateS
{
    Vector2 m_a{};              ///< the turning pole (open gate) or the upper pole (closed gate): x along, y across
    Vector2 m_b{};              ///< the outside pole (open gate) or the lower pole (closed gate)
    int     m_side = 1;         ///< open: the side of the turning pole the racer passes (+1 its +z side); closed:
                                ///< the way the racer crosses it (+1 towards +z)
    bool    m_closed = false;   ///< a closed (vertical) gate: the poles one above the other
    bool    m_red = true;       ///< the poles' colour
    FigureE m_figure = FigureE::OPEN;   ///< what it belongs to
    int     m_pole = 0;                 ///< its first pole in the slope's list (the second follows)
};

/** @brief A turn of the course: where the line swings out round a pole and back. */
struct TurnS
{
    float   m_x = 0.0f;       ///< the turn's apex along the slope
    Vector2 m_pole{};         ///< the pole it goes round (x, z)
    int     m_dir = 1;        ///< which way the racer turns there (+1 right, -1 left)
    float   m_edgeX = 0.0f;   ///< where the computer sets its edge for it (the pulse; 0 not known)
    int     m_gate = 0;       ///< the gate at it, or the closed gate before it
};

/** @brief A slalom pole on its spring hinge. */
struct PoleS
{
    Vector3 m_base{};       ///< where it stands in the snow
    Vector2 m_tilt{};       ///< how far it leans (rad; the direction along x and z)
    Vector2 m_spin{};       ///< how fast it swings (rad/s)
    bool    m_red = true;   ///< its colour
    int     m_lane = 0;     ///< its course (the parallel slalom has two)
};

/** @brief A slope with its courses and its scenery. */
class SlalomSlope
{
public:
    SlalomSlope() = default;
    SlalomSlope( const SlalomSlope & ) = delete;
    SlalomSlope &operator=( const SlalomSlope & ) = delete;
    ~SlalomSlope();

    /**
     * @brief Samples the ground and sets the courses.
     * @param[in] spec      the slope
     * @param[in] parallel  two courses side by side (the parallel slalom)
     * @param[in] run       the course setting (each run has its own: 0, 1)
     * @param[in] meshes    the scenery too (not for the checks)
     * @param[in] quality   the graphics setting the scenery is built for (0..2)
     */
    void build( const SlopeSpecS &spec, bool parallel, int run, bool meshes, int quality = 1 );

    /**
     * @brief Another course setting on the same slope (the second run): gates, poles, the computer's line.
     * @param[in] run  0, 1
     */
    void setRun( int run );

    /** @return the slope */
    const SlopeSpecS &spec() const { return m_spec; }
    /** @return two courses side by side */
    bool parallel() const { return m_parallel; }
    /** @return the course setting in use */
    int run() const { return m_run; }
    /** @return how many courses (1, or 2 side by side) */
    int lanes() const { return m_parallel ? 2 : 1; }
    /**
     * @param[in] lane  a course
     * @return its middle across, from the slope's line (m)
     */
    float laneOffset( int lane ) const { return m_parallel ? ( lane == 0 ? -LaneGap : LaneGap ) : 0.0f; }
    /** @return the finish line (x) */
    float finish() const { return m_finish; }
    /** @return the end of the finish area (x) */
    float end() const { return m_end; }
    /** @return the height from the start to the finish line (m) */
    float drop() const { return courseY( 0.0f ) - courseY( m_finish ); }

    /**
     * @param[in] x  along
     * @return the height of the slope's line
     */
    float courseY( float x ) const;
    /**
     * @param[in] x  along
     * @return the slope's line across
     */
    float courseZ( float x ) const;
    /**
     * @param[in] x  along
     * @return the piste's half width
     */
    float halfWidth( float x ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the ground's height
     */
    float height( float x, float z ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the ground's normal
     */
    Vector3 normal( float x, float z ) const;
    /**
     * @param[in] x  along
     * @return the steepness of the slope's line there (degrees)
     */
    float steepness( float x ) const { return slopeDegrees( x ); }

    /**
     * @param[in] lane  a course
     * @return its gates, from the top
     */
    const std::vector<SlalomGateS> &gates( int lane ) const { return m_gates[lane]; }
    /**
     * @param[in] lane  a course
     * @return its turns, from the top
     */
    const std::vector<TurnS> &turns( int lane ) const { return m_turns[lane]; }
    /**
     * @param[in] lane  a course
     * @return its turns, to set the computer's edges into them
     */
    std::vector<TurnS> &turns( int lane ) { return m_turns[lane]; }
    /**
     * @brief The computer's line: it swings out to each turn's apex and back, a half cosine between them.
     * @param[in] lane  a course
     * @param[in] x     along
     * @return across
     */
    float lineZ( int lane, float x ) const;
    /**
     * @param[in] lane  a course
     * @return the line's extremes (x, z): the start, one for each turn in order, then past the finish
     */
    const std::vector<Vector2> &line( int lane ) const { return m_line[lane]; }

    /** @return the poles of all courses */
    std::vector<PoleS> &poles() { return m_poles; }
    /** @return the poles of all courses */
    const std::vector<PoleS> &poles() const { return m_poles; }
    /**
     * @brief A racer knocks a pole: it flexes away on its hinge.
     * @param[in] pole      which
     * @param[in] dir       which way (x, z; normalized)
     * @param[in] strength  how hard (rad/s)
     */
    void knock( int pole, Vector2 dir, float strength );
    /**
     * @brief The poles swing back on their springs.
     * @param[in] dt  seconds
     */
    void updatePoles( float dt );
    /** @brief All poles upright and still (after a run without a window). */
    void restPoles()
    {
        for ( PoleS &p : m_poles ) p.m_tilt = p.m_spin = { 0.0f, 0.0f };
    }

    /**
     * @brief The fans at the finish and the start.
     * @param[in] figure  the bodies
     * @param[in] cheer   the crowd's mood
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void updateFans( const Figure &figure, float cheer, Vector3 camera, float dt )
    {
        m_fans.update( figure, cheer, camera, dt );
    }

    /** @brief A Mexican wave through the stands (a record, a new leader, a close decision; Fans::wave()). */
    void waveFans() { m_fans.wave(); }

    /**
     * @brief The people at the edge (Sideline.h): the starter and a coach at the start, coaches at the finish, a flag
     *        marshal beside the slope, a course worker side-slipping between the runs.
     * @param[in] figure  the bodies
     * @param[in] focus   where the racer is
     * @param[in] excite  0 calm .. 1 the racer comes past, a good run
     * @param[in] signal  the start: below 0 nothing, 0..1 the countdown, 1 and above the go (s since it)
     * @param[in] between between the runs (the worker side-slips)
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void updatePeople( const Figure &figure, Vector3 focus, float excite, float signal, bool between, Vector3 camera,
                       float dt );

    // (They are drawn with the scenery's fans: drawScenery().)

    /**
     * @brief Draws the ground and the scenery (not the poles).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the fans' bodies
     * @param[in]     fans    the animated fans too
     */
    void drawScenery( Renderer &r, const Figure &figure, bool fans ) const;
    /**
     * @brief Draws the poles in a stretch of the slope.
     * @param[in,out] r   the renderer
     * @param[in]     x0  from
     * @param[in]     x1  to
     */
    void drawPoles( Renderer &r, float x0, float x1 ) const;

    /** @return the TV: the video wall, the crane, the crews (the sport captures the wall's picture before a frame) */
    VideoWall &tv() { return m_tv; }
    /**
     * @brief The floodlights' light for the frame (at night; else it does nothing).
     * @param[in,out] r  the renderer
     */
    void setLamps( Renderer &r ) const;
    /** @return the floodlights' beams (at night; else none) */
    const std::vector<BeamS> &floods() const { return m_floods; }
    /**
     * @brief The mountains painted beyond the valley for the frame (before the shadow pass): each slope its own.
     * @param[in,out] r  the renderer
     */
    void setPanorama( Renderer &r ) const;
    /** @return its floodlights are on */
    bool night() const { return m_spec.m_light == W_NIGHT; }
    /** @return the resort the slope lies in, or null (a classic slope) */
    const ResortS *resortOf() const { return alpineResort( m_spec.m_resort ); }

    /** @brief Where the courses lie apart in the parallel slalom: each course's middle from the slope's line (m). */
    static constexpr float LaneGap = 6.5f;

private:
    SlopeSpecS m_spec{};             ///< the slope
    bool       m_parallel = false;   ///< two courses
    int        m_run = 0;            ///< the course setting
    float      m_finish = 500.0f;    ///< the finish line (x)
    float      m_end = 600.0f;       ///< the end of the finish area (x)

    // The ground, sampled every metre along x.
    std::vector<float> m_y;    ///< height of the slope's line
    std::vector<float> m_z;    ///< the line across
    std::vector<float> m_hw;   ///< the piste's half width

    // The courses.
    std::vector<SlalomGateS> m_gates[2];   ///< each course's gates
    std::vector<TurnS>       m_turns[2];   ///< each course's turns
    std::vector<Vector2>     m_line[2];    ///< the computer's line: its extremes (x, z), from the start to the finish
    std::vector<PoleS>       m_poles;      ///< all poles

    // The scenery.
    bool    m_meshes = false;   ///< built
    Mesh    m_piste = {};       ///< the groomed piste
    Mesh    m_sides = {};       ///< the snow beside it
    Mesh    m_far = {};         ///< the mountains around
    Mesh    m_trees = {};       ///< forest
    Mesh    m_props = {};       ///< fences, start house, finish arch, stands, masts
    Mesh    m_signs = {};       ///< the sponsors' boards, the start's and the finish's banners, flags (SIGN)
    Mesh    m_lamps = {};       ///< floodlights and flares (glowing)
    std::vector<BeamS> m_floods;   ///< the floodlights' beams
    Mesh    m_pole = {};        ///< one slalom pole on its hinge (white: tinted)
    Fans    m_fans;             ///< the crowd
    Sideline m_people;          ///< the people at the edge
    VideoWall m_tv;             ///< the video wall, the TV crane and cameramen, the photographers
    Vector3 m_zone{};           ///< the floodlights' reach (x from, x to, half width)
    float   m_panoramaY = 0.0f;   ///< the painted mountains' foot (setPanorama())
    const ResortS *m_resortS = nullptr;   ///< the resort it lies in (null: classic)
    ResortDressing m_dress;               ///< the resort's village, lifts and forest round the finish arena
    int            m_quality = 1;         ///< the graphics setting the scenery was built for

    /**
     * @param[in] x  along
     * @return the slope's steepness (degrees, positive downhill)
     */
    float slopeDegrees( float x ) const;
    /** @brief Samples the ground (the finish found so that the drop is the slope's). */
    void sample();
    /**
     * @brief Sets a course.
     * @param[in] lane  which (the parallel slalom's two get the same setting, moved apart)
     */
    void setCourse( int lane );
    /** @brief Builds the scenery's meshes. */
    void buildMeshes();
    /** @brief Places the people at the edge (with the meshes). */
    void placePeople();
    /** @brief Frees them. */
    void unloadMeshes();
};

}   // namespace coldgold
