/**
 * @file Training.h
 * @brief The training drills: one skill ten times in a row (the ski jump's take-off or its landing, the bob's start, a
 *        stage at the biathlon range), a verdict after each try and a summary after the tenth: the best try, the
 *        mean, how many were perfect.
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief Tries in a drill's series. */
constexpr int DrillTries = 10;

/** @brief Seconds a try's verdict is shown before the next try begins by itself. */
constexpr float DrillLook = 1.8f;

/** @brief One try of a drill. */
struct DrillTryS
{
    float       m_value = 0.0f;      ///< what it measured (seconds off the best moment, the start time, the hits)
    float       m_quality = 0.0f;    ///< 0 bad .. 1 good (its colour)
    bool        m_perfect = false;   ///< it was perfect
    std::string m_text;              ///< what it was, in words (in the language in use)
};

/** @brief A drill's series of tries, and its summary. */
class DrillSeries
{
public:
    /** @brief Begins a new series. */
    void clear() { m_tries.clear(); }

    /**
     * @brief A try is over.
     * @param[in] t  its result (dropped once the series is full)
     */
    void add( const DrillTryS &t )
    {
        if ( !full() ) m_tries.push_back( t );
    }

    /** @return the tries so far */
    const std::vector<DrillTryS> &tries() const { return m_tries; }

    /** @return how many tries are over */
    int count() const { return static_cast<int>( m_tries.size() ); }

    /** @return all ten are over: the summary */
    bool full() const { return count() >= DrillTries; }

    /** @return how many tries were perfect */
    int perfect() const;

    /** @return the mean of the tries' values (0 without tries) */
    float mean() const;

    /**
     * @param[in] lowest  the lowest value is the best (else the highest)
     * @return the best try's index, the first of equals (-1 without tries)
     */
    int best( bool lowest ) const;

private:
    std::vector<DrillTryS> m_tries;   ///< in order
};

/**
 * @brief The colour of a try: good when perfect, else by its quality.
 * @param[in] t  the try
 * @return the colour
 */
Color drillColor( const DrillTryS &t );

/**
 * @brief The tries so far as a list in a panel, while the drill runs: its name, the try now, one line a try.
 * @param[in] ui      text
 * @param[in] x       left
 * @param[in] y       top
 * @param[in] width   the panel's width
 * @param[in] title   the drill's name
 * @param[in] series  its tries
 * @param[in] judged  the last try's verdict is being shown (the header names that try, else the next)
 */
void drawDrillList( const Ui &ui, float x, float y, float width, const std::string &title, const DrillSeries &series,
                    bool judged );

/**
 * @brief The summary after the tenth try, in the middle of the screen: every try, then three lines (the best, the
 *        mean, the perfect ones) and what the buttons do.
 * @param[in] ui       text
 * @param[in] title    the drill's name
 * @param[in] series   its tries
 * @param[in] best     the line about the best try
 * @param[in] mean     the line about the mean
 * @param[in] perfect  the line about the perfect tries
 * @param[in] keys     what the buttons do (a new series, the menu)
 */
void drawDrillSummary( const Ui &ui, const std::string &title, const DrillSeries &series, const std::string &best,
                       const std::string &mean, const std::string &perfect, const std::string &keys );

}   // namespace coldgold
