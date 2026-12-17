/**
 * @file ProcStats.h
 * @brief What the program holds: the process's memory (working set on Windows, resident set on Linux) and the number of
 *        OpenGL objects alive (textures, buffers, vertex arrays, programs, frame and render buffers). The soak test
 *        (`--soak`) logs them per discipline to find what is not given back.
 * @author Rene Weller
 */
#pragma once

namespace coldgold
{

/** @brief The process's memory (megabytes; 0 where the system does not say). */
struct MemoryS
{
    double m_workingMb = 0.0;   ///< the working set / resident set now
    double m_peakMb = 0.0;      ///< its peak
    double m_privateMb = 0.0;   ///< committed private memory (Windows) / virtual size (Linux)
};

/** @brief The OpenGL objects alive. */
struct GlCountsS
{
    int m_textures = 0;       ///< textures
    int m_buffers = 0;        ///< vertex and index buffers
    int m_vertexArrays = 0;   ///< vertex arrays (one per mesh)
    int m_programs = 0;       ///< shader programs
    int m_framebuffers = 0;   ///< frame buffers
    int m_renderbuffers = 0;  ///< render buffers
};

/** @return the process's memory now */
MemoryS processMemory();

/**
 * @brief Counts the OpenGL objects by asking the driver which of the numbers 1 .. 16383 are alive (a few milliseconds:
 *        not every frame). Needs the window's context.
 * @return the counts (all 0 when the driver's functions are missing)
 */
GlCountsS countGlObjects();

}   // namespace coldgold
