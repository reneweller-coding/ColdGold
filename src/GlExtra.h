/**
 * @file GlExtra.h
 * @brief The few OpenGL entry points rlgl does not offer: multisampled render buffers (the smoothed edges), a sized
 *        depth texture (the multisampled depth resolves into it), the winding of front faces and a clip distance
 *        (the mirrored ice), time stamps (the GPU's time per stage), an array texture (the surfaces' detail). Loaded through GLFW, which raylib links, once the
 *        window's context exists; a function the driver lacks stays null and its feature stays off.
 * @author Rene Weller
 */
#pragma once

#include <cstdint>

#if defined( _WIN32 )
  #define COLDGOLD_GLAPI __stdcall
#else
  #define COLDGOLD_GLAPI
#endif

namespace coldgold
{

/** @brief OpenGL's numbers for what the renderer asks of these functions. */
namespace gl
{
constexpr unsigned Renderbuffer = 0x8D41;           ///< GL_RENDERBUFFER
constexpr unsigned MaxSamples = 0x8D57;             ///< GL_MAX_SAMPLES
constexpr unsigned Rgba16f = 0x881A;                ///< GL_RGBA16F
constexpr unsigned Rgba8 = 0x8058;                  ///< GL_RGBA8
constexpr unsigned DepthComponent24 = 0x81A6;       ///< GL_DEPTH_COMPONENT24
constexpr unsigned DepthComponent = 0x1902;         ///< GL_DEPTH_COMPONENT
constexpr unsigned UnsignedInt = 0x1405;            ///< GL_UNSIGNED_INT
constexpr unsigned Texture2d = 0x0DE1;              ///< GL_TEXTURE_2D
constexpr unsigned MinFilter = 0x2801;              ///< GL_TEXTURE_MIN_FILTER
constexpr unsigned MagFilter = 0x2800;              ///< GL_TEXTURE_MAG_FILTER
constexpr unsigned WrapS = 0x2802;                  ///< GL_TEXTURE_WRAP_S
constexpr unsigned WrapT = 0x2803;                  ///< GL_TEXTURE_WRAP_T
constexpr int      Nearest = 0x2600;                ///< GL_NEAREST
constexpr int      ClampToEdge = 0x812F;            ///< GL_CLAMP_TO_EDGE
constexpr unsigned ClipDistance0 = 0x3000;          ///< GL_CLIP_DISTANCE0
constexpr unsigned Cw = 0x0900;                     ///< GL_CW
constexpr unsigned Ccw = 0x0901;                    ///< GL_CCW
constexpr unsigned Timestamp = 0x8E28;              ///< GL_TIMESTAMP
constexpr unsigned QueryResult = 0x8866;            ///< GL_QUERY_RESULT
constexpr unsigned QueryResultAvailable = 0x8867;   ///< GL_QUERY_RESULT_AVAILABLE
constexpr int      ColorBufferBit = 0x4000;         ///< GL_COLOR_BUFFER_BIT
constexpr int      DepthBufferBit = 0x0100;         ///< GL_DEPTH_BUFFER_BIT
constexpr unsigned ReadFramebuffer = 0x8CA8;        ///< GL_READ_FRAMEBUFFER
constexpr unsigned DrawFramebuffer = 0x8CA9;        ///< GL_DRAW_FRAMEBUFFER
constexpr unsigned Framebuffer = 0x8D40;            ///< GL_FRAMEBUFFER
constexpr unsigned Texture2dMultisample = 0x9100;   ///< GL_TEXTURE_2D_MULTISAMPLE
constexpr unsigned DepthAttachment = 0x8D00;        ///< GL_DEPTH_ATTACHMENT
constexpr unsigned Always = 0x0207;                 ///< GL_ALWAYS
constexpr unsigned Lequal = 0x0203;                 ///< GL_LEQUAL
constexpr unsigned PolygonOffsetFill = 0x8037;      ///< GL_POLYGON_OFFSET_FILL
constexpr unsigned Texture2dArray = 0x8C1A;         ///< GL_TEXTURE_2D_ARRAY
constexpr unsigned Rgba = 0x1908;                   ///< GL_RGBA
constexpr unsigned UnsignedByte = 0x1401;           ///< GL_UNSIGNED_BYTE
constexpr int      Linear = 0x2601;                 ///< GL_LINEAR
constexpr int      LinearMipmapLinear = 0x2703;     ///< GL_LINEAR_MIPMAP_LINEAR
constexpr int      Repeat = 0x2901;                 ///< GL_REPEAT
constexpr unsigned MaxAnisotropy = 0x84FE;          ///< GL_TEXTURE_MAX_ANISOTROPY(_EXT)
}   // namespace gl

/** @brief The OpenGL functions beyond rlgl (null where the driver has none). */
struct GlExtraS
{
    void( COLDGOLD_GLAPI *genRenderbuffers )( int, unsigned * ) = nullptr;            ///< glGenRenderbuffers
    void( COLDGOLD_GLAPI *deleteRenderbuffers )( int, const unsigned * ) = nullptr;   ///< glDeleteRenderbuffers
    void( COLDGOLD_GLAPI *bindRenderbuffer )( unsigned, unsigned ) = nullptr;         ///< glBindRenderbuffer
    void( COLDGOLD_GLAPI *renderbufferStorageMultisample )( unsigned, int, unsigned, int, int ) = nullptr;   ///< ...
    void( COLDGOLD_GLAPI *getIntegerv )( unsigned, int * ) = nullptr;      ///< glGetIntegerv
    void( COLDGOLD_GLAPI *enable )( unsigned ) = nullptr;                  ///< glEnable
    void( COLDGOLD_GLAPI *disable )( unsigned ) = nullptr;                 ///< glDisable
    void( COLDGOLD_GLAPI *frontFace )( unsigned ) = nullptr;               ///< glFrontFace
    void( COLDGOLD_GLAPI *genTextures )( int, unsigned * ) = nullptr;      ///< glGenTextures
    void( COLDGOLD_GLAPI *bindTexture )( unsigned, unsigned ) = nullptr;   ///< glBindTexture
    void( COLDGOLD_GLAPI *texImage2D )( unsigned, int, int, int, int, int, unsigned, unsigned,
                                        const void * ) = nullptr;                              ///< ...
    void( COLDGOLD_GLAPI *texParameteri )( unsigned, unsigned, int ) = nullptr;                ///< glTexParameteri
    void( COLDGOLD_GLAPI *genQueries )( int, unsigned * ) = nullptr;                           ///< glGenQueries
    void( COLDGOLD_GLAPI *deleteQueries )( int, const unsigned * ) = nullptr;                  ///< glDeleteQueries
    void( COLDGOLD_GLAPI *queryCounter )( unsigned, unsigned ) = nullptr;                      ///< glQueryCounter
    void( COLDGOLD_GLAPI *getQueryObjectiv )( unsigned, unsigned, int * ) = nullptr;           ///< glGetQueryObjectiv
    void( COLDGOLD_GLAPI *getQueryObjectui64v )( unsigned, unsigned, uint64_t * ) = nullptr;   ///< ...
    unsigned( COLDGOLD_GLAPI *getError )() = nullptr;                                          ///< glGetError
    void( COLDGOLD_GLAPI *texImage2DMultisample )( unsigned, int, unsigned, int, int,
                                                   unsigned char ) = nullptr;                                ///< ...
    void( COLDGOLD_GLAPI *framebufferTexture2D )( unsigned, unsigned, unsigned, unsigned, int ) = nullptr;   ///< ...
    void( COLDGOLD_GLAPI *colorMask )( unsigned char, unsigned char, unsigned char,
                                       unsigned char ) = nullptr;   ///< ...
    void( COLDGOLD_GLAPI *depthFunc )( unsigned ) = nullptr;
    void( COLDGOLD_GLAPI *polygonOffset )( float, float ) = nullptr;   ///< glDepthFunc
    void( COLDGOLD_GLAPI *texImage3D )( unsigned, int, int, int, int, int, int, unsigned, unsigned,
                                        const void * ) = nullptr;                ///< glTexImage3D
    void( COLDGOLD_GLAPI *generateMipmap )( unsigned ) = nullptr;                ///< glGenerateMipmap
    void( COLDGOLD_GLAPI *deleteTextures )( int, const unsigned * ) = nullptr;   ///< glDeleteTextures

    /** @return the multisampled targets can be made */
    bool multisample() const
    {
        return genRenderbuffers && deleteRenderbuffers && bindRenderbuffer && renderbufferStorageMultisample &&
               getIntegerv && getError && texImage2DMultisample && framebufferTexture2D && colorMask && depthFunc &&
               polygonOffset && enable && disable && depthTextures();
    }
    /** @return depth textures of a chosen size can be made */
    bool depthTextures() const { return genTextures && bindTexture && texImage2D && texParameteri; }
    /** @return the mirror pass can turn the winding round and clip below the ice */
    bool mirror() const { return enable && disable && frontFace; }
    /** @return array textures can be made */
    bool arrays() const
    {
        return genTextures && bindTexture && texParameteri && texImage3D && generateMipmap && deleteTextures;
    }
    /** @return the time stamps work */
    bool timers() const
    {
        return genQueries && deleteQueries && queryCounter && getQueryObjectiv && getQueryObjectui64v;
    }
};

/**
 * @brief The functions, loaded on the first call.
 * @pre the window (and its OpenGL context) exists
 * @return them
 */
const GlExtraS &glExtra();

}   // namespace coldgold
