/**
 * @file Curling.h
 * @brief Curling against the computer on an open-air sheet: the skip's broom shows where to aim, the turn decides
 *        which way the stone curls, a needle running over the weight scale how hard it goes; then the sweepers run
 *        beside it, and holding the button sweeps (the stone goes further and curls less). Four ends of four stones a
 *        team; the stones closest to the button score.
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "MeshBuilder.h"
#include "Rng.h"
#include "Snowfall.h"
#include "Sport.h"

#include <vector>

namespace coldgold
{

/** @brief Where the sheet lies: its name, its light, its scenery. */
struct VenueS
{
    const char *m_name;    ///< shown name
    const char *m_note;    ///< one line about it
    const char *m_noteEn;  ///< ... in English
    int         m_light;   ///< lightPreset()
    unsigned    m_seed;    ///< scenery

    /** @return the line about it in the language */
    std::string note() const;
};

/** @brief The curling venues. */
const std::vector<VenueS> &curlingVenues();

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

/** @brief One of the players on the ice. */
struct CurlerS
{
    int                 m_body = 0;      ///< 0 male, 1 female
    Vector3             m_pos{};         ///< feet (world)
    float               m_yaw = 0.0f;    ///< facing (rad about y; 0 looks along +z)
    float               m_clip = 0.0f;   ///< seconds into the moving clip
    float               m_speed = 0.0f;  ///< how fast it moves (m/s)
    std::vector<Matrix> m_bones;         ///< skin matrices
    Matrix              m_world{};       ///< model to world
    Matrix              m_hatAt{};       ///< the cap (model space)
    Matrix              m_broomAt{};     ///< the broom (world; along +y from its head)
    bool                m_broom = true;  ///< holds a broom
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

/** @brief Curling. */
class Curling : public Sport
{
public:
    /**
     * @brief Checks the physics and rules and lets the computer play a whole game against itself, without drawing
     *        anything.
     * @param[in] difficulty  the second team's level (0 easy .. 2 hard; the first plays at its best)
     * @param[in] seed        the computer's randomness
     * @return what was found
     */
    static CurlingCheckS simulate( int difficulty, unsigned seed );

    /**
     * @brief Builds the venue.
     * @param[in,out] c  what the game hands over
     */
    explicit Curling( SportContextS &c );
    ~Curling() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    int  humanPlace( int human ) const override;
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

    int     m_index = 0;            ///< which venue
    VenueS  m_spec;                 ///< the venue
    Audio  *m_audio = nullptr;      ///< to silence the stones when leaving
    int     m_difficulty = 1;       ///< 0 easy .. 2 hard
    bool    m_demo = false;         ///< the computer plays both teams

    Mesh m_sheet = {};     ///< the ice of the sheet
    Mesh m_ground = {};    ///< the frozen lake and the mountains
    Mesh m_props = {};     ///< boards, banks, stands, the club house, poles
    Mesh m_trees = {};     ///< forest on the shore
    Mesh m_crowd = {};     ///< spectators on the stands
    Mesh m_lamps = {};     ///< string lights and floodlights (they glow)
    Mesh m_stone = {};     ///< a granite stone without its handle
    Mesh m_handle = {};    ///< its handle (white, tinted by team)
    Mesh m_broom = {};     ///< a broom (head at the origin, the handle along +y)
    Fans m_fans;           ///< animated fans in front of the stands

    PhaseE              m_phase = PhaseE::AIM;  ///< where the game is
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
    int                 m_hammer = 0;           ///< the team with the last stone
    int                 m_score[2] = {};        ///< points
    int                 m_endPoints[10][2] = {};///< points per end
    int                 m_lastScorer = -1;      ///< who scored the last end (-1 nobody)
    int                 m_lastPoints = 0;       ///< how many
    ShotS               m_shot;                 ///< the aim of the stone now (the skip's broom shows it)
    ShotS               m_playerShot;           ///< the player's last aim, kept while the computer throws
    int                 m_playerBody = 0;       ///< the player's body (the thrower of the player's team)
    ShotS               m_plan;                 ///< the computer's (or the demo's) chosen shot
    Vector2             m_planTarget{};         ///< where that shot should stop or what it should hit
    bool                m_planDraw = true;      ///< it is a draw (sweeping helps it)
    float               m_needle = 0.0f;        ///< the weight needle 0..1
    float               m_needleDir = 1.0f;     ///< its direction
    int                 m_needlePasses = 0;     ///< how often it has turned
    bool                m_sweeping = false;     ///< the brooms work
    float               m_sweepTime = 0.0f;     ///< seconds of sweeping (the brooms' rhythm)
    float               m_releaseX = 0.0f;      ///< where the stone leaves the hand
    Vector2             m_dir{ 1.0f, 0.0f };    ///< the delivery's direction
    float               m_deliverSpeed = 0.0f;  ///< the slide's speed
    float               m_throwerSpeed = 0.0f;  ///< the thrower after the release
    Vector2             m_throwerPos{};         ///< the thrower's place on the sheet
    bool                m_released = false;     ///< the stone has left the hand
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

    CurlerS  m_thrower, m_sweeper[2], m_skip;   ///< the team on the ice
    Snowfall m_snowfall;                        ///< flakes around the camera
    Camera3D m_cam = {};                        ///< camera

public:
    Camera3D *camera() override { return &m_cam; }

private:
    Vector3  m_camPos{};                        ///< smoothed position
    Vector3  m_camTarget{};                     ///< smoothed target
    float    m_fov = 40.0f;                     ///< smoothed field of view
    LightS   m_light;                           ///< light
    Vector3  m_zone{};                          ///< where the lights reach at night

    /**
     * @brief Only the game, no venue (simulate()): the computer plays both teams.
     * @param[in] difficulty  the second team's level
     * @param[in] seed        randomness
     */
    Curling( int difficulty, unsigned seed );

    /** @return the computer sweeps the running stone: a draw that would stop short of its spot */
    bool cpuSweeps() const;

    /**
     * @brief After an end's count: the next end, or the game is over (an extra end decides a tie).
     * @return the game is over
     */
    bool advanceEnd();

    /** @brief Builds the meshes. */
    void buildMeshes();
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
     * @brief The figures on the ice.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds
     */
    void updateCurlers( const Figure &figure, float dt );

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
