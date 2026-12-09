/**
 * @file Wind.h
 * @brief The wind on the hill: a mean for the round, a slow drift, gusts, and how it changes along the hill.
 *
 * The head component (against the jump) is what the flight feels: a headwind lifts, a tailwind presses down. The
 * side component only shows (the flags, the snow).
 *
 * @author Rene Weller
 */
#pragma once

#include "Hill.h"
#include "Rng.h"

namespace coldgold
{

/** @brief The wind of a hill. */
class Wind
{
public:
    /**
     * @brief New conditions for a round.
     * @param[in] spec   the hill (its typical wind)
     * @param[in] seed   random seed
     * @param[in] scale  how lively the wind is (the difficulty's; 0 calm)
     */
    void reset( const HillSpecS &spec, unsigned seed, float scale );

    /**
     * @brief Sets calm, steady conditions with a fixed head component (for the physics checks).
     * @param[in] head  m/s
     */
    void setSteady( float head );

    /**
     * @brief Moves the wind on; between jumps it drifts, so waiting at the gate may pay.
     * @param[in] dt  seconds
     */
    void update( float dt );

    /**
     * @brief The head component at a place.
     * @param[in] x  horizontal position on the hill (m)
     * @return m/s (positive: headwind)
     */
    float headAt( float x ) const;

    /**
     * @brief The side component (only for the looks).
     * @return m/s (positive: from the left)
     */
    float side() const { return m_side; }

    /**
     * @brief The gust part of the head component now (what pushes the jumper's posture).
     * @return m/s
     */
    float gust() const { return m_gust; }

    /**
     * @brief The head component the board shows: the wind over the landing area, averaged a little.
     * @return m/s
     */
    float shown() const { return m_shown; }

private:
    Rng   m_rng{ 1 };           ///< randomness
    float m_mean = 0.0f;        ///< the round's mean (m/s)
    float m_drift = 0.0f;       ///< slow change (m/s)
    float m_gust = 0.0f;        ///< quick change (m/s)
    float m_side = 0.0f;        ///< side component (m/s)
    float m_shown = 0.0f;       ///< displayed value (m/s)
    float m_spread = 0.0f;      ///< drift strength
    float m_gustiness = 0.0f;   ///< gust strength
    float m_phase = 0.0f;       ///< spatial pattern phase
    float m_time = 0.0f;        ///< seconds
};

}   // namespace coldgold
