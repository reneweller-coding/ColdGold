/**
 * @file MeshBuilder.cpp
 * @brief Triangle collection and upload.
 * @author Rene Weller
 */
#include "MeshBuilder.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <unordered_map>

namespace coldgold
{

namespace
{

/**
 * @return the cells of the meshes built from parts, by their vertex arrays (an entry is replaced or dropped when a
 *         new mesh gets the same array, so a mesh unloaded long ago leaves nothing behind that matters)
 */
std::unordered_map<unsigned, MeshCellsS> &cellTable()
{
    static std::unordered_map<unsigned, MeshCellsS> table;
    return table;
}

}   // namespace

const MeshCellsS *meshCells( unsigned vao )
{
    const auto it = cellTable().find( vao );
    return it == cellTable().end() ? nullptr : &it->second;
}

void MeshBuilder::beginPart( Vector3 at, float reach )
{
    if ( m_inPart ) endPart();
    PartS p;
    p.m_at = at;
    p.m_reach = reach;
    p.m_first = size();
    m_parts.push_back( p );
    m_inPart = true;
}

void MeshBuilder::endPart()
{
    if ( !m_inPart ) return;
    m_parts.back().m_end = size();
    m_inPart = false;
}

void MeshBuilder::place( int kind, const Matrix &transform )
{
    if ( !m_inPart ) return;
    PartS &p = m_parts.back();
    p.m_placed.push_back( { kind, transform, p.m_at, p.m_reach } );
}

void MeshBuilder::vertex( Vector3 p, Vector3 n, Color color, Vector2 uv )
{
    m_pos.insert( m_pos.end(), { p.x, p.y, p.z } );
    m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
    m_uv.insert( m_uv.end(), { uv.x, uv.y } );
    m_col.insert( m_col.end(), { color.r, color.g, color.b, color.a } );
    if ( m_hasPivot )
    {
        m_uv2.insert( m_uv2.end(), { p.x - m_pivot.x, p.y - m_pivot.y } );
        m_anyPivot = true;
    }
    else
        m_uv2.insert( m_uv2.end(), { 0.0f, 0.0f } );
}

void MeshBuilder::vertex2( Vector3 p, Vector3 n, Color color, Vector2 uv, Vector2 uv2 )
{
    m_pos.insert( m_pos.end(), { p.x, p.y, p.z } );
    m_nrm.insert( m_nrm.end(), { n.x, n.y, n.z } );
    m_uv.insert( m_uv.end(), { uv.x, uv.y } );
    m_col.insert( m_col.end(), { color.r, color.g, color.b, color.a } );
    m_uv2.insert( m_uv2.end(), { uv2.x, uv2.y } );
    m_anyPivot = true;
}

void MeshBuilder::triangle( Vector3 a, Vector3 b, Vector3 c, Color color, Vector2 uv )
{
    Vector3     n = Vector3CrossProduct( b - a, c - a );
    const float len = Vector3Length( n );
    n = len > 1e-9f ? n * ( 1.0f / len ) : Vector3{ 0.0f, 1.0f, 0.0f };
    vertex( a, n, color, uv );
    vertex( b, n, color, uv );
    vertex( c, n, color, uv );
}

void MeshBuilder::quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, Vector2 uv )
{
    triangle( a, b, c, color, uv );
    triangle( a, c, d, color, uv );
}

void MeshBuilder::sheet( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color )
{
    quad( a, b, c, d, color );
    quad( d, c, b, a, color );
}

void MeshBuilder::quadFacing( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 towards, Color color, Vector2 uv )
{
    const Vector3 n = Vector3CrossProduct( c - a, d - b );
    if ( Vector3DotProduct( n, towards ) >= 0.0f )
        quad( a, b, c, d, color, uv );
    else
        quad( d, c, b, a, color, uv );
}

void MeshBuilder::box( Vector3 c, Vector3 x, Vector3 y, Vector3 z, Color color, Vector2 uv )
{
    // A box mirrored for the other side (an axis times -1) has left-handed axes: its faces would turn inwards and
    // vanish with the back faces culled. The same box with z the other way round is right-handed again.
    if ( Vector3DotProduct( Vector3CrossProduct( x, y ), z ) < 0.0f ) z = z * -1.0f;
    auto p = [&]( float sx, float sy, float sz ) { return c + x * sx + y * sy + z * sz; };
    // Six faces, each counter-clockwise seen from outside (for a right-handed x, y, z).
    quad( p( 1, -1, -1 ), p( 1, 1, -1 ), p( 1, 1, 1 ), p( 1, -1, 1 ), color, uv );
    quad( p( -1, -1, 1 ), p( -1, 1, 1 ), p( -1, 1, -1 ), p( -1, -1, -1 ), color, uv );
    quad( p( -1, 1, -1 ), p( -1, 1, 1 ), p( 1, 1, 1 ), p( 1, 1, -1 ), color, uv );
    quad( p( -1, -1, 1 ), p( -1, -1, -1 ), p( 1, -1, -1 ), p( 1, -1, 1 ), color, uv );
    quad( p( -1, -1, 1 ), p( 1, -1, 1 ), p( 1, 1, 1 ), p( -1, 1, 1 ), color, uv );
    quad( p( 1, -1, -1 ), p( -1, -1, -1 ), p( -1, 1, -1 ), p( 1, 1, -1 ), color, uv );
}

void MeshBuilder::cube( Vector3 centre, Vector3 size, Color color )
{
    box( centre, { size.x * 0.5f, 0, 0 }, { 0, size.y * 0.5f, 0 }, { 0, 0, size.z * 0.5f }, color );
}

void MeshBuilder::frustum( Vector3 base, float height, float r0, float r1, int sides, Color color, Color colorTop,
                           bool capped )
{
    const Vector3 top = base + Vector3{ 0.0f, height, 0.0f };
    const float   slope = ( r0 - r1 ) / std::max( height, 1e-4f );
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = 2.0f * Pi * i / sides, a1 = 2.0f * Pi * ( i + 1 ) / sides;
        const Vector3 d0 = { std::cos( a0 ), 0.0f, std::sin( a0 ) };
        const Vector3 d1 = { std::cos( a1 ), 0.0f, std::sin( a1 ) };
        const Vector3 n0 = Vector3Normalize( Vector3{ d0.x, slope, d0.z } );
        const Vector3 n1 = Vector3Normalize( Vector3{ d1.x, slope, d1.z } );
        const Vector3 b0 = base + d0 * r0, b1 = base + d1 * r0;
        const Vector3 t0 = top + d0 * r1, t1 = top + d1 * r1;
        vertex( b0, n0, color );
        vertex( t1, n1, colorTop );
        vertex( b1, n1, color );
        if ( r1 > 1e-4f )
        {
            vertex( b0, n0, color );
            vertex( t0, n0, colorTop );
            vertex( t1, n1, colorTop );
            if ( capped ) triangle( top, t1, t0, colorTop );
        }
    }
}

void MeshBuilder::tube( Vector3 a, Vector3 b, float radius, int sides, Color color )
{
    const Vector3 axis = Vector3Normalize( b - a );
    const Vector3 helper = std::fabs( axis.y ) < 0.9f ? Vector3{ 0, 1, 0 } : Vector3{ 1, 0, 0 };
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( axis, helper ) );
    const Vector3 v = Vector3CrossProduct( axis, u );
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = 2.0f * Pi * i / sides, a1 = 2.0f * Pi * ( i + 1 ) / sides;
        const Vector3 n0 = u * std::cos( a0 ) + v * std::sin( a0 );
        const Vector3 n1 = u * std::cos( a1 ) + v * std::sin( a1 );
        vertex( a + n0 * radius, n0, color );
        vertex( a + n1 * radius, n1, color );
        vertex( b + n1 * radius, n1, color );
        vertex( a + n0 * radius, n0, color );
        vertex( b + n1 * radius, n1, color );
        vertex( b + n0 * radius, n0, color );
    }
}

Mesh MeshBuilder::build() const
{
    Mesh mesh = {};
    mesh.vertexCount = static_cast<int>( size() );
    mesh.triangleCount = mesh.vertexCount / 3;
    if ( mesh.vertexCount == 0 && m_parts.empty() ) return mesh;
    // Built in parts: the vertices outside them first, then cell by cell the parts' own. (The parts' ranges are in
    // the order they were added and do not overlap.)
    std::vector<size_t> order;
    MeshCellsS          cells;
    if ( !m_parts.empty() )
    {
        std::map<std::pair<int, int>, std::vector<const PartS *>> grid;
        for ( const PartS &p : m_parts )
            grid[{ static_cast<int>( std::floor( p.m_at.x / CellSize ) ),
                   static_cast<int>( std::floor( p.m_at.z / CellSize ) ) }]
                .push_back( &p );
        order.reserve( size() );
        size_t at = 0;
        for ( const PartS &p : m_parts )
        {
            for ( ; at < p.m_first; ++at ) order.push_back( at );
            at = std::max( at, p.m_end );
        }
        for ( ; at < size(); ++at ) order.push_back( at );
        cells.m_shared = static_cast<int>( order.size() );
        for ( const auto &[key, parts] : grid )
        {
            MeshCellS c;
            c.m_first = static_cast<int>( order.size() );
            Vector3 lo = parts.front()->m_at, hi = lo;
            for ( const PartS *p : parts )
            {
                for ( size_t v = p->m_first; v < p->m_end; ++v ) order.push_back( v );
                c.m_placed.insert( c.m_placed.end(), p->m_placed.begin(), p->m_placed.end() );
                lo = { std::min( lo.x, p->m_at.x ), std::min( lo.y, p->m_at.y ), std::min( lo.z, p->m_at.z ) };
                hi = { std::max( hi.x, p->m_at.x ), std::max( hi.y, p->m_at.y ), std::max( hi.z, p->m_at.z ) };
            }
            c.m_count = static_cast<int>( order.size() ) - c.m_first;
            c.m_centre = ( lo + hi ) * 0.5f;
            for ( const PartS *p : parts )
                c.m_radius = std::max( c.m_radius, Vector3Distance( c.m_centre, p->m_at ) + p->m_reach );
            cells.m_cells.push_back( std::move( c ) );
        }
    }
    if ( mesh.vertexCount == 0 )
    {
        // Only placed things, nothing of their own: a single degenerate triangle carries the cells.
        mesh.vertexCount = 3;
        mesh.triangleCount = 1;
        order.assign( 3, 0 );
    }
    auto copy = [&]( const auto &v, size_t n )
    {
        using T = typename std::decay_t<decltype( v )>::value_type;
        T *p = static_cast<T *>( MemAlloc( static_cast<unsigned>( mesh.vertexCount * n * sizeof( T ) ) ) );
        if ( order.empty() )
            std::memcpy( p, v.data(), v.size() * sizeof( T ) );
        else if ( v.empty() )
            std::memset( p, 0, mesh.vertexCount * n * sizeof( T ) );
        else
            for ( size_t i = 0; i < order.size(); ++i )
                std::memcpy( p + i * n, v.data() + order[i] * n, n * sizeof( T ) );
        return p;
    };
    mesh.vertices = copy( m_pos, 3 );
    mesh.normals = copy( m_nrm, 3 );
    mesh.texcoords = copy( m_uv, 2 );
    mesh.colors = copy( m_col, 4 );
    if ( m_anyPivot ) mesh.texcoords2 = copy( m_uv2, 2 );
    UploadMesh( &mesh, false );
    // The cells by the mesh's vertex array (an older entry of the same array belonged to a mesh freed since).
    if ( m_parts.empty() )
        cellTable().erase( mesh.vaoId );
    else
        cellTable()[mesh.vaoId] = std::move( cells );
    return mesh;
}

}   // namespace coldgold
