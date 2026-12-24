/**
 * @file SkiTracks.cpp
 * @brief The tracks skis and boards leave in the snow.
 * @author Rene Weller
 */
#include "SkiTracks.h"

#include "MathUtil.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr size_t MostPoints = 14000;   ///< the ring's size (about 5 km of single tracks)
constexpr float  Step = 0.35f;         ///< metres between two points
constexpr float  Near = 34.0f;         ///< up to here a groove has its two walls (m)
constexpr float  Far = 170.0f;         ///< beyond, none is drawn

/** @brief A strip along the piece from u0 to u1 metres beside its middle, its colour fading from one edge to the other. */
void strip( Vector3 a, Vector3 b, Vector3 side, float u0, float u1, Color c0, Color c1 )
{
    rlColor4ub( c0.r, c0.g, c0.b, c0.a );
    rlVertex3f( a.x + side.x * u0, a.y + side.y * u0, a.z + side.z * u0 );
    rlColor4ub( c1.r, c1.g, c1.b, c1.a );
    rlVertex3f( a.x + side.x * u1, a.y + side.y * u1, a.z + side.z * u1 );
    rlVertex3f( b.x + side.x * u1, b.y + side.y * u1, b.z + side.z * u1 );
    rlColor4ub( c0.r, c0.g, c0.b, c0.a );
    rlVertex3f( b.x + side.x * u0, b.y + side.y * u0, b.z + side.z * u0 );
}

unsigned char alphaOf( float a )
{
    return static_cast<unsigned char>( clampf( a, 0.0f, 255.0f ) );
}

}   // namespace

void beginGrooves()
{
    rlBegin( RL_QUADS );
}

void endGrooves()
{
    rlEnd();
}

void drawGroove( Vector3 a, Vector3 b, const GrooveS &g, const Camera3D &camera, Vector3 sun )
{
    const float d2 = Vector3DistanceSqr( b, camera.position );
    if ( d2 > Far * Far ) return;
    const Vector3 way = b - a;
    const float   length = Vector3Length( way );
    if ( length < 1e-4f ) return;
    const Vector3 side = Vector3Normalize( Vector3CrossProduct( way * ( 1.0f / length ), { 0.0f, 1.0f, 0.0f } ) );
    const float   half = g.m_half * ( 1.0f + 3.2f * g.m_skid );
    const float   d = std::sqrt( d2 );
    // Thinner than a pixel it would flicker: far off a little wider and fainter, then gone.
    const float   wide = std::max( half, 0.0011f * d );
    const float   fade = ( half / wide ) * ( 1.0f - smooth01( ( d - 0.6f * Far ) / ( 0.4f * Far ) ) );
    const float   deep = g.m_deep * fade;
    const Color   floorC = { 112, 134, 172, alphaOf( ( 95.0f - 25.0f * g.m_skid ) * deep ) };
    if ( d > Near )
    {
        strip( a, b, side, -wide, wide, floorC, floorC );
        return;
    }
    // The sun across the track: the wall on its side is in the shade, the other one lit (more so under a low sun).
    const float   across = clampf( Vector3DotProduct( side, sun ) / std::max( sun.y, 0.15f ), -1.0f, 1.0f );
    const float   to = across >= 0.0f ? 1.0f : -1.0f, strong = 0.35f + 0.65f * std::fabs( across );
    const Color   shade = { 74, 98, 146, alphaOf( 175.0f * deep * strong ) }, shade0 = { 74, 98, 146, 0 };
    const Color   light = { 255, 255, 255, alphaOf( 165.0f * deep * strong ) }, light0 = { 255, 255, 255, 0 };
    const float   wall = half * ( 0.75f + 0.4f * g.m_skid );
    strip( a, b, side, -half, half, floorC, floorC );
    strip( a, b, side, to * ( half + 0.2f * wall ), to * ( half - wall ), shade, shade0 );
    strip( a, b, side, -to * ( half - 0.2f * wall ), -to * ( half + wall ), light, light0 );
}

void SkiTracks::add( int who, Vector3 at, bool down, const GrooveS &g )
{
    if ( who < 0 || who >= static_cast<int>( std::size( m_last ) ) ) return;
    LastS &l = m_last[who];
    if ( !down )
    {
        l.m_down = false;
        return;
    }
    const float gone = Vector3Distance( at, l.m_at );
    if ( !l.m_down || gone > 4.0f )   // set down again, or put somewhere else
    {
        l = { at, true };
        return;
    }
    if ( gone < Step ) return;
    const PointS p = { l.m_at, at, g };
    if ( m_points.size() < MostPoints )
        m_points.push_back( p );
    else
    {
        m_points[m_next] = p;
        m_next = ( m_next + 1 ) % MostPoints;
    }
    l.m_at = at;
}

void SkiTracks::addPair( int who, const Matrix ski[2], const Matrix &world, bool on, const GrooveS &g )
{
    for ( int k = 0; k < 2; ++k )
    {
        const Vector3 body = { ski[k].m12, ski[k].m13, ski[k].m14 };
        Vector3       at = Vector3Transform( body, world );
        // The body's space has its origin on the snow under him: the ski lies on it along the slope he stands on.
        const Vector3 up = Vector3Normalize( Vector3{ world.m4, world.m5, world.m6 } );
        at = at - up * ( body.y - 0.03f );
        add( who * 2 + k, at, on && body.y < 0.07f, g );
    }
}

void SkiTracks::draw( const Camera3D &camera, const LightS &light ) const
{
    if ( m_points.empty() ) return;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    const Vector3 look = Vector3Normalize( camera.target - camera.position );
    beginGrooves();
    for ( const PointS &p : m_points )
    {
        const Vector3 rel = p.m_to - camera.position;
        if ( Vector3DotProduct( rel, look ) < -2.0f ) continue;
        drawGroove( p.m_from, p.m_to, p.m_look, camera, sun );
    }
    endGrooves();
}

void SkiTracks::clear()
{
    m_points.clear();
    m_next = 0;
    for ( LastS &l : m_last ) l = {};
}

}   // namespace coldgold
