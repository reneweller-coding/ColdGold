/**
 * @file Athletes.cpp
 * @brief The invented athletes.
 * @author Rene Weller
 */
#include "Athletes.h"

#include "Rng.h"

#include <algorithm>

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
                         { "Marc-Andr\xC3\xA9 Tessier", "CAN" }, { "Nico Albrecht", "SUI" },  { "Valentin Riedhauser", "AUT" } };
const AthleteS Women[] = { { "Lena Brandst\xC3\xA4tter", "AUT" }, { "Aino Rautio", "FIN" },     { "Ingrid Haugen", "NOR" },
                           { "Zofia Kowalik", "POL" },      { "Yui Morikawa", "JPN" },        { "Nika Vrhovec", "SLO" },
                           { "Carina Seidl", "GER" },       { "Sigrid Aasen", "NOR" },        { "Tereza H\xC3\xA1jkov\xC3\xA1", "CZE" },
                           { "Selina Ammann", "SUI" },      { "Julia Moosbrugger", "AUT" },   { "Ewa Pawlak", "POL" },
                           { "Giulia Ferrandi", "ITA" },    { "Camille Roussel", "FRA" },     { "Maren Tveit", "NOR" },
                           { "Elin Sj\xC3\xB6" "berg", "SWE" }, { "Hanna Leitgeb", "AUT" },      { "Paula Wenzel", "GER" },
                           { "Kl\xC3\xA1ra Novotn\xC3\xA1", "CZE" }, { "Emmi Kauppinen", "FIN" }, { "Megan Whitfield", "USA" },
                           { "Sophie Laval\xC3\xA9" "e", "CAN" }, { "Ladina Caflisch", "SUI" }, { "Veronika Pichler", "AUT" } };
constexpr int Count = 24;   ///< athletes per list

}   // namespace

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
