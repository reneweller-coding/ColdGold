/**
 * @file Scoring.cpp
 * @brief Points for a jump.
 * @author Rene Weller
 */
#include "Scoring.h"

namespace coldgold
{

namespace
{

/**
 * @brief Rounds to tenths.
 * @param[in] v  value
 * @return rounded
 */
float tenth( float v )
{
    return std::round( v * 10.0f ) / 10.0f;
}

}   // namespace

ScoreS scoreJump( const JumpReportS &r, const HillSpecS &spec, Rng &rng )
{
    ScoreS s;
    s.m_distancePoints = std::max( 0.0f, tenth( spec.m_kPoints + ( r.m_distance - spec.m_k ) * spec.m_meterValue ) );

    // The flight: how calm and clean the V was.
    float flight = 3.0f * r.m_postureMean + 1.2f * r.m_brokenTime + ( r.m_postureMax > 0.9f ? 0.5f : 0.0f );
    // A V opened late, or never, is a fault of the flight's form.
    flight += r.m_vOpenTime < 0.0f ? 2.0f : clampf( ( r.m_vOpenTime - 0.7f ) * 2.0f, 0.0f, 1.0f );
    flight = clampf( flight, 0.0f, 5.0f );
    // The landing: a telemark at the right moment costs nothing.
    float landing = 0.0f;
    switch ( r.m_landing )
    {
    case LandingE::TELEMARK:
        landing = ( r.m_landingLead < 0.28f || r.m_landingLead > 0.65f ) ? 0.5f : 0.0f;
        if ( r.m_impact > 4.0f ) landing += 0.5f;
        break;
    case LandingE::EARLY_TELEMARK: landing = 1.0f; break;
    case LandingE::TWO_FOOTED: landing = 2.0f + ( r.m_impact > 4.5f ? 0.5f : 0.0f ); break;
    case LandingE::UNCLEAN: landing = 3.5f + ( r.m_impact > 2.5f ? 0.5f : 0.0f ); break;
    case LandingE::FALL: landing = 7.5f; break;
    case LandingE::NONE: break;
    }
    s.m_flightDeduction = flight;
    s.m_landingDeduction = landing;

    for ( int j = 0; j < JudgeCount; ++j )
    {
        // Each judge sees it a little differently; the marks go in half points.
        const float view = rng.normal() * 0.35f;
        float       mark = 20.0f - flight - landing + view;
        mark = std::round( mark * 2.0f ) / 2.0f;
        if ( r.m_landing == LandingE::FALL ) mark = std::min( mark, 11.5f );
        s.m_judges[j] = clampf( mark, 1.0f, 20.0f );
    }
    s.m_struckHigh = 0;
    s.m_struckLow = 0;
    for ( int j = 1; j < JudgeCount; ++j )
    {
        if ( s.m_judges[j] > s.m_judges[s.m_struckHigh] ) s.m_struckHigh = j;
        if ( s.m_judges[j] < s.m_judges[s.m_struckLow] ) s.m_struckLow = j;
    }
    if ( s.m_struckHigh == s.m_struckLow ) s.m_struckLow = ( s.m_struckHigh + 1 ) % JudgeCount;
    s.m_stylePoints = 0.0f;
    for ( int j = 0; j < JudgeCount; ++j )
        if ( j != s.m_struckHigh && j != s.m_struckLow ) s.m_stylePoints += s.m_judges[j];

    // Headwind helped: points off; tailwind hurt: points on.
    const float w = r.m_wind;
    s.m_windPoints = tenth( w > 0.0f ? -w * spec.m_headFactor : -w * spec.m_tailFactor );
    s.m_total = std::max( 0.0f, tenth( s.m_distancePoints + s.m_stylePoints + s.m_windPoints ) );
    return s;
}

}   // namespace coldgold
