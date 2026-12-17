/**
 * @file Cue.h
 * @brief The timing cue every rhythm control of the game shares: a ring that closes round the glyph of a button, the
 *        verdict word ("Perfekt!", "Gut", "Zu frueh", "Zu spaet", "Andere Seite!"), the timing windows per difficulty
 *        and, if a sport wants it, the same ring lying on the ground of the world.
 *
 * How a sport uses it:
 *  1. Once per tap: `cueJudge( until, cueWindow( difficulty ) )` gives the verdict; `until` is the seconds from the tap
 *     to the beat, positive when the tap came early.
 *  2. Every frame while a tap is due: fill a CueS (`m_until` as above, but of "now", `m_lead` the time the ring takes to
 *     close, `m_perfect`/`m_late` the windows) and call `drawCue()`. `drawCueGlyph()` draws the button's name on its
 *     key cap beside it; the name comes from Input.h (`actionName()`, `triggerName()` ...).
 *  3. After a tap: remember the verdict and its age and call `drawCueVerdict()` above the cue.
 *  4. Where the tap's place is in the world (a gate, a mark on the ice): `drawCueRing3D()` closes the same ring on the
 *     ground.
 * The green of the ring is the perfect window (sky blue for colour-blind players, see Ui.h).
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <raylib.h>

#include <functional>
#include <string>

namespace coldgold
{

/** @brief How a tap met its beat. */
enum class CueVerdictE
{
    NONE,         ///< no tap yet
    PERFECT,      ///< in the perfect window
    GOOD,         ///< in the good window
    EARLY,        ///< before it
    LATE,         ///< after it
    WRONG_SIDE,   ///< the other button
    SLIPPED       ///< a push that slipped (skating)
};

/** @brief The windows of a timing cue, in seconds either side of the beat. */
struct CueWindowS
{
    float m_perfect;   ///< a tap this close is perfect
    float m_good;      ///< a tap this close is good
    float m_open;      ///< a tap is taken this long before the beat (earlier it is "early")
    float m_lead;      ///< the ring starts to close this long before the beat
};

/**
 * @param[in] difficulty  0 beginner, 1 normal, 2 pro
 * @return the windows (the slalom's table: 0.10/0.22, 0.08/0.17 and 0.05/0.11 s)
 */
CueWindowS cueWindow( int difficulty );

/**
 * @param[in] until  seconds from the tap to the beat (positive: early)
 * @param[in] w      the windows
 * @return PERFECT, GOOD, EARLY or LATE
 */
CueVerdictE cueJudge( float until, const CueWindowS &w );

/**
 * @param[in] v  the verdict
 * @return its word in the language chosen ("" for NONE)
 */
const char *cueWord( CueVerdictE v );

/**
 * @param[in] v  the verdict
 * @return its colour: good for PERFECT and GOOD, warn for EARLY, bad for the others
 */
Color cueColor( CueVerdictE v );

/** @brief One closing ring. */
struct CueS
{
    Vector2 m_centre = { 0.0f, 0.0f };   ///< the glyph's centre (pixels)
    float   m_scale = 1.0f;              ///< the HUD's scale (Ui::scale() times the sport's own)
    float   m_until = 0.0f;              ///< seconds until the beat (negative: it has gone by)
    float   m_lead = 0.8f;               ///< the ring closes over this long
    float   m_perfect = 0.08f;           ///< green while |until| is within this
    float   m_late = 0.17f;              ///< red once until is below minus this
    float   m_target = 20.0f;            ///< the resting ring's radius (design pixels)
    float   m_spread = 29.0f;            ///< how far out the ring starts (design pixels)
};

/**
 * @brief Draws the ring: out wide and amber, closing in, green in the perfect window, red once the beat has gone by,
 *        with a thin white ring where it comes to rest.
 * @param[in] cue  the ring
 */
void drawCue( const CueS &cue );

/**
 * @brief Draws a button's name on a key cap.
 * @param[in] ui      text
 * @param[in] centre  centre of the cap (pixels)
 * @param[in] k       the HUD's scale
 * @param[in] label   the button's name
 * @param[in] lit     the one to press (else dim)
 * @param[in] width   the cap's width in design pixels
 */
void drawCueGlyph( const Ui &ui, Vector2 centre, float k, const std::string &label, bool lit, float width = 80.0f );

/**
 * @brief Draws the word of a tap, rising and fading.
 * @param[in] ui   text
 * @param[in] v    the verdict
 * @param[in] age  seconds since the tap (nothing from 1.2 s)
 * @param[in] x    centre (pixels)
 * @param[in] y    where it starts (top, pixels)
 * @param[in] k    the HUD's scale
 */
void drawCueVerdict( const Ui &ui, CueVerdictE v, float age, float x, float y, float k );

/**
 * @brief The ring lying on the ground of the world, closing round a mark (call it in the 3D pass, after the opaque
 *        things).
 * @param[in] x       the mark's world x
 * @param[in] z       the mark's world z
 * @param[in] y       the mark's height
 * @param[in] until   seconds until the beat (negative: gone by)
 * @param[in] lead    the ring closes over this long
 * @param[in] hit     the tap was good: the ring goes green
 * @param[in] ground  the height of the ground at a point (so the ring follows a slope), or empty for a flat one at y
 */
void drawCueRing3D( float x, float z, float y, float until, float lead, bool hit,
                    const std::function<float( float, float )> &ground = {} );

}   // namespace coldgold
