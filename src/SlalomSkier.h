/**
 * @file SlalomSkier.h
 * @brief A slalom racer: the physics of short carved turns, the gates judged (a pole passed on the wrong side
 *        disqualifies: "eingefädelt"), the poles knocked away with a cross-block, the computer's driving, and the
 *        racer's own posture: low and compact, the legs inclined into the turn and the upper body angulated out of it
 *        and turned down the hill, quick edge changes, pole plants, the outside arm crossing over to clear the pole.
 *
 * The controls: the stick is the line (where the skis may point: full deflection 75 degrees across the fall line),
 * each turn's edge is set by the trigger on the turn's side (the left one for a left turn), its travel the edge's
 * pressure: a deep edge carves a tight turn, but more than the snow holds at that speed skids and brakes, too little
 * carves a wide one and the racer runs wide of the next gate. On the keyboard the arrows are the line and the action
 * held sets the edge of the turn the arrows ask for, as hard as the snow holds.
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Ghost.h"
#include "Input.h"
#include "Rng.h"
#include "SlalomSlope.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a racer does in a physics step. */
struct SlalomInputS
{
    float m_stick = 0.0f;   ///< the line: -1 left .. 1 right (the keys: turning left, right while held)
    float m_left = 0.0f;    ///< the left turn's edge (the left trigger): 0 .. 1
    float m_right = 0.0f;   ///< the right turn's edge (the right trigger): 0 .. 1
    bool  m_key = false;   ///< the edge set by a key or button held: on the side the line turns to, as hard as it needs
    bool m_keys = false;   ///< the line from the arrow keys: they turn the skis while held (else the stick points them)
    float m_check = 0.0f;   ///< checking the speed (the stick or the arrow back): the skis brushed across, braking
};

/**
 * @brief A player's controls for a racer.
 * @param[in] in     what the devices say this frame
 * @param[in] keys   the line comes from the arrow keys (no gamepad, or a steering key is held)
 * @return the racer's controls
 */
SlalomInputS slalomControls( const InputS &in, bool keys );

/**
 * @param[in] s  the settings (the bindings)
 * @return a steering key (an arrow or a bound one) is held now
 */
bool steeringKeyDown( const SettingsS &s );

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

/** @brief What happened in the last steps (the sport reads and clears it: sound, the pad, the HUD). */
struct SkierEventsS
{
    bool  m_edge = false;         ///< an edge set (a new turn begun)
    int   m_edgeDir = 0;          ///< ... its turn (+1 right, -1 left)
    float m_edgeTiming = 0.0f;    ///< ... how early (below 0) or late it came against the computer's (s; 9 unknown)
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
};

/** @brief How a simulated run is driven. */
enum class PilotE : int
{
    COMPUTER = 0,   ///< the computer, perfectly
    PAD = 1,        ///< like a player on a pad: the line and the triggers a reaction late
    KEYS = 2        ///< like a player on the keyboard: an arrow held while the line is to turn, the action held
};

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
    void tick( float dt ) { m_stateTime += dt; }
    /** @return where the arrow keys turn the skis on to */
    float keyAim() const { return m_keyAim; }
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

private:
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
    float   m_keyPress = 0.0f;              ///< the key's edge, rising while held
    float   m_keyAim = 0.0f;                ///< the arrow keys' line: where the skis turn on to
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
 * @return the run
 */
SlalomRunS simulateRun( SlalomSlope &slope, int lane, Ghost *ghost = nullptr, std::vector<TurnS> *turns = nullptr,
                        PilotE pilot = PilotE::COMPUTER );

/**
 * @brief The edges' gauge at the bottom of the screen: a bar for each trigger, the grip's limit on it, orange where
 *        the edge slides.
 * @param[in] ui     text
 * @param[in] s      the racer
 * @param[in] cx     its middle
 * @param[in] y      its top
 * @param[in] scale    its size (1 the full screen's)
 * @param[in] gamepad  the triggers' names under the bars (else left and right)
 */
void drawEdgeGauge( const Ui &ui, const SlalomSkier &s, float cx, float y, float scale, bool gamepad );

/** @brief The racers' gear (skis, poles, goggles, chin guards): a sport that draws racers holds it while it lives. */
void loadSlalomGear();

/** @brief Lets the gear go (freed when no sport holds it). */
void unloadSlalomGear();

/**
 * @brief The rhythm's pulse on the snow: a ring round the next turn's pole that closes in as the moment to set the
 *        edge comes and flashes then (in 3D, after the scene).
 * @param[in] slope  the slope
 * @param[in] s      the racer
 * @param[in] flash  0..1 the last edge set on the beat (green), below 0 off it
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
     * @param[in] cam  the view
     * @param[in] sun  towards the sun
     */
    void draw( const Camera3D &cam, Vector3 sun ) const;
    /** @brief No spray left in the air (a new racer). */
    void clearSpray() { m_spray.clear(); }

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
