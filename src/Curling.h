/**
 * @file Curling.h
 * @brief Curling against the computer on an open-air sheet: the skip's broom shows where to aim, the turn decides
 *        which way the stone curls, a needle running over the weight scale how hard it goes; then the sweepers run
 *        beside it, and holding the button sweeps (the stone goes further and curls less). Four ends of four stones a
 *        team; the stones closest to the button score.
 * @author Rene Weller
 */
#pragma once

#include "CurlerPose.h"
#include "Cue.h"
#include "Embrace.h"
#include "Fans.h"
#include "MeshBuilder.h"
#include "Rng.h"
#include "Snowfall.h"
#include "Sport.h"

#include <memory>
#include <vector>

namespace coldgold
{

class IceHall;

struct VerdictS;

/** @brief Where the sheet lies: its name, its light, its scenery. */
struct VenueS
{
    const char *m_name;    ///< shown name
    const char *m_note;    ///< one line about it
    const char *m_noteEn;  ///< ... in English
    int         m_light;   ///< lightPreset()
    unsigned    m_seed;    ///< scenery
    const char *m_key = "";       ///< stable key (never renamed or reordered; only appended)
    const char *m_resort = "";    ///< the pool resort it lies in (Resort.h key; "" for the four classic lakes)
    int         m_hall = -1;      ///< HallKindE of the building (IceHall.h; OPEN_AIR: the resort's frozen lake); -1 the classic lake
    float       m_fill = 0.6f;    ///< how full the stands are 0 .. 1
    float       m_pace = 1.0f;    ///< the ice's speed: above 1 a stone of the same weight runs further
    float       m_curl = 1.0f;    ///< how much a turning stone curls on it

    /** @return the line about it in the language */
    std::string note() const;
    /** @return the resort and nation for the place chooser's column ("Silverpass, AUT"), empty for the classic lakes */
    std::string resortColumn() const;
};

/** @brief The curling venues: four classic lakes, then arenas, old halls, club halls and open-air sheets of the resorts. */
const std::vector<VenueS> &curlingVenues();

/**
 * @param[in] place  a venue's number
 * @return its resort and nation for the place chooser's column
 */
std::string curlingPlaceResort( int place );

/**
 * @brief Curling's checks beyond the computer's own games (Sim.cpp has those): the venues (number, resorts, halls, ice) and
 *        the simulated coarse human against the computer on every level.
 * @param[in,out] v  the verdict
 */
void checkCurlingHuman( VerdictS &v );

struct TutorialS;

/** @return curling's "Erste Schritte": the skip's suggestions, the weight on the needle's mark, sweeping at the call */
const TutorialS *curlingTutorial();

/** @brief A stone on the sheet (x along from the near hack, y across; metres). */
struct StoneS
{
    Vector2 m_pos{};           ///< centre
    Vector2 m_vel{};           ///< velocity (m/s)
    float   m_spin = 0.0f;     ///< +1 turned clockwise (curls to the right), -1 the other way, 0 none
    float   m_turn = 0.0f;     ///< the handle's angle (rad)
    int     m_team = 0;        ///< 0 the player (red), 1 the computer (yellow)
    bool    m_inPlay = true;   ///< still on the sheet
    bool    m_touched = false; ///< has hit another stone (saves it from the hog line rule)
};

/** @brief A delivery: the aim, the weight, the turn. */
struct ShotS
{
    float m_broom = 0.0f;   ///< where the skip's broom stands across the tee line (m)
    float m_speed = 2.2f;   ///< speed at the release (m/s)
    float m_spin = 1.0f;    ///< +1 clockwise, -1 counter-clockwise
};

/** @brief The curling check without a window: the stones' physics, the rules and a computer game. */
struct CurlingCheckS
{
    float m_drawMiss = 0.0f;      ///< lone draws to the house and to guards: the largest miss of the aimed spot (m)
    float m_curl[2] = {};         ///< a draw aimed straight at the button, out-turn and in-turn: where it stops across (m)
    float m_sweepGain = 0.0f;     ///< how much further a draw runs when swept all the way (m)
    bool  m_takeout = false;      ///< a hit clears a stone off the button
    float m_momentum = 0.0f;      ///< a head-on hit: momentum after / before
    bool  m_hogRule = false;      ///< a stone short of the far hog line is removed
    bool  m_counting = false;     ///< the house is counted right
    int   m_ends = 0;             ///< the game's ends
    int   m_score[2] = {};        ///< its score
    int   m_draws[2] = {};        ///< draws played per team (0 the best computer, 1 the chosen difficulty)
    float m_drawMedian[2] = {};   ///< their median distance from the aimed spot (m)
    int   m_inHouse = 0;          ///< stones counted in the house over the game
};

/** @brief Games of a simulated human against the computer (Curling::simulateHuman). */
struct CurlingHumanS
{
    int   m_games = 0;       ///< games played
    int   m_wins = 0;        ///< won by the human
    int   m_ties = 0;        ///< drawn (after the extra ends)
    float m_points = 0.0f;   ///< the human's points per game
    float m_against = 0.0f;  ///< the computer's
    int   m_ends = 0;        ///< ends played
    int   m_humanHammer = 0; ///< ends in which the human had the last stone
    int   m_firstHammer = 0; ///< games in which the coin gave the human the last stone of the first end
    int   m_hammerWrong = 0; ///< ends after which the last stone did not go where the rules say
};

/** @brief Curling. */
class Curling : public Sport
{
public:
    /**
     * @brief Checks the physics and rules and lets the computer play a whole game against itself, without drawing
     *        anything.
     * @param[in] difficulty  the second team's level (0 easy .. 2 hard; the first plays at its best)
     * @param[in] seed        the computer's randomness
     * @param[in] venue       whose ice (-1 the plain one)
     * @param[in] game        play the game too (else only the stones' physics and the rules)
     * @return what was found
     */
    static CurlingCheckS simulate( int difficulty, unsigned seed, int venue = -1, bool game = true );

    /**
     * @brief A coarse human against the computer, without a window: the human takes the skip's first suggestion, taps the
     *        weight needle with an error of up to +-0.15 s, sweeps when the skip calls (after a reaction time; on the
     *        beginner's level the sweepers do it themselves). Or he does nothing useful: he taps at once and never sweeps.
     * @param[in] difficulty  the level of the computer and of the controls (0 .. 2)
     * @param[in] games       how many games (each with its own randomness)
     * @param[in] idle        the human does nothing useful
     * @param[in] venue       whose ice (-1 the plain one)
     * @return the results
     */
    static CurlingHumanS simulateHuman( int difficulty, int games, bool idle, int venue = -1 );

    /**
     * @brief New games one after the other, as a session plays them (one player, or two side by side, as in a party
     *        evening): the coin toss for the first end's last stone.
     * @param[in] players  one or two
     * @param[in] games    how many
     * @return in how many the first team (the player, player one) got the last stone
     */
    static int coinTosses( int players, int games );

    /**
     * @brief Builds the venue.
     * @param[in,out] c  what the game hands over
     */
    explicit Curling( SportContextS &c );
    ~Curling() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    int  humanPlace( int human ) const override;
    int  fieldSize() const override { return 2; }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    float       guideHeight() const override { return 0.22f; }   // under the scoreboard
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override;
    bool    finished() const override;

private:
    /** @brief Where the game is. */
    enum class PhaseE
    {
        AIM,       ///< the broom and the turn are chosen
        WEIGHT,    ///< the needle runs over the weight scale
        DELIVER,   ///< the thrower slides out of the hack with the stone
        TRAVEL,    ///< the stones run
        SETTLE,    ///< all have stopped: a look at the house
        END,       ///< an end is counted
        OVER       ///< the game is over
    };

    /** @brief What a suggested shot is. */
    enum class OptionKindE
    {
        HOUSE,     ///< a draw into the house
        GUARD,     ///< a draw to a guard in front of it
        TAKEOUT    ///< a hit on a stone of the other team
    };

    /** @brief A shot the computer (or the skip) can play: solved, with its worth for the team. */
    struct CandidateS
    {
        ShotS         m_shot;     ///< aim, weight, turn
        Vector2       m_target;   ///< where it should stop or what it should hit
        bool          m_draw;     ///< a draw (sweeping helps it)
        OptionKindE   m_kind;     ///< what it is
        float         m_value;    ///< how well the stones lie after it (for the team, as the level plays it)
    };

    int     m_index = 0;            ///< which venue
    VenueS  m_spec;                 ///< the venue
    Audio  *m_audio = nullptr;      ///< to silence the stones when leaving
    int     m_difficulty = 1;       ///< 0 easy .. 2 hard
    bool    m_demo = false;         ///< the computer plays both teams
    bool    m_tutorialRun = false;  ///< "Erste Schritte": the player throws first
    bool    m_simHuman = false;     ///< simulateHuman(): the first team's shots are chosen from outside

    Mesh m_sheet = {};     ///< the ice of the sheet
    Mesh m_iceRest = {};   ///< hall venues: the rest of the rink's ice round the sheet (its uv carry no markings)
    std::unique_ptr<IceHall> m_hall;   ///< hall venues: the building or the resort's frozen lake round the sheet
    Mesh m_ground = {};    ///< the frozen lake and the mountains
    float m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond them (Renderer::setPanorama())
    Mesh m_props = {};     ///< boards, banks, stands, the club house, poles
    Mesh  m_signs = {};     ///< the banners on the stand's front, the club house's board (SurfaceE::SIGN)
    Mesh m_trees = {};     ///< forest on the shore
    Mesh m_lamps = {};     ///< string lights and floodlights (they glow)
    Mesh m_stone = {};     ///< a granite stone without its handle
    Mesh m_handle = {};    ///< its handle (white, tinted by team)
    Mesh m_broom = {};     ///< a broom's handle (along +y from the pad's top)
    Mesh m_pad = {};       ///< a broom's pad (lying flat, its long side along x)
    Fans m_fans;           ///< animated fans in front of the stands

    PhaseE              m_phase = PhaseE::AIM;  ///< where the game is
    PhaseE              m_tutPhase = PhaseE::OVER;   ///< the phase the tutorial was told about
    const char         *m_tutPending = nullptr;      ///< the event it is to be told next frame
    float               m_phaseTime = 0.0f;     ///< seconds in the phase
    std::vector<StoneS> m_stones;               ///< this end's stones
    int                 m_current = -1;         ///< the stone being thrown
    int                 m_end = 0;              ///< 0-based
    int                 m_ends = 4;             ///< ends to play (one more on a tie)
    int                 m_endsChosen = 4;       ///< ends chosen in the menu
    int                 m_players = 1;          ///< two: player two throws the computer's stones
    bool                m_event = false;        ///< the winter games' final: against a national team
    bool                m_eventOver = false;    ///< ... over, its result seen
    std::string         m_rival = "NOR";        ///< the national team's three letters
    std::string         m_third = "SUI";        ///< the team that wins the bronze
    /**
     * @param[in] team  a team
     * @return its shown name: you and the computer, or player one and two
     */
    std::string teamName( int team ) const;
    int                 m_thrown = 0;           ///< stones thrown in this end
    int                 m_hammer = 0;           ///< the team with the last stone (the first end's by a coin toss)
    float               m_tossTime = 0.0f;      ///< seconds since the coin toss (its line fades in)
    int                 m_score[2] = {};        ///< points
    int                 m_endPoints[10][2] = {};///< points per end
    int                 m_lastScorer = -1;      ///< who scored the last end (-1 nobody)
    int                 m_lastPoints = 0;       ///< how many
    ShotS               m_shot;                 ///< the aim of the stone now (the skip's broom shows it)
    ShotS               m_playerShot;           ///< the player's last aim, kept while the computer throws
    int                 m_playerBody = 0;       ///< the player's body (the thrower of the player's team)
    ShotS               m_plan;                 ///< the computer's (or the demo's) chosen shot, a player's chosen option
    std::vector<CandidateS> m_options;          ///< the skip's suggestions for the player's stone
    int                 m_option = 0;           ///< the one chosen
    Vector2             m_planTarget{};         ///< where that shot should stop or what it should hit
    bool                m_planDraw = true;      ///< it is a draw (sweeping helps it)
    float               m_needle = 0.0f;        ///< the weight needle 0..1
    float               m_needleDir = 1.0f;     ///< its direction
    int                 m_needlePasses = 0;     ///< how often it has turned
    bool                m_sweeping = false;     ///< the brooms work
    float               m_releaseX = 0.0f;      ///< where the stone leaves the hand
    Vector2             m_dir{ 1.0f, 0.0f };    ///< the delivery's direction
    float               m_deliverSpeed = 0.0f;  ///< the slide's speed
    float               m_throwerSpeed = 0.0f;  ///< the thrower after the release
    bool                m_released = false;     ///< the stone has left the hand
    int                 m_outAtRelease = 0;     ///< stones out of play when it left the hand (a takeout: more after it)
    float               m_fast = 1.0f;          ///< time lapse
    float               m_cheer = 0.0f;         ///< the crowd's mood
    float               m_accum = 0.0f;         ///< simulation time not stepped yet
    bool                m_done = false;         ///< back to the menu
    bool                m_counted = false;      ///< the game's result was kept
    float               m_clock = 0.0f;         ///< seconds since built
    float               m_aiTimer = 0.0f;       ///< when the computer looks at its stone again (sweep or not)
    std::vector<Vector2> m_path;                ///< the predicted path (the easy level's help)
    Vector2             m_restAt{};             ///< where the stone would stop without more sweeping
    bool                m_restShown = false;    ///< that is shown
    float               m_vStart = 0.0f;        ///< the slide's speed after the push
    Rng                 m_rng{ 4711 };          ///< randomness
    Rng                 m_coin{ 4711 };         ///< the coin tossed for the first end's last stone (the clock's seed in a game)

    /** @brief What the skip shouts to the sweepers. */
    enum class CallE
    {
        NONE,    ///< nothing
        SWEEP,   ///< start sweeping
        HARD,    ///< sweep harder
        OFF,     ///< stop, brooms up
        GOOD,    ///< a fine shot
        BAD      ///< a poor one
    };

    float    m_deliverT = 0.0f;      ///< seconds into the delivery (its own clock, time lapse included)
    float    m_deliverU = 0.0f;      ///< the stone along the line of delivery from the hack (m)
    float    m_slideU = 0.0f;        ///< the thrower's sliding foot along that line (m)
    float    m_riseT = 0.0f;         ///< seconds since the thrower stopped sliding
    Vector3  m_followHand{};         ///< the throwing hand where it let go (the thrower's model space)
    Vector2  m_along{ 1.0f, 0.0f };  ///< the running stone's direction, smoothed
    bool     m_peeled = false;       ///< the sweepers have left the stone
    float    m_offFor = 0.0f;        ///< seconds the brooms have been off the stone in the house
    float    m_sweepHeld = 0.0f;     ///< seconds the brooms have worked (or not) without a change
    bool     m_calledSweep = false;  ///< the last call asked for sweeping
    bool     m_wantSweep = false;    ///< the skip wants the brooms down now (the player's stone would stop short)
    CueVerdictE m_cueVerdict = CueVerdictE::NONE;   ///< how the player's press on the weight needle met its mark
    float    m_cueAge = 9.0f;        ///< seconds since that press
    float    m_sinceCall = 0.0f;     ///< seconds since the last call
    CallE    m_call = CallE::NONE;   ///< the call shown
    float    m_callShown = 0.0f;     ///< seconds it stays on the screen
    int      m_verdict = 0;          ///< the last shot for the team that threw it: 1 good, -1 bad, 0 so-so
    float    m_swing = 0.0f;         ///< ... how much better the stones lie for it
    float    m_judgeBefore = 0.0f;   ///< how the stones lay for the throwing team before the shot
    Vector2  m_meet{};               ///< where the sweepers meet for a high five
    Embrace  m_embrace[5];           ///< after the game (Embrace.h): the sweepers, the skip, the rivals ...
    float    m_embraceAt[5] = { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };   ///< ... since when (s into OVER; below 0 not)

    CurlerS  m_thrower, m_sweeper[2], m_skip;   ///< the team on the ice
    CurlerS  m_rivals[2];                       ///< the other team's skip and vice behind the house
    Snowfall m_snowfall;                        ///< flakes around the camera
    Camera3D m_cam = {};                        ///< camera

public:
    Camera3D *camera() override { return &m_cam; }

private:
    Vector3  m_camPos{};                        ///< smoothed position
    Vector3  m_camTarget{};                     ///< smoothed target
    float    m_fov = 40.0f;                     ///< smoothed field of view
    LightS   m_light;                           ///< light
    Vector3  m_zone{};                          ///< where the lights reach at night (the classic lakes)
    Vector4  m_hallZone{};                      ///< ... the hall's

    /**
     * @brief Only the game, no venue (simulate()): the computer plays both teams.
     * @param[in] difficulty  the second team's level
     * @param[in] seed        randomness
     */
    Curling( int difficulty, unsigned seed, int venue = -1 );

    /**
     * @brief Every shot worth looking at, the best first.
     * @param[in] team   who throws
     * @param[in] level  the execution errors it is judged with (0 .. 2)
     * @param[in] last   the end's last stone
     * @return the candidates, sorted by their value
     */
    std::vector<CandidateS> rankShots( int team, int level, bool last ) const;

    /** @brief The skip's suggestions for a player's stone (m_options): the best of each kind. */
    void offerShots();

    /** @brief The chosen suggestion becomes the aim (m_planTarget, m_plan, the turn). */
    void applyOption();

    /** @return the computer sweeps the running stone: a draw that would stop short of its spot */
    bool cpuSweeps() const;

    /**
     * @brief After an end's count: the next end, or the game is over (an extra end decides a tie).
     * @return the game is over
     */
    bool advanceEnd();

    /** @brief Builds the meshes: the sheet, and the classic lake's scenery (or hands over to buildHallVenue()). */
    void buildMeshes();
    /** @brief Builds the stone, its handle and the brooms. */
    void buildGear();
    /** @brief Builds the rest of the hall venues: the rink's ice round the sheet, the hacks and the bumpers. */
    void buildHallVenue();
    /** @brief A new game. */
    void newGame();
    /** @brief A new end: the sheet is cleared. */
    void startEnd();
    /** @brief The team throwing now gets ready in the hack. */
    void beginThrow();
    /**
     * @brief The thrower pushes off with a shot.
     * @param[in] shot  aim, weight, turn
     */
    void beginDelivery( const ShotS &shot );
    /** @brief The next stone (or the end's count). */
    void nextStone();
    /** @return the team throwing now */
    int throwing() const;
    /** @return the computer plays the stone now */
    bool computerThrows() const;
    /** @brief Chooses the computer's shot for the team throwing now. */
    void planShot();
    /** @brief The thrown stone leaves the hand. */
    void release();
    /** @brief After all have stopped: the rules (hog line, back line). */
    void applyRules();
    /** @brief Counts the end. */
    void countEnd();

    /**
     * @param[in] u  metres along the line of delivery from the hack
     * @return that point of the sheet
     */
    Vector2 onLine( float u ) const;

    /** @return the stone's place before it is thrown: in front of the hack, on the line to the skip's broom */
    Vector2 stanceStone() const;

    /**
     * @param[in] spot  where a figure wants to stand
     * @param[in] room  how much room it needs (m)
     * @return the spot moved off the stones on the sheet
     */
    Vector2 clearOfStones( Vector2 spot, float room ) const;

    /**
     * @brief The skip shouts.
     * @param[in] call  what
     */
    void shout( CallE call );

    /** @brief The skip's calls while the stone runs: sweep, harder, off. */
    void callSweeping();

    /**
     * @param[out] gain  how much better the stones lie for the team that threw it
     * @return the shot just played for that team: 1 good, -1 bad, 0 so-so
     */
    int judgeShot( float &gain ) const;

    /**
     * @brief The figures on the ice.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds of the game (time lapse included)
     * @param[in] realDt  seconds on the clock (the brooms' strokes stay readable in a time lapse)
     */
    void updateCurlers( const Figure &figure, float dt, float realDt );

    /**
     * @brief The thrower: settled in the hack, the backswing, the push, the long slide, the release with the turn of
     *        the handle, the follow-through; then up again, watching.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds of the game
     */
    void poseThrower( const Figure &figure, float dt );

    /**
     * @brief A curler sweeping in front of the running stone: bent low over the broom, both hands on the handle, the
     *        pad scrubbing across the stone's path (or held above the ice while the brooms are off).
     * @param[in]     m        the body
     * @param[in,out] P        its pose (an idle frame)
     * @param[in,out] cu       the figure (placed)
     * @param[in]     stone    the stone
     * @param[in]     ahead    how far in front of the stone's middle the pad works (m)
     * @param[in]     phase    the strokes' offset against the partner's (rad)
     */
    void poseSweeping( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, Vector2 stone, float ahead,
                       float phase ) const;

    /**
     * @brief Moves a figure over the ice towards a point with a running stone's speed or at a walk.
     * @param[in,out] cu       the figure
     * @param[in]     target   where it wants to be
     * @param[in]     carry    the speed it moves with anyway (the stone's)
     * @param[in]     most     its top speed (m/s)
     * @param[in]     dt       seconds
     */
    static void moveTo( CurlerS &cu, Vector2 target, Vector2 carry, float most, float dt );

    /**
     * @brief The two sweepers: ready beside the hog line, then with the stone, then off to the side.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds of the game
     */
    void poseSweepers( const Figure &figure, float dt );

    /**
     * @brief The skip: the broom as the target in the house, the calls with their gestures, sweeping behind the tee
     *        line.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds of the game
     */
    void poseSkip( const Figure &figure, float dt );

    /**
     * @brief The other team's skip and vice behind the house, watching, and their reaction.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds of the game
     */
    void poseRivals( const Figure &figure, float dt );

    /**
     * @brief After the last end (Embrace.h): the winners hug, then the two teams shake hands (the skips, a sweeper
     *        with the other team's vice), each pair walking to its spot in front of the house.
     * @param[in]     m    the body
     * @param[in,out] P    its pose (an idle frame)
     * @param[in,out] cu   the figure
     * @param[in]     who  0, 1 the sweepers, 2 the skip, 3, 4 the rivals
     * @param[in]     dt   seconds of the game
     * @return it was posed here (the game is over); false: pose it as always
     */
    bool stageOver( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, int who, float dt );

    /**
     * @brief A figure standing (or walking) upright with its broom held like a staff.
     * @param[in]     m    the body
     * @param[in,out] P    its pose (an idle frame, legs set)
     * @param[in,out] cu   the figure (placed)
     * @param[in]     sfx  the hand that holds the broom
     */
    static void staffBroom( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, const std::string &sfx );

    /**
     * @brief A reaction to the shot just played: a fist pump, or both hands on the head with the broom hanging.
     * @param[in]     m     the body
     * @param[in,out] P      its pose (the stance set, the broom held)
     * @param[in,out] cu     the figure (m_react counts its seconds)
     * @param[in]     mood   1 glad, -1 dismayed, 0 nothing
     * @param[in]     broom  the hand that holds the broom
     */
    static void react( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, int mood, const std::string &broom );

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
     * @brief The house seen from above in a corner, with the stones.
     * @param[in] rect  where on the screen
     */
    void drawHouseMap( Rectangle rect ) const;
};

}   // namespace coldgold
