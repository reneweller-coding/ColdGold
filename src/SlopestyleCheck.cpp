/**
 * @file SlopestyleCheck.cpp
 * @brief The slopestyle checks without a window (--sim --check --suite slopestyle): the venues, a clean run on every line
 *        of every park (no fall, the flights on the landings, the harder line scoring more), the coarse human mid-field
 *        on beginner and normal, doing nothing clearly worse, the judges' falls and the competition's format.
 * @author Rene Weller
 */
#include "Slopestyle.h"

#include "Resort.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>

namespace coldgold
{

namespace
{

/**
 * @param[in] run  a run
 * @param[in] rng  the judges
 * @return its points
 */
float pointsOf( const SlopeRunS &run, Rng &rng )
{
    return judgeSlopeRun( run, rng ).m_points;
}

/**
 * @param[in] score       a human's points
 * @param[in] difficulty  the field's strength
 * @param[in] seed        the field
 * @return his place among a field of nineteen computer riders' best runs of the final (1 .. 20)
 */
int placeAmong( float score, int difficulty, unsigned seed )
{
    BoardEvent e;
    e.start( { { "Finale", "Final", 3, 1, 0 } }, 20, 1, false, difficulty, seed,
             []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir ) { return computerSlopeRun( a, round, attempt, rng, what, dir ); } );
    int place = 1;
    for ( size_t i = 0; i < e.field().size(); ++i )
        if ( e.field()[i].m_human < 0 && e.total( static_cast<int>( i ), 0 ) > score ) ++place;
    return place;
}

}   // namespace

void slopestyleCheck( VerdictS &v )
{
    std::printf( "\n=== Slopestyle ===\n" );
    const std::vector<SlopestyleVenueS> &venues = slopestyleVenues();
    std::set<std::string>                names;
    for ( const SlopestyleVenueS &s : venues )
    {
        v.fail( !names.insert( s.m_name ).second, std::string( "slopestyle: two parks share the name " ) + s.m_name, 0.0f );
        int jibs = 0, kickers = 0;
        for ( const SlopeFeatureS &f : s.m_feature ) ( f.m_kind == SlopeFeatureE::KICKER ? kickers : jibs ) += 1;
        v.fail( jibs != 3 || kickers != 3, std::string( "slopestyle: a park without three jibs and three kickers: " ) + s.m_name, static_cast<float>( jibs ) );
        v.fail( s.m_feature[3].m_kind != SlopeFeatureE::KICKER, std::string( "slopestyle: the kickers do not come after the jibs: " ) + s.m_name, 0.0f );
    }
    v.fail( venues.size() < 12, "slopestyle: fewer than twelve parks", static_cast<float>( venues.size() ) );

    // A clean rider (the computer's hands, tiny errors) on every line of every park: no fall, every feature ridden, the
    // harder line scoring more.
    Rng judges( 17u );
    for ( int i = 0; i < static_cast<int>( venues.size() ); ++i )
    {
        BoardHumanS clean;
        clean.m_err = 0.015f;
        clean.m_anticipate = true;
        float pts[SlopeLines] = {};
        int   falls = 0, skipped = 0;
        for ( int line = 0; line < SlopeLines; ++line )
        {
            const SlopeRunS r = Slopestyle::simulate( i, line, clean, 1, false, 3u + static_cast<unsigned>( line ) );
            pts[line] = pointsOf( r, judges );
            falls += r.m_falls;
            if ( r.m_falls > 0 || std::getenv( "SLOPETRACE" ) )
                for ( const SlopeFeatureRunS &f : r.m_feature )
                    std::printf( "    line %d: %-28s done %d skipped %d fall %d  D %.2f E %.2f A %.2f S %.2f\n", line, f.m_trick.c_str(), f.m_done, f.m_skipped, f.m_fall,
                                 f.m_difficulty, f.m_execution, f.m_amplitude, f.m_style );
            for ( const SlopeFeatureRunS &f : r.m_feature ) skipped += f.m_skipped || !f.m_done;
        }
        std::printf( "%-14s clean: safe %.1f  medium %.1f  full %.1f  (falls %d, features not ridden %d)\n", venues[static_cast<size_t>( i )].m_name, pts[0], pts[1],
                     pts[2], falls, skipped );
        const std::string tag = std::string( venues[static_cast<size_t>( i )].m_name ) + ": ";
        v.fail( falls > 0, tag + "a clean rider falls", static_cast<float>( falls ) );
        v.fail( skipped > 0, tag + "a clean rider misses a feature", static_cast<float>( skipped ) );
        v.fail( !( pts[0] < pts[1] && pts[1] < pts[2] ), tag + "the harder line does not score more", pts[2] - pts[0] );
        v.fail( pts[2] < 80.0f || pts[0] > 80.0f, tag + "the lines' scores are out of range", pts[2] );
    }

    // The coarse human: every ring a tenth of a second or so off (up to 0.13 s), on the medium line; on the beginner's level
    // with the helps. Mid-field on normal; doing nothing (the helps alone on beginner) clearly worse.
    for ( int d = 0; d < 2; ++d )
    {
        float sum = 0.0f, lazy = 0.0f, place = 0.0f;
        int   runs = 0, falls = 0;
        for ( unsigned seed = 1; seed <= 12; ++seed )
        {
            const int   venue = static_cast<int>( seed ) % static_cast<int>( venues.size() );
            BoardHumanS coarse;
            coarse.m_err = 0.13f;
            BoardHumanS idle;
            idle.m_idle = true;
            float best = 0.0f;
            for ( int k = 0; k < 3; ++k )   // the final's three runs: the best counts
            {
                const SlopeRunS r = Slopestyle::simulate( venue, d == 0 ? 0 : 1, coarse, d, d == 0, seed * 7u + static_cast<unsigned>( k ) );
                falls += r.m_falls;
                best = std::max( best, pointsOf( r, judges ) );
            }
            const SlopeRunS z = Slopestyle::simulate( venue, d == 0 ? 0 : 1, idle, d, d == 0, seed );
            sum += best;
            lazy += pointsOf( z, judges );
            place += static_cast<float>( placeAmong( best, d, 100u + seed ) );
            ++runs;
        }
        const float mean = sum / static_cast<float>( runs ), meanLazy = lazy / static_cast<float>( runs ), meanPlace = place / static_cast<float>( runs );
        std::printf( "coarse human, %s: best of three %.1f, place %.1f of 20, %d falls in %d runs | doing nothing %.1f\n", d == 0 ? "beginner" : "normal", mean,
                     meanPlace, falls, runs * 3, meanLazy );
        v.fail( meanPlace < 4.0f || meanPlace > 15.0f, std::string( "slopestyle: the coarse human is not mid-field on " ) + ( d == 0 ? "beginner" : "normal" ), meanPlace );
        v.fail( meanLazy > mean - 15.0f, "slopestyle: doing nothing is not clearly worse", meanLazy );
    }

    // The judges: a fall costs much, a skipped feature gives nothing.
    {
        SlopeRunS good;
        for ( SlopeFeatureRunS &f : good.m_feature )
        {
            f.m_done = true;
            f.m_difficulty = 0.6f;
            f.m_execution = 0.9f;
            f.m_style = 0.8f;
        }
        for ( int i = 3; i < 6; ++i ) good.m_feature[i].m_amplitude = 0.8f;
        SlopeRunS fell = good;
        fell.m_feature[4].m_fall = true;
        fell.m_falls = 1;
        SlopeRunS missed = good;
        missed.m_feature[1].m_skipped = true;
        const float g = pointsOf( good, judges ), f = pointsOf( fell, judges ), m = pointsOf( missed, judges );
        std::printf( "judges: clean %.1f, one fall %.1f, one jib missed %.1f\n", g, f, m );
        v.fail( f > g - 20.0f, "slopestyle: a fall costs too little", g - f );
        v.fail( m > g - 4.0f, "slopestyle: a missed feature costs too little", g - m );
    }
}

}   // namespace coldgold
