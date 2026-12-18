/**
 * @file Race.cpp
 * @brief A race against the clock with a computer field.
 * @author Rene Weller
 */
#include "Race.h"

#include "Athletes.h"
#include "Broadcast.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace coldgold
{

namespace
{

constexpr int Others = 10;   ///< computer racers

}   // namespace

std::string runName( int run )
{
    return language() == LangE::EN ? L( "Lauf ", "Run " ) + std::to_string( run + 1 ) : std::to_string( run + 1 ) + ". Lauf";
}

std::string raceClock( float t )
{
    if ( t < 0.0f ) return L( "ausgeschieden", "DNF" );
    const int   minutes = static_cast<int>( t / 60.0f );
    const float rest = t - minutes * 60.0f;
    char        buf[32];
    if ( minutes > 0 )
        std::snprintf( buf, sizeof( buf ), "%d:%05.2f", minutes, rest );
    else
        std::snprintf( buf, sizeof( buf ), "%.2f", rest );
    std::string s = buf;
    if ( decimalComma() )
        for ( char &c : s )
            if ( c == '.' ) c = ',';
    return s;
}

namespace
{
std::string              g_playerName;   ///< a career's athlete ("" outside it)
std::vector<std::string> g_partyNames;   ///< a party evening's players (empty outside it)
int                      g_partyFirst = 0;   ///< the player the run now starts with
}

void Race::setPartyNames( const std::vector<std::string> &names, int first )
{
    g_partyNames = names;
    g_partyFirst = first;
}
void Race::setPlayerName( const std::string &name )
{
    g_playerName = name;
}

std::string Race::humanName( int human, int humans )
{
    const size_t at = static_cast<size_t>( g_partyFirst + human );
    if ( !g_partyNames.empty() && human >= 0 && at < g_partyNames.size() ) return g_partyNames[at];
    if ( humans <= 1 ) return g_playerName.empty() ? std::string( L( "Du", "You" ) ) : g_playerName;
    return std::string( L( "Spieler ", "Player " ) ) + std::to_string( human + 1 );
}

void Race::start( int runs, float reference, int difficulty, int humans, bool female, unsigned seed )
{
    m_runs = std::clamp( runs, 1, MaxRuns );
    m_run = 0;
    m_humans = std::clamp( humans, 1, 2 );
    m_up = 0;
    m_reference = reference;
    m_seed = seed;
    m_difficulty = difficulty;
    m_field.clear();
    // The field gets stronger with the difficulty: on the hardest some are faster than the computer's clean run.
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    Rng                         rng( seed );
    const std::vector<AthleteS> names = pickAthletes( female, Others, seed * 31u + 7u );
    for ( int i = 0; i < Others; ++i )
    {
        RacerS r;
        r.m_name = names[i].m_name;
        r.m_nation = names[i].m_nation;
        r.m_level = lo + ( hi - lo ) * static_cast<float>( i ) / ( Others - 1 ) + rng.range( -0.006f, 0.006f );
        m_field.push_back( r );
    }
    for ( int h = 0; h < m_humans; ++h )
    {
        RacerS r;
        r.m_name = humanName( h, m_humans );
        r.m_human = h;
        if ( m_shots > 0 ) r.m_misses = 0;
        m_field.push_back( r );
    }
    raceOthers();
}

void Race::pairNames( bool female )
{
    const std::vector<AthleteS> pool = pickAthletes( female, 200, m_seed * 131u + 17u );
    auto                        surname = []( const std::string &n )
    {
        const size_t sp = n.rfind( ' ' );
        return sp == std::string::npos ? n : n.substr( sp + 1 );
    };
    std::vector<bool> used( pool.size(), false );
    for ( RacerS &r : m_field )
    {
        if ( r.m_human >= 0 ) continue;
        int best = -1;
        for ( size_t i = 0; i < pool.size(); ++i )
        {
            if ( used[i] || pool[i].m_name == r.m_name ) continue;
            if ( best < 0 ) best = static_cast<int>( i );
            if ( pool[i].m_nation == r.m_nation )
            {
                best = static_cast<int>( i );
                break;
            }
        }
        if ( best < 0 ) continue;
        used[static_cast<size_t>( best )] = true;
        r.m_name = surname( r.m_name ) + " / " + surname( pool[static_cast<size_t>( best )].m_name );
    }
}

void Race::raceOthers()
{
    if ( finished() ) return;
    Rng rng( m_seed * 7919u + static_cast<unsigned>( m_run ) * 104729u + 3u );
    for ( RacerS &r : m_field )
    {
        if ( r.m_human >= 0 ) continue;
        // Out of an earlier run: out of the race.
        if ( m_run > 0 && r.m_runs[m_run - 1] < 0.0f )
        {
            r.m_runs[m_run] = -1.0f;
            continue;
        }
        const bool out = rng.uniform() < 0.03f;
        r.m_runs[m_run] = out ? -1.0f : m_reference * ( r.m_level + rng.normal() * 0.006f );
        if ( m_shots > 0 && !out )
        {
            // The better skiers shoot better too: from 72 to 95 % on the hard level, a little worse below.
            const float rank = clampf( ( 1.10f - r.m_level ) / 0.14f, 0.0f, 1.0f );
            const float hit = 0.72f + 0.23f * rank - 0.04f * ( 2 - m_difficulty );
            r.m_misses = 0;
            for ( int k = 0; k < m_shots; ++k ) r.m_misses += rng.uniform() > hit;
            r.m_runs[m_run] += r.m_misses * m_missCost;
        }
    }
}

void Race::humanMisses( int misses )
{
    const int i = racerOf( m_up );
    if ( i >= 0 ) m_field[i].m_misses = misses;
}

void Race::setPursuit( const std::vector<std::string> &names, const std::vector<std::string> &nations, const std::vector<float> &delays,
                       const std::vector<float> &humanDelays )
{
    size_t k = 0;
    for ( RacerS &r : m_field )
    {
        if ( r.m_human >= 0 )
        {
            if ( r.m_human < static_cast<int>( humanDelays.size() ) ) r.m_delay = humanDelays[r.m_human];
            continue;
        }
        if ( k < names.size() )
        {
            r.m_name = names[k];
            r.m_nation = k < nations.size() ? nations[k] : "";
            r.m_delay = k < delays.size() ? delays[k] : 0.0f;
        }
        ++k;
    }
}

void Race::humanFinished( float time )
{
    if ( finished() ) return;
    const int i = racerOf( m_up );
    if ( i >= 0 ) m_field[i].m_runs[m_run] = time > 0.0f ? time : -1.0f;
    // The next player up; who went out in an earlier run does not start again.
    for ( ;; )
    {
        if ( ++m_up >= m_humans )
        {
            m_up = 0;
            ++m_run;
            raceOthers();
        }
        if ( finished() ) return;
        const int k = racerOf( m_up );
        if ( k >= 0 && m_run > 0 && m_field[k].m_runs[m_run - 1] < 0.0f )
        {
            m_field[k].m_runs[m_run] = -1.0f;
            continue;
        }
        return;
    }
}

float Race::total( int i ) const
{
    float t = m_field[i].m_delay;
    for ( int r = 0; r < counted(); ++r )
    {
        const float v = m_field[i].m_runs[r];
        if ( v < 0.0f ) return -1.0f;
        t += v;
    }
    return t;
}

int Race::done( int i ) const
{
    int n = 0;
    for ( int r = 0; r < counted(); ++r ) n += m_field[i].m_runs[r] != 0.0f;
    return n;
}

std::vector<int> Race::standings() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [this]( int a, int b )
                      {
                          const bool outA = total( a ) < 0.0f, outB = total( b ) < 0.0f;
                          if ( outA != outB ) return outB;
                          const int da = done( a ), db = done( b );
                          if ( da != db ) return da > db;
                          return total( a ) < total( b );
                      } );
    return idx;
}

int Race::racerOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_human == human ) return static_cast<int>( i );
    return -1;
}

int Race::place( int human ) const
{
    const int i = racerOf( human );
    if ( i < 0 || total( i ) < 0.0f ) return 0;
    const std::vector<int> s = standings();
    for ( size_t k = 0; k < s.size(); ++k )
        if ( s[k] == i ) return static_cast<int>( k ) + 1;
    return 0;
}

PodiumS Race::podium() const
{
    PodiumS                p;
    const std::vector<int> order = standings();
    for ( int i : order )
    {
        if ( p.m_count >= 3 || total( i ) <= 0.0f || done( i ) < m_runs ) break;
        p.m_name[p.m_count] = m_field[i].m_name;
        p.m_nation[p.m_count] = m_field[i].m_nation;
        p.m_human[p.m_count] = m_field[i].m_human;
        ++p.m_count;
    }
    return p;
}

float Race::leaderAfter( int run ) const
{
    float best = 0.0f;
    for ( const RacerS &r : m_field )
    {
        float t = 0.0f;
        bool  ok = true;
        for ( int k = 0; k <= run && k < m_runs; ++k )
        {
            if ( r.m_runs[k] <= 0.0f ) ok = false;
            t += r.m_runs[k];
        }
        if ( ok && ( best == 0.0f || t < best ) ) best = t;
    }
    return best;
}

void Race::draw( const Ui &ui, Rectangle area, const std::string &title ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    const TvReveal reveal( this, area );   // built up as on television
    ui.panel( area, { 10, 18, 34, 225 } );
    ui.text( title, area.x + area.width * 0.5f, area.y + 12 * s, 30 * s, ink, AlignE::CENTER );
    const std::vector<int> order = standings();
    float                  leader = -1.0f;
    for ( int i : order )
        if ( total( i ) > 0.0f && done( i ) == done( order[0] ) )
        {
            leader = total( i );
            break;
        }
    // Ten rows; a player further down takes the last.
    std::vector<int> rows;
    for ( size_t k = 0; k < order.size() && rows.size() < 10; ++k ) rows.push_back( static_cast<int>( k ) );
    for ( int h = 0; h < m_humans; ++h )
        for ( size_t k = 10; k < order.size(); ++k )
            if ( m_field[order[k]].m_human == h )
            {
                rows.back() = static_cast<int>( k );
                std::sort( rows.begin(), rows.end() );
            }
    const float top = area.y + 60 * s, step = std::min( 34 * s, ( area.height - 74 * s ) / static_cast<float>( rows.size() ) );
    const float x0 = area.x + 22 * s, x1 = area.x + area.width - 22 * s;
    for ( size_t r = 0; r < rows.size(); ++r )
    {
        const int     k = rows[r];
        const RacerS &racer = m_field[order[k]];
        const float   y = top + r * step;
        const bool    me = racer.m_human >= 0;
        const float   t = total( order[k] );
        const bool    full = done( order[k] ) == counted();
        if ( me ) ui.panel( { area.x + 8 * s, y - 3 * s, area.width - 16 * s, step }, { 255, 196, 40, 40 } );
        if ( k < 3 && t > 0.0f && full && finished() )
            DrawCircleV( { x0 + 10 * s, y + step * 0.42f }, 9 * s, medal[k] );
        else
            ui.text( std::to_string( k + 1 ), x0 + 10 * s, y, 22 * s, dim, AlignE::CENTER );
        ui.text( racer.m_name, x0 + 34 * s, y, 22 * s, me ? accent : ink );
        ui.text( racer.m_nation, x0 + area.width * 0.48f, y, 20 * s, dim );
        if ( racer.m_misses >= 0 && done( order[k] ) > 0 )
            ui.text( std::to_string( racer.m_misses ), x0 + area.width * 0.60f, y, 20 * s, racer.m_misses == 0 ? goodColor() : dim );
        std::string right;
        if ( t < 0.0f )
            right = L( "ausgeschieden", "DNF" );
        else if ( done( order[k] ) == 0 )
            right = "\xE2\x80\x93";
        else if ( leader > 0.0f && order[k] != order[0] && done( order[k] ) == done( order[0] ) )
            right = raceClock( t ) + "  +" + raceClock( t - leader );
        else
            right = raceClock( t );
        ui.text( right, x1, y, 22 * s, me ? accent : ink, AlignE::RIGHT );
    }
}

}   // namespace coldgold
