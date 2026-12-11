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
    LEAF = 8       ///< red sides, white middle, a red leaf (Canada)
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

/** @return how many nations there are */
int nationCount();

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
