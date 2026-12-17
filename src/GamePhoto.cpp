/**
 * @file GamePhoto.cpp
 * @brief The photo mode: the free camera, the aperture and the saved picture.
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
#include <cstdlib>
#include <filesystem>

namespace coldgold
{

namespace
{

/** @return the first gamepad (-1: none) */
int firstPad()
{
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) ) return i;
    return -1;
}

}   // namespace

/** @return the photo mode's button went down (F9, the pad's View button unless an action is bound to it) */
bool photoPressed( const SettingsS &s )
{
    if ( IsKeyPressed( KEY_F9 ) ) return true;
    const int pad = firstPad();
    return pad >= 0 && photoPadFree( s ) && IsGamepadButtonPressed( pad, GAMEPAD_BUTTON_MIDDLE_LEFT );
}

bool Game::photoWanted()
{
    // --photo-at: once, at its moment (to look at the photo mode without a hand on the keys).
    if ( m_launch.m_photoAt >= 0.0f && m_time >= m_launch.m_photoAt && !m_photoTried )
    {
        m_photoTried = true;
        return true;
    }
    return photoPressed( m_settings );
}

unsigned Game::weatherSeed() const
{
    if ( m_daily ) return dailySeedOf( m_dailyDate ) | 1u;
    if ( m_dailySport ) return dailySportSeed( m_dsDate, m_dsDiscipline );
    if ( m_games ) return m_gamesSeed * 31u + static_cast<unsigned>( m_gamesStage ) * 7919u + 1u;
    if ( m_tour ) return m_tourSeed * 31u + static_cast<unsigned>( m_tourStage ) * 7919u + 1u;
    return 0u;
}

Vector3 Game::jumperCentre() const
{
    const Matrix m = m_launch.m_pose >= 0 ? m_poseAt : shownJumper();
    return Vector3{ m.m12, m.m13, m.m14 } + Vector3{ m.m4, m.m5, m.m6 } * 0.9f;
}

const Camera3D &Game::jumpView() const
{
    // For looking at a hill's surroundings in a test run: COLDGOLD_JUMPCAM="ex,ey,ez,tx,ty,tz,fov" holds the eye and the
    // target as metres from the outrun's end (x along the hill, y up from the outrun's floor, z across).
    static const char *const spec = std::getenv( "COLDGOLD_JUMPCAM" );
    if ( spec )
    {
        static Camera3D cam;
        float           v[7] = { 0, 40, 0, -200, 0, 0, 60 };
        std::sscanf( spec, "%f,%f,%f,%f,%f,%f,%f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6] );
        const Vector2 end = m_hill.pointAtDistance( m_hill.profileLength() );
        cam.position = { end.x + v[0], end.y + v[1], v[2] };
        cam.target = { end.x + v[3], end.y + v[4], v[5] };
        cam.up = { 0.0f, 1.0f, 0.0f };
        cam.fovy = v[6];
        cam.projection = CAMERA_PERSPECTIVE;
        return cam;
    }
    if ( m_flyover ) return m_flyover->camera();
    return m_photo ? m_photoCam : m_launch.m_pose >= 0 ? m_poseCam : m_replay ? m_replayCam : m_camera.camera();
}

void Game::startPhoto( const Camera3D &from, Vector3 target )
{
    m_photo = true;
    m_photoCam = from;
    m_photoTarget = target;
    const Vector3 d = from.position - target;
    const float   len = std::max( Vector3Length( d ), 1e-3f );
    m_photoDist = clampf( len, 1.5f, 120.0f );
    m_photoYaw = std::atan2( d.z, d.x );
    m_photoPitch = std::asin( clampf( d.y / len, -1.0f, 1.0f ) );
    m_photoSave = m_launch.m_photoAt >= 0.0f;
    m_photoNoteTime = 0.0f;
    updatePhoto( {}, 0.0f );
}

bool Game::updatePhoto( const InputS &in, float dt )
{
    if ( in.m_back || in.m_pause || ( dt > 0.0f && photoPressed( m_settings ) ) )
    {
        m_photo = false;
        return false;
    }
    // Turn with the stick (or the keys), move off with the right stick (Page up/down, the wheel), zoom with the
    // triggers (+/-).
    float     zoom = 0.0f, reach = 0.0f;
    const int pad = firstPad();
    if ( pad >= 0 )
    {
        zoom = 0.5f * ( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER ) - GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER ) );
        const float ry = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_Y );
        if ( std::fabs( ry ) > 0.2f ) reach = ry;
    }
    if ( IsKeyDown( KEY_KP_ADD ) || IsKeyDown( KEY_EQUAL ) || IsKeyDown( KEY_RIGHT_BRACKET ) ) zoom += 1.0f;
    if ( IsKeyDown( KEY_KP_SUBTRACT ) || IsKeyDown( KEY_MINUS ) || IsKeyDown( KEY_SLASH ) ) zoom -= 1.0f;
    if ( IsKeyDown( KEY_PAGE_UP ) ) reach -= 1.0f;
    if ( IsKeyDown( KEY_PAGE_DOWN ) ) reach += 1.0f;
    const float turn = m_launch.m_photoAt >= 0.0f ? 0.35f : in.m_jump.m_balance;   // --photo-at turns by itself
    m_photoYaw -= turn * 1.6f * dt;
    m_photoPitch = clampf( m_photoPitch - in.m_jump.m_posture * 1.1f * dt, -0.3f, 1.45f );
    m_photoDist = clampf( m_photoDist * std::exp( reach * 1.2f * dt - GetMouseWheelMove() * 0.12f ), 1.2f, 150.0f );
    m_photoCam.fovy = clampf( m_photoCam.fovy * std::exp( -zoom * 1.0f * dt ), 5.0f, 80.0f );
    if ( in.m_camera ) m_photoDof = ( m_photoDof + 1 ) % 3;
    if ( in.m_actionButton ) m_photoSave = true;   // not the right trigger: it zooms
    const Vector3 dir = { std::cos( m_photoPitch ) * std::cos( m_photoYaw ), std::sin( m_photoPitch ),
                          std::cos( m_photoPitch ) * std::sin( m_photoYaw ) };
    Vector3 eye = m_photoTarget + dir * m_photoDist;
    // On the hill never under its snow.
    if ( m_state != StateE::SPORT && eye.x > 0.0f && eye.x < m_hill.pointAtDistance( m_hill.profileLength() ).x )
        eye.y = std::max( eye.y, m_hill.groundY( eye.x ) + 0.4f );
    m_photoCam.position = eye;
    m_photoCam.target = m_photoTarget;
    m_photoCam.up = { 0.0f, 1.0f, 0.0f };
    m_photoNoteTime = std::max( 0.0f, m_photoNoteTime - dt );
    return true;
}

float Game::photoAperture() const
{
    static constexpr float Apertures[3] = { 0.0f, 0.45f, 1.2f };
    return Apertures[std::clamp( m_photoDof, 0, 2 )];
}

void Game::finishPhoto()
{
    if ( m_photoSave )
    {
        // The picture as it is, before the help goes over it: into the photos folder, named by the moment.
        m_photoSave = false;
        rlDrawRenderBatchActive();
        const int         rw = GetRenderWidth(), rh = GetRenderHeight();   // not LoadImageFromScreen(): DPI
        Image             shot = { rlReadScreenPixels( rw, rh ), rw, rh, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        const std::time_t now = std::time( nullptr );
        std::tm           tm{};
#ifdef _WIN32
        localtime_s( &tm, &now );
#else
        localtime_r( &now, &tm );
#endif
        char name[64];
        std::strftime( name, sizeof( name ), "ColdGold_%Y-%m-%d_%H-%M-%S.png", &tm );
        const std::string           base = dataDir();
        const std::filesystem::path dir = std::filesystem::path( std::u8string( base.begin(), base.end() ) ) / "photos";
        std::error_code             ec;
        std::filesystem::create_directories( dir, ec );
        const std::u8string file = ( dir / name ).u8string();
        const bool          ok = ExportImage( shot, std::string( file.begin(), file.end() ).c_str() );
        UnloadImage( shot );
        m_photoNote = ok ? std::string( L( "Foto gespeichert: ", "Photo saved: " ) ) + "photos/" + name
                         : std::string( L( "Foto konnte nicht gespeichert werden", "Could not save the photo" ) );
        m_photoNoteTime = 3.5f;
    }
    drawPhoto();
}

}   // namespace coldgold
