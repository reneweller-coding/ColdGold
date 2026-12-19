/**
 * @file SkimoRacer.h
 * @brief A ski mountaineer in the sprint, and a heat of them: the climb in strides, the kick turns, the transitions,
 *        the bootpack, the descent; the heart and the legs; the computer's tactics; six at once on the course.
 *
 * The climb goes by strides: each one slides a ski forward a stride's length, so the racer's speed is the stride's
 * length over the time between two of them. A stride before the ski has finished its slide (shorter on the steep)
 * slips; strides close together are fast but drive the pulse up, and past the red zone the legs go sour: the strides
 * get shorter and slower for a long while. The kick turns have one ring and the transitions two, all on the action
 * button (the steps between them run by themselves); a press too early fumbles and costs time; on the beginner's
 * difficulty the game takes the taps itself. On the descent a neutral stick leaves the steering and the tuck to the
 * autopilot.
 *
 * @author Rene Weller
 */
#pragma once

#include "Motion.h"
#include "Rng.h"
#include "SkimoCourse.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a racer is doing. */
enum class SkimoModeE : int
{
    WAIT = 0,   ///< on the start line
    SKIN,       ///< climbing on skins
    KICK,       ///< a kick turn at a corner
    TRANS,      ///< a transition
    BOOT,       ///< on foot, the skis on the back
    DOWN,       ///< the descent
    DONE        ///< over the line, gliding out
};

/** @brief An input of a sequence (and of the strides). */
enum SkimoInE : int
{
    SI_ACTION = 0,   ///< the action button
    SI_LEFT,         ///< the left trigger, the stick or the arrow left
    SI_RIGHT,        ///< ... right
    SI_UP,           ///< the stick or the arrow up
    SI_DOWN,         ///< ... down
    SI_COUNT
};

/** @brief The sequences: the kick turns either way and the three transitions. */
enum SkimoSeqE : int
{
    SQ_KICK_LEFT = 0,   ///< a kick turn to the left
    SQ_KICK_RIGHT,      ///< ... to the right
    SQ_T1,              ///< the skis off and onto the backpack
    SQ_T2,              ///< the skis on again
    SQ_T3,              ///< the skins off, downhill mode
    SQ_COUNT
};

/** @brief A sequence's recipe. */
struct SkimoRecipeS
{
    int         m_count;        ///< steps
    int         m_in[4];        ///< each step's input (SkimoInE)
    float       m_act[4];       ///< each step's motion after it is pressed (s)
    float       m_ring;         ///< the ring's time to close (s)
    const char *m_de[4];        ///< what each step does, German
    const char *m_en[4];        ///< ... English
    int         m_autoMask = 0; ///< steps (bit k) that run by themselves after the one before: only the others have a ring
};

/**
 * @param[in] seq  a sequence (SkimoSeqE)
 * @return its recipe
 */
const SkimoRecipeS &skimoRecipe( int seq );

/** @brief A sequence on its way. */
struct SkimoSeqS
{
    int   m_kind = -1;        ///< SkimoSeqE, -1 none
    int   m_step = 0;         ///< the step on now
    int   m_state = 0;        ///< 0 the ring closing, 1 the step's motion, 2 a fumble
    float m_clock = 0.0f;     ///< seconds in the state
    int   m_errors = 0;       ///< fumbles
    int   m_perfect = 0;      ///< steps hit right on the ring
    float m_lost = 0.0f;      ///< seconds lost to fumbles and waiting
    float m_total = 0.0f;     ///< seconds the sequence took
    int   m_judge = 0;        ///< the last press: 2 perfect, 1 good, 0 late, -1 too early, -2 wrong
    float m_judgeAge = 9.0f;  ///< seconds since it
    float m_aiAt = 0.0f;      ///< the computer: when it presses (s into the ring)
    bool  m_aiWrong = false;  ///< ... and that it fumbles
};

/** @brief What a racer is told to do in a frame (the player's controls or the computer's). */
struct SkimoControlS
{
    bool  m_press[SI_COUNT] = {};   ///< inputs pressed this frame
    float m_steer = 0.0f;           ///< the descent: -1 right .. 1 left
    bool  m_tuck = false;           ///< the descent's tuck
};

/** @brief What a racer looks like now: everything its pose needs (also what a recorded run keeps). */
struct SkimoLookS
{
    Vector3    m_pos{};               ///< the body's point on the snow (between the feet)
    float      m_yaw = 0.0f;          ///< its heading (0 along +z, positive to the left)
    SkimoModeE m_mode = SkimoModeE::WAIT;   ///< what it does
    int        m_seq = -1;            ///< the sequence on (SkimoSeqE)
    int        m_seqStep = 0;         ///< its step
    int        m_seqState = 0;        ///< 0 waiting for the press, 1 moving, 2 fumbling
    float      m_seqU = 0.0f;         ///< 0..1 through the step's motion (or the fumble)
    float      m_yawIn = 0.0f;        ///< a kick turn: the heading coming in
    float      m_yawOut = 0.0f;       ///< ... going on
    Vector3    m_foot[2] = {};        ///< the feet's points on the snow: [0] left, [1] right
    float      m_lift[2] = {};        ///< how high each foot is lifted off the snow (m)
    float      m_footYaw[2] = {};     ///< each ski's heading
    float      m_footPitch[2] = {};   ///< each ski's slope along it (rad, tip up)
    Vector3    m_plant[2] = {};       ///< where each pole went in on the climb (the snow)
    bool       m_planted[2] = {};     ///< ... and that it is in the snow now
    int        m_stance = 0;          ///< the foot carrying the weight (0 left, 1 right)
    float      m_swing = 1.0f;        ///< 0..1 through the other foot's slide or step
    float      m_tuck = 0.0f;         ///< the descent: 0 upright .. 1 deep tuck
    float      m_lean = 0.0f;         ///< ... into a turn (rad, + left)
    float      m_air = 0.0f;          ///< ... seconds in the air (0 on the snow)
    float      m_land = 0.0f;         ///< ... a landing's give, fading (0..1)
    float      m_grade = 0.0f;        ///< the slope along the track
    float      m_v = 0.0f;            ///< speed (m/s)
    float      m_pulse = 80.0f;       ///< heart rate (the breathing)
    bool       m_onBack = false;      ///< the skis on the backpack
    bool       m_skins = true;        ///< the skins on the skis
    float      m_clock = 0.0f;        ///< the racer's own seconds (idle motion)
    int        m_feel = -1;           ///< the feelings after the line: what the race was worth (CheerResultE; -1 none)
    float      m_feelT = -1.0f;       ///< ... seconds since they began (below 0: not yet)
    // A fall on the descent (Tumble.h on the body).
    float         m_fallT = -1.0f;        ///< seconds since it began (below 0: none)
    Vector3       m_fallVel{};            ///< the body's velocity then (world)
    float         m_fallSide = 1.0f;      ///< thrown to its left (+1) or right (-1)
    bool          m_fallBack = false;     ///< a landing with the skis across: onto the back (else over the side)
    MotionGroundF m_ground = nullptr;     ///< the snow's height (world)
    const void   *m_groundOf = nullptr;   ///< ... its data
};

/** @brief A racer. */
struct SkimoRacerS
{
    // Who.
    int         m_athlete = -1;      ///< in the event's field
    int         m_human = -1;        ///< -1 the computer, else the player (0, 1)
    std::string m_name;              ///< shown name
    std::string m_nation;            ///< three letters ("" for the players)
    float       m_level = 1.0f;      ///< the climb's cadence over the reference's (below 1 faster)
    float       m_pace = 0.88f;      ///< the computer: its cruising pace (share of its fastest cadence)
    float       m_fumble = 0.04f;    ///< the computer: its chance to fumble a step
    float       m_lineErr = 0.4f;    ///< the computer: how far it strays from its line (m)
    float       m_ease = 181.0f;     ///< the computer: the pulse at which it eases off
    float       m_attack = 0.06f;    ///< the computer: how much harder it goes off the start and up the ridge
    int         m_slot = 0;          ///< its start lane and transition place (0 .. 5)
    bool        m_helpSeq = false;   ///< a player: the kick turns and transitions are taken by themselves (Einsteiger)
    bool        m_puppet = false;    ///< played back from a recording (the game moves it, the heat does not)
    Color       m_suit[3] = {};      ///< suit, stripes, legs
    int         m_body = 0;          ///< 0 male, 1 female

    // Where.
    SkimoModeE m_mode = SkimoModeE::WAIT;   ///< what it does
    float      m_s = 0.0f;           ///< metres along the course (the body)
    float      m_v = 0.0f;           ///< speed (m/s)
    float      m_off = 0.0f;         ///< across the track (m, + left)
    int        m_lane = 0;           ///< the lane it keeps
    float      m_time = 0.0f;        ///< its race clock
    float      m_finish = 0.0f;      ///< its time over the line (0 not yet), penalties in
    float      m_penalty = 0.0f;     ///< seconds for missed gates
    int        m_missed = 0;         ///< gates missed
    int        m_gate = 0;           ///< the next gate
    int        m_corner = 0;         ///< the next kick turn
    int        m_trans = 0;          ///< the next transition (0 .. 2; 3 all done)
    bool       m_arriving = false;   ///< walking into a transition to its place
    bool       m_blocked = false;    ///< held up by the racer ahead
    float      m_splits[4] = {};     ///< the clock at T1, T2, T3 and the finish

    // The heart and the legs.
    float m_pulse = 82.0f;           ///< heart rate (bpm)
    float m_acid = 0.0f;             ///< the legs gone sour (0 .. 1): slower strides
    float m_intensity = 0.0f;        ///< the strides' recent pace (share of the fastest)
    float m_maxPulse = 0.0f;         ///< the race's highest
    float m_red = 0.0f;              ///< seconds in the red zone

    // The strides (and the steps on foot).
    float m_since = 2.0f;            ///< seconds since the last
    float m_interval = 1.0f;         ///< the time between the last two
    int   m_stance = 0;              ///< the foot standing: 0 left, 1 right
    float m_foot[2] = {};            ///< each foot's place along the course (m)
    float m_swingFrom = 0.0f;        ///< where the moving foot set off
    float m_swingTo = 0.0f;          ///< ... where it goes
    float m_swingTime = 0.5f;        ///< ... how long it takes
    int   m_timing = 0;              ///< the last stride: 0 fine, -1 slipped (too early), 2 the same foot twice
    float m_strideAge = 9.0f;        ///< seconds since it (the HUD's flash)

    // Kick turns and transitions.
    SkimoSeqS m_seq;                 ///< the one on
    float     m_yaw = 0.0f;          ///< the heading in a kick turn
    float     m_yawIn = 0.0f;        ///< ... coming in
    float     m_yawOut = 0.0f;       ///< ... going on
    int       m_perfects = 0;        ///< sequences done without a flaw
    float     m_seqLost = 0.0f;      ///< seconds lost in them altogether

    // The descent.
    float m_phi = 0.0f;              ///< its heading against the piste's (rad, + left)
    float m_tuck = 0.0f;             ///< 0 upright .. 1 tuck
    float m_y = 0.0f;                ///< its height (in the air)
    float m_vy = 0.0f;               ///< ... rising
    bool  m_air = false;             ///< airborne
    float m_airTime = 0.0f;          ///< seconds of this flight
    float m_land = 0.0f;             ///< a landing's give (fading)
    float m_lean = 0.0f;             ///< into the turn (rad)
    float m_fallT = -1.0f;           ///< a fall: seconds since (below 0: none)
    float m_fallV = 0.0f;            ///< ... the speed it began with
    float m_fallSide = 1.0f;         ///< ... thrown to the left (+1) or right (-1)
    bool  m_fallBack = false;        ///< ... a landing with the skis across (onto the back)
    int   m_falls = 0;               ///< falls in the race

    Rng   m_rng{ 1 };                ///< the computer's chance
};

/** @brief How the heats are played (by the difficulty). */
struct SkimoRulesS
{
    float m_window = 0.11f;     ///< a sequence's press counts as perfect this close to the ring (s)
    float m_early = 0.92f;      ///< a stride sooner than this share of the slide slips
    float m_gatePenalty = 5.0f; ///< seconds for a missed gate
};

/**
 * @param[in] difficulty  0 easy .. 2 hard
 * @return its rules
 */
SkimoRulesS skimoRules( int difficulty );

/** @brief A heat: up to six racers at once on the course (or one alone, the qualification). */
class SkimoHeat
{
public:
    /**
     * @brief A heat on a course.
     * @param[in] course  the course (kept by reference)
     * @param[in] rules   the rules
     */
    SkimoHeat( const SkimoCourse &course, const SkimoRulesS &rules ) : m_course( course ), m_rules( rules ) {}

    /**
     * @brief Puts a racer on the start line.
     * @param[in] r  the racer (its slot set)
     */
    void add( const SkimoRacerS &r );

    /** @brief The start: everybody goes. */
    void go();

    /** @return it has started */
    bool started() const { return m_started; }

    /**
     * @brief Moves the heat on.
     * @param[in] dt        seconds (split into physics steps)
     * @param[in] controls  the players' controls, by racer (null: the computer drives all)
     */
    void update( float dt, const SkimoControlS *controls );

    /** @return everybody is over the line */
    bool over() const;
    /** @return the racers */
    std::vector<SkimoRacerS> &racers() { return m_racers; }
    /** @return the racers */
    const std::vector<SkimoRacerS> &racers() const { return m_racers; }
    /** @return seconds since the start */
    float clock() const { return m_clock; }

    /**
     * @return the racers by their place now: over the line by their times, the others by how far they are
     */
    std::vector<int> order() const;

    /**
     * @param[in] i  a racer
     * @return its look now
     */
    SkimoLookS look( int i ) const;

    /** @return the course */
    const SkimoCourse &course() const { return m_course; }
    /** @param[in] i  the racer COLDGOLD_FALL throws on the descent (the one the camera follows) */
    void watch( int i ) { m_watched = i; }
    /** @return the rules */
    const SkimoRulesS &rules() const { return m_rules; }
    /**
     * @param[in] i  a racer
     * @return the time its ski's slide takes now: a stride sooner slips (s)
     */
    float slideTime( int i ) const { return slide( m_racers[i] ); }

    /**
     * @brief Makes the computer drive a racer for one physics step.
     * @param[in] i   the racer
     * @param[in] dt  the step
     * @return its controls
     */
    SkimoControlS autopilot( int i, float dt );

    /**
     * @brief One racer's physics step (the heat's update does every racer's).
     * @param[in] i   the racer
     * @param[in] c   its controls
     * @param[in] dt  the step
     */
    void step( int i, const SkimoControlS &c, float dt );

    /** @brief What happened to a racer this step that the game makes heard or felt. */
    struct EventS
    {
        int m_racer = 0;   ///< who
        int m_kind = 0;    ///< 1 a stride, 2 a slip, 3 a step done, 4 a fumble, 5 a sequence done (perfect: m_value 1),
                           ///< 6 a gate passed, 7 a gate missed, 8 a landing, 9 the finish
        float m_value = 0.0f;   ///< how much
    };
    /** @return the events since the last call (and forgets them) */
    std::vector<EventS> takeEvents();

private:
    const SkimoCourse       &m_course;   ///< the course
    int                      m_watched = -1;   ///< the racer COLDGOLD_FALL throws
    SkimoRulesS              m_rules;    ///< the rules
    std::vector<SkimoRacerS> m_racers;   ///< everybody
    std::vector<EventS>      m_events;   ///< ... what happened
    std::vector<SkimoControlS> m_pending;   ///< the players' presses not yet stepped (a frame may be shorter than a step)
    float                    m_clock = 0.0f;   ///< seconds since the start
    bool                     m_started = false;   ///< the gun has gone
    float                    m_rest = 0.0f;    ///< the frame's time not yet stepped

    /**
     * @param[in] r  a racer
     * @return its fastest cadence now: the slide's time (s)
     */
    float slide( const SkimoRacerS &r ) const;
    /**
     * @param[in] r  a racer
     * @return a stride's (or a step's) length now (m)
     */
    float strideLength( const SkimoRacerS &r ) const;
    /**
     * @brief A stride (or a step on foot).
     * @param[in] i     the racer
     * @param[in] foot  the foot that goes (0 left, 1 right)
     */
    void stride( int i, int foot );
    /**
     * @brief The heart and the legs follow the work.
     * @param[in,out] r      the racer
     * @param[in]     want   the pulse the work asks for
     * @param[in]     dt     seconds
     */
    void heart( SkimoRacerS &r, float want, float dt );
    /**
     * @brief The moving foot slides on, the body between the feet; held back by the racer ahead.
     * @param[in] i   the racer
     * @param[in] dt  seconds
     */
    void moveFeet( int i, float dt );
    /**
     * @brief A sequence's step: judges a press.
     * @param[in] i  the racer
     * @param[in] c  its controls
     * @param[in] dt seconds
     * @return the sequence is done
     */
    bool sequence( int i, const SkimoControlS &c, float dt );
    /**
     * @brief Begins a sequence.
     * @param[in,out] r     the racer
     * @param[in]     kind  SkimoSeqE
     */
    void beginSequence( SkimoRacerS &r, int kind );
    /**
     * @brief The descent's physics step.
     * @param[in] i   the racer
     * @param[in] c   its controls
     * @param[in] dt  seconds
     */
    void descend( int i, const SkimoControlS &c, float dt );
    /**
     * @brief A fall on the descent.
     * @param[in] i        the racer
     * @param[in] landing  off the kicker with the skis across (else into the soft snow at the edge)
     */
    void fall( int i, bool landing );
    /**
     * @param[in] i  a racer
     * @return how far it may go before running into the one ahead in its lane (m along the course)
     */
    float limit( int i ) const;
    /**
     * @brief A racer held up in a wide part moves to a free lane.
     * @param[in] i  the racer
     */
    void overtake( int i );
    /**
     * @brief Lays a computer's plan for the ring now on.
     * @param[in,out] r  the racer
     */
    void planPress( SkimoRacerS &r );
};

/**
 * @brief The computer racer's solo run on a course (the reference and the checks), without a window.
 * @param[in] course  the course
 * @param[in] rules   the rules
 * @param[in] level   its cadence factor
 * @param[in] pace    its cruising pace
 * @param[out] splits if given: the clock at T1, T2, T3, the finish
 * @return its time (s)
 */
float skimoSolo( const SkimoCourse &course, const SkimoRulesS &rules, float level, float pace, float *splits = nullptr );

}   // namespace coldgold
