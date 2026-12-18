/**
 * @file GameGames.cpp
 * @brief The tour, the Winter Games, the World Cup season and the pause.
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
    if ( d.m_points >= GoalLookPoints ) return m_settings.stat( "goal_look:" + std::to_string( i ) ) > 0.0f;   // a career sponsor's reward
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
    const int          place = gamesPlace( ev );
    if ( ev.m_discipline == D_JUMP )
    {
        // The large hill: a competition of two rounds (a party evening jumps once); the team competition of four jumpers a nation.
        const bool team = place >= TeamJumpFlag;
        const int  hill = team ? place - TeamJumpFlag : place;
        loadHill( hill );
        m_settings.m_hill = hill;
        m_inCompetition = true;
        m_tour = false;
        if ( team )
            m_competition.startTeams( m_settings.m_difficulty, m_settings.m_female, m_gamesSeed, m_settings.m_players );
        else
            m_competition.start( m_settings.m_difficulty, m_settings.m_female, m_gamesSeed, m_settings.m_players, m_party ? 1 : Rounds );
        m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
        m_jumpHuman = 0;
        m_history.clear();
        toGate();
        return;
    }
    m_settings.m_discipline = ev.m_discipline;
    placeChoice() = place;
    startSport( true );
}

void Game::finishGamesEvent( const PodiumS &podium, int place0, int place1 )
{
    m_podiums.push_back( podium );
    if ( m_party )
    {
        partyFinished( place0 );
        return;
    }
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
            int myPlace = 0;
            for ( size_t i = 0; i < m_seasonRows.size(); ++i )
                if ( m_seasonRows[i].m_human == 0 ) myPlace = static_cast<int>( i ) + 1;
            startReel( { std::string( L( "Weltcup-Saison", "World Cup season" ) ), std::to_string( programSize() ) + L( " Rennen", " races" ),
                         std::string( L( "Gesamtwertung: Platz ", "Overall standings: place " ) ) + std::to_string( myPlace ) } );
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
        // The highlight reel of the games: the best moments, then the totals.
        int medals[3] = { 0, 0, 0 };
        for ( const MedalRowS &r : m_medals )
            if ( r.m_human )
                for ( int k = 0; k < 3; ++k ) medals[k] += r.m_medals[k];
        startReel( { std::string( L( "Winterspiele", "Winter Games" ) ),
                     std::to_string( m_gamesStage ) + L( " Wettk\xC3\xA4mpfe", " events" ),
                     std::to_string( medals[0] ) + L( " Gold \xC2\xB7 ", " gold \xC2\xB7 " ) + std::to_string( medals[1] ) + L( " Silber \xC2\xB7 ", " silver \xC2\xB7 " ) +
                         std::to_string( medals[2] ) + L( " Bronze", " bronze" ) } );
    }
    m_settings.m_discipline = D_GAMES;
    m_state = StateE::GAMES;
    m_stateTime = 0.0f;
}

void Game::endGames()
{
    if ( m_career || m_careerKept ) careerRestore();
    if ( m_party || m_partyKept ) partyRestore();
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
    if ( m_partyScreen > 0 )
    {
        updateParty( in );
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

}   // namespace coldgold
