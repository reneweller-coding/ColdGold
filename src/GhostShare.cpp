/**
 * @file GhostShare.cpp
 * @brief Ghosts to share (see GhostShare.h): the file's writing and its careful reading, the export and import folders,
 *        the choice of an imported ghost to race against, and the checks that throw broken files at the reader.
 * @author Rene Weller
 */
#include "GhostShare.h"

#include "Bob.h"
#include "Config.h"
#include "Downhill.h"
#include "Game.h"
#include "Hill.h"
#include "Lang.h"
#include "Rng.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace coldgold
{

namespace
{

constexpr const char *Mark = "COLDGOLD-GHOST ";   ///< the first line's start
constexpr int         FileVersion = 1;            ///< the file's version
constexpr int         FrameFloats = 20;           ///< numbers a frame (time, progress, the matrix, two of the sport's)
constexpr int         MaxImportFiles = 200;       ///< files looked at in the import folder
constexpr const char *ChosenFile = "chosen.txt";  ///< the chosen imports (in the import folder)
constexpr const char *Extension = ".cgghost";     ///< a shared ghost's file ending

/** @return a path from UTF-8 text */
std::filesystem::path utf8Path( const std::string &s )
{
    return std::filesystem::path( std::u8string( s.begin(), s.end() ) );
}

/** @return UTF-8 text from a path */
std::string pathText( const std::filesystem::path &p )
{
    const std::u8string u = p.u8string();
    return std::string( u.begin(), u.end() );
}

/** @return the checksum (FNV-1a, 32 bits) of the bytes, going on from `h` */
uint32_t fnv( const std::string &bytes, uint32_t h = 2166136261u )
{
    for ( unsigned char ch : bytes ) h = ( h ^ ch ) * 16777619u;
    return h;
}

/** @return the name as a file may carry it: no control characters, no '=', at most GhostShareMaxName bytes, whole letters */
std::string cleanName( const std::string &name )
{
    std::string out;
    for ( unsigned char ch : name )
        if ( ch >= 0x20 && ch != 0x7F && ch != '=' ) out += static_cast<char>( ch );
    if ( out.size() > GhostShareMaxName )
    {
        size_t cut = GhostShareMaxName;
        while ( cut > 0 && ( static_cast<unsigned char>( out[cut] ) & 0xC0 ) == 0x80 ) --cut;   // not in a letter's middle
        out.resize( cut );
    }
    while ( !out.empty() && out.back() == ' ' ) out.pop_back();
    while ( !out.empty() && out.front() == ' ' ) out.erase( out.begin() );
    return out;
}

/** @return the text is a whole number of at most `digits` digits (no sign) */
bool digitsOnly( const std::string &t, size_t digits )
{
    if ( t.empty() || t.size() > digits ) return false;
    for ( char ch : t )
        if ( ch < '0' || ch > '9' ) return false;
    return true;
}

/** @return a file name from free text: letters, digits and UTF-8 kept, the rest a dash, at most 40 bytes */
std::string fileWord( const std::string &t )
{
    std::string out;
    for ( unsigned char ch : t )
    {
        const bool keep = ( ch >= '0' && ch <= '9' ) || ( ch >= 'A' && ch <= 'Z' ) || ( ch >= 'a' && ch <= 'z' ) || ch >= 0x80;
        if ( keep )
            out += static_cast<char>( ch );
        else if ( !out.empty() && out.back() != '-' )
            out += '-';
    }
    while ( !out.empty() && out.back() == '-' ) out.pop_back();
    if ( out.size() > 40 )
    {
        size_t cut = 40;
        while ( cut > 0 && ( static_cast<unsigned char>( out[cut] ) & 0xC0 ) == 0x80 ) --cut;
        out.resize( cut );
    }
    return out.empty() ? std::string( "x" ) : out;
}

/** @return a plain file name (no folder, nothing that climbs out of the import folder) */
bool plainName( const std::string &n )
{
    return !n.empty() && n.size() < 200 && n.find( '/' ) == std::string::npos && n.find( '\\' ) == std::string::npos && n.find( ".." ) == std::string::npos &&
           n.find( ':' ) == std::string::npos && n != ChosenFile;
}

/**
 * @brief Reads a file of at most `limit` bytes.
 * @param[in]  path   the file
 * @param[in]  limit  the most it may be
 * @param[out] out    its bytes
 * @return read (false when missing or too big)
 */
bool readSmall( const std::filesystem::path &path, size_t limit, std::string &out )
{
    std::error_code ec;
    const auto      size = std::filesystem::file_size( path, ec );
    if ( ec || size > limit ) return false;
    std::ifstream in( path, std::ios::binary );
    if ( !in ) return false;
    out.assign( static_cast<size_t>( size ), '\0' );
    in.read( out.data(), static_cast<std::streamsize>( size ) );
    return static_cast<bool>( in ) || in.gcount() == static_cast<std::streamsize>( size );
}

/** @brief A line of the chosen list: the file, and the sport and place it races at. */
struct ChosenS
{
    std::string m_file, m_kind, m_place;   ///< the line's three parts
};

/** @return the chosen list (lines of "file TAB kind TAB place"; broken lines left out) */
std::vector<ChosenS> readChosen()
{
    std::vector<ChosenS> out;
    std::string          text;
    if ( !readSmall( utf8Path( ghostImportDir() ) / ChosenFile, 64 * 1024, text ) ) return out;
    std::istringstream in( text );
    std::string        line;
    while ( std::getline( in, line ) && out.size() < 100 )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        const size_t a = line.find( '\t' ), b = a == std::string::npos ? a : line.find( '\t', a + 1 );
        if ( b == std::string::npos ) continue;
        ChosenS c{ line.substr( 0, a ), line.substr( a + 1, b - a - 1 ), line.substr( b + 1 ) };
        if ( plainName( c.m_file ) ) out.push_back( c );
    }
    return out;
}

/** @brief Writes the chosen list. */
void writeChosen( const std::vector<ChosenS> &list )
{
    std::error_code ec;
    std::filesystem::create_directories( utf8Path( ghostImportDir() ), ec );
    std::ofstream out( utf8Path( ghostImportDir() ) / ChosenFile, std::ios::binary );
    for ( const ChosenS &c : list ) out << c.m_file << '\t' << c.m_kind << '\t' << c.m_place << '\n';
}

}   // namespace

const std::vector<std::string> &ghostKinds()
{
    static const std::vector<std::string> kinds = { "downhill", "giant", "bob", "skeleton", "luge", "jump" };
    return kinds;
}

std::vector<std::string> ghostPlaces( const std::string &kind )
{
    std::vector<std::string> out;
    if ( kind == "downhill" )
        for ( const CourseS &c : downhillCourses() ) out.push_back( c.key() );
    else if ( kind == "giant" )
        for ( const CourseS &c : downhillCourses() ) out.push_back( giantSlalomCourse( c ).key() );
    else if ( kind == "bob" || kind == "skeleton" || kind == "luge" )
        for ( const BobTrackS &t : bobTracks() ) out.push_back( t.key() );
    else if ( kind == "jump" )
        for ( const HillSpecS &h : hillSpecs() ) out.push_back( h.m_name );
    return out;
}

std::string ghostKindName( const std::string &kind )
{
    const int d = kind == "downhill" ? D_DOWNHILL
                  : kind == "giant"  ? D_GIANT
                  : kind == "bob"    ? D_BOB
                  : kind == "skeleton" ? D_SKELETON
                  : kind == "luge"   ? D_LUGE
                                     : D_JUMP;
    return disciplineName( d );
}

std::string ghostExportDir()
{
    return pathText( utf8Path( dataDir() ) / "ghosts" / "export" );
}

std::string ghostImportDir()
{
    return pathText( utf8Path( dataDir() ) / "ghosts" / "import" );
}

std::string ghostEncode( const Ghost &ghost, const std::string &name, const std::string &kind, const std::string &place )
{
    const std::vector<GhostFrameS> &frames = ghost.frames();
    if ( ghost.empty() || static_cast<int>( frames.size() ) > GhostShareMaxFrames ) return "";
    std::string who = cleanName( name );
    if ( who.empty() ) who = "?";
    std::string data;
    data.reserve( frames.size() * FrameFloats * 4 );
    for ( const GhostFrameS &f : frames )
    {
        float v[FrameFloats] = { f.m_t, f.m_progress };
        std::memcpy( v + 2, &f.m_m.m0, 16 * sizeof( float ) );
        v[18] = f.m_a;
        v[19] = f.m_b;
        data.append( reinterpret_cast<const char *>( v ), sizeof v );   // little-endian on every machine the game runs on
    }
    char timeText[32];
    std::snprintf( timeText, sizeof timeText, "%.4f", static_cast<double>( ghost.time() ) );
    const std::string count = std::to_string( frames.size() );
    const uint32_t    check = fnv( data, fnv( who + "\n" + kind + "\n" + place + "\n" + timeText + "\n" + count + "\n" ) );
    char              checkText[16];
    std::snprintf( checkText, sizeof checkText, "%08x", check );
    return std::string( Mark ) + std::to_string( FileVersion ) + "\nname=" + who + "\nkind=" + kind + "\nplace=" + place + "\ntime=" + timeText + "\nframes=" + count +
           "\ncheck=" + checkText + "\n\n" + data;
}

bool ghostDecode( const std::string &bytes, SharedGhostS &out, std::string *why )
{
    auto refuse = [why]( const char *de, const char *en )
    {
        if ( why ) *why = L( de, en );
        return false;
    };
    if ( bytes.size() > GhostShareMaxBytes ) return refuse( "zu gro\xC3\x9F", "too big" );
    // The head: short lines up to an empty one.
    std::vector<std::string> lines;
    size_t                   at = 0;
    for ( ;; )
    {
        const size_t eol = bytes.find( '\n', at );
        if ( eol == std::string::npos || eol - at > 300 || lines.size() > 12 ) return refuse( "kein Geist", "not a ghost" );
        const std::string line = bytes.substr( at, eol - at );
        at = eol + 1;
        if ( line.empty() ) break;
        lines.push_back( line );
    }
    if ( lines.empty() || lines[0].compare( 0, std::strlen( Mark ), Mark ) != 0 ) return refuse( "kein Geist", "not a ghost" );
    if ( lines[0].substr( std::strlen( Mark ) ) != std::to_string( FileVersion ) ) return refuse( "andere Version", "another version" );
    std::string name, kind, place, timeText, countText, checkText;
    int         seen = 0;
    for ( size_t i = 1; i < lines.size(); ++i )
    {
        const size_t eq = lines[i].find( '=' );
        if ( eq == std::string::npos ) return refuse( "kein Geist", "not a ghost" );
        const std::string k = lines[i].substr( 0, eq ), val = lines[i].substr( eq + 1 );
        std::string      *into = k == "name" ? &name : k == "kind" ? &kind : k == "place" ? &place : k == "time" ? &timeText : k == "frames" ? &countText : k == "check" ? &checkText : nullptr;
        if ( !into ) continue;   // a later version's key: left alone
        if ( !into->empty() || val.empty() ) return refuse( "kein Geist", "not a ghost" );
        *into = val;
        ++seen;
    }
    if ( seen != 6 ) return refuse( "unvollst\xC3\xA4ndig", "incomplete" );
    if ( std::find( ghostKinds().begin(), ghostKinds().end(), kind ) == ghostKinds().end() ) return refuse( "unbekannter Sport", "unknown sport" );
    const std::vector<std::string> places = ghostPlaces( kind );
    if ( std::find( places.begin(), places.end(), place ) == places.end() ) return refuse( "unbekannter Ort", "unknown place" );
    if ( cleanName( name ) != name || name.empty() ) return refuse( "Name ung\xC3\xBCltig", "bad name" );
    // The time: a plain number with a point, finite, between a second and an hour.
    if ( timeText.size() > 16 || timeText.find_first_not_of( "0123456789." ) != std::string::npos ) return refuse( "Zeit ung\xC3\xBCltig", "bad time" );
    char        *end = nullptr;
    const float  time = std::strtof( timeText.c_str(), &end );
    if ( end != timeText.c_str() + timeText.size() || !std::isfinite( time ) || time < 1.0f || time > 3600.0f ) return refuse( "Zeit ung\xC3\xBCltig", "bad time" );
    if ( !digitsOnly( countText, 6 ) ) return refuse( "L\xC3\xA4nge falsch", "wrong length" );
    const int count = std::atoi( countText.c_str() );
    if ( count < 2 || count > GhostShareMaxFrames ) return refuse( "L\xC3\xA4nge falsch", "wrong length" );
    if ( bytes.size() - at != static_cast<size_t>( count ) * FrameFloats * 4 ) return refuse( "L\xC3\xA4nge falsch", "wrong length" );
    if ( checkText.size() != 8 || checkText.find_first_not_of( "0123456789abcdef" ) != std::string::npos ) return refuse( "Pr\xC3\xBC" "fsumme falsch", "wrong checksum" );
    const std::string data = bytes.substr( at );
    const uint32_t    check = fnv( data, fnv( name + "\n" + kind + "\n" + place + "\n" + timeText + "\n" + countText + "\n" ) );
    if ( static_cast<uint32_t>( std::strtoul( checkText.c_str(), nullptr, 16 ) ) != check ) return refuse( "Pr\xC3\xBC" "fsumme falsch", "wrong checksum" );
    // The frames: every number finite and sane, the times in their order and within the run.
    std::vector<GhostFrameS> frames( static_cast<size_t>( count ) );
    float                    last = -1.0f;
    for ( int i = 0; i < count; ++i )
    {
        float v[FrameFloats];
        std::memcpy( v, data.data() + static_cast<size_t>( i ) * sizeof v, sizeof v );
        for ( float x : v )
            if ( !std::isfinite( x ) || std::fabs( x ) > 1.0e6f ) return refuse( "Zahlen ung\xC3\xBCltig", "bad numbers" );
        if ( v[0] < 0.0f || v[0] < last || v[0] > time + 30.0f ) return refuse( "Zeiten ung\xC3\xBCltig", "bad times" );
        last = v[0];
        GhostFrameS &f = frames[static_cast<size_t>( i )];
        f.m_t = v[0];
        f.m_progress = v[1];
        std::memcpy( &f.m_m.m0, v + 2, 16 * sizeof( float ) );
        f.m_a = v[18];
        f.m_b = v[19];
    }
    out.m_name = name;
    out.m_kind = kind;
    out.m_place = place;
    out.m_time = time;
    out.m_ghost.assign( std::move( frames ), time );
    return true;
}

std::vector<OwnGhostS> ghostOwn()
{
    std::vector<OwnGhostS> out;
    for ( const std::string &kind : ghostKinds() )
        for ( const std::string &place : ghostPlaces( kind ) )
        {
            Ghost g;
            if ( g.load( kind, place ) && !g.empty() && g.time() > 0.0f ) out.push_back( { kind, place, g.time() } );
        }
    return out;
}

bool ghostExport( const std::string &kind, const std::string &place, const std::string &name, std::string *file )
{
    Ghost g;
    if ( !g.load( kind, place ) ) return false;
    const std::string bytes = ghostEncode( g, name, kind, place );
    if ( bytes.empty() ) return false;
    // A name to find it by: sport, place, time, player ("downhill_Gamskar_1-23.41_Lena.cgghost").
    const int   total = static_cast<int>( std::lround( g.time() * 100.0f ) );
    char        time[32];
    std::snprintf( time, sizeof time, "%d-%02d.%02d", total / 6000, total / 100 % 60, total % 100 );
    const std::string     fileName = kind + "_" + fileWord( place ) + "_" + time + "_" + fileWord( cleanName( name ) ) + Extension;
    std::error_code       ec;
    std::filesystem::create_directories( utf8Path( ghostExportDir() ), ec );
    std::ofstream out( utf8Path( ghostExportDir() ) / utf8Path( fileName ), std::ios::binary );
    if ( !out ) return false;
    out.write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
    if ( !out ) return false;
    if ( file ) *file = fileName;
    return true;
}

std::vector<SharedGhostS> ghostImports( int *refused )
{
    std::vector<SharedGhostS> out;
    int                       bad = 0, looked = 0;
    std::error_code           ec;
    const std::filesystem::path dir = utf8Path( ghostImportDir() );
    for ( std::filesystem::directory_iterator it( dir, ec ), end; !ec && it != end && looked < MaxImportFiles; it.increment( ec ) )
    {
        std::error_code fe;
        if ( !it->is_regular_file( fe ) || fe ) continue;
        const std::string name = pathText( it->path().filename() );
        if ( name == ChosenFile ) continue;
        ++looked;
        std::string  bytes;
        SharedGhostS g;
        if ( !plainName( name ) || !readSmall( it->path(), GhostShareMaxBytes, bytes ) || !ghostDecode( bytes, g, nullptr ) )
        {
            ++bad;
            continue;
        }
        g.m_file = name;
        out.push_back( std::move( g ) );
    }
    std::sort( out.begin(), out.end(),
               []( const SharedGhostS &a, const SharedGhostS &b )
               { return a.m_kind != b.m_kind ? a.m_kind < b.m_kind : a.m_place != b.m_place ? a.m_place < b.m_place : a.m_time < b.m_time; } );
    if ( refused ) *refused = bad;
    return out;
}

bool ghostIsChosen( const std::string &file )
{
    for ( const ChosenS &c : readChosen() )
        if ( c.m_file == file ) return true;
    return false;
}

void ghostChoose( const SharedGhostS &ghost, bool on )
{
    if ( !plainName( ghost.m_file ) ) return;
    std::vector<ChosenS> list = readChosen();
    std::erase_if( list, [&]( const ChosenS &c ) { return c.m_file == ghost.m_file || ( c.m_kind == ghost.m_kind && c.m_place == ghost.m_place ); } );
    if ( on ) list.push_back( { ghost.m_file, ghost.m_kind, ghost.m_place } );
    writeChosen( list );
}

bool ghostChosen( const std::string &kind, const std::string &place, Ghost &ghost, std::string &name )
{
    name.clear();
    for ( const ChosenS &c : readChosen() )
    {
        if ( c.m_kind != kind || c.m_place != place ) continue;
        // Read and checked again: the file may have changed since it was chosen.
        std::string  bytes;
        SharedGhostS g;
        if ( !readSmall( utf8Path( ghostImportDir() ) / utf8Path( c.m_file ), GhostShareMaxBytes, bytes ) || !ghostDecode( bytes, g, nullptr ) || g.m_kind != kind ||
             g.m_place != place )
            continue;
        ghost = g.m_ghost;
        name = g.m_name;
        return true;
    }
    return false;
}

std::string ghostLabel( const std::string &name )
{
    size_t cut = std::min( name.size(), static_cast<size_t>( 10 ) );
    while ( cut > 0 && cut < name.size() && ( static_cast<unsigned char>( name[cut] ) & 0xC0 ) == 0x80 ) --cut;   // not in a letter's middle
    return name.substr( 0, cut ) + " ";
}

void checkGhostShare( VerdictS &v )
{
    std::printf( "ghost share:\n" );
    // A made-up run on the first downhill course: a minute at 30 frames a second.
    Ghost g;
    for ( int i = 0; i <= 1800; ++i )
    {
        GhostFrameS f;
        f.m_t = static_cast<float>( i ) / 30.0f;
        f.m_progress = f.m_t * 24.0f;
        f.m_m = MatrixTranslate( f.m_progress, -0.3f * f.m_progress, std::sin( f.m_t ) * 4.0f );
        f.m_a = 0.5f + 0.5f * std::sin( f.m_t * 3.0f );
        f.m_b = 0.1f * static_cast<float>( i % 7 );
        g.record( f );
    }
    g.finish( 60.0f );
    const std::string place = ghostPlaces( "downhill" ).front();
    const std::string file = ghostEncode( g, "Lena \xC3\x96" "berg", "downhill", place );
    SharedGhostS      back;
    std::string       why;
    const bool        good = ghostDecode( file, back, &why );
    GhostFrameS       a, b;
    const bool        same = good && back.m_name == "Lena \xC3\x96" "berg" && back.m_kind == "downhill" && back.m_place == place && std::fabs( back.m_time - 60.0f ) < 1e-3f &&
                      back.m_ghost.frames().size() == g.frames().size() && g.at( 33.3f, a ) && back.m_ghost.at( 33.3f, b ) && std::fabs( a.m_m.m12 - b.m_m.m12 ) < 1e-4f &&
                      std::fabs( a.m_a - b.m_a ) < 1e-5f;
    v.fail( !same, "ghost share: a written ghost does not read back the same (" + why + ")", 0.0f );
    v.fail( file.size() > GhostShareMaxBytes || file.size() < 1000, "ghost share: a minute's ghost is not a small file", static_cast<float>( file.size() ) );
    // Changed by hand: each of these must be refused.
    auto with = [&]( const std::string &from, const std::string &to )
    {
        std::string t = file;
        const size_t at = t.find( from );
        if ( at != std::string::npos ) t.replace( at, from.size(), to );
        return t;
    };
    const std::string wrong[] = { with( "COLDGOLD-GHOST 1", "COLDGOLD-GHOST 2" ), with( "kind=downhill", "kind=curling" ), with( "place=" + place, "place=Nirgendwo" ),
                                  with( "frames=", "frames=9" ), with( "time=60.0000", "time=nan" ), with( "time=60.0000", "time=59.0000" ),
                                  with( "name=Lena", "name=Lina" ), with( "check=", "check=0" ), file.substr( 0, file.size() - 1 ), file + "x",
                                  with( "kind=downhill", "kind=bob" ), std::string( "COLDGOLD-GHOST 1\nframes=999999\n\n" ), std::string() };
    int refusedHand = 0;
    for ( const std::string &t : wrong )
    {
        SharedGhostS x;
        refusedHand += ghostDecode( t, x, nullptr ) ? 0 : 1;
    }
    v.fail( refusedHand != static_cast<int>( sizeof wrong / sizeof wrong[0] ), "ghost share: a file changed by hand was taken", static_cast<float>( refusedHand ) );
    // The fuzz: bytes flipped, cut, grown, shuffled, or nothing but noise; nothing changed may pass, nothing may crash.
    Rng rng( 4242u );
    int tries = 0, passed = 0;
    for ( int i = 0; i < 4000; ++i )
    {
        std::string t = file;
        switch ( i % 5 )
        {
        case 0:
            for ( int k = 1 + rng.below( 6 ); k > 0; --k ) t[static_cast<size_t>( rng.below( static_cast<int>( t.size() ) ) )] ^= static_cast<char>( 1 + rng.below( 255 ) );
            break;
        case 1: t.resize( static_cast<size_t>( rng.below( static_cast<int>( t.size() ) ) ) ); break;
        case 2:
            for ( int k = rng.below( 400 ); k > 0; --k ) t.insert( t.begin() + rng.below( static_cast<int>( t.size() ) ), static_cast<char>( rng.below( 256 ) ) );
            break;
        case 3:
            t.resize( static_cast<size_t>( rng.below( 3000 ) ) );
            for ( char &ch : t ) ch = static_cast<char>( rng.below( 256 ) );
            if ( rng.below( 2 ) ) t = std::string( Mark ) + "1\n" + t;
            break;
        default:
            // A head line of noise in the middle of a good head.
            t.insert( t.find( "\nkind=" ) + 1, std::string( "x=" ) + std::to_string( rng.below( 1000000 ) ) + "\n" );
            t.replace( t.find( "frames=" ), 7, rng.below( 2 ) ? "frames=-" : "frames=0" );
            break;
        }
        SharedGhostS x;
        ++tries;
        if ( ghostDecode( t, x, nullptr ) )
        {
            ++passed;
            v.fail( t != file, "ghost share: a broken file was taken", static_cast<float>( i ) );
        }
    }
    // Through the folders: an export, an import, a broken file beside it, the choice and the ghost raced against.
    bool folders = true;
    {
        // The player's own choices are put back afterwards.
        std::string     keptChoice;
        const bool      hadChoice = readSmall( utf8Path( ghostImportDir() ) / ChosenFile, 64 * 1024, keptChoice );
        std::error_code ec;
        std::filesystem::create_directories( utf8Path( ghostImportDir() ), ec );
        const std::filesystem::path good1 = utf8Path( ghostImportDir() ) / "check-good.cgghost", bad1 = utf8Path( ghostImportDir() ) / "check-bad.cgghost";
        {
            std::ofstream o1( good1, std::ios::binary ), o2( bad1, std::ios::binary );
            o1.write( file.data(), static_cast<std::streamsize>( file.size() ) );
            o2 << "COLDGOLD-GHOST 1\nname=x\n\n" << std::string( 100, '\xFF' );
        }
        int                             refused = 0;
        const std::vector<SharedGhostS> list = ghostImports( &refused );
        const auto it = std::find_if( list.begin(), list.end(), []( const SharedGhostS &s ) { return s.m_file == "check-good.cgghost"; } );
        folders = folders && it != list.end() && refused >= 1;
        if ( it != list.end() )
        {
            ghostChoose( *it, true );
            Ghost       raced;
            std::string who;
            folders = folders && ghostIsChosen( it->m_file ) && ghostChosen( "downhill", place, raced, who ) && who == "Lena \xC3\x96" "berg" && raced.frames().size() == g.frames().size();
            ghostChoose( *it, false );
            folders = folders && !ghostIsChosen( it->m_file ) && !ghostChosen( "downhill", place, raced, who );
        }
        std::filesystem::remove( good1, ec );
        std::filesystem::remove( bad1, ec );
        std::filesystem::remove( utf8Path( ghostImportDir() ) / ChosenFile, ec );
        // A chosen list that points out of the folder is not followed.
        writeChosen( { { "../../settings.ini", "downhill", place } } );
        Ghost       raced;
        std::string who;
        folders = folders && readChosen().empty() && !ghostChosen( "downhill", place, raced, who );
        std::filesystem::remove( utf8Path( ghostImportDir() ) / ChosenFile, ec );
        if ( hadChoice )
        {
            std::ofstream again( utf8Path( ghostImportDir() ) / ChosenFile, std::ios::binary );
            again.write( keptChoice.data(), static_cast<std::streamsize>( keptChoice.size() ) );
        }
    }
    // The export: an own best run (put in for the check, the one there before put back) is written as a shared file that
    // reads back with the name it was given, and the own runs' list holds it.
    bool exported = false;
    {
        Ghost      before;
        const bool had = before.load( "downhill", place );
        g.save( "downhill", place );
        std::string written, bytes;
        SharedGhostS x;
        const std::vector<OwnGhostS> mine = ghostOwn();
        exported = ghostExport( "downhill", place, "Lena", &written ) && written.find( ".cgghost" ) != std::string::npos &&
                   readSmall( utf8Path( ghostExportDir() ) / utf8Path( written ), GhostShareMaxBytes, bytes ) && ghostDecode( bytes, x, nullptr ) && x.m_name == "Lena" &&
                   std::any_of( mine.begin(), mine.end(), [&]( const OwnGhostS &o ) { return o.m_kind == "downhill" && o.m_place == place; } );
        std::error_code ec;
        if ( !written.empty() ) std::filesystem::remove( utf8Path( ghostExportDir() ) / utf8Path( written ), ec );
        if ( had )
            before.save( "downhill", place );
        else
        {
            std::string name = "downhill-";
            for ( unsigned char ch : place ) name += ( std::isalnum( ch ) || ch >= 0x80 ) ? static_cast<char>( ch ) : '_';
            std::filesystem::remove( utf8Path( dataDir() ) / "ghosts" / utf8Path( name + ".ghost" ), ec );
        }
    }
    v.fail( !exported, "ghost share: an own best run is not exported as a file that reads back", 0.0f );
    v.fail( ghostLabel( "\xC3\x96\xC3\x96\xC3\x96\xC3\x96\xC3\x96\xC3\x96" ) != "\xC3\x96\xC3\x96\xC3\x96\xC3\x96\xC3\x96 ", "ghost share: a name is cut in a letter's middle", 0.0f );
    v.fail( !folders, "ghost share: the import folder, the choice or the race against an import does not work", 0.0f );
    v.fail( ghostPlaces( "jump" ).empty() || ghostPlaces( "bob" ).empty() || ghostPlaces( "giant" ).empty() || !ghostPlaces( "curling" ).empty(),
            "ghost share: the places of the shared sports are not there", 0.0f );
    std::printf( "  %zu bytes for a minute, %d hand-made faults refused, %d fuzzed files (%d unchanged passed)\n", file.size(), refusedHand, tries, passed );
}

}   // namespace coldgold
