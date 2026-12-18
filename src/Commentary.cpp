/**
 * @file Commentary.cpp
 * @brief The announcer's calls composed from spoken parts, the commentator's reactions, the music of the scenes.
 *
 * The announcer is the stadium's voice: start numbers, the start, split times, results and places, bests, rounds,
 * the medals. The commentator is the television's: one short reaction now and then. She waits nine seconds after
 * a reaction before the next ordinary one (three and a half after a key moment: a fall, a telemark), says at most
 * six lines a minute, never the same line twice in a row and never one of the last two of a group, and a live
 * reaction is left out when anything else is being said. The loudspeakers' music at a venue plays between the
 * runs: it begins after the result's calls, steps back under every voice and goes when the next run starts.
 *
 * @author Rene Weller
 */
#include "Commentary.h"

#include "Soundtrack.h"
#include "Config.h"
#include "Highlights.h"
#include "Race.h"
#include "Ui.h"
#include "Lang.h"
#include "Renderer.h"
#include "Sport.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace coldgold
{

namespace
{

/// The commentator's groups, in ReactE's order: the files are <group>_1.ogg, <group>_2.ogg ...
const char *const Groups[] = { "tv_great",    "tv_good",      "tv_close",   "tv_bad",      "tv_fast",     "tv_air",
                               "tv_start",    "tv_fall",      "tv_telemark", "tv_takeoff", "tv_lead",     "tv_miss",
                               "tv_clean",    "tv_overtake",  "tv_photo",   "tv_gate",     "tv_out",      "cu_good",
                               "cu_takeout",  "cu_double",    "cu_house",   "cu_button",   "cu_guard",    "cu_light",
                               "cu_heavy",    "cu_steal",     "cu_sweep",   "cu_lastend",  "es_daube",    "es_hit",
                               "es_daubemove", "es_good",     "es_short",   "es_long",     "es_kehre",    "es_lies" };
static_assert( sizeof( Groups ) / sizeof( Groups[0] ) == static_cast<size_t>( ReactE::COUNT ), "a name per group" );

/// The loudspeakers' music by VenueE.
const char *const VenueCues[] = { "pa_stadium", "pa_brass", "pa_night" };

/// The nations the announcer can name (src/Nations.cpp, tools/make_voices.py).
const char *const Nations[] = { "GER", "AUT", "SLO", "ITA", "FRA", "NOR", "FIN", "SWE", "JPN", "SUI", "POL", "CZE", "USA", "CAN" };

constexpr float GenericCooldown = 9.0f;   ///< seconds between two ordinary reactions
constexpr float KeyCooldown = 3.5f;       ///< ... after a key moment
constexpr int   PerMinute = 6;            ///< the commentator's lines a minute at most (key moments two more)

/**
 * @param[in] code  three letters ("" the players)
 * @return the nation's file name part, "" when the announcer cannot name it
 */
std::string nationKey( const std::string &code )
{
    const std::string c = code.empty() ? "GER" : code;
    for ( const char *n : Nations )
        if ( c == n ) return c;
    return "";
}

/**
 * @brief A number as a part ("n138"); nothing outside 0..300.
 * @param[in,out] p  the parts
 * @param[in]     n  the number
 */
void number( std::vector<std::string> &p, int n )
{
    if ( n >= 0 && n <= 300 ) p.push_back( "n" + std::to_string( n ) );
}

/**
 * @brief A time: "eine Minute zweiundfünfzig Komma drei vier", under a minute "... Sekunden".
 * @param[in,out] p        the parts
 * @param[in]     seconds  the time
 */
void timeParts( std::vector<std::string> &p, float seconds )
{
    const long cs = std::lround( std::max( 0.0f, seconds ) * 100.0f );
    const int  m = static_cast<int>( cs / 6000 ), s = static_cast<int>( cs % 6000 / 100 ), h = static_cast<int>( cs % 100 );
    if ( m > 300 ) return;
    if ( m == 1 )
        p.push_back( "pa_minute" );
    else if ( m > 1 )
    {
        number( p, m );
        p.push_back( "pa_minutes" );
    }
    number( p, s );
    p.push_back( "pa_point" );
    number( p, h / 10 );
    number( p, h % 10 );
    if ( m == 0 ) p.push_back( "pa_seconds" );
}

/**
 * @brief A distance to the half metre: "hundertachtunddreißig Komma fünf Meter".
 * @param[in,out] p       the parts
 * @param[in]     metres  the distance
 */
void distanceParts( std::vector<std::string> &p, float metres )
{
    const long half = std::lround( std::max( 0.0f, metres ) * 2.0f );
    if ( half / 2 > 300 ) return;
    number( p, static_cast<int>( half / 2 ) );
    if ( half % 2 )
    {
        p.push_back( "pa_point" );
        number( p, 5 );
    }
    p.push_back( "pa_metres" );
}

/**
 * @brief Points to the tenth: "hundertzwölf Komma vier Punkte".
 * @param[in,out] p       the parts
 * @param[in]     points  the points
 */
void pointsParts( std::vector<std::string> &p, float points )
{
    const long t = std::lround( std::max( 0.0f, points ) * 10.0f );
    if ( t / 10 > 300 ) return;
    number( p, static_cast<int>( t / 10 ) );
    if ( t % 10 )
    {
        p.push_back( "pa_point" );
        number( p, static_cast<int>( t % 10 ) );
    }
    p.push_back( "pa_points" );
}

}   // namespace

void Commentary::init( bool device )
{
    if ( device ) soundtrack().init( true );
}

void Commentary::shutdown()
{
    soundtrack().shutdown();
}

bool Commentary::hasMusic()
{
    static const bool there = FileExists( ( assetsDir() + "/music/title.ogg" ).c_str() );
    return there;
}

float Commentary::uniform()
{
    m_seed ^= m_seed << 13;
    m_seed ^= m_seed >> 17;
    m_seed ^= m_seed << 5;
    return static_cast<float>( m_seed % 100000u ) / 100000.0f;
}

void Commentary::countGroups()
{
    m_lang = static_cast<int>( language() );
    for ( int k = 0; k < static_cast<int>( ReactE::COUNT ); ++k )
    {
        int n = 0;
        while ( n < 40 && Soundtrack::hasVoice( std::string( Groups[k] ) + "_" + std::to_string( n + 1 ) ) ) ++n;
        m_groups[k] = n;
        m_last[k][0] = m_last[k][1] = 0;
    }
}

void Commentary::frame( SceneE scene, const SettingsS &settings, bool demo, Audio &audio, float dt )
{
    m_time += dt;
    Soundtrack &b = soundtrack();
    if ( !b.ready() )
    {
        if ( m_time > m_subtitleUntil ) m_subtitle.clear();
        return;
    }
    b.update();
    m_voices = settings.m_commentary;
    m_music = settings.m_music && !demo;
    // The anthem a little louder than the other pieces: it is the ceremony's moment.
    const float lift = scene == SceneE::CEREMONY ? 1.6f : 1.0f;
    b.setLevels( settings.m_volume, std::min( 1.0f, settings.m_musicVolume * lift ), settings.m_commentary ? settings.m_voiceVolume : 0.0f );
    // As on television: the crowd and the wind 4 dB down while a voice speaks, 5 dB in the ceremony (the anthem).
    const bool  speaking = m_voices && b.speaking();
    const float want = ( speaking ? 0.62f : 1.0f ) * ( scene == SceneE::CEREMONY && m_music ? 0.56f : 1.0f );
    m_synthDuck += ( want - m_synthDuck ) * std::min( 1.0f, dt / ( want < m_synthDuck ? 0.15f : 0.8f ) );
    audio.setVolume( settings.m_volume * m_synthDuck );
    const int fanfares = audio.fanfares();
    if ( m_fanfares >= 0 && fanfares != m_fanfares ) b.duck( 3.6f );   // a fanfare: the music steps back
    m_fanfares = fanfares;
    if ( static_cast<int>( language() ) != m_lang ) countGroups();
    if ( scene != m_scene )
    {
        if ( scene == SceneE::MENU ) m_gamesSeen = -1;   // the next games or season begin anew
        m_scene = scene;
    }
    // The scene's music; at a venue the loudspeakers' between the runs, once the calls are over (and then on under
    // the next ones until a run starts).
    std::string       cue;
    const std::string pa = VenueCues[static_cast<int>( m_venue )];
    switch ( scene )
    {
    case SceneE::MENU: cue = "title"; break;
    case SceneE::GAMES: cue = "games"; break;
    case SceneE::CEREMONY: cue = "ceremony"; break;
    case SceneE::EVENT:
        if ( m_between && ( b.cue() == pa || ( m_time >= m_betweenAt && b.quietFor() > 0.8f ) ) ) cue = pa;
        break;
    }
    // The dynamic score: the venue's music stays under a run, nearly silent at the start (the held breath), building
    // with the run and with what happens in it; calm between runs, up and bright after a win.
    if ( scene == SceneE::EVENT )
    {
        float level = 1.0f;
        if ( m_between )
            level = m_winner ? 0.95f : 0.55f;
        else
        {
            const float run = std::max( 0.0f, m_time - m_runAt );
            level = 0.14f + 0.50f * smooth01( run / 30.0f ) + 0.30f * m_bump;
            // The race's own build (tense, driving, whole bars) under the run where it has been made; else the venue's loop.
            if ( cue.empty() && m_runAt > 0.0f ) cue = Soundtrack::hasMusic( "race_build" ) ? std::string( "race_build" ) : pa;
        }
        // A skater's programme: its own music, full.
        if ( !m_programme.empty() )
        {
            cue = m_programme;
            level = 1.0f;
        }
        b.setIntensity( level );
        m_bump = std::max( 0.0f, m_bump - dt * 0.06f );
    }
    else
        b.setIntensity( 1.0f );
    if ( m_sting )
    {
        m_sting = false;
        audio.sting();
    }
    if ( !m_music ) cue.clear();
    b.music( cue );
    // The subtitle: the words of the line the voices are speaking this moment.
    m_subtitle.clear();
    if ( const unsigned now = b.speakingSerial() )
        for ( const auto &said : m_said )
            if ( said.first == now ) m_subtitle = said.second;
}

void Commentary::enter( int discipline, int weather, int place )
{
    VenueE v = VenueE::STADIUM;
    if ( discipline == D_EISSTOCK || ( discipline == D_CURLING && place == 1 ) )
        v = VenueE::BRASS;
    else if ( discipline == D_SKICROSS || discipline == D_SNOWBOARDCROSS || weather == W_NIGHT )
        v = VenueE::NIGHT;
    venue( v );
    between( true );
    m_betweenAt = m_time;
}

void Commentary::venue( VenueE venue )
{
    m_venue = venue;
    if ( m_music ) soundtrack().prefetch( VenueCues[static_cast<int>( venue )] );
}

void Commentary::between( bool on )
{
    if ( on && !m_between ) m_betweenAt = m_time + 1.0f;
    m_between = on;
}

bool Commentary::say( const std::vector<std::string> &parts, bool tv, float maxWait, bool droppable, float delay )
{
    if ( parts.empty() ) return false;
    if ( m_logging )
    {
        char at[24];
        std::snprintf( at, sizeof( at ), "%6.1f ", m_time );
        std::string l = std::string( at ) + ( tv ? "TV:" : "PA:" );
        for ( const std::string &p : parts ) l += " " + ( p.empty() ? std::string( "," ) : p );
        m_log.push_back( l + "   => " + subtitleOf( parts ) );
    }
    if ( !m_voices ) return false;
    if ( !soundtrack().ready() )
    {
        // A silent run that logs the lines: they count as said, and their subtitle stands for as long as they would take.
        if ( m_logging )
        {
            m_subtitle = subtitleOf( parts );
            m_subtitleUntil = m_time + 1.0f + 0.07f * static_cast<float>( m_subtitle.size() );
        }
        return m_logging;
    }
    LineS line;
    line.m_parts = parts;
    line.m_speaker = tv ? SpeakerE::TV : SpeakerE::PA;
    line.m_maxWait = maxWait;
    line.m_droppable = droppable;
    line.m_delay = delay;
    line.m_serial = ++m_serial;
    if ( !soundtrack().say( line ) ) return false;
    m_said.emplace_back( line.m_serial, subtitleOf( parts ) );
    if ( m_said.size() > 12 ) m_said.pop_front();
    return true;
}

std::string Commentary::subtitleOf( const std::vector<std::string> &parts )
{
    if ( m_textsLang != static_cast<int>( language() ) )
    {
        m_texts.clear();
        m_textsLang = static_cast<int>( language() );
        const std::string path = assetsDir() + "/voice/" + ( language() == LangE::EN ? "en/" : "de/" ) + "subtitles.txt";
        if ( char *data = LoadFileText( path.c_str() ) )
        {
            std::istringstream in( data );
            for ( std::string row; std::getline( in, row ); )
            {
                const size_t tab = row.find( '\t' );
                if ( tab != std::string::npos ) m_texts[row.substr( 0, tab )] = row.substr( tab + 1 );
            }
            UnloadFileText( data );
        }
    }
    // The parts of a call run together ("fünfzig Komma acht sieben Sekunden"); a pause is a comma.
    std::string out;
    bool        pause = false;
    for ( const std::string &p : parts )
    {
        if ( p.empty() )
        {
            pause = !out.empty();
            continue;
        }
        const auto it = m_texts.find( p );
        if ( it == m_texts.end() ) continue;
        if ( !out.empty() ) out += pause ? ", " : " ";
        out += it->second;
        pause = false;
    }
    return out;
}

void Commentary::startNumber( int bib, const std::string &nation )
{
    // The same start number again within a few seconds (a sport setting its start up anew) is not said twice.
    if ( bib == m_bib && m_time - m_bibAt < 8.0f ) return;
    m_bib = bib;
    m_bibAt = m_time;
    std::vector<std::string> p;
    if ( bib > 0 && bib <= 300 )
    {
        p.push_back( "pa_bib" );
        number( p, bib );
    }
    const std::string code = nationKey( nation );
    if ( !code.empty() )
    {
        if ( !p.empty() ) p.push_back( "" );
        p.push_back( "nat_" + code );
    }
    say( p, false, 4.0f );
}

void Commentary::go( GoE kind )
{
    if ( kind != GoE::MARKS ) between( false );   // "to the start" leaves the music on, ducked under the call
    if ( kind != GoE::MARKS )
    {
        m_runAt = m_time;   // the score begins to build
        m_winner = false;
        m_bump = 0.0f;
    }
    if ( kind != GoE::MARKS && kind != GoE::SET )
    {
        m_goAt = m_time;
        m_position = -1;
        m_lap = -1;
    }
    switch ( kind )
    {
    case GoE::COURSE: say( { "pa_achtung", "", "pa_abfahrt" }, false, 1.0f ); break;
    case GoE::TRACK: say( { "pa_bahnfrei" }, false, 1.0f ); break;
    case GoE::LIGHT: say( { "pa_green" }, false, 1.0f ); break;
    case GoE::MARKS: say( { "pa_marks" }, false, 1.5f ); break;
    case GoE::SET: say( { "pa_ready" }, false, 0.5f ); break;
    case GoE::QUIET: break;
    }
}

void Commentary::split( float delta )
{
    const long cs = std::lround( std::fabs( delta ) * 100.0f );
    if ( cs == 0 || cs >= 30000 ) return;
    std::vector<std::string> p = { "pa_split" };
    if ( cs < 100 )
    {
        number( p, static_cast<int>( cs ) );
        p.push_back( "pa_hundredths" );
    }
    else
    {
        number( p, static_cast<int>( cs / 100 ) );
        p.push_back( "pa_point" );
        number( p, static_cast<int>( cs % 100 / 10 ) );
        number( p, static_cast<int>( cs % 10 ) );
        p.push_back( "pa_seconds" );
    }
    p.push_back( delta < 0.0f ? "pa_ahead" : "pa_behind" );
    say( p, false, 1.5f );
}

void Commentary::finish( float value, UnitE unit, int place, int field, BestE best, float behind )
{
    std::vector<std::string> p;
    switch ( unit )
    {
    case UnitE::TIME: timeParts( p, value ); break;
    case UnitE::METRES: distanceParts( p, value ); break;
    case UnitE::POINTS: pointsParts( p, value ); break;
    case UnitE::NONE: break;
    }
    const bool placed = place >= 1 && place <= 30;
    // The highlight reel keeps the moment (a record, else a win) with its figure.
    {
        const std::string text = unit == UnitE::TIME     ? raceClock( value )
                                 : unit == UnitE::METRES ? number( value, 1 ) + " m"
                                 : unit == UnitE::POINTS ? number( value, 1 ) + L( " P.", " pts" )
                                                         : std::string();
        if ( best != BestE::NONE )
            highlights().note( HighlightE::RECORD, text );
        else if ( placed && place == 1 )
            highlights().note( HighlightE::WIN, text );
        // A competition's recap: its best jump or score; of a race the time over the line (each later one counts more
        // than the one before: the last run's total is the race's).
        static float stamp = 0.0f;
        if ( unit == UnitE::METRES )
            highlights().noteEvent( HighlightE::BEST, L( "Weitester Sprung", "Longest jump" ), text, value );
        else if ( unit == UnitE::POINTS )
            highlights().noteEvent( HighlightE::BEST, L( "Beste Wertung", "Best score" ), text, value );
        else if ( unit == UnitE::TIME )
            highlights().noteEvent( HighlightE::BEST, L( "Im Ziel", "Over the line" ), text, stamp += 1.0f );
    }
    m_winner = placed && place == 1;
    if ( placed )
    {
        if ( !p.empty() ) p.push_back( "" );
        p.push_back( "place_" + std::to_string( place ) );
    }
    say( p, false, 5.0f );
    this->best( best );
    // The announcer has said the place: the commentator's verdict on first place is praise, not "Platz eins" again.
    if ( placed && place == 1 )
        tv( ReactE::GREAT, 0.9f, false, 7.0f );
    else
        verdict( place, field, behind );
    between( true );
}

void Commentary::raceStart( const Race &race, int human )
{
    const int me = race.racerOf( human );
    if ( me < 0 || me >= static_cast<int>( race.field().size() ) ) return;
    const int done = race.done( me );
    if ( done > 0 ) run( done + 1 );
    startNumber( me + 1, race.field()[me].m_nation );
}

void Commentary::raceFinish( const Race &race, int human, BestE best )
{
    const int me = race.racerOf( human );
    if ( me < 0 || me >= static_cast<int>( race.field().size() ) ) return;
    const float total = race.total( me );
    const int   place = race.place( human );
    if ( total <= 0.0f || place <= 0 )
    {
        react( ReactE::OUT );
        between( true );
        return;
    }
    const float leader = race.leaderAfter( std::max( 0, race.done( me ) - 1 ) );
    finish( total, UnitE::TIME, place, static_cast<int>( race.field().size() ), best, leader > 0.0f && place > 1 ? total - leader : -1.0f );
}

void Commentary::place( int place )
{
    if ( place >= 1 && place <= 30 ) say( { "place_" + std::to_string( place ) }, false, 3.0f );
}

void Commentary::best( BestE kind )
{
    static const char *const keys[] = { "", "pa_newbest", "pa_bestdistance", "pa_bestscore", "pa_hillrecord", "pa_trackrecord", "pa_courserecord" };
    if ( kind != BestE::NONE ) say( { keys[static_cast<int>( kind )] }, false, 7.0f );
}

void Commentary::round( RoundE kind )
{
    static const char *const keys[] = { "pa_eighth", "pa_quarter", "pa_semi", "pa_smallfinal", "pa_final", "pa_lastlap" };
    say( { keys[static_cast<int>( kind )] }, false, kind == RoundE::LAST_LAP ? 2.0f : 4.0f );
}

void Commentary::run( int n )
{
    std::vector<std::string> p = { "pa_run" };
    number( p, n );
    if ( n > 0 ) say( p, false, 4.0f );
}

void Commentary::end( int n, bool kehre, int points )
{
    std::vector<std::string> p = { kehre ? "pa_kehre" : "pa_end" };
    number( p, n );
    if ( points == 1 )
    {
        p.push_back( "" );
        p.push_back( "pa_point1" );
    }
    else if ( points > 1 && points <= 300 )
    {
        p.push_back( "" );
        number( p, points );
        p.push_back( "pa_points" );
    }
    if ( n > 0 ) say( p, false, 5.0f );
}

void Commentary::react( ReactE kind, float chance )
{
    // A live moment: an ordinary reaction only when nothing else is said; a key moment may wait a little.
    const bool key = kind >= ReactE::FALL;
    // Moments for the highlight reel (the picture of this frame is kept).
    if ( kind == ReactE::PHOTO ) highlights().note( HighlightE::PHOTO, "" );
    if ( kind == ReactE::TAKEOFF ) highlights().note( HighlightE::PERFECT, "", L( "Perfekter Absprung", "Perfect take-off" ) );
    if ( kind == ReactE::CLEAN ) highlights().note( HighlightE::PERFECT, "", L( "Alle f\xC3\xBC" "nf getroffen", "Five for five" ) );
    if ( kind == ReactE::FAST ) highlights().note( HighlightE::FAST, "" );
    // What lifts the score: a swell for a fast stretch, a flight, a pass, a close finish; a stab for a photo finish.
    if ( kind == ReactE::FAST || kind == ReactE::AIR || kind == ReactE::OVERTAKE || kind == ReactE::CLOSE || kind == ReactE::LEAD )
        m_bump = std::min( 1.0f, m_bump + 0.3f );
    if ( kind == ReactE::PHOTO ) m_sting = true;
    tv( kind, chance, !key, key ? 2.0f : 1.0f );
}

void Commentary::verdict( int place, int field, float behind )
{
    if ( place <= 0 ) return;
    if ( place == 1 )
        tv( ReactE::LEAD, 0.9f, false, 7.0f );
    else if ( behind >= 0.0f && behind < 0.1f )
        tv( ReactE::CLOSE, 0.9f, false, 7.0f );
    else if ( place <= 3 )
        tv( ReactE::GREAT, 0.8f, false, 7.0f );
    else if ( field > 0 && place <= ( field + 1 ) / 2 )
        tv( ReactE::GOOD, 0.6f, false, 7.0f );
    else
        tv( ReactE::BAD, 0.6f, false, 7.0f );
}

void Commentary::lap( int lap, int laps )
{
    if ( lap != m_lap && lap == laps - 1 && laps > 1 ) round( RoundE::LAST_LAP );
    m_lap = lap;
}

void Commentary::position( int pos )
{
    if ( pos >= 0 && m_position >= 0 && pos < m_position && m_time - m_goAt > 3.0f )
        react( pos == 0 ? ReactE::LEAD : ReactE::OVERTAKE, pos == 0 ? 0.8f : 0.6f );
    m_position = pos;
}

void Commentary::duel( bool won, float margin )
{
    if ( margin >= 0.0f && margin < 0.1f )
        tv( ReactE::CLOSE, 0.9f, false, 7.0f );
    else
        tv( won ? ReactE::GREAT : ReactE::BAD, 0.8f, false, 7.0f );
    between( true );
}

void Commentary::tv( ReactE kind, float chance, bool droppable, float maxWait )
{
    if ( !m_voices || ( !soundtrack().ready() && !m_logging ) || uniform() > chance ) return;
    const int  k = static_cast<int>( kind );
    const bool key = kind >= ReactE::FALL;
    if ( m_time - m_tvAt < ( key ? KeyCooldown : GenericCooldown ) ) return;
    m_tvTimes.erase( std::remove_if( m_tvTimes.begin(), m_tvTimes.end(), [this]( float t ) { return m_time - t > 60.0f; } ),
                     m_tvTimes.end() );
    if ( static_cast<int>( m_tvTimes.size() ) >= ( key ? PerMinute + 2 : PerMinute ) || soundtrack().pending() >= 3 ) return;
    if ( m_lang != static_cast<int>( language() ) ) countGroups();
    const int n = m_groups[k];
    if ( n <= 0 ) return;
    // Neither of the group's last two picks (as far as the group allows) nor the last line said.
    int pick = 0;
    for ( int tries = 0; tries < 16 && pick == 0; ++tries )
    {
        const int c = 1 + std::min( n - 1, static_cast<int>( uniform() * static_cast<float>( n ) ) );
        if ( ( n > 2 && ( c == m_last[k][0] || c == m_last[k][1] ) ) || ( n == 2 && c == m_last[k][0] ) ) continue;
        pick = c;
    }
    const std::string line = std::string( Groups[k] ) + "_" + std::to_string( pick );
    if ( pick == 0 || line == m_lastTv ) return;
    if ( !say( { line }, true, maxWait, droppable ) ) return;
    m_last[k][1] = m_last[k][0];
    m_last[k][0] = pick;
    m_lastTv = line;
    m_tvAt = m_time;
    m_tvTimes.push_back( m_time );
}

void Commentary::openingMusic()
{
    if ( m_music && soundtrack().ready() && Soundtrack::hasMusic( "opening" ) ) soundtrack().jingle( "opening" );
}

void Commentary::competitionOver( const PodiumS &podium )
{
    int best = 0;
    for ( int k = 0; k < podium.m_count && best == 0; ++k )
        if ( podium.m_human[k] >= 0 ) best = k + 1;
    if ( m_music && soundtrack().ready() )
    {
        if ( best == 2 || best == 3 )
            soundtrack().jingle( "jingle_podium" );
        else if ( best == 0 )
            soundtrack().jingle( "jingle_results" );
        else if ( Soundtrack::hasMusic( "winner" ) )
            soundtrack().jingle( "winner" );   // the player's win: the winner's theme (the synthesised fanfare plays too)
    }
    m_winner = best == 1;
    if ( best == 1 ) tv( ReactE::GREAT, 1.0f, false, 6.0f );   // the fanfare plays (Game)
    between( true );
    m_betweenAt = m_time + 5.0f;   // after the jingle
}

void Commentary::ceremony( const PodiumS &podium )
{
    static const char *const medals[3] = { "gold_", "silver_", "bronze_" };
    say( { "pa_ceremony" }, false, 6.0f, false, 1.4f );
    for ( int k = std::min( podium.m_count, 3 ) - 1; k >= 0; --k )
    {
        const std::string code = nationKey( podium.m_nation[k] );
        if ( !code.empty() ) say( { medals[k] + code }, false, 12.0f );
    }
}

void Commentary::games( int stage, int count, bool season, int next, const PodiumS *last )
{
    static const char *const medals[3] = { "gold_", "silver_", "bronze_" };
    if ( stage == m_gamesSeen ) return;
    m_gamesSeen = stage;
    if ( stage == 0 )
    {
        say( { season ? "pa_season" : "pa_welcome" }, false, 6.0f, false, 0.4f );
        if ( !season ) say( { "pa_open" }, false, 9.0f );
    }
    else if ( last && !season )
        for ( int k = 0; k < std::min( last->m_count, 3 ); ++k )
        {
            const std::string code = nationKey( last->m_nation[k] );
            if ( last->m_human[k] >= 0 && !code.empty() ) say( { medals[k] + code }, false, 8.0f, false, 0.4f );
        }
    if ( next >= 0 && stage < count && Soundtrack::hasVoice( "disc_" + std::to_string( next ) ) )
        say( { "pa_next", "disc_" + std::to_string( next ) }, false, 12.0f );
    else if ( stage >= count && count > 0 && !season )
        say( { "pa_gamesend" }, false, 12.0f );
}

Commentary &commentary()
{
    static Commentary c;
    return c;
}

}   // namespace coldgold
