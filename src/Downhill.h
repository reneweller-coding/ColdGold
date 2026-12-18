/**
 * @file Downhill.h
 * @brief The downhill: a 3.4 to 4.4 km race course down a mountain (curves, steep pitches, jumps of 30 to 70 m), gates, nets,
 *        forest, a finish arena with a crowd; the racer carves on the edges (skidding costs speed), tucks for speed
 *        (and steers worse), flies over the crests; the skis leave tracks in the snow that stay from run to run.
 * @author Rene Weller
 */
#pragma once

#include "AlpinePose.h"
#include "AlpineVenue.h"
#include "Broadcast.h"
#include "Cue.h"
#include "Breath.h"
#include "VideoWall.h"
#include "Fans.h"
#include "Ghost.h"
#include "Jumper.h"
#include "LightBeams.h"
#include "MeshBuilder.h"
#include "Race.h"
#include "ReplayCam.h"
#include "Rng.h"
#include "Sideline.h"
#include "Snowfall.h"
#include "SnowFx.h"
#include "SpeedFeel.h"
#include "Sport.h"
#include "SuitDecal.h"

#include <string>
#include <vector>

namespace coldgold
{

struct TutorialS;
struct VerdictS;

/** @brief A downhill course: its line, its slope, its jumps, its light. */
struct CourseS
{
    const char        *m_name;      ///< shown name
    const char        *m_note;      ///< one line about it
    float              m_length;    ///< to the finish line (m)
    float              m_slope;     ///< mean slope (degrees)
    float              m_width;     ///< half width of the piste (m)
    float              m_amp[3];    ///< how far the line swings across (m), three waves
    float              m_per[3];    ///< their lengths (m)
    int                m_light;     ///< lightPreset()
    std::vector<float> m_jumps;     ///< where the crests are (m)
    unsigned           m_seed;      ///< forest and ground
    int                m_version = 1;       ///< changed courses get a new number: their records start anew
    const char        *m_noteEn = nullptr;  ///< the line in English
    const char        *m_resort = nullptr;  ///< the resort it lies in (Resort.h key): its panorama, village, trees, light; none: the classic look
    const char        *m_place = "";        ///< the picker's resort column of a classic course ("Hochalpen, AUT")
    float              m_gsLength = 1350.0f;   ///< the giant slalom on this mountain: its length (m)
    float              m_gsGap = 27.0f;        ///< ... the distance between its gates (m)
    float              m_gsCut = 4.5f;         ///< ... how much gentler than the downhill its slope is (degrees)
    float              m_gsSwing = 4.0f;       ///< ... how far its gates are set off the line (m, alternately left and right)

    /** @return the name the records and the ghost are kept under */
    std::string key() const { return m_version > 1 ? std::string( m_name ) + " #" + std::to_string( m_version ) : m_name; }
    /** @return the line about it in the language in use */
    const char *note() const;
};

/**
 * @brief The giant slalom on a downhill's mountain: its lower 1.35 km, flatter, no jumps, a gate every 26 m.
 * @param[in] downhill  the mountain's downhill
 * @return the course
 */
CourseS giantSlalomCourse( const CourseS &downhill );

/** @brief The downhill courses. */
const std::vector<CourseS> &downhillCourses();

/**
 * @brief The venue and coarse-human checks of the downhill and the giant slalom (AlpineCheck.cpp).
 * @param[in,out] v  the verdict
 */
void checkAlpineDownhill( VerdictS &v );

/**
 * @param[in] course  a course's number
 * @return its resort and nation for the place chooser's column ("Eagle Ridge, CAN")
 */
std::string downhillPlaceResort( int course );

/** @return the downhill's "Erste Schritte" (Tutorial.h) */
const TutorialS *downhillTutorial();

/** @return the giant slalom's "Erste Schritte" */
const TutorialS *giantTutorial();

/** @brief A gate: two flags the racer must pass between. */
struct GateS
{
    float m_x = 0.0f;     ///< along the course
    float m_z = 0.0f;     ///< its centre across
    bool  m_red = true;   ///< flag colour
    int   m_result = 0;   ///< 0 not yet, 1 passed, -1 missed
    float m_half = 5.0f;  ///< half its width (m)
};

/** @brief A point of a ski track. */
struct TrackS
{
    Vector3 m_left;    ///< left ski
    Vector3 m_right;   ///< right ski
    float   m_skid;    ///< 0 carved .. 1 skidded (a wider, rougher mark)
};

/** @brief The downhill. */
/** @brief A computer run down a course without a window (the check). */
struct DownhillRunS
{
    float m_length = 0.0f;     ///< start to finish (m along x)
    float m_time = 0.0f;       ///< the run's time with penalties (s)
    float m_penalty = 0.0f;    ///< seconds for missed gates
    int   m_gates = 0;         ///< gates on the course
    int   m_missed = 0;        ///< ... missed
    float m_topSpeed = 0.0f;   ///< m/s
    float m_splits[3] = {};    ///< split times (s)
    bool  m_finished = false;  ///< over the line
    bool  m_crashed = false;   ///< in the nets or fallen
    int   m_flights = 0;       ///< jumps flown (over 15 m)
    float m_longest = 0.0f;    ///< the longest flight (m)
    float m_hardest = 0.0f;    ///< the hardest landing: the speed into the slope (m/s)
    float m_drop = 0.0f;       ///< height from the start to the finish line (m)
    int   m_taps = 0;          ///< (a simulated human) the giant slalom's taps taken
    int   m_tapsGood = 0;      ///< ... in the good window
    int   m_edges = 0;         ///< (a simulated human) skis' edge chatters felt (see Downhill::rumbleEdge())
};

/**
 * @brief A simulated coarse human (the checks): he looks at the course every 0.07 s, acts a reaction time later (0.10 to
 *        0.15 s, with an error either way), holds the stick only to one side or the other and the tuck on or off - no fine
 *        stick work - and in the giant slalom taps each gate's beat.
 */
struct DownhillHumanS
{
    unsigned m_seed = 1;         ///< his randomness
    int      m_difficulty = 1;   ///< 0 beginner, 1 normal, 2 pro
    float    m_delayLo = 0.10f;  ///< the reaction time: from (s)
    float    m_delayHi = 0.15f;  ///< ... to
    float    m_error = 0.10f;    ///< timing error either way (s)
    float    m_miss = 0.04f;     ///< the share of the giant slalom's taps he forgets
    bool     m_idle = false;     ///< he does nothing at all after leaving the gate
};

class Downhill : public Sport
{
public:
    /**
     * @brief Lets the computer racer ski one run, without drawing anything (the check, the field's times).
     * @param[in]  course  which course
     * @param[out] ghost   if given: the run recorded (the ghost before the player has a best run)
     * @return the run
     */
    static DownhillRunS simulate( int course, Ghost *ghost = nullptr, bool giant = false );

    /**
     * @brief A simulated coarse human skis one run with the controls a player has (the line guide, the tuck, the giant
     *        slalom's taps), without drawing anything.
     * @param[in] course  which course
     * @param[in] giant   the giant slalom on this mountain
     * @param[in] human   his hands
     * @return the run
     */
    static DownhillRunS simulateHuman( int course, bool giant, const DownhillHumanS &human );

    /**
     * @brief Builds the course.
     * @param[in,out] c      what the game hands over
     * @param[in]     giant  the giant slalom on this mountain instead of the downhill
     */
    explicit Downhill( SportContextS &c, bool giant = false );
    ~Downhill() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    int  humanPlace( int human ) const override;
    int  fieldSize() const override { return static_cast<int>( m_race.field().size() ); }
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override { return m_race.podium(); }
    bool    finished() const override { return m_race.finished(); }

    /**
     * @param[in] name  a racer's shown name
     * @return the racer's start number (0: not in the field)
     */
    int bibOf( const std::string &name ) const;

private:
    /** @brief Where the run is. */
    enum class RunE
    {
        START,     ///< in the start house
        RACE,      ///< on the course
        FINISHED,  ///< over the line, braking
        CRASHED    ///< in the nets or fallen
    };

    int     m_index = 0;   ///< which course
    CourseS m_spec;        ///< the course

    // The course, sampled every metre along x.
    std::vector<float> m_y;     ///< height of the course
    std::vector<float> m_z;     ///< its centre across
    std::vector<float> m_hw;    ///< its half width
    std::vector<GateS> m_gates; ///< the gates
    float              m_finish = 2300.0f;   ///< the finish line (x)
    float              m_end = 2650.0f;      ///< the end of the finish area (x)

    // Scenery.
    Mesh              m_piste = {};    ///< the groomed course
    Mesh              m_sides = {};    ///< the snow beside it
    Mesh              m_far = {};      ///< the mountains around
    float             m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond them (Renderer::setPanorama())
    Mesh              m_trees = {};    ///< forest
    Mesh              m_props = {};    ///< nets, gates, start, finish
    Mesh              m_signs = {};    ///< the sponsors' boards and banners, the finish's, the flags (SurfaceE::SIGN)
    Mesh              m_lamps = {};    ///< floodlights (at night)
    const ResortS    *m_resort = nullptr;   ///< the resort the course lies in (null: a classic course)
    ResortDressing    m_dressFinish;   ///< the resort's village, lifts and forest round the finish arena
    ResortDressing    m_dressStart;    ///< ... and round the start
    int               m_quality = 1;   ///< the graphics setting the scenery was built for
    Vector3           m_zone{};        ///< where the floodlights reach (x from, x to, half width in z)
    std::vector<BeamS> m_beams;        ///< the floodlights' beams (drawn at night)
    Fans              m_fans;          ///< animated fans at the finish
    VideoWall            m_tv;            ///< the video wall, the TV cranes and cameramen, the photographers
    Sideline             m_sideline;      ///< the starter, the coaches, a flag marshal, a course worker
    std::vector<Vector3> m_fanSpots;   ///< where they stand

    // The racer.
    RunE    m_run = RunE::START;   ///< where the run is
    Vector3 m_pos{};               ///< feet
    Vector3 m_vel{};               ///< velocity
    float   m_yaw = 0.0f;          ///< heading (rad about y; 0 along +x)
    float   m_yawRate = 0.0f;      ///< how fast it turns
    float   m_tuck = 0.0f;         ///< 0 upright .. 1 tucked
    float   m_skid = 0.0f;         ///< how much the skis slide sideways (0..1)
    float   m_lean = 0.0f;         ///< roll into the turn (rad)
    bool    m_air = false;         ///< flying
    float   m_airTime = 0.0f;      ///< seconds in the air
    Vector3 m_skiUp{ 0, 1, 0 };    ///< the skis' up: the ground's normal, in the air turning towards the slope below
    float   m_takeoffX = 0.0f;     ///< where the last flight began (x)
    float   m_jumpLen = 0.0f;      ///< the last flight's length (m)
    float   m_jumpMsg = -1.0f;     ///< seconds the last flight's length has been shown (-1 none)
    int     m_flights = 0;         ///< flights over 15 m in this run
    float   m_longest = 0.0f;      ///< ... the longest (m)
    float   m_hardest = 0.0f;      ///< the hardest landing of this run (m/s into the slope)
    float   m_time = 0.0f;         ///< race time
    float   m_penalty = 0.0f;      ///< seconds added for missed gates
    float   m_runTime = 0.0f;      ///< seconds in the current run state
    float   m_maxSpeed = 0.0f;     ///< fastest (m/s)
    int     m_pushes = 0;          ///< skating pushes at the start
    float   m_sinceSkate = 1.0f;   ///< seconds since the last skating push (they come in a rhythm of about 0.6 s)
    float   m_splits[3] = {};      ///< split times of this run
    int     m_splitCount = 0;      ///< splits taken
    SplitBoard m_board{ 3 };       ///< the television's split banners (against the leader's pace)
    bool    m_boardReady = false;  ///< the leader's times at the points are set for this run
    float   m_splitShown = -1.0f;  ///< seconds the last split has been shown (-1 none)
    float   m_gateMsg = -1.0f;     ///< seconds a missed-gate message has been shown
    float   m_accum = 0.0f;        ///< physics time not stepped yet
    bool    m_newBest = false;     ///< the run was the best
    bool    m_giant = false;       ///< the giant slalom: tight gates, two runs
    int     m_runIndex = 0;        ///< the run on now (giant slalom: 0, 1)
    float   m_gatePenalty = 2.0f;  ///< seconds for a missed gate

    // The player's hands: what the controls ask of the skis (Downhill::controls()).
    float       m_help = 0.0f;                    ///< downhill: how much the line guide steers for the player (0 nothing .. 1 all)
    bool        m_autoTuck = false;               ///< downhill: he crouches by himself on the straights (the assist)
    int         m_gsAim = 0;                      ///< giant slalom: the gate the racer carves round now
    float       m_gsUntil = 9.0f;                 ///< ... seconds until the beat of the next gate (the cue's ring)
    CueVerdictE m_verdict = CueVerdictE::NONE;    ///< how the last tap came
    float       m_verdictAge = 9.0f;              ///< ... seconds ago
    int         m_taps = 0;                       ///< taps taken in this run
    int         m_tapsGood = 0;                   ///< ... perfect or good
    float       m_stickShown = 0.0f;              ///< the side the stick holds (the line's offset, for the HUD)
    float       m_edgeBuzz = 0.0f;                ///< the edges' chatter (for the pad)
    bool        m_tapAccepted = false;            ///< a tap was taken this frame (for the tutorial)
    bool        m_netWas = false;                 ///< the racer scraped along the net last frame
    float       m_previewX = 0.0f;                ///< --gate N in the demo: where the run begins (m)
    float       m_netBrush = 0.0f;                ///< seconds left of a scrape along the net (the beginner's help)
    bool    m_done = false;        ///< back to the menu
    float   m_cheer = 0.0f;        ///< the crowd's mood
    float   m_clock = 0.0f;        ///< seconds since the course was built

    // Tracks in the snow, kept from run to run.
    std::vector<TrackS> m_tracks;  ///< points of the tracks
    Mesh m_line = {};   ///< the computer's clean line down the course, a pale band on the snow (shown to beginners)
    Vector3             m_lastMark{};   ///< where the last point was set

    // Particles.
    struct SprayS
    {
        Vector3 m_pos;    ///< position
        Vector3 m_vel;    ///< velocity
        float   m_life;   ///< seconds left
    };
    std::vector<SprayS> m_spray;   ///< snow thrown up
    SnowFx              m_fx;      ///< the hockey stop's sheet of snow, the carving edges' spray (SnowFx.h)
    bool                m_stopThrown = false;   ///< this hockey stop has thrown its sheet
    Rng                 m_rng{ 4711 };   ///< randomness
    Breath              m_breath;        ///< the racer's breath in the cold
    float               m_breathEffort = 0.0f;   ///< how hard the racer breathes after the run (1 over the line)
    SuitSnow            m_suitSnow;      ///< the snow a fall has left on the racer's suit (until the next run)

    // View.
    Snowfall m_snowfall;       ///< flakes around the camera
    bool     m_startCam = false;   ///< the camera at the start is on
    Camera3D m_cam = {};       ///< the camera
    ChaseCam m_chase;          ///< its smoothing, lean and shake (SpeedFeel.h)

public:
    Camera3D *camera() override { return &m_cam; }
    int       activeHuman() const override { return m_human; }

private:
    Vector3  m_camPos{};       ///< smoothed position
    Vector3  m_camTarget{};    ///< smoothed target
    float    m_fov = 60.0f;    ///< smoothed field of view
    LightS   m_light;          ///< the light
    OutfitS  m_outfit;         ///< the racer's look
    int      m_design = 0;     ///< player one's look (0: the red of player one)

    // The race.
    Race     m_race;                 ///< the field, the players' turns, the standings

    bool m_event = false;       ///< one competition of the winter games
    bool m_oneRun = false;      ///< the party's short form: one run (the giant slalom's second is left out)
    bool m_eventOver = false;   ///< ... over, its result seen
    float    m_reference = 60.0f;    ///< the computer's clean run on this course (s)
    int      m_human = 0;            ///< the player racing now
    int      m_players = 1;          ///< one or two players
    int      m_difficulty = 1;       ///< the field's strength
    bool     m_female = false;       ///< women's or men's field
    Ghost    m_best;                 ///< the best run so far: the ghost
    Ghost    m_rec;                  ///< this run, recorded
    bool     m_ghostOn = true;       ///< the ghost comes along
    float    m_ghostGap = 0.0f;      ///< the gap to the ghost now (s; positive: behind)
    bool     m_ghostGapOk = false;   ///< ... known
    bool     m_ghostMine = false;    ///< the ghost is a player's best run (else the computer's)
    float    m_ownBest = 0.0f;       ///< the player's own best time here (0: none yet)
    std::string m_ghostFrom;         ///< the imported ghost raced against (its player; "" none: GhostShare.h)
    bool     m_wasAir = false;       ///< flying last frame (the landing's knock)

    // The racer's body (AlpinePose), the ghost's, and what they are posed from.
    AlpinePose m_pose;               ///< the racer
    AlpinePose m_ghostPose;          ///< the ghost alongside
    float      m_landed = 99.0f;     ///< seconds since the skis touched the snow again
    float      m_impact = 0.0f;      ///< ... how hard (0..1)
    float      m_brakeIn = 0.0f;     ///< the braking asked for this frame
    float      m_ghostAir = 0.0f;    ///< seconds the ghost has been in the air
    bool       m_closeup = false;    ///< --closeup: the camera close round the racer (to look at the motion)
    float      m_closeAngle = 0.0f;  ///< --angle: ... from a fixed side (degrees; 0: it orbits)
    bool       m_replayWas = false;  ///< the slow motion ran last frame (a change snaps the body)

    /** @brief The body's state at a moment of the run, for the slow motion. */
    struct PoseFrameS
    {
        float        m_t;   ///< the moment (m_clock)
        AlpineStateS m_s;   ///< the state
    };
    std::vector<PoseFrameS> m_poseTape;   ///< the run's body states for the replay (beside m_tape)

    /**
     * @brief What the racer's body is posed from now.
     * @return the state
     */
    AlpineStateS bodyState() const;

    // The replay.
    Ghost       m_tape;                 ///< this run for the replay (t: seconds since the course was built)
    bool        m_replay = false;       ///< the slow motion runs
    bool        m_replayShown = false;  ///< --replay: shown once
    float       m_replayT = 0.0f;       ///< its moment
    float       m_replayEnd = 0.0f;     ///< where it stops
    GhostFrameS m_replayFrame;          ///< the moment shown
    Camera3D    m_replayCam{};          ///< the television camera
    ReplayDirector m_director;          ///< the replay's cameras (the drone, the cable camera) and its super slow motion
    Vector3     m_replayAt{};           ///< the racer in the replay a frame ago
    Vector3     m_replayHead{ 1.0f, 0.0f, 0.0f };   ///< where the racer in the replay goes
    float       m_finishClock = -1.0f;  ///< the clock when the racer crossed the line (the replay's key moment)

    /**
     * @brief The slow motion: its moment and its camera.
     * @param[in] dt  seconds
     */
    void updateReplay( float dt );

    /** @brief A new race: a new field, the first player up. */
    void newRace();

    /**
     * @brief Dresses the racer of a player.
     * @param[in] human  the player
     */
    void dress( int human );

    /**
     * @brief The slope of the course in degrees (positive downhill) at a place.
     * @param[in] x  along
     * @return degrees
     */
    float slopeDegrees( float x ) const;

    /**
     * @brief Only the course and the physics, no meshes (simulate()).
     * @param[in] course  which course
     * @param[in] giant   its giant slalom
     */
    Downhill( int course, bool giant );

    /** @return the records' and ghosts' kind: "downhill" or "giant" */
    const char *kind() const { return m_giant ? "giant" : "downhill"; }
    std::string bestLine( const SettingsS &s ) const override;

    /** @brief Out of the start house: the gate opens with a first push. */
    void leaveStart();

    /** @brief A skating push near the start (at most six). */
    void skate();

    /**
     * @brief The computer racer: towards the next gate (or the line ahead), tucked where it runs straight.
     * @param[out] steer  steering
     * @param[out] tuck   tuck (0 or 1)
     * @param[out] brake  braking (giant slalom: a little speed off when too fast)
     */
    void autoPilot( float &steer, float &tuck, float &brake ) const;

    /**
     * @brief The assisted controls: what the player's hands ask (a side of the stick, the tuck held, the brake, a tap) becomes the
     *        skis' steering. Downhill: a guide holds the line of the piste, the stick chooses a side of it (towards the
     *        next gate) and steers directly the less, the more help there is; the tuck is held, or comes by itself on the
     *        straights (the assist). Giant slalom: the racer carves round the gates himself, a tap on the beat of each
     *        gate sets the next carve; the speed is taken off by itself.
     * @param[in]  stick  -1..1 the stick's side (left negative)
     * @param[in]  tuck   0..1 the tuck held
     * @param[in]  brake  0..1 the brake held
     * @param[in]  tap    the action button was pressed this frame (giant slalom: a tap)
     * @param[in]  dt     seconds
     * @param[out] steer  the steering for step()
     * @param[out] tuckOut  the tuck for step()
     * @param[out] brakeOut  the brake for step()
     */
    void controls( float stick, float tuck, float brake, bool tap, float dt, float &steer, float &tuckOut, float &brakeOut );

    /**
     * @brief Sets the help of a difficulty (and the assist's automatic tuck).
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro
     * @param[in] assisted    the assist is on (the option "Hilfen")
     */
    void configureHands( int difficulty, bool assisted );

    /** @return the next gate not passed yet (its number), or -1 */
    int nextGate() const;

    /** @brief Gates passed (a missed one costs two seconds) and split times. */
    void judgeGates();

    /** @brief Samples the course and places the gates. */
    void buildCourse();
    /** @brief Builds the scenery's meshes. */
    void buildMeshes();
    /** @brief Back to the start house. */
    void reset();

    /**
     * @brief One physics step.
     * @param[in] steer  -1..1
     * @param[in] tuck   0..1 wanted
     * @param[in] brake  0..1
     */
    void step( float steer, float tuck, float brake );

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

    /** @return the racer's model matrix */
    Matrix racerMatrix() const;

    /**
     * @brief Height of the course's line.
     * @param[in] x  along
     * @return y
     */
    float courseY( float x ) const;

    /**
     * @brief The course's centre across.
     * @param[in] x  along
     * @return z
     */
    float courseZ( float x ) const;

    /**
     * @brief The course's half width.
     * @param[in] x  along
     * @return metres
     */
    float halfWidth( float x ) const;

    /**
     * @brief The ground's height anywhere.
     * @param[in] x  along
     * @param[in] z  across
     * @return y
     */
    float height( float x, float z ) const;

    /**
     * @brief The ground's normal.
     * @param[in] x  along
     * @param[in] z  across
     * @return unit normal
     */
    Vector3 normal( float x, float z ) const;
};

/**
 * @brief A time as m:ss,hh.
 * @param[in] t  seconds
 * @return the text
 */
std::string raceTime( float t );

}   // namespace coldgold
