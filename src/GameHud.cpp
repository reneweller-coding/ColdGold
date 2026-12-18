/**
 * @file GameHud.cpp
 * @brief The game's screens: the title menu, the start, the jump's gauges, the score board, the pause.
 * @author Rene Weller
 */
#include "FramePace.h"
#include "Game.h"

#include "Achievements.h"
#include "Commentary.h"
#include "Broadcast.h"

#include "Biathlon.h"
#include "Bob.h"
#include "Curling.h"
#include "Downhill.h"
#include "JumpVenue.h"
#include "Lang.h"
#include "Physics.h"
#include "Race.h"
#include "SportRegistry.h"

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
/** @brief A meaning colour, taken from the palette (colour-blind or not) where it is used. */
struct MeaningC
{
    Color ( *m_get )();   ///< the palette's colour
    operator Color() const { return m_get(); }
};

const MeaningC Good{ goodColor };   ///< good

/**
 * @param[in] index  0 .. 2
 * @return the difficulty's name in the language
 */
/**
 * @param[in] round  0 the first
 * @return "1. Durchgang" / "Round 1"
 */
std::string roundName( int round )
{
    return language() == LangE::EN ? L( "Durchgang ", "Round " ) + std::to_string( round + 1 ) : std::to_string( round + 1 ) + ". Durchgang";
}

const char *difficultyName( int index )
{
    return index <= 0 ? L( "Einsteiger", "Beginner" ) : index == 1 ? L( "Normal", "Normal" ) : L( "Profi", "Expert" );
}
const MeaningC Warn{ warnColor };   ///< so-so
const MeaningC Bad{ badColor };     ///< bad
const Color Glass = { 10, 18, 34, 170 };      ///< panels

/**
 * @brief A colour with another alpha.
 * @param[in] c  colour
 * @param[in] a  0..1
 * @return the colour
 */
Color alpha( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( a, 0.0f, 1.0f ) * c.a );
    return c;
}

/** @return the hill's name for menus */
/** @return the hill's kind in the language ("Gro\xC3\x9F" "schanze" / "large hill") */
std::string kindName( const HillSpecS &s )
{
    if ( language() != LangE::EN ) return s.m_kind;
    if ( s.m_kind == "Normalschanze" ) return L( "Normalschanze", "normal hill" );
    if ( s.m_kind == "Mittelschanze" ) return L( "Mittelschanze", "medium hill" );
    if ( s.m_kind == "Flugschanze" ) return L( "Flugschanze", "ski-flying hill" );
    return L( "Gro\xC3\x9F" "schanze", "large hill" );
}

std::string hillTitle( const HillSpecS &s )
{
    return s.m_name + " \xC2\xB7 " + kindName( s ) + " HS " + number( s.m_hs, 0 );
}

/** @return how the take-off went, in words */
std::string takeoffWords( const JumpReportS &r )
{
    const std::string off = " (" + number( r.m_takeoffOffset - TakeoffBestOffset, 2, true ) + " s)";
    switch ( r.m_takeoff )
    {
    case TakeoffE::PERFECT: return L( "perfekt getroffen", "spot on" );
    case TakeoffE::GOOD_EARLY: return L( "knapp zu fr\xC3\xBC" "h", "a touch early" ) + off;
    case TakeoffE::GOOD_LATE: return L( "knapp zu sp\xC3\xA4t", "a touch late" ) + off;
    case TakeoffE::EARLY: return L( "zu fr\xC3\xBC" "h", "too early" ) + off;
    case TakeoffE::LATE: return L( "zu sp\xC3\xA4t", "too late" ) + off;
    case TakeoffE::MISSED: return L( "verpasst \xE2\x80\x93 nicht abgesprungen", "missed \xE2\x80\x93 no take-off" );
    default: return "\xE2\x80\x93";
    }
}

/** @return how the flight went, in words */
std::string flightWords( const JumpReportS &r )
{
    if ( r.m_brokenTime > 0.2f ) return L( "abgerissen \xE2\x80\x93 Lage verloren", "broken off \xE2\x80\x93 position lost" );
    if ( r.m_vOpenTime < 0.0f ) return L( "kein V \xE2\x80\x93 die Ski blieben parallel", "no V \xE2\x80\x93 the skis stayed parallel" );
    if ( r.m_vOpenTime > 0.9f ) return L( "V zu sp\xC3\xA4t ge\xC3\xB6" "ffnet", "V opened late" );
    if ( r.m_postureMean < 0.12f ) return L( "sehr ruhig, sauber im Wind", "very calm, clean in the wind" );
    if ( r.m_postureMean < 0.25f ) return L( "ruhig", "calm" );
    if ( r.m_postureMean < 0.45f ) return L( "etwas unruhig", "a little restless" );
    return L( "wackelig", "shaky" );
}

/** @return how the landing went, in words */
std::string landingWords( const JumpReportS &r )
{
    switch ( r.m_landing )
    {
    case LandingE::TELEMARK:
        if ( r.m_landingLead < 0.28f ) return L( "Telemark, knapp angesetzt", "telemark, set late" );
        if ( r.m_landingLead > 0.65f ) return L( "Telemark, etwas fr\xC3\xBC" "h angesetzt", "telemark, set a little early" );
        return L( "sauberer Telemark", "clean telemark" );
    case LandingE::EARLY_TELEMARK: return L( "Telemark zu fr\xC3\xBC" "h angesetzt (kostet Weite)", "telemark set too early (costs distance)" );
    case LandingE::TWO_FOOTED: return L( "beidbeinig \xE2\x80\x93 Telemark zu sp\xC3\xA4t", "two-footed \xE2\x80\x93 telemark too late" );
    case LandingE::UNCLEAN: return L( "ohne Landehaltung", "no landing position" );
    case LandingE::FALL: return L( "Sturz", "fall" );
    default: return "\xE2\x80\x93";
    }
}

/**
 * @param[in] discipline  one with a training drill
 * @return what its drill is called in the menu ("Start ")
 */
std::string drillWord( int discipline )
{
    switch ( discipline )
    {
    case D_BOB: return L( "Start ", "start " );
    case D_BIATHLON: return L( "Schie\xC3\x9F" "en ", "shooting " );
    case D_SLALOM: return L( "Slalom-Takt ", "slalom rhythm " );
    case D_SKICROSS: return L( "Start ", "start " );
    case D_SNOWBOARDCROSS: return L( "Start ", "start " );
    case D_FIGURESKATING: return L( "Sprung und Pirouette ", "jump and spin " );
    case D_AERIALS: return L( "Landung ", "landing " );
    case D_MOGULS: return L( "Buckel-Takt ", "bump rhythm " );
    case D_SPEEDSKATE: return L( "Anlauf ", "start " );
    case D_EISSTOCK: return L( "Gewicht ", "weight " );
    default: return "";
    }
}

/**
 * @brief A colour for a verdict.
 * @param[in] q  0 bad .. 1 good
 * @return the colour
 */
Color verdict( float q )
{
    return q > 0.75f ? Good : q > 0.4f ? Warn : Bad;
}

}   // namespace

void Game::drawWindGauge( float x, float y, float head )
{
    const float s = Ui::scale();
    m_ui.panel( { x - 92 * s, y, 184 * s, 82 * s }, Glass );
    m_ui.text( L( "WIND", "WIND" ), x, y + 6 * s, 17 * s, Dim, AlignE::CENTER );
    // The arrow points where the air goes: against the jump (up the screen) for a headwind.
    const Color   c = head >= 0.0f ? Good : Bad;
    const Vector2 o = { x - 52 * s, y + 52 * s };
    const float   len = clampf( std::fabs( head ) / 3.0f, 0.15f, 1.0f ) * 22 * s;
    const float   dir = head >= 0.0f ? -1.0f : 1.0f;
    DrawLineEx( { o.x, o.y - dir * len }, { o.x, o.y + dir * len }, 4 * s, c );
    DrawTriangle( { o.x, o.y + dir * ( len + 10 * s ) }, { o.x + ( dir > 0 ? -9 : 9 ) * s, o.y + dir * len },
                  { o.x + ( dir > 0 ? 9 : -9 ) * s, o.y + dir * len }, c );
    m_ui.text( number( head, 1, true ) + " m/s", x + 18 * s, y + 32 * s, 30 * s, c, AlignE::CENTER );
}

void Game::menuTexts( int discipline, int course, std::string &info, std::string &help )
{
    // The line on a place (length, best) and the line on the controls, for the discipline's menu: the place is `course`
    // (the hill's number in ski jumping).
    info.clear();
    help.clear();
    const HillSpecS &spec = hillSpecs()[std::clamp( course, 0, static_cast<int>( hillSpecs().size() ) - 1 )];
    const std::string stick = m_gamepad ? "Stick" : L( "Pfeile", "Arrows" );
    // With a gamepad the triggers: the tuck and the brake by their travel, the sleds' steering ropes.
    const std::string tuckKey = m_gamepad ? triggerName( true ) + L( " stufenlos oder ", " gradually or " ) + actionKey() : actionKey();
    const std::string ropes = m_gamepad ? stick + L( " oder ", " or " ) + triggerName( false ) + "/" + triggerName( true ) : stick;
    if ( discipline == 0 )
    {
        const float record = m_settings.best( "hill", spec.m_name ).m_distance;
        info = "K " + number( spec.m_k, 0 ) + " m  \xC2\xB7  HS " + number( spec.m_hs, 0 ) + " m";
        if ( record > 0.0f ) info += L( "  \xC2\xB7  Schanzenrekord ", "  \xC2\xB7  hill record " ) + number( record, 1 ) + " m";
        help = L( "Anlauf: ", "Inrun: " ) + stick + L( " links/rechts \xE2\x80\x93 Spur halten   \xC2\xB7   Absprung: ", " left/right \xE2\x80\x93 hold the track   \xC2\xB7   take-off: " ) +
               actionKey() +
               ( m_settings.m_takeoffRelease ? L( " halten, an der Kante loslassen   \xC2\xB7   Flug: ", " held, released at the edge   \xC2\xB7   flight: " )
                                             : L( " an der Kante   \xC2\xB7   Flug: ", " at the edge   \xC2\xB7   flight: " ) ) +
               stick +
               L( " zur\xC3\xBC" "ck \xE2\x80\x93 V \xC3\xB6" "ffnen, links/rechts \xE2\x80\x93 gerade halten   \xC2\xB7   Landung: ",
                  " back \xE2\x80\x93 open the V, left/right \xE2\x80\x93 stay level   \xC2\xB7   landing: " ) +
               actionKey() + L( " kurz vor dem Schnee", " just before the snow" );
    }
    else if ( discipline == D_GIANT )
    {
        const CourseS gs = giantSlalomCourse( downhillCourses()[course] );
        info = gs.note();
        const float best = m_settings.best( "giant", gs.key() ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
        help = stick + L( ": lenken   \xC2\xB7   ", ": steer   \xC2\xB7   " ) + tuckKey +
               L( " halten: Hocke   \xC2\xB7   eng um die Tore, abwechselnd links und rechts",
                  " held: tuck   \xC2\xB7   tight round the gates, left and right in turn" );
    }
    else if ( discipline == D_PARTY )
    {
        info = L( "Winterabend: bis zu vier Spieler an einem Ger\xC3\xA4t, f\xC3\xBCnf bis acht kurze Wettk\xC3\xA4mpfe aus allen Sportarten, Punkte, ein Joker pro Kopf",
                  "Winter evening: up to four players on one machine, five to eight short events from all the sports, points, one joker each" );
        help = L( "Reihum auf dem Stuhl: ein Sprung, ein Lauf, ein Curling-End, ein Sprint-Lauf, ein Big-Air-Sprung \xE2\x80\x93 am Ende gewinnt der Abend",
                  "On the hot seat in turn: one jump, one run, one curling end, a sprint heat, a big air run, and at the end the evening has a winner" );
    }
    else if ( discipline == D_SEASON )
    {
        info = std::string( L( "20 Rennen quer durch die Sportarten und Teams (kurze Formen), Weltcuppunkte, eine Gesamtwertung \xC2\xB7 Weltcup-Punkte bisher: ",
                               "20 races across the sports and the teams (short forms), World Cup points, an overall standing \xC2\xB7 World Cup points so far: " ) ) +
               number( m_settings.stat( "wc_points" ), 0 );
        help = L( "Die Punkte schalten Ausr\xC3\xBC" "stungen frei (Men\xC3\xBC: Ausr\xC3\xBC" "stung), der Gesamtsieg das Weltcup-Gold",
                  "The points unlock looks (menu: look), the overall win the World Cup gold" );
    }
    else if ( discipline == D_GAMES )
    {
        if ( m_settings.place( D_GAMES ) == 1 )
        {
            info = L( "Alle 20 Sportarten und vier Team-Formate nacheinander (kurze Formen), Medaillen nach Nationen \xC2\xB7 etwa drei Stunden",
                      "All 20 sports and four team formats in a row (short forms), medals by nation \xC2\xB7 about three hours" );
            help = L( "von Skispringen und Abfahrt \xC3\xBC" "ber Skicross, Biathlon und Eisschnelllauf bis zum Curling-Finale",
                      "from ski jumping and downhill through ski cross, biathlon and speed skating to the curling final" );
        }
        else
        {
            info = L( "Zehn Wettbewerbe nacheinander, Medaillen nach Nationen \xC2\xB7 etwa eine Stunde",
                      "Ten competitions in a row, medals by nation \xC2\xB7 about an hour" );
            help = L( "Skispringen \xC2\xB7 Abfahrt \xC2\xB7 Riesenslalom \xC2\xB7 Biathlon \xC2\xB7 Bob \xC2\xB7 Skeleton \xC2\xB7 Curling \xC2\xB7 Langlauf-Sprint \xC2\xB7 Big Air \xC2\xB7 Halfpipe",
                      "Ski jumping \xC2\xB7 downhill \xC2\xB7 giant slalom \xC2\xB7 biathlon \xC2\xB7 bobsleigh \xC2\xB7 skeleton \xC2\xB7 curling \xC2\xB7 cross-country sprint \xC2\xB7 big air \xC2\xB7 halfpipe" );
        }
    }
    else if ( discipline == D_BIATHLON )
    {
        info = biathlonPlace( course ).note();
        const float best = m_settings.best( "biathlon", biathlonPlace( course ).m_name ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
        help = stick + L( " links/rechts im Takt des Rings   \xC2\xB7   am Schie\xC3\x9F" "stand: ", " left/right as the ring closes   \xC2\xB7   at the range: " ) +
               actionKey() + L( ": Schuss, wenn sich der Ring schlie\xC3\x9Ft, ", ": fire as the ring closes, " ) + secondName( m_gamepad, m_settings ) + L( ": Luft anhalten", ": hold your breath" ) +
               ( m_gamepad ? ", " + triggerName( true ) + L( " halb: Luft anhalten, ganz: Schuss", " half: hold your breath, through: fire" ) : std::string() );
    }
    else if ( discipline == D_LUGE )
    {
        // (The places after the tracks: the doubles on the same track.)
        const int  t = course % static_cast<int>( bobTracks().size() );
        const bool two = course >= static_cast<int>( bobTracks().size() );
        info = ( two ? std::string( L( "Doppelsitzer: zwei auf einem Schlitten \xC2\xB7 ", "Doubles: two on one sled \xC2\xB7 " ) ) : std::string() ) +
               bobTracks()[t].note() + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
        const float best = m_settings.best( two ? "luge2" : "luge", bobTracks()[t].key() ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
        help = actionKey() + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: paddeln und vor jeder Kurve   \xC2\xB7   ",
                                " tap as the ring closes: paddle and before each curve   \xC2\xB7   " ) +
               ropes + L( " lenkt zus\xC3\xA4tzlich", " steers on top" );
    }
    else if ( discipline == D_SKELETON )
    {
        info = std::string( bobTracks()[course].note() ) + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
        const float best = m_settings.best( "skeleton", bobTracks()[course].key() ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
        help = actionKey() + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: anlaufen und vor jeder Kurve   \xC2\xB7   ",
                                " tap as the ring closes: sprint and before each curve   \xC2\xB7   " ) +
               ropes + L( " lenkt zus\xC3\xA4tzlich", " steers on top" );
    }
    else if ( discipline == D_DOWNHILL )
    {
        info = downhillCourses()[course].note();
        const float best = m_settings.best( "downhill", downhillCourses()[course].key() ).m_time;
        if ( best > 0.0f ) info += L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) + raceTime( best );
        help = stick + L( ": lenken   \xC2\xB7   ", ": steer   \xC2\xB7   " ) + tuckKey + L( " halten: Hocke   \xC2\xB7   ", " held: tuck   \xC2\xB7   " ) +
               ( m_gamepad ? triggerName( false ) + L( " oder ", " or " ) : std::string() ) + stick +
               L( " zur\xC3\xBC" "ck: bremsen   \xC2\xB7   durch alle Tore", " back: brake   \xC2\xB7   through every gate" );
    }
    else if ( discipline == 2 )
    {
        // (The places after the tracks: the monobob on the same track.)
        const int  t = course % static_cast<int>( bobTracks().size() );
        const bool mono = course >= static_cast<int>( bobTracks().size() );
        info = ( mono ? std::string( L( "Monobob: allein anschieben und lenken \xC2\xB7 ", "Monobob: push alone and steer \xC2\xB7 " ) ) : std::string() ) +
               bobTracks()[t].note() + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
        const float best = m_settings.best( mono ? "monobob" : "bob", bobTracks()[t].key() ).m_time;
        if ( best > 0.0f ) info += L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) + raceTime( best );
        help = actionKey() + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: anschieben und vor jeder Kurve   \xC2\xB7   ",
                                " tap as the ring closes: push and before each curve   \xC2\xB7   " ) +
               ropes + L( " lenkt zus\xC3\xA4tzlich", " steers on top" );
    }
    else if ( discipline == 3 )
    {
        info = curlingVenues()[course].note() + " \xC2\xB7 " + std::to_string( m_settings.m_curlEnds ) +
               ( m_settings.m_players > 1 ? L( " Ends zu zweit", " ends, two players" ) : L( " Ends gegen den Computer", " ends against the computer" ) );
        if ( m_settings.m_curlGames > 0 )
            info += "  \xC2\xB7  " + std::to_string( m_settings.m_curlWins ) + L( " Siege in ", " wins in " ) + std::to_string( m_settings.m_curlGames ) +
                    L( " Spielen", " games" );
        help = stick + L( " links/rechts: Schuss des Skips w\xC3\xA4hlen   \xC2\xB7   ", " left/right: choose the skip's shot   \xC2\xB7   " ) + actionKey() +
               L( ": best\xC3\xA4tigen, dann tippen, wenn sich der Ring schlie\xC3\x9Ft (Gewicht)   \xC2\xB7   ", ": confirm, then tap as the ring closes (weight)   \xC2\xB7   " ) + actionKey() +
               L( " halten: wischen, wenn der Skip ruft", " held: sweep when the skip calls" );
    }
    // The disciplines in their own files: their own lines.
    if ( const SportInfoS *sport = sportInfo( discipline ) )
    {
        if ( sport->m_info ) info = sport->m_info( m_settings, course );
        if ( sport->m_help ) help = sport->m_help( m_gamepad, m_settings );
    }
}

void Game::drawTitle()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    DrawRectangleGradientV( 0, 0, static_cast<int>( w ), static_cast<int>( h * 0.45f ), { 8, 16, 32, 150 },
                            { 8, 16, 32, 0 } );
    // The name: COLD in ice white, GOLD in gold, centred together.
    const float title = 110 * s, gap = title * 0.28f;
    const float cold = m_ui.width( "COLD", title ), gold = m_ui.width( "GOLD", title );
    const float left = w * 0.5f - ( cold + gap + gold ) * 0.5f;
    m_ui.text( "COLD", left, 54 * s, title, { 214, 236, 255, 255 } );
    m_ui.text( "GOLD", left + cold + gap, 54 * s, title, { 255, 200, 64, 255 } );
    const int discipline = m_settings.m_discipline;
    m_ui.text( m_ghostPage       ? L( "Geister austauschen", "Share ghosts" )
               : m_menuPage == 1 ? L( "Optionen", "Options" )
               : m_menuPage == 2 ? L( "Tastenbelegung", "Key bindings" )
               : m_menuPage == 3 ? L( "Erfolge", "Achievements" )
               : m_menuPage == 4 ? L( "Statistik", "Statistics" )
               : m_menuPage == 5 ? L( "Gamepad-Belegung", "Gamepad bindings" )
                                 : L( "Wintersport", "Winter sports" ),
               w * 0.5f, 166 * s, 34 * s, Accent, AlignE::CENTER );
    if ( m_menuPage == 3 )
    {
        drawAchievements();
        return;
    }
    if ( m_menuPage == 4 )
    {
        drawStats();
        return;
    }
    if ( m_ghostPage )
    {
        drawGhostPage();
        return;
    }

    const HillSpecS       &spec = m_hill.spec();
    const int course = discipline == D_JUMP ? 0 : std::clamp( placeChoice(), 0, placeCount() - 1 );
    const std::vector<int> items = titleItems();
    const int              count = static_cast<int>( items.size() );
    const float            top = h * 0.36f;
    // Long pages (the options) in two columns, one next to the other, so that the lines stay readable.
    const int              cols = count > 15 ? 2 : 1;
    const int              rows = ( count + cols - 1 ) / cols;
    const float            step = std::min( 48 * s, ( h - 120 * s - top ) / static_cast<float>( rows ) );   // long pages closer
    const float            panelW = cols == 2 ? std::min( 1200 * s, w - 30 * s ) : 660 * s;
    const float            colW = panelW / static_cast<float>( cols );
    m_ui.panel( { w * 0.5f - panelW * 0.5f, top - 16 * s, panelW, rows * step + 26 * s }, Glass );
    for ( int i = 0; i < count; ++i )
    {
        const bool  sel = i == m_menuItem;
        const float y = top + static_cast<float>( i % rows ) * step;
        const float cx = w * 0.5f + ( static_cast<float>( i / rows ) - 0.5f * static_cast<float>( cols - 1 ) ) * colW;
        std::string label;
        bool        cycles = true;
        switch ( items[i] )
        {
        case ITEM_DISCIPLINE: label = std::string( L( "Disziplin:  ", "Discipline:  " ) ) + disciplineName( discipline ); break;
        case ITEM_TRAINING:
            // Ski jumping: free jumps or a drill (left/right); bobsleigh and biathlon: their drill.
            if ( discipline == D_JUMP )
                label = std::string( L( "Training: ", "Training: " ) ) + " \xE2\x80\xB9 " +
                        ( m_drillPick == 1   ? std::string( L( "Absprung ", "take-off " ) ) + "\xC3\x97" "10"
                          : m_drillPick == 2 ? std::string( L( "Landung ", "landing " ) ) + "\xC3\x97" "10"
                                             : std::string( L( "freie Spr\xC3\xBCnge", "free jumps" ) ) ) +
                        " \xE2\x80\xBA";
            else
                label = std::string( L( "Training: ", "Training: " ) ) + " " + drillWord( discipline ) + "\xC3\x97" "10";
            cycles = false;
            break;
        case ITEM_COMPETITION:
            label = L( "Wettkampf (2 Durchg\xC3\xA4nge)", "Competition (2 rounds)" );
            cycles = false;
            break;
        case ITEM_TOUR:
            label = L( "Tournee (4 Schanzen)", "Tour (4 hills)" );
            cycles = false;
            break;
        case ITEM_TEAM:
            label = std::string( L( "Teamspringen:  ", "Team event:  " ) ) +
                    ( m_settings.m_teamAll ? L( "\xE2\x80\xB9 alle vier selbst \xE2\x80\xBA", "\xE2\x80\xB9 you jump all four \xE2\x80\xBA" )
                                           : L( "\xE2\x80\xB9 einer selbst \xE2\x80\xBA", "\xE2\x80\xB9 you jump one \xE2\x80\xBA" ) );
            cycles = false;
            break;
        case ITEM_NORDIC:
            label = L( "Nordische Kombination (Sprung + Langlauf)", "Nordic combined (jump + cross-country)" );
            cycles = false;
            break;
        case ITEM_DESIGN:
        {
            // The look, how many are unlocked, what the next one needs.
            int open = 0, nextAt = -1;
            for ( int d = 0; d < DesignCount; ++d )
            {
                if ( designUnlocked( d ) )
                    ++open;
                else if ( !design( d ).m_winner && design( d ).m_points < GoalLookPoints && ( nextAt < 0 || design( d ).m_points < nextAt ) )
                    nextAt = design( d ).m_points;
            }
            label = std::string( L( "Ausr\xC3\xBCstung:  ", "Look:  " ) ) + L( design( m_settings.m_design ).m_name, design( m_settings.m_design ).m_nameEn ) +
                    "  (" + std::to_string( open ) + "/" + std::to_string( DesignCount ) +
                    ( nextAt > 0 ? std::string( L( ", n\xC3\xA4" "chste ab ", ", next at " ) ) + std::to_string( nextAt ) + L( " WC-Punkten", " WC points" ) : std::string() ) + ")";
            break;
        }
        case ITEM_DAILY:
        {
            if ( discipline != D_JUMP )
            {
                // Today's place in this discipline and how far the day has come.
                const int date = todayDate();
                const int tries = static_cast<int>( m_settings.stat( dailySportKey( date, discipline, "tries" ) ) );
                const int best = static_cast<int>( m_settings.stat( dailySportKey( date, discipline, "place" ) ) );
                const int field = static_cast<int>( m_settings.stat( dailySportKey( date, discipline, "field" ) ) );
                label = std::string( L( "Tagesaufgabe:  ", "Daily challenge:  " ) ) + placeName( dailySportPlace( date, discipline, placeCount() ) ) + "  \xC2\xB7  " +
                        ( tries >= 3 ? std::string( L( "erledigt, Platz ", "done, place " ) ) + std::to_string( best ) + L( " von ", " of " ) + std::to_string( field )
                                     : std::to_string( tries ) + "/3" );
                cycles = false;
                break;
            }
            // Today's hill and how far the day has come.
            const int   date = todayDate();
            const int   tries = static_cast<int>( m_settings.stat( "daily:" + std::to_string( date ) + ":tries" ) );
            const float best = m_settings.stat( "daily:" + std::to_string( date ) + ":points" );
            label = std::string( L( "Tagesaufgabe:  ", "Daily challenge:  " ) ) + hillSpecs()[dailyHillOf( date )].m_name + "  \xC2\xB7  " +
                    ( tries >= 3 ? std::string( L( "erledigt, ", "done, " ) ) + number( best, 1 ) + L( " P.", " pts" )
                                 : std::to_string( tries ) + "/3" );
            cycles = false;
            break;
        }
        case ITEM_COURSE:
            if ( discipline == D_GAMES )
                label = std::string( L( "Programm:  ", "Programme:  " ) ) + placeName( course );
            else if ( const SportInfoS *sport = sportInfo( discipline ) )
                label = std::string( L( sport->m_placeDe, sport->m_placeEn ) ) + ":  " + placeName( course );
            else
                label = std::string( discipline == D_DOWNHILL || discipline == D_GIANT ? L( "Piste:  ", "Course:  " )
                                                                                         : L( "Bahn:  ", "Track:  " ) ) +
                        placeName( course );
            break;
        case ITEM_HILL: label = L( "Schanze:  ", "Hill:  " ) + hillTitle( spec ); break;
        case ITEM_DIFFICULTY:
            label = std::string( L( "Schwierigkeit:  ", "Difficulty:  " ) ) + difficultyName( m_settings.m_difficulty );
            break;
        case ITEM_GENDER:
            label = discipline == 0 ? std::string( L( "Springer:  ", "Jumper:  " ) ) +
                                          ( m_settings.m_female ? L( "Springerin", "woman" ) : L( "Springer", "man" ) )
                                    : std::string( L( "Athlet:  ", "Athlete:  " ) ) +
                                          ( m_settings.m_female ? L( "Frau", "woman" ) : L( "Mann", "man" ) );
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
        case ITEM_SCORING:
            label = std::string( L( "Wertung:  ", "Scoring:  " ) ) +
                    ( m_settings.m_eisScoring == 0 ? L( "offiziell (1 Punkt je Stock, h\xC3\xB6" "chstens 4)", "official (1 point a stock, four at most)" )
                                                   : L( "klassisch (3 + 2 je Stock, bis 9)", "classic (3 + 2 a stock, up to 9)" ) );
            break;
        case ITEM_SLEDSTEER:
            label = std::string( L( "Steuerung:  ", "Steering:  " ) ) +
                    ( m_settings.m_sledSteer == 0 ? L( "Stick (lenken)", "stick (steer)" ) : L( "Takt (Tipp vor jeder Kurve)", "rhythm (a tap before each curve)" ) );
            break;
        case ITEM_ENDS: label = std::string( L( "Ends:  ", "Ends:  " ) ) + std::to_string( m_settings.m_curlEnds ); break;
        case ITEM_START:
            label = discipline == D_CAREER ? L( "Karriere: Spielst\xC3\xA4nde", "Career: save slots" ) : discipline == D_PARTY ? L( "Winterabend: einrichten", "Winter evening: set up" ) : L( "Start", "Start" );
            cycles = false;
            break;
        case ITEM_TUTORIAL:
            label = discipline == D_JUMP ? L( "Erste Schritte: Skispringen", "First steps: ski jumping" ) : L( "Erste Schritte", "First steps" );
            cycles = false;
            break;
        case ITEM_TUTORIAL_NORDIC:
            label = L( "Erste Schritte: Nordische Kombination", "First steps: Nordic combined" );
            cycles = false;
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
            label = std::string( L( "Erfolge \xE2\x80\xA6  ", "Achievements \xE2\x80\xA6  " ) ) + std::to_string( m_settings.m_achievements.size() ) +
                    " / " + std::to_string( achievementCount() );
            cycles = false;
            break;
        case ITEM_BACK:
            label = L( "Zur\xC3\xBC" "ck", "Back" );
            cycles = false;
            break;
        case ITEM_STATS:
            label = L( "Statistik \xE2\x80\xA6", "Statistics \xE2\x80\xA6" );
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
            if ( items[i] >= ITEM_PAD_FIRST )
            {
                // A gamepad binding: the action and its button (or the request for a new one).
                static const char *const pads[PA_COUNT][2] = {
                    { "Aktion (Start, Absprung, Schuss \xE2\x80\xA6)", "Action (start, take-off, fire \xE2\x80\xA6)" },
                    { "Zweite Taste (Luft anhalten)", "Second button (hold breath)" }, { "Ansicht wechseln, Zeitlupe", "Change the view, replay" },
                    { "Pause", "Pause" }, { "Zur\xC3\xBC" "ck, Men\xC3\xBC", "Back, menu" } };
                const int a = std::clamp( items[i] - ITEM_PAD_FIRST, 0, PA_COUNT - 1 );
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
            const int a = std::clamp( items[i] - ITEM_KEY_FIRST, 0, KA_COUNT - 1 );
            label = std::string( L( names[a][0], names[a][1] ) ) + ":  " +
                    ( m_keyWait == a ? L( "Taste dr\xC3\xBC" "cken \xE2\x80\xA6", "press a key \xE2\x80\xA6" ) : keyName( m_settings.m_keys[a] ) );
            cycles = false;
            break;
        }
        }
        if ( sel )
            m_ui.panel( { cx - colW * 0.5f + 10 * s, y - 4 * s, colW - 20 * s, std::min( 44 * s, step + 2 * s ) }, { 255, 196, 40, 60 } );
        if ( sel && cycles ) label = "\xE2\x80\xB9  " + label + "  \xE2\x80\xBA";
        // Long pages (the Steam Deck's 800 lines) closer and a little smaller, so the lines do not touch; a label wider
        // than its column shrinks to fit.
        float size = std::min( 30 * s, step * 0.98f );
        const float wide = m_ui.width( label, size );
        if ( wide > colW - 30 * s ) size *= ( colW - 30 * s ) / wide;
        m_ui.text( label, cx, y + ( std::min( 30 * s, step * 0.98f ) - size ) * 0.5f, size, sel ? Accent : Ink, AlignE::CENTER );
    }
    // A discipline's daily challenge: today's tries and the last days beside the menu, while its entry is chosen.
    if ( m_menuPage == 0 && discipline != D_JUMP && m_menuItem >= 0 && m_menuItem < count && items[m_menuItem] == ITEM_DAILY )
    {
        const float x = w * 0.5f + panelW * 0.5f + 14 * s, width = std::min( 360 * s, w - x - 14 * s );
        if ( width > 210 * s )
        {
            const int                              date = todayDate();
            const std::vector<std::array<int, 3>> days = dailyHistory( discipline );
            const int                              shown = std::min( 6, static_cast<int>( days.size() ) );
            const int                              tries = static_cast<int>( m_settings.stat( dailySportKey( date, discipline, "tries" ) ) );
            const float                            gy = top - 16 * s;
            m_ui.panel( { x, gy, width, ( 92 + 28 * shown ) * s }, Glass );
            auto dateText = []( int d ) { return std::to_string( d % 100 ) + "." + std::to_string( d / 100 % 100 ) + "."; };
            m_ui.text( L( "Tagesaufgabe ", "Daily challenge " ) + dateText( date ), x + 14 * s, gy + 8 * s, 24 * s, Accent );
            m_ui.text( tries < 3 ? std::string( L( "Versuch ", "Attempt " ) ) + std::to_string( tries + 1 ) + L( " von 3", " of 3" )
                                 : std::string( L( "drei Versuche \xE2\x80\x93 jetzt au\xC3\x9F" "er Wertung", "three attempts \xE2\x80\x93 now unranked" ) ),
                       x + 14 * s, gy + 38 * s, 19 * s, Ink );
            m_ui.text( L( "gegen das Feld, gleiche Bedingungen f\xC3\xBC" "r alle", "against the field, the same for everybody" ), x + 14 * s, gy + 62 * s, 16 * s, Dim );
            for ( int i = 0; i < shown; ++i )
            {
                const std::array<int, 3> &d = days[i];
                const float               ry = gy + ( 92 + 28 * i ) * s;
                const int                 spot = static_cast<int>( m_settings.stat( dailySportKey( d[0], discipline, "spot" ) ) );
                std::string               where = placeName( std::clamp( spot, 0, std::max( 1, placeCount() ) - 1 ) );
                if ( where.size() > 16 ) where = where.substr( 0, 15 ) + ".";
                m_ui.text( dateText( d[0] ) + "  " + where, x + 14 * s, ry, 18 * s, Dim );
                m_ui.text( std::to_string( d[1] ) + L( ". von ", ". of " ) + std::to_string( d[2] ), x + width - 14 * s, ry, 18 * s, d[1] <= 3 ? Accent : Ink,
                           AlignE::RIGHT );
            }
        }
    }
    std::string info;
    std::string help;
    menuTexts( discipline, discipline == D_JUMP ? m_settings.m_hill : course, info, help );
    const std::string stick = m_gamepad ? "Stick" : L( "Pfeile", "Arrows" );
    // On the day's challenge's entry: what it is.
    if ( m_menuPage == 0 && m_menuItem >= 0 && m_menuItem < count && items[m_menuItem] == ITEM_DAILY && discipline != D_JUMP )
        info = L( "Heute f\xC3\xBCr alle gleich: Ort, Wetter und Starterfeld, ein Rennen, drei Versuche z\xC3\xA4hlen, der beste gilt",
                  "The same for everybody today: place, weather and field, one race, three tries count, the best stands" );
    // On the Nordic combined's entry: the race and its best on this hill.
    if ( m_menuPage == 0 && m_menuItem >= 0 && m_menuItem < count && items[m_menuItem] == ITEM_NORDIC )
    {
        const float best = nordicBest( m_settings, m_settings.m_hill );
        info = std::string( L( "Ein Sprung, dann die Verfolgung \xC3\xBC" "ber 3 \xC3\x97 750 m auf der Loipe der Schanze",
                               "One jump, then the pursuit over 3 \xC3\x97 750 m on the hill's own loop" ) ) +
               ( best > 0.0f ? std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best ) : std::string() );
    }
    // On the tutorial's entry: what it is.
    if ( m_menuPage == 0 && m_menuItem >= 0 && m_menuItem < count && ( items[m_menuItem] == ITEM_TUTORIAL || items[m_menuItem] == ITEM_TUTORIAL_NORDIC ) )
        info = L( "Eine kurze gef\xC3\xBChrte Fahrt: Schritt f\xC3\xBC" "r Schritt, das Spiel wartet auf dich \xC2\xB7 Tab beendet sie jederzeit",
                  "A short guided run: step by step, the game waits for you \xC2\xB7 Tab ends it at any time" );
    // On the training's entry: what it does.
    if ( m_menuPage == 0 && m_menuItem >= 0 && m_menuItem < count && items[m_menuItem] == ITEM_TRAINING )
        info = discipline == D_BOB        ? L( "Zehnmal nur der Start: nach jedem die Startzeit, am Ende Bestwert, Schnitt und Starts im Takt",
                                               "The start ten times: its time after each, then the best, the mean and the starts on the beat" )
               : discipline == D_BIATHLON ? L( "Zehn Schie\xC3\x9F" "einlagen, liegend und stehend im Wechsel: nach jeder die Treffer",
                                               "Ten stages at the range, prone and standing in turn: the hits after each" )
               : discipline == D_SLALOM   ? L( "Zehnmal nur ein Stangenwald aus sechs Toren: jede Kurve im Takt antippen, nach jedem Lauf der Abstand zum Takt",
                                               "Ten times a short section of six gates: tap each turn on the beat, the distance from the beat after each" )
               : discipline == D_SKICROSS ? L( "Zehnmal nur der Start: Zug, zwei Stockst\xC3\xB6\xC3\x9F" "e und Skating auf den Schlag des Starters",
                                               "The start ten times: the pull, two pole pushes and the skating steps on the starter's beat" )
               : discipline == D_SNOWBOARDCROSS ? L( "Zehnmal nur der Start: Zug, dreimal Paddeln und zweimal Pumpen auf den Schlag des Starters",
                                                     "The start ten times: the pull, three paddles and two pumps on the starter's beat" )
               : discipline == D_FIGURESKATING ? L( "Zehnmal im Wechsel ein Sprung (Absprung und Landung am Ring) und eine Pirouette (Takt, Wechsel, Ausfahrt)",
                                                    "Ten times in turn a jump (take-off and landing on the ring) and a spin (rhythm, change, exit)" )
               : discipline == D_AERIALS  ? L( "Zehnmal nur die Landung: ab der Kante das rechte Moment zum \xC3\x96" "ffnen, die Ski parallel zum Hang",
                                               "The landing ten times: from the lip, the right moment to open up, the skis parallel to the slope" )
               : discipline == D_MOGULS   ? L( "Zehnmal die ersten zehn Buckel: Knie hoch am Buckel, strecken in der Mulde \xE2\x80\x93 im Takt",
                                               "Ten times the first ten bumps: knees up the bump, extend in the trough \xE2\x80\x93 on the beat" )
               : discipline == D_SPEEDSKATE ? L( "Zehnmal die ersten 100 m: links und rechts im Takt abdr\xC3\xBC" "cken, nach jedem die Zeit",
                                                 "Ten times the first 100 m: push left and right on the beat, the time after each" )
               : discipline == D_EISSTOCK ? L( "Zehn W\xC3\xBC" "rfe nur mit dem Gewicht: der Stock soll an der Daube liegen, die Daube liegt jedes Mal anders",
                                               "Ten throws with the weight alone: the stock should stop at the Daube, which lies elsewhere each time" )
               : m_drillPick == 1         ? L( "Zehnmal nur der Absprung: kurz vor der Kante los, das Timing z\xC3\xA4hlt",
                                               "The take-off ten times: from just before the edge, the timing counts" )
               : m_drillPick == 2         ? L( "Zehnmal nur die Landung: im Flug \xC3\xBC" "bernehmen, der Telemark z\xC3\xA4hlt",
                                               "The landing ten times: take over in the air, the telemark counts" )
                                          : L( "Links/rechts: Absprung oder Landung zehnmal \xC3\xBC" "ben",
                                               "Left/right: practise the take-off or the landing ten times" );
    if ( m_menuPage == 1 )
    {
        // What the stick's two options do, while one of them is chosen; else the graphics.
        const int chosen = items[std::clamp( m_menuItem, 0, count - 1 )];
        if ( chosen == ITEM_OPT_DEADZONE )
            info = L( "So weit bleibt der linke Stick um die Mitte wirkungslos \xE2\x80\x93 mehr, wenn er von selbst lenkt",
                      "How far the left stick does nothing round the middle \xE2\x80\x93 more if it steers by itself" );
        else if ( chosen == ITEM_OPT_SENSITIVITY )
            info = L( "\xC3\x9C" "ber 100 %: schon kleine Ausschl\xC3\xA4ge wirken stark \xC2\xB7 unter 100 %: feiner um die Mitte \xC2\xB7 Vollausschlag bleibt voll",
                      "Above 100 %: small movements act strongly \xC2\xB7 below 100 %: finer round the middle \xC2\xB7 full deflection stays full" );
        else if ( chosen == ITEM_OPT_FRAMERATE )
        {
            // The Deck's screen runs at 40, 45, 60 or 90 Hz (quick settings): a rate the screen's divides evenly is shown
            // evenly, any other one is paced by the clock alone.
            const int hz = screenRefreshHz();
            info = L( "Steam Deck: 40, 45, 60 oder 90 \xC2\xB7 wie der Bildschirmtakt ist am gleichm\xC3\xA4\xC3\x9F" "igsten, weniger spart Akku",
                      "Steam Deck: 40, 45, 60 or 90 \xC2\xB7 like the screen's rate is the most even, less saves battery" );
            if ( hz > 0 )
                info += std::string( "  \xC2\xB7  " ) + L( "Bildschirm: ", "screen: " ) + std::to_string( hz ) + " Hz" +
                        ( capFitsScreen( m_settings.m_frameCap, hz ) ? "" : L( " (passt nicht: ohne Bildschirmtakt)", " (does not divide it: no screen sync)" ) );
        }
        else if ( chosen == ITEM_OPT_HUDSCALE )
            info = L( "Anzeigen im Spiel (Zeit, Ring, Tafeln) kleiner oder gr\xC3\xB6\xC3\x9F" "er \xE2\x80\x93 hier im Men\xC3\xBC \xC3\xA4ndert sich kaum etwas, damit alles Platz hat",
                      "The displays in the game (time, ring, boards) smaller or larger \xE2\x80\x93 the menus hardly change, so that everything fits" );
        else if ( chosen == ITEM_OPT_ASSIST )
            info = L( "Nebenhandlungen \xC3\xBC" "bernimmt das Spiel: auf Einsteiger von selbst (z. B. die Kufe im Ziel), immer oder nie",
                      "The game does the secondary actions: on beginner by itself (e.g. the lunge at the line), always, or never" );
        else if ( chosen == ITEM_OPT_TAKEOFF )
            info = L( "Skispringen \xC2\xB7 Loslassen: im Anlauf halten (tiefe Hocke), an der Kante loslassen \xE2\x80\x93 gleiches Timing",
                      "Ski jumping \xC2\xB7 release: hold it in the inrun (a deep tuck), let go at the edge \xE2\x80\x93 the same timing" );
        else if ( chosen == ITEM_OPT_RECAP )
            info = L( "Nach einem Wettkampf aus dem Men\xC3\xBC seine besten Momente in Standbildern \xE2\x80\x93 jede Taste \xC3\xBC" "berspringt",
                      "After an event from the menu its best moments as stills \xE2\x80\x93 any button skips them" );
        else
            info = L( "Grafik niedrig: ohne Schattenkarte und Nachbearbeitung \xC2\xB7 hoch l\xC3\xA4uft auch auf dem Steam Deck",
                      "Low graphics: no shadow map, no post-processing \xC2\xB7 high runs on the Steam Deck too" );
        help = stick + L( ": \xC3\xA4ndern   \xC2\xB7   ", ": change   \xC2\xB7   " ) + backKey() + L( ": zur\xC3\xBC" "ck", ": back" );
    }
    else if ( m_menuPage == 2 )
    {
        info = L( "Die Pfeiltasten und Enter gehen immer; das Gamepad hat seine eigene Seite (Gamepad-Belegung)",
                  "The arrow keys and Enter always work; the gamepad has its own page (gamepad bindings)" );
        help = m_keyWait >= 0 ? std::string( L( "Neue Taste dr\xC3\xBC" "cken   \xC2\xB7   Esc: abbrechen", "Press the new key   \xC2\xB7   Esc: cancel" ) )
                              : actionKey() + L( ": neue Taste   \xC2\xB7   ", ": new key   \xC2\xB7   " ) + backKey() + L( ": zur\xC3\xBC" "ck", ": back" );
    }
    else if ( m_menuPage == 5 )
    {
        // The kind of pad found (its buttons' names), and what stays fixed.
        info = std::string( m_gamepad ? std::string( L( "Erkannt: ", "Detected: " ) ) + padStyleName()
                                      : std::string( L( "Kein Gamepad verbunden", "No gamepad connected" ) ) ) +
               L( "  \xC2\xB7  Stick, Steuerkreuz und Trigger bleiben fest belegt", "  \xC2\xB7  stick, d-pad and triggers stay as they are" );
        help = m_padWait >= 0 ? std::string( L( "Knopf am Gamepad dr\xC3\xBC" "cken   \xC2\xB7   Esc oder Steuerkreuz: abbrechen",
                                                "Press a gamepad button   \xC2\xB7   Esc or d-pad: cancel" ) )
                              : actionKey() + L( ": neuer Knopf   \xC2\xB7   ", ": new button   \xC2\xB7   " ) + backKey() + L( ": zur\xC3\xBC" "ck", ": back" );
    }
    // The version in the corner (from CMake's project version: one place to change it).
    m_ui.text( std::string( "v" ) + gameVersion(), w - 16 * s, 14 * s, 17 * s, { 200, 210, 225, 230 }, AlignE::RIGHT );
    // On the Steam Deck, on the options page: how long the battery lasts at the present drain (nothing elsewhere).
    if ( m_menuPage == 1 && m_battery.known() )
        m_ui.text( m_battery.text(), w - 16 * s, 36 * s, 17 * s, { 200, 225, 205, 230 }, AlignE::RIGHT );
    // The two lines under the menu shrink to the screen's width when they are longer.
    auto fitted = [&]( const std::string &text, float size ) { return std::min( size, size * ( w - 40 * s ) / std::max( m_ui.width( text, size ), 1.0f ) ); };
    m_ui.text( info, w * 0.5f, top + rows * step + 22 * s, fitted( info, 24 * s ), Dim, AlignE::CENTER );
    m_ui.text( help, w * 0.5f, h - 46 * s, fitted( help, 19 * s ), Dim, AlignE::CENTER );
    if ( m_placePick ) drawPlacePick();
    if ( m_tutorOffer >= 0 ) drawTutorOffer();
}

void Game::drawPlacePick()
{
    // All places of the discipline in a scrolling list: number, name, resort and nation, the line on the place (length,
    // key fact, best). Up and down choose, left and right turn a page, Enter takes it, Esc leaves.
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const int   discipline = m_settings.m_discipline;
    const SportInfoS *info = sportInfo( discipline );
    // Speed skating and short track: a venue per row, its distance chosen on the row with left and right.
    const int   sub = info && info->m_placeSub > 1 && info->m_placeVenue && info->m_placeSubName ? info->m_placeSub : 1;
    const int   n = std::max( 1, pickerPlaces() / sub );
    const int   cursorRow = m_placeCursor / sub, subAt = m_placeCursor % sub;
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 4, 8, 16, 240 } );
    const float pw = std::min( 1200 * s, w - 24 * s ), px = w * 0.5f - pw * 0.5f, py = 74 * s, ph = h - py - 62 * s;
    m_ui.panel( { px, py, pw, ph }, { 10, 18, 34, 240 } );
    const char *kind = info ? L( info->m_placeDe, info->m_placeEn )
                       : discipline == D_JUMP ? L( "Schanze", "Hill" )
                       : discipline == D_DOWNHILL || discipline == D_GIANT ? L( "Piste", "Course" )
                       : discipline == D_CURLING ? L( "Halle", "Venue" )
                       : discipline == D_BIATHLON ? L( "Stadion", "Stadium" )
                                                : L( "Bahn", "Track" );
    m_ui.text( std::string( disciplineName( discipline ) ) + "  \xC2\xB7  " + kind + " " + L( "w\xC3\xA4hlen", "choice" ) + "  (" + std::to_string( n ) + ")",
               w * 0.5f, py + 10 * s, 28 * s, Accent, AlignE::CENTER );
    const bool  alpineList = discipline == D_DOWNHILL || discipline == D_GIANT;   // the old disciplines: no registry entry
    const bool  sledList = discipline == D_BOB || discipline == D_SKELETON || discipline == D_LUGE;   // ... nor the sleds
    const bool  resorts = ( info && info->m_placeResort ) || alpineList || sledList || discipline == D_JUMP || discipline == D_BIATHLON ||
                          discipline == D_CURLING;
    const float rowH = 30 * s, head = 52 * s, listTop = py + head + 26 * s;
    const int   rows = std::max( 3, static_cast<int>( ( ph - head - 36 * s ) / rowH ) );
    m_placeScroll = std::clamp( m_placeScroll, 0, std::max( 0, n - rows ) );
    if ( cursorRow < m_placeScroll ) m_placeScroll = cursorRow;
    if ( cursorRow >= m_placeScroll + rows ) m_placeScroll = cursorRow - rows + 1;
    // The columns: number, name, resort, the line on the place.
    const float xNum = px + 22 * s, xName = px + 66 * s, wName = pw * ( resorts ? 0.25f : 0.30f );
    const float xResort = xName + wName + 10 * s, wResort = resorts ? pw * 0.20f : 0.0f;
    const float xSub = xResort + wResort + 10 * s, wSub = sub > 1 ? pw * 0.13f : 0.0f;   // the distance's column
    const float xInfo = xSub + wSub + 10 * s, wInfo = px + pw - 30 * s - xInfo;
    m_ui.text( "#", xNum, listTop - 28 * s, 17 * s, Dim );
    m_ui.text( kind, xName, listTop - 28 * s, 17 * s, Dim );
    if ( resorts ) m_ui.text( L( "Ort", "Resort" ), xResort, listTop - 28 * s, 17 * s, Dim );
    if ( sub > 1 ) m_ui.text( L( "Strecke", "Distance" ), xSub, listTop - 28 * s, 17 * s, Dim );
    m_ui.text( L( "Daten und Bestleistung", "Facts and best" ), xInfo, listTop - 28 * s, 17 * s, Dim );
    auto fit = [&]( const std::string &text, float size, float width ) { return std::min( size, size * width / std::max( m_ui.width( text, size ), 1.0f ) ); };
    const int current = ( discipline == D_JUMP ? m_settings.m_hill : placeChoice() ) / sub;
    for ( int r = 0; r < rows && m_placeScroll + r < n; ++r )
    {
        const int   i = m_placeScroll + r;
        const float y = listTop + static_cast<float>( r ) * rowH;
        const bool  sel = i == cursorRow;
        const int   place = i * sub + subAt;   // the row's place: its venue with the distance chosen
        if ( sel ) m_ui.panel( { px + 10 * s, y - 3 * s, pw - 36 * s, rowH - 2 * s }, { 255, 196, 40, 70 } );
        const std::string name = discipline == D_JUMP ? hillSpecs()[i].m_name : sub > 1 ? info->m_placeVenue( place ) : placeName( i );
        std::string       line, help;
        menuTexts( discipline, place, line, help );
        const std::string resort = alpineList ? downhillPlaceResort( i )
                                   : sledList ? bobPlaceResort( i )
                                   : discipline == D_JUMP ? hillResortColumn( i )
                                   : discipline == D_BIATHLON ? biathlonPlaceResort( i )
                                   : discipline == D_CURLING ? curlingPlaceResort( i )
                                   : resorts ? info->m_placeResort( place ) : std::string();
        const Color       ink = sel ? Accent : Ink;
        m_ui.text( std::to_string( i + 1 ), xNum, y, 20 * s, Dim );
        m_ui.text( name + ( i == current ? "  *" : "" ), xName, y, fit( name, 22 * s, wName ), ink );
        if ( resorts ) m_ui.text( resort, xResort, y, fit( resort, 20 * s, wResort ), Dim );
        if ( sub > 1 )
        {
            const std::string d = info->m_placeSubName( place );
            m_ui.text( sel ? "< " + d + " >" : d, xSub, y, fit( sel ? "< " + d + " >" : d, 20 * s, wSub ), sel ? Accent : Dim );
        }
        m_ui.text( line, xInfo, y, fit( line, 19 * s, wInfo ), sel ? Ink : Dim );
    }
    // The scroll bar.
    if ( n > rows )
    {
        const float bx = px + pw - 16 * s, by = listTop, bh = rowH * static_cast<float>( rows );
        DrawRectangle( static_cast<int>( bx ), static_cast<int>( by ), std::max( 2, static_cast<int>( 4 * s ) ), static_cast<int>( bh ), { 255, 255, 255, 40 } );
        const float knob = std::max( 24 * s, bh * static_cast<float>( rows ) / static_cast<float>( n ) );
        DrawRectangle( static_cast<int>( bx ), static_cast<int>( by + ( bh - knob ) * static_cast<float>( m_placeScroll ) / static_cast<float>( n - rows ) ),
                       std::max( 2, static_cast<int>( 4 * s ) ), static_cast<int>( knob ), Accent );
    }
    m_ui.text( ( sub > 1 ? std::string( L( "Hoch/runter: Bahn  \xC2\xB7  links/rechts: Strecke  \xC2\xB7  ", "Up/down: venue  \xC2\xB7  left/right: distance  \xC2\xB7  " ) )
                       : std::string( L( "Hoch/runter: w\xC3\xA4hlen  \xC2\xB7  links/rechts: eine Seite  \xC2\xB7  ", "Up/down: choose  \xC2\xB7  left/right: a page  \xC2\xB7  " ) ) ) + actionKey() +
                   L( ": \xC3\xBC" "bernehmen  \xC2\xB7  ", ": take it  \xC2\xB7  " ) + backKey() + L( ": zur\xC3\xBC" "ck", ": back" ),
               w * 0.5f, h - 46 * s, 19 * s, Dim, AlignE::CENTER );
}

void Game::drawTutorOffer()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 4, 8, 16, 170 } );
    const float pw = std::min( 640 * s, w - 40 * s ), ph = 250 * s, x = w * 0.5f - pw * 0.5f, y = h * 0.5f - ph * 0.5f;
    m_ui.panel( { x, y, pw, ph }, { 10, 18, 34, 240 } );
    m_ui.text( L( "Erste Schritte?", "First steps?" ), w * 0.5f, y + 22 * s, 38 * s, Accent, AlignE::CENTER );
    m_ui.text( std::string( disciplineName( m_tutorKind >= 0 ? m_tutorKind : m_settings.m_discipline ) ), w * 0.5f, y + 70 * s, 24 * s, Ink, AlignE::CENTER );
    m_ui.text( L( "Eine kurze gef\xC3\xBChrte Fahrt \xE2\x80\x93 das Spiel wartet auf dich.", "A short guided run \xE2\x80\x93 the game waits for you." ),
               w * 0.5f, y + 102 * s, 20 * s, Dim, AlignE::CENTER );
    const char *const names[3] = { L( "Ja", "Yes" ), L( "Sp\xC3\xA4ter", "Later" ), L( "Nie", "Never" ) };
    for ( int i = 0; i < 3; ++i )
    {
        const float bw = 170 * s, bx = w * 0.5f - ( 3 * bw + 2 * 16 * s ) * 0.5f + i * ( bw + 16 * s ), by = y + 150 * s;
        m_ui.panel( { bx, by, bw, 62 * s }, i == m_tutorOffer ? Color{ 255, 196, 40, 90 } : Color{ 255, 255, 255, 22 } );
        m_ui.text( names[i], bx + bw * 0.5f, by + 12 * s, 34 * s, i == m_tutorOffer ? Accent : Ink, AlignE::CENTER );
    }
}
void Game::drawGate()
{
    const float      s = Ui::scale();
    const float      w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const HillSpecS &spec = m_hill.spec();
    m_ui.panel( { 24 * s, 24 * s, 380 * s, 104 * s }, Glass );
    m_ui.text( spec.m_name, 40 * s, 32 * s, 34 * s, Ink );
    m_ui.text( kindName( spec ) + "  \xC2\xB7  K " + number( spec.m_k, 0 ) + "  \xC2\xB7  HS " + number( spec.m_hs, 0 ),
               40 * s, 72 * s, 20 * s, Dim );
    if ( m_settings.m_players > 1 && playerJumps() )
        m_ui.text( Race::humanName( m_jumpHuman, m_settings.m_players ), 390 * s, 36 * s, 24 * s, Accent, AlignE::RIGHT );
    if ( m_inCompetition && m_competition.teams() && playerJumps() )
        for ( const CompetitorS &c : m_competition.field() )
            if ( c.m_human == m_jumpHuman ) m_ui.text( c.m_name + "  \xC2\xB7  GER", 390 * s, 36 * s, 20 * s, Accent, AlignE::RIGHT );
    const float record = m_settings.best( "hill", spec.m_name ).m_distance;
    if ( m_inCompetition )
    {
        const int   place = m_competition.playerPlace( m_jumpHuman );
        std::string line = roundName( m_competition.round() );
        if ( m_competition.round() > 0 ) line += L( "  \xC2\xB7  Platz ", "  \xC2\xB7  place " ) + std::to_string( place );
        m_ui.text( line, 40 * s, 96 * s, 20 * s, Accent );
        if ( m_competition.leaderDistance() > 0.0f )
            m_ui.text( L( "Zu schlagen: ", "To beat: " ) + number( m_competition.leaderDistance(), 1 ) + " m", 40 * s, 136 * s, 24 * s,
                       Good );
    }
    else
        m_ui.text( record > 0.0f ? L( "Rekord ", "Record " ) + number( record, 1 ) + " m" : std::string( L( "noch kein Rekord", "no record yet" ) ), 40 * s, 96 * s, 20 * s,
                   Accent );
    drawWindGauge( w - 120 * s, 24 * s, m_wind.shown() );

    // The day's challenge: the attempt, the day's best and its place, the last days.
    if ( m_daily )
    {
        const float gy = 180 * s;
        const int   tries = static_cast<int>( m_settings.stat( "daily:" + std::to_string( m_dailyDate ) + ":tries" ) );
        const float best = m_settings.stat( "daily:" + std::to_string( m_dailyDate ) + ":points" );
        std::vector<int> days;
        for ( const auto &[key, v] : m_settings.m_stats )
            if ( key.compare( 0, 6, "daily:" ) == 0 && key.size() > 13 && key.compare( 14, 7, ":points" ) == 0 )
                days.push_back( std::atoi( key.substr( 6, 8 ).c_str() ) );
        std::sort( days.begin(), days.end(), std::greater<int>() );
        const int   shown = std::min( 5, static_cast<int>( days.size() ) );
        m_ui.panel( { 24 * s, gy, 380 * s, ( 96 + 26 * shown ) * s }, Glass );
        auto dateText = []( int d ) { return std::to_string( d % 100 ) + "." + std::to_string( d / 100 % 100 ) + "."; };
        m_ui.text( L( "Tagesaufgabe ", "Daily challenge " ) + dateText( m_dailyDate ), 40 * s, gy + 8 * s, 26 * s, Accent );
        m_ui.text( tries < 3 ? std::string( L( "Versuch ", "Attempt " ) ) + std::to_string( tries + 1 ) + L( " von 3", " of 3" )
                             : std::string( L( "drei Versuche gesprungen \xE2\x80\x93 jetzt au\xC3\x9F" "er Wertung", "three attempts made \xE2\x80\x93 now unranked" ) ),
                   40 * s, gy + 40 * s, 20 * s, Ink );
        m_ui.text( best > 0.0f ? std::string( L( "heute bestes: ", "best today: " ) ) + number( best, 1 ) + L( " P.  \xC2\xB7  Platz ", " pts  \xC2\xB7  place " ) +
                                     std::to_string( dailyPlace( best ) ) + L( " von ", " of " ) + std::to_string( m_dailyField.size() + 1 )
                               : std::string( L( "gegen 30 Computerspringer, gleiche Bedingungen", "against 30 computer jumpers, same conditions" ) ),
                   40 * s, gy + 66 * s, 18 * s, Dim );
        for ( int i = 0; i < shown; ++i )
        {
            const int   d = days[i];
            const float p = m_settings.stat( "daily:" + std::to_string( d ) + ":points" );
            const int   place = static_cast<int>( m_settings.stat( "daily:" + std::to_string( d ) + ":place" ) );
            const int   hill = static_cast<int>( m_settings.stat( "daily:" + std::to_string( d ) + ":hill" ) );
            const float y = gy + ( 96 + 26 * i ) * s;
            m_ui.text( dateText( d ) + "  " + hillSpecs()[std::clamp( hill, 0, static_cast<int>( hillSpecs().size() ) - 1 )].m_name, 40 * s, y, 18 * s, Dim );
            m_ui.text( number( p, 1 ) + "  \xC2\xB7  " + std::to_string( place ) + ".", 388 * s, y, 18 * s, place <= 3 ? Accent : Ink, AlignE::RIGHT );
        }
    }

    // The gate, when the player picks it: lower costs speed and brings compensation from 95 % of the hill size on.
    if ( m_settings.m_gateChoice && playerJumps() && !m_daily )
    {
        const float gy = 180 * s;
        m_ui.panel( { 24 * s, gy, 380 * s, 104 * s }, Glass );
        const std::string which = m_gate == 0 ? std::string( L( "Standard", "standard" ) )
                                              : std::to_string( m_gate ) + L( " tiefer", " lower" );
        m_ui.text( L( "Luke:  ", "Gate:  " ) + which, 40 * s, gy + 8 * s, 28 * s, Ink );
        const float bonus = std::round( static_cast<float>( m_gate ) * m_metresPerGate * spec.m_meterValue * 1.2f * 10.0f ) / 10.0f;
        m_ui.text( m_gate == 0 ? std::string( L( "tiefer: weniger Tempo, daf\xC3\xBCr Punkte", "lower: less speed, points for it" ) )
                               : "+" + number( bonus, 1 ) + L( " Punkte ab ", " points from " ) + number( 0.95f * spec.m_hs, 1 ) +
                                     " m (95 % HS)",
                   40 * s, gy + 44 * s, 20 * s, m_gate == 0 ? Dim : Good );
        const std::string keys = m_gamepad ? std::string( L( "Stick vor/zur\xC3\xBC" "ck", "stick forward/back" ) )
                                           : keyName( m_settings.m_keys[KA_UP] ) + "/" + keyName( m_settings.m_keys[KA_DOWN] );
        m_ui.text( keys + L( ": Luke w\xC3\xA4hlen", ": pick the gate" ), 40 * s, gy + 72 * s, 18 * s, Dim );
    }

    // Television: the jumper's lower third (start number, name, nation, place and gap), sliding in and out.
    if ( m_inCompetition && m_stateTime > 0.3f )
    {
        const std::vector<CompetitorS> &field = m_competition.field();
        int                             me = -1;
        for ( size_t i = 0; i < field.size(); ++i )
            if ( field[i].m_human == m_jumpHuman ) me = static_cast<int>( i );
        if ( me >= 0 )
        {
            const CompetitorS &c = field[me];
            std::string        info = c.m_nation.empty() ? std::string() : c.m_nation + "  \xC2\xB7  ";
            info += roundName( m_competition.round() );
            if ( m_competition.round() > 0 )
            {
                const std::vector<int> order = m_competition.standings();
                const float            gap = m_competition.total( order.front() ) - m_competition.total( me );
                info += L( "  \xC2\xB7  Platz ", "  \xC2\xB7  place " ) + std::to_string( m_competition.playerPlace( m_jumpHuman ) );
                if ( gap > 0.05f ) info += "  \xC2\xB7  \xE2\x88\x92" + number( gap, 1 ) + L( " P.", " pts" );
            }
            tvLowerThird( c.m_name, info, std::to_string( me + 1 ) );
        }
    }

    // The start lights.
    const float cx = w * 0.5f, cy = h - 150 * s;
    m_ui.panel( { cx - 150 * s, cy - 44 * s, 300 * s, 128 * s }, Glass );
    DrawCircle( static_cast<int>( cx - 40 * s ), static_cast<int>( cy ), 22 * s,
                m_green ? Color{ 60, 20, 20, 255 } : Bad );
    DrawCircle( static_cast<int>( cx + 40 * s ), static_cast<int>( cy ), 22 * s,
                m_green ? Good : Color{ 20, 50, 30, 255 } );
    if ( m_green )
    {
        const std::string go = playerJumps() ? actionKey() + L( ": Abfahrt", ": go" ) : std::string( L( "Abfahrt", "Go" ) );
        m_ui.text( go + "   (" + std::to_string( m_countdown ) + ")", cx, cy + 34 * s, 28 * s, Ink, AlignE::CENTER );
    }
    else
        m_ui.text( L( "Achtung \xE2\x80\xA6", "Ready \xE2\x80\xA6" ), cx, cy + 34 * s, 28 * s, Dim, AlignE::CENTER );
    if ( playerJumps() && m_settings.m_difficulty == 0 )
        m_ui.text( L( "Tipp: Bei Gegenwind (gr\xC3\xBCn) fliegt es sich weiter \xE2\x80\x93 warte auf eine gute B\xC3\xB6" "e.",
                      "Tip: a head wind (green) carries you further \xE2\x80\x93 wait for a good gust." ),
                   cx, cy - 84 * s, 22 * s, Dim, AlignE::CENTER );
}

void Game::drawJump()
{
    const float        s = Ui::scale();
    const float        w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const DifficultyS &diff = difficulty( m_settings.m_difficulty );
    const PhaseE       phase = m_jumper.phase();
    const float        kmh = m_jumper.speed() * 3.6f;

    if ( phase == PhaseE::INRUN || ( phase == PhaseE::FLIGHT && !m_jumper.tookOff() ) )
    {
        // Balance in the track.
        const float bw = 360 * s, bx = w * 0.5f - bw * 0.5f, by = h - 92 * s;
        m_ui.panel( { bx - 16 * s, by - 46 * s, bw + 32 * s, 86 * s }, Glass );
        m_ui.text( number( kmh, 1 ) + " km/h", w * 0.5f, by - 40 * s, 26 * s, Ink, AlignE::CENTER );
        DrawRectangleRounded( { bx, by, bw, 14 * s }, 0.5f, 6, { 255, 255, 255, 40 } );
        DrawRectangleRounded( { w * 0.5f - bw * 0.12f, by, bw * 0.24f, 14 * s }, 0.5f, 6, alpha( Good, 0.55f ) );
        const float b = m_jumper.balance();
        const float mx = w * 0.5f + b * bw * 0.5f;
        DrawRectangleRounded( { mx - 6 * s, by - 6 * s, 12 * s, 26 * s }, 0.4f, 4,
                              std::fabs( b ) < 0.24f ? Ink : Warn );
        // The take-off ring: it closes round the button's name and is green in the perfect window, as in every sport with
        // a timing: the last second and a bit before the edge and the moment after it (a late jump still counts).
        const float toEdge = phase == PhaseE::INRUN ? m_jumper.timeToEdge() : -m_jumper.phaseTime();
        if ( diff.m_timingAid && toEdge < 1.2f && !m_jumper.takeoffPressed() )
        {
            const CueWindowS cw = takeoffCueWindow( m_settings.m_difficulty );
            CueS             cue;
            cue.m_centre = { w * 0.5f, h * ( m_tutor.active() ? 0.47f : 0.31f ) };
            cue.m_scale = s * 1.7f;
            cue.m_until = toEdge + TakeoffBestOffset;
            cue.m_lead = cw.m_lead;
            cue.m_perfect = cw.m_perfect;
            cue.m_late = cw.m_good;
            m_ui.panel( { cue.m_centre.x - 150 * s, cue.m_centre.y - 84 * s, 300 * s, 168 * s }, alpha( Glass, 0.55f ) );
            drawCue( cue );
            // By releasing the caption says so, bright while the button is held.
            if ( m_jumper.takeoffByRelease() )
                m_ui.text( L( "ABSPRUNG \xE2\x80\x93 LOSLASSEN", "TAKE-OFF \xE2\x80\x93 RELEASE" ), w * 0.5f, cue.m_centre.y - 80 * s, 18 * s,
                           m_jumper.holding() ? Accent : Dim, AlignE::CENTER );
            else
                m_ui.text( L( "ABSPRUNG", "TAKE-OFF" ), w * 0.5f, cue.m_centre.y - 80 * s, 18 * s, Dim, AlignE::CENTER );
            drawCueGlyph( m_ui, cue.m_centre, s * 1.2f, actionKey(), true, 76.0f );
        }
        if ( m_cueTakeoff != CueVerdictE::NONE )
            drawCueVerdict( m_ui, m_cueTakeoff, m_cueTakeoffAge, w * 0.5f, h * ( m_tutor.active() ? 0.40f : 0.24f ), s * 1.3f );
    }
    else if ( phase == PhaseE::FLIGHT )
    {
        // The level gauge rides just above the jumper on the screen, so the eyes stay on the flight (in the helmet
        // view, where he is not in the picture, at the bottom); the marker is the body's tilt, keep it in the green.
        // While he lies well and the V is open it fades back, when he tilts it comes up clearly.
        const float e = m_jumper.tilt();
        const float vo = m_jumper.vOpen();
        const bool  calm = std::fabs( e ) < 0.2f && vo >= 1.0f;
        m_gaugeAlpha = approach( m_gaugeAlpha, calm ? 0.6f : 1.0f, calm ? 1.5f : 8.0f, m_dt );
        const float ga = m_gaugeAlpha;
        const float bw = 220 * s;
        float       cx = w * 0.5f, by = h - 92 * s;
        if ( static_cast<ViewE>( m_settings.m_view ) != ViewE::HELMET )
        {
            const Vector2 p = GetWorldToScreen( jumperCentre() + Vector3{ 0.0f, 1.0f, 0.0f }, jumpView() );
            if ( p.x > 0.0f && p.x < w && p.y > 0.0f && p.y < h )
            {
                cx = clampf( p.x, bw * 0.5f + 90 * s, w - bw * 0.5f - 90 * s );
                by = clampf( p.y - 20 * s, 150 * s, h - 92 * s );
            }
        }
        const float bx = cx - bw * 0.5f;
        m_ui.panel( { bx - 12 * s, by - 30 * s, bw + 24 * s, 56 * s }, alpha( Glass, 0.8f * ga ) );
        m_ui.text( number( kmh, 0 ) + " km/h", cx, by - 27 * s, 18 * s, alpha( Ink, ga ), AlignE::CENTER );
        const float range = 1.4f;
        auto        xOf = [&]( float t ) { return cx + clampf( t / range, -1.0f, 1.0f ) * bw * 0.5f; };
        DrawRectangleRounded( { bx, by, bw, 10 * s }, 0.5f, 6, alpha( { 255, 255, 255, 40 }, ga ) );
        DrawRectangle( static_cast<int>( xOf( -0.5f ) ), static_cast<int>( by ), static_cast<int>( xOf( 0.5f ) - xOf( -0.5f ) ),
                       static_cast<int>( 10 * s ), alpha( Warn, 0.35f * ga ) );
        DrawRectangleRounded( { xOf( -0.2f ), by, xOf( 0.2f ) - xOf( -0.2f ), 10 * s }, 0.5f, 6, alpha( Good, 0.65f * ga ) );
        const Color mc = std::fabs( e ) < 0.2f ? Ink : std::fabs( e ) < 0.5f ? Warn : Bad;
        DrawRectangleRounded( { xOf( e ) - 5 * s, by - 5 * s, 10 * s, 20 * s }, 0.4f, 4, alpha( mc, std::max( ga, 0.75f ) ) );
        // The V beside it: two skis that open as the stick is pulled back.
        const Vector2 tip = { bx + bw + 34 * s, by + 12 * s };
        const float   spread = ( 4.0f + 18.0f * vo ) * DegToRad, len = 30 * s;
        const Color   vc = alpha( vo >= 1.0f ? Good : Ink, ga );
        for ( float side : { -1.0f, 1.0f } )
            DrawLineEx( tip, tip + Vector2{ std::sin( side * spread ) * len, -std::cos( side * spread ) * len }, 4 * s, vc );
        if ( playerJumps() && !guiding() && !m_assist.m_v && vo < 1.0f && m_jumper.airTime() < 1.6f && m_drill != DrillE::TAKEOFF )
        {
            // Until the V is open: what to do, pulsing.
            const float       pulse = 0.65f + 0.35f * std::sin( m_time * 14.0f );
            const std::string how = m_gamepad ? L( "Stick zur\xC3\xBC" "ckziehen", "pull the stick back" )
                                              : keyName( m_settings.m_keys[KA_DOWN] ) + L( " halten", " held" );
            m_ui.text( how + L( ": V-Stil", ": V-style" ), w * 0.5f, h * 0.22f, 40 * s, alpha( Accent, pulse ), AlignE::CENTER );
        }
        drawWindGauge( w - 120 * s - 80 * s, 24 * s, m_wind.headAt( m_jumper.position().x ) );
        // Television: the speed at the edge, for a moment after the take-off.
        if ( m_jumper.tookOff() && m_jumper.airTime() < 2.8f && m_drill == DrillE::NONE )   // a drill's list is there
        {
            const float t = m_jumper.airTime();
            const float a = std::min( smooth01( t / 0.25f ), smooth01( ( 2.8f - t ) / 0.35f ) );
            m_ui.panel( { 24 * s, 24 * s, 230 * s, 70 * s }, alpha( Glass, a ) );
            DrawRectangleRec( { 24 * s, 24 * s, 6 * s, 70 * s }, alpha( Accent, a ) );
            m_ui.text( L( "ANLAUF", "IN-RUN" ), 44 * s, 30 * s, 15 * s, alpha( Dim, a ) );
            m_ui.text( number( m_jumper.report().m_inrunSpeed * 3.6f, 1 ) + " km/h", 44 * s, 50 * s, 32 * s, alpha( Ink, a ) );
        }
        // The telemark's ring (beginners and normal): it closes on the best moment, a little before the snow.
        if ( diff.m_landingAid && !guiding() && !m_jumper.landingPressed() && m_jumper.airTime() > 0.6f && m_drill != DrillE::TAKEOFF )
        {
            const float t = m_jumper.timeToImpact();
            if ( t < 1.1f )
            {
                const CueWindowS cw = landingCueWindow();
                CueS             cue;
                cue.m_centre = { w * 0.5f, h * ( m_tutor.active() ? 0.47f : 0.31f ) };
                cue.m_scale = s * 1.7f;
                cue.m_until = t - LandIdeal;
                cue.m_lead = cw.m_lead;
                cue.m_perfect = cw.m_perfect;
                cue.m_late = cw.m_good;
                m_ui.panel( { cue.m_centre.x - 150 * s, cue.m_centre.y - 84 * s, 300 * s, 168 * s }, alpha( Glass, 0.55f ) );
                drawCue( cue );
                m_ui.text( L( "TELEMARK", "TELEMARK" ), w * 0.5f, cue.m_centre.y - 80 * s, 18 * s, Dim, AlignE::CENTER );
                drawCueGlyph( m_ui, cue.m_centre, s * 1.2f, actionKey(), true, 76.0f );
                if ( m_assist.m_land )
                    m_ui.text( L( "sonst setzt ihn das Spiel", "or the game sets it" ), w * 0.5f, cue.m_centre.y + 60 * s, 16 * s, Dim, AlignE::CENTER );
            }
        }
        if ( m_cueLand != CueVerdictE::NONE && m_jumper.phase() == PhaseE::FLIGHT )
            drawCueVerdict( m_ui, m_cueLand, m_cueLandAge, w * 0.5f, h * ( m_tutor.active() ? 0.40f : 0.24f ), s * 1.3f );
    }
    else
    {
        // Landed: the distance.
        const JumpReportS &r = m_jumper.report();
        const bool         fall = r.m_landing == LandingE::FALL;
        const float        a = smooth01( m_jumper.phaseTime() / 0.25f );
        m_ui.panel( { w * 0.5f - 170 * s, 40 * s, 340 * s, fall ? 116 * s : 148 * s }, alpha( Glass, a ) );
        if ( !fall )
        {
            // Television: against the green line (the leader, the hill record or the K point).
            static const char *const LineDe[3] = { "K-Punkt", "Rekord", "F\xC3\xBChrung" }, *const LineEn[3] = { "K point", "record", "leader" };
            const float gap = r.m_distance - m_target;
            m_ui.text( ( gap >= 0.0f ? "+" : "\xE2\x88\x92" ) + number( std::fabs( gap ), 1 ) + " m  " + L( "zu ", "to " ) +
                           L( LineDe[m_targetKind], LineEn[m_targetKind] ) + " (" + number( m_target, 1 ) + " m)",
                       w * 0.5f, 150 * s, 20 * s, alpha( gap >= 0.0f ? Good : Dim, a ), AlignE::CENTER );
        }
        m_ui.text( number( r.m_distance, 1 ) + " m", w * 0.5f, 46 * s, 70 * s,
                   alpha( fall                       ? Bad
                          : r.m_distance >= m_target ? Good
                                                     : Ink,
                          a ),
                   AlignE::CENTER );
        m_ui.text( landingWords( r ), w * 0.5f, 122 * s, 24 * s, alpha( Dim, a ), AlignE::CENTER );
        if ( m_cueLand != CueVerdictE::NONE && !fall ) drawCueVerdict( m_ui, m_cueLand, m_cueLandAge, w * 0.5f, 222 * s, s * 1.2f );
    }

    if ( m_drill != DrillE::NONE ) drawDrill();
    // The guided jump: what to do now, over everything.
    drawGuidePanel( guideText() );
}

std::string Game::drillName() const
{
    return std::string( m_drill == DrillE::LANDING ? L( "Landung ", "Landing " ) : L( "Absprung ", "Take-off " ) ) + "\xC3\x97" "10";
}

std::string Game::drillWords( const JumpReportS &r ) const
{
    if ( m_drill == DrillE::TAKEOFF )
    {
        // The verdict and how far off the best moment (negative: early).
        const std::string off = "  \xC2\xB7  " + number( r.m_takeoffOffset - TakeoffBestOffset, 2, true ) + " s";
        switch ( r.m_takeoff )
        {
        case TakeoffE::PERFECT: return L( "perfekt", "perfect" ) + off;
        case TakeoffE::GOOD_EARLY: return L( "knapp zu fr\xC3\xBC" "h", "a touch early" ) + off;
        case TakeoffE::GOOD_LATE: return L( "knapp zu sp\xC3\xA4t", "a touch late" ) + off;
        case TakeoffE::EARLY: return L( "zu fr\xC3\xBC" "h", "too early" ) + off;
        case TakeoffE::LATE: return L( "zu sp\xC3\xA4t", "too late" ) + off;
        default: return L( "verpasst \xE2\x80\x93 nicht abgesprungen", "missed \xE2\x80\x93 no take-off" );
        }
    }
    // The landing and how long before the snow the telemark was set.
    const std::string lead = r.m_landingLead >= 0.0f ? "  \xC2\xB7  " + number( r.m_landingLead, 2 ) + L( " s vorher", " s before" ) : std::string();
    if ( cleanTelemark( r ) ) return L( "sauberer Telemark", "clean telemark" ) + lead;
    switch ( r.m_landing )
    {
    case LandingE::TELEMARK:
        return ( r.m_landingLead < CleanTelemarkLate ? L( "Telemark, knapp", "telemark, late" ) : L( "Telemark, etwas fr\xC3\xBC" "h", "telemark, a little early" ) ) +
               lead;
    case LandingE::EARLY_TELEMARK: return L( "Telemark zu fr\xC3\xBC" "h", "telemark too early" ) + lead;
    case LandingE::TWO_FOOTED: return L( "beidbeinig", "two-footed" ) + lead;
    case LandingE::UNCLEAN: return L( "ohne Landehaltung", "no landing position" ) + lead;
    case LandingE::FALL: return L( "Sturz", "fall" ) + lead;
    default: return "\xE2\x80\x93";
    }
}

void Game::drawDrill()
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const bool judged = m_drillShown >= 0.0f && m_drillSeries.count() > 0;
    drawDrillList( m_ui, 24 * s, 24 * s, 380 * s, L( "Training: ", "Training: " ) + drillName(), m_drillSeries, judged );
    if ( judged )
    {
        // The verdict just made, big above the jumper, until the next try.
        const DrillTryS &t = m_drillSeries.tries().back();
        m_ui.text( t.m_text, w * 0.5f, h * 0.22f, 40 * s, alpha( drillColor( t ), smooth01( m_drillShown / 0.2f ) ), AlignE::CENTER );
        return;
    }
    // What to do, above the gauge.
    std::string hint;
    if ( m_drill == DrillE::LANDING )
        hint = actionKey() + L( " kurz vor dem Schnee: Telemark", " just before the snow: telemark" );
    else if ( m_jumper.takeoffByRelease() )
        hint = actionKey() + L( " halten, an der Kante loslassen", " held, released at the edge" );
    else
        hint = actionKey() + L( " an der Kante: Absprung", " at the edge: take-off" );
    m_ui.text( hint, w * 0.5f, h - 176 * s, 24 * s, Ink, AlignE::CENTER );
}

void Game::drawDrillEnd()
{
    const DrillSeries &d = m_drillSeries;
    if ( d.count() == 0 ) return;
    const bool        takeoff = m_drill == DrillE::TAKEOFF;
    const DrillTryS  &top = d.tries()[d.best( true )];
    // The take-off off its best moment, the telemark off the middle of its clean window.
    const std::string ideal = number( 0.5f * ( CleanTelemarkLate + CleanTelemarkEarly ), 2 );
    const std::string mean = std::string( L( "Im Schnitt ", "On average " ) ) + number( d.mean(), 2 ) +
                             ( takeoff ? std::string( L( " s neben dem besten Moment", " s off the best moment" ) )
                                       : L( " s neben dem Ideal (", " s off the ideal (" ) + ideal + L( " s vor dem Schnee)", " s before the snow)" ) );
    const std::string perfect = std::string( takeoff ? L( "Perfekte Abspr\xC3\xBCnge: ", "Perfect take-offs: " ) : L( "Saubere Telemarks: ", "Clean telemarks: " ) ) +
                                std::to_string( d.perfect() ) + L( " von ", " of " ) + std::to_string( DrillTries );
    const std::string keys = actionKey() + L( ": neue Serie    ", ": new series    " ) + backKey() + L( ": Men\xC3\xBC", ": menu" );
    drawDrillSummary( m_ui, L( "Training: ", "Training: " ) + drillName(), d, std::string( L( "Bester Versuch: ", "Best try: " ) ) + top.m_text, mean, perfect,
                      keys );
}

void Game::drawGuidePanel( const std::string &text, float height )
{
    if ( text.empty() ) return;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    float       gs = 34 * s;
    if ( m_ui.width( text, gs ) > w - 120 * s ) gs *= ( w - 120 * s ) / m_ui.width( text, gs );   // long hints smaller
    const float gw = m_ui.width( text, gs ) + 48 * s, gy = h * height;
    m_ui.panel( { w * 0.5f - gw * 0.5f, gy - 34 * s, gw, gs + 50 * s }, { 10, 18, 34, 200 } );
    m_ui.text( L( "ANLEITUNG", "GUIDE" ), w * 0.5f, gy - 28 * s, 15 * s, Dim, AlignE::CENTER );
    m_ui.text( text, w * 0.5f, gy - 8 * s, gs, Accent, AlignE::CENTER );
}

void Game::drawResult()
{
    if ( m_drill != DrillE::NONE )
    {
        drawDrillEnd();
        return;
    }
    if ( m_replay )
    {
        drawReplayBadge( m_ui, actionKey() + L( ": zur\xC3\xBC" "ck", ": back" ) + "    " + cameraName( m_gamepad, m_settings ) + L( ": Kamera", ": camera" ) );
        return;
    }
    if ( m_tour && m_inCompetition && m_competition.finished() )
    {
        // The hill's final standings and the tour's beside them.
        const float s = Ui::scale();
        const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
        const float a = smooth01( m_stateTime / 0.35f );
        drawStandings( 28 * s, 40 * s, a );
        drawTour( w - 28 * s - 460 * s, 40 * s, a );
        const std::string next = m_tourStage + 1 < TourStages
                                     ? actionKey() + L( ": n\xC3\xA4" "chste Schanze: ", ": next hill: " ) + hillSpecs()[TourHills[m_tourStage + 1]].m_name
                                 : ceremonies() ? actionKey() + L( ": Siegerehrung", ": victory ceremony" )
                                                : actionKey() + L( ": zum Men\xC3\xBC", ": to the menu" );
        m_ui.panel( { w * 0.5f - 300 * s, h - 92 * s, 600 * s, 56 * s }, alpha( { 10, 18, 34, 225 }, a ) );
        m_ui.text( next, w * 0.5f, h - 80 * s, 26 * s, alpha( Ink, a ), AlignE::CENTER );
        return;
    }
    const float        s = Ui::scale();
    const float        w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const JumpReportS &r = m_jumper.report();
    const HillSpecS   &spec = m_hill.spec();
    const float        a = smooth01( m_stateTime / 0.35f );
    const float        pw = 560 * s;
    const float        ph = ( 520 + ( m_score.m_gates > 0 ? 34 : 0 ) + ( m_guideEnded ? 34 : 0 ) + ( m_daily ? 34 : 0 ) ) * s;
    const float        px = w - pw - 32 * s, py = h * 0.5f - ph * 0.5f;
    const TvReveal     reveal( &m_score, { px, py, pw, ph } );
    m_ui.panel( { px, py, pw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    float      y = py + 18 * s;
    const bool fall = r.m_landing == LandingE::FALL;
    m_ui.text( number( r.m_distance, 1 ) + " m", px + 24 * s, y, 64 * s, alpha( fall ? Bad : Ink, a ) );
    if ( m_newRecord )
        m_ui.text( L( "SCHANZENREKORD!", "HILL RECORD!" ), px + pw - 24 * s, y + 20 * s, 28 * s,
                   alpha( Accent, a * ( 0.7f + 0.3f * std::sin( m_time * 8.0f ) ) ), AlignE::RIGHT );
    y += 80 * s;

    auto row = [&]( const std::string &l, const std::string &v, Color c )
    {
        m_ui.text( l, px + 24 * s, y, 24 * s, alpha( Dim, a ) );
        m_ui.text( v, px + pw - 24 * s, y, 24 * s, alpha( c, a ), AlignE::RIGHT );
        y += 34 * s;
    };
    row( L( "Weite", "Distance" ), number( m_score.m_distancePoints, 1 ), Ink );
    // The judges: the highest and the lowest struck.
    m_ui.text( L( "Haltung", "Style" ), px + 24 * s, y, 24 * s, alpha( Dim, a ) );
    float jx = px + 170 * s;
    for ( int j = 0; j < JudgeCount; ++j )
    {
        const bool  struck = j == m_score.m_struckHigh || j == m_score.m_struckLow;
        std::string t = number( m_score.m_judges[j], 1 );
        m_ui.text( t, jx, y, 24 * s, alpha( struck ? Color{ 130, 140, 155, 255 } : Ink, a ) );
        if ( struck )
        {
            const float tw = m_ui.width( t, 24 * s );
            DrawLineEx( { jx, y + 13 * s }, { jx + tw, y + 13 * s }, 2 * s, alpha( { 130, 140, 155, 255 }, a ) );
        }
        jx += 62 * s;
    }
    m_ui.text( number( m_score.m_stylePoints, 1 ), px + pw - 24 * s, y, 24 * s, alpha( Ink, a ), AlignE::RIGHT );
    y += 34 * s;
    row( std::string( L( "Wind", "Wind" ) ) + "  " + number( r.m_wind, 1, true ) + " m/s", number( m_score.m_windPoints, 1, true ),
         m_score.m_windPoints >= 0.0f ? Good : Bad );
    if ( m_daily )
        row( L( "Tagesaufgabe", "Daily challenge" ),
             m_dailyCounted ? std::string( L( "Platz ", "place " ) ) + std::to_string( dailyPlace( m_score.m_total ) ) + L( " von ", " of " ) +
                                  std::to_string( m_dailyField.size() + 1 )
                            : std::string( L( "au\xC3\x9F" "er Wertung", "unranked" ) ),
             m_dailyCounted && dailyPlace( m_score.m_total ) <= 3 ? Accent : Ink );
    if ( m_score.m_gates > 0 )
        row( L( "Luke  ", "Gate  " ) + std::to_string( -m_score.m_gates ) +
                 ( m_score.m_gatePoints > 0.0f ? std::string() : std::string( L( "  (unter 95 % HS)", "  (below 95 % HS)" ) ) ),
             number( m_score.m_gatePoints, 1, true ), m_score.m_gatePoints > 0.0f ? Good : Dim );
    DrawLineEx( { px + 24 * s, y + 2 * s }, { px + pw - 24 * s, y + 2 * s }, 1.5f * s, alpha( Dim, a * 0.6f ) );
    y += 10 * s;
    m_ui.text( L( "Punkte", "Points" ), px + 24 * s, y, 30 * s, alpha( Ink, a ) );
    m_ui.text( number( m_score.m_total, 1 ), px + pw - 24 * s, y, 34 * s, alpha( Accent, a ), AlignE::RIGHT );
    y += 56 * s;

    // What went how: the way to get better.
    const float balance = 1.0f - clampf( r.m_balanceError / 0.5f, 0.0f, 1.0f );
    row( L( "Anlauf", "Inrun" ),
         number( r.m_inrunSpeed * 3.6f, 1 ) + " km/h, " +
             ( r.m_balanceError < 0.15f   ? L( "saubere Spur", "clean in the track" )
               : r.m_balanceError < 0.35f ? L( "Spur etwas unruhig", "a little restless in the track" )
                                          : L( "aus der Spur", "out of the track" ) ),
         verdict( balance ) );
    row( L( "Absprung", "Take-off" ), takeoffWords( r ), verdict( r.m_takeoffQuality ) );
    row( L( "Flug", "Flight" ), flightWords( r ), verdict( 1.0f - clampf( r.m_postureMean / 0.5f, 0.0f, 1.0f ) ) );
    const float land = r.m_landing == LandingE::TELEMARK         ? 1.0f
                       : r.m_landing == LandingE::EARLY_TELEMARK ? 0.6f
                       : r.m_landing == LandingE::TWO_FOOTED     ? 0.45f
                                                                 : 0.0f;
    row( L( "Landung", "Landing" ), landingWords( r ), verdict( land ) );
    if ( m_guideEnded )
    {
        m_ui.text( L( "Anleitung beendet \xE2\x80\x93 in den Optionen wieder einschaltbar",
                      "Guided jump done \xE2\x80\x93 switch it on again in the options" ),
                   px + 24 * s, y, 20 * s, alpha( Accent, a ) );
        y += 34 * s;
    }
    y += 8 * s;
    std::string next = playerJumps() ? actionKey() + L( ": n\xC3\xA4" "chster Sprung    ", ": next jump    " ) + backKey() + L( ": Men\xC3\xBC", ": menu" )
                                     : L( "Demo", "Demo" ) + std::string( " \xE2\x80\x93 " ) + backKey() + L( ": Men\xC3\xBC", ": menu" );
    if ( m_settings.m_players > 1 && playerJumps() && !m_inCompetition )
        next = actionKey() + ": " + Race::humanName( 1 - m_jumpHuman, 2 ) + L( " ist dran", "'s turn" ) + "    " + backKey() + L( ": Men\xC3\xBC", ": menu" );
    if ( m_inCompetition )
    {
        if ( m_competition.finished() && m_nordic )
            next = actionKey() + L( ": weiter zum Langlauf (Verfolgung)", ": on to the cross-country pursuit" );
        else if ( m_competition.finished() && ceremonies() && !( m_tour && m_tourStage + 1 < TourStages ) )
            next = actionKey() + L( ": Siegerehrung", ": victory ceremony" );
        else if ( m_competition.finished() && m_games )
            next = actionKey() + ( m_season ? L( ": weiter zur Gesamtwertung", ": on to the overall standings" )
                                            : L( ": weiter zum Medaillenspiegel", ": on to the medal table" ) );
        else if ( m_competition.finished() && m_tour && m_tourStage + 1 < TourStages )
            next = actionKey() + L( ": n\xC3\xA4" "chste Schanze: ", ": next hill: " ) + hillSpecs()[TourHills[m_tourStage + 1]].m_name;
        else if ( m_competition.finished() )
            next = actionKey() + L( ": zum Men\xC3\xBC", ": to the menu" );
        else if ( m_jumpHuman + 1 < m_settings.m_players && playerJumps() )
            next = actionKey() + ": " + Race::humanName( m_jumpHuman + 1, 2 ) + L( " ist dran", "'s turn" );
        else if ( m_competition.round() + 1 < Rounds )
            next = actionKey() + ": " + roundName( m_competition.round() + 1 );
        else
            next = actionKey() + L( ": Endstand", ": final standings" );
    }
    if ( m_takeoffAt >= 0.0f && m_landAt > m_takeoffAt )
        next += "    " + cameraName( m_gamepad, m_settings ) + L( ": Zeitlupe", ": replay" );
    m_ui.text( next, px + pw * 0.5f, py + ph - 40 * s, 22 * s, alpha( Dim, a ), AlignE::CENTER );

    if ( m_inCompetition )
    {
        drawStandings( 28 * s, 40 * s, a );
        return;
    }
    // This session's jumps on the hill.
    if ( m_history.size() > 1 )
    {
        float hx = 32 * s;
        m_ui.text( L( "Deine Spr\xC3\xBCnge", "Your jumps" ), hx, h - 150 * s, 20 * s, Dim );
        const size_t from = m_history.size() > 8 ? m_history.size() - 8 : 0;
        for ( size_t i = from; i < m_history.size(); ++i )
        {
            const float d = m_history[i];
            m_ui.text( number( std::fabs( d ), 1 ), hx, h - 120 * s, 24 * s,
                       d < 0 ? Bad : ( i + 1 == m_history.size() ? Accent : Ink ) );
            hx += 92 * s;
        }
    }
    (void)spec;
}

void Game::drawTeamStandings( float x, float y, float a )
{
    // The nations by their points; under each its four jumpers' points, the players' ones marked.
    const float                     s = Ui::scale();
    const std::vector<CompetitorS> &field = m_competition.field();
    const std::vector<int>          order = m_competition.teamStandings();
    const bool                      done = m_competition.finished();
    const float                     rowH = 52 * s, pw = 520 * s;
    const Rectangle                 area = { x, y, pw, 64 * s + rowH * static_cast<float>( order.size() ) };
    const TvReveal                  reveal( &m_competition, area );
    m_ui.panel( area, alpha( { 10, 18, 34, 225 }, a ) );
    m_ui.text( std::string( L( "Teamspringen \xC2\xB7 ", "Team event \xC2\xB7 " ) ) +
                   ( done ? std::string( L( "Endstand", "Final standings" ) ) : roundName( m_competition.round() ) ),
               x + 20 * s, y + 12 * s, 28 * s, alpha( done ? Accent : Ink, a ) );
    float ry = y + 56 * s;
    for ( size_t i = 0; i < order.size(); ++i )
    {
        const int   t = order[i];
        const bool  mine = t == m_competition.playersTeam();
        const Color col = mine ? Accent : Ink;
        if ( mine ) DrawRectangleRounded( { x + 8 * s, ry - 3 * s, pw - 16 * s, rowH - 4 * s }, 0.2f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", x + 44 * s, ry, 22 * s, alpha( col, a ), AlignE::RIGHT );
        m_ui.text( std::string( "Team " ) + m_competition.teamNation( t ), x + 54 * s, ry, 22 * s, alpha( col, a ) );
        m_ui.text( number( m_competition.teamTotal( t ), 1 ), x + pw - 20 * s, ry, 22 * s, alpha( col, a ), AlignE::RIGHT );
        float mx = x + 54 * s;
        for ( size_t k = 0; k < field.size(); ++k )
        {
            if ( field[k].m_team != t ) continue;
            const float p = m_competition.total( static_cast<int>( k ) );
            const bool  fell = field[k].m_fell[0] || field[k].m_fell[1];
            m_ui.text( p > 0.0f ? number( p, 1 ) : "\xE2\x80\x93", mx, ry + 25 * s, 16 * s,
                       alpha( field[k].m_human >= 0 ? Accent : fell ? Bad : Dim, a ) );
            mx += 90 * s;
        }
        ry += rowH;
    }
}

void Game::drawStandings( float x, float y, float a )
{
    if ( m_competition.teams() )
    {
        drawTeamStandings( x, y, a );
        return;
    }
    const float                     s = Ui::scale();
    const std::vector<CompetitorS> &field = m_competition.field();
    const std::vector<int>          order = m_competition.standings();
    const bool                      done = m_competition.finished();
    const float                     rowH = 30 * s, pw = 520 * s;
    const TvReveal                  reveal( &m_competition, { x, y, pw, 64 * s + rowH * field.size() } );
    m_ui.panel( { x, y, pw, 64 * s + rowH * field.size() }, alpha( { 10, 18, 34, 225 }, a ) );
    const std::string title = done ? std::string( L( "Endstand", "Final standings" ) ) : roundName( m_competition.round() );
    m_ui.text( title, x + 20 * s, y + 12 * s, 30 * s, alpha( done ? Accent : Ink, a ) );
    float       ry = y + 56 * s;
    const Color podium[3] = { { 255, 206, 60, 255 }, { 210, 216, 226, 255 }, { 214, 150, 90, 255 } };
    for ( size_t i = 0; i < order.size(); ++i )
    {
        const CompetitorS &c = field[order[i]];
        const bool         jumped = c.m_done[0] || c.m_done[1];
        Color              col = c.m_human >= 0 ? Accent : Ink;
        if ( done && i < 3 && c.m_human < 0 ) col = podium[i];
        if ( c.m_human >= 0 )
            DrawRectangleRounded( { x + 8 * s, ry - 3 * s, pw - 16 * s, rowH }, 0.3f, 4,
                                  alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", x + 44 * s, ry, 22 * s, alpha( col, a ), AlignE::RIGHT );
        m_ui.text( c.m_name, x + 54 * s, ry, 22 * s, alpha( col, a ) );
        m_ui.text( c.m_nation, x + 250 * s, ry, 18 * s, alpha( Dim, a ) );
        for ( int r = 0; r < Rounds; ++r )
        {
            std::string d = c.m_done[r] ? number( c.m_distance[r], 1 ) : "\xE2\x80\x93";
            const Color dc = c.m_done[r] && c.m_fell[r] ? Bad : Dim;
            m_ui.text( d, x + 360 * s + r * 70 * s, ry, 20 * s, alpha( dc, a ), AlignE::RIGHT );
        }
        m_ui.text( jumped ? number( m_competition.total( order[i] ), 1 ) : "\xE2\x80\x93", x + pw - 20 * s, ry, 22 * s,
                   alpha( col, a ), AlignE::RIGHT );
        ry += rowH;
    }
}

void Game::drawFlyover()
{
    // The flight's lower third: the hill, the weather, the event.
    std::string event = L( "Training", "Training" );
    if ( m_daily )
        event = L( "Tagesaufgabe", "Daily challenge" );
    else if ( m_nordic )
        event = std::string( disciplineName( D_NORDIC ) ) + " \xC2\xB7 " + L( "Sprung", "jump" );
    else if ( m_inCompetition )
    {
        event = roundName( m_competition.round() );
        if ( m_competition.teams() ) event = std::string( L( "Teamspringen", "Team event" ) ) + " \xC2\xB7 " + event;
        if ( m_tour )
            event = std::string( L( "Tournee ", "Tour " ) ) + std::to_string( m_tourStage + 1 ) + "/" + std::to_string( TourStages ) + " \xC2\xB7 " + event;
        if ( m_games ) event = std::string( m_career ? L( "Karriere", "Career" ) : m_season ? L( "Weltcup", "World Cup" ) : L( "Winterspiele", "Winter Games" ) ) + " \xC2\xB7 " + event;
    }
    m_flyover->drawInsert( m_ui, hillTitle( m_hill.spec() ), std::string( weatherName( m_weatherKind ) ) + "  \xC2\xB7  " + event,
                           actionKey() + L( ": \xC3\xBC" "berspringen", ": skip" ) );
}

void Game::drawCeremonyOffer()
{
    // A small sign at the top, softly pulsing: a gold medal and the button.
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() );
    const std::string t = secondName( m_gamepad, m_settings ) + L( ": Siegerehrung", ": victory ceremony" );
    const float       tw = m_ui.width( t, 22 * s ) + 70 * s;
    const float       x = w * 0.5f - tw * 0.5f, y = 18 * s;
    const float       a = 0.85f + 0.15f * std::sin( m_time * 4.0f );
    m_ui.panel( { x, y, tw, 44 * s }, { 10, 18, 34, 210 } );
    DrawCircleV( { x + 26 * s, y + 22 * s }, 12 * s, alpha( { 236, 186, 46, 255 }, a ) );
    DrawCircleV( { x + 26 * s, y + 22 * s }, 7 * s, alpha( { 255, 222, 110, 255 }, a ) );
    m_ui.text( t, x + 48 * s, y + 9 * s, 22 * s, alpha( Accent, a ) );
}

void Game::drawPause()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 0, 0, 0, 120 } );
    m_ui.panel( { w * 0.5f - 200 * s, h * 0.5f - 120 * s, 400 * s, 264 * s }, Glass );
    m_ui.text( L( "Pause", "Pause" ), w * 0.5f, h * 0.5f - 106 * s, 48 * s, Ink, AlignE::CENTER );
    const char *items[3] = { L( "Weiter", "Continue" ), L( "Fotomodus", "Photo mode" ), L( "Zum Men\xC3\xBC", "To the menu" ) };
    for ( int i = 0; i < 3; ++i )
        m_ui.text( items[i], w * 0.5f, h * 0.5f - 24 * s + i * 48 * s, 32 * s, i == m_pauseItem ? Accent : Ink,
                   AlignE::CENTER );
    const std::string direct = std::string( L( "Fotomodus auch direkt: F9", "Photo mode directly: F9" ) ) +
                               ( photoPadFree( m_settings ) ? " / " + padButtonName( 13 ) : std::string() );
    m_ui.text( direct, w * 0.5f, h * 0.5f + 116 * s, 16 * s, Dim, AlignE::CENTER );
    if ( m_battery.known() ) m_ui.text( m_battery.text(), w - 16 * s, 14 * s, 17 * s, { 200, 225, 205, 230 }, AlignE::RIGHT );
}

void Game::drawPhoto()
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    // The help at the bottom, the last picture's name at the top.
    static const char *const DofDe[3] = { "aus", "leicht", "stark" }, *const DofEn[3] = { "off", "soft", "strong" };
    const std::string dof = L( DofDe[m_photoDof], DofEn[m_photoDof] );
    std::string       line1, line2;
    if ( m_gamepad )
    {
        line1 = L( "Linker Stick: drehen  \xC2\xB7  Rechter Stick: Abstand  \xC2\xB7  ", "Left stick: turn  \xC2\xB7  right stick: distance  \xC2\xB7  " ) +
                triggerName( false ) + "/" + triggerName( true ) + ": Zoom";
        line2 = cameraName( true, m_settings ) + L( ": Unsch\xC3\xA4rfe (", ": depth of field (" ) + dof + ")  \xC2\xB7  " +
                actionName( true, m_settings ) + L( ": Foto  \xC2\xB7  ", ": photo  \xC2\xB7  " ) + backName( true, m_settings ) +
                L( ": zur\xC3\xBC" "ck", ": back" );
    }
    else
    {
        line1 = keyName( m_settings.m_keys[KA_LEFT] ) + "/" + keyName( m_settings.m_keys[KA_RIGHT] ) + "/" + keyName( m_settings.m_keys[KA_UP] ) +
                "/" + keyName( m_settings.m_keys[KA_DOWN] ) + L( ": drehen  \xC2\xB7  Bild \xE2\x86\x91\xE2\x86\x93, Mausrad: Abstand  \xC2\xB7  +/\xE2\x88\x92: Zoom",
                                                                ": turn  \xC2\xB7  Page \xE2\x86\x91\xE2\x86\x93, wheel: distance  \xC2\xB7  +/\xE2\x88\x92: zoom" );
        line2 = keyName( m_settings.m_keys[KA_CAMERA] ) + L( ": Unsch\xC3\xA4rfe (", ": depth of field (" ) + dof +
                L( ")  \xC2\xB7  Enter: Foto  \xC2\xB7  Esc: zur\xC3\xBC" "ck", ")  \xC2\xB7  Enter: photo  \xC2\xB7  Esc: back" );
    }
    const float fs = 20 * s;
    const float pw = std::max( m_ui.width( line1, fs ), m_ui.width( line2, fs ) ) + 48 * s;
    m_ui.panel( { w * 0.5f - pw * 0.5f, h - 112 * s, pw, 92 * s }, Glass );
    m_ui.text( L( "FOTOMODUS", "PHOTO MODE" ), w * 0.5f, h - 106 * s, 16 * s, Accent, AlignE::CENTER );
    m_ui.text( line1, w * 0.5f, h - 82 * s, fs, Ink, AlignE::CENTER );
    m_ui.text( line2, w * 0.5f, h - 54 * s, fs, Dim, AlignE::CENTER );
    if ( m_photoNoteTime > 0.0f )
    {
        const float a = clampf( m_photoNoteTime / 0.5f, 0.0f, 1.0f );
        const float nw = m_ui.width( m_photoNote, 22 * s ) + 40 * s;
        m_ui.panel( { w * 0.5f - nw * 0.5f, 24 * s, nw, 48 * s }, alpha( Glass, a ) );
        m_ui.text( m_photoNote, w * 0.5f, 34 * s, 22 * s, alpha( Good, a ), AlignE::CENTER );
    }
}

void Game::drawTour( float x, float y, float a )
{
    const float s = Ui::menuScale();
    const float rowH = 30 * s, pw = 460 * s;
    const int   rows = static_cast<int>( m_tourRows.size() );
    const TvReveal reveal( &m_tourRows, { x, y, pw, 64 * s + rowH * rows } );
    m_ui.panel( { x, y, pw, 64 * s + rowH * rows }, alpha( { 10, 18, 34, 225 }, a ) );
    const bool        last = m_tourStage + 1 >= TourStages;
    const std::string title = last ? L( "Tournee \xE2\x80\x93 Endstand", "Tour \xE2\x80\x93 final standings" )
                                   : std::string( L( "Tournee nach ", "Tour after " ) ) + std::to_string( m_tourStage + 1 ) + L( " von 4", " of 4" );
    m_ui.text( title, x + 20 * s, y + 12 * s, 30 * s, alpha( last ? Accent : Ink, a ) );
    const Color podium[3] = { { 255, 206, 60, 255 }, { 210, 216, 226, 255 }, { 214, 150, 90, 255 } };
    float       ry = y + 56 * s;
    for ( int i = 0; i < rows; ++i )
    {
        const TourRowS &r = m_tourRows[i];
        Color           col = r.m_human >= 0 ? Accent : Ink;
        if ( last && i < 3 && r.m_human < 0 ) col = podium[i];
        if ( r.m_human >= 0 ) DrawRectangleRounded( { x + 8 * s, ry - 3 * s, pw - 16 * s, rowH }, 0.3f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", x + 44 * s, ry, 22 * s, alpha( col, a ), AlignE::RIGHT );
        m_ui.text( r.m_name, x + 54 * s, ry, 22 * s, alpha( col, a ) );
        m_ui.text( r.m_nation, x + 280 * s, ry, 18 * s, alpha( Dim, a ) );
        m_ui.text( number( r.m_points, 1 ), x + pw - 20 * s, ry, 22 * s, alpha( col, a ), AlignE::RIGHT );
        ry += rowH;
    }
}

namespace
{

/**
 * @param[in] ev  a competition of the games or the season
 * @return where it takes place
 */
std::string eventPlace( const GamesEventS &ev )
{
    return careerPlaceName( ev.m_discipline, gamesPlace( ev ) );
}

}   // namespace

void Game::drawSeason()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( m_stateTime / 0.35f );
    const bool  over = m_gamesStage >= SeasonEvents;
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), alpha( { 6, 10, 20, 150 }, a ) );
    m_ui.text( L( "WELTCUP-SAISON", "WORLD CUP SEASON" ), w * 0.5f, 26 * s, 56 * s, alpha( Ink, a ), AlignE::CENTER );
    std::string sub = over ? std::string( L( "Saisonende: die Gesamtwertung", "Season over: the overall standings" ) )
                           : std::string( L( "Rennen ", "Race " ) ) + std::to_string( m_gamesStage + 1 ) + L( " von ", " of " ) + std::to_string( SeasonEvents );
    if ( over && !m_seasonRows.empty() && m_seasonRows.front().m_human == 0 ) sub = L( "Gesamtweltcup gewonnen!", "Overall World Cup won!" );
    m_ui.text( sub, w * 0.5f, 92 * s, 26 * s, alpha( Accent, a ), AlignE::CENTER );

    // The running order: each race, where, and the player's place and points in it.
    static const int Points[] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16 };
    const float      px = w * 0.5f - 600 * s, py = 136 * s, pw = 640 * s, ph = h - py - 90 * s;
    m_ui.panel( { px, py, pw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    const float rowH = std::min( 52 * s, ( ph - 24 * s ) / SeasonEvents );
    for ( int i = 0; i < SeasonEvents; ++i )
    {
        const GamesEventS &ev = SeasonProgram[i];
        const float        y = py + 14 * s + i * rowH;
        const bool         next = i == m_gamesStage;
        if ( next ) DrawRectangleRounded( { px + 8 * s, y - 4 * s, pw - 16 * s, rowH - 4 * s }, 0.2f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        const std::string where = eventPlace( ev );
        m_ui.text( std::to_string( i + 1 ) + ".", px + 40 * s, y, 22 * s, alpha( next ? Accent : Dim, a ), AlignE::RIGHT );
        m_ui.text( std::string( disciplineName( ev.m_discipline ) ) + "  \xC2\xB7  " + where, px + 54 * s, y, 22 * s,
                   alpha( i <= m_gamesStage ? Ink : Dim, a ) );
        if ( i < static_cast<int>( m_seasonPlaces.size() ) )
        {
            const int p = m_seasonPlaces[i];
            m_ui.text( p > 0 ? std::to_string( p ) + ".  +" + std::to_string( p <= 15 ? Points[p - 1] : 0 ) : std::string( "\xE2\x80\x93" ),
                       px + pw - 20 * s, y, 22 * s, alpha( p == 1 ? Accent : p <= 3 ? Good : Ink, a ), AlignE::RIGHT );
        }
    }

    // The overall standings.
    const float mx = px + pw + 24 * s, mw = 536 * s;
    m_ui.panel( { mx, py, mw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    m_ui.text( L( "Gesamtwertung", "Overall standings" ), mx + 20 * s, py + 12 * s, 28 * s, alpha( Ink, a ) );
    const int rows = std::min( static_cast<int>( m_seasonRows.size() ), 12 );
    for ( int i = 0; i < rows; ++i )
    {
        const SeasonRowS &r = m_seasonRows[i];
        const float       y = py + 62 * s + i * 34 * s;
        const Color       col = r.m_human >= 0 ? Accent : Ink;
        if ( r.m_human >= 0 ) DrawRectangleRounded( { mx + 8 * s, y - 3 * s, mw - 16 * s, 32 * s }, 0.3f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", mx + 44 * s, y, 22 * s, alpha( col, a ), AlignE::RIGHT );
        m_ui.text( r.m_name, mx + 56 * s, y, 22 * s, alpha( col, a ) );
        if ( !r.m_nation.empty() ) m_ui.text( r.m_nation, mx + 330 * s, y + 3 * s, 17 * s, alpha( Dim, a ) );
        m_ui.text( std::to_string( r.m_points ), mx + mw - 24 * s, y, 22 * s, alpha( col, a ), AlignE::RIGHT );
    }
    // Looks just unlocked; the World Cup points over all seasons.
    float uy = py + 62 * s + rows * 34 * s + 16 * s;
    m_ui.text( std::string( L( "Weltcup-Punkte insgesamt: ", "World Cup points in all: " ) ) + number( m_settings.stat( "wc_points" ), 0 ), mx + 20 * s, uy,
               20 * s, alpha( Dim, a ) );
    for ( int d : m_unlockedNow )
    {
        uy += 30 * s;
        m_ui.text( std::string( L( "Neu freigeschaltet: Ausr\xC3\xBCstung \xE2\x80\x9E", "Unlocked: the look \xE2\x80\x9C" ) ) + L( design( d ).m_name, design( d ).m_nameEn ) +
                       L( "\xE2\x80\x9C", "\xE2\x80\x9D" ),
                   mx + 20 * s, uy, 20 * s, alpha( Accent, a ) );
    }
    const std::string go = over ? actionKey() + L( ": zum Men\xC3\xBC", ": to the menu" )
                                : actionKey() + ": " + disciplineName( SeasonProgram[m_gamesStage].m_discipline ) + "    " + backKey() +
                                      L( ": Saison beenden", ": leave the season" );
    m_ui.text( go, w * 0.5f, h - 64 * s, 26 * s, alpha( Ink, a ), AlignE::CENTER );
}

void Game::drawGames()
{
    if ( m_careerScreen > 0 )
    {
        drawCareer();
        return;
    }
    if ( m_partyScreen > 0 )
    {
        drawParty();
        return;
    }
    if ( m_season )
    {
        drawSeason();
        return;
    }
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( m_stateTime / 0.35f );
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), alpha( { 6, 10, 20, 150 }, a ) );
    m_ui.text( L( "WINTERSPIELE", "WINTER GAMES" ), w * 0.5f, 26 * s, 56 * s, alpha( Ink, a ), AlignE::CENTER );
    const int         events = programSize();
    const bool        over = m_gamesStage >= events;
    std::string       sub = over ? L( "Abschluss: der Medaillenspiegel", "Closing: the medal table" ) : L( "Das Programm", "The programme" );
    if ( !m_podiums.empty() && !over )
        sub = std::string( L( "Ergebnis ", "Result " ) ) + disciplineName( program()[m_gamesStage - 1].m_discipline );
    m_ui.text( sub, w * 0.5f, 92 * s, 26 * s, alpha( Accent, a ), AlignE::CENTER );

    // The programme: each competition, its venue and its winners.
    auto placeOf = []( const GamesEventS &ev ) { return eventPlace( ev ); };
    const float px = w * 0.5f - 600 * s, py = 136 * s, pw = 640 * s, ph = h - py - 90 * s;
    m_ui.panel( { px, py, pw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    // The big games' sixteen rows are one line each: the event and its winner.
    const float rowH = std::min( 74 * s, ( ph - 24 * s ) / events );
    const bool  compact = rowH < 56 * s;
    for ( int i = 0; i < events; ++i )
    {
        const GamesEventS &ev = program()[i];
        const float        y = py + 14 * s + i * rowH;
        const bool         done = i < static_cast<int>( m_podiums.size() );
        const bool         next = i == m_gamesStage;
        if ( next ) DrawRectangleRounded( { px + 8 * s, y - 4 * s, pw - 16 * s, rowH - 4 * s }, 0.2f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        const float fs = compact ? std::min( 20 * s, rowH * 0.62f ) : 24 * s;
        m_ui.text( std::to_string( i + 1 ) + ".", px + 40 * s, y, fs, alpha( next ? Accent : Dim, a ), AlignE::RIGHT );
        m_ui.text( std::string( disciplineName( ev.m_discipline ) ) + "  \xC2\xB7  " + placeOf( ev ), px + 54 * s, y, fs,
                   alpha( done || next ? Ink : Dim, a ) );
        if ( done && compact )
        {
            // One line: the winner at the right, with a gold dot.
            const PodiumS &p = m_podiums[i];
            if ( p.m_count > 0 )
            {
                const std::string who = p.m_name[0] + ( p.m_nation[0].empty() ? "" : " (" + p.m_nation[0] + ")" );
                const float       ww = m_ui.width( who, fs * 0.85f );
                DrawCircleV( { px + pw - 30 * s - ww, y + fs * 0.5f }, 6 * s, alpha( medal[0], a ) );
                m_ui.text( who, px + pw - 20 * s, y + fs * 0.08f, fs * 0.85f, alpha( p.m_human[0] >= 0 ? Accent : Dim, a ), AlignE::RIGHT );
            }
        }
        else if ( done )
        {
            const PodiumS &p = m_podiums[i];
            float          x = px + 54 * s;
            for ( int k = 0; k < p.m_count; ++k )
            {
                DrawCircleV( { x + 8 * s, y + 42 * s }, 7 * s, alpha( medal[k], a ) );
                const std::string who = p.m_name[k] + ( p.m_nation[k].empty() ? "" : " (" + p.m_nation[k] + ")" );
                m_ui.text( who, x + 20 * s, y + 31 * s, 18 * s, alpha( p.m_human[k] >= 0 ? Accent : Dim, a ) );
                x += m_ui.width( who, 18 * s ) + 44 * s;
            }
        }
    }

    // The medal table.
    const float mx = px + pw + 24 * s, mw = 536 * s;
    m_ui.panel( { mx, py, mw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    m_ui.text( L( "Medaillenspiegel", "Medal table" ), mx + 20 * s, py + 12 * s, 28 * s, alpha( Ink, a ) );
    for ( int k = 0; k < 3; ++k ) DrawCircleV( { mx + mw - 150 * s + k * 52 * s, py + 30 * s }, 9 * s, alpha( medal[k], a ) );
    const int rows = std::min( static_cast<int>( m_medals.size() ), 14 );
    for ( int i = 0; i < rows; ++i )
    {
        const MedalRowS &r = m_medals[i];
        const float      y = py + 62 * s + i * 34 * s;
        const Color      col = r.m_human ? Accent : Ink;
        if ( r.m_human ) DrawRectangleRounded( { mx + 8 * s, y - 3 * s, mw - 16 * s, 32 * s }, 0.3f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", mx + 44 * s, y, 22 * s, alpha( col, a ), AlignE::RIGHT );
        m_ui.text( r.m_name, mx + 56 * s, y, 22 * s, alpha( col, a ) );
        for ( int k = 0; k < 3; ++k )
            m_ui.text( std::to_string( r.m_medals[k] ), mx + mw - 150 * s + k * 52 * s, y, 22 * s, alpha( r.m_medals[k] ? col : Dim, a ),
                       AlignE::CENTER );
    }
    if ( m_medals.empty() )
        m_ui.text( L( "noch keine Medaillen", "no medals yet" ), mx + 20 * s, py + 62 * s, 22 * s, alpha( Dim, a ) );

    const std::string go = over ? actionKey() + L( ": zum Men\xC3\xBC", ": to the menu" )
                                : actionKey() + ": " + disciplineName( program()[m_gamesStage].m_discipline ) + "    " + backKey() +
                                      L( ": Spiele beenden", ": leave the games" );
    m_ui.text( go, w * 0.5f, h - 64 * s, 26 * s, alpha( Ink, a ), AlignE::CENTER );
}

void Game::drawAchievements()
{
    // Two columns of cards: got ones bright with a gold mark, the others dim.
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    // Sixteen cards a page (left and right turn the pages).
    const int   n = achievementCount();
    const int   perPage = 16, pages = ( n + perPage - 1 ) / perPage;
    m_achPage = std::clamp( m_achPage, 0, pages - 1 );
    const int   first = m_achPage * perPage, shown = std::min( perPage, n - first );
    const int   rows = ( perPage + 1 ) / 2;
    const float cw = 520 * s, ch = std::min( 58 * s, ( h - 300 * s ) / static_cast<float>( rows ) ), gap = 16 * s;
    const float x0 = w * 0.5f - cw - gap * 0.5f, y0 = 220 * s;
    const AchievementS *list = achievements();
    for ( int k = 0; k < shown; ++k )
    {
        const int   i = first + k;
        const float x = x0 + ( k % 2 ) * ( cw + gap ), y = y0 + ( k / 2 ) * ch;
        const bool  got = m_settings.m_achievements.count( list[i].m_id ) > 0;
        m_ui.panel( { x, y, cw, ch - 6 * s }, got ? Color{ 40, 34, 10, 210 } : Color{ 10, 18, 34, 190 } );
        DrawCircleV( { x + 24 * s, y + ( ch - 6 * s ) * 0.5f }, 10 * s, got ? Accent : Color{ 70, 80, 96, 255 } );
        m_ui.text( L( list[i].m_name, list[i].m_nameEn ), x + 46 * s, y + 4 * s, 22 * s, got ? Accent : Ink );
        m_ui.text( L( list[i].m_how, list[i].m_howEn ), x + 46 * s, y + 29 * s, 16 * s, Dim );
    }
    const std::string help = std::to_string( m_settings.m_achievements.size() ) + " / " + std::to_string( n ) +
                             ( pages > 1 ? L( "   \xC2\xB7   Seite ", "   \xC2\xB7   page " ) + std::to_string( m_achPage + 1 ) + "/" + std::to_string( pages ) +
                                               "  (<  >)"
                                         : std::string() ) +
                             "   \xC2\xB7   " + backKey() +
                             L( ": zur\xC3\xBC" "ck", ": back" );
    m_ui.text( help, w * 0.5f, h - 46 * s, 19 * s, Dim, AlignE::CENTER );
}

void Game::drawStats()
{
    // Two panels: ski jumping with its hills' records and how they grew; the races and the winter games.
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const SettingsS &st = m_settings;
    const float pw = 560 * s, gap = 20 * s, top = 214 * s, ph = h - top - 70 * s;
    const float lx = w * 0.5f - pw - gap * 0.5f, rx = w * 0.5f + gap * 0.5f;
    m_ui.panel( { lx, top, pw, ph }, Glass );
    m_ui.panel( { rx, top, pw, ph }, Glass );
    // Room for the longer column: the hills' list under the counters (about 18.5 lines).
    const float line = std::min( 29 * s, ( ph - 28 * s ) / 18.6f ), size = line / 1.45f;
    auto pct = []( float a, float b ) { return b > 0.0f ? number( 100.0f * a / b, 0 ) + " %" : std::string( "\xE2\x80\x93" ); };
    auto row = [&]( float x, float &y, const std::string &label, const std::string &value, Color c )
    {
        m_ui.text( label, x + 20 * s, y, size, Dim );
        m_ui.text( value, x + pw - 20 * s, y, size, c, AlignE::RIGHT );
        y += line;
    };
    // A record's history as a little line: from the first to the last, better upwards.
    auto spark = [&]( float x, float y, const std::vector<float> &log, bool lowerBetter )
    {
        if ( log.size() < 2 ) return;
        float lo = log[0], hi = log[0];
        for ( float v : log )
        {
            lo = std::min( lo, v );
            hi = std::max( hi, v );
        }
        const float sw = 90 * s, sh = size * 0.8f, span = std::max( hi - lo, 1e-3f );
        for ( size_t i = 1; i < log.size(); ++i )
        {
            auto at = [&]( size_t k )
            {
                const float u = ( log[k] - lo ) / span;
                return Vector2{ x + sw * static_cast<float>( k ) / static_cast<float>( log.size() - 1 ),
                                y + sh - sh * ( lowerBetter ? 1.0f - u : u ) };
            };
            DrawLineEx( at( i - 1 ), at( i ), 2 * s, Good );
        }
    };

    // Ski jumping.
    float y = top + 14 * s;
    m_ui.text( L( "Skispringen", "Ski jumping" ), lx + 20 * s, y, size * 1.3f, Accent );
    y += line * 1.4f;
    const float jumps = st.stat( "jumps" ), stood = st.stat( "jumps_stood" );
    row( lx, y, L( "Spr\xC3\xBCnge", "Jumps" ), number( jumps, 0 ), Ink );
    row( lx, y, L( "gestanden", "landed" ), pct( stood, jumps ), Ink );
    row( lx, y, L( "Telemark", "Telemark" ), pct( st.stat( "telemarks" ), jumps ), Ink );
    row( lx, y, L( "perfekte Abspr\xC3\xBCnge", "perfect take-offs" ), number( st.stat( "perfect_takeoffs" ), 0 ), Ink );
    row( lx, y, L( "Weite im Schnitt", "Mean distance" ), stood > 0.0f ? number( st.stat( "jump_metres" ) / stood, 1 ) + " m" : "\xE2\x80\x93", Ink );
    row( lx, y, L( "Wettk\xC3\xA4mpfe \xC2\xB7 Siege \xC2\xB7 Podest", "Competitions \xC2\xB7 wins \xC2\xB7 podiums" ),
         number( st.stat( "jump_competitions" ), 0 ) + " \xC2\xB7 " + number( st.stat( "jump_wins" ), 0 ) + " \xC2\xB7 " +
             number( st.stat( "jump_podiums" ), 0 ),
         Ink );
    row( lx, y, L( "Tourneen \xC2\xB7 gewonnen", "Tours \xC2\xB7 won" ),
         number( st.stat( "tours" ), 0 ) + " \xC2\xB7 " + number( st.stat( "tour_wins" ), 0 ), Ink );
    y += line * 0.4f;
    m_ui.text( L( "Schanzenrekorde und ihr Verlauf", "Hill records and how they grew" ), lx + 20 * s, y, size, Accent );
    y += line;
    // Both lists scroll together (up and down) when there are more places than the panel has room for.
    const float bottom = top + ph - 10 * s;
    const int   hillTotal = static_cast<int>( hillSpecs().size() );
    const int   fitLeft = std::max( 1, static_cast<int>( ( bottom - y ) / line ) );
    int         overflow = std::max( 0, hillTotal - fitLeft );
    for ( int hi = std::min( m_statsScroll, std::max( 0, hillTotal - fitLeft ) ); hi < hillTotal && y <= bottom - line * 0.5f; ++hi )
    {
        const HillSpecS &spec = hillSpecs()[hi];
        const float rec = st.best( "hill", spec.m_name ).m_distance;
        m_ui.text( spec.m_name, lx + 20 * s, y, size, Dim );
        const auto it = st.m_recordLog.find( "hill:" + spec.m_name );
        if ( it != st.m_recordLog.end() ) spark( lx + pw * 0.52f, y + 2 * s, it->second, false );
        m_ui.text( rec > 0.0f ? number( rec, 1 ) + " m" : "\xE2\x80\x93", lx + pw - 20 * s, y, size, rec > 0.0f ? Ink : Dim, AlignE::RIGHT );
        y += line;
    }

    // The races and the winter games.
    y = top + 14 * s;
    m_ui.text( L( "Rennen und Spiele", "Races and games" ), rx + 20 * s, y, size * 1.3f, Accent );
    y += line * 1.4f;
    m_ui.text( L( "Rennen \xC2\xB7 Siege \xC2\xB7 Podest", "Races \xC2\xB7 wins \xC2\xB7 podiums" ), rx + pw - 20 * s, y, size * 0.85f, Dim, AlignE::RIGHT );
    y += line;
    // Twenty disciplines in two columns of the panel.
    {
        static constexpr int Shown[] = { D_DOWNHILL, D_GIANT,    D_SLALOM,     D_PARALLEL, D_SKICROSS, D_MOGULS,
                                         D_AERIALS,  D_BIATHLON, D_NORDIC,     D_SKIMO,    D_BOB,      D_SKELETON,
                                         D_LUGE,     D_SPEEDSKATE, D_SHORTTRACK, D_CURLING, D_EISSTOCK,   D_XC_SPRINT,
                                         D_BIGAIR,   D_HALFPIPE, D_SNOWBOARDCROSS, D_SLOPESTYLE, D_FIGURESKATING };
        constexpr int        Count = static_cast<int>( sizeof( Shown ) / sizeof( Shown[0] ) ), Rows = ( Count + 1 ) / 2;
        const float          half = pw * 0.5f, small = size * 0.92f;
        for ( int i = 0; i < Count; ++i )
        {
            const std::string k = std::to_string( Shown[i] );
            const float       x = rx + ( i < Rows ? 0.0f : half - 10 * s ), yy = y + static_cast<float>( i % Rows ) * line;
            m_ui.text( disciplineName( Shown[i] ), x + 20 * s, yy, small, Dim );
            m_ui.text( number( st.stat( "races:" + k ), 0 ) + "\xC2\xB7" + number( st.stat( "wins:" + k ), 0 ) + "\xC2\xB7" +
                           number( st.stat( "podiums:" + k ), 0 ),
                       x + half - 14 * s, yy, small, Ink, AlignE::RIGHT );
        }
        y += static_cast<float>( Rows ) * line;
    }
    y += line * 0.4f;
    row( rx, y, L( "Winterspiele", "Winter games" ), number( st.stat( "games" ), 0 ), Ink );
    row( rx, y, L( "Karriere: Rennen \xC2\xB7 Ziele \xC2\xB7 Winterabende", "Career: races \xC2\xB7 goals \xC2\xB7 winter evenings" ),
         number( st.stat( "career_races" ), 0 ) + " \xC2\xB7 " + number( st.stat( "career_goals" ), 0 ) + " \xC2\xB7 " + number( st.stat( "parties" ), 0 ), Ink );
    row( rx, y, L( "Medaillen Gold \xC2\xB7 Silber \xC2\xB7 Bronze", "Medals gold \xC2\xB7 silver \xC2\xB7 bronze" ),
         number( st.stat( "medals:0" ), 0 ) + " \xC2\xB7 " + number( st.stat( "medals:1" ), 0 ) + " \xC2\xB7 " + number( st.stat( "medals:2" ), 0 ),
         Accent );
    const int minutes = static_cast<int>( st.stat( "seconds" ) / 60.0f );
    row( rx, y, L( "Spielzeit", "Time played" ), std::to_string( minutes / 60 ) + " h " + std::to_string( minutes % 60 ) + " min", Ink );
    y += line * 0.4f;
    m_ui.text( L( "Bestzeiten und ihr Verlauf", "Best times and how they fell" ), rx + 20 * s, y, size, Accent );
    y += line;
    int rightTotal = 0;
    for ( const auto &[key, log] : st.m_recordLog )
        if ( key.compare( 0, 5, "hill:" ) != 0 && !log.empty() ) ++rightTotal;
    const int fitRight = std::max( 1, static_cast<int>( ( bottom - y ) / line ) );
    overflow = std::max( overflow, rightTotal - fitRight );
    m_statsMax = std::max( 0, overflow );
    int skip = std::min( m_statsScroll, std::max( 0, rightTotal - fitRight ) );
    for ( const auto &[key, log] : st.m_recordLog )
    {
        if ( key.compare( 0, 5, "hill:" ) == 0 || log.empty() ) continue;
        if ( skip > 0 )
        {
            --skip;
            continue;
        }
        if ( y > bottom - line * 0.5f ) break;
        const std::string kind = key.substr( 0, key.find( ':' ) ), place = key.substr( key.find( ':' ) + 1 );
        const char *sport = kind == "nordic"     ? L( "Kombination", "Nordic comb." )
                            : kind == "downhill" ? L( "Abfahrt", "Downhill" )
                            : kind == "giant"    ? L( "Riesenslalom", "Giant slalom" )
                            : kind == "skeleton" ? "Skeleton"
                            : kind == "luge"     ? L( "Rodeln", "Luge" )
                            : kind == "biathlon" ? "Biathlon"
                                                 : "Bob";
        m_ui.text( std::string( sport ) + " \xC2\xB7 " + place.substr( 0, place.find( " #" ) ), rx + 20 * s, y, size, Dim );
        spark( rx + pw * 0.52f, y + 2 * s, log, true );
        m_ui.text( raceTime( log.back() ), rx + pw - 20 * s, y, size, Ink, AlignE::RIGHT );
        y += line;
    }
    m_ui.text( backKey() + L( ": zur\xC3\xBC" "ck", ": back" ) + ( m_statsMax > 0 ? L( "  \xC2\xB7  hoch/runter: bl\xC3\xA4ttern", "  \xC2\xB7  up/down: scroll" ) : "" ),
               w * 0.5f, h - 46 * s, 19 * s, Dim, AlignE::CENTER );
}

void Game::drawToast( float dt )
{
    // One at a time, four seconds each, sliding in from the top.
    if ( m_toast < 0 && nextAchievementToast( m_toast ) ) m_toastTime = 0.0f;
    if ( m_toast < 0 ) return;
    m_toastTime += dt;
    if ( m_toastTime > 4.0f )
    {
        m_toast = -1;
        return;
    }
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() );
    const float in = smooth01( std::min( m_toastTime / 0.35f, ( 4.0f - m_toastTime ) / 0.35f ) );
    const float pw = 520 * s, ph = 76 * s, x = w * 0.5f - pw * 0.5f, y = -ph + in * ( ph + 18 * s );
    const AchievementS &a = achievements()[m_toast];
    m_ui.panel( { x, y, pw, ph }, { 40, 34, 10, 235 } );
    DrawCircleV( { x + 36 * s, y + ph * 0.5f }, 16 * s, Accent );
    m_ui.text( std::string( L( "Erfolg: ", "Achievement: " ) ) + L( a.m_name, a.m_nameEn ), x + 66 * s, y + 10 * s, 26 * s, Accent );
    m_ui.text( L( a.m_how, a.m_howEn ), x + 66 * s, y + 44 * s, 18 * s, Ink );
}

void Game::drawSubtitle()
{
    // The words of the line the voices speak now, in one or two lines in a band above the bottom edge.
    if ( !m_settings.m_subtitles || !m_settings.m_commentary ) return;
    const std::string &text = commentary().subtitle();
    if ( text.empty() ) return;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float size = 26 * s, maxWidth = std::min( w - 80 * s, 1100 * s );
    // Broken at a space near the middle when it is too wide for one line.
    std::string first = text, second;
    if ( m_ui.width( text, size ) > maxWidth )
    {
        size_t cut = text.rfind( ' ', text.size() / 2 + 6 );
        if ( cut == std::string::npos || cut < 4 ) cut = text.find( ' ', text.size() / 2 );
        if ( cut != std::string::npos )
        {
            first = text.substr( 0, cut );
            second = text.substr( cut + 1 );
        }
    }
    const float pw = std::min( maxWidth, std::max( m_ui.width( first, size ), m_ui.width( second, size ) ) ) + 40 * s;
    const float ph = ( second.empty() ? 1.0f : 2.0f ) * size * 1.3f + 14 * s;
    const float x = w * 0.5f - pw * 0.5f, y = h - 140 * s - ph;
    m_ui.panel( { x, y, pw, ph }, { 6, 10, 20, 190 } );
    m_ui.text( first, w * 0.5f, y + 8 * s, size, Ink, AlignE::CENTER );
    if ( !second.empty() ) m_ui.text( second, w * 0.5f, y + 8 * s + size * 1.3f, size, Ink, AlignE::CENTER );
}

void Game::drawFps()
{
    if ( !m_settings.m_showFps ) return;
    const float s = Ui::scale();
    char        buf[48];
    std::snprintf( buf, sizeof( buf ), "%d FPS  \xC2\xB7  %.1f ms", GetFPS(), GetFrameTime() * 1000.0f );
    if ( m_battery.known() )
        m_ui.text( m_battery.text(), static_cast<float>( GetScreenWidth() ) - 14 * s, static_cast<float>( GetScreenHeight() ) - 54 * s, 18 * s,
                   { 200, 225, 205, 220 }, AlignE::RIGHT );
    m_ui.text( buf, static_cast<float>( GetScreenWidth() ) - 14 * s, static_cast<float>( GetScreenHeight() ) - 30 * s, 18 * s,
               { 200, 220, 255, 220 }, AlignE::RIGHT );
}

}   // namespace coldgold
