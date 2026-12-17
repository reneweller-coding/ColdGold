/**
 * @file Fuzz.h
 * @brief The random player of `--fuzz`: every button, both sticks, both triggers and the keys, in the bursts and holds a
 *        person might produce and in ones nobody would, from a fixed seed (the same seed gives the same inputs). And the
 *        patient player who only wants out: back, pause, "to the menu", accept, whatever the screen takes.
 * @author Rene Weller
 */
#pragma once

#include "Input.h"
#include "Rng.h"

namespace coldgold
{

/** @brief What a screen looks like to the player who wants out (Game fills it in from its state). */
struct EscapeViewS
{
    bool m_ceremony = false;     ///< the victory ceremony runs
    bool m_paused = false;       ///< the pause menu is up
    int  m_pauseItem = 0;        ///< its choice (2 is "to the menu")
    bool m_inGame = false;       ///< a sport, a jump or the games' table: not the title menu
    bool m_overlay = false;      ///< a chooser, a question or a key wait over the menu, or another menu page
    int  m_signature = 0;        ///< a number that changes whenever the screen does (the fallback moves on when it stays)
};

/** @brief The random player. */
class FuzzPad
{
public:
    /**
     * @param[in] seed  the same seed gives the same inputs
     */
    explicit FuzzPad( unsigned seed );

    /**
     * @brief The inputs of one frame.
     * @param[in] dt  seconds
     * @return the inputs: menu taps, the buttons held, the sticks and triggers
     */
    InputS next( float dt );

    /**
     * @brief The inputs of a player who wants to the main menu from where the screen is.
     * @param[in] view  the screen
     * @param[in] dt    seconds
     * @return the inputs: one tap every third of a second at most
     */
    InputS escape( const EscapeViewS &view, float dt );

    /** @return the number of frames made so far (a hash of the inputs is easy to compare in the checks) */
    unsigned frames() const { return m_frames; }

    /**
     * @param[in] n  a count (> 0)
     * @return a number in [0, n) from the player's dice (the game's choices that the inputs cannot make, such as a discipline)
     */
    int roll( int n ) { return m_rng.below( n ); }

    /** @brief Forgets what was held (the escape starts from rest). */
    void release();

private:
    /** @brief The held state of an analog or button input that changes now and then. */
    struct HoldS
    {
        float m_value = 0.0f;    ///< the value now
        float m_target = 0.0f;   ///< where it goes
        float m_left = 0.0f;     ///< seconds until the next change
    };

    Rng      m_rng;                ///< the dice
    float    m_tapIn = 0.2f;       ///< seconds until the next tap
    HoldS    m_stickX, m_stickY;   ///< the left stick
    HoldS    m_triggerL, m_triggerR;   ///< the triggers
    float    m_actionHeld = 0.0f;  ///< the action button is held for this long still
    float    m_altHeld = 0.0f;     ///< the second button, likewise
    float    m_escapeIn = 0.0f;    ///< seconds until the escape's next tap
    int      m_escapeStep = 0;     ///< which fallback the escape tries (back, pause, accept)
    int      m_escapeWhere = -1;   ///< the screen's signature at the last tap (the fallback moves on when it did not change)
    float    m_escapeStill = 0.0f; ///< seconds the screen has not changed during the escape
    bool     m_gamepad = false;    ///< the player has a pad (the hints name its buttons)
    unsigned m_frames = 0;         ///< frames made

    /**
     * @brief Moves one held value.
     * @param[in,out] h        the value
     * @param[in]     dt       seconds
     * @param[in]     smooth   it glides to its target (triggers) instead of jumping (sticks)
     * @param[in]     digital  the target is 0, 1 or -1 only (else any value in between)
     */
    void stepHold( HoldS &h, float dt, bool smooth, bool digital );
};

}   // namespace coldgold
