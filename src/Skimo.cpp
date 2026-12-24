/**
 * @file Skimo.cpp
 * @brief The ski mountaineering sprint: the event's flow, the player's controls, the camera, the picture and the
 *        HUD; its entry for the menu and its checks.
 * @author Rene Weller
 */
#include "Skimo.h"

#include "AlpineVenue.h"
#include "ResultBoard.h"
#include "Tutorial.h"

#include "Achievements.h"
#include "Broadcast.h"
#include "Commentary.h"

#include "Lang.h"
#include "Nations.h"
#include "Puff.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace coldgold
{

namespace
{

constexpr float TapeRate = 30.0f;   ///< a shared heat's first pass recorded this often (per s)
constexpr float Hidden = 9999.0f;   ///< the finish of a racer not on the course (the other player in the first pass)

/**
 * @param[in] t  seconds
 * @return 3:05,4 or 58,2 (tenths)
 */
std::string clockText( float t )
{
    if ( t <= 0.0f || t >= Hidden - 1.0f ) return "\xE2\x80\x93";
    const int   minutes = static_cast<int>( t / 60.0f );
    const float rest = t - minutes * 60.0f;
    char        buf[32];
    if ( minutes > 0 )
        std::snprintf( buf, sizeof( buf ), "%d:%04.1f", minutes, rest );
    else
        std::snprintf( buf, sizeof( buf ), "%.1f", rest );
    std::string s = buf;
    if ( decimalComma() )
        for ( char &ch : s )
            if ( ch == '.' ) ch = ',';
    return s;
}

/**
 * @param[in] p  a part of the course
 * @return its short name for the order (the climb, a transition, on foot, the descent)
 */
std::string partName( SkimoPartE p )
{
    switch ( p )
    {
    case SkimoPartE::START:
    case SkimoPartE::SKIN1: return L( "Aufstieg", "climb" );
    case SkimoPartE::T1: return "T1";
    case SkimoPartE::BOOT: return L( "zu Fu\xC3\x9F", "on foot" );
    case SkimoPartE::T2: return "T2";
    case SkimoPartE::SKIN2: return L( "Aufstieg", "climb" );
    case SkimoPartE::T3: return "T3";
    default: return L( "Abfahrt", "descent" );
    }
}

}   // namespace

Skimo::Skimo( SportContextS &c, int venue ) : m_course( venue )
{
    const double tCourse = GetTime();
    m_venue = m_course.index();
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_closeup = c.m_launch.m_closeup;
    m_eventMode = c.m_event;
    m_design = c.m_settings.m_design;
    m_graphics = c.m_settings.m_graphics;
    m_helpSeq = assist( c, AssistE::SECOND ) && !c.m_tutorial;
    m_rules = skimoRules( m_difficulty );
    m_resort = alpineResort( m_course.spec().m_resort );
    m_light = m_resort ? resortLight( *m_resort, weatherOf( c, m_course.spec().m_light ) ) : lightPreset( weatherOf( c, m_course.spec().m_light ) );
    const double tScene = GetTime();
    m_scene.build( m_course, m_light );
    m_tracks.clear();
    {
        // Life at the edge (Sideline.h): the starter beside the start line, his arm up through the countdown and down
        // at the gun, a coach across from him; two coaches beside the finish, turned up the course to their athletes.
        const Color    red = { 200, 40, 44, 255 }, blue = { 30, 70, 150, 255 }, orange = { 235, 120, 30, 255 };
        const unsigned seed = m_course.spec().m_seed;
        m_people.clear();
        m_people.setGround( []( const void *d, float x, float z )
                            { return static_cast<const SkimoCourse *>( d )->height( x, z ); },
                            &m_course );
        const float hw0 = m_course.halfWidth( 1.5f );
        const Vector3 start = m_course.place( 0.0f, 0.0f );
        m_people.add( SidelineE::STARTER, m_course.place( 1.5f, -( hw0 + 1.3f ) ), start, 3u + seed, red );
        m_people.add( SidelineE::COACH, m_course.place( 4.0f, hw0 + 1.6f ), start, 5u + seed, blue );
        const float f = m_course.finish();
        for ( int k = 0; k < 2; ++k )
        {
            const float s = f + 8.0f + 3.0f * static_cast<float>( k ), sd = k == 0 ? 1.0f : -1.0f;
            m_people.add( SidelineE::COACH, m_course.place( s, sd * ( m_course.halfWidth( s ) + 1.5f ) ),
                          m_course.place( f - 15.0f, 0.0f ), 11u + seed + static_cast<unsigned>( k ),
                          k == 0 ? orange : red );
        }
    }
    const double tBody = GetTime();
    m_body.build();
    buildDressing();
    m_seed = 7u + static_cast<unsigned>( GetRandomValue( 1, 1000000 ) );
    if ( m_demo ) m_seed = 11u + static_cast<unsigned>( m_venue ) * 3u;
    if ( c.m_weatherSeed ) m_seed = 7u + c.m_weatherSeed % 1000000u;   // a day's challenge: the same field
    const double tEvent = GetTime();
    newEvent();
    TraceLog( LOG_INFO, "SKIMO: loaded %s in %.2f s (scene %.2f s, body %.2f s, event %.2f s, field and first heat %.2f s)",
              m_course.spec().m_name, GetTime() - tCourse, tBody - tScene, tEvent - tBody, GetTime() - tEvent, GetTime() - tEvent );
}

void Skimo::buildDressing()
{
    if ( !m_resort ) return;
    // The resort's village, lifts and lamps round the stadium; the course's corridor stays free.
    DressAreaS area;
    const Vector3 st = m_scene.stadium();
    area.m_centre = st;
    area.m_view = st;
    area.m_inner = 70.0f;
    area.m_radius = 420.0f;
    area.m_ground = [this]( float x, float z ) { return m_course.height( x, z ); };
    std::vector<Vector2> path;
    for ( float s = 0.0f; s < m_course.length(); s += 25.0f )
    {
        const Vector3 p = m_course.at( s ).m_pos;
        path.push_back( { p.x, p.z } );
    }
    area.keepOutPath( path, 30.0f );
    area.keepOutBox( { st.x, st.z }, 80.0f, 60.0f );
    m_dress = std::make_unique<ResortDressing>();
    m_dress->build( *m_resort, area, std::min( m_graphics, 1 ), m_light.m_night > 0.5f, m_course.spec().m_seed );
    m_dressAt = st;
}

Skimo::~Skimo()
{
    m_scene.unload();
    m_body.unload();
    m_people.unload();
}

void Skimo::newEvent()
{
    m_event.start( m_course, m_rules, m_difficulty, m_players, m_female, m_seed++ );
    // Player one in his look (unlocked in the season), player two in red.
    if ( m_design > 0 )
    {
        SkimoRacerS &r = m_event.field()[m_event.athleteOf( 0 )].m_racer;
        r.m_suit[0] = design( m_design ).m_suitA;
        r.m_suit[1] = design( m_design ).m_suitB;
        r.m_suit[2] = design( m_design ).m_suitC;
    }
    m_pass = 0;
    // The demo shows a heat of six at once: the players' qualification is raced by the computer at once.
    if ( m_demo )
    {
        for ( int hk : m_event.humanHeats() ) m_event.result( hk, m_event.simulate( m_event.heats()[hk].m_who ) );
        m_event.advance();
        m_event.raceOthers();
    }
    nextHeat();
}

void Skimo::nextHeat()
{
    const std::vector<int> hs = m_event.humanHeats();
    if ( hs.empty() )
    {
        finishWithoutPlayers();
        m_stage = StageE::OVER;
        m_stageTime = 0.0f;
        return;
    }
    m_heatNo = hs[0];
    m_pass = 0;
    setUpHeat();
    m_stage = StageE::INTRO;
    m_stageTime = 0.0f;
}

void Skimo::setUpHeat()
{
    std::vector<SkimoRacerS> racers = m_event.racersOf( m_heatNo );
    int                      humans = 0;
    for ( const SkimoRacerS &r : racers ) humans += r.m_human >= 0;
    m_shared = humans > 1;
    if ( !m_shared )
        for ( const SkimoRacerS &r : racers )
            if ( r.m_human >= 0 ) m_humanUp = r.m_human;
    if ( m_shared ) m_humanUp = m_pass;
    m_heat = std::make_unique<SkimoHeat>( m_course, m_rules );
    m_me = 0;
    for ( size_t k = 0; k < racers.size(); ++k )
    {
        SkimoRacerS r = racers[k];
        if ( r.m_human == m_humanUp ) m_me = static_cast<int>( k );
        if ( m_demo && r.m_human >= 0 )
        {
            // The demo: the computer races the player's racer, well.
            r.m_human = -1;
            r.m_level = 1.03f;
            r.m_pace = 0.885f;
            r.m_fumble = 0.03f;
            r.m_lineErr = 0.3f;
            r.m_ease = 183.0f;
            r.m_attack = 0.06f;
        }
        r.m_helpSeq = m_helpSeq && r.m_human >= 0;
        m_heat->add( r );
    }
    m_heat->watch( m_me );
    // A heat with both players: in the first pass the second is not on the course; in the second everybody but him
    // is played back as they went.
    if ( m_shared )
        for ( size_t k = 0; k < racers.size(); ++k )
        {
            SkimoRacerS &r = m_heat->racers()[k];
            if ( m_pass == 0 && racers[k].m_human == 1 )
            {
                r.m_puppet = true;
                r.m_finish = Hidden;
            }
            if ( m_pass == 1 && racers[k].m_human != 1 ) r.m_puppet = true;
        }
    if ( m_shared && m_pass == 0 )
    {
        m_tape.assign( racers.size(), {} );
        m_tapeClock = 0.0f;
    }
    const size_t n = racers.size();
    m_looks.assign( n, {} );
    m_poses.assign( n, {} );
    for ( size_t k = 0; k < n; ++k ) m_looks[k] = m_heat->look( static_cast<int>( k ) );
    m_countdown = -1.0f;
    m_finishSeen = -1.0f;
    m_tvSplit = 0;
    m_newBest = false;
    m_camCut = true;
    m_strideFlash = m_seqFlash = m_perfectFlash = m_gateFlash = -1.0f;
    // The announcer names the round (not the qualification).
    const int round = m_event.round();
    if ( round > SR_QUALI && round < SR_OVER ) commentary().round( round == SR_QUARTER ? RoundE::QUARTER : round == SR_SEMI ? RoundE::SEMI : RoundE::FINAL );
}

bool Skimo::puppet( int i ) const
{
    return m_heat && m_heat->racers()[i].m_puppet;
}

void Skimo::recordTape()
{
    while ( m_tapeClock <= m_heat->clock() )
    {
        for ( size_t k = 0; k < m_heat->racers().size(); ++k )
        {
            const SkimoRacerS &r = m_heat->racers()[k];
            FrameS             f;
            f.m_look = m_heat->look( static_cast<int>( k ) );
            f.m_s = r.m_s;
            f.m_off = r.m_off;
            f.m_mode = r.m_mode;
            f.m_finish = r.m_finish;
            m_tape[k].push_back( f );
        }
        m_tapeClock += 1.0f / TapeRate;
    }
}

void Skimo::playTape()
{
    // Each recorded racer where it was at this moment of the first pass: its place blended between two frames.
    const float t = m_heat->clock() * TapeRate;
    for ( size_t k = 0; k < m_heat->racers().size(); ++k )
    {
        SkimoRacerS &r = m_heat->racers()[k];
        if ( !r.m_puppet || k >= m_tape.size() || m_tape[k].empty() || r.m_finish >= Hidden - 1.0f ) continue;
        const std::vector<FrameS> &tape = m_tape[k];
        const int                  i = std::clamp( static_cast<int>( t ), 0, static_cast<int>( tape.size() ) - 1 );
        const int                  j = std::min( i + 1, static_cast<int>( tape.size() ) - 1 );
        const float                u = clampf( t - static_cast<float>( i ), 0.0f, 1.0f );
        const FrameS              &a = tape[i], &b = tape[j];
        r.m_s = lerpf( a.m_s, b.m_s, u );
        r.m_off = lerpf( a.m_off, b.m_off, u );
        r.m_mode = u < 0.5f ? a.m_mode : b.m_mode;
        if ( a.m_finish > 0.0f && a.m_finish < Hidden - 1.0f ) r.m_finish = a.m_finish;
        SkimoLookS L = u < 0.5f ? a.m_look : b.m_look;
        L.m_pos = Vector3Lerp( a.m_look.m_pos, b.m_look.m_pos, u );
        for ( int f = 0; f < 2; ++f )
        {
            L.m_foot[f] = Vector3Lerp( a.m_look.m_foot[f], b.m_look.m_foot[f], u );
            L.m_lift[f] = lerpf( a.m_look.m_lift[f], b.m_look.m_lift[f], u );
        }
        float d = b.m_look.m_yaw - a.m_look.m_yaw;
        d = std::atan2( std::sin( d ), std::cos( d ) );
        L.m_yaw = a.m_look.m_yaw + d * u;
        if ( a.m_look.m_mode == b.m_look.m_mode && a.m_look.m_seqStep == b.m_look.m_seqStep && a.m_look.m_seqState == b.m_look.m_seqState )
            L.m_seqU = lerpf( a.m_look.m_seqU, b.m_look.m_seqU, u );
        if ( a.m_look.m_stance == b.m_look.m_stance ) L.m_swing = lerpf( a.m_look.m_swing, b.m_look.m_swing, u );
        m_looks[k] = L;
    }
}

void Skimo::heatOver( SportContextS &c )
{
    std::vector<SkimoRacerS> &rs = m_heat->racers();
    std::vector<float>        times( rs.size(), 0.0f );
    for ( size_t k = 0; k < rs.size(); ++k ) times[k] = rs[k].m_finish;
    if ( m_shared && m_pass == 0 )
        m_passTimes = times;
    else if ( m_shared )
    {
        for ( size_t k = 0; k < rs.size(); ++k )
            if ( rs[k].m_puppet && k < m_passTimes.size() ) times[k] = m_passTimes[k];
    }
    if ( !m_shared || m_pass == 1 ) m_event.result( m_heatNo, times );
    // The order shown: by time (the other player of a shared heat's first pass still to come, last).
    m_resultOrder.clear();
    for ( size_t k = 0; k < rs.size(); ++k ) m_resultOrder.push_back( static_cast<int>( k ) );
    std::stable_sort( m_resultOrder.begin(), m_resultOrder.end(), [&times]( int a, int b ) { return times[a] < times[b]; } );
    m_resultTimes = times;
    // The player's best here; the achievement for a run of flawless kick turns and transitions.
    const float mine = rs[m_me].m_finish;
    if ( !m_demo && mine > 0.0f && mine < Hidden - 1.0f && rs[m_me].m_perfects >= rs[m_me].m_corner + 3 )
        unlockAchievement( c.m_settings, "SKIMO_CLEAN" );
    if ( !m_demo && mine > 0.0f && mine < Hidden - 1.0f )
    {
        RecordS &rec = c.m_settings.record( "skimo", m_course.spec().m_name );
        m_newBest = rec.m_time <= 0.0f || mine < rec.m_time;
        if ( m_newBest )
        {
            rec.m_time = mine;
            c.m_settings.logRecord( std::string( "skimo:" ) + m_course.spec().m_name, mine );
            steamScore( std::string( "skimo:" ) + m_course.spec().m_name, static_cast<int>( mine * 1000.0f ), true );
            c.m_audio.fanfare( false );
        }
    }
    // The announcer: the time (in a heat the place); the commentator: through or out.
    if ( mine > 0.0f && mine < Hidden - 1.0f )
    {
        const int place = static_cast<int>( std::find( m_resultOrder.begin(), m_resultOrder.end(), m_me ) - m_resultOrder.begin() ) + 1;
        commentary().finish( mine, UnitE::TIME, 0, 0, m_newBest ? BestE::TIME : BestE::NONE );
        if ( m_event.round() > SR_QUALI )
        {
            commentary().place( place );
            commentary().duel( m_event.round() == SR_FINAL ? place == 1 : place <= 2, -1.0f );
        }
    }
    else
        commentary().between( true );
    m_stage = StageE::RESULT;
    m_stageTime = 0.0f;
}

void Skimo::afterResult()
{
    if ( m_shared && m_pass == 0 )
    {
        // The second player's turn in the same heat.
        m_pass = 1;
        setUpHeat();
        m_stage = StageE::INTRO;
        m_stageTime = 0.0f;
        return;
    }
    const std::vector<int> hs = m_event.humanHeats();
    if ( !hs.empty() )
    {
        m_heatNo = hs[0];
        m_pass = 0;
        setUpHeat();
        m_stage = StageE::INTRO;
        m_stageTime = 0.0f;
        return;
    }
    // The round is over: on to the next (its heats without a player are raced by the computer at once).
    m_event.raceOthers();
    m_event.advance();
    if ( m_event.round() < SR_OVER ) m_event.raceOthers();
    m_stage = m_event.round() >= SR_OVER ? StageE::OVER : StageE::ROUND;
    m_stageTime = 0.0f;
}

void Skimo::finishWithoutPlayers()
{
    for ( int guard = 0; guard < 8 && m_event.round() < SR_OVER; ++guard )
    {
        m_event.raceOthers();
        m_event.advance();
    }
}

SkimoControlS Skimo::controls( const InputS &in )
{
    // The strides and the sequences: the triggers, the stick or the arrows, each counted as it goes down (not while
    // it is held); the action button. The descent: the stick steers, the right trigger (or the action held) tucks.
    SkimoControlS c;
    const bool    left = in.m_triggerLeft > 0.55f || in.m_jump.m_balance < -0.55f;
    const bool    right = in.m_triggerRight > 0.55f || in.m_jump.m_balance > 0.55f;
    const bool    up = in.m_jump.m_posture < -0.55f, down = in.m_jump.m_posture > 0.55f;
    c.m_press[SI_LEFT] = left && !m_prevLeft;
    c.m_press[SI_RIGHT] = right && !m_prevRight;
    c.m_press[SI_UP] = up && !m_prevUp;
    c.m_press[SI_DOWN] = down && !m_prevDown;
    c.m_press[SI_ACTION] = in.m_actionButton;
    m_prevLeft = left;
    m_prevRight = right;
    m_prevUp = up;
    m_prevDown = down;
    c.m_steer = -in.m_jump.m_balance;
    c.m_tuck = in.m_triggerRight > 0.45f || in.m_holdButton;
    return c;
}

void Skimo::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_stageTime += dt;
    for ( float *f : { &m_strideFlash, &m_seqFlash, &m_perfectFlash, &m_gateFlash } )
        if ( *f >= 0.0f ) *f += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool press = in.m_accept && m_stageTime > 0.5f;
    switch ( m_stage )
    {
    case StageE::INTRO:
        controls( in );
        if ( press || ( m_demo && m_stageTime > 2.5f ) )
        {
            m_stage = StageE::READY;
            m_stageTime = 0.0f;
        }
        break;
    case StageE::READY:
        controls( in );
        if ( m_countdown < 0.0f )
        {
            if ( press || ( m_demo && m_stageTime > 1.0f ) )
            {
                m_countdown = 3.0f;
                c.m_audio.beep( false );
            }
        }
        else
        {
            const float before = m_countdown;
            m_countdown -= dt;
            if ( std::ceil( before ) != std::ceil( m_countdown ) && m_countdown > 0.0f ) c.m_audio.beep( false );
            if ( m_countdown <= 0.0f )
            {
                // The gun: everybody goes (the other player of a first pass stays off the course).
                m_heat->go();
                for ( SkimoRacerS &r : m_heat->racers() )
                    if ( r.m_puppet && r.m_finish >= Hidden - 1.0f ) r.m_mode = SkimoModeE::WAIT;
                c.m_audio.beep( true );
                commentary().go( GoE::QUIET );
                m_stage = StageE::RACE;
                m_stageTime = 0.0f;
                m_countdown = -1.0f;
                m_cheer = 0.9f;
            }
        }
        m_heat->update( dt, nullptr );
        break;
    case StageE::RACE:
    {
        std::vector<SkimoControlS> all( m_heat->racers().size() );
        const SkimoControlS        mine = controls( in );
        if ( !m_demo ) all[m_me] = mine;
        if ( m_shared && m_pass == 1 ) playTape();
        m_heat->update( dt, m_demo ? nullptr : all.data() );
        if ( m_shared && m_pass == 0 ) recordTape();
        react( c );
        const SkimoRacerS &me = m_heat->racers()[m_me];
        if ( c.m_tutor && !m_demo )
        {
            // Where the player is, for "Erste Schritte".
            if ( me.m_mode == SkimoModeE::SKIN ) tutorialEvent( c, "climb" );
            if ( me.m_mode == SkimoModeE::KICK && me.m_seq.m_state == 0 ) tutorialEvent( c, "kick_cue" );
            if ( me.m_mode == SkimoModeE::TRANS && me.m_seq.m_state == 0 ) tutorialEvent( c, "trans_cue" );
            if ( me.m_mode == SkimoModeE::BOOT ) tutorialEvent( c, "boot" );
            if ( me.m_mode == SkimoModeE::DOWN ) tutorialEvent( c, "down" );
            if ( me.m_finish > 0.0f ) tutorialEvent( c, "finish" );
        }
        // The television's split at each transition: against the first racer of the heat to have been through it.
        for ( int k = m_tvSplit; k < 3 && me.m_splits[k] > 0.0f; ++k )
            {
                float       lead = 0.0f;
                std::string who;
                for ( const SkimoRacerS &o : m_heat->racers() )
                    if ( &o != &me && o.m_splits[k] > 0.0f && ( lead <= 0.0f || o.m_splits[k] < lead ) )
                    {
                        lead = o.m_splits[k];
                        who = o.m_name;
                    }
                tvSplit( std::string( L( "Wechsel ", "Transition " ) ) + std::to_string( k + 1 ), me.m_splits[k], lead, who );
                m_tvSplit = k + 1;
            }
        if ( me.m_finish <= 0.0f )
        {
            // The player's place in the heat: a place won is an overtaking move for the commentator.
            const std::vector<int> order = m_heat->order();
            commentary().position( static_cast<int>( std::find( order.begin(), order.end(), m_me ) - order.begin() ) );
        }
        if ( me.m_finish > 0.0f && m_finishSeen < 0.0f )
        {
            m_finishSeen = 0.0f;
            c.m_audio.cowbells( 3.0f );
            m_cheer = 1.0f;
        }
        if ( m_finishSeen >= 0.0f )
        {
            m_finishSeen += dt;
            // A little while to see the others come in; then the rest of the heat at once.
            if ( m_finishSeen > 5.0f || ( m_heat->over() && m_finishSeen > 3.0f ) || ( press && m_finishSeen > 1.2f ) )
            {
                for ( size_t k = 0; k < m_heat->racers().size(); ++k )
                {
                    SkimoRacerS &r = m_heat->racers()[k];
                    if ( r.m_puppet && r.m_finish < Hidden - 1.0f && k < m_passTimes.size() ) r.m_finish = m_passTimes[k];
                }
                for ( int guard = 0; guard < 120 * 600 && !m_heat->over(); ++guard ) m_heat->update( 1.0f / 120.0f, nullptr );
                m_heat->takeEvents();
                heatOver( c );
            }
        }
        break;
    }
    case StageE::RESULT:
        if ( press || ( m_demo && m_stageTime > 5.0f ) ) afterResult();
        break;
    case StageE::ROUND:
        if ( press || ( m_demo && m_stageTime > 5.0f ) ) nextHeat();
        break;
    case StageE::OVER:
        if ( press || ( m_demo && m_stageTime > 8.0f ) )
        {
            if ( m_eventMode )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newEvent();
        }
        break;
    }

    // The racers as they look now, posed (the far ones are not).
    if ( m_heat )
    {
        const size_t n = m_heat->racers().size();
        m_looks.resize( n );
        m_poses.resize( n );
        for ( size_t k = 0; k < n; ++k )
        {
            const SkimoRacerS &r = m_heat->racers()[k];
            if ( !r.m_puppet ) m_looks[k] = m_heat->look( static_cast<int>( k ) );
            const bool hidden = r.m_puppet && r.m_finish >= Hidden - 1.0f;
            if ( hidden || Vector3Distance( m_looks[k].m_pos, m_cam.position ) > ( m_graphics >= 2 ? 160.0f : m_graphics == 1 ? 110.0f : 70.0f ) )
            {
                m_poses[k].m_ready = false;
                continue;
            }
            // Through the line: the feelings by the place (Cheer.h) - the winner's joy, a medal's, the others'.
            if ( r.m_finish > 0.0f && r.m_finish < Hidden - 1.0f )
            {
                int place = 1;
                for ( const SkimoRacerS &o : m_heat->racers() )
                    if ( &o != &r && o.m_finish > 0.0f && o.m_finish < r.m_finish ) ++place;
                m_looks[k].m_feel = static_cast<int>( place == 1 ? CheerResultE::WIN : place <= 3 ? CheerResultE::PODIUM : CheerResultE::POOR );
                m_looks[k].m_feelT = m_heat->clock() - r.m_finish - 1.2f;
            }
            m_body.pose( c.m_figure, r.m_body, m_looks[k], m_poses[k] );
            m_tracks.addPair( static_cast<int>( k ), m_poses[k].m_ski, m_poses[k].m_world, dt > 0.0f, { 0.024f, 0.0f, 1.0f } );
        }
    }
    updateCamera( dt );

    // The crowd, the snow, the sound.
    const SkimoLookS &L = m_looks.empty() ? SkimoLookS{} : m_looks[m_me];
    const float       nearStadium = Vector3Distance( L.m_pos, m_scene.stadium() ) < 70.0f ? 1.0f : 0.0f;
    const bool        nearFans = L.m_mode == SkimoModeE::BOOT || L.m_mode == SkimoModeE::TRANS;
    m_cheer = approach( m_cheer, m_stage == StageE::RACE ? ( nearFans ? 0.85f : 0.45f + 0.3f * nearStadium ) : 0.3f, 1.0f, dt );
    m_scene.update( c.m_figure, m_cheer, m_cam.position, dt );
    {
        // The starter's arm up through the countdown, down at the gun; the coaches shout their athletes on.
        SidelineCueS cue;
        cue.m_focus = L.m_pos;
        cue.m_excite = m_stage == StageE::RACE ? 0.7f : m_stage == StageE::RESULT ? 0.9f : 0.1f;
        cue.m_signal = m_stage == StageE::READY && m_countdown >= 0.0f
                           ? std::min( ( 3.0f - m_countdown ) / 3.0f, 0.99f )
                       : m_stage == StageE::RACE && m_stageTime < 2.5f ? 1.0f + m_stageTime : -1.0f;
        cue.m_between = false;
        m_people.update( c.m_figure, cue, m_cam.position, dt );
    }
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    for ( PuffS &p : m_puffs )
    {
        p.m_pos = p.m_pos + p.m_vel * dt;
        p.m_vel = p.m_vel * std::exp( -2.5f * dt ) + Vector3{ 0.0f, -1.6f * dt, 0.0f };
        p.m_life -= dt / 0.7f;
    }
    m_puffs.erase( std::remove_if( m_puffs.begin(), m_puffs.end(), []( const PuffS &p ) { return p.m_life <= 0.0f; } ), m_puffs.end() );
    const bool  down = L.m_mode == SkimoModeE::DOWN;
    const float fast = clampf( L.m_v / 22.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + ( down ? 0.5f * fast * fast : 0.0f ), 0.3f + 0.4f * fast );
    c.m_audio.setSkis( m_stage != StageE::RACE ? 0.0f : down ? 0.15f + 0.4f * fast : L.m_mode == SkimoModeE::SKIN ? 0.06f + 0.04f * clampf( L.m_v / 3.0f, 0.0f, 1.0f ) : 0.0f, 0.0f );
    c.m_audio.setCrowd( nearStadium > 0.5f ? 0.5f : nearFans ? 0.35f : 0.12f, m_cheer );
}

void Skimo::react( SportContextS &c )
{
    const std::vector<SkimoHeat::EventS> events = m_heat->takeEvents();
    const bool                           feel = !m_demo;
    for ( const SkimoHeat::EventS &e : events )
    {
        const bool         mine = e.m_racer == m_me;
        const SkimoRacerS &r = m_heat->racers()[e.m_racer];
        const SkimoLookS  &L = m_looks[std::min( static_cast<size_t>( e.m_racer ), m_looks.size() - 1 )];
        const bool         near = Vector3Distance( L.m_pos, m_cam.position ) < 25.0f;
        switch ( e.m_kind )
        {
        case 1:
        case 2:
            if ( mine && e.m_kind == 1 ) tutorialEvent( c, "stride" );
            if ( mine )
            {
                m_strideFlash = 0.0f;
                m_strideJudge = r.m_timing;
                m_windowFelt = false;
                if ( feel ) e.m_kind == 1 ? rumble( 0.0f, 0.16f, 0.04f ) : rumble( 0.35f, 0.25f, 0.12f );
            }
            if ( r.m_mode == SkimoModeE::BOOT && near )
            {
                // A boot kicked into a step: a little snow.
                const Vector3 f = L.m_foot[1 - r.m_stance];
                for ( int k = 0; k < 3; ++k )
                    m_puffs.push_back( { f + Vector3{ 0.0f, 0.06f, 0.0f }, { GetRandomValue( -10, 10 ) * 0.03f, 0.3f, GetRandomValue( -10, 10 ) * 0.03f }, 1.0f, 0.12f } );
                if ( mine ) c.m_audio.thump( 0.12f );
            }
            break;
        case 3:
            if ( mine ) tutorialEvent( c, "seq_step" );
            if ( mine )
            {
                m_seqFlash = 0.0f;
                m_seqJudge = static_cast<int>( e.m_value );
                c.m_audio.clack( m_seqJudge == 2 ? 0.6f : 0.35f );
                if ( feel ) m_seqJudge == 2 ? rumble( 0.1f, 0.35f, 0.07f ) : rumble( 0.0f, 0.2f, 0.05f );
            }
            else if ( near )
                c.m_audio.clack( 0.2f );
            break;
        case 4:
            if ( mine )
            {
                m_seqFlash = 0.0f;
                m_seqJudge = r.m_seq.m_judge;
                commentary().react( ReactE::BAD, 0.5f );   // a fumbled transition
                c.m_audio.thump( 0.35f );
                if ( feel ) rumble( 0.6f, 0.3f, 0.22f );
            }
            break;
        case 5:
            if ( mine && e.m_value > 0.5f )
            {
                m_perfectFlash = 0.0f;
                if ( e.m_value > 1.5f ) unlockAchievement( c.m_settings, "SKIMO_CHANGE" );
                commentary().react( ReactE::GOOD, 0.5f );   // a perfect transition
                c.m_audio.clack( 0.9f );
                if ( feel ) rumble( 0.35f, 0.7f, 0.2f );
            }
            if ( r.m_mode == SkimoModeE::SKIN && near )
                for ( int k = 0; k < 4; ++k )
                    m_puffs.push_back( { L.m_foot[k % 2] + Vector3{ 0.0f, 0.08f, 0.0f }, { GetRandomValue( -10, 10 ) * 0.04f, 0.25f, GetRandomValue( -10, 10 ) * 0.04f }, 1.0f, 0.14f } );
            break;
        case 7:
            if ( mine )
            {
                m_gateFlash = 0.0f;
                commentary().react( ReactE::GATE );
                if ( feel ) rumble( 0.5f, 0.2f, 0.2f );
            }
            break;
        case 10:
            // A fall: the snow thrown up, the commentators, a hard knock on the pad.
            if ( near || mine )
                for ( int k = 0; k < 16; ++k )
                    m_puffs.push_back( { L.m_pos + Vector3{ 0.0f, 0.3f, 0.0f },
                                         { GetRandomValue( -10, 10 ) * 0.15f, 0.6f + GetRandomValue( 0, 10 ) * 0.1f, GetRandomValue( -10, 10 ) * 0.15f }, 1.0f, 0.5f } );
            if ( mine )
            {
                commentary().react( ReactE::FALL );
                c.m_audio.thump( 0.9f );
                if ( feel ) rumble( 0.8f, 0.9f, 0.35f );
            }
            break;
        case 8:
            if ( near || mine )
                for ( int k = 0; k < 10; ++k )
                    m_puffs.push_back( { L.m_pos + Vector3{ 0.0f, 0.15f, 0.0f },
                                         { GetRandomValue( -10, 10 ) * 0.12f, 0.5f + GetRandomValue( 0, 10 ) * 0.08f, GetRandomValue( -10, 10 ) * 0.12f }, 1.0f, 0.4f } );
            if ( mine )
            {
                c.m_audio.thump( clampf( e.m_value / 6.0f, 0.2f, 0.9f ) );
                if ( feel ) rumble( clampf( e.m_value / 6.0f, 0.2f, 1.0f ), 0.3f, 0.15f );
            }
            break;
        default: break;
        }
    }
    // The slide's end, felt: a light tick on the pad when the next stride may come (once a stride).
    const SkimoRacerS &me = m_heat->racers()[m_me];
    if ( me.m_mode != m_lastMode )
    {
        TraceLog( LOG_INFO, "SKIMO: %s mode %d at %.2f s", me.m_name.c_str(), static_cast<int>( me.m_mode ), m_heat->clock() );
        m_lastMode = me.m_mode;
    }
    if ( ( me.m_mode == SkimoModeE::SKIN || me.m_mode == SkimoModeE::BOOT ) && !m_windowFelt && me.m_since >= m_heat->slideTime( m_me ) * m_rules.m_early && me.m_since < 1.5f )
    {
        m_windowFelt = true;
        if ( feel ) rumble( 0.0f, 0.22f, 0.04f );
    }
    // The descent's spray: snow off the skis in a turn (now and then, not a trail).
    m_sprayClock += GetFrameTime();
    const bool spray = m_sprayClock > 0.06f;
    if ( spray ) m_sprayClock = 0.0f;
    for ( size_t k = 0; k < m_heat->racers().size() && spray; ++k )
    {
        const SkimoRacerS &r = m_heat->racers()[k];
        if ( r.m_mode != SkimoModeE::DOWN || r.m_air || r.m_v < 8.0f || std::fabs( r.m_phi ) < 0.12f ) continue;
        const SkimoLookS &L = m_looks[k];
        if ( Vector3Distance( L.m_pos, m_cam.position ) > 40.0f ) continue;
        const Vector3 f = { std::sin( L.m_yaw ), 0.0f, std::cos( L.m_yaw ) }, l = { f.z, 0.0f, -f.x };
        const float   side = r.m_phi > 0.0f ? -1.0f : 1.0f;
        m_puffs.push_back( { L.m_pos - f * 0.5f + l * ( side * 0.25f ) + Vector3{ 0.0f, 0.1f, 0.0f }, l * ( side * 1.5f ) + Vector3{ 0.0f, 0.6f, 0.0f } + f * ( r.m_v * 0.6f ), 1.0f,
                             0.2f + 0.3f * std::fabs( r.m_phi ) } );
    }
    if ( m_puffs.size() > 300 ) m_puffs.erase( m_puffs.begin(), m_puffs.begin() + static_cast<long>( m_puffs.size() - 300 ) );
    if ( !m_demo && ( me.m_mode == SkimoModeE::SKIN || me.m_mode == SkimoModeE::BOOT ) )
        rumbleHold( me.m_pulse > 186.0f ? 0.18f : 0.0f, 0.0f );
}

void Skimo::updateCamera( float dt )
{
    if ( m_looks.empty() ) return;
    const SkimoLookS &L = m_looks[m_me];
    const Vector3     at = L.m_pos;
    const Vector3     fwd = { std::sin( L.m_yaw ), 0.0f, std::cos( L.m_yaw ) }, side = { fwd.z, 0.0f, -fwd.x };
    const Vector3     upHill = { 0.0f, 0.0f, 1.0f };
    Vector3           wantPos = at - fwd * 6.0f + Vector3{ 0.0f, 3.0f, 0.0f };
    Vector3           wantTarget = at + fwd * 4.0f + Vector3{ 0.0f, 1.0f, 0.0f };
    float             wantFov = 55.0f, rate = 3.0f;
    const SkimoPartE  part = m_course.part( m_heat ? m_heat->racers()[m_me].m_s : 0.0f );
    switch ( L.m_mode )
    {
    case SkimoModeE::WAIT:
        // The start line from the front, a little to the side.
        wantPos = at + fwd * 9.0f + side * 3.5f + Vector3{ 0.0f, 2.2f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 46.0f;
        break;
    case SkimoModeE::SKIN:
        if ( part == SkimoPartE::START && L.m_pos.z < 30.0f )
        {
            wantPos = at - fwd * 6.5f + side * 1.5f + Vector3{ 0.0f, 2.8f, 0.0f };
            wantTarget = at + fwd * 5.0f + Vector3{ 0.0f, 1.0f, 0.0f };
        }
        else
        {
            // From down the slope, looking up the face: the zigzag and the racer on it.
            const Vector3 d = Vector3Normalize( fwd * 0.5f + upHill * 0.5f );
            wantPos = at - d * 5.8f + Vector3{ 0.0f, 2.9f, 0.0f };
            wantTarget = at + d * 3.0f + Vector3{ 0.0f, 1.1f, 0.0f };
        }
        rate = 2.5f;
        break;
    case SkimoModeE::KICK:
    {
        // Close, from below and beside the corner.
        const Vector3 into = { std::sin( L.m_yawIn ), 0.0f, std::cos( L.m_yawIn ) };
        wantPos = at - upHill * 3.6f - into * 1.6f + Vector3{ 0.0f, 2.1f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 0.8f, 0.4f };
        wantFov = 50.0f;
        rate = 2.5f;
        break;
    }
    case SkimoModeE::TRANS:
        // In front and to the side, a little above: the hands at work.
        wantPos = at + fwd * 3.6f + side * 2.2f + Vector3{ 0.0f, 1.8f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 0.8f, 0.0f };
        wantFov = 50.0f;
        rate = 2.5f;
        break;
    case SkimoModeE::BOOT:
        // From below, a little to the side: the steps going up, the skis on the back. Down the bootpack itself,
        // inside its ropes (where it bends the posts would pass right before the lens).
        wantPos = m_heat ? m_course.place( m_heat->racers()[m_me].m_s - 4.2f, -0.6f ) + Vector3{ 0.0f, 1.0f, 0.0f }
                         : at - upHill * 4.2f + Vector3{ -0.9f, -1.0f, 0.0f };
        wantTarget = at + upHill * 1.5f + Vector3{ 0.0f, 1.5f, 0.0f };
        wantFov = 52.0f;
        break;
    case SkimoModeE::DOWN:
        wantPos = at - fwd * 7.5f + Vector3{ 0.0f, 3.0f, 0.0f };
        wantTarget = at + fwd * 9.0f + Vector3{ 0.0f, 0.4f, 0.0f };
        wantFov = 56.0f + 0.35f * L.m_v;
        rate = 4.0f;
        break;
    case SkimoModeE::DONE:
        wantPos = at + side * 6.0f + fwd * 4.0f + Vector3{ 0.0f, 2.2f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 48.0f;
        rate = 1.5f;
        break;
    }
    if ( m_closeup )
    {
        // Close to the racer, slowly round him, to look at the motion from every side.
        const float orbit = m_clock * 0.35f;
        wantPos = at + ( side * std::cos( orbit ) - fwd * std::sin( orbit ) ) * 3.2f + Vector3{ 0.0f, 1.2f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 0.85f, 0.0f };
        wantFov = 42.0f;
        rate = 30.0f;
    }
    // No athlete right in front of the lens: the camera keeps clear of every racer's body - its own racer's by a
    // good step, so that a change of view swings round him and not through him, a rival walking past by a few steps
    // (it gives way to the side; in the bootpack it rises over his head). Above their heads it may pass.
    auto keepClear = [&]( Vector3 pos )
    {
        for ( size_t k = 0; k < m_looks.size(); ++k )
        {
            const bool own = static_cast<int>( k ) == m_me;
            if ( !own && ( k >= m_poses.size() || !m_poses[k].m_ready ) ) continue;
            const Vector3 b = m_looks[k].m_pos;
            if ( own && pos.y > b.y + 3.2f ) continue;
            // (A rival 2.9 m off still filled the picture in a transition, where the field bunches up: 7 m from his
            // body in all three dimensions, so the camera cannot sit a little above and beside him either.)
            const float need3 = own ? ( m_closeup ? 2.0f : 3.0f ) : ( m_closeup ? 2.9f : 7.0f );
            const float dy = own ? 0.0f : pos.y - ( b.y + 1.0f );
            if ( !own && std::fabs( dy ) >= need3 ) continue;
            const float need = own ? need3 : std::sqrt( need3 * need3 - dy * dy );   // the share across the slope
            Vector3     d = { pos.x - b.x, 0.0f, pos.z - b.z };
            const float len = Vector3Length( d );
            if ( len >= need ) continue;
            if ( !own && L.m_mode == SkimoModeE::BOOT && !m_closeup )
            {
                // In the bootpack's narrow lane: up over the rival's head, not out past the ropes.
                pos.y = std::max( pos.y, b.y + 2.4f * smooth01( 2.0f * ( 1.0f - len / need ) ) );
                continue;
            }
            d = len > 1e-3f ? d * ( 1.0f / len ) : ( own ? fwd * -1.0f : side );
            pos.x = b.x + d.x * need;
            pos.z = b.z + d.z * need;
        }
        return pos;
    };
    wantPos = keepClear( keepClear( wantPos ) );   // twice: clearing one racer may bring the camera near another
    wantPos.y = std::max( wantPos.y, m_course.height( wantPos.x, wantPos.z ) + 1.0f );
    if ( m_camCut )
    {
        m_camPos = wantPos;
        m_camTarget = wantTarget;
        m_fov = wantFov;
        m_camCut = false;
    }
    if ( L.m_mode == SkimoModeE::DOWN || m_closeup )
        m_camPos = approach3( m_camPos, wantPos, rate, dt );
    else
    {
        // At a walk the camera goes round its racer to a new view (its angle, distance and height about him eased),
        // not straight across through him.
        const float   k = 1.0f - std::exp( -rate * dt );
        const Vector3 o = { m_camPos.x - at.x, 0.0f, m_camPos.z - at.z }, w = { wantPos.x - at.x, 0.0f, wantPos.z - at.z };
        const float   a0 = std::atan2( o.x, o.z );
        float         turn = std::atan2( w.x, w.z ) - a0;
        turn -= 2.0f * Pi * std::round( turn / ( 2.0f * Pi ) );
        const float a = a0 + turn * k, d = lerpf( Vector3Length( o ), Vector3Length( w ), k );
        m_camPos = { at.x + std::sin( a ) * d, lerpf( m_camPos.y, wantPos.y, k ), at.z + std::cos( a ) * d };
    }
    m_camTarget = approach3( m_camTarget, wantTarget, rate * 1.5f, dt );
    m_fov = approach( m_fov, wantFov, 2.0f, dt );
    m_camPos = keepClear( keepClear( m_camPos ) );
    m_camPos.y = std::max( m_camPos.y, m_course.height( m_camPos.x, m_camPos.z ) + 0.8f );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Skimo::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    const SkimoLookS L = m_looks.empty() ? SkimoLookS{} : m_looks[m_me];
    const Vector3    fwd = { std::sin( L.m_yaw ), 0.0f, std::cos( L.m_yaw ) };
    auto             scene = [&]( bool shadow )
    {
        m_scene.draw( r, c.m_figure );
        m_people.draw( r, c.m_figure );
        if ( m_dress && Vector3Distance( shadow ? L.m_pos : m_cam.position, m_dressAt ) < 700.0f ) m_dress->draw( r );
        if ( m_heat )
            for ( size_t k = 0; k < m_poses.size() && k < m_heat->racers().size(); ++k )
            {
                if ( !m_poses[k].m_ready ) continue;
                if ( shadow && !r.inShadowArea( m_looks[k].m_pos ) ) continue;   // its shadow falls outside the map
                const SkimoRacerS &rc = m_heat->racers()[k];
                m_body.draw( r, c.m_figure, rc.m_body, m_poses[k], rc.m_suit, m_looks[k].m_skins,
                             rc.m_human >= 0 ? 0 : suitLayout( rc.m_nation ), suitAccent( rc.m_nation ),
                             rc.m_human >= 0 ? LooksS{} : looksOf( rc.m_name, rc.m_body == 1 ) );
            }
        if ( !shadow ) m_snowfall.draw( m_cam );
    };
    // Each venue its own mountains: the resort's below pale towers, the larch slope before the foothills, the high
    // cirque under glaciers.
    static constexpr int Panoramas[] = { P_DOLOMITES, P_PREALPS, P_ALPINE };
    if ( m_resort )
        r.setPanorama( m_resort->m_panorama, m_scene.panoramaY(), m_resort->m_panoramaTurn );
    else
        r.setPanorama( Panoramas[m_venue % 3], m_scene.panoramaY(), 1.2f + 2.3f * m_venue );
    r.shadowPass( L.m_pos + fwd * 3.0f, 30.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    // At night the floodlights light the course and the stadium; the valley round them lies dark.
    r.setLampZone( -75.0f, 90.0f, m_course.at( m_course.stop( 2 ) ).m_pos.z + 40.0f, 35.0f );
    r.setFloods( m_scene.floods() );
    r.setSnowWear( 0.35f + 0.16f * static_cast<float>( m_event.round() ) );
    r.setShadow( L.m_pos + Vector3{ 0.0f, 0.7f, 0.0f }, fwd, { 0.9f, 0.4f }, 0.4f );
    const bool night = m_light.m_night > 0.5f;
    if ( night )
    {
        r.setSnowExposure( 0.7f );   // a night race: the snow dim, the headlamps the light
        r.setLampLevel( 0.62f );
    }
    scene( false );
    m_tracks.draw( m_cam, m_light );
    if ( night && m_heat )
    {
        // The headlamps: a small hard glow and a faint wide halo on every racer's forehead.
        beginPuffs();
        for ( size_t k = 0; k < m_looks.size() && k < m_heat->racers().size(); ++k )
        {
            const Vector3 head = m_looks[k].m_pos + Vector3{ std::sin( m_looks[k].m_yaw ) * 0.12f, 1.62f, std::cos( m_looks[k].m_yaw ) * 0.12f };
            if ( Vector3Distance( head, m_cam.position ) < 2.5f ) continue;
            drawPuff( m_cam, head, 0.16f, { 255, 244, 214, 255 }, { 0.0f, 1.0f, 0.0f } );
            drawPuff( m_cam, head, 0.9f, { 255, 236, 190, 45 }, { 0.0f, 1.0f, 0.0f } );
        }
        endPuffs();
    }
    if ( !m_puffs.empty() )
    {
        const Vector3 sun = Vector3Normalize( m_light.m_sunDir );
        beginPuffs();
        for ( const PuffS &p : m_puffs )
        {
            // Not right in front of the lens (a blur of white).
            const float near = smooth01( ( Vector3Distance( p.m_pos, m_cam.position ) - 2.0f ) / 2.0f );
            if ( near <= 0.0f ) continue;
            const unsigned char a = static_cast<unsigned char>( clampf( p.m_life, 0.0f, 1.0f ) * 110.0f * near );
            drawPuff( m_cam, p.m_pos, p.m_size * ( 1.6f - 0.6f * p.m_life ), { 246, 249, 255, a }, sun );
        }
        endPuffs();
    }
    r.end();
    drawHud( c );
}

std::string Skimo::inputName( const SportContextS &c, int in ) const
{
    switch ( in )
    {
    case SI_ACTION: return actionName( c.m_gamepad, c.m_settings );
    case SI_LEFT: return c.m_gamepad ? triggerName( false ) : L( "links", "left" );
    case SI_RIGHT: return c.m_gamepad ? triggerName( true ) : L( "rechts", "right" );
    case SI_UP: return L( "hoch", "up" );
    default: return L( "runter", "down" );
    }
}

void Skimo::drawInput( SportContextS &c, int in, Vector2 at, float r, Color col ) const
{
    // A disc; on it the button's name, or an arrow for a direction (the triggers by name with a gamepad).
    const Color dark = { 14, 20, 34, 235 };
    DrawCircleV( at, r, dark );
    DrawRing( at, r - 2.5f * Ui::scale(), r, 0.0f, 360.0f, 40, col );
    const bool named = in == SI_ACTION || ( c.m_gamepad && ( in == SI_LEFT || in == SI_RIGHT ) );
    if ( named )
    {
        const std::string t = inputName( c, in );
        const float       size = r * ( t.size() > 3 ? 0.55f : 0.8f );
        c.m_ui.text( t, at.x, at.y - size * 0.55f, size, col, AlignE::CENTER, false );
        return;
    }
    const float a = r * 0.55f;
    Vector2     tip{}, b1{}, b2{};
    switch ( in )
    {
    case SI_LEFT: tip = { at.x - a, at.y }, b1 = { at.x + a * 0.6f, at.y + a * 0.8f }, b2 = { at.x + a * 0.6f, at.y - a * 0.8f }; break;
    case SI_RIGHT: tip = { at.x + a, at.y }, b1 = { at.x - a * 0.6f, at.y - a * 0.8f }, b2 = { at.x - a * 0.6f, at.y + a * 0.8f }; break;
    case SI_UP: tip = { at.x, at.y - a }, b1 = { at.x - a * 0.8f, at.y + a * 0.6f }, b2 = { at.x + a * 0.8f, at.y + a * 0.6f }; break;
    default: tip = { at.x, at.y + a }, b1 = { at.x + a * 0.8f, at.y - a * 0.6f }, b2 = { at.x - a * 0.8f, at.y - a * 0.6f }; break;
    }
    DrawTriangle( tip, b1, b2, col );
    DrawTriangle( tip, b2, b1, col );
}

void Skimo::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, accent = { 255, 196, 40, 255 };

    // The title: the venue, the round and the heat, who races.
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( L( "Skibergsteigen \xC2\xB7 ", "Ski mountaineering \xC2\xB7 " ) ) + m_course.spec().m_name, 40 * s, 32 * s, 28 * s, ink );
    std::string sub = SkimoEvent::roundName( m_event.round() );
    if ( m_event.round() > SR_QUALI && m_event.round() < SR_FINAL ) sub += " " + std::to_string( m_heatNo + 1 );
    if ( m_players > 1 ) sub += "  \xC2\xB7  " + Race::humanName( m_humanUp, m_players );
    const float best = c.m_settings.best( "skimo", m_course.spec().m_name ).m_time;
    if ( best > 0.0f ) sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + clockText( best );
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    if ( m_stage == StageE::RACE || m_stage == StageE::READY )
    {
        ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
        const SkimoRacerS &me = m_heat->racers()[m_me];
        ui.text( raceClock( me.m_finish > 0.0f ? me.m_finish : m_heat->clock() ), w - 134 * s, 30 * s, 46 * s, ink, AlignE::CENTER );
        drawProfile( c );
        if ( m_heat->racers().size() > 1 ) drawOrder( c );
        if ( m_stage == StageE::RACE && m_finishSeen < 0.0f )
        {
            const SkimoModeE mode = me.m_mode;
            if ( mode == SkimoModeE::KICK || mode == SkimoModeE::TRANS )
                drawSequence( c );
            else
                drawClimbPanel( c );
        }
    }
    drawTables( c );
}

void Skimo::drawProfile( SportContextS &c )
{
    // The course's heights along it: the climb, the transitions marked, the descent; a dot for every racer.
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() );
    const Rectangle box = { w * 0.5f - 230 * s, 24 * s, 460 * s, 66 * s };
    c.m_ui.panel( box, { 10, 18, 34, 150 } );
    const float len = m_course.length(), top = m_course.vertical() + 2.0f;
    auto        P = [&]( float sAlong )
    {
        const float y = m_course.at( sAlong ).m_pos.y;
        return Vector2{ box.x + 12 * s + ( box.width - 24 * s ) * sAlong / len, box.y + box.height - 10 * s - ( box.height - 22 * s ) * clampf( y / top, 0.0f, 1.0f ) };
    };
    Vector2 last = P( 0.0f );
    for ( float a = 4.0f; a <= len; a += 4.0f )
    {
        const Vector2 p = P( a );
        const bool    down = a > m_course.begins( SkimoPartE::DESCENT );
        DrawLineEx( last, p, 2.5f * s, down ? Color{ 120, 180, 255, 255 } : Color{ 230, 234, 242, 255 } );
        last = p;
    }
    for ( int k = 0; k < 3; ++k )
    {
        const Vector2 p = P( m_course.stop( k ) );
        DrawLineEx( { p.x, p.y - 8 * s }, { p.x, p.y + 4 * s }, 2.0f * s, { 255, 196, 40, 255 } );
        c.m_ui.text( "T" + std::to_string( k + 1 ), p.x, p.y - 26 * s, 15 * s, { 255, 196, 40, 255 }, AlignE::CENTER );
    }
    const Vector2 f = P( m_course.finish() );
    DrawLineEx( { f.x, f.y - 10 * s }, { f.x, f.y + 4 * s }, 2.0f * s, { 230, 60, 60, 255 } );
    for ( size_t k = 0; k < m_heat->racers().size(); ++k )
    {
        const SkimoRacerS &r = m_heat->racers()[k];
        if ( r.m_puppet && r.m_finish >= Hidden - 1.0f ) continue;
        if ( static_cast<int>( k ) == m_me ) continue;
        DrawCircleV( P( std::min( r.m_s, m_course.finish() ) ), 4.0f * s, { r.m_suit[0].r, r.m_suit[0].g, r.m_suit[0].b, 255 } );
    }
    const SkimoRacerS &me = m_heat->racers()[m_me];
    const Vector2      p = P( std::min( me.m_s, m_course.finish() ) );
    DrawCircleV( p, 6.5f * s, { 255, 196, 40, 255 } );
    DrawCircleV( p, 3.5f * s, { 20, 20, 24, 255 } );
}

void Skimo::drawOrder( SportContextS &c )
{
    // The heat's order: who leads, where each one is, the times once over the line.
    Ui                    &ui = c.m_ui;
    const float            s = Ui::scale();
    const float            w = static_cast<float>( GetScreenWidth() );
    const std::vector<int> order = m_heat->order();
    std::vector<int>       shown;
    for ( int i : order )
        if ( !( m_heat->racers()[i].m_puppet && m_heat->racers()[i].m_finish >= Hidden - 1.0f ) ) shown.push_back( i );
    const float x = w - 300 * s, y = 108 * s, rowH = 27 * s;
    ui.panel( { x, y, 276 * s, 14 * s + rowH * static_cast<float>( shown.size() ) }, { 10, 18, 34, 160 } );
    for ( size_t k = 0; k < shown.size(); ++k )
    {
        const SkimoRacerS &r = m_heat->racers()[shown[k]];
        const float        ry = y + 8 * s + rowH * static_cast<float>( k );
        const bool         me = shown[k] == m_me;
        const Color        col = me ? Color{ 255, 196, 40, 255 } : Color{ 240, 242, 248, 255 };
        DrawRectangleRec( { x + 10 * s, ry + 4 * s, 6 * s, 16 * s }, r.m_suit[0] );
        ui.text( std::to_string( k + 1 ), x + 30 * s, ry, 19 * s, col, AlignE::CENTER );
        std::string name = r.m_name;
        if ( name.size() > 17 ) name = name.substr( 0, name.find( ' ' ) == std::string::npos ? 16 : name.find( ' ' ) + 2 ) + ".";
        ui.text( name, x + 44 * s, ry, 19 * s, col );
        const std::string where = r.m_finish > 0.0f ? clockText( r.m_finish ) : partName( m_course.part( r.m_s ) );
        ui.text( where, x + 266 * s, ry, 17 * s, r.m_finish > 0.0f ? col : Color{ 170, 182, 200, 255 }, AlignE::RIGHT );
    }
}

void Skimo::drawClimbPanel( SportContextS &c )
{
    Ui                &ui = c.m_ui;
    const float        s = Ui::scale();
    const float        w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const SkimoRacerS &me = m_heat->racers()[m_me];
    const Color        glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 180, 190, 208, 255 };
    const Color        good = goodColor(), bad = badColor(), warn = warnColor();
    if ( me.m_mode == SkimoModeE::DOWN || me.m_mode == SkimoModeE::DONE )
    {
        // The descent: the speed, the gates.
        const float px = 24 * s, py = h - 112 * s;
        ui.panel( { px, py, 300 * s, 88 * s }, glass );
        ui.text( number( me.m_v * 3.6f, 0 ) + " km/h", px + 16 * s, py + 8 * s, 38 * s, ink );
        const int gates = static_cast<int>( m_course.gates().size() );
        ui.text( std::string( L( "Tore ", "Gates " ) ) + std::to_string( std::min( me.m_gate, gates ) ) + " / " + std::to_string( gates ) +
                     ( me.m_missed > 0 ? std::string( L( "  \xC2\xB7  verpasst ", "  \xC2\xB7  missed " ) ) + std::to_string( me.m_missed ) : std::string() ),
                 px + 16 * s, py + 56 * s, 20 * s, me.m_missed > 0 ? bad : dim );
        if ( me.m_tuck > 0.6f ) ui.text( L( "Hocke", "tuck" ), px + 284 * s, py + 18 * s, 22 * s, good, AlignE::RIGHT );
        if ( m_gateFlash >= 0.0f && m_gateFlash < 1.5f )
            ui.text( std::string( L( "Tor verpasst  +", "Gate missed  +" ) ) + number( m_rules.m_gatePenalty, 0 ) + " s", w * 0.5f, h * 0.30f, 40 * s, bad, AlignE::CENTER );
        return;
    }
    // The climb: the pulse and its zones, the legs, the stride's rhythm.
    const float px = 24 * s, py = h - 158 * s, pw = 380 * s;
    ui.panel( { px, py, pw, 134 * s }, glass );
    const bool  red = me.m_pulse > 186.0f;
    const Color pc = red ? bad : me.m_pulse > 172.0f ? warn : good;
    ui.text( number( me.m_pulse, 0 ), px + 16 * s, py + 6 * s, 40 * s, pc );
    ui.text( L( "Puls", "bpm" ), px + 92 * s, py + 22 * s, 18 * s, dim );
    // The pulse's scale: 100 .. 200, green, yellow, red from 186.
    {
        const float bx = px + 140 * s, by = py + 18 * s, bw = pw - 156 * s, bh = 12 * s;
        auto        X = [&]( float bpm ) { return bx + bw * clampf( ( bpm - 100.0f ) / 100.0f, 0.0f, 1.0f ); };
        DrawRectangleRec( { bx, by, X( 172.0f ) - bx, bh }, { good.r, good.g, good.b, 150 } );
        DrawRectangleRec( { X( 172.0f ), by, X( 186.0f ) - X( 172.0f ), bh }, { warn.r, warn.g, warn.b, 170 } );
        DrawRectangleRec( { X( 186.0f ), by, bx + bw - X( 186.0f ), bh }, { bad.r, bad.g, bad.b, 190 } );
        DrawRectangleRec( { X( me.m_pulse ) - 2 * s, by - 5 * s, 4 * s, bh + 10 * s }, ink );
        if ( red ) ui.text( L( "rote Zone!", "red zone!" ), bx + bw, by + 16 * s, 17 * s, bad, AlignE::RIGHT );
        else if ( me.m_acid > 0.05f )
            ui.text( std::string( L( "Beine sauer ", "legs sour " ) ) + std::to_string( static_cast<int>( me.m_acid * 100.0f + 0.5f ) ) + " %", bx + bw, by + 16 * s,
                     17 * s, warn, AlignE::RIGHT );
    }
    // The stride: the needle runs from the last one; red until the ski's slide is done (a stride there slips), then
    // full speed (it costs most), the race pace, easy.
    {
        const float T = m_heat->slideTime( m_me ), span = T * 2.0f;
        const float bx = px + 16 * s, by = py + 72 * s, bw = pw - 70 * s, bh = 16 * s;
        auto        X = [&]( float t ) { return bx + bw * clampf( t / span, 0.0f, 1.0f ); };
        DrawRectangleRec( { bx, by, bw, bh }, { 30, 36, 50, 220 } );
        DrawRectangleRec( { bx, by, X( T * m_rules.m_early ) - bx, bh }, { bad.r, bad.g, bad.b, 150 } );
        DrawRectangleRec( { X( T * m_rules.m_early ), by, X( T / 0.93f ) - X( T * m_rules.m_early ), bh }, { warn.r, warn.g, warn.b, 210 } );
        DrawRectangleRec( { X( T / 0.93f ), by, X( T / 0.80f ) - X( T / 0.93f ), bh }, { good.r, good.g, good.b, 220 } );
        DrawRectangleRec( { X( T / 0.80f ), by, bx + bw - X( T / 0.80f ), bh }, { 90, 120, 160, 160 } );
        DrawRectangleRec( { X( me.m_since ) - 2 * s, by - 5 * s, 4 * s, bh + 10 * s }, ink );
        // The foot that goes next.
        const int   next = me.m_stance;
        const float ax = px + pw - 30 * s, ay = by + bh * 0.5f;
        drawInput( c, next == 0 ? SI_LEFT : SI_RIGHT, { ax, ay }, 17 * s, me.m_since >= T * m_rules.m_early ? good : dim );
    }
    std::string state = me.m_mode == SkimoModeE::BOOT ? L( "Bootpack: Schritte im Takt", "Bootpack: steps on the beat" ) : L( "Schritte im Wechsel", "Strides in turn" );
    Color       stateCol = dim;
    if ( m_strideFlash >= 0.0f && m_strideFlash < 0.5f && m_strideJudge != 0 )
    {
        state = m_strideJudge < 0 ? L( "Zu fr\xC3\xBC" "h \xE2\x80\x93 der Ski rutscht", "Too early \xE2\x80\x93 the ski slips" ) : L( "Gleicher Fu\xC3\x9F!", "Same foot twice!" );
        stateCol = bad;
    }
    else if ( me.m_blocked )
    {
        state = L( "Hinter dem Vordermann \xE2\x80\x93 kein Platz zum \xC3\x9C" "berholen", "Stuck behind \xE2\x80\x93 no room to pass" );
        stateCol = warn;
    }
    ui.text( state, px + 16 * s, py + 98 * s, 17 * s, stateCol );
    ui.text( number( me.m_v * 3.6f, 1 ) + " km/h", px + pw - 16 * s, py + 98 * s, 17 * s, dim, AlignE::RIGHT );
}

void Skimo::drawSequence( SportContextS &c )
{
    // The sequence: its inputs in a row with what each does; the one due ringed, the ring closing on it; done ones
    // ticked; the last press judged.
    Ui                 &ui = c.m_ui;
    const float         s = Ui::scale();
    const float         w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const SkimoRacerS  &me = m_heat->racers()[m_me];
    const SkimoSeqS    &q = me.m_seq;
    if ( q.m_kind < 0 ) return;
    const SkimoRecipeS &rec = skimoRecipe( q.m_kind );
    const Color         good = goodColor(), bad = badColor(), ink = { 250, 250, 252, 255 }, dim = { 150, 160, 180, 255 };
    const float         pw = 150 * s * static_cast<float>( rec.m_count ) + 40 * s, ph = 176 * s;
    const float         px = w * 0.5f - pw * 0.5f, py = h - ph - 24 * s;
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, 190 } );
    const char *titleDe = q.m_kind <= SQ_KICK_RIGHT ? "Spitzkehre" : q.m_kind == SQ_T1 ? "Wechsel 1: Ski auf den Rucksack" : q.m_kind == SQ_T2 ? "Wechsel 2: Ski an" : "Wechsel 3: Felle ab";
    const char *titleEn = q.m_kind <= SQ_KICK_RIGHT ? "Kick turn" : q.m_kind == SQ_T1 ? "Transition 1: skis on the pack" : q.m_kind == SQ_T2 ? "Transition 2: skis on" : "Transition 3: skins off";
    ui.text( L( titleDe, titleEn ), w * 0.5f, py + 8 * s, 24 * s, ink, AlignE::CENTER );
    const float r = 30 * s;
    for ( int k = 0; k < rec.m_count; ++k )
    {
        const Vector2 at = { px + 20 * s + 150 * s * ( k + 0.5f ), py + 86 * s };
        const bool    doneStep = k < q.m_step || ( k == q.m_step && q.m_state == 1 );
        const bool    due = k == q.m_step && q.m_state == 0;
        Color         col = doneStep ? good : due ? ink : dim;
        Vector2       shake = { 0.0f, 0.0f };
        if ( k == q.m_step && q.m_state == 2 )
        {
            col = bad;
            shake.x = 5 * s * std::sin( q.m_clock * 60.0f );
        }
        if ( rec.m_autoMask & ( 1 << k ) )
        {
            // By itself: a small mark, no button.
            DrawCircleV( at, r * 0.42f, doneStep ? good : Color{ 70, 80, 100, 255 } );
            ui.text( L( rec.m_de[k], rec.m_en[k] ), at.x, at.y + r + 8 * s, 16 * s, doneStep ? good : dim, AlignE::CENTER );
            continue;
        }
        drawInput( c, rec.m_in[k], at + shake, r, col );
        if ( due )
        {
            // The ring closes onto the disc at the moment to press; its last stretch, the window, is green.
            const float u = clampf( q.m_clock / rec.m_ring, 0.0f, 1.3f );
            const float rr = r * ( 1.0f + 1.4f * std::max( 0.0f, 1.0f - u ) );
            const bool  window = std::fabs( q.m_clock - rec.m_ring ) <= m_rules.m_window;
            const Color rc = window ? good : u > 1.0f ? Color{ 255, 196, 40, 255 } : ink;
            DrawRing( at, rr, rr + 4.0f * s, 0.0f, 360.0f, 48, rc );
        }
        ui.text( L( rec.m_de[k], rec.m_en[k] ), at.x, at.y + r + 8 * s, 16 * s, doneStep ? good : due ? ink : dim, AlignE::CENTER );
    }
    if ( m_seqFlash >= 0.0f && m_seqFlash < 0.7f )
    {
        const int   j = m_seqJudge;
        const char *de = j == 2 ? "Perfekt!" : j == 1 ? "Gut" : j == 0 ? "Sp\xC3\xA4t" : j == -1 ? "Zu fr\xC3\xBC" "h!" : "Falsche Taste!";
        const char *en = j == 2 ? "Perfect!" : j == 1 ? "Good" : j == 0 ? "Late" : j == -1 ? "Too early!" : "Wrong input!";
        ui.text( L( de, en ), w * 0.5f, py - 44 * s, 34 * s, j == 2 ? good : j >= 0 ? ink : bad, AlignE::CENTER );
    }
    if ( q.m_lost > 0.05f )
        ui.text( "+" + number( q.m_lost, 1 ) + " s", px + pw - 14 * s, py + 10 * s, 18 * s, bad, AlignE::RIGHT );
}

void Skimo::drawTables( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color panel = { 10, 18, 34, 228 }, ink = { 250, 250, 252, 255 }, dim = { 180, 190, 208, 255 }, accent = { 255, 196, 40, 255 };
    const Color good = goodColor(), bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const std::vector<SkimoAthleteS> &field = m_event.field();

    // The perfect transition, the finish: big in the middle while racing.
    if ( m_stage == StageE::RACE )
    {
        if ( m_perfectFlash >= 0.0f && m_perfectFlash < 1.4f )
        {
            const SkimoRacerS &me = m_heat->racers()[m_me];
            const bool         kick = me.m_mode == SkimoModeE::SKIN && me.m_trans == 0;
            ui.text( kick ? L( "Saubere Spitzkehre!", "Clean kick turn!" ) : L( "Perfekter Wechsel!", "Perfect transition!" ), w * 0.5f, h * 0.24f, 44 * s, good,
                     AlignE::CENTER );
        }
        if ( m_finishSeen >= 0.0f )
        {
            const SkimoRacerS &me = m_heat->racers()[m_me];
            ui.panel( { w * 0.5f - 230 * s, h * 0.30f, 460 * s, 128 * s }, panel );
            ui.text( raceClock( me.m_finish ), w * 0.5f, h * 0.30f + 10 * s, 56 * s, ink, AlignE::CENTER );
            const std::vector<int> order = m_heat->order();
            int                    place = 1;
            for ( int i : order )
            {
                if ( i == m_me ) break;
                ++place;
            }
            const std::string line = m_heat->racers().size() > 1 ? std::string( L( "Platz ", "Place " ) ) + std::to_string( place ) + L( " im Lauf", " in the heat" )
                                                                  : std::string( L( "Qualifikation", "Qualification" ) );
            ui.text( line, w * 0.5f, h * 0.30f + 80 * s, 26 * s, accent, AlignE::CENTER );
        }
        return;
    }
    if ( m_stage == StageE::READY )
    {
        if ( m_countdown < 0.0f )
        {
            ui.panel( { w * 0.5f - 320 * s, h - 170 * s, 640 * s, 120 * s }, panel );
            ui.text( ( m_players > 1 ? Race::humanName( m_humanUp, m_players ) + ":  " : std::string() ) + act + L( ": Start", ": start" ), w * 0.5f, h - 158 * s, 30 * s,
                     ink, AlignE::CENTER );
            ui.text( c.m_gamepad ? L( "LT und RT im Wechsel: Schritte \xC2\xB7 jeder, wenn der Ski ausgeglitten ist", "LT and RT in turn: strides \xC2\xB7 each when the ski has slid" )
                                 : L( "Pfeile links und rechts im Wechsel: Schritte \xC2\xB7 jeder, wenn der Ski ausgeglitten ist",
                                      "Arrows left and right in turn: strides \xC2\xB7 each when the ski has slid" ),
                     w * 0.5f, h - 112 * s, 20 * s, dim, AlignE::CENTER );
        }
        else
        {
            const int n = static_cast<int>( std::ceil( m_countdown ) );
            ui.text( std::to_string( n ), w * 0.5f, h * 0.32f, 110 * s, accent, AlignE::CENTER );
        }
        return;
    }

    const float pw = 760 * s, ph = 560 * s, px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f + 20 * s;
    auto        row = [&]( float y, int place, const SkimoRacerS &r, const std::string &right, const std::string &mark, Color markCol )
    {
        const bool me = r.m_human >= 0;
        if ( me ) DrawRectangleRec( { px + 12 * s, y - 2 * s, pw - 24 * s, 30 * s }, { 255, 196, 40, 40 } );
        if ( place > 0 ) ui.text( std::to_string( place ), px + 44 * s, y, 22 * s, dim, AlignE::CENTER );
        DrawRectangleRec( { px + 66 * s, y + 5 * s, 8 * s, 18 * s }, r.m_suit[0] );
        ui.text( r.m_name, px + 86 * s, y, 22 * s, me ? accent : ink );
        ui.text( r.m_nation, px + pw * 0.56f, y, 20 * s, dim );
        ui.text( right, px + pw * 0.84f, y, 22 * s, me ? accent : ink, AlignE::RIGHT );
        if ( !mark.empty() ) ui.text( mark, px + pw - 26 * s, y, 20 * s, markCol, AlignE::RIGHT );
    };
    auto footer = [&]( const std::string &t ) { drawBoardFoot( ui, t, w * 0.5f, py + ph + 14 * s, 23 * s ); };

    if ( m_stage == StageE::INTRO )
    {
        // The heat coming up: its racers by their seeds, or the qualification's rules.
        ui.panel( { px, py, pw, ph }, panel );
        std::string title = SkimoEvent::roundName( m_event.round() );
        if ( m_event.round() > SR_QUALI && m_event.round() < SR_FINAL ) title += " " + std::to_string( m_heatNo + 1 );
        ui.text( title, w * 0.5f, py + 16 * s, 36 * s, ink, AlignE::CENTER );
        if ( m_event.round() == SR_QUALI )
        {
            ui.text( L( "Allein gegen die Uhr \xE2\x80\x93 die besten 30 von 36 kommen ins Viertelfinale.",
                        "Alone against the clock \xE2\x80\x93 the best 30 of 36 go on to the quarter-finals." ),
                     w * 0.5f, py + 78 * s, 22 * s, dim, AlignE::CENTER );
            float lead = 0.0f;
            int   leader = -1;
            for ( size_t i = 0; i < field.size(); ++i )
                if ( field[i].m_quali > 0.0f && ( leader < 0 || field[i].m_quali < lead ) )
                {
                    lead = field[i].m_quali;
                    leader = static_cast<int>( i );
                }
            if ( leader >= 0 )
                ui.text( std::string( L( "Schnellste Zeit: ", "Fastest time: " ) ) + raceClock( lead ) + "  (" + field[leader].m_racer.m_name + ")", w * 0.5f, py + 118 * s,
                         24 * s, accent, AlignE::CENTER );
            const char *lines[][2] = {
                { "Aufstieg: Schritte im Wechsel, jeder wenn der Ski ausgeglitten ist. Schneller kostet Puls.",
                  "Climb: strides in turn, each when the ski has slid. Faster costs pulse." },
                { "\xC3\x9C" "ber 186 die rote Zone: die Beine werden sauer, der Rest des Rennens wird langsamer.",
                  "Over 186 the red zone: the legs go sour, the rest of the race gets slower." },
                { "Spitzkehre: ein Ring, Wechsel: zwei Ringe \xE2\x80\x93 immer die Aktionstaste, wenn der Ring sich schlie\xC3\x9Ft.",
                  "Kick turn: one ring, transition: two rings \xE2\x80\x93 always the action button as the ring closes." },
                { "Abfahrt: der L\xC3\xA4ufer f\xC3\xA4hrt die Tore selbst (verpasst: +5 s); der Stick lenkt, RT oder Aktion halten gibt Hocke.",
                  "Descent: the skier takes the gates himself (missed: +5 s); the stick steers, RT or the action held tucks." } };
            for ( int k = 0; k < 4; ++k ) ui.text( L( lines[k][0], lines[k][1] ), w * 0.5f, py + 190 * s + k * 44 * s, 20 * s, ink, AlignE::CENTER );
        }
        else
        {
            const SkimoHeatS &heat = m_event.heats()[m_heatNo];
            if ( m_event.round() == SR_FINAL )
                ui.text( L( "Das Finale: wer zuerst im Ziel ist, gewinnt.", "The final: first over the line wins." ), w * 0.5f, py + 66 * s, 19 * s, dim, AlignE::CENTER );
            else
                ui.text( L( "Sechs am Start \xE2\x80\x93 die ersten zwei kommen weiter, dazu die zwei schnellsten der \xC3\xBC" "brigen L\xC3\xA4ufer.",
                            "Six at the start \xE2\x80\x93 the first two go on, and the two fastest of the rest." ),
                         w * 0.5f, py + 66 * s, 19 * s, dim, AlignE::CENTER );
            for ( size_t k = 0; k < heat.m_who.size(); ++k )
            {
                const SkimoAthleteS &a = field[heat.m_who[k]];
                row( py + 112 * s + k * 38 * s, 0, a.m_racer, std::string( L( "Quali ", "qual. " ) ) + std::to_string( a.m_qualiRank ), "", ink );
            }
            if ( m_shared )
                ui.text( m_pass == 0 ? L( "Beide Spieler im selben Lauf: erst Spieler 1, dann Spieler 2 gegen die aufgezeichnete Fahrt.",
                                          "Both players in one heat: player 1 first, then player 2 against the recorded run." )
                                     : L( "Spieler 2: gegen die aufgezeichnete Fahrt von Spieler 1 und den anderen.", "Player 2: against the recorded run of player 1 and the others." ),
                         w * 0.5f, py + ph - 60 * s, 19 * s, accent, AlignE::CENTER );
        }
        footer( ( m_players > 1 ? Race::humanName( m_humanUp, m_players ) + ":  " : std::string() ) + act + L( ": zum Start", ": to the start" ) + "    " + back +
                L( ": Men\xC3\xBC", ": menu" ) );
        return;
    }
    if ( m_stage == StageE::RESULT )
    {
        const TvReveal reveal( "skimo:result", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, panel );
        const bool quali = m_heat->racers().size() == 1;
        std::string title = std::string( L( "Ergebnis \xC2\xB7 ", "Result \xC2\xB7 " ) ) + SkimoEvent::roundName( m_event.round() );
        if ( m_event.round() > SR_QUALI && m_event.round() < SR_FINAL ) title += " " + std::to_string( m_heatNo + 1 );
        ui.text( title, w * 0.5f, py + 16 * s, 34 * s, ink, AlignE::CENTER );
        const SkimoRacerS &me = m_heat->racers()[m_me];
        if ( quali )
        {
            // The qualification so far: where the player's time puts him.
            int rank = 1;
            for ( const SkimoAthleteS &a : field )
                if ( a.m_quali > 0.0f && a.m_quali < me.m_finish && a.m_racer.m_athlete != me.m_athlete ) ++rank;
            ui.text( raceClock( me.m_finish ), w * 0.5f, py + 80 * s, 60 * s, m_newBest ? accent : ink, AlignE::CENTER );
            if ( m_newBest ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), w * 0.5f, py + 150 * s, 24 * s, accent, AlignE::CENTER );
            ui.text( std::string( L( "Rang ", "Rank " ) ) + std::to_string( rank ) + L( " von 36", " of 36" ), w * 0.5f, py + 190 * s, 34 * s, rank <= SkimoEvent::Quarter ? good : bad,
                     AlignE::CENTER );
            ui.text( rank <= SkimoEvent::Quarter ? L( "Im Viertelfinale!", "Into the quarter-finals!" ) : L( "Nicht qualifiziert", "Not qualified" ), w * 0.5f, py + 236 * s, 26 * s,
                     rank <= SkimoEvent::Quarter ? good : bad, AlignE::CENTER );
            ui.text( std::string( L( "Spitzkehren und Wechsel fehlerfrei: ", "Kick turns and transitions clean: " ) ) + std::to_string( me.m_perfects ) +
                         std::string( L( "  \xC2\xB7  verloren ", "  \xC2\xB7  lost " ) ) + number( me.m_seqLost, 1 ) + " s",
                     w * 0.5f, py + 300 * s, 21 * s, dim, AlignE::CENTER );
            ui.text( std::string( L( "h\xC3\xB6" "chster Puls ", "highest pulse " ) ) + number( me.m_maxPulse, 0 ) +
                         std::string( L( "  \xC2\xB7  in der roten Zone ", "  \xC2\xB7  in the red zone " ) ) + number( me.m_red, 0 ) + " s",
                     w * 0.5f, py + 336 * s, 21 * s, dim, AlignE::CENTER );
            ui.text( std::string( L( "Zwischenzeiten: T1 ", "Splits: T1 " ) ) + clockText( me.m_splits[0] ) + "  \xC2\xB7  T2 " + clockText( me.m_splits[1] ) + "  \xC2\xB7  T3 " +
                         clockText( me.m_splits[2] ),
                     w * 0.5f, py + 372 * s, 21 * s, dim, AlignE::CENTER );
        }
        else
        {
            const SkimoHeatS *heat = m_event.round() < SR_OVER && m_heatNo < static_cast<int>( m_event.heats().size() ) ? &m_event.heats()[m_heatNo] : nullptr;
            const float       lead = m_resultTimes.empty() ? 0.0f : m_resultTimes[m_resultOrder[0]];
            for ( size_t k = 0; k < m_resultOrder.size(); ++k )
            {
                const int          lane = m_resultOrder[k];
                const SkimoRacerS &r = m_heat->racers()[lane];
                const float        t = m_resultTimes[lane];
                std::string        right = t >= Hidden - 1.0f ? L( "noch am Start", "still to race" ) : k == 0 ? raceClock( t ) : raceClock( t ) + "  +" + raceClock( t - lead );
                std::string        mark;
                Color              markCol = dim;
                if ( heat && heat->m_done && lane < static_cast<int>( heat->m_through.size() ) && m_event.round() != SR_FINAL )
                {
                    const char th = heat->m_through[lane];
                    mark = th == 'Q' ? "Q" : th == 'L' ? "LL" : L( "aus", "out" );
                    markCol = th == ' ' ? bad : good;
                }
                if ( m_event.round() == SR_FINAL && k < 3 && heat && heat->m_done )
                {
                    static const char *const medalDe[3] = { "Gold", "Silber", "Bronze" }, *const medalEn[3] = { "Gold", "Silver", "Bronze" };
                    mark = L( medalDe[k], medalEn[k] );
                    markCol = accent;
                }
                row( py + 80 * s + k * 38 * s, t >= Hidden - 1.0f ? 0 : static_cast<int>( k ) + 1, r, right, mark, markCol );
            }
            if ( m_newBest ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), w * 0.5f, py + 330 * s, 26 * s, accent, AlignE::CENTER );
            if ( m_event.round() != SR_FINAL && m_event.round() != SR_OVER )
                ui.text( L( "Q: weiter als einer der ersten zwei  \xC2\xB7  LL: weiter als einer der zwei schnellsten der \xC3\xBC" "brigen",
                            "Q: through in the first two  \xC2\xB7  LL: through as one of the two fastest of the rest" ),
                         w * 0.5f, py + ph - 56 * s, 18 * s, dim, AlignE::CENTER );
        }
        footer( act + L( ": weiter", ": on" ) );
        return;
    }
    if ( m_stage == StageE::ROUND )
    {
        // The next round: its heats; the player's highlighted; or the news that he is out.
        ui.panel( { px - 120 * s, py, pw + 240 * s, ph }, panel );
        ui.text( SkimoEvent::roundName( m_event.round() ), w * 0.5f, py + 16 * s, 36 * s, ink, AlignE::CENTER );
        const std::vector<SkimoHeatS> &heats = m_event.heats();
        const int                      n = static_cast<int>( heats.size() );
        const int                      cols = std::min( n, 3 );
        const float                    cw = ( pw + 200 * s ) / static_cast<float>( cols );
        for ( int k = 0; k < n; ++k )
        {
            const float cx = px - 100 * s + cw * static_cast<float>( k % cols ), cy = py + 80 * s + 230 * s * static_cast<float>( k / cols );
            ui.text( SkimoEvent::roundName( m_event.round() ) + ( n > 1 ? " " + std::to_string( k + 1 ) : std::string() ), cx + 10 * s, cy, 22 * s, accent );
            for ( size_t j = 0; j < heats[k].m_who.size(); ++j )
            {
                const SkimoRacerS &r = field[heats[k].m_who[j]].m_racer;
                DrawRectangleRec( { cx + 10 * s, cy + 36 * s + j * 30 * s, 6 * s, 18 * s }, r.m_suit[0] );
                ui.text( r.m_name, cx + 24 * s, cy + 32 * s + j * 30 * s, 20 * s, r.m_human >= 0 ? accent : ink );
            }
        }
        if ( m_event.humanHeats().empty() )
            ui.text( m_players > 1 ? L( "Beide Spieler ausgeschieden \xE2\x80\x93 der Rest wird ausgefahren.", "Both players out \xE2\x80\x93 the rest is raced out." )
                                   : L( "Ausgeschieden \xE2\x80\x93 der Rest wird ausgefahren.", "Out \xE2\x80\x93 the rest is raced out." ),
                     w * 0.5f, py + ph - 50 * s, 24 * s, bad, AlignE::CENTER );
        footer( act + L( ": weiter", ": on" ) );
        return;
    }
    if ( m_stage == StageE::OVER )
    {
        // The final ranking: the podium on top, ten places and the players.
        const TvReveal         reveal( "skimo:final", { px, py, pw, ph } );
        const std::vector<int> order = m_event.ranking();
        BoardS                 b;
        b.m_title = std::string( L( "Endergebnis \xC2\xB7 ", "Final result \xC2\xB7 " ) ) + m_course.spec().m_name;
        b.m_medals = true;
        for ( int k : boardPlaces( static_cast<int>( order.size() ), 12, [&]( int i ) { return field[order[i]].m_racer.m_human >= 0; } ) )
        {
            const SkimoAthleteS &a = field[order[k]];
            BoardRowS            r;
            r.m_place = k + 1;
            r.m_name = a.m_racer.m_name;
            r.m_nation = a.m_racer.m_nation;
            r.m_human = a.m_racer.m_human >= 0;
            r.m_resultTone = k < 3 ? BoardToneE::INK : BoardToneE::DIM;
            r.m_result = a.m_out == SR_FINAL ? L( "Finale", "final" ) : a.m_out == SR_SEMI ? L( "Halbfinale", "semi-final" )
                                           : a.m_out == SR_QUARTER                       ? L( "Viertelfinale", "quarter-final" )
                                                                                         : L( "Qualifikation", "qualification" );
            b.m_rows.push_back( r );
        }
        drawResultTable( ui, { px, py, pw, ph }, b );
        footer( m_eventMode ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" ) );
    }
}

std::string Skimo::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    if ( m_stage != StageE::RACE || !m_heat ) return "";
    const SkimoRacerS &me = m_heat->racers()[m_me];
    const std::string  feet = c.m_gamepad ? L( "LT und RT", "LT and RT" ) : L( "Pfeile links und rechts", "Arrows left and right" );
    switch ( me.m_mode )
    {
    case SkimoModeE::SKIN:
        if ( me.m_pulse > 186.0f ) return L( "Rote Zone: ruhiger schreiten, sonst werden die Beine sauer", "Red zone: stride calmer or the legs go sour" );
        if ( me.m_timing < 0 && me.m_strideAge < 1.0f ) return L( "Zu fr\xC3\xBC" "h: warte, bis der Balken aus dem Roten ist", "Too early: wait until the bar leaves the red" );
        if ( me.m_s < 40.0f )
            return feet + L( " im Wechsel: ein Schritt, wenn der Balken gelb oder gr\xC3\xBCn ist \xE2\x80\x93 im Takt, nicht h\xC3\xA4mmern",
                             " in turn: a stride when the bar is yellow or green \xE2\x80\x93 in rhythm, no hammering" );
        if ( m_course.part( me.m_s ) == SkimoPartE::START && me.m_s < 70.0f )
            return L( "Vorne in die Spitzkehren: dort ist nur eine Spur, \xC3\xBC" "berholen geht nicht", "Get ahead before the switchbacks: one track there, no passing" );
        return "";
    case SkimoModeE::KICK:
        return L( "Spitzkehre: die gezeigte Taste dr\xC3\xBC" "cken, wenn der Ring die Scheibe erreicht", "Kick turn: press the shown input when the ring reaches the disc" );
    case SkimoModeE::TRANS:
        return L( "Wechsel: die Tasten der Reihe nach \xE2\x80\x93 jede, wenn ihr Ring sich schlie\xC3\x9Ft. Zu fr\xC3\xBC" "h kostet Zeit",
                  "Transition: the inputs in order \xE2\x80\x93 each when its ring closes. Too early costs time" );
    case SkimoModeE::BOOT: return L( "Zu Fu\xC3\x9F die Stufen hoch: Schritte im Takt, je steiler, desto langsamer", "On foot up the steps: steps on the beat, slower as it steepens" );
    case SkimoModeE::DOWN:
        if ( me.m_fallT >= 0.0f )
            return L( "Gest\xC3\xBCrzt: nicht quer in den Tiefschnee am Rand lenken und mit geraden Ski landen",
                      "Fallen: do not steer across into the deep snow at the edge, and land with the skis straight" );
        return std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( ": durch die Tore lenken  \xC2\xB7  ", ": steer through the gates  \xC2\xB7  " ) +
               ( c.m_gamepad ? triggerName( true ) : act ) + L( " halten: Hocke", " held: tuck" );
    default: return "";
    }
}

float Skimo::guideTimeScale() const
{
    // The first time the kick turns and the transitions a little slower: time to read them.
    if ( m_stage == StageE::RACE && m_heat )
    {
        const SkimoModeE mode = m_heat->racers()[m_me].m_mode;
        if ( mode == SkimoModeE::KICK || mode == SkimoModeE::TRANS ) return 0.7f;
    }
    return 1.0f;
}

namespace
{

/** @return how many places ski mountaineering has */
int skimoInfoPlaces()
{
    return static_cast<int>( skimoVenues().size() );
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string skimoInfoPlaceName( int place )
{
    return skimoVenues()[std::clamp( place, 0, static_cast<int>( skimoVenues().size() ) - 1 )].m_name;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> skimoInfoMake( SportContextS &c, int place )
{
    const double t0 = GetTime();
    std::unique_ptr<Sport> s = std::make_unique<Skimo>( c, place );
    TraceLog( LOG_INFO, "SKIMO: make %.2f s in all (course, scene, body, event)", GetTime() - t0 );
    return s;
}

/**
 * @param[in] s      the settings (the best time)
 * @param[in] place  the venue
 * @return the menu's line on it
 */
std::string skimoInfoLine( const SettingsS &s, int place )
{
    // The courses' heights and kick turns, laid out once (the menu asks every frame).
    // (Each course's facts are worked out when its line is first asked for, not all twelve at once.)
    static std::vector<std::pair<float, int>> facts;
    const int          k = std::clamp( place, 0, skimoInfoPlaces() - 1 );
    if ( facts.empty() ) facts.assign( skimoInfoPlaces(), { -1.0f, 0 } );
    if ( facts[k].first < 0.0f )
    {
        const SkimoCourse c( k );
        facts[k] = { c.vertical(), static_cast<int>( c.corners().size() ) };
    }
    const SkimoVenueS &venue = skimoVenues()[k];
    std::string        info = std::string( venue.note() ) + " \xC2\xB7 " + number( facts[k].first, 0 ) + L( " Hm \xC2\xB7 ", " m up \xC2\xB7 " ) +
                       std::to_string( facts[k].second ) + L( " Spitzkehren", " kick turns" );
    const float best = s.best( "skimo", venue.m_name ).m_time;
    if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    return info;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string skimoInfoResort( int place )
{
    const ResortS *r = alpineResort( skimoVenues()[std::clamp( place, 0, skimoInfoPlaces() - 1 )].m_resort );
    return r ? resortColumn( *r ) : std::string();
}

/**
 * @param[in] place  a venue
 * @return its own light (WeatherE)
 */
int skimoInfoLight( int place )
{
    return skimoVenues()[std::clamp( place, 0, skimoInfoPlaces() - 1 )].m_light;
}

std::string skimoInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return std::string( gamepad ? L( "LT/RT im Wechsel: Schritte im Takt", "LT/RT in turn: strides on the beat" ) : L( "Pfeile links/rechts im Wechsel: Schritte", "Arrows left/right in turn: strides" ) ) +
           L( "   \xC2\xB7   Spitzkehren und Wechsel: ", "   \xC2\xB7   kick turns and transitions: " ) + act +
           L( " im Ring   \xC2\xB7   Abfahrt: l\xC3\xA4uft von selbst, Stick lenkt", "  in the ring   \xC2\xB7   descent: runs by itself, the stick steers" );
}

/**
 * @brief The checks: the courses' height and length, the best's time on every venue and difficulty, a whole event's
 *        rounds ranking everybody, the computer finishing, the transitions not to be skipped.
 * @param[in,out] v  the verdict
 */
void skimoCheck( VerdictS &v )
{
    for ( int venue = 0; venue < static_cast<int>( skimoVenues().size() ); ++venue )
    {
        const SkimoCourse c( venue );
        float             maxSkin = 0.0f, maxDown = 0.0f, maxBoot = 0.0f;
        for ( const SkimoPointS &p : c.points() )
        {
            if ( p.m_part == SkimoPartE::START || p.m_part == SkimoPartE::SKIN1 || p.m_part == SkimoPartE::SKIN2 ) maxSkin = std::max( maxSkin, p.m_grade );
            if ( p.m_part == SkimoPartE::BOOT ) maxBoot = std::max( maxBoot, p.m_grade );
            if ( p.m_part == SkimoPartE::DESCENT ) maxDown = std::max( maxDown, -p.m_grade );
        }
        std::printf( "skimo %s: %.0f m to the finish, %.1f m up (%.1f m on foot, %d steps), %d kick turns, %d gates; steepest skin %.2f, boot %.2f, down %.2f\n",
                     c.spec().m_name, c.finish(), c.vertical(), c.bootHeight(), c.steps(), static_cast<int>( c.corners().size() ),
                     static_cast<int>( c.gates().size() ), maxSkin, maxBoot, maxDown );
        const std::string at = std::string( " (" ) + c.spec().m_name + ")";
        v.fail( c.vertical() < 58.0f || c.vertical() > 80.0f, "skimo: the course climbs not 58 to 80 m" + at, c.vertical() );
        v.fail( c.bootHeight() < 10.0f, "skimo: the bootpack is too low" + at, c.bootHeight() );
        v.fail( c.corners().size() < 2, "skimo: fewer than two kick turns" + at, static_cast<float>( c.corners().size() ) );
        v.fail( maxSkin > 0.40f, "skimo: the skin track is too steep" + at, maxSkin );
        v.fail( maxDown > 0.62f, "skimo: the descent is too steep" + at, maxDown );
        v.fail( c.gates().size() < 4, "skimo: too few gates" + at, static_cast<float>( c.gates().size() ) );
        {
            // The reference racer's descent: its time and its top speed (a sprint's descent is quick but not a downhill).
            SkimoHeat   h( c, skimoRules( 1 ) );
            SkimoRacerS r;
            r.m_pace = 0.88f;
            r.m_ease = 184.0f;
            r.m_fumble = 0.0f;
            r.m_lineErr = 0.0f;
            r.m_slot = 2;
            h.add( r );
            h.go();
            float top = 0.0f, from = 0.0f;
            for ( int k = 0; k < 120 * 900 && !h.over(); ++k )
            {
                h.update( 1.0f / 120.0f, nullptr );
                const SkimoRacerS &q = h.racers()[0];
                if ( q.m_mode == SkimoModeE::DOWN )
                {
                    if ( from <= 0.0f ) from = q.m_time;
                    top = std::max( top, q.m_v );
                }
            }
            const SkimoRacerS &q = h.racers()[0];
            std::printf( "  reference %s: T1 %s, T2 %s, T3 %s; descent %.1f s, top %.0f km/h, %d gates missed\n", raceClock( q.m_finish ).c_str(),
                         raceClock( q.m_splits[0] ).c_str(), raceClock( q.m_splits[1] ).c_str(), raceClock( q.m_splits[2] ).c_str(), q.m_finish - from,
                         top * 3.6f, q.m_missed );
            v.fail( top * 3.6f > 75.0f, "skimo: the descent is too fast (km/h)" + at, top * 3.6f );
            v.fail( q.m_missed > 0, "skimo: the computer misses gates" + at, static_cast<float>( q.m_missed ) );
        }
        for ( int d = 0; d < 3; ++d )
        {
            // A whole event: the qualification, the rounds; the winner's time, everybody ranked once.
            SkimoEvent ev;
            ev.start( c, skimoRules( d ), d, 1, d == 1, 100u + static_cast<unsigned>( venue * 7 + d ) );
            // The player's qualification run by the computer (a good one).
            {
                std::vector<SkimoRacerS> rs = ev.racersOf( 0 );
                SkimoHeat                h( c, skimoRules( d ) );
                for ( SkimoRacerS r : rs )
                {
                    r.m_human = -1;
                    r.m_pace = 0.885f;
                    r.m_fumble = 0.03f;
                    r.m_lineErr = 0.3f;
                    h.add( r );
                }
                h.go();
                for ( int k = 0; k < 120 * 900 && !h.over(); ++k ) h.update( 1.0f / 120.0f, nullptr );
                ev.result( 0, { h.racers()[0].m_finish } );
            }
            int heats[4] = {}, through[4] = {};
            for ( int guard = 0; guard < 8 && ev.round() < SR_OVER; ++guard )
            {
                ev.raceOthers();
                // A heat with the player raced by the computer too.
                for ( int hk : ev.humanHeats() )
                {
                    std::vector<float> t = ev.simulate( ev.heats()[hk].m_who );
                    ev.result( hk, t );
                }
                const int round = ev.round();
                v.fail( !ev.roundDone(), "skimo: a round has heats not raced", static_cast<float>( round ) );
                for ( const SkimoHeatS &hh : ev.heats() )
                {
                    ++heats[round];
                    for ( size_t k = 0; k < hh.m_who.size(); ++k )
                    {
                        v.fail( hh.m_time[k] <= 0.0f || hh.m_time[k] > 400.0f, "skimo: the computer did not finish a heat" + at, hh.m_time[k] );
                        through[round] += hh.m_through[k] != ' ';
                    }
                    // Places 1 .. n, each once.
                    std::vector<int> seen( hh.m_who.size() + 1, 0 );
                    for ( int rk : hh.m_rank )
                        if ( rk >= 1 && rk <= static_cast<int>( hh.m_who.size() ) ) ++seen[rk];
                    for ( size_t rk = 1; rk < seen.size() && round > SR_QUALI; ++rk )
                        v.fail( seen[rk] != 1, "skimo: a heat does not rank everybody once" + at, static_cast<float>( rk ) );
                }
                ev.advance();
            }
            v.fail( heats[SR_QUARTER] != 5 || heats[SR_SEMI] != 2 || heats[SR_FINAL] != 1, "skimo: not 5 quarter-finals, 2 semi-finals, a final" + at,
                    static_cast<float>( heats[SR_QUARTER] * 100 + heats[SR_SEMI] * 10 + heats[SR_FINAL] ) );
            v.fail( through[SR_QUARTER] != 12 || through[SR_SEMI] != 6, "skimo: not 12 and 6 through (two per heat and the lucky losers)" + at,
                    static_cast<float>( through[SR_QUARTER] * 100 + through[SR_SEMI] ) );
            const std::vector<int> rank = ev.ranking();
            std::vector<int>       places( rank.size() + 1, 0 );
            for ( const SkimoAthleteS &a : ev.field() )
                if ( a.m_place >= 1 && a.m_place <= static_cast<int>( rank.size() ) ) ++places[a.m_place];
            int wrong = 0;
            for ( size_t k = 1; k < places.size(); ++k ) wrong += places[k] != 1;
            v.fail( wrong > 0 || static_cast<int>( rank.size() ) != SkimoEvent::Field, "skimo: the final ranking does not place all 36 once" + at, static_cast<float>( wrong ) );
            // The winner's time in the final, and the best of the qualification.
            float best = 1e9f, winner = 0.0f;
            for ( const SkimoAthleteS &a : ev.field() )
            {
                best = std::min( best, a.m_quali );
                if ( a.m_place == 1 ) winner = a.m_racer.m_finish;
            }
            std::printf( "  difficulty %d: best qualification %s, the final won in %s by %s\n", d, raceClock( best ).c_str(), raceClock( winner ).c_str(),
                         ev.field()[rank[0]].m_racer.m_name.c_str() );
            v.fail( best < 150.0f || best > 225.0f, "skimo: the best qualification time is not 2:30 to 3:45" + at, best );
            v.fail( winner < 150.0f || winner > 225.0f, "skimo: the final's winner is not 2:30 to 3:45" + at, winner );
        }
    }

    // Two players are kept apart: ranked first and tenth in the qualification they would share a quarter-final in
    // the snake order; the seeding moves the second to the next heat.
    {
        const SkimoCourse c( 0 );
        SkimoEvent        ev;
        ev.start( c, skimoRules( 1 ), 1, 2, false, 77u );
        ev.result( 0, { 150.0f } );
        ev.result( 1, { 0.0f } );
        float tenth = 0.0f;
        {
            std::vector<float> q;
            for ( const SkimoAthleteS &a : ev.field() )
                if ( a.m_racer.m_human < 0 ) q.push_back( a.m_quali );
            std::sort( q.begin(), q.end() );
            tenth = 0.5f * ( q[7] + q[8] );   // between the computers' eighth and ninth: the tenth place overall
        }
        ev.field()[ev.athleteOf( 1 )].m_quali = tenth;
        ev.advance();
        const int h0 = ev.heatOf( 0 ), h1 = ev.heatOf( 1 );
        std::printf( "skimo: two players, first and tenth in the qualification: quarter-finals %d and %d\n", h0 + 1, h1 + 1 );
        v.fail( h0 < 0 || h1 < 0 || h0 == h1, "skimo: the two players share a quarter-final", static_cast<float>( h0 * 10 + h1 ) );
    }

    // The transitions cannot be skipped: nothing pressed, the wrong inputs, everything at once, hammering: the racer
    // stays in the transition; the right inputs, each on its ring, get it through in the recipe's time.
    {
        const SkimoCourse c( 0 );
        const SkimoRulesS rules = skimoRules( 1 );
        auto              trial = [&]( int how, float &took )
        {
            SkimoHeat   h( c, rules );
            SkimoRacerS r;
            r.m_human = 0;
            r.m_slot = 2;
            h.add( r );
            h.go();
            SkimoRacerS &me = h.racers()[0];
            // Straight to the first transition's place.
            me.m_s = me.m_foot[0] = me.m_foot[1] = c.stop( 0 ) - 0.05f;
            me.m_corner = static_cast<int>( c.corners().size() );
            SkimoControlS none;
            h.update( 1.0f / 60.0f, &none );
            if ( me.m_mode != SkimoModeE::TRANS ) return false;
            const SkimoRecipeS &rec = skimoRecipe( SQ_T1 );
            Rng                 rng( 5 );
            for ( int f = 0; f < 60 * 60 && me.m_mode == SkimoModeE::TRANS; ++f )
            {
                SkimoControlS ctl;
                const SkimoSeqS &q = me.m_seq;
                switch ( how )
                {
                case 0: break;   // nothing
                case 1: ctl.m_press[( rec.m_in[std::min( q.m_step, rec.m_count - 1 )] + 1 ) % SI_COUNT] = true; break;   // the wrong one
                case 2:
                    for ( bool &p : ctl.m_press ) p = true;   // everything at once
                    break;
                case 3: ctl.m_press[rng.below( SI_COUNT )] = f % 2 == 0; break;   // hammering
                default:
                    // Right, each on its ring.
                    if ( q.m_state == 0 && !( ( rec.m_autoMask >> q.m_step ) & 1 ) && q.m_clock + 1.0f / 60.0f >= rec.m_ring ) ctl.m_press[rec.m_in[q.m_step]] = true;
                    break;
                }
                h.update( 1.0f / 60.0f, &ctl );
            }
            took = me.m_seq.m_total;
            return me.m_mode != SkimoModeE::TRANS;
        };
        float       took = 0.0f, perfect = 0.0f;
        const char *names[4] = { "nothing pressed", "the wrong input", "everything at once", "hammering" };
        for ( int how = 0; how < 4; ++how )
        {
            const bool through = trial( how, took );
            v.fail( through && how < 3, std::string( "skimo: a transition was skipped with " ) + names[how], took );
            // Hammering may hit a ring now and then by chance: never sooner than the recipe allows.
            if ( how == 3 && through ) v.fail( took < 2.8f, "skimo: hammering got through a transition too fast", took );
        }
        const bool ok = trial( 4, perfect );
        const SkimoRecipeS &rec = skimoRecipe( SQ_T1 );
        float               want = 0.0f;
        for ( int k = 0; k < rec.m_count; ++k ) want += ( ( rec.m_autoMask >> k ) & 1 ? 0.0f : rec.m_ring ) + rec.m_act[k];
        std::printf( "skimo: transition 1 done right in %.2f s (recipe %.2f s); not with nothing, wrong inputs, everything at once\n", perfect, want );
        v.fail( !ok || std::fabs( perfect - want ) > 0.25f, "skimo: the right inputs do not get through a transition in its time", perfect );
    }

    // A coarse human on every course: strides, kick turns and transitions pressed on their rings (up to 0.13 s early or
    // late), the stick never touched (the autopilot keeps the line down the descent). On the beginner's difficulty the
    // game taps the turns and transitions itself. He must get round every course, land in the middle of the field on
    // normal, and doing nothing must get nowhere.
    for ( size_t venue = 0; venue < skimoVenues().size(); ++venue )
    {
        const SkimoCourse course( static_cast<int>( venue ) );
        for ( int d = 0; d < 2; ++d )
        {
            const SkimoRulesS rules = skimoRules( d );
            float             rankSum = 0.0f, ratioSum = 0.0f;
            int               finished = 0, runs = 0, lazyFinished = 0;
            for ( unsigned seed = 1; seed <= 4; ++seed )
            {
                SkimoEvent ev;
                ev.start( course, rules, d, 1, false, 300u + seed );
                std::vector<float> others;
                for ( const SkimoAthleteS &a : ev.field() )
                    if ( a.m_racer.m_human < 0 ) others.push_back( a.m_quali );
                for ( int lazy = 0; lazy < 2; ++lazy )
                {
                    SkimoHeat   h( course, rules );
                    SkimoRacerS r;
                    r.m_human = 0;
                    r.m_slot = 2;
                    r.m_helpSeq = d == 0;
                    h.add( r );
                    h.go();
                    Rng   rng( seed * 77u + 3u );
                    float err = 0.0f;
                    int   lastKey = -1;
                    SkimoRacerS &me = h.racers()[0];
                    for ( int f = 0; f < 60 * 420 && me.m_finish <= 0.0f; ++f )
                    {
                        SkimoControlS ctl;
                        if ( !lazy )
                        {
                            if ( me.m_mode == SkimoModeE::SKIN || me.m_mode == SkimoModeE::BOOT )
                            {
                                const float T = h.slideTime( 0 );
                                const int   key = static_cast<int>( me.m_foot[0] * 7.0f + me.m_foot[1] * 13.0f ) ;
                                if ( key != lastKey )
                                {
                                    lastKey = key;
                                    err = rng.range( -0.13f, 0.13f );
                                }
                                if ( me.m_since >= std::max( T * rules.m_early + 0.02f, T / 0.9f + err ) ) ctl.m_press[me.m_stance == 0 ? SI_LEFT : SI_RIGHT] = true;
                            }
                            else if ( ( me.m_mode == SkimoModeE::KICK || me.m_mode == SkimoModeE::TRANS ) && me.m_seq.m_state == 0 )
                            {
                                const SkimoRecipeS &rec = skimoRecipe( me.m_seq.m_kind );
                                if ( ( rec.m_autoMask >> me.m_seq.m_step ) % 2 == 0 && me.m_seq.m_clock == 0.0f ) err = rng.range( -0.13f, 0.13f );
                                if ( me.m_seq.m_clock >= rec.m_ring + err ) ctl.m_press[SI_ACTION] = true;
                            }
                        }
                        h.update( 1.0f / 60.0f, &ctl );
                    }
                    if ( lazy )
                        lazyFinished += me.m_finish > 0.0f;
                    else if ( me.m_finish > 0.0f )
                    {
                        int rank = 1;
                        for ( float t : others ) rank += t < me.m_finish;
                        rankSum += static_cast<float>( rank );
                        ratioSum += me.m_finish / std::max( 1.0f, *std::min_element( others.begin(), others.end() ) );
                        ++finished;
                    }
                }
                ++runs;
            }
            std::printf( "skimo %-18s coarse human, %-8s: %d of %d over the line, mean rank %.1f of 36, %.2f x the best qualifier; doing nothing: %d finished\n",
                         skimoVenues()[venue].m_name, d == 0 ? "beginner" : "normal", finished, runs, finished ? rankSum / finished : 0.0f,
                         finished ? ratioSum / finished : 0.0f, lazyFinished );
            const std::string tag = std::string( "skimo: a coarse human on " ) + ( d == 0 ? "beginner" : "normal" ) + " (" + skimoVenues()[venue].m_name + ") ";
            v.fail( finished != runs, tag + "does not get round", static_cast<float>( finished ) );
            if ( d == 1 && finished )
                v.fail( rankSum / finished < 8.0f || rankSum / finished > 32.0f, tag + "is not in the middle of the field", rankSum / finished );
            v.fail( lazyFinished > 0, tag + "gets round doing nothing", static_cast<float>( lazyFinished ) );
        }
    }
}

/** @return ski mountaineering's "Erste Schritte": the strides, a kick turn, a transition, the bootpack, the descent */
const TutorialS *skimoTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Skibergsteigen";
        tut.m_nameEn = "First steps: ski mountaineering";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Willkommen am Berg! {action}: weiter zum Start.", "Welcome to the mountain! {action}: on to the start.", "", "", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Aufstieg: {left} und {right} im Wechsel, wenn der Balken gr\xC3\xBCn wird. Im Takt, nicht h\xC3\xA4mmern.",
              "Climb: {left} and {right} in turn as the bar turns green. In rhythm, no hammering.",
              "climb", "stride", TutInputE::NONE, 1.0f, 0.0f );
        step( "Weiter bis zur ersten Spitzkehre. Der Puls zeigt deine Luft.", "On to the first kick turn. The pulse shows your breath.", "", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Spitzkehre: ein Ring, ein Tipp mit {action} \xE2\x80\x93 den Rest macht der Fahrer von selbst.", "Kick turn: one ring, one tap of {action} \xE2\x80\x93 the skier does the rest.",
              "kick_cue", "seq_step", TutInputE::NONE, 0.4f, 0.0f );
        step( "Wechsel: zwei Ringe, beide {action}. Erst die Ski runter, dann auf den Rucksack \xE2\x80\x93 und umgekehrt.",
              "Transition: two rings, both {action}. First the skis off, then onto the pack \xE2\x80\x93 and back again.", "trans_cue", "seq_step", TutInputE::NONE, 0.4f, 0.0f );
        step( "Bootpack: zu Fu\xC3\x9F die Stufen hinauf, wieder {left} und {right} im Takt.", "Bootpack: on foot up the steps, {left} and {right} in rhythm again.", "boot", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Abfahrt: mit {stick} durch die Tore, Hocke und Linie macht der Fahrer. Tor verpasst: 5 Sekunden.",
              "Descent: steer through the gates with {stick}, the skier tucks and holds the line. Missed gate: 5 seconds.", "down", "", TutInputE::NONE, 1.0f, 7.0f );
        step( "Ziel! Die besten Zwei jedes Laufs kommen weiter. Viel Erfolg!", "Finish! The best two of every heat go through. Good luck!", "finish", "", TutInputE::NONE, 1.0f, 5.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

const SportInfoS &skimoInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SKIMO;
        i.m_nameDe = "Skibergsteigen";
        i.m_nameEn = "Ski mountaineering";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = skimoInfoPlaces;
        i.m_placeName = skimoInfoPlaceName;
        i.m_placeResort = skimoInfoResort;
        i.m_make = skimoInfoMake;
        i.m_info = skimoInfoLine;
        i.m_help = skimoInfoHelp;
        i.m_suite = "skimo";
        i.m_check = skimoCheck;
        i.m_tutorial = skimoTutorial;
        i.m_placeLight = skimoInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
