/**
 * @file FreestyleEvent.h
 * @brief A judged freestyle competition in rounds, as at the Olympics: a qualification and finals whose scores start
 *        anew, the best of each round going on to the next. Aerials: the qualification (two jumps, the better counts),
 *        final 1 (twelve, one jump), final 2 (six, one jump). Moguls: the qualification, final 1 (twenty), final 2
 *        (twelve), final 3 (six), one run each.
 *
 * The computer athletes score their round as it opens (a statistical jump or run of their level, given by the
 * discipline), so the line to beat stands when the players go. One or two players take their turns (hot seat); a
 * player who misses the cut watches the rest decided at once.
 *
 * @author Rene Weller
 */
#pragma once

#include "Race.h"
#include "Rng.h"
#include "Ui.h"

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

constexpr int FsMaxRounds = 4;     ///< rounds at most (moguls: the qualification and three finals)
constexpr int FsMaxAttempts = 2;   ///< attempts in a round at most (the aerials' qualification: two jumps)

/** @brief One round of the competition. */
struct FsRoundS
{
    const char *m_nameDe = "";   ///< its name, German
    const char *m_nameEn = "";   ///< its name, English
    int         m_attempts = 1;  ///< jumps or runs each; the best counts
    int         m_starters = 0;  ///< how many start in it (0: the whole field)
};

/** @brief One athlete of the field. */
struct FsAthleteS
{
    std::string m_name;                                  ///< shown name
    std::string m_nation;                                ///< three letters ("" for the players)
    int         m_human = -1;                            ///< -1 the computer, else the player (0, 1)
    float       m_level = 0.9f;                          ///< computer: how good (0.5 .. 1.05)
    float       m_score[FsMaxRounds][FsMaxAttempts];     ///< points per round and attempt (below 0: not yet)
    std::string m_what[FsMaxRounds][FsMaxAttempts];      ///< what was shown (the trick, the jumps of a run)
    int         m_last = 0;                              ///< the last round it started in
};

/**
 * @brief A computer athlete's attempt.
 * @param[in]  a      the athlete
 * @param[in]  round  the round (the finals ask for more)
 * @param[in]  rng    the day's luck
 * @param[out] what   what it showed
 * @return its points
 */
using FsComputerF = std::function<float( const FsAthleteS &a, int round, Rng &rng, std::string &what )>;

/** @brief The competition. */
class FreestyleEvent
{
public:
    /**
     * @brief A new competition.
     * @param[in] rounds      the format
     * @param[in] field       how many athletes in all (players included, at most 24)
     * @param[in] humans      1 or 2 players
     * @param[in] female      women's or men's field
     * @param[in] difficulty  0 easy .. 2 hard: the field's strength
     * @param[in] seed        the field and its form
     * @param[in] computer    the computer athletes' attempts
     */
    void start( const std::vector<FsRoundS> &rounds, int field, int humans, bool female, int difficulty, unsigned seed,
                FsComputerF computer );

    /** @return how many rounds */
    int rounds() const { return static_cast<int>( m_rounds.size() ); }
    /** @return the round on now (rounds() when finished) */
    int round() const { return m_round; }
    /** @return the attempt on now in the round */
    int attempt() const { return m_attempt; }
    /** @return everything is decided */
    bool finished() const { return m_round >= rounds(); }
    /** @return the player whose turn it is (-1: none) */
    int humanUp() const;
    /** @return how many players */
    int humans() const { return m_humans; }
    /**
     * @param[in] r  a round
     * @return its format
     */
    const FsRoundS &spec( int r ) const { return m_rounds[std::clamp( r, 0, rounds() - 1 )]; }
    /**
     * @param[in] r  a round
     * @return its name ("Qualifikation", "Finale 2", "Final 2")
     */
    std::string roundName( int r ) const;

    /**
     * @brief The player up has done his attempt.
     * @param[in] score  points (0 for a fall that scored nothing)
     * @param[in] what   what he showed
     */
    void humanScored( float score, const std::string &what );

    /** @return the field */
    const std::vector<FsAthleteS> &field() const { return m_field; }
    /**
     * @param[in] i  athlete
     * @param[in] r  round
     * @return the better of its attempts there (below 0: none yet)
     */
    float best( int i, int r ) const;
    /**
     * @param[in] r  a round
     * @return those who start in it, best first (those still to go last)
     */
    std::vector<int> standings( int r ) const;
    /** @return everybody by the final places (the last round each reached first, then the points there) */
    std::vector<int> finalOrder() const;
    /**
     * @param[in] human  a player
     * @return his athlete
     */
    int athleteOf( int human ) const;
    /**
     * @param[in] human  a player
     * @return his place: final once finished, else in the round on now among those who scored (0: none)
     */
    int place( int human ) const;
    /**
     * @param[in] human  a player
     * @return he is out (missed a cut) or the competition is over
     */
    bool out( int human ) const;
    /**
     * @param[in] r  a round
     * @return the score of the last place that goes on from it (0: the last round, or not enough scores yet)
     */
    float cutLine( int r ) const;
    /** @return the leader's points in the round on now (0 none) */
    float leader() const;
    /** @return the first three (once finished) */
    PodiumS podium() const;
    /**
     * @param[in] r  a round
     * @return how many go on from it (0: the last)
     */
    int advancing( int r ) const { return r + 1 < rounds() ? m_rounds[r + 1].m_starters : 0; }

    /**
     * @brief A round's standings as a table, the cut marked.
     * @param[in] ui     text
     * @param[in] area   where
     * @param[in] r      the round (rounds(): the final result)
     * @param[in] title  above it
     */
    void draw( const Ui &ui, Rectangle area, int r, const std::string &title ) const;

private:
    std::vector<FsRoundS>   m_rounds;        ///< the format
    std::vector<FsAthleteS> m_field;         ///< everybody
    std::vector<int>        m_in[FsMaxRounds];   ///< who starts in each round
    std::vector<int>        m_turns;         ///< the players' turns still to go in this round: athlete * 2 + attempt
    int                     m_round = 0;     ///< the round on now
    int                     m_attempt = 0;   ///< the attempt on now
    int                     m_humans = 1;    ///< players
    FsComputerF             m_computer;      ///< the computer athletes' attempts
    Rng                     m_rng{ 1 };      ///< the day's luck

    /** @brief Opens the round on now: the computer athletes do their attempts, the players line up. */
    void openRound();
    /** @brief Closes the round on now: the best go on; without a player left, the rest is decided at once. */
    void closeRound();
};

}   // namespace coldgold
