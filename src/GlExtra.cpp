/**
 * @file GlExtra.cpp
 * @brief Loads the OpenGL entry points rlgl leaves out through GLFW's loader (raylib links GLFW).
 * @author Rene Weller
 */
#include "GlExtra.h"

/** @brief GLFW's loader of OpenGL functions (inside raylib; on Windows it falls back to opengl32.dll's own). */
extern "C" void ( *glfwGetProcAddress( const char *name ) )( void );

namespace coldgold
{

namespace
{

/**
 * @brief Looks one function up.
 * @param[out] fn    where it goes (null when the driver lacks it)
 * @param[in]  name  its OpenGL name
 */
template <typename F>
void load( F &fn, const char *name )
{
    fn = reinterpret_cast<F>( glfwGetProcAddress( name ) );
}

}   // namespace

const GlExtraS &glExtra()
{
    static GlExtraS gl;
    static bool     loaded = false;
    if ( loaded ) return gl;
    loaded = true;
    load( gl.genRenderbuffers, "glGenRenderbuffers" );
    load( gl.deleteRenderbuffers, "glDeleteRenderbuffers" );
    load( gl.bindRenderbuffer, "glBindRenderbuffer" );
    load( gl.renderbufferStorageMultisample, "glRenderbufferStorageMultisample" );
    load( gl.getIntegerv, "glGetIntegerv" );
    load( gl.enable, "glEnable" );
    load( gl.disable, "glDisable" );
    load( gl.frontFace, "glFrontFace" );
    load( gl.genTextures, "glGenTextures" );
    load( gl.bindTexture, "glBindTexture" );
    load( gl.texImage2D, "glTexImage2D" );
    load( gl.texParameteri, "glTexParameteri" );
    load( gl.genQueries, "glGenQueries" );
    load( gl.deleteQueries, "glDeleteQueries" );
    load( gl.queryCounter, "glQueryCounter" );
    load( gl.getQueryObjectiv, "glGetQueryObjectiv" );
    load( gl.getQueryObjectui64v, "glGetQueryObjectui64v" );
    load( gl.getError, "glGetError" );
    load( gl.texImage2DMultisample, "glTexImage2DMultisample" );
    load( gl.framebufferTexture2D, "glFramebufferTexture2D" );
    load( gl.colorMask, "glColorMask" );
    load( gl.depthFunc, "glDepthFunc" );
    load( gl.polygonOffset, "glPolygonOffset" );
    load( gl.texImage3D, "glTexImage3D" );
    load( gl.generateMipmap, "glGenerateMipmap" );
    load( gl.deleteTextures, "glDeleteTextures" );
    return gl;
}

}   // namespace coldgold
