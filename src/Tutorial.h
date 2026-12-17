/**
 * @file Tutorial.h
 * @brief "Erste Schritte": the interactive tutorial every discipline can have. A discipline describes its tutorial as a
 *        TutorialS (steps with a text in both languages) and reports what happens through events; the game shows the
 *        step's panel, slows or freezes the sport's clock where a step asks for it and moves on when the player did what
 *        was asked.
 *
 * What a discipline does:
 *  1. Describe the steps (a static TutorialS) and hand it out in its SportInfoS::m_tutorial; the menu then offers
 *     "Erste Schritte" for it, and the first start of the discipline asks "Erste Schritte? Ja / Spaeter / Nie".
 *  2. In Sport::frame() report the moments with `tutorialEvent( c, "name" )` (nothing happens when no tutorial runs).
 *  3. Nothing else: the sport runs as a normal race. SportContextS::m_tutorial tells it that a tutorial is on, should it
 *     want an easier field or a shorter course.
 *
 * A step appears when its `m_show` event comes (at once if empty), is done when its `m_done` event comes, when the
 * player presses its `m_input`, or when `m_time` seconds are over (a step without event and input is a message). While
 * it is shown the sport's clock runs at `m_slow`, or stands still (`m_freeze`) until the input is pressed (the press
 * goes through to the sport in the same frame). A step is never stuck: after `m_timeout` seconds it is done anyway.
 * Texts may hold {action} {second} {camera} {back} {left} {right} {stick}, which become the names of the buttons and
 * keys in use (Input.h), so the tutorial speaks of the pad's A, the Deck's buttons or the bound keys.
 * Tab (or the right stick's button on a pad) ends the tutorial at any time.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Input.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a step waits for the player to press. */
enum class TutInputE : int
{
    NONE,     ///< nothing
    ACTION,   ///< the action button (accept)
    SECOND,   ///< the second button
    LEFT,     ///< left: the arrow, the stick or the left trigger
    RIGHT,    ///< right
    CAMERA,   ///< the camera button
    ANY       ///< any of the above
};

/** @brief One step of a tutorial. */
struct TutorialStepS
{
    const char *m_de = "";                 ///< the text, German (with {action} ... placeholders)
    const char *m_en = "";                 ///< the text, English
    const char *m_show = "";               ///< the event that makes it appear ("" : at once)
    const char *m_done = "";               ///< the event that completes it ("" : by input or time)
    TutInputE   m_input = TutInputE::NONE; ///< the press that completes it (its key cap is drawn beside the text)
    float       m_slow = 1.0f;             ///< the sport's clock runs at this speed while it is shown
    bool        m_freeze = false;          ///< the clock stands until the input is pressed
    float       m_time = 0.0f;             ///< a message: done after this many seconds (when no event or input is given)
    float       m_timeout = 25.0f;         ///< never stuck: done after this long anyway (s)
};

/** @brief A discipline's tutorial. */
struct TutorialS
{
    const char                *m_nameDe = "";   ///< its title, German
    const char                *m_nameEn = "";   ///< its title, English
    std::vector<TutorialStepS> m_steps;         ///< the steps in their order
};

/** @brief A tutorial in progress: the state machine the game runs and the sports report to. */
class Tutor
{
public:
    /**
     * @brief Starts a tutorial.
     * @param[in] t  its steps (must outlive the run: a static)
     */
    void begin( const TutorialS *t );

    /** @brief Ends it (skipped or done). */
    void end();

    /** @return a tutorial is on (its panel is shown, its events count) */
    bool active() const { return m_tutorial != nullptr; }

    /** @return all steps are done (the closing message is up) */
    bool finished() const { return m_tutorial && m_step >= static_cast<int>( m_tutorial->m_steps.size() ); }

    /** @return the number of the step now (0 based) */
    int step() const { return m_step; }

    /** @return the step's panel is up */
    bool shown() const { return m_shown; }

    /** @return the sport's clock stands still (a step waits for its input) */
    bool frozen() const { return m_shown && !finished() && current().m_freeze; }

    /** @return the speed of the sport's clock now (1 normal, below 1 slow, 0 frozen) */
    float timeScale() const;

    /**
     * @brief Jumps ahead to the next step that appears with this event (a jump that ended before its in-air steps came
     *        up goes straight to the landing's); nothing happens when no later step waits for it.
     * @param[in] event  the event's name as a step's m_show knows it
     */
    void skipTo( const char *event );

    /**
     * @brief The sport tells what happened.
     * @param[in] event  its name (the steps' m_show and m_done)
     */
    void report( const char *event );

    /**
     * @brief One frame, before the sport's: reads the player's press, moves on, counts time.
     * @param[in] in       the controls
     * @param[in] dt       seconds (the real clock)
     * @param[in] gamepad  a gamepad is there
     * @return the player ended the tutorial (Tab)
     */
    bool update( const InputS &in, float dt, bool gamepad );

    /**
     * @brief Draws the panel of the step (over the sport's picture).
     * @param[in] ui       text
     * @param[in] s        the settings (the bindings)
     * @param[in] gamepad  a gamepad is there
     */
    void draw( const Ui &ui, const SettingsS &s, bool gamepad ) const;

    /**
     * @param[in] text     a step's text
     * @param[in] gamepad  a gamepad is there
     * @param[in] s        the settings (the bindings)
     * @return the text with {action} ... replaced by the names of the buttons or keys in use
     */
    static std::string expand( const std::string &text, bool gamepad, const SettingsS &s );

private:
    /** @return the step now (only while !finished()) */
    const TutorialStepS &current() const { return m_tutorial->m_steps[m_step]; }

    /** @brief On to the next step. */
    void advance();

    const TutorialS         *m_tutorial = nullptr;   ///< the one on
    int                      m_step = 0;             ///< the step now
    bool                     m_shown = false;        ///< its panel is up
    float                    m_time = 0.0f;          ///< seconds the step has been up (frozen time does not count)
    float                    m_endTime = 0.0f;       ///< seconds the closing message has been up
    std::vector<std::string> m_events;               ///< what the sport reported since the last update
    bool                     m_wasLeft = false;      ///< left was pressed last frame (for the edge)
    bool                     m_wasRight = false;     ///< right was pressed last frame
    bool                     m_wasAction = false;    ///< the action was pressed last frame
    bool                     m_wasSecond = false;    ///< the second button was pressed last frame
    bool                     m_wasCamera = false;    ///< the camera button was pressed last frame
};

/**
 * @param[in] discipline  a DisciplineE
 * @return its tutorial, or null (none: the menu hides "Erste Schritte")
 */
const TutorialS *tutorialOf( int discipline );

/** @return ski jumping's "Erste Schritte" (JumpTutorial.cpp; the Game runs it, ski jumping is no Sport of the registry) */
const TutorialS *jumpTutorial();

/** @return the Nordic combined's: the jump, then the cross-country race (JumpTutorial.cpp) */
const TutorialS *nordicTutorial();

/** @return biathlon's "Erste Schritte" (BiathlonTutorial.cpp: the stride's ring, the range, a shot) */
const TutorialS *biathlonTutorial();

/** @return the cross-country sprint's "Erste Schritte" (XcSprint.cpp) */
const TutorialS *xcSprintTutorial();

/** @brief The values of SettingsS::m_tutorial. */
enum TutorialStateE : int
{
    TUT_UNSEEN = 0,   ///< never offered: the first start of the discipline asks
    TUT_SEEN = 1,     ///< done or skipped
    TUT_NEVER = 2     ///< "Nie": never asked again (the menu entry stays)
};

}   // namespace coldgold
