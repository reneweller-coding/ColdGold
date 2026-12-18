/**
 * @file RendererPost.cpp
 * @brief The post-processing: the ambient occlusion, the sun's shafts, the bloom and the composite (the tone curve,
 *        the colour grading, the speed's blur, the depth of field), and the transitions when the camera cuts.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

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

void Renderer::snowAir()
{
    // The lamps down to a quarter and blurred both ways (a lamp a few texels wide, so the cone's looks find it), then
    // carried down the picture: high in 14 looks, medium in 9.
    const float qw = static_cast<float>( m_shaftA.texture.width ), qh = static_cast<float>( m_shaftA.texture.height );
    const Vector2 texel = { 1.0f / static_cast<float>( m_rtW ), 1.0f / static_cast<float>( m_rtH ) };
    SetShaderValue( m_down, GetShaderLocation( m_down, "texel" ), &texel, SHADER_UNIFORM_VEC2 );
    BeginTextureMode( m_shaftB );
    ClearBackground( BLACK );
    BeginShaderMode( m_down );
    fullScreen( m_lampsRt.texture, qw, qh );
    EndShaderMode();
    EndTextureMode();
    for ( int pass = 0; pass < 2; ++pass )
    {
        const Vector2 step = pass == 0 ? Vector2{ 1.6f / qw, 0.0f } : Vector2{ 0.0f, 1.6f / qh };
        SetShaderValue( m_blur, GetShaderLocation( m_blur, "step" ), &step, SHADER_UNIFORM_VEC2 );
        BeginTextureMode( pass == 0 ? m_shaftA : m_shaftB );
        ClearBackground( BLACK );
        BeginShaderMode( m_blur );
        fullScreen( pass == 0 ? m_shaftB.texture : m_shaftA.texture, qw, qh );
        EndShaderMode();
        EndTextureMode();
    }
    const float aspect = static_cast<float>( m_rtW ) / static_cast<float>( m_rtH );
    const float reach = 0.30f;
    const int   samples = m_quality >= 2 ? 14 : 9;
    SetShaderValue( m_air, GetShaderLocation( m_air, "aspect" ), &aspect, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_air, GetShaderLocation( m_air, "reach" ), &reach, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_air, GetShaderLocation( m_air, "samples" ), &samples, SHADER_UNIFORM_INT );
    BeginTextureMode( m_shaftA );
    ClearBackground( BLACK );
    BeginShaderMode( m_air );
    fullScreen( m_shaftB.texture, qw, qh );
    EndShaderMode();
    EndTextureMode();
    gpuMark( "air" );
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
    // At night the same targets carry the floodlights' light through the falling snow.
    const bool air = !shafts && m_glowNow && m_airNow > 0.0f && m_quality >= 1 && m_shaftA.id > 0 && m_shaftB.id > 0;
    if ( air ) snowAir();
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
    // The colour grading of the light and the vignette.
    const Vector4 lift = { m_grade.m_lift.x, m_grade.m_lift.y, m_grade.m_lift.z, m_grade.m_vignette };
    const Vector4 gain = { m_grade.m_gain.x, m_grade.m_gain.y, m_grade.m_gain.z, m_grade.m_saturation };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeLift" ), &lift, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeGain" ), &gain, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "gradeContrast" ), &m_grade.m_contrast,
                    SHADER_UNIFORM_FLOAT );
    // A cut's transition: the frame before it on the far side of the seam (not while that frame is being kept).
    const bool    held = !m_holding && m_wipe.m_kind != WipeE::NONE && m_heldOk;
    const Vector4 wipe = { m_wipe.m_edge, m_wipe.m_slant, held ? 1.0f : 0.0f, 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "wipe" ), &wipe, SHADER_UNIFORM_VEC4 );
    const Vector4 sunFlare = { m_sunFlare.x, m_sunFlare.y, sunny ? m_sunFlare.z : 0.0f, shafts ? m_sunFlare.w : 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "sunFlare" ), &sunFlare, SHADER_UNIFORM_VEC4 );
    const Vector4 airGlow = { air ? 0.55f * m_airNow : 0.0f, m_time, w / h, 0.0f };
    SetShaderValue( m_composite, GetShaderLocation( m_composite, "airGlow" ), &airGlow, SHADER_UNIFORM_VEC4 );
    if ( m_holding ) BeginTextureMode( m_held );   // the frame kept for a cut's transition, not onto the screen
    BeginShaderMode( m_composite );
    SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "bloom" ), m_glowA.texture );
    if ( ao ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "aoTex" ), m_aoA.texture );
    if ( shafts || air )
        SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "shaftTex" ), shaftRt.texture );
    if ( m_depthTex ) SetShaderValueTexture( m_composite, GetShaderLocation( m_composite, "depthTex" ), m_scene.depth );
    if ( held )
    {
        rlActiveTextureSlot( 13 );
        rlEnableTexture( m_held.texture.id );
        rlActiveTextureSlot( 0 );
    }
    if ( m_holding )
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, w, h }, { 0, 0 }, 0.0f, WHITE );
    else if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        // Split screen: only this view's part of the frame onto its part of the screen.
        const float k = w / static_cast<float>( std::max( GetScreenWidth(), 1 ) );
        DrawTexturePro( m_scene.texture, { m_view.x * k, h - ( m_view.y + m_view.height ) * k, m_view.width * k, -m_view.height * k }, m_view, { 0, 0 },
                        0.0f, WHITE );
    }
    else
        DrawTexturePro( m_scene.texture, { 0, 0, w, -h }, { 0, 0, static_cast<float>( GetScreenWidth() ), static_cast<float>( GetScreenHeight() ) },
                        { 0, 0 }, 0.0f, WHITE );
    EndShaderMode();
    if ( m_holding ) EndTextureMode();
    if ( held )
    {
        rlActiveTextureSlot( 13 );
        rlDisableTexture();
        rlActiveTextureSlot( 0 );
    }
    gpuMark( "composite" );
}

void Renderer::watchCut( const Camera3D &camera )
{
    // Split screen has two cameras a frame: no cuts to find there.
    if ( m_view.width > 0.0f && m_view.height > 0.0f )
    {
        m_camKnown = false;
        m_wipe = {};
        m_replayWas = m_replayNow;
        return;
    }
    const Vector3 ahead = Vector3Normalize( camera.target - camera.position );
    WipeE         kind = WipeE::NONE;
    if ( m_replayNow != m_replayWas )
        kind = m_replayNow ? WipeE::REPLAY_IN : WipeE::REPLAY_OUT;
    else if ( m_camKnown && !m_still )
    {
        // Where the camera would be had it kept its pace: a cut lands far from there, or looks elsewhere at once, or
        // zooms in a frame. A camera chasing a sled or swinging round a curve stays well inside these.
        const float jump = Vector3Distance( camera.position, m_camEye + m_camStep );
        const float turn = std::acos( clampf( Vector3DotProduct( ahead, m_camAhead ), -1.0f, 1.0f ) );
        const float zoom = std::fabs( camera.fovy - m_camFovy );
        if ( jump > 3.0f + 0.3f * Vector3Length( m_camStep ) || turn > 0.5f || zoom > 8.0f ) kind = WipeE::CUT;
    }
    m_camStep = m_camKnown && kind == WipeE::NONE ? camera.position - m_camEye : Vector3{};   // a cut's jump is no pace
    m_camEye = camera.position;
    m_camAhead = ahead;
    m_camFovy = camera.fovy;
    m_camKnown = true;
    m_replayWas = m_replayNow;
    if ( kind == WipeE::NONE ) return;
    m_wipe = {};
    m_wipe.m_kind = kind;
    m_wipeStart = GetTime();
    TraceLog( LOG_INFO, "RENDERER: %s at %.2f s", kind == WipeE::CUT ? "a cut" : "the replay's stinger", m_wipeStart );
    // The last frame as it was on the screen (the post-processing keeps its parts till this frame clears them), drawn
    // once more into m_held for the seam's far side. Without the post-processing the band sweeps over a plain cut.
    m_heldOk = false;
    if ( !m_postOn || !m_composited || m_scene.id == 0 || std::abs( GetRenderWidth() * m_scale - m_rtW ) > 1.0f || std::abs( GetRenderHeight() * m_scale - m_rtH ) > 1.0f )
        return;
    if ( m_held.id == 0 || m_held.texture.width != m_rtW || m_held.texture.height != m_rtH )
    {
        if ( m_held.id > 0 ) UnloadRenderTexture( m_held );
        m_held = LoadRenderTexture( m_rtW, m_rtH );
        SetTextureFilter( m_held.texture, TEXTURE_FILTER_BILINEAR );
    }
    const Matrix proj = m_proj;
    const float  blur = m_blurAmount, aperture = m_aperture;
    m_proj = m_lastProj;
    m_blurAmount = m_lastBlur;
    m_aperture = m_lastAperture;
    m_holding = true;
    rlDrawRenderBatchActive();
    composite();
    m_holding = false;
    m_heldOk = m_held.id > 0;
    m_proj = proj;
    m_blurAmount = blur;
    m_aperture = aperture;
}

void Renderer::runWipe()
{
    if ( m_wipe.m_kind == WipeE::NONE ) return;
    // A cut: a quick, even sweep behind a thin band. The stinger: a broad band that rushes in, slows over the middle
    // (its mark can be read) and rushes out.
    const bool  stinger = m_wipe.m_kind != WipeE::CUT;
    const float t = static_cast<float>( GetTime() - m_wipeStart ) / ( stinger ? 0.8f : 0.36f );
    if ( t >= 1.0f )
    {
        m_wipe = {};
        return;
    }
    const float u = 2.0f * clampf( t, 0.0f, 1.0f ) - 1.0f;
    const float ease = stinger ? 0.5f + 0.5f * u * ( 0.3f + 0.7f * u * u ) : smooth01( t );
    m_wipe.m_t = t;
    m_wipe.m_slant = 0.09f;
    m_wipe.m_half = stinger ? 0.19f : 0.016f;
    const float reach = m_wipe.m_slant + m_wipe.m_half + 0.02f;
    m_wipe.m_edge = lerpf( -reach, 1.0f + reach, ease );
}

}   // namespace coldgold
