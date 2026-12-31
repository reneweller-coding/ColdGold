/**
 * @file GameMenu.cpp
 * @brief The title's pages: the main menu, the sports' tiles, one page for every sport, the day's challenges, the
 *        athlete and the options' groups; what their entries say, and the medals of the places.
 * @author Rene Weller
 */
#include "GameShared.h"

#include "Achievements.h"
#include "Biathlon.h"
#include "Bob.h"
#include "Curling.h"
#include "Downhill.h"
#include "FramePace.h"
#include "JumpVenue.h"
#include "Lang.h"
#include "MenuStyle.h"
#include "MultiPlayer.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @return today's attempts at a sport's challenge */
int dailyTries( const SettingsS &s, int sport )
{
    const int date = todayDate();
    return static_cast<int>( s.stat( sport == D_JUMP ? dailyKey( date, "tries" ) : dailySportKey( date, sport, "tries" ) ) );
}

/** @return how far the day has come in a sport: "1/3", or the result when the three attempts are made */
std::string dailyState( const SettingsS &s, int sport )
{
    const int date = todayDate(), tries = dailyTries( s, sport );
    if ( sport == D_JUMP )
        return tries >= DailyTries ? number( s.stat( dailyKey( date, "points" ) ), 1 ) + L( " P.", " pts" ) : std::to_string( tries ) + "/" + std::to_string( DailyTries );
    const int best = static_cast<int>( s.stat( dailySportKey( date, sport, "place" ) ) ), field = static_cast<int>( s.stat( dailySportKey( date, sport, "field" ) ) );
    if ( tries >= DailyTries && best > 0 ) return std::string( L( "Platz ", "place " ) ) + std::to_string( best ) + L( " von ", " of " ) + std::to_string( field );
    return std::to_string( std::min( tries, DailyTries ) ) + "/" + std::to_string( DailyTries );
}

/** @return what a discipline calls its places */
const char *placeKind( int discipline )
{
    if ( const SportInfoS *info = sportInfo( discipline ) ) return L( info->m_placeDe, info->m_placeEn );
    return discipline == D_JUMP                                   ? L( "Schanze", "Hill" )
           : discipline == D_DOWNHILL || discipline == D_GIANT    ? L( "Piste", "Course" )
           : discipline == D_CURLING                              ? L( "Halle", "Venue" )
           : discipline == D_BIATHLON                             ? L( "Stadion", "Stadium" )
                                                                  : L( "Bahn", "Track" );
}

/** @return how many of a sport's places stand at one venue (its distances; 1 when every place is its own venue) */
int placesPerVenue( const SportInfoS *info )
{
    return info && info->m_placeSub > 1 && info->m_placeVenue && info->m_placeSubName ? info->m_placeSub : 1;
}

/** @return the file name of a sport's or series' picture (assets/textures/menu) */
std::string artOf( int sport )
{
    switch ( sport )
    {
    case D_JUMP: return "jump";
    case D_NORDIC: return "nordic";
    case D_DOWNHILL: return "downhill";
    case D_GIANT: return "giant";
    case D_BOB: return "bob";
    case D_SKELETON: return "skeleton";
    case D_LUGE: return "luge";
    case D_CURLING: return "curling";
    case D_BIATHLON: return "biathlon";
    case D_SLALOM: return "slalom";
    case D_PARALLEL: return "parallel";
    case D_SKICROSS: return "skicross";
    case D_SPEEDSKATE: return "speedskate";
    case D_SHORTTRACK: return "shorttrack";
    case D_AERIALS: return "aerials";
    case D_MOGULS: return "moguls";
    case D_SKIMO: return "skimo";
    case D_EISSTOCK: return "eisstock";
    case D_XC_SPRINT: return "xcsprint";
    case D_BIGAIR: return "bigair";
    case D_HALFPIPE: return "halfpipe";
    case D_SNOWBOARDCROSS: return "sbx";
    case D_SLOPESTYLE: return "slopestyle";
    case D_FIGURESKATING: return "figureskating";
    case D_GAMES: return "games";
    case D_SEASON: return "season";
    case D_CAREER: return "career";
    case D_PARTY: return "party";
    default: return "";
    }
}

/** @return the group's name a sport belongs to ("" a series) */
const char *groupOf( int sport )
{
    for ( const SportGroupS &g : SportGroups )
        for ( int s : g.m_sports )
            if ( s == sport ) return L( g.m_name, g.m_nameEn );
    return "";
}

/** @return the space above an entry that begins a new group of the page (design pixels) */
float gapBefore( int page, int item )
{
    if ( item == ITEM_BACK || item == ITEM_SLEDSTEER || item == ITEM_VIEW || item == ITEM_KEY_RESET || item == ITEM_PAD_RESET ) return 10.0f;
    if ( page == PAGE_SPORT && item == ITEM_TRAINING ) return 10.0f;
    if ( page == PAGE_HOME && ( item == ITEM_HOME_SPORTS || item == ITEM_HOME_CAREER || item == ITEM_HOME_DAILY ) ) return 9.0f;
    if ( page == PAGE_ATHLETE && item == ITEM_ACHIEVEMENTS ) return 10.0f;
    return 0.0f;
}

/** @brief The key of a place's medal in the counters. */
std::string medalKey( int sport, int place, int difficulty )
{
    return "medal:" + std::to_string( sport ) + ":" + std::to_string( place ) + ":" + std::to_string( difficulty );
}

}   // namespace

int sportCount()
{
    static const int count = []
    {
        int n = 0;
        for ( const SportGroupS &g : SportGroups )
            for ( int s : g.m_sports ) n += s >= 0 && s != D_NORDIC ? 1 : 0;
        return n;
    }();
    return count;
}

// ---------------------------------------------------------------------------------------------------------------------
// The way through the pages

void Game::openPage( int page, int item )
{
    m_menuPage = page;
    m_menuItem = item;
    if ( page != PAGE_SPORTS ) return;
    // The tiles: the cursor on the sport chosen last, the medals counted once.
    const int now = pageSport();
    for ( int c = 0; c < SportColumns; ++c )
        for ( int r = 0; r < SportRows; ++r )
        {
            const int sport = SportGroups[c].m_sports[r];
            if ( sport < 0 ) continue;
            m_tileMedals[c][r] = medalsOf( sport, m_settings.m_difficulty, m_tilePlaces[c][r] );
            if ( sport != now ) continue;
            m_gridCol = c;
            m_gridRow = r;
        }
}

int Game::parentPage( int page ) const
{
    switch ( page )
    {
    case PAGE_KEYS:
    case PAGE_PAD: return PAGE_OPT_CONTROLS;
    case PAGE_ACHIEVEMENTS:
    case PAGE_STATS: return PAGE_ATHLETE;
    case PAGE_OPT_PICTURE:
    case PAGE_OPT_SOUND:
    case PAGE_OPT_CONTROLS:
    case PAGE_OPT_HELP:
    case PAGE_CREDITS: return PAGE_OPTIONS;
    case PAGE_SPORT: return m_settings.m_discipline == D_GAMES || m_settings.m_discipline == D_SEASON ? PAGE_HOME : PAGE_SPORTS;
    default: return PAGE_HOME;
    }
}

void Game::menuBack()
{
    const int from = m_menuPage;
    openPage( parentPage( from ) );
    m_menuItem = openerIndex( from );
}

void Game::homeAt( int item )
{
    openPage( PAGE_HOME );
    const std::vector<int> items = titleItems();
    const auto             at = std::find( items.begin(), items.end(), item );
    m_menuItem = at == items.end() ? 0 : static_cast<int>( at - items.begin() );
}

void Game::chooseSport( int sport )
{
    m_settings.m_discipline = sport == D_NORDIC ? static_cast<int>( D_JUMP ) : sport;
    if ( m_settings.m_discipline == D_JUMP ) m_settings.m_places[D_NORDIC] = sport == D_NORDIC ? 1 : 0;
    m_settings.m_players = std::min( m_settings.m_players, maxPlayersOf( m_settings.m_discipline ) );
}

void Game::updateSportGrid( const InputS &in )
{
    auto rowsOf = []( int c )
    {
        int n = 0;
        while ( n < SportRows && SportGroups[c].m_sports[n] >= 0 ) ++n;
        return n;
    };
    const int across = ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ), along = ( in.m_down ? 1 : 0 ) - ( in.m_up ? 1 : 0 );
    m_gridCol = ( std::clamp( m_gridCol, 0, SportColumns - 1 ) + SportColumns + across ) % SportColumns;
    const int rows = rowsOf( m_gridCol );
    m_gridRow = std::min( m_gridRow, rows - 1 );   // a shorter column: its last tile
    if ( along != 0 ) m_gridRow = ( m_gridRow + rows + along ) % rows;
    if ( !in.m_accept ) return;
    chooseSport( SportGroups[m_gridCol].m_sports[m_gridRow] );
    openPage( PAGE_SPORT );
}

const std::vector<int> &Game::dailySports() const
{
    static const std::vector<int> list = []
    {
        std::vector<int> v;
        for ( const SportGroupS &g : SportGroups )
            for ( int s : g.m_sports )
                if ( s == D_JUMP || ( s >= 0 && hasDaily( s ) ) ) v.push_back( s );
        return v;
    }();
    return list;
}

// ---------------------------------------------------------------------------------------------------------------------
// The competition's format and the place

int Game::formatBlock() const
{
    const int d = m_settings.m_discipline;
    return d == D_BOB || d == D_LUGE ? static_cast<int>( bobTracks().size() ) : 0;
}

int Game::formatCount() const
{
    const int d = m_settings.m_discipline;
    if ( d == D_JUMP ) return nordicPage() ? 1 : 4;
    if ( formatBlock() > 0 ) return 2;
    if ( d == D_CURLING ) return 4;
    if ( d == D_EISSTOCK ) return 2;
    return placesPerVenue( sportInfo( d ) );
}

int Game::formatNow() const
{
    const int d = m_settings.m_discipline;
    if ( d == D_JUMP ) return nordicPage() ? 0 : std::clamp( m_jumpFormat, 0, 3 );
    if ( formatBlock() > 0 ) return m_settings.m_track / formatBlock();
    if ( d == D_CURLING ) return std::clamp( m_settings.m_curlEnds / 2 - 1, 0, 3 );
    if ( d == D_EISSTOCK ) return m_settings.m_eisScoring;
    return formatCount() > 1 ? m_settings.place( d ) % formatCount() : 0;
}

void Game::stepFormat( int dir )
{
    const int count = formatCount(), next = ( formatNow() + count + dir ) % count, d = m_settings.m_discipline;
    if ( count < 2 ) return;
    if ( d == D_JUMP )
    {
        m_jumpFormat = next;
        if ( next == 1 || next == 2 ) m_settings.m_teamAll = next == 2;
    }
    else if ( formatBlock() > 0 )
        placeChoice() = m_settings.m_track % formatBlock() + next * formatBlock();
    else if ( d == D_CURLING )
        m_settings.m_curlEnds = 2 * next + 2;
    else if ( d == D_EISSTOCK )
        m_settings.m_eisScoring = next;
    else
        placeChoice() = std::clamp( placeChoice(), 0, placeCount() - 1 ) / count * count + next;
}

std::string Game::formatName() const
{
    const int d = m_settings.m_discipline, now = formatNow();
    if ( d == D_JUMP )
        return nordicPage() ? L( "Sprung und Langlauf", "jump and cross-country" )
               : now == 1   ? L( "Team, einer springt selbst", "team, you jump one" )
               : now == 2   ? L( "Team, alle vier selbst", "team, you jump all four" )
               : now == 3   ? L( "Tournee, 4 Schanzen", "tour, 4 hills" )
                            : L( "Einzel, 2 Durchg\xC3\xA4nge", "individual, 2 rounds" );
    if ( d == D_BOB ) return now == 1 ? L( "Monobob", "monobob" ) : L( "Zweierbob", "two-man" );
    if ( d == D_LUGE ) return now == 1 ? L( "Doppelsitzer", "doubles" ) : L( "Einsitzer", "singles" );
    if ( d == D_CURLING ) return std::to_string( m_settings.m_curlEnds ) + " Ends";
    if ( d == D_EISSTOCK ) return now == 0 ? L( "offizielle Wertung", "official scoring" ) : L( "klassische Wertung", "classic scoring" );
    if ( const SportInfoS *info = sportInfo( d ); placesPerVenue( info ) > 1 ) return info->m_placeSubName( std::clamp( m_settings.place( d ), 0, std::max( 1, info->m_placeCount() ) - 1 ) );
    return L( "Einzel", "individual" );
}

void Game::stepPlace( int dir )
{
    if ( m_settings.m_discipline == D_JUMP )
    {
        const int hills = static_cast<int>( hillSpecs().size() );
        m_settings.m_hill = ( m_settings.m_hill + hills + dir ) % hills;
        loadHill( m_settings.m_hill );
        return;
    }
    int      &pick = placeChoice();
    const int n = placeCount(), block = formatBlock();
    pick = std::clamp( pick, 0, n - 1 );
    if ( block > 0 )
        pick = pick / block * block + ( pick % block + block + dir ) % block;   // the next track, the format stays
    else if ( const int sub = placesPerVenue( sportInfo( m_settings.m_discipline ) ); sub > 1 )
    {
        const int venues = std::max( 1, n / sub );
        pick = ( pick / sub + venues + dir ) % venues * sub + pick % sub;   // the next venue, the distance stays
    }
    else
        pick = ( pick + n + dir ) % n;
}

std::string Game::placeTitle() const
{
    const int d = m_settings.m_discipline;
    if ( d == D_JUMP ) return hillSpecs()[std::clamp( m_settings.m_hill, 0, static_cast<int>( hillSpecs().size() ) - 1 )].m_name;
    const int place = std::clamp( const_cast<Game *>( this )->placeChoice(), 0, placeCount() - 1 );
    if ( formatBlock() > 0 ) return placeName( place % formatBlock() );
    if ( const SportInfoS *info = sportInfo( d ); placesPerVenue( info ) > 1 ) return info->m_placeVenue( place );
    return placeName( place );
}

std::string Game::placeResort( int place ) const
{
    const int         d = m_settings.m_discipline;
    const SportInfoS *info = sportInfo( d );
    return d == D_DOWNHILL || d == D_GIANT                      ? downhillPlaceResort( place )
           : d == D_BOB || d == D_SKELETON || d == D_LUGE       ? bobPlaceResort( place )
           : d == D_JUMP                                        ? hillResortColumn( place )
           : d == D_BIATHLON                                    ? biathlonPlaceResort( place )
           : d == D_CURLING                                     ? curlingPlaceResort( place )
           : info && info->m_placeResort                        ? info->m_placeResort( place )
                                                                : std::string();
}

bool Game::itemOff( int item ) const
{
    if ( m_menuPage != PAGE_SPORT ) return false;
    const int d = m_settings.m_discipline;
    switch ( item )
    {
    case ITEM_FORMAT: return formatCount() < 2;
    case ITEM_TRAINING: return nordicPage() || ( d != D_JUMP && !hasDrill( d ) );
    case ITEM_TUTORIAL: return tutorialOf( d ) == nullptr;
    case ITEM_TUTORIAL_NORDIC: return tutorialOf( D_NORDIC ) == nullptr;
    case ITEM_DAILY: return nordicPage() || ( d != D_JUMP && !hasDaily( d ) );
    case ITEM_PLAYERS: return maxPlayersOf( d ) < 2;
    default: return false;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The medals

int Game::medalAt( int sport, int place, int difficulty ) const
{
    return static_cast<int>( m_settings.stat( medalKey( sport, place, difficulty ) ) );
}

void Game::noteMedal( int sport, int place, int rank, int field )
{
    // The three first places of a competition with a field; the better medal of a place stays.
    if ( rank < 1 || rank > 3 || field < 2 || m_launch.m_demo || ( field < 4 && rank > 1 ) ) return;
    const std::string key = medalKey( sport, place, m_settings.m_difficulty );
    const int         had = static_cast<int>( m_settings.stat( key ) );
    if ( had > 0 && had <= rank ) return;
    m_settings.m_stats[key] = static_cast<float>( rank );
    m_medalToast = rank;
    m_medalTime = 0.0f;
    m_medalText = std::string( disciplineName( sport ) ) + " \xC2\xB7 " + ( sport == D_JUMP ? hillSpecs()[place].m_name : placeTitle() ) + " \xC2\xB7 " + difficultyName( m_settings.m_difficulty );
}

int Game::medalsOf( int sport, int difficulty, int &places )
{
    const int discipline = sport == D_NORDIC ? static_cast<int>( D_JUMP ) : sport;
    places = techPlaces( discipline );
    int got = 0;
    for ( int p = 0; p < places; ++p ) got += medalAt( sport, p, difficulty ) > 0 ? 1 : 0;
    return got;
}

// ---------------------------------------------------------------------------------------------------------------------
// What the entries say

std::string Game::itemLabel( int item, bool &cycles ) const
{
    const int   d = m_settings.m_discipline;
    std::string label;
    cycles = true;
    switch ( item )
    {
    case ITEM_HOME_CONTINUE:
        label = std::string( L( "Weiter", "Continue" ) ) + ":  " + disciplineName( pageSport() ) +
                ( d == D_CAREER || d == D_PARTY || d == D_SEASON || d == D_GAMES ? std::string() : " \xC2\xB7 " + placeTitle() );
        cycles = false;
        break;
    case ITEM_HOME_SPORTS:
        label = std::string( L( "Einzelwettkampf", "Single event" ) ) + ":  " + std::to_string( sportCount() ) + L( " Sportarten", " sports" );
        cycles = false;
        break;
    case ITEM_HOME_CAREER:
        label = disciplineName( D_CAREER );
        cycles = false;
        break;
    case ITEM_HOME_SEASON:
        label = std::string( disciplineName( D_SEASON ) ) + ":  " + std::to_string( SeasonEvents ) + L( " Rennen", " races" );
        cycles = false;
        break;
    case ITEM_HOME_GAMES:
        label = disciplineName( D_GAMES );
        cycles = false;
        break;
    case ITEM_HOME_PARTY:
        label = std::string( disciplineName( D_PARTY ) ) + ":  " + L( "2 bis 4 Spieler", "2 to 4 players" );
        cycles = false;
        break;
    case ITEM_HOME_DAILY:
    {
        // How many of today's challenges have been tried.
        int tried = 0;
        for ( int sport : dailySports() ) tried += dailyTries( m_settings, sport ) > 0 ? 1 : 0;
        label = std::string( L( "Tagesaufgaben", "Daily challenges" ) ) + ":  " + std::to_string( tried ) + " / " + std::to_string( dailySports().size() );
        cycles = false;
        break;
    }
    case ITEM_HOME_ATHLETE:
        label = std::string( L( "Athlet", "Athlete" ) ) + ":  " + L( design( m_settings.m_design ).m_name, design( m_settings.m_design ).m_nameEn );
        cycles = false;
        break;
    case ITEM_START:
        label = L( "Start", "Start" );
        cycles = false;
        break;
    case ITEM_COURSE:
    case ITEM_HILL:
        if ( d == D_GAMES )
            label = std::string( L( "Programm:  ", "Programme:  " ) ) + placeName( std::clamp( m_settings.place( D_GAMES ), 0, 1 ) );
        else
            label = std::string( placeKind( d ) ) + ":  " + ( d == D_JUMP ? hillTitle( hillSpecs()[std::clamp( m_settings.m_hill, 0, static_cast<int>( hillSpecs().size() ) - 1 )] ) : placeTitle() );
        break;
    case ITEM_FORMAT:
        label = std::string( L( "Wettbewerb", "Event" ) ) + ":  " + formatName();
        cycles = formatCount() > 1;
        break;
    case ITEM_TRAINING:
        // Ski jumping: free jumps or a drill (left and right); the others their drill.
        if ( d == D_JUMP && !nordicPage() )
            label = std::string( L( "Training", "Training" ) ) + ":  " +
                    ( m_drillPick == 1   ? std::string( L( "Absprung ", "take-off " ) ) + "\xC3\x97" " 10"
                      : m_drillPick == 2 ? std::string( L( "Landung ", "landing " ) ) + "\xC3\x97" " 10"
                                         : std::string( L( "freie Spr\xC3\xBCnge", "free jumps" ) ) );
        else
        {
            const std::string what = hasDrill( pageSport() ) ? drillWord( d ) : "";
            label = std::string( L( "Training", "Training" ) ) + ":  " + ( what.empty() ? std::string( "\xE2\x80\x93" ) : what + "\xC3\x97" " 10" );
            cycles = false;
        }
        break;
    case ITEM_TUTORIAL:
    case ITEM_TUTORIAL_NORDIC:
        label = L( "Erste Schritte", "First steps" );
        if ( itemOff( item ) ) label += ":  \xE2\x80\x93";
        cycles = false;
        break;
    case ITEM_GENDER: label = std::string( L( "Athlet:  ", "Athlete:  " ) ) + ( m_settings.m_female ? L( "Frau", "woman" ) : L( "Mann", "man" ) ); break;
    case ITEM_DESIGN:
        label = std::string( L( "Ausr\xC3\xBCstung:  ", "Look:  " ) ) + L( design( m_settings.m_design ).m_name, design( m_settings.m_design ).m_nameEn );
        break;
    case ITEM_GROUP_PICTURE:
        label = L( "Bild", "Picture" );
        cycles = false;
        break;
    case ITEM_GROUP_SOUND:
        label = L( "Ton", "Sound" );
        cycles = false;
        break;
    case ITEM_GROUP_CONTROLS:
        label = L( "Steuerung", "Controls" );
        cycles = false;
        break;
    case ITEM_GROUP_HELP:
        label = L( "Spielhilfen", "Game aids" );
        cycles = false;
        break;
    case ITEM_CREDITS:
        label = L( "Mitwirkende", "Credits" );
        cycles = false;
        break;
    case ITEM_DAILY:
        label = std::string( L( "Tagesaufgabe:  ", "Daily challenge:  " ) ) + ( itemOff( item ) ? std::string( "\xE2\x80\x93" ) : dailyState( m_settings, d ) );
        cycles = false;
        break;
    case ITEM_DIFFICULTY:
        label = std::string( L( "Schwierigkeit:  ", "Difficulty:  " ) ) + difficultyName( m_settings.m_difficulty );
        break;
    case ITEM_VIEW:
        label = std::string( L( "Ansicht im Flug:  ", "View in the air:  " ) ) +
                ( m_settings.m_view == 0   ? L( "hinter dem Springer", "behind the jumper" )
                  : m_settings.m_view == 1 ? L( "Fernsehkamera", "TV camera" )
                                           : L( "Helmkamera", "helmet camera" ) );
        break;
    case ITEM_PLAYERS:
        label = std::string( L( "Spieler:  ", "Players:  " ) ) +
                ( m_settings.m_players > 2 ? std::to_string( m_settings.m_players ) + L( " (gleichzeitig)", " (at once)" )
                  : m_settings.m_players > 1 ? ( m_settings.m_discipline == D_SKICROSS || m_settings.m_discipline == D_SHORTTRACK ||
                                                     m_settings.m_discipline == D_SNOWBOARDCROSS
                                                   ? L( "2 (gleichzeitig)", "2 (at once)" )
                                                   : L( "2 (abwechselnd)", "2 (taking turns)" ) )
                                             : "1" );
        break;
    case ITEM_SLEDSTEER:
        label = std::string( L( "Steuerung:  ", "Steering:  " ) ) +
                ( m_settings.m_sledSteer == 0 ? L( "Stick (lenken)", "stick (steer)" ) : L( "Takt (Tipp vor jeder Kurve)", "rhythm (a tap before each curve)" ) );
        break;
    case ITEM_OPTIONS:
        label = L( "Optionen", "Options" );
        cycles = false;
        break;
    case ITEM_OPT_VOLUME:
        label = std::string( L( "Lautst\xC3\xA4rke:  ", "Volume:  " ) ) + std::to_string( static_cast<int>( std::lround( m_settings.m_volume * 100.0f ) ) ) + " %";
        break;
    case ITEM_OPT_LANGUAGE: label = std::string( L( "Sprache:  ", "Language:  " ) ) + languageName( static_cast<LangE>( m_settings.m_language ) ); break;
    case ITEM_OPT_GRAPHICS:
        label = std::string( L( "Grafik:  ", "Graphics:  " ) ) +
                ( m_settings.m_graphics == 2   ? L( "hoch", "high" )
                  : m_settings.m_graphics == 1 ? L( "mittel", "medium" )
                                               : L( "niedrig", "low" ) );
        break;
    case ITEM_OPT_FRAMERATE:
        label = std::string( L( "Bildrate:  ", "Frame rate:  " ) ) +
                ( m_settings.m_frameCap > 0 ? std::to_string( m_settings.m_frameCap ) + L( " Bilder/s", " fps" )
                                            : std::string( L( "unbegrenzt", "unlimited" ) ) );
        break;
    case ITEM_OPT_DISPLAY:
        label = std::string( L( "Anzeige:  ", "Display:  " ) ) + ( m_settings.m_fullscreen ? L( "Vollbild", "full screen" ) : L( "Fenster", "window" ) );
        break;
    case ITEM_OPT_VIBRATION:
        label = std::string( L( "Vibration:  ", "Rumble:  " ) ) + ( m_settings.m_vibration ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_DEADZONE:
        label = std::string( L( "Gamepad-Totzone:  ", "Gamepad dead zone:  " ) ) + std::to_string( m_settings.m_deadZone ) + " %" +
                ( m_settings.m_deadZone == 12 ? L( " (Standard)", " (default)" ) : "" );
        break;
    case ITEM_OPT_SENSITIVITY:
        label = std::string( L( "Gamepad-Empfindlichkeit:  ", "Gamepad sensitivity:  " ) ) + std::to_string( m_settings.m_stickSens ) + " %" +
                ( m_settings.m_stickSens == 100 ? L( " (Standard)", " (default)" ) : "" );
        break;
    case ITEM_OPT_GHOST:
        label = std::string( L( "Geist der Bestleistung:  ", "Ghost of your best:  " ) ) + ( m_settings.m_ghost ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_SLOWMO:
        label = std::string( L( "Zeitlupe im Flug:  ", "Slow motion in the air:  " ) ) +
                ( m_settings.m_flightSlow == 0   ? L( "aus", "off" )
                  : m_settings.m_flightSlow == 1 ? L( "leicht", "light" )
                                                 : L( "stark", "strong" ) );
        break;
    case ITEM_OPT_TAKEOFF:
        label = std::string( L( "Absprung:  ", "Take-off:  " ) ) +
                ( m_settings.m_takeoffRelease ? L( "Loslassen", "release" ) : L( "Dr\xC3\xBC" "cken", "press" ) );
        break;
    case ITEM_OPT_GATE:
        label = std::string( L( "Luke selbst w\xC3\xA4hlen:  ", "Pick your own gate:  " ) ) + ( m_settings.m_gateChoice ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_GUIDE:
        label = std::string( L( "Anleitung (jede Sportart beim ersten Mal):  ", "Guided play (each sport the first time):  " ) ) +
                ( m_settings.m_guide ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_HUDSCALE:
        label = std::string( L( "HUD-Gr\xC3\xB6\xC3\x9F" "e:  ", "HUD size:  " ) ) + std::to_string( m_settings.m_hudScale ) + " %" +
                ( m_settings.m_hudScale == 100 ? L( " (Standard)", " (default)" ) : "" );
        break;
    case ITEM_OPT_ASSIST:
        label = std::string( L( "Hilfen:  ", "Assists:  " ) ) +
                ( m_settings.m_assist == ASSIST_BEGINNER ? L( "auf Einsteiger", "on beginner" )
                  : m_settings.m_assist == ASSIST_ALWAYS ? L( "immer", "always" )
                                                         : L( "aus", "off" ) );
        break;
    case ITEM_OPT_MUSIC:
        label = std::string( L( "Musik und Fanfaren:  ", "Music and fanfares:  " ) ) + ( m_settings.m_music ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_MUSIC_VOLUME:
        label = std::string( L( "Musiklautst\xC3\xA4rke:  ", "Music volume:  " ) ) + std::to_string( static_cast<int>( std::lround( m_settings.m_musicVolume * 100.0f ) ) ) + " %";
        break;
    case ITEM_OPT_COMMENTARY:
        label = std::string( L( "Kommentar (Stadionsprecher, Fernsehen):  ", "Commentary (announcer, television):  " ) ) +
                ( m_settings.m_commentary ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_SUBTITLES:
        label = std::string( L( "Untertitel (Kommentar):  ", "Subtitles (commentary):  " ) ) + ( m_settings.m_subtitles ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_RECAP:
        label = std::string( L( "R\xC3\xBC" "ckblick nach dem Wettkampf:  ", "Recap after the event:  " ) ) +
                ( m_settings.m_recap ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_VOICE_VOLUME:
        label = std::string( L( "Lautst\xC3\xA4rke der Stimmen:  ", "Voice volume:  " ) ) + std::to_string( static_cast<int>( std::lround( m_settings.m_voiceVolume * 100.0f ) ) ) + " %";
        break;
    case ITEM_OPT_COLORS:
        label = std::string( L( "Farben:  ", "Colours:  " ) ) +
                ( m_settings.m_colorBlind ? L( "rot-gr\xC3\xBCn-freundlich (blau/orange)", "colour-blind friendly (blue/orange)" )
                                          : L( "normal (gr\xC3\xBCn/rot)", "normal (green/red)" ) );
        break;
    case ITEM_OPT_FPS:
        label = std::string( L( "Bilder pro Sekunde zeigen:  ", "Show frames per second:  " ) ) + ( m_settings.m_showFps ? L( "an", "on" ) : L( "aus", "off" ) );
        break;
    case ITEM_OPT_KEYS:
        label = L( "Tastenbelegung \xE2\x80\xA6", "Key bindings \xE2\x80\xA6" );
        cycles = false;
        break;
    case ITEM_OPT_PAD:
        label = L( "Gamepad-Belegung \xE2\x80\xA6", "Gamepad bindings \xE2\x80\xA6" );
        cycles = false;
        break;
    case ITEM_ACHIEVEMENTS:
        label = std::string( L( "Erfolge", "Achievements" ) ) + ":  " + std::to_string( m_settings.m_achievements.size() ) +
                " / " + std::to_string( achievementCount() );
        cycles = false;
        break;
    case ITEM_BACK:
        label = L( "Zur\xC3\xBC" "ck", "Back" );
        cycles = false;
        break;
    case ITEM_STATS:
        label = L( "Statistik", "Statistics" );
        cycles = false;
        break;
    case ITEM_OPT_GHOSTS:
        label = L( "Geister austauschen \xE2\x80\xA6", "Share ghosts \xE2\x80\xA6" );
        cycles = false;
        break;
    case ITEM_KEY_RESET:
        label = L( "Standardbelegung", "Default keys" );
        cycles = false;
        break;
    case ITEM_PAD_RESET:
        label = L( "Standardbelegung", "Default buttons" );
        cycles = false;
        break;
    case ITEM_QUIT:
        label = L( "Beenden", "Quit" );
        cycles = false;
        break;
    default:
    {
        if ( item >= ITEM_PAD_FIRST && item < ITEM_DAILY_FIRST )
        {
            // A gamepad binding: the action and its button (or the request for a new one).
            static const char *const pads[PA_COUNT][2] = {
                { "Aktion (Start, Absprung, Schuss \xE2\x80\xA6)", "Action (start, take-off, fire \xE2\x80\xA6)" },
                { "Zweite Taste (Luft anhalten)", "Second button (hold breath)" }, { "Ansicht wechseln, Zeitlupe", "Change the view, replay" },
                { "Pause", "Pause" }, { "Zur\xC3\xBC" "ck, Men\xC3\xBC", "Back, menu" } };
            const int a = std::clamp( item - ITEM_PAD_FIRST, 0, PA_COUNT - 1 );
            label = std::string( L( pads[a][0], pads[a][1] ) ) + ":  " +
                    ( m_padWait == a ? L( "Knopf dr\xC3\xBC" "cken \xE2\x80\xA6", "press a button \xE2\x80\xA6" ) : padButtonName( m_settings.m_pad[a] ) );
            cycles = false;
            break;
        }
        // A key binding: the action and its key (or the request for a new one).
        static const char *const names[KA_COUNT][2] = {
            { "Links", "Left" }, { "Rechts", "Right" }, { "Vor / hoch", "Forward / up" }, { "Zur\xC3\xBC" "ck / runter", "Back / down" },
            { "Aktion (Absprung, Hocke, Schuss \xE2\x80\xA6)", "Action (take-off, tuck, fire \xE2\x80\xA6)" },
            { "Zweite Taste (Luft anhalten \xE2\x80\xA6)", "Second key (hold breath \xE2\x80\xA6)" }, { "Ansicht wechseln", "Change the view" } };
        const int a = std::clamp( item - ITEM_KEY_FIRST, 0, KA_COUNT - 1 );
        label = std::string( L( names[a][0], names[a][1] ) ) + ":  " +
                ( m_keyWait == a ? L( "Taste dr\xC3\xBC" "cken \xE2\x80\xA6", "press a key \xE2\x80\xA6" ) : keyName( m_settings.m_keys[a] ) );
        cycles = false;
        break;
    }
    }

    return label;
}

std::string Game::itemInfo( int item ) const
{
    const int   d = m_settings.m_discipline;
    std::string text;
    switch ( item )
    {
    case ITEM_HOME_CONTINUE: return L( "Dort weitermachen, wo du zuletzt warst.", "Go on where you were last." );
    case ITEM_HOME_SPORTS:
        return L( "Eine Sportart ausw\xC3\xA4hlen, dann Ort, Wettbewerb und Schwierigkeit. Auch Training und Erste Schritte sind dort.",
                  "Choose a sport, then the place, the event and the difficulty. Training and the first steps are there too." );
    case ITEM_HOME_CAREER:
        return L( "Ein Athlet, zehn Winter: trainieren, Sponsoren gewinnen, Rekorde jagen. Mit mehreren Spielst\xC3\xA4nden.",
                  "One athlete, ten winters: train, win sponsors, chase records. With several save slots." );
    case ITEM_HOME_SEASON:
        return std::string( L( "Rennen quer durch die Sportarten in kurzer Form, mit Weltcup-Punkten und Gesamtwertung. Die Punkte schalten Ausr\xC3\xBCstungen frei. Bisher: ",
                               "Races across the sports in their short forms, with World Cup points and an overall standing. The points unlock looks. So far: " ) ) +
               number( m_settings.stat( "wc_points" ), 0 );
    case ITEM_HOME_GAMES:
        return std::string( L( "Er\xC3\xB6" "ffnungsfeier, Siegerehrungen und Medaillenspiegel: klassisch mit ", "An opening ceremony, victory ceremonies and a medal table: classic with " ) ) +
               std::to_string( static_cast<int>( std::size( GamesProgram ) ) ) + L( " oder gro\xC3\x9F mit ", " or grand with " ) + std::to_string( GamesGrandEvents ) +
               L( " Wettbewerben.", " events." );
    case ITEM_HOME_PARTY:
        return L( "Winterabend: bis zu vier Spieler an einem Ger\xC3\xA4t, f\xC3\xBCnf bis acht kurze Wettk\xC3\xA4mpfe aus allen Sportarten, Punkte, ein Joker pro Kopf",
                  "Winter evening: up to four players on one machine, five to eight short events from all the sports, points, one joker each" );
    case ITEM_HOME_DAILY:
        return L( "Jeden Tag ein Rennen in jeder Sportart, f\xC3\xBCr alle gleich: Ort, Wetter und Starterfeld. Drei Versuche z\xC3\xA4hlen.",
                  "Every day one race in every sport, the same for everybody: place, weather and field. Three tries count." );
    case ITEM_HOME_ATHLETE: return L( "Mann oder Frau, Ausr\xC3\xBCstung, Erfolge und Statistik.", "Man or woman, the look, achievements and statistics." );
    case ITEM_OPTIONS: return L( "Bild, Ton, Steuerung, Spielhilfen und Sprache.", "Picture, sound, controls, game aids and language." );
    case ITEM_QUIT: return L( "Das Spiel beenden. Rekorde und Einstellungen sind gespeichert.", "Leave the game. Records and settings are saved." );
    case ITEM_BACK: return "";
    case ITEM_START:
        // (The panel beside says what the games and the season are.)
        if ( d == D_GAMES || d == D_SEASON )
            return std::string( L( "Los geht es: ", "Off you go: " ) ) +
                   ( d == D_GAMES ? placeName( m_settings.place( D_GAMES ) ) : std::to_string( SeasonEvents ) + L( " Rennen", " races" ) ) + ", " +
                   difficultyName( m_settings.m_difficulty );
        if ( nordicPage() )
            return L( "Ein Sprung, dann die Verfolgung \xC3\xBC" "ber 3 \xC3\x97 750 m auf der Loipe der Schanze",
                      "One jump, then the pursuit over 3 \xC3\x97 750 m on the hill's own loop" );
        return std::string( L( "Los geht es: ", "Off you go: " ) ) + placeTitle() + ", " + formatName() + ", " + difficultyName( m_settings.m_difficulty );
    case ITEM_COURSE:
    case ITEM_HILL:
        return pickerPlaces() > 0 ? actionKey() + L( " \xC3\xB6" "ffnet die Liste aller Orte mit Daten, Bestleistung und Medaillen.",
                                                     " opens the list of all places with their facts, your best and the medals." )
                                  : std::string();
    case ITEM_FORMAT:
        if ( d == D_EISSTOCK )
            return formatNow() == 0 ? L( "offiziell (1 Punkt je Stock, h\xC3\xB6" "chstens 4)", "official (1 point a stock, four at most)" )
                                    : L( "klassisch (3 + 2 je Stock, bis 9)", "classic (3 + 2 a stock, up to 9)" );
        return L( "Links und rechts wechseln den Wettbewerb.", "Left and right change the event." );
    case ITEM_DIFFICULTY:
        return L( "St\xC3\xA4rke des Felds und wie genau das Timing sein muss. Medaillen z\xC3\xA4hlen f\xC3\xBCr jede Stufe einzeln.",
                  "How strong the field is and how exact the timing must be. Medals count for each level by itself." );
    case ITEM_PLAYERS: return L( "Wie viele an diesem Ger\xC3\xA4t mitspielen.", "How many play on this machine." );
    case ITEM_SLEDSTEER:
        return L( "Stick: die Kurven selbst lenken. Takt: vor jeder Kurve im Ring tippen.", "Stick: steer the curves yourself. Rhythm: tap on the ring before each curve." );
    case ITEM_VIEW: return L( "Die Kamera w\xC3\xA4hrend des Flugs, auch im Sprung umschaltbar.", "The camera during the flight, it can be changed in the air too." );
    case ITEM_DAILY:
        return L( "Heute f\xC3\xBCr alle gleich: Ort, Wetter und Starterfeld, ein Rennen, drei Versuche z\xC3\xA4hlen, der beste gilt",
                  "The same for everybody today: place, weather and field, one race, three tries count, the best stands" );
    case ITEM_TUTORIAL:
    case ITEM_TUTORIAL_NORDIC:
        return L( "Eine kurze gef\xC3\xBChrte Fahrt: Schritt f\xC3\xBC" "r Schritt, das Spiel wartet auf dich \xC2\xB7 Tab beendet sie jederzeit",
                  "A short guided run: step by step, the game waits for you \xC2\xB7 Tab ends it at any time" );
    case ITEM_TRAINING:
        return d == D_BOB        ? L( "Zehnmal nur der Start: nach jedem die Startzeit, am Ende Bestwert, Schnitt und Starts im Takt",
                                               "The start ten times: its time after each, then the best, the mean and the starts on the beat" )
               : d == D_BIATHLON ? L( "Zehn Schie\xC3\x9F" "einlagen, liegend und stehend im Wechsel: nach jeder die Treffer",
                                               "Ten stages at the range, prone and standing in turn: the hits after each" )
               : d == D_SLALOM   ? L( "Zehnmal nur ein Stangenwald aus sechs Toren: jede Kurve im Takt antippen, nach jedem Lauf der Abstand zum Takt",
                                               "Ten times a short section of six gates: tap each turn on the beat, the distance from the beat after each" )
               : d == D_SKICROSS ? L( "Zehnmal nur der Start: Zug, zwei Stockst\xC3\xB6\xC3\x9F" "e und Skating auf den Schlag des Starters",
                                               "The start ten times: the pull, two pole pushes and the skating steps on the starter's beat" )
               : d == D_SNOWBOARDCROSS ? L( "Zehnmal nur der Start: Zug, dreimal Paddeln und zweimal Pumpen auf den Schlag des Starters",
                                                     "The start ten times: the pull, three paddles and two pumps on the starter's beat" )
               : d == D_FIGURESKATING ? L( "Zehnmal im Wechsel ein Sprung (Absprung und Landung am Ring) und eine Pirouette (Takt, Wechsel, Ausfahrt)",
                                                    "Ten times in turn a jump (take-off and landing on the ring) and a spin (rhythm, change, exit)" )
               : d == D_AERIALS  ? L( "Zehnmal nur die Landung: ab der Kante das rechte Moment zum \xC3\x96" "ffnen, die Ski parallel zum Hang",
                                               "The landing ten times: from the lip, the right moment to open up, the skis parallel to the slope" )
               : d == D_MOGULS   ? L( "Zehnmal die ersten zehn Buckel: Knie hoch am Buckel, strecken in der Mulde \xE2\x80\x93 im Takt",
                                               "Ten times the first ten bumps: knees up the bump, extend in the trough \xE2\x80\x93 on the beat" )
               : d == D_SPEEDSKATE ? L( "Zehnmal die ersten 100 m: links und rechts im Takt abdr\xC3\xBC" "cken, nach jedem die Zeit",
                                                 "Ten times the first 100 m: push left and right on the beat, the time after each" )
               : d == D_EISSTOCK ? L( "Zehn W\xC3\xBC" "rfe nur mit dem Gewicht: der Stock soll an der Daube liegen, die Daube liegt jedes Mal anders",
                                               "Ten throws with the weight alone: the stock should stop at the Daube, which lies elsewhere each time" )
               : m_drillPick == 1         ? L( "Zehnmal nur der Absprung: kurz vor der Kante los, das Timing z\xC3\xA4hlt",
                                               "The take-off ten times: from just before the edge, the timing counts" )
               : m_drillPick == 2         ? L( "Zehnmal nur die Landung: im Flug \xC3\xBC" "bernehmen, der Telemark z\xC3\xA4hlt",
                                               "The landing ten times: take over in the air, the telemark counts" )
                                          : L( "Links/rechts: Absprung oder Landung zehnmal \xC3\xBC" "ben",
                                               "Left/right: practise the take-off or the landing ten times" );
    case ITEM_GENDER: return L( "Wer startet. Das Feld richtet sich danach.", "Who starts. The field goes by it." );
    case ITEM_DESIGN:
    {
        // How many looks are unlocked, what the next one needs.
        int open = 0, nextAt = -1;
        for ( int i = 0; i < DesignCount; ++i )
        {
            if ( designUnlocked( i ) )
                ++open;
            else if ( !design( i ).m_winner && design( i ).m_points < GoalLookPoints && ( nextAt < 0 || design( i ).m_points < nextAt ) )
                nextAt = design( i ).m_points;
        }
        text = std::string( L( "Freigeschaltet: ", "Unlocked: " ) ) + std::to_string( open ) + " / " + std::to_string( DesignCount ) + ". ";
        if ( nextAt > 0 )
            text += std::string( L( "Die n\xC3\xA4" "chste ab ", "The next one at " ) ) + std::to_string( nextAt ) + L( " Weltcup-Punkten, bisher ", " World Cup points, so far " ) +
                    number( m_settings.stat( "wc_points" ), 0 ) + ".";
        return text;
    }
    case ITEM_ACHIEVEMENTS: return L( "Alle Erfolge und was sie verlangen.", "All achievements and what they ask for." );
    case ITEM_STATS: return L( "Spr\xC3\xBCnge, Rennen, Siege und Rekorde.", "Jumps, races, wins and records." );
    case ITEM_GROUP_PICTURE: return L( "Grafik, Bildrate, Vollbild, Gr\xC3\xB6\xC3\x9F" "e der Anzeigen und Farben.", "Graphics, frame rate, full screen, the displays' size and colours." );
    case ITEM_GROUP_SOUND: return L( "Lautst\xC3\xA4rke, Musik, Kommentar und Untertitel.", "Volume, music, commentary and subtitles." );
    case ITEM_GROUP_CONTROLS: return L( "Tasten, Gamepad, Vibration und der Stick.", "Keys, gamepad, rumble and the stick." );
    case ITEM_GROUP_HELP: return L( "Hilfen, Anleitung, Geist, Zeitlupe und R\xC3\xBC" "ckblick.", "Assists, guided play, the ghost, slow motion and the recap." );
    case ITEM_CREDITS: return L( "Wer und was in diesem Spiel steckt, mit den Lizenzen.", "Who and what is in this game, with the licences." );
    case ITEM_OPT_GRAPHICS: return L( "Grafik niedrig: ohne Schattenkarte und Nachbearbeitung \xC2\xB7 hoch l\xC3\xA4uft auch auf dem Steam Deck",
                      "Low graphics: no shadow map, no post-processing \xC2\xB7 high runs on the Steam Deck too" );
    case ITEM_OPT_VIBRATION: return L( "Das Gamepad vibriert bei Landungen, Kanten und St\xC3\xBCrzen.", "The gamepad rumbles with landings, edges and falls." );
    case ITEM_OPT_COLORS: return L( "Gut und schlecht in Blau und Orange statt in Gr\xC3\xBCn und Rot.", "Good and bad in blue and orange instead of green and red." );
    case ITEM_OPT_GHOST: return L( "Dein bester Lauf f\xC3\xA4hrt als durchsichtiger Athlet mit.", "Your best run comes along as a see-through athlete." );
    case ITEM_OPT_GHOSTS: return L( "Eigene Bestl\xC3\xA4ufe als Datei weitergeben und die von Freunden einlesen.", "Hand on your best runs as a file and read in your friends'." );
    case ITEM_OPT_SLOWMO: return L( "Skispringen: Die Uhr l\xC3\xA4uft im Flug langsamer, die Weite bleibt gleich.", "Ski jumping: the clock runs slower in the air, the distance stays the same." );
    case ITEM_OPT_GATE: return L( "Skispringen: eine tiefere Luke w\xC3\xA4hlen und daf\xC3\xBCr Punkte bekommen.", "Ski jumping: choose a lower gate and get points for it." );
    case ITEM_OPT_GUIDE: return L( "Beim ersten Mal sagt das Spiel in jeder Sportart, was zu tun ist.", "The first time the game says in every sport what to do." );
    case ITEM_OPT_KEYS:
    case ITEM_KEY_RESET:
        return L( "Die Pfeiltasten und Enter gehen immer; das Gamepad hat seine eigene Seite (Gamepad-Belegung)",
                  "The arrow keys and Enter always work; the gamepad has its own page (gamepad bindings)" );
    case ITEM_OPT_PAD:
    case ITEM_PAD_RESET:
        // The kind of pad found (its buttons' names), and what stays fixed.
        return std::string( m_gamepad ? std::string( L( "Erkannt: ", "Detected: " ) ) + padStyleName() : std::string( L( "Kein Gamepad verbunden", "No gamepad connected" ) ) ) +
               L( "  \xC2\xB7  Stick, Steuerkreuz und Trigger bleiben fest belegt", "  \xC2\xB7  stick, d-pad and triggers stay as they are" );
    default: break;
    }
    if ( item >= ITEM_DAILY_FIRST ) return itemInfo( ITEM_HOME_DAILY );
    if ( item >= ITEM_PAD_FIRST )
        return m_padWait >= 0 ? L( "Knopf am Gamepad dr\xC3\xBC" "cken   \xC2\xB7   Esc oder Steuerkreuz: abbrechen", "Press a gamepad button   \xC2\xB7   Esc or d-pad: cancel" )
                              : itemInfo( ITEM_OPT_PAD );
    if ( item >= ITEM_KEY_FIRST )
        return m_keyWait >= 0 ? L( "Neue Taste dr\xC3\xBC" "cken   \xC2\xB7   Esc: abbrechen", "Press the new key   \xC2\xB7   Esc: cancel" ) : itemInfo( ITEM_OPT_KEYS );
    if ( item == ITEM_OPT_DEADZONE )
        text = L( "So weit bleibt der linke Stick um die Mitte wirkungslos \xE2\x80\x93 mehr, wenn er von selbst lenkt",
                  "How far the left stick does nothing round the middle \xE2\x80\x93 more if it steers by itself" );
    else if ( item == ITEM_OPT_SENSITIVITY )
        text = L( "\xC3\x9C" "ber 100 %: schon kleine Ausschl\xC3\xA4ge wirken stark \xC2\xB7 unter 100 %: feiner um die Mitte \xC2\xB7 Vollausschlag bleibt voll",
                  "Above 100 %: small movements act strongly \xC2\xB7 below 100 %: finer round the middle \xC2\xB7 full deflection stays full" );
    else if ( item == ITEM_OPT_FRAMERATE )
    {
        // The Deck's screen runs at 40, 45, 60 or 90 Hz (quick settings): a rate the screen's divides evenly is shown
        // evenly, any other one is paced by the clock alone.
        const int hz = screenRefreshHz();
        text = L( "Steam Deck: 40, 45, 60 oder 90 \xC2\xB7 wie der Bildschirmtakt ist am gleichm\xC3\xA4\xC3\x9F" "igsten, weniger spart Akku",
                  "Steam Deck: 40, 45, 60 or 90 \xC2\xB7 like the screen's rate is the most even, less saves battery" );
        if ( hz > 0 )
            text += std::string( "  \xC2\xB7  " ) + L( "Bildschirm: ", "screen: " ) + std::to_string( hz ) + " Hz" +
                    ( capFitsScreen( m_settings.m_frameCap, hz ) ? "" : L( " (passt nicht: ohne Bildschirmtakt)", " (does not divide it: no screen sync)" ) );
    }
    else if ( item == ITEM_OPT_HUDSCALE )
        text = L( "Anzeigen im Spiel (Zeit, Ring, Tafeln) kleiner oder gr\xC3\xB6\xC3\x9F" "er \xE2\x80\x93 hier im Men\xC3\xBC \xC3\xA4ndert sich kaum etwas, damit alles Platz hat",
                  "The displays in the game (time, ring, boards) smaller or larger \xE2\x80\x93 the menus hardly change, so that everything fits" );
    else if ( item == ITEM_OPT_ASSIST )
        text = L( "Nebenhandlungen \xC3\xBC" "bernimmt das Spiel: auf Einsteiger von selbst (z. B. die Kufe im Ziel), immer oder nie",
                  "The game does the secondary actions: on beginner by itself (e.g. the lunge at the line), always, or never" );
    else if ( item == ITEM_OPT_TAKEOFF )
        text = L( "Skispringen \xC2\xB7 Loslassen: im Anlauf halten (tiefe Hocke), an der Kante loslassen \xE2\x80\x93 gleiches Timing",
                  "Ski jumping \xC2\xB7 release: hold it in the inrun (a deep tuck), let go at the edge \xE2\x80\x93 the same timing" );
    else if ( item == ITEM_OPT_RECAP )
        text = L( "Nach einem Wettkampf aus dem Men\xC3\xBC seine besten Momente in Standbildern \xE2\x80\x93 jede Taste \xC3\xBC" "berspringt",
                  "After an event from the menu its best moments as stills \xE2\x80\x93 any button skips them" );
    return text;
}

// ---------------------------------------------------------------------------------------------------------------------
// The picture behind the pages

void Game::updateMenuArt( float dt )
{
    if ( m_state != StateE::TITLE || m_menuPage == PAGE_ATHLETE ) return;
    std::string name;
    if ( m_menuPage == PAGE_SPORTS )
        name = artOf( SportGroups[std::clamp( m_gridCol, 0, SportColumns - 1 )].m_sports[std::clamp( m_gridRow, 0, SportRows - 1 )] );
    else if ( m_menuPage == PAGE_SPORT )
        name = artOf( pageSport() );
    else if ( m_menuPage == PAGE_DAILY )
        name = artOf( dailySports()[std::clamp( m_menuItem, 0, static_cast<int>( dailySports().size() ) - 1 )] );
    else if ( m_menuPage == PAGE_HOME )
    {
        const std::vector<int> items = titleItems();
        switch ( items[std::clamp( m_menuItem, 0, static_cast<int>( items.size() ) - 1 )] )
        {
        case ITEM_HOME_CAREER: name = artOf( D_CAREER ); break;
        case ITEM_HOME_SEASON: name = artOf( D_SEASON ); break;
        case ITEM_HOME_GAMES: name = artOf( D_GAMES ); break;
        case ITEM_HOME_PARTY: name = artOf( D_PARTY ); break;
        default: name = artOf( pageSport() ); break;
        }
    }
    else
        name = artOf( pageSport() );
    m_menuArt.show( name, dt );
}

void Game::updateAthleteView( float dt )
{
    // The athlete stands on the outrun in the look chosen; the camera swings before him, he is on the right half.
    PoseS p;
    p.m_stand = 1.0f;
    p.m_rest = 0.4f + m_stateTime;
    m_outfit = playerOutfit( 0 );
    m_figure.update( p, 0.0f, m_outfit, dt, nullptr );
    const Vector2 q = m_hill.pointAtDistance( m_hill.transitionEnd() + 30.0f );
    m_poseAt = MatrixIdentity();
    m_poseAt.m0 = 0, m_poseAt.m2 = -1;
    m_poseAt.m8 = 1, m_poseAt.m10 = 0;
    m_poseAt.m12 = q.x, m_poseAt.m13 = q.y + 0.035f, m_poseAt.m14 = 0.0f;
    const float   a = PI - 0.10f + 0.55f * std::sin( m_time * 0.35f ), away = 3.5f;
    const Vector3 body = { q.x, q.y + 0.95f, 0.0f };
    const Vector3 eye = body + Vector3{ -std::cos( a ) * away, 0.30f, std::sin( a ) * away };
    // Look past him on his left, so that he stands right of the list.
    const Vector3 to = Vector3Normalize( body - eye ), right = Vector3Normalize( Vector3CrossProduct( to, { 0.0f, 1.0f, 0.0f } ) );
    m_poseCam.position = eye;
    m_poseCam.target = body - right * 0.78f;
    m_poseCam.up = { 0, 1, 0 };
    m_poseCam.fovy = 42.0f;
    m_poseCam.projection = CAMERA_PERSPECTIVE;
}

// ---------------------------------------------------------------------------------------------------------------------
// The pages' drawing

std::string Game::stickName() const
{
    return m_gamepad ? "Stick" : L( "Pfeile", "Arrows" );
}

std::vector<std::string> Game::keyNames() const
{
    return { actionKey(), backKey(), secondName( m_gamepad, m_settings ), stickName(), triggerName( true ), triggerName( false ) };
}

void Game::drawMenuHead( const std::string &title, const std::string &above )
{
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() );
    const float x = 40 * s, y = 18 * s, size = 21 * s;
    m_ui.text( "COLD", x, y, size, { 214, 236, 255, 255 } );
    const float cold = m_ui.width( "COLD ", size ), gold = m_ui.width( "GOLD", size );
    m_ui.text( "GOLD", x + cold, y, size, { 255, 200, 64, 255 } );
    if ( !above.empty() ) m_ui.text( "\xE2\x80\xBA  " + above, x + cold + gold + 14 * s, y, size, MenuDim );
    m_ui.text( title, x, 42 * s, std::min( 50 * s, 50 * s * ( w - 260 * s ) / std::max( m_ui.width( title, 50 * s ), 1.0f ) ), MenuInk );
}

void Game::drawMenuFoot( bool changes )
{
    // The keys at the foot, as key caps with a word each.
    const float s = Ui::menuScale(), h = static_cast<float>( GetScreenHeight() ), w = static_cast<float>( GetScreenWidth() );
    const float size = 20 * s, y = h - 40 * s;
    float       x = 40 * s;
    auto        hint = [&]( const std::string &key, const char *what )
    {
        x += drawKeyCap( m_ui, key, x, y, size ) + 9 * s;
        m_ui.text( what, x, y, size, MenuInk );
        x += m_ui.width( what, size ) + 30 * s;
    };
    hint( actionKey(), L( "w\xC3\xA4hlen", "choose" ) );
    if ( changes ) hint( stickName(), L( "links/rechts: \xC3\xA4ndern", "left/right: change" ) );
    if ( m_menuPage != PAGE_HOME ) hint( backKey(), L( "zur\xC3\xBC" "ck", "back" ) );
    // The version; on the Steam Deck how long the battery lasts at the present drain.
    std::string corner = std::string( "v" ) + gameVersion();
    if ( m_battery.known() ) corner = m_battery.text() + "   \xC2\xB7   " + corner;
    m_ui.text( corner, w - 40 * s, y + 2 * s, 17 * s, { 200, 210, 225, 230 }, AlignE::RIGHT );
}

float Game::drawMenuList( float x, float y, float width, float step )
{
    const float            s = Ui::menuScale();
    const std::vector<int> items = titleItems();
    float                  height = 0.0f;
    for ( size_t i = 0; i < items.size(); ++i ) height += step + ( i > 0 ? gapBefore( m_menuPage, items[i] ) * s : 0.0f );
    m_ui.panel( { x, y, width, height + 20 * s }, MenuGlass );
    float       ry = y + 10 * s;
    const float size = std::min( 27 * s, step * 0.62f );
    for ( size_t i = 0; i < items.size(); ++i )
    {
        if ( i > 0 ) ry += gapBefore( m_menuPage, items[i] ) * s;
        const bool  sel = static_cast<int>( i ) == m_menuItem, off = itemOff( items[i] );
        bool        cycles = true;
        std::string name = itemLabel( items[i], cycles ), value;
        // "Name:  value": the name on the left, the value on the right.
        if ( const size_t cut = name.find( ":  " ); cut != std::string::npos )
        {
            value = name.substr( cut + 3 );
            name = name.substr( 0, cut );
            while ( !name.empty() && name.back() == ' ' ) name.pop_back();   // (French has a space before its colon)
        }
        if ( off ) cycles = false;
        if ( sel ) DrawRectangleRounded( { x + 8 * s, ry, width - 16 * s, step - 3 * s }, 0.22f, 6, MenuAccent );
        const Color ink = sel ? MenuNight : off ? Color{ 150, 162, 182, 150 } : MenuInk;
        const Color second = sel ? Color{ 44, 40, 20, 255 } : off ? ink : MenuDim;
        const float ty = ry + ( step - 3 * s - size ) * 0.5f, inner = width - 56 * s;
        // A line too long: the value a little smaller, then both.
        const float arrows = cycles ? 44 * s : 0.0f;
        const float nameW = m_ui.width( name, size ), valueW = m_ui.width( value, size * 0.92f );
        const float fit = value.empty() ? std::min( 1.0f, inner / std::max( nameW, 1.0f ) ) : std::min( 1.0f, ( inner - arrows - 18 * s ) / std::max( nameW + valueW, 1.0f ) );
        m_ui.text( name, x + 28 * s, ty + size * ( 1.0f - fit ) * 0.5f, size * fit, ink, AlignE::LEFT, !sel );
        if ( value.empty() )
        {
            ry += step;
            continue;
        }
        const float vs = size * 0.92f * fit, right = x + width - 28 * s, vy = ty + ( size - vs ) * 0.5f;
        if ( cycles )
        {
            // The arrows stand still, whatever the value's length.
            const Color arrow = sel ? MenuNight : Color{ 150, 162, 182, 170 };
            m_ui.text( "\xE2\x80\xBA", right, vy, vs, arrow, AlignE::RIGHT, !sel );
            m_ui.text( value, right - 22 * s, vy, vs, second, AlignE::RIGHT, !sel );
            m_ui.text( "\xE2\x80\xB9", right - 22 * s - valueW * fit - 12 * s, vy, vs, arrow, AlignE::RIGHT, !sel );
        }
        else
            m_ui.text( value, right, vy, vs, second, AlignE::RIGHT, !sel );
        ry += step;
    }
    return y + height + 20 * s;
}

void Game::drawHomePage()
{
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    // The name: COLD in ice white, GOLD in gold.
    const float title = 116 * s, x = 56 * s;
    m_ui.text( "COLD", x, 36 * s, title, { 214, 236, 255, 255 } );
    m_ui.text( "GOLD", x + m_ui.width( "COLD", title ) + title * 0.24f, 36 * s, title, { 255, 200, 64, 255 } );
    m_ui.text( L( "Wintersport", "Winter sports" ), x + 4 * s, 150 * s, 30 * s, MenuInk );
    drawMenuList( x, 204 * s, 560 * s, 47 * s );
    // What the entry is, on the right below the picture.
    const std::vector<int> items = titleItems();
    bool                   cycles = false;
    const int              item = items[std::clamp( m_menuItem, 0, static_cast<int>( items.size() ) - 1 )];
    std::string            name = itemLabel( item, cycles );
    if ( const size_t cut = name.find( ":  " ); cut != std::string::npos ) name = item == ITEM_HOME_CONTINUE ? name.substr( cut + 3 ) : name.substr( 0, cut );
    const std::string info = itemInfo( item );
    const float       cw = std::min( 560 * s, w - 680 * s ), cx = w - 56 * s - cw;
    const float       th = static_cast<float>( wrapText( m_ui, info, 22 * s, cw - 48 * s ).size() ) * 22 * s * 1.28f, ch = th + 78 * s, cy = h - 78 * s - ch;
    m_ui.panel( { cx, cy, cw, ch }, MenuGlass );
    m_ui.text( name, cx + 24 * s, cy + 14 * s, std::min( 32 * s, 32 * s * ( cw - 48 * s ) / std::max( m_ui.width( name, 32 * s ), 1.0f ) ), MenuAccent );
    drawWrapped( m_ui, info, cx + 24 * s, cy + 58 * s, 22 * s, cw - 48 * s, MenuInk );
    drawMenuFoot( false );
}

void Game::drawSportGrid()
{
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    drawMenuHead( L( "Einzelwettkampf", "Single event" ), "" );
    // A column a group, its sports below each other as pictures.
    const float gap = 12 * s, x0 = 40 * s, colW = ( w - 2 * x0 - gap * static_cast<float>( SportColumns - 1 ) ) / static_cast<float>( SportColumns );
    const float top = 112 * s, head = 30 * s, foot = h - 60 * s;
    const float tileH = ( foot - top - head - gap * static_cast<float>( SportRows - 1 ) ) / static_cast<float>( SportRows );
    for ( int c = 0; c < SportColumns; ++c )
    {
        const float x = x0 + static_cast<float>( c ) * ( colW + gap );
        DrawRectangleRec( { x, top - 5 * s, colW, head + 1 * s }, { 8, 14, 28, 170 } );
        m_ui.text( L( SportGroups[c].m_name, SportGroups[c].m_nameEn ), x + 10 * s, top - 2 * s, 22 * s, c == m_gridCol ? MenuAccent : MenuInk );
        for ( int r = 0; r < SportRows; ++r )
        {
            const int sport = SportGroups[c].m_sports[r];
            if ( sport < 0 ) continue;
            const bool sel = c == m_gridCol && r == m_gridRow;
            Rectangle  t = { x, top + head + static_cast<float>( r ) * ( tileH + gap ), colW, tileH };
            if ( sel ) DrawRectangleRounded( { t.x - 5 * s, t.y - 5 * s, t.width + 10 * s, t.height + 10 * s }, 0.08f, 6, MenuAccent );
            if ( !m_menuArt.tile( r * SportColumns + c, t, sel ? WHITE : Color{ 205, 212, 226, 255 } ) ) DrawRectangleRec( t, { 26, 40, 66, 235 } );
            // The name on a dark foot, the places with a medal at the top.
            const float band = std::min( 34 * s, tileH * 0.36f );
            DrawRectangleGradientV( static_cast<int>( t.x ), static_cast<int>( t.y + t.height - band * 1.9f ), static_cast<int>( t.width ), static_cast<int>( band * 0.9f ) + 1,
                                    { 8, 14, 28, 0 }, { 8, 14, 28, 190 } );
            DrawRectangleRec( { t.x, t.y + t.height - band, t.width, band }, { 8, 14, 28, 190 } );
            const std::string name = disciplineName( sport );
            const float       size = std::min( 21 * s, 21 * s * ( colW - 20 * s ) / std::max( m_ui.width( name, 21 * s ), 1.0f ) );
            m_ui.text( name, t.x + 10 * s, t.y + t.height - band * 0.5f - size * 0.52f, size, sel ? MenuAccent : MenuInk );
            if ( m_tileMedals[c][r] > 0 )
            {
                const std::string count = std::to_string( m_tileMedals[c][r] ) + "/" + std::to_string( m_tilePlaces[c][r] );
                const float       cw = m_ui.width( count, 16 * s ) + 36 * s;
                m_ui.panel( { t.x + t.width - cw - 5 * s, t.y + 5 * s, cw, 24 * s }, { 8, 14, 28, 200 } );
                drawMedal( MEDAL_GOLD, t.x + t.width - cw + 9 * s, t.y + 17 * s, 7 * s );
                m_ui.text( count, t.x + t.width - 13 * s, t.y + 8 * s, 16 * s, MenuInk, AlignE::RIGHT );
            }
        }
    }
    drawMenuFoot( false );
}

void Game::drawDailyDays( Rectangle r )
{
    // The day's challenge of the sport: today's tries and the last days.
    const float s = Ui::menuScale(), x = r.x + 24 * s;
    const int   d = m_settings.m_discipline, tries = dailyTries( m_settings, d );
    auto        dateText = []( int day ) { return std::to_string( day % 100 ) + "." + std::to_string( day / 100 % 100 ) + "."; };
    m_ui.text( L( "Tagesaufgabe ", "Daily challenge " ) + dateText( todayDate() ), x, r.y + 14 * s, 26 * s, MenuAccent );
    m_ui.text( tries < DailyTries ? std::string( L( "Versuch ", "Attempt " ) ) + std::to_string( tries + 1 ) + L( " von 3", " of 3" )
                                  : std::string( L( "drei Versuche \xE2\x80\x93 jetzt au\xC3\x9F" "er Wertung", "three attempts \xE2\x80\x93 now unranked" ) ),
               x, r.y + 50 * s, 21 * s, MenuInk );
    if ( d == D_JUMP )
    {
        m_ui.text( hillSpecs()[dailyHillOf( todayDate() )].m_name, x, r.y + 80 * s, 21 * s, MenuDim );
        return;
    }
    m_ui.text( placeName( dailySportPlace( todayDate(), d, placeCount() ) ), x, r.y + 80 * s, 21 * s, MenuDim );
    const std::vector<std::array<int, 3>> days = dailyHistory( d );
    const float                           line = 27 * s, first = r.y + 122 * s;
    for ( size_t i = 0; i < days.size() && first + static_cast<float>( i + 1 ) * line < r.y + r.height; ++i )
    {
        const float ry = first + static_cast<float>( i ) * line;
        const int   spot = static_cast<int>( m_settings.stat( dailySportKey( days[i][0], d, "spot" ) ) );
        m_ui.text( dateText( days[i][0] ), x, ry, 19 * s, MenuDim );
        m_ui.text( placeName( std::clamp( spot, 0, std::max( 1, placeCount() ) - 1 ) ), x + 74 * s, ry, 19 * s, MenuDim );
        m_ui.text( ordinal( days[i][1], ". von ", ". of ", true ) + std::to_string( days[i][2] ), r.x + r.width - 24 * s, ry, 19 * s,
                   days[i][1] <= 3 ? MenuAccent : MenuInk, AlignE::RIGHT );
    }
}

void Game::drawSportPage()
{
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const int   d = m_settings.m_discipline, sport = pageSport();
    const bool  series = d == D_GAMES || d == D_SEASON;
    drawMenuHead( disciplineName( sport ), series ? std::string() : std::string( L( "Einzelwettkampf", "Single event" ) ) + "  \xE2\x80\xBA  " + groupOf( sport ) );
    const std::vector<int> items = titleItems();
    const int              item = items[std::clamp( m_menuItem, 0, static_cast<int>( items.size() ) - 1 )];
    const float            top = 112 * s, listW = 580 * s, x = 40 * s;
    // The text on the entry chosen, across the page above the foot.
    const float infoY = h - 124 * s;
    const float step = std::min( 47 * s, ( infoY - top - 70 * s ) / static_cast<float>( items.size() ) );
    drawMenuList( x, top, listW, step );
    const std::string info = itemInfo( item );
    if ( !info.empty() )
    {
        m_ui.panel( { x, infoY, w - 2 * x, 66 * s }, MenuGlass );
        const std::vector<std::string> lines = wrapText( m_ui, info, 21 * s, w - 2 * x - 48 * s );
        drawWrapped( m_ui, info, x + 24 * s, infoY + ( lines.size() > 1 ? 7 * s : 20 * s ), 21 * s, w - 2 * x - 48 * s, MenuInk, 2 );
    }
    drawMenuFoot( true );
    // On the right: the place with its facts, the best and the medals; below how it is played.
    const float cx = x + listW + 20 * s, cw = w - 40 * s - cx, inner = cw - 48 * s;
    const int   place = series ? 0 : d == D_JUMP ? m_settings.m_hill : std::clamp( placeChoice(), 0, placeCount() - 1 );
    std::string facts, help;
    menuTexts( d, place, facts, help );
    float y = top;
    if ( series )
    {
        const float height = 40 * s + static_cast<float>( wrapText( m_ui, facts, 23 * s, inner ).size() + wrapText( m_ui, help, 20 * s, inner ).size() ) * 31 * s;
        m_ui.panel( { cx, y, cw, height }, MenuGlass );
        const float used = drawWrapped( m_ui, facts, cx + 24 * s, y + 14 * s, 23 * s, inner, MenuInk );
        drawWrapped( m_ui, help, cx + 24 * s, y + 24 * s + used, 20 * s, inner, MenuDim );
        return;
    }
    {
        // The facts' line: its wide-spaced parts (length, best) one below the other.
        const std::vector<std::string> parts = splitHints( facts );
        const std::string              column = placeResort( place ), title = placeTitle();
        const std::string              resort = column == "\xE2\x80\x93" ? std::string() : column;   // (a hill without a resort: a dash in the list)
        const float                    height = ( 142 + ( resort.empty() ? 0 : 26 ) + 27 * static_cast<float>( parts.size() ) ) * s;
        m_ui.panel( { cx, y, cw, height }, MenuGlass );
        float ty = y + 12 * s;
        m_ui.text( title, cx + 24 * s, ty, std::min( 34 * s, 34 * s * inner / std::max( m_ui.width( title, 34 * s ), 1.0f ) ), MenuInk );
        ty += 42 * s;
        if ( !resort.empty() )
        {
            m_ui.text( resort, cx + 24 * s, ty, 20 * s, MenuDim );
            ty += 26 * s;
        }
        for ( const std::string &p : parts )
        {
            m_ui.text( p, cx + 24 * s, ty, std::min( 20 * s, 20 * s * inner / std::max( m_ui.width( p, 20 * s ), 1.0f ) ), &p == &parts.front() ? MenuDim : MenuAccent );
            ty += 27 * s;
        }
        // The medals here, one for each difficulty; the one chosen is bright.
        ty += 6 * s;
        const float third = inner / 3.0f;
        for ( int k = 0; k < DifficultyCount; ++k )
        {
            const float mx = cx + 24 * s + third * static_cast<float>( k );
            const bool  on = k == m_settings.m_difficulty;
            drawMedal( medalAt( sport, place, k ), mx + 11 * s, ty + 12 * s, 11 * s );
            m_ui.text( difficultyName( k ), mx + 30 * s, ty + 2 * s, 20 * s, on ? MenuInk : Color{ 150, 162, 182, 220 } );
        }
        m_ui.text( L( "Sieg: Gold \xC2\xB7 Platz 2: Silber \xC2\xB7 Platz 3: Bronze", "Win: gold \xC2\xB7 2nd: silver \xC2\xB7 3rd: bronze" ), cx + 24 * s, ty + 34 * s, 17 * s, MenuDim );
        y += height + 14 * s;
    }
    const Rectangle rest = { cx, y, cw, infoY - 14 * s - y };
    if ( item == ITEM_DAILY )
    {
        m_ui.panel( rest, MenuGlass );
        drawDailyDays( rest );
        return;
    }
    // The controls, a line each, the buttons as key caps; smaller until they fit.
    const std::vector<std::string> hints = splitHints( help ), keys = keyNames();
    float                          size = 21 * s;
    auto                           lengthAt = [&]( float z )
    {
        float sum = 0.0f;
        for ( const std::string &t : hints ) sum += ( std::floor( m_ui.width( t, z ) * 1.12f / inner ) + 1.0f ) * z * 1.42f + z * 0.18f;
        return sum;
    };
    while ( size > 14 * s && lengthAt( size ) > rest.height - 64 * s ) size *= 0.96f;
    const float height = std::min( rest.height, lengthAt( size ) + 66 * s );
    m_ui.panel( { rest.x, rest.y, rest.width, height }, MenuGlass );
    m_ui.text( L( "So geht es", "How to play" ), cx + 24 * s, y + 12 * s, 24 * s, MenuAccent );
    float hy = y + 50 * s;
    for ( const std::string &t : hints ) hy += drawKeyed( m_ui, t, keys, cx + 24 * s, hy, size, inner, MenuInk ) + size * 0.18f;
}

void Game::drawDailyPage()
{
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const int   date = todayDate();
    drawMenuHead( std::string( L( "Tagesaufgaben", "Daily challenges" ) ) + "  " + std::to_string( date % 100 ) + "." + std::to_string( date / 100 % 100 ) + ".", "" );
    const std::vector<int> &list = dailySports();
    const int               n = static_cast<int>( list.size() ), rows = ( n + 1 ) / 2;
    const float             x0 = 40 * s, gap = 20 * s, colW = ( w - 2 * x0 - gap ) * 0.5f, top = 112 * s, bottom = h - 124 * s;
    const float             step = std::min( 46 * s, ( bottom - top - 34 * s ) / static_cast<float>( rows ) ), size = std::min( 23 * s, step * 0.60f );
    for ( int c = 0; c < 2; ++c ) m_ui.panel( { x0 + static_cast<float>( c ) * ( colW + gap ), top, colW, static_cast<float>( rows ) * step + 20 * s }, MenuGlass );
    for ( int i = 0; i < n; ++i )
    {
        const int   sport = list[i];
        const bool  sel = i == m_menuItem;
        const float x = x0 + static_cast<float>( i / rows ) * ( colW + gap ), y = top + 10 * s + static_cast<float>( i % rows ) * step, ty = y + ( step - 3 * s - size ) * 0.5f;
        if ( sel ) DrawRectangleRounded( { x + 8 * s, y, colW - 16 * s, step - 3 * s }, 0.22f, 6, MenuAccent );
        // The place of today, asked for as if the sport were chosen.
        const int kept = m_settings.m_discipline;
        m_settings.m_discipline = sport;
        const std::string where = sport == D_JUMP ? hillSpecs()[dailyHillOf( date )].m_name : placeName( dailySportPlace( date, sport, placeCount() ) );
        m_settings.m_discipline = kept;
        const std::string state = dailyState( m_settings, sport ), name = disciplineName( sport );
        const int         tries = dailyTries( m_settings, sport ), best = sport == D_JUMP ? 0 : static_cast<int>( m_settings.stat( dailySportKey( date, sport, "place" ) ) );
        const float       wName = colW * 0.36f, wWhere = colW * 0.36f, small = size * 0.88f;
        drawMedal( best >= 1 && best <= 3 ? best : MEDAL_NONE, x + 28 * s, y + ( step - 3 * s ) * 0.5f, 8 * s );
        m_ui.text( name, x + 48 * s, ty, size * std::min( 1.0f, wName / std::max( m_ui.width( name, size ), 1.0f ) ), sel ? MenuNight : MenuInk, AlignE::LEFT, !sel );
        m_ui.text( where, x + 56 * s + wName, ty + size * 0.06f, small * std::min( 1.0f, wWhere / std::max( m_ui.width( where, small ), 1.0f ) ),
                   sel ? Color{ 44, 40, 20, 255 } : MenuDim, AlignE::LEFT, !sel );
        m_ui.text( state, x + colW - 26 * s, ty + size * 0.06f, small, sel ? MenuNight : tries >= DailyTries ? MenuDim : MenuAccent, AlignE::RIGHT, !sel );
    }
    m_ui.panel( { x0, bottom, w - 2 * x0, 66 * s }, MenuGlass );
    drawWrapped( m_ui, itemInfo( ITEM_HOME_DAILY ), x0 + 24 * s, bottom + 20 * s, 21 * s, w - 2 * x0 - 48 * s, MenuInk, 1 );
    drawMenuFoot( false );
}

void Game::drawListPage()
{
    // The options' pages, the bindings and the athlete: the entries on the left, what the one chosen does on the right
    // (for the athlete below the list: he stands on the right).
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const char *const options = L( "Optionen", "Options" );
    switch ( m_menuPage )
    {
    case PAGE_ATHLETE: drawMenuHead( L( "Athlet", "Athlete" ), "" ); break;
    case PAGE_OPT_PICTURE: drawMenuHead( L( "Bild", "Picture" ), options ); break;
    case PAGE_OPT_SOUND: drawMenuHead( L( "Ton", "Sound" ), options ); break;
    case PAGE_OPT_CONTROLS: drawMenuHead( L( "Steuerung", "Controls" ), options ); break;
    case PAGE_OPT_HELP: drawMenuHead( L( "Spielhilfen", "Game aids" ), options ); break;
    case PAGE_KEYS: drawMenuHead( L( "Tastenbelegung", "Key bindings" ), std::string( options ) + "  \xE2\x80\xBA  " + L( "Steuerung", "Controls" ) ); break;
    case PAGE_PAD: drawMenuHead( L( "Gamepad-Belegung", "Gamepad bindings" ), std::string( options ) + "  \xE2\x80\xBA  " + L( "Steuerung", "Controls" ) ); break;
    default: drawMenuHead( options, "" ); break;
    }
    const std::vector<int> items = titleItems();
    const float            top = 112 * s, x = 40 * s, listW = m_menuPage == PAGE_ATHLETE ? 560 * s : 680 * s;
    const float            step = std::min( 50 * s, ( h - top - 110 * s ) / static_cast<float>( items.size() ) );
    const float            end = drawMenuList( x, top, listW, step );
    const std::string      info = itemInfo( items[std::clamp( m_menuItem, 0, static_cast<int>( items.size() ) - 1 )] );
    if ( !info.empty() )
    {
        const bool  below = m_menuPage == PAGE_ATHLETE;
        const float cx = below ? x : x + listW + 20 * s, cy = below ? end + 14 * s : top, cw = below ? listW : w - 40 * s - cx;
        const float height = static_cast<float>( wrapText( m_ui, info, 23 * s, cw - 48 * s ).size() ) * 23 * s * 1.28f + 36 * s;
        m_ui.panel( { cx, cy, cw, height }, MenuGlass );
        drawWrapped( m_ui, info, cx + 24 * s, cy + 16 * s, 23 * s, cw - 48 * s, MenuInk );
    }
    drawMenuFoot( m_menuPage != PAGE_KEYS && m_menuPage != PAGE_PAD );
}

void Game::drawCredits()
{
    // Two panels: what others made and gave; what was generated, and the game itself. The names stay as they are in every
    // language. The full text with the licences' addresses is in CREDITS.txt beside the game (docs/CREDITS.txt): keep both alike.
    struct BlockS
    {
        std::string              m_head;    ///< the heading
        std::vector<std::string> m_lines;   ///< the lines below it
    };
    const std::vector<BlockS> left = {
        { L( "Ein Spiel von", "A game by" ), { "Rene Weller" } },
        { L( "Athletin und Athlet", "The athletes" ), { "MetaHuman \xC2\xB7 Epic Games" } },
        { L( "Bewegungen", "Motion" ),
          { "Quaternius \xC2\xB7 Universal Animation Library \xC2\xB7 CC0", "100STYLE \xC2\xB7 I. Mason, S. Starke, T. Komura (2022) \xC2\xB7 CC BY 4.0 \xC2\xB7 " + std::string( L( "bearbeitet", "adapted" ) ),
            "CMU Graphics Lab Motion Capture Database \xC2\xB7 mocap.cs.cmu.edu \xC2\xB7 NSF EIA-0196217" } },
        { L( "Programmbibliothek und Schrift", "Library and typeface" ),
          { "raylib \xC2\xB7 Ramon Santamaria \xC2\xB7 zlib/libpng", "Barlow \xC2\xB7 Jeremy Tribby \xC2\xB7 SIL Open Font License 1.1" } },
    };
    const std::vector<BlockS> right = {
        { L( "Mit KI erzeugt, auf dem eigenen Rechner", "Generated with AI, on a home computer" ),
          { std::string( L( "Berge, B\xC3\xA4ume und Oberfl\xC3\xA4" "chen", "Mountains, trees and surfaces" ) ) + ": FLUX.2 [dev] \xC2\xB7 Black Forest Labs",
            std::string( L( "Musik", "Music" ) ) + ": ACE-Step 1.5", std::string( L( "Stimmen", "Voices" ) ) + ": Qwen3-TTS \xC2\xB7 Alibaba Cloud",
            std::string( L( "Einige Bewegungen", "Some of the motion" ) ) + ": Kimodo \xC2\xB7 NVIDIA" } },
        { L( "Alles erfunden", "All of it made up" ),
          { L( "Personen, Stimmen, Sponsoren und Wettbewerbe in diesem Spiel sind erfunden.",
               "The persons, voices, sponsors and competitions in this game are fictional." ) } },
        { L( "Danke", "Thanks" ),
          { L( "an alle, die ihre Arbeit verschenken, und an dich f\xC3\xBCrs Spielen.", "to everyone who gives their work away, and to you for playing." ) } },
    };
    const float s = Ui::menuScale(), w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float gap = 20 * s, pw = std::min( 640 * s, ( w - 80 * s - gap ) * 0.5f ), top = 118 * s, inner = pw - 48 * s, size = 21 * s, head = 24 * s;
    auto column = [&]( const std::vector<BlockS> &blocks, float x, bool draw )
    {
        float y = top + 18 * s;
        for ( const BlockS &b : blocks )
        {
            if ( draw ) m_ui.text( b.m_head, x + 24 * s, y, head, MenuAccent );
            y += head * 1.4f;
            for ( const std::string &line : b.m_lines )
            {
                if ( draw ) drawWrapped( m_ui, line, x + 24 * s, y, size, inner, MenuInk );
                y += static_cast<float>( wrapText( m_ui, line, size, inner ).size() ) * size * 1.28f + 5 * s;
            }
            y += 15 * s;
        }
        return y - top;
    };
    const float lx = w * 0.5f - pw - gap * 0.5f, rx = w * 0.5f + gap * 0.5f;
    const float height = std::min( std::max( column( left, lx, false ), column( right, rx, false ) ), h - top - 56 * s );
    m_ui.panel( { lx, top, pw, height }, MenuGlass );
    m_ui.panel( { rx, top, pw, height }, MenuGlass );
    column( left, lx, true );
    column( right, rx, true );
    drawMenuFoot( false );
}

void Game::drawTitle()
{
    if ( m_menuPage != PAGE_ATHLETE )
        m_menuArt.draw( m_time );
    else
    {
        // The athlete stands in the snow: a dark edge for the title and the keys.
        const float s = Ui::menuScale();
        const int   w = GetScreenWidth(), h = GetScreenHeight(), head = static_cast<int>( 130 * s ), foot = static_cast<int>( 90 * s );
        DrawRectangleGradientV( 0, 0, w, head, { 8, 14, 28, 190 }, { 8, 14, 28, 0 } );
        DrawRectangleGradientV( 0, h - foot, w, foot, { 8, 14, 28, 0 }, { 8, 14, 28, 220 } );
    }
    if ( m_ghostPage || m_menuPage == PAGE_ACHIEVEMENTS || m_menuPage == PAGE_STATS )
    {
        // These bring their own panels.
        drawMenuHead( m_ghostPage                         ? L( "Geister austauschen", "Share ghosts" )
                      : m_menuPage == PAGE_ACHIEVEMENTS   ? L( "Erfolge", "Achievements" )
                                                          : L( "Statistik", "Statistics" ),
                      m_ghostPage ? L( "Spielhilfen", "Game aids" ) : L( "Athlet", "Athlete" ) );
        if ( m_ghostPage )
            drawGhostPage();
        else if ( m_menuPage == PAGE_ACHIEVEMENTS )
            drawAchievements();
        else
            drawStats();
        return;
    }
    switch ( m_menuPage )
    {
    case PAGE_CREDITS:
        drawMenuHead( L( "Mitwirkende", "Credits" ), L( "Optionen", "Options" ) );
        drawCredits();
        break;
    case PAGE_HOME: drawHomePage(); break;
    case PAGE_SPORTS: drawSportGrid(); break;
    case PAGE_SPORT: drawSportPage(); break;
    case PAGE_DAILY: drawDailyPage(); break;
    default: drawListPage(); break;
    }
    if ( m_placePick ) drawPlacePick();
    if ( m_tutorOffer >= 0 ) drawTutorOffer();
}

}   // namespace coldgold
