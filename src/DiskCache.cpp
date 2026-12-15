/**
 * @file DiskCache.cpp
 * @brief A memory on disk for what takes long to compute: see DiskCache.h.
 * @author Rene Weller
 */
#include "DiskCache.h"

#include "Config.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace coldgold
{

namespace
{

namespace fs = std::filesystem;

/**
 * @param[in] kind  what it is
 * @param[in] key   the inputs' hash
 * @return the cache file's path (empty: there is no folder for it)
 */
fs::path cachePath( const char *kind, std::uint64_t key )
{
    const std::string base = dataDir();
    if ( base.empty() ) return {};
    char name[64];
    std::snprintf( name, sizeof name, "%s_%016llx.bin", kind, static_cast<unsigned long long>( key ) );
    return fs::path( base ) / "cache" / name;
}

}   // namespace

void CacheKey::add( const void *data, size_t bytes )
{
    const unsigned char *p = static_cast<const unsigned char *>( data );
    for ( size_t i = 0; i < bytes; ++i ) m_hash = ( m_hash ^ p[i] ) * 1099511628211ull;
}

void CacheKey::addFile( const std::string &path )
{
    std::error_code ec;
    const fs::path  p( std::u8string( path.begin(), path.end() ) );
    const auto      size = static_cast<std::uint64_t>( fs::file_size( p, ec ) );
    const auto      stamp = static_cast<std::int64_t>( fs::last_write_time( p, ec ).time_since_epoch().count() );
    add( size ), add( stamp );
}

bool cacheRead( const char *kind, std::uint64_t key, std::vector<unsigned char> &data )
{
    const fs::path file = cachePath( kind, key );
    if ( file.empty() ) return false;
    std::ifstream in( file, std::ios::binary | std::ios::ate );
    if ( !in ) return false;
    const std::streamoff size = in.tellg();
    if ( size < 0 || size > ( 256ll << 20 ) ) return false;
    data.resize( static_cast<size_t>( size ) );
    in.seekg( 0 );
    return static_cast<bool>( in.read( reinterpret_cast<char *>( data.data() ), size ) );
}

bool cacheHasAny( const char *kind )
{
    const fs::path file = cachePath( kind, 0 );
    if ( file.empty() ) return false;
    std::error_code ec;
    const std::string prefix = std::string( kind ) + "_";
    for ( const fs::directory_entry &e : fs::directory_iterator( file.parent_path(), ec ) )
        if ( e.path().filename().string().compare( 0, prefix.size(), prefix ) == 0 ) return true;
    return false;
}

void cacheWrite( const char *kind, std::uint64_t key, const void *data, size_t bytes )
{
    const fs::path file = cachePath( kind, key );
    if ( file.empty() ) return;
    std::error_code ec;
    fs::create_directories( file.parent_path(), ec );
    // A name of its own (two copies of the game starting together must not write into the same file).
    char unique[40];
    std::snprintf( unique, sizeof unique, ".%llx.tmp",
                   static_cast<unsigned long long>( std::chrono::steady_clock::now().time_since_epoch().count() ) );
    const fs::path temp = file.string() + unique;
    {
        std::ofstream out( temp, std::ios::binary | std::ios::trunc );
        out.write( static_cast<const char *>( data ), static_cast<std::streamsize>( bytes ) );
        if ( !out ) return;
    }
    fs::rename( temp, file, ec );   // whole or not at all
    if ( ec ) fs::remove( temp, ec );
}

}   // namespace coldgold
