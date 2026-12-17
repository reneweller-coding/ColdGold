/**
 * @file SkimoCourse.h
 * @brief The ski mountaineering sprint's course: one line from the start in the stadium up a mountain face and back
 *        down, every half metre, and the snow it lies on.
 *
 * The mountain is one smooth function of the ground plan: level in the stadium, a gentle first climb, a steep face the
 * skin track zigzags up in switchbacks of constant grade (traced like a mountain road), a shelf for the first
 * transition, a wall the racers climb on foot up steps in the snow (only on the left of the face; on the right, where
 * the descent comes down, it is gentle), a shelf for the second transition, a ridge to the top and its shelf for the
 * third. The descent leaves the top to the right, swings through the gates down the right half of the face, takes a
 * kicker and runs into the stadium to the finish beside the start.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The parts of the course, in the order the racers meet them. */
enum class SkimoPartE : int
{
    START = 0,   ///< from the start line up the first, gentle climb on skins
    SKIN1,       ///< the switchbacks up the face, kick turns at the corners
    T1,          ///< transition 1: the skis off and onto the backpack
    BOOT,        ///< the bootpack: on foot up the steps
    T2,          ///< transition 2: the skis on again
    SKIN2,       ///< the ridge to the top on skins
    T3,          ///< transition 3: the skins off, the boots and bindings to the descent
    DESCENT,     ///< down through the gates and over the kicker
    RUNOUT       ///< after the finish line
};

/** @brief A ski mountaineering venue. */
struct SkimoVenueS
{
    const char *m_name;         ///< shown name (the records are kept under it)
    const char *m_note;         ///< one line about it
    const char *m_noteEn;       ///< ... in English
    int         m_light;        ///< lightPreset()
    unsigned    m_seed;         ///< forest, crowd, the descent's swings
    float       m_low;          ///< the first climb's slope (rise over run)
    float       m_lowLength;    ///< ... its length up the hill (m)
    float       m_steep;        ///< the face's slope
    float       m_face;         ///< the face's extent up the hill (m)
    float       m_band;         ///< how wide the switchbacks swing across it (m)
    float       m_legGrade;     ///< the skin track's grade on the switchbacks
    float       m_wall;         ///< the bootpack's height (m)
    float       m_ridge;        ///< the second climb's length up the hill (m)
    float       m_ridgeSlope;   ///< ... its slope
    int         m_gates;        ///< gates on the descent
    const char *m_resort = nullptr;   ///< the pool's resort it lies in (Resort.h)

    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @return the venues */
const std::vector<SkimoVenueS> &skimoVenues();

/** @brief Half a metre of the course. */
struct SkimoPointS
{
    Vector3    m_pos{};                   ///< the track's middle on the snow
    Vector3    m_fwd{};                   ///< along it, level (unit)
    float      m_grade = 0.0f;            ///< rise over run along it
    SkimoPartE m_part = SkimoPartE::START;   ///< which part
};

/** @brief A switchback's corner: the kick turn. */
struct SkimoCornerS
{
    float m_s = 0.0f;        ///< where along the course (m)
    int   m_turn = 1;        ///< +1 to the left (counter-clockwise seen from above), -1 to the right
    float m_yawIn = 0.0f;    ///< the heading coming in
    float m_yawOut = 0.0f;   ///< ... going on
};

/** @brief A gate of the descent: two flags. */
struct SkimoGateS
{
    float m_s = 0.0f;      ///< where along the course (m)
    float m_off = 0.0f;    ///< its middle across the piste (m, + left)
    float m_half = 2.6f;   ///< half its width (m)
    bool  m_red = true;    ///< the flags' colour
};

/** @brief The course. */
class SkimoCourse
{
public:
    /**
     * @brief Lays out a venue's course.
     * @param[in] venue  which venue
     */
    explicit SkimoCourse( int venue );

    /** @return the venue */
    const SkimoVenueS &spec() const { return m_spec; }
    /** @return its index */
    int index() const { return m_index; }

    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the snow's height there (the kicker not included: it is a mesh of its own)
     */
    float height( float x, float z ) const;
    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the snow's normal there
     */
    Vector3 normal( float x, float z ) const;

    /**
     * @param[in] s  metres along the course (clamped)
     * @return the course there
     */
    SkimoPointS at( float s ) const;
    /**
     * @param[in] s  metres along the course
     * @return the world's left of the course there (level, unit)
     */
    Vector3 left( float s ) const;
    /**
     * @param[in] s    metres along the course
     * @param[in] off  across it (m, + left)
     * @return the point on the snow (on the descent with the kicker)
     */
    Vector3 place( float s, float off ) const;

    /** @return the course's length, the run-out included (m) */
    float length() const { return m_length; }
    /** @return where the finish line is (m) */
    float finish() const { return m_finish; }
    /**
     * @param[in] p  a part
     * @return where it begins (m)
     */
    float begins( SkimoPartE p ) const { return m_begin[static_cast<int>( p )]; }
    /**
     * @param[in] p  a part
     * @return where it ends (m)
     */
    float ends( SkimoPartE p ) const;
    /**
     * @param[in] s  metres along the course
     * @return the part there
     */
    SkimoPartE part( float s ) const;
    /**
     * @param[in] k  a transition (0, 1, 2)
     * @return where the racers stop in it to change (m)
     */
    float stop( int k ) const { return m_stop[k]; }

    /**
     * @param[in] s  metres along the course
     * @return how many racers fit side by side there (1: single file, no overtaking)
     */
    int lanes( float s ) const;
    /**
     * @param[in] lane  0 .. lanes - 1
     * @param[in] s     metres along the course
     * @return the lane's middle across the track (m, + left)
     */
    float laneOffset( int lane, float s ) const;
    /**
     * @param[in] s  metres along the course
     * @return half the descent's piste width there (m)
     */
    float halfWidth( float s ) const;

    /** @return the kick turns */
    const std::vector<SkimoCornerS> &corners() const { return m_corners; }
    /** @return the descent's gates */
    const std::vector<SkimoGateS> &gates() const { return m_gates; }
    /** @return where the kicker's ramp begins (m) */
    float kicker() const { return m_kicker; }
    /**
     * @param[in] d  metres past the kicker's beginning
     * @return how high it stands over the snow there (m; 0 off it)
     */
    static float kickerRise( float d );
    /** @return the kicker's length to its lip (m) */
    static float kickerLength();
    /** @return its half width (m) */
    static float kickerHalf() { return 3.0f; }

    /** @return how far the groomed track (and the steps' treads) lie over the snow's surface (m) */
    static float trackTop() { return 0.06f; }

    /** @return the height of one step of the bootpack (m) */
    static float stepRise() { return 0.30f; }
    /**
     * @param[in] k  a step from the bootpack's foot
     * @return where it is along the course (m)
     */
    float stepAt( int k ) const;
    /** @return how many steps the bootpack has */
    int steps() const { return static_cast<int>( m_steps.size() ); }

    /** @return the start's height to the top's (m) */
    float vertical() const { return m_vertical; }
    /** @return the bootpack's height (m) */
    float bootHeight() const { return m_bootHeight; }

    /** @return every half metre */
    const std::vector<SkimoPointS> &points() const { return m_pts; }
    /** @return the spacing of points() (m) */
    static float spacing() { return 0.5f; }

private:
    int                       m_index = 0;   ///< which venue
    SkimoVenueS               m_spec{};      ///< the venue
    std::vector<SkimoPointS>  m_pts;         ///< every half metre
    std::vector<SkimoCornerS> m_corners;     ///< the kick turns
    std::vector<SkimoGateS>   m_gates;       ///< the gates
    std::vector<float>        m_steps;       ///< the bootpack's steps (m along)
    float                     m_begin[9] = {};   ///< where each part begins
    float                     m_stop[3] = {};    ///< where the racers change in each transition
    float                     m_length = 0.0f;   ///< all of it
    float                     m_finish = 0.0f;   ///< the line
    float                     m_kicker = 0.0f;   ///< the kicker's ramp
    float                     m_vertical = 0.0f; ///< metres of climbing
    float                     m_bootHeight = 0.0f;   ///< ... of them on foot

    // The mountain: its slope up the hill and the wall's extra on the left, both integrated into heights every half
    // metre from z = ZMin.
    std::vector<float> m_base;   ///< the height up the hill
    std::vector<float> m_wallH;  ///< the wall's extra height (left of the face)
    float m_zB = 0.0f;           ///< where the face ends (the first shelf)
    float m_zC = 0.0f;           ///< where the wall ends (the second shelf)
    float m_zD = 0.0f;           ///< where the ridge ends (the top)

    /** @brief The mountain's profile. */
    void buildMountain();
    /** @brief The line, part by part. */
    void buildLine();
    /**
     * @param[in] table  a profile
     * @param[in] z      up the hill
     * @return its height there
     */
    static float lookup( const std::vector<float> &table, float z );
    /**
     * @param[in] x  across the face
     * @return how much of the wall there is there (1 on the left, 0 on the right)
     */
    static float wallMask( float x );
};

}   // namespace coldgold
