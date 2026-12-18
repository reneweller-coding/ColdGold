/**
 * @file RendererGpuTimes.cpp
 * @brief The GPU's time per stage of the frame, for measuring the graphics' cost (COLDGOLD_GPU_TIMES): a time stamp
 *        after each stage, read a few frames later, the means, percentiles and spikes printed at the end.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "GlExtra.h"

#include <rlgl.h>

#include <algorithm>
#include <numeric>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace coldgold
{

namespace
{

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

}   // namespace

bool gpuOn()
{
    return g_gpu.m_on;
}

void gpuInit()
{
    if ( !std::getenv( "COLDGOLD_GPU_TIMES" ) || !glExtra().timers() ) return;
    for ( auto &frame : g_gpu.m_ids ) glExtra().genQueries( GpuTimesS::Marks, frame );
    g_gpu.m_on = true;
}

void gpuStart()
{
    if ( !g_gpu.m_on || g_gpu.m_started ) return;
    g_gpu.m_started = true;
    gpuStamp( nullptr );
}

void gpuMark( const char *stage )
{
    if ( !g_gpu.m_on || !g_gpu.m_started ) return;
    gpuStamp( stage );
}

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

}   // namespace coldgold
