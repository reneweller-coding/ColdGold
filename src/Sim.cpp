/**
 * @file Sim.cpp
 * @brief The physics check.
 * @author Rene Weller
 */
#include "Sim.h"

#include "Autopilot.h"
#include "Hill.h"
#include "Jumper.h"
#include "Physics.h"
#include "Scoring.h"
#include "Wind.h"

#include <cstdio>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief A finished jump. */
struct OutcomeS
{
    JumpReportS m_report;   ///< what happened
};

/**
 * @brief Plays one jump to the end.
 * @param[in]     hill   the hill
 * @param[in]     diff   the difficulty
 * @param[in,out] wind   the wind (moves on)
 * @param[in]     skill  the computer jumper's skill
 * @param[in]     seed   seed
 * @return the jump
 */
OutcomeS jump( const Hill &hill, const DifficultyS &diff, Wind &wind, float skill, unsigned seed )
{
    return { simulateJump( hill, diff, wind, skill, seed ) };
}

/**
 * @brief A percentile of sorted values.
 * @param[in] v  values, sorted
 * @param[in] p  0..1
 * @return the value
 */
float percentile( const std::vector<float> &v, float p )
{
    if ( v.empty() ) return 0.0f;
    return v[std::min( v.size() - 1, static_cast<size_t>( p * ( v.size() - 1 ) + 0.5f ) )];
}

const char *landingName( LandingE l )
{
    switch ( l )
    {
    case LandingE::TELEMARK: return "telemark";
    case LandingE::EARLY_TELEMARK: return "early telemark";
    case LandingE::TWO_FOOTED: return "two-footed";
    case LandingE::UNCLEAN: return "unclean";
    case LandingE::FALL: return "FALL";
    default: return "-";
    }
}

}   // namespace

int runSimulation( bool check )
{
    int  failures = 0;
    auto fail = [&]( bool bad, const char *what, float value )
    {
        if ( !bad ) return;
        std::printf( "  !! %s: %.1f\n", what, value );
        ++failures;
    };
    for ( const HillSpecS &spec : hillSpecs() )
    {
        Hill hill;
        hill.build( spec );
        const Vector2 k = hill.pointAtDistance( spec.m_k );
        const Vector2 hs = hill.pointAtDistance( spec.m_hs );
        std::printf( "\n=== %s %s K%.0f HS%.0f ===\n", spec.m_name.c_str(), spec.m_kind.c_str(), spec.m_k, spec.m_hs );
        std::printf( "inrun speed %.1f km/h, reference %.1f m, highest over the slope %.1f m\n",
                     hill.referenceSpeed() * 3.6f, hill.referenceDistance(), hill.maxClearance() );
        std::printf( "K at x %.1f y %.1f (h/n %.2f), slope %.1f deg; HS at x %.1f y %.1f, slope %.1f deg\n", k.x, k.y,
                     -k.y / k.x, hill.angleAtDistance( spec.m_k ) * RadToDeg, hs.x, hs.y,
                     hill.angleAtDistance( spec.m_hs ) * RadToDeg );
        std::printf( "transition ends %.0f m, outrun ends %.0f m, profile %.0f m; slope at 10 m %.1f, 40 m %.1f deg\n",
                     hill.transitionEnd(), hill.outrunEnd(), hill.profileLength(),
                     hill.angleAtDistance( 10.0f ) * RadToDeg, hill.angleAtDistance( 40.0f ) * RadToDeg );
        const Vector2 gate = hill.inrunAt( 0.0f ).m_pos;
        std::printf( "gate at x %.1f y %.1f; outrun %.1f m below the edge\n", gate.x, gate.y,
                     -hill.pointAtDistance( hill.transitionEnd() ).y );

        // The best jumper in steady wind.
        const DifficultyS &normal = difficulty( 1 );
        std::printf( "best jumper, steady wind:\n" );
        float bestCalm = 0.0f;
        for ( float head : { -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f } )
        {
            Wind wind;
            wind.setSteady( head );
            const OutcomeS     o = jump( hill, normal, wind, 1.0f, 5u );
            const JumpReportS &r = o.m_report;
            std::printf( "  wind %+4.1f: %6.1f m  %-14s impact %.1f m/s  air %.2f s  %.0f km/h  posture %.2f\n", head,
                         r.m_distance, landingName( r.m_landing ), r.m_impact, r.m_flightTime, r.m_landingSpeed * 3.6f,
                         r.m_postureMean );
            if ( head == 0.0f ) bestCalm = r.m_distance;
            if ( head == 3.0f )
                fail( check && r.m_distance < spec.m_hs, "3 m/s headwind stays short of HS", r.m_distance );
        }
        fail( check && ( bestCalm < spec.m_k + 0.2f * ( spec.m_hs - spec.m_k ) || bestCalm > spec.m_hs + 3.0f ),
              "best calm jump out of range", bestCalm );

        // Every skill on every difficulty, in the hill's own changing wind.
        std::printf( "skill  difficulty   mean    p10    p90  falls  telemark  takeoff  points\n" );
        for ( int d = 0; d < DifficultyCount; ++d )
        {
            for ( float skill : { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f } )
            {
                std::vector<float> dist;
                int                falls = 0, telemarks = 0;
                float              quality = 0.0f, points = 0.0f;
                const int          n = 200;
                Rng                judges( 99 );
                for ( int i = 0; i < n; ++i )
                {
                    Wind wind;
                    wind.reset( spec, 1000u + i, difficulty( d ).m_windScale );
                    const OutcomeS o = jump( hill, difficulty( d ), wind, skill, 2000u + i * 17u + d );
                    dist.push_back( o.m_report.m_distance );
                    falls += o.m_report.m_landing == LandingE::FALL;
                    telemarks += o.m_report.m_landing == LandingE::TELEMARK;
                    quality += o.m_report.m_takeoffQuality;
                    points += scoreJump( o.m_report, spec, judges ).m_total;
                }
                std::sort( dist.begin(), dist.end() );
                float mean = 0.0f;
                for ( float v : dist ) mean += v;
                mean /= n;
                std::printf( "%5.1f  %-10s %6.1f %6.1f %6.1f  %4.1f%%  %6.1f%%   %5.2f  %6.1f\n", skill,
                             difficulty( d ).m_name, mean, percentile( dist, 0.1f ), percentile( dist, 0.9f ),
                             100.0f * falls / n, 100.0f * telemarks / n, quality / n, points / n );
                if ( d == 1 && skill == 1.0f )
                    fail( check && 100.0f * falls / n > 4.0f, "the best fall too often (%)", 100.0f * falls / n );
                if ( d == 0 && skill == 0.4f )
                    fail( check && mean < 0.6f * spec.m_k, "beginners on the easy level jump too short", mean );
            }
        }
    }
    std::printf( "\n%s\n", failures ? "CHECK FAILED" : "ok" );
    return failures ? 1 : 0;
}

}   // namespace coldgold
