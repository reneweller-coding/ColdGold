/**
 * @file BiathlonRange.h
 * @brief The shooting at the range as a plain state machine, without drawing: the crosshair, its sway, the breath, the
 *        shots. The game and the check's simulated human use the very same code.
 *
 * One clear task: fire when the ring closes. The sway of the crosshair swells and ebbs with the breath (one cycle takes
 * `CycleSeconds`); at the end of each ebb it nearly stands still, and that moment is where the ring closes. A shot
 * there hits, a shot at the height of the swell may miss. Holding the breath calms the sway on top of it for four
 * seconds. How the crosshair gets onto the target depends on the difficulty:
 *  - lined up (beginner): it settles on the next target by itself, the breath is held for the player;
 *  - nudged (normal): it settles near the next target, a few millimetres off; the stick may nudge it, but need not;
 *  - free (pro): the stick moves it, as it always did.
 * In the relay a stage has three spare rounds, loaded by hand one at a time (a longer wait), fired only while a target
 * is still up.
 * @author Rene Weller
 */
#pragma once

#include "Rng.h"

#include <raylib.h>

namespace coldgold
{

/** @brief How the crosshair gets onto a target. */
enum class AimModeE : int
{
    LINED_UP = 0,   ///< by itself, exactly
    NUDGED = 1,     ///< by itself, a little off; the stick may nudge it
    FREE = 2        ///< by the stick alone
};

/** @brief What the player (or the simulated human) does in a frame. */
struct RangeInputS
{
    Vector2 m_stick{};      ///< aim (-1 .. 1 each; y up)
    bool    m_hold = false; ///< the breath held
    bool    m_fire = false; ///< fire now
};

/** @brief One stage at the range. */
struct RangeS
{
    static constexpr float CycleSeconds = 3.2f;   ///< one breath cycle (s): the sway swells and ebbs once

    int      m_stage = 0;                 ///< 0 prone, 1 standing
    AimModeE m_mode = AimModeE::NUDGED;   ///< how the aim is made
    bool     m_autoBreath = false;        ///< the breath is held for the player
    int      m_rounds = 5;                ///< rounds in the stage (8 in the relay: three spares)
    Vector2  m_aim{};                     ///< where the rifle points on the plate (mm from its middle; y up)
    Vector2  m_off{};                     ///< the offset of the lined-up aim (mm) plus the nudges
    Vector2  m_sway{};                    ///< the crosshair's sway now (mm)
    bool     m_hit[5] = {};               ///< the targets down
    int      m_shots = 0;                 ///< rounds fired
    bool     m_lastHit = false;           ///< the last shot hit
    float    m_breath = 0.0f;             ///< seconds the breath has been held
    float    m_breathRest = 0.0f;         ///< seconds until it can be held again
    float    m_wait = 0.0f;               ///< seconds until the next shot can go
    float    m_cycle = 0.0f;              ///< the breath cycle's clock (s)
    float    m_age = 0.0f;                ///< seconds since the stage began

    /**
     * @brief Begins a stage.
     * @param[in] stage       0 prone, 1 standing
     * @param[in] mode        how the aim is made
     * @param[in] autoBreath  the breath is held for the player
     * @param[in] rounds      5, or 8 with the relay's spares
     * @param[in] rng         randomness (the first offset)
     */
    void begin( int stage, AimModeE mode, bool autoBreath, int rounds, Rng &rng );

    /**
     * @brief One step.
     * @param[in] dt      seconds
     * @param[in] in      what the player does
     * @param[in] pulse   the heart rate (bpm: the sway grows with it)
     * @param[in] ready   the rifle is at the cheek (nothing is aimed or fired before)
     * @param[in] rng     randomness
     * @return a shot went off in this step
     */
    bool step( float dt, const RangeInputS &in, float pulse, bool ready, Rng &rng );

    /** @return the number of the next target to hit (the lowest still up; 4 when none) */
    int next() const;

    /** @return targets down */
    int hits() const;

    /** @return the stage is over: all targets down, or all rounds fired */
    bool over() const { return hits() == 5 || m_shots >= m_rounds; }

    /** @return the shot waiting is a spare round (loaded by hand) */
    bool spare() const { return m_shots >= 5; }

    /** @return seconds until the breath's calm moment (positive: ahead; negative: just gone by) */
    float until() const;

    /** @return the hit radius (mm) */
    float radius() const { return m_stage == 0 ? 22.5f : 57.5f; }

    /** @return the sway's amplitude now relative to its worst (0 .. 1: the shot's quality) */
    float swell() const;

    /**
     * @param[in] i  a target
     * @return its middle on the plate (mm)
     */
    static Vector2 target( int i ) { return { static_cast<float>( i - 2 ) * 125.0f, 0.0f }; }

    /** @return the crosshair now (aim plus sway) */
    Vector2 cross() const { return { m_aim.x + m_sway.x, m_aim.y + m_sway.y }; }
};

}   // namespace coldgold
