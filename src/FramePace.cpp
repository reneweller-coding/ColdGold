/**
 * @file FramePace.cpp
 * @brief The frame rate cap and the vertical sync.
 * @author Rene Weller
 */
#include "FramePace.h"

#include <raylib.h>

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
    return cap <= 0 || refresh <= 0 || refresh % cap == 0;
}

void applyFrameCap( int cap, bool sync )
{
    SetTargetFPS( cap );
    if ( !IsWindowReady() ) return;
    const bool wantSync = sync && capFitsScreen( cap, screenRefreshHz() );
    if ( wantSync != IsWindowState( FLAG_VSYNC_HINT ) )
    {
        if ( wantSync )
            SetWindowState( FLAG_VSYNC_HINT );
        else
            ClearWindowState( FLAG_VSYNC_HINT );
    }
}

}   // namespace coldgold
