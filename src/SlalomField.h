/**
 * @file SlalomField.h
 * @brief A World Cup slalom's field: about thirty computer racers and the players, two runs, the times of both added.
 *        The first run goes by the start numbers (the best seven first), the second in the reverse order of the
 *        first run's best thirty: the thirtieth starts first, the leader last. Who is out in the first run or not
 *        among its best thirty does not start again.
 *
 * The computer racers' times come from the computer's clean run on each course setting (see Race.h): each racer has
 * a level by the difficulty and the form of the day; some go out. They race when their turn in the start list comes,
 * so the leader's time stands when a player starts.
 *
 * @author Rene Weller
 */
#pragma once

#include "Race.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief One racer of the field. */
struct EntrantS
{
    std::string m_name;                ///< shown name
    std::string m_nation;              ///< three letters ("" for the players)
    int         m_human = -1;          ///< -1 the computer, else the player (0, 1)
    float       m_level = 1.0f;        ///< computer: its time over the reference
    int         m_bib = 0;             ///< start number
    float       m_runs[2] = {};        ///< each run's time (s; 0 not yet, below 0 out or not started)
    float       m_splits[2][2] = {};   ///< each run's intermediate times (s)
    bool        m_qualified = true;    ///< among the first run's best thirty (starts in the second)
};

/** @brief The field and its two runs. */
class SlalomField
{
public:
    /** @brief How many computer racers. */
    static constexpr int Others = 30;
    /** @brief How many start in the second run. */
    static constexpr int Second = 30;

    /**
     * @brief A new race: the field, its start list, the computers before the first player raced.
     * @param[in] reference   the computer's clean run on each course setting (s)
     * @param[in] splits      ... its intermediate times
     * @param[in] difficulty  0 easy .. 2 hard (the field's strength)
     * @param[in] humans      1 or 2 players
     * @param[in] female      women's or men's field
     * @param[in] seed        the field, its form, who goes out
     */
    void start( const float reference[2], const float splits[2][2], int difficulty, int humans, bool female,
                unsigned seed );

    /** @return the run on now (0, 1; 2 when over) */
    int run() const { return m_run; }
    /** @return both runs are over */
    bool finished() const { return m_run >= 2; }
    /** @return everybody of this run's start list is down */
    bool runOver() const { return m_at >= static_cast<int>( m_order.size() ); }
    /** @return this run's start list (racers) */
    const std::vector<int> &order() const { return m_order; }
    /** @return who is up in it */
    int at() const { return m_at; }
    /** @return the player up (-1: none; the run is over) */
    int humanUp() const;
    /**
     * @param[in] human  a player
     * @return his place in this run's start list (1-based; 0 he does not start)
     */
    int startPosition( int human ) const;

    /**
     * @brief The player up is down; the computers after him race until the next player or the run's end.
     * @param[in] time    seconds (0 or less: out)
     * @param[in] splits  his intermediate times
     */
    void humanFinished( float time, const float splits[2] );

    /** @brief The next run: the second one's start list from the first one's best thirty (or the race is over). */
    void nextRun();

    /** @return everybody */
    const std::vector<EntrantS> &field() const { return m_field; }
    /**
     * @param[in] i  a racer
     * @return his time so far: the first run, after the second both together (below 0: out; 0 not yet)
     */
    float total( int i ) const;
    /** @return the field, best first (more runs before fewer, then by time; the out and those to come last) */
    std::vector<int> standings() const;
    /**
     * @param[in] human  a player
     * @return his place (1-based; 0 out or not down)
     */
    int place( int human ) const;
    /**
     * @param[in] human  a player
     * @return his racer
     */
    int racerOf( int human ) const;
    /**
     * @param[out] who  the leader (-1 none)
     * @return his time in this run's reckoning (the first run's, or both together; 0 none)
     */
    float leader( int *who = nullptr ) const;
    /** @return the first three (once over; the out get no place) */
    PodiumS podium() const;

    /**
     * @brief The standings as a table: place, name, nation, both runs, the total and the gap.
     * @param[in] ui     text
     * @param[in] area   where
     * @param[in] title  above it
     */
    void draw( const Ui &ui, Rectangle area, const std::string &title ) const;

private:
    std::vector<EntrantS> m_field;                       ///< everybody
    std::vector<int>      m_order;                       ///< this run's start list
    int                   m_run = 0;                     ///< the run on now
    int                   m_at = 0;                      ///< who is up in the start list
    int                   m_humans = 1;                  ///< players
    float                 m_ref[2] = { 50.0f, 50.0f };   ///< the computer's clean runs
    float                 m_refSplits[2][2] = {};        ///< ... their intermediate times
    unsigned              m_seed = 1;                    ///< randomness

    /** @brief The computers race until a player is up or the run is over. */
    void advance();
    /**
     * @param[in] i    a racer
     * @param[in] run  a run
     * @return he has finished it
     */
    bool down( int i, int run ) const { return m_field[i].m_runs[run] > 0.0f; }
};

}   // namespace coldgold
