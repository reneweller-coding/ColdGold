/**
 * @file Ghost.cpp
 * @brief A recorded run.
 * @author Rene Weller
 */
#include "Ghost.h"

#include "Config.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace coldgold
{

namespace
{

constexpr char     Magic[4] = { 'C', 'G', 'G', 'H' };   ///< file mark
constexpr uint32_t Version = 1;                          ///< file format

/** @return a path from UTF-8 text */
std::filesystem::path utf8Path( const std::string &s )
{
    return std::filesystem::path( std::u8string( s.begin(), s.end() ) );
}

/** @return the file of a ghost (the place's name with only letters, digits and UTF-8 kept) */
std::filesystem::path ghostFile( const std::string &kind, const std::string &place )
{
    std::string name = kind + "-";
    for ( char c : place )
    {
        const unsigned char u = static_cast<unsigned char>( c );
        name += ( std::isalnum( u ) || u >= 0x80 ) ? c : '_';
    }
    return utf8Path( dataDir() ) / "ghosts" / utf8Path( name + ".ghost" );
}

}   // namespace

void Ghost::record( const GhostFrameS &f )
{
    if ( !m_frames.empty() && f.m_t - m_frames.back().m_t < 1.0f / 30.0f ) return;
    m_frames.push_back( f );
}

bool Ghost::at( float t, GhostFrameS &out ) const
{
    if ( empty() || t > m_frames.back().m_t ) return false;
    const auto it = std::lower_bound( m_frames.begin(), m_frames.end(), t,
                                      []( const GhostFrameS &f, float v ) { return f.m_t < v; } );
    if ( it == m_frames.begin() )
    {
        out = m_frames.front();
        return true;
    }
    const GhostFrameS &b = *it, &a = *( it - 1 );
    const float        u = ( t - a.m_t ) / std::max( b.m_t - a.m_t, 1e-5f );
    out = a;
    out.m_t = t;
    out.m_progress = lerpf( a.m_progress, b.m_progress, u );
    out.m_a = lerpf( a.m_a, b.m_a, u );
    out.m_b = lerpf( a.m_b, b.m_b, u );
    const float *pa = &a.m_m.m0, *pb = &b.m_m.m0;
    float       *po = &out.m_m.m0;
    for ( int i = 0; i < 16; ++i ) po[i] = lerpf( pa[i], pb[i], u );
    return true;
}

float Ghost::timeAt( float progress ) const
{
    if ( empty() ) return -1.0f;
    for ( size_t i = 1; i < m_frames.size(); ++i )
        if ( m_frames[i].m_progress >= progress )
        {
            const GhostFrameS &a = m_frames[i - 1], &b = m_frames[i];
            const float        u = ( progress - a.m_progress ) / std::max( b.m_progress - a.m_progress, 1e-4f );
            return lerpf( a.m_t, b.m_t, clampf( u, 0.0f, 1.0f ) );
        }
    return -1.0f;
}

bool Ghost::save( const std::string &kind, const std::string &place ) const
{
    if ( empty() ) return false;
    const std::filesystem::path file = ghostFile( kind, place );
    std::error_code             ec;
    std::filesystem::create_directories( file.parent_path(), ec );
    std::ofstream out( file, std::ios::binary );
    if ( !out ) return false;
    const uint32_t count = static_cast<uint32_t>( m_frames.size() );
    out.write( Magic, 4 );
    out.write( reinterpret_cast<const char *>( &Version ), 4 );
    out.write( reinterpret_cast<const char *>( &m_time ), 4 );
    out.write( reinterpret_cast<const char *>( &count ), 4 );
    out.write( reinterpret_cast<const char *>( m_frames.data() ), static_cast<std::streamsize>( count * sizeof( GhostFrameS ) ) );
    return static_cast<bool>( out );
}

bool Ghost::load( const std::string &kind, const std::string &place )
{
    clear();
    std::ifstream in( ghostFile( kind, place ), std::ios::binary );
    if ( !in ) return false;
    char     magic[4] = {};
    uint32_t version = 0, count = 0;
    float    time = 0.0f;
    in.read( magic, 4 );
    in.read( reinterpret_cast<char *>( &version ), 4 );
    in.read( reinterpret_cast<char *>( &time ), 4 );
    in.read( reinterpret_cast<char *>( &count ), 4 );
    if ( !in || std::memcmp( magic, Magic, 4 ) != 0 || version != Version || count > 200000 ) return false;
    m_frames.resize( count );
    in.read( reinterpret_cast<char *>( m_frames.data() ), static_cast<std::streamsize>( count * sizeof( GhostFrameS ) ) );
    if ( !in )
    {
        clear();
        return false;
    }
    m_time = time;
    return true;
}

}   // namespace coldgold
