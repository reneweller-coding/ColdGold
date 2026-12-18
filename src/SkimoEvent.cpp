/**
 * @file SkimoEvent.cpp
 * @brief The sprint's format: the field, the qualification, the heats, the lucky losers, the results.
 * @author Rene Weller
 */
#include "SkimoEvent.h"

#include "Lang.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @brief A ski mountaineer of the made-up field. */
struct SkimoNameS
{
    const char *m_name;     ///< shown name
    const char *m_nation;   ///< three letters
};

/** @brief The men. */
const SkimoNameS Men[SkimoEvent::Field] = {
    { "Gian Andri Tscharner", "SUI" }, { "Mattia Bonetti", "ITA" },     { "Thibault Mermoud", "FRA" },  { "Pau Vilar\xC3\xB3", "ESP" },
    { "Florian Rainer", "AUT" },       { "Tobias Brandl", "GER" },      { "Marc Pujol", "AND" },        { "Eirik Solheim", "NOR" },
    { "Anton Lindqvist", "SWE" },      { "Cody Ramsey", "USA" },        { "Zhao Mingyu", "CHN" },       { "Luka Kranjc", "SLO" },
    { "Matej Hru\xC5\xA1ka", "SVK" },  { "Ond\xC5\x99" "ej Mal\xC3\xBD", "CZE" }, { "Kacper Rusin", "POL" }, { "Kenta Morimoto", "JPN" },
    { "Liam Fortier", "CAN" },         { "Callum Reid", "GBR" },        { "Nicol\xC3\xB2 Zanetti", "ITA" }, { "Basile Favre", "FRA" },
    { "Severin Imboden", "SUI" },      { "Jakob Pfister", "AUT" },      { "Lukas Gschwendtner", "GER" }, { "\xC3\x81lex Ruiz", "ESP" },
    { "Arnau Font", "AND" },           { "Henrik Nyg\xC3\xA5rd", "NOR" }, { "Elias Berglund", "SWE" },  { "Tanner Holt", "USA" },
    { "Jure Zupan", "SLO" },           { "Davide Ghirardi", "ITA" },    { "Valentin Chappaz", "FRA" },  { "Reto Gisler", "SUI" },
    { "Simon Prantl", "AUT" },         { "Felix Ostler", "GER" },       { "Yuki Hasegawa", "JPN" },     { "Noah Lachance", "CAN" } };

/** @brief The women. */
const SkimoNameS Women[SkimoEvent::Field] = {
    { "Selina Gadient", "SUI" },       { "Giorgia Pianta", "ITA" },     { "Margaux Dubosson", "FRA" },  { "Nuria Serra", "ESP" },
    { "Johanna Kerschbaumer", "AUT" }, { "Franziska Leitner", "GER" },  { "Laia Moles", "AND" },        { "Ingrid Fossum", "NOR" },
    { "Ebba Strand", "SWE" },          { "Kaitlyn Mercer", "USA" },     { "Li Xiaoyun", "CHN" },        { "Ne\xC5\xBE" "a Kos", "SLO" },
    { "Zuzana Bielik", "SVK" },        { "Tereza \xC5\xA0\xC3\xADmov\xC3\xA1", "CZE" }, { "Agata Mazur", "POL" }, { "Haruka Ishida", "JPN" },
    { "Chlo\xC3\xA9 Gagnon", "CAN" },  { "Isla McKenzie", "GBR" },      { "Martina Bertolini", "ITA" }, { "L\xC3\xA9" "a Perrier", "FRA" },
    { "Nadja Bumann", "SUI" },         { "Magdalena H\xC3\xB6lzl", "AUT" }, { "Vroni Hasenknopf", "GER" }, { "Irene Soler", "ESP" },
    { "Aina Riba", "AND" },            { "Sigrid Lunde", "NOR" },       { "Linnea Ek", "SWE" },         { "Brooke Callahan", "USA" },
    { "Ana Rozman", "SLO" },           { "Elisa Zanoner", "ITA" },      { "Juliette Bochatay", "FRA" }, { "Seraina Cathomen", "SUI" },
    { "Lena Rieder", "AUT" },          { "Carla Ostler", "GER" },       { "Mio Takeda", "JPN" },        { "\xC3\x89milie Roy", "CAN" } };

/** @brief A nation's race suit. */
struct SuitS
{
    const char *m_nation;   ///< three letters
    Color       m_a;        ///< body
    Color       m_b;        ///< stripes
    Color       m_c;        ///< legs
};

/** @brief The suits. */
const SuitS Suits[] = {
    { "SUI", { 210, 30, 36, 255 }, { 245, 245, 245, 255 }, { 40, 40, 46, 255 } },
    { "ITA", { 24, 70, 170, 255 }, { 40, 150, 80, 255 }, { 20, 36, 90, 255 } },
    { "FRA", { 30, 60, 150, 255 }, { 245, 245, 245, 255 }, { 200, 30, 40, 255 } },
    { "ESP", { 200, 28, 36, 255 }, { 250, 200, 30, 255 }, { 60, 20, 24, 255 } },
    { "AUT", { 230, 230, 234, 255 }, { 200, 30, 40, 255 }, { 200, 30, 40, 255 } },
    { "GER", { 34, 34, 38, 255 }, { 220, 40, 40, 255 }, { 240, 196, 30, 255 } },
    { "AND", { 30, 60, 160, 255 }, { 250, 210, 40, 255 }, { 200, 30, 40, 255 } },
    { "NOR", { 190, 24, 40, 255 }, { 30, 50, 130, 255 }, { 30, 50, 130, 255 } },
    { "SWE", { 30, 90, 170, 255 }, { 250, 205, 0, 255 }, { 20, 50, 110, 255 } },
    { "USA", { 30, 40, 90, 255 }, { 200, 30, 40, 255 }, { 240, 240, 244, 255 } },
    { "CHN", { 210, 30, 30, 255 }, { 250, 210, 40, 255 }, { 150, 20, 20, 255 } },
    { "KOR", { 245, 245, 248, 255 }, { 0, 71, 160, 255 }, { 20, 32, 80, 255 } },
    { "SLO", { 40, 130, 80, 255 }, { 30, 80, 170, 255 }, { 30, 40, 60, 255 } },
    { "SVK", { 240, 240, 244, 255 }, { 30, 70, 170, 255 }, { 200, 30, 40, 255 } },
    { "CZE", { 30, 70, 160, 255 }, { 210, 30, 40, 255 }, { 240, 240, 244, 255 } },
    { "POL", { 240, 240, 244, 255 }, { 210, 30, 50, 255 }, { 210, 30, 50, 255 } },
    { "JPN", { 245, 245, 248, 255 }, { 200, 20, 40, 255 }, { 30, 30, 40, 255 } },
    { "CAN", { 210, 30, 36, 255 }, { 245, 245, 245, 255 }, { 30, 30, 36, 255 } },
    { "GBR", { 30, 40, 100, 255 }, { 210, 30, 40, 255 }, { 240, 240, 244, 255 } },
};

/**
 * @param[in] nation  three letters
 * @return its suit
 */
const SuitS &suitOf( const char *nation )
{
    for ( const SuitS &s : Suits )
        if ( std::string( s.m_nation ) == nation ) return s;
    return Suits[0];
}

/** @brief The start lanes by seed: the best in the middle. */
constexpr int SlotBySeed[6] = { 2, 3, 1, 4, 0, 5 };

}   // namespace

std::string SkimoEvent::roundName( int round )
{
    switch ( round )
    {
    case SR_QUALI: return L( "Qualifikation", "Qualification" );
    case SR_QUARTER: return L( "Viertelfinale", "Quarter-final" );
    case SR_SEMI: return L( "Halbfinale", "Semi-final" );
    case SR_FINAL: return L( "Finale", "Final" );
    default: return L( "Ergebnis", "Result" );
    }
}

void SkimoEvent::start( const SkimoCourse &course, const SkimoRulesS &rules, int difficulty, int humans, bool female, unsigned seed )
{
    m_course = &course;
    m_rules = rules;
    m_humans = std::clamp( humans, 1, 2 );
    m_seed = seed;
    m_round = SR_QUALI;
    m_lastRound = -1;
    m_last.clear();
    m_field.clear();
    // The computer's field: stronger with the difficulty (on the hardest some climb faster than the reference),
    // the stronger ones also pace better, fumble less and hold a tighter line.
    Rng                rng( seed * 7919u + 11u );
    const SkimoNameS  *names = female ? Women : Men;
    std::vector<int>   pick( Field );
    for ( int i = 0; i < Field; ++i ) pick[i] = i;
    for ( int i = Field - 1; i > 0; --i ) std::swap( pick[i], pick[rng.below( i + 1 )] );
    const int   others = Field - m_humans;
    const float lo = difficulty <= 0 ? 1.05f : difficulty == 1 ? 1.01f : 0.975f;
    const float hi = difficulty <= 0 ? 1.15f : difficulty == 1 ? 1.10f : 1.06f;
    for ( int i = 0; i < others; ++i )
    {
        const float   rank = static_cast<float>( i ) / static_cast<float>( others - 1 );   // 0 the best
        SkimoAthleteS a;
        SkimoRacerS  &r = a.m_racer;
        const SkimoNameS &n = names[pick[i]];
        r.m_name = n.m_name;
        r.m_nation = n.m_nation;
        r.m_level = lerpf( lo, hi, rank ) + rng.range( -0.008f, 0.008f );
        r.m_pace = lerpf( 0.895f, 0.86f, rank ) + rng.range( -0.01f, 0.01f ) - ( difficulty <= 0 ? 0.01f : 0.0f );
        r.m_fumble = ( difficulty <= 0 ? 0.08f : difficulty == 1 ? 0.05f : 0.03f ) * ( 0.6f + 0.8f * rank );
        r.m_lineErr = ( difficulty <= 0 ? 1.1f : difficulty == 1 ? 0.6f : 0.3f ) * ( 0.6f + 0.8f * rank );
        // Some go off too hard and ease off too late (more of them on the easy level): sour legs before the top.
        const bool reckless = rng.uniform() < ( difficulty <= 0 ? 0.35f : difficulty == 1 ? 0.2f : 0.08f );
        r.m_attack = reckless ? 0.12f : rng.range( 0.04f, 0.08f );
        r.m_ease = reckless ? 189.0f : rng.range( 181.0f, 185.0f );
        r.m_body = female ? 1 : 0;
        const SuitS &s = suitOf( n.m_nation );
        r.m_suit[0] = s.m_a;
        r.m_suit[1] = s.m_b;
        r.m_suit[2] = s.m_c;
        r.m_rng.reseed( seed * 131u + static_cast<unsigned>( i ) * 977u + 5u );
        m_field.push_back( a );
    }
    for ( int h = 0; h < m_humans; ++h )
    {
        SkimoAthleteS a;
        SkimoRacerS  &r = a.m_racer;
        r.m_name = Race::humanName( h, m_humans );
        r.m_human = h;
        r.m_level = 1.0f;
        r.m_body = female ? 1 : 0;
        r.m_suit[0] = h == 0 ? Color{ 30, 90, 210, 255 } : Color{ 200, 32, 40, 255 };
        r.m_suit[1] = { 245, 245, 245, 255 };
        r.m_suit[2] = { 26, 30, 44, 255 };
        m_field.push_back( a );
    }
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i ) m_field[i].m_racer.m_athlete = i;
    // The computer's qualification runs, one at a time; the players' come when they race.
    for ( int i = 0; i < others; ++i ) m_field[i].m_quali = simulate( { i } )[0];
    m_heats.clear();
    for ( int h = 0; h < m_humans; ++h )
    {
        SkimoHeatS q;
        q.m_who = { athleteOf( h ) };
        q.m_time = { 0.0f };
        q.m_rank = { 0 };
        q.m_through = { ' ' };
        m_heats.push_back( q );
    }
}

int SkimoEvent::athleteOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_racer.m_human == human ) return static_cast<int>( i );
    return -1;
}

int SkimoEvent::heatOf( int human ) const
{
    const int a = athleteOf( human );
    if ( a < 0 || m_round >= SR_OVER ) return -1;
    for ( size_t h = 0; h < m_heats.size(); ++h )
        for ( int w : m_heats[h].m_who )
            if ( w == a ) return static_cast<int>( h );
    return -1;
}

std::vector<int> SkimoEvent::humanHeats() const
{
    std::vector<int> out;
    for ( int h = 0; h < m_humans; ++h )
    {
        const int k = heatOf( h );
        if ( k >= 0 && !m_heats[k].m_done && std::find( out.begin(), out.end(), k ) == out.end() ) out.push_back( k );
    }
    std::sort( out.begin(), out.end() );
    return out;
}

std::vector<SkimoRacerS> SkimoEvent::racersOf( int heat ) const
{
    std::vector<SkimoRacerS> out;
    const SkimoHeatS        &h = m_heats[heat];
    for ( size_t k = 0; k < h.m_who.size(); ++k )
    {
        SkimoRacerS r = m_field[h.m_who[k]].m_racer;
        r.m_slot = h.m_who.size() == 1 ? 2 : SlotBySeed[k % 6];
        r.m_rng.reseed( m_seed * 2654435761u + static_cast<unsigned>( m_round ) * 7919u + static_cast<unsigned>( h.m_who[k] ) * 131u + 1u );
        out.push_back( r );
    }
    return out;
}

std::vector<float> SkimoEvent::simulate( const std::vector<int> &who ) const
{
    SkimoHeat heat( *m_course, m_rules );
    for ( size_t k = 0; k < who.size(); ++k )
    {
        SkimoRacerS r = m_field[who[k]].m_racer;
        r.m_human = -1;
        r.m_slot = who.size() == 1 ? 2 : SlotBySeed[k % 6];
        r.m_rng.reseed( m_seed * 2654435761u + static_cast<unsigned>( m_round ) * 7919u + static_cast<unsigned>( who[k] ) * 131u + 1u );
        heat.add( r );
    }
    heat.go();
    for ( int k = 0; k < 120 * 900 && !heat.over(); ++k ) heat.update( 1.0f / 120.0f, nullptr );
    std::vector<float> t;
    for ( const SkimoRacerS &r : heat.racers() ) t.push_back( r.m_finish > 0.0f ? r.m_finish : 999.0f );
    return t;
}

void SkimoEvent::result( int heat, const std::vector<float> &times )
{
    SkimoHeatS &h = m_heats[heat];
    for ( size_t k = 0; k < h.m_who.size() && k < times.size(); ++k ) h.m_time[k] = times[k];
    h.m_done = true;
    if ( m_round == SR_QUALI )
        for ( size_t k = 0; k < h.m_who.size(); ++k ) m_field[h.m_who[k]].m_quali = h.m_time[k];
    if ( roundDone() ) judge();
}

void SkimoEvent::raceOthers()
{
    for ( size_t k = 0; k < m_heats.size(); ++k )
    {
        SkimoHeatS &h = m_heats[k];
        if ( h.m_done ) continue;
        bool human = false;
        for ( int w : h.m_who ) human = human || m_field[w].m_racer.m_human >= 0;
        if ( !human ) result( static_cast<int>( k ), simulate( h.m_who ) );
    }
}

bool SkimoEvent::roundDone() const
{
    for ( const SkimoHeatS &h : m_heats )
        if ( !h.m_done ) return false;
    return true;
}

void SkimoEvent::judge()
{
    if ( m_round == SR_QUALI ) return;
    // Places within each heat by time; the best two go on; of the rest the fastest (two in all) as lucky losers.
    std::vector<std::pair<float, std::pair<int, int>>> rest;
    for ( size_t hk = 0; hk < m_heats.size(); ++hk )
    {
        SkimoHeatS      &h = m_heats[hk];
        std::vector<int> idx( h.m_who.size() );
        for ( size_t k = 0; k < idx.size(); ++k ) idx[k] = static_cast<int>( k );
        std::stable_sort( idx.begin(), idx.end(), [&h]( int a, int b ) { return h.m_time[a] < h.m_time[b]; } );
        for ( size_t r = 0; r < idx.size(); ++r )
        {
            const int k = idx[r];
            h.m_rank[k] = static_cast<int>( r ) + 1;
            h.m_through[k] = m_round != SR_FINAL && r < 2 ? 'Q' : ' ';
            SkimoAthleteS &a = m_field[h.m_who[k]];
            a.m_racer.m_finish = h.m_time[k];
            a.m_heatRank = h.m_rank[k];
            if ( m_round != SR_FINAL && r >= 2 ) rest.push_back( { h.m_time[k], { static_cast<int>( hk ), k } } );
        }
    }
    if ( m_round == SR_FINAL ) return;
    std::stable_sort( rest.begin(), rest.end(), []( const auto &a, const auto &b ) { return a.first < b.first; } );
    for ( size_t r = 0; r < rest.size() && r < 2; ++r ) m_heats[rest[r].second.first].m_through[rest[r].second.second] = 'L';
}

void SkimoEvent::seed( const std::vector<int> &order, int heats )
{
    // In snake order (1, 2 .. n, then n .. 1) so every heat gets its share of the strong; the players kept apart:
    // the second one changes places with the racer of the same seed in the next heat.
    m_heats.assign( static_cast<size_t>( heats ), {} );
    for ( size_t r = 0; r < order.size(); ++r )
    {
        const int row = static_cast<int>( r ) / heats, col = static_cast<int>( r ) % heats;
        m_heats[row % 2 == 0 ? col : heats - 1 - col].m_who.push_back( order[r] );
    }
    if ( m_humans > 1 && heats > 1 )
    {
        const int a = athleteOf( 0 ), b = athleteOf( 1 );
        for ( int h = 0; h < heats; ++h )
        {
            std::vector<int> &w = m_heats[h].m_who;
            const auto        ia = std::find( w.begin(), w.end(), a ), ib = std::find( w.begin(), w.end(), b );
            if ( ia == w.end() || ib == w.end() ) continue;
            const size_t      row = static_cast<size_t>( ib - w.begin() );
            std::vector<int> &other = m_heats[( h + 1 ) % heats].m_who;
            if ( row < other.size() ) std::swap( w[row], other[row] );
            break;
        }
    }
    for ( SkimoHeatS &h : m_heats )
    {
        h.m_time.assign( h.m_who.size(), 0.0f );
        h.m_rank.assign( h.m_who.size(), 0 );
        h.m_through.assign( h.m_who.size(), ' ' );
        h.m_done = false;
    }
}

void SkimoEvent::advance()
{
    if ( m_round >= SR_OVER ) return;
    if ( !roundDone() ) return;
    judge();
    m_last = m_heats;
    m_lastRound = m_round;
    if ( m_round == SR_QUALI )
    {
        // The qualification's ranking: the best thirty go on.
        std::vector<int> order( m_field.size() );
        for ( size_t i = 0; i < order.size(); ++i ) order[i] = static_cast<int>( i );
        std::stable_sort( order.begin(), order.end(), [this]( int a, int b ) { return m_field[a].m_quali < m_field[b].m_quali; } );
        for ( size_t r = 0; r < order.size(); ++r )
        {
            m_field[order[r]].m_qualiRank = static_cast<int>( r ) + 1;
            if ( static_cast<int>( r ) >= Quarter ) m_field[order[r]].m_out = SR_QUALI;
        }
        order.resize( Quarter );
        m_round = SR_QUARTER;
        seed( order, 5 );
        return;
    }
    // Who goes on, seeded: the heat winners by time, then the seconds, then the lucky losers.
    std::vector<std::pair<int, std::pair<int, float>>> on;   // athlete, (class, time)
    for ( const SkimoHeatS &h : m_heats )
        for ( size_t k = 0; k < h.m_who.size(); ++k )
        {
            SkimoAthleteS &a = m_field[h.m_who[k]];
            a.m_place = 0;
            if ( m_round == SR_FINAL )
            {
                a.m_out = SR_FINAL;
                a.m_place = h.m_rank[k];
                continue;
            }
            if ( h.m_through[k] == ' ' )
            {
                a.m_out = m_round;
                continue;
            }
            const int cls = h.m_through[k] == 'L' ? 3 : h.m_rank[k];
            on.push_back( { h.m_who[k], { cls, h.m_time[k] } } );
        }
    if ( m_round == SR_FINAL )
    {
        m_round = SR_OVER;
        m_heats.clear();
        const std::vector<int> r = ranking();
        for ( size_t k = 0; k < r.size(); ++k ) m_field[r[k]].m_place = static_cast<int>( k ) + 1;
        return;
    }
    std::stable_sort( on.begin(), on.end(),
                      []( const auto &a, const auto &b )
                      { return a.second.first != b.second.first ? a.second.first < b.second.first : a.second.second < b.second.second; } );
    std::vector<int> order;
    for ( const auto &o : on ) order.push_back( o.first );
    ++m_round;
    seed( order, m_round == SR_SEMI ? 2 : 1 );
}

std::vector<int> SkimoEvent::ranking() const
{
    // The finalists by the final; then who went out in the semi-finals, by their place in the heat and their time;
    // the same for the quarter-finals; then the rest by the qualification.
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    auto stage = [this]( int i ) { return m_field[i].m_out < 0 ? SR_FINAL + 1 : m_field[i].m_out; };
    std::stable_sort( idx.begin(), idx.end(),
                      [&]( int a, int b )
                      {
                          const SkimoAthleteS &x = m_field[a], &y = m_field[b];
                          if ( stage( a ) != stage( b ) ) return stage( a ) > stage( b );
                          if ( stage( a ) == SR_QUALI || stage( a ) > SR_FINAL ) return x.m_quali < y.m_quali;
                          if ( x.m_heatRank != y.m_heatRank ) return x.m_heatRank < y.m_heatRank;
                          return x.m_racer.m_finish < y.m_racer.m_finish;
                      } );
    return idx;
}

PodiumS SkimoEvent::podium() const
{
    PodiumS p;
    if ( m_round < SR_OVER ) return p;
    const std::vector<int> r = ranking();
    for ( size_t k = 0; k < r.size() && p.m_count < 3; ++k )
    {
        const SkimoRacerS &a = m_field[r[k]].m_racer;
        p.m_name[p.m_count] = a.m_name;
        p.m_nation[p.m_count] = a.m_nation;
        p.m_human[p.m_count] = a.m_human;
        ++p.m_count;
    }
    return p;
}

int SkimoEvent::placeOf( int human ) const
{
    const int a = athleteOf( human );
    return a >= 0 && m_round >= SR_OVER ? m_field[a].m_place : 0;
}

}   // namespace coldgold
