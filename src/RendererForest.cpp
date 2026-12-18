/**
 * @file RendererForest.cpp
 * @brief The forests (SurfaceE::TREE): the trees' shapes built and their far pictures baked once, a forest drawn cell
 *        by cell, its near trees as instances of their shapes, the farther ones as pictures.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "Config.h"
#include "GlExtra.h"
#include "MeshBuilder.h"
#include "Props.h"

#include <rlgl.h>

#include <algorithm>
#include <cstring>
#include <string>

namespace coldgold
{

namespace
{

constexpr unsigned SampleAlphaToCoverage = 0x809E;   ///< GL_SAMPLE_ALPHA_TO_COVERAGE (the trees' edges, multisampled)

/**
 * @brief A mesh with its repeated vertices merged and drawn by an index (the trees' shapes: a card's corners are
 *        shared by its triangles, so the vertex stage runs half as often per instance).
 * @param[in] m  a mesh built triangle by triangle (freed)
 * @return the same mesh, indexed (as it was if it is too large for 16-bit indices)
 */
Mesh indexed( Mesh m )
{
    if ( m.vertexCount == 0 || m.vertexCount > 65535 ) return m;
    std::vector<unsigned short> index;   // per vertex: the one kept for it

    std::vector<int>            keep;
    auto                        same = [&]( int a, int b )
    {
        return std::memcmp( m.vertices + 3 * a, m.vertices + 3 * b, 3 * sizeof( float ) ) == 0 &&
               std::memcmp( m.normals + 3 * a, m.normals + 3 * b, 3 * sizeof( float ) ) == 0 &&
               std::memcmp( m.texcoords + 2 * a, m.texcoords + 2 * b, 2 * sizeof( float ) ) == 0 &&
               std::memcmp( m.colors + 4 * a, m.colors + 4 * b, 4 ) == 0;
    };
    for ( int v = 0; v < m.vertexCount; ++v )
    {
        int at = -1;
        // A card's corners repeat within its own few triangles: a short look back finds them.
        for ( int k = static_cast<int>( keep.size() ) - 1; k >= 0 && k >= static_cast<int>( keep.size() ) - 12; --k )
            if ( same( keep[k], v ) )
            {
                at = k;
                break;
            }
        if ( at < 0 )
        {
            at = static_cast<int>( keep.size() );
            keep.push_back( v );
        }
        index.push_back( static_cast<unsigned short>( at ) );
    }
    Mesh out = {};
    out.vertexCount = static_cast<int>( keep.size() );
    out.triangleCount = m.vertexCount / 3;
    out.vertices = static_cast<float *>( MemAlloc( out.vertexCount * 3 * sizeof( float ) ) );
    out.normals = static_cast<float *>( MemAlloc( out.vertexCount * 3 * sizeof( float ) ) );
    out.texcoords = static_cast<float *>( MemAlloc( out.vertexCount * 2 * sizeof( float ) ) );
    out.colors = static_cast<unsigned char *>( MemAlloc( out.vertexCount * 4 ) );
    out.indices =
        static_cast<unsigned short *>( MemAlloc( static_cast<unsigned>( index.size() * sizeof( unsigned short ) ) ) );
    for ( int i = 0; i < out.vertexCount; ++i )
    {
        std::memcpy( out.vertices + 3 * i, m.vertices + 3 * keep[i], 3 * sizeof( float ) );
        std::memcpy( out.normals + 3 * i, m.normals + 3 * keep[i], 3 * sizeof( float ) );
        std::memcpy( out.texcoords + 2 * i, m.texcoords + 2 * keep[i], 2 * sizeof( float ) );
        std::memcpy( out.colors + 4 * i, m.colors + 4 * keep[i], 4 );
    }
    std::memcpy( out.indices, index.data(), index.size() * sizeof( unsigned short ) );
    UnloadMesh( m );
    UploadMesh( &out, false );
    return out;
}

}   // namespace

void Renderer::initTrees()
{
    // The atlas of the branches, the tops and the bark (tools/make_trees.py); without it the cards stay a dark green.
    const std::string path = assetsDir() + "/textures/trees/branches.png";
    Image             atlas = FileExists( path.c_str() ) ? LoadImage( path.c_str() ) : Image{};
    if ( atlas.data == nullptr )
    {
        TraceLog( LOG_WARNING, "RENDERER: %s is missing, the trees are plain", path.c_str() );
        atlas = GenImageColor( 8, 8, { 52, 70, 58, 255 } );
    }
    m_treeAtlas = LoadTextureFromImage( atlas );
    UnloadImage( atlas );
    GenTextureMipmaps( &m_treeAtlas );
    SetTextureFilter( m_treeAtlas, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_treeAtlas, TEXTURE_WRAP_CLAMP );

    // The kinds' shapes, and the trees' lit and depth programs once more for drawing them as instances: the same
    // programs, their model matrix an attribute per instance (raylib's DrawMeshInstanced() takes its location from
    // the model matrix's place).
    m_treeShapes.clear();
    for ( int k = 0; k < TreeKinds; ++k )
    {
        MeshBuilder mb;
        buildTreeShape( mb, k );
        m_treeShapes.push_back( indexed( mb.build() ) );
    }
    m_treeNear.assign( TreeKinds, {} );
    const Shader *programs[2] = { &m_litTree, &m_depthTree };
    Material     *materials[2] = { &m_treeMat, &m_treeDepthMat };
    m_litTreeMat = LoadMaterialDefault();
    m_litTreeMat.shader = m_litTree;
    m_litTreeMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    m_depthTreeMat = LoadMaterialDefault();
    m_depthTreeMat.shader = m_depthTree;
    m_depthTreeMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    for ( int i = 0; i < 2; ++i )
    {
        Shader s = *programs[i];
        std::copy( s.locs, s.locs + 32, m_treeLocs[i] );
        m_treeLocs[i][SHADER_LOC_MATRIX_MODEL] = GetShaderLocationAttrib( s, "instanceTransform" );
        s.locs = m_treeLocs[i];
        *materials[i] = LoadMaterialDefault();
        materials[i]->shader = s;
        materials[i]->maps[MATERIAL_MAP_DIFFUSE].texture = m_treeAtlas;
    }
    const int off = 0;
    uniform( "instanced", &off, SHADER_UNIFORM_INT );
    SetShaderValue( m_depth, GetShaderLocation( m_depth, "instanced" ), &off, SHADER_UNIFORM_INT );
    SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &off, SHADER_UNIFORM_INT );

    // The far pictures: each kind's shape drawn once from the side into a slot of its own, its colour only (no
    // light, no wind), on a background of its own green with nothing covering it (the mipmaps fade into it).
    const int slotW = 256, slotH = 512;
    m_treePictures = LoadRenderTexture( slotW * TreeKinds, slotH );
    const float   bake = 1.0f, calm = 0.0f;
    const Vector3 still = { 0.8f, 0.6f, 0.0f };
    const int     tree = static_cast<int>( SurfaceE::TREE );
    uniform( "treeBake", &bake, SHADER_UNIFORM_FLOAT );
    uniform( "treeSway", &still, SHADER_UNIFORM_VEC3 );
    uniform( "time", &calm, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_litTree, m_litTreeMode, &tree, SHADER_UNIFORM_INT );
    BeginTextureMode( m_treePictures );
    ClearBackground( { 58, 74, 62, 0 } );
    rlEnableDepthTest();
    rlDisableBackfaceCulling();
    for ( int k = 0; k < TreeKinds; ++k )
    {
        const TreePictureS p = treePicture( k );
        rlDrawRenderBatchActive();
        rlViewport( k * slotW, 0, slotW, slotH );
        rlMatrixMode( RL_PROJECTION );
        rlLoadIdentity();
        rlOrtho( -p.m_halfWidth, p.m_halfWidth, -p.m_below, p.m_height - p.m_below, 0.1, 10.0 );
        rlMatrixMode( RL_MODELVIEW );
        rlLoadIdentity();
        rlMultMatrixf(
            MatrixToFloat( MatrixLookAt( { 0.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } ) ) );
        DrawMesh( m_treeShapes[k], m_litTreeMat, MatrixIdentity() );
    }
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlDisableDepthTest();
    EndTextureMode();
    const float none = 0.0f;
    uniform( "treeBake", &none, SHADER_UNIFORM_FLOAT );
    GenTextureMipmaps( &m_treePictures.texture );
    SetTextureFilter( m_treePictures.texture, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_treePictures.texture, TEXTURE_WRAP_CLAMP );
    for ( Material *m : { &m_treeMat, &m_treeDepthMat, &m_litTreeMat, &m_depthTreeMat } )
        m->maps[MATERIAL_MAP_SPECULAR].texture = m_treePictures.texture;
}

void Renderer::treeLooks( Vector3 eye, Vector2 band )
{
    m_treeEye = eye;
    m_treeBandNow = band;
    const Vector4 at = { eye.x, eye.y, eye.z, 1.0f };
    uniform( "treeEye", &at, SHADER_UNIFORM_VEC4 );
    uniform( "treeBand", &band, SHADER_UNIFORM_VEC2 );
}

void Renderer::drawRanges( const Mesh &mesh, const Material &material, const Matrix &transform,
                           const std::vector<std::pair<int, int>> &ranges )
{
    // DrawMesh() (raylib 5.5) taken apart: the same uniforms and textures, then one draw per range.
    const Shader &s = material.shader;
    rlEnableShader( s.id );
    if ( s.locs[SHADER_LOC_COLOR_DIFFUSE] != -1 )
    {
        const Color c = material.maps[MATERIAL_MAP_DIFFUSE].color;
        const float v[4] = { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f };
        rlSetUniform( s.locs[SHADER_LOC_COLOR_DIFFUSE], v, SHADER_UNIFORM_VEC4, 1 );
    }
    const Matrix view = rlGetMatrixModelview(), projection = rlGetMatrixProjection();
    const Matrix model = MatrixMultiply( transform, rlGetMatrixTransform() );
    if ( s.locs[SHADER_LOC_MATRIX_VIEW] != -1 ) rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_VIEW], view );
    if ( s.locs[SHADER_LOC_MATRIX_PROJECTION] != -1 )
        rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_PROJECTION], projection );
    if ( s.locs[SHADER_LOC_MATRIX_MODEL] != -1 ) rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_MODEL], model );
    if ( s.locs[SHADER_LOC_MATRIX_NORMAL] != -1 )
        rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_NORMAL], MatrixTranspose( MatrixInvert( model ) ) );
    for ( int i = 0; i < 3; ++i )
        if ( material.maps[i].texture.id > 0 )
        {
            rlActiveTextureSlot( i );
            rlEnableTexture( material.maps[i].texture.id );
            rlSetUniform( s.locs[SHADER_LOC_MAP_DIFFUSE + i], &i, SHADER_UNIFORM_INT, 1 );
        }
    rlEnableVertexArray( mesh.vaoId );
    rlSetUniformMatrix( s.locs[SHADER_LOC_MATRIX_MVP], MatrixMultiply( MatrixMultiply( model, view ), projection ) );
    for ( const auto &[first, count] : ranges ) rlDrawVertexArray( first, count );
    for ( int i = 0; i < 3; ++i )
        if ( material.maps[i].texture.id > 0 )
        {
            rlActiveTextureSlot( i );
            rlDisableTexture();
        }
    rlActiveTextureSlot( 0 );
    rlDisableVertexArray();
    rlDisableShader();
}

void Renderer::drawForest( const Mesh &mesh, const Matrix &transform, Color tint )
{
    // The view's cells: the near trees (within the band's end) as instances of their kinds' shapes, the cells that
    // reach beyond the band's start as their pictures (the shaders hand over between the two, tree by tree). The
    // shadow pass picks for the frame's camera, the wide cascade takes the pictures only (its texels are decimetres).
    const bool depth = m_inShadowPass;
    Material  &plain = depth ? m_depthTreeMat : m_litTreeMat;
    Material  &inst = depth ? m_treeDepthMat : m_treeMat;
    const int  tree = static_cast<int>( SurfaceE::TREE );
    SetShaderValue( depth ? m_depthTree : m_litTree, depth ? m_depthTreeMode : m_litTreeMode, &tree,
                    SHADER_UNIFORM_INT );
    plain.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    inst.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    const MeshCellsS *cells = meshCells( mesh.vaoId );
    if ( !cells )
        DrawMesh( mesh, plain, transform );
    else
    {
        const FrustumS view = frustumOf( MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() ) );
        const Vector3  eye = depth ? m_lastEye : m_treeEye;
        const float    nearStart = depth ? -2.0f : m_treeBandNow.x, nearEnd = depth ? -1.0f : m_treeBandNow.y;
        m_treeRanges.clear();
        m_treeSolid.clear();
        for ( std::vector<Matrix> &n : m_treeNear ) n.clear();
        if ( cells->m_shared > 0 ) ( depth ? m_treeSolid : m_treeRanges ).push_back( { 0, cells->m_shared } );
        // The cells front to back (from the camera, or from the sun in the shadow pass): what lies behind is mostly
        // rejected by the depth test before it is shaded.
        m_treeOrder.clear();
        for ( size_t i = 0; i < cells->m_cells.size(); ++i )
        {
            const MeshCellS &c = cells->m_cells[i];
            if ( !sphereIn( view, c.m_centre, c.m_radius ) ) continue;
            const float key = depth ? -Vector3DotProduct( c.m_centre, m_treeSun ) : Vector3Distance( eye, c.m_centre );
            m_treeOrder.push_back( { key, static_cast<int>( i ) } );
        }
        std::sort( m_treeOrder.begin(), m_treeOrder.end() );
        m_treeNearAt.clear();
        for ( const auto &[key, i] : m_treeOrder )
        {
            const MeshCellS &c = cells->m_cells[i];
            const float      d = Vector3Distance( eye, c.m_centre );
            if ( d + c.m_radius > nearStart )
            {
                // In the shadow map only the trees round the athlete are cut out as in their pictures (the shadows
                // that are seen close); the others cast their outlines whole, which the chip draws far faster.
                const bool cut = !depth || ( !m_inFarPass && Vector3Distance( c.m_centre, m_shadowFocus ) - c.m_radius <
                                                                 m_shadowRadius * 0.5f );
                std::vector<std::pair<int, int>> &to = cut ? m_treeRanges : m_treeSolid;
                if ( !to.empty() && to.back().first + to.back().second == c.m_first )
                    to.back().second += c.m_count;
                else
                    to.push_back( { c.m_first, c.m_count } );
            }
            if ( d - c.m_radius < nearEnd )
                for ( const PlacedS &p : c.m_placed )
                {
                    const float dp = Vector3Distance( eye, p.m_at );
                    if ( dp < nearEnd &&
                         sphereIn( view, p.m_at + Vector3{ 0.0f, p.m_reach * 0.5f, 0.0f }, p.m_reach * 0.6f ) &&
                         p.m_kind >= 0 && p.m_kind < static_cast<int>( m_treeNear.size() ) )
                        m_treeNearAt.push_back( { dp, &p } );
                }
        }
        std::sort( m_treeNearAt.begin(), m_treeNearAt.end(),
                   []( const auto &a, const auto &b ) { return a.first < b.first; } );
        for ( const auto &[dp, p] : m_treeNearAt ) m_treeNear[p->m_kind].push_back( p->m_transform );
        // Multisampled, the cut-outs' edges are shared out among the samples (alpha to coverage, without blending).
        const bool cover = !depth && m_toTarget && m_msSamples > 0 && !m_inMirrorPass;
        if ( cover )
        {
            rlDrawRenderBatchActive();
            const float on = 1.0f;
            uniform( "treeCover", &on, SHADER_UNIFORM_FLOAT );
            glExtra().enable( SampleAlphaToCoverage );
            rlDisableColorBlend();
        }
        if ( !m_treeRanges.empty() ) drawRanges( mesh, plain, transform, m_treeRanges );
        if ( !m_treeSolid.empty() )
        {
            SetShaderValue( m_depth, m_depthMode, &tree, SHADER_UNIFORM_INT );
            drawRanges( mesh, m_depthMat, transform, m_treeSolid );
        }
        const int on = 1, off = 0;
        if ( depth )
            SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &on, SHADER_UNIFORM_INT );
        else
            uniform( "instanced", &on, SHADER_UNIFORM_INT );
        for ( size_t k = 0; k < m_treeNear.size(); ++k )
            if ( !m_treeNear[k].empty() )
                DrawMeshInstanced( m_treeShapes[k], inst, m_treeNear[k].data(),
                                   static_cast<int>( m_treeNear[k].size() ) );
        if ( depth )
            SetShaderValue( m_depthTree, GetShaderLocation( m_depthTree, "instanced" ), &off, SHADER_UNIFORM_INT );
        else
            uniform( "instanced", &off, SHADER_UNIFORM_INT );
        if ( cover )
        {
            const float none = 0.0f;
            uniform( "treeCover", &none, SHADER_UNIFORM_FLOAT );
            glExtra().disable( SampleAlphaToCoverage );
            rlEnableColorBlend();
        }
    }
    rlEnableBackfaceCulling();
}

}   // namespace coldgold
