/**
 * @file Face.cpp
 * @brief The athletes' faces and builds: the eyes split and turned, the lids, the brows' colours, the bones' girth.
 * @author Rene Weller
 */
#include "Face.h"

#include "MathUtil.h"
#include "Renderer.h"
#include "Skin.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

namespace coldgold
{

namespace
{

/** @brief The hair's colours: black, dark brown, brown, light brown, dark blond, blond, red. */
constexpr int HairCount = 7;

const Color Hair[HairCount] = { { 26, 22, 20, 255 },  { 58, 40, 28, 255 },   { 96, 64, 40, 255 },  { 128, 92, 58, 255 },
                                { 150, 116, 72, 255 }, { 190, 156, 104, 255 }, { 112, 50, 30, 255 } };

/** @brief How often each hair comes up, in hundredths (they add up to a hundred). */
const int HairShare[HairCount] = { 18, 24, 20, 12, 11, 10, 5 };

/** @brief How far the lids are turned up over the brow when the eye is open (rad): their rim under the face's lid. */
constexpr float LidOpen = 118.0f * DegToRad;

/** @brief The lid's shell over the eyeball (its radius over the eyeball's). */
constexpr float LidShell = 1.10f;

/** @brief How far off a face is still drawn through a 45-degree view (m; a longer lens reaches further). */
constexpr float FaceReach = 18.0f;

/** @brief The furthest the eyes turn from the head's straight look (rad): sideways, up and down. */
constexpr float GazeYaw = 0.42f, GazePitch = 0.30f;

/** @brief The face's parts of one body, found and made once. */
struct FaceRigS
{
    bool      m_done = false;                   ///< looked for
    bool      m_ok = false;                     ///< the eyes were found
    int       m_body = -1;                      ///< the body's mesh (the biggest)
    int       m_eyes = -1;                      ///< the eyes' mesh (both eyeballs)
    int       m_brows = -1;                     ///< the brows' mesh
    Vector3   m_centre[2] = {};                 ///< each eyeball's middle in the rest pose (x > 0 first)
    float     m_radius = 0.015f;                ///< the eyeballs' radius
    Mesh      m_eye[2] = {};                    ///< each eyeball on its own (to turn it about its middle)
    Mesh      m_lids = {};                      ///< both lids' shells, in the skin's colour from the body's texture
    Texture2D m_browTex[HairCount] = {};        ///< the brows' texture in each hair colour
    std::vector<Vector3> m_axis;                ///< each bone's direction in the rest pose (along it, to its chain)
    std::vector<float>   m_girth;               ///< how much of the build each bone takes (0 the head, the hands)
};

/** @return the faces made so far, by body */
std::map<const SkinModel *, FaceRigS> &faces()
{
    static std::map<const SkinModel *, FaceRigS> f;
    return f;
}

/**
 * @brief FNV-1a over a name.
 * @param[in] s  the name
 * @return its hash
 */
unsigned hashName( const std::string &s )
{
    unsigned h = 2166136261u;
    for ( unsigned char c : s )
    {
        h ^= c;
        h *= 16777619u;
    }
    return h;
}

/**
 * @brief A well-mixed 32 bits from a value (Murmur's finaliser).
 * @param[in] h  the value
 * @return the bits
 */
unsigned mix32( unsigned h )
{
    h ^= h >> 16;
    h *= 0x85EBCA6Bu;
    h ^= h >> 13;
    h *= 0xC2B2AE35u;
    h ^= h >> 16;
    return h;
}

/**
 * @param[in] h  a hash
 * @return 0..1 from its lower 16 bits
 */
float unit( unsigned h )
{
    return static_cast<float>( h & 0xFFFFu ) / 65535.0f;
}

/**
 * @brief The sphere that fits a cloud of points best (algebraically: |p|^2 = 2 c.p + k).
 * @param[in]  pts     the points
 * @param[out] centre  its middle
 * @param[out] radius  its radius
 * @return false if the points do not make a sphere
 */
bool fitSphere( const std::vector<Vector3> &pts, Vector3 &centre, float &radius )
{
    if ( pts.size() < 8 ) return false;
    double a[4][5] = {};
    for ( const Vector3 &p : pts )
    {
        const double row[4] = { 2.0 * p.x, 2.0 * p.y, 2.0 * p.z, 1.0 };
        const double rhs = static_cast<double>( p.x ) * p.x + static_cast<double>( p.y ) * p.y + static_cast<double>( p.z ) * p.z;
        for ( int i = 0; i < 4; ++i )
        {
            for ( int j = 0; j < 4; ++j ) a[i][j] += row[i] * row[j];
            a[i][4] += row[i] * rhs;
        }
    }
    // Gauss-Jordan with partial pivoting on the 4 x 4 normal equations.
    for ( int c = 0; c < 4; ++c )
    {
        int best = c;
        for ( int r = c + 1; r < 4; ++r )
            if ( std::fabs( a[r][c] ) > std::fabs( a[best][c] ) ) best = r;
        if ( std::fabs( a[best][c] ) < 1e-12 ) return false;
        for ( int j = 0; j < 5; ++j ) std::swap( a[c][j], a[best][j] );
        for ( int r = 0; r < 4; ++r )
        {
            if ( r == c ) continue;
            const double f = a[r][c] / a[c][c];
            for ( int j = c; j < 5; ++j ) a[r][j] -= f * a[c][j];
        }
    }
    const double cx = a[0][4] / a[0][0], cy = a[1][4] / a[1][1], cz = a[2][4] / a[2][2], k = a[3][4] / a[3][3];
    const double r2 = k + cx * cx + cy * cy + cz * cz;
    if ( r2 <= 0.0 ) return false;
    centre = { static_cast<float>( cx ), static_cast<float>( cy ), static_cast<float>( cz ) };
    radius = static_cast<float>( std::sqrt( r2 ) );
    return true;
}

/**
 * @brief How well a mesh's half on one side (x > 0) makes a sphere: the spread of its points' distances from the
 *        fitted middle over the radius (the eyeballs: nearly 0; the brows: far more).
 * @param[in]  mesh    the mesh
 * @param[out] centre  the fitted middle
 * @param[out] radius  the fitted radius
 * @return the spread (large: no sphere)
 */
float sphereSpread( const Mesh &mesh, Vector3 &centre, float &radius )
{
    std::vector<Vector3> pts;
    for ( int i = 0; i < mesh.vertexCount; ++i )
        if ( mesh.vertices[i * 3] > 0.0f )
            pts.push_back( { mesh.vertices[i * 3], mesh.vertices[i * 3 + 1], mesh.vertices[i * 3 + 2] } );
    if ( !fitSphere( pts, centre, radius ) ) return 1e9f;
    double sum = 0.0;
    for ( const Vector3 &p : pts ) sum += std::fabs( Vector3Distance( p, centre ) - radius );
    return static_cast<float>( sum / pts.size() ) / radius;
}

/**
 * @brief The triangles of a mesh on one side of x = 0, as a mesh of their own (same skinning, uploaded).
 * @param[in] src   the mesh (CPU copies kept by raylib)
 * @param[in] side  +1 the triangles with x > 0, -1 the others
 * @return the half
 */
Mesh halfMesh( const Mesh &src, float side )
{
    std::vector<int> tris;   // the source's vertex indices, three a triangle
    const int        count = src.indices ? src.triangleCount * 3 : src.vertexCount;
    for ( int t = 0; t + 2 < count; t += 3 )
    {
        int   v[3];
        float x = 0.0f;
        for ( int k = 0; k < 3; ++k )
        {
            v[k] = src.indices ? src.indices[t + k] : t + k;
            x += src.vertices[v[k] * 3];
        }
        if ( x * side > 0.0f )
            for ( int k : v ) tris.push_back( k );
    }
    Mesh m = {};
    m.vertexCount = static_cast<int>( tris.size() );
    m.triangleCount = m.vertexCount / 3;
    m.vertices = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.normals = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.texcoords = static_cast<float *>( MemAlloc( sizeof( float ) * 2 * m.vertexCount ) );
    m.boneIds = static_cast<unsigned char *>( MemAlloc( 4 * m.vertexCount ) );
    m.boneWeights = static_cast<float *>( MemAlloc( sizeof( float ) * 4 * m.vertexCount ) );
    for ( int i = 0; i < m.vertexCount; ++i )
    {
        const int s = tris[i];
        std::memcpy( m.vertices + i * 3, src.vertices + s * 3, sizeof( float ) * 3 );
        if ( src.normals ) std::memcpy( m.normals + i * 3, src.normals + s * 3, sizeof( float ) * 3 );
        if ( src.texcoords ) std::memcpy( m.texcoords + i * 2, src.texcoords + s * 2, sizeof( float ) * 2 );
        if ( src.boneIds ) std::memcpy( m.boneIds + i * 4, src.boneIds + s * 4, 4 );
        if ( src.boneWeights ) std::memcpy( m.boneWeights + i * 4, src.boneWeights + s * 4, sizeof( float ) * 4 );
    }
    UploadMesh( &m, false );
    return m;
}

/**
 * @brief Both lids: for each eye the front half of a shell a little larger than the eyeball, all on the head bone, its
 *        texture coordinates at one spot of the skin above the eye (so it takes the face's own colour and light).
 * @param[in] f     the face (its eyes found)
 * @param[in] head  the head bone
 * @param[in] uv    the skin's spot on the body's texture
 * @return the mesh (uploaded)
 */
Mesh lidMesh( const FaceRigS &f, int head, Vector2 uv )
{
    constexpr int Across = 12, Down = 10;   // the half shell's segments: round the side, from the top to the bottom
    std::vector<Vector3> pos, nrm;
    for ( int e = 0; e < 2; ++e )
    {
        const float r = f.m_radius * LidShell;
        auto        point = [&]( int i, int j )
        {
            // From -90 to +90 degrees round the front (yaw) and from the top to the bottom (pitch).
            const float yaw = ( static_cast<float>( i ) / Across - 0.5f ) * Pi;
            const float pitch = ( 0.5f - static_cast<float>( j ) / Down ) * Pi;
            return Vector3{ std::cos( pitch ) * std::sin( yaw ), std::sin( pitch ), std::cos( pitch ) * std::cos( yaw ) };
        };
        for ( int j = 0; j < Down; ++j )
            for ( int i = 0; i < Across; ++i )
            {
                // Counter-clockwise seen from outside (from the front of the face).
                const Vector3 a = point( i, j ), b = point( i + 1, j ), c = point( i + 1, j + 1 ), d = point( i, j + 1 );
                for ( const Vector3 &n : { a, d, c, a, c, b } )
                {
                    pos.push_back( f.m_centre[e] + n * r );
                    nrm.push_back( n );
                }
            }
    }
    Mesh m = {};
    m.vertexCount = static_cast<int>( pos.size() );
    m.triangleCount = m.vertexCount / 3;
    m.vertices = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.normals = static_cast<float *>( MemAlloc( sizeof( float ) * 3 * m.vertexCount ) );
    m.texcoords = static_cast<float *>( MemAlloc( sizeof( float ) * 2 * m.vertexCount ) );
    m.boneIds = static_cast<unsigned char *>( MemAlloc( 4 * m.vertexCount ) );
    m.boneWeights = static_cast<float *>( MemAlloc( sizeof( float ) * 4 * m.vertexCount ) );
    for ( int i = 0; i < m.vertexCount; ++i )
    {
        std::memcpy( m.vertices + i * 3, &pos[i], sizeof( float ) * 3 );
        std::memcpy( m.normals + i * 3, &nrm[i], sizeof( float ) * 3 );
        m.texcoords[i * 2] = uv.x;
        m.texcoords[i * 2 + 1] = uv.y;
        m.boneIds[i * 4] = static_cast<unsigned char>( head );
        m.boneWeights[i * 4] = 1.0f;
    }
    UploadMesh( &m, false );
    return m;
}

/**
 * @brief The brows' texture in a hair colour: the grey hair texture, small (the brows are a few pixels even up close),
 *        each pixel scaled so the texture's mean becomes the colour.
 * @param[in] hair   the hair texture (on the GPU)
 * @param[in] color  the colour
 * @return the texture (mipmapped)
 */
Texture2D tintedBrows( const Texture2D &hair, Color color )
{
    Image img = LoadImageFromTexture( hair );
    ImageFormat( &img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 );
    ImageResize( &img, 256, 256 );
    Color *px = static_cast<Color *>( img.data );
    double sum[3] = {};
    for ( int i = 0; i < 256 * 256; ++i )
    {
        sum[0] += px[i].r;
        sum[1] += px[i].g;
        sum[2] += px[i].b;
    }
    const float mean = static_cast<float>( ( sum[0] + sum[1] + sum[2] ) / ( 3.0 * 256 * 256 ) );
    const float k = mean > 1.0f ? 1.0f / mean : 1.0f;
    for ( int i = 0; i < 256 * 256; ++i )
    {
        const float v = ( px[i].r + px[i].g + px[i].b ) / 3.0f * k;   // 1 at the mean: lighter and darker hairs
        px[i].r = static_cast<unsigned char>( clampf( color.r * v, 0.0f, 255.0f ) );
        px[i].g = static_cast<unsigned char>( clampf( color.g * v, 0.0f, 255.0f ) );
        px[i].b = static_cast<unsigned char>( clampf( color.b * v, 0.0f, 255.0f ) );
    }
    Texture2D t = LoadTextureFromImage( img );
    UnloadImage( img );
    GenTextureMipmaps( &t );
    SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
    return t;
}

/**
 * @brief Finds a body's face (once): the body, the eyes and the brows among its meshes, the eyeballs' middles, the
 *        lids, the brows' colours, the bones' axes for the build.
 * @param[in] m  the body
 * @return its face
 */
FaceRigS &rigOf( const SkinModel &m )
{
    FaceRigS &f = faces()[&m];
    if ( f.m_done ) return f;
    f.m_done = true;
    const Model &model = m.m_body;
    // The body is the biggest mesh; of the small ones on the head the eyes make two spheres, the brows do not.
    float best = 1e9f;
    for ( int i = 0; i < model.meshCount; ++i )
        if ( f.m_body < 0 || model.meshes[i].vertexCount > model.meshes[f.m_body].vertexCount ) f.m_body = i;
    for ( int i = 0; i < model.meshCount; ++i )
    {
        const Mesh &mesh = model.meshes[i];
        if ( i == f.m_body || !mesh.vertices || !mesh.boneIds || mesh.vertexCount > 3000 ) continue;
        Vector3     c{};
        float       r = 0.0f;
        const float spread = sphereSpread( mesh, c, r );
        if ( spread < best && spread < 0.1f && r > 0.005f && r < 0.03f )
        {
            best = spread;
            f.m_eyes = i;
            f.m_centre[0] = c;
            f.m_radius = r;
        }
    }
    for ( int i = 0; i < model.meshCount; ++i )
        if ( i != f.m_body && i != f.m_eyes && model.meshes[i].boneIds && model.meshes[i].vertexCount <= 3000 )
            f.m_brows = i;
    // The bones' axes and how much of the build each takes (computed even without a face).
    const int n = m.bones();
    f.m_axis.assign( n, { 0.0f, 1.0f, 0.0f } );
    f.m_girth.assign( n, 0.0f );
    std::vector<int> below( n, 0 );   // how many bones hang on each (its chain's longest child wins)
    for ( int i = n - 1; i >= 0; --i )
        if ( m.parent( i ) >= 0 ) below[m.parent( i )] += below[i] + 1;
    std::vector<int> chain( n, -1 );
    for ( int i = 0; i < n; ++i )
    {
        const int p = m.parent( i );
        if ( p >= 0 && ( chain[p] < 0 || below[i] > below[chain[p]] ) ) chain[p] = i;
    }
    for ( int i = 0; i < n; ++i )
    {
        if ( chain[i] >= 0 )
        {
            const Vector3 d = m.bindPose( chain[i] ).translation - m.bindPose( i ).translation;
            if ( Vector3Length( d ) > 1e-4f ) f.m_axis[i] = Vector3Normalize( d );
        }
        const std::string &name = m.boneName( i );
        auto               has = [&]( const char *s ) { return name.find( s ) != std::string::npos; };
        if ( has( "pelvis" ) || has( "spine" ) || has( "thigh" ) || has( "calf" ) || has( "upperarm" ) || has( "lowerarm" ) )
            f.m_girth[i] = 1.0f;
        else if ( has( "clavicle" ) || has( "neck" ) )
            f.m_girth[i] = 0.5f;
    }
    if ( f.m_eyes < 0 || f.m_brows < 0 ) return f;
    // The other eye: the mirror of the first (the body is symmetric).
    f.m_centre[1] = { -f.m_centre[0].x, f.m_centre[0].y, f.m_centre[0].z };
    f.m_eye[0] = halfMesh( model.meshes[f.m_eyes], 1.0f );
    f.m_eye[1] = halfMesh( model.meshes[f.m_eyes], -1.0f );
    // The lids take the skin round the eye: of the body's points in a ring round it, the one a little darker than
    // their middle (a lid is a shade darker than the brow's bone and the cheek; the lashes' line is far darker).
    const Mesh      &body = model.meshes[f.m_body];
    const Texture2D &skin = model.materials[model.meshMaterial[f.m_body]].maps[MATERIAL_MAP_ALBEDO].texture;
    Vector2          uv = { 0.5f, 0.5f };
    if ( body.texcoords && skin.id > 0 )
    {
        Image img = LoadImageFromTexture( skin );
        ImageFormat( &img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 );
        const Color *px = static_cast<const Color *>( img.data );
        std::vector<std::pair<float, int>> ring;   // luminance, vertex
        for ( int i = 0; i < body.vertexCount; ++i )
        {
            const Vector3 p = { body.vertices[i * 3], body.vertices[i * 3 + 1], body.vertices[i * 3 + 2] };
            const float   d = Vector3Distance( p, f.m_centre[0] );
            if ( d < 1.3f * f.m_radius || d > 2.6f * f.m_radius || p.z < f.m_centre[0].z ) continue;
            const float u = body.texcoords[i * 2] - std::floor( body.texcoords[i * 2] );
            const float v = body.texcoords[i * 2 + 1] - std::floor( body.texcoords[i * 2 + 1] );
            const Color c = px[std::min( static_cast<int>( v * img.height ), img.height - 1 ) * img.width +
                               std::min( static_cast<int>( u * img.width ), img.width - 1 )];
            ring.push_back( { 0.30f * c.r + 0.59f * c.g + 0.11f * c.b, i } );
        }
        UnloadImage( img );
        if ( !ring.empty() )
        {
            std::sort( ring.begin(), ring.end() );
            const float want = ring[ring.size() / 2].first * 0.9f;
            int         pick = ring[0].second;
            float       off = 1e9f;
            for ( const auto &[lum, i] : ring )
                if ( std::fabs( lum - want ) < off )
                {
                    off = std::fabs( lum - want );
                    pick = i;
                }
            uv = { body.texcoords[pick * 2], body.texcoords[pick * 2 + 1] };
        }
    }
    f.m_lids = lidMesh( f, m.head(), uv );
    const Texture2D &hair = model.materials[model.meshMaterial[f.m_brows]].maps[MATERIAL_MAP_ALBEDO].texture;
    for ( int h = 0; h < HairCount; ++h )
        f.m_browTex[h] = hair.id > 0 ? tintedBrows( hair, Hair[h] ) : Texture2D{};
    f.m_ok = true;
    return f;
}

/**
 * @brief A turn about a point of the rest pose, to put in front of a bone's skin matrix.
 * @param[in] q      the turn
 * @param[in] pivot  the point
 * @return the matrix
 */
Matrix turnAbout( Quaternion q, Vector3 pivot )
{
    return MatrixMultiply( MatrixMultiply( MatrixTranslate( -pivot.x, -pivot.y, -pivot.z ), QuaternionToMatrix( q ) ),
                           MatrixTranslate( pivot.x, pivot.y, pivot.z ) );
}

}   // namespace

LooksS looksOf( const std::string &name, bool female )
{
    LooksS l;
    if ( name.empty() ) return l;
    const unsigned h = hashName( name );
    const unsigned a = mix32( h ), b = mix32( a ), c = mix32( b ), d = mix32( c );
    // The average of two draws: most near the middle, a few tall or short, broad or slight.
    const float tall = 0.5f * ( unit( a ) + unit( a >> 16 ) ), broad = 0.5f * ( unit( b ) + unit( b >> 16 ) );
    l.m_height = ( female ? 0.94f : 0.945f ) + 0.115f * tall;
    l.m_build = ( female ? 0.90f : 0.93f ) + 0.19f * broad;
    int pick = static_cast<int>( c % 100u );
    l.m_hair = 0;
    while ( l.m_hair < HairCount - 1 && pick >= HairShare[l.m_hair] ) pick -= HairShare[l.m_hair++];
    l.m_seed = d;
    return l;
}

Color hairColor( int i )
{
    return Hair[std::clamp( i, 0, HairCount - 1 )];
}

float blinkAt( float time, unsigned seed )
{
    // Each beat of 4.4 s holds one blink at a place of its own in it (an eye blinks every three to six seconds).
    constexpr float Beat = 4.4f;
    const float     t = time + unit( seed ) * Beat;
    const int       beat = static_cast<int>( std::floor( t / Beat ) );
    float           shut = 0.0f;
    for ( int k = beat - 1; k <= beat; ++k )
    {
        const unsigned h = mix32( seed ^ static_cast<unsigned>( k * 7919 ) );
        const float    start = static_cast<float>( k ) * Beat + 0.4f + 3.4f * unit( h );
        const int      times = ( h >> 20 ) % 6 == 0 ? 2 : 1;   // now and then a double blink
        for ( int i = 0; i < times; ++i )
        {
            // Down in 60 ms, shut for 40, up again in 110.
            const float u = t - start - 0.32f * static_cast<float>( i );
            if ( u < 0.0f || u > 0.21f ) continue;
            const float s = u < 0.06f ? smooth01( u / 0.06f ) : u < 0.10f ? 1.0f : 1.0f - smooth01( ( u - 0.10f ) / 0.11f );
            shut = std::max( shut, s );
        }
    }
    return shut;
}

void drawFace( Renderer &r, const SkinModel &m, const Matrix *bones, int count, const Matrix &world,
               const LooksS &looks, float time, const Vector3 *gaze )
{
    if ( r.inShadowPass() || !bones || count <= m.head() ) return;
    FaceRigS &f = rigOf( m );
    if ( !f.m_ok ) return;
    const Model &model = m.m_body;
    const int    head = m.head();
    // Only where a face is more than a few pixels: the head's distance against the camera's opening (at FaceReach
    // metres to a 45-degree view the eyes are a pixel or two).
    {
        const Vector3 at = Vector3Transform( f.m_centre[0], MatrixMultiply( bones[head], world ) );
        const float   open = std::tan( 0.5f * r.camera().fovy * DegToRad );
        if ( Vector3Distance( at, r.cameraPosition() ) * open > FaceReach * 0.414f ) return;
    }
    // The brows in the hair's colour.
    {
        Material brows = model.materials[model.meshMaterial[f.m_brows]];
        const Texture2D &t = f.m_browTex[std::clamp( looks.m_hair, 0, HairCount - 1 )];
        if ( t.id > 0 ) brows.maps[MATERIAL_MAP_ALBEDO].texture = t;
        r.drawSkinned( model.meshes[f.m_brows], brows, bones, count, world );
    }
    static thread_local std::vector<Matrix> turned;
    turned.assign( bones, bones + count );
    const Matrix onHead = MatrixMultiply( bones[head], world );
    // Each eye turned about its own middle towards what it looks at (within what an eye can turn); else straight.
    const Material &eyeMaterial = model.materials[model.meshMaterial[f.m_eyes]];
    for ( int e = 0; e < 2; ++e )
    {
        Quaternion q = QuaternionIdentity();
        if ( gaze )
        {
            const Vector3 to = Vector3Transform( *gaze, MatrixInvert( onHead ) ) - f.m_centre[e];
            const float   flat = std::sqrt( to.x * to.x + to.z * to.z );
            if ( to.z > 0.05f * Vector3Length( to ) )
            {
                const float yaw = clampf( std::atan2( to.x, to.z ), -GazeYaw, GazeYaw );
                const float pitch = clampf( std::atan2( to.y, flat ), -GazePitch, GazePitch );
                q = QuaternionMultiply( QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -pitch ),
                                        QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, yaw ) );
            }
        }
        turned[head] = MatrixMultiply( turnAbout( q, f.m_centre[e] ), bones[head] );
        r.drawSkinned( f.m_eye[e], eyeMaterial, turned.data(), count, world );
    }
    // The lids, down over the eyes in a blink (else they rest turned up under the brows, not drawn).
    // COLDGOLD_LIDS=0.5 holds them half shut, to look at them up close.
    static const char *held = std::getenv( "COLDGOLD_LIDS" );
    const float        shut = held ? clampf( static_cast<float>( std::atof( held ) ), 0.0f, 1.0f )
                                   : blinkAt( time < 0.0f ? r.time() : time, looks.m_seed );
    if ( shut > 0.02f )
    {
        const Vector3 pivot = { 0.0f, f.m_centre[0].y, f.m_centre[0].z };
        turned[head] = MatrixMultiply(
            turnAbout( QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -( 1.0f - shut ) * LidOpen ), pivot ), bones[head] );
        r.drawSkinned( f.m_lids, model.materials[model.meshMaterial[f.m_body]], turned.data(), count, world );
    }
}

void applyBuild( const SkinModel &m, std::vector<Matrix> &bones, const LooksS &looks )
{
    if ( std::fabs( looks.m_build - 1.0f ) < 0.005f ) return;
    const FaceRigS &f = rigOf( m );
    const int       n = std::min( static_cast<int>( bones.size() ), static_cast<int>( f.m_girth.size() ) );
    for ( int i = 0; i < n; ++i )
    {
        if ( f.m_girth[i] <= 0.0f ) continue;
        // Across the bone about its own line in the rest pose: w I + (1 - w) d d^T, the bone's start kept in place.
        const float   w = 1.0f + ( looks.m_build - 1.0f ) * f.m_girth[i];
        const Vector3 d = f.m_axis[i], p = m.bindPose( i ).translation;
        Matrix        g = MatrixIdentity();
        g.m0 = w + ( 1.0f - w ) * d.x * d.x;
        g.m5 = w + ( 1.0f - w ) * d.y * d.y;
        g.m10 = w + ( 1.0f - w ) * d.z * d.z;
        g.m4 = g.m1 = ( 1.0f - w ) * d.x * d.y;
        g.m8 = g.m2 = ( 1.0f - w ) * d.x * d.z;
        g.m9 = g.m6 = ( 1.0f - w ) * d.y * d.z;
        const Vector3 moved = Vector3Transform( p, g );
        g.m12 = p.x - moved.x;
        g.m13 = p.y - moved.y;
        g.m14 = p.z - moved.z;
        bones[i] = MatrixMultiply( g, bones[i] );
    }
}

const std::vector<Matrix> &withBuild( const SkinModel &m, const std::vector<Matrix> &bones, const LooksS &looks )
{
    if ( std::fabs( looks.m_build - 1.0f ) < 0.005f ) return bones;
    static thread_local std::vector<Matrix> built;
    built = bones;
    applyBuild( m, built, looks );
    return built;
}

Matrix heightAbout( const Matrix &world, const LooksS &looks, Vector3 feet )
{
    if ( std::fabs( looks.m_height - 1.0f ) < 0.001f ) return world;
    const float s = looks.m_height;
    const Matrix local = MatrixMultiply( MatrixMultiply( MatrixTranslate( -feet.x, -feet.y, -feet.z ), MatrixScale( s, s, s ) ),
                                         MatrixTranslate( feet.x, feet.y, feet.z ) );
    return MatrixMultiply( local, world );
}

void prepareFace( const SkinModel &m )
{
    rigOf( m );
}

void unloadFaces()
{
    for ( auto &[model, f] : faces() )
    {
        if ( !f.m_ok ) continue;
        for ( Mesh &e : f.m_eye ) UnloadMesh( e );
        UnloadMesh( f.m_lids );
        for ( Texture2D &t : f.m_browTex )
            if ( t.id > 0 ) UnloadTexture( t );
    }
    faces().clear();
}

}   // namespace coldgold
