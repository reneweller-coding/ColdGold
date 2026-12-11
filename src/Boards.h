/**
 * @file Boards.h
 * @brief The venues' boards, banners and flags: cells of one lettered atlas (assets/textures/world/boards.png, made by
 *        tools/make_boards.py) on quads drawn with SurfaceE::SIGN. The sponsors are fictional, the flags the real
 *        designs of the nations the fields come from. A sign reads the right way round from both of its sides.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <string>

namespace coldgold
{

/** @brief The kinds of cells in the atlas. */
enum class SignE : int
{
    SPONSOR = 0,   ///< a sponsor's board, 4 : 1 (32 of them: 20 sponsors, 12 of them again in other colours)
    BANNER = 1,    ///< a long banner, 8 : 1 (BannerE)
    FLAG = 2,      ///< a national flag, 3 : 2 (Nations.cpp's order)
    FAN = 3        ///< a fans' banner painted on a bed sheet, 4 : 1 (8 of them)
};

/** @brief The long banners. */
enum BannerE : int
{
    B_START = 0,    ///< START, chequered ends
    B_FINISH = 1,   ///< ZIEL / FINISH
    B_EVENT = 2,    ///< the event: COLD GOLD WELTCUP
    B_TIMING = 3,   ///< the timekeeper (on the timing boards and the towers)
    B_SKIS = 4,     ///< a ski maker's
    B_WATER = 5,    ///< a mineral water's
    B_RADIO = 6,    ///< a radio's
    B_GAMES = 7     ///< the winter games
};

constexpr int SponsorCells = 32;   ///< sponsor boards in the atlas
constexpr int FanCells = 8;        ///< fans' banners in the atlas

/**
 * @param[in] kind   the kind of cell
 * @param[in] index  which (wrapped to the kind's count)
 * @return its texture coordinates: left, top, right, bottom (a little inside, so the mipmaps keep to the cell)
 */
Vector4 signCell( SignE kind, int index );

/**
 * @param[in] code  a nation's three letters
 * @return its flag's cell
 */
Vector4 flagCell( const std::string &code );

/**
 * @brief The sponsor of a venue's k-th board: each venue its own order (by its seed), neighbours never alike.
 * @param[in] seed  the venue's
 * @param[in] k     the board's number along a fence
 * @return a sponsor cell's index
 */
int venueSponsor( unsigned seed, int k );

/**
 * @brief A sign: the quad standing on the line from a to b, up its height; its cell reads from a to b seen from the
 *        side where a is on the left (and, mirrored back by the shader, the right way round from the other).
 * @param[in,out] mb    the mesh (draw it with SurfaceE::SIGN)
 * @param[in]     a     its foot's left end
 * @param[in]     b     its foot's right end
 * @param[in]     up    from the foot to the top
 * @param[in]     cell  its cell (signCell(), flagCell())
 * @param[in]     tint  a colour over the picture (white: as lettered)
 */
void addSign( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 up, Vector4 cell, Color tint = WHITE );

/**
 * @brief A piece of a sign: as addSign(), the quad carrying only a stretch of its cell (a board bent round a curve,
 *        built piece by piece); from behind the whole board reads the right way round.
 * @param[in,out] mb    the mesh (SurfaceE::SIGN)
 * @param[in]     a     the piece's foot, left end
 * @param[in]     b     ... right end
 * @param[in]     up    from the foot to the top
 * @param[in]     cell  the whole board's cell
 * @param[in]     t0    where in the cell (0 its left .. 1 its right) the piece starts
 * @param[in]     t1    ... ends
 */
void addSignPart( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 up, Vector4 cell, float t0, float t1 );

/**
 * @brief A flag hanging from a pole's top in folds that lift in a breeze (fixed, not moving): a sign bent along its
 *        length.
 * @param[in,out] mb      the mesh (SurfaceE::SIGN)
 * @param[in]     top     the pole's top (the flag's upper hoist corner)
 * @param[in]     along   the direction it flies to (level)
 * @param[in]     length  its length (m; its height two thirds of it)
 * @param[in]     code    the nation
 * @param[in]     phase   where its folds lie (each flag its own)
 */
void addFlag( MeshBuilder &mb, Vector3 top, Vector3 along, float length, const std::string &code, float phase );

}   // namespace coldgold
