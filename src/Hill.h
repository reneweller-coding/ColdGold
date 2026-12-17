/**
 * @file Hill.h
 * @brief A ski jumping hill: its specification (K point, hill size, inrun geometry) and the geometry built from it.
 *
 * The inrun is laid out as on a real hill: a straight at the inrun angle, a circular transition, the table. The landing
 * hill is cut to the flight: a reference jump (perfect take-off, clean flight, no wind) is flown in free air, and the
 * profile follows its path a few metres below, closing in until it meets the path at the reference distance. After
 * that the slope keeps its angle to the hill size and bends through the transition into the flat outrun. So a hill
 * always fits the physics, and a jump far past the hill size lands where the slope flattens: hard.
 *
 * Coordinates: x along the jump, y up, the edge of the table at the origin. Distances are measured as on a real hill,
 * along the landing profile from the point below the edge.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The light of a hill's competition. */
enum class LightE
{
    DAY,        ///< blue sky, winter sun
    SUNSET,     ///< low warm sun
    NIGHT,      ///< under floodlights
    OVERCAST,   ///< grey, snowing
    CHANGING = 4,   ///< sun and clouds drifting over the snow
    FOG = 5,        ///< sunny above fog lying in the valley
    SUNRISE = 7     ///< a low sun from the other side, pink and orange sky
};

/** @brief The water a hill looks down on (the valley beyond the outrun). */
enum class WaterE
{
    NONE,    ///< none
    LAKE,    ///< a frozen lake under snow and ice, pale blue
    FJORD    ///< open dark water of a fjord, long and narrow
};

/** @brief What a hill is built from. */
struct HillSpecS
{
    std::string m_name;                  ///< shown name
    std::string m_kind;                  ///< "Großschanze", "Flugschanze", ...
    float       m_k = 120.0f;            ///< construction point (m)
    float       m_hs = 137.0f;           ///< hill size (m)
    float       m_kPoints = 60.0f;       ///< points for a jump to the K point
    float       m_meterValue = 1.8f;     ///< points per metre
    float       m_inrunAngle = 35.0f;    ///< degrees
    float       m_tableAngle = 11.0f;    ///< degrees
    float       m_r1 = 100.0f;           ///< inrun transition radius (m)
    float       m_tableLength = 6.5f;    ///< m
    float       m_inrunLength = 94.0f;   ///< from the gate to the edge (m)
    float       m_tableHeight = 3.0f;    ///< height of the edge above the landing profile's start (m)
    float       m_clearance = 7.0f;      ///< how high the reference flight passes over the knoll (shape parameter)
    float       m_refShare = 0.75f;      ///< reference distance between K (0) and HS (1)
    float       m_r2 = 105.0f;           ///< landing transition radius (m)
    float       m_outrun = 90.0f;        ///< flat outrun length (m)
    float       m_counterHill = 0.0f;    ///< height of an uphill counter slope that brakes (m; 0: a flat outrun)
    float       m_widthBase = 12.0f;     ///< landing hill width below the edge (m)
    float       m_widthK = 30.0f;        ///< ... at the K point
    float       m_widthOutrun = 48.0f;   ///< ... in the outrun
    float       m_headFactor = 8.0f;     ///< wind points per m/s headwind (deducted)
    float       m_tailFactor = 9.7f;     ///< wind points per m/s tailwind (added)
    float       m_windMean = 0.4f;       ///< mean headwind of the place (m/s)
    float       m_windSpread = 0.9f;     ///< how much it changes from jump to jump (m/s)
    float       m_gustiness = 0.5f;      ///< how gusty it is (m/s)
    unsigned    m_seed = 1;              ///< scenery
    LightE      m_light = LightE::DAY;   ///< the light
    std::string m_resort;                ///< its resort's key in the pool (Resort.h); empty: a classic hill with its own scenery
    WaterE      m_water = WaterE::NONE;  ///< the water in the valley below
    float       m_treeDensity = -1.0f;   ///< the forest's density over the resort's (0..1); below 0 the resort's own
    float       m_relief = -1.0f;        ///< how steeply the land rises round it (0 flat, 1 steep); below 0 the resort's own
};

/** @brief The hills of the game. */
const std::vector<HillSpecS> &hillSpecs();

/** @brief A point of the inrun. */
struct InrunPointS
{
    Vector2 m_pos;                ///< position
    float   m_angle = 0.0f;       ///< slope angle (rad, positive downhill)
    float   m_curvature = 0.0f;   ///< 1/radius (concave)
};

/** @brief A hill built for jumping on. */
class Hill
{
public:
    /**
     * @brief Builds the hill (flies the reference jump).
     * @param[in] spec  the specification
     */
    void build( const HillSpecS &spec );

    /** @return the specification */
    const HillSpecS &spec() const { return m_spec; }

    /**
     * @brief A point of the inrun.
     * @param[in] u  metres from the gate (0) to the edge (inrunLength); beyond: on the start platform or the table
     * @return the point
     */
    InrunPointS inrunAt( float u ) const;

    /** @return metres from the gate to the edge */
    float inrunLength() const { return m_spec.m_inrunLength; }

    /**
     * @brief The landing profile's height.
     * @param[in] x  horizontal position (m)
     * @return y (m)
     */
    float groundY( float x ) const;

    /**
     * @brief The landing profile's angle.
     * @param[in] x  horizontal position (m)
     * @return rad, positive downhill
     */
    float groundAngle( float x ) const;

    /**
     * @brief The distance as measured on the hill.
     * @param[in] x  horizontal position (m)
     * @return metres along the profile from the point below the edge
     */
    float distanceAt( float x ) const;

    /**
     * @brief The profile's point at a distance.
     * @param[in] d  metres along the profile
     * @return the point
     */
    Vector2 pointAtDistance( float d ) const;

    /**
     * @brief The profile's angle at a distance.
     * @param[in] d  metres along the profile
     * @return rad, positive downhill
     */
    float angleAtDistance( float d ) const;

    /**
     * @brief The profile's curvature at a distance.
     * @param[in] d  metres along the profile
     * @return 1/radius, positive where it bends up (concave)
     */
    float curvatureAtDistance( float d ) const;

    /**
     * @brief The landing hill's width.
     * @param[in] d  metres along the profile
     * @return metres
     */
    float widthAt( float d ) const;

    /** @return the profile's whole length (m) */
    float profileLength() const { return m_dist.back(); }
    /** @return where the outrun's transition ends (m along the profile) */
    float transitionEnd() const { return m_transitionEnd; }
    /** @return where the flat outrun ends (m along the profile) */
    float outrunEnd() const { return m_outrunEnd; }
    /** @return the reference jump's speed at the edge (m/s) */
    float referenceSpeed() const { return m_refSpeed; }
    /** @return the reference jump's distance (m) */
    float referenceDistance() const { return m_refDistance; }
    /** @return the reference flight's highest point above the profile (m) */
    float maxClearance() const { return m_maxClearance; }
    /** @return the reference flight path (for checks) */
    const std::vector<Vector2> &referencePath() const { return m_refPath; }

private:
    HillSpecS            m_spec;                ///< what it is built from
    std::vector<Vector2> m_points;              ///< the landing profile, every ProfileStep metres along it
    std::vector<float>   m_dist;                ///< distance along the profile at each point
    float                m_transitionEnd = 0;   ///< see transitionEnd()
    float                m_outrunEnd = 0;       ///< see outrunEnd()
    float                m_refSpeed = 0;        ///< see referenceSpeed()
    float                m_refDistance = 0;     ///< see referenceDistance()
    float                m_maxClearance = 0;    ///< see maxClearance()
    std::vector<Vector2> m_refPath;             ///< see referencePath()

    /**
     * @brief The index of the profile segment that holds an x.
     * @param[in] x  horizontal position
     * @return index i with points[i].x <= x < points[i+1].x (clamped)
     */
    size_t segmentAtX( float x ) const;

    /**
     * @brief The index of the profile segment that holds a distance.
     * @param[in] d  distance along the profile
     * @return index (clamped)
     */
    size_t segmentAtDistance( float d ) const;
};

}   // namespace coldgold
