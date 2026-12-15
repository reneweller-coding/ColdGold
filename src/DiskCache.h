/**
 * @file DiskCache.h
 * @brief A memory on disk for what takes long to compute and depends on its inputs alone (the crowd's simplified
 *        bodies, the figures' retargeted clips): a file in the settings' folder under a hash of the inputs. A missing,
 *        damaged or foreign file is simply made again, a folder that cannot be written to costs nothing.
 * @author Rene Weller
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief A running FNV-1a hash of everything that goes into a cached result. */
class CacheKey
{
public:
    /**
     * @brief Adds bytes.
     * @param[in] data   the bytes
     * @param[in] bytes  how many
     */
    void add( const void *data, size_t bytes );

    /**
     * @brief Adds a value's bytes.
     * @param[in] v  the value (plain data)
     */
    template <class T>
    void add( const T &v )
    {
        add( &v, sizeof v );
    }

    /**
     * @brief Adds a text.
     * @param[in] s  the text
     */
    void add( const std::string &s ) { add( s.data(), s.size() ), add( s.size() ); }

    /**
     * @brief Adds a vector's contents.
     * @param[in] v  the vector (plain data)
     */
    template <class T>
    void addAll( const std::vector<T> &v )
    {
        add( v.data(), v.size() * sizeof( T ) ), add( v.size() );
    }

    /**
     * @brief Adds a file's identity: its size and the time it was written (not its contents: they may be megabytes).
     * @param[in] path  the file
     */
    void addFile( const std::string &path );

    /** @return the hash */
    std::uint64_t value() const { return m_hash; }

private:
    std::uint64_t m_hash = 1469598103934665603ull;   ///< the hash so far
};

/**
 * @brief Reads a cached result.
 * @param[in]  kind  what it is (the file's name starts with it)
 * @param[in]  key   the inputs' hash
 * @param[out] data  its bytes
 * @return a file was there (the caller checks the contents: they must fit what it expects)
 */
bool cacheRead( const char *kind, std::uint64_t key, std::vector<unsigned char> &data );

/**
 * @param[in] kind  what it is
 * @return any result of that kind is kept (a start with nothing kept is the first: it takes longer)
 */
bool cacheHasAny( const char *kind );

/**
 * @brief Keeps a result (whole or not at all; failures are ignored).
 * @param[in] kind   what it is
 * @param[in] key    the inputs' hash
 * @param[in] data   its bytes
 * @param[in] bytes  how many
 */
void cacheWrite( const char *kind, std::uint64_t key, const void *data, size_t bytes );

}   // namespace coldgold
