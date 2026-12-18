/**
 * @file Slalom.h
 * @brief Slalom, the night slalom and the parallel slalom: the menu's entries, and the slalom itself - two runs on
 *        a new course setting each, about thirty computer racers, the second run in the reverse order of the first
 *        run's best thirty, the times of both added; the players take turns (hot seat).
 * @author Rene Weller
 */
#pragma once

#include "Ghost.h"
#include "SlalomField.h"
#include "SlalomSkier.h"
#include "SlalomSlope.h"
#include "Snowfall.h"
#include "SportRegistry.h"
#include "Training.h"

namespace coldgold
{

/** @return slalom: its entry for the menu, the game and the checks */
const SportInfoS &slalomInfo();

/** @return parallel slalom: its entry for the menu, the game and the checks */
const SportInfoS &parallelInfo();

/** @brief What simulated coarse players did on some courses (the checks). */
struct CoarseS
{
    int   m_runs[3] = {};       ///< runs on each difficulty
    int   m_finished[3] = {};   ///< ... got down
    int   m_missed[3] = {};     ///< ... gates missed or straddled (the runs that did not get down)
    float m_ratio[3] = {};      ///< the finished runs' times against the computer's, added up
    float m_worst[3] = {};      ///< ... the slowest
    int   m_taps[3] = {};       ///< taps taken
    int   m_onBeat[3] = {};     ///< ... perfect or good
    int   m_sloppy[3] = {};     ///< a sloppy player (0.25 to 0.45 s late, off by 0.25 s either way): runs got down
    int   m_sloppyRuns[3] = {};   ///< ... runs
    float m_expert[3] = {};     ///< a player on the beat (0.02 s off): the times against the computer's, added up
    int   m_expertRuns[3] = {};   ///< ... runs got down
    int   m_idle = 0;           ///< runs of a player who does nothing
    int   m_idleDown = 0;       ///< ... got down
    float m_idleBest = 9.0f;    ///< ... the best such time against the computer's
};

/**
 * @brief Coarse players down a course: full flicks left and right or nothing, a reaction of 0.15 to 0.25 s late, off
 *        the beat by up to 0.15 s either way, on every difficulty; and a player who does nothing.
 * @param[in,out] slope  the slope (its computer's edges are set by this)
 * @param[in]     lane   the course
 * @param[in]     seeds  how many players of each difficulty
 * @param[in,out] out    the tally
 */
void coarsePlayers( SlalomSlope &slope, int lane, int seeds, CoarseS &out );

/**
 * @brief Judges a tally: everybody down on the beginner and the normal difficulty, most of them on the pro one, the
 *        times near the computer's, a player who does nothing not down.
 * @param[in,out] v     the verdict
 * @param[in]     what  the discipline
 * @param[in]     c     the tally
 */
void judgeCoarse( VerdictS &v, const std::string &what, const CoarseS &c );

/** @brief Turns of the training drill's section: six gates in a row, the taps judged. */
constexpr int SlalomDrillTurns = 6;

/**
 * @brief Judges a try of the slalom drill: the taps of the section's turns against their beats.
 * @param[in] timings    how early (below 0) or late (above) each tap came (s), in the order of the turns
 * @param[in] turns      the turns of the section
 * @param[in] difficulty the assist the player has (how close a tap must be to be perfect)
 * @return the try: its value the mean distance from the beat (a turn without a tap counts half a second), perfect when
 *         every turn had a tap within the perfect window
 */
DrillTryS judgeSlalomDrill( const std::vector<float> &timings, int turns, int difficulty );

/** @brief The slalom. */
class Slalom : public Sport
{
public:
    /**
     * @brief Builds the slope, finds the computer's runs on both course settings, draws the field.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the slope
     */
    Slalom( SportContextS &c, int place );
    ~Slalom() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override { return m_field.podium(); }
    bool        finished() const override { return m_field.finished(); }
    int         humanPlace( int human ) const override { return m_field.place( human ); }
    int         fieldSize() const override { return static_cast<int>( m_field.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    float       guideHeight() const override { return 0.27f; }
    Camera3D   *camera() override { return &m_cam; }
    int         activeHuman() const override { return m_human; }

private:
    /** @brief Where the race is. */
    enum class PhaseE
    {
        START,     ///< a player in the start gate
        RACE,      ///< on the course
        STOP,      ///< over the line or out: stopping, then the result
        BETWEEN,   ///< the first run is over: its standings, the second run's start list
        FINAL      ///< both runs over: the result
    };

    SlopeSpecS  m_spec{};                  ///< the slope
    SlalomSlope m_slope;                   ///< ... built
    SlalomSkier m_skier;                   ///< the player's racer (the computer's in the demo)
    SlalomTaps  m_taps;                    ///< the taps found in the player's controls
    SlalomSkier m_ghostSkier;              ///< the ghost's body
    SlalomField m_field;                   ///< the field and its runs
    PhaseE      m_phase = PhaseE::START;   ///< where the race is
    float       m_phaseTime = 0.0f;        ///< seconds in it
    int         m_human = 0;               ///< the player up
    int         m_players = 1;             ///< one or two
    int         m_difficulty = 1;          ///< the field's strength
    bool        m_female = false;          ///< women's or men's field
    int         m_design = 0;              ///< player one's look
    bool        m_event = false;           ///< one competition of the winter games
    bool        m_eventOver = false;       ///< ... over, its result seen
    bool        m_done = false;            ///< back to the menu
    unsigned    m_seed = 1;                ///< the race's randomness

    // The training drill: the first six turns, ten times; the taps' distance from the beat after each.
    bool               m_drill = false;        ///< the drill runs instead of the race
    DrillBookS         m_book;                 ///< its tries
    std::vector<float> m_drillTaps;            ///< this try's taps (s off the beat)
    bool               m_drillJudged = false;  ///< this try has its verdict (the racer skis on while it is shown)

    // The computer's clean runs on both settings: the field's times, the ghosts, the rhythm's pulse.
    float              m_reference[2] = { 50.0f, 50.0f };   ///< their times (s)
    float              m_refSplits[2][2] = {};              ///< their intermediate times (s)
    std::vector<float> m_edges[2];                          ///< where the computer set each turn's edge (x)
    Ghost              m_computer[2];                       ///< the runs recorded
    Ghost              m_best[2];                           ///< the best run on each setting: the ghost
    bool               m_ghostMine[2] = {};                 ///< ... a player's (else the computer's)
    Mesh               m_line[2] = {};                      ///< the computer's line on each setting, a pale band on the
                                                            ///< snow (shown to beginners)
    Ghost m_rec;                                            ///< this run, recorded
    bool  m_ghostOn = true;                                 ///< the ghost comes along
    float m_ghostGap = 0.0f;                                ///< the gap to it now (s; positive behind)
    bool  m_ghostGapOk = false;                             ///< ... known

    // The run.
    float m_accum = 0.0f;         ///< physics time not stepped yet
    float m_clock = 0.0f;         ///< seconds since the slope was built
    float m_splitShown = -1.0f;   ///< seconds the last intermediate time has been shown (-1 none)
    int   m_splitIndex = 0;       ///< ... which
    float m_outShown = -1.0f;     ///< seconds the disqualification has been shown
    RhythmFeedS m_feed;           ///< the last tap's verdict (the pulse's flash, the words)
    float m_runTime = 0.0f;       ///< this run's time (with the penalty: none; out: -1)
    bool  m_newBest = false;      ///< a new best total
    float m_cheer = 0.0f;         ///< the crowd's mood
    Rng   m_rng{ 3141 };          ///< randomness of the spray

    // View.
    SnowMarks m_marks;             ///< tracks and spray
    Snowfall  m_snowfall;          ///< flakes round the camera
    LightS    m_light;             ///< the light
    Camera3D  m_cam{};             ///< the camera
    Vector3   m_camPos{};          ///< smoothed
    Vector3   m_camTarget{};       ///< smoothed
    float     m_fov = 56.0f;       ///< smoothed
    bool      m_cut = true;        ///< the next camera move is a cut
    bool      m_closeup = false;   ///< --closeup: orbiting close round the racer
    float     m_closeAngle = 0.0f; ///< --angle: ... from one side only (degrees; 0 orbiting)

    /** @brief A new race: the field drawn, the first player up. */
    void newRace();
    /** @brief The player up into the start gate. */
    void toStart();
    /**
     * @brief The drill's frame: the next try after a look, the section's end judged, the summary's keys.
     * @param[in] action  the action was pressed
     * @param[in] dt      seconds
     */
    void updateDrill( bool action, float dt );
    /**
     * @brief The drill's HUD: its name, the tries, the verdict, the summary.
     * @param[in,out] c  what the game hands over
     */
    void drillHud( SportContextS &c );
    /**
     * @brief The course setting of a run, its pulse and its ghost.
     * @param[in] run  0, 1
     */
    void setRun( int run );
    /**
     * @brief The player's run is over (finished or out): the field, the ghost, the record.
     * @param[in,out] c  what the game hands over
     */
    void runOver( SportContextS &c );
    /**
     * @brief On from a result: the next player, the second run, the end.
     * @param[in,out] c  what the game hands over
     */
    void next( SportContextS &c );
    /**
     * @brief The racer's looks for a player.
     * @param[in] human  the player
     */
    void dress( int human );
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
    /** @return the ghost's and the record's key of the course setting in use */
    std::string ghostKey() const;
};

}   // namespace coldgold
