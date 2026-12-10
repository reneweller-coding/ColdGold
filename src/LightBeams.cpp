/**
 * @file LightBeams.cpp
 * @brief The floodlights' beams at night.
 * @author Rene Weller
 */
#include "LightBeams.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

constexpr float TipRadius = 0.7f;   ///< the beam's radius at the lamp head (m)
constexpr float Reach = 380.0f;     ///< beams farther from the camera are left out (the haze has them)

/**
 * @brief The two directions across a beam.
 * @param[in]  d  along it (unit)
 * @param[out] u  across
 * @param[out] v  across, the other way
 */
void across( Vector3 d, Vector3 &u, Vector3 &v )
{
    u = Vector3CrossProduct( d, { 0.0f, 1.0f, 0.0f } );
    if ( Vector3Length( u ) < 1e-3f ) u = Vector3CrossProduct( d, { 1.0f, 0.0f, 0.0f } );
    u = Vector3Normalize( u );
    v = Vector3CrossProduct( d, u );
}

}   // namespace

void drawBeams( const std::vector<BeamS> &beams, const Camera3D &camera, const LightS &light, int quality, float near )
{
    if ( light.m_night < 0.5f || beams.empty() ) return;
    // Falling snow and haze scatter more of the light out of the beam towards the eye.
    const float air = 0.6f + 0.22f * std::min( light.m_snow, 3.0f ) + 150.0f * light.m_fogDensity;
    const int   segs = quality <= 0 ? 8 : 14;
    // Rings along the beam (share of its length): close together at the lamp, where it changes most.
    constexpr float Rings[] = { 0.0f, 0.05f, 0.16f, 0.36f, 0.62f, 1.0f };
    constexpr int   RingCount = static_cast<int>( sizeof( Rings ) / sizeof( Rings[0] ) );
    const Vector3   look = Vector3Normalize( camera.target - camera.position );
    rlDrawRenderBatchActive();
    BeginBlendMode( BLEND_ADDITIVE );
    rlDisableDepthMask();
    rlBegin( RL_TRIANGLES );
    for ( const BeamS &b : beams )
    {
        const Vector3 axis = b.m_to - b.m_from;
        const float   len = Vector3Length( axis );
        if ( len < 1.0f ) continue;
        // Far away, or wholly behind the camera: left out.
        const Vector3 mid = b.m_from + axis * 0.5f;
        const float   far = Vector3Distance( mid, camera.position );
        if ( far > Reach || ( Vector3DotProduct( mid - camera.position, look ) < -len && far > len ) ) continue;
        const Vector3 d = axis * ( 1.0f / len );
        Vector3       u, v;
        across( d, u, v );
        const float slant = ( b.m_radius - TipRadius ) / len;
        Vector3     pos[RingCount][15];
        float       glow[RingCount][15];
        for ( int k = 0; k < RingCount; ++k )
        {
            const float t = Rings[k];
            const float r = lerpf( TipRadius, b.m_radius, t );
            // Brightest just out of the lamp, fading out towards the ground.
            const float along = ( 0.4f + 0.6f * smooth01( t / 0.05f ) ) * std::pow( 1.0f - t, 1.2f );
            for ( int s = 0; s <= segs; ++s )
            {
                const float   a = 2.0f * Pi * static_cast<float>( s ) / static_cast<float>( segs );
                const Vector3 radial = u * std::cos( a ) + v * std::sin( a );
                const Vector3 p = b.m_from + d * ( t * len ) + radial * r;
                const Vector3 n = Vector3Normalize( radial - d * slant );
                const Vector3 toEye = camera.position - p;
                const float   dist = std::max( Vector3Length( toEye ), 1e-3f );
                // Seen edge-on the cone's wall is thin: its rim fades, its middle (front and back wall) glows.
                const float facing = std::fabs( Vector3DotProduct( n, toEye ) ) / dist;
                const float fog = std::exp( -dist * light.m_fogDensity * 1.5f );
                // Close by, a beam's wall would sweep over the whole picture.
                const float close = smooth01( ( dist - 3.0f ) / near );
                pos[k][s] = p;
                glow[k][s] = 0.26f * air * along * facing * facing * fog * close;
            }
        }
        for ( int k = 0; k + 1 < RingCount; ++k )
            for ( int s = 0; s < segs; ++s )
            {
                const int idx[6][2] = { { k, s }, { k + 1, s },     { k + 1, s + 1 },
                                        { k, s }, { k + 1, s + 1 }, { k, s + 1 } };
                for ( const auto &q : idx )
                {
                    rlColor4f( 1.0f, 0.95f, 0.84f, glow[q[0]][q[1]] );
                    const Vector3 &p = pos[q[0]][q[1]];
                    rlVertex3f( p.x, p.y, p.z );
                }
            }
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
}

float beamLight( const std::vector<BeamS> &beams, Vector3 p )
{
    float best = 0.0f;
    for ( const BeamS &b : beams )
    {
        const Vector3 axis = b.m_to - b.m_from;
        const float   len2 = Vector3DotProduct( axis, axis );
        if ( len2 < 1.0f ) continue;
        const Vector3 rel = p - b.m_from;
        const float   t = Vector3DotProduct( rel, axis ) / len2;
        if ( t <= 0.0f || t >= 1.0f ) continue;
        const float r = lerpf( TipRadius, b.m_radius, t );
        const float off = Vector3Length( rel - axis * t );
        if ( off >= r ) continue;
        const float in = 1.0f - off / r;
        best = std::max( best, in * in * ( 1.0f - t ) );
    }
    return best;
}

}   // namespace coldgold
