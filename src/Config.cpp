/**
 * @file Config.cpp
 * @brief Settings, records, command line.
 * @author Rene Weller
 */
#include "Config.h"

#include <raylib.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace coldgold
{

namespace
{

/**
 * @brief An environment variable.
 * @param[in] name  its name
 * @return its value or ""
 */
std::string envOr( const char *name )
{
    const char *v = std::getenv( name );
    return v ? v : "";
}

/**
 * @brief The settings file.
 * @param[in] legacy  the file of the game's first name, Weitflug, read when there is no new one yet
 * @return its path
 */
std::filesystem::path settingsFile( bool legacy = false )
{
#ifdef _WIN32
    std::filesystem::path dir = envOr( "APPDATA" );
    if ( dir.empty() ) dir = ".";
    dir /= legacy ? "Weitflug" : "ColdGold";
#else
    std::filesystem::path dir = envOr( "XDG_CONFIG_HOME" );
    if ( dir.empty() ) dir = std::filesystem::path( envOr( "HOME" ) ) / ".config";
    dir /= legacy ? "weitflug" : "coldgold";
#endif
    return dir / "settings.ini";
}

}   // namespace

LaunchS parseCommandLine( int argc, char **argv )
{
    LaunchS o;
    for ( int i = 1; i < argc; ++i )
    {
        const std::string a = argv[i];
        auto              next = [&]() { return i + 1 < argc ? std::string( argv[++i] ) : std::string(); };
        if ( a == "--sim" )
            o.m_sim = true;
        else if ( a == "--check" )
            o.m_check = true;
        else if ( a == "--skeleton" )
            o.m_skeleton = true;
        else if ( a == "--demo" )
            o.m_demo = true;
        else if ( a == "--play" )
            o.m_play = true;
        else if ( a == "--mute" )
            o.m_mute = true;
        else if ( a == "--debug" )
            o.m_debug = true;
        else if ( a == "--tv" )
            o.m_tv = true;
        else if ( a == "--compete" )
            o.m_compete = true;
        else if ( a == "--sport" )
            o.m_sport = std::atoi( next().c_str() );
        else if ( a == "--cheer" )
            o.m_cheer = true;
        else if ( a == "--audio-test" )
            o.m_audioTest = next();
        else if ( a == "--pose" )
            o.m_pose = std::atoi( next().c_str() );
        else if ( a == "--angle" )
            o.m_poseAngle = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--windowed" )
            o.m_display = 0;
        else if ( a == "--fullscreen" )
            o.m_display = 1;
        else if ( a == "--hill" )
            o.m_hill = std::atoi( next().c_str() );
        else if ( a == "--difficulty" )
            o.m_difficulty = std::atoi( next().c_str() );
        else if ( a == "--quit-after" )
            o.m_quitAfter = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--shot-at" )
            o.m_shotAt = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--screenshot" )
            o.m_screenshot = next();
        else if ( a == "--size" )
        {
            std::istringstream s( next() );
            char               x = 0;
            s >> o.m_width >> x >> o.m_height;
        }
    }
    return o;
}

bool loadSettings( SettingsS &s )
{
    std::ifstream in( settingsFile() );
    if ( !in ) in.open( settingsFile( true ) );   // records and choices from the time the game was called Weitflug
    if ( !in ) return false;
    std::string line;
    while ( std::getline( in, line ) )
    {
        const size_t eq = line.find( '=' );
        if ( eq == std::string::npos ) continue;
        const std::string key = line.substr( 0, eq ), value = line.substr( eq + 1 );
        const float       v = static_cast<float>( std::atof( value.c_str() ) );
        if ( key == "hill" ) s.m_hill = static_cast<int>( v );
        if ( key == "difficulty" ) s.m_difficulty = static_cast<int>( v );
        if ( key == "female" ) s.m_female = v != 0.0f;
        if ( key == "view" ) s.m_view = static_cast<int>( v );
        if ( key == "fullscreen" ) s.m_fullscreen = v != 0.0f;
        if ( key == "volume" ) s.m_volume = v;
        if ( key == "window_width" ) s.m_windowWidth = static_cast<int>( v );
        if ( key == "window_height" ) s.m_windowHeight = static_cast<int>( v );
        if ( key == "discipline" ) s.m_discipline = static_cast<int>( v );
        if ( key == "course" ) s.m_course = static_cast<int>( v );
        if ( key == "track" ) s.m_track = static_cast<int>( v );
        if ( key == "venue" ) s.m_venue = static_cast<int>( v );
        if ( key == "curl_games" ) s.m_curlGames = static_cast<int>( v );
        if ( key == "curl_wins" ) s.m_curlWins = static_cast<int>( v );
        for ( int c = 0; c < MaxCourses; ++c )
        {
            const std::string n = std::to_string( c );
            if ( key == "downhill_best_" + n ) s.m_downhillBest[c] = v;
            if ( key == "bob_best_" + n ) s.m_bobBest[c] = v;
            for ( int i = 0; i < 3; ++i )
                if ( key == "downhill_split_" + n + "_" + std::to_string( i ) ) s.m_downhillSplits[c][i] = v;
        }
        for ( int h = 0; h < MaxHills; ++h )
        {
            if ( key == "record_" + std::to_string( h ) ) s.m_record[h] = v;
            if ( key == "points_" + std::to_string( h ) ) s.m_bestPoints[h] = v;
        }
    }
    return true;
}

void saveSettings( const SettingsS &s )
{
    const std::filesystem::path file = settingsFile();
    std::error_code             ec;
    std::filesystem::create_directories( file.parent_path(), ec );
    std::ofstream out( file );
    if ( !out ) return;
    out << "hill=" << s.m_hill << "\n";
    out << "difficulty=" << s.m_difficulty << "\n";
    out << "female=" << ( s.m_female ? 1 : 0 ) << "\n";
    out << "view=" << s.m_view << "\n";
    out << "fullscreen=" << ( s.m_fullscreen ? 1 : 0 ) << "\n";
    out << "volume=" << s.m_volume << "\n";
    out << "window_width=" << s.m_windowWidth << "\n";
    out << "window_height=" << s.m_windowHeight << "\n";
    out << "discipline=" << s.m_discipline << "\n";
    out << "course=" << s.m_course << "\n";
    out << "track=" << s.m_track << "\n";
    out << "venue=" << s.m_venue << "\n";
    out << "curl_games=" << s.m_curlGames << "\n";
    out << "curl_wins=" << s.m_curlWins << "\n";
    for ( int c = 0; c < MaxCourses; ++c )
    {
        if ( s.m_downhillBest[c] > 0.0f ) out << "downhill_best_" << c << "=" << s.m_downhillBest[c] << "\n";
        if ( s.m_bobBest[c] > 0.0f ) out << "bob_best_" << c << "=" << s.m_bobBest[c] << "\n";
        for ( int i = 0; i < 3; ++i )
            if ( s.m_downhillSplits[c][i] > 0.0f )
                out << "downhill_split_" << c << "_" << i << "=" << s.m_downhillSplits[c][i] << "\n";
    }
    for ( int h = 0; h < MaxHills; ++h )
    {
        if ( s.m_record[h] > 0.0f ) out << "record_" << h << "=" << s.m_record[h] << "\n";
        if ( s.m_bestPoints[h] > 0.0f ) out << "points_" << h << "=" << s.m_bestPoints[h] << "\n";
    }
}

bool runningOnSteamDeck()
{
#ifdef _WIN32
    return false;
#else
    if ( envOr( "SteamDeck" ) == "1" || !envOr( "GAMESCOPE_WAYLAND_DISPLAY" ).empty() ) return true;
    std::ifstream board( "/sys/devices/virtual/dmi/id/board_vendor" );
    std::string   vendor;
    std::getline( board, vendor );
    std::ifstream product( "/sys/devices/virtual/dmi/id/product_name" );
    std::string   name;
    std::getline( product, name );
    return vendor.find( "Valve" ) != std::string::npos && ( name == "Jupiter" || name == "Galileo" );
#endif
}

std::string assetsDir()
{
    const std::string beside = std::string( GetApplicationDirectory() ) + "assets";
    if ( DirectoryExists( beside.c_str() ) ) return beside;
#ifdef COLDGOLD_ROOT
    return std::string( COLDGOLD_ROOT ) + "/assets";
#else
    return "assets";
#endif
}

}   // namespace coldgold
