/**
 * @file AlpineCheck.cpp
 * @brief The alpine checks that go beyond the computer's own runs: the venues of the downhill and giant slalom (number,
 *        resorts, drop, length), and the simulated coarse human on every course (Downhill::simulateHuman()).
 * @author Rene Weller
 */
#include "Downhill.h"

#include "Sport.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

namespace coldgold
{

namespace
{

/** @brief What a group of simulated human runs came to. */
struct HumanTotalS
{
    int   m_runs = 0;        ///< runs
    int   m_finished = 0;    ///< ... over the line
    int   m_crashed = 0;     ///< ... in the nets or fallen
    int   m_missed = 0;      ///< gates missed in all runs
    int   m_gates = 0;       ///< gates in all runs
    float m_ratio = 0.0f;    ///< the sum of time / the computer's time of the finished runs
    float m_worst = 0.0f;    ///< the slowest of them
    float m_best = 9.0f;     ///< the fastest
    int   m_taps = 0;        ///< taps taken
    int   m_good = 0;        ///< ... in the good window

    /** @return the mean of the ratios */
    float mean() const { return m_finished > 0 ? m_ratio / static_cast<float>( m_finished ) : 0.0f; }
};

}   // namespace

void checkAlpineDownhill( VerdictS &v )
{
    const std::vector<CourseS> &courses = downhillCourses();
    const int                   n = static_cast<int>( courses.size() );
    std::printf( "\nAlpine venues (downhill and giant slalom): %d courses\n", n );
    v.fail( n < 12, "downhill: fewer than 12 courses", static_cast<float>( n ) );
    std::set<std::string> names, keys;
    int                   resorts = 0;
    for ( int i = 0; i < n; ++i )
    {
        const CourseS &c = courses[i];
        const ResortS *r = alpineResort( c.m_resort );
        resorts += r ? 1 : 0;
        const bool unique = names.insert( c.m_name ).second && keys.insert( c.key() ).second;
        v.fail( !unique, std::string( c.m_name ) + ": the course's name or key is not unique", static_cast<float>( i ) );
        v.fail( c.m_resort && !r, std::string( c.m_name ) + ": the resort's key is unknown", static_cast<float>( i ) );
        v.fail( downhillPlaceResort( i ).empty(), std::string( c.m_name ) + ": no resort for the place chooser", static_cast<float>( i ) );
        const DownhillRunS dh = Downhill::simulate( i );
        const DownhillRunS gs = Downhill::simulate( i, nullptr, true );
        std::printf( "%-16s %-18s drop %4.0f m (%.0f m long)  GS %4.0f m, %4.0f m drop, %d gates, %4.1f s\n", c.m_name,
                     downhillPlaceResort( i ).c_str(), dh.m_drop, dh.m_length, gs.m_length, gs.m_drop, gs.m_gates, gs.m_time );
        v.fail( dh.m_drop < 400.0f, std::string( c.m_name ) + ": the downhill's vertical drop is small (m)", dh.m_drop );
        v.fail( gs.m_drop < 160.0f || gs.m_drop > 320.0f, std::string( c.m_name ) + ": the giant slalom's drop is out of range (m)", gs.m_drop );
        v.fail( gs.m_time < 62.0f || gs.m_time > 90.0f, std::string( c.m_name ) + ": the giant slalom's run is out of range (s)", gs.m_time );
    }
    std::printf( "  %d of the courses lie in a resort of the pool\n", resorts );
    v.fail( resorts < 6, "downhill: too few courses in resorts", static_cast<float>( resorts ) );

    // The coarse human on every course: three difficulties, a few seeds each.
    static const char *const names3[3] = { "beginner", "normal", "pro" };
    constexpr int            Seeds = 4;
    for ( int giant = 0; giant < 2; ++giant )
    {
        HumanTotalS total[3], idle[3];
        for ( int i = 0; i < n; ++i )
        {
            const float ref = Downhill::simulate( i, nullptr, giant != 0 ).m_time;
            for ( int d = 0; d < 3; ++d )
            {
                for ( int k = 0; k < Seeds + 1; ++k )
                {
                    DownhillHumanS h;
                    h.m_difficulty = d;
                    h.m_seed = static_cast<unsigned>( 11 + 7 * k + 101 * d + 13 * i );
                    h.m_idle = k == Seeds;
                    const DownhillRunS r = Downhill::simulateHuman( i, giant != 0, h );
                    HumanTotalS      &t = h.m_idle ? idle[d] : total[d];
                    ++t.m_runs;
                    t.m_crashed += r.m_crashed ? 1 : 0;
                    t.m_missed += r.m_missed;
                    t.m_gates += r.m_gates;
                    t.m_taps += r.m_taps;
                    t.m_good += r.m_tapsGood;
                    if ( r.m_finished )
                    {
                        ++t.m_finished;
                        const float q = r.m_time / std::max( ref, 1.0f );
                        t.m_ratio += q;
                        t.m_worst = std::max( t.m_worst, q );
                        t.m_best = std::min( t.m_best, q );
                    }
                }
            }
        }
        const char *what = giant ? "giant slalom" : "downhill";
        for ( int d = 0; d < 3; ++d )
        {
            const HumanTotalS &t = total[d], &z = idle[d];
            std::printf( "%-12s coarse human, %-8s: %3d of %3d down, %d fell, %.2f gates missed a run, mean %5.1f%% of the computer's time "
                         "(%.0f%% to %.0f%%)%s\n",
                         what, names3[d], t.m_finished, t.m_runs, t.m_crashed,
                         static_cast<float>( t.m_missed ) / static_cast<float>( std::max( t.m_runs, 1 ) ), t.mean() * 100.0f,
                         t.m_best * 100.0f, t.m_worst * 100.0f,
                         giant ? ( std::string( ", " ) + std::to_string( t.m_taps > 0 ? 100 * t.m_good / t.m_taps : 0 ) + "% of the taps good" ).c_str() : "" );
            std::printf( "%-12s doing nothing, %-8s: %3d of %3d down, %d fell, %.2f gates missed a run, mean %5.1f%% of the computer's time\n", what,
                         names3[d], z.m_finished, z.m_runs, z.m_crashed,
                         static_cast<float>( z.m_missed ) / static_cast<float>( std::max( z.m_runs, 1 ) ), z.mean() * 100.0f );
            const std::string tag = std::string( what ) + ": a coarse human on " + names3[d] + " ";
            if ( d < 2 )
            {
                v.fail( t.m_finished < t.m_runs, tag + "does not finish every run", static_cast<float>( t.m_runs - t.m_finished ) );
                v.fail( t.m_crashed > 0, tag + "falls", static_cast<float>( t.m_crashed ) );
                v.fail( static_cast<float>( t.m_missed ) > 0.6f * static_cast<float>( t.m_runs ), tag + "misses too many gates", static_cast<float>( t.m_missed ) );
                // Mid-field: the field's runs are 6 to 16 % slower than the computer's on beginner, 2 to 9 % on normal.
                const float lo = d == 0 ? 1.00f : 1.00f, hi = d == 0 ? 1.20f : 1.12f;
                v.fail( t.mean() < lo || t.mean() > hi, tag + "is not mid-field (mean share of the computer's time)", t.mean() );
            }
            else if ( giant )
                v.fail( t.m_finished * 10 < t.m_runs * 6, tag + "finishes too seldom", static_cast<float>( t.m_finished ) );
            // (The downhill's pro steers the stick itself, without the guide: no coarse human gets down it.)
            // Doing nothing never does well: it falls, misses gates, or is clearly slower than the human who plays.
            const bool worse = z.m_finished == 0 || z.m_crashed > 0 || z.m_missed > 0 || z.mean() > t.mean() + 0.04f;
            v.fail( d < 2 && !worse, tag + ": doing nothing does as well as playing", z.mean() );
        }
    }
}

}   // namespace coldgold
