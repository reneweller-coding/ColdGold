/**
 * @file GameDaily.cpp
 * @brief The Nordic race, the daily challenge and the drills.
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

void Game::startNordicRace()
{
    // The Gundersen method: every point behind the jumping's winner is a second behind at the start (a short course:
    // a quarter of the World Cup's four seconds a point), at most three minutes.
    constexpr float SecondsPerPoint = 1.0f, MaxDelay = 180.0f;
    m_nordicStart = NordicS{};
    m_nordicStart.m_hill = m_hillIndex;   // the race runs on that hill's resort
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

}   // namespace coldgold
