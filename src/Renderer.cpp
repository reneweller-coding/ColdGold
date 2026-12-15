/**
 * @file Renderer.cpp
 * @brief Shaders and per-frame light.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "Config.h"
#include "GlExtra.h"
#include "Lang.h"
#include "LoadTimes.h"
#include "Props.h"
#include "MeshBuilder.h"
#include "Shaders.h"
#include "Ui.h"

#include <rlgl.h>

#include <algorithm>
#include <numeric>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

namespace coldgold
{

namespace
{

/**
 * @brief A colour as a vector 0..1.
 * @param[in] c  the colour
 * @return rgb
 */
Vector3 rgb( Color c )
{
    return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
}

/**
 * @brief The GPU's time per stage of the frame, for measuring the graphics' cost (only with the environment variable
 *        COLDGOLD_GPU_TIMES set): a time stamp after each stage, read a few frames later so nothing waits for them,
 *        the means printed when the renderer shuts down.
 */
struct GpuTimesS
{
    static constexpr int Frames = 4;             ///< frames in flight (their stamps are read this many frames late)
    static constexpr int Marks = 24;             ///< stamps a frame at most
    unsigned    m_ids[Frames][Marks] = {};       ///< the queries
    const char *m_names[Frames][Marks] = {};     ///< the stage each stamp ends (null: the frame's start)
    int         m_count[Frames] = {};            ///< stamps made in that frame
    int         m_slot = 0;                      ///< the frame being recorded
    bool        m_on = false;                    ///< measuring
    bool        m_started = false;               ///< this frame has its first stamp
    long        m_frames = 0;                    ///< frames read
    std::vector<std::pair<std::string, double>> m_sum;   ///< milliseconds per stage, summed, in the order first seen
    std::vector<std::vector<float>> m_each;      ///< per stage (as m_sum): its time in every frame it ran
    std::vector<float>              m_totals;    ///< the whole GPU time of every frame (for the percentiles)
    std::vector<std::string>        m_trace;     ///< COLDGOLD_GPU_TIMES=2: one line of stage times per frame
};

GpuTimesS g_gpu;   ///< the measurement

/** @brief Starts measuring if asked for (COLDGOLD_GPU_TIMES) and the driver has time stamps. */
void gpuInit()
{
    if ( !std::getenv( "COLDGOLD_GPU_TIMES" ) || !glExtra().timers() ) return;
    for ( auto &frame : g_gpu.m_ids ) glExtra().genQueries( GpuTimesS::Marks, frame );
    g_gpu.m_on = true;
}

/**
 * @brief A time stamp: the stage named has ended (the first of a frame marks its start).
 * @param[in] stage  the stage's name (null: the frame's start)
 */
void gpuStamp( const char *stage )
{
    int &n = g_gpu.m_count[g_gpu.m_slot];
    if ( n >= GpuTimesS::Marks ) return;
    rlDrawRenderBatchActive();
    glExtra().queryCounter( g_gpu.m_ids[g_gpu.m_slot][n], gl::Timestamp );
    g_gpu.m_names[g_gpu.m_slot][n] = stage;
    ++n;
}

/** @brief The frame's drawing begins (once a frame; later calls do nothing). */
void gpuStart()
{
    if ( !g_gpu.m_on || g_gpu.m_started ) return;
    g_gpu.m_started = true;
    gpuStamp( nullptr );
}

/**
 * @brief A stage has ended.
 * @param[in] stage  its name
 */
void gpuMark( const char *stage )
{
    if ( !g_gpu.m_on || !g_gpu.m_started ) return;
    gpuStamp( stage );
}

/** @brief The frame has ended: the next slot, whose stamps (made a few frames ago) are read now if they are ready. */
void gpuEnd()
{
    if ( !g_gpu.m_on || !g_gpu.m_started ) return;
    g_gpu.m_started = false;
    g_gpu.m_slot = ( g_gpu.m_slot + 1 ) % GpuTimesS::Frames;
    int &n = g_gpu.m_count[g_gpu.m_slot];
    if ( n < 2 )
    {
        n = 0;
        return;
    }
    int ready = 0;
    glExtra().getQueryObjectiv( g_gpu.m_ids[g_gpu.m_slot][n - 1], gl::QueryResultAvailable, &ready );
    if ( ready )
    {
        uint64_t prev = 0;
        uint64_t first = 0;
        std::string line;
        for ( int k = 0; k < n; ++k )
        {
            uint64_t t = 0;
            glExtra().getQueryObjectui64v( g_gpu.m_ids[g_gpu.m_slot][k], gl::QueryResult, &t );
            if ( k == 0 ) first = t;
            if ( k > 0 )
            {
                const std::string name = g_gpu.m_names[g_gpu.m_slot][k];
                auto              it = std::find_if( g_gpu.m_sum.begin(), g_gpu.m_sum.end(),
                                                     [&]( const auto &s ) { return s.first == name; } );
                if ( it == g_gpu.m_sum.end() )
                {
                    it = g_gpu.m_sum.insert( g_gpu.m_sum.end(), { name, 0.0 } );
                    g_gpu.m_each.emplace_back();
                }
                it->second += static_cast<double>( t - prev ) * 1e-6;
                if ( std::getenv( "COLDGOLD_GPU_TIMES" )[0] == '2' )
                {
                    char buf[64];
                    std::snprintf( buf, sizeof buf, " %s=%.2f", name.c_str(), static_cast<double>( t - prev ) * 1e-6 );
                    line += buf;
                }
                g_gpu.m_each[static_cast<size_t>( it - g_gpu.m_sum.begin() )].push_back(
                    static_cast<float>( static_cast<double>( t - prev ) * 1e-6 ) );
            }
            prev = t;
        }
        if ( !line.empty() )
        {
            char buf[48];
            std::snprintf( buf, sizeof buf, " total=%.2f", static_cast<double>( prev - first ) * 1e-6 );
            g_gpu.m_trace.push_back( line + buf );
        }
        g_gpu.m_totals.push_back( static_cast<float>( static_cast<double>( prev - first ) * 1e-6 ) );
        ++g_gpu.m_frames;
    }
    n = 0;
}

/** @brief The means per stage, printed (one line, like the --bench line), and the queries freed. */
void gpuPrint()
{
    if ( !g_gpu.m_on ) return;
    if ( g_gpu.m_frames > 0 )
    {
        double total = 0.0;
        std::printf( "GPU frames=%ld", g_gpu.m_frames );
        for ( const auto &s : g_gpu.m_sum )
        {
            std::printf( " %s=%.3fms", s.first.c_str(), s.second / g_gpu.m_frames );
            total += s.second;
        }
        std::printf( " total=%.3fms\n", total / g_gpu.m_frames );
        // Where the spikes come from: per stage the frames it ran in, its mean there, its 99th percentile and maximum.
        for ( size_t i = 0; i < g_gpu.m_sum.size(); ++i )
        {
            auto v = g_gpu.m_each[i];
            std::sort( v.begin(), v.end() );
            std::printf( "GPUSTAGE %s ran=%zu mean=%.3f p99=%.3f max=%.3f\n", g_gpu.m_sum[i].first.c_str(), v.size(),
                         g_gpu.m_sum[i].second / static_cast<double>( v.size() ), v[v.size() * 99 / 100], v.back() );
        }
        // The frames over 12 ms after the start (the first ones load shaders), with the frame before (what ran when
        // it spiked); COLDGOLD_GPU_TIMES=2 only.
        {
            int         shown = 0;
            const char *over = std::getenv( "COLDGOLD_GPU_SLOW" );   // the threshold in ms (default 12)
            const float limit = over ? static_cast<float>( std::atof( over ) ) : 12.0f;
            for ( size_t i = 150; i < g_gpu.m_trace.size() && i < g_gpu.m_totals.size() && shown < 14; ++i )
                if ( g_gpu.m_totals[i] > limit )
                {
                    std::printf( "GPUSLOW %zu%s\n", i - 1, g_gpu.m_trace[i - 1].c_str() );
                    std::printf( "GPUSLOW %zu%s\n", i, g_gpu.m_trace[i].c_str() );
                    ++shown;
                }
        }
        if ( std::getenv( "COLDGOLD_GPU_TIMES" )[0] == '2' )
        {
            // The GPU time over the run: the mean of every 50 frames (a stretch of track that costs more shows here).
            std::printf( "GPUSERIES" );
            for ( size_t i = 0; i + 50 <= g_gpu.m_totals.size(); i += 50 )
                std::printf( " %.1f", std::accumulate( g_gpu.m_totals.begin() + static_cast<long>( i ),
                                                       g_gpu.m_totals.begin() + static_cast<long>( i ) + 50, 0.0f ) /
                                          50.0f );
            std::printf( "\n" );
        }
        auto t = g_gpu.m_totals;
        std::sort( t.begin(), t.end() );
        if ( !t.empty() )
            std::printf( "GPUTOTAL p50=%.3f p95=%.3f p99=%.3f max=%.3f\n", t[t.size() / 2], t[t.size() * 95 / 100],
                         t[t.size() * 99 / 100], t.back() );
        std::fflush( stdout );
    }
    for ( auto &frame : g_gpu.m_ids ) glExtra().deleteQueries( GpuTimesS::Marks, frame );
    g_gpu = {};
}

/**
 * @brief Draws a texture over the whole of the current target (in the frame's orientation: the uv of every target
 *        of the post-processing are the same place on the screen).
 * @param[in] tex  the texture (texture0)
 * @param[in] w    the target's width
 * @param[in] h    the target's height
 */
void fullScreen( const Texture2D &tex, float w, float h )
{
    const float tw = static_cast<float>( tex.width ), th = static_cast<float>( tex.height );
    DrawTexturePro( tex, { 0, 0, tw, -th }, { 0, 0, w, h }, { 0, 0 }, 0.0f, WHITE );
}

constexpr unsigned SampleAlphaToCoverage = 0x809E;   ///< GL_SAMPLE_ALPHA_TO_COVERAGE (the trees' edges, multisampled)
constexpr float PanoramaRadius = 6000.0f;   ///< the panorama's ring round the eye (m; inside the far clip plane)

unsigned g_skySeed = 0;   ///< the seed of the competition whose weather was asked for last (eventWeather())
Vector3  g_storm{};       ///< the storm's push on the snowfall (stormDrift())

/// The wind's way over the ground (x, z): the trees lean, the clouds and their shadows drift, the snow drives along it.
constexpr Vector2 WindDir = { 0.80f, 0.60f };

/**
 * @brief A storm's gusts: slow swells with quicker surges on them, the same for the snow, the trees and the haze.
 * @param[in] time  seconds
 * @return 0 a lull .. 1 a gust
 */
float gust( float time )
{
    const float g = 0.55f * std::sin( time * 0.53f ) + 0.30f * std::sin( time * 1.37f + 1.3f ) +
                    0.15f * std::sin( time * 3.1f + 0.4f );
    return smooth01( 0.5f + 0.5f * g );
}

/**
 * @param[in] light  the light
 * @param[in] time   seconds
 * @return how much the trees sway now (its wind, in a storm with the gusts)
 */
float swayNow( const LightS &light, float time )
{
    return light.m_gale > 0.0f ? light.m_wind * ( 0.65f + 0.6f * gust( time ) ) : light.m_wind;
}

/**
 * @param[in] h  a number
 * @return a value 0 .. 1 mixed from it
 */
float unit( uint32_t h )
{
    h ^= h >> 16;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return static_cast<float>( h & 0xFFFFFFu ) / static_cast<float>( 0x1000000 );
}

/** @brief The six planes of a view's frustum (a, b, c, d: inside where a x + b y + c z + d >= 0). */
struct FrustumS
{
    Vector4 m_planes[6];   ///< left, right, below, above, near, far
};

/**
 * @param[in] vp  the view and projection (raylib's order: the view first)
 * @return its frustum's planes
 */
FrustumS frustumOf( const Matrix &vp )
{
    // The rows of the matrix that takes a point to clip space; each plane is the last row plus or minus another.
    const Vector4 r0 = { vp.m0, vp.m4, vp.m8, vp.m12 }, r1 = { vp.m1, vp.m5, vp.m9, vp.m13 };
    const Vector4 r2 = { vp.m2, vp.m6, vp.m10, vp.m14 }, r3 = { vp.m3, vp.m7, vp.m11, vp.m15 };
    auto          add = []( Vector4 a, Vector4 b, float s )
    { return Vector4{ a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w }; };
    FrustumS f;
    f.m_planes[0] = add( r3, r0, 1.0f );
    f.m_planes[1] = add( r3, r0, -1.0f );
    f.m_planes[2] = add( r3, r1, 1.0f );
    f.m_planes[3] = add( r3, r1, -1.0f );
    f.m_planes[4] = add( r3, r2, 1.0f );
    f.m_planes[5] = add( r3, r2, -1.0f );
    for ( Vector4 &p : f.m_planes )
    {
        const float len = std::sqrt( p.x * p.x + p.y * p.y + p.z * p.z );
        if ( len > 1e-9f ) p = { p.x / len, p.y / len, p.z / len, p.w / len };
    }
    return f;
}

/**
 * @param[in] f       a frustum
 * @param[in] centre  a sphere's middle
 * @param[in] radius  its radius
 * @return some of the sphere is inside
 */
bool sphereIn( const FrustumS &f, Vector3 centre, float radius )
{
    for ( const Vector4 &p : f.m_planes )
        if ( p.x * centre.x + p.y * centre.y + p.z * centre.z + p.w < -radius ) return false;
    return true;
}

/**
 * @brief A mesh with its repeated vertices merged and drawn by an index (the trees' shapes: a card's corners are
 *        shared by its triangles, so the vertex stage runs half as often per instance).
 * @param[in] m  a mesh built triangle by triangle (freed)
 * @return the same mesh, indexed (as it was if it is too large for 16-bit indices)
 */
Mesh indexed( Mesh m )
{
    if ( m.vertexCount == 0 || m.vertexCount > 65535 ) return m;
    std::vector<unsigned short> index;   // per vertex: the one kept for it

    std::vector<int>            keep;
    auto                        same = [&]( int a, int b )
    {
        return std::memcmp( m.vertices + 3 * a, m.vertices + 3 * b, 3 * sizeof( float ) ) == 0 &&
               std::memcmp( m.normals + 3 * a, m.normals + 3 * b, 3 * sizeof( float ) ) == 0 &&
               std::memcmp( m.texcoords + 2 * a, m.texcoords + 2 * b, 2 * sizeof( float ) ) == 0 &&
               std::memcmp( m.colors + 4 * a, m.colors + 4 * b, 4 ) == 0;
    };
    for ( int v = 0; v < m.vertexCount; ++v )
    {
        int at = -1;
        // A card's corners repeat within its own few triangles: a short look back finds them.
        for ( int k = static_cast<int>( keep.size() ) - 1; k >= 0 && k >= static_cast<int>( keep.size() ) - 12; --k )
            if ( same( keep[k], v ) )
            {
                at = k;
                break;
            }
        if ( at < 0 )
        {
            at = static_cast<int>( keep.size() );
            keep.push_back( v );
        }
        index.push_back( static_cast<unsigned short>( at ) );
    }
    Mesh out = {};
    out.vertexCount = static_cast<int>( keep.size() );
    out.triangleCount = m.vertexCount / 3;
    out.vertices = static_cast<float *>( MemAlloc( out.vertexCount * 3 * sizeof( float ) ) );
    out.normals = static_cast<float *>( MemAlloc( out.vertexCount * 3 * sizeof( float ) ) );
    out.texcoords = static_cast<float *>( MemAlloc( out.vertexCount * 2 * sizeof( float ) ) );
    out.colors = static_cast<unsigned char *>( MemAlloc( out.vertexCount * 4 ) );
    out.indices =
        static_cast<unsigned short *>( MemAlloc( static_cast<unsigned>( index.size() * sizeof( unsigned short ) ) ) );
    for ( int i = 0; i < out.vertexCount; ++i )
    {
        std::memcpy( out.vertices + 3 * i, m.vertices + 3 * keep[i], 3 * sizeof( float ) );
        std::memcpy( out.normals + 3 * i, m.normals + 3 * keep[i], 3 * sizeof( float ) );
        std::memcpy( out.texcoords + 2 * i, m.texcoords + 2 * keep[i], 2 * sizeof( float ) );
        std::memcpy( out.colors + 4 * i, m.colors + 4 * keep[i], 4 );
    }
    std::memcpy( out.indices, index.data(), index.size() * sizeof( unsigned short ) );
    UnloadMesh( m );
    UploadMesh( &out, false );
    return out;
}

/**
 * @param[in] source  a fragment program
 * @return it with TREES defined (the forests' variant)
 */
std::string withTrees( const char *source )
{
    std::string  s = source;
    const size_t at = s.find( "#version 330" );
    if ( at != std::string::npos ) s.insert( at + 12, "\n#define TREES 1" );
    return s;
}

}   // namespace

LightS lightPreset( int kind )
{
    LightS l;
    // The noon's grading: hardly any, a touch of contrast and colour, a clear blue in the shadows.
    l.m_grade = { { 0.0f, 0.004f, 0.012f }, { 1.0f, 1.0f, 1.0f }, 1.04f, 1.03f, 0.15f };
    switch ( kind )
    {
    case 1:   // sunset: a low warm sun ahead, a pink horizon
        l.m_sunDir = { 0.55f, 0.17f, 0.55f };
        l.m_sunColor = { 1.08f, 0.82f, 0.62f };
        l.m_skyAmbient = { 0.44f, 0.47f, 0.62f };
        l.m_groundAmbient = { 0.44f, 0.42f, 0.46f };
        l.m_fogColor = { 0.80f, 0.66f, 0.62f };
        l.m_fogDensity = 0.00036f;
        l.m_zenith = { 0.16f, 0.22f, 0.50f };
        l.m_horizon = { 1.00f, 0.60f, 0.42f };
        l.m_clouds = 0.3f;
        l.m_shadow = 0.8f;
        l.m_wind = 0.2f;
        l.m_bank = 0.010f;   // evening mist in the valley
        l.m_alpenglow = 0.85f;
        // Golden: warm light, the shadows a little warm too, rich colours.
        l.m_grade = { { 0.018f, 0.008f, 0.0f }, { 1.06f, 0.99f, 0.87f }, 1.08f, 1.04f, 0.19f };
        break;
    case 2:   // night: floodlights from high above, a dark valley around the lit arena, stars
        l.m_sunDir = { 0.12f, 0.92f, 0.30f };
        l.m_sunColor = { 0.92f, 0.92f, 0.98f };
        l.m_skyAmbient = { 0.30f, 0.32f, 0.42f };
        l.m_groundAmbient = { 0.30f, 0.30f, 0.36f };
        l.m_fogColor = { 0.04f, 0.06f, 0.11f };
        l.m_fogDensity = 0.0009f;
        l.m_zenith = { 0.01f, 0.02f, 0.06f };
        l.m_horizon = { 0.05f, 0.08f, 0.16f };
        l.m_night = 1.0f;
        l.m_clouds = 0.0f;
        l.m_snow = 1.4f;
        l.m_shadow = 0.75f;
        {
            // The clear night's sky: a competition of a series has its own, else each day its own. The moon low
            // over the mountains ahead, between a slim crescent and nearly full; northern lights in about every
            // third night.
            const uint32_t seed = g_skySeed ? g_skySeed : static_cast<uint32_t>( std::time( nullptr ) / 86400 );
            const float    turn = ( unit( seed * 2654435761u + 11u ) - 0.5f ) * 1.1f;
            const float    high = 0.30f + 0.25f * unit( seed * 40503u + 5u );
            l.m_moonDir = { 0.71f * ( std::cos( turn ) - std::sin( turn ) ), high,
                            0.71f * ( std::sin( turn ) + std::cos( turn ) ) };
            l.m_moon = 0.14f + 0.72f * unit( seed * 69069u + 1u );
            l.m_aurora = unit( seed * 1103515245u + 12345u ) < 0.34f ? 0.6f + 0.4f * unit( seed * 7919u + 3u ) : 0.0f;
        }
        // Deep blue: the dark parts sink into blue, the floodlit snow stays white, the colours a little quieter.
        l.m_grade = { { 0.0f, 0.010f, 0.034f }, { 0.95f, 0.98f, 1.05f }, 0.94f, 1.06f, 0.24f };
        break;
    case 3:   // overcast: no sun to speak of, a white sky, snow falling
        l.m_sunDir = { 0.2f, 0.8f, 0.3f };
        l.m_sunColor = { 0.34f, 0.35f, 0.37f };
        l.m_skyAmbient = { 0.84f, 0.86f, 0.90f };
        l.m_groundAmbient = { 0.62f, 0.63f, 0.67f };
        l.m_fogColor = { 0.74f, 0.76f, 0.80f };
        l.m_fogDensity = 0.0011f;
        l.m_zenith = { 0.62f, 0.65f, 0.70f };
        l.m_horizon = { 0.78f, 0.80f, 0.84f };
        l.m_clouds = 1.0f;
        l.m_snow = 3.0f;
        l.m_shadow = 0.35f;
        l.m_wind = 0.75f;
        l.m_bank = 0.005f;
        // Flat and grey: the blacks lifted into a cool grey, the colours pale, little contrast.
        l.m_grade = { { 0.030f, 0.032f, 0.038f }, { 0.97f, 0.98f, 1.0f }, 0.80f, 0.92f, 0.12f };
        break;
    case 4:   // changing: sun between big clouds, their shadows drifting over the snow, a gusty wind
        l.m_sunColor = { 0.98f, 0.93f, 0.84f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.55f;
        l.m_cloudShadow = 0.6f;
        l.m_wind = 0.7f;
        l.m_snow = 0.35f;
        l.m_grade = { { 0.0f, 0.004f, 0.014f }, { 1.0f, 1.0f, 1.01f }, 1.02f, 1.03f, 0.16f };
        break;
    case 6:   // a blizzard: no sun, grey-white all round, the snow driven sideways in gusts, the trees bending
        l.m_sunDir = { 0.2f, 0.8f, 0.3f };
        l.m_sunColor = { 0.24f, 0.25f, 0.27f };
        l.m_skyAmbient = { 0.80f, 0.83f, 0.88f };
        l.m_groundAmbient = { 0.62f, 0.64f, 0.68f };
        l.m_fogColor = { 0.76f, 0.78f, 0.82f };
        l.m_fogDensity = 0.0055f;
        l.m_zenith = { 0.60f, 0.63f, 0.68f };
        l.m_horizon = { 0.74f, 0.76f, 0.80f };
        l.m_clouds = 1.0f;
        l.m_snow = 4.2f;
        l.m_shadow = 0.2f;
        l.m_wind = 2.0f;
        l.m_gale = 13.0f;
        // Flat and cold: the darks lifted into a blue-grey, the colours drained.
        l.m_grade = { { 0.036f, 0.042f, 0.054f }, { 0.95f, 0.97f, 1.0f }, 0.70f, 0.88f, 0.20f };
        break;
    case 7:   // sunrise: the sun just up on the other side, gold and orange over the horizon, long soft shadows
        l.m_sunDir = { -0.62f, 0.25f, -0.52f };
        l.m_sunColor = { 1.20f, 0.92f, 0.74f };
        l.m_skyAmbient = { 0.52f, 0.54f, 0.66f };
        l.m_groundAmbient = { 0.54f, 0.50f, 0.48f };
        l.m_fogColor = { 0.88f, 0.78f, 0.68f };
        l.m_fogDensity = 0.00034f;
        l.m_zenith = { 0.24f, 0.36f, 0.64f };
        l.m_horizon = { 1.00f, 0.70f, 0.48f };
        l.m_clouds = 0.2f;
        l.m_shadow = 0.85f;
        l.m_wind = 0.1f;
        l.m_snow = 0.0f;
        l.m_bank = 0.020f;   // morning mist in the valley
        l.m_alpenglow = 1.0f;
        // A clear cold morning: a little blue in the deepest shadows only, the snow in the light a warm cream (it was
        // pink and violet: the blue lift and the pink tint together).
        l.m_grade = { { 0.004f, 0.010f, 0.026f }, { 1.02f, 1.00f, 0.97f }, 1.05f, 1.03f, 0.18f };
        break;
    case 5:   // fog in the valley: sun above a white sea lying round the outrun, hardly a breath of wind
        l.m_fogColor = { 0.82f, 0.85f, 0.91f };
        l.m_horizon = { 0.80f, 0.85f, 0.93f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.1f;
        l.m_bank = 0.035f;
        l.m_wind = 0.12f;
        l.m_snow = 0.0f;
        // Soft: the white of the fog lifts the darks, the colours a little milky.
        l.m_grade = { { 0.020f, 0.022f, 0.030f }, { 1.0f, 1.0f, 1.02f }, 0.92f, 0.95f, 0.13f };
        break;
    default: break;
    }
    return l;
}

Vector3 stormDrift()
{
    return g_storm;
}

float panoramaGround( Vector3 eye, float reach, const std::function<float( float, float )> &height )
{
    float lowest = 1e9f;
    for ( int i = 0; i < 72; ++i )
    {
        const float a = static_cast<float>( i ) / 72.0f * 2.0f * Pi;
        float       horizon = -1e9f;
        for ( float r = 60.0f; r <= reach; r += std::max( 20.0f, r * 0.04f ) )
            horizon =
                std::max( horizon, ( height( eye.x + r * std::cos( a ), eye.z + r * std::sin( a ) ) - eye.y ) / r );
        lowest = std::min( lowest, horizon );
    }
    // The ring is 6 km round the eye (drawPanorama()); a little lower still, so no seam of sky shows over the rim.
    return eye.y + lowest * PanoramaRadius - 20.0f;
}

int eventWeather( int own, unsigned seed )
{
    g_skySeed = seed;   // its night sky (lightPreset())
    if ( seed == 0 || own == W_NIGHT ) return own;   // a floodlit night stays one (and no night where no lamps are)
    uint32_t h = seed * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    if ( h % 100u < 40u ) return own;
    // Now and then a blizzard or a sunrise (from other bits, so the rest keep the weather they always had).
    if ( ( h >> 20 ) % 100u < 12u ) return ( h >> 28 ) & 1u ? W_BLIZZARD : W_SUNRISE;
    static constexpr int Others[6] = { W_DAY, W_CHANGING, W_SNOW, W_FOG, W_SUNSET, W_CHANGING };
    return Others[( h >> 8 ) % 6u];
}

const char *weatherName( int kind )
{
    switch ( kind )
    {
    case W_SUNSET: return L( "Abendsonne", "evening sun" );
    case W_NIGHT: return L( "Flutlicht", "floodlights" );
    case W_SNOW: return L( "Schneefall", "snowfall" );
    case W_CHANGING: return L( "wechselhaft", "sun and clouds" );
    case W_FOG: return L( "Nebel im Tal", "valley fog" );
    case W_BLIZZARD: return L( "Schneesturm", "blizzard" );
    case W_SUNRISE: return L( "Sonnenaufgang", "sunrise" );
    default: return L( "sonnig", "sunny" );
    }
}

void Renderer::init()
{
    m_lit = LoadShaderFromMemory( LitVs, LitFs );
    m_skin = LoadShaderFromMemory( SkinVs, LitFs );
    // The forests' own lit program: the same with the trees' cut-outs compiled in (see LitFs).
    m_litTree = LoadShaderFromMemory( LitVs, withTrees( LitFs ).c_str() );
    m_litTreeMode = GetShaderLocation( m_litTree, "mode" );
    m_sky = LoadShaderFromMemory( SkyVs, SkyFs );
    m_skin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_skin, "boneMatrices" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_skin, "vertexBoneIds" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_skin, "vertexBoneWeights" );
    m_litMode = GetShaderLocation( m_lit, "mode" );
    m_skinMode = GetShaderLocation( m_skin, "mode" );
    m_litMat = LoadMaterialDefault();
    m_litMat.shader = m_lit;
    m_skyMat = LoadMaterialDefault();
    m_skyMat.shader = m_sky;
    m_dome = GenMeshSphere( 1.0f, 24, 32 );
    const int body = static_cast<int>( SurfaceE::BODY );
    SetShaderValue( m_skin, m_skinMode, &body, SHADER_UNIFORM_INT );
    setShadow( { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1 }, 0.0f );
    setMarks( 0, 0, 0, 0 );
    setSuit( { 30, 90, 200, 255 }, { 240, 240, 245, 255 }, { 20, 40, 110, 255 } );
    setLampLevel( 1.0f );
    setSnowExposure( 1.0f );

    // The shadow pass: the lit programs' vertex stages with a depth-only fragment stage; the map a depth texture.
    m_depth = LoadShaderFromMemory( LitVs, DepthFs );
    m_depthSkin = LoadShaderFromMemory( SkinVs, DepthFs );
    m_depthSkin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_depthSkin, "boneMatrices" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneIds" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneWeights" );
    m_depthMode = GetShaderLocation( m_depth, "mode" );
    m_depthMat = LoadMaterialDefault();
    m_depthMat.shader = m_depth;
    m_depthTree = LoadShaderFromMemory( LitVs, withTrees( DepthFs ).c_str() );
    m_depthTreeMode = GetShaderLocation( m_depthTree, "mode" );
    makeShadowMap( m_shadowRes );
    const int slot = 10, farSlot = 9;
    uniform( "shadowMap", &slot, SHADER_UNIFORM_INT );
    uniform( "shadowMapFar", &farSlot, SHADER_UNIFORM_INT );
    const float off = 0.0f;
    uniform( "shadowOn", &off, SHADER_UNIFORM_FLOAT );
    // The mirrored ice: its picture in slot 11, off until a reflectionPass(); nothing cut away.
    const int     mirrorSlot = 11;
    const Vector4 noMirror = { 0.0f, 0.0f, 0.0f, 0.0f }, keep = { 0.0f, 0.0f, 0.0f, 1.0f };
    uniform( "mirrorTex", &mirrorSlot, SHADER_UNIFORM_INT );
    uniform( "mirrorOn", &noMirror, SHADER_UNIFORM_VEC4 );
    uniform( "clipPlane", &keep, SHADER_UNIFORM_VEC4 );
    uniform( "iceGloss", &off, SHADER_UNIFORM_FLOAT );

    // The post-processing.
    m_down = LoadShaderFromMemory( nullptr, DownFs );
    m_bright = LoadShaderFromMemory( nullptr, BrightFs );
    m_blur = LoadShaderFromMemory( nullptr, BlurFs );
    m_composite = LoadShaderFromMemory( nullptr, CompositeFs );
    m_ao = LoadShaderFromMemory( nullptr, AoFs );
    m_aoBlur = LoadShaderFromMemory( nullptr, AoBlurFs );
    m_shaft = LoadShaderFromMemory( nullptr, ShaftFs );
    m_depthResolve = LoadShaderFromMemory( nullptr, DepthResolveFs );
    loadMark( "renderer: shaders" );
    const int msSlot = 12;
    SetShaderValue( m_depthResolve, GetShaderLocation( m_depthResolve, "depthMs" ), &msSlot, SHADER_UNIFORM_INT );
    // The picture held over a cut in slot 13 (raylib's own texture slots are taken by the composite's other inputs).
    const int heldSlot = 13;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "heldTex" ), &heldSlot, SHADER_UNIFORM_INT );

    // The surfaces' fine detail in slot 13 (the materials' own maps take 0 .. 11, the multisampled depth 12 as
    // another kind of texture).
    const int detailSlot = 13;
    uniform( "detailTex", &detailSlot, SHADER_UNIFORM_INT );
    uniform( "detailOn", &off, SHADER_UNIFORM_FLOAT );
    loadDetail();
    loadMark( "renderer: detail texture" );

    // The boards' atlas in slot 14.
    const int boardSlot = 14;
    uniform( "boardTex", &boardSlot, SHADER_UNIFORM_INT );
    loadBoards();
    loadMark( "renderer: boards" );

    // The panorama: a ring of 128 sides round the eye, the painting from its foot (0) to its top (1), below it a
    // skirt three times as deep that carries the foot's haze down behind the far terrain.
    m_pano = LoadShaderFromMemory( PanoVs, PanoFs );
    m_panoMat = LoadMaterialDefault();
    m_panoMat.shader = m_pano;
    {
        MeshBuilder ring;
        const int   sides = 128;
        for ( int i = 0; i < sides; ++i )
        {
            const float   u0 = static_cast<float>( i ) / sides, u1 = static_cast<float>( i + 1 ) / sides;
            const Vector3 a = { std::cos( u0 * 2.0f * Pi ), 0.0f, std::sin( u0 * 2.0f * Pi ) };
            const Vector3 b = { std::cos( u1 * 2.0f * Pi ), 0.0f, std::sin( u1 * 2.0f * Pi ) };
            for ( const Vector2 band : { Vector2{ -3.0f, 0.0f }, Vector2{ 0.0f, 1.0f } } )
            {
                const Vector3 p[4] = {
                    { a.x, band.x, a.z }, { b.x, band.x, b.z }, { b.x, band.y, b.z }, { a.x, band.y, a.z }
                };
                const Vector2 uv[4] = { { u0, band.x }, { u1, band.x }, { u1, band.y }, { u0, band.y } };
                for ( int k : { 0, 1, 2, 0, 2, 3 } ) ring.vertex( p[k], Vector3Negate( a ), WHITE, uv[k] );
            }
        }
        m_panoRing = ring.build();
    }
    gpuInit();
    initTrees();
    loadMark( "renderer: trees" );
    m_ready = true;
    warmUp();
    loadMark( "renderer: warm-up" );
}

void Renderer::loadDetail()
{
    // One tile of each material, all of a size, one below the other: the layers of an array texture, so each repeats
    // on its own and has its own mipmaps.
    const GlExtraS &g = glExtra();
    if ( !g.arrays() ) return;
    const std::string path = assetsDir() + "/textures/world/detail.png";
    Image             img = LoadImage( path.c_str() );
    if ( img.data == nullptr ) return;   // without it the surfaces stay as they were
    ImageFormat( &img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 );
    const int size = img.width, layers = img.height / std::max( img.width, 1 );
    if ( layers > 0 )
    {
        g.genTextures( 1, &m_detailTex );
        g.bindTexture( gl::Texture2dArray, m_detailTex );
        g.texImage3D( gl::Texture2dArray, 0, static_cast<int>( gl::Rgba8 ), size, size, layers, 0, gl::Rgba,
                      gl::UnsignedByte, img.data );
        g.generateMipmap( gl::Texture2dArray );
        g.texParameteri( gl::Texture2dArray, gl::MinFilter, gl::LinearMipmapLinear );
        g.texParameteri( gl::Texture2dArray, gl::MagFilter, gl::Linear );
        g.texParameteri( gl::Texture2dArray, gl::WrapS, gl::Repeat );
        g.texParameteri( gl::Texture2dArray, gl::WrapT, gl::Repeat );
        // Seen at a grazing angle (the snow ahead, the ice) the tiles stay sharp along the view.
        g.texParameteri( gl::Texture2dArray, gl::MaxAnisotropy, 4 );
        g.bindTexture( gl::Texture2dArray, 0 );
        while ( g.getError && g.getError() != 0 )
        {
        }   // a driver without anisotropy says so; the rest stands
    }
    UnloadImage( img );
}

void Renderer::bindDetail()
{
    // High: three looks (triplanar); medium: one along the surface's main axis; low: none.
    const float on = m_detailTex != 0 ? static_cast<float>( m_quality ) : 0.0f;
    uniform( "detailOn", &on, SHADER_UNIFORM_FLOAT );
    if ( m_detailTex == 0 ) return;
    rlActiveTextureSlot( 13 );
    glExtra().bindTexture( gl::Texture2dArray, m_detailTex );
    rlActiveTextureSlot( 0 );
}

void Renderer::loadBoards()
{
    // Mipmapped and filtered along the view: a fence seen at a grazing angle stays readable.
    m_boards = LoadTexture( ( assetsDir() + "/textures/world/boards.png" ).c_str() );
    if ( m_boards.id == 0 ) return;
    GenTextureMipmaps( &m_boards );
    SetTextureFilter( m_boards, TEXTURE_FILTER_TRILINEAR );
    SetTextureFilter( m_boards, TEXTURE_FILTER_ANISOTROPIC_8X );
}

void Renderer::bindBoards()
{
    // Without the atlas the boards show their vertex colours (white).
    rlActiveTextureSlot( 14 );
    rlEnableTexture( m_boards.id > 0 ? m_boards.id : rlGetTextureIdDefault() );
    rlActiveTextureSlot( 0 );
}

void Renderer::setPanorama( int id, float groundY, float turn )
{
    m_panoId = id >= 0 && id < Panoramas ? id : P_NONE;
    m_panoY = groundY;
    m_panoTurn = turn;
    // The painting is loaded when a venue first asks for it (one at a time; at half its size on low quality).
    const bool half = m_quality == 0;
    if ( !m_ready || m_panoId < 0 || ( m_panoId == m_panoLoaded && half == m_panoHalf ) ) return;
    if ( m_panoTex.id > 0 ) UnloadTexture( m_panoTex );
    m_panoTex = {};
    m_panoLoaded = m_panoId;
    m_panoHalf = half;
    static const char *const Names[Panoramas] = { "alpine", "prealps", "dolomites", "valley", "nordic" };
    const std::string        path = assetsDir() + "/textures/world/pano_" + Names[m_panoId] + ".png";
    Image                    img = LoadImage( path.c_str() );
    if ( img.data == nullptr ) return;   // without it the sky alone, as before
    if ( half ) ImageResize( &img, img.width / 2, img.height / 2 );
    m_panoTex = LoadTextureFromImage( img );
    UnloadImage( img );
    GenTextureMipmaps( &m_panoTex );
    SetTextureFilter( m_panoTex, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_panoTex, TEXTURE_WRAP_REPEAT );
    // Round the circle it repeats; up and down it ends (wrapped, the small mipmaps would bleed its foot over the
    // peaks into the sky).
    const GlExtraS &g = glExtra();
    if ( g.bindTexture && g.texParameteri )
    {
        g.bindTexture( gl::Texture2d, m_panoTex.id );
        g.texParameteri( gl::Texture2d, gl::WrapT, gl::ClampToEdge );
        g.bindTexture( gl::Texture2d, 0 );
    }
    m_panoMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_panoTex;
}

void Renderer::drawPanorama( Vector3 eye )
{
    if ( m_panoId < 0 || m_panoId != m_panoLoaded || m_panoTex.id == 0 ) return;
    // A ring 6 km round the eye (inside the far clip plane, behind every venue's scenery), as tall as its painting's
    // aspect asks (square pixels: make_world_textures.py gives each its height).
    const float radius = PanoramaRadius;
    const float height =
        2.0f * Pi * radius * static_cast<float>( m_panoTex.height ) / static_cast<float>( m_panoTex.width );
    const float turn = m_panoTurn / ( 2.0f * Pi );
    SetShaderValue( m_pano, GetShaderLocation( m_pano, "turn" ), &turn, SHADER_UNIFORM_FLOAT );
    const Matrix m = MatrixMultiply( MatrixScale( radius, height, radius ), MatrixTranslate( eye.x, m_panoY, eye.z ) );
    DrawMesh( m_panoRing, m_panoMat, m );
    rlDrawRenderBatchActive();
}

void Renderer::initTrees()
{
    // The atlas of the branches, the tops and the bark (tools/make_trees.py); without it the cards stay a dark green.
    const std::string path = assetsDir() + "/textures/trees/branches.png";
    Image             atlas = FileExists( path.c_str() ) ? LoadImage( path.c_str() ) : Image{};
    if ( atlas.data == nullptr )
    {
        TraceLog( LOG_WARNING, "RENDERER: %s is missing, the trees are plain", path.c_str() );
        atlas = GenImageColor( 8, 8, { 52, 70, 58, 255 } );
    }
    m_treeAtlas = LoadTextureFromImage( atlas );
    UnloadImage( atlas );
    GenTextureMipmaps( &m_treeAtlas );
    SetTextureFilter( m_treeAtlas, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_treeAtlas, TEXTURE_WRAP_CLAMP );

    // The kinds' shapes, and the trees' lit and depth programs once more for drawing them as instances: the same
    // programs, their model matrix an attribute per instance (raylib's DrawMeshInstanced() takes its location from
    // the model matrix's place).
    m_treeShapes.clear();
    for ( int k = 0; k < TreeKinds; ++k )
    {
        MeshBuilder mb;
        buildTreeShape( mb, k );
        m_treeShapes.push_back( indexed( mb.build() ) );
    }
    m_treeNear.assign( TreeKinds, {} );
    const Shader *programs[2] = { &m_litTree, &m_depthTree };
    Material     *materials[2] = { &m_treeMat, &m_treeDepthMat };
    m_litTreeMat = LoadMaterialDefault();
    m_litTreeMat.shader = m_litTree;
    m_litTreeMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    m_depthTreeMat = LoadMaterialDefault();
    m_depthTreeMat.shader = m_depthTree;
    m_depthTreeMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    for ( int i = 0; i < 2; ++i )
    {
        Shader s = *programs[i];
        std::copy( s.locs, s.locs + 32, m_treeLocs[i] );
        m_treeLocs[i][SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( s, "instanceTransform" );
        s.locs = m_treeLocs[i];
        *materials[i] = LoadMaterialDefault();
        materials[i]->shader = s;
        materials[i]->maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    }
    const int off = 0;
    uniform( "instanced", &off, SHADER_UNIFORM_INT );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "instanced" ), &off, SHADER_UNIFORM_INT );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &off, SHADER_UNIFORM_INT );

    // The far pictures: each kind's shape drawn once from the side into a slot of its own, its colour only (no
    // light, no wind), on a background of its own green with nothing covering it (the mipmaps fade into it).
    const int slotW = 256, slotH = 512;
    m_treePictures = LoadRenderTexture( slotW * TreeKinds, slotH );
    const float   bake = 1.0f, calm = 0.0f;
    const Vector3 still = { 0.8f, 0.6f, 0.0f };
    const int     tree = static_cast<int>( SurfaceE::TREE );
    uniform( "treeBake", &bake, SHADER_UNIFORM_FLOAT );
    uniform( "treeSway", &still, SHADER_UNIFORM_VEC3 );
    uniform( "time", &calm, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_litTree, m_litTreeMode, &tree, SHADER_UNIFORM_INT );
    BeginTextureMode( m_treePictures );
    ClearBackground( { 58, 74, 62, 0 } );
    rlEnableDepthTest();
    rlDisableBackfaceCulling();
    for ( int k = 0; k < TreeKinds; ++k )
    {
        const TreePictureS p = treePicture( k );
        rlDrawRenderBatchActive();
        rlViewport( k * slotW, 0, slotW, slotH );
        rlMatrixMode( RL_PROJECTION );
        rlLoadIdentity();
        rlOrtho( -p.m_halfWidth, p.m_halfWidth, -p.m_below, p.m_height - p.m_below, 0.1, 10.0 );
        rlMatrixMode( RL_MODELVIEW );
        rlLoadIdentity();
        rlMultMatrixf(
            MatrixToFloat( MatrixLookAt( { 0.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } ) ) );
        DrawMesh( m_treeShapes[k], m_litTreeMat, MatrixIdentity() );
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlDisableDepthTest();
    EndTextureMode();
    const float none = 0.0f;
    uniform( "treeBake", &none, SHADER_UNIFORM_FLOAT );
    GenTextureMipmaps( &m_treePictures.texture );
    SetTextureFilter( m_treePictures.texture, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_treePictures.texture, TEXTURE_WRAP_CLAMP );
    for ( Material *m : { &m_treeMat, &m_treeDepthMat, &m_litTreeMat, &m_depthTreeMat } )
        m->maps[MATERIAL_MAP_SPECULAR].texture = m_treePictures.texture;
}

namespace
{

/**
 * @brief A depth map seen from the sun (a shadow map).
 * @param[in,out] map   the map, remade (its depth id 0: failed)
 * @param[in]     size  its width and height
 */
void loadDepthMap( RenderTexture2D &map, int size )
{
    if ( map.id > 0 )
    {
        rlUnloadTexture( map.depth.id );
        rlUnloadFramebuffer( map.id );
        map = {};
    }
    map.id = rlLoadFramebuffer();
    map.texture.width = map.texture.height = size;
    bool ok = map.id > 0;
    if ( ok )
    {
        rlEnableFramebuffer( map.id );
        map.depth.id = rlLoadTextureDepth( size, size, false );
        map.depth.width = map.depth.height = size;
        map.depth.format = 19;
        map.depth.mipmaps = 1;
        rlFramebufferAttach( map.id, map.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        ok = rlFramebufferComplete( map.id );
        rlDisableFramebuffer();
    }
    if ( !ok ) map.depth.id = 0;
}

}   // namespace

void Renderer::makeShadowMap( int size )
{
    loadDepthMap( m_shadowMap, size );
    m_shadowRes = size;
    const float texel = 1.0f / static_cast<float>( size );
    uniform( "shadowTexel", &texel, SHADER_UNIFORM_FLOAT );
}

void Renderer::setQuality( int level )
{
    // High: shadows from a map of 2048, the glow, the speed's blur, smoothed edges. Medium: a map of 1024 (a little
    // softer, a quarter of the work). Low: none of it, the athlete's own soft shadow as before.
    const int size = level >= 2 ? 2048 : 1024;
    if ( level > 0 && size != m_shadowRes ) makeShadowMap( size );
    m_shadowsOn = level > 0 && m_shadowMap.depth.id > 0;
    // The wide cascade, coarser: high 1024 over 600 m, drawn every fourth frame; medium 512 over 440 m, every sixth.
    if ( level > 0 && m_farMap.texture.width != size / 2 ) loadDepthMap( m_farMap, size / 2 );
    m_farRadius = level >= 2 ? 300.0f : 220.0f;
    m_farEvery = level >= 2 ? 4 : 6;
    m_farValid = false;
    m_postOn = level > 0;
    m_quality = std::clamp( level, 0, 2 );
    m_msWanted = level >= 2 ? 4 : level == 1 ? 2 : 0;
    // Medium is the battery tier: the frame is drawn at nine tenths of the screen's size and stretched by the composite
    // (the post-processing's finishing pass runs at the screen's size; the HUD is drawn over it sharp) and without
    // multisampling (the composite's edge smoothing remains). On the Steam Deck that is 36-42 % less GPU time than high.
    m_scale = level == 1 ? 0.9f : 1.0f;
    if ( level == 1 ) m_msWanted = 0;
    // The trees: high shows their shapes to 42 m, medium to 28 m, low to 21 m; beyond, their pictures (baked from the
    // same shapes, they hardly differ there; the shapes' layered cards cost several times a picture's pixels).
    m_treeBand = level >= 2 ? Vector2{ 34.0f, 42.0f } : level == 1 ? Vector2{ 22.0f, 28.0f } : Vector2{ 16.0f, 21.0f };
    if ( const char *b = std::getenv( "TREEBAND" ) )
        std::sscanf( b, "%f,%f", &m_treeBand.x, &m_treeBand.y );   // DEBUGLOOK
}

void Renderer::setLampLevel( float level )
{
    uniform( "lampLevel", &level, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowExposure( float level )
{
    uniform( "snowExposure", &level, SHADER_UNIFORM_FLOAT );
}

namespace
{

/**
 * @brief A depth texture of 24 bits: unsized, the driver chooses (some as few as 16, too coarse for the ambient
 *        occlusion at a grazing angle; the multisampled depth also resolves only into the same format).
 * @param[in] w  width
 * @param[in] h  height
 * @return the texture (0: failed)
 */
unsigned loadDepthTexture( int w, int h )
{
    const GlExtraS &g = glExtra();
    if ( !g.depthTextures() ) return rlLoadTextureDepth( w, h, false );
    unsigned id = 0;
    g.genTextures( 1, &id );
    g.bindTexture( gl::Texture2d, id );
    const int format = static_cast<int>( gl::DepthComponent24 );
    g.texImage2D( gl::Texture2d, 0, format, w, h, 0, gl::DepthComponent, gl::UnsignedInt, nullptr );
    g.texParameteri( gl::Texture2d, gl::MinFilter, gl::Nearest );
    g.texParameteri( gl::Texture2d, gl::MagFilter, gl::Nearest );
    g.texParameteri( gl::Texture2d, gl::WrapS, gl::ClampToEdge );
    g.texParameteri( gl::Texture2d, gl::WrapT, gl::ClampToEdge );
    g.bindTexture( gl::Texture2d, 0 );
    return id;
}

/**
 * @brief A render target, in half floats where the driver has them (light above white survives till the tone curve).
 * @param[in] w      width
 * @param[in] h      height
 * @param[in] depth  with a depth buffer
 * @param[in] hdr    half floats (else 8 bits a channel)
 * @return the target (id 0: failed)
 */
RenderTexture2D loadTarget( int w, int h, bool depth, bool hdr )
{
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    if ( t.id == 0 ) return t;
    rlEnableFramebuffer( t.id );
    const int format = hdr ? PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.id = rlLoadTexture( nullptr, w, h, format, 1 );
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = format;
    t.texture.mipmaps = 1;
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    if ( depth )
    {
        // A depth texture (not a render buffer): the depth of field and the ambient occlusion read it.
        t.depth.id = loadDepthTexture( w, h );
        t.depth.width = w;
        t.depth.height = h;
        t.depth.format = 19;
        t.depth.mipmaps = 1;
        rlFramebufferAttach( t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
    }
    const bool ok = t.texture.id > 0 && rlFramebufferComplete( t.id );
    rlDisableFramebuffer();
    if ( !ok )
    {
        if ( t.texture.id > 0 ) rlUnloadTexture( t.texture.id );
        rlUnloadFramebuffer( t.id );
        return {};
    }
    return t;
}

}   // namespace

void Renderer::warmUp()
{
    RenderTexture2D t = loadTarget( 8, 8, true, true );
    if ( t.id == 0 ) return;
    rlDrawRenderBatchActive();
    BeginTextureMode( t );
    ClearBackground( BLACK );
    // The post-processing's programs over a plain texture (not the target itself).
    const Texture2D plain = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    for ( Shader *s : { &m_down, &m_bright, &m_blur, &m_composite, &m_ao, &m_aoBlur, &m_shaft, &m_depthResolve } )
    {
        BeginShaderMode( *s );
        DrawTexturePro( plain, { 0, 0, 1, 1 }, { 0, 0, 8, 8 }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    // The scenery's, the figures' and the sky's: a sphere in front of a camera.
    Camera3D cam = {};
    cam.position = { 0.0f, 0.0f, -3.0f };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 60.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D( cam );
    Material skin = m_litMat;
    skin.shader = m_skin;
    DrawMesh( m_dome, m_skyMat, MatrixIdentity() );
    DrawMesh( m_dome, m_litMat, MatrixIdentity() );
    DrawMesh( m_dome, skin, MatrixIdentity() );
    EndMode3D();
    EndTextureMode();
    // The depth programs into the shadow map's format.
    if ( m_shadowMap.id > 0 )
    {
        BeginTextureMode( m_shadowMap );
        BeginMode3D( cam );
        Material depthSkin = m_depthMat;
        depthSkin.shader = m_depthSkin;
        DrawMesh( m_dome, m_depthMat, MatrixIdentity() );
        DrawMesh( m_dome, depthSkin, MatrixIdentity() );
        EndMode3D();
        EndTextureMode();
    }
    rlUnloadTexture( t.depth.id );
    rlUnloadTexture( t.texture.id );
    rlUnloadFramebuffer( t.id );
}

void Renderer::ensureTargets()
{
    const int w = std::max( static_cast<int>( GetRenderWidth() * m_scale + 0.5f ), 16 ),
              h = std::max( static_cast<int>( GetRenderHeight() * m_scale + 0.5f ), 16 );
    if ( w == m_rtW && h == m_rtH && m_scene.id > 0 )
    {
        if ( m_msMade != m_msWanted ) makeMultisample( w, h );
        return;
    }
    for ( RenderTexture2D *t : { &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    if ( m_lampsRt.id > 0 )
    {
        rlUnloadTexture( m_lampsRt.texture.id );
        rlUnloadFramebuffer( m_lampsRt.id );
        m_lampsRt = {};
    }
    if ( m_scene.id > 0 ) UnloadRenderTexture( m_scene );
    // The frame in half floats: the sun, glints and lamps keep their brightness for the bloom and the tone curve.
    m_scene = loadTarget( w, h, true, true );
    m_hdr = m_scene.id > 0;
    m_depthTex = m_hdr;
    if ( !m_hdr ) m_scene = LoadRenderTexture( w, h );
    // The lamps' target shares the frame's depth: a lamp behind a stand or a tree stays hidden in the glow too.
    m_lampsRt.id = rlLoadFramebuffer();
    if ( m_lampsRt.id > 0 )
    {
        rlEnableFramebuffer( m_lampsRt.id );
        m_lampsRt.texture.id = rlLoadTexture( nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1 );
        m_lampsRt.texture.width = w;
        m_lampsRt.texture.height = h;
        m_lampsRt.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        m_lampsRt.texture.mipmaps = 1;
        m_lampsRt.depth = m_scene.depth;
        rlFramebufferAttach( m_lampsRt.id, m_lampsRt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
        rlFramebufferAttach( m_lampsRt.id, m_scene.depth.id, RL_ATTACHMENT_DEPTH,
                             m_depthTex ? RL_ATTACHMENT_TEXTURE2D : RL_ATTACHMENT_RENDERBUFFER, 0 );
        if ( !rlFramebufferComplete( m_lampsRt.id ) )
        {
            rlUnloadTexture( m_lampsRt.texture.id );
            rlUnloadFramebuffer( m_lampsRt.id );
            m_lampsRt = {};
        }
        rlDisableFramebuffer();
    }
    m_glowA = loadTarget( w / 4, h / 4, false, m_hdr );
    m_glowB = loadTarget( w / 4, h / 4, false, m_hdr );
    if ( m_glowA.id == 0 ) m_glowA = LoadRenderTexture( w / 4, h / 4 );
    if ( m_glowB.id == 0 ) m_glowB = LoadRenderTexture( w / 4, h / 4 );
    // The ambient occlusion at half the size: the occlusion and the distance in half floats (none without them).
    m_aoA = m_hdr ? loadTarget( w / 2, h / 2, false, true ) : RenderTexture2D{};
    m_aoB = m_hdr ? loadTarget( w / 2, h / 2, false, true ) : RenderTexture2D{};
    // The sun's shafts at a quarter (they are soft); with the frame's depth only.
    m_shaftA = m_hdr ? loadTarget( w / 4, h / 4, false, true ) : RenderTexture2D{};
    m_shaftB = m_hdr ? loadTarget( w / 4, h / 4, false, true ) : RenderTexture2D{};
    for ( RenderTexture2D *t : { &m_scene, &m_lampsRt, &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB } )
        if ( t->id > 0 ) SetTextureFilter( t->texture, TEXTURE_FILTER_BILINEAR );
    // The picture kept over a cut, made now: the first cut would otherwise wait for it.
    if ( m_held.id > 0 ) UnloadRenderTexture( m_held );
    m_held = LoadRenderTexture( w, h );
    SetTextureFilter( m_held.texture, TEXTURE_FILTER_BILINEAR );
    m_rtW = w;
    m_rtH = h;
    makeMultisample( w, h );
}

void Renderer::freeMultisample()
{
    if ( m_ms.id > 0 )
    {
        rlUnloadFramebuffer( m_ms.id );   // and the depth texture attached to it
        glExtra().deleteRenderbuffers( 1, &m_msColor );
    }
    m_ms = {};
    m_msColor = 0;
    m_msSamples = 0;
}

void Renderer::makeMultisample( int w, int h )
{
    // Smoothed edges where the picture is thinnest (ski poles, steering ropes, railings, skis, gate poles): the frame
    // drawn with several samples a pixel into render buffers of the frame's own formats, resolved into its texture and
    // depth before the post-processing (the depth of field, the occlusion and the shafts read that depth). Where the
    // driver cannot (no such buffers, too few samples, the resolve refused), the frame goes straight into its texture
    // as before, smoothed by FXAA alone.
    freeMultisample();
    m_msMade = m_msWanted;
    const GlExtraS &g = glExtra();
    if ( m_msWanted < 2 || !m_hdr || m_scene.id == 0 || !g.multisample() ) return;
    int most = 0;
    g.getIntegerv( gl::MaxSamples, &most );
    const int samples = std::min( m_msWanted, most );
    if ( samples < 2 ) return;
    while ( g.getError() != 0 ) {}
    // The colour in a render buffer (blitted into the frame's texture), the depth in a multisampled texture (its
    // first samples drawn into the frame's depth by DepthResolveFs).
    g.genRenderbuffers( 1, &m_msColor );
    g.bindRenderbuffer( gl::Renderbuffer, m_msColor );
    g.renderbufferStorageMultisample( gl::Renderbuffer, samples, gl::Rgba16f, w, h );
    g.bindRenderbuffer( gl::Renderbuffer, 0 );
    g.genTextures( 1, &m_ms.depth.id );
    g.bindTexture( gl::Texture2dMultisample, m_ms.depth.id );
    g.texImage2DMultisample( gl::Texture2dMultisample, samples, gl::DepthComponent24, w, h, 1 );
    g.bindTexture( gl::Texture2dMultisample, 0 );
    m_ms.id = rlLoadFramebuffer();
    m_ms.texture.width = m_ms.depth.width = w;
    m_ms.texture.height = m_ms.depth.height = h;
    bool ok = m_ms.id > 0 && g.getError() == 0;
    if ( ok )
    {
        rlFramebufferAttach( m_ms.id, m_msColor, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_RENDERBUFFER, 0 );
        rlEnableFramebuffer( m_ms.id );
        g.framebufferTexture2D( gl::Framebuffer, gl::DepthAttachment, gl::Texture2dMultisample, m_ms.depth.id, 0 );
        ok = rlFramebufferComplete( m_ms.id ) && g.getError() == 0;
    }
    if ( ok )
    {
        // One resolve to try: a driver that will not do it says so now, not with a black frame.
        rlViewport( 0, 0, w, h );
        resolveMultisample();
        rlDisableDepthTest();
        ok = g.getError() == 0;
    }
    rlDisableFramebuffer();
    rlViewport( 0, 0, GetRenderWidth(), GetRenderHeight() );
    if ( !ok )
    {
        TraceLog( LOG_WARNING, "RENDERER: no multisampling (%d samples refused), FXAA only", samples );
        if ( m_ms.id == 0 && m_ms.depth.id > 0 ) rlUnloadTexture( m_ms.depth.id );
        freeMultisample();
        return;
    }
    m_msSamples = samples;
    TraceLog( LOG_INFO, "RENDERER: multisampling with %d samples", samples );
}

void Renderer::resolveMultisample()
{
    const GlExtraS &g = glExtra();
    const int       w = m_ms.texture.width, h = m_ms.texture.height;
    // The colour: averaged by a blit.
    rlBindFramebuffer( RL_READ_FRAMEBUFFER, m_ms.id );
    rlBindFramebuffer( RL_DRAW_FRAMEBUFFER, m_scene.id );
    rlBlitFramebuffer( 0, 0, w, h, 0, 0, w, h, gl::ColorBufferBit );
    rlBindFramebuffer( gl::Framebuffer, m_scene.id );
    // The depth: each pixel's first sample, written by a quad over the whole frame (the matrices put aside for it,
    // its corners given in clip space) that always passes the depth test and leaves the colour as it is.
    rlDrawRenderBatchActive();
    const Matrix view = rlGetMatrixModelview(), projection = rlGetMatrixProjection();
    rlSetMatrixModelview( MatrixIdentity() );
    rlSetMatrixProjection( MatrixIdentity() );
    rlEnableDepthTest();
    rlEnableDepthMask();
    g.depthFunc( gl::Always );
    g.colorMask( 0, 0, 0, 0 );
    rlActiveTextureSlot( 12 );
    g.bindTexture( gl::Texture2dMultisample, m_ms.depth.id );
    rlActiveTextureSlot( 0 );
    BeginShaderMode( m_depthResolve );
    rlBegin( RL_QUADS );
    rlColor4ub( 255, 255, 255, 255 );
    rlVertex3f( -1.0f, -1.0f, 0.0f );
    rlVertex3f( 1.0f, -1.0f, 0.0f );
    rlVertex3f( 1.0f, 1.0f, 0.0f );
    rlVertex3f( -1.0f, 1.0f, 0.0f );
    rlEnd();
    rlDrawRenderBatchActive();
    EndShaderMode();
    rlActiveTextureSlot( 12 );
    g.bindTexture( gl::Texture2dMultisample, 0 );
    rlActiveTextureSlot( 0 );
    g.colorMask( 1, 1, 1, 1 );
    g.depthFunc( gl::Lequal );
    rlSetMatrixModelview( view );
    rlSetMatrixProjection( projection );
}


void Renderer::shadowPass( Vector3 focus, float radius, const LightS &light, const std::function<void()> &casters )
{
    if ( !m_shadowsOn || !m_ready ) return;
    m_farNow = false;
    gpuStart();
    // The casters move as in the picture: the crowd, the trees in the wind.
    const Vector3 sway = { WindDir.x, WindDir.y, swayNow( light, m_time ) };
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeSway" ), &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "time" ), &m_time, SHADER_UNIFORM_FLOAT );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    const Vector4 eye = { m_lastEye.x, m_lastEye.y, m_lastEye.z, 1.0f }, face = { sun.x, sun.y, sun.z, 0.0f };
    m_treeSun = sun;
    const Vector2 allFar = { -2.0f, -1.0f };
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeSway" ), &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "time" ), &m_time, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeEye" ), &eye, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeView" ), &face, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeBand" ), &allFar, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeEye" ), &eye, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeView" ), &face, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeBand" ), &allFar, SHADER_UNIFORM_VEC2 );
    // The near cascade: sharp, round the athlete, every frame. The sun's camera is orthographic, 400 m away towards
    // the sun, looking at the focus.
    m_shadowFocus = focus;
    m_shadowRadius = radius;
    m_lightVP = drawDepthMap( m_shadowMap, focus, radius, 400.0f, sun, casters );
    m_shadowValid = true;
    gpuMark( "shadow" );
    // The wide cascade: several hundred metres round what the camera looks at, coarser, so that far trees and stands
    // cast their shadows too. It changes slowly, so it is drawn only every few frames, at once when its middle would
    // have moved far (a cut, a turn) or the sun has moved. Its middle keeps to its texels, so its edges do not crawl.
    if ( m_farMap.depth.id == 0 ) return;
    // Ahead of the camera, level (looking steeply down, the camera's own place).
    const Vector3 level = { m_lastAhead.x, 0.0f, m_lastAhead.z };
    const float   reach = clampf( Vector3Length( level ) * 2.0f, 0.0f, 1.0f ) * m_farRadius * 0.55f;
    Vector3       centre = m_lastEye + ( Vector3Length( level ) > 1e-3f ? Vector3Normalize( level ) : level ) * reach;
    const bool    moved = Vector3Distance( centre, m_farCentre ) > m_farRadius * 0.2f ||
                       Vector3DotProduct( sun, m_farSun ) < 0.999f;
    if ( m_farValid && !moved && ++m_farAge < m_farEvery ) return;
    m_farCentre = centre;
    // To the far map's texels in the sun's view (its right and up), so the grid stays where it was.
    const Vector3 up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( up, sun ) ), above = Vector3CrossProduct( sun, right );
    const float   texel = 2.0f * m_farRadius / static_cast<float>( m_farMap.texture.width );
    const float   along = Vector3DotProduct( centre, right ), high = Vector3DotProduct( centre, above );
    centre = centre - right * ( along - std::round( along / texel ) * texel ) -
             above * ( high - std::round( high / texel ) * texel );
    m_inFarPass = true;
    m_farVP = drawDepthMap( m_farMap, centre, m_farRadius, 1200.0f, sun, casters );
    m_inFarPass = false;
    m_farValid = true;
    m_farNow = true;
    m_farAge = 0;
    m_farSun = sun;
    gpuMark( "shadowFar" );
}

Matrix Renderer::drawDepthMap( const RenderTexture2D &map, Vector3 focus, float radius, float away, Vector3 sun,
                               const std::function<void()> &casters )
{
    Camera3D lc = {};
    lc.target = focus;
    lc.position = focus + sun * away;
    lc.up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    lc.fovy = radius * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlDrawRenderBatchActive();
    BeginTextureMode( map );
    ClearBackground( WHITE );
    rlSetClipPlanes( 1.0, 2.0 * away );
    BeginMode3D( lc );
    const Matrix vp = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    // The map's box (the sun's orthographic view): what lies outside it sideways can drop no shadow into it.
    const FrustumS box = frustumOf( vp );
    std::copy( box.m_planes, box.m_planes + 6, m_cullView );
    m_cullOn = true;
    m_inShadowPass = true;
    casters();
    rlDrawRenderBatchActive();
    m_inShadowPass = false;
    m_cullOn = false;
    EndMode3D();
    EndTextureMode();
    return vp;
}

void Renderer::occlusion()
{
    // High: twelve looks a pixel, blurred over four pixels each way; medium: six, over two. Both at half the size,
    // from the frame's depth, blurred along the surfaces (not across the edges of what stands in front).
    const float hw = static_cast<float>( m_aoA.texture.width ), hh = static_cast<float>( m_aoA.texture.height );
    const Vector2 texel = { 1.0f / static_cast<float>( m_rtW ), 1.0f / static_cast<float>( m_rtH ) };
    const Vector2 proj = { m_proj.m0, m_proj.m5 };
    const int     samples = m_quality >= 2 ? 12 : 6, taps = m_quality >= 2 ? 4 : 2;
    const float   radius = 1.1f;
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "proj" ), &proj, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "samples" ), &samples, SHADER_UNIFORM_INT );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "radius" ), &radius, SHADER_UNIFORM_FLOAT );
    BeginTextureMode( m_aoA );
    BeginShaderMode( m_ao );
    fullScreen( m_scene.depth, hw, hh );
    EndShaderMode();
    EndTextureMode();
    SetShaderValue( m_aoBlur, GetShaderLocation( m_aoBlur, "taps" ), &taps, SHADER_UNIFORM_INT );
    for ( int pass = 0; pass < 2; ++pass )
    {
        RenderTexture2D &from = pass == 0 ? m_aoA : m_aoB, &to = pass == 0 ? m_aoB : m_aoA;
        const Vector2    dir = pass == 0 ? Vector2{ 1.0f / hw, 0.0f } : Vector2{ 0.0f, 1.0f / hh };
        SetShaderValue( m_aoBlur, GetShaderLocation( m_aoBlur, "dir" ), &dir, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        BeginShaderMode( m_aoBlur );
        fullScreen( from.texture, hw, hh );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "ao" );
}

const RenderTexture2D &Renderer::sunShafts()
{
    // The sky round the sun smeared towards each pixel over the whole way, then once more over a third of it (that
    // smooths the steps and the noise): high in 24 and 12 looks, medium in 16 and 8.
    const float   qw = static_cast<float>( m_shaftA.texture.width ), qh = static_cast<float>( m_shaftA.texture.height );
    const Vector2 sun = { m_sunFlare.x, m_sunFlare.y };
    const float   aspect = static_cast<float>( m_rtW ) / static_cast<float>( m_rtH );
    const int     locFirst = GetShaderLocation( m_shaft, "first" );
    const int     locSamples = GetShaderLocation( m_shaft, "samples" );
    const int     locReach = GetShaderLocation( m_shaft, "reach" );
    SetShaderValue( m_shaft, GetShaderLocation( m_shaft, "sun" ), &sun, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_shaft, GetShaderLocation( m_shaft, "aspect" ), &aspect, SHADER_UNIFORM_FLOAT );
    for ( int pass = 0; pass < 2; ++pass )
    {
        const int   first = pass == 0 ? 1 : 0;
        const int   samples = m_quality >= 2 ? ( pass == 0 ? 24 : 12 ) : ( pass == 0 ? 16 : 8 );
        const float reach = pass == 0 ? 1.0f : 0.33f;
        SetShaderValue( m_shaft, locFirst, &first, SHADER_UNIFORM_INT );
        SetShaderValue( m_shaft, locSamples, &samples, SHADER_UNIFORM_INT );
        SetShaderValue( m_shaft, locReach, &reach, SHADER_UNIFORM_FLOAT );
        BeginTextureMode( pass == 0 ? m_shaftA : m_shaftB );
        BeginShaderMode( m_shaft );
        if ( pass == 0 ) SetShaderValueTexture( m_shaft, GetShaderLocation( m_shaft, "depthTex" ), m_scene.depth );
        fullScreen( pass == 0 ? m_scene.texture : m_shaftA.texture, qw, qh );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "shafts" );
    return m_shaftB;
}

void Renderer::composite()
{
    // The ambient occlusion (high and medium), from the frame's depth.
    const bool ao = m_quality >= 1 && m_depthTex && m_aoA.id > 0 && m_aoB.id > 0;
    if ( ao ) occlusion();
    // The sun's shafts and the lens's flare, by day when the sun is in or near the view.
    const bool             sunny = m_quality >= 1 && m_depthTex && m_shaftA.id > 0 && m_shaftB.id > 0;
    const bool             shafts = sunny && m_sunFlare.w > 0.01f;
    const RenderTexture2D &shaftRt = shafts ? sunShafts() : m_shaftA;
    // The bloom: the frame's light above white (the sun, glints on snow and ice, highlights; HDR only) and, at night,
    // the lamps drawn again alone (hidden ones hidden) at a quarter, blurred both ways twice, laid over the picture.
    const float w = static_cast<float>( m_rtW ), h = static_cast<float>( m_rtH );
    const float qw = static_cast<float>( m_glowA.texture.width ), qh = static_cast<float>( m_glowA.texture.height );
    const bool  glow = m_glowNow || m_hdr;
    BeginTextureMode( m_glowA );
    ClearBackground( BLACK );
    if ( glow )
    {
        const Vector2 texel = { 1.0f / w, 1.0f / h };
        const float   threshold = 1.25f, brightGain = m_hdr ? 0.55f : 0.0f, lampGain = m_glowNow ? 2.2f : 0.0f;
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "threshold" ), &threshold, SHADER_UNIFORM_FLOAT );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "brightGain" ), &brightGain, SHADER_UNIFORM_FLOAT );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "lampGain" ), &lampGain, SHADER_UNIFORM_FLOAT );
        BeginShaderMode( m_bright );
        SetShaderValueTexture( m_bright, GetShaderLocation( m_bright, "lamps" ), m_glowNow ? m_lampsRt.texture : m_scene.texture );
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    EndTextureMode();
    for ( int pass = 0; pass < ( glow ? 4 : 0 ); ++pass )
    {
        RenderTexture2D &from = pass % 2 == 0 ? m_glowA : m_glowB, &to = pass % 2 == 0 ? m_glowB : m_glowA;
        const float      reach = pass < 2 ? 1.2f : 2.6f;
        const Vector2    step = pass % 2 == 0 ? Vector2{ reach / qw, 0.0f } : Vector2{ 0.0f, reach / qh };
        SetShaderValue( m_blur, GetShaderLocation( m_blur, "step" ), &step, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        ClearBackground( BLACK );
        BeginShaderMode( m_blur );
        DrawTexturePro( from.texture, { 0, 0, qw, -qh }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "bloom" );
    const Vector2 texel = { 1.0f / w, 1.0f / h };
    const float   strength = glow ? 1.0f : 0.0f;
    const float   tone = m_hdr ? 1.0f : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "toneMap" ), &tone, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "bloomStrength" ), &strength, SHADER_UNIFORM_FLOAT );
    const float blur = m_still ? 0.0f : m_blurAmount;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "blurAmount" ), &blur, SHADER_UNIFORM_FLOAT );
    // The depth of field, when asked for this frame (the replay's long lens, the photo mode).
    const float aperture = m_depthTex ? m_aperture : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "aperture" ), &aperture, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "focusDist" ), &m_focusDist, SHADER_UNIFORM_FLOAT );
    const float aoOn = ao ? 1.0f : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "aoOn" ), &aoOn, SHADER_UNIFORM_FLOAT );
    // The colour grading of the light and the vignette.
    const Vector4 lift = { m_grade.m_lift.x, m_grade.m_lift.y, m_grade.m_lift.z, m_grade.m_vignette };
    const Vector4 gain = { m_grade.m_gain.x, m_grade.m_gain.y, m_grade.m_gain.z, m_grade.m_saturation };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeLift" ), &lift, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeGain" ), &gain, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeContrast" ), &m_grade.m_contrast,
                    SHADER_UNIFORM_FLOAT );
    // A cut's transition: the frame before it on the far side of the seam (not while that frame is being kept).
    const bool    held = !m_holding && m_wipe.m_kind != WipeE::NONE && m_heldOk;
    const Vector4 wipe = { m_wipe.m_edge, m_wipe.m_slant, held ? 1.0f : 0.0f, 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "wipe" ), &wipe, SHADER_UNIFORM_VEC4 );
    const Vector4 sunFlare = { m_sunFlare.x, m_sunFlare.y, sunny ? m_sunFlare.z : 0.0f, shafts ? m_sunFlare.w : 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "sunFlare" ), &sunFlare, SHADER_UNIFORM_VEC4 );
    if ( m_holding ) BeginTextureMode( m_held );   // the frame kept for a cut's transition, not onto the screen
    BeginShaderMode( m_composite );
    SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "bloom" ), m_glowA.texture );
    if ( ao ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "aoTex" ), m_aoA.texture );
    if ( shafts ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "shaftTex" ), shaftRt.texture );
    if ( m_depthTex ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "depthTex" ), m_scene.depth );
    if ( held )
    {
        rlActiveTextureSlot( 13 );
        rlEnableTexture( m_held.texture.id );
        rlActiveTextureSlot( 0 );
    }
    if ( m_holding )
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, w, h }, { 0, 0 }, 0.0f, WHITE );
    else if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        // Split screen: only this view's part of the frame onto its part of the screen.
        const float k = w / static_cast<float>( std::max( GetScreenWidth(), 1 ) );
        DrawTexturePro( m_scene.texture, { m_view.x * k, h - ( m_view.y + m_view.height ) * k, m_view.width * k, -m_view.height * k }, m_view, { 0, 0 },
                        0.0f, WHITE );
    }
    else
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) },
                        { 0, 0 }, 0.0f, WHITE );
    EndShaderMode();
    if ( m_holding ) EndTextureMode();
    if ( held )
    {
        rlActiveTextureSlot( 13 );
        rlDisableTexture();
        rlActiveTextureSlot( 0 );
    }
    gpuMark( "composite" );
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
    gpuPrint();
    freeMultisample();
    if ( m_lampsRt.id > 0 )
    {
        rlUnloadTexture( m_lampsRt.texture.id );
        rlUnloadFramebuffer( m_lampsRt.id );
    }
    for ( RenderTexture2D *t :
          { &m_scene, &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB, &m_mirror, &m_held } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    for ( RenderTexture2D *map : { &m_shadowMap, &m_farMap } )
        if ( map->id > 0 )
        {
            rlUnloadTexture( map->depth.id );
            rlUnloadFramebuffer( map->id );
        }
    for ( Shader *s : { &m_depth, &m_depthSkin, &m_down, &m_bright, &m_blur, &m_composite } ) UnloadShader( *s );
    for ( Shader *s : { &m_ao, &m_aoBlur, &m_shaft, &m_depthResolve } ) UnloadShader( *s );
    // The forests' own (their materials share the lit and the depth program, freed with them).
    for ( Mesh &m : m_treeShapes ) UnloadMesh( m );
    m_treeShapes.clear();
    UnloadTexture( m_treeAtlas );
    UnloadRenderTexture( m_treePictures );
    if ( m_tv.id > 0 ) UnloadRenderTexture( m_tv );
    for ( Material *m : { &m_treeMat, &m_treeDepthMat, &m_litTreeMat, &m_depthTreeMat } )
    {
        MemFree( m->maps );
        *m = {};
    }
    UnloadShader( m_litTree );
    UnloadShader( m_depthTree );
    UnloadMesh( m_dome );
    UnloadMesh( m_panoRing );
    if ( m_detailTex != 0 ) glExtra().deleteTextures( 1, &m_detailTex );
    m_detailTex = 0;
    if ( m_boards.id > 0 ) UnloadTexture( m_boards );
    m_boards = {};
    if ( m_panoTex.id > 0 ) UnloadTexture( m_panoTex );
    UnloadShader( m_pano );
    UnloadShader( m_lit );
    UnloadShader( m_skin );
    UnloadShader( m_sky );
    m_ready = false;
}

void Renderer::uniform( const char *name, const void *value, int type )
{
    // The locations are looked up once per name: a lookup asks the driver, and the suits alone are set for every fan
    // in every pass of every frame.
    auto it = m_uniforms.find( name );
    if ( it == m_uniforms.end() )
    {
        const std::array<int, 3> at = { GetShaderLocation( m_lit, name ), GetShaderLocation( m_skin, name ),
                                        GetShaderLocation( m_litTree, name ) };
        it = m_uniforms.emplace( name, at ).first;
    }
    SetShaderValue( m_lit, it->second[0], value, type );
    SetShaderValue( m_skin, it->second[1], value, type );
    SetShaderValue( m_litTree, it->second[2], value, type );
    // Kept for the programs added later, and set on those added before.
    static const int bytes[] = { 4, 8, 12, 16, 4, 8, 12, 16 };   // float, vec2 .. vec4, int, ivec2 .. ivec4
    if ( type < 0 || type > SHADER_UNIFORM_IVEC4 ) return;
    std::pair<int, std::vector<unsigned char>> &kept = m_values[name];
    kept.first = type;
    kept.second.assign( static_cast<const unsigned char *>( value ), static_cast<const unsigned char *>( value ) + bytes[type] );
    for ( ExtraS &e : m_extra )
    {
        auto at = e.m_at.find( name );
        if ( at == e.m_at.end() ) at = e.m_at.emplace( name, GetShaderLocation( e.m_shader, name ) ).first;
        SetShaderValue( e.m_shader, at->second, value, type );
    }
}

void Renderer::addLitProgram( const Shader &s )
{
    m_extra.push_back( { s, {} } );
    ExtraS &e = m_extra.back();
    for ( const auto &v : m_values )
    {
        const int at = GetShaderLocation( s, v.first.c_str() );
        e.m_at.emplace( v.first, at );
        SetShaderValue( s, at, v.second.second.data(), v.second.first );
    }
}

void Renderer::watchCut( const Camera3D &camera )
{
    // Split screen has two cameras a frame: no cuts to find there.
    if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        m_camKnown = false;
        m_wipe = {};
        m_replayWas = m_replayNow;
        return;
    }
    const Vector3 ahead = Vector3Normalize( camera.target - camera.position );
    WipeE         kind = WipeE::NONE;
    if ( m_replayNow != m_replayWas )
        kind = m_replayNow ? WipeE::REPLAY_IN : WipeE::REPLAY_OUT;
    else if ( m_camKnown && !m_still )
    {
        // Where the camera would be had it kept its pace: a cut lands far from there, or looks elsewhere at once, or
        // zooms in a frame. A camera chasing a sled or swinging round a curve stays well inside these.
        const float jump = Vector3Distance( camera.position, m_camEye + m_camStep );
        const float turn = std::acos( clampf( Vector3DotProduct( ahead, m_camAhead ), -1.0f, 1.0f ) );
        const float zoom = std::fabs( camera.fovy - m_camFovy );
        if ( jump > 3.0f + 0.3f * Vector3Length( m_camStep ) || turn > 0.5f || zoom > 8.0f ) kind = WipeE::CUT;
    }
    m_camStep = m_camKnown && kind == WipeE::NONE ? camera.position - m_camEye : Vector3{};   // a cut's jump is no pace
    m_camEye = camera.position;
    m_camAhead = ahead;
    m_camFovy = camera.fovy;
    m_camKnown = true;
    m_replayWas = m_replayNow;
    if ( kind == WipeE::NONE ) return;
    m_wipe = {};
    m_wipe.m_kind = kind;
    m_wipeStart = GetTime();
    TraceLog( LOG_INFO, "RENDERER: %s at %.2f s", kind == WipeE::CUT ? "a cut" : "the replay's stinger", m_wipeStart );
    // The last frame as it was on the screen (the post-processing keeps its parts till this frame clears them), drawn
    // once more into m_held for the seam's far side. Without the post-processing the band sweeps over a plain cut.
    m_heldOk = false;
    if ( !m_postOn || !m_composited || m_scene.id == 0 || std::abs( GetRenderWidth() * m_scale - m_rtW ) > 1.0f || std::abs( GetRenderHeight() * m_scale - m_rtH ) > 1.0f )
        return;
    if ( m_held.id == 0 || m_held.texture.width != m_rtW || m_held.texture.height != m_rtH )
    {
        if ( m_held.id > 0 ) UnloadRenderTexture( m_held );
        m_held = LoadRenderTexture( m_rtW, m_rtH );
        SetTextureFilter( m_held.texture, TEXTURE_FILTER_BILINEAR );
    }
    const Matrix proj = m_proj;
    const float  blur = m_blurAmount, aperture = m_aperture;
    m_proj = m_lastProj;
    m_blurAmount = m_lastBlur;
    m_aperture = m_lastAperture;
    m_holding = true;
    rlDrawRenderBatchActive();
    composite();
    m_holding = false;
    m_heldOk = m_held.id > 0;
    m_proj = proj;
    m_blurAmount = blur;
    m_aperture = aperture;
}

void Renderer::runWipe()
{
    if ( m_wipe.m_kind == WipeE::NONE ) return;
    // A cut: a quick, even sweep behind a thin band. The stinger: a broad band that rushes in, slows over the middle
    // (its mark can be read) and rushes out.
    const bool  stinger = m_wipe.m_kind != WipeE::CUT;
    const float t = static_cast<float>( GetTime() - m_wipeStart ) / ( stinger ? 0.8f : 0.36f );
    if ( t >= 1.0f )
    {
        m_wipe = {};
        return;
    }
    const float u = 2.0f * clampf( t, 0.0f, 1.0f ) - 1.0f;
    const float ease = stinger ? 0.5f + 0.5f * u * ( 0.3f + 0.7f * u * u ) : smooth01( t );
    m_wipe.m_t = t;
    m_wipe.m_slant = 0.09f;
    m_wipe.m_half = stinger ? 0.19f : 0.016f;
    const float reach = m_wipe.m_slant + m_wipe.m_half + 0.02f;
    m_wipe.m_edge = lerpf( -reach, 1.0f + reach, ease );
}

void Renderer::begin( const Camera3D &cameraIn, const LightS &light, float time )
{
    Camera3D camera = cameraIn;                         // DEBUGLOOK
    if ( const char *look = std::getenv( "LOOKAT" ) )   // DEBUGLOOK
    {
        float v[7] = { 0, 0, 0, 0, 0, 0, 40 };
        std::sscanf( look, "%f,%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6] );
        camera.position = { v[0], v[1], v[2] };
        camera.target = { v[3], v[4], v[5] };
        camera.fovy = v[6];
    }
    gpuStart();
    watchCut( camera );
    runWipe();
    m_night = light.m_night;
    m_fog = light.m_fogColor;
    // The light's grading, its highlights tinted a little by the place's own haze: two places in the same weather
    // keep their own colour.
    m_grade = light.m_grade;
    {
        const float haze = std::max( ( m_fog.x + m_fog.y + m_fog.z ) / 3.0f, 0.02f );
        m_grade.m_gain.x *= lerpf( 1.0f, m_fog.x / haze, 0.05f );
        m_grade.m_gain.y *= lerpf( 1.0f, m_fog.y / haze, 0.05f );
        m_grade.m_gain.z *= lerpf( 1.0f, m_fog.z / haze, 0.05f );
    }
    m_toTarget = m_postOn;
    if ( m_toTarget )
    {
        // The frame goes into a render target first (the glow, the speed's blur, smoothed edges after).
        ensureTargets();
        m_glowNow = m_night > 0.5f && m_lampsRt.id > 0;
        if ( m_glowNow )
        {
            BeginTextureMode( m_lampsRt );
            ClearBackground( BLACK );
            EndTextureMode();
        }
        BeginTextureMode( m_msSamples > 0 ? m_ms : m_scene );
        ClearBackground( { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                           static_cast<unsigned char>( m_fog.z * 255 ), 255 } );
    }
    // A frame without a shadow pass (a menu, another scene) leaves the wide cascade behind it stale.
    if ( !m_shadowValid ) m_farValid = false;
    bindShadows();
    bindDetail();
    bindBoards();
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        // Split screen: this view's part of the frame, the projection at its own aspect.
        const float fbH = static_cast<float>( m_toTarget ? m_rtH : GetRenderHeight() );
        const float k = static_cast<float>( m_toTarget ? m_rtW : GetRenderWidth() ) / static_cast<float>( std::max( GetScreenWidth(), 1 ) );
        rlDrawRenderBatchActive();
        rlViewport( static_cast<int>( m_view.x * k ), static_cast<int>( fbH - ( m_view.y + m_view.height ) * k ), static_cast<int>( m_view.width * k ),
                    static_cast<int>( m_view.height * k ) );
        rlMatrixMode( RL_PROJECTION );
        rlLoadIdentity();
        const double top = rlGetCullDistanceNear() * std::tan( camera.fovy * 0.5 * DEG2RAD );
        const double right = top * m_view.width / m_view.height;
        rlFrustum( -right, right, -top, top, rlGetCullDistanceNear(), rlGetCullDistanceFar() );
        rlMatrixMode( RL_MODELVIEW );
    }
    m_proj = rlGetMatrixProjection();
    // What the view cannot see (the crowd behind the camera, the stands only the TV looks at) is not drawn.
    {
        const FrustumS seen = frustumOf( MatrixMultiply( rlGetMatrixModelview(), m_proj ) );
        std::copy( seen.m_planes, seen.m_planes + 6, m_cullView );
        m_cullOn = true;
    }
    m_camPos = camera.position;
    m_lastEye = camera.position;
    m_lastAhead = Vector3Normalize( camera.target - camera.position );
    treeLooks( camera.position, m_treeBand );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    // The sun on the screen for the shafts and the flare: by day only, weaker the more clouds and haze there are,
    // the shafts while the sun is ahead or beside the view (they stream in from the edge), none when it is behind.
    {
        const Matrix  vp = MatrixMultiply( rlGetMatrixModelview(), m_proj );
        const Vector3 p = camera.position + sun * 1000.0f;
        const float   cx = vp.m0 * p.x + vp.m4 * p.y + vp.m8 * p.z + vp.m12;
        const float   cy = vp.m1 * p.x + vp.m5 * p.y + vp.m9 * p.z + vp.m13;
        const float   cw = vp.m3 * p.x + vp.m7 * p.y + vp.m11 * p.z + vp.m15;
        const Vector3 ahead = Vector3Normalize( camera.target - camera.position );
        const float   clear = std::pow( clampf( 1.0f - light.m_clouds, 0.0f, 1.0f ), 1.5f );
        const float   haze = clampf( 1.0f - ( light.m_fogDensity - 0.0004f ) * 900.0f, 0.35f, 1.0f );
        const float   day = ( 1.0f - light.m_night ) * clear * haze * clampf( sun.y * 6.0f, 0.0f, 1.0f );
        const float   facing = Vector3DotProduct( ahead, sun );
        m_sunFlare = { 0.5f, 0.5f, 0.0f, 0.0f };
        if ( cw > 0.0f && day > 0.0f )
        {
            m_sunFlare.x = cx / cw * 0.5f + 0.5f;
            m_sunFlare.y = cy / cw * 0.5f + 0.5f;
            m_sunFlare.z = 0.15f * day;
            m_sunFlare.w = 0.45f * day * smooth01( ( facing + 0.1f ) / 0.65f );
        }
    }
    lightUniforms( camera.position, light, time );
    m_bankOn = false;
    // The mirrored ice of this frame (reflectionPass()), if one was made.
    const Vector4 mirrorOn = { m_mirrorValid ? 1.0f : 0.0f, 1.0f / static_cast<float>( m_rtW ),
                               1.0f / static_cast<float>( m_rtH ), m_quality >= 2 ? 2.0f : 4.0f };
    uniform( "mirrorOn", &mirrorOn, SHADER_UNIFORM_VEC4 );
    if ( m_mirrorValid )
    {
        uniform( "mirrorPlane", &m_mirrorPlane, SHADER_UNIFORM_VEC4 );
        rlActiveTextureSlot( 11 );
        rlEnableTexture( m_mirror.texture.id );
        rlActiveTextureSlot( 0 );
    }
    // The sky first, around the camera, behind everything.
    drawSky( camera.position );
}

void Renderer::treeLooks( Vector3 eye, Vector2 band )
{
    m_treeEye = eye;
    m_treeBandNow = band;
    const Vector4 at = { eye.x, eye.y, eye.z, 1.0f };
    uniform( "treeEye", &at, SHADER_UNIFORM_VEC4 );
    uniform( "treeBand", &band, SHADER_UNIFORM_VEC2 );
}

void Renderer::tvPass( const Camera3D &camera, const LightS &light, float time, const std::function<void()> &scene,
                       bool now )
{
    // Every second frame on high, every fourth on medium (the wall's picture is small and far: nobody sees the steps),
    // none on low. The picture keeps the light above white (the frame's tone curve takes it when the wall is seen).
    m_tvFresh = 0;
    if ( !m_ready || m_quality < 1 || std::getenv( "NOTV" ) )   // DEBUGLOOK
    {
        m_tvOn = false;
        return;
    }
    if ( m_tvOn && !now )
    {
        if ( !m_tvOwed && ++m_tvCalls % ( m_quality >= 2 ? 2 : 4 ) != 0 ) return;
        // Not in the frame that draws the wide shadow cascade as well (both together made a frame of its own, the one
        // the 99th percentile is made of): the picture is owed, the next frame draws it.
        if ( m_farNow )
        {
            m_tvOwed = true;
            return;
        }
    }
    m_tvOwed = false;
    if ( m_tv.id == 0 )
    {
        m_tv = loadTarget( 320, 180, true, true );
        if ( m_tv.id == 0 ) m_tv = loadTarget( 320, 180, true, false );
        if ( m_tv.id == 0 ) return;
        SetTextureFilter( m_tv.texture, TEXTURE_FILTER_BILINEAR );
    }
    gpuStart();
    rlDrawRenderBatchActive();
    BeginTextureMode( m_tv );
    const Vector3 fog = light.m_fogColor * 255.0f;
    ClearBackground( { static_cast<unsigned char>( fog.x ), static_cast<unsigned char>( fog.y ),
                       static_cast<unsigned char>( fog.z ), 255 } );
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    const FrustumS view = frustumOf( MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() ) );
    std::copy( view.m_planes, view.m_planes + 6, m_tvView );
    bindShadows();
    lightUniforms( camera.position, light, time );
    // The trees hand over to their pictures sooner: they are a few pixels tall here.
    treeLooks( camera.position, { m_treeBand.x * 0.5f, m_treeBand.y * 0.5f } );
    const Vector4 off = { 0.0f, 0.0f, 0.0f, 0.0f };
    uniform( "mirrorOn", &off, SHADER_UNIFORM_VEC4 );
    drawSky( camera.position );
    std::copy( view.m_planes, view.m_planes + 6, m_cullView );
    m_cullOn = true;
    const Vector3 frameEye = m_camPos;
    m_camPos = camera.position;   // the crowd takes the TV camera for the view it is drawn in
    m_inTvPass = true;
    scene();
    rlDrawRenderBatchActive();
    m_inTvPass = false;
    m_cullOn = false;
    m_camPos = frameEye;
    unbindShadows();
    EndMode3D();
    EndTextureMode();
    m_tvOn = true;
    if ( std::getenv( "TVDUMP" ) && m_tvCalls % 60 == 0 )
    {
        Image im = LoadImageFromTexture( m_tv.texture );
        ImageFormat( &im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 );
        ImageFlipVertical( &im );
        ExportImage( im, TextFormat( "%s_%04d.png", std::getenv( "TVDUMP" ), m_tvCalls ) );
        UnloadImage( im );
    }
    gpuMark( "tv" );
}

void Renderer::drawScreen( const Mesh &mesh, const Texture2D &picture, const Matrix &transform )
{
    if ( mesh.vertexCount == 0 || m_inShadowPass || picture.id == 0 ) return;
    if ( m_inMirrorPass && ( m_ghost || m_ice ) ) return;
    const int m = static_cast<int>( SurfaceE::SCREEN );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    const Texture2D keep = m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture;
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture = picture;
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    DrawMesh( mesh, m_litMat, transform );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture = keep;
}

void Renderer::bindShadows()
{
    // The shadow map of this frame, if one was made.
    const float on = m_shadowValid ? 1.0f : 0.0f;
    uniform( "shadowOn", &on, SHADER_UNIFORM_FLOAT );
    const bool far = m_shadowValid && m_farValid;
    // The wide cascade: on, its texel, how far a point is pushed along its normal before the look (its texels are
    // a few decimetres: the trees would shadow themselves).
    const float farSize = static_cast<float>( std::max( m_farMap.texture.width, 1 ) );
    const float shadowFar[4] = { far ? 1.0f : 0.0f, 1.0f / farSize, 2.0f * m_farRadius / farSize * 1.5f, 0.0f };
    uniform( "shadowFar", shadowFar, SHADER_UNIFORM_VEC4 );
    if ( !m_shadowValid ) return;
    SetShaderValueMatrix( m_lit, GetShaderLocation( m_lit, "lightVP" ), m_lightVP );
    SetShaderValueMatrix( m_skin, GetShaderLocation( m_skin, "lightVP" ), m_lightVP );
    SetShaderValueMatrix( m_litTree, GetShaderLocation( m_litTree, "lightVP" ), m_lightVP );
    for ( const ExtraS &e : m_extra ) SetShaderValueMatrix( e.m_shader, GetShaderLocation( e.m_shader, "lightVP" ), m_lightVP );
    rlActiveTextureSlot( 10 );
    rlEnableTexture( m_shadowMap.depth.id );
    if ( far )
    {
        SetShaderValueMatrix( m_lit, GetShaderLocation( m_lit, "lightVPFar" ), m_farVP );
        SetShaderValueMatrix( m_skin, GetShaderLocation( m_skin, "lightVPFar" ), m_farVP );
        SetShaderValueMatrix( m_litTree, GetShaderLocation( m_litTree, "lightVPFar" ), m_farVP );
        for ( const ExtraS &e : m_extra )
            SetShaderValueMatrix( e.m_shader, GetShaderLocation( e.m_shader, "lightVPFar" ), m_farVP );
        rlActiveTextureSlot( 9 );
        rlEnableTexture( m_farMap.depth.id );
    }
    rlActiveTextureSlot( 0 );
}

void Renderer::unbindShadows()
{
    if ( !m_shadowValid ) return;
    rlActiveTextureSlot( 10 );
    rlDisableTexture();
    rlActiveTextureSlot( 9 );
    rlDisableTexture();
    rlActiveTextureSlot( 0 );
}

void Renderer::lightUniforms( Vector3 eye, const LightS &light, float time )
{
    m_time = time;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    // A storm: the gusts thicken the driving snow (the sight closes and opens again), drive the flakes and bend the
    // trees; the snow on the ground streams along with them.
    const float storm = light.m_gale > 0.0f ? gust( time ) : 0.5f;
    const float fog = light.m_fogDensity * ( light.m_gale > 0.0f ? 0.75f + 0.5f * storm : 1.0f );
    uniform( "fogDensity", &fog, SHADER_UNIFORM_FLOAT );
    g_storm = Vector3{ WindDir.x, 0.0f, WindDir.y } * ( light.m_gale * ( 0.55f + 0.6f * storm ) );
    const float spin[4] = { WindDir.x, WindDir.y, time * light.m_gale * 0.8f,
                            clampf( light.m_gale / 12.0f, 0.0f, 1.0f ) * ( 0.55f + 0.45f * storm ) };
    uniform( "spindrift", spin, SHADER_UNIFORM_VEC4 );
    uniform( "camPos", &eye, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
    // A weak sun behind thick cloud (snowfall, a storm) casts only faint shadows; a clear day's, an evening's and
    // the floodlights' stay as they are.
    const float strength = ( light.m_sunColor.x + light.m_sunColor.y + light.m_sunColor.z ) / 3.0f;
    const float sunShade = clampf( ( strength - 0.15f ) / 0.45f, 0.2f, 1.0f );
    uniform( "sunShade", &sunShade, SHADER_UNIFORM_FLOAT );
    // The wind: the trees sway, the clouds and their shadows drift, fog banks move slowly through the valley.
    const Vector2 windDir = WindDir;
    const Vector3 sway = { windDir.x, windDir.y, swayNow( light, time ) };
    uniform( "treeSway", &sway, SHADER_UNIFORM_VEC3 );
    const Vector4 face = { eye.x, eye.y, eye.z, 1.0f };   // the far trees' pictures face the eye (the mirror's too)
    uniform( "treeView", &face, SHADER_UNIFORM_VEC4 );
    const float   drift = time * ( 0.012f + 0.05f * light.m_wind );
    const Vector3 cloudShadow = { windDir.x * drift, windDir.y * drift, light.m_cloudShadow * ( 1.0f - light.m_night ) };
    uniform( "cloudShadow", &cloudShadow, SHADER_UNIFORM_VEC3 );
    const float bank[4] = { m_bankY, m_bankH, m_bankOn ? light.m_bank : 0.0f, time * 0.004f };
    uniform( "fogBank", bank, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "night" ), &light.m_night, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "clouds" ), &light.m_clouds, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "sunDir" ), &sun, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "zenith" ), &light.m_zenith, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "horizon" ), &light.m_horizon, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "fogColor" ), &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "time" ), &time, SHADER_UNIFORM_FLOAT );
    // The night sky (a clear night: the moon, its light on the snow, the northern lights) and the alpenglow of a low
    // sun (the clearer the evening, the stronger).
    const bool    clear = light.m_night > 0.5f && light.m_clouds < 0.5f;
    const Vector3 moonDir = Vector3Normalize( light.m_moonDir );
    const float   moonAge = light.m_moon - std::floor( light.m_moon );
    const float   full = 0.5f - 0.5f * std::cos( moonAge * 2.0f * Pi );
    const Vector2 moon = { moonAge, clear && light.m_moon >= 0.0f ? 1.0f : 0.0f };
    const float   moonLight[4] = { moonDir.x, moonDir.y, moonDir.z, moon.y * 0.55f * ( 0.25f + 0.75f * full ) };
    const float   aurora = clear ? light.m_aurora : 0.0f;
    const float   alpenglow = light.m_alpenglow * ( 1.0f - light.m_night ) * ( 1.0f - 0.8f * light.m_clouds );
    uniform( "moonLight", moonLight, SHADER_UNIFORM_VEC4 );
    uniform( "alpenglow", &alpenglow, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "moonDir" ), &moonDir, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "moon" ), &moon, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "aurora" ), &aurora, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "alpenglow" ), &alpenglow, SHADER_UNIFORM_FLOAT );
    const float   skyWind = time * ( 0.003f + 0.012f * light.m_wind );
    const Vector2 skyDrift = { 0.80f * skyWind, 0.60f * skyWind };
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "drift" ), &skyDrift, SHADER_UNIFORM_VEC2 );
    // The panorama's light: the same sun, sky, haze, moon, alpenglow, clouds' shadows and valley fog.
    if ( m_panoId >= 0 )
    {
        auto set = [this]( const char *name, const void *value, int type )
        { SetShaderValue( m_pano, GetShaderLocation( m_pano, name ), value, type ); };
        set( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
        set( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
        set( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
        set( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
        set( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
        set( "clouds", &light.m_clouds, SHADER_UNIFORM_FLOAT );
        set( "alpenglow", &alpenglow, SHADER_UNIFORM_FLOAT );
        set( "moonLight", moonLight, SHADER_UNIFORM_VEC4 );
        set( "cloudShadow", &cloudShadow, SHADER_UNIFORM_VEC3 );
        set( "bank", &light.m_bank, SHADER_UNIFORM_FLOAT );
        set( "time", &time, SHADER_UNIFORM_FLOAT );
    }
}

void Renderer::drawSky( Vector3 eye )
{
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome =
        MatrixMultiply( MatrixScale( 4000.0f, 4000.0f, 4000.0f ), MatrixTranslate( eye.x, eye.y, eye.z ) );
    DrawMesh( m_dome, m_skyMat, dome );
    rlDrawRenderBatchActive();
    drawPanorama( eye );
    rlEnableDepthMask();
}

void Renderer::reflectionPass( const Camera3D &camera, Vector3 point, Vector3 normal, const LightS &light, float time,
                               const std::function<void()> &scene, float reach )
{
    m_mirrorValid = false;
    const GlExtraS &g = glExtra();
    if ( !m_ready || !m_postOn || m_quality < 1 || !g.mirror() ) return;
    // The mirror's target: half the frame's size (high), a quarter (medium); it needs the frame's targets' size.
    ensureTargets();
    const int div = m_quality >= 2 ? 2 : 4;
    const int w = std::max( m_rtW / div, 8 ), h = std::max( m_rtH / div, 8 );
    if ( m_mirror.id == 0 || m_mirror.texture.width != w || m_mirror.texture.height != h )
    {
        if ( m_mirror.id > 0 ) UnloadRenderTexture( m_mirror );
        m_mirror = loadTarget( w, h, true, m_hdr );
        if ( m_mirror.id > 0 ) SetTextureFilter( m_mirror.texture, TEXTURE_FILTER_BILINEAR );
    }
    if ( m_mirror.id == 0 ) return;
    gpuStart();
    // The mirror: the plane n.x = d. Everything is drawn reflected at it (the view times the reflection), so the
    // picture is the mirror image at the same place on the screen; the winding of the faces turns round with it.
    const Vector3 n = Vector3Normalize( normal );
    const float   d = Vector3DotProduct( n, point );
    Matrix        r = MatrixIdentity();
    r.m0 = 1.0f - 2.0f * n.x * n.x, r.m4 = -2.0f * n.x * n.y, r.m8 = -2.0f * n.x * n.z, r.m12 = 2.0f * d * n.x;
    r.m1 = -2.0f * n.y * n.x, r.m5 = 1.0f - 2.0f * n.y * n.y, r.m9 = -2.0f * n.y * n.z, r.m13 = 2.0f * d * n.y;
    r.m2 = -2.0f * n.z * n.x, r.m6 = -2.0f * n.z * n.y, r.m10 = 1.0f - 2.0f * n.z * n.z, r.m14 = 2.0f * d * n.z;
    const Vector3 eye = Vector3Transform( camera.position, r );
    treeLooks( camera.position, m_treeBand );
    rlDrawRenderBatchActive();
    BeginTextureMode( m_mirror );
    const Vector3 fog = light.m_fogColor * 255.0f;
    ClearBackground( { static_cast<unsigned char>( fog.x ), static_cast<unsigned char>( fog.y ),
                       static_cast<unsigned char>( fog.z ), 255 } );
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    rlMultMatrixf( MatrixToFloat( r ) );
    m_proj = rlGetMatrixProjection();
    m_mirrorVP = MatrixMultiply( rlGetMatrixModelview(), m_proj );
    bindShadows();
    bindDetail();
    bindBoards();
    lightUniforms( eye, light, time );
    const Vector4 off = { 0.0f, 0.0f, 0.0f, 0.0f };
    uniform( "mirrorOn", &off, SHADER_UNIFORM_VEC4 );
    g.frontFace( gl::Cw );
    drawSky( eye );
    // What lies below the ice is cut away (a centimetre's grace: what stands on the ice keeps its foot).
    const Vector4 clip = { n.x, n.y, n.z, 0.01f - d };
    uniform( "clipPlane", &clip, SHADER_UNIFORM_VEC4 );
    g.enable( gl::ClipDistance0 );
    m_inMirrorPass = true;
    m_mirrorReach = reach;
    m_mirrorPoint = point;
    scene();
    rlDrawRenderBatchActive();
    m_inMirrorPass = false;
    g.disable( gl::ClipDistance0 );
    g.frontFace( gl::Ccw );
    rlEnableBackfaceCulling();
    const Vector4 keep = { 0.0f, 0.0f, 0.0f, 1.0f };
    uniform( "clipPlane", &keep, SHADER_UNIFORM_VEC4 );
    unbindShadows();
    EndMode3D();
    EndTextureMode();
    m_mirrorPlane = { n.x, n.y, n.z, -d };
    m_mirrorValid = true;
    gpuMark( "mirror" );
}

void Renderer::end()
{
    m_cullOn = false;
    m_farNow = false;
    rlEnableBackfaceCulling();
    gpuMark( "scene" );
    if ( m_toTarget && m_msSamples > 0 )
    {
        // The samples into the frame's texture and depth (the lamps' glow below tests against that depth).
        rlDrawRenderBatchActive();
        resolveMultisample();
        gpuMark( "resolve" );
    }
    if ( m_toTarget && m_glowNow && !m_lampDraws.empty() )
    {
        // The lamps once more, alone, into their own target, tested against the frame's depth. That depth came from
        // one sample of each pixel, not its middle: the lamps are drawn a hair nearer, so they find themselves again.
        rlDrawRenderBatchActive();
        rlEnableFramebuffer( m_lampsRt.id );
        rlDisableDepthMask();
        if ( m_msSamples > 0 )
        {
            glExtra().enable( gl::PolygonOffsetFill );
            glExtra().polygonOffset( -1.0f, -4.0f );
        }
        const int m = static_cast<int>( SurfaceE::GLOW );
        SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
        for ( const LampDrawS &l : m_lampDraws )
        {
            m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = l.m_tint;
            DrawMesh( l.m_mesh, m_litMat, l.m_transform );
        }
        rlDrawRenderBatchActive();
        if ( m_msSamples > 0 ) glExtra().disable( gl::PolygonOffsetFill );
        rlEnableDepthMask();
        rlEnableFramebuffer( m_scene.id );
        gpuMark( "lamps" );
    }
    m_lampDraws.clear();
    if ( m_tvFresh < 99 ) ++m_tvFresh;   // a venue that wants the TV picture asks again next frame
    EndMode3D();
    const bool split = m_view.width > 0.0f && m_view.height > 0.0f;
    if ( split && !m_toTarget ) rlViewport( 0, 0, GetRenderWidth(), GetRenderHeight() );
    unbindShadows();
    if ( m_mirrorValid )
    {
        rlActiveTextureSlot( 11 );
        rlDisableTexture();
        rlActiveTextureSlot( 0 );
    }
    if ( m_toTarget )
    {
        EndTextureMode();
        composite();
    }
    m_composited = m_toTarget;
    m_lastBlur = m_blurAmount;
    m_lastAperture = m_aperture;
    m_lastProj = m_proj;
    m_replayNow = false;
    m_toTarget = false;
    m_shadowValid = m_shadowValid && split && m_viewMore;   // a split screen's next view keeps this view's shadows
    m_mirrorValid = false;
    m_view = {};
    m_viewMore = false;
    m_panoId = P_NONE;
    m_blurAmount = 0.0f;
    m_aperture = 0.0f;
    gpuEnd();
}

void Renderer::recomposite()
{
    if ( !m_composited ) return;
    const float blur = m_blurAmount, aperture = m_aperture;
    m_blurAmount = m_lastBlur;
    m_aperture = m_lastAperture;
    rlDrawRenderBatchActive();
    composite();
    m_blurAmount = blur;
    m_aperture = aperture;
}

void Renderer::setShadow( Vector3 pos, Vector3 axis, Vector2 size, float strength )
{
    // With the shadow map the athlete's own shadow comes from it.
    const Vector3 s = { size.x, size.y, m_shadowsOn ? 0.0f : strength };
    uniform( "shadowPos", &pos, SHADER_UNIFORM_VEC3 );
    uniform( "shadowAxis", &axis, SHADER_UNIFORM_VEC3 );
    uniform( "shadowSize", &s, SHADER_UNIFORM_VEC3 );
}

void Renderer::setLampZone( float x0, float x1, float halfWidth, float falloff )
{
    const float v[4] = { x0, x1, halfWidth, falloff };
    uniform( "lampZone", v, SHADER_UNIFORM_VEC4 );
}

void Renderer::setMarks( float k, float hs, float target, float glow )
{
    const float v[4] = { k, hs, target, glow };
    uniform( "marks", v, SHADER_UNIFORM_VEC4 );
    // The line to beat in the palette's colour of good.
    const Vector3 goal = colorBlind() ? Vector3{ 0.30f, 0.70f, 1.0f } : Vector3{ 0.15f, 1.0f, 0.35f };
    uniform( "goalColor", &goal, SHADER_UNIFORM_VEC3 );
}

void Renderer::setSuit( Color a, Color b, Color c, int design, Color accent )
{
    const Vector3 va = rgb( a ), vb = rgb( b ), vc = rgb( c ), vd = rgb( accent );
    uniform( "suitA", &va, SHADER_UNIFORM_VEC3 );
    uniform( "suitB", &vb, SHADER_UNIFORM_VEC3 );
    uniform( "suitC", &vc, SHADER_UNIFORM_VEC3 );
    uniform( "suitD", &vd, SHADER_UNIFORM_VEC3 );
    uniform( "suitStyle", &design, SHADER_UNIFORM_INT );
}

const Vector4 &Renderer::meshBounds( const Mesh &mesh )
{
    auto it = m_bounds.find( mesh.vaoId );
    if ( it == m_bounds.end() )
    {
        const BoundingBox b = mesh.vertices ? GetMeshBoundingBox( mesh ) : BoundingBox{ { 0, 0, 0 }, { 0, 0, 0 } };
        const float       r = mesh.vertices ? Vector3Distance( b.min, b.max ) * 0.5f : -1.0f;
        it = m_bounds.emplace( mesh.vaoId, Vector4{ ( b.min.x + b.max.x ) * 0.5f, ( b.min.y + b.max.y ) * 0.5f,
                                                    ( b.min.z + b.max.z ) * 0.5f, r } ).first;
    }
    return it->second;
}

bool Renderer::inPassView( Vector3 centre, float radius ) const
{
    if ( !m_cullOn ) return true;
    for ( const Vector4 &p : m_cullView )
        if ( p.x * centre.x + p.y * centre.y + p.z * centre.z + p.w < -radius ) return false;
    return true;
}

float Renderer::meshRadius( const Mesh &mesh, const Matrix &transform )
{
    const float r = meshBounds( mesh ).w;
    if ( r < 0.0f ) return 1e9f;   // unknown: as if large (never left out)
    const float scale = std::max( { Vector3Length( { transform.m0, transform.m1, transform.m2 } ),
                                    Vector3Length( { transform.m4, transform.m5, transform.m6 } ),
                                    Vector3Length( { transform.m8, transform.m9, transform.m10 } ) } );
    return r * scale;
}

bool Renderer::inMirrorView( Vector3 p, float radius ) const
{
    // The point through the mirror and the view (the frame's modelview holds both), against the sides of the view
    // widened by the radius; a figure far away mirrors as a few blurred pixels and is left out too.
    const Matrix &m = m_mirrorVP;
    const float   x = m.m0 * p.x + m.m4 * p.y + m.m8 * p.z + m.m12;
    const float   y = m.m1 * p.x + m.m5 * p.y + m.m9 * p.z + m.m13;
    const float   w = m.m3 * p.x + m.m7 * p.y + m.m11 * p.z + m.m15;
    if ( w < -radius || w - radius > 90.0f ) return false;
    return std::fabs( x ) <= w + radius * ( m_proj.m0 + 1.0f ) && std::fabs( y ) <= w + radius * ( m_proj.m5 + 1.0f );
}

void Renderer::setIce( bool on )
{
    if ( on == m_ice ) return;
    m_ice = on;
    const float gloss = on ? 1.0f : 0.0f;
    uniform( "iceGloss", &gloss, SHADER_UNIFORM_FLOAT );
}

void Renderer::setGhost( bool on )
{
    if ( on == m_ghost ) return;
    m_ghost = on;
    rlDrawRenderBatchActive();
    if ( on )
        rlDisableDepthMask();
    else
        rlEnableDepthMask();
}

void Renderer::draw( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint )
{
    if ( mesh.vertexCount == 0 ) return;
    if ( mode == SurfaceE::TREE && g_gpu.m_on )
    {
        // Measured on their own (COLDGOLD_GPU_TIMES): the forest's share of each pass.
        const char *pass = m_inShadowPass   ? ( m_inFarPass ? "shadowFar" : "shadow" )
                           : m_inMirrorPass ? "mirror"
                           : m_inTvPass     ? "tv"
                                            : "scene";
        const char *own = m_inShadowPass   ? ( m_inFarPass ? "treesFar" : "treesShadow" )
                          : m_inMirrorPass ? "treesMirror"
                          : m_inTvPass     ? "treesTv"
                                           : "trees";
        gpuMark( pass );
        drawUnmeasured( mesh, mode, transform, tint );
        gpuMark( own );
        return;
    }
    drawUnmeasured( mesh, mode, transform, tint );
}

void Renderer::drawRanges( const Mesh &mesh, const Material &material, const Matrix &transform,
                           const std::vector<std::pair<int, int>> &ranges )
{
    // DrawMesh() (raylib 5.5) taken apart: the same uniforms and textures, then one draw per range.
    const Shader &s = material.shader;
    rlEnableShader( s.id );
    if ( s.locs[SHADER_LOC_COLOR_DIFFUSE] != -1 )
    {
        const Color c = material.maps[MATERIAL_MAP_DIFFUSE].color;
        const float v[4] = { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f };
        rlSetUniform( s.locs[SHADER_LOC_COLOR_DIFFUSE], v, SHADER_UNIFORM_VEC4, 1 );
    }
    const Matrix view = rlGetMatrixModelview(), projection = rlGetMatrixProjection();
    const Matrix model = MatrixMultiply( transform, rlGetMatrixTransform() );
    if ( s.locs[SHADER_LOC_MATRIX_VIEW] != -1 ) rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_VIEW], view );
    if ( s.locs[SHADER_LOC_MATRIX_PROJECTION] != -1 )
        rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_PROJECTION], projection );
    if ( s.locs[SHADER_LOC_MATRIX_MODEL] != -1 ) rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_MODEL], model );
    if ( s.locs[SHADER_LOC_MATRIX_NORMAL] != -1 )
        rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_NORMAL], MatrixTranspose( MatrixInvert( model ) ) );
    for ( int i = 0; i < 3; ++i )
        if ( material.maps[i].texture.id > 0 )
        {
            rlActiveTextureSlot( i );
            rlEnableTexture( material.maps[i].texture.id );
            rlSetUniform( s.locs[SHADER_LOC_MAP_DIFFUSE + i], &i, SHADER_UNIFORM_INT, 1 );
        }
    rlEnableVertexArray( mesh.vaoId );
    rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply( MatrixMultiply( model, view ), projection ) );
    for ( const auto &[first, count] : ranges ) rlDrawVertexArray( first, count );
    for ( int i = 0; i < 3; ++i )
        if ( material.maps[i].texture.id > 0 )
        {
            rlActiveTextureSlot( i );
            rlDisableTexture();
        }
    rlActiveTextureSlot( 0 );
    rlDisableVertexArray();
    rlDisableShader();
}

void Renderer::drawForest( const Mesh &mesh, const Matrix &transform, Color tint )
{
    // The view's cells: the near trees (within the band's end) as instances of their kinds' shapes, the cells that
    // reach beyond the band's start as their pictures (the shaders hand over between the two, tree by tree). The
    // shadow pass picks for the frame's camera, the wide cascade takes the pictures only (its texels are decimetres).
    const bool depth = m_inShadowPass;
    Material  &plain = depth ? m_depthTreeMat : m_litTreeMat;
    Material  &inst = depth ? m_treeDepthMat : m_treeMat;
    const int  tree = static_cast<int>( SurfaceE::TREE );
    SetShaderValue( depth ? m_depthTree : m_litTree, depth ? m_depthTreeMode : m_litTreeMode, &tree,
                    SHADER_UNIFORM_INT );
    plain.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    inst.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    const MeshCellsS *cells = meshCells( mesh.vaoId );
    if ( !cells )
        DrawMesh( mesh, plain, transform );
    else
    {
        const FrustumS view = frustumOf( MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() ) );
        const Vector3  eye = depth ? m_lastEye : m_treeEye;
        const float    nearStart = depth ? -2.0f : m_treeBandNow.x, nearEnd = depth ? -1.0f : m_treeBandNow.y;
        m_treeRanges.clear();
        m_treeSolid.clear();
        for ( std::vector<Matrix> &n : m_treeNear ) n.clear();
        if ( cells->m_shared > 0 ) ( depth ? m_treeSolid : m_treeRanges ).push_back( { 0, cells->m_shared } );
        // The cells front to back (from the camera, or from the sun in the shadow pass): what lies behind is mostly
        // rejected by the depth test before it is shaded.
        m_treeOrder.clear();
        for ( size_t i = 0; i < cells->m_cells.size(); ++i )
        {
            const MeshCellS &c = cells->m_cells[i];
            if ( !sphereIn( view, c.m_centre, c.m_radius ) ) continue;
            const float key = depth ? -Vector3DotProduct( c.m_centre, m_treeSun ) : Vector3Distance( eye, c.m_centre );
            m_treeOrder.push_back( { key, static_cast<int>( i ) } );
        }
        std::sort( m_treeOrder.begin(), m_treeOrder.end() );
        m_treeNearAt.clear();
        for ( const auto &[key, i] : m_treeOrder )
        {
            const MeshCellS &c = cells->m_cells[i];
            const float      d = Vector3Distance( eye, c.m_centre );
            if ( d + c.m_radius > nearStart )
            {
                // In the shadow map only the trees round the athlete are cut out as in their pictures (the shadows
                // that are seen close); the others cast their outlines whole, which the chip draws far faster.
                const bool cut = !depth || ( !m_inFarPass && Vector3Distance( c.m_centre, m_shadowFocus ) - c.m_radius <
                                                                 m_shadowRadius * 0.5f );
                std::vector<std::pair<int, int>> &to = cut ? m_treeRanges : m_treeSolid;
                if ( !to.empty() && to.back().first + to.back().second == c.m_first )
                    to.back().second += c.m_count;
                else
                    to.push_back( { c.m_first, c.m_count } );
            }
            if ( d - c.m_radius < nearEnd )
                for ( const PlacedS &p : c.m_placed )
                {
                    const float dp = Vector3Distance( eye, p.m_at );
                    if ( dp < nearEnd &&
                         sphereIn( view, p.m_at + Vector3{ 0.0f, p.m_reach * 0.5f, 0.0f }, p.m_reach * 0.6f ) &&
                         p.m_kind >= 0 && p.m_kind < static_cast<int>( m_treeNear.size() ) )
                        m_treeNearAt.push_back( { dp, &p } );
                }
        }
        std::sort( m_treeNearAt.begin(), m_treeNearAt.end(),
                   []( const auto &a, const auto &b ) { return a.first < b.first; } );
        for ( const auto &[dp, p] : m_treeNearAt ) m_treeNear[p->m_kind].push_back( p->m_transform );
        // Multisampled, the cut-outs' edges are shared out among the samples (alpha to coverage, without blending).
        const bool cover = !depth && m_toTarget && m_msSamples > 0 && !m_inMirrorPass;
        if ( cover )
        {
            rlDrawRenderBatchActive();
            const float on = 1.0f;
            uniform( "treeCover", &on, SHADER_UNIFORM_FLOAT );
            glExtra().enable( SampleAlphaToCoverage );
            rlDisableColorBlend();
        }
        if ( !m_treeRanges.empty() ) drawRanges( mesh, plain, transform, m_treeRanges );
        if ( !m_treeSolid.empty() )
        {
            SetShaderValue( m_depth, m_depthMode, &tree, SHADER_UNIFORM_INT );
            drawRanges( mesh, m_depthMat, transform, m_treeSolid );
        }
        const int on = 1, off = 0;
        if ( depth )
            SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &on, SHADER_UNIFORM_INT );
        else
            uniform( "instanced", &on, SHADER_UNIFORM_INT );
        for ( size_t k = 0; k < m_treeNear.size(); ++k )
            if ( !m_treeNear[k].empty() )
                DrawMeshInstanced( m_treeShapes[k], inst, m_treeNear[k].data(),
                                   static_cast<int>( m_treeNear[k].size() ) );
        if ( depth )
            SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &off, SHADER_UNIFORM_INT );
        else
            uniform( "instanced", &off, SHADER_UNIFORM_INT );
        if ( cover )
        {
            const float none = 0.0f;
            uniform( "treeCover", &none, SHADER_UNIFORM_FLOAT );
            glExtra().disable( SampleAlphaToCoverage );
            rlEnableColorBlend();
        }
    }
    rlEnableBackfaceCulling();
}

void Renderer::drawUnmeasured( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint )
{
    if ( mode == SurfaceE::TREE && !m_treeShapes.empty() )
    {
        // The forests: in the shadow pass as casters, in the mirror as long as it is not ice or a ghost drawn.
        if ( m_ghost || ( m_inMirrorPass && m_ice ) ) return;
        drawForest( mesh, transform, tint );
        return;
    }
    if ( m_inShadowPass )
    {
        // Casters only: the ground, the snow, the ice and the lamps' light cast nothing.
        if ( mode == SurfaceE::HILL || mode == SurfaceE::SNOW || mode == SurfaceE::PISTE || mode == SurfaceE::ICE ||
             mode == SurfaceE::SHEET || mode == SurfaceE::GLOW || mode == SurfaceE::GHOST || m_ghost )
            return;
        // The wide cascade's texels are decimetres: what is smaller than a few metres (a stone, a hat) is left out.
        if ( m_inFarPass && meshRadius( mesh, transform ) < 2.5f ) return;
        const int m = static_cast<int>( mode );
        SetShaderValue( m_depth, m_depthMode, &m, SHADER_UNIFORM_INT );
        DrawMesh( mesh, m_depthMat, transform );
        return;
    }
    // The mirror pass leaves out the mirror itself (the ice), the see-through ghosts and what it cannot see.
    if ( m_inMirrorPass )
    {
        if ( mode == SurfaceE::ICE || mode == SurfaceE::SHEET || mode == SurfaceE::GHOST || m_ghost || m_ice ) return;
        // A mirror near its point only: the trees, the crowd and the open snow round it stay out, and what is small
        // and further off.
        if ( m_mirrorReach > 0.0f && ( mode == SurfaceE::TREE || mode == SurfaceE::FAN || mode == SurfaceE::IMPOSTOR || mode == SurfaceE::SNOW ) )
            return;
        const Vector4 &b = meshBounds( mesh );
        const float    radius = meshRadius( mesh, transform );
        const Vector3  centre = Vector3Transform( { b.x, b.y, b.z }, transform );
        if ( m_mirrorReach > 0.0f && Vector3Distance( centre, m_mirrorPoint ) - radius > m_mirrorReach ) return;
        if ( !inMirrorView( centre, radius ) ) return;
    }
    // The TV picture leaves out the ghosts and what its camera cannot see.
    if ( m_inTvPass )
    {
        if ( mode == SurfaceE::GHOST || m_ghost ) return;
        const Vector4 &b = meshBounds( mesh );
        FrustumS       view;
        std::copy( m_tvView, m_tvView + 6, view.m_planes );
        if ( !sphereIn( view, Vector3Transform( { b.x, b.y, b.z }, transform ), meshRadius( mesh, transform ) ) )
            return;
    }
    if ( mode == SurfaceE::GLOW && m_toTarget && m_glowNow && !m_ghost ) m_lampDraws.push_back( { mesh, transform, tint } );
    const int m = static_cast<int>( m_ghost ? SurfaceE::GHOST : mode );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh( mesh, m_litMat, transform );
}

void Renderer::drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                            const Matrix &transform )
{
    Mesh     m = mesh;
    Material mat = material;
    m.boneMatrices = const_cast<Matrix *>( bones );
    m.boneCount = count;
    if ( m_inShadowPass )
    {
        if ( m_ghost || m_inFarPass ) return;   // the figures are too small for the wide cascade's texels
        mat.shader = m_depthSkin;
        DrawMesh( m, mat, transform );
        return;
    }
    mat.shader = m_skin;
    const Vector3 at = { transform.m12, transform.m13, transform.m14 };
    if ( m_inMirrorPass && ( m_ghost || !inMirrorView( at, 2.0f ) ||
                             ( m_mirrorReach > 0.0f && Vector3Distance( at, m_mirrorPoint ) > m_mirrorReach + 2.0f ) ) )
        return;   // the mirror leaves out the ghosts and the figures it cannot see (or that stand too far off)
    if ( m_inTvPass )
    {
        // ... and so does the TV picture.
        FrustumS view;
        std::copy( m_tvView, m_tvView + 6, view.m_planes );
        if ( m_ghost || !sphereIn( view, { transform.m12, transform.m13 + 1.0f, transform.m14 }, 2.0f ) ) return;
    }
    if ( m_ghost )
    {
        const int ghost = static_cast<int>( SurfaceE::GHOST ), body = static_cast<int>( SurfaceE::BODY );
        SetShaderValue( m_skin, m_skinMode, &ghost, SHADER_UNIFORM_INT );
        DrawMesh( m, mat, transform );
        SetShaderValue( m_skin, m_skinMode, &body, SHADER_UNIFORM_INT );
        return;
    }
    DrawMesh( m, mat, transform );
}

}   // namespace coldgold
