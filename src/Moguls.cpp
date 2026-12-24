/**
 * @file Moguls.cpp
 * @brief Freestyle moguls: the courses, the tricks and their DD, the judges, the bumps, the skier's legs and line,
 *        the air jumps, the computer skier, the camera, the HUD.
 * @author Rene Weller
 */
#include "Moguls.h"

#include "Achievements.h"
#include "Boards.h"
#include "Broadcast.h"
#include "Commentary.h"

#include "Lang.h"
#include "Physics.h"
#include "Props.h"
#include "Puff.h"
#include "Resort.h"
#include "ResultBoard.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cstdio>
#include <functional>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;   ///< physics step (s)
constexpr float ColumnWidth = 3.6f;   ///< two columns of mounds across (m): one every 1.8 m, staggered
constexpr float HalfWidth = 10.0f;    ///< the course's half width, its edges included (m)
constexpr float LegLong = 0.95f;      ///< the hips over the boots, the legs extended (m)
constexpr float LegShort = 0.42f;     ///< ... the knees up (m)
constexpr float KickerHeight = 0.55f; ///< an air jump's lip over the slope (m)
constexpr float KickerRun = 2.6f;     ///< its ramp (m)
constexpr float PopBoost = 1.0f;      ///< a perfect pop's speed off the snow (m/s)
constexpr float FeetApart = 0.065f;   ///< each boot from the middle: the feet together (m)
constexpr float PoleReach = 1.12f;    ///< a pole's tip from the wrist holding it (m)

/** @brief The tricks: name, DD, time in the air. */
struct TrickS
{
    const char *m_name;   ///< shown name
    float       m_dd;     ///< degree of difficulty
    float       m_time;   ///< seconds it takes
};

/** @brief By MogulTrickE. */
const TrickS Tricks[static_cast<int>( MogulTrickE::COUNT )] = {
    { "Straight", 0.20f, 0.30f }, { "Twister", 0.38f, 0.55f },  { "Spread Eagle", 0.40f, 0.55f }, { "Iron Cross", 0.45f, 0.60f },
    { "360", 0.50f, 0.75f },      { "Cork 720", 0.88f, 0.95f }, { "Back Tuck", 0.53f, 0.90f },    { "Back Full", 0.73f, 1.00f } };

/**
 * @brief A grid of vertices, uploaded in pieces of at most 60 000 vertices with indices (the bumps want many).
 * @param[in] rows  along
 * @param[in] cols  across
 * @param[in] at    a vertex: its place, normal, texture coordinates (both) and colour
 * @return the pieces
 */
std::vector<Mesh> buildGrid( int rows, int cols,
                             const std::function<void( int r, int c, Vector3 &p, Vector3 &n, Vector2 &uv, Vector2 &uv2, Color &col )> &at )
{
    std::vector<Mesh> out;
    const int         per = std::max( 2, 60000 / cols );
    for ( int r0 = 0; r0 < rows - 1; r0 += per - 1 )
    {
        const int r1 = std::min( rows - 1, r0 + per - 1 );
        const int nr = r1 - r0 + 1;
        Mesh      m = {};
        m.vertexCount = nr * cols;
        m.triangleCount = ( nr - 1 ) * ( cols - 1 ) * 2;
        m.vertices = static_cast<float *>( MemAlloc( m.vertexCount * 3 * sizeof( float ) ) );
        m.normals = static_cast<float *>( MemAlloc( m.vertexCount * 3 * sizeof( float ) ) );
        m.texcoords = static_cast<float *>( MemAlloc( m.vertexCount * 2 * sizeof( float ) ) );
        m.texcoords2 = static_cast<float *>( MemAlloc( m.vertexCount * 2 * sizeof( float ) ) );
        m.colors = static_cast<unsigned char *>( MemAlloc( m.vertexCount * 4 ) );
        m.indices = static_cast<unsigned short *>( MemAlloc( m.triangleCount * 3 * sizeof( unsigned short ) ) );
        for ( int r = 0; r < nr; ++r )
            for ( int c = 0; c < cols; ++c )
            {
                const int i = r * cols + c;
                Vector3   p{}, n{ 0, 1, 0 };
                Vector2   uv{}, uv2{};
                Color     col = WHITE;
                at( r0 + r, c, p, n, uv, uv2, col );
                m.vertices[i * 3] = p.x, m.vertices[i * 3 + 1] = p.y, m.vertices[i * 3 + 2] = p.z;
                m.normals[i * 3] = n.x, m.normals[i * 3 + 1] = n.y, m.normals[i * 3 + 2] = n.z;
                m.texcoords[i * 2] = uv.x, m.texcoords[i * 2 + 1] = uv.y;
                m.texcoords2[i * 2] = uv2.x, m.texcoords2[i * 2 + 1] = uv2.y;
                m.colors[i * 4] = col.r, m.colors[i * 4 + 1] = col.g, m.colors[i * 4 + 2] = col.b, m.colors[i * 4 + 3] = col.a;
            }
        int k = 0;
        for ( int r = 0; r + 1 < nr; ++r )
            for ( int c = 0; c + 1 < cols; ++c )
            {
                const unsigned short a = static_cast<unsigned short>( r * cols + c ), b = static_cast<unsigned short>( a + 1 );
                const unsigned short d = static_cast<unsigned short>( a + cols ), e = static_cast<unsigned short>( d + 1 );
                m.indices[k++] = a, m.indices[k++] = b, m.indices[k++] = d;
                m.indices[k++] = b, m.indices[k++] = e, m.indices[k++] = d;
            }
        UploadMesh( &m, false );
        out.push_back( m );
    }
    return out;
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The courses, the tricks, the judges.

const std::vector<MogulCourseS> &mogulCourses()
{
    // name, notes, length, slope, light, seed, resort, bump spacing, mound height, the two jumps' places (share of the length).
    // The first three are the original ones (3.5 m bumps, the standard mounds); the others differ in length, pitch and rhythm.
    static const std::vector<MogulCourseS> courses = {
        { "Buckelwand", "250 m \xC2\xB7 28\xC2\xB0 \xC2\xB7 der Klassiker in der Sonne", "250 m \xC2\xB7 28\xC2\xB0 \xC2\xB7 the classic in the sun", 250.0f,
          28.0f, W_DAY, 5, "torre_pallida", 3.5f, 1.00f, 0.24f, 0.77f },
        { "Mondbuckel", "235 m \xC2\xB7 28,5\xC2\xB0 \xC2\xB7 Nachtrennen unter Flutlicht", "235 m \xC2\xB7 28.5\xC2\xB0 \xC2\xB7 night race under floodlights",
          235.0f, 28.5f, W_NIGHT, 9, "skogsvik", 3.5f, 1.00f, 0.24f, 0.77f },
        { "Gamskar", "270 m \xC2\xB7 27\xC2\xB0 \xC2\xB7 lang, im Schneetreiben", "270 m \xC2\xB7 27\xC2\xB0 \xC2\xB7 long, in driving snow", 270.0f, 27.0f,
          W_SNOW, 13, "almrausch", 3.5f, 1.00f, 0.24f, 0.77f },
        { "Birkenrinne", "240 m \xC2\xB7 26\xC2\xB0 \xC2\xB7 weiche Wellen im Morgenrot", "240 m \xC2\xB7 26\xC2\xB0 \xC2\xB7 soft waves in the red dawn", 240.0f, 26.0f,
          W_SUNRISE, 17, "koivuranta", 3.2f, 0.90f, 0.22f, 0.76f },
        { "Hexenkessel", "228 m \xC2\xB7 29,5\xC2\xB0 \xC2\xB7 steil und eng, im Schneefall", "228 m \xC2\xB7 29.5\xC2\xB0 \xC2\xB7 steep and tight, in the snowfall", 228.0f, 29.5f,
          W_SNOW, 21, "bukovy_hreben", 3.0f, 1.10f, 0.26f, 0.78f },
        { "Gletscherbuckel", "262 m \xC2\xB7 27,5\xC2\xB0 \xC2\xB7 weite Wellen unter Gletschern", "262 m \xC2\xB7 27.5\xC2\xB0 \xC2\xB7 wide waves under glaciers", 262.0f, 27.5f,
          W_CHANGING, 25, "gletschertal", 3.8f, 1.00f, 0.25f, 0.76f },
        { "Schneeeulenpiste", "250 m \xC2\xB7 25,5\xC2\xB0 \xC2\xB7 Nachtlauf in Lappland", "250 m \xC2\xB7 25.5\xC2\xB0 \xC2\xB7 a night run in Lapland", 250.0f, 25.5f,
          W_NIGHT, 29, "vaarakero", 3.6f, 0.85f, 0.24f, 0.75f },
        { "Tempelwand", "245 m \xC2\xB7 28\xC2\xB0 \xC2\xB7 Pagoden am Hang, klare Luft", "245 m \xC2\xB7 28\xC2\xB0 \xC2\xB7 pagodas on the slope, clear air", 245.0f, 28.0f,
          W_DAY, 33, "yukigamine", 3.4f, 1.00f, 0.23f, 0.77f },
        { "Felsensattel", "255 m \xC2\xB7 30\xC2\xB0 \xC2\xB7 lange Wellen, harter Fels", "255 m \xC2\xB7 30\xC2\xB0 \xC2\xB7 long waves, hard rock", 255.0f, 30.0f,
          W_DAY, 37, "skalni_sedlo", 4.0f, 1.15f, 0.25f, 0.78f },
        { "Zedernhang", "270 m \xC2\xB7 26,5\xC2\xB0 \xC2\xB7 Sonne und Wolken auf 2400 m", "270 m \xC2\xB7 26.5\xC2\xB0 \xC2\xB7 sun and clouds at 2400 m", 270.0f, 26.5f,
          W_CHANGING, 41, "cedar_flats", 3.9f, 0.95f, 0.24f, 0.76f },
        { "K\xC3\xBC" "stennebel", "235 m \xC2\xB7 27\xC2\xB0 \xC2\xB7 Nebel \xC3\xBC" "ber dem Regenwald", "235 m \xC2\xB7 27\xC2\xB0 \xC2\xB7 fog over the rain forest", 235.0f, 27.0f,
          W_FOG, 45, "hemlock_inlet", 3.3f, 1.00f, 0.24f, 0.77f },
        { "Sternenwand", "230 m \xC2\xB7 29\xC2\xB0 \xC2\xB7 Flutlicht \xC3\xBC" "ber den Tempeld\xC3\xA4" "chern", "230 m \xC2\xB7 29\xC2\xB0 \xC2\xB7 floodlights over the temple roofs", 230.0f, 29.0f,
          W_NIGHT, 49, "hoshigaoka", 3.1f, 1.05f, 0.25f, 0.77f },
        { "Stadtbuckel", "220 m \xC2\xB7 25\xC2\xB0 \xC2\xB7 kurze Piste zwischen Hochh\xC3\xA4usern", "220 m \xC2\xB7 25\xC2\xB0 \xC2\xB7 a short course between high-rises", 220.0f, 25.0f,
          W_NIGHT, 53, "metropol_nord", 3.6f, 0.80f, 0.26f, 0.76f },
        { "Rosenwand", "258 m \xC2\xB7 28,5\xC2\xB0 \xC2\xB7 Abendglut auf rosa Fels", "258 m \xC2\xB7 28.5\xC2\xB0 \xC2\xB7 evening glow on pink rock", 258.0f, 28.5f,
          W_SUNSET, 57, "cima_rosada", 3.5f, 1.00f, 0.24f, 0.77f },
        { "Weitblick", "275 m \xC2\xB7 24,5\xC2\xB0 \xC2\xB7 lang und flach, d\xC3\xBC" "nne Luft", "275 m \xC2\xB7 24.5\xC2\xB0 \xC2\xB7 long and gentle, thin air", 275.0f, 24.5f,
          W_DAY, 61, "mesa_alta", 4.2f, 0.90f, 0.23f, 0.78f },
    };
    return courses;
}

const std::vector<MogulPlanS> &mogulPlans()
{
    // The easy pairs first; the last is the computer's best (and the demo's).
    static const std::vector<MogulPlanS> plans = { { MogulTrickE::TWISTER, MogulTrickE::SPREAD },   { MogulTrickE::SPREAD, MogulTrickE::IRON_CROSS },
                                                   { MogulTrickE::HELI, MogulTrickE::TWISTER },     { MogulTrickE::HELI, MogulTrickE::BACK_TUCK },
                                                   { MogulTrickE::CORK, MogulTrickE::BACK_TUCK },   { MogulTrickE::CORK, MogulTrickE::BACK_FULL } };
    return plans;
}

int mogulPlaces()
{
    return static_cast<int>( mogulCourses().size() );
}

const char *mogulTrickName( MogulTrickE t )
{
    return Tricks[std::clamp( static_cast<int>( t ), 0, static_cast<int>( MogulTrickE::COUNT ) - 1 )].m_name;
}

float mogulTrickDD( MogulTrickE t )
{
    return Tricks[std::clamp( static_cast<int>( t ), 0, static_cast<int>( MogulTrickE::COUNT ) - 1 )].m_dd;
}

float mogulTrickTime( MogulTrickE t )
{
    return Tricks[std::clamp( static_cast<int>( t ), 0, static_cast<int>( MogulTrickE::COUNT ) - 1 )].m_time;
}

float mogulTimePoints( float time, float pace )
{
    return clampf( 16.0f + 1.5f * ( pace - time ), 0.0f, 20.0f );
}

void scoreMoguls( MogulScoreS &s )
{
    s.m_high = 0;
    s.m_low = 0;
    for ( int j = 1; j < 5; ++j )
    {
        if ( s.m_turnMarks[j] > s.m_turnMarks[s.m_high] ) s.m_high = j;
        if ( s.m_turnMarks[j] < s.m_turnMarks[s.m_low] ) s.m_low = j;
    }
    if ( s.m_high == s.m_low ) s.m_low = ( s.m_high + 1 ) % 5;
    s.m_turns = 0.0f;
    for ( int j = 0; j < 5; ++j )
        if ( j != s.m_high && j != s.m_low ) s.m_turns += s.m_turnMarks[j];
    s.m_air = 0.0f;
    for ( int k = 0; k < 2; ++k ) s.m_air += 0.5f * ( s.m_airMarks[0][k] + s.m_airMarks[1][k] ) * mogulTrickDD( s.m_trick[k] );
    s.m_total = s.m_turns + s.m_air + s.m_timePoints;
}

MogulScoreS judgeMoguls( const MogulRunS &r, float pace, Rng &rng )
{
    MogulScoreS s;
    // The turns: the knees with the bumps, the hips quiet, the zipper line; less for every big error.
    const float rhythm = clampf( ( r.m_rhythm - 0.55f ) / 0.40f, 0.0f, 1.0f );
    const float quiet = clampf( 1.0f - ( r.m_quiet - 0.4f ) / 2.0f, 0.0f, 1.0f );
    const float line = clampf( 1.0f - ( r.m_line - 0.12f ) / 0.6f, 0.0f, 1.0f );
    const float turns = 20.0f * ( 0.06f + 0.46f * rhythm + 0.28f * quiet + 0.16f * line ) - std::min( 2.0f, 0.08f * r.m_bucks ) -
                        2.5f * r.m_stumbles - 7.0f * r.m_falls;
    for ( int j = 0; j < 5; ++j )
        s.m_turnMarks[j] = clampf( std::round( ( turns + 0.35f * rng.normal() ) * 10.0f ) / 10.0f, 0.0f, 20.0f );
    // The airs: the pop, the height, the landing; a fall leaves little.
    for ( int k = 0; k < 2; ++k )
    {
        s.m_trick[k] = r.m_trick[k];
        const float height = clampf( ( r.m_airTime[k] - 0.70f ) / 0.45f, 0.0f, 1.0f );
        const float land = clampf( 1.0f - ( std::fabs( r.m_landError[k] ) - 12.0f ) / 50.0f, 0.0f, 1.0f );
        float       q = 10.0f * ( 0.28f + 0.30f * r.m_pop[k] + 0.15f * height + 0.25f * land );
        if ( r.m_airFall[k] ) q = 1.0f;
        if ( r.m_airTime[k] <= 0.0f ) q = 0.0f;
        for ( int j = 0; j < 2; ++j ) s.m_airMarks[j][k] = clampf( std::round( ( q + 0.25f * rng.normal() ) * 10.0f ) / 10.0f, 0.0f, 10.0f );
    }
    s.m_time = r.m_time;
    s.m_timePoints = r.m_finished ? mogulTimePoints( r.m_time, pace ) : 0.0f;
    scoreMoguls( s );
    return s;
}

// ---------------------------------------------------------------------------------------------------------------------
// The course.

float Moguls::angleAt( float s ) const
{
    // The start's platform, the course at its slope, the finish easing out into the flat, a rise at its end.
    const float L = m_spec.m_length, a = m_alpha, flat = 6.0f * DegToRad;
    if ( s < -6.0f ) return flat;
    if ( s < 2.0f ) return lerpf( flat, a, smooth01( ( s + 6.0f ) / 8.0f ) );
    if ( s < L + 4.0f ) return a;
    if ( s < L + 44.0f ) return lerpf( a, 0.0f, smooth01( ( s - L - 4.0f ) / 40.0f ) );
    if ( s < L + 100.0f ) return 0.0f;
    return lerpf( 0.0f, -6.0f * DegToRad, smooth01( ( s - L - 100.0f ) / 20.0f ) );
}

void Moguls::buildLine()
{
    const int n = static_cast<int>( ( m_spec.m_length + 130.0f - m_sMin ) / 0.1f ) + 2;
    m_cx.assign( n, 0.0f );
    m_cy.assign( n, 0.0f );
    float x = 0.0f, y = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        m_cx[i] = x;
        m_cy[i] = y;
        const float a = angleAt( m_sMin + i * 0.1f );
        x += std::cos( a ) * 0.1f;
        y -= std::sin( a ) * 0.1f;
    }
    // The start gate is the origin.
    const int   o = static_cast<int>( -m_sMin / 0.1f );
    const float ox = m_cx[o], oy = m_cy[o];
    for ( int i = 0; i < n; ++i )
    {
        m_cx[i] -= ox;
        m_cy[i] -= oy;
    }
}

Vector3 Moguls::world( float s, float n, float z ) const
{
    const float f = clampf( ( s - m_sMin ) / 0.1f, 0.0f, static_cast<float>( m_cx.size() - 2 ) );
    const int   i = static_cast<int>( f );
    const float a = angleAt( s );
    return { lerpf( m_cx[i], m_cx[i + 1], f - i ) + n * std::sin( a ), lerpf( m_cy[i], m_cy[i + 1], f - i ) + n * std::cos( a ), z };
}

float Moguls::fieldAt( float s ) const
{
    const float L = m_spec.m_length;
    float       f = smooth01( ( s - 8.0f ) / 4.0f ) * ( 1.0f - smooth01( ( s - ( L - 10.0f ) ) / 4.0f ) );
    for ( float a : m_air ) f *= 1.0f - smooth01( ( s - ( a - 9.0f ) ) / 3.0f ) * ( 1.0f - smooth01( ( s - ( a + 10.0f ) ) / 3.0f ) );
    return f;
}

float Moguls::bumpAt( float s, float z ) const
{
    // The mounds: staggered columns 1.8 m apart, 3.5 m from mound to mound in a column, each a little different;
    // the zipper line runs down beside a column, over their shoulders.
    float       h = 0.0f;
    const float f = fieldAt( s ) * ( 1.0f - smooth01( ( std::fabs( z ) - 7.8f ) / 1.4f ) );
    if ( f > 0.0f )
    {
        const float own = 1.0f + 0.24f * ( valueNoise( s * 0.29f + m_spec.m_seed * 3.1f, z * 0.35f ) - 0.5f );
        h = mound() * own * 0.5f * ( 1.0f + std::cos( 2.0f * Pi * ( s - m_s0 ) / spacing() ) * std::cos( 2.0f * Pi * z / ColumnWidth ) ) * f;
    }
    // The air jumps: a ramp up to the lip, a steep back behind it, across the middle of the course.
    for ( float a : m_air )
    {
        if ( s < a - KickerRun || s > a + 0.7f ) continue;
        const float across = 1.0f - smooth01( ( std::fabs( z ) - 4.8f ) / 1.5f );
        const float u = ( s - ( a - KickerRun ) ) / KickerRun;
        const float k = s < a ? KickerHeight * u * u : KickerHeight * ( 1.0f - ( s - a ) / 0.7f );
        h += k * across;
    }
    return h;
}

Vector3 Moguls::normalAt( float s, float z ) const
{
    const float   e = 0.08f;
    const float   ds = ( bumpAt( s + e, z ) - bumpAt( s - e, z ) ) / ( 2.0f * e );
    const float   dz = ( bumpAt( s, z + e ) - bumpAt( s, z - e ) ) / ( 2.0f * e );
    const float   a = angleAt( s );
    const Vector3 t = { std::cos( a ), -std::sin( a ), 0.0f }, n = { std::sin( a ), std::cos( a ), 0.0f };
    return Vector3Normalize( n - t * ds - Vector3{ 0.0f, 0.0f, 1.0f } * dz );
}

float Moguls::phaseAt( float s ) const
{
    if ( fieldAt( s ) < 0.5f ) return -1.0f;
    const float u = ( s - m_s0 ) / spacing();
    return u - std::floor( u );
}

float Moguls::terrainY( float x, float z ) const
{
    // The course's height at this x (the centreline found by halving), the banks rising beside it.
    int lo = 0, hi = static_cast<int>( m_cx.size() ) - 1;
    if ( x <= m_cx[lo] )
        hi = lo;
    else if ( x >= m_cx[hi] )
        lo = hi;
    else
        while ( hi - lo > 1 )
        {
            const int mid = ( lo + hi ) / 2;
            ( m_cx[mid] < x ? lo : hi ) = mid;
        }
    const float y = lo == hi ? m_cy[lo] : lerpf( m_cy[lo], m_cy[hi], ( x - m_cx[lo] ) / std::max( m_cx[hi] - m_cx[lo], 1e-4f ) );
    const float d = std::max( std::fabs( z ) - HalfWidth - 0.5f, 0.0f );
    const float rise = 0.15f * d + 0.0035f * std::min( d, 260.0f ) * std::min( d, 260.0f );
    const float hills = ( fbm( x * 0.005f + 4.0f, z * 0.005f - 2.0f ) - 0.5f ) * 260.0f * smooth01( ( d - 60.0f ) / 400.0f );
    const float bumps = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 5.0f * smooth01( d / 15.0f );
    return y + rise + hills + bumps;
}

float Moguls::mound() const
{
    return 0.58f * m_spec.m_amp;
}

float Moguls::pace() const
{
    return m_spec.m_length * MogulPacePerMetre * ( m_female ? 1.12f : 1.0f ) + 1.5f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The run.

namespace
{

/**
 * @brief How good a pop was.
 * @param[in] error       its moment against the best (s)
 * @param[in] difficulty  0 .. 2: how wide the window is
 * @return 0 .. 1
 */
float popQuality( float error, int difficulty )
{
    // The ring's verdicts as a number: perfect is the whole of it, good gives up to a third off, a miss is a weak pop.
    const CueWindowS w = cueWindow( difficulty );
    const float      e = std::fabs( error );
    if ( e <= w.m_perfect ) return 1.0f;
    if ( e <= w.m_good ) return lerpf( 1.0f, 0.70f, ( e - w.m_perfect ) / ( w.m_good - w.m_perfect ) );
    return 0.4f * std::exp( -( e - w.m_good ) / 0.12f );
}

constexpr float PopBest = -0.03f;   ///< the best release: a moment before the lip (s)

}   // namespace

Moguls::Moguls( int course )
{
    m_place = std::clamp( course, 0, mogulPlaces() - 1 );
    m_spec = mogulCourses()[m_place];
    m_alpha = m_spec.m_slope * DegToRad;
    m_s0 = 12.0f;
    // The air jumps a quarter down and a quarter from the bottom, their lips on a bump's place in the rhythm.
    for ( int k = 0; k < 2; ++k )
    {
        const float want = ( k == 0 ? m_spec.m_airTop : m_spec.m_airBot ) * m_spec.m_length;
        m_air[k] = m_s0 + std::round( ( want - m_s0 ) / spacing() ) * spacing();
    }
    buildLine();
}

Moguls::Moguls( SportContextS &c, int place ) : Moguls( place )
{
    m_resort = &resortByKey( m_spec.m_resort );
    m_light = resortLight( *m_resort, weatherOf( c, m_spec.m_light ) );
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );
    // The bumps must read: the floodlights and the overcast sky light them from the side, as low as the sun's.
    if ( m_light.m_night > 0.5f || m_light.m_clouds > 0.9f )
    {
        m_light.m_sunDir = { -0.25f, 0.55f, 0.80f };
        m_light.m_sunColor = m_light.m_sunColor * ( m_light.m_night > 0.5f ? 1.0f : 1.7f );
    }
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_launch.m_difficulty >= 0 ? c.m_launch.m_difficulty : c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_eventMode = c.m_event;
    m_final = c.m_event && c.m_quick == 2;
    m_graphics = c.m_settings.m_graphics;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    m_drill = c.m_drill;
    if ( m_drill ) m_players = 1;
    m_humanCtl = !m_demo;
    m_assistAbsorb = assist( c, AssistE::BALANCE );
    m_assistLand = assist( c, AssistE::LAND );
    m_tutorialOn = c.m_tutorial && !m_eventMode && m_players == 1;
    m_plan = std::clamp( static_cast<int>( c.m_settings.stat( "moguls_plan" ) ), 0, static_cast<int>( mogulPlans().size() ) - 1 );
    if ( c.m_settings.stat( "moguls_plan_set" ) < 0.5f ) m_plan = 1;
    if ( m_demo ) m_plan = static_cast<int>( mogulPlans().size() ) - 1;
    m_rng = Rng( 2718u + static_cast<unsigned>( GetTime() * 1000.0 ) * ( m_demo ? 0u : 1u ) + m_place * 5u );
    if ( c.m_weatherSeed ) m_rng = Rng( c.m_weatherSeed + m_place * 5u );   // a day's challenge: the same field
    buildMeshes( c.m_settings.m_graphics );
    m_body.load();
    newEvent();
}

Moguls::~Moguls()
{
    for ( Mesh &m : m_course ) UnloadMesh( m );
    for ( Mesh *m : { &m_sides, &m_far, &m_props, &m_lamps, &m_marks, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_body.unload();
}

void Moguls::dress( int human )
{
    // Player one in the look chosen (or red), player two in blue; the mogul skiers' knees in a lighter colour, so
    // the judges (and the player) see them work.
    const Color main = human == 0 ? Color{ 214, 34, 46, 255 } : Color{ 30, 92, 214, 255 };
    m_outfit.m_suitA = main;
    m_outfit.m_suitB = { 250, 250, 250, 255 };
    m_outfit.m_suitC = scaleColor( main, 0.6f );
    m_outfit.m_helmet = human == 0 ? Color{ 30, 30, 36, 255 } : Color{ 240, 240, 244, 255 };
    m_outfit.m_skis = { 236, 236, 240, 255 };
    m_outfit.m_female = m_female;
    m_outfit.m_alpine = true;
}

float mogulComputerPoints( const FsAthleteS &a, int round, Rng &rng, std::string &what, float paceTime )
{
    // The turns by the athlete's level, the jumps it has (the best a cork 720 and a back full),
    // its pace; now and then a big error.
    static const MogulTrickE pairs[5][2] = { { MogulTrickE::SPREAD, MogulTrickE::IRON_CROSS },
                                             { MogulTrickE::HELI, MogulTrickE::TWISTER },
                                             { MogulTrickE::HELI, MogulTrickE::BACK_TUCK },
                                             { MogulTrickE::CORK, MogulTrickE::BACK_TUCK },
                                             { MogulTrickE::CORK, MogulTrickE::BACK_FULL } };
    const int   tier = std::clamp( static_cast<int>( ( a.m_level - 0.60f ) / 0.09f ), 0, 4 );
    MogulScoreS s;
    const float turns = 40.0f + 14.0f * a.m_level;
    for ( float &m : s.m_turnMarks ) m = clampf( std::round( ( turns / 3.0f + 0.4f * rng.normal() ) * 10.0f ) / 10.0f, 0.0f, 20.0f );
    for ( int k = 0; k < 2; ++k )
    {
        s.m_trick[k] = pairs[tier][k];
        const float q = 7.0f + 2.4f * a.m_level + 0.5f * rng.normal();
        for ( int j = 0; j < 2; ++j ) s.m_airMarks[j][k] = clampf( q + 0.2f * rng.normal(), 0.0f, 10.0f );
    }
    float t = paceTime * ( 1.07f - 0.09f * a.m_level ) + 0.4f * rng.normal();
    if ( rng.uniform() < 0.04f + 0.01f * round )
    {
        for ( float &m : s.m_turnMarks ) m = std::max( m - 5.0f, 0.0f );
        t += 4.0f;
    }
    s.m_time = t;
    s.m_timePoints = mogulTimePoints( t, paceTime );
    scoreMoguls( s );
    what = std::string( mogulTrickName( s.m_trick[0] ) ) + " / " + mogulTrickName( s.m_trick[1] );
    return s.m_total;
}

void Moguls::newEvent()
{
    // The Olympic format: the qualification, twenty to final 1, twelve to final 2, six to final 3.
    std::vector<FsRoundS> rounds = { { "Qualifikation", "Qualification", 1, 0 },
                                     { "Finale 1", "Final 1", 1, 20 },
                                     { "Finale 2", "Final 2", 1, 12 },
                                     { "Finale 3", "Final 3", 1, 6 } };
    if ( m_final ) rounds = { { "Finale", "Final", 1, 0 } };
    const float paceTime = pace();
    m_event.start( rounds, 24, m_players, m_female, m_difficulty, static_cast<unsigned>( m_rng.next() ),
                   [paceTime]( const FsAthleteS &a, int round, Rng &rng, std::string &what )
                   { return mogulComputerPoints( a, round, rng, what, paceTime ); } );
    toStart();
}

void Moguls::toStart()
{
    m_phase = PhaseE::START;
    m_phaseTime = 0.0f;
    m_human = std::max( m_event.humanUp(), 0 );
    m_runRound = m_event.round();
    dress( m_human );
    const int me = m_event.athleteOf( m_human );   // the announcer: the start number and the nation
    if ( me >= 0 && me < static_cast<int>( m_event.field().size() ) ) commentary().startNumber( me + 1, m_event.field()[me].m_nation );
    m_s = -1.2f;
    m_z = m_line;
    m_vz = 0.0f;
    m_v = 0.0f;
    m_flex = 0.0f;
    m_leg = LegLong;
    m_hip = bumpAt( m_s, m_z ) + LegLong;
    m_groundPrev = bumpAt( m_s, m_z );
    m_hipV = 0.0f;
    m_airborne = false;
    m_airClock = 0.0f;
    m_jumpOn = -1;
    m_held = false;
    m_releaseAt = -10.0f;
    m_time = 0.0f;
    m_impact = 0.0f;
    m_unrest = 0.0f;
    m_bump = 0;
    m_bumpAgree = m_bumpTime = m_bumpV2 = 0.0f;
    m_rhythmSum = m_quietSum = m_lineSum = m_lineTime = 0.0f;
    m_beat = 0.0f;
    m_beatShown = -1.0f;
    m_run = MogulRunS{};
    m_trick = MogulTrickE::NONE;
    m_trickAt = -1.0f;
    m_grabEnd = -1.0f;
    m_slide = 0.0f;
    m_fallClock = -1.0f;
    m_cheerT = -9.0f;
    m_body.tumble().stop();
    m_body.cheer().stop();
    m_stumbleCool = 0.0f;
    m_turnYaw = 0.0f;
    m_newBest = false;
    m_camCut = true;
    m_planTrick[0] = mogulPlans()[m_plan].m_top;
    m_planTrick[1] = mogulPlans()[m_plan].m_bottom;
    m_pairLag.assign( 256, 0.0f );
    m_pairState.assign( 256, 0 );
    m_flow = m_assistAbsorb ? 0.7f : 0.5f;
    m_streak = 0;
    m_verdict = CueVerdictE::NONE;
    m_verdictAge = 9.0f;
    m_popTapQ = -1.0f;
    m_landTapped = false;
    m_landPenalty = 0.0f;
    m_landGrace = 0.0f;
    m_beatAge = 9.0f;
    m_chase.reset();
}

float Moguls::trickProgress() const
{
    if ( m_trick == MogulTrickE::NONE || m_trickAt < 0.0f ) return 0.0f;
    return clampf( ( m_airClock - m_trickAt ) / mogulTrickTime( m_trick ), 0.0f, 1.0f );
}

void Moguls::step( float flex, float steer, float push, bool press, bool held, Vector2 dir )
{
    (void)press;   // the tricks are the plan's: no press or direction in the air
    (void)dir;
    if ( m_phase == PhaseE::START || m_phase == PhaseE::RESULT ) return;
    const float L = m_spec.m_length;
    // The action's release (the computer's pop at a lip).
    if ( m_held && !held ) m_releaseAt = m_time;
    m_held = held;
    if ( m_humanCtl ) updatePairs();
    if ( m_landGrace > 0.0f )
    {
        m_landGrace -= Step;
        if ( m_landGrace <= 0.0f ) m_run.m_landError[m_landK] += m_landTapped ? m_landPenalty : 24.0f;
    }
    // Speed along: the line's own speed, a little more with the stick forward; slowing after the finish, sliding
    // after a fall.
    static const float cruise[3] = { 8.2f, 9.3f, 10.0f };
    if ( m_phase == PhaseE::RUN )
    {
        m_time += Step;
        // The beat's flow is the speed: tap by tap, a skier in the beat runs a few per cent faster.
        const float flow = m_humanCtl ? 0.965f + 0.07f * m_flow : 1.0f;
        const float want = cruise[std::clamp( m_difficulty, 0, 2 )] * ( 1.0f + 0.08f * clampf( push, -1.0f, 1.0f ) ) * flow * ( m_female ? 0.94f : 1.0f );
        m_v = approach( m_v, want, m_v < want ? 1.1f : 0.6f, Step );
    }
    else if ( m_phase == PhaseE::FINISH )
        m_v = std::max( m_v - 3.2f * Step, 0.0f );
    else if ( m_phase == PhaseE::FALLEN )
    {
        m_v = std::max( m_v - 6.0f * Step, 0.0f );
        m_slide = approach( m_slide, m_phaseTime < 1.3f ? 1.0f : 0.0f, 6.0f, Step );
        if ( m_phaseTime > 1.8f )
        {
            m_phase = PhaseE::RUN;
            m_phaseTime = 0.0f;
            m_v = std::max( m_v, 3.0f );
            m_slide = 0.0f;
        }
    }
    const float sBefore = m_s;
    m_s += m_v * Step;
    // The zipper line: the stick holds the skier on it against the bumps' pushes.
    m_vz += ( 2.6f * steer - 3.0f * m_vz ) * Step;
    m_z += m_vz * Step;
    m_z = clampf( m_z, -HalfWidth + 1.0f, HalfWidth - 1.0f );
    m_lineWant = approach( m_lineWant, steer, 8.0f, Step );

    // The legs. Held (or the trigger pressed), the knees are soft: they give to the snow rising under the boots,
    // down to their shortest, but do not push down - held on into a trough, the skis lift off. Let go, the legs
    // extend: they follow the snow falling away, up to their longest, stand up slowly where there is room, and are
    // stiff against the snow rising - it throws the hips up. Supported, the hips keep their motion, damped: a quiet
    // upper body is the knees doing all the work.
    const float gn = Gravity * std::cos( angleAt( m_s ) );
    m_flex = approach( m_flex, m_phase == PhaseE::FALLEN ? 0.6f : flex, 30.0f, Step );
    const bool  soft = m_flex > 0.5f;
    const float ground = bumpAt( m_s, m_z );
    const float groundV = ( ground - m_groundPrev ) / Step;
    m_groundPrev = ground;
    const bool wasAir = m_airborne;
    // The air jumps' lips: the pop by the release a moment before, the hips' speed off the ramp.
    int lip = -1;
    for ( int k = 0; k < 2; ++k )
        if ( sBefore < m_air[k] && m_s >= m_air[k] && m_phase == PhaseE::RUN ) lip = k;
    if ( lip >= 0 )
    {
        // A human's pop is his tap at the ring; the computer lets go of the knees a moment before the lip.
        const float since = m_time - m_releaseAt;
        if ( m_humanCtl )
            m_popQ = std::max( m_popTapQ, 0.0f );
        else
            m_popQ = held || since > 0.4f ? 0.0f : popQuality( -since - PopBest, m_difficulty );
        m_popTapQ = -1.0f;
        m_hipV = m_v * ( 2.0f * KickerHeight / KickerRun ) * 0.92f + PopBoost * m_popQ;
        m_takeoffV = m_hipV;
        m_hip = ground + m_leg;
        m_airborne = true;
        m_airClock = 0.0f;
        m_jumpOn = lip;
        // The trick is the one picked before the run; it starts at the lip by itself.
        m_trick = m_planTrick[lip];
        m_trickAt = 0.0f;
        m_trickHeld = false;
        m_trickSide = lip == 0 ? 1.0f : -1.0f;
        m_grabEnd = m_trick == MogulTrickE::IRON_CROSS ? 0.55f : -1.0f;
        m_landTapped = false;
        m_landPenalty = 0.0f;
    }
    else if ( !m_airborne )
    {
        // The skier keeps the hips at a height over the bumps' mean, smoothly (a soft spring, damped); what the legs
        // cannot give or reach moves the hips.
        const float base = mound() * 0.5f * fieldAt( m_s ) + 0.5f * ( LegShort + LegLong );
        m_hipV += ( 25.0f * ( base - m_hip ) - 7.0f * m_hipV ) * Step;
        float h = m_hip + m_hipV * Step;
        if ( soft )
        {
            if ( h - ground < LegShort )
            {
                // Bottomed out: the snow pushes the hips.
                h = ground + LegShort;
                m_hipV = std::max( m_hipV, groundV );
            }
            // Soft knees still keep the skis pressed a little: they reach down slowly.
            if ( h - ground > m_leg + 1.5f * Step + 0.003f )
            {
                m_airborne = true;
                m_airClock = 0.0f;
            }
            else
                m_leg = std::max( h - ground, LegShort );
        }
        else if ( h - ground < m_leg )
        {
            // Stiff legs: the snow coming up (or the hips settling) into them, they give a quarter, the hips the rest.
            const float rise = m_leg - ( h - ground );
            h += 0.75f * rise;
            m_leg = std::max( h - ground, LegShort );
            h = ground + m_leg;
            m_hipV = std::max( m_hipV, ( h - m_hip ) / Step );
        }
        else if ( h - ground <= LegLong )
            m_leg = h - ground;
        else
        {
            m_airborne = true;
            m_airClock = 0.0f;
        }
        m_hip = h;
    }
    else
    {
        // Flying: the hips fall; the legs reach down let go, are drawn up held; the skis meet the snow.
        m_hipV -= gn * Step;
        m_hip += m_hipV * Step;
        m_leg = soft ? std::max( LegShort, m_leg - 2.5f * Step ) : std::min( LegLong, m_leg + 4.0f * Step );
        if ( m_hip - m_leg <= ground )
        {
            const float into = groundV - m_hipV;
            m_airborne = false;
            m_hip = ground + m_leg;
            m_impact = std::max( m_impact, clampf( into / 6.0f, 0.0f, 1.0f ) );
            m_unrest += std::max( into, 0.0f ) * ( soft ? 0.12f : 0.35f );
            // Soft knees take the landing; stiff legs pass it on to the hips.
            m_hipV = soft ? m_hipV + 0.25f * into : groundV;
            if ( m_jumpOn >= 0 )
            {
                // The air jump lands: what of the trick is missing.
                float       missing = 0.0f;
                const float p = trickProgress();
                switch ( m_trick )
                {
                case MogulTrickE::HELI:
                case MogulTrickE::BACK_TUCK: missing = ( 1.0f - p ) * 360.0f; break;
                case MogulTrickE::CORK: missing = ( 1.0f - p ) * 720.0f; break;
                case MogulTrickE::BACK_FULL: missing = ( 1.0f - p ) * 540.0f; break;
                case MogulTrickE::IRON_CROSS: missing = m_grabEnd < 0.0f || m_airClock - m_grabEnd < 0.12f ? 45.0f : 0.0f; break;
                case MogulTrickE::TWISTER:
                case MogulTrickE::SPREAD: missing = ( 1.0f - p ) * 120.0f; break;
                default: break;
                }
                // The landing's ring: a tap in time sticks it; a late one or none leaves it ragged (a tap just after the
                // touchdown still counts: the penalty is added when that moment is over).
                const int  jumpK = std::clamp( m_jumpOn, 0, 1 );
                const bool wait = m_humanCtl && !m_assistLand && !m_landTapped;
                if ( m_humanCtl && !m_assistLand && m_landTapped ) missing += m_landPenalty;
                landJump( missing );
                if ( wait && !m_run.m_airFall[jumpK] )
                {
                    m_landGrace = 0.30f;
                    m_landK = jumpK;
                }
                m_jumpOn = -1;
                // The landing is the jump's (the air judges'): the bump it lands on is not one of the turns'.
                m_stumbleCool = 0.7f;
                m_bumpAgree = m_bumpTime = m_bumpV2 = 0.0f;
                m_skipBump = true;
            }
            else if ( m_airClock > 0.12f && m_airGap > 0.08f )
                ++m_run.m_bucks;
        }
    }
    if ( m_airborne )
    {
        m_airClock += Step;
        m_airGap = std::max( m_airGap, m_hip - m_leg - ground );
    }
    else
        m_airGap = 0.0f;
    if ( wasAir && !m_airborne ) m_landedNow = m_landedNow || m_impact > 0.3f;

    // The trick runs by itself from the lip (the iron cross lets go of its grab after a while).

    // The bumps: each judged at its crest - the knees up from the trough to the crest, the hips quiet, the line.
    const float p = phaseAt( m_s );
    if ( m_phase == PhaseE::RUN && p >= 0.0f && m_jumpOn < 0 )
    {
        // The knees with the bump, within a few hundredths either way (wider on the easy level).
        static const float tolerance[3] = { 0.06f, 0.045f, 0.03f };
        const float        d = tolerance[std::clamp( m_difficulty, 0, 2 )] * m_v / spacing();
        auto               should = []( float q ) { q -= std::floor( q ); return q >= 0.44f && q <= 0.94f; };
        const bool         knees = flex > 0.5f;
        m_bumpAgree += should( p ) == knees || should( p + d ) == knees || should( p - d ) == knees ? Step : 0.0f;
        m_bumpTime += Step;
        m_bumpV2 += m_hipV * m_hipV * Step;
        const float pb = phaseAt( sBefore );
        if ( pb > 0.8f && p < 0.2f && m_bumpTime > 0.15f )
        {
            const float agree = m_bumpAgree / m_bumpTime, rms = std::sqrt( m_bumpV2 / m_bumpTime );
            if ( !m_skipBump )
            {
                m_rhythmSum += agree;
                m_quietSum += rms;
                ++m_bump;
            }
            m_skipBump = false;
            m_beat = agree;
            m_beatShown = 0.0f;
            // Each bump turns the skis the other way; a badly taken one throws the skier off the line.
            const float side = ( m_bump % 2 == 0 ? 1.0f : -1.0f ) * 0.06f + m_rng.range( -1.0f, 1.0f ) * ( 0.07f + 0.45f * ( 1.0f - agree ) );
            m_vz += side;
            m_bumpAgree = m_bumpTime = m_bumpV2 = 0.0f;
        }
    }
    if ( m_phase == PhaseE::RUN && m_s > 8.0f && m_s < L )
    {
        m_lineSum += std::fabs( m_z - m_line ) * Step;
        m_lineTime += Step;
    }
    // The hips' unrest; far too much is a big error (a stumble: speed and line lost).
    m_unrest = approach( m_unrest, std::fabs( m_hipV ), 5.0f, Step );
    m_stumbleCool = std::max( m_stumbleCool - Step, 0.0f );
    if ( m_phase == PhaseE::RUN && m_unrest > 3.6f && m_stumbleCool <= 0.0f && !m_airborne )
    {
        ++m_run.m_stumbles;
        m_v *= 0.75f;
        m_vz += m_rng.range( -0.8f, 0.8f );
        m_unrest = 1.5f;
        m_stumbleCool = 1.2f;
    }
    m_impact = approach( m_impact, 0.0f, 4.0f, Step );
    // The skis turn on every bump: across one way to its crest, the other way to the next.
    const float turnPhase = ( m_s - m_s0 ) / spacing();
    const float turnWant = m_phase == PhaseE::RUN && !m_airborne ? 0.38f * std::sin( Pi * turnPhase ) * clampf( fieldAt( m_s ) * 1.5f, 0.0f, 1.0f ) : 0.0f;
    m_turnYaw = approach( m_turnYaw, turnWant, 20.0f, Step );

    // Over the line: the clock stops.
    if ( m_phase == PhaseE::RUN && m_s >= L )
    {
        m_phase = PhaseE::FINISH;
        m_phaseTime = 0.0f;
        m_run.m_finished = true;
        m_run.m_time = m_time;
        m_run.m_bumps = m_bump;
        m_run.m_rhythm = m_bump > 0 ? m_rhythmSum / m_bump : 0.0f;
        m_run.m_quiet = m_bump > 0 ? m_quietSum / m_bump : 3.0f;
        m_run.m_line = m_lineTime > 0.0f ? m_lineSum / m_lineTime : 1.0f;
        judge();
    }
}

void Moguls::landJump( float missing )
{
    const int k = std::clamp( m_jumpOn, 0, 1 );
    m_run.m_trick[k] = m_trick;
    m_run.m_airTime[k] = m_airClock;
    m_run.m_pop[k] = m_popQ;
    m_run.m_landError[k] = missing;
    m_landedNow = true;
    if ( missing > 60.0f || tumbleForcedAt() >= 0.0f )   // (COLDGOLD_FALL: down at every landing)
    {
        // Short of the rotation: down.
        m_run.m_airFall[k] = true;
        ++m_run.m_falls;
        m_phase = PhaseE::FALLEN;
        m_phaseTime = 0.0f;
        m_slide = 1.0f;
        m_impact = 1.0f;
        return;
    }
    m_impact = std::max( m_impact, 0.5f + missing / 120.0f );
    m_vz += m_rng.range( -1.0f, 1.0f ) * missing / 120.0f;
}

void Moguls::judge()
{
    m_score = judgeMoguls( m_run, pace(), m_rng );
    m_judged = true;
}

void Moguls::autopilot( float &flex, float &steer, float &push, bool &press, bool &held, Vector2 &dir ) const
{
    flex = 0.0f;
    steer = clampf( -( m_z - m_line ) * 2.4f - m_vz * 0.8f, -1.0f, 1.0f );
    push = 0.4f;
    press = false;
    held = false;
    dir = { 0.0f, 0.0f };
    if ( m_phase != PhaseE::RUN ) return;
    // The air jumps: the knees up on the ramp, let go a moment before the lip.
    for ( float a : m_air )
        if ( m_s > a - KickerRun - 0.8f && m_s < a )
        {
            held = ( a - m_s ) / std::max( m_v, 1.0f ) > -PopBest + 0.004f;
            flex = held ? 1.0f : 0.0f;
            return;
        }
    if ( m_airborne && m_jumpOn >= 0 )
    {
        // The trick runs by itself; the knees are up for the trick's start and again for the snow.
        const bool trick = m_airClock - m_trickAt < 0.3f;
        const bool snow = m_hipV < 0.0f && m_hip - m_leg - bumpAt( m_s + m_v * 0.12f, m_z ) < 0.6f;
        held = trick || snow;
        flex = held ? 1.0f : 0.0f;
        return;
    }
    // The bumps: the knees up from just before the trough to just before the crest.
    const float p = phaseAt( m_s + m_v * ( 0.02f - lagAt( m_s ) ) );
    held = p >= 0.47f && p <= 0.97f;
    flex = held ? 1.0f : 0.0f;
}

float Moguls::pairBeat( int q ) const
{
    // The knees go up at 0.47 of the pair's first bump (see autopilot()).
    return m_s0 + ( 2.0f * static_cast<float>( q ) + 0.47f ) * spacing();
}

float Moguls::lagAt( float s ) const
{
    if ( !m_humanCtl ) return m_autoLag;
    if ( m_assistAbsorb ) return 0.0f;
    const int q = static_cast<int>( std::floor( ( s - m_s0 ) / ( 2.0f * spacing() ) ) );
    if ( q < 0 || q >= static_cast<int>( m_pairLag.size() ) ) return 0.0f;
    return m_pairLag[static_cast<size_t>( q )];
}

void Moguls::updatePairs()
{
    // A pair that went by without a tap: its knees are a half bump out of step.
    if ( m_assistAbsorb || m_phase != PhaseE::RUN ) return;
    const int q0 = std::max( static_cast<int>( std::floor( ( m_s - m_s0 ) / ( 2.0f * spacing() ) ) ) - 1, 0 );
    for ( int q = q0; q < q0 + 2 && q < static_cast<int>( m_pairState.size() ); ++q )
    {
        if ( m_pairState[static_cast<size_t>( q )] != 0 || phaseAt( pairBeat( q ) + 0.1f ) < 0.0f ) continue;
        if ( m_s > pairBeat( q ) + 0.30f * std::max( m_v, 4.0f ) )
        {
            m_pairState[static_cast<size_t>( q )] = 2;
            m_pairLag[static_cast<size_t>( q )] = 0.18f;
            m_flow = 0.6f * m_flow;
            m_streak = 0;
            m_verdict = CueVerdictE::LATE;
            m_verdictAge = 0.0f;
        }
    }
}

float Moguls::untilLand() const
{
    // The hips fall on from now (the legs as long as they are) until the boots meet the snow ahead.
    const float gn = Gravity * std::cos( angleAt( m_s ) );
    float       hip = m_hip, hv = m_hipV;
    for ( float t = 0.0f; t < 2.0f; t += 0.01f )
    {
        hv -= gn * 0.01f;
        hip += hv * 0.01f;
        if ( hv < 0.0f && hip - m_leg <= bumpAt( m_s + m_v * t, m_z ) ) return t;
    }
    return 2.0f;
}

Moguls::CueNowS Moguls::cueNow() const
{
    // Which ring is up: a jump's lip when one is close, the landing in the air after it, else the next pair of bumps.
    CueNowS r;
    if ( m_phase != PhaseE::RUN ) return r;
    if ( m_landGrace > 0.0f && !m_landTapped )
    {
        r.m_kind = 3;
        r.m_until = -( 0.30f - m_landGrace );
        r.m_id = m_landK;
        return r;
    }
    if ( m_airborne && m_jumpOn >= 0 )
    {
        if ( !m_landTapped && m_airClock > 0.2f )
        {
            r.m_kind = 3;
            r.m_until = untilLand();
            r.m_id = m_jumpOn;
        }
        return r;
    }
    for ( int k = 0; k < 2; ++k )
    {
        const float ahead = ( m_air[k] - m_s ) / std::max( m_v, 4.0f );
        if ( ahead > -0.05f && ahead < 1.6f )
        {
            if ( m_popTapQ < 0.0f )
            {
                r.m_kind = 2;
                r.m_until = ahead + PopBest;
                r.m_id = k;
                r.m_s = m_air[k];
            }
            return r;
        }
    }
    if ( m_assistAbsorb ) return r;
    const int q0 = std::max( static_cast<int>( std::floor( ( m_s - m_s0 ) / ( 2.0f * spacing() ) ) ) - 1, 0 );
    for ( int q = q0; q < q0 + 3 && q < static_cast<int>( m_pairState.size() ); ++q )
    {
        if ( phaseAt( pairBeat( q ) + 0.1f ) < 0.0f || phaseAt( pairBeat( q ) + 2.0f * spacing() - 0.1f ) < 0.0f ) continue;
        if ( m_pairState[static_cast<size_t>( q )] != 0 ) continue;
        const float until = ( pairBeat( q ) - m_s ) / std::max( m_v, 4.0f );
        if ( until < -0.3f ) continue;
        r.m_kind = 1;
        r.m_until = until;
        r.m_id = q;
        r.m_s = pairBeat( q );
        return r;
    }
    return r;
}

void Moguls::tap()
{
    // A tap: the ring that is up takes it, judged by how near its closing the tap came.
    const CueNowS     r = cueNow();
    const CueWindowS  win = cueWindow( m_difficulty );
    if ( r.m_kind == 0 || r.m_until > win.m_open + ( r.m_kind == 1 ? 0.0f : 0.0f ) ) return;
    const CueVerdictE v = cueJudge( r.m_until, win );
    m_verdict = v;
    m_verdictAge = 0.0f;
    const bool ok = v == CueVerdictE::PERFECT || v == CueVerdictE::GOOD;
    m_streak = ok ? m_streak + 1 : 0;
    if ( r.m_kind == 1 )
    {
        // The knees follow the tap a little: a perfect one is on the beat, a good one a few hundredths out.
        float lag = 0.0f;
        if ( v == CueVerdictE::GOOD ) lag = 0.18f * -r.m_until;
        if ( v == CueVerdictE::EARLY || v == CueVerdictE::LATE ) lag = clampf( 0.2f * -r.m_until, -0.07f, 0.07f );
        m_pairLag[static_cast<size_t>( r.m_id )] = lag;
        m_pairState[static_cast<size_t>( r.m_id )] = 1;
        m_flow = 0.6f * m_flow + 0.4f * ( v == CueVerdictE::PERFECT ? 1.0f : v == CueVerdictE::GOOD ? 0.65f : 0.3f );
        m_beatAge = 0.0f;
    }
    else if ( r.m_kind == 2 )
        m_popTapQ = popQuality( r.m_until, m_difficulty );
    else
    {
        m_landTapped = true;
        m_landPenalty = v == CueVerdictE::PERFECT ? 0.0f : v == CueVerdictE::GOOD ? 6.0f : 18.0f;
    }
}

DrillTryS judgeMogulsDrill( int bumps, float rhythmSum, float quietSum, int stumbles, bool fell )
{
    // The share of the time the knees were where the bump asked them, within the judges' margin: knees that never go
    // up are right about seven tenths of the time all the same, so that is where the scale starts.
    const float rhythm = bumps > 0 ? rhythmSum / static_cast<float>( bumps ) : 0.0f;
    const float quiet = bumps > 0 ? quietSum / static_cast<float>( bumps ) : 3.0f;
    const float score = clampf( ( rhythm - 0.70f ) / 0.30f, 0.0f, 1.0f );
    DrillTryS   t;
    t.m_value = 100.0f * score;
    t.m_quality = score;
    t.m_perfect = score >= 0.80f && stumbles == 0 && !fell;
    t.m_text = std::string( L( "Takt ", "Beat " ) ) + number( 100.0f * score, 0 ) + " %  \xC2\xB7  " +
               ( fell ? std::string( L( "gest\xC3\xBCrzt", "fell" ) )
                      : stumbles > 0 ? std::to_string( stumbles ) + L( " Stolperer", " stumbles" )
                                     : std::string( L( "H\xC3\xBC" "ften ", "hips " ) ) + number( quiet, 1 ) + " m/s" );
    return t;
}

DrillTryS Moguls::simulateDrill( int course, float lag, bool idle )
{
    Moguls m( course );
    m.m_rng = Rng( 21u );
    m.m_autoLag = lag;
    m.m_demo = true;
    m.m_difficulty = 1;
    m.m_plan = static_cast<int>( mogulPlans().size() ) - 1;
    m.toStart();
    m.m_phase = PhaseE::RUN;
    m.m_v = 2.5f;
    for ( int i = 0; i < 240 * 30 && m.m_phase == PhaseE::RUN && m.m_bump < MogulDrillBumps; ++i )
    {
        float   flex = 0.0f, steer = 0.0f, push = 0.0f;
        bool    press = false, held = false;
        Vector2 dir{};
        m.autopilot( flex, steer, push, press, held, dir );
        if ( idle ) flex = 0.0f, held = false;
        m.step( flex, steer, push, press, held, dir );
        m.m_phaseTime += Step;
    }
    return judgeMogulsDrill( m.m_bump, m.m_rhythmSum, m.m_quietSum, m.m_run.m_stumbles, m.m_phase == PhaseE::FALLEN );
}

MogulRunS Moguls::simulate( int course, unsigned seed, float lag )
{
    Moguls m( course );
    m.m_rng = Rng( seed );
    m.m_autoLag = lag;
    m.m_demo = true;
    m.m_difficulty = 2;
    m.m_plan = static_cast<int>( mogulPlans().size() ) - 1;
    m.toStart();
    m.m_phase = PhaseE::RUN;
    m.m_v = 2.0f;
    for ( int i = 0; i < 240 * 80 && m.m_phase != PhaseE::FINISH; ++i )
    {
        float   flex = 0.0f, steer = 0.0f, push = 0.0f;
        bool    press = false, held = false;
        Vector2 dir{};
        m.autopilot( flex, steer, push, press, held, dir );
        m.step( flex, steer, push, press, held, dir );
        m.m_phaseTime += Step;
    }
    return m.m_run;
}

MogulRunS Moguls::simulateHuman( int course, const MogulHumanS &h, int difficulty, unsigned seed )
{
    // The frame's hands: the computer's knees and line, the pop and the landing and each pair's beat decided by taps at
    // the rings, a little off (each tap its own error up to h.m_err, either way).
    Moguls m( course );
    m.m_rng = Rng( seed );
    m.m_humanCtl = true;
    m.m_assistAbsorb = h.m_assistAbsorb;
    m.m_assistLand = h.m_assistLand;
    m.m_difficulty = std::clamp( difficulty, 0, 2 );
    m.m_plan = std::clamp( h.m_plan, 0, static_cast<int>( mogulPlans().size() ) - 1 );
    m.toStart();
    m.m_phase = PhaseE::RUN;
    m.m_v = 2.0f;
    int   lastKind = 0, lastId = -1;
    float err = 0.0f;
    for ( int i = 0; i < 240 * 80 && m.m_phase != PhaseE::FINISH; ++i )
    {
        if ( h.m_plays )
        {
            const CueNowS r = m.cueNow();
            if ( r.m_kind != lastKind || r.m_id != lastId )
            {
                lastKind = r.m_kind;
                lastId = r.m_id;
                err = h.m_err * ( 2.0f * m.m_rng.uniform() - 1.0f );   // this ring's tap: late by this much (early below 0)
            }
            if ( r.m_kind != 0 && r.m_until <= -err ) m.tap();
        }
        float   flex = 0.0f, steer = 0.0f, push = 0.0f;
        bool    press = false, held = false;
        Vector2 dir{};
        m.autopilot( flex, steer, push, press, held, dir );
        m.step( flex, steer, push, false, held, dir );
        m.m_phaseTime += Step;
        m.m_verdictAge += Step;
        if ( m.m_phase == PhaseE::FALLEN && m.m_phaseTime > 3.0f ) break;
    }
    return m.m_run;
}

// ---------------------------------------------------------------------------------------------------------------------
// The body, the frame, the camera.

SkierPoseS Moguls::pose() const
{
    // The skier's frame: on the mean slope under the skier, its up the slope's normal, forward down the fall line.
    const float crouch = clampf( ( LegLong - m_leg ) / ( LegLong - LegShort ), 0.0f, 1.0f );
    SkierPoseS  p = skiingPose( 0.0f );
    if ( m_phase == PhaseE::FALLEN && m_slide > 0.05f )
    {
        // Down on the side, sliding, the hands in the snow.
        p.m_pelvis = { 0.0f, 0.24f, -0.45f };
        p.m_lean = -0.9f;
        p.m_side = 0.6f;
        p.m_nod = 0.4f;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            p.m_foot[s] = { sg * 0.16f, 0.22f, 0.35f };
            p.m_knee[s] = { sg * 0.2f, 1.0f, 0.3f };
            p.m_skiFwd[s] = { sg * 0.25f, 0.2f, 1.0f };
            p.m_hand[s] = { sg * 0.60f, 0.08f, -0.55f };
            p.m_pole[s] = { sg * 0.9f, 0.0f, -1.2f };
        }
        p = mixPose( skiingPose( 0.4f ), p, m_slide );
        p.m_fist = 1.0f;
        return p;
    }
    if ( m_phase == PhaseE::START )
    {
        // In the gate: a little down, the hands on the poles planted beside the boots, ready.
        p = skiingPose( 0.35f + 0.03f * std::sin( m_clock * 1.7f ) );
        p.m_fist = 1.0f;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            p.m_hand[s] = { sg * 0.42f, 1.02f, 0.30f };
            p.m_pole[s] = { sg * 0.50f, 0.0f, 0.42f };
        }
        return p;
    }
    // The legs: the boots together on the snow (or hanging below the hips in the air).
    const float yaw = m_turnYaw;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        // Model x is left: across the world it is minus z.
        const float zFoot = m_z - sg * FeetApart;
        const float g = m_airborne ? m_hip - m_leg : bumpAt( m_s, zFoot );
        const float e = 0.25f;
        const float slope = m_airborne ? -0.15f : ( bumpAt( m_s + e, zFoot ) - bumpAt( m_s - e, zFoot ) ) / ( 2.0f * e );
        const Vector3 at = { sg * FeetApart * std::cos( yaw ), g + 0.095f, -sg * FeetApart * std::sin( yaw ) };
        p.m_foot[s] = at;
        p.m_skiFwd[s] = Vector3Normalize( { std::sin( yaw ), slope, std::cos( yaw ) } );
        const float roll = -yaw * 0.45f;
        p.m_skiUp[s] = Vector3Normalize( { std::sin( roll ) * std::cos( yaw ), std::cos( roll ), -std::sin( roll ) * std::sin( yaw ) } );
        p.m_knee[s] = { sg * 0.02f + std::sin( yaw ) * 0.6f, 0.0f, std::cos( yaw ) };
    }
    // The hips over the boots as drawn. The physics' legs run from all but straight in a trough to folded on a crest;
    // a moguls skier's are never straight: even stretched into a trough the knees stay well bent, and on the bump's
    // face they come up to the chest. So the drawn leg is the physics' one, shortened most where it is longest - the
    // hips ride a little lower than the physics', most in the troughs, and the knees pump hard with every bump.
    const float feetY = 0.5f * ( p.m_foot[0].y + p.m_foot[1].y ) - 0.095f;
    const float leg = lerpf( 0.75f, 0.46f, crouch );
    p.m_pelvis = { -0.10f * m_lineWant, feetY + leg, lerpf( -0.20f, -0.29f, crouch ) };
    // The upper body quiet: the frame's up is the slope's normal, which leans down the hill by the slope's angle, so a
    // chest a little ahead of it stands well forward in the world (about 35 degrees) - the shins pressing the
    // boots, the shoulders over the knees. It leans only a little further as the knees come up to it on a bump's face
    // and gives a little to a hard landing; it never folds over the thighs. So the shoulders ride along level while
    // the legs pump under them. The head up, the eyes some way down the line; the chest down the fall line while the
    // legs turn below it.
    p.m_lean = lerpf( 0.12f, 0.34f, crouch ) + 0.18f * m_impact;
    p.m_nod = -p.m_lean - 0.18f;
    p.m_twist = -0.12f * yaw;
    p.m_side = 0.10f * m_lineWant;
    p.m_fist = 1.0f;
    // (Where the shoulders are: the spine from the hips to the neck, 0.52 m along the lean.)
    const Vector3 chest = p.m_pelvis + Vector3{ 0.0f, std::cos( p.m_lean ), std::sin( p.m_lean ) } * 0.52f;
    // The hands well in front of the body and wide, the elbows bent, as still as the shoulders, the poles trailing
    // back and down. A pole
    // touches every bump, the hands taking turns, each on the inside of the turn the bump starts (the skis swing to
    // the left after the even crests): from the trough the wrist flicks the tip forward, low over the snow, and it
    // touches down just past the crest while the knees come up the face; the skier closes on it, the hand giving back
    // and up a little over it, and once the skis are at the top the tip comes out and swings back. Each step starts
    // where the last one ends: nothing jumps.
    const float u = ( m_s - m_s0 ) / spacing();
    const float touching = m_phase == PhaseE::RUN || m_phase == PhaseE::FINISH ? smooth01( ( fieldAt( m_s ) - 0.4f ) / 0.3f ) : 0.0f;
    for ( int s = 0; s < 2; ++s )
    {
        const float   sg = s == 0 ? 1.0f : -1.0f;
        const Vector3 rest = { sg * 0.30f, chest.y - 0.22f, chest.z + 0.36f };
        const Vector3 trailDir = Vector3Normalize( Vector3{ sg * 0.46f, feetY - 0.1f, -0.55f } - rest );
        // This hand's bump (every other one) and how far the skier is from its crest, in bumps (-1.5 .. 0.5).
        const float w = std::fmod( std::fmod( u - static_cast<float>( s ) + 1.5f, 2.0f ) + 2.0f, 2.0f ) - 1.5f;
        const float crest = m_s - w * spacing();
        constexpr float ahead = 0.65f;   // the tip goes in this far past the crest (m)
        constexpr float reach0 = -0.55f, touch0 = -0.22f, touch1 = -0.08f, back1 = 0.22f;
        const Vector3   planted = { sg * 0.36f, bumpAt( crest + ahead, m_z - sg * 0.36f ), 0.0f };
        auto            tipAt = [&]( float ww ) { return Vector3{ planted.x, planted.y, ahead - ww * spacing() }; };
        // The hand on its pole in the snow: from a little ahead of its place back behind it as the skier closes on
        // the tip, at the pole's length from it.
        auto handOn = [&]( float ww )
        {
            const float   k = clampf( ( ww - touch0 ) / ( touch1 - touch0 ), 0.0f, 1.0f );
            const Vector3 t = tipAt( ww );
            return t + Vector3Normalize( rest + Vector3{ 0.0f, 0.0f, lerpf( 0.08f, -0.14f, k ) } - t ) * PoleReach;
        };
        // A swing never takes the tip through the snow.
        auto above = [&]( Vector3 hand, Vector3 dir )
        {
            const Vector3 tip = hand + dir * PoleReach;
            const float   snow = bumpAt( m_s + tip.z, m_z - tip.x ) + 0.04f;
            if ( tip.y >= snow ) return dir;
            const float   y = clampf( ( snow - hand.y ) / PoleReach, -0.99f, 0.99f );
            Vector3       flat = { dir.x, 0.0f, dir.z };
            flat = Vector3Length( flat ) < 1e-3f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3Normalize( flat );
            return flat * std::sqrt( 1.0f - y * y ) + Vector3{ 0.0f, y, 0.0f };
        };
        Vector3 hand = rest, dir = trailDir;
        if ( w >= reach0 && w < touch0 )
        {
            const float   e = smooth01( ( w - reach0 ) / ( touch0 - reach0 ) );
            const Vector3 h = handOn( touch0 );
            hand = Vector3Lerp( rest, h, e );
            dir = above( hand, Vector3Normalize( Vector3Lerp( trailDir, Vector3Normalize( tipAt( touch0 ) - h ), e ) ) );
        }
        else if ( w >= touch0 && w < touch1 )
        {
            hand = handOn( w );
            dir = Vector3Normalize( tipAt( w ) - hand );
        }
        else if ( w >= touch1 && w < back1 )
        {
            const float   e = smooth01( ( w - touch1 ) / ( back1 - touch1 ) );
            const Vector3 h = handOn( touch1 );
            hand = Vector3Lerp( h, rest, e );
            dir = above( hand, Vector3Normalize( Vector3Lerp( Vector3Normalize( tipAt( touch1 ) - h ), trailDir, e ) ) );
        }
        hand = Vector3Lerp( rest, hand, touching );
        dir = Vector3Normalize( Vector3Lerp( trailDir, dir, touching ) );
        p.m_hand[s] = hand;
        p.m_elbow[s] = { sg * 0.7f, -0.6f, -0.4f };
        p.m_pole[s] = hand + dir * PoleReach;
    }
    // The air jumps' tricks.
    if ( m_airborne && m_jumpOn >= 0 )
    {
        const float pr = trickProgress(), up = std::sin( Pi * pr );
        SkierPoseS  air = p;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            air.m_hand[s] = { sg * 0.50f, m_hip + 0.40f, 0.30f };
            air.m_pole[s] = { sg * 0.70f, m_hip - 0.6f, -0.7f };
        }
        switch ( m_trick )
        {
        case MogulTrickE::SPREAD:
            for ( int s = 0; s < 2; ++s )
            {
                const float sg = s == 0 ? 1.0f : -1.0f;
                air.m_foot[s] = Vector3Lerp( air.m_foot[s], { sg * 0.42f, m_hip - 0.62f, -0.05f }, up );
                air.m_skiFwd[s] = Vector3Normalize( Vector3Lerp( air.m_skiFwd[s], { sg * 0.45f, -0.25f, 1.0f }, up ) );
                air.m_hand[s] = Vector3Lerp( air.m_hand[s], { sg * 0.82f, m_hip + 0.62f, 0.05f }, up );
                air.m_pole[s] = Vector3Lerp( air.m_pole[s], { sg * 1.8f, m_hip + 0.3f, -0.4f }, up );
            }
            break;
        case MogulTrickE::IRON_CROSS:
        {
            // The skis crossed in front of the knees, one hand down at them.
            const float on = m_grabEnd < 0.0f ? smooth01( ( m_airClock - m_trickAt ) / 0.18f ) : 1.0f - smooth01( ( m_airClock - m_grabEnd ) / 0.15f );
            for ( int s = 0; s < 2; ++s )
            {
                const float sg = s == 0 ? 1.0f : -1.0f;
                air.m_foot[s] = Vector3Lerp( air.m_foot[s], { sg * 0.10f, m_hip - 0.50f, -0.22f }, on );
                air.m_skiFwd[s] = Vector3Normalize( Vector3Lerp( air.m_skiFwd[s], { -sg * 0.65f, -0.15f, 1.0f }, on ) );
            }
            air.m_hand[1] = Vector3Lerp( air.m_hand[1], { -0.06f, m_hip - 0.30f, 0.30f }, on );
            air.m_lean += 0.35f * on;
            break;
        }
        case MogulTrickE::BACK_TUCK:
        case MogulTrickE::CORK:
        {
            // Knees to the chest (the cork with a grab), opening for the snow.
            const float on = smooth01( up * 2.0f );
            for ( int s = 0; s < 2; ++s )
            {
                const float sg = s == 0 ? 1.0f : -1.0f;
                air.m_foot[s] = Vector3Lerp( air.m_foot[s], { sg * 0.10f, m_hip - 0.18f, 0.12f }, on );
                air.m_skiFwd[s] = Vector3Normalize( Vector3Lerp( air.m_skiFwd[s], { 0.0f, -0.5f, 0.86f }, on ) );
                air.m_skiUp[s] = Vector3Normalize( Vector3Lerp( air.m_skiUp[s], { 0.0f, 0.86f, 0.5f }, on ) );
                air.m_knee[s] = { sg * 0.1f, 0.5f, 1.0f };
                air.m_hand[s] = Vector3Lerp( air.m_hand[s], { sg * 0.16f, m_hip + 0.05f, 0.34f }, on );
            }
            air.m_lean = lerpf( air.m_lean, 0.95f, on );
            air.m_nod = lerpf( air.m_nod, 0.3f, on );
            break;
        }
        case MogulTrickE::BACK_FULL:
        case MogulTrickE::HELI:
            // Straight and compact: the arms in to turn fast.
            for ( int s = 0; s < 2; ++s )
                air.m_hand[s] = Vector3Lerp( air.m_hand[s], { ( s == 0 ? -0.05f : 0.05f ), m_hip + 0.32f, 0.18f }, smooth01( up * 2.5f ) );
            air.m_lean = lerpf( air.m_lean, 0.15f, smooth01( up * 2.0f ) );
            break;
        case MogulTrickE::TWISTER: air.m_twist = -1.1f * up * m_trickSide; break;
        default: break;
        }
        p = air;
    }
    // Over the line: up, and the arms up for a good run.
    if ( m_phase == PhaseE::FINISH || m_phase == PhaseE::RESULT )
    {
        const float rise = smooth01( m_phaseTime / 1.0f );
        SkierPoseS  stand = skiingPose( 0.2f );
        stand.m_fist = 1.0f;
        if ( m_score.m_total > 60.0f && m_phaseTime > 1.2f )
            for ( int s = 0; s < 2; ++s )
            {
                stand.m_hand[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.36f, 2.0f, 0.12f };
                stand.m_pole[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.8f, 3.2f, 0.3f };
            }
        p = mixPose( p, stand, rise );
    }
    return p;
}

Matrix Moguls::bodyMatrix() const
{
    const float   a = angleAt( m_s );
    const Vector3 f = { std::cos( a ), -std::sin( a ), 0.0f }, u = { std::sin( a ), std::cos( a ), 0.0f };
    Vector3       fw = f;
    // At the finish the skier stops across the slope.
    const float stop = m_phase == PhaseE::FINISH || m_phase == PhaseE::RESULT ? smooth01( m_phaseTime / 1.4f ) * 1.25f : 0.0f;
    fw = Vector3RotateByAxisAngle( fw, u, stop );
    const Vector3 l = Vector3CrossProduct( u, fw );
    const Vector3 o = world( m_s, 0.0f, m_z );
    Matrix        base = MatrixIdentity();
    base.m0 = l.x, base.m1 = l.y, base.m2 = l.z;
    base.m4 = u.x, base.m5 = u.y, base.m6 = u.z;
    base.m8 = fw.x, base.m9 = fw.y, base.m10 = fw.z;
    base.m12 = o.x, base.m13 = o.y, base.m14 = o.z;
    if ( !m_airborne || m_jumpOn < 0 || m_trick == MogulTrickE::NONE ) return base;
    // The trick's turning, about the centre of mass.
    const float pr = smooth01( trickProgress() ), turn = 2.0f * Pi * pr;
    Matrix      r = MatrixIdentity();
    switch ( m_trick )
    {
    case MogulTrickE::HELI: r = MatrixRotate( { 0, 1, 0 }, m_trickSide * turn ); break;
    case MogulTrickE::CORK: r = MatrixRotate( Vector3Normalize( { 0.75f * m_trickSide, 1.0f, -0.25f } ), m_trickSide * 2.0f * turn ); break;
    case MogulTrickE::BACK_TUCK: r = MatrixRotate( { 1, 0, 0 }, -turn ); break;
    case MogulTrickE::BACK_FULL: r = MatrixMultiply( MatrixRotate( { 0, 1, 0 }, m_trickSide * turn ), MatrixRotate( { 1, 0, 0 }, -turn ) ); break;
    case MogulTrickE::TWISTER: r = MatrixRotate( { 0, 1, 0 }, 1.1f * std::sin( Pi * trickProgress() ) * m_trickSide ); break;
    default: break;
    }
    const Vector3 c = m_body.ready() ? m_body.com() : Vector3{ 0.0f, m_hip, 0.0f };
    const Matrix  local = MatrixMultiply( MatrixMultiply( MatrixTranslate( -c.x, -c.y, -c.z ), r ), MatrixTranslate( c.x, c.y, c.z ) );
    return MatrixMultiply( local, base );
}

void Moguls::updateDrill( bool press, float dt )
{
    // The summary waits for a press (the demo presses by itself).
    if ( m_book.m_summary )
    {
        m_book.tick( dt );
        if ( ( press || ( m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
        {
            m_book.restart();
            toStart();
            m_drillJudged = false;
        }
        return;
    }
    // The section over (the tenth bump passed, or down before it): judged once, then the computer skis on while the
    // verdict is shown.
    if ( !m_drillJudged && ( m_bump >= MogulDrillBumps || ( m_phase != PhaseE::START && m_phase != PhaseE::RUN ) ) )
    {
        m_drillJudged = true;
        const DrillTryS t = judgeMogulsDrill( m_bump, m_rhythmSum, m_quietSum, m_run.m_stumbles, m_phase == PhaseE::FALLEN );
        m_book.add( t );
        if ( t.m_perfect && !m_demo ) rumble( 0.0f, 0.4f, 0.12f );
    }
    if ( m_book.tick( dt ) )
    {
        toStart();
        m_drillJudged = false;
    }
}

void Moguls::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    // The hands are the computer's (the line, the knees); the player's taps are the rings'.
    float   flex = 0.0f, steer = 0.0f, push = 0.0f;
    bool    press = in.m_jump.m_action, held = false;
    Vector2 dir = { 0.0f, 0.0f };
    bool    go = press;
    m_verdictAge += dt;
    m_beatAge += dt;
    if ( m_demo )
    {
        autopilot( flex, steer, push, press, held, dir );
        go = ( m_phase == PhaseE::START && m_phaseTime > 1.5f ) ||
             ( m_phase == PhaseE::RESULT && m_phaseTime > 4.5f && ( m_cheerT < -5.0f || m_cheerT > KissCry::Show + 2.5f ) );
    }
    if ( m_drill )
    {
        // A drill goes on by itself: out of the gate after a moment; only its summary waits for a press.
        updateDrill( press, dt );
        go = m_phase == PhaseE::START && !m_book.m_summary && m_phaseTime > 0.9f;
    }
    if ( in.m_camera ) m_view = 1 - m_view;
    switch ( m_phase )
    {
    case PhaseE::START:
        if ( !m_demo && !m_drill )
        {
            // The pair of tricks for the two jumps, from the easy ones to the computer's best.
            const int before = m_plan, count = static_cast<int>( mogulPlans().size() );
            if ( in.m_left ) m_plan = std::max( m_plan - 1, 0 );
            if ( in.m_right ) m_plan = std::min( m_plan + 1, count - 1 );
            if ( m_plan != before )
            {
                m_planTrick[0] = mogulPlans()[static_cast<size_t>( m_plan )].m_top;
                m_planTrick[1] = mogulPlans()[static_cast<size_t>( m_plan )].m_bottom;
            }
        }
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "pick" );
        if ( go && m_phaseTime > 0.3f )
        {
            if ( !m_demo && !m_drill )
            {
                c.m_settings.m_stats["moguls_plan"] = static_cast<float>( m_plan );
                c.m_settings.m_stats["moguls_plan_set"] = 1.0f;
            }
            tutorialEvent( c, "go" );
            m_phase = PhaseE::RUN;
            m_phaseTime = 0.0f;
            m_v = 2.5f;
            c.m_audio.beep( true );
            if ( !m_drill ) commentary().go( GoE::QUIET );
            if ( !m_demo ) rumble( 0.2f, 0.2f, 0.12f );
        }
        break;
    case PhaseE::RESULT:
        if ( m_drill ) break;
        if ( m_phaseTime > 0.5f ) tutorialEvent( c, "result" );
        // (A button while the feelings and the score's lower third are shown goes on to the tables.)
        if ( !m_demo && go && m_phaseTime > 0.8f && KissCry::shown( m_cheerT ) )
            m_cheerT = KissCry::Show;
        else if ( go && m_phaseTime > 0.8f )
        {
            if ( m_event.finished() && m_eventMode )
            {
                m_eventOver = true;
                m_done = true;
            }
            else if ( m_event.finished() )
                newEvent();
            else
                toStart();
        }
        break;
    default:
    {
        if ( m_humanCtl && press ) tap();
        const int bumps = m_bump;
        m_accum += dt;
        while ( m_accum >= Step )
        {
            autopilot( flex, steer, push, press, held, dir );
            step( flex, steer, push, false, held, dir );
            m_accum -= Step;
        }
        reportTutorial( c );
        // A light knock with every bump, in the beat (a human's only).
        if ( m_bump > bumps )
        {
            if ( !m_demo ) rumble( 0.08f + 0.2f * ( 1.0f - m_beat ), 0.2f, 0.06f );
            m_chase.bump( 0.03f + 0.05f * ( 1.0f - m_beat ) );
        }
        if ( m_phase == PhaseE::FINISH && ( ( m_v <= 0.1f && m_phaseTime > 2.2f ) || m_phaseTime > 5.0f ) )
        {
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
        }
        break;
    }
    }
    if ( m_beatShown >= 0.0f ) m_beatShown += dt;
    if ( m_landedNow )
    {
        m_landedNow = false;
        const bool fell = m_phase == PhaseE::FALLEN;
        if ( fell ) commentary().react( ReactE::FALL );
        if ( !m_demo ) rumble( fell ? 0.9f : 0.3f + 0.5f * m_impact, 0.4f, fell ? 0.6f : 0.25f );
        m_chase.bump( fell ? 0.9f : 0.25f + 0.45f * m_impact );
        c.m_audio.thump( fell ? 1.0f : 0.4f + 0.5f * m_impact );
        const Vector3 at = world( m_s, bumpAt( m_s, m_z ), m_z );
        for ( int i = 0; i < ( fell ? 40 : 18 ); ++i )
        {
            SprayS s;
            s.m_pos = at + Vector3{ m_rng.range( -0.4f, 0.4f ), 0.05f, m_rng.range( -0.5f, 0.5f ) };
            s.m_vel = Vector3{ m_v * 0.5f, 0.0f, 0.0f } + Vector3{ m_rng.range( -1.0f, 1.5f ), m_rng.range( 0.5f, 2.0f ), m_rng.range( -2.0f, 2.0f ) };
            s.m_life = m_rng.range( 0.3f, 0.8f );
            m_spray.push_back( s );
        }
    }
    // The snow off the edges: a little with every bump.
    if ( m_phase == PhaseE::RUN && !m_airborne && m_rng.uniform() < dt * 25.0f )
    {
        SprayS s;
        s.m_pos = world( m_s, bumpAt( m_s, m_z ) + 0.05f, m_z + m_rng.range( -0.3f, 0.3f ) );
        s.m_vel = Vector3{ m_v * 0.6f, -m_v * 0.2f, 0.0f } + Vector3{ m_rng.range( -0.5f, 0.5f ), m_rng.range( 0.4f, 1.4f ), m_rng.range( -1.5f, 1.5f ) };
        s.m_life = m_rng.range( 0.2f, 0.5f );
        m_spray.push_back( s );
    }
    for ( SprayS &s : m_spray )
    {
        s.m_vel.y -= 7.0f * dt;
        s.m_vel = s.m_vel * std::exp( -2.0f * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    std::erase_if( m_spray, []( const SprayS &s ) { return s.m_life <= 0.0f; } );
    // Over the line the skier turns across the slope: a hockey stop's sheet of snow, once (SnowFx).
    if ( m_phase == PhaseE::FINISH && m_phaseTime > 0.2f && !m_stopThrown && m_v > 3.0f )
    {
        m_fx.hockeyStop( world( m_s, bumpAt( m_s, m_z ), m_z ), Vector3{ m_v, -0.25f * m_v, 0.0f } );
        m_stopThrown = true;
    }
    else if ( m_phase == PhaseE::RUN )
        m_stopThrown = false;
    // The skis' tracks through the moguls (off the snow over the kickers and in a fall).
    for ( int k = 0; k < 2; ++k )
    {
        const float z = m_z + ( k == 0 ? 0.09f : -0.09f );
        m_fx.tracks().add( k, world( m_s, bumpAt( m_s, z ) + 0.03f, z ),
                           !m_airborne && ( m_phase == PhaseE::RUN || m_phase == PhaseE::FINISH ) && m_v > 0.3f, { 0.03f, 0.35f, 1.0f } );
    }
    m_fx.update( dt );
    // The judges: the points into the competition, the records kept (not the demo's).
    if ( m_drill ) m_judged = false;
    if ( m_judged )
    {
        m_judged = false;
        std::string what = std::string( mogulTrickName( m_run.m_trick[0] ) ) + " / " + mogulTrickName( m_run.m_trick[1] );
        m_event.humanScored( m_score.m_total, what );
        RecordS &rec = c.m_settings.record( "moguls", m_spec.m_name );
        m_newBest = m_score.m_total > rec.m_points;
        if ( !m_demo )
        {
            if ( m_newBest )
            {
                rec.m_points = m_score.m_total;
                c.m_settings.logRecord( std::string( "moguls:" ) + m_spec.m_name, m_score.m_total );
                steamScore( std::string( "moguls:" ) + m_spec.m_name, static_cast<int>( m_score.m_total * 100.0f ), false );
                c.m_audio.fanfare( false );
            }
            if ( m_run.m_finished && ( rec.m_time <= 0.0f || m_run.m_time < rec.m_time ) ) rec.m_time = m_run.m_time;
        }
        c.m_audio.cowbells( 3.0f );
        // The achievements: a run without a fall or a stumble, both jumps stood.
        const bool airsStood = m_run.m_trick[0] != MogulTrickE::NONE && m_run.m_trick[1] != MogulTrickE::NONE &&
                               !m_run.m_airFall[0] && !m_run.m_airFall[1];
        if ( m_run.m_finished && m_run.m_falls == 0 && m_run.m_stumbles == 0 && !m_run.m_airFall[0] && !m_run.m_airFall[1] )
            unlockAchievement( c.m_settings, "MOGULS_CLEAN" );
        if ( m_run.m_finished && airsStood ) unlockAchievement( c.m_settings, "MOGULS_AIRS" );
        // The announcer: the points, the place, a best; the commentator's verdict.
        commentary().finish( m_score.m_total, UnitE::POINTS, m_event.place( m_human ), static_cast<int>( m_event.field().size() ),
                             m_newBest ? BestE::SCORE : BestE::NONE );
        // The feelings after the run (Cheer.h) once the skier has stopped across the slope: looking up at the board
        // until the score comes in, then the reaction to it.
        if ( m_run.m_finished )
        {
            float              mood = 0.0f;
            const CheerResultE result =
                KissCry::resultOf( m_event.place( m_human ), m_newBest && !m_demo, m_run.m_falls > 0, mood );
            m_body.cheer().start( result, static_cast<unsigned>( m_score.m_total * 10.0f ) + 3u, true, KissCry::ScoreAt );
            m_cheerT = -1.4f;
            if ( result == CheerResultE::WIN || result == CheerResultE::RECORD ) m_fans.wave();
        }
    }
    if ( m_cheerT > -5.0f ) m_cheerT += dt;
    m_body.cheerAt( m_cheerT >= 0.0f ? m_cheerT : -1.0f );
    // A real fall (Tumble.h) while the skier is down.
    if ( m_phase != PhaseE::FALLEN )
        m_fallClock = -1.0f;
    else if ( m_fallClock < 0.0f )
        startFall();
    else
        m_fallClock += dt;
    m_body.fallAt( m_fallClock );

    {
        // The skier's body with the motion layer, on the course's clock: the skis on the snow but in the air; the
        // knees' pumping over the bumps is the player's and passes as it is. The upper body is a mogul skier's quiet
        // one: the bumps' jolts tip it only half as far as they would a racer's.
        static const MotionTuneS tune = []()
        {
            MotionTuneS t;
            t.m_hipPass = 3.0f;
            t.m_hipJump = 8.0f;
            t.m_give = 0.3f;
            t.m_sway = 0.5f;
            return t;
        }();
        MotionCueS cue;
        cue.m_world = bodyMatrix();
        cue.m_clock = m_clock;
        cue.m_tune = &tune;
        cue.m_feet[0] = cue.m_feet[1] = m_airborne ? 0.0f : 1.0f;
        if ( m_fallClock >= 0.0f )
        {
            // (The fall's frame goes onto the bumps' snow under the skier, not the slope's mean.)
            const Vector3 o = world( m_s, bumpAt( m_s, m_z ), m_z );
            cue.m_world.m12 = o.x, cue.m_world.m13 = o.y, cue.m_world.m14 = o.z;
        }
        m_body.update( c.m_figure, m_female ? 1 : 0, pose(), &cue );
    }
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const bool  near = m_s > m_spec.m_length - 70.0f;
    const float want = m_phase == PhaseE::FINISH ? 1.0f : m_phase == PhaseE::RESULT ? 0.5f : m_airborne && m_jumpOn >= 0 ? 0.7f : near ? 0.4f : 0.15f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    c.m_audio.setWind( 0.05f + 0.3f * clampf( m_v / 12.0f, 0.0f, 1.0f ), 0.4f );
    c.m_audio.setSkis( m_phase == PhaseE::RUN && !m_airborne ? 0.15f + 0.3f * clampf( m_v / 12.0f, 0.0f, 1.0f ) : 0.0f, 0.0f );
    c.m_audio.setCrowd( 0.3f, m_cheer );
}

void Moguls::updateCamera( float dt )
{
    const float   a = angleAt( m_s );
    const Vector3 f = { std::cos( a ), -std::sin( a ), 0.0f }, u = { std::sin( a ), std::cos( a ), 0.0f };
    const Vector3 at = world( m_s, m_hip, m_z );
    Vector3       pos = at - f * 6.0f + u * 2.4f, target = at + f * 6.0f - u * 0.6f;
    float         fov = 55.0f, rate = 7.0f;
    switch ( m_phase )
    {
    case PhaseE::START:
        // Below the gate, looking up at the skier in it.
        pos = world( 5.0f, 1.0f, m_z - 2.5f );
        target = at + u * 0.1f;
        fov = 46.0f;
        rate = 4.0f;
        break;
    case PhaseE::FINISH:
    case PhaseE::RESULT:
        pos = world( m_s + 7.0f, 1.8f, m_z - 6.0f );
        target = at;
        fov = 48.0f;
        rate = 2.5f;
        // Nearer while the skier waits for the score and reacts to it.
        if ( m_cheerT > 0.3f && KissCry::shown( m_cheerT ) )
        {
            pos = world( m_s + 5.0f, 1.6f, m_z - 4.0f );
            fov = 40.0f;
            rate = 1.0f;
        }
        break;
    default:
        if ( m_view == 1 )
        {
            // The television's long lens from below: the knees working under a still upper body.
            const Vector3 cam = world( m_s + 24.0f, 1.6f, m_line + 3.0f );
            pos = cam;
            target = at - u * 0.2f;
            fov = clampf( 2.0f * std::atan( 1.6f / Vector3Distance( cam, at ) ) * RadToDeg, 6.0f, 30.0f );
            rate = 12.0f;
        }
        break;
    }
    if ( m_closeup )
    {
        // Round the skier, or from one side only (--angle: 0 from up the slope behind, 90 the left, 180 the front).
        const float k = m_closeAngle != 0.0f ? Pi + m_closeAngle * DegToRad : m_clock * 0.5f;
        pos = at + Vector3{ 3.2f * std::cos( k ), 0.9f, 3.2f * std::sin( k ) };
        target = at;
        fov = 48.0f;
        rate = 20.0f;
    }
    // The chase view behind the skier (the television's and the close-up keep their own): a little wider with the speed,
    // swaying with the turns, a light shake on every bump and a harder one on a landing (SpeedFeel.h, kept subtle).
    if ( ( m_phase == PhaseE::RUN || m_phase == PhaseE::FALLEN ) && m_view == 0 && !m_closeup )
    {
        ChaseWantS want;
        want.m_pos = pos;
        want.m_pos.y = std::max( want.m_pos.y, terrainY( want.m_pos.x, want.m_pos.z ) + 0.5f );
        const float scc = m_s + ( want.m_pos.x - at.x ) / std::max( std::cos( a ), 0.5f );
        want.m_pos.y = std::max( want.m_pos.y, world( scc, bumpAt( scc, want.m_pos.z ) + 0.45f, want.m_pos.z ).y );
        want.m_target = target;
        want.m_fov = 55.0f + 5.0f * clampf( ( m_v - 5.0f ) / 6.0f, 0.0f, 1.0f );
        want.m_rate = rate * 1.5f;
        want.m_posRate = rate;
        want.m_sway = 0.10f * std::sin( Pi * ( m_s - m_s0 ) / spacing() ) * clampf( fieldAt( m_s ) * 1.5f, 0.0f, 1.0f );
        want.m_out = { 0.0f, 0.0f, 1.0f };
        if ( m_camCut ) m_chase.reset();
        m_chase.update( want, dt );
        m_cam = m_chase.camera();
        m_camPos = m_cam.position;
        m_camTarget = m_cam.target;
        m_fov = m_cam.fovy;
        m_camCut = false;
        return;
    }
    m_chase.reset();
    if ( m_camCut )
    {
        m_camPos = pos;
        m_camTarget = target;
        m_fov = fov;
        m_camCut = false;
    }
    m_camPos = approach3( m_camPos, pos, rate, dt );
    m_camTarget = approach3( m_camTarget, target, rate * 1.5f, dt );
    m_fov = approach( m_fov, fov, 4.0f, dt );
    m_camPos.y = std::max( m_camPos.y, terrainY( m_camPos.x, m_camPos.z ) + 0.5f );
    // Never inside a mound.
    const float sc = m_s + ( m_camPos.x - at.x ) / std::max( std::cos( a ), 0.5f );
    m_camPos.y = std::max( m_camPos.y, world( sc, bumpAt( sc, m_camPos.z ) + 0.45f, m_camPos.z ).y );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scenery.

void Moguls::buildMeshes( int graphics )
{
    m_fx.tracks().clear();
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    const float L = m_spec.m_length;
    // The course: an indexed grid, fine where the bumps are (ten rows to a bump on high), coarse above and below.
    std::vector<float> rows;
    const float        fine = graphics >= 2 ? 0.25f : graphics == 1 ? 0.35f : 0.5f;
    for ( float s = -14.0f; s < L + 110.0f; )
    {
        rows.push_back( s );
        s += s > 5.0f && s < L ? fine : 1.0f;
    }
    const float dz = graphics >= 2 ? 0.30f : graphics == 1 ? 0.40f : 0.55f;
    const int   cols = static_cast<int>( 2.0f * HalfWidth / dz ) + 1;
    m_course = buildGrid( static_cast<int>( rows.size() ), cols,
                          [&]( int r, int c, Vector3 &p, Vector3 &n, Vector2 &uv, Vector2 &uv2, Color &col )
                          {
                              const float s = rows[r], z = -HalfWidth + 2.0f * HalfWidth * c / ( cols - 1 );
                              p = world( s, bumpAt( s, z ), z );
                              n = normalAt( s, z );
                              uv = { s, z };
                              uv2 = { HalfWidth, 0.0f };
                              col = snow;
                          } );

    // The banks beside it, the valley around.
    MeshBuilder sides;
    auto        terrainNormal = [&]( float x, float z )
    {
        const float e = 0.8f;
        const float ddx = ( terrainY( x + e, z ) - terrainY( x - e, z ) ) / ( 2.0f * e );
        const float ddz = ( terrainY( x, z + e ) - terrainY( x, z - e ) ) / ( 2.0f * e );
        return Vector3Normalize( { -ddx, 1.0f, -ddz } );
    };
    auto sideVertex = [&]( float x, float z )
    {
        const Vector3 nn = terrainNormal( x, z );
        const float   rock = smooth01( ( 0.74f - nn.y ) / 0.2f );
        sides.vertex( { x, terrainY( x, z ), z }, nn, mixColor( snow, { 118, 114, 120, 255 }, rock * 0.8f ) );
    };
    const float beside[] = { 0.0f, 1.0f, 3.0f, 6.0f, 10.0f, 16.0f, 25.0f, 38.0f, 55.0f, 80.0f };
    const float x0 = world( -40.0f, 0.0f, 0.0f ).x, x1 = world( L + 128.0f, 0.0f, 0.0f ).x;
    for ( float x = x0; x < x1; x += 2.0f )
    {
        const float xb = x + 2.0f;
        for ( float sd : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < 10; ++j )
            {
                const float za = sd * ( HalfWidth + beside[j] ), zb = sd * ( HalfWidth + beside[j + 1] );
                if ( sd > 0.0f )
                {
                    sideVertex( x, za );
                    sideVertex( xb, zb );
                    sideVertex( xb, za );
                    sideVertex( x, za );
                    sideVertex( x, zb );
                    sideVertex( xb, zb );
                }
                else
                {
                    sideVertex( x, za );
                    sideVertex( xb, za );
                    sideVertex( xb, zb );
                    sideVertex( x, za );
                    sideVertex( xb, zb );
                    sideVertex( x, zb );
                }
            }
    }
    m_sides = sides.build();
    MeshBuilder far;
    const float cell = 60.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = terrainY( x, z );
        if ( std::fabs( z ) < HalfWidth + 80.0f && x > x0 && x < x1 ) y -= 12.0f;
        return y;
    };
    Rng rng( 91u + m_spec.m_seed * 17u );
    for ( float x = x0 - 800.0f; x < x1 + 900.0f; x += cell )
        for ( float z = -1200.0f; z < 1200.0f; z += cell )
        {
            const Vector3 q[4] = { { x, farY( x, z ), z }, { x + cell, farY( x + cell, z ), z }, { x + cell, farY( x + cell, z + cell ), z + cell },
                                   { x, farY( x, z + cell ), z + cell } };
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const Vector3 nn = terrainNormal( q[o].x, q[o].z );
                const float   woods = smooth01( ( fbm( q[o].x * 0.003f + 1.0f, q[o].z * 0.003f ) - 0.45f ) * 5.0f );
                const float   rock = smooth01( ( 0.80f - nn.y ) / 0.2f );
                far.vertex( q[o], nn, mixColor( mixColor( snow, { 56, 72, 64, 255 }, woods * 0.8f ), { 104, 102, 108, 255 }, rock * 0.8f ) );
            }
        }
    m_far = far.build();
    // The mountains painted beyond: their foot at the valley's rim, seen from above the middle of the course.
    {
        const Vector3 mid = world( 0.5f * L, 0.0f, 0.0f );
        m_panoramaY = panoramaGround(
            { mid.x, terrainY( mid.x, 0.0f ) + 25.0f, 0.0f }, 1150.0f, [&]( float x, float z )
            { return x > x0 - 800.0f && x < x1 + 900.0f && std::fabs( z ) < 1200.0f ? terrainY( x, z ) : -1e6f; } );
    }

    // Dye: a red line on each lip, blue lines where the air zones begin and end.
    MeshBuilder marks;
    const Color red = { 200, 30, 40, 255 }, blue = { 30, 70, 190, 255 };
    auto        across = [&]( float s, float half, float w, Color col )
    {
        for ( float z = -half; z < half; z += 0.5f )
        {
            const float ze = std::min( z + 0.5f, half );
            marks.quad( world( s - w, bumpAt( s - w, z ) + 0.02f, z ), world( s - w, bumpAt( s - w, ze ) + 0.02f, ze ),
                        world( s + w, bumpAt( s + w, ze ) + 0.02f, ze ), world( s + w, bumpAt( s + w, z ) + 0.02f, z ), col );
        }
    };
    for ( float a : m_air )
    {
        across( a - 0.12f, 4.6f, 0.07f, red );
        across( a - 5.5f, 8.5f, 0.06f, blue );
        across( a + 9.5f, 8.5f, 0.06f, blue );
    }
    m_marks = marks.build();

    // Props: the start, fences, the judges, the finish, stands, masts.
    MeshBuilder props, lamps, signs;
    std::vector<SpectatorS> crowd;
    const Color wood = { 150, 102, 64, 255 }, steel = { 120, 124, 134, 255 }, dark = { 40, 42, 50, 255 };
    {
        // The start hut behind the gate, the wand between two posts, flags.
        const Vector3 g = world( -8.0f, 0.0f, 0.0f );
        props.box( { g.x - 1.0f, g.y + 1.4f, 0.0f }, { 2.2f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 4.5f }, wood );
        props.box( { g.x - 1.0f, g.y + 3.1f, 0.0f }, { 2.6f, 0, 0 }, { 0, 0.18f, 0 }, { 0, 0, 5.0f }, dark );
        for ( float sd : { -1.0f, 1.0f } )
        {
            const Vector3 p = world( 0.2f, 0.0f, m_line + sd * 0.75f );
            props.tube( p - Vector3{ 0, 0.1f, 0 }, p + Vector3{ 0, 0.8f, 0 }, 0.03f, 6, steel );
            props.cube( p + Vector3{ 0, 0.82f, 0 }, { 0.1f, 0.1f, 0.1f }, red );
        }
        props.tube( world( 0.2f, 0.5f, m_line - 0.72f ), world( 0.2f, 0.5f, m_line + 0.72f ), 0.014f, 6, { 230, 230, 235, 255 } );
        static const char *const Codes[] = { "USA", "CAN", "FRA", "JPN", "SWE", "SUI", "NOR", "AUT" };
        for ( int i = 0; i < 4; ++i )
        {
            const float   z = ( i < 2 ? -1.0f : 1.0f ) * ( HalfWidth + 2.0f + ( i % 2 ) * 2.5f );
            const Vector3 p = { world( -4.0f, 0.0f, 0.0f ).x, terrainY( world( -4.0f, 0.0f, 0.0f ).x, z ), z };
            props.tube( p - Vector3{ 0, 0.2f, 0 }, p + Vector3{ 0, 6.5f, 0 }, 0.05f, 5, { 210, 210, 215, 255 } );
            addFlag( signs, p + Vector3{ 0, 6.4f, 0 }, { 1.0f, 0.0f, 0.2f * z }, 1.4f, Codes[( i + m_spec.m_seed ) % 8],
                     z );
        }
    }
    // The sponsors' boards along both edges, two of a kind in turn.
    int seg = 0;
    for ( float s = 2.0f; s < L + 60.0f; s += 3.0f, ++seg )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float   z = sd * ( HalfWidth + 0.7f );
            const Vector3 a = world( s, 0.0f, z ), b = world( s + 3.0f, 0.0f, z );
            addSign( signs, a + Vector3{ 0, 0.05f, 0 }, b + Vector3{ 0, 0.05f, 0 }, { 0.0f, 0.85f, 0.0f },
                     signCell( SignE::SPONSOR, venueSponsor( m_spec.m_seed, seg / 2 + ( sd > 0 ? 3 : 0 ) ) ) );
        }
    {
        // The judges' stand on the left of the lower course: a raised cabin, its glass towards the course.
        const float   s = 0.66f * L, z = -( HalfWidth + 7.0f );
        const Vector3 g = { world( s, 0.0f, 0.0f ).x, terrainY( world( s, 0.0f, 0.0f ).x, z ) - 0.5f, z };
        props.box( g + Vector3{ 0, 2.2f, 0 }, { 3.5f, 0, 0 }, { 0, 2.2f, 0 }, { 0, 0, 2.5f }, { 210, 210, 204, 255 } );
        props.box( g + Vector3{ 0, 5.6f, 0 }, { 3.8f, 0, 0 }, { 0, 1.2f, 0 }, { 0, 0, 2.6f }, { 200, 200, 196, 255 } );
        props.box( g + Vector3{ 0, 7.0f, 0 }, { 4.2f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 3.0f }, { 70, 72, 82, 255 } );
        props.box( g + Vector3{ 0, 5.8f, 2.62f }, { 3.5f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.04f }, { 40, 64, 96, 255 } );
        lamps.box( g + Vector3{ 0, 5.8f, 2.60f }, { 3.3f, 0, 0 }, { 0, 0.7f, 0 }, { 0, 0, 0.01f }, { 255, 236, 200, 255 } );
    }
    {
        // The finish: an arch over the line, stands on both sides of the run-out, the fans at the boards.
        const Vector3 f = world( L, 0.0f, 0.0f );
        for ( float sd : { -1.0f, 1.0f } ) props.box( { f.x, f.y + 3.0f, sd * ( HalfWidth + 0.6f ) }, { 0.5f, 0, 0 }, { 0, 3.2f, 0 }, { 0, 0, 0.5f }, red );
        props.box( { f.x, f.y + 5.8f, 0.0f }, { 0.4f, 0, 0 }, { 0, 0.7f, 0 }, { 0, 0, HalfWidth + 1.1f }, { 235, 235, 240, 255 } );
        // ZIEL over the line on both faces of the beam (as long as the beam allows, its letters kept in shape).
        for ( float face : { -0.42f, 0.42f } )
        {
            const float half = std::min( HalfWidth + 0.9f, 4.8f );
            addSign( signs, { f.x + face, f.y + 5.2f, half }, { f.x + face, f.y + 5.2f, -half },
                     { 0.0f, half / 4.0f, 0.0f }, signCell( SignE::BANNER, B_FINISH ) );
        }
        std::vector<Vector3> spots, look;
        for ( float sd : { -1.0f, 1.0f } )
            for ( int row = 0; row < 9; ++row )
            {
                const float xa = world( L + 30.0f, 0.0f, 0.0f ).x, xb = world( L + 85.0f, 0.0f, 0.0f ).x;
                const float z = sd * ( HalfWidth + 6.0f + row * 0.9f );
                const float gy = terrainY( 0.5f * ( xa + xb ), sd * ( HalfWidth + 1.0f ) );
                const float top = gy + 0.45f * ( row + 1 ) + 0.4f, bottom = gy - 2.0f;
                props.box( { 0.5f * ( xa + xb ), 0.5f * ( top + bottom ), z }, { 0.5f * ( xb - xa ), 0, 0 }, { 0, 0.5f * ( top - bottom ), 0 },
                           { 0, 0, 0.45f }, { 168, 168, 172, 255 } );
                for ( float x = xa + 1.0f; x < xb - 1.0f; x += 0.75f )
                    if ( rng.uniform() < 0.82f ) addSpectator( crowd, { x, top, z }, world( L - 40.0f, 4.0f, 0.0f ), rng );
            }
        for ( float s = L + 6.0f; s < L + 80.0f; s += 2.6f )
            for ( float sd : { -1.0f, 1.0f } )
            {
                const Vector3 p = world( s + rng.range( -0.6f, 0.6f ), 0.0f, sd * ( HalfWidth + 2.6f ) );
                spots.push_back( { p.x, terrainY( p.x, p.z ), p.z } );
                look.push_back( world( L - 40.0f, 4.0f, 0.0f ) );
            }
        m_fans.build( spots, 23u + m_spec.m_seed, look, crowd );
        const Vector3 b = world( L + 105.0f, 0.0f, 0.0f );
        props.box( { b.x, b.y + 7.0f, 0.0f }, { 0.3f, 0, 0 }, { 0, 3.0f, 0 }, { 0, 0, 6.5f }, dark );
        for ( float z : { -5.0f, 5.0f } ) props.tube( { b.x + 0.4f, b.y - 0.5f, z }, { b.x + 0.4f, b.y + 4.2f, z }, 0.25f, 6, steel );
        lamps.box( { b.x - 0.32f, b.y + 7.3f, 0.0f }, { 0.01f, 0, 0 }, { 0, 2.1f, 0 }, { 0, 0, 5.8f }, { 40, 60, 110, 255 } );
    }
    // Floodlight masts (lit at night).
    m_floods.clear();
    for ( float s = -10.0f; s < L + 90.0f; s += 38.0f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float   z = sd * ( HalfWidth + 9.0f );
            const Vector3 p = world( s, 0.0f, 0.0f );
            const float   gy = terrainY( p.x, z );
            props.tube( { p.x, gy - 0.5f, z }, { p.x, gy + 20.0f, z }, 0.2f, 6, steel );
            props.box( { p.x, gy + 20.3f, z }, { 1.2f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.3f }, { 70, 72, 80, 255 } );
            for ( int i = 0; i < 3; ++i )
                lamps.box( { p.x - 0.8f + 0.8f * i, gy + 20.3f, z - sd * 0.32f }, { 0.34f, 0, 0 }, { 0, 0.34f, 0 }, { 0, 0, 0.02f }, { 255, 246, 220, 255 } );
            m_floods.push_back( { { p.x, gy + 20.3f, z - sd * 0.4f }, world( s + 4.0f, 0.0f, sd * HalfWidth * 0.3f ), 8.0f } );
        }
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();

    // The resort's village, lifts and forest round the course (the course, the stands, the judges' cabin kept free).
    {
        DressAreaS area;
        const Vector3 mid = world( 0.5f * L, 0.0f, 0.0f );
        area.m_centre = { mid.x, terrainY( mid.x, 0.0f ), 0.0f };
        area.m_view = area.m_centre;
        area.m_inner = 0.5f * L + 10.0f;
        area.m_radius = 0.5f * L + 520.0f;
        area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
        std::vector<Vector2> path;
        for ( float s = -20.0f; s <= L + 130.0f; s += 25.0f )
        {
            const Vector3 p = world( s, 0.0f, 0.0f );
            path.push_back( { p.x, 0.0f } );
        }
        area.keepOutPath( path, HalfWidth + 22.0f );
        const Vector3 stands = world( L + 55.0f, 0.0f, 0.0f );
        area.keepOutBox( { stands.x, 0.0f }, 36.0f, HalfWidth + 40.0f );
        m_dress.build( *m_resort, area, graphics, m_light.m_night > 0.5f, m_spec.m_seed );
    }
}


void Moguls::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.82f );
    const Matrix  bm = bodyMatrix();
    const Vector3 at = world( m_s, m_hip, m_z );
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_far, SurfaceE::SNOW );
        r.draw( m_sides, SurfaceE::SNOW );
        for ( const Mesh &m : m_course ) r.draw( m, SurfaceE::PISTE );
        r.draw( m_marks, SurfaceE::PLAIN );
        m_dress.draw( r );
        r.draw( m_props, SurfaceE::BUILT );
        r.draw( m_signs, SurfaceE::SIGN );
        r.draw( m_lamps, SurfaceE::GLOW );
        m_fans.draw( r, c.m_figure );
        m_body.draw( r, c.m_figure, bm, m_outfit, true );
        if ( shadow ) return;
        beginPuffs();
        for ( const SprayS &s : m_spray )
        {
            const unsigned char a = static_cast<unsigned char>( clampf( s.m_life * 2.0f, 0.0f, 1.0f ) * 140.0f );
            drawPuff( m_cam, s.m_pos, 0.14f + 0.35f * clampf( 0.8f - s.m_life, 0.0f, 1.0f ), { 246, 249, 255, a }, Vector3Normalize( m_light.m_sunDir ) );
        }
        endPuffs();
        m_fx.setQuality( c.m_settings.m_graphics );
        m_fx.draw( m_cam, m_light );
        // Not through a long lens: a flake close to it would fill the picture.
        if ( m_cam.fovy > 16.0f ) m_snowfall.draw( m_cam );
        drawBeams( m_floods, m_cam, m_light, c.m_settings.m_graphics );   // the floodlights through the haze (at night)
    };
    // Each course the mountains of its resort.
    r.setPanorama( m_resort->m_panorama, m_panoramaY, m_resort->m_panoramaTurn );
    r.shadowPass( at, 24.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( world( -40.0f, 0.0f, 0.0f ).x, world( m_spec.m_length + 120.0f, 0.0f, 0.0f ).x, 45.0f, 60.0f );
    r.setFloods( m_floods );
    r.setSnowWear( 0.30f + 0.16f * static_cast<float>( m_event.round() ) + 0.08f * static_cast<float>( m_event.attempt() ) );
    r.setMarks( m_spec.m_length, 0.0f, 0.0f, 0.0f );
    const Vector3 feet = world( m_s, bumpAt( m_s, m_z ) + 0.05f, m_z );
    const float   h = std::max( m_hip - m_leg - bumpAt( m_s, m_z ), 0.0f );
    r.setShadow( feet, { std::cos( m_alpha ), -std::sin( m_alpha ), 0.0f }, { 0.9f + 0.05f * h, 0.45f + 0.03f * h }, 0.5f );
    // The speed's feel, kept subtle: the ski tracks streaming past and a light blur from a quick run on.
    const bool running = m_phase == PhaseE::RUN && !m_airborne;
    if ( running ) r.setSnowStreaks( 0.5f * snowStreaks( m_v, 4.0f, 14.0f ) );
    scene( false );
    if ( m_phase == PhaseE::RUN && m_graphics >= 1 ) r.setMotionBlur( speedBlur( m_v, 7.5f, 13.0f, 0.12f ) );
    drawRings3D( r );
    r.end();
    drawHud( c );
}

// ---------------------------------------------------------------------------------------------------------------------
// The HUD and the guide.

void Moguls::drillTail( SportContextS &c )
{
    const float       s = Ui::scale();
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const std::string title = std::string( L( "Training: Buckel-Takt ", "Training: bump rhythm " ) ) + "\xC3\x97" "10";
    drawDrillHud( c.m_ui, m_book, title, L( "Knie im Takt", "Knees on the beat" ), false,
                  std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 0 ) + " %",
                  L( "Zehn Buckel im Takt", "Ten bumps on the beat" ),
                  act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ), 120 * s );
}

void Moguls::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const RecordS     rec = c.m_settings.best( "moguls", m_spec.m_name );

    // The course, the round, the player; the clock.
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( L( "Buckelpiste \xC2\xB7 ", "Moguls \xC2\xB7 " ) ) + m_spec.m_name, 40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_event.roundName( m_runRound );
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    if ( m_drill ) sub = std::string( L( "Training: Buckel-Takt ", "Training: bump rhythm " ) ) + "\xC3\x97" "10";
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );
    // (The tables after the feelings and the score's lower third.)
    const bool result = m_phase == PhaseE::RESULT && !KissCry::shown( m_cheerT );
    if ( KissCry::shown( m_cheerT ) && !m_drill )
    {
        KissCry::drawPanel( ui, m_cheerT, number( m_score.m_total, 2 ),
                            std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) +
                                ( m_run.m_falls > 0 ? L( " \xC2\xB7 Sturz", " \xC2\xB7 fall" ) : "" ),
                            m_newBest && !m_demo,
                            m_demo || m_phase != PhaseE::RESULT ? std::string() : act + L( ": weiter", ": continue" ),
                            L( "Im Ziel", "Finish" ) );
        return;
    }
    if ( !result && !m_drill )
    {
        ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
        ui.text( raceClock( m_time ), w - 134 * s, 30 * s, 48 * s, ink, AlignE::CENTER );
        const float cut = m_event.cutLine( m_runRound ), lead = m_event.leader();
        std::string line = cut > 0.0f   ? std::string( L( "Weiter ab ", "To go on: " ) ) + number( cut, 2 )
                           : lead > 0.0f ? std::string( L( "F\xC3\xBChrung ", "Lead " ) ) + number( lead, 2 )
                                         : std::string();
        if ( rec.m_points > 0.0f ) line += std::string( line.empty() ? "" : "  \xC2\xB7  " ) + L( "Rekord ", "Record " ) + number( rec.m_points, 2 );
        if ( !line.empty() )
        {
            ui.panel( { w - 364 * s, 100 * s, 340 * s, 40 * s }, glass );
            ui.text( line, w - 194 * s, 108 * s, 20 * s, dim, AlignE::CENTER );
        }
    }

    if ( m_phase == PhaseE::START && m_drill )
    {
        if ( !m_book.m_summary )
        {
            ui.panel( { w * 0.5f - 340 * s, hgt - 150 * s, 680 * s, 100 * s }, { 10, 18, 34, 210 } );
            ui.text( act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: alle zwei Buckel", " tapped as the ring closes: every two bumps" ),
                     w * 0.5f, hgt - 132 * s, 21 * s, ink, AlignE::CENTER );
            ui.text( L( "Die Linie f\xC3\xA4hrt der Skifahrer selbst", "The skier takes the line himself" ), w * 0.5f, hgt - 98 * s, 20 * s, dim, AlignE::CENTER );
        }
        drillTail( c );
        return;
    }
    if ( m_phase == PhaseE::START )
    {
        const float pw = 900 * s, ph = 262 * s, px = w * 0.5f - pw * 0.5f, py = hgt - ph - 30 * s;
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 210 } );
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        ui.text( who + act + L( ": Start", ": go" ), w * 0.5f, py + 10 * s, 30 * s, accent, AlignE::CENTER );
        // The two jumps: the pair of tricks picked, each with its degree of difficulty.
        const std::string left = c.m_gamepad ? std::string( L( "Stick links/rechts", "Stick left/right" ) ) : std::string( L( "Pfeile links/rechts", "Arrows left/right" ) );
        ui.text( std::string( L( "oben: ", "top: " ) ) + mogulTrickName( m_planTrick[0] ) + "  (DD " + number( mogulTrickDD( m_planTrick[0] ), 2 ) + ")",
                 w * 0.5f, py + 58 * s, 26 * s, ink, AlignE::CENTER );
        ui.text( std::string( L( "unten: ", "bottom: " ) ) + mogulTrickName( m_planTrick[1] ) + "  (DD " + number( mogulTrickDD( m_planTrick[1] ), 2 ) + ")",
                 w * 0.5f, py + 90 * s, 26 * s, ink, AlignE::CENTER );
        ui.text( left + L( ": Sprungpaar w\xC3\xA4hlen  (", ": pick the pair of jumps  (" ) + std::to_string( m_plan + 1 ) + "/" + std::to_string( mogulPlans().size() ) + ")",
                 w * 0.5f, py + 126 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: alle zwei Buckel einmal \xE2\x80\x93 so bleiben die Knie im Takt",
                          " tapped as the ring closes: once every two bumps \xE2\x80\x93 that keeps the knees in the beat" ),
                 w * 0.5f, py + 166 * s, 20 * s, ink, AlignE::CENTER );
        ui.text( L( "Die Linie f\xC3\xA4hrt der Skifahrer selbst. Vor jeder Schanze: ein Ring f\xC3\xBC" "r den Absprung, in der Luft einer f\xC3\xBC" "r die Landung.",
                    "The skier takes the line himself. At each jump: a ring for the take-off, and one in the air for the landing." ),
                 w * 0.5f, py + 198 * s, 19 * s, dim, AlignE::CENTER );
        if ( m_assistAbsorb || m_assistLand )
            ui.text( L( "Hilfen an: die Knie ", "Helps on: the knees " ) + std::string( m_assistAbsorb ? L( "und ", "and " ) : "" ) + L( "laufen von selbst", "run by themselves" ),
                     w * 0.5f, py + 226 * s, 18 * s, good, AlignE::CENTER );
        return;
    }
    if ( m_phase == PhaseE::RUN || m_phase == PhaseE::FALLEN )
    {
        // The ring for the beat (a pair of bumps), the lip or the landing, and the speed.
        drawCueHud( c );
        ui.text( number( m_v * 3.6f, 0 ) + " km/h", w * 0.5f, hgt - 44 * s, 20 * s, dim, AlignE::CENTER );
        if ( m_airborne && m_jumpOn >= 0 && m_trick != MogulTrickE::NONE )
            ui.text( mogulTrickName( m_trick ), w * 0.5f, hgt * 0.24f, 44 * s, accent, AlignE::CENTER );
        if ( m_phase == PhaseE::FALLEN && !m_drill ) ui.text( L( "Sturz!", "Fall!" ), w * 0.5f, hgt * 0.30f, 48 * s, bad, AlignE::CENTER );
        if ( m_drill ) drillTail( c );
        return;
    }
    if ( m_drill )
    {
        drillTail( c );
        return;
    }
    if ( !result ) return;

    // The judges: the turns (five, the highest and the lowest struck), the airs (two judges, times the DD), the time.
    const float pw = 470 * s, tw = 600 * s, gap = 20 * s, ph = 500 * s;
    const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f + 20 * s;
    const TvReveal reveal( "moguls:card", { px, py, pw, ph } );
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
    const float cx = px + pw * 0.5f, xl = px + 30 * s, xr = px + pw - 30 * s;
    float       y = py + 14 * s;
    if ( m_players > 1 )
    {
        ui.text( Race::humanName( m_human, m_players ), cx, y, 22 * s, dim, AlignE::CENTER );
        y += 28 * s;
    }
    ui.text( number( m_score.m_total, 2 ), cx, y, 60 * s, m_newBest && !m_demo ? accent : ink, AlignE::CENTER );
    y += 70 * s;
    if ( m_newBest && !m_demo )
    {
        ui.text( L( "NEUER REKORD!", "NEW RECORD!" ), cx, y - 8 * s, 20 * s, accent, AlignE::CENTER );
        y += 18 * s;
    }
    ui.text( L( "Schw\xC3\xBC" "nge", "Turns" ), xl, y, 21 * s, ink );
    ui.text( number( m_score.m_turns, 1 ), xr, y, 21 * s, ink, AlignE::RIGHT );
    y += 28 * s;
    for ( int j = 0; j < 5; ++j )
    {
        const bool  struck = j == m_score.m_high || j == m_score.m_low;
        const float x = xl + 20 * s + j * 76 * s;
        ui.text( number( m_score.m_turnMarks[j], 1 ), x, y, 19 * s, struck ? Color{ 120, 128, 145, 255 } : dim );
        if ( struck ) DrawRectangleRec( { x - 2 * s, y + 10 * s, 46 * s, 2 * s }, { 120, 128, 145, 255 } );
    }
    y += 30 * s;
    ui.text( L( "Spr\xC3\xBCnge", "Air" ), xl, y, 21 * s, ink );
    ui.text( number( m_score.m_air, 2 ), xr, y, 21 * s, ink, AlignE::RIGHT );
    y += 28 * s;
    for ( int k = 0; k < 2; ++k )
    {
        const float mark = 0.5f * ( m_score.m_airMarks[0][k] + m_score.m_airMarks[1][k] );
        ui.text( std::string( k == 0 ? L( "oben: ", "top: " ) : L( "unten: ", "bottom: " ) ) + mogulTrickName( m_score.m_trick[k] ) +
                     ( m_run.m_airFall[k] ? L( " (Sturz)", " (fall)" ) : "" ),
                 xl + 20 * s, y, 19 * s, m_run.m_airFall[k] ? bad : dim );
        ui.text( number( mark, 1 ) + "  \xC3\x97  " + number( mogulTrickDD( m_score.m_trick[k] ), 2 ), xr, y, 19 * s, dim, AlignE::RIGHT );
        y += 26 * s;
    }
    y += 6 * s;
    ui.text( std::string( L( "Zeit ", "Time " ) ) + raceClock( m_score.m_time ), xl, y, 21 * s, ink );
    ui.text( number( m_score.m_timePoints, 2 ), xr, y, 21 * s, ink, AlignE::RIGHT );
    y += 32 * s;
    // What the judges saw in the turns.
    const std::string rhythm = number( m_run.m_rhythm * 100.0f, 0 ) + L( " % im Takt", " % in the beat" );
    std::string       note = rhythm + "  \xC2\xB7  " + number( m_run.m_line * 100.0f, 0 ) + L( " cm neben der Linie", " cm off the line" );
    if ( m_run.m_stumbles > 0 ) note += "  \xC2\xB7  " + std::to_string( m_run.m_stumbles ) + L( " Fehler", " errors" );
    ui.text( note, cx, y, 17 * s, dim, AlignE::CENTER );
    if ( m_phase == PhaseE::RESULT )
    {
        std::string line;
        Color       col = ink;
        if ( m_event.finished() )
        {
            const int p = m_event.place( m_human );
            static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
            static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
            line = std::string( L( "Platz ", "Place " ) ) + std::to_string( p );
            if ( p >= 1 && p <= 3 ) line += "  \xC2\xB7  " + std::string( L( medalDe[p - 1], medalEn[p - 1] ) );
            col = p <= 3 ? accent : ink;
        }
        else if ( m_event.round() > m_runRound )
        {
            const bool on = !m_event.out( m_human );
            line = on ? std::string( L( "Weiter: ", "On to " ) ) + m_event.roundName( m_event.round() ) : std::string( L( "Ausgeschieden", "Out" ) );
            col = on ? good : bad;
        }
        else
            line = std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) + L( " bisher", " so far" );
        ui.text( line, cx, py + ph - 48 * s, 30 * s, col, AlignE::CENTER );
        m_event.draw( ui, { px + pw + gap, py, tw, ph }, m_event.finished() ? m_event.rounds() : m_runRound,
                      m_event.finished() ? L( "Ergebnis", "Result" ) : m_event.roundName( m_runRound ) );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        std::string       next;
        if ( m_event.finished() )
            next = m_eventMode ? act + L( ": weiter zur Wertung", ": on to the standings" )
                               : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
        else
        {
            const int up = m_event.humanUp();
            next = act + ": " + ( m_players > 1 && up != m_human ? Race::humanName( up, m_players ) + L( " ist dran", "'s turn" )
                                                                 : m_event.roundName( m_event.round() ) );
        }
        drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 24 * s );
    }
}

std::string Moguls::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    switch ( m_phase )
    {
    case PhaseE::START: return std::string( L( "Links/rechts: das Sprungpaar w\xC3\xA4hlen \xC2\xB7 ", "Left/right: pick the pair of jumps \xC2\xB7 " ) ) + act + L( ": los", ": go" );
    case PhaseE::RUN:
    {
        const CueNowS r = cueNow();
        if ( r.m_kind == 2 ) return act + L( " tippen, wenn sich der Ring an der Kante schlie\xC3\x9Ft: der Absprung", " as the ring at the lip closes: the take-off" );
        if ( r.m_kind == 3 ) return act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: die Landung", " as the ring closes: the landing" );
        if ( m_airborne && m_jumpOn >= 0 ) return L( "Der Trick l\xC3\xA4uft von selbst", "The trick runs by itself" );
        if ( r.m_kind == 1 ) return act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: die Knie im Takt (alle zwei Buckel)", " as the ring closes: knees in the beat (every two bumps)" );
        return "";
    }
    default: return "";
    }
}

float Moguls::guideTimeScale() const
{
    if ( m_phase != PhaseE::RUN ) return 1.0f;
    const CueNowS r = cueNow();
    if ( r.m_kind == 2 || r.m_kind == 3 ) return r.m_until < 0.6f ? 0.45f : 0.7f;
    if ( r.m_kind == 1 ) return r.m_until < 0.35f ? 0.6f : 0.85f;
    return 1.0f;
}

void Moguls::reportTutorial( SportContextS &c )
{
    // The tutorial's moments: the first ring of the beat, its tap, the jump's rings.
    if ( !m_tutorialOn || m_phase != PhaseE::RUN ) return;
    const CueNowS r = cueNow();
    if ( r.m_kind == 1 && r.m_until < 1.0f ) tutorialEvent( c, "pair" );
    if ( m_beatAge < 0.3f || ( m_demo && m_bump > 0 ) ) tutorialEvent( c, "paired" );
    if ( m_streak >= 3 || ( m_demo && m_bump > 4 ) ) tutorialEvent( c, "streak" );
    if ( r.m_kind == 2 ) tutorialEvent( c, "airring" );
    if ( m_popTapQ >= 0.0f || ( m_demo && m_jumpOn >= 0 ) ) tutorialEvent( c, "airpop" );
    if ( r.m_kind == 3 && r.m_until < 1.0f ) tutorialEvent( c, "landring" );
    if ( m_landTapped || ( m_demo && m_run.m_airTime[0] > 0.0f && !m_airborne ) ) tutorialEvent( c, "landtap" );
}

void Moguls::drawCueHud( SportContextS &c )
{
    // The ring round the action button: the next pair of bumps, a lip, the landing; its verdict above it.
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, good = goodColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const CueWindowS  win = cueWindow( m_difficulty );
    const Vector2     cueAt = { w * 0.5f, hgt * 0.76f };
    const CueNowS     r = cueNow();
    CueS              cue;
    cue.m_centre = cueAt;
    cue.m_scale = s * 1.35f;
    cue.m_lead = std::min( win.m_lead + 0.25f, 0.9f );
    cue.m_perfect = win.m_perfect;
    cue.m_late = win.m_good;
    if ( r.m_kind != 0 && r.m_until < cue.m_lead + 0.6f )
    {
        cue.m_until = r.m_until;
        drawCue( cue );
        drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
        const char *what = r.m_kind == 1 ? L( "Takt", "Beat" ) : r.m_kind == 2 ? L( "Absprung", "Take-off" ) : L( "Landung", "Landing" );
        ui.text( what, w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
    }
    else if ( m_phase == PhaseE::RUN )
        drawCueGlyph( ui, cueAt, s * 1.35f, act, false, 80.0f );
    if ( m_verdict != CueVerdictE::NONE ) drawCueVerdict( ui, m_verdict, m_verdictAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_assistAbsorb && m_phase == PhaseE::RUN )
        ui.text( L( "Takt: automatisch", "Beat: automatic" ), w * 0.5f, cueAt.y + 88 * s, 18 * s, good, AlignE::CENTER );
    else if ( m_streak >= 3 && m_phase == PhaseE::RUN )
        ui.text( std::to_string( m_streak ) + L( " im Takt", " in the beat" ), w * 0.5f, cueAt.y + 88 * s, 18 * s, dim, AlignE::CENTER );
}

void Moguls::drawRings3D( Renderer &r )
{
    // The ring lies on the snow where the beat is: closing round the next pair's first bump, the lip, the landing.
    (void)r;
    const CueNowS cue = cueNow();
    if ( cue.m_kind == 0 || cue.m_until > 1.2f ) return;
    float x = 0.0f;
    if ( cue.m_kind == 3 )
        x = world( m_s + m_v * cue.m_until, 0.0f, 0.0f ).x;
    else
        x = world( cue.m_s, 0.0f, 0.0f ).x;
    const float z = cue.m_kind == 3 ? m_z : m_line;
    drawCueRing3D( x, z, terrainY( x, z ) + 0.55f, cue.m_until, 1.0f, false, [this]( float xx, float zz ) { return terrainY( xx, zz ) + 0.55f; } );
}

// ---------------------------------------------------------------------------------------------------------------------
// The fall.

float Moguls::worldGround( float x, float z ) const
{
    // The centreline's point at this x (it runs on along +x), the bumps over it along the slope's normal.
    if ( m_cx.size() < 2 ) return 0.0f;
    const auto   it = std::lower_bound( m_cx.begin(), m_cx.end(), x );
    const size_t i = static_cast<size_t>(
        std::clamp<std::ptrdiff_t>( it - m_cx.begin(), 1, static_cast<std::ptrdiff_t>( m_cx.size() ) - 1 ) );
    const float f = clampf( ( x - m_cx[i - 1] ) / std::max( m_cx[i] - m_cx[i - 1], 1e-4f ), 0.0f, 1.0f );
    const float s = m_sMin + 0.1f * ( static_cast<float>( i - 1 ) + f );
    return lerpf( m_cy[i - 1], m_cy[i], f ) + bumpAt( s, z ) / std::max( std::cos( angleAt( s ) ), 0.3f );
}

void Moguls::startFall()
{
    // Short of the rotation: thrown onto the back over the bumps with the run's speed; quick, the run goes on: up
    // again by the time the slide is over.
    const float  a = angleAt( m_s );
    TumbleStartS ts;
    ts.m_frame = bodyMatrix();
    ts.m_vel = Vector3{ std::cos( a ), -std::sin( a ), 0.0f } * std::max( m_v, 3.0f ) + Vector3{ 0.0f, 0.0f, m_vz };
    ts.m_side = m_vz > 0.0f ? -1.0f : 1.0f;
    ts.m_cause = TumbleCauseE::BACK;
    ts.m_gear = TumbleGearE::SKIS;
    ts.m_seed = static_cast<unsigned>( m_s * 7.0f ) + static_cast<unsigned>( m_run.m_falls ) * 41u + 9u;
    ts.m_spin = clampf( m_v / 12.0f, 0.5f, 1.1f );
    ts.m_quick = true;
    ts.m_upBy = 1.65f;
    ts.m_face = { std::cos( a ), -std::sin( a ), 0.0f };
    m_body.tumble().start(
        ts, []( const void *g, float x, float z ) { return static_cast<const Moguls *>( g )->worldGround( x, z ); }, this );
    m_fallClock = 0.0f;
}

}   // namespace coldgold
