/**
 * @file GameTitle.cpp
 * @brief The title menu: its items, the keys and buttons being bound, and the start of a sport.
 * @author Rene Weller
 */
#include "GameShared.h"

#include "Biathlon.h"
#include "Bob.h"
#include "Commentary.h"
#include "Curling.h"
#include "FramePace.h"
#include "Downhill.h"
#include "Achievements.h"
#include "Athletes.h"
#include "Broadcast.h"
#include "ResortDress.h"
#include "Lang.h"
#include "LoadTimes.h"
#include "Physics.h"
#include "Puff.h"
#include "MultiPlayer.h"
#include "SportRegistry.h"
#include "Rumble.h"
#include "Steam.h"

#include <rlgl.h>

#include <algorithm>
#include <ctime>
#include <cstdio>
#include <filesystem>

namespace coldgold
{

std::vector<int> Game::titleItems() const
{
    if ( m_menuPage == 1 )
        return { ITEM_OPT_VOLUME, ITEM_OPT_LANGUAGE, ITEM_OPT_GRAPHICS, ITEM_OPT_FRAMERATE, ITEM_OPT_DISPLAY, ITEM_OPT_VIBRATION, ITEM_OPT_DEADZONE,
                 ITEM_OPT_SENSITIVITY, ITEM_OPT_GHOST, ITEM_OPT_GHOSTS, ITEM_OPT_SLOWMO, ITEM_OPT_TAKEOFF, ITEM_OPT_GATE, ITEM_OPT_GUIDE, ITEM_OPT_ASSIST, ITEM_OPT_HUDSCALE, ITEM_OPT_COLORS,
                 ITEM_OPT_MUSIC, ITEM_OPT_MUSIC_VOLUME, ITEM_OPT_COMMENTARY, ITEM_OPT_VOICE_VOLUME, ITEM_OPT_SUBTITLES, ITEM_OPT_RECAP, ITEM_OPT_FPS, ITEM_OPT_KEYS, ITEM_OPT_PAD, ITEM_ACHIEVEMENTS, ITEM_STATS, ITEM_BACK };
    if ( m_menuPage == 3 || m_menuPage == 4 ) return { ITEM_BACK };
    if ( m_menuPage == 2 )
    {
        std::vector<int> keys;
        for ( int i = 0; i < KA_COUNT; ++i ) keys.push_back( ITEM_KEY_FIRST + i );
        keys.push_back( ITEM_KEY_RESET );
        keys.push_back( ITEM_BACK );
        return keys;
    }
    if ( m_menuPage == 5 )
    {
        std::vector<int> pad;
        for ( int i = 0; i < PA_COUNT; ++i ) pad.push_back( ITEM_PAD_FIRST + i );
        pad.push_back( ITEM_PAD_RESET );
        pad.push_back( ITEM_BACK );
        return pad;
    }
    if ( m_settings.m_discipline == 0 )
        return { ITEM_DISCIPLINE, ITEM_TRAINING, ITEM_COMPETITION, ITEM_TEAM, ITEM_NORDIC, ITEM_TOUR, ITEM_DAILY, ITEM_TUTORIAL, ITEM_TUTORIAL_NORDIC,
                 ITEM_HILL, ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_VIEW, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_GAMES )
        return { ITEM_DISCIPLINE, ITEM_COURSE, ITEM_START, ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_SEASON )
        return { ITEM_DISCIPLINE, ITEM_START, ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_PARTY )
        return { ITEM_DISCIPLINE, ITEM_START, ITEM_OPTIONS, ITEM_QUIT };   // its players, events, difficulty and fields are set up on its own screen
    if ( m_settings.m_discipline == D_CAREER )
        return { ITEM_DISCIPLINE, ITEM_START, ITEM_OPTIONS, ITEM_QUIT };   // the athlete, his difficulty and look are made in the career
    // The other disciplines: the race, then the drill (where there is one) and the day's challenge.
    std::vector<int> items = { ITEM_DISCIPLINE, ITEM_COURSE, ITEM_START };
    if ( tutorialOf( m_settings.m_discipline ) ) items.push_back( ITEM_TUTORIAL );   // hidden while there is none
    if ( hasDrill( m_settings.m_discipline ) ) items.push_back( ITEM_TRAINING );
    if ( hasDaily( m_settings.m_discipline ) ) items.push_back( ITEM_DAILY );
    if ( m_settings.m_discipline == D_CURLING ) items.push_back( ITEM_ENDS );
    if ( m_settings.m_discipline == D_EISSTOCK ) items.push_back( ITEM_SCORING );
    if ( m_settings.m_discipline == D_BOB || m_settings.m_discipline == D_SKELETON || m_settings.m_discipline == D_LUGE )
        items.push_back( ITEM_SLEDSTEER );
    for ( int i : { ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_OPTIONS, ITEM_QUIT } ) items.push_back( i );
    return items;
}

int Game::openerIndex( int from ) const
{
    // The item on the page now shown that opened the page left (keys, gamepad, achievements: options; options: the
    // menu).
    const std::vector<int> page = titleItems();
    const int              opener = from == 2   ? ITEM_OPT_KEYS
                                    : from == 3 ? ITEM_ACHIEVEMENTS
                                    : from == 4 ? ITEM_STATS
                                    : from == 5 ? ITEM_OPT_PAD
                                                : ITEM_OPTIONS;
    const auto             at = std::find( page.begin(), page.end(), opener );
    return at != page.end() ? static_cast<int>( at - page.begin() ) : static_cast<int>( page.size() ) - 2;
}

void Game::waitForKey()
{
    // The next key pressed becomes the action's; Escape or Backspace leave it as it was. Keys the game needs for
    // itself (pause, full screen) cannot be taken. A key another action had goes over to it in exchange.
    for ( int k = GetKeyPressed(); k != 0; k = GetKeyPressed() )
    {
        if ( k == KEY_ESCAPE || k == KEY_BACKSPACE )
        {
            m_keyWait = -1;
            return;
        }
        if ( k == KEY_P || k == KEY_F11 ) continue;
        for ( int j = 0; j < KA_COUNT; ++j )
            if ( j != m_keyWait && m_settings.m_keys[j] == k ) m_settings.m_keys[j] = m_settings.m_keys[m_keyWait];
        m_settings.m_keys[m_keyWait] = k;
        m_input.setKeys( m_settings.m_keys );
        m_keyWait = -1;
        return;
    }
}

void Game::waitForButton( const InputS &in )
{
    // The next bindable gamepad button pressed becomes the action's; Escape, Backspace or a direction (the d-pad, the
    // stick, the arrows) leave it as it was. A button another action had goes over to it in exchange, so every action
    // keeps a button of its own.
    if ( IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_BACKSPACE ) || in.m_up || in.m_down || in.m_left || in.m_right )
    {
        m_padWait = -1;
        return;
    }
    const int b = m_input.pressedPadButton();
    if ( b < 0 ) return;
    for ( int j = 0; j < PA_COUNT; ++j )
        if ( j != m_padWait && m_settings.m_pad[j] == b ) m_settings.m_pad[j] = m_settings.m_pad[m_padWait];
    m_settings.m_pad[m_padWait] = b;
    m_input.setPad( m_settings.m_pad );
    m_padWait = -1;
}

int Game::pickerPlaces() const
{
    const int d = m_settings.m_discipline;
    if ( d == D_GAMES || d == D_SEASON || d == D_CAREER || d == D_PARTY ) return 0;
    const int n = d == D_JUMP ? static_cast<int>( hillSpecs().size() ) : placeCount();
    return n > 8 || ( ( m_launch.m_picker || m_tech ) && n > 1 ) ? n : 0;   // up to eight places the entry cycles with left and right as it always did
}

void Game::openPlacePick()
{
    m_placePick = true;
    m_placeCursor = m_settings.m_discipline == D_JUMP ? m_settings.m_hill : placeChoice();
    m_placeScroll = 0;
}

void Game::updatePlacePick( const InputS &in )
{
    const int         n = std::max( 1, pickerPlaces() );
    const SportInfoS *info = sportInfo( m_settings.m_discipline );
    const int         sub = info && info->m_placeSub > 1 ? info->m_placeSub : 1;   // distances per venue: a second choice on the row
    if ( sub > 1 )
    {
        // Up and down walk the venues (the distance stays), left and right choose the distance of the row.
        const int venues = std::max( 1, n / sub ), venue = m_placeCursor / sub, at = m_placeCursor % sub;
        const int v = ( venue + venues + ( in.m_down ? 1 : 0 ) - ( in.m_up ? 1 : 0 ) ) % venues;
        const int d = ( at + sub + ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) ) % sub;
        m_placeCursor = v * sub + d;
    }
    else
    {
        if ( in.m_up ) m_placeCursor = ( m_placeCursor + n - 1 ) % n;
        if ( in.m_down ) m_placeCursor = ( m_placeCursor + 1 ) % n;
        if ( in.m_left ) m_placeCursor = std::max( 0, m_placeCursor - 8 );
        if ( in.m_right ) m_placeCursor = std::min( n - 1, m_placeCursor + 8 );
    }
    m_placeCursor = std::clamp( m_placeCursor, 0, n - 1 );
    if ( in.m_back )
    {
        m_placePick = false;
        return;
    }
    if ( !in.m_accept ) return;
    m_placePick = false;
    if ( m_settings.m_discipline == D_JUMP )
    {
        m_settings.m_hill = m_placeCursor;
        loadHill( m_settings.m_hill );
    }
    else
        placeChoice() = m_placeCursor;
}

bool Game::offerJumpTutorial( int item )
{
    const int kind = item == ITEM_NORDIC ? D_NORDIC : D_JUMP;
    const auto it = m_settings.m_tutorial.find( kind );
    if ( m_launch.m_demo || m_settings.m_players > 1 || ( it != m_settings.m_tutorial.end() && it->second != TUT_UNSEEN ) ) return false;
    m_tutorOffer = 0;
    m_tutorKind = kind;
    m_tutorItem = item;
    return true;
}

void Game::startNordicCombined()
{
    // The Nordic combined: one competition jump, then the pursuit on the cross-country course.
    m_inCompetition = true;
    m_nordic = true;
    m_competition.start( m_settings.m_difficulty, m_settings.m_female, m_round * 5u + 17u + static_cast<unsigned>( m_time ),
                         m_settings.m_players, 1 );
    m_jumpHuman = 0;
    m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
    armRecap( true );   // (not in a tutorial: it is running already)
    toGate();
}

void Game::startJumpTutorial( bool nordic )
{
    // One player (the number is put back when the menu is there again), the free jump or the Nordic combined's one, and
    // the tutorial's panel over it.
    const int kind = nordic ? D_NORDIC : D_JUMP;
    if ( m_settings.m_players > 1 )
    {
        m_playersSaved = m_settings.m_players;
        m_settings.m_players = 1;
    }
    m_tour = false;
    m_tutor.end();
    m_tutor.begin( tutorialOf( kind ) );
    int &seen = m_settings.m_tutorial[kind];
    if ( seen == TUT_UNSEEN ) seen = TUT_SEEN;
    if ( nordic )
        startNordicCombined();
    else
    {
        m_inCompetition = false;
        m_jumpHuman = 0;
        m_history.clear();
        toGate();
    }
}

bool Game::offerTutorial()
{
    const int d = m_settings.m_discipline;
    const auto it = m_settings.m_tutorial.find( d );
    if ( !tutorialOf( d ) || m_launch.m_demo || m_settings.m_players > 1 || ( it != m_settings.m_tutorial.end() && it->second != TUT_UNSEEN ) )
        return false;
    m_tutorOffer = 0;
    return true;
}

void Game::updateTutorOffer( const InputS &in )
{
    if ( in.m_left || in.m_up ) m_tutorOffer = ( m_tutorOffer + 2 ) % 3;
    if ( in.m_right || in.m_down ) m_tutorOffer = ( m_tutorOffer + 1 ) % 3;
    if ( in.m_back )
    {
        m_tutorOffer = -1;   // asked nothing: it asks again next time
        m_tutorKind = m_tutorItem = -1;
        return;
    }
    if ( !in.m_accept ) return;
    const int choice = m_tutorOffer;
    m_tutorOffer = -1;
    if ( m_tutorKind >= 0 )
    {
        // Ski jumping's: yes starts the tutorial, "later" and "never" the chosen entry as it is.
        const int kind = m_tutorKind, item = m_tutorItem;
        m_tutorKind = m_tutorItem = -1;
        if ( choice == 2 ) m_settings.m_tutorial[kind] = TUT_NEVER;
        if ( choice == 0 )
            startJumpTutorial( kind == D_NORDIC );
        else
            activateItem( item );
        return;
    }
    if ( choice == 2 ) m_settings.m_tutorial[m_settings.m_discipline] = TUT_NEVER;
    startSport( false, false, choice == 0 );
}

void Game::startSport( bool event, bool drill, bool tutorial )
{
    SportContextS c{ m_renderer, m_ui, m_audio, m_figure, m_settings, m_launch, m_gamepad, event };
    c.m_weatherSeed = weatherSeed();
    c.m_drill = drill;
    c.m_quick = event && !drill ? ( m_party ? 2 : 1 ) : 0;   // a competition of a series or the daily challenge runs its short form
    tutorial = tutorial && tutorialOf( m_settings.m_discipline ) && !drill && !event;
    c.m_tutorial = tutorial;
    setBigEvent( event && m_games );   // the winter games' venues: a television helicopter over them now and then
    // The tutorial is for one player: the number is put back when the menu is there again.
    if ( tutorial && m_settings.m_players > 1 )
    {
        m_playersSaved = m_settings.m_players;
        m_settings.m_players = 1;
    }
    m_sportDiscipline = m_settings.m_discipline;
    m_sportDrill = drill;
    m_nordic = false;
    m_sportFinished = false;
    m_sportCeremony = false;
    m_finishedFor = 0.0f;
    m_sportFlyover = !drill && flyovers();
    m_flyover.reset();
    tvReset();
    // Loading takes a moment (up to half a second here, more on the Steam Deck): the broadcast's slate stands
    // meanwhile, and over the first frames, which set up what the graphics card has not drawn before.
    const std::string slateTitle = sportTitle();
    const std::string slateDetail = std::string( weatherName( sportWeather() ) ) + "  \xC2\xB7  " + sportEvent();
    loadMark( "startSport: begin" );
    BeginDrawing();
    drawSlate( m_ui, slateTitle, slateDetail );
    EndDrawing();
    loadMark( "startSport: slate shown" );
    // The venue's loudspeakers' music (a sport with a night venue of its own changes it when it is made).
    commentary().enter( m_sportDiscipline, sportWeather(), placeChoice() );
    loadMark( "startSport: commentary" );
    switch ( m_settings.m_discipline )
    {
    case D_DOWNHILL: m_sport = std::make_unique<Downhill>( c ); break;
    case D_GIANT: m_sport = std::make_unique<Downhill>( c, true ); break;
    case D_BOB: m_sport = std::make_unique<Bob>( c ); break;
    case D_SKELETON: m_sport = std::make_unique<Bob>( c, true ); break;
    case D_LUGE: m_sport = std::make_unique<Bob>( c, false, true ); break;
    case D_BIATHLON: m_sport = std::make_unique<Biathlon>( c ); break;
    case D_CURLING: m_sport = std::make_unique<Curling>( c ); break;
    default:
        // The disciplines in their own files, at the place chosen.
        if ( const SportInfoS *info = sportInfo( m_settings.m_discipline ) )
            m_sport = info->m_make( c, std::clamp( m_settings.place( m_settings.m_discipline ), 0, std::max( 1, info->m_placeCount() ) - 1 ) );
        else
            return;
        break;
    }
    loadMark( "startSport: sport made" );
    m_tutor.end();
    if ( tutorial )
    {
        m_tutor.begin( tutorialOf( m_settings.m_discipline ) );
        int &seen = m_settings.m_tutorial[m_settings.m_discipline];
        if ( seen == TUT_UNSEEN ) seen = TUT_SEEN;
    }
    m_state = StateE::SPORT;
    m_stateTime = 0.0f;
    tvSlate( slateTitle, slateDetail );
    // The broadcast opens with the place, the weather and the event (the flight over the venue shows them itself).
    if ( !m_sportFlyover ) tvInsert( slateTitle, slateDetail, "", 6.0f );
    // A race's start: the television introduces the player once the flight over the venue is over.
    m_cardPending = !drill && !tutorial && !m_launch.m_demo && !event && racingDiscipline( m_sportDiscipline );
    // A competition of the discipline's menu ends with its recap.
    armRecap( !event && !drill && !tutorial );
}

void Game::updateTitle( const InputS &in )
{
    if ( m_keyWait >= 0 )
    {
        waitForKey();
        return;
    }
    if ( m_padWait >= 0 )
    {
        waitForButton( in );
        return;
    }
    if ( m_tutorOffer >= 0 )
    {
        updateTutorOffer( in );
        return;
    }
    if ( m_placePick )
    {
        updatePlacePick( in );
        return;
    }
    if ( m_ghostPage )
    {
        updateGhostPage( in );
        return;
    }
    if ( in.m_back && m_menuPage > 0 )
    {
        // A page back, onto the item that opened it.
        const int from = m_menuPage;
        m_menuPage = from >= 2 ? 1 : 0;
        m_menuItem = openerIndex( from );
        return;
    }
    const std::vector<int> items = titleItems();
    const int              count = static_cast<int>( items.size() );
    if ( m_menuPage == 4 )
    {
        // The statistics' lists scroll.
        m_statsScroll = std::clamp( m_statsScroll + ( in.m_down ? 1 : 0 ) - ( in.m_up ? 1 : 0 ), 0, m_statsMax );
        if ( in.m_back ) m_statsScroll = 0;
    }
    m_menuItem = std::clamp( m_menuItem, 0, count - 1 );
    if ( in.m_up ) m_menuItem = ( m_menuItem + count - 1 ) % count;
    if ( in.m_down ) m_menuItem = ( m_menuItem + 1 ) % count;
    const int  item = items[m_menuItem];
    const bool cycles = item == ITEM_DISCIPLINE || item == ITEM_COURSE || item == ITEM_HILL || item == ITEM_DIFFICULTY ||
                        item == ITEM_GENDER || item == ITEM_VIEW || item == ITEM_PLAYERS || item == ITEM_ENDS || item == ITEM_SCORING || item == ITEM_SLEDSTEER ||
                        ( item >= ITEM_OPT_VOLUME && item <= ITEM_OPT_FPS );
    // Many places: Enter opens the list of them (left and right still step through).
    const bool picker = ( item == ITEM_COURSE || item == ITEM_HILL ) && m_menuPage == 0 && pickerPlaces() > 0;
    const int  dir = ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) + ( in.m_accept && cycles && !picker ? 1 : 0 );
    const int  hills = static_cast<int>( hillSpecs().size() );
    if ( m_menuPage == 3 && ( in.m_left || in.m_right ) )
    {
        // The achievements run over several pages.
        const int pages = ( achievementCount() + 15 ) / 16;
        m_achPage = ( m_achPage + pages + ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) ) % pages;
    }
    if ( dir != 0 )
    {
        switch ( item )
        {
        case ITEM_DISCIPLINE:
        {
            // In the menu's order.
            int at = 0;
            for ( int i = 0; i < Disciplines; ++i )
                if ( DisciplineOrder[i] == m_settings.m_discipline ) at = i;
            m_settings.m_discipline = DisciplineOrder[( at + Disciplines + dir ) % Disciplines];
            m_settings.m_players = std::min( m_settings.m_players, maxPlayersOf( m_settings.m_discipline ) );
        }
            m_menuItem = 0;
            break;
        case ITEM_COURSE:
        {
            int      &pick = placeChoice();
            const int n = placeCount();
            pick = ( std::clamp( pick, 0, n - 1 ) + n + dir ) % n;
            break;
        }
        case ITEM_HILL:
            m_settings.m_hill = ( m_settings.m_hill + hills + dir ) % hills;
            loadHill( m_settings.m_hill );
            break;
        case ITEM_DIFFICULTY:
            m_settings.m_difficulty = ( m_settings.m_difficulty + DifficultyCount + dir ) % DifficultyCount;
            break;
        case ITEM_GENDER: m_settings.m_female = !m_settings.m_female; break;
        case ITEM_TEAM: m_settings.m_teamAll = !m_settings.m_teamAll; break;
        case ITEM_TRAINING:
            if ( m_settings.m_discipline == D_JUMP ) m_drillPick = ( m_drillPick + 3 + dir ) % 3;   // free jumps, the drills
            break;
        case ITEM_DESIGN:
        {
            // Through the unlocked looks only.
            int d = m_settings.m_design;
            for ( int k = 0; k < DesignCount; ++k )
            {
                d = ( d + DesignCount + dir ) % DesignCount;
                if ( designUnlocked( d ) ) break;
            }
            m_settings.m_design = d;
            break;
        }
        case ITEM_PLAYERS:
            // Ski cross and short track take up to four at once, the others one or two.
            m_settings.m_players = m_settings.m_players % maxPlayersOf( m_settings.m_discipline ) + 1;
            break;
        case ITEM_SCORING: m_settings.m_eisScoring = 1 - m_settings.m_eisScoring; break;
        case ITEM_SLEDSTEER:
            m_settings.m_sledSteer = 1 - m_settings.m_sledSteer;
            setSledSteerStick( m_settings.m_sledSteer == 0 );
            break;
        case ITEM_ENDS: m_settings.m_curlEnds = ( m_settings.m_curlEnds / 2 + 4 + dir - 1 ) % 4 * 2 + 2; break;
        case ITEM_VIEW: m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT ); break;
        case ITEM_OPT_VOLUME:
            m_settings.m_volume = clampf( std::round( m_settings.m_volume * 10.0f + static_cast<float>( dir ) ) / 10.0f, 0.0f, 1.0f );
            m_audio.setVolume( m_settings.m_volume );
            break;
        case ITEM_OPT_LANGUAGE:
        {
            const int languages = static_cast<int>( LangE::COUNT );
            m_settings.m_language = ( m_settings.m_language + languages + dir ) % languages;
            setLanguage( static_cast<LangE>( m_settings.m_language ) );
            break;
        }
        case ITEM_OPT_GRAPHICS:
            m_settings.m_graphics = ( m_settings.m_graphics + 3 + dir ) % 3;
            m_renderer.setQuality( m_settings.m_graphics );
            setCrowdLevel( m_settings.m_graphics );
            break;
        case ITEM_OPT_FRAMERATE:
        {
            // Through unlimited, 90, 60, 45, 40 and 30 frames per second.
            constexpr int n = static_cast<int>( sizeof( FrameCaps ) / sizeof( FrameCaps[0] ) );
            int           at = 0;
            for ( int k = 0; k < n; ++k )
                if ( FrameCaps[k] == m_settings.m_frameCap ) at = k;
            m_settings.m_frameCap = FrameCaps[( at + n + dir ) % n];
            if ( !m_launch.m_bench ) applyFrameCap( m_settings.m_frameCap, true );
            break;
        }
        case ITEM_OPT_DISPLAY:
            ToggleBorderlessWindowed();
            m_settings.m_fullscreen = IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE );
            break;
        case ITEM_OPT_VIBRATION:
            m_settings.m_vibration = !m_settings.m_vibration;
            rumbleEnable( m_settings.m_vibration && !m_launch.m_demo );
            if ( m_settings.m_vibration ) rumble( 0.6f, 0.4f, 0.25f );
            break;
        case ITEM_OPT_DEADZONE:
        {
            // Through the list (steps of 5 % and the 12 % it always had), from the nearest below.
            int at = 0;
            for ( int i = 0; i < DeadZoneCount; ++i )
                if ( DeadZones[i] <= m_settings.m_deadZone ) at = i;
            m_settings.m_deadZone = DeadZones[std::clamp( at + dir, 0, DeadZoneCount - 1 )];
            m_input.setStick( m_settings.m_deadZone, m_settings.m_stickSens );
            break;
        }
        case ITEM_OPT_SENSITIVITY:
            m_settings.m_stickSens = std::clamp( ( m_settings.m_stickSens + 5 ) / 10 * 10 + 10 * dir, 50, 150 );
            m_input.setStick( m_settings.m_deadZone, m_settings.m_stickSens );
            break;
        case ITEM_OPT_GHOST: m_settings.m_ghost = !m_settings.m_ghost; break;
        case ITEM_OPT_SLOWMO: m_settings.m_flightSlow = ( m_settings.m_flightSlow + 3 + dir ) % 3; break;
        case ITEM_OPT_TAKEOFF: m_settings.m_takeoffRelease = !m_settings.m_takeoffRelease; break;
        case ITEM_OPT_GATE:
            m_settings.m_gateChoice = !m_settings.m_gateChoice;
            m_gate = 0;
            break;
        case ITEM_OPT_GUIDE:
            m_settings.m_guide = !m_settings.m_guide;
            // Switched on: every sport guides again.
            if ( m_settings.m_guide )
                for ( auto it = m_settings.m_stats.begin(); it != m_settings.m_stats.end(); )
                    it = it->first.compare( 0, 11, "guide_done:" ) == 0 ? m_settings.m_stats.erase( it ) : std::next( it );
            break;
        case ITEM_OPT_HUDSCALE:
            m_settings.m_hudScale = std::clamp( m_settings.m_hudScale + 10 * dir, 90, 130 );
            Ui::setHudScale( m_settings.m_hudScale );
            break;
        case ITEM_OPT_ASSIST: m_settings.m_assist = ( m_settings.m_assist + 3 + dir ) % 3; break;
        case ITEM_OPT_MUSIC: m_settings.m_music = !m_settings.m_music; break;
        case ITEM_OPT_MUSIC_VOLUME:
            m_settings.m_musicVolume = clampf( std::round( m_settings.m_musicVolume * 10.0f + static_cast<float>( dir ) ) / 10.0f, 0.0f, 1.0f );
            break;
        case ITEM_OPT_COMMENTARY: m_settings.m_commentary = !m_settings.m_commentary; break;
        case ITEM_OPT_SUBTITLES: m_settings.m_subtitles = !m_settings.m_subtitles; break;
        case ITEM_OPT_RECAP: m_settings.m_recap = !m_settings.m_recap; break;
        case ITEM_OPT_VOICE_VOLUME:
            m_settings.m_voiceVolume = clampf( std::round( m_settings.m_voiceVolume * 10.0f + static_cast<float>( dir ) ) / 10.0f, 0.0f, 1.0f );
            break;
        case ITEM_OPT_COLORS:
            m_settings.m_colorBlind = !m_settings.m_colorBlind;
            setColorBlind( m_settings.m_colorBlind );
            break;
        case ITEM_OPT_FPS: m_settings.m_showFps = !m_settings.m_showFps; break;
        default: break;
        }
    }
    if ( !in.m_accept ) return;
    if ( picker )
    {
        openPlacePick();
        return;
    }
    // The first free jump, competition or Nordic combined: "Erste Schritte?" first.
    if ( m_settings.m_discipline == D_JUMP && ( item == ITEM_TRAINING || item == ITEM_COMPETITION || item == ITEM_NORDIC ) && offerJumpTutorial( item ) ) return;
    activateItem( item );
}

void Game::activateItem( int item )
{
    switch ( item )
    {
    case ITEM_TRAINING:
        // Bobsleigh and biathlon: their drill. Ski jumping: free jumps, or the drill picked with left/right.
        if ( m_settings.m_discipline != D_JUMP )
        {
            startSport( false, true );
            break;
        }
        m_inCompetition = false;
        m_jumpHuman = 0;
        m_history.clear();
        if ( m_drillPick > 0 )
            startDrill( static_cast<DrillE>( m_drillPick ) );
        else
            toGate();
        break;
    case ITEM_COMPETITION:
        // A competition: the field jumps its first round, then it is the player's turn.
        m_inCompetition = true;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female,
                             m_round * 7u + 11u + static_cast<unsigned>( m_time ), m_settings.m_players );
        m_jumpHuman = 0;
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        armRecap( true );
        toGate();
        break;
    case ITEM_DAILY:
        if ( m_settings.m_discipline == D_JUMP )
            startDaily();
        else
            startDailySport();
        break;
    case ITEM_NORDIC: startNordicCombined(); break;
    case ITEM_TEAM:
        // Eight nations, four jumpers each; the players' team jumps one of them (or all four).
        m_inCompetition = true;
        m_teamHumans = m_settings.m_teamAll ? 4 : std::clamp( m_settings.m_players, 1, 2 );
        m_competition.startTeams( m_settings.m_difficulty, m_settings.m_female, m_round * 7u + 13u + static_cast<unsigned>( m_time ),
                                  m_teamHumans );
        m_jumpHuman = 0;
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        armRecap( true );
        toGate();
        break;
    case ITEM_TOUR:
        // The tour: four hills, the same field everywhere, the points added up.
        m_tour = true;
        m_tourStage = 0;
        m_tourSeed = m_round * 13u + 29u + static_cast<unsigned>( m_time );
        m_tourRows.clear();
        startTourStage();
        break;
    case ITEM_START:
        if ( m_settings.m_discipline == D_GAMES )
        {
            startGames();
            if ( !m_launch.m_demo ) startOpening();
        }
        else if ( m_settings.m_discipline == D_SEASON )
            startSeason();
        else if ( m_settings.m_discipline == D_CAREER )
            openCareer();
        else if ( m_settings.m_discipline == D_PARTY )
            openParty();
        else if ( !offerTutorial() )
            startSport();
        break;
    case ITEM_TUTORIAL:
        if ( m_settings.m_discipline == D_JUMP )
            startJumpTutorial( false );
        else
            startSport( false, false, true );
        break;
    case ITEM_TUTORIAL_NORDIC: startJumpTutorial( true ); break;
    case ITEM_QUIT: m_quit = true; break;
    case ITEM_OPTIONS:
        m_menuPage = 1;
        m_menuItem = 0;
        break;
    case ITEM_OPT_KEYS:
        m_menuPage = 2;
        m_menuItem = 0;
        break;
    case ITEM_OPT_PAD:
        m_menuPage = 5;
        m_menuItem = 0;
        break;
    case ITEM_ACHIEVEMENTS:
        m_menuPage = 3;
        m_menuItem = 0;
        break;
    case ITEM_STATS:
        m_menuPage = 4;
        m_menuItem = 0;
        break;
    case ITEM_OPT_GHOSTS: openGhostPage(); break;
    case ITEM_BACK:
    {
        const int from = m_menuPage;
        m_menuPage = from >= 2 ? 1 : 0;
        m_menuItem = openerIndex( from );
        break;
    }
    case ITEM_KEY_RESET:
        m_settings.m_keys = defaultKeys();
        m_input.setKeys( m_settings.m_keys );
        break;
    case ITEM_PAD_RESET:
        m_settings.m_pad = defaultPad();
        m_input.setPad( m_settings.m_pad );
        break;
    default:
        if ( item >= ITEM_KEY_FIRST && item < ITEM_KEY_FIRST + static_cast<int>( KA_COUNT ) )
        {
            m_keyWait = item - ITEM_KEY_FIRST;
            while ( GetKeyPressed() != 0 ) {}   // not the key that chose it
        }
        // The button that chose it is pressed in this frame only: the wait begins with the next.
        if ( item >= ITEM_PAD_FIRST && item < ITEM_PAD_FIRST + static_cast<int>( PA_COUNT ) ) m_padWait = item - ITEM_PAD_FIRST;
        break;
    }
}

}   // namespace coldgold
