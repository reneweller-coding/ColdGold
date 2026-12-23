/**
 * @file GameCeremony.cpp
 * @brief Podiums and ceremonies, and what a sport is called and lit in them.
 * @author Rene Weller
 */
#include "GameShared.h"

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
#include "Race.h"
#include "Resort.h"
#include "MultiPlayer.h"
#include "SportRegistry.h"
#include "Rumble.h"
#include "GlExtra.h"
#include "Highlights.h"
#include "IceHall.h"
#include "Steam.h"

#include <rlgl.h>

#include <algorithm>
#include <ctime>
#include <cstdio>
#include <filesystem>

namespace coldgold
{

bool racingDiscipline( int d )
{
    switch ( d )
    {
    case D_DOWNHILL:
    case D_GIANT:
    case D_BOB:
    case D_SKELETON:
    case D_LUGE:
    case D_BIATHLON:
    case D_SLALOM:
    case D_PARALLEL:
    case D_SKICROSS:
    case D_SNOWBOARDCROSS:
    case D_SPEEDSKATE:
    case D_SHORTTRACK:
    case D_SKIMO:
    case D_XC_SPRINT: return true;
    default: return false;
    }
}

void Game::announceAthlete()
{
    AthleteCardS a;
    a.m_name = Race::humanName( 0, m_settings.m_players );
    a.m_nation = m_career ? m_careerData.m_nation : "GER";
    a.m_age = m_career ? 19 + m_careerData.m_season : athleteAge( a.m_name );
    a.m_event = sportTitle();
    if ( m_sport ) a.m_best = m_sport->bestLine( m_settings );
    // The standing: a career's World Cup (its points against the ten rivals'), or the season's table.
    if ( m_career )
    {
        int place = 1;
        for ( const CareerRivalS &r : m_careerData.m_rivals )
            if ( r.m_points > m_careerData.m_points ) ++place;
        a.m_standing = std::string( L( "Weltcup: Platz ", "World Cup: place " ) ) + std::to_string( place ) + "  \xC2\xB7  " +
                       std::to_string( m_careerData.m_points ) + L( " Punkte", " points" );
    }
    else if ( m_season )
    {
        for ( size_t i = 0; i < m_seasonRows.size(); ++i )
            if ( m_seasonRows[i].m_human == 0 )
                a.m_standing = std::string( L( "Weltcup: Platz ", "World Cup: place " ) ) + std::to_string( i + 1 ) + "  \xC2\xB7  " +
                               std::to_string( m_seasonRows[i].m_points ) + L( " Punkte", " points" );
    }
    tvAthleteCard( a, 6.5f );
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
    // A team format (team jumping, ski cross team, team pursuit, mixed relay, curling): the team stands on the steps.
    int  team = m_ceremonyTeam;
    bool mixed = m_ceremonyMixed;
    if ( !m_inCompetition || !m_competition.teams() )
    {
        const int d = m_settings.m_discipline;
        if ( team <= 1 && ( d == D_CURLING || careerIsTeamPlace( d, d == D_JUMP ? m_settings.m_hill : placeChoice() ) ) )
        {
            team = d == D_BIATHLON ? 2 : 3;
            mixed = d == D_BIATHLON;
        }
    }
    if ( m_competition.teams() && m_inCompetition ) team = 3;
    c.m_team = std::clamp( team, 1, 3 );
    c.m_mixed = mixed;
    c.m_seed = m_gamesSeed + static_cast<unsigned>( m_gamesStage ) * 31u + 5u;
    c.m_discipline = m_sportDiscipline;
    if ( c.m_team > 1 ) for ( int k = 0; k < 3; ++k ) c.m_bibs[k] = 0;
    m_ceremonyTeam = 1;
    m_ceremonyMixed = false;
    m_ceremony = std::make_unique<Ceremony>( c, m_figure );
    commentary().ceremony( podium );   // the announcer: the ceremony, bronze, silver, gold
    m_afterCeremony = std::move( after );
    m_photo = false;
    m_paused = false;
}

void Game::startReel( const std::vector<std::string> &recap )
{
    if ( highlights().items().empty() ) return;
    m_reel = std::make_unique<HighlightReel>( highlights(), recap );
    m_photo = false;
    m_paused = false;
}

void Game::runReel( const InputS &in, float dt )
{
    m_audio.setMusic( false );
    const bool on = m_reel->update( in, m_audio, dt );
    m_renderer.setStill( false );
    BeginDrawing();
    m_reel->draw( m_ui, actionKey() + L( ": weiter", ": continue" ) );
    tvOverlay( m_ui, m_renderer, false, m_settings.m_showFps );
    drawToast( dt );
    drawFps();
    EndDrawing();
    takeScreenshot();
    if ( !on ) m_reel.reset();
    if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
}

void Game::grabHighlight()
{
    if ( !highlights().wanted() ) return;
    // The event the moment belongs to: a discipline's own title, else the hill.
    const std::string title = m_sport ? sportTitle() : std::string( disciplineName( D_JUMP ) ) + " \xC2\xB7 " + m_hill.spec().m_name;
    highlights().grab( title, m_time );
}

void Game::grabClean( bool recompose )
{
    if ( !highlights().wanted() ) return;
    rlDrawRenderBatchActive();
    // (Without the after-effects - the low graphics - the scene is drawn straight onto the screen and has no picture of
    // its own to show again: the still keeps the display there, as it always did.)
    if ( !recompose || !m_renderer.post() )
    {
        grabHighlight();
        return;
    }
    // The frame as it is, its display and all, into a texture of its own (the window's samples resolved on the way) ...
    constexpr int ColorBit = 0x00004000;   // GL_COLOR_BUFFER_BIT
    const int     w = GetRenderWidth(), h = GetRenderHeight();
    RenderTexture2D hold = LoadRenderTexture( w, h );
    bool            kept = hold.id > 0;
    if ( kept )
    {
        const GlExtraS &gl = glExtra();
        for ( int i = 0; gl.getError && i < 8 && gl.getError() != 0; ++i ) {}   // (old errors are not this blit's)
        rlBindFramebuffer( RL_READ_FRAMEBUFFER, 0 );
        rlBindFramebuffer( RL_DRAW_FRAMEBUFFER, hold.id );
        rlBlitFramebuffer( 0, 0, w, h, 0, 0, w, h, ColorBit );
        rlBindFramebuffer( RL_READ_FRAMEBUFFER, 0 );
        rlBindFramebuffer( RL_DRAW_FRAMEBUFFER, 0 );
        kept = !gl.getError || gl.getError() == 0;
    }
    if ( !kept )
    {
        // (It cannot be kept: the still as it always was, with the display.)
        if ( hold.id > 0 ) UnloadRenderTexture( hold );
        grabHighlight();
        return;
    }
    // ... the scene's last picture once more over the screen, the still of it ...
    m_renderer.recomposite();
    rlDrawRenderBatchActive();
    grabHighlight();
    // ... and the frame put back exactly as it was (copied over, not blended).
    rlSetBlendFactors( RL_ONE, RL_ZERO, RL_FUNC_ADD );
    BeginBlendMode( BLEND_CUSTOM );
    const Rectangle screen = { 0.0f, 0.0f, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) };
    DrawTexturePro( hold.texture, { 0.0f, 0.0f, static_cast<float>( w ), static_cast<float>( -h ) }, screen, { 0.0f, 0.0f }, 0.0f, WHITE );
    rlDrawRenderBatchActive();
    EndBlendMode();
    UnloadRenderTexture( hold );
}

void Game::armRecap( bool on )
{
    // A competition of the discipline's menu, played (not watched: --recap shows the demo's).
    const bool single = on && m_settings.m_recap && !m_games && !m_party && !m_dailySport && !m_daily && !m_tour &&
                        !m_tutor.active() && ( !m_launch.m_demo || m_launch.m_recap );
    m_recapArmed = single;
    m_recapFinal = false;
    m_recapLines.clear();
    highlights().beginEvent( single );
}

void Game::noteRecapResult()
{
    // The places as they are now (a sport that goes on to a new competition forgets them), one line a player.
    const int players = std::clamp( m_settings.m_players, 1, 2 );
    const std::string jumping = m_competition.teams() ? L( "Teamspringen", "Team event" ) : disciplineName( D_JUMP );
    m_recapTitle = m_sport ? sportTitle() : jumping + " \xC2\xB7 " + m_hill.spec().m_name;
    m_recapLines.clear();
    const int field = m_sport                 ? m_sport->fieldSize()
                      : m_competition.teams() ? 0
                                              : static_cast<int>( m_competition.field().size() );
    for ( int h = 0; h < players; ++h )
    {
        const int place = m_sport ? m_sport->humanPlace( h ) : m_competition.playerPlace( h );
        if ( place <= 0 ) continue;
        std::string line = players > 1 ? Race::humanName( h, players ) + ":  " : std::string();
        line += std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
        if ( field > 1 ) line += std::string( L( " von ", " of " ) ) + std::to_string( field );
        m_recapLines.push_back( line );
        if ( m_competition.teams() && !m_sport ) break;   // one team
    }
}

void Game::startRecap()
{
    // The moments are copied into the reel: the next competition's are kept from now on.
    const std::vector<HighlightS> moments = highlights().eventItems();
    highlights().beginEvent( m_recapArmed );
    m_recapFinal = false;
    if ( m_reel || !HighlightReel::worthShowing( moments ) ) return;
    m_reel = std::make_unique<HighlightReel>( moments, m_recapTitle, m_recapLines, m_settings.m_players > 1 );
    m_photo = false;
    m_paused = false;
}

void Game::startOpening()
{
    CeremonyS c;
    c.m_opening = true;
    c.m_female = m_settings.m_female;
    c.m_players[0] = playerOutfit( 0 );
    c.m_players[1] = playerOutfit( 1 );
    c.m_seed = m_gamesSeed;
    // The host: a resort of the pool, a different one for each games; its nation walks in last, the player's first-named.
    const ResortS &host = resort( static_cast<int>( m_gamesSeed % static_cast<unsigned>( std::max( 1, resortCount() ) ) ) );
    c.m_hostResort = static_cast<int>( m_gamesSeed % static_cast<unsigned>( std::max( 1, resortCount() ) ) );
    c.m_host = resortName( host );
    const char *codes[] = { "AUT", "NOR", "SUI", "POL", "SLO", "JPN", "FIN", "GER" };
    for ( const char *code : codes )
        if ( host.m_nation != code ) c.m_nations.push_back( code );
    while ( c.m_nations.size() > 5 ) c.m_nations.erase( c.m_nations.begin() + static_cast<long>( c.m_nations.size() / 2 ) );
    c.m_nations.push_back( host.m_nation );
    const GamesEventS *program = this->program();
    for ( int i = 0; i < programSize() && i < 8; ++i ) c.m_venues.push_back( disciplineName( program[i].m_discipline ) );
    // At dusk or under the floodlights (the flame and the fireworks show), by the host's own light.
    c.m_weather = m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds : ( m_gamesSeed % 2 == 0 ? W_NIGHT : W_SUNSET );
    m_ceremony = std::make_unique<Ceremony>( c, m_figure );
    m_afterCeremony = nullptr;
    m_photo = false;
    m_paused = false;
}

void Game::startPodiumPreview()
{
    // A sample podium: the player first (or a nation's team), Norway and Switzerland behind.
    PodiumS podium;
    podium.m_count = 3;
    const char *codes[3] = { "GER", "NOR", "SUI" };
    const char *names[3] = { "", "Mats Hovland", "Jonas Keller" };
    for ( int k = 0; k < 3; ++k )
    {
        podium.m_nation[k] = codes[k];
        podium.m_name[k] = k == 0 ? Race::humanName( 0, 1 ) : names[k];
        podium.m_human[k] = k == 0 ? 0 : -1;
    }
    const int places[2] = { 1, 0 }, bibs[3] = { 7, 12, 4 };
    const int team = std::clamp( m_launch.m_podiumTeam, 1, 3 );
    const int weather = m_launch.m_weather >= 0 ? m_launch.m_weather % WeatherKinds : W_DAY;
    CeremonyS c;
    c.m_podium = podium;
    c.m_title = team > 1 ? std::string( L( "Team", "Team" ) ) + " \xC2\xB7 " + disciplineName( m_settings.m_discipline ) : sportTitle();
    c.m_weather = weather;
    c.m_female = m_settings.m_female;
    c.m_team = team;
    c.m_mixed = team == 2;
    c.m_seed = 5u;
    c.m_discipline = m_settings.m_discipline;
    for ( int h = 0; h < 2; ++h )
    {
        c.m_players[h] = playerOutfit( h );
        c.m_places[h] = places[h];
    }
    for ( int k = 0; k < 3; ++k ) c.m_bibs[k] = team > 1 ? 0 : bibs[k];
    m_ceremony = std::make_unique<Ceremony>( c, m_figure );
    m_afterCeremony = nullptr;
    commentary().ceremony( podium );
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
    m_ceremony->draw( m_renderer, m_ui, m_figure, m_settings.m_graphics, m_launch.m_noHud ? std::string() : actionKey() + L( ": weiter", ": continue" ) );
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
        own = pick( bobTracks(), m_settings.m_track % static_cast<int>( std::max<size_t>( bobTracks().size(), 1 ) ) );   // (a format's place too)
    else if ( d == D_CURLING )
        own = pick( curlingVenues(), m_settings.m_venue );
    else if ( d == D_BIATHLON )
        own = biathlonPlace( m_settings.m_biathlon ).m_light;   // a relay's place too (it comes after the venues)
    else if ( d == D_NORDIC )
        own = pick( biathlonVenues(), m_settings.m_biathlon );
    else if ( const SportInfoS *info = sportInfo( d ) )
    {
        // A discipline in its own files says itself what light its place has (a night slalom's floodlights).
        const int place = std::clamp( m_settings.place( d ), 0, std::max( 1, info->m_placeCount() ) - 1 );
        if ( info->m_placeLight ) own = info->m_placeLight( place );
    }
    // Under a roof no blizzard or sunrise drawn for the day: the hall's own light.
    if ( sportIndoor() ) return own;
    return eventWeather( own, weatherSeed() );
}

bool Game::sportIndoor() const
{
    const int d = m_sportDiscipline;
    if ( d == D_CURLING )
    {
        const auto &list = curlingVenues();
        if ( list.empty() ) return false;
        const int hall = list[static_cast<size_t>( std::clamp( m_settings.m_venue, 0, static_cast<int>( list.size() ) - 1 ) )].m_hall;
        return hall >= 0 && hall != static_cast<int>( HallKindE::OPEN_AIR );
    }
    const SportInfoS *info = sportInfo( d );
    if ( !info || !info->m_placeIndoor ) return false;
    return info->m_placeIndoor( std::clamp( m_settings.place( d ), 0, std::max( 1, info->m_placeCount() ) - 1 ) );
}

std::string Game::sportWeatherName() const
{
    return sportIndoor() ? L( "in der Halle", "indoors" ) : weatherName( sportWeather() );
}

std::string Game::sportTitle() const
{
    const int   d = m_sportDiscipline;
    std::string place;
    if ( d == D_BIATHLON )
        place = biathlonPlace( m_settings.m_biathlon ).m_name;   // the mixed relays' places after the venues have names of their own
    else if ( d == D_NORDIC )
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

}   // namespace coldgold
