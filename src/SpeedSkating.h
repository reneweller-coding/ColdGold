/**
 * @file SpeedSkating.h
 * @brief Speed skating on the outdoor 400 m oval: the distances in pairs (500 m, 1000 m, 1500 m, 5000 m, the women
 *        3000 m), two skaters side by side in their lanes, changing lanes on every lap's crossing straight (the one
 *        coming from the outer lane has the right of way), the field's other pairs before and after; and the mass
 *        start: sixteen laps in a pack, sprints for points after laps 4, 8 and 12, the final sprint.
 *
 * The player skates in rhythm, as the slalom's player turns: each push is a tap on the left or the right trigger (a
 * key), in turn, as a ring closes on the next side's button; the push runs its length by itself and is as strong as
 * the trigger's travel in its first tenth of a second, whole on the beat (quickening with the speed), weaker early or
 * late. In the curves the skater crosses over on the inner line by himself: a bad rhythm carries him wide (a longer way;
 * on the hard level a very bad one to the lane's line and out); the stick only tightens the line a little. The hands are
 * on the back by themselves, the action held is the sprint (the arms swing, more power, the legs tire faster); a
 * prompt before the line shows the moment for the lunge, a new press throws the blade over it (by itself on easy).
 *
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "SkateCore.h"
#include "SkatePack.h"
#include "SkateVenue.h"
#include "SpeedFeel.h"
#include "Snowfall.h"
#include "SnowFx.h"
#include "Sport.h"
#include "Training.h"

#include <deque>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The speed skating places: the distances. */
enum SpeedPlaceE : int
{
    SP_500 = 0,   ///< 500 m: a straight and a lap
    SP_1000,      ///< 1000 m: two and a half laps
    SP_1500,      ///< 1500 m: three and three quarter laps
    SP_LONG,      ///< 5000 m (the women 3000 m)
    SP_MASS,      ///< the mass start: 16 laps
    SP_TEAM,      ///< the team pursuit: three skaters a team, eight laps (the women six)
    SpeedPlaces
};

/** @brief One of the field. */
struct SpeedEntryS
{
    std::string m_name;          ///< shown name
    std::string m_nation;        ///< three letters ("" for the players)
    int         m_human = -1;    ///< the player (0, 1), -1 the computer
    float       m_level = 1.0f;  ///< computer: its strength
    float       m_time = 0.0f;   ///< its time (0: not yet; below 0: disqualified or out)
    int         m_pair = 0;      ///< pairs: which pair it skates in (0 the first)
    int         m_lane = 0;      ///< pairs: its start lane (0 inner, 1 outer)
    int         m_points = 0;    ///< mass start: its points
    int         m_over = 0;      ///< mass start: its place over the line (0 not yet)
    std::string m_note;          ///< why it is out
};

/** @brief Where a pair's skater starts so that both skate the distance (the staggered start). */
struct LaneStartS
{
    float m_t0 = 0.0f;          ///< the start (track coordinate)
    float m_finishP = 0.0f;     ///< metres of t from it to the finish
    int   m_lane = 0;           ///< the start lane
    int   m_crossings = 0;      ///< lane changes on the way
    float m_skated = 0.0f;      ///< metres along the lanes' measured lines
};

/** @brief A pair's race: the two skaters in their lanes, their lane changes, their laps. */
struct PairRaceS
{
    SkaterS    m_sk[2];                      ///< 0 started in the inner lane, 1 in the outer one
    LaneStartS m_start[2];                   ///< their starts
    int        m_crossing[2] = { -1, -1 };   ///< changing lanes now: from which lane (-1 not)
    bool       m_armed[2] = { true, true };  ///< the next crossing straight changes the lane
    float      m_delay[2] = {};              ///< giving way: the lane change begins so many metres later
    float      m_dl[2] = { 0.8f, 0.8f };     ///< the line within the lane (m out from its inner edge)
    int        m_laps[2] = {};               ///< passes of the finish line
    float      m_lapStart[2] = {};           ///< the clock at the last pass
    float      m_lastLap[2] = {};            ///< the last lap's time (s)
    float      m_blockCool[2] = { 9.0f, 9.0f };   ///< seconds since a block was hit
    bool       m_warned[2] = {};             ///< warned in this curve that the lane's line is near
    float      m_clock = 0.0f;               ///< seconds since the gun
};

/** @brief Something that happened in a pair's race. */
struct PairEventS
{
    int m_kind = 0;    ///< 0 gave way at the crossing, 1 hit a block, 2 out of the lane in a curve, 3 a lap passed, 4 near the line
    int m_who = 0;     ///< which skater of the pair
};

/** @brief The speed skating check's numbers for one distance. */
struct SpeedCheckS
{
    float m_best = 0.0f;        ///< the best computer skater's time (s)
    float m_slowest = 0.0f;     ///< the field's slowest on the hard level (s)
    float m_laps = 0.0f;        ///< laps of the distance
    int   m_crossings = 0;      ///< lane changes of a skater
    float m_skated[2] = {};     ///< metres skated from the inner and the outer start lane
    float m_stagger = 0.0f;     ///< the outer start ahead of the inner one (m)
    float m_reserve = 0.0f;     ///< the best's reserve left at the line (share)
    float m_split = 0.0f;       ///< the best's first pass of the finish line (s; the 500 m's 100 m)
    float m_sourAt = 1.0f;      ///< the share of the race at which the best's legs first went sour (1: never)
    float m_onBeat = 0.0f;      ///< its pushes on the beat (share)
    int   m_ranked = 0;         ///< mass start: skaters ranked
    int   m_points = 0;         ///< mass start: points given out
    bool  m_pointsOk = false;   ///< mass start: the sprints' points went to the right skaters
};

/** @brief A simulated player's race (the checks): what he did and where it put him among the computer's field. */
struct HumanRunS
{
    float m_time = 0.0f;       ///< his time over the line (s; 0: did not finish)
    bool  m_finished = false;  ///< over the line
    bool  m_out = false;       ///< disqualified (out over the lane line)
    bool  m_warned = false;    ///< warned that the lane line was near
    int   m_rank = 0;          ///< his place among the field's sixteen (the mass start: among its fourteen)
    float m_best = 0.0f;       ///< the computer field's best time (s)
    float m_last = 0.0f;       ///< ... and its last
    float m_dlMax = 0.0f;      ///< how far out of the inner line a curve carried him (m)
    float m_onBeat = 0.0f;     ///< his taps on the beat (share)
};

/** @brief Metres of the training drill's start: the first hundred. */
constexpr float SkateDrillMetres = 100.0f;

/** @brief Seconds a drill's try may take before it counts as not arrived. */
constexpr float SkateDrillLimit = 16.0f;

/**
 * @brief Judges a try of the speed skating start drill.
 * @param[in] time     seconds from the gun to the hundred metres
 * @param[in] reached  the skater got there in time
 * @param[in] pushes   pushes on the way
 * @param[in] onBeat   ... of them on the beat
 * @return the try: its value the time (the limit when not arrived), perfect when every push (at least four) was on the beat
 */
DrillTryS judgeSkateDrill( float time, bool reached, int pushes, int onBeat );

/**
 * @param[in] place  a place (venue * distances + distance)
 * @return its own light (WeatherE) as the race takes it: the classic oval's by distance, the other venues' own
 */
int speedSkatingLight( int place );

/** @brief Speed skating. */
class SpeedSkating : public Sport
{
public:
    /**
     * @brief A computer race without a window: the best skater alone (or the mass start's whole pack).
     * @param[in] place   the distance (SpeedPlaceE)
     * @param[in] female  the women's field
     * @return the numbers
     */
    static SpeedCheckS simulate( int place, bool female );

    /**
     * @brief A race of a simulated player without a window: he taps in turn on the beat give or take an error, now and
     *        then misses a beat, never touches the stick, and sprints over his last metres if he is told to.
     * @param[in] place         the distance (SpeedPlaceE)
     * @param[in] female        the women's
     * @param[in] difficulty    0 easy .. 2 hard
     * @param[in] error         how far off the beat his taps come (s, either way)
     * @param[in] miss          the chance that he misses a beat
     * @param[in] sprintMetres  he holds the sprint over this many last metres (negative: the whole race; 0 never)
     * @param[in] seed          randomness
     * @return his race, with the computer's field's times for the place
     */
    static HumanRunS simulateHuman( int place, bool female, int difficulty, float error, float miss, float sprintMetres, unsigned seed );

    /**
     * @brief The start drill's try without a window: a skater pushing in turn, each push this much after its beat.
     * @param[in] late  how late each push comes (share of the beat; below -1: no push at all)
     * @return the drill's judgement
     */
    static DrillTryS simulateDrill( float late );

    /**
     * @brief A team pursuit without a window: a computer team alone on the oval.
     * @param[in] female  the women's (six laps, else eight)
     * @param[in] level   the team's strength (1 the best)
     * @param[in] seed    randomness
     * @return the numbers (m_best: the third skater's time, m_laps, m_crossings: lead changes, m_reserve: the last skater's reserve left)
     */
    static SpeedCheckS simulateTeam( bool female, float level, unsigned seed );

    /**
     * @param[in] o         the oval
     * @param[in] distance  metres
     * @param[in] tFinish   the finish line (track coordinate)
     * @param[in] lane      the lane at the finish (0 inner, 1 outer)
     * @return where that skater starts
     */
    static LaneStartS laneStart( const OvalS &o, float distance, float tFinish, int lane );

    /**
     * @param[in] place   a distance
     * @param[in] female  the women's
     * @return its metres
     */
    static float distanceOf( int place, bool female );

    /**
     * @param[in] place   a distance
     * @param[in] female  the women's
     * @return its records' name ("1500 m", "3000 m (F)")
     */
    static std::string recordKey( int place, bool female );

    /**
     * @brief Builds the oval and the field.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the distance
     */
    SpeedSkating( SportContextS &c, int place );
    ~SpeedSkating() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override;
    bool        finished() const override { return m_phase == PhaseE::RESULT; }
    int         humanPlace( int human ) const override;
    int         fieldSize() const override { return static_cast<int>( m_field.size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideHeight() const override { return 0.16f; }
    Camera3D   *camera() override { return &m_cam; }
    bool        takeCloseFinish( CloseFinishS &out ) override;
    void        replayAt( SportContextS &c, float t ) override;
    Vector3     finishLinePoint() const override;

private:
    /** @brief Where the race is. */
    enum class PhaseE
    {
        INTRO,    ///< at the start line, waiting
        READY,    ///< "Ready": crouched, still
        RACE,     ///< after the gun
        RESULT    ///< over: the standings
    };

    // The place.
    int         m_place = 0;          ///< SpeedPlaceE: the distance
    int         m_site = 0;           ///< the venue (longSites())
    bool        m_indoor = false;     ///< in a hall
    bool        m_mass = false;       ///< the mass start
    bool        m_team = false;       ///< the team pursuit
    bool        m_packed = false;     ///< a pack on the ice (the mass start or the team pursuit)
    bool        m_assistPass = false; ///< the overtake and the lead change happen on the beat by themselves (assist( c, AssistE::SECOND ))
    int         m_teamEntry[2] = { 0, 1 };   ///< team pursuit: the two teams on the ice (entries of the field)
    bool        m_female = false;     ///< the women's field
    float       m_distance = 500.0f;  ///< metres
    std::string m_title;              ///< "1500 m"
    OvalS       m_oval;               ///< the 400 m oval
    float       m_tFinish = 106.75f;  ///< the finish line
    float       m_crossFrom = 0.0f;   ///< the crossing zone on the back straight
    float       m_crossTo = 0.0f;     ///< ... its end
    SkateVenue  m_venue;              ///< the venue
    SkateMeshesS m_meshes;            ///< skates, glasses
    LightS      m_light;              ///< the light
    Snowfall    m_snowfall;           ///< flakes
    SnowFx      m_iceFx;              ///< the blades' scratches and shavings (SnowFx.h)
    bool        m_iceStop[4] = {};    ///< each skater's stop has thrown its shavings
    bool        m_night = false;      ///< floodlit

    // The race.
    PhaseE      m_phase = PhaseE::INTRO;   ///< where it is
    float       m_phaseTime = 0.0f;   ///< seconds in it
    float       m_clock = 0.0f;       ///< seconds since built
    float       m_raceTime = 0.0f;    ///< seconds since the gun
    float       m_gunAt = 1.3f;       ///< seconds after "Ready" the gun goes
    std::vector<SpeedEntryS> m_field; ///< everybody
    PairRaceS   m_duo;                ///< pairs: the two on the ice
    int         m_duoEntry[2] = { 0, 1 };   ///< ... their entries in the field
    std::vector<float> m_passAt[2];   ///< ... the race clock at each of their passes of the line (the television's splits)
    PackRace    m_pack;               ///< mass start: everybody on the ice
    std::vector<int> m_packEntry;     ///< ... their entries in the field
    int         m_sprintsDone = 0;    ///< mass start: intermediate sprints scored
    std::vector<int> m_sprintOrder[4];///< ... who got each sprint's points (field entries)
    int         m_humanPair = 0;      ///< pairs: the players' pair
    int         m_pairs = 8;          ///< pairs in the field
    int         m_falseStarts[2] = {};///< per skater on the ice
    std::string m_message;            ///< a word on the screen
    float       m_messageTime = -1.0f;   ///< seconds it has been shown
    int         m_messageFor = -1;    ///< for which player (-1 everybody)
    bool        m_newBest[2] = {};    ///< the players set a best time
    float       m_cheer = 0.0f;       ///< the crowd's mood
    float       m_beatFelt[2] = {};   ///< the pad has ticked for the window open now
    bool        m_assistLunge = false;   ///< the lunge at the line happens by itself (assist( c, AssistE::LUNGE ))
    bool        m_evPass = false;     ///< a player swung out round another this frame (the tutorial)
    bool        m_evSwing = false;    ///< a player swung out of the team's lead this frame (the tutorial)
    int         m_tutPushes = 0;      ///< the tutorial: the first player's pushes seen so far
    int         m_tutOnBeat = 0;      ///< ... of them on the beat
    bool        m_counted = false;    ///< the result was kept

    // Players and settings.
    int         m_players = 1;        ///< one or two
    int         m_difficulty = 1;     ///< 0 easy .. 2 hard
    bool        m_demo = false;       ///< the computer skates the players' skaters too
    bool        m_event = false;      ///< a competition of the winter games
    bool        m_drill = false;      ///< the training drill: the first hundred metres, ten times
    DrillBookS  m_book;               ///< its tries
    bool        m_drillJudged = false;   ///< this try has its verdict
    bool        m_eventOver = false;  ///< ... over
    bool        m_done = false;       ///< back to the menu
    bool        m_closeup = false;    ///< --closeup: the camera round the skater
    float       m_closeAngle = 0.0f;  ///< --angle: the close-up from one side only (degrees; 0 orbiting)
    int         m_design = 0;         ///< player one's look
    SkateControls m_controls;         ///< the players' triggers, sticks, buttons
    SkateInputS m_in[2];              ///< this frame's
    bool        m_gamepad = false;    ///< hints name the pad
    Rng         m_rng{ 99 };          ///< randomness

    // The coaches in the infield.
    struct CoachS
    {
        Vector3             m_pos{};       ///< feet
        float               m_yaw = 0.0f;  ///< facing
        int                 m_body = 0;    ///< body
        float               m_shout = 0.0f;   ///< an arm up, calling the lap time (0..1)
        std::vector<Matrix> m_bones;       ///< skin matrices
        Matrix              m_world{};     ///< body to world
        Matrix              m_capAt{};     ///< the cap (body space)
    };
    std::vector<CoachS> m_coaches;    ///< the coaches

    // The view.
    Camera3D    m_cam = {};           ///< the camera
    Vector3     m_followed{};         ///< the skater it follows: his feet
    ChaseCam    m_chase;              ///< smooths and shakes the camera (SpeedFeel.h)
    int         m_view = 0;           ///< 0 the chase camera low behind, 1 the television's low alongside, 2 high over the oval
    /** @brief The pair's poses at one moment (the photo finish's replay is made of these). */
    struct PoseFrameS
    {
        float   m_t = 0.0f;   ///< the pair's clock (s)
        SkaterS m_sk[2];      ///< the two skaters then
    };
    std::deque<PoseFrameS> m_ring;           ///< the last seconds of the pair
    bool         m_closeReady = false;       ///< a close finish waits to be taken
    CloseFinishS m_close;                    ///< ... what it says
    float        m_closeFrom = 0.0f;         ///< the pair's clock at the replay's start
    float        m_replayT = -1.0f;          ///< seconds into the replay (below 0: live)
    SkaterS      m_replaySk[2];              ///< the skaters as the replay shows them
    float        m_swishAt = 0.0f;     ///< the distance board last passed (m skated)
    bool         m_lungeNoted[2] = {};     ///< the players' blades thrown at the line have been noted for the recap
    bool         m_curveNoted[2] = {};     ///< ... and their last curves

    /** @brief A new race: the field, the pairs' times so far, the start. */
    void newRace();
    /**
     * @brief The drill's frame: the hundred metres judged, a look at the verdict, the next try or the summary.
     * @param[in] press  the action was pressed
     * @param[in] dt     seconds
     */
    void updateDrill( bool press, float dt );
    /**
     * @brief The drill's display: its name, the clock, the rhythm panel, the tries, the verdict, the summary.
     * @param[in,out] c  what the game hands over
     */
    void drillHud( SportContextS &c );
    /** @brief The team pursuit's field: the players' team (or both), the computer's teams, their times. */
    void newTeams();
    /**
     * @brief One step of the team pursuit.
     * @param[in] dt  seconds
     */
    void stepTeam( float dt );
    /** @brief The players' pair (or the pack) on the start line. */
    void lineUp();
    /** @brief The computer pairs race (without being seen): their times. */
    void raceOthers( bool after );
    /**
     * @brief A computer pair's race, simulated.
     * @param[in,out] a  one skater's entry
     * @param[in,out] b  the other's
     */
    void simulatePair( SpeedEntryS &a, SpeedEntryS &b );

    /**
     * @brief One step of a pair's race.
     * @param[in] dt  seconds
     */
    void stepPair( float dt );
    /**
     * @brief One step of the mass start.
     * @param[in] dt  seconds
     */
    void stepMass( float dt );
    /** @brief The race is over: times into the field, records, the standings. */
    void finishRace( SportContextS &c );
    /** @return the field's order: the times (pairs) or the points (mass start) */
    std::vector<int> standings() const;

    /**
     * @brief A word on the screen for a while.
     * @param[in] text    the word
     * @param[in] player  for whom (-1 everybody)
     */
    void say( const std::string &text, int player = -1 );

    /**
     * @param[in] human  a player
     * @return its skater on the ice, or null
     */
    SkaterS *skaterOf( int human );
    /**
     * @param[in] human  a player
     * @return its skater on the ice, or null
     */
    const SkaterS *skaterOf( int human ) const;

    /** @brief Builds the coaches. */
    void placeCoaches();
    /**
     * @brief Poses the coaches.
     * @param[in] figure  the bodies
     * @param[in] dt      seconds
     */
    void updateCoaches( const Figure &figure, float dt );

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
     * @brief A player's panel at the bottom: the stroke cue, the speed, the legs and the sprint.
     * @param[in] c      what the game hands over
     * @param[in] human  which player
     * @param[in] x      its middle
     */
    void drawPlayerPanel( SportContextS &c, int human, float x );
    /**
     * @brief The standings as a table.
     * @param[in] ui    text
     * @param[in] area  where
     */
    void drawStandings( const Ui &ui, Rectangle area ) const;
};

}   // namespace coldgold
