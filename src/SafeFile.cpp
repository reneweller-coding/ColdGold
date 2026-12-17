/**
 * @file SafeFile.cpp
 * @brief Atomic writes with a backup (see SafeFile.h).
 * @author Rene Weller
 */
#include "SafeFile.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace coldgold
{

namespace
{

/**
 * @param[in]  file     a file
 * @param[out] content  its bytes
 * @return it could be read
 */
bool slurp( const std::filesystem::path &file, std::string &content )
{
    std::ifstream in( file, std::ios::binary );
    if ( !in ) return false;
    content.assign( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
    return true;
}

/** @return the text is whole by the validator (or, without one, not empty) */
bool whole( const std::string &text, const FileValidatorT &valid )
{
    return valid ? valid( text ) : !text.empty();
}

}   // namespace

std::filesystem::path backupOf( const std::filesystem::path &file )
{
    return std::filesystem::path( file.string() + ".bak" );
}

bool writeSafely( const std::filesystem::path &file, const std::string &content, const FileValidatorT &valid )
{
    std::error_code ec;
    if ( file.has_parent_path() ) std::filesystem::create_directories( file.parent_path(), ec );
    const std::filesystem::path tmp( file.string() + ".tmp" );
    {
        std::ofstream out( tmp, std::ios::binary | std::ios::trunc );
        if ( !out ) return false;
        out.write( content.data(), static_cast<std::streamsize>( content.size() ) );
        out.flush();
        if ( !out ) return false;
    }
    // Read back what the disk has: a full disk or a dying stick leaves a short file, which never becomes the file.
    std::string check;
    if ( !slurp( tmp, check ) || check != content || !whole( check, valid ) )
    {
        std::filesystem::remove( tmp, ec );
        return false;
    }
    // The file as it is now, if it is whole, is the backup (a broken one never replaces a good backup).
    std::string old;
    if ( slurp( file, old ) && whole( old, valid ) )
    {
        const std::filesystem::path bak = backupOf( file );
        std::filesystem::copy_file( file, bak, std::filesystem::copy_options::overwrite_existing, ec );
    }
    std::filesystem::rename( tmp, file, ec );
    if ( ec )
    {
        // Some systems do not rename over a file: out of the way first (the backup has it).
        std::filesystem::remove( file, ec );
        std::filesystem::rename( tmp, file, ec );
    }
    return !ec;
}

bool readSafely( const std::filesystem::path &file, std::string &content, const FileValidatorT &valid, bool *fromBackup )
{
    if ( fromBackup ) *fromBackup = false;
    std::string text;
    if ( slurp( file, text ) && whole( text, valid ) )
    {
        content = text;
        return true;
    }
    if ( slurp( backupOf( file ), text ) && whole( text, valid ) )
    {
        content = text;
        if ( fromBackup ) *fromBackup = true;
        return true;
    }
    return false;
}

}   // namespace coldgold
