/**
 * @file Renderer.cpp
 * @brief Shaders and per-frame light.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "GlExtra.h"
#include "Lang.h"
#include "Shaders.h"
#include "Ui.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace coldgold
{

namespace
{

/**
 * @brief A colour as a vector 0..1.
 * @param[in] c  the colour
 * @return rgb
 */
Vector3 rgb( Color c )
{
    return { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
}

/**
 * @brief The GPU's time per stage of the frame, for measuring the graphics' cost (only with the environment variable
 *        COLDGOLD_GPU_TIMES set): a time stamp after each stage, read a few frames later so nothing waits for them,
 *        the means printed when the renderer shuts down.
 */
struct GpuTimesS
{
    static constexpr int Frames = 4;             ///< frames in flight (their stamps are read this many frames late)
    static constexpr int Marks = 24;             ///< stamps a frame at most
    unsigned    m_ids[Frames][Marks] = {};       ///< the queries
    const char *m_names[Frames][Marks] = {};     ///< the stage each stamp ends (null: the frame's start)
    int         m_count[Frames] = {};            ///< stamps made in that frame
    int         m_slot = 0;                      ///< the frame being recorded
    bool        m_on = false;                    ///< measuring
    bool        m_started = false;               ///< this frame has its first stamp
    long        m_frames = 0;                    ///< frames read
    std::vector<std::pair<std::string, double>> m_sum;   ///< milliseconds per stage, summed, in the order first seen
};

GpuTimesS g_gpu;   ///< the measurement

/** @brief Starts measuring if asked for (COLDGOLD_GPU_TIMES) and the driver has time stamps. */
void gpuInit()
{
    if ( !std::getenv( "COLDGOLD_GPU_TIMES" ) || !glExtra().timers() ) return;
    for ( auto &frame : g_gpu.m_ids ) glExtra().genQueries( GpuTimesS::Marks, frame );
    g_gpu.m_on = true;
}

/**
 * @brief A time stamp: the stage named has ended (the first of a frame marks its start).
 * @param[in] stage  the stage's name (null: the frame's start)
 */
void gpuStamp( const char *stage )
{
    int &n = g_gpu.m_count[g_gpu.m_slot];
    if ( n >= GpuTimesS::Marks ) return;
    rlDrawRenderBatchActive();
    glExtra().queryCounter( g_gpu.m_ids[g_gpu.m_slot][n], gl::Timestamp );
    g_gpu.m_names[g_gpu.m_slot][n] = stage;
    ++n;
}

/** @brief The frame's drawing begins (once a frame; later calls do nothing). */
void gpuStart()
{
    if ( !g_gpu.m_on || g_gpu.m_started ) return;
    g_gpu.m_started = true;
    gpuStamp( nullptr );
}

/**
 * @brief A stage has ended.
 * @param[in] stage  its name
 */
void gpuMark( const char *stage )
{
    if ( !g_gpu.m_on || !g_gpu.m_started ) return;
    gpuStamp( stage );
}

/** @brief The frame has ended: the next slot, whose stamps (made a few frames ago) are read now if they are ready. */
void gpuEnd()
{
    if ( !g_gpu.m_on || !g_gpu.m_started ) return;
    g_gpu.m_started = false;
    g_gpu.m_slot = ( g_gpu.m_slot + 1 ) % GpuTimesS::Frames;
    int &n = g_gpu.m_count[g_gpu.m_slot];
    if ( n < 2 )
    {
        n = 0;
        return;
    }
    int ready = 0;
    glExtra().getQueryObjectiv( g_gpu.m_ids[g_gpu.m_slot][n - 1], gl::QueryResultAvailable, &ready );
    if ( ready )
    {
        uint64_t prev = 0;
        for ( int k = 0; k < n; ++k )
        {
            uint64_t t = 0;
            glExtra().getQueryObjectui64v( g_gpu.m_ids[g_gpu.m_slot][k], gl::QueryResult, &t );
            if ( k > 0 )
            {
                const std::string name = g_gpu.m_names[g_gpu.m_slot][k];
                auto              it = std::find_if( g_gpu.m_sum.begin(), g_gpu.m_sum.end(),
                                                     [&]( const auto &s ) { return s.first == name; } );
                if ( it == g_gpu.m_sum.end() ) it = g_gpu.m_sum.insert( g_gpu.m_sum.end(), { name, 0.0 } );
                it->second += static_cast<double>( t - prev ) * 1e-6;
            }
            prev = t;
        }
        ++g_gpu.m_frames;
    }
    n = 0;
}

/** @brief The means per stage, printed (one line, like the --bench line), and the queries freed. */
void gpuPrint()
{
    if ( !g_gpu.m_on ) return;
    if ( g_gpu.m_frames > 0 )
    {
        double total = 0.0;
        std::printf( "GPU frames=%ld", g_gpu.m_frames );
        for ( const auto &s : g_gpu.m_sum )
        {
            std::printf( " %s=%.3fms", s.first.c_str(), s.second / g_gpu.m_frames );
            total += s.second;
        }
        std::printf( " total=%.3fms\n", total / g_gpu.m_frames );
        std::fflush( stdout );
    }
    for ( auto &frame : g_gpu.m_ids ) glExtra().deleteQueries( GpuTimesS::Marks, frame );
    g_gpu = {};
}

/**
 * @brief Draws a texture over the whole of the current target (in the frame's orientation: the uv of every target
 *        of the post-processing are the same place on the screen).
 * @param[in] tex  the texture (texture0)
 * @param[in] w    the target's width
 * @param[in] h    the target's height
 */
void fullScreen( const Texture2D &tex, float w, float h )
{
    const float tw = static_cast<float>( tex.width ), th = static_cast<float>( tex.height );
    DrawTexturePro( tex, { 0, 0, tw, -th }, { 0, 0, w, h }, { 0, 0 }, 0.0f, WHITE );
}

}   // namespace

LightS lightPreset( int kind )
{
    LightS l;
    switch ( kind )
    {
    case 1:   // sunset: a low warm sun ahead, a pink horizon
        l.m_sunDir = { 0.55f, 0.17f, 0.55f };
        l.m_sunColor = { 1.08f, 0.82f, 0.62f };
        l.m_skyAmbient = { 0.44f, 0.47f, 0.62f };
        l.m_groundAmbient = { 0.44f, 0.42f, 0.46f };
        l.m_fogColor = { 0.80f, 0.66f, 0.62f };
        l.m_fogDensity = 0.00036f;
        l.m_zenith = { 0.16f, 0.22f, 0.50f };
        l.m_horizon = { 1.00f, 0.60f, 0.42f };
        l.m_clouds = 0.3f;
        l.m_shadow = 0.8f;
        l.m_wind = 0.2f;
        l.m_bank = 0.010f;   // evening mist in the valley
        break;
    case 2:   // night: floodlights from high above, a dark valley around the lit arena, stars
        l.m_sunDir = { 0.12f, 0.92f, 0.30f };
        l.m_sunColor = { 0.92f, 0.92f, 0.98f };
        l.m_skyAmbient = { 0.30f, 0.32f, 0.42f };
        l.m_groundAmbient = { 0.30f, 0.30f, 0.36f };
        l.m_fogColor = { 0.04f, 0.06f, 0.11f };
        l.m_fogDensity = 0.0009f;
        l.m_zenith = { 0.01f, 0.02f, 0.06f };
        l.m_horizon = { 0.05f, 0.08f, 0.16f };
        l.m_night = 1.0f;
        l.m_clouds = 0.0f;
        l.m_snow = 1.4f;
        l.m_shadow = 0.75f;
        break;
    case 3:   // overcast: no sun to speak of, a white sky, snow falling
        l.m_sunDir = { 0.2f, 0.8f, 0.3f };
        l.m_sunColor = { 0.34f, 0.35f, 0.37f };
        l.m_skyAmbient = { 0.84f, 0.86f, 0.90f };
        l.m_groundAmbient = { 0.62f, 0.63f, 0.67f };
        l.m_fogColor = { 0.74f, 0.76f, 0.80f };
        l.m_fogDensity = 0.0011f;
        l.m_zenith = { 0.62f, 0.65f, 0.70f };
        l.m_horizon = { 0.78f, 0.80f, 0.84f };
        l.m_clouds = 1.0f;
        l.m_snow = 3.0f;
        l.m_shadow = 0.35f;
        l.m_wind = 0.75f;
        l.m_bank = 0.005f;
        break;
    case 4:   // changing: sun between big clouds, their shadows drifting over the snow, a gusty wind
        l.m_sunColor = { 0.98f, 0.93f, 0.84f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.55f;
        l.m_cloudShadow = 0.6f;
        l.m_wind = 0.7f;
        l.m_snow = 0.35f;
        break;
    case 5:   // fog in the valley: sun above a white sea lying round the outrun, hardly a breath of wind
        l.m_fogColor = { 0.82f, 0.85f, 0.91f };
        l.m_horizon = { 0.80f, 0.85f, 0.93f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.1f;
        l.m_bank = 0.035f;
        l.m_wind = 0.12f;
        l.m_snow = 0.0f;
        break;
    default: break;
    }
    return l;
}

int eventWeather( int own, unsigned seed )
{
    if ( seed == 0 || own == W_NIGHT ) return own;   // a floodlit night stays one (and no night where no lamps are)
    uint32_t h = seed * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    if ( h % 100u < 40u ) return own;
    static constexpr int Others[6] = { W_DAY, W_CHANGING, W_SNOW, W_FOG, W_SUNSET, W_CHANGING };
    return Others[( h >> 8 ) % 6u];
}

const char *weatherName( int kind )
{
    switch ( kind )
    {
    case W_SUNSET: return L( "Abendsonne", "evening sun" );
    case W_NIGHT: return L( "Flutlicht", "floodlights" );
    case W_SNOW: return L( "Schneefall", "snowfall" );
    case W_CHANGING: return L( "wechselhaft", "sun and clouds" );
    case W_FOG: return L( "Nebel im Tal", "valley fog" );
    default: return L( "sonnig", "sunny" );
    }
}

void Renderer::init()
{
    m_lit = LoadShaderFromMemory( LitVs, LitFs );
    m_skin = LoadShaderFromMemory( SkinVs, LitFs );
    m_sky = LoadShaderFromMemory( SkyVs, SkyFs );
    m_skin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_skin, "boneMatrices" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_skin, "vertexBoneIds" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_skin, "vertexBoneWeights" );
    m_litMode = GetShaderLocation( m_lit, "mode" );
    m_skinMode = GetShaderLocation( m_skin, "mode" );
    m_litMat = LoadMaterialDefault();
    m_litMat.shader = m_lit;
    m_skyMat = LoadMaterialDefault();
    m_skyMat.shader = m_sky;
    m_dome = GenMeshSphere( 1.0f, 24, 32 );
    const int body = static_cast<int>( SurfaceE::BODY );
    SetShaderValue( m_skin, m_skinMode, &body, SHADER_UNIFORM_INT );
    setShadow( { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1 }, 0.0f );
    setMarks( 0, 0, 0, 0 );
    setCrowd( 0.0f );
    setSuit( { 30, 90, 200, 255 }, { 240, 240, 245, 255 }, { 20, 40, 110, 255 } );
    setLampLevel( 1.0f );
    setSnowExposure( 1.0f );

    // The shadow pass: the lit programs' vertex stages with a depth-only fragment stage; the map a depth texture.
    m_depth = LoadShaderFromMemory( LitVs, DepthFs );
    m_depthSkin = LoadShaderFromMemory( SkinVs, DepthFs );
    m_depthSkin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_depthSkin, "boneMatrices" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneIds" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneWeights" );
    m_depthMode = GetShaderLocation( m_depth, "mode" );
    m_depthMat = LoadMaterialDefault();
    m_depthMat.shader = m_depth;
    makeShadowMap( m_shadowRes );
    const int slot = 10;
    uniform( "shadowMap", &slot, SHADER_UNIFORM_INT );
    const float off = 0.0f;
    uniform( "shadowOn", &off, SHADER_UNIFORM_FLOAT );

    // The post-processing.
    m_down = LoadShaderFromMemory( nullptr, DownFs );
    m_bright = LoadShaderFromMemory( nullptr, BrightFs );
    m_blur = LoadShaderFromMemory( nullptr, BlurFs );
    m_composite = LoadShaderFromMemory( nullptr, CompositeFs );
    m_ao = LoadShaderFromMemory( nullptr, AoFs );
    m_aoBlur = LoadShaderFromMemory( nullptr, AoBlurFs );
    m_shaft = LoadShaderFromMemory( nullptr, ShaftFs );
    gpuInit();
    m_ready = true;
}

void Renderer::makeShadowMap( int size )
{
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
        m_shadowMap = {};
    }
    m_shadowRes = size;
    m_shadowMap.id = rlLoadFramebuffer();
    m_shadowMap.texture.width = m_shadowMap.texture.height = size;
    bool ok = m_shadowMap.id > 0;
    if ( ok )
    {
        rlEnableFramebuffer( m_shadowMap.id );
        m_shadowMap.depth.id = rlLoadTextureDepth( size, size, false );
        m_shadowMap.depth.width = m_shadowMap.depth.height = size;
        m_shadowMap.depth.format = 19;
        m_shadowMap.depth.mipmaps = 1;
        rlFramebufferAttach( m_shadowMap.id, m_shadowMap.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        ok = rlFramebufferComplete( m_shadowMap.id );
        rlDisableFramebuffer();
    }
    if ( !ok ) m_shadowMap.depth.id = 0;
    const float texel = 1.0f / static_cast<float>( size );
    uniform( "shadowTexel", &texel, SHADER_UNIFORM_FLOAT );
}

void Renderer::setQuality( int level )
{
    // High: shadows from a map of 2048, the glow, the speed's blur, smoothed edges. Medium: a map of 1024 (a little
    // softer, a quarter of the work). Low: none of it, the athlete's own soft shadow as before.
    const int size = level >= 2 ? 2048 : 1024;
    if ( level > 0 && size != m_shadowRes ) makeShadowMap( size );
    m_shadowsOn = level > 0 && m_shadowMap.depth.id > 0;
    m_postOn = level > 0;
    m_quality = std::clamp( level, 0, 2 );
}

void Renderer::setLampLevel( float level )
{
    uniform( "lampLevel", &level, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowExposure( float level )
{
    uniform( "snowExposure", &level, SHADER_UNIFORM_FLOAT );
}

namespace
{

/**
 * @brief A depth texture of 24 bits: unsized, the driver chooses (some as few as 16, too coarse for the ambient
 *        occlusion at a grazing angle; the multisampled depth also resolves only into the same format).
 * @param[in] w  width
 * @param[in] h  height
 * @return the texture (0: failed)
 */
unsigned loadDepthTexture( int w, int h )
{
    const GlExtraS &g = glExtra();
    if ( !g.depthTextures() ) return rlLoadTextureDepth( w, h, false );
    unsigned id = 0;
    g.genTextures( 1, &id );
    g.bindTexture( gl::Texture2d, id );
    const int format = static_cast<int>( gl::DepthComponent24 );
    g.texImage2D( gl::Texture2d, 0, format, w, h, 0, gl::DepthComponent, gl::UnsignedInt, nullptr );
    g.texParameteri( gl::Texture2d, gl::MinFilter, gl::Nearest );
    g.texParameteri( gl::Texture2d, gl::MagFilter, gl::Nearest );
    g.texParameteri( gl::Texture2d, gl::WrapS, gl::ClampToEdge );
    g.texParameteri( gl::Texture2d, gl::WrapT, gl::ClampToEdge );
    g.bindTexture( gl::Texture2d, 0 );
    return id;
}

/**
 * @brief A render target, in half floats where the driver has them (light above white survives till the tone curve).
 * @param[in] w      width
 * @param[in] h      height
 * @param[in] depth  with a depth buffer
 * @param[in] hdr    half floats (else 8 bits a channel)
 * @return the target (id 0: failed)
 */
RenderTexture2D loadTarget( int w, int h, bool depth, bool hdr )
{
    RenderTexture2D t = {};
    t.id = rlLoadFramebuffer();
    if ( t.id == 0 ) return t;
    rlEnableFramebuffer( t.id );
    const int format = hdr ? PIXELFORMAT_UNCOMPRESSED_R16G16B16A16 : PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    t.texture.id = rlLoadTexture( nullptr, w, h, format, 1 );
    t.texture.width = w;
    t.texture.height = h;
    t.texture.format = format;
    t.texture.mipmaps = 1;
    rlFramebufferAttach( t.id, t.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
    if ( depth )
    {
        // A depth texture (not a render buffer): the depth of field and the ambient occlusion read it.
        t.depth.id = loadDepthTexture( w, h );
        t.depth.width = w;
        t.depth.height = h;
        t.depth.format = 19;
        t.depth.mipmaps = 1;
        rlFramebufferAttach( t.id, t.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
    }
    const bool ok = t.texture.id > 0 && rlFramebufferComplete( t.id );
    rlDisableFramebuffer();
    if ( !ok )
    {
        if ( t.texture.id > 0 ) rlUnloadTexture( t.texture.id );
        rlUnloadFramebuffer( t.id );
        return {};
    }
    return t;
}

}   // namespace

void Renderer::ensureTargets()
{
    const int w = std::max( GetRenderWidth(), 16 ), h = std::max( GetRenderHeight(), 16 );
    if ( w == m_rtW && h == m_rtH && m_scene.id > 0 ) return;
    for ( RenderTexture2D *t : { &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    if ( m_lampsRt.id > 0 )
    {
        rlUnloadTexture( m_lampsRt.texture.id );
        rlUnloadFramebuffer( m_lampsRt.id );
        m_lampsRt = {};
    }
    if ( m_scene.id > 0 ) UnloadRenderTexture( m_scene );
    // The frame in half floats: the sun, glints and lamps keep their brightness for the bloom and the tone curve.
    m_scene = loadTarget( w, h, true, true );
    m_hdr = m_scene.id > 0;
    m_depthTex = m_hdr;
    if ( !m_hdr ) m_scene = LoadRenderTexture( w, h );
    // The lamps' target shares the frame's depth: a lamp behind a stand or a tree stays hidden in the glow too.
    m_lampsRt.id = rlLoadFramebuffer();
    if ( m_lampsRt.id > 0 )
    {
        rlEnableFramebuffer( m_lampsRt.id );
        m_lampsRt.texture.id = rlLoadTexture( nullptr, w, h, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1 );
        m_lampsRt.texture.width = w;
        m_lampsRt.texture.height = h;
        m_lampsRt.texture.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
        m_lampsRt.texture.mipmaps = 1;
        m_lampsRt.depth = m_scene.depth;
        rlFramebufferAttach( m_lampsRt.id, m_lampsRt.texture.id, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_TEXTURE2D, 0 );
        rlFramebufferAttach( m_lampsRt.id, m_scene.depth.id, RL_ATTACHMENT_DEPTH,
                             m_depthTex ? RL_ATTACHMENT_TEXTURE2D : RL_ATTACHMENT_RENDERBUFFER, 0 );
        if ( !rlFramebufferComplete( m_lampsRt.id ) )
        {
            rlUnloadTexture( m_lampsRt.texture.id );
            rlUnloadFramebuffer( m_lampsRt.id );
            m_lampsRt = {};
        }
        rlDisableFramebuffer();
    }
    m_glowA = loadTarget( w / 4, h / 4, false, m_hdr );
    m_glowB = loadTarget( w / 4, h / 4, false, m_hdr );
    if ( m_glowA.id == 0 ) m_glowA = LoadRenderTexture( w / 4, h / 4 );
    if ( m_glowB.id == 0 ) m_glowB = LoadRenderTexture( w / 4, h / 4 );
    // The ambient occlusion at half the size: the occlusion and the distance in half floats (none without them).
    m_aoA = m_hdr ? loadTarget( w / 2, h / 2, false, true ) : RenderTexture2D{};
    m_aoB = m_hdr ? loadTarget( w / 2, h / 2, false, true ) : RenderTexture2D{};
    // The sun's shafts at a quarter (they are soft); with the frame's depth only.
    m_shaftA = m_hdr ? loadTarget( w / 4, h / 4, false, true ) : RenderTexture2D{};
    m_shaftB = m_hdr ? loadTarget( w / 4, h / 4, false, true ) : RenderTexture2D{};
    for ( RenderTexture2D *t : { &m_scene, &m_lampsRt, &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB } )
        if ( t->id > 0 ) SetTextureFilter( t->texture, TEXTURE_FILTER_BILINEAR );
    m_rtW = w;
    m_rtH = h;
}

void Renderer::shadowPass( Vector3 focus, float radius, const LightS &light, const std::function<void()> &casters )
{
    if ( !m_shadowsOn || !m_ready ) return;
    gpuStart();
    // The casters move as in the picture: the crowd, the trees in the wind.
    const Vector3 sway = { 0.80f, 0.60f, light.m_wind };
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeSway" ), &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "time" ), &m_time, SHADER_UNIFORM_FLOAT );
    // The sun's camera: orthographic, 400 m away towards the sun, looking at the focus.
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    Camera3D      lc = {};
    lc.target = focus;
    lc.position = focus + sun * 400.0f;
    lc.up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    lc.fovy = radius * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlDrawRenderBatchActive();
    BeginTextureMode( m_shadowMap );
    ClearBackground( WHITE );
    rlSetClipPlanes( 1.0, 800.0 );
    BeginMode3D( lc );
    m_lightVP = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    m_shadowFocus = focus;
    m_shadowRadius = radius;
    m_inShadowPass = true;
    casters();
    rlDrawRenderBatchActive();
    m_inShadowPass = false;
    EndMode3D();
    EndTextureMode();
    m_shadowValid = true;
    gpuMark( "shadow" );
}

void Renderer::occlusion()
{
    // High: twelve looks a pixel, blurred over four pixels each way; medium: six, over two. Both at half the size,
    // from the frame's depth, blurred along the surfaces (not across the edges of what stands in front).
    const float hw = static_cast<float>( m_aoA.texture.width ), hh = static_cast<float>( m_aoA.texture.height );
    const Vector2 texel = { 1.0f / static_cast<float>( m_rtW ), 1.0f / static_cast<float>( m_rtH ) };
    const Vector2 proj = { m_proj.m0, m_proj.m5 };
    const int     samples = m_quality >= 2 ? 12 : 6, taps = m_quality >= 2 ? 4 : 2;
    const float   radius = 1.1f;
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "proj" ), &proj, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "samples" ), &samples, SHADER_UNIFORM_INT );
    SetShaderValue( m_ao, GetShaderLocation( m_ao, "radius" ), &radius, SHADER_UNIFORM_FLOAT );
    BeginTextureMode( m_aoA );
    BeginShaderMode( m_ao );
    fullScreen( m_scene.depth, hw, hh );
    EndShaderMode();
    EndTextureMode();
    SetShaderValue( m_aoBlur, GetShaderLocation( m_aoBlur, "taps" ), &taps, SHADER_UNIFORM_INT );
    for ( int pass = 0; pass < 2; ++pass )
    {
        RenderTexture2D &from = pass == 0 ? m_aoA : m_aoB, &to = pass == 0 ? m_aoB : m_aoA;
        const Vector2    dir = pass == 0 ? Vector2{ 1.0f / hw, 0.0f } : Vector2{ 0.0f, 1.0f / hh };
        SetShaderValue( m_aoBlur, GetShaderLocation( m_aoBlur, "dir" ), &dir, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        BeginShaderMode( m_aoBlur );
        fullScreen( from.texture, hw, hh );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "ao" );
}

const RenderTexture2D &Renderer::sunShafts()
{
    // The sky round the sun smeared towards each pixel over the whole way, then once more over a third of it (that
    // smooths the steps and the noise): high in 24 and 12 looks, medium in 16 and 8.
    const float   qw = static_cast<float>( m_shaftA.texture.width ), qh = static_cast<float>( m_shaftA.texture.height );
    const Vector2 sun = { m_sunFlare.x, m_sunFlare.y };
    const float   aspect = static_cast<float>( m_rtW ) / static_cast<float>( m_rtH );
    const int     locFirst = GetShaderLocation( m_shaft, "first" );
    const int     locSamples = GetShaderLocation( m_shaft, "samples" );
    const int     locReach = GetShaderLocation( m_shaft, "reach" );
    SetShaderValue( m_shaft, GetShaderLocation( m_shaft, "sun" ), &sun, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_shaft, GetShaderLocation( m_shaft, "aspect" ), &aspect, SHADER_UNIFORM_FLOAT );
    for ( int pass = 0; pass < 2; ++pass )
    {
        const int   first = pass == 0 ? 1 : 0;
        const int   samples = m_quality >= 2 ? ( pass == 0 ? 24 : 12 ) : ( pass == 0 ? 16 : 8 );
        const float reach = pass == 0 ? 1.0f : 0.33f;
        SetShaderValue( m_shaft, locFirst, &first, SHADER_UNIFORM_INT );
        SetShaderValue( m_shaft, locSamples, &samples, SHADER_UNIFORM_INT );
        SetShaderValue( m_shaft, locReach, &reach, SHADER_UNIFORM_FLOAT );
        BeginTextureMode( pass == 0 ? m_shaftA : m_shaftB );
        BeginShaderMode( m_shaft );
        if ( pass == 0 ) SetShaderValueTexture( m_shaft, GetShaderLocation( m_shaft, "depthTex" ), m_scene.depth );
        fullScreen( pass == 0 ? m_scene.texture : m_shaftA.texture, qw, qh );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "shafts" );
    return m_shaftB;
}

void Renderer::composite()
{
    // The ambient occlusion (high and medium), from the frame's depth.
    const bool ao = m_quality >= 1 && m_depthTex && m_aoA.id > 0 && m_aoB.id > 0;
    if ( ao ) occlusion();
    // The sun's shafts and the lens's flare, by day when the sun is in or near the view.
    const bool             sunny = m_quality >= 1 && m_depthTex && m_shaftA.id > 0 && m_shaftB.id > 0;
    const bool             shafts = sunny && m_sunFlare.w > 0.01f;
    const RenderTexture2D &shaftRt = shafts ? sunShafts() : m_shaftA;
    // The bloom: the frame's light above white (the sun, glints on snow and ice, highlights; HDR only) and, at night,
    // the lamps drawn again alone (hidden ones hidden) at a quarter, blurred both ways twice, laid over the picture.
    const float w = static_cast<float>( m_rtW ), h = static_cast<float>( m_rtH );
    const float qw = static_cast<float>( m_glowA.texture.width ), qh = static_cast<float>( m_glowA.texture.height );
    const bool  glow = m_glowNow || m_hdr;
    BeginTextureMode( m_glowA );
    ClearBackground( BLACK );
    if ( glow )
    {
        const Vector2 texel = { 1.0f / w, 1.0f / h };
        const float   threshold = 1.25f, brightGain = m_hdr ? 0.55f : 0.0f, lampGain = m_glowNow ? 2.2f : 0.0f;
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "threshold" ), &threshold, SHADER_UNIFORM_FLOAT );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "brightGain" ), &brightGain, SHADER_UNIFORM_FLOAT );
        SetShaderValue( m_bright, GetShaderLocation( m_bright, "lampGain" ), &lampGain, SHADER_UNIFORM_FLOAT );
        BeginShaderMode( m_bright );
        SetShaderValueTexture( m_bright, GetShaderLocation( m_bright, "lamps" ), m_glowNow ? m_lampsRt.texture : m_scene.texture );
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    EndTextureMode();
    for ( int pass = 0; pass < ( glow ? 4 : 0 ); ++pass )
    {
        RenderTexture2D &from = pass % 2 == 0 ? m_glowA : m_glowB, &to = pass % 2 == 0 ? m_glowB : m_glowA;
        const float      reach = pass < 2 ? 1.2f : 2.6f;
        const Vector2    step = pass % 2 == 0 ? Vector2{ reach / qw, 0.0f } : Vector2{ 0.0f, reach / qh };
        SetShaderValue( m_blur, GetShaderLocation( m_blur, "step" ), &step, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( to );
        ClearBackground( BLACK );
        BeginShaderMode( m_blur );
        DrawTexturePro( from.texture, { 0, 0, qw, -qh }, { 0, 0, qw, qh }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
        EndTextureMode();
    }
    gpuMark( "bloom" );
    const Vector2 texel = { 1.0f / w, 1.0f / h };
    const float   strength = glow ? 1.0f : 0.0f;
    const float   tone = m_hdr ? 1.0f : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "toneMap" ), &tone, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "bloomStrength" ), &strength, SHADER_UNIFORM_FLOAT );
    const float blur = m_still ? 0.0f : m_blurAmount;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "blurAmount" ), &blur, SHADER_UNIFORM_FLOAT );
    // The depth of field, when asked for this frame (the replay's long lens, the photo mode).
    const float aperture = m_depthTex ? m_aperture : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "aperture" ), &aperture, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "focusDist" ), &m_focusDist, SHADER_UNIFORM_FLOAT );
    const float aoOn = ao ? 1.0f : 0.0f;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "aoOn" ), &aoOn, SHADER_UNIFORM_FLOAT );
    const Vector4 sunFlare = { m_sunFlare.x, m_sunFlare.y, sunny ? m_sunFlare.z : 0.0f, shafts ? m_sunFlare.w : 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "sunFlare" ), &sunFlare, SHADER_UNIFORM_VEC4 );
    BeginShaderMode( m_composite );
    SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "bloom" ), m_glowA.texture );
    if ( ao ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "aoTex" ), m_aoA.texture );
    if ( shafts ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "shaftTex" ), shaftRt.texture );
    if ( m_depthTex ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "depthTex" ), m_scene.depth );
    DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) },
                    { 0, 0 }, 0.0f, WHITE );
    EndShaderMode();
    gpuMark( "composite" );
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
    gpuPrint();
    if ( m_lampsRt.id > 0 )
    {
        rlUnloadTexture( m_lampsRt.texture.id );
        rlUnloadFramebuffer( m_lampsRt.id );
    }
    for ( RenderTexture2D *t : { &m_scene, &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    if ( m_shadowMap.id > 0 )
    {
        rlUnloadTexture( m_shadowMap.depth.id );
        rlUnloadFramebuffer( m_shadowMap.id );
    }
    for ( Shader *s : { &m_depth, &m_depthSkin, &m_down, &m_bright, &m_blur, &m_composite } ) UnloadShader( *s );
    for ( Shader *s : { &m_ao, &m_aoBlur, &m_shaft } ) UnloadShader( *s );
    UnloadMesh( m_dome );
    UnloadShader( m_lit );
    UnloadShader( m_skin );
    UnloadShader( m_sky );
    m_ready = false;
}

void Renderer::uniform( const char *name, const void *value, int type )
{
    SetShaderValue( m_lit, GetShaderLocation( m_lit, name ), value, type );
    SetShaderValue( m_skin, GetShaderLocation( m_skin, name ), value, type );
}

void Renderer::begin( const Camera3D &camera, const LightS &light, float time )
{
    gpuStart();
    m_night = light.m_night;
    m_fog = light.m_fogColor;
    m_toTarget = m_postOn;
    if ( m_toTarget )
    {
        // The frame goes into a render target first (the glow, the speed's blur, smoothed edges after).
        ensureTargets();
        m_glowNow = m_night > 0.5f && m_lampsRt.id > 0;
        if ( m_glowNow )
        {
            BeginTextureMode( m_lampsRt );
            ClearBackground( BLACK );
            EndTextureMode();
        }
        BeginTextureMode( m_scene );
        ClearBackground( { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                           static_cast<unsigned char>( m_fog.z * 255 ), 255 } );
    }
    // The shadow map of this frame, if one was made.
    const float on = m_shadowValid ? 1.0f : 0.0f;
    uniform( "shadowOn", &on, SHADER_UNIFORM_FLOAT );
    if ( m_shadowValid )
    {
        SetShaderValueMatrix( m_lit, GetShaderLocation( m_lit, "lightVP" ), m_lightVP );
        SetShaderValueMatrix( m_skin, GetShaderLocation( m_skin, "lightVP" ), m_lightVP );
        rlActiveTextureSlot( 10 );
        rlEnableTexture( m_shadowMap.depth.id );
        rlActiveTextureSlot( 0 );
    }
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    m_proj = rlGetMatrixProjection();
    m_camPos = camera.position;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    // The sun on the screen for the shafts and the flare: by day only, weaker the more clouds and haze there are,
    // the shafts while the sun is ahead or beside the view (they stream in from the edge), none when it is behind.
    {
        const Matrix  vp = MatrixMultiply( rlGetMatrixModelview(), m_proj );
        const Vector3 p = camera.position + sun * 1000.0f;
        const float   cx = vp.m0 * p.x + vp.m4 * p.y + vp.m8 * p.z + vp.m12;
        const float   cy = vp.m1 * p.x + vp.m5 * p.y + vp.m9 * p.z + vp.m13;
        const float   cw = vp.m3 * p.x + vp.m7 * p.y + vp.m11 * p.z + vp.m15;
        const Vector3 ahead = Vector3Normalize( camera.target - camera.position );
        const float   clear = std::pow( clampf( 1.0f - light.m_clouds, 0.0f, 1.0f ), 1.5f );
        const float   haze = clampf( 1.0f - ( light.m_fogDensity - 0.0004f ) * 900.0f, 0.35f, 1.0f );
        const float   day = ( 1.0f - light.m_night ) * clear * haze * clampf( sun.y * 6.0f, 0.0f, 1.0f );
        const float   facing = Vector3DotProduct( ahead, sun );
        m_sunFlare = { 0.5f, 0.5f, 0.0f, 0.0f };
        if ( cw > 0.0f && day > 0.0f )
        {
            m_sunFlare.x = cx / cw * 0.5f + 0.5f;
            m_sunFlare.y = cy / cw * 0.5f + 0.5f;
            m_sunFlare.z = 0.15f * day;
            m_sunFlare.w = 0.45f * day * smooth01( ( facing + 0.1f ) / 0.65f );
        }
    }
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    uniform( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
    uniform( "camPos", &camera.position, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
    // The wind: the trees sway, the clouds and their shadows drift, fog banks move slowly through the valley.
    m_time = time;
    const Vector2 windDir = { 0.80f, 0.60f };
    const Vector3 sway = { windDir.x, windDir.y, light.m_wind };
    uniform( "treeSway", &sway, SHADER_UNIFORM_VEC3 );
    const float   drift = time * ( 0.012f + 0.05f * light.m_wind );
    const Vector3 cloudShadow = { windDir.x * drift, windDir.y * drift, light.m_cloudShadow * ( 1.0f - light.m_night ) };
    uniform( "cloudShadow", &cloudShadow, SHADER_UNIFORM_VEC3 );
    const float bank[4] = { m_bankY, m_bankH, m_bankOn ? light.m_bank : 0.0f, time * 0.004f };
    uniform( "fogBank", bank, SHADER_UNIFORM_VEC4 );
    m_bankOn = false;
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "night" ), &light.m_night, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "clouds" ), &light.m_clouds, SHADER_UNIFORM_FLOAT );

    // The sky first, around the camera, behind everything.
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "sunDir" ), &sun, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "zenith" ), &light.m_zenith, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "horizon" ), &light.m_horizon, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "fogColor" ), &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "time" ), &time, SHADER_UNIFORM_FLOAT );
    const Vector2 skyDrift = { 0.80f * time * ( 0.003f + 0.012f * light.m_wind ), 0.60f * time * ( 0.003f + 0.012f * light.m_wind ) };
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "drift" ), &skyDrift, SHADER_UNIFORM_VEC2 );
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome = MatrixMultiply( MatrixScale( 4000.0f, 4000.0f, 4000.0f ),
                                        MatrixTranslate( camera.position.x, camera.position.y, camera.position.z ) );
    DrawMesh( m_dome, m_skyMat, dome );
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

void Renderer::end()
{
    rlEnableBackfaceCulling();
    gpuMark( "scene" );
    if ( m_toTarget && m_glowNow && !m_lampDraws.empty() )
    {
        // The lamps once more, alone, into their own target, tested against the frame's depth.
        rlDrawRenderBatchActive();
        rlEnableFramebuffer( m_lampsRt.id );
        rlDisableDepthMask();
        const int m = static_cast<int>( SurfaceE::GLOW );
        SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
        for ( const LampDrawS &l : m_lampDraws )
        {
            m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = l.m_tint;
            DrawMesh( l.m_mesh, m_litMat, l.m_transform );
        }
        rlDrawRenderBatchActive();
        rlEnableDepthMask();
        rlEnableFramebuffer( m_scene.id );
        gpuMark( "lamps" );
    }
    m_lampDraws.clear();
    EndMode3D();
    if ( m_shadowValid )
    {
        rlActiveTextureSlot( 10 );
        rlDisableTexture();
        rlActiveTextureSlot( 0 );
    }
    if ( m_toTarget )
    {
        EndTextureMode();
        composite();
    }
    m_composited = m_toTarget;
    m_lastBlur = m_blurAmount;
    m_lastAperture = m_aperture;
    m_toTarget = false;
    m_shadowValid = false;
    m_blurAmount = 0.0f;
    m_aperture = 0.0f;
    gpuEnd();
}

void Renderer::recomposite()
{
    if ( !m_composited ) return;
    const float blur = m_blurAmount, aperture = m_aperture;
    m_blurAmount = m_lastBlur;
    m_aperture = m_lastAperture;
    rlDrawRenderBatchActive();
    composite();
    m_blurAmount = blur;
    m_aperture = aperture;
}

void Renderer::setShadow( Vector3 pos, Vector3 axis, Vector2 size, float strength )
{
    // With the shadow map the athlete's own shadow comes from it.
    const Vector3 s = { size.x, size.y, m_shadowsOn ? 0.0f : strength };
    uniform( "shadowPos", &pos, SHADER_UNIFORM_VEC3 );
    uniform( "shadowAxis", &axis, SHADER_UNIFORM_VEC3 );
    uniform( "shadowSize", &s, SHADER_UNIFORM_VEC3 );
}

void Renderer::setLampZone( float x0, float x1, float halfWidth, float falloff )
{
    const float v[4] = { x0, x1, halfWidth, falloff };
    uniform( "lampZone", v, SHADER_UNIFORM_VEC4 );
}

void Renderer::setMarks( float k, float hs, float target, float glow )
{
    const float v[4] = { k, hs, target, glow };
    uniform( "marks", v, SHADER_UNIFORM_VEC4 );
    // The line to beat in the palette's colour of good.
    const Vector3 goal = colorBlind() ? Vector3{ 0.30f, 0.70f, 1.0f } : Vector3{ 0.15f, 1.0f, 0.35f };
    uniform( "goalColor", &goal, SHADER_UNIFORM_VEC3 );
}

void Renderer::setCrowd( float jump )
{
    uniform( "crowdJump", &jump, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSuit( Color a, Color b, Color c )
{
    const Vector3 va = rgb( a ), vb = rgb( b ), vc = rgb( c );
    uniform( "suitA", &va, SHADER_UNIFORM_VEC3 );
    uniform( "suitB", &vb, SHADER_UNIFORM_VEC3 );
    uniform( "suitC", &vc, SHADER_UNIFORM_VEC3 );
}

void Renderer::setGhost( bool on )
{
    if ( on == m_ghost ) return;
    m_ghost = on;
    rlDrawRenderBatchActive();
    if ( on )
        rlDisableDepthMask();
    else
        rlEnableDepthMask();
}

void Renderer::draw( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint )
{
    if ( mesh.vertexCount == 0 ) return;
    if ( m_inShadowPass )
    {
        // Casters only: the ground, the snow, the ice and the lamps' light cast nothing.
        if ( mode == SurfaceE::HILL || mode == SurfaceE::SNOW || mode == SurfaceE::PISTE || mode == SurfaceE::ICE ||
             mode == SurfaceE::SHEET || mode == SurfaceE::GLOW || mode == SurfaceE::GHOST || m_ghost )
            return;
        const int m = static_cast<int>( mode );
        SetShaderValue( m_depth, m_depthMode, &m, SHADER_UNIFORM_INT );
        DrawMesh( mesh, m_depthMat, transform );
        return;
    }
    if ( mode == SurfaceE::GLOW && m_toTarget && m_glowNow && !m_ghost ) m_lampDraws.push_back( { mesh, transform, tint } );
    const int m = static_cast<int>( m_ghost ? SurfaceE::GHOST : mode );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh( mesh, m_litMat, transform );
}

void Renderer::drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                            const Matrix &transform )
{
    Mesh     m = mesh;
    Material mat = material;
    m.boneMatrices = const_cast<Matrix *>( bones );
    m.boneCount = count;
    if ( m_inShadowPass )
    {
        if ( m_ghost ) return;
        mat.shader = m_depthSkin;
        DrawMesh( m, mat, transform );
        return;
    }
    mat.shader = m_skin;
    if ( m_ghost )
    {
        const int ghost = static_cast<int>( SurfaceE::GHOST ), body = static_cast<int>( SurfaceE::BODY );
        SetShaderValue( m_skin, m_skinMode, &ghost, SHADER_UNIFORM_INT );
        DrawMesh( m, mat, transform );
        SetShaderValue( m_skin, m_skinMode, &body, SHADER_UNIFORM_INT );
        return;
    }
    DrawMesh( m, mat, transform );
}

}   // namespace coldgold
