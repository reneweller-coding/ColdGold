/**
 * @file FreestyleEvent.cpp
 * @brief A judged freestyle competition in rounds.
 * @author Rene Weller
 */
#include "FreestyleEvent.h"

#include "Broadcast.h"
#include "Athletes.h"
#include "Lang.h"
#include "MathUtil.h"

#include <algorithm>

namespace coldgold
{

void FreestyleEvent::start( const std::vector<FsRoundS> &rounds, int field, int humans, bool female, int difficulty,
                            unsigned seed, FsComputerF computer )
{
    m_rounds = rounds;
    if ( m_rounds.size() > static_cast<size_t>( FsMaxRounds ) ) m_rounds.resize( FsMaxRounds );
    m_humans = std::clamp( humans, 1, 2 );
    m_computer = std::move( computer );
    m_rng = Rng( seed * 2654435761u + 17u );
    m_field.clear();
    for ( std::vector<int> &in : m_in ) in.clear();
    m_turns.clear();
    // The field: its strength by the difficulty, spread from the weakest to the best, each with the form of the day.
    const int   others = std::clamp( field, m_humans + 1, 24 ) - m_humans;
    const float lo = difficulty <= 0 ? 0.55f : difficulty == 1 ? 0.68f : 0.80f;
    const float hi = difficulty <= 0 ? 0.86f : difficulty == 1 ? 0.98f : 1.04f;
    const std::vector<AthleteS> names = pickAthletes( female, others, seed * 31u + 11u );
    for ( int i = 0; i < others; ++i )
    {
        FsAthleteS a;
        a.m_name = names[i % names.size()].m_name;
        a.m_nation = names[i % names.size()].m_nation;
        a.m_level = lerpf( lo, hi, static_cast<float>( i ) / std::max( others - 1, 1 ) ) + m_rng.range( -0.02f, 0.02f );
        m_field.push_back( a );
    }
    for ( int h = 0; h < m_humans; ++h )
    {
        FsAthleteS a;
        a.m_name = Race::humanName( h, m_humans );
        a.m_human = h;
        m_field.push_back( a );
    }
    for ( FsAthleteS &a : m_field )
        for ( int r = 0; r < FsMaxRounds; ++r )
            for ( int k = 0; k < FsMaxAttempts; ++k ) a.m_score[r][k] = -1.0f;
    for ( size_t i = 0; i < m_field.size(); ++i ) m_in[0].push_back( static_cast<int>( i ) );
    m_round = 0;
    m_attempt = 0;
    openRound();
}

std::string FreestyleEvent::roundName( int r ) const
{
    if ( r >= rounds() ) return L( "Ergebnis", "Result" );
    return L( spec( r ).m_nameDe, spec( r ).m_nameEn );
}

int FreestyleEvent::humanUp() const
{
    if ( finished() || m_turns.empty() ) return -1;
    return m_field[m_turns.front() / FsMaxAttempts].m_human;
}

void FreestyleEvent::openRound()
{
    const int r = m_round;
    const int attempts = std::clamp( m_rounds[r].m_attempts, 1, FsMaxAttempts );
    m_turns.clear();
    for ( int i : m_in[r] )
    {
        FsAthleteS &a = m_field[i];
        a.m_last = r;
        if ( a.m_human >= 0 ) continue;
        for ( int k = 0; k < attempts; ++k ) a.m_score[r][k] = m_computer ? m_computer( a, r, m_rng, a.m_what[r][k] ) : 0.0f;
    }
    // The players in turn, attempt by attempt: player one, player two, player one again ...
    for ( int k = 0; k < attempts; ++k )
        for ( int h = 0; h < m_humans; ++h )
            for ( int i : m_in[r] )
                if ( m_field[i].m_human == h ) m_turns.push_back( i * FsMaxAttempts + k );
    m_attempt = m_turns.empty() ? 0 : m_turns.front() % FsMaxAttempts;
    if ( m_turns.empty() ) closeRound();
}

void FreestyleEvent::closeRound()
{
    const int r = m_round;
    if ( r + 1 < rounds() )
    {
        const std::vector<int> order = standings( r );
        const int              n = std::min( static_cast<int>( order.size() ), std::max( 1, m_rounds[r + 1].m_starters ) );
        m_in[r + 1].assign( order.begin(), order.begin() + n );
        ++m_round;
        openRound();
        return;
    }
    m_round = rounds();
    m_turns.clear();
}

void FreestyleEvent::humanScored( float score, const std::string &what )
{
    if ( m_turns.empty() || finished() ) return;
    const int turn = m_turns.front();
    FsAthleteS &a = m_field[turn / FsMaxAttempts];
    a.m_score[m_round][turn % FsMaxAttempts] = std::max( score, 0.0f );
    a.m_what[m_round][turn % FsMaxAttempts] = what;
    m_turns.erase( m_turns.begin() );
    if ( m_turns.empty() )
        closeRound();
    else
        m_attempt = m_turns.front() % FsMaxAttempts;
}

float FreestyleEvent::best( int i, int r ) const
{
    if ( i < 0 || i >= static_cast<int>( m_field.size() ) || r < 0 || r >= FsMaxRounds ) return -1.0f;
    return std::max( m_field[i].m_score[r][0], m_field[i].m_score[r][1] );
}

std::vector<int> FreestyleEvent::standings( int r ) const
{
    if ( r < 0 || r >= rounds() ) return finalOrder();
    std::vector<int> idx = m_in[r];
    std::stable_sort( idx.begin(), idx.end(), [&]( int a, int b ) { return best( a, r ) > best( b, r ); } );
    return idx;
}

std::vector<int> FreestyleEvent::finalOrder() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [&]( int a, int b )
                      {
                          const int ra = m_field[a].m_last, rb = m_field[b].m_last;
                          if ( ra != rb ) return ra > rb;
                          return best( a, ra ) > best( b, rb );
                      } );
    return idx;
}

int FreestyleEvent::athleteOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_human == human ) return static_cast<int>( i );
    return -1;
}

int FreestyleEvent::place( int human ) const
{
    const int me = athleteOf( human );
    if ( me < 0 ) return 0;
    const std::vector<int> order = finished() ? finalOrder() : standings( m_round );
    if ( !finished() && best( me, m_round ) < 0.0f )
    {
        // Not yet in this round: the place he reached in the last one.
        if ( m_round == 0 || m_field[me].m_last < m_round ) return 0;
        const std::vector<int> before = standings( m_round - 1 );
        for ( size_t k = 0; k < before.size(); ++k )
            if ( before[k] == me ) return static_cast<int>( k ) + 1;
        return 0;
    }
    for ( size_t k = 0; k < order.size(); ++k )
        if ( order[k] == me ) return static_cast<int>( k ) + 1;
    return 0;
}

bool FreestyleEvent::out( int human ) const
{
    if ( finished() ) return true;
    const int me = athleteOf( human );
    return std::find( m_in[m_round].begin(), m_in[m_round].end(), me ) == m_in[m_round].end();
}

float FreestyleEvent::cutLine( int r ) const
{
    const int n = advancing( r );
    if ( n <= 0 ) return 0.0f;
    const std::vector<int> order = standings( r );
    if ( static_cast<int>( order.size() ) <= n ) return 0.0f;
    return std::max( best( order[n - 1], r ), 0.0f );
}

float FreestyleEvent::leader() const
{
    if ( finished() ) return 0.0f;
    const std::vector<int> order = standings( m_round );
    return order.empty() ? 0.0f : std::max( best( order[0], m_round ), 0.0f );
}

PodiumS FreestyleEvent::podium() const
{
    PodiumS p;
    if ( !finished() ) return p;
    const std::vector<int> order = finalOrder();
    for ( int i : order )
    {
        if ( p.m_count >= 3 ) break;
        p.m_name[p.m_count] = m_field[i].m_name;
        p.m_nation[p.m_count] = m_field[i].m_nation;
        p.m_human[p.m_count] = m_field[i].m_human;
        ++p.m_count;
    }
    return p;
}

void FreestyleEvent::draw( const Ui &ui, Rectangle area, int r, const std::string &title ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    const TvReveal reveal( this, area );   // built up as on television
    ui.panel( area, { 10, 18, 34, 225 } );
    ui.text( title, area.x + area.width * 0.5f, area.y + 12 * s, 30 * s, ink, AlignE::CENTER );
    const bool             result = r >= rounds();
    const std::vector<int> order = result ? finalOrder() : standings( r );
    const int              cut = result ? 0 : advancing( r );
    const bool             two = !result && spec( r ).m_attempts > 1;
    // Twelve rows; a player further down takes the last ones.
    const size_t     maxRows = 12;
    std::vector<int> rows;
    for ( size_t k = 0; k < order.size() && rows.size() < maxRows; ++k ) rows.push_back( static_cast<int>( k ) );
    int replace = static_cast<int>( rows.size() ) - 1;
    for ( int h = 0; h < m_humans; ++h )
        for ( size_t k = maxRows; k < order.size(); ++k )
            if ( m_field[order[k]].m_human == h && replace >= 0 )
            {
                rows[replace--] = static_cast<int>( k );
                std::sort( rows.begin(), rows.end() );
            }
    if ( rows.empty() ) return;
    const float top = area.y + 58 * s, step = std::min( 30 * s, ( area.height - 70 * s ) / static_cast<float>( rows.size() ) );
    const float x0 = area.x + 22 * s, x1 = area.x + area.width - 22 * s;
    for ( size_t row = 0; row < rows.size(); ++row )
    {
        const int         k = rows[row];
        const int         i = order[k];
        const FsAthleteS &a = m_field[i];
        const float       y = top + row * step;
        const bool        me = a.m_human >= 0;
        const int         round = result ? a.m_last : r;
        const float       points = best( i, round );
        if ( me ) ui.panel( { area.x + 8 * s, y - 3 * s, area.width - 16 * s, step }, { 255, 196, 40, 40 } );
        if ( result && k < 3 )
            DrawCircleV( { x0 + 10 * s, y + step * 0.42f }, 8 * s, medal[k] );
        else
            ui.text( std::to_string( k + 1 ), x0 + 10 * s, y, 20 * s, dim, AlignE::CENTER );
        ui.text( a.m_name, x0 + 32 * s, y, 20 * s, me ? accent : ink );
        ui.text( a.m_nation, x0 + area.width * 0.43f, y, 18 * s, dim );
        // What was shown: the trick of the better attempt, the run's jumps.
        const int shown = a.m_score[round][1] > a.m_score[round][0] ? 1 : 0;
        if ( points >= 0.0f ) ui.text( a.m_what[round][shown], x0 + area.width * 0.53f, y + 2 * s, 17 * s, dim );
        if ( two && a.m_score[round][1] >= 0.0f )
        {
            const float other = a.m_score[round][1 - shown];
            ui.text( number( other, 2 ), x1 - 96 * s, y + 2 * s, 17 * s, dim, AlignE::RIGHT );
        }
        ui.text( points >= 0.0f ? number( points, 2 ) : std::string( "\xE2\x80\x93" ), x1, y, 20 * s, me ? accent : ink, AlignE::RIGHT );
        // The cut: a line under the last who goes on.
        if ( cut > 0 && k == cut - 1 && static_cast<int>( order.size() ) > cut )
            DrawRectangleRec( { area.x + 14 * s, y + step - 4 * s, area.width - 28 * s, 2 * s }, { 255, 196, 40, 160 } );
    }
}

}   // namespace coldgold
