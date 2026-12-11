/**
 * @file Broadcast.cpp
 * @brief The video wall, the camera cranes, the cameramen and the photographers of a venue, and the TV director.
 * @author Rene Weller
 */
#include "Broadcast.h"

#include "Assets.h"

#include <rlgl.h>

#include <cmath>

namespace coldgold
{

namespace
{

const Color Steel = { 150, 152, 158, 255 };   ///< trusses, the crane's boom
const Color Black = { 26, 26, 30, 255 };      ///< the cameras, the wall's frame
const Color Graphite = { 52, 54, 60, 255 };   ///< the camera bodies, the tripods
const Color Lens = { 232, 232, 226, 255 };    ///< a photographer's long white lens

/** @brief A local frame on the ground: x ahead, y up, z to the side. */
struct FrameS
{
    Vector3 m_origin;   ///< its origin
    Vector3 m_ahead;    ///< x
    Vector3 m_side;     ///< z

    /**
     * @param[in] x  ahead
     * @param[in] y  up
     * @param[in] z  to the side
     * @return the point in the world
     */
    Vector3 at( float x, float y, float z ) const
    {
        return m_origin + m_ahead * x + Vector3{ 0.0f, y, 0.0f } + m_side * z;
    }
};

/**
 * @param[in] origin  its origin
 * @param[in] ahead   x (only its horizontal part counts)
 * @return the frame
 */
FrameS frameOf( Vector3 origin, Vector3 ahead )
{
    Vector3 a = { ahead.x, 0.0f, ahead.z };
    a = Vector3Length( a ) > 1e-4f ? Vector3Normalize( a ) : Vector3{ 1.0f, 0.0f, 0.0f };
    return { origin, a, Vector3CrossProduct( a, { 0.0f, 1.0f, 0.0f } ) };
}

/**
 * @brief A box in a frame.
 * @param[in,out] mb     the mesh
 * @param[in]     f      the frame
 * @param[in]     c      its middle (x, y, z in the frame)
 * @param[in]     half   its half extents along the frame's axes
 * @param[in]     color  colour
 */
void box( MeshBuilder &mb, const FrameS &f, Vector3 c, Vector3 half, Color color )
{
    mb.box( f.at( c.x, c.y, c.z ), f.m_ahead * half.x, { 0.0f, half.y, 0.0f }, f.m_side * half.z, color );
}

/**
 * @brief A person of boxes standing in a frame (facing +x): legs, jacket, head with a cap or a headset.
 * @param[in,out] mb      the mesh
 * @param[in]     f       the frame (the feet at x, z)
 * @param[in]     x       where along x
 * @param[in]     z       where along z
 * @param[in]     jacket  the jacket's colour
 * @param[in]     kneel   kneeling on one knee (a photographer)
 * @param[in]     headset a headset over the cap (a cameraman)
 */
void person( MeshBuilder &mb, const FrameS &f, float x, float z, Color jacket, bool kneel, bool headset )
{
    const Color legs = { 34, 36, 44, 255 }, skin = { 214, 170, 140, 255 };
    const float base = kneel ? -0.45f : 0.0f;
    if ( kneel )
    {
        // One knee down, the other leg ahead, the shin upright.
        box( mb, f, { x - 0.18f, 0.10f, z - 0.08f }, { 0.22f, 0.08f, 0.07f }, legs );
        box( mb, f, { x + 0.12f, 0.25f, z + 0.10f }, { 0.07f, 0.25f, 0.07f }, legs );
        box( mb, f, { x, 0.50f, z + 0.10f }, { 0.16f, 0.07f, 0.08f }, legs );
    }
    else
        box( mb, f, { x, 0.42f, z }, { 0.10f, 0.42f, 0.18f }, legs );
    box( mb, f, { x, base + 1.12f, z }, { 0.13f, 0.30f, 0.22f }, jacket );
    box( mb, f, { x + 0.01f, base + 1.58f, z }, { 0.10f, 0.12f, 0.09f }, skin );
    box( mb, f, { x - 0.01f, base + 1.70f, z }, { 0.11f, 0.05f, 0.10f }, Black );
    if ( headset )
        for ( float s : { -1.0f, 1.0f } )
            box( mb, f, { x, base + 1.58f, z + s * 0.10f }, { 0.04f, 0.05f, 0.02f }, Black );
    // The arms forward to the camera.
    for ( float s : { -1.0f, 1.0f } )
        box( mb, f, { x + 0.22f, base + 1.24f, z + s * 0.20f }, { 0.22f, 0.05f, 0.05f }, jacket );
}

/**
 * @brief The font for the walls' lettering, with the letters the names need.
 * @param[in] texts  the names
 * @param[in] size   its size in pixels
 * @return the font (the default one if the embedded font is missing)
 */
Font letteringFont( const std::vector<std::string> &texts, int size )
{
    std::vector<int> cps;
    for ( int c = 32; c < 127; ++c ) cps.push_back( c );
    for ( const std::string &t : texts )
    {
        int  n = 0;
        int *more = LoadCodepoints( t.c_str(), &n );
        for ( int i = 0; i < n; ++i )
            if ( more[i] >= 127 ) cps.push_back( more[i] );
        UnloadCodepoints( more );
    }
    int                  bytes = 0;
    const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &bytes );
    if ( !data || bytes <= 0 ) return GetFontDefault();
    Font f = LoadFontFromMemory( ".ttf", data, bytes, size, cps.data(), static_cast<int>( cps.size() ) );
    SetTextureFilter( f.texture, TEXTURE_FILTER_BILINEAR );
    return f;
}

/**
 * @brief A text centred in a render texture, shrunk to fit its width.
 * @param[in] font   the font
 * @param[in] text   UTF-8
 * @param[in] y      its middle's height (pixels from the top)
 * @param[in] size   its size (pixels)
 * @param[in] width  the room it has
 * @param[in] color  colour
 */
void centred( const Font &font, const std::string &text, float y, float size, float width, Color color )
{
    Vector2 m = MeasureTextEx( font, text.c_str(), size, size * 0.04f );
    if ( m.x > width * 0.9f )
    {
        size *= width * 0.9f / m.x;
        m = MeasureTextEx( font, text.c_str(), size, size * 0.04f );
    }
    DrawTextEx( font, text.c_str(), { ( width - m.x ) * 0.5f, y - m.y * 0.5f }, size, size * 0.04f, color );
}

/**
 * @param[in] a  an angle (rad)
 * @return the same angle within -pi .. pi
 */
float wrapAngle( float a )
{
    while ( a > Pi ) a -= 2.0f * Pi;
    while ( a < -Pi ) a += 2.0f * Pi;
    return a;
}

/**
 * @param[in] vp      a view and projection (raylib's order: the view first)
 * @param[in] centre  a sphere's middle
 * @param[in] radius  its radius
 * @return some of the sphere is in the view (inside all six planes of its frustum, widened by the radius)
 */
bool inView( const Matrix &vp, Vector3 centre, float radius )
{
    const Vector4 rows[4] = { { vp.m0, vp.m4, vp.m8, vp.m12 },
                              { vp.m1, vp.m5, vp.m9, vp.m13 },
                              { vp.m2, vp.m6, vp.m10, vp.m14 },
                              { vp.m3, vp.m7, vp.m11, vp.m15 } };
    for ( int k = 0; k < 6; ++k )
    {
        const Vector4 &a = rows[k / 2];
        const float    sgn = k % 2 ? -1.0f : 1.0f;
        const Vector4  p = { rows[3].x + sgn * a.x, rows[3].y + sgn * a.y, rows[3].z + sgn * a.z,
                             rows[3].w + sgn * a.w };
        const float    len = std::sqrt( p.x * p.x + p.y * p.y + p.z * p.z );
        if ( len > 1e-9f && ( p.x * centre.x + p.y * centre.y + p.z * centre.z + p.w ) / len < -radius ) return false;
    }
    return true;
}

/**
 * @param[in] d  a direction
 * @return raylib's turn about y that brings +x there
 */
float yawOf( Vector3 d )
{
    return std::atan2( -d.z, d.x );
}

}   // namespace

void Broadcast::wall( Vector3 foot, Vector3 facing, float width, float high, const std::string &name )
{
    // The wall's frame: x is where the screen looks, z to the viewer's left (seen from the front).
    const FrameS f = frameOf( foot, facing );
    const float  h = width * 9.0f / 16.0f, top = high + h;
    WallS        w;
    w.m_centre = f.at( 0.0f, high + h * 0.5f, 0.0f );
    w.m_facing = f.m_ahead;
    w.m_width = width;
    w.m_name = name;
    // Two steel legs of truss (posts and a few braces), a black frame round the screen, a box behind it.
    for ( float s : { -1.0f, 1.0f } )
    {
        const float z = s * ( width * 0.5f - 0.6f );
        for ( float dx : { -0.55f, -0.15f } )
            for ( float dz : { -0.2f, 0.2f } )
                box( m_build, f, { dx, top * 0.5f, z + dz }, { 0.04f, top * 0.5f, 0.04f }, Steel );
        for ( float y = 0.6f; y < top; y += 1.2f )
        {
            box( m_build, f, { -0.35f, y, z }, { 0.2f, 0.03f, 0.03f }, Steel );
            box( m_build, f, { -0.35f, y + 0.6f, z }, { 0.03f, 0.03f, 0.2f }, Steel );
        }
        box( m_build, f, { -0.35f, 0.05f, z }, { 0.45f, 0.05f, 0.45f }, Graphite );   // the foot plate
    }
    // The frame: four black bars round the screen (standing a little proud of it) and a box behind it, so that no
    // face lies close behind the screen's (seen from far, the two would flicker through each other).
    const float bar = 0.22f;
    box( m_build, f, { -0.02f, top + bar * 0.5f, 0.0f }, { 0.16f, bar * 0.5f, width * 0.5f + bar }, Black );
    box( m_build, f, { -0.02f, high - bar * 0.5f, 0.0f }, { 0.16f, bar * 0.5f, width * 0.5f + bar }, Black );
    for ( float s : { -1.0f, 1.0f } )
        box( m_build, f, { -0.02f, high + h * 0.5f, s * ( width * 0.5f + bar * 0.5f ) },
             { 0.16f, h * 0.5f, bar * 0.5f }, Black );
    box( m_build, f, { -0.36f, high + h * 0.5f, 0.0f }, { 0.16f, h * 0.5f, width * 0.5f }, Graphite );
    // The banner above it, on two short posts.
    const float bw = std::min( width * 0.7f, 7.0f ), bh = bw / 5.333f, by = top + bar + 0.45f + bh * 0.5f;
    for ( float s : { -1.0f, 1.0f } )
        box( m_build, f, { -0.1f, top + bar + 0.22f, s * bw * 0.35f }, { 0.05f, 0.22f, 0.05f }, Steel );
    box( m_build, f, { -0.16f, by, 0.0f }, { 0.12f, bh * 0.5f + 0.08f, bw * 0.5f + 0.08f }, Black );
    // The screen and the banner's face: quads just in front, the pictures' top at v = 1 (render textures).
    auto face = [&]( float y0, float y1, float halfW, float x )
    {
        MeshBuilder   mb;
        const Vector3 lb = f.at( x, y0, halfW ), rb = f.at( x, y0, -halfW );
        const Vector3 rt = f.at( x, y1, -halfW ), lt = f.at( x, y1, halfW );
        const Color   c = WHITE;
        mb.vertex( lb, f.m_ahead, c, { 0.0f, 0.0f } );
        mb.vertex( rb, f.m_ahead, c, { 1.0f, 0.0f } );
        mb.vertex( rt, f.m_ahead, c, { 1.0f, 1.0f } );
        mb.vertex( lb, f.m_ahead, c, { 0.0f, 0.0f } );
        mb.vertex( rt, f.m_ahead, c, { 1.0f, 1.0f } );
        mb.vertex( lt, f.m_ahead, c, { 0.0f, 1.0f } );
        return mb.build();
    };
    w.m_screen = face( high, top, width * 0.5f, 0.0f );
    w.m_banner = face( by - bh * 0.5f, by + bh * 0.5f, bw * 0.5f, 0.06f );
    m_walls.push_back( w );
}

void Broadcast::crane( Vector3 foot, float reach, Vector3 aim )
{
    // The dolly on four wheels, the column, a turret; the operator at the back.
    const FrameS f = frameOf( foot, aim - foot );
    box( m_build, f, { 0.0f, 0.22f, 0.0f }, { 0.9f, 0.1f, 0.6f }, Graphite );
    for ( float sx : { -0.75f, 0.75f } )
        for ( float sz : { -0.5f, 0.5f } ) box( m_build, f, { sx, 0.1f, sz }, { 0.1f, 0.1f, 0.05f }, Black );
    const float pivot = 3.4f;
    m_build.tube( f.at( 0.0f, 0.3f, 0.0f ), f.at( 0.0f, pivot - 0.2f, 0.0f ), 0.14f, 8, Graphite );
    box( m_build, f, { 0.0f, pivot - 0.1f, 0.0f }, { 0.22f, 0.12f, 0.22f }, Black );
    person( m_build, frameOf( foot, aim - foot ), -1.4f, 0.0f, { 40, 46, 60, 255 }, false, true );
    // The boom (about its pivot, along +x): a truss, the counterweights behind, the camera hanging at the front.
    MeshBuilder  mb;
    const FrameS b = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
    const float  back = std::max( reach * 0.3f, 1.8f );
    // (Dark, as such cranes are: a pale one vanishes against the snow.)
    box( mb, b, { ( reach - back ) * 0.5f, 0.0f, 0.0f }, { ( reach + back ) * 0.5f, 0.14f, 0.14f }, Graphite );
    for ( float x = -back + 0.5f; x < reach - 0.3f; x += 0.7f )
        box( mb, b, { x, 0.22f, 0.0f }, { 0.03f, 0.09f, 0.12f }, Graphite );
    box( mb, b, { ( reach - back ) * 0.5f, 0.31f, 0.0f }, { ( reach + back ) * 0.48f, 0.025f, 0.12f }, Graphite );
    box( mb, b, { -back + 0.3f, -0.1f, 0.0f }, { 0.3f, 0.32f, 0.3f }, Black );
    box( mb, b, { reach, -0.32f, 0.0f }, { 0.12f, 0.22f, 0.12f }, Graphite );
    box( mb, b, { reach + 0.12f, -0.55f, 0.0f }, { 0.24f, 0.14f, 0.11f }, Graphite );
    mb.tube( b.at( reach + 0.36f, -0.55f, 0.0f ), b.at( reach + 0.62f, -0.55f, 0.0f ), 0.075f, 8, Black );
    CamS c;
    c.m_pivot = f.at( 0.0f, pivot + 0.1f, 0.0f );
    c.m_reach = reach;
    c.m_rest = yawOf( aim - foot );
    c.m_yaw = c.m_rest;
    c.m_boom = mb.build();
    m_cams.push_back( c );
}

void Broadcast::cameraman( Vector3 feet, Vector3 aim, float platform )
{
    // On a platform of scaffolding (posts, a deck, a railing at the back and the sides) where nets or boards would
    // stand in the picture's way; the tripod's three legs stay, the camera and its man turn about the head.
    const FrameS f = frameOf( feet, aim - feet );
    const float  deck = platform, head = deck + 1.42f;
    if ( platform > 0.0f )
    {
        for ( float sx : { -0.85f, 0.85f } )
            for ( float sz : { -0.85f, 0.85f } )
                m_build.tube( f.at( sx, -0.3f, sz ), f.at( sx, deck + 1.05f, sz ), 0.035f, 5, Steel );
        const float rail = deck + 1.0f;
        m_build.tube( f.at( -0.85f, rail, -0.85f ), f.at( -0.85f, rail, 0.85f ), 0.025f, 5, Steel );
        for ( float sz : { -0.85f, 0.85f } )
            m_build.tube( f.at( -0.85f, rail, sz ), f.at( 0.85f, rail, sz ), 0.025f, 5, Steel );
        for ( float y = 0.6f; y < deck - 0.2f; y += 0.9f )
            for ( float sz : { -0.85f, 0.85f } )
                m_build.tube( f.at( -0.85f, y, sz ), f.at( 0.85f, y + 0.6f, sz ), 0.02f, 4, Steel );
        box( m_build, f, { 0.0f, deck - 0.05f, 0.0f }, { 0.95f, 0.05f, 0.95f }, { 120, 96, 70, 255 } );
    }
    for ( int k = 0; k < 3; ++k )
    {
        const float a = k * 2.0944f + 0.5f;
        m_build.tube( f.at( std::cos( a ) * 0.42f, deck, std::sin( a ) * 0.42f ), f.at( 0.0f, head - 0.08f, 0.0f ),
                      0.022f, 5, Graphite );
    }
    CamS c;
    c.m_pivot = f.at( 0.0f, head, 0.0f );
    c.m_rest = yawOf( aim - feet );
    c.m_yaw = c.m_rest;
    m_cams.push_back( c );
}

void Broadcast::photographer( Vector3 feet, Vector3 aim )
{
    // Kneeling in an orange bib, the camera at the eye, the long white lens towards the action.
    const FrameS f = frameOf( feet, aim - feet );
    person( m_build, f, 0.0f, 0.0f, { 236, 120, 30, 255 }, true, false );
    box( m_build, f, { 0.22f, 1.14f, 0.0f }, { 0.08f, 0.07f, 0.08f }, Black );
    m_build.tube( f.at( 0.3f, 1.13f, 0.0f ), f.at( 0.78f, 1.13f, 0.0f ), 0.065f, 8, Lens );
    m_build.tube( f.at( 0.78f, 1.13f, 0.0f ), f.at( 0.86f, 1.13f, 0.0f ), 0.075f, 8, Black );
    ShooterS s;
    s.m_lens = f.at( 0.3f, 1.36f, 0.0f );
    s.m_phase = std::fmod( feet.x * 0.37f + feet.z * 0.71f, 1.0f );
    m_shooters.push_back( s );
}

void Broadcast::build()
{
    for ( const CamS &c : m_cams )
        TraceLog( LOG_INFO, "DEBUGTV cam %.1f %.1f %.1f reach %.1f", c.m_pivot.x, c.m_pivot.y, c.m_pivot.z,
                  c.m_reach );   // DEBUGLOOK
    for ( const WallS &w : m_walls )
        TraceLog( LOG_INFO, "DEBUGTV wall %.1f %.1f %.1f", w.m_centre.x, w.m_centre.y, w.m_centre.z );   // DEBUGLOOK
    for ( const ShooterS &w : m_shooters )
        TraceLog( LOG_INFO, "DEBUGTV shooter %.1f %.1f %.1f", w.m_lens.x, w.m_lens.y, w.m_lens.z );   // DEBUGLOOK
    m_static = m_build.build();
    m_build = MeshBuilder();
    // A tripod's camera and its cameraman (about the head, along +x): the body, the lens, the viewfinder, the pan
    // bar, the man behind it with his headset.
    {
        MeshBuilder  mb;
        const FrameS h = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
        box( mb, h, { 0.0f, 0.03f, 0.0f }, { 0.12f, 0.04f, 0.12f }, Black );
        box( mb, h, { 0.05f, 0.2f, 0.0f }, { 0.24f, 0.13f, 0.1f }, Graphite );
        mb.tube( h.at( 0.29f, 0.2f, 0.0f ), h.at( 0.62f, 0.2f, 0.0f ), 0.07f, 8, Black );
        box( mb, h, { 0.66f, 0.2f, 0.0f }, { 0.04f, 0.1f, 0.11f }, Black );
        box( mb, h, { -0.08f, 0.38f, 0.12f }, { 0.1f, 0.05f, 0.04f }, Black );
        mb.tube( h.at( -0.18f, 0.08f, 0.06f ), h.at( -0.55f, -0.05f, 0.14f ), 0.018f, 5, Black );
        const FrameS man = { { 0.0f, -1.42f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
        person( mb, man, -0.78f, 0.12f, { 40, 46, 60, 255 }, false, true );
        m_head = mb.build();
    }
    {
        MeshBuilder mb;
        mb.cube( { 0.0f, 0.0f, 0.0f }, { 0.12f, 0.09f, 0.12f }, WHITE );
        m_flash = mb.build();
    }
    // The walls' pictures: the venue's name on the banner, and on the screen when there is no TV picture.
    std::vector<std::string> names;
    for ( const WallS &w : m_walls ) names.push_back( w.m_name );
    if ( m_walls.empty() ) return;
    rlDrawRenderBatchActive();
    Font font = letteringFont( names, 64 );
    for ( WallS &w : m_walls )
    {
        w.m_sign = LoadRenderTexture( 512, 96 );
        BeginTextureMode( w.m_sign );
        ClearBackground( { 16, 30, 70, 255 } );
        DrawRectangle( 0, 86, 512, 10, { 214, 170, 60, 255 } );
        centred( font, w.m_name, 44.0f, 58.0f, 512.0f, { 246, 248, 252, 255 } );
        EndTextureMode();
        w.m_still = LoadRenderTexture( 320, 180 );
        BeginTextureMode( w.m_still );
        DrawRectangleGradientV( 0, 0, 320, 180, { 22, 44, 96, 255 }, { 8, 16, 40, 255 } );
        DrawRectangle( 60, 104, 200, 3, { 214, 170, 60, 255 } );
        centred( font, w.m_name, 78.0f, 40.0f, 320.0f, { 246, 248, 252, 255 } );
        EndTextureMode();
        for ( RenderTexture2D *t : { &w.m_sign, &w.m_still } ) SetTextureFilter( t->texture, TEXTURE_FILTER_BILINEAR );
    }
    if ( font.texture.id != GetFontDefault().texture.id ) UnloadFont( font );
}

void Broadcast::unload()
{
    for ( CamS &c : m_cams )
        if ( c.m_boom.vertexCount ) UnloadMesh( c.m_boom );
    for ( WallS &w : m_walls )
    {
        for ( Mesh *m : { &w.m_screen, &w.m_banner } )
            if ( m->vertexCount ) UnloadMesh( *m );
        for ( RenderTexture2D *t : { &w.m_still, &w.m_sign } )
            if ( t->id ) UnloadRenderTexture( *t );
    }
    for ( Mesh *m : { &m_static, &m_head, &m_flash } )
        if ( m->vertexCount ) UnloadMesh( *m );
    *this = Broadcast();
}

bool Broadcast::clearView( Vector3 from, Vector3 to ) const
{
    // Each tree of the forest is a cone round its trunk (its branches reach about a quarter of its height at the
    // foot): the view is blocked where the line passes inside one, below its top.
    const MeshCellsS *cells = m_forest ? meshCells( m_forest ) : nullptr;
    if ( !cells ) return true;
    const Vector3 mid = ( from + to ) * 0.5f;
    const float   half = Vector3Distance( from, to ) * 0.5f;
    const Vector2 a = { from.x, from.z }, ab = { to.x - from.x, to.z - from.z };
    const float   len2 = std::max( ab.x * ab.x + ab.y * ab.y, 1e-6f );
    for ( const MeshCellS &c : cells->m_cells )
    {
        if ( Vector3Distance( c.m_centre, mid ) > c.m_radius + half ) continue;
        for ( const PlacedS &p : c.m_placed )
        {
            const float t = clampf( ( ( p.m_at.x - a.x ) * ab.x + ( p.m_at.z - a.y ) * ab.y ) / len2, 0.0f, 1.0f );
            const float dx = a.x + ab.x * t - p.m_at.x, dz = a.y + ab.y * t - p.m_at.z;
            const float up = lerpf( from.y, to.y, t ) - p.m_at.y;
            if ( up < 0.0f || up > p.m_reach * 0.92f ) continue;
            const float r = p.m_reach * 0.28f * ( 1.0f - up / p.m_reach ) + 0.3f;
            if ( dx * dx + dz * dz < r * r ) return false;
        }
    }
    return true;
}

Vector3 Broadcast::eyeOf( const CamS &c )
{
    // A crane's camera hangs under the boom's end, a tripod's sits on its head; the picture is seen from just ahead
    // of the lens (the camera itself is behind the near clip plane).
    const Vector3 ahead = { std::cos( c.m_yaw ), 0.0f, -std::sin( c.m_yaw ) };
    if ( c.m_reach > 0.0f )
    {
        const Vector3 boom = ahead * std::cos( c.m_pitch ) + Vector3{ 0.0f, std::sin( c.m_pitch ), 0.0f };
        return c.m_pivot + boom * c.m_reach + Vector3{ 0.0f, -0.55f, 0.0f } + ahead * 0.75f;
    }
    return c.m_pivot + ahead * 0.8f + Vector3{ 0.0f, 0.2f, 0.0f };
}

void Broadcast::capture( Renderer &r, const Camera3D &view, Vector3 subject, const LightS &light, float time,
                         const std::function<void()> &scene )
{
    const float dt = m_last < 0.0f ? 0.0f : clampf( time - m_last, 0.0f, 0.1f );
    m_last = time;
    m_subject = subject;
    m_night = light.m_night;
    // Every camera turns after the action as its operator would (a crane slowly), the far ones rest.
    for ( CamS &c : m_cams )
    {
        const Vector3 to = subject - c.m_pivot;
        const float   flat = std::hypot( to.x, to.z );
        const float   want = flat < 320.0f ? yawOf( to ) : c.m_rest;
        const float   speed = c.m_reach > 0.0f ? 0.7f : 1.6f;
        c.m_yaw = wrapAngle( c.m_yaw + clampf( wrapAngle( want - c.m_yaw ), -speed * dt, speed * dt ) );
        if ( c.m_reach > 0.0f )
        {
            const float tip = std::atan2( to.y + 1.0f, std::max( flat, 1.0f ) );
            c.m_pitch = approach( c.m_pitch, clampf( tip, -0.45f, 0.3f ), 1.5f, dt );
        }
    }
    if ( m_cams.empty() || m_walls.empty() ) return;
    // The picture is only drawn while a wall is in sight, near enough for its picture to show (it keeps the last one
    // meanwhile, and draws a new one at once when a wall comes into sight): most of a run no wall is, and the TV
    // costs nothing then.
    const float aspect =
        static_cast<float>( std::max( GetScreenWidth(), 1 ) ) / static_cast<float>( std::max( GetScreenHeight(), 1 ) );
    const Matrix vp = MatrixMultiply( MatrixLookAt( view.position, view.target, view.up ),
                                      MatrixPerspective( view.fovy * DegToRad, aspect, 0.25, 9000.0 ) );
    bool         seen = false;
    for ( const WallS &w : m_walls )
        seen = seen || ( Vector3Distance( view.position, w.m_centre ) < w.m_width * 30.0f &&
                         inView( vp, w.m_centre, w.m_width * 0.6f ) );
    const bool first = seen && !m_seen;
    m_seen = seen;
    if ( !seen )
    {
        r.tvKeep();
        return;
    }
    // The director: the camera nearest the action (not one it is passing right by, nor one with trees in the way),
    // kept for three seconds at least unless another is much nearer or it lost the action.
    const Vector3 aim = subject + Vector3{ 0.0f, 1.0f, 0.0f };
    int           best = -1;
    float         bestD = 1e9f;
    for ( int pass = 0; pass < 2 && best < 0; ++pass )
        for ( size_t i = 0; i < m_cams.size(); ++i )
        {
            const float d = Vector3Distance( eyeOf( m_cams[i] ), subject );
            if ( d > 6.0f && d < bestD && ( pass == 1 || clearView( eyeOf( m_cams[i] ), aim ) ) )
            {
                bestD = d;
                best = static_cast<int>( i );
            }
        }
    if ( best < 0 ) best = 0;
    const float liveD = m_live >= 0 ? Vector3Distance( eyeOf( m_cams[m_live] ), subject ) : 1e9f;
    const bool  liveBlocked = m_live >= 0 && !clearView( eyeOf( m_cams[m_live] ), aim );
    bool        cut = false;
    if ( m_live < 0 || liveD < 6.0f || liveD > 320.0f || ( best != m_live && liveBlocked ) ||
         ( best != m_live && time - m_onAir > 3.0f && bestD < liveD * 0.7f ) )
    {
        cut = m_live != best;
        m_live = best;
        m_onAir = time;
        TraceLog( LOG_INFO, "DEBUGTV live %d at %.1f %.1f %.1f subject %.1f %.1f %.1f clear %d", m_live, eyeOf( m_cams[m_live] ).x, eyeOf( m_cams[m_live] ).y, eyeOf( m_cams[m_live] ).z, subject.x, subject.y, subject.z, clearView( eyeOf( m_cams[m_live] ), aim ) ? 1 : 0 );   // DEBUGLOOK
    }
    const Vector3 eye = eyeOf( m_cams[m_live] ), target = subject + Vector3{ 0.0f, 1.0f, 0.0f };
    m_look = cut || dt <= 0.0f ? target : approach3( m_look, target, 30.0f, dt );   // tight: the action is fast
    // The zoom: the athlete about a third of the picture's height.
    const float dist = std::max( Vector3Distance( eye, m_look ), 1.0f );
    const float want = clampf( 2.0f * std::atan( 2.2f / dist ) * RadToDeg, 2.0f, 50.0f );
    m_fov = cut || dt <= 0.0f ? want : approach( m_fov, want, 3.0f, dt );
    Camera3D cam = {};
    cam.position = eye;
    cam.target = m_look;
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = m_fov;
    cam.projection = CAMERA_PERSPECTIVE;
    r.tvPass( cam, light, time, scene, first );
}

void Broadcast::draw( Renderer &r ) const
{
    // What the pass's view (the camera's, the sun's, the TV's) cannot see is left out, a camera at a time.
    const float  time = m_last;
    const Matrix vp = MatrixMultiply( rlGetMatrixModelview(), rlGetMatrixProjection() );
    r.draw( m_static, SurfaceE::PLAIN );
    for ( const CamS &c : m_cams )
    {
        if ( !inView( vp, c.m_pivot, c.m_reach + 2.5f ) ) continue;
        if ( c.m_reach > 0.0f )
            r.draw( c.m_boom, SurfaceE::PLAIN,
                    MatrixMultiply( MatrixMultiply( MatrixRotateZ( c.m_pitch ), MatrixRotateY( c.m_yaw ) ),
                                    MatrixTranslate( c.m_pivot.x, c.m_pivot.y, c.m_pivot.z ) ) );
        else
            r.draw(
                m_head, SurfaceE::PLAIN,
                MatrixMultiply( MatrixRotateY( c.m_yaw ), MatrixTranslate( c.m_pivot.x, c.m_pivot.y, c.m_pivot.z ) ) );
    }
    if ( r.inShadowPass() ) return;
    // The screens show the TV picture (in the TV picture itself, and without one, the venue's name).
    const Texture2D tv = r.inTvPass() ? Texture2D{} : r.tvPicture();
    for ( const WallS &w : m_walls )
    {
        if ( !inView( vp, w.m_centre, w.m_width ) ) continue;
        r.drawScreen( w.m_screen, tv.id ? tv : w.m_still.texture );
        r.drawScreen( w.m_banner, w.m_sign.texture );
    }
    // At night the photographers' flashes: short bursts while the athlete is near.
    if ( m_night < 0.5f ) return;
    for ( const ShooterS &s : m_shooters )
    {
        if ( Vector3Distance( s.m_lens, m_subject ) > 45.0f ) continue;
        const float t = std::fmod( time * 1.3f + s.m_phase * 7.0f, 1.0f );
        if ( t < 0.035f )
            r.draw( m_flash, SurfaceE::GLOW, MatrixTranslate( s.m_lens.x, s.m_lens.y, s.m_lens.z ),
                    { 255, 255, 250, 255 } );
    }
}

}   // namespace coldgold
