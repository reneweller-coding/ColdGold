/**
 * @file ReplayCam.h
 * @brief The replay's director, the same for every sport that shows a slow motion: besides the sport's own television
 *        cameras a drone that follows the athlete and slowly circles round, and a cable camera running on its wire
 *        along the course above and beside; the camera button changes between them (the new camera's name stands a
 *        moment as a lower third). Round the key moments (the take-off, the landing, the finish line) the replay falls
 *        into a super slow motion, a quarter of its own pace, with a stronger motion blur.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <functional>
#include <vector>

namespace coldgold
{

/** @brief The replay's cameras. */
enum class ReplayCamE : int
{
    TV = 0,      ///< the sport's own television cameras
    DRONE = 1,   ///< a drone following and slowly circling the athlete
    CABLE = 2,   ///< a camera on a wire along the course, above and beside
    Kinds = 3    ///< how many
};

/** @brief One replay's choice of cameras and its pace. */
class ReplayDirector
{
public:
    /**
     * @brief A replay begins.
     * @param[in] first  the camera it starts with (each sport its own; COLDGOLD_REPLAY_CAM=0..2 sets it, to look at the
     *                   moving cameras without the camera button)
     * @param[in] keys   its key moments in the replay's own time (s; the super slow motion round each)
     */
    void start( ReplayCamE first, std::vector<float> keys );

    /**
     * @brief The next camera (the camera button); its name stands a moment as a lower third.
     */
    void next();

    /** @return the camera now */
    ReplayCamE kind() const { return m_kind; }

    /**
     * @param[in] t  the replay's moment (its own time)
     * @return how fast it runs there, as a share of its own pace: 1, down to a quarter round a key moment
     */
    float pace( float t ) const;

    /**
     * @param[in] t  the replay's moment
     * @return the motion blur the super slow motion asks for there (0 none .. 0.45)
     */
    float blur( float t ) const;

    /**
     * @brief The drone: behind and above the athlete, following without a jerk and circling round slowly.
     * @param[in] subject  the athlete (the middle of the body)
     * @param[in] heading  where the athlete goes (need not be unit)
     * @param[in] ground   the ground's height at (x, z) (it stays well above)
     * @param[in] dt       real seconds since the last frame (it moves on even in the super slow motion)
     * @return the camera
     */
    Camera3D drone( Vector3 subject, Vector3 heading, const std::function<float( float, float )> &ground, float dt );

    /**
     * @brief The cable camera: on its wire some 11 m up beside the course, running along a little behind the athlete
     *        and looking down at him.
     * @param[in] subject  the athlete
     * @param[in] heading  where the athlete goes
     * @param[in] ground   the ground's height at (x, z)
     * @param[in] dt       real seconds since the last frame
     * @return the camera
     */
    Camera3D cable( Vector3 subject, Vector3 heading, const std::function<float( float, float )> &ground, float dt );

private:
    /**
     * @param[in] t  the replay's moment
     * @return how near a key moment it is (0 far .. 1 on it)
     */
    float nearKey( float t ) const;

    ReplayCamE         m_kind = ReplayCamE::TV;   ///< see kind()
    std::vector<float> m_keys;                    ///< the key moments
    Vector3            m_eye{};                   ///< the moving camera's place (smoothed)
    Vector3            m_look{};                  ///< what it looks at (smoothed)
    bool               m_fresh = true;            ///< the moving camera has no place yet (it jumps there)
    float              m_orbit = 0.0f;            ///< the drone's angle round the athlete (rad)
};

}   // namespace coldgold
