/**
 * @file SnowFx.cpp
 * @brief The thrown snow and ice: hockey stops, carving spray, landings, ice shavings and scratches, ice dust.
 * @author Rene Weller
 */
#include "SnowFx.h"

#include "MathUtil.h"
#include "Puff.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float ScratchLife = 4.0f;   ///< seconds a blade's scratch stays visible

/** @return the most bits in the air at a graphics level */
size_t mostBits( int quality )
{
    return quality >= 2 ? 2600u : quality == 1 ? 1300u : 320u;
}

/**
 * @param[in] q  the graphics level
 * @param[in] a  low
 * @param[in] b  medium
 * @param[in] c  high
 * @return the one for the level
 */
float byQuality( int q, float a, float b, float c )
{
    return q >= 2 ? c : q == 1 ? b : a;
}

}   // namespace

float SnowFx::rnd()
{
    m_state ^= m_state << 13;
    m_state ^= m_state >> 17;
    m_state ^= m_state << 5;
    return static_cast<float>( m_state & 0xFFFFFFu ) / static_cast<float>( 0x1000000 );
}

void SnowFx::add( const BitS &b )
{
    if ( m_bits.size() >= mostBits( m_quality ) ) m_bits.erase( m_bits.begin(), m_bits.begin() + static_cast<long>( m_bits.size() / 8 + 1 ) );
    m_bits.push_back( b );
}

void SnowFx::clear()
{
    m_bits.clear();
    m_sheets.clear();
    for ( TrackS &t : m_tracks ) t.m_points.clear();
    m_carveCarry = m_dustCarry = 0.0f;
}

void SnowFx::hockeyStop( Vector3 at, Vector3 slide )
{
    if ( Vector3Length( slide ) < 2.0f ) return;
    SheetS s;
    s.m_at = at;
    s.m_slide = slide;
    m_sheets.push_back( s );
}

void SnowFx::carve( Vector3 at, Vector3 outward, Vector3 vel, float edge, float dt )
{
    const float speed = Vector3Length( vel );
    const float k = clampf( edge, 0.0f, 1.0f ) * clampf( ( speed - 4.0f ) / 18.0f, 0.0f, 1.0f );
    if ( k <= 0.01f ) return;
    m_carveCarry += dt * k * byQuality( m_quality, 20.0f, 70.0f, 120.0f );
    const float glints = byQuality( m_quality, 0.0f, 0.8f, 1.2f );
    while ( m_carveCarry >= 1.0f )
    {
        m_carveCarry -= 1.0f;
        BitS b;
        b.m_pos = at + Vector3{ rnd( -0.15f, 0.15f ), 0.05f, rnd( -0.15f, 0.15f ) };
        b.m_vel = vel * rnd( 0.30f, 0.60f ) + outward * ( rnd( 1.5f, 5.0f ) * ( 0.5f + 0.5f * edge ) ) +
                  Vector3{ 0.0f, rnd( 0.8f, 2.6f ), 0.0f };
        b.m_size = rnd( 0.14f, 0.30f );
        b.m_life = rnd( 0.4f, 0.8f );
        add( b );
        if ( rnd() < glints )
        {
            b.m_kind = CRYSTAL;
            b.m_size = rnd( 0.010f, 0.020f );
            b.m_life = rnd( 0.3f, 0.6f );
            b.m_vel = b.m_vel * rnd( 1.0f, 1.3f );
            b.m_seed = static_cast<uint8_t>( rnd() * 255.0f );
            add( b );
        }
    }
}

void SnowFx::shave( Vector3 at, Vector3 away, float strength )
{
    strength = clampf( strength, 0.0f, 1.0f );
    if ( strength <= 0.02f ) return;
    const Vector3 across = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, away ) );
    const int     chips = static_cast<int>( std::round( strength * byQuality( m_quality, 3.0f, 9.0f, 16.0f ) ) );
    for ( int i = 0; i < chips; ++i )
    {
        BitS b;
        b.m_kind = CHIP;
        b.m_pos = at + across * rnd( -0.12f, 0.12f ) + Vector3{ 0.0f, 0.03f, 0.0f };
        b.m_vel = away * ( rnd( 1.0f, 3.5f ) * ( 0.5f + strength ) ) + across * rnd( -0.8f, 0.8f ) + Vector3{ 0.0f, rnd( 0.4f, 1.6f ), 0.0f };
        b.m_size = rnd( 0.012f, 0.022f );
        b.m_life = rnd( 0.35f, 0.7f );
        b.m_seed = static_cast<uint8_t>( rnd() * 255.0f );
        add( b );
    }
    // A puff of frost with them.
    const int frost = strength > 0.3f ? static_cast<int>( byQuality( m_quality, 1.0f, 2.0f, 3.0f ) ) : 1;
    for ( int i = 0; i < frost; ++i )
    {
        BitS b;
        b.m_kind = DUST;
        b.m_pos = at + across * rnd( -0.1f, 0.1f ) + Vector3{ 0.0f, 0.05f, 0.0f };
        b.m_vel = away * rnd( 0.5f, 1.6f ) + Vector3{ 0.0f, rnd( 0.2f, 0.6f ), 0.0f };
        b.m_size = rnd( 0.12f, 0.22f ) * ( 0.7f + 0.6f * strength );
        b.m_life = rnd( 0.4f, 0.75f );
        add( b );
    }
}

void SnowFx::blade( int who, Vector3 at, bool on )
{
    if ( who < 0 || who >= 8 || m_quality < 1 ) return;
    std::vector<Vector4> &p = m_tracks[who].m_points;
    if ( on )
    {
        if ( p.empty() || p.back().w < 0.0f || std::hypot( p.back().x - at.x, p.back().z - at.z ) >= 0.3f )
            p.push_back( { at.x, at.y + 0.006f, at.z, m_time } );
    }
    else if ( !p.empty() && p.back().w >= 0.0f )
        p.push_back( { at.x, at.y, at.z, -1.0f } );
    if ( p.size() > 600 ) p.erase( p.begin(), p.begin() + 100 );
}

void SnowFx::iceDust( Vector3 at, Vector3 vel, Vector3 outward, float amount, float dt )
{
    amount = clampf( amount, 0.0f, 1.0f );
    if ( amount <= 0.02f || m_quality < 1 ) return;
    m_dustCarry += dt * amount * byQuality( m_quality, 0.0f, 50.0f, 100.0f );
    while ( m_dustCarry >= 1.0f )
    {
        m_dustCarry -= 1.0f;
        BitS b;
        b.m_kind = DUST;
        b.m_pos = at + Vector3{ rnd( -0.2f, 0.2f ), 0.04f, rnd( -0.2f, 0.2f ) };
        b.m_vel = vel * rnd( 0.5f, 0.85f ) + outward * rnd( 0.5f, 2.5f ) + Vector3{ 0.0f, rnd( 0.1f, 0.7f ), 0.0f };
        b.m_size = rnd( 0.15f, 0.32f );
        b.m_life = rnd( 0.5f, 0.9f );
        add( b );
        if ( rnd() < 0.35f )
        {
            b.m_kind = CHIP;
            b.m_size = rnd( 0.010f, 0.018f );
            b.m_life = rnd( 0.25f, 0.5f );
            b.m_seed = static_cast<uint8_t>( rnd() * 255.0f );
            add( b );
        }
    }
}

void SnowFx::landing( Vector3 at, Vector3 vel, float strength )
{
    strength = clampf( strength, 0.0f, 1.0f );
    if ( strength <= 0.02f ) return;
    const Vector3 flat = { vel.x, 0.0f, vel.z };
    const float   speed = Vector3Length( flat );
    const Vector3 dir = speed > 0.1f ? flat * ( 1.0f / speed ) : Vector3{ 1.0f, 0.0f, 0.0f };
    const Vector3 across = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, dir ) );
    // The powder: a cloud thrown out to both sides of the board where it hit, some of it carried on with the run,
    // higher the harder it was (a dense burst: a few dozen puffs alone read as nothing on bright snow).
    const int powder = static_cast<int>( std::round( ( 0.4f + 0.6f * strength ) * byQuality( m_quality, 40.0f, 110.0f, 180.0f ) ) );
    for ( int i = 0; i < powder; ++i )
    {
        const float side = rnd( -1.0f, 1.0f );
        BitS        b;
        b.m_pos = at + across * ( side * 0.6f ) + dir * rnd( -0.4f, 0.8f ) + Vector3{ 0.0f, 0.08f, 0.0f };
        b.m_vel = dir * ( speed * rnd( 0.15f, 0.6f ) ) + across * ( side * rnd( 1.5f, 4.5f ) ) +
                  Vector3{ 0.0f, rnd( 1.2f, 3.6f ) * ( 0.6f + 0.4f * strength ), 0.0f };
        b.m_size = rnd( 0.3f, 0.6f ) * ( 0.7f + 0.5f * strength );
        b.m_life = rnd( 0.6f, 1.3f );
        add( b );
    }
    // The grains glinting in it.
    const int glints = static_cast<int>( std::round( strength * byQuality( m_quality, 0.0f, 60.0f, 110.0f ) ) );
    for ( int i = 0; i < glints; ++i )
    {
        const float side = rnd( -1.0f, 1.0f );
        BitS        b;
        b.m_kind = CRYSTAL;
        b.m_pos = at + across * ( side * 0.4f ) + Vector3{ 0.0f, 0.06f, 0.0f };
        b.m_vel = dir * ( speed * rnd( 0.4f, 0.9f ) ) + across * ( side * rnd( 2.0f, 5.0f ) ) + Vector3{ 0.0f, rnd( 2.0f, 4.5f ), 0.0f };
        b.m_size = rnd( 0.012f, 0.024f );
        b.m_life = rnd( 0.4f, 0.9f );
        b.m_seed = static_cast<uint8_t>( rnd() * 255.0f );
        add( b );
    }
}

void SnowFx::update( float dt )
{
    m_time += dt;
    // The hockey stops: the sheet thrown off the edges ahead, fanning out along the skis, weaker as the slide dies.
    const float powderRate = byQuality( m_quality, 90.0f, 260.0f, 420.0f );
    const float glintRate = byQuality( m_quality, 0.0f, 220.0f, 520.0f );
    for ( SheetS &s : m_sheets )
    {
        const float   fade = clampf( s.m_left / 0.5f, 0.0f, 1.0f );
        const float   speed = Vector3Length( s.m_slide );
        const Vector3 dir = s.m_slide * ( 1.0f / std::max( speed, 0.1f ) );
        const Vector3 across = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, dir ) );
        s.m_at = s.m_at + s.m_slide * ( 0.6f * fade * dt );
        s.m_carry += dt * ( powderRate + glintRate );
        while ( s.m_carry >= 1.0f )
        {
            s.m_carry -= 1.0f;
            BitS b;
            b.m_kind = rnd() * ( powderRate + glintRate ) < powderRate ? POWDER : CRYSTAL;
            b.m_pos = s.m_at + dir * 0.35f + across * rnd( -0.9f, 0.9f ) + Vector3{ 0.0f, 0.06f, 0.0f };
            b.m_vel = dir * ( speed * rnd( 0.45f, 0.95f ) * fade + rnd( 1.0f, 3.0f ) ) + across * rnd( -2.0f, 2.0f ) +
                      Vector3{ 0.0f, rnd( 2.0f, 5.0f ) * ( 0.5f + 0.5f * fade ), 0.0f };
            if ( b.m_kind == POWDER )
            {
                b.m_size = rnd( 0.25f, 0.5f );
                b.m_life = rnd( 0.5f, 1.0f );
            }
            else
            {
                b.m_vel = b.m_vel * rnd( 0.9f, 1.3f );
                b.m_size = rnd( 0.012f, 0.024f );
                b.m_life = rnd( 0.5f, 1.1f );
                b.m_seed = static_cast<uint8_t>( rnd() * 255.0f );
            }
            add( b );
        }
        s.m_left -= dt;
    }
    std::erase_if( m_sheets, []( const SheetS &s ) { return s.m_left <= 0.0f; } );
    // The bits: a cloud of powder is held up by the air, a grain or a chip falls.
    for ( BitS &b : m_bits )
    {
        const float drag = b.m_kind == POWDER ? 2.4f : b.m_kind == DUST ? 3.0f : 0.8f;
        const float fall = b.m_kind == POWDER ? 5.0f : b.m_kind == DUST ? 0.6f : 9.0f;
        b.m_vel.y -= fall * dt;
        b.m_vel = b.m_vel * std::exp( -drag * dt );
        b.m_pos = b.m_pos + b.m_vel * dt;
        b.m_age += dt;
    }
    std::erase_if( m_bits, []( const BitS &b ) { return b.m_age >= b.m_life; } );
    for ( TrackS &t : m_tracks )
    {
        size_t old = 0;
        while ( old < t.m_points.size() && ( t.m_points[old].w < 0.0f || m_time - t.m_points[old].w > ScratchLife ) ) ++old;
        if ( old > 0 ) t.m_points.erase( t.m_points.begin(), t.m_points.begin() + static_cast<long>( old ) );
    }
}

void SnowFx::draw( const Camera3D &camera, const LightS &light ) const
{
    m_ski.draw( camera, light );
    if ( m_bits.empty() && std::all_of( std::begin( m_tracks ), std::end( m_tracks ), []( const TrackS &t ) { return t.m_points.size() < 2; } ) )
        return;
    // The snow's colour in this light: white at noon, a warm pink in the evening sun, cool and dimmer at night or
    // under a grey sky.
    // (Never much darker than the snow it comes off: under a grey sky or the floodlights a dim cloud read as smoke.)
    const Vector3 v = light.m_sunColor * ( 0.6f * ( 1.0f - 0.5f * light.m_clouds ) ) + light.m_skyAmbient * 0.6f;
    const float   most = std::max( { v.x, v.y, v.z, 1e-3f } );
    const float   bright = std::max( std::min( 1.0f, most * 1.15f ) * 0.98f, light.m_night > 0.5f ? 0.78f : 0.9f );
    const Vector3 c = v * ( bright / most );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    const Vector3 look = Vector3Normalize( camera.target - camera.position );
    auto          seen = [&]( Vector3 p, float reach )
    {
        const Vector3 rel = p - camera.position;
        return Vector3DotProduct( rel, look ) > -1.0f && Vector3LengthSqr( rel ) < reach * reach;
    };
    // The blades' scratches: thin pale lines on the ice, fading.
    rlBegin( RL_QUADS );
    for ( const TrackS &t : m_tracks )
        for ( size_t i = 1; i < t.m_points.size(); ++i )
        {
            const Vector4 &a = t.m_points[i - 1], &b = t.m_points[i];
            if ( a.w < 0.0f || b.w < 0.0f ) continue;
            const Vector3 pa = { a.x, a.y, a.z }, pb = { b.x, b.y, b.z };
            if ( !seen( pb, 70.0f ) ) continue;
            const float   fade = clampf( 1.0f - ( m_time - b.w ) / ScratchLife, 0.0f, 1.0f );
            Vector3       side = Vector3CrossProduct( Vector3Normalize( pb - pa ), { 0.0f, 1.0f, 0.0f } ) * 0.008f;
            rlColor4ub( 236, 244, 255, static_cast<unsigned char>( 120.0f * fade ) );
            rlVertex3f( pa.x - side.x, pa.y, pa.z - side.z );
            rlVertex3f( pa.x + side.x, pa.y, pa.z + side.z );
            rlVertex3f( pb.x + side.x, pb.y, pb.z + side.z );
            rlVertex3f( pb.x - side.x, pb.y, pb.z - side.z );
        }
    rlEnd();
    // The clouds of powder, the dust and the frost: soft, lit, against the sun glowing.
    beginPuffs();
    for ( const BitS &b : m_bits )
    {
        if ( ( b.m_kind != POWDER && b.m_kind != DUST ) || !seen( b.m_pos, 160.0f ) ) continue;
        const float u = b.m_age / b.m_life;
        const float grow = b.m_kind == POWDER ? 1.0f + 1.8f * u : 1.0f + 2.5f * u;
        const float a = ( b.m_kind == POWDER ? 140.0f : 70.0f ) * smooth01( u / 0.06f ) * std::pow( 1.0f - u, 1.4f );
        const Color col = { static_cast<unsigned char>( c.x * 255.0f ), static_cast<unsigned char>( c.y * 255.0f ),
                            static_cast<unsigned char>( c.z * 255.0f ), static_cast<unsigned char>( clampf( a, 0.0f, 255.0f ) ) };
        drawPuff( camera, b.m_pos, b.m_size * grow, col, sun );
    }
    endPuffs();
    if ( m_quality < 1 ) return;
    // The grains and the chips: small soft points of light, the grains glinting as they turn in the light.
    BeginBlendMode( BLEND_ADDITIVE );
    beginPuffs();
    for ( const BitS &b : m_bits )
    {
        if ( ( b.m_kind != CRYSTAL && b.m_kind != CHIP ) || !seen( b.m_pos, 70.0f ) ) continue;
        const float u = b.m_age / b.m_life;
        const float twinkle = b.m_kind == CRYSTAL ? std::pow( 0.5f + 0.5f * std::sin( m_time * 26.0f + static_cast<float>( b.m_seed ) ), 3.0f ) : 0.6f;
        const float k = ( 0.30f + 0.70f * twinkle ) * ( 1.0f - u );
        const Color col = { static_cast<unsigned char>( clampf( c.x * 255.0f, 0.0f, 255.0f ) ), static_cast<unsigned char>( clampf( c.y * 255.0f, 0.0f, 255.0f ) ),
                            static_cast<unsigned char>( clampf( c.z * 255.0f, 0.0f, 255.0f ) ), static_cast<unsigned char>( clampf( k * 255.0f, 0.0f, 255.0f ) ) };
        drawPuff( camera, b.m_pos, b.m_size * 2.5f, col, sun );
    }
    endPuffs();
    EndBlendMode();
}

}   // namespace coldgold
