/**
 * @file ResortDress.h
 * @brief Dresses a venue's surroundings in the look of its resort: the village (chalets, Nordic wooden houses, stone
 *        houses, log lodges, concrete boxes, a city's towers, tiled halls with a pagoda), hotels with their signs,
 *        lift lines (masts, cables, gondolas or chairs, stations), the forest with the resort's mix of trees and its tree
 *        line, street lamps and floodlight masts - round an area, keeping a corridor (the course) and a core (the
 *        venue itself) free.
 *
 * Any sport's venue builder uses it the same way:
 *
 *     ResortDressing dress;
 *     DressAreaS     area;
 *     area.m_centre = ...; area.m_ground = [&]( float x, float z ) { return groundAt( x, z ); };
 *     area.keepOutPath( courseCentreLine, 30.0f );
 *     dress.build( resort( index ), area, quality, night );   // once, when the venue is built
 *     dress.draw( renderer );                                 // in the scene() lambda, shadow pass included
 *
 * It makes four meshes - buildings (SurfaceE::BUILT), their signs (SIGN), lamps and lit windows (GLOW), the forest
 * (TREE) - so a whole resort costs four draw calls in each pass (the forest cell by cell as every forest does).
 *
 * The resort lives (ResortLife.cpp, medium and high graphics): the gondolas and chairs ride their ropes (one mesh,
 * moved each frame), smoke drifts from the chimneys with the wind, a snow groomer crawls up and down a slope away from
 * the course (its lamps lit at night), and on a floodlit night or at a big event (setBigEvent()) a television
 * helicopter crosses the sky now and then. All of it moves with the renderer's time, the same for every seed.
 *
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"
#include "Renderer.h"
#include "Resort.h"

#include <functional>
#include <vector>

namespace coldgold
{

/** @brief A capsule of the ground that stays free: a stretch of the course with a half width, or a disc (a == b). */
struct KeepOutS
{
    Vector2 m_a{};         ///< one end (x, z)
    Vector2 m_b{};         ///< the other end
    float   m_half = 20.0f;   ///< half its width (m)
};

/** @brief Where the dressing goes. */
struct DressAreaS
{
    Vector3               m_centre{};          ///< the venue's middle (its ground height decides the tree line)
    float                 m_inner = 90.0f;     ///< nothing within this distance of the middle (the venue's own core, m)
    float                 m_radius = 650.0f;   ///< the dressing reaches this far (m)
    std::vector<KeepOutS> m_keepOut;           ///< the course and whatever else must stay free
    Vector3               m_view{};            ///< what the buildings face (the course's middle; default the centre)
    std::function<float( float, float )> m_ground;   ///< the ground's height (x, z); empty: flat at the centre's height
    float                 m_floodSpacing = 0.0f;     ///< floodlight masts along the keep-out stretches, this far apart (m; 0 none)
    float                 m_floodReach = 0.0f;       ///< ... only within this distance of the middle (0: all the area)
    std::vector<Vector2>  m_hamletSites;             ///< where the hamlets go first (level ground the venue made for them: x, z)

    /**
     * @brief Keeps a path free: a capsule for each stretch.
     * @param[in] points  the path's points (x, z)
     * @param[in] half    half the width kept free (m)
     */
    void keepOutPath( const std::vector<Vector2> &points, float half );

    /**
     * @brief Keeps a rectangle free (the capsule of its middle line, thick as half its width).
     * @param[in] centre  its middle (x, z)
     * @param[in] halfX   half its length along x (m)
     * @param[in] halfZ   half its length along z (m)
     */
    void keepOutBox( Vector2 centre, float halfX, float halfZ );

    /**
     * @param[in] x       world x
     * @param[in] z       world z
     * @param[in] margin  extra distance (m)
     * @return the place lies in the core or within a keep-out stretch (plus the margin)
     */
    bool blocked( float x, float z, float margin ) const;

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the ground's height there
     */
    float height( float x, float z ) const { return m_ground ? m_ground( x, z ) : m_centre.y; }
};

/** @brief What a build made (to read in a preview or a check). */
struct DressStatsS
{
    int m_houses = 0;       ///< houses and other small buildings
    int m_hotels = 0;       ///< hotels, lodges, towers
    int m_masts = 0;        ///< lift masts
    int m_cabins = 0;       ///< gondolas and chairs
    int m_trees = 0;        ///< trees
    int m_lamps = 0;        ///< street lamps and floodlight masts
    int m_vertices = 0;     ///< all vertices of the four meshes
};

/**
 * @brief Whether the coming venues dress for a big event (the winter games): a television helicopter over them now and
 *        then (a floodlit night has one anyway). Read when a dressing is built.
 * @param[in] big  a big event
 */
void setBigEvent( bool big );

/** @brief One resort's dressing round an area: four meshes. */
class ResortDressing
{
public:
    ResortDressing() = default;
    ResortDressing( const ResortDressing & ) = delete;
    ResortDressing &operator=( const ResortDressing & ) = delete;
    ~ResortDressing() { unload(); }

    /**
     * @brief Builds it (frees the last one first).
     * @param[in] r        the resort
     * @param[in] area     where
     * @param[in] quality  0 low (half the trees, plain houses, no gondolas), 1 medium, 2 high (all the detail)
     * @param[in] night    the windows and lamps lit
     * @param[in] seed     the venue's own seed, mixed into the resort's (two venues in a resort differ)
     */
    void build( const ResortS &r, const DressAreaS &area, int quality, bool night, unsigned seed = 0u );

    /**
     * @brief Draws it: the buildings, signs, lamps and forest (inside the shadow, mirror and TV passes too).
     * @param[in,out] r  the renderer
     */
    void draw( Renderer &r ) const;

    /** @brief Frees the meshes. */
    void unload();

    /** @return what the last build made */
    const DressStatsS &stats() const { return m_stats; }

    /** @return the heads of the lamps and floodlights (where beams and glow sprites belong) */
    const std::vector<Vector3> &lampHeads() const { return m_heads; }

    /** @return the middles of its hamlets (the villages' centres: where a camera looks at the houses) */
    const std::vector<Vector3> &hamletCentres() const { return m_hamlets; }

    /** @return the forest's mesh (VideoWall::avoid() takes it so the director's cameras do not look through trees) */
    const Mesh &forest() const { return m_trees; }

private:
    /** @brief A lift's rope: the loop its carriers ride, up one cable and down the other. */
    struct RopeS
    {
        std::vector<Vector3> m_points;   ///< the loop's corners (the cable at each mast), closed back to the first
        std::vector<float>   m_at;       ///< the length along the loop at each corner (one more: the whole loop)
        float                m_speed = 2.5f;   ///< how fast it runs (m/s)
    };
    /** @brief A gondola or a chair: its vertices in m_rides and where on its rope it hung when built. */
    struct RideS
    {
        int     m_rope = 0;     ///< its rope
        int     m_first = 0;    ///< its first vertex
        int     m_count = 0;    ///< its vertices
        float   m_s0 = 0.0f;    ///< its place along the rope at the time 0 (m)
        Vector3 m_hang0{};      ///< where it hung when built
    };

    /**
     * @param[in] rope  a rope
     * @param[in] s     a length along its loop (m; any, wrapped)
     * @return the point of the cable there, sagging between the masts
     */
    static Vector3 ropeAt( const RopeS &rope, float s );

    /**
     * @brief The living parts' own meshes (the groomer, the helicopter), after build() has planned them.
     * @param[in] centre  the venue's middle (the helicopter's sky)
     */
    void buildLife( Vector3 centre );

    /**
     * @brief Draws the living parts: moves the carriers to the renderer's time, the groomer and the helicopter, and
     *        leaves the chimneys' smoke for the end of the scene.
     * @param[in,out] r  the renderer
     */
    void drawLife( Renderer &r ) const;

    Mesh                 m_props = {};    ///< buildings, masts, cables (BUILT)
    Mesh                 m_signs = {};    ///< the hotels' boards (SIGN)
    Mesh                 m_lamps = {};    ///< lit windows, lamps (GLOW)
    Mesh                 m_trees = {};    ///< the forest (TREE)
    std::vector<Vector3> m_heads;         ///< see lampHeads()
    std::vector<Vector3> m_hamlets;       ///< see hamletCentres()
    DressStatsS          m_stats;         ///< see stats()

    // The living parts (ResortLife.cpp).
    mutable Mesh         m_rides = {};    ///< the gondolas and chairs (BUILT), moved along their ropes each frame
    std::vector<float>   m_rideBase;      ///< their vertices as built
    std::vector<RopeS>   m_ropes;         ///< the lifts' ropes
    std::vector<RideS>   m_rideList;      ///< the carriers
    mutable float        m_rideTime = -1.0f;   ///< the time they were last moved to
    std::vector<Vector4> m_chimneys;      ///< the chimneys' tops (x, y, z) and each one's own phase (w)
    std::vector<Vector3> m_groomPath;     ///< the groomer's way up the slope (it drives up and back down)
    std::vector<float>   m_groomAt;       ///< the length along it at each point
    Mesh                 m_groomer = {};  ///< the groomer (BUILT; local: z ahead, y up)
    Mesh                 m_groomerLit = {};   ///< its lamps (GLOW at night, else glass)
    Mesh                 m_heli = {};     ///< the helicopter (BUILT)
    Mesh                 m_heliLit = {};  ///< its blinking lights (GLOW, at night)
    Mesh                 m_rotor = {};    ///< its main rotor's two blades (BUILT)
    Vector3              m_heliCentre{};  ///< the middle of its sky
    float                m_heliReach = 0.0f;   ///< how far out it crosses (0: no helicopter)
    bool                 m_lifeNight = false;  ///< built for the night
    int                  m_lifeQuality = 0;    ///< built at this quality
    unsigned             m_lifeSeed = 0u;      ///< the venue's seed (the groomer's and helicopter's timing)
};

}   // namespace coldgold
