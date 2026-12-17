/**
 * @file FreestyleCheck.cpp
 * @brief The freestyle checks with a simulated coarse human (--sim --check --suite freestyle): every aerials hill and
 *        every moguls course played by a human who only taps where the rings are, a tenth of a second off either way;
 *        the beginner's helps; a player who does nothing; and where such a player ends in a field of computer athletes.
 * @author Rene Weller
 */
#include "Aerials.h"
#include "Freestyle.h"
#include "Moguls.h"

#include <cstdio>
#include <set>

namespace coldgold
{

namespace
{

/**
 * @param[in] e    a finished qualification
 * @param[in] top  the field's size
 * @return the human's place in the first round (1 best), or top when not found
 */
int placeOfHuman( const FreestyleEvent &e, int top )
{
    const std::vector<int> st = e.standings( 0 );
    const int              me = e.athleteOf( 0 );
    for ( size_t i = 0; i < st.size(); ++i )
        if ( st[i] == me ) return static_cast<int>( i ) + 1;
    return top;
}

}   // namespace

void checkAerialsHuman( VerdictS &v )
{
    std::printf( "\nAerials: venues and a coarse human (taps up to 0.12 s off, only at the rings)\n" );
    const auto &sites = aerialSites();
    const auto &tricks = aerialTricks();
    std::set<std::string> names;
    for ( int i = 0; i < aerialPlaces(); ++i )
    {
        const AerialSiteS &s = sites[static_cast<size_t>( i )];
        v.fail( resortIndex( s.m_resort ) < 0, std::string( "aerials: a venue's resort is not in the pool: " ) + s.m_name, static_cast<float>( i ) );
        v.fail( !names.insert( s.m_name ).second, std::string( "aerials: two venues with the name " ) + s.m_name, static_cast<float>( i ) );
        for ( int f = 1; f <= 3; ++f )
        {
            const float start = Aerials::startOf( i, f );
            v.fail( start > -26.0f, std::string( "aerials: the start for " ) + std::to_string( f ) + " flips is too near the kicker on " + s.m_name, start );
        }
    }
    for ( int i = 0; i < aerialPlaces(); ++i )
    {
        const AerialJumpS j = Aerials::simulateAt( i, tricks[8], 1.0f, 5u );
        std::printf( "  computer on %-15s flew %s (called bLFF), landing %+.1f, air %.2f s\n", sites[static_cast<size_t>( i )].m_name, trickCode( j.m_done ).c_str(), j.m_landError, j.m_airTime );
        v.fail( trickCode( j.m_done ) != "bLFF" || std::fabs( j.m_landError ) > 12.0f, std::string( "aerials: the computer does not fly the lay-full-full on " ) + sites[static_cast<size_t>( i )].m_name, j.m_landError );
    }
    v.fail( aerialPlaces() < 12, "aerials: fewer than 12 venues", static_cast<float>( aerialPlaces() ) );
    v.fail( std::string( sites[0].m_name ) != "Lichterberg" || std::string( sites[1].m_name ) != "Sonnwendhang" || std::string( sites[2].m_name ) != "Kristallkogel",
            "aerials: the first three venues were renamed or reordered", 0.0f );

    // Landings by mode: the beginner (both helps, one tap a jump) and the normal player (all three decisions his own).
    struct ModeS
    {
        const char *m_name;
        int         m_diff;
        bool        m_assist;
        int         m_picks[4];
        float       m_minLand;
    };
    const ModeS modes[2] = { { "beginner", 0, true, { 0, 1, 3, 4 }, 0.90f }, { "normal", 1, false, { 0, 1, 3, 4 }, 0.70f } };
    for ( const ModeS &m : modes )
    {
        int    jumps = 0, landed = 0, falls = 0, hands = 0;
        double sumPoints = 0.0;
        for ( int i = 0; i < aerialPlaces(); ++i )
        {
            int siteJumps = 0, siteLanded = 0;
            for ( int p : m.m_picks )
                for ( int rep = 0; rep < 3; ++rep )
                {
                    Rng           rng( 11u + static_cast<unsigned>( i * 31 + p * 7 + rep ) );
                    AerialHumanS  h;
                    h.m_popErr = 0.12f * ( 2.0f * rng.uniform() - 1.0f );
                    h.m_openErr = 0.12f * ( 2.0f * rng.uniform() - 1.0f );
                    h.m_assistTwist = h.m_assistLand = m.m_assist;
                    const AerialJumpS j = Aerials::simulateHuman( i, tricks[static_cast<size_t>( p )], h, m.m_diff, 100u + static_cast<unsigned>( i * 13 + p * 5 + rep ) );
                    ++siteJumps;
                    const bool ok = j.m_landed && !j.m_fall;
                    siteLanded += ok;
                    falls += j.m_fall;
                    hands += j.m_hand;
                    if ( ok )
                    {
                        Rng                judge( 3u + static_cast<unsigned>( i ) );
                        const KickerS      k = kickerAt( std::max( j.m_done.m_flips, 1 ), sites[static_cast<size_t>( i )] );
                        const AerialScoreS sc = judgeAerial( j, j.m_done.m_flips > 0 ? trickDD( j.m_done ) : 1.0f, judge, &k );
                        sumPoints += sc.m_sum;
                    }
                }
            jumps += siteJumps;
            landed += siteLanded;
            std::printf( "  %-9s %-15s landed %2d of %2d\n", m.m_name, sites[static_cast<size_t>( i )].m_name, siteLanded, siteJumps );
            v.fail( siteLanded * 2 < siteJumps, std::string( "aerials: a coarse human lands fewer than half his jumps on " ) + sites[static_cast<size_t>( i )].m_name + " (" + m.m_name + ")",
                    static_cast<float>( siteLanded ) );
        }
        const float rate = static_cast<float>( landed ) / static_cast<float>( jumps );
        std::printf( "  %s: landed %d of %d (%.0f %%), %d falls, %d hands down, the judges' sum %.1f of 30\n", m.m_name, landed, jumps, 100.0f * rate, falls, hands,
                     landed > 0 ? sumPoints / landed : 0.0 );
        v.fail( rate < m.m_minLand, std::string( "aerials: a coarse human lands too few jumps (" ) + m.m_name + ")", rate );
        v.fail( landed > 0 && sumPoints / landed < 20.0, std::string( "aerials: a coarse human's marks are too low (" ) + m.m_name + ")", static_cast<float>( sumPoints / std::max( landed, 1 ) ) );
    }

    // Doing nothing: no tap, no hold. He leaves the lip without a take-off and never opens up: a fall or a very poor jump.
    {
        int    jumps = 0, landed = 0;
        double points = 0.0;
        for ( int i = 0; i < aerialPlaces(); ++i )
            for ( int p : { 1, 4 } )
            {
                AerialHumanS h;
                h.m_plays = false;
                const AerialJumpS j = Aerials::simulateHuman( i, tricks[static_cast<size_t>( p )], h, 1, 500u + static_cast<unsigned>( i ) );
                Rng                judge( 3u + static_cast<unsigned>( i ) );
                const KickerS      k = kickerAt( std::max( j.m_done.m_flips, 1 ), sites[static_cast<size_t>( i )] );
                const AerialScoreS sc = judgeAerial( j, j.m_done.m_flips > 0 ? trickDD( j.m_done ) : 1.0f, judge, &k );
                ++jumps;
                landed += j.m_landed && !j.m_fall;
                points += sc.m_points;
            }
        std::printf( "  doing nothing: landed %d of %d, mean points %.1f\n", landed, jumps, points / jumps );
        v.fail( landed * 4 > jumps, "aerials: doing nothing lands a jump too often", static_cast<float>( landed ) );
        v.fail( points / jumps > 40.0, "aerials: doing nothing scores too much", static_cast<float>( points / jumps ) );
    }

    // The place in a field of twenty (the qualification: two jumps, the better counts) on normal: a coarse human with a
    // fair trick ends in the middle; one who does nothing ends near the foot.
    {
        double placeHuman = 0.0, placeIdle = 0.0;
        int    runs = 0;
        for ( int i = 0; i < aerialPlaces(); ++i )
            for ( int mode = 0; mode < 2; ++mode )
            {
                FreestyleEvent                  e;
                const std::vector<FsRoundS>     rounds = { { "Qualifikation", "Qualification", 2, 0 }, { "Finale 1", "Final 1", 1, 12 }, { "Finale 2", "Final 2", 1, 6 } };
                e.start( rounds, 20, 1, false, 1, 900u + static_cast<unsigned>( i ),
                         []( const FsAthleteS &a, int round, Rng &rng, std::string &what ) { return aerialComputerPoints( a, round, rng, what, false ); } );
                for ( int attempt = 0; attempt < 2; ++attempt )
                {
                    Rng          rng( 21u + static_cast<unsigned>( i * 5 + attempt ) );
                    AerialHumanS h;
                    h.m_plays = mode == 0;
                    h.m_popErr = 0.12f * ( 2.0f * rng.uniform() - 1.0f );
                    h.m_openErr = 0.12f * ( 2.0f * rng.uniform() - 1.0f );
                    const AerialJumpS j = Aerials::simulateHuman( i, tricks[7], h, 1, 700u + static_cast<unsigned>( i * 3 + attempt ) );
                    const KickerS      k = kickerAt( std::max( j.m_done.m_flips, 1 ), sites[static_cast<size_t>( i )] );
                    const AerialScoreS sc = judgeAerial( j, j.m_done.m_flips > 0 ? trickDD( j.m_done ) : 1.0f, rng, &k );
                    e.humanScored( sc.m_points, trickCode( j.m_done ) );
                }
                ( mode == 0 ? placeHuman : placeIdle ) += placeOfHuman( e, 20 );
            }
        runs = aerialPlaces();
        std::printf( "  qualification of 20 on normal with the lay-tuck-full: the coarse human's mean place %.1f, doing nothing %.1f\n", placeHuman / runs, placeIdle / runs );
        v.fail( placeHuman / runs < 4.0 || placeHuman / runs > 15.5, "aerials: a coarse human does not end in mid-field", static_cast<float>( placeHuman / runs ) );
        v.fail( placeIdle / runs < placeHuman / runs + 4.0, "aerials: doing nothing is not clearly worse than a coarse human", static_cast<float>( placeIdle / runs ) );
    }
}

void checkMogulsHuman( VerdictS &v )
{
    std::printf( "\nMoguls: courses and a coarse human (a ring per pair of bumps, taps up to 0.12 s off)\n" );
    std::set<std::string> names;
    for ( int i = 0; i < mogulPlaces(); ++i )
    {
        const MogulCourseS &c = mogulCourses()[static_cast<size_t>( i )];
        v.fail( resortIndex( c.m_resort ) < 0, std::string( "moguls: a course's resort is not in the pool: " ) + c.m_name, static_cast<float>( i ) );
        v.fail( !names.insert( c.m_name ).second, std::string( "moguls: two courses with the name " ) + c.m_name, static_cast<float>( i ) );
        v.fail( c.m_spacing < 2.9f || c.m_spacing > 4.3f, std::string( "moguls: a course's bump spacing is out of range: " ) + c.m_name, c.m_spacing );
    }
    v.fail( mogulPlaces() < 12, "moguls: fewer than 12 courses", static_cast<float>( mogulPlaces() ) );
    v.fail( std::string( mogulCourses()[0].m_name ) != "Buckelwand" || std::string( mogulCourses()[1].m_name ) != "Mondbuckel" ||
                std::string( mogulCourses()[2].m_name ) != "Gamskar",
            "moguls: the first three courses were renamed or reordered", 0.0f );

    struct ModeS
    {
        const char *m_name;
        int         m_diff;
        bool        m_assist;
        int         m_plan;
        float       m_minLand;
    };
    const ModeS modes[2] = { { "beginner", 0, true, 1, 0.90f }, { "normal", 1, false, 1, 0.75f } };
    for ( const ModeS &m : modes )
    {
        int    airs = 0, stood = 0, finished = 0, falls = 0, stumbles = 0;
        double rhythm = 0.0, total = 0.0;
        for ( int i = 0; i < mogulPlaces(); ++i )
        {
            const MogulCourseS &c = mogulCourses()[static_cast<size_t>( i )];
            const float         pace = c.m_length * MogulPacePerMetre + 1.5f;
            MogulHumanS         h;
            h.m_err = 0.12f;
            h.m_assistAbsorb = h.m_assistLand = m.m_assist;
            h.m_plan = m.m_plan;
            const MogulRunS   r = Moguls::simulateHuman( i, h, m.m_diff, 40u + static_cast<unsigned>( i ) );
            Rng               rng( 3u + static_cast<unsigned>( i ) );
            const MogulScoreS sc = judgeMoguls( r, pace, rng );
            for ( int k = 0; k < 2; ++k )
            {
                ++airs;
                stood += !r.m_airFall[k] && r.m_airTime[k] > 0.0f;
            }
            finished += r.m_finished;
            falls += r.m_falls;
            stumbles += r.m_stumbles;
            rhythm += r.m_rhythm;
            total += sc.m_total;
            std::printf( "  %-9s %-17s %s in %.1f s, rhythm %.2f, %d errors, jumps %s / %s (miss %.0f / %.0f deg), total %.1f\n", m.m_name, c.m_name,
                         r.m_finished ? "finished" : "NOT finished", r.m_time, r.m_rhythm, r.m_stumbles, mogulTrickName( r.m_trick[0] ), mogulTrickName( r.m_trick[1] ),
                         r.m_landError[0], r.m_landError[1], sc.m_total );
            v.fail( !r.m_finished, std::string( "moguls: a coarse human did not finish " ) + c.m_name + " (" + m.m_name + ")", r.m_time );
        }
        const float rate = static_cast<float>( stood ) / static_cast<float>( airs );
        std::printf( "  %s: finished %d of %d, jumps stood %d of %d (%.0f %%), %d falls, %d errors, mean rhythm %.2f, mean total %.1f\n", m.m_name, finished, mogulPlaces(),
                     stood, airs, 100.0f * rate, falls, stumbles, rhythm / mogulPlaces(), total / mogulPlaces() );
        v.fail( rate < m.m_minLand, std::string( "moguls: a coarse human stands too few jumps (" ) + m.m_name + ")", rate );
    }

    // Doing nothing, and the place in a field of 24 on normal.
    {
        double placeHuman = 0.0, placeIdle = 0.0, totalHuman = 0.0, totalIdle = 0.0;
        for ( int i = 0; i < mogulPlaces(); ++i )
        {
            const MogulCourseS &c = mogulCourses()[static_cast<size_t>( i )];
            const float         pace = c.m_length * MogulPacePerMetre + 1.5f;
            for ( int mode = 0; mode < 2; ++mode )
            {
                MogulHumanS h;
                h.m_plays = mode == 0;
                h.m_err = 0.12f;
                h.m_plan = 2;
                const MogulRunS   r = Moguls::simulateHuman( i, h, 1, 80u + static_cast<unsigned>( i ) );
                Rng               rng( 3u + static_cast<unsigned>( i ) );
                const MogulScoreS sc = judgeMoguls( r, pace, rng );
                FreestyleEvent    e;
                const std::vector<FsRoundS> rounds = { { "Qualifikation", "Qualification", 1, 0 }, { "Finale 1", "Final 1", 1, 20 }, { "Finale 2", "Final 2", 1, 12 }, { "Finale 3", "Final 3", 1, 6 } };
                e.start( rounds, 24, 1, false, 1, 950u + static_cast<unsigned>( i ),
                         [pace]( const FsAthleteS &a, int round, Rng &rng2, std::string &what ) { return mogulComputerPoints( a, round, rng2, what, pace ); } );
                e.humanScored( sc.m_total, "run" );
                ( mode == 0 ? placeHuman : placeIdle ) += placeOfHuman( e, 24 );
                ( mode == 0 ? totalHuman : totalIdle ) += sc.m_total;
            }
        }
        const int n = mogulPlaces();
        std::printf( "  qualification of 24 on normal (heli + twister): the coarse human's mean total %.1f, place %.1f; doing nothing %.1f, place %.1f\n", totalHuman / n,
                     placeHuman / n, totalIdle / n, placeIdle / n );
        v.fail( placeHuman / n < 5.0 || placeHuman / n > 19.0, "moguls: a coarse human does not end in mid-field", static_cast<float>( placeHuman / n ) );
        v.fail( placeIdle / n < placeHuman / n + 4.0, "moguls: doing nothing is not clearly worse than a coarse human", static_cast<float>( placeIdle / n ) );
    }
}

}   // namespace coldgold
