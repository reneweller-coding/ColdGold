/**
 * @file Halfpipe.h
 * @brief Snowboard halfpipe: a superpipe (walls of six to seven metres) in a resort of the pool, five or six hits a run.
 *        Before the run the rider plans his hits (how far each turns, which way, which grab). In the pipe the board runs up
 *        and down by itself; the player pumps at the bottom of each transition as a ring closes (a rhythm: it feeds the
 *        next hit's height), presses and holds the action button as the ring at the lip closes (the board turns while it
 *        is held; let go when the counter shows the wanted turn), and holds the second button for the grab. Five judges
 *        mark the whole run (amplitude, difficulty, execution, variety); the highest and the lowest are struck. A
 *        qualification of two runs and a final of three, the best run counts.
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

/** @brief One pipe: its resort, its light, its size. */
struct PipeVenueS
{
    const char *m_name;      ///< its name (the record's key)
    const char *m_resort;    ///< the pool's resort
    int         m_light;     ///< its weather (WeatherE)
    unsigned    m_seed;      ///< its own randomness
    float       m_length;    ///< the pipe's length (m)
    float       m_radius;    ///< the transition's radius (m)
    float       m_vert;      ///< the vertical bit at the top (m)
    float       m_flat;      ///< the flat bottom's width (m)
    float       m_slope;     ///< the pipe's fall (degrees)
    int         m_hits;      ///< the hits a run has
    const char *m_noteDe;    ///< a line about it, German
    const char *m_noteEn;    ///< ... English

    /** @return the line in the language in use */
    const char *note() const;
    /** @return the wall's height (m) */
    float wall() const;
};

/** @return the pipes (appended only: the records are keyed by name) */
const std::vector<PipeVenueS> &pipeVenues();

/** @return Snowboard Halfpipe: its entry for the menu, the game and the checks */
const SportInfoS &halfpipeInfo();

/** @brief What a whole run showed (the judges' view and the checks'). */
struct PipeRunS
{
    std::vector<BoardRunS> m_hits;      ///< the hits
    BoardScoreS            m_score;     ///< the marks
    bool                   m_fell = false;   ///< fell (the run ends there)
    float                  m_maxHeight = 0.0f;   ///< the highest air above the lip (m)
    float                  m_time = 0.0f;        ///< seconds
};

/** @brief Halfpipe. */
class Halfpipe : public Sport
{
public:
    /** @brief The hits' plan: one slot a hit. */
    struct SlotS
    {
        int   m_degrees = 180;   ///< the turn (0 a straight air)
        int   m_dir = 1;         ///< +1 left, -1 right
        GrabE m_grab = GrabE::MELON;   ///< the grab
    };

    /**
     * @brief A whole run without a window: a rider with the given hands plays a plan (the checks).
     * @param[in] venue   which pipe
     * @param[in] plan    the plan (one slot a hit)
     * @param[in] human   how his hands are
     * @param[in] diff    the difficulty (0 .. 2)
     * @param[in] assist  the beginner's helps
     * @param[in] seed    the small errors
     * @return what the run showed
     */
    static PipeRunS simulate( int venue, const std::vector<SlotS> &plan, const BoardHumanS &human, int diff, bool assist, unsigned seed );

    /**
     * @param[in] diff   the difficulty
     * @param[in] hits   how many hits
     * @return the plan the menu starts with
     */
    static std::vector<SlotS> defaultPlan( int diff, int hits );

    /**
     * @brief Builds the site.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  which pipe
     */
    Halfpipe( SportContextS &c, int place );
    ~Halfpipe() override;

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
    int         activeHuman() const override { return m_human; }

private:
    /** @brief Where the run is. */
    enum class PhaseE
    {
        PLAN,      ///< at the top: the hits are planned
        RIDE,      ///< in the pipe: up a wall, the air, down again
        RESULT     ///< the judges' marks
    };
    /** @brief Where the rider is within a hit. */
    enum class LegE
    {
        UP,        ///< up the transition to the lip
        AIR,       ///< above the lip
        DOWN       ///< landed, down and across
    };

    /** @brief Only the site and the physics (simulate()). */
    explicit Halfpipe( int place );

    // The site.
    int          m_place = 0;             ///< the pipe
    PipeVenueS   m_spec{};                ///< ... its table row
    const ResortS *m_resort = nullptr;    ///< its resort
    float        m_lipZ = 0.0f;           ///< where the lip stands across (m, from the middle)
    float        m_lipY = 0.0f;           ///< the lip's height above the floor
    float        m_arcEnd = 0.0f;         ///< the transition's arc length (m)
    float        m_sLip = 0.0f;           ///< the lip's arc length from the middle (m)
    float        m_vx = 5.0f;             ///< the speed down the pipe (m/s)
    float        m_deck = 3.5f;           ///< the deck beside the lip (m)
    Mesh         m_snow = {};             ///< the pipe's snow
    Mesh         m_sides = {};            ///< the decks and the banks
    Mesh         m_far = {};              ///< the far terrain
    Mesh         m_steel = {};            ///< stands, towers, masts, fences
    Mesh         m_signs = {};            ///< boards and banners
    Mesh         m_lamps = {};            ///< lamps on the stands and the towers
    std::vector<BeamS> m_floods;          ///< the floodlights' beams
    std::vector<Mesh>  m_mastSteel;       ///< each floodlight mast's steel
    std::vector<Mesh>  m_mastLamps;       ///< each floodlight mast's lamp heads
    std::vector<float> m_mastX;           ///< each mast's place along the pipe (it is not drawn beside the flying rider)
    Mesh         m_marks = {};            ///< dye lines
    ResortDressing m_dress;               ///< the resort's village, lifts, forest
    Fans         m_fans;                  ///< the crowd along the decks
    LightS       m_light;                 ///< the light
    Snowfall     m_snowfall;              ///< flakes
    float        m_panoramaY = 0.0f;      ///< the foot of the painted mountains
    int          m_gfx = 2;               ///< graphics tier
    int          m_hitsWanted = 6;        ///< hits in a run

    // The rider.
    PhaseE       m_phase = PhaseE::PLAN;  ///< where the run is
    LegE         m_leg = LegE::UP;        ///< where in a hit
    float        m_phaseTime = 0.0f;      ///< seconds in it
    float        m_runTime = 0.0f;        ///< seconds riding
    std::vector<SlotS> m_plan;            ///< the planned hits
    int          m_cursor = 0;            ///< the slot the menu is on
    float        m_x = 0.0f;              ///< along the pipe
    float        m_vxNow = 0.0f;          ///< speed down the pipe now
    float        m_s = 0.0f;              ///< across: arc length from the middle (below 0 the left wall)
    float        m_w = 0.0f;              ///< its rate (m/s)
    float        m_pumpGain = 0.0f;       ///< the pumps' share of the next crossing's energy
    int          m_hit = 0;               ///< the hit on now (0-based; the number launched so far)
    bool         m_switch = false;        ///< riding switch (the board turned an odd number of half turns)
    float        m_pumpAge = 9.0f;        ///< seconds since the pump's word
    CueVerdictE  m_pumpVerdict = CueVerdictE::NONE;   ///< the pump's word
    bool         m_pumped = false;        ///< this crossing's pump is done
    float        m_sinceCross = 9.0f;     ///< seconds since the board crossed the bottom (a late pump still counts a little)
    float        m_popQ = 0.0f;           ///< the take-off's quality
    CueVerdictE  m_popVerdict = CueVerdictE::NONE;    ///< its word
    float        m_popAge = 9.0f;         ///< seconds since it
    bool         m_popTapped = false;     ///< the take-off's press is made
    BoardAir     m_air;                   ///< the turn and the grab of this hit
    float        m_airT = 0.0f;           ///< seconds in this air
    float        m_airTime = 0.0f;        ///< its length
    float        m_apex = 0.0f;           ///< the height reached above the lip (m)
    float        m_wLip = 0.0f;           ///< the speed up the wall at the lip
    float        m_zLand = 0.0f;          ///< where it comes down across
    float        m_sLand = 0.0f;          ///< ... as an arc length
    int          m_wall = 0;              ///< the wall of this hit (0 left, 1 right)
    Vector3      m_pos{};                 ///< the rider's centre of mass in the air; the board on the snow
    bool         m_fell = false;          ///< fell: the run ends
    float        m_slide = 0.0f;          ///< a fall: sliding
    float        m_cheer = 0.0f;          ///< the crowd's mood
    float        m_clock = 0.0f;          ///< seconds since the site was built
    float        m_accum = 0.0f;          ///< physics time not stepped yet
    bool         m_tapWait = false;       ///< a press waits for the next step
    bool         m_altWas = false;        ///< the second button was down last frame
    bool         m_camWas = false;        ///< (unused edge)
    bool         m_landedNow = false;     ///< the board has just come down (the step's flag)
    bool         m_sprayNow = false;      ///< the frame throws up the snow of a landing
    bool         m_runOver = false;       ///< the last hit is landed; the rider rides out
    float        m_outTime = 0.0f;        ///< seconds since
    std::vector<BoardRunS> m_hits;        ///< what the hits showed
    BoardScoreS  m_score;                 ///< the run's marks
    bool         m_newBest = false;       ///< the run is the best here
    Quaternion   m_lastRot = { 0, 0, 0, 1 };   ///< the body's last orientation (blends in and out of the air)
    BoardPilot   m_pilot;                 ///< the computer's hands in the air and at the lip
    BoardHumanS  m_model;                 ///< how the computer's (or the check's) hands are
    BoardPilot   m_pumpPilot;             ///< ... and at the bottom
    Quaternion   m_qFrom = { 0, 0, 0, 1 };    ///< the orientation the blend starts from
    float        m_blend = 1.0f;          ///< how far the body has blended from its last orientation to the wanted one (0 .. 1)

    SnowFx              m_fx;             ///< the snow of the landings and the edge's spray up and down the walls (SnowFx.h)
    Vector3             m_fxLast{};       ///< the board's place a frame ago (its velocity for the spray)

    // The competition.
    BoardEvent m_event;                   ///< the field, the rounds, the players' turns
    int        m_human = 0;               ///< the player riding now
    int        m_players = 1;             ///< one or two players
    int        m_difficulty = 1;          ///< 0 beginner .. 2 pro
    bool       m_female = false;          ///< women's or men's field
    bool       m_demo = false;            ///< the computer rides
    bool       m_eventMode = false;       ///< one competition of the winter games
    int        m_quick = 0;               ///< the short form (Sport.h): the final alone (2: one run)
    bool       m_eventOver = false;       ///< ... over
    bool       m_done = false;            ///< back to the menu
    bool       m_closeup = false;         ///< the camera orbits close
    float      m_closeAngle = 0.0f;      ///< ... --angle: from one side only (degrees)
    bool       m_goofy[2] = { false, true };   ///< each player's stance
    bool       m_assistLand = false;      ///< the beginner's landing
    bool       m_assistGrab = false;      ///< the beginner's grab
    bool       m_assistPump = false;      ///< the beginner's pump
    int        m_runRound = 0;            ///< the round this run is in
    int        m_runAttempt = 0;          ///< ... its run
    OutfitS    m_outfit;                  ///< the rider's look
    SnowboardBody m_body;                 ///< the rider's body
    float      m_fallClock = -1.0f;       ///< seconds since a real fall began (Tumble.h; below 0: none)
    KissCry    m_kiss;                    ///< the kiss and cry below the pipe
    float      m_kissT = -1.0f;           ///< seconds since the result began (the kiss and cry first; below 0: none)
    float      m_kissMood = 0.0f;         ///< the coach's mood at the score
    float      m_kissLen = KissCry::Show; ///< the result's tables wait so long (after a fall: until the rider is up)
    bool       m_kissCut = false;         ///< the body's next pose cuts to the bench
    Rng        m_rng{ 4242 };             ///< the judges' views
    Rng        m_lucky{ 7 };              ///< the computer rider's errors
    bool       m_tutorialOn = false;      ///< "Erste Schritte" is on
    TrickReplay m_replay;                 ///< the run's replay after it (TrickReplay.h) ...
    bool        m_replayed = false;       ///< ... shown for this run
    bool       m_judgedRun = false;       ///< the run has been marked

    // The camera.
    Camera3D m_cam = {};          ///< the camera
    Vector3  m_camPos{};          ///< smoothed position
    Vector3  m_camTarget{};       ///< smoothed target
    float    m_fov = 50.0f;       ///< smoothed field of view
    bool     m_camCut = true;     ///< the next frame cuts

    /** @return the pipe's name */
    std::string venueName() const { return m_spec.m_name; }
    /** @brief Works out the pipe's numbers. */
    void buildPipe();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /** @brief The rider falls now (Tumble.h): thrown with the landing's speed, sliding down the wall and the pipe. */
    void startFall();
    /** @brief The result begins: the kiss and cry (or, after a fall, the rider getting up) before the tables. */
    void startResult();
    /**
     * @param[in] x  along
     * @return the floor's height at the pipe's middle
     */
    float floorY( float x ) const;
    /**
     * @param[in]  s       arc length from the middle (signed)
     * @param[out] z       across (signed)
     * @param[out] y       height above the floor
     * @param[out] angle   the surface's angle to the horizontal (rad)
     */
    void profile( float s, float &z, float &y, float &angle ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the terrain's height anywhere (the pipe, the decks, the banks)
     */
    float terrainY( float x, float z ) const;
    /** @brief A new competition. */
    void newEvent();
    /** @brief The next run: the player up at the top. */
    void toTop();
    /** @brief Drops in. */
    void dropIn();
    /**
     * @brief One physics step.
     * @param[in] c  the hands (the action button's press: the pump and the take-off; the hold: the turn)
     */
    void step( const BoardCtrlS &c );
    /** @brief The crossing's energy: the board's speed after the bottom (pumped or not). */
    void crossBottom();
    /** @brief The take-off at the lip. */
    void takeOff();
    /** @brief The touchdown. */
    void touchDown();
    /** @brief The run is over: the judges. */
    void judge();
    /** @return seconds until the board crosses the bottom (the pump's ring; negative: not coming to it) */
    float untilBottom() const;
    /** @return seconds until the board is at the lip (the take-off's ring) */
    float untilLip() const;
    /** @return the plan's slot for the hit on now */
    const SlotS &slot() const { return m_plan[static_cast<size_t>( std::clamp( m_hit, 0, static_cast<int>( m_plan.size() ) - 1 ) )]; }
    /** @return the way the slot's hit turns for the pose: +1 left, -1 right, 0 a straight air */
    float spinWay() const { return m_plan.empty() || slot().m_degrees <= 0 ? 0.0f : static_cast<float>( slot().m_dir ); }
    /** @return the rider in the world */
    Matrix bodyMatrix() const;
    /**
     * @param[in] p  a point (or a velocity) in the pipe's frame, tilted with the slope (m_pos's)
     * @return it in the world
     */
    Vector3 pipeToWorld( Vector3 p ) const;
    /** @return the body's orientation in the pipe's own frame, blended in and out of the air */
    Quaternion orientation() const;
    /** @return the body's pose for this moment */
    BoardPoseS pose() const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /**
     * @brief The planning menu's input.
     * @param[in,out] c   the context
     * @param[in]     in  the controls
     */
    void planInput( SportContextS &c, const InputS &in );
    /**
     * @brief Dresses the rider of a player.
     * @param[in] human  a player
     */
    void dress( int human );
    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );
    /**
     * @brief The planning menu.
     * @param[in,out] c  what the game hands over
     */
    void drawPlan( SportContextS &c );
};

/** @return how many pipes */
int pipePlaces();

/**
 * @param[in] place  a pipe
 * @return its name
 */
std::string pipePlaceName( int place );

/**
 * @brief The halfpipe's checks (SnowboardCheck.cpp).
 * @param[in,out] v  the verdict
 */
void checkHalfpipe( VerdictS &v );

}   // namespace coldgold
