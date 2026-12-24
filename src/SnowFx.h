/**
 * @file SnowFx.h
 * @brief Snow and ice thrown up by the athletes, in one look for every sport: the wide sheet of snow of a hockey stop
 *        in the finish, the spray off an edge carving hard, the ring thrown up by a landing from the air, the shavings
 *        of a skate's push and stop with the fine white scratch the blades leave, the ice dust at a sled's runners in a
 *        curve. Soft puffs lit by the light of the day (glowing against the sun) and small crystals that glint; their
 *        numbers follow the graphics (low: few, no glints). A sport keeps one, feeds it where things happen, moves it
 *        once a frame and draws it after its scene (never into the shadow map).
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"
#include "SkiTracks.h"

#include <cstdint>
#include <vector>

namespace coldgold
{

/** @brief One sport's thrown snow and ice. */
class SnowFx
{
public:
    /**
     * @brief The graphics level (how many bits: 0 low a few puffs and no glints, 1 medium, 2 high).
     * @param[in] graphics  0 .. 2
     */
    void setQuality( int graphics ) { m_quality = graphics < 0 ? 0 : graphics > 2 ? 2 : graphics; }

    /**
     * @brief A hockey stop: for about half a second a wide sheet of snow thrown off the edges ahead, the way the
     *        athlete still slides, fanning out along the skis (once, when the stop begins).
     * @param[in] at     where the skis are (their middle on the snow)
     * @param[in] slide  the velocity the athlete slides with (m/s)
     */
    void hockeyStop( Vector3 at, Vector3 slide );

    /**
     * @brief An edge carving: snow sprayed off it to the outside of the turn, the more the harder and faster.
     * @param[in] at       the edge on the snow
     * @param[in] outward  towards the outside of the turn (horizontal)
     * @param[in] vel      the athlete's velocity (m/s)
     * @param[in] edge     how hard the edge bites (0 none .. 1 full)
     * @param[in] dt       seconds of this frame
     */
    void carve( Vector3 at, Vector3 outward, Vector3 vel, float edge, float dt );

    /**
     * @brief Ice shavings: a skate's push or a stop throws chips and a puff of frost off the blade.
     * @param[in] at        the blade on the ice
     * @param[in] away      where they fly (horizontal: out and back from a push, ahead in a stop)
     * @param[in] strength  0 .. 1 (a stop from speed 1)
     */
    void shave( Vector3 at, Vector3 away, float strength );

    /**
     * @brief The fine white scratch a blade leaves on the ice, fading over some seconds (call each frame with the
     *        blade's place; a skater a track of its own).
     * @param[in] who  the skater (0 .. 7)
     * @param[in] at   the blade on the ice
     * @param[in] on   the blade is down (a lifted blade breaks the line)
     */
    void blade( int who, Vector3 at, bool on );

    /**
     * @brief Ice dust at a sled's runners in a curve: a fine haze swept off the ice, outwards.
     * @param[in] at       the runners
     * @param[in] vel      the sled's velocity (m/s)
     * @param[in] outward  towards the outside of the curve
     * @param[in] amount   how much (0 none .. 1 a hard curve at speed)
     * @param[in] dt       seconds of this frame
     */
    void iceDust( Vector3 at, Vector3 vel, Vector3 outward, float amount, float dt );

    /**
     * @brief A board or skis set down from the air: a ring of powder thrown out round the landing, more of it ahead
     *        with the speed, and a burst of grains glinting in it (once, at the touch-down).
     * @param[in] at        where the board meets the snow
     * @param[in] vel       the athlete's velocity at the touch-down (m/s)
     * @param[in] strength  0 .. 1 (a hard landing from high up 1)
     */
    void landing( Vector3 at, Vector3 vel, float strength );

    /**
     * @brief Moves everything on.
     * @param[in] dt  seconds
     */
    void update( float dt );

    /**
     * @brief Draws it (inside the 3D pass, after the solid scene; not in the shadow pass).
     * @param[in] camera  the view
     * @param[in] light   the light (the colour of the snow in it, the sun for the glow and the glints)
     */
    void draw( const Camera3D &camera, const LightS &light ) const;

    /** @return the tracks the skis and boards leave (SkiTracks.h); draw() draws them, clear() leaves them in the snow */
    SkiTracks &tracks() { return m_ski; }

    /** @brief Everything in the air gone (a new run); the tracks stay. */
    void clear();

private:
    /** @brief The kinds of bits. */
    enum KindE : uint8_t
    {
        POWDER = 0,   ///< a soft cloud of snow, growing as it slows
        CRYSTAL = 1,  ///< a glinting grain of snow
        CHIP = 2,     ///< a chip of ice
        DUST = 3      ///< fine ice dust, a thin haze
    };

    /** @brief A bit in the air. */
    struct BitS
    {
        Vector3 m_pos{};        ///< where
        Vector3 m_vel{};        ///< its velocity
        float   m_life = 1.0f;  ///< seconds it lives
        float   m_age = 0.0f;   ///< seconds it has lived
        float   m_size = 0.2f;  ///< its size at the start (m)
        KindE   m_kind = POWDER;   ///< what
        uint8_t m_seed = 0;     ///< its own twinkle
    };

    /** @brief A hockey stop's sheet being thrown. */
    struct SheetS
    {
        Vector3 m_at{};       ///< where the skis are
        Vector3 m_slide{};    ///< the slide's velocity at its start
        float   m_left = 0.5f;   ///< seconds it still throws
        float   m_carry = 0.0f;  ///< bits owed (fractions of one)
    };

    /** @brief A blade's scratch: its recent points. */
    struct TrackS
    {
        std::vector<Vector4> m_points;   ///< x, y, z and the time it was cut (a negative w breaks the line)
    };

    /** @return a value 0 .. 1 (the effects' own randomness) */
    float rnd();
    /** @return a value lo .. hi */
    float rnd( float lo, float hi ) { return lo + ( hi - lo ) * rnd(); }
    /**
     * @brief Adds a bit (the oldest go when there are too many).
     * @param[in] b  it
     */
    void add( const BitS &b );

    std::vector<BitS>   m_bits;          ///< in the air
    std::vector<SheetS> m_sheets;        ///< hockey stops being thrown
    TrackS              m_tracks[8];     ///< the blades' scratches
    SkiTracks           m_ski;           ///< the tracks in the snow
    float               m_carveCarry = 0.0f;   ///< carving bits owed
    float               m_dustCarry = 0.0f;    ///< dust owed
    float               m_time = 0.0f;   ///< seconds (the scratches fade with it)
    uint32_t            m_state = 2463534242u;   ///< the randomness
    int                 m_quality = 2;   ///< see setQuality()
};

}   // namespace coldgold
