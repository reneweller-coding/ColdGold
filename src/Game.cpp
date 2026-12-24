/**
 * @file Game.cpp
 * @brief The game's flow: menu, gate, jump, score.
 * @author Rene Weller
 */
#include "GameShared.h"

#include "Biathlon.h"
#include "CrashLog.h"
#include "Bob.h"
#include "Commentary.h"
#include "Curling.h"
#include "FramePace.h"
#include "GhostShare.h"
#include "Downhill.h"
#include "JumpVenue.h"
#include "Achievements.h"
#include "Athletes.h"
#include "Broadcast.h"
#include "Lang.h"
#include "LoadTimes.h"
#include "MotionProbe.h"
#include "Physics.h"
#include "Puff.h"
#include "MultiPlayer.h"
#include "SportRegistry.h"
#include "Rumble.h"
#include "SkiTracks.h"
#include "SpeedFeel.h"
#include "Steam.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <filesystem>

namespace coldgold
{

const char *disciplineName( int d )
{
    switch ( d )
    {
    case D_JUMP: return L( "Skispringen", "Ski jumping" );
    case D_DOWNHILL: return L( "Ski-Abfahrt", "Downhill" );
    case D_BOB: return L( "Bob", "Bobsleigh" );
    case D_CURLING: return "Curling";
    case D_GIANT: return L( "Riesenslalom", "Giant slalom" );
    case D_SKELETON: return "Skeleton";
    case D_BIATHLON: return "Biathlon";
    case D_GAMES: return L( "Winterspiele", "Winter Games" );
    case D_NORDIC: return L( "Nordische Kombination", "Nordic combined" );
    case D_LUGE: return L( "Rodeln", "Luge" );
    case D_SEASON: return L( "Weltcup-Saison", "World Cup season" );
    case D_CAREER: return L( "Karriere", "Career" );
    case D_PARTY: return L( "Winterabend", "Winter evening" );
    default:
        if ( const SportInfoS *info = sportInfo( d ) ) return L( info->m_nameDe, info->m_nameEn );
        return "?";
    }
}

Game::Game( SettingsS &settings, const LaunchS &launch ) : m_settings( settings ), m_launch( launch ) {}

int &Game::placeChoice()
{
    const int d = m_settings.m_discipline;
    if ( sportInfo( d ) || d == D_GAMES ) return m_settings.m_places[d];
    if ( d == D_BIATHLON ) return m_settings.m_biathlon;
    return d == D_DOWNHILL || d == D_GIANT ? m_settings.m_course : d == D_BOB || d == D_SKELETON || d == D_LUGE ? m_settings.m_track : m_settings.m_venue;
}

int Game::placeCount() const
{
    const int d = m_settings.m_discipline;
    if ( const SportInfoS *info = sportInfo( d ) ) return std::max( 1, info->m_placeCount() );
    if ( d == D_GAMES ) return 2;   // the programmes
    if ( d == D_BIATHLON ) return biathlonPlaceCount();
    // (The bob and the luge: their tracks, then the same tracks in the format, the monobob and the doubles.)
    return static_cast<int>( d == D_DOWNHILL || d == D_GIANT ? downhillCourses().size()
                             : d == D_BOB || d == D_LUGE ? 2 * bobTracks().size()
                             : d == D_SKELETON           ? bobTracks().size()
                                                             : curlingVenues().size() );
}

std::string Game::placeName( int i ) const
{
    const int d = m_settings.m_discipline;
    if ( const SportInfoS *info = sportInfo( d ) ) return info->m_placeName( i );
    if ( d == D_GAMES ) return std::string( i == 1 ? L( "gro\xC3\x9F", "grand" ) : L( "klassisch", "classic" ) ) + " (" + std::to_string( i == 1 ? GamesGrandEvents : static_cast<int>( std::size( GamesProgram ) ) ) + ")";
    if ( d == D_BIATHLON ) return biathlonPlace( i ).m_name;
    return d == D_DOWNHILL || d == D_GIANT          ? downhillCourses()[i].m_name
           : d == D_BOB || d == D_SKELETON || d == D_LUGE ? bobPlaceName( d, i )
                                           : curlingVenues()[i].m_name;
}

bool Game::init()
{
    m_renderer.init();
    loadMark( "Renderer::init done" );
    if ( m_launch.m_graphics >= 0 ) m_settings.m_graphics = std::clamp( m_launch.m_graphics, 0, 2 );
    m_renderer.setQuality( m_settings.m_graphics );
    setCrowdLevel( m_settings.m_graphics );
    m_input.setKeys( m_settings.m_keys );
    m_input.setPad( m_settings.m_pad );
    m_input.setStick( m_settings.m_deadZone, m_settings.m_stickSens );
    // The main menu; a sport's page after a direct start, for its place chooser or its question; else the page asked for.
    const bool direct = m_launch.m_sport >= 0 || m_launch.m_play || m_launch.m_picker || m_launch.m_tutorial;
    m_menuPage = m_launch.m_page >= 0 ? std::min( m_launch.m_page, PAGE_COUNT - 1 ) : direct ? static_cast<int>( PAGE_SPORT ) : static_cast<int>( PAGE_HOME );
    if ( m_launch.m_page == PAGE_GHOSTS ) m_menuPage = PAGE_OPT_HELP;   // with the ghosts' page over it (openGhostPage() below)
    m_menuItem = std::max( m_launch.m_item, 0 );
    m_ui.init();
    if ( m_launch.m_page == PAGE_GHOSTS ) openGhostPage();
    if ( m_menuPage == PAGE_SPORTS ) openPage( PAGE_SPORTS );   // the cursor on the sport chosen last
    loadMark( "Ui::init (fonts)" );
    setLanguage( static_cast<LangE>( m_launch.m_language >= 0 ? m_launch.m_language : m_settings.m_language ) );
    setColorBlind( m_settings.m_colorBlind );
    setSledSteerStick( m_settings.m_sledSteer == 0 );
    Ui::setHudScale( m_settings.m_hudScale );
    if ( !designUnlocked( m_settings.m_design ) ) m_settings.m_design = 0;   // a look not (yet) earned
    rumbleInit();
    rumbleEnable( m_settings.m_vibration && !m_launch.m_demo );
    achievementsEnable( !m_launch.m_demo );
    steamInit();
    // Achievements got before Steam was there (or offline) go to it now; Steam keeps each only once.
    for ( const std::string &a : m_settings.m_achievements ) steamUnlock( a.c_str() );
    if ( !m_launch.m_achievement.empty() )
    {
        unlockAchievement( m_settings, m_launch.m_achievement.c_str() );
        for ( int i = 0; i < achievementCount(); ++i )   // the page it is on
            if ( m_launch.m_achievement == achievements()[i].m_id ) m_achPage = i / 16;
    }
    if ( !m_launch.m_mute ) m_audio.init();
    m_audio.setVolume( m_settings.m_volume );
    loadMark( "audio" );
    commentary().init( !m_launch.m_mute );   // the generated music and the voices
    if ( m_launch.m_commentaryLog ) commentary().setLogging( true );
    loadMark( "commentary init" );
    if ( !m_figure.load( assetsDir() ) ) TraceLog( LOG_WARNING, "COLDGOLD: the figure's assets are missing" );
    loadMark( "figure (athlete models)" );
    const int count = static_cast<int>( hillSpecs().size() );
    const bool jumps = m_launch.m_sport <= 0;
    m_settings.m_hill = std::clamp( m_launch.m_hill >= 0 && jumps ? m_launch.m_hill : m_settings.m_hill, 0, count - 1 );
    if ( m_launch.m_difficulty >= 0 ) m_settings.m_difficulty = m_launch.m_difficulty;
    m_settings.m_difficulty = std::clamp( m_settings.m_difficulty, 0, DifficultyCount - 1 );
    if ( m_launch.m_tv ) m_settings.m_view = static_cast<int>( ViewE::TV );
    if ( m_launch.m_helmet ) m_settings.m_view = static_cast<int>( ViewE::HELMET );
    m_camera.setCloseup( m_launch.m_closeup, m_launch.m_poseAngle );
    if ( m_launch.m_gate >= 0 ) m_settings.m_gateChoice = true;
    loadHill( m_settings.m_hill );
    loadMark( "ski jumping hill" );
    if ( m_launch.m_demo ) m_pilot = std::make_unique<Autopilot>( 0.9f, 5u );
    if ( m_launch.m_sport <= 0 )   // only two sports take more than two players
        m_settings.m_players = std::min( m_settings.m_players, maxPlayersOf( m_settings.m_discipline ) );
    if ( m_launch.m_compete )
    {
        m_inCompetition = true;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female, 5u, m_settings.m_players );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
    }
    if ( m_launch.m_sport > 0 )
    {
        m_settings.m_discipline = m_launch.m_sport;
        if ( m_launch.m_hill >= 0 ) placeChoice() = m_launch.m_hill;
        if ( m_launch.m_daily && hasDaily( m_launch.m_sport ) )
            startDailySport();
        else
            startSport( false, m_launch.m_drill > 0, m_launch.m_tutorial );
    }
    else if ( m_launch.m_opening )
    {
        m_settings.m_discipline = D_GAMES;
        startGames();
        startOpening();
    }
    else if ( m_launch.m_podium )
        startPodiumPreview();
    else if ( m_launch.m_highlights )
    {
        highlights().sample( m_time );
        startReel( { std::string( L( "Beispiel-Bilanz", "Sample summary" ) ), std::string( L( "5 Wettk\xC3\xA4mpfe", "5 events" ) ),
                     std::string( L( "2 Siege \xC2\xB7 1 Rekord", "2 wins \xC2\xB7 1 record" ) ) } );
    }
    else if ( m_launch.m_games )
    {
        m_settings.m_discipline = D_GAMES;
        startGames();
    }
    else if ( m_launch.m_season )
    {
        m_settings.m_discipline = D_SEASON;
        startSeason();
    }
    else if ( m_launch.m_party > 0 )
    {
        m_settings.m_discipline = D_PARTY;
        openParty();
    }
    else if ( !m_launch.m_career.empty() )
    {
        m_settings.m_discipline = D_CAREER;
        openCareer();
    }
    else if ( m_launch.m_daily )
        startDaily();
    else if ( m_launch.m_tutorial && ( m_launch.m_play || m_launch.m_nordic ) )
        startJumpTutorial( m_launch.m_nordic );   // --tutorial --play: ski jumping's "Erste Schritte"; --tutorial --nordic: the Nordic combined's
    else if ( m_launch.m_nordic )
    {
        m_inCompetition = true;
        m_nordic = true;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female, 7u, m_settings.m_players, 1 );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        armRecap( true );
        toGate();
    }
    else if ( m_launch.m_team )
    {
        m_inCompetition = true;
        m_teamHumans = m_settings.m_teamAll ? 4 : std::clamp( m_settings.m_players, 1, 2 );
        m_competition.startTeams( m_settings.m_difficulty, m_settings.m_female, 5u, m_teamHumans );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        armRecap( true );
        toGate();
    }
    else if ( m_launch.m_tour )
    {
        m_tour = true;
        m_tourStage = 0;
        m_tourSeed = 41u;
        m_tourRows.clear();
        startTourStage();
    }
    else if ( m_launch.m_drill > 0 )
        startDrill( m_launch.m_drill == 2 ? DrillE::LANDING : DrillE::TAKEOFF );
    else if ( m_launch.m_play || m_launch.m_demo || m_launch.m_compete )
    {
        armRecap( m_launch.m_compete );
        toGate();
    }
    else if ( m_launch.m_picker && pickerPlaces() > 0 )
        openPlacePick();
    else if ( m_launch.m_tutorial )
        m_tutorOffer = tutorialOf( m_settings.m_discipline ) ? 0 : -1;   // --tutorial in the menu: the question (to look at it)
    techInit();   // --soak, --fuzz, --sweep
    return true;
}

void Game::shutdown()
{
    if ( m_launch.m_bench || m_launch.m_pace ) printBench();
    steamShutdown();
    rumbleShutdown();
    m_world.unload();
    m_fans.unload();
    m_figure.unload();
    if ( m_launch.m_commentaryLog )
        for ( const std::string &l : commentary().log() ) std::printf( "COMMENTARY %s\n", l.c_str() );
    commentary().shutdown();
    m_audio.shutdown();
    m_menuArt.unload();
    m_ui.shutdown();
    m_reel.reset();   // the moments' pictures while the window is still there
    highlights().beginEvent( false );
    highlights().clear();
    m_renderer.shutdown();
}

void Game::loadHill( int index )
{
    if ( index == m_hillIndex ) return;
    m_hillIndex = index;
    loadMark( "  hill: start" );
    m_hill.build( hillSpecs()[index] );
    loadMark( "  hill: built" );
    const int weather = m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds : static_cast<int>( m_hill.spec().m_light );
    m_world.build( m_hill, m_settings.m_graphics, weather == W_NIGHT );
    loadMark( "  hill: world built" );
    m_light = hillLight( m_hill.spec(), weather );
    m_fans.build( m_world.fanSpots(), m_hill.spec().m_seed, {}, m_world.spectators() );
    loadMark( "  hill: fans" );
    m_flakes.clear();
    m_wind.reset( m_hill.spec(), 1u, difficulty( m_settings.m_difficulty ).m_windScale );
    m_jumper.reset( m_hill, difficulty( m_settings.m_difficulty ), 1u );
    m_history.clear();
    // What a gate costs the best jumper here, in calm air: the measure of the gate compensation.
    float drop = 0.0f;
    for ( unsigned seed = 1; seed <= 3; ++seed )
    {
        Wind calm, calm2;
        calm.setSteady( 0.0f );
        calm2.setSteady( 0.0f );
        drop += simulateJump( m_hill, difficulty( 1 ), calm, 1.0f, seed ).m_distance -
                simulateJump( m_hill, difficulty( 1 ), calm2, 1.0f, seed, 3.0f * GateStep ).m_distance;
    }
    m_metresPerGate = std::max( 0.5f, drop / 9.0f );
    loadMark( "  hill: gate measure" );
    m_gate = m_launch.m_gate > 0 ? std::min( m_launch.m_gate, MaxGates ) : 0;
    m_jumpGhost.clear();
    m_jumpGhost.load( "jump", m_hill.spec().m_name );
    std::string sharedFrom;
    ghostChosen( "jump", m_hill.spec().m_name, m_jumpGhost, sharedFrom );   // a shared ghost chosen for this hill flies instead
    m_marks.clear();
}

void Game::toGate()
{
    // The first jump of an event (from the menu, the games' programme, the tour's next hill) begins with the flight
    // over the hill; the next rounds and jumps do not.
    const bool opening = m_state != StateE::RESULT || m_hillIndex != m_flownHill;
    ++m_round;
    const DifficultyS &diff = difficulty( m_settings.m_difficulty );
    m_wind.reset( m_hill.spec(), m_round * 131u + static_cast<unsigned>( m_time * 10.0f ), diff.m_windScale );
    m_jumper.reset( m_hill, diff, m_round * 977u + 3u );
    if ( playerJumps() && m_settings.m_gateChoice && !m_daily && m_drill == DrillE::NONE )
        m_jumper.setGate( static_cast<float>( m_gate ) * GateStep );
    if ( m_daily )
    {
        // The day's conditions: the same wind and the same unrest in every attempt, for everyone.
        m_wind.reset( m_hill.spec(), m_dailySeed, diff.m_windScale );
        m_jumper.reset( m_hill, diff, m_dailySeed );
    }
    // The player's take-off by releasing, with the option (the computer presses).
    m_jumper.setTakeoffByRelease( playerJumps() && m_settings.m_takeoffRelease );
    m_jumpTake.clear();
    m_guideEnded = false;
    m_camera.reset( m_jumper );
    m_jumpRec.clear();
    m_jumpClock = 0.0f;
    m_takeoffAt = m_landAt = -1.0f;
    m_timeScale = 1.0f;
    m_replay = false;
    m_state = StateE::GATE;
    m_stateTime = 0.0f;
    m_green = false;
    m_countdown = static_cast<int>( GateTime );
    m_lastPhase = PhaseE::GATE;
    m_cheer = 0.0f;
    m_accum = 0.0f;
    m_pendingAction = false;
    m_assist = m_drill == DrillE::NONE ? jumpAssist( m_settings, m_settings.m_difficulty ) : JumpAssistS{};   // a drill trains the bare control
    m_cueTakeoff = m_cueLand = CueVerdictE::NONE;
    m_cueTakeoffAge = m_cueLandAge = 9.0f;
    m_tookOffSeen = m_landSet = false;
    m_particles.clear();
    m_breath.clear();
    m_breathEffort = 0.0f;
    // The weather: the hill's own, in a series each competition its own.
    m_weatherKind = m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds
                                            : eventWeather( static_cast<int>( m_hill.spec().m_light ), weatherSeed() );
    m_light = hillLight( m_hill.spec(), m_weatherKind );
    m_world.dress( m_settings.m_graphics, m_weatherKind == W_NIGHT );   // the village's lamps follow the day, the level the options
    // The green line: the leader's distance in a competition, else the hill record (or the K point).
    const float record = m_settings.best( "hill", m_hill.spec().m_name ).m_distance;
    m_target = record > 0.0f ? record : m_hill.spec().m_k;
    m_targetKind = record > 0.0f ? 1 : 0;
    if ( m_inCompetition && m_competition.leaderDistance() > 0.0f )
    {
        m_target = m_competition.leaderDistance();
        m_targetKind = 2;
    }
    m_outfit = playerOutfit( m_jumpHuman );
    // In a competition the start number from the field, on a bib in the nation's colours (the players jump for
    // Germany); a clean suit for every jump.
    m_suitSnow.clear();
    if ( m_inCompetition )
        for ( size_t i = 0; i < m_competition.field().size(); ++i )
            if ( m_competition.field()[i].m_human == m_jumpHuman )
            {
                m_outfit.m_bib = static_cast<int>( i ) + 1;
                m_outfit.m_nation = m_competition.field()[i].m_nation;
            }
    // The loudspeakers: their music until the green light; in a competition the start number and the nation.
    commentary().enter( D_JUMP, m_weatherKind, 0 );
    // (The demo is the showcase: its jumps are announced like a competition's.)
    if ( ( m_inCompetition || m_launch.m_demo ) && m_drill == DrillE::NONE ) commentary().startNumber( m_outfit.m_bib, m_outfit.m_nation );
    if ( m_pilot ) m_pilot = std::make_unique<Autopilot>( 0.9f, m_round * 41u + 1u );
    m_flyover.reset();
    if ( opening && m_drill == DrillE::NONE && flyovers() )
    {
        startJumpFlyover();
        m_flownHill = m_hillIndex;
    }
}

OutfitS Game::playerOutfit( int human ) const
{
    // One player in blue (a woman in red); two players: player one blue, player two red.
    OutfitS o = Outfits[m_settings.m_players > 1 ? human % 2 : ( m_settings.m_female ? 1 : 0 )];
    o.m_female = m_settings.m_female;
    // Player one in the look chosen (unlocked in the World Cup season).
    if ( human == 0 && m_settings.m_design > 0 && designUnlocked( m_settings.m_design ) )
        o = designOutfit( m_settings.m_design, m_settings.m_female, false );
    return o;
}

void Game::frame( float dt )
{
    static int framesSeen = 0;
    if ( framesSeen < 3 ) loadMark( framesSeen == 0 ? "frame 1 starts" : framesSeen == 1 ? "frame 1 done" : "frame 2 done" );
    ++framesSeen;
    steamUpdate();
    if ( ( m_launch.m_bench || m_launch.m_pace ) && m_time > 3.0f ) m_benchFrames.push_back( GetFrameTime() );   // after the loading's first frames
    m_dt = dt;
    m_battery.update( dt );
    m_time += dt;
    m_stateTime += dt;
    // The crash log says where the game was; the settings and records are written now and then, not only at the end
    // (not in the middle of a day's challenge or a tutorial, which change settings for their run).
    const int markKey = static_cast<int>( m_state ) * 1000 + m_settings.m_discipline * 10 + m_menuPage;
    if ( markKey != m_markKey )
    {
        m_markKey = markKey;
        char mark[96];
        std::snprintf( mark, sizeof mark, "state %d, discipline %d, place %d, menu page %d", static_cast<int>( m_state ), m_settings.m_discipline,
                       m_settings.place( m_settings.m_discipline ), m_menuPage );
        crashMarker( mark );
    }
    m_autosaveClock += dt;
    if ( m_autosaveClock > 120.0f )
    {
        m_autosaveClock = 0.0f;
        if ( !m_launch.m_demo && m_launch.m_screenshot.empty() && m_launch.m_quitAfter <= 0.0f && !m_daily && !m_dailySport && m_playersSaved == 0 && !m_tech )
            saveSettings( m_settings );
    }
    tvFrame( dt );
    benchFrame( dt, m_time );
    if ( !m_launch.m_demo ) m_settings.count( "seconds", dt );
    rumbleUpdate( dt );
    InputS in = m_input.read( dt );
    if ( m_tech ) techInput( in, dt );   // --soak, --fuzz, --sweep: their player takes the controls
    if ( m_launch.m_padStyle >= 0 )
    {
        // --pad: as if a gamepad of this kind were there (to look at its buttons' names).
        setPadStyle( static_cast<PadStyleE>( std::clamp( m_launch.m_padStyle, 0, 3 ) ) );
        in.m_gamepad = true;
    }
    m_gamepad = in.m_gamepad;
    if ( in.m_fullscreen )
    {
        ToggleBorderlessWindowed();
        m_settings.m_fullscreen = IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE );
    }

    // Back in the menu from the day's challenge: the hill and the difficulty chosen before. A Nordic combined left
    // during its jumping is over, and so is a drill.
    if ( m_daily && m_state == StateE::TITLE ) endDaily();
    if ( m_state == StateE::TITLE )
    {
        m_tutor.end();
        if ( m_playersSaved > 0 )
        {
            m_settings.m_players = m_playersSaved;
            m_playersSaved = 0;
        }
        m_nordic = false;
        m_drill = DrillE::NONE;
        tvReset();   // the menu is off the air
        if ( m_recapArmed || highlights().eventOn() ) armRecap( false );   // (a recap running has its own copies)
    }
    // The generated music of the scene (the menus', the venue's between the runs, the ceremony's) and the voices.
    highlights().setEnabled( ( !m_launch.m_demo || m_launch.m_highlights || m_launch.m_recap ) && !m_reel );
    // Whose the moments are, where two take turns (the jumps, a sport's runs): the recap's lower thirds say it.
    {
        int who = -1;
        if ( m_settings.m_players > 1 && m_state == StateE::SPORT && m_sport )
            who = m_sport->activeHuman();
        else if ( m_settings.m_players > 1 && !m_competition.teams() &&
                  ( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) )
            who = m_jumpHuman;
        highlights().setWho( who >= 0 && who < 2 ? Race::humanName( who, m_settings.m_players ) : std::string() );
    }
    if ( m_launch.m_highlights && m_launch.m_sport > 0 && m_sport && !m_reel )
    {
        // --highlights --sport N: a still of the running sport every few seconds (a check of the real pictures), then the reel.
        if ( m_time > 20.0f )
            startReel( { std::string( L( "Beispiel-Bilanz", "Sample summary" ) ) } );
        else if ( std::fmod( m_time, 6.0f ) < dt )
            highlights().note( HighlightE::FAST, number( m_time, 1 ) );
    }
    commentary().frame( m_ceremony || m_reel          ? SceneE::CEREMONY
                        : m_state == StateE::TITLE    ? SceneE::MENU
                        : m_state == StateE::GAMES    ? SceneE::GAMES
                                                      : SceneE::EVENT,
                        m_settings, m_launch.m_demo, m_audio, dt );
    // The highlight reel over everything while it runs.
    if ( m_reel )
    {
        runReel( in, dt );
        return;
    }
    // The victory ceremony over everything while it runs (the sport behind it stands still).
    if ( m_ceremony )
    {
        runCeremony( in, dt );
        return;
    }

    // The title music in the menus (with the option), never in the demo; it fades out when a sport begins. The
    // synthesised tune only where the generated music is missing.
    m_audio.setMusic( m_settings.m_music && !m_launch.m_demo && ( m_state == StateE::TITLE || m_state == StateE::GAMES ) &&
                      !Commentary::hasMusic() );

    if ( m_state == StateE::SPORT && m_sport )
    {
        SportContextS c{ m_renderer, m_ui, m_audio, m_figure, m_settings, m_launch, m_gamepad };
        c.m_tutor = m_tutor.active() ? &m_tutor : nullptr;
        c.m_tutorial = m_tutor.active();
        const double t0 = GetTime();
        // The guided play until this sport has been finished once (with the option): slower at its key moments. Not
        // in a drill, which says what to do itself and keeps the real clock.
        const std::string guideKey = "guide_done:" + std::to_string( m_sportDiscipline );
        const bool        guided = m_settings.m_guide && !m_launch.m_demo && !m_sportDrill && m_settings.stat( guideKey ) == 0.0f &&
                            !m_tutor.active();
        // The photo mode: the sport stands still, its camera is the photo camera meanwhile.
        Camera3D *cam = m_sport->camera();
        bool      still = false, flying = false;
        // Before the first start the flight over the venue: the sport stands still (as in the photo mode) after a few
        // steps that set its start camera, the flight lands in that camera.
        if ( m_sportFlyover && cam )
        {
            m_sportFlyover = false;
            for ( int k = 0; k < 4; ++k ) m_sport->frame( c, InputS{}, 1.0f / 60.0f );
            m_flyoverEnd = *cam;
            m_flyover = std::make_unique<Flyover>( Flyover::downInto( *cam, 70.0f, 5.0f ) );
        }
        if ( m_flyover && cam )
        {
            if ( m_flyover->update( in, dt, m_flyoverEnd ) )
            {
                *cam = m_flyover->camera();
                still = flying = true;
            }
            else
            {
                *cam = m_flyoverEnd;
                m_flyover.reset();
            }
        }
        else if ( m_photo && cam )
        {
            if ( updatePhoto( in, dt ) )
            {
                *cam = m_photoCam;
                still = true;
            }
            else
                *cam = m_photoBack;
        }
        else if ( cam && photoWanted() )
        {
            m_photoBack = *cam;
            startPhoto( *cam, cam->target );
            still = true;
        }
        // The television introduces the player once the flight over the venue has landed.
        if ( m_cardPending && !m_flyover && !m_photo && ( !m_sportFlyover || m_stateTime > 8.0f ) && m_stateTime > 0.9f )
        {
            m_cardPending = false;
            announceAthlete();
        }
        // "Erste Schritte": the step may slow the sport's clock or stand it still until the player presses what it asks.
        float tutorScale = 1.0f;
        if ( m_tutor.active() && !still )
        {
            m_tutor.update( in, dt, m_gamepad );
            tutorScale = m_tutor.timeScale();
        }
        if ( !still && tutorScale > 0.0f && !m_photoFinish.active() )
            m_sport->frame( c, in, guided ? dt * m_sport->guideTimeScale() : dt * tutorScale );
        // A close finish: the sport stands still, the replay at the line, then the Zielfoto (PhotoFinish.h).
        CloseFinishS closeFinish;
        if ( cam && !still && !m_photoFinish.active() && !m_sportDrill && m_sport->takeCloseFinish( closeFinish ) )
            m_photoFinish.begin( closeFinish, m_launch.m_demo );
        if ( m_photoFinish.active() )
        {
            const float was = m_photoFinish.time();
            m_photoFinish.update( in, dt );
            m_sport->replayAt( c, m_photoFinish.active() ? m_photoFinish.time() : -1.0f );
            // The competition's closest finish, as the replay has the two at the line.
            const CloseFinishS &pf = m_photoFinish.info();
            const float         at = pf.m_scanFrom + 0.3f * ( pf.m_scanTo - pf.m_scanFrom );
            if ( m_photoFinish.stage() == PhotoFinish::StageE::REPLAY && was < at && m_photoFinish.time() >= at )
                highlights().noteEvent( HighlightE::PHOTO, L( "Knappstes Finish", "Closest finish" ), number( pf.m_margin, 3 ) + " s",
                                        -pf.m_margin );
        }
        else if ( m_photoFinishWas )
            m_sport->replayAt( c, -1.0f );
        m_photoFinishWas = m_photoFinish.active();
        const bool finishReplay = m_photoFinish.stage() == PhotoFinish::StageE::REPLAY;
        // A win: the fanfare as soon as the result is final.
        const bool finished = m_sport->finished();
        if ( finished && !m_sportFinished && !m_launch.m_demo )
        {
            if ( guided ) m_settings.m_stats[guideKey] = 1.0f;   // the guided play has done its work here
            // The place's medal: a whole competition (no drill, no first steps, no party evening).
            if ( !m_sportDrill && !m_tutor.active() && !m_party && !m_dailySport )
            {
                int best = 0;
                for ( int h = 0; h < m_settings.m_players; ++h )
                    if ( const int place = m_sport->humanPlace( h ); place > 0 && ( best == 0 || place < best ) ) best = place;
                // (Two players against each other in a duel: the winner has beaten nobody else.)
                if ( ( m_sport->fieldSize() > 2 || m_settings.m_players < 2 ) && ( m_nordic || placeChoice() < placeCount() ) )   // (nor a team place of the games)
                    noteMedal( m_nordic ? static_cast<int>( D_NORDIC ) : m_sportDiscipline, m_nordic ? m_settings.m_hill : placeChoice(), best, m_sport->fieldSize() );
            }
            // The statistics: a race of this sport, a win, a place on the podium.
            const PodiumS     podium = m_sport->podium();
            const std::string d = std::to_string( m_sportDiscipline );
            commentary().competitionOver( podium );   // a jingle for a podium place or the results
            m_settings.count( "races:" + d );
            if ( podium.m_count > 0 && podium.m_human[0] >= 0 )
            {
                m_audio.fanfare( true );
                m_settings.count( "wins:" + d );
            }
            for ( int k = 0; k < podium.m_count; ++k )
                if ( podium.m_human[k] >= 0 )
                {
                    m_settings.count( "podiums:" + d );
                    break;
                }
        }
        m_sportFinished = finished;
        // A single competition's recap: its result final, its moments run as soon as the sport moves on (to a new
        // competition, or back to the menu); a ceremony asked for on the result comes first.
        if ( m_recapArmed && finished && !m_recapFinal )
        {
            m_recapFinal = true;
            noteRecapResult();
        }
        else if ( m_recapArmed && !finished && m_recapFinal )
            startRecap();
        // The victory ceremony is offered on the final result (the second button); the demo holds it by itself with
        // --ceremony. A new race takes the offer back.
        m_finishedFor = finished && !still ? m_finishedFor + dt : finished ? m_finishedFor : 0.0f;
        if ( !finished ) m_sportCeremony = false;
        const bool altPressed = in.m_alt && !m_altWas;
        m_altWas = in.m_alt;
        const bool offer = finished && !still && !m_sportCeremony && ceremonies() && m_sport->podium().m_count > 0;
        const bool celebrateNow = offer && ( ( altPressed && !m_launch.m_demo ) || ( m_launch.m_demo && m_finishedFor > 3.0f ) );
        const double t1 = GetTime();
        m_renderer.setLampLevel( 1.0f );   // a sport may soften it (or the snow's brightness) for itself
        m_renderer.setSnowExposure( 1.0f );
        m_renderer.setSnowWear( 0.35f );
        m_renderer.setSnowBuilt( false );
        m_renderer.setFloods( {} );
        m_renderer.setSnowStreaks( m_launch.m_streaks );   // a fast sport asks for the piste's tracks in its own draw()
        m_renderer.setStill( still );
        if ( still && !flying ) m_renderer.setFocus( m_renderer.subjectDistance( m_photoCam, m_photoDist ), photoAperture() );
        BeginDrawing();
        m_sport->draw( c );
        grabClean( true );   // a moment's still of the scene alone
        if ( flying )
        {
            // The sport's own display hidden under its picture once more; the flight's lower third.
            m_renderer.recomposite();
            m_flyover->drawInsert( m_ui, sportTitle(), sportWeatherName() + "  \xC2\xB7  " + sportEvent(),
                                   actionKey() + L( ": \xC3\xBC" "berspringen", ": skip" ) );
        }
        // The broadcast's layer: the lower thirds, the bug, the bands of the cuts (not over the photo mode's).
        if ( m_photoFinish.active() )
            m_photoFinish.draw( m_ui, m_settings, m_gamepad );
        else if ( flying || !still )
            tvOverlay( m_ui, m_renderer, true, m_settings.m_showFps );
        else if ( still )
        {
            // The sport's own display hidden under its picture once more; then the photo mode's.
            m_renderer.recomposite();
            finishPhoto();
        }
        else if ( guided )
            drawGuidePanel( m_sport->guide( c ), m_sport->guideHeight() );
        if ( m_tutor.active() && !still ) m_tutor.draw( m_ui, m_settings, m_gamepad );
        if ( offer && !m_launch.m_demo ) drawCeremonyOffer();
        rlDrawRenderBatchActive();
        if ( m_launch.m_bench && m_time > 3.0f )
        {
            m_benchUpdate += t1 - t0;
            m_benchDraw += GetTime() - t1;
        }
        drawSubtitle();
        drawToast( dt );
        drawFps();
        EndDrawing();
        takeScreenshot();
        grabHighlight();
        if ( finishReplay && cam ) m_photoFinish.capture( *cam, m_sport->finishLinePoint() );
        if ( celebrateNow )
        {
            const int places[2] = { m_sport->humanPlace( 0 ), m_settings.m_players > 1 ? m_sport->humanPlace( 1 ) : 0 };
            m_sportCeremony = true;
            startSportCeremony( m_sport->podium(), places, nullptr );
        }
        else if ( m_sport->done() )
        {
            // In the winter games: its medals and on; left early, the games are over.
            const bool    over = m_sport->eventOver();
            const PodiumS podium = m_sport->podium();
            const int     places[2] = { m_sport->humanPlace( 0 ), m_settings.m_players > 1 ? m_sport->humanPlace( 1 ) : 0 };
            for ( int h = 0; h < PartyMaxPlayers; ++h ) m_partyPlaces[h] = m_party && h < m_settings.m_players ? m_sport->humanPlace( h ) : 0;   // a party's group at once
            if ( m_sport->finished() && podium.m_count > 0 && podium.m_human[0] >= 0 )
            {
                // By DisciplineE; none for ski jumping (its own wins), the games, the Nordic combined, luge and the season.
                static const char *const wins[] = { nullptr,         "DOWNHILL_WIN",   "BOB_WIN",        "CURLING_WIN",   "GIANT_WIN",
                                                    "SKELETON_WIN",  "BIATHLON_WIN",   nullptr,          nullptr,         nullptr,
                                                    nullptr,         "SLALOM_WIN",     "PARALLEL_WIN",   "SKICROSS_WIN",  "SPEEDSKATE_WIN",
                                                    "SHORTTRACK_WIN", "AERIALS_WIN",   "MOGULS_WIN",     "SKIMO_WIN",     "EISSTOCK_WIN",
                                                    nullptr,          "XCSPRINT_WIN",  "BIGAIR_WIN",     "HALFPIPE_WIN",  nullptr,
                                                    "SBX_WIN",        "SLOPESTYLE_WIN" };
                const int d = m_settings.m_discipline;
                if ( d > 0 && d < static_cast<int>( sizeof( wins ) / sizeof( wins[0] ) ) && wins[d] ) unlockAchievement( m_settings, wins[d] );
                if ( careerIsTeamPlace( d, placeChoice() ) && d != D_BOB ) unlockAchievement( m_settings, "TEAM_WIN" );   // (the monobob: a format, no team)
            }
            if ( m_dailySport ) finishDailySport( m_sport->finished(), places[0], m_sport->fieldSize() );
            const bool celebrate = m_games && !m_party && over && !m_sportCeremony && ceremonies() && podium.m_count > 0;
            const bool bibs = dynamic_cast<const Downhill *>( m_sport.get() ) != nullptr;
            int        numbers[3] = { 0, 0, 0 };
            for ( int k = 0; k < podium.m_count && bibs; ++k )
                numbers[k] = static_cast<const Downhill *>( m_sport.get() )->bibOf( podium.m_name[k] );
            const std::string title = sportTitle();
            const int         weather = sportWeather();
            const bool        raceRun = m_sport->finished();
            const bool        recap = m_recapArmed && m_recapFinal;
            m_careerField = m_sport->fieldSize();
            m_sport.reset();
            endDailySport();
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
            if ( recap ) startRecap();
            armRecap( false );
            // In the winter games their ceremony first (unless it was watched on the result), then the medal table.
            if ( celebrate )
                startCeremony( podium, places, numbers, title, weather,
                               [this, podium, places]() { finishGamesEvent( podium, places[0], places[1] ); } );
            else if ( m_career && m_sportDrill )
                careerDrillDone( raceRun );
            else if ( m_games && over )
                finishGamesEvent( podium, places[0], places[1] );
            else if ( m_games )
                endGames();
        }
        if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
        return;
    }

    if ( m_flyover && m_state != StateE::GATE ) m_flyover.reset();
    if ( m_flyover )
        updateFlyover( in, dt );
    else if ( m_photo )
        updatePhoto( in, dt );
    else if ( m_paused )
        updatePause( in );
    else
    {
        if ( m_state != StateE::TITLE && m_state != StateE::GAMES && photoWanted() )
            startPhoto( jumpView(), jumperCentre() );
        else if ( in.m_pause && m_state != StateE::TITLE && m_state != StateE::GAMES )
        {
            m_paused = true;
            m_pauseItem = 0;
        }
        else
            {
                // "Erste Schritte" of the jumping: the step may slow the clock or stand it still until the player presses.
                float tutorScale = 1.0f;
                if ( m_tutor.active() && ( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) )
                {
                    tutorJumpEvents();
                    m_tutor.update( in, dt, m_gamepad );
                    tutorScale = m_tutor.timeScale();
                }
                switch ( m_state )
                {
                case StateE::TITLE: updateTitle( in ); break;
                case StateE::GATE: if ( tutorScale > 0.0f ) updateGate( in, dt * tutorScale ); break;
                case StateE::JUMP: if ( tutorScale > 0.0f ) updateJump( in, dt * tutorScale ); break;
                case StateE::RESULT: updateResult( in ); break;
                case StateE::GAMES: updateGames( in ); break;
                default: break;
                }
            }
    }

    m_renderer.setStill( m_photo || m_state == StateE::TITLE );   // the menu's pages change without the television's wipe
    if ( !m_paused && !m_photo )
    {
        if ( m_state != StateE::JUMP ) m_wind.update( dt );
        const bool good = m_state == StateE::RESULT || m_jumper.phase() == PhaseE::STOPPED;
        const bool celebrate = good && m_jumper.report().m_landing != LandingE::FALL &&
                               m_jumper.report().m_distance >= m_hill.spec().m_k - 3.0f;
        m_cheer = approach( m_cheer, celebrate ? 1.0f : 0.0f, 4.0f, dt );
        if ( m_launch.m_pose >= 0 )
            updatePoseView( dt );
        else if ( athletePage() )
            updateAthleteView( dt );
        else if ( m_replay )
            m_figure.update( m_replayFrame.m_pose, 0.0f, m_outfit, dt, &m_replayFrame.m_m );
        else
        {
            const Matrix world = jumperMatrix();
            m_figure.update( m_jumper.pose(), m_cheer, m_outfit, dt, &world );
        }
        // The camera after the body: the helmet camera sits at this frame's eyes.
        if ( m_state == StateE::TITLE || m_state == StateE::GAMES )
            m_camera.orbit( m_hill, m_world, m_time );
        else
        {
            Vector3 eye, look;
            m_figure.eyes( jumperMatrix(), eye, look );
            m_camera.setEyes( eye, look );
            m_camera.update( m_jumper, m_world, static_cast<ViewE>( m_settings.m_view ), dt );
        }
        updateParticles( dt );
        updateBody( dt );
        const Vector3 eye = m_launch.m_pose >= 0 || athletePage() ? m_poseCam.position : m_flyover ? m_flyover->camera().position : m_camera.camera().position;
        m_fans.update( m_figure, m_crowdExcite, eye, dt );
    }
    updateSound( dt );

    BeginDrawing();
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    // Behind the menu's picture the scene is not drawn (it saves the Steam Deck's battery).
    updateMenuArt( dt );
    if ( m_state != StateE::TITLE || m_launch.m_pose >= 0 || athletePage() || m_photo || !m_menuArt.covers() )
        drawScene();
    else
        m_renderer.forgetCamera();
    // A moment's still of the scene alone, before the display goes over it.
    if ( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) grabClean( false );
    if ( m_launch.m_pose < 0 && !m_photo && !benchOn() ) switch ( m_state )
        {
        case StateE::TITLE: drawTitle(); break;
        case StateE::GATE:
            if ( m_flyover )
                drawFlyover();
            else
                drawGate();
            break;
        case StateE::JUMP: drawJump(); break;
        case StateE::RESULT: drawResult(); break;
        case StateE::GAMES: drawGames(); break;
        default: break;
        }
    // The broadcast's layer: on the hill its bug, everywhere the bands of the cuts.
    const bool onAir = m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT;
    if ( m_launch.m_pose < 0 && !m_photo && !benchOn() ) tvOverlay( m_ui, m_renderer, onAir, m_settings.m_showFps );
    if ( m_photo )
        finishPhoto();
    else if ( m_paused )
        drawPause();
    if ( m_tutor.active() && !m_photo && ( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) )
        m_tutor.draw( m_ui, m_settings, m_gamepad );
    drawSubtitle();
    drawToast( dt );
    drawFps();
    EndDrawing();

    takeScreenshot();
    grabHighlight();
    if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
}

void Game::printBench() const
{
    // The frame times after the first seconds: the mean, the slow ones (95th and 99th percentile), as one line to
    // compare the graphics levels and the machines (tools/bench.ps1, tools/bench.sh run every discipline).
    if ( m_benchFrames.empty() ) return;
    std::vector<float> f = m_benchFrames;
    std::sort( f.begin(), f.end() );
    double sum = 0.0;
    for ( float x : f ) sum += x;
    const float mean = static_cast<float>( sum / f.size() );
    auto        pct = [&]( float p ) { return f[std::min( f.size() - 1, static_cast<size_t>( p * f.size() ) )]; };
    // The evenness of the pace (--pace): the spread of the frame times round their mean, and how many frames were
    // more than a quarter longer or shorter than it (a stutter the eye sees even when the mean is right).
    double var = 0.0;
    size_t uneven = 0;
    for ( float x : f )
    {
        var += ( x - mean ) * ( x - mean );
        if ( std::fabs( x - mean ) > 0.25f * mean ) ++uneven;
    }
    const float sd = static_cast<float>( std::sqrt( var / static_cast<double>( f.size() ) ) );
    std::printf( "BENCH sport=%d graphics=%d size=%dx%d frames=%zu mean=%.2fms fps=%.0f p95=%.2fms p99=%.2fms update=%.2fms draw-cpu=%.2fms "
                 "sd=%.2fms max=%.2fms uneven=%.1f%% cap=%d screen=%dHz sync=%d\n",
                 m_settings.m_discipline, m_settings.m_graphics, GetRenderWidth(), GetRenderHeight(), f.size(), mean * 1000.0f, 1.0f / mean,
                 pct( 0.95f ) * 1000.0f, pct( 0.99f ) * 1000.0f, m_benchUpdate * 1000.0 / f.size(), m_benchDraw * 1000.0 / f.size(),
                 sd * 1000.0f, f.back() * 1000.0f, 100.0 * static_cast<double>( uneven ) / static_cast<double>( f.size() ),
                 m_launch.m_fpsCap >= 0 ? m_launch.m_fpsCap : m_settings.m_frameCap, screenRefreshHz(), IsWindowState( FLAG_VSYNC_HINT ) ? 1 : 0 );
    std::fflush( stdout );
}

void Game::takeScreenshot()
{
    const float every = m_launch.m_shotEvery;
    // On the motion test bench four pictures belong together: the athlete from behind, left, in front, right, a moment apart.
    const float due = benchOn() ? m_launch.m_shotAt + every * static_cast<float>( m_shotCount / 4 ) + 0.05f * static_cast<float>( m_shotCount % 4 )
                                : m_launch.m_shotAt + every * static_cast<float>( m_shotCount );
    if ( benchOn() ) benchView( m_shotCount );
    if ( !m_launch.m_screenshot.empty() && every > 0.0f && m_launch.m_shotAt >= 0.0f &&
         m_time >= due )
    {
        // A series: name_000.png, name_001.png, ...
        std::string name = m_launch.m_screenshot;
        const size_t dot = name.rfind( '.' );
        char         num[16];
        std::snprintf( num, sizeof( num ), "_%03d", m_shotCount );
        name.insert( dot == std::string::npos ? name.size() : dot, num );
        const int      w = GetRenderWidth(), h = GetRenderHeight();
        unsigned char *pixels = rlReadScreenPixels( w, h );
        Image          shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( shot, name.c_str() );
        UnloadImage( shot );
        ++m_shotCount;
        return;
    }
    if ( !m_launch.m_screenshot.empty() && !m_shotTaken && m_launch.m_shotAt >= 0.0f && m_time >= m_launch.m_shotAt )
    {
        // The framebuffer as it is (LoadImageFromScreen() scales by the desktop's DPI and cuts it off).
        const int      w = GetRenderWidth(), h = GetRenderHeight();
        unsigned char *pixels = rlReadScreenPixels( w, h );
        Image          shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( shot, m_launch.m_screenshot.c_str() );
        UnloadImage( shot );
        m_shotTaken = true;
    }
}

bool Game::guiding() const
{
    // Not in a drill: it has its own hints and keeps the real clock.
    return m_settings.m_guide && m_settings.stat( "guide_done:0" ) == 0.0f && playerJumps() && m_state == StateE::JUMP && !m_replay &&
           m_drill == DrillE::NONE && !m_tutor.active();
}

float Game::guideSlow() const
{
    // The key moments come in slow motion: the edge, the V, the snow.
    if ( !guiding() ) return 1.0f;
    const PhaseE phase = m_jumper.phase();
    if ( phase == PhaseE::INRUN && !m_jumper.takeoffPressed() && m_jumper.timeToEdge() < 0.9f ) return 0.3f;
    if ( phase != PhaseE::FLIGHT ) return 1.0f;
    if ( !m_jumper.tookOff() ) return 0.3f;
    if ( m_jumper.vOpen() < 1.0f ) return 0.35f;
    if ( !m_jumper.landingPressed() && m_jumper.airTime() > 0.6f && m_jumper.timeToImpact() < 1.0f ) return 0.4f;
    return 1.0f;
}

std::string Game::guideText() const
{
    if ( !guiding() ) return "";
    const PhaseE      phase = m_jumper.phase();
    const std::string lr = m_gamepad ? std::string( L( "Stick links/rechts", "Stick left/right" ) )
                                     : keyName( m_settings.m_keys[KA_LEFT] ) + "/" + keyName( m_settings.m_keys[KA_RIGHT] );
    // With the take-off by releasing the button is held in the inrun and let go at the edge.
    const bool release = m_jumper.takeoffByRelease();
    if ( phase == PhaseE::INRUN && !m_jumper.takeoffPressed() )
    {
        if ( m_jumper.timeToEdge() < 0.9f )
            return L( "Jetzt ", "Now " ) + actionKey() +
                   ( release ? L( " loslassen, wenn der Ring gr\xC3\xBCn wird", " release when the ring turns green" )
                             : L( ", wenn der Ring gr\xC3\xBCn wird", " when the ring turns green" ) );
        if ( release && !m_jumper.holding() )
            return actionKey() + L( " gedr\xC3\xBC" "ckt halten \xE2\x80\x93 an der Kante loslassen", " held down \xE2\x80\x93 release it at the edge" );
        if ( m_assist.m_level ) return L( "Der Anlauf l\xC3\xA4uft von allein \xE2\x80\x93 gleich kommt der Absprung", "The in-run runs by itself \xE2\x80\x93 the take-off comes next" );
        return lr + L( ": die Leiste unten im Gr\xC3\xBCn halten", ": keep the bar below in the green" );
    }
    if ( phase != PhaseE::FLIGHT ) return "";
    if ( !m_jumper.tookOff() )
        return release && m_jumper.holding() ? std::string( L( "Jetzt loslassen: abspringen!", "Let go now: jump!" ) )
                                             : actionKey() + L( ": abspringen!", ": jump!" );
    if ( m_jumper.vOpen() < 1.0f && m_assist.m_v ) return L( "Das V \xC3\xB6" "ffnet sich von allein", "The V opens by itself" );
    if ( m_jumper.vOpen() < 1.0f )
        return ( m_gamepad ? std::string( L( "Stick zur\xC3\xBC" "ckziehen", "Pull the stick back" ) )
                           : keyName( m_settings.m_keys[KA_DOWN] ) + L( " halten", " held" ) ) +
               L( ": Ski zum V \xC3\xB6" "ffnen", ": open the skis to a V" );
    if ( m_jumper.landingPressed() ) return "";
    if ( m_jumper.airTime() > 0.6f && m_jumper.timeToImpact() < 1.0f )
        return L( "Jetzt ", "Now " ) + actionKey() + L( ": Telemark, wenn der Ring gr\xC3\xBCn wird", ": telemark, when the ring turns green" );
    if ( m_assist.m_level ) return L( "Der K\xC3\xB6rper wird f\xC3\xBC" "r dich gerade gehalten", "Your body is held level for you" );
    return lr + L( ": gerade bleiben, die Leiste im Gr\xC3\xBCn", ": stay level, the bar in the green" );
}

void Game::drawTakeoffZone()
{
    // Where the button makes a perfect jump (green) and a still good one (pale yellow), painted on the table with the
    // take-off bar's difficulties; the green lights up while the feet are on it.
    const DifficultyS &diff = difficulty( m_settings.m_difficulty );
    const PhaseE       phase = m_jumper.phase();
    if ( !diff.m_timingAid || !( m_state == StateE::GATE || ( m_state == StateE::JUMP && phase == PhaseE::INRUN ) ) ) return;
    const float v = phase == PhaseE::INRUN ? m_jumper.speed() : m_hill.referenceSpeed();
    const float early = -( TakeoffBestOffset - diff.m_takeoffPerfect );   // seconds before the edge
    const float late = std::max( 0.0f, -( TakeoffBestOffset + diff.m_takeoffPerfect ) );
    const float good = early + diff.m_takeoffSigma;
    const float toEdge = m_jumper.distanceToEdge();
    const bool  on = phase == PhaseE::INRUN && toEdge <= early * v && toEdge >= late * v;
    // In their own soft light, so the shadow over the table does not swallow them.
    m_world.drawTableZone( m_renderer, good * v, early * v, { 125, 105, 50, 255 }, true );
    const Color perfect = colorBlind() ? ( on ? Color{ 70, 150, 215, 255 } : Color{ 40, 105, 165, 255 } )
                                       : ( on ? Color{ 80, 185, 105, 255 } : Color{ 45, 140, 70, 255 } );
    m_world.drawTableZone( m_renderer, early * v, late * v, perfect, true );
}

void Game::drawScene()
{
    const bool posing = m_launch.m_pose >= 0 || athletePage();
    const Camera3D &view = jumpView();
    // Fog can lie in the valley round the outrun (with the weather that brings it).
    m_renderer.setFogBank( m_hill.pointAtDistance( m_hill.profileLength() ).y - 4.0f, 16.0f );
    m_world.setPanorama( m_renderer );
    // The depth of field: the photo mode's, the replay's long lenses sharp on the jumper.
    if ( m_photo )
        m_renderer.setFocus( m_photoDist, photoAperture() );
    else if ( m_replay )
    {
        m_renderer.setFocus( Vector3Distance( view.position, { m_replayFrame.m_m.m12, m_replayFrame.m_m.m13, m_replayFrame.m_m.m14 } ), 0.9f );
        if ( m_settings.m_graphics >= 1 ) m_renderer.setMotionBlur( m_director.blur( m_replayT ) );   // the super slow motion
    }
    const bool  flying = m_jumper.phase() == PhaseE::FLIGHT;
    const float glow = flying ? 0.6f + 0.4f * std::sin( m_time * 6.0f ) : 0.3f;
    // The jumper's shadow, softer the higher he flies.
    const Matrix  jm = posing ? m_poseAt : shownJumper();
    const Vector3 up = { jm.m4, jm.m5, jm.m6 }, fwd = { jm.m8, jm.m9, jm.m10 };
    const Vector3 centre = Vector3{ jm.m12, jm.m13, jm.m14 } + up * 0.5f + fwd * 0.25f;
    const float   height = m_replay ? m_replayFrame.m_height : m_jumper.heightAboveGround();
    const bool    shown = m_state != StateE::TITLE || posing;
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the snow thrown up and falling.
    auto scene = [&]( bool shadow )
    {
    m_world.draw( m_renderer, m_light.m_night > 0.5f );
    m_world.drawFlags( m_renderer, m_wind, m_time );
    m_fans.draw( m_renderer, m_figure );
    // The snow of a fall on the suit (in the replay only from the fall on).
    if ( shown ) m_figure.draw( m_renderer, jm, m_outfit, m_replay && m_replayT < m_landAt ? nullptr : &m_suitSnow );
    if ( shadow ) return;
    if ( !posing && !m_replay && !m_photo ) drawTakeoffZone();
    // The session's tracks: grey-blue grooves pressed into the snow, a fall's wide smear.
    if ( !posing && m_marks.size() > 1 )
    {
        const Vector3 trackSun = Vector3Normalize( m_light.m_sunDir );
        beginGrooves();
        for ( size_t i = 1; i < m_marks.size(); ++i )
        {
            const MarkS &a = m_marks[i - 1], &b = m_marks[i];
            if ( a.m_run != b.m_run || ( m_replay && b.m_run == m_round ) ) continue;   // the replay's own come later
            if ( b.m_width > 0.3f )
            {
                rlColor4ub( 120, 135, 165, 150 );
                rlVertex3f( a.m_pos.x, a.m_pos.y, a.m_pos.z - a.m_width );
                rlVertex3f( a.m_pos.x, a.m_pos.y, a.m_pos.z + a.m_width );
                rlVertex3f( b.m_pos.x, b.m_pos.y, b.m_pos.z + b.m_width );
                rlVertex3f( b.m_pos.x, b.m_pos.y, b.m_pos.z - b.m_width );
                continue;
            }
            for ( float side : { -1.0f, 1.0f } )
                drawGroove( { a.m_pos.x, a.m_pos.y, a.m_pos.z + side * a.m_width }, { b.m_pos.x, b.m_pos.y, b.m_pos.z + side * b.m_width },
                            { 0.04f, 0.0f, 1.0f }, m_renderer.camera(), trackSun );
        }
        rlEnd();
    }
    if ( !posing && m_gate > 0 && m_settings.m_gateChoice && !m_daily && m_drill == DrillE::NONE && m_state != StateE::TITLE )
        m_world.drawGateBar( m_renderer, static_cast<float>( m_gate ) * GateStep );
    // The record jump as a ghost, a little to the side, on the same clock from the push-off (not in a drill).
    GhostFrameS g;
    if ( !posing && !m_replay && m_settings.m_ghost && playerJumps() && m_state == StateE::JUMP && m_drill == DrillE::NONE &&
         m_jumpGhost.at( m_jumper.time(), g ) )
    {
        Matrix gm = g.m_m;
        gm.m14 += 1.3f;
        m_figure.update( stagePose( g.m_a, g.m_b ), 0.0f, m_outfit, 0.0f );
        m_renderer.setGhost( true );
        m_figure.draw( m_renderer, gm, m_outfit );
        m_renderer.setGhost( false );
    }
    if ( m_launch.m_debug )
    {
        DrawCube( { jm.m12, jm.m13, jm.m14 }, 0.3f, 0.3f, 0.3f, RED );
        TraceLog( LOG_INFO, "jumper %.1f %.1f %.1f  camera %.1f %.1f %.1f", jm.m12, jm.m13, jm.m14,
                  m_camera.camera().position.x, m_camera.camera().position.y, m_camera.camera().position.z );
    }
    // Camera flashes in the crowd while a jumper is in the air or landing: brief, bright enough to bloom.
    if ( m_state == StateE::JUMP && !m_replay && !m_world.fanSpots().empty() &&
         ( m_jumper.phase() == PhaseE::FLIGHT || ( m_jumper.phase() == PhaseE::OUTRUN && m_jumper.phaseTime() < 2.0f ) ) )
    {
        static Mesh flash = {};
        if ( flash.vertexCount == 0 ) flash = GenMeshCube( 0.30f, 0.30f, 0.30f );
        const std::vector<Vector3> &spots = m_world.fanSpots();
        const unsigned              tick = static_cast<unsigned>( m_time * 30.0f );
        for ( unsigned k = 0; k < 4; ++k )
        {
            uint32_t hsh = ( tick * 4u + k ) * 2654435761u;
            hsh ^= hsh >> 13;
            if ( hsh % 5u != 0u ) continue;   // about one flash in five slots
            const Vector3 p = spots[( hsh >> 4 ) % spots.size()] + Vector3{ 0.0f, 1.7f, 0.0f };
            m_renderer.draw( flash, SurfaceE::GLOW, MatrixTranslate( p.x, p.y, p.z ), { 255, 255, 255, 255 } );
        }
    }
    // The thrown-up powder: soft little clouds that grow as they drift and thin out.
    beginPuffs();
    const Vector3 sunTo = Vector3Normalize( m_light.m_sunDir );
    for ( const ParticleS &p : m_particles )
    {
        const unsigned char a = static_cast<unsigned char>( clampf( p.m_life * 1.2f, 0.0f, 1.0f ) * 150.0f );
        const float         grow = 1.0f + 2.2f * clampf( 1.4f - p.m_life, 0.0f, 1.4f );
        drawPuff( view, p.m_pos, p.m_size * 4.0f * grow, { 246, 249, 255, a }, sunTo );
    }
    endPuffs();
    if ( shown && !posing ) m_breath.draw( view, m_light );
    // The flakes as small squares facing the camera, fainter far away.
    {
        const Camera3D &c = view;
        const Vector3   viewDir = Vector3Normalize( c.target - c.position );
        const Vector3   right = Vector3Normalize( Vector3CrossProduct( viewDir, c.up ) );
        const Vector3   above = Vector3CrossProduct( right, viewDir );
        // At night the floodlights catch the falling snow: flakes in the lit arena shine, the ones outside are dim.
        const Vector3 zone = m_world.lampZone();
        const float   night = m_light.m_night;
        // In a storm the flakes are streaks along the wind (where each was a moment ago), fading to their tail.
        const Vector3 tail = stormDrift() * -0.045f;
        const bool    streak = Vector3Length( tail ) > 0.12f;
        rlBegin( RL_QUADS );
        for ( const Vector3 &f : m_flakes )
        {
            const Vector3 rel = f - c.position;
            const float   d = Vector3DotProduct( rel, viewDir );
            if ( d < 0.5f ) continue;
            const float lit = night > 0.5f ? ( f.x > zone.x && f.x < zone.y && std::fabs( f.z ) < zone.z ? 1.0f : 0.25f ) : 1.0f;
            // In a floodlight's beam a flake catches its light and glitters.
            const float beam = night > 0.5f ? beamLight( m_world.beams(), f ) : 0.0f;
            const float s = ( streak ? 0.013f : 0.022f ) * ( night > 0.5f ? 1.0f + 0.5f * lit + 0.7f * beam : 1.0f );
            const float near = streak ? clampf( ( d - 2.5f ) / 3.0f, 0.0f, 1.0f ) : 1.0f;   // not over the lens
            const float far = clampf( 1.0f - d / flakeBox(), 0.0f, 1.0f );
            const unsigned char a =
                static_cast<unsigned char>( std::min( 255.0f, 200.0f * near * ( lit + 0.6f * beam ) * far ) );
            Vector3             r = right * s, u = above * s;
            const unsigned char cg = night > 0.5f ? 246 : 255, cb = night > 0.5f ? 225 : 255;
            if ( streak )
            {
                const Vector3 across = Vector3CrossProduct( Vector3Normalize( rel ), tail );
                r = Vector3Length( across ) > 1e-4f ? Vector3Normalize( across ) * s : r;
                u = {};
            }
            rlColor4ub( 255, cg, cb, a );
            const Vector3 p0 = f - r - u, p1 = f + r - u;
            const Vector3 p2 = ( streak ? f + tail : f ) + r + u, p3 = ( streak ? f + tail : f ) - r + u;
            rlVertex3f( p0.x, p0.y, p0.z );
            rlVertex3f( p1.x, p1.y, p1.z );
            rlColor4ub( 255, cg, cb, streak ? 0 : a );
            rlVertex3f( p2.x, p2.y, p2.z );
            rlVertex3f( p3.x, p3.y, p3.z );
        }
        rlEnd();
    }
    // At night the floodlights' beams through the haze and the falling snow.
    drawBeams( m_world.beams(), view, m_light, m_settings.m_graphics );
    };
    // The shadow map round the jumper and where his shadow falls (the sun's ray through him to the ground); on the
    // title round what the camera looks at.
    const Vector3 sun = Vector3Normalize( m_light.m_sunDir );
    const Vector3 at = { jm.m12, jm.m13, jm.m14 };
    // In the flight over the hill round what the camera looks at.
    const bool    near = shown && !m_flyover;
    const Vector3 focus = near ? at - sun * ( 0.5f * height / std::max( sun.y, 0.2f ) ) : view.target;
    m_renderer.shadowPass( focus, near ? 45.0f + 0.6f * height : 90.0f, m_light, [&]() { scene( true ); } );
    m_world.tv().capture( m_renderer, view, at, m_light, m_time,
                          [&]() { scene( true ); } );   // the video wall's picture
    m_renderer.setReplay( m_replay );
    m_renderer.begin( view, m_light, m_time );
    m_renderer.setMarks( m_hill.spec().m_k, m_hill.spec().m_hs, m_state == StateE::TITLE ? 0.0f : m_target, glow );
    m_renderer.setShadow( centre, fwd, { 1.45f + 0.04f * height, 0.55f + 0.03f * height },
                          shown ? 0.62f * m_light.m_shadow * clampf( 1.0f - height / 45.0f, 0.3f, 1.0f ) : 0.0f );
    const Vector3 zone = m_world.lampZone();
    m_renderer.setLampZone( zone.x, zone.y, zone.z );
    m_renderer.setFloods( m_world.floods() );
    if ( m_light.m_night > 0.5f ) m_renderer.setLampLevel( 0.62f );   // the floodlights must not wash the landing out flat white
    scene( false );
    // The speed smears the edges of the picture in the inrun and in the air (seen from behind).
    const PhaseE ph = m_jumper.phase();
    if ( !m_replay && !posing && m_state == StateE::JUMP && ( ph == PhaseE::INRUN || ph == PhaseE::FLIGHT ) &&
         m_settings.m_view != static_cast<int>( ViewE::TV ) )
    {
        // The graphics levels have less of it: none on low; on medium the blur is lighter and the tracks of the slope
        // streaming past come in only close above it.
        const float tier = m_settings.m_graphics >= 2 ? 1.0f : m_settings.m_graphics == 1 ? 0.6f : 0.0f;
        m_renderer.setMotionBlur( 0.5f * ( m_jumper.speed() - 22.0f ) / 14.0f * tier );
        // In the air the hill's snow streams under him: the corduroy and the tracks, stronger the lower and faster he flies.
        if ( ph == PhaseE::FLIGHT && m_jumper.tookOff() && m_settings.m_graphics >= 1 )
            m_renderer.setSnowStreaks( 0.55f * snowStreaks( m_jumper.speed(), 20.0f, 30.0f ) * ( 1.0f - smooth01( m_jumper.heightAboveGround() / 28.0f ) ) *
                                       ( m_settings.m_graphics >= 2 ? 1.0f : 0.6f ) );
    }
    m_renderer.end();
}

}   // namespace coldgold
