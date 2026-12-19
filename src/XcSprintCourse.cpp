/**
 * @file XcSprintCourse.cpp
 * @brief The sprint's courses (fourteen loops of 1.2 to 1.8 km in resorts of the pool), their geometry, the skier's body on
 *        the skis and the computer's races: the numbers the field is set from.
 * @author Rene Weller
 */
#include "XcSprint.h"

#include "Biathlon.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Physics.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 120.0f;    ///< physics step (s)
constexpr float Mass = 78.0f;            ///< the athlete with skis (kg)
constexpr float PowerMax = 450.0f;       ///< flat out (W)
constexpr float SkiFriction = 0.03f;     ///< skating skis on groomed snow
constexpr float AirCdA = 0.45f;          ///< drag area upright (m^2)
constexpr float TuckCdA = 0.24f;         ///< ... in the tuck
constexpr float AirRho = 1.15f;          ///< air density (kg/m^3)
constexpr float HalfStraight = 90.0f;    ///< the stadium straight's half length (m)

/** @return the lines about a course, kept for the lifetime of the program (SprintCourseS keeps pointers) */
const char *keep( const std::string &s )
{
    static std::vector<std::string> texts;
    static bool                      reserved = ( texts.reserve( 128 ), true );
    ( void )reserved;
    texts.push_back( s );
    return texts.back().c_str();
}

/** @brief The raw table: name, resort, light, seed, length, hills, outline, wobble. */
struct RawS
{
    const char *m_name;
    const char *m_resort;
    int         m_light;
    unsigned    m_seed;
    float       m_length;
    float       m_hills;
    int         m_shape;
    float       m_wobble;
};

}   // namespace

const char *SprintCourseS::note() const
{
    return L( m_note, m_noteEn );
}

const std::vector<SprintCourseS> &sprintCourses()
{
    static const std::vector<SprintCourseS> courses = []
    {
        static const RawS raw[] = {
            { "Birkenschleife", "koivuranta", W_SUNRISE, 21u, 1400.0f, 7.0f, 1, 18.0f },
            { "Lichtermeile", "metropol_nord", W_NIGHT, 33u, 1250.0f, 4.0f, 5, 10.0f },
            { "Fichtenwand", "skogsvik", W_SNOW, 45u, 1550.0f, 9.0f, 0, 20.0f },
            { "Eisbachrunde", "eisenbach", W_DAY, 57u, 1500.0f, 11.0f, 3, 20.0f },
            { "Dolomitenkehre", "torre_pallida", W_DAY, 69u, 1600.0f, 16.0f, 2, 14.0f },
            { "Zwergkiefer", "skalni_sedlo", W_CHANGING, 81u, 1450.0f, 12.0f, 4, 8.0f },
            { "Nordlichtlauf", "vaarakero", W_NIGHT, 93u, 1700.0f, 10.0f, 1, 18.0f },
            { "Sonnenhang", "val_marmotte", W_SUNRISE, 105u, 1350.0f, 14.0f, 3, 16.0f },
            { "Zedernschleife", "eagle_ridge", W_DAY, 117u, 1800.0f, 13.0f, 2, 18.0f },
            { "Pagodenpfad", "kasumidake", W_FOG, 129u, 1300.0f, 9.0f, 5, 10.0f },
            { "Seeufer", "havrelund", W_SUNSET, 141u, 1650.0f, 6.0f, 4, 8.0f },
            { "Steppenwind", "basin_crest", W_CHANGING, 164u, 1750.0f, 7.0f, 1, 20.0f },
            { "Hafenkante", "ytterhavn", W_SUNSET, 165u, 1200.0f, 8.0f, 5, 12.0f },
            { "Moorpfad", "gruenau", W_SNOW, 177u, 1500.0f, 8.0f, 0, 18.0f },
        };
        std::vector<SprintCourseS> out;
        for ( const RawS &r : raw )
        {
            SprintCourseS c{ r.m_name, r.m_resort, r.m_light, r.m_seed, r.m_length, r.m_hills, r.m_shape, r.m_wobble };
            const std::string km = number( r.m_length / 1000.0f, 2 );
            static const char *const landDe[4] = { "fast eben", "sanfte Wellen", "lange Anstiege", "steil und hart" };
            static const char *const landEn[4] = { "almost flat", "gentle rolls", "long climbs", "steep and hard" };
            const int                land = r.m_hills < 7.0f ? 0 : r.m_hills < 11.0f ? 1 : r.m_hills < 14.0f ? 2 : 3;
            static const char *const lightDe[8] = { "Wintersonne", "Abendlicht", "unter Flutlicht", "im Schneetreiben", "wechselhaft", "im Nebel", "Schneesturm", "Morgenrot" };
            static const char *const lightEn[8] = { "winter sun", "evening light", "floodlights", "driving snow", "sun and clouds", "in the fog", "blizzard", "sunrise" };
            const int                li = std::clamp( r.m_light, 0, 7 );
            c.m_note = keep( km + " km \xC2\xB7 " + landDe[land] + " \xC2\xB7 " + lightDe[li] );
            c.m_noteEn = keep( km + " km \xC2\xB7 " + landEn[land] + " \xC2\xB7 " + lightEn[li] );
            out.push_back( c );
        }
        return out;
    }();
    return courses;
}

// ----------------------------------------------------------------------------------------------------------------------
// The loop

float SprintLoopS::curve( float s ) const
{
    const SprintPointS a = at( s - 3.0f ), b = at( s + 3.0f );
    float              d = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
    d = std::atan2( std::sin( d ), std::cos( d ) );
    return d / 6.0f;
}

bool SprintLoopS::hotAhead( float s, float v, float seconds, float grip ) const
{
    for ( float d = 0.0f; d <= v * seconds; d += 2.0f )
        if ( at( s + d ).m_grade < 0.0f && v * v * std::fabs( curve( s + d ) ) > grip * 0.92f ) return true;
    return false;
}

SprintPointS SprintLoopS::at( float s ) const
{
    const float L = m_length;
    s = std::fmod( std::fmod( s, L ) + L, L );
    const int           i = static_cast<int>( s );
    const float         u = s - static_cast<float>( i );
    const SprintPointS &p = m_pts[static_cast<size_t>( i ) % m_pts.size()], &q = m_pts[static_cast<size_t>( i + 1 ) % m_pts.size()];
    SprintPointS        r;
    r.m_pos = Vector3Lerp( p.m_pos, q.m_pos, u );
    r.m_fwd = Vector3Normalize( Vector3Lerp( p.m_fwd, q.m_fwd, u ) );
    r.m_grade = lerpf( p.m_grade, q.m_grade, u );
    return r;
}

namespace
{

/** @return how far a point is outside the stadium's level ground (m) */
float outsideStadium( float x, float z )
{
    const float dx = std::max( std::fabs( x ) - ( HalfStraight + 25.0f ), 0.0f );
    const float dz = std::max( { -45.0f - z, z - 100.0f, 0.0f } );
    return std::sqrt( dx * dx + dz * dz );
}

}   // namespace

void SprintLoopS::build( const SprintCourseS &c )
{
    // The control points: the stadium straight along +x through the origin (the line), then the outline of the course's
    // shape, scaled so that the whole loop comes out as long as the course says; a closed Catmull-Rom curve.
    Rng                        rng( c.m_seed * 7919u + 13u );
    const std::vector<Vector2> shape = biathlonOutline( c.m_shape );
    std::vector<Vector2>       jitter;
    for ( size_t i = 0; i < shape.size(); ++i ) jitter.push_back( { rng.range( -c.m_wobble, c.m_wobble ), rng.range( -c.m_wobble, c.m_wobble ) } );
    auto curve = [&]( float scale )
    {
        std::vector<Vector2> cp = { { -90, 0 }, { -45, 0 }, { 0, 0 }, { 45, 0 }, { 90, 0 } };
        for ( size_t i = 0; i < shape.size(); ++i ) cp.push_back( { shape[i].x * scale + jitter[i].x, shape[i].y * scale + jitter[i].y } );
        std::vector<Vector2> pts;
        const int            n = static_cast<int>( cp.size() );
        for ( int i = 0; i < n; ++i )
        {
            const Vector2 p0 = cp[static_cast<size_t>( ( i + n - 1 ) % n )], p1 = cp[static_cast<size_t>( i )], p2 = cp[static_cast<size_t>( ( i + 1 ) % n )],
                          p3 = cp[static_cast<size_t>( ( i + 2 ) % n )];
            for ( int k = 0; k < 60; ++k )
            {
                const float t = static_cast<float>( k ) / 60.0f, t2 = t * t, t3 = t2 * t;
                pts.push_back( ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 + ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) *
                               0.5f );
            }
        }
        return pts;
    };
    auto length = []( const std::vector<Vector2> &pts )
    {
        float l = 0.0f;
        for ( size_t i = 0; i < pts.size(); ++i ) l += Vector2Distance( pts[i], pts[( i + 1 ) % pts.size()] );
        return l;
    };
    // Bisection on the scale: the loop's length grows with it.
    float lo = 0.3f, hi = 8.0f;
    for ( int it = 0; it < 28; ++it )
    {
        const float mid = 0.5f * ( lo + hi );
        if ( length( curve( mid ) ) < c.m_length )
            lo = mid;
        else
            hi = mid;
    }
    std::vector<Vector2> pts = curve( 0.5f * ( lo + hi ) );
    size_t               start = 0;
    for ( size_t i = 0; i < pts.size(); ++i )
        if ( Vector2Length( pts[i] ) < Vector2Length( pts[start] ) ) start = i;
    std::rotate( pts.begin(), pts.begin() + static_cast<long>( start ), pts.end() );
    std::vector<Vector2> metre;
    {
        float carry = 0.0f;
        metre.push_back( pts[0] );
        for ( size_t i = 0; i < pts.size(); ++i )
        {
            const Vector2 a = pts[i], b = pts[( i + 1 ) % pts.size()];
            const float   d = Vector2Distance( a, b );
            float         u = 1.0f - carry;
            while ( u <= d )
            {
                metre.push_back( Vector2Lerp( a, b, u / d ) );
                u += 1.0f;
            }
            carry = d - ( u - 1.0f );
        }
        if ( Vector2Distance( metre.back(), metre.front() ) < 0.5f ) metre.pop_back();
    }
    m_length = static_cast<float>( metre.size() );
    m_half = HalfStraight;
    // Heights: rolling climbs and descents; level wherever it runs through the stadium.
    const float L = m_length;
    const float ph[3] = { rng.range( 0.0f, 6.28f ), rng.range( 0.0f, 6.28f ), rng.range( 0.0f, 6.28f ) };
    m_pts.assign( metre.size(), {} );
    for ( size_t i = 0; i < metre.size(); ++i )
    {
        const float s = static_cast<float>( i );
        const float w = smooth01( ( outsideStadium( metre[i].x, metre[i].y ) - 5.0f ) / 110.0f );
        const float u = 2.0f * Pi * s / L;
        const float y = c.m_hills * w * ( 0.55f * std::sin( u + ph[0] ) + 0.30f * std::sin( 2.0f * u + ph[1] ) + 0.15f * std::sin( 3.0f * u + ph[2] ) );
        m_pts[i].m_pos = { metre[i].x, y, metre[i].y };
    }
    for ( size_t i = 0; i < m_pts.size(); ++i )
    {
        const SprintPointS &a = m_pts[( i + m_pts.size() - 1 ) % m_pts.size()], &b = m_pts[( i + 1 ) % m_pts.size()];
        Vector3             f = b.m_pos - a.m_pos;
        const float         run = std::sqrt( f.x * f.x + f.z * f.z );
        m_pts[i].m_grade = f.y / std::max( run, 0.1f );
        f.y = 0.0f;
        m_pts[i].m_fwd = Vector3Normalize( f );
    }
}

// ----------------------------------------------------------------------------------------------------------------------
// The snow

void SprintTerrainS::build( const SprintLoopS &loop, unsigned seed )
{
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for ( const SprintPointS &p : loop.m_pts )
    {
        x0 = std::min( x0, p.m_pos.x );
        x1 = std::max( x1, p.m_pos.x );
        z0 = std::min( z0, p.m_pos.z );
        z1 = std::max( z1, p.m_pos.z );
    }
    z1 = std::max( z1, 60.0f );
    x0 -= 150.0f, x1 += 150.0f, z0 -= 150.0f, z1 += 150.0f;
    m_x0 = x0;
    m_z0 = z0;
    m_nx = static_cast<int>( ( x1 - x0 ) / m_cell ) + 2;
    m_nz = static_cast<int>( ( z1 - z0 ) / m_cell ) + 2;
    m_hf.assign( static_cast<size_t>( m_nx ) * static_cast<size_t>( m_nz ), 0.0f );
    struct SegS
    {
        Vector3 a, b;
        float   half;
    };
    std::vector<SegS> segs;
    for ( size_t i = 0; i < loop.m_pts.size(); ++i )
    {
        const SprintPointS &p = loop.m_pts[i], &q = loop.m_pts[( i + 1 ) % loop.m_pts.size()];
        const bool          straight = std::fabs( p.m_pos.x ) < loop.m_half && std::fabs( p.m_pos.z ) < 3.0f;
        segs.push_back( { p.m_pos, q.m_pos, straight ? 7.0f : 4.0f } );
    }
    // The pieces sorted into buckets: a grid point looks for its nearest piece in rings of buckets round it.
    constexpr float Bucket = 16.0f;
    const int       bnx = static_cast<int>( ( x1 - x0 ) / Bucket ) + 2, bnz = static_cast<int>( ( z1 - z0 ) / Bucket ) + 2;
    std::vector<std::vector<int>> buckets( static_cast<size_t>( bnx ) * static_cast<size_t>( bnz ) );
    for ( size_t k = 0; k < segs.size(); ++k )
    {
        const float mx = 0.5f * ( segs[k].a.x + segs[k].b.x ), mz = 0.5f * ( segs[k].a.z + segs[k].b.z );
        const int   bi = std::clamp( static_cast<int>( ( mx - x0 ) / Bucket ), 0, bnx - 1 ), bj = std::clamp( static_cast<int>( ( mz - z0 ) / Bucket ), 0, bnz - 1 );
        buckets[static_cast<size_t>( bj ) * static_cast<size_t>( bnx ) + static_cast<size_t>( bi )].push_back( static_cast<int>( k ) );
    }
    // The nearest piece of track (by the distance from its edge) to a point: its height there and how far it is; searched in
    // rings of buckets round the point, as far out as asked.
    struct NearS
    {
        float m_ty = 0.0f, m_dist = 1e9f, m_half = 4.0f, m_best = 1e9f;
    };
    auto search = [&]( float x, float z, int maxRing )
    {
        NearS     n;
        const int ci = std::clamp( static_cast<int>( ( x - x0 ) / Bucket ), 0, bnx - 1 ), cj = std::clamp( static_cast<int>( ( z - z0 ) / Bucket ), 0, bnz - 1 );
        for ( int ring = 0; ring < maxRing; ++ring )
        {
            if ( n.m_best < 1e8f && static_cast<float>( ring - 1 ) * Bucket - 1.5f - 7.0f > n.m_best ) break;
            for ( int bj2 = cj - ring; bj2 <= cj + ring; ++bj2 )
            {
                if ( bj2 < 0 || bj2 >= bnz ) continue;
                const bool edgeRow = bj2 == cj - ring || bj2 == cj + ring;
                for ( int bi2 = ci - ring; bi2 <= ci + ring; bi2 += edgeRow || ring == 0 ? 1 : 2 * ring )
                {
                    if ( bi2 < 0 || bi2 >= bnx ) continue;
                    for ( int k : buckets[static_cast<size_t>( bj2 ) * static_cast<size_t>( bnx ) + static_cast<size_t>( bi2 )] )
                    {
                        const SegS &sg = segs[static_cast<size_t>( k )];
                        const float ax = sg.b.x - sg.a.x, az = sg.b.z - sg.a.z;
                        const float len2 = ax * ax + az * az;
                        const float u = len2 > 1e-6f ? clampf( ( ( x - sg.a.x ) * ax + ( z - sg.a.z ) * az ) / len2, 0.0f, 1.0f ) : 0.0f;
                        const float px = sg.a.x + ax * u - x, pz = sg.a.z + az * u - z;
                        const float d = std::sqrt( px * px + pz * pz );
                        if ( d - sg.half < n.m_best )
                        {
                            n.m_best = d - sg.half;
                            n.m_dist = d;
                            n.m_ty = lerpf( sg.a.y, sg.b.y, u );
                            n.m_half = sg.half;
                        }
                    }
                }
            }
        }
        return n;
    };
    // A coarse lattice of the exact answer for the land far from the track, where the smooth hills dominate; near the track
    // every grid point is searched.
    const int          cnx = bnx + 1, cnz = bnz + 1;
    std::vector<NearS> lattice( static_cast<size_t>( cnx ) * static_cast<size_t>( cnz ) );
    for ( int j = 0; j < cnz; ++j )
        for ( int i = 0; i < cnx; ++i )
            lattice[static_cast<size_t>( j ) * static_cast<size_t>( cnx ) + static_cast<size_t>( i )] =
                search( x0 + static_cast<float>( i ) * Bucket, z0 + static_cast<float>( j ) * Bucket, std::max( bnx, bnz ) );
    for ( int j = 0; j < m_nz; ++j )
        for ( int i = 0; i < m_nx; ++i )
        {
            const float x = x0 + static_cast<float>( i ) * m_cell, z = z0 + static_cast<float>( j ) * m_cell;
            const float gx = ( x - x0 ) / Bucket, gz = ( z - z0 ) / Bucket;
            const int   li = std::clamp( static_cast<int>( gx ), 0, cnx - 2 ), lj = std::clamp( static_cast<int>( gz ), 0, cnz - 2 );
            const float fx = clampf( gx - static_cast<float>( li ), 0.0f, 1.0f ), fz = clampf( gz - static_cast<float>( lj ), 0.0f, 1.0f );
            auto        node = [&]( int a, int b ) -> const NearS & { return lattice[static_cast<size_t>( b ) * static_cast<size_t>( cnx ) + static_cast<size_t>( a )]; };
            const NearS &n00 = node( li, lj ), &n10 = node( li + 1, lj ), &n01 = node( li, lj + 1 ), &n11 = node( li + 1, lj + 1 );
            auto         bil = [&]( float NearS::*f ) { return lerpf( lerpf( n00.*f, n10.*f, fx ), lerpf( n01.*f, n11.*f, fx ), fz ); };
            NearS        coarse;
            coarse.m_ty = bil( &NearS::m_ty );
            coarse.m_dist = bil( &NearS::m_dist );
            coarse.m_half = bil( &NearS::m_half );
            const float t = smooth01( ( coarse.m_dist - 55.0f ) / 30.0f );
            NearS       n = coarse;
            if ( t < 1.0f )
            {
                const NearS e = search( x, z, 8 );
                if ( e.m_best < 1e8f )
                {
                    n.m_ty = lerpf( e.m_ty, coarse.m_ty, t );
                    n.m_dist = lerpf( e.m_dist, coarse.m_dist, t );
                    n.m_half = lerpf( e.m_half, coarse.m_half, t );
                }
            }
            const float ty = n.m_ty, dist = n.m_dist, half = n.m_half;
            // Away from the track hills rise; the stadium is level; close to the track the snow lies just under it.
            const float away = std::max( dist - ( half + 3.0f ), 0.0f );
            const float hills = 7.0f * std::sin( x / 41.0f + static_cast<float>( seed ) ) + 5.0f * std::sin( z / 33.0f + 1.0f ) + 3.0f * std::sin( ( x + z ) / 19.0f );
            float       h = ty + smooth01( away / 45.0f ) * ( hills + away * 0.12f );
            h = lerpf( h, 0.0f, 1.0f - smooth01( outsideStadium( x, z ) / 30.0f ) );
            const float corridor = 1.0f - smooth01( ( dist - ( half + 2.5f ) ) / 4.0f );
            m_hf[static_cast<size_t>( j ) * static_cast<size_t>( m_nx ) + static_cast<size_t>( i )] = lerpf( h, ty - 0.05f, corridor );
        }
}

float SprintTerrainS::ground( float x, float z ) const
{
    if ( m_hf.empty() ) return 0.0f;
    const float gx = clampf( ( x - m_x0 ) / m_cell, 0.0f, static_cast<float>( m_nx ) - 1.001f );
    const float gz = clampf( ( z - m_z0 ) / m_cell, 0.0f, static_cast<float>( m_nz ) - 1.001f );
    const int   i = static_cast<int>( gx ), j = static_cast<int>( gz );
    const float fx = gx - static_cast<float>( i ), fz = gz - static_cast<float>( j );
    auto        H = [&]( int a, int b ) { return m_hf[static_cast<size_t>( b ) * static_cast<size_t>( m_nx ) + static_cast<size_t>( a )]; };
    const float ha = H( i, j ), hb = H( i + 1, j ), hc = H( i + 1, j + 1 ), hd = H( i, j + 1 );
    return fx >= fz ? ha + ( hb - ha ) * fx + ( hc - hb ) * fz : ha + ( hd - ha ) * fz + ( hc - hd ) * fx;
}

// ----------------------------------------------------------------------------------------------------------------------
// The body on the skis

float SprintBodyS::beat( float grade ) const
{
    return clampf( 0.74f - 0.03f * ( m_v - 6.0f ) - 1.4f * std::max( grade, 0.0f ), 0.48f, 0.9f );
}

void SprintBodyS::stroke( int side, float grade, float window, float level, float boost )
{
    // On the beat a full push; too early it is wasted (and the heart races); late the glide has run out; the same ski
    // twice is a stumble.
    const float t = m_sinceStroke, T = beat( grade );
    float       q = 1.0f;
    if ( t < T - window )
    {
        q = 0.15f + 0.35f * clampf( t / ( T - window ), 0.0f, 1.0f );
        m_pulse += 1.5f;
    }
    else if ( t > T + window )
        q = clampf( 1.0f - ( t - T - window ) / 0.6f, 0.35f, 1.0f );
    m_timing = t < T - window ? -1 : t > T + window ? 1 : 0;
    if ( side == m_side )
    {
        q *= 0.3f;
        m_timing = 2;
    }
    m_flow = q > 0.9f ? std::min( 1.0f, m_flow + 0.12f ) : std::max( 0.0f, m_flow - 0.3f );
    ++m_strokes;
    const float energy = 240.0f * q * ( m_sour ? 0.55f : 1.0f ) * ( 1.0f + 0.08f * m_flow ) * level * boost;
    m_push += energy / ( 0.15f * std::max( m_v, 1.2f ) );
    m_power += energy * 1.2f;
    m_quality = q;
    m_side = side;
    m_sinceStroke = 0.0f;
}

void SprintBodyS::step( float dt, float grade, float draft, bool tuck, float glide )
{
    const float fg = -Mass * Gravity * grade / std::sqrt( 1.0f + grade * grade );
    const float ff = SkiFriction * glide * Mass * Gravity;
    const float fd = 0.5f * AirRho * ( tuck ? TuckCdA : AirCdA ) * m_v * m_v * draft;
    m_v = std::max( 0.0f, m_v + ( m_push + fg - ff - fd ) / Mass * dt );
    m_push *= std::exp( -dt / 0.15f );
    m_sinceStroke += dt;
    m_s += m_v * dt;
    m_power -= m_power * 1.2f * dt;
    m_effort = clampf( m_power / PowerMax, 0.0f, 1.2f );
    const float target = tuck ? 92.0f : 64.0f + 125.0f * std::pow( clampf( m_effort, 0.0f, 1.1f ), 1.15f ) + std::max( grade, 0.0f ) * 60.0f;
    m_pulse += ( target - m_pulse ) * ( target > m_pulse ? 0.11f : 0.07f ) * dt;
    if ( m_pulse > 188.0f ) m_sour = true;
    if ( m_sour && m_pulse < 170.0f ) m_sour = false;
    m_maxPulse = std::max( m_maxPulse, m_pulse );
}

// ----------------------------------------------------------------------------------------------------------------------
// The computer's and the simulated human's races

namespace
{

/** @return the loop of a course, laid out once */
const SprintLoopS &loopOf( int course )
{
    static std::vector<SprintLoopS> loops;
    static std::vector<bool>        made;
    const size_t                    n = sprintCourses().size();
    if ( loops.size() < n )
    {
        loops.resize( n );
        made.resize( n, false );
    }
    const size_t i = static_cast<size_t>( std::clamp( course, 0, static_cast<int>( n ) - 1 ) );
    if ( !made[i] )
    {
        loops[i].build( sprintCourses()[i] );
        made[i] = true;
    }
    return loops[i];
}

/**
 * @brief One skier over a loop: pushes by a rule, the draft none.
 * @param[in] loop    the loop
 * @param[in] level   the strength
 * @param[in] window  the timing window
 * @param[in] error   how far off the beat he pushes at the worst (s)
 * @param[in] seed    luck
 * @param[in] idle    no pushes
 * @param[out] r      the run
 */
void skiLoop( const SprintLoopS &loop, float level, float window, float error, unsigned seed, bool idle, SprintRunS &r )
{
    Rng         rng( seed * 2654435761u + 17u );
    SprintBodyS b;
    b.m_v = 3.0f;
    float err = rng.range( -error, error );
    int   side = 1;
    float time = 0.0f;
    while ( b.m_s < loop.m_length && time < 2000.0f )
    {
        const float grade = loop.at( b.m_s ).m_grade;
        if ( !idle )
        {
            float when = std::max( 0.1f, b.beat( grade ) + err );
            if ( b.m_pulse > 180.0f ) when += 0.15f;
            if ( b.m_sour ) when += 0.3f;
            if ( b.m_sinceStroke >= when )
            {
                side = b.m_side == 1 ? -1 : 1;
                b.stroke( side, grade, window, level );
                ++r.m_strokes;
                r.m_onBeat += b.m_timing == 0 ? 1 : 0;
                err = rng.range( -error, error );
            }
        }
        b.step( Step, grade, 1.0f, false );
        time += Step;
        if ( b.m_sour ) r.m_sour += Step;
    }
    r.m_time = time;
    r.m_maxPulse = b.m_maxPulse;
    r.m_finished = time < 2000.0f;
}

}   // namespace

SprintRunS XcSprint::simulate( const SprintCourseS &spec, float level, bool geometry )
{
    SprintLoopS loop;
    loop.build( spec );
    SprintRunS r;
    r.m_length = loop.m_length;
    for ( size_t i = 0; i < loop.m_pts.size(); ++i )
    {
        r.m_maxGrade = std::max( r.m_maxGrade, std::fabs( loop.m_pts[i].m_grade ) );
        const float dy = loop.m_pts[( i + 1 ) % loop.m_pts.size()].m_pos.y - loop.m_pts[i].m_pos.y;
        if ( dy > 0.0f ) r.m_climb += dy;
    }
    if ( geometry )
    {
        // The snow must stay under the groomed track, the bends must be skiable, the loop must not run through the banners
        // along the straight.
        SprintTerrainS terrain;
        terrain.build( loop, spec.m_seed );
        r.m_snowAbove = -1.0f;
        r.m_minRadius = 1e9f;
        r.m_crossing = 1e9f;
        const size_t n = loop.m_pts.size();
        for ( size_t i = 0; i < n; ++i )
        {
            const SprintPointS &p = loop.m_pts[i];
            const Vector3       l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
            const bool          straight = std::fabs( p.m_pos.x ) < loop.m_half && std::fabs( p.m_pos.z ) < 3.0f;
            const float         hw = straight ? 7.0f : 4.0f;
            for ( float off = -hw; off <= hw; off += 0.5f )
            {
                const Vector3 q = p.m_pos + l * off;
                r.m_snowAbove = std::max( r.m_snowAbove, terrain.ground( q.x, q.z ) - ( p.m_pos.y + 0.02f ) );
            }
            const Vector3 a = loop.m_pts[( i + n - 4 ) % n].m_pos, c = loop.m_pts[( i + 4 ) % n].m_pos;
            const float   A = Vector2Distance( { p.m_pos.x, p.m_pos.z }, { c.x, c.z } ), B = Vector2Distance( { a.x, a.z }, { c.x, c.z } ),
                        C = Vector2Distance( { a.x, a.z }, { p.m_pos.x, p.m_pos.z } );
            const float cross = std::fabs( ( p.m_pos.x - a.x ) * ( c.z - a.z ) - ( p.m_pos.z - a.z ) * ( c.x - a.x ) );
            if ( cross > 1e-4f ) r.m_minRadius = std::min( r.m_minRadius, A * B * C / ( 2.0f * cross ) );
            if ( !straight && std::fabs( p.m_pos.x ) < loop.m_half + 2.0f )
                r.m_crossing = std::min( r.m_crossing, std::min( std::fabs( p.m_pos.z - 8.2f ), std::fabs( p.m_pos.z + 8.2f ) ) );
        }
    }
    skiLoop( loop, level, 0.12f, 0.03f, 5u, false, r );
    // A skier who tucks every downhill (as the computers do, without rising before a bend): how hard the bends push.
    {
        SprintBodyS b;
        b.m_v = 3.0f;
        for ( float t = 0.0f; b.m_s < loop.m_length && t < 2000.0f; t += Step )
        {
            const float grade = loop.at( b.m_s ).m_grade;
            const bool  tuck = grade < -0.045f && b.m_v > 7.0f;
            if ( !tuck && b.m_sinceStroke >= b.beat( grade ) ) b.stroke( b.m_side == 1 ? -1 : 1, grade, 0.12f, level );
            if ( tuck ) r.m_bendLat = std::max( r.m_bendLat, b.m_v * b.m_v * std::fabs( loop.curve( b.m_s ) ) );
            b.step( Step, grade, 1.0f, tuck );
        }
    }
    return r;
}

SprintRunS XcSprint::simulateHuman( int course, const SprintHumanS &human )
{
    const SprintLoopS &loop = loopOf( course );
    SprintRunS         r;
    r.m_length = loop.m_length;
    const float window = human.m_difficulty == 0 ? 0.2f : human.m_difficulty == 1 ? 0.14f : 0.1f;
    skiLoop( loop, 1.0f, window, human.m_error, human.m_seed, human.m_idle, r );
    return r;
}

float XcSprint::reference( int course, int difficulty )
{
    // Three skiers' luck, the mean time; the field's middle as the tournament lays it out (the same spread as the races').
    float sum = 0.0f;
    for ( unsigned k = 0; k < 3; ++k )
    {
        SprintHumanS h;
        h.m_difficulty = std::min( difficulty, 1 );
        h.m_seed = 3000u + k;
        sum += simulateHuman( course, h ).m_time;
    }
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    return sum / 3.0f / ( 0.5f * ( lo + hi ) );
}

float XcSprint::levelFor( int course, float ratio, float ref )
{
    // The loop's time against the strength, measured once per course (eleven runs) and read off between the samples.
    static std::vector<std::array<float, 11>> table;
    const size_t                               n = sprintCourses().size();
    if ( table.size() < n ) table.resize( n, std::array<float, 11>{} );
    const size_t i = static_cast<size_t>( std::clamp( course, 0, static_cast<int>( n ) - 1 ) );
    if ( table[i][0] <= 0.0f )
        for ( int k = 0; k < 11; ++k ) table[i][static_cast<size_t>( k )] = simulate( sprintCourses()[i], 0.6f + 0.1f * static_cast<float>( k ) ).m_time;
    const float want = ratio * ref;
    // Time falls with strength: find the bracket.
    for ( int k = 0; k < 10; ++k )
    {
        const float a = table[i][static_cast<size_t>( k )], b = table[i][static_cast<size_t>( k + 1 )];
        if ( want <= a && want >= b ) return 0.6f + 0.1f * ( static_cast<float>( k ) + ( a - want ) / std::max( a - b, 1e-3f ) );
    }
    return want > table[i][0] ? 0.6f : 1.6f;
}

int XcSprint::playTeamSprint( int course, int difficulty, unsigned seed, bool idle )
{
    // Five computer teams spread over the field (as XcSprint::teamSetup() picks them) and the human's team; every leg each
    // team's skier by his strength and the day, the exchanges' gains (a computer 0.1 .. 0.35 s, the coarse human's mostly
    // good: 0.2 s).
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    const float ref = reference( course, difficulty );
    SprintLoopS loop;
    loop.build( sprintCourses()[static_cast<size_t>( std::clamp( course, 0, static_cast<int>( sprintCourses().size() ) - 1 ) )] );
    const float share = std::min( loop.m_length, 650.0f ) / std::max( loop.m_length, 1.0f );
    Rng         rng( seed * 6007u + 3u );
    SprintHumanS h;
    h.m_difficulty = std::min( difficulty, 1 );
    h.m_seed = seed;
    h.m_idle = idle;
    const SprintRunS hr = simulateHuman( course, h );
    float            total[6] = {};
    for ( int leg = 0; leg < 6; ++leg )
        for ( int t = 0; t < 6; ++t )
        {
            const bool  me = t == 5;
            const float ratio = me ? 0.5f * ( lo + hi ) : lo + ( hi - lo ) * static_cast<float>( 28 * ( 2 * t + 1 ) / 10 ) / 28.0f;
            float       time = ref * share * ratio * ( 1.0f + 0.012f * rng.normal() );
            if ( me && leg % 2 == 0 ) time = hr.m_finished ? hr.m_time * share : 1e5f;
            time -= me && leg % 2 == 0 ? ( idle ? 0.0f : 0.2f ) : 0.10f + 0.25f * rng.uniform();
            total[t] += time;
        }
    int place = 1;
    for ( int t = 0; t < 5; ++t ) place += total[t] < total[5] ? 1 : 0;
    return place;
}

void XcSprint::playTournament( int course, int difficulty, unsigned seed, bool idle, int &stage, int &place, int &qual )
{
    // The tournament by the times alone: thirty in the prologue, the best 24 into four heats (the snake), three of each
    // on, two heats, three of each on, the final. A heat is decided by the times with a hair of luck; the human's time is
    // his coarse race's, a little quicker in company (the draft).
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    const float ref = reference( course, difficulty );
    Rng         rng( seed * 7919u + 11u );
    SprintHumanS h;
    h.m_difficulty = std::min( difficulty, 1 );
    h.m_seed = seed;
    h.m_idle = idle;
    const SprintRunS hr = simulateHuman( course, h );
    const float      humanTime = hr.m_finished ? hr.m_time : 1e6f;
    struct E
    {
        float m_time;
        float m_base;
        bool  m_me;
    };
    std::vector<E> field;
    for ( int i = 0; i < 29; ++i )
        field.push_back( { ref * ( lo + ( hi - lo ) * static_cast<float>( i ) / 28.0f ), 0.0f, false } );
    for ( E &e : field )
    {
        e.m_base = e.m_time;
        e.m_time = e.m_base * ( 1.0f + 0.006f * rng.normal() );
    }
    field.push_back( { humanTime, humanTime, true } );
    std::vector<int> order( field.size() );
    for ( size_t i = 0; i < order.size(); ++i ) order[i] = static_cast<int>( i );
    std::sort( order.begin(), order.end(), [&]( int a, int b ) { return field[static_cast<size_t>( a )].m_time < field[static_cast<size_t>( b )].m_time; } );
    qual = 0;
    for ( size_t k = 0; k < order.size(); ++k )
        if ( field[static_cast<size_t>( order[k] )].m_me ) qual = static_cast<int>( k ) + 1;
    stage = 0;
    place = qual;
    if ( qual > 24 ) return;
    std::vector<int> alive( order.begin(), order.begin() + 24 );
    for ( int round = 1; round <= 3; ++round )
    {
        // The heats: snake seeding of the survivors in their order.
        const int heats = round == 1 ? 4 : round == 2 ? 2 : 1;
        std::vector<std::vector<int>> hs( static_cast<size_t>( heats ) );
        for ( size_t k = 0; k < alive.size(); ++k )
        {
            const size_t row = k / static_cast<size_t>( heats ), col = k % static_cast<size_t>( heats );
            hs[row % 2 == 0 ? col : static_cast<size_t>( heats ) - 1 - col].push_back( alive[k] );
        }
        std::vector<int> next;
        int              myPlace = 0;
        for ( std::vector<int> &h2 : hs )
        {
            std::vector<std::pair<float, int>> times;
            for ( int e : h2 )
            {
                const E    &f = field[static_cast<size_t>( e )];
                const float t = f.m_me ? f.m_base * 0.994f * ( 1.0f + 0.010f * rng.normal() ) : f.m_base * ( 1.0f + 0.010f * rng.normal() );
                times.push_back( { t, e } );
            }
            std::sort( times.begin(), times.end() );
            for ( size_t k = 0; k < times.size(); ++k )
            {
                if ( field[static_cast<size_t>( times[k].second )].m_me ) myPlace = static_cast<int>( k ) + 1;
                if ( k < 3 || heats == 1 ) next.push_back( times[k].second );
            }
        }
        if ( myPlace == 0 || ( heats > 1 && myPlace > 3 ) )
        {
            place = round == 1 ? 12 + myPlace : round == 2 ? 6 + myPlace : myPlace;
            stage = round;
            return;
        }
        stage = round;
        place = myPlace;
        if ( round == 3 ) return;
        // Into the next round: re-sorted by their prologue times (a stand-in for the heat times).
        std::sort( next.begin(), next.end(), [&]( int a, int b ) { return field[static_cast<size_t>( a )].m_time < field[static_cast<size_t>( b )].m_time; } );
        alive = next;
    }
}

}   // namespace coldgold
