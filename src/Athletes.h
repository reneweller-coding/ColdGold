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

/** @brief The sports in which the nations are not alike: some are at home at the top, others rarely get there. */
enum class NationSportE : int
{
    JUMPING = 0,       ///< ski jumping
    LONG_TRACK = 1,    ///< speed skating
    SHORT_TRACK = 2    ///< short track
};

/**
 * @brief Picks a field.
 * @param[in] female  women or men
 * @param[in] n       how many (at most 28)
 * @param[in] seed    who and in which order
 * @return the athletes, all different
 */
std::vector<AthleteS> pickAthletes( bool female, int n, unsigned seed );

/**
 * @param[in] nation  three letters
 * @param[in] sport   the sport
 * @return how strong the nation is in it: 1 the world's best (the Dutch on the long track, the Koreans and the Chinese in
 *         short track, the Austrians and the Norwegians on the hills), 0.5 a nation of the middle, lower the rarely seen
 */
float nationStrength( const std::string &nation, NationSportE sport );

/**
 * @brief Orders a field the strongest first by its nations' strength in a sport, with a fair share of chance: an
 *        athlete of a strong nation is often ahead of one of a weak nation, not always.
 * @param[in,out] field  the athletes
 * @param[in]     sport  the sport
 * @param[in]     seed   the chance's
 */
void orderByNation( std::vector<AthleteS> &field, NationSportE sport, unsigned seed );

/**
 * @brief orderByNation() for nations alone (the teams of a team event).
 * @param[in,out] nations  three letters each
 * @param[in]     sport    the sport
 * @param[in]     seed     the chance's
 */
void orderNations( std::vector<std::string> &nations, NationSportE sport, unsigned seed );

/**
 * @brief A nation's team: its athletes of the lists first, then made-up names of the country.
 * @param[in] nation  three letters (AUT, NOR, GER, POL, SLO, JPN, FIN, SUI, KOR, CHN)
 * @param[in] female  women
 * @param[in] n       how many
 * @param[in] seed    which
 * @return the names
 */
std::vector<std::string> teamNames( const char *nation, bool female, int n, unsigned seed );

}   // namespace coldgold
