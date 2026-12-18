/**
 * @file GameShared.h
 * @brief What the files of the game's flow (Game.cpp, GameTitle.cpp, GameJump.cpp, GameGames.cpp, GamePhoto.cpp,
 *        GameEffects.cpp, GameCeremony.cpp, GameDaily.cpp) share: timings, small helpers and the suit colours. It was the
 *        anonymous namespace of the one big Game.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Game.h"

namespace coldgold
{

/** @param[in] d  a discipline (DisciplineE) @return a race against the clock or a field: the television introduces the player */
bool racingDiscipline( int d );

/** @return the photo mode's button went down (F9, the pad's View button unless an action is bound to it) */
bool photoPressed( const SettingsS &s );


constexpr float GateWait = 1.6f;    ///< seconds of red before green
constexpr float GateTime = 10.0f;   ///< seconds to start after green
/// In the air the jump's clock runs slower by the option (off, light, strong): the flight lasts longer, its physics and
/// distances stay.
constexpr float FlightTimeScale[3] = { 1.0f, 0.8f, 0.65f };
constexpr int   DailyTries = 3;     ///< jumps of the day's challenge that count
constexpr int   DailyField = 30;    ///< computer jumpers it is measured against
constexpr float GateStep = 0.45f;   ///< metres between two gates along the inrun
constexpr float DrillEdgeLead = 3.0f;   ///< the take-off drill hands over this long before the edge (s)
constexpr float DrillAirLead = 2.5f;    ///< the landing drill hands over this long before the snow (s)

/**
 * @param[in] date  YYYYMMDD
 * @param[in] what  "points", "distance", "tries", "hill", "place"
 * @return the statistics' key of the day's challenge
 */
inline std::string dailyKey( int date, const char *what )
{
    return "daily:" + std::to_string( date ) + ":" + what;
}
constexpr int   MaxGates = 5;       ///< how far down the player may go
/// A gate's compensation, in metres the best jumper loses by it; a little more than fair, so going down pays for a
/// jumper who still reaches 95 % of the hill size (the coaches' rule).
constexpr float GateBonus = 1.2f;

/**
 * @brief The jumper's posture as one number for a ghost: the stages in their order (sit, tuck, extension, flight,
 *        telemark, standing, fall), blended between neighbours.
 * @param[in] p  the posture
 * @return 0..6
 */
inline float poseStage( const PoseS &p )
{
    const float w[7] = { p.m_sit, p.m_tuck, p.m_extend, p.m_flight, p.m_telemark, p.m_stand, p.m_fall };
    float       sum = 0.0f, at = 0.0f;
    for ( int i = 0; i < 7; ++i )
    {
        sum += w[i];
        at += w[i] * static_cast<float>( i );
    }
    return sum > 1e-3f ? at / sum : 5.0f;
}

/**
 * @brief The posture back from poseStage().
 * @param[in] stage   0..6
 * @param[in] spread  the V's opening
 * @return the posture
 */
inline PoseS stagePose( float stage, float spread )
{
    PoseS  p;
    float *w[7] = { &p.m_sit, &p.m_tuck, &p.m_extend, &p.m_flight, &p.m_telemark, &p.m_stand, &p.m_fall };
    stage = clampf( stage, 0.0f, 6.0f );
    const int   i = std::min( 5, static_cast<int>( stage ) );
    const float f = stage - static_cast<float>( i );
    *w[i] = 1.0f - f;
    *w[i + 1] = f;
    p.m_vSpread = spread;
    return p;
}

/** @return half the size of the box the flakes fall in round the camera (smaller and denser in a storm) */
inline float flakeBox()
{
    return Vector3Length( stormDrift() ) > 1.0f ? 14.0f : 32.0f;
}

/** @brief Suit colours to choose from (a new one for each body). */
inline const OutfitS Outfits[] = {
    { { 30, 90, 200, 255 },
      { 240, 240, 245, 255 },
      { 20, 40, 110, 255 },
      { 235, 235, 240, 255 },
      { 250, 200, 30, 255 },
      false },
    { { 200, 30, 40, 255 },
      { 245, 245, 245, 255 },
      { 40, 40, 46, 255 },
      { 200, 30, 40, 255 },
      { 240, 240, 240, 255 },
      false },
};


}   // namespace coldgold
