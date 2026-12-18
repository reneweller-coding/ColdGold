/**
 * @file Fans.cpp
 * @brief The crowd: looks, moods, clips, the Mexican wave, the three levels and their instances.
 * @author Rene Weller
 */
#include "Fans.h"

#include "Nations.h"
#include "Rng.h"

#include <rlgl.h>

#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <unordered_map>

namespace coldgold
{

namespace
{

/** @brief Winter jackets: bright colours, a few dark and white ones. */
const Color Jackets[] = { { 206, 36, 40, 255 },  { 28, 86, 196, 255 },  { 244, 196, 36, 255 },  { 30, 146, 88, 255 },
                          { 236, 116, 28, 255 }, { 132, 48, 156, 255 }, { 236, 236, 240, 255 }, { 36, 38, 46, 255 },
                          { 20, 40, 92, 255 },   { 24, 150, 160, 255 }, { 226, 70, 130, 255 },  { 150, 30, 40, 255 },
                          { 96, 160, 220, 255 }, { 120, 130, 60, 255 } };
/** @brief Trousers: mostly dark, now and then ski trousers in a colour. */
const Color Trousers[] = { { 30, 30, 36, 255 }, { 36, 46, 78, 255 },  { 62, 52, 44, 255 }, { 70, 72, 80, 255 },
                           { 24, 24, 28, 255 }, { 120, 30, 36, 255 }, { 40, 70, 140, 255 } };
/** @brief Knitted hats, scarves and gloves. */
const Color Knits[] = { { 214, 40, 44, 255 },  { 250, 250, 250, 255 }, { 30, 80, 180, 255 }, { 246, 200, 40, 255 },
                        { 40, 150, 90, 255 },  { 236, 120, 30, 255 },  { 34, 34, 40, 255 },  { 230, 90, 150, 255 },
                        { 150, 60, 170, 255 }, { 130, 200, 230, 255 } };
/** @brief Tints of the painted skin, from pale to dark. */
const Color Skins[] = { { 255, 255, 255, 255 },
                        { 255, 244, 236, 255 },
                        { 232, 208, 188, 255 },
                        { 186, 150, 124, 255 },
                        { 132, 100, 80, 255 } };

int g_level = 2;   ///< the level set last
int g_near = 80;   ///< full bodies at most
int g_mid = 900;   ///< simplified bodies at most
/** @brief A view the crowd was drawn in (split screen: two a frame). */
struct ViewS
{
    Matrix  m_viewProj{};            ///< its view and projection (what lies outside is not drawn)
    Vector3 m_eye{};                 ///< where it looks from
    float   m_pxPerMetre = 966.0f;   ///< its pixels per metre at a metre's distance
    bool    m_tv = false;            ///< the TV picture (a small picture: it draws what the frame draws, and shows
                                     ///< the rest as pictures, it never asks for more bodies)
};
ViewS g_views[4];         ///< the last frame's views
int   g_viewCount = 0;    ///< ... how many
ViewS g_drawn[4];         ///< this frame's, as they are drawn
int   g_drawnCount = 0;   ///< ... how many

// The levels by the height on the screen of a standing spectator (1.75 m): a full body above NearPx, a simplified
// one down to FarPx, a picture below (they are painted at about 21 pixels a body). Each threshold has a margin either
// side, so one standing near it does not change back and forth; a change takes Change seconds, the two levels drawn
// through complementary halves of a screen door meanwhile.
constexpr float NearPx = 160.0f;      ///< full body from this height (pixels)
constexpr float NearMargin = 12.0f;   ///< ... the margin either side
constexpr float LowPx = 110.0f;        ///< simplified bodies smaller than this take the lowest mesh (a triangle per pixel)
constexpr float MediumPx = 320.0f;    ///< full bodies smaller than this take the medium mesh (a third of the triangles)
constexpr float FarPx = 26.0f;        ///< simplified body down to this height
constexpr float FarMargin = 3.0f;     ///< ... the margin either side
constexpr float Change = 0.35f;       ///< a change of level (s)
constexpr float MinPx = 1.2f;         ///< smaller than this, nobody is drawn
constexpr float Blend = 0.4f;         ///< a clip's crossfade (s)
constexpr float WaveLength = 1.6f;    ///< a spectator's part of the wave (s)

/**
 * @param[in] c  a colour
 * @return it as 0xRRGGBB in a float (exact: below 2^24)
 */
float pack( Color c )
{
    return static_cast<float>( ( c.r << 16 ) | ( c.g << 8 ) | c.b );
}

/**
 * @param[in] a  a colour
 * @param[in] b  another
 * @return they look alike
 */
bool alike( Color a, Color b )
{
    return std::abs( a.r - b.r ) + std::abs( a.g - b.g ) + std::abs( a.b - b.b ) < 90;
}

/**
 * @brief Dresses a spectator.
 * @param[in,out] rng    randomness
 * @param[in]     front  a fan in front (more flags, more of the nation's colours)
 * @return the looks
 */
CrowdLookS dressUp( Rng &rng, bool front )
{
    CrowdLookS l;
    l.m_body = rng.uniform() < 0.42f ? 1 : 0;
    // The home crowd: Germany (the players' nation) the most, every other nation of the fields now and then.
    l.m_nation = rng.uniform() < 0.3f ? 0 : rng.below( fanNationCount() );
    const NationS &n = nationAt( l.m_nation );
    const bool     patriot = rng.uniform() < ( front ? 0.5f : 0.3f );
    l.m_jacket = Jackets[rng.below( 14 )];
    do l.m_stripe = Jackets[rng.below( 14 )];
    while ( alike( l.m_stripe, l.m_jacket ) );
    l.m_trousers = Trousers[rng.below( 7 )];
    l.m_hat = Knits[rng.below( 10 )];
    if ( patriot )
    {
        // In the nation's colours: hat, scarf and stripes, now and then the team's jacket.
        const int k = rng.below( 3 );
        l.m_hat = n.m_colors[k];
        l.m_stripe = n.m_colors[( k + 1 + rng.below( 2 ) ) % 3];
        if ( alike( l.m_stripe, l.m_hat ) ) l.m_stripe = n.m_colors[( k + 1 ) % 3];
        if ( rng.uniform() < 0.4f ) l.m_jacket = n.m_suit[0];
        if ( alike( l.m_stripe, l.m_jacket ) ) l.m_stripe = alike( n.m_suit[1], l.m_jacket ) ? l.m_hat : n.m_suit[1];
    }
    const float cut = rng.uniform();
    l.m_style = cut < 0.28f ? 0 : cut < 0.48f ? 1 : cut < 0.62f ? 2 : cut < 0.74f ? 3 : cut < 0.86f ? 4 : 5;
    l.m_hatOn = rng.uniform() < 0.88f;
    l.m_bobble = rng.uniform() < 0.7f;
    l.m_scarf = rng.uniform() < ( patriot ? 0.65f : 0.35f );
    l.m_paint = patriot && rng.uniform() < 0.35f;
    const float item = rng.uniform();
    const float flag = front ? 0.16f : patriot ? 0.10f : 0.04f, banner = front ? 0.05f : 0.03f;
    const float held = patriot ? 0.12f : 0.04f, phone = 0.11f;
    l.m_item = item < flag                           ? CrowdItemE::FLAG
               : item < flag + banner                ? CrowdItemE::BANNER
               : item < flag + banner + held         ? CrowdItemE::SCARF
               : item < flag + banner + held + phone ? CrowdItemE::PHONE
                                                     : CrowdItemE::NONE;
    const float skin = rng.uniform();
    l.m_skin = Skins[skin < 0.3f ? 0 : skin < 0.65f ? 1 : skin < 0.85f ? 2 : skin < 0.94f ? 3 : 4];
    l.m_scale = rng.range( 0.94f, 1.06f );
    l.m_girth = rng.uniform() < 0.25f ? rng.range( 1.4f, 1.9f ) : rng.range( 0.5f, 1.3f );
    return l;
}

/**
 * @param[in] l  the looks
 * @return the style's bits as the shaders read them (Crowd.h): hat 0-1, scarf 2, item 3-5, cut 6-8, face paint 9,
 *         nation 10-13, female 14
 */
int styleBits( const CrowdLookS &l )
{
    const int hat = !l.m_hatOn ? 0 : l.m_bobble ? 1 : 2;
    return hat | ( l.m_scarf ? 4 : 0 ) | ( static_cast<int>( l.m_item ) << 3 ) | ( l.m_style << 6 ) |
           ( l.m_paint ? 512 : 0 ) | ( ( l.m_nation & 15 ) << 10 ) | ( l.m_body == 1 ? 16384 : 0 );
}

/**
 * @param[in] item  what the hands hold
 * @return the clip of the Mexican wave
 */
CrowdClipE waveClip( CrowdItemE item )
{
    switch ( item )
    {
    case CrowdItemE::FLAG: return CrowdClipE::FLAG_WAVE;
    case CrowdItemE::BANNER:
    case CrowdItemE::SCARF: return CrowdClipE::RAISE2;
    default: return CrowdClipE::WAVE;
    }
}

}   // namespace

int crowdLevel()
{
    return g_level;
}

void setCrowdLevel( int level )
{
    g_level = level;
    g_near = level >= 2 ? 80 : level == 1 ? 40 : 24;
    g_mid = level >= 2 ? 900 : level == 1 ? 400 : 250;
}

Fans::~Fans()
{
    unload();
}

void Fans::unload()
{
    if ( m_vbo ) rlUnloadVertexBuffer( m_vbo );
    if ( m_seenVbo ) rlUnloadVertexBuffer( m_seenVbo );
    m_vbo = 0;
    m_vboSize = 0;
    m_seenVbo = 0;
    m_seenSize = 0;
    m_fans.clear();
    m_stands.clear();
    m_instances.clear();
    std::fill( std::begin( m_count ), std::end( m_count ), 0 );
}

void Fans::build( const std::vector<Vector3> &spots, unsigned seed, const std::vector<Vector3> &faceTo,
                  const std::vector<SpectatorS> &stands )
{
    unload();
    m_seed = seed * 977u + 5u;
    Rng  rng( m_seed );
    auto place = [&]( Vector3 pos, float yaw, Rng &r, bool front )
    {
        FanS f;
        f.m_pos = pos;
        f.m_yaw = yaw;
        f.m_front = front;
        f.m_look = dressUp( r, front );
        f.m_lookA[0] = pack( f.m_look.m_jacket );
        f.m_lookA[1] = pack( f.m_look.m_stripe );
        f.m_lookA[2] = pack( f.m_look.m_trousers );
        f.m_lookA[3] = pack( f.m_look.m_hat );
        f.m_lookB[0] = pack( f.m_look.m_skin );
        f.m_lookB[1] = static_cast<float>( styleBits( f.m_look ) );
        f.m_phase = r.range( 0.0f, 30.0f );
        f.m_zeal = front ? r.range( 0.75f, 1.0f ) : r.range( 0.5f, 1.0f );
        f.m_threshold = front ? r.range( 0.18f, 0.42f ) : r.range( 0.28f, 0.62f );
        switch ( f.m_look.m_item )
        {
        case CrowdItemE::FLAG:
            f.m_calm = CrowdClipE::FLAG_HOLD;
            f.m_lively = CrowdClipE::FLAG_WAVE;
            break;
        case CrowdItemE::BANNER:
        case CrowdItemE::SCARF:
            f.m_calm = CrowdClipE::HOLD2;
            f.m_lively = CrowdClipE::RAISE2;
            break;
        case CrowdItemE::PHONE:
            f.m_calm = r.uniform() < 0.5f ? CrowdClipE::CALL : CrowdClipE::IDLE;
            f.m_lively = CrowdClipE::FILM;
            break;
        default:
        {
            const float c = r.uniform(), l = r.uniform();
            f.m_calm = c < 0.4f ? CrowdClipE::IDLE : c < 0.75f ? CrowdClipE::CHAT : CrowdClipE::FOLD;
            f.m_lively = l < 0.45f ? CrowdClipE::CHEER : l < 0.85f ? CrowdClipE::CLAP : CrowdClipE::JUMP;
        }
        }
        f.m_clip = f.m_prev = f.m_calm;
        m_fans.push_back( f );
    };
    for ( size_t i = 0; i < spots.size(); ++i )
    {
        const Vector3 &s = spots[i];
        // They face the hill, turned a little up it, to where the jumpers come from - or what they were told to.
        const float toward = s.z > 0.0f ? -1.0f : 1.0f;
        float       yaw = std::atan2( -0.45f + rng.range( -0.2f, 0.2f ), toward * 0.9f );
        if ( i < faceTo.size() ) yaw = std::atan2( faceTo[i].x - s.x, faceTo[i].z - s.z ) + rng.range( -0.25f, 0.25f );
        place( s, yaw, rng, true );
    }
    for ( const SpectatorS &s : stands )
    {
        Rng own( s.m_seed * 2654435761u + 17u );
        place( s.m_feet, s.m_yaw, own, false );
    }
    findStands();
    TraceLog( LOG_INFO, "COLDGOLD: a crowd of %d (%d in front), %d stands for the wave",
              static_cast<int>( m_fans.size() ), static_cast<int>( spots.size() ),
              static_cast<int>( m_stands.size() ) );
}

void Fans::findStands()
{
    // Spectators closer than a step and a half belong to one block (a grid of cells finds the neighbours).
    const float      link = 1.7f;
    const size_t     n = m_fans.size();
    std::vector<int> parent( n );
    std::iota( parent.begin(), parent.end(), 0 );
    auto root = [&]( int i )
    {
        while ( parent[i] != i ) i = parent[i] = parent[parent[i]];
        return i;
    };
    auto cellOf = [&]( Vector3 p )
    {
        const int64_t cx = static_cast<int64_t>( std::floor( p.x / link ) ),
                      cz = static_cast<int64_t>( std::floor( p.z / link ) );
        return ( cx << 32 ) ^ ( cz & 0xffffffff );
    };
    std::unordered_map<int64_t, std::vector<int>> grid;
    for ( size_t i = 0; i < n; ++i ) grid[cellOf( m_fans[i].m_pos )].push_back( static_cast<int>( i ) );
    for ( size_t i = 0; i < n; ++i )
    {
        const Vector3 p = m_fans[i].m_pos;
        for ( int dx = -1; dx <= 1; ++dx )
            for ( int dz = -1; dz <= 1; ++dz )
            {
                auto it = grid.find( cellOf( { p.x + dx * link, 0.0f, p.z + dz * link } ) );
                if ( it == grid.end() ) continue;
                for ( int j : it->second )
                    if ( Vector3Distance( p, m_fans[j].m_pos ) < link )
                        parent[root( static_cast<int>( i ) )] = root( j );
            }
    }
    std::unordered_map<int, std::vector<int>> blocks;
    for ( size_t i = 0; i < n; ++i ) blocks[root( static_cast<int>( i ) )].push_back( static_cast<int>( i ) );
    Rng         rng( m_seed + 101u );
    const char *first = std::getenv( "COLDGOLD_CROWD_WAVE" );
    for ( auto &b : blocks )
    {
        if ( b.second.size() < 50 ) continue;
        StandS s;
        s.m_members = b.second;
        // Along its longest extent; round a ring of stands (an oval) by the angle.
        Vector2 c = { 0.0f, 0.0f };
        for ( int i : s.m_members ) c = c + Vector2{ m_fans[i].m_pos.x, m_fans[i].m_pos.z };
        c = c * ( 1.0f / static_cast<float>( s.m_members.size() ) );
        float sxx = 0.0f, sxz = 0.0f, szz = 0.0f, mean = 0.0f, nearest = 1e9f;
        for ( int i : s.m_members )
        {
            const Vector2 d = Vector2{ m_fans[i].m_pos.x, m_fans[i].m_pos.z } - c;
            sxx += d.x * d.x, sxz += d.x * d.y, szz += d.y * d.y;
            mean += Vector2Length( d );
            nearest = std::min( nearest, Vector2Length( d ) );
        }
        mean /= static_cast<float>( s.m_members.size() );
        const float   angle = 0.5f * std::atan2( 2.0f * sxz, sxx - szz );
        const Vector2 axis = { std::cos( angle ), std::sin( angle ) };
        const bool    ring = nearest > 0.45f * mean && mean > 8.0f;
        s.m_from = 1e9f, s.m_to = -1e9f;
        for ( int i : s.m_members )
        {
            const Vector2 d = Vector2{ m_fans[i].m_pos.x, m_fans[i].m_pos.z } - c;
            const float   a = ring ? ( std::atan2( d.y, d.x ) + Pi ) * mean : Vector2DotProduct( d, axis );
            s.m_along.push_back( a );
            s.m_from = std::min( s.m_from, a );
            s.m_to = std::max( s.m_to, a );
        }
        s.m_next = first ? static_cast<float>( std::atof( first ) ) : rng.range( 12.0f, 40.0f );
        m_stands.push_back( std::move( s ) );
    }
}

void Fans::waves()
{
    Rng rng( m_seed + static_cast<unsigned>( m_time * 10.0f ) );
    for ( StandS &s : m_stands )
    {
        if ( m_time < s.m_until || m_time < s.m_next ) continue;
        if ( m_excite > 0.45f && m_time > m_waveUntil )
        {
            s.m_next = m_time + rng.range( 4.0f, 10.0f );   // not while they cheer anyway
            continue;
        }
        // It runs from one end at a dozen metres a second; most join in, each a little early or late.
        const float speed = 12.0f, dir = rng.uniform() < 0.5f ? 1.0f : -1.0f, start = m_time + 0.3f;
        for ( size_t k = 0; k < s.m_members.size(); ++k )
        {
            FanS &f = m_fans[s.m_members[k]];
            if ( rng.uniform() > 0.88f ) continue;
            const float along = dir > 0.0f ? s.m_along[k] - s.m_from : s.m_to - s.m_along[k];
            f.m_waveAt = start + along / speed + rng.range( -0.12f, 0.12f );
        }
        s.m_until = start + ( s.m_to - s.m_from ) / speed + WaveLength + 1.0f;
        s.m_next = s.m_until + rng.range( 35.0f, 80.0f );
    }
}

void Fans::wave()
{
    // Every stand not already waving starts one at its next look (a stand mid-wave lets it run out first).
    Rng rng( m_seed + static_cast<unsigned>( m_time * 7.0f ) + 5u );
    for ( StandS &s : m_stands )
        if ( m_time >= s.m_until ) s.m_next = m_time + rng.range( 0.2f, 0.9f );
    m_waveUntil = m_time + 2.0f;
}

void Fans::react( Vector3 where, float strength )
{
    for ( FanS &f : m_fans )
    {
        const float d = Vector3Distance( f.m_pos, where );
        if ( d < 30.0f ) f.m_boost = std::max( f.m_boost, strength * ( 1.0f - d / 30.0f ) * ( 1.0f - d / 30.0f ) );
    }
}

void Fans::update( const Figure &figure, float excite, Vector3 camera, float dt )
{
    if ( m_fans.empty() ) return;
    const CrowdKit &kit = CrowdKit::get( figure );
    if ( !kit.ready() ) return;
    m_time += dt;
    m_excite = excite;
    // A quick rise of the mood (a long jump, the best time) above where it was: they jump for joy a while.
    if ( excite > m_calmMood + 0.3f ) m_roar = 3.5f;
    m_calmMood = approach( m_calmMood, excite, 0.6f, dt );
    m_roar = std::max( m_roar - dt, 0.0f );
    waves();

    // The levels' targets by the size on the screen, the full and the simplified bodies within their numbers.
    static thread_local std::vector<std::pair<float, int>> nearOnes, midOnes;
    static thread_local std::vector<float>                 target;
    static thread_local std::vector<float>                 sizePx;   // the size on the screen (pixels)
    static thread_local std::vector<unsigned char>         seen;
    nearOnes.clear();
    midOnes.clear();
    // The views drawn since the last update (both of a split screen), else the camera given.
    if ( g_drawnCount > 0 )
    {
        std::copy( g_drawn, g_drawn + g_drawnCount, g_views );
        g_viewCount = g_drawnCount;
        g_drawnCount = 0;
    }
    target.assign( m_fans.size(), 2.0f );
    seen.assign( m_fans.size(), 0 );
    sizePx.assign( m_fans.size(), 0.0f );
    for ( size_t i = 0; i < m_fans.size(); ++i )
    {
        FanS         &f = m_fans[i];
        const Vector3 mid = f.m_pos + Vector3{ 0.0f, 0.9f * f.m_look.m_scale, 0.0f };
        float         d = std::max( Vector3Distance( mid, camera ), 0.5f );
        float         px = 1.75f * f.m_look.m_scale * 966.0f / d;
        // In a view (the last frame's, widened): 1 drawn; else 2 only its shadow may fall into one. Its size on the
        // screen in the view it is largest in.
        unsigned char in = g_viewCount > 0 ? 0 : 1;
        bool          tvSees = false, framed = false;
        for ( int v = 0; v < g_viewCount; ++v )
        {
            const Matrix &m = g_views[v].m_viewProj;
            const float   x = m.m0 * mid.x + m.m4 * mid.y + m.m8 * mid.z + m.m12;
            const float   y = m.m1 * mid.x + m.m5 * mid.y + m.m9 * mid.z + m.m13;
            const float   w = m.m3 * mid.x + m.m7 * mid.y + m.m11 * mid.z + m.m15;
            auto          inside = [&]( float r )
            { return w > -r && std::fabs( x ) <= w + r * 3.0f && std::fabs( y ) <= w + r * 3.0f; };
            const unsigned char here = inside( 2.5f ) ? 1 : inside( 12.0f ) ? 2 : 0;
            if ( g_views[v].m_tv )
            {
                // The TV's narrow, zoomed view must find its spectators drawn, but it must not pull bodies in for
                // them (its picture is a few hundred pixels wide): the frame's views set the level.
                tvSees = tvSees || here == 1;
                continue;
            }
            if ( here != 0 && ( in == 0 || here < in ) ) in = here;
            if ( !framed ) px = 0.0f;
            framed = true;
            const float dv = std::max( Vector3Distance( mid, g_views[v].m_eye ), 0.5f );
            px = std::max( px, 1.75f * f.m_look.m_scale * g_views[v].m_pxPerMetre / dv );
            d = std::min( d, dv );
        }
        if ( tvSees && in != 1 )
        {
            in = 1;
            px = std::max( px, MinPx );
            px = std::min( px, FarPx * 0.5f );   // a picture
        }
        if ( px < MinPx ) continue;
        seen[i] = in;
        sizePx[i] = px;
        if ( in == 0 ) continue;
        int level = f.m_level;
        if ( px >= NearPx + NearMargin )
            level = 0;
        else if ( px >= FarPx + FarMargin )
            level = level == 0 && px >= NearPx - NearMargin ? 0 : 1;
        else if ( px >= FarPx - FarMargin )
            level = level == 2 ? 2 : 1;
        else
            level = 2;
        f.m_level = level;
        const float t = static_cast<float>( level );
        target[i] = t;
        if ( t < 1.0f ) nearOnes.push_back( { d, static_cast<int>( i ) } );
        if ( t < 2.0f ) midOnes.push_back( { d, static_cast<int>( i ) } );
    }
    if ( static_cast<int>( nearOnes.size() ) > g_near )
    {
        std::nth_element( nearOnes.begin(), nearOnes.begin() + g_near, nearOnes.end() );
        for ( size_t k = g_near; k < nearOnes.size(); ++k ) target[nearOnes[k].second] = 1.0f;
    }
    if ( static_cast<int>( midOnes.size() ) > g_mid )
    {
        std::nth_element( midOnes.begin(), midOnes.begin() + g_mid, midOnes.end() );
        for ( size_t k = g_mid; k < midOnes.size(); ++k ) target[midOnes[k].second] = 2.0f;
    }

    // Moods, clips, levels; the instances by segment.
    static thread_local std::vector<CrowdInstanceS> seg[SEGMENTS];
    for ( auto &s : seg ) s.clear();
    for ( size_t i = 0; i < m_fans.size(); ++i )
    {
        FanS &f = m_fans[i];
        f.m_boost = std::max( f.m_boost - dt * 0.25f, 0.0f );
        const float mood = clampf( m_excite * f.m_zeal + f.m_boost, 0.0f, 1.0f );
        f.m_cheering = mood > f.m_threshold + ( f.m_cheering ? -0.06f : 0.06f );
        CrowdClipE want = f.m_cheering ? f.m_lively : f.m_calm;
        if ( f.m_cheering && m_roar > 0.0f && f.m_zeal > 0.72f && f.m_look.m_item == CrowdItemE::NONE )
            want = CrowdClipE::JUMP;
        if ( f.m_waveAt >= 0.0f )
        {
            const float tw = m_time - f.m_waveAt;
            if ( tw >= WaveLength )
                f.m_waveAt = -1.0f;
            else if ( tw >= -0.1f )
                want = waveClip( f.m_look.m_item );
        }
        auto clipTime = [&]( CrowdClipE c )
        { return c == CrowdClipE::WAVE ? m_time - f.m_waveAt : m_time + f.m_phase; };
        if ( want != f.m_clip )
        {
            f.m_prevTime = f.m_clip == CrowdClipE::WAVE ? WaveLength : m_time + f.m_phase;
            f.m_prev = f.m_clip;
            f.m_clip = want;
            f.m_fade = 0.0f;
        }
        f.m_fade = std::min( f.m_fade + dt / Blend, 1.0f );
        // The level follows its target quickly, so a change of number or a cut blends too.
        if ( seen[i] == 0 )
        {
            f.m_lod = 2.0f;
            continue;
        }
        static const char *forced = std::getenv( "COLDGOLD_CROWD_LOD" );   // for comparing the levels
        if ( forced ) target[i] = static_cast<float>( std::atof( forced ) );
        f.m_lod += clampf( target[i] - f.m_lod, -dt / Change, dt / Change );
        if ( std::fabs( target[i] - f.m_lod ) > 1.5f ) f.m_lod = target[i];   // just come into view: no blend

        // Bodies need the bones' rows, pictures the clip's frame (a far one only the frame: the thousands of a
        // night slalom are mostly pictures).
        const int      body = f.m_look.m_body, sex = body == 1 ? 1 : 0;
        const float    l = f.m_lod;
        const bool     bodies = l < 2.0f || ( seen[i] == 2 && l < 1.5f );
        const bool     pictures = l > 1.0f;
        const float    prevT = f.m_prev == CrowdClipE::WAVE ? f.m_prevTime : m_time + f.m_phase;
        const float    share = f.m_fade < 1.0f ? 1.0f - smooth01( f.m_fade ) : 0.0f;
        CrowdInstanceS one = { { f.m_pos.x, f.m_pos.y, f.m_pos.z, f.m_yaw },
                               { 0.0f, 0.0f, 0.0f, f.m_look.m_scale },
                               { f.m_lookA[0], f.m_lookA[1], f.m_lookA[2], f.m_lookA[3] },
                               { f.m_lookB[0], f.m_lookB[1], f.m_look.m_girth, 0.0f } };
        CrowdInstanceS picture = one;
        if ( bodies )
        {
            one.m_anim[0] = kit.row( body, f.m_clip, clipTime( f.m_clip ) );
            one.m_anim[1] = share > 0.0f ? kit.row( body, f.m_prev, prevT ) : one.m_anim[0];
            one.m_anim[2] = share;
        }
        if ( pictures )
        {
            const CrowdClipE shown = share > 0.5f ? f.m_prev : f.m_clip;
            picture.m_anim[0] =
                kit.frame( body, shown, f.m_look.m_item, shown == f.m_prev ? prevT : clipTime( f.m_clip ) );
        }
        // Its shadow, once: a body while it is mostly one, else its picture.
        if ( l < 1.5f )
            seg[SHADOW_M + sex].push_back( one );
        else
            seg[SHADOW_FAR].push_back( picture );
        if ( seen[i] != 1 ) continue;
        // Its levels: between two, both, each through its half of the screen door (Crowd.h).
        if ( l < 1.0f )
        {
            one.m_lookB[3] = l;
            seg[( sizePx[i] < MediumPx ? MEDIUM_M : NEAR_M ) + sex].push_back( one );
            if ( l > 0.0f )
            {
                one.m_lookB[3] = -l;
                seg[MID_M + sex].push_back( one );
            }
        }
        else if ( l < 2.0f )
        {
            one.m_lookB[3] = l - 1.0f;
            seg[( sizePx[i] < LowPx ? LOW_M : MID_M ) + sex].push_back( one );
            if ( l > 1.0f )
            {
                picture.m_lookB[3] = -( l - 1.0f );
                seg[FAR].push_back( picture );
            }
        }
        else
            seg[FAR].push_back( picture );
    }
    m_instances.clear();
    for ( int s = 0; s < SEGMENTS; ++s )
    {
        m_first[s] = static_cast<int>( m_instances.size() );
        m_count[s] = static_cast<int>( seg[s].size() );
        m_instances.insert( m_instances.end(), seg[s].begin(), seg[s].end() );
    }
    // Up to the graphics card, the buffer grown when it is too small.
    const size_t bytes = m_instances.size() * sizeof( CrowdInstanceS );
    if ( bytes == 0 ) return;
    if ( bytes > m_vboSize )
    {
        if ( m_vbo ) rlUnloadVertexBuffer( m_vbo );
        m_vboSize = bytes + bytes / 2;
        m_vbo = rlLoadVertexBuffer( nullptr, static_cast<int>( m_vboSize ), true );
    }
    rlUpdateVertexBuffer( m_vbo, m_instances.data(), static_cast<int>( bytes ), 0 );
}

void Fans::draw( Renderer &r, const Figure &figure ) const
{
    if ( m_fans.empty() ) return;
    if ( !r.inShadowPass() && !r.inReflectionPass() )
    {
        // This view's frustum and size on the screen for the next frame's levels (each view once: a split screen
        // draws two), also when nobody was in the last one.
        const Matrix  proj = rlGetMatrixProjection();
        const Vector3 eye = r.cameraPosition();
        bool          known = false;
        for ( int v = 0; v < g_drawnCount; ++v ) known = known || Vector3Distance( g_drawn[v].m_eye, eye ) < 1e-4f;
        if ( !known && g_drawnCount < 4 )
        {
            ViewS &v = g_drawn[g_drawnCount++];
            v.m_pxPerMetre = std::max( proj.m5, 0.1f ) * 0.5f * static_cast<float>( std::max( r.targetHeight(), 1 ) );
            v.m_viewProj = MatrixMultiply( rlGetMatrixModelview(), proj );
            v.m_eye = eye;
            v.m_tv = r.inTvPass();
        }
    }
    if ( m_vbo == 0 || m_instances.empty() ) return;
    CrowdKit &kit = CrowdKit::get( figure );
    if ( !kit.ready() ) return;
    kit.attach( r );
    // A shadow map, the TV picture and the frame see only a part of the crowd (the map's box, the TV camera's narrow
    // view, the stands in front of the camera): the others would still go through the vertex stage, thousands of
    // bodies for nothing. So each pass gets a buffer of the spectators inside its view, gathered here (a sphere each:
    // tall enough for a raised flag or banner).
    unsigned     vbo = m_vbo;
    const int   *first = m_first, *count = m_count;
    const bool   shadow = r.inShadowPass();
    const SegmentE used[9] = { shadow ? SHADOW_M : NEAR_M, shadow ? SHADOW_F : NEAR_F, shadow ? SHADOW_FAR : MID_M,
                               MID_F, LOW_M, LOW_F, MEDIUM_M, MEDIUM_F, FAR };
    const int    usedCount = shadow ? 3 : 9;
    if ( r.cullsPass() )
    {
        m_seen.clear();
        for ( int k = 0; k < usedCount; ++k )
        {
            const int s = used[k];
            m_seenFirst[s] = static_cast<int>( m_seen.size() );
            for ( int i = m_first[s]; i < m_first[s] + m_count[s]; ++i )
            {
                const CrowdInstanceS &c = m_instances[static_cast<size_t>( i )];
                if ( r.inPassView( { c.m_place[0], c.m_place[1] + 1.2f, c.m_place[2] }, 2.6f ) ) m_seen.push_back( c );
            }
            m_seenCount[s] = static_cast<int>( m_seen.size() ) - m_seenFirst[s];
        }
        const size_t bytes = m_seen.size() * sizeof( CrowdInstanceS );
        if ( bytes == 0 ) return;
        if ( bytes > m_seenSize )
        {
            if ( m_seenVbo ) rlUnloadVertexBuffer( m_seenVbo );
            m_seenSize = bytes + bytes / 2;
            m_seenVbo = rlLoadVertexBuffer( nullptr, static_cast<int>( m_seenSize ), true );
        }
        rlUpdateVertexBuffer( m_seenVbo, m_seen.data(), static_cast<int>( bytes ), 0 );
        vbo = m_seenVbo;
        first = m_seenFirst;
        count = m_seenCount;
    }
    if ( shadow )
    {
        kit.drawBodies( r, 0, CrowdMeshE::LOW, vbo, first[SHADOW_M], count[SHADOW_M] );
        kit.drawBodies( r, 1, CrowdMeshE::LOW, vbo, first[SHADOW_F], count[SHADOW_F] );
        kit.drawPictures( r, vbo, first[SHADOW_FAR], count[SHADOW_FAR] );
        return;
    }
    kit.drawBodies( r, 0, CrowdMeshE::FULL, vbo, first[NEAR_M], count[NEAR_M] );
    kit.drawBodies( r, 1, CrowdMeshE::FULL, vbo, first[NEAR_F], count[NEAR_F] );
    kit.drawBodies( r, 0, CrowdMeshE::SIMPLE, vbo, first[MID_M], count[MID_M] );
    kit.drawBodies( r, 1, CrowdMeshE::SIMPLE, vbo, first[MID_F], count[MID_F] );
    kit.drawBodies( r, 0, CrowdMeshE::LOW, vbo, first[LOW_M], count[LOW_M] );
    kit.drawBodies( r, 0, CrowdMeshE::MEDIUM, vbo, first[MEDIUM_M], count[MEDIUM_M] );
    kit.drawBodies( r, 1, CrowdMeshE::LOW, vbo, first[LOW_F], count[LOW_F] );
    kit.drawBodies( r, 1, CrowdMeshE::MEDIUM, vbo, first[MEDIUM_F], count[MEDIUM_F] );
    kit.drawPictures( r, vbo, first[FAR], count[FAR] );
}

}   // namespace coldgold
