/**
 * @file MultiPlayer.h
 * @brief What the sports with up to four players at once share: the players' colours, who plays with what (one gamepad
 *        each, the keyboard for the first player without a pad, the computer for the rest), the layout of the split
 *        screen (one picture, two halves, a 2x2 grid) and the chip that tells each quarter whose it is.
 * @author Rene Weller
 */
#pragma once

#include "Input.h"
#include "Ui.h"

#include <string>

namespace coldgold
{

constexpr int MaxPlayers = 4;   ///< players at once

/**
 * @param[in] discipline  a discipline (DisciplineE)
 * @return how many players it takes at the same time (4 for ski cross and short track, else 2)
 */
int maxPlayersOf( int discipline );

/**
 * @param[in] player  0 .. 3
 * @return the player's colour: red, blue, green, yellow
 */
Color playerColor( int player );

/** @brief What one player plays with. */
struct SeatS
{
    int  m_pad = -1;         ///< the raylib gamepad (-1: none)
    bool m_keys = false;     ///< the keyboard
    bool m_computer = false; ///< nothing left for him: the computer plays his racer
};

/** @brief Who plays with what: pads in the order of the players, then the keyboard, then the computer. */
class SeatsS
{
public:
    /**
     * @brief Looks at the gamepads plugged in now and hands them out.
     * @param[in] players  how many play (1 .. 4)
     */
    void assign( int players );

    /**
     * @param[in] player  0 .. 3
     * @return what the player plays with
     */
    const SeatS &seat( int player ) const { return m_seat[player]; }

    /**
     * @param[in] player  0 .. 3
     * @param[in] players how many play (two without a pad share the keyboard: the keys and the arrows)
     * @return "Gamepad 2", "Tastatur", "Computer"
     */
    std::string label( int player, int players ) const;

private:
    SeatS m_seat[MaxPlayers];   ///< the four players' seats
    int   m_pads = 0;           ///< gamepads plugged in
};

/**
 * @param[in]  index  the view (0 .. views-1)
 * @param[in]  views  how many pictures (1 whole, 2 one above the other, 3 or 4 a 2x2 grid)
 * @param[in]  w      the screen's width
 * @param[in]  h      the screen's height
 * @return the part of the screen the view fills
 */
Rectangle viewCell( int index, int views, float w, float h );

/**
 * @brief The chip in a quarter's top middle: the player's colour, his name and what he plays with.
 * @param[in] ui      text
 * @param[in] area    the view's part of the screen
 * @param[in] player  0 .. 3
 * @param[in] players how many play
 * @param[in] device  what he plays with
 * @param[in] s       the scale
 * @param[in] top     its distance from the area's top (before scaling)
 */
void drawPlayerChip( const Ui &ui, Rectangle area, int player, int players, const std::string &device, float s, float top = 22.0f );

/**
 * @brief The seams between the views and a frame in each player's colour.
 * @param[in] views  how many pictures
 * @param[in] w      the screen's width
 * @param[in] h      the screen's height
 */
void drawSeams( int views, float w, float h );

}   // namespace coldgold
