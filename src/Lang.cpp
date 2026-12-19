/**
 * @file Lang.cpp
 * @brief The language of the texts, and the tables of the translated ones (French, Italian, Norwegian).
 *
 * A table is a file of lines "english<TAB>translation" (lang/<code>.tsv, built into the program by cmake/Embed.cmake;
 * tools/lang_extract.py finds the texts in the code). It is read once, the first time its language is chosen, into a
 * hash map from the English text to its translation; L() then costs a hash of the English, which the HUD's few
 * hundred texts a frame do not notice. A text the table lacks stays English. With COLDGOLD_LANG_DIR set, the files are
 * read from that folder instead (translations tried without a build); with COLDGOLD_LANG_LOG set, every English text a
 * table lacks is written once into that file (the sweep collects them).
 *
 * A text the code builds with numbers in it ("1.35 km · 47 gates · two runs") is found by its pattern: its numbers
 * become "#" ("# km · # gates · two runs", a line of lang/extra.tsv), the pattern's translation gets them back in their
 * order (with a decimal comma where the language writes one). A text joined from parts with " · " that is not in the
 * table as a whole is translated part by part ("1.40 km · gentle rolls · sunrise"). Such a text is made once and kept.
 * @author Rene Weller
 */
#include "Lang.h"

#include "Assets.h"

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <mutex>
#include <set>
#include <sstream>
#include <string_view>
#include <unordered_map>

namespace coldgold
{

namespace
{

LangE g_language = LangE::DE;   ///< the language chosen

/** @brief A translated language's table. */
struct TableS
{
    bool                                               m_read = false;   ///< its file was read
    std::deque<std::string>                            m_texts;          ///< the keys and translations (never move)
    std::unordered_map<std::string_view, const char *> m_map;            ///< English -> translation (nullptr: English)
    std::unordered_map<std::string, std::string>       m_built;          ///< texts with numbers, translated by pattern
};

std::mutex g_builtLock;   ///< guards TableS::m_built (a loading thread may ask too)

TableS g_tables[static_cast<int>( LangE::COUNT )];   ///< per language (German and English stay empty)

/**
 * @param[in] s  a field of the file (\n, \t and \\ written so)
 * @return its text
 */
std::string unescape( std::string_view s )
{
    std::string out;
    out.reserve( s.size() );
    for ( size_t i = 0; i < s.size(); ++i )
    {
        if ( s[i] != '\\' || i + 1 == s.size() )
        {
            out += s[i];
            continue;
        }
        const char c = s[++i];
        out += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c;
    }
    return out;
}

/**
 * @param[in] lang  a translated language
 * @return its file's text: from COLDGOLD_LANG_DIR when that is set and has it, else the one built in ("" when none)
 */
std::string fileText( LangE lang )
{
    const std::string name = std::string( languageCode( lang ) ) + ".tsv";
    if ( const char *dir = std::getenv( "COLDGOLD_LANG_DIR" ) )
    {
        std::ifstream in( std::string( dir ) + "/" + name, std::ios::binary );
        if ( in )
        {
            std::stringstream ss;
            ss << in.rdbuf();
            return ss.str();
        }
    }
    int                  size = 0;
    const unsigned char *data = embeddedAsset( name.c_str(), &size );
    return data ? std::string( reinterpret_cast<const char *>( data ), static_cast<size_t>( size ) ) : std::string();
}

/**
 * @brief Calls f( english, translation ) for each line of a file (comments and empty lines, which have no tab, are
 *        skipped; a third column would be a note and is left out).
 * @param[in] text  the file's text
 * @param[in] f     the call
 */
template<class F>
void eachLine( const std::string &text, F f )
{
    size_t at = 0;
    while ( at < text.size() )
    {
        size_t end = text.find( '\n', at );
        if ( end == std::string::npos ) end = text.size();
        std::string_view line( text.data() + at, end - at );
        at = end + 1;
        if ( !line.empty() && line.back() == '\r' ) line.remove_suffix( 1 );
        // A comment is a line without a tab (a pattern's key may begin with "#").
        const size_t tab = line.find( '\t' );
        if ( tab == std::string_view::npos ) continue;
        std::string_view value = line.substr( tab + 1 );
        const size_t     note = value.find( '\t' );
        if ( note != std::string_view::npos ) value = value.substr( 0, note );
        f( unescape( line.substr( 0, tab ) ), unescape( value ) );
    }
}

/**
 * @brief Reads a translated language's table, once.
 * @param[in] lang  the language
 */
void readTable( LangE lang )
{
    TableS &t = g_tables[static_cast<int>( lang )];
    if ( t.m_read ) return;
    t.m_read = true;
    eachLine( fileText( lang ),
              [&t]( std::string en, std::string text )
              {
                  if ( text.empty() ) return;
                  t.m_texts.push_back( std::move( en ) );
                  const std::string_view key = t.m_texts.back();
                  const char            *shown = nullptr;
                  if ( text != "=" )
                  {
                      t.m_texts.push_back( std::move( text ) );
                      shown = t.m_texts.back().c_str();
                  }
                  t.m_map.emplace( key, shown );
              } );
}

/**
 * @brief Notes an English text the table lacks into COLDGOLD_LANG_LOG's file, once (nothing without it).
 * @param[in] en  the text
 */
void noteMissing( const char *en )
{
    static const char *path = std::getenv( "COLDGOLD_LANG_LOG" );
    if ( !path || !*path ) return;
    // Numbers, units and signs alone are not texts to translate.
    bool word = false;
    for ( const char *c = en; *c && !word; ++c ) word = ( *c >= 'A' && *c <= 'Z' ) || ( *c >= 'a' && *c <= 'z' );
    if ( !word ) return;
    static std::mutex            lock;
    static std::set<std::string> seen;
    const std::lock_guard        guard( lock );
    if ( !seen.insert( std::string( languageCode( g_language ) ) + en ).second ) return;
    std::string line;
    for ( const char *c = en; *c; ++c )
    {
        if ( *c == '\n' || *c == '\t' || *c == '\\' ) line += '\\';
        line += *c == '\n' ? 'n' : *c == '\t' ? 't' : *c;
    }
    if ( FILE *f = std::fopen( path, "ab" ) )
    {
        std::fprintf( f, "%s\t%s\n", languageCode( g_language ), line.c_str() );
        std::fclose( f );
    }
}

/**
 * @brief Translates a text with numbers in it by its pattern (the numbers as "#"), once; the result is kept.
 * @param[in,out] t   the language's table
 * @param[in]     en  the English text
 * @return the translation, or nullptr when the text has no number or its pattern is not in the table
 */
const char *byPattern( TableS &t, const char *en )
{
    std::string              pattern;
    std::vector<std::string> numbers;
    for ( const char *c = en; *c; )
    {
        if ( *c < '0' || *c > '9' )
        {
            pattern += *c++;
            continue;
        }
        std::string n;
        while ( *c >= '0' && *c <= '9' ) n += *c++;
        if ( ( *c == '.' || *c == ',' ) && c[1] >= '0' && c[1] <= '9' )
        {
            n += decimalComma() ? ',' : '.';
            ++c;
            while ( *c >= '0' && *c <= '9' ) n += *c++;
        }
        numbers.push_back( n );
        pattern += '#';
    }
    if ( numbers.empty() ) return nullptr;
    const auto it = t.m_map.find( std::string_view( pattern ) );
    if ( it == t.m_map.end() || !it->second ) return nullptr;
    const std::lock_guard guard( g_builtLock );
    const auto            made = t.m_built.find( en );
    if ( made != t.m_built.end() ) return made->second.c_str();
    // A bound on what is kept: texts with numbers in them are few (the notes of places), not a clock.
    if ( t.m_built.size() >= 4096 ) return nullptr;
    std::string out;
    size_t      next = 0;
    for ( const char *c = it->second; *c; ++c )
        out += *c == '#' && next < numbers.size() ? numbers[next++] : std::string( 1, *c );
    return t.m_built.emplace( en, std::move( out ) ).first->second.c_str();
}

/**
 * @brief Translates a text joined from parts with " · " part by part (each part whole or by its pattern), once.
 * @param[in,out] t   the language's table
 * @param[in]     en  the English text
 * @return the translation, or nullptr when the text has no such parts or none of them is in the table
 */
const char *byParts( TableS &t, const char *en )
{
    static const std::string_view dot = " \xC2\xB7 ";
    const std::string_view        all( en );
    if ( all.find( dot ) == std::string_view::npos ) return nullptr;
    std::string out;
    bool        any = false;
    for ( size_t at = 0; at <= all.size(); )
    {
        size_t end = all.find( dot, at );
        if ( end == std::string_view::npos ) end = all.size();
        const std::string part( all.substr( at, end - at ) );
        const auto        it = t.m_map.find( std::string_view( part ) );
        const char       *shown = it != t.m_map.end() && it->second ? it->second : nullptr;
        if ( !shown && it == t.m_map.end() ) shown = byPattern( t, part.c_str() );
        if ( !shown && it == t.m_map.end() ) noteMissing( part.c_str() );
        any = any || shown;
        out += shown ? shown : part;
        if ( end < all.size() ) out += dot;
        at = end + dot.size();
    }
    if ( !any ) return nullptr;
    const std::lock_guard guard( g_builtLock );
    const auto            made = t.m_built.find( en );
    if ( made != t.m_built.end() ) return made->second.c_str();
    if ( t.m_built.size() >= 4096 ) return nullptr;
    return t.m_built.emplace( en, std::move( out ) ).first->second.c_str();
}

}   // namespace

LangE language()
{
    return g_language == LangE::DE ? LangE::DE : LangE::EN;
}

LangE chosenLanguage()
{
    return g_language;
}

void setLanguage( LangE lang )
{
    const int n = static_cast<int>( lang );
    g_language = n >= 0 && n < static_cast<int>( LangE::COUNT ) ? lang : LangE::DE;
    if ( g_language != LangE::DE && g_language != LangE::EN ) readTable( g_language );
}

const char *languageName( LangE lang )
{
    switch ( lang )
    {
        case LangE::EN: return "English";
        case LangE::FR: return "Fran\xC3\xA7" "ais";
        case LangE::IT: return "Italiano";
        case LangE::NO: return "Norsk";
        default: return "Deutsch";
    }
}

const char *languageCode( LangE lang )
{
    switch ( lang )
    {
        case LangE::EN: return "en";
        case LangE::FR: return "fr";
        case LangE::IT: return "it";
        case LangE::NO: return "no";
        default: return "de";
    }
}

int languageOfCode( const std::string &code )
{
    if ( code == "nb" ) return static_cast<int>( LangE::NO );
    for ( int l = 0; l < static_cast<int>( LangE::COUNT ); ++l )
        if ( code == languageCode( static_cast<LangE>( l ) ) ) return l;
    return -1;
}

std::string ordinal( int n, const char *de, const char *en, bool feminine )
{
    std::string piece = L( de, en );
    if ( n == 1 && chosenLanguage() == LangE::FR && !piece.empty() && piece[0] == 'e' ) piece = std::string( feminine ? "re" : "er" ) + piece.substr( 1 );
    return std::to_string( n ) + piece;
}

bool decimalComma()
{
    return g_language != LangE::EN;
}

const char *translate( const char *en )
{
    if ( !en || g_language == LangE::DE || g_language == LangE::EN ) return en;
    TableS    &t = g_tables[static_cast<int>( g_language )];
    const auto it = t.m_map.find( std::string_view( en ) );
    if ( it != t.m_map.end() ) return it->second ? it->second : en;
    if ( const char *built = byPattern( t, en ) ) return built;
    if ( const char *built = byParts( t, en ) ) return built;
    noteMissing( en );
    return en;
}

LangFileS readLanguageFile( LangE lang )
{
    LangFileS             file;
    const std::string     text = fileText( lang );
    std::set<std::string> keys;
    file.m_found = !text.empty();
    eachLine( text,
              [&]( std::string en, std::string shown )
              {
                  if ( !keys.insert( en ).second ) file.m_duplicates.push_back( en );
                  file.m_lines.emplace_back( std::move( en ), std::move( shown ) );
              } );
    return file;
}

}   // namespace coldgold
