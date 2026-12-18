/**
 * @file BobCheck.cpp
 * @brief The sled sports' checks that go beyond the computer's own runs (Sim.cpp has those): the tracks (number, resorts,
 *        length, the shape of the channel), and the simulated coarse human on every track in the bob, the skeleton and
 *        the luge: Bob::simulateHuman().
 * @author Rene Weller
 */
#include "Bob.h"

#include "AlpineVenue.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

constexpr float SimStep = 1.0f / 240.0f;   ///< the ride's physics step (Bob.cpp's Step)

/** @brief What a group of simulated human runs came to. */
struct HumanTotalS
{
    int   m_runs = 0;        ///< runs
    int   m_finished = 0;    ///< ... over the line
    int   m_crashed = 0;     ///< ... tipped over
    float m_ratio = 0.0f;    ///< the sum of time / the computer's time of the finished runs
    float m_worst = 0.0f;    ///< the slowest of them
    float m_best = 9.0f;     ///< the fastest
    int   m_taps = 0;        ///< taps taken on the curves' cues
    int   m_good = 0;        ///< ... in the good window
    int   m_cues = 0;        ///< cues there were
    int   m_walls = 0;       ///< wall touches

    /** @return the mean of the ratios */
    float mean() const { return m_finished > 0 ? m_ratio / static_cast<float>( m_finished ) : 0.0f; }
};

}   // namespace

BobRunS Bob::simulateHuman( int track, bool skeleton, bool luge, const BobHumanS &h )
{
    Bob b( track, skeleton, luge );
    b.setFormat( h.m_format );
    b.m_difficulty = std::clamp( h.m_difficulty, 0, 2 );
    b.m_assist = h.m_assist;
    Rng      rng( h.m_seed * 2654435761u + 17u );
    BobRunS  r;
    r.m_length = b.m_finish;
    r.m_cues = static_cast<int>( b.m_cues.size() );
    // The start: the first press is the first heave; then a press a beat after the last, each with his error (a positive
    // error is early); now and then he forgets one and taps a third of a second late.
    b.m_run = RunE::PUSH;
    b.m_v = 2.0f;
    const float dt = 1.0f / 60.0f;
    float       err = rng.range( -h.m_error, h.m_error );
    for ( float t = 0.0f; b.m_run == RunE::PUSH && t < 40.0f; t += dt )
    {
        const bool press = !h.m_idle && b.m_sincePush >= b.pushBeat() - err;
        b.push( press, dt );
        if ( press )
        {
            err = rng.uniform() < h.m_miss ? -0.35f : rng.range( -h.m_error, h.m_error );
        }
    }
    r.m_start = b.m_startTime;
    int   armed = -1;
    float cueErr = 0.0f;
    bool  cueMiss = false;
    // The stick: he sees the rocking a moment late and answers it roughly in proportion, ignoring the small swings.
    b.m_stick = h.m_stick;
    std::vector<float> seen( static_cast<size_t>( std::max( 1, static_cast<int>( h.m_react / SimStep ) ) ), 0.0f );
    size_t             seenAt = 0;
    while ( b.m_run == RunE::RIDE && b.m_time < 300.0f )
    {
        if ( h.m_stick )
        {
            const float late = seen[seenAt];
            seen[seenAt] = b.m_phiRate;
            seenAt = ( seenAt + 1 ) % seen.size();
            const float steer = h.m_idle || std::fabs( late ) < 0.15f ? 0.0f : clampf( -0.7f * late, -1.0f, 1.0f );
            b.m_selfSteer = b.m_assist ? 0.5f : 0.0f;
            b.step( steer );
            b.m_time += SimStep;
            r.m_topSpeed = std::max( r.m_topSpeed, b.m_v );
            r.m_maxG = std::max( r.m_maxG, b.m_g );
            if ( b.m_s >= b.m_finish ) break;
            continue;
        }
        // He taps when the ring shows the moment, with his error; a forgotten tap he never makes.
        bool tap = false;
        if ( !h.m_idle && b.m_cueNext < static_cast<int>( b.m_cues.size() ) )
        {
            if ( armed != b.m_cueNext )
            {
                armed = b.m_cueNext;
                cueErr = rng.range( -h.m_error, h.m_error );
                cueMiss = rng.uniform() < h.m_miss;
            }
            tap = !cueMiss && b.m_cueUntil <= cueErr;
        }
        b.rideCues( tap, SimStep );
        b.step( 0.0f );
        b.m_time += SimStep;
        r.m_topSpeed = std::max( r.m_topSpeed, b.m_v );
        r.m_maxG = std::max( r.m_maxG, b.m_g );
        if ( b.m_s >= b.m_finish ) break;
    }
    r.m_finished = b.m_run == RunE::RIDE && b.m_s >= b.m_finish;
    r.m_crashed = b.m_run == RunE::CRASHED;
    r.m_crashAt = r.m_crashed ? b.m_s : 0.0f;
    r.m_time = b.m_time;
    r.m_taps = b.m_tapCount;
    r.m_tapsGood = b.m_tapGood;
    r.m_scrape = static_cast<float>( b.m_wallHits );
    return r;
}

void checkBobSleds( VerdictS &v )
{
    const std::vector<BobTrackS> &tracks = bobTracks();
    const int                     n = static_cast<int>( tracks.size() );
    std::printf( "\nSled venues (bob, skeleton, luge): %d tracks\n", n );
    v.fail( n < 12, "bob: fewer than 12 tracks", static_cast<float>( n ) );
    std::set<std::string> names, keys, resorts;
    for ( int i = 0; i < n; ++i )
    {
        const BobTrackS &t = tracks[i];
        const ResortS   *r = alpineResort( t.m_resort );
        const bool       unique = names.insert( t.m_name ).second && keys.insert( t.key() ).second;
        v.fail( !unique, std::string( t.m_name ) + ": the track's name or key is not unique", static_cast<float>( i ) );
        v.fail( !r, std::string( t.m_name ) + ": no resort of the pool", static_cast<float>( i ) );
        v.fail( bobPlaceResort( i ).empty(), std::string( t.m_name ) + ": no resort for the place chooser", static_cast<float>( i ) );
        if ( r ) v.fail( !resorts.insert( r->m_key ).second, std::string( t.m_name ) + ": the resort is another track's", static_cast<float>( i ) );
        std::printf( "%-17s %-22s light %d  wall %.2f\n", t.m_name, bobPlaceResort( i ).c_str(), t.m_light, t.m_wall );
    }
    // The formats on every track: the monobob slower than the two-man bob, the doubles near the singles, both down.
    for ( int i = 0; i < n; ++i )
    {
        const BobRunS two = Bob::simulate( i, nullptr, false, false ), mono = Bob::simulate( i, nullptr, false, false, true );
        const BobRunS one = Bob::simulate( i, nullptr, false, true ), dbl = Bob::simulate( i, nullptr, false, true, true );
        std::printf( "%-17s monobob %.2f s (bob %.2f, start %.2f against %.2f)  doubles %.2f s (luge %.2f)\n", tracks[i].m_name, mono.m_time, two.m_time,
                     mono.m_start, two.m_start, dbl.m_time, one.m_time );
        const std::string tag = std::string( tracks[i].m_name ) + ": ";
        v.fail( !mono.m_finished || !dbl.m_finished, tag + "a format's computer run does not finish", mono.m_time );
        v.fail( mono.m_time < two.m_time + 0.3f || mono.m_time > two.m_time * 1.08f, tag + "the monobob is not a little slower than the bob", mono.m_time - two.m_time );
        v.fail( std::fabs( dbl.m_time / std::max( one.m_time, 1.0f ) - 1.0f ) > 0.05f, tag + "the doubles are not near the singles' time", dbl.m_time - one.m_time );
    }
    // The sports' coarse human on every track (and on the formats: the monobob, the doubles luge).
    static const char *const names3[3] = { "beginner", "normal", "pro" };
    constexpr int            Seeds = 4;
    for ( int mode = 0; mode < 10; ++mode )
    {
        // The stick (the default control) and the curves' taps (the option), each in the three sports and the two formats.
        const int   kind = mode % 5;
        const bool  stick = mode < 5;
        const bool  skeleton = kind == 1, luge = kind == 2 || kind == 4, format = kind >= 3;
        const std::string what = std::string( kind == 0 ? "bob" : kind == 1 ? "skeleton" : kind == 2 ? "luge" : kind == 3 ? "monobob" : "doubles" ) +
                                 ( stick ? " (stick)" : " (taps)" );
        HumanTotalS total[3], idle[3];
        for ( int i = 0; i < n; ++i )
        {
            const float ref = Bob::simulate( i, nullptr, skeleton, luge, format ).m_time;
            for ( int d = 0; d < 3; ++d )
                for ( int k = 0; k < Seeds + 1; ++k )
                {
                    BobHumanS h;
                    h.m_difficulty = d;
                    h.m_seed = static_cast<unsigned>( 11 + 7 * k + 101 * d + 13 * i );
                    h.m_idle = k == Seeds;
                    h.m_assist = d == 0;   // "Hilfen" on the beginner's difficulty (the option's default)
                    h.m_stick = stick;
                    h.m_format = format;
                    const BobRunS r = Bob::simulateHuman( i, skeleton, luge, h );
                    HumanTotalS  &t = h.m_idle ? idle[d] : total[d];
                    ++t.m_runs;
                    t.m_crashed += r.m_crashed ? 1 : 0;
                    t.m_taps += r.m_taps;
                    t.m_good += r.m_tapsGood;
                    t.m_cues += r.m_cues;
                    t.m_walls += static_cast<int>( r.m_scrape );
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
        for ( int d = 0; d < 3; ++d )
        {
            const HumanTotalS &t = total[d], &z = idle[d];
            std::printf( "%-17s coarse human, %-8s: %3d of %3d down, %d tipped, mean %5.1f%% of the computer's time (%.0f%% to %.0f%%), "
                         "%d%% of the taps good, %.1f wall touches a run\n",
                         what.c_str(), names3[d], t.m_finished, t.m_runs, t.m_crashed, t.mean() * 100.0f, t.m_best * 100.0f, t.m_worst * 100.0f,
                         t.m_cues > 0 ? 100 * t.m_good / t.m_cues : 0,
                         static_cast<float>( t.m_walls ) / static_cast<float>( std::max( t.m_runs, 1 ) ) );
            std::printf( "%-17s doing nothing, %-8s: %3d of %3d down, %d tipped, mean %5.1f%% of the computer's time\n", what.c_str(), names3[d],
                         z.m_finished, z.m_runs, z.m_crashed, z.mean() * 100.0f );
            const std::string tag = what + ": a coarse human on " + names3[d] + " ";
            if ( d < 2 )
            {
                v.fail( t.m_finished < t.m_runs, tag + "does not finish every run", static_cast<float>( t.m_runs - t.m_finished ) );
                v.fail( t.m_crashed > 0, tag + "tips over", static_cast<float>( t.m_crashed ) );
                // Mid-field: the field's runs are 6 to 16 % slower than the computer's on beginner, 1.8 to 9 % on normal.
                const float lo = d == 0 ? 1.00f : 1.01f, hi = d == 0 ? 1.18f : 1.10f;
                v.fail( t.mean() < lo || t.mean() > hi, tag + "is not mid-field (mean share of the computer's time)", t.mean() );
                // Doing nothing does clearly worse: it tips, or is clearly slower than the human who plays.
                const bool worse = z.m_finished == 0 || z.m_crashed > 0 || z.mean() > t.mean() + 0.03f;
                v.fail( !worse, tag + ": doing nothing does as well as playing", z.mean() );
            }
        }
    }
}

}   // namespace coldgold
