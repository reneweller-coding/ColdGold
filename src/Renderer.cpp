/**
 * @file Renderer.cpp
 * @brief Shaders and per-frame light.
 * @author Rene Weller
 */
#include "Renderer.h"

#include "Shaders.h"

#include <rlgl.h>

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
        break;
    default: break;
    }
    return l;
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
    m_ready = true;
}

void Renderer::shutdown()
{
    if ( !m_ready ) return;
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
    rlSetClipPlanes( 0.25, 9000.0 );
    BeginMode3D( camera );
    m_camPos = camera.position;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    uniform( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
    uniform( "camPos", &camera.position, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "night" ), &light.m_night, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "clouds" ), &light.m_clouds, SHADER_UNIFORM_FLOAT );

    // The sky first, around the camera, behind everything.
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "sunDir" ), &sun, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "zenith" ), &light.m_zenith, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "horizon" ), &light.m_horizon, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "fogColor" ), &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "time" ), &time, SHADER_UNIFORM_FLOAT );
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
    EndMode3D();
}

void Renderer::setShadow( Vector3 pos, Vector3 axis, Vector2 size, float strength )
{
    const Vector3 s = { size.x, size.y, strength };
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
