/**
 * @file Competition.cpp
 * @brief Two rounds against a computer field.
 * @author Rene Weller
 */
#include "Competition.h"

#include "Athletes.h"
#include "Autopilot.h"
#include "Race.h"
#include "Rng.h"
#include "Wind.h"

#include <algorithm>

namespace coldgold
{

namespace
{

constexpr int Others = 10;   ///< computer jumpers in a competition

}   // namespace

void Competition::start( int diff, bool female, unsigned seed, int humans )
{
    m_field.clear();
    m_round = 0;
    m_seed = seed;
    Rng                         rng( seed );
    const std::vector<AthleteS> names = pickAthletes( female, Others, seed );
    // The field gets stronger with the difficulty: from beginners' level to the world's best.
    const float lo = diff == 0 ? 0.40f : diff == 1 ? 0.55f : 0.68f;
    const float hi = diff == 0 ? 0.82f : diff == 1 ? 0.93f : 0.99f;
    for ( int i = 0; i < Others; ++i )
    {
        CompetitorS c;
        c.m_name = names[i].m_name;
        c.m_nation = names[i].m_nation;
        c.m_skill = lerpf( lo, hi, static_cast<float>( i ) / ( Others - 1 ) ) + rng.range( -0.03f, 0.03f );
        m_field.push_back( c );
    }
    for ( int h = 0; h < std::clamp( humans, 1, 2 ); ++h )
    {
        CompetitorS me;
        me.m_name = Race::humanName( h, humans );
        me.m_nation = "";
        me.m_human = h;
        m_field.push_back( me );
    }
}

void Competition::jumpOthers( const Hill &hill, int diff )
{
    if ( finished() ) return;
    const DifficultyS &d = difficulty( diff );
    Rng                judges( m_seed * 17u + m_round * 101u );
    for ( size_t i = 0; i < m_field.size(); ++i )
    {
        CompetitorS &c = m_field[i];
        if ( c.m_human >= 0 || c.m_done[m_round] ) continue;
        const unsigned seed = m_seed * 7919u + static_cast<unsigned>( i ) * 131u + m_round * 977u;
        Wind           wind;
        wind.reset( hill.spec(), seed, d.m_windScale );
        const JumpReportS r = simulateJump( hill, d, wind, clampf( c.m_skill, 0.0f, 1.0f ), seed );
        const ScoreS      s = scoreJump( r, hill.spec(), judges );
        c.m_done[m_round] = true;
        c.m_distance[m_round] = r.m_distance;
        c.m_points[m_round] = s.m_total;
        c.m_fell[m_round] = r.m_landing == LandingE::FALL;
    }
}

void Competition::playerJumped( const JumpReportS &report, const ScoreS &score, int human )
{
    if ( finished() ) return;
    for ( CompetitorS &c : m_field )
        if ( c.m_human == human )
        {
            c.m_done[m_round] = true;
            c.m_distance[m_round] = report.m_distance;
            c.m_points[m_round] = score.m_total;
            c.m_fell[m_round] = report.m_landing == LandingE::FALL;
        }
}

float Competition::total( int i ) const
{
    float t = 0.0f;
    for ( int r = 0; r < Rounds; ++r )
        if ( m_field[i].m_done[r] ) t += m_field[i].m_points[r];
    return t;
}

std::vector<int> Competition::standings() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(), [this]( int a, int b ) { return total( a ) > total( b ); } );
    return idx;
}

PodiumS Competition::podium() const
{
    PodiumS                p;
    const std::vector<int> s = standings();
    for ( size_t k = 0; k < s.size() && p.m_count < 3; ++k )
    {
        const CompetitorS &c = m_field[s[k]];
        p.m_name[p.m_count] = c.m_name;
        p.m_nation[p.m_count] = c.m_nation;
        p.m_human[p.m_count] = c.m_human;
        ++p.m_count;
    }
    return p;
}

int Competition::playerPlace( int human ) const
{
    const std::vector<int> s = standings();
    for ( size_t i = 0; i < s.size(); ++i )
        if ( m_field[s[i]].m_human == human ) return static_cast<int>( i ) + 1;
    return 0;
}

float Competition::leaderDistance() const
{
    if ( finished() ) return 0.0f;
    float best = 0.0f;
    for ( const CompetitorS &c : m_field )
        if ( c.m_done[m_round] && !c.m_fell[m_round] ) best = std::max( best, c.m_distance[m_round] );
    return best;
}

}   // namespace coldgold
