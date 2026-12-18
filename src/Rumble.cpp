/**
 * @file Rumble.cpp
 * @brief The gamepad's vibration: XInput on Windows, evdev force feedback on Linux. This file includes no raylib
 *        (windows.h and raylib.h do not go together).
 * @author Rene Weller
 */
#include "Rumble.h"

#include <algorithm>
#include <cmath>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace coldgold
{

namespace
{

/** @brief A knock that fades. */
struct KnockS
{
    float m_strong;   ///< big motor
    float m_weak;     ///< small motor
    float m_left;     ///< seconds left
    float m_length;   ///< seconds in all
};

bool                g_on = true;         ///< the options allow it
std::vector<KnockS> g_knocks;            ///< fading knocks
float               g_holdStrong = 0;    ///< this frame's hum
float               g_holdWeak = 0;      ///< ...
float               g_sentStrong = -1;   ///< what the pads got last
float               g_sentWeak = -1;     ///< ...
float               g_keepAlive = 0;     ///< seconds since the last send

#ifdef _WIN32
/** @brief XInput's vibration (xinput.h, written out here so no SDK header is needed). */
struct XVibrationS
{
    WORD m_left;    ///< low frequency motor 0..65535
    WORD m_right;   ///< high frequency motor
};
using SetStateFn = DWORD( WINAPI * )( DWORD, XVibrationS * );
HMODULE    g_xinput = nullptr;    ///< the library
SetStateFn g_setState = nullptr;  ///< XInputSetState

/** @brief Sends the motors to all four XInput pads (the unplugged ones refuse quietly). */
void send( float strong, float weak )
{
    if ( !g_setState ) return;
    XVibrationS v = { static_cast<WORD>( strong * 65535.0f ), static_cast<WORD>( weak * 65535.0f ) };
    for ( DWORD i = 0; i < 4; ++i ) g_setState( i, &v );
}
#else
/** @brief A pad with force feedback and its uploaded effect. */
struct PadS
{
    int m_fd = -1;   ///< the event device
    int m_id = -1;   ///< the effect's id
};
std::vector<PadS> g_pads;   ///< every pad that can rumble

/** @return the bit is set in the array */
bool bit( const unsigned long *bits, int n )
{
    const int per = static_cast<int>( sizeof( unsigned long ) * 8 );
    return ( bits[n / per] >> ( n % per ) ) & 1UL;
}

/** @brief Uploads a rumble effect of 300 ms (it stops by itself if the game stalls) and plays it. */
void send( float strong, float weak )
{
    for ( PadS &p : g_pads )
    {
        if ( strong <= 0.0f && weak <= 0.0f )
        {
            if ( p.m_id >= 0 )
            {
                input_event stop{};
                stop.type = EV_FF;
                stop.code = static_cast<unsigned short>( p.m_id );
                stop.value = 0;
                if ( write( p.m_fd, &stop, sizeof( stop ) ) < 0 ) continue;
            }
            continue;
        }
        ff_effect e{};
        e.type = FF_RUMBLE;
        e.id = static_cast<short>( p.m_id );
        e.u.rumble.strong_magnitude = static_cast<unsigned short>( strong * 65535.0f );
        e.u.rumble.weak_magnitude = static_cast<unsigned short>( weak * 65535.0f );
        e.replay.length = 300;
        if ( ioctl( p.m_fd, EVIOCSFF, &e ) < 0 ) continue;
        p.m_id = e.id;
        input_event play{};
        play.type = EV_FF;
        play.code = static_cast<unsigned short>( p.m_id );
        play.value = 1;
        if ( write( p.m_fd, &play, sizeof( play ) ) < 0 ) continue;
    }
}
#endif

}   // namespace

void rumbleInit()
{
#ifdef _WIN32
    for ( const char *dll : { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll" } )
    {
        g_xinput = LoadLibraryA( dll );
        if ( g_xinput ) break;
    }
    if ( g_xinput ) g_setState = reinterpret_cast<SetStateFn>( reinterpret_cast<void *>( GetProcAddress( g_xinput, "XInputSetState" ) ) );
#else
    // Every event device that can rumble: on the Steam Deck the pad Steam makes of its controls.
    for ( int i = 0; i < 32; ++i )
    {
        char path[32];
        std::snprintf( path, sizeof( path ), "/dev/input/event%d", i );
        const int fd = open( path, O_RDWR | O_NONBLOCK | O_CLOEXEC );
        if ( fd < 0 ) continue;
        unsigned long ff[( FF_MAX + 1 ) / ( sizeof( unsigned long ) * 8 ) + 1] = {};
        if ( ioctl( fd, EVIOCGBIT( EV_FF, sizeof( ff ) ), ff ) >= 0 && bit( ff, FF_RUMBLE ) )
            g_pads.push_back( { fd, -1 } );
        else
            close( fd );
    }
#endif
}

void rumbleShutdown()
{
    send( 0.0f, 0.0f );
#ifdef _WIN32
    if ( g_xinput ) FreeLibrary( g_xinput );
    g_xinput = nullptr;
    g_setState = nullptr;
#else
    for ( PadS &p : g_pads )
    {
        if ( p.m_id >= 0 ) ioctl( p.m_fd, EVIOCRMFF, p.m_id );
        close( p.m_fd );
    }
    g_pads.clear();
#endif
    g_knocks.clear();
}

void rumbleEnable( bool on )
{
    g_on = on;
    if ( !on ) g_knocks.clear();
}

void rumble( float strong, float weak, float seconds )
{
    if ( !g_on || seconds <= 0.0f ) return;
    g_knocks.push_back( { std::clamp( strong, 0.0f, 1.0f ), std::clamp( weak, 0.0f, 1.0f ), seconds, seconds } );
    if ( g_knocks.size() > 16 ) g_knocks.erase( g_knocks.begin() );
}

void haptic( HapticE kind, float amount )
{
    const float a = std::clamp( amount, 0.0f, 1.0f );
    switch ( kind )
    {
    case HapticE::START: rumble( 0.35f, 0.3f, 0.2f ); break;
    case HapticE::LAUNCH: rumble( 0.35f, 0.5f, 0.18f ); break;
    case HapticE::CUE_PERFECT: rumble( 0.0f, 0.4f, 0.12f ); break;
    case HapticE::CUE_GOOD: rumble( 0.0f, 0.2f, 0.07f ); break;
    case HapticE::CUE_MISS: rumble( 0.0f, 0.12f, 0.05f ); break;
    case HapticE::CONTACT_SOFT: rumble( 0.12f, 0.35f, 0.06f ); break;
    case HapticE::CONTACT_HARD: rumble( 0.6f, 0.5f, 0.35f ); break;
    case HapticE::LANDING_SOFT: rumble( 0.2f + 0.3f * a, 0.35f, 0.25f ); break;
    case HapticE::LANDING_HARD: rumble( 0.45f + 0.5f * a, 0.5f, 0.35f + 0.25f * a ); break;
    case HapticE::FALL: rumble( 1.0f, 0.8f, 0.9f ); break;
    case HapticE::FINISH: rumble( 0.2f, 0.5f, 0.5f ); break;
    case HapticE::WIN:
        rumble( 0.35f, 0.7f, 0.9f );
        break;
    case HapticE::RECORD:
        rumble( 0.3f, 0.6f, 0.35f );
        rumble( 0.5f, 0.9f, 0.8f );
        break;
    }
}

void rumbleHold( float strong, float weak )
{
    if ( !g_on ) return;
    g_holdStrong = std::max( g_holdStrong, std::clamp( strong, 0.0f, 1.0f ) );
    g_holdWeak = std::max( g_holdWeak, std::clamp( weak, 0.0f, 1.0f ) );
}

void rumbleUpdate( float dt )
{
    float strong = g_holdStrong, weak = g_holdWeak;
    g_holdStrong = g_holdWeak = 0.0f;
    for ( KnockS &k : g_knocks )
    {
        const float f = std::max( 0.0f, k.m_left / k.m_length );
        strong = std::max( strong, k.m_strong * f * f );
        weak = std::max( weak, k.m_weak * f );
        k.m_left -= dt;
    }
    std::erase_if( g_knocks, []( const KnockS &k ) { return k.m_left <= 0.0f; } );
    if ( !g_on ) strong = weak = 0.0f;
    // In steps of 1/32, sent when they change (and every 0.2 s while running, for the effect's 300 ms).
    strong = std::round( strong * 32.0f ) / 32.0f;
    weak = std::round( weak * 32.0f ) / 32.0f;
    g_keepAlive += dt;
    const bool running = strong > 0.0f || weak > 0.0f;
    if ( strong != g_sentStrong || weak != g_sentWeak || ( running && g_keepAlive > 0.2f ) )
    {
        send( strong, weak );
        g_sentStrong = strong;
        g_sentWeak = weak;
        g_keepAlive = 0.0f;
    }
}

}   // namespace coldgold
