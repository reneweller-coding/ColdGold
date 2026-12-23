/**
 * @file SlalomSkier.h
 * @brief A slalom racer: the physics of short carved turns, the gates judged (a pole passed on the wrong side
 *        disqualifies: "eingefädelt"), the poles knocked away with a cross-block, the computer's driving, and the
 *        racer's own posture: low and compact, the legs inclined into the turn and the upper body angulated out of it
 *        and turned down the hill, quick edge changes, pole plants, the outside arm crossing over to clear the pole.
 *
 * The controls (rhythm and timing, not stick precision): the racer carves round each gate on the computer's line by
 * himself. The player's job is the edge change on the gates' rhythm: as each turn comes he taps its side (a flick of
 * the stick, the d-pad, an arrow key, or the trigger on the turn's side). The moment decides the line: on the beat it
 * is fast and clean, early it cuts tight and slow, late it runs wide (and may miss the gate). How forgiving that is
 * depends on the difficulty. The stick held into the turn only tightens or loosens it a little.
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Cheer.h"
#include "Embrace.h"
#include "Motion.h"
#include "Ghost.h"
#include "Input.h"
#include "Rng.h"
#include "SlalomSlope.h"
#include "SnowFx.h"
#include "Ui.h"

#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

/**
 * @brief What a racer does in a physics step. The computer drives with the edges (m_stick, m_left, m_right); a player
 *        is assisted (m_assist): he only taps the turns' sides (m_tap) and leans the stick into them (m_stick).
 */
struct SlalomInputS
{
    float m_stick = 0.0f;   ///< the line (computer): -1 left .. 1 right; assisted: the stick held, tighter into the turn
    float m_left = 0.0f;    ///< the left turn's edge (the left trigger): 0 .. 1 (computer)
    float m_right = 0.0f;   ///< the right turn's edge (the right trigger): 0 .. 1 (computer)
    float m_check = 0.0f;   ///< checking the speed (the stick back): the skis brushed across, braking
    bool  m_assist = false;   ///< a player: the racer follows the line himself, the taps set the turns' moments
    int   m_tap = 0;          ///< assisted: a tap of a side in this step (+1 right, -1 left)
};

/**
 * @brief A player's raw controls for a racer: the stick or the arrows (m_stick), the triggers, the stick back (m_check).
 * @param[in] in  what the devices say this frame
 * @return the racer's controls (the taps are read from the stream of these by a SlalomTaps)
 */
SlalomInputS slalomControls( const InputS &in );

/**
 * @brief Finds the taps in a player's stream of controls: a flick of the stick, a press of an arrow or of the d-pad, a
 *        squeeze of a trigger past its middle. A held direction taps once; it must go back before the next tap.
 */
class SlalomTaps
{
public:
    /**
     * @brief Reads one frame (or step) of controls.
     * @param[in] raw  the controls
     * @return +1 a tap right, -1 a tap left, 0 none
     */
    int read( const SlalomInputS &raw );

private:
    bool m_armed[2] = { true, true };   ///< ready for a tap (left, right): went back since the last one
};

/** @brief Where a racer is. */
enum class SkierE : int
{
    START = 0,      ///< in the start gate
    RACE = 1,       ///< on the course
    FINISHED = 2,   ///< over the line, stopping
    OUT = 3         ///< disqualified (a pole straddled or a gate missed), stopping
};

/** @brief Why a racer is out. */
enum class OutE : int
{
    NONE = 0,       ///< not out
    STRADDLE = 1,   ///< a pole between the skis ("eingefädelt")
    MISSED = 2      ///< a gate passed on the wrong side
};

/** @brief How a tap came against the turn's moment. */
enum class GradeE : int
{
    NONE = 0,      ///< no tap
    PERFECT = 1,   ///< on the beat
    GOOD = 2,      ///< close
    EARLY = 3,     ///< too early: the turn cuts tight
    LATE = 4       ///< too late: the turn runs wide
};

/** @brief What happened in the last steps (the sport reads and clears it: sound, the pad, the HUD). */
struct SkierEventsS
{
    bool   m_edge = false;         ///< an edge set (a new turn begun)
    int    m_edgeDir = 0;          ///< ... its turn (+1 right, -1 left)
    float  m_edgeTiming = 0.0f;    ///< ... how early (below 0) or late (above) it came against the moment (s; 9 unknown)
    GradeE m_grade = GradeE::NONE; ///< ... how it counts
    bool  m_hit = false;          ///< a pole knocked
    float m_hitStrength = 0.0f;   ///< ... how hard (0..1)
    bool  m_gate = false;         ///< a gate passed
    bool  m_split = false;        ///< an intermediate time taken
    bool  m_out = false;          ///< disqualified now
    bool  m_finish = false;       ///< over the line now
};

/** @brief One computer run down a course (the reference, the checks). */
struct SlalomRunS
{
    float m_time = 0.0f;        ///< over the line (s)
    bool  m_finished = false;   ///< got there without being disqualified
    OutE  m_out = OutE::NONE;   ///< else why not
    int   m_gates = 0;          ///< gates on the course
    int   m_passed = 0;         ///< ... passed
    float m_splits[2] = {};     ///< the intermediate times (s)
    float m_topSpeed = 0.0f;    ///< m/s
    float m_meanSpeed = 0.0f;   ///< m/s along the way
    float m_clear = 9.0f;       ///< the closest a turning pole was passed on its right side (m, the feet)
    int   m_hits = 0;           ///< poles knocked
    int   m_skids = 0;          ///< steps over the edge's grip
    int   m_taps = 0;           ///< a player's taps taken
    int   m_onBeat = 0;         ///< ... perfect or good
    std::vector<float> m_timings;   ///< a player's taps: how early (below 0) or late each came against its beat (s)
};

/** @brief How a simulated run is driven. */
enum class PilotE : int
{
    COMPUTER = 0,   ///< the computer, perfectly
    HUMAN = 1,      ///< a coarse player: full flicks late by a reaction, with timing errors (see HumanS)
    IDLE = 2        ///< a player who gives no input at all
};

/** @brief The coarse player of a simulated run: full flicks of the stick (or nothing), late and off the beat. */
struct HumanS
{
    unsigned m_seed = 1;          ///< his randomness
    int      m_difficulty = 1;    ///< the assist he plays with
    float    m_delayLo = 0.15f;   ///< the reaction against the beat (s): from
    float    m_delayHi = 0.25f;   ///< ... to
    float    m_error = 0.15f;     ///< timing error either way (s)
    bool     m_fixed = false;     ///< no randomness: every tap exactly m_delayLo seconds off the beat (the tuning scan)
};

/** @brief How an assisted racer is helped (per difficulty). */
struct AssistS
{
    float m_early;      ///< how far an early tap cuts the line in (1 as the computer's line ahead of the racer)
    float m_dev;        ///< how far the line runs off while the tap is late (1 as a racer going straight on would)
    float m_wide;       ///< how much of that the line may keep through the next gate (it runs on wide: 0 none .. 1 all)
    float m_perfect;    ///< a tap this close to the beat is perfect (s)
    float m_good;       ///< ... this close is good (s)
    float m_catch;      ///< how hard the racer steers back on the line
    float m_bonus;      ///< a perfect tap gives this much speed (share)
    float m_open;       ///< a tap is taken this early before the beat (s)
};

/**
 * @param[in] difficulty  0 beginner, 1 normal, 2 pro
 * @return the assist
 */
const AssistS &assistFor( int difficulty );

/** @brief A slalom racer. */
class SlalomSkier
{
public:
    /**
     * @brief Into the start gate.
     * @param[in] slope  the slope
     * @param[in] lane   which course
     */
    void reset( const SlalomSlope &slope, int lane );

    /** @brief Out of the start gate: a push with both poles. */
    void go();

    /**
     * @brief Out on the course (a computer racer's mistake): it stops.
     * @param[in] why  straddled or missed
     */
    void disqualify( OutE why );

    /**
     * @brief One physics step (PhysicsStep): the edges, the turn, the snow, gravity, the air; the gates; the poles.
     * @param[in,out] slope  the slope (its poles get knocked)
     * @param[in]     in     the controls
     */
    void step( SlalomSlope &slope, const SlalomInputS &in );

    /**
     * @brief The demo's hand: taps each turn a moment after its beat, like a good player.
     * @param[in] slope  the slope
     * @param[in] late   seconds after the beat
     * @return the controls (assisted, with the tap of this step)
     */
    SlalomInputS demoHand( const SlalomSlope &slope, float late ) const;

    /**
     * @brief How a player is helped from now on (kept over reset()).
     * @param[in] difficulty  0 beginner .. 2 pro
     */
    void setAssist( int difficulty ) { m_assistLevel = difficulty; }

    /** @return the next turn to tap (the turns' count: none left) */
    int pendingTurn() const { return m_pend; }
    /** @return the assist in use (the difficulty) */
    int assistLevel() const { return m_assistLevel; }
    /**
     * @param[in] slope  the slope
     * @param[in] turn   a turn of the course
     * @return where along the slope its tap is due (the beat)
     */
    float beatX( const SlalomSlope &slope, int turn ) const;
    /**
     * @param[in] slope  the slope
     * @return seconds until the next tap is due (negative: it is past), 9 when there is none
     */
    float untilBeat( const SlalomSlope &slope ) const;

    /**
     * @brief The computer's driving: along its line, the edge as deep as the turn wants.
     * @param[in] slope  the slope
     * @param[in] pace   1 its best; above, slower by that factor (it checks its speed when ahead of that pace)
     * @param[in] ref    the computer's best run (when to be where; null: no pace)
     * @return the controls
     */
    SlalomInputS autopilot( const SlalomSlope &slope, float pace = 1.0f, const Ghost *ref = nullptr ) const;

    /**
     * @brief Poses the racer's body for this frame.
     * @param[in] figure  the bodies
     * @param[in] slope   the slope
     * @param[in] cheer   0..1 arms up (a good run)
     */
    void pose( const Figure &figure, const SlalomSlope &slope, float cheer );

    /** @return the racer's feelings after the run (Cheer.h): the sport starts them, cheerAt() shows them */
    Cheer &cheerUp() { return m_cheerUp; }

    /**
     * @brief The moment of the feelings after the run to show at the next pose() (in place of the arms up; the skis
     *        with the feet, the poles with the hands).
     * @param[in] t  seconds since they began (below 0: none)
     */
    void cheerAt( float t ) { m_cheerT = t; }

    /** @return the gesture with the rival after a duel (Embrace.h): the sport starts it, embraceAt() shows it */
    Embrace &embrace() { return m_embrace; }

    /**
     * @brief The moment of the gesture with the rival to show at the next pose() (over the feelings after the run).
     * @param[in] t        seconds since it began (below 0: none)
     * @param[in] partner  the rival's figure frame in this one's
     */
    void embraceAt( float t, const Matrix &partner )
    {
        m_embraceT = t;
        m_partner = partner;
    }

    /**
     * @brief Shows the racer elsewhere than at its own place: gliding over to meet the rival after a duel.
     * @param[in] at    the place (on the snow)
     * @param[in] yaw   the skis' heading there
     * @param[in] w     0 its own place .. 1 there
     * @param[in] turn  0 its own heading .. 1 turned to the place's (first the skis turn, then it glides)
     */
    void meet( Vector3 at, float yaw, float w, float turn )
    {
        m_meetAt = at;
        m_meetYaw = yaw;
        m_meetW = w;
        m_meetTurn = turn;
    }

    /**
     * @brief Poses a recorded racer (a ghost): its matrix, its turn down the hill and its lean.
     * @param[in] figure  the bodies
     * @param[in] g       the recorded moment
     */
    void poseRecorded( const Figure &figure, const GhostFrameS &g );

    /**
     * @brief Draws the racer.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     world   where (world() for the racer, a recorded matrix for a ghost)
     */
    void draw( Renderer &r, const Figure &figure, const Matrix &world ) const;

    /** @return the racer's model matrix: on the skis, leaning into the turn */
    Matrix world() const;
    /** @return the moment to record (the ghost, the replay) */
    GhostFrameS frameNow() const;

    /**
     * @brief The racer's looks.
     * @param[in] outfit  suit, helmet, skis
     */
    void dress( const OutfitS &outfit ) { m_outfit = outfit; }
    /** @return the racer's looks */
    const OutfitS &outfit() const { return m_outfit; }

    /** @return where the racer is */
    SkierE state() const { return m_state; }
    /** @return why out */
    OutE out() const { return m_out; }
    /** @return the course */
    int lane() const { return m_lane; }
    /** @return the feet */
    Vector3 pos() const { return m_pos; }
    /** @return the velocity */
    Vector3 vel() const { return m_vel; }
    /** @return speed (m/s) */
    float speed() const { return Vector3Length( m_vel ); }
    /** @return the skis' heading (rad about y; 0 down along +x) */
    float yaw() const { return m_yaw; }
    /** @return seconds since the start gate opened */
    float time() const { return m_time; }
    /** @return the intermediate times taken (s; 0 not yet) */
    const float *splits() const { return m_splits; }
    /** @return the next gate to pass */
    int nextGate() const { return m_next; }
    /** @return how far the skis slide (0 carved .. 1 sideways) */
    float skid() const { return m_skid; }
    /** @return the edge's pressure now (0..1) */
    float edge() const { return m_edge; }
    /** @return the side of the edge set (+1 the right turn's, -1 the left's, 0 none) */
    int edgeSide() const { return m_side; }
    /** @return the left and the right edge's pressure the controls ask for (the HUD) */
    Vector2 pressures() const { return m_asked; }
    /** @return the pressure the snow holds at this speed (more skids) */
    float limit() const;
    /** @return over the limit: 0 .. 1 */
    float over() const { return m_over; }
    /** @return poles knocked in this run */
    int hits() const { return m_hits; }
    /** @return edges set in the computer's rhythm (within a tenth of a second or so) */
    int onBeat() const { return m_onBeat; }
    /** @return edges set for the turns */
    int edgesSet() const { return m_edgesSet; }
    /** @return the lean into the turn (rad; positive right) */
    float lean() const { return m_lean; }
    /** @return what happened, to read and clear */
    SkierEventsS &events() { return m_events; }
    /** @return seconds since the run's state changed */
    float stateTime() const { return m_stateTime; }
    /**
     * @brief Time goes on for the state's clock (frames; the physics has its own).
     * @param[in] dt  seconds
     */
    void tick( float dt )
    {
        m_stateTime += dt;
        m_poseClock += dt;
    }
    /** @return the closest a turning pole was passed on its right side (m) */
    float clearance() const { return m_clear; }

    /**
     * @param[in] p  an edge's pressure 0..1
     * @return the radius it carves (m)
     */
    static float radius( float p );
    /**
     * @param[in] r  a radius (m)
     * @return the pressure that carves it
     */
    static float pressureFor( float r );

    /**
     * @brief The snow's friction under this racer's skis (a career's wax; 1 for everybody else).
     * @param[in] glide  times the friction
     */
    void setGlide( float glide ) { m_glide = glide; }

private:
    float   m_glide = 1.0f;                 ///< times the snow's friction (the wax)
    SkierE  m_state = SkierE::START;        ///< where the racer is
    OutE    m_out = OutE::NONE;             ///< why out
    int     m_lane = 0;                     ///< the course
    Vector3 m_pos{};                        ///< feet
    Vector3 m_vel{};                        ///< velocity
    Vector3 m_up{ 0, 1, 0 };                ///< the ground's normal under the skis
    float   m_yaw = 0.0f;                   ///< the skis' heading
    float   m_yawRate = 0.0f;               ///< how fast they turn
    float   m_fall = 0.0f;                  ///< the fall line's heading under the racer
    float   m_edge = 0.0f;                  ///< the edge's pressure (follows the trigger in a few hundredths)
    int     m_side = 0;                     ///< the edge set: +1 the right turn's, -1 the left's
    int     m_assistLevel = 1;              ///< the assist a player gets (the difficulty)
    int     m_pend = 0;                     ///< the next turn waiting for its tap
    std::vector<float> m_tapX;              ///< where each turn was tapped (m along the slope; 0 not yet)
    std::vector<float> m_apex;              ///< where each turn's line reaches its extreme (across; the line's own at first)
    std::vector<float> m_tapDev;            ///< how far off the line each tap sets the racer (m, towards the extreme)
    std::vector<float> m_tapPre;            ///< ... how far off he was (the hold) when it came
    float              m_sinceTap = 9.0f;   ///< seconds since the last tap
    float   m_fine = 0.0f;                  ///< the stick held into the turn (smoothed): tighter
    Vector2 m_asked{};                      ///< the pressures asked for (left, right)
    float   m_skid = 0.0f;                  ///< sliding sideways 0..1
    float   m_over = 0.0f;                  ///< over the grip 0..1
    float   m_lean = 0.0f;                  ///< into the turn (rad, positive right)
    float   m_time = 0.0f;                  ///< race time
    float   m_stateTime = 0.0f;             ///< seconds in this state (frames)
    float   m_splits[2] = {};               ///< intermediate times
    int     m_next = 0;                     ///< the next gate
    int     m_turn = 0;                     ///< the next turn
    float   m_sinceEdge = 9.0f;             ///< seconds since the last edge set (the pole plant, the knees' dip)
    int     m_plantSide = 1;                ///< which hand plants (+1 the right turn: the right hand)
    float   m_block = 0.0f;                 ///< the cross-block: 0 .. 1
    int     m_blockSide = 1;                ///< ... the pole's side (+1 right of the racer)
    int   m_blockTurn = -1;      ///< ... the turn whose pole it is (until the hand is back; -1: none)
    float m_blockClock = 0.0f;   ///< ... the pose's clock last time (s)
    float   m_clear = 9.0f;                 ///< closest pass of a turning pole
    int     m_hits = 0;                     ///< poles knocked
    int     m_onBeat = 0;                   ///< edges set in the rhythm
    int     m_edgesSet = 0;                 ///< edges set
    std::vector<unsigned char> m_knocked;   ///< the poles knocked in this run
    SkierEventsS               m_events;    ///< what happened
    OutfitS                    m_outfit;    ///< looks

    // The posed body (model space: x left, y up, z forward along the skis, the feet's middle on the snow).
    std::vector<Matrix> m_bones;                ///< skin matrices
    Matrix              m_skiL{}, m_skiR{};     ///< the skis
    Matrix              m_poleL{}, m_poleR{};   ///< the poles
    Matrix              m_helmetAt{};           ///< the helmet
    Matrix              m_gogglesAt{};          ///< the goggles
    Matrix              m_guardAt{};            ///< the chin guard
    Matrix              m_neckAt{};             ///< the suit's collar (y along the neck, its length)
    bool                m_posed = false;        ///< posed at least once
    Motion              m_motion;               ///< the motion layer (the live racer's; a ghost is posed without)
    float               m_poseClock = 0.0f;     ///< the frames' seconds (the motion layer's clock)
    Cheer               m_cheerUp;              ///< the feelings after the run
    float               m_cheerT = -1.0f;       ///< ... the moment shown (s; below 0 none)
    Embrace             m_embrace;              ///< the gesture with the rival after a duel
    float               m_embraceT = -1.0f;     ///< ... the moment shown (s; below 0 none)
    Matrix              m_partner = MatrixIdentity();   ///< ... the rival's frame in this one's
    Vector3             m_meetAt{};             ///< shown gliding over to here (meet())
    float               m_meetYaw = 0.0f;       ///< ... the heading there
    float               m_meetW = 0.0f;         ///< ... 0 at its own place .. 1 there
    float               m_meetTurn = 0.0f;      ///< ... 0 its own heading .. 1 the heading there

    /**
     * @brief The assisted racer's controls: the taps set the moments of the turns, the racer carves the line himself.
     * @param[in] slope  the slope
     * @param[in] in     what the player does (the tap, the stick)
     * @return the controls for the step
     */
    SlalomInputS assist( const SlalomSlope &slope, const SlalomInputS &in );
    /**
     * @param[in] slope  the slope
     * @param[in] turn   a turn
     * @param[in] x      along
     * @return the computer's line in the segment into that turn, starting from where the last turn really reached its
     *         extreme
     */
    float baseLine( const SlalomSlope &slope, int turn, float x ) const;
    /**
     * @param[in] slope  the slope
     * @param[in] turn   the turn waiting for its tap
     * @param[in] at     where the racer is along the slope
     * @return how far off the computer's line he is by now, running on (m, across; 0 before the beat)
     */
    float holdOffset( const SlalomSlope &slope, int turn, float at ) const;
    /**
     * @param[in] slope  the slope
     * @param[in] x      along
     * @return where the assisted racer's line is (the computer's, its turns shifted by the taps' moments)
     */
    float assistLine( const SlalomSlope &slope, float x ) const;
    /**
     * @brief Drives along a line.
     * @param[in] line   the line across for a position along
     * @param[in] catchUp  how hard to steer back on it
     * @param[in] pace   1 its best; above, slower by that factor
     * @param[in] ref    the computer's best run (when to be where; null: no pace)
     * @return the controls
     */
    SlalomInputS follow( const std::function<float( float )> &line, float catchUp, float pace, const Ghost *ref ) const;

    /**
     * @brief Judges the next gate between two positions of a step.
     * @param[in] slope  the slope
     * @param[in] from   where the step began
     */
    void judge( const SlalomSlope &slope, Vector3 from );
    /**
     * @brief Poles knocked in a step.
     * @param[in,out] slope  the slope
     */
    void knockPoles( SlalomSlope &slope );
    /**
     * @brief The body in a pose.
     * @param[in] figure  the bodies
     * @param[in] rho     the roll into the turn (rad, positive left: the model's x)
     * @param[in] delta   the skis against the fall line (rad, positive right)
     * @param[in] stand   0 racing .. 1 standing
     * @param[in] cheer   arms up
     * @param[in] live    the run's own moments (the pole plant, the cross-block), not for a ghost
     */
    void posture( const Figure &figure, float rho, float delta, float stand, float cheer, bool live );
};

/**
 * @brief A racer down a course without a window.
 * @param[in,out] slope  the slope (built; its poles get knocked)
 * @param[in]     lane   the course
 * @param[out]    ghost  if given: the run recorded
 * @param[in,out] turns  if given: the course's turns get the computer's edge points
 * @param[in]     pilot  who drives
 * @param[in]     human  the simulated player (HUMAN)
 * @return the run
 */
SlalomRunS simulateRun( SlalomSlope &slope, int lane, Ghost *ghost = nullptr, std::vector<TurnS> *turns = nullptr,
                        PilotE pilot = PilotE::COMPUTER, const HumanS *human = nullptr );

/** @brief The last tap's verdict, shown a moment ("perfect", "late") and by the pulse's flash. */
struct RhythmFeedS
{
    GradeE m_grade = GradeE::NONE;   ///< how the last tap came
    float  m_error = 0.0f;           ///< ... how early (negative) or late (s)
    float  m_age = 9.0f;             ///< seconds since

    /**
     * @brief Takes the racer's last events in.
     * @param[in] e  the events (read, not cleared)
     */
    void note( const SkierEventsS &e )
    {
        if ( !e.m_edge || e.m_grade == GradeE::NONE ) return;
        m_grade = e.m_grade;
        m_error = e.m_edgeTiming;
        m_age = 0.0f;
    }
    /**
     * @brief Time goes on.
     * @param[in] dt  seconds
     */
    void tick( float dt ) { m_age += dt; }
    /** @return the last tap was on the beat (perfect or good) and is still fresh: 1 fading to 0; else the other way, off */
    float flash() const
    {
        const float f = std::max( 0.0f, 1.0f - m_age * 2.5f );
        return m_grade == GradeE::PERFECT || m_grade == GradeE::GOOD ? f : -f;
    }
};

/**
 * @brief One of the three lines that tell how a slalom is driven (the menu, the start).
 * @param[in] gamepad  a gamepad is there (its trigger names, else the arrows)
 * @param[in] line     0 what to tap and when, 1 what the moment does, 2 the rest (hold, check the speed)
 * @return the text
 */
std::string tapHelp( bool gamepad, int line );

/**
 * @brief The hint for the next turn, in the guide's place.
 * @param[in] gamepad  a gamepad is there
 * @param[in] dir      the next turn's side (+1 right)
 * @param[in] last     how the last tap came (a hint on what to do better)
 * @return the text
 */
std::string tapHint( bool gamepad, int dir, GradeE last );

/**
 * @brief The rhythm at the bottom of the screen: which side the next turn is tapped on, a ring closing in on the
 *        moment (green when it is due), the last tap's verdict above it.
 * @param[in] ui       text
 * @param[in] slope    the slope
 * @param[in] s        the racer
 * @param[in] feed     the last tap's verdict
 * @param[in] cx       the gauge's middle
 * @param[in] y        its top
 * @param[in] scale    its size (1 the full screen's)
 * @param[in] gamepad  the triggers' names beside the ring (else left and right)
 */
void drawRhythm( const Ui &ui, const SlalomSlope &slope, const SlalomSkier &s, const RhythmFeedS &feed, float cx, float y,
                 float scale, bool gamepad );

/** @brief The racers' gear (skis, poles, goggles, chin guards): a sport that draws racers holds it while it lives. */
void loadSlalomGear();

/** @brief Lets the gear go (freed when no sport holds it). */
void unloadSlalomGear();

/**
 * @brief The rhythm's pulse on the snow: a ring round the next turn's pole that closes in as the moment to tap
 *        comes and flashes then (in 3D, after the scene).
 * @param[in] slope  the slope
 * @param[in] s      the racer
 * @param[in] flash  0..1 the last tap on the beat (green), below 0 off it (RhythmFeedS::flash)
 */
void drawPulse( const SlalomSlope &slope, const SlalomSkier &s, float flash );

/** @brief The marks the racers leave: their tracks in the snow (kept from racer to racer) and their edges' spray. */
class SnowMarks
{
public:
    /**
     * @brief A racer's marks this frame: a point of its tracks every 40 cm, spray where its skis slide.
     * @param[in]     s    the racer
     * @param[in]     who  which racer (its own track)
     * @param[in,out] rng  the spray's randomness
     */
    void mark( const SlalomSkier &s, int who, Rng &rng );
    /**
     * @brief The spray flies and settles.
     * @param[in] dt  seconds
     */
    void update( float dt );
    /**
     * @brief Draws the tracks and the spray (in 3D, after the scene).
     * @param[in] cam      the view
     * @param[in] light    the light
     * @param[in] quality  the graphics level (how much thrown snow, SnowFx)
     */
    void draw( const Camera3D &cam, const LightS &light, int quality );
    /** @brief No spray left in the air (a new racer). */
    void clearSpray()
    {
        m_spray.clear();
        m_fx.clear();
    }

private:
    /** @brief A point of a track. */
    struct PointS
    {
        Vector3 m_left;    ///< left ski
        Vector3 m_right;   ///< right ski
        float   m_skid;    ///< 0 carved .. 1 skidded (a wider, rougher mark)
        int     m_who;     ///< whose
    };
    /** @brief A puff of snow. */
    struct PuffS
    {
        Vector3 m_pos;    ///< where
        Vector3 m_vel;    ///< how fast
        float   m_life;   ///< seconds left
    };
    std::vector<PointS> m_points;         ///< the tracks
    std::vector<PuffS>  m_spray;          ///< the spray
    Vector3             m_last[4] = {};   ///< each racer's last point
    SnowFx              m_fx;             ///< the hockey stops' sheets of snow and the carving edges' spray
    bool                m_stopped[4] = {};   ///< the racer's hockey stop has thrown its sheet
};

/**
 * @param[in] a  an angle (rad)
 * @return the same between -pi and pi
 */
inline float wrapAngle( float a )
{
    return std::atan2( std::sin( a ), std::cos( a ) );
}

}   // namespace coldgold
