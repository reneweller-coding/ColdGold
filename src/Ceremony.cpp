/**
 * @file Ceremony.cpp
 * @brief The victory ceremony.
 * @author Rene Weller
 */
#include "Ceremony.h"

#include "Assets.h"
#include "Athletes.h"
#include "Lang.h"
#include "Opening.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "Props.h"
#include "Rng.h"
#include "SuitDecal.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

// The podium: the winner's step in the middle, the second's to the left of it as the crowd sees it, the third's to
// the right; the crowd and the camera are on its front (+z).
constexpr float StepX[3] = { 0.0f, -1.6f, 1.6f };    ///< the steps' middles
constexpr float StepY[3] = { 1.0f, 0.72f, 0.5f };    ///< their heights
constexpr float StepHalf = 0.75f;                    ///< half their width
constexpr float StepDepth = 0.65f;                   ///< half their depth
constexpr float PoleX[3] = { 0.0f, -2.4f, 2.4f };    ///< the flag poles behind
constexpr float PoleTop[3] = { 8.7f, 7.9f, 7.5f };   ///< their tops
constexpr float PoleZ = -2.4f;                       ///< how far behind
constexpr float FlagLow = 4.75f;                     ///< where the flags start rising (their top edge)
constexpr float BackZ = -1.66f;                      ///< the backdrop's screen

const Color Medal[3] = { { 236, 186, 46, 255 }, { 206, 210, 220, 255 }, { 196, 124, 64, 255 } };

/** @return a font with the umlauts and the field's names for the signs (Barlow, made on first use) */
const Font &signFont()
{
    static Font font = {};
    static bool tried = false;
    if ( !tried )
    {
        tried = true;
        int                  size = 0;
        const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &size );
        std::vector<int>     cps;
        for ( int c = 32; c < 127; ++c ) cps.push_back( c );
        for ( int c = 0xA0; c <= 0x17F; ++c ) cps.push_back( c );
        cps.push_back( 0x2013 );
        if ( data && size > 0 )
            font = LoadFontFromMemory( ".ttf", data, size, 96, cps.data(), static_cast<int>( cps.size() ) );
        if ( font.glyphCount == 0 ) font = GetFontDefault();
    }
    return font;
}

/**
 * @brief Text into a picture, heavier than the font (drawn a few times, a little apart).
 * @param[in,out] image   the picture
 * @param[in]     text    UTF-8
 * @param[in]     x       its middle
 * @param[in]     y       its top
 * @param[in]     size    its height (pixels)
 * @param[in]     color   its colour
 * @param[in]     weight  how far the copies lie apart (pixels)
 */
void paintText( Image &image, const std::string &text, float x, float y, float size, Color color, float weight )
{
    const Font   &font = signFont();
    const Vector2 m = MeasureTextEx( font, text.c_str(), size, 1.0f );
    for ( int k = 0; k < 5; ++k )
    {
        const float ox = k == 1 ? weight : k == 2 ? -weight : 0.0f, oy = k == 3 ? weight : k == 4 ? -weight : 0.0f;
        ImageDrawTextEx( &image, font, text.c_str(), { x - m.x * 0.5f + ox, y + oy }, size, 1.0f, color );
    }
}

/**
 * @brief The plaza's ground: flat round the podium, rising into hills and far mountains.
 * @param[in] x  across
 * @param[in] z  along
 * @return its height
 */
float groundAt( float x, float z )
{
    const float d = std::max( 0.0f, std::hypot( x, z ) - 34.0f );
    const float rise = 0.06f * d + 0.00009f * d * d;
    const float big = ( fbm( x * 0.0035f + 3.1f, z * 0.0035f - 1.7f ) - 0.5f ) * 260.0f * smooth01( d / 260.0f );
    const float mid = ( fbm( x * 0.011f - 7.3f, z * 0.011f + 2.9f ) - 0.5f ) * 40.0f * smooth01( d / 70.0f );
    const float small = ( fbm( x * 0.05f, z * 0.05f ) - 0.5f ) * 3.0f * smooth01( d / 20.0f );
    return rise + big + mid + small;
}

}   // namespace

/// The ground on rings round the podium: close together on the plaza, far apart out in the mountains.
Mesh ceremonyGround()
{
    const float   radii[] = { 0.0f,   6.0f,    12.0f,   20.0f,   28.0f,   36.0f,  46.0f,  60.0f,
                              80.0f,  105.0f,  140.0f,  185.0f,  245.0f,  320.0f, 420.0f, 560.0f,
                              750.0f, 1000.0f, 1350.0f, 1850.0f, 2500.0f, 3400.0f };
    constexpr int rings = static_cast<int>( sizeof( radii ) / sizeof( radii[0] ) );
    constexpr int segs = 72;
    const Color   snow = { 242, 246, 252, 255 };
    auto          point = [&]( int i, int j )
    {
        const float a = 2.0f * Pi * static_cast<float>( j ) / segs;
        const float x = std::sin( a ) * radii[i], z = std::cos( a ) * radii[i];
        return Vector3{ x, groundAt( x, z ), z };
    };
    auto colour = [&]( Vector3 p, Vector3 n )
    {
        const float rock = smooth01( ( 0.80f - n.y ) / 0.2f );
        const float woods = smooth01( ( fbm( p.x * 0.002f, p.z * 0.002f ) - 0.45f ) * 6.0f ) *
                            smooth01( ( 320.0f - p.y ) / 120.0f ) *
                            smooth01( ( std::hypot( p.x, p.z ) - 150.0f ) / 100.0f );
        return mixColor( mixColor( snow, { 58, 72, 66, 255 }, woods * 0.85f ), { 104, 102, 108, 255 },
                         rock * 0.8f );
    };
    auto normal = [&]( Vector3 p )
    {
        const float e = std::max( 0.5f, std::hypot( p.x, p.z ) * 0.02f );
        const float dx = ( groundAt( p.x + e, p.z ) - groundAt( p.x - e, p.z ) ) / ( 2.0f * e );
        const float dz = ( groundAt( p.x, p.z + e ) - groundAt( p.x, p.z - e ) ) / ( 2.0f * e );
        return Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
    };
    MeshBuilder mb;
    for ( int i = 0; i + 1 < rings; ++i )
        for ( int j = 0; j < segs; ++j )
        {
            const Vector3 p[4] = { point( i, j ), point( i + 1, j ), point( i + 1, j + 1 ), point( i, j + 1 ) };
            const int     order[6] = { 0, 1, 2, 0, 2, 3 };
            for ( int o : order )
            {
                const Vector3 n = normal( p[o] );
                mb.vertex( p[o], n, colour( p[o], n ) );
            }
        }
    return mb.build();
}

float ceremonyGroundAt( float x, float z )
{
    return groundAt( x, z );
}

const Font &ceremonySignFont()
{
    return signFont();
}

void ceremonyPaintText( Image &image, const std::string &text, float x, float y, float size, Color color, float weight )
{
    paintText( image, text, x, y, size, color, weight );
}

Ceremony::Ceremony( const CeremonyS &c, const Figure &figure ) : m_c( c )
{
    if ( c.m_opening )
    {
        // The games' opening is staged by its own class; this one only hands over.
        m_opening = std::make_unique<Opening>( c, figure );
        return;
    }
    m_light = lightPreset( c.m_weather );
    const float sky = ( m_light.m_skyAmbient.x + m_light.m_skyAmbient.y + m_light.m_skyAmbient.z ) / 3.0f;
    const float sun = ( m_light.m_sunColor.x + m_light.m_sunColor.y + m_light.m_sunColor.z ) / 3.0f;
    m_bright = clampf( 0.5f * sky + 0.6f * sun, 0.45f, 1.0f );
    Rng rng( 9137u );
    // A team format: two or three of the nation's athletes stand together on each step (the player's own look first).
    m_per = std::clamp( c.m_team, 1, 3 );
    m_n = std::min( c.m_podium.m_count, 3 ) * m_per;
    // Where each stands on its step (x across; the middle one of three a little forward, the outer ones a little back).
    static const float across[4][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -0.38f, 0.38f, 0.0f }, { -0.5f, 0.5f, 0.0f } };
    for ( int i = 0; i < m_n; ++i )
    {
        const int      k = i / m_per, j = i % m_per;
        AthleteS      &a = m_athletes[i];
        const int      human = j == 0 ? c.m_podium.m_human[k] : -1;
        const NationS &n = nation( c.m_podium.m_nation[k] );
        // The players in their own looks, the others in their nation's suits; the first of a step with the start number.
        if ( human >= 0 && human < 2 )
            a.m_outfit = c.m_players[human];
        else
        {
            nationOutfit( a.m_outfit, n.m_code );
            a.m_outfit.m_female = c.m_mixed ? ( j % 2 == 1 ) != c.m_female : c.m_female;
        }
        a.m_outfit.m_bib = j == 0 ? c.m_bibs[k] : 0;
        a.m_outfit.m_nation = human >= 0 ? "" : n.m_code;
        a.m_body = a.m_outfit.m_female ? 1 : 0;
        a.m_rank = k;
        const float z = m_per == 3 ? ( j == 2 ? 0.1f : -0.12f ) : -0.05f;
        a.m_at = { StepX[k] + across[m_per][j], StepY[k], z };
        a.m_clip = rng.range( 0.0f, 8.0f );
    }
    m_length = Length;
    buildPlaza();
    buildTextures();
    // The fans: two groups beside the podium, turned to it.
    std::vector<Vector3> spots, look;
    for ( int k = 0; k < 18; ++k )
    {
        const float side = k % 2 == 0 ? -1.0f : 1.0f;
        const float a = side * ( 1.0f + 0.62f * static_cast<float>( k / 2 ) / 8.0f ) + rng.range( -0.05f, 0.05f );
        const float r = 5.8f + static_cast<float>( ( k / 2 ) % 3 ) * 1.15f + rng.range( -0.2f, 0.2f );
        spots.push_back( { std::sin( a ) * r, 0.0f, std::cos( a ) * r } );
        look.push_back( { 0.0f, 1.2f, -0.4f } );
    }
    m_fans.build( spots, 4242u, look, m_spectators );
    for ( int k = 0; k < m_n; ++k ) pose( figure, k, 0.0f );
    updateCamera();
}

Ceremony::~Ceremony()
{
    for ( Mesh *m : { &m_ground, &m_props, &m_trees, &m_lamps, &m_cap, &m_disc } )
        if ( m->vertexCount ) UnloadMesh( *m );
    for ( Texture2D *t : { &m_backdrop, &m_numbers, &m_glint } )
        if ( t->id > 0 ) UnloadTexture( *t );
    m_fans.unload();
}

void Ceremony::buildPlaza()
{
    m_ground = ceremonyGround();
    // The mountains painted beyond: their foot at the rim of the hills round the plaza.
    m_panoramaY = panoramaGround( { 0.0f, 3.0f, 0.0f }, 3300.0f, []( float x, float z ) { return groundAt( x, z ); } );
    Rng         rng( 5501u );
    MeshBuilder props, lamps, trees;
    m_spectators.clear();
    // The podium: white steps with a gold, silver and bronze edge on top.
    for ( int k = 0; k < 3; ++k )
    {
        props.box( { StepX[k], StepY[k] * 0.5f, 0.0f }, { StepHalf, 0, 0 }, { 0, StepY[k] * 0.5f, 0 },
                   { 0, 0, StepDepth }, { 236, 238, 244, 255 } );
        props.box( { StepX[k], StepY[k] + 0.012f, 0.0f }, { StepHalf + 0.01f, 0, 0 }, { 0, 0.012f, 0 },
                   { 0, 0, StepDepth + 0.01f }, Medal[k] );
    }
    // The backdrop's frame and its feet, the three flag poles behind it.
    props.box( { 0.0f, 2.35f, BackZ - 0.12f }, { 4.35f, 0, 0 }, { 0, 2.35f, 0 }, { 0, 0, 0.1f }, { 24, 30, 44, 255 } );
    for ( float x : { -4.0f, 4.0f } )
        props.box( { x, 0.5f, BackZ - 0.5f }, { 0.08f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.45f }, { 60, 64, 72, 255 } );
    for ( int k = 0; k < 3; ++k )
    {
        props.tube( { PoleX[k], -0.2f, PoleZ }, { PoleX[k], PoleTop[k], PoleZ }, 0.045f, 8, { 214, 216, 222, 255 } );
        props.cube( { PoleX[k], PoleTop[k] + 0.05f, PoleZ }, { 0.12f, 0.1f, 0.12f }, { 230, 190, 60, 255 } );
    }
    // Stands on both sides, the crowd on them.
    for ( float side : { -1.0f, 1.0f } )
        for ( int r = 0; r < 7; ++r )
        {
            const float x = side * ( 12.5f + r * 0.95f ), top = 0.45f * ( r + 1 );
            props.box( { x, top * 0.5f - 0.3f, 1.5f }, { 0.475f, 0, 0 }, { 0, top * 0.5f + 0.3f, 0 }, { 0, 0, 6.5f },
                       { 168, 168, 172, 255 } );
            for ( float z = -4.6f; z < 7.6f; z += 0.72f )
                if ( rng.uniform() < 0.85f )
                    addSpectator( m_spectators, { x + rng.range( -0.1f, 0.1f ), top, z + rng.range( -0.15f, 0.15f ) },
                                  { 0.0f, top, z * 0.5f }, rng );
        }
    // Four floodlight masts round the plaza; their beams on the podium.
    m_beams.clear();
    for ( const Vector2 m :
          { Vector2{ -10.0f, 9.0f }, Vector2{ 10.0f, 9.0f }, Vector2{ -9.0f, -6.0f }, Vector2{ 9.0f, -6.0f } } )
    {
        const float   h = 13.0f;
        const Vector3 head = { m.x, h, m.y };
        props.tube( { m.x, -0.3f, m.y }, head, 0.16f, 6, { 120, 126, 136, 255 } );
        const Vector3 in = Vector3Normalize( Vector3{ -m.x, 0.0f, -m.y } );
        lamps.box( head + in * 0.2f, { in.z * 0.7f, 0, -in.x * 0.7f }, { 0, 0.45f, 0 },
                   { in.x * 0.03f, 0, in.z * 0.03f }, { 255, 246, 220, 255 } );
        m_beams.push_back( { head + in * 0.3f, { m.x * 0.12f, 0.6f, m.y * 0.12f }, 4.2f } );
    }
    // The forest round the plaza.
    for ( int i = 0; i < 900; ++i )
    {
        const float a = rng.range( 0.0f, 2.0f * Pi ), r = rng.range( 27.0f, 170.0f );
        const float x = std::sin( a ) * r, z = std::cos( a ) * r;
        if ( fbm( x * 0.02f + 4.0f, z * 0.02f ) < 0.40f ) continue;
        addTree( trees, { x, groundAt( x, z ) - 0.3f, z }, rng.range( 8.0f, 19.0f ), rng );
    }
    m_props = props.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_cap = GenMeshSphere( 1.0f, 10, 14 );
    m_disc = GenMeshCylinder( 0.05f, 0.01f, 20 );
}

void Ceremony::buildTextures()
{
    // The backdrop: a dark blue screen, the game's name, the event, a gold line.
    {
        // The game's name and the event at its top, above the athletes' heads (it is 4 m high), then a pattern.
        Image image = GenImageGradientLinear( 1024, 480, 0, { 18, 36, 78, 255 }, { 8, 16, 40, 255 } );
        for ( int y = 0; y < 480; ++y )
            for ( int x = 0; x < 1024; ++x )
                if ( ( x + y / 2 ) % 64 < 2 ) ImageDrawPixel( &image, x, y, { 26, 48, 96, 255 } );
        ImageDrawRectangle( &image, 0, 0, 1024, 9, { 230, 186, 60, 255 } );
        ImageDrawRectangle( &image, 0, 471, 1024, 9, { 230, 186, 60, 255 } );
        const Font &font = signFont();
        const float big = 92.0f;
        const float w1 = MeasureTextEx( font, "COLD ", big, 1.0f ).x, w2 = MeasureTextEx( font, "GOLD", big, 1.0f ).x;
        paintText( image, "COLD ", 512.0f - ( w1 + w2 ) * 0.5f + w1 * 0.5f, 14.0f, big, { 236, 240, 250, 255 }, 1.4f );
        paintText( image, "GOLD", 512.0f + ( w1 + w2 ) * 0.5f - w2 * 0.5f, 14.0f, big, { 240, 194, 56, 255 }, 1.4f );
        paintText( image, m_c.m_title, 512.0f, 108.0f, 46.0f, { 240, 242, 248, 255 }, 0.9f );
        ImageDrawRectangle( &image, 312, 166, 400, 3, { 230, 186, 60, 255 } );
        m_backdrop = LoadTextureFromImage( image );
        UnloadImage( image );
        GenTextureMipmaps( &m_backdrop );
        SetTextureFilter( m_backdrop, TEXTURE_FILTER_TRILINEAR );
    }
    // The steps' fronts: 1, 2, 3 in gold, silver and bronze on white.
    {
        Image image = GenImageColor( 384, 128, { 236, 238, 244, 255 } );
        for ( int k = 0; k < 3; ++k )
            paintText( image, std::to_string( k + 1 ), 64.0f + 128.0f * k, 4.0f, 118.0f, scaleColor( Medal[k], 0.85f ),
                       2.5f );
        m_numbers = LoadTextureFromImage( image );
        UnloadImage( image );
        GenTextureMipmaps( &m_numbers );
        SetTextureFilter( m_numbers, TEXTURE_FILTER_TRILINEAR );
    }
    // A glint: a bright point with four soft rays.
    {
        Image image = GenImageColor( 64, 64, BLANK );
        for ( int y = 0; y < 64; ++y )
            for ( int x = 0; x < 64; ++x )
            {
                const float dx = ( x + 0.5f ) / 32.0f - 1.0f, dy = ( y + 0.5f ) / 32.0f - 1.0f;
                const float core = std::exp( -( dx * dx + dy * dy ) * 30.0f );
                const float rays = std::exp( -std::fabs( dy ) * 40.0f ) * ( 1.0f - std::fabs( dx ) ) +
                                   std::exp( -std::fabs( dx ) * 40.0f ) * ( 1.0f - std::fabs( dy ) );
                const float a = clampf( core + 0.7f * rays, 0.0f, 1.0f );
                ImageDrawPixel( &image, x, y, { 255, 255, 255, static_cast<unsigned char>( a * 255.0f ) } );
            }
        m_glint = LoadTextureFromImage( image );
        UnloadImage( image );
        SetTextureFilter( m_glint, TEXTURE_FILTER_BILINEAR );
    }
}

void Ceremony::pose( const Figure &figure, int k, float dt )
{
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> p;
    AthleteS                                  &a = m_athletes[k];
    const int                                  rank = a.m_rank;   // the step decides how it cheers
    const SkinModel                           &m = figure.body( a.m_body );
    a.m_clip += dt;
    SkinState s;
    s.m_clip = figure.idleClip( a.m_body );
    s.m_prev = -1;
    s.m_time = a.m_clip;
    m.posed( s, p );
    // The winner throws both arms up and waves them; the second and the third wave to the crowd with the outer arm.
    const char *sides[2] = { "_l", "_r" };
    for ( int j = 0; j < 2; ++j )
    {
        const float side = j == 0 ? 1.0f : -1.0f;
        float       up = 0.0f;
        if ( rank == 0 )
            up = smooth01( ( m_time - 1.4f ) / 0.5f );
        else if ( ( rank == 1 && j == 1 ) || ( rank == 2 && j == 0 ) )
            up = 0.85f * smooth01( ( m_time - 0.5f - 0.5f * static_cast<float>( rank ) ) / 0.5f );
        if ( up < 0.01f ) continue;
        const std::string sfx = sides[j];
        const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
        const int clavicle = m.bone( "clavicle" + sfx );
        if ( upper < 0 || lower < 0 || hand < 0 || clavicle < 0 ) continue;
        m.turn( p, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, side * 22.0f * DegToRad * up ),
                p[clavicle].translation );
        const float   w = m_time * ( rank == 0 ? 3.0f : 4.4f ) + static_cast<float>( j ) * 1.7f + static_cast<float>( k );
        const Vector3 to = p[upper].translation +
                           Vector3{ side * ( 0.16f + 0.10f * std::sin( w ) ), 0.55f, 0.08f + 0.05f * std::cos( w ) };
        m.reach( p, upper, lower, hand, Vector3Lerp( p[hand].translation, to, up ), { side, 0.0f, -0.5f } );
    }
    m.skin( p, a.m_bones );
    // The flowers are held in the hand that is not waving (the winner's right one).
    {
        const int hand = m.bone( rank == 1 ? "hand_l" : "hand_r" );
        if ( hand >= 0 ) a.m_hand = p[hand].translation;
    }
    // A cap on the head; the medal on the chest, its ribbon round the neck.
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( p[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    // A cap over the crown, its rim above the brows and the ears.
    const Vector3 c = p[head].translation + Vector3RotateByQuaternion( { 0.0f, 0.175f, -0.015f }, turn );
    a.m_hatAt = MatrixMultiply( MatrixScale( 0.098f, 0.075f, 0.112f ), MatrixTranslate( c.x, c.y, c.z ) );
    const int chest = m.bone( "spine_03" );
    if ( chest < 0 ) return;
    const Quaternion q = QuaternionMultiply( p[chest].rotation, QuaternionInvert( m.bindPose( chest ).rotation ) );
    auto             attach = [&]( Vector3 rest )
    { return p[chest].translation + Vector3RotateByQuaternion( rest - m.bindPose( chest ).translation, q ); };
    const bool female = a.m_body == 1;
    a.m_medal = attach( female ? Vector3{ 0.0f, 1.17f, 0.185f } : Vector3{ 0.0f, 1.21f, 0.17f } );
    a.m_neck[0] = attach( { 0.062f, 1.43f, 0.06f } );
    a.m_neck[1] = attach( { -0.062f, 1.43f, 0.06f } );
}

void Ceremony::updateCamera()
{
    // Shots like a broadcast's: a crane down from above the plaza, a low look up at the rising flags, then cuts to the
    // bronze, the silver and the gold on their steps (the order the announcer names them in); the last one rests on
    // the player on the podium (else on the winner). The renderer wipes over each cut by itself.
    const float t = m_time, end = m_length;
    const int   count = std::min( m_c.m_podium.m_count, 3 );
    int         focus = 0;
    for ( int k = count - 1; k >= 0; --k )
        if ( m_c.m_podium.m_human[k] >= 0 ) focus = k;
    // The middle of a step's athletes, at the chest.
    auto step = [&]( int k )
    {
        Vector3 sum = { 0.0f, 0.0f, 0.0f };
        for ( int i = 0; i < m_n; ++i )
            if ( m_athletes[i].m_rank == k ) sum = sum + m_athletes[i].m_at;
        return sum * ( 1.0f / static_cast<float>( m_per ) ) + Vector3{ 0.0f, 1.15f, 0.0f };
    };
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.projection = CAMERA_PERSPECTIVE;
    const float cutA = 4.8f, cutB = 9.0f, cutC = cutB + 1.7f, cutD = cutC + 1.7f;
    if ( t < cutA )
    {
        // The crane: from high and far, down and in, the podium in the middle.
        const float u = smooth01( t / cutA );
        const float yaw = lerpf( -0.62f, -0.18f, u ), radius = lerpf( 17.0f, 11.0f, u );
        m_cam.position = { std::sin( yaw ) * radius, lerpf( 11.0f, 3.0f, u ), std::cos( yaw ) * radius };
        m_cam.target = { 0.0f, lerpf( 2.2f, 3.2f, u ), -0.8f };
        m_cam.fovy = lerpf( 46.0f, 40.0f, u );
    }
    else if ( t < cutB )
    {
        // Low and to the side, looking up the poles as the flags climb them.
        const float u = ( t - cutA ) / ( cutB - cutA );
        const float rise = smooth01( ( t - 1.6f ) / 6.8f );
        const float yaw = lerpf( 0.55f, 0.30f, u );
        m_cam.position = { std::sin( yaw ) * 9.5f, lerpf( 1.1f, 1.7f, u ), std::cos( yaw ) * 9.5f };
        m_cam.target = { 0.0f, lerpf( 6.0f, 7.4f, rise ), -1.5f };
        m_cam.fovy = 52.0f;
    }
    else
    {
        // The close shots: each steps in on its athletes while the medal glints.
        const int   k = t < cutC ? std::min( 2, count - 1 ) : t < cutD ? std::min( 1, count - 1 ) : focus;
        const float from = t < cutC ? cutB : t < cutD ? cutC : cutD, to = t < cutC ? cutC : t < cutD ? cutD : end;
        const float u = smooth01( ( t - from ) / std::max( 0.1f, to - from ) );
        const Vector3 target = step( k );
        const float   dist = ( m_per > 1 ? 5.4f : 3.6f ) - ( m_per > 1 ? 1.0f : 0.8f ) * u;
        const float   yaw = ( k == 1 ? 0.5f : k == 2 ? -0.5f : 0.0f ) + lerpf( -0.18f, 0.12f, u );
        m_cam.position = target + Vector3{ std::sin( yaw ) * dist, 0.25f, std::cos( yaw ) * dist };
        m_cam.target = target + Vector3{ 0.0f, 0.05f, 0.0f };
        m_cam.fovy = m_per > 1 ? 36.0f : 32.0f;
    }
}

void Ceremony::updateEffects( float dt )
{
    static unsigned seed = 77u;
    Rng             rng( seed++ );
    const bool      night = m_light.m_night > 0.35f;
    const int       count = std::min( m_c.m_podium.m_count, 3 );
    // Confetti falls over the plaza in the winner's colours (more when a player has won); the nation's, else.
    if ( count > 0 && m_time > 1.6f && m_time < 9.0f && m_bits.size() < 420 )
    {
        const bool     mine = m_c.m_podium.m_human[0] >= 0;
        const OutfitS &o = m_athletes[0].m_outfit;
        const Color    colors[4] = { o.m_suitA, o.m_suitB, { 240, 194, 56, 255 }, { 246, 246, 248, 255 } };
        for ( int i = 0; i < ( mine ? 6 : 2 ); ++i )
            m_bits.push_back( { { rng.range( -3.5f, 3.5f ), rng.range( 6.5f, 8.0f ), rng.range( -1.5f, 2.5f ) },
                                { rng.range( -0.3f, 0.3f ), rng.range( -1.4f, -0.8f ), rng.range( -0.3f, 0.3f ) },
                                rng.range( 0.0f, 6.0f ),
                                colors[rng.below( 4 )] } );
    }
    for ( BitS &b : m_bits )
    {
        b.m_pos = b.m_pos + ( b.m_vel + Vector3{ 0.35f * std::sin( m_time * 2.0f + b.m_spin ), 0.0f,
                                                 0.25f * std::cos( m_time * 1.7f + b.m_spin ) } ) *
                                dt;
        b.m_spin += dt * 5.0f;
    }
    std::erase_if( m_bits, []( const BitS &b ) { return b.m_pos.y < 0.0f; } );
    // Fireworks at night: a rocket every second or so, behind the backdrop; it bursts into a ball of sparks in the
    // winner's nation's colours, the sparks falling as they fade.
    if ( night && count > 0 && m_time > m_nextRocket && m_time < m_length - 1.5f )
    {
        m_nextRocket = m_time + rng.range( 0.45f, 0.9f );
        const Vector3 from = { rng.range( -8.0f, 8.0f ), 5.0f, rng.range( -13.0f, -9.0f ) };
        m_sparks.push_back( { from, { rng.range( -1.2f, 1.2f ), rng.range( 9.0f, 12.0f ), 0.0f }, 0.9f, 0.9f,
                              { 255, 226, 160, 255 }, true } );
    }
    const NationS &win = nation( count > 0 ? m_c.m_podium.m_nation[0] : "" );
    std::vector<SparkS> born;
    for ( SparkS &p : m_sparks )
    {
        p.m_life -= dt;
        if ( p.m_rocket )
        {
            p.m_pos = p.m_pos + p.m_vel * dt;
            p.m_vel.y -= 4.0f * dt;
            if ( p.m_life <= 0.0f )
            {
                const Color pal[4] = { win.m_colors[0], win.m_colors[1], { 255, 206, 70, 255 }, { 250, 250, 255, 255 } };
                const Color tint = pal[rng.below( 4 )];
                for ( int i = 0; i < 46; ++i )
                {
                    // Even over a ball (a golden-angle spiral).
                    const float y = 1.0f - 2.0f * ( static_cast<float>( i ) + 0.5f ) / 46.0f, r = std::sqrt( 1.0f - y * y );
                    const float a = 2.4f * static_cast<float>( i );
                    const float life = rng.range( 1.4f, 2.0f );
                    born.push_back( { p.m_pos, Vector3{ std::cos( a ) * r, y, std::sin( a ) * r } * rng.range( 4.5f, 6.5f ), life,
                                      life, i % 5 == 0 ? Color{ 255, 250, 235, 255 } : tint, false } );
                }
            }
        }
        else
        {
            p.m_pos = p.m_pos + p.m_vel * dt;
            p.m_vel = p.m_vel * std::max( 0.0f, 1.0f - 1.6f * dt );
            p.m_vel.y -= 4.5f * dt;
        }
    }
    std::erase_if( m_sparks, []( const SparkS &p ) { return p.m_life <= 0.0f; } );
    for ( const SparkS &p : born ) m_sparks.push_back( p );
}

bool Ceremony::update( const InputS &in, const Figure &figure, Audio &audio, float dt )
{
    if ( m_opening ) return m_opening->update( in, figure, audio, dt );
    if ( !m_started )
    {
        m_started = true;
        audio.fanfare( true );
    }
    m_time += dt;
    for ( int k = 0; k < m_n; ++k ) pose( figure, k, dt );
    updateCamera();
    m_fans.update( figure, m_time < 0.6f ? 0.6f : 1.0f, m_cam.position, dt );
    m_snow.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    m_snow.stream( { 0.0f, 0.0f, 0.0f }, 0.0f );
    audio.setWind( 0.04f, 0.2f );
    audio.setSkis( 0.0f, 0.0f );
    audio.setCrowd( 0.3f, m_time < 0.6f ? 0.6f : 1.0f );
    updateEffects( dt );
    const bool skip = m_time > 0.8f && ( in.m_accept || in.m_back || in.m_pause || in.m_jump.m_action || in.m_camera );
    return !skip && m_time < m_length;
}

void Ceremony::drawScene( Renderer &r, const Figure &figure, bool shadow )
{
    const bool night = m_light.m_night > 0.5f;
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_props, SurfaceE::BUILT );
    if ( night )
        r.draw( m_lamps, SurfaceE::GLOW );
    else
        r.draw( m_lamps, SurfaceE::PLAIN, MatrixIdentity(), { 90, 92, 100, 255 } );
    m_fans.draw( r, figure );
    if ( figure.ready() )
        for ( int k = 0; k < m_n; ++k )
        {
            const AthleteS &a = m_athletes[k];
            if ( a.m_bones.empty() ) continue;
            const SkinModel &m = figure.body( a.m_body );
            const Matrix     world = MatrixTranslate( a.m_at.x, a.m_at.y, a.m_at.z );
            r.setSuit( a.m_outfit.m_suitA, a.m_outfit.m_suitB, a.m_outfit.m_suitC, a.m_outfit.m_layout,
                       a.m_outfit.m_accent );
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                // The body with its eyes and brows (no goggles now).
                if ( i < static_cast<int>( m.m_skinned.size() ) && !m.m_skinned[i] ) continue;
                const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
                if ( shadow || m.m_body.meshes[i].vertexCount < 3000 )
                    r.drawSkinned( m.m_body.meshes[i], material, a.m_bones.data(), static_cast<int>( a.m_bones.size() ),
                                   world );
                else
                    r.drawSkinned( m.m_body.meshes[i],
                                   SuitMaterial( material, a.m_outfit.m_bib, a.m_outfit.m_nation, a.m_body == 1 ),
                                   a.m_bones.data(), static_cast<int>( a.m_bones.size() ), world );
            }
            r.draw( m_cap, SurfaceE::PLAIN, MatrixMultiply( a.m_hatAt, world ), a.m_outfit.m_suitA );
            const Matrix medal =
                MatrixMultiply( MatrixRotateX( Pi * 0.5f ), MatrixTranslate( a.m_medal.x, a.m_medal.y, a.m_medal.z ) );
            r.draw( m_disc, SurfaceE::PLAIN, MatrixMultiply( medal, world ), Medal[a.m_rank] );
            // The flowers handed over: a small bouquet of blossoms round a green heart, in the hand (it pops up in turn).
            const float pop = smooth01( ( m_time - 2.4f - 0.35f * static_cast<float>( k ) ) / 0.5f );
            if ( pop > 0.01f && !shadow )
            {
                static const Color petals[5] = { { 226, 52, 70, 255 }, { 250, 214, 70, 255 }, { 248, 248, 250, 255 },
                                                 { 240, 120, 170, 255 }, { 250, 140, 50, 255 } };
                const Vector3      h = a.m_hand + Vector3{ 0.0f, 0.07f, 0.03f };
                r.draw( m_cap, SurfaceE::PLAIN, MatrixMultiply( MatrixScale( 0.055f * pop, 0.065f * pop, 0.055f * pop ),
                                                                MatrixMultiply( MatrixTranslate( h.x, h.y - 0.02f, h.z ), world ) ),
                        { 52, 130, 70, 255 } );
                for ( int f = 0; f < 6; ++f )
                {
                    const float ang = 1.05f * static_cast<float>( f ) + static_cast<float>( k );
                    const Vector3 o = { std::cos( ang ) * 0.045f, 0.07f + 0.014f * static_cast<float>( f % 2 ), std::sin( ang ) * 0.04f };
                    r.draw( m_cap, SurfaceE::PLAIN,
                            MatrixMultiply( MatrixScale( 0.04f * pop, 0.04f * pop, 0.04f * pop ),
                                            MatrixMultiply( MatrixTranslate( h.x + o.x, h.y + o.y, h.z + o.z ), world ) ),
                            petals[( f + k ) % 5] );
                }
            }
        }
    if ( shadow ) return;
    drawSigns();
    m_snow.draw( m_cam );
}

void Ceremony::drawSigns()
{
    rlDrawRenderBatchActive();
    const unsigned char b = static_cast<unsigned char>( 255.0f * m_bright );
    // The backdrop's screen, its own light.
    rlSetTexture( m_backdrop.id );
    rlBegin( RL_QUADS );
    rlColor4ub( 255, 255, 255, 255 );
    rlTexCoord2f( 0.0f, 0.0f );
    rlVertex3f( -4.25f, 4.58f, BackZ );
    rlTexCoord2f( 0.0f, 1.0f );
    rlVertex3f( -4.25f, 0.55f, BackZ );
    rlTexCoord2f( 1.0f, 1.0f );
    rlVertex3f( 4.25f, 0.55f, BackZ );
    rlTexCoord2f( 1.0f, 0.0f );
    rlVertex3f( 4.25f, 4.58f, BackZ );
    rlEnd();
    // The steps' numbers on their fronts.
    rlSetTexture( m_numbers.id );
    rlBegin( RL_QUADS );
    rlColor4ub( b, b, b, 255 );
    for ( int k = 0; k < 3; ++k )
    {
        const float x = StepX[k], y = StepY[k] - 0.42f, z = StepDepth + 0.004f, hs = 0.28f;
        rlTexCoord2f( k / 3.0f, 0.0f );
        rlVertex3f( x - hs, y + hs, z );
        rlTexCoord2f( k / 3.0f, 1.0f );
        rlVertex3f( x - hs, y - hs, z );
        rlTexCoord2f( ( k + 1 ) / 3.0f, 1.0f );
        rlVertex3f( x + hs, y - hs, z );
        rlTexCoord2f( ( k + 1 ) / 3.0f, 0.0f );
        rlVertex3f( x + hs, y + hs, z );
    }
    rlEnd();
    // The flags rise together while the fanfare plays, the winner's highest; they wave in the breeze.
    const float rise = smooth01( ( m_time - 1.6f ) / 6.8f );
    for ( int k = 0; k < std::min( m_c.m_podium.m_count, 3 ); ++k )
    {
        const std::string code = m_c.m_podium.m_human[k] >= 0 ? std::string() : m_c.m_podium.m_nation[k];
        const float       top = lerpf( FlagLow, PoleTop[k] - 0.12f, rise );
        constexpr int     Cols = 10, Rows = 3;
        constexpr float   W = 1.5f, H = 1.0f;
        auto              at = [&]( int i, int j )
        {
            const float u = static_cast<float>( i ) / Cols, v = static_cast<float>( j ) / Rows;
            const float wave = std::sin( m_time * 4.2f - u * 5.5f + static_cast<float>( k ) ) * 0.13f * u;
            return Vector3{ PoleX[k] + 0.05f + u * W, top - v * H - 0.05f * u * u, PoleZ + wave };
        };
        rlSetTexture( flagTexture( code ).id );
        rlBegin( RL_QUADS );
        for ( int j = 0; j < Rows; ++j )
            for ( int i = 0; i < Cols; ++i )
            {
                // A little darker where the cloth turns away.
                const float         shade = 0.82f + 0.18f * std::cos( m_time * 4.2f - ( i + 0.5f ) / Cols * 5.5f + k );
                const unsigned char c = static_cast<unsigned char>( b * shade );
                rlColor4ub( c, c, c, 255 );
                const int idx[4][2] = { { i, j }, { i, j + 1 }, { i + 1, j + 1 }, { i + 1, j } };
                for ( const auto &q : idx )
                {
                    const Vector3 p = at( q[0], q[1] );
                    rlTexCoord2f( static_cast<float>( q[0] ) / Cols, static_cast<float>( q[1] ) / Rows );
                    rlVertex3f( p.x, p.y, p.z );
                }
            }
        rlEnd();
    }
    rlSetTexture( 0 );
    // The medals' ribbons round the necks, in the event's blue.
    rlBegin( RL_QUADS );
    for ( int k = 0; k < m_n; ++k )
    {
        const AthleteS &a = m_athletes[k];
        const Vector3   top = a.m_at + a.m_medal + Vector3{ 0.0f, 0.045f, 0.0f };
        for ( int s = 0; s < 2; ++s )
        {
            const Vector3 n = a.m_at + a.m_neck[s];
            const Vector3 side = Vector3Normalize( Vector3CrossProduct( top - n, { 0.0f, 0.0f, 1.0f } ) ) * 0.014f;
            rlColor4ub( static_cast<unsigned char>( 30 * m_bright ), static_cast<unsigned char>( 70 * m_bright ),
                        static_cast<unsigned char>( 170 * m_bright ), 255 );
            rlVertex3f( n.x - side.x, n.y - side.y, n.z + 0.004f );
            rlVertex3f( top.x - side.x, top.y - side.y, top.z + 0.004f );
            rlVertex3f( top.x + side.x, top.y + side.y, top.z + 0.004f );
            rlVertex3f( n.x + side.x, n.y + side.y, n.z + 0.004f );
        }
    }
    rlEnd();
    // Confetti: small turning squares.
    rlBegin( RL_QUADS );
    for ( const BitS &bit : m_bits )
    {
        const float   c = std::cos( bit.m_spin ), s = std::sin( bit.m_spin );
        const Vector3 u = { c * 0.035f, s * 0.035f, 0.0f }, v = { 0.0f, c * 0.025f, s * 0.035f };
        rlColor4ub( static_cast<unsigned char>( bit.m_color.r * m_bright ),
                    static_cast<unsigned char>( bit.m_color.g * m_bright ),
                    static_cast<unsigned char>( bit.m_color.b * m_bright ), 255 );
        const Vector3 p0 = bit.m_pos - u - v, p1 = bit.m_pos + u - v, p2 = bit.m_pos + u + v, p3 = bit.m_pos - u + v;
        rlVertex3f( p0.x, p0.y, p0.z );
        rlVertex3f( p1.x, p1.y, p1.z );
        rlVertex3f( p2.x, p2.y, p2.z );
        rlVertex3f( p3.x, p3.y, p3.z );
    }
    rlEnd();
    rlDrawRenderBatchActive();
    // The medals glint now and then as they turn in the light.
    BeginBlendMode( BLEND_ADDITIVE );
    rlDisableDepthMask();
    for ( int k = 0; k < m_n; ++k )
    {
        const float flash =
            std::pow( std::max( 0.0f, std::sin( m_time * 1.9f + static_cast<float>( k ) * 2.2f ) ), 14.0f );
        if ( flash < 0.02f ) continue;
        const Vector3 p = m_athletes[k].m_at + m_athletes[k].m_medal + Vector3{ 0.012f, 0.015f, 0.012f };
        const Color   c = { 255, 250, 230, static_cast<unsigned char>( 255.0f * flash ) };
        DrawBillboard( m_cam, m_glint, p, 0.12f + 0.16f * flash, c );
    }
    // The fireworks: rockets with a short tail, sparks fading as they fall (additive glints).
    for ( const SparkS &p : m_sparks )
    {
        const float age = clampf( p.m_life / p.m_span, 0.0f, 1.0f );
        const float fade = p.m_rocket ? 1.0f : age * age;
        const Color c = { p.m_color.r, p.m_color.g, p.m_color.b, static_cast<unsigned char>( 255.0f * fade ) };
        DrawBillboard( m_cam, m_glint, p.m_pos, p.m_rocket ? 1.1f : 0.6f + 0.9f * age, c );
        if ( p.m_rocket )
            for ( int t = 1; t < 4; ++t )
                DrawBillboard( m_cam, m_glint, p.m_pos - p.m_vel * ( 0.03f * static_cast<float>( t ) ), 0.6f - 0.12f * static_cast<float>( t ),
                               { c.r, c.g, c.b, static_cast<unsigned char>( 160 - 45 * t ) } );
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
}

void Ceremony::draw( Renderer &r, const Ui &ui, const Figure &figure, int quality, const std::string &hint )
{
    if ( m_opening )
    {
        m_opening->draw( r, ui, figure, quality, hint );
        return;
    }
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setLampLevel( 1.0f );
    r.setSnowExposure( 0.9f );
    r.setPanorama( P_ALPINE, m_panoramaY, 0.0f );
    r.shadowPass( { 0.0f, 1.0f, 0.0f }, 16.0f, m_light, [&]() { drawScene( r, figure, true ); } );
    r.begin( m_cam, m_light, m_time );
    r.setLampZone( -45.0f, 45.0f, 30.0f, 30.0f );
    r.setMarks( 0.0f, 0.0f, 0.0f, 0.0f );
    r.setShadow( { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f }, 0.0f );
    drawScene( r, figure, false );
    drawBeams( m_beams, m_cam, m_light, quality, 6.0f );
    r.end();
    drawInsert( ui, hint );
    // In from black, out to black.
    const float black =
        std::max( 1.0f - smooth01( m_time / 0.45f ), smooth01( ( m_time - ( m_length - 0.6f ) ) / 0.6f ) );
    if ( black > 0.0f )
        DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(),
                       { 0, 0, 0, static_cast<unsigned char>( 255.0f * black ) } );
}

void Ceremony::drawInsert( const Ui &ui, const std::string &hint ) const
{
    const float s = Ui::scale();
    const float h = static_cast<float>( GetScreenHeight() ), w = static_cast<float>( GetScreenWidth() );
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    auto        fade = []( Color c, float a )
    {
        c.a = static_cast<unsigned char>( c.a * clampf( a, 0.0f, 1.0f ) );
        return c;
    };
    // The players off the podium: their places under the three.
    std::vector<std::string> extra;
    for ( int p = 0; p < 2; ++p )
    {
        bool on = false;
        for ( int k = 0; k < m_c.m_podium.m_count; ++k ) on = on || m_c.m_podium.m_human[k] == p;
        if ( on || m_c.m_places[p] <= 0 ) continue;
        const bool two = m_c.m_places[1] > 0;
        extra.push_back( two ? std::string( L( "Spieler ", "Player " ) ) + std::to_string( p + 1 ) +
                                   L( ": Platz ", ": place " ) + std::to_string( m_c.m_places[p] )
                             : std::string( L( "Dein Platz: ", "Your place: " ) ) + std::to_string( m_c.m_places[p] ) +
                                   "." );
    }
    const int   rows = std::min( m_c.m_podium.m_count, 3 );
    const float a = smooth01( ( m_time - 0.6f ) / 0.4f );
    const float rh = m_per > 1 ? 54.0f : 36.0f;   // a team's row has its members' names under it
    const float pw = 440 * s, rowH = rh * s;
    const float ph = ( 62 + rh * rows + 28 * static_cast<int>( extra.size() ) + 8 ) * s;
    const float px = 24 * s - ( 1.0f - a ) * 40 * s, py = h - ph - 20 * s;
    ui.panel( { px, py, pw, ph }, fade( { 10, 18, 34, 205 }, a ) );
    DrawRectangleRec( { px, py + 14 * s, 6 * s, 40 * s }, fade( accent, a ) );
    ui.text( L( "Siegerehrung", "Victory ceremony" ), px + 22 * s, py + 9 * s, 16 * s, fade( accent, a ) );
    ui.text( m_c.m_title, px + 22 * s, py + 28 * s, 22 * s, fade( ink, a ) );
    for ( int k = 0; k < rows; ++k )
    {
        const float ra = smooth01( ( m_time - 1.0f - 0.35f * static_cast<float>( k ) ) / 0.35f ) * a;
        const float y = py + ( 62 + rh * k ) * s, x = px + ( 1.0f - ra ) * 30 * s;
        const bool  human = m_c.m_podium.m_human[k] >= 0;
        if ( human )
            DrawRectangleRounded( { x + 10 * s, y - 3 * s, pw - 20 * s, rowH - 4 * s }, 0.3f, 4,
                                  fade( { 255, 196, 40, 60 }, ra ) );
        DrawCircleV( { x + 32 * s, y + 14 * s }, 11 * s, fade( Medal[k], ra ) );
        ui.text( std::to_string( k + 1 ), x + 32 * s, y + 4 * s, 19 * s, fade( { 30, 30, 36, 255 }, ra ),
                 AlignE::CENTER, false );
        const std::string code = human ? "GER" : m_c.m_podium.m_nation[k];
        const Texture2D  &flag = flagTexture( code );
        DrawTexturePro( flag, { 0, 0, static_cast<float>( flag.width ), static_cast<float>( flag.height ) },
                        { x + 54 * s, y + 4 * s, 30 * s, 20 * s }, { 0, 0 }, 0.0f, fade( WHITE, ra ) );
        if ( m_per > 1 )
        {
            // A team: its nation, the members under it (the player first when he is in it).
            std::vector<std::string> names = teamNames( code.c_str(), m_c.m_female, m_per, m_c.m_seed + static_cast<unsigned>( k ) );
            if ( human ) names[0] = m_c.m_podium.m_name[k];
            std::string line;
            for ( const std::string &n : names ) line += ( line.empty() ? "" : ", " ) + n;
            ui.text( std::string( L( "Team ", "Team " ) ) + nation( code ).m_code, x + 96 * s, y + 2 * s, 22 * s, fade( human ? accent : ink, ra ) );
            ui.text( line, x + 54 * s, y + 30 * s, 14 * s, fade( dim, ra ) );
        }
        else
            ui.text( m_c.m_podium.m_name[k], x + 96 * s, y + 2 * s, 22 * s, fade( human ? accent : ink, ra ) );
        ui.text( nation( code ).m_code, x + pw - 22 * s, y + 5 * s, 17 * s, fade( dim, ra ), AlignE::RIGHT );
    }
    for ( size_t i = 0; i < extra.size(); ++i )
        ui.text( extra[i], px + 32 * s, py + ( 66 + rh * rows + 28 * static_cast<int>( i ) ) * s, 19 * s,
                 fade( accent, a ) );
    ui.text( hint, w - 28 * s, h - 46 * s, 20 * s, fade( dim, a ), AlignE::RIGHT );
}

}   // namespace coldgold
