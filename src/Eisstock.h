/**
 * @file Eisstock.h
 * @brief Eisstockschießen (ice stock sport): two teams of four slide their stocks at the Daube on a lane of natural
 *        ice, six Kehren a game, the team nearest the Daube scoring 3 and 2 for every further stock nearer than the
 *        other team's best; and the Zielschießen, a stock at a time into painted rings and at a Zielstock. The stick
 *        sets the line the Moar points out, holding the action swings the stock back like a pendulum, letting go
 *        swings it forward and out of the hand low over the ice: the higher it went back, the harder the throw.
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "EisstockPlay.h"
#include "Fans.h"
#include "Motion.h"
#include "Snowfall.h"
#include "SportRegistry.h"
#include "Training.h"

#include <future>
#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

class IceHall;

/** @return ice stock sport: its entry for the menu, the game and the checks */
const SportInfoS &eisstockInfo();

/** @brief Where the lane lies: its name, its light, its ice. */
struct EisVenueS
{
    const char *m_name;      ///< shown name
    const char *m_nameEn;    ///< ... in English
    const char *m_note;      ///< one line about it
    const char *m_noteEn;    ///< ... in English
    int         m_light;     ///< its own light (WeatherE)
    bool        m_village;   ///< the village pond (else the mountain lake)
    bool        m_target;    ///< the Zielschießen (else the Mannschaftsspiel)
    float       m_waves;     ///< how uneven its ice is (IceS)
    unsigned    m_seed;      ///< its ice and scenery
    const char *m_key = "";       ///< stable key (never renamed or reordered; only appended)
    const char *m_resort = "";    ///< the pool resort it lies in (Resort.h key; "" for the classic three)
    int         m_hall = -1;      ///< HallKindE of the building (IceHall.h; OPEN_AIR: the resort's frozen lake or pond); -1 the classic scenes
    float       m_fill = 0.5f;    ///< how full the stands are 0 .. 1
    float       m_pace = 1.0f;    ///< the ice's speed: above 1 a stock of the same weight slides further
    bool        m_hut = false;    ///< a hut with a mulled wine counter beside the lane (open air)
};

/** @return the places: the mountain lake, the village pond, the Zielschießen, then the resorts' rinks and halls */
const std::vector<EisVenueS> &eisstockVenues();

/** @brief One of the people on the ice: a skinned body, where it stands and what it does. */
struct EisPersonS
{
    int                 m_team = 0;       ///< 0, 1 (the Zielschießen: 2 the referee)
    int                 m_slot = 0;       ///< 0 the Moar (throws first, then leads at the field), 1 .. 3
    int                 m_body = 0;       ///< 0 male, 1 female
    Vector2             m_at{};           ///< feet on the ice (X, Z)
    float               m_yaw = 0.0f;     ///< facing (rad about y; 0 looks along +Z)
    float               m_speed = 0.0f;   ///< walking speed (m/s)
    float               m_clip = 0.0f;    ///< seconds into the walking clip
    float               m_cheer = 0.0f;   ///< arms up 0 .. 1
    bool                m_shown = true;   ///< on the ice at all
    std::vector<Matrix> m_bones;          ///< skin matrices
    Matrix              m_world{};        ///< model to world
    Matrix              m_hatAt{};        ///< the knitted cap (model space)
    Motion              m_motion;         ///< the motion layer
    float               m_clock = 0.0f;   ///< its seconds (the game's, the travel's quicker)
};

/** @brief A competitor of the Zielschießen: a player or one of the computer's field. */
struct ShooterS
{
    std::string m_name;             ///< shown name
    std::string m_nation;           ///< three letters ("" for the players)
    int         m_human = -1;       ///< a player (0, 1), -1 the computer
    float       m_form = 1.0f;      ///< the computer's errors over its level's own
    int         m_rounds[4] = {};   ///< points per Durchgang
    int         m_total = 0;        ///< points in all
};

/** @brief Where the Daube lies in the weight drill's ten tries (m from the Abspielstelle), in this order. */
constexpr float EisstockDrillAt[DrillTries] = { 14.0f, 20.0f, 9.0f, 24.0f, 17.0f, 12.0f, 22.0f, 10.0f, 19.0f, 15.0f };

/**
 * @brief Judges a try of the weight drill: where the stock came to rest against the Daube.
 * @param[in] error   the stock's centre against where it would touch the Daube (m; below 0 short, above 0 beyond)
 * @param[in] target  the Daube's distance from the Abspielstelle (m)
 * @return the try: its value the metres off, perfect within half a metre
 */
DrillTryS judgeWeightDrill( float error, float target );

/** @brief The ice stock sport. */
class Eisstock : public Sport
{
public:
    /**
     * @brief The weight drill's throw without a window: held for the time that gives the right speed, times a factor.
     * @param[in] factor  1 the right hold; below it lets go early, above it late
     * @return the drill's judgement
     */
    static DrillTryS simulateDrill( float factor );

    /**
     * @brief Builds the place and starts a game.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the lake, the pond, the Zielschießen
     */
    Eisstock( SportContextS &c, int place );
    ~Eisstock() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override;
    bool finished() const override { return m_phase == PhaseE::OVER; }
    std::string guide( const SportContextS &c ) const override;
    float guideTimeScale() const override;
    float guideHeight() const override { return 0.22f; }   // under the scoreboard

    /** @return the Zielfeld of the Kehre now (with the count the player chose) */
    FieldS field() const { return fieldFor( m_dir, m_scoring ); }
    int humanPlace( int human ) const override;
    int fieldSize() const override { return m_target ? static_cast<int>( m_field.size() ) : 2; }
    Camera3D *camera() override { return &m_cam; }

private:
    /** @brief Where the game is. */
    enum class PhaseE
    {
        AIM,      ///< the line is chosen, the Moar points
        SWING,    ///< back and forward: the stock goes
        TRAVEL,   ///< the stocks slide
        SETTLE,   ///< all rest: the dead go off, a look at the field
        COUNT,    ///< a Kehre counted (the Zielschießen: a Durchgang)
        OVER      ///< the game is over
    };

    /** @brief The throw's motion. */
    enum class SwingE
    {
        READY,     ///< standing, the stock hanging from the hand
        BACK,      ///< held: it rises behind
        FORWARD,   ///< let go: it falls forward to the release
        FOLLOW,    ///< after the release: the arm swings on, the body stays low
        UP         ///< standing up, watching
    };

    // The place.
    int       m_place = 0;           ///< which
    EisVenueS m_spec{};              ///< its spec
    IceS      m_ice;                 ///< its ice
    LightS    m_light;               ///< light
    Audio    *m_audio = nullptr;     ///< to silence the stocks when leaving
    int       m_difficulty = 1;      ///< 0 easy .. 2 hard
    int       m_players = 1;         ///< one player, or two taking turns
    bool      m_demo = false;        ///< the computer plays everything
    bool      m_closeup = false;     ///< --closeup: the throw seen close all the way
    bool      m_event = false;       ///< one competition of a series
    bool      m_drill = false;       ///< the training drill: the weight to a distance, ten times
    DrillBookS m_book;               ///< its tries
    float     m_drillAt = 20.0f;     ///< the Daube's distance in this try (m)
    bool      m_eventOver = false;   ///< ... its result seen
    bool      m_done = false;        ///< back to the menu
    bool      m_counted = false;     ///< the result went into the records
    bool      m_target = false;      ///< the Zielschießen
    bool      m_record = false;      ///< the result is a new record
    bool      m_female = false;      ///< the player's body

    // The meshes.
    Mesh    m_ground = {};      ///< the frozen lake or pond, the land and the mountains
    float   m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond (Renderer::setPanorama())
    Mesh    m_iceMesh = {};     ///< the lane's clear ice
    Mesh    m_paint = {};       ///< the lines, crosses and rings in the ice
    Mesh    m_props = {};       ///< banks, sills, the hut, houses, poles, benches
    Mesh    m_lamps = {};       ///< lit windows, bulbs, lanterns (they glow)
    Mesh    m_trees = {};       ///< spruces on the shore
    Mesh    m_stockBase = {};   ///< a stock: sole, steel ring, Stiel and grip
    Mesh    m_stockCap = {};    ///< ... its Haube (tinted by team)
    Mesh    m_stockMark = {};   ///< ... the marker on the Stiel (tinted)
    Mesh    m_daube = {};       ///< the Daube
    Mesh    m_cap = {};         ///< a knitted cap (a unit sphere)
    Fans    m_fans;             ///< fans along the lane
    std::unique_ptr<IceHall> m_hall;   ///< the new places: the building or the resort's lake round the lane
    Mesh    m_iceRest = {};     ///< ... the rest of the rink's ice round the lane
    Vector4 m_zone{};           ///< where the lamps light at night (x0, x1, half width, falloff)

    // The game.
    PhaseE                m_phase = PhaseE::AIM;      ///< where the game is
    float                 m_phaseTime = 0.0f;         ///< seconds in it
    float                 m_clock = 0.0f;             ///< seconds since built
    std::vector<IceBodyS> m_bodies;                   ///< the Daube first, then the stocks
    int                   m_kehre = 0;                ///< 0 .. 5 (the Zielschießen: the Durchgang 0 .. 3)
    int                   m_dir = 1;                  ///< this Kehre's direction (+1 to the far field)
    int                   m_thrown[2] = {};           ///< stocks thrown per team in the Kehre
    int                   m_team = 0;                 ///< the team throwing now
    int                   m_lastTeam = -1;            ///< the team that threw last
    int                   m_score[2] = {};            ///< Stockpunkte
    int                   m_kehrePoints[6][2] = {};   ///< per Kehre
    KehreS                m_count;                    ///< the last Kehre's count
    KehreS                m_lie;                      ///< how the stocks lie now
    int                   m_current = -1;             ///< the stock thrown now (in m_bodies)
    ThrowS                m_aim;                      ///< the line now (the weight comes from the swing)
    float                 m_aimOf[2] = {};            ///< each team's last line, kept while the other throws
    PlanS                 m_plan;                     ///< the computer's throw
    std::vector<PlanS>    m_options;                  ///< the Moar's suggestions for the player's throw (empty: the weight drill)
    int                   m_option = 0;               ///< the one chosen
    std::future<std::vector<PlanS>> m_optionsPlanning;   ///< ... being worked out on a worker thread (rankPlans())
    CueVerdictE           m_cueVerdict = CueVerdictE::NONE;   ///< how the player's letting go met the mark of the weight
    float                 m_cueAge = 9.0f;            ///< seconds since
    bool                  m_assisted = false;         ///< the weight snaps to the mark within a wider window (option "Hilfen")
    PhaseE                m_tutPhase = PhaseE::OVER;  ///< the phase the tutorial was told about
    const char           *m_tutPending = nullptr;     ///< the event it is to be told next frame
    std::future<PlanS>    m_planning;                 ///< ... being worked out on a worker thread (planSearch())
    int                   m_planLevel = 1;            ///< ... the level it is thrown with
    Rng                   m_rng{ 9173 };              ///< randomness
    float                 m_fast = 1.0f;              ///< time lapse now
    float                 m_accum = 0.0f;             ///< simulation time not stepped yet
    float                 m_cheer = 0.0f;             ///< the crowd's mood
    bool                  m_resetDaube = false;       ///< the Daube went back on the cross after this throw
    int                   m_deadNow = 0;              ///< stocks gone dead after this throw
    std::vector<Vector2>  m_path;                     ///< the predicted path (the easy level's help)
    std::vector<Vector3>  m_chips;                    ///< ice chips flying ...
    std::vector<Vector3>  m_chipVel;                  ///< ... their velocities
    std::vector<float>    m_chipLife;                 ///< ... and seconds left

    // The swing.
    SwingE  m_swing = SwingE::READY;   ///< where the throw's motion is
    float   m_swingTime = 0.0f;        ///< seconds in that stage
    float   m_swingP = 0.0f;           ///< the backswing reached 0 .. 1 (the weight)
    float   m_holdFor = 0.0f;          ///< the computer: how long it swings back
    float   m_arm = 0.1f;              ///< the arm's angle (rad; below 0 behind the body)
    float   m_armFrom = 0.0f;          ///< ... where the forward swing began
    bool    m_armed = false;    ///< the action went down in this throw (a button held from before does not count)
    Vector2 m_releaseShift{};   ///< the stock drawn off its body just after the release (fades out)
    Matrix  m_inHand{};         ///< the stock in the thrower's hand (world)

    // The Zielschießen.
    std::vector<ShooterS> m_field;                 ///< the players first, then the computer's field
    int                   m_attempt = 0;           ///< the Versuch 0 .. 5
    int                   m_shooter = 0;           ///< the player at the spot now (index into m_field)
    ZielTaskS             m_task;                  ///< this attempt's task
    ThrowS                m_taskPlan;              ///< the computer's best throw for it
    bool                  m_taskPlanned = false;   ///< ... found
    EisScoringE           m_scoring = EisScoringE::OFFICIAL;   ///< how a Kehre is counted (the option)
    int                   m_tens = 0;              ///< a player's ten-point shots in the Zielschießen
    int                   m_award = 0;             ///< achievements earned, to give in frame(): 1 a full Kehre, 2 three tens
    int                   m_lastPoints = -1;       ///< the last attempt's points (-1 none yet)

    // The people, the camera.
    EisPersonS m_people[2][4];              ///< both teams (the Zielschießen: [0][*] the players, [1][0] the referee)
    Snowfall   m_snowfall;                  ///< flakes around the camera
    Camera3D   m_cam = {};                  ///< the camera
    Vector3    m_camPos{};                  ///< smoothed position
    Vector3    m_camTarget{};               ///< smoothed target
    float      m_fov = 40.0f;               ///< smoothed field of view
    PhaseE     m_camShown = PhaseE::OVER;   ///< the phase the camera showed last (a cut when it changes)
    bool       m_cut = true;                ///< the camera cuts in this frame
    bool       m_snapAll = true;            ///< everybody goes to his place at once (a new Kehre: the other end)
    int        m_throwerSlot = 0;           ///< the thrower's place in his team (kept until the next throw)
    int        m_throwerTeam = 0;           ///< ... and his team

    /** @brief Builds the place's meshes. */
    void buildScene();
    /** @brief The rest of a hall place: the rink's ice round the lane. */
    void buildHallIce();
    /** @brief Builds the stock, the Daube and the cap. */
    void buildGear();
    /** @brief A new game. */
    void newGame();
    /** @brief A new Kehre (the Zielschießen: the next attempt). */
    void startKehre();
    /**
     * @brief The drill's frame: a look at the verdict, then the next throw or the summary.
     * @param[in] press  the action was pressed
     * @param[in] dt     seconds
     */
    void updateDrill( bool press, float dt );
    /**
     * @brief The drill's display: the target, what to do, the gauge, the tries, the verdict, the summary.
     * @param[in,out] c  what the game hands over
     */
    void drillHud( SportContextS &c );
    /** @brief The next throw: who, the line, the people in their places. */
    void beginThrow();
    /** @brief The stock leaves the hand. */
    void release();
    /** @brief All have stopped: the dead off the ice, the Daube back if it left, who lies best. */
    void settled();
    /** @brief After a look at the field: the next throw, or the count. */
    void afterSettle();
    /** @brief After the count: the next Kehre (or Durchgang), or the end. */
    void afterCount();
    /**
     * @brief The game is over: records and statistics.
     * @param[in,out] c  what the game hands over
     */
    void gameOver( SportContextS &c );
    /** @return the computer plays the throw now */
    bool computerThrows() const;
    /**
     * @brief The Moar's suggestions for the player's throw, once their worker thread has them.
     * @return they are there (false: still being worked out)
     */
    bool optionsReady();
    /** @return the swing the suggestion chosen wants (0 .. 1) */
    float optionSwing() const;
    /** @return how long the action is held to reach it (s) */
    float optionHold() const;
    /**
     * @brief The computer's plan, once its worker thread has it: thrown with the level's errors from here on.
     * @return there is a plan (false: still being worked out)
     */
    bool planReady();
    /** @return the player (0, 1) throwing now, -1 the computer */
    int humanUp() const;
    /**
     * @param[in] team  a team
     * @return its shown name
     */
    std::string teamName( int team ) const;
    /** @return this attempt's task on the screen */
    std::string taskText() const;
    /** @brief The computer's field shoots the attempt the players have just done. */
    void rivalsShoot();
    /** @return the Zielschießen's competitors in order of their points */
    std::vector<int> standings() const;
    /** @return the throwing person */
    EisPersonS &thrower();

    /**
     * @brief The throw's motion and its input.
     * @param[in] in   the controls
     * @param[in] dt   seconds
     * @param[in] cpu  the computer throws
     */
    void updateSwing( const InputS &in, float dt, bool cpu );

    /**
     * @brief The people on the ice: where they go, how they stand, throw, point and cheer.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds (the time lapse in it)
     */
    void updatePeople( const Figure &figure, float dt );

    /**
     * @brief Poses the thrower and the stock in the hand.
     * @param[in]     figure  the bodies and clips
     * @param[in,out] p       the thrower
     */
    void poseThrower( const Figure &figure, EisPersonS &p );

    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );

    /**
     * @brief Ice chips where a stock lands or two meet.
     * @param[in] at     where
     * @param[in] count  how many
     * @param[in] speed  how fast they fly
     */
    void chips( Vector3 at, int count, float speed );

    /**
     * @brief Draws a stock.
     * @param[in,out] r     the renderer
     * @param[in]     at    its place and turn (world)
     * @param[in]     team  whose (2 a Zielstock)
     */
    void drawStock( Renderer &r, const Matrix &at, int team ) const;

    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );

    /**
     * @brief The field seen from above in a corner, with the stocks and the Daube.
     * @param[in,out] c     what the game hands over (text)
     * @param[in]     rect  where on the screen
     */
    void drawFieldMap( SportContextS &c, Rectangle rect ) const;

    /**
     * @brief The swing's gauge: a thin arc, the needle at the backswing, faint marks for the field and the Schuss.
     * @param[in] x  its pivot's x
     * @param[in] y  its pivot's y
     * @param[in] r  its radius
     */
    void drawGauge( float x, float y, float r ) const;

    /**
     * @brief The scoreboard of the Kehren, or the Zielschießen's standings.
     * @param[in,out] c  what the game hands over
     */
    void drawBoard( SportContextS &c );
};

}   // namespace coldgold
