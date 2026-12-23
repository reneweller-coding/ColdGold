/**
 * @file Ceremony.cpp
 * @brief The victory ceremony.
 * @author Rene Weller
 */
#include "Ceremony.h"

#include "Assets.h"
#include "Athletes.h"
#include "BodyPlan.h"
#include "Cheer.h"
#include "Embrace.h"
#include "Gear.h"
#include "Lang.h"
#include "Opening.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "Props.h"
#include "Rng.h"
#include "Sport.h"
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

/**
 * @brief A point of the rest pose where the skin takes it (as the skinning shader does).
 * @param[in] at      the point and its bones and weights
 * @param[in] bones   this frame's skin matrices
 * @return the point in the model's space
 */
template <class PointS>
Vector3 skinned( const PointS &at, const std::vector<Matrix> &bones )
{
    Vector3 sum = { 0.0f, 0.0f, 0.0f };
    float   weight = 0.0f;
    for ( int k = 0; k < 4; ++k )
    {
        if ( at.m_weight[k] <= 0.0f || at.m_bone[k] >= bones.size() ) continue;
        sum = sum + Vector3Transform( at.m_at, bones[at.m_bone[k]] ) * at.m_weight[k];
        weight += at.m_weight[k];
    }
    return weight > 0.0f ? sum * ( 1.0f / weight ) : at.m_at;
}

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


/** @brief One stretch of an athlete's celebration on the podium: a clip of the motion library (null: standing). */
struct SegS
{
    const char *m_name;   ///< the clip
    float       m_len;    ///< how long it plays before the next one (the last is held)
    int         m_hand;   ///< the hand it is made for: 1 the right, -1 the left, 0 both
};

/**
 * @brief An individual's celebration from the motion library over the standing pose: the upper body of the clip of
 *        the moment, crossfaded into the one before.
 * @param[in]     m        the body
 * @param[in]     rank     0 the winner (both arms up, the fists to the sky), 1 and 2 wave with the outer arm
 * @param[in]     variant  which of the winner's two sequences
 * @param[in]     t        seconds into the ceremony
 * @param[in,out] p        the standing pose in, the celebration out
 * @return the library had its clips
 */
bool celebrate( const SkinModel &m, int rank, unsigned variant, float t, std::vector<Transform> &p )
{
    static const SegS gold0[] = { { nullptr, 1.2f, 0 },          { "Cheer_ArmsUp", 3.4f, 0 },  { "Cheer_FistsSky", 3.6f, 0 },
                                  { "Wave_Crowd", 4.0f, 1 },     { "Cheer_FistPump", 3.5f, 1 }, { "Wave_BothArms", 99.0f, 0 } };
    static const SegS gold1[] = { { nullptr, 1.2f, 0 },          { "Cheer_FistPump", 3.5f, 1 }, { "Cheer_ArmsUp", 3.4f, 0 },
                                  { "Wave_BothArms", 4.0f, 0 },  { "Cheer_FistsSky", 3.6f, 0 }, { "Wave_Crowd", 99.0f, 1 } };
    static const SegS silver[] = { { nullptr, 1.7f, 0 }, { "Wave_Crowd", 4.0f, 1 }, { nullptr, 1.6f, 0 },
                                   { "Wave_Hello", 2.4f, 1 }, { nullptr, 1.4f, 0 }, { "Wave_Crowd", 99.0f, 1 } };
    static const SegS bronze[] = { { nullptr, 2.2f, 0 }, { "Wave_LeftHand", 5.2f, -1 }, { nullptr, 1.6f, 0 },
                                   { "Wave_Crowd", 4.0f, 1 }, { nullptr, 1.2f, 0 }, { "Wave_LeftHand", 99.0f, -1 } };
    const SegS *seq = rank == 0 ? ( variant % 2u ? gold1 : gold0 ) : rank == 1 ? silver : bronze;
    const int   count = 6;
    if ( m.clip( "Wave_Crowd" ) < 0 || m.clip( "Cheer_ArmsUp" ) < 0 ) return false;
    // The outer arm waves: the second on the right one, the third on the left.
    const int outer = rank == 1 ? 1 : -1;
    int       i = 0;
    float     start = 0.0f;
    while ( i + 1 < count && t >= start + seq[i].m_len )
    {
        start += seq[i].m_len;
        ++i;
    }
    static thread_local std::vector<Transform> base, clipPose, before;
    base = p;
    auto build = [&]( const SegS &g, float at, std::vector<Transform> &out )
    {
        out = base;
        const int c = g.m_name ? m.clip( g.m_name ) : -1;
        if ( c < 0 ) return;
        const float length = m.length( c );
        m.sample( c, length > 0.1f ? std::fmod( at, length ) : 0.0f, clipPose );
        // (A clip for one hand shows the arm the step wants by mirroring; the winner waves with the right one.)
        const int want = rank == 0 ? 1 : outer;
        if ( g.m_hand != 0 && g.m_hand != want ) m.mirror( clipPose );
        m.layer( out, clipPose, 1.0f, 1.0f );
    };
    build( seq[i], t - start, p );
    constexpr float Blend = 0.45f;
    if ( i > 0 && t - start < Blend )
    {
        build( seq[i - 1], t - start + seq[i - 1].m_len, before );
        const float u = smooth01( ( t - start ) / Blend );
        SkinModel::mix( before, p, u );
        p = before;
    }
    return true;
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
    // Where each stands on its step (x across; the middle one of three a little forward, the outer ones a little back),
    // close enough to stand arm in arm.
    static const float across[4][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { -0.25f, 0.25f, 0.0f },
                                        { -0.45f, 0.45f, 0.0f } };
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
        // Each with a height, a build and a face of its own (the team's others by the name and their place).
        if ( human < 0 || j > 0 )
            a.m_outfit.m_looks = looksOf( c.m_podium.m_name[k] + ( j > 0 ? "#" + std::to_string( j ) : "" ), a.m_body == 1 );
        a.m_rank = k;
        const float z = m_per == 3 ? ( j == 2 ? 0.06f : -0.08f ) : -0.05f;
        a.m_at = { StepX[k] + across[m_per][j], StepY[k], z };
        a.m_world = heightAbout( MatrixTranslate( a.m_at.x, a.m_at.y, a.m_at.z ), a.m_outfit.m_looks );
        a.m_clip = rng.range( 0.0f, 8.0f );
    }
    m_length = Length;
    m_show.setQuality( crowdLevel() );
    buildPlaza();
    buildTextures();
    buildMedals( figure );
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
    for ( Mesh *m : { &m_ground, &m_props, &m_trees, &m_lamps, &m_cap, &m_disc, &m_goggles, &m_bouquet } )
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
    // The skiers and the boarders wear their goggles pushed up on the cap, as they come from the finish.
    const int d = m_c.m_discipline;
    m_wearGoggles = d == D_JUMP || d == D_DOWNHILL || d == D_GIANT || d == D_SLALOM || d == D_PARALLEL ||
                    d == D_SKICROSS || d == D_AERIALS || d == D_MOGULS || d == D_BIGAIR || d == D_HALFPIPE ||
                    d == D_SNOWBOARDCROSS || d == D_SLOPESTYLE;
    if ( m_wearGoggles ) m_goggles = gearGoggles( 0.118f );
}

void Ceremony::buildMedals( const Figure &figure )
{
    // The medal: a disc with a raised rim and a raised middle (the relief), the loop at its top for the ribbon; white,
    // tinted gold, silver or bronze. Built standing up its axis (+y), turned to face forward where it hangs.
    {
        MeshBuilder mb;
        mb.frustum( { 0.0f, 0.0f, 0.0f }, 0.006f, 0.046f, 0.046f, 24, WHITE, WHITE, true );
        mb.frustum( { 0.0f, 0.006f, 0.0f }, 0.003f, 0.046f, 0.043f, 24, WHITE, WHITE, false );
        mb.frustum( { 0.0f, 0.004f, 0.0f }, 0.0045f, 0.029f, 0.026f, 20, { 236, 236, 236, 255 }, WHITE, true );
        mb.tube( { 0.0f, 0.003f, -0.046f }, { 0.0f, 0.003f, -0.056f }, 0.007f, 6, WHITE );
        m_disc = mb.build();
    }
    // The bouquet: the stems in the fist, a cone of cellophane round them, leaves round its rim, roses in the middle
    // and gerberas round them, a gold bow where it narrows.
    {
        MeshBuilder mb;
        const Color wrap = { 232, 236, 240, 255 }, stem = { 60, 110, 52, 255 }, leaf = { 44, 120, 60, 255 };
        const Color bow = { 236, 186, 46, 255 };
        const Color bloom[4] = { { 214, 30, 52, 255 }, { 248, 248, 250, 255 }, { 250, 206, 60, 255 }, { 240, 110, 150, 255 } };
        mb.tube( { 0.0f, -0.09f, 0.0f }, { 0.0f, 0.02f, 0.0f }, 0.011f, 6, stem );
        mb.frustum( { 0.0f, 0.0f, 0.0f }, 0.13f, 0.016f, 0.070f, 12, scaleColor( wrap, 0.86f ), wrap );
        mb.frustum( { 0.0f, 0.01f, 0.0f }, 0.016f, 0.020f, 0.022f, 10, bow, bow, true );
        for ( int i = 0; i < 7; ++i )
        {
            const float   a = 2.0f * Pi * static_cast<float>( i ) / 7.0f;
            const Vector3 out = { std::cos( a ), 0.0f, std::sin( a ) };
            const Vector3 base = out * 0.052f + Vector3{ 0.0f, 0.13f, 0.0f };
            mb.box( base + out * 0.016f + Vector3{ 0.0f, 0.014f, 0.0f }, Vector3CrossProduct( out, { 0.0f, 1.0f, 0.0f } ) * 0.012f,
                    out * 0.02f + Vector3{ 0.0f, 0.016f, 0.0f }, { 0.0f, 0.0015f, 0.0f }, leaf );
        }
        // Each bloom a cup of petals (a squat cone) and its heart.
        auto flower = [&]( Vector3 at, float r, Color c )
        {
            mb.frustum( at, r * 0.8f, r * 0.45f, r, 9, scaleColor( c, 0.8f ), c, true );
            mb.frustum( at + Vector3{ 0.0f, r * 0.8f, 0.0f }, r * 0.25f, r * 0.42f, r * 0.30f, 7, scaleColor( c, 0.7f ),
                        scaleColor( c, 0.85f ), true );
        };
        for ( int i = 0; i < 3; ++i )
        {
            const float a = 2.0f * Pi * static_cast<float>( i ) / 3.0f;
            flower( { std::cos( a ) * 0.018f, 0.158f, std::sin( a ) * 0.018f }, 0.030f, bloom[0] );
        }
        for ( int i = 0; i < 7; ++i )
        {
            const float a = 2.0f * Pi * static_cast<float>( i ) / 7.0f + 0.3f;
            flower( { std::cos( a ) * 0.050f, 0.140f, std::sin( a ) * 0.050f }, 0.027f, bloom[1 + i % 3] );
        }
        m_bouquet = mb.build();
    }
    // The ribbon on each body's chest: from the sides of the neck down in a V to the medal's loop, laid on the chest's
    // front in the rest pose (a few millimetres off it), in the event's blue with a gold stripe down its middle. It
    // goes with the chest bone (Ceremony::pose()).
    if ( !figure.ready() ) return;
    for ( int b = 0; b < 2; ++b )
    {
        const SkinModel &m = figure.body( b );
        const int        chest = m.bone( "spine_03" );
        int              big = -1;
        for ( int i = 0; i < m.m_body.meshCount; ++i )
            if ( big < 0 || m.m_body.meshes[i].vertexCount > m.m_body.meshes[big].vertexCount ) big = i;
        if ( chest < 0 || big < 0 || !m.m_body.meshes[big].vertices ) continue;
        const Mesh &body = m.m_body.meshes[big];
        // The front of the chest at (x, y): a ray from in front along -z onto the body's triangles, the first hit.
        auto front = [&]( float x, float y )
        {
            float     z = -1.0f;
            const int count = body.indices ? body.triangleCount * 3 : body.vertexCount;
            for ( int t = 0; t + 2 < count; t += 3 )
            {
                const int    i0 = body.indices ? body.indices[t] : t, i1 = body.indices ? body.indices[t + 1] : t + 1;
                const int    i2 = body.indices ? body.indices[t + 2] : t + 2;
                const float *a = body.vertices + i0 * 3, *b2 = body.vertices + i1 * 3, *c = body.vertices + i2 * 3;
                const float  d = ( b2[1] - c[1] ) * ( a[0] - c[0] ) + ( c[0] - b2[0] ) * ( a[1] - c[1] );
                if ( std::fabs( d ) < 1e-12f ) continue;
                const float u = ( ( b2[1] - c[1] ) * ( x - c[0] ) + ( c[0] - b2[0] ) * ( y - c[1] ) ) / d;
                const float v = ( ( c[1] - a[1] ) * ( x - c[0] ) + ( a[0] - c[0] ) * ( y - c[1] ) ) / d;
                if ( u < 0.0f || v < 0.0f || u + v > 1.0f ) continue;
                z = std::max( z, u * a[2] + v * b2[2] + ( 1.0f - u - v ) * c[2] );
            }
            return z;
        };
        // A point of the rest pose taken onto the skin: the bones and weights of the body's nearest point.
        auto pin = [&]( Vector3 at )
        {
            ChestPointS p;
            p.m_at = at;
            int   best = 0;
            float near = 1e9f;
            for ( int i = 0; i < body.vertexCount; ++i )
            {
                const float d = Vector3Distance( at, { body.vertices[i * 3], body.vertices[i * 3 + 1], body.vertices[i * 3 + 2] } );
                if ( d < near )
                {
                    near = d;
                    best = i;
                }
            }
            for ( int k = 0; k < 4 && body.boneIds && body.boneWeights; ++k )
            {
                p.m_bone[k] = body.boneIds[best * 4 + k];
                p.m_weight[k] = body.boneWeights[best * 4 + k];
            }
            return p;
        };
        const float medalY = b == 1 ? 1.17f : 1.21f;
        // (Just off the middle: the ray down the body's seam may slip between its triangles.)
        const float zMedal = std::max( front( 0.002f, medalY ), front( 0.002f, medalY + 0.04f ) ) + 0.006f;
        m_medalPin[b][0] = pin( { 0.0f, medalY, zMedal } );
        m_medalPin[b][1] = pin( { 0.0f, medalY + 0.05f, zMedal } );
        m_medalPin[b][2] = pin( { 0.05f, medalY, zMedal } );
        const Color blue = { 30, 70, 170, 255 }, gold = { 236, 190, 60, 255 };
        constexpr int Steps = 10;
        m_ribbon[b].clear();
        m_ribbonColor[b].clear();
        for ( float side : { -1.0f, 1.0f } )
        {
            // From the neck's side down to the loop: a gentle curve, the ribbon lying flat on the chest.
            Vector3 pts[Steps + 1];
            for ( int k = 0; k <= Steps; ++k )
            {
                const float t = static_cast<float>( k ) / Steps;
                const float x = side * lerpf( 0.054f, 0.006f, t * ( 2.0f - t ) * 0.5f + 0.5f * t * t );
                const float y = lerpf( 1.452f, medalY + 0.056f, t );
                pts[k] = { x, y, front( x, y ) + 0.005f + 0.004f * ( 1.0f - t ) };
            }
            for ( int k = 0; k < Steps; ++k )
            {
                const Vector3 a = pts[k], c = pts[k + 1];
                const Vector3 across = Vector3Normalize( Vector3CrossProduct( Vector3Normalize( c - a ), { 0.0f, 0.0f, 1.0f } ) );
                for ( int stripe = 0; stripe < 3; ++stripe )
                {
                    const float w0 = -0.012f + 0.008f * stripe, w1 = w0 + 0.008f;
                    for ( const Vector3 &q : { a + across * w0, a + across * w1, c + across * w1, c + across * w0 } )
                        m_ribbon[b].push_back( pin( q ) );
                    m_ribbonColor[b].push_back( stripe == 1 ? gold : blue );
                }
            }
        }
    }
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
    // Standing on the step: proud, the winner elated (the motion library), else the plain idle.
    const int proud = m.clip( rank == 0 ? "Idle_Elated_Loop" : "Idle_Proud_Loop" );
    s.m_clip = proud >= 0 ? proud : figure.idleClip( a.m_body );
    s.m_prev = -1;
    s.m_time = a.m_clip;
    m.posed( s, p );
    // A team's members stand arm in arm (poseTeam()). Alone the winner throws both arms up, cheers and waves, the
    // second and the third wave to the crowd with the outer arm: clips of the motion library, else by hand.
    const char *sides[2] = { "_l", "_r" };
    if ( m_per > 1 ) poseTeam( m, k, p );
    const bool clips = m_per == 1 && celebrate( m, rank, m_c.m_seed + static_cast<unsigned>( k ) * 7u, m_time, p );
    for ( int j = 0; j < 2 && m_per == 1 && !clips; ++j )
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
    // The motion layer: the boots on the step, the head now and then towards the camera.
    {
        MotionCueS cue;
        cue.m_world = MatrixTranslate( a.m_at.x, a.m_at.y, a.m_at.z );
        cue.m_clock = a.m_clip;
        cue.m_lookAt = m_cam.position;
        cue.m_look = 0.35f;
        a.m_motion.apply( m, p, cue );
    }
    m.skin( p, a.m_bones );
    applyBuild( m, a.m_bones, a.m_outfit.m_looks );
    // The flowers are held in the hand that is not waving (the winner's right one; in a team the free one).
    {
        const bool left = m_per > 1 ? a.m_flowers == 0 : rank == 1;
        const int  hand = m.bone( left ? "hand_l" : "hand_r" );
        if ( hand >= 0 ) a.m_hand = p[hand].translation;
    }
    // A cap on the head; the medal on the chest, its ribbon round the neck.
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( p[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    // A cap over the crown, its rim above the brows and the ears.
    const Vector3 c = p[head].translation + Vector3RotateByQuaternion( { 0.0f, 0.175f, -0.015f }, turn );
    a.m_hatAt = MatrixMultiply( MatrixScale( 0.098f, 0.075f, 0.112f ), MatrixTranslate( c.x, c.y, c.z ) );
    {
        // The head's own frame round the cap's band (the goggles go up onto its front).
        const Vector3 up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, turn ), fwd = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, turn );
        const Vector3 left = Vector3CrossProduct( up, fwd ), mid = p[head].translation + up * 0.10f + fwd * 0.012f;
        Matrix        f = MatrixIdentity();
        f.m0 = left.x, f.m1 = left.y, f.m2 = left.z;
        f.m4 = up.x, f.m5 = up.y, f.m6 = up.z;
        f.m8 = fwd.x, f.m9 = fwd.y, f.m10 = fwd.z;
        f.m12 = mid.x, f.m13 = mid.y, f.m14 = mid.z;
        a.m_headAt = f;
    }
    // The medal where its pins on the chest went with the skin: its face out along the chest, its loop up.
    const Vector3 pin = skinned( m_medalPin[a.m_body][0], a.m_bones ), above = skinned( m_medalPin[a.m_body][1], a.m_bones );
    const Vector3 side = skinned( m_medalPin[a.m_body][2], a.m_bones );
    const Vector3 up = Vector3Normalize( above - pin );
    const Vector3 out = Vector3Normalize( Vector3CrossProduct( side - pin, up ) );
    const Vector3 across = Vector3CrossProduct( up, out );
    Matrix        f = MatrixIdentity();
    f.m0 = across.x, f.m1 = across.y, f.m2 = across.z;   // the disc's x
    f.m4 = out.x, f.m5 = out.y, f.m6 = out.z;            // its axis (+y) out of the chest
    f.m8 = -up.x, f.m9 = -up.y, f.m10 = -up.z;           // its loop (-z) up
    f.m12 = pin.x, f.m13 = pin.y, f.m14 = pin.z;
    a.m_medalAt = f;
    a.m_medal = pin;
}

void Ceremony::poseTeam( const SkinModel &m, int k, std::vector<Transform> &p )
{
    AthleteS &a = m_athletes[k];
    // The neighbours on the step: the nearest on the figure's left (+x: they face the camera) and on its right.
    int near[2] = { -1, -1 };
    for ( int i = 0; i < m_n; ++i )
    {
        if ( i == k || m_athletes[i].m_rank != a.m_rank ) continue;
        const float dx = m_athletes[i].m_at.x - a.m_at.x;
        const int   s = dx > 0.0f ? 0 : 1;
        if ( near[s] < 0 || std::fabs( dx ) < std::fabs( m_athletes[near[s]].m_at.x - a.m_at.x ) ) near[s] = i;
    }
    // The free arm (none in the middle of three) goes up for the gold, waves for the others; the flowers are in it
    // (in the middle: in the hand round the neighbour's waist, the left one).
    const int   free = near[0] < 0 ? 0 : near[1] < 0 ? 1 : -1;
    const int   rank = a.m_rank;
    float       drop = 0.0f, hop = 0.0f;
    BodyPlanS   plan = Cheer::planOf( rank == 0 ? CheerKindE::ARMS_UP : CheerKindE::WAVE,
                                      m_time + static_cast<float>( k ), free == 0 ? -1.0f : 1.0f, drop, hop );
    const float up = rank == 0 ? smooth01( ( m_time - 1.4f ) / 0.5f )
                               : smooth01( ( m_time - 0.5f - 0.5f * static_cast<float>( rank ) ) / 0.5f );
    const BodyPlanS stand = standingPlan();
    for ( int s = 0; s < 2; ++s )
    {
        const float w = s == free ? up : 0.0f;
        plan.m_hand[s] = Vector3Lerp( stand.m_hand[s], plan.m_hand[s], w );
        plan.m_elbow[s] = Vector3Lerp( stand.m_elbow[s], plan.m_elbow[s], w );
        plan.m_palm[s] = Vector3Lerp( Vector3{ 0.0f, -1.0f, 0.0f }, plan.m_palm[s], w );
        plan.m_shrug[s] = lerpf( stand.m_shrug[s], plan.m_shrug[s], w );
    }
    a.m_flowers = free;   // (the middle one of three has none: both hands are on the others)
    // Arm in arm from early on (the one more to the camera's right lays the arm over the other's shoulders, the other
    // round his waist); when the camera comes to their step they let go for a high five and link up again.
    const int   count = std::min( m_c.m_podium.m_count, 3 );
    const float shot = rank == std::min( 2, count - 1 ) ? 9.0f : rank == std::min( 1, count - 1 ) ? 10.7f : 12.4f;
    const float link = 1.2f + 0.15f * static_cast<float>( rank ), fiveLen = 1.3f;
    float       flat[2] = {};   // the hands open for the slap
    for ( int s = 0; s < 2; ++s )
    {
        const int n = near[s];
        if ( n < 0 ) continue;
        const Matrix partner = MatrixMultiply( m_athletes[n].m_world, MatrixInvert( a.m_world ) );
        const int    role = a.m_at.x > m_athletes[n].m_at.x ? 0 : 1;
        const float  share = free < 0 ? 0.5f : 1.0f;
        // (Of three the middle one slaps the one on the camera's left first, then the other.)
        const float five =
            shot + 0.35f + ( std::min( a.m_at.x, m_athletes[n].m_at.x ) < StepX[rank] - 0.01f ? 0.55f : 0.0f );
        Embrace::armTo( plan, s, EmbraceE::SHOULDERS, role, m_time - link, 60.0f, partner );
        Embrace::trunkTo( plan, EmbraceE::SHOULDERS, role, m_time - link, 60.0f, partner, share );
        Embrace::armTo( plan, s, EmbraceE::HIGH_FIVE, role, m_time - five, fiveLen, partner );
        Embrace::trunkTo( plan, EmbraceE::HIGH_FIVE, role, m_time - five, fiveLen, partner, share );
        flat[s] = Embrace::weightAt( EmbraceE::HIGH_FIVE, m_time - five, fiveLen );
    }
    // Out of the idle clip's standing at first.
    static thread_local std::vector<Transform> q;
    q = p;
    poseBody( m, plan, q, false );
    for ( int s = 0; s < 2; ++s ) Embrace::openHand( m, q, s, flat[s] );
    SkinModel::mix( p, q, smooth01( ( m_time - 0.3f ) / 0.7f ) );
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
    // Fireworks at night: shells behind the backdrop in the winner's nation's colours and gold and white (rings, willows,
    // peonies), and a short finale in the last seconds, a salvo from side to side.
    if ( night && count > 0 )
    {
        const NationS &win = nation( m_c.m_podium.m_nation[0] );
        ShowS           show;
        show.m_centre = { 0.0f, 0.0f, -9.0f };
        show.m_halfX = 10.0f;
        show.m_halfZ = 3.0f;
        show.m_low = 8.5f;
        show.m_high = 16.0f;
        show.m_size = 0.85f + 0.2f * smooth01( ( m_time - ( m_length - 3.2f ) ) / 1.0f );
        show.m_rate = 1.7f;
        const Color pal[6] = { win.m_colors[0], { 255, 206, 70, 255 }, win.m_colors[1], { 250, 250, 255, 255 }, { 255, 150, 90, 255 },
                               { 120, 190, 255, 255 } };
        for ( int i = 0; i < 6; ++i ) show.m_palette[i] = pal[i];
        const float finale = smooth01( ( m_time - ( m_length - 3.6f ) ) / 1.0f );
        m_show.run( show, dt, m_time > 1.2f && m_time < m_length - 1.6f, finale );
    }
    m_show.update( dt );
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
            const Matrix    &world = a.m_world;
            const int        count = static_cast<int>( a.m_bones.size() );
            r.setSuit( a.m_outfit.m_suitA, a.m_outfit.m_suitB, a.m_outfit.m_suitC, a.m_outfit.m_layout,
                       a.m_outfit.m_accent );
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                // The body; its eyes and brows after it (no goggles now): the eyes on the camera, blinking.
                if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
                if ( shadow )
                    r.drawSkinned( m.m_body.meshes[i], material, a.m_bones.data(), count, world );
                else
                    r.drawSkinned( m.m_body.meshes[i],
                                   SuitMaterial( material, a.m_outfit.m_bib, a.m_outfit.m_nation, a.m_body == 1 ),
                                   a.m_bones.data(), count, world );
            }
            drawFace( r, m, a.m_bones.data(), count, world, a.m_outfit.m_looks, m_time, &m_cam.position );
            r.draw( m_cap, SurfaceE::PLAIN, MatrixMultiply( a.m_hatAt, world ), a.m_outfit.m_suitA );
            if ( m_wearGoggles )
                r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( MatrixMultiply( gogglesLift( 1.0f ), a.m_headAt ), world ),
                        lensColor( static_cast<int>( a.m_outfit.m_looks.m_seed % 6u ) ) );
            // The medal on its ribbon round the neck, both lying on the chest.
            r.draw( m_disc, SurfaceE::PLAIN, MatrixMultiply( a.m_medalAt, world ), Medal[a.m_rank] );
            // The flowers handed over, in the hand (they pop up in turn), a little turned each.
            const float pop = smooth01( ( m_time - 2.4f - 0.35f * static_cast<float>( k ) ) / 0.5f );
            if ( pop > 0.01f && !shadow && a.m_flowers >= 0 )
            {
                const Vector3 h = a.m_hand + Vector3{ 0.0f, -0.075f, 0.055f };   // the stems in the fist, below the wrist
                r.draw( m_bouquet, SurfaceE::PLAIN,
                        MatrixMultiply( MatrixMultiply( MatrixScale( pop, pop, pop ),
                                                        MatrixMultiply( MatrixRotateZ( 0.12f ), MatrixRotateY( 0.9f * static_cast<float>( k ) ) ) ),
                                        MatrixMultiply( MatrixTranslate( h.x, h.y, h.z ), world ) ) );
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
    // The medals' ribbons round the necks, lying on the chests (their points go with the skin). (rlSetTexture( 0 )
    // leaves the last flag's texture on quads that follow: the plain white one by its own id.)
    rlSetTexture( rlGetTextureIdDefault() );
    rlBegin( RL_QUADS );
    for ( int k = 0; k < m_n; ++k )
    {
        const AthleteS &a = m_athletes[k];
        if ( a.m_bones.empty() ) continue;
        const std::vector<ChestPointS> &rib = m_ribbon[a.m_body];
        for ( size_t q = 0; q + 3 < rib.size(); q += 4 )
        {
            const Color c = m_ribbonColor[a.m_body][q / 4];
            rlColor4ub( static_cast<unsigned char>( c.r * m_bright ), static_cast<unsigned char>( c.g * m_bright ),
                        static_cast<unsigned char>( c.b * m_bright ), 255 );
            for ( size_t v = 0; v < 4; ++v )
            {
                const Vector3 p = Vector3Transform( skinned( rib[q + v], a.m_bones ), a.m_world );
                rlVertex3f( p.x, p.y, p.z );
            }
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
        const Vector3 p = Vector3Transform( m_athletes[k].m_medal + Vector3{ 0.012f, 0.015f, 0.012f }, m_athletes[k].m_world );   // (model space)
        const Color   c = { 255, 250, 230, static_cast<unsigned char>( 255.0f * flash ) };
        DrawBillboard( m_cam, m_glint, p, 0.12f + 0.16f * flash, c );
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
    m_show.draw( m_cam, m_glint, 0.8f );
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
    // Every burst lights the sky a moment (a faint tinted veil, at night only).
    if ( m_light.m_night > 0.35f )
    {
        const Color f = m_show.flash();
        if ( f.a > 1 )
        {
            BeginBlendMode( BLEND_ADDITIVE );
            DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), f );
            EndBlendMode();
        }
    }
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
    if ( hint.empty() ) return;   // the picture alone (--no-hud)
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
