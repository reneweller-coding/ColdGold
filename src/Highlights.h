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
 *        A single competition has its own short look back, the recap: from its start the log keeps a second list, the
 *        competition's moments (the session's notes and some only it takes: its best result so far - the longest jump,
 *        the best score, the fastest time -, its closest finish, a telemark, the blade at the line), and after its result
 *        three to six of them run in twelve to twenty-five seconds in the same look, under the competition's title.
 *        The stills are taken of the scene alone, before the display is drawn over it (Game::grabClean()).
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Input.h"
#include "Ui.h"

#include <raylib.h>

#include <map>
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
    FAST,         ///< a top speed
    BEST,         ///< a competition's best result so far: the longest jump, the best score, the fastest time (its own)
    SCENE         ///< a telling moment in words of its own: a telemark, the blade at the line (a competition's own)
};

/** @brief The kinds there are. */
constexpr int HighlightKinds = 7;

/** @brief One moment kept. */
struct HighlightS
{
    HighlightE  m_kind = HighlightE::WIN;   ///< what it was
    std::string m_title;                    ///< the event and the place ("Abfahrt \xC2\xB7 Teufelsgrat")
    std::string m_value;                    ///< the figure ("1:52,31", "138,5 m"; "" none)
    std::string m_label;                    ///< the lower third's headline ("Weitester Sprung"; "" the kind's name)
    std::string m_who;                      ///< whose moment, with two players ("Spieler 2"; "" not said)
    float       m_score = 0.0f;             ///< how good, to compare two of a kind (the higher the better)
    std::string m_stays;                    ///< a best result: its words as a moment of its own once a better one came
    Texture2D   m_still = {};               ///< the picture of the moment (640 wide)
    float       m_at = 0.0f;                ///< when in the session (s)
    std::shared_ptr<const void> m_keep;     ///< owns the picture: it is freed when the last copy of the moment goes
};

/** @brief The moments of the session (one per game), and of the competition on now. */
class HighlightLog
{
public:
    /** @brief Frees the pictures. */
    ~HighlightLog();

    /**
     * @brief Something happened that deserves to be kept: the game takes the still when this frame is drawn. It goes into
     *        the session's moments, and into the competition's (a win there is told by its result: not kept twice).
     * @param[in] kind   what
     * @param[in] value  the figure ("" none)
     * @param[in] label  the competition's lower third ("" the kind's name; the session's reel keeps its own)
     */
    void note( HighlightE kind, const std::string &value, const std::string &label = std::string() );

    /**
     * @brief A moment of the competition on now only (the session's reel stays as it was): kept while a competition
     *        takes its moments (beginEvent()). A best result (BEST) or a closest finish (PHOTO) counts when it beats the one
     *        kept (by its score; a best result each player's own), and then takes that one's place.
     * @param[in] kind   what
     * @param[in] label  the lower third's headline ("" the kind's name)
     * @param[in] value  the figure ("" none)
     * @param[in] score  how good (the higher the better)
     * @param[in] who    whose ("" the one set with setWho())
     * @param[in] stays  a best result: when a better one takes its place, it stays as a moment in these words ("" it
     *                   goes; a jump's telemark stays a telemark when a longer jump comes)
     */
    void noteEvent( HighlightE kind, const std::string &label, const std::string &value, float score = 0.0f,
                    const std::string &who = std::string(), const std::string &stays = std::string() );

    /**
     * @param[in] score  a result (the higher the better)
     * @return it would be the competition's best of the player whose moments these are now (noteEvent() of a BEST)
     */
    bool beats( float score ) const;

    /**
     * @brief Says whose the moments noted from now on are (two players: the one on the run now; "" not said).
     * @param[in] who  the player's name
     */
    void setWho( const std::string &who ) { m_who = who; }

    /** @return a moment waits for its still */
    bool wanted() const { return !m_pending.empty(); }

    /**
     * @brief Takes the picture of this frame for the moments noted (call when the scene is on the screen).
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
     * @brief A competition begins (or none: off): its list is emptied and takes moments from now on while on.
     * @param[in] on  a competition whose moments are kept
     */
    void beginEvent( bool on );

    /** @return a competition takes its moments */
    bool eventOn() const { return m_eventOn; }

    /** @return the competition's moments so far */
    const std::vector<HighlightS> &eventItems() const { return m_event; }

    /**
     * @brief Makes sample moments (pictures of colour, no scene): the preview.
     * @param[in] time  the session's clock (s)
     */
    void sample( float time );

private:
    /** @brief A note waiting for its still. */
    struct PendingS
    {
        HighlightE  m_kind = HighlightE::WIN;   ///< what
        std::string m_value;                    ///< its figure
        std::string m_label;                    ///< its headline
        std::string m_who;                      ///< whose
        std::string m_stays;                    ///< a best result's words once a better one came
        float       m_score = 0.0f;             ///< how good
        bool        m_session = false;          ///< for the session's moments
        bool        m_event = false;            ///< for the competition's
    };

    /**
     * @brief Puts a moment into the competition's list (one a frame: the most telling of its notes).
     * @param[in] item  the moment
     */
    void keepEvent( const HighlightS &item );

    std::vector<HighlightS> m_items;                  ///< the moments kept (the best twelve)
    std::vector<HighlightS> m_event;                  ///< the competition's moments (the best ten)
    std::vector<PendingS>   m_pending;                ///< notes waiting for this frame's still
    bool                    m_enabled = true;         ///< notes count
    bool                    m_eventOn = false;        ///< a competition takes its moments
    std::string             m_who;                    ///< whose the moments are now (setWho())
    std::map<std::string, float> m_best;              ///< the competition's best result kept, by player (its score)
    std::map<std::string, float> m_lastSaid;          ///< when the competition's own notes were last kept, by their words (s)
    float                   m_last[HighlightKinds] = { -99, -99, -99, -99, -99, -99, -99 };        ///< when each kind was noted last (s)
    float                   m_lastEvent[HighlightKinds] = { -99, -99, -99, -99, -99, -99, -99 };   ///< ... for the competition
    float                   m_clock = 0.0f;           ///< the session's clock at the last grab
};

/** @return the session's log */
HighlightLog &highlights();

/** @brief The montage. */
class HighlightReel
{
public:
    /**
     * @brief The session's reel: chooses and orders its moments.
     * @param[in] log    the moments
     * @param[in] recap  the closing card's lines (the totals)
     */
    HighlightReel( const HighlightLog &log, const std::vector<std::string> &recap );

    /**
     * @brief A competition's recap: three to six of its moments, shorter cards, its title on the first one.
     * @param[in] moments  the competition's moments (HighlightLog::eventItems())
     * @param[in] title    the competition ("Skispringen \xC2\xB7 Silberkamm")
     * @param[in] recap    the closing card's lines (the places)
     * @param[in] who      the lower thirds say whose a moment was (two players)
     */
    HighlightReel( const std::vector<HighlightS> &moments, const std::string &title, const std::vector<std::string> &recap, bool who );

    /**
     * @param[in] moments  a competition's moments
     * @return they are enough for a recap (two at least)
     */
    static bool worthShowing( const std::vector<HighlightS> &moments ) { return moments.size() >= 2; }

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
    /** @return the moments it shows */
    int moments() const { return static_cast<int>( m_items.size() ); }

private:
    struct CardS
    {
        int   m_item = -1;     ///< the moment (m_items; -1: the title or the closing card)
        float m_from = 0.0f;   ///< where it begins (s)
        float m_len = 0.0f;    ///< how long it stands (s)
        int   m_number = 0;    ///< its number in the order (0 the title, -1 the closing card)
    };

    /**
     * @brief The cards: the title, the moments in the order they happened with the very best last, the closing card.
     * @param[in] pick     the moments chosen
     * @param[in] intro    the title card's seconds
     * @param[in] perCard  a moment's seconds
     * @param[in] outro    the closing card's seconds
     */
    void lay( std::vector<const HighlightS *> pick, float intro, float perCard, float outro );

    std::vector<HighlightS>  m_items;     ///< the moments shown (copies: their pictures live as long as the reel)
    std::vector<CardS>       m_cards;     ///< the cards in order
    std::vector<std::string> m_recap;     ///< the closing card's lines
    std::string              m_title;     ///< a recap: the competition ("" the session's reel)
    bool                     m_who = false;     ///< the lower thirds name the player
    float                    m_time = 0.0f;     ///< seconds since it began
    float                    m_length = 0.0f;   ///< in all
    int                      m_cut = -1;        ///< the card the last cut's sound was for
};

}   // namespace coldgold
