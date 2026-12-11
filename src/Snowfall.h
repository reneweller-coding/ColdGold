/**
 * @file Snowfall.h
 * @brief Flakes falling in a box around the camera: what leaves the box comes back on its far side, so at speed they
 *        stream past (the speed shows in them). At speed fine snow dust hangs in the air too and streaks past the lens.
 *        In a storm (stormDrift()) the flakes are driven along the wind in gusts and drawn as streaks along it.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief Snow falling around the camera. */
class Snowfall
{
public:
    /**
     * @brief Moves the flakes.
     * @param[in] camera   where the camera is
     * @param[in] density  how much snow (Light::m_snow; 1 a light fall)
     * @param[in] drift    the wind's push (m/s; a storm's is added)
     * @param[in] dt       seconds
     */
    void update( Vector3 camera, float density, Vector3 drift, float dt );

    /**
     * @brief The camera's motion: flakes and dust are drawn as streaks along it, and dust appears with speed.
     * @param[in] velocity  the camera's velocity (m/s)
     * @param[in] dust      how much snow dust hangs in the air (0 none .. 1 a lot)
     */
    void stream( Vector3 velocity, float dust );

    /**
     * @brief Draws them as small squares facing the camera, fainter far away (inside the 3D pass).
     * @param[in] camera  the camera
     */
    void draw( const Camera3D &camera ) const;

private:
    std::vector<Vector3> m_flakes;   ///< positions
    std::vector<Vector3> m_dust;     ///< fine snow dust hanging in the air (seen at speed)
    Vector3              m_velocity{};   ///< the camera's velocity
    Vector3              m_fall{ 0.0f, -1.0f, 0.0f };   ///< the flakes' own velocity (the wind and their fall)
    float                m_amount = 0.0f;   ///< the dust's share (0..1)
    float                m_box = 30.0f;     ///< half the size of the flakes' box (smaller and denser in a storm)
    unsigned             m_seed = 77u;
};

}   // namespace coldgold
