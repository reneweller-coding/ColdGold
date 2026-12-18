/**
 * @file Fireworks.cpp
 * @brief The fireworks of the night ceremonies.
 * @author Rene Weller
 */
#include "Fireworks.h"

#include "MathUtil.h"

#include <raymath.h>

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @param[in] c  a colour @param[in] k  a factor @return the colour with its alpha scaled */
Color withAlpha( Color c, float k )
{
    c.a = static_cast<unsigned char>( clampf( k, 0.0f, 1.0f ) * 255.0f );
    return c;
}

/** @return the colour lifted towards white */
Color paler( Color c, float k )
{
    auto up = [k]( unsigned char v ) { return static_cast<unsigned char>( v + ( 255 - v ) * k ); };
    return { up( c.r ), up( c.g ), up( c.b ), c.a };
}

}   // namespace

void Fireworks::setQuality( int quality )
{
    m_cap = quality >= 2 ? 2400 : quality == 1 ? 1200 : 450;
    m_density = quality >= 2 ? 1.0f : quality == 1 ? 0.6f : 0.35f;
}

void Fireworks::clear()
{
    m_stars.clear();
    m_shells.clear();
    m_shellOf.clear();
    m_flash = 0.0f;
    m_heard = 0.0f;
    m_next = 0.0f;
    m_salvo = 0.0f;
}

void Fireworks::add( const StarS &s, int shell )
{
    if ( static_cast<int>( m_stars.size() ) >= m_cap && s.m_kind != 0 ) return;
    m_stars.push_back( s );
    m_shellOf.push_back( shell );
}

void Fireworks::launch( Vector3 from, Vector3 target, ShellE kind, Color a, Color b, float size )
{
    // A rocket reaches the burst point in about a second and a bit: a ballistic arc with the gravity it will meet.
    const float   flight = 0.95f + 0.04f * ( target.y - from.y );
    const Vector3 d = target - from;
    const Vector3 v = { d.x / flight, d.y / flight + 0.5f * 6.0f * flight, d.z / flight };
    m_shells.push_back( { kind, a, b, size } );
    add( { from, v, flight, flight, 0.0f, 1.0f, paler( b, 0.5f ), 0, m_rng.range( 0.0f, 6.0f ) },
         static_cast<int>( m_shells.size() ) - 1 );
}

void Fireworks::burst( const ShellS &s, Vector3 at )
{
    const float r = s.m_size;
    const float dn = m_density;
    auto        ball = [&]( int n, float speedLo, float speedHi, Color c, Color c2, float inner, int kind, float lifeLo, float lifeHi,
                     float drag, float size )
    {
        const int count = std::max( 6, static_cast<int>( static_cast<float>( n ) * dn ) );
        for ( int i = 0; i < count; ++i )
        {
            // Even over a ball (a golden-angle spiral), a few of the stars in the second colour.
            const float y = 1.0f - 2.0f * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( count );
            const float q = std::sqrt( 1.0f - y * y ), a = 2.4f * static_cast<float>( i );
            const float speed = m_rng.range( speedLo, speedHi ) * r;
            const float life = m_rng.range( lifeLo, lifeHi );
            const bool  second = inner > 0.0f && i % 3 == 0;
            add( { at, Vector3{ std::cos( a ) * q, y, std::sin( a ) * q } * ( speed * ( second ? inner : 1.0f ) ), life, life, drag, size,
                   second ? c2 : ( i % 7 == 0 ? paler( c, 0.7f ) : c ), kind, m_rng.range( 0.0f, 6.0f ) } );
        }
    };
    switch ( s.m_kind )
    {
    case ShellE::PEONY: ball( 72, 6.0f, 8.5f, s.m_a, s.m_b, 0.0f, 1, 1.5f, 2.2f, 1.5f, 1.0f ); break;
    case ShellE::DOUBLE: ball( 84, 5.4f, 8.2f, s.m_a, s.m_b, 0.55f, 1, 1.5f, 2.2f, 1.5f, 1.0f ); break;
    case ShellE::WILLOW: ball( 60, 3.4f, 6.4f, { 255, 196, 90, 255 }, s.m_b, 0.0f, 2, 2.6f, 3.6f, 1.9f, 1.0f ); break;
    case ShellE::CRACKLE: ball( 70, 4.0f, 7.0f, { 255, 244, 220, 255 }, s.m_a, 0.0f, 3, 1.8f, 2.6f, 1.6f, 0.75f ); break;
    case ShellE::PALM:
    {
        // Eight thick arms: a few stars each, thrown out along a plane and drooping.
        const int arms = 8, per = std::max( 3, static_cast<int>( 7.0f * dn ) );
        for ( int k = 0; k < arms; ++k )
        {
            const float a = 2.0f * Pi * static_cast<float>( k ) / static_cast<float>( arms ) + m_rng.range( -0.1f, 0.1f );
            const float up = m_rng.range( 0.15f, 0.7f );
            for ( int j = 0; j < per; ++j )
            {
                const float speed = ( 6.0f + 0.9f * static_cast<float>( j ) ) * r, life = m_rng.range( 1.8f, 2.4f );
                add( { at, Vector3{ std::cos( a ), up, std::sin( a ) } * speed, life, life, 1.2f, 1.1f,
                       j % 2 ? s.m_a : paler( s.m_a, 0.4f ), 2, m_rng.range( 0.0f, 6.0f ) } );
            }
        }
        break;
    }
    case ShellE::RING:
    {
        // A circle of stars in a plane tilted at random (a ring seen at an angle is an ellipse), a few in the middle.
        const int   count = std::max( 10, static_cast<int>( 44.0f * dn ) );
        const float tilt = m_rng.range( 0.2f, 1.3f ), turn = m_rng.range( 0.0f, 2.0f * Pi );
        for ( int i = 0; i < count; ++i )
        {
            const float   a = 2.0f * Pi * static_cast<float>( i ) / static_cast<float>( count );
            const Vector3 u = { std::cos( a ), std::sin( a ) * std::sin( tilt ), std::sin( a ) * std::cos( tilt ) };
            const Vector3 w = { u.x * std::cos( turn ) - u.z * std::sin( turn ), u.y, u.x * std::sin( turn ) + u.z * std::cos( turn ) };
            const float   life = m_rng.range( 1.6f, 2.0f );
            add( { at, w * ( 7.0f * r ), life, life, 1.5f, 1.05f, s.m_a, 1, 0.0f } );
        }
        ball( 18, 1.0f, 3.0f, s.m_b, s.m_b, 0.0f, 1, 1.2f, 1.7f, 1.8f, 0.8f );
        break;
    }
    }
    // The flash lights the sky; a bigger or paler burst more.
    m_flash = std::min( 1.0f, m_flash + 0.35f );
    m_flashTint = { static_cast<float>( s.m_a.r ) / 255.0f, static_cast<float>( s.m_a.g ) / 255.0f, static_cast<float>( s.m_a.b ) / 255.0f };
    m_heard = std::max( m_heard, std::min( 1.0f, 0.5f * r + 0.3f ) );
}

void Fireworks::run( const ShowS &show, float dt, bool active, float finale )
{
    if ( !active ) return;
    auto pick = [&]( int k ) { return show.m_palette[( k + m_round ) % std::max( 1, show.m_colors )]; };
    auto shell = [&]( float spreadX, float spreadZ, float lowK, float highK, bool fan, float fanT )
    {
        const float   x = fan ? lerpf( -show.m_halfX, show.m_halfX, fanT ) : m_rng.range( -spreadX, spreadX );
        const float   z = m_rng.range( -spreadZ, spreadZ );
        const float   y = fan ? lerpf( show.m_low, show.m_high, std::sin( fanT * Pi ) ) : m_rng.range( lerpf( show.m_low, show.m_high, lowK ), lerpf( show.m_low, show.m_high, highK ) );
        const Vector3 burstAt = show.m_centre + Vector3{ x, y, z };
        const Vector3 from = show.m_centre + Vector3{ x * 0.7f + m_rng.range( -2.0f, 2.0f ), 0.5f, z + m_rng.range( -2.0f, 2.0f ) };
        // The kinds in a rhythm: mostly peonies and doubles, now and then a ring, a willow, a crackle, a palm.
        static const ShellE order[] = { ShellE::PEONY, ShellE::DOUBLE, ShellE::RING, ShellE::PEONY, ShellE::WILLOW, ShellE::DOUBLE,
                                        ShellE::CRACKLE, ShellE::PALM, ShellE::PEONY, ShellE::RING };
        const ShellE kind = order[( m_round * 7 + m_rng.below( 3 ) ) % 10];
        const Color  a = pick( 0 ), b = pick( 2 + m_rng.below( 3 ) );
        ++m_round;
        launch( from, burstAt, kind, a, kind == ShellE::WILLOW ? Color{ 255, 220, 140, 255 } : b,
                show.m_size * m_rng.range( 0.85f, 1.2f ) * ( fan ? 1.15f : 1.0f ) );
    };
    m_next -= dt;
    if ( m_next <= 0.0f && finale < 0.2f )
    {
        // Sometimes two or three at once: a pair either side, a trio in a row.
        const int together = m_rng.uniform() < 0.28f ? 2 + m_rng.below( 2 ) : 1;
        for ( int i = 0; i < together; ++i ) shell( show.m_halfX, show.m_halfZ, 0.0f, 1.0f, false, 0.0f );
        m_next = m_rng.range( 0.6f, 1.2f ) / std::max( 0.2f, show.m_rate ) * ( together > 1 ? 1.6f : 1.0f );
    }
    if ( finale > 0.0f )
    {
        // The finale: a salvo, a shell every few tenths of a second from one end of the sky to the other and back,
        // larger and higher as it climbs; the ordinary show is out of it.
        m_salvo -= dt;
        if ( m_salvo <= 0.0f )
        {
            static int sweep = 0;
            ++sweep;
            const float t = std::fmod( static_cast<float>( sweep ) * 0.137f, 1.0f );
            shell( show.m_halfX, show.m_halfZ, 0.35f, 1.0f, true, ( sweep % 2 ) ? t : 1.0f - t );
            if ( finale > 0.6f ) shell( show.m_halfX, show.m_halfZ, 0.5f, 1.0f, false, 0.0f );
            m_salvo = lerpf( 0.34f, 0.14f, finale );
        }
    }
}

void Fireworks::update( float dt )
{
    m_flash = std::max( 0.0f, m_flash - dt * 3.5f );
    std::vector<size_t> bursts;
    std::vector<StarS>  born;   // (added after the loop: adding in it would move the vector under the reference)
    const size_t        n = m_stars.size();
    for ( size_t i = 0; i < n; ++i )
    {
        StarS &p = m_stars[i];
        p.m_life -= dt;
        p.m_pos = p.m_pos + p.m_vel * dt;
        if ( p.m_kind == 0 )
        {
            // The rocket: gravity, and a trail of sparks left behind.
            p.m_vel.y -= 6.0f * dt;
            if ( m_rng.uniform() < 0.9f )
            {
                const float life = m_rng.range( 0.35f, 0.6f );
                born.push_back( { p.m_pos, { m_rng.range( -0.4f, 0.4f ), m_rng.range( -1.2f, 0.0f ), m_rng.range( -0.4f, 0.4f ) }, life, life, 1.0f,
                                  0.55f, { 255, 200, 120, 255 }, 4, 0.0f } );
            }
            if ( p.m_life <= 0.0f ) bursts.push_back( i );
        }
        else
        {
            p.m_vel = p.m_vel * std::max( 0.0f, 1.0f - p.m_drag * dt );
            p.m_vel.y -= ( p.m_kind == 2 ? 3.2f : 4.5f ) * dt;
            // A willow's star sheds glitter as it falls.
            if ( p.m_kind == 2 && p.m_life > 0.4f && m_rng.uniform() < 0.35f )
            {
                const float life = m_rng.range( 0.5f, 0.9f );
                born.push_back( { p.m_pos, { m_rng.range( -0.3f, 0.3f ), m_rng.range( -0.8f, 0.0f ), m_rng.range( -0.3f, 0.3f ) }, life, life, 1.5f,
                                  0.35f, paler( p.m_color, 0.2f ), 4, 0.0f } );
            }
        }
    }
    for ( const StarS &b : born ) add( b );
    // Burst the rockets that arrived (their shells' data kept in m_shells; the stars of the burst are added after the loop).
    for ( size_t i : bursts )
    {
        const int shell = m_shellOf[i];
        if ( shell >= 0 && shell < static_cast<int>( m_shells.size() ) ) burst( m_shells[static_cast<size_t>( shell )], m_stars[i].m_pos );
    }
    // Drop the dead (the shell index list moves with the stars).
    size_t keep = 0;
    for ( size_t i = 0; i < m_stars.size(); ++i )
        if ( m_stars[i].m_life > 0.0f )
        {
            if ( keep != i )
            {
                m_stars[keep] = m_stars[i];
                m_shellOf[keep] = m_shellOf[i];
            }
            ++keep;
        }
    m_stars.resize( keep );
    m_shellOf.resize( keep );
    // A shell's slot is free when no rocket carries it any more: forget them all when none is in flight.
    bool anyRocket = false;
    for ( const StarS &p : m_stars )
        if ( p.m_kind == 0 )
        {
            anyRocket = true;
            break;
        }
    if ( !anyRocket )
    {
        m_shells.clear();
        std::fill( m_shellOf.begin(), m_shellOf.end(), -1 );
    }
}

void Fireworks::draw( const Camera3D &camera, const Texture2D &glint, float scale ) const
{
    rlDrawRenderBatchActive();
    BeginBlendMode( BLEND_ADDITIVE );
    rlDisableDepthMask();
    for ( const StarS &p : m_stars )
    {
        const float age = clampf( p.m_life / p.m_span, 0.0f, 1.0f );
        // Far away a glint would shrink to nothing: it grows with the distance (up to two and a half times).
        const float reach = clampf( Vector3Distance( p.m_pos, camera.position ) / 38.0f, 1.0f, 2.5f );
        float       fade = age * age, size = p.m_size * ( 0.6f + 1.2f * age ) * reach;
        if ( p.m_kind == 0 )
        {
            // The rocket: a bright head and a tail of three glints back along its flight.
            DrawBillboard( camera, glint, p.m_pos, 1.3f * scale * reach, withAlpha( p.m_color, 1.0f ) );
            for ( int t = 1; t < 4; ++t )
                DrawBillboard( camera, glint, p.m_pos - p.m_vel * ( 0.035f * static_cast<float>( t ) ), ( 0.9f - 0.2f * static_cast<float>( t ) ) * scale * reach,
                               withAlpha( p.m_color, 0.7f - 0.2f * static_cast<float>( t ) ) );
            continue;
        }
        if ( p.m_kind == 3 )
            fade *= 0.45f + 0.55f * std::fabs( std::sin( p.m_life * 31.0f + p.m_phase ) );   // twinkling
        else if ( p.m_kind == 4 )
            size = p.m_size * ( 0.5f + 0.5f * age );
        else if ( p.m_kind == 2 )
            fade = std::pow( age, 1.3f );   // the willow's stars hang on long
        DrawBillboard( camera, glint, p.m_pos, size * scale * 1.3f, withAlpha( p.m_color, fade ) );
        // The star's short tail behind it (the burst's speed, drawn as a second, fainter glint).
        if ( p.m_kind == 1 || p.m_kind == 2 )
            DrawBillboard( camera, glint, p.m_pos - p.m_vel * 0.045f, size * scale * 0.9f, withAlpha( p.m_color, fade * 0.55f ) );
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
}

Color Fireworks::flash() const
{
    const float k = m_flash * m_flash;
    return { static_cast<unsigned char>( 255.0f * m_flashTint.x ), static_cast<unsigned char>( 255.0f * m_flashTint.y ),
             static_cast<unsigned char>( 255.0f * m_flashTint.z ), static_cast<unsigned char>( 22.0f * k ) };
}

bool Fireworks::burstHeard( float *strength )
{
    if ( m_heard <= 0.0f ) return false;
    if ( strength ) *strength = m_heard;
    m_heard = 0.0f;
    return true;
}

}   // namespace coldgold
