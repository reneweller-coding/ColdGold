/**
 * @file SkimoEvent.h
 * @brief The sprint's format, as in the World Cup: a qualification against the clock, one racer at a time; the best
 *        thirty in five quarter-finals of six; the best two of each heat and the two fastest of the rest (the lucky
 *        losers) in two semi-finals; again the best two and two lucky losers in the final. The results and the podium.
 * @author Rene Weller
 */
#pragma once

#include "Race.h"
#include "SkimoRacer.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The rounds. */
enum SkimoRoundE : int
{
    SR_QUALI = 0,   ///< the qualification
    SR_QUARTER,     ///< the quarter-finals
    SR_SEMI,        ///< the semi-finals
    SR_FINAL,       ///< the final
    SR_OVER         ///< all done
};

/** @brief An athlete of the field. */
struct SkimoAthleteS
{
    SkimoRacerS m_racer;            ///< who it is and how it races
    float       m_quali = 0.0f;     ///< its qualification time (s)
    int         m_qualiRank = 0;    ///< ... its rank there (1-based)
    int         m_out = -1;         ///< the round it went out in (SkimoRoundE; SR_FINAL for the finalists, -1 still in)
    int         m_heatRank = 0;     ///< its place in the last heat it raced (1-based)
    int         m_place = 0;        ///< its place in the end (1-based)
};

/** @brief A heat of a round: who, their times, their places, who goes on. */
struct SkimoHeatS
{
    std::vector<int>   m_who;      ///< athletes, by start lane
    std::vector<float> m_time;     ///< their times (0 not yet)
    std::vector<int>   m_rank;     ///< their places in the heat (1-based; 0 not yet)
    std::vector<char>  m_through;  ///< 'Q' the best two, 'L' a lucky loser, ' ' out
    bool               m_done = false;   ///< raced
};

/** @brief The event. */
class SkimoEvent
{
public:
    /** @brief How many race in the qualification. */
    static constexpr int Field = 36;
    /** @brief ... in the quarter-finals. */
    static constexpr int Quarter = 30;

    /**
     * @brief A new event: the field, its strength by the difficulty, the computer's qualification raced.
     * @param[in] course      the course
     * @param[in] rules       the rules
     * @param[in] difficulty  0 easy .. 2 hard
     * @param[in] humans      1 or 2 players
     * @param[in] female      the women's field
     * @param[in] seed        the field and its form
     */
    void start( const SkimoCourse &course, const SkimoRulesS &rules, int difficulty, int humans, bool female, unsigned seed );

    /** @return the round on now */
    int round() const { return m_round; }
    /** @return everybody */
    const std::vector<SkimoAthleteS> &field() const { return m_field; }
    /** @return everybody */
    std::vector<SkimoAthleteS> &field() { return m_field; }
    /** @return the heats of the round now (the qualification: one per player) */
    const std::vector<SkimoHeatS> &heats() const { return m_heats; }
    /** @return the heats of the last round raced */
    const std::vector<SkimoHeatS> &lastHeats() const { return m_last; }
    /** @return the round of lastHeats() */
    int lastRound() const { return m_lastRound; }
    /**
     * @param[in] human  a player
     * @return his athlete
     */
    int athleteOf( int human ) const;
    /**
     * @param[in] human  a player
     * @return the heat he races in this round (-1: none, he is out)
     */
    int heatOf( int human ) const;
    /** @return the heats of this round still to be raced by the players, in order */
    std::vector<int> humanHeats() const;

    /**
     * @brief A heat's result.
     * @param[in] heat   the heat
     * @param[in] times  the times by the heat's lanes (s, penalties in)
     */
    void result( int heat, const std::vector<float> &times );

    /**
     * @brief The heats without a player raced by the computer.
     */
    void raceOthers();

    /** @return every heat of the round is done */
    bool roundDone() const;

    /** @brief On to the next round: who goes through, the new heats (or the final results). */
    void advance();

    /** @return the final ranking (athletes, best first; valid once over) */
    std::vector<int> ranking() const;

    /** @return the first three */
    PodiumS podium() const;

    /**
     * @param[in] human  a player
     * @return his place in the end (0 not yet)
     */
    int placeOf( int human ) const;

    /**
     * @param[in] round  a round
     * @return its name ("Qualifikation", "Viertelfinale" ...)
     */
    static std::string roundName( int round );

    /**
     * @brief A heat raced by the computer alone, without drawing (the checks, the others' heats).
     * @param[in] who  the athletes
     * @return their times by lane
     */
    std::vector<float> simulate( const std::vector<int> &who ) const;

    /**
     * @param[in] heat  a heat of the round now
     * @return its racers set for the start (lanes, the players marked)
     */
    std::vector<SkimoRacerS> racersOf( int heat ) const;

private:
    const SkimoCourse         *m_course = nullptr;   ///< the course
    SkimoRulesS                m_rules;              ///< the rules
    std::vector<SkimoAthleteS> m_field;              ///< everybody
    std::vector<SkimoHeatS>    m_heats;              ///< the round's heats
    std::vector<SkimoHeatS>    m_last;               ///< the last round's
    int                        m_round = SR_QUALI;   ///< the round on
    int                        m_lastRound = -1;     ///< the round of m_last
    int                        m_humans = 1;         ///< players
    unsigned                   m_seed = 1;           ///< randomness

    /**
     * @brief The heats of a round from a seeded order: in snake order, the players kept apart.
     * @param[in] order  the athletes, best seed first
     * @param[in] heats  how many heats
     */
    void seed( const std::vector<int> &order, int heats );
    /** @brief Places within each heat; who goes through. */
    void judge();
};

}   // namespace coldgold
