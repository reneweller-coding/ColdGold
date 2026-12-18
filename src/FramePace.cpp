/**
 * @file FramePace.cpp
 * @brief The frame rate cap and the vertical sync.
 * @author Rene Weller
 */
#include "FramePace.h"

#include <raylib.h>

#include <algorithm>
#include <cstdlib>
#include <string>

namespace coldgold
{

int screenRefreshHz()
{
    if ( !IsWindowReady() ) return 0;
    const int hz = GetMonitorRefreshRate( GetCurrentMonitor() );
    return hz > 0 ? hz : 0;
}

bool capFitsScreen( int cap, int refresh )
{
    if ( cap <= 0 || refresh <= 0 ) return true;
    // A panel's rate is often a hair off its round figure (the Steam Deck OLED runs at 89.89 Hz, reported as 89 or 90):
    // a cap counts as dividing it when a whole number of its frames lies within one hertz of the screen's rate.
    const int k = std::max( 1, ( refresh + cap / 2 ) / cap );
    return std::abs( refresh - k * cap ) <= 1;
}

bool underGamescope()
{
    // Steam's game mode on the Deck runs every game inside gamescope, which presents only whole frames on its own beat:
    // a game's own vertical sync there blocks at about 58 frames a second whatever the panel does (measured at 90 Hz),
    // while the timer alone gives 90, 60, 45, 40 and 30 to the hundredth of a millisecond.
    const char *wayland = std::getenv( "GAMESCOPE_WAYLAND_DISPLAY" );
    const char *desktop = std::getenv( "XDG_CURRENT_DESKTOP" );
    return ( wayland && *wayland ) || ( desktop && std::string( desktop ) == "gamescope" );
}

void applyFrameCap( int cap, bool sync )
{
    const int  refresh = IsWindowReady() ? screenRefreshHz() : 0;
    const bool wantSync = sync && refresh > 0 && !underGamescope() && capFitsScreen( cap, refresh );
    // With the sync on and the cap at the screen's own rate the swap alone paces the frames: a timer of the same rate
    // beats against the panel's real refresh and now and then waits one swap too many (90 on the Deck gave 58).
    SetTargetFPS( wantSync && cap >= refresh - 1 ? 0 : cap );
    if ( !IsWindowReady() ) return;
    if ( wantSync != IsWindowState( FLAG_VSYNC_HINT ) )
    {
        if ( wantSync )
            SetWindowState( FLAG_VSYNC_HINT );
        else
            ClearWindowState( FLAG_VSYNC_HINT );
    }
}

}   // namespace coldgold
