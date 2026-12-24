/**
 * @file RendererPasses.cpp
 * @brief The passes drawn before the frame: the shadow maps from the sun (the sharp near cascade, the wide coarse one)
 *        and their binding for the lit programs, the venues' live TV picture and the mirrored ice.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "GlExtra.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

void Renderer::shadowPass( Vector3 focus, float radius, const LightS &light, const std::function<void()> &casters )
{
    if ( !m_shadowsOn || !m_ready ) return;
    m_farNow = false;
    gpuStart();
    // The casters move as in the picture: the crowd, the trees in the wind.
    const Vector3 sway = { WindDir.x, WindDir.y, swayNow( light, m_time ) };
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeSway" ), &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "time" ), &m_time, SHADER_UNIFORM_FLOAT );
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    const Vector4 eye = { m_lastEye.x, m_lastEye.y, m_lastEye.z, 1.0f }, face = { sun.x, sun.y, sun.z, 0.0f };
    m_treeSun = sun;
    const Vector2 allFar = { -2.0f, -1.0f };
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeSway" ), &sway, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "time" ), &m_time, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeEye" ), &eye, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeView" ), &face, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "treeBand" ), &allFar, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeEye" ), &eye, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeView" ), &face, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "treeBand" ), &allFar, SHADER_UNIFORM_VEC2 );
    // The near cascade: sharp, round the athlete, every frame. The sun's camera is orthographic, 400 m away towards
    // the sun, looking at the focus.
    m_shadowFocus = focus;
    m_shadowRadius = radius;
    m_shadowBodies.clear();
    m_lightVP = drawDepthMap( m_shadowMap, focus, radius, 400.0f, sun, casters );
    m_shadowValid = true;
    gpuMark( "shadow" );
    // The wide cascade: several hundred metres round what the camera looks at, coarser, so that far trees and stands
    // cast their shadows too. It changes slowly, so it is drawn only every few frames, at once when its middle would
    // have moved far (a cut, a turn) or the sun has moved. Its middle keeps to its texels, so its edges do not crawl.
    if ( m_farMap.depth.id == 0 ) return;
    // Ahead of the camera, level (looking steeply down, the camera's own place).
    const Vector3 level = { m_lastAhead.x, 0.0f, m_lastAhead.z };
    const float   reach = clampf( Vector3Length( level ) * 2.0f, 0.0f, 1.0f ) * m_farRadius * 0.55f;
    Vector3       centre = m_lastEye + ( Vector3Length( level ) > 1e-3f ? Vector3Normalize( level ) : level ) * reach;
    const bool    moved = Vector3Distance( centre, m_farCentre ) > m_farRadius * 0.2f ||
                       Vector3DotProduct( sun, m_farSun ) < 0.999f;
    if ( m_farValid && !moved && ++m_farAge < m_farEvery ) return;
    m_farCentre = centre;
    // To the far map's texels in the sun's view (its right and up), so the grid stays where it was.
    const Vector3 up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( up, sun ) ), above = Vector3CrossProduct( sun, right );
    const float   texel = 2.0f * m_farRadius / static_cast<float>( m_farMap.texture.width );
    const float   along = Vector3DotProduct( centre, right ), high = Vector3DotProduct( centre, above );
    centre = centre - right * ( along - std::round( along / texel ) * texel ) -
             above * ( high - std::round( high / texel ) * texel );
    m_inFarPass = true;
    m_farVP = drawDepthMap( m_farMap, centre, m_farRadius, 1200.0f, sun, casters );
    m_inFarPass = false;
    m_farValid = true;
    m_farNow = true;
    m_farAge = 0;
    m_farSun = sun;
    gpuMark( "shadowFar" );
}

Matrix Renderer::drawDepthMap( const RenderTexture2D &map, Vector3 focus, float radius, float away, Vector3 sun,
                               const std::function<void()> &casters )
{
    Camera3D lc = {};
    lc.target = focus;
    lc.position = focus + sun * away;
    lc.up = std::fabs( sun.y ) > 0.95f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3{ 0.0f, 1.0f, 0.0f };
    lc.fovy = radius * 2.0f;
    lc.projection = CAMERA_ORTHOGRAPHIC;
    rlDrawRenderBatchActive();
    BeginTextureMode( map );
    ClearBackground( WHITE );
    rlSetClipPlanes( 1.0, 2.0 * away );
    BeginMode3D( lc );
    const Matrix vp = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    // The map's box (the sun's orthographic view): what lies outside it sideways can drop no shadow into it.
    const FrustumS box = frustumOf( vp );
    std::copy( box.m_planes, box.m_planes + 6, m_cullView );
    m_cullOn = true;
    m_inShadowPass = true;
    casters();
    rlDrawRenderBatchActive();
    m_inShadowPass = false;
    m_cullOn = false;
    EndMode3D();
    EndTextureMode();
    return vp;
}

void Renderer::tvPass( const Camera3D &camera, const LightS &light, float time, const std::function<void()> &scene,
                       bool now )
{
    // Every second frame on high, every fourth on medium (the wall's picture is small and far: nobody sees the steps),
    // none on low. The picture keeps the light above white (the frame's tone curve takes it when the wall is seen).
    m_tvFresh = 0;
    if ( !m_ready || m_quality < 1 )
    {
        m_tvOn = false;
        return;
    }
    if ( m_tvOn && !now )
    {
        if ( !m_tvOwed && ++m_tvCalls % ( m_quality >= 2 ? 2 : 4 ) != 0 ) return;
        // Not in the frame that draws the wide shadow cascade as well (both together made a frame of its own, the one
        // the 99th percentile is made of): the picture is owed, the next frame draws it.
        if ( m_farNow )
        {
            m_tvOwed = true;
            return;
        }
    }
    m_tvOwed = false;
    if ( m_tv.id == 0 )
    {
        m_tv = loadTarget( 320, 180, true, true );
        if ( m_tv.id == 0 ) m_tv = loadTarget( 320, 180, true, false );
        if ( m_tv.id == 0 ) return;
        SetTextureFilter( m_tv.texture, TEXTURE_FILTER_BILINEAR );
    }
    gpuStart();
    rlDrawRenderBatchActive();
    BeginTextureMode( m_tv );
    const Vector3 fog = light.m_fogColor * 255.0f;
    ClearBackground( { static_cast<unsigned char>( fog.x ), static_cast<unsigned char>( fog.y ),
                       static_cast<unsigned char>( fog.z ), 255 } );
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    const FrustumS view = frustumOf( MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() ) );
    std::copy( view.m_planes, view.m_planes + 6, m_tvView );
    bindShadows();
    lightUniforms( camera.position, light, time );
    placeFloods( camera );
    // The trees hand over to their pictures sooner: they are a few pixels tall here.
    treeLooks( camera.position, { m_treeBand.x * 0.5f, m_treeBand.y * 0.5f } );
    const Vector4 off = { 0.0f, 0.0f, 0.0f, 0.0f };
    uniform( "mirrorOn", &off, SHADER_UNIFORM_VEC4 );
    drawSky( camera.position );
    std::copy( view.m_planes, view.m_planes + 6, m_cullView );
    m_cullOn = true;
    const Vector3 frameEye = m_camPos;
    m_camPos = camera.position;   // the crowd takes the TV camera for the view it is drawn in
    m_inTvPass = true;
    scene();
    rlDrawRenderBatchActive();
    m_inTvPass = false;
    m_cullOn = false;
    m_camPos = frameEye;
    unbindShadows();
    EndMode3D();
    EndTextureMode();
    m_tvOn = true;
    gpuMark( "tv" );
}

void Renderer::bindShadows()
{
    // The shadow map of this frame, if one was made.
    const float on = m_shadowValid ? 1.0f : 0.0f;
    uniform( "shadowOn", &on, SHADER_UNIFORM_FLOAT );
    const bool far = m_shadowValid && m_farValid;
    // The wide cascade: on, its texel, how far a point is pushed along its normal before the look (its texels are
    // a few decimetres: the trees would shadow themselves).
    const float farSize = static_cast<float>( std::max( m_farMap.texture.width, 1 ) );
    const float shadowFar[4] = { far ? 1.0f : 0.0f, 1.0f / farSize, 2.0f * m_farRadius / farSize * 1.5f, 0.0f };
    uniform( "shadowFar", shadowFar, SHADER_UNIFORM_VEC4 );
    if ( !m_shadowValid ) return;
    SetShaderValueMatrix( m_lit, GetShaderLocation( m_lit, "lightVP" ), m_lightVP );
    SetShaderValueMatrix( m_skin, GetShaderLocation( m_skin, "lightVP" ), m_lightVP );
    SetShaderValueMatrix( m_litTree, GetShaderLocation( m_litTree, "lightVP" ), m_lightVP );
    for ( const ExtraS &e : m_extra ) SetShaderValueMatrix( e.m_shader, GetShaderLocation( e.m_shader, "lightVP" ), m_lightVP );
    rlActiveTextureSlot( 10 );
    rlEnableTexture( m_shadowMap.depth.id );
    if ( far )
    {
        SetShaderValueMatrix( m_lit, GetShaderLocation( m_lit, "lightVPFar" ), m_farVP );
        SetShaderValueMatrix( m_skin, GetShaderLocation( m_skin, "lightVPFar" ), m_farVP );
        SetShaderValueMatrix( m_litTree, GetShaderLocation( m_litTree, "lightVPFar" ), m_farVP );
        for ( const ExtraS &e : m_extra )
            SetShaderValueMatrix( e.m_shader, GetShaderLocation( e.m_shader, "lightVPFar" ), m_farVP );
        rlActiveTextureSlot( 9 );
        rlEnableTexture( m_farMap.depth.id );
    }
    rlActiveTextureSlot( 0 );
}

void Renderer::unbindShadows()
{
    if ( !m_shadowValid ) return;
    rlActiveTextureSlot( 10 );
    rlDisableTexture();
    rlActiveTextureSlot( 9 );
    rlDisableTexture();
    rlActiveTextureSlot( 0 );
}

void Renderer::reflectionPass( const Camera3D &camera, Vector3 point, Vector3 normal, const LightS &light, float time,
                               const std::function<void()> &scene, float reach )
{
    m_mirrorValid = false;
    const GlExtraS &g = glExtra();
    if ( !m_ready || !m_postOn || m_quality < 1 || !g.mirror() ) return;
    // The mirror's target: half the frame's size (high), a quarter (medium); it needs the frame's targets' size.
    ensureTargets();
    const int div = m_quality >= 2 ? 2 : 4;
    const int w = std::max( m_rtW / div, 8 ), h = std::max( m_rtH / div, 8 );
    if ( m_mirror.id == 0 || m_mirror.texture.width != w || m_mirror.texture.height != h )
    {
        if ( m_mirror.id > 0 ) UnloadRenderTexture( m_mirror );
        m_mirror = loadTarget( w, h, true, m_hdr );
        if ( m_mirror.id > 0 ) SetTextureFilter( m_mirror.texture, TEXTURE_FILTER_BILINEAR );
    }
    if ( m_mirror.id == 0 ) return;
    gpuStart();
    // The mirror: the plane n.x = d. Everything is drawn reflected at it (the view times the reflection), so the
    // picture is the mirror image at the same place on the screen; the winding of the faces turns round with it.
    const Vector3 n = Vector3Normalize( normal );
    const float   d = Vector3DotProduct( n, point );
    Matrix        r = MatrixIdentity();
    r.m0 = 1.0f - 2.0f * n.x * n.x, r.m4 = -2.0f * n.x * n.y, r.m8 = -2.0f * n.x * n.z, r.m12 = 2.0f * d * n.x;
    r.m1 = -2.0f * n.y * n.x, r.m5 = 1.0f - 2.0f * n.y * n.y, r.m9 = -2.0f * n.y * n.z, r.m13 = 2.0f * d * n.y;
    r.m2 = -2.0f * n.z * n.x, r.m6 = -2.0f * n.z * n.y, r.m10 = 1.0f - 2.0f * n.z * n.z, r.m14 = 2.0f * d * n.z;
    const Vector3 eye = Vector3Transform( camera.position, r );
    treeLooks( camera.position, m_treeBand );
    rlDrawRenderBatchActive();
    BeginTextureMode( m_mirror );
    const Vector3 fog = light.m_fogColor * 255.0f;
    ClearBackground( { static_cast<unsigned char>( fog.x ), static_cast<unsigned char>( fog.y ),
                       static_cast<unsigned char>( fog.z ), 255 } );
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    rlMultMatrixf( MatrixToFloat( r ) );
    m_proj = rlGetMatrixProjection();
    m_mirrorVP = MatrixMultiply( rlGetMatrixModelview(), m_proj );
    bindShadows();
    bindDetail();
    bindBoards();
    bindNoise();
    lightUniforms( eye, light, time );
    const Vector4 off = { 0.0f, 0.0f, 0.0f, 0.0f };
    uniform( "mirrorOn", &off, SHADER_UNIFORM_VEC4 );
    g.frontFace( gl::Cw );
    drawSky( eye );
    // What lies below the ice is cut away (a centimetre's grace: what stands on the ice keeps its foot).
    const Vector4 clip = { n.x, n.y, n.z, 0.01f - d };
    uniform( "clipPlane", &clip, SHADER_UNIFORM_VEC4 );
    g.enable( gl::ClipDistance0 );
    m_inMirrorPass = true;
    m_mirrorReach = reach;
    m_mirrorPoint = point;
    scene();
    rlDrawRenderBatchActive();
    m_inMirrorPass = false;
    g.disable( gl::ClipDistance0 );
    g.frontFace( gl::Ccw );
    rlEnableBackfaceCulling();
    const Vector4 keep = { 0.0f, 0.0f, 0.0f, 1.0f };
    uniform( "clipPlane", &keep, SHADER_UNIFORM_VEC4 );
    unbindShadows();
    EndMode3D();
    EndTextureMode();
    m_mirrorPlane = { n.x, n.y, n.z, -d };
    m_mirrorValid = true;
    gpuMark( "mirror" );
}

}   // namespace coldgold
