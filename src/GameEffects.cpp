/**
 * @file GameEffects.cpp
 * @brief Sound, snow and spray, the jumper's body and pose, and the flyover of the hill.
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

void Game::updateSound( float dt )
{
    const PhaseE phase = m_jumper.phase();
    float        wind = 0.03f + 0.02f * std::fabs( m_wind.shown() );
    float        bright = 0.2f;
    float        skis = 0.0f, ice = 0.0f;
    float        murmur = 0.35f;
    float        target = 0.0f;
    const float  speed = m_jumper.speed();
    if ( m_state == StateE::JUMP || m_state == StateE::RESULT )
    {
        switch ( phase )
        {
        case PhaseE::INRUN:
            skis = clampf( speed / 25.0f, 0.0f, 1.0f ) * 0.55f;
            ice = 1.0f;
            wind = 0.05f + 0.25f * clampf( speed / 26.0f, 0.0f, 1.0f );
            bright = 0.35f;
            break;
        case PhaseE::FLIGHT:
        {
            const float k = m_hill.spec().m_k;
            // The air roars louder and harsher when the body tips over and stops lying clean in it.
            const float tipped = m_jumper.tookOff() ? clampf( std::fabs( m_jumper.tilt() ) / 1.0f, 0.0f, 1.0f ) : 0.0f;
            wind = 0.25f + 0.45f * clampf( ( speed - 20.0f ) / 12.0f, 0.0f, 1.0f ) + 0.15f * tipped;
            bright = 0.5f + 0.4f * clampf( ( speed - 24.0f ) / 8.0f, 0.0f, 1.0f ) + 0.2f * tipped;
            // The crowd rises as he flies towards the K point and beyond.
            target = smooth01( ( m_jumper.distanceNow() - 0.6f * k ) / ( 0.45f * k ) ) * 0.8f;
            break;
        }
        case PhaseE::OUTRUN:
            skis = clampf( speed / 25.0f, 0.0f, 1.0f ) * 0.5f;
            wind = 0.05f + 0.15f * clampf( speed / 26.0f, 0.0f, 1.0f );
            target = m_jumper.report().m_distance >= m_hill.spec().m_k - 5.0f ? 1.0f : 0.35f;
            break;
        case PhaseE::FALLEN:
            skis = clampf( speed / 20.0f, 0.0f, 1.0f ) * 0.4f;
            target = 0.1f;
            break;
        case PhaseE::STOPPED:
            target = m_jumper.report().m_landing != LandingE::FALL &&
                             m_jumper.report().m_distance >= m_hill.spec().m_k - 5.0f
                         ? 0.6f
                         : 0.1f;
            break;
        default: break;
        }
    }
    if ( m_state == StateE::TITLE ) murmur = 0.2f;
    m_crowdExcite = approach( m_crowdExcite, target, target > m_crowdExcite ? 3.0f : 0.4f, dt );
    if ( m_launch.m_cheer ) m_crowdExcite = 1.0f;
    m_audio.setWind( wind, bright );
    m_audio.setSkis( skis, ice );
    m_audio.setCrowd( murmur, m_crowdExcite );
}

void Game::spray( Vector3 at, int count, float speed, Vector3 along )
{
    for ( int i = 0; i < count; ++i )
    {
        ParticleS p;
        p.m_pos = at + Vector3{ m_rng.range( -0.4f, 0.4f ), m_rng.range( 0.0f, 0.2f ), m_rng.range( -0.5f, 0.5f ) };
        p.m_vel =
            along * ( speed * m_rng.range( 0.3f, 1.2f ) ) +
            Vector3{ m_rng.range( -1.5f, 1.5f ), m_rng.range( 0.5f, 2.5f ) * speed * 0.4f, m_rng.range( -2.0f, 2.0f ) };
        p.m_life = m_rng.range( 0.6f, 1.4f );
        p.m_size = m_rng.range( 0.05f, 0.14f );
        m_particles.push_back( p );
    }
    if ( m_particles.size() > 1500 ) m_particles.erase( m_particles.begin(), m_particles.begin() + 300 );
}

void Game::updateParticles( float dt )
{
    // Light snowfall in a box around the camera: what leaves it comes back on the far side.
    const Vector3 cam = m_flyover ? m_flyover->camera().position : m_camera.camera().position;
    const float   box = flakeBox();
    if ( m_flakes.empty() )
        for ( int i = 0; i < static_cast<int>( 700 * m_light.m_snow ); ++i )
            m_flakes.push_back(
                cam + Vector3{ m_rng.range( -box, box ), m_rng.range( -box, box ), m_rng.range( -box, box ) } );
    const Vector3 drift = Vector3{ -0.3f * m_wind.shown(), -0.9f, 0.3f * m_wind.side() } + stormDrift();
    for ( Vector3 &f : m_flakes )
    {
        f = f + drift * dt;
        for ( int a = 0; a < 3; ++a )
        {
            float      &v = a == 0 ? f.x : a == 1 ? f.y : f.z;
            const float c = a == 0 ? cam.x : a == 1 ? cam.y : cam.z;
            if ( v < c - box ) v += 2.0f * box;
            if ( v > c + box ) v -= 2.0f * box;
        }
    }
    for ( ParticleS &p : m_particles )
    {
        p.m_vel.y -= 6.0f * dt;
        p.m_vel = p.m_vel * std::exp( -1.2f * dt );
        p.m_pos = p.m_pos + p.m_vel * dt;
        p.m_life -= dt;
    }
    std::erase_if( m_particles, []( const ParticleS &p ) { return p.m_life <= 0.0f; } );
}

void Game::updateBody( float dt )
{
    // The breath shows in the cold: calm on the bar, deeper once the light turns green; nothing in the inrun and in
    // the air (the speed takes it away); out of breath after the landing, slowing down while he stands in the outrun.
    const PhaseE phase = m_jumper.phase();
    const bool   after = phase == PhaseE::OUTRUN || phase == PhaseE::FALLEN || phase == PhaseE::STOPPED;
    float        effort = -1.0f;
    if ( m_replay || m_launch.m_pose >= 0 || !( m_state == StateE::GATE || m_state == StateE::JUMP || m_state == StateE::RESULT ) )
        m_breath.clear();
    else if ( m_state == StateE::GATE )
        effort = m_green ? 0.45f : 0.3f;
    else if ( after && m_jumper.speed() < 9.0f )
    {
        m_breathEffort = approach( m_breathEffort, 0.3f, 0.06f, dt );
        effort = m_breathEffort;
    }
    Vector3 mouth, look;
    m_figure.mouth( jumperMatrix(), mouth, look );
    m_breath.update( mouth, look, { m_jumper.velocity().x, m_jumper.velocity().y, 0.0f }, effort, dt );
    // A fall presses snow into the suit wherever the body slides and lies on the hill; it stays until the next jump.
    const bool fallen = phase == PhaseE::FALLEN || ( phase == PhaseE::STOPPED && m_jumper.report().m_landing == LandingE::FALL );
    if ( fallen && !m_replay && m_launch.m_pose < 0 && ( m_state == StateE::JUMP || m_state == StateE::RESULT ) )
        m_suitSnow.touch( m_figure.body( m_figure.bodyIndex() ), m_figure.posed(), jumperMatrix(),
                          [this]( float x, float ) { return m_hill.groundY( x ); }, dt );
}

Matrix Game::jumperMatrix() const
{
    const PoseS  &pose = m_jumper.pose();
    const float   pitch = pose.m_skiPitch;
    const Vector3 f = { std::cos( pitch ), std::sin( pitch ), 0.0f };
    Vector3       u = { -std::sin( pitch ), std::cos( pitch ), 0.0f };
    Vector3       l = Vector3CrossProduct( u, f );
    const float   roll = -0.18f * pose.m_balance - TiltAngle * pose.m_tilt + pose.m_spin * pose.m_fall;
    const Vector3 u2 = u * std::cos( roll ) + l * std::sin( roll );
    const Vector3 l2 = l * std::cos( roll ) - u * std::sin( roll );
    u = u2;
    l = l2;
    const Vector3 p = Vector3{ m_jumper.position().x, m_jumper.position().y, m_jumper.lateral() } + u * 0.035f;
    Matrix        m = MatrixIdentity();
    m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

void Game::updatePoseView( float dt )
{
    // One posture held on the flat outrun, the camera close, from the angle asked for.
    PoseS p;
    float cheer = 0.0f;
    switch ( m_launch.m_pose )
    {
    case 0: p.m_sit = 1.0f; break;
    case 1: p.m_tuck = 1.0f; break;
    case 2: p.m_extend = 1.0f; break;
    case 3:
        p.m_flight = 1.0f;
        p.m_vSpread = 1.0f;
        break;
    case 4: p.m_telemark = 1.0f; break;
    case 6:
        p.m_stand = 1.0f;
        cheer = 1.0f;
        break;
    case 7: p.m_fall = 1.0f; break;
    case 10:
    {
        // The feelings after a run (Cheer.h), standing at rest: --item the result (0 win, 1 record, 2 podium, 3 good,
        // 4 poor, 5 waiting), --drill the seed (the variety), --clip-at / --shot-every the seconds into it.
        p.m_stand = 1.0f;
        const float at = m_launch.m_clipAt >= 0.0f      ? m_launch.m_clipAt
                         : m_launch.m_shotEvery > 0.0f ? static_cast<float>( m_shotCount ) * m_launch.m_shotEvery
                                                       : m_time;
        if ( !m_figure.cheerUp().on() )
            m_figure.cheerUp().start( static_cast<CheerResultE>( std::clamp( m_launch.m_item, 0, 5 ) ),
                                      static_cast<unsigned>( m_launch.m_drill ), false );
        p.m_rest = 0.15f + at;
        break;
    }
    case 8:
        p.m_tuck = 1.0f;
        p.m_deep = 1.0f;   // held for a take-off by releasing
        break;
    default: p.m_stand = 1.0f; break;
    }
    // A clip of a library instead (--clip): held at --clip-at, else at the picture's number times --shot-every (every
    // picture of a series exactly one step on), else running.
    if ( !m_launch.m_clip.empty() && m_clipState == 0 )
    {
        const std::string file = assetsDir() + "/models/quaternius/" + m_launch.m_clipFile;
        m_clipState = m_figure.previewClip( file, m_launch.m_clip ) ? 1 : -1;
        m_outfit = playerOutfit( 0 );   // the player's body (settings: female=1 for the athlete)
        if ( m_clipState < 0 )
            TraceLog( LOG_WARNING, "POSE: no clip %s in %s", m_launch.m_clip.c_str(), m_launch.m_clipFile.c_str() );
    }
    if ( m_clipState > 0 )
        m_figure.previewAt( m_launch.m_clipAt >= 0.0f ? m_launch.m_clipAt
                            : m_launch.m_shotEvery > 0.0f ? static_cast<float>( m_shotCount ) * m_launch.m_shotEvery
                                                          : m_time );
    m_figure.update( p, cheer, m_outfit, dt, m_launch.m_pose == 10 ? &m_poseAt : nullptr );
    const Vector2 q = m_hill.pointAtDistance( m_hill.transitionEnd() + 30.0f );
    m_poseAt = MatrixIdentity();
    m_poseAt.m0 = 0, m_poseAt.m2 = -1;   // the model's left along -z
    m_poseAt.m8 = 1, m_poseAt.m10 = 0;   // its front along +x
    m_poseAt.m12 = q.x, m_poseAt.m13 = q.y + 0.035f, m_poseAt.m14 = 0.0f;
    const float a = m_launch.m_poseAngle * DegToRad;
    Vector3     target = { q.x, q.y + 0.75f, 0.0f };
    float       away = 2.8f;
    if ( m_clipState > 0 || m_launch.m_pose == 10 )
    {
        // The whole body with the arms up, the camera going along with the hips of a clip that moves about (a fall,
        // getting up).
        target.y = q.y + 0.9f;
        away = 3.9f;
        const SkinModel &body = m_figure.body( m_figure.bodyIndex() );
        const int        pelvis = body.bone( "pelvis" );
        if ( pelvis >= 0 && pelvis < static_cast<int>( m_figure.posed().size() ) )
        {
            const Vector3 h = Vector3Transform( m_figure.posed()[pelvis].translation, m_poseAt );
            target.x = h.x;
            target.z = h.z;
        }
    }
    m_poseCam.target = target;
    m_poseCam.position = target + Vector3{ -std::cos( a ) * away, 0.35f, std::sin( a ) * away };
    m_poseCam.up = { 0, 1, 0 };
    m_poseCam.fovy = 45.0f;
    m_poseCam.projection = CAMERA_PERSPECTIVE;
}

int todayDate()
{
    const std::time_t now = std::time( nullptr );
    std::tm           tm{};
#ifdef _WIN32
    localtime_s( &tm, &now );
#else
    localtime_r( &now, &tm );
#endif
    return ( tm.tm_year + 1900 ) * 10000 + ( tm.tm_mon + 1 ) * 100 + tm.tm_mday;
}

unsigned dailySeedOf( int date )
{
    uint32_t h = static_cast<uint32_t>( date ) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h | 1u;
}

int dailyHillOf( int date )
{
    return static_cast<int>( ( dailySeedOf( date ) >> 3 ) % static_cast<uint32_t>( hillSpecs().size() ) );
}

bool hasDrill( int discipline )
{
    switch ( discipline )
    {
    case D_BOB:
    case D_BIATHLON:
    case D_SLALOM:
    case D_SKICROSS:
    case D_SNOWBOARDCROSS:
    case D_SPEEDSKATE:
    case D_AERIALS:
    case D_MOGULS:
    case D_EISSTOCK:
    case D_FIGURESKATING: return true;
    default: return false;
    }
}

bool hasDaily( int discipline )
{
    // Every discipline with a race of its own; the winter games and the season are programmes of them.
    // (The sprint, big air and halfpipe run their short form: the prologue and the final, the final.)
    return discipline != D_JUMP && discipline != D_GAMES && discipline != D_NORDIC && discipline != D_SEASON && discipline != D_CAREER && discipline != D_PARTY;
}

unsigned dailySportSeed( int date, int discipline )
{
    return dailySeedOf( date * 31 + discipline * 977 + 17 ) | 1u;
}

int dailySportPlace( int date, int discipline, int places )
{
    return static_cast<int>( ( dailySportSeed( date, discipline ) >> 5 ) % static_cast<uint32_t>( std::max( places, 1 ) ) );
}

bool dailySportFemale( int date, int discipline )
{
    return ( dailySportSeed( date, discipline ) >> 11 ) % 2u == 1u;
}

std::string dailySportKey( int date, int discipline, const char *what )
{
    return "daily:" + std::to_string( date ) + ":d" + std::to_string( discipline ) + ":" + what;
}

void Game::startJumpFlyover()
{
    // From high over the valley beyond the outrun up along the landing hill, over the table and the inrun to the
    // start, round it and down behind the jumper on the bar, into the camera there: six seconds.
    const Hill        &h = m_hill;
    const Vector2      end = h.pointAtDistance( h.profileLength() );
    const Vector2      k = h.pointAtDistance( h.spec().m_k );
    const InrunPointS  edge = h.inrunAt( h.inrunLength() );
    const InrunPointS  mid = h.inrunAt( h.inrunLength() * 0.45f );
    const InrunPointS  gate = h.inrunAt( 0.0f );
    // Over the cleared strip of the hill (the forest beside it is tall), well above its snow, and always as high as
    // what it looks at next: it looks along and down the venue, never up the valley into the sky.
    std::vector<Vector3> eyes = { { end.x + 95.0f, end.y + 42.0f, 45.0f },
                                  { k.x + 30.0f, std::max( k.y + 32.0f, edge.m_pos.y + 8.0f ), 18.0f },
                                  { edge.m_pos.x + 14.0f, std::max( edge.m_pos.y + 26.0f, gate.m_pos.y + 2.0f ), 16.0f },
                                  { mid.m_pos.x, std::max( mid.m_pos.y + 21.0f, gate.m_pos.y + 12.0f ), 12.0f },
                                  { gate.m_pos.x - 20.0f, gate.m_pos.y + 14.0f, 8.0f } };
    std::vector<Vector3> targets = { { k.x, k.y + 4.0f, 0.0f },
                                     { edge.m_pos.x, edge.m_pos.y, 0.0f },
                                     { gate.m_pos.x, gate.m_pos.y + 2.0f, 0.0f },
                                     { gate.m_pos.x, gate.m_pos.y + 1.0f, 0.0f },
                                     { gate.m_pos.x + 8.0f, gate.m_pos.y - 3.0f, 0.0f } };
    m_flyover = std::make_unique<Flyover>( std::move( eyes ), std::move( targets ), 50.0f, 6.0f );
}

void Game::updateFlyover( const InputS &in, float dt )
{
    // The jumper waits on the bar; once the flight lands behind him the start's light begins.
    if ( !m_flyover->update( in, dt, m_camera.camera() ) )
    {
        m_flyover.reset();
        m_stateTime = 0.0f;
    }
}

}   // namespace coldgold
