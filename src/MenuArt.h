/**
 * @file MenuArt.h
 * @brief The pictures behind the menu: one of each sport and series (assets/textures/menu, made from the game itself by
 *        tools/menu_pictures.py), loaded when first shown and faded into each other, and the small ones of the sports'
 *        tiles.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The menu's pictures. */
class MenuArt
{
public:
    /**
     * @brief Which picture is behind the menu now; a new one fades in once it has been asked for a moment.
     * @param[in] name  the file's name without the ending ("downhill"; "" none: the scene)
     * @param[in] dt    seconds since the last call
     */
    void show( const std::string &name, float dt );

    /** @return the picture covers the whole screen: the scene behind it need not be drawn */
    bool covers() const;

    /**
     * @brief Draws it over the whole screen, moving very slowly, darker where the menu's text stands.
     * @param[in] time  the game's clock (s)
     */
    void draw( float time ) const;

    /**
     * @brief Draws a tile's small picture.
     * @param[in] index  the tile (its place in the sheet)
     * @param[in] to     where
     * @param[in] tint   colour
     * @return it is there (else the caller fills the tile)
     */
    bool tile( int index, Rectangle to, Color tint );

    /** @brief Frees the textures. */
    void unload();

private:
    /** @brief A picture kept. */
    struct SlotS
    {
        std::string m_name;            ///< its file's name
        Texture2D   m_texture = {};    ///< the picture (id 0: the file is missing)
        unsigned    m_used = 0;        ///< when it was shown last (the oldest goes first)
    };

    /** @return the index of a picture, loaded when it is not there */
    int slotOf( const std::string &name );

    std::vector<SlotS> m_slots;              ///< the pictures kept (a few)
    int                m_now = -1;           ///< the picture shown
    int                m_was = -1;           ///< the one it fades out of
    float              m_fade = 1.0f;        ///< 0 the old one .. 1 the new one
    std::string        m_wanted;             ///< the picture asked for
    float              m_wantedFor = 0.0f;   ///< for how long (s)
    unsigned           m_tick = 0;           ///< counts the shows
    Texture2D          m_sheet = {};         ///< the tiles' sheet
    bool               m_sheetTried = false; ///< its file was looked for
};

}   // namespace coldgold
