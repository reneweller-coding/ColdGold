/**
 * @file SkimoScene.h
 * @brief The ski mountaineering venue's scenery: the snow of the mountain and the peaks around, the skin track, the
 *        steps of the bootpack with its ropes, the transition areas, the descent's piste with its gates and kicker,
 *        the stadium with the start, the finish and the stands, the forest, the fans, floodlights at night, a chairlift
 *        at the resort.
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "LightBeams.h"
#include "MeshBuilder.h"
#include "Renderer.h"
#include "SkimoCourse.h"

#include <vector>

namespace coldgold
{

/** @brief The scenery. */
class SkimoScene
{
public:
    /**
     * @brief Builds it.
     * @param[in] course  the course
     * @param[in] light   the light (the floodlights at night)
     */
    void build( const SkimoCourse &course, const LightS &light );
    /** @brief Frees it. */
    void unload();

    /**
     * @brief Draws the scenery (not the racers).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the fans' bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /**
     * @brief Moves the fans.
     * @param[in] figure  the bodies and clips
     * @param[in] excite  the crowd's mood
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float excite, Vector3 camera, float dt );

    /** @return where the stadium's middle is (the crowd's sound) */
    Vector3 stadium() const { return m_stadium; }

    /** @return the foot of the mountains painted beyond the peaks (Renderer::setPanorama()) */
    float panoramaY() const { return m_panoramaY; }

    /** @return the floodlights' beams (at night) */
    const std::vector<BeamS> &floods() const { return m_floods; }

private:
    Mesh    m_snow = {};    ///< the mountain near the course
    Mesh    m_far = {};     ///< the peaks around
    float   m_panoramaY = 0.0f;   ///< see panoramaY()
    Mesh    m_track = {};   ///< the skin track and the descent's piste
    Mesh    m_marks = {};   ///< the skins' grooves in the track, the steps
    Mesh    m_trees = {};   ///< forest
    Mesh    m_props = {};   ///< arches, boards, ropes, gates, the kicker, the stands, the lift
    Mesh    m_signs = {};   ///< the sponsors' boards, the arches' banners (SurfaceE::SIGN)
    Mesh    m_lamps = {};   ///< floodlights
    std::vector<BeamS> m_floods;   ///< their beams
    Fans    m_fans;         ///< fans beside the bootpack, the transitions and the finish
    Vector3 m_stadium{};    ///< the stadium's middle
    bool    m_lampsOn = false;   ///< floodlights (at night)
};

}   // namespace coldgold
