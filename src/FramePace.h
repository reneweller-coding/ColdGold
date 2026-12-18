/**
 * @file FramePace.h
 * @brief The frame rate cap and how it meets the screen. The Steam Deck's screen runs at 40, 45, 60 or 90 Hz (the
 *        quick settings choose); a cap that the screen's rate divides evenly (90 or 45 on 90 Hz, 30 or 60 on 60 Hz)
 *        rides on the vertical sync and every frame is shown for the same time. A cap that does not divide it (45 on
 *        60 Hz) would alternate between one and two refreshes, a stutter worse than a lower, even rate; there the sync
 *        is switched off and the frames are paced by the clock alone.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/** @return the refresh rate of the window's screen in Hz (0 unknown) */
int screenRefreshHz();

/**
 * @param[in] cap      frames per second at most (0 unlimited)
 * @param[in] refresh  the screen's rate in Hz (0 unknown)
 * @return the cap and the screen go together: no cap, an unknown screen, or a rate that divides the screen's evenly
 */
bool capFitsScreen( int cap, int refresh );

/** @return the game runs inside gamescope (Steam's game mode on the Deck): no vertical sync of its own there */
bool underGamescope();

/**
 * @brief Sets the cap and the vertical sync that goes with it (see the file's comment).
 * @param[in] cap    frames per second at most (0 unlimited)
 * @param[in] sync   the sync is wanted at all (a benchmark wants none)
 */
void applyFrameCap( int cap, bool sync );

}   // namespace coldgold
