/**
 * @file CrowdKit.cpp
 * @brief The crowd's shared kit: the dressed bodies, the baked animation, the far pictures, the flags, the programs.
 * @author Rene Weller
 */
#include "Crowd.h"

#include "CrowdShaders.h"
#include "DiskCache.h"
#include "LoadTimes.h"
#include "Nations.h"
#include "Shaders.h"
#include "Simplify.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <future>
#include <map>
#include <tuple>

namespace coldgold
{

namespace
{

/** @brief A vertex of the crowd's meshes (CrowdVs's attributes 0 .. 5). */
struct VertexS
{
    float m_pos[3];       ///< the rest pose
    float m_uv[2];        ///< texture coordinates
    float m_normal[3];    ///< normal
    float m_bones[4];     ///< bone indices
    float m_weights[4];   ///< their weights
    float m_part[2];      ///< CrowdPartE, how far along a cloth (0 at what holds it .. 1)
};

/** @brief Two bones and the second's share. */
struct BindS
{
    int   m_a = 0;      ///< the first bone
    int   m_b = 0;      ///< the second
    float m_w = 0.0f;   ///< the second's weight
};

/** @brief Collects the dressed body: the body's own triangles, then every thing it may carry. */
class Dresser
{
public:
    std::vector<VertexS>  m_v;   ///< vertices
    std::vector<unsigned> m_i;   ///< three a triangle

    /**
     * @brief A vertex.
     * @param[in] p      position
     * @param[in] n      normal
     * @param[in] uv     texture coordinates
     * @param[in] b      its bones
     * @param[in] part   what it belongs to
     * @param[in] cloth  how far along a cloth
     * @return its index
     */
    unsigned add( Vector3 p, Vector3 n, Vector2 uv, BindS b, CrowdPartE part, float cloth )
    {
        VertexS v = { { p.x, p.y, p.z },
                      { uv.x, uv.y },
                      { n.x, n.y, n.z },
                      { static_cast<float>( b.m_a ), static_cast<float>( b.m_b ), 0.0f, 0.0f },
                      { 1.0f - b.m_w, b.m_w, 0.0f, 0.0f },
                      { static_cast<float>( part ), cloth } };
        m_v.push_back( v );
        return static_cast<unsigned>( m_v.size() - 1 );
    }

    /**
     * @brief A surface over a grid of (u, v) in 0 .. 1, its normals from its own slopes.
     * @param[in] nu       cells along u
     * @param[in] nv       cells along v
     * @param[in] at       the point at (u, v)
     * @param[in] bind     the bones at a point
     * @param[in] part     what it belongs to
     * @param[in] cloth    how far along a cloth at (u, v) (null: 0)
     * @param[in] face     the side it shows (zero: the one u x v points to); two-sided cloth turns it to this side
     * @param[in] twoSided the back too
     */
    template <class At, class Bind, class Cloth>
    void grid( int nu, int nv, At at, Bind bind, CrowdPartE part, Cloth cloth, Vector3 face, bool twoSided )
    {
        for ( int side = 0; side < ( twoSided ? 2 : 1 ); ++side )
        {
            const unsigned first = static_cast<unsigned>( m_v.size() );
            for ( int j = 0; j <= nv; ++j )
                for ( int i = 0; i <= nu; ++i )
                {
                    const float   u = static_cast<float>( i ) / nu, v = static_cast<float>( j ) / nv;
                    const float   e = 1e-3f;
                    const Vector3 p = at( u, v );
                    const Vector3 du = at( std::min( u + e, 1.0f ), v ) - at( std::max( u - e, 0.0f ), v );
                    const Vector3 dv = at( u, std::min( v + e, 1.0f ) ) - at( u, std::max( v - e, 0.0f ) );
                    Vector3       n = Vector3CrossProduct( du, dv );
                    // At a pole of a sphere (all u at one point): away from the next ring.
                    if ( Vector3Length( n ) < 1e-9f )
                        n = Vector3Subtract( p, at( u, v < 0.5f ? v + 0.05f : v - 0.05f ) );
                    n = Vector3Normalize( n );
                    if ( Vector3Length( face ) > 0.0f && Vector3DotProduct( n, face ) < 0.0f ) n = Vector3Negate( n );
                    if ( side == 1 ) n = Vector3Negate( n );
                    add( p, n, { u, v }, bind( p ), part, cloth( u, v ) );
                }
            // The winding as the normal says.
            const Vector3 p0 = at( 0.25f, 0.25f ), p1 = at( 0.5f, 0.25f ), p2 = at( 0.5f, 0.5f );
            const Vector3 n0 = { m_v[first + ( nv / 2 ) * ( nu + 1 ) + nu / 2].m_normal[0],
                                 m_v[first + ( nv / 2 ) * ( nu + 1 ) + nu / 2].m_normal[1],
                                 m_v[first + ( nv / 2 ) * ( nu + 1 ) + nu / 2].m_normal[2] };
            const bool    flip = Vector3DotProduct( Vector3CrossProduct( p1 - p0, p2 - p0 ), n0 ) < 0.0f;
            for ( int j = 0; j < nv; ++j )
                for ( int i = 0; i < nu; ++i )
                {
                    const unsigned a = first + j * ( nu + 1 ) + i, b = a + 1, c = a + nu + 2, d = a + nu + 1;
                    if ( flip )
                        m_i.insert( m_i.end(), { a, c, b, a, d, c } );
                    else
                        m_i.insert( m_i.end(), { a, b, c, a, c, d } );
                }
        }
    }

    /**
     * @brief A box.
     * @param[in] c     centre
     * @param[in] h     half sizes
     * @param[in] bind  its bones
     * @param[in] part  what it belongs to
     */
    void box( Vector3 c, Vector3 h, BindS bind, CrowdPartE part )
    {
        const Vector3 axes[3] = { { h.x, 0, 0 }, { 0, h.y, 0 }, { 0, 0, h.z } };
        for ( int a = 0; a < 3; ++a )
            for ( float s : { -1.0f, 1.0f } )
            {
                const Vector3 n = axes[a] * s, e1 = axes[( a + 1 ) % 3], e2 = axes[( a + 2 ) % 3];
                auto          at = [&]( float u, float v )
                { return c + n + e1 * ( u * 2.0f - 1.0f ) + e2 * ( v * 2.0f - 1.0f ); };
                grid(
                    1, 1, at, [&]( Vector3 ) { return bind; }, part, []( float, float ) { return 0.0f; },
                    Vector3Normalize( n ), false );
            }
    }
};

/**
 * @brief The body clothed: the hero's muscles smoothed away where the clothes lie (Taubin's smoothing, which keeps
 *        the size), the normals made again from the smoothed shape; the head and the face stay as modelled.
 * @param[in,out] pos     the vertices (split at the texture's seams: welded for this)
 * @param[in,out] nrm     their normals
 * @param[in]     tris    three vertex indices a triangle
 * @param[in]     smooth  how much each vertex is smoothed (0 .. 1)
 */
void tailor( std::vector<Vector3> &pos, std::vector<Vector3> &nrm, const std::vector<unsigned> &tris,
             const std::vector<float> &smooth )
{
    std::map<std::tuple<float, float, float>, int> weldOf;
    std::vector<int>                               weld( pos.size() );
    std::vector<Vector3>                           P;
    std::vector<float>                             S;
    for ( size_t i = 0; i < pos.size(); ++i )
    {
        auto it = weldOf.emplace( std::make_tuple( pos[i].x, pos[i].y, pos[i].z ), static_cast<int>( P.size() ) ).first;
        if ( it->second == static_cast<int>( P.size() ) ) P.push_back( pos[i] ), S.push_back( smooth[i] );
        weld[i] = it->second;
        S[weld[i]] = std::min( S[weld[i]], smooth[i] );
    }
    std::vector<std::vector<int>> next( P.size() );
    for ( size_t t = 0; t + 2 < tris.size(); t += 3 )
        for ( int k = 0; k < 3; ++k )
        {
            const int a = weld[tris[t + k]], b = weld[tris[t + ( k + 1 ) % 3]];
            next[a].push_back( b );
            next[b].push_back( a );
        }
    for ( auto &n : next )
    {
        std::sort( n.begin(), n.end() );
        n.erase( std::unique( n.begin(), n.end() ), n.end() );
    }
    std::vector<Vector3> Q( P.size() );
    for ( int round = 0; round < 12; ++round )
    {
        const float f = round % 2 == 0 ? 0.55f : -0.58f;   // shrink, then grow back a little more
        for ( size_t i = 0; i < P.size(); ++i )
        {
            Vector3 mean = { 0.0f, 0.0f, 0.0f };
            for ( int j : next[i] ) mean = mean + P[j];
            Q[i] = next[i].empty() ? P[i] : P[i] + ( mean * ( 1.0f / next[i].size() ) - P[i] ) * ( f * S[i] );
        }
        P.swap( Q );
    }
    std::vector<Vector3> N( P.size(), { 0.0f, 0.0f, 0.0f } );
    for ( size_t t = 0; t + 2 < tris.size(); t += 3 )
    {
        const int     a = weld[tris[t]], b = weld[tris[t + 1]], c = weld[tris[t + 2]];
        const Vector3 n = Vector3CrossProduct( P[b] - P[a], P[c] - P[a] );
        N[a] = N[a] + n, N[b] = N[b] + n, N[c] = N[c] + n;
    }
    for ( size_t i = 0; i < pos.size(); ++i )
    {
        const int w = weld[i];
        pos[i] = P[w];
        if ( S[w] > 0.0f && Vector3Length( N[w] ) > 1e-9f )
            nrm[i] = Vector3Normalize( Vector3Lerp( nrm[i], Vector3Normalize( N[w] ), std::min( S[w] * 2.0f, 1.0f ) ) );
    }
}

/**
 * @brief Paints a knitted scarf's pattern: blocks of the nation's colours along it, fringes at its ends.
 * @param[in,out] image  the picture
 * @param[in]     area   where
 * @param[in]     code   the nation
 */
void paintScarf( Image &image, Rectangle area, const std::string &code )
{
    const NationS &n = nation( code );
    Color         *px = static_cast<Color *>( image.data );
    for ( int j = 0; j < static_cast<int>( area.height ); ++j )
        for ( int i = 0; i < static_cast<int>( area.width ); ++i )
        {
            const float u = ( i + 0.5f ) / area.width, v = ( j + 0.5f ) / area.height;
            // Along the scarf: colour blocks; across: a thin line near both edges; the knit's rows.
            const int block = static_cast<int>( u * 9.0f ) % 3;
            Color     c = n.m_colors[block];
            if ( std::fabs( v - 0.5f ) > 0.36f && std::fabs( v - 0.5f ) < 0.42f ) c = n.m_colors[( block + 1 ) % 3];
            if ( u < 0.03f || u > 0.97f ) c = mixColor( c, { 240, 240, 240, 255 }, 0.5f );
            c = scaleColor( c, ( ( i / 2 ) % 2 ) ? 0.94f : 1.0f );
            px[( static_cast<int>( area.y ) + j ) * image.width + static_cast<int>( area.x ) + i] = c;
        }
}

}   // namespace

CrowdKit &CrowdKit::get( const Figure &figure )
{
    static CrowdKit kit;
    static bool     tried = false;
    if ( !tried && figure.ready() )
    {
        tried = true;
        const double t0 = GetTime();
        loadMark( "crowd kit: start" );
        kit.m_ready = kit.build( figure );
        loadMark( "crowd kit: built" );
        TraceLog( LOG_INFO, "COLDGOLD: the crowd's kit %s in %.0f ms", kit.m_ready ? "made" : "failed",
                  ( GetTime() - t0 ) * 1000.0 );
    }
    return kit;
}

void CrowdKit::attach( Renderer &r )
{
    if ( !m_ready || m_attached ) return;
    m_attached = true;
    r.addLitProgram( m_body );
    r.addLitProgram( m_picture );
}

namespace
{

/**
 * @brief simplifyMesh() with a memory on disk: the collapse of one body takes 70 to 120 ms on a PC (several times that
 *        on the Steam Deck) and six of them were the biggest part of the crowd kit's second. Its result depends on
 *        its inputs alone, so it is kept under a hash of them (and of SimplifyVersion).
 * @param[in] pos     the vertices' positions
 * @param[in] tris    three vertex indices per triangle
 * @param[in] target  about so many triangles at the end
 * @return the triangles that stay
 */
std::vector<unsigned> simplifyCached( const std::vector<Vector3> &pos, const std::vector<unsigned> &tris, size_t target )
{
    CacheKey key;
    key.add( SimplifyVersion );
    key.add( static_cast<std::uint64_t>( target ) );
    key.addAll( pos );
    key.addAll( tris );
    std::vector<unsigned char> bytes;
    if ( cacheRead( "simplify", key.value(), bytes ) && bytes.size() % ( 3 * sizeof( unsigned ) ) == 0 )
    {
        std::vector<unsigned> out( bytes.size() / sizeof( unsigned ) );
        std::memcpy( out.data(), bytes.data(), bytes.size() );
        if ( std::all_of( out.begin(), out.end(), [&]( unsigned i ) { return i < pos.size(); } ) ) return out;
    }
    std::vector<unsigned> out = simplifyMesh( pos, tris, target );
    cacheWrite( "simplify", key.value(), out.data(), out.size() * sizeof( unsigned ) );
    return out;
}

}   // namespace

namespace
{

/** @brief A body's mesh tailored to winter clothes and cut down to a level's triangles: the CPU's part of dress(). */
struct BodyCutS
{
    std::vector<Vector3>  m_pos;       ///< positions
    std::vector<Vector3>  m_nrm;       ///< normals
    std::vector<float>    m_inflate;   ///< how far the clothes stand off the skin there
    std::vector<unsigned> m_tris;      ///< three vertex indices a triangle
};

/**
 * @param[in] m  a body
 * @return its skinned mesh with the most vertices (the eyes and brows are left out: hats and distance), or null
 */
const Mesh *bodyMesh( const SkinModel &m )
{
    int best = -1;
    for ( int i = 0; i < m.m_body.meshCount; ++i )
        if ( m.m_body.meshes[i].boneWeights &&
             ( best < 0 || m.m_body.meshes[i].vertexCount > m.m_body.meshes[best].vertexCount ) )
            best = i;
    return best < 0 ? nullptr : &m.m_body.meshes[best];
}

/**
 * @brief Tailors a body and cuts its triangles down (it reads the mesh only: any thread may do it).
 * @param[in] b              the body's mesh
 * @param[in] female         her proportions
 * @param[in] bodyTriangles  about so many triangles (0: all)
 * @return the cut body
 */
BodyCutS cutBody( const Mesh *b, bool female, int bodyTriangles )
{
    BodyCutS cut;
    std::vector<Vector3> &pos = cut.m_pos, &nrm = cut.m_nrm;
    std::vector<float>   &inflate = cut.m_inflate;
    std::vector<unsigned> &tris = cut.m_tris;
    pos.resize( b->vertexCount );
    for ( int i = 0; i < b->vertexCount; ++i )
        pos[i] = { b->vertices[i * 3], b->vertices[i * 3 + 1], b->vertices[i * 3 + 2] };
    for ( int t = 0; t < b->triangleCount * 3; ++t )
        tris.push_back( b->indices ? b->indices[t] : static_cast<unsigned>( t ) );
    // Winter clothes over the hero's body: the muscles smoothed away under the jacket and the trousers, and how far
    // the clothes stand off the skin (the shader pushes the body out along its normals by that, times the
    // spectator's girth): a padded jacket, puffiest round the belly, its collar, hem and cuffs where the padding
    // ends; trousers, gloves, boots thinner.
    nrm.resize( b->vertexCount );
    inflate.resize( b->vertexCount );
    std::vector<float> smooth( b->vertexCount );
    for ( int i = 0; i < b->vertexCount; ++i )
    {
        nrm[i] = { b->normals[i * 3], b->normals[i * 3 + 1], b->normals[i * 3 + 2] };
        const float y = pos[i].y / ( female ? 0.977f : 1.0f ), ax = std::fabs( pos[i].x ) / ( female ? 0.91f : 1.0f );
        if ( y > 1.52f + 0.6f * std::max( ax - 0.07f, 0.0f ) )
            smooth[i] = 0.0f, inflate[i] = 0.0f;
        else if ( ax > 0.665f )
            smooth[i] = 0.4f, inflate[i] = 0.006f;
        else if ( y < 0.13f )
            smooth[i] = 0.3f, inflate[i] = 0.012f;
        else if ( y < 0.975f )
            smooth[i] = 1.0f, inflate[i] = 0.014f;
        else
            smooth[i] = 1.0f,
            inflate[i] =
                ax > 0.24f ? 0.022f : 0.026f + 0.018f * std::max( 1.0f - std::fabs( y - 1.10f ) / 0.16f, 0.0f );
    }
    tailor( pos, nrm, tris, smooth );
    if ( bodyTriangles > 0 ) tris = simplifyCached( pos, tris, bodyTriangles );
    return cut;
}

/** @brief The cuts being made on other threads (CrowdKit::build() starts them), by mesh, sex and triangles. */
std::map<std::tuple<const Mesh *, bool, int>, std::future<BodyCutS>> &pendingCuts()
{
    static std::map<std::tuple<const Mesh *, bool, int>, std::future<BodyCutS>> cuts;
    return cuts;
}

/** @brief Starts a cut on a thread of its own (dress() takes it from there). */
void prefetchCut( const Mesh *b, bool female, int bodyTriangles )
{
    if ( b ) pendingCuts()[{ b, female, bodyTriangles }] = std::async( std::launch::async, cutBody, b, female, bodyTriangles );
}

/** @brief A cut: the one made meanwhile, else made now. */
BodyCutS takeCut( const Mesh *b, bool female, int bodyTriangles )
{
    auto it = pendingCuts().find( { b, female, bodyTriangles } );
    if ( it == pendingCuts().end() ) return cutBody( b, female, bodyTriangles );
    BodyCutS cut = it->second.get();
    pendingCuts().erase( it );
    return cut;
}

}   // namespace

CrowdKit::GpuMeshS CrowdKit::dress( const SkinModel &m, bool female, bool simple, int bodyTriangles )
{
    const Mesh *body = bodyMesh( m );
    if ( !body ) return {};
    const Mesh &b = *body;
    BodyCutS    cut = takeCut( body, female, bodyTriangles );
    std::vector<Vector3> &pos = cut.m_pos, &nrm = cut.m_nrm;
    std::vector<float>   &inflate = cut.m_inflate;
    std::vector<unsigned> &tris = cut.m_tris;
    Dresser          d;
    std::vector<int> map( b.vertexCount, -1 );
    for ( unsigned idx : tris )
    {
        if ( map[idx] < 0 )
        {
            map[idx] = static_cast<int>( d.m_v.size() );
            VertexS v = {};
            v.m_pos[0] = pos[idx].x, v.m_pos[1] = pos[idx].y, v.m_pos[2] = pos[idx].z;
            v.m_normal[0] = nrm[idx].x, v.m_normal[1] = nrm[idx].y, v.m_normal[2] = nrm[idx].z;
            v.m_part[1] = inflate[idx];
            v.m_uv[0] = b.texcoords[idx * 2], v.m_uv[1] = b.texcoords[idx * 2 + 1];
            for ( int k = 0; k < 4; ++k )
            {
                v.m_bones[k] = static_cast<float>( b.boneIds[idx * 4 + k] );
                v.m_weights[k] = b.boneWeights[idx * 4 + k];
            }
            d.m_v.push_back( v );
        }
        d.m_i.push_back( static_cast<unsigned>( map[idx] ) );
    }

    // The head's measures for the hat (the skull above the eyes), the neck's for the scarf, the chest's front.
    const int   head = m.head(), neck = m.bone( "neck_01" ), spine = m.bone( "spine_03" );
    const float headY = m.bindPose( head ).translation.y, neckY = m.bindPose( neck ).translation.y - 0.025f;
    Vector3     lo = { 1e9f, 1e9f, 1e9f }, hi = { -1e9f, -1e9f, -1e9f };
    Vector2     neckLo = { 1e9f, 1e9f }, neckHi = { -1e9f, -1e9f };
    float       chestZ = 0.0f;
    for ( int i = 0; i < b.vertexCount; ++i )
    {
        const Vector3 p = pos[i];
        float         w = 0.0f;
        for ( int k = 0; k < 4; ++k )
            if ( b.boneIds[i * 4 + k] == head ) w += b.boneWeights[i * 4 + k];
        if ( w > 0.5f && p.y > headY + 0.07f ) lo = Vector3Min( lo, p ), hi = Vector3Max( hi, p );
        if ( w > 0.5f ) hi.y = std::max( hi.y, p.y );
        if ( std::fabs( p.y - neckY ) < 0.012f && std::fabs( p.x ) < 0.12f )
            neckLo = Vector2Min( neckLo, { p.x, p.z } ), neckHi = Vector2Max( neckHi, { p.x, p.z } );
        if ( p.y > neckY - 0.30f && p.y < neckY - 0.12f && std::fabs( p.x ) < 0.15f ) chestZ = std::max( chestZ, p.z );
    }
    const BindS   onHead = { head, head, 0.0f };
    const float   top = hi.y + 0.012f, ry = 0.11f, cy = top - ry;
    const Vector3 hc = { ( lo.x + hi.x ) * 0.5f, cy, ( lo.z + hi.z ) * 0.5f };
    const float   rx = ( hi.x - lo.x ) * 0.5f + 0.013f, rz = ( hi.z - lo.z ) * 0.5f + 0.013f;
    auto          none = []( float, float ) { return 0.0f; };
    // The bobble hat: a dome over the skull, its brim just above the brows and lower at the back, turned up.
    d.grid(
        simple ? 12 : 24, simple ? 5 : 8,
        [&]( float u, float v )
        {
            const float a = u * 2.0f * Pi;
            const float brim = lerpf( top - 0.135f, top - 0.087f, 0.5f + 0.5f * std::cos( a ) );
            const float phiB = std::acos( clampf( ( brim - cy ) / ry, -1.0f, 1.0f ) );
            const float phi = phiB * ( 1.0f - v );
            const float fold = v < 0.25f ? 1.05f : 1.0f;
            return Vector3{ hc.x + rx * fold * std::sin( phi ) * std::sin( a ), cy + ry * std::cos( phi ),
                            hc.z + rz * fold * std::sin( phi ) * std::cos( a ) };
        },
        [&]( Vector3 ) { return onHead; }, CrowdPartE::BOBBLE_HAT, none, Vector3{ 0, 0, 0 }, false );
    // The bobble.
    d.grid(
        simple ? 6 : 8, simple ? 4 : 6,
        [&]( float u, float v )
        {
            const float a = u * 2.0f * Pi, p = Pi * ( 1.0f - v );
            return Vector3{ hc.x + 0.043f * std::sin( p ) * std::sin( a ), top + 0.028f + 0.043f * std::cos( p ),
                            hc.z + 0.043f * std::sin( p ) * std::cos( a ) };
        },
        [&]( Vector3 ) { return onHead; }, CrowdPartE::BOBBLE, none, Vector3{ 0, 0, 0 }, false );
    // The scarf: a thick roll round the neck and its two ends down the chest.
    const Vector2 nc = { ( neckLo.x + neckHi.x ) * 0.5f, ( neckLo.y + neckHi.y ) * 0.5f };
    const Vector2 nr = { ( neckHi.x - neckLo.x ) * 0.5f + 0.035f, ( neckHi.y - neckLo.y ) * 0.5f + 0.035f };
    const BindS   onNeck = { neck, spine, 0.5f }, onChest = { spine, spine, 0.0f };
    d.grid(
        simple ? 10 : 18, simple ? 4 : 6,
        [&]( float u, float v )
        {
            const float   a = u * 2.0f * Pi, t = v * 2.0f * Pi;
            const Vector3 out = Vector3Normalize( { std::sin( a ), 0.0f, std::cos( a ) } );
            return Vector3{ nc.x + nr.x * std::sin( a ), neckY, nc.y + nr.y * std::cos( a ) } +
                   out * ( 0.032f * std::cos( t ) ) + Vector3{ 0.0f, 0.042f * std::sin( t ), 0.0f };
        },
        [&]( Vector3 ) { return onNeck; }, CrowdPartE::SCARF, none, Vector3{ 0, 0, 0 }, false );
    for ( int k = 0; k < 2; ++k )
        d.grid(
            simple ? 1 : 2, simple ? 3 : 5,
            [&]( float u, float v )
            {
                const float   x0 = 0.035f + k * 0.065f;
                const Vector3 a = { x0 + ( u - 0.5f ) * 0.075f, neckY - 0.02f, nc.y + nr.y + 0.01f };
                const Vector3 b = { x0 + 0.03f + ( u - 0.5f ) * 0.075f, neckY - 0.30f - k * 0.05f, chestZ + 0.025f };
                return Vector3Lerp( a, b, v );
            },
            [&]( Vector3 ) { return onChest; }, CrowdPartE::SCARF, none, Vector3{ 0, 0, 1 }, true );

    // The hands' grips in the rest pose: a little along the fingers and under the palm (the palm faces down).
    Vector3 grip[2];
    int     hand[2];
    for ( int k = 0; k < 2; ++k )
    {
        const std::string sfx = k == 0 ? "_l" : "_r";
        hand[k] = m.bone( "hand" + sfx );
        const Vector3 h = m.bindPose( hand[k] ).translation, f = m.bindPose( m.bone( "middle_01" + sfx ) ).translation;
        grip[k] = h + Vector3Normalize( f - h ) * 0.07f + Vector3{ 0.0f, -0.035f, 0.0f };
    }
    const BindS inRight = { hand[1], hand[1], 0.0f };
    // The flag: a pole through the right fist (along the thumb, +z in the rest pose), the cloth from its top
    // outwards under the palm (the body's left once it is held up).
    d.grid(
        simple ? 4 : 6, 1,
        [&]( float u, float v )
        {
            const float a = u * 2.0f * Pi;
            return grip[1] + Vector3{ 0.012f * std::cos( a ), 0.012f * std::sin( a ), lerpf( -0.30f, 1.30f, v ) };
        },
        [&]( Vector3 ) { return inRight; }, CrowdPartE::POLE, none, Vector3{ 0, 0, 0 }, false );
    d.grid(
        simple ? 4 : 6, simple ? 3 : 4, [&]( float u, float v )
        { return grip[1] + Vector3{ 0.0f, -0.012f - 0.62f * u, lerpf( 1.28f, 0.86f, v ) }; }, [&]( Vector3 )
        { return inRight; }, CrowdPartE::FLAG, []( float u, float ) { return u; }, Vector3{ 1, 0, 0 }, true );
    // The phone in the right palm, its long side along the thumb.
    d.box( grip[1] + Vector3{ 0.0f, -0.01f, 0.03f }, { 0.036f, 0.005f, 0.075f }, inRight, CrowdPartE::PHONE );
    // The banner and the held scarf between both hands: between the grips the weights go over from one hand to the
    // other, so whatever the hands do it hangs between them; past the grips it rides on its hand.
    auto between = [&]( Vector3 p )
    { return BindS{ hand[1], hand[0], clampf( ( p.x - grip[1].x ) / ( grip[0].x - grip[1].x ), 0.0f, 1.0f ) }; };
    const float x0 = grip[1].x - 0.28f, x1 = grip[0].x + 0.28f;
    d.grid(
        simple ? 8 : 16, simple ? 2 : 3,
        [&]( float u, float v ) { return Vector3{ lerpf( x0, x1, u ), grip[1].y - 0.02f - 0.56f * v, grip[1].z }; },
        between, CrowdPartE::BANNER, none, Vector3{ 0, 0, 1 }, true );
    d.grid(
        simple ? 4 : 6, simple ? 1 : 2,
        [&]( float u, float v )
        {
            const float a = u * 2.0f * Pi;
            return Vector3{ lerpf( x0, x1, v ), grip[1].y + 0.012f * std::cos( a ),
                            grip[1].z + 0.012f * std::sin( a ) };
        },
        between, CrowdPartE::BANNER, none, Vector3{ 0, 0, 0 }, false );
    // The held scarf: stretched between the grips, its ends hanging from the hands.
    const float sw = 0.17f, hang = 0.34f, total = 2.0f * hang + ( grip[0].x - grip[1].x );
    d.grid(
        simple ? 6 : 12, 1,
        [&]( float u, float v ) { return Vector3{ lerpf( grip[1].x, grip[0].x, u ), grip[1].y - sw * v, grip[1].z }; },
        between, CrowdPartE::HELD, none, Vector3{ 0, 0, 1 }, true );
    for ( int k = 0; k < 2; ++k )
    {
        const BindS inHand = { hand[k], hand[k], 0.0f };
        const float side = k == 0 ? 1.0f : -1.0f;
        d.grid(
            1, simple ? 2 : 3,
            [&]( float u, float v ) { return grip[k] + Vector3{ side * sw * u, -hang * v, 0.012f }; },
            [&]( Vector3 ) { return inHand; }, CrowdPartE::HELD, none, Vector3{ 0, 0, 1 }, true );
    }
    // The held scarf's pattern runs along its whole length: across the middle, then down each end.
    for ( size_t i = 0; i < d.m_v.size(); ++i )
    {
        VertexS &v = d.m_v[i];
        if ( static_cast<int>( v.m_part[0] + 0.5f ) != static_cast<int>( CrowdPartE::HELD ) ) continue;
        const float x = v.m_pos[0], y = grip[1].y - v.m_pos[1];
        float       along;
        if ( x < grip[1].x - 1e-3f || ( std::fabs( x - grip[1].x ) < sw + 1e-3f && y > sw + 1e-3f && x < 0.0f ) )
            along = hang - std::min( y, hang );
        else if ( x > grip[0].x + 1e-3f || ( y > sw + 1e-3f && x > 0.0f ) )
            along = total - hang + std::min( y, hang );
        else
            along = hang + ( x - grip[1].x );
        v.m_uv[0] = along / total;
        v.m_uv[1] = clampf( y / sw, 0.0f, 1.0f );
    }
    // The banner shows the flag the right way round from the front: its hoist on the viewer's left.
    for ( VertexS &v : d.m_v )
        if ( static_cast<int>( v.m_part[0] + 0.5f ) == static_cast<int>( CrowdPartE::BANNER ) )
            v.m_uv[0] = ( v.m_pos[0] - x0 ) / ( x1 - x0 ),
            v.m_uv[1] = clampf( ( grip[1].y - 0.02f - v.m_pos[1] ) / 0.56f, 0.0f, 1.0f );

    // Up to the graphics card.
    GpuMeshS g;
    g.m_vao = rlLoadVertexArray();
    rlEnableVertexArray( g.m_vao );
    g.m_vbo = rlLoadVertexBuffer( d.m_v.data(), static_cast<int>( d.m_v.size() * sizeof( VertexS ) ), false );
    const int stride = sizeof( VertexS );
    rlSetVertexAttribute( 0, 3, RL_FLOAT, false, stride, offsetof( VertexS, m_pos ) );
    rlSetVertexAttribute( 1, 2, RL_FLOAT, false, stride, offsetof( VertexS, m_uv ) );
    rlSetVertexAttribute( 2, 3, RL_FLOAT, false, stride, offsetof( VertexS, m_normal ) );
    rlSetVertexAttribute( 3, 4, RL_FLOAT, false, stride, offsetof( VertexS, m_bones ) );
    rlSetVertexAttribute( 4, 4, RL_FLOAT, false, stride, offsetof( VertexS, m_weights ) );
    rlSetVertexAttribute( 5, 2, RL_FLOAT, false, stride, offsetof( VertexS, m_part ) );
    for ( int a = 0; a < 6; ++a ) rlEnableVertexAttribute( a );
    std::vector<unsigned short> idx( d.m_i.begin(), d.m_i.end() );
    g.m_ebo = rlLoadVertexBufferElement( idx.data(), static_cast<int>( idx.size() * sizeof( unsigned short ) ), false );
    g.m_count = static_cast<int>( idx.size() );
    rlDisableVertexArray();
    TraceLog( LOG_INFO, "COLDGOLD: crowd body %s%s: %d vertices, %d triangles", female ? "female" : "male",
              simple ? " (simple)" : "", static_cast<int>( d.m_v.size() ), g.m_count / 3 );
    return g;
}

void CrowdKit::bake( const Figure &figure )
{
    // The clips: the library's at their own length; the hand-made ones on the idle stance, which they repeat on a
    // beat dividing its length (the clap five times, the cheer four, the flag twice); the wave once.
    const SkinModel &m0 = figure.body( 0 );
    const float      idle = m0.length( figure.idleClip( 0 ) );
    auto             lib = [&]( const char *name )
    {
        const int c = m0.clip( name );
        return c >= 0 ? m0.length( c ) : idle;
    };
    struct
    {
        float m_length;
        float m_period;
        int   m_pictures;
    } spec[CrowdClips] = { { idle, idle, 3 },
                           { lib( "Idle_Talking_Loop" ), lib( "Idle_Talking_Loop" ), 4 },
                           { lib( "Idle_FoldArms_Loop" ), lib( "Idle_FoldArms_Loop" ), 3 },
                           { lib( "Idle_TalkingPhone_Loop" ), lib( "Idle_TalkingPhone_Loop" ), 4 },
                           { idle, idle, 3 },
                           { idle, idle / 5.0f, 6 },
                           { idle, idle / 4.0f, 6 },
                           { idle, idle / 4.0f, 6 },
                           { idle, idle, 3 },
                           { idle, idle / 2.0f, 6 },
                           { idle, idle, 3 },
                           { idle, idle / 2.0f, 6 },
                           { 1.6f, 1.6f, 8 } };
    int row = 0, cell = 0;
    for ( int b = 0; b < 2; ++b )
        for ( int c = 0; c < CrowdClips; ++c )
        {
            ClipS &k = m_clip[c];
            k.m_length = spec[c].m_length;
            k.m_period = spec[c].m_period;
            k.m_pictures = spec[c].m_pictures;
            k.m_loop = c != static_cast<int>( CrowdClipE::WAVE );
            k.m_frames = static_cast<int>( std::round( k.m_length * BakeRate ) ) + 1;
            k.m_row[b] = row;
            row += k.m_frames;
            const bool twoItems =
                c == static_cast<int>( CrowdClipE::HOLD2 ) || c == static_cast<int>( CrowdClipE::RAISE2 );
            for ( int v = 0; v < ( twoItems ? 2 : 1 ); ++v )
            {
                k.m_cell[b][v] = cell;
                cell += k.m_pictures;
            }
            if ( !twoItems ) k.m_cell[b][1] = k.m_cell[b][0];
        }
    m_pictureFrames = cell;

    // Every frame's skin matrices, three rows of each, a row of the texture a frame.
    const int bones = figure.body( 0 ).bones();
    m_boneW = bones * 3;
    m_boneH = row;
    std::vector<float>     texels( static_cast<size_t>( m_boneW ) * m_boneH * 4, 0.0f );
    std::vector<Transform> pose;
    std::vector<Matrix>    skin;
    for ( int b = 0; b < 2; ++b )
    {
        const SkinModel &m = figure.body( b );
        int clips[4] = { figure.idleClip( b ), m.clip( "Idle_Talking_Loop" ), m.clip( "Idle_FoldArms_Loop" ),
                         m.clip( "Idle_TalkingPhone_Loop" ) };
        for ( int &c : clips )
            if ( c < 0 ) c = figure.idleClip( b );
        for ( int c = 0; c < CrowdClips; ++c )
        {
            const ClipS &k = m_clip[c];
            for ( int f = 0; f < k.m_frames; ++f )
            {
                // A loop's last row is its first again, so the texture's blending between rows closes it.
                const float t = k.m_loop ? k.m_length * f / ( k.m_frames - 1 ) : f / BakeRate;
                crowdPose( m, clips, static_cast<CrowdClipE>( c ), k.m_loop && f == k.m_frames - 1 ? 0.0f : t, pose );
                m.skin( pose, skin );
                float *out = &texels[static_cast<size_t>( k.m_row[b] + f ) * m_boneW * 4];
                for ( int i = 0; i < bones && i < static_cast<int>( skin.size() ); ++i )
                {
                    const Matrix &x = skin[i];
                    const float   rows[12] = {
                        x.m0, x.m4, x.m8, x.m12, x.m1, x.m5, x.m9, x.m13, x.m2, x.m6, x.m10, x.m14
                    };
                    std::copy( rows, rows + 12, out + i * 12 );
                }
            }
        }
    }
    m_bones = rlLoadTexture( texels.data(), m_boneW, m_boneH, PIXELFORMAT_UNCOMPRESSED_R32G32B32A32, 1 );
    rlTextureParameters( m_bones, RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_LINEAR );
    rlTextureParameters( m_bones, RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR );
    rlTextureParameters( m_bones, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP );
    rlTextureParameters( m_bones, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP );
}

float CrowdKit::row( int body, CrowdClipE clip, float time ) const
{
    const ClipS &k = m_clip[static_cast<int>( clip )];
    float        f;
    if ( k.m_loop )
    {
        float t = std::fmod( time, k.m_length );
        if ( t < 0.0f ) t += k.m_length;
        f = t / k.m_length * ( k.m_frames - 1 );
    }
    else
        f = clampf( time * BakeRate, 0.0f, static_cast<float>( k.m_frames - 1 ) );
    return static_cast<float>( k.m_row[body] ) + f;
}

float CrowdKit::frame( int body, CrowdClipE clip, CrowdItemE item, float time ) const
{
    const ClipS &k = m_clip[static_cast<int>( clip )];
    int          f;
    if ( k.m_loop )
    {
        float t = std::fmod( time, k.m_period );
        if ( t < 0.0f ) t += k.m_period;
        f = static_cast<int>( std::round( t / k.m_period * k.m_pictures ) ) % k.m_pictures;
    }
    else
        f = static_cast<int>( std::round( clampf( time / k.m_length, 0.0f, 1.0f ) * ( k.m_pictures - 1 ) ) );
    return static_cast<float>( k.m_cell[body][item == CrowdItemE::SCARF ? 1 : 0] + f );
}

bool CrowdKit::build( const Figure &figure )
{
    // The simplifications (on a first start: a second of work) side by side on threads of their own, the dressing
    // below takes each one when it comes to it.
    for ( int b = 0; b < 2; ++b )
        for ( int triangles : { 0, 3500, 1100, 380 } ) prefetchCut( bodyMesh( figure.body( b ) ), b == 1, triangles );
    for ( int b = 0; b < 2; ++b )
    {
        const SkinModel &m = figure.body( b );
        m_full[b] = dress( m, b == 1, false, 0 );
        m_medium[b] = dress( m, b == 1, false, 3500 );
        m_simple[b] = dress( m, b == 1, true, 1100 );
        m_low[b] = dress( m, b == 1, true, 380 );
        if ( m_full[b].m_count == 0 || m_medium[b].m_count == 0 || m_simple[b].m_count == 0 || m_low[b].m_count == 0 ) return false;
        for ( int i = 0; i < m.m_body.meshCount; ++i )
            if ( m.m_body.meshes[i].boneWeights && m.m_body.meshes[i].vertexCount > 3000 )
                m_skinTex[b] = m.m_body.materials[m.m_body.meshMaterial[i]].maps[MATERIAL_MAP_ALBEDO].texture.id;
    }
    loadMark( "crowd kit: bodies simplified" );
    bake( figure );
    loadMark( "crowd kit: animation baked" );

    // A picture's quad: across -0.5 .. 0.5, up 0 .. 1.
    {
        const float          quad[12] = { -0.5f, 0.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.5f, 1.0f, 0.0f, -0.5f, 1.0f, 0.0f };
        const unsigned short idx[6] = { 0, 1, 2, 0, 2, 3 };
        m_quad.m_vao = rlLoadVertexArray();
        rlEnableVertexArray( m_quad.m_vao );
        m_quad.m_vbo = rlLoadVertexBuffer( quad, sizeof( quad ), false );
        rlSetVertexAttribute( 0, 3, RL_FLOAT, false, 12, 0 );
        rlEnableVertexAttribute( 0 );
        m_quad.m_ebo = rlLoadVertexBufferElement( idx, sizeof( idx ), false );
        m_quad.m_count = 6;
        rlDisableVertexArray();
    }

    // The flags of the fans' nations, four in a row, and below them the scarves' patterns in the same places.
    {
        const int cols = 4, rows = ( fanNationCount() + cols - 1 ) / cols, cw = 96, ch = 64;
        Image     image = GenImageColor( cols * cw, rows * 2 * ch, WHITE );
        for ( int i = 0; i < fanNationCount(); ++i )
        {
            const float x = static_cast<float>( ( i % cols ) * cw ), y = static_cast<float>( ( i / cols ) * ch );
            paintFlag( image, { x, y, static_cast<float>( cw ), static_cast<float>( ch ) }, nationAt( i ).m_code );
            paintScarf( image, { x, y + rows * ch, static_cast<float>( cw ), static_cast<float>( ch ) },
                        nationAt( i ).m_code );
        }
        Texture2D t = LoadTextureFromImage( image );
        UnloadImage( image );
        GenTextureMipmaps( &t );
        SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
        m_flags = t.id;
        m_flagCells = { static_cast<float>( cols ), static_cast<float>( rows * 2 ), static_cast<float>( rows ), 0.0f };
    }

    loadMark( "crowd kit: flags" );
    // The programs: bodies and pictures lit by the lit shader's fragments (FAN, IMPOSTOR), each with a depth twin.
    m_body = LoadShaderFromMemory( CrowdVs, LitFs );
    m_bodyDepth = LoadShaderFromMemory( CrowdVs, DepthFs );
    m_picture = LoadShaderFromMemory( ImpostorVs, LitFs );
    m_pictureDepth = LoadShaderFromMemory( ImpostorVs, ImpostorDepthFs );
    if ( m_body.id == 0 || m_picture.id == 0 || m_bodyDepth.id == 0 || m_pictureDepth.id == 0 ) return false;
    const Vector2 boneSize = { static_cast<float>( m_boneW ), static_cast<float>( m_boneH ) };
    const Vector4 white = { 1.0f, 1.0f, 1.0f, 1.0f };
    const int     fan = static_cast<int>( SurfaceE::FAN ), impostor = static_cast<int>( SurfaceE::IMPOSTOR ), zero = 0;
    for ( Shader *s : { &m_body, &m_bodyDepth } )
    {
        const int   units[5] = { 0, 1, 2, 4, 3 };
        const char *names[5] = { "texture0", "texture1", "texture2", "texture3", "boneTex" };
        for ( int i = 0; i < 5; ++i )
            SetShaderValue( *s, GetShaderLocation( *s, names[i] ), &units[i], SHADER_UNIFORM_INT );
        SetShaderValue( *s, GetShaderLocation( *s, "boneTexSize" ), &boneSize, SHADER_UNIFORM_VEC2 );
        SetShaderValue( *s, GetShaderLocation( *s, "flagCells" ), &m_flagCells, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "mode" ), &fan, SHADER_UNIFORM_INT );
        SetShaderValue( *s, GetShaderLocation( *s, "colDiffuse" ), &white, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "fanBake" ), &zero, SHADER_UNIFORM_INT );
    }
    loadMark( "crowd kit: programs" );
    paintPictures();
    loadMark( "crowd kit: pictures painted" );
    if ( m_atlas[0] == 0 ) return false;
    const Vector4 cellSize = { CellWm, CellH, CellFoot, static_cast<float>( Sides ) };
    const Vector4 rings = { RingLow * DegToRad, RingHigh * DegToRad, static_cast<float>( Rings ), 0.0f };
    const float   shade = 1.0f;
    const Vector2 cells = { static_cast<float>( m_atlasW / CellW ), static_cast<float>( m_atlasH / CellHpx ) };
    const Vector3 noEye = { 0.0f, 0.0f, 0.0f };
    for ( Shader *s : { &m_picture, &m_pictureDepth } )
    {
        const int   units[4] = { 0, 1, 2, 4 };
        const char *names[4] = { "texture0", "texture1", "texture2", "texture3" };
        for ( int i = 0; i < 4; ++i )
            SetShaderValue( *s, GetShaderLocation( *s, names[i] ), &units[i], SHADER_UNIFORM_INT );
        SetShaderValue( *s, GetShaderLocation( *s, "cellSize" ), &cellSize, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "rings" ), &rings, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "fanShade" ), &shade, SHADER_UNIFORM_FLOAT );
        SetShaderValue( *s, GetShaderLocation( *s, "atlasCells" ), &cells, SHADER_UNIFORM_VEC2 );
        SetShaderValue( *s, GetShaderLocation( *s, "flagCells" ), &m_flagCells, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "eyeDir" ), &noEye, SHADER_UNIFORM_VEC3 );
        SetShaderValue( *s, GetShaderLocation( *s, "mode" ), &impostor, SHADER_UNIFORM_INT );
        SetShaderValue( *s, GetShaderLocation( *s, "colDiffuse" ), &white, SHADER_UNIFORM_VEC4 );
        SetShaderValue( *s, GetShaderLocation( *s, "fanBake" ), &zero, SHADER_UNIFORM_INT );
    }
    return true;
}

void CrowdKit::paintPictures()
{
    // The atlas: every frame of every clip from eight sides, a cell each, painted at twice the size and brought
    // down by averaging (smooth outlines, coverage in the alpha), three times: the masks of the clothes, the normals
    // with the skin and the cloth, the jacket's bands with the cloth's flag coordinates.
    const int cells = m_pictureFrames * Rings * Sides, cols = 64, rows = ( cells + cols - 1 ) / cols;
    m_atlasW = cols * CellW;
    m_atlasH = rows * CellHpx;
    const int       W = m_atlasW * 2, H = m_atlasH * 2;
    RenderTexture2D rt = LoadRenderTexture( W, H );
    if ( rt.id == 0 ) return;

    // One spectator at the origin facing +z, a bobble hat and a scarf, carrying what the clip needs.
    unsigned                                vbo = rlLoadVertexBuffer( nullptr, sizeof( CrowdInstanceS ), true );
    const Vector4                           rawFlags = { 1.0f, 1.0f, 0.0f, 0.0f };
    std::vector<std::vector<unsigned char>> layers( 3 );
    rlDisableColorBlend();
    for ( int pass = 1; pass <= 3; ++pass )
    {
        SetShaderValue( m_body, GetShaderLocation( m_body, "fanBake" ), &pass, SHADER_UNIFORM_INT );
        SetShaderValue( m_body, GetShaderLocation( m_body, "flagCells" ), &rawFlags, SHADER_UNIFORM_VEC4 );
        BeginTextureMode( rt );
        ClearBackground( { 0, 0, 0, 0 } );
        rlEnableDepthTest();
        for ( int b = 0; b < 2; ++b )
            for ( int c = 0; c < CrowdClips; ++c )
            {
                const ClipS &k = m_clip[c];
                const bool   two =
                    c == static_cast<int>( CrowdClipE::HOLD2 ) || c == static_cast<int>( CrowdClipE::RAISE2 );
                for ( int v = 0; v < ( two ? 2 : 1 ); ++v )
                {
                    CrowdItemE item = CrowdItemE::NONE;
                    if ( c == static_cast<int>( CrowdClipE::FLAG_HOLD ) ||
                         c == static_cast<int>( CrowdClipE::FLAG_WAVE ) )
                        item = CrowdItemE::FLAG;
                    else if ( two )
                        item = v == 0 ? CrowdItemE::BANNER : CrowdItemE::SCARF;
                    else if ( c == static_cast<int>( CrowdClipE::FILM ) || c == static_cast<int>( CrowdClipE::CALL ) )
                        item = CrowdItemE::PHONE;
                    const int style = 1 | 4 | ( static_cast<int>( item ) << 3 ) | ( b == 1 ? 16384 : 0 );
                    for ( int f = 0; f < k.m_pictures; ++f )
                    {
                        const float t =
                            k.m_loop ? k.m_period * f / k.m_pictures : k.m_length * f / ( k.m_pictures - 1 );
                        CrowdInstanceS one = { { 0.0f, 0.0f, 0.0f, 0.0f },
                                               { row( b, static_cast<CrowdClipE>( c ), t ), 0.0f, 0.0f, 1.0f },
                                               { 0.0f, 0.0f, 0.0f, 0.0f },
                                               { 16777215.0f, static_cast<float>( style ), 1.05f, 0.0f } };
                        rlUpdateVertexBuffer( vbo, &one, sizeof( one ), 0 );
                        for ( int ring = 0; ring < Rings; ++ring )
                            for ( int s = 0; s < Sides; ++s )
                            {
                                const int     index = ( ( k.m_cell[b][v] + f ) * Rings + ring ) * Sides + s;
                                const int     x = ( index % cols ) * CellW * 2, y = ( index / cols ) * CellHpx * 2;
                                const float   a = s * 2.0f * Pi / Sides,
                                              elevation = ( ring == 0 ? RingLow : RingHigh ) * DegToRad;
                                const Vector3 dir = { std::sin( a ) * std::cos( elevation ), std::sin( elevation ),
                                                      std::cos( a ) * std::cos( elevation ) };
                                const Vector3 mid = { 0.0f, CellFoot + CellH * 0.5f, 0.0f };
                                rlDrawRenderBatchActive();
                                rlViewport( x, y, CellW * 2, CellHpx * 2 );
                                // The window's height shrunk by the slant of the view, so the body keeps its height.
                                const float hh = CellH * 0.5f * std::cos( elevation );
                                rlSetMatrixProjection(
                                    MatrixOrtho( -CellWm * 0.5f, CellWm * 0.5f, -hh, hh, 0.1f, 20.0f ) );
                                rlSetMatrixModelview( MatrixLookAt( mid + dir * 8.0f, mid, { 0.0f, 1.0f, 0.0f } ) );
                                drawWith( m_body, m_simple[b], vbo, 0, 1, false, b );
                            }
                    }
                }
            }
        rlDrawRenderBatchActive();
        rlDisableDepthTest();
        EndTextureMode();
        unsigned char *px =
            static_cast<unsigned char *>( rlReadTexturePixels( rt.texture.id, W, H, rt.texture.format ) );
        // Down to the atlas's size: the masks averaged; the normals over the covered pixels only.
        std::vector<unsigned char> &out = layers[pass - 1];
        out.assign( static_cast<size_t>( m_atlasW ) * m_atlasH * 4, 0 );
        for ( int j = 0; j < m_atlasH; ++j )
            for ( int i = 0; i < m_atlasW; ++i )
            {
                int sum[4] = {}, cover = 0, nsum[2] = {};
                for ( int q = 0; q < 4; ++q )
                {
                    const unsigned char *s = px + ( static_cast<size_t>( j * 2 + q / 2 ) * W + i * 2 + q % 2 ) * 4;
                    for ( int ch = 0; ch < 4; ++ch ) sum[ch] += s[ch];
                    // The normal of one covered sample, not their mean: a mean leans towards the viewer and
                    // would light the picture more than the body (whose pixels each keep their own normal).
                    if ( pass == 2 && ( s[0] | s[1] ) != 0 && cover == 0 ) ++cover, nsum[0] = s[0], nsum[1] = s[1];
                }
                unsigned char *o = &out[( static_cast<size_t>( j ) * m_atlasW + i ) * 4];
                for ( int ch = 0; ch < 4; ++ch ) o[ch] = static_cast<unsigned char>( ( sum[ch] + 2 ) / 4 );
                if ( pass == 2 )
                {
                    o[0] = cover ? static_cast<unsigned char>( nsum[0] / cover ) : 128;
                    o[1] = cover ? static_cast<unsigned char>( nsum[1] / cover ) : 128;
                }
            }
        RL_FREE( px );
    }
    rlEnableColorBlend();
    const int zero = 0;
    SetShaderValue( m_body, GetShaderLocation( m_body, "fanBake" ), &zero, SHADER_UNIFORM_INT );
    SetShaderValue( m_body, GetShaderLocation( m_body, "flagCells" ), &m_flagCells, SHADER_UNIFORM_VEC4 );
    rlUnloadVertexBuffer( vbo );
    UnloadRenderTexture( rt );

    // The normals spread a few pixels past the outline, so the filtering at the edges keeps them sane.
    {
        std::vector<unsigned char>       &n = layers[1];
        const std::vector<unsigned char> &mask = layers[0];
        std::vector<bool>                 known( static_cast<size_t>( m_atlasW ) * m_atlasH );
        for ( size_t i = 0; i < known.size(); ++i ) known[i] = mask[i * 4 + 3] > 0;
        for ( int round = 0; round < 3; ++round )
        {
            std::vector<bool> next = known;
            for ( int j = 0; j < m_atlasH; ++j )
                for ( int i = 0; i < m_atlasW; ++i )
                {
                    const size_t at = static_cast<size_t>( j ) * m_atlasW + i;
                    if ( known[at] ) continue;
                    int sx = 0, sy = 0, cnt = 0;
                    for ( int dj = -1; dj <= 1; ++dj )
                        for ( int di = -1; di <= 1; ++di )
                        {
                            const int ii = i + di, jj = j + dj;
                            if ( ii < 0 || jj < 0 || ii >= m_atlasW || jj >= m_atlasH ) continue;
                            const size_t o = static_cast<size_t>( jj ) * m_atlasW + ii;
                            if ( known[o] ) sx += n[o * 4], sy += n[o * 4 + 1], ++cnt;
                        }
                    if ( cnt == 0 ) continue;
                    n[at * 4] = static_cast<unsigned char>( sx / cnt );
                    n[at * 4 + 1] = static_cast<unsigned char>( sy / cnt );
                    next[at] = true;
                }
            known.swap( next );
        }
    }
    for ( int l = 0; l < 3; ++l )
    {
        int mips = 1;
        m_atlas[l] = rlLoadTexture( layers[l].data(), m_atlasW, m_atlasH, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, 1 );
        rlGenTextureMipmaps( m_atlas[l], m_atlasW, m_atlasH, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8, &mips );
        rlTextureParameters( m_atlas[l], RL_TEXTURE_MIN_FILTER, RL_TEXTURE_FILTER_MIP_LINEAR );
        rlTextureParameters( m_atlas[l], RL_TEXTURE_MAG_FILTER, RL_TEXTURE_FILTER_LINEAR );
        rlTextureParameters( m_atlas[l], RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_CLAMP );
        rlTextureParameters( m_atlas[l], RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP );
    }
    if ( std::getenv( "COLDGOLD_CROWD_ATLAS" ) )
    {
        // For looking at them: the three layers as pictures (name_1.png ..).
        for ( int l = 0; l < 3; ++l )
        {
            std::string name = std::getenv( "COLDGOLD_CROWD_ATLAS" );
            name.insert( name.size() - 4, "_" + std::to_string( l + 1 ) );
            Image image = { layers[l].data(), m_atlasW, m_atlasH, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            ExportImage( image, name.c_str() );
        }
    }
}

void CrowdKit::drawWith( const Shader &s, const GpuMeshS &mesh, unsigned vbo, int first, int count, bool picture,
                         int body ) const
{
    if ( count <= 0 || mesh.m_vao == 0 ) return;
    rlDrawRenderBatchActive();
    const Matrix vp = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    rlEnableShader( s.id );
    rlSetUniformMatrix( GetShaderLocation( s, "viewProj" ), vp );
    // Textures: the pictures' three layers and the flags, or the skin, the flags and the bones.
    const unsigned tex[5] = { picture ? m_atlas[0] : m_skinTex[body], picture ? m_atlas[1] : m_flags,
                              picture ? m_atlas[2] : 0u, picture ? 0u : m_bones, m_flags };
    for ( int i = 0; i < 5; ++i )
    {
        if ( tex[i] == 0 ) continue;
        rlActiveTextureSlot( i );
        rlEnableTexture( tex[i] );
    }
    rlEnableVertexArray( mesh.m_vao );
    rlEnableVertexBuffer( vbo );
    const int stride = sizeof( CrowdInstanceS );
    for ( int a = 0; a < 4; ++a )
    {
        rlSetVertexAttribute( 10 + a, 4, RL_FLOAT, false, stride, first * stride + a * 16 );
        rlSetVertexAttributeDivisor( 10 + a, 1 );
        rlEnableVertexAttribute( 10 + a );
    }
    rlDrawVertexArrayElementsInstanced( 0, mesh.m_count, nullptr, count );
    rlDisableVertexArray();
    rlDisableVertexBuffer();
    for ( int i = 4; i >= 0; --i )
    {
        rlActiveTextureSlot( i );
        rlDisableTexture();
    }
    rlDisableShader();
}

void CrowdKit::drawBodies( Renderer &r, int body, CrowdMeshE level, unsigned vbo, int first, int count ) const
{
    if ( !m_ready || count <= 0 ) return;
    // A shadow map and the half-size reflection can tell no more than a shape.
    // The reflection (half size) shows a near body no better than a simplified one.
    if ( r.inReflectionPass() && level < CrowdMeshE::SIMPLE ) level = CrowdMeshE::SIMPLE;
    if ( r.inShadowPass() ) level = CrowdMeshE::LOW;
    const GpuMeshS &mesh = level == CrowdMeshE::FULL     ? m_full[body]
                          : level == CrowdMeshE::MEDIUM ? m_medium[body]
                          : level == CrowdMeshE::SIMPLE ? m_simple[body]
                                                        : m_low[body];
    drawWith( r.inShadowPass() ? m_bodyDepth : m_body, mesh, vbo, first, count, false, body );
}

void CrowdKit::drawPictures( Renderer &r, unsigned vbo, int first, int count ) const
{
    if ( !m_ready || count <= 0 ) return;
    if ( r.inShadowPass() )
    {
        // Turned to the sun: the shadow map's view looks along its third row.
        const Matrix  v = rlGetMatrixModelview();
        const Vector3 sun = Vector3Normalize( { v.m2, v.m6, v.m10 } );
        SetShaderValue( m_pictureDepth, GetShaderLocation( m_pictureDepth, "eyeDir" ), &sun, SHADER_UNIFORM_VEC3 );
        drawWith( m_pictureDepth, m_quad, vbo, first, count, true, 0 );
        return;
    }
    // The frame's ambient occlusion darkens the bodies among each other (about a tenth at the change of level);
    // the flat pictures hardly get any, so they take as much less light.
    const float shade = r.post() ? 0.89f : 1.0f;
    SetShaderValue( m_picture, GetShaderLocation( m_picture, "fanShade" ), &shade, SHADER_UNIFORM_FLOAT );
    drawWith( m_picture, m_quad, vbo, first, count, true, 0 );
}

}   // namespace coldgold
