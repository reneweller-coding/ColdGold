/**
 * @file PeopleCheck.cpp
 * @brief The checks of the people's moments (part of `--sim --check --suite core`, no model, no window): the falls
 *        (Tumble.h) on the flat and on a steep slope, for every cause and gear: the body comes to rest in time, stays
 *        out of the surface, the getting up ends upright on its feet, the phases follow each other, and a replay of
 *        the same fall shows the same body at the same moment; the reactions after a run (Cheer.h): every one of the
 *        library gives sane numbers all through (the hips within a bounce, a hop off the snow and down again).
 * @author Rene Weller
 */
#include "Cheer.h"
#include "MathUtil.h"
#include "SportRegistry.h"
#include "Tumble.h"

#include <raymath.h>

#include <cmath>
#include <string>

namespace coldgold
{

namespace
{

/** @brief A test slope: its fall (rad) along +x, as a height field. */
struct SlopeS
{
    float m_angle = 0.0f;   ///< the slope (rad, falling towards +x)
};

/**
 * @param[in] c  the slope
 * @param[in] x  world x
 * @param[in] z  world z
 * @return its height there (a gentle wave on it)
 */
float slopeHeight( const void *c, float x, float z )
{
    const SlopeS *s = static_cast<const SlopeS *>( c );
    return -std::tan( s->m_angle ) * x + 0.15f * std::sin( x * 0.3f ) * std::cos( z * 0.25f );
}

/** @return a frame's position */
Vector3 originOf( const Matrix &m )
{
    return { m.m12, m.m13, m.m14 };
}

}   // namespace

/**
 * @brief The falls' checks.
 * @param[in,out] v  the verdict
 */
void checkTumble( VerdictS &v )
{
    const SlopeS       slopes[2] = { { 0.0f }, { 22.0f * DegToRad } };
    const TumbleCauseE causes[4] = { TumbleCauseE::EDGE, TumbleCauseE::BACK, TumbleCauseE::SIDE,
                                     TumbleCauseE::FORWARD };
    const TumbleGearE  gears[4] = { TumbleGearE::SKIS, TumbleGearE::BOARD, TumbleGearE::SKATES, TumbleGearE::NONE };
    int                falls = 0;
    for ( const SlopeS &slope : slopes )
        for ( int c = 0; c < 4; ++c )
            for ( int g = 0; g < 4; ++g )
                for ( unsigned seed = 1; seed <= 3; ++seed )
                {
                    ++falls;
                    TumbleStartS  s;
                    const float   speed = slope.m_angle > 0.0f ? 26.0f : 9.0f;
                    const Vector3 dir = { std::cos( slope.m_angle ), -std::sin( slope.m_angle ), 0.0f };
                    s.m_frame = MatrixMultiply( MatrixRotateY( Pi * 0.5f ), MatrixTranslate( 0.0f, 0.0f, 0.0f ) );
                    s.m_vel = dir * speed;
                    s.m_cause = causes[c];
                    s.m_gear = gears[g];
                    s.m_grip = gears[g] == TumbleGearE::SKATES ? 0.35f : 1.0f;
                    s.m_seed = seed * 7u + static_cast<unsigned>( c * 4 + g );
                    s.m_side = seed % 2 ? 1.0f : -1.0f;
                    s.m_quick = seed == 3;
                    Tumble a;
                    a.start( s, &slopeHeight, &slope );
                    std::string what = std::string( "tumble " ) + ( slope.m_angle > 0.0f ? "slope" : "flat" ) +
                                       " cause " + std::to_string( c ) + " gear " + std::to_string( g ) + " seed " +
                                       std::to_string( seed );
                    // Played through at 60 frames a second: nothing infinite, the body never deep in the surface, the
                    // phases in their order.
                    float deepest = 0.0f;
                    int   lastPhase = 0;
                    bool  finite = true, ordered = true;
                    for ( float t = 0.0f; t < 16.0f; t += 1.0f / 60.0f )
                    {
                        a.at( t );
                        const Vector3 c0 = a.centre();
                        finite = finite && std::isfinite( c0.x ) && std::isfinite( c0.y ) && std::isfinite( c0.z );
                        deepest = std::fmax( deepest, slopeHeight( &slope, c0.x, c0.z ) - c0.y );
                        const int p = static_cast<int>( a.phase() );
                        ordered = ordered && p >= lastPhase;
                        lastPhase = p;
                    }
                    v.fail( !finite, what + ": the body left the numbers", 0.0f );
                    v.fail( deepest > 0.05f, what + ": the body's middle went into the surface (m)", deepest );
                    v.fail( !ordered, what + ": the phases went back", 0.0f );
                    v.fail( a.phase() != TumblePhaseE::STAND, what + ": not standing again after 16 s",
                            static_cast<float>( a.phase() ) );
                    v.fail( a.upAt() > 13.0f, what + ": up again too late (s)", a.upAt() );
                    // Standing: the frame upright, its floor on the surface.
                    const Matrix  f = a.frame();
                    const Vector3 up = Vector3Normalize( { f.m4, f.m5, f.m6 } );
                    v.fail( up.y < 0.99f, what + ": standing, but the figure's frame is not upright", up.y );
                    const Vector3 o = originOf( f );
                    const float   floor = o.y - slopeHeight( &slope, o.x, o.z );
                    v.fail( std::fabs( floor ) > 0.35f, what + ": standing, the feet's floor is off the surface (m)",
                            floor );
                    // A replay: a second fall from the same moment, asked out of order, shows the same body.
                    Tumble b;
                    b.start( s, &slopeHeight, &slope );
                    b.at( 3.3f );
                    a.at( 3.3f );
                    const float off = Vector3Distance( a.centre(), b.centre() );
                    v.fail( off > 1e-4f, what + ": a replay shows another fall (m)", off );
                }
    v.fail( falls != 2 * 4 * 4 * 3, "tumble: not every fall was tried", static_cast<float>( falls ) );

    // The reactions after a run: through ten seconds of each, finite, the hips within a bounce, a hop that comes down.
    for ( int k = 0; k < Cheer::Kinds; ++k )
    {
        float lowest = 0.0f, deepest = 0.0f, highest = 0.0f, lastHop = 0.0f;
        bool  finite = true;
        for ( float t = 0.0f; t < 10.0f; t += 1.0f / 30.0f )
        {
            float           drop = 0.0f, hop = 0.0f;
            const BodyPlanS p = Cheer::planOf( static_cast<CheerKindE>( k ), t, k % 2 ? 1.0f : -1.0f, drop, hop );
            for ( int s = 0; s < 2; ++s )
                finite = finite && std::isfinite( p.m_hand[s].x ) && std::isfinite( p.m_hand[s].y ) &&
                         std::isfinite( p.m_hand[s].z );
            finite = finite && std::isfinite( p.m_nod ) && std::isfinite( drop ) && std::isfinite( hop );
            lowest = std::fmin( lowest, drop );
            deepest = std::fmax( deepest, drop );
            highest = std::fmax( highest, hop );
            lastHop = hop;
        }
        const std::string what = "cheer " + std::to_string( k );
        v.fail( !finite, what + ": the posture left the numbers", 0.0f );
        v.fail( deepest > 0.2f || lowest < -0.1f, what + ": the hips sink or rise too far (m)", deepest - lowest );
        v.fail( highest > 0.3f, what + ": a hop too high (m)", highest );
        v.fail( lastHop > 0.01f, what + ": held in the air at the end (m)", lastHop );
    }
}

}   // namespace coldgold
