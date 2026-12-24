/**
 * @file World.h
 * @brief The scenery of a hill, built from its geometry: the valley and the mountains, the landing hill's snow, the
 *        inrun on its pillars, the start hut, the judges' tower, boards, flags, the forest and the crowd.
 * @author Rene Weller
 */
#pragma once

#include "VideoWall.h"
#include "Hill.h"
#include "LightBeams.h"
#include "Props.h"
#include "Renderer.h"
#include "ResortDress.h"
#include "Wind.h"

#include <vector>

namespace coldgold
{

class MeshBuilder;

constexpr float InrunDeckHalf = 1.8f;   ///< the inrun's deck from its middle to the inner face of a wall (m)

/**
 * @brief The inrun's own shape, from the start platform to the edge: the deck with the two ice grooves, the walls, the
 *        slab under it. Every face is wound towards where it is seen from (up, into the track, out, down), as the
 *        back faces are culled; the checks (JumpCheck.cpp) look at it without a window.
 * @param[in,out] mb  the mesh
 * @param[in]     h   the hill
 */
void inrunShape( MeshBuilder &mb, const Hill &h );

/** @brief A hill's scenery. */
class World
{
public:
    /**
     * @brief Builds the scenery.
     * @param[in] hill     the hill
     * @param[in] quality  the graphics level 0..2 (a resort's dressing has three)
     * @param[in] night    the lamps and windows of the resort's village are lit
     */
    void build( const Hill &hill, int quality = 2, bool night = false );

    /**
     * @brief Builds the resort's dressing again where the graphics level or the time of day changed (a hill without a
     *        resort has none).
     * @param[in] quality  the graphics level 0..2
     * @param[in] night    the lamps and windows are lit
     */
    void dress( int quality, bool night );

    /** @brief Frees the meshes. */
    void unload();

    /** @return the TV: the video wall, the cranes, the cameramen (its picture is captured before each frame) */
    VideoWall &tv() { return m_tv; }

    /**
     * @brief Draws everything that stands still.
     * @param[in,out] r      the renderer
     * @param[in]     night  the lamps glow
     */
    void draw( Renderer &r, bool night ) const;

    /**
     * @brief The box the floodlights light: start and end along the hill, half its width.
     * @return x0, x1, half width
     */
    Vector3 lampZone() const;

    /**
     * @brief Draws the wind flags.
     * @param[in,out] r     the renderer
     * @param[in]     wind  the wind
     * @param[in]     time  seconds
     */
    void drawFlags( Renderer &r, const Wind &wind, float time ) const;

    /**
     * @brief Paints a stretch of the inrun's table (the take-off zone).
     * @param[in,out] r     the renderer
     * @param[in]     from  metres before the edge where the stretch starts
     * @param[in]     to    metres before the edge where it ends (less than from)
     * @param[in]     tint  its colour
     * @param[in]     glow  in its own light (else paint, lit and shaded like the deck)
     */
    void drawTableZone( Renderer &r, float from, float to, Color tint, bool glow ) const;

    /**
     * @brief Draws a lower gate's bar across the inrun (the top gate's bar is part of the hill).
     * @param[in,out] r  the renderer
     * @param[in]     u  metres below the top gate
     */
    void drawGateBar( Renderer &r, float u ) const;

    /**
     * @brief The terrain's height.
     * @param[in] x  along the hill
     * @param[in] z  across
     * @return y
     */
    float terrainY( float x, float z ) const;

    /**
     * @brief Where the crowd stands (for the camera's last shot).
     * @return a point among them
     */
    Vector3 crowdCentre() const { return m_crowdCentre; }

    /**
     * @brief Where the animated fans stand (in front of the crowd, at the boards).
     * @return their feet
     */
    const std::vector<Vector3> &fanSpots() const { return m_fanSpots; }

    /** @return the spectators in the stands and along the landing hill (Fans dresses them) */
    const std::vector<SpectatorS> &spectators() const { return m_spectators; }

    /** @return the floodlights' beams (drawn at night, see LightBeams.h) */
    const std::vector<BeamS> &beams() const { return m_beams; }
    /** @return the floodlights that light the snow: the beams, and the last masts' wide ones over the outrun */
    const std::vector<BeamS> &floods() const { return m_floods; }

    /**
     * @brief The hill's mountain panorama for this frame (Renderer::setPanorama()): each hill its own, its foot at the
     *        rim of the mountains round the valley.
     * @param[in,out] r  the renderer
     */
    void setPanorama( Renderer &r ) const { r.setPanorama( m_panorama, m_panoramaY, m_panoramaTurn ); }

private:
    const Hill          *m_hill = nullptr;                     ///< the hill
    std::vector<Vector2> m_inrunXY;                            ///< inrun points (x, y) for the terrain under it
    std::vector<Mesh>    m_meshes;                             ///< everything static, drawn plain
    int                  m_treeMesh = -1;                      ///< the one with the trees (they sway)
    Mesh                 m_terrain = {};                       ///< the valley near the hill
    Mesh                 m_far = {};                           ///< the mountains
    Mesh                 m_slope = {};                         ///< the landing hill's snow
    Mesh                 m_flag = {};                          ///< one flag (unit, along +x)
    Mesh                 m_patch = {};                         ///< a unit square of paint (x 0..1 along, z -0.5..0.5)
    Mesh                 m_gateBar = {};                       ///< a gate's bar on its posts (x along, y the deck's normal)
    Mesh                 m_lamps = {};                         ///< the floodlights' lamps
    Mesh                 m_signs = {};                         ///< boards and banners (SurfaceE::SIGN)
    Mesh                 m_banners = {};                       ///< the fans' banners and the flags on the stands
    std::vector<Vector3> m_flagPoles;                          ///< where the flags fly (top of the pole)
    Vector3              m_crowdCentre{};                      ///< see crowdCentre()
    std::vector<Vector3> m_fanSpots;                           ///< see fanSpots()
    std::vector<SpectatorS> m_spectators;                      ///< see spectators()
    std::vector<BeamS>   m_beams;                              ///< see beams()
    std::vector<BeamS>   m_floods;                             ///< see floods()
    float                m_xMin = 0, m_xMax = 0, m_zMax = 0;   ///< the near terrain's extent
    VideoWall            m_tv;                                 ///< the video wall, the TV cranes, the crews
    int                  m_panorama = P_NONE;                  ///< see setPanorama()
    float                m_panoramaY = 0.0f;                   ///< ... its foot's height
    float                m_panoramaTurn = 0.0f;                ///< ... how far it is turned
    const ResortS       *m_resort = nullptr;                   ///< the hill's resort (null: a classic hill with its own scenery)
    ResortDressing       m_dress;                              ///< the resort's village, lifts, forest and lamps
    int                  m_dressQuality = -1;                  ///< the level it was built for
    bool                 m_dressNight = false;                 ///< ... lit
    float                m_reliefScale = 1.0f;                 ///< how high the land beside the valley rises against the classic hills'
    WaterE               m_waterKind = WaterE::NONE;           ///< the water below
    float                m_waterY = 0.0f;                      ///< ... its surface's height
    Vector2              m_waterC{};                           ///< ... the middle of its ellipse (x, z)
    Vector2              m_waterR{};                           ///< ... its half axes
    Mesh                 m_water = {};                         ///< ... its surface
    std::vector<Vector3> m_terraces;                           ///< level benches for the resort's hamlets: x, the bench's height, z

    /**
     * @brief The valley floor along the hill (without the sides).
     * @param[in] x  along the hill
     * @return y
     */
    float baseY( float x ) const;

    /**
     * @brief The terrain before the hamlets' benches and the water are cut into it.
     * @param[in] x  along the hill
     * @param[in] z  across
     * @return y
     */
    float terrainRaw( float x, float z ) const;

    /**
     * @brief Half the width that is kept free around the hill and the inrun.
     * @param[in] x  along the hill
     * @return metres
     */
    float clearHalfWidth( float x ) const;

    /** @brief Builds the near terrain and the mountains. */
    void buildTerrain();
    /** @brief Builds the landing hill's snow. */
    void buildSlope();
    /** @brief Builds the inrun, the start, the tower, the boards, the masts. */
    void buildStructures();
    /** @brief Builds the forest. */
    void buildTrees();
    /** @brief Builds the stands and the crowd. */
    void buildCrowd();
    /** @brief Builds the TV: the video wall, the cranes, the cameramen and photographers. */
    void buildTv();
    /** @brief Chooses the hill's mountain panorama and where its foot stands. */
    void buildPanorama();
    /** @brief Lays out the water below the hill (the bowl of the terrain and the surface). */
    void buildWater();
    /** @brief Lays out the benches for the resort's hamlets. */
    void buildBenches();
    /** @brief Builds the resort's dressing round the hill, the corridor of the hill and the water kept free. */
    void buildDressing();
};

}   // namespace coldgold
