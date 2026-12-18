/**
 * @file GameGhosts.cpp
 * @brief The options' page "Geister austauschen": the player's own best runs (downhill, giant slalom, the sleds, ski
 *        jumping) to export as a small file for a friend, and the ghosts found in the import folder to race against
 *        ("Geist: <Name>"), with both folders' paths shown so the files can be found. The files' rules are GhostShare.cpp.
 * @author Rene Weller
 */
#include "GameShared.h"

#include "Lang.h"

#include <algorithm>
#include <cstdio>

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
const Color Panel = { 10, 18, 34, 215 };      ///< panels

/** @return a time as "1:23.41" (or "58.20") */
std::string clock( float t )
{
    const int total = static_cast<int>( t * 100.0f + 0.5f );
    char      buf[32];
    if ( total >= 6000 )
        std::snprintf( buf, sizeof buf, "%d:%02d.%02d", total / 6000, total / 100 % 60, total % 100 );
    else
        std::snprintf( buf, sizeof buf, "%d.%02d", total / 100, total % 100 );
    return buf;
}

}   // namespace

void Game::openGhostPage()
{
    m_ghostPage = true;
    m_ghostItem = 0;
    m_ghostNote.clear();
    m_ghostOwn = ghostOwn();
    m_ghostIn = ghostImports( &m_ghostRefused );
}

void Game::updateGhostPage( const InputS &in )
{
    const int own = static_cast<int>( m_ghostOwn.size() ), got = static_cast<int>( m_ghostIn.size() );
    const int count = own + got;
    if ( in.m_back )
    {
        m_ghostPage = false;
        m_ghostOwn.clear();
        m_ghostIn.clear();
        return;
    }
    if ( count == 0 )
    {
        if ( in.m_accept ) openGhostPage();   // read the folders again (a file just dropped in)
        return;
    }
    m_ghostItem = std::clamp( m_ghostItem, 0, count - 1 );
    if ( in.m_up ) m_ghostItem = ( m_ghostItem + count - 1 ) % count;
    if ( in.m_down ) m_ghostItem = ( m_ghostItem + 1 ) % count;
    // Left and right: over to the other list.
    if ( ( in.m_left || in.m_right ) && own > 0 && got > 0 ) m_ghostItem = m_ghostItem < own ? own + std::min( m_ghostItem, got - 1 ) : std::min( m_ghostItem - own, own - 1 );
    if ( !in.m_accept ) return;
    if ( m_ghostItem < own )
    {
        // Export: the file carries the athlete's name of the first career (else "Spieler").
        careerReadSlots();
        std::string name = L( "Spieler", "Player" );
        for ( const CareerS &c : m_careerSlots )
            if ( c.m_used && !c.m_name.empty() )
            {
                name = c.m_name;
                break;
            }
        const OwnGhostS &g = m_ghostOwn[static_cast<size_t>( m_ghostItem )];
        std::string      file;
        m_ghostNote = ghostExport( g.m_kind, g.m_place, name, &file ) ? std::string( L( "Geschrieben: ", "Written: " ) ) + file
                                                                     : std::string( L( "Konnte nicht geschrieben werden", "Could not be written" ) );
        m_audio.beep( true );
        return;
    }
    // An imported ghost: chosen to race against at its place (another of the same place is unchosen), or not.
    const SharedGhostS &g = m_ghostIn[static_cast<size_t>( m_ghostItem - own )];
    const bool          on = !ghostIsChosen( g.m_file );
    ghostChoose( g, on );
    if ( on ) m_settings.m_ghost = true;   // a ghost chosen to race against is to be seen
    m_ghostNote = on ? std::string( L( "Geist: ", "Ghost: " ) ) + g.m_name + L( " f\xC3\xA4hrt jetzt mit (", " now races along (" ) + ghostKindName( g.m_kind ) + ", " + g.m_place + ")"
                     : std::string( L( "Geist abgew\xC3\xA4hlt", "Ghost no longer chosen" ) );
    m_audio.beep( on );
}

void Game::drawGhostPage()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float pw = 600 * s, gap = 20 * s, top = 214 * s, ph = h - top - 150 * s;
    const float lx = w * 0.5f - pw - gap * 0.5f, rx = w * 0.5f + gap * 0.5f;
    const std::string act = actionKey(), back = backKey();
    auto fitted = [&]( const std::string &text, float x, float y, float size, float width, Color col, AlignE align = AlignE::LEFT )
    {
        const float k = m_ui.width( text, size );
        const float use = k > width ? size * width / k : size;
        m_ui.text( text, x, y + ( size - use ) * 0.5f, use, col, align );
    };
    m_ui.panel( { lx, top, pw, ph }, Panel );
    m_ui.panel( { rx, top, pw, ph }, Panel );
    const int   own = static_cast<int>( m_ghostOwn.size() ), got = static_cast<int>( m_ghostIn.size() );
    const float line = 30 * s, size = 20 * s;
    const int   rows = std::max( 3, static_cast<int>( ( ph - 90 * s ) / line ) );
    // A list of rows, scrolled so that the cursor stays in sight.
    auto list = [&]( float x, int first, int n, auto &&rowText, auto &&rowMark )
    {
        const int at = m_ghostItem - first;
        const int from = at >= 0 && at < n ? std::clamp( at - rows / 2, 0, std::max( 0, n - rows ) ) : 0;
        for ( int i = from; i < n && i < from + rows; ++i )
        {
            const float y = top + 64 * s + static_cast<float>( i - from ) * line;
            const bool  on = m_ghostItem == first + i;
            if ( on ) DrawRectangleRounded( { x + 10 * s, y - 3 * s, pw - 20 * s, line - 2 * s }, 0.25f, 4, { 255, 196, 40, 60 } );
            rowMark( x, y, i );
            fitted( rowText( i ), x + 48 * s, y, size, pw - 70 * s, on ? Ink : Dim );
        }
        if ( n > rows ) fitted( std::to_string( from + 1 ) + "\xE2\x80\x93" + std::to_string( std::min( n, from + rows ) ) + L( " von ", " of " ) + std::to_string( n ), x + pw - 20 * s, top + 16 * s, 16 * s,
                                160 * s, Dim, AlignE::RIGHT );
    };
    // The own best runs.
    m_ui.text( L( "Eigene Bestl\xC3\xA4ufe \xE2\x80\x93 exportieren", "Your best runs \xE2\x80\x93 export" ), lx + 20 * s, top + 16 * s, 24 * s, Accent );
    if ( own == 0 )
        fitted( L( "Noch keine: ein Bestlauf in Abfahrt, Riesenslalom, Bob, Skeleton, Rodeln oder ein Schanzenrekord legt einen an.",
                   "None yet: a best run in downhill, giant slalom, bob, skeleton, luge or a hill record makes one." ),
                lx + 20 * s, top + 64 * s, 18 * s, pw - 40 * s, Dim );
    list( lx, 0, own, [&]( int i ) { const OwnGhostS &g = m_ghostOwn[static_cast<size_t>( i )]; return ghostKindName( g.m_kind ) + "  \xC2\xB7  " + g.m_place + "  \xC2\xB7  " + clock( g.m_time ); },
          [&]( float x, float y, int ) { DrawCircleV( { x + 30 * s, y + 11 * s }, 4 * s, Dim ); } );
    // The imported ghosts.
    m_ui.text( L( "Importiert \xE2\x80\x93 mitfahren lassen", "Imported \xE2\x80\x93 race against" ), rx + 20 * s, top + 16 * s, 24 * s, Accent );
    if ( got == 0 )
        fitted( L( "Keine: .cgghost-Dateien in den Import-Ordner legen (unten), dann hier w\xC3\xA4hlen.", "None: put .cgghost files into the import folder (below), then choose them here." ),
                rx + 20 * s, top + 64 * s, 18 * s, pw - 40 * s, Dim );
    list( rx, own, got,
          [&]( int i )
          {
              const SharedGhostS &g = m_ghostIn[static_cast<size_t>( i )];
              return std::string( L( "Geist: ", "Ghost: " ) ) + g.m_name + "  \xC2\xB7  " + ghostKindName( g.m_kind ) + "  \xC2\xB7  " + g.m_place + "  \xC2\xB7  " + clock( g.m_time );
          },
          [&]( float x, float y, int i )
          {
              // A box, ticked when the ghost is chosen for its place.
              const Rectangle box = { x + 22 * s, y + 3 * s, 16 * s, 16 * s };
              DrawRectangleLinesEx( box, 2 * s, Dim );
              if ( ghostIsChosen( m_ghostIn[static_cast<size_t>( i )].m_file ) ) DrawRectangle( static_cast<int>( box.x + 4 * s ), static_cast<int>( box.y + 4 * s ), static_cast<int>( 8 * s ), static_cast<int>( 8 * s ), Accent );
          } );
    if ( m_ghostRefused > 0 )
        fitted( std::to_string( m_ghostRefused ) + L( " Datei(en) abgelehnt: besch\xC3\xA4" "digt, andere Version, unbekannter Ort oder zu gro\xC3\x9F", " file(s) refused: damaged, another version, unknown place or too big" ),
                rx + 20 * s, top + ph - 34 * s, 16 * s, pw - 40 * s, badColor() );
    // Where the files are, what the last press did, the keys.
    const float fy = top + ph + 12 * s;
    fitted( std::string( L( "Export-Ordner:  ", "Export folder:  " ) ) + ghostExportDir(), w * 0.5f, fy, 17 * s, 2 * pw + gap, Dim, AlignE::CENTER );
    fitted( std::string( L( "Import-Ordner:  ", "Import folder:  " ) ) + ghostImportDir(), w * 0.5f, fy + 24 * s, 17 * s, 2 * pw + gap, Dim, AlignE::CENTER );
    if ( !m_ghostNote.empty() ) fitted( m_ghostNote, w * 0.5f, fy + 54 * s, 21 * s, 2 * pw + gap, Accent, AlignE::CENTER );
    m_ui.text( act + L( ": exportieren / mitfahren an-aus    ", ": export / race along on-off    " ) + back + L( ": zur\xC3\xBC" "ck", ": back" ), w * 0.5f, h - 40 * s, 20 * s, Ink,
               AlignE::CENTER );
}

}   // namespace coldgold
