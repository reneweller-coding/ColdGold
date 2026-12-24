/**
 * @file XcSprint.cpp
 * @brief The cross-country sprint: the tournament (prologue, quarterfinals, semifinals, final), the heat on the loop with the
 *        draft, the overtaking choice and the lunge, the photo finish, the menu entry and "Erste Schritte".
 * @author Rene Weller
 */
#include "XcSprint.h"

#include "Achievements.h"
#include "Athletes.h"
#include "Audio.h"
#include "Career.h"
#include "Commentary.h"
#include "Lang.h"
#include "LoadTimes.h"
#include "MathUtil.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 120.0f;     ///< physics step (s)
constexpr float OvCycle = XcOvCycle;           ///< the overtaking ring's period (s)
constexpr float LungeReach = XcLungeReach;     ///< the lunge's ring begins this far before the line (m)
constexpr float SprintFall = 3.0f;              ///< a fall in the pack: down, up again and on (s)

/** @return the colour of a nation's suit */
Color nationSuit( const std::string &nation )
{
    unsigned h = 2166136261u;
    for ( char ch : nation ) h = ( h ^ static_cast<unsigned char>( ch ) ) * 16777619u;
    static const Color palette[] = { { 200, 40, 44, 255 }, { 240, 200, 40, 255 }, { 40, 140, 70, 255 }, { 230, 120, 30, 255 }, { 120, 60, 160, 255 },
                                     { 30, 160, 170, 255 }, { 230, 230, 235, 255 }, { 70, 80, 90, 255 } };
    return palette[h % 8u];
}

}   // namespace

// ----------------------------------------------------------------------------------------------------------------------
// The tournament

XcSprint::XcSprint( SportContextS &c, int place )
{
    // The places after the courses are the same courses for the team sprint.
    const int courses = static_cast<int>( sprintCourses().size() );
    m_team = place >= courses;
    m_index = std::clamp( std::max( place, 0 ) % courses, 0, courses - 1 );
    m_spec = sprintCourses()[static_cast<size_t>( m_index )];
    m_resort = &resortByKey( m_spec.m_resort );
    m_light = resortLight( *m_resort, weatherOf( c, m_spec.m_light ) );
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_design = c.m_settings.m_design;
    m_event = c.m_event;
    m_quick = c.m_event ? std::clamp( c.m_quick, 0, 2 ) : 0;
    m_window = m_difficulty == 0 ? 0.2f : m_difficulty == 1 ? 0.14f : 0.1f;
    m_gfx = std::clamp( c.m_settings.m_graphics, 0, 2 );
    m_tutorialOn = c.m_tutorial && !m_event && m_players == 1 && !m_team;
    m_seed = static_cast<unsigned>( m_rng.next() ) | 1u;
    loadMark( "sprint: begin" );
    buildCourse();
    loadMark( "sprint: course" );
    buildMeshes();
    loadMark( "sprint: meshes" );
    m_ref = reference( m_index, m_difficulty );
    loadMark( "sprint: reference" );
    newEvent();
    loadMark( "sprint: field" );
    if ( m_tutorialOn )
    {
        // "Erste Schritte": one heat, the last 420 m, the others a little slower and a few metres ahead.
        m_stage = StageE::QUARTER;
        std::vector<int> heat;
        for ( int i = 0; i < 5; ++i ) heat.push_back( i );
        heat.push_back( 29 );
        m_heats = { heat };
        m_heat = 0;
        lineUp( c, heat );
        m_phase = PhaseE::INTRO;
    }
    else if ( m_team )
        teamSetup( c );
    else if ( m_quick == 2 )
    {
        // The party's short form: one heat of six, the player (or the two players) among computers of the field's middle.
        std::vector<int> heat;
        const int        computers = 30 - m_players;
        for ( int i = 0; i < 6 - m_players; ++i ) heat.push_back( computers * ( 2 + 3 * i ) / 17 );
        for ( int h = 0; h < m_players; ++h ) heat.push_back( computers + h );
        for ( size_t i = 0; i < m_field.size(); ++i )
            if ( std::find( heat.begin(), heat.end(), static_cast<int>( i ) ) == heat.end() ) m_field[i].m_out = 0;
        m_stage = StageE::FINAL;
        m_heats = { heat };
        m_heat = 0;
        m_humanNow = 0;
        lineUp( c, heat );
        m_phase = PhaseE::INTRO;
    }
    else
    {
        m_stage = StageE::QUAL;
        m_humanNow = 0;
        lineUp( c, { 29 - ( m_players - 1 ) } );
        m_phase = PhaseE::INTRO;
    }
}

XcSprint::~XcSprint()
{
    for ( Mesh *m : { &m_ground, &m_track, &m_stadium, &m_signs, &m_lamps, &m_ski, &m_pole } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_people.unload();
}

void XcSprint::newEvent()
{
    // Thirty: the computers (29, or 28 with two players) from the pool of names, strongest to weakest, and the players.
    const int computers = 30 - m_players;
    const float lo = m_difficulty <= 0 ? 1.060f : m_difficulty == 1 ? 1.018f : 0.985f;
    const float hi = m_difficulty <= 0 ? 1.160f : m_difficulty == 1 ? 1.090f : 1.045f;
    Rng         rng( m_seed );
    // The lists hold 24 names; the rest are made-up names of five nations.
    const std::vector<AthleteS> names = pickAthletes( m_female, computers, m_seed * 31u + 7u );
    static const char *const    extra[5] = { "AUT", "NOR", "POL", "SLO", "SUI" };
    m_field.clear();
    for ( int i = 0; i < computers; ++i )
    {
        EntryS e;
        if ( i < static_cast<int>( names.size() ) )
        {
            e.m_name = names[static_cast<size_t>( i )].m_name;
            e.m_nation = names[static_cast<size_t>( i )].m_nation;
        }
        else
        {
            const int k = i - static_cast<int>( names.size() );
            e.m_nation = extra[k % 5];
            const std::vector<std::string> team = teamNames( e.m_nation.c_str(), m_female, 14 + k, m_seed + static_cast<unsigned>( k ) * 7u );
            e.m_name = team.empty() ? std::string( "N.N." ) : team.back();
        }
        e.m_ratio = lo + ( hi - lo ) * static_cast<float>( i ) / static_cast<float>( std::max( computers - 1, 1 ) ) + rng.range( -0.004f, 0.004f );
        e.m_level = levelFor( m_index, e.m_ratio, m_ref );
        e.m_qual = m_ref * e.m_ratio * ( 1.0f + 0.006f * rng.normal() );
        m_field.push_back( e );
    }
    for ( int h = 0; h < m_players; ++h )
    {
        EntryS e;
        e.m_name = Race::humanName( h, m_players );
        e.m_human = h;
        m_field.push_back( e );
    }
    m_heats.clear();
    m_heat = 0;
    m_humansDone = 0;
    m_newBest = false;
    m_eventOver = false;
}

void XcSprint::setupRound( SportContextS &c )
{
    ( void )c;
    // The survivors in their order (best first), dealt into the heats in the snake: 1 2 3 4 / 8 7 6 5 / 9 10 11 12 ...
    std::vector<int> alive;
    if ( m_stage == StageE::QUARTER || ( m_stage == StageE::FINAL && m_quick == 1 ) )
    {
        std::vector<int> byQual( m_field.size() );
        std::iota( byQual.begin(), byQual.end(), 0 );
        std::sort( byQual.begin(), byQual.end(), [&]( int a, int b ) { return m_field[static_cast<size_t>( a )].m_qual < m_field[static_cast<size_t>( b )].m_qual; } );
        for ( int e : byQual )
            if ( m_field[static_cast<size_t>( e )].m_out == 4 && alive.size() < 24 ) alive.push_back( e );
        std::sort( alive.begin(), alive.end(), [&]( int a, int b ) { return m_field[static_cast<size_t>( a )].m_qual < m_field[static_cast<size_t>( b )].m_qual; } );
    }
    else
    {
        for ( size_t i = 0; i < m_field.size(); ++i )
            if ( m_field[i].m_out == 4 ) alive.push_back( static_cast<int>( i ) );
        std::sort( alive.begin(), alive.end(),
                   [&]( int a, int b )
                   {
                       const EntryS &x = m_field[static_cast<size_t>( a )], &y = m_field[static_cast<size_t>( b )];
                       return x.m_heatPlace != y.m_heatPlace ? x.m_heatPlace < y.m_heatPlace : x.m_heatTime < y.m_heatTime;
                   } );
    }
    const int heats = m_stage == StageE::QUARTER ? 4 : m_stage == StageE::SEMI ? 2 : 1;
    m_heats.assign( static_cast<size_t>( heats ), {} );
    for ( size_t k = 0; k < alive.size(); ++k )
    {
        const size_t row = k / static_cast<size_t>( heats ), col = k % static_cast<size_t>( heats );
        m_heats[row % 2 == 0 ? col : static_cast<size_t>( heats ) - 1 - col].push_back( alive[k] );
    }
    m_heat = 0;
}

void XcSprint::nextHeat( SportContextS &c )
{
    while ( m_heat < static_cast<int>( m_heats.size() ) )
    {
        const std::vector<int> &heat = m_heats[static_cast<size_t>( m_heat )];
        bool                    human = false;
        for ( int e : heat ) human = human || m_field[static_cast<size_t>( e )].m_human >= 0;
        if ( !human )
        {
            decideHeat( heat );
            ++m_heat;
            continue;
        }
        // The first player of the heat skis it; with two in one heat the second skis it afterwards.
        m_humanNow = -1;
        for ( int e : heat )
            if ( m_field[static_cast<size_t>( e )].m_human >= 0 && m_field[static_cast<size_t>( e )].m_heatTime <= 0.0f )
            {
                m_humanNow = m_field[static_cast<size_t>( e )].m_human;
                break;
            }
        if ( m_humanNow < 0 )
        {
            ++m_heat;
            continue;
        }
        lineUp( c, heat );
        m_phase = PhaseE::INTRO;
        m_phaseTime = 0.0f;
        return;
    }
    roundOver( c );
}

void XcSprint::teamSetup( SportContextS &c )
{
    // Six teams of two: five pairs spread over the computers' field (strong to weak) and the players' team. A pair is a skier of
    // the field and a team mate of his nation, shown by both surnames; the players' team skis as the first player's entry.
    const int        computers = 30 - m_players;
    std::vector<int> heat;
    for ( int i = 0; i < 5; ++i ) heat.push_back( ( computers - 1 ) * ( 2 * i + 1 ) / 10 );
    heat.push_back( computers );
    const std::vector<AthleteS> pool = pickAthletes( m_female, 200, m_seed * 131u + 17u );
    auto                        surname = []( const std::string &n )
    {
        const size_t sp = n.rfind( ' ' );
        return sp == std::string::npos ? n : n.substr( sp + 1 );
    };
    std::vector<bool> used( pool.size(), false );
    for ( size_t i = 0; i < m_field.size(); ++i )
    {
        EntryS    &e = m_field[i];
        const bool in = std::find( heat.begin(), heat.end(), static_cast<int>( i ) ) != heat.end();
        e.m_out = in ? 4 : 0;
        e.m_teamTime = 0.0f;
        e.m_heatTime = 0.0f;
        e.m_heatPlace = 0;
        if ( !in ) continue;
        if ( e.m_human >= 0 )
        {
            e.m_name = m_players > 1 ? L( "Spieler 1 / Spieler 2", "Player 1 / player 2" ) : L( "Du / Partner", "You / partner" );
            continue;
        }
        int best = -1;
        for ( size_t k = 0; k < pool.size(); ++k )
        {
            if ( used[k] || pool[k].m_name == e.m_name ) continue;
            if ( best < 0 ) best = static_cast<int>( k );
            if ( pool[k].m_nation == e.m_nation )
            {
                best = static_cast<int>( k );
                break;
            }
        }
        if ( best < 0 ) continue;
        used[static_cast<size_t>( best )] = true;
        e.m_name = surname( e.m_name ) + " / " + surname( pool[static_cast<size_t>( best )].m_name );
    }
    m_stage = StageE::FINAL;
    m_heats = { heat };
    m_heat = 0;
    m_leg = 0;
    m_humanNow = 0;
    teamLeg( c );
}

void XcSprint::teamLeg( SportContextS &c )
{
    const std::vector<int> &heat = m_heats[0];
    float                   lead = 1e9f;
    for ( int e : heat ) lead = std::min( lead, m_field[static_cast<size_t>( e )].m_teamTime );
    m_humanNow = m_players > 1 ? m_leg % 2 : 0;
    m_partnerLeg = false;
    if ( teamHumanLeg() )
    {
        // Each team's skier waits in the exchange zone his team's gap after the leader, then goes (a pursuit).
        lineUp( c, heat );
        for ( SkierS &s : m_sk ) s.m_delay = m_field[static_cast<size_t>( s.m_entry )].m_teamTime - lead;
        return;
    }
    // The computer partner's leg, decided by the times: every team's skier by his strength and the day's luck (the players'
    // partner skis as the field's middle).
    const float lo = m_difficulty <= 0 ? 1.060f : m_difficulty == 1 ? 1.018f : 0.985f;
    const float hi = m_difficulty <= 0 ? 1.160f : m_difficulty == 1 ? 1.090f : 1.045f;
    const float ref = m_ref * teamLegLength() / std::max( m_loop.m_length, 1.0f );
    Rng         rng( m_seed * 7u + static_cast<unsigned>( m_leg ) * 131u + 5u );
    for ( int e : heat )
    {
        EntryS &f = m_field[static_cast<size_t>( e )];
        f.m_teamTime += ref * ( f.m_human >= 0 ? 0.5f * ( lo + hi ) : f.m_ratio ) * ( 1.0f + 0.012f * rng.normal() );
        f.m_heatTime = f.m_teamTime;
    }
    std::vector<std::pair<float, int>> t;
    for ( int e : heat ) t.push_back( { m_field[static_cast<size_t>( e )].m_teamTime, e } );
    std::sort( t.begin(), t.end() );
    for ( size_t k = 0; k < t.size(); ++k ) m_field[static_cast<size_t>( t[k].second )].m_heatPlace = static_cast<int>( k ) + 1;
    for ( int e : heat )
        if ( m_field[static_cast<size_t>( e )].m_human >= 0 )
        {
            m_resultTime = m_field[static_cast<size_t>( e )].m_teamTime;
            m_resultPlace = m_field[static_cast<size_t>( e )].m_heatPlace;
        }
    m_resultAdvance = true;
    ++m_leg;
    m_partnerLeg = true;
    m_phase = PhaseE::RESULT;
    m_phaseTime = 0.0f;
}

void XcSprint::decideHeat( const std::vector<int> &heat )
{
    // By the times: the computers' qualifying form with the day's luck, the drafting's advantage for nobody.
    Rng                                rng( m_seed + static_cast<unsigned>( heat.front() ) * 977u + static_cast<unsigned>( m_stage ) * 131u );
    std::vector<std::pair<float, int>> times;
    for ( int e : heat )
    {
        EntryS &f = m_field[static_cast<size_t>( e )];
        f.m_heatTime = m_ref * f.m_ratio * ( 1.0f + 0.010f * rng.normal() );
        times.push_back( { f.m_heatTime, e } );
    }
    std::sort( times.begin(), times.end() );
    for ( size_t k = 0; k < times.size(); ++k ) m_field[static_cast<size_t>( times[k].second )].m_heatPlace = static_cast<int>( k ) + 1;
}

void XcSprint::roundOver( SportContextS &c )
{
    // Everybody's heat place is known: the first three of each heat go on (all six in the final decide the places).
    const int round = static_cast<int>( m_stage );
    for ( const std::vector<int> &heat : m_heats )
        for ( int e : heat )
        {
            EntryS &f = m_field[static_cast<size_t>( e )];
            if ( m_stage != StageE::FINAL && f.m_heatPlace > 3 ) f.m_out = round;
        }
    if ( m_stage == StageE::FINAL )
    {
        settle();
        m_phase = PhaseE::OVER;
        m_phaseTime = 0.0f;
        c.m_audio.cowbells( 4.0f );
        return;
    }
    m_stage = static_cast<StageE>( round + 1 );
    for ( EntryS &f : m_field )
        if ( f.m_out == 4 )
        {
            f.m_heatTime = 0.0f;
            f.m_heatPlace = 0;
        }
    setupRound( c );
    // With no player left in it the round is decided by the times, one round after the other, to the final.
    m_phase = PhaseE::INTRO;
    nextHeat( c );
}

void XcSprint::settle()
{
    // The places: the final's order 1 to 6, the semifinal's losers 7 to 12 by their heat place and time, the quarterfinal's
    // 13 to 24, the prologue's rest 25 to 30.
    int next = 1;
    for ( int round = 3; round >= 0; --round )
    {
        std::vector<int> group;
        for ( size_t i = 0; i < m_field.size(); ++i )
            if ( m_field[i].m_out == round || ( round == 3 && m_field[i].m_out == 4 ) ) group.push_back( static_cast<int>( i ) );
        std::sort( group.begin(), group.end(),
                   [&]( int a, int b )
                   {
                       const EntryS &x = m_field[static_cast<size_t>( a )], &y = m_field[static_cast<size_t>( b )];
                       if ( round == 0 ) return x.m_qual < y.m_qual;
                       return x.m_heatPlace != y.m_heatPlace ? x.m_heatPlace < y.m_heatPlace : x.m_heatTime < y.m_heatTime;
                   } );
        for ( int e : group ) m_field[static_cast<size_t>( e )].m_place = next++;
    }
}

int XcSprint::humanPlace( int human ) const
{
    if ( m_team ) human = 0;   // (the team sprint: both players ski for the first player's team)
    for ( const EntryS &e : m_field )
        if ( e.m_human == human ) return e.m_place > 0 ? e.m_place : e.m_qualPlace;
    return 0;
}

PodiumS XcSprint::podium() const
{
    PodiumS p;
    if ( m_phase != PhaseE::OVER ) return p;
    for ( int place = 1; place <= 3; ++place )
        for ( const EntryS &e : m_field )
            if ( e.m_place == place )
            {
                p.m_name[p.m_count] = e.m_name;
                p.m_nation[p.m_count] = e.m_nation;
                p.m_human[p.m_count] = e.m_human;
                ++p.m_count;
            }
    return p;
}

std::string XcSprint::stageName() const
{
    if ( m_team )
        return std::string( L( "Teamsprint  \xC2\xB7  Teilstrecke ", "Team sprint  \xC2\xB7  leg " ) ) +
               std::to_string( std::clamp( m_leg + ( m_phase == PhaseE::RESULT || m_phase == PhaseE::OVER ? 0 : 1 ), 1, 6 ) ) + "/6";
    switch ( m_stage )
    {
    case StageE::QUAL: return L( "Qualifikation", "Prologue" );
    case StageE::QUARTER: return L( "Viertelfinale", "Quarterfinal" );
    case StageE::SEMI: return L( "Halbfinale", "Semifinal" );
    default: return L( "Finale", "Final" );
    }
}

// ----------------------------------------------------------------------------------------------------------------------
// The heat

void XcSprint::lineUp( SportContextS &c, const std::vector<int> &heat )
{
    m_sk.assign( heat.size(), SkierS{} );
    m_order.clear();
    m_finished = 0;
    m_stopMask = 0u;
    m_fx.clear();
    m_time = 0.0f;
    m_board.begin();
    m_phaseTime = 0.0f;
    m_me = -1;
    m_ring.clear();
    m_closeReady = false;
    m_verdict = m_ovVerdict = m_lungeVerdict = CueVerdictE::NONE;
    m_verdictAge = m_ovAge = m_lungeAge = 9.0f;
    m_tuck = false;
    m_stickSide = 0;
    m_chase.reset();
    const bool  qual = m_stage == StageE::QUAL;
    // "Erste Schritte" starts on the last 420 m; --debug on the last 350 (to look at a heat's finish quickly).
    const float startS = m_tutorialOn ? std::max( 0.0f, m_loop.m_length - 420.0f )
                         : m_team     ? m_loop.m_length - teamLegLength()
                         : c.m_launch.m_debug ? std::max( 0.0f, m_loop.m_length - 350.0f ) : 0.0f;
    const int   n = static_cast<int>( heat.size() );
    Rng         rng( m_seed * 13u + static_cast<unsigned>( m_stage ) * 101u + static_cast<unsigned>( m_heat ) * 17u );
    for ( int i = 0; i < n; ++i )
    {
        SkierS &s = m_sk[static_cast<size_t>( i )];
        const EntryS &e = m_field[static_cast<size_t>( heat[static_cast<size_t>( i )] )];
        s.m_entry = heat[static_cast<size_t>( i )];
        s.m_human = !m_demo && e.m_human >= 0 && ( m_team ? teamHumanLeg() : e.m_human == m_humanNow );
        // The demo plays the first player's skier as a computer of the field's middle strength.
        s.m_level = e.m_human >= 0 ? levelFor( m_index, 0.5f * ( ( m_difficulty <= 0 ? 1.06f : m_difficulty == 1 ? 1.018f : 0.985f ) +
                                                                 ( m_difficulty <= 0 ? 1.16f : m_difficulty == 1 ? 1.09f : 1.045f ) ), m_ref )
                                           : e.m_level;
        if ( m_tutorialOn && e.m_human < 0 ) s.m_level *= 0.93f;
        s.m_err = rng.range( -0.04f, 0.04f );
        s.m_ovWait = rng.range( 3.0f, 8.0f );
        s.m_body = m_female ? 1 : 0;
        s.m_suit = e.m_human >= 0 ? ( e.m_human == 0 && m_design > 0 ? design( m_design ).m_suitA : e.m_human == 0 ? Color{ 30, 90, 210, 255 } : Color{ 200, 32, 40, 255 } )
                                  : nationSuit( e.m_nation );
        s.m_bib = i + 1;
        const int lane = qual ? 0 : i;
        s.m_lat = qual ? 0.0f : -2.5f + 1.0f * static_cast<float>( lane );
        s.m_latGoal = s.m_lat;
        s.m_b.m_s = startS + ( m_tutorialOn && e.m_human < 0 ? 8.0f + 3.0f * static_cast<float>( i ) : 0.0f );
        s.m_b.m_v = m_tutorialOn && e.m_human < 0 ? 4.0f : 0.0f;
        s.m_fig.snap();
        if ( s.m_human ) m_me = i;
        const SprintPointS p = m_loop.at( s.m_b.m_s );
        const Vector3      l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
        s.m_pos = p.m_pos + l * s.m_lat;
        s.m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    }
    if ( m_me < 0 )
        for ( int i = 0; i < n; ++i )
            if ( m_field[static_cast<size_t>( m_sk[static_cast<size_t>( i )].m_entry )].m_human >= 0 )
            {
                m_me = i;
                break;
            }
    if ( m_me < 0 ) m_me = 0;
    m_phase = PhaseE::INTRO;
}

const XcSprint::SkierS *XcSprint::focus() const
{
    if ( m_sk.empty() ) return nullptr;
    return &m_sk[static_cast<size_t>( std::clamp( m_me, 0, static_cast<int>( m_sk.size() ) - 1 ) )];
}

int XcSprint::ahead( int s ) const
{
    const SkierS &me = m_sk[static_cast<size_t>( s )];
    int           best = -1;
    float         bestGap = 3.0f;
    for ( size_t i = 0; i < m_sk.size(); ++i )
    {
        if ( static_cast<int>( i ) == s || m_sk[i].m_finish >= 0.0f || m_sk[i].m_fallT >= 0.0f ) continue;
        const float gap = m_sk[i].m_b.m_s - me.m_b.m_s;
        if ( gap > 0.3f && gap < bestGap && std::fabs( m_sk[i].m_lat - me.m_lat ) < 1.1f )
        {
            bestGap = gap;
            best = static_cast<int>( i );
        }
    }
    return best;
}

void XcSprint::slingshot( SkierS &s, float level, const SkierS &other )
{
    // Out to the free side with a burst: the next pushes count more while the draft's speed is carried past.
    const float limit = std::fabs( m_loop.at( s.m_b.m_s ).m_pos.z ) < 3.0f ? 5.5f : 3.2f;
    float       side = other.m_lat >= 0.0f ? -1.0f : 1.0f;
    if ( std::fabs( other.m_lat + side * 1.7f ) > limit ) side = -side;
    s.m_latGoal = clampf( other.m_lat + side * 1.7f, -limit, limit );
    s.m_boost = 1.0f + 0.9f * level;
    s.m_b.m_v *= 1.0f + 0.03f * level;
}

int XcSprint::placeNowOf( int s ) const
{
    // By the loop's progress, the finishers first.
    int place = 1;
    const SkierS &me = m_sk[static_cast<size_t>( s )];
    for ( size_t i = 0; i < m_sk.size(); ++i )
    {
        if ( static_cast<int>( i ) == s ) continue;
        const SkierS &o = m_sk[i];
        if ( me.m_finish >= 0.0f )
        {
            if ( o.m_finish >= 0.0f && o.m_finish < me.m_finish ) ++place;
        }
        else if ( o.m_finish >= 0.0f || o.m_b.m_s > me.m_b.m_s )
            ++place;
    }
    return place;
}

void XcSprint::raceStep( SportContextS &c, const InputS &in, float dt )
{
    const float L = m_loop.m_length;
    m_time += dt;
    const int n = static_cast<int>( m_sk.size() );
    // The player's controls: left and right in turn, the stick back for the tuck, the action for the ring.
    const int  zone = in.m_jump.m_balance > 0.5f ? 1 : in.m_jump.m_balance < -0.5f ? -1 : 0;
    bool       push = zone != 0 && zone != m_stickSide;
    int        side = zone;
    bool       tuck = in.m_jump.m_posture > 0.5f;
    const bool tap = in.m_jump.m_action;
    m_stickSide = zone;
    if ( push && assist( c, AssistE::POLE ) && m_me >= 0 ) side = m_sk[static_cast<size_t>( m_me )].m_b.m_side == 1 ? -1 : 1;
    // The physics at its own step, so that the pushes and the draft behave the same at any frame rate.
    const int steps = std::max( 1, static_cast<int>( dt / Step + 0.5f ) );
    const float h = dt / static_cast<float>( steps );
    // Draft, overtaking and the computers' pushes once a frame (they change slowly).
    for ( int i = 0; i < n; ++i )
    {
        SkierS &s = m_sk[static_cast<size_t>( i )];
        if ( s.m_finish >= 0.0f ) continue;
        // The team sprint: waiting in the exchange zone until the team mate comes in.
        if ( m_team && m_time < s.m_delay )
        {
            s.m_b.m_v = 0.0f;
            s.m_b.m_sinceStroke = 0.0f;
            continue;
        }
        // Down after a fall: the body slides to a stop, then he is up and on.
        if ( s.m_fallT >= 0.0f )
        {
            for ( int k = 0; k < steps; ++k )
            {
                s.m_fallT += h;
                s.m_b.m_v = std::max( 0.0f, s.m_b.m_v - 7.0f * h );
                s.m_b.m_s += s.m_b.m_v * h;
                s.m_b.m_sinceStroke += h;
            }
            s.m_b.m_push = 0.0f;
            if ( s.m_human ) m_tuck = false;
            if ( s.m_fallT >= SprintFall )
            {
                s.m_fallT = -1.0f;
                s.m_b.m_v = std::max( s.m_b.m_v, 1.5f );
            }
            continue;
        }
        // (COLDGOLD_FALL: the player thrown after so many seconds, to look at it.)
        if ( &s == focus() && !m_forcedFall && tumbleForcedAt() >= 0.0f && m_time >= tumbleForcedAt() )
        {
            m_forcedFall = true;
            s.m_fallT = 0.0f;
            s.m_fallV = s.m_b.m_v;
            continue;
        }
        const SprintPointS p = m_loop.at( s.m_b.m_s );
        const float        grade = p.m_grade;
        const int          a = ahead( i );
        // The draft: right behind (0.8 m) the air drags 30 % less, from 3 m nothing.
        if ( a >= 0 )
        {
            const float gap = m_sk[static_cast<size_t>( a )].m_b.m_s - s.m_b.m_s;
            s.m_draft = lerpf( 0.70f, 1.0f, clampf( ( gap - 0.8f ) / 2.2f, 0.0f, 1.0f ) );
            s.m_ovClock += dt;
            // Blocked: no room to pass without going round (a bump back to the other skier's speed).
            if ( gap < 0.9f && m_sk[static_cast<size_t>( a )].m_b.m_v < s.m_b.m_v ) s.m_b.m_v = m_sk[static_cast<size_t>( a )].m_b.m_v;
            if ( s.m_human ) tutorialEvent( c, "draft" );
        }
        else
        {
            s.m_draft = 1.0f;
            s.m_ovClock = 0.0f;
        }
        s.m_slip = std::max( 0.0f, s.m_slip - dt );
        // Sideways: towards where he wants to be; behind another he sits in his line, after a slingshot he passes.
        float want = s.m_latGoal;
        if ( a >= 0 && s.m_boost <= 1.0f ) want = m_sk[static_cast<size_t>( a )].m_lat;
        else if ( a < 0 && s.m_boost <= 1.0f ) want = s.m_latGoal * 0.9f;
        for ( const SkierS &o : m_sk )
        {
            // Someone down just ahead in his line: round him.
            const float gap = o.m_b.m_s - s.m_b.m_s;
            if ( o.m_fallT >= 0.0f && gap > -0.5f && gap < 8.0f && std::fabs( o.m_lat - s.m_lat ) < 1.3f )
                want = o.m_lat + ( o.m_lat >= 0.0f ? -1.6f : 1.6f );
        }
        s.m_lat = approach( s.m_lat, want, 1.6f, dt );
        if ( a < 0 && s.m_boost <= 1.0f ) s.m_latGoal = approach( s.m_latGoal, 0.0f, 0.4f, dt );
        // The pushes.
        bool  doPush = false;
        int   doSide = 1;
        bool  doTuck = false;
        if ( s.m_human )
        {
            doPush = push && !tuck;
            doSide = side;
            doTuck = tuck;
        }
        else
        {
            doTuck = grade < -0.045f && s.m_b.m_v > 7.0f;
            float when = s.m_b.beat( grade ) + s.m_err;
            if ( s.m_b.m_pulse > 180.0f ) when += 0.15f;
            if ( s.m_b.m_sour ) when += 0.3f;
            // The last 200 m: flat out, however high the pulse.
            if ( L - s.m_b.m_s < 200.0f ) when = std::min( when, s.m_b.beat( grade ) + 0.02f );
            doPush = !doTuck && s.m_b.m_sinceStroke >= when;
            doSide = s.m_b.m_side == 1 ? -1 : 1;
            // The computer's slingshot: after a while in the draft (sooner late in the race) when the other side is free.
            if ( a >= 0 )
            {
                const float wait = L - s.m_b.m_s < 350.0f ? 1.0f : s.m_ovWait;
                if ( s.m_ovClock > wait && L - s.m_b.m_s > 40.0f )
                {
                    slingshot( s, 0.6f + 0.4f * m_rng.uniform(), m_sk[static_cast<size_t>( a )] );
                    s.m_ovClock = 0.0f;
                    s.m_ovWait = m_rng.range( 4.0f, 10.0f );
                }
            }
        }
        if ( doPush )
        {
            const float boost = s.m_boost;
            const float beforeT = s.m_b.m_sinceStroke, beatT = s.m_b.beat( grade );
            s.m_b.stroke( doSide, grade, s.m_human ? m_window : 0.12f, s.m_human ? 1.0f : s.m_level, boost );
            s.m_boost = std::max( 1.0f, boost - 0.35f );
            if ( !s.m_human ) s.m_err = m_rng.range( -0.04f, 0.04f );
            if ( s.m_slip > 0.0f ) s.m_b.m_push *= 0.7f;
            if ( s.m_human )
            {
                m_verdict = s.m_b.m_timing == 2 ? CueVerdictE::WRONG_SIDE : cueJudge( beatT - beforeT, { m_window, m_window + 0.12f, 0.0f, 0.0f } );
                m_verdictAge = 0.0f;
                tutorialEvent( c, s.m_b.m_timing == 0 ? "stroke_ok" : "stroke" );
                if ( !m_demo ) rumble( s.m_b.m_timing == 0 ? 0.15f : 0.0f, s.m_b.m_timing == 0 ? 0.35f : 0.12f, 0.08f );
                if ( s.m_b.m_timing == 2 ) m_chase.bump( 0.2f );
            }
        }
        if ( s.m_human ) m_tuck = doTuck;
        // The physics.
        for ( int k = 0; k < steps; ++k )
        {
            const float g = m_loop.at( s.m_b.m_s ).m_grade;
            s.m_b.step( h, g, s.m_draft, doTuck, s.m_human ? careerBoost().m_glide : 1.0f );
        }
        // The player's overtaking ring: a tap as it closes slingshots him, a tap off it costs a stumble, no tap keeps him
        // behind. A tap sets the ring back, so that it cannot be hammered.
        if ( s.m_human && tap && a >= 0 && L - s.m_b.m_s > 40.0f )
        {
            const float until = OvCycle - std::fmod( s.m_ovClock, OvCycle );
            if ( until < 1.05f || std::fmod( s.m_ovClock, OvCycle ) < 0.25f )
            {
                const float u = until < 1.05f ? until : -std::fmod( s.m_ovClock, OvCycle );
                m_ovVerdict = cueJudge( u, cueWindow( m_difficulty ) );
                m_ovAge = 0.0f;
                if ( m_ovVerdict == CueVerdictE::PERFECT || m_ovVerdict == CueVerdictE::GOOD )
                {
                    slingshot( s, m_ovVerdict == CueVerdictE::PERFECT ? 1.0f : 0.6f, m_sk[static_cast<size_t>( a )] );
                    tutorialEvent( c, "overtake" );
                    c.m_audio.clack( 0.8f );
                    if ( !m_demo ) rumble( 0.4f, 0.6f, 0.15f );
                }
                else if ( m_sk[static_cast<size_t>( a )].m_b.m_s - s.m_b.m_s < 1.0f )
                {
                    // Right on his tails: the ski tips catch in his, and down he goes.
                    s.m_fallT = 0.0f;
                    s.m_fallV = s.m_b.m_v;
                    s.m_b.m_push = 0.0f;
                    m_chase.bump( 0.4f );
                    commentary().react( ReactE::FALL );
                    if ( !m_demo ) rumble( 0.7f, 0.9f, 0.35f );
                }
                else
                {
                    s.m_b.m_v *= 0.97f;
                    s.m_slip = 0.8f;
                    m_chase.bump( 0.25f );
                    if ( !m_demo ) rumble( 0.0f, 0.4f, 0.12f );
                }
                s.m_ovClock = 0.0f;
            }
        }
        // The lunge: the ring closes as the line comes; a tap in it gains a few hundredths. A computer lunges well.
        const float toLine = L - s.m_b.m_s;
        if ( !s.m_lungeDone )
        {
            if ( s.m_human )
            {
                const float until = toLine / std::max( s.m_b.m_v, 1.0f );
                if ( toLine < LungeReach ) tutorialEvent( c, "lunge_near" );
                if ( tap && toLine < LungeReach && until < 1.1f )
                {
                    m_lungeVerdict = cueJudge( until, cueWindow( m_difficulty ) );
                    m_lungeAge = 0.0f;
                    // (In the team sprint the ring is the exchange: a clean touch in the zone saves more than a lunge.)
                    s.m_lunged = m_lungeVerdict == CueVerdictE::PERFECT ? ( m_team ? 0.40f : 0.07f )
                                 : m_lungeVerdict == CueVerdictE::GOOD  ? ( m_team ? 0.20f : 0.035f )
                                                                        : 0.0f;
                    s.m_lungeDone = true;
                    tutorialEvent( c, "lunge" );
                    if ( !m_demo ) rumble( 0.3f, 0.5f, 0.12f );
                }
                else if ( toLine < 1.5f && assist( c, AssistE::LUNGE ) )
                {
                    // With the help the lunge is made for him, not quite as well.
                    m_lungeVerdict = CueVerdictE::GOOD;
                    m_lungeAge = 0.0f;
                    s.m_lunged = m_team ? 0.20f : 0.035f;
                    s.m_lungeDone = true;
                }
            }
            else if ( toLine < 1.5f )
            {
                s.m_lunged = m_team ? 0.10f + 0.25f * m_rng.uniform() : 0.015f + 0.05f * m_rng.uniform();
                s.m_lungeDone = true;
            }
        }
        // Over the line.
        if ( s.m_b.m_s >= L )
        {
            const float over = ( s.m_b.m_s - L ) / std::max( s.m_b.m_v, 1.0f );
            s.m_finish = std::max( 0.1f, m_time - over - s.m_lunged );
            m_order.push_back( i );
            ++m_finished;
            if ( s.m_human )
            {
                m_cheer = 1.0f;
                c.m_audio.cowbells( 4.0f );
                tutorialEvent( c, "finish" );
                if ( !m_demo ) rumble( 0.5f, 0.6f, 0.25f );
            }
        }
        // The positions in the world.
        const SprintPointS q = m_loop.at( s.m_b.m_s );
        const Vector3      l = { -q.m_fwd.z, 0.0f, q.m_fwd.x };
        s.m_pos = q.m_pos + l * s.m_lat;
        s.m_yaw = std::atan2( q.m_fwd.x, q.m_fwd.z );
    }
    // After the line they glide out (the figures pose themselves) and stop with a hockey stop: a sheet of snow off
    // the skis, once each (SnowFx).
    for ( size_t i = 0; i < m_sk.size(); ++i )
    {
        SkierS &s = m_sk[i];
        if ( s.m_finish >= 0.0f )
        {
            s.m_b.m_v = approach( s.m_b.m_v, 0.0f, 2.2f, dt );
            s.m_b.m_s += s.m_b.m_v * dt;
            const SprintPointS q = m_loop.at( s.m_b.m_s );
            const Vector3      l = { -q.m_fwd.z, 0.0f, q.m_fwd.x };
            s.m_pos = q.m_pos + l * s.m_lat;
            s.m_b.m_sinceStroke += dt;
            const unsigned bit = 1u << ( i % 32u );
            if ( s.m_b.m_v < 5.0f && s.m_b.m_v > 1.5f && !( m_stopMask & bit ) )
            {
                m_fx.hockeyStop( s.m_pos, q.m_fwd * ( s.m_b.m_v * 1.6f ) );
                m_stopMask |= bit;
            }
        }
    }
    m_fx.update( dt );
    for ( int i = 0; i < n; ++i ) m_sk[static_cast<size_t>( i )].m_place = placeNowOf( i );
}

void XcSprint::heatOver( SportContextS &c )
{
    // The times of the skiers into their entries; the heat's places.
    const bool  qual = m_stage == StageE::QUAL;
    const int   n = static_cast<int>( m_sk.size() );
    std::vector<std::pair<float, int>> times;
    if ( m_team )
    {
        // The team sprint: each team's time after this leg (its skier started his team's gap after the leader).
        float lead = 1e9f;
        for ( const SkierS &s : m_sk ) lead = std::min( lead, m_field[static_cast<size_t>( s.m_entry )].m_teamTime );
        for ( const SkierS &s : m_sk )
        {
            EntryS &e = m_field[static_cast<size_t>( s.m_entry )];
            e.m_teamTime = lead + s.m_finish;
            e.m_heatTime = e.m_teamTime;
        }
        ++m_leg;
        if ( m_leg >= 6 && !m_demo )
        {
            // The team's best time on the course.
            const EntryS &me = m_field[static_cast<size_t>( m_sk[static_cast<size_t>( m_me )].m_entry )];
            RecordS      &rec = c.m_settings.record( "xcteam", m_spec.m_name );
            if ( me.m_human >= 0 && ( rec.m_time <= 0.0f || me.m_teamTime < rec.m_time ) )
            {
                rec.m_time = me.m_teamTime;
                m_newBest = true;
                c.m_settings.logRecord( std::string( "xcteam:" ) + m_spec.m_name, me.m_teamTime );
                c.m_audio.fanfare( false );
            }
        }
    }
    for ( int i = 0; i < n && !m_team; ++i )
    {
        const SkierS &s = m_sk[static_cast<size_t>( i )];
        EntryS       &e = m_field[static_cast<size_t>( s.m_entry )];
        // The first run of a heat fixes the computers' times; each player's own run fixes his.
        const bool mine = e.m_human == m_humanNow && e.m_human >= 0;
        if ( qual )
        {
            if ( mine ) e.m_qual = s.m_finish;
        }
        else if ( e.m_human < 0 ? e.m_heatTime <= 0.0f : mine )
            e.m_heatTime = s.m_finish;
    }
    if ( qual )
    {
        ++m_humansDone;
        // The prologue's table: the field's times so far.
        std::vector<int> order( m_field.size() );
        std::iota( order.begin(), order.end(), 0 );
        std::sort( order.begin(), order.end(), [&]( int a, int b ) { return m_field[static_cast<size_t>( a )].m_qual < m_field[static_cast<size_t>( b )].m_qual; } );
        // Players not yet through have no time: they go last for now.
        for ( size_t k = 0; k < order.size(); ++k )
        {
            EntryS &e = m_field[static_cast<size_t>( order[k] )];
            e.m_qualPlace = static_cast<int>( k ) + 1;
            if ( e.m_human >= 0 && e.m_qual <= 0.0f ) e.m_qualPlace = 0;
        }
        for ( EntryS &e : m_field )
            if ( e.m_human >= 0 && e.m_qual <= 0.0f ) e.m_qual = 1e6f;
        std::sort( order.begin(), order.end(), [&]( int a, int b ) { return m_field[static_cast<size_t>( a )].m_qual < m_field[static_cast<size_t>( b )].m_qual; } );
        for ( size_t k = 0; k < order.size(); ++k ) m_field[static_cast<size_t>( order[k] )].m_qualPlace = static_cast<int>( k ) + 1;
        const EntryS &me = m_field[static_cast<size_t>( m_sk[static_cast<size_t>( m_me )].m_entry )];
        m_resultTime = me.m_qual;
        m_resultPlace = me.m_qualPlace;
        m_resultAdvance = me.m_qualPlace <= ( m_quick == 1 ? 12 : 24 );
        if ( me.m_human >= 0 && me.m_qualPlace == 1 ) unlockAchievement( c.m_settings, "XCSPRINT_QUAL" );
        // The best time of the course.
        if ( !m_demo && me.m_human >= 0 )
        {
            RecordS &rec = c.m_settings.record( "xcsprint", m_spec.m_name );
            if ( me.m_qual > 0.0f && me.m_qual < 1e5f && ( rec.m_time <= 0.0f || me.m_qual < rec.m_time ) )
            {
                rec.m_time = me.m_qual;
                m_newBest = true;
                c.m_settings.logRecord( std::string( "xcsprint:" ) + m_spec.m_name, me.m_qual );
                steamScore( std::string( "xcsprint:" ) + m_spec.m_name, static_cast<int>( me.m_qual * 1000.0f ), true );
                c.m_audio.fanfare( false );
            }
        }
    }
    else
    {
        // The heat's places: the computers' times (from the first run) and the players' own.
        const std::vector<int> &heat = m_heats[static_cast<size_t>( m_heat )];
        std::vector<std::pair<float, int>> t;
        for ( int e : heat ) t.push_back( { m_field[static_cast<size_t>( e )].m_heatTime > 0.0f ? m_field[static_cast<size_t>( e )].m_heatTime : 1e6f, e } );
        std::sort( t.begin(), t.end() );
        for ( size_t k = 0; k < t.size(); ++k ) m_field[static_cast<size_t>( t[k].second )].m_heatPlace = static_cast<int>( k ) + 1;
        const EntryS &me = m_field[static_cast<size_t>( m_sk[static_cast<size_t>( m_me )].m_entry )];
        m_resultTime = me.m_heatTime;
        m_resultPlace = me.m_heatPlace;
        m_resultAdvance = m_stage == StageE::FINAL || me.m_heatPlace <= 3;
        if ( m_stage == StageE::FINAL && me.m_human >= 0 && !m_team ) unlockAchievement( c.m_settings, "XCSPRINT_FINAL" );
    }
    // A close finish for the photo: two within a tenth among the first four.
    if ( !qual && ( !m_team || m_leg >= 6 ) && m_ring.size() > 8 && m_order.size() >= 2 )
    {
        std::vector<int> ord = m_order;
        std::sort( ord.begin(), ord.end(), [&]( int a, int b ) { return m_sk[static_cast<size_t>( a )].m_finish < m_sk[static_cast<size_t>( b )].m_finish; } );
        for ( size_t k = 0; k + 1 < ord.size() && k < 3; ++k )
        {
            const SkierS &f = m_sk[static_cast<size_t>( ord[k] )], &l = m_sk[static_cast<size_t>( ord[k + 1] )];
            const float   margin = l.m_finish - f.m_finish;
            if ( margin < PhotoFinishMargin || ( c.m_launch.m_photoFinish && k == 0 ) )
            {
                m_close = {};
                m_close.m_margin = margin;
                m_close.m_nameA = m_field[static_cast<size_t>( f.m_entry )].m_name;
                m_close.m_nameB = m_field[static_cast<size_t>( l.m_entry )].m_name;
                m_close.m_timeA = f.m_finish;
                m_close.m_timeB = l.m_finish;
                m_closeFrom = std::max( f.m_finish - 1.0f, m_ring.front().m_t );
                m_close.m_span = ( l.m_finish + 0.6f ) - m_closeFrom;
                m_close.m_scanFrom = f.m_finish - 0.05f - m_closeFrom;
                m_close.m_scanTo = l.m_finish + 0.30f - m_closeFrom;
                m_close.m_stretch = 8.0f;
                m_closeReady = true;
                break;
            }
        }
    }
    m_phase = PhaseE::RESULT;
    m_phaseTime = 0.0f;
    m_cheer = 1.0f;
}

bool XcSprint::takeCloseFinish( CloseFinishS &out )
{
    if ( !m_closeReady ) return false;
    m_closeReady = false;
    out = m_close;
    return true;
}

Vector3 XcSprint::finishLinePoint() const
{
    return m_linePoint;
}

// ----------------------------------------------------------------------------------------------------------------------
// The frame

void XcSprint::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_verdictAge += dt;
    m_ovAge += dt;
    m_lungeAge += dt;
    if ( in.m_back ) m_done = true;
    const bool action = in.m_jump.m_action || in.m_accept;
    // The demo presses what the player would.
    const bool go = m_demo ? m_phaseTime > 1.5f : action;
    switch ( m_phase )
    {
    case PhaseE::INTRO:
        tutorialEvent( c, "race_ready" );
        if ( go && m_phaseTime > 0.3f )
        {
            m_phase = PhaseE::RACE;
            m_phaseTime = 0.0f;
            for ( SkierS &s : m_sk )
                if ( s.m_b.m_v < 2.0f ) s.m_b.m_v = 2.0f;
            c.m_audio.beep( true );
            tutorialEvent( c, "go" );
        }
        break;
    case PhaseE::RACE:
    {
        tutorialEvent( c, "skiing" );
        raceStep( c, in, dt );
        // The television's splits: the first skier of the heat at each point is the leader the player is held against.
        if ( m_me >= 0 && m_loop.m_length > 1.0f )
            for ( size_t i = 0; i < m_sk.size(); ++i )
            {
                const SkierS &k = m_sk[i];
                const float   at = std::min( 1.0f, k.m_b.m_s / m_loop.m_length );
                if ( static_cast<int>( i ) == m_me )
                    m_board.player( at, m_time );
                else if ( k.m_entry >= 0 )
                    m_board.note( at, m_time, m_field[static_cast<size_t>( k.m_entry )].m_name );
            }
        // The last seconds for the photo finish's replay.
        {
            m_ring.emplace_back();
            FrameS &f = m_ring.back();
            f.m_t = m_time;
            for ( size_t i = 0; i < m_sk.size() && i < 6; ++i )
            {
                f.m_in[i] = figureIn( m_sk[i] );
                f.m_on[i] = true;
            }
            while ( m_ring.size() > 2 && m_ring.front().m_t < m_time - 4.0f ) m_ring.erase( m_ring.begin() );
        }
        // Never stuck: a skier that does not finish is out of time.
        if ( m_time > 900.0f )
            for ( SkierS &s : m_sk )
                if ( s.m_finish < 0.0f )
                {
                    s.m_finish = 900.0f + static_cast<float>( s.m_entry );
                    ++m_finished;
                }
        // Over: everybody over the line and a moment of gliding out (the prologue and the heats alike).
        if ( m_finished >= static_cast<int>( m_sk.size() ) )
        {
            float last = 0.0f;
            for ( const SkierS &s : m_sk ) last = std::max( last, s.m_finish );
            if ( m_time > last + 1.8f || m_time > 900.0f ) heatOver( c );
        }
        break;
    }
    case PhaseE::RESULT:
        if ( m_phaseTime > ( m_demo ? 5.0f : 0.8f ) && ( m_demo || action ) )
        {
            if ( m_stage == StageE::QUAL )
            {
                if ( m_humansDone < m_players )
                {
                    m_humanNow = m_humansDone;
                    lineUp( c, { 29 - ( m_players - 1 ) + m_humansDone } );
                }
                else
                {
                    // All players through the prologue: the best 24 go on (the rest of the event runs by the times when no
                    // player is among them).
                    if ( m_quick == 1 )
                    {
                        // The short form: the prologue and the final. Six start: the players among the first twelve of the
                        // prologue, the rest of the places the best computers' (the final is decided as in the long form).
                        std::vector<int> byQual( m_field.size() );
                        std::iota( byQual.begin(), byQual.end(), 0 );
                        std::sort( byQual.begin(), byQual.end(), [&]( int a, int b ) { return m_field[static_cast<size_t>( a )].m_qualPlace < m_field[static_cast<size_t>( b )].m_qualPlace; } );
                        int through = 0;
                        for ( EntryS &e : m_field ) e.m_out = 0;
                        for ( int i : byQual )
                            if ( m_field[static_cast<size_t>( i )].m_human >= 0 && m_field[static_cast<size_t>( i )].m_qualPlace <= 12 && through < 6 )
                            {
                                m_field[static_cast<size_t>( i )].m_out = 4;
                                ++through;
                            }
                        for ( int i : byQual )
                            if ( m_field[static_cast<size_t>( i )].m_human < 0 && through < 6 )
                            {
                                m_field[static_cast<size_t>( i )].m_out = 4;
                                ++through;
                            }
                        m_stage = StageE::FINAL;
                    }
                    else
                    {
                        for ( EntryS &e : m_field )
                            if ( e.m_qualPlace > 24 ) e.m_out = 0;
                        m_stage = StageE::QUARTER;
                    }
                    setupRound( c );
                    nextHeat( c );
                }
            }
            else if ( m_team )
            {
                // The team sprint: the next leg, or the result after the sixth.
                if ( m_leg < 6 )
                    teamLeg( c );
                else
                    roundOver( c );
            }
            else
            {
                // Another player of the same heat, else the next heat of the round.
                const std::vector<int> &heat = m_heats[static_cast<size_t>( m_heat )];
                bool                    more = false;
                for ( int e : heat )
                    if ( m_field[static_cast<size_t>( e )].m_human >= 0 && m_field[static_cast<size_t>( e )].m_heatTime <= 0.0f ) more = true;
                if ( !more ) ++m_heat;
                // A heat of two players with the first one through: the second skis it now; else the next heat.
                nextHeat( c );
            }
            if ( m_tutorialOn && m_phase != PhaseE::INTRO ) m_done = true;
        }
        break;
    case PhaseE::OVER:
        if ( m_phaseTime > 1.5f && ( action || ( m_demo && m_phaseTime > 6.0f ) ) )
        {
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
            {
                m_seed += 1013u;
                newEvent();
                m_stage = StageE::QUAL;
                m_humanNow = 0;
                if ( m_team )
                    teamSetup( c );
                else
                    lineUp( c, { 29 - ( m_players - 1 ) } );
            }
        }
        break;
    }
    // The crowd, the snow, the sound.
    const SkierS *f = focus();
    const float   v = f ? f->m_b.m_v : 0.0f;
    m_cheer = approach( m_cheer, m_phase == PhaseE::RESULT || m_phase == PhaseE::OVER ? 1.0f : 0.5f, 1.5f, dt );
    // Every figure poses itself (a stage of six).
    for ( SkierS &s : m_sk ) poseSkier( c.m_figure, s, dt );
    updateCamera( dt );
    if ( f ) m_fans.react( f->m_pos, 0.6f );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    {
        // The starter's arm through the wait at the line and down at the go; the coaches shout the heat on.
        SidelineCueS cue;
        cue.m_focus = f ? f->m_pos : m_linePoint;
        cue.m_excite = m_phase == PhaseE::RACE ? 0.7f : m_phase == PhaseE::RESULT ? 0.9f : 0.1f;
        cue.m_signal = m_phase == PhaseE::INTRO || m_phase == PhaseE::START ? std::min( m_phaseTime / 2.0f, 0.99f )
                       : m_phase == PhaseE::RACE && m_phaseTime < 2.5f ? 1.0f + m_phaseTime : -1.0f;
        cue.m_between = false;
        m_people.update( c.m_figure, cue, m_cam.position, dt );
    }
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float fast = clampf( v / 14.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + 0.35f * fast * fast, 0.3f + 0.4f * fast );
    c.m_audio.setSkis( m_phase == PhaseE::RACE ? 0.12f + 0.3f * fast : 0.0f, 0.0f );
    c.m_audio.setCrowd( 0.35f, m_cheer );
}

BiathleteInS XcSprint::figureIn( const SkierS &s ) const
{
    BiathleteInS in;
    in.m_pos = s.m_pos;
    in.m_yaw = s.m_yaw;
    in.m_body = s.m_body;
    in.m_act = m_phase == PhaseE::INTRO ? BiathleteActE::START : BiathleteActE::SKATE;
    in.m_actTime = m_phaseTime;
    in.m_v = s.m_b.m_v;
    const SprintPointS p = m_loop.at( s.m_b.m_s );
    in.m_grade = p.m_grade;
    in.m_gradeAhead = m_loop.at( s.m_b.m_s + 4.0f ).m_grade;
    const SprintPointS a = m_loop.at( s.m_b.m_s - 1.5f ), b = m_loop.at( s.m_b.m_s + 1.5f );
    float              d = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
    d = std::atan2( std::sin( d ), std::cos( d ) );
    in.m_curve = d / 3.0f;
    in.m_sinceStroke = s.m_b.m_sinceStroke;
    in.m_beat = s.m_b.beat( p.m_grade );
    in.m_side = s.m_b.m_side;
    in.m_strokes = s.m_b.m_strokes;
    in.m_tuck = s.m_human && m_tuck;
    in.m_toLine = s.m_finish >= 0.0f ? 99.0f : m_loop.m_length - s.m_b.m_s;
    in.m_pulse = s.m_b.m_pulse;
    in.m_tired = s.m_b.m_sour ? 1.0f : clampf( ( s.m_b.m_pulse - 168.0f ) / 20.0f, 0.0f, 0.8f );
    if ( s.m_fallT >= 0.0f )
    {
        in.m_fallT = s.m_fallT;
        in.m_fallUpBy = SprintFall - 0.3f;
        in.m_fallVel = p.m_fwd * s.m_fallV;
        in.m_fallSide = s.m_lat >= 0.0f ? 1.0f : -1.0f;
        in.m_ground = []( const void *d, float x, float z ) { return static_cast<const XcSprint *>( d )->m_terrain.ground( x, z ); };
        in.m_groundOf = this;
    }
    // Through the line: the feelings by the place in the heat (Cheer.h) as he glides out - the winner's joy, the
    // second's relief (both go on), the others' disappointment.
    if ( s.m_finish >= 0.0f && m_sk.size() > 1 )   // (a heat; the qualification's lone run has no place yet)
    {
        int place = 1;
        for ( const SkierS &o : m_sk )
            if ( &o != &s && o.m_finish >= 0.0f && o.m_finish < s.m_finish ) ++place;
        in.m_feel = static_cast<int>( place == 1 ? CheerResultE::WIN : place == 2 ? CheerResultE::PODIUM : CheerResultE::POOR );
        in.m_feelT = m_time - s.m_finish - 1.0f + ( m_phase == PhaseE::RESULT ? m_phaseTime : 0.0f );   // (the heat's
                                                                                                         // clock stops)
    }
    return in;
}

void XcSprint::poseSkier( const Figure &figure, SkierS &s, float dt )
{
    if ( !figure.ready() ) return;
    s.m_fig.update( figure, figureIn( s ), dt );
    m_fx.tracks().addPair( static_cast<int>( &s - m_sk.data() ), s.m_fig.m_ski, s.m_fig.m_world, dt > 0.0f, { 0.022f, 0.0f, 0.8f } );
}

void XcSprint::updateCamera( float dt )
{
    const SkierS *f = focus();
    if ( !f ) return;
    const Vector3 fwd = { std::sin( f->m_yaw ), 0.0f, std::cos( f->m_yaw ) };
    ChaseSpecS    spec;
    spec.m_up = 1.55f;
    spec.m_back = 4.3f;
    spec.m_side = 0.4f;
    spec.m_lookAhead = 8.0f;
    spec.m_lookUp = 0.85f;
    spec.m_vSlow = 3.0f;
    spec.m_vFast = 11.0f;
    spec.m_fovSlow = 58.0f;
    spec.m_fovFast = 68.0f;
    spec.m_sway = 0.10f;
    spec.m_bank = 0.10f;
    ChaseSubjectS sub;
    sub.m_pos = f->m_pos;
    sub.m_fwd = fwd;
    sub.m_speed = f->m_b.m_v;
    sub.m_sway = ( m_tuck && f->m_human ) || f->m_finish >= 0.0f ? 0.0f
                 : static_cast<float>( f->m_b.m_side ) * std::cos( clampf( f->m_b.m_sinceStroke / std::max( f->m_b.beat( 0.0f ), 0.3f ), 0.0f, 1.0f ) * Pi );
    const SprintPointS a = m_loop.at( f->m_b.m_s - 1.5f ), b = m_loop.at( f->m_b.m_s + 1.5f );
    float              turn = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
    turn = std::atan2( std::sin( turn ), std::cos( turn ) );
    sub.m_roll = clampf( turn * 4.0f, -0.6f, 0.6f );
    ChaseWantS want = m_chase.follow( spec, sub, dt );
    if ( f->m_finish >= 0.0f && m_phase != PhaseE::INTRO )
    {
        // After the line: beside him, the stands behind.
        want.m_pos = f->m_pos + Vector3{ 2.0f, 2.2f, 7.0f };
        want.m_target = f->m_pos + Vector3{ 0.0f, 1.0f, 0.0f };
        want.m_fov = 50.0f;
        want.m_rate = 2.0f;
        want.m_posRate = 2.0f;
    }
    m_chase.update( want, dt );
    if ( m_replayT < 0.0f )
    {
        m_cam = m_chase.camera();
        m_cam.position.y = std::max( m_cam.position.y, m_terrain.ground( m_cam.position.x, m_cam.position.z ) + 0.9f );
    }
}

void XcSprint::replayAt( SportContextS &c, float t )
{
    if ( t < 0.0f || m_ring.size() < 2 )
    {
        if ( m_replayT >= 0.0f ) m_chase.reset();
        m_replayT = -1.0f;
        m_replayLast = -1.0f;
        return;
    }
    // The recorded moments the time falls between; the figures are stepped from where they were to there.
    const float at = m_closeFrom + t;
    if ( m_replayLast < 0.0f )
    {
        m_replayLast = m_closeFrom;
        for ( Biathlete &b : m_replayFig ) b.snap();
    }
    size_t i = 1;
    while ( i + 1 < m_ring.size() && m_ring[i].m_t < at ) ++i;
    const FrameS &p = m_ring[i - 1], &q = m_ring[i];
    const float   f = clampf( ( at - p.m_t ) / std::max( q.m_t - p.m_t, 1e-4f ), 0.0f, 1.0f );
    const float   dt = std::max( at - m_replayLast, 0.0f );
    m_replayLast = at;
    for ( size_t k = 0; k < m_sk.size() && k < 6; ++k )
    {
        BiathleteInS in = p.m_in[k];
        in.m_pos = Vector3Lerp( p.m_in[k].m_pos, q.m_in[k].m_pos, f );
        in.m_yaw = lerpf( p.m_in[k].m_yaw, q.m_in[k].m_yaw, f );
        in.m_v = lerpf( p.m_in[k].m_v, q.m_in[k].m_v, f );
        in.m_sinceStroke = f < 0.5f ? p.m_in[k].m_sinceStroke : q.m_in[k].m_sinceStroke;
        in.m_strokes = f < 0.5f ? p.m_in[k].m_strokes : q.m_in[k].m_strokes;
        in.m_toLine = lerpf( p.m_in[k].m_toLine, q.m_in[k].m_toLine, f );
        if ( c.m_figure.ready() ) m_replayFig[k].update( c.m_figure, in, dt );
    }
    m_replayT = t;
    // The camera: at the line, from the infield side (away from the stands, inside the arch's posts), low, the line across
    // the picture's middle.
    const SprintPointS line = m_loop.at( 0.0f );
    const Vector3      out = { -line.m_fwd.z, 0.0f, line.m_fwd.x };
    m_linePoint = line.m_pos;
    m_cam.position = line.m_pos + out * 6.4f + Vector3{ 0.0f, 1.1f, 0.0f };
    m_cam.target = line.m_pos + Vector3{ 0.0f, 0.9f, 0.0f };
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = 38.0f;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

// ----------------------------------------------------------------------------------------------------------------------
// The menu's entry

namespace
{

/** @return how many places there are: the courses, then the same courses for the team sprint */
int xcSprintPlaces()
{
    return 2 * static_cast<int>( sprintCourses().size() );
}

/**
 * @param[in] place  a place
 * @return its course
 */
const SprintCourseS &sprintCourseOf( int place )
{
    return sprintCourses()[static_cast<size_t>( std::max( place, 0 ) ) % sprintCourses().size()];
}

/**
 * @param[in] place  a place
 * @return its name
 */
std::string xcSprintPlaceName( int place )
{
    return std::string( sprintCourseOf( place ).m_name ) + ( place >= static_cast<int>( sprintCourses().size() ) ? L( "  \xC2\xB7  Teamsprint", "  \xC2\xB7  team sprint" ) : "" );
}

/**
 * @param[in] place  a place
 * @return its resort and nation for the place chooser
 */
std::string xcSprintResort( int place )
{
    const ResortS &r = resortByKey( sprintCourseOf( place ).m_resort );
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

/**
 * @param[in] place  a place
 * @return its course's own light (WeatherE), the team sprint's too
 */
int xcSprintLight( int place )
{
    return sprintCourseOf( place ).m_light;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the sprint
 */
std::unique_ptr<Sport> xcSprintMake( SportContextS &c, int place )
{
    return std::make_unique<XcSprint>( c, place );
}

/**
 * @param[in] s      the settings
 * @param[in] place  the place
 * @return the menu's line on the place
 */
std::string xcSprintLine( const SettingsS &s, int place )
{
    const SprintCourseS &sp = sprintCourseOf( place );
    const bool           team = place >= static_cast<int>( sprintCourses().size() );
    std::string          line = std::string( sp.note() ) + ( team ? L( " \xC2\xB7 Teamsprint: sechs Teams zu zweit, sechs Teilstrecken im Wechsel, \xC3\x9C" "bergabe am Ring",
                                                                       " \xC2\xB7 team sprint: six teams of two, six legs in turn, the exchange on the ring" )
                                                                    : L( " \xC2\xB7 Qualifikation, Viertel-, Halbfinale, Finale", " \xC2\xB7 prologue, quarter-, semifinal, final" ) );
    const float          best = s.best( team ? "xcteam" : "xcsprint", sp.m_name ).m_time;
    if ( best > 0.0f ) line += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings
 * @return the menu's line on the controls
 */
std::string xcSprintHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return std::string( gamepad ? L( "Stick links/rechts", "Stick left/right" ) : L( "Pfeile links/rechts", "Arrows left/right" ) ) +
           L( " im Takt des Rings   \xC2\xB7   ", " as the ring closes   \xC2\xB7   " ) + act +
           L( ": \xC3\x9C" "berholen, wenn der Ring im Windschatten sich schlie\xC3\x9Ft, und der Ausfallschritt am Ziel",
              ": overtake as the ring in the draft closes, and the lunge at the line" );
}

}   // namespace

std::string XcSprint::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const std::string sticks = c.m_gamepad ? L( "Stick links und rechts", "Stick left and right" ) : L( "Pfeile links und rechts", "Arrows left and right" );
    const SkierS     *f = focus();
    if ( m_phase == PhaseE::INTRO ) return act + L( ": Start", ": start" );
    if ( m_phase != PhaseE::RACE || !f ) return "";
    if ( f->m_fallT >= 0.0f )
        return L( "Gest\xC3\xBCrzt: die Ski haben sich verhakt \xE2\x80\x93 dicht dahinter nur antippen, wenn der Ring sich schlie\xC3\x9Ft",
                  "Fallen: the skis caught \xE2\x80\x93 right behind someone, tap only as the ring closes" );
    if ( f->m_b.m_sour ) return L( "\xC3\x9C" "bers\xC3\xA4uert: ruhiger laufen, bis der Puls sinkt", "Gone sour: run calmer until the pulse drops" );
    if ( m_time < 8.0f ) return sticks + L( " im Wechsel, wenn der Ring sich schlie\xC3\x9Ft", " in turn as the ring closes" );
    if ( m_loop.m_length - f->m_b.m_s < LungeReach ) return act + L( ": Ausfallschritt, wenn sich der Ring am Ziel schlie\xC3\x9Ft", ": lunge as the ring closes at the line" );
    if ( f->m_draft < 0.99f ) return act + L( ": im Windschatten \xC3\xBC" "berholen, wenn sich der Ring schlie\xC3\x9Ft", ": overtake from the draft as the ring closes" );
    return "";
}

const SportInfoS &xcSprintInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_XC_SPRINT;
        i.m_nameDe = "Langlauf-Sprint";
        i.m_nameEn = "Cross-country sprint";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = xcSprintPlaces;
        i.m_placeName = xcSprintPlaceName;
        i.m_placeResort = xcSprintResort;
        i.m_make = xcSprintMake;
        i.m_info = xcSprintLine;
        i.m_help = xcSprintHelp;
        i.m_suite = "biathlon";
        i.m_check = checkXcSprint;
        i.m_tutorial = xcSprintTutorial;
        i.m_placeLight = xcSprintLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
