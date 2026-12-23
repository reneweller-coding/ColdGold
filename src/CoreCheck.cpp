/**
 * @file CoreCheck.cpp
 * @brief The checks of the shared framework (--sim --check --suite core): the timing cue's windows and verdicts, the
 *        tutorial's state machine, the assists, the settings' new keys and their backup, the speed-feel helper, the photo
 *        finish, the nations (every one of the fields a flag and a suit of its own, Korea and China among them).
 * @author Rene Weller
 */
#include "Athletes.h"
#include "Boards.h"
#include "Career.h"
#include "Config.h"
#include "CrashLog.h"
#include "Cue.h"
#include "Game.h"
#include "Input.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "PhotoFinish.h"
#include "SafeFile.h"
#include "SlalomSkier.h"
#include "SpeedFeel.h"
#include "SportRegistry.h"
#include "Tutorial.h"

#include <raymath.h>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>

namespace coldgold
{

void checkTech( VerdictS &v );   // TechCheck.cpp
void checkMotion( VerdictS &v ); // MotionCheck.cpp
void checkTumble( VerdictS &v ); // PeopleCheck.cpp
void checkLanguages( VerdictS &v ); // LangCheck.cpp

namespace
{

/** @brief The timing cue: the windows per difficulty, the verdict of a tap, the words. */
void checkCue( VerdictS &v )
{
    for ( int d = 0; d < 3; ++d )
    {
        const CueWindowS w = cueWindow( d );
        const AssistS   &a = assistFor( d );
        v.fail( w.m_perfect != a.m_perfect || w.m_good != a.m_good || w.m_open != a.m_open,
                "cue: the slalom's windows are not the shared cue's", static_cast<float>( d ) );
        v.fail( w.m_perfect >= w.m_good, "cue: the perfect window is not inside the good one", static_cast<float>( d ) );
        v.fail( cueJudge( 0.0f, w ) != CueVerdictE::PERFECT, "cue: a tap on the beat is not perfect", static_cast<float>( d ) );
        v.fail( cueJudge( ( w.m_perfect + w.m_good ) * 0.5f, w ) != CueVerdictE::GOOD, "cue: a tap near the beat is not good",
                static_cast<float>( d ) );
        v.fail( cueJudge( w.m_good + 0.05f, w ) != CueVerdictE::EARLY, "cue: a tap before the window is not early", static_cast<float>( d ) );
        v.fail( cueJudge( -w.m_good - 0.05f, w ) != CueVerdictE::LATE, "cue: a tap after the window is not late", static_cast<float>( d ) );
    }
    // The windows narrow with the difficulty.
    v.fail( cueWindow( 0 ).m_perfect <= cueWindow( 1 ).m_perfect || cueWindow( 1 ).m_perfect <= cueWindow( 2 ).m_perfect,
            "cue: the windows do not narrow with the difficulty", 0.0f );
    int words = 0;
    for ( CueVerdictE e : { CueVerdictE::PERFECT, CueVerdictE::GOOD, CueVerdictE::EARLY, CueVerdictE::LATE, CueVerdictE::WRONG_SIDE,
                            CueVerdictE::SLIPPED } )
        words += *cueWord( e ) ? 1 : 0;
    v.fail( words != 6 || *cueWord( CueVerdictE::NONE ), "cue: a verdict has no word", static_cast<float>( words ) );
}

/** @brief A tutorial of three steps, as a sport would describe one. */
const TutorialS *testTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = tut.m_nameEn = "test";
        TutorialStepS a;   // appears at once, done by an event
        a.m_de = a.m_en = "a {action}";
        a.m_done = "go";
        TutorialStepS b;   // appears on an event, done by time, slow
        b.m_de = b.m_en = "b";
        b.m_show = "turn";
        b.m_time = 1.0f;
        b.m_slow = 0.4f;
        TutorialStepS c;   // frozen until the input
        c.m_de = c.m_en = "c";
        c.m_input = TutInputE::ACTION;
        c.m_freeze = true;
        tut.m_steps = { a, b, c };
        return tut;
    }();
    return &t;
}

/** @brief The tutorial: steps follow their events, slow and freeze set the clock, nothing gets stuck, the texts fill in. */
void checkTutorial( VerdictS &v )
{
    SettingsS s;
    const InputS none;
    Tutor        t;
    t.begin( testTutorial() );
    v.fail( !t.active() || t.step() != 0, "tutorial: it does not begin at step one", 0.0f );
    t.update( none, 0.1f, false );
    v.fail( !t.shown(), "tutorial: a step without a show event does not appear", 0.0f );
    t.update( none, 0.5f, false );
    v.fail( t.step() != 0, "tutorial: a step ends without its event", static_cast<float>( t.step() ) );
    t.report( "go" );
    t.update( none, 0.016f, false );
    v.fail( t.step() != 1 || t.shown(), "tutorial: the event does not move on to the next step", static_cast<float>( t.step() ) );
    t.update( none, 0.016f, false );
    v.fail( t.shown(), "tutorial: a step appears without its show event", 0.0f );
    t.report( "turn" );
    t.update( none, 0.016f, false );
    v.fail( !t.shown() || std::fabs( t.timeScale() - 0.4f ) > 1e-4f, "tutorial: the slow motion does not hold", t.timeScale() );
    t.update( none, 0.6f, false );
    v.fail( t.step() != 1, "tutorial: a message ends too early", static_cast<float>( t.step() ) );
    t.update( none, 0.6f, false );
    v.fail( t.step() != 2 || !t.shown() || t.timeScale() != 0.0f || !t.frozen(), "tutorial: the frozen step does not stand still",
            t.timeScale() );
    t.update( none, 100.0f, false );
    v.fail( t.step() != 2, "tutorial: a frozen step is given up by time", static_cast<float>( t.step() ) );
    // The press finishes the frozen step, in the very frame it comes.
    InputS press;
    press.m_accept = true;
    t.update( press, 0.016f, false );
    v.fail( !t.finished() || t.timeScale() != 1.0f, "tutorial: the press does not finish it", 0.0f );
    // A button held from the menu does not count at the start.
    Tutor held;
    held.begin( testTutorial() );
    held.update( none, 0.016f, false );   // the first step appears
    held.report( "go" );
    held.update( press, 0.016f, false );
    v.fail( held.step() != 1, "tutorial: the step moved on without its event", static_cast<float>( held.step() ) );
    t.update( none, 10.0f, false );
    v.fail( t.active(), "tutorial: the closing message stays for ever", 0.0f );
    // Never stuck: an event step times out.
    Tutor u;
    u.begin( testTutorial() );
    u.update( none, 0.016f, false );
    u.update( none, 30.0f, false );
    v.fail( u.step() != 1, "tutorial: a step waits for ever for its event", static_cast<float>( u.step() ) );
    // The texts name the buttons in use.
    v.fail( Tutor::expand( "x {action} y", false, s ) != "x " + actionName( false, s ) + " y", "tutorial: {action} is not filled in", 0.0f );
    v.fail( Tutor::expand( "{second}{camera}{back}", true, s ).find( '{' ) != std::string::npos, "tutorial: a placeholder stays", 0.0f );
    // The flags go through the settings file.
    SettingsS a;
    a.m_tutorial[14] = TUT_SEEN;
    a.m_tutorial[11] = TUT_NEVER;
    std::stringstream io;
    writeSettings( io, a );
    SettingsS b;
    readSettings( io, b );
    v.fail( b.m_tutorial[14] != TUT_SEEN || b.m_tutorial[11] != TUT_NEVER || b.m_tutorial.count( 13 ) != 0,
            "tutorial: the seen flags are lost in the settings file", static_cast<float>( b.m_tutorial.size() ) );
    // Slalom and speed skating have a tutorial; every step has both languages.
    int steps = 0;
    for ( int d : { D_SLALOM, D_SPEEDSKATE } )
    {
        const TutorialS *tut = tutorialOf( d );
        v.fail( !tut || tut->m_steps.size() < 5, "tutorial: a discipline's steps are missing", static_cast<float>( d ) );
        if ( !tut ) continue;
        for ( const TutorialStepS &st : tut->m_steps )
        {
            ++steps;
            v.fail( !*st.m_de || !*st.m_en, "tutorial: a step has no text in one language", static_cast<float>( d ) );
            v.fail( !*st.m_done && st.m_input == TutInputE::NONE && st.m_time <= 0.0f, "tutorial: a step can never end but by its timeout", static_cast<float>( d ) );
        }
    }
    std::printf( "tutorial: %d steps of two disciplines checked\n", steps );
}

/** @brief The assists: on the beginner's difficulty by default, everywhere or nowhere by the option; the key is kept. */
void checkAssist( VerdictS &v )
{
    SettingsS s;
    v.fail( s.m_assist != ASSIST_BEGINNER, "assist: not on beginner by default", static_cast<float>( s.m_assist ) );
    v.fail( !assistOn( s, AssistE::LUNGE, 0 ) || assistOn( s, AssistE::LUNGE, 1 ) || assistOn( s, AssistE::LUNGE, 2 ),
            "assist: the default is not the beginner's alone", 0.0f );
    s.m_assist = ASSIST_ALWAYS;
    v.fail( !assistOn( s, AssistE::TUCK, 0 ) || !assistOn( s, AssistE::TUCK, 2 ), "assist: 'always' is not always", 0.0f );
    s.m_assist = ASSIST_OFF;
    v.fail( assistOn( s, AssistE::SECOND, 0 ) || assistOn( s, AssistE::SECOND, 2 ), "assist: 'off' still helps", 0.0f );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    v.fail( back.m_assist != ASSIST_OFF, "assist: the option is lost in the settings file", static_cast<float>( back.m_assist ) );
    // The HUD's size: kept, in steps of ten, between 90 and 130.
    SettingsS big;
    big.m_hudScale = 130;
    std::stringstream hud;
    writeSettings( hud, big );
    SettingsS hudBack;
    readSettings( hud, hudBack );
    v.fail( hudBack.m_hudScale != 130, "hudscale: the option is lost in the settings file", static_cast<float>( hudBack.m_hudScale ) );
    std::stringstream wild( "hud_scale=500\n" );
    SettingsS         wildBack;
    readSettings( wild, wildBack );
    v.fail( wildBack.m_hudScale != 130, "hudscale: a wild value is not clamped", static_cast<float>( wildBack.m_hudScale ) );
    std::stringstream low( "hud_scale=20\n" );
    SettingsS         lowBack;
    readSettings( low, lowBack );
    v.fail( lowBack.m_hudScale != 90, "hudscale: a tiny value is not clamped", static_cast<float>( lowBack.m_hudScale ) );
    std::stringstream bad( "assist=9\n" );
    SettingsS         odd;
    readSettings( bad, odd );
    v.fail( odd.m_assist != ASSIST_OFF, "assist: a wild value is not clamped", static_cast<float>( odd.m_assist ) );
}

/** @brief The speed feel: the blur and the tracks come in with the speed, the chase camera follows, opens and shakes. */
void checkSpeedFeel( VerdictS &v )
{
    v.fail( speedBlur( 5.0f ) != 0.0f || speedBlur( 30.0f ) < 0.37f || speedBlur( 30.0f ) > 0.39f ||
                speedBlur( 11.0f ) <= speedBlur( 9.0f ),
            "speedfeel: the blur does not come in with the speed", speedBlur( 11.0f ) );
    v.fail( snowStreaks( 1.0f ) != 0.0f || snowStreaks( 30.0f ) < 0.99f || snowStreaks( 12.0f ) <= snowStreaks( 8.0f ),
            "speedfeel: the tracks do not come in with the speed", snowStreaks( 12.0f ) );
    ChaseCam      cam;
    ChaseSpecS    spec;
    ChaseSubjectS s;
    s.m_pos = { 10.0f, 0.0f, 5.0f };
    s.m_fwd = { 1.0f, 0.0f, 0.0f };
    s.m_speed = 3.0f;
    ChaseWantS slow = cam.follow( spec, s, 0.016f );
    s.m_speed = 15.0f;
    ChaseWantS fast = cam.follow( spec, s, 0.016f );
    v.fail( fast.m_fov <= slow.m_fov + 5.0f, "speedfeel: the view does not open with the speed", fast.m_fov - slow.m_fov );
    v.fail( slow.m_pos.x >= s.m_pos.x || std::fabs( slow.m_pos.y - spec.m_up ) > 1e-4f, "speedfeel: the camera is not low behind the athlete",
            slow.m_pos.x );
    // Settled and still: no shake. A bump shakes, and it settles.
    for ( int i = 0; i < 120; ++i ) cam.update( fast, 0.016f );
    const Vector3 rest = cam.camera().position;
    cam.bump( 1.0f );
    float shaken = 0.0f;
    for ( int i = 0; i < 10; ++i )
    {
        cam.update( fast, 0.016f );
        shaken = std::max( shaken, std::fabs( cam.camera().position.y - rest.y ) );
    }
    v.fail( shaken < 0.005f, "speedfeel: a bump does not shake the picture", shaken );
    for ( int i = 0; i < 300; ++i ) cam.update( fast, 0.016f );
    v.fail( std::fabs( cam.camera().position.y - rest.y ) > 0.002f, "speedfeel: the shake does not settle", cam.camera().position.y - rest.y );
}

/** @brief The photo finish: the margin, the replay's clock and the end when no picture came of it. */
void checkPhotoFinish( VerdictS &v )
{
    v.fail( PhotoFinishMargin < 0.03f || PhotoFinishMargin > 0.25f, "photofinish: the margin is not a photo finish's", PhotoFinishMargin );
    PhotoFinish p;
    v.fail( p.active(), "photofinish: it runs before it begins", 0.0f );
    CloseFinishS info;
    info.m_span = 1.5f;
    p.begin( info, false );
    v.fail( p.stage() != PhotoFinish::StageE::REPLAY || p.time() != 0.0f, "photofinish: it does not begin with the replay", p.time() );
    const InputS none;
    p.update( none, 1.0f );
    v.fail( std::fabs( p.time() - PhotoFinish::speed() ) > 1e-4f, "photofinish: the replay's clock is not slow motion", p.time() );
    for ( int i = 0; i < 40; ++i ) p.update( none, 0.5f );
    // No column was taken (no window here): nothing to show, it ends by itself.
    v.fail( p.active(), "photofinish: it hangs without a picture", static_cast<float>( p.columns() ) );
    // A press skips the replay.
    PhotoFinish q;
    q.begin( info, true );
    InputS press;
    press.m_accept = true;
    q.update( none, 0.6f );
    q.update( press, 0.016f );
    v.fail( q.active() && q.time() < info.m_span, "photofinish: a press does not skip the replay", q.time() );
}

/** @return a file's text ("" when missing) */
std::string textOf( const std::filesystem::path &f )
{
    std::ifstream in( f, std::ios::binary );
    return std::string( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
}

/** @brief Saving: atomic writes, the backup, the broken file, the settings' and the career's own validity, the crash log. */
void checkSaving( VerdictS &v )
{
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "coldgold-check-save";
    std::error_code ec;
    fs::remove_all( dir, ec );
    fs::create_directories( dir, ec );
    const fs::path file = dir / "settings.ini";
    SettingsS      a;
    a.m_hill = 3;
    a.m_hudScale = 120;
    std::ostringstream first;
    writeSettings( first, a );
    a.m_hill = 5;
    std::ostringstream second;
    writeSettings( second, a );
    v.fail( !settingsTextValid( first.str() ) || !settingsTextValid( "hill=3\nvolume=0.5\n" ) || settingsTextValid( "" ) ||
                settingsTextValid( "nothing" ),
            "saving: the validity of a settings text is wrong", 0.0f );
    // Cut short: the new format's text without its end is broken, any cut of it.
    bool cutBroken = true;
    for ( size_t n = 1; n < first.str().size(); n += 37 ) cutBroken = cutBroken && !settingsTextValid( first.str().substr( 0, n ) );
    v.fail( !cutBroken, "saving: a settings file cut short passes for whole", 0.0f );
    v.fail( !writeSafely( file, first.str(), settingsTextValid ) || !writeSafely( file, second.str(), settingsTextValid ),
            "saving: the file cannot be written", 0.0f );
    v.fail( textOf( file ) != second.str() || textOf( backupOf( file ) ) != first.str(), "saving: the file or its backup is not as written",
            0.0f );
    v.fail( fs::exists( fs::path( file.string() + ".tmp" ) ), "saving: the temporary file stays", 0.0f );
    // The file broken (cut short): the backup is read, and the next write does not spoil the backup with it.
    {
        std::ofstream broken( file, std::ios::binary | std::ios::trunc );
        broken << first.str().substr( 0, first.str().size() / 2 );
    }
    std::string text;
    bool        fromBackup = false;
    v.fail( !readSafely( file, text, settingsTextValid, &fromBackup ) || !fromBackup || text != first.str(),
            "saving: a broken file is not read from the backup", 0.0f );
    SettingsS back;
    {
        std::istringstream in( text );
        readSettings( in, back );
    }
    v.fail( back.m_hill != 3 || back.m_hudScale != 120, "saving: the backup does not hold the settings", static_cast<float>( back.m_hill ) );
    v.fail( !writeSafely( file, second.str(), settingsTextValid ) || textOf( backupOf( file ) ) != first.str(),
            "saving: a broken file spoiled the backup", 0.0f );
    v.fail( !readSafely( file, text, settingsTextValid, &fromBackup ) || fromBackup || text != second.str(),
            "saving: a good file is not read as itself", 0.0f );
    // Neither file: nothing found.
    fs::remove( file, ec );
    fs::remove( backupOf( file ), ec );
    v.fail( readSafely( file, text, settingsTextValid ), "saving: a file out of nothing", 0.0f );
    // The career's text.
    CareerS            c;
    std::ostringstream career;
    writeCareer( career, c );
    v.fail( !careerTextValid( career.str() ) || careerTextValid( career.str().substr( 0, career.str().size() / 2 ) ) || careerTextValid( "x" ) ||
                !careerTextValid( "coldgold-career 1\nname=Alex\n" ),
            "saving: the validity of a career text is wrong", 0.0f );
    // The crash log: reason, marker, log lines and the stack.
    crashLogInstall( dir.string().c_str() );
    crashMarker( "check marker" );
    v.fail( !crashLogWrite( "check reason" ), "saving: the crash log cannot be written", 0.0f );
    const std::string log = textOf( dir / "crash.log" );
    v.fail( log.find( "reason: check reason" ) == std::string::npos || log.find( "where: check marker" ) == std::string::npos ||
                log.find( "stack:" ) == std::string::npos,
            "saving: the crash log lacks its reason, its marker or its stack", static_cast<float>( log.size() ) );
    fs::remove_all( dir, ec );
}

/** @brief Many places: the settings keep 25 of them per discipline, the daily challenge reaches them all, no list is capped at eight. */
void checkCapacity( VerdictS &v )
{
    SettingsS s;
    for ( int d : { D_SLALOM, D_SKICROSS, D_SPEEDSKATE, D_XC_SPRINT, D_BIGAIR, D_HALFPIPE } ) s.m_places[d] = 20 + d % 5;
    for ( int i = 0; i < 25; ++i )
    {
        const std::string name = "Teststrecke " + std::to_string( i );
        s.record( "slalom", name ).m_time = 40.0f + static_cast<float>( i );
        s.logRecord( "slalom:" + name, 40.0f + static_cast<float>( i ) );
    }
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    bool same = back.m_places == s.m_places && back.m_records.size() == 25 && back.m_recordLog.size() == 25;
    for ( int i = 0; i < 25 && same; ++i ) same = back.best( "slalom", "Teststrecke " + std::to_string( i ) ).m_time == 40.0f + static_cast<float>( i );
    v.fail( !same, "capacity: 25 places of a discipline do not go through the settings file", static_cast<float>( back.m_records.size() ) );
    // The day's place for a discipline with 25 places: always inside, and spread over most of them.
    std::set<int> seen;
    bool          inside = true;
    for ( int day = 0; day < 400; ++day )
    {
        const int p = dailySportPlace( 20261201 + day, D_SLALOM, 25 );
        inside = inside && p >= 0 && p < 25;
        seen.insert( p );
    }
    v.fail( !inside || seen.size() < 18, "capacity: the day's challenge does not reach the places of a long list", static_cast<float>( seen.size() ) );
}

/** @brief The three new disciplines as stand-ins: in the registry and the menu, not in the daily challenge. */
void checkStubs( VerdictS &v )
{
    v.fail( D_XC_SPRINT != 21 || D_BIGAIR != 22 || D_HALFPIPE != 23, "stubs: the numbers of the new disciplines changed", static_cast<float>( D_XC_SPRINT ) );
    int inMenu = 0;
    for ( int d : { D_XC_SPRINT, D_BIGAIR, D_HALFPIPE } )
    {
        const SportInfoS *info = sportInfo( d );
        v.fail( !info || !*info->m_nameDe || !*info->m_nameEn || !info->m_make || info->m_placeCount() < 1 || !info->m_placeName,
                "stubs: a new discipline is not in the registry", static_cast<float>( d ) );
        v.fail( !hasDaily( d ), "stubs: the sprint, big air and halfpipe are not in the daily challenge", static_cast<float>( d ) );
        for ( const SportGroupS &g : SportGroups )
            for ( int s : g.m_sports ) inMenu += s == d ? 1 : 0;
    }
    v.fail( inMenu != 3, "stubs: the new disciplines are not each once in the menu's order", static_cast<float>( inMenu ) );
    // The tiles have every sport once: those in their own files, the seven the game knows itself, the Nordic combined.
    std::set<int> all;
    int           tiles = 0;
    for ( const SportGroupS &g : SportGroups )
        for ( int s : g.m_sports )
            if ( s >= 0 )
            {
                all.insert( s );
                ++tiles;
            }
    v.fail( static_cast<int>( all.size() ) != tiles, "stubs: a discipline is twice in the menu's tiles", static_cast<float>( tiles ) );
    for ( const SportInfoS *info : newSports() )
        v.fail( all.count( info->m_discipline ) == 0, std::string( "stubs: not in the menu's tiles: " ) + info->m_nameEn, static_cast<float>( info->m_discipline ) );
    for ( int d : { D_JUMP, D_NORDIC, D_DOWNHILL, D_GIANT, D_BOB, D_SKELETON, D_LUGE, D_CURLING, D_BIATHLON } )
        v.fail( all.count( d ) == 0, "stubs: a discipline is not in the menu's tiles", static_cast<float>( d ) );
}

/**
 * @brief The places' own light: every discipline in its own files says it (the slate, the ceremony and the career's
 *        snow take it from there, not "sunny" for a night slalom), in range, the career the same, a night somewhere.
 */
void checkPlaceLight( VerdictS &v )
{
    for ( const SportInfoS *info : newSports() )
    {
        v.fail( !info->m_placeLight, std::string( "light: no place light for " ) + info->m_nameEn, static_cast<float>( info->m_discipline ) );
        if ( !info->m_placeLight ) continue;
        int nights = 0;
        for ( int p = 0; p < info->m_placeCount(); ++p )
        {
            const int own = info->m_placeLight( p );
            v.fail( own < 0 || own >= WeatherKinds, std::string( "light: out of range at " ) + info->m_nameEn, static_cast<float>( p ) );
            v.fail( careerPlaceWeather( info->m_discipline, p ) != own, std::string( "light: the career sees another light at " ) + info->m_nameEn,
                    static_cast<float>( p ) );
            nights += own == W_NIGHT ? 1 : 0;
        }
        const bool nightVenue = info->m_discipline == D_SLALOM || info->m_discipline == D_PARALLEL || info->m_discipline == D_BIGAIR ||
                                info->m_discipline == D_SHORTTRACK || info->m_discipline == D_SPEEDSKATE;
        v.fail( nightVenue && nights == 0, std::string( "light: no floodlit place for " ) + info->m_nameEn, static_cast<float>( nights ) );
    }
}

/**
 * @param[in] mb  a mesh being built
 * @param[in] t   a triangle's index
 * @return its normal as its winding says (counter-clockwise seen from the front)
 */
Vector3 windingNormal( const MeshBuilder &mb, size_t t )
{
    const std::vector<float> &p = mb.positions();
    const Vector3 a = { p[t * 9], p[t * 9 + 1], p[t * 9 + 2] }, b = { p[t * 9 + 3], p[t * 9 + 4], p[t * 9 + 5] },
                  c = { p[t * 9 + 6], p[t * 9 + 7], p[t * 9 + 8] };
    return Vector3Normalize( Vector3CrossProduct( Vector3Subtract( b, a ), Vector3Subtract( c, a ) ) );
}

/**
 * @brief The windings the culling needs (the back faces are culled in the scene): a box mirrored for the other side
 *        (an axis times -1) still faces out, a quad given a way to face faces it whatever the corners' order, a sheet
 *        shows from both sides.
 */
void checkWindings( VerdictS &v )
{
    MeshBuilder   box;
    const Vector3 centre = { 2.0f, 1.0f, -3.0f };
    box.box( centre, { 0.5f, 0.0f, 0.0f }, { 0.0f, 0.3f, 0.0f }, { 0.0f, 0.0f, -0.4f }, WHITE );   // left-handed: mirrored
    int inward = 0;
    for ( size_t t = 0; t < box.size() / 3; ++t )
    {
        const std::vector<float> &p = box.positions();
        const Vector3 mid = { ( p[t * 9] + p[t * 9 + 3] + p[t * 9 + 6] ) / 3.0f, ( p[t * 9 + 1] + p[t * 9 + 4] + p[t * 9 + 7] ) / 3.0f,
                              ( p[t * 9 + 2] + p[t * 9 + 5] + p[t * 9 + 8] ) / 3.0f };
        inward += Vector3DotProduct( windingNormal( box, t ), Vector3Subtract( mid, centre ) ) <= 0.0f ? 1 : 0;
    }
    v.fail( inward > 0, "windings: a mirrored box has faces turned inwards", static_cast<float>( inward ) );
    MeshBuilder   q;
    const Vector3 a = { 0, 0, 0 }, b = { 1, 0, 0 }, c = { 1, 0, 1 }, d = { 0, 0, 1 };
    q.quadFacing( a, b, c, d, { 0.0f, 1.0f, 0.0f }, WHITE );
    q.quadFacing( d, c, b, a, { 0.0f, 1.0f, 0.0f }, WHITE );
    int down = 0;
    for ( size_t t = 0; t < 4; ++t ) down += windingNormal( q, t ).y <= 0.5f ? 1 : 0;
    v.fail( down > 0, "windings: a quad does not face the way it is asked to", static_cast<float>( down ) );
    MeshBuilder s;
    s.sheet( a, b, c, d, WHITE );
    int ups = 0, downs = 0;
    for ( size_t t = 0; t < s.size() / 3; ++t ) ( windingNormal( s, t ).y > 0.5f ? ups : downs ) += 1;
    v.fail( ups != 2 || downs != 2, "windings: a sheet does not show from both sides", static_cast<float>( ups ) );
}

/**
 * @brief The nations: every nation of the fields and of the single sports' lists is a nation of its own (its flag, its
 *        letters, its suit; none falls back to Germany's), the flags of Korea and China look like theirs, their teams
 *        have names, the fans' nations fit the crowd's four bits and the atlas, and the strengths order the fields
 *        (Korea ahead of Austria in short track, behind on the hills, mostly).
 */
void checkNations( VerdictS &v )
{
    std::set<std::string> codes = { "NED", "HUN", "SVK", "ESP", "AND", "GBR", "AUS", "KOR", "CHN" };
    for ( bool female : { false, true } )
        for ( const AthleteS &a : pickAthletes( female, 200, 1u ) ) codes.insert( a.m_nation );
    std::printf( "\nNations: %d (%d with fans), %d in the fields' lists\n", nationCount(), fanNationCount(), static_cast<int>( codes.size() ) );
    for ( const std::string &c : codes )
        v.fail( nation( c ).m_code != c, "nations: " + c + " is shown as another nation", 0.0f );
    // Each flag painted: none the same as another's (Germany's is what an unknown nation would get).
    std::vector<Image> flags;
    for ( int i = 0; i < nationCount(); ++i )
    {
        Image img = GenImageColor( 48, 32, BLACK );
        paintFlag( img, { 0.0f, 0.0f, 48.0f, 32.0f }, nationAt( i ).m_code );
        flags.push_back( img );
    }
    auto at = [&]( int i, float u, float vv ) { return GetImageColor( flags[static_cast<size_t>( i )], static_cast<int>( u * 47.0f ), static_cast<int>( vv * 31.0f ) ); };
    for ( int i = 0; i < nationCount(); ++i )
        for ( int j = i + 1; j < nationCount(); ++j )
        {
            int differ = 0;
            for ( int k = 0; k < 48 * 32; ++k )
            {
                const Color a = static_cast<Color *>( flags[static_cast<size_t>( i )].data )[k], b = static_cast<Color *>( flags[static_cast<size_t>( j )].data )[k];
                differ += std::abs( a.r - b.r ) + std::abs( a.g - b.g ) + std::abs( a.b - b.b ) > 60 ? 1 : 0;
            }
            v.fail( differ < 40, std::string( "nations: the flags of " ) + nationAt( i ).m_code + " and " + nationAt( j ).m_code + " look alike",
                    static_cast<float>( differ ) );
        }
    int kor = -1, chn = -1;
    for ( int i = 0; i < nationCount(); ++i )
    {
        if ( std::string( nationAt( i ).m_code ) == "KOR" ) kor = i;
        if ( std::string( nationAt( i ).m_code ) == "CHN" ) chn = i;
    }
    v.fail( kor < 0 || chn < 0 || kor >= fanNationCount() || chn >= fanNationCount(), "nations: Korea or China missing among the fans' nations", 0.0f );
    if ( kor >= 0 && chn >= 0 )
    {
        // Korea (as large as its texture): white in the corners, the circle red above and blue below, a black trigram on
        // the diagonal towards the upper hoist.
        Image big = GenImageColor( 144, 96, BLACK );
        paintFlag( big, { 0.0f, 0.0f, 144.0f, 96.0f }, "KOR" );
        auto  on = [&]( float u, float vv ) { return GetImageColor( big, static_cast<int>( u * 144.0f ), static_cast<int>( vv * 96.0f ) ); };
        const Color corner = on( 0.02f, 0.03f ), above = on( 0.5f, 0.32f ), below = on( 0.5f, 0.68f ), trigram = on( 0.281f, 0.281f );
        UnloadImage( big );
        const bool  korOk = corner.r > 230 && corner.b > 230 && above.r > 180 && above.b < 90 && below.b > 130 && below.r < 60 &&
                           trigram.r < 60 && trigram.g < 60 && trigram.b < 60;
        // China: red, the large star's middle yellow, the fly red.
        const Color star = at( chn, 5.0f / 30.0f, 5.0f / 20.0f ), fly = at( chn, 0.8f, 0.7f );
        const bool  chnOk = star.r > 230 && star.g > 180 && star.b < 60 && fly.r > 200 && fly.g < 60;
        std::printf( "  Korea's flag %s, China's %s\n", korOk ? "ok" : "WRONG", chnOk ? "ok" : "WRONG" );
        v.fail( !korOk, "nations: Korea's flag is wrong", static_cast<float>( above.r ) );
        v.fail( !chnOk, "nations: China's flag is wrong", static_cast<float>( star.g ) );
    }
    for ( Image &img : flags ) UnloadImage( img );
    v.fail( fanNationCount() > 16, "nations: more fans' nations than the crowd's four bits hold", static_cast<float>( fanNationCount() ) );
    std::set<std::pair<float, float>> cells;
    for ( int i = 0; i < fanNationCount(); ++i )
    {
        const Vector4 c = flagCell( nationAt( i ).m_code );
        cells.insert( { c.x, c.y } );
    }
    v.fail( static_cast<int>( cells.size() ) != fanNationCount(), "nations: a fans' nation without its own flag in the boards' atlas",
            static_cast<float>( cells.size() ) );
    // Suits: Korea's and China's their own (not Germany's).
    const SuitDesignS &ger = suitDesign( "GER" );
    for ( const char *c : { "KOR", "CHN", "NED", "GBR" } )
    {
        const SuitDesignS &d = suitDesign( c );
        v.fail( d.m_a.r == ger.m_a.r && d.m_a.g == ger.m_a.g && d.m_a.b == ger.m_a.b && d.m_layout == ger.m_layout,
                std::string( "nations: " ) + c + " wears Germany's suit", 0.0f );
    }
    // Names: the teams of Korea and China, four different each.
    for ( const char *n : { "KOR", "CHN" } )
        for ( bool female : { false, true } )
        {
            const std::vector<std::string> names = teamNames( n, female, 4, 9u );
            const std::set<std::string>    distinct( names.begin(), names.end() );
            v.fail( distinct.size() != 4 || names[3].compare( 0, 4, std::string( n ) + " " ) == 0,
                    std::string( "nations: the team names of " ) + n, static_cast<float>( distinct.size() ) );
        }
    // The strengths: in a field of ten Koreans and ten Austrians, the Koreans ahead on the short track, behind on the hill.
    float ahead[2] = {};
    for ( int sport = 0; sport < 2; ++sport )
        for ( unsigned seed = 1; seed <= 20; ++seed )
        {
            std::vector<AthleteS> field;
            for ( int k = 0; k < 10; ++k )
            {
                field.push_back( { "K", "KOR" } );
                field.push_back( { "A", "AUT" } );
            }
            orderByNation( field, sport == 0 ? NationSportE::SHORT_TRACK : NationSportE::JUMPING, seed );
            for ( int k = 0; k < 10; ++k ) ahead[sport] += std::string( field[static_cast<size_t>( k )].m_nation ) == "KOR" ? 1.0f / 200.0f : 0.0f;
        }
    std::printf( "  Koreans among the first half: short track %.0f %%, ski jumping %.0f %%\n", ahead[0] * 100.0f, ahead[1] * 100.0f );
    v.fail( ahead[0] < 0.75f || ahead[0] > 0.98f, "nations: Korea's short track strength does not show (share of the first half)", ahead[0] );
    v.fail( ahead[1] > 0.25f || ahead[1] < 0.02f, "nations: Korea's jumping strength does not show (share of the first half)", ahead[1] );
    // A career's rivals: a Korean of the same all-round strength as a Norwegian is the stronger on the short track, the
    // weaker on the hill.
    CareerS career;
    career.m_rivals.resize( 2 );
    career.m_rivals[0].m_nation = "KOR";
    career.m_rivals[1].m_nation = "NOR";
    float edge[2] = {};
    for ( unsigned seed = 1; seed <= 40; ++seed )
    {
        career.m_seed = seed;
        edge[0] += careerRivalStrength( career, 0, D_SHORTTRACK ) - careerRivalStrength( career, 1, D_SHORTTRACK );
        edge[1] += careerRivalStrength( career, 0, D_JUMP ) - careerRivalStrength( career, 1, D_JUMP );
    }
    std::printf( "  a Korean career rival against a Norwegian: %+.3f on the short track, %+.3f on the hill\n", edge[0] / 40.0f, edge[1] / 40.0f );
    v.fail( edge[0] <= 0.0f || edge[1] >= 0.0f, "nations: a career rival's nation does not count", edge[0] );
}

}   // namespace

void checkFramework( VerdictS &v )
{
    checkCue( v );
    checkTutorial( v );
    checkAssist( v );
    checkSpeedFeel( v );
    checkPhotoFinish( v );
    checkSaving( v );
    checkCapacity( v );
    checkStubs( v );
    checkPlaceLight( v );
    checkTech( v );
    checkGhostShare( v );
    checkMotion( v );
    checkTumble( v );
    checkWindings( v );
    checkNations( v );
    checkLanguages( v );
}

}   // namespace coldgold
