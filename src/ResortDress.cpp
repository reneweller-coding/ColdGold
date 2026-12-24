/**
 * @file ResortDress.cpp
 * @brief The resort's village, hotels, lifts, forest and lamps. Buildings are one generic block (storeys, windows,
 *        balconies, a roof of a few kinds) that each village style fills in with its own proportions, colours and
 *        extras; the landmarks (a bell tower, a pagoda, a television tower) are shapes of their own.
 * @author Rene Weller
 */
#include "ResortDress.h"

#include "Boards.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

void DressAreaS::keepOutPath( const std::vector<Vector2> &points, float half )
{
    if ( points.size() == 1 ) m_keepOut.push_back( { points[0], points[0], half } );
    for ( size_t i = 0; i + 1 < points.size(); ++i ) m_keepOut.push_back( { points[i], points[i + 1], half } );
}

void DressAreaS::keepOutBox( Vector2 centre, float halfX, float halfZ )
{
    // The capsule of the longer side's middle line, as thick as the shorter half side (a little more at the ends).
    if ( halfX >= halfZ )
        m_keepOut.push_back( { { centre.x - ( halfX - halfZ ), centre.y }, { centre.x + ( halfX - halfZ ), centre.y }, halfZ * 1.15f } );
    else
        m_keepOut.push_back( { { centre.x, centre.y - ( halfZ - halfX ) }, { centre.x, centre.y + ( halfZ - halfX ) }, halfX * 1.15f } );
}

namespace
{

/** @return the distance from a point to a segment */
float segmentDistance( float x, float z, Vector2 a, Vector2 b )
{
    const float dx = b.x - a.x, dz = b.y - a.y, l2 = dx * dx + dz * dz;
    const float t = l2 > 1e-6f ? clampf( ( ( x - a.x ) * dx + ( z - a.y ) * dz ) / l2, 0.0f, 1.0f ) : 0.0f;
    return std::hypot( x - ( a.x + t * dx ), z - ( a.y + t * dz ) );
}

}   // namespace

bool DressAreaS::blocked( float x, float z, float margin ) const
{
    if ( std::hypot( x - m_centre.x, z - m_centre.z ) < m_inner + margin ) return true;
    for ( const KeepOutS &k : m_keepOut )
        if ( segmentDistance( x, z, k.m_a, k.m_b ) < k.m_half + margin ) return true;
    return false;
}

namespace
{

constexpr Color ColGrey = { 150, 154, 160, 255 };   ///< steel

/** @brief A building's place: local x to its right, z to its front, y up. */
struct FrameS
{
    Vector3 m_at{};      ///< the foot of its middle
    float   m_c = 1.0f;  ///< cos of its turn
    float   m_s = 0.0f;  ///< sin of its turn

    FrameS( Vector3 at, float yaw ) : m_at( at ), m_c( std::cos( yaw ) ), m_s( std::sin( yaw ) ) {}

    /** @return a place in the world */
    Vector3 p( float x, float y, float z ) const { return { m_at.x + m_c * x + m_s * z, m_at.y + y, m_at.z - m_s * x + m_c * z }; }
    /** @return a direction in the world */
    Vector3 d( float x, float y, float z ) const { return { m_c * x + m_s * z, y, -m_s * x + m_c * z }; }
    /** @return its turn */
    float yaw() const { return std::atan2( m_s, m_c ); }
};

/** @brief A quad wound so that it faces the hint's side. */
void quadOut( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 hint, Color col )
{
    if ( Vector3DotProduct( Vector3CrossProduct( b - a, c - a ), hint ) < 0.0f ) mb.quad( a, d, c, b, col );
    else
        mb.quad( a, b, c, d, col );
}

/** @brief A triangle wound so that it faces the hint's side. */
void triOut( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 hint, Color col )
{
    if ( Vector3DotProduct( Vector3CrossProduct( b - a, c - a ), hint ) < 0.0f ) mb.triangle( a, c, b, col );
    else
        mb.triangle( a, b, c, col );
}

/** @brief A box in a frame: centre (local), half extents. */
void boxIn( MeshBuilder &mb, const FrameS &f, float x, float y, float z, float hx, float hy, float hz, Color col )
{
    mb.box( f.p( x, y, z ), f.d( hx, 0, 0 ), f.d( 0, hy, 0 ), f.d( 0, 0, hz ), col );
}

/** @brief The kinds of roofs. */
enum class RoofE : int
{
    GABLE = 0,   ///< two slopes, the ridge along the depth
    HIP = 1,     ///< four slopes; with a curl up-swept eaves (the pagoda's)
    FLAT = 2     ///< a flat roof under snow
};

/** @brief What a building is: proportions, colours, extras. */
struct SpecS
{
    float  m_hx = 4.0f;           ///< half width (local x)
    float  m_hz = 5.0f;           ///< half depth
    int    m_floors = 2;          ///< storeys
    float  m_floorH = 2.7f;       ///< a storey's height
    Color  m_lower = { 236, 228, 214, 255 };   ///< the ground storey's wall
    Color  m_upper = { 150, 104, 66, 255 };    ///< the upper storeys' wall
    Color  m_trim = { 236, 232, 224, 255 };    ///< corner posts, window frames
    Color  m_roof = { 72, 64, 62, 255 };       ///< the roof's own material (under the snow)
    float  m_snowShare = 0.8f;    ///< how much of the roof the snow covers (0 bare .. 1 white)
    RoofE  m_roofKind = RoofE::GABLE;   ///< the roof
    float  m_rise = 2.4f;         ///< the roof's height over its walls
    float  m_over = 1.1f;         ///< the eaves' overhang
    float  m_curl = 0.0f;         ///< a hip roof's corners lifted (m)
    bool   m_balcony = false;     ///< a wooden balcony on the first upper storey's front
    bool   m_shutters = false;    ///< coloured shutters
    bool   m_dormers = false;     ///< small gabled windows in the roof
    bool   m_chimney = true;      ///< a chimney
    bool   m_posts = false;       ///< timber posts on the front (a porch)
    bool   m_bands = false;       ///< long window bands instead of single windows
    bool   m_logs = false;        ///< horizontal log courses (dark bands)
    bool   m_trimPosts = true;    ///< corner posts
    Color  m_shutter = { 150, 44, 36, 255 };   ///< the shutters
    float  m_winW = 0.50f;        ///< half width of a window
    float  m_winH = 0.58f;        ///< half height of a window
    float  m_winGap = 2.7f;       ///< the windows' spacing along a wall
    float  m_jetty = 0.0f;        ///< the upper storeys stand out this far over the ground storey
};

/** @brief What the building functions work with. */
struct CtxS
{
    MeshBuilder   &m_props;    ///< buildings
    MeshBuilder   &m_lamps;    ///< lit windows
    MeshBuilder   &m_signs;    ///< boards
    const ResortS &m_resort;   ///< the resort
    bool           m_night;    ///< lit
    int            m_quality;  ///< 0 .. 2
    Rng           &m_rng;      ///< randomness
    unsigned       m_seed;     ///< for the sponsors' order
    int            m_signK = 0;   ///< the next board
    std::vector<Vector4> *m_chimneys = nullptr;   ///< where the chimneys' tops are (their smoke; ResortLife.cpp)

    /**
     * @param[in] dim  1: this window is dark
     * @return a window's colour: warm light at night (each a little different), dark glass by day
     */
    Color window( float dim = 0.0f ) const
    {
        if ( m_night )
        {
            // A city's office windows are cooler and dimmer than a village's, and many floors stand dark.
            const bool  city = m_resort.m_village == VillageE::CITY;
            const float k = ( dim > 0.5f ? 0.42f : 0.8f + 0.2f * m_rng.uniform() ) * ( city ? 0.55f : 1.0f );
            return { static_cast<unsigned char>( m_resort.m_lamp.r * k ), static_cast<unsigned char>( m_resort.m_lamp.g * k ),
                     static_cast<unsigned char>( m_resort.m_lamp.b * k * 0.92f ), 255 };
        }
        return { 52, 62, 78, 255 };
    }
};

/** @brief A window quad on a wall: centre, outward normal (horizontal), half width and height. */
void windowQuad( CtxS &c, Vector3 centre, Vector3 n, float hw, float hh, Color col, bool lit )
{
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
    const Vector3 up = { 0, 1, 0 };
    const Vector3 p = centre + n * 0.04f;
    MeshBuilder  &mb = lit ? c.m_lamps : c.m_props;
    mb.quad( p - right * hw - up * hh, p + right * hw - up * hh, p + right * hw + up * hh, p - right * hw + up * hh, col );
}

/** @brief A storey's window band of an office tower at night: dark glass, here and there a lit room, each in a light of its own. */
void officeBand( CtxS &c, Vector3 centre, Vector3 n, float half, float high )
{
    windowQuad( c, centre, n, half, high, { 26, 32, 46, 255 }, false );
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
    const int     rooms = std::clamp( static_cast<int>( half * 2.0f / 2.8f ), 2, 14 );
    for ( int i = 0; i < rooms; ++i )
    {
        // (By its place: the town's own randomness stays as it was.)
        const float h = std::fabs( std::sin( centre.x * 12.99f + centre.y * 78.23f + centre.z * 37.72f + n.x * 5.1f + 9.73f * static_cast<float>( i ) ) * 43758.5453f );
        const float pick = h - std::floor( h ), other = std::fmod( h * 7.13f, 1.0f );
        if ( pick > 0.30f ) continue;
        const float k = 0.20f + 0.32f * other;
        const Color light = std::fmod( h * 3.7f, 1.0f ) < 0.35f ? Color{ 205, 220, 240, 255 } : c.m_resort.m_lamp;
        const float at = ( ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( rooms ) * 2.0f - 1.0f ) * half;
        windowQuad( c, centre + right * at + n * 0.03f, n, half / static_cast<float>( rooms ) * 0.86f, high * 0.86f, scaleColor( light, k ), true );
    }
}

/** @brief The roof's snow colour (a shade under the snow on the ground: it lies on a slope). */
Color roofColor( const CtxS &c, const SpecS &s )
{
    return mixColor( s.m_roof, mixColor( c.m_resort.m_snow, { 228, 233, 242, 255 }, 0.45f ), s.m_snowShare );
}

/** @brief A hip or gable roof over a footprint of half sizes (hx, hz) at height y0. */
void roofIn( CtxS &c, const FrameS &f, const SpecS &s, float y0 )
{
    MeshBuilder &mb = c.m_props;
    const Color  col = roofColor( c, s );
    const Color  wall = s.m_floors > 1 ? s.m_upper : s.m_lower;
    const float  X = s.m_hx + s.m_over, Z = s.m_hz + s.m_over;
    if ( s.m_roofKind == RoofE::FLAT )
    {
        // A slab of snow with a low parapet.
        boxIn( mb, f, 0, y0 + 0.2f, 0, s.m_hx + 0.15f, 0.2f, s.m_hz + 0.15f, mixColor( col, c.m_resort.m_snow, 0.6f ) );
        if ( c.m_quality >= 1 )
            for ( float sg : { -1.0f, 1.0f } )
            {
                boxIn( mb, f, sg * ( s.m_hx + 0.1f ), y0 + 0.5f, 0, 0.1f, 0.3f, s.m_hz + 0.2f, s.m_lower );
                boxIn( mb, f, 0, y0 + 0.5f, sg * ( s.m_hz + 0.1f ), s.m_hx + 0.2f, 0.3f, 0.1f, s.m_lower );
            }
        return;
    }
    // The eave is lower than the wall's top by the slope over the overhang.
    const float slope = s.m_rise / std::max( s.m_hx, 0.5f );
    const float ye = y0 - s.m_over * slope * ( s.m_roofKind == RoofE::GABLE ? 1.0f : 0.8f ), yr = y0 + s.m_rise;
    // The roof's underside, a darker board: seen from below the overhang shows it (with the back faces culled the
    // sky showed through it).
    const Color under = scaleColor( wall, 0.45f );
    auto        roofQuad = [&]( Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector3 hint )
    {
        quadOut( mb, p0, p1, p2, p3, hint, col );
        quadOut( mb, p0, p1, p2, p3, Vector3Negate( hint ), under );
    };
    auto roofTri = [&]( Vector3 p0, Vector3 p1, Vector3 p2, Vector3 hint )
    {
        triOut( mb, p0, p1, p2, hint, col );
        triOut( mb, p0, p1, p2, Vector3Negate( hint ), under );
    };
    if ( s.m_roofKind == RoofE::GABLE )
    {
        roofQuad( f.p( -X, ye, -Z ), f.p( -X, ye, Z ), f.p( 0, yr, Z ), f.p( 0, yr, -Z ), f.d( -slope, 1.0f, 0 ) );
        roofQuad( f.p( X, ye, Z ), f.p( X, ye, -Z ), f.p( 0, yr, -Z ), f.p( 0, yr, Z ), f.d( slope, 1.0f, 0 ) );
        // The gables' triangles in the wall's colour.
        for ( float sg : { -1.0f, 1.0f } )
            triOut( mb, f.p( -s.m_hx, y0, sg * s.m_hz ), f.p( s.m_hx, y0, sg * s.m_hz ), f.p( 0, yr - 0.05f, sg * s.m_hz ), f.d( 0, 0, sg ), wall );
        // A thin ridge cap of snow.
        if ( c.m_quality >= 2 ) boxIn( mb, f, 0, yr + 0.06f, 0, 0.18f, 0.08f, Z, mixColor( col, WHITE, 0.4f ) );
        return;
    }
    // A hip roof: the eave a polygon of corners (lifted by the curl) and the middles of its sides; the ridge shorter
    // than the roof is long.
    const float   a = std::max( Z - X, 0.0f ) * 0.8f;
    const float   yc = ye + s.m_curl;
    const Vector3 cA = f.p( -X, yc, -Z ), cB = f.p( -X, yc, Z ), cC = f.p( X, yc, Z ), cD = f.p( X, yc, -Z );
    const Vector3 mL = f.p( -X, ye, 0 ), mR = f.p( X, ye, 0 ), mF = f.p( 0, ye, Z ), mB = f.p( 0, ye, -Z );
    const Vector3 r0 = f.p( 0, yr, -a ), r1 = f.p( 0, yr, a );
    const Vector3 up = { 0, 1, 0 };
    roofTri( cA, mL, r0, up + f.d( -0.6f, 0, 0 ) );
    roofTri( mL, r1, r0, up + f.d( -0.6f, 0, 0 ) );
    roofTri( mL, cB, r1, up + f.d( -0.6f, 0, 0 ) );
    roofTri( cB, mF, r1, up + f.d( 0, 0, 0.6f ) );
    roofTri( mF, cC, r1, up + f.d( 0, 0, 0.6f ) );
    roofTri( cC, mR, r1, up + f.d( 0.6f, 0, 0 ) );
    roofTri( mR, r0, r1, up + f.d( 0.6f, 0, 0 ) );
    roofTri( mR, cD, r0, up + f.d( 0.6f, 0, 0 ) );
    roofTri( cD, mB, r0, up + f.d( 0, 0, -0.6f ) );
    roofTri( mB, cA, r0, up + f.d( 0, 0, -0.6f ) );
}

/** @brief One generic building: walls, windows, door, roof, extras. */
void building( CtxS &c, const FrameS &f, const SpecS &s )
{
    MeshBuilder &mb = c.m_props;
    const float  h1 = s.m_floorH, H = s.m_floorH * static_cast<float>( s.m_floors );
    // The walls: the ground storey and the upper ones (which may stand out a little).
    boxIn( mb, f, 0, h1 * 0.5f, 0, s.m_hx, h1 * 0.5f, s.m_hz, s.m_lower );
    if ( s.m_floors > 1 )
        boxIn( mb, f, 0, h1 + ( H - h1 ) * 0.5f, 0, s.m_hx + s.m_jetty, ( H - h1 ) * 0.5f, s.m_hz + s.m_jetty, s.m_upper );
    if ( s.m_logs && c.m_quality >= 2 )
        for ( float y = 0.6f; y < H; y += 0.9f )
            for ( float sg : { -1.0f, 1.0f } )
            {
                boxIn( mb, f, sg * s.m_hx, y, 0, 0.04f, 0.05f, s.m_hz, scaleColor( s.m_upper, 0.72f ) );
                boxIn( mb, f, 0, y, sg * s.m_hz, s.m_hx, 0.05f, 0.04f, scaleColor( s.m_upper, 0.72f ) );
            }
    if ( s.m_trimPosts && c.m_quality >= 1 )
        for ( float sx : { -1.0f, 1.0f } )
            for ( float sz : { -1.0f, 1.0f } ) boxIn( mb, f, sx * s.m_hx, H * 0.5f, sz * s.m_hz, 0.14f, H * 0.5f, 0.14f, s.m_trim );
    // The windows, a row for each storey on the four walls; the front's ground storey has the door in its middle.
    for ( int fl = 0; fl < s.m_floors; ++fl )
    {
        const float y = ( static_cast<float>( fl ) + 0.55f ) * s.m_floorH + 0.1f;
        const float jet = fl > 0 ? s.m_jetty : 0.0f;
        for ( int side = 0; side < 4; ++side )
        {
            const bool    ends = side < 2;                          // the gable (z) walls
            const float   half = ends ? s.m_hx : s.m_hz;            // the wall's half length
            const float   off = ( ends ? s.m_hz : s.m_hx ) + jet;   // its distance from the middle
            const float   sg = side % 2 == 0 ? 1.0f : -1.0f;
            const Vector3 n = ends ? f.d( 0, 0, sg ) : f.d( sg, 0, 0 );
            const int     count = s.m_bands ? 1 : std::max( 1, static_cast<int>( ( 2.0f * half - 1.0f ) / s.m_winGap + 0.5f ) );
            for ( int k = 0; k < count; ++k )
            {
                const float along = ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( count ) * 2.0f * half - half;
                if ( side == 0 && fl == 0 && count % 2 == 1 && k == count / 2 )
                {
                    // The door: dark wood.
                    windowQuad( c, f.p( 0, 1.05f, off ), n, 0.55f, 1.05f, scaleColor( s.m_upper, 0.55f ), false );
                    continue;
                }
                const Vector3 centre = ends ? f.p( along, y, sg * off ) : f.p( sg * off, y, along );
                const float   hw = s.m_bands ? half * 0.88f : s.m_winW;
                const float   dim = c.m_rng.uniform() < ( c.m_resort.m_village == VillageE::CITY ? 0.5f : 0.3f ) ? 1.0f : 0.0f;
                // A frame behind the glass, the glass itself lit at night.
                if ( !s.m_bands && c.m_quality >= 1 ) windowQuad( c, centre - n * 0.02f, n, hw + 0.1f, s.m_winH + 0.1f, s.m_trim, false );
                const Color glass = c.window( dim );
                if ( s.m_bands && c.m_night && c.m_quality >= 1 )
                    officeBand( c, centre, n, hw, s.m_winH );
                else
                    windowQuad( c, centre, n, hw, s.m_winH, glass, true );
                if ( s.m_shutters && c.m_quality >= 2 && !s.m_bands )
                {
                    const Vector3 right = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, n ) );
                    for ( float sx : { -1.0f, 1.0f } ) windowQuad( c, centre + right * sx * ( hw + 0.38f ), n, 0.26f, s.m_winH + 0.1f, s.m_shutter, false );
                }
            }
        }
    }
    // A balcony on the front of the first upper storey.
    if ( s.m_balcony && s.m_floors > 1 )
    {
        const float zb = s.m_hz + s.m_jetty;
        boxIn( mb, f, 0, h1 + 0.02f, zb + 0.55f, s.m_hx * 0.9f, 0.08f, 0.55f, s.m_upper );
        boxIn( mb, f, 0, h1 + 0.55f, zb + 1.05f, s.m_hx * 0.9f, 0.45f, 0.04f, scaleColor( s.m_upper, 0.8f ) );
        boxIn( mb, f, -s.m_hx * 0.9f, h1 + 0.55f, zb + 0.55f, 0.04f, 0.45f, 0.5f, scaleColor( s.m_upper, 0.8f ) );
        boxIn( mb, f, s.m_hx * 0.9f, h1 + 0.55f, zb + 0.55f, 0.04f, 0.45f, 0.5f, scaleColor( s.m_upper, 0.8f ) );
    }
    // Posts on the front under the eaves (a porch).
    if ( s.m_posts && c.m_quality >= 1 )
    {
        boxIn( mb, f, 0, 0.08f, s.m_hz + 1.1f, s.m_hx * 0.6f, 0.08f, 1.1f, scaleColor( s.m_upper, 0.8f ) );
        for ( float sx : { -1.0f, 1.0f } )
            boxIn( mb, f, sx * s.m_hx * 0.6f, h1 * 0.5f, s.m_hz + 2.0f, 0.12f, h1 * 0.5f, 0.12f, scaleColor( s.m_upper, 0.8f ) );
        boxIn( mb, f, 0, h1 + 0.05f, s.m_hz + 1.05f, s.m_hx * 0.6f + 0.2f, 0.1f, 1.15f, roofColor( c, s ) );
    }
    roofIn( c, f, s, H );
    // Dormers: small bays in the roof's front slope.
    if ( s.m_dormers && c.m_quality >= 1 && s.m_roofKind == RoofE::GABLE )
        for ( float sx : { -0.5f, 0.5f } )
        {
            const float x = sx * s.m_hx, ys = H + s.m_rise * ( 1.0f - std::fabs( x ) / s.m_hx );
            boxIn( mb, f, x, ys - 0.3f, 0, 0.7f, 0.7f, 0.9f, s.m_upper );
            boxIn( mb, f, x, ys + 0.62f, 0, 0.9f, 0.08f, 1.05f, roofColor( c, s ) );
            windowQuad( c, f.p( x, ys - 0.2f, 0.92f ), f.d( 0, 0, 1 ), 0.34f, 0.38f, c.window(), true );
        }
    if ( s.m_chimney )
    {
        const float x = s.m_hx * 0.45f * ( c.m_rng.uniform() < 0.5f ? 1.0f : -1.0f ), z = -s.m_hz * 0.35f;
        boxIn( mb, f, x, H + s.m_rise * 0.8f, z, 0.32f, s.m_rise * 0.8f + 0.7f, 0.32f, { 120, 110, 104, 255 } );
        boxIn( mb, f, x, H + s.m_rise * 1.6f + 0.8f, z, 0.4f, 0.08f, 0.4f, mixColor( c.m_resort.m_snow, WHITE, 0.3f ) );
        // Most chimneys smoke (a fire in the stove), each at its own pace (from its place: the village's own
        // randomness stays as it was).
        const Vector3 top = f.p( x, H + s.m_rise * 1.6f + 1.0f, z );
        const float   pick = std::fabs( std::sin( top.x * 12.9898f + top.z * 78.233f ) * 43758.5453f );
        if ( c.m_chimneys && pick - std::floor( pick ) < 0.7f )
            c.m_chimneys->push_back( { top.x, top.y, top.z, std::fmod( pick * 7.31f, 1.0f ) } );
    }
}

/**
 * @brief A sponsor's board on a wall (quality 1 up).
 * @param[in,out] c      the context
 * @param[in]     f      the building
 * @param[in]     x      its middle (local)
 * @param[in]     y      its foot's height
 * @param[in]     z      the wall's place (local z)
 * @param[in]     width  its width (m)
 */
void boardOn( CtxS &c, const FrameS &f, float x, float y, float z, float width )
{
    if ( c.m_quality < 1 ) return;
    const Vector4 cell = signCell( SignE::SPONSOR, venueSponsor( c.m_seed, c.m_signK++ ) );
    // On the front wall (local +z): a viewer outside looks along -z, so local +x lies on his right.
    addSign( c.m_signs, f.p( x - width * 0.5f, y, z + 0.12f ), f.p( x + width * 0.5f, y, z + 0.12f ), f.d( 0, width * 0.25f, 0 ), cell );
}

// ---------------------------------------------------------------------------------------------- the village styles

/** @return one of the colours */
Color pick( Rng &rng, std::initializer_list<Color> list )
{
    return *( list.begin() + rng.below( static_cast<int>( list.size() ) ) );
}

/** @brief A house or a hotel of a village style. */
SpecS houseSpec( const ResortS &r, Rng &rng, bool hotel )
{
    SpecS s;
    switch ( r.m_village )
    {
    case VillageE::CHALETS:
        s.m_hx = hotel ? rng.range( 8.5f, 11.0f ) : rng.range( 4.0f, 5.6f );
        s.m_hz = hotel ? rng.range( 6.0f, 7.5f ) : rng.range( 5.0f, 7.5f );
        s.m_floors = hotel ? 4 : ( rng.uniform() < 0.35f ? 3 : 2 );
        s.m_floorH = 2.7f;
        s.m_lower = rng.uniform() < 0.5f ? Color{ 238, 230, 216, 255 } : Color{ 156, 148, 138, 255 };
        s.m_upper = pick( rng, { Color{ 150, 104, 66, 255 }, Color{ 128, 86, 54, 255 }, Color{ 168, 120, 78, 255 } } );
        s.m_roof = { 78, 66, 60, 255 };
        s.m_snowShare = 0.85f;
        s.m_rise = s.m_hx * 0.5f;
        s.m_over = 1.3f;
        s.m_balcony = true;
        s.m_shutters = rng.uniform() < 0.6f;
        s.m_dormers = hotel;
        s.m_jetty = 0.25f;
        s.m_shutter = pick( rng, { Color{ 150, 44, 36, 255 }, Color{ 44, 96, 70, 255 }, Color{ 40, 70, 120, 255 } } );
        break;
    case VillageE::NORDIC_WOOD:
        s.m_hx = hotel ? rng.range( 7.0f, 9.0f ) : rng.range( 3.4f, 4.6f );
        s.m_hz = hotel ? rng.range( 11.0f, 15.0f ) : rng.range( 4.0f, 6.5f );
        s.m_floors = hotel ? 3 : ( rng.uniform() < 0.3f ? 2 : 1 );
        s.m_floorH = 3.0f;
        s.m_lower = s.m_upper = pick( rng, { Color{ 152, 52, 40, 255 }, Color{ 206, 164, 76, 255 }, Color{ 232, 230, 222, 255 },
                                             Color{ 112, 134, 150, 255 }, Color{ 152, 52, 40, 255 } } );
        s.m_trim = { 238, 236, 230, 255 };
        s.m_roof = { 60, 58, 60, 255 };
        s.m_snowShare = 0.7f;
        s.m_rise = s.m_hx * 0.8f;
        s.m_over = 0.7f;
        s.m_posts = !hotel && rng.uniform() < 0.4f;
        s.m_winW = 0.45f;
        s.m_winH = 0.65f;
        break;
    case VillageE::STONE:
        s.m_hx = hotel ? rng.range( 7.5f, 9.5f ) : rng.range( 3.6f, 5.0f );
        s.m_hz = hotel ? rng.range( 8.0f, 10.0f ) : rng.range( 4.5f, 6.5f );
        s.m_floors = hotel ? 4 : ( rng.uniform() < 0.4f ? 3 : 2 );
        s.m_lower = s.m_upper = mixColor( { 132, 124, 114, 255 }, { 172, 160, 142, 255 }, rng.uniform() );
        s.m_trim = { 108, 100, 92, 255 };
        s.m_roof = { 70, 72, 78, 255 };
        s.m_snowShare = 0.55f;
        s.m_rise = s.m_hx * 0.75f;
        s.m_over = 0.5f;
        s.m_winW = 0.38f;
        s.m_winH = 0.52f;
        s.m_shutters = rng.uniform() < 0.5f;
        s.m_shutter = pick( rng, { Color{ 96, 70, 52, 255 }, Color{ 70, 92, 100, 255 } } );
        break;
    case VillageE::HIGHLAND:
        s.m_hx = hotel ? rng.range( 7.0f, 9.0f ) : rng.range( 3.0f, 4.2f );
        s.m_hz = hotel ? rng.range( 8.0f, 10.0f ) : rng.range( 4.0f, 6.0f );
        s.m_floors = hotel ? 3 : ( rng.uniform() < 0.3f ? 2 : 1 );
        s.m_floorH = 2.8f;
        s.m_lower = s.m_upper = mixColor( { 84, 60, 42, 255 }, { 120, 86, 58, 255 }, rng.uniform() );
        s.m_trim = { 190, 178, 160, 255 };
        s.m_roof = { 92, 80, 70, 255 };
        s.m_snowShare = 0.6f;
        s.m_rise = s.m_hx * 1.1f;
        s.m_over = 1.2f;
        s.m_posts = true;
        s.m_logs = true;
        s.m_winW = 0.4f;
        s.m_winH = 0.5f;
        break;
    case VillageE::LOG_LODGE:
        s.m_hx = hotel ? rng.range( 8.0f, 11.0f ) : rng.range( 4.5f, 6.0f );
        s.m_hz = hotel ? rng.range( 12.0f, 17.0f ) : rng.range( 6.0f, 8.5f );
        s.m_floors = hotel ? 3 : ( rng.uniform() < 0.4f ? 2 : 1 );
        s.m_floorH = 3.0f;
        s.m_lower = s.m_upper = mixColor( { 160, 112, 64, 255 }, { 190, 138, 82, 255 }, rng.uniform() );
        s.m_trim = { 96, 66, 42, 255 };
        s.m_roof = pick( rng, { Color{ 62, 98, 78, 255 }, Color{ 112, 52, 44, 255 }, Color{ 70, 74, 80, 255 } } );
        s.m_snowShare = 0.7f;
        s.m_rise = s.m_hx * 0.4f;
        s.m_over = 1.5f;
        s.m_dormers = hotel;
        s.m_posts = true;
        s.m_logs = true;
        s.m_winW = 0.6f;
        s.m_winH = 0.7f;
        break;
    case VillageE::MODERN:
        s.m_hx = hotel ? rng.range( 7.0f, 9.0f ) : rng.range( 4.5f, 7.0f );
        s.m_hz = hotel ? rng.range( 18.0f, 28.0f ) : rng.range( 5.5f, 9.0f );
        s.m_floors = hotel ? 5 : ( rng.uniform() < 0.5f ? 3 : 2 );
        s.m_floorH = 3.2f;
        s.m_lower = mixColor( { 196, 198, 202, 255 }, { 150, 154, 160, 255 }, rng.uniform() );
        s.m_upper = rng.uniform() < 0.3f ? Color{ 188, 78, 52, 255 } : mixColor( s.m_lower, WHITE, 0.3f );
        s.m_trim = { 120, 124, 130, 255 };
        s.m_roofKind = RoofE::FLAT;
        s.m_roof = { 90, 92, 98, 255 };
        s.m_snowShare = 0.9f;
        s.m_bands = true;
        s.m_winH = 0.85f;
        s.m_chimney = false;
        s.m_trimPosts = false;
        break;
    case VillageE::CITY:
        s.m_hx = hotel ? rng.range( 8.0f, 14.0f ) : rng.range( 6.0f, 11.0f );
        s.m_hz = hotel ? rng.range( 8.0f, 14.0f ) : rng.range( 6.0f, 11.0f );
        s.m_floors = hotel ? 9 + rng.below( 10 ) : 5 + rng.below( 7 );
        s.m_floorH = 4.0f;
        s.m_lower = s.m_upper = mixColor( { 138, 144, 154, 255 }, { 196, 200, 208, 255 }, rng.uniform() );
        s.m_trim = { 100, 106, 116, 255 };
        s.m_roofKind = RoofE::FLAT;
        s.m_roof = { 84, 88, 96, 255 };
        s.m_snowShare = 0.85f;
        s.m_bands = true;
        s.m_winH = 1.1f;
        s.m_chimney = false;
        s.m_trimPosts = false;
        break;
    case VillageE::PAGODA:
        s.m_hx = hotel ? rng.range( 6.5f, 8.0f ) : rng.range( 3.6f, 5.0f );
        s.m_hz = hotel ? rng.range( 12.0f, 16.0f ) : rng.range( 4.4f, 6.4f );
        s.m_floors = hotel ? 2 : 1;
        s.m_floorH = 3.4f;
        s.m_lower = s.m_upper = { 236, 230, 216, 255 };
        s.m_trim = { 64, 46, 38, 255 };
        s.m_roofKind = RoofE::HIP;
        s.m_roof = { 70, 78, 88, 255 };
        s.m_snowShare = 0.55f;
        s.m_rise = s.m_hx * 0.62f;
        s.m_over = 1.8f;
        s.m_curl = 0.55f;
        s.m_winW = 0.7f;
        s.m_winH = 0.9f;
        s.m_chimney = false;
        break;
    case VillageE::Villages: break;
    }
    return s;
}

/** @brief A bell tower and church (stone, chalet, highland and Nordic villages). */
void churchTower( CtxS &c, const FrameS &f )
{
    MeshBuilder &mb = c.m_props;
    const bool   wood = c.m_resort.m_village == VillageE::HIGHLAND || c.m_resort.m_village == VillageE::NORDIC_WOOD;
    const Color  wall = wood ? Color{ 236, 232, 224, 255 } : Color{ 232, 224, 208, 255 };
    // The nave and the tower.
    boxIn( mb, f, 0, 4.5f, 0, 5.0f, 4.5f, 10.0f, wall );
    const Color roof = roofColor( c, SpecS{} );
    for ( float sg : { -1.0f, 1.0f } )
        quadOut( mb, f.p( -6.2f * sg, 8.2f, -11.0f ), f.p( -6.2f * sg, 8.2f, 11.0f ), f.p( 0, 12.2f, 11.0f ), f.p( 0, 12.2f, -11.0f ), f.d( -sg, 1.0f, 0 ), roof );
    triOut( mb, f.p( -5.0f, 9.0f, 10.0f ), f.p( 5.0f, 9.0f, 10.0f ), f.p( 0, 12.1f, 10.0f ), f.d( 0, 0, 1 ), wall );
    triOut( mb, f.p( -5.0f, 9.0f, -10.0f ), f.p( 5.0f, 9.0f, -10.0f ), f.p( 0, 12.1f, -10.0f ), f.d( 0, 0, -1 ), wall );
    boxIn( mb, f, 0, 11.0f, -11.5f, 2.6f, 11.0f, 2.6f, wall );
    mb.frustum( f.p( 0, 22.0f, -11.5f ), 10.0f, 3.2f, 0.15f, 8, mixColor( { 70, 90, 80, 255 }, c.m_resort.m_snow, 0.35f ), { 70, 90, 80, 255 } );
    boxIn( mb, f, 0, 20.5f, -11.5f, 2.7f, 0.6f, 2.7f, { 90, 80, 70, 255 } );
    // The clock, lit at night.
    windowQuad( c, f.p( 0, 17.0f, -8.88f ), f.d( 0, 0, 1 ), 1.1f, 1.1f, c.m_night ? Color{ 255, 236, 190, 255 } : Color{ 226, 218, 200, 255 }, true );
    windowQuad( c, f.p( 0, 6.0f, 10.04f ), f.d( 0, 0, 1 ), 0.7f, 1.6f, c.window(), true );
}

/** @brief A pagoda: five tiers, each a smaller box under up-swept roofs. */
void pagodaTower( CtxS &c, const FrameS &f )
{
    SpecS tier;
    tier.m_roofKind = RoofE::HIP;
    tier.m_roof = { 66, 72, 82, 255 };
    tier.m_snowShare = 0.5f;
    tier.m_curl = 0.6f;
    tier.m_floors = 1;
    float half = 4.2f;
    boxIn( c.m_props, f, 0, 0.5f, 0, half + 2.0f, 0.5f, half + 2.0f, { 150, 146, 140, 255 } );   // the plinth
    float y = 1.0f;
    for ( int t = 0; t < 5; ++t )
    {
        const float h = 2.4f;
        boxIn( c.m_props, f, 0, y + h * 0.5f, 0, half, h * 0.5f, half, { 232, 224, 208, 255 } );
        for ( float sx : { -1.0f, 1.0f } )
            for ( float sz : { -1.0f, 1.0f } ) boxIn( c.m_props, f, sx * half, y + h * 0.5f, sz * half, 0.22f, h * 0.5f, 0.22f, { 150, 52, 40, 255 } );
        windowQuad( c, f.p( 0, y + 1.2f, half ), f.d( 0, 0, 1 ), 0.6f, 0.8f, c.window(), true );
        tier.m_hx = tier.m_hz = half;
        tier.m_over = 1.6f - 0.1f * static_cast<float>( t );
        tier.m_rise = half * 0.55f;
        roofIn( c, f, tier, y + h );
        y += h + half * 0.55f * 0.7f;
        half *= 0.84f;
    }
    c.m_props.frustum( f.p( 0, y, 0 ), 5.0f, 0.22f, 0.04f, 6, { 190, 166, 70, 255 }, { 190, 166, 70, 255 } );
}

/** @brief A television tower: a slender shaft, a pod with a lit ring, an antenna with a red light. */
void tvTower( CtxS &c, const FrameS &f, float scale )
{
    MeshBuilder &mb = c.m_props;
    const float  H = 150.0f * scale;
    mb.frustum( f.p( 0, 0, 0 ), H * 0.58f, 4.0f * scale, 1.4f * scale, 10, { 196, 198, 202, 255 }, { 176, 180, 188, 255 } );
    mb.frustum( f.p( 0, H * 0.58f, 0 ), 6.0f * scale, 3.0f * scale, 8.0f * scale, 14, { 150, 154, 162, 255 }, { 176, 180, 190, 255 }, true );
    mb.frustum( f.p( 0, H * 0.58f + 6.0f * scale, 0 ), 7.0f * scale, 8.0f * scale, 8.0f * scale, 14, { 176, 180, 190, 255 }, { 176, 180, 190, 255 }, true );
    mb.frustum( f.p( 0, H * 0.58f + 13.0f * scale, 0 ), 4.0f * scale, 8.0f * scale, 2.0f * scale, 14, { 176, 180, 190, 255 }, { 150, 154, 162, 255 }, true );
    mb.tube( f.p( 0, H * 0.58f + 17.0f * scale, 0 ), f.p( 0, H, 0 ), 0.6f * scale, 6, { 210, 212, 216, 255 } );
    // The pod's windows: a ring of lit quads.
    const int n = 14;
    for ( int i = 0; i < n; ++i )
    {
        const float   a = 2.0f * Pi * static_cast<float>( i ) / static_cast<float>( n ), r = 8.05f * scale;
        const Vector3 nrm = f.d( std::cos( a ), 0, std::sin( a ) );
        windowQuad( c, f.p( std::cos( a ) * r, H * 0.58f + 9.5f * scale, std::sin( a ) * r ), nrm, 2.0f * scale, 1.4f * scale, c.window(), true );
    }
    c.m_lamps.box( f.p( 0, H + 0.4f, 0 ), { 0.5f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.5f }, c.m_night ? Color{ 255, 40, 30, 255 } : Color{ 120, 40, 36, 255 } );
}

/** @brief A tower block of a city: its window bands, a setback and a red light on top. */
void cityTower( CtxS &c, const FrameS &f, const SpecS &s )
{
    building( c, f, s );
    const float H = s.m_floorH * static_cast<float>( s.m_floors );
    if ( s.m_floors > 9 )
    {
        boxIn( c.m_props, f, 0, H + 2.0f, 0, s.m_hx * 0.5f, 2.0f, s.m_hz * 0.5f, s.m_trim );
        c.m_lamps.box( f.p( 0, H + 4.4f, 0 ), { 0.35f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.35f }, c.m_night ? Color{ 255, 40, 30, 255 } : Color{ 120, 40, 36, 255 } );
    }
    // Lit floors on the front wall: windows at night in a few rows.
    if ( c.m_quality >= 1 )
    {
        const int rows = std::min( s.m_floors, 14 );
        for ( int k = 0; k < rows; ++k )
            if ( const Color glass = c.window( ( k % 2 ) ? 1.0f : 0.0f ); !c.m_night && ( k * 7 + s.m_floors ) % 3 != 0 )
                windowQuad( c, f.p( 0, 1.5f + ( static_cast<float>( k ) + 0.5f ) * H / static_cast<float>( rows ) - 1.5f, s.m_hz ), f.d( 0, 0, 1 ),
                            s.m_hx * 0.5f, 0.9f, glass, true );
    }
}

/** @brief The bigger landmark of the village style: a bell tower, a pagoda, a television tower, a silo and barn. */
void landmark( CtxS &c, const FrameS &f )
{
    switch ( c.m_resort.m_village )
    {
    case VillageE::CITY: tvTower( c, f, 1.0f ); break;
    case VillageE::PAGODA: pagodaTower( c, f ); break;
    case VillageE::MODERN:
    {
        // A hotel's slim tower.
        SpecS s = houseSpec( c.m_resort, c.m_rng, true );
        s.m_hx = 7.0f;
        s.m_hz = 7.0f;
        s.m_floors = 8;
        building( c, f, s );
        break;
    }
    case VillageE::LOG_LODGE:
    {
        // A silo and a long red barn.
        c.m_props.frustum( f.p( -7.0f, 0, 0 ), 14.0f, 2.6f, 2.6f, 10, { 176, 180, 186, 255 }, { 170, 174, 180, 255 }, true );
        c.m_props.frustum( f.p( -7.0f, 14.0f, 0 ), 1.8f, 2.6f, 0.3f, 10, mixColor( { 150, 154, 160, 255 }, c.m_resort.m_snow, 0.4f ), { 150, 154, 160, 255 } );
        SpecS barn = houseSpec( c.m_resort, c.m_rng, false );
        barn.m_hx = 5.0f;
        barn.m_hz = 9.0f;
        barn.m_floors = 1;
        barn.m_floorH = 4.2f;
        barn.m_lower = barn.m_upper = { 150, 54, 42, 255 };
        barn.m_trim = { 238, 236, 230, 255 };
        barn.m_rise = 3.2f;
        barn.m_dormers = false;
        barn.m_posts = false;
        barn.m_logs = false;
        building( c, FrameS( f.p( 9.0f, 0, 0 ), f.yaw() ), barn );
        break;
    }
    default: churchTower( c, f ); break;
    }
}

// ------------------------------------------------------------------------------------------------------- the lifts

/** @brief A station: a low house with a big roof. */
void station( CtxS &c, const FrameS &f, Color body )
{
    SpecS s;
    s.m_hx = 4.0f;
    s.m_hz = 6.0f;
    s.m_floors = 1;
    s.m_floorH = 4.5f;
    s.m_lower = s.m_upper = body;
    s.m_roof = { 90, 94, 100, 255 };
    s.m_snowShare = 0.7f;
    s.m_rise = 1.6f;
    s.m_over = 0.8f;
    s.m_chimney = false;
    s.m_trimPosts = false;
    s.m_bands = true;
    s.m_winH = 1.0f;
    building( c, f, s );
}

/** @brief A cabin or a chair hanging from the cable (into its own builder: they ride the rope, ResortLife.cpp). */
void carrier( MeshBuilder &mb, Vector3 top, Vector3 along, bool gondola, Color paint )
{
    const Vector3 side = Vector3Normalize( Vector3CrossProduct( { 0, 1, 0 }, along ) );
    const Vector3 up = { 0, 1, 0 };
    if ( gondola )
    {
        mb.tube( top, top - up * 2.4f, 0.05f, 4, ColGrey );
        const Vector3 body = top - up * 3.4f;
        mb.box( body, side * 1.05f, up * 0.85f, along * 1.0f, paint );
        mb.box( body + up * 0.1f, side * 1.09f, up * 0.4f, along * 1.04f, { 70, 90, 110, 255 } );
        mb.box( body + up * 0.95f, side * 0.95f, up * 0.06f, along * 0.9f, { 210, 214, 220, 255 } );
    }
    else
    {
        mb.tube( top, top - up * 2.6f, 0.04f, 4, ColGrey );
        const Vector3 seat = top - up * 2.7f;
        mb.box( seat, side * 1.1f, up * 0.05f, along * 0.35f, paint );
        mb.box( seat - along * 0.3f + up * 0.4f, side * 1.1f, up * 0.4f, along * 0.04f, paint );
    }
}

/** @brief A cable between two points, hanging a little: segments of a thin tube. */
void cable( MeshBuilder &mb, Vector3 a, Vector3 b, int quality )
{
    const int   n = quality >= 1 ? 4 : 1;
    const float len = Vector3Distance( a, b );
    Vector3     prev = a;
    for ( int i = 1; i <= n; ++i )
    {
        const float t = static_cast<float>( i ) / static_cast<float>( n );
        Vector3     p = Vector3Lerp( a, b, t );
        p.y -= 0.012f * len * 4.0f * t * ( 1.0f - t );
        mb.tube( prev, p, 0.04f, 4, { 40, 40, 44, 255 } );
        prev = p;
    }
}

}   // namespace

void ResortDressing::build( const ResortS &r, const DressAreaS &area, int quality, bool night, unsigned seed )
{
    unload();
    m_stats = {};
    m_hamlets.clear();
    quality = std::clamp( quality, 0, 2 );
    Rng           rng( static_cast<uint64_t>( r.m_seed ) * 2654435761ull + seed * 7919ull + 17ull );
    MeshBuilder   props, lamps, signs, trees, rides;
    CtxS          c{ props, lamps, signs, r, night, quality, rng, r.m_seed ^ seed };
    m_chimneys.clear();
    m_ropes.clear();
    m_rideList.clear();
    m_groomPath.clear();
    m_groomAt.clear();
    c.m_chimneys = quality >= 1 ? &m_chimneys : nullptr;
    const Vector3 view = area.m_view.x == 0.0f && area.m_view.z == 0.0f ? area.m_centre : area.m_view;

    // What stands where (x, z, radius): buildings and lift lines keep apart.
    struct SpotS
    {
        float m_x, m_z, m_r;
    };
    std::vector<SpotS> spots;
    // The lift lines a groomer may work beside (bottom, top, across), and where the trees stand (x, z).
    struct GroomLineS
    {
        Vector3 m_a, m_b, m_side;
    };
    std::vector<GroomLineS> groomLines;
    std::vector<Vector2>    treeSpots;
    auto               isFlat = [&]( float x, float z, float half, float limit )
    {
        float lo = 1e9f, hi = -1e9f;
        for ( float dx : { -half, 0.0f, half } )
            for ( float dz : { -half, 0.0f, half } )
            {
                const float y = area.height( x + dx, z + dz );
                lo = std::min( lo, y );
                hi = std::max( hi, y );
            }
        return hi - lo < limit;
    };
    auto isFree = [&]( float x, float z, float rad )
    {
        if ( area.blocked( x, z, rad ) ) return false;
        for ( const SpotS &s : spots )
            if ( std::hypot( s.m_x - x, s.m_z - z ) < s.m_r + rad + 2.5f ) return false;
        return true;
    };
    const float inner = area.m_inner, outer = area.m_radius;
    const float treeTop = area.m_centre.y + r.m_treeLine;

    // The hamlets: where the ground is flat and near the venue's floor, spread apart.
    struct HamletS
    {
        float m_x, m_z, m_spread;
    };
    std::vector<HamletS> hamlets;
    const int            nHamlets = std::clamp( ( r.m_houses + r.m_hotels * 3 ) / 9, 1, 4 );
    for ( int h = 0; h < nHamlets; ++h )
    {
        float bestScore = -1e9f, bx = 0, bz = 0;
        // A venue that cut level benches for them names the sites: the next free one.
        if ( static_cast<size_t>( h ) < area.m_hamletSites.size() )
        {
            const Vector2 site = area.m_hamletSites[static_cast<size_t>( h )];
            if ( !area.blocked( site.x, site.y, 30.0f ) )
            {
                hamlets.push_back( { site.x, site.y, 26.0f + 3.0f * static_cast<float>( r.m_houses ) / static_cast<float>( nHamlets ) } );
                m_hamlets.push_back( { site.x, area.height( site.x, site.y ), site.y } );
                continue;
            }
        }
        for ( int t = 0; t < 60; ++t )
        {
            const float a = rng.range( 0.0f, 2.0f * Pi ), d = rng.range( inner + 50.0f, outer * 0.75f );
            const float x = area.m_centre.x + std::cos( a ) * d, z = area.m_centre.z + std::sin( a ) * d;
            if ( area.blocked( x, z, 30.0f ) || !isFlat( x, z, 14.0f, 4.0f ) ) continue;
            float score = -std::fabs( area.height( x, z ) - area.m_centre.y ) * 0.5f - d * 0.05f;
            for ( const HamletS &o : hamlets ) score -= std::max( 0.0f, 220.0f - std::hypot( o.m_x - x, o.m_z - z ) ) * 0.3f;
            if ( score > bestScore )
            {
                bestScore = score;
                bx = x;
                bz = z;
            }
        }
        if ( bestScore > -1e8f )
        {
            hamlets.push_back( { bx, bz, 26.0f + 3.0f * static_cast<float>( r.m_houses ) / static_cast<float>( nHamlets ) } );
            m_hamlets.push_back( { bx, area.height( bx, bz ), bz } );
        }
    }
    // Where a building goes.
    auto placeBuilding = [&]( const HamletS &h, bool hotel, bool landmarkWanted ) -> bool
    {
        const SpecS s = houseSpec( r, rng, hotel );
        float       radius = std::max( s.m_hx, s.m_hz ) + s.m_over;
        if ( landmarkWanted ) radius = r.m_village == VillageE::CITY ? 9.0f : r.m_village == VillageE::PAGODA ? 8.0f : 12.0f;
        for ( int t = 0; t < 30; ++t )
        {
            const float spread = hotel || landmarkWanted ? h.m_spread * 0.7f : h.m_spread;
            const float x = h.m_x + rng.normal() * spread, z = h.m_z + rng.normal() * spread;
            if ( !isFree( x, z, radius ) || !isFlat( x, z, radius * 0.6f, 2.2f ) ) continue;
            // Facing the course, a little off (a city's blocks stand on a grid).
            float yaw = std::atan2( view.x - x, view.z - z ) + rng.range( -0.45f, 0.45f );
            if ( r.m_village == VillageE::CITY ) yaw = std::round( yaw / ( 0.5f * Pi ) ) * 0.5f * Pi;
            const float lowest = std::min( { area.height( x, z ), area.height( x - radius * 0.5f, z ), area.height( x + radius * 0.5f, z ),
                                             area.height( x, z - radius * 0.5f ), area.height( x, z + radius * 0.5f ) } );
            const FrameS f( { x, lowest - 0.15f, z }, yaw );
            if ( landmarkWanted ) landmark( c, f );
            else if ( r.m_village == VillageE::CITY )
                cityTower( c, f, s );
            else
            {
                building( c, f, s );
                if ( hotel )
                    boardOn( c, f, 0.0f, s.m_floorH * static_cast<float>( s.m_floors ) - 1.2f, s.m_hz + s.m_jetty, std::min( 2.0f * s.m_hx * 0.8f, 9.0f ) );
            }
            spots.push_back( { x, z, radius } );
            if ( hotel || landmarkWanted || r.m_village == VillageE::CITY ) ++m_stats.m_hotels;
            else
                ++m_stats.m_houses;
            // A street lamp by it, now and then.
            if ( rng.uniform() < ( hotel ? 1.0f : 0.45f ) )
            {
                const float   la = rng.range( 0.0f, 2.0f * Pi );
                const float   lx = x + std::cos( la ) * ( radius + 2.5f ), lz = z + std::sin( la ) * ( radius + 2.5f );
                const Vector3 base = { lx, area.height( lx, lz ), lz };
                const float   h2 = hotel ? 7.0f : 5.0f;
                props.tube( base, base + Vector3{ 0, h2, 0 }, 0.09f, 5, { 70, 74, 80, 255 } );
                const Color head = night ? r.m_lamp : Color{ 150, 154, 160, 255 };
                lamps.box( base + Vector3{ 0, h2 + 0.15f, 0 }, { 0.25f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 0.25f }, head );
                m_heads.push_back( base + Vector3{ 0, h2 + 0.15f, 0 } );
                ++m_stats.m_lamps;
            }
            return true;
        }
        return false;
    };
    // The landmark of each hamlet, then its hotels, then the houses.
    for ( size_t h = 0; h < hamlets.size(); ++h )
        if ( r.m_village != VillageE::MODERN || h == 0 ) placeBuilding( hamlets[h], false, true );
    for ( int i = 0; i < std::max( 0, r.m_hotels ) && !hamlets.empty(); ++i ) placeBuilding( hamlets[static_cast<size_t>( i ) % hamlets.size()], true, false );
    const int housesTotal = quality == 0 ? r.m_houses * 2 / 3 : r.m_houses;
    for ( int i = 0; i < housesTotal && !hamlets.empty(); ++i ) placeBuilding( hamlets[static_cast<size_t>( i ) % hamlets.size()], false, false );

    // The lift lines: from a station by a hamlet up the slope, masts every 50 m, cables with gondolas or chairs.
    const Color paints[4] = { { 196, 40, 36, 255 }, { 230, 232, 236, 255 }, { 38, 84, 160, 255 }, { 232, 170, 30, 255 } };
    for ( int line = 0; line < r.m_lifts && !hamlets.empty(); ++line )
    {
        bool done = false;
        for ( int t = 0; t < 60 && !done; ++t )
        {
            const HamletS &h = hamlets[static_cast<size_t>( line ) % hamlets.size()];
            const float     away = std::atan2( h.m_z - area.m_centre.z, h.m_x - area.m_centre.x ) + rng.range( -1.1f, 1.1f );
            const Vector2   dir = { std::cos( away ), std::sin( away ) };
            const float     length = rng.range( 320.0f, 520.0f ) * ( 0.6f + 0.4f * r.m_relief );
            const Vector2   b = { h.m_x + dir.x * 30.0f, h.m_z + dir.y * 30.0f };
            const int       spans = std::max( 3, static_cast<int>( length / 50.0f ) );
            bool            ok = true;
            std::vector<Vector3> tops;
            for ( int i = 0; i <= spans && ok; ++i )
            {
                const float x = b.x + dir.x * length * static_cast<float>( i ) / static_cast<float>( spans );
                const float z = b.y + dir.y * length * static_cast<float>( i ) / static_cast<float>( spans );
                if ( area.blocked( x, z, 14.0f ) || std::hypot( x - area.m_centre.x, z - area.m_centre.z ) > outer * 0.95f ) ok = false;
                for ( const SpotS &s : spots )
                    if ( std::hypot( s.m_x - x, s.m_z - z ) < s.m_r + 6.0f ) ok = false;
                tops.push_back( { x, area.height( x, z ), z } );
            }
            // A lift climbs: at least a few tens of metres up (not along a flat floor).
            if ( !ok || tops.back().y - tops.front().y < 25.0f * r.m_relief ) continue;
            done = true;
            const bool    gondola = line % 2 == 0;
            const Vector3 alongH = Vector3Normalize( Vector3{ tops.back().x - tops.front().x, 0.0f, tops.back().z - tops.front().z } );
            const Vector3 side = Vector3CrossProduct( { 0, 1, 0 }, alongH );
            std::vector<Vector3> arms[2];
            for ( size_t i = 0; i < tops.size(); ++i )
            {
                const bool  end = i == 0 || i + 1 == tops.size();
                const float hm = end ? 6.0f : rng.range( 10.0f, 14.0f );
                if ( !end )
                {
                    const Vector3 base = tops[i] - Vector3{ 0, 0.4f, 0 };
                    props.frustum( base, hm, 0.42f, 0.22f, 6, ColGrey, ColGrey );
                    const Vector3 top = base + Vector3{ 0, hm, 0 };
                    props.tube( top - side * 1.9f, top + side * 1.9f, 0.1f, 4, ColGrey );
                    ++m_stats.m_masts;
                    // Two sheave wheels on the arm.
                    if ( quality >= 2 )
                        for ( float sg : { -1.0f, 1.0f } )
                            props.box( top + side * sg * 1.7f + Vector3{ 0, 0.2f, 0 }, side * 0.1f, { 0, 0.2f, 0 }, alongH * 0.5f, { 40, 40, 44, 255 } );
                }
                for ( int k = 0; k < 2; ++k ) arms[k].push_back( tops[i] + Vector3{ 0, hm + ( end ? 3.0f : 0.2f ), 0 } + side * ( k == 0 ? -1.7f : 1.7f ) );
            }
            // The stations, the cables, the carriers.
            station( c, FrameS( tops.front() - Vector3{ 0, 0.2f, 0 }, std::atan2( alongH.x, alongH.z ) ), { 196, 198, 202, 255 } );
            station( c, FrameS( tops.back() - Vector3{ 0, 0.2f, 0 }, std::atan2( alongH.x, alongH.z ) ), { 196, 198, 202, 255 } );
            for ( int k = 0; k < 2; ++k )
                for ( size_t i = 0; i + 1 < arms[k].size(); ++i ) cable( props, arms[k][i], arms[k][i + 1], quality );
            // The rope: up the one cable, round the top station, down the other. Its carriers evenly along it as many
            // as before (a gondola a span on each cable, two chairs; on medium half of them), riding it (ResortLife.cpp).
            if ( quality >= 1 )
            {
                RopeS rope;
                rope.m_points = arms[0];
                rope.m_points.insert( rope.m_points.end(), arms[1].rbegin(), arms[1].rend() );
                float len = 0.0f;
                for ( size_t i = 0; i < rope.m_points.size(); ++i )
                {
                    rope.m_at.push_back( len );
                    len += Vector3Distance( rope.m_points[i], rope.m_points[( i + 1 ) % rope.m_points.size()] );
                }
                rope.m_at.push_back( len );
                rope.m_speed = gondola ? 5.0f : 2.3f;
                m_ropes.push_back( rope );
                const int count = static_cast<int>( spans ) * ( gondola ? 2 : 4 ) / ( quality >= 2 ? 1 : 2 );
                for ( int q = 0; q < count; ++q )
                {
                    RideS ride;
                    ride.m_rope = static_cast<int>( m_ropes.size() ) - 1;
                    ride.m_s0 = len * ( static_cast<float>( q ) + 0.5f ) / static_cast<float>( count );
                    ride.m_hang0 = ropeAt( m_ropes.back(), ride.m_s0 );
                    ride.m_first = static_cast<int>( rides.size() );
                    carrier( rides, ride.m_hang0, alongH, gondola, paints[( static_cast<size_t>( q ) + static_cast<size_t>( line ) ) % 4] );
                    ride.m_count = static_cast<int>( rides.size() ) - ride.m_first;
                    m_rideList.push_back( ride );
                    ++m_stats.m_cabins;
                }
                groomLines.push_back( { tops.front(), tops.back(), side } );
            }
            // The cleared swath under the line.
            for ( const Vector3 &p : tops ) spots.push_back( { p.x, p.z, 10.0f } );
        }
    }

    // Floodlight masts along the course's keep-out stretches (a night venue's).
    if ( area.m_floodSpacing > 0.0f )
        for ( const KeepOutS &k : area.m_keepOut )
        {
            const float len = std::hypot( k.m_b.x - k.m_a.x, k.m_b.y - k.m_a.y );
            if ( len < 1.0f ) continue;
            const Vector2 dir = { ( k.m_b.x - k.m_a.x ) / len, ( k.m_b.y - k.m_a.y ) / len };
            for ( float s = 0.0f; s <= len; s += area.m_floodSpacing )
                for ( float sd : { -1.0f, 1.0f } )
                {
                    const float x = k.m_a.x + dir.x * s - dir.y * sd * ( k.m_half + 3.0f );
                    const float z = k.m_a.y + dir.y * s + dir.x * sd * ( k.m_half + 3.0f );
                    const float dc = std::hypot( x - area.m_centre.x, z - area.m_centre.z );
                    if ( ( area.m_floodReach > 0.0f && dc > area.m_floodReach ) || dc < area.m_inner * 0.5f ) continue;
                    const Vector3 base = { x, area.height( x, z ), z };
                    props.tube( base, base + Vector3{ 0, 16.0f, 0 }, 0.16f, 6, { 90, 94, 100, 255 } );
                    const Vector3 head = base + Vector3{ 0, 16.4f, 0 };
                    const Color   lampCol = night ? Color{ 255, 244, 224, 255 } : Color{ 150, 154, 160, 255 };
                    for ( float hx : { -0.6f, 0.6f } )
                        for ( float hy : { 0.0f, 0.5f } )
                            lamps.box( head + Vector3{ hx, hy, 0 }, { 0.3f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 0.15f }, lampCol );
                    m_heads.push_back( head );
                    ++m_stats.m_lamps;
                }
        }

    // The forest: a jittered grid, thick where a noise field says it is, thinner and smaller up to the tree line,
    // never on the course, a building or under a lift.
    if ( r.m_treeDensity > 0.01f )
    {
        const float step = quality == 2 ? 14.0f : quality == 1 ? 16.0f : 20.0f;
        const float tall0 = r.m_region == RegionE::LAPLAND         ? 5.0f
                            : r.m_region == RegionE::HIGH_PLATEAU  ? 3.5f
                            : r.m_region == RegionE::CITY          ? 5.0f
                            : r.m_region == RegionE::TATRA         ? 6.0f
                            : r.m_region == RegionE::NORDIC_FOREST ? 10.0f
                                                                   : 9.0f;
        const float tall1 = r.m_region == RegionE::LAPLAND         ? 9.0f
                            : r.m_region == RegionE::HIGH_PLATEAU  ? 7.0f
                            : r.m_region == RegionE::CITY          ? 9.0f
                            : r.m_region == RegionE::TATRA         ? 12.0f
                            : r.m_region == RegionE::NORDIC_FOREST ? 18.0f
                                                                   : 19.0f;
        const float seedShift = static_cast<float>( r.m_seed % 977u ) * 0.7f;
        for ( float x = -outer; x < outer; x += step )
            for ( float z = -outer; z < outer; z += step )
            {
                const float px = area.m_centre.x + x + rng.range( -0.4f, 0.4f ) * step, pz = area.m_centre.z + z + rng.range( -0.4f, 0.4f ) * step;
                const float dist = std::hypot( px - area.m_centre.x, pz - area.m_centre.z );
                if ( dist > outer || dist < inner * 0.9f ) continue;
                const float field = fbm( px * 0.011f + seedShift, pz * 0.011f );
                const float want = smooth01( ( field - 0.40f ) * 4.5f ) * r.m_treeDensity;
                if ( rng.uniform() > want * ( quality == 0 ? 0.75f : 1.0f ) * 1.15f ) continue;
                const float y = area.height( px, pz );
                const float above = ( y - area.m_centre.y ) / std::max( r.m_treeLine, 1.0f );
                if ( above > 1.0f ) continue;
                if ( above > 0.7f && rng.uniform() < smooth01( ( above - 0.7f ) / 0.3f ) ) continue;
                if ( area.blocked( px, pz, 4.0f ) ) continue;
                bool taken = false;
                for ( const SpotS &s : spots )
                    if ( std::hypot( s.m_x - px, s.m_z - pz ) < s.m_r + 3.0f )
                    {
                        taken = true;
                        break;
                    }
                if ( taken ) continue;
                const float shrink = 1.0f - 0.45f * smooth01( ( above - 0.4f ) / 0.6f );
                addTree( trees, { px, y - 0.3f, pz }, rng.range( tall0, tall1 ) * shrink, rng, r.m_mix );
                treeSpots.push_back( { px, pz } );
                ++m_stats.m_trees;
            }
    }
    (void)treeTop;

    // The groomer works a piste beside a lift: the first stretch up the slope, 15 to 40 m to one side of the line, that
    // keeps clear of the course, the buildings, the lift's masts and the trees (medium and high; the forest stays as
    // it was, the groomer finds its way through it).
    for ( const GroomLineS &g : groomLines )
    {
        if ( !m_groomPath.empty() ) break;
        for ( float sideOff : { 22.0f, -22.0f, 32.0f, -32.0f, 15.0f, -15.0f, 40.0f, -40.0f } )
        {
            std::vector<Vector3> path;
            bool                 free = true;
            const int            steps = std::max( 4, static_cast<int>( Vector3Distance( g.m_a, g.m_b ) / 6.0f ) );
            for ( int i = 2; i <= steps - 2 && free; ++i )
            {
                const Vector3 m = Vector3Lerp( g.m_a, g.m_b, static_cast<float>( i ) / static_cast<float>( steps ) );
                const float   x = m.x + g.m_side.x * sideOff, z = m.z + g.m_side.z * sideOff;
                if ( area.blocked( x, z, 12.0f ) || std::hypot( x - area.m_centre.x, z - area.m_centre.z ) > outer * 0.95f ) free = false;
                for ( const SpotS &sp : spots )
                    if ( std::hypot( sp.m_x - x, sp.m_z - z ) < sp.m_r + 3.0f ) free = false;
                for ( const Vector2 &t : treeSpots )
                    if ( std::fabs( t.x - x ) < 5.5f && std::fabs( t.y - z ) < 5.5f ) free = false;
                path.push_back( { x, area.height( x, z ), z } );
            }
            if ( free && path.size() >= 4 )
            {
                m_groomPath = path;
                break;
            }
        }
    }

    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_rides = rides.build();
    m_rideBase = rides.positions();
    m_rideTime = -1.0f;
    m_lifeNight = night;
    m_lifeQuality = quality;
    m_lifeSeed = r.m_seed ^ ( seed * 2654435761u );
    buildLife( area.m_centre );
    m_stats.m_vertices = m_props.vertexCount + m_signs.vertexCount + m_lamps.vertexCount + m_trees.vertexCount + m_rides.vertexCount;
}

void ResortDressing::draw( Renderer &r ) const
{
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    r.draw( m_trees, SurfaceE::TREE );
    drawLife( r );
}

void ResortDressing::unload()
{
    for ( Mesh *m : { &m_props, &m_signs, &m_lamps, &m_trees, &m_rides, &m_groomer, &m_groomerLit, &m_heli, &m_heliLit, &m_rotor } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_props = m_signs = m_lamps = m_trees = m_rides = m_groomer = m_groomerLit = m_heli = m_heliLit = m_rotor = Mesh{};
    m_rideBase.clear();
    m_ropes.clear();
    m_rideList.clear();
    m_chimneys.clear();
    m_groomPath.clear();
    m_groomAt.clear();
    m_heliReach = 0.0f;
    m_heads.clear();
    m_hamlets.clear();
}

}   // namespace coldgold
