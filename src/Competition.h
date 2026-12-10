/**
 * @file Competition.h
 * @brief A competition: two rounds on one hill against a field of computer jumpers (invented names), the standings.
 * @author Rene Weller
 */
#pragma once

#include "Hill.h"
#include "Jumper.h"
#include "Race.h"
#include "Scoring.h"

#include <string>
#include <vector>

namespace coldgold
{

constexpr int Rounds = 2;   ///< rounds of a competition

/** @brief One jumper of the field. */
struct CompetitorS
{
    std::string m_name;                    ///< shown name
    std::string m_nation;                  ///< three letters
    float       m_skill = 0.0f;            ///< computer jumpers: 0..1
    int         m_human = -1;              ///< a player (0, 1), -1 the computer
    bool        m_done[Rounds] = {};       ///< jumped in the round
    float       m_distance[Rounds] = {};   ///< distance per round
    float       m_points[Rounds] = {};     ///< points per round
    bool        m_fell[Rounds] = {};       ///< fell in the round
    int         m_team = -1;               ///< team competition: the team's index (-1: none)
};

/** @brief The competition. */
class Competition
{
public:
    /**
     * @brief A new competition.
     * @param[in] diff    the difficulty (how strong the field is)
     * @param[in] female  a women's competition
     * @param[in] seed    who is in the field
     * @param[in] humans  one or two players
     */
    void start( int diff, bool female, unsigned seed, int humans = 1, int rounds = Rounds );

    /**
     * @brief A new team competition: eight nations with four jumpers each; the players' team is Germany.
     * @param[in] diff    the difficulty (how strong the field is)
     * @param[in] female  a women's competition
     * @param[in] seed    who is in the field
     * @param[in] humans  how many of the players' team the players jump (1 to 4)
     */
    void startTeams( int diff, bool female, unsigned seed, int humans );

    /** @return a team competition */
    bool teams() const { return m_teams; }

    /** @return how many teams */
    int teamCount() const { return m_teams ? TeamCount : 0; }

    /**
     * @param[in] team  its index
     * @return its three letters
     */
    const char *teamNation( int team ) const;

    /**
     * @param[in] team  its index
     * @return its points so far
     */
    float teamTotal( int team ) const;

    /** @return the teams' indices, best first */
    std::vector<int> teamStandings() const;

    /** @return the players' team's index */
    int playersTeam() const { return PlayersTeam; }

    /**
     * @brief The computer jumpers' jumps of the current round.
     * @param[in] hill  the hill
     * @param[in] diff  the difficulty
     */
    void jumpOthers( const Hill &hill, int diff );

    /**
     * @brief The player's jump of the current round.
     * @param[in] report  the jump
     * @param[in] score   its points
     */
    void playerJumped( const JumpReportS &report, const ScoreS &score, int human = 0 );

    /** @brief On to the next round (after the last: finished). */
    void nextRound() { ++m_round; }

    /** @return the current round (0-based; Rounds when finished) */
    int round() const { return m_round; }

    /** @return all rounds are done */
    bool finished() const { return m_round >= m_rounds; }

    /** @return the field */
    const std::vector<CompetitorS> &field() const { return m_field; }

    /**
     * @brief A jumper's points so far.
     * @param[in] i  index into the field
     * @return points
     */
    float total( int i ) const;

    /** @return the field's indices, best first */
    std::vector<int> standings() const;
    /** @return the first three (after the last round) */
    PodiumS podium() const;

    /** @return the player's place (1-based) */
    int playerPlace( int human = 0 ) const;

    /** @return the longest standing jump of the current round so far (0: none) */
    float leaderDistance() const;

private:
    static constexpr int TeamCount = 8;     ///< nations in a team competition
    static constexpr int PlayersTeam = 2;   ///< the players' nation among them (Germany)
    std::vector<CompetitorS> m_field;       ///< everybody
    bool                     m_teams = false;   ///< a team competition
    int                      m_rounds = Rounds; ///< rounds of this one (the Nordic combined jumps once)
    int                      m_round = 0;   ///< current round
    unsigned                 m_seed = 1;    ///< for the wind and the judges
};

}   // namespace coldgold
