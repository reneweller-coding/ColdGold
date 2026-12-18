/**
 * @file Ghost.h
 * @brief A recorded run: the best run on a course comes along as a ghost, and the gap to it shows live. Kept in the
 *        settings folder (ghosts/<kind>-<place>.ghost).
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <string>
#include <utility>
#include <vector>

namespace coldgold
{

/** @brief One moment of a run. */
struct GhostFrameS
{
    float  m_t = 0.0f;          ///< seconds since the start
    float  m_progress = 0.0f;   ///< how far (m along the course)
    Matrix m_m{};               ///< the athlete's or the sled's model matrix
    float  m_a = 0.0f;          ///< the sport's own: the downhill's tuck, the bob's sideways angle
    float  m_b = 0.0f;          ///< ... and a second value
};

/** @brief A recorded run. */
class Ghost
{
public:
    /** @brief Empties it. */
    void clear()
    {
        m_frames.clear();
        m_time = 0.0f;
    }

    /**
     * @brief Records a moment (every 1/30 s is kept).
     * @param[in] f  the moment
     */
    void record( const GhostFrameS &f );

    /**
     * @brief Closes the run: its final time.
     * @param[in] time  seconds
     */
    void finish( float time ) { m_time = time; }

    /** @return nothing recorded */
    bool empty() const { return m_frames.size() < 2; }
    /** @return the moments recorded */
    const std::vector<GhostFrameS> &frames() const { return m_frames; }

    /**
     * @brief Takes a whole run (a shared ghost's, GhostShare.h).
     * @param[in] frames  its moments, in their order
     * @param[in] time    its final time
     */
    void assign( std::vector<GhostFrameS> frames, float time )
    {
        m_frames = std::move( frames );
        m_time = time;
    }
    /** @return the run's final time (0 unknown) */
    float time() const { return m_time; }

    /**
     * @brief The moment at a time, in between two recorded ones.
     * @param[in]  t    seconds since the start
     * @param[out] out  the moment
     * @return false past its end
     */
    bool at( float t, GhostFrameS &out ) const;

    /**
     * @param[in] progress  how far
     * @return when the ghost got there (below 0: it never did)
     */
    float timeAt( float progress ) const;

    /**
     * @brief Saves it.
     * @param[in] kind   the sport ("downhill", "bob", ...)
     * @param[in] place  the course's name
     * @return written
     */
    bool save( const std::string &kind, const std::string &place ) const;

    /**
     * @brief Loads a saved one.
     * @param[in] kind   the sport
     * @param[in] place  the course's name
     * @return there was one
     */
    bool load( const std::string &kind, const std::string &place );

private:
    std::vector<GhostFrameS> m_frames;   ///< the moments
    float                    m_time = 0.0f;   ///< final time
};

}   // namespace coldgold
