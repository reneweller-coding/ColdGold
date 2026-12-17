/**
 * @file IceHall.h
 * @brief The building round an ice sport's rink, and its open-air cousin: for speed skating (the 400 m oval), short
 *        track, curling and eisstock. Three halls - an old one under a wooden barrel vault with pendant lamps, a modern
 *        one under steel trusses with a grid of bright light panels and a glass end wall, a small club hall with a flat
 *        ceiling and strip lights - and the frozen lake: natural ice with snow banks, scaffold stands, string lights, a
 *        marquee, braziers and the resort's village on the shore.
 *
 * The hall is the environment, not the sport: it builds the walls, roof, trusses, the light grid (bright, even and
 * mirrored in the ice), the stands with their crowd (Fans), the rink's boards, banners lettered with the game's font
 * (assets/textures/hall/banners.png, tools/make_hall_banners.py), and a hanging video cube or scoreboard whose picture
 * the sport may draw (cube()). It may build the ice sheet too (HallSpecS::m_iceMesh), or leave it to the sport.
 *
 * A sport uses it like this:
 *
 *     IceHall hall;
 *     HallSpecS spec;
 *     spec.m_kind = HallKindE::MODERN_STEEL;  spec.m_rinkKind = RinkKindE::OVAL;  spec.m_rink = rinkOf( spec.m_rinkKind );
 *     spec.m_name = "Eisstadion";  spec.m_seed = 3u;
 *     hall.build( spec );                                   // when the venue is built
 *     LightS light = hall.light();                          // the venue's light (indoors: even and bright)
 *     hall.update( figure, cheer, cameraPosition, dt );     // each frame: the crowd
 *     hall.setPanorama( renderer );                         // before the passes (open air: the resort's mountains)
 *     hall.draw( renderer, figure );                        // inside scene( shadowOnly ): shadow, mirror and frame
 *
 * Quality (HallSpecS::m_quality, 0 low .. 2 high) thins the trusses, the seats, the lamps and the crowd.
 *
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "ResortDress.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The kinds of halls. */
enum class HallKindE : int
{
    OLD_WOOD = 0,       ///< an old hall: a wooden barrel vault, plank walls, brass pendant lamps, timber benches
    MODERN_STEEL = 1,   ///< a modern arena: steel trusses, a grid of light panels, glass end walls, coloured seats
    CLUB = 2,           ///< a small club hall: flat ceiling, strip lights, corrugated walls, one stand
    OPEN_AIR = 3,       ///< natural ice on a frozen lake: snow banks, scaffold stands, string lights, the village
    Kinds = 4           ///< how many
};

/** @brief The sports' rinks (the standard sizes rinkOf() gives). */
enum class RinkKindE : int
{
    OVAL = 0,          ///< the 400 m speed skating oval (the boards' outer ring)
    SHORT_TRACK = 1,   ///< the short track rink, 60 by 30 m
    CURLING = 2,       ///< four curling sheets side by side
    EISSTOCK = 3,      ///< a few eisstock lanes
    Rinks = 4          ///< how many
};

/** @brief The rink: a rounded rectangle, the boards' inside face (the ice reaches it); x is its long axis. */
struct RinkS
{
    Vector2 m_centre{};         ///< its middle (x, z)
    float   m_halfX = 93.6f;    ///< half its length (m)
    float   m_halfZ = 38.4f;    ///< half its width (m)
    float   m_corner = 38.4f;   ///< the corners' radius (m; the oval's curves are half circles)
};

/**
 * @param[in] kind  a rink
 * @return its standard size: the oval's outer boards (93.6 x 38.4, round ends), the short track 30 x 15 (corners 8.5),
 *         curling 31 x 10, eisstock 21 x 6
 */
RinkS rinkOf( RinkKindE kind );

/** @brief What to build. */
struct HallSpecS
{
    HallKindE   m_kind = HallKindE::MODERN_STEEL;   ///< the kind of hall
    RinkKindE   m_rinkKind = RinkKindE::OVAL;       ///< which sport's rink (the stands' size, the boards)
    RinkS       m_rink;                             ///< the rink (rinkOf())
    std::string m_name = "Eisarena";                ///< the venue's name (UTF-8): on the video cube and the scoreboard
    unsigned    m_seed = 1u;                        ///< its own randomness (sponsors, seats, crowd)
    int         m_resort = -1;                      ///< open air: the resort it lies in (resorts(); -1: its own pick)
    bool        m_boards = true;                    ///< the rink's boards with the sponsors (the sport's own: false)
    bool        m_iceMesh = true;                   ///< build the ice sheet (SHEET) too (the sport's own: false)
    float       m_fill = -1.0f;                     ///< how full the stands are 0 .. 1 (below 0: the kind's own)
    bool        m_night = false;                    ///< open air: lit for the night (string lights, floods, windows)
    int         m_quality = 2;                      ///< 0 low, 1 medium, 2 high
};

/** @brief What a build made. */
struct HallStatsS
{
    int   m_vertices = 0;        ///< all meshes' vertices
    int   m_spectators = 0;      ///< the crowd
    int   m_lights = 0;          ///< light panels, pendant lamps, strips, string lights
    int   m_banners = 0;         ///< banners
    float m_halfX = 0.0f;        ///< the hall's inside, half its length (m)
    float m_halfZ = 0.0f;        ///< ... half its width
    float m_height = 0.0f;       ///< ... the highest point under the roof (m)
    float m_standTop = 0.0f;     ///< the long stands' highest row (m above the ice)
    int   m_standRows = 0;       ///< ... their rows (0.85 m deep, 0.45 m higher each, the first 2.4 m from the boards)
};

/** @brief An ice hall or an open-air rink. */
class IceHall
{
public:
    IceHall() = default;
    IceHall( const IceHall & ) = delete;
    IceHall &operator=( const IceHall & ) = delete;
    ~IceHall() { unload(); }

    /**
     * @brief Builds it (frees the last one first). Call once the window and the renderer exist.
     * @param[in] spec  what to build
     */
    void build( const HallSpecS &spec );

    /** @brief Frees everything. */
    void unload();

    /**
     * @brief Draws it: walls, roof and lights are left out of the shadow pass (the roof would shade everything), the ice
     *        is left out of the mirror pass (as for every ice).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the crowd's bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /**
     * @brief The crowd moves.
     * @param[in] figure  the bodies
     * @param[in] excite  the crowd's mood 0..1
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float excite, Vector3 camera, float dt ) { m_fans.update( figure, excite, camera, dt ); }

    /**
     * @param[in] weather  a WeatherE (below 0: the hall's own; open air: the resort's)
     * @return the light: indoors even and bright from overhead (the roof hides the sky), open air the resort's
     */
    LightS light( int weather = -1 ) const;

    /**
     * @brief The mountains painted beyond the shore (open air; indoors none: the roof hides them).
     * @param[in,out] r  the renderer
     */
    void setPanorama( Renderer &r ) const;

    /** @return a lit hall or a lit night rink: the sport sets its lamp zone from lampZone() */
    Vector4 lampZone() const { return m_zone; }

    /** @return indoors (a roof) */
    bool indoor() const { return m_spec.m_kind != HallKindE::OPEN_AIR; }

    /** @return the spec it was built from */
    const HallSpecS &spec() const { return m_spec; }

    /** @return the crowd (react() when something happens beside the ice) */
    Fans &fans() { return m_fans; }

    /** @return the places in the middle of each stand (where to react() a cheer) */
    const std::vector<Vector3> &standCentres() const { return m_centres; }

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the ground's height (open air: the shore rising round the lake; indoors 0)
     */
    float groundAt( float x, float z ) const;

    /**
     * @return the video cube's or the scoreboard's picture: the sport may draw into it (BeginTextureMode; its top at v = 1);
     *         built with the venue's name on it
     */
    RenderTexture2D &cube() { return m_cubePicture; }

    /** @return what the last build made */
    const HallStatsS &stats() const { return m_stats; }

    /** @return the resort dressing of an open-air rink (null indoors) */
    const ResortDressing *dressing() const { return m_dress.get(); }

private:
    HallSpecS             m_spec;                ///< what was asked for
    Mesh                  m_ground = {};         ///< open air: the lake, the shore (SNOW)
    Mesh                  m_floor = {};          ///< the hall's floor round the ice and the snow banks (open air) (BUILT)
    Mesh                  m_ice = {};            ///< the ice sheet (SHEET)
    Mesh                  m_props = {};          ///< stands, boards, posts, huts (BUILT)
    Mesh                  m_shell = {};          ///< walls, roof, trusses (BUILT; not in the shadow pass)
    Mesh                  m_signs = {};          ///< the rink boards' sponsors (SIGN)
    Mesh                  m_banners = {};        ///< the hall banners (SCREEN, the banners' atlas)
    Mesh                  m_lamps = {};          ///< lit windows, lamps near the ground (GLOW)
    Mesh                  m_lights = {};         ///< the roof's light panels (GLOW; not in the shadow pass)
    Mesh                  m_screens = {};        ///< the video cube's or the scoreboard's faces (SCREEN)
    RenderTexture2D       m_cubePicture = {};    ///< their picture
    Fans                  m_fans;                ///< the crowd
    std::unique_ptr<ResortDressing> m_dress;      ///< open air: the village, lifts, forest
    std::vector<Vector3>  m_centres;             ///< see standCentres()
    Vector4               m_zone{ -100.0f, 100.0f, 60.0f, 40.0f };   ///< see lampZone()
    float                 m_panoramaY = 0.0f;    ///< the painted mountains' foot (open air)
    float                 m_relief = 0.5f;       ///< open air: how steeply the shore rises
    float                 m_lakeX = 160.0f;      ///< open air: the lake's half length (x)
    float                 m_lakeZ = 100.0f;      ///< ... its half width
    unsigned              m_shoreSeed = 1u;      ///< the shore's shape
    HallStatsS            m_stats;               ///< see stats()
};

/** @brief Frees the banners' atlas and the font (at the end of the program, before the window closes). */
void releaseHallTextures();

}   // namespace coldgold
