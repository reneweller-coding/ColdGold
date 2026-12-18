/**
 * @file SkateVenue.h
 * @brief Where the skaters race: the outdoor 400 m oval in a mountain valley (the warm-up lane inside, two racing
 *        lanes with their lines and rubber blocks, the start and finish lines, snow banks, stands on both straights,
 *        floodlight masts, a village and forest on the slopes), and the short track rink at night (60 by 30 m inside
 *        padded boards, the blocks of the curves, stands, floodlights).
 *
 * The ice is one flat mesh drawn as SurfaceE::SHEET (glossy ice), its lines in the mesh's own colours, so that the
 * renderer's mirrored reflections can be turned on for it later (SkateVenue::draw() is the one place it is drawn).
 *
 * @author Rene Weller
 */
#pragma once

#include "VideoWall.h"
#include "Fans.h"
#include "MeshBuilder.h"
#include "IceHall.h"
#include "SkateCore.h"
#include "SkateSites.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief A line across the lanes painted on the ice: a start line or the finish. */
struct CrossLineS
{
    float m_t = 0.0f;       ///< where (track coordinate)
    float m_d0 = 0.0f;      ///< from this distance out from the inner edge
    float m_d1 = 8.0f;      ///< to this one
    float m_width = 0.05f;  ///< its width (m)
    Color m_color = { 30, 30, 36, 255 };   ///< its paint
};

/** @brief A venue's meshes and the places of its people. */
class SkateVenue
{
public:
    /**
     * @brief Builds the outdoor 400 m oval.
     * @param[in] o      the oval
     * @param[in] lines  the start and finish lines
     * @param[in] seed   scenery
     * @param[in] night  floodlit (the village's windows lit)
     */
    void buildLong( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night );

    /**
     * @brief Builds the short track rink.
     * @param[in] o      the oval
     * @param[in] lines  the start and finish lines
     * @param[in] seed   scenery
     */
    void buildShort( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed );

    /**
     * @brief Builds a venue of SkateSites.h round the 400 m oval: the lanes' ice and lines on the ice of an IceHall (hall
     *        or open air), its blocks, boards, stands and crowd. The classic venue (SkateSiteS::m_classic) is buildLong().
     * @param[in] site     the venue
     * @param[in] o        the oval
     * @param[in] lines    the start and finish lines
     * @param[in] seed     scenery
     * @param[in] night    open air: floodlit
     * @param[in] quality  0 low .. 2 high (crowd, trusses)
     */
    void buildLongSite( const SkateSiteS &site, const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night, int quality );

    /**
     * @brief Builds a venue of SkateSites.h round the short track rink (padding and its banners on the ice of an IceHall).
     * @param[in] site     the venue
     * @param[in] o        the oval
     * @param[in] lines    the start and finish lines
     * @param[in] seed     scenery
     * @param[in] night    open air: floodlit
     * @param[in] quality  0 low .. 2 high
     */
    void buildShortSite( const SkateSiteS &site, const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, bool night, int quality );

    /** @return the venue's light (hall: even from above; open air: the resort's at this weather); null light for the classic ones */
    bool hasHall() const { return m_hall != nullptr; }

    /**
     * @param[in] weather  a WeatherE (open air; below 0 the hall's own)
     * @return the light of the hall or the open-air rink (only with hasHall())
     */
    LightS hallLight( int weather ) const { return m_hall->light( weather ); }

    /** @return the hall's crowd (react() on a cheer; null for the classic venues) */
    IceHall *hall() { return m_hall.get(); }

    /**
     * @brief The TV at the outdoor oval: the video wall in the infield facing the main stand, cranes at the finish
     *        and in the first curve, cameramen in the curves' infield and by the finish, photographers past the line.
     * @param[in] o        the oval
     * @param[in] tFinish  the finish line (track coordinate)
     * @param[in] name     the banner's text
     */
    void buildTv( const OvalS &o, float tFinish, const std::string &name, bool cranes = true );

    /** @return the TV (the sport captures its picture before each frame; draw() draws it) */
    VideoWall &tv() { return m_tv; }

    /**
     * @brief The timing tower's clock.
     * @param[in] seconds  the race clock (shown as M:SS.hh; the digits are rebuilt when it changes)
     */
    void setClock( float seconds );

    /** @brief Frees the meshes. */
    void unload();

    /**
     * @brief Draws the venue (the ice as SurfaceE::SHEET; inside a frame, also into the shadow map).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the fans' bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /**
     * @brief The fans move.
     * @param[in] figure  the bodies
     * @param[in] cheer   the crowd's mood
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float cheer, Vector3 camera, float dt )
    {
        m_fans.update( figure, cheer, camera, dt );
        if ( m_hall ) m_hall->update( figure, cheer, camera, dt );
    }

    /** @return where the floodlights reach: x from, x to, half width along z, fall-off (m) */
    Vector4 lampZone() const { return m_hall ? m_hall->lampZone() : m_zone; }

    /** @return the coaches' spots in the infield, each with the point it faces */
    const std::vector<std::pair<Vector3, Vector3>> &coachSpots() const { return m_coaches; }

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the ground's height there (the valley's floor 0, the mountains rising)
     */
    float groundAt( float x, float z ) const;

    /**
     * @brief The mountains painted beyond the valley for the frame (before the shadow pass): a valley town's.
     * @param[in,out] r  the renderer
     */
    void setPanorama( Renderer &r ) const
    {
        if ( m_hall )
            m_hall->setPanorama( r );
        else
            r.setPanorama( P_VALLEY, m_panoramaY, 0.4f * static_cast<float>( m_seed ) );
    }

private:
    Mesh m_ice = {};      ///< the ice with its lines (SHEET)
    Mesh m_iceFill = {};  ///< a hall's ice outside the lanes: the infield and the margin to the boards (SHEET)
    std::unique_ptr<IceHall> m_hall;   ///< a venue of SkateSites.h: the building or the open-air rink round the ice
    Mesh m_ground = {};   ///< snow: the valley and the mountains
    Mesh m_venueSnow = {};   ///< snow: the infield, the banks, round the venue
    Mesh m_props = {};    ///< stands, boards, padding, masts, tents, houses
    Mesh m_signs = {};    ///< the sponsors' boards and banners (SurfaceE::SIGN)
    Mesh m_lamps = {};    ///< floodlights, windows (they glow)
    Mesh m_clockLamps = {};   ///< the timing tower's lit digits (setClock())
    Vector3 m_towerAt = { 0.0f, -1.0f, 0.0f };   ///< the timing tower (below ground: none)
    int     m_clockShown = -1;   ///< the hundredths the digits show now
    Mesh m_trees = {};    ///< forest
    Fans m_fans;          ///< animated fans by the ice
    VideoWall m_tv;            ///< the video wall, the TV cranes and cameramen, the photographers (buildTv())
    std::vector<std::pair<Vector3, Vector3>> m_coaches;   ///< the coaches' spots and what they face
    Vector4 m_zone{ -100.0f, 100.0f, 60.0f, 40.0f };      ///< see lampZone()
    float   m_flat = 260.0f;   ///< the valley's floor reaches so far along x (m)
    float   m_flatZ = 190.0f;  ///< ... along z
    unsigned m_seed = 1;       ///< the mountains' shape
    float    m_panoramaY = 0.0f;   ///< the painted mountains' foot (setPanorama())

    /**
     * @brief The short track rink's ice, blocks, padding and coaches, then the classic valley or a hall round them.
     * @param[in] o        the oval
     * @param[in] lines    the start and finish lines
     * @param[in] seed     scenery
     * @param[in] site     the venue (null: the classic night rink)
     * @param[in] night    open air: floodlit
     * @param[in] quality  0 low .. 2 high
     */
    void buildShortBody( const OvalS &o, const std::vector<CrossLineS> &lines, unsigned seed, const SkateSiteS *site, bool night, int quality );

    /**
     * @brief The valley, the mountains, the forest and a village around the venue.
     * @param[in,out] props  houses go here
     * @param[in,out] lamps  their lit windows
     * @param[in]     night  the windows lit
     * @param[in,out] rng    randomness
     */
    void buildValley( MeshBuilder &props, MeshBuilder &lamps, bool night, Rng &rng );
};

}   // namespace coldgold
