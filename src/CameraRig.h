/**
 * @file CameraRig.h
 * @brief The camera: above the start, low behind the jumper in the inrun, behind and above him in the air (the slope
 *        falling away under him), swinging aside for the landing, a television view as an alternative.
 * @author Rene Weller
 */
#pragma once

#include "Jumper.h"
#include "World.h"

namespace coldgold
{

/** @brief Which view. */
enum class ViewE
{
    CHASE,   ///< behind the jumper
    TV,      ///< from the side, as on television
    COUNT    ///< how many
};

/** @brief Follows the jump. */
class CameraRig
{
public:
    /**
     * @brief Places the camera at the start.
     * @param[in] jumper  the jump
     */
    void reset( const Jumper &jumper );

    /**
     * @brief Moves the camera on.
     * @param[in] jumper  the jump
     * @param[in] world   the scenery (to stay above the ground)
     * @param[in] view    which view
     * @param[in] dt      seconds
     */
    void update( const Jumper &jumper, const World &world, ViewE view, float dt );

    /**
     * @brief A slow flight over the hill for the title screen.
     * @param[in] hill   the hill
     * @param[in] world  the scenery
     * @param[in] time   seconds
     */
    void orbit( const Hill &hill, const World &world, float time );

    /** @return the camera */
    const Camera3D &camera() const { return m_cam; }

private:
    Camera3D m_cam = {};             ///< the camera
    Vector3  m_pos = {};             ///< smoothed position
    Vector3  m_target = {};          ///< smoothed target
    float    m_fov = 60.0f;          ///< smoothed field of view
    float    m_shake = 0.0f;         ///< shake time
    float    m_roll = 0.0f;          ///< the camera's bank with the jumper in the air (rad)
    Vector3  m_landingSpot{};        ///< where the landing camera stands
    bool     m_landingSet = false;   ///< it has been placed
};

}   // namespace coldgold
