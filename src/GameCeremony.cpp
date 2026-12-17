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

}   // namespace coldgold
