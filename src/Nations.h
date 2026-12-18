/**
 * @file Nations.h
 * @brief The nations of the fields: their flags (painted into pictures for the start numbers' bibs and the victory
 *        ceremony's flags) and the colours their athletes wear.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>

namespace coldgold
{

/** @brief How a nation's flag is laid out. */
enum class FlagE : int
{
    BANDS = 0,     ///< three horizontal bands (Germany, Austria, Slovenia)
    PALES = 1,     ///< three vertical bands (Italy, France)
    CROSS = 2,     ///< a Nordic cross, its inner cross in the third colour (Norway, Finland, Sweden)
    DISC = 3,      ///< a disc in the middle (Japan)
    SWISS = 4,     ///< a white cross on red (Switzerland)
    HALVES = 5,    ///< two horizontal halves (Poland)
    WEDGE = 6,     ///< two halves and a wedge from the hoist (Czechia)
    STRIPES = 7,   ///< stripes and a canton (the United States)
    LEAF = 8,      ///< red sides, white middle, a red leaf (Canada)
    TAEGUK = 9,    ///< white, the red and blue circle, a black trigram towards each corner (Korea)
    STARS = 10,    ///< red, a large star and four small ones in the canton (China)
    WIDE = 11,     ///< three horizontal bands, the middle one twice as wide (Spain)
    SHIELD = 12,   ///< three horizontal bands and a shield towards the hoist (Slovakia)
    CREST = 13,    ///< three vertical bands, the middle one wider with a crest (Andorra)
    UNION = 14,    ///< the crosses of the Union Flag (Great Britain)
    ENSIGN = 15    ///< blue, the Union Flag in the canton, the Commonwealth Star and the Southern Cross (Australia)
};

/** @brief A nation's colours. */
struct NationS
{
    const char *m_code;        ///< three letters
    FlagE       m_flag;        ///< its flag's layout
    Color       m_colors[3];   ///< the flag's colours, in the order of the layout
    Color       m_suit[3];     ///< its athletes' suit: body, stripes, legs
};

/**
 * @param[in] code  three letters ("" or unknown: the players' own, Germany)
 * @return the nation
 */
const NationS &nation( const std::string &code );

/** @brief A nation's team suit: its layout (the lit shader's BODY mode, Shaders.h) in its colours. */
struct SuitDesignS
{
    int   m_layout;    ///< 1 chevron, 2 band, 3 sash, 4 side panels, 5 the flag's pales, 6 a Nordic cross, 7 a disc,
                       ///< 8 the Swiss cross, 9 halves, 10 a wedge, 11 stripes, 12 a yoke
    Color m_a;         ///< main
    Color m_b;         ///< second (the panels)
    Color m_c;         ///< legs
    Color m_accent;    ///< the accent (edges, inner crosses, the third pale)
    Color m_helmet;    ///< the helmet's shell
};

/**
 * @param[in] code  three letters (any other: Germany's)
 * @return the nation's team suit
 */
const SuitDesignS &suitDesign( const std::string &code );

/**
 * @brief The layout for an athlete of a sport that dresses its teams in colours of its own.
 * @param[in] code  three letters ("": a player, who wears the look chosen)
 * @return the nation's layout; for nations outside the fields one picked by their letters; 0 for a player
 */
int suitLayout( const std::string &code );

/**
 * @param[in] code  three letters
 * @return the accent of the nation's team suit (white for nations outside the fields and the players)
 */
Color suitAccent( const std::string &code );

/** @return how many nations there are */
int nationCount();

/**
 * @return how many of the first nations send fans to the venues (the crowd's flags and scarves): the sixteen of the
 *         game's own fields; the guests after them (nations of single sports, such as the Netherlands in skating) only
 *         race. The crowd's shader keeps a fan's nation in four bits.
 */
int fanNationCount();

/**
 * @param[in] i  0 .. nationCount() - 1 (0: the players' own, Germany)
 * @return the nation
 */
const NationS &nationAt( int i );

/**
 * @brief Paints a nation's flag into a picture.
 * @param[in,out] image  the picture (RGBA)
 * @param[in]     area   where (pixels)
 * @param[in]     code   the nation's three letters
 */
void paintFlag( Image &image, Rectangle area, const std::string &code );

/**
 * @brief A nation's flag as a texture (made on first use, kept).
 * @param[in] code  the nation's three letters
 * @return the texture (3:2)
 */
const Texture2D &flagTexture( const std::string &code );

}   // namespace coldgold
