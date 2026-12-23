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
#include <vector>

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


/** @brief What the athlete card says (the television's introduction of the player at the start of a race). */
struct AthleteCardS
{
    std::string m_name;        ///< the athlete
    std::string m_nation;      ///< three letters (the flag and the code)
    int         m_number = 0;  ///< the start number (0: none)
    int         m_age = 0;     ///< years (0: not shown)
    std::string m_event;       ///< the event ("Abfahrt \xC2\xB7 Silberkamm")
    std::string m_best;        ///< the line of the season's or the place's best ("Bestzeit 1:23.45"; "" none)
    std::string m_standing;    ///< the line of the standing ("Weltcup: Platz 3 \xC2\xB7 120 P."; "" none)
};

/**
 * @brief A stable invented age for an athlete of the game's made-up fields (18 .. 37), the same every time.
 * @param[in] name  his name
 * @return the age in years
 */
int athleteAge( const std::string &name );

/**
 * @brief The athlete card: a bigger lower third with the flag, the name, the nation, age and start number, the
 *        best time and the standing. It stands over the ordinary lower third, slides in and out.
 * @param[in] card     what it says
 * @param[in] seconds  how long it stands
 * @param[in] delay    seconds before it comes in
 */
void tvAthleteCard( const AthleteCardS &card, float seconds = 6.5f, float delay = 0.0f );

/**
 * @brief A split time banner at the top of the picture: the point, the time, and the difference to the leader in green
 *        (ahead) or red (behind) with a triangle. It stands a few seconds and is replaced by the next one.
 * @param[in] label      the point ("Zwischenzeit 2")
 * @param[in] time       the player's time at it (s)
 * @param[in] reference  the leader's time at the same point (s; 0 or below: none known, the time stands alone)
 * @param[in] who        the leader ("" the field's best)
 */
void tvSplit( const std::string &label, float time, float reference, const std::string &who = "" );

/**
 * @brief The intermediate points of a run, shared by every racing sport: the sport tells it where the player and the
 *        others are, it finds the leader's time at each point (the first to reach it, or a time the sport knows
 *        better) and puts the banner up when the player passes one.
 */
class SplitBoard
{
public:
    /** @param[in] points  how many points, evenly along the course (at 1/(n+1), 2/(n+1) ...) */
    explicit SplitBoard( int points = 3 );

    /** @brief A new run: nothing has been passed. */
    void begin();

    /** @return how many points */
    int points() const { return m_points; }

    /**
     * @brief A time the sport knows for the leader at a point (from the reference run, a ghost): it counts as the first
     *        one there.
     * @param[in] k     the point 0 ..
     * @param[in] time  the leader's time (s; 0 or below: none)
     * @param[in] who   his name ("" the field's best)
     */
    void leader( int k, float time, const std::string &who = "" );

    /**
     * @brief Somebody else is at this progress with this time on his clock: the first to reach a point sets the
     *        leader's time there (unless the sport has given it).
     * @param[in] progress  0 .. 1 along the course
     * @param[in] time      his clock (s)
     * @param[in] who       his name
     */
    void note( float progress, float time, const std::string &who );

    /**
     * @brief The player is at this progress: passing a point puts the banner up.
     * @param[in] progress  0 .. 1 along the course
     * @param[in] time      his clock (s)
     * @param[in] extra     what follows the label ("Platz 2": the heat position; "" none)
     * @return the point passed just now (0 ..), or -1
     */
    int player( float progress, float time, const std::string &extra = "" );

    /**
     * @brief The player reaches the point @p k by the sport's own reckoning (the range, a lap's end): the banner goes up
     *        with the label the sport gave it (setLabel()). A point is shown once a run.
     * @param[in] k      the point 0 ..
     * @param[in] time   his clock (s)
     * @param[in] extra  what follows the label ("" none)
     * @return the banner went up
     */
    bool reach( int k, float time, const std::string &extra = "" );

    /**
     * @brief Names a point ("Schie\xC3\x9Fstand 1"); unnamed points are "Zwischenzeit k".
     * @param[in] k      the point 0 ..
     * @param[in] label  its name
     */
    void setLabel( int k, const std::string &label );

private:
    int                m_points = 3;       ///< how many
    int                m_next = 0;         ///< the next point the player passes
    std::vector<float> m_time;             ///< the leader's time at each (0: unknown)
    std::vector<std::string> m_who;        ///< his name
    std::vector<std::string> m_label;      ///< the points' own names ("" the default)
    std::vector<bool>        m_shown;      ///< a point's banner has gone up (reach())
};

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
 * @param[in] lift    how far above its usual place (pixels)
 */
void drawLowerThird( const Ui &ui, float in, const std::string &title, const std::string &detail,
                     const std::string &tag, float lift = 0.0f );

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
