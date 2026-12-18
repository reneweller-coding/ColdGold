/**
 * @file Race.h
 * @brief A race against the clock with a computer field: one or two runs, one or two players taking turns (hot seat),
 *        the standings with medals. The downhill, the giant slalom, bobsleigh, skeleton and biathlon use it.
 *
 * The computer racers' times come from the course's reference time (the computer's own clean run, simulated): each
 * racer has a level (a few percent slower or faster, by the difficulty) and the form of the day. They race a run
 * before the players do, so the times to beat stand when the player starts.
 *
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

constexpr int MaxRuns = 2;   ///< runs of a race at most

/** @brief The first three of a competition (the winter games' medals). */
struct PodiumS
{
    std::string m_name[3];                 ///< shown names
    std::string m_nation[3];               ///< three letters ("" for the players)
    int         m_human[3] = { -1, -1, -1 };   ///< a player (0, 1), -1 the computer
    int         m_count = 0;               ///< how many places are given
};

/** @brief One racer. */
struct RacerS
{
    std::string m_name;                ///< shown name
    std::string m_nation;              ///< three letters ("" for the players)
    int         m_human = -1;          ///< -1 the computer, else the player (0, 1)
    float       m_level = 1.0f;        ///< computer: its time over the reference
    float       m_runs[MaxRuns] = {};  ///< each run's time (s; 0 not yet, below 0 out)
    int         m_misses = -1;         ///< biathlon: missed shots (-1: no shooting)
    float       m_delay = 0.0f;        ///< a pursuit: seconds behind the leader at the start (in the total)
};

/** @brief The race. */
class Race
{
public:
    /**
     * @brief A new race.
     * @param[in] runs        1 or 2
     * @param[in] reference   the computer's clean run (s)
     * @param[in] difficulty  0 easy .. 2 hard (the field's strength)
     * @param[in] humans      1 or 2 players
     * @param[in] female      women's or men's field
     * @param[in] seed        the field and its form
     */
    void start( int runs, float reference, int difficulty, int humans, bool female, unsigned seed );

    /**
     * @brief Biathlon (call before start()): the computer racers shoot too; every miss costs a penalty loop.
     * @param[in] shots     shots per race
     * @param[in] missCost  seconds a penalty loop takes
     */
    void enableShooting( int shots, float missCost )
    {
        m_shots = shots;
        m_missCost = missCost;
    }

    /**
     * @brief The computer's entries race as pairs (the doubles luge, the team sprint; call after start()): each takes a
     *        team mate, of its own nation where the names have one, and shows both surnames ("Berger / Lindner").
     * @param[in] female  women's or men's field
     */
    void pairNames( bool female );

    /**
     * @brief The misses of the player up (before humanFinished()).
     * @param[in] misses  missed shots
     */
    void humanMisses( int misses );

    /**
     * @brief Makes it a pursuit (after start()): the computer racers' names from the jumping, everyone's start
     *        delay, which the totals include.
     * @param[in] names        the computer racers' names
     * @param[in] nations      their three letters
     * @param[in] delays       their delays (s)
     * @param[in] humanDelays  the players' delays (s)
     */
    void setPursuit( const std::vector<std::string> &names, const std::vector<std::string> &nations, const std::vector<float> &delays,
                     const std::vector<float> &humanDelays );

    /** @return runs of the race */
    int runs() const { return m_runs; }
    /** @return the run on now (runs() when finished) */
    int run() const { return m_run; }
    /** @return how many players */
    int humans() const { return m_humans; }
    /** @return the player whose turn it is (0, 1) */
    int humanUp() const { return m_up; }
    /** @return all runs are done */
    bool finished() const { return m_run >= m_runs; }
    /** @return a run is half done: the other player is still to go */
    bool turnOver() const { return m_up != 0; }

    /**
     * @brief The player up has finished the run.
     * @param[in] time  seconds (0 or less: out)
     */
    void humanFinished( float time );

    /** @return the field */
    const std::vector<RacerS> &field() const { return m_field; }
    /**
     * @return the runs the standings count: those the players have run (the computers race a run ahead of them)
     */
    int counted() const { return finished() ? m_runs : ( m_up == 0 ? m_run : m_run + 1 ); }
    /**
     * @param[in] i  racer
     * @return the time of the counted runs it has done (below 0: out)
     */
    float total( int i ) const;
    /**
     * @param[in] i  racer
     * @return how many of the counted runs it has done
     */
    int done( int i ) const;
    /** @return the field, best first (more runs before fewer, the out last) */
    std::vector<int> standings() const;
    /**
     * @param[in] human  a player
     * @return his place (1-based; 0 out)
     */
    int place( int human ) const;
    /**
     * @param[in] human  a player
     * @return his racer
     */
    int racerOf( int human ) const;
    /**
     * @param[in] run  a run
     * @return the leader's time after that run (the best total over the runs up to it; 0 none)
     */
    float leaderAfter( int run ) const;

    /** @return the first three (once finished; the out get no place) */
    PodiumS podium() const;

    /**
     * @brief The standings as a table.
     * @param[in] ui     text
     * @param[in] area   where
     * @param[in] title  above it
     */
    void draw( const Ui &ui, Rectangle area, const std::string &title ) const;

    /**
     * @param[in] human   a player
     * @param[in] humans  how many there are
     * @return his shown name ("Du", or "Spieler 1" / "Spieler 2")
     */
    static std::string humanName( int human, int humans );

    /**
     * @brief A career's athlete: his name takes the place of "Du" for a single player.
     * @param[in] name  the name ("": the plain "Du")
     */
    static void setPlayerName( const std::string &name );

    /**
     * @brief A party evening's players: their names take the place of "Du" and "Spieler N" in every sport (a hot-seat run
     *        of the player `first` has humans == 1, a side-by-side run of two has the players `first` and `first + 1`).
     * @param[in] names  the players' names (empty: the plain ones)
     * @param[in] first  the number of the first player of the run now
     */
    static void setPartyNames( const std::vector<std::string> &names, int first );
private:
    std::vector<RacerS> m_field;         ///< everybody
    int                 m_runs = 1;      ///< runs
    int                 m_run = 0;       ///< the run on now
    int                 m_humans = 1;    ///< players
    int                 m_up = 0;        ///< the player up
    float               m_reference = 60.0f;   ///< the computer's clean run (s)
    int                 m_shots = 0;     ///< biathlon: shots per race (0: none)
    float               m_missCost = 0.0f;   ///< ... seconds per miss
    int                 m_difficulty = 1;    ///< the field's strength
    unsigned            m_seed = 1;      ///< randomness

    /** @brief The computer racers race the run on now. */
    void raceOthers();
};

/**
 * @brief A race time as text: 1:02,45 or 58,31.
 * @param[in] t  seconds (below 0: out)
 * @return the text
 */
std::string raceClock( float t );

/**
 * @param[in] run  0 the first
 * @return "1. Lauf" / "Run 1"
 */
std::string runName( int run );

}   // namespace coldgold
