/**
 * @file Slopestyle.h
 * @brief Snowboard slopestyle: one run down a course of six features, judged as a whole. First the jibs (a rail, a box
 *        and a wall ride, in the venue's order): the action button as the ring closes at the feature's start (on), once
 *        on every beat while the board slides (the balance), and as the ring closes at its end (off). Then three kickers
 *        of rising size with big air's trick input (the ring at the lip, the button held while the board turns, let go at
 *        the counter, the second button for the grab, the landing's ring). The rider calls his line at the top (safe,
 *        medium, full: the tricks of all six features). Five judges mark the run's overall impression. Qualification:
 *        two runs, the better counts; final of ten: three runs, the best counts.
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "KissCry.h"
#include "LightBeams.h"
#include "TrickReplay.h"
#include "ResortDress.h"
#include "Snowboard.h"
#include "SnowboardBody.h"
#include "SnowFx.h"
#include "Snowfall.h"
#include "SpeedFeel.h"
#include "Sport.h"
#include "SportRegistry.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a slopestyle feature is. */
enum class SlopeFeatureE : int
{
    RAIL = 0,     ///< a round steel rail, down the slope
    BOX = 1,      ///< a wide flat box
    WALL = 2,     ///< a wall ride: a wooden wall beside the lane, ridden on its face
    KICKER = 3    ///< a table-top kicker: lip, table, landing
};

/** @brief One feature of a course. */
struct SlopeFeatureS
{
    SlopeFeatureE m_kind = SlopeFeatureE::RAIL;   ///< what it is
    float         m_size = 1.0f;                  ///< a jib: its length (m); a kicker: 1 small .. 3 big
};

/** @brief A slopestyle venue: its resort, its light, its six features. */
struct SlopestyleVenueS
{
    const char   *m_name;        ///< its name (the records' key)
    const char   *m_resort;      ///< the pool's resort
    int           m_light;       ///< its weather (WeatherE)
    unsigned      m_seed;        ///< its own randomness
    SlopeFeatureS m_feature[6];  ///< the features from the top down
    const char   *m_noteDe;      ///< a line about it
    const char   *m_noteEn;      ///< ... in English

    /** @return the line in the language in use */
    const char *note() const;
};

/** @return the venues (only ever appended: the records are keyed by name) */
const std::vector<SlopestyleVenueS> &slopestyleVenues();

/** @return slopestyle: its entry for the menu, the game and the checks */
const SportInfoS &slopestyleInfo();

/** @brief The line a rider calls at the top: how hard all six tricks are. */
enum class SlopeLineE : int
{
    SAFE = 0,     ///< 50-50s, small spins
    MEDIUM = 1,   ///< slides across, 720s and a 900
    FULL = 2      ///< spins onto the rails, a cork 1080 at the end
};

constexpr int SlopeLines = 3;   ///< how many lines there are
constexpr float SlopeBeat = 0.40f;   ///< the balance's beat on a jib (s)

/** @brief What one feature of a run showed. */
struct SlopeFeatureRunS
{
    bool        m_done = false;      ///< ridden
    bool        m_fall = false;      ///< fell on it
    bool        m_skipped = false;   ///< missed its start: ridden past
    float       m_difficulty = 0.0f; ///< the trick's difficulty 0 .. 1
    float       m_execution = 0.0f;  ///< how cleanly 0 .. 1
    float       m_amplitude = 0.0f;  ///< a kicker: how high 0 .. 1
    float       m_style = 0.0f;      ///< a grab held, a clean pop 0 .. 1
    std::string m_trick;             ///< its name
};

/** @brief A whole run, feature by feature. */
struct SlopeRunS
{
    SlopeFeatureRunS m_feature[6];   ///< the six
    int              m_line = 0;     ///< the line called
    int              m_falls = 0;    ///< falls in it
};

/**
 * @brief The judges' marks of a whole run: the overall impression (difficulty, execution, amplitude, style) of the six
 *        features, a fall costing much.
 * @param[in]     run  the run
 * @param[in,out] rng  the judges' views
 * @return the marks
 */
BoardScoreS judgeSlopeRun( const SlopeRunS &run, Rng &rng );

/**
 * @param[in] line  the line called (SlopeLineE)
 * @param[in] k     the kicker's index on the course (0 .. 2, rising in size)
 * @return the trick of the line on it (big air's trick)
 */
BoardTrickS slopeKickerTrick( int line, int k );

/** @brief A jib's trick: its name, its difficulty, how the board lies on it. */
struct SlopeJibTrickS
{
    const char *m_nameDe;     ///< its name, German
    const char *m_nameEn;     ///< ... English
    float       m_difficulty; ///< 0 .. 1
    bool        m_across;     ///< the board across the rail (a boardslide), else along it (a 50-50, a press)
    float       m_spinOn;     ///< turned onto it (degrees: 0, 270)
};

/**
 * @param[in] kind  a jib (RAIL, BOX, WALL)
 * @param[in] line  the line called
 * @return the jib's trick of the line
 */
SlopeJibTrickS slopeJibTrick( SlopeFeatureE kind, int line );

/** @brief The slopestyle sport. */
class Slopestyle : public Sport
{
public:
    /**
     * @brief Builds the course.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the venue
     */
    Slopestyle( SportContextS &c, int place );
    ~Slopestyle() override;

    /**
     * @brief A whole run without a window: a rider with the given hands on a line (the checks).
     * @param[in] venue  the venue
     * @param[in] line   the line called
     * @param[in] human  how the hands are (BoardHumanS: the timing error, idle)
     * @param[in] diff   the difficulty
     * @param[in] assist the beginner's helps
     * @param[in] seed   the small errors
     * @return what the run showed
     */
    static SlopeRunS simulate( int venue, int line, const BoardHumanS &human, int diff, bool assist, unsigned seed );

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
    std::string bestLine( const SettingsS &s ) const override;

private:
    /** @brief Where the run is. */
    enum class PhaseE
    {
        PICK,     ///< at the top: the line is called
        RIDE,     ///< on the snow between the features
        JIB,      ///< on a rail, a box or the wall
        AIR,      ///< off a kicker
        RESULT    ///< the judges' marks
    };

    /** @brief A built feature: where it lies along the course. */
    struct PieceS
    {
        SlopeFeatureE m_kind = SlopeFeatureE::RAIL;   ///< what it is
        float         m_a = 0.0f;       ///< a jib: where it begins (x); a kicker: the start of its ramp
        float         m_b = 0.0f;       ///< a jib: where it ends; a kicker: the lip (x)
        float         m_height = 0.6f;  ///< a jib: its top above the snow (m); a kicker: the lip above the table's line
        float         m_speed = 9.0f;   ///< the speed it is ridden at (m/s; a kicker: at its lip)
        float         m_lipAngle = 25.0f;   ///< a kicker: the lip's angle (degrees up)
        float         m_deck = 0.0f;    ///< a kicker: where the landing begins (x, the knuckle)
        float         m_landEnd = 0.0f; ///< a kicker: where the landing slope ends
        float         m_sweet = 0.0f;   ///< a kicker: the best place to land (x)
        float         m_z = 0.0f;       ///< across: a jib's line (the wall stands beside the lane)
        int           m_index = 0;      ///< among the jibs or the kickers
    };

    /** @brief Only the course and the physics (simulate()). */
    explicit Slopestyle( int place );

    // The course.
    int                 m_place = 0;          ///< the venue
    SlopestyleVenueS    m_spec{};             ///< ... its table row
    const ResortS      *m_resort = nullptr;   ///< its resort
    std::vector<float>  m_y;                  ///< the snow's height along x, every 10 cm
    float               m_x0 = -20.0f;        ///< where m_y starts
    float               m_xEnd = 0.0f;        ///< where it ends
    float               m_finish = 0.0f;      ///< the finish line (x)
    std::vector<PieceS> m_pieces;             ///< the six features
    Mesh                m_snow = {};          ///< the lane
    Mesh                m_sides = {};         ///< the ground beside it
    Mesh                m_far = {};           ///< the far terrain
    Mesh                m_built = {};         ///< the rails, the box, the wall, the start hut, the stands, the masts
    Mesh                m_steel = {};         ///< the rails' and the box's tops (shiny)
    Mesh                m_signs = {};         ///< boards and banners
    Mesh                m_lamps = {};         ///< floodlights
    std::vector<BeamS>  m_floods;             ///< their beams
    Mesh                m_marks = {};         ///< dye lines on the snow
    ResortDressing      m_dress;              ///< the resort's village, lifts, forest
    Fans                m_fans;               ///< the crowd at the bottom
    LightS              m_light;              ///< the light
    Snowfall            m_snowfall;           ///< flakes round the camera
    float               m_panoramaY = 0.0f;   ///< the foot of the painted mountains
    int                 m_gfx = 2;            ///< graphics tier

    // The rider.
    PhaseE       m_phase = PhaseE::PICK;      ///< where the run is
    float        m_phaseTime = 0.0f;          ///< seconds in it
    int          m_line = 1;                  ///< the line called
    float        m_s = 0.0f;                  ///< on the snow or a jib: x
    float        m_z = 0.0f;                  ///< across
    float        m_v = 0.0f;                  ///< speed along the snow
    Vector3      m_pos{};                     ///< in the air: the centre of mass
    Vector3      m_vel{};                     ///< velocity in the air
    int          m_next = 0;                  ///< the next feature (6: the finish)
    int          m_kick = -1;                 ///< the kicker flown now
    BoardTrickS  m_trick;                     ///< the kicker's trick
    BoardAir     m_air;                       ///< the turn, the grab, the landing's ring
    BoardPilot   m_pilot;                     ///< the computer's hands
    float        m_popQ = 0.0f;               ///< the take-off's quality
    bool         m_popTapped = false;         ///< ... pressed
    float        m_airTime = 0.0f;            ///< seconds in the air
    float        m_apex = 0.0f;               ///< the flight's highest point over the lip
    bool         m_onTapped = false;          ///< a jib's start was tapped
    float        m_onQ = 0.0f;                ///< ... how well
    int          m_beat = 0;                  ///< the balance beats judged on the jib
    int          m_beats = 0;                 ///< ... how many it has
    float        m_beatSum = 0.0f;            ///< ... their quality
    float        m_balance = 0.0f;            ///< the board's wobble on the jib (0 steady .. 1 off)
    float        m_jibClock = 0.0f;           ///< seconds on the jib
    bool         m_offTapped = false;         ///< the pop off the jib
    float        m_offQ = 0.0f;               ///< ... how well
    float        m_crouch = 0.3f;             ///< the knees (pose)
    float        m_absorb = 0.0f;             ///< a landing's compression
    float        m_slide = 0.0f;              ///< a fall: sliding, getting up
    float        m_spinShow = 0.0f;           ///< a jib's spin on and off (degrees, the pose)
    SlopeRunS    m_run;                       ///< what the run showed so far
    BoardScoreS  m_score;                     ///< its marks
    bool         m_judged = false;            ///< the run is marked
    bool         m_newBest = false;           ///< ... a best
    CueVerdictE  m_verdict = CueVerdictE::NONE;   ///< the last tap's word
    float        m_verdictAge = 9.0f;         ///< seconds since it
    std::string  m_word;                      ///< the last feature's word ("Boardslide  sauber")
    Color        m_wordColor = WHITE;         ///< its colour
    float        m_wordAge = 9.0f;            ///< seconds since it
    bool         m_tapWait = false;           ///< a press waits for the next step
    bool         m_landedNow = false;         ///< the board has just touched down (the frame's knock)
    float        m_accum = 0.0f;              ///< physics time not stepped yet
    float        m_cheer = 0.0f;              ///< the crowd's mood
    float        m_clock = 0.0f;              ///< seconds since the course was built

    SnowFx       m_fx;                        ///< snow thrown up: landings, speed checks, the stop in the finish (SnowFx.h)
    bool         m_braked = false;            ///< the stop in the finish has thrown its snow

    // The competition.
    BoardEvent    m_event;                  ///< the field, the rounds, the players' turns
    int           m_human = 0;              ///< the player riding now
    int           m_players = 1;            ///< one or two players
    int           m_difficulty = 1;         ///< 0 beginner .. 2 pro
    bool          m_female = false;         ///< women's or men's field
    bool          m_demo = false;           ///< the computer rides
    bool          m_eventMode = false;      ///< one competition of a series
    int           m_quick = 0;              ///< the short form (Sport.h)
    bool          m_eventOver = false;      ///< ... over
    bool          m_done = false;           ///< back to the menu
    bool          m_closeup = false;        ///< the camera orbits close
    bool          m_goofy[2] = { false, true };   ///< each player's stance
    bool          m_assist = false;         ///< the beginner's helps (the balance beats, the landing, the grab)
    int           m_round = 0;              ///< the round this run is in
    int           m_attempt = 0;            ///< ... its run
    OutfitS       m_outfit;                 ///< the rider's look
    SnowboardBody m_body;                   ///< the rider's body
    float         m_fallClock = -1.0f;      ///< seconds since a real fall began (Tumble.h; below 0: none)
    KissCry       m_kiss;                   ///< the kiss and cry in the finish area
    TrickReplay   m_replay;                 ///< the run's replay after it (TrickReplay.h) ...
    bool          m_replayed = false;       ///< ... shown for this run
    bool          m_resultAfter = false;    ///< ... the result's kiss and cry comes after it
    float         m_kissT = -1.0f;          ///< seconds since the result began (the kiss and cry first; below 0: none)
    float         m_kissMood = 0.0f;        ///< the coach's mood at the score
    bool          m_kissCut = false;        ///< the body's next pose cuts to the bench
    Rng           m_rng{ 4711 };            ///< the judges' views
    Rng           m_lucky{ 77 };            ///< the computer rider's errors
    BoardHumanS   m_hands;                  ///< the computer's (and the checks') way of pressing
    float         m_handErr = 0.0f;         ///< ... this feature's timing error (s)
    int           m_pilotKind = -1;         ///< ... the ring it was drawn for (its kind)
    int           m_pilotBeat = -1;         ///< ... and the beat

    // The camera.
    Camera3D m_cam = {};          ///< the camera
    ChaseCam m_chase;             ///< the chase camera on the snow
    Vector3  m_camPos{};          ///< smoothed position
    Vector3  m_camTarget{};       ///< smoothed target
    float    m_fov = 50.0f;       ///< smoothed field of view
    bool     m_camCut = true;     ///< the next frame cuts

    /** @brief Builds the profile from the features. */
    void buildProfile();
    /** @brief The rider falls now (Tumble.h): thrown with the run's speed, sliding on the snow, up again in time. */
    void startFall();
    /** @brief The result begins: the kiss and cry before the tables. */
    void startResult();
    /** @brief Builds the meshes (SlopestyleSite.cpp). */
    void buildMeshes();
    /**
     * @param[in] x  along
     * @return the snow's height on the lane
     */
    float groundY( float x ) const;
    /**
     * @param[in] x  along
     * @return the snow's slope (degrees, above 0 falling)
     */
    float slopeAt( float x ) const;
    /**
     * @param[in] x  along
     * @return the lane's half width
     */
    float halfWidth( float x ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the ground anywhere
     */
    float terrainY( float x, float z ) const;
    /**
     * @brief A flight from a lip, flown on in the real steps.
     * @param[in]  pos    the centre of mass
     * @param[in]  vel    the velocity
     * @param[out] time   seconds to the touchdown
     * @param[out] apex   the highest point above the start
     * @param[out] landX  where the board touches down
     */
    void predictFlight( Vector3 pos, Vector3 vel, float &time, float &apex, float &landX ) const;
    /**
     * @param[in] p  a piece
     * @return the top of a jib at x (the rail's, the box's; the wall: the lane)
     */
    float jibTop( const PieceS &p, float x ) const;

    /** @brief A new competition. */
    void newEvent();
    /** @brief The next run: the rider at the top. */
    void toTop();
    /** @brief Off from the top. */
    void push();
    /**
     * @brief One physics step.
     * @param[in] tap   the action button went down
     * @param[in] hold  ... is held
     * @param[in] grab  the second button is held
     */
    void step( bool tap, bool hold, bool grab );
    /** @brief The take-off at a kicker's lip. */
    void takeOff();
    /** @brief The touchdown after a kicker. */
    void touchDown();
    /** @brief Off a jib: its marks. */
    void leaveJib();
    /**
     * @brief A feature's word for the player.
     * @param[in] text   the word
     * @param[in] color  its colour
     */
    void say( const std::string &text, Color color );
    /** @brief The run is over: the judges. */
    void judge();
    /**
     * @brief The computer's hands this step (the demo and the checks).
     * @param[out] tap   a press
     * @param[out] hold  the action held
     * @param[out] grab  the grab held
     */
    void pilot( bool &tap, bool &hold, bool &grab );
    /**
     * @param[out] kind   what the next ring is for (0 none, 1 a jib's start, 2 a balance beat, 3 a jib's end, 4 a lip)
     * @return seconds until the ring closes (below 0 gone by)
     */
    float nextRing( int &kind ) const;
    /** @return the rider in the world */
    Matrix bodyMatrix() const;
    /** @return the body's pose */
    BoardPoseS pose() const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /** @return the venue's name */
    std::string venueName() const { return m_spec.m_name; }
    /** @brief The HUD (SlopestyleHud.cpp). */
    void drawHud( SportContextS &c );
    /** @brief The line's menu at the top. */
    void drawPick( SportContextS &c );
};

/**
 * @brief The slopestyle checks (SlopestyleCheck.cpp).
 * @param[in,out] v  the verdict
 */
void slopestyleCheck( VerdictS &v );

/**
 * @brief A computer athlete's slopestyle run.
 * @param[in]  a        the athlete
 * @param[in]  round    the round
 * @param[in]  attempt  the run
 * @param[in]  rng      luck
 * @param[out] what     what it showed
 * @param[out] dir      its direction (no rule for it here)
 * @return the points
 */
float computerSlopeRun( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir );

}   // namespace coldgold
