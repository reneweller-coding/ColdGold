/**
 * @file Bob.h
 * @brief The bobsleigh: an ice channel of 1.5 km down a wooded mountain with banked curves; the push start (press the
 *        button again and again), the ride on the curved ice (the bob climbs the outer wall as far as its speed
 *        pushes it; the pilot steers the line, a rocking bob skids and loses time, too high over the lip it tips
 *        over), two runs against the clock.
 * @author Rene Weller
 */
#pragma once

#include "BobCrew.h"
#include "Broadcast.h"
#include "Cue.h"
#include "ResortDress.h"
#include "SpeedFeel.h"
#include "VideoWall.h"
#include "Fans.h"
#include "Ghost.h"
#include "MeshBuilder.h"
#include "Motion.h"
#include "Sideline.h"
#include "Tumble.h"
#include "Race.h"
#include "Rng.h"
#include "ReplayCam.h"
#include "Snowfall.h"
#include "SnowFx.h"
#include "Sport.h"
#include "Training.h"

#include <algorithm>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief A bob track: its layout (straights and curves), its slope, its light. */
struct BobTrackS
{
    const char          *m_name;     ///< shown name
    const char          *m_note;     ///< one line about it
    std::vector<Vector3> m_layout;   ///< pieces: (straight length, curve radius, curve turn in degrees)
    float                m_grade;    ///< mean slope (rise over run)
    int                  m_light;    ///< lightPreset()
    unsigned             m_seed;     ///< forest and ground
    int                  m_version = 1;      ///< changed tracks get a new number: their records start anew
    const char          *m_noteEn = nullptr; ///< the line in English
    const char          *m_resort = nullptr; ///< the resort of the pool (Resort.h key) it lies in: panorama, village, trees, light
    float                m_wall = 1.0f;      ///< the walls' height against the usual (a natural-ice track's are lower)
    bool                 m_thin = false;     ///< the resort's altitude thins the air (less drag); the old tracks keep sea level

    /** @return the name the records and the ghost are kept under */
    std::string key() const { return m_version > 1 ? std::string( m_name ) + " #" + std::to_string( m_version ) : m_name; }
    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @brief The bob tracks. */
const std::vector<BobTrackS> &bobTracks();

/**
 * @param[in] track  a track
 * @return its resort and nation for the place chooser's resort column ("Eagle Ridge, CAN")
 */
std::string bobPlaceResort( int track );

/**
 * @param[in] discipline  D_BOB, D_SKELETON or D_LUGE
 * @param[in] place       a place: a track, or after the tracks the same track in the format
 * @return its name ("Eiskanal", "Eiskanal  \xC2\xB7  Monobob", "...  \xC2\xB7  Doppelsitzer")
 */
std::string bobPlaceName( int discipline, int place );

struct VerdictS;

/**
 * @brief The sled sports' checks beyond the computer's runs (BobCheck.cpp): the tracks and their resorts, the simulated
 *        coarse human on every track in the bob, the skeleton and the luge.
 * @param[in,out] v  the verdict
 */
void checkBobSleds( VerdictS &v );

/** @return "Erste Schritte" of the bobsleigh (Tutorial.h) */
const TutorialS *bobTutorial();
/** @return ... of the skeleton */
const TutorialS *skeletonTutorial();
/** @return ... of the luge */
const TutorialS *lugeTutorial();

/** @brief A curve's cue: where the tap belongs and the stretch of the track its steering covers. */
struct BobCueS
{
    float m_at = 0.0f;       ///< the tap's moment: the sled passes this (m along)
    float m_from = 0.0f;     ///< the steering covers the track from here ...
    float m_to = 0.0f;       ///< ... to here
    int   m_number = 0;      ///< the curve's number
    float m_side = 1.0f;     ///< +1 a left curve, -1 a right one (the cue's arrow)
};

/** @brief One metre of the ice channel. */
struct ChannelS
{
    Vector3 m_pos{};          ///< the bottom of the channel
    Vector3 m_forward{};      ///< along it
    Vector3 m_left{};         ///< to its left, level
    Vector3 m_up{};           ///< up from its floor
    float   m_curve = 0.0f;   ///< curvature (1/m, positive: turning left)
    float   m_radius = 1.5f;  ///< radius of the cross-section (m)
    float   m_topLeft = 1.2f; ///< how far up the left wall goes (rad from the bottom)
    float   m_topRight = 1.2f;///< ... the right wall
    int     m_number = 0;     ///< the curve's number (0 on a straight)
};

/** @brief One of the crew: runs beside the sled at the start, jumps in, sits crouched. */
struct CrewS
{
    int                 m_body = 0;          ///< 0 male, 1 female
    float               m_boardAt = 40.0f;   ///< metres along where they jump in (the luger: lies back)
    float               m_board = 0.0f;      ///< 0 running .. 1 in the sled: the jump's progress
    float               m_offset = 0.0f;     ///< their strides against the beat (a part of a stride)
    float               m_sag = 0.0f;        ///< the body sagging into the seat over the bumps (m)
    float               m_sagRate = 0.0f;    ///< ... its rate (m/s)
    float               m_curve = 0.0f;      ///< the lean into the curve now (rad)
    float               m_head = 0.0f;       ///< the head pressed down by the load (rad; a spring: it nods back once)
    float               m_headRate = 0.0f;   ///< ... its rate (rad/s)
    std::vector<Matrix> m_bones;             ///< skin matrices
    Matrix              m_local{};           ///< body to sled
    Matrix              m_helmetAt{};        ///< the helmet (body space)
    Matrix              m_neckAt{};          ///< the suit's collar round the neck (body space)
    Motion              m_motion;            ///< the motion layer
    bool                m_off = false;       ///< thrown off the sled (a luge's, a skeleton's crash): drawn ...
    Matrix              m_away{};            ///< ... with this model matrix (the world; Tumble.h)
};

/** @brief What the crew feels on the ride (live, or from the replay's tape). */
struct RideFeelS
{
    float m_g = 1.0f;         ///< the load in g
    float m_curve = 0.0f;     ///< the channel's curvature (1/m, positive: turning left)
    float m_phi = 0.0f;       ///< the sled up the wall (rad, positive: the left wall)
    float m_phiRate = 0.0f;   ///< ... its rate
    float m_v = 0.0f;         ///< speed (m/s)
    float m_steer = 0.0f;     ///< the steering shown (-1..1, positive: the stick to the right)
    float m_bump = 0.0f;      ///< a wall's knock (0..1)
};

/** @brief The bobsleigh. */
/** @brief A computer run down a track without a window (the check). */
struct BobRunS
{
    float m_length = 0.0f;     ///< start to finish (m)
    float m_closest = 0.0f;    ///< the channel's closest approach to itself, parts at least 80 m apart (m)
    float m_start = 0.0f;      ///< the push's time over its 50 m (s)
    float m_time = 0.0f;       ///< the run's time (s)
    float m_topSpeed = 0.0f;   ///< m/s
    float m_maxG = 0.0f;       ///< the most g in a curve
    bool  m_finished = false;  ///< over the line
    bool  m_crashed = false;   ///< tipped over
    float m_crashAt = 0.0f;    ///< where (m along)
    int   m_cues = 0;          ///< curve cues on the track
    int   m_taps = 0;          ///< taps taken (a simulated human)
    int   m_tapsGood = 0;      ///< ... perfect or good
    float m_scrape = 0.0f;     ///< wall touches (a simulated human)
};

/**
 * @brief A simulated coarse human: he taps only where the rings show it (the push's beats, the curves' cues), each with
 *        an error either way, forgets a few, uses no stick at all.
 */
struct BobHumanS
{
    unsigned m_seed = 1;         ///< his randomness
    int      m_difficulty = 1;   ///< 0 beginner, 1 normal, 2 pro
    float    m_error = 0.14f;    ///< timing error either way (s)
    float    m_miss = 0.03f;     ///< the share of the taps he forgets
    bool     m_assist = false;   ///< "Hilfen" is on (the beginner's default)
    bool     m_idle = false;     ///< he does nothing at all after the green light
    bool     m_stick = false;    ///< he steers the curves with the stick (the default control) instead of tapping
    float    m_react = 0.2f;     ///< stick: how late he sees the rocking (s)
    bool     m_format = false;   ///< the format on the track: the monobob, the doubles luge (Bob::setFormat())
};

/** @brief The sled sports steer with the stick (the default) or with the curves' taps: the option "Eiskanal-Steuerung". */
void setSledSteerStick( bool stick );

/** @return the sled sports steer with the stick (see setSledSteerStick()) */
bool sledSteerStick();

class Bob : public Sport
{
public:
    /**
     * @brief Lets the computer crew push and steer one run, without drawing anything (the check, the field's times).
     * @param[in]  track  which track
     * @param[out] ghost  if given: the run recorded (the ghost before the player has a best run)
     * @return the run
     */
    static BobRunS simulate( int track, Ghost *ghost = nullptr, bool skeleton = false, bool luge = false, bool format = false );

    /**
     * @brief Lets a simulated coarse human push and ride one run (the check): he taps at the shown moments only.
     * @param[in] track     which track
     * @param[in] skeleton  skeleton instead of the bob
     * @param[in] luge      luge
     * @param[in] human     his hands
     * @return the run
     */
    static BobRunS simulateHuman( int track, bool skeleton, bool luge, const BobHumanS &human );

    /**
     * @brief Builds the channel.
     * @param[in,out] c  what the game hands over
     */
    explicit Bob( SportContextS &c, bool skeleton = false, bool luge = false );
    ~Bob() override;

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
    /** @brief Where the run is. */
    enum class RunE
    {
        READY,    ///< at the start
        PUSH,     ///< the crew pushes
        RIDE,     ///< in the channel
        FINISHED, ///< over the line
        CRASHED   ///< tipped over
    };

    int                   m_index = 0;       ///< which track
    BobTrackS             m_spec;            ///< the track
    std::vector<ChannelS> m_channel;   ///< every metre
    float                 m_finish = 0.0f;   ///< the finish line (m along)
    int                   m_curves = 0;      ///< how many curves

    Mesh m_ice = {};      ///< the channel's ice
    Mesh m_walls = {};    ///< its outside and lip
    Mesh m_ground = {};   ///< the mountain
    float   m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond it (Renderer::setPanorama())
    Mesh m_trees = {};    ///< forest
    Mesh m_sled = {};     ///< the bob with its crew
    Mesh m_lamps = {};    ///< lamps along the lips (they glow at night)
    Mesh m_start = {};    ///< the start: house, arch, deck, flags, timing
    Mesh    m_signs = {};    ///< the sponsors' boards on the walls and the start's rails, START, flags (SIGN)
    Vector3 m_zone{};     ///< where the floodlights reach at night (x from, x to, half width in z)
    Fans m_fans;          ///< animated fans at the finish
    Sideline m_people;    ///< the starter and the coaches on the start's deck (Sideline.h)
    VideoWall m_tv;            ///< the video wall, the TV crane and cameramen, the photographers

    RunE  m_run = RunE::READY;   ///< where the run is
    float m_s = 0.0f;            ///< metres along
    float m_v = 0.0f;            ///< speed (m/s)
    float m_phi = 0.0f;          ///< angle up the wall (rad; positive: the left wall)
    float m_phiRate = 0.0f;      ///< its rate
    float m_time = 0.0f;         ///< run time
    float m_startTime = 0.0f;    ///< the push's time to 50 m
    float m_runTime = 0.0f;      ///< seconds in the run state
    float m_maxSpeed = 0.0f;     ///< fastest (m/s)
    float m_maxG = 0.0f;         ///< the most g in a curve
    float m_g = 1.0f;            ///< g now
    float m_bump = 0.0f;         ///< a wall touch's shake
    int   m_runIndex = 0;        ///< 0 first run, 1 second
    bool  m_skeleton = false;    ///< skeleton: one athlete head first on a flat sled
    float m_drag = 0.0004f;      ///< air drag per (m/s)^2
    float m_pushMax = 12.5f;     ///< the push's top speed (m/s)
    float m_pushLength = 50.0f;  ///< how far the start goes (m)
    bool  m_luge = false;        ///< luge: one athlete feet first on the back (with m_skeleton: the small sled's rules)
    bool  m_mono = false;        ///< the monobob: one athlete pushes alone and steers (a bob's format)
    bool  m_doubles = false;     ///< the doubles luge: two athletes on one sled, the bottom one steers (a luge's format)
    bool  m_closeup = false;     ///< --closeup: the camera slowly round the sled, close (to look at the bodies)
    float m_closeAngle = 0.0f;   ///< ... --angle: from one side only (degrees: 0 behind, 90 the left, 180 ahead)
    int   m_design = 0;          ///< player one's look
    float m_sincePush = 0.0f;    ///< seconds since the last push (the running rhythm)
    CueVerdictE m_verdict = CueVerdictE::NONE;   ///< the last tap's word (a push or a curve's)
    float m_verdictAge = 9.0f;   ///< seconds since it
    int   m_pushes = 0;          ///< taps taken in this start (the tutorial counts them)
    int   m_offBeat = 0;         ///< pushes off the beat in this start

    // The curves' cues: the pilot steers, the player gives the moment (one tap on the closing ring before each curve);
    // a tap on the beat holds the line calm through the curve, none leaves the sled rocking and scraping.
    std::vector<BobCueS> m_cues;     ///< the track's cues, in order (buildCues())
    std::vector<float>   m_cueQ;     ///< what each one came to: -1 not yet, else the line's quality 0..1 over its stretch
    int    m_cueNext = 0;            ///< the cue the next tap is for
    float  m_cueUntil = 9.0f;        ///< seconds until its moment (9: none near)
    float  m_line = 1.0f;            ///< how well the line is held now, 0..1: it damps the rocking (the computer: 1)
    bool   m_stick = true;           ///< the player steers the curves with the stick (else he taps their cues)
    float  m_selfSteer = -1.0f;      ///< stick: how much the pilot steers against the rocking himself (-1: the taps' line)
    bool   m_assist = false;         ///< "Hilfen": the pilot holds more of the line by himself
    float  m_steerNow = 0.0f;        ///< the steering in effect now: the player's and the pilot's (the crew shows it)
    int    m_tapCount = 0;           ///< taps taken on the curves' cues in this run
    int    m_tapGood = 0;            ///< ... perfect or good
    int    m_wallHits = 0;           ///< touches of a wall in this run

    // The training drill: only the start, ten times; the start time after each.
    bool        m_drill = false;      ///< the drill runs instead of the race
    DrillSeries m_drillSeries;        ///< its tries
    float       m_drillLook = -1.0f;  ///< seconds since the last try's push ended (-1: none to show)

    /** @return when the next push should come in the running rhythm (s): quicker as the sled gets faster */
    float pushBeat() const { return std::clamp( 0.62f - 0.02f * m_v, 0.40f, 0.62f ); }
    bool  m_newBest = false;     ///< the total was the best

    // The race.
    Race     m_race;                 ///< the field, the players' turns, the standings

    bool m_event = false;       ///< one competition of the winter games
    bool m_oneRun = false;      ///< the party's short form: one run instead of two
    bool m_eventOver = false;   ///< ... over, its result seen
    float    m_reference = 45.0f;    ///< the computer's clean run on this track (s)
    float    m_pushReference = 6.0f; ///< the computer's start, every push on the beat (s)
    int      m_human = 0;            ///< the player's crew racing now
    int      m_players = 1;          ///< one or two players
    int      m_difficulty = 1;       ///< the field's strength
    bool     m_female = false;       ///< women's or men's field
    Color    m_suit = { 196, 24, 36, 255 };   ///< the crew's colour
    Ghost    m_best;                 ///< the best run so far: the ghost
    SplitBoard m_board{ 3 };         ///< the television's split banners (against the leader's pace)
    bool     m_boardReady = false;   ///< the leader's times at the points are set for this run
    Ghost    m_rec;                  ///< this run, recorded
    bool     m_ghostOn = true;       ///< the ghost comes along
    bool     m_ghostMine = false;    ///< the ghost is a player's best run (else the computer's)
    float    m_ownBest = 0.0f;       ///< the player's own best time here (0: none yet)
    std::string m_ghostFrom;         ///< the imported ghost raced against (its player; "" none: GhostShare.h)
    float    m_ghostGap = 0.0f;      ///< the gap to the ghost now (s; positive: behind)
    bool     m_ghostGapOk = false;   ///< ... known

    // The replay.
    Ghost       m_tape;                 ///< this run for the replay (t: seconds since the track was built)
    bool        m_replay = false;       ///< the slow motion runs
    bool        m_replayShown = false;  ///< --replay: shown once
    float       m_replayT = 0.0f;       ///< its moment
    float       m_replayEnd = 0.0f;     ///< where it stops
    GhostFrameS m_replayFrame;          ///< the moment shown
    Camera3D    m_replayCam{};          ///< the television camera
    ReplayDirector m_director;          ///< the replay's cameras (the drone, the cable camera) and its super slow motion
    Vector3     m_replayAt{};           ///< the sled in the replay a frame ago
    Vector3     m_replayHead{ 1.0f, 0.0f, 0.0f };   ///< where the sled in the replay goes
    float       m_finishClock = -1.0f;  ///< the clock when the sled crossed the line (the replay's key moment)

    /**
     * @brief The slow motion: its moment and its camera.
     * @param[in] dt  seconds
     */
    void updateReplay( float dt );

    /** @brief A new race: a new field, the first player up. */
    void newRace();

    /**
     * @brief Dresses the crew of a player.
     * @param[in] human  the player
     */
    void dress( int human );
    bool  m_done = false;        ///< back to the menu
    float m_accum = 0.0f;        ///< physics time not stepped yet
    float m_clock = 0.0f;        ///< seconds since built
    float m_cheer = 0.0f;        ///< the crowd's mood
    Rng   m_rng{ 99 };           ///< randomness

    struct SparkS
    {
        Vector3 m_pos;          ///< position
        Vector3 m_vel;          ///< velocity
        float   m_life;         ///< seconds left
        float   m_size = 0.0f;  ///< 0: an ice chip; else a puff of shaved ice from the brake, this big (m)
    };
    std::vector<SparkS> m_sparks;   ///< ice chips where the bob scrapes
    Tumble              m_fall[2];      ///< a luge's, a skeleton's crash: the athletes thrown off the sled (Tumble.h)
    float               m_crashClock = -1.0f;   ///< the clock at the crash (the replay's fall; below 0: none)
    float               m_crashShow = 1.0f;     ///< the crash is seen so long before the result (s)
    float               m_scrapeAt = 0.0f;      ///< the next scrape of the sled on its side (s of the run)
    SnowFx              m_iceFx;        ///< the fine ice dust at the runners in the curves (SnowFx.h)
    CrewS               m_crew[2];  ///< pilot and brakeman

    // The crew's animation (BobCrew.cpp).
    CrewRigS m_rig[2];               ///< the two bodies' bones and measures
    bool     m_rigged = false;       ///< ... found
    float    m_stride = 0.0f;        ///< strides (or strokes) since the start: the left foot lands at whole numbers
    float    m_strideFix = 0.0f;     ///< a part of a stride still to catch up, so the next step lands on the press
    float    m_beatSeen = 0.6f;      ///< seconds between the player's last presses: the strides' cadence
    float    m_boardWas = 0.0f;      ///< the pilot's boarding a frame ago (the thump when he lands)
    int      m_curveSeen = 0;        ///< the curve the sled is in (the shake when one begins)
    float    m_steerShown = 0.0f;    ///< the steering the athletes' hands, shoulders and knees show
    float    m_brake = 0.0f;         ///< 0..1 the brake pulled after the line (the bob's levers, the feet on the ice)
    float    m_cheerArms = 0.0f;     ///< 0..1 arms up after the line
    bool     m_celebrate = false;    ///< a best time or a win: arms up after the line
    float    m_swing = -1.0f;        ///< the camera swinging from the start's side to behind the sled (-1: not yet)
    float    m_joint = 0.0f;         ///< metres since the last joint in the ice (a knock through the seats)
    float    m_sitUp = 0.0f;         ///< 0..1 the skeleton's slider up on the knees after the line
    float    m_rock = 0.0f;          ///< the luge rocked back at its start handles (m)
    int      m_graphics = 2;         ///< the graphics setting (fewer puffs of ice on the low one)
    Color    m_helmet = WHITE;       ///< the crew's helmets (they stand out against the suits)
    bool     m_panelNow = false;     ///< a press after the line brings the result at once
    float    m_replayV = 0.0f;       ///< the replay's speed (m/s)
    float    m_replayS = 0.0f;       ///< ... where it was a frame ago (m along)
    Rng      m_crewRng{ 7 };         ///< the knocks through the seats, the brake's puffs (the race keeps its own)
    ChaseCam m_chase;                ///< the chase camera: smoothing, field of view, shake (SpeedFeel.h)
    const ResortS *m_resort = nullptr;   ///< the resort the track lies in
    ResortDressing m_dressStart;         ///< its village round the start
    ResortDressing m_dressFinish;        ///< ... round the finish
    Vector3        m_zoneStart{};        ///< the start village's middle (it is drawn only when the sled is near, or far in the picture)
    Vector3        m_zoneFinish{};       ///< ... the finish village's
    Mesh     m_lever = {};           ///< the bob's brake lever (two drawn, one at each side of the brakeman)
    Mesh     m_bar[2] = {};          ///< the bob's push bars, left and right (they slide into the flanks)
    Mesh     m_visor = {};           ///< the helmets' dark visor
    Mesh     m_collar = {};          ///< the suits' collar up the neck to the helmet
    float    m_barsIn = 0.0f;        ///< 0..1 the push bars pulled in

    /**
     * @brief The strides follow the presses: one stride a press, the next step landing on it.
     * @param[in] press  the button pressed now
     * @param[in] since  seconds since the press before
     * @param[in] dt     seconds
     */
    void stride( bool press, float since, float dt );

    /** @return what the crew feels now (live or in the replay) */
    RideFeelS feel() const;

    /**
     * @brief The bob's pilot or brakeman.
     * @param[in] who  0 pilot, 1 brakeman
     * @param[in] rig  the body
     * @param[in] f    what they feel
     * @param[in] run  the state shown (the replay shows the ride)
     * @param[in] dt   seconds
     * @return the posture
     */
    CrewPoseS bobPose( int who, const CrewRigS &rig, const RideFeelS &f, RunE run, float dt );

    /**
     * @brief The skeleton slider.
     * @param[in] rig  the body
     * @param[in] f    what they feel
     * @param[in] run  the state shown
     * @param[in] dt   seconds
     * @return the posture
     */
    CrewPoseS skeletonPose( const CrewRigS &rig, const RideFeelS &f, RunE run, float dt );

    /**
     * @brief The luger.
     * @param[in] rig  the body
     * @param[in] f    what they feel
     * @param[in] run  the state shown
     * @param[in] dt   seconds
     * @return the posture
     */
    CrewPoseS lugePose( const CrewRigS &rig, const RideFeelS &f, RunE run, float dt );

    /**
     * @brief The ride's life in a seated or lying body: the sag over the bumps, the shake at speed, the lean into
     *        the curve.
     * @param[in,out] cm  the athlete
     * @param[in]     f   what they feel
     * @param[in]     dt  seconds
     */
    void rideLife( CrewS &cm, const RideFeelS &f, float dt );

    /**
     * @brief Shaved ice thrown up by the brake (the bob's rake, the skeleton's toes, the luger's heels).
     * @param[in] at    where, in the sled's frame
     * @param[in] much  0..1
     * @param[in] dt    seconds
     */
    void sprayAt( Vector3 at, float much, float dt );

    /** @return seconds after the line (or the crash) when the result comes up: the crew's finish is seen first */
    float panelAt() const
    {
        return m_panelNow ? 1.0f : m_run == RunE::FINISHED ? 3.4f : m_run == RunE::CRASHED ? m_crashShow : 1.0f;
    }

    /** @return the brake lever's angle from upright, forward positive (rad; the replay shows the ride: let go) */
    float leverAngle() const { return lerpf( 0.85f, -0.3f, m_replay ? 0.0f : m_brake ); }

    Snowfall m_snowfall;       ///< flakes around the camera
    Camera3D m_cam = {};      ///< camera

public:
    Camera3D *camera() override { return &m_cam; }
    int       activeHuman() const override { return m_human; }

private:
    LightS   m_light;         ///< light

    /**
     * @brief Only the channel and the physics, no meshes (simulate()).
     * @param[in] track     which track
     * @param[in] skeleton  skeleton instead of the bob
     */
    Bob( int track, bool skeleton, bool luge = false );

    /** @return the records' and ghosts' kind: "bob", "skeleton", "luge", the formats "monobob" and "luge2" */
    const char *kind() const { return m_doubles ? "luge2" : m_luge ? "luge" : m_skeleton ? "skeleton" : m_mono ? "monobob" : "bob"; }
    /**
     * @brief The format on the track (the place chooser's rows after the tracks): the monobob for the bob, the doubles
     *        for the luge; the push, the sled's weight and the crew follow.
     * @param[in] on  the format is raced
     */
    void setFormat( bool on );
    std::string bestLine( const SettingsS &s ) const override;
    /** @return how many ride the sled */
    int crewCount() const { return m_doubles ? 2 : m_skeleton || m_mono ? 1 : 2; }
    /** @brief Builds the skeleton's sled: a flat carbon tray on two round runners, handles at its sides. */
    void buildSkeletonSled();

    /** @brief The luge: two steel runners curving up in front, the seat shell between them. */
    void buildLugeSled();
    /** @brief Builds the bob's shell, its runners and push bars (the monobob's a one-seater; again when it changes). */
    void buildBobSled();

    /**
     * @brief The push in the running rhythm: a press on the beat (once a stride) drives the sled on, one too early
     *        is wasted; at the end of the push stretch the crew jumps in.
     * @param[in] press  a press of the button
     * @param[in] dt     seconds
     */
    void push( bool press, float dt );

    /**
     * @brief Judges a push against the beat (one beat after the last push): sets the verdict and the timing counts.
     * @return the push's strength 0..1 (the full shove is 1)
     */
    float pushJudge();

    /** @brief Finds the curves' cues in the channel (after buildChannel()). */
    void buildCues();

    /**
     * @brief The ride's cues: judges a tap against the next curve's moment and sets how well the line is held.
     * @param[in] tap  the tap of this frame
     * @param[in] dt   seconds
     */
    void rideCues( bool tap, float dt );

    /**
     * @brief The line's quality a tap earns.
     * @param[in] until  seconds from the tap to the moment (positive: early)
     * @param[in] w      the windows
     * @return 0..1 (1 on the beat, the untapped base outside the good window)
     */
    float tapQuality( float until, const CueWindowS &w ) const;

    /** @return the line's quality with no tap at all */
    float baseLine() const { return m_assist ? 0.55f : 0.30f; }

    /** @brief Lays out the channel. */
    void buildChannel();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /** @brief To the start of a run. */
    void reset();

    /**
     * @brief One physics step.
     * @param[in] steer  -1..1
     */
    void step( float steer );

    /**
     * @brief The channel at a distance (interpolated).
     * @param[in] s  metres along
     * @return the frame
     */
    ChannelS at( float s ) const;

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the start deck's height beside the start straight there (the people at the edge stand on it)
     */
    float deckY( float x, float z ) const;

    /** @brief Places the starter and the coaches on the start's deck. */
    void placePeople();

    /**
     * @brief A point on the ice.
     * @param[in] c    the channel there
     * @param[in] phi  angle up the wall
     * @param[in] lift how far above the ice (m)
     * @return the point
     */
    static Vector3 onIce( const ChannelS &c, float phi, float lift );

    /**
     * @brief The ice's height in the channel's own space (a luger thrown off slides there, Tumble.h): x across (its
     *        left), z metres along, y up from the channel's floor.
     * @param[in] bob  the sport
     * @param[in] x    across
     * @param[in] z    along
     * @return the height
     */
    static float iceHeight( const void *bob, float x, float z );

    /**
     * @brief The walls' lips in the channel's own space: a body thrown off stays inside.
     * @param[in] bob  the sport
     * @param[in] p    a point (the channel's space)
     * @return how far it has to go back
     */
    static Vector3 iceWall( const void *bob, Vector3 p );

    /**
     * @brief The channel's own space at a place, to the world.
     * @param[in] s  metres along
     * @return the matrix (a point of the channel's space at z = s goes to the world)
     */
    Matrix channelToWorld( float s ) const;

    /** @brief The luge's or the skeleton's athletes are thrown off the sled as it tips (Tumble.h). */
    void throwOff();

    /**
     * @brief Poses the crew.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds
     */
    void updateCrew( const Figure &figure, float dt );

    /** @return the sled's model matrix */
    Matrix sledMatrix() const;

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
};

}   // namespace coldgold
