/**
 * @file Jumper.h
 * @brief One jump from the gate to the end of the outrun: the jumper's state, the player's influence on it, and the
 *        report the judges score.
 *
 * The player does four things:
 *  - the inrun: keep the balance in the track (stick left/right); the grooves pull the skis back to the middle, the
 *    track's shaking pushes them off; off the middle the skis drag, and a crooked take-off sends the flight crooked;
 *  - the take-off: press the button at the edge; inside a window several frames wide the jump is perfect, around it
 *    it weakens (with the option the button is held in the inrun, the jumper sinks deeper into the tuck, and the
 *    release is the take-off, timed the same way);
 *  - the flight: pull the stick back to open the V (parallel skis carry less), then keep the body level with
 *    left/right against the take-off's roll, the gusts and the flight's own unrest; a tilted body loses lift and
 *    drifts sideways;
 *  - the landing: press the button a moment before the snow for a telemark; too late is a stiff two-footed landing or
 *    a fall, too early gives the lift away.
 *
 * @author Rene Weller
 */
#pragma once

#include "Hill.h"
#include "Rng.h"
#include "Wind.h"

namespace coldgold
{

/** @brief How demanding the game is. */
struct DifficultyS
{
    const char *m_name;             ///< shown name
    float       m_takeoffPerfect;   ///< half the width of the perfect take-off window (s)
    float       m_takeoffSigma;     ///< how quickly the take-off weakens outside it (s)
    float       m_restore;          ///< how strongly the track's grooves pull the balance back (1/s)
    float       m_instability;      ///< how quickly a tilt in the air grows by itself (1/s)
    float       m_turbulence;       ///< strength of the tilt's disturbances
    float       m_trackNoise;       ///< strength of the inrun's disturbances
    float       m_windScale;        ///< how lively the wind is
    float       m_landingScale;     ///< landing tolerance (above 1 forgiving)
    bool        m_timingAid;        ///< the take-off bar is shown
    bool        m_landingAid;       ///< the telemark cue is shown
};

/**
 * @brief A difficulty.
 * @param[in] index  0 beginner, 1 normal, 2 expert (clamped)
 * @return the settings
 */
const DifficultyS &difficulty( int index );

/** @brief How many difficulties there are. */
constexpr int DifficultyCount = 3;

/** @brief What the player does in a step. */
struct JumpInputS
{
    float m_balance = 0.0f;   ///< stick left/right, -1..1 (inrun: the balance in the track; flight: the body's tilt)
    float m_posture = 0.0f;   ///< stick forward (-1) / back (+1) (flight: pulled back, the V opens)
    bool  m_action = false;   ///< the button went down (take-off, landing, start)
    bool  m_hold = false;     ///< the button is held (the take-off by releasing: the deep tuck, the release jumps)
};

/** @brief Where the jump is. */
enum class PhaseE
{
    GATE,     ///< on the bar, waiting
    INRUN,    ///< in the track
    FLIGHT,   ///< in the air
    OUTRUN,   ///< landed, gliding out
    FALLEN,   ///< fell, sliding
    STOPPED   ///< came to rest
};

/** @brief How the take-off went. */
enum class TakeoffE
{
    NONE,         ///< not yet
    PERFECT,      ///< at the best moment
    GOOD_EARLY,   ///< a touch early
    GOOD_LATE,    ///< a touch late
    EARLY,        ///< too early
    LATE,         ///< too late
    MISSED        ///< no jump at all
};

/** @brief How the landing went. */
enum class LandingE
{
    NONE,             ///< not yet
    TELEMARK,         ///< a clean telemark
    EARLY_TELEMARK,   ///< a telemark, but prepared too early
    TWO_FOOTED,       ///< too late for a telemark
    UNCLEAN,          ///< no landing position at all
    FALL              ///< fell
};

/** @brief Everything the judges and the feedback need. */
struct JumpReportS
{
    float    m_inrunSpeed = 0.0f;          ///< speed at the edge (m/s)
    float    m_balanceError = 0.0f;        ///< mean |balance| in the inrun (0..1)
    float    m_takeoffOffset = 0.0f;       ///< take-off moment relative to the edge (s)
    float    m_takeoffQuality = 0.0f;      ///< 0..1
    TakeoffE m_takeoff = TakeoffE::NONE;   ///< verdict
    float    m_flightTime = 0.0f;          ///< seconds from the edge to the snow
    float    m_postureMean = 0.0f;         ///< mean |tilt| in the air
    float    m_postureMax = 0.0f;          ///< largest |tilt|
    float    m_vOpenTime = -1.0f;          ///< seconds from the take-off until the V was fully open (-1: never)
    float    m_brokenTime = 0.0f;          ///< seconds with a broken flight
    float    m_landingLead = -1.0f;        ///< seconds from the landing button to the snow (-1: not pressed)
    float    m_impact = 0.0f;              ///< speed into the slope at the landing (m/s)
    LandingE m_landing = LandingE::NONE;   ///< verdict
    float    m_distance = 0.0f;            ///< measured distance, to half metres (m)
    float    m_wind = 0.0f;                ///< mean headwind in the air (m/s)
    float    m_maxHeight = 0.0f;           ///< highest point above the slope (m)
    float    m_landingSpeed = 0.0f;        ///< speed at the landing (m/s)
};

/** @brief A telemark the judges find no fault with is set this long before the snow at the latest (s). */
constexpr float CleanTelemarkLate = 0.28f;
/** @brief ... and at the earliest (s). */
constexpr float CleanTelemarkEarly = 0.65f;

/**
 * @param[in] r  a jump
 * @return it ended in a clean telemark: set inside the window the judges find no fault with
 */
inline bool cleanTelemark( const JumpReportS &r )
{
    return r.m_landing == LandingE::TELEMARK && r.m_landingLead >= CleanTelemarkLate && r.m_landingLead <= CleanTelemarkEarly;
}

/**
 * @brief The body's look, for the drawing (every value eased, so nothing jumps).
 *
 * Only floats: a replay blends two recorded looks value by value.
 */
struct PoseS
{
    float m_sit = 0.0f;        ///< on the bar
    float m_tuck = 0.0f;       ///< inrun position
    float m_deep = 0.0f;       ///< the tuck taken deeper (the button held for a take-off by releasing)
    float m_extend = 0.0f;     ///< take-off extension
    float m_flight = 0.0f;     ///< V-style
    float m_telemark = 0.0f;   ///< landing position
    float m_stand = 0.0f;      ///< standing up in the outrun
    float m_fall = 0.0f;       ///< fallen
    float m_tilt = 0.0f;       ///< the body's sideways tilt (flight; positive right)
    float m_balance = 0.0f;    ///< sideways lean (inrun)
    float m_vSpread = 0.0f;    ///< skis' V opening 0..1
    float m_skiPitch = 0.0f;   ///< the skis' angle to the horizontal (rad, tip up positive)
    float m_flail = 0.0f;      ///< arms flailing (broken flight)
    float m_spin = 0.0f;       ///< a fall's tumbling (rad)
    float m_clock = 0.0f;      ///< the look's own clock (s), for its small motions (it runs with a replay's time)
    float m_push = 0.0f;       ///< metres slid from the bar after the push-off (the hands let go of it on the way)
    float m_look = 0.0f;       ///< on the bar: 1 looks down the inrun, 0 ahead
    float m_steer = 0.0f;      ///< the stick's correction, -1..1 (inrun: the balance, flight: the tilt)
    float m_gust = 0.0f;       ///< flight: a gust's push the body answers
    float m_absorb = 0.0f;     ///< landing: the knees giving under the impact, 0..1
    float m_twoFeet = 0.0f;    ///< landing on both feet, no telemark, 0..1
    float m_brake = 0.0f;      ///< outrun: the snowplough, 0..1
    float m_turn = 0.0f;       ///< outrun: the skis turned across to stop (rad, positive to his left)
    float m_joy = 0.0f;        ///< at rest after a good jump: celebrating, 0..1
    float m_sad = 0.0f;        ///< at rest after a poor one: shaking the head, 0..1
    float m_rest = 0.0f;       ///< seconds at rest, or all but (the celebration's clock)
    float m_tumble = 0.0f;     ///< a fall: thrown about, 0..1 (fades as the slide calms)
    float m_fallT = -1.0f;     ///< seconds since a fall's touch-down (below 0: none; the real fall, Tumble.h)
};

/** @brief The jumper and the jump. */
class Jumper
{
public:
    /**
     * @brief Puts the jumper on the bar.
     * @param[in] hill  the hill (kept by reference)
     * @param[in] diff  the difficulty
     * @param[in] seed  random seed for the disturbances
     */
    void reset( const Hill &hill, const DifficultyS &diff, unsigned seed );

    /** @brief Leaves the bar. */
    void start();

    /**
     * @brief Moves the start down the inrun (a lower gate), on the bar only.
     * @param[in] u  metres below the top gate
     */
    void setGate( float u );

    /**
     * @brief The take-off by releasing (an option): the button held in the inrun takes the jumper deeper into the
     *        tuck, and its release is the take-off, timed as a press is. A press in the inrun arms it at once (a quick
     *        tap jumps as it comes up); the button still held from the start at the gate arms it once it has been
     *        held for a moment, so the tap that started does not jump. Set after reset().
     * @param[in] on  release instead of press
     */
    void setTakeoffByRelease( bool on ) { m_byRelease = on; }

    /**
     * @brief Starts the jump a few seconds before the edge (the take-off drill): the inrun from the bar is run ahead
     *        without the player, so the speed and the posture are a full run's. On the bar only.
     * @param[in] seconds  how long before the edge the player takes over
     */
    void startNearEdge( float seconds );

    /**
     * @brief Starts the jump in the air (the landing drill): a clean jump (the take-off at the best moment, the V
     *        open, the body held level) is flown ahead without the player in calm air. On the bar only.
     * @param[in] seconds  how long before the snow the player takes over (were the clean jump flown on)
     */
    void startInFlight( float seconds );

    /**
     * @brief One physics step (PhysicsStep seconds).
     * @param[in] in    the player's input (m_action only in the first step of a frame)
     * @param[in] wind  the wind
     */
    void step( const JumpInputS &in, const Wind &wind );

    /** @return where the jump is */
    PhaseE phase() const { return m_phase; }
    /** @return seconds in the current phase */
    float phaseTime() const { return m_phaseTime; }
    /** @return seconds since the push-off (the jump's own clock) */
    float time() const { return m_time; }
    /** @return the take-off button has gone down, or come up by releasing (or the jump is made) */
    bool takeoffPressed() const { return m_pressed || m_tookOff; }
    /** @return the take-off is the button's release (the option) */
    bool takeoffByRelease() const { return m_byRelease; }
    /** @return the button is held for a take-off by releasing (the deep tuck) */
    bool holding() const { return m_holding; }
    /** @return the feet's position in the hill's plane */
    Vector2 position() const { return m_pos; }
    /** @return the velocity in the hill's plane */
    Vector2 velocity() const { return m_vel; }
    /** @return sideways offset from the hill's axis (m, positive left) */
    float lateral() const { return m_lateral; }
    /** @return speed (m/s) */
    float speed() const { return Vector2Length( m_vel ); }
    /** @return the balance in the track (-1..1) */
    float balance() const { return m_balance; }
    /** @return the body's tilt in the air (0 level, positive right) */
    float tilt() const { return m_tilt; }
    /** @return how fast the tilt changes (1/s) */
    float tiltRate() const { return m_tiltRate; }
    /** @return how far the V is open (0..1) */
    float vOpen() const { return m_vOpen; }
    /** @return seconds until the edge (inrun), else 0 */
    float timeToEdge() const;
    /** @return metres to the edge (inrun), else 0 */
    float distanceToEdge() const { return m_phase == PhaseE::INRUN ? m_hill->inrunLength() - m_u : 0.0f; }
    /** @return the jump has been made (the take-off impulse is in) */
    bool tookOff() const { return m_tookOff; }
    /** @return seconds since the take-off */
    float airTime() const { return m_tookOff ? m_time - m_takeoffTime : 0.0f; }
    /** @return the landing position is being taken */
    bool landingPressed() const { return m_landPressed; }
    /** @return height of the feet above the slope (m) */
    float heightAboveGround() const;
    /** @return seconds until the snow at the present closing speed (large when far) */
    float timeToImpact() const;
    /** @return the distance below the jumper now, as the hill measures (m) */
    float distanceNow() const { return m_hill->distanceAt( m_pos.x ); }
    /** @return the report */
    const JumpReportS &report() const { return m_report; }
    /** @return the body's look */
    const PoseS &pose() const { return m_pose; }
    /** @return the hill */
    const Hill &hill() const { return *m_hill; }

private:
    const Hill        *m_hill = nullptr;         ///< the hill
    const DifficultyS *m_diff = nullptr;         ///< the difficulty
    Rng                m_rng;                    ///< disturbances
    PhaseE             m_phase = PhaseE::GATE;   ///< phase
    float              m_time = 0.0f;            ///< seconds since start()
    float              m_phaseTime = 0.0f;       ///< seconds in the phase

    float m_u = 0.0f;             ///< inrun: metres from the gate
    float m_runSpeed = 0.0f;      ///< inrun and outrun: speed along the track (m/s)
    float m_balance = 0.0f;       ///< inrun balance
    float m_trackNoise = 0.0f;    ///< inrun disturbance
    float m_balanceSum = 0.0f;    ///< integral of |balance|
    bool  m_pressed = false;      ///< the take-off button went down in the inrun (by releasing: came up)
    float m_pressTime = 0.0f;     ///< when
    bool  m_byRelease = false;    ///< the take-off is the button's release (the option)
    bool  m_armed = false;        ///< ... the button has been taken: its release jumps
    bool  m_holding = false;      ///< ... the button is held now (the deep tuck)
    float m_holdTime = 0.0f;      ///< ... for how long (s)
    float m_edgeTime = 0.0f;      ///< when the edge was passed
    bool  m_pending = false;      ///< in the air, the jump not made yet
    bool  m_tookOff = false;      ///< the jump has been made
    float m_takeoffTime = 0.0f;   ///< when
    float m_drift0 = 0.0f;        ///< the take-off's roll (tilt per second at the start)

    Vector2 m_pos{};                  ///< feet position
    Vector2 m_vel{};                  ///< velocity
    float   m_tilt = 0.0f;            ///< the body's tilt
    float   m_tiltRate = 0.0f;        ///< its last rate
    float   m_tiltNoise = 0.0f;       ///< flight disturbance
    float   m_vOpen = 0.0f;           ///< how far the V is open (0..1)
    bool    m_landPressed = false;    ///< landing position asked for
    float   m_landPressTime = 0.0f;   ///< when
    float   m_landBlend = 0.0f;       ///< 0..1 into the landing position
    float   m_tiltSum = 0.0f;         ///< integral of |tilt|
    float   m_windSum = 0.0f;         ///< integral of the headwind in the air
    float   m_lateral = 0.0f;         ///< sideways offset
    float   m_lateralVel = 0.0f;      ///< sideways speed
    float   m_along = 0.0f;           ///< outrun: metres along the profile

    // Only for the look (the physics never reads them).
    float m_startU = 0.0f;   ///< where the push-off began (m from the top gate)
    float m_steer = 0.0f;    ///< the stick left/right in the last step
    float m_gust = 0.0f;     ///< the gust's push on the tilt in the last step

    JumpReportS m_report;   ///< the jump's report
    PoseS       m_pose;     ///< look

    /**
     * @brief Makes the jump.
     * @param[in] offset  the moment relative to the edge (s)
     * @param[in] missed  no jump at all
     */
    void takeOff( float offset, bool missed );

    /**
     * @brief The take-off by releasing: follows the button in the inrun and in the moment after the edge.
     * @param[in] in  the step's input
     * @param[in] dt  seconds
     * @return the button has come up after it was taken: the moment of the take-off
     */
    bool released( const JumpInputS &in, float dt );

    /**
     * @brief Runs the jump on with clean controls in calm air (the drills' starts): the balance held, the take-off at
     *        the best moment, the V opened, the body level.
     * @param[in] until  the jump's clock at which it stops (s); it stops in the snow at the latest
     */
    void runAhead( float until );

    /** @brief The skis meet the snow: the verdict, the distance, the outrun. */
    void touchDown();

    /**
     * @brief Eases the look towards the state.
     * @param[in] dt  seconds
     */
    void updatePose( float dt );
};

}   // namespace coldgold
