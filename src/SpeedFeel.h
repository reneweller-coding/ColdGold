/**
 * @file SpeedFeel.h
 * @brief What makes a fast sport feel fast, as one helper every such sport uses (the speed skating rework is the model):
 *        a low chase camera whose field of view opens with the speed, that sways with the athlete's rhythm, shakes on
 *        bumps and lags on a burst of acceleration, banks in curves; a blur that comes in from a sensible speed; and the
 *        near-field structure of the surface (ice scratches, ski tracks and groomer's corduroy) that streams past.
 *
 * How a sport uses it:
 *  1. Keep a ChaseCam as a member. Each frame fill a ChaseSubjectS (where the athlete is, which way he runs, how fast,
 *     the sway of his rhythm -1..1, the roll of the curve) and take `ChaseWantS want = m_chase.follow( spec, subject, dt )`.
 *     `spec` holds the sport's tuning (ChaseSpecS: height, distance, FOV range ...; speed skating's values are the defaults).
 *  2. For the sport's other views build a ChaseWantS by hand (position, target, field of view, the rates).
 *  3. `m_chase.update( want, dt )` smooths it and writes `m_chase.camera()`: use it as the sport's camera.
 *  4. On a bump (a rut, a landing, a fall) call `m_chase.bump( 0..1 )`: the picture shakes and settles.
 *  5. In draw(): `r.setMotionBlur( speedBlur( v ) )` for the blur, and for a snow piste
 *     `r.setSnowStreaks( snowStreaks( v ) )` before drawing it; the ice oval's structure is always on in its shader.
 *     (setSnowStreaks resets itself every frame: ask for it in each draw.)
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

namespace coldgold
{

/** @brief A sport's tuning of the chase camera (the defaults are speed skating's). */
struct ChaseSpecS
{
    float m_up = 1.2f;           ///< height above the ground (m)
    float m_back = 3.0f;         ///< distance behind the athlete (m)
    float m_side = 0.9f;         ///< to the outside (m)
    float m_lookAhead = 6.0f;    ///< the look target ahead of the athlete (m)
    float m_lookUp = 0.45f;      ///< ... and its height (m)
    float m_vSlow = 5.56f;       ///< below this speed the field of view stays at its narrow value (m/s)
    float m_vFast = 14.4f;       ///< from this speed it is wide (m/s)
    float m_fovSlow = 55.0f;     ///< field of view at a walk (degrees)
    float m_fovFast = 68.0f;     ///< ... at full speed
    float m_fovBurst = 0.5f;     ///< degrees more per m/s^2 of acceleration (it lags on a burst)
    float m_backBurst = 0.10f;   ///< metres further back per m/s^2
    float m_sway = 0.20f;        ///< how far the camera slides sideways with the rhythm (m per unit of sway)
    float m_bank = 0.14f;        ///< the lean into curves (rad per rad of the athlete's roll)
    float m_rate = 9.0f;         ///< how fast the look target follows (1/s)
    float m_posRate = 14.0f;     ///< how fast the position follows: tight, or the ground would crawl (1/s)
};

/** @brief What the camera follows. */
struct ChaseSubjectS
{
    Vector3 m_pos = { 0.0f, 0.0f, 0.0f };   ///< the athlete's place
    Vector3 m_fwd = { 1.0f, 0.0f, 0.0f };   ///< the way he runs (unit, horizontal)
    float   m_speed = 0.0f;                 ///< m/s
    float   m_sway = 0.0f;                  ///< the weight shifting with the rhythm, -1 .. 1
    float   m_roll = 0.0f;                  ///< the lean of the curve (rad; + to the outside)
};

/** @brief Where the camera wants to be this frame. */
struct ChaseWantS
{
    Vector3 m_pos = { 0.0f, 1.0f, 0.0f };      ///< position
    Vector3 m_target = { 0.0f, 0.0f, 1.0f };   ///< the look target
    float   m_fov = 50.0f;                     ///< field of view (degrees)
    float   m_bank = 0.0f;                     ///< lean (rad)
    float   m_rate = 4.0f;                     ///< how fast the target follows (1/s)
    float   m_posRate = 0.0f;                  ///< how fast the position follows (0: as the target)
    float   m_sway = 0.0f;                     ///< sideways slide added after the smoothing (m)
    Vector3 m_out = { 0.0f, 0.0f, 1.0f };      ///< the sideways direction (unit)
};

/** @brief The chase camera: smoothing, sway, shake, bank. */
class ChaseCam
{
public:
    /** @brief Forget the place: the next update() jumps to what is wanted. */
    void reset() { m_placed = false; }

    /**
     * @brief The low chase view: where it wants to be behind the athlete (the burst filter runs here).
     * @param[in] spec  the sport's tuning
     * @param[in] s     the athlete
     * @param[in] dt    seconds
     * @return the wanted view (hand it to update())
     */
    ChaseWantS follow( const ChaseSpecS &spec, const ChaseSubjectS &s, float dt );

    /**
     * @brief One frame: the camera moves towards what is wanted; the sway and the shake are added after the smoothing.
     * @param[in] want  the wanted view (from follow() or built by hand)
     * @param[in] dt    seconds
     */
    void update( const ChaseWantS &want, float dt );

    /**
     * @brief A bump: the picture shakes and settles in about half a second.
     * @param[in] strength  0..1 (a rut 0.2, a hard landing 0.8)
     */
    void bump( float strength );

    /** @return the camera for the sport to draw with */
    const Camera3D &camera() const { return m_cam; }

    /** @return the camera, to be changed by the sport (the photo mode) */
    Camera3D &camera() { return m_cam; }

    /** @return the field of view the camera has now (degrees) */
    float fov() const { return m_fov; }

private:
    Camera3D m_cam = {};          ///< the result
    Vector3  m_pos = {};          ///< smoothed position
    Vector3  m_target = {};       ///< smoothed target
    float    m_fov = 50.0f;       ///< smoothed field of view
    float    m_bank = 0.0f;       ///< smoothed lean
    float    m_lastSpeed = 0.0f;  ///< the athlete's speed last frame
    float    m_accel = 0.0f;      ///< his smoothed acceleration
    float    m_shake = 0.0f;      ///< the shake's strength now (decays)
    float    m_clock = 0.0f;      ///< for the shake's wobble
    bool     m_placed = false;    ///< the camera has a place
};

/**
 * @param[in] v       the athlete's speed (m/s)
 * @param[in] from    the blur begins here (m/s; speed skating: about 30 km/h)
 * @param[in] full    and is full here
 * @param[in] amount  its strength at full (Renderer::setMotionBlur: a clear blur towards the edges, never a smear)
 * @return the value for Renderer::setMotionBlur()
 */
float speedBlur( float v, float from = 8.5f, float full = 16.0f, float amount = 0.38f );

/**
 * @param[in] v     the athlete's speed (m/s)
 * @param[in] from  the tracks begin to show here (m/s)
 * @param[in] full  and are full here
 * @return the value for Renderer::setSnowStreaks(): 0 at a walk .. 1
 */
float snowStreaks( float v, float from = 4.0f, float full = 18.0f );

}   // namespace coldgold
