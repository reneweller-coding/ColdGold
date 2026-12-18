/**
 * @file RendererTargets.cpp
 * @brief The renderer's render targets: the shadow maps and the frame's targets at the quality's sizes, the
 *        multisampled frame and its resolve, every program drawn once at the start.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "GlExtra.h"

#include <rlgl.h>

#include <algorithm>

namespace coldgold
{

namespace
{

/**
 * @brief A depth map seen from the sun (a shadow map).
 * @param[in,out] map   the map, remade (its depth id 0: failed)
 * @param[in]     size  its width and height
 */
void loadDepthMap( RenderTexture2D &map, int size )
{
    if ( map.id > 0 )
    {
        rlUnloadTexture( map.depth.id );
        rlUnloadFramebuffer( map.id );
        map = {};
    }
    map.id = rlLoadFramebuffer();
    map.texture.width = map.texture.height = size;
    bool ok = map.id > 0;
    if ( ok )
    {
        rlEnableFramebuffer( map.id );
        map.depth.id = rlLoadTextureDepth( size, size, false );
        map.depth.width = map.depth.height = size;
        map.depth.format = 19;
        map.depth.mipmaps = 1;
        rlFramebufferAttach( map.id, map.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0 );
        ok = rlFramebufferComplete( map.id );
        rlDisableFramebuffer();
    }
    if ( !ok ) map.depth.id = 0;
}

}   // namespace

void Renderer::makeShadowMap( int size )
{
    loadDepthMap( m_shadowMap, size );
    m_shadowRes = size;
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
    // The wide cascade, coarser: high 1024 over 600 m, drawn every fourth frame; medium 512 over 440 m, every sixth.
    if ( level > 0 && m_farMap.texture.width != size / 2 ) loadDepthMap( m_farMap, size / 2 );
    m_farRadius = level >= 2 ? 300.0f : 220.0f;
    m_farEvery = level >= 2 ? 4 : 6;
    m_farValid = false;
    m_postOn = level > 0;
    m_quality = std::clamp( level, 0, 2 );
    m_msWanted = level >= 2 ? 4 : level == 1 ? 2 : 0;
    // Medium is the battery tier: the frame is drawn at nine tenths of the screen's size and stretched by the composite
    // (the post-processing's finishing pass runs at the screen's size; the HUD is drawn over it sharp) and without
    // multisampling (the composite's edge smoothing remains). On the Steam Deck that is 36-42 % less GPU time than high.
    m_scale = level == 1 ? 0.9f : 1.0f;
    if ( level == 1 ) m_msWanted = 0;
    // The trees: high shows their shapes to 42 m, medium to 28 m, low to 21 m; beyond, their pictures (baked from the
    // same shapes, they hardly differ there; the shapes' layered cards cost several times a picture's pixels).
    m_treeBand = level >= 2 ? Vector2{ 34.0f, 42.0f } : level == 1 ? Vector2{ 22.0f, 28.0f } : Vector2{ 16.0f, 21.0f };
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

}   // namespace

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

void Renderer::warmUp()
{
    RenderTexture2D t = loadTarget( 8, 8, true, true );
    if ( t.id == 0 ) return;
    rlDrawRenderBatchActive();
    BeginTextureMode( t );
    ClearBackground( BLACK );
    // The post-processing's programs over a plain texture (not the target itself).
    const Texture2D plain = { rlGetTextureIdDefault(), 1, 1, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    for ( Shader *s : { &m_down, &m_bright, &m_blur, &m_composite, &m_ao, &m_aoBlur, &m_shaft, &m_air, &m_depthResolve } )
    {
        BeginShaderMode( *s );
        DrawTexturePro( plain, { 0, 0, 1, 1 }, { 0, 0, 8, 8 }, { 0, 0 }, 0.0f, WHITE );
        EndShaderMode();
    }
    // The scenery's, the figures' and the sky's: a sphere in front of a camera.
    Camera3D cam = {};
    cam.position = { 0.0f, 0.0f, -3.0f };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 60.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D( cam );
    Material skin = m_litMat;
    skin.shader = m_skin;
    DrawMesh( m_dome, m_skyMat, MatrixIdentity() );
    DrawMesh( m_dome, m_litMat, MatrixIdentity() );
    DrawMesh( m_dome, skin, MatrixIdentity() );
    EndMode3D();
    EndTextureMode();
    // The depth programs into the shadow map's format.
    if ( m_shadowMap.id > 0 )
    {
        BeginTextureMode( m_shadowMap );
        BeginMode3D( cam );
        Material depthSkin = m_depthMat;
        depthSkin.shader = m_depthSkin;
        DrawMesh( m_dome, m_depthMat, MatrixIdentity() );
        DrawMesh( m_dome, depthSkin, MatrixIdentity() );
        EndMode3D();
        EndTextureMode();
    }
    rlUnloadTexture( t.depth.id );
    rlUnloadTexture( t.texture.id );
    rlUnloadFramebuffer( t.id );
}

void Renderer::ensureTargets()
{
    const int w = std::max( static_cast<int>( GetRenderWidth() * m_scale + 0.5f ), 16 ),
              h = std::max( static_cast<int>( GetRenderHeight() * m_scale + 0.5f ), 16 );
    if ( w == m_rtW && h == m_rtH && m_scene.id > 0 )
    {
        if ( m_msMade != m_msWanted ) makeMultisample( w, h );
        return;
    }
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
    // The picture kept over a cut, made now: the first cut would otherwise wait for it.
    if ( m_held.id > 0 ) UnloadRenderTexture( m_held );
    m_held = LoadRenderTexture( w, h );
    SetTextureFilter( m_held.texture, TEXTURE_FILTER_BILINEAR );
    m_rtW = w;
    m_rtH = h;
    makeMultisample( w, h );
}

void Renderer::freeMultisample()
{
    if ( m_ms.id > 0 )
    {
        rlUnloadFramebuffer( m_ms.id );   // and the depth texture attached to it
        glExtra().deleteRenderbuffers( 1, &m_msColor );
    }
    m_ms = {};
    m_msColor = 0;
    m_msSamples = 0;
}

void Renderer::makeMultisample( int w, int h )
{
    // Smoothed edges where the picture is thinnest (ski poles, steering ropes, railings, skis, gate poles): the frame
    // drawn with several samples a pixel into render buffers of the frame's own formats, resolved into its texture and
    // depth before the post-processing (the depth of field, the occlusion and the shafts read that depth). Where the
    // driver cannot (no such buffers, too few samples, the resolve refused), the frame goes straight into its texture
    // as before, smoothed by FXAA alone.
    freeMultisample();
    m_msMade = m_msWanted;
    const GlExtraS &g = glExtra();
    if ( m_msWanted < 2 || !m_hdr || m_scene.id == 0 || !g.multisample() ) return;
    int most = 0;
    g.getIntegerv( gl::MaxSamples, &most );
    const int samples = std::min( m_msWanted, most );
    if ( samples < 2 ) return;
    while ( g.getError() != 0 ) {}
    // The colour in a render buffer (blitted into the frame's texture), the depth in a multisampled texture (its
    // first samples drawn into the frame's depth by DepthResolveFs).
    g.genRenderbuffers( 1, &m_msColor );
    g.bindRenderbuffer( gl::Renderbuffer, m_msColor );
    g.renderbufferStorageMultisample( gl::Renderbuffer, samples, gl::Rgba16f, w, h );
    g.bindRenderbuffer( gl::Renderbuffer, 0 );
    g.genTextures( 1, &m_ms.depth.id );
    g.bindTexture( gl::Texture2dMultisample, m_ms.depth.id );
    g.texImage2DMultisample( gl::Texture2dMultisample, samples, gl::DepthComponent24, w, h, 1 );
    g.bindTexture( gl::Texture2dMultisample, 0 );
    m_ms.id = rlLoadFramebuffer();
    m_ms.texture.width = m_ms.depth.width = w;
    m_ms.texture.height = m_ms.depth.height = h;
    bool ok = m_ms.id > 0 && g.getError() == 0;
    if ( ok )
    {
        rlFramebufferAttach( m_ms.id, m_msColor, RL_ATTACHMENT_COLOR_CHANNEL0, RL_ATTACHMENT_RENDERBUFFER, 0 );
        rlEnableFramebuffer( m_ms.id );
        g.framebufferTexture2D( gl::Framebuffer, gl::DepthAttachment, gl::Texture2dMultisample, m_ms.depth.id, 0 );
        ok = rlFramebufferComplete( m_ms.id ) && g.getError() == 0;
    }
    if ( ok )
    {
        // One resolve to try: a driver that will not do it says so now, not with a black frame.
        rlViewport( 0, 0, w, h );
        resolveMultisample();
        rlDisableDepthTest();
        ok = g.getError() == 0;
    }
    rlDisableFramebuffer();
    rlViewport( 0, 0, GetRenderWidth(), GetRenderHeight() );
    if ( !ok )
    {
        TraceLog( LOG_WARNING, "RENDERER: no multisampling (%d samples refused), FXAA only", samples );
        if ( m_ms.id == 0 && m_ms.depth.id > 0 ) rlUnloadTexture( m_ms.depth.id );
        freeMultisample();
        return;
    }
    m_msSamples = samples;
    TraceLog( LOG_INFO, "RENDERER: multisampling with %d samples", samples );
}

void Renderer::resolveMultisample()
{
    const GlExtraS &g = glExtra();
    const int       w = m_ms.texture.width, h = m_ms.texture.height;
    // The colour: averaged by a blit.
    rlBindFramebuffer( RL_READ_FRAMEBUFFER, m_ms.id );
    rlBindFramebuffer( RL_DRAW_FRAMEBUFFER, m_scene.id );
    rlBlitFramebuffer( 0, 0, w, h, 0, 0, w, h, gl::ColorBufferBit );
    rlBindFramebuffer( gl::Framebuffer, m_scene.id );
    // The depth: each pixel's first sample, written by a quad over the whole frame (the matrices put aside for it,
    // its corners given in clip space) that always passes the depth test and leaves the colour as it is.
    rlDrawRenderBatchActive();
    const Matrix view = rlGetMatrixModelview(), projection = rlGetMatrixProjection();
    rlSetMatrixModelview( MatrixIdentity() );
    rlSetMatrixProjection( MatrixIdentity() );
    rlEnableDepthTest();
    rlEnableDepthMask();
    g.depthFunc( gl::Always );
    g.colorMask( 0, 0, 0, 0 );
    rlActiveTextureSlot( 12 );
    g.bindTexture( gl::Texture2dMultisample, m_ms.depth.id );
    rlActiveTextureSlot( 0 );
    BeginShaderMode( m_depthResolve );
    rlBegin( RL_QUADS );
    rlColor4ub( 255, 255, 255, 255 );
    rlVertex3f( -1.0f, -1.0f, 0.0f );
    rlVertex3f( 1.0f, -1.0f, 0.0f );
    rlVertex3f( 1.0f, 1.0f, 0.0f );
    rlVertex3f( -1.0f, 1.0f, 0.0f );
    rlEnd();
    rlDrawRenderBatchActive();
    EndShaderMode();
    rlActiveTextureSlot( 12 );
    g.bindTexture( gl::Texture2dMultisample, 0 );
    rlActiveTextureSlot( 0 );
    g.colorMask( 1, 1, 1, 1 );
    g.depthFunc( gl::Lequal );
    rlSetMatrixModelview( view );
    rlSetMatrixProjection( projection );
}

}   // namespace coldgold
