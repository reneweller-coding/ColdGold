/**
 * @file Broadcast.h
 * @brief The television's graphics over every discipline, in one look: the lower thirds that slide in and out, the
 *        broadcaster's bug in the corner ("LIVE", in a replay "WIEDERHOLUNG"), the band that sweeps over the picture
 *        when the camera cuts (the renderer's wipe, Renderer::wipe()), the replay's stinger, the result tables that
 *        build up row by row.
 *
 * The game calls tvFrame() at the start of each frame and tvOverlay() once its picture and the sport's display are
 * drawn; a sport only says what to show: tvLowerThird() while a lower third should stand, tvInsert() for one that
 * stands a few seconds by itself, a TvReveal at the top of a table's drawing.
 *
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <string>

namespace coldgold
{

class Renderer;

/**
 * @brief A new frame of the broadcast (the game calls it once a frame, before anything is drawn).
 * @param[in] dt  seconds since the last
 */
void tvFrame( float dt );

/**
 * @brief The broadcast's layer over the picture and the sport's display: the lower third, the bug, the band of a
 *        cut's wipe and the replay's stinger (the game calls it once a frame, after the sport has drawn).
 * @param[in] ui       text
 * @param[in] r        the renderer (its wipe)
 * @param[in] bug      the bug in the corner (not in the photo mode, a menu)
 * @param[in] counter  the frame counter is shown in the corner (the bug stands above it)
 */
void tvOverlay( const Ui &ui, const Renderer &r, bool bug, bool counter );

/** @brief Everything off at once (a new discipline, back to the menu). */
void tvReset();

/**
 * @brief A lower third for this frame: it slides in the first time it is asked for and out once the calls stop (or
 *        the text changes: then the new one follows).
 * @param[in] title   the big line (a name)
 * @param[in] detail  the small line under it (the nation, the run, the place)
 * @param[in] tag     the gold box at its left (a start number, a place; "" none)
 */
void tvLowerThird( const std::string &title, const std::string &detail, const std::string &tag = "" );

/**
 * @brief A lower third that stands a while by itself, then slides out (one call; a new one replaces it).
 * @param[in] title    the big line
 * @param[in] detail   the small line under it
 * @param[in] tag      the gold box at its left ("" none)
 * @param[in] seconds  how long it stands
 */
void tvInsert( const std::string &title, const std::string &detail, const std::string &tag = "", float seconds = 5.0f );

/**
 * @brief The broadcast's slate, over the whole screen: the mark, the discipline and the place, "gleich live". It stands
 *        while a discipline loads (the game draws it once before, so the wait is a still picture, not a frozen one).
 * @param[in] ui      text
 * @param[in] title   the big line (the discipline and the place)
 * @param[in] detail  the small line (the weather, the event)
 */
void drawSlate( const Ui &ui, const std::string &title, const std::string &detail );

/**
 * @brief The discipline has loaded: the slate stands a moment longer over its first frames (where the graphics card
 *        still sets up what it has not drawn before), then the stinger wipes it away into the live picture.
 * @param[in] title   as drawSlate()'s
 * @param[in] detail  as drawSlate()'s
 */
void tvSlate( const std::string &title, const std::string &detail );

/**
 * @brief Draws a lower third (the package's one look; the flight over the venue and the overlay use it).
 * @param[in] ui      text
 * @param[in] in      how far it has come in: 0 gone .. 1 standing (a wipe from the left, a slide)
 * @param[in] title   the big line
 * @param[in] detail  the small line under it
 * @param[in] tag     the gold box at its left ("" none)
 */
void drawLowerThird( const Ui &ui, float in, const std::string &title, const std::string &detail,
                     const std::string &tag );

/**
 * @brief A result table building up as on television: put one at the top of the table's drawing, before its panel;
 *        while it lives, what is drawn appears from the top down behind a gold line, sliding in a little from the
 *        left. A table that was not drawn in the last frame builds up anew.
 */
class TvReveal
{
public:
    /**
     * @brief The table's drawing begins.
     * @param[in] id    the table (its owner's address: one per table on the screen)
     * @param[in] area  where its panel lies (pixels)
     */
    TvReveal( const void *id, Rectangle area );
    /** @brief ... and has ended: the cut and the slide off, the gold line at the front. */
    ~TvReveal();
    TvReveal( const TvReveal & ) = delete;
    TvReveal &operator=( const TvReveal & ) = delete;

private:
    Rectangle m_area{};       ///< the panel
    float     m_front = 1.0f; ///< how far down it has built up (0 .. 1; 1 done: nothing to do)
    bool      m_active = false;   ///< the cut and the slide are on
};

}   // namespace coldgold
