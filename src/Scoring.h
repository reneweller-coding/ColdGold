/**
 * @file Scoring.h
 * @brief Points for a jump as in a competition: distance points, five style judges (the highest and the lowest
 *        struck), wind compensation.
 * @author Rene Weller
 */
#pragma once

#include "Hill.h"
#include "Jumper.h"
#include "Rng.h"

namespace coldgold
{

constexpr int JudgeCount = 5;   ///< style judges

/** @brief The points of a jump. */
struct ScoreS
{
    float m_distancePoints = 0.0f;     ///< from the distance
    float m_judges[JudgeCount] = {};   ///< each judge's mark (0..20)
    int   m_struckHigh = 0;            ///< the highest mark (not counted)
    int   m_struckLow = 0;             ///< the lowest mark (not counted)
    float m_stylePoints = 0.0f;        ///< the three middle marks
    float m_windPoints = 0.0f;         ///< wind compensation
    int   m_gates = 0;                 ///< gates the player went down by his own choice
    float m_gatePoints = 0.0f;         ///< their compensation (only from 95 % of the hill size on)
    float m_total = 0.0f;              ///< all together
    float m_flightDeduction = 0.0f;    ///< what the flight cost (per judge, before their own view)
    float m_landingDeduction = 0.0f;   ///< what the landing cost
};

/**
 * @brief Scores a jump.
 * @param[in]     report  the jump
 * @param[in]     spec    the hill
 * @param[in,out] rng     the judges' own views
 * @return the points
 */
ScoreS scoreJump( const JumpReportS &report, const HillSpecS &spec, Rng &rng );

}   // namespace coldgold
