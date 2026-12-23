/**
 * @file ResultBoard.cpp
 * @brief The result tables of every sport and series in one look, and the line of keys below them.
 * @author Rene Weller
 */
#include "ResultBoard.h"

#include "MenuStyle.h"

#include <algorithm>

namespace coldgold
{

namespace
{

/** @return a tone's colour */
Color toneColor( BoardToneE tone, float alpha )
{
    Color c = MenuInk;
    switch ( tone )
    {
    case BoardToneE::INK: break;
    case BoardToneE::DIM: c = { 190, 200, 215, 255 }; break;
    case BoardToneE::FAINT: c = { 122, 132, 150, 255 }; break;
    case BoardToneE::GOOD: c = goodColor(); break;
    case BoardToneE::BAD: c = badColor(); break;
    case BoardToneE::ACCENT: c = MenuAccent; break;
    }
    return Fade( c, alpha * static_cast<float>( c.a ) / 255.0f );
}

}   // namespace

std::vector<int> boardPlaces( int count, int most, const std::function<bool( int )> &human )
{
    std::vector<int> rows;
    for ( int k = 0; k < count && k < most; ++k ) rows.push_back( k );
    // From the end up, the rows of others give way to the players further down.
    int replace = static_cast<int>( rows.size() ) - 1;
    for ( int k = count - 1; k >= most; --k )
    {
        if ( !human( k ) ) continue;
        while ( replace >= 0 && human( rows[static_cast<size_t>( replace )] ) ) --replace;
        if ( replace >= 0 ) rows[static_cast<size_t>( replace-- )] = k;
    }
    std::sort( rows.begin(), rows.end() );
    return rows;
}

float drawResultTable( const Ui &ui, Rectangle area, const BoardS &b )
{
    const float s = Ui::scale(), a = b.m_alpha;
    ui.panel( area, Fade( { 10, 18, 34, 255 }, 0.88f * a ) );
    const float inner = area.width - 44 * s, titleSize = 29 * s;
    ui.text( b.m_title, area.x + 22 * s, area.y + 12 * s, std::min( titleSize, titleSize * inner / std::max( ui.width( b.m_title, titleSize ), 1.0f ) ),
             Fade( b.m_medals ? MenuAccent : MenuInk, a ) );
    float top = area.y + 56 * s;
    if ( !b.m_note.empty() )
    {
        ui.text( b.m_note, area.x + 22 * s, area.y + 45 * s, std::min( 18 * s, 18 * s * inner / std::max( ui.width( b.m_note, 18 * s ), 1.0f ) ), toneColor( BoardToneE::DIM, a ) );
        top += 18 * s;
    }
    if ( !b.m_heads.empty() )
    {
        for ( const BoardCellS &c : b.m_heads )
            ui.text( c.m_text, area.x + area.width * c.m_at, top - 6 * s, 16 * s, toneColor( c.m_tone, a ), c.m_right ? AlignE::RIGHT : AlignE::LEFT );
        top += 16 * s;
    }
    if ( b.m_rows.empty() ) return top;
    const float step = std::min( 35 * s, ( area.y + area.height - 10 * s - top ) / static_cast<float>( b.m_rows.size() ) ), size = std::min( 21 * s, step * 0.68f );
    const float right = area.x + area.width - 22 * s;
    for ( size_t i = 0; i < b.m_rows.size(); ++i )
    {
        const BoardRowS &r = b.m_rows[i];
        const float      y = top + static_cast<float>( i ) * step, ty = y + ( step - 2 * s - size ) * 0.5f, small = size * 0.88f, sy = ty + size * 0.07f;
        const Rectangle  bar = { area.x + 10 * s, y, area.width - 20 * s, step - 2 * s };
        if ( r.m_human )
            DrawRectangleRounded( bar, 0.25f, 5, Fade( MenuAccent, 0.20f * a ) );
        else if ( i % 2 == 0 )
            DrawRectangleRounded( bar, 0.25f, 5, Fade( WHITE, 0.035f * a ) );
        const Color ink = r.m_human ? Fade( MenuAccent, a ) : Fade( MenuInk, a );
        if ( b.m_medals && r.m_place >= 1 && r.m_place <= 3 && a > 0.5f )
            drawMedal( r.m_place, area.x + 34 * s, y + ( step - 2 * s ) * 0.5f, size * 0.44f );
        else if ( r.m_place > 0 )
            ui.text( std::to_string( r.m_place ), area.x + 34 * s, ty, size, r.m_human && r.m_placeTone == BoardToneE::DIM ? ink : toneColor( r.m_placeTone, a ), AlignE::CENTER );
        // The name keeps clear of what follows it.
        float follows = r.m_nation.empty() ? 1.0f : b.m_nationAt;
        for ( const BoardCellS &c : r.m_cells )
            if ( !c.m_right && !c.m_text.empty() ) follows = std::min( follows, c.m_at );
        const float nameX = area.x + 58 * s;
        const float room = follows < 1.0f ? area.x + area.width * follows - 10 * s - nameX : right - ui.width( r.m_result, size ) - 14 * s - nameX;
        ui.text( r.m_name, nameX, ty, size * std::min( 1.0f, room / std::max( ui.width( r.m_name, size ), 1.0f ) ), ink );
        if ( !r.m_nation.empty() ) ui.text( r.m_nation, area.x + area.width * b.m_nationAt, sy, small, toneColor( BoardToneE::DIM, a ) );
        for ( const BoardCellS &c : r.m_cells )
            ui.text( c.m_text, area.x + area.width * c.m_at, sy, small, toneColor( c.m_tone, a ), c.m_right ? AlignE::RIGHT : AlignE::LEFT );
        ui.text( r.m_result, right, ty, size, r.m_human && r.m_resultTone == BoardToneE::INK ? ink : toneColor( r.m_resultTone, a ), AlignE::RIGHT );
        if ( r.m_cut ) DrawRectangleRec( { area.x + 16 * s, y + step - 2 * s, area.width - 32 * s, 2 * s }, Fade( MenuAccent, 0.65f * a ) );
    }
    return top + static_cast<float>( b.m_rows.size() ) * step;
}

void drawBoardFoot( const Ui &ui, const std::string &text, float x, float y, float size, float alpha )
{
    // The parts: between two or more spaces (with or without a middle dot between them).
    struct PartS
    {
        std::string m_key, m_what;
    };
    std::vector<PartS> parts;
    size_t             at = 0;
    while ( at < text.size() )
    {
        size_t end = text.find( "  ", at );
        if ( end == std::string::npos ) end = text.size();
        std::string part = text.substr( at, end - at );
        at = end;
        while ( at < text.size() && text[at] == ' ' ) ++at;
        if ( part.empty() || part == "\xC2\xB7" ) continue;
        PartS        p;
        const size_t colon = part.find( ':' );
        // ("Espace : continuer": the French colon stands apart. A key's name is short, a sentence is not.)
        if ( colon != std::string::npos && colon > 0 && colon <= 24 && colon + 2 < part.size() )
        {
            p.m_key = part.substr( 0, colon );
            while ( !p.m_key.empty() && p.m_key.back() == ' ' ) p.m_key.pop_back();
            p.m_what = part.substr( part[colon + 1] == ' ' ? colon + 2 : colon + 1 );
        }
        else
            p.m_what = part;
        parts.push_back( p );
    }
    const float gap = size * 1.4f, near = size * 0.42f;
    float       total = 0.0f;
    for ( const PartS &p : parts ) total += ( total > 0.0f ? gap : 0.0f ) + ( p.m_key.empty() ? 0.0f : keyCapWidth( ui, p.m_key, size ) + near ) + ui.width( p.m_what, size );
    // A soft strip behind it: the snow below a panel is as light as the letters.
    if ( total > 0.0f ) DrawRectangleRounded( { x - total * 0.5f - size * 0.8f, y - size * 0.34f, total + size * 1.6f, size * 1.72f }, 0.5f, 8, Fade( { 10, 18, 34, 255 }, 0.62f * alpha ) );
    float px = x - total * 0.5f;
    for ( const PartS &p : parts )
    {
        if ( !p.m_key.empty() )
        {
            if ( alpha > 0.5f ) drawKeyCap( ui, p.m_key, px, y, size );
            px += keyCapWidth( ui, p.m_key, size ) + near;
        }
        ui.text( p.m_what, px, y, size, Fade( MenuInk, alpha ) );
        px += ui.width( p.m_what, size ) + gap;
    }
}

}   // namespace coldgold
