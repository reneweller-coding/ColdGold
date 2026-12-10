/**
 * @file Autopilot.h
 * @brief A computer jumper of a given skill: it plays the same controls a player does (for the physics checks, the
 *        title screen's demo and later the field of a competition).
 * @author Rene Weller
 */
#pragma once

#include "Jumper.h"
#include "Rng.h"

namespace coldgold
{

/** @brief Plays a jump. */
class Autopilot
{
public:
    /**
     * @brief A new jumper.
     * @param[in] skill  0 (a beginner) .. 1 (the best)
     * @param[in] seed   random seed
     */
    Autopilot( float skill, unsigned seed );

    /**
     * @brief The controls for the next frame.
     * @param[in] jumper  the jump so far
     * @param[in] dt      seconds of the frame
     * @return what the jumper does
     */
    JumpInputS input( const Jumper &jumper, float dt );

private:
    float m_skill;                ///< 0..1
    Rng   m_rng;                  ///< randomness
    float m_takeoffPlan;          ///< when it will jump, relative to the edge (s)
    float m_landingPlan;          ///< how long before the snow it lands (s)
    bool  m_jumped = false;       ///< pressed for the take-off
    bool  m_landed = false;       ///< pressed for the landing
    float m_seenBalance = 0.0f;   ///< what it perceives (with a lag)
    float m_seenTilt = 0.0f;      ///< what it perceives (with a lag)
    float m_vDelay;               ///< how long after the take-off it opens the V (s)
    float m_seenRate = 0.0f;      ///< what it perceives (with a lag)
    float m_noise = 0.0f;         ///< its own unsteadiness
};

/**
 * @brief A whole jump by a computer jumper, without a window (the field of a competition, the physics check).
 * @param[in]     hill   the hill
 * @param[in]     diff   the difficulty (its physics)
 * @param[in,out] wind   the wind (moves on)
 * @param[in]     skill  the jumper's skill 0..1
 * @param[in]     seed   seed
 * @param[in]     gate   metres below the top gate where it starts
 * @return what happened
 */
JumpReportS simulateJump( const Hill &hill, const DifficultyS &diff, Wind &wind, float skill, unsigned seed,
                          float gate = 0.0f );

}   // namespace coldgold
