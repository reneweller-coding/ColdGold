/**
 * @file MenuStyle.cpp
 * @brief The menu's and the boards' shared drawing: lines of text, key caps, medals.
 * @author Rene Weller
 */
#include "MenuStyle.h"

#include <algorithm>
#include <cctype>

namespace coldgold
{

Color medalColor( int medal )
{
    switch ( medal )
    {
    case MEDAL_GOLD: return { 255, 200, 56, 255 };
    case MEDAL_SILVER: return { 206, 214, 226, 255 };
    case MEDAL_BRONZE: return { 214, 138, 78, 255 };
    default: return { 74, 86, 106, 255 };
    }
}

void drawMedal( int medal, float x, float y, float radius )
{
    if ( medal <= MEDAL_NONE || medal > MEDAL_BRONZE )
    {
        DrawRing( { x, y }, radius * 0.74f, radius, 0.0f, 360.0f, 28, { 150, 164, 186, 150 } );
        return;
    }
    const Color c = medalColor( medal );
    const Color rim = { static_cast<unsigned char>( c.r + ( 255 - c.r ) / 2 ), static_cast<unsigned char>( c.g + ( 255 - c.g ) / 2 ),
                        static_cast<unsigned char>( c.b + ( 255 - c.b ) / 2 ), 255 };
    DrawCircleV( { x, y }, radius, c );
    DrawRing( { x, y }, radius * 0.78f, radius, 0.0f, 360.0f, 28, rim );
}

std::vector<std::string> wrapText( const Ui &ui, const std::string &text, float size, float width )
{
    std::vector<std::string> lines;
    std::string              line;
    size_t                   at = 0;
    while ( at < text.size() )
    {
        size_t end = text.find( ' ', at );
        if ( end == std::string::npos ) end = text.size();
        const std::string word = text.substr( at, end - at );
        at = end + 1;
        if ( word.empty() ) continue;
        const std::string longer = line.empty() ? word : line + " " + word;
        if ( !line.empty() && ui.width( longer, size ) > width )
        {
            lines.push_back( line );
            line = word;
        }
        else
            line = longer;
    }
    if ( !line.empty() || lines.empty() ) lines.push_back( line );
    return lines;
}

float drawWrapped( const Ui &ui, const std::string &text, float x, float y, float size, float width, Color color, int maxLines )
{
    std::vector<std::string> lines = wrapText( ui, text, size, width );
    // Too many lines: a little smaller, until they fit (or it would be too small to read).
    const float smallest = size * 0.72f;
    while ( maxLines > 0 && static_cast<int>( lines.size() ) > maxLines && size > smallest )
    {
        size *= 0.95f;
        lines = wrapText( ui, text, size, width );
    }
    const float step = size * 1.28f;
    for ( size_t i = 0; i < lines.size(); ++i ) ui.text( lines[i], x, y + static_cast<float>( i ) * step, size, color );
    return static_cast<float>( lines.size() ) * step;
}

float keyCapWidth( const Ui &ui, const std::string &key, float size )
{
    return std::max( ui.width( key, size * 0.86f ) + size * 0.70f, size * 1.25f );
}

float drawKeyCap( const Ui &ui, const std::string &key, float x, float y, float size )
{
    // A light key with a darker lower edge, the name in its middle.
    const float w = keyCapWidth( ui, key, size ), h = size * 1.20f, top = y - size * 0.10f;
    DrawRectangleRounded( { x, top + size * 0.09f, w, h }, 0.32f, 6, { 132, 146, 170, 255 } );
    DrawRectangleRounded( { x, top, w, h }, 0.32f, 6, { 240, 244, 250, 255 } );
    ui.text( key, x + w * 0.5f, y + size * 0.05f, size * 0.86f, MenuNight, AlignE::CENTER, false );
    return w;
}

namespace
{

/** @return a letter or a digit, or a byte of a longer UTF-8 character: a key's name does not end or begin inside a word */
bool wordByte( unsigned char c )
{
    return std::isalnum( c ) || c >= 0x80;
}

/** @brief A piece of a sentence: a word or a button. */
struct PieceS
{
    std::string m_text;            ///< the word or the button's name
    bool        m_key = false;     ///< a button
    bool        m_space = false;   ///< a space before it
};

/** @return the sentence in pieces, the buttons' names whole */
std::vector<PieceS> piecesOf( const std::string &text, const std::vector<std::string> &keys )
{
    std::vector<PieceS> out;
    std::string         word;
    bool                space = false;
    auto                flush = [&]()
    {
        if ( word.empty() ) return;
        out.push_back( { word, false, space } );
        word.clear();
        space = false;
    };
    size_t i = 0;
    while ( i < text.size() )
    {
        const bool begins = i == 0 || !wordByte( static_cast<unsigned char>( text[i - 1] ) );
        const std::string *found = nullptr;
        for ( const std::string &k : keys )
        {
            if ( k.empty() || !begins || text.compare( i, k.size(), k ) != 0 ) continue;
            const size_t after = i + k.size();
            if ( after < text.size() && wordByte( static_cast<unsigned char>( text[after] ) ) ) continue;
            if ( !found || k.size() > found->size() ) found = &k;
        }
        if ( found )
        {
            flush();
            out.push_back( { *found, true, space } );
            space = false;
            i += found->size();
            // "Key: what": the cap stands for the colon as well (the French one with a space before it).
            const size_t colon = i < text.size() && text[i] == ' ' ? i + 1 : i;
            if ( colon + 1 < text.size() && text[colon] == ':' && text[colon + 1] == ' ' ) i = colon + 1;
            continue;
        }
        if ( text[i] == ' ' )
        {
            flush();
            space = true;
        }
        else
            word += text[i];
        ++i;
    }
    flush();
    return out;
}

}   // namespace

float drawKeyed( const Ui &ui, const std::string &text, const std::vector<std::string> &keys, float x, float y, float size, float width,
                 Color color )
{
    const std::vector<PieceS> pieces = piecesOf( text, keys );
    const float               blank = ui.width( "a b", size ) - ui.width( "ab", size ), step = size * 1.42f;
    float                     px = 0.0f, py = 0.0f;
    for ( const PieceS &p : pieces )
    {
        const float w = p.m_key ? keyCapWidth( ui, p.m_text, size ) : ui.width( p.m_text, size );
        const float before = p.m_space && px > 0.0f ? blank * ( p.m_key ? 1.4f : 1.0f ) : px > 0.0f && p.m_key ? blank * 0.4f : 0.0f;
        if ( px > 0.0f && p.m_space && px + before + w > width )
        {
            px = 0.0f;
            py += step;
        }
        else
            px += before;
        if ( p.m_key )
            px += drawKeyCap( ui, p.m_text, x + px, y + py, size ) + blank * 0.4f;
        else
        {
            ui.text( p.m_text, x + px, y + py, size, color );
            px += w;
        }
    }
    return py + step;
}

std::vector<std::string> splitHints( const std::string &text )
{
    // The dot (C2 B7) with two spaces or more on a side; a dot between single spaces belongs to its part.
    std::vector<std::string> parts;
    size_t                   from = 0;
    auto                     add = [&]( std::string part )
    {
        while ( !part.empty() && part.front() == ' ' ) part.erase( part.begin() );
        while ( !part.empty() && part.back() == ' ' ) part.pop_back();
        if ( !part.empty() ) parts.push_back( part );
    };
    for ( size_t at = text.find( "\xC2\xB7" ); at != std::string::npos; at = text.find( "\xC2\xB7", at + 2 ) )
    {
        const bool wide = ( at >= 2 && text[at - 1] == ' ' && text[at - 2] == ' ' ) ||
                          ( at + 3 < text.size() && text[at + 2] == ' ' && text[at + 3] == ' ' );
        if ( !wide ) continue;
        add( text.substr( from, at - from ) );
        from = at + 2;
    }
    add( text.substr( from ) );
    return parts;
}

}   // namespace coldgold
