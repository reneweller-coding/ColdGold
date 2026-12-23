/**
 * @file ResultBoard.h
 * @brief The result tables of every sport and series in one look: the rows with place or medal, name, nation, what the
 *        sport adds and the result; and the line of keys below a result.
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a table's text is about, which gives its colour. */
enum class BoardToneE
{
    INK,      ///< the main text
    DIM,      ///< second in line
    FAINT,    ///< does not count
    GOOD,     ///< through, clean
    BAD,      ///< out, a fall
    ACCENT    ///< the players, a win
};

/** @brief A text of a row between its name and its result (or of the line of headings). */
struct BoardCellS
{
    std::string m_text;                       ///< what it says
    float       m_at = 0.5f;                  ///< where, as a share of the table's width
    BoardToneE  m_tone = BoardToneE::DIM;     ///< its colour
    bool        m_right = false;              ///< it ends there instead of beginning
};

/** @brief A row of a table. */
struct BoardRowS
{
    int                     m_place = 0;                        ///< the place (0: none shown)
    std::string             m_name;                             ///< the athlete or the team
    std::string             m_nation;                           ///< three letters
    std::string             m_result;                           ///< the time or the points, at the right end
    bool                    m_human = false;                    ///< a player's row
    BoardToneE              m_placeTone = BoardToneE::DIM;      ///< the place's colour (through, out)
    BoardToneE              m_resultTone = BoardToneE::INK;     ///< the result's colour (a player's is gold)
    bool                    m_cut = false;                      ///< a line below: up to here they go on
    std::vector<BoardCellS> m_cells;                            ///< what the sport adds
};

/** @brief A table. */
struct BoardS
{
    std::string             m_title;                 ///< above it
    std::string             m_note;                  ///< a small line below the title ("" none)
    std::vector<BoardCellS> m_heads;                 ///< the columns' headings (none: no line for them)
    std::vector<BoardRowS>  m_rows;                  ///< from the top
    bool                    m_medals = false;        ///< the final result: medals for the first three
    float                   m_nationAt = 0.50f;      ///< where the nation stands, as a share of the width
    float                   m_alpha = 1.0f;          ///< for fading in
};

/**
 * @brief Draws a table in its panel; the rows are as high as the room allows, up to a comfortable measure.
 * @param[in] ui    the font
 * @param[in] area  the panel
 * @param[in] b     the table
 * @return the lower end of the last row (pixels)
 */
float drawResultTable( const Ui &ui, Rectangle area, const BoardS &b );

/**
 * @brief Which places a table shows: the first ones, and the players further down instead of the last of them.
 * @param[in] count  how many there are
 * @param[in] most   how many rows there are
 * @param[in] human  whether a place (from 0) is a player's
 * @return the places, from 0, in order
 */
std::vector<int> boardPlaces( int count, int most, const std::function<bool( int )> &human );

/**
 * @brief The keys below a result: "Space: go on    Esc: menu" with the keys as caps, centred.
 * @param[in] ui     the font
 * @param[in] text   the parts between wide spaces or middle dots, each "key: what it does"
 * @param[in] x      the middle
 * @param[in] y      top
 * @param[in] size   the text's height
 * @param[in] alpha  for fading in
 */
void drawBoardFoot( const Ui &ui, const std::string &text, float x, float y, float size, float alpha = 1.0f );

}   // namespace coldgold
