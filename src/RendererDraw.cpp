/**
 * @file RendererDraw.cpp
 * @brief The lit surfaces: meshes and figures drawn with their surface modes in every pass (what a pass cannot see
 *        left out), the video walls' pictures, the surfaces' fine detail and the boards' atlas.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "Config.h"
#include "MotionProbe.h"
#include "Skin.h"
#include "GlExtra.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace coldgold
{

FrustumS frustumOf( const Matrix &vp )
{
    // The rows of the matrix that takes a point to clip space; each plane is the last row plus or minus another.
    const Vector4 r0 = { vp.m0, vp.m4, vp.m8, vp.m12 }, r1 = { vp.m1, vp.m5, vp.m9, vp.m13 };
    const Vector4 r2 = { vp.m2, vp.m6, vp.m10, vp.m14 }, r3 = { vp.m3, vp.m7, vp.m11, vp.m15 };
    auto          add = []( Vector4 a, Vector4 b, float s )
    { return Vector4{ a.x + s * b.x, a.y + s * b.y, a.z + s * b.z, a.w + s * b.w }; };
    FrustumS f;
    f.m_planes[0] = add( r3, r0, 1.0f );
    f.m_planes[1] = add( r3, r0, -1.0f );
    f.m_planes[2] = add( r3, r1, 1.0f );
    f.m_planes[3] = add( r3, r1, -1.0f );
    f.m_planes[4] = add( r3, r2, 1.0f );
    f.m_planes[5] = add( r3, r2, -1.0f );
    for ( Vector4 &p : f.m_planes )
    {
        const float len = std::sqrt( p.x * p.x + p.y * p.y + p.z * p.z );
        if ( len > 1e-9f ) p = { p.x / len, p.y / len, p.z / len, p.w / len };
    }
    return f;
}

bool sphereIn( const FrustumS &f, Vector3 centre, float radius )
{
    for ( const Vector4 &p : f.m_planes )
        if ( p.x * centre.x + p.y * centre.y + p.z * centre.z + p.w < -radius ) return false;
    return true;
}

void Renderer::loadDetail()
{
    // One tile of each material, all of a size, one below the other: the layers of an array texture, so each repeats
    // on its own and has its own mipmaps.
    const GlExtraS &g = glExtra();
    if ( !g.arrays() ) return;
    const std::string path = assetsDir() + "/textures/world/detail.png";
    Image             img = LoadImage( path.c_str() );
    if ( img.data == nullptr ) return;   // without it the surfaces stay as they were
    ImageFormat( &img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 );
    const int size = img.width, layers = img.height / std::max( img.width, 1 );
    if ( layers > 0 )
    {
        g.genTextures( 1, &m_detailTex );
        g.bindTexture( gl::Texture2dArray, m_detailTex );
        g.texImage3D( gl::Texture2dArray, 0, static_cast<int>( gl::Rgba8 ), size, size, layers, 0, gl::Rgba,
                      gl::UnsignedByte, img.data );
        g.generateMipmap( gl::Texture2dArray );
        g.texParameteri( gl::Texture2dArray, gl::MinFilter, gl::LinearMipmapLinear );
        g.texParameteri( gl::Texture2dArray, gl::MagFilter, gl::Linear );
        g.texParameteri( gl::Texture2dArray, gl::WrapS, gl::Repeat );
        g.texParameteri( gl::Texture2dArray, gl::WrapT, gl::Repeat );
        // Seen at a grazing angle (the snow ahead, the ice) the tiles stay sharp along the view.
        g.texParameteri( gl::Texture2dArray, gl::MaxAnisotropy, 4 );
        g.bindTexture( gl::Texture2dArray, 0 );
        while ( g.getError && g.getError() != 0 )
        {
        }   // a driver without anisotropy says so; the rest stands
    }
    UnloadImage( img );
}

void Renderer::bindDetail()
{
    // High: three looks (triplanar); medium: one along the surface's main axis; low: none.
    const float on = m_detailTex != 0 ? static_cast<float>( m_quality ) : 0.0f;
    uniform( "detailOn", &on, SHADER_UNIFORM_FLOAT );
    if ( m_detailTex == 0 ) return;
    rlActiveTextureSlot( 13 );
    glExtra().bindTexture( gl::Texture2dArray, m_detailTex );
    rlActiveTextureSlot( 0 );
}

void Renderer::loadBoards()
{
    // Mipmapped and filtered along the view: a fence seen at a grazing angle stays readable.
    m_boards = LoadTexture( ( assetsDir() + "/textures/world/boards.png" ).c_str() );
    if ( m_boards.id == 0 ) return;
    GenTextureMipmaps( &m_boards );
    SetTextureFilter( m_boards, TEXTURE_FILTER_TRILINEAR );
    SetTextureFilter( m_boards, TEXTURE_FILTER_ANISOTROPIC_8X );
}

void Renderer::bindBoards()
{
    // Without the atlas the boards show their vertex colours (white).
    rlActiveTextureSlot( 14 );
    rlEnableTexture( m_boards.id > 0 ? m_boards.id : rlGetTextureIdDefault() );
    rlActiveTextureSlot( 0 );
}

void Renderer::loadNoise()
{
    std::vector<unsigned char> v( 256 * 256 );
    for ( int y = 0; y < 256; ++y )
        for ( int x = 0; x < 256; ++x )
        {
            const double h = std::sin( x * 127.1 + y * 311.7 ) * 43758.5453;
            v[static_cast<size_t>( y * 256 + x )] = static_cast<unsigned char>( std::min( 255.0, ( h - std::floor( h ) ) * 256.0 ) );
        }
    m_noiseTex = rlLoadTexture( v.data(), 256, 256, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, 1 );
    rlTextureParameters( m_noiseTex, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR );
    rlTextureParameters( m_noiseTex, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR );
    rlTextureParameters( m_noiseTex, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_REPEAT );
    rlTextureParameters( m_noiseTex, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_REPEAT );
    bindNoise();
}

void Renderer::bindNoise()
{
    rlActiveTextureSlot( 15 );
    rlEnableTexture( m_noiseTex );
    rlActiveTextureSlot( 0 );
}

void Renderer::drawScreen( const Mesh &mesh, const Texture2D &picture, const Matrix &transform )
{
    if ( mesh.vertexCount == 0 || m_inShadowPass || picture.id == 0 ) return;
    if ( m_inMirrorPass && ( m_ghost || m_ice ) ) return;
    const int m = static_cast<int>( SurfaceE::SCREEN );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    const Texture2D keep = m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture;
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture = picture;
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    DrawMesh( mesh, m_litMat, transform );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].texture = keep;
}

const Vector4 &Renderer::meshBounds( const Mesh &mesh )
{
    auto it = m_bounds.find( mesh.vaoId );
    if ( it == m_bounds.end() )
    {
        const BoundingBox b = mesh.vertices ? GetMeshBoundingBox( mesh ) : BoundingBox{ { 0, 0, 0 }, { 0, 0, 0 } };
        const float       r = mesh.vertices ? Vector3Distance( b.min, b.max ) * 0.5f : -1.0f;
        it = m_bounds.emplace( mesh.vaoId, Vector4{ ( b.min.x + b.max.x ) * 0.5f, ( b.min.y + b.max.y ) * 0.5f,
                                                    ( b.min.z + b.max.z ) * 0.5f, r } ).first;
    }
    return it->second;
}

bool Renderer::inPassView( Vector3 centre, float radius ) const
{
    if ( !m_cullOn ) return true;
    for ( const Vector4 &p : m_cullView )
        if ( p.x * centre.x + p.y * centre.y + p.z * centre.z + p.w < -radius ) return false;
    return true;
}

float Renderer::meshRadius( const Mesh &mesh, const Matrix &transform )
{
    const float r = meshBounds( mesh ).w;
    if ( r < 0.0f ) return 1e9f;   // unknown: as if large (never left out)
    const float scale = std::max( { Vector3Length( { transform.m0, transform.m1, transform.m2 } ),
                                    Vector3Length( { transform.m4, transform.m5, transform.m6 } ),
                                    Vector3Length( { transform.m8, transform.m9, transform.m10 } ) } );
    return r * scale;
}

bool Renderer::inMirrorView( Vector3 p, float radius ) const
{
    // The point through the mirror and the view (the frame's modelview holds both), against the sides of the view
    // widened by the radius; a figure far away mirrors as a few blurred pixels and is left out too.
    const Matrix &m = m_mirrorVP;
    const float   x = m.m0 * p.x + m.m4 * p.y + m.m8 * p.z + m.m12;
    const float   y = m.m1 * p.x + m.m5 * p.y + m.m9 * p.z + m.m13;
    const float   w = m.m3 * p.x + m.m7 * p.y + m.m11 * p.z + m.m15;
    if ( w < -radius || w - radius > 90.0f ) return false;
    return std::fabs( x ) <= w + radius * ( m_proj.m0 + 1.0f ) && std::fabs( y ) <= w + radius * ( m_proj.m5 + 1.0f );
}

void Renderer::draw( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint )
{
    if ( mesh.vertexCount == 0 ) return;
    if ( mode == SurfaceE::TREE && gpuOn() )
    {
        // Measured on their own (COLDGOLD_GPU_TIMES): the forest's share of each pass.
        const char *pass = m_inShadowPass   ? ( m_inFarPass ? "shadowFar" : "shadow" )
                           : m_inMirrorPass ? "mirror"
                           : m_inTvPass     ? "tv"
                                            : "scene";
        const char *own = m_inShadowPass   ? ( m_inFarPass ? "treesFar" : "treesShadow" )
                          : m_inMirrorPass ? "treesMirror"
                          : m_inTvPass     ? "treesTv"
                                           : "trees";
        gpuMark( pass );
        drawUnmeasured( mesh, mode, transform, tint );
        gpuMark( own );
        return;
    }
    drawUnmeasured( mesh, mode, transform, tint );
}

void Renderer::drawUnmeasured( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint )
{
    if ( mode == SurfaceE::TREE && !m_treeShapes.empty() )
    {
        // The forests: in the shadow pass as casters, in the mirror as long as it is not ice or a ghost drawn.
        if ( m_ghost || ( m_inMirrorPass && m_ice ) ) return;
        drawForest( mesh, transform, tint );
        return;
    }
    if ( m_inShadowPass )
    {
        // Casters only: the ground, the snow, the ice and the lamps' light cast nothing.
        if ( mode == SurfaceE::HILL || mode == SurfaceE::SNOW || mode == SurfaceE::PISTE || mode == SurfaceE::ICE ||
             mode == SurfaceE::SHEET || mode == SurfaceE::GLOW || mode == SurfaceE::GHOST || m_ghost )
            return;
        // The wide cascade's texels are decimetres: what is smaller than a few metres (a stone, a hat) is left out.
        if ( m_inFarPass && meshRadius( mesh, transform ) < 2.5f ) return;
        const int m = static_cast<int>( mode );
        SetShaderValue( m_depth, m_depthMode, &m, SHADER_UNIFORM_INT );
        DrawMesh( mesh, m_depthMat, transform );
        return;
    }
    // The mirror pass leaves out the mirror itself (the ice), the see-through ghosts and what it cannot see.
    if ( m_inMirrorPass )
    {
        if ( mode == SurfaceE::ICE || mode == SurfaceE::SHEET || mode == SurfaceE::GHOST || m_ghost || m_ice ) return;
        // A mirror near its point only: the trees, the crowd and the open snow round it stay out, and what is small
        // and further off.
        if ( m_mirrorReach > 0.0f && ( mode == SurfaceE::TREE || mode == SurfaceE::FAN || mode == SurfaceE::IMPOSTOR || mode == SurfaceE::SNOW ) )
            return;
        const Vector4 &b = meshBounds( mesh );
        const float    radius = meshRadius( mesh, transform );
        const Vector3  centre = Vector3Transform( { b.x, b.y, b.z }, transform );
        if ( m_mirrorReach > 0.0f && Vector3Distance( centre, m_mirrorPoint ) - radius > m_mirrorReach ) return;
        if ( !inMirrorView( centre, radius ) ) return;
    }
    // The TV picture leaves out the ghosts and what its camera cannot see.
    if ( m_inTvPass )
    {
        if ( mode == SurfaceE::GHOST || m_ghost ) return;
        const Vector4 &b = meshBounds( mesh );
        FrustumS       view;
        std::copy( m_tvView, m_tvView + 6, view.m_planes );
        if ( !sphereIn( view, Vector3Transform( { b.x, b.y, b.z }, transform ), meshRadius( mesh, transform ) ) )
            return;
    }
    if ( mode == SurfaceE::GLOW && m_toTarget && m_glowNow && !m_ghost ) m_lampDraws.push_back( { mesh, transform, tint } );
    const int m = static_cast<int>( m_ghost ? SurfaceE::GHOST : mode );
    SetShaderValue( m_lit, m_litMode, &m, SHADER_UNIFORM_INT );
    m_litMat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    // A board, a banner, a flag reads from both of its sides (Boards.h): the culling is off for it.
    const bool sign = mode == SurfaceE::SIGN && !m_twoSided;
    if ( sign ) setTwoSided( true );
    DrawMesh( mesh, m_litMat, transform );
    if ( sign ) setTwoSided( false );
}

void Renderer::setTwoSided( bool on )
{
    if ( on == m_twoSided ) return;
    rlDrawRenderBatchActive();   // what is batched so far is drawn with the culling it was meant for
    m_twoSided = on;
    sceneCulling();
}

void Renderer::sceneCulling()
{
    if ( m_twoSided || m_backDebug )
        rlDisableBackfaceCulling();
    else
        rlEnableBackfaceCulling();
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
        if ( m_ghost || m_inFarPass ) return;   // the figures are too small for the wide cascade's texels
        mat.shader = m_depthSkin;
        DrawMesh( m, mat, transform );
        // At night each floodlight's shadow of it is reckoned from its line from the feet to the head (setFloods()).
        Vector3 low, high;
        if ( m_night > 0.5f && SkinModel::stance( mesh, bones, count, low, high ) )
        {
            low = Vector3Transform( low, transform ), high = Vector3Transform( high, transform );
            const bool known = std::any_of( m_shadowBodies.begin(), m_shadowBodies.end(),
                                            [&]( const auto &b ) { return Vector3Distance( b.first, low ) < 0.05f; } );
            if ( !known ) m_shadowBodies.push_back( { low, high } );
        }
        return;
    }
    if ( benchOn() && !m_ghost && !m_inMirrorPass && !m_inTvPass ) benchFigure( mesh, bones, count, transform );
    mat.shader = m_skin;
    // The knee stripe at this body's knees (the bodies the shader's suit was drawn for have theirs at 0.542 m).
    const float noted = SkinModel::kneeHeight( mesh );
    const float knee = noted > 0.1f ? noted : 0.542f;
    if ( knee != m_kneeNow )
    {
        m_kneeNow = knee;
        SetShaderValue( m_skin, m_skinKnee, &knee, SHADER_UNIFORM_FLOAT );
    }
    const Vector3 at = { transform.m12, transform.m13, transform.m14 };
    if ( m_inMirrorPass && ( m_ghost || !inMirrorView( at, 2.0f ) ||
                             ( m_mirrorReach > 0.0f && Vector3Distance( at, m_mirrorPoint ) > m_mirrorReach + 2.0f ) ) )
        return;   // the mirror leaves out the ghosts and the figures it cannot see (or that stand too far off)
    if ( m_inTvPass )
    {
        // ... and so does the TV picture.
        FrustumS view;
        std::copy( m_tvView, m_tvView + 6, view.m_planes );
        if ( m_ghost || !sphereIn( view, { transform.m12, transform.m13 + 1.0f, transform.m14 }, 2.0f ) ) return;
    }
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
