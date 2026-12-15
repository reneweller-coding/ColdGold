/**
 * @file Game.cpp
 * @brief The game's flow: menu, gate, jump, score.
 * @author Rene Weller
 */
#include "Game.h"

#include "Biathlon.h"
#include "Bob.h"
#include "Commentary.h"
#include "Curling.h"
#include "Downhill.h"
#include "Achievements.h"
#include "Athletes.h"
#include "Broadcast.h"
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

bool photoPressed( const SettingsS &s );

namespace
{

constexpr float GateWait = 1.6f;    ///< seconds of red before green
constexpr float GateTime = 10.0f;   ///< seconds to start after green
/// In the air the jump's clock runs slower by the option (off, light, strong): the flight lasts longer, its physics and
/// distances stay.
constexpr float FlightTimeScale[3] = { 1.0f, 0.8f, 0.65f };
constexpr int   DailyTries = 3;     ///< jumps of the day's challenge that count
constexpr int   DailyField = 30;    ///< computer jumpers it is measured against
constexpr float GateStep = 0.45f;   ///< metres between two gates along the inrun
constexpr float DrillEdgeLead = 3.0f;   ///< the take-off drill hands over this long before the edge (s)
constexpr float DrillAirLead = 2.5f;    ///< the landing drill hands over this long before the snow (s)

/**
 * @param[in] date  YYYYMMDD
 * @param[in] what  "points", "distance", "tries", "hill", "place"
 * @return the statistics' key of the day's challenge
 */
std::string dailyKey( int date, const char *what )
{
    return "daily:" + std::to_string( date ) + ":" + what;
}
constexpr int   MaxGates = 5;       ///< how far down the player may go
/// A gate's compensation, in metres the best jumper loses by it; a little more than fair, so going down pays for a
/// jumper who still reaches 95 % of the hill size (the coaches' rule).
constexpr float GateBonus = 1.2f;

/**
 * @brief The jumper's posture as one number for a ghost: the stages in their order (sit, tuck, extension, flight,
 *        telemark, standing, fall), blended between neighbours.
 * @param[in] p  the posture
 * @return 0..6
 */
float poseStage( const PoseS &p )
{
    const float w[7] = { p.m_sit, p.m_tuck, p.m_extend, p.m_flight, p.m_telemark, p.m_stand, p.m_fall };
    float       sum = 0.0f, at = 0.0f;
    for ( int i = 0; i < 7; ++i )
    {
        sum += w[i];
        at += w[i] * static_cast<float>( i );
    }
    return sum > 1e-3f ? at / sum : 5.0f;
}

/**
 * @brief The posture back from poseStage().
 * @param[in] stage   0..6
 * @param[in] spread  the V's opening
 * @return the posture
 */
PoseS stagePose( float stage, float spread )
{
    PoseS  p;
    float *w[7] = { &p.m_sit, &p.m_tuck, &p.m_extend, &p.m_flight, &p.m_telemark, &p.m_stand, &p.m_fall };
    stage = clampf( stage, 0.0f, 6.0f );
    const int   i = std::min( 5, static_cast<int>( stage ) );
    const float f = stage - static_cast<float>( i );
    *w[i] = 1.0f - f;
    *w[i + 1] = f;
    p.m_vSpread = spread;
    return p;
}

/** @return half the size of the box the flakes fall in round the camera (smaller and denser in a storm) */
float flakeBox()
{
    return Vector3Length( stormDrift() ) > 1.0f ? 14.0f : 32.0f;
}

/** @brief Suit colours to choose from (a new one for each body). */
const OutfitS Outfits[] = {
    { { 30, 90, 200, 255 },
      { 240, 240, 245, 255 },
      { 20, 40, 110, 255 },
      { 235, 235, 240, 255 },
      { 250, 200, 30, 255 },
      false },
    { { 200, 30, 40, 255 },
      { 245, 245, 245, 255 },
      { 40, 40, 46, 255 },
      { 200, 30, 40, 255 },
      { 240, 240, 240, 255 },
      false },
};

}   // namespace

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
    if ( d == D_BIATHLON ) return static_cast<int>( biathlonVenues().size() );
    return static_cast<int>( d == D_DOWNHILL || d == D_GIANT ? downhillCourses().size()
                             : d == D_BOB || d == D_SKELETON || d == D_LUGE ? bobTracks().size()
                                                             : curlingVenues().size() );
}

std::string Game::placeName( int i ) const
{
    const int d = m_settings.m_discipline;
    if ( const SportInfoS *info = sportInfo( d ) ) return info->m_placeName( i );
    if ( d == D_GAMES ) return i == 1 ? L( "gro\xC3\x9F (alle 16 Sportarten)", "grand (all 16 sports)" ) : L( "klassisch (7)", "classic (7)" );
    if ( d == D_BIATHLON ) return biathlonVenues()[i].m_name;
    return d == D_DOWNHILL || d == D_GIANT          ? downhillCourses()[i].m_name
           : d == D_BOB || d == D_SKELETON || d == D_LUGE ? bobTracks()[i].m_name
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
    m_menuPage = std::clamp( m_launch.m_page, 0, 5 );
    m_menuItem = std::max( m_launch.m_item, 0 );
    m_ui.init();
    loadMark( "Ui::init (fonts)" );
    setLanguage( static_cast<LangE>( m_launch.m_language >= 0 ? m_launch.m_language : m_settings.m_language ) );
    setColorBlind( m_settings.m_colorBlind );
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
            startSport( false, m_launch.m_drill > 0 );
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
    else if ( !m_launch.m_career.empty() )
    {
        m_settings.m_discipline = D_CAREER;
        openCareer();
    }
    else if ( m_launch.m_daily )
        startDaily();
    else if ( m_launch.m_nordic )
    {
        m_inCompetition = true;
        m_nordic = true;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female, 7u, m_settings.m_players, 1 );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        toGate();
    }
    else if ( m_launch.m_team )
    {
        m_inCompetition = true;
        m_teamHumans = m_settings.m_teamAll ? 4 : std::clamp( m_settings.m_players, 1, 2 );
        m_competition.startTeams( m_settings.m_difficulty, m_settings.m_female, 5u, m_teamHumans );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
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
        toGate();
    return true;
}

void Game::shutdown()
{
    if ( m_launch.m_bench ) printBench();
    steamShutdown();
    rumbleShutdown();
    m_world.unload();
    m_fans.unload();
    m_figure.unload();
    if ( m_launch.m_commentaryLog )
        for ( const std::string &l : commentary().log() ) std::printf( "COMMENTARY %s\n", l.c_str() );
    commentary().shutdown();
    m_audio.shutdown();
    m_ui.shutdown();
    m_renderer.shutdown();
}

void Game::loadHill( int index )
{
    if ( index == m_hillIndex ) return;
    m_hillIndex = index;
    loadMark( "  hill: start" );
    m_hill.build( hillSpecs()[index] );
    loadMark( "  hill: built" );
    m_world.build( m_hill );
    loadMark( "  hill: world built" );
    m_light = lightPreset( m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds : static_cast<int>( m_hill.spec().m_light ) );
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
    m_particles.clear();
    m_breath.clear();
    m_breathEffort = 0.0f;
    // The weather: the hill's own, in a series each competition its own.
    m_weatherKind = m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds
                                            : eventWeather( static_cast<int>( m_hill.spec().m_light ), weatherSeed() );
    m_light = lightPreset( m_weatherKind );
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
    if ( m_launch.m_bench && m_time > 3.0f ) m_benchFrames.push_back( dt );   // after the loading's first frames
    m_time += dt;
    m_stateTime += dt;
    tvFrame( dt );
    if ( !m_launch.m_demo ) m_settings.count( "seconds", dt );
    rumbleUpdate( dt );
    InputS in = m_input.read( dt );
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
        m_nordic = false;
        m_drill = DrillE::NONE;
        tvReset();   // the menu is off the air
    }
    // The generated music of the scene (the menus', the venue's between the runs, the ceremony's) and the voices.
    commentary().frame( m_ceremony                    ? SceneE::CEREMONY
                        : m_state == StateE::TITLE    ? SceneE::MENU
                        : m_state == StateE::GAMES    ? SceneE::GAMES
                                                      : SceneE::EVENT,
                        m_settings, m_launch.m_demo, m_audio, dt );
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
        const double t0 = GetTime();
        // The guided play until this sport has been finished once (with the option): slower at its key moments. Not
        // in a drill, which says what to do itself and keeps the real clock.
        const std::string guideKey = "guide_done:" + std::to_string( m_sportDiscipline );
        const bool        guided = m_settings.m_guide && !m_launch.m_demo && !m_sportDrill && m_settings.stat( guideKey ) == 0.0f;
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
        if ( !still ) m_sport->frame( c, in, guided ? dt * m_sport->guideTimeScale() : dt );
        // A win: the fanfare as soon as the result is final.
        const bool finished = m_sport->finished();
        if ( finished && !m_sportFinished && !m_launch.m_demo )
        {
            if ( guided ) m_settings.m_stats[guideKey] = 1.0f;   // the guided play has done its work here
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
        m_renderer.setStill( still );
        if ( still && !flying ) m_renderer.setFocus( m_photoDist, photoAperture() );
        BeginDrawing();
        m_sport->draw( c );
        if ( flying )
        {
            // The sport's own display hidden under its picture once more; the flight's lower third.
            m_renderer.recomposite();
            m_flyover->drawInsert( m_ui, sportTitle(), std::string( weatherName( sportWeather() ) ) + "  \xC2\xB7  " + sportEvent(),
                                   actionKey() + L( ": \xC3\xBC" "berspringen", ": skip" ) );
        }
        // The broadcast's layer: the lower thirds, the bug, the bands of the cuts (not over the photo mode's).
        if ( flying || !still ) tvOverlay( m_ui, m_renderer, true, m_settings.m_showFps );
        else if ( still )
        {
            // The sport's own display hidden under its picture once more; then the photo mode's.
            m_renderer.recomposite();
            finishPhoto();
        }
        else if ( guided )
            drawGuidePanel( m_sport->guide( c ), m_sport->guideHeight() );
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
            if ( m_sport->finished() && podium.m_count > 0 && podium.m_human[0] >= 0 )
            {
                // By DisciplineE; none for ski jumping (its own wins), the games, the Nordic combined, luge and the season.
                static const char *const wins[] = { nullptr,         "DOWNHILL_WIN",   "BOB_WIN",        "CURLING_WIN",   "GIANT_WIN",
                                                    "SKELETON_WIN",  "BIATHLON_WIN",   nullptr,          nullptr,         nullptr,
                                                    nullptr,         "SLALOM_WIN",     "PARALLEL_WIN",   "SKICROSS_WIN",  "SPEEDSKATE_WIN",
                                                    "SHORTTRACK_WIN", "AERIALS_WIN",   "MOGULS_WIN",     "SKIMO_WIN",     "EISSTOCK_WIN" };
                const int d = m_settings.m_discipline;
                if ( d > 0 && d < static_cast<int>( sizeof( wins ) / sizeof( wins[0] ) ) && wins[d] ) unlockAchievement( m_settings, wins[d] );
            }
            if ( m_dailySport ) finishDailySport( m_sport->finished(), places[0], m_sport->fieldSize() );
            const bool celebrate = m_games && over && !m_sportCeremony && ceremonies() && podium.m_count > 0;
            const bool bibs = dynamic_cast<const Downhill *>( m_sport.get() ) != nullptr;
            int        numbers[3] = { 0, 0, 0 };
            for ( int k = 0; k < podium.m_count && bibs; ++k )
                numbers[k] = static_cast<const Downhill *>( m_sport.get() )->bibOf( podium.m_name[k] );
            const std::string title = sportTitle();
            const int         weather = sportWeather();
            const bool        raceRun = m_sport->finished();
            m_careerField = m_sport->fieldSize();
            m_sport.reset();
            endDailySport();
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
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
            switch ( m_state )
            {
            case StateE::TITLE: updateTitle( in ); break;
            case StateE::GATE: updateGate( in, dt ); break;
            case StateE::JUMP: updateJump( in, dt ); break;
            case StateE::RESULT: updateResult( in ); break;
            case StateE::GAMES: updateGames( in ); break;
            default: break;
            }
    }

    m_renderer.setStill( m_photo );
    if ( !m_paused && !m_photo )
    {
        if ( m_state != StateE::JUMP ) m_wind.update( dt );
        const bool good = m_state == StateE::RESULT || m_jumper.phase() == PhaseE::STOPPED;
        const bool celebrate = good && m_jumper.report().m_landing != LandingE::FALL &&
                               m_jumper.report().m_distance >= m_hill.spec().m_k - 3.0f;
        m_cheer = approach( m_cheer, celebrate ? 1.0f : 0.0f, 4.0f, dt );
        if ( m_launch.m_pose >= 0 )
            updatePoseView( dt );
        else if ( m_replay )
            m_figure.update( m_replayFrame.m_pose, 0.0f, m_outfit, dt );
        else
            m_figure.update( m_jumper.pose(), m_cheer, m_outfit, dt );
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
        const Vector3 eye = m_launch.m_pose >= 0 ? m_poseCam.position : m_flyover ? m_flyover->camera().position : m_camera.camera().position;
        m_fans.update( m_figure, m_crowdExcite, eye, dt );
    }
    updateSound( dt );

    BeginDrawing();
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    drawScene();
    if ( m_launch.m_pose < 0 && !m_photo ) switch ( m_state )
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
    if ( m_launch.m_pose < 0 && !m_photo ) tvOverlay( m_ui, m_renderer, onAir, m_settings.m_showFps );
    if ( m_photo )
        finishPhoto();
    else if ( m_paused )
        drawPause();
    drawSubtitle();
    drawToast( dt );
    drawFps();
    EndDrawing();

    takeScreenshot();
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
    std::printf( "BENCH sport=%d graphics=%d size=%dx%d frames=%zu mean=%.2fms fps=%.0f p95=%.2fms p99=%.2fms update=%.2fms draw-cpu=%.2fms\n",
                 m_settings.m_discipline, m_settings.m_graphics, GetRenderWidth(), GetRenderHeight(), f.size(), mean * 1000.0f, 1.0f / mean,
                 pct( 0.95f ) * 1000.0f, pct( 0.99f ) * 1000.0f, m_benchUpdate * 1000.0 / f.size(), m_benchDraw * 1000.0 / f.size() );
    std::fflush( stdout );
}

void Game::takeScreenshot()
{
    const float every = m_launch.m_shotEvery;
    if ( !m_launch.m_screenshot.empty() && every > 0.0f && m_launch.m_shotAt >= 0.0f &&
         m_time >= m_launch.m_shotAt + every * static_cast<float>( m_shotCount ) )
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

std::vector<int> Game::titleItems() const
{
    if ( m_menuPage == 1 )
        return { ITEM_OPT_VOLUME, ITEM_OPT_LANGUAGE, ITEM_OPT_GRAPHICS, ITEM_OPT_FRAMERATE, ITEM_OPT_DISPLAY, ITEM_OPT_VIBRATION, ITEM_OPT_DEADZONE,
                 ITEM_OPT_SENSITIVITY, ITEM_OPT_GHOST, ITEM_OPT_SLOWMO, ITEM_OPT_TAKEOFF, ITEM_OPT_GATE, ITEM_OPT_GUIDE, ITEM_OPT_COLORS,
                 ITEM_OPT_MUSIC, ITEM_OPT_MUSIC_VOLUME, ITEM_OPT_COMMENTARY, ITEM_OPT_VOICE_VOLUME, ITEM_OPT_SUBTITLES, ITEM_OPT_FPS, ITEM_OPT_KEYS, ITEM_OPT_PAD, ITEM_ACHIEVEMENTS, ITEM_STATS, ITEM_BACK };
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
        return { ITEM_DISCIPLINE, ITEM_TRAINING, ITEM_COMPETITION, ITEM_TEAM, ITEM_NORDIC, ITEM_TOUR, ITEM_DAILY, ITEM_HILL,
                 ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_VIEW, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_GAMES )
        return { ITEM_DISCIPLINE, ITEM_COURSE, ITEM_START, ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_SEASON )
        return { ITEM_DISCIPLINE, ITEM_START, ITEM_DIFFICULTY, ITEM_PLAYERS, ITEM_GENDER, ITEM_DESIGN, ITEM_OPTIONS, ITEM_QUIT };
    if ( m_settings.m_discipline == D_CAREER )
        return { ITEM_DISCIPLINE, ITEM_START, ITEM_OPTIONS, ITEM_QUIT };   // the athlete, his difficulty and look are made in the career
    // The other disciplines: the race, then the drill (where there is one) and the day's challenge.
    std::vector<int> items = { ITEM_DISCIPLINE, ITEM_COURSE, ITEM_START };
    if ( hasDrill( m_settings.m_discipline ) ) items.push_back( ITEM_TRAINING );
    if ( hasDaily( m_settings.m_discipline ) ) items.push_back( ITEM_DAILY );
    if ( m_settings.m_discipline == D_CURLING ) items.push_back( ITEM_ENDS );
    if ( m_settings.m_discipline == D_EISSTOCK ) items.push_back( ITEM_SCORING );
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

void Game::startSport( bool event, bool drill )
{
    SportContextS c{ m_renderer, m_ui, m_audio, m_figure, m_settings, m_launch, m_gamepad, event };
    c.m_weatherSeed = weatherSeed();
    c.m_drill = drill;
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
    m_state = StateE::SPORT;
    m_stateTime = 0.0f;
    tvSlate( slateTitle, slateDetail );
    // The broadcast opens with the place, the weather and the event (the flight over the venue shows them itself).
    if ( !m_sportFlyover ) tvInsert( slateTitle, slateDetail, "", 6.0f );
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
    m_menuItem = std::clamp( m_menuItem, 0, count - 1 );
    if ( in.m_up ) m_menuItem = ( m_menuItem + count - 1 ) % count;
    if ( in.m_down ) m_menuItem = ( m_menuItem + 1 ) % count;
    const int  item = items[m_menuItem];
    const bool cycles = item == ITEM_DISCIPLINE || item == ITEM_COURSE || item == ITEM_HILL || item == ITEM_DIFFICULTY ||
                        item == ITEM_GENDER || item == ITEM_VIEW || item == ITEM_PLAYERS || item == ITEM_ENDS || item == ITEM_SCORING ||
                        ( item >= ITEM_OPT_VOLUME && item <= ITEM_OPT_FPS );
    const int  dir = ( in.m_right ? 1 : 0 ) - ( in.m_left ? 1 : 0 ) + ( in.m_accept && cycles ? 1 : 0 );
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
        case ITEM_ENDS: m_settings.m_curlEnds = ( m_settings.m_curlEnds / 2 + 4 + dir - 1 ) % 4 * 2 + 2; break;
        case ITEM_VIEW: m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT ); break;
        case ITEM_OPT_VOLUME:
            m_settings.m_volume = clampf( std::round( m_settings.m_volume * 10.0f + static_cast<float>( dir ) ) / 10.0f, 0.0f, 1.0f );
            m_audio.setVolume( m_settings.m_volume );
            break;
        case ITEM_OPT_LANGUAGE:
            m_settings.m_language = 1 - m_settings.m_language;
            setLanguage( static_cast<LangE>( m_settings.m_language ) );
            break;
        case ITEM_OPT_GRAPHICS:
            m_settings.m_graphics = ( m_settings.m_graphics + 3 + dir ) % 3;
            m_renderer.setQuality( m_settings.m_graphics );
            setCrowdLevel( m_settings.m_graphics );
            break;
        case ITEM_OPT_FRAMERATE:
        {
            // Through unlimited, 60, 40 and 30 frames per second.
            constexpr int n = static_cast<int>( sizeof( FrameCaps ) / sizeof( FrameCaps[0] ) );
            int           at = 0;
            for ( int k = 0; k < n; ++k )
                if ( FrameCaps[k] == m_settings.m_frameCap ) at = k;
            m_settings.m_frameCap = FrameCaps[( at + n + dir ) % n];
            if ( !m_launch.m_bench ) SetTargetFPS( m_settings.m_frameCap );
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
        case ITEM_OPT_MUSIC: m_settings.m_music = !m_settings.m_music; break;
        case ITEM_OPT_MUSIC_VOLUME:
            m_settings.m_musicVolume = clampf( std::round( m_settings.m_musicVolume * 10.0f + static_cast<float>( dir ) ) / 10.0f, 0.0f, 1.0f );
            break;
        case ITEM_OPT_COMMENTARY: m_settings.m_commentary = !m_settings.m_commentary; break;
        case ITEM_OPT_SUBTITLES: m_settings.m_subtitles = !m_settings.m_subtitles; break;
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
        toGate();
        break;
    case ITEM_DAILY:
        if ( m_settings.m_discipline == D_JUMP )
            startDaily();
        else
            startDailySport();
        break;
    case ITEM_NORDIC:
        // The Nordic combined: one competition jump, then the pursuit on the cross-country course.
        m_inCompetition = true;
        m_nordic = true;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female, m_round * 5u + 17u + static_cast<unsigned>( m_time ),
                             m_settings.m_players, 1 );
        m_jumpHuman = 0;
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        toGate();
        break;
    case ITEM_TEAM:
        // Eight nations, four jumpers each; the players' team jumps one of them (or all four).
        m_inCompetition = true;
        m_teamHumans = m_settings.m_teamAll ? 4 : std::clamp( m_settings.m_players, 1, 2 );
        m_competition.startTeams( m_settings.m_difficulty, m_settings.m_female, m_round * 7u + 13u + static_cast<unsigned>( m_time ),
                                  m_teamHumans );
        m_jumpHuman = 0;
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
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
            startGames();
        else if ( m_settings.m_discipline == D_SEASON )
            startSeason();
        else if ( m_settings.m_discipline == D_CAREER )
            openCareer();
        else
            startSport();
        break;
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
void Game::updateGate( const InputS &in, float dt )
{
    if ( in.m_camera ) m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT );
    // With the option the player picks the gate: back goes down (less speed, compensation points), forward up again.
    if ( playerJumps() && m_settings.m_gateChoice && !m_daily && ( in.m_up || in.m_down ) )
    {
        m_gate = std::clamp( m_gate + ( in.m_down ? 1 : -1 ), 0, MaxGates );
        m_jumper.setGate( static_cast<float>( m_gate ) * GateStep );
    }
    if ( !m_green && m_stateTime >= GateWait )
    {
        m_green = true;
        m_audio.beep( true );
        commentary().go( m_inCompetition || m_launch.m_demo ? GoE::LIGHT : GoE::QUIET );
    }
    if ( m_green )
    {
        const float left = GateTime - ( m_stateTime - GateWait );
        const int   shown = std::max( 0, static_cast<int>( std::ceil( left ) ) );
        if ( shown != m_countdown && shown <= 5 && shown > 0 ) m_audio.beep( false );
        m_countdown = shown;
        bool go = left <= 0.0f;
        if ( playerJumps() )
            go = go || in.m_jump.m_action;
        else
            go = go || m_stateTime > GateWait + 1.5f;
        if ( go )
        {
            m_jumper.start();
            m_state = StateE::JUMP;
            m_stateTime = 0.0f;
        }
    }
    // The jumper sits; the look settles.
    JumpInputS none;
    m_accum += dt;
    while ( m_accum >= PhysicsStep )
    {
        m_jumper.step( none, m_wind );
        m_accum -= PhysicsStep;
    }
}

void Game::updateJump( const InputS &in, float dt )
{
    if ( in.m_camera ) m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT );
    // The clock slows gently once he is off the table and picks up again after the landing.
    const bool  air = m_jumper.phase() == PhaseE::FLIGHT && m_jumper.tookOff();
    const float flightScale = FlightTimeScale[std::clamp( m_settings.m_flightSlow, 0, 2 )];
    float       slow = air ? lerpf( 1.0f, flightScale, smooth01( m_jumper.airTime() / 0.4f ) ) : 1.0f;
    slow = std::min( slow, guideSlow() );
    // For beginners the last moments before the edge come a little slower, so the take-off can be timed by eye.
    if ( playerJumps() && m_settings.m_difficulty == 0 && m_jumper.phase() == PhaseE::INRUN && !m_jumper.takeoffPressed() &&
         m_jumper.timeToEdge() < 0.5f )
        slow = std::min( slow, 0.55f );
    m_timeScale = approach( m_timeScale, slow, slow < m_timeScale ? 10.0f : air ? 12.0f : 4.0f, dt );
    const float sim = dt * m_timeScale;
    JumpInputS  ctrl = playerJumps() ? in.m_jump : m_pilot->input( m_jumper, sim );
    if ( playerJumps() ) ctrl.m_hold = in.m_hold;   // the take-off by releasing follows the button held
    m_pendingAction = m_pendingAction || ctrl.m_action;
    m_accum += sim;
    while ( m_accum >= PhysicsStep )
    {
        JumpInputS step = ctrl;
        step.m_action = m_pendingAction;
        m_pendingAction = false;
        m_wind.update( PhysicsStep );
        m_jumper.step( step, m_wind );
        m_accum -= PhysicsStep;
    }

    const PhaseE  phase = m_jumper.phase();
    const Vector3 feet = { m_jumper.position().x, m_jumper.position().y, m_jumper.lateral() };
    const Vector3 along =
        Vector3Normalize( Vector3{ m_jumper.velocity().x, m_jumper.velocity().y, 0.0f } + Vector3{ 1e-3f, 0, 0 } );
    if ( m_lastPhase == PhaseE::INRUN && phase == PhaseE::FLIGHT )
    {
        rumble( 0.1f, 0.35f, 0.2f );
        m_takeoffAt = m_jumpClock;
        if ( m_jumper.report().m_takeoff == TakeoffE::PERFECT ) commentary().react( ReactE::TAKEOFF, 0.8f );
    }
    if ( m_lastPhase == PhaseE::FLIGHT && phase != PhaseE::FLIGHT ) m_landAt = m_jumpClock;
    recordJump( dt );
    // Two seconds into a long flight the commentator cannot hold back.
    if ( phase == PhaseE::FLIGHT && m_takeoffAt >= 0.0f && m_jumpClock - m_takeoffAt >= 2.0f && m_jumpClock - dt - m_takeoffAt < 2.0f &&
         m_jumper.distanceNow() >= 0.62f * m_hill.spec().m_k )
        commentary().react( ReactE::AIR, 0.7f );
    if ( phase == PhaseE::INRUN ) rumbleHold( 0.0f, clampf( m_jumper.speed() / 30.0f, 0.0f, 1.0f ) * 0.15f );
    // In the air the pad hums as the body tips over: a warning in the hands.
    if ( phase == PhaseE::FLIGHT && m_jumper.tookOff() && playerJumps() )
        rumbleHold( 0.0f, 0.35f * smooth01( ( std::fabs( m_jumper.tilt() ) - 0.25f ) / 0.8f ) );
    if ( m_lastPhase == PhaseE::FLIGHT && ( phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN ) )
    {
        // Touch-down: a thud, snow, the crowd's verdict.
        const JumpReportS &r = m_jumper.report();
        m_audio.thump( clampf( r.m_impact / 5.0f, 0.2f, 1.0f ) );
        if ( playerJumps() )
            rumble( phase == PhaseE::FALLEN ? 1.0f : clampf( r.m_impact / 5.0f, 0.25f, 0.9f ), phase == PhaseE::FALLEN ? 0.9f : 0.4f,
                    phase == PhaseE::FALLEN ? 0.9f : 0.4f );
        spray( feet, phase == PhaseE::FALLEN ? 160 : 90, phase == PhaseE::FALLEN ? 7.0f : 5.0f, along );
        m_breathEffort = phase == PhaseE::FALLEN ? 0.9f : 1.0f;   // out of breath after the flight
        const float k = m_hill.spec().m_k;
        if ( phase != PhaseE::FALLEN && r.m_distance >= k - 5.0f )
            m_audio.cowbells( 2.0f + ( r.m_distance - k ) * 0.15f );
        if ( phase == PhaseE::FALLEN )
            commentary().react( ReactE::FALL );
        else if ( r.m_landing == LandingE::TELEMARK )
            commentary().react( ReactE::TELEMARK, 0.8f );
    }
    if ( phase == PhaseE::OUTRUN && m_jumper.distanceNow() > m_hill.transitionEnd() + 10.0f && m_jumper.speed() > 3.0f )
        if ( m_rng.uniform() < 0.6f ) spray( feet, 2, 2.5f, along );
    if ( phase == PhaseE::FALLEN && m_jumper.speed() > 2.0f && m_rng.uniform() < 0.5f ) spray( feet, 3, 3.0f, along );
    m_lastPhase = phase;
    // Tracks in the snow from the landing on: two grooves, or the smear of a fall; they stay for the session.
    if ( ( phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN ) && m_jumper.speed() > 0.3f && m_marks.size() < 12000 )
    {
        const Vector3 p = { m_jumper.position().x, m_jumper.position().y + 0.025f, m_jumper.lateral() };
        if ( m_marks.empty() || m_marks.back().m_run != m_round || Vector3Distance( m_marks.back().m_pos, p ) > 0.35f )
            m_marks.push_back( { p, phase == PhaseE::FALLEN ? 0.55f : 0.11f, m_round } );
    }
    // A drill judges its try and goes on by itself; nothing of it is scored, counted or kept.
    if ( m_drill != DrillE::NONE )
    {
        updateDrill( dt );
        return;
    }
    // The player's jump, kept for the ghost should it become the hill record.
    if ( playerJumps() )
        m_jumpTake.record( { m_jumper.time(), m_jumper.position().x, jumperMatrix(), poseStage( m_jumper.pose() ),
                             m_jumper.pose().m_vSpread } );

    const bool done = phase == PhaseE::STOPPED || ( phase == PhaseE::OUTRUN && m_jumper.phaseTime() > 4.0f );
    if ( done )
    {
        m_score = scoreJump( m_jumper.report(), m_hill.spec(), m_judges );
        const float dist = m_jumper.report().m_distance;
        const bool  stood = m_jumper.report().m_landing != LandingE::FALL;
        m_newRecord = false;
        // A gate gone down by choice is compensated once the jump reaches 95 % of the hill size.
        if ( playerJumps() && m_settings.m_gateChoice && m_gate > 0 && !m_daily )
        {
            const HillSpecS &spec = m_hill.spec();
            m_score.m_gates = m_gate;
            if ( stood && dist >= 0.95f * spec.m_hs )
                m_score.m_gatePoints = std::round( static_cast<float>( m_gate ) * m_metresPerGate * spec.m_meterValue * GateBonus * 10.0f ) / 10.0f;
            m_score.m_total += m_score.m_gatePoints;
        }
        // The day's challenge: three jumps count, the best of them stays.
        m_dailyCounted = false;
        if ( m_daily && playerJumps() )
        {
            const float tries = m_settings.stat( dailyKey( m_dailyDate, "tries" ) );
            m_dailyCounted = tries < static_cast<float>( DailyTries );
            if ( m_dailyCounted )
            {
                m_settings.count( dailyKey( m_dailyDate, "tries" ) );
                m_settings.m_stats[dailyKey( m_dailyDate, "hill" )] = static_cast<float>( m_dailyHill );
                if ( m_score.m_total > m_settings.stat( dailyKey( m_dailyDate, "points" ) ) )
                {
                    m_settings.m_stats[dailyKey( m_dailyDate, "points" )] = m_score.m_total;
                    m_settings.m_stats[dailyKey( m_dailyDate, "distance" )] = stood ? dist : -dist;
                    m_settings.m_stats[dailyKey( m_dailyDate, "place" )] = static_cast<float>( dailyPlace( m_score.m_total ) );
                }
            }
        }
        const JumpReportS &jumped = m_jumper.report();
        if ( guiding() && stood && jumped.m_takeoff != TakeoffE::MISSED && jumped.m_vOpenTime >= 0.0f )
        {
            // The guided jump has done its work: from now on the player jumps alone (the options bring it back).
            m_settings.m_stats["guide_done:0"] = 1.0f;
            m_guideEnded = true;
        }
        if ( playerJumps() )
        {
            // The statistics.
            const JumpReportS &st = m_jumper.report();
            m_settings.count( "jumps" );
            m_settings.count( stood ? "jumps_stood" : "jump_falls" );
            if ( stood ) m_settings.count( "jump_metres", dist );
            if ( st.m_landing == LandingE::TELEMARK ) m_settings.count( "telemarks" );
            if ( st.m_takeoff == TakeoffE::PERFECT ) m_settings.count( "perfect_takeoffs" );
            RecordS &rec = m_settings.record( "hill", m_hill.spec().m_name );
            if ( stood && dist > rec.m_distance )
            {
                rec.m_distance = dist;
                m_newRecord = true;
                m_jumpTake.finish( m_jumper.time() );
                if ( m_launch.m_screenshot.empty() ) m_jumpTake.save( "jump", m_hill.spec().m_name );   // not from a test run
                m_jumpGhost = m_jumpTake;
                m_audio.fanfare( false );
                m_settings.logRecord( "hill:" + m_hill.spec().m_name, dist );
                steamScore( "hill:" + m_hill.spec().m_name, static_cast<int>( dist * 100.0f ), false );
            }
            rec.m_points = std::max( rec.m_points, m_score.m_total );
        }
        if ( m_inCompetition && playerJumps() ) m_competition.playerJumped( m_jumper.report(), m_score, m_jumpHuman );
        // The announcer: the distance, the place in a competition, a hill record; the commentator's verdict.
        commentary().finish( dist, UnitE::METRES, m_inCompetition && playerJumps() ? m_competition.playerPlace( m_jumpHuman ) : 0,
                             m_inCompetition ? static_cast<int>( m_competition.field().size() ) : 0, m_newRecord ? BestE::HILL : BestE::NONE );
        if ( playerJumps() && stood )
        {
            const JumpReportS &r = m_jumper.report();
            unlockAchievement( m_settings, "FIRST_JUMP" );
            if ( dist >= m_hill.spec().m_k ) unlockAchievement( m_settings, "K_POINT" );
            if ( dist >= m_hill.spec().m_hs ) unlockAchievement( m_settings, "HILL_SIZE" );
            if ( dist >= 200.0f ) unlockAchievement( m_settings, "FLYING_200" );
            if ( r.m_takeoff == TakeoffE::PERFECT && r.m_landing == LandingE::TELEMARK ) unlockAchievement( m_settings, "PERFECT_JUMP" );
        }
        m_history.push_back( stood ? dist : -dist );
        m_state = StateE::RESULT;
        m_stateTime = 0.0f;
    }
}

void Game::recordJump( float dt )
{
    m_jumpClock += dt;
    if ( m_jumpRec.size() > 60 * 90 ) return;
    JumpFrameS f;
    f.m_t = m_jumpClock;
    f.m_m = jumperMatrix();
    f.m_pose = m_jumper.pose();
    f.m_height = m_jumper.heightAboveGround();
    m_jumpRec.push_back( f );
}

void Game::updateReplay( const InputS &in, float dt )
{
    m_replayT += dt * 0.35f;
    if ( m_replayT >= m_replayEnd || in.m_accept || in.m_back || in.m_camera || m_jumpRec.size() < 2 )
    {
        m_replay = false;
        m_stateTime = 0.6f;
        return;
    }
    // The moment, between two recorded frames.
    const auto it = std::lower_bound( m_jumpRec.begin(), m_jumpRec.end(), m_replayT,
                                      []( const JumpFrameS &f, float t ) { return f.m_t < t; } );
    const JumpFrameS &b = it == m_jumpRec.end() ? m_jumpRec.back() : *it;
    const JumpFrameS &a = it == m_jumpRec.begin() || it == m_jumpRec.end() ? b : *( it - 1 );
    const float       u = clampf( ( m_replayT - a.m_t ) / std::max( b.m_t - a.m_t, 1e-5f ), 0.0f, 1.0f );
    JumpFrameS        f = a;
    const float      *pa = &a.m_m.m0, *pb = &b.m_m.m0;
    float            *pf = &f.m_m.m0;
    for ( int i = 0; i < 16; ++i ) pf[i] = lerpf( pa[i], pb[i], u );
    const float *qa = reinterpret_cast<const float *>( &a.m_pose ), *qb = reinterpret_cast<const float *>( &b.m_pose );
    float       *qf = reinterpret_cast<float *>( &f.m_pose );
    for ( size_t i = 0; i < sizeof( PoseS ) / sizeof( float ); ++i ) qf[i] = lerpf( qa[i], qb[i], u );
    f.m_height = lerpf( a.m_height, b.m_height, u );
    m_replayFrame = f;

    // Three television cameras: beside the table for the take-off, the cable camera running along over the landing
    // hill with the jumper, then a long lens beside the K point for the landing.
    const Vector3 at = { f.m_m.m12, f.m_m.m13, f.m_m.m14 };
    Vector3       table = at;
    for ( const JumpFrameS &r : m_jumpRec )
        if ( r.m_t >= m_takeoffAt )
        {
            table = { r.m_m.m12, r.m_m.m13, r.m_m.m14 };
            break;
        }
    // Both in the cleared strip beside the boards (as the TV view in the air), always above the ground.
    const float   kd = m_hill.spec().m_k * 0.8f;
    const Vector2 k = m_hill.pointAtDistance( kd );
    const float   span = k.x - table.x;
    const int     shot = at.x < table.x + 0.22f * span ? 0 : at.x < table.x + 0.70f * span ? 1 : 2;
    Vector3       eye;
    Vector3       look = at + Vector3{ 1.5f, 0.6f, 0.0f };
    if ( shot == 0 )
    {
        eye.x = table.x - 14.0f;
        eye.z = m_hill.widthAt( 1.0f ) * 0.5f + 9.0f;
        eye.y = std::max( table.y + 3.0f, m_world.terrainY( eye.x, eye.z ) + 2.5f );
    }
    else if ( shot == 1 )
    {
        // On its wire high over the middle of the hill, a little behind and beside him, looking down the slope.
        eye.x = at.x - 8.0f;
        eye.z = at.z * 0.5f + 3.5f;
        eye.y = std::max( at.y + 4.5f, m_hill.groundY( eye.x ) + 9.0f );
        look = at + Vector3{ 3.0f, -0.8f, 0.0f };
    }
    else
    {
        eye.x = k.x;
        eye.z = m_hill.widthAt( kd ) * 0.5f + 6.0f;
        eye.y = std::max( k.y + 9.0f, m_world.terrainY( eye.x, eye.z ) + 7.0f );
    }
    const float   dist = Vector3Distance( eye, at );
    m_replayCam.position = eye;
    m_replayCam.target = look;
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy = clampf( 2.0f * std::atan( 4.0f / dist ) * RadToDeg, 4.0f, 50.0f );
    m_replayCam.projection = CAMERA_PERSPECTIVE;
}

void Game::updateResult( const InputS &in )
{
    if ( m_drill != DrillE::NONE )
    {
        updateDrillSummary( in );
        return;
    }
    if ( m_replay )
    {
        updateReplay( in, GetFrameTime() );
        return;
    }
    const bool demoReplay = m_launch.m_replay && !m_replayShown && m_stateTime > 1.0f;
    if ( ( in.m_camera || demoReplay ) && m_takeoffAt >= 0.0f && m_landAt > m_takeoffAt && !m_jumpRec.empty() )
    {
        m_replayShown = true;
        m_replay = true;
        m_replayT = std::max( 0.0f, m_takeoffAt - 2.0f );
        m_replayEnd = std::min( m_jumpRec.back().m_t, m_landAt + 2.5f );
        updateReplay( {}, 0.0f );
        return;
    }
    if ( m_jumpClock < m_landAt + 4.0f ) recordJump( GetFrameTime() );
    // The jumper glides to a stop meanwhile.
    JumpInputS none;
    m_accum += GetFrameTime();
    while ( m_accum >= PhysicsStep )
    {
        m_jumper.step( none, m_wind );
        m_accum -= PhysicsStep;
    }
    if ( m_stateTime < 0.6f ) return;
    const bool next = in.m_accept || ( !playerJumps() && m_stateTime > 6.0f );
    auto       toTitle = [this]()
    {
        m_state = StateE::TITLE;
        m_stateTime = 0.0f;
        m_pilot.reset();
        m_inCompetition = false;
    };
    if ( next && m_inCompetition )
    {
        // On to the next round, then the final standings, then the menu.
        if ( m_competition.finished() )
        {
            // What comes after the final standings: the Nordic combined's race, the games' medal table, the tour's
            // next hill, or the menu; where a competition ends with its podium, its victory ceremony first.
            const bool tourGoesOn = m_tour && m_tourStage + 1 < TourStages;
            auto       onward = [this, toTitle, tourGoesOn]()
            {
                if ( m_nordic )
                    startNordicRace();
                else if ( m_games )
                {
                    m_inCompetition = false;
                    m_careerField = static_cast<int>( m_competition.field().size() );
                    finishGamesEvent( m_competition.podium(), m_competition.playerPlace( 0 ),
                                      m_settings.m_players > 1 ? m_competition.playerPlace( 1 ) : 0 );
                }
                else if ( tourGoesOn )
                {
                    ++m_tourStage;
                    startTourStage();
                }
                else
                {
                    m_tour = false;
                    toTitle();
                }
            };
            if ( !m_nordic && !tourGoesOn && ceremonies() )
                startJumpCeremony( onward );
            else
                onward();
        }
        else if ( m_jumpHuman + 1 < humansPerRound() && playerJumps() )
        {
            ++m_jumpHuman;   // the other player's jump in this round
            toGate();
        }
        else
        {
            m_jumpHuman = 0;
            m_competition.nextRound();
            if ( m_competition.finished() )
            {
                m_stateTime = 0.0f;
                commentary().competitionOver( m_competition.podium() );
                m_settings.count( m_competition.teams() ? "team_competitions" : "jump_competitions" );
                if ( m_competition.teams() && m_competition.podium().m_human[0] >= 0 ) m_settings.count( "team_wins" );
                if ( m_competition.podium().m_human[0] >= 0 )
                {
                    unlockAchievement( m_settings, "JUMP_WIN" );
                    m_audio.fanfare( true );
                    m_settings.count( "jump_wins" );
                }
                for ( int k = 0; k < m_competition.podium().m_count; ++k )
                    if ( m_competition.podium().m_human[k] >= 0 )
                    {
                        m_settings.count( "jump_podiums" );
                        break;
                    }
                if ( m_tour ) addTour();
                if ( m_tour && m_tourStage + 1 >= TourStages ) m_settings.count( "tours" );
                if ( m_tour && m_tourStage + 1 >= TourStages && !m_tourRows.empty() && m_tourRows.front().m_human >= 0 )
                {
                    unlockAchievement( m_settings, "TOUR_WIN" );
                    m_settings.count( "tour_wins" );
                }
            }
            else
            {
                m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
                toGate();
            }
        }
    }
    else if ( next )
    {
        if ( m_settings.m_players > 1 && playerJumps() ) m_jumpHuman = 1 - m_jumpHuman;   // training: taking turns
        toGate();
    }
    else if ( in.m_back )
    {
        m_tour = false;
        if ( m_games ) endGames();
        toTitle();
    }
}

void Game::startTourStage()
{
    loadHill( TourHills[m_tourStage] );
    m_settings.m_hill = TourHills[m_tourStage];
    m_inCompetition = true;
    m_tourAdded = false;
    m_competition.start( m_settings.m_difficulty, m_settings.m_female, m_tourSeed, m_settings.m_players );
    m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
    m_jumpHuman = 0;
    m_history.clear();
    toGate();
}

void Game::addTour()
{
    if ( m_tourAdded ) return;
    m_tourAdded = true;
    const std::vector<CompetitorS> &field = m_competition.field();
    for ( size_t i = 0; i < field.size(); ++i )
    {
        auto it = std::find_if( m_tourRows.begin(), m_tourRows.end(), [&]( const TourRowS &r ) { return r.m_name == field[i].m_name; } );
        if ( it == m_tourRows.end() )
        {
            m_tourRows.push_back( { field[i].m_name, field[i].m_nation, field[i].m_human, 0.0f } );
            it = m_tourRows.end() - 1;
        }
        it->m_points += m_competition.total( static_cast<int>( i ) );
    }
    std::stable_sort( m_tourRows.begin(), m_tourRows.end(), []( const TourRowS &a, const TourRowS &b ) { return a.m_points > b.m_points; } );
}

void Game::startGames()
{
    m_games = true;
    m_season = false;
    m_gamesGrand = m_settings.place( D_GAMES ) == 1;
    m_gamesStage = 0;
    m_gamesSeed = m_round * 31u + 7u + static_cast<unsigned>( m_time * 10.0f );
    m_medals.clear();
    m_podiums.clear();
    m_savedDiscipline = m_settings.m_discipline;
    m_savedPlace[0] = m_settings.m_course;
    m_savedPlace[1] = m_settings.m_track;
    m_savedPlace[2] = m_settings.m_venue;
    m_savedPlace[3] = m_settings.m_biathlon;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
}

bool Game::designUnlocked( int i ) const
{
    const DesignS &d = design( i );
    if ( d.m_winner ) return m_settings.stat( "season_wins" ) > 0.0f;
    return m_settings.stat( "wc_points" ) >= static_cast<float>( d.m_points );
}

void Game::startSeason()
{
    // The games' machinery with the season's running order; ten computer athletes who race everything are the
    // rivals in the overall standings.
    startGames();
    m_season = true;
    m_gamesGrand = false;
    m_seasonRows.clear();
    m_seasonPlaces.clear();
    m_unlockedNow.clear();
    const std::vector<AthleteS> rivals = pickAthletes( m_settings.m_female, 10, m_gamesSeed * 3u + 1u );
    Rng                         rng( m_gamesSeed );
    const float                 lo = m_settings.m_difficulty <= 0 ? 0.30f : m_settings.m_difficulty == 1 ? 0.45f : 0.60f;
    for ( size_t i = 0; i < rivals.size(); ++i )
    {
        SeasonRowS r;
        r.m_name = rivals[i].m_name;
        r.m_nation = rivals[i].m_nation;
        r.m_strength = lerpf( lo, 0.95f, static_cast<float>( i ) / 9.0f ) + rng.range( -0.04f, 0.04f );
        m_seasonRows.push_back( r );
    }
    for ( int h = 0; h < std::clamp( m_settings.m_players, 1, 2 ); ++h )
    {
        SeasonRowS r;
        r.m_name = Race::humanName( h, m_settings.m_players );
        r.m_human = h;
        m_seasonRows.push_back( r );
    }
}

void Game::startGamesEvent()
{
    const GamesEventS &ev = program()[m_gamesStage];
    if ( ev.m_discipline == D_JUMP )
    {
        // The large hill: a competition of two rounds.
        loadHill( ev.m_place );
        m_settings.m_hill = ev.m_place;
        m_inCompetition = true;
        m_tour = false;
        m_competition.start( m_settings.m_difficulty, m_settings.m_female, m_gamesSeed, m_settings.m_players );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        m_jumpHuman = 0;
        m_history.clear();
        toGate();
        return;
    }
    m_settings.m_discipline = ev.m_discipline;
    placeChoice() = ev.m_place;
    startSport( true );
}

void Game::finishGamesEvent( const PodiumS &podium, int place0, int place1 )
{
    m_podiums.push_back( podium );
    if ( m_career )
    {
        careerFinished( place0 );
        return;
    }
    if ( m_season )
    {
        // World Cup points by place; the rivals' places from their strength, around the players' own.
        static const int Points[] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16 };
        auto             pointsOf = []( int place ) { return place >= 1 && place <= 15 ? Points[place - 1] : 0; };
        const int        mine[2] = { place0, place1 };
        Rng              rng( m_gamesSeed * 131u + static_cast<unsigned>( m_gamesStage ) * 977u );
        std::vector<std::pair<float, size_t>> form;
        for ( size_t i = 0; i < m_seasonRows.size(); ++i )
            if ( m_seasonRows[i].m_human < 0 ) form.push_back( { m_seasonRows[i].m_strength + rng.normal() * 0.12f, i } );
        std::sort( form.begin(), form.end(), []( const auto &a, const auto &b ) { return a.first > b.first; } );
        int place = 1;
        for ( const auto &[f, i] : form )
        {
            while ( place == mine[0] || place == mine[1] ) ++place;
            m_seasonRows[i].m_points += pointsOf( place++ );
        }
        for ( SeasonRowS &r : m_seasonRows )
            if ( r.m_human >= 0 && r.m_human < 2 )
            {
                r.m_points += pointsOf( mine[r.m_human] );
                if ( r.m_human == 0 ) m_settings.count( "wc_points", static_cast<float>( pointsOf( mine[0] ) ) );
            }
        m_seasonPlaces.push_back( place0 );
        std::stable_sort( m_seasonRows.begin(), m_seasonRows.end(), []( const SeasonRowS &a, const SeasonRowS &b ) { return a.m_points > b.m_points; } );
        ++m_gamesStage;
        if ( m_gamesStage >= programSize() )
        {
            // The season over: its winner; the looks the points have unlocked.
            m_settings.count( "seasons" );
            if ( !m_seasonRows.empty() && m_seasonRows.front().m_human == 0 )
            {
                m_settings.count( "season_wins" );
                m_audio.fanfare( true );
            }
        }
        for ( int d = 1; d < DesignCount; ++d )
            if ( designUnlocked( d ) && !m_settings.stat( "design_seen:" + std::to_string( d ) ) )
            {
                // The free ones are no news.
                m_settings.m_stats["design_seen:" + std::to_string( d )] = 1.0f;
                if ( design( d ).m_points > 0 || design( d ).m_winner ) m_unlockedNow.push_back( d );
            }
        m_settings.m_discipline = D_SEASON;
        m_state = StateE::GAMES;
        m_stateTime = 0.0f;
        return;
    }
    for ( int k = 0; k < podium.m_count; ++k )
    {
        const bool        human = podium.m_human[k] >= 0;
        const std::string key = human ? podium.m_name[k] : podium.m_nation[k];
        auto it = std::find_if( m_medals.begin(), m_medals.end(), [&]( const MedalRowS &r ) { return r.m_name == key && r.m_human == human; } );
        if ( it == m_medals.end() )
        {
            m_medals.push_back( { key, human, { 0, 0, 0 } } );
            it = m_medals.end() - 1;
        }
        ++it->m_medals[k];
    }
    std::stable_sort( m_medals.begin(), m_medals.end(),
                      []( const MedalRowS &a, const MedalRowS &b )
                      {
                          for ( int k = 0; k < 3; ++k )
                              if ( a.m_medals[k] != b.m_medals[k] ) return a.m_medals[k] > b.m_medals[k];
                          return false;
                      } );
    ++m_gamesStage;
    if ( m_gamesStage >= programSize() )
    {
        // The games over: three golds, the top of the table.
        int golds = 0;
        for ( const MedalRowS &r : m_medals )
            if ( r.m_human ) golds += r.m_medals[0];
        m_settings.count( "games" );
        for ( const MedalRowS &r : m_medals )
            if ( r.m_human )
                for ( int k = 0; k < 3; ++k ) m_settings.count( "medals:" + std::to_string( k ), static_cast<float>( r.m_medals[k] ) );
        if ( golds >= 3 ) unlockAchievement( m_settings, "GAMES_GOLD3" );
        if ( !m_medals.empty() && m_medals.front().m_human ) unlockAchievement( m_settings, "GAMES_HERO" );
    }
    m_settings.m_discipline = D_GAMES;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
}

void Game::endGames()
{
    if ( m_career || m_careerKept ) careerRestore();
    m_games = false;
    m_season = false;
    m_settings.m_discipline = m_savedDiscipline;
    m_settings.m_course = m_savedPlace[0];
    m_settings.m_track = m_savedPlace[1];
    m_settings.m_venue = m_savedPlace[2];
    m_settings.m_biathlon = m_savedPlace[3];
    m_inCompetition = false;
}

void Game::updateGames( const InputS &in )
{
    if ( m_careerScreen > 0 )
    {
        updateCareer( in );
        return;
    }
    if ( m_stateTime < 0.5f ) return;
    // The announcer: the opening, the players' medals, what comes next (each once).
    commentary().games( m_gamesStage, programSize(), m_season, m_gamesStage < programSize() ? program()[m_gamesStage].m_discipline : -1,
                        m_podiums.empty() ? nullptr : &m_podiums.back() );
    const bool demoNext = m_launch.m_demo && m_stateTime > 5.0f;
    if ( in.m_accept || demoNext )
    {
        m_unlockedNow.clear();
        if ( m_gamesStage < programSize() )
            startGamesEvent();
        else
        {
            endGames();
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
        }
    }
    else if ( in.m_back )
    {
        endGames();
        m_state = StateE::TITLE;
        m_stateTime = 0.0f;
    }
}

void Game::updatePause( const InputS &in )
{
    if ( in.m_up ) m_pauseItem = ( m_pauseItem + 2 ) % 3;
    if ( in.m_down ) m_pauseItem = ( m_pauseItem + 1 ) % 3;
    if ( in.m_pause || in.m_back ) m_paused = false;
    if ( in.m_accept )
    {
        m_paused = false;
        if ( m_pauseItem == 1 ) startPhoto( jumpView(), jumperCentre() );
        if ( m_pauseItem == 2 )
        {
            m_state = StateE::TITLE;
            m_stateTime = 0.0f;
            m_pilot.reset();
            m_inCompetition = false;
        }
    }
}

namespace
{

/** @return the first gamepad (-1: none) */
int firstPad()
{
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) ) return i;
    return -1;
}

}   // namespace

/** @return the photo mode's button went down (F9, the pad's View button unless an action is bound to it) */
bool photoPressed( const SettingsS &s )
{
    if ( IsKeyPressed( KEY_F9 ) ) return true;
    const int pad = firstPad();
    return pad >= 0 && photoPadFree( s ) && IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_MIDDLE_LEFT );
}

bool Game::photoWanted()
{
    // --photo-at: once, at its moment (to look at the photo mode without a hand on the keys).
    if ( m_launch.m_photoAt >= 0.0f && m_time >= m_launch.m_photoAt && !m_photoTried )
    {
        m_photoTried = true;
        return true;
    }
    return photoPressed( m_settings );
}

unsigned Game::weatherSeed() const
{
    if ( m_daily ) return dailySeedOf( m_dailyDate ) | 1u;
    if ( m_dailySport ) return dailySportSeed( m_dsDate, m_dsDiscipline );
    if ( m_games ) return m_gamesSeed * 31u + static_cast<unsigned>( m_gamesStage ) * 7919u + 1u;
    if ( m_tour ) return m_tourSeed * 31u + static_cast<unsigned>( m_tourStage ) * 7919u + 1u;
    return 0u;
}

Vector3 Game::jumperCentre() const
{
    const Matrix m = m_launch.m_pose >= 0 ? m_poseAt : shownJumper();
    return Vector3{ m.m12, m.m13, m.m14 } + Vector3{ m.m4, m.m5, m.m6 } * 0.9f;
}

const Camera3D &Game::jumpView() const
{
    if ( m_flyover ) return m_flyover->camera();
    return m_photo ? m_photoCam : m_launch.m_pose >= 0 ? m_poseCam : m_replay ? m_replayCam : m_camera.camera();
}

void Game::startPhoto( const Camera3D &from, Vector3 target )
{
    m_photo = true;
    m_photoCam = from;
    m_photoTarget = target;
    const Vector3 d = from.position - target;
    const float   len = std::max( Vector3Length( d ), 1e-3f );
    m_photoDist = clampf( len, 1.5f, 120.0f );
    m_photoYaw = std::atan2( d.z, d.x );
    m_photoPitch = std::asin( clampf( d.y / len, -1.0f, 1.0f ) );
    m_photoSave = m_launch.m_photoAt >= 0.0f;
    m_photoNoteTime = 0.0f;
    updatePhoto( {}, 0.0f );
}

bool Game::updatePhoto( const InputS &in, float dt )
{
    if ( in.m_back || in.m_pause || ( dt > 0.0f && photoPressed( m_settings ) ) )
    {
        m_photo = false;
        return false;
    }
    // Turn with the stick (or the keys), move off with the right stick (Page up/down, the wheel), zoom with the
    // triggers (+/-).
    float     zoom = 0.0f, reach = 0.0f;
    const int pad = firstPad();
    if ( pad >= 0 )
    {
        zoom = 0.5f * ( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER ) - GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER ) );
        const float ry = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_Y );
        if ( std::fabs( ry ) > 0.2f ) reach = ry;
    }
    if ( IsKeyDown( KEY_KP_ADD ) || IsKeyDown( KEY_EQUAL ) || IsKeyDown( KEY_RIGHT_BRACKET ) ) zoom += 1.0f;
    if ( IsKeyDown( KEY_KP_SUBTRACT ) || IsKeyDown( KEY_MINUS ) || IsKeyDown( KEY_SLASH ) ) zoom -= 1.0f;
    if ( IsKeyDown( KEY_PAGE_UP ) ) reach -= 1.0f;
    if ( IsKeyDown( KEY_PAGE_DOWN ) ) reach += 1.0f;
    const float turn = m_launch.m_photoAt >= 0.0f ? 0.35f : in.m_jump.m_balance;   // --photo-at turns by itself
    m_photoYaw -= turn * 1.6f * dt;
    m_photoPitch = clampf( m_photoPitch - in.m_jump.m_posture * 1.1f * dt, -0.3f, 1.45f );
    m_photoDist = clampf( m_photoDist * std::exp( reach * 1.2f * dt - GetMouseWheelMove() * 0.12f ), 1.2f, 150.0f );
    m_photoCam.fovy = clampf( m_photoCam.fovy * std::exp( -zoom * 1.0f * dt ), 5.0f, 80.0f );
    if ( in.m_camera ) m_photoDof = ( m_photoDof + 1 ) % 3;
    if ( in.m_actionButton ) m_photoSave = true;   // not the right trigger: it zooms
    const Vector3 dir = { std::cos( m_photoPitch ) * std::cos( m_photoYaw ), std::sin( m_photoPitch ),
                          std::cos( m_photoPitch ) * std::sin( m_photoYaw ) };
    Vector3 eye = m_photoTarget + dir * m_photoDist;
    // On the hill never under its snow.
    if ( m_state != StateE::SPORT && eye.x > 0.0f && eye.x < m_hill.pointAtDistance( m_hill.profileLength() ).x )
        eye.y = std::max( eye.y, m_hill.groundY( eye.x ) + 0.4f );
    m_photoCam.position = eye;
    m_photoCam.target = m_photoTarget;
    m_photoCam.up = { 0.0f, 1.0f, 0.0f };
    m_photoNoteTime = std::max( 0.0f, m_photoNoteTime - dt );
    return true;
}

float Game::photoAperture() const
{
    static constexpr float Apertures[3] = { 0.0f, 0.45f, 1.2f };
    return Apertures[std::clamp( m_photoDof, 0, 2 )];
}

void Game::finishPhoto()
{
    if ( m_photoSave )
    {
        // The picture as it is, before the help goes over it: into the photos folder, named by the moment.
        m_photoSave = false;
        rlDrawRenderBatchActive();
        const int         rw = GetRenderWidth(), rh = GetRenderHeight();   // not LoadImageFromScreen(): DPI
        Image             shot = { rlReadScreenPixels( rw, rh ), rw, rh, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        const std::time_t now = std::time( nullptr );
        std::tm           tm{};
#ifdef _WIN32
        localtime_s( &tm, &now );
#else
        localtime_r( &now, &tm );
#endif
        char name[64];
        std::strftime( name, sizeof( name ), "ColdGold_%Y-%m-%d_%H-%M-%S.png", &tm );
        const std::string           base = dataDir();
        const std::filesystem::path dir = std::filesystem::path( std::u8string( base.begin(), base.end() ) ) / "photos";
        std::error_code             ec;
        std::filesystem::create_directories( dir, ec );
        const std::u8string file = ( dir / name ).u8string();
        const bool          ok = ExportImage( shot, std::string( file.begin(), file.end() ).c_str() );
        UnloadImage( shot );
        m_photoNote = ok ? std::string( L( "Foto gespeichert: ", "Photo saved: " ) ) + "photos/" + name
                         : std::string( L( "Foto konnte nicht gespeichert werden", "Could not save the photo" ) );
        m_photoNoteTime = 3.5f;
    }
    drawPhoto();
}

void Game::updateSound( float dt )
{
    const PhaseE phase = m_jumper.phase();
    float        wind = 0.03f + 0.02f * std::fabs( m_wind.shown() );
    float        bright = 0.2f;
    float        skis = 0.0f, ice = 0.0f;
    float        murmur = 0.35f;
    float        target = 0.0f;
    const float  speed = m_jumper.speed();
    if ( m_state == StateE::JUMP || m_state == StateE::RESULT )
    {
        switch ( phase )
        {
        case PhaseE::INRUN:
            skis = clampf( speed / 25.0f, 0.0f, 1.0f ) * 0.55f;
            ice = 1.0f;
            wind = 0.05f + 0.25f * clampf( speed / 26.0f, 0.0f, 1.0f );
            bright = 0.35f;
            break;
        case PhaseE::FLIGHT:
        {
            const float k = m_hill.spec().m_k;
            // The air roars louder and harsher when the body tips over and stops lying clean in it.
            const float tipped = m_jumper.tookOff() ? clampf( std::fabs( m_jumper.tilt() ) / 1.0f, 0.0f, 1.0f ) : 0.0f;
            wind = 0.25f + 0.45f * clampf( ( speed - 20.0f ) / 12.0f, 0.0f, 1.0f ) + 0.15f * tipped;
            bright = 0.5f + 0.4f * clampf( ( speed - 24.0f ) / 8.0f, 0.0f, 1.0f ) + 0.2f * tipped;
            // The crowd rises as he flies towards the K point and beyond.
            target = smooth01( ( m_jumper.distanceNow() - 0.6f * k ) / ( 0.45f * k ) ) * 0.8f;
            break;
        }
        case PhaseE::OUTRUN:
            skis = clampf( speed / 25.0f, 0.0f, 1.0f ) * 0.5f;
            wind = 0.05f + 0.15f * clampf( speed / 26.0f, 0.0f, 1.0f );
            target = m_jumper.report().m_distance >= m_hill.spec().m_k - 5.0f ? 1.0f : 0.35f;
            break;
        case PhaseE::FALLEN:
            skis = clampf( speed / 20.0f, 0.0f, 1.0f ) * 0.4f;
            target = 0.1f;
            break;
        case PhaseE::STOPPED:
            target = m_jumper.report().m_landing != LandingE::FALL &&
                             m_jumper.report().m_distance >= m_hill.spec().m_k - 5.0f
                         ? 0.6f
                         : 0.1f;
            break;
        default: break;
        }
    }
    if ( m_state == StateE::TITLE ) murmur = 0.2f;
    m_crowdExcite = approach( m_crowdExcite, target, target > m_crowdExcite ? 3.0f : 0.4f, dt );
    if ( m_launch.m_cheer ) m_crowdExcite = 1.0f;
    m_audio.setWind( wind, bright );
    m_audio.setSkis( skis, ice );
    m_audio.setCrowd( murmur, m_crowdExcite );
}

void Game::spray( Vector3 at, int count, float speed, Vector3 along )
{
    for ( int i = 0; i < count; ++i )
    {
        ParticleS p;
        p.m_pos = at + Vector3{ m_rng.range( -0.4f, 0.4f ), m_rng.range( 0.0f, 0.2f ), m_rng.range( -0.5f, 0.5f ) };
        p.m_vel =
            along * ( speed * m_rng.range( 0.3f, 1.2f ) ) +
            Vector3{ m_rng.range( -1.5f, 1.5f ), m_rng.range( 0.5f, 2.5f ) * speed * 0.4f, m_rng.range( -2.0f, 2.0f ) };
        p.m_life = m_rng.range( 0.6f, 1.4f );
        p.m_size = m_rng.range( 0.05f, 0.14f );
        m_particles.push_back( p );
    }
    if ( m_particles.size() > 1500 ) m_particles.erase( m_particles.begin(), m_particles.begin() + 300 );
}

void Game::updateParticles( float dt )
{
    // Light snowfall in a box around the camera: what leaves it comes back on the far side.
    const Vector3 cam = m_flyover ? m_flyover->camera().position : m_camera.camera().position;
    const float   box = flakeBox();
    if ( m_flakes.empty() )
        for ( int i = 0; i < static_cast<int>( 700 * m_light.m_snow ); ++i )
            m_flakes.push_back(
                cam + Vector3{ m_rng.range( -box, box ), m_rng.range( -box, box ), m_rng.range( -box, box ) } );
    const Vector3 drift = Vector3{ -0.3f * m_wind.shown(), -0.9f, 0.3f * m_wind.side() } + stormDrift();
    for ( Vector3 &f : m_flakes )
    {
        f = f + drift * dt;
        for ( int a = 0; a < 3; ++a )
        {
            float      &v = a == 0 ? f.x : a == 1 ? f.y : f.z;
            const float c = a == 0 ? cam.x : a == 1 ? cam.y : cam.z;
            if ( v < c - box ) v += 2.0f * box;
            if ( v > c + box ) v -= 2.0f * box;
        }
    }
    for ( ParticleS &p : m_particles )
    {
        p.m_vel.y -= 6.0f * dt;
        p.m_vel = p.m_vel * std::exp( -1.2f * dt );
        p.m_pos = p.m_pos + p.m_vel * dt;
        p.m_life -= dt;
    }
    std::erase_if( m_particles, []( const ParticleS &p ) { return p.m_life <= 0.0f; } );
}

void Game::updateBody( float dt )
{
    // The breath shows in the cold: calm on the bar, deeper once the light turns green; nothing in the inrun and in
    // the air (the speed takes it away); out of breath after the landing, slowing down while he stands in the outrun.
    const PhaseE phase = m_jumper.phase();
    const bool   after = phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN || phase == PhaseE::STOPPED;
    float        effort = -1.0f;
    if ( m_replay || m_launch.m_pose >= 0 || !( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) )
        m_breath.clear();
    else if ( m_state == StateE::GATE )
        effort = m_green ? 0.45f : 0.3f;
    else if ( after && m_jumper.speed() < 9.0f )
    {
        m_breathEffort = approach( m_breathEffort, 0.3f, 0.06f, dt );
        effort = m_breathEffort;
    }
    Vector3 mouth, look;
    m_figure.mouth( jumperMatrix(), mouth, look );
    m_breath.update( mouth, look, { m_jumper.velocity().x, m_jumper.velocity().y, 0.0f }, effort, dt );
    // A fall presses snow into the suit wherever the body slides and lies on the hill; it stays until the next jump.
    const bool fallen = phase == PhaseE::FALLEN || ( phase == PhaseE::STOPPED && m_jumper.report().m_landing == LandingE::FALL );
    if ( fallen && !m_replay && m_launch.m_pose < 0 && ( m_state == StateE::JUMP || m_state == StateE::RESULT ) )
        m_suitSnow.touch( m_figure.body( m_figure.bodyIndex() ), m_figure.posed(), jumperMatrix(),
                          [this]( float x, float ) { return m_hill.groundY( x ); }, dt );
}

Matrix Game::jumperMatrix() const
{
    const PoseS  &pose = m_jumper.pose();
    const float   pitch = pose.m_skiPitch;
    const Vector3 f = { std::cos( pitch ), std::sin( pitch ), 0.0f };
    Vector3       u = { -std::sin( pitch ), std::cos( pitch ), 0.0f };
    Vector3       l = Vector3CrossProduct( u, f );
    const float   roll = -0.18f * pose.m_balance - TiltAngle * pose.m_tilt + pose.m_spin * pose.m_fall;
    const Vector3 u2 = u * std::cos( roll ) + l * std::sin( roll );
    const Vector3 l2 = l * std::cos( roll ) - u * std::sin( roll );
    u = u2;
    l = l2;
    const Vector3 p = Vector3{ m_jumper.position().x, m_jumper.position().y, m_jumper.lateral() } + u * 0.035f;
    Matrix        m = MatrixIdentity();
    m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

void Game::updatePoseView( float dt )
{
    // One posture held on the flat outrun, the camera close, from the angle asked for.
    PoseS p;
    float cheer = 0.0f;
    switch ( m_launch.m_pose )
    {
    case 0: p.m_sit = 1.0f; break;
    case 1: p.m_tuck = 1.0f; break;
    case 2: p.m_extend = 1.0f; break;
    case 3:
        p.m_flight = 1.0f;
        p.m_vSpread = 1.0f;
        break;
    case 4: p.m_telemark = 1.0f; break;
    case 6:
        p.m_stand = 1.0f;
        cheer = 1.0f;
        break;
    case 7: p.m_fall = 1.0f; break;
    case 8:
        p.m_tuck = 1.0f;
        p.m_deep = 1.0f;   // held for a take-off by releasing
        break;
    default: p.m_stand = 1.0f; break;
    }
    m_figure.update( p, cheer, m_outfit, dt );
    const Vector2 q = m_hill.pointAtDistance( m_hill.transitionEnd() + 30.0f );
    m_poseAt = MatrixIdentity();
    m_poseAt.m0 = 0, m_poseAt.m2 = -1;   // the model's left along -z
    m_poseAt.m8 = 1, m_poseAt.m10 = 0;   // its front along +x
    m_poseAt.m12 = q.x, m_poseAt.m13 = q.y + 0.035f, m_poseAt.m14 = 0.0f;
    const float   a = m_launch.m_poseAngle * DegToRad;
    const Vector3 target = { q.x, q.y + 0.75f, 0.0f };
    m_poseCam.target = target;
    m_poseCam.position = target + Vector3{ -std::cos( a ) * 2.8f, 0.35f, std::sin( a ) * 2.8f };
    m_poseCam.up = { 0, 1, 0 };
    m_poseCam.fovy = 45.0f;
    m_poseCam.projection = CAMERA_PERSPECTIVE;
}

int todayDate()
{
    const std::time_t now = std::time( nullptr );
    std::tm           tm{};
#ifdef _WIN32
    localtime_s( &tm, &now );
#else
    localtime_r( &now, &tm );
#endif
    return ( tm.tm_year + 1900 ) * 10000 + ( tm.tm_mon + 1 ) * 100 + tm.tm_mday;
}

unsigned dailySeedOf( int date )
{
    uint32_t h = static_cast<uint32_t>( date ) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h | 1u;
}

int dailyHillOf( int date )
{
    return static_cast<int>( ( dailySeedOf( date ) >> 3 ) % static_cast<uint32_t>( hillSpecs().size() ) );
}

bool hasDrill( int discipline )
{
    switch ( discipline )
    {
    case D_BOB:
    case D_BIATHLON:
    case D_SLALOM:
    case D_SKICROSS:
    case D_SPEEDSKATE:
    case D_AERIALS:
    case D_MOGULS:
    case D_EISSTOCK: return true;
    default: return false;
    }
}

bool hasDaily( int discipline )
{
    // Every discipline with a race of its own; the winter games and the season are programmes of them.
    return discipline != D_JUMP && discipline != D_GAMES && discipline != D_NORDIC && discipline != D_SEASON && discipline != D_CAREER;
}

unsigned dailySportSeed( int date, int discipline )
{
    return dailySeedOf( date * 31 + discipline * 977 + 17 ) | 1u;
}

int dailySportPlace( int date, int discipline, int places )
{
    return static_cast<int>( ( dailySportSeed( date, discipline ) >> 5 ) % static_cast<uint32_t>( std::max( places, 1 ) ) );
}

bool dailySportFemale( int date, int discipline )
{
    return ( dailySportSeed( date, discipline ) >> 11 ) % 2u == 1u;
}

std::string dailySportKey( int date, int discipline, const char *what )
{
    return "daily:" + std::to_string( date ) + ":d" + std::to_string( discipline ) + ":" + what;
}

void Game::startJumpFlyover()
{
    // From high over the valley beyond the outrun up along the landing hill, over the table and the inrun to the
    // start, round it and down behind the jumper on the bar, into the camera there: six seconds.
    const Hill        &h = m_hill;
    const Vector2      end = h.pointAtDistance( h.profileLength() );
    const Vector2      k = h.pointAtDistance( h.spec().m_k );
    const InrunPointS  edge = h.inrunAt( h.inrunLength() );
    const InrunPointS  mid = h.inrunAt( h.inrunLength() * 0.45f );
    const InrunPointS  gate = h.inrunAt( 0.0f );
    // Over the cleared strip of the hill (the forest beside it is tall), well above its snow, and always as high as
    // what it looks at next: it looks along and down the venue, never up the valley into the sky.
    std::vector<Vector3> eyes = { { end.x + 95.0f, end.y + 42.0f, 45.0f },
                                  { k.x + 30.0f, std::max( k.y + 32.0f, edge.m_pos.y + 8.0f ), 18.0f },
                                  { edge.m_pos.x + 14.0f, std::max( edge.m_pos.y + 26.0f, gate.m_pos.y + 2.0f ), 16.0f },
                                  { mid.m_pos.x, std::max( mid.m_pos.y + 21.0f, gate.m_pos.y + 12.0f ), 12.0f },
                                  { gate.m_pos.x - 20.0f, gate.m_pos.y + 14.0f, 8.0f } };
    std::vector<Vector3> targets = { { k.x, k.y + 4.0f, 0.0f },
                                     { edge.m_pos.x, edge.m_pos.y, 0.0f },
                                     { gate.m_pos.x, gate.m_pos.y + 2.0f, 0.0f },
                                     { gate.m_pos.x, gate.m_pos.y + 1.0f, 0.0f },
                                     { gate.m_pos.x + 8.0f, gate.m_pos.y - 3.0f, 0.0f } };
    m_flyover = std::make_unique<Flyover>( std::move( eyes ), std::move( targets ), 50.0f, 6.0f );
}

void Game::updateFlyover( const InputS &in, float dt )
{
    // The jumper waits on the bar; once the flight lands behind him the start's light begins.
    if ( !m_flyover->update( in, dt, m_camera.camera() ) )
    {
        m_flyover.reset();
        m_stateTime = 0.0f;
    }
}

std::string Game::sportEvent() const
{
    // The races of runs name their first; the series say which they are.
    const int   d = m_sportDiscipline;
    std::string e = d == D_DOWNHILL || d == D_GIANT || d == D_BOB || d == D_SKELETON || d == D_LUGE ? runName( 0 )
                    : d == D_NORDIC   ? std::string( L( "Verfolgung", "Pursuit" ) )
                    : d == D_CURLING  ? std::to_string( m_settings.m_curlEnds ) + L( " Ends", " ends" )
                                      : std::string( disciplineName( d ) );
    if ( m_games ) e = std::string( m_career ? L( "Karriere", "Career" ) : m_season ? L( "Weltcup", "World Cup" ) : L( "Winterspiele", "Winter Games" ) ) + " \xC2\xB7 " + e;
    return e;
}

void Game::startCeremony( const PodiumS &podium, const int places[2], const int bibs[3], const std::string &title, int weather,
                          std::function<void()> after )
{
    CeremonyS c;
    c.m_podium = podium;
    c.m_title = title;
    c.m_weather = weather;
    c.m_female = m_settings.m_female;
    for ( int h = 0; h < 2; ++h )
    {
        c.m_players[h] = playerOutfit( h );
        c.m_places[h] = places[h];
    }
    for ( int k = 0; k < 3; ++k ) c.m_bibs[k] = bibs[k];
    m_ceremony = std::make_unique<Ceremony>( c, m_figure );
    commentary().ceremony( podium );   // the announcer: the ceremony, bronze, silver, gold
    m_afterCeremony = std::move( after );
    m_photo = false;
    m_paused = false;
}

void Game::startJumpCeremony( std::function<void()> after )
{
    PodiumS     podium = m_competition.podium();
    const bool  teams = m_competition.teams();
    int         places[2] = { m_competition.playerPlace( 0 ), m_settings.m_players > 1 && !teams ? m_competition.playerPlace( 1 ) : 0 };
    std::string title = std::string( teams ? L( "Teamspringen", "Team event" ) : disciplineName( D_JUMP ) ) + " \xC2\xB7 " + m_hill.spec().m_name;
    // The tour celebrates its overall standings after its last hill.
    if ( m_tour && !m_tourRows.empty() )
    {
        podium = PodiumS{};
        places[0] = places[1] = 0;
        for ( size_t k = 0; k < m_tourRows.size(); ++k )
        {
            const TourRowS &r = m_tourRows[k];
            if ( podium.m_count < 3 )
            {
                podium.m_name[podium.m_count] = r.m_name;
                podium.m_nation[podium.m_count] = r.m_nation;
                podium.m_human[podium.m_count] = r.m_human;
                ++podium.m_count;
            }
            if ( r.m_human >= 0 && r.m_human < 2 ) places[r.m_human] = static_cast<int>( k ) + 1;
        }
        title = std::string( L( "Tournee \xC2\xB7 Gesamtwertung", "Tour \xC2\xB7 overall standings" ) );
    }
    // Their start numbers from the field (a team has none of its own).
    int bibs[3] = { 0, 0, 0 };
    const std::vector<CompetitorS> &field = m_competition.field();
    for ( int k = 0; k < podium.m_count && !teams; ++k )
        for ( size_t i = 0; i < field.size(); ++i )
            if ( field[i].m_name == podium.m_name[k] ) bibs[k] = static_cast<int>( i ) + 1;
    startCeremony( podium, places, bibs, title, m_weatherKind, std::move( after ) );
}

void Game::startSportCeremony( const PodiumS &podium, const int places[2], std::function<void()> after )
{
    // The downhill and the giant slalom know their racers' start numbers.
    int bibs[3] = { 0, 0, 0 };
    if ( const Downhill *d = dynamic_cast<const Downhill *>( m_sport.get() ) )
        for ( int k = 0; k < podium.m_count; ++k ) bibs[k] = d->bibOf( podium.m_name[k] );
    startCeremony( podium, places, bibs, sportTitle(), sportWeather(), std::move( after ) );
}

void Game::runCeremony( const InputS &in, float dt )
{
    m_audio.setMusic( false );
    const bool on = m_ceremony->update( in, m_figure, m_audio, dt );
    m_renderer.setStill( false );
    BeginDrawing();
    m_ceremony->draw( m_renderer, m_ui, m_figure, m_settings.m_graphics, actionKey() + L( ": weiter", ": continue" ) );
    tvOverlay( m_ui, m_renderer, false, m_settings.m_showFps );   // the cuts' bands; its hint has the corner
    drawSubtitle();
    drawToast( dt );
    drawFps();
    EndDrawing();
    takeScreenshot();
    if ( !on )
    {
        // Over: on to what follows it (or back to the sport's result).
        m_ceremony.reset();
        std::function<void()> next = std::move( m_afterCeremony );
        m_afterCeremony = nullptr;
        if ( next ) next();
    }
    if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
}

int Game::sportWeather() const
{
    if ( m_launch.m_weather >= 0 ) return m_launch.m_weather % WeatherKinds;
    // The place's own light (as the sport takes it), in a series the competition's own.
    auto pick = []( const auto &list, int i ) { return list.empty() ? 0 : list[std::clamp( i, 0, static_cast<int>( list.size() ) - 1 )].m_light; };
    const int d = m_sportDiscipline;
    int       own = W_DAY;
    if ( d == D_DOWNHILL || d == D_GIANT )
        own = pick( downhillCourses(), m_settings.m_course );
    else if ( d == D_BOB || d == D_SKELETON || d == D_LUGE )
        own = pick( bobTracks(), m_settings.m_track );
    else if ( d == D_CURLING )
        own = pick( curlingVenues(), m_settings.m_venue );
    else if ( d == D_BIATHLON || d == D_NORDIC )
        own = pick( biathlonVenues(), m_settings.m_biathlon );
    return eventWeather( own, weatherSeed() );
}

std::string Game::sportTitle() const
{
    const int   d = m_sportDiscipline;
    std::string place;
    if ( d == D_NORDIC || d == D_BIATHLON )
        place = biathlonVenues().empty() ? "" : biathlonVenues()[std::clamp( m_settings.m_biathlon, 0, static_cast<int>( biathlonVenues().size() ) - 1 )].m_name;
    else if ( d == m_settings.m_discipline )
    {
        const int i = sportInfo( d )                           ? m_settings.place( d )
                      : d == D_DOWNHILL || d == D_GIANT        ? m_settings.m_course
                      : d == D_BOB || d == D_SKELETON || d == D_LUGE ? m_settings.m_track
                                                               : m_settings.m_venue;
        place = placeName( std::clamp( i, 0, std::max( 1, placeCount() ) - 1 ) );
    }
    return std::string( disciplineName( d ) ) + ( place.empty() ? std::string() : " \xC2\xB7 " + place );
}

void Game::startNordicRace()
{
    // The Gundersen method: every point behind the jumping's winner is a second behind at the start (a short course:
    // a quarter of the World Cup's four seconds a point), at most three minutes.
    constexpr float SecondsPerPoint = 1.0f, MaxDelay = 180.0f;
    m_nordicStart = NordicS{};
    const std::vector<CompetitorS> &field = m_competition.field();
    const std::vector<int>          order = m_competition.standings();
    const float                     lead = order.empty() ? 0.0f : m_competition.total( order.front() );
    m_nordicStart.m_humanDelays.assign( 2, 0.0f );
    m_nordicStart.m_humanPlaces.assign( 2, 0 );
    for ( size_t k = 0; k < order.size(); ++k )
    {
        const CompetitorS &c = field[order[k]];
        const float        delay = std::min( MaxDelay, std::round( ( lead - m_competition.total( order[k] ) ) * SecondsPerPoint ) );
        if ( c.m_human >= 0 && c.m_human < 2 )
        {
            m_nordicStart.m_humanDelays[c.m_human] = delay;
            m_nordicStart.m_humanPlaces[c.m_human] = static_cast<int>( k ) + 1;
            continue;
        }
        m_nordicStart.m_names.push_back( c.m_name );
        m_nordicStart.m_nations.push_back( c.m_nation );
        m_nordicStart.m_delays.push_back( delay );
    }
    m_inCompetition = false;
    m_nordic = false;
    m_pilot.reset();
    SportContextS c{ m_renderer, m_ui, m_audio, m_figure, m_settings, m_launch, m_gamepad, false };
    c.m_nordic = &m_nordicStart;
    c.m_weatherSeed = weatherSeed();
    m_sportDiscipline = D_NORDIC;
    m_sportDrill = false;
    m_sportFinished = false;
    m_sportFlyover = flyovers();
    m_flyover.reset();
    m_sport = std::make_unique<Biathlon>( c );
    m_state = StateE::SPORT;
    m_stateTime = 0.0f;
}

void Game::startDaily()
{
    // The day decides the hill and the conditions: the same for every player of the game on that day.
    m_dailyDate = todayDate();
    m_dailyHill = dailyHillOf( m_dailyDate );
    m_dailySeed = dailySeedOf( m_dailyDate );
    if ( !m_daily ) m_dailyDifficulty = m_settings.m_difficulty;
    m_settings.m_difficulty = 1;
    loadHill( m_dailyHill );
    // The field: thirty computer jumpers in the very same conditions.
    m_dailyField.clear();
    Rng                judges( m_dailySeed );
    const DifficultyS &diff = difficulty( 1 );
    for ( int i = 0; i < DailyField; ++i )
    {
        Wind wind;
        wind.reset( m_hill.spec(), m_dailySeed, diff.m_windScale );
        const float       skill = lerpf( 0.50f, 0.97f, static_cast<float>( i ) / ( DailyField - 1 ) );
        const JumpReportS r = simulateJump( m_hill, diff, wind, skill, m_dailySeed + static_cast<unsigned>( i ) * 7919u );
        m_dailyField.push_back( scoreJump( r, m_hill.spec(), judges ).m_total );
    }
    std::sort( m_dailyField.begin(), m_dailyField.end(), std::greater<float>() );
    m_daily = true;
    m_inCompetition = false;
    m_tour = false;
    m_jumpHuman = 0;
    m_history.clear();
    toGate();
}

void Game::startDailySport()
{
    // The day and the discipline decide the place, the weather and the computer field, and the conditions: normal
    // difficulty, one player, the day's field of men or of women: the same for every player of the game that day.
    const int d = m_settings.m_discipline;
    if ( !hasDaily( d ) ) return;
    if ( !m_dailySport )
    {
        m_dsKept[0] = m_settings.m_difficulty;
        m_dsKept[1] = m_settings.m_players;
        m_dsKept[2] = m_settings.m_female ? 1 : 0;
        m_dsKept[3] = placeChoice();
    }
    m_dailySport = true;
    m_dsDate = todayDate();
    m_dsDiscipline = d;
    m_settings.m_difficulty = 1;
    m_settings.m_players = 1;
    m_settings.m_female = dailySportFemale( m_dsDate, d );
    placeChoice() = dailySportPlace( m_dsDate, d, placeCount() );
    m_inCompetition = false;
    m_tour = false;
    startSport( true, false );
}

void Game::endDailySport()
{
    if ( !m_dailySport ) return;
    m_dailySport = false;
    m_settings.m_difficulty = m_dsKept[0];
    m_settings.m_players = m_dsKept[1];
    m_settings.m_female = m_dsKept[2] != 0;
    const int d = m_settings.m_discipline;
    m_settings.m_discipline = m_dsDiscipline;
    placeChoice() = m_dsKept[3];
    m_settings.m_discipline = d;
}

void Game::finishDailySport( bool finished, int place, int field )
{
    // A race to its end: its place is one of the day's three tries; the best of them stays.
    if ( !finished || place <= 0 ) return;
    TraceLog( LOG_INFO, "DAILY: %d, discipline %d: place %d of %d", m_dsDate, m_dsDiscipline, place, field );
    if ( m_launch.m_demo ) return;
    const std::string tries = dailySportKey( m_dsDate, m_dsDiscipline, "tries" );
    if ( m_settings.stat( tries ) >= static_cast<float>( DailyTries ) ) return;
    m_settings.count( tries );
    m_settings.m_stats[dailySportKey( m_dsDate, m_dsDiscipline, "spot" )] = static_cast<float>( placeChoice() );
    const std::string best = dailySportKey( m_dsDate, m_dsDiscipline, "place" );
    if ( m_settings.stat( best ) <= 0.0f || static_cast<float>( place ) < m_settings.stat( best ) )
    {
        m_settings.m_stats[best] = static_cast<float>( place );
        m_settings.m_stats[dailySportKey( m_dsDate, m_dsDiscipline, "field" )] = static_cast<float>( field );
    }
    // The day's best places are kept for the last ten days only.
    std::vector<std::string> old;
    for ( const auto &[key, v] : m_settings.m_stats )
        if ( key.compare( 0, 6, "daily:" ) == 0 && key.size() > 14 && key[14] == ':' && key[15] == 'd' )
            if ( std::atoi( key.substr( 6, 8 ).c_str() ) < m_dsDate - 100 ) old.push_back( key );
    for ( const std::string &k : old ) m_settings.m_stats.erase( k );
}

std::vector<std::array<int, 3>> Game::dailyHistory( int discipline ) const
{
    // Date, best place and field of every day with a result in this discipline, newest first.
    std::vector<std::array<int, 3>> days;
    const std::string               tail = ":d" + std::to_string( discipline ) + ":place";
    for ( const auto &[key, v] : m_settings.m_stats )
        if ( key.compare( 0, 6, "daily:" ) == 0 && key.size() == 14 + tail.size() && key.compare( 14, tail.size(), tail ) == 0 )
        {
            const int date = std::atoi( key.substr( 6, 8 ).c_str() );
            days.push_back( { date, static_cast<int>( v ), static_cast<int>( m_settings.stat( dailySportKey( date, discipline, "field" ) ) ) } );
        }
    std::sort( days.begin(), days.end(), []( const auto &a, const auto &b ) { return a[0] > b[0]; } );
    return days;
}

void Game::endDaily()
{
    m_daily = false;
    m_settings.m_difficulty = m_dailyDifficulty;
    loadHill( m_settings.m_hill );
}

int Game::dailyPlace( float points ) const
{
    int place = 1;
    for ( float p : m_dailyField )
        if ( p > points ) ++place;
    return place;
}

void Game::startDrill( DrillE drill )
{
    m_drill = drill;
    m_drillSeries.clear();
    m_inCompetition = false;
    m_tour = false;
    m_jumpHuman = 0;
    startDrillTry();
}

void Game::startDrillTry()
{
    toGate();
    // The bar is skipped: the jump runs ahead to a few seconds before the edge, or into the air, and the camera is
    // there at once.
    if ( m_drill == DrillE::TAKEOFF )
        m_jumper.startNearEdge( DrillEdgeLead );
    else
        m_jumper.startInFlight( DrillAirLead );
    m_camera.reset( m_jumper );
    m_camera.update( m_jumper, m_world, static_cast<ViewE>( m_settings.m_view ), 2.0f );
    m_state = StateE::JUMP;
    m_stateTime = 0.0f;
    m_lastPhase = m_jumper.phase();
    m_drillShown = -1.0f;
}

void Game::updateDrill( float dt )
{
    const JumpReportS &r = m_jumper.report();
    if ( m_drillShown < 0.0f )
    {
        // The try is judged: the take-off as soon as it is made, the landing as soon as the skis are on the snow.
        const bool judged = m_drill == DrillE::TAKEOFF ? m_jumper.tookOff() : r.m_landing != LandingE::NONE;
        if ( !judged ) return;
        DrillTryS t;
        t.m_text = drillWords( r );
        if ( m_drill == DrillE::TAKEOFF )
        {
            t.m_value = std::fabs( r.m_takeoffOffset - TakeoffBestOffset );
            t.m_quality = r.m_takeoffQuality;
            t.m_perfect = r.m_takeoff == TakeoffE::PERFECT;
        }
        else
        {
            // Off the middle of the clean telemark's window (never set: as if set in the snow).
            const float mid = 0.5f * ( CleanTelemarkLate + CleanTelemarkEarly );
            t.m_value = std::fabs( std::max( r.m_landingLead, 0.0f ) - mid );
            t.m_perfect = cleanTelemark( r );
            t.m_quality = r.m_landing == LandingE::TELEMARK         ? 0.8f
                          : r.m_landing == LandingE::EARLY_TELEMARK ? 0.5f
                          : r.m_landing == LandingE::TWO_FOOTED     ? 0.45f
                                                                    : 0.0f;
        }
        m_drillSeries.add( t );
        m_drillShown = 0.0f;
        return;
    }
    // A short look at the verdict (the flight goes on, the outrun), then the next try; after the tenth the summary
    // with the jumper back on the bar behind it.
    m_drillShown += dt;
    if ( m_drillShown < DrillLook ) return;
    if ( !m_drillSeries.full() )
    {
        startDrillTry();
        return;
    }
    toGate();
    m_state = StateE::RESULT;
    m_stateTime = 0.0f;
}

void Game::updateDrillSummary( const InputS &in )
{
    if ( m_stateTime < 0.6f ) return;
    // A new series (the demo's by itself), or back to the menu.
    if ( in.m_accept || ( !playerJumps() && m_stateTime > 6.0f ) )
    {
        m_drillSeries.clear();
        startDrillTry();
    }
    else if ( in.m_back )
    {
        m_state = StateE::TITLE;
        m_stateTime = 0.0f;
        m_pilot.reset();
        m_drill = DrillE::NONE;
        if ( m_career ) careerDrillDone( m_drillSeries.full() );
    }
}

bool Game::guiding() const
{
    // Not in a drill: it has its own hints and keeps the real clock.
    return m_settings.m_guide && m_settings.stat( "guide_done:0" ) == 0.0f && playerJumps() && m_state == StateE::JUMP && !m_replay &&
           m_drill == DrillE::NONE;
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
                   ( release ? L( " loslassen, wenn die F\xC3\xBC\xC3\x9F" "e auf dem Gr\xC3\xBCn sind", " release when your feet are on the green" )
                             : L( ", wenn die F\xC3\xBC\xC3\x9F" "e auf dem Gr\xC3\xBCn sind", " when your feet are on the green" ) );
        if ( release && !m_jumper.holding() )
            return actionKey() + L( " gedr\xC3\xBC" "ckt halten \xE2\x80\x93 an der Kante loslassen", " held down \xE2\x80\x93 release it at the edge" );
        return lr + L( ": die Leiste unten im Gr\xC3\xBCn halten", ": keep the bar below in the green" );
    }
    if ( phase != PhaseE::FLIGHT ) return "";
    if ( !m_jumper.tookOff() )
        return release && m_jumper.holding() ? std::string( L( "Jetzt loslassen: abspringen!", "Let go now: jump!" ) )
                                             : actionKey() + L( ": abspringen!", ": jump!" );
    if ( m_jumper.vOpen() < 1.0f )
        return ( m_gamepad ? std::string( L( "Stick zur\xC3\xBC" "ckziehen", "Pull the stick back" ) )
                           : keyName( m_settings.m_keys[KA_DOWN] ) + L( " halten", " held" ) ) +
               L( ": Ski zum V \xC3\xB6" "ffnen", ": open the skis to a V" );
    if ( m_jumper.landingPressed() ) return "";
    if ( m_jumper.airTime() > 0.6f && m_jumper.timeToImpact() < 1.0f ) return L( "Jetzt ", "Now " ) + actionKey() + L( ": Telemark!", ": telemark!" );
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
    const bool posing = m_launch.m_pose >= 0;
    const Camera3D &view = jumpView();
    // Fog can lie in the valley round the outrun (with the weather that brings it).
    m_renderer.setFogBank( m_hill.pointAtDistance( m_hill.profileLength() ).y - 4.0f, 16.0f );
    m_world.setPanorama( m_renderer );
    // The depth of field: the photo mode's, the replay's long lenses sharp on the jumper.
    if ( m_photo )
        m_renderer.setFocus( m_photoDist, photoAperture() );
    else if ( m_replay )
        m_renderer.setFocus( Vector3Distance( view.position, { m_replayFrame.m_m.m12, m_replayFrame.m_m.m13, m_replayFrame.m_m.m14 } ), 0.9f );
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
        rlBegin( RL_QUADS );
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
            rlColor4ub( 105, 120, 150, 165 );
            for ( float side : { -1.0f, 1.0f } )
            {
                const float za = a.m_pos.z + side * a.m_width, zb = b.m_pos.z + side * b.m_width;
                rlVertex3f( a.m_pos.x, a.m_pos.y, za - 0.03f );
                rlVertex3f( a.m_pos.x, a.m_pos.y, za + 0.03f );
                rlVertex3f( b.m_pos.x, b.m_pos.y, zb + 0.03f );
                rlVertex3f( b.m_pos.x, b.m_pos.y, zb - 0.03f );
            }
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
    scene( false );
    // The speed smears the edges of the picture in the inrun and in the air (seen from behind).
    const PhaseE ph = m_jumper.phase();
    if ( !m_replay && !posing && m_state == StateE::JUMP && ( ph == PhaseE::INRUN || ph == PhaseE::FLIGHT ) &&
         m_settings.m_view != static_cast<int>( ViewE::TV ) )
        m_renderer.setMotionBlur( 0.5f * ( m_jumper.speed() - 22.0f ) / 14.0f );
    m_renderer.end();
}

}   // namespace coldgold
