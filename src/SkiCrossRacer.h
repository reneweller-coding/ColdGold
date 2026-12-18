/**
 * @file SkiCrossRacer.h
 * @brief A ski cross heat: four racers on a course at once, out of the gate on the starter's cadence, over the
 *        rollers (pumped by holding the action down the back of a wave, released up its front), round the berms (the
 *        grip and the bank decide how tight the line can be), over the jumps (the pre-jump keeps them low), in each
 *        other's slipstream, shoulder to shoulder (contact shifts both, a crash is possible in a tight pack). The
 *        computer racers race each other too: their lines, overtakes, drafting, and now and then a mistake.
 *
 * The physics runs in the course's own coordinates (s along, u across), at a fixed step, without a window, so a whole
 * heat can be raced in a moment (the heats without a player, the checks).
 *
 * @author Rene Weller
 */
#pragma once

#include "Rng.h"
#include "SkiCrossCourse.h"
#include "Training.h"

#include <array>
#include <string>
#include <vector>

namespace coldgold
{

constexpr float SxStep = 1.0f / 120.0f;   ///< the physics step (s)
constexpr float SxBeat = 0.5f;            ///< the starter's cadence: seconds between beats
constexpr int   SxGoBeat = 3;             ///< the gate drops on the fourth beat
constexpr int   SxLastBeat = 8;           ///< the start's last beat: the pull, two pole pushes, three skating steps
constexpr float SxFirstBeat = 1.6f;       ///< the first beat after the heat's start (s)

/** @brief Where a racer is in the heat. */
enum class SxStateE : int
{
    GATE,      ///< in the start gate
    RACE,      ///< on the course
    CRASH,     ///< down, sliding, getting up again
    FINISHED   ///< over the line
};

/** @brief What happened to a racer in a step (bits; the sport turns them into sound, rumble and words). */
enum SxEventE : unsigned
{
    SX_BEAT_PERFECT = 1u << 0,   ///< a start beat right on time
    SX_BEAT_GOOD = 1u << 1,      ///< ... close to it
    SX_BEAT_MISS = 1u << 2,      ///< ... missed
    SX_GATE_BUMP = 1u << 3,      ///< pressed before the gate dropped: against the bar
    SX_GO = 1u << 4,             ///< out of the gate
    SX_PREJUMP = 1u << 5,        ///< a pre-jump well timed
    SX_BIG_AIR = 1u << 6,        ///< off a big jump without one
    SX_TAKEOFF = 1u << 7,        ///< into the air
    SX_LAND = 1u << 8,           ///< down again
    SX_HARD = 1u << 9,           ///< ... hard
    SX_BUMP = 1u << 10,          ///< shoulders touched
    SX_CRASH = 1u << 11,         ///< down
    SX_FINISH = 1u << 12,        ///< over the line
    SX_WALL = 1u << 13,          ///< into the side wall
    SX_PUMP_DONE = 1u << 14,     ///< out of a stretch of rollers (m_pumpGain says how it went)
    SX_TAP = 1u << 15,           ///< a tap was judged on a ring (m_tapKind and m_tapUntil say which and how)
    SX_PASS = 1u << 16,          ///< a burst past the racer ahead (a tap in the overtaking ring)
    SX_LUNGE = 1u << 17          ///< a lunge at the line well timed
};

/** @brief What a tap on the action button is for (the rings of a heat). */
enum class SxTapE : int
{
    NONE = -1,   ///< nothing
    START = 0,   ///< a beat of the start's rhythm
    PUMP = 1,    ///< the first crest of a stretch of rollers
    JUMP = 2,    ///< the pre-jump before a lip
    PASS = 3,    ///< the overtaking ring while in the slipstream
    LUNGE = 4    ///< the lunge at the line
};

constexpr float SxPassCycle = 2.2f;     ///< the overtaking ring's period while sitting in a slipstream (s)
constexpr float SxPreJumpAt = 0.20f;    ///< the pre-jump's best moment: this long before the lip (s)
constexpr float SxLungeReach = 14.0f;   ///< the lunge's ring begins this far before the line (m)

/** @brief What a racer does in a step: the player's controls or the computer's. */
struct SxControlS
{
    float m_steer = 0.0f;    ///< -1 left .. 1 right
    float m_tuck = 0.0f;     ///< 0 the stance .. 1 the full tuck
    float m_brake = 0.0f;    ///< 0 .. 1 scrubbing speed
    bool  m_press = false;   ///< the action pressed in this step (the start's beats, the pre-jump)
    bool  m_hold = false;    ///< the action held (on the rollers: the legs pushing the skis down)
    bool  m_auto = false;    ///< a player without a device: the computer rides his racer
    bool  m_autoLine = true;   ///< the stick and triggers are optional: left alone the racer keeps the line, tucks, brakes
    bool  m_helpStart = false;   ///< the pole pushes and skating steps after the gate come by themselves (Einsteiger)
    bool  m_helpPump = false;    ///< the rollers are pumped by themselves
    bool  m_helpJump = false;    ///< the pre-jump comes by itself
    bool  m_helpPass = false;    ///< the burst past a racer comes by itself
    bool  m_helpLunge = false;   ///< the lunge at the line comes by itself
};

/** @brief How a computer racer races (from its skill), and what it plans. */
struct SxBrainS
{
    float                m_sigma = 0.05f;        ///< timing spread (s)
    float                m_mistake = 0.05f;      ///< chance of a mistake at a feature
    float                m_tuckUse = 0.9f;       ///< how deep it tucks on the straights
    float                m_pumpSkill = 0.9f;     ///< chance it pumps a stretch of rollers well
    float                m_aggression = 0.5f;    ///< how readily it passes and blocks
    float                m_lane = 0.0f;          ///< its own line beside the course's (m)
    float                m_target = 0.0f;        ///< where across it is heading now (u)
    int                  m_choice = 0;           ///< the side it chose to pass on (0 none)
    std::array<float, 9> m_beatAt{};             ///< when it presses for each start beat (heat clock; below 0 never)
    std::vector<float>   m_preAt;                ///< per lip: seconds before it to pre-jump (below 0: none, big air)
    std::vector<bool>    m_prePressed;           ///< ... done
    int                  m_rollerSection = -1;   ///< the stretch of rollers it is on (its plan for it)
    bool                 m_pumpsHere = true;     ///< ... pumps it
    float                m_pumpLead = 0.0f;      ///< its timing there (s ahead it looks at the wave)
};

/** @brief One racer of a heat. */
struct SxRacerS
{
    // Who.
    int   m_entry = -1;     ///< the cup's entry
    int   m_human = -1;     ///< a player (0 .. 3), else the computer
    int   m_bib = 0;        ///< the bib's colour (0 red, 1 green, 2 blue, 3 yellow)
    float m_skill = 0.7f;   ///< the computer's skill (0 .. 1)

    // Where and how fast.
    SxStateE m_state = SxStateE::GATE;       ///< where in the heat
    float    m_s = 0.0f;                     ///< along the course (m)
    float    m_u = 0.0f;                     ///< across (m, positive left)
    float    m_v = 0.0f;                     ///< speed on the snow (m/s)
    float    m_psi = 0.0f;                   ///< heading against the course (rad, positive left)
    float    m_psiRate = 0.0f;               ///< ... how fast it turns
    float    m_y = 0.0f;                     ///< height (m)
    float    m_vy = 0.0f;                    ///< in the air: vertical speed (m/s)
    float    m_vh = 0.0f;                    ///< in the air: horizontal speed (m/s)
    bool     m_air = false;                  ///< flying
    float    m_airTime = 0.0f;               ///< seconds in the air
    float    m_takeoffS = 0.0f;              ///< where the last flight began
    float    m_flight = 0.0f;                ///< the last flight's length (m)
    float    m_into = 0.0f;                  ///< the last landing's speed into the slope (m/s)
    float    m_tuck = 0.0f;                  ///< 0 the stance .. 1 the tuck
    float    m_ext = 0.0f;                   ///< the legs pushing (0 soft, absorbing .. 1 stiff, pushing)
    float    m_comp = 0.0f;                  ///< the legs folded (absorbing, the pre-jump, a landing): the body's look
    float    m_lean = 0.0f;                  ///< into the turn (rad, positive left)
    float    m_preQ = 0.0f;                  ///< the pre-jump armed: how well timed (0 none .. 1)
    float    m_preLip = -1.0f;               ///< ... for the lip at (m; below 0 none)
    float    m_draft = 0.0f;                 ///< in someone's slipstream (0 .. 1)
    float    m_wobble = 0.0f;                ///< arms flailing after a hard landing or a bump (0 .. 1)
    float    m_stateTime = 0.0f;             ///< seconds in this state
    float    m_finish = -1.0f;               ///< the time over the line (s from the gate's drop; below 0 not yet)
    float    m_pumpGain = 0.0f;              ///< over the rollers just ridden: speed won by pumping (m/s)
    float    m_bumpCool = 0.0f;              ///< seconds until a contact counts again
    float    m_topSpeed = 0.0f;              ///< fastest (m/s)
    float    m_still = 0.0f;                 ///< seconds without moving on (the check: nobody stuck)
    int      m_nextBeat = SxGoBeat;          ///< the start beat to come
    float    m_beatQ[SxLastBeat + 1] = {};   ///< each start beat's grade (0 missed .. 1, below 0 not yet)
    float    m_gateHold = 0.0f;              ///< pressed against the gate: out not before this (heat clock)
    float    m_poleT = -1.0f;                ///< a pole push's seconds (below 0 none)
    float    m_skateT = -1.0f;               ///< a skating step's seconds (below 0 none)
    int      m_skateSide = 1;                ///< its leg (1 left, -1 right)
    float    m_pullT = -1.0f;                ///< the pull out of the gate's seconds (below 0 none)
    float    m_crashSpin = 0.0f;             ///< a fall's tumbling (rad)
    int      m_bumps = 0;                    ///< contacts in this heat
    int      m_rollers = -1;                 ///< the stretch of rollers it is on (-1 none)
    float    m_pumpQ = 0.0f;                 ///< how well the stretch's first crest was tapped (0 not .. 1): its pump
    int      m_pumpTapped = -1;              ///< the stretch the tap was for
    int      m_crests = 0;                   ///< crests passed in the stretch
    float    m_prevWave = 0.0f;              ///< the wave's slope a step ago
    float    m_passClock = 0.0f;             ///< seconds in a slipstream (the overtaking ring's clock)
    float    m_passT = 0.0f;                 ///< a burst past someone: seconds left
    float    m_passQ = 0.0f;                 ///< ... how well timed (0 .. 1)
    int      m_passSide = 0;                 ///< ... the side asked for (1 left, -1 right, 0 the free one)
    float    m_lungeGain = 0.0f;             ///< seconds the lunge takes off the finish time
    bool     m_lunged = false;               ///< the lunge's ring has been tapped
    int      m_tapKind = -1;                 ///< the last judged tap's SxTapE
    float    m_tapUntil = 0.0f;              ///< ... its seconds from the beat (positive: early)
    unsigned m_tapSeq = 0;                   ///< ... counts the taps judged
    unsigned m_events = 0;                   ///< SxEventE since the sport last read them
    SxBrainS m_brain;                        ///< the computer's plan
};

/**
 * @brief How far apart two racers' bodies are: the distance between their capsules' axes (along the heading); they
 *        are kept at least 0.72 m apart, shoulder to shoulder.
 * @param[in] a  a racer
 * @param[in] b  another
 * @return the distance (m)
 */
float sxBodyDistance( const SxRacerS &a, const SxRacerS &b );

/** @brief A heat of four. */
class SxHeat
{
public:
    /**
     * @brief Four racers into the gate.
     * @param[in] course      the course (kept by pointer)
     * @param[in] racers      the four, with their entry, player, bib and skill set
     * @param[in] seed        the heat's randomness (the computer's plans, crashes)
     */
    void start( const SxCourse *course, const std::vector<SxRacerS> &racers, unsigned seed );

    /**
     * @brief One physics step.
     * @param[in] controls  the players' controls, by racer (the computer's racers ignore theirs)
     * @param[in] autoAll   the computer races every racer (the demo, the heats without a player)
     */
    void step( const SxControlS *controls, bool autoAll );

    /**
     * @brief Races the heat to its end without a window.
     * @param[in] limit  seconds at most
     */
    void runToEnd( float limit = 240.0f );

    /** @return seconds since the heat began */
    float clock() const { return m_clock; }
    /** @return when the gate drops (heat clock) */
    float goTime() const { return SxFirstBeat + SxGoBeat * SxBeat; }
    /**
     * @param[in] k  a beat (0 the first)
     * @return its time (heat clock)
     */
    float beatTime( int k ) const { return SxFirstBeat + k * SxBeat; }
    /** @return seconds since the gate dropped (below 0 before) */
    float raceTime() const { return m_clock - goTime(); }
    /** @return how far the gate's bars have dropped (0 closed .. 1 down) */
    float gateOpen() const { return clampf( ( m_clock - goTime() ) / 0.18f, 0.0f, 1.0f ); }
    /** @return all four have a place */
    bool over() const { return m_over; }
    /** @return the racers */
    std::vector<SxRacerS> &racers() { return m_racers; }

    /**
     * @brief Throws a racer down now (to look at the falls: COLDGOLD_FALL, Tumble.h).
     * @param[in] i  the racer
     */
    void throwDown( int i )
    {
        if ( i >= 0 && i < static_cast<int>( m_racers.size() ) ) crash( m_racers[i] );
    }
    /** @return the racers */
    const std::vector<SxRacerS> &racers() const { return m_racers; }
    /** @return the course */
    const SxCourse &course() const { return *m_course; }

    /** @return the racers by place now: over the line by time, the others by how far they are */
    std::vector<int> order() const;

    /**
     * @brief The computer's controls for a racer.
     * @param[in] i  the racer
     * @return its controls
     */
    SxControlS think( int i );

    /** @param[in] difficulty  0 beginner .. 2 pro: how wide the rings' windows are */
    void setDifficulty( int difficulty ) { m_difficulty = difficulty; }

    /**
     * @brief Snowboard cross instead of ski cross: the same course and heat, other racers. After the gate's pull the
     *        hands paddle on the snow three times and the legs pump the start's first waves twice (no poles, no skating
     *        step); the rider stands sideways, so the air takes more of him and his crouch is not a skier's tuck; the
     *        board pumps the rollers a little better and holds a berm a little worse.
     * @param[in] board  snowboarders race
     */
    void setBoard( bool board ) { m_board = board; }
    /** @return snowboarders race */
    bool board() const { return m_board; }

    /** @brief What a ring shows the player. */
    struct CueInfoS
    {
        SxTapE m_kind = SxTapE::NONE;   ///< what it is for
        float  m_until = 0.0f;          ///< seconds until the beat (negative: just gone by)
        float  m_lead = 0.9f;           ///< it closes over this long
    };

    /**
     * @param[in] i  a racer
     * @return the next ring for him: the start's beat, a pre-jump, the rollers' first crest, the overtaking ring, the
     *         lunge (kind NONE: none within sight)
     */
    CueInfoS cue( int i ) const;

    /**
     * @param[in] i  a racer
     * @return its grip limit's speed through the berm ahead at its line (m/s; 99 without a berm near)
     */
    float turnSpeed( int i ) const;

private:
    const SxCourse       *m_course = nullptr;      ///< the course
    std::vector<SxRacerS> m_racers;                ///< the four
    float                 m_clock = 0.0f;          ///< seconds since the heat began
    bool                  m_over = false;          ///< all placed
    float                 m_firstFinish = -1.0f;   ///< the heat clock when the first crossed the line
    Rng                   m_rng{ 1 };              ///< crashes, the plans
    int                   m_difficulty = 1;        ///< the rings' windows
    bool                  m_board = false;         ///< snowboard cross (setBoard())

    /**
     * @brief A racer's step.
     * @param[in,out] r  the racer
     * @param[in]     c  its controls
     */
    void move( SxRacerS &r, const SxControlS &c );

    /**
     * @brief A press of the action in the start's rhythm: which beat, how well.
     * @param[in,out] r  the racer
     */
    void beatPress( SxRacerS &r );

    /** @brief The start beats nobody pressed in time count as missed. */
    void missBeats();

    /** @brief Capsules on the snow plane: contact between the racers, side by side and tip to tail. */
    void contacts();

    /**
     * @brief A racer goes down.
     * @param[in,out] r  the racer
     */
    void crash( SxRacerS &r );

    /**
     * @brief A player's controls for this step: taps judged on their rings (the pump, the pre-jump, the burst past, the
     *        lunge), the autopilot's line, tuck and brake where the stick and triggers are left alone, what the
     *        helps do by themselves.
     * @param[in] i  the racer
     * @param[in] c  what the player did
     * @return what the racer does
     */
    SxControlS humanControls( int i, const SxControlS &c );

    /**
     * @brief Records a judged tap.
     * @param[in,out] r      the racer
     * @param[in]     kind   what it was for
     * @param[in]     until  seconds from the tap to the beat (positive: early)
     */
    void tapped( SxRacerS &r, SxTapE kind, float until );

    /**
     * @brief Plans a computer racer's heat (its start beats, its pre-jumps).
     * @param[in,out] r  the racer
     */
    void plan( SxRacerS &r );
};

/**
 * @brief Judges a try of the start drill: the six beats (the gate, the pull, two pole pushes, two skating steps)
 *        against the starter's cadence.
 * @param[in] r  the racer after its last beat
 * @return the try: its value the share of the beats' quality (0 .. 100), perfect when every beat was on the spot
 */
DrillTryS judgeStartDrill( const SxRacerS &r );

/**
 * @param[in] beat   a start beat (SxGoBeat .. SxLastBeat)
 * @param[in] board  snowboard cross (its beats: the pull, three paddles, two pumps)
 * @return what it is for: "Zug" (the pull), "Stockschub" (poles), "Skating"; on a board "Paddeln", "Pumpen"
 */
const char *beatName( int beat, bool board = false );

}   // namespace coldgold
