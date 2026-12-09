/**
 * @file Competition.cpp
 * @brief Two rounds against a computer field.
 * @author Rene Weller
 */
#include "Competition.h"

#include "Autopilot.h"
#include "Rng.h"
#include "Wind.h"

#include <algorithm>

namespace coldgold
{

namespace
{

/** @brief An invented jumper. */
struct NameS
{
    const char *m_name;     ///< shown name
    const char *m_nation;   ///< three letters
};

const NameS   Men[] = { { "Jonas Brandner", "AUT" },  { "Mika Lindqvist", "FIN" },  { "Henrik Solberg", "NOR" },
                        { "Tomasz Wielicki", "POL" }, { "Kenji Arakawa", "JPN" },   { "Luka Zupanc", "SLO" },
                        { "Felix Hartlieb", "GER" },  { "Anders Fjeldvik", "NOR" }, { "Matej Koubek", "CZE" },
                        { "Pius Gamperli", "SUI" },   { "Elias Strobl", "AUT" },    { "Dawid Maczka", "POL" } };
const NameS   Women[] = { { "Lena Brandstätter", "AUT" }, { "Aino Rautio", "FIN" },       { "Ingrid Haugen", "NOR" },
                          { "Zofia Kowalik", "POL" },     { "Yui Morikawa", "JPN" },      { "Nika Vrhovec", "SLO" },
                          { "Carina Seidl", "GER" },      { "Sigrid Aasen", "NOR" },      { "Tereza Hájková", "CZE" },
                          { "Selina Ammann", "SUI" },     { "Julia Moosbrugger", "AUT" }, { "Ewa Pawlak", "POL" } };
constexpr int Others = 10;   ///< computer jumpers in a competition

}   // namespace

void Competition::start( int diff, bool female, unsigned seed )
{
    m_field.clear();
    m_round = 0;
    m_seed = seed;
    Rng              rng( seed );
    const NameS     *names = female ? Women : Men;
    std::vector<int> order( 12 );
    for ( int i = 0; i < 12; ++i ) order[i] = i;
    for ( int i = 11; i > 0; --i ) std::swap( order[i], order[rng.below( i + 1 )] );
    // The field gets stronger with the difficulty: from beginners' level to the world's best.
    const float lo = diff == 0 ? 0.40f : diff == 1 ? 0.55f : 0.68f;
    const float hi = diff == 0 ? 0.82f : diff == 1 ? 0.93f : 0.99f;
    for ( int i = 0; i < Others; ++i )
    {
        CompetitorS c;
        c.m_name = names[order[i]].m_name;
        c.m_nation = names[order[i]].m_nation;
        c.m_skill = lerpf( lo, hi, static_cast<float>( i ) / ( Others - 1 ) ) + rng.range( -0.03f, 0.03f );
        m_field.push_back( c );
    }
    CompetitorS me;
    me.m_name = "Du";
    me.m_nation = "";
    me.m_player = true;
    m_field.push_back( me );
}

void Competition::jumpOthers( const Hill &hill, int diff )
{
    if ( finished() ) return;
    const DifficultyS &d = difficulty( diff );
    Rng                judges( m_seed * 17u + m_round * 101u );
    for ( size_t i = 0; i < m_field.size(); ++i )
    {
        CompetitorS &c = m_field[i];
        if ( c.m_player || c.m_done[m_round] ) continue;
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

void Competition::playerJumped( const JumpReportS &report, const ScoreS &score )
{
    if ( finished() ) return;
    for ( CompetitorS &c : m_field )
        if ( c.m_player )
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

int Competition::playerPlace() const
{
    const std::vector<int> s = standings();
    for ( size_t i = 0; i < s.size(); ++i )
        if ( m_field[s[i]].m_player ) return static_cast<int>( i ) + 1;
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
