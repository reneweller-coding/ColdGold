/**
 * @file SkiCrossCourse.h
 * @brief A ski cross course: its pieces (the start ramp below the gate, straights, rollers, banked turns, step-downs,
 *        big jumps, the finish straight), its line and its profile sampled every metre, the ground across the track
 *        (the berms rise towards the outside of the turns), and the snow round it.
 *
 * The course is described in its own coordinates: s along the middle of the track (metres from the gate), u across
 * it (metres, positive to the left). A racer moves in them; point() puts them into the world.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The kinds of the pieces a course is built of. */
enum class SxPieceE : int
{
    START,      ///< the ramp below the gate: steep, easing into the course
    STRAIGHT,   ///< a plain stretch
    TURN,       ///< a banked turn (a berm)
    ROLLERS,    ///< waves in a row: pumped, not jumped
    STEP,       ///< a step-down: a small kicker, the landing lower down
    JUMP,       ///< a big jump: kicker, a short table, a long steep landing
    FINISH      ///< the finish straight, the line, the run-out
};

/** @brief One piece of a course. */
struct SxPieceS
{
    SxPieceE m_kind = SxPieceE::STRAIGHT;   ///< what it is
    float    m_length = 20.0f;              ///< a straight's or the finish straight's length (m)
    float    m_slope = 12.0f;               ///< its slope (degrees downhill)
    float    m_turn = 0.0f;                 ///< a turn: its angle (degrees, positive to the left)
    float    m_radius = 25.0f;              ///< ... its radius (m)
    float    m_bank = 28.0f;                ///< ... the berm's bank in the middle of the track (degrees)
    int      m_count = 0;                   ///< rollers: how many
    float    m_size = 1.0f;   ///< rollers: their height (m); a jump: 1 big, 1.2 huge; a step: its drop (m)
};

/** @brief A ski cross course. */
struct SxCourseSpecS
{
    const char           *m_name;          ///< shown name
    const char           *m_noteDe;        ///< one line about it
    const char           *m_noteEn;        ///< ... in English
    int                   m_light;         ///< its own light (WeatherE)
    unsigned              m_seed;          ///< forest and ground
    std::vector<SxPieceS> m_pieces;        ///< from the gate down
    int                   m_version = 1;   ///< changed courses get a new number: their records start anew
    const char           *m_resort = nullptr;   ///< the pool's resort it lies in (Resort.h)
    float                 m_width = 1.0f;       ///< the track's width against the usual (a narrow forest track, a broad glacier)

    /** @return the name the records are kept under */
    std::string key() const
    {
        return m_version > 1 ? std::string( m_name ) + " #" + std::to_string( m_version ) : m_name;
    }
    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @return the ski cross courses */
const std::vector<SxCourseSpecS> &skiCrossCourses();

/** @brief The four gates' places across the track (m, left to right). */
constexpr float SxGateLanes[4] = { 3.3f, 1.1f, -1.1f, -3.3f };

/** @brief What a stretch of the course asks of the racer (the computer racers and the guide read it). */
enum class SxZoneE : int
{
    START,     ///< the ramp below the gate
    PLAIN,     ///< nothing special
    ROLLERS,   ///< waves: pump them
    TURN,      ///< a berm
    KICKER,    ///< the run-up to a lip: the pre-jump
    AIR,       ///< beyond a lip: the flight and the landing
    FINISH     ///< the finish straight and the run-out
};

/** @brief A lip: where the ground drops away under a jump. */
struct SxLipS
{
    float m_s = 0.0f;      ///< where (m along)
    bool  m_big = false;   ///< a big jump (else a step-down)
    float m_land = 0.0f;   ///< where its landing slope ends (m along)
};

/** @brief A built course: the line, the profile and the ground, sampled every metre. */
class SxCourse
{
public:
    static constexpr float Back = -12.0f;   ///< the start platform reaches this far behind the gate (m)

    /**
     * @brief Builds the course from its pieces.
     * @param[in] spec  the course
     */
    void build( const SxCourseSpecS &spec );

    /** @return the course */
    const SxCourseSpecS &spec() const { return m_spec; }
    /** @return where the finish line is (m from the gate along the middle) */
    float finish() const { return m_finish; }
    /** @return where the run-out ends */
    float end() const { return m_end; }
    /** @return the height from the gate down to the finish line (m) */
    float drop() const { return centreY( 0.0f ) - centreY( m_finish ); }

    /**
     * @param[in] s  along
     * @return the middle's height there (with the rollers)
     */
    float centreY( float s ) const { return sample( m_y, s ); }

    /**
     * @brief The ground's height on the track.
     * @param[in] s  along
     * @param[in] u  across (positive left)
     * @return y
     */
    float ground( float s, float u ) const;

    /**
     * @param[in] s  along
     * @param[in] u  across
     * @return the ground's rise per metre along s
     */
    float slopeS( float s, float u ) const { return ( ground( s + 0.5f, u ) - ground( s - 0.5f, u ) ); }

    /**
     * @param[in] s  along
     * @param[in] u  across
     * @return the ground's rise per metre to the left
     */
    float slopeU( float s, float u ) const { return ( ground( s, u + 0.25f ) - ground( s, u - 0.25f ) ) * 2.0f; }

    /**
     * @param[in] s  along
     * @return the line's curvature (1/m, positive turning left)
     */
    float curvature( float s ) const { return sample( m_k, s ); }

    /**
     * @param[in] s  along
     * @return the track's half width (m)
     */
    float halfWidth( float s ) const { return sample( m_hw, s ); }

    /**
     * @param[in] s  along
     * @return the berm's bank (degrees in the middle of the track; positive: it helps a left turn)
     */
    float bank( float s ) const { return sample( m_bank, s ); }

    /**
     * @param[in] s  along
     * @return the rollers' slope there (their own, without the course's: negative where a wave falls away)
     */
    float waveSlope( float s ) const { return ( sample( m_wave, s + 0.5f ) - sample( m_wave, s - 0.5f ) ); }

    /**
     * @param[in] s  along
     * @return the rollers' height over the course's own line there (m)
     */
    float wave( float s ) const { return sample( m_wave, s ); }

    /**
     * @param[in] s  along
     * @return what the stretch is
     */
    SxZoneE zone( float s ) const;

    /**
     * @param[in] s  along
     * @return the computer racers' line there (u)
     */
    float line( float s ) const { return sample( m_line, s ); }

    /** @return the lips, in order */
    const std::vector<SxLipS> &lips() const { return m_lips; }

    /**
     * @param[in] s  along
     * @return the stretch of rollers there (its index; -1 none)
     */
    int rollerStretch( float s ) const
    {
        for ( size_t i = 0; i < m_rollerSpans.size(); ++i )
            if ( s >= m_rollerSpans[i].x && s < m_rollerSpans[i].y ) return static_cast<int>( i );
        return -1;
    }

    /** @return the stretches of rollers: where each begins and ends */
    const std::vector<Vector2> &rollerSpans() const { return m_rollerSpans; }

    /**
     * @param[in] s  along
     * @return the next lip ahead of s (null: none)
     */
    const SxLipS *nextLip( float s ) const;

    /**
     * @brief The next turn ahead.
     * @param[in]  s       along
     * @param[in]  within  how far to look (m)
     * @param[out] dist    how far it is (m; within if none)
     * @return its side (1 left, -1 right, 0 none)
     */
    int nextTurn( float s, float within, float &dist ) const;

    /**
     * @param[in] s  along
     * @return the middle's heading in the xz plane (rad; 0 along +x, turning left lowers it)
     */
    float heading( float s ) const { return sample( m_heading, s ); }

    /**
     * @param[in] s  along
     * @return along the track (unit, horizontal)
     */
    Vector3 tangent( float s ) const
    {
        const float h = heading( s );
        return { std::cos( h ), 0.0f, std::sin( h ) };
    }

    /**
     * @param[in] s  along
     * @return to the left across the track (unit, horizontal)
     */
    Vector3 left( float s ) const
    {
        const float h = heading( s );
        return { std::sin( h ), 0.0f, -std::cos( h ) };
    }

    /**
     * @brief A place on the track in the world.
     * @param[in] s     along
     * @param[in] u     across
     * @param[in] lift  above the ground (m)
     * @return x, y, z
     */
    Vector3 point( float s, float u, float lift = 0.0f ) const;

    /**
     * @param[in] s  along
     * @param[in] u  across
     * @return the ground's normal there (world)
     */
    Vector3 normal( float s, float u ) const;

    /**
     * @brief Where a world point is on the course (the nearest place of its middle).
     * @param[in]  p  the point
     * @param[out] s  along
     * @param[out] u  across
     * @return its distance beyond the ends (0 beside the course)
     */
    float locate( Vector3 p, float &s, float &u ) const;

    /**
     * @brief The snow's height anywhere (the ground round the track, from the scenery's grid; under the track it
     *        lies below the track's surface).
     * @param[in] x  world
     * @param[in] z  world
     * @return y
     */
    float terrain( float x, float z ) const;

    /** @return the course's middle line every metre (world, on the ground) */
    std::vector<Vector3> middle() const;

    /**
     * @brief The far ground (the mountains round the course).
     * @param[in] x  world
     * @param[in] z  world
     * @return y
     */
    float farHeight( float x, float z ) const;

    /** @return the box round the course: min x, max x, min z, max z */
    Vector4 bounds() const { return m_bounds; }

    /** @brief The terrain grid near the course (built with the course; the scenery draws it). */
    struct GridS
    {
        float              m_x0 = 0.0f, m_z0 = 0.0f;   ///< its corner
        float              m_step = 5.0f;              ///< between its points (m)
        int                m_nx = 0, m_nz = 0;         ///< points along x and z
        std::vector<float> m_h;                        ///< heights, x fastest
        std::vector<float> m_dist;   ///< each point's distance from the track's edge (m; below 0 under it)
    };
    /** @return the terrain grid */
    const GridS &grid() const { return m_grid; }

private:
    SxCourseSpecS        m_spec;               ///< the pieces
    std::vector<float>   m_x, m_z;             ///< the middle line every metre (from Back)
    std::vector<float>   m_heading;            ///< its heading
    std::vector<float>   m_k;                  ///< its curvature (left)
    std::vector<float>   m_y;                  ///< the middle's height (with the rollers)
    std::vector<float>   m_wave;               ///< the rollers alone
    std::vector<float>   m_bank;               ///< the berms' bank (degrees)
    std::vector<float>   m_hw;                 ///< half width
    std::vector<float>   m_line;               ///< the computer racers' line
    std::vector<int>     m_zone;               ///< SxZoneE every metre
    std::vector<SxLipS>  m_lips;               ///< the lips
    std::vector<Vector2> m_rollerSpans;        ///< the stretches of rollers (from, to)
    float                m_finish = 1000.0f;   ///< the finish line
    float                m_end = 1080.0f;      ///< the run-out's end
    Vector4              m_bounds{};           ///< see bounds()
    Vector3              m_plane{};            ///< the far ground's plane: y = a x + b z + c
    GridS                m_grid;               ///< the terrain near the course

    /**
     * @param[in] v  an array every metre from Back
     * @param[in] s  along
     * @return its value there (linear between the metres, held beyond the ends)
     */
    float sample( const std::vector<float> &v, float s ) const
    {
        const float f = clampf( s - Back, 0.0f, static_cast<float>( v.size() ) - 1.001f );
        const int   i = static_cast<int>( f );
        return lerpf( v[i], v[i + 1], f - i );
    }

    /** @brief Lays the profile, the line and the zones from the pieces. */
    void layPieces();
    /** @brief The computer racers' line: the middle of the berms on their inside half, smoothed. */
    void layLine();
    /** @brief The ground round the course on a grid. */
    void layTerrain();
};

}   // namespace coldgold
