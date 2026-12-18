/**
 * @file TrickReplay.h
 * @brief The replay after a snowboard run (big air, halfpipe, slopestyle): the run is kept as it was shown - the rider's
 *        frame and the body's skin a frame - and after the run its biggest air is shown again, from a little before the
 *        take-off to a moment after the landing, in the replay director's cameras (ReplayCam.h): the television camera
 *        on its tripod beside the trick panning with the rider on a long lens, the drone circling, the cable camera; at
 *        the top of the flight, where the trick is turned, it falls into a super slow motion. The action button skips it,
 *        the camera button changes the camera.
 *
 * The sport records each frame of its run (record()), starts the replay when the run is over (start(); false: there
 * was no air to show), and while it is on (on()) lets it run (update()), draws the body as kept (show(), world()) from its
 * camera (camera()) and shows the replay's badge.
 *
 * @author Rene Weller
 */
#pragma once

#include "ReplayCam.h"
#include "SnowboardBody.h"

#include <raylib.h>

#include <functional>
#include <vector>

namespace coldgold
{

/** @brief The replay of a snowboard run's biggest air. */
class TrickReplay
{
public:
    /** @brief Forgets the run (a new run begins). */
    void clear();

    /**
     * @brief Keeps a moment of the run (sixty a second in the air, twenty on the snow).
     * @param[in] t      the run's clock (s)
     * @param[in] world  the rider's frame as drawn
     * @param[in] body   the body as drawn (its skin, its board)
     * @param[in] air    the rider is in the air
     */
    void record( float t, const Matrix &world, const SnowboardBody &body, bool air );

    /**
     * @brief The run is over: the replay of its biggest air begins.
     * @param[in] tvEye  where the television camera stands, given the rider's place at the top of the flight
     * @return a replay is shown (false: no air worth showing)
     */
    bool start( const std::function<Vector3( Vector3 top )> &tvEye );

    /** @return the replay is shown */
    bool on() const { return m_on; }

    /** @brief Ends it at once. */
    void stop() { m_on = false; }

    /**
     * @brief Moves it on.
     * @param[in] dt      real seconds
     * @param[in] skip    the action button: over
     * @param[in] camera  the camera button: the next camera
     * @return still shown
     */
    bool update( float dt, bool skip, bool camera );

    /**
     * @brief Puts the kept body of the moment shown into the sport's (its next update() poses it anew).
     * @param[in,out] body  the sport's body
     */
    void show( SnowboardBody &body ) const;

    /** @return the rider's frame at the moment shown (between the kept ones) */
    Matrix world() const;

    /**
     * @brief The camera of the moment.
     * @param[in] ground  the ground's height at (x, z) (the drone and the cable camera stay above it)
     * @param[in] dt      real seconds
     * @return the camera
     */
    Camera3D camera( const std::function<float( float, float )> &ground, float dt );

    /** @return the motion blur of the super slow motion now */
    float blur() const { return m_director.blur( m_t ); }

    /** @return the rider's middle at the moment shown (the world) */
    Vector3 subject() const;

private:
    /** @brief A kept moment. */
    struct FrameS
    {
        float                     m_t = 0.0f;     ///< the run's clock
        Matrix                    m_world{};      ///< the rider's frame
        bool                      m_air = false;  ///< in the air
        SnowboardBody::ShotS      m_shot;         ///< the body
    };

    /**
     * @param[in] t  the run's clock
     * @return the kept moment at or just before it
     */
    int frameAt( float t ) const;

    std::vector<FrameS> m_frames;                 ///< the run
    bool                m_on = false;             ///< shown
    float               m_t = 0.0f;               ///< the moment shown (the run's clock)
    float               m_end = 0.0f;             ///< ... until then
    Vector3             m_eye{};                  ///< the television camera's place
    Vector3             m_at{};                   ///< the moving camera's subject last frame (its heading)
    Vector3             m_head{ 1.0f, 0.0f, 0.0f };   ///< the rider's way
    ReplayDirector      m_director;               ///< the cameras and the slow motion
};

}   // namespace coldgold
