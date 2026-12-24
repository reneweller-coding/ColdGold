/**
 * @file SkiTracks.h
 * @brief The tracks skis and boards leave in the snow: grooves with a depth. The wall towards the sun lies in shade,
 *        the far one catches the light, and a skid throws up a soft edge; so a track reads under any light, not only as
 *        a grey line. They stay until a sport clears them.
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"

#include <vector>

namespace coldgold
{

/** @brief How a piece of track looks. */
struct GrooveS
{
    float m_half = 0.025f;   ///< half its width (m)
    float m_skid = 0.0f;     ///< 0 carved .. 1 skidded: wider, shallower, its snow thrown up at the side
    float m_deep = 1.0f;     ///< how deep it looks (1 a ski's edge in groomed snow, less for a glide)
};

/**
 * @brief One piece of a groove (between beginGrooves() and endGrooves()).
 * @param[in] a       its start on the snow
 * @param[in] b       its end
 * @param[in] g       its look
 * @param[in] camera  the view (far pieces are drawn plainer, very far ones not at all)
 * @param[in] sun     towards the sun, normalized
 */
void drawGroove( Vector3 a, Vector3 b, const GrooveS &g, const Camera3D &camera, Vector3 sun );
/** @brief Begins drawing grooves (in the 3D pass, after the ground). */
void beginGrooves();
/** @brief Ends it. */
void endGrooves();

/** @brief The tracks of a sport's athletes. */
class SkiTracks
{
public:
    /**
     * @brief An athlete's ski or board where it is now; call it every frame, a point is kept every 35 cm.
     * @param[in] who   whose ski (0 .. 63; two skis count as two)
     * @param[in] at    the ski's middle on the snow
     * @param[in] down  it is on the snow (a lifted ski ends its track)
     * @param[in] g     the groove it leaves
     */
    void add( int who, Vector3 at, bool down, const GrooveS &g = {} );
    /**
     * @brief Draws them (in the 3D pass, after the ground, not in the shadow pass).
     * @param[in] camera  the view
     * @param[in] light   the light
     */
    void draw( const Camera3D &camera, const LightS &light ) const;
    /**
     * @brief The tracks of a figure's two skis (add()); a ski is down while it lies on the snow, not lifted for a stride.
     * @param[in] who     whose (0 .. 31)
     * @param[in] ski     the skis' matrices in the body's space (left, right)
     * @param[in] world   the body's space to the world
     * @param[in] on      the skis are on the feet and the athlete stands
     * @param[in] g       the groove
     */
    void addPair( int who, const Matrix ski[2], const Matrix &world, bool on, const GrooveS &g = {} );
    /** @brief A new race on fresh snow. */
    void clear();
    /** @return how many points are kept */
    size_t size() const { return m_points.size(); }

private:
    /** @brief A point of a track. */
    struct PointS
    {
        Vector3 m_from;    ///< the point before it
        Vector3 m_to;      ///< the point
        GrooveS m_look;    ///< the piece between them
    };
    /** @brief Where a ski was last. */
    struct LastS
    {
        Vector3 m_at{};        ///< its last point
        bool    m_down = false;   ///< ... on the snow
    };
    std::vector<PointS> m_points;    ///< the pieces, the oldest first from m_next on once the ring is full
    size_t              m_next = 0;  ///< the ring's next place
    LastS               m_last[64];  ///< each ski's last point
};

}   // namespace coldgold
