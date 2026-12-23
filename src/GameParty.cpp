/**
 * @file GameParty.cpp
 * @brief The party evening "Winterabend": its screens (set up, the table between two events with the jokers, the hand-over to
 *        the player whose turn it is, the end with the ceremony) and how it runs the games' machinery. Up to four players
 *        share one machine on the hot seat: each runs his turn of the short form of an event (Sport.h, m_quick == 2), the
 *        places become points (Party.h). In --demo the computer plays every player.
 * @author Rene Weller
 */
#include "GameShared.h"

#include "Achievements.h"
#include "Lang.h"
#include "MultiPlayer.h"
#include "Race.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
const Color Panel = { 10, 18, 34, 225 };      ///< panels

/** @brief The looks of the four players: blue, red, green, orange (so the hot seat's athletes differ at a glance). */
constexpr int PartyLooks[4] = { 0, 1, 4, 6 };

/** @brief A colour with another alpha. */
Color fade( Color c, float a )
{
    c.a = static_cast<unsigned char>( clampf( a, 0.0f, 1.0f ) * static_cast<float>( c.a ) );
    return c;
}

/** @return the seconds the demo waits on a screen */
constexpr float DemoWait = 3.2f;

/**
 * @param[in] demo  the computer plays every player
 * @return how many can play at once now: one a gamepad plugged in and one the keyboard (two share it when they are two, as
 *         the sports' split screens do); the demo's computer takes any number
 */
int seatsNow( bool demo )
{
    if ( demo ) return PartyMaxPlayers;
    int pads = 0;
    for ( int i = 0; i < PartyMaxPlayers; ++i ) pads += IsGamepadAvailable( i ) ? 1 : 0;
    return std::clamp( std::max( pads + 1, 2 ), 2, PartyMaxPlayers );
}

/**
 * @param[in] p      the evening
 * @param[in] event  an event of it
 * @return how the event is run: "alle gleichzeitig" (one heat on the split screen), "paarweise", "gegeneinander", "reihum"
 */
std::string howRun( const PartyS &p, int event )
{
    const int d = p.m_events[static_cast<size_t>( event )].m_discipline;
    const int at = p.m_atOnce ? std::min( partyAtOnceOf( d, p.m_players ), p.m_seats ) : 1;
    if ( at <= 1 ) return L( "reihum auf dem hei\xC3\x9F" "en Stuhl", "in turn on the hot seat" );
    if ( d == D_CURLING || d == D_EISSTOCK ) return L( "gegeneinander \xC2\xB7 ein Spiel", "head to head \xC2\xB7 one match" );
    if ( at >= p.m_players ) return L( "alle gleichzeitig \xC2\xB7 geteiltes Bild", "all at once \xC2\xB7 split screen" );
    return std::string( L( "zu ", "in groups of " ) ) + std::to_string( at ) + L( " gleichzeitig \xC2\xB7 geteiltes Bild", " \xC2\xB7 split screen" );
}

}   // namespace

void Game::openParty()
{
    m_partyScreen = 1;
    m_partyItem = 0;
    m_games = false;
    m_party = false;
    if ( m_launch.m_party > 0 ) m_partySetup[0] = std::clamp( m_launch.m_party, 2, PartyMaxPlayers );
    m_partySetup[2] = std::clamp( m_settings.m_difficulty, 0, 2 );
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
}

void Game::partyRestore()
{
    Race::setPartyNames( {}, 0 );
    m_party = false;
    if ( m_partyKept )
    {
        m_settings.m_players = m_partyKeep[0];
        m_settings.m_difficulty = m_partyKeep[1];
        m_settings.m_female = m_partyKeep[2] != 0;
        m_settings.m_design = m_partyKeep[3];
        m_partyKept = false;
    }
}

void Game::partyLeave()
{
    if ( m_games ) endGames();
    partyRestore();
    m_partyScreen = 0;
    m_settings.m_discipline = D_PARTY;
    m_state = StateE::TITLE;
    m_stateTime = 0.0f;
    homeAt( ITEM_HOME_PARTY );
}

void Game::partyStartRun()
{
    // The player up runs his turn alone, or his group at once (Party.h: one heat on the split screen, a pair, a match): their
    // names stand for "Du" and "Spieler 1 .. 4" in every sport, the first one's look for the athlete; the same venue, the
    // same day.
    PartyS &p = m_partyData;
    std::vector<std::string> names;
    for ( const PartyPlayerS &q : p.m_p ) names.push_back( q.m_name );
    Race::setPartyNames( names, p.m_up );
    m_settings.m_players = partyGroup( p );
    m_settings.m_design = PartyLooks[std::clamp( p.m_up, 0, 3 )];
    m_gamesStage = p.m_event;
    m_settings.m_discipline = D_PARTY;
    startGamesEvent();
}

void Game::partyFinished( int place )
{
    PartyS &p = m_partyData;
    m_settings.m_discipline = D_PARTY;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
    m_partyItem = 0;
    // A group at once hands in every one's place (Game.cpp keeps them before the sport goes); the hot seat its one.
    const int        group = partyGroup( p );
    std::vector<int> mine( 1, place );
    if ( group > 1 ) mine.assign( m_partyPlaces, m_partyPlaces + group );
    if ( partyGroupDone( p, mine ) )
    {
        m_partyScreen = 3;   // the next player's turn in the same event
        return;
    }
    const int run = p.m_event;
    partyScore( p );
    // A joker that won its event.
    for ( int i = 0; i < p.m_players; ++i )
    {
        const PartyPlayerS &q = p.m_p[static_cast<size_t>( i )];
        if ( q.m_jokerEvent != run || q.m_places.empty() || q.m_places.back() <= 0 ) continue;
        bool best = true;
        for ( const PartyPlayerS &o : p.m_p )
            if ( o.m_places.back() > 0 && o.m_places.back() < q.m_places.back() ) best = false;
        if ( best ) unlockAchievement( m_settings, "PARTY_JOKER" );
    }
    m_gamesStage = p.m_event;
    if ( !partyOver( p ) )
    {
        m_partyScreen = 2;
        return;
    }
    // The evening's end: the ceremony of its winners (when ceremonies are on), then the final table.
    m_partyScreen = 4;
    m_settings.count( "parties" );
    unlockAchievement( m_settings, "PARTY_EVENING" );
    if ( p.m_players >= 4 ) unlockAchievement( m_settings, "PARTY_FULL" );
    const std::vector<int> order = partyStanding( p );
    PodiumS                podium;
    podium.m_count = std::min( 3, p.m_players );
    static const char *const codes[3] = { "", "AUT", "SUI" };
    int                      places[2] = { 0, 0 };
    for ( int k = 0; k < podium.m_count; ++k )
    {
        const int who = order[static_cast<size_t>( k )];
        podium.m_name[k] = p.m_p[static_cast<size_t>( who )].m_name;
        podium.m_human[k] = who < 2 ? who : -1;
        podium.m_nation[k] = who < 2 ? "" : codes[k];
    }
    for ( int k = 0; k < p.m_players; ++k )
        if ( order[static_cast<size_t>( k )] < 2 ) places[order[static_cast<size_t>( k )]] = k + 1;
    const int bibs[3] = { 0, 0, 0 };
    if ( ceremonies() )
        startCeremony( podium, places, bibs, std::string( L( "Winterabend \xC2\xB7 Endstand", "Winter evening \xC2\xB7 final standings" ) ), W_SUNSET, [this]() { m_stateTime = 0.0f; } );
}

void Game::updateParty( const InputS &in )
{
    if ( m_stateTime < 0.35f ) return;
    PartyS    &p = m_partyData;
    const bool demoNext = m_launch.m_demo && m_stateTime > DemoWait;
    if ( m_partyScreen == 2 || m_partyScreen == 3 ) p.m_seats = seatsNow( m_launch.m_demo );   // a pad plugged in between two events counts
    switch ( m_partyScreen )
    {
    case 1:
    {
        // Set up: players, events, the computer's strength, the fields, at once where possible; then the first table.
        const int rows = 6;
        if ( in.m_up ) m_partyItem = ( m_partyItem + rows - 1 ) % rows;
        if ( in.m_down ) m_partyItem = ( m_partyItem + 1 ) % rows;
        if ( in.m_back )
        {
            m_partyScreen = 0;
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
            return;
        }
        const int dir = ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) + ( in.m_accept && m_partyItem < 5 ? 1 : 0 );
        if ( dir != 0 )
        {
            switch ( m_partyItem )
            {
            case 0: m_partySetup[0] = 2 + ( m_partySetup[0] - 2 + 3 + dir ) % 3; break;
            case 1: m_partySetup[1] = PartyMinEvents + ( m_partySetup[1] - PartyMinEvents + ( PartyMaxEvents - PartyMinEvents + 1 ) + dir ) % ( PartyMaxEvents - PartyMinEvents + 1 ); break;
            case 2: m_partySetup[2] = ( m_partySetup[2] + DifficultyCount + dir ) % DifficultyCount; break;
            case 3: m_settings.m_female = !m_settings.m_female; break;
            case 4: m_partySetup[3] = m_partySetup[3] != 0 ? 0 : 1; break;
            default: break;
            }
        }
        if ( ( m_partyItem == 5 && in.m_accept ) || demoNext )
        {
            // The evening begins: the games' machinery with its own running order.
            if ( !m_partyKept )
            {
                m_partyKept = true;
                m_partyKeep[0] = m_settings.m_players;
                m_partyKeep[1] = m_settings.m_difficulty;
                m_partyKeep[2] = m_settings.m_female ? 1 : 0;
                m_partyKeep[3] = m_settings.m_design;
            }
            m_settings.m_difficulty = m_partySetup[2];
            m_settings.m_players = 1;
            partyBegin( p, m_partySetup[0], m_partySetup[1], m_launch.m_demo ? 7u : m_round * 29u + 5u + static_cast<unsigned>( m_time * 10.0f ), m_settings.m_female, m_partySetup[2],
                        m_partySetup[3] != 0 );
            if ( const char *list = std::getenv( "COLDGOLD_PARTY_EVENTS" ) )
            {
                // For the screenshots: the evening's sports by their numbers ("13,15,14").
                std::vector<int> wanted;
                for ( const char *at = list; *at; )
                {
                    char *end = nullptr;
                    const long d = std::strtol( at, &end, 10 );
                    if ( end == at ) break;
                    if ( std::find( partySports().begin(), partySports().end(), static_cast<int>( d ) ) != partySports().end() ) wanted.push_back( static_cast<int>( d ) );
                    at = *end == ',' ? end + 1 : end;
                }
                if ( !wanted.empty() ) partySetEvents( p, wanted );
            }
            p.m_seats = seatsNow( m_launch.m_demo );
            startGames();
            m_party = true;
            m_season = false;
            m_career = false;
            m_gamesGrand = false;
            m_gamesStage = 0;
            m_gamesSeed = p.m_seed;
            m_settings.m_discipline = D_PARTY;
            m_partyScreen = 2;
            m_partyItem = 0;
            m_stateTime = 0.0f;
            m_state = StateE::GAMES;
        }
        break;
    }
    case 2:
    {
        // The table between two events: the standing, what is next, and each player's joker on the row below the start.
        const int rows = 1 + p.m_players;
        if ( in.m_up ) m_partyItem = ( m_partyItem + rows - 1 ) % rows;
        if ( in.m_down ) m_partyItem = ( m_partyItem + 1 ) % rows;
        if ( in.m_back )
        {
            partyLeave();
            return;
        }
        if ( m_launch.m_demo && m_stateTime > 1.2f && p.m_event == 2 && !p.m_jokerNow[1] && !p.m_p[1].m_jokerUsed ) partyJokerToggle( p, 1 );   // the demo plays a joker
        if ( in.m_accept && m_partyItem > 0 )
        {
            partyJokerToggle( p, m_partyItem - 1 );
            return;
        }
        if ( ( in.m_accept && m_partyItem == 0 ) || demoNext )
        {
            p.m_up = 0;
            m_partyScreen = 3;
            m_stateTime = 0.0f;
        }
        break;
    }
    case 3:
        // The hand-over: the player up takes the controls.
        if ( in.m_back )
        {
            m_partyScreen = 2;
            m_partyItem = 0;
            m_stateTime = 0.0f;
            return;
        }
        if ( in.m_accept || ( m_launch.m_demo && m_stateTime > DemoWait * 0.6f ) )
        {
            m_partyScreen = 2;   // the sport takes over; this is where the evening comes back to
            partyStartRun();
        }
        break;
    case 4:
        if ( in.m_accept || in.m_back || ( m_launch.m_demo && m_stateTime > DemoWait * 2.0f ) ) partyLeave();
        break;
    default: break;
    }
}

void Game::drawParty()
{
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float a = smooth01( m_stateTime / 0.35f );
    const PartyS &p = m_partyData;
    const std::string act = actionKey(), back = backKey();
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), fade( { 6, 10, 20, 175 }, a ) );
    // A player's chip: his colour, a ring when it is his turn.
    auto chip = [&]( int player, float x, float y, float size, bool ring )
    {
        DrawCircleV( { x, y }, size, fade( playerColor( player ), a ) );
        if ( ring ) DrawCircleLines( static_cast<int>( x ), static_cast<int>( y ), size + 4 * s, fade( Ink, a ) );
        m_ui.text( std::to_string( player + 1 ), x, y - size * 0.62f, size * 1.3f, fade( { 20, 20, 24, 255 }, a ), AlignE::CENTER );
    };
    auto wrapped = [&]( const std::string &text, float x, float y, float width, float size, Color col )
    {
        std::string line;
        size_t      i = 0;
        while ( i < text.size() )
        {
            size_t e = text.find( ' ', i );
            if ( e == std::string::npos ) e = text.size();
            const std::string word = text.substr( i, e - i );
            const std::string tryLine = line.empty() ? word : line + " " + word;
            if ( !line.empty() && m_ui.width( tryLine, size ) > width )
            {
                m_ui.text( line, x, y, size, col );
                y += size * 1.3f;
                line = word;
            }
            else
                line = tryLine;
            i = e + 1;
        }
        if ( !line.empty() )
        {
            m_ui.text( line, x, y, size, col );
            y += size * 1.3f;
        }
        return y;
    };
    auto fitted = [&]( const std::string &text, float x, float y, float size, float width, Color col, AlignE align = AlignE::LEFT )
    {
        const float k = m_ui.width( text, size );
        const float use = k > width ? size * width / k : size;
        m_ui.text( text, x, y + ( size - use ) * 0.5f, use, col, align );
    };

    switch ( m_partyScreen )
    {
    case 1:
    {
        m_ui.text( L( "WINTERABEND", "WINTER EVENING" ), w * 0.5f, 26 * s, 60 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( L( "Bis zu vier Spieler an einem Ger\xC3\xA4t \xE2\x80\x93 kurze Wettk\xC3\xA4mpfe, Punkte, ein Joker pro Kopf", "Up to four players on one machine: short events, points, one joker each" ), w * 0.5f, 98 * s, 24 * s,
                   fade( Accent, a ), AlignE::CENTER );
        const float px = w * 0.5f - 600 * s, py = 156 * s, pw = 700 * s, rh = 66 * s;
        const bool  atOnce = m_partySetup[3] != 0;
        m_ui.panel( { px, py, pw, 6 * rh + 20 * s }, fade( Panel, a ) );
        const std::string rows[6] = { std::string( L( "Spieler:  \xE2\x80\xB9 ", "Players:  \xE2\x80\xB9 " ) ) + std::to_string( m_partySetup[0] ) + " \xE2\x80\xBA",
                                      std::string( L( "Wettk\xC3\xA4mpfe:  \xE2\x80\xB9 ", "Events:  \xE2\x80\xB9 " ) ) + std::to_string( m_partySetup[1] ) + " \xE2\x80\xBA",
                                      std::string( L( "Computer-Felder:  \xE2\x80\xB9 ", "Computer fields:  \xE2\x80\xB9 " ) ) + ( m_partySetup[2] <= 0 ? L( "Einsteiger", "Beginner" ) : m_partySetup[2] == 1 ? "Normal" : L( "Profi", "Expert" ) ) + " \xE2\x80\xBA",
                                      std::string( L( "Felder:  \xE2\x80\xB9 ", "Fields:  \xE2\x80\xB9 " ) ) + ( m_settings.m_female ? L( "Frauen", "women" ) : L( "M\xC3\xA4nner", "men" ) ) + " \xE2\x80\xBA",
                                      std::string( L( "Gleichzeitig, wo m\xC3\xB6glich:  \xE2\x80\xB9 ", "At once where possible:  \xE2\x80\xB9 " ) ) + ( atOnce ? L( "an", "on" ) : L( "aus", "off" ) ) + " \xE2\x80\xBA",
                                      L( "Den Abend beginnen", "Begin the evening" ) };
        for ( int i = 0; i < 6; ++i )
        {
            const float y = py + 10 * s + i * rh;
            if ( i == m_partyItem ) DrawRectangleRounded( { px + 8 * s, y, pw - 16 * s, rh - 8 * s }, 0.25f, 4, fade( { 255, 196, 40, 60 }, a ) );
            fitted( rows[i], px + 30 * s, y + 12 * s, 32 * s, pw - 60 * s, fade( i == m_partyItem ? Ink : Dim, a ) );
        }
        // The players as they will sit: a chip each and what they play with in a heat of all of them (a pad each in the order
        // they are plugged in, one at the keyboard; on the hot seat they pass the controls on).
        const float rx = px + pw + 30 * s, rw = 500 * s;
        m_ui.panel( { rx, py, rw, 6 * rh + 20 * s }, fade( Panel, a ) );
        SeatsS seats;
        seats.assign( m_partySetup[0] );
        for ( int i = 0; i < m_partySetup[0]; ++i )
        {
            const float y = py + 30 * s + i * 50 * s;
            chip( i, rx + 44 * s, y + 16 * s, 17 * s, false );
            m_ui.text( std::string( L( "Spieler ", "Player " ) ) + std::to_string( i + 1 ), rx + 80 * s, y, 28 * s, fade( Ink, a ) );
            const std::string device = !atOnce ? std::string( L( "reihum am Ger\xC3\xA4t", "in turn at the machine" ) )
                                       : m_launch.m_demo ? std::string( L( "Computer", "Computer" ) ) : seats.label( i, m_partySetup[0] );
            fitted( device, rx + rw - 24 * s, y + 4 * s, 20 * s, rw - 260 * s, fade( Dim, a ), AlignE::RIGHT );
        }
        wrapped( atOnce ? L( "Skicross und Shorttrack fahren alle gleichzeitig im geteilten Bild, Eisschnelllauf paarweise, Curling und Eisstock zu zweit gegeneinander "
                             "\xE2\x80\x93 ein Gamepad je Spieler, einer an der Tastatur. Alles andere reihum auf dem hei\xC3\x9F" "en Stuhl. Zehn Punkte f\xC3\xBCr den Besten, "
                             "danach 7, 5 und 3; ein Joker pro Kopf verdoppelt.",
                             "Ski cross and short track run everybody at once on a split screen, speed skating in pairs, curling and Eisstock two head to head: a "
                             "gamepad each, one at the keyboard. Everything else in turn on the hot seat. Ten points for the best, then 7, 5 and 3; one joker each doubles." )
                         : L( "Reihum auf dem hei\xC3\x9F" "en Stuhl: einer spielt, die anderen schauen zu. Zehn Punkte f\xC3\xBCr den Besten, danach 7, 5 und 3. Jeder hat einen Joker: doppelte Punkte f\xC3\xBCr ein Ereignis.",
                              "On the hot seat: one plays, the others watch. Ten points for the best, then 7, 5 and 3. Everyone has one joker: double points for one event." ),
                  rx + 24 * s, py + 46 * s + static_cast<float>( m_partySetup[0] ) * 50 * s, rw - 48 * s, 16 * s, fade( Dim, a ) );
        m_ui.text( act + L( ": \xC3\xA4ndern / weiter    ", ": change / on    " ) + back + L( ": zur\xC3\xBC" "ck", ": back" ), w * 0.5f, h - 56 * s, 24 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 2:
    {
        const bool over = partyOver( p );
        const int  shown = std::min( p.m_event + 1, static_cast<int>( p.m_events.size() ) );
        m_ui.text( L( "WINTERABEND", "WINTER EVENING" ), w * 0.5f, 14 * s, 44 * s, fade( Ink, a ), AlignE::CENTER );
        m_ui.text( over ? std::string( L( "Endstand", "Final standing" ) )
                        : std::string( L( "Wettkampf ", "Event " ) ) + std::to_string( shown ) + L( " von ", " of " ) + std::to_string( p.m_events.size() ),
                   w * 0.5f, 64 * s, 24 * s, fade( Accent, a ), AlignE::CENTER );
        // The line about the event that was just run.
        if ( p.m_event > 0 )
        {
            DrawRectangleRounded( { 20 * s, 98 * s, w - 40 * s, 30 * s }, 0.3f, 4, fade( { 232, 224, 200, 235 }, a ) );
            fitted( partyResultLine( p, p.m_event - 1 ), 36 * s, 102 * s, 21 * s, w - 80 * s, fade( { 28, 24, 20, 255 }, a ) );
        }
        // The standing.
        const float px = 20 * s, py = 142 * s, pw = 700 * s, ph = h - py - 90 * s;
        m_ui.panel( { px, py, pw, ph }, fade( Panel, a ) );
        m_ui.text( L( "Punkte", "Points" ), px + pw - 24 * s, py + 8 * s, 16 * s, fade( Dim, a ), AlignE::RIGHT );
        m_ui.text( L( "zuletzt", "last" ), px + pw - 150 * s, py + 8 * s, 16 * s, fade( Dim, a ), AlignE::RIGHT );
        const std::vector<int> order = partyStanding( p );
        const float            rh = std::min( 72 * s, ( ph - 44 * s - 56 * s - ( 1.0f + static_cast<float>( p.m_players ) ) * 0.0f ) / static_cast<float>( p.m_players ) );
        for ( int k = 0; k < p.m_players; ++k )
        {
            const int          who = order[static_cast<size_t>( k )];
            const PartyPlayerS &q = p.m_p[static_cast<size_t>( who )];
            const float        y = py + 34 * s + k * rh;
            DrawRectangleRounded( { px + 8 * s, y, pw - 16 * s, rh - 8 * s }, 0.2f, 4, fade( { 255, 255, 255, 16 }, a ) );
            m_ui.text( std::to_string( k + 1 ) + ".", px + 46 * s, y + rh * 0.5f - 18 * s, 30 * s, fade( k == 0 ? Accent : Ink, a ), AlignE::RIGHT );
            chip( who, px + 82 * s, y + rh * 0.5f - 4 * s, 17 * s, false );
            m_ui.text( q.m_name, px + 114 * s, y + rh * 0.5f - 20 * s, 32 * s, fade( Ink, a ) );
            // The joker: played in an event (its number), still in the hand, or put on the next event.
            std::string joker = q.m_jokerUsed ? std::string( L( "Joker: Ereignis ", "Joker: event " ) ) + std::to_string( q.m_jokerEvent + 1 )
                                              : p.m_jokerNow[who] ? std::string( L( "JOKER AUF DER N\xC3\xA4" "CHSTEN!", "JOKER ON THE NEXT!" ) ) : std::string( L( "Joker bereit", "joker ready" ) );
            m_ui.text( joker, px + 116 * s, y + rh * 0.5f + 14 * s, 15 * s, fade( p.m_jokerNow[who] ? Accent : Dim, a ) );
            if ( !q.m_gained.empty() ) m_ui.text( "+" + std::to_string( q.m_gained.back() ), px + pw - 150 * s, y + rh * 0.5f - 16 * s, 28 * s, fade( q.m_gained.back() >= 10 ? Accent : Dim, a ), AlignE::RIGHT );
            m_ui.text( std::to_string( q.m_points ), px + pw - 24 * s, y + rh * 0.5f - 20 * s, 36 * s, fade( Ink, a ), AlignE::RIGHT );
        }
        // The evening's programme and what is next.
        const float rx = px + pw + 20 * s, rw = w - rx - 20 * s;
        m_ui.panel( { rx, py, rw, ph }, fade( Panel, a ) );
        float y = py + 12 * s;
        if ( !over )
        {
            const PartyEventS &e = p.m_events[static_cast<size_t>( p.m_event )];
            m_ui.text( L( "Als N\xC3\xA4" "chstes", "Next" ), rx + 20 * s, y, 18 * s, fade( Dim, a ) );
            y += 24 * s;
            fitted( disciplineName( e.m_discipline ), rx + 20 * s, y, 34 * s, rw - 40 * s, fade( Accent, a ) );
            y += 42 * s;
            const std::string nation = careerPlaceNation( e.m_discipline, e.m_place );
            fitted( careerPlaceName( e.m_discipline, e.m_place ) + ( nation.empty() ? "" : "  (" + nation + ")" ), rx + 20 * s, y, 21 * s, rw - 40 * s, fade( Ink, a ) );
            y += 30 * s;
            fitted( howRun( p, p.m_event ), rx + 20 * s, y, 19 * s, rw - 40 * s, fade( { 140, 205, 255, 255 }, a ) );
            y += 28 * s;
            y = wrapped( partyEventLine( e.m_discipline, p.m_seed / 3u + static_cast<unsigned>( p.m_event ) ), rx + 20 * s, y, rw - 40 * s, 19 * s, fade( Dim, a ) );
            y += 10 * s;
        }
        for ( size_t i = 0; i < p.m_events.size(); ++i )
        {
            const bool done = static_cast<int>( i ) < p.m_event, next = static_cast<int>( i ) == p.m_event;
            if ( y > py + ph - 130 * s ) break;
            fitted( std::to_string( i + 1 ) + ".  " + disciplineName( p.m_events[i].m_discipline ), rx + 20 * s, y, 18 * s, rw - 90 * s, fade( next ? Accent : done ? Ink : Dim, a ) );
            if ( done )
            {
                const float t = 18 * s;
                DrawLineEx( { rx + rw - 40 * s + t * 0.08f, y + t * 0.58f }, { rx + rw - 40 * s + t * 0.38f, y + t * 0.86f }, t * 0.11f, fade( goodColor(), a ) );
                DrawLineEx( { rx + rw - 40 * s + t * 0.38f, y + t * 0.86f }, { rx + rw - 40 * s + t * 0.92f, y + t * 0.22f }, t * 0.11f, fade( goodColor(), a ) );
            }
            y += 24 * s;
        }
        // The menu below the programme: start, and the jokers.
        if ( !over )
        {
            float my = py + ph - 6 * s - ( 1.0f + static_cast<float>( p.m_players ) ) * 26 * s;
            for ( int i = 0; i < 1 + p.m_players; ++i )
            {
                const float yy = my + static_cast<float>( i ) * 26 * s;
                if ( i == m_partyItem ) DrawRectangleRounded( { rx + 8 * s, yy - 2 * s, rw - 16 * s, 25 * s }, 0.25f, 4, fade( { 255, 196, 40, 60 }, a ) );
                std::string text;
                if ( i == 0 )
                    text = L( "Los: der Wettkampf beginnt", "Go: the event begins" );
                else
                {
                    const PartyPlayerS &q = p.m_p[static_cast<size_t>( i - 1 )];
                    text = std::string( L( "Joker ", "Joker " ) ) + q.m_name + ( q.m_jokerUsed ? L( ": gespielt", ": played" ) : p.m_jokerNow[i - 1] ? L( ": AUF DEM TISCH", ": ON THE TABLE" ) : L( ": setzen", ": play" ) );
                }
                fitted( text, rx + 22 * s, yy, 19 * s, rw - 44 * s, fade( i == m_partyItem ? Ink : Dim, a * ( i > 0 && p.m_p[static_cast<size_t>( i - 1 )].m_jokerUsed ? 0.5f : 1.0f ) ) );
            }
        }
        m_ui.text( act + L( ": w\xC3\xA4hlen    Pfeile: Eintrag    ", ": choose    arrows: entry    " ) + back + L( ": Abend beenden", ": end the evening" ), w * 0.5f, h - 40 * s, 20 * s, fade( Dim, a ), AlignE::CENTER );
        break;
    }
    case 3:
    {
        // The hand-over: a card in the player's colour (a group at once: a band of each one's colour).
        const int          who = std::clamp( p.m_up, 0, p.m_players - 1 );
        const int          group = partyGroup( p );
        const PartyEventS &e = p.m_events[static_cast<size_t>( std::min( p.m_event, static_cast<int>( p.m_events.size() ) - 1 ) )];
        for ( int k = 0; k < group; ++k )
        {
            const float x0 = w * static_cast<float>( k ) / static_cast<float>( group ), x1 = w * static_cast<float>( k + 1 ) / static_cast<float>( group );
            DrawRectangle( static_cast<int>( x0 ), static_cast<int>( h * 0.28f ), static_cast<int>( x1 - x0 ) + 1, static_cast<int>( h * 0.30f ), fade( playerColor( who + k ), a * 0.88f ) );
        }
        m_ui.text( std::string( L( "WETTKAMPF ", "EVENT " ) ) + std::to_string( p.m_event + 1 ) + "/" + std::to_string( p.m_events.size() ) + "  \xC2\xB7  " + disciplineName( e.m_discipline ), w * 0.5f, 60 * s, 40 * s,
                   fade( Ink, a ), AlignE::CENTER );
        const std::string nation = careerPlaceNation( e.m_discipline, e.m_place );
        m_ui.text( careerPlaceName( e.m_discipline, e.m_place ) + ( nation.empty() ? "" : "  (" + nation + ")" ), w * 0.5f, 112 * s, 26 * s, fade( Accent, a ), AlignE::CENTER );
        if ( group <= 1 )
        {
            m_ui.text( p.m_p[static_cast<size_t>( who )].m_name, w * 0.5f, h * 0.28f + 24 * s, 84 * s, fade( { 20, 20, 24, 255 }, a ), AlignE::CENTER );
            m_ui.text( L( "ist dran", "is up" ), w * 0.5f, h * 0.28f + 124 * s, 36 * s, fade( { 20, 20, 24, 255 }, a ), AlignE::CENTER );
            m_ui.text( L( "Das Ger\xC3\xA4t geht an diesen Spieler (Tastatur oder Gamepad)", "Pass the controls to this player (keyboard or gamepad)" ), w * 0.5f, h * 0.62f, 24 * s, fade( Dim, a ), AlignE::CENTER );
            if ( p.m_jokerNow[who] ) m_ui.text( L( "JOKER: doppelte Punkte!", "JOKER: double points!" ), w * 0.5f, h * 0.62f + 40 * s, 34 * s, fade( Accent, a ), AlignE::CENTER );
        }
        else
        {
            // Each one's name on his band and what he plays with below it; the way it runs under the card.
            SeatsS seats;
            seats.assign( group );
            std::string jokers;
            for ( int k = 0; k < group; ++k )
            {
                const float cx = w * ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( group ), cw = w / static_cast<float>( group ) - 24 * s;
                fitted( p.m_p[static_cast<size_t>( who + k )].m_name, cx, h * 0.28f + 40 * s, 64 * s, cw, fade( { 20, 20, 24, 255 }, a ), AlignE::CENTER );
                fitted( m_launch.m_demo ? std::string( L( "Computer", "Computer" ) ) : seats.label( k, group ), cx, h * 0.28f + 124 * s, 26 * s, cw, fade( { 20, 20, 24, 255 }, a ), AlignE::CENTER );
                if ( p.m_jokerNow[who + k] ) jokers += ( jokers.empty() ? "" : ", " ) + p.m_p[static_cast<size_t>( who + k )].m_name;
            }
            m_ui.text( std::string( L( "Jeder an seinem Ger\xC3\xA4t  \xC2\xB7  ", "Each at his own controls  \xC2\xB7  " ) ) + howRun( p, p.m_event ), w * 0.5f, h * 0.62f, 24 * s, fade( Dim, a ), AlignE::CENTER );
            if ( !jokers.empty() ) fitted( std::string( L( "JOKER: doppelte Punkte f\xC3\xBCr ", "JOKER: double points for " ) ) + jokers, w * 0.5f, h * 0.62f + 40 * s, 34 * s, w - 80 * s, fade( Accent, a ), AlignE::CENTER );
        }
        // The others on the sofa.
        for ( int i = 0; i < p.m_players; ++i )
        {
            const float x = w * 0.5f + ( static_cast<float>( i ) - static_cast<float>( p.m_players - 1 ) * 0.5f ) * 150 * s;
            chip( i, x, h * 0.80f, 18 * s, i >= who && i < who + group );
            m_ui.text( std::to_string( p.m_p[static_cast<size_t>( i )].m_points ) + L( " P.", " pts" ), x, h * 0.80f + 28 * s, 18 * s, fade( Dim, a ), AlignE::CENTER );
        }
        m_ui.text( act + L( ": los    ", ": go    " ) + back + L( ": zur\xC3\xBC" "ck zur Tabelle", ": back to the table" ), w * 0.5f, h - 48 * s, 24 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    case 4:
    {
        // The end: the winner, the table with the places of every event.
        const std::vector<int> order = partyStanding( p ), top = partyWinners( p );
        m_ui.text( L( "DER ABEND IST GELAUFEN", "THE EVENING IS OVER" ), w * 0.5f, 18 * s, 50 * s, fade( Ink, a ), AlignE::CENTER );
        DrawRectangleRounded( { 20 * s, 84 * s, w - 40 * s, 40 * s }, 0.25f, 4, fade( { 232, 224, 200, 240 }, a ) );
        fitted( partyFinalLine( p ), 36 * s, 91 * s, 28 * s, w - 80 * s, fade( { 28, 24, 20, 255 }, a ) );
        const float px = 20 * s, py = 138 * s, pw = w - 40 * s, ph = h - py - 90 * s;
        m_ui.panel( { px, py, pw, ph }, fade( Panel, a ) );
        const int   events = static_cast<int>( p.m_events.size() );
        const float nameW = 250 * s, colW = std::min( 96 * s, ( pw - nameW - 200 * s ) / static_cast<float>( std::max( events, 1 ) ) );
        for ( int e = 0; e < events; ++e )
        {
            fitted( disciplineName( p.m_events[static_cast<size_t>( e )].m_discipline ), px + nameW + static_cast<float>( e ) * colW + colW * 0.5f, py + 8 * s, 14 * s, colW - 6 * s, fade( Dim, a ), AlignE::CENTER );
        }
        m_ui.text( L( "Punkte", "Points" ), px + pw - 24 * s, py + 8 * s, 16 * s, fade( Dim, a ), AlignE::RIGHT );
        const float rh = std::min( 80 * s, ( ph - 44 * s ) / static_cast<float>( p.m_players ) );
        for ( int k = 0; k < p.m_players; ++k )
        {
            const int          who = order[static_cast<size_t>( k )];
            const PartyPlayerS &q = p.m_p[static_cast<size_t>( who )];
            const bool         winner = std::find( top.begin(), top.end(), who ) != top.end();
            const float        y = py + 34 * s + k * rh;
            DrawRectangleRounded( { px + 8 * s, y, pw - 16 * s, rh - 8 * s }, 0.2f, 4, fade( winner ? Color{ 255, 196, 40, 50 } : Color{ 255, 255, 255, 16 }, a ) );
            m_ui.text( std::to_string( k + 1 ) + ".", px + 46 * s, y + rh * 0.5f - 18 * s, 30 * s, fade( winner ? Accent : Ink, a ), AlignE::RIGHT );
            chip( who, px + 82 * s, y + rh * 0.5f - 4 * s, 17 * s, false );
            m_ui.text( q.m_name, px + 112 * s, y + rh * 0.5f - 20 * s, 30 * s, fade( Ink, a ) );
            for ( int e = 0; e < events; ++e )
            {
                const float x = px + nameW + static_cast<float>( e ) * colW + colW * 0.5f;
                const int   place = e < static_cast<int>( q.m_places.size() ) ? q.m_places[static_cast<size_t>( e )] : 0;
                const int   gain = e < static_cast<int>( q.m_gained.size() ) ? q.m_gained[static_cast<size_t>( e )] : 0;
                m_ui.text( place > 0 ? std::to_string( place ) + "." : std::string( "\xE2\x80\x93" ), x, y + rh * 0.5f - 22 * s, 22 * s, fade( place == 1 ? Accent : Ink, a ), AlignE::CENTER );
                m_ui.text( "+" + std::to_string( gain ) + ( q.m_jokerEvent == e ? " J" : "" ), x, y + rh * 0.5f + 4 * s, 16 * s, fade( q.m_jokerEvent == e ? Accent : Dim, a ), AlignE::CENTER );
            }
            m_ui.text( std::to_string( q.m_points ), px + pw - 24 * s, y + rh * 0.5f - 22 * s, 40 * s, fade( winner ? Accent : Ink, a ), AlignE::RIGHT );
        }
        m_ui.text( std::string( "J = Joker    " ) + act + L( ": zum Men\xC3\xBC", ": to the menu" ), w * 0.5f, h - 56 * s, 24 * s, fade( Ink, a ), AlignE::CENTER );
        break;
    }
    default: break;
    }
}

}   // namespace coldgold
