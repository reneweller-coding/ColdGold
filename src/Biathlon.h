/**
 * @file Biathlon.h
 * @brief Biathlon as a super sprint: three laps of about 900 m, shooting prone after the first and standing after
 *        the second, a 75 m penalty loop for every miss.
 *
 * The athlete follows the track by himself; the player skates him in a rhythm: shifting the weight from ski to ski
 * (the stick or the arrows left and right in turn) pushes off with the other leg. A push timed when the glide runs out
 * gives most; one too early is wasted and drives the pulse up, one too late lets the speed fall: no hammering, a
 * rhythm (quicker uphill, slower when fast). The stick back is the tuck downhill. Too hard for too long and he goes
 * sour. At the range the scope shows the five targets; the crosshair sways with the pulse, holding the breath calms it
 * for a few seconds.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biathlete.h"
#include "Breath.h"
#include "VideoWall.h"
#include "Cue.h"
#include "Fans.h"
#include "ResortDress.h"
#include "MeshBuilder.h"
#include "Race.h"
#include "Rng.h"
#include "Snowfall.h"
#include "Sport.h"
#include "Training.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief A biathlon venue. */
struct BiathlonVenueS
{
    const char *m_name;     ///< shown name
    const char *m_note;     ///< one line about it
    const char *m_noteEn;   ///< ... in English
    int         m_light;    ///< lightPreset()
    unsigned    m_seed;     ///< the course's shape, forest, crowd
    float       m_hills;    ///< how high the climbs go (m)
    const char *m_resort = nullptr;   ///< the Nordic combined's venues: the resort of the pool the loop lies in (null: the classic look)

    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @brief The biathlon venues. */
const std::vector<BiathlonVenueS> &biathlonVenues();

/** @brief A computer race without a window (the check, the field's times). */
struct BiathlonRunS
{
    float m_lap = 0.0f;        ///< one lap (m)
    float m_climb = 0.0f;      ///< metres climbed per lap
    float m_maxGrade = 0.0f;   ///< the steepest metre (rise over run)
    float m_time = 0.0f;       ///< the race's time (s, clean shooting)
    float m_ski = 0.0f;        ///< of it on the skis
    float m_maxPulse = 0.0f;   ///< the highest pulse
    float m_meanSpeed = 0.0f;  ///< on the skis (m/s)
    bool  m_finished = false;  ///< over the line
    float m_snowAbove = 0.0f;  ///< with geometry: the most the snow rises above the groomed track (m)
    float m_minRadius = 0.0f;  ///< with geometry: the tightest bend (m)
    float m_crossing = 0.0f;   ///< with geometry: the closest the lap comes to a stadium banner off the straight (m)
    int   m_strokes = 0;       ///< a simulated human's pushes
    int   m_onBeat = 0;        ///< ... of them in the green window
    float m_sourTime = 0.0f;   ///< ... seconds he was gone sour
};

/** @brief A simulated coarse human on the cross-country loop (the check): pushes where the ring closes, a little off. */
struct BiathlonHumanS
{
    int      m_difficulty = 1;      ///< 0 beginner, 1 normal, 2 pro (the timing window)
    unsigned m_seed = 1;            ///< his luck
    bool     m_idle = false;        ///< he does nothing at all
    bool     m_assist = false;      ///< the game picks the side of each push (the option "Hilfen" on the beginner's difficulty)
    float    m_error = 0.12f;       ///< how far off the beat he is at the worst (s)
};

/** @brief Biathlon. */
class Biathlon : public Sport
{
public:
    /**
     * @brief The computer athlete's race (clean shooting), without drawing anything.
     * @param[in] venue     which venue
     * @param[in] geometry  also the snow under the track and the bends (slower)
     * @param[in] nordic    the Nordic combined's race (whole laps, no range)
     * @param[in] own       a venue of its own (the Nordic combined's, see JumpVenue.h) instead of the numbered one
     * @return the race
     */
    static BiathlonRunS simulate( int venue, bool geometry = false, bool nordic = false, const BiathlonVenueS *own = nullptr );

    /**
     * @brief The Nordic combined's race run by a simulated coarse human, without drawing anything: pushes on the beat,
     *        0.12 s off at the worst, one side after the other, no tuck, a little calmer when the pulse is high.
     * @param[in] venue  the loop (see JumpVenue.h)
     * @param[in] human  who he is
     * @return the race
     */
    static BiathlonRunS simulateHuman( const BiathlonVenueS &venue, const BiathlonHumanS &human );

    /**
     * @brief The pace the Nordic combined's field is set from: the loop run by a skier who pushes within 0.12 s of the beat,
     *        divided by the middle of the field's spread, so that such a skier lands mid-field (the computer's own clean race
     *        runs no rhythm and is slower than anyone who keeps one).
     * @param[in] venue       the loop
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro (the field's spread and the timing window)
     * @return the reference time (s)
     */
    static float nordicReference( const BiathlonVenueS &venue, int difficulty );

    /**
     * @brief Builds the venue.
     * @param[in,out] c  what the game hands over
     */
    explicit Biathlon( SportContextS &c );
    ~Biathlon() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    int  humanPlace( int human ) const override;
    int  fieldSize() const override { return static_cast<int>( m_race.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override { return m_race.podium(); }
    bool    finished() const override { return m_race.finished(); }

private:
    /** @brief Where the race is. */
    enum class PhaseE
    {
        START,     ///< at the start line
        SKI,       ///< on the lap
        ARRIVE,    ///< off the track onto the mat
        SHOOT,     ///< five shots
        LOOP,      ///< penalty loops
        RETURN,    ///< back onto the track
        FINISHED   ///< over the line
    };

    /** @brief A metre of the track. */
    struct PointS
    {
        Vector3 m_pos{};          ///< the middle of the track
        Vector3 m_fwd{};          ///< along it (level)
        float   m_grade = 0.0f;   ///< rise over run
    };

    int             m_index = 0;       ///< which venue
    BiathlonVenueS  m_spec{};          ///< the venue
    std::vector<PointS> m_lap;         ///< every metre of the lap (closed)
    std::vector<PointS> m_loop;        ///< every metre of the penalty loop (closed)
    float           m_lapLength = 900.0f;   ///< the lap (m)
    float           m_rangeAt = 860.0f;     ///< where the athletes leave the lap for the range
    float           m_rejoinAt = 885.0f;    ///< where they come back onto it
    Vector3         m_mat{};           ///< the player's mat
    Vector3         m_plates{};        ///< his target plate (50 m ahead of the mat)
    float           m_groundY = 0.0f;  ///< the stadium's height
    float           m_half = 63.0f;    ///< the stadium straight's half length (m)

    // The snow: heights on a grid (the mesh is made of it, ground() reads it the same way).
    std::vector<float> m_hf;           ///< heights, row by row (z), each row along x
    float           m_hfX0 = 0.0f;     ///< the grid's first x
    float           m_hfZ0 = 0.0f;     ///< ... first z
    float           m_hfCell = 2.5f;   ///< its spacing (m)
    int             m_hfNx = 0;        ///< points along x
    int             m_hfNz = 0;        ///< ... along z

    // Scenery.
    Mesh     m_ground = {};    ///< snow
    Mesh     m_track = {};     ///< the groomed lap and the penalty loop
    Mesh     m_trees = {};     ///< forest
    Mesh     m_stadium = {};   ///< stands, range, mats, target wall, start arch, fences
    Mesh     m_signs = {};     ///< the sponsors' boards along the straight, the arch's banners (SurfaceE::SIGN)
    Mesh     m_lamps = {};     ///< floodlights (at night)
    Mesh     m_disc = {};      ///< a target (a flat disc)
    Mesh     m_ski = {};       ///< a ski
    Mesh     m_pole = {};      ///< a pole (along -y from the fist)
    Mesh     m_rifle = {};     ///< the rifle (along +z from the butt plate)
    Mesh     m_strap = {};     ///< the sling (stretched between two points)
    Vector3  m_zone{};         ///< where the floodlights reach
    Fans     m_fans;           ///< animated fans in the stadium
    ResortDressing m_dress;    ///< the Nordic combined's resort: village, lifts and forest round the loop
    const ResortS *m_resort = nullptr;   ///< ... the resort (null: the classic forest)
    int            m_gfx = 2;            ///< the graphics level it was built for
    VideoWall m_tv;             ///< the video wall, the TV cranes and cameramen, the photographers
    Snowfall m_snowfall;       ///< flakes around the camera
    LightS   m_light;          ///< the light

    // The athlete.
    PhaseE  m_phase = PhaseE::START;   ///< where the race is
    int     m_lapNo = 0;               ///< 0, 1, 2
    float   m_s = 0.0f;                ///< metres along the lap (or the loop)
    float   m_v = 0.0f;                ///< speed (m/s)
    float   m_pulse = 75.0f;           ///< heart rate (bpm)
    Breath  m_breathClouds;            ///< the breath clouds in the cold
    bool    m_sour = false;            ///< over the limit: weak until the pulse comes down
    float   m_effort = 0.0f;           ///< the work of the last seconds over full power (0 .. 1)
    float   m_sinceStroke = 1.0f;      ///< seconds since the last push-off
    int     m_side = 0;                ///< the ski the weight went onto last: -1 left, +1 right (0 none yet)
    int     m_strokes = 0;             ///< push-offs so far (the figure starts a stride with each)
    int     m_stickSide = 0;           ///< where the stick is: -1 left, +1 right, 0 middle
    float   m_quality = 0.0f;          ///< how well the last push was timed (0 .. 1)
    int     m_timing = 0;              ///< the last push: 0 on the beat, -1 early, 1 late, 2 the same ski twice
    float   m_flow = 0.0f;             ///< the rhythm held: good pushes in a row raise it (0 .. 1)
    float   m_power = 0.0f;            ///< the pushes' work, fading (W)
    float   m_push = 0.0f;             ///< the push's force now (N), fading
    float   m_strokeFlash = -1.0f;     ///< seconds since the last push (the HUD's flash)
    float   m_window = 0.14f;          ///< how exact the timing must be (s, by the difficulty)
    CueVerdictE m_cueStroke = CueVerdictE::NONE;   ///< how the last push met the beat (the word shown in the Nordic combined)
    bool    m_windowFelt = false;      ///< the pad has ticked for the window open now (once a stride)
    bool    m_closeup = false;         ///< --closeup: the camera close beside the athlete
    bool    m_tuck = false;            ///< downhill tuck
    float   m_time = 0.0f;             ///< the race clock
    float   m_phaseTime = 0.0f;        ///< seconds in the phase
    float   m_maxPulse = 0.0f;         ///< the race's highest pulse
    int     m_stage = 0;               ///< the shooting: 0 prone, 1 standing
    int     m_shots = 0;               ///< shots fired at this stage
    bool    m_hit[5] = {};             ///< the targets down
    int     m_misses = 0;              ///< misses in the race
    int     m_loopsLeft = 0;           ///< penalty loops still to ski
    Vector2 m_aim{};                   ///< where the rifle points on the plate (mm, from its middle; y up)
    Vector2 m_sway{};                  ///< the crosshair's sway now (mm)
    float   m_breath = 0.0f;           ///< seconds the breath has been held
    float   m_breathRest = 0.0f;       ///< seconds until the next breath can be held
    float   m_shotWait = 0.0f;         ///< seconds until the next shot
    bool    m_triggerArmed = true;     ///< the right trigger has come back below half since its last shot
    float   m_aiTimer = 0.0f;          ///< the computer's time on a target
    float   m_ready = 2.75f;           ///< seconds at the mat before the rifle is at the cheek (getting down)
    float   m_upAt = -1.0f;            ///< the phase's time when he got up from the mat (-1 not yet)
    float   m_onMat = 0.0f;            ///< how far the figure is lifted onto the mat's top (m)
    Vector3 m_pos{};                   ///< the athlete's feet
    float   m_yaw = 0.0f;              ///< his heading
    Vector3 m_from{}, m_to{};          ///< a transfer (onto the mat, back onto the track)
    float   m_flash = -1.0f;           ///< seconds since the last shot (the muzzle and the result)
    bool    m_lastHit = false;         ///< it hit
    float   m_cheer = 0.0f;            ///< the crowd's mood

    // The athlete's figure.
    int       m_body = 0;                        ///< 0 male, 1 female
    Biathlete m_athlete;                         ///< the pose, the skis, the poles, the rifle
    Color     m_suit = { 30, 90, 210, 255 };     ///< the race suit

    // The race.
    Race  m_race;                  ///< the field and the turns

    bool m_event = false;       ///< one competition of the winter games
    bool m_eventOver = false;   ///< ... over, its result seen
    float m_reference = 420.0f;    ///< the computer's clean race (s)
    int   m_human = 0;             ///< the player racing now
    int   m_players = 1;           ///< one or two
    int   m_difficulty = 1;        ///< the field's strength
    bool  m_female = false;        ///< women's or men's field
    bool  m_demo = false;          ///< the computer races
    bool  m_nordic = false;        ///< the Nordic combined's race: no shooting, a pursuit start
    int   m_design = 0;            ///< player one's look
    NordicS m_pursuit;             ///< its starting order
    bool  m_newBest = false;       ///< the race was the best

    // The training drill: only a stage at the range, ten times (prone and standing in turn); the hits after each.
    bool        m_drill = false;       ///< the drill runs instead of the race
    DrillSeries m_drillSeries;         ///< its tries
    float       m_drillLook = -1.0f;   ///< seconds the last stage's hits have been shown (-1: the stage runs)
    float       m_lastShotAt = 0.0f;   ///< the race clock at the last shot (the drill: the stage's time)

    // View.
    Camera3D m_cam = {};      ///< the camera

public:
    Camera3D *camera() override { return &m_cam; }

private:
    Vector3  m_camPos{};      ///< smoothed position
    Vector3  m_camTarget{};   ///< smoothed target
    float    m_fov = 60.0f;   ///< smoothed field of view
    float    m_clock = 0.0f;  ///< seconds since built
    bool     m_done = false;  ///< back to the menu
    Rng      m_rng{ 2024 };   ///< randomness

    /**
     * @brief Only the course and the athlete's physics (simulate()).
     * @param[in] venue  which venue
     */
    explicit Biathlon( int venue );

    /**
     * @brief Only the course and the athlete's physics of a venue that is not in the list (the Nordic combined's).
     * @param[in] spec  the venue
     */
    explicit Biathlon( const BiathlonVenueS &spec );

    /** @brief Lays out the lap, the penalty loop and the stadium. */
    void buildCourse();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /** @brief A new race: a new field, the first player up. */
    void newRace();
    /** @brief The athlete at the start line. */
    void reset();
    /** @brief The drill's next stage: on the mat at once, the pulse of an arrival, prone or standing in turn. */
    void drillStage();

    /**
     * @param[in] s  metres along the lap (wraps)
     * @return the track there
     */
    PointS at( float s ) const;
    /**
     * @param[in] s  metres along the penalty loop (wraps)
     * @return the loop there
     */
    PointS atLoop( float s ) const;
    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the snow's height there
     */
    float ground( float x, float z ) const;
    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return how far the point is outside the stadium's level ground (0 inside; m)
     */
    float outsideStadium( float x, float z ) const;
    /** @brief The snow's height grid: level in the stadium, exactly under the track along it, hills away from it. */
    void buildTerrain();

    /** @return when the next push should come after the last (s): quicker uphill and when slow */
    float beat() const;

    /**
     * @brief A push-off: the weight onto one ski, the other leg pushes; what it gives depends on its timing.
     * @param[in] side  the ski the weight goes onto: -1 left, +1 right
     */
    void stroke( int side );

    /**
     * @brief One physics step on the skis: the push fading, gravity along the slope, friction, the air; the heart.
     * @param[in] tuck   the downhill tuck
     * @param[in] grade  the slope (rise over run)
     * @param[in] dt     seconds
     */
    void ski( bool tuck, float grade, float dt );

    /**
     * @brief The computer's rhythm: a push on the beat (a little later when the pulse is high, calmer before the
     *        range), the tuck downhill.
     * @param[out] push  push now
     * @param[out] side  onto which ski
     * @param[out] tuck  the tuck
     */
    void autoSki( bool &push, int &side, bool &tuck ) const;

    /** @return the distance to the next shooting or to the finish (m) */
    float toGo() const;
    /** @return the hit radius of the stage (mm) */
    float hitRadius() const { return m_stage == 0 ? 22.5f : 57.5f; }
    /**
     * @param[in] i  a target
     * @return its middle on the plate (mm)
     */
    static Vector2 target( int i ) { return { ( i - 2 ) * 125.0f, 0.0f }; }

    /**
     * @brief Fires a shot at the crosshair.
     * @param[in] c  what the game hands over (sound, pad)
     */
    void fire( SportContextS &c );

    /**
     * @brief Poses the athlete: skating, the tuck, prone or standing at the range, standing at the finish.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds
     */
    void updateAthlete( const Figure &figure, float dt );

    /**
     * @brief The camera follows.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );

    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );

    /**
     * @brief The scope at the range: the plate, the five targets, the swaying crosshair.
     * @param[in,out] c      what the game hands over
     * @param[in]     inset  small in a corner (the close camera: the athlete stays in sight)
     */
    void drawScope( SportContextS &c, bool inset );

    /** @return the scope is up: the rifle at the cheek, the shots not yet over */
    bool scopeUp() const;

    /** @return seconds getting up from the mat takes (prone longer) */
    float upTime() const;
};

}   // namespace coldgold
