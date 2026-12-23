/**
 * @file Ui.h
 * @brief Text and panels for the HUD and the menus (Barlow, built into the program), German number formatting.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>
#include <vector>

namespace coldgold
{

/** @brief Horizontal alignment of a text. */
enum class AlignE
{
    LEFT,     ///< x is the left edge
    CENTER,   ///< x is the centre
    RIGHT     ///< x is the right edge
};

/**
 * @brief Switches the meaning colours of the HUD: green good, yellow so-so, red bad; or, for red-green blind players,
 *        the palette of Okabe and Ito: sky blue good, yellow so-so, vermilion bad.
 * @param[in] on  the colour-blind palette
 */
void setColorBlind( bool on );

/** @return the colour-blind palette is on */
bool colorBlind();

/** @return the colour of good (green, or sky blue) */
Color goodColor();

/** @return the colour of so-so (yellow) */
Color warnColor();

/** @return the colour of bad (red, or vermilion) */
Color badColor();

/** @brief Draws text and panels. */
class Ui
{
public:
    /** @brief Loads the font. */
    void init();

    /** @brief Frees it. */
    void shutdown();

    /**
     * @brief Draws a text.
     * @param[in] text    UTF-8
     * @param[in] x       anchor (see align)
     * @param[in] y       top
     * @param[in] size    height in pixels
     * @param[in] color   colour
     * @param[in] align   alignment
     * @param[in] shadow  a soft dark shadow under it
     */
    void text( const std::string &text, float x, float y, float size, Color color, AlignE align = AlignE::LEFT,
               bool shadow = true ) const;

    /**
     * @brief The width of a text.
     * @param[in] text  UTF-8
     * @param[in] size  height in pixels
     * @return pixels
     */
    float width( const std::string &text, float size ) const;

    /**
     * @brief Draws a line no wider than its panel: smaller where a language needs more words.
     * @param[in] text   what it says
     * @param[in] x      left edge, middle or right edge, after align
     * @param[in] y      top
     * @param[in] size   height in pixels where there is room
     * @param[in] room   how wide it may get
     * @param[in] color  its colour
     * @param[in] align  where x is
     */
    void textIn( const std::string &text, float x, float y, float size, float room, Color color, AlignE align = AlignE::LEFT ) const;

    /**
     * @brief A rounded, translucent panel.
     * @param[in] r     where
     * @param[in] fill  colour (with alpha)
     */
    void panel( Rectangle r, Color fill ) const;

    /**
     * @brief The panels drawn since the last call (a frame's, asked once a frame), for what has to keep clear of them.
     * @return where they stand
     */
    static std::vector<Rectangle> takePanels();

    /** @return pixels per design pixel for the HUD: the screen's height over 800 (the design is 1280 x 800, the Steam
     *          Deck's screen) times the option "HUD-Groesse" (90 to 130 %) */
    static float scale();

    /** @return pixels per design pixel for the menus and full-screen tables: as scale(), but the option may make them
     *          smaller and at most a tenth larger, so that long pages and tables still fit at 1280 x 720 */
    static float menuScale();

    /**
     * @brief The HUD's size (the option).
     * @param[in] percent  90 .. 130 (100 normal)
     */
    static void setHudScale( int percent );

    /** @return the HUD's size in percent */
    static int hudScale();

private:
    Font m_font = {};        ///< Barlow
    bool m_loaded = false;   ///< loaded from the embedded file
};

/**
 * @brief The replay's sign: a red dot, "Wiederholung", the slow motion; and a hint at the bottom.
 * @param[in] ui    text
 * @param[in] hint  what the buttons do
 */
void drawReplayBadge( const Ui &ui, const std::string &hint );

/**
 * @brief A number with the language's decimal mark (a comma in German).
 * @param[in] v         the number
 * @param[in] decimals  digits after the comma
 * @param[in] sign      always show the sign
 * @return the text
 */
std::string number( float v, int decimals, bool sign = false );

}   // namespace coldgold
