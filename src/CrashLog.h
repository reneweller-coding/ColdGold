/**
 * @file CrashLog.h
 * @brief When the game dies (a crash, an abort, a fatal error of the graphics library) it leaves `crash.log` in the data
 *        folder: version, time, why, where the game was (the marker), the last lines of the log and the stack. The file
 *        before it is kept as `crash.prev.log`. Cheap on purpose: no allocation in the handler.
 * @author Rene Weller
 */
#pragma once

#include <cstdarg>

namespace coldgold
{

/**
 * @brief Installs the handlers (the unhandled exception on Windows, the fatal signals elsewhere, std::terminate).
 * @param[in] dir  the data folder (UTF-8) where crash.log goes
 */
void crashLogInstall( const char *dir );

/**
 * @brief Says where the game is, for the crash log ("sport 14 place 3", "title menu").
 * @param[in] what  a short text (kept, not referenced)
 */
void crashMarker( const char *what );

/**
 * @brief The trace log's callback (raylib's SetTraceLogCallback): prints as raylib does, keeps the last lines for the
 *        crash log, and ends the program on a fatal error after writing it.
 * @param[in] level  raylib's log level
 * @param[in] text   the format
 * @param[in] args   its arguments
 */
void crashTraceCallback( int level, const char *text, va_list args );

/**
 * @brief Writes the crash log now (the handlers use it; the checks do too).
 * @param[in] reason  why
 * @return it is written
 */
bool crashLogWrite( const char *reason );

}   // namespace coldgold
