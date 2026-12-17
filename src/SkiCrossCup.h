/**
 * @file SkiCrossCup.h
 * @brief A ski cross competition as in the World Cup: a field of 32 seeded into eight heats of four, the best two of
 *        each heat on into the quarter-finals, the semi-finals, the final; the semi-finals' third and fourth race a
 *        small final for the places 5 to 8; the others are placed by the round they went out in and their time.
 * @author Rene Weller
 */
#pragma once

#include "Race.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief One racer of the field. */
struct SxEntryS
{
    std::string m_name;             ///< shown name
    std::string m_nation;           ///< three letters ("" for the players)
    int         m_human = -1;       ///< a player (0 .. 3), else the computer
    float       m_skill = 0.7f;     ///< the computer's skill (0 .. 1)
    int         m_seed = 0;         ///< its seed (1 .. 32)
    int         m_place = 0;        ///< its final place (0: not yet)
    int         m_out = -1;         ///< the round it went out in (-1: still in)
    float       m_outTime = 0.0f;   ///< its time in that heat (s; 999 not over the line)
    float       m_best = 0.0f;      ///< its fastest heat (s; 0 none)
};

/** @brief One heat of four. */
struct SxHeatS
{
    int   m_round = 0;                         ///< the round (0 the 1/8 finals .. 3 the finals)
    int   m_index = 0;                         ///< the heat in its round
    int   m_entries[4] = { -1, -1, -1, -1 };   ///< the field's racers in their gates (left to right)
    int   m_order[4] = { -1, -1, -1, -1 };     ///< ... by place once raced
    float m_times[4] = {};                     ///< their times by place (s; below 0 not over the line)
    bool  m_done = false;                      ///< raced
};

/** @brief A nation's team in the team format: its skiers' places from the heats, scored in World Cup points. */
struct SxTeamS
{
    std::string m_nation;      ///< three letters
    int         m_points = 0;  ///< the sum of its skiers' points (100 for a win ... 1 for 30th)
    int         m_members = 0; ///< skiers
    int         m_bestPlace = 99;   ///< its best skier's place
    bool        m_human = false;    ///< a player skis for it
};

/** @brief The competition. */
class SxCup
{
public:
    static constexpr int Field = 32;   ///< racers
    static constexpr int Rounds = 4;   ///< the 1/8 finals, the quarter-finals, the semi-finals, the finals

    /**
     * @brief A new competition: the field named and seeded, the first round's heats.
     * @param[in] humans      1 to 4 players (all in the same heat)
     * @param[in] female      women's or men's field
     * @param[in] difficulty  0 easy .. 2 hard (the field's strength)
     * @param[in] seed        the field and its seeding
     * @param[in] team        the team format: the field is made of nations' teams of three (the players and their
     *                        computer team mates ski for one of them); the same heats, and a team ranking on top
     */
    void start( int humans, bool female, int difficulty, unsigned seed, bool team = false );

    /** @return the team format */
    bool team() const { return m_team; }
    /** @return the nation the players ski for in the team format */
    static const char *humanNation() { return "GER"; }
    /**
     * @param[in] place  a final place (1 ..)
     * @return the World Cup points for it
     */
    static int points( int place );
    /** @return the teams by points once the competition is over (the nations with at least two skiers) */
    std::vector<SxTeamS> teams() const;

    /** @return the field */
    const std::vector<SxEntryS> &field() const { return m_field; }
    /** @return the round on now (Rounds when over) */
    int round() const { return m_round; }
    /**
     * @param[in] round  a round
     * @return how many heats it has
     */
    static int heats( int round ) { return round == 0 ? 8 : round == 1 ? 4 : 2; }
    /**
     * @param[in] round  a round
     * @param[in] i      a heat of it
     * @return the heat
     */
    const SxHeatS &heat( int round, int i ) const { return m_heats[round][i]; }
    /** @return the heat with a player in the round on now (-1: none) */
    int humanHeat() const;
    /**
     * @param[in] human  a player
     * @return still in the competition
     */
    bool humanIn( int human ) const;

    /**
     * @brief A heat of the round on now has been raced.
     * @param[in] i      the heat
     * @param[in] order  its gates (0 .. 3) by place
     * @param[in] times  their times by place (s; below 0 not over the line)
     */
    void result( int i, const int order[4], const float times[4] );

    /** @return every heat of the round on now is raced */
    bool roundDone() const;
    /** @brief On to the next round: its heats from this round's results (after the finals: the places). */
    void advance();
    /** @return the competition is over: every place given */
    bool over() const { return m_round >= Rounds; }
    /**
     * @param[in] human  a player
     * @return his final place (0: not yet)
     */
    int place( int human ) const;
    /** @return the first three (once over) */
    PodiumS podium() const;
    /** @return the field by place (once over) */
    std::vector<int> ranking() const;
    /** @return how many players */
    int humans() const { return m_humans; }

    /**
     * @param[in] round  a round
     * @param[in] heat   a heat of it
     * @return its name ("Achtelfinale 3", "Kleines Finale", "Finale")
     */
    static std::string heatName( int round, int heat );
    /**
     * @param[in] round  a round
     * @return its name
     */
    static std::string roundName( int round );

private:
    std::vector<SxEntryS> m_field;           ///< everybody
    std::vector<SxHeatS>  m_heats[Rounds];   ///< every round's heats
    int                   m_round = 0;       ///< the round on now
    int                   m_humans = 1;      ///< players
    bool                  m_team = false;    ///< the team format

    /**
     * @brief Places the racers a round has put out.
     * @param[in] round  the round
     * @param[in] from   the best place left for them
     */
    void placeOut( int round, int from );
};

}   // namespace coldgold
