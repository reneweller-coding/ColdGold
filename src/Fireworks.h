/**
 * @file Fireworks.h
 * @brief The fireworks of the night medal ceremony and the opening: rockets that climb on a thin tail and burst into
 *        round peonies, rings, willows that hang and fall in gold, two-coloured shells and crackling stars, all as
 *        additive glints, and a short finale where a salvo goes off together. The particles are cheap (one glint
 *        each, a second for the tail), their number is capped by the graphics level, and every burst lights the sky a
 *        little (flash()).
 * @author Rene Weller
 */
#pragma once

#include "Rng.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief The kinds of shell. */
enum class ShellE : int
{
    PEONY = 0,     ///< a round ball of stars
    RING = 1,      ///< a ring of stars in a tilted plane
    WILLOW = 2,    ///< slow gold stars that hang in the air and fall in long glittering trails
    DOUBLE = 3,    ///< a ball with a second colour in its middle
    CRACKLE = 4,   ///< many small white stars that twinkle
    PALM = 5       ///< a few thick arms that droop
};

/** @brief A show's setup: where the shells go up and how large the bursts are. */
struct ShowS
{
    Vector3 m_centre = { 0.0f, 0.0f, 0.0f };   ///< the middle of the burst area (the ground under it)
    float   m_halfX = 20.0f;                   ///< how far across the shells go off from the middle
    float   m_halfZ = 6.0f;                    ///< ... along
    float   m_low = 12.0f;                     ///< the lowest burst (m above the ground)
    float   m_high = 22.0f;                    ///< the highest burst
    float   m_size = 1.0f;                     ///< the bursts' radius factor (1: a ball of about 7 m)
    float   m_rate = 1.5f;                     ///< shells a second in the main part
    Color   m_palette[6] = {};                 ///< the colours (a few: red, gold, blue, white, green, pink)
    int     m_colors = 6;                      ///< how many of them are used
};

/** @brief A firework show. */
class Fireworks
{
public:
    /**
     * @brief Sets the particle budget by the graphics level (call once).
     * @param[in] quality  0 low .. 2 high
     */
    void setQuality( int quality );

    /** @brief Clears the sky. */
    void clear();

    /**
     * @brief One shell goes up: it climbs from a mortar to the burst point and bursts.
     * @param[in] from   where it leaves the ground
     * @param[in] burst  where it bursts
     * @param[in] kind   the shell
     * @param[in] a      the stars' colour
     * @param[in] b      the second colour (a double shell's middle, the tail's tint)
     * @param[in] size   the burst's radius factor
     */
    void launch( Vector3 from, Vector3 burst, ShellE kind, Color a, Color b, float size );

    /**
     * @brief The show's schedule: shells at random places by the show's rate; from @p finale on (0 .. 1, a ramp over the
     *        last seconds) a salvo goes off, shell after shell close together.
     * @param[in] show    the setup
     * @param[in] dt      seconds
     * @param[in] active  shells may be launched
     * @param[in] finale  0 the ordinary show .. 1 the finale at its peak
     */
    void run( const ShowS &show, float dt, bool active, float finale );

    /**
     * @brief Moves the stars on.
     * @param[in] dt  seconds
     */
    void update( float dt );

    /**
     * @brief Draws the glints (inside the 3D pass; it switches to additive blending and back).
     * @param[in] camera  the view
     * @param[in] glint   a star's picture (four soft rays)
     * @param[in] scale   the stars' size factor (1: as the opening's)
     */
    void draw( const Camera3D &camera, const Texture2D &glint, float scale = 1.0f ) const;

    /** @return the sky's flash of the last bursts: colour and strength in the alpha (0 .. about 30), for an additive veil */
    Color flash() const;

    /** @return a burst went off since the last call (the sound's cue; the strength 0 .. 1 in @p strength, if given) */
    bool burstHeard( float *strength = nullptr );

    /** @return stars alive */
    size_t count() const { return m_stars.size(); }

private:
    /** @brief One star, rocket or tail glint. */
    struct StarS
    {
        Vector3 m_pos;       ///< where
        Vector3 m_vel;       ///< its velocity
        float   m_life;      ///< seconds left
        float   m_span;      ///< seconds in all
        float   m_drag;      ///< how fast the air slows it (1/s)
        float   m_size;      ///< its glint's size (m)
        Color   m_color;     ///< its colour
        int     m_kind;      ///< 0 a rocket, 1 a star, 2 a willow star (sheds glitter), 3 a twinkling star, 4 glitter
        float   m_phase;     ///< its twinkle's offset
    };
    /** @brief A shell waiting to burst (the rocket's flight is a star of kind 0 that carries its shell). */
    struct ShellS
    {
        ShellE m_kind;    ///< the shell
        Color  m_a;       ///< its colours
        Color  m_b;       ///< ... second
        float  m_size;    ///< its burst's radius factor
    };

    std::vector<StarS>  m_stars;        ///< all the particles
    std::vector<ShellS> m_shells;       ///< the shells in flight (by the rocket's slot in m_rockets)
    std::vector<int>    m_shellOf;      ///< for each star: its shell (-1 none)
    Rng                 m_rng{ 6151u };   ///< its randomness
    int                 m_cap = 1100;   ///< most particles
    float               m_density = 1.0f;   ///< the bursts' star count factor
    float               m_next = 0.0f;  ///< seconds until the next shell of the ordinary show
    float               m_salvo = 0.0f; ///< seconds until the next shell of the finale
    float               m_flash = 0.0f; ///< the sky's flash (0 .. 1)
    Vector3             m_flashTint = { 1.0f, 1.0f, 1.0f };   ///< its colour
    float               m_heard = 0.0f; ///< the strongest burst not yet taken by burstHeard()
    int                 m_round = 0;    ///< counts the shells (the palette's walk)

    /** @brief Bursts shell @p s at @p at. */
    void burst( const ShellS &s, Vector3 at );
    /** @brief Adds a star (if there is room). */
    void add( const StarS &s, int shell = -1 );
};

}   // namespace coldgold
