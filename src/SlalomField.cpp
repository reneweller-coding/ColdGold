/**
 * @file SlalomField.cpp
 * @brief The slalom's field and its two runs.
 * @author Rene Weller
 */
#include "SlalomField.h"

#include "Athletes.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>

namespace coldgold
{

namespace
{

/**
 * @param[in] e  a racer
 * @return its group in the standings: 0 both runs, 1 the first and the second to come, 2 not down yet, 3 out in the
 *         second or not started in it, 4 out in the first
 */
int group( const EntrantS &e )
{
    if ( e.m_runs[0] < 0.0f ) return 4;
    if ( e.m_runs[0] == 0.0f ) return 2;
    if ( e.m_runs[1] > 0.0f ) return 0;
    return e.m_runs[1] == 0.0f ? 1 : 3;
}

}   // namespace

void SlalomField::start( const float reference[2], const float splits[2][2], int difficulty, int humans, bool female,
                         unsigned seed )
{
    m_seed = seed;
    m_humans = std::clamp( humans, 1, 2 );
    m_run = 0;
    m_at = 0;
    for ( int r = 0; r < 2; ++r )
    {
        m_ref[r] = reference[r];
        m_refSplits[r][0] = splits[r][0];
        m_refSplits[r][1] = splits[r][1];
    }
    m_field.clear();
    // The field gets stronger with the difficulty: on the hardest the best are a little faster than the computer's
    // clean run (as in Race).
    const float              lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float              hi = difficulty <= 0 ? 1.190f : difficulty == 1 ? 1.120f : 1.075f;
    Rng                      rng( seed );
    std::vector<AthleteS>    names = pickAthletes( female, 24, seed * 31u + 7u );
    std::vector<std::string> used;
    for ( const AthleteS &a : names ) used.push_back( a.m_name );
    // Six more from the teams' own lists.
    static const char *const nations[] = { "AUT", "NOR", "SUI", "GER", "FIN", "SLO", "POL", "JPN" };
    std::vector<std::pair<std::string, std::string>> extra;
    for ( int k = 0; static_cast<int>( extra.size() ) < Others - 24 && k < 40; ++k )
    {
        const char *nation = nations[( seed + k ) % 8u];
        for ( const std::string &n : teamNames( nation, female, 8, seed * 13u + k ) )
            if ( std::find( used.begin(), used.end(), n ) == used.end() )
            {
                used.push_back( n );
                extra.push_back( { n, nation } );
                break;
            }
    }
    for ( int i = 0; i < Others; ++i )
    {
        EntrantS e;
        if ( i < static_cast<int>( names.size() ) )
        {
            e.m_name = names[i].m_name;
            e.m_nation = names[i].m_nation;
        }
        else if ( i - 24 < static_cast<int>( extra.size() ) )
        {
            e.m_name = extra[i - 24].first;
            e.m_nation = extra[i - 24].second;
        }
        else
            e.m_name = "#" + std::to_string( i + 1 );
        e.m_level = lo + ( hi - lo ) * static_cast<float>( i ) / ( Others - 1 ) + rng.range( -0.005f, 0.005f );
        m_field.push_back( e );
    }
    // The start numbers: the best seven drawn among themselves, then the next eight, then the rest by their level
    // with a little shuffle; the players after the first group (8 and 9).
    std::vector<int> order( Others );
    for ( int i = 0; i < Others; ++i ) order[i] = i;
    std::sort( order.begin(), order.end(), [this]( int a, int b ) { return m_field[a].m_level < m_field[b].m_level; } );
    for ( int i = 6; i > 0; --i ) std::swap( order[i], order[rng.below( i + 1 )] );
    for ( int i = 14; i > 7; --i ) std::swap( order[i], order[7 + rng.below( i - 6 )] );
    for ( int i = 15; i + 1 < Others; i += 2 )
        if ( rng.uniform() < 0.5f ) std::swap( order[i], order[i + 1] );
    for ( int h = 0; h < m_humans; ++h )
    {
        EntrantS e;
        e.m_name = Race::humanName( h, m_humans );
        e.m_human = h;
        m_field.push_back( e );
        order.insert( order.begin() + 7 + h, static_cast<int>( m_field.size() ) - 1 );
    }
    for ( size_t k = 0; k < order.size(); ++k ) m_field[order[k]].m_bib = static_cast<int>( k ) + 1;
    m_order = order;
    advance();
}

void SlalomField::advance()
{
    while ( m_at < static_cast<int>( m_order.size() ) )
    {
        EntrantS &e = m_field[m_order[m_at]];
        if ( e.m_human >= 0 ) return;
        // Its run: its level, the form of the day; now and then one straddles a pole or misses a gate.
        Rng         rng( m_seed * 7919u + static_cast<unsigned>( m_run ) * 104729u +
                         static_cast<unsigned>( m_order[m_at] ) * 613u + 3u );
        const bool  out = rng.uniform() < ( m_run == 0 ? 0.06f : 0.08f );
        const float form = e.m_level * ( 1.0f + rng.normal() * 0.007f );
        e.m_runs[m_run] = out ? -1.0f : m_ref[m_run] * form;
        for ( int k = 0; k < 2; ++k ) e.m_splits[m_run][k] = out ? 0.0f : m_refSplits[m_run][k] * form;
        ++m_at;
    }
}

int SlalomField::humanUp() const
{
    if ( runOver() || finished() ) return -1;
    return m_field[m_order[m_at]].m_human;
}

int SlalomField::startPosition( int human ) const
{
    for ( size_t k = 0; k < m_order.size(); ++k )
        if ( m_field[m_order[k]].m_human == human ) return static_cast<int>( k ) + 1;
    return 0;
}

void SlalomField::humanFinished( float time, const float splits[2] )
{
    if ( runOver() || finished() ) return;
    EntrantS &e = m_field[m_order[m_at]];
    e.m_runs[m_run] = time > 0.0f ? time : -1.0f;
    e.m_splits[m_run][0] = splits[0];
    e.m_splits[m_run][1] = splits[1];
    ++m_at;
    advance();
}

void SlalomField::nextRun()
{
    if ( m_run >= 1 )
    {
        m_run = 2;
        m_order.clear();
        m_at = 0;
        return;
    }
    // The first run's best thirty, the thirtieth first, the leader last; the others do not start again.
    std::vector<int> down;
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
        if ( m_field[i].m_runs[0] > 0.0f ) down.push_back( i );
    std::stable_sort( down.begin(), down.end(),
                      [this]( int a, int b ) { return m_field[a].m_runs[0] < m_field[b].m_runs[0]; } );
    if ( static_cast<int>( down.size() ) > Second ) down.resize( Second );
    std::reverse( down.begin(), down.end() );
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
    {
        m_field[i].m_qualified = std::find( down.begin(), down.end(), i ) != down.end();
        if ( !m_field[i].m_qualified ) m_field[i].m_runs[1] = -1.0f;
    }
    m_order = down;
    m_run = 1;
    m_at = 0;
    advance();
}

float SlalomField::total( int i ) const
{
    const EntrantS &e = m_field[i];
    if ( e.m_runs[0] <= 0.0f ) return e.m_runs[0];
    if ( e.m_runs[1] == 0.0f ) return e.m_runs[0];
    if ( e.m_runs[1] < 0.0f ) return -1.0f;
    return e.m_runs[0] + e.m_runs[1];
}

std::vector<int> SlalomField::standings() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [this]( int a, int b )
                      {
                          const EntrantS &ea = m_field[a], &eb = m_field[b];
                          const int       ga = group( ea ), gb = group( eb );
                          if ( ga != gb ) return ga < gb;
                          if ( ga == 0 ) return ea.m_runs[0] + ea.m_runs[1] < eb.m_runs[0] + eb.m_runs[1];
                          if ( ga == 1 || ga == 3 ) return ea.m_runs[0] < eb.m_runs[0];
                          return ea.m_bib < eb.m_bib;
                      } );
    return idx;
}

int SlalomField::racerOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_human == human ) return static_cast<int>( i );
    return -1;
}

int SlalomField::place( int human ) const
{
    const int i = racerOf( human );
    if ( i < 0 ) return 0;
    // Ranked with both runs, or with the first while the second is still to come.
    const int g = group( m_field[i] );
    if ( g != 0 && g != 1 ) return 0;
    const std::vector<int> s = standings();
    for ( size_t k = 0; k < s.size(); ++k )
        if ( s[k] == i ) return static_cast<int>( k ) + 1;
    return 0;
}

float SlalomField::leader( int *who ) const
{
    float best = 0.0f;
    int   at = -1;
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
    {
        const EntrantS &e = m_field[i];
        float           t = 0.0f;
        if ( m_run == 0 )
            t = e.m_runs[0];
        else if ( e.m_runs[0] > 0.0f && e.m_runs[1] > 0.0f )
            t = e.m_runs[0] + e.m_runs[1];
        if ( t > 0.0f && ( best == 0.0f || t < best ) )
        {
            best = t;
            at = i;
        }
    }
    if ( who ) *who = at;
    return best;
}

PodiumS SlalomField::podium() const
{
    PodiumS p;
    if ( !finished() ) return p;
    for ( int i : standings() )
    {
        if ( p.m_count >= 3 || group( m_field[i] ) != 0 ) break;
        p.m_name[p.m_count] = m_field[i].m_name;
        p.m_nation[p.m_count] = m_field[i].m_nation;
        p.m_human[p.m_count] = m_field[i].m_human;
        ++p.m_count;
    }
    return p;
}

void SlalomField::draw( const Ui &ui, Rectangle area, const std::string &title ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    ui.panel( area, { 10, 18, 34, 225 } );
    ui.text( title, area.x + area.width * 0.5f, area.y + 12 * s, 30 * s, ink, AlignE::CENTER );
    const std::vector<int> order = standings();
    float                  lead = 0.0f;
    if ( !order.empty() )
    {
        const EntrantS &e = m_field[order[0]];
        const int       g = group( e );
        lead = g == 0 ? e.m_runs[0] + e.m_runs[1] : g == 1 || g == 3 ? e.m_runs[0] : 0.0f;
    }
    // Ten rows; a player further down takes the last ones.
    std::vector<int> rows;
    for ( size_t k = 0; k < order.size() && rows.size() < 10; ++k ) rows.push_back( static_cast<int>( k ) );
    int replace = static_cast<int>( rows.size() ) - 1;
    for ( size_t k = 10; k < order.size(); ++k )
        if ( m_field[order[k]].m_human >= 0 && replace >= 8 ) rows[replace--] = static_cast<int>( k );
    std::sort( rows.begin(), rows.end() );
    const float top = area.y + 92 * s,
                step = std::min( 33 * s,
                                 ( area.height - 104 * s ) / static_cast<float>( std::max<size_t>( rows.size(), 1 ) ) );
    const float x0 = area.x + 18 * s, x1 = area.x + area.width - 18 * s;
    const float c1 = area.x + area.width * 0.55f, c2 = area.x + area.width * 0.69f;
    ui.text( runName( 0 ), c1, top - 30 * s, 17 * s, dim, AlignE::RIGHT );
    ui.text( runName( 1 ), c2, top - 30 * s, 17 * s, dim, AlignE::RIGHT );
    ui.text( L( "Gesamt", "Total" ), x1, top - 30 * s, 17 * s, dim, AlignE::RIGHT );
    for ( size_t r = 0; r < rows.size(); ++r )
    {
        const int       k = rows[r];
        const EntrantS &e = m_field[order[k]];
        const float     y = top + r * step;
        const bool      me = e.m_human >= 0;
        const int       g = group( e );
        if ( me ) ui.panel( { area.x + 6 * s, y - 3 * s, area.width - 12 * s, step }, { 255, 196, 40, 40 } );
        if ( k < 3 && g == 0 && finished() )
            DrawCircleV( { x0 + 10 * s, y + step * 0.42f }, 9 * s, medal[k] );
        else if ( g <= 1 )
            ui.text( std::to_string( k + 1 ), x0 + 10 * s, y, 20 * s, dim, AlignE::CENTER );
        ui.text( e.m_name, x0 + 30 * s, y, 20 * s, me ? accent : ink );
        ui.text( e.m_nation, area.x + area.width * 0.38f, y, 17 * s, dim );
        auto runText = [&]( int run )
        {
            const float t = e.m_runs[run];
            if ( t > 0.0f ) return raceClock( t );
            if ( t == 0.0f ) return std::string( "\xE2\x80\x93" );
            if ( run == 1 && e.m_runs[0] > 0.0f && !e.m_qualified ) return std::string( L( "n. q.", "DNQ" ) );
            return std::string( L( "aus", "DNF" ) );
        };
        ui.text( runText( 0 ), c1, y, 18 * s, dim, AlignE::RIGHT );
        if ( m_run >= 1 ) ui.text( runText( 1 ), c2, y, 18 * s, dim, AlignE::RIGHT );
        std::string right;
        if ( g == 0 )
        {
            const float t = e.m_runs[0] + e.m_runs[1];
            right = raceClock( t );
            if ( k > 0 && lead > 0.0f && group( m_field[order[0]] ) == 0 ) right += "  +" + raceClock( t - lead );
        }
        else if ( g == 1 && m_run == 0 )
        {
            right = raceClock( e.m_runs[0] );
            if ( k > 0 && lead > 0.0f ) right += "  +" + raceClock( e.m_runs[0] - lead );
        }
        else if ( g == 3 && !e.m_qualified )
            right = L( "nicht qualifiziert", "not qualified" );
        else if ( g >= 3 )
            right = L( "ausgeschieden", "DNF" );
        ui.text( right, x1, y, 20 * s, me ? accent : ink, AlignE::RIGHT );
    }
}

}   // namespace coldgold
