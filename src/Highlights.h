/**
 * @file Highlights.h
 * @brief The highlight reel: at the end of the winter games, a season or a career year, a montage of the player's best
 *        moments of the session, put together like television does it. The game notes a moment where it happens (a record,
 *        a win, a photo finish, a perfect cue, a top speed: highlightNote(), called from the commentator's reports, so
 *        every discipline contributes without a line of its own) and takes a still of the picture of that very frame; the
 *        reel then shows the best of them, each pushed slowly in under the broadcast's replay tag, with a lower third, the
 *        figure it was about, cuts behind a gold band and the music of the ceremony. About thirty to sixty seconds, any
 *        button skips it. `--highlights` shows a reel of sample moments.
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Input.h"
#include "Ui.h"

#include <raylib.h>

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The kinds of moments, best first. */
enum class HighlightE : int
{
    RECORD = 0,   ///< a record (the longest jump, the fastest run)
    WIN,          ///< a win
    PHOTO,        ///< a photo finish
    PERFECT,      ///< a perfect cue (a clean take-off, a faultless shooting)
    FAST          ///< a top speed
};

/** @brief One moment kept. */
struct HighlightS
{
    HighlightE  m_kind = HighlightE::WIN;   ///< what it was
    std::string m_title;                    ///< the event and the place ("Abfahrt \xC2\xB7 Teufelsgrat")
    std::string m_value;                    ///< the figure ("1:52,31", "138,5 m"; "" none)
    Texture2D   m_still = {};               ///< the picture of the moment (640 wide)
    float       m_at = 0.0f;                ///< when in the session (s)
};

/** @brief The moments of the session (one per game). */
class HighlightLog
{
public:
    /** @brief Frees the pictures. */
    ~HighlightLog();

    /**
     * @brief Something happened that deserves to be kept: the game takes the still when this frame is drawn.
     * @param[in] kind   what
     * @param[in] value  the figure ("" none)
     */
    void note( HighlightE kind, const std::string &value );

    /** @return a moment waits for its still */
    bool wanted() const { return m_wanted; }

    /**
     * @brief Takes the picture of this frame for the moment noted (call right after the frame is drawn).
     * @param[in] title  the event and the place
     * @param[in] time   the session's clock (s)
     */
    void grab( const std::string &title, float time );

    /** @brief The notes are kept (off in the demo). */
    void setEnabled( bool on ) { m_enabled = on; }

    /** @brief Forgets everything (a new games, a new season). */
    void clear();

    /** @return the moments kept */
    const std::vector<HighlightS> &items() const { return m_items; }

    /**
     * @brief Makes sample moments (pictures of colour, no scene): the preview.
     * @param[in] time  the session's clock (s)
     */
    void sample( float time );

private:
    std::vector<HighlightS> m_items;                  ///< the moments kept (the best twelve)
    bool                    m_wanted = false;         ///< a note waits
    bool                    m_enabled = true;         ///< notes count
    HighlightE              m_kind = HighlightE::WIN; ///< the waiting note's
    std::string             m_value;                  ///< ... its figure
    float                   m_last[5] = { -99, -99, -99, -99, -99 };   ///< when each kind was noted last (s)
    float                   m_clock = 0.0f;           ///< the session's clock at the last grab
};

/** @return the session's log */
HighlightLog &highlights();

/** @brief The montage. */
class HighlightReel
{
public:
    /**
     * @brief Chooses and orders the moments.
     * @param[in] log      the moments
     * @param[in] seconds  the session's playing time shown on the closing card (0: none)
     * @param[in] recap    the closing card's lines (the totals)
     */
    HighlightReel( const HighlightLog &log, const std::vector<std::string> &recap );

    /**
     * @brief On by a frame.
     * @param[in]     in     the controls (a button skips it)
     * @param[in,out] audio  the cuts' sound
     * @param[in]     dt     seconds
     * @return it goes on
     */
    bool update( const InputS &in, Audio &audio, float dt );

    /**
     * @brief Draws it (BeginDrawing has been called).
     * @param[in] ui    text
     * @param[in] hint  how to skip
     */
    void draw( const Ui &ui, const std::string &hint ) const;

    /** @return seconds since it began */
    float time() const { return m_time; }
    /** @return how long it runs in all (s) */
    float length() const { return m_length; }

private:
    struct CardS
    {
        const HighlightS *m_h = nullptr;   ///< the moment (null: the title or the closing card)
        float             m_from = 0.0f;   ///< where it begins (s)
        float             m_len = 0.0f;    ///< how long it stands (s)
        int               m_number = 0;    ///< its number in the order
    };
    std::vector<CardS>       m_cards;     ///< the cards in order
    std::vector<std::string> m_recap;     ///< the closing card's lines
    float                    m_time = 0.0f;     ///< seconds since it began
    float                    m_length = 0.0f;   ///< in all
    int                      m_cut = -1;        ///< the card the last cut's sound was for
};

}   // namespace coldgold
