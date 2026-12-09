/**
 * @file GameHud.cpp
 * @brief The game's screens: the title menu, the start, the jump's gauges, the score board, the pause.
 * @author Rene Weller
 */
#include "Game.h"

#include "Biathlon.h"
#include "Bob.h"
#include "Curling.h"
#include "Downhill.h"
#include "Lang.h"
#include "Physics.h"
#include "Race.h"

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
const Color Good = { 80, 220, 120, 255 };     ///< good
const Color Warn = { 250, 190, 50, 255 };     ///< so-so
const Color Bad = { 240, 80, 70, 255 };       ///< bad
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
std::string hillTitle( const HillSpecS &s )
{
    return s.m_name + " \xC2\xB7 " + s.m_kind + " HS " + number( s.m_hs, 0 );
}

/** @return how the take-off went, in words */
std::string takeoffWords( const JumpReportS &r )
{
    const std::string off = " (" + number( r.m_takeoffOffset - TakeoffBestOffset, 2, true ) + " s)";
    switch ( r.m_takeoff )
    {
    case TakeoffE::PERFECT: return "perfekt getroffen";
    case TakeoffE::GOOD_EARLY:
        return "knapp zu fr\xC3\xBC"
               "h" +
               off;
    case TakeoffE::GOOD_LATE: return "knapp zu sp\xC3\xA4t" + off;
    case TakeoffE::EARLY:
        return "zu fr\xC3\xBC"
               "h" +
               off;
    case TakeoffE::LATE: return "zu sp\xC3\xA4t" + off;
    case TakeoffE::MISSED: return "verpasst \xE2\x80\x93 nicht abgesprungen";
    default: return "\xE2\x80\x93";
    }
}

/** @return how the flight went, in words */
std::string flightWords( const JumpReportS &r )
{
    if ( r.m_brokenTime > 0.2f ) return "abgerissen \xE2\x80\x93 Lage verloren";
    if ( r.m_postureMean < 0.12f ) return "sehr ruhig, sauber im Wind";
    if ( r.m_postureMean < 0.25f ) return "ruhig";
    if ( r.m_postureMean < 0.45f ) return "etwas unruhig";
    return "wackelig";
}

/** @return how the landing went, in words */
std::string landingWords( const JumpReportS &r )
{
    switch ( r.m_landing )
    {
    case LandingE::TELEMARK:
        if ( r.m_landingLead < 0.28f ) return "Telemark, knapp angesetzt";
        if ( r.m_landingLead > 0.65f )
            return "Telemark, etwas fr\xC3\xBC"
                   "h angesetzt";
        return "sauberer Telemark";
    case LandingE::EARLY_TELEMARK:
        return "Telemark zu fr\xC3\xBC"
               "h angesetzt (kostet Weite)";
    case LandingE::TWO_FOOTED: return "beidbeinig \xE2\x80\x93 Telemark zu sp\xC3\xA4t";
    case LandingE::UNCLEAN: return "ohne Landehaltung";
    case LandingE::FALL: return "Sturz";
    default: return "\xE2\x80\x93";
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
    m_ui.text( "WIND", x, y + 6 * s, 17 * s, Dim, AlignE::CENTER );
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

void Game::drawTitle()
{
    const float s = Ui::scale();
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
    m_ui.text( "Wintersport", w * 0.5f, 166 * s, 34 * s, Accent, AlignE::CENTER );

    const HillSpecS       &spec = m_hill.spec();
    const int course = discipline == D_JUMP ? 0 : std::clamp( placeChoice(), 0, placeCount() - 1 );
    const std::vector<int> items = titleItems();
    const int              count = static_cast<int>( items.size() );
    const float            top = h * 0.36f;
    const float            step = 48 * s;
    const float            panelW = 660 * s;
    m_ui.panel( { w * 0.5f - panelW * 0.5f, top - 16 * s, panelW, count * step + 26 * s }, Glass );
    for ( int i = 0; i < count; ++i )
    {
        const bool  sel = i == m_menuItem;
        const float y = top + i * step;
        std::string label;
        bool        cycles = true;
        switch ( items[i] )
        {
        case ITEM_DISCIPLINE: label = std::string( L( "Disziplin:  ", "Discipline:  " ) ) + disciplineName( discipline ); break;
        case ITEM_TRAINING:
            label = "Training";
            cycles = false;
            break;
        case ITEM_COMPETITION:
            label = "Wettkampf (2 Durchg\xC3\xA4nge)";
            cycles = false;
            break;
        case ITEM_TOUR:
            label = L( "Tournee (4 Schanzen)", "Tour (4 hills)" );
            cycles = false;
            break;
        case ITEM_COURSE:
            label = std::string( discipline == D_DOWNHILL || discipline == D_GIANT ? L( "Piste:  ", "Course:  " )
                                                                                     : L( "Bahn:  ", "Track:  " ) ) +
                    placeName( course );
            break;
        case ITEM_HILL: label = "Schanze:  " + hillTitle( spec ); break;
        case ITEM_DIFFICULTY:
            label = std::string( "Schwierigkeit:  " ) + difficulty( m_settings.m_difficulty ).m_name;
            break;
        case ITEM_GENDER:
            label = discipline == 0 ? std::string( "Springer:  " ) + ( m_settings.m_female ? "Springerin" : "Springer" )
                                    : std::string( "Athlet:  " ) + ( m_settings.m_female ? "Frau" : "Mann" );
            break;
        case ITEM_VIEW:
            label = std::string( "Ansicht im Flug:  " ) +
                    ( m_settings.m_view == 0 ? "hinter dem Springer" : "Fernsehkamera" );
            break;
        case ITEM_PLAYERS:
            label = std::string( L( "Spieler:  ", "Players:  " ) ) +
                    ( m_settings.m_players > 1 ? L( "2 (abwechselnd)", "2 (taking turns)" ) : "1" );
            break;
        case ITEM_ENDS: label = std::string( "Ends:  " ) + std::to_string( m_settings.m_curlEnds ); break;
        case ITEM_START:
            label = "Start";
            cycles = false;
            break;
        default:
            label = "Beenden";
            cycles = false;
            break;
        }
        if ( sel )
            m_ui.panel( { w * 0.5f - panelW * 0.5f + 10 * s, y - 6 * s, panelW - 20 * s, 44 * s },
                        { 255, 196, 40, 60 } );
        if ( sel && cycles ) label = "\xE2\x80\xB9  " + label + "  \xE2\x80\xBA";
        m_ui.text( label, w * 0.5f, y, 30 * s, sel ? Accent : Ink, AlignE::CENTER );
    }
    std::string info;
    std::string help;
    const std::string stick = m_gamepad ? "Stick" : "Pfeile";
    if ( discipline == 0 )
    {
        const float record = m_settings.best( "hill", spec.m_name ).m_distance;
        info = "K " + number( spec.m_k, 0 ) + " m  \xC2\xB7  HS " + number( spec.m_hs, 0 ) + " m";
        if ( record > 0.0f ) info += "  \xC2\xB7  Schanzenrekord " + number( record, 1 ) + " m";
        help = "Anlauf: " + stick + " links/rechts \xE2\x80\x93 Spur halten   \xC2\xB7   Absprung: " + actionKey() +
               " an der Kante   \xC2\xB7   Flug: " + stick + " vor/zur\xC3\xBC" "ck \xE2\x80\x93 Lage halten   \xC2\xB7   Landung: " +
               actionKey() + " kurz vor dem Schnee";
    }
    else if ( discipline == D_GIANT )
    {
        const CourseS gs = giantSlalomCourse( downhillCourses()[course] );
        info = gs.note();
        const float best = m_settings.best( "giant", gs.key() ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
        help = stick + L( ": lenken   \xC2\xB7   ", ": steer   \xC2\xB7   " ) + actionKey() +
               L( " halten: Hocke   \xC2\xB7   eng um die Tore, abwechselnd links und rechts",
                  " held: tuck   \xC2\xB7   tight round the gates, left and right in turn" );
    }
    else if ( discipline == D_GAMES )
    {
        info = L( "Sieben Wettbewerbe nacheinander, Medaillen nach Nationen \xC2\xB7 etwa 40 Minuten",
                  "Seven competitions in a row, medals by nation \xC2\xB7 about 40 minutes" );
        help = L( "Skispringen \xC2\xB7 Abfahrt \xC2\xB7 Riesenslalom \xC2\xB7 Biathlon \xC2\xB7 Bob \xC2\xB7 Skeleton \xC2\xB7 Curling-Finale",
                  "Ski jumping \xC2\xB7 downhill \xC2\xB7 giant slalom \xC2\xB7 biathlon \xC2\xB7 bobsleigh \xC2\xB7 skeleton \xC2\xB7 curling final" );
    }
    else if ( discipline == D_BIATHLON )
    {
        info = biathlonVenues()[course].note();
        const float best = m_settings.best( "biathlon", biathlonVenues()[course].m_name ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
        help = stick + L( " links/rechts im Laufrhythmus   \xC2\xB7   am Schie\xC3\x9F" "stand: zielen, ", " left/right in the stride's rhythm   \xC2\xB7   at the range: aim, " ) +
               actionKey() + L( ": Schuss, ", ": fire, " ) + ( m_gamepad ? "X" : "Shift" ) + L( ": Luft anhalten", ": hold your breath" );
    }
    else if ( discipline == D_SKELETON )
    {
        info = std::string( bobTracks()[course].note() ) + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
        const float best = m_settings.best( "skeleton", bobTracks()[course].key() ).m_time;
        if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
        help = actionKey() + L( " im Laufschritt-Takt: anlaufen   \xC2\xB7   ", " in the running rhythm: sprint   \xC2\xB7   " ) + stick +
               L( ": Linie halten, die Banden meiden", ": hold the line, keep off the walls" );
    }
    else if ( discipline == D_DOWNHILL )
    {
        info = downhillCourses()[course].note();
        const float best = m_settings.best( "downhill", downhillCourses()[course].key() ).m_time;
        if ( best > 0.0f ) info += "  \xC2\xB7  Bestzeit " + raceTime( best );
        help = stick + ": lenken   \xC2\xB7   " + actionKey() + " halten: Hocke   \xC2\xB7   " + stick +
               " zur\xC3\xBC" "ck: bremsen   \xC2\xB7   durch alle Tore";
    }
    else if ( discipline == 2 )
    {
        info = std::string( bobTracks()[course].note() ) + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
        const float best = m_settings.best( "bob", bobTracks()[course].key() ).m_time;
        if ( best > 0.0f ) info += "  \xC2\xB7  Bestzeit " + raceTime( best );
        help = actionKey() + L( " im Laufschritt-Takt: anschieben   \xC2\xB7   ", " in the running rhythm: push   \xC2\xB7   " ) + stick + ": Linie halten, Schaukeln d\xC3\xA4mpfen";
    }
    else if ( discipline == 3 )
    {
        info = std::string( curlingVenues()[course].m_note ) + " \xC2\xB7 " + std::to_string( m_settings.m_curlEnds ) +
               ( m_settings.m_players > 1 ? L( " Ends zu zweit", " ends, two players" ) : L( " Ends gegen den Computer", " ends against the computer" ) );
        if ( m_settings.m_curlGames > 0 )
            info += "  \xC2\xB7  " + std::to_string( m_settings.m_curlWins ) + " Siege in " + std::to_string( m_settings.m_curlGames ) +
                    " Spielen";
        help = stick + ": Besen (Ziel)   \xC2\xB7   hoch/runter: Drall   \xC2\xB7   " + actionKey() + ": Gewicht   \xC2\xB7   " + actionKey() +
               " halten: wischen";
    }
    m_ui.text( info, w * 0.5f, top + count * step + 22 * s, 24 * s, Dim, AlignE::CENTER );
    m_ui.text( help, w * 0.5f, h - 46 * s, 19 * s, Dim, AlignE::CENTER );
}
void Game::drawGate()
{
    const float      s = Ui::scale();
    const float      w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const HillSpecS &spec = m_hill.spec();
    m_ui.panel( { 24 * s, 24 * s, 380 * s, 104 * s }, Glass );
    m_ui.text( spec.m_name, 40 * s, 32 * s, 34 * s, Ink );
    m_ui.text( spec.m_kind + "  \xC2\xB7  K " + number( spec.m_k, 0 ) + "  \xC2\xB7  HS " + number( spec.m_hs, 0 ),
               40 * s, 72 * s, 20 * s, Dim );
    if ( m_settings.m_players > 1 && playerJumps() )
        m_ui.text( Race::humanName( m_jumpHuman, m_settings.m_players ), 390 * s, 36 * s, 24 * s, Accent, AlignE::RIGHT );
    const float record = m_settings.best( "hill", spec.m_name ).m_distance;
    if ( m_inCompetition )
    {
        const int   place = m_competition.playerPlace( m_jumpHuman );
        std::string line = std::to_string( m_competition.round() + 1 ) + ". Durchgang";
        if ( m_competition.round() > 0 ) line += "  \xC2\xB7  Platz " + std::to_string( place );
        m_ui.text( line, 40 * s, 96 * s, 20 * s, Accent );
        if ( m_competition.leaderDistance() > 0.0f )
            m_ui.text( "Zu schlagen: " + number( m_competition.leaderDistance(), 1 ) + " m", 40 * s, 136 * s, 24 * s,
                       Good );
    }
    else
        m_ui.text( record > 0.0f ? "Rekord " + number( record, 1 ) + " m" : "noch kein Rekord", 40 * s, 96 * s, 20 * s,
                   Accent );
    drawWindGauge( w - 120 * s, 24 * s, m_wind.shown() );

    // The start lights.
    const float cx = w * 0.5f, cy = h - 150 * s;
    m_ui.panel( { cx - 150 * s, cy - 44 * s, 300 * s, 128 * s }, Glass );
    DrawCircle( static_cast<int>( cx - 40 * s ), static_cast<int>( cy ), 22 * s,
                m_green ? Color{ 60, 20, 20, 255 } : Bad );
    DrawCircle( static_cast<int>( cx + 40 * s ), static_cast<int>( cy ), 22 * s,
                m_green ? Good : Color{ 20, 50, 30, 255 } );
    if ( m_green )
    {
        const std::string go = playerJumps() ? actionKey() + ": Abfahrt" : "Abfahrt";
        m_ui.text( go + "   (" + std::to_string( m_countdown ) + ")", cx, cy + 34 * s, 28 * s, Ink, AlignE::CENTER );
    }
    else
        m_ui.text( "Achtung \xE2\x80\xA6", cx, cy + 34 * s, 28 * s, Dim, AlignE::CENTER );
    if ( playerJumps() && m_settings.m_difficulty == 0 )
        m_ui.text( "Tipp: Bei Gegenwind (gr\xC3\xBCn) fliegt es sich weiter \xE2\x80\x93 warte auf eine gute B\xC3\xB6"
                   "e.",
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
        // The take-off bar: the last second before the edge.
        if ( diff.m_timingAid && phase == PhaseE::INRUN && m_jumper.timeToEdge() < 1.2f )
        {
            const float tw = 420 * s, tx = w * 0.5f - tw * 0.5f, ty = h * 0.30f;
            const float span = 1.0f;   // seconds shown
            auto        at = [&]( float t ) { return tx + tw * ( 1.0f - t / span ); };
            m_ui.panel( { tx - 14 * s, ty - 40 * s, tw + 28 * s, 76 * s }, Glass );
            m_ui.text( "ABSPRUNG", w * 0.5f, ty - 36 * s, 18 * s, Dim, AlignE::CENTER );
            DrawRectangle( static_cast<int>( tx ), static_cast<int>( ty ), static_cast<int>( tw ),
                           static_cast<int>( 18 * s ), { 255, 255, 255, 40 } );
            const float best = -TakeoffBestOffset;
            const float sig = diff.m_takeoffSigma;
            const float y0 = at( best + sig ), y1 = at( best - sig );
            DrawRectangle( static_cast<int>( y0 ), static_cast<int>( ty ), static_cast<int>( y1 - y0 ),
                           static_cast<int>( 18 * s ), alpha( Warn, 0.6f ) );
            const float g0 = at( best + 0.25f * sig ), g1 = at( best - 0.25f * sig );
            DrawRectangle( static_cast<int>( g0 ), static_cast<int>( ty ), std::max( 2, static_cast<int>( g1 - g0 ) ),
                           static_cast<int>( 18 * s ), Good );
            const float mxx = at( m_jumper.timeToEdge() );
            DrawRectangle( static_cast<int>( mxx - 3 * s ), static_cast<int>( ty - 6 * s ), static_cast<int>( 6 * s ),
                           static_cast<int>( 30 * s ), Ink );
        }
    }
    else if ( phase == PhaseE::FLIGHT )
    {
        // The posture gauge: the marker moves the way the stick pushes; keep it in the green.
        const float gx = w - 76 * s, gh = 300 * s, gy = h * 0.5f - gh * 0.5f;
        m_ui.panel( { gx - 38 * s, gy - 48 * s, 76 * s, gh + 76 * s }, Glass );
        m_ui.text( "LAGE", gx, gy - 40 * s, 17 * s, Ink, AlignE::CENTER );
        DrawRectangle( static_cast<int>( gx - 9 * s ), static_cast<int>( gy ), static_cast<int>( 18 * s ),
                       static_cast<int>( gh ), { 255, 255, 255, 40 } );
        const float range = 1.4f;
        auto        yOf = [&]( float e ) { return gy + gh * 0.5f + clampf( e / range, -1.0f, 1.0f ) * gh * 0.5f; };
        DrawRectangle( static_cast<int>( gx - 9 * s ), static_cast<int>( yOf( -0.5f ) ), static_cast<int>( 18 * s ),
                       static_cast<int>( yOf( 0.5f ) - yOf( -0.5f ) ), alpha( Warn, 0.45f ) );
        DrawRectangle( static_cast<int>( gx - 9 * s ), static_cast<int>( yOf( -0.2f ) ), static_cast<int>( 18 * s ),
                       static_cast<int>( yOf( 0.2f ) - yOf( -0.2f ) ), alpha( Good, 0.75f ) );
        const float e = m_jumper.posture();
        const Color mc = std::fabs( e ) < 0.2f ? Ink : std::fabs( e ) < 0.5f ? Warn : Bad;
        DrawRectangleRounded( { gx - 20 * s, yOf( e ) - 6 * s, 40 * s, 12 * s }, 0.5f, 4, mc );
        m_ui.text( "vor", gx, gy - 20 * s, 15 * s, Dim, AlignE::CENTER );
        m_ui.text( "zur\xC3\xBC"
                   "ck",
                   gx, gy + gh + 4 * s, 15 * s, Dim, AlignE::CENTER );
        m_ui.text( number( kmh, 0 ) + " km/h", w * 0.5f, h - 60 * s, 26 * s, Ink, AlignE::CENTER );
        drawWindGauge( w - 120 * s - 80 * s, 24 * s, m_wind.headAt( m_jumper.position().x ) );
        // The telemark cue for beginners.
        if ( diff.m_landingAid && !m_jumper.landingPressed() && m_jumper.airTime() > 0.6f )
        {
            const float t = m_jumper.timeToImpact();
            if ( t < 0.9f )
            {
                const float pulse = 0.6f + 0.4f * std::sin( m_time * 18.0f );
                m_ui.text( "Telemark!  " + actionKey(), w * 0.5f, h * 0.30f, 44 * s,
                           alpha( t < 0.6f ? Good : Warn, pulse ), AlignE::CENTER );
            }
        }
    }
    else
    {
        // Landed: the distance.
        const JumpReportS &r = m_jumper.report();
        const bool         fall = r.m_landing == LandingE::FALL;
        const float        a = smooth01( m_jumper.phaseTime() / 0.25f );
        m_ui.panel( { w * 0.5f - 170 * s, 40 * s, 340 * s, 116 * s }, alpha( Glass, a ) );
        m_ui.text( number( r.m_distance, 1 ) + " m", w * 0.5f, 46 * s, 70 * s,
                   alpha( fall                       ? Bad
                          : r.m_distance >= m_target ? Good
                                                     : Ink,
                          a ),
                   AlignE::CENTER );
        m_ui.text( landingWords( r ), w * 0.5f, 122 * s, 24 * s, alpha( Dim, a ), AlignE::CENTER );
    }
}

void Game::drawResult()
{
    if ( m_replay )
    {
        drawReplayBadge( m_ui, actionKey() + L( ": zur\xC3\xBC" "ck", ": back" ) );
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
    const float        pw = 560 * s, ph = 520 * s;
    const float        px = w - pw - 32 * s, py = h * 0.5f - ph * 0.5f;
    m_ui.panel( { px, py, pw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    float      y = py + 18 * s;
    const bool fall = r.m_landing == LandingE::FALL;
    m_ui.text( number( r.m_distance, 1 ) + " m", px + 24 * s, y, 64 * s, alpha( fall ? Bad : Ink, a ) );
    if ( m_newRecord )
        m_ui.text( "SCHANZENREKORD!", px + pw - 24 * s, y + 20 * s, 28 * s,
                   alpha( Accent, a * ( 0.7f + 0.3f * std::sin( m_time * 8.0f ) ) ), AlignE::RIGHT );
    y += 80 * s;

    auto row = [&]( const std::string &l, const std::string &v, Color c )
    {
        m_ui.text( l, px + 24 * s, y, 24 * s, alpha( Dim, a ) );
        m_ui.text( v, px + pw - 24 * s, y, 24 * s, alpha( c, a ), AlignE::RIGHT );
        y += 34 * s;
    };
    row( "Weite", number( m_score.m_distancePoints, 1 ), Ink );
    // The judges: the highest and the lowest struck.
    m_ui.text( "Haltung", px + 24 * s, y, 24 * s, alpha( Dim, a ) );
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
    row( "Wind  " + number( r.m_wind, 1, true ) + " m/s", number( m_score.m_windPoints, 1, true ),
         m_score.m_windPoints >= 0.0f ? Good : Bad );
    DrawLineEx( { px + 24 * s, y + 2 * s }, { px + pw - 24 * s, y + 2 * s }, 1.5f * s, alpha( Dim, a * 0.6f ) );
    y += 10 * s;
    m_ui.text( "Punkte", px + 24 * s, y, 30 * s, alpha( Ink, a ) );
    m_ui.text( number( m_score.m_total, 1 ), px + pw - 24 * s, y, 34 * s, alpha( Accent, a ), AlignE::RIGHT );
    y += 56 * s;

    // What went how: the way to get better.
    const float balance = 1.0f - clampf( r.m_balanceError / 0.5f, 0.0f, 1.0f );
    row( "Anlauf",
         number( r.m_inrunSpeed * 3.6f, 1 ) + " km/h, " +
             ( r.m_balanceError < 0.15f   ? "saubere Spur"
               : r.m_balanceError < 0.35f ? "Spur etwas unruhig"
                                          : "aus der Spur" ),
         verdict( balance ) );
    row( "Absprung", takeoffWords( r ), verdict( r.m_takeoffQuality ) );
    row( "Flug", flightWords( r ), verdict( 1.0f - clampf( r.m_postureMean / 0.5f, 0.0f, 1.0f ) ) );
    const float land = r.m_landing == LandingE::TELEMARK         ? 1.0f
                       : r.m_landing == LandingE::EARLY_TELEMARK ? 0.6f
                       : r.m_landing == LandingE::TWO_FOOTED     ? 0.45f
                                                                 : 0.0f;
    row( "Landung", landingWords( r ), verdict( land ) );
    y += 8 * s;
    std::string next = playerJumps() ? actionKey() +
                                           ": n\xC3\xA4"
                                           "chster Sprung    " +
                                           backKey() + ": Men\xC3\xBC"
                                     : "Demo \xE2\x80\x93 " + backKey() + ": Men\xC3\xBC";
    if ( m_settings.m_players > 1 && playerJumps() && !m_inCompetition )
        next = actionKey() + ": " + Race::humanName( 1 - m_jumpHuman, 2 ) + L( " ist dran", "'s turn" ) + "    " + backKey() + L( ": Men\xC3\xBC", ": menu" );
    if ( m_inCompetition )
    {
        if ( m_competition.finished() && m_games )
            next = actionKey() + L( ": weiter zum Medaillenspiegel", ": on to the medal table" );
        else if ( m_competition.finished() && m_tour && m_tourStage + 1 < TourStages )
            next = actionKey() + L( ": n\xC3\xA4" "chste Schanze: ", ": next hill: " ) + hillSpecs()[TourHills[m_tourStage + 1]].m_name;
        else if ( m_competition.finished() )
            next = actionKey() + ": zum Men\xC3\xBC";
        else if ( m_jumpHuman + 1 < m_settings.m_players && playerJumps() )
            next = actionKey() + ": " + Race::humanName( m_jumpHuman + 1, 2 ) + L( " ist dran", "'s turn" );
        else if ( m_competition.round() + 1 < Rounds )
            next = actionKey() + ": " + std::to_string( m_competition.round() + 2 ) + ". Durchgang";
        else
            next = actionKey() + ": Endstand";
    }
    if ( m_takeoffAt >= 0.0f && m_landAt > m_takeoffAt )
        next += std::string( "    " ) + ( m_gamepad ? "Y" : "C" ) + L( ": Zeitlupe", ": replay" );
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
        m_ui.text( "Deine Spr\xC3\xBCnge", hx, h - 150 * s, 20 * s, Dim );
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

void Game::drawStandings( float x, float y, float a )
{
    const float                     s = Ui::scale();
    const std::vector<CompetitorS> &field = m_competition.field();
    const std::vector<int>          order = m_competition.standings();
    const bool                      done = m_competition.finished();
    const float                     rowH = 30 * s, pw = 520 * s;
    m_ui.panel( { x, y, pw, 64 * s + rowH * field.size() }, alpha( { 10, 18, 34, 225 }, a ) );
    const std::string title = done ? "Endstand" : std::to_string( m_competition.round() + 1 ) + ". Durchgang";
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

void Game::drawPause()
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 0, 0, 0, 120 } );
    m_ui.panel( { w * 0.5f - 200 * s, h * 0.5f - 110 * s, 400 * s, 220 * s }, Glass );
    m_ui.text( "Pause", w * 0.5f, h * 0.5f - 96 * s, 48 * s, Ink, AlignE::CENTER );
    const char *items[2] = { "Weiter", "Zum Men\xC3\xBC" };
    for ( int i = 0; i < 2; ++i )
        m_ui.text( items[i], w * 0.5f, h * 0.5f - 10 * s + i * 50 * s, 32 * s, i == m_pauseItem ? Accent : Ink,
                   AlignE::CENTER );
}

void Game::drawTour( float x, float y, float a )
{
    const float s = Ui::scale();
    const float rowH = 30 * s, pw = 460 * s;
    const int   rows = static_cast<int>( m_tourRows.size() );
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

void Game::drawGames()
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( m_stateTime / 0.35f );
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), alpha( { 6, 10, 20, 150 }, a ) );
    m_ui.text( L( "WINTERSPIELE", "WINTER GAMES" ), w * 0.5f, 26 * s, 56 * s, alpha( Ink, a ), AlignE::CENTER );
    const bool        over = m_gamesStage >= GamesEvents;
    std::string       sub = over ? L( "Abschluss: der Medaillenspiegel", "Closing: the medal table" ) : L( "Das Programm", "The programme" );
    if ( !m_podiums.empty() && !over )
        sub = std::string( L( "Ergebnis ", "Result " ) ) + disciplineName( GamesProgram[m_gamesStage - 1].m_discipline );
    m_ui.text( sub, w * 0.5f, 92 * s, 26 * s, alpha( Accent, a ), AlignE::CENTER );

    // The programme: each competition, its venue and its winners.
    auto placeOf = []( const GamesEventS &ev ) -> std::string
    {
        switch ( ev.m_discipline )
        {
        case D_JUMP: return hillSpecs()[ev.m_place].m_name;
        case D_DOWNHILL:
        case D_GIANT: return downhillCourses()[ev.m_place].m_name;
        case D_BOB:
        case D_SKELETON: return bobTracks()[ev.m_place].m_name;
        case D_BIATHLON: return biathlonVenues()[ev.m_place].m_name;
        default: return curlingVenues()[ev.m_place].m_name;
        }
    };
    const float px = w * 0.5f - 600 * s, py = 136 * s, pw = 640 * s, ph = h - py - 90 * s;
    m_ui.panel( { px, py, pw, ph }, alpha( { 10, 18, 34, 225 }, a ) );
    const float rowH = std::min( 74 * s, ( ph - 24 * s ) / GamesEvents );
    for ( int i = 0; i < GamesEvents; ++i )
    {
        const GamesEventS &ev = GamesProgram[i];
        const float        y = py + 14 * s + i * rowH;
        const bool         done = i < static_cast<int>( m_podiums.size() );
        const bool         next = i == m_gamesStage;
        if ( next ) DrawRectangleRounded( { px + 8 * s, y - 4 * s, pw - 16 * s, rowH - 4 * s }, 0.2f, 4, alpha( { 255, 196, 40, 50 }, a ) );
        m_ui.text( std::to_string( i + 1 ) + ".", px + 40 * s, y, 24 * s, alpha( next ? Accent : Dim, a ), AlignE::RIGHT );
        m_ui.text( std::string( disciplineName( ev.m_discipline ) ) + "  \xC2\xB7  " + placeOf( ev ), px + 54 * s, y, 24 * s,
                   alpha( done || next ? Ink : Dim, a ) );
        if ( done )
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
                                : actionKey() + ": " + disciplineName( GamesProgram[m_gamesStage].m_discipline ) + "    " + backKey() +
                                      L( ": Spiele beenden", ": leave the games" );
    m_ui.text( go, w * 0.5f, h - 64 * s, 26 * s, alpha( Ink, a ), AlignE::CENTER );
}

}   // namespace coldgold
