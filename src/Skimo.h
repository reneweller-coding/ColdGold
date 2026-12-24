/**
 * @file Skimo.h
 * @brief The ski mountaineering sprint: up a mountain face on skins (striding, then switchbacks with kick turns), the
 *        skis onto the backpack and on foot up steps in the snow, the skis on again for a short climb, the skins off,
 *        down through gates and over a kicker to the finish. A qualification against the clock, then heats of six:
 *        quarter-finals, semi-finals, the final.
 *
 * The climb is a rhythm, not a race of the thumbs: a stride (the triggers in turn, or the stick or the arrows left
 * and right, or the action) slides a ski forward; the next must wait until the ski has finished its slide, and the
 * sooner after that it comes the faster the racer goes and the higher the pulse climbs. Past the red zone the legs go
 * sour and stay slow for a long while. The kick turns and the transitions are short sequences of shown inputs, each
 * when its ring closes; on the descent the stick steers through the gates and the right trigger tucks.
 *
 * Two players race hot-seat: each his own qualification and his own heats (the seeding keeps them apart); if both
 * reach the final, it is raced twice, the second player against the first run's racers as they went (recorded).
 *
 * @author Rene Weller
 */
#pragma once

#include "Broadcast.h"
#include "SkiTracks.h"
#include "SkimoBody.h"
#include "SkimoEvent.h"
#include "ResortDress.h"
#include "SkimoScene.h"
#include "Sideline.h"
#include "Snowfall.h"
#include "SportRegistry.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @return ski mountaineering: its entry for the menu, the game and the checks */
const SportInfoS &skimoInfo();

/** @brief The ski mountaineering sprint. */
class Skimo : public Sport
{
public:
    /**
     * @brief Builds the venue and the event.
     * @param[in,out] c      what the game hands over
     * @param[in]     venue  which venue
     */
    Skimo( SportContextS &c, int venue );
    ~Skimo() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override { return m_event.podium(); }
    bool        finished() const override { return m_event.round() >= SR_OVER; }
    int         humanPlace( int human ) const override { return m_event.placeOf( human ); }
    int         fieldSize() const override { return static_cast<int>( m_event.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    float       guideHeight() const override { return 0.15f; }
    Camera3D   *camera() override { return &m_cam; }

private:
    /** @brief Where the event is. */
    enum class StageE
    {
        INTRO,    ///< the heat coming up: who races
        READY,    ///< on the start line (the countdown)
        RACE,     ///< the heat
        RESULT,   ///< the heat's result
        ROUND,    ///< the next round's heats (or the qualification's ranking)
        OVER      ///< the final ranking and the podium
    };

    /** @brief A racer's moment in a recorded run (the final raced twice). */
    struct FrameS
    {
        SkimoLookS m_look;             ///< how it looked
        float      m_s = 0.0f;         ///< where it was
        float      m_off = 0.0f;       ///< ... across
        SkimoModeE m_mode = SkimoModeE::WAIT;   ///< what it did
        float      m_finish = 0.0f;    ///< its time over the line (0 not yet)
    };

    /** @brief A puff of snow. */
    struct PuffS
    {
        Vector3 m_pos{};       ///< where
        Vector3 m_vel{};       ///< drifting
        float   m_life = 1.0f; ///< 1 new .. 0 gone
        float   m_size = 0.3f; ///< its size (m)
    };

    SkimoCourse m_course;                  ///< the course
    SkimoRulesS m_rules;                   ///< the rules
    SkimoEvent  m_event;                   ///< the format
    SkimoScene  m_scene;                   ///< the scenery
    Sideline    m_people;                  ///< the starter, the coaches at the start and the finish (Sideline.h)
    const ResortS *m_resort = nullptr;     ///< the resort it lies in
    std::unique_ptr<ResortDressing> m_dress;   ///< the resort's village, lifts and lamps round the stadium
    Vector3     m_dressAt{};               ///< ... where
    SkiTracks   m_tracks;                  ///< the skis' tracks in the snow
    SkimoBody   m_body;                    ///< the racers' kit and posing
    LightS      m_light;                   ///< the light
    Snowfall    m_snowfall;                ///< flakes round the camera
    std::unique_ptr<SkimoHeat> m_heat;     ///< the heat on the course
    std::vector<SkimoPoseS>    m_poses;    ///< the racers posed
    std::vector<SkimoLookS>    m_looks;    ///< ... from these
    std::vector<PuffS>         m_puffs;    ///< snow thrown up
    float                      m_sprayClock = 0.0f;   ///< seconds since the descent's last spray

    // Where the event is.
    StageE m_stage = StageE::INTRO;   ///< the stage
    float  m_stageTime = 0.0f;        ///< seconds in it
    int    m_heatNo = 0;              ///< the event's heat on the course
    int    m_me = 0;                  ///< the player's racer in it
    int    m_humanUp = 0;             ///< the player racing (0, 1)
    int    m_pass = 0;                ///< a heat with both players: 0 the first one races, 1 the second
    bool   m_shared = false;          ///< ... this heat has both
    std::vector<std::vector<FrameS>> m_tape;   ///< the first pass recorded, by lane
    float  m_tapeClock = 0.0f;        ///< seconds recorded
    std::vector<float> m_passTimes;   ///< the first pass's times, by lane
    float  m_countdown = -1.0f;       ///< seconds to the gun (-1: not counting)
    int    m_tvSplit = 0;             ///< the transitions the broadcast has shown a split for
    float  m_finishSeen = -1.0f;      ///< seconds since the player crossed the line (-1: not yet)
    bool   m_newBest = false;         ///< the player's run was his best here
    std::vector<int> m_resultOrder;   ///< the heat's lanes by place (the result shown)
    std::vector<float> m_resultTimes; ///< ... their times

    // The player's controls: the edges of the triggers, the stick, the arrows.
    bool  m_prevLeft = false, m_prevRight = false, m_prevUp = false, m_prevDown = false;
    float m_strideFlash = -1.0f;      ///< seconds since the last stride (the HUD)
    int   m_strideJudge = 0;          ///< ... how it was: 0 fine, -1 slipped, 2 the same foot twice
    float m_seqFlash = -1.0f;         ///< seconds since the last sequence press
    int   m_seqJudge = 0;             ///< ... how it was (SkimoSeqS::m_judge)
    float m_perfectFlash = -1.0f;     ///< seconds since a sequence without a flaw
    float m_gateFlash = -1.0f;        ///< seconds since a gate was missed
    bool  m_windowFelt = false;       ///< the pad has ticked when the slide finished (once a stride)
    SkimoModeE m_lastMode = SkimoModeE::WAIT;   ///< the player's mode last frame (the log)

    // Settings.
    int   m_venue = 0;             ///< which venue
    int   m_players = 1;           ///< one or two
    int   m_difficulty = 1;        ///< 0 .. 2
    bool  m_female = false;        ///< the women's field
    bool  m_demo = false;          ///< the computer races
    bool  m_helpSeq = false;       ///< the kick turns and transitions are tapped by the game (Einsteiger)
    bool  m_closeup = false;       ///< --closeup: the camera close round the racer
    bool  m_eventMode = false;     ///< one competition of the winter games
    bool  m_eventOver = false;     ///< ... over, its result seen
    bool  m_done = false;          ///< back to the menu
    int   m_design = 0;            ///< player one's look
    int   m_graphics = 2;          ///< the graphics level (far racers are not posed below high)
    unsigned m_seed = 1;           ///< the event's randomness

    // View.
    Camera3D m_cam = {};           ///< the camera
    Vector3  m_camPos{};           ///< smoothed position
    Vector3  m_camTarget{};        ///< smoothed target
    float    m_fov = 55.0f;        ///< smoothed field of view
    float    m_clock = 0.0f;       ///< seconds since built
    float    m_cheer = 0.3f;       ///< the crowd's mood
    bool     m_camCut = true;      ///< the next camera move jumps (a new stage)

    /** @brief A new event: the field, the computer's qualification, the first heat. */
    void newEvent();
    /** @brief The resort's dressing round the stadium. */
    void buildDressing();
    /** @brief The next heat a player races (or the round's end, or the event's). */
    void nextHeat();
    /** @brief Puts the heat now on the course: its racers on the start line. */
    void setUpHeat();
    /**
     * @brief The heat is over: its times to the event.
     * @param[in] c  what the game hands over (the records)
     */
    void heatOver( SportContextS &c );
    /** @brief On after a heat's result: the next heat, the next round or the end. */
    void afterResult();
    /** @brief The rest of the event raced by the computer (the players are out). */
    void finishWithoutPlayers();
    /**
     * @param[in] i  a racer of the heat
     * @return it is played back from the first pass's recording
     */
    bool puppet( int i ) const;
    /** @brief The recorded racers where they were at the heat's clock. */
    void playTape();
    /** @brief Records the racers' moment (the first pass of a shared heat). */
    void recordTape();

    /**
     * @brief The player's controls this frame from the devices.
     * @param[in] in  the controls
     * @return the racer's
     */
    SkimoControlS controls( const InputS &in );

    /**
     * @brief Sounds, rumble, puffs and the HUD's flashes from what happened in the heat.
     * @param[in,out] c  what the game hands over
     */
    void react( SportContextS &c );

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
     * @brief The pulse, the stride's rhythm, the speed (the climb), or the gates (the descent).
     * @param[in,out] c  what the game hands over
     */
    void drawClimbPanel( SportContextS &c );
    /**
     * @brief A kick turn's or a transition's inputs: a row of them, the ring closing on the one due.
     * @param[in,out] c  what the game hands over
     */
    void drawSequence( SportContextS &c );
    /**
     * @brief The course's profile with every racer on it.
     * @param[in,out] c  what the game hands over
     */
    void drawProfile( SportContextS &c );
    /**
     * @brief The heat's order now.
     * @param[in,out] c  what the game hands over
     */
    void drawOrder( SportContextS &c );
    /**
     * @brief The panels between the heats: who races, the result, the next round, the final ranking.
     * @param[in,out] c  what the game hands over
     */
    void drawTables( SportContextS &c );

    /**
     * @param[in] c   the context (the keys' names)
     * @param[in] in  an input (SkimoInE)
     * @return its name on the device in use
     */
    std::string inputName( const SportContextS &c, int in ) const;
    /**
     * @brief Draws an input's sign: a button's name in a circle, or an arrow.
     * @param[in] c    the context
     * @param[in] in   the input (SkimoInE)
     * @param[in] at   its middle
     * @param[in] r    its radius
     * @param[in] col  its colour
     */
    void drawInput( SportContextS &c, int in, Vector2 at, float r, Color col ) const;
};

}   // namespace coldgold
