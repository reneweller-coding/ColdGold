/**
 * @file XcSprint.h
 * @brief The cross-country sprint: a prologue against the clock, then heats of six on the same loop (quarterfinal,
 *        semifinal, final), 1.2 to 1.8 km, in resorts of the pool.
 *
 * The skiing is biathlon's rhythm: the weight from ski to ski, each push on the beat of a closing ring ("Perfekt!",
 * "Gut", "Zu frueh", "Zu spaet"), quicker uphill, never hammered. What the sprint adds:
 *  - the draft: right behind another skier the air drags less; a skier stays there as long as he likes;
 *  - the overtaking choice, by timing, no stick: while he sits in the draft a ring closes now and then; a tap in it
 *    slingshots him out to the free side with a burst, a tap off it costs a stumble, no tap keeps him behind;
 *  - the lunge: a ring closes at the line, a tap in it throws the boot forward (a few hundredths);
 *  - the photo finish (PhotoFinish.h) when two are closer than a tenth.
 * The tournament: all thirty qualify against the clock, the best 24 go on; four quarterfinals of six (three advance),
 * two semifinals (three advance), the final. The computer racers' skis are simulated physically in the heats the player
 * skis; the other heats are decided by their times.
 * @author Rene Weller
 */
#pragma once

#include "Biathlete.h"
#include "Broadcast.h"
#include "Breath.h"
#include "Cue.h"
#include "Fans.h"
#include "LightBeams.h"
#include "MeshBuilder.h"
#include "ResortDress.h"
#include "Sideline.h"
#include "Rng.h"
#include "Snowfall.h"
#include "SnowFx.h"
#include "SpeedFeel.h"
#include "SportRegistry.h"

#include <array>
#include <deque>
#include <string>
#include <vector>

namespace coldgold
{

constexpr float XcOvCycle = 2.4f;      ///< the overtaking ring's period while sitting in the draft (s)
constexpr float XcLungeReach = 16.0f;  ///< the lunge's ring begins this far before the line (m)

/** @brief A sprint course: a loop of 1.2 to 1.8 km in a resort of the pool, with the stadium's straight for start and finish. */
struct SprintCourseS
{
    const char *m_name;       ///< its name (the record's key)
    const char *m_resort;     ///< the pool's resort
    int         m_light;      ///< its weather (WeatherE)
    unsigned    m_seed;       ///< the loop's seed (found so that the loop can be skied: see XcSprintCheck.cpp)
    float       m_length;     ///< the loop (m)
    float       m_hills;      ///< how high its climbs go (m)
    int         m_shape;      ///< the outline (biathlonOutline())
    float       m_wobble;     ///< how far the seed shakes the outline (m)
    const char *m_note = "";    ///< a line about it, German
    const char *m_noteEn = "";  ///< ... English

    /** @return the line in the language in use */
    const char *note() const;
};

/** @return the sprint courses (appended only: the records are keyed by name) */
const std::vector<SprintCourseS> &sprintCourses();

/** @brief A metre of the loop. */
struct SprintPointS
{
    Vector3 m_pos{};          ///< the middle of the track
    Vector3 m_fwd{};          ///< along it (level)
    float   m_grade = 0.0f;   ///< rise over run
};

/** @brief The loop of a course, every metre from the line round to the line. */
struct SprintLoopS
{
    std::vector<SprintPointS> m_pts;             ///< the metres
    float                     m_length = 0.0f;   ///< the loop's length (m)
    float                     m_half = 90.0f;    ///< the stadium straight's half length (m)

    /**
     * @param[in] s  metres from the line (wraps)
     * @return the track there
     */
    SprintPointS at( float s ) const;

    /**
     * @param[in] s  metres from the line
     * @return how the track turns there (rad per metre, + to the left; over a few metres)
     */
    float curve( float s ) const;

    /**
     * @param[in] s        metres from the line
     * @param[in] v        the speed
     * @param[in] seconds  how far ahead (at that speed)
     * @param[in] grip     what a bend may push the tuck out (m/s^2)
     * @return a downhill bend there would throw a skier in the tuck at that speed
     */
    bool hotAhead( float s, float v, float seconds, float grip ) const;

    /**
     * @brief Lays out a course's loop.
     * @param[in] c  the course
     */
    void build( const SprintCourseS &c );
};

/** @brief The snow's height grid: level in the stadium, exactly under the track along it, hills away from it. */
struct SprintTerrainS
{
    std::vector<float> m_hf;           ///< heights, row by row (z), each row along x
    float              m_x0 = 0.0f;    ///< the first x
    float              m_z0 = 0.0f;    ///< ... first z
    float              m_cell = 2.5f;  ///< the spacing (m)
    int                m_nx = 0;       ///< points along x
    int                m_nz = 0;       ///< ... along z

    /**
     * @brief Builds the grid.
     * @param[in] loop  the loop
     * @param[in] seed  the course's seed (the hills)
     */
    void build( const SprintLoopS &loop, unsigned seed );

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the snow's height there
     */
    float ground( float x, float z ) const;
};

/** @brief One skier's body on the skis: the push, the glide, the heart. Biathlon's physics, with the draft. */
struct SprintBodyS
{
    float m_s = 0.0f;             ///< metres from the line
    float m_v = 0.0f;             ///< speed (m/s)
    float m_pulse = 76.0f;        ///< heart rate (bpm)
    float m_power = 0.0f;         ///< the pushes' work, fading (W)
    float m_push = 0.0f;          ///< the push's force now (N), fading
    float m_effort = 0.0f;        ///< the work of the last seconds over full power (0 .. 1)
    float m_sinceStroke = 1.0f;   ///< seconds since the last push-off
    int   m_side = 0;             ///< the ski the weight went onto last
    bool  m_sour = false;         ///< over the limit: weak until the pulse comes down
    float m_flow = 0.0f;          ///< the rhythm held (0 .. 1)
    float m_quality = 0.0f;       ///< how well the last push was timed (0 .. 1)
    int   m_timing = 0;           ///< the last push: 0 on the beat, -1 early, 1 late, 2 the same ski twice
    int   m_strokes = 0;          ///< pushes
    float m_maxPulse = 0.0f;      ///< the highest pulse

    /**
     * @param[in] grade  the slope
     * @return when the next push should come after the last (s): quicker uphill and when slow
     */
    float beat( float grade ) const;

    /**
     * @brief A push-off.
     * @param[in] side    the ski the weight goes onto
     * @param[in] grade   the slope
     * @param[in] window  how exact the timing must be (s)
     * @param[in] level   the skier's strength (1 normal)
     * @param[in] boost   a burst on top of the push (1 none)
     */
    void stroke( int side, float grade, float window, float level, float boost = 1.0f );

    /**
     * @brief One physics step.
     * @param[in] dt     seconds
     * @param[in] grade  the slope
     * @param[in] draft  the air's drag (1 in the open, below right behind another skier)
     * @param[in] tuck   the downhill tuck
     * @param[in] glide  times the snow's friction (a career's wax under the player's skis)
     */
    void step( float dt, float grade, float draft, bool tuck, float glide = 1.0f );
};

/** @brief A computer or simulated race of one skier over a course. */
struct SprintRunS
{
    float m_time = 0.0f;       ///< the loop's time (s)
    float m_maxPulse = 0.0f;   ///< the highest pulse
    float m_maxGrade = 0.0f;   ///< the steepest metre
    float m_climb = 0.0f;      ///< metres climbed
    float m_snowAbove = 0.0f;  ///< the most the snow rises above the track (m)
    float m_minRadius = 0.0f;  ///< the tightest bend (m)
    float m_crossing = 0.0f;   ///< the closest the loop comes to the stadium's banners (m)
    float m_sour = 0.0f;       ///< seconds gone sour
    float m_length = 0.0f;     ///< the loop's length (m)
    float m_bendLat = 0.0f;    ///< the most a skier in the tuck is pushed out in a downhill bend (m/s^2)
    int   m_strokes = 0;       ///< pushes
    int   m_onBeat = 0;        ///< ... on the beat
    bool  m_finished = false;  ///< over the line
};

/** @brief A simulated coarse human on the sprint: pushes where the ring closes, a little off. */
struct SprintHumanS
{
    int      m_difficulty = 1;      ///< 0 beginner, 1 normal, 2 pro (the timing window)
    unsigned m_seed = 1;            ///< his luck
    bool     m_idle = false;        ///< he does nothing at all
    float    m_error = 0.12f;       ///< how far off the beat he is at the worst (s)
};

/** @brief The cross-country sprint. */
class XcSprint : public Sport
{
public:
    /**
     * @brief The loop skied by a computer skier of the given strength.
     * @param[in] spec      the course
     * @param[in] level     the strength (1 normal)
     * @param[in] geometry  also the snow under the track, the bends and the banners (slower)
     * @return the run
     */
    static SprintRunS simulate( const SprintCourseS &spec, float level = 1.0f, bool geometry = false );

    /**
     * @brief A simulated coarse human's time against the clock (no drafting, no company).
     * @param[in] course  which course
     * @param[in] human   who he is
     * @return the run
     */
    static SprintRunS simulateHuman( int course, const SprintHumanS &human );

    /**
     * @brief The time the field is set from: a coarse human's loop divided by the middle of the field's spread.
     * @param[in] course      which course
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro
     * @return the reference time (s)
     */
    static float reference( int course, int difficulty );

    /**
     * @param[in] course  which course
     * @param[in] ratio   a time over the reference (1 the reference)
     * @param[in] ref     the reference (s)
     * @return the strength a computer skier needs to run that time
     */
    static float levelFor( int course, float ratio, float ref );

    /**
     * @brief The tournament played through by a simulated human and the computers: how far he gets (the check).
     * @param[in]  course      which course
     * @param[in]  difficulty  0 beginner, 1 normal, 2 pro
     * @param[in]  seed        the luck
     * @param[in]  idle        the human does nothing
     * @param[out] stage       the round he reached: 0 out in the prologue, 1 out in the quarterfinal, 2 the semifinal, 3 the final
     * @param[out] place       his place in the end (1 .. 30)
     * @param[out] qual        his place in the prologue
     */
    static void playTournament( int course, int difficulty, unsigned seed, bool idle, int &stage, int &place, int &qual );

    /**
     * @brief The team sprint by the times (the check): six teams, six legs over the stadium's stretch, the simulated human on
     *        legs 1, 3 and 5 (his coarse loop scaled to the leg, his exchanges a little off), his partner of the field's
     *        middle.
     * @param[in] course      which course
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro
     * @param[in] seed        the luck
     * @param[in] idle        the human does nothing
     * @return the team's place (1 .. 6)
     */
    static int playTeamSprint( int course, int difficulty, unsigned seed, bool idle );

    /**
     * @brief Builds the course.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  which course
     */
    XcSprint( SportContextS &c, int place );
    ~XcSprint() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override;
    bool    finished() const override { return m_phase == PhaseE::OVER; }
    int     humanPlace( int human ) const override;
    int     fieldSize() const override { return m_quick == 2 || m_team ? 6 : 30; }
    std::string guide( const SportContextS &c ) const override;
    float       guideHeight() const override { return 0.2f; }
    Camera3D   *camera() override { return &m_cam; }
    bool        takeCloseFinish( CloseFinishS &out ) override;
    void        replayAt( SportContextS &c, float t ) override;
    Vector3     finishLinePoint() const override;

private:
    /** @brief The rounds. */
    enum class StageE : int
    {
        QUAL = 0,      ///< the prologue
        QUARTER = 1,   ///< four heats
        SEMI = 2,      ///< two heats
        FINAL = 3      ///< the final
    };

    /** @brief Where the player is in it. */
    enum class PhaseE : int
    {
        INTRO,    ///< before the round: who races, the key to start
        START,    ///< at the line
        RACE,     ///< racing
        RESULT,   ///< the heat's result
        OVER      ///< the whole event is over
    };

    /** @brief One of the thirty. */
    struct EntryS
    {
        std::string m_name;           ///< shown name
        std::string m_nation;         ///< three letters
        int         m_human = -1;     ///< the player (0, 1), or -1 a computer
        float       m_ratio = 1.0f;   ///< a computer's time over the reference
        float       m_level = 1.0f;   ///< its strength on the skis
        float       m_qual = 0.0f;    ///< the prologue's time (s)
        int         m_qualPlace = 0;  ///< ... its place
        int         m_out = 4;        ///< the round it went out in (0 prologue .. 3 the final: 4 not out yet)
        int         m_heatPlace = 0;  ///< its place in its last heat
        float       m_heatTime = 0.0f;   ///< its time there (s)
        float       m_teamTime = 0.0f;   ///< the team sprint: the team's time after the legs so far (s)
        int         m_place = 0;      ///< its final place (0 not yet known)
    };

    /** @brief One skier in a heat on the course. */
    struct SkierS
    {
        int         m_entry = -1;          ///< which of the thirty
        SprintBodyS m_b;                   ///< the body on the skis
        Biathlete   m_fig;                 ///< the figure
        float       m_lat = 0.0f;          ///< across the track (m, + to the left)
        float       m_latGoal = 0.0f;      ///< where he is going
        bool        m_human = false;       ///< the player's
        float       m_level = 1.0f;        ///< the computer's strength
        float       m_err = 0.0f;          ///< the computer's error on the beat
        float       m_finish = -1.0f;      ///< the time over the line (-1 not yet)
        int         m_place = 0;           ///< the place in the heat now
        float       m_draft = 1.0f;        ///< the air's drag now
        float       m_ovClock = 0.0f;      ///< the overtaking ring's clock
        float       m_ovWait = 2.0f;       ///< the computer: seconds until it slingshots
        float       m_boost = 1.0f;        ///< the next push's burst
        float       m_lunged = 0.0f;       ///< the lunge's bonus (s)
        bool        m_lungeDone = false;   ///< the lunge has been given
        float       m_delay = 0.0f;        ///< the team sprint: seconds into the leg before he may go (his team's gap)
        int         m_body = 0;            ///< 0 male, 1 female
        Color       m_suit{ 200, 200, 200, 255 };   ///< the suit
        int         m_bib = 1;             ///< the start number
        float       m_yaw = 0.0f;          ///< heading
        Vector3     m_pos{};               ///< feet
        float       m_slip = 0.0f;         ///< seconds of a stumble left
        float       m_fallT = -1.0f;       ///< a fall (the skis caught in another's, a bad tap right behind him): seconds since (below 0: none)
        float       m_fallV = 0.0f;        ///< ... the speed it began with
        int         m_strokeSide = 0;      ///< the side to push next
    };

    /** @brief A moment of the heat's last seconds (for the photo finish's replay). */
    struct FrameS
    {
        float                       m_t = 0.0f;   ///< the race clock
        std::array<BiathleteInS, 6> m_in{};       ///< what each figure was doing
        std::array<bool, 6>         m_on{};       ///< that skier exists
    };

    int            m_index = 0;       ///< which course
    SprintCourseS  m_spec{};          ///< the course
    SprintLoopS    m_loop;            ///< its loop
    SprintTerrainS m_terrain;         ///< its snow
    bool           m_forcedFall = false;   ///< COLDGOLD_FALL has thrown the player in this heat
    const ResortS *m_resort = nullptr;   ///< its resort
    LightS         m_light;           ///< its light
    int            m_gfx = 2;         ///< graphics level
    Mesh           m_ground = {};     ///< the snow
    Mesh           m_track = {};      ///< the groomed track
    Mesh           m_stadium = {};    ///< stands, arch, boards, masts
    Mesh           m_signs = {};      ///< the boards' print
    Mesh           m_lamps = {};      ///< floodlights
    std::vector<BeamS> m_floods;      ///< their beams
    Mesh           m_ski = {};        ///< a ski
    Mesh           m_pole = {};       ///< a pole
    Fans           m_fans;            ///< the crowd
    Sideline       m_people;          ///< the starter at the line, the coaches beside the track (Sideline.h)
    ResortDressing m_dress;           ///< the resort's village, lifts and forest
    Snowfall       m_snowfall;        ///< flakes
    SnowFx         m_fx;              ///< the finishers' hockey stops (SnowFx.h)
    unsigned       m_stopMask = 0u;   ///< which skiers have stopped so (a bit each)
    ChaseCam       m_chase;           ///< the chase camera
    Camera3D       m_cam = {};        ///< the camera
    float          m_clock = 0.0f;    ///< seconds since built

    // The tournament.
    std::vector<EntryS>           m_field;        ///< the thirty
    StageE                        m_stage = StageE::QUAL;   ///< the round
    PhaseE                        m_phase = PhaseE::INTRO;  ///< where the player is
    std::vector<std::vector<int>> m_heats;        ///< the round's heats (entries)
    int                           m_heat = 0;     ///< the heat on now
    int                           m_humanNow = 0; ///< the player skiing now
    int                           m_humansDone = 0;   ///< players through the prologue so far
    int                           m_players = 1;  ///< one or two
    int                           m_difficulty = 1;   ///< the field's strength
    bool                          m_female = false;   ///< women's or men's
    bool                          m_demo = false;     ///< the computer plays
    int                           m_design = 0;       ///< player one's look
    float                         m_ref = 200.0f;     ///< the field's reference time (s)
    unsigned                      m_seed = 7u;        ///< the event's luck
    bool                          m_tutorialOn = false;   ///< "Erste Schritte"
    bool                          m_event = false;    ///< one competition of the winter games
    bool                          m_eventOver = false;   ///< ... over, its result seen
    int                           m_quick = 0;        ///< the short form (Sport.h): 1 prologue and final, 2 one heat of six
    bool                          m_team = false;     ///< the team sprint (the places after the courses): six teams of two, six legs
    int                           m_leg = 0;          ///< ... the leg on now (0 .. 5; 6 over)
    bool                          m_partnerLeg = false;   ///< ... the leg just shown was the computer partner's (no picture of it)
    bool                          m_done = false;     ///< back to the menu
    bool                          m_newBest = false;  ///< the prologue was the best
    Rng                           m_rng{ 77 };        ///< randomness

    // The heat on the course.
    std::vector<SkierS>           m_sk;           ///< the skiers on the loop now
    float                         m_time = 0.0f;  ///< the heat's clock
    SplitBoard                    m_board{ 3 };   ///< the television's split banners (the heat's first skier is the leader)
    float                         m_phaseTime = 0.0f;   ///< seconds in the phase
    int                           m_me = -1;      ///< the player's skier (-1: the demo follows the first)
    int                           m_stickSide = 0;   ///< where the stick is
    CueVerdictE                   m_verdict = CueVerdictE::NONE;   ///< how the last push met the beat
    float                         m_verdictAge = 9.0f;   ///< seconds since
    CueVerdictE                   m_ovVerdict = CueVerdictE::NONE;   ///< how the last overtaking tap met its ring
    float                         m_ovAge = 9.0f;     ///< seconds since
    CueVerdictE                   m_lungeVerdict = CueVerdictE::NONE;   ///< how the lunge met its ring
    float                         m_lungeAge = 9.0f;  ///< seconds since
    float                         m_window = 0.14f;   ///< how exact the timing must be (s)
    int                           m_finished = 0;     ///< how many are over the line
    std::vector<int>              m_order;        ///< the finishers in order (skier numbers)
    bool                          m_tuck = false;     ///< the player's tuck
    float                         m_cheer = 0.0f;     ///< the crowd's mood
    float                         m_resultTime = 0.0f;   ///< the player's time of this heat (s)
    int                           m_resultPlace = 0;     ///< ... his place in it
    bool                          m_resultAdvance = false;   ///< ... and he goes on

    // The photo finish.
    std::deque<FrameS>            m_ring;         ///< the last seconds of the heat
    bool                          m_closeReady = false;   ///< a close finish waits to be taken
    CloseFinishS                  m_close;        ///< ... what it is
    float                         m_closeFrom = 0.0f;   ///< the replay's start (race clock)
    float                         m_replayT = -1.0f;    ///< seconds into the replay (-1: not replaying)
    std::array<Biathlete, 6>      m_replayFig;    ///< the replay's figures
    int                           m_replaySkiers = 0;   ///< how many figures the replay shows
    std::array<int, 6>            m_replayEntry{};      ///< the replay figures' entries
    float                         m_replayLast = -1.0f; ///< where the replay's figures have been brought to
    Camera3D                      m_liveCam = {};   ///< the camera kept while the replay shows its own
    Vector3                       m_linePoint{};    ///< the line's middle

    /** @brief Lays out the loop, the snow and the scenery. */
    void buildCourse();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /** @brief The thirty: names, strengths, the prologue's times. */
    void newEvent();
    /**
     * @brief The round's heats from the field (seeded in the snake).
     * @param[in] c  the context
     */
    void setupRound( SportContextS &c );
    /**
     * @brief The next thing the player has to ski: the next heat with a player in it, or the end of the round.
     * @param[in,out] c  the context
     */
    void nextHeat( SportContextS &c );

    /**
     * @brief The team sprint: its six teams (five of the computers' pairs and the players'), then its first leg.
     * @param[in,out] c  the context
     */
    void teamSetup( SportContextS &c );

    /**
     * @brief The team sprint's leg on now: a player's leg is skied on the stadium's last stretch, each team's skier
     *        starting his team's gap after the leader (a pursuit); the computer partner's leg is decided by the times.
     * @param[in,out] c  the context
     */
    void teamLeg( SportContextS &c );

    /** @return the team sprint's leg length (m): the loop's last stretch through the stadium */
    float teamLegLength() const { return std::min( m_loop.m_length, 650.0f ); }

    /** @return the team sprint's player skis the leg on now (else his computer partner) */
    bool teamHumanLeg() const { return m_players > 1 || m_leg % 2 == 0; }
    /**
     * @brief Puts the skiers of the heat on the line.
     * @param[in] c     the context
     * @param[in] heat  its entries (up to six; the prologue: the player alone)
     */
    void lineUp( SportContextS &c, const std::vector<int> &heat );
    /**
     * @brief The heat on the course is over: the result, who goes on.
     * @param[in,out] c  the context
     */
    void heatOver( SportContextS &c );
    /**
     * @brief The round is complete: the next one, or the end.
     * @param[in,out] c  the context
     */
    void roundOver( SportContextS &c );
    /**
     * @brief Decides a heat the player does not ski: by the times.
     * @param[in] heat  its entries
     */
    void decideHeat( const std::vector<int> &heat );
    /** @brief The final places of everybody once the event is over. */
    void settle();

    /**
     * @param[in] s  a skier
     * @return his place in the heat now (the finishers first, then by the loop's progress)
     */
    int placeNowOf( int s ) const;

    /**
     * @brief The heat's physics for one step: the computers' pushes, the drafting, the overtaking, the lunge, the finish.
     * @param[in,out] c    the context
     * @param[in]     in   the player's controls (for the player's skier)
     * @param[in]     dt   seconds
     */
    void raceStep( SportContextS &c, const InputS &in, float dt );

    /**
     * @param[in] s  a skier
     * @return the skier right ahead of him in his draft (the nearest within 3 m, 1.1 m across), or -1
     */
    int ahead( int s ) const;

    /**
     * @brief A skier's slingshot out of the draft.
     * @param[in,out] s      the skier
     * @param[in]     level  how well it was timed (1 perfect .. 0.4 good)
     * @param[in]     other  the skier he passes
     */
    void slingshot( SkierS &s, float level, const SkierS &other );

    /**
     * @brief Poses one skier's figure.
     * @param[in]     figure  the bodies
     * @param[in,out] s       the skier
     * @param[in]     dt      seconds
     */
    void poseSkier( const Figure &figure, SkierS &s, float dt );

    /**
     * @param[in] s  a skier
     * @return the figure's input now
     */
    BiathleteInS figureIn( const SkierS &s ) const;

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
     * @brief The heat's or the round's table.
     * @param[in,out] c  what the game hands over
     */
    void drawResult( SportContextS &c );

    /**
     * @brief Draws one skier.
     * @param[in,out] c      the context
     * @param[in]     fig    his figure
     * @param[in]     body   0 male, 1 female
     * @param[in]     suit   the suit
     * @param[in]     bib    the number
     */
    void drawSkier( SportContextS &c, const Biathlete &fig, int body, Color suit, int bib, const LooksS &looks = {} );

    /** @return the name of the round now */
    std::string stageName() const;
    /**
     * @param[in] e  a player's entry
     * @return how far he got, in words
     */
    std::string stageReached( const EntryS *e ) const;
    /** @return the skier the camera and the HUD follow (null: none) */
    const SkierS *focus() const;
};

/**
 * @brief The sprint's checks: the courses and their resorts, the field's numbers, the simulated coarse human through the
 *        tournament.
 * @param[in,out] v  the verdict
 */
void checkXcSprint( VerdictS &v );

/** @return Langlauf-Sprint: its entry for the menu, the game and the checks */
const SportInfoS &xcSprintInfo();

}   // namespace coldgold
