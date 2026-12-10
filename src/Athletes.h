/**
 * @file Athletes.h
 * @brief The invented athletes of the computer fields (names and nations made up for the game).
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <vector>

namespace coldgold
{

/** @brief An invented athlete. */
struct AthleteS
{
    const char *m_name;     ///< shown name
    const char *m_nation;   ///< three letters
};

/**
 * @brief Picks a field.
 * @param[in] female  women or men
 * @param[in] n       how many (at most 24)
 * @param[in] seed    who and in which order
 * @return the athletes, all different
 */
std::vector<AthleteS> pickAthletes( bool female, int n, unsigned seed );

/**
 * @brief A nation's team: its athletes of the lists first, then made-up names of the country.
 * @param[in] nation  three letters (AUT, NOR, GER, POL, SLO, JPN, FIN, SUI)
 * @param[in] female  women
 * @param[in] n       how many
 * @param[in] seed    which
 * @return the names
 */
std::vector<std::string> teamNames( const char *nation, bool female, int n, unsigned seed );

}   // namespace coldgold
