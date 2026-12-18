/**
 * @file CurlingCheck.cpp
 * @brief Curling's checks that go beyond the computer's own games (Sim.cpp has those): the venues, and the simulated
 *        coarse human - the skip's first suggestion, a tap on the weight needle up to 0.15 s off, sweeping at the skip's
 *        call after a reaction time - against the computer on every level, and a human who does nothing useful; the last
 *        stone (the hammer): the first end's by a coin toss, then to the team that did not score.
 * @author Rene Weller
 */
#include "Curling.h"

#include "AlpineVenue.h"
#include "IceHall.h"
#include "SportRegistry.h"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace coldgold
{

void checkCurlingHuman( VerdictS &v )
{
    const std::vector<VenueS> &venues = curlingVenues();
    const int                  n = static_cast<int>( venues.size() );
    std::printf( "\nCurling venues: %d\n", n );
    v.fail( n < 12, "curling: fewer than 12 venues", static_cast<float>( n ) );
    std::set<std::string> names, keys, resorts;
    int                   halls[4] = {};
    for ( int i = 0; i < n; ++i )
    {
        const VenueS &s = venues[static_cast<size_t>( i )];
        if ( !names.insert( s.m_name ).second ) v.fail( true, std::string( "curling: venue name twice: " ) + s.m_name, static_cast<float>( i ) );
        if ( !keys.insert( s.m_key ).second ) v.fail( true, std::string( "curling: venue key twice: " ) + s.m_key, static_cast<float>( i ) );
        if ( i >= 4 )
        {
            v.fail( s.m_hall < 0 || s.m_hall > 3, std::string( "curling: venue without a hall kind: " ) + s.m_name, static_cast<float>( i ) );
            v.fail( resortIndex( s.m_resort ) < 0, std::string( "curling: venue in an unknown resort: " ) + s.m_name, static_cast<float>( i ) );
            if ( !resorts.insert( s.m_resort ).second ) v.fail( true, std::string( "curling: two venues in one resort: " ) + s.m_resort, static_cast<float>( i ) );
            if ( s.m_hall >= 0 && s.m_hall < 4 ) ++halls[s.m_hall];
            v.fail( s.m_pace < 0.9f || s.m_pace > 1.1f || s.m_curl < 0.7f || s.m_curl > 1.4f, std::string( "curling: ice out of range: " ) + s.m_name,
                    s.m_pace );
        }
    }
    std::printf( "  halls: %d old wood, %d steel, %d club, %d open air\n", halls[0], halls[1], halls[2], halls[3] );
    v.fail( halls[0] < 1 || halls[1] < 1 || halls[2] < 1 || halls[3] < 2, "curling: not every kind of venue is there", static_cast<float>( n ) );
    // Every venue's ice: the solver still brings a draw where it aims, both turns curl to their own side, sweeping gains.
    for ( int i = 0; i < n; ++i )
    {
        const CurlingCheckS r = Curling::simulate( 1, 5u, i, false );
        const std::string   tag = std::string( "curling: " ) + venues[static_cast<size_t>( i )].m_name + ": ";
        std::printf( "  %-26s ice %.3f curl %.2f: draw miss %.3f m, curl %+.2f / %+.2f m, sweeping +%.2f m\n", venues[static_cast<size_t>( i )].m_name,
                     venues[static_cast<size_t>( i )].m_pace, venues[static_cast<size_t>( i )].m_curl, r.m_drawMiss, r.m_curl[0], r.m_curl[1], r.m_sweepGain );
        v.fail( r.m_drawMiss > 0.15f, tag + "a lone draw misses its spot (m)", r.m_drawMiss );
        v.fail( r.m_curl[0] * r.m_curl[1] >= 0.0f, tag + "both turns curl to the same side", r.m_curl[0] );
        v.fail( std::fabs( r.m_curl[0] ) < 0.3f || std::fabs( r.m_curl[0] ) > 2.8f, tag + "curl out of range (m)", r.m_curl[0] );
        v.fail( r.m_sweepGain < 1.0f || r.m_sweepGain > 10.0f, tag + "sweeping gains out of range (m)", r.m_sweepGain );
    }
    // One game of the coarse human on every venue's ice: it is played to its end.
    for ( int i = 4; i < n; ++i )
    {
        const CurlingHumanS h = Curling::simulateHuman( 1, 1, false, i );
        v.fail( h.m_games != 1, std::string( "curling: no game on " ) + venues[static_cast<size_t>( i )].m_name, static_cast<float>( i ) );
    }

    // The coarse human against the computer on each level; doing nothing.
    const int games = 24;
    int       ends = 0, humanHammer = 0, firstHammer = 0, played = 0, wrong = 0;
    for ( int level = 0; level < 3; ++level )
    {
        const CurlingHumanS h = Curling::simulateHuman( level, games, false, -1 );
        const CurlingHumanS z = Curling::simulateHuman( level, 4, true, -1 );
        for ( const CurlingHumanS *r : { &h, &z } )
        {
            ends += r->m_ends;
            humanHammer += r->m_humanHammer;
            firstHammer += r->m_firstHammer;
            played += r->m_games;
            wrong += r->m_hammerWrong;
        }
        const char         *names3[3] = { "beginner", "normal", "pro" };
        std::printf( "  coarse human, %-8s: %2d of %2d won, %d drawn, %.1f : %.1f points a game;  doing nothing: %d of %d won, %.1f : %.1f\n",
                     names3[level], h.m_wins, h.m_games, h.m_ties, h.m_points, h.m_against, z.m_wins, z.m_games, z.m_points, z.m_against );
        const std::string tag = std::string( "curling: a coarse human on " ) + names3[level] + " ";
        const float       share = ( static_cast<float>( h.m_wins ) + 0.5f * static_cast<float>( h.m_ties ) ) / static_cast<float>( h.m_games );
        if ( level == 0 ) v.fail( share < 0.40f, tag + "wins too few games (share)", share );
        if ( level == 1 ) v.fail( share < 0.25f || share > 0.75f, tag + "is not competitive (share of games won)", share );
        v.fail( z.m_wins > 0 || z.m_points >= h.m_points, tag + ": doing nothing does as well as playing", z.m_points );
    }
    // The hammer: the coin gives the first end's to either team (alone, and two players side by side as in a party
    // evening); after each end to the team that did not score, after a blank end to the same team; so the human has it
    // in about half the ends, not always.
    const int   alone = Curling::coinTosses( 1, 40 ), two = Curling::coinTosses( 2, 40 );
    const float share = static_cast<float>( humanHammer ) / static_cast<float>( std::max( ends, 1 ) );
    std::printf( "  hammer: the coin gave the human the first end's in %d of %d games (%d of 40 alone, %d of 40 two players), "
                 "the human had it in %d of %d ends, %d ends against the rule\n", firstHammer, played, alone, two, humanHammer, ends, wrong );
    v.fail( wrong > 0, "curling: the last stone does not go to the team that did not score", static_cast<float>( wrong ) );
    v.fail( firstHammer < played / 4 || firstHammer > played * 3 / 4, "curling: the coin toss for the first end is not fair (games)",
            static_cast<float>( firstHammer ) );
    v.fail( alone < 10 || alone > 30 || two < 10 || two > 30, "curling: the coin toss is not fair (alone, two players)", static_cast<float>( alone ) );
    v.fail( share < 0.3f || share > 0.7f, "curling: the human does not have the last stone in about half the ends", share );
}

}   // namespace coldgold
