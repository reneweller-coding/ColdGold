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

/** @brief What the drills have counted since the last drillTallyReset() (the career's training camp reads its drill's). */
struct DrillTallyS
{
    int m_tries = 0;     ///< tries judged
    int m_good = 0;      ///< ... of them good (a quality of 0.7 or more, or perfect)
    int m_perfect = 0;   ///< ... perfect
};

/** @return the tally of the tries judged since the last reset */
const DrillTallyS &drillTally();

/** @brief Starts a new tally (before a camp's drill). */
void drillTallyReset();

/**
 * @brief Counts a try in the tally (every series does it as a try is added).
 * @param[in] t  the try
 */
void drillTallyAdd( const DrillTryS &t );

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
        if ( full() ) return;
        m_tries.push_back( t );
        drillTallyAdd( t );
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
 * @brief What a sport keeps of a drill running in it: the series, the verdict's look after each try, and whether the
 *        summary stands. The sport judges a try and hands it over with add(); tick() says when the next one may begin.
 */
struct DrillBookS
{
    DrillSeries m_series;           ///< the tries
    float       m_look = -1.0f;     ///< seconds the last try's verdict has been shown (-1: none, the try runs)
    bool        m_summary = false;  ///< the tenth try's look is over: the summary stands
    float       m_summaryTime = 0.0f;   ///< seconds it has stood

    /**
     * @brief A try is judged: its verdict is shown for a moment.
     * @param[in] t  the try
     */
    void add( const DrillTryS &t )
    {
        m_series.add( t );
        m_look = 0.0f;
    }

    /** @return the verdict is on the screen now */
    bool looking() const { return m_look >= 0.0f; }

    /**
     * @brief Time goes on.
     * @param[in] dt  seconds
     * @return the verdict has been seen: the next try begins now (false at the tenth: the summary comes instead)
     */
    bool tick( float dt )
    {
        if ( m_summary ) m_summaryTime += dt;
        if ( m_look < 0.0f ) return false;
        m_look += dt;
        if ( m_look < DrillLook ) return false;
        m_look = -1.0f;
        if ( m_series.full() )
        {
            m_summary = true;
            m_summaryTime = 0.0f;
            return false;
        }
        return true;
    }

    /** @brief A new series (from the summary). */
    void restart()
    {
        m_series.clear();
        m_summary = false;
        m_look = -1.0f;
    }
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

/**
 * @brief A drill's whole HUD: the verdict over the picture, the list of tries at the left, or after the tenth the
 *        summary in the middle.
 * @param[in] ui        text
 * @param[in] book      the drill's tries
 * @param[in] title     the drill's name ("Training: Slalom-Takt x10")
 * @param[in] listName  the list's heading (what the tries measure)
 * @param[in] lowest    the lowest value is the best try (else the highest)
 * @param[in] mean      the line about the mean ("Mean: 62 ms")
 * @param[in] perfect   what a perfect try is ("Every tap on the beat"); the number of them follows
 * @param[in] keys      what the buttons do in the summary
 * @param[in] top       the list's top (px, scaled)
 */
void drawDrillHud( const Ui &ui, const DrillBookS &book, const std::string &title, const std::string &listName, bool lowest,
                   const std::string &mean, const std::string &perfect, const std::string &keys, float top );

}   // namespace coldgold
