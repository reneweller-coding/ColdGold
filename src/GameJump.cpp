/**
 * @file GameJump.cpp
 * @brief The ski jump's run: gate, jump, replay and result.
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

void Game::tutorJumpEvents()
{
    // What holds now, every frame: a step that is not up yet waits for its event, and a frame carries it only once.
    if ( !m_tutor.active() ) return;
    switch ( m_state )
    {
    case StateE::GATE:
        m_tutor.report( "gate" );
        if ( m_green ) m_tutor.report( "green" );
        break;
    case StateE::JUMP:
    {
        const PhaseE phase = m_jumper.phase();
        if ( phase == PhaseE::INRUN )
        {
            m_tutor.report( "inrun" );
            if ( m_jumper.timeToEdge() < 1.4f && !m_jumper.takeoffPressed() ) m_tutor.report( "takeoff_near" );
        }
        else if ( phase == PhaseE::FLIGHT && !m_jumper.tookOff() )
            m_tutor.report( "takeoff_near" );
        if ( phase == PhaseE::FLIGHT && m_jumper.tookOff() )
        {
            m_tutor.report( "air" );
            if ( m_jumper.vOpen() >= 1.0f ) m_tutor.report( "v_open" );
            if ( m_jumper.airTime() > 0.6f && m_jumper.timeToImpact() < 1.2f ) m_tutor.report( "landing_near" );
            if ( m_jumper.landingPressed() ) m_tutor.report( "telemark_set" );
        }
        if ( phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN || phase == PhaseE::STOPPED )
        {
            // A jump that is over before its in-air steps came up (no take-off, a fall) goes on with the landing's.
            m_tutor.skipTo( "landed" );
            m_tutor.report( "landed" );
        }
        break;
    }
    case StateE::RESULT:
        m_tutor.report( "landed" );
        break;
    default: break;
    }
}

void Game::updateGate( const InputS &in, float dt )
{
    if ( in.m_camera ) m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT );
    // With the option the player picks the gate: back goes down (less speed, compensation points), forward up again.
    if ( playerJumps() && m_settings.m_gateChoice && !m_daily && ( in.m_up || in.m_down ) )
    {
        m_gate = std::clamp( m_gate + ( in.m_down ? 1 : -1 ), 0, MaxGates );
        m_jumper.setGate( static_cast<float>( m_gate ) * GateStep );
    }
    if ( !m_green && m_stateTime >= GateWait )
    {
        m_green = true;
        m_audio.beep( true );
        commentary().go( m_inCompetition || m_launch.m_demo ? GoE::LIGHT : GoE::QUIET );
    }
    if ( m_green )
    {
        const float left = GateTime - ( m_stateTime - GateWait );
        const int   shown = std::max( 0, static_cast<int>( std::ceil( left ) ) );
        if ( shown != m_countdown && shown <= 5 && shown > 0 ) m_audio.beep( false );
        m_countdown = shown;
        bool go = left <= 0.0f;
        if ( playerJumps() )
            go = go || in.m_jump.m_action;
        else
            go = go || m_stateTime > GateWait + 1.5f;
        if ( go )
        {
            m_jumper.start();
            m_state = StateE::JUMP;
            m_stateTime = 0.0f;
        }
    }
    // The jumper sits; the look settles.
    JumpInputS none;
    m_accum += dt;
    while ( m_accum >= PhysicsStep )
    {
        m_jumper.step( none, m_wind );
        m_accum -= PhysicsStep;
    }
}

void Game::updateJump( const InputS &in, float dt )
{
    if ( in.m_camera ) m_settings.m_view = ( m_settings.m_view + 1 ) % static_cast<int>( ViewE::COUNT );
    // The clock slows gently once he is off the table and picks up again after the landing.
    const bool  air = m_jumper.phase() == PhaseE::FLIGHT && m_jumper.tookOff();
    const float flightScale = FlightTimeScale[std::clamp( m_settings.m_flightSlow, 0, 2 )];
    float       slow = air ? lerpf( 1.0f, flightScale, smooth01( m_jumper.airTime() / 0.4f ) ) : 1.0f;
    slow = std::min( slow, guideSlow() );
    // A player's touch-down comes in a short slow motion while the rail camera beside the landing hill shows the
    // telemark: about 0.6 s, then the clock picks up again. Judged it was already (the telemark is set before the snow);
    // never for the computer's jumps and the demo, not with the slow motion switched off.
    if ( playerJumps() && m_settings.m_flightSlow > 0 && m_landAt >= 0.0f && m_jumpClock - m_landAt < 0.6f )
        slow = std::min( slow, 0.35f );
    // For beginners the last moments before the edge come a little slower, so the take-off can be timed by eye.
    if ( playerJumps() && m_settings.m_difficulty == 0 && m_jumper.phase() == PhaseE::INRUN && !m_jumper.takeoffPressed() &&
         m_jumper.timeToEdge() < 0.5f )
        slow = std::min( slow, 0.55f );
    m_timeScale = approach( m_timeScale, slow, slow < m_timeScale ? 10.0f : air ? 12.0f : 4.0f, dt );
    const float sim = dt * m_timeScale;
    JumpInputS  ctrl = playerJumps() ? in.m_jump : m_pilot->input( m_jumper, sim );
    if ( playerJumps() )
    {
        ctrl.m_hold = in.m_hold;   // the take-off by releasing follows the button held
        ctrl = assistedInput( ctrl, m_jumper, m_assist );   // the V, the level body and the telemark, where the option does them
    }
    m_cueTakeoffAge += dt;
    m_cueLandAge += dt;
    m_pendingAction = m_pendingAction || ctrl.m_action;
    m_accum += sim;
    while ( m_accum >= PhysicsStep )
    {
        JumpInputS step = ctrl;
        step.m_action = m_pendingAction;
        m_pendingAction = false;
        m_wind.update( PhysicsStep );
        m_jumper.step( step, m_wind );
        m_accum -= PhysicsStep;
    }

    const PhaseE  phase = m_jumper.phase();
    const Vector3 feet = { m_jumper.position().x, m_jumper.position().y, m_jumper.lateral() };
    const Vector3 along =
        Vector3Normalize( Vector3{ m_jumper.velocity().x, m_jumper.velocity().y, 0.0f } + Vector3{ 1e-3f, 0, 0 } );
    if ( m_lastPhase == PhaseE::INRUN && phase == PhaseE::FLIGHT )
    {
        m_takeoffAt = m_jumpClock;
        if ( m_jumper.report().m_takeoff == TakeoffE::PERFECT ) commentary().react( ReactE::TAKEOFF, 0.8f );
    }
    // The take-off made (at the edge or a moment after it): its word, its knock in the hands - crisp when it was timed
    // well, dull when it was not.
    if ( m_jumper.tookOff() && !m_tookOffSeen )
    {
        m_tookOffSeen = true;
        m_cueTakeoff = takeoffVerdict( m_jumper.report().m_takeoff );
        m_cueTakeoffAge = 0.0f;
        m_tutor.report( "takeoff" );
        if ( playerJumps() )
        {
            const float q = m_jumper.report().m_takeoffQuality;
            rumble( 0.12f + 0.25f * q, 0.25f + 0.55f * q, 0.10f + 0.12f * q );
        }
    }
    if ( m_lastPhase == PhaseE::FLIGHT && phase != PhaseE::FLIGHT ) m_landAt = m_jumpClock;
    recordJump( dt );
    // Two seconds into a long flight the commentator cannot hold back.
    if ( phase == PhaseE::FLIGHT && m_takeoffAt >= 0.0f && m_jumpClock - m_takeoffAt >= 2.0f && m_jumpClock - dt - m_takeoffAt < 2.0f &&
         m_jumper.distanceNow() >= 0.62f * m_hill.spec().m_k )
        commentary().react( ReactE::AIR, 0.7f );
    // The run down the track hums finer the faster it goes (a human's pad only; the demo's is never asked).
    if ( phase == PhaseE::INRUN && playerJumps() ) rumbleHold( 0.0f, smooth01( m_jumper.speed() / 28.0f ) * 0.13f );
    // In the air the pad hums as the body tips over: a warning in the hands.
    if ( phase == PhaseE::FLIGHT && m_jumper.tookOff() && playerJumps() )
        rumbleHold( 0.0f, 0.35f * smooth01( ( std::fabs( m_jumper.tilt() ) - 0.25f ) / 0.8f ) );
    // The telemark set: a soft double knock as the legs take the position.
    if ( phase == PhaseE::FLIGHT && m_jumper.landingPressed() && !m_landSet )
    {
        m_landSet = true;
        if ( playerJumps() ) rumble( 0.0f, 0.3f, 0.12f );
    }
    if ( m_lastPhase == PhaseE::FLIGHT && ( phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN ) )
    {
        // Touch-down: a thud, snow, the crowd's verdict.
        const JumpReportS &r = m_jumper.report();
        m_audio.thump( clampf( r.m_impact / 5.0f, 0.2f, 1.0f ) );
        m_cueLand = landingVerdict( r );
        m_cueLandAge = 0.0f;
        // The landing's strength in the hands: a clean telemark is a firm, short knock, a hard or stiff landing a long
        // heavy one, a fall the heaviest.
        if ( playerJumps() )
        {
            if ( phase == PhaseE::FALLEN )
                rumble( 1.0f, 0.9f, 1.1f );
            else if ( cleanTelemark( r ) )
                rumble( clampf( 0.25f + r.m_impact / 9.0f, 0.3f, 0.6f ), 0.3f, 0.25f );
            else
                rumble( clampf( 0.4f + r.m_impact / 6.0f, 0.5f, 0.95f ), 0.5f, 0.55f );
        }
        spray( feet, phase == PhaseE::FALLEN ? 160 : 90, phase == PhaseE::FALLEN ? 7.0f : 5.0f, along );
        if ( phase == PhaseE::FALLEN )
        {
            // The real fall (Tumble.h): thrown at the touch-down with the flight's speed, onto the back or forward
            // over the tips, sliding down the landing hill; a ski may come off.
            const Vector2 v = m_jumper.velocity();
            TumbleStartS  ts;
            ts.m_frame = jumperMatrix();
            ts.m_vel = { v.x, v.y, 0.0f };
            ts.m_side = m_jumper.pose().m_tilt > 0.0f ? -1.0f : 1.0f;
            ts.m_cause = m_jumper.pose().m_skiPitch > 0.15f ? TumbleCauseE::BACK : TumbleCauseE::FORWARD;
            ts.m_seed = static_cast<unsigned>( r.m_distance * 10.0f ) + static_cast<unsigned>( m_round ) * 31u + 3u;
            ts.m_spin = clampf( r.m_impact / 4.0f, 0.6f, 1.4f );
            m_figure.tumble().start(
                ts, []( const void *h, float x, float ) { return static_cast<const Hill *>( h )->groundY( x ); },
                &m_hill );
        }
        m_breathEffort = phase == PhaseE::FALLEN ? 0.9f : 1.0f;   // out of breath after the flight
        const float k = m_hill.spec().m_k;
        if ( phase != PhaseE::FALLEN && r.m_distance >= k - 5.0f )
            m_audio.cowbells( 2.0f + ( r.m_distance - k ) * 0.15f );
        if ( phase == PhaseE::FALLEN )
            commentary().react( ReactE::FALL );
        else if ( r.m_landing == LandingE::TELEMARK )
            commentary().react( ReactE::TELEMARK, 0.8f );
        // A competition's recap: the landing of its longest jump (the announcer's distance a moment later finds it kept; a
        // longer one takes its place, its telemark stays one), or a clean telemark.
        const std::string telemark = L( "Telemark-Landung", "Telemark landing" );
        const bool        clean = cleanTelemark( r );
        if ( phase != PhaseE::FALLEN && highlights().beats( r.m_distance ) )
            highlights().noteEvent( HighlightE::BEST,
                                    clean ? L( "Weitester Sprung \xC2\xB7 Telemark", "Longest jump \xC2\xB7 telemark" ) : L( "Weitester Sprung", "Longest jump" ),
                                    number( r.m_distance, 1 ) + " m", r.m_distance, std::string(), clean ? telemark : std::string() );
        else if ( phase != PhaseE::FALLEN && clean )
            highlights().noteEvent( HighlightE::SCENE, telemark, number( r.m_distance, 1 ) + " m", r.m_distance );
    }
    if ( phase == PhaseE::OUTRUN && m_jumper.distanceNow() > m_hill.transitionEnd() + 10.0f && m_jumper.speed() > 3.0f )
        if ( m_rng.uniform() < 0.6f ) spray( feet, 2, 2.5f, along );
    if ( phase == PhaseE::FALLEN && m_jumper.speed() > 2.0f && m_rng.uniform() < 0.5f ) spray( feet, 3, 3.0f, along );
    m_lastPhase = phase;
    // Tracks in the snow from the landing on: two grooves, or the smear of a fall; they stay for the session.
    if ( ( phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN ) && m_jumper.speed() > 0.3f && m_marks.size() < 12000 )
    {
        const Vector3 p = { m_jumper.position().x, m_jumper.position().y + 0.025f, m_jumper.lateral() };
        if ( m_marks.empty() || m_marks.back().m_run != m_round || Vector3Distance( m_marks.back().m_pos, p ) > 0.35f )
            m_marks.push_back( { p, phase == PhaseE::FALLEN ? 0.55f : 0.11f, m_round } );
    }
    // A drill judges its try and goes on by itself; nothing of it is scored, counted or kept.
    if ( m_drill != DrillE::NONE )
    {
        updateDrill( dt );
        return;
    }
    // The player's jump, kept for the ghost should it become the hill record.
    if ( playerJumps() )
        m_jumpTake.record( { m_jumper.time(), m_jumper.position().x, jumperMatrix(), poseStage( m_jumper.pose() ),
                             m_jumper.pose().m_vSpread } );

    const bool done = phase == PhaseE::STOPPED || ( phase == PhaseE::OUTRUN && m_jumper.phaseTime() > 4.0f );
    if ( done )
    {
        m_score = scoreJump( m_jumper.report(), m_hill.spec(), m_judges );
        const float dist = m_jumper.report().m_distance;
        const bool  stood = m_jumper.report().m_landing != LandingE::FALL;
        m_newRecord = false;
        // A gate gone down by choice is compensated once the jump reaches 95 % of the hill size.
        if ( playerJumps() && m_settings.m_gateChoice && m_gate > 0 && !m_daily )
        {
            const HillSpecS &spec = m_hill.spec();
            m_score.m_gates = m_gate;
            if ( stood && dist >= 0.95f * spec.m_hs )
                m_score.m_gatePoints = std::round( static_cast<float>( m_gate ) * m_metresPerGate * spec.m_meterValue * GateBonus * 10.0f ) / 10.0f;
            m_score.m_total += m_score.m_gatePoints;
        }
        // The day's challenge: three jumps count, the best of them stays.
        m_dailyCounted = false;
        if ( m_daily && playerJumps() )
        {
            const float tries = m_settings.stat( dailyKey( m_dailyDate, "tries" ) );
            m_dailyCounted = tries < static_cast<float>( DailyTries );
            if ( m_dailyCounted )
            {
                m_settings.count( dailyKey( m_dailyDate, "tries" ) );
                m_settings.m_stats[dailyKey( m_dailyDate, "hill" )] = static_cast<float>( m_dailyHill );
                if ( m_score.m_total > m_settings.stat( dailyKey( m_dailyDate, "points" ) ) )
                {
                    m_settings.m_stats[dailyKey( m_dailyDate, "points" )] = m_score.m_total;
                    m_settings.m_stats[dailyKey( m_dailyDate, "distance" )] = stood ? dist : -dist;
                    m_settings.m_stats[dailyKey( m_dailyDate, "place" )] = static_cast<float>( dailyPlace( m_score.m_total ) );
                }
            }
        }
        const JumpReportS &jumped = m_jumper.report();
        if ( guiding() && stood && jumped.m_takeoff != TakeoffE::MISSED && jumped.m_vOpenTime >= 0.0f )
        {
            // The guided jump has done its work: from now on the player jumps alone (the options bring it back).
            m_settings.m_stats["guide_done:0"] = 1.0f;
            m_guideEnded = true;
        }
        if ( playerJumps() )
        {
            // The statistics.
            const JumpReportS &st = m_jumper.report();
            m_settings.count( "jumps" );
            m_settings.count( stood ? "jumps_stood" : "jump_falls" );
            if ( stood ) m_settings.count( "jump_metres", dist );
            if ( st.m_landing == LandingE::TELEMARK ) m_settings.count( "telemarks" );
            if ( st.m_takeoff == TakeoffE::PERFECT ) m_settings.count( "perfect_takeoffs" );
            RecordS &rec = m_settings.record( "hill", m_hill.spec().m_name );
            if ( stood && dist > rec.m_distance )
            {
                rec.m_distance = dist;
                m_newRecord = true;
                m_jumpTake.finish( m_jumper.time() );
                if ( m_launch.m_screenshot.empty() ) m_jumpTake.save( "jump", m_hill.spec().m_name );   // not from a test run
                m_jumpGhost = m_jumpTake;
                m_audio.fanfare( false );
                m_settings.logRecord( "hill:" + m_hill.spec().m_name, dist );
                steamScore( "hill:" + m_hill.spec().m_name, static_cast<int>( dist * 100.0f ), false );
            }
            rec.m_points = std::max( rec.m_points, m_score.m_total );
        }
        if ( m_inCompetition && playerJumps() ) m_competition.playerJumped( m_jumper.report(), m_score, m_jumpHuman );
        if ( m_career && m_inCompetition && playerJumps() )
        {
            // The career's sponsors count the perfect take-offs in a row.
            const bool perfect = m_jumper.report().m_takeoff == TakeoffE::PERFECT;
            ++m_careerJumps;
            m_careerPerfectEnd = perfect ? m_careerPerfectEnd + 1 : 0;
            m_careerPerfectAll = m_careerPerfectAll && perfect;
        }
        // The announcer: the distance, the place in a competition, a hill record; the commentator's verdict.
        commentary().finish( dist, UnitE::METRES, m_inCompetition && playerJumps() ? m_competition.playerPlace( m_jumpHuman ) : 0,
                             m_inCompetition ? static_cast<int>( m_competition.field().size() ) : 0, m_newRecord ? BestE::HILL : BestE::NONE );
        // The feelings after the jump (Cheer.h): a hill record, the lead, a medal's place, a jump past the K point, a
        // short one.
        if ( stood )
        {
            const int   place = m_inCompetition && playerJumps() ? m_competition.playerPlace( m_jumpHuman ) : 0;
            if ( m_newRecord || place == 1 ) m_fans.wave();   // the stands answer a hill record, a new leader
            const float k = m_hill.spec().m_k;
            m_figure.cheerUp().start( m_newRecord                         ? CheerResultE::RECORD
                                      : place == 1                        ? CheerResultE::WIN
                                      : ( place > 1 && place <= 3 )       ? CheerResultE::PODIUM
                                      : dist >= k + 4.0f                  ? CheerResultE::PODIUM
                                      : dist >= k - 12.0f                 ? CheerResultE::GOOD
                                                                          : CheerResultE::POOR,
                                      static_cast<unsigned>( dist * 10.0f ) + m_round * 17u, false );
        }
        else
            m_figure.cheerUp().stop();
        if ( playerJumps() && stood )
        {
            const JumpReportS &r = m_jumper.report();
            unlockAchievement( m_settings, "FIRST_JUMP" );
            if ( dist >= m_hill.spec().m_k ) unlockAchievement( m_settings, "K_POINT" );
            if ( dist >= m_hill.spec().m_hs ) unlockAchievement( m_settings, "HILL_SIZE" );
            if ( dist >= 200.0f ) unlockAchievement( m_settings, "FLYING_200" );
            if ( r.m_takeoff == TakeoffE::PERFECT && r.m_landing == LandingE::TELEMARK ) unlockAchievement( m_settings, "PERFECT_JUMP" );
        }
        m_history.push_back( stood ? dist : -dist );
        m_state = StateE::RESULT;
        m_stateTime = 0.0f;
    }
}

void Game::recordJump( float dt )
{
    m_jumpClock += dt;
    if ( m_jumpRec.size() > 60 * 90 ) return;
    JumpFrameS f;
    f.m_t = m_jumpClock;
    f.m_m = jumperMatrix();
    f.m_pose = m_jumper.pose();
    f.m_height = m_jumper.heightAboveGround();
    m_jumpRec.push_back( f );
}

void Game::updateReplay( const InputS &in, float dt )
{
    // The camera button changes the camera (ReplayCam.h); round the take-off and the landing the super slow motion.
    if ( in.m_camera ) m_director.next();
    m_replayT += dt * 0.35f * m_director.pace( m_replayT );
    if ( m_replayT >= m_replayEnd || in.m_accept || in.m_back || m_jumpRec.size() < 2 )
    {
        m_replay = false;
        m_stateTime = 0.6f;
        return;
    }
    // The moment, between two recorded frames.
    const auto it = std::lower_bound( m_jumpRec.begin(), m_jumpRec.end(), m_replayT,
                                      []( const JumpFrameS &f, float t ) { return f.m_t < t; } );
    const JumpFrameS &b = it == m_jumpRec.end() ? m_jumpRec.back() : *it;
    const JumpFrameS &a = it == m_jumpRec.begin() || it == m_jumpRec.end() ? b : *( it - 1 );
    const float       u = clampf( ( m_replayT - a.m_t ) / std::max( b.m_t - a.m_t, 1e-5f ), 0.0f, 1.0f );
    JumpFrameS        f = a;
    const float      *pa = &a.m_m.m0, *pb = &b.m_m.m0;
    float            *pf = &f.m_m.m0;
    for ( int i = 0; i < 16; ++i ) pf[i] = lerpf( pa[i], pb[i], u );
    const float *qa = reinterpret_cast<const float *>( &a.m_pose ), *qb = reinterpret_cast<const float *>( &b.m_pose );
    float       *qf = reinterpret_cast<float *>( &f.m_pose );
    for ( size_t i = 0; i < sizeof( PoseS ) / sizeof( float ); ++i ) qf[i] = lerpf( qa[i], qb[i], u );
    f.m_height = lerpf( a.m_height, b.m_height, u );
    m_replayFrame = f;

    // Three television cameras: beside the table for the take-off, the cable camera running along over the landing
    // hill with the jumper, then a long lens beside the K point for the landing.
    const Vector3 at = { f.m_m.m12, f.m_m.m13, f.m_m.m14 };
    Vector3       table = at;
    for ( const JumpFrameS &r : m_jumpRec )
        if ( r.m_t >= m_takeoffAt )
        {
            table = { r.m_m.m12, r.m_m.m13, r.m_m.m14 };
            break;
        }
    // Both in the cleared strip beside the boards (as the TV view in the air), always above the ground.
    const float   kd = m_hill.spec().m_k * 0.8f;
    const Vector2 k = m_hill.pointAtDistance( kd );
    const float   span = k.x - table.x;
    const int     shot = at.x < table.x + 0.22f * span ? 0 : at.x < table.x + 0.70f * span ? 1 : 2;
    Vector3       eye;
    Vector3       look = at + Vector3{ 1.5f, 0.6f, 0.0f };
    if ( shot == 0 )
    {
        eye.x = table.x - 14.0f;
        eye.z = m_hill.widthAt( 1.0f ) * 0.5f + 9.0f;
        eye.y = std::max( table.y + 3.0f, m_world.terrainY( eye.x, eye.z ) + 2.5f );
    }
    else if ( shot == 1 )
    {
        // On its wire high over the middle of the hill, a little behind and beside him, looking down the slope.
        eye.x = at.x - 8.0f;
        eye.z = at.z * 0.5f + 3.5f;
        eye.y = std::max( at.y + 4.5f, m_hill.groundY( eye.x ) + 9.0f );
        look = at + Vector3{ 3.0f, -0.8f, 0.0f };
    }
    else
    {
        eye.x = k.x;
        eye.z = m_hill.widthAt( kd ) * 0.5f + 6.0f;
        eye.y = std::max( k.y + 9.0f, m_world.terrainY( eye.x, eye.z ) + 7.0f );
    }
    const float   dist = Vector3Distance( eye, at );
    m_replayCam.position = eye;
    m_replayCam.target = look;
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy = clampf( 2.0f * std::atan( 4.0f / dist ) * RadToDeg, 4.0f, 50.0f );
    m_replayCam.projection = CAMERA_PERSPECTIVE;
    // The drone and the cable camera instead (the hill falls away along x).
    const auto ground = [this]( float x, float z ) { return m_world.terrainY( x, z ); };
    if ( m_director.kind() == ReplayCamE::DRONE )
        m_replayCam = m_director.drone( at + Vector3{ 0.0f, 0.4f, 0.0f }, { 1.0f, 0.0f, 0.0f }, ground, dt );
    else if ( m_director.kind() == ReplayCamE::CABLE )
        m_replayCam = m_director.cable( at + Vector3{ 0.0f, 0.4f, 0.0f }, { 1.0f, 0.0f, 0.0f }, ground, dt );
}

void Game::updateResult( const InputS &in )
{
    if ( m_drill != DrillE::NONE )
    {
        updateDrillSummary( in );
        return;
    }
    if ( m_replay )
    {
        updateReplay( in, m_dt );
        return;
    }
    const bool demoReplay = m_launch.m_replay && !m_replayShown && m_stateTime > 1.0f;
    if ( ( in.m_camera || demoReplay ) && m_takeoffAt >= 0.0f && m_landAt > m_takeoffAt && !m_jumpRec.empty() )
    {
        m_replayShown = true;
        m_replay = true;
        m_replayT = std::max( 0.0f, m_takeoffAt - 2.0f );
        m_replayEnd = std::min( m_jumpRec.back().m_t, m_landAt + 2.5f );
        m_director.start( ReplayCamE::TV, { m_takeoffAt, m_landAt } );
        updateReplay( {}, 0.0f );
        return;
    }
    if ( m_jumpClock < m_landAt + 4.0f ) recordJump( m_dt );
    // The jumper glides to a stop meanwhile.
    JumpInputS none;
    m_accum += m_dt;
    while ( m_accum >= PhysicsStep )
    {
        m_jumper.step( none, m_wind );
        m_accum -= PhysicsStep;
    }
    if ( m_stateTime < 0.6f ) return;
    const bool next = in.m_accept || ( !playerJumps() && m_stateTime > 6.0f );
    auto       toTitle = [this]()
    {
        m_state = StateE::TITLE;
        m_stateTime = 0.0f;
        m_pilot.reset();
        m_inCompetition = false;
    };
    if ( next && m_inCompetition )
    {
        // On to the next round, then the final standings, then the menu.
        if ( m_competition.finished() )
        {
            // The hill's medal: a single competition or one of the tour's (the Nordic combined's comes after its race).
            if ( playerJumps() && !m_nordic && !m_party && !m_competition.teams() )
            {
                int best = m_competition.playerPlace( 0 );
                if ( m_settings.m_players > 1 && m_competition.playerPlace( 1 ) > 0 ) best = std::min( best, m_competition.playerPlace( 1 ) );
                noteMedal( D_JUMP, m_hillIndex, best, static_cast<int>( m_competition.field().size() ) );
            }
            // What comes after the final standings: the Nordic combined's race, the games' medal table, the tour's
            // next hill, or the menu; where a competition ends with its podium, its victory ceremony first.
            const bool tourGoesOn = m_tour && m_tourStage + 1 < TourStages;
            auto       onward = [this, toTitle, tourGoesOn]()
            {
                if ( m_nordic )
                    startNordicRace();
                else if ( m_games )
                {
                    m_inCompetition = false;
                    m_careerField = static_cast<int>( m_competition.field().size() );
                    finishGamesEvent( m_competition.podium(), m_competition.playerPlace( 0 ),
                                      m_settings.m_players > 1 ? m_competition.playerPlace( 1 ) : 0 );
                }
                else if ( tourGoesOn )
                {
                    ++m_tourStage;
                    startTourStage();
                }
                else
                {
                    // A competition of the menu: its recap over the menu (when it kept two moments or more).
                    if ( m_recapArmed )
                    {
                        noteRecapResult();
                        startRecap();
                    }
                    m_tour = false;
                    toTitle();
                }
            };
            if ( !m_nordic && !tourGoesOn && !m_party && ceremonies() )
                startJumpCeremony( onward );
            else
                onward();
        }
        else if ( m_jumpHuman + 1 < humansPerRound() && playerJumps() )
        {
            ++m_jumpHuman;   // the other player's jump in this round
            toGate();
        }
        else
        {
            m_jumpHuman = 0;
            m_competition.nextRound();
            if ( m_competition.finished() )
            {
                m_stateTime = 0.0f;
                commentary().competitionOver( m_competition.podium() );
                m_settings.count( m_competition.teams() ? "team_competitions" : "jump_competitions" );
                if ( m_competition.teams() && m_competition.podium().m_human[0] >= 0 )
                {
                    m_settings.count( "team_wins" );
                    unlockAchievement( m_settings, "TEAM_WIN" );
                }
                if ( m_competition.podium().m_human[0] >= 0 )
                {
                    unlockAchievement( m_settings, "JUMP_WIN" );
                    m_audio.fanfare( true );
                    m_settings.count( "jump_wins" );
                }
                for ( int k = 0; k < m_competition.podium().m_count; ++k )
                    if ( m_competition.podium().m_human[k] >= 0 )
                    {
                        m_settings.count( "jump_podiums" );
                        break;
                    }
                if ( m_tour ) addTour();
                if ( m_tour && m_tourStage + 1 >= TourStages ) m_settings.count( "tours" );
                if ( m_tour && m_tourStage + 1 >= TourStages && !m_tourRows.empty() && m_tourRows.front().m_human >= 0 )
                {
                    unlockAchievement( m_settings, "TOUR_WIN" );
                    m_settings.count( "tour_wins" );
                }
            }
            else
            {
                m_competition.jumpOthers( m_hill, m_settings.m_difficulty );
                toGate();
            }
        }
    }
    else if ( next )
    {
        if ( m_settings.m_players > 1 && playerJumps() ) m_jumpHuman = 1 - m_jumpHuman;   // training: taking turns
        toGate();
    }
    else if ( in.m_back )
    {
        m_tour = false;
        if ( m_games ) endGames();
        toTitle();
    }
}

}   // namespace coldgold
