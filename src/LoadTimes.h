/**
 * @file LoadTimes.h
 * @brief Where the loading time goes: with the environment variable COLDGOLD_LOAD_TIMES set every mark prints the
 *        milliseconds since the program's first mark, and since the mark before. Without it a mark costs nothing.
 * @author Rene Weller
 */
#pragma once

#include <chrono>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

/**
 * @brief A stage of the loading is done.
 * @param[in] what  its name (the first mark in main() starts the clock)
 */
inline void loadMark( const char *what )
{
    static const bool on = std::getenv( "COLDGOLD_LOAD_TIMES" ) != nullptr;
    if ( !on ) return;
    using Clock = std::chrono::steady_clock;
    static const Clock::time_point start = Clock::now();
    static Clock::time_point       last = start;
    const Clock::time_point        now = Clock::now();
    std::printf( "LOAD %8.1f ms  (+%7.1f)  %s\n", std::chrono::duration<double, std::milli>( now - start ).count(),
                 std::chrono::duration<double, std::milli>( now - last ).count(), what );
    std::fflush( stdout );
    last = Clock::now();
}

}   // namespace coldgold
