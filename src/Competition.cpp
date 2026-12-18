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

namespace
{

const char *const TeamNations[8] = { "AUT", "NOR", "GER", "POL", "SLO", "JPN", "FIN", "SUI" };

}   // namespace

void Competition::startTeams( int diff, bool female, unsigned seed, int humans )
{
    m_field.clear();
    m_round = 0;
    m_seed = seed;
    m_teams = true;
    m_rounds = Rounds;
    Rng rng( seed );
    // The teams' strength by their nations' on the hills, with the chance of the day (Austria and Norway mostly ahead,
    // not always); the players' team in the middle, its other jumpers good ones.
    const float lo = diff == 0 ? 0.40f : diff == 1 ? 0.55f : 0.68f;
    const float hi = diff == 0 ? 0.82f : diff == 1 ? 0.93f : 0.99f;
    std::vector<int> rank = { 0, 1, 2, 3, 4, 5, 6 };
    for ( int i = 6; i > 0; --i ) std::swap( rank[i], rank[rng.below( i + 1 )] );
    {
        std::vector<std::string> others;
        for ( int t = 0; t < TeamCount; ++t )
            if ( t != PlayersTeam ) others.push_back( TeamNations[t] );
        std::vector<std::string> strongest = others;
        orderNations( strongest, NationSportE::JUMPING, seed * 5u + 3u );
        for ( size_t i = 0; i < others.size(); ++i )
            rank[i] = 6 - static_cast<int>( std::find( strongest.begin(), strongest.end(), others[i] ) - strongest.begin() );
    }
    int next = 0;
    for ( int t = 0; t < TeamCount; ++t )
    {
        const float strength = t == PlayersTeam ? lerpf( lo, hi, 0.6f ) : lerpf( lo, hi, static_cast<float>( rank[next++] ) / 6.0f );
        const std::vector<std::string> names = teamNames( TeamNations[t], female, 4, seed * 13u + static_cast<unsigned>( t ) );
        for ( int k = 0; k < 4; ++k )
        {
            CompetitorS c;
            c.m_name = names[k];
            c.m_nation = TeamNations[t];
            c.m_team = t;
            // The last of a team the strongest, as teams set them up.
            c.m_skill = clampf( strength + ( static_cast<float>( k ) - 1.5f ) * 0.025f + rng.range( -0.03f, 0.03f ), 0.0f, 1.0f );
            if ( t == PlayersTeam && k < humans ) c.m_human = k;
            m_field.push_back( c );
        }
    }
}

const char *Competition::teamNation( int team ) const
{
    return TeamNations[std::clamp( team, 0, TeamCount - 1 )];
}

float Competition::teamTotal( int team ) const
{
    float t = 0.0f;
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_team == team ) t += total( static_cast<int>( i ) );
    return t;
}

std::vector<int> Competition::teamStandings() const
{
    std::vector<int> idx;
    for ( int t = 0; t < teamCount(); ++t ) idx.push_back( t );
    std::stable_sort( idx.begin(), idx.end(), [this]( int a, int b ) { return teamTotal( a ) > teamTotal( b ); } );
    return idx;
}

void Competition::start( int diff, bool female, unsigned seed, int humans, int rounds )
{
    m_field.clear();
    m_teams = false;
    m_rounds = std::clamp( rounds, 1, Rounds );
    m_round = 0;
    m_seed = seed;
    Rng                         rng( seed );
    const std::vector<AthleteS> names = pickAthletes( female, Others, seed );
    // The field gets stronger with the difficulty: from beginners' level to the world's best, the weakest first. Who of
    // them is who follows the nations' strength on the hills (with chance): Austrians and Norwegians mostly at the end.
    std::vector<AthleteS> strongest = names;
    orderByNation( strongest, NationSportE::JUMPING, seed * 7u + 1u );
    const float lo = diff == 0 ? 0.40f : diff == 1 ? 0.55f : 0.68f;
    const float hi = diff == 0 ? 0.82f : diff == 1 ? 0.93f : 0.99f;
    for ( int i = 0; i < Others; ++i )
    {
        CompetitorS     c;
        const AthleteS &who = strongest[static_cast<size_t>( Others - 1 - i )];
        c.m_name = who.m_name;
        c.m_nation = who.m_nation;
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
    PodiumS p;
    if ( m_teams )
    {
        // The teams: their nation; the players' team counts as the players'.
        for ( int t : teamStandings() )
        {
            if ( p.m_count >= 3 ) break;
            p.m_name[p.m_count] = std::string( "Team " ) + teamNation( t );
            p.m_nation[p.m_count] = teamNation( t );
            p.m_human[p.m_count] = t == PlayersTeam ? 0 : -1;
            ++p.m_count;
        }
        return p;
    }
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
    if ( m_teams )
    {
        const std::vector<int> t = teamStandings();
        for ( size_t i = 0; i < t.size(); ++i )
            if ( t[i] == PlayersTeam ) return static_cast<int>( i ) + 1;
    }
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
