/**
 * @file LangCheck.cpp
 * @brief The check of the translated languages (--sim --check --suite core): every table is built in and reads, no
 *        English text is written twice, a translation keeps its placeholders ({action}, %d) and the spaces at its ends
 *        (the code joins texts from pieces), and the share of translated texts per language, which must be whole for
 *        the menus and the tutorials (counted against lang/strings.tsv, the list tools/lang_extract.py writes).
 * @author Rene Weller
 */
#include "Lang.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace coldgold
{

namespace
{

/**
 * @param[in] s  a text
 * @return its placeholders: the {names} sorted (their order may change with the language), then the printf ones in
 *         their order (that order is the arguments')
 */
std::vector<std::string> placeholders( const std::string &s )
{
    std::vector<std::string> named, printed;
    for ( size_t i = 0; i < s.size(); ++i )
    {
        if ( s[i] == '#' )
            printed.push_back( "#" );   // a number of a pattern (Lang.cpp)
        else if ( s[i] == '{' )
        {
            const size_t end = s.find( '}', i );
            if ( end != std::string::npos && end - i < 24 )
            {
                named.push_back( s.substr( i, end - i + 1 ) );
                i = end;
            }
        }
        else if ( s[i] == '%' && i + 1 < s.size() )
        {
            // A conversion: flags, width and precision, a length, its letter ("100 %:" is no placeholder).
            size_t j = i + 1;
            while ( j < s.size() && std::string( "-+#0123456789.*hlzL" ).find( s[j] ) != std::string::npos ) ++j;
            if ( j < s.size() && std::string( "diouxXeEfgGcsp%" ).find( s[j] ) != std::string::npos )
            {
                printed.push_back( s.substr( i, j - i + 1 ) );
                i = j;
            }
        }
    }
    std::sort( named.begin(), named.end() );
    named.insert( named.end(), printed.begin(), printed.end() );
    return named;
}

/**
 * @param[in] s  a text
 * @return its leading and trailing blanks, as "lead|trail"
 */
std::string ends( const std::string &s )
{
    const size_t first = s.find_first_not_of( " \n" );
    if ( first == std::string::npos ) return s;
    const size_t last = s.find_last_not_of( " \n" );
    return s.substr( 0, first ) + "|" + s.substr( last + 1 );
}

/**
 * @param[in] s  a field of a .tsv file
 * @return its text (\n, \t, \\ written so)
 */
std::string unescaped( const std::string &s )
{
    std::string out;
    for ( size_t i = 0; i < s.size(); ++i )
    {
        if ( s[i] == '\\' && i + 1 < s.size() )
        {
            const char c = s[++i];
            out += c == 'n' ? '\n' : c == 't' ? '\t' : c;
        }
        else
            out += s[i];
    }
    return out;
}

}   // namespace

void checkLanguages( VerdictS &v )
{
    // The list of the code's texts with their group (menu, tutorial, sport, table), when the source tree is there.
    std::vector<std::pair<std::string, std::string>> strings;
#ifdef COLDGOLD_ROOT
    std::ifstream in( std::string( COLDGOLD_ROOT ) + "/lang/strings.tsv", std::ios::binary );
    for ( std::string line; std::getline( in, line ); )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        if ( line.find( '\t' ) == std::string::npos ) continue;   // a comment
        std::vector<std::string> f;
        std::stringstream        ss( line );
        for ( std::string part; std::getline( ss, part, '\t' ); ) f.push_back( part );
        if ( f.size() >= 3 ) strings.emplace_back( unescaped( f[0] ), f[2] );
    }
#endif
    for ( LangE lang : { LangE::FR, LangE::IT, LangE::NO } )
    {
        const LangFileS file = readLanguageFile( lang );
        const char     *code = languageCode( lang );
        const std::string what = std::string( "languages: " ) + code;
        v.fail( !file.m_found || file.m_lines.empty(), what + ".tsv is not built in or empty", 0.0f );
        v.fail( !file.m_duplicates.empty(),
                what + ".tsv has an English text twice (first: " +
                    ( file.m_duplicates.empty() ? std::string() : file.m_duplicates[0] ) + ")",
                static_cast<float>( file.m_duplicates.size() ) );
        int                                          bad = 0, emptyOnes = 0;
        std::unordered_map<std::string, std::string> table;
        for ( const auto &[en, shown] : file.m_lines )
        {
            table[en] = shown;
            if ( shown.empty() )
            {
                ++emptyOnes;
                continue;
            }
            if ( shown == "=" ) continue;
            if ( placeholders( en ) != placeholders( shown ) || ends( en ) != ends( shown ) )
            {
                if ( bad < 5 )
                    std::printf( "  %s: placeholders or end spaces differ: \"%s\" -> \"%s\"\n", code, en.c_str(),
                                 shown.c_str() );
                ++bad;
            }
        }
        v.fail( bad > 0, what + ": a translation changes its placeholders or end spaces", static_cast<float>( bad ) );
        v.fail( emptyOnes > 0, what + ": an empty translation", static_cast<float>( emptyOnes ) );
        // The share per group.
        std::map<std::string, std::pair<int, int>> share;   // group -> translated, all
        int                                         firstMissing = 0;
        for ( const auto &[en, group] : strings )
        {
            const bool has = table.count( en ) > 0;
            share[group].second += 1;
            share[group].first += has ? 1 : 0;
            if ( !has && ( group == "menu" || group == "tutorial" ) && firstMissing++ < 3 )
                std::printf( "  %s lacks (%s): \"%s\"\n", code, group.c_str(), en.c_str() );
        }
        std::string line = std::string( "  " ) + code + ": " + std::to_string( file.m_lines.size() ) + " lines";
        int         all = 0, done = 0;
        for ( const auto &[group, n] : share )
        {
            line += ", " + group + " " + std::to_string( n.first ) + "/" + std::to_string( n.second );
            all += n.second;
            done += n.first;
        }
        // (Without the source tree, as on the Deck, there is no list of the code's texts to count against.)
        if ( all > 0 )
            std::printf( "%s; %.1f %% translated\n", line.c_str(), 100.0 * done / all );
        else
            std::printf( "%s (the share is counted only beside the source tree)\n", line.c_str() );
        for ( const char *group : { "menu", "tutorial" } )
        {
            const auto it = share.find( group );
            if ( it != share.end() )
                v.fail( it->second.first < it->second.second, what + ": the " + group + " texts are not all translated",
                        static_cast<float>( it->second.second - it->second.first ) );
        }
    }
    // The tables answer: a text found is translated, one missing stays English, German and English are untouched.
    const LangE before = chosenLanguage();
    setLanguage( LangE::FR );
    const char *missing = "a text no table has, surely";
    const bool  answers = L( "Zur\xC3\xBC" "ck", "Back" ) != std::string( "Back" ) && L( "x", missing ) == missing &&
                         language() == LangE::EN && decimalComma();
    // A text built with numbers finds its pattern ("# km · # gates · two runs") and gets its numbers back.
    const std::string built = L( "x", "1.35 km \xC2\xB7 47 gates \xC2\xB7 two runs" );
    const bool        pattern = built.find( "1,35 km" ) == 0 && built.find( "47" ) != std::string::npos &&
                         built.find( "gates" ) == std::string::npos;
    // A text joined with " · " from parts the table knows is translated part by part.
    const std::string parts = L( "x", "1.40 km \xC2\xB7 gentle rolls \xC2\xB7 sunrise" );
    const bool        joined = parts.find( "1,40 km \xC2\xB7 " ) == 0 && parts.find( "rolls" ) == std::string::npos;
    setLanguage( LangE::EN );
    const bool english = L( "Zur\xC3\xBC" "ck", "Back" ) == std::string( "Back" ) && !decimalComma();
    setLanguage( before );
    v.fail( !answers || !english, "languages: L() does not answer from the table, or not English where it lacks one",
            0.0f );
    v.fail( !pattern, "languages: a text with numbers is not found by its pattern: " + built, 0.0f );
    v.fail( !joined, "languages: a text of parts is not translated part by part: " + parts, 0.0f );
}

}   // namespace coldgold
