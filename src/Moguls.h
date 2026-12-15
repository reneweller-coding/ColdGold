/**
 * @file Moguls.h
 * @brief Freestyle moguls: a course of 235 to 270 m at about 28 degrees, bumps every 3.5 m in lines, two air jumps
 *        (top and bottom). The bumps come in a beat: the action held takes the knees up on a bump's face, let go they
 *        extend into the trough, so the hips run level while the legs pump; the stick keeps the zipper line and asks
 *        for speed. At an air jump the release at the lip is the pop, and the action with the stick's direction is the
 *        trick (held: the bigger one). Five judges mark the turns (60 %), two the airs (20 %, times their DD), the
 *        clock gives the rest (20 %). The Olympic format: the qualification, final 1 (twenty), final 2 (twelve),
 *        final 3 (six).
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "FreestyleBody.h"
#include "FreestyleEvent.h"
#include "Snowfall.h"
#include "Sport.h"
#include "Training.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief A moguls course. */
struct MogulCourseS
{
    const char *m_name;     ///< shown name
    const char *m_noteDe;   ///< one line about it
    const char *m_noteEn;   ///< ... in English
    float       m_length;   ///< start to finish along the slope (m)
    float       m_slope;    ///< its slope (degrees)
    int         m_light;    ///< WeatherE
    unsigned    m_seed;     ///< the forest, the bumps' small differences
};

/** @return the moguls courses */
const std::vector<MogulCourseS> &mogulCourses();

/** @brief The tricks of a moguls air jump. */
enum class MogulTrickE : int
{
    NONE = 0,      ///< a straight jump
    TWISTER,       ///< the skis turned across and back, the shoulders still
    SPREAD,        ///< arms and legs out: a spread eagle
    IRON_CROSS,    ///< the skis crossed, a hand at them
    HELI,          ///< a 360 about the upright body
    CORK,          ///< a cork 720: two turns about a tilted axis
    BACK_TUCK,     ///< a backflip, tucked
    BACK_FULL,     ///< a backflip, straight, with a full twist
    COUNT
};

/**
 * @param[in] t  a trick
 * @return its name on the screen
 */
const char *mogulTrickName( MogulTrickE t );

/**
 * @param[in] t  a trick
 * @return its degree of difficulty (close to the FIS table)
 */
float mogulTrickDD( MogulTrickE t );

/**
 * @param[in] t  a trick
 * @return how long it takes in the air (s)
 */
float mogulTrickTime( MogulTrickE t );

/** @brief Moguls' constants the checks look at. */
constexpr float BumpSpacing = 3.5f;    ///< bump to bump along the line (m)
constexpr float MogulPacePerMetre = 1.0f / 9.6f;   ///< the pace time per metre of course (s; men)

/**
 * @brief The time's points: 16 at the pace, 1.5 a second faster or slower, 0 .. 20.
 * @param[in] time  the run (s)
 * @param[in] pace  the pace time (s)
 * @return the points
 */
float mogulTimePoints( float time, float pace );

/** @brief A run's score. */
struct MogulScoreS
{
    float       m_turnMarks[5] = {};   ///< the five turn judges (0 .. 20)
    int         m_high = 0;            ///< struck highest
    int         m_low = 0;             ///< struck lowest
    float       m_turns = 0.0f;        ///< the middle three (0 .. 60)
    float       m_airMarks[2][2] = {}; ///< the two air judges' marks for each jump (0 .. 10)
    MogulTrickE m_trick[2] = { MogulTrickE::NONE, MogulTrickE::NONE };   ///< the jumps' tricks
    float       m_air = 0.0f;          ///< the jumps' marks times their DD, the judges' mean (0 .. 20)
    float       m_time = 0.0f;         ///< the run (s)
    float       m_timePoints = 0.0f;   ///< 0 .. 20
    float       m_total = 0.0f;        ///< all
};

/**
 * @brief The sum: the turn judges' middle three, the airs' marks times the DD (the two air judges' mean), the time.
 * @param[in,out] s  the marks, the tricks and the time's points in; the sums out
 */
void scoreMoguls( MogulScoreS &s );

/** @brief What a run showed (the judges' view, the checks'). */
struct MogulRunS
{
    float       m_time = 0.0f;          ///< start to finish (s)
    float       m_rhythm = 0.0f;        ///< the knees with the bumps (0 .. 1)
    float       m_quiet = 0.0f;         ///< the hips' unrest: their mean speed up and down (m/s)
    float       m_line = 0.0f;          ///< the mean distance from the zipper line (m)
    int         m_bumps = 0;            ///< bumps ridden
    int         m_bucks = 0;            ///< thrown off a bump into the air
    int         m_stumbles = 0;         ///< big errors
    int         m_falls = 0;            ///< falls
    MogulTrickE m_trick[2] = { MogulTrickE::NONE, MogulTrickE::NONE };   ///< the jumps
    float       m_airTime[2] = {};      ///< their time in the air (s)
    float       m_pop[2] = {};          ///< their pops (0 .. 1)
    float       m_landError[2] = {};    ///< the rotation missing at the snow (degrees)
    bool        m_airFall[2] = {};      ///< fell on a jump
    bool        m_finished = false;     ///< over the line
};

/**
 * @brief The judges mark a run.
 * @param[in]     r     the run
 * @param[in]     pace  the pace time (s)
 * @param[in,out] rng   the judges' own views
 * @return the score
 */
MogulScoreS judgeMoguls( const MogulRunS &r, float pace, Rng &rng );

/** @brief Bumps of the training drill's section: ten in a row from the first one. */
constexpr int MogulDrillBumps = 10;

/**
 * @brief Judges a try of the moguls drill: how well the knees went with the bumps of the section.
 * @param[in] bumps       bumps ridden
 * @param[in] rhythmSum   their rhythm added up (each 0 .. 1)
 * @param[in] quietSum    the hips' unrest added up (m/s)
 * @param[in] stumbles    big errors on the way
 * @param[in] fell        the skier went down
 * @return the try: its value the rhythm in percent (0 where the knees never go up), perfect from 80 % without an error
 */
DrillTryS judgeMogulsDrill( int bumps, float rhythmSum, float quietSum, int stumbles, bool fell );

/** @brief Moguls. */
class Moguls : public Sport
{
public:
    /**
     * @brief The computer skis a course without drawing anything (the checks).
     * @param[in] course  which
     * @param[in] seed    its small errors
     * @param[in] lag     its knees this much late on every bump (s; the checks' sloppy skier)
     * @return the run
     */
    static MogulRunS simulate( int course, unsigned seed, float lag = 0.0f );

    /**
     * @brief The drill's section without a window: the first bumps, the knees late by a time, or never up.
     * @param[in] course  which course
     * @param[in] lag     the knees this much late on every bump (s)
     * @param[in] idle    the knees never go up (a player who does nothing)
     * @return the drill's judgement
     */
    static DrillTryS simulateDrill( int course, float lag, bool idle );

    /**
     * @brief Builds the course.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  which course
     */
    Moguls( SportContextS &c, int place );
    ~Moguls() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override { return m_event.podium(); }
    bool        finished() const override { return m_event.finished(); }
    int         humanPlace( int human ) const override { return m_event.finished() ? m_event.place( human ) : 0; }
    int         fieldSize() const override { return static_cast<int>( m_event.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    float       guideHeight() const override { return 0.30f; }
    Camera3D   *camera() override { return &m_cam; }

    /** @return the course's length (m) */
    float length() const { return m_spec.m_length; }
    /** @return where the air jumps' lips are (m along) */
    const float *airs() const { return m_air; }

private:
    /** @brief Where the run is. */
    enum class PhaseE
    {
        START,    ///< in the gate
        RUN,      ///< on the course
        FALLEN,   ///< down, getting up
        FINISH,   ///< over the line, stopping
        RESULT    ///< the judges' marks
    };

    /**
     * @brief Only the course and the physics (simulate()).
     * @param[in] course  which
     */
    explicit Moguls( int course );

    // The course.
    int                m_place = 0;          ///< which
    MogulCourseS       m_spec{};             ///< ... itself
    float              m_alpha = 0.49f;      ///< its slope (rad)
    float              m_air[2] = {};        ///< the air jumps' lips (m along)
    float              m_line = 0.45f;       ///< the zipper line across (m)
    float              m_s0 = 0.0f;          ///< the line's first crest (m along)
    std::vector<float> m_cx, m_cy;           ///< the centreline every 10 cm (start, course, the finish's run-out)
    float              m_sMin = -16.0f;      ///< where m_cx starts (m along)
    std::vector<Mesh>  m_course;             ///< the course with its bumps, in pieces (an indexed grid)
    Mesh               m_sides = {};         ///< the snow beside it
    Mesh               m_far = {};           ///< the valley
    float              m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond (Renderer::setPanorama())
    Mesh               m_trees = {};         ///< forest
    Mesh               m_props = {};         ///< start, judges, stands, finish, masts, fences
    Mesh               m_signs = {};         ///< the sponsors' boards, the finish's banner, flags (SurfaceE::SIGN)
    Mesh               m_lamps = {};         ///< floodlights
    Mesh               m_marks = {};         ///< dye lines
    Fans               m_fans;               ///< fans at the finish
    LightS             m_light;              ///< the light
    Snowfall           m_snowfall;           ///< flakes

    // The skier.
    PhaseE      m_phase = PhaseE::START;    ///< where the run is
    float       m_phaseTime = 0.0f;         ///< seconds in it
    float       m_s = 0.0f;                 ///< along (m)
    float       m_z = 0.45f;                ///< across (m)
    float       m_vz = 0.0f;                ///< across (m/s)
    float       m_v = 0.0f;                 ///< along (m/s)
    float       m_hip = 0.9f;               ///< the hips above the mean slope (m)
    float       m_hipV = 0.0f;              ///< ... their speed (m/s)
    float       m_leg = 0.9f;               ///< the legs' length now (hips over the boots, m)
    float       m_groundPrev = 0.0f;        ///< the snow under the boots last step (its speed up and down)
    float       m_flex = 0.0f;              ///< the knees' bend asked (0 .. 1), eased
    bool        m_airborne = false;         ///< the skis off the snow
    float       m_airClock = 0.0f;          ///< seconds off the snow
    float       m_airGap = 0.0f;            ///< ... the highest the skis got over it (m)
    float       m_autoLag = 0.0f;           ///< the computer's knees late by this much (s; the checks)
    bool        m_skipBump = false;         ///< the bump under way is a jump's landing (not judged as a turn)
    int         m_jumpOn = -1;              ///< the air jump flown (-1: a bump's hop)
    bool        m_held = false;             ///< the action held last step
    float       m_releaseAt = -10.0f;       ///< when the action was last let go (run time)
    float       m_time = 0.0f;              ///< the run's clock
    float       m_impact = 0.0f;            ///< the last landing's knock (pose)
    float       m_unrest = 0.0f;            ///< the hips' unrest (eased m/s)
    int         m_bump = 0;                 ///< bumps passed
    float       m_bumpAgree = 0.0f;         ///< this bump: time the knees were right
    float       m_bumpTime = 0.0f;          ///< ... its time
    float       m_bumpV2 = 0.0f;            ///< ... the hips' squared speed, summed
    float       m_rhythmSum = 0.0f;         ///< all bumps' rhythm
    float       m_quietSum = 0.0f;          ///< all bumps' unrest
    float       m_lineSum = 0.0f;           ///< the line's distance, summed over time
    float       m_lineTime = 0.0f;          ///< ... the time
    float       m_beat = 0.0f;              ///< the last bump's rhythm (the HUD's glow)
    float       m_beatShown = -1.0f;        ///< seconds since a bump was judged
    MogulRunS   m_run;                      ///< what the run showed
    MogulScoreS m_score;                    ///< its marks
    // The trick of the air jump under way.
    MogulTrickE m_trick = MogulTrickE::NONE;   ///< chosen
    float       m_trickAt = -1.0f;          ///< air time when it was asked for (-1: not yet)
    float       m_trickSide = 1.0f;         ///< which way a spin turns
    bool        m_trickHeld = false;        ///< the button still held since it was asked for
    float       m_grabEnd = -1.0f;          ///< air time the grab ended
    float       m_popQ = 0.0f;              ///< this jump's pop
    float       m_takeoffV = 0.0f;          ///< the hips' speed off the lip (m/s)
    float       m_slide = 0.0f;             ///< a fall's slide (pose)
    float       m_stumbleCool = 0.0f;       ///< seconds before the next big error can count
    float       m_lineWant = 0.0f;          ///< the stick across, eased (the shoulders' lean in the pose)
    float       m_turnYaw = 0.0f;           ///< the skis across the fall line in the turn (rad)
    float       m_accum = 0.0f;             ///< physics time not stepped yet
    bool        m_actionWait = false;       ///< a press, for the next step
    bool        m_judged = false;           ///< the run has just been marked
    bool        m_landedNow = false;        ///< a jump has just landed (the knock)
    bool        m_newBest = false;          ///< this run is the best here
    bool        m_demo = false;             ///< the computer skis
    float       m_cheer = 0.0f;             ///< the crowd's mood
    float       m_clock = 0.0f;             ///< seconds since the course was built
    /** @brief A puff of snow. */
    struct SprayS
    {
        Vector3 m_pos;    ///< position
        Vector3 m_vel;    ///< velocity
        float   m_life;   ///< seconds left
    };
    std::vector<SprayS> m_spray;            ///< snow thrown up

    // The competition.
    FreestyleEvent m_event;               ///< the field, the rounds, the turns
    int            m_human = 0;           ///< the player skiing now
    int            m_players = 1;         ///< one or two
    int            m_difficulty = 1;      ///< 0 .. 2
    bool           m_female = false;      ///< women's or men's field
    bool           m_drill = false;       ///< the training drill: the first ten bumps, ten times
    DrillBookS     m_book;                ///< its tries
    bool           m_drillJudged = false; ///< this try has its verdict (the computer skis on while it is shown)
    bool           m_eventMode = false;   ///< one competition of the winter games
    bool           m_eventOver = false;   ///< ... over
    bool           m_done = false;        ///< back to the menu
    bool           m_closeup = false;     ///< the camera close round the skier
    int            m_view = 0;            ///< 0 behind, 1 the television's from below
    int            m_runRound = 0;        ///< the round of this run
    OutfitS        m_outfit;              ///< the skier's look
    SkierBody      m_body;                ///< the skier's body
    Rng            m_rng{ 2718 };         ///< randomness

    // The camera.
    Camera3D m_cam = {};          ///< the camera
    Vector3  m_camPos{};          ///< smoothed position
    Vector3  m_camTarget{};       ///< smoothed target
    float    m_fov = 55.0f;       ///< smoothed field of view
    bool     m_camCut = true;     ///< the next frame cuts

    /** @return the pace time (s) */
    float pace() const;
    /** @brief Builds the centreline. */
    void buildLine();
    /**
     * @brief Builds the meshes.
     * @param[in] graphics  the quality (0 .. 2)
     */
    void buildMeshes( int graphics );
    /**
     * @param[in] s  along
     * @return the slope's angle there (rad; the start's and the run-out's flatter)
     */
    float angleAt( float s ) const;
    /**
     * @param[in] s  along
     * @param[in] n  out of the mean slope
     * @param[in] z  across
     * @return the world's point
     */
    Vector3 world( float s, float n, float z ) const;
    /**
     * @param[in] s  along
     * @param[in] z  across
     * @return the snow above the mean slope: the bumps and the air jumps (m)
     */
    float bumpAt( float s, float z ) const;
    /**
     * @param[in] s  along
     * @param[in] z  across
     * @return the snow's normal in the world
     */
    Vector3 normalAt( float s, float z ) const;
    /**
     * @param[in] s  along
     * @return the bump's phase on the line: 0 a crest, 0.5 a trough (-1 outside the bumps)
     */
    float phaseAt( float s ) const;
    /**
     * @param[in] s  along
     * @return the bumps fade in and out here (0 .. 1)
     */
    float fieldAt( float s ) const;
    /**
     * @param[in] x  along the world
     * @param[in] z  across
     * @return the terrain beside the course
     */
    float terrainY( float x, float z ) const;

    /** @brief A new competition. */
    void newEvent();
    /** @brief The next run: the player up in the gate. */
    void toStart();
    /**
     * @brief The drill's frame: the section's end judged, a look at the verdict, the next try or the summary.
     * @param[in] press  the action was pressed
     * @param[in] dt     seconds
     */
    void updateDrill( bool press, float dt );
    /**
     * @brief The drill's tries, verdict and summary over the display.
     * @param[in,out] c  what the game hands over
     */
    void drillTail( SportContextS &c );
    /**
     * @brief One physics step.
     * @param[in] flex   the knees asked up (0 .. 1)
     * @param[in] steer  the stick across (-1 .. 1)
     * @param[in] push   the stick forward (speed) -1 .. 1
     * @param[in] press  the action went down this step
     * @param[in] held   the action is held
     * @param[in] dir    the stick's direction for a trick (x across, y back)
     */
    void step( float flex, float steer, float push, bool press, bool held, Vector2 dir );
    /**
     * @brief The air jump lands (or a fall).
     * @param[in] missing  the rotation still missing (degrees)
     */
    void landJump( float missing );
    /** @brief The run is over the line: the judges. */
    void judge();
    /**
     * @brief The computer's hands.
     * @param[out] flex   the knees
     * @param[out] steer  the stick across
     * @param[out] push   the stick forward
     * @param[out] press  the action now
     * @param[out] held   the action held
     * @param[out] dir    the stick's direction
     */
    void autopilot( float &flex, float &steer, float &push, bool &press, bool &held, Vector2 &dir ) const;
    /** @return how far the trick under way has turned (0 .. 1) */
    float trickProgress() const;
    /** @return the skier's frame in the world (its turns in the air included) */
    Matrix bodyMatrix() const;
    /** @return the body's pose for this moment */
    SkierPoseS pose() const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );
    /**
     * @brief Dresses the skier of a player.
     * @param[in] human  a player
     */
    void dress( int human );
};

/** @return moguls' places */
int mogulPlaces();

}   // namespace coldgold
