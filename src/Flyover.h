/**
 * @file Flyover.h
 * @brief The flight over the venue before the first start of an event, as television opens a broadcast: a few seconds
 *        on a smooth curve through the air down into the start's own camera, a lower third with the venue, the
 *        weather and the event; any button skips it.
 * @author Rene Weller
 */
#pragma once

#include "Input.h"
#include "Ui.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The flight. */
class Flyover
{
public:
    /**
     * @brief A flight through points to the start's camera (which comes last, and may still move: see update()).
     * @param[in] eyes     where the camera passes, from the first to the one before the start's
     * @param[in] targets  where it looks at each of them
     * @param[in] fovy     its opening at the first (degrees)
     * @param[in] length   how long it takes (s)
     */
    Flyover( std::vector<Vector3> eyes, std::vector<Vector3> targets, float fovy, float length );

    /**
     * @brief From high above, behind the start's camera, down into it (any venue: the sports' generic flight).
     * @param[in] end     the start's camera
     * @param[in] height  how high it begins over the start (m)
     * @param[in] length  how long it takes (s)
     * @return the flight
     */
    static Flyover downInto( const Camera3D &end, float height, float length );

    /**
     * @brief On by a frame.
     * @param[in] in   the controls (any button skips)
     * @param[in] dt   seconds
     * @param[in] end  the start's camera now (the flight lands in it)
     * @return it goes on (false: arrived or skipped)
     */
    bool update( const InputS &in, float dt, const Camera3D &end );

    /** @return the camera now */
    const Camera3D &camera() const { return m_cam; }

    /**
     * @brief The lower third: the venue, the weather, the event; the skip hint.
     * @param[in] ui      text
     * @param[in] venue   where ("Silberkamm \xC2\xB7 Gro\xC3\x9F" "schanze HS 137")
     * @param[in] detail  the weather and the event ("Flutlicht \xC2\xB7 1. Durchgang")
     * @param[in] hint    how to skip
     */
    void drawInsert( const Ui &ui, const std::string &venue, const std::string &detail, const std::string &hint ) const;

private:
    std::vector<Vector3> m_eyes;            ///< the camera's way (the start's camera is added at the end)
    std::vector<Vector3> m_targets;         ///< where it looks along it
    float                m_fovy = 50.0f;    ///< its first opening
    float                m_length = 5.0f;   ///< seconds
    float                m_time = 0.0f;     ///< seconds flown
    Camera3D             m_cam{};           ///< the camera now
};

}   // namespace coldgold
