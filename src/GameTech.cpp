/**
 * @file GameTech.cpp
 * @brief The test modes of the game: `--soak MINUTES` (every discipline in turn in the demo, the memory and the OpenGL
 *        objects and the frame times logged to a CSV: what grows is a leak), `--fuzz SECONDS [seed]` (a random player
 *        through the real menus and sports; soft-locks, bad numbers and crashes sought) and `--sweep DIR` (a fixed set
 *        of pictures for tools/sweep.py to compare). None of them saves anything, and all of them run in a hidden window.
 * @author Rene Weller
 */
#include "Game.h"

#include "Config.h"
#include "CrashLog.h"
#include "Fuzz.h"
#include "Lang.h"
#include "MultiPlayer.h"
#include "ProcStats.h"
#include "SportRegistry.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <set>

namespace coldgold
{

namespace
{

/** @brief A discipline the test modes play, with the name its files carry. */
struct TechSportS
{
    int         m_discipline;   ///< a DisciplineE
    const char *m_slug;         ///< ASCII name for file names and --sweep-set
};

/** @brief The disciplines that run in the demo (the menus' entries that are no sport are left out). */
constexpr TechSportS TechSports[] = {
    { D_JUMP, "jump" },             { D_DOWNHILL, "downhill" },   { D_GIANT, "giant" },        { D_BOB, "bob" },
    { D_SKELETON, "skeleton" },     { D_LUGE, "luge" },           { D_CURLING, "curling" },    { D_BIATHLON, "biathlon" },
    { D_SLALOM, "slalom" },         { D_PARALLEL, "parallel" },   { D_SKICROSS, "skicross" },  { D_SPEEDSKATE, "speedskate" },
    { D_SHORTTRACK, "shorttrack" }, { D_AERIALS, "aerials" },     { D_MOGULS, "moguls" },      { D_SKIMO, "skimo" },
    { D_EISSTOCK, "eisstock" },     { D_XC_SPRINT, "xcsprint" },  { D_BIGAIR, "bigair" },      { D_HALFPIPE, "halfpipe" },
    { D_SNOWBOARDCROSS, "sbx" },    { D_SLOPESTYLE, "slopestyle" }, { D_FIGURESKATING, "figureskating" } };

/** @brief The menu entries that are no sport, for the pictures of the menu. */
constexpr TechSportS TechMenus[] = { { D_GAMES, "games" }, { D_SEASON, "season" }, { D_CAREER, "career" }, { D_PARTY, "party" } };

/** @return a camera has only numbers in it */
bool finiteCamera( const Camera3D &c )
{
    return std::isfinite( c.position.x ) && std::isfinite( c.position.y ) && std::isfinite( c.position.z ) && std::isfinite( c.target.x ) &&
           std::isfinite( c.target.y ) && std::isfinite( c.target.z ) && std::isfinite( c.up.x ) && std::isfinite( c.up.y ) &&
           std::isfinite( c.up.z ) && std::isfinite( c.fovy );
}

/** @return the framebuffer as an image (the caller unloads it) */
Image grabScreen()
{
    const int w = GetRenderWidth(), h = GetRenderHeight();
    return { rlReadScreenPixels( w, h ), w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
}

/**
 * @param[in] sorted  ascending values
 * @param[in] p       0 .. 1
 * @return the value at that share
 */
float percentile( const std::vector<float> &sorted, float p )
{
    return sorted.empty() ? 0.0f : sorted[std::min( sorted.size() - 1, static_cast<size_t>( p * static_cast<float>( sorted.size() ) ) )];
}

/**
 * @return the sweep's steps a second of game time: 60, or fewer with COLDGOLD_SWEEP_STEP (seconds a step, at most
 *         0.05 as the game's own longest step), so that a look over every venue does not take hours
 */
int sweepRate()
{
    static const int rate = []
    {
        const char *e = std::getenv( "COLDGOLD_SWEEP_STEP" );
        const float step = e ? std::clamp( static_cast<float>( std::atof( e ) ), 1.0f / 60.0f, 0.05f ) : 1.0f / 60.0f;
        return static_cast<int>( std::lround( 1.0f / step ) );
    }();
    return rate;
}

/** @brief One job of the sweep: a run of a discipline (three pictures) or one menu picture. */
struct SweepJobS
{
    bool        m_menu = false;      ///< a menu picture (else a discipline's run)
    int         m_discipline = 0;    ///< the discipline (the menu entry for a menu picture)
    int         m_place = 0;         ///< a run's place
    int         m_page = 0;          ///< a menu picture's page
    int         m_overlay = 0;       ///< 1 the place chooser, 2 the tutorial's question
    int         m_language = 0;      ///< LangE: 0 German, 1 English, 2.. a translated one
    int         m_width = 1280;      ///< the window
    int         m_height = 800;      ///< ... and its height
    bool        m_start = true;      ///< a run's picture at its start
    bool        m_mid = true;        ///< ... in the middle
    bool        m_finish = true;     ///< ... and at the finish
    std::string m_name;              ///< the file name's start (without the part and ".png")
};

}   // namespace

/** @brief The state of the test modes. */
struct TechS
{
    // ---- All of them
    double   m_wallStart = 0.0;   ///< GetTime() at the first frame
    float    m_clock = 0.0f;      ///< seconds of game time since the start
    unsigned m_frames = 0;        ///< frames so far
    bool     m_begun = false;     ///< the first frame has come
    int      m_findings = 0;      ///< soft-locks, bad numbers, missing pictures

    // ---- --soak
    std::FILE         *m_csv = nullptr;       ///< the CSV
    int                m_segment = -1;        ///< the segment running (-1 none yet)
    float              m_segTime = 0.0f;      ///< its seconds
    float              m_segLength = 150.0f;  ///< the most it lasts
    int                m_segDiscipline = 0;   ///< its discipline (the index in TechSports)
    int                m_segPlace = 0;        ///< its place
    int                m_idleWait = -1;       ///< frames until the idle row (-1 none due)
    std::vector<float> m_intervals;           ///< the frame intervals of the segment (s)
    std::vector<int>   m_visits;              ///< how often each discipline came (indexed like TechSports)
    /** @brief The numbers after one teardown. */
    struct IdleRowS
    {
        float     m_minute;   ///< when
        MemoryS   m_memory;   ///< the memory
        GlCountsS m_gl;       ///< the OpenGL objects
    };
    std::vector<IdleRowS> m_idle;         ///< the rows after each teardown (for the trend)
    MemoryS               m_firstMemory;  ///< the memory when the first segment began

    // ---- --fuzz
    std::unique_ptr<FuzzPad> m_pad;       ///< the player
    bool          m_escaping = false;     ///< the player who wants out is in control
    float         m_escapeTime = 0.0f;    ///< for how long
    float         m_sinceProbe = 0.0f;    ///< seconds since the last way-out test
    float         m_still = 0.0f;         ///< seconds the screen has not changed
    float         m_homeTime = 0.0f;      ///< seconds in the main menu (the discipline changes now and then)
    bool          m_hop = true;           ///< the next frame at the main menu picks another discipline (at the start and after a way-out)
    int           m_signature = 0;        ///< the screen's signature last frame
    int           m_probes = 0;           ///< way-out tests so far
    int           m_softlocks = 0;        ///< soft-locks found
    int           m_nans = 0;             ///< bad numbers found
    int           m_quitTries = 0;        ///< times the random player chose "Beenden" (ignored)
    int           m_sportsStarted = 0;    ///< sports the random player started
    int           m_lastSport = -1;       ///< the sport running last frame (a new one counts)
    std::set<int> m_screens;              ///< the different screens seen (state, page, discipline)
    std::set<int> m_started;              ///< the disciplines the player got into

    // ---- --sweep
    std::vector<SweepJobS>             m_jobs;          ///< the pictures to make
    size_t                             m_job = 0;       ///< the job running
    int                                m_jobFrame = -1; ///< its frames (-1 not begun)
    int                                m_finishFrame = -1;   ///< the frame the run ended on
    bool                               m_gotStart = false;   ///< the start picture is made
    int                                m_pictures = 0;       ///< pictures written
    std::vector<std::pair<int, Image>> m_ring;               ///< candidates for the middle picture: frame, picture
    int                                m_ringEvery = 60;     ///< the frames between two candidates (doubles when the ring is full)
    Image                              m_last{};             ///< the last picture before the run ended (the finish when the menu came first)
    bool                               m_hasLast = false;    ///< m_last is there
    bool                               m_gotInrun = false;   ///< ski jumping: the picture down the inrun is made
    bool                               m_gotLanding = false; ///< ... and the one of the landing hill
};

float Game::techStep() const
{
    if ( !m_tech ) return 0.0f;
    if ( m_launch.m_fuzz > 0.0f ) return 1.0f / 30.0f;   // faster than real time: the inputs' timing is in game seconds
    if ( !m_launch.m_sweep.empty() ) return 1.0f / static_cast<float>( sweepRate() );
    return 0.0f;                                         // a soak runs in real time, as a player's frames do
}

bool Game::techAtHome() const
{
    return m_state == StateE::TITLE && m_menuPage == PAGE_HOME && !m_placePick && m_tutorOffer < 0 && m_keyWait < 0 && m_padWait < 0 &&
           m_careerScreen == 0 && !m_ceremony && !m_photo;
}

int Game::techSignature() const
{
    unsigned h = 2166136261u;
    auto     mix = [&h]( int v )
    {
        h ^= static_cast<unsigned>( v );
        h *= 16777619u;
    };
    mix( static_cast<int>( m_state ) );
    mix( m_menuPage );
    mix( m_menuItem );
    mix( m_gridCol * 8 + m_gridRow );
    mix( m_ghostPage ? 1 : 0 );
    mix( m_settings.m_discipline );
    mix( m_paused ? 1 : 0 );
    mix( m_pauseItem );
    mix( m_placePick ? m_placeCursor + 1 : 0 );
    mix( m_tutorOffer );
    mix( m_keyWait );
    mix( m_padWait );
    mix( m_careerScreen * 31 + m_careerItem );
    mix( m_ceremony ? 1 : 0 );
    mix( m_flyover ? 1 : 0 );
    mix( m_photo ? 1 : 0 );
    mix( m_replay ? 1 : 0 );
    mix( static_cast<int>( m_round ) );
    mix( m_sport ? 1 : 0 );
    mix( m_sportFinished ? 1 : 0 );
    mix( m_games ? 1 : 0 );
    mix( m_achPage );
    mix( m_photoFinish.active() ? 1 : 0 );
    mix( m_tutor.active() ? 1 : 0 );
    return static_cast<int>( h );
}

int Game::techPlaces( int discipline )
{
    if ( discipline == D_JUMP ) return static_cast<int>( hillSpecs().size() );
    const int kept = m_settings.m_discipline;
    m_settings.m_discipline = discipline;
    const int n = placeCount();
    m_settings.m_discipline = kept;
    return std::max( 1, n );
}

void Game::techToTitle()
{
    m_ceremony.reset();
    m_afterCeremony = nullptr;
    m_flyover.reset();
    m_photo = false;
    m_paused = false;
    m_replay = false;
    m_sport.reset();
    m_photoFinish.end();
    endDailySport();
    m_daily = false;
    m_games = false;
    m_tour = false;
    m_nordic = false;
    m_inCompetition = false;
    m_career = false;
    m_pilot.reset();
    m_tutor.end();
    m_placePick = false;
    m_tutorOffer = -1;
    m_keyWait = -1;
    m_padWait = -1;
    m_careerScreen = 0;
    m_ghostPage = false;
    m_menuPage = PAGE_HOME;
    m_menuItem = 0;
    m_state = StateE::TITLE;
    m_stateTime = 0.0f;
    if ( m_playersSaved > 0 )
    {
        m_settings.m_players = m_playersSaved;
        m_playersSaved = 0;
    }
}

void Game::techStart( int discipline, int place )
{
    techToTitle();
    m_settings.m_discipline = discipline;
    m_settings.m_players = std::min( 1, m_settings.m_players );
    if ( discipline == D_JUMP )
    {
        m_settings.m_hill = std::clamp( place, 0, static_cast<int>( hillSpecs().size() ) - 1 );
        loadHill( m_settings.m_hill );
        m_pilot = std::make_unique<Autopilot>( 0.9f, 5u + static_cast<unsigned>( place ) );
        toGate();
    }
    else
    {
        placeChoice() = std::clamp( place, 0, techPlaces( discipline ) - 1 );
        startSport( false, false, false );
    }
}

void Game::techInit()
{
    const bool fuzz = m_launch.m_fuzz > 0.0f, soak = m_launch.m_soak > 0.0f, sweep = !m_launch.m_sweep.empty();
    if ( !fuzz && !soak && !sweep ) return;
    m_tech = std::make_shared<TechS>();
    m_tech->m_wallStart = GetTime();
    m_tech->m_visits.assign( std::size( TechSports ), 0 );
    if ( soak )
    {
        const std::string path = !m_launch.m_log.empty() ? m_launch.m_log : dataDir() + "/soak.csv";
        m_tech->m_csv = std::fopen( path.c_str(), "w" );
        if ( m_tech->m_csv )
        {
            std::fprintf( m_tech->m_csv, "segment,minute,phase,discipline,place,seconds,frames,working_mb,private_mb,peak_mb,textures,buffers,"
                                         "vertex_arrays,programs,framebuffers,renderbuffers,frame_mean_ms,frame_p95_ms,frame_p99_ms,frame_max_ms\n" );
            std::fflush( m_tech->m_csv );
        }
        std::printf( "SOAK log %s, %.0f minutes, a segment %.0f s at most\n", path.c_str(), m_launch.m_soak, m_tech->m_segLength );
        std::fflush( stdout );
    }
    if ( fuzz )
    {
        m_tech->m_pad = std::make_unique<FuzzPad>( m_launch.m_fuzzSeed );
        // The seed also chooses the players' number and the difficulty, so that the seeds meet different games.
        m_settings.m_players = 1 + static_cast<int>( ( m_launch.m_fuzzSeed / 3u ) % 2u );
        m_settings.m_difficulty = static_cast<int>( m_launch.m_fuzzSeed % 3u );
        std::printf( "FUZZ seed %u, %.0f s, players %d, difficulty %d\n", m_launch.m_fuzzSeed, m_launch.m_fuzz, m_settings.m_players,
                     m_settings.m_difficulty );
        std::fflush( stdout );
    }
    if ( sweep )
    {
        // The jobs: the menus (the pages, the two overlays, each entry), then each discipline at two places.
        std::vector<SweepJobS> jobs;
        const std::string      only = m_launch.m_sweepSet;
        const int              sizes[2][2] = { { 1280, 800 }, { 1280, 720 } };
        // --lang fr|it|no: the menus and the HUD's words in that language alone (the reference has German, English).
        const int translated = m_launch.m_language >= static_cast<int>( LangE::FR ) ? m_launch.m_language : -1;
        if ( only.empty() || only == "menus" )
        {
            for ( int lang = translated >= 0 ? translated : 0; lang < ( translated >= 0 ? translated + 1 : 2 ); ++lang )
                for ( const auto &sz : sizes )
                {
                    const char *tag = languageCode( static_cast<LangE>( lang ) );
                    auto        add = [&]( const std::string &name, int page, int overlay, int discipline )
                    {
                        SweepJobS j;
                        j.m_menu = true;
                        j.m_page = page;
                        j.m_overlay = overlay;
                        j.m_discipline = discipline;
                        j.m_language = lang;
                        j.m_width = sz[0];
                        j.m_height = sz[1];
                        j.m_name = "menu_" + name + "_" + tag + "_" + std::to_string( sz[0] ) + "x" + std::to_string( sz[1] );
                        jobs.push_back( j );
                    };
                    for ( int page = 0; page < PAGE_COUNT; ++page )
                        if ( page != PAGE_GHOSTS ) add( "page" + std::to_string( page ), page, 0, D_JUMP );
                    add( "picker", 0, 1, D_JUMP );
                    add( "tutorial", 0, 2, D_SLALOM );
                }
            // Each discipline's menu in German at 1280x800 and in English at 1280x720 (the longer words on the lower screen).
            auto sportMenu = [&]( const TechSportS &s )
            {
                SweepJobS j;
                j.m_menu = true;
                j.m_discipline = s.m_discipline;
                j.m_name = std::string( "menu_" ) + s.m_slug + "_de_1280x800";
                if ( translated < 0 ) jobs.push_back( j );
                j.m_language = translated >= 0 ? translated : 1;
                j.m_width = 1280;
                j.m_height = 720;
                j.m_name = std::string( "menu_" ) + s.m_slug + "_" + languageCode( static_cast<LangE>( j.m_language ) ) +
                           "_1280x720";
                jobs.push_back( j );
            };
            for ( const TechSportS &s : TechSports ) sportMenu( s );
            for ( const TechSportS &s : TechMenus ) sportMenu( s );
        }
        // COLDGOLD_SWEEP_PLACES says how many places of each discipline are run: "all" (every venue, to look them all
        // over), a number, or two when it is not set (the reference the comparison knows). With more than two places
        // only the German runs are made, at the window of --size when one is given (the venue is what is looked at).
        const char *placesEnv = std::getenv( "COLDGOLD_SWEEP_PLACES" );
        const bool  every = placesEnv && std::string( placesEnv ) == "all";
        const int   wanted = every ? 1000 : placesEnv && std::atoi( placesEnv ) > 0 ? std::atoi( placesEnv ) : 2;
        const bool  venues = wanted > 2;
        const int   runW = venues && m_launch.m_width > 0 ? m_launch.m_width : 1280;
        const int   runH = venues && m_launch.m_height > 0 ? m_launch.m_height : 800;
        const std::string runSize = "_de_" + std::to_string( runW ) + "x" + std::to_string( runH );
        for ( const TechSportS &s : TechSports )
        {
            if ( !only.empty() && only != s.m_slug ) continue;
            const int places = techPlaces( s.m_discipline );
            for ( int place = 0; place < ( translated >= 0 ? 0 : std::min( places, wanted ) ); ++place )
            {
                SweepJobS j;
                j.m_discipline = s.m_discipline;
                j.m_place = place;
                j.m_width = runW;
                j.m_height = runH;
                j.m_name = std::string( s.m_slug ) + "_p" + ( place < 10 ? "0" : "" ) + std::to_string( place ) + runSize;
                if ( !venues ) j.m_name = std::string( s.m_slug ) + "_p" + std::to_string( place ) + runSize;
                jobs.push_back( j );
            }
            if ( venues ) continue;
            // The words of the HUD in English, at the smaller window.
            SweepJobS j;
            j.m_discipline = s.m_discipline;
            j.m_language = translated >= 0 ? translated : 1;
            j.m_height = 720;
            j.m_start = j.m_finish = translated >= 0;   // a translated language: its start and result panels too
            j.m_name =
                std::string( s.m_slug ) + "_p0_" + languageCode( static_cast<LangE>( j.m_language ) ) + "_1280x720";
            jobs.push_back( j );
        }
        m_tech->m_jobs = jobs;
        std::filesystem::create_directories( m_launch.m_sweep );
        std::printf( "SWEEP %zu jobs into %s\n", jobs.size(), m_launch.m_sweep.c_str() );
        std::fflush( stdout );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The soak

void Game::techSoak( float dt )
{
    TechS    &t = *m_tech;
    const int count = static_cast<int>( std::size( TechSports ) );
    auto      row = [&]( const char *phase )
    {
        const MemoryS      mem = processMemory();
        const GlCountsS    gl = countGlObjects();
        std::vector<float> f = t.m_intervals;
        std::sort( f.begin(), f.end() );
        double sum = 0.0;
        for ( float x : f ) sum += x;
        const float mean = f.empty() ? 0.0f : static_cast<float>( sum / static_cast<double>( f.size() ) );
        if ( phase[0] == 'i' ) t.m_idle.push_back( { t.m_clock / 60.0f, mem, gl } );
        char line[400];
        std::snprintf( line, sizeof line, "%d,%.2f,%s,%s,%d,%.0f,%zu,%.1f,%.1f,%.1f,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f", t.m_segment,
                       t.m_clock / 60.0f, phase, TechSports[std::clamp( t.m_segDiscipline, 0, count - 1 )].m_slug, t.m_segPlace, t.m_segTime,
                       f.size(), mem.m_workingMb, mem.m_privateMb, mem.m_peakMb, gl.m_textures, gl.m_buffers, gl.m_vertexArrays, gl.m_programs,
                       gl.m_framebuffers, gl.m_renderbuffers, mean * 1000.0f, percentile( f, 0.95f ) * 1000.0f, percentile( f, 0.99f ) * 1000.0f,
                       ( f.empty() ? 0.0f : f.back() ) * 1000.0f );
        if ( t.m_csv )
        {
            std::fprintf( t.m_csv, "%s\n", line );
            std::fflush( t.m_csv );
        }
        std::printf( "SOAK %s\n", line );
        std::fflush( stdout );
    };
    auto next = [&]()
    {
        ++t.m_segment;
        const int idx = t.m_segment % count;
        t.m_segDiscipline = idx;
        // Each time a discipline comes round, its next place.
        const int d = TechSports[idx].m_discipline;
        t.m_segPlace = t.m_visits[idx] % techPlaces( d );
        ++t.m_visits[idx];
        t.m_segTime = 0.0f;
        t.m_intervals.clear();
        techStart( d, t.m_segPlace );
    };
    if ( t.m_segment < 0 )
    {
        t.m_firstMemory = processMemory();
        next();
        return;
    }
    if ( t.m_idleWait >= 0 )
    {
        // A few frames after the teardown: what the sport left behind.
        if ( --t.m_idleWait == 0 )
        {
            t.m_idleWait = -1;
            row( "idle" );
            next();
        }
        return;
    }
    t.m_segTime += dt;
    // A segment ends after its time, or when the demo has played the sport out and sits in the menu.
    const bool over = t.m_segTime >= t.m_segLength || ( m_state == StateE::TITLE && t.m_segTime > 8.0f );
    if ( over )
    {
        row( "live" );
        techToTitle();
        t.m_idleWait = 3;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The fuzz

void Game::techFuzz( InputS &in, float dt )
{
    TechS &t = *m_tech;
    t.m_clock += dt;
    t.m_sinceProbe += dt;
    const int sig = techSignature();
    t.m_still = sig == t.m_signature ? t.m_still + dt : 0.0f;
    t.m_signature = sig;
    const int screen = static_cast<int>( m_state ) * 100000 + m_settings.m_discipline * 1000 + m_menuPage * 10 + ( m_sport ? 1 : 0 );
    if ( t.m_screens.insert( screen ).second && std::getenv( "COLDGOLD_FUZZ_TRACE" ) )
        std::printf( "FUZZ t=%.0f new screen: state %d, discipline %d, page %d, sport %d, item %d, key wait %d\n", t.m_clock, static_cast<int>( m_state ),
                     m_settings.m_discipline, m_menuPage, m_sport ? 1 : 0, m_menuItem, m_keyWait );
    if ( m_sport && m_sportDiscipline != t.m_lastSport )
    {
        ++t.m_sportsStarted;
        t.m_started.insert( m_sportDiscipline );
    }
    t.m_lastSport = m_sport ? m_sportDiscipline : -1;

    // In the main menu now and then the page of another discipline and place (the random walk through the menu alone
    // reaches few of them).
    t.m_homeTime = techAtHome() ? t.m_homeTime + dt : 0.0f;
    if ( ( t.m_homeTime > 4.0f || t.m_hop ) && techAtHome() && !t.m_escaping )
    {
        t.m_homeTime = 0.0f;
        t.m_hop = false;
        const int d = TechSports[t.m_pad->roll( static_cast<int>( std::size( TechSports ) ) )].m_discipline;
        m_settings.m_discipline = d;
        if ( d != D_JUMP ) placeChoice() = t.m_pad->roll( techPlaces( d ) );
        else m_settings.m_hill = t.m_pad->roll( techPlaces( d ) );
        chooseSport( d );
        if ( d == D_JUMP )
        {
            m_jumpFormat = t.m_pad->roll( 4 );
            m_settings.m_places[D_NORDIC] = t.m_pad->roll( 3 ) == 0 ? 1 : 0;
        }
        openPage( PAGE_SPORT );
    }
    if ( !t.m_escaping && ( t.m_still > 30.0f || t.m_sinceProbe > 40.0f ) )
    {
        // A way-out test: the player who only wants to the main menu takes over.
        t.m_escaping = true;
        t.m_escapeTime = 0.0f;
        t.m_pad->release();
    }
    if ( t.m_escaping )
    {
        t.m_escapeTime += dt;
        EscapeViewS view;
        view.m_ceremony = m_ceremony != nullptr;
        view.m_paused = m_paused;
        view.m_pauseItem = m_pauseItem;
        view.m_inGame = m_state != StateE::TITLE;
        view.m_overlay = m_menuPage != PAGE_HOME || m_ghostPage || m_placePick || m_tutorOffer >= 0 || m_keyWait >= 0 || m_padWait >= 0 || m_careerScreen != 0;
        view.m_signature = sig;
        in = t.m_pad->escape( view, dt );
        // The key and the gamepad bindings' pages wait for a real key or button, which the fuzz pad has none of; Escape
        // (or the d-pad) cancels them for a player, the way out does it here.
        if ( m_keyWait >= 0 ) m_keyWait = -1;
        if ( m_padWait >= 0 ) m_padWait = -1;
        if ( techAtHome() )
        {
            ++t.m_probes;
            t.m_escaping = false;
            t.m_hop = true;
            t.m_sinceProbe = 0.0f;
            t.m_still = 0.0f;
        }
        else if ( t.m_escapeTime > ( std::getenv( "COLDGOLD_FUZZ_ESCAPE" ) ? static_cast<float>( std::atof( std::getenv( "COLDGOLD_FUZZ_ESCAPE" ) ) ) : 40.0f ) )
        {
            ++t.m_softlocks;
            ++t.m_findings;
            std::printf( "FUZZ seed %u SOFTLOCK at %.0f s: state %d, discipline %d, place %d, menu page %d, paused %d, ceremony %d, overlay %d/%d, "
                         "career screen %d\n",
                         m_launch.m_fuzzSeed, t.m_clock, static_cast<int>( m_state ), m_settings.m_discipline,
                         m_settings.place( m_settings.m_discipline ), m_menuPage, m_paused ? 1 : 0, m_ceremony ? 1 : 0, m_placePick ? 1 : 0,
                         m_tutorOffer, m_careerScreen );
            std::fflush( stdout );
            techToTitle();   // goes on from the menu
            t.m_escaping = false;
            t.m_sinceProbe = 0.0f;
            t.m_still = 0.0f;
        }
    }
    else
        in = t.m_pad->next( dt );
    if ( t.m_clock >= m_launch.m_fuzz ) m_quit = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// The sweep

void Game::techSweep( float dt )
{
    (void)dt;
    TechS &t = *m_tech;
    if ( t.m_job >= t.m_jobs.size() )
    {
        std::printf( "SWEEP done: %d pictures\n", t.m_pictures );
        std::fflush( stdout );
        m_quit = true;
        return;
    }
    const SweepJobS &j = t.m_jobs[t.m_job];
    if ( t.m_jobFrame >= 0 ) return;
    // A new job: the language, the window, then the menu or the run.
    techToTitle();
    setLanguage( static_cast<LangE>( j.m_language ) );
    if ( GetScreenWidth() != j.m_width || GetScreenHeight() != j.m_height ) SetWindowSize( j.m_width, j.m_height );
    t.m_jobFrame = 0;
    t.m_finishFrame = -1;
    t.m_gotStart = false;
    t.m_gotInrun = false;
    t.m_gotLanding = false;
    t.m_ringEvery = sweepRate();
    t.m_hasLast = false;
    for ( auto &r : t.m_ring ) UnloadImage( r.second );
    t.m_ring.clear();
    if ( j.m_menu )
    {
        m_settings.m_discipline = j.m_discipline;
        chooseSport( j.m_discipline );
        openPage( j.m_page );
        if ( j.m_overlay == 1 )
        {
            // The place chooser, whatever the number of places.
            m_placePick = true;
            m_placeCursor = 0;
            m_placeScroll = 0;
        }
        if ( j.m_overlay == 2 ) m_tutorOffer = 0;
    }
    else
        techStart( j.m_discipline, j.m_place );
}

void Game::techInput( InputS &in, float dt )
{
    if ( !m_tech ) return;
    TechS &t = *m_tech;
    if ( !t.m_begun )
    {
        t.m_begun = true;
        t.m_wallStart = GetTime();
    }
    ++t.m_frames;
    if ( m_launch.m_soak > 0.0f )
    {
        t.m_clock += dt;
        t.m_intervals.push_back( GetFrameTime() );
        in = InputS{};
        techSoak( dt );
        if ( t.m_clock >= m_launch.m_soak * 60.0f && t.m_idleWait < 0 ) m_quit = true;
    }
    else if ( m_launch.m_fuzz > 0.0f )
        techFuzz( in, dt );
    else if ( !m_launch.m_sweep.empty() )
    {
        t.m_clock += dt;
        in = InputS{};
        techSweep( dt );
    }
}

void Game::techAfter()
{
    if ( !m_tech ) return;
    TechS &t = *m_tech;
    // The bad numbers: the camera of the sport and the jumper's place.
    if ( m_launch.m_fuzz > 0.0f && m_state == StateE::SPORT && m_sport )
    {
        Camera3D *cam = m_sport->camera();
        if ( cam && !finiteCamera( *cam ) )
        {
            ++t.m_nans;
            ++t.m_findings;
            std::printf( "FUZZ seed %u NAN in the camera of discipline %d, place %d at %.0f s\n", m_launch.m_fuzzSeed, m_sportDiscipline,
                         m_settings.place( m_sportDiscipline ), t.m_clock );
            std::fflush( stdout );
            techToTitle();
        }
    }
    if ( m_launch.m_fuzz > 0.0f && ( m_state == StateE::GATE || m_state == StateE::JUMP ) )
    {
        const Vector2 p = m_jumper.position();
        if ( !std::isfinite( p.x ) || !std::isfinite( p.y ) )
        {
            ++t.m_nans;
            ++t.m_findings;
            std::printf( "FUZZ seed %u NAN in the jumper's place at %.0f s\n", m_launch.m_fuzzSeed, t.m_clock );
            std::fflush( stdout );
            techToTitle();
        }
    }
    // Quitting from the menu is not what the random player is here for: the program stays until the time is up.
    if ( m_launch.m_fuzz > 0.0f && m_quit && t.m_clock < m_launch.m_fuzz )
    {
        m_quit = false;
        ++t.m_quitTries;
    }
    if ( m_launch.m_fuzz > 0.0f && m_quit )
    {
        std::printf( "FUZZ seed %u done: %.0f s, %u frames, %d way-out tests, %d soft-locks, %d bad numbers, %d screens, %d sports started "
                     "(%zu disciplines), %d quit attempts\n",
                     m_launch.m_fuzzSeed, t.m_clock, t.m_frames, t.m_probes, t.m_softlocks, t.m_nans, static_cast<int>( t.m_screens.size() ),
                     t.m_sportsStarted, t.m_started.size(), t.m_quitTries );
        std::fflush( stdout );
        m_exitCode = t.m_findings > 0 ? 3 : 0;
    }
    if ( m_launch.m_soak > 0.0f && m_quit )
    {
        // The trend: the idle rows after the first pass (the caches fill in the first one).
        const size_t n = t.m_idle.size();
        const size_t from = std::min( n, std::size( TechSports ) );
        if ( n >= from + 3 )
        {
            auto slope = [&]( auto pick )
            {
                // Least squares over minutes: units per ten minutes.
                double       sx = 0, sy = 0, sxx = 0, sxy = 0;
                const double m = static_cast<double>( n - from );
                for ( size_t i = from; i < n; ++i )
                {
                    const double x = t.m_idle[i].m_minute, y = pick( t.m_idle[i] );
                    sx += x;
                    sy += y;
                    sxx += x * x;
                    sxy += x * y;
                }
                const double den = m * sxx - sx * sx;
                return den > 1e-9 ? ( m * sxy - sx * sy ) / den * 10.0 : 0.0;
            };
            std::printf( "SOAK trend after the first pass, per ten minutes: working set %+.1f MB, private %+.1f MB, textures %+.1f, buffers %+.1f, "
                         "vertex arrays %+.1f\n",
                         slope( []( const TechS::IdleRowS &r ) { return static_cast<double>( r.m_memory.m_workingMb ); } ),
                         slope( []( const TechS::IdleRowS &r ) { return static_cast<double>( r.m_memory.m_privateMb ); } ),
                         slope( []( const TechS::IdleRowS &r ) { return static_cast<double>( r.m_gl.m_textures ); } ),
                         slope( []( const TechS::IdleRowS &r ) { return static_cast<double>( r.m_gl.m_buffers ); } ),
                         slope( []( const TechS::IdleRowS &r ) { return static_cast<double>( r.m_gl.m_vertexArrays ); } ) );
        }
        const MemoryS now = processMemory();
        std::printf( "SOAK done: %zu segments in %.1f minutes, working set %.0f -> %.0f MB (peak %.0f), private %.0f -> %.0f MB\n",
                     static_cast<size_t>( std::max( t.m_segment + 1, 0 ) ), t.m_clock / 60.0f, t.m_firstMemory.m_workingMb, now.m_workingMb,
                     now.m_peakMb, t.m_firstMemory.m_privateMb, now.m_privateMb );
        std::fflush( stdout );
        if ( t.m_csv ) std::fclose( t.m_csv );
        t.m_csv = nullptr;
    }
    if ( m_launch.m_sweep.empty() || t.m_job >= t.m_jobs.size() || t.m_jobFrame < 0 ) return;

    // ---- The sweep's pictures
    const SweepJobS &j = t.m_jobs[t.m_job];
    const int        f = ++t.m_jobFrame;
    auto             save = [&]( Image img, const char *part )
    {
        const std::string path = m_launch.m_sweep + "/" + j.m_name + ( j.m_menu ? "" : std::string( "_" ) + part ) + ".png";
        ExportImage( img, path.c_str() );
        ++t.m_pictures;
    };
    auto next = [&]()
    {
        for ( auto &r : t.m_ring ) UnloadImage( r.second );
        t.m_ring.clear();
        if ( t.m_hasLast ) UnloadImage( t.m_last );
        t.m_hasLast = false;
        ++t.m_job;
        t.m_jobFrame = -1;
    };
    if ( j.m_menu )
    {
        if ( f == 60 )
        {
            Image img = grabScreen();
            save( img, "" );
            UnloadImage( img );
            next();
        }
        return;
    }
    const int     rate = sweepRate();
    const int     StartAt = rate * 5 / 2;   // 2.5 s into the run: the broadcast's slate is gone, the field is on its way
    const bool    jump = j.m_discipline == D_JUMP;
    const bool    ended = jump ? m_state == StateE::RESULT : ( m_state == StateE::TITLE || ( m_sport && ( m_sport->finished() || m_sport->done() ) ) );
    if ( ended && t.m_finishFrame < 0 && f > StartAt ) t.m_finishFrame = f;
    if ( !t.m_gotStart && f == StartAt )
    {
        t.m_gotStart = true;
        if ( j.m_start )
        {
            Image img = grabScreen();
            save( img, "start" );
            UnloadImage( img );
        }
    }
    if ( jump && m_state == StateE::JUMP )
    {
        // Ski jumping: down the inrun from behind the jumper (as the player sees the track), and the landing hill from
        // the camera beside it.
        if ( !t.m_gotInrun && m_jumper.phase() == PhaseE::INRUN && m_jumper.phaseTime() > 1.5f )
        {
            t.m_gotInrun = true;
            Image img = grabScreen();
            save( img, "inrun" );
            UnloadImage( img );
        }
        if ( !t.m_gotLanding && m_jumper.phase() == PhaseE::OUTRUN && m_jumper.phaseTime() > 0.8f )
        {
            t.m_gotLanding = true;
            Image img = grabScreen();
            save( img, "landing" );
            UnloadImage( img );
        }
    }
    const bool running = f > StartAt && t.m_finishFrame < 0 && m_state != StateE::TITLE;
    if ( running && f % ( rate / 2 ) == 0 )
    {
        // A candidate for the middle picture; when the ring is full every second one goes and the spacing doubles.
        if ( f % t.m_ringEvery == 0 )
        {
            if ( t.m_ring.size() >= 24 )
            {
                std::vector<std::pair<int, Image>> kept;
                for ( size_t i = 0; i < t.m_ring.size(); ++i )
                    if ( i % 2 == 0 )
                        kept.push_back( t.m_ring[i] );
                    else
                        UnloadImage( t.m_ring[i].second );
                t.m_ring = kept;
                t.m_ringEvery *= 2;
            }
            if ( f % t.m_ringEvery == 0 ) t.m_ring.push_back( { f, grabScreen() } );
        }
        // The last picture before the end, for the finish when the menu comes before it can be taken.
        if ( t.m_hasLast ) UnloadImage( t.m_last );
        t.m_last = grabScreen();
        t.m_hasLast = true;
    }
    const int     FinishDelay = rate * 3 / 2;   // a second and a half after the line: the result board stands
    const bool    timeout = f > rate * 60 * 12;
    if ( ( t.m_finishFrame >= 0 && f == t.m_finishFrame + FinishDelay ) || timeout )
    {
        if ( timeout ) std::printf( "SWEEP %s: the run did not finish in twelve minutes\n", j.m_name.c_str() );
        if ( j.m_mid && !t.m_ring.empty() )
        {
            const int target = ( StartAt + ( t.m_finishFrame >= 0 ? t.m_finishFrame : f ) ) / 2;
            size_t    best = 0;
            for ( size_t i = 0; i < t.m_ring.size(); ++i )
                if ( std::abs( t.m_ring[i].first - target ) < std::abs( t.m_ring[best].first - target ) ) best = i;
            save( t.m_ring[best].second, "mid" );
        }
        else if ( j.m_mid )
        {
            Image img = grabScreen();
            save( img, "mid" );
            UnloadImage( img );
        }
        if ( j.m_finish )
        {
            if ( m_state != StateE::TITLE )
            {
                Image img = grabScreen();
                save( img, "finish" );
                UnloadImage( img );
            }
            else if ( t.m_hasLast )
                save( t.m_last, "finish" );
        }
        next();
    }
}

}   // namespace coldgold
