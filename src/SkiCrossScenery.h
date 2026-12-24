/**
 * @file SkiCrossScenery.h
 * @brief What a ski cross course looks like: the groomed track with its snow walls and blue dye lines, the ground and
 *        the mountains round it, forest, the orange fences, the start house with its four gates on top of the ramp,
 *        the finish arena with its stands and video wall, TV cameras, spectators along the fences, floodlight masts
 *        at night.
 * @author Rene Weller
 */
#pragma once

#include "LightBeams.h"
#include "Props.h"
#include "Resort.h"
#include "ResortDress.h"
#include "SkiCrossCourse.h"
#include "VideoWall.h"

#include <raylib.h>

#include <memory>
#include <vector>

namespace coldgold
{

/** @brief The scenery's meshes. */
struct SxSceneryS
{
    Mesh                 m_track = {};     ///< the groomed track (PISTE)
    Mesh                 m_walls = {};     ///< the snow walls beside it
    Mesh                 m_terrain = {};   ///< the ground round the course
    Mesh                 m_far = {};       ///< the mountains
    Mesh                 m_trees = {};     ///< forest
    Mesh                 m_props = {};     ///< fences, the start house, the finish, the masts
    Mesh                 m_signs = {};     ///< the sponsors' banners, the finish's (SurfaceE::SIGN)
    Mesh                 m_lines = {};     ///< the blue dye lines, the finish line
    Mesh                 m_lamps = {};     ///< the floodlights' lamps (GLOW)
    std::vector<BeamS>   m_floods;         ///< the floodlights' beams
    Mesh                 m_gateBar = {};   ///< one gate's bar (its hinge at the origin, across x, rising along y)
    std::vector<Vector3> m_fanSpots;       ///< where the animated fans stand
    std::vector<Vector3> m_fanLook;        ///< ... what each looks at
    std::vector<SpectatorS> m_spectators;  ///< the crowd behind the fences and in the stands (dressed by Fans)
    Vector3              m_zone{};         ///< the floodlights' zone: x from, x to, half width in z
    VideoWall            m_tv;             ///< the video wall, the TV crane and cameramen, the photographers
    float                m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond (Renderer::setPanorama())
    std::unique_ptr<ResortDressing> m_dressFinish;   ///< the resort's village, lifts and lamps round the finish arena
    std::unique_ptr<ResortDressing> m_dressStart;    ///< ... round the start house
    Vector3              m_zoneStart{};    ///< the start's middle (the dressing is drawn near the camera only)
    Vector3              m_zoneFinish{};   ///< the finish's middle

    /**
     * @brief Builds it.
     * @param[in] c        the course
     * @param[in] night    floodlights
     * @param[in] resort   the resort it lies in (its trees, tree line and dressing), or null
     * @param[in] quality  0 low .. 2 high (the graphics setting)
     */
    void build( const SxCourse &c, bool night, const ResortS *resort = nullptr, int quality = 2 );

    /**
     * @brief Draws the resort's dressing (the villages round the start and the finish, as near as the camera is).
     * @param[in,out] r    the renderer
     * @param[in]     eye  the camera's place
     */
    void drawDressing( Renderer &r, Vector3 eye ) const;

    /** @brief Frees the meshes. */
    void unload();
};

}   // namespace coldgold
