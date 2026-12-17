/**
 * @file CrashLog.cpp
 * @brief The crash log (see CrashLog.h).
 * @author Rene Weller
 */
#include "CrashLog.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <exception>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <csignal>
#include <execinfo.h>
#include <unistd.h>
#endif

namespace coldgold
{

namespace
{

constexpr int RingLines = 40;     ///< log lines kept
constexpr int LineLength = 220;   ///< their length

char          g_ring[RingLines][LineLength] = {};   ///< the last lines of the log
volatile long g_next = 0;                            ///< how many lines came so far
char          g_marker[160] = "start";               ///< where the game is
char          g_dir[600] = "";                       ///< the data folder
bool          g_inside = false;                      ///< a crash is being written (a second one inside it is ignored)

/** @return the file's name in the data folder */
void pathOf( const char *name, char *out, size_t size )
{
    std::snprintf( out, size, "%s%s%s", g_dir, g_dir[0] ? "/" : "", name );
}

#ifdef _WIN32
/** @return a UTF-8 path as the wide characters Windows wants (a user name with an umlaut is in the data folder's path) */
void widen( const char *utf8, wchar_t *out, int size )
{
    if ( MultiByteToWideChar( CP_UTF8, 0, utf8, -1, out, size ) == 0 ) out[0] = 0;
}
#endif

/** @brief Opens a file for writing (UTF-8 path). */
FILE *openFile( const char *path )
{
#ifdef _WIN32
    wchar_t w[700];
    widen( path, w, 700 );
    return _wfopen( w, L"w" );
#else
    return std::fopen( path, "w" );
#endif
}

/** @brief Renames a file, the target replaced (UTF-8 paths). */
void moveFile( const char *from, const char *to )
{
#ifdef _WIN32
    wchar_t a[700], b[700];
    widen( from, a, 700 );
    widen( to, b, 700 );
    _wremove( b );
    _wrename( a, b );
#else
    std::remove( to );
    std::rename( from, to );
#endif
}

/** @brief The stack, as module and offset, into the file. */
void writeStack( FILE *f )
{
    std::fputs( "stack:\n", f );
#ifdef _WIN32
    void *frames[48];
    const USHORT n = CaptureStackBackTrace( 0, 48, frames, nullptr );
    for ( USHORT i = 0; i < n; ++i )
    {
        HMODULE module = nullptr;
        char    name[260] = "?";
        if ( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                 static_cast<LPCSTR>( frames[i] ), &module ) )
            GetModuleFileNameA( module, name, sizeof name );
        const char *base = std::strrchr( name, '\\' );
        std::fprintf( f, "  %2u  %s+0x%llx\n", static_cast<unsigned>( i ), base ? base + 1 : name,
                      static_cast<unsigned long long>( reinterpret_cast<char *>( frames[i] ) - reinterpret_cast<char *>( module ) ) );
    }
#else
    void     *frames[48];
    const int n = backtrace( frames, 48 );
    std::fflush( f );
    backtrace_symbols_fd( frames, n, fileno( f ) );
#endif
}

/** @brief The file's body. */
void writeBody( FILE *f, const char *reason )
{
#ifdef COLDGOLD_VERSION
    std::fprintf( f, "Cold Gold %s\n", COLDGOLD_VERSION );
#else
    std::fputs( "Cold Gold\n", f );
#endif
    std::fprintf( f, "time: %lld\n", static_cast<long long>( std::time( nullptr ) ) );
    std::fprintf( f, "reason: %s\n", reason );
    std::fprintf( f, "where: %s\n", g_marker );
    std::fputs( "last log lines:\n", f );
    const long total = g_next;
    for ( long i = std::max( 0L, total - RingLines ); i < total; ++i ) std::fprintf( f, "  %s\n", g_ring[i % RingLines] );
    writeStack( f );
}

#ifdef _WIN32
/** @brief The unhandled exception: the log, then the process ends. */
LONG WINAPI unhandled( EXCEPTION_POINTERS *info )
{
    char why[120];
    std::snprintf( why, sizeof why, "unhandled exception 0x%08lX at %p", static_cast<unsigned long>( info->ExceptionRecord->ExceptionCode ),
                   info->ExceptionRecord->ExceptionAddress );
    crashLogWrite( why );
    return EXCEPTION_EXECUTE_HANDLER;
}
#else
/** @brief A fatal signal: the log, then the default action. */
void onSignal( int sig )
{
    char why[64];
    std::snprintf( why, sizeof why, "signal %d", sig );
    crashLogWrite( why );
    std::signal( sig, SIG_DFL );
    std::raise( sig );
}
#endif

/** @brief std::terminate: the log, then abort. */
void onTerminate()
{
    crashLogWrite( "std::terminate" );
    std::abort();
}

}   // namespace

bool crashLogWrite( const char *reason )
{
    if ( g_inside ) return false;
    g_inside = true;
    char file[700], prev[700];
    pathOf( "crash.log", file, sizeof file );
    pathOf( "crash.prev.log", prev, sizeof prev );
    moveFile( file, prev );
    FILE *f = openFile( file );
    if ( f )
    {
        writeBody( f, reason );
        std::fclose( f );
    }
    g_inside = false;
    return f != nullptr;
}

void crashLogInstall( const char *dir )
{
    std::snprintf( g_dir, sizeof g_dir, "%s", dir ? dir : "" );
    std::set_terminate( onTerminate );
#ifdef _WIN32
    SetUnhandledExceptionFilter( unhandled );
#else
    for ( int sig : { SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS } ) std::signal( sig, onSignal );
#endif
}

void crashMarker( const char *what )
{
    std::snprintf( g_marker, sizeof g_marker, "%s", what ? what : "" );
}

void crashTraceCallback( int level, const char *text, va_list args )
{
    static const char *const names[] = { "ALL", "TRACE", "DEBUG", "INFO", "WARNING", "ERROR", "FATAL", "NONE" };
    char                     line[LineLength];
    const int                n = std::snprintf( line, sizeof line, "%s: ", names[level >= 0 && level < 8 ? level : 0] );
    std::vsnprintf( line + n, sizeof line - static_cast<size_t>( n ), text, args );
    std::puts( line );
    std::strncpy( g_ring[g_next % RingLines], line, LineLength - 1 );
    g_ring[g_next % RingLines][LineLength - 1] = 0;
    ++g_next;
    if ( level == 6 )
    {
        crashLogWrite( "fatal error of the graphics library" );
        std::exit( EXIT_FAILURE );
    }
}

}   // namespace coldgold
