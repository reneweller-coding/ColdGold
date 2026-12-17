/**
 * @file main.cpp
 * @brief Entry point: settings, window (windowed on Windows, fullscreen on a Steam Deck), the game loop; or the
 *        physics check.
 *
 * Command line: --sim [--check] [--suite NAME] (the checks of every sport and of the settings, no window), --skeleton (the figure's rig and clips), --demo (the
 * computer jumps), --play (straight to the gate), --hill N, --windowed, --fullscreen, --size WxH, --mute,
 * --screenshot file.png --shot-at S, --quit-after S
 *
 * @author Rene Weller
 */
#include "Config.h"
#include "CrashLog.h"
#include "Game.h"
#include "IconPng.h"
#include "LoadTimes.h"
#include "ResortPreview.h"
#include "Sim.h"
#include "Steam.h"
#include "Skin.h"

#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cstdio>

namespace
{

/**
 * @brief Prints the figure's rig and the clips of the motion capture libraries.
 * @return 0 when they load
 */
int printSkeleton()
{
    SetTraceLogLevel( LOG_WARNING );
    SetConfigFlags( FLAG_WINDOW_HIDDEN );
    InitWindow( 64, 64, "skeleton" );
    const std::string   dir = coldgold::assetsDir() + "/models/quaternius/";
    coldgold::SkinModel m;
    if ( !m.load( dir + "Superhero_Male_FullBody.gltf", dir + "anim_library2.glb" ) ) return 1;
    for ( int b = 0; b < m.bones(); ++b )
    {
        const Transform &t = m.bindPose( b );
        std::printf( "  %2d %-16s at %6.3f %6.3f %6.3f\n", b, m.boneName( b ).c_str(), t.translation.x, t.translation.y,
                     t.translation.z );
    }
    m.addClips( dir + "anim_library.glb" );
    m.addClips( dir + "anim_library2.glb" );
    std::printf( "clips %d:", m.clips() );
    for ( int c = 0; c < m.clips(); ++c ) std::printf( "%s%s", c % 6 ? ", " : "\n  ", m.clipName( c ).c_str() );
    std::printf( "\n" );
    CloseWindow();
    return 0;
}

}   // namespace

/**
 * @brief Starts the game.
 * @param[in] argc  argument count
 * @param[in] argv  arguments
 * @return 0 when all went well
 */
int main( int argc, char **argv )
{
    using namespace coldgold;
    loadMark( "process start" );
    const LaunchS launch = parseCommandLine( argc, argv );
    if ( launch.m_sim ) return runSimulation( launch.m_check, launch.m_suite );
    if ( resortCheckRequested( argc, argv ) ) return runResortCheck();
    if ( launch.m_steamList ) return steamPrintSetup();
    if ( launch.m_skeleton ) return printSkeleton();
    if ( !launch.m_audioTest.empty() )
    {
        // The synthesised jump, then the broadcast (music and voices over it) beside it as <name>_cast.wav.
        const std::string &f = launch.m_audioTest;
        const std::string  cast = ( f.size() > 4 && f.compare( f.size() - 4, 4, ".wav" ) == 0 ? f.substr( 0, f.size() - 4 ) : f ) + "_cast.wav";
        return Audio::renderTest( f ) && Audio::renderCast( cast ) ? 0 : 1;
    }
    if ( !launch.m_musicTest.empty() ) return Audio::renderMusic( launch.m_musicTest ) ? 0 : 1;

    // A crash or a fatal error of the graphics library leaves crash.log in the data folder.
    crashLogInstall( dataDir().c_str() );
    SetTraceLogCallback( crashTraceCallback );
    SettingsS  settings;
    const bool hadFile = loadSettings( settings );
    // On the Steam Deck the first start is full screen; graphics stay high (measured 2026-12-09 with tools/bench.sh:
    // 2.5-3.9 ms a frame at 1280x800, the GPU fully busy, so the 60 Hz screen leaves plenty of room).
    if ( !hadFile && runningOnSteamDeck() ) settings.m_fullscreen = true;
    // The frame rate: until chosen in the options 60 on the Steam Deck (an even pace, the battery lasts longer),
    // elsewhere as fast as the screen.
    if ( settings.m_frameCap < 0 ) settings.m_frameCap = runningOnSteamDeck() ? 60 : 0;
    if ( launch.m_display >= 0 ) settings.m_fullscreen = launch.m_display == 1;

    SetTraceLogLevel( launch.m_quitAfter > 0.0f ? LOG_INFO : LOG_WARNING );
    // A test run (a screenshot, a set end) stays in the background: a hidden window that takes no focus.
    const bool background = !launch.m_screenshot.empty() || launch.m_quitAfter > 0.0f;
    SetConfigFlags( FLAG_WINDOW_RESIZABLE | ( launch.m_bench ? 0 : FLAG_VSYNC_HINT ) | FLAG_MSAA_4X_HINT |
                    ( background ? FLAG_WINDOW_HIDDEN | FLAG_WINDOW_UNFOCUSED : 0 ) );
    int w = launch.m_width ? launch.m_width : settings.m_windowWidth;
    int h = launch.m_height ? launch.m_height : settings.m_windowHeight;
    InitWindow( w, h, "Cold Gold" );
    const int monitor = GetCurrentMonitor();
    const int mw = GetMonitorWidth( monitor ), mh = GetMonitorHeight( monitor );
    if ( !launch.m_width && mw > 0 && ( w > mw * 9 / 10 || h > mh * 9 / 10 ) )
    {
        w = mw * 4 / 5;
        h = mh * 4 / 5;
        SetWindowSize( w, h );
    }
    if ( mw > 0 )
    {
        const Vector2 mpos = GetMonitorPosition( monitor );
        SetWindowPosition( static_cast<int>( mpos.x ) + ( mw - w ) / 2, static_cast<int>( mpos.y ) + ( mh - h ) / 2 );
    }
    loadMark( "window and graphics context" );
    SetWindowMinSize( 640, 400 );
    SetExitKey( KEY_NULL );
    // The icon: the jumper against the low sun (tools/make_icon.py draws it; the program file has it from res/).
    Image icon = LoadImageFromMemory( ".png", IconPng, static_cast<int>( sizeof( IconPng ) ) );
    if ( icon.data ) SetWindowIcon( icon );
    UnloadImage( icon );
    if ( settings.m_fullscreen && !background ) ToggleBorderlessWindowed();
    SetTargetFPS( launch.m_bench ? 0 : settings.m_frameCap );   // the frame times are measured unlimited

    // The resort and ice hall preview (ResortPreview.h): its own small loop, the game stays out of it.
    if ( resortPreviewRequested( argc, argv ) )
    {
        const int rc = runResortPreview( argc, argv, launch );
        CloseWindow();
        return rc;
    }

    {
        Game game( settings, launch );
        game.init();
        loadMark( "Game::init done" );
        while ( !WindowShouldClose() && !game.wantsQuit() )
        {
            const float dt = std::min( GetFrameTime(), 0.05f );
            game.frame( dt );
        }
        if ( !launch.m_width && !IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) )
        {
            settings.m_windowWidth = GetScreenWidth();
            settings.m_windowHeight = GetScreenHeight();
        }
        game.endDailySport();   // a day's challenge changed the settings for its race: back before they are saved
        if ( !launch.m_demo && launch.m_screenshot.empty() && !saveSettings( settings ) )
            TraceLog( LOG_WARNING, "COLDGOLD: the settings could not be written" );
        game.shutdown();
    }
    CloseWindow();
    return 0;
}
