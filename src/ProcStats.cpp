/**
 * @file ProcStats.cpp
 * @brief The process's memory and the OpenGL objects alive.
 * @author Rene Weller
 */
#include "ProcStats.h"

#if defined( _WIN32 )
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #define PSAPI_VERSION 2   // GetProcessMemoryInfo from kernel32 (no psapi.lib)
  #include <windows.h>
  #include <psapi.h>
  #define COLDGOLD_GLCALL __stdcall
#else
  #include <fstream>
  #include <sstream>
  #include <string>
  #define COLDGOLD_GLCALL
#endif

/** @brief GLFW's loader of OpenGL functions (inside raylib). */
extern "C" void ( *glfwGetProcAddress( const char *name ) )( void );

namespace coldgold
{

MemoryS processMemory()
{
    MemoryS m;
#if defined( _WIN32 )
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    pmc.cb = sizeof( pmc );
    if ( GetProcessMemoryInfo( GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>( &pmc ), sizeof( pmc ) ) )
    {
        m.m_workingMb = static_cast<double>( pmc.WorkingSetSize ) / 1048576.0;
        m.m_peakMb = static_cast<double>( pmc.PeakWorkingSetSize ) / 1048576.0;
        m.m_privateMb = static_cast<double>( pmc.PrivateUsage ) / 1048576.0;
    }
#else
    // /proc/self/status: VmRSS (resident), VmHWM (its peak), VmSize (virtual).
    std::ifstream f( "/proc/self/status" );
    std::string   line;
    while ( std::getline( f, line ) )
    {
        std::istringstream s( line );
        std::string        key;
        double             kb = 0.0;
        s >> key >> kb;
        if ( key == "VmRSS:" ) m.m_workingMb = kb / 1024.0;
        if ( key == "VmHWM:" ) m.m_peakMb = kb / 1024.0;
        if ( key == "VmSize:" ) m.m_privateMb = kb / 1024.0;
    }
#endif
    return m;
}

GlCountsS countGlObjects()
{
    using IsFn = unsigned char( COLDGOLD_GLCALL * )( unsigned );
    static IsFn isTexture = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsTexture" ) );
    static IsFn isBuffer = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsBuffer" ) );
    static IsFn isVertexArray = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsVertexArray" ) );
    static IsFn isProgram = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsProgram" ) );
    static IsFn isFramebuffer = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsFramebuffer" ) );
    static IsFn isRenderbuffer = reinterpret_cast<IsFn>( glfwGetProcAddress( "glIsRenderbuffer" ) );
    GlCountsS   c;
    for ( unsigned id = 1; id < 16384; ++id )
    {
        if ( isTexture && isTexture( id ) ) ++c.m_textures;
        if ( isBuffer && isBuffer( id ) ) ++c.m_buffers;
        if ( isVertexArray && isVertexArray( id ) ) ++c.m_vertexArrays;
        if ( isProgram && isProgram( id ) ) ++c.m_programs;
        if ( isFramebuffer && isFramebuffer( id ) ) ++c.m_framebuffers;
        if ( isRenderbuffer && isRenderbuffer( id ) ) ++c.m_renderbuffers;
    }
    return c;
}

}   // namespace coldgold
