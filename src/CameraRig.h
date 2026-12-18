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
    HELMET,  ///< from his helmet, the skis' tips below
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
     * @brief The jumper's eyes for the helmet camera (before update()).
     * @param[in] eye   position
     * @param[in] look  the head's forward direction
     */
    void setEyes( Vector3 eye, Vector3 look )
    {
        m_eye = eye;
        m_eyeLook = look;
    }

    /**
     * @brief The close camera (--closeup): a few metres from the jumper all through the jump, fixed to him without
     *        lag, so his motion can be looked at from one side (to judge the postures, frame by frame).
     * @param[in] on     the close camera instead of the views
     * @param[in] angle  from where, degrees: 0 behind, 90 his right side, 180 the front, 270 his left; below zero it
     *                   circles him slowly
     */
    void setCloseup( bool on, float angle )
    {
        m_closeup = on;
        m_closeAngle = angle;
    }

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
    Vector3  m_eye{};                ///< the jumper's eyes (helmet camera)
    Vector3  m_eyeLook{ 1, 0, 0 };   ///< where his head looks
    Vector3  m_helmOff{};            ///< the helmet camera's offset from his feet while it settles
    bool     m_helmetOn = false;     ///< the helmet camera is in use
    Vector3  m_landingSpot{};        ///< where the landing camera stands
    bool     m_landingSet = false;   ///< it has been placed
    bool     m_closeup = false;      ///< the close camera (--closeup)
    float    m_closeAngle = 90.0f;   ///< ... from where (degrees, below zero circling)
    float    m_closeTime = 0.0f;     ///< ... its clock for circling (s)
    bool     m_rail = false;         ///< the landing's rail camera took this jump (from just before the snow)

    /**
     * @brief The landing's rail camera: low beside the landing hill, a little ahead of the jumper, running along with
     *        him; it shows the telemark from the side, big, then lets him draw ahead into the outrun.
     * @param[in] j    the jump
     * @param[in] out  0 up to the touch-down's moment .. 1 drawn back for the outrun
     * @param[in] dt   seconds
     */
    void updateRail( const Jumper &j, float out, float dt );

    /**
     * @brief The close camera: beside the jumper at the angle asked for.
     * @param[in] j      the jump
     * @param[in] world  the scenery (to stay above the ground)
     * @param[in] dt     seconds
     */
    void updateCloseup( const Jumper &j, const World &world, float dt );
};

}   // namespace coldgold
