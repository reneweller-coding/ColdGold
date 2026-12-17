/**
 * @file AlpineVenue.h
 * @brief What the four alpine disciplines (downhill, giant slalom, slalom, parallel slalom) share when a venue lives in a
 *        resort of the pool (Resort.h): the dressing round a stretch of the course (village, lifts, hotels, the resort's
 *        forest), the picker's resort column, the light of the resort at the venue's weather.
 * @author Rene Weller
 */
#pragma once

#include "Resort.h"
#include "ResortDress.h"

#include <functional>
#include <string>

namespace coldgold
{

/** @brief A stretch of an alpine course to dress: the ground, the course's line and where it must stay free. */
struct AlpineAreaS
{
    std::function<float( float, float )> m_ground;      ///< the ground's height (x, z)
    std::function<float( float )>        m_courseZ;     ///< the course's centre across, by x
    std::function<float( float )>        m_courseY;     ///< the course's height, by x
    std::function<float( float )>        m_halfWidth;   ///< the piste's half width, by x
    float m_from = 0.0f;       ///< the stretch of the course the area follows: from x
    float m_to = 400.0f;       ///< ... to x
    float m_centreX = 200.0f;  ///< the area's middle along the course (x)
    float m_radius = 600.0f;   ///< how far the dressing reaches (m)
    float m_inner = 70.0f;     ///< nothing this close to the middle (the venue's core)
    float m_free = 26.0f;      ///< the corridor kept free beside the piste's edge (nets, boards, lamps: m)
    float m_arenaX = 0.0f;     ///< a finish arena kept free: its middle (x), 0 none
    float m_arenaHalfX = 0.0f; ///< ... its half length along the course
    float m_arenaHalfZ = 0.0f; ///< ... its half width across
};

/**
 * @brief Builds a resort's dressing round a stretch of an alpine course.
 * @param[out] dress    the dressing (freed first)
 * @param[in]  r        the resort
 * @param[in]  a        where
 * @param[in]  quality  0 low .. 2 high (Settings graphics)
 * @param[in]  night    lamps and windows lit
 * @param[in]  seed     the venue's own seed
 */
void buildAlpineDressing( ResortDressing &dress, const ResortS &r, const AlpineAreaS &a, int quality, bool night, unsigned seed );

/**
 * @param[in] r  a resort
 * @return its name and nation for the picker's resort column ("Silverpass, AUT")
 */
std::string resortColumn( const ResortS &r );

/**
 * @param[in] key      a resort's key, or null (a classic venue)
 * @return the resort, or null
 */
const ResortS *alpineResort( const char *key );

}   // namespace coldgold
