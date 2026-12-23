/**
 * @file Config.cpp
 * @brief Settings, records, command line.
 * @author Rene Weller
 */
#include "Config.h"

#include "Bob.h"
#include "Downhill.h"
#include "Hill.h"
#include "Lang.h"
#include "SafeFile.h"

#include <raylib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <vector>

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
        else if ( a == "--suite" )
            o.m_suite = next();
        else if ( a == "--replay" )
            o.m_replay = true;
        else if ( a == "--closeup" )
            o.m_closeup = true;
        else if ( a == "--ceremony" )
            o.m_ceremony = true;
        else if ( a == "--no-hud" )
            o.m_noHud = true;
        else if ( a == "--podium" )
            o.m_podium = true;
        else if ( a == "--podium-team" && i + 1 < argc )
            o.m_podiumTeam = std::atoi( argv[++i] );
        else if ( a == "--opening" )
            o.m_opening = true;
        else if ( a == "--highlights" )
            o.m_highlights = true;
        else if ( a == "--recap" )
            o.m_recap = true;
        else if ( a == "--flyover" )
            o.m_flyover = true;
        else if ( a == "--weather" && i + 1 < argc )
            o.m_weather = std::atoi( argv[++i] );
        else if ( a == "--photo-at" && i + 1 < argc )
            o.m_photoAt = static_cast<float>( std::atof( argv[++i] ) );
        else if ( a == "--streaks" && i + 1 < argc )
            o.m_streaks = static_cast<float>( std::atof( argv[++i] ) );
        else if ( a == "--photo-finish" )
            o.m_photoFinish = true;
        else if ( a == "--picker" )
            o.m_picker = true;
        else if ( a == "--tutorial" )
            o.m_tutorial = true;
        else if ( a == "--games" )
            o.m_games = true;
        else if ( a == "--tour" )
            o.m_tour = true;
        else if ( a == "--skeleton" )
            o.m_skeleton = true;
        else if ( a == "--demo" )
            o.m_demo = true;
        else if ( a == "--play" )
            o.m_play = true;
        else if ( a == "--mute" )
            o.m_mute = true;
        else if ( a == "--commentary-log" )
            o.m_commentaryLog = true;
        else if ( a == "--debug" )
            o.m_debug = true;
        else if ( a == "--tv" )
            o.m_tv = true;
        else if ( a == "--helmet" )
            o.m_helmet = true;
        else if ( a == "--compete" )
            o.m_compete = true;
        else if ( a == "--daily" )
            o.m_daily = true;
        else if ( a == "--team" )
            o.m_team = true;
        else if ( a == "--nordic" )
            o.m_nordic = true;
        else if ( a == "--season" )
            o.m_season = true;
        else if ( a == "--steam-list" )
            o.m_steamList = true;
        else if ( a == "--career" )
            o.m_career = next();
        else if ( a == "--party" )
            o.m_party = std::clamp( std::atoi( next().c_str() ), 1, 4 );
        else if ( a == "--sport" )
            o.m_sport = std::atoi( next().c_str() );
        else if ( a == "--item" )
            o.m_item = std::atoi( next().c_str() );
        else if ( a == "--drill" )
            o.m_drill = std::atoi( next().c_str() );
        else if ( a == "--cheer" )
            o.m_cheer = true;
        else if ( a == "--audio-test" )
            o.m_audioTest = next();
        else if ( a == "--race-test" )
            o.m_raceTest = next();
        else if ( a == "--music-test" )
            o.m_musicTest = next();
        else if ( a == "--pose" )
            o.m_pose = std::atoi( next().c_str() );
        else if ( a == "--angle" )
            o.m_poseAngle = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--clip" )
            o.m_clip = next();
        else if ( a == "--clip-file" )
            o.m_clipFile = next();
        else if ( a == "--clip-at" )
            o.m_clipAt = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--windowed" )
            o.m_display = 0;
        else if ( a == "--fullscreen" )
            o.m_display = 1;
        else if ( a == "--hill" )
            o.m_hill = std::atoi( next().c_str() );
        else if ( a == "--gate" )
            o.m_gate = std::atoi( next().c_str() );
        else if ( a == "--difficulty" )
            o.m_difficulty = std::atoi( next().c_str() );
        else if ( a == "--quit-after" )
            o.m_quitAfter = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--shot-at" )
            o.m_shotAt = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--graphics" )
            o.m_graphics = std::atoi( next().c_str() );
        else if ( a == "--achievement" )
            o.m_achievement = next();
        else if ( a == "--page" )
            o.m_page = std::atoi( next().c_str() );
        else if ( a == "--lang" )
            o.m_language = std::max( languageOfCode( next() ), 0 );
        else if ( a == "--pad" )
        {
            // The kinds in PadStyleE's order (Input.h).
            const std::string kind = next();
            o.m_padStyle = kind == "deck" ? 1 : kind == "ps" || kind == "playstation" ? 2 : kind == "nintendo" || kind == "switch" ? 3 : 0;
        }
        else if ( a == "--bench" )
            o.m_bench = true;
        else if ( a == "--pace" )
            o.m_pace = true;
        else if ( a == "--fps-cap" )
            o.m_fpsCap = std::atoi( next().c_str() );
        else if ( a == "--soak" )
            o.m_soak = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--fuzz" )
        {
            o.m_fuzz = static_cast<float>( std::atof( next().c_str() ) );
            if ( i + 1 < argc && argv[i + 1][0] != '-' ) o.m_fuzzSeed = static_cast<unsigned>( std::strtoul( argv[++i], nullptr, 10 ) );
        }
        else if ( a == "--sweep" )
            o.m_sweep = next();
        else if ( a == "--sweep-set" )
            o.m_sweepSet = next();
        else if ( a == "--log" )
            o.m_log = next();
        else if ( a == "--shot-every" )
            o.m_shotEvery = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--screenshot" )
            o.m_screenshot = next();
        else if ( a == "--size" )
        {
            std::istringstream s( next() );
            char               x = 0;
            s >> o.m_width >> x >> o.m_height;
        }
    }
    // A soak and a sweep are the computer playing (and playing silently unless sound is asked for).
    if ( o.m_soak > 0.0f || !o.m_sweep.empty() || o.m_recap ) o.m_demo = true;
    return o;
}

std::string dataDir()
{
    const std::u8string u = settingsFile().parent_path().u8string();
    return std::string( u.begin(), u.end() );
}

bool settingsTextValid( const std::string &text )
{
    if ( text.find( '=' ) == std::string::npos ) return false;
    // A file of this format says so on its first line and ends with a marker: without the marker it was cut short.
    if ( text.compare( 0, 9, "format=2\n" ) != 0 && text.compare( 0, 10, "format=2\r\n" ) != 0 ) return true;   // the old format: take it
    size_t end = text.size();
    while ( end > 0 && ( text[end - 1] == '\n' || text[end - 1] == '\r' ) ) --end;
    return end >= 5 && text.compare( end - 5, 5, "end=1" ) == 0;
}

bool loadSettings( SettingsS &s )
{
    // The file; when it is missing or cut short, its backup (SafeFile.h).
    std::string text;
    bool        backup = false;
    if ( readSafely( settingsFile(), text, settingsTextValid, &backup ) )
    {
        if ( backup ) TraceLog( LOG_WARNING, "COLDGOLD: settings.ini was broken, the backup was read" );
        std::istringstream in( text );
        readSettings( in, s );
        return true;
    }
    std::ifstream in( settingsFile( true ) );   // records and choices from the time the game was called Weitflug
    if ( !in ) return false;
    readSettings( in, s );
    return true;
}

void readSettings( std::istream &in, SettingsS &s )
{
    // A record of the old format: numbered by the place's position in its list (the lists only grew at the end).
    auto legacy = [&]( const std::string &key, const char *prefix, auto names, auto apply )
    {
        const size_t n = std::strlen( prefix );
        if ( key.compare( 0, n, prefix ) != 0 ) return;
        int i = -1, k = -1;
        if ( std::sscanf( key.c_str() + n, "%d_%d", &i, &k ) < 1 ) return;
        if ( i >= 0 && i < static_cast<int>( names.size() ) ) apply( names[i], k );
    };
    std::vector<std::string> hills, courses, tracks;
    for ( const HillSpecS &h : hillSpecs() ) hills.push_back( h.m_name );
    for ( const CourseS &c : downhillCourses() ) courses.push_back( c.m_name );
    for ( const BobTrackS &b : bobTracks() ) tracks.push_back( b.m_name );

    std::string line;
    while ( std::getline( in, line ) )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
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
        if ( key == "curl_ends" ) s.m_curlEnds = std::clamp( static_cast<int>( v ) / 2 * 2, 2, 8 );
        if ( key == "players" ) s.m_players = std::clamp( static_cast<int>( v ), 1, 4 );
        if ( key == "biathlon" ) s.m_biathlon = static_cast<int>( v );
        if ( key == "vibration" ) s.m_vibration = v != 0.0f;
        if ( key == "language" ) s.m_language = std::clamp( static_cast<int>( v ), 0, static_cast<int>( LangE::COUNT ) - 1 );
        if ( key == "ghost" ) s.m_ghost = v != 0.0f;
        if ( key == "graphics" ) s.m_graphics = std::clamp( static_cast<int>( v ), 0, 2 );
        if ( key == "show_fps" ) s.m_showFps = v != 0.0f;
        if ( key == "frame_rate" &&
             std::find( std::begin( FrameCaps ), std::end( FrameCaps ), static_cast<int>( v ) ) != std::end( FrameCaps ) )
            s.m_frameCap = static_cast<int>( v );
        if ( key == "flight_slow" ) s.m_flightSlow = std::clamp( static_cast<int>( v ), 0, 2 );
        if ( key == "gate_choice" ) s.m_gateChoice = v != 0.0f;
        if ( key == "takeoff_release" ) s.m_takeoffRelease = v != 0.0f;
        if ( key == "guide" ) s.m_guide = v != 0.0f;
        if ( key == "hud_scale" ) s.m_hudScale = std::clamp( ( static_cast<int>( v ) + 5 ) / 10 * 10, 90, 130 );
        if ( key == "assist" ) s.m_assist = std::clamp( static_cast<int>( v ), 0, 2 );
        if ( key == "color_blind" ) s.m_colorBlind = v != 0.0f;
        if ( key == "music" ) s.m_music = v != 0.0f;
        if ( key == "commentary" ) s.m_commentary = v != 0.0f;
        if ( key == "subtitles" ) s.m_subtitles = v != 0.0f;
        if ( key == "recap" ) s.m_recap = v != 0.0f;
        if ( key == "sled_steer" ) s.m_sledSteer = v != 0.0f ? 1 : 0;
        if ( key == "eis_scoring" ) s.m_eisScoring = v != 0.0f ? 1 : 0;
        if ( key == "music_volume" ) s.m_musicVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "voice_volume" ) s.m_voiceVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "team_all" ) s.m_teamAll = v != 0.0f;
        if ( key == "design" ) s.m_design = std::clamp( static_cast<int>( v ), 0, 11 );
        if ( key.compare( 0, 5, "stat:" ) == 0 ) s.m_stats[key.substr( 5 )] = v;
        if ( key.compare( 0, 9, "tutorial:" ) == 0 )
            s.m_tutorial[std::atoi( key.substr( 9 ).c_str() )] = std::clamp( static_cast<int>( v ), 0, 2 );
        if ( key.compare( 0, 6, "place:" ) == 0 ) s.m_places[std::atoi( key.substr( 6 ).c_str() )] = std::max( 0, static_cast<int>( v ) );
        if ( key.compare( 0, 10, "recordlog:" ) == 0 )
        {
            // Values separated by ';'.
            std::vector<float> &log = s.m_recordLog[key.substr( 10 )];
            log.clear();
            size_t from = 0;
            while ( from < value.size() )
            {
                const size_t to = std::min( value.find( ';', from ), value.size() );
                if ( to > from ) log.push_back( static_cast<float>( std::atof( value.substr( from, to - from ).c_str() ) ) );
                from = to + 1;
            }
        }
        for ( int i = 0; i < KA_COUNT; ++i )
            if ( key == "key_" + std::to_string( i ) && v > 0.0f ) s.m_keys[i] = static_cast<int>( v );
        // A gamepad binding only to a button an action can go on.
        for ( int i = 0; i < PA_COUNT; ++i )
            if ( key == "pad_" + std::to_string( i ) && std::find( std::begin( PadButtons ), std::end( PadButtons ), static_cast<int>( v ) ) != std::end( PadButtons ) )
                s.m_pad[i] = static_cast<int>( v );
        if ( key == "pad_dead_zone" ) s.m_deadZone = std::clamp( static_cast<int>( v ), 0, 30 );
        if ( key == "pad_sensitivity" ) s.m_stickSens = std::clamp( static_cast<int>( v ), 50, 150 );
        if ( key.compare( 0, 12, "achievement:" ) == 0 && v != 0.0f ) s.m_achievements.insert( key.substr( 12 ) );
        // record:<kind>:<name>:<what>
        if ( key.compare( 0, 7, "record:" ) == 0 )
        {
            const size_t a = key.find( ':', 7 ), b = key.rfind( ':' );
            if ( a == std::string::npos || b <= a ) continue;
            RecordS          &r = s.record( key.substr( 7, a - 7 ).c_str(), key.substr( a + 1, b - a - 1 ) );
            const std::string what = key.substr( b + 1 );
            if ( what == "distance" ) r.m_distance = v;
            if ( what == "points" ) r.m_points = v;
            if ( what == "time" ) r.m_time = v;
            for ( int i = 0; i < 3; ++i )
                if ( what == "split_" + std::to_string( i ) ) r.m_splits[i] = v;
            continue;
        }
        legacy( key, "record_", hills, [&]( const std::string &n, int ) { s.record( "hill", n ).m_distance = v; } );
        legacy( key, "points_", hills, [&]( const std::string &n, int ) { s.record( "hill", n ).m_points = v; } );
        legacy( key, "downhill_best_", courses, [&]( const std::string &n, int ) { s.record( "downhill", n ).m_time = v; } );
        legacy( key, "downhill_split_", courses, [&]( const std::string &n, int k )
                {
                    if ( k >= 0 && k < 3 ) s.record( "downhill", n ).m_splits[k] = v;
                } );
        legacy( key, "bob_best_", tracks, [&]( const std::string &n, int ) { s.record( "bob", n ).m_time = v; } );
    }
    // Two gamepad actions on one button (a file changed by hand): the buttons out of the box, so each has its own.
    for ( int i = 0; i < PA_COUNT; ++i )
        for ( int j = i + 1; j < PA_COUNT; ++j )
            if ( s.m_pad[i] == s.m_pad[j] ) s.m_pad = defaultPad();
}

bool saveSettings( const SettingsS &s )
{
    std::ostringstream out;
    writeSettings( out, s );
    return writeSafely( settingsFile(), out.str(), settingsTextValid );
}

void writeSettings( std::ostream &out, const SettingsS &s )
{
    out << "format=2\n";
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
    out << "curl_ends=" << s.m_curlEnds << "\n";
    out << "players=" << s.m_players << "\n";
    out << "biathlon=" << s.m_biathlon << "\n";
    out << "vibration=" << ( s.m_vibration ? 1 : 0 ) << "\n";
    out << "language=" << s.m_language << "\n";
    out << "ghost=" << ( s.m_ghost ? 1 : 0 ) << "\n";
    out << "graphics=" << s.m_graphics << "\n";
    out << "show_fps=" << ( s.m_showFps ? 1 : 0 ) << "\n";
    if ( s.m_frameCap >= 0 ) out << "frame_rate=" << s.m_frameCap << "\n";
    out << "flight_slow=" << s.m_flightSlow << "\n";
    out << "gate_choice=" << ( s.m_gateChoice ? 1 : 0 ) << "\n";
    out << "takeoff_release=" << ( s.m_takeoffRelease ? 1 : 0 ) << "\n";
    out << "guide=" << ( s.m_guide ? 1 : 0 ) << "\n";
    out << "hud_scale=" << s.m_hudScale << "\n";
    out << "assist=" << s.m_assist << "\n";
    out << "color_blind=" << ( s.m_colorBlind ? 1 : 0 ) << "\n";
    out << "music=" << ( s.m_music ? 1 : 0 ) << "\n";
    out << "commentary=" << ( s.m_commentary ? 1 : 0 ) << "\n";
    out << "subtitles=" << ( s.m_subtitles ? 1 : 0 ) << "\n";
    out << "recap=" << ( s.m_recap ? 1 : 0 ) << "\n";
    out << "sled_steer=" << s.m_sledSteer << "\n";
    out << "eis_scoring=" << s.m_eisScoring << "\n";
    out << "music_volume=" << s.m_musicVolume << "\n";
    out << "voice_volume=" << s.m_voiceVolume << "\n";
    out << "team_all=" << ( s.m_teamAll ? 1 : 0 ) << "\n";
    out << "design=" << s.m_design << "\n";
    for ( const auto &[name, value] : s.m_stats ) out << "stat:" << name << "=" << value << "\n";
    for ( const auto &[d, t] : s.m_tutorial )
        if ( t > 0 ) out << "tutorial:" << d << "=" << t << "\n";
    for ( const auto &[d, p] : s.m_places ) out << "place:" << d << "=" << p << "\n";
    for ( const auto &[name, log] : s.m_recordLog )
    {
        if ( log.empty() ) continue;
        out << "recordlog:" << name << "=";
        for ( size_t i = 0; i < log.size(); ++i ) out << ( i ? ";" : "" ) << log[i];
        out << "\n";
    }
    for ( int i = 0; i < KA_COUNT; ++i ) out << "key_" << i << "=" << s.m_keys[i] << "\n";
    for ( int i = 0; i < PA_COUNT; ++i ) out << "pad_" << i << "=" << s.m_pad[i] << "\n";
    out << "pad_dead_zone=" << s.m_deadZone << "\n";
    out << "pad_sensitivity=" << s.m_stickSens << "\n";
    for ( const std::string &a : s.m_achievements ) out << "achievement:" << a << "=1\n";
    for ( const auto &[key, r] : s.m_records )
    {
        const std::string at = "record:" + key + ":";
        if ( r.m_distance > 0.0f ) out << at << "distance=" << r.m_distance << "\n";
        if ( r.m_points > 0.0f ) out << at << "points=" << r.m_points << "\n";
        if ( r.m_time > 0.0f ) out << at << "time=" << r.m_time << "\n";
        for ( int i = 0; i < 3; ++i )
            if ( r.m_splits[i] > 0.0f ) out << at << "split_" << i << "=" << r.m_splits[i] << "\n";
    }
    out << "end=1\n";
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
