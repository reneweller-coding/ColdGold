/**
 * @file Renderer.cpp
 * @brief The renderer's core: its programs compiled and freed, the uniforms every lit program shares, a frame begun and
 *        ended, the settings of the draws that follow (the athlete's shadow, the hill's lines, the suit, ice, ghosts).
 *        The rest of it lives by concern in RendererDraw.cpp (the meshes and what a pass leaves out),
 *        RendererForest.cpp (the trees), RendererLight.cpp (light, weather, sky, panorama), RendererPasses.cpp (the
 *        shadow maps, the mirrored ice, the TV picture), RendererPost.cpp (the post-processing, the cuts'
 *        transitions), RendererTargets.cpp (the render targets, the quality, multisampling) and RendererGpuTimes.cpp
 *        (the GPU's time per stage).
 * @author Rene Weller
 */
#include "LightBeams.h"
#include "RendererInternal.h"

#include "GlExtra.h"
#include "LoadTimes.h"
#include "MeshBuilder.h"
#include "MotionProbe.h"
#include "Shaders.h"
#include "Ui.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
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
 * @param[in] source  a fragment program
 * @return it with TREES defined (the forests' variant)
 */
std::string withTrees( const char *source )
{
    std::string  s = source;
    const size_t at = s.find( "#version 330" );
    if ( at != std::string::npos ) s.insert( at + 12, "\n#define TREES 1" );
    return s;
}

/**
 * @param[in] source  a fragment program
 * @param[in] test    the test of the windings is on (COLDGOLD_BACKFACES=1)
 * @return it with BACKDEBUG defined when the test is on (what is seen from behind magenta)
 */
std::string withBackTest( const std::string &source, bool test )
{
    std::string  s = source;
    const size_t at = s.find( "#version 330" );
    if ( test && at != std::string::npos ) s.insert( at + 12, "\n#define BACKDEBUG 1" );
    return s;
}

}   // namespace

void Renderer::init()
{
    // COLDGOLD_BACKFACES=1: the test of the windings (nothing culled, what is seen from behind magenta).
    const char *backTest = std::getenv( "COLDGOLD_BACKFACES" );
    m_backDebug = backTest && backTest[0] == '1';
    m_lit = LoadShaderFromMemory( LitVs, withBackTest( LitFs, m_backDebug ).c_str() );
    m_skin = LoadShaderFromMemory( SkinVs, withBackTest( LitFs, m_backDebug ).c_str() );
    // The forests' own lit program: the same with the trees' cut-outs compiled in (see LitFs) and the floodlights summed
    // at the vertices (LitVs).
    m_litTree = LoadShaderFromMemory( withTrees( LitVs ).c_str(), withBackTest( withTrees( LitFs ), m_backDebug ).c_str() );
    m_litTreeMode = GetShaderLocation( m_litTree, "mode" );
    m_sky = LoadShaderFromMemory( SkyVs, SkyFs );
    m_skin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_skin, "boneMatrices" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_skin, "vertexBoneIds" );
    m_skin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_skin, "vertexBoneWeights" );
    m_litMode = GetShaderLocation( m_lit, "mode" );
    m_skinMode = GetShaderLocation( m_skin, "mode" );
    m_skinKnee = GetShaderLocation( m_skin, "kneeY" );
    m_litMat = LoadMaterialDefault();
    m_litMat.shader = m_lit;
    m_skyMat = LoadMaterialDefault();
    m_skyMat.shader = m_sky;
    m_dome = GenMeshSphere( 1.0f, 24, 32 );
    const int body = static_cast<int>( SurfaceE::BODY );
    SetShaderValue( m_skin, m_skinMode, &body, SHADER_UNIFORM_INT );
    setShadow( { 0, 0, 0 }, { 1, 0, 0 }, { 1, 1 }, 0.0f );
    setMarks( 0, 0, 0, 0 );
    setSuit( { 30, 90, 200, 255 }, { 240, 240, 245, 255 }, { 20, 40, 110, 255 } );
    setLampLevel( 1.0f );
    setSnowExposure( 1.0f );
    setSnowWear( 0.35f );
    setSnowBuilt( false );
    setFloods( {} );

    // The shadow pass: the lit programs' vertex stages with a depth-only fragment stage; the map a depth texture.
    m_depth = LoadShaderFromMemory( LitVs, DepthFs );
    m_depthSkin = LoadShaderFromMemory( SkinVs, DepthFs );
    m_depthSkin.locs[SHADER_LOC_BONE_MATRICES] = GetShaderLocation( m_depthSkin, "boneMatrices" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEIDS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneIds" );
    m_depthSkin.locs[SHADER_LOC_VERTEX_BONEWEIGHTS] = GetShaderLocationAttrib( m_depthSkin, "vertexBoneWeights" );
    m_depthMode = GetShaderLocation( m_depth, "mode" );
    m_depthMat = LoadMaterialDefault();
    m_depthMat.shader = m_depth;
    m_depthTree = LoadShaderFromMemory( LitVs, withTrees( DepthFs ).c_str() );
    m_depthTreeMode = GetShaderLocation( m_depthTree, "mode" );
    makeShadowMap( m_shadowRes );
    const int slot = 10, farSlot = 9;
    uniform( "shadowMap", &slot, SHADER_UNIFORM_INT );
    uniform( "shadowMapFar", &farSlot, SHADER_UNIFORM_INT );
    const float off = 0.0f;
    uniform( "shadowOn", &off, SHADER_UNIFORM_FLOAT );
    // The mirrored ice: its picture in slot 11, off until a reflectionPass(); nothing cut away.
    const int     mirrorSlot = 11;
    const Vector4 noMirror = { 0.0f, 0.0f, 0.0f, 0.0f }, keep = { 0.0f, 0.0f, 0.0f, 1.0f };
    uniform( "mirrorTex", &mirrorSlot, SHADER_UNIFORM_INT );
    uniform( "mirrorOn", &noMirror, SHADER_UNIFORM_VEC4 );
    uniform( "clipPlane", &keep, SHADER_UNIFORM_VEC4 );
    uniform( "iceGloss", &off, SHADER_UNIFORM_FLOAT );
    uniform( "snowStreaks", &off, SHADER_UNIFORM_FLOAT );

    // The post-processing.
    m_down = LoadShaderFromMemory( nullptr, DownFs );
    m_bright = LoadShaderFromMemory( nullptr, BrightFs );
    m_blur = LoadShaderFromMemory( nullptr, BlurFs );
    m_composite = LoadShaderFromMemory( nullptr, CompositeFs );
    m_ao = LoadShaderFromMemory( nullptr, AoFs );
    m_aoBlur = LoadShaderFromMemory( nullptr, AoBlurFs );
    m_shaft = LoadShaderFromMemory( nullptr, ShaftFs );
    m_air = LoadShaderFromMemory( nullptr, AirFs );
    m_depthResolve = LoadShaderFromMemory( nullptr, DepthResolveFs );
    loadMark( "renderer: shaders" );
    const int msSlot = 12;
    SetShaderValue( m_depthResolve, GetShaderLocation( m_depthResolve, "depthMs" ), &msSlot, SHADER_UNIFORM_INT );
    // The picture held over a cut in slot 13 (raylib's own texture slots are taken by the composite's other inputs).
    const int heldSlot = 13;
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "heldTex" ), &heldSlot, SHADER_UNIFORM_INT );

    // The surfaces' fine detail in slot 13 (the materials' own maps take 0 .. 11, the multisampled depth 12 as
    // another kind of texture).
    const int detailSlot = 13;
    uniform( "detailTex", &detailSlot, SHADER_UNIFORM_INT );
    uniform( "detailOn", &off, SHADER_UNIFORM_FLOAT );
    loadDetail();
    loadMark( "renderer: detail texture" );

    // The boards' atlas in slot 14.
    const int boardSlot = 14;
    uniform( "boardTex", &boardSlot, SHADER_UNIFORM_INT );
    loadBoards();
    loadMark( "renderer: boards" );

    // The noise's random numbers in slot 15.
    const int noiseSlot = 15;
    uniform( "noiseTex", &noiseSlot, SHADER_UNIFORM_INT );
    loadNoise();

    // The panorama: a ring of 128 sides round the eye, the painting from its foot (0) to its top (1), below it a
    // skirt three times as deep that carries the foot's haze down behind the far terrain.
    m_pano = LoadShaderFromMemory( PanoVs, PanoFs );
    m_panoMat = LoadMaterialDefault();
    m_panoMat.shader = m_pano;
    {
        MeshBuilder ring;
        const int   sides = 128;
        for ( int i = 0; i < sides; ++i )
        {
            const float   u0 = static_cast<float>( i ) / sides, u1 = static_cast<float>( i + 1 ) / sides;
            const Vector3 a = { std::cos( u0 * 2.0f * Pi ), 0.0f, std::sin( u0 * 2.0f * Pi ) };
            const Vector3 b = { std::cos( u1 * 2.0f * Pi ), 0.0f, std::sin( u1 * 2.0f * Pi ) };
            for ( const Vector2 band : { Vector2{ -3.0f, 0.0f }, Vector2{ 0.0f, 1.0f } } )
            {
                const Vector3 p[4] = {
                    { a.x, band.x, a.z }, { b.x, band.x, b.z }, { b.x, band.y, b.z }, { a.x, band.y, a.z }
                };
                const Vector2 uv[4] = { { u0, band.x }, { u1, band.x }, { u1, band.y }, { u0, band.y } };
                for ( int k : { 0, 1, 2, 0, 2, 3 } ) ring.vertex( p[k], Vector3Negate( a ), WHITE, uv[k] );
            }
        }
        m_panoRing = ring.build();
    }
    gpuInit();
    initTrees();
    loadMark( "renderer: trees" );
    m_ready = true;
    warmUp();
    loadMark( "renderer: warm-up" );
}

void Renderer::setLampLevel( float level )
{
    uniform( "lampLevel", &level, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowExposure( float level )
{
    uniform( "snowExposure", &level, SHADER_UNIFORM_FLOAT );
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
    gpuPrint();
    freeMultisample();
    if ( m_lampsRt.id > 0 )
    {
        rlUnloadTexture( m_lampsRt.texture.id );
        rlUnloadFramebuffer( m_lampsRt.id );
    }
    for ( RenderTexture2D *t :
          { &m_scene, &m_glowA, &m_glowB, &m_aoA, &m_aoB, &m_shaftA, &m_shaftB, &m_mirror, &m_held } )
        if ( t->id > 0 ) UnloadRenderTexture( *t );
    for ( RenderTexture2D *map : { &m_shadowMap, &m_farMap } )
        if ( map->id > 0 )
        {
            rlUnloadTexture( map->depth.id );
            rlUnloadFramebuffer( map->id );
        }
    for ( Shader *s : { &m_depth, &m_depthSkin, &m_down, &m_bright, &m_blur, &m_composite } ) UnloadShader( *s );
    for ( Shader *s : { &m_ao, &m_aoBlur, &m_shaft, &m_air, &m_depthResolve } ) UnloadShader( *s );
    // The forests' own (their materials share the lit and the depth program, freed with them).
    for ( Mesh &m : m_treeShapes ) UnloadMesh( m );
    m_treeShapes.clear();
    UnloadTexture( m_treeAtlas );
    UnloadRenderTexture( m_treePictures );
    if ( m_tv.id > 0 ) UnloadRenderTexture( m_tv );
    for ( Material *m : { &m_treeMat, &m_treeDepthMat, &m_litTreeMat, &m_depthTreeMat } )
    {
        MemFree( m->maps );
        *m = {};
    }
    UnloadShader( m_litTree );
    UnloadShader( m_depthTree );
    UnloadMesh( m_dome );
    UnloadMesh( m_panoRing );
    if ( m_detailTex != 0 ) glExtra().deleteTextures( 1, &m_detailTex );
    m_detailTex = 0;
    if ( m_boards.id > 0 ) UnloadTexture( m_boards );
    m_boards = {};
    if ( m_noiseTex != 0 ) rlUnloadTexture( m_noiseTex );
    m_noiseTex = 0;
    if ( m_panoTex.id > 0 ) UnloadTexture( m_panoTex );
    UnloadShader( m_pano );
    UnloadShader( m_lit );
    UnloadShader( m_skin );
    UnloadShader( m_sky );
    m_ready = false;
}

void Renderer::uniform( const char *name, const void *value, int type )
{
    // The locations are looked up once per name: a lookup asks the driver, and the suits alone are set for every fan
    // in every pass of every frame.
    auto it = m_uniforms.find( name );
    if ( it == m_uniforms.end() )
    {
        const std::array<int, 3> at = { GetShaderLocation( m_lit, name ), GetShaderLocation( m_skin, name ),
                                        GetShaderLocation( m_litTree, name ) };
        it = m_uniforms.emplace( name, at ).first;
    }
    SetShaderValue( m_lit, it->second[0], value, type );
    SetShaderValue( m_skin, it->second[1], value, type );
    SetShaderValue( m_litTree, it->second[2], value, type );
    // Kept for the programs added later, and set on those added before.
    static const int bytes[] = { 4, 8, 12, 16, 4, 8, 12, 16 };   // float, vec2 .. vec4, int, ivec2 .. ivec4
    if ( type < 0 || type > SHADER_UNIFORM_IVEC4 ) return;
    std::pair<int, std::vector<unsigned char>> &kept = m_values[name];
    kept.first = type;
    kept.second.assign( static_cast<const unsigned char *>( value ), static_cast<const unsigned char *>( value ) + bytes[type] );
    for ( ExtraS &e : m_extra )
    {
        auto at = e.m_at.find( name );
        if ( at == e.m_at.end() ) at = e.m_at.emplace( name, GetShaderLocation( e.m_shader, name ) ).first;
        SetShaderValue( e.m_shader, at->second, value, type );
    }
}

void Renderer::addLitProgram( const Shader &s )
{
    m_extra.push_back( { s, {} } );
    ExtraS &e = m_extra.back();
    for ( const auto &v : m_values )
    {
        const int at = GetShaderLocation( s, v.first.c_str() );
        e.m_at.emplace( v.first, at );
        SetShaderValue( s, at, v.second.second.data(), v.second.first );
    }
}

void Renderer::begin( const Camera3D &asked, const LightS &light, float time )
{
    const Camera3D camera = benchOn() ? benchCamera( asked ) : asked;   // (the motion test bench goes round the athlete)
    gpuStart();
    watchCut( camera );
    runWipe();
    m_night = light.m_night;
    m_fog = light.m_fogColor;
    // Flakes in the floodlights' cones: a night with snow in the air (the more snow, the more light it catches).
    m_airNow = light.m_night > 0.5f ? clampf( light.m_snow / 1.4f, 0.0f, 2.0f ) : 0.0f;
    // The light's grading, its highlights tinted a little by the place's own haze: two places in the same weather
    // keep their own colour.
    m_grade = light.m_grade;
    {
        const float haze = std::max( ( m_fog.x + m_fog.y + m_fog.z ) / 3.0f, 0.02f );
        m_grade.m_gain.x *= lerpf( 1.0f, m_fog.x / haze, 0.05f );
        m_grade.m_gain.y *= lerpf( 1.0f, m_fog.y / haze, 0.05f );
        m_grade.m_gain.z *= lerpf( 1.0f, m_fog.z / haze, 0.05f );
    }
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
        BeginTextureMode( m_msSamples > 0 ? m_ms : m_scene );
        ClearBackground( { static_cast<unsigned char>( m_fog.x * 255 ), static_cast<unsigned char>( m_fog.y * 255 ),
                           static_cast<unsigned char>( m_fog.z * 255 ), 255 } );
    }
    // A frame without a shadow pass (a menu, another scene) leaves the wide cascade behind it stale.
    if ( !m_shadowValid ) m_farValid = false;
    bindShadows();
    bindDetail();
    bindBoards();
    bindNoise();
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        // Split screen: this view's part of the frame, the projection at its own aspect.
        const float fbH = static_cast<float>( m_toTarget ? m_rtH : GetRenderHeight() );
        const float k = static_cast<float>( m_toTarget ? m_rtW : GetRenderWidth() ) / static_cast<float>( std::max( GetScreenWidth(), 1 ) );
        rlDrawRenderBatchActive();
        rlViewport( static_cast<int>( m_view.x * k ), static_cast<int>( fbH - ( m_view.y + m_view.height ) * k ), static_cast<int>( m_view.width * k ),
                    static_cast<int>( m_view.height * k ) );
        rlMatrixMode( RL_PROJECTION );
        rlLoadIdentity();
        const double top = rlGetCullDistanceNear() * std::tan( camera.fovy * 0.5 * DEG2RAD );
        const double right = top * m_view.width / m_view.height;
        rlFrustum( -right, right, -top, top, rlGetCullDistanceNear(), rlGetCullDistanceFar() );
        rlMatrixMode( RL_MODELVIEW );
    }
    m_proj = rlGetMatrixProjection();
    // What the view cannot see (the crowd behind the camera, the stands only the TV looks at) is not drawn.
    {
        const FrustumS seen = frustumOf( MatrixMultiply( rlGetMatrixModelview(), m_proj ) );
        std::copy( seen.m_planes, seen.m_planes + 6, m_cullView );
        m_cullOn = true;
    }
    m_camPos = camera.position;
    m_cam = camera;
    m_light = light;
    m_later.clear();
    m_lastEye = camera.position;
    m_lastAhead = Vector3Normalize( camera.target - camera.position );
    treeLooks( camera.position, m_treeBand );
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
    lightUniforms( camera.position, light, time );
    m_bankOn = false;
    // The mirrored ice of this frame (reflectionPass()), if one was made.
    const Vector4 mirrorOn = { m_mirrorValid ? 1.0f : 0.0f, 1.0f / static_cast<float>( m_rtW ),
                               1.0f / static_cast<float>( m_rtH ), m_quality >= 2 ? 2.0f : 4.0f };
    uniform( "mirrorOn", &mirrorOn, SHADER_UNIFORM_VEC4 );
    if ( m_mirrorValid )
    {
        uniform( "mirrorPlane", &m_mirrorPlane, SHADER_UNIFORM_VEC4 );
        rlActiveTextureSlot( 11 );
        rlEnableTexture( m_mirror.texture.id );
        rlActiveTextureSlot( 0 );
    }
    // The sky first, around the camera, behind everything.
    drawSky( camera.position );
}

void Renderer::end()
{
    // What the scenery left for the end of the scene: the see-through things among its solids.
    for ( const std::function<void()> &fn : m_later ) fn();
    m_later.clear();
    m_cullOn = false;
    m_farNow = false;
    rlEnableBackfaceCulling();
    gpuMark( "scene" );
    if ( m_toTarget && m_msSamples > 0 )
    {
        // The samples into the frame's texture and depth (the lamps' glow below tests against that depth).
        rlDrawRenderBatchActive();
        resolveMultisample();
        gpuMark( "resolve" );
    }
    if ( m_toTarget && m_glowNow && !m_lampDraws.empty() )
    {
        // The lamps once more, alone, into their own target, tested against the frame's depth. That depth came from
        // one sample of each pixel, not its middle: the lamps are drawn a hair nearer, so they find themselves again.
        rlDrawRenderBatchActive();
        rlEnableFramebuffer( m_lampsRt.id );
        rlDisableDepthMask();
        if ( m_msSamples > 0 )
        {
            glExtra().enable( gl::PolygonOffsetFill );
            glExtra().polygonOffset( -1.0f, -4.0f );
        }
        const int m = static_cast<int>( SurfaceE::GLOW );
        SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
        for ( const LampDrawS &l : m_lampDraws )
        {
            m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = l.m_tint;
            DrawMesh( l.m_mesh, m_litMat, l.m_transform );
        }
        rlDrawRenderBatchActive();
        if ( m_msSamples > 0 ) glExtra().disable( gl::PolygonOffsetFill );
        rlEnableDepthMask();
        rlEnableFramebuffer( m_scene.id );
        gpuMark( "lamps" );
    }
    m_lampDraws.clear();
    if ( m_tvFresh < 99 ) ++m_tvFresh;   // a venue that wants the TV picture asks again next frame
    EndMode3D();
    const bool split = m_view.width > 0.0f && m_view.height > 0.0f;
    if ( split && !m_toTarget ) rlViewport( 0, 0, GetRenderWidth(), GetRenderHeight() );
    unbindShadows();
    if ( m_mirrorValid )
    {
        rlActiveTextureSlot( 11 );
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
    m_lastProj = m_proj;
    m_replayNow = false;
    m_toTarget = false;
    m_shadowValid = m_shadowValid && split && m_viewMore;   // a split screen's next view keeps this view's shadows
    m_mirrorValid = false;
    m_view = {};
    m_viewMore = false;
    m_panoId = P_NONE;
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
    m_subject = pos;
    m_hasSubject = strength > 0.0f;
}

float Renderer::subjectDistance( const Camera3D &camera, float otherwise ) const
{
    if ( !m_hasSubject ) return otherwise;
    const Vector3 look = Vector3Normalize( camera.target - camera.position ), to = m_subject - camera.position;
    const float   d = Vector3DotProduct( to, look );
    // Beside the picture he is not what it shows.
    return d > 0.5f && d > 0.75f * Vector3Length( to ) ? d : otherwise;
}

void Renderer::setLampZone( float x0, float x1, float halfWidth, float falloff )
{
    const float v[4] = { x0, x1, halfWidth, falloff };
    uniform( "lampZone", v, SHADER_UNIFORM_VEC4 );
}

void Renderer::setFloods( const std::vector<BeamS> &floods )
{
    m_floodList = floods;
    placeFloods( m_cam );
}

void Renderer::placeFloods( const Camera3D &camera )
{
    const std::vector<BeamS> &floods = m_floodList;
    // The nearest to what the camera looks at; the pools fade into the even light before the next one would come in.
    const int most = m_quality >= 2 ? 12 : m_quality == 1 ? 8 : 0;
    int       count = 0, bodies = 0;
    if ( m_night > 0.5f && most > 0 && !floods.empty() )
    {
        const Vector3 ahead = Vector3Normalize( camera.target - camera.position );
        const Vector3 from = camera.position + Vector3{ ahead.x, 0.0f, ahead.z } * 16.0f;
        std::vector<std::pair<float, const BeamS *>> order;
        for ( const BeamS &f : floods ) order.push_back( { std::hypot( f.m_to.x - from.x, f.m_to.z - from.z ), &f } );
        std::sort( order.begin(), order.end(), []( const auto &a, const auto &b ) { return a.first < b.first; } );
        const int near = std::min( most, static_cast<int>( order.size() ) );
        const Vector4 middle = { from.x, from.y, from.z,
                                 clampf( static_cast<int>( order.size() ) > near ? order[near].first : 160.0f, 40.0f, 160.0f ) };
        uniform( "floodFrom", &middle, SHADER_UNIFORM_VEC4 );
        // Of those only the ones whose light falls into the picture (every one costs each pixel; at least one is kept, no
        // lamp at all would mean the even light).
        const FrustumS view = frustumOf( MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() ) );
        for ( int i = 0; i < near; ++i )
        {
            const BeamS  &f = *order[i].second;
            const float   far = Vector3DistanceSqr( f.m_from, f.m_to );
            const float   wide = std::max( f.m_radius, 0.32f * std::sqrt( far ) );   // (a mast farther off lights more ground)
            const bool    seen = sphereIn( view, f.m_to, 3.2f * wide + 6.0f ) ||
                              sphereIn( view, Vector3Lerp( f.m_to, f.m_from, 0.5f ), 1.7f * wide + 3.0f );
            if ( !seen && ( count > 0 || i + 1 < near ) ) continue;
            const Vector3 back = Vector3Normalize( f.m_from - f.m_to );
            const Vector4 at = { f.m_from.x, f.m_from.y, f.m_from.z, 0.9f * far / std::max( wide * wide, 1.0f ) };
            const Vector4 axis = { back.x, back.y, back.z, std::max( far, 1.0f ) };
            uniform( TextFormat( "floodAt[%d]", count ), &at, SHADER_UNIFORM_VEC4 );
            uniform( TextFormat( "floodAxis[%d]", count ), &axis, SHADER_UNIFORM_VEC4 );
            ++count;
        }
        std::sort( m_shadowBodies.begin(), m_shadowBodies.end(), [&]( const auto &a, const auto &b ) {
            return Vector3DistanceSqr( a.first, m_shadowFocus ) < Vector3DistanceSqr( b.first, m_shadowFocus ); } );
        bodies = std::min( m_quality >= 2 ? 5 : 3, static_cast<int>( m_shadowBodies.size() ) );
        for ( int i = 0; i < bodies; ++i )
        {
            const Vector4 low = { m_shadowBodies[i].first.x, m_shadowBodies[i].first.y, m_shadowBodies[i].first.z, 0.17f };
            const Vector4 high = { m_shadowBodies[i].second.x, m_shadowBodies[i].second.y, m_shadowBodies[i].second.z, 0.0f };
            uniform( TextFormat( "floodLow[%d]", i ), &low, SHADER_UNIFORM_VEC4 );
            uniform( TextFormat( "floodHigh[%d]", i ), &high, SHADER_UNIFORM_VEC4 );
        }
    }
    uniform( "floodCount", &count, SHADER_UNIFORM_INT );
    uniform( "floodBodies", &bodies, SHADER_UNIFORM_INT );
}

void Renderer::setMarks( float k, float hs, float target, float glow )
{
    const float v[4] = { k, hs, target, glow };
    uniform( "marks", v, SHADER_UNIFORM_VEC4 );
    // The line to beat in the palette's colour of good.
    const Vector3 goal = colorBlind() ? Vector3{ 0.30f, 0.70f, 1.0f } : Vector3{ 0.15f, 1.0f, 0.35f };
    uniform( "goalColor", &goal, SHADER_UNIFORM_VEC3 );
}

void Renderer::setSuit( Color a, Color b, Color c, int design, Color accent )
{
    const Vector3 va = rgb( a ), vb = rgb( b ), vc = rgb( c ), vd = rgb( accent );
    uniform( "suitA", &va, SHADER_UNIFORM_VEC3 );
    uniform( "suitB", &vb, SHADER_UNIFORM_VEC3 );
    uniform( "suitC", &vc, SHADER_UNIFORM_VEC3 );
    uniform( "suitD", &vd, SHADER_UNIFORM_VEC3 );
    uniform( "suitStyle", &design, SHADER_UNIFORM_INT );
}

void Renderer::setIce( bool on )
{
    if ( on == m_ice ) return;
    m_ice = on;
    const float gloss = on ? 1.0f : 0.0f;
    uniform( "iceGloss", &gloss, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowWear( float amount )
{
    const float a = clampf( amount, 0.0f, 1.0f );
    uniform( "snowWear", &a, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowBuilt( bool on )
{
    const float a = on ? 1.0f : 0.0f;
    uniform( "snowBuilt", &a, SHADER_UNIFORM_FLOAT );
}

void Renderer::setSnowStreaks( float amount )
{
    const float a = clampf( amount, 0.0f, 1.0f );
    uniform( "snowStreaks", &a, SHADER_UNIFORM_FLOAT );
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

}   // namespace coldgold
