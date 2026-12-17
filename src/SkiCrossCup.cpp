/**
 * @file SkiCrossCup.cpp
 * @brief The ski cross competition: the field, the seeding, the bracket, the places.
 * @author Rene Weller
 */
#include "SkiCrossCup.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace coldgold
{

namespace
{

/** @brief An invented ski cross racer. */
struct NameS
{
    const char *m_name;     ///< shown name
    const char *m_nation;   ///< three letters
};

const NameS   Men[] = { { "Basil Imhof", "SUI" },
                        { "Corentin Ravel", "FRA" },
                        { "Lukas Tschanz", "SUI" },
                        { "Elliot Gagnon", "CAN" },
                        { "Viktor Lindahl", "SWE" },
                        { "Florian Wachter", "AUT" },
                        { "Moritz Hainz", "GER" },
                        { "Tommaso Ruffini", "ITA" },
                        { "Jesper Ekholm", "SWE" },
                        { "Gaspard Morel", "FRA" },
                        { "Noah Brunner", "SUI" },
                        { "Owen MacLeod", "CAN" },
                        { "Kilian Steger", "AUT" },
                        { "Ivo Kranjc", "SLO" },
                        { "Ond\xC5\x99"
                          "ej V\xC3\xA1vra",
                          "CZE" },
                        { "Hayato Kimura", "JPN" },
                        { "Lars Hovland", "NOR" },
                        { "Brody Callahan", "USA" },
                        { "Jonas Ammeter", "SUI" },
                        { "Pierre Lacombe", "FRA" },
                        { "Tyler Brecken", "USA" },
                        { "Mattias Sj\xC3\xB6gren", "SWE" },
                        { "Simon Leitner", "AUT" },
                        { "Daniel Kraus", "GER" },
                        { "Riccardo Valt", "ITA" },
                        { "Antoine Dub\xC3\xA9", "CAN" },
                        { "Tim Oberholzer", "SUI" },
                        { "Kasper Nyberg", "FIN" },
                        { "Patrik Rusn\xC3\xA1k", "SVK" },
                        { "Liam Hargreaves", "AUS" },
                        { "Felix Zangerl", "AUT" },
                        { "Arno Lemaire", "FRA" },
                        { "Mika Huttunen", "FIN" },
                        { "Eric Sandmeier", "GER" },
                        { "Joel Wyss", "SUI" },
                        { "Nathan Ouellet", "CAN" },
                        { "Gustav Berglund", "SWE" },
                        { "Marco Pedrini", "ITA" },
                        { "Ben Thorsen", "NOR" },
                        { "Jakob Prantl", "AUT" } };
const NameS   Women[] = { { "Fanny Imboden", "SUI" },
                          { "Margaux Fabre", "FRA" },
                          { "Saskia Gisler", "SUI" },
                          { "Brianne C\xC3\xB4t\xC3\xA9", "CAN" },
                          { "Linnea \xC3\x85kesson", "SWE" },
                          { "Katharina Ebner", "AUT" },
                          { "Johanna Rieger", "GER" },
                          { "Chiara Bonetti", "ITA" },
                          { "Ebba Lindmark", "SWE" },
                          { "L\xC3\xA9"
                            "a Garnier",
                            "FRA" },
                          { "Aline Kuster", "SUI" },
                          { "Hailey Brandt", "CAN" },
                          { "Theresa Grill", "AUT" },
                          { "Ne\xC5\xBE"
                            "a Kos",
                            "SLO" },
                          { "Barbora \xC5\xA0imkov\xC3\xA1", "CZE" },
                          { "Mio Takeda", "JPN" },
                          { "Silje Brekke", "NOR" },
                          { "Kelsey Dunmore", "USA" },
                          { "Nadine Ruch", "SUI" },
                          { "Elodie Perrin", "FRA" },
                          { "Avery Collins", "USA" },
                          { "Moa Sundqvist", "SWE" },
                          { "Verena Holzer", "AUT" },
                          { "Lisa Kempf", "GER" },
                          { "Sara Dallago", "ITA" },
                          { "Gabrielle Lessard", "CAN" },
                          { "Jana Baumgartner", "SUI" },
                          { "Iida Koskinen", "FIN" },
                          { "Zuzana Kov\xC3\xA1\xC4\x8Dov\xC3\xA1", "SVK" },
                          { "Chloe Ashby", "AUS" },
                          { "Magdalena Strasser", "AUT" },
                          { "Ines Mercier", "FRA" },
                          { "Venla Ahonen", "FIN" },
                          { "Rebecca Schmid", "GER" },
                          { "Tamara Wenger", "SUI" },
                          { "Rosalie B\xC3\xA9"
                            "dard",
                            "CAN" },
                          { "Frida Holmqvist", "SWE" },
                          { "Elisa Gatti", "ITA" },
                          { "Kari Solheim", "NOR" },
                          { "Anna Pfister", "AUT" } };
constexpr int NameCount = 40;   ///< names per list

/** @brief The seeds of the eight heats of the 1/8 finals (the World Cup's bracket of 32). */
constexpr int Seeds[8][4] = { { 1, 16, 17, 32 }, { 8, 9, 24, 25 },  { 5, 12, 21, 28 }, { 4, 13, 20, 29 },
                              { 3, 14, 19, 30 }, { 6, 11, 22, 27 }, { 7, 10, 23, 26 }, { 2, 15, 18, 31 } };

}   // namespace

void SxCup::start( int humans, bool female, int difficulty, unsigned seed, bool team )
{
    m_humans = std::clamp( humans, 1, 4 );
    m_team = team;
    m_round = 0;
    Rng rng( seed * 7919u + 3u );
    // The computer field: names drawn, skills by the difficulty, each a little apart.
    std::vector<int> names( NameCount );
    std::iota( names.begin(), names.end(), 0 );
    for ( int i = NameCount - 1; i > 0; --i ) std::swap( names[i], names[rng.below( i + 1 )] );
    const float           lo = difficulty <= 0 ? 0.22f : difficulty == 1 ? 0.45f : 0.66f;
    const float           hi = difficulty <= 0 ? 0.62f : difficulty == 1 ? 0.84f : 0.98f;
    std::vector<SxEntryS> computer;
    // The team format picks the skiers by nation: the players' nation with the places their team mates fill, six more
    // nations with three, three with two, five single starters (they do not count for a team).
    if ( m_team )
    {
        static const struct
        {
            const char *m_nation;
            int         m_count;
        } plan[] = { { "GER", 3 }, { "SUI", 3 }, { "AUT", 3 }, { "FRA", 3 }, { "CAN", 3 }, { "SWE", 3 }, { "ITA", 3 }, { "NOR", 2 },
                     { "USA", 2 }, { "FIN", 2 }, { "SLO", 1 }, { "CZE", 1 }, { "JPN", 1 }, { "SVK", 1 }, { "AUS", 1 } };
        std::vector<int> chosen;
        for ( const auto &p : plan )
        {
            const int want = std::string( p.m_nation ) == humanNation() ? std::max( 0, p.m_count - m_humans ) : p.m_count;
            int       got = 0;
            for ( int n : names )
                if ( got < want && std::string( ( female ? Women : Men )[n].m_nation ) == p.m_nation )
                {
                    chosen.push_back( n );
                    ++got;
                }
        }
        for ( int n : names )   // (never short of a field: the rest of the names fill it)
            if ( static_cast<int>( chosen.size() ) < Field - m_humans && std::find( chosen.begin(), chosen.end(), n ) == chosen.end() )
                chosen.push_back( n );
        chosen.resize( std::min( chosen.size(), static_cast<size_t>( Field - m_humans ) ) );
        names = chosen;
    }
    const int computers = static_cast<int>( std::min( names.size(), static_cast<size_t>( Field - m_humans ) ) );
    for ( int i = 0; i < computers; ++i )
    {
        SxEntryS     e;
        const NameS &n = ( female ? Women : Men )[names[i]];
        e.m_name = n.m_name;
        e.m_nation = n.m_nation;
        e.m_skill = lerpf( lo, hi, std::pow( rng.uniform(), 0.8f ) );
        computer.push_back( e );
    }
    // Seeded by skill and the form of the qualification: the strongest first, not always.
    std::vector<float> form;
    for ( const SxEntryS &e : computer ) form.push_back( e.m_skill + rng.normal() * 0.06f );
    std::vector<int> order( computer.size() );
    std::iota( order.begin(), order.end(), 0 );
    std::sort( order.begin(), order.end(), [&]( int a, int b ) { return form[a] > form[b]; } );
    // The players all in one heat of the 1/8 finals (not the top seed's), on its middle seeds first (four players fill it).
    const int        heat = 1 + rng.below( 6 );
    std::vector<int> humanSeeds = { Seeds[heat][1], Seeds[heat][2], Seeds[heat][0], Seeds[heat][3] };
    m_field.assign( Field, SxEntryS{} );
    int next = 0;
    for ( int s = 1; s <= Field; ++s )
    {
        SxEntryS   e;
        const auto h = std::find( humanSeeds.begin(), humanSeeds.begin() + m_humans, s );
        if ( h != humanSeeds.begin() + m_humans )
        {
            e.m_human = static_cast<int>( h - humanSeeds.begin() );
            e.m_name = Race::humanName( e.m_human, m_humans );
            if ( m_team ) e.m_nation = humanNation();
            e.m_skill = 0.9f;   // the demo's racer
        }
        else
            e = computer[order[next++]];
        e.m_seed = s;
        m_field[s - 1] = e;
    }
    for ( int r = 0; r < Rounds; ++r ) m_heats[r].assign( heats( r ), SxHeatS{} );
    for ( int h = 0; h < 8; ++h )
    {
        SxHeatS &x = m_heats[0][h];
        x.m_round = 0;
        x.m_index = h;
        for ( int k = 0; k < 4; ++k ) x.m_entries[k] = Seeds[h][k] - 1;
    }
}

int SxCup::humanHeat() const
{
    if ( over() ) return -1;
    for ( int h = 0; h < heats( m_round ); ++h )
        for ( int e : m_heats[m_round][h].m_entries )
            if ( e >= 0 && m_field[e].m_human >= 0 ) return h;
    return -1;
}

bool SxCup::humanIn( int human ) const
{
    for ( const SxEntryS &e : m_field )
        if ( e.m_human == human ) return e.m_out < 0 && !over();
    return false;
}

void SxCup::result( int i, const int order[4], const float times[4] )
{
    SxHeatS &h = m_heats[m_round][i];
    for ( int k = 0; k < 4; ++k )
    {
        h.m_order[k] = h.m_entries[order[k]];
        h.m_times[k] = times[k];
        SxEntryS &e = m_field[h.m_order[k]];
        if ( times[k] > 0.0f && ( e.m_best <= 0.0f || times[k] < e.m_best ) ) e.m_best = times[k];
    }
    h.m_done = true;
}

bool SxCup::roundDone() const
{
    if ( over() ) return true;
    for ( const SxHeatS &h : m_heats[m_round] )
        if ( !h.m_done ) return false;
    return true;
}

void SxCup::placeOut( int round, int from )
{
    // The thirds before the fourths, each by their time in the heat (who did not get through, after the others).
    for ( int pos = 2; pos < 4; ++pos )
    {
        std::vector<int> out;
        for ( const SxHeatS &h : m_heats[round] ) out.push_back( h.m_order[pos] );
        auto time = [&]( int e ) { return m_field[e].m_outTime; };
        std::stable_sort( out.begin(), out.end(), [&]( int a, int b ) { return time( a ) < time( b ); } );
        for ( int e : out ) m_field[e].m_place = from++;
    }
}

void SxCup::advance()
{
    if ( over() || !roundDone() ) return;
    const int r = m_round;
    // Who is out in this round, with what time.
    if ( r < 2 )
        for ( const SxHeatS &h : m_heats[r] )
            for ( int pos = 2; pos < 4; ++pos )
            {
                m_field[h.m_order[pos]].m_out = r;
                m_field[h.m_order[pos]].m_outTime = h.m_times[pos] > 0.0f ? h.m_times[pos] : 999.0f;
            }
    if ( r == 0 ) placeOut( 0, 17 );
    if ( r == 1 ) placeOut( 1, 9 );
    if ( r < 2 )
    {
        // Two heats feed each heat of the next round: the winners take the outer gates' choice first.
        for ( int h = 0; h < heats( r + 1 ); ++h )
        {
            SxHeatS &n = m_heats[r + 1][h];
            n.m_round = r + 1;
            n.m_index = h;
            const SxHeatS &a = m_heats[r][2 * h], &b = m_heats[r][2 * h + 1];
            const int      in[4] = { a.m_order[0], b.m_order[0], a.m_order[1], b.m_order[1] };
            for ( int k = 0; k < 4; ++k ) n.m_entries[k] = in[k];
        }
    }
    else if ( r == 2 )
    {
        // The semi-finals' first two into the final, their third and fourth into the small final (raced first).
        const SxHeatS &a = m_heats[2][0], &b = m_heats[2][1];
        SxHeatS       &small = m_heats[3][0], &big = m_heats[3][1];
        small.m_round = big.m_round = 3;
        small.m_index = 0;
        big.m_index = 1;
        const int fin[4] = { a.m_order[0], b.m_order[0], a.m_order[1], b.m_order[1] };
        const int sm[4] = { a.m_order[2], b.m_order[2], a.m_order[3], b.m_order[3] };
        for ( int k = 0; k < 4; ++k )
        {
            big.m_entries[k] = fin[k];
            small.m_entries[k] = sm[k];
        }
    }
    else
    {
        for ( int k = 0; k < 4; ++k )
        {
            m_field[m_heats[3][1].m_order[k]].m_place = 1 + k;
            m_field[m_heats[3][0].m_order[k]].m_place = 5 + k;
        }
    }
    ++m_round;
}

int SxCup::points( int place )
{
    static const int table[30] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1 };
    return place >= 1 && place <= 30 ? table[place - 1] : 0;
}

std::vector<SxTeamS> SxCup::teams() const
{
    std::vector<SxTeamS> out;
    for ( const SxEntryS &e : m_field )
    {
        if ( e.m_nation.empty() ) continue;
        auto t = std::find_if( out.begin(), out.end(), [&]( const SxTeamS &x ) { return x.m_nation == e.m_nation; } );
        if ( t == out.end() )
        {
            out.push_back( {} );
            t = out.end() - 1;
            t->m_nation = e.m_nation;
        }
        ++t->m_members;
        t->m_points += points( e.m_place );
        t->m_bestPlace = std::min( t->m_bestPlace, e.m_place > 0 ? e.m_place : 99 );
        t->m_human = t->m_human || e.m_human >= 0;
    }
    out.erase( std::remove_if( out.begin(), out.end(), []( const SxTeamS &t ) { return t.m_members < 2; } ), out.end() );
    std::stable_sort( out.begin(), out.end(),
                      []( const SxTeamS &a, const SxTeamS &b )
                      { return a.m_points != b.m_points ? a.m_points > b.m_points : a.m_bestPlace < b.m_bestPlace; } );
    return out;
}

int SxCup::place( int human ) const
{
    for ( const SxEntryS &e : m_field )
        if ( e.m_human == human ) return e.m_place;
    return 0;
}

std::vector<int> SxCup::ranking() const
{
    std::vector<int> o( m_field.size() );
    std::iota( o.begin(), o.end(), 0 );
    std::stable_sort( o.begin(), o.end(),
                      [&]( int a, int b )
                      {
                          const int pa = m_field[a].m_place > 0 ? m_field[a].m_place : 99,
                                    pb = m_field[b].m_place > 0 ? m_field[b].m_place : 99;
                          return pa < pb;
                      } );
    return o;
}

PodiumS SxCup::podium() const
{
    PodiumS p;
    if ( !over() ) return p;
    const std::vector<int> r = ranking();
    for ( int k = 0; k < 3 && k < static_cast<int>( r.size() ); ++k )
    {
        const SxEntryS &e = m_field[r[k]];
        p.m_name[k] = e.m_name;
        p.m_nation[k] = e.m_nation;
        p.m_human[k] = e.m_human;
        p.m_count = k + 1;
    }
    return p;
}

std::string SxCup::roundName( int round )
{
    switch ( round )
    {
    case 0: return L( "Achtelfinale", "1/8 final" );
    case 1: return L( "Viertelfinale", "Quarter-final" );
    case 2: return L( "Halbfinale", "Semi-final" );
    default: return L( "Finale", "Finals" );
    }
}

std::string SxCup::heatName( int round, int heat )
{
    if ( round >= 3 ) return heat == 0 ? L( "Kleines Finale", "Small final" ) : L( "Finale", "Big final" );
    return roundName( round ) + " " + std::to_string( heat + 1 );
}

}   // namespace coldgold
