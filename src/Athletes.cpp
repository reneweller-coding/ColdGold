/**
 * @file Athletes.cpp
 * @brief The invented athletes.
 * @author Rene Weller
 */
#include "Athletes.h"

#include "Rng.h"

#include <algorithm>
#include <utility>

namespace coldgold
{

namespace
{

const AthleteS Men[] = { { "Jonas Brandner", "AUT" },     { "Mika Lindqvist", "FIN" },      { "Henrik Solberg", "NOR" },
                         { "Tomasz Wielicki", "POL" },    { "Kenji Arakawa", "JPN" },       { "Luka Zupanc", "SLO" },
                         { "Felix Hartlieb", "GER" },     { "Anders Fjeldvik", "NOR" },     { "Matej Koubek", "CZE" },
                         { "Pius Gamperli", "SUI" },      { "Elias Strobl", "AUT" },        { "Dawid Maczka", "POL" },
                         { "Lorenzo Bellandi", "ITA" },   { "Mathieu Fauvel", "FRA" },      { "Erik Sandvold", "NOR" },
                         { "Oskar Lindgren", "SWE" },     { "Ruben Ackermann", "GER" },     { "Tobias Mairhofer", "AUT" },
                         { "Jakub Hrdli\xC4\x8Dka", "CZE" }, { "Aleksi Pakarinen", "FIN" }, { "Ryan Calloway", "USA" },
                         { "Marc-Andr\xC3\xA9 Tessier", "CAN" }, { "Nico Albrecht", "SUI" },  { "Valentin Riedhauser", "AUT" },
                         { "Do-yoon Kang", "KOR" },       { "Jiahao Song", "CHN" },         { "Seung-woo Choi", "KOR" },
                         { "Zihan Guo", "CHN" } };
const AthleteS Women[] = { { "Lena Brandst\xC3\xA4tter", "AUT" }, { "Aino Rautio", "FIN" },     { "Ingrid Haugen", "NOR" },
                           { "Zofia Kowalik", "POL" },      { "Yui Morikawa", "JPN" },        { "Nika Vrhovec", "SLO" },
                           { "Carina Seidl", "GER" },       { "Sigrid Aasen", "NOR" },        { "Tereza H\xC3\xA1jkov\xC3\xA1", "CZE" },
                           { "Selina Ammann", "SUI" },      { "Julia Moosbrugger", "AUT" },   { "Ewa Pawlak", "POL" },
                           { "Giulia Ferrandi", "ITA" },    { "Camille Roussel", "FRA" },     { "Maren Tveit", "NOR" },
                           { "Elin Sj\xC3\xB6" "berg", "SWE" }, { "Hanna Leitgeb", "AUT" },      { "Paula Wenzel", "GER" },
                           { "Kl\xC3\xA1ra Novotn\xC3\xA1", "CZE" }, { "Emmi Kauppinen", "FIN" }, { "Megan Whitfield", "USA" },
                           { "Sophie Laval\xC3\xA9" "e", "CAN" }, { "Ladina Caflisch", "SUI" }, { "Veronika Pichler", "AUT" },
                           { "Seo-ah Yoon", "KOR" },        { "Yutong Zhao", "CHN" },         { "Da-eun Kwon", "KOR" },
                           { "Ruoxi He", "CHN" } };
constexpr int Count = static_cast<int>( sizeof( Men ) / sizeof( Men[0] ) );   ///< athletes per list
static_assert( sizeof( Men ) == sizeof( Women ), "as many women as men" );

/** @brief A nation's strength in the sports where the nations are not alike (NationSportE's order). */
struct StrengthS
{
    const char *m_nation;      ///< three letters
    float       m_value[3];    ///< jumping, long track, short track
};

const StrengthS Strengths[] = {
    { "AUT", { 0.85f, 0.45f, 0.30f } }, { "NOR", { 0.85f, 0.75f, 0.30f } }, { "GER", { 0.80f, 0.55f, 0.40f } },
    { "SLO", { 0.80f, 0.30f, 0.25f } }, { "POL", { 0.75f, 0.60f, 0.50f } }, { "JPN", { 0.75f, 0.75f, 0.60f } },
    { "SUI", { 0.55f, 0.40f, 0.30f } }, { "FIN", { 0.55f, 0.40f, 0.30f } }, { "CZE", { 0.50f, 0.50f, 0.35f } },
    { "ITA", { 0.40f, 0.60f, 0.70f } }, { "FRA", { 0.40f, 0.45f, 0.50f } }, { "USA", { 0.40f, 0.70f, 0.60f } },
    { "CAN", { 0.35f, 0.70f, 0.80f } }, { "SWE", { 0.35f, 0.50f, 0.30f } }, { "KOR", { 0.30f, 0.70f, 0.95f } },
    { "CHN", { 0.35f, 0.70f, 0.92f } }, { "NED", { 0.30f, 0.95f, 0.80f } }, { "HUN", { 0.20f, 0.45f, 0.75f } } };

}   // namespace

namespace
{

/** @brief Made-up names of a country, to fill a team. */
struct NamePoolS
{
    const char *m_nation;      ///< three letters
    const char *m_men[5];      ///< first names
    const char *m_women[5];    ///< first names
    const char *m_last[5];     ///< family names (men)
    const char *m_lastW[5];    ///< family names (women; the same where the language does not change them)
};

const NamePoolS Pools[] = {
    { "AUT", { "Lukas", "Florian", "Stefan", "Manuel", "Daniel" }, { "Anna", "Lisa", "Katharina", "Sarah", "Theresa" },
      { "Huber", "Gruber", "Moser", "Steiner", "Hofer" }, { "Huber", "Gruber", "Moser", "Steiner", "Hofer" } },
    { "NOR", { "Magnus", "Sindre", "Johann", "Halvor", "Even" }, { "Silje", "Thea", "Maren", "Kari", "Ragnhild" },
      { "Berg", "Dahl", "Bakken", "Haugland", "Moen" }, { "Berg", "Dahl", "Bakken", "Haugland", "Moen" } },
    { "GER", { "Jonas", "Moritz", "Paul", "Leon", "Simon" }, { "Laura", "Lea", "Svenja", "Miriam", "Jana" },
      { "Wagner", "Becker", "Hoffmann", "Schuster", "Vogt" }, { "Wagner", "Becker", "Hoffmann", "Schuster", "Vogt" } },
    { "POL", { "Kamil", "Piotr", "Maciej", "Jan", "Szymon" }, { "Kinga", "Paulina", "Joanna", "Magda", "Ola" },
      { "Nowak", "Zieli\xC5\x84ski", "Kami\xC5\x84ski", "Lewandowski", "W\xC3\xB3jcik" },
      { "Nowak", "Zieli\xC5\x84ska", "Kami\xC5\x84ska", "Lewandowska", "W\xC3\xB3jcik" } },
    { "SLO", { "\xC5\xBDiga", "An\xC5\xBE" "e", "Rok", "Jure", "Timi" }, { "Ema", "Nika", "\xC5\xA0pela", "Ur\xC5\xA1" "a", "Maja" },
      { "Kranjc", "Horvat", "Kos", "Golob", "Zupan" }, { "Kranjc", "Horvat", "Kos", "Golob", "Zupan" } },
    { "JPN", { "Ryo", "Daiki", "Sota", "Haruto", "Yuma" }, { "Sara", "Yuki", "Nozomi", "Kaori", "Mei" },
      { "Sato", "Kobayashi", "Tanaka", "Watanabe", "Ito" }, { "Sato", "Kobayashi", "Tanaka", "Watanabe", "Ito" } },
    { "FIN", { "Eetu", "Juho", "Lauri", "Niko", "Ville" }, { "Emma", "Venla", "Iida", "Sanni", "Oona" },
      { "Korhonen", "Virtanen", "M\xC3\xA4kinen", "Nieminen", "Laine" }, { "Korhonen", "Virtanen", "M\xC3\xA4kinen", "Nieminen", "Laine" } },
    { "SUI", { "Gregor", "Luca", "Andri", "Kilian", "Remo" }, { "Lara", "Sina", "Nina", "Alina", "Seraina" },
      { "M\xC3\xBCller", "Schmid", "Meier", "Keller", "Weber" }, { "M\xC3\xBCller", "Schmid", "Meier", "Keller", "Weber" } },
    { "KOR", { "Min-jae", "Jun-ho", "Hyun-woo", "Sung-min", "Tae-yang" }, { "Ji-yeon", "Soo-bin", "Ha-na", "Min-seo", "Ye-jin" },
      { "Kim", "Lee", "Park", "Jung", "Han" }, { "Kim", "Lee", "Park", "Jung", "Han" } },
    { "CHN", { "Wei", "Jie", "Hao", "Bo", "Yang" }, { "Jing", "Xue", "Lin", "Na", "Yan" },
      { "Wang", "Zhang", "Liu", "Chen", "Zhou" }, { "Wang", "Zhang", "Liu", "Chen", "Zhou" } } };

}   // namespace

std::vector<std::string> teamNames( const char *nation, bool female, int n, unsigned seed )
{
    std::vector<std::string> out;
    const AthleteS          *list = female ? Women : Men;
    for ( int i = 0; i < Count && static_cast<int>( out.size() ) < n; ++i )
        if ( std::string( list[i].m_nation ) == nation ) out.push_back( list[i].m_name );
    Rng rng( seed );
    for ( const NamePoolS &p : Pools )
    {
        if ( std::string( p.m_nation ) != nation ) continue;
        for ( int guard = 0; static_cast<int>( out.size() ) < n && guard < 50; ++guard )
        {
            const std::string name = std::string( female ? p.m_women[rng.below( 5 )] : p.m_men[rng.below( 5 )] ) + " " +
                                     ( female ? p.m_lastW[rng.below( 5 )] : p.m_last[rng.below( 5 )] );
            if ( std::find( out.begin(), out.end(), name ) == out.end() ) out.push_back( name );
        }
    }
    while ( static_cast<int>( out.size() ) < n ) out.push_back( std::string( nation ) + " " + std::to_string( out.size() + 1 ) );
    return out;
}

float nationStrength( const std::string &nation, NationSportE sport )
{
    for ( const StrengthS &s : Strengths )
        if ( nation == s.m_nation ) return s.m_value[std::clamp( static_cast<int>( sport ), 0, 2 )];
    return 0.5f;
}

namespace
{

/**
 * @param[in] nation  three letters
 * @param[in] sport   the sport
 * @param[in,out] rng the chance
 * @return the nation's strength with the athlete's form of the season: a spread of a quarter, so a nation 0.3 behind is
 *         ahead now and then
 */
float formOf( const std::string &nation, NationSportE sport, Rng &rng )
{
    return nationStrength( nation, sport ) + rng.normal() * 0.25f;
}

}   // namespace

void orderByNation( std::vector<AthleteS> &field, NationSportE sport, unsigned seed )
{
    Rng                                    rng( seed * 2654435761u + 97u );
    std::vector<std::pair<float, AthleteS>> keyed;
    for ( const AthleteS &a : field ) keyed.push_back( { formOf( a.m_nation, sport, rng ), a } );
    std::stable_sort( keyed.begin(), keyed.end(), []( const auto &a, const auto &b ) { return a.first > b.first; } );
    for ( size_t i = 0; i < field.size(); ++i ) field[i] = keyed[i].second;
}

void orderNations( std::vector<std::string> &nations, NationSportE sport, unsigned seed )
{
    Rng                                       rng( seed * 2654435761u + 89u );
    std::vector<std::pair<float, std::string>> keyed;
    for ( const std::string &n : nations ) keyed.push_back( { formOf( n, sport, rng ), n } );
    std::stable_sort( keyed.begin(), keyed.end(), []( const auto &a, const auto &b ) { return a.first > b.first; } );
    for ( size_t i = 0; i < nations.size(); ++i ) nations[i] = keyed[i].second;
}

std::vector<AthleteS> pickAthletes( bool female, int n, unsigned seed )
{
    const AthleteS  *list = female ? Women : Men;
    std::vector<int> order( Count );
    for ( int i = 0; i < Count; ++i ) order[i] = i;
    Rng rng( seed );
    for ( int i = Count - 1; i > 0; --i ) std::swap( order[i], order[rng.below( i + 1 )] );
    std::vector<AthleteS> out;
    for ( int i = 0; i < std::min( n, Count ); ++i ) out.push_back( list[order[i]] );
    return out;
}

}   // namespace coldgold
