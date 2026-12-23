/**
 * @file MenuStyle.h
 * @brief What the menu's pages and the result boards share: the colours, text broken into lines, the buttons drawn as
 *        key caps (also inside a sentence) and the medals.
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

inline constexpr Color MenuInk = { 250, 250, 252, 255 };      ///< text
inline constexpr Color MenuDim = { 196, 206, 222, 255 };      ///< secondary text
inline constexpr Color MenuAccent = { 255, 196, 40, 255 };    ///< highlight
inline constexpr Color MenuGlass = { 10, 18, 34, 205 };       ///< panels over a picture
inline constexpr Color MenuNight = { 12, 20, 36, 255 };       ///< text on the highlight

/** @brief A medal by its place (0 none). */
enum MedalE : int
{
    MEDAL_NONE = 0,   ///< none
    MEDAL_GOLD,       ///< first
    MEDAL_SILVER,     ///< second
    MEDAL_BRONZE      ///< third
};

/** @param[in] medal  a MedalE @return its colour (a dark grey for none) */
Color medalColor( int medal );

/**
 * @brief A medal: a disc with a lighter rim, or an empty ring.
 * @param[in] medal   a MedalE
 * @param[in] x       its middle
 * @param[in] y       its middle
 * @param[in] radius  its radius (pixels)
 */
void drawMedal( int medal, float x, float y, float radius );

/**
 * @brief A text broken into lines at its spaces.
 * @param[in] ui     the font
 * @param[in] text   UTF-8
 * @param[in] size   height in pixels
 * @param[in] width  the most a line may take (pixels)
 * @return the lines (at least one)
 */
std::vector<std::string> wrapText( const Ui &ui, const std::string &text, float size, float width );

/**
 * @brief Draws a text in lines.
 * @param[in] ui        the font
 * @param[in] text      UTF-8
 * @param[in] x         left
 * @param[in] y         top
 * @param[in] size      height in pixels (smaller when it needs more than maxLines)
 * @param[in] width     the most a line may take
 * @param[in] color     colour
 * @param[in] maxLines  the most lines (0 any number)
 * @return the height used
 */
float drawWrapped( const Ui &ui, const std::string &text, float x, float y, float size, float width, Color color, int maxLines = 0 );

/**
 * @brief One button as a key cap.
 * @param[in] ui    the font
 * @param[in] key   its name ("Leertaste", "A")
 * @param[in] x     left
 * @param[in] y     top of the text's line beside it
 * @param[in] size  the text's height beside it
 * @return the cap's width
 */
float drawKeyCap( const Ui &ui, const std::string &key, float x, float y, float size );

/** @return the width drawKeyCap() takes */
float keyCapWidth( const Ui &ui, const std::string &key, float size );

/**
 * @brief A sentence whose button names are drawn as key caps, in lines.
 * @param[in] ui     the font
 * @param[in] text   UTF-8, the buttons by their names
 * @param[in] keys   the names to draw as caps (longest first is not needed)
 * @param[in] x      left
 * @param[in] y      top
 * @param[in] size   height in pixels
 * @param[in] width  the most a line may take
 * @param[in] color  colour
 * @return the height used
 */
float drawKeyed( const Ui &ui, const std::string &text, const std::vector<std::string> &keys, float x, float y, float size, float width,
                 Color color );

/**
 * @brief The parts of a line the menus build with a middle dot between wide spaces ("... · ...").
 * @param[in] text  the line
 * @return its parts without the dots and the spaces round them
 */
std::vector<std::string> splitHints( const std::string &text );

}   // namespace coldgold
