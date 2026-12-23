/**
 * @file Opening.cpp
 * @brief The opening ceremony of the winter games.
 * @author Rene Weller
 */
#include "Opening.h"

#include "Assets.h"
#include "Boards.h"
#include "Fans.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "Props.h"
#include "Resort.h"
#include "Rng.h"
#include "Commentary.h"
#include "SuitDecal.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float FieldX = 22.0f;        ///< half the stadium's field, across (m)
constexpr float FieldZ = 14.0f;        ///< ... along
constexpr float TierDepth = 0.95f;     ///< how deep a tier of the stands is (m)
constexpr float TierRise = 0.5f;       ///< how much higher each tier is (m)
constexpr float TowerZ = -17.0f;       ///< where the cauldron's tower stands
constexpr float TowerTop = 5.5f;       ///< the platform's height
constexpr float ParadeStart = 4.5f;    ///< when the first nation comes in (s)
constexpr float ParadeGap = 2.2f;      ///< seconds between two nations
constexpr float WalkSpeed = 2.4f;      ///< m/s of the parade
constexpr float TorchStart = 28.0f;    ///< when the runner sets off
constexpr float TorchSpeed = 4.2f;     ///< m/s of the runner
constexpr float LitAt = 38.5f;         ///< when the flame is lit
constexpr float FinaleAt = 47.0f;      ///< when the fireworks' finale begins
constexpr float FlightAt = 42.0f;      ///< when the camera lifts for the flight over the venues
constexpr int   MaxNations = 6;        ///< nations in the parade

/** @brief A polyline walked at a speed. */
struct PathS
{
    std::vector<Vector2> m_p;   ///< the points (x, z)

    /** @return the length (m) */
    float length() const
    {
        float l = 0.0f;
        for ( size_t i = 1; i < m_p.size(); ++i ) l += Vector2Distance( m_p[i - 1], m_p[i] );
        return l;
    }

    /**
     * @param[in]  d    metres from the start
     * @param[out] dir  the heading there (unit)
     * @return the point
     */
    Vector2 at( float d, Vector2 &dir ) const
    {
        d = std::max( 0.0f, d );
        for ( size_t i = 1; i < m_p.size(); ++i )
        {
            const float l = Vector2Distance( m_p[i - 1], m_p[i] );
            dir = Vector2Normalize( m_p[i] - m_p[i - 1] );
            if ( d <= l ) return m_p[i - 1] + dir * d;
            d -= l;
        }
        return m_p.back();
    }
};

/**
 * @param[in] a  the index of the nation in the parade (0 first in)
 * @param[in] n  how many nations
 * @return where its line stands in front of the cauldron: the first in goes furthest to the right
 */
Vector2 slotOf( int a, int n )
{
    const float x = ( static_cast<float>( n - 1 ) * 0.5f - static_cast<float>( a ) ) * 4.4f;
    return { x, 2.0f + 0.03f * x * x };
}

/**
 * @param[in] nationIndex  its place in the parade
 * @param[in] n            how many nations
 * @return the way a nation's flag bearer walks: in at the gate, along the field's front, up into its place
 */
PathS parade( int nationIndex, int n )
{
    const Vector2 slot = slotOf( nationIndex, n );
    PathS         p;
    p.m_p = { { -27.0f, 5.0f }, { -17.0f, 8.0f }, { slot.x, 8.5f }, slot };
    return p;
}

/** @return the torch runner's way: in at the gate, behind the lines, up to the foot of the steps */
PathS torchPath()
{
    PathS p;
    p.m_p = { { -27.0f, 5.0f }, { -19.0f, -5.0f }, { -4.0f, -9.5f }, { 0.0f, -11.4f } };
    return p;
}

/**
 * @param[in] row  0 the flag bearer, 1 and 2 the two behind him
 * @return where in the line the walker stands, relative to the bearer (across, along: behind = +z in the end)
 */
Vector2 rowOffset( int row )
{
    return row == 0 ? Vector2{ 0.0f, 0.0f } : Vector2{ row == 1 ? -0.65f : 0.65f, 1.0f };
}

/**
 * @brief A quad wound to face a side.
 * @param[in,out] mb    the mesh
 * @param[in]     a     corner
 * @param[in]     b     corner
 * @param[in]     c     corner
 * @param[in]     d     corner
 * @param[in]     hint  the side it faces
 * @param[in]     col   its colour
 */
void seatQuad( MeshBuilder &mb, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 hint, Color col )
{
    if ( Vector3DotProduct( Vector3CrossProduct( b - a, c - a ), hint ) < 0.0f )
        mb.quad( a, d, c, b, col );
    else
        mb.quad( a, b, c, d, col );
}

}   // namespace

Opening::Opening( const CeremonyS &c, const Figure &figure ) : m_c( c )
{
    m_light = lightPreset( c.m_weather );
    m_quality = std::clamp( crowdLevel(), 0, 2 );
    m_show.setQuality( m_quality );
    const float sky = ( m_light.m_skyAmbient.x + m_light.m_skyAmbient.y + m_light.m_skyAmbient.z ) / 3.0f;
    const float sun = ( m_light.m_sunColor.x + m_light.m_sunColor.y + m_light.m_sunColor.z ) / 3.0f;
    m_bright = clampf( 0.5f * sky + 0.6f * sun, 0.45f, 1.0f );
    if ( m_c.m_nations.size() > static_cast<size_t>( MaxNations ) ) m_c.m_nations.resize( MaxNations );
    const int n = static_cast<int>( m_c.m_nations.size() );
    Rng       rng( 4417u + c.m_seed );
    // Three athletes a nation (a man and a woman and one more), the flag bearer first; the German line's first is the
    // player in his own look.
    for ( int a = 0; a < n; ++a )
        for ( int row = 0; row < 3; ++row )
        {
            WalkerS       w;
            const NationS &ns = nation( m_c.m_nations[a] );
            nationOutfit( w.m_outfit, ns.m_code );
            w.m_outfit.m_female = row == 1 ? !c.m_female : c.m_female;
            w.m_outfit.m_bib = 0;
            w.m_outfit.m_nation = ns.m_code;
            if ( row == 0 && m_c.m_nations[a] == "GER" )
            {
                w.m_outfit = c.m_players[0];
                w.m_outfit.m_nation = "";
            }
            w.m_body = w.m_outfit.m_female ? 1 : 0;
            if ( w.m_outfit.m_nation.size() ) w.m_outfit.m_looks = looksOf( ns.m_code + std::to_string( row ), w.m_body == 1 );
            w.m_nation = a;
            w.m_slot = row;
            w.m_gait = rng.range( 0.0f, 1.0f );
            m_walkers.push_back( w );
        }
    // The torch runner: the player's look, the flag of nobody.
    {
        WalkerS w;
        w.m_outfit = c.m_players[0];
        w.m_outfit.m_nation = "";
        w.m_outfit.m_bib = 0;
        w.m_body = w.m_outfit.m_female ? 1 : 0;
        w.m_torch = true;
        w.m_nation = -1;
        m_walkers.push_back( w );
    }
    buildStadium();
    buildTextures();
    // The crowd: spectators in the stands, turned to the field.
    for ( WalkerS &w : m_walkers ) place( w, 0.0f );
    m_fans.build( {}, 5151u, {}, m_spectators );
    for ( WalkerS &w : m_walkers ) pose( figure, w, 0.0f );
    updateCamera();
}

Opening::~Opening()
{
    for ( Mesh *m : { &m_ground, &m_props, &m_trees, &m_lamps, &m_cap, &m_trim, &m_signs, &m_floor, &m_seats } )
        if ( m->vertexCount ) UnloadMesh( *m );
    for ( Texture2D *t : { &m_glint, &m_blob } )
        if ( t->id > 0 ) UnloadTexture( *t );
    m_fans.unload();
}

void Opening::buildStadium()
{
    m_ground = ceremonyGround();
    m_panoramaY = panoramaGround( { 0.0f, 3.0f, 0.0f }, 3300.0f, []( float x, float z ) { return ceremonyGroundAt( x, z ); } );
    const int   q = std::clamp( crowdLevel(), 0, 2 );
    Rng         rng( 8123u );
    MeshBuilder props, lamps, trees, trim, signs, field, seats;
    m_spectators.clear();
    m_halos.clear();
    // --- the stands: nine tiers on an oval round the field, rising outward ------------------------------------------
    //  Timber risers (their front faces are what the field sees) on steel posts, a seat shell and its back on each tread,
    //  stairs between the sections, a rail at the first row and between the lower and the upper stand, a back wall with
    //  a lit trim. The gate (left, -x) and the tower (-z) stay open. Angle 0 is towards +z (the cameras), pi/2 towards +x.
    const int    tiers = q >= 1 ? 9 : 7;
    const int    segs = 120;
    const Color  timber = { 150, 106, 66, 255 }, timberDark = { 118, 82, 52, 255 }, steel = { 74, 82, 96, 255 };
    const Color  seatPal[4] = { { 44, 84, 168, 255 }, { 226, 230, 238, 255 }, { 196, 52, 52, 255 }, { 38, 140, 150, 255 } };
    const Color  stairs = { 196, 198, 204, 255 };
    auto         gap = [&]( float a )
    {
        // The gate (3 pi / 2, wide: the parade walks in) and the tower (pi); a. in 0 .. 2 pi.
        return std::fabs( a - 1.5f * Pi ) < 0.34f || std::fabs( a - Pi ) < 0.30f;
    };
    auto aisle = [&]( int s ) { return s % 10 == 0; };   // a stair every tenth segment
    // A point of tier r at an angle: its ground position, the tangent (along the tier) and outward.
    struct RingS
    {
        Vector3 m_p, m_tan, m_out;
    };
    auto ring = [&]( int r, float a, float extra = 0.0f )
    {
        const float ax = FieldX + 2.5f + TierDepth * static_cast<float>( r ) + extra;
        const float az = FieldZ + 2.5f + TierDepth * static_cast<float>( r ) + extra;
        RingS       k;
        k.m_p = { std::sin( a ) * ax, 0.0f, std::cos( a ) * az };
        k.m_tan = Vector3Normalize( { std::cos( a ) * ax, 0.0f, -std::sin( a ) * az } );
        k.m_out = { k.m_tan.z, 0.0f, -k.m_tan.x };
        return k;
    };
    const float seatSpacing = q >= 2 ? 1.0f : q == 1 ? 1.5f : 2.4f;
    for ( int r = 0; r < tiers; ++r )
    {
        const float top = TierRise * static_cast<float>( r + 1 );
        for ( int s = 0; s < segs; ++s )
        {
            const float a0 = 2.0f * Pi * static_cast<float>( s ) / static_cast<float>( segs );
            const float a1 = 2.0f * Pi * static_cast<float>( s + 1 ) / static_cast<float>( segs );
            const float am = 0.5f * ( a0 + a1 );
            if ( gap( am ) ) continue;
            const RingS   c = ring( r, am ), p0 = ring( r, a0 ), p1 = ring( r, a1 );
            const float   len = 0.5f * Vector3Distance( p0.m_p, p1.m_p ) + 0.03f;
            const bool    st = aisle( s );
            // The riser: timber in the sections, pale concrete steps in the aisle.
            props.box( c.m_p + Vector3{ 0.0f, top * 0.5f - 0.3f, 0.0f }, c.m_tan * len, { 0, top * 0.5f + 0.3f, 0 },
                       c.m_out * ( TierDepth * 0.5f ), st ? stairs : ( ( s / 3 + r ) % 2 ? timber : timberDark ) );
            if ( st ) continue;
            // The seats: two shells a segment (a top and a back), in coloured sections.
            if ( q >= 1 )
            {
                const Color col = seatPal[( static_cast<unsigned>( s / 6 ) * 3u + static_cast<unsigned>( r / 3 ) * 2u ) % 4u];
                for ( int k = 0; k < 2; ++k )
                {
                    const Vector3 mid = c.m_p + c.m_tan * ( len * ( k == 0 ? -0.5f : 0.5f ) ) + c.m_out * 0.12f;
                    const Vector3 hl = c.m_tan * ( len * 0.5f - 0.07f );
                    const Vector3 y0 = { 0.0f, top + 0.1f, 0.0f }, y1 = { 0.0f, top + 0.5f, 0.0f };
                    // The seat: its top and its back (two quads; the rows behind are higher, the sides do not show).
                    seatQuad( props, mid + y0 - hl - c.m_out * 0.2f, mid + y0 + hl - c.m_out * 0.2f, mid + y0 + hl + c.m_out * 0.2f,
                              mid + y0 - hl + c.m_out * 0.2f, { 0.0f, 1.0f, 0.0f }, col );
                    // (m_out points to the field: the back stands on the far edge, facing it.)
                    seatQuad( props, mid + y0 - hl - c.m_out * 0.2f, mid + y0 + hl - c.m_out * 0.2f, mid + y1 + hl - c.m_out * 0.2f,
                              mid + y1 - hl - c.m_out * 0.2f, c.m_out, col );
                }
            }
            else
                seatQuad( props, c.m_p + c.m_out * 0.12f + Vector3{ 0.0f, top + 0.1f, 0.0f } - c.m_tan * ( len - 0.05f ) - c.m_out * 0.2f,
                          c.m_p + c.m_out * 0.12f + Vector3{ 0.0f, top + 0.1f, 0.0f } + c.m_tan * ( len - 0.05f ) - c.m_out * 0.2f,
                          c.m_p + c.m_out * 0.12f + Vector3{ 0.0f, top + 0.1f, 0.0f } + c.m_tan * ( len - 0.05f ) + c.m_out * 0.2f,
                          c.m_p + c.m_out * 0.12f + Vector3{ 0.0f, top + 0.1f, 0.0f } - c.m_tan * ( len - 0.05f ) + c.m_out * 0.2f,
                          { 0.0f, 1.0f, 0.0f }, timber );
        }
        // The people: along the tier by arc length, a seat's width apart, never in an aisle or a gap.
        const float perim = 2.0f * Pi * 0.5f * ( FieldX + FieldZ + 5.0f + 2.0f * TierDepth * static_cast<float>( r ) );
        const int   n = static_cast<int>( perim / seatSpacing );
        for ( int i = 0; i < n; ++i )
        {
            const float a = 2.0f * Pi * ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( n );
            const int   s = static_cast<int>( a / ( 2.0f * Pi ) * static_cast<float>( segs ) );
            if ( gap( a ) || aisle( s ) || aisle( s + 1 ) ) continue;
            if ( rng.uniform() > ( q >= 2 ? 0.9f : 0.85f ) ) continue;
            const RingS c = ring( r, a, 0.1f );
            const Vector3 feet = { c.m_p.x, top + 0.1f, c.m_p.z };
            addSpectator( m_spectators, feet, { 0.0f, top - 0.5f, 0.0f }, rng );
        }
    }
    const float topH = TierRise * static_cast<float>( tiers );
    // The back wall of the stands, a steel fascia with the lit trim on its top, and banners on the timber under the first
    // row; posts under the seats show in the aisles.
    for ( int s = 0; s < segs; ++s )
    {
        const float a0 = 2.0f * Pi * static_cast<float>( s ) / static_cast<float>( segs );
        const float a1 = 2.0f * Pi * static_cast<float>( s + 1 ) / static_cast<float>( segs );
        const float am = 0.5f * ( a0 + a1 );
        if ( gap( am ) ) continue;
        const RingS c = ring( tiers - 1, am, 0.62f ), p0 = ring( tiers - 1, a0, 0.62f ), p1 = ring( tiers - 1, a1, 0.62f );
        const float len = 0.5f * Vector3Distance( p0.m_p, p1.m_p ) + 0.02f;
        props.box( c.m_p + Vector3{ 0.0f, topH * 0.5f + 0.5f, 0.0f }, c.m_tan * len, { 0, topH * 0.5f + 0.9f, 0 }, c.m_out * 0.1f, steel );
        // The trim: a strip of light along the top, in the festive colours (coloured sections, each a few segments).
        static const Color glow[4] = { { 255, 214, 120, 255 }, { 255, 90, 80, 255 }, { 255, 238, 200, 255 }, { 110, 170, 255, 255 } };
        const Color        g = glow[( s / 5 ) % 4];
        trim.box( c.m_p + Vector3{ 0.0f, topH + 1.45f, 0.0f } - c.m_out * 0.04f, c.m_tan * len, { 0, 0.06f, 0 }, c.m_out * 0.05f, g );
        if ( s % 4 == 0 ) m_halos.push_back( { c.m_p + Vector3{ 0.0f, topH + 1.5f, 0.0f } - c.m_out * 0.3f, 2.6f, g } );
        // A rail on the top row.
        if ( q >= 1 )
        {
            const RingS e = ring( tiers - 1, am, 0.45f );
            props.tube( e.m_p + Vector3{ 0.0f, topH + 1.05f, 0.0f } - e.m_tan * len, e.m_p + Vector3{ 0.0f, topH + 1.05f, 0.0f } + e.m_tan * len, 0.03f, 4, steel );
        }
    }
    // Rails at the first row's front and at the cross-aisle between the lower and the upper stand, with posts.
    if ( q >= 1 )
        for ( int level : { 0, tiers / 2 } )
            for ( int s = 0; s < segs; ++s )
            {
                const float a0 = 2.0f * Pi * static_cast<float>( s ) / static_cast<float>( segs );
                const float a1 = 2.0f * Pi * static_cast<float>( s + 1 ) / static_cast<float>( segs );
                const float am = 0.5f * ( a0 + a1 );
                if ( gap( am ) || aisle( s ) ) continue;
                const RingS p0 = ring( level, a0, -0.42f ), p1 = ring( level, a1, -0.42f );
                const float h = TierRise * static_cast<float>( level + 1 ) + 1.0f;
                props.tube( p0.m_p + Vector3{ 0, h, 0 }, p1.m_p + Vector3{ 0, h, 0 }, 0.03f, 4, steel );
                if ( s % 3 == 0 ) props.tube( p0.m_p + Vector3{ 0, h - 0.9f, 0 }, p0.m_p + Vector3{ 0, h, 0 }, 0.025f, 4, steel );
            }
    // The banners on the first row's front (one every four metres), sponsors' boards on the field's edge (the games' own
    // banner and fictional sponsors, as the other venues carry them).
    {
        const int    bn = 30;
        const int    kinds[5] = { B_GAMES, B_SKIS, B_GAMES, B_WATER, B_RADIO };
        int          placed = 0;
        for ( int k = 0; k < bn; ++k )
        {
            const float a0 = 2.0f * Pi * static_cast<float>( k ) / static_cast<float>( bn );
            const float a1 = 2.0f * Pi * ( static_cast<float>( k ) + 0.94f ) / static_cast<float>( bn );
            if ( gap( 0.5f * ( a0 + a1 ) ) || gap( a0 ) || gap( a1 ) ) continue;
            const RingS p0 = ring( 0, a0, -0.52f ), p1 = ring( 0, a1, -0.52f );
            // Seen from the field the angles run the other way: the left end is the larger angle.
            addSign( signs, p1.m_p + Vector3{ 0, 0.04f, 0 }, p0.m_p + Vector3{ 0, 0.04f, 0 }, { 0, TierRise - 0.06f, 0 },
                     signCell( SignE::BANNER, kinds[placed % 5] ) );
            ++placed;
        }
        const int boards = 52;
        for ( int k = 0; k < boards; ++k )
        {
            const float a0 = 2.0f * Pi * static_cast<float>( k ) / static_cast<float>( boards );
            const float a1 = 2.0f * Pi * ( static_cast<float>( k ) + 0.92f ) / static_cast<float>( boards );
            if ( gap( 0.5f * ( a0 + a1 ) ) || gap( a0 ) || gap( a1 ) ) continue;
            const float ex = FieldX + 1.15f, ez = FieldZ + 1.15f;
            const Vector3 b0 = { std::sin( a0 ) * ex, 0.0f, std::cos( a0 ) * ez }, b1 = { std::sin( a1 ) * ex, 0.0f, std::cos( a1 ) * ez };
            addSign( signs, b1, b0, { 0, 0.5f, 0 }, signCell( SignE::SPONSOR, venueSponsor( 77u + m_c.m_seed, k ) ) );
        }
    }
    // --- the flame's tower: a steel lattice on a timber stage, stairs up to the platform, a gold cauldron on a column,
    //     two slender masts either side of it carrying strips of light ----------------------------------------------
    {
        const float zc = TowerZ - 0.5f;   // the platform's middle
        // The stage: a low timber deck under the whole tower, and the steps up to the stairs.
        props.box( { 0.0f, 0.12f, zc - 0.4f }, { 5.0f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 3.6f }, timber );
        // Stairs: ten treads on two steel stringers, a rail each side.
        const float x0 = 1.15f;
        for ( int k = 0; k < 10; ++k )
        {
            const float y = TowerTop * 0.45f * static_cast<float>( k ) / 4.4f + 0.02f;
            const float z = -11.9f - 0.45f * static_cast<float>( k );
            props.box( { 0.0f, y - 0.03f, z }, { x0, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.24f }, k % 2 ? timber : timberDark );
            // Posts under the treads on every second step.
            if ( k % 2 == 0 )
                for ( float sx : { -1.0f, 1.0f } )
                    props.tube( { sx * x0, 0.0f, z }, { sx * x0, y - 0.05f, z }, 0.04f, 4, steel );
        }
        for ( float sx : { -1.0f, 1.0f } )
        {
            const Vector3 lo = { sx * ( x0 + 0.04f ), 0.0f, -11.9f }, hi = { sx * ( x0 + 0.04f ), TowerTop * 0.45f * 9.0f / 4.4f, -11.9f - 0.45f * 9.0f };
            props.tube( lo, hi, 0.05f, 4, steel );
            props.tube( lo + Vector3{ 0, 1.0f, 0 }, hi + Vector3{ 0, 1.0f, 0 }, 0.03f, 4, steel );
            props.tube( lo + Vector3{ 0, 1.0f, 0 }, lo, 0.03f, 4, steel );
        }
        // The platform: a deck with a rail round it.
        const float deckY = TowerTop;
        props.box( { 0.0f, deckY - 0.1f, zc }, { 1.8f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 1.6f }, timber );
        for ( float sz : { -1.0f, 1.0f } ) props.tube( { -1.8f, deckY + 1.0f, zc + sz * 1.6f }, { 1.8f, deckY + 1.0f, zc + sz * 1.6f }, 0.03f, 4, steel );
        for ( float sx : { -1.0f, 1.0f } ) props.tube( { sx * 1.8f, deckY + 1.0f, zc - 1.6f }, { sx * 1.8f, deckY + 1.0f, zc + 1.6f }, 0.03f, 4, steel );
        // The legs: four steel legs from the deck's corners, splayed to the stage, braced in four levels with crosses.
        const float lx = 1.6f, lz = 1.4f, bx = 2.5f, bz = 2.1f;
        auto leg = [&]( float sx, float sz, float t )
        {
            return Vector3{ sx * lerpf( bx, lx, t ), lerpf( 0.24f, deckY - 0.2f, t ), zc + sz * lerpf( bz, lz, t ) };
        };
        for ( float sx : { -1.0f, 1.0f } )
            for ( float sz : { -1.0f, 1.0f } ) props.tube( leg( sx, sz, 0.0f ), leg( sx, sz, 1.0f ), 0.08f, 6, steel );
        const int levels = 4;
        for ( int l = 0; l <= levels; ++l )
        {
            const float t = static_cast<float>( l ) / static_cast<float>( levels );
            const Vector3 c[4] = { leg( -1, -1, t ), leg( 1, -1, t ), leg( 1, 1, t ), leg( -1, 1, t ) };
            for ( int k = 0; k < 4; ++k ) props.tube( c[k], c[( k + 1 ) % 4], 0.04f, 4, steel );
            if ( l < levels )
            {
                const float   t1 = static_cast<float>( l + 1 ) / static_cast<float>( levels );
                const Vector3 d[4] = { leg( -1, -1, t1 ), leg( 1, -1, t1 ), leg( 1, 1, t1 ), leg( -1, 1, t1 ) };
                for ( int k = 0; k < 4; ++k )
                {
                    // An X in each face.
                    props.tube( c[k], d[( k + 1 ) % 4], 0.025f, 4, steel );
                    props.tube( c[( k + 1 ) % 4], d[k], 0.025f, 4, steel );
                }
            }
            // The lights along the legs (one on each corner at every level).
            for ( int k = 0; k < 4; ++k )
            {
                lamps.cube( c[k] + Vector3{ 0, 0.1f, 0 }, { 0.14f, 0.14f, 0.14f }, { 255, 226, 150, 255 } );
                m_halos.push_back( { c[k] + Vector3{ 0, 0.1f, 0 }, 1.5f, { 255, 214, 130, 255 } } );
            }
        }
        // The column and the cauldron: a white column, a gold goblet on it, a ring of lights under its rim, and a crown of
        // six gold fins round the flame.
        const Vector3 cb = { 0.0f, deckY, TowerZ - 0.4f };
        props.tube( cb, cb + Vector3{ 0, 1.5f, 0 }, 0.2f, 12, { 236, 238, 244, 255 } );
        props.frustum( cb + Vector3{ 0, 1.3f, 0 }, 0.75f, 0.28f, 1.15f, 20, { 226, 176, 60, 255 }, { 240, 200, 90, 255 }, false );
        for ( int k = 0; k < 20; ++k )
        {
            const float a = 2.0f * Pi * static_cast<float>( k ) / 20.0f, b = 2.0f * Pi * static_cast<float>( k + 1 ) / 20.0f;
            props.tube( cb + Vector3{ std::sin( a ) * 1.17f, 2.04f, std::cos( a ) * 1.17f }, cb + Vector3{ std::sin( b ) * 1.17f, 2.04f, std::cos( b ) * 1.17f },
                        0.05f, 4, { 244, 214, 110, 255 } );
            if ( k % 2 == 0 )
            {
                lamps.cube( cb + Vector3{ std::sin( a ) * 0.95f, 1.55f, std::cos( a ) * 0.95f }, { 0.1f, 0.1f, 0.1f }, { 255, 236, 180, 255 } );
                const float f = a + 0.15f;
                props.tube( cb + Vector3{ std::sin( f ) * 0.3f, 1.4f, std::cos( f ) * 0.3f },
                            cb + Vector3{ std::sin( f ) * 1.45f, 2.9f, std::cos( f ) * 1.45f }, 0.035f, 4, { 232, 190, 80, 255 } );
            }
        }
        // The two masts behind: slender, leaning apart like open arms, 13 m, with a strip of light up each and a point.
        for ( float sx : { -1.0f, 1.0f } )
        {
            const Vector3 lo = { sx * 1.5f, deckY - 0.1f, zc - 1.7f }, hi = { sx * 3.4f, 13.5f, zc - 2.6f };
            props.tube( lo, hi, 0.1f, 6, { 226, 230, 238, 255 } );
            props.tube( hi, hi + Vector3{ sx * 0.1f, 1.4f, 0 }, 0.03f, 4, steel );
            for ( int k = 1; k < 13; ++k )
            {
                const float t = static_cast<float>( k ) / 13.0f;
                const Vector3 p = lo + ( hi - lo ) * t + Vector3{ 0.0f, 0.0f, 0.13f };
                lamps.cube( p, { 0.12f, 0.12f, 0.1f }, k % 3 == 0 ? Color{ 255, 120, 90, 255 } : Color{ 255, 238, 190, 255 } );
                if ( k % 2 == 0 ) m_halos.push_back( { p + Vector3{ 0, 0, 0.1f }, 1.4f, k % 3 == 0 ? Color{ 255, 120, 90, 255 } : Color{ 255, 232, 170, 255 } } );
            }
        }
    }
    // --- floodlight masts, beyond the stands: a bank of lamps on a steel mast -----------------------------------------
    m_beams.clear();
    for ( int k = 0; k < 8; ++k )
    {
        const float a = 2.0f * Pi * ( static_cast<float>( k ) + 0.5f ) / 8.0f;
        if ( gap( a ) ) continue;
        const float   x = std::sin( a ) * ( FieldX + 14.5f ), z = std::cos( a ) * ( FieldZ + 14.5f );
        const float   h = 21.0f, base = ceremonyGroundAt( x, z ) - 0.3f;
        const Vector3 in = Vector3Normalize( Vector3{ -x, 0.0f, -z } );
        const Vector3 side = { in.z, 0.0f, -in.x };
        props.frustum( { x, base, z }, h, 0.38f, 0.2f, 8, { 112, 118, 130, 255 }, { 120, 126, 136, 255 } );
        const Vector3 head = { x, base + h, z };
        // The bank: a frame with three rows of three lamps.
        props.box( head + in * 0.15f, side * 1.5f, { 0, 1.0f, 0 }, in * 0.06f, { 90, 96, 108, 255 } );
        for ( int rr = -1; rr <= 1; ++rr )
            for ( int cc = -1; cc <= 1; ++cc )
                lamps.box( head + in * 0.3f + side * ( 1.0f * static_cast<float>( cc ) ) + Vector3{ 0, 0.65f * static_cast<float>( rr ), 0 }, side * 0.4f, { 0, 0.26f, 0 },
                           in * 0.05f, { 255, 246, 220, 255 } );
        m_halos.push_back( { head + in * 0.5f, 7.5f, { 255, 244, 214, 255 } } );
        m_beams.push_back( { head + in * 0.3f, { x * 0.15f, 0.6f, z * 0.15f }, 8.0f } );
    }
    // Flag poles round the rim of the stands with the nations' flags, and strings of pennants between them.
    {
        const int poles = 28;
        std::vector<Vector3> tops;
        for ( int k = 0; k < poles; ++k )
        {
            const float a = 2.0f * Pi * ( static_cast<float>( k ) + 0.5f ) / static_cast<float>( poles );
            if ( gap( a ) ) { tops.push_back( { 0, -1000.0f, 0 } ); continue; }
            const RingS c = ring( tiers - 1, a, 0.9f );
            const Vector3 foot = { c.m_p.x, topH + 1.4f, c.m_p.z }, top = foot + Vector3{ 0, 5.2f, 0 };
            props.tube( foot, top, 0.04f, 5, { 214, 216, 222, 255 } );
            props.cube( top + Vector3{ 0, 0.05f, 0 }, { 0.1f, 0.1f, 0.1f }, { 232, 190, 70, 255 } );
            tops.push_back( top );
            const std::string &code = m_c.m_nations.empty() ? std::string( "GER" ) : m_c.m_nations[static_cast<size_t>( k ) % m_c.m_nations.size()];
            addFlag( signs, top - Vector3{ 0, 0.1f, 0 }, c.m_tan * -1.0f, 1.8f, code, static_cast<float>( k ) * 0.9f );
        }
        if ( q >= 1 )
        {
            static const Color flagCols[5] = { { 226, 60, 56, 255 }, { 244, 196, 60, 255 }, { 54, 108, 204, 255 }, { 240, 244, 250, 255 }, { 54, 164, 110, 255 } };
            for ( int k = 0; k < poles; ++k )
            {
                const Vector3 a = tops[static_cast<size_t>( k )], b = tops[static_cast<size_t>( ( k + 1 ) % poles )];
                if ( a.y < -500.0f || b.y < -500.0f ) continue;
                const Vector3 d = b - a;
                const Vector3 side = Vector3Normalize( { -d.z, 0.0f, d.x } );
                const int     flags = 9;
                for ( int i = 0; i < flags; ++i )
                {
                    const float t = ( static_cast<float>( i ) + 0.5f ) / static_cast<float>( flags );
                    const float sag = 0.9f * 4.0f * t * ( 1.0f - t );
                    const Vector3 p = a + d * t - Vector3{ 0, sag, 0 };
                    const Vector3 along = Vector3Normalize( d ) * 0.17f;
                    const Color   cc = flagCols[( k * 3 + i ) % 5];
                    // A pennant hangs from the string: a triangle, seen from both sides.
                    trim.triangle( p - along, p + along, p - Vector3{ 0, 0.55f, 0 }, cc );
                    trim.triangle( p + along, p - along, p - Vector3{ 0, 0.55f, 0 }, cc );
                }
            }
        }
    }
    // The forest round the stadium.
    for ( int i = 0; i < 900; ++i )
    {
        const float a = rng.range( 0.0f, 2.0f * Pi ), r = rng.range( 50.0f, 190.0f );
        const float x = std::sin( a ) * r, z = std::cos( a ) * r;
        if ( fbm( x * 0.02f + 4.0f, z * 0.02f ) < 0.40f ) continue;
        addTree( trees, { x, ceremonyGroundAt( x, z ) - 0.3f, z }, rng.range( 8.0f, 19.0f ), rng );
    }
    // --- the field: the parade's ribbon and where the nations stand, the torch's way, the emblem in the middle --------
    buildField( field, signs );
    m_props = props.build();
    m_seats = seats.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_trim = trim.build();
    m_signs = signs.build();
    m_floor = field.build();
    m_cap = GenMeshSphere( 1.0f, 10, 14 );
}

void Opening::buildField( MeshBuilder &mb, MeshBuilder &signs )
{
    const float          y = 0.035f;
    const Color          ribbon = { 66, 118, 188, 255 }, edge = { 236, 190, 70, 255 }, white = { 244, 246, 250, 255 }, torch = { 232, 120, 50, 255 };
    // A flat quad facing up.
    auto flat = [&]( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col )
    {
        if ( Vector3CrossProduct( b - a, c - a ).y < 0.0f ) mb.quad( a, d, c, b, col );
        else
            mb.quad( a, b, c, d, col );
    };
    // A band along a polyline (rounded by two rounds of corner cutting).
    auto smooth = []( std::vector<Vector2> p )
    {
        for ( int round = 0; round < 3; ++round )
        {
            std::vector<Vector2> n;
            n.push_back( p.front() );
            for ( size_t i = 0; i + 1 < p.size(); ++i )
            {
                n.push_back( p[i] * 0.75f + p[i + 1] * 0.25f );
                n.push_back( p[i] * 0.25f + p[i + 1] * 0.75f );
            }
            n.push_back( p.back() );
            p = n;
        }
        return p;
    };
    auto band = [&]( const std::vector<Vector2> &p, float half, Color col, float lift, float dash, float gapLen )
    {
        float run = 0.0f;
        bool  on = true;
        for ( size_t i = 0; i + 1 < p.size(); ++i )
        {
            const Vector2 d = p[i + 1] - p[i];
            const float   l = Vector2Length( d );
            if ( l < 1e-4f ) continue;
            const Vector2 dir = d / l, nrm = { -dir.y, dir.x };
            if ( dash > 0.0f )
            {
                run += l;
                if ( on && run > dash ) { on = false; run = 0.0f; }
                else if ( !on && run > gapLen ) { on = true; run = 0.0f; }
                if ( !on ) continue;
            }
            const Vector2 a = p[i] - dir * 0.02f, b = p[i + 1] + dir * 0.02f;
            flat( { a.x + nrm.x * half, y + lift, a.y + nrm.y * half }, { b.x + nrm.x * half, y + lift, b.y + nrm.y * half },
                  { b.x - nrm.x * half, y + lift, b.y - nrm.y * half }, { a.x - nrm.x * half, y + lift, a.y - nrm.y * half }, col );
        }
    };
    const int n = static_cast<int>( m_c.m_nations.size() );
    // The parade's way: in at the gate, along the front of the field, a short spur to each nation's place.
    std::vector<Vector2> way = { { -30.0f, 4.0f }, { -24.0f, 4.6f }, { -17.0f, 8.0f }, { -8.0f, 8.5f } };
    if ( n > 0 ) way.push_back( { slotOf( 0, n ).x + 1.0f, 8.5f } );
    const std::vector<Vector2> main = smooth( way );
    band( main, 1.55f, ribbon, 0.0f, 0.0f, 0.0f );
    // The edges: a gold line each side, a white dashed line down the middle.
    for ( float side : { -1.0f, 1.0f } )
    {
        std::vector<Vector2> e = main;
        for ( size_t i = 0; i < e.size(); ++i )
        {
            const Vector2 d = main[std::min( i + 1, main.size() - 1 )] - main[i > 0 ? i - 1 : 0];
            const Vector2 nrm = Vector2Normalize( { -d.y, d.x } );
            e[i] = main[i] + nrm * ( side * 1.55f );
        }
        band( e, 0.07f, edge, 0.004f, 0.0f, 0.0f );
    }
    band( main, 0.05f, white, 0.004f, 0.9f, 0.9f );
    // A spur and a plate for every nation: a ribbon from the main way up to its place, the plate carrying its flag.
    for ( int a = 0; a < n; ++a )
    {
        const Vector2 slot = slotOf( a, n );
        std::vector<Vector2> spur = { { slot.x, 8.5f }, { slot.x, 7.0f }, { slot.x, slot.y + 2.6f } };
        band( spur, 0.8f, ribbon, 0.002f, 0.0f, 0.0f );
        for ( float side : { -1.0f, 1.0f } )
        {
            std::vector<Vector2> e = { { slot.x + side * 0.8f, 7.6f }, { slot.x + side * 0.8f, slot.y + 2.6f } };
            band( e, 0.05f, edge, 0.005f, 0.0f, 0.0f );
        }
        // The place: a white plate with the nation's flag (a floor sign) and a gold frame.
        const float px = slot.x, pz = slot.y + 1.2f;
        flat( { px - 1.9f, y + 0.008f, pz - 1.35f }, { px + 1.9f, y + 0.008f, pz - 1.35f }, { px + 1.9f, y + 0.008f, pz + 1.55f }, { px - 1.9f, y + 0.008f, pz + 1.55f }, { 232, 238, 248, 255 } );
        for ( float sz : { -1.0f, 1.0f } )
            band( { { px - 1.9f, pz + sz * 1.45f }, { px + 1.9f, pz + sz * 1.45f } }, 0.05f, edge, 0.012f, 0.0f, 0.0f );
        // The nation's flag lies on the ribbon in front of the place, upright for the cameras in front.
        const float fy = y + 0.02f, fz = slot.y + 3.9f;
        addSign( signs, { px - 0.75f, fy, fz }, { px + 0.75f, fy, fz }, { 0.0f, 0.0f, -1.0f }, flagCell( m_c.m_nations[static_cast<size_t>( a )] ) );
    }
    // The torch's way: a dashed orange line from the gate behind the lines to the foot of the stairs, a plate at the stairs.
    {
        std::vector<Vector2> t = { { -30.0f, 4.5f }, { -27.0f, 5.0f }, { -19.0f, -5.0f }, { -4.0f, -9.5f }, { 0.0f, -11.4f } };
        band( smooth( t ), 0.28f, torch, 0.003f, 0.8f, 0.5f );
        flat( { -2.4f, y + 0.006f, -10.4f }, { 2.4f, y + 0.006f, -10.4f }, { 2.4f, y + 0.006f, -12.2f }, { -2.4f, y + 0.006f, -12.2f }, torch );
        flat( { -2.2f, y + 0.012f, -10.6f }, { 2.2f, y + 0.012f, -10.6f }, { 2.2f, y + 0.012f, -12.0f }, { -2.2f, y + 0.012f, -12.0f }, { 244, 232, 210, 255 } );
    }
    // The field's edge: a dark line along the oval, the emblem in the middle (a snowflake of six arms, a gold hub).
    {
        std::vector<Vector2> oval;
        for ( int k = 0; k <= 96; ++k )
        {
            const float a = 2.0f * Pi * static_cast<float>( k ) / 96.0f;
            oval.push_back( { std::sin( a ) * ( FieldX + 0.5f ), std::cos( a ) * ( FieldZ + 0.5f ) } );
        }
        band( oval, 0.18f, { 70, 98, 150, 255 }, 0.0f, 0.0f, 0.0f );
        band( oval, 0.04f, edge, 0.004f, 0.0f, 0.0f );
        const Vector2 centre = { 0.0f, -3.0f };
        for ( int arm = 0; arm < 6; ++arm )
        {
            const float   a = Pi / 3.0f * static_cast<float>( arm ) + 0.2f;
            const Vector2 dir = { std::sin( a ), std::cos( a ) }, nrm = { dir.y, -dir.x };
            band( { centre, centre + dir * 6.0f }, 0.35f, ribbon, 0.0f, 0.0f, 0.0f );
            for ( float t : { 2.4f, 3.8f, 5.0f } )
            {
                const float s = 1.9f - 0.28f * t;
                band( { centre + dir * t, centre + dir * ( t + s * 0.9f ) + nrm * s }, 0.14f, ribbon, 0.001f, 0.0f, 0.0f );
                band( { centre + dir * t, centre + dir * ( t + s * 0.9f ) - nrm * s }, 0.14f, ribbon, 0.001f, 0.0f, 0.0f );
            }
            band( { centre + dir * 6.0f, centre + dir * 6.6f }, 0.34f, edge, 0.002f, 0.0f, 0.0f );
        }
        // The hub: a gold disc of twelve wedges.
        for ( int k = 0; k < 12; ++k )
        {
            const float a0 = 2.0f * Pi * static_cast<float>( k ) / 12.0f, a1 = 2.0f * Pi * static_cast<float>( k + 1 ) / 12.0f;
            const Vector3 c = { centre.x, y + 0.01f, centre.y };
            flat( c, c + Vector3{ std::sin( a0 ) * 1.0f, 0, std::cos( a0 ) * 1.0f }, c + Vector3{ std::sin( 0.5f * ( a0 + a1 ) ) * 1.0f, 0, std::cos( 0.5f * ( a0 + a1 ) ) * 1.0f },
                  c + Vector3{ std::sin( a1 ) * 1.0f, 0, std::cos( a1 ) * 1.0f }, k % 2 ? edge : Color{ 250, 214, 120, 255 } );
        }
    }
}

void Opening::buildTextures()
{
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
                ImageDrawPixel( &image, x, y, { 255, 255, 255, static_cast<unsigned char>( clampf( core + 0.7f * rays, 0.0f, 1.0f ) * 255.0f ) } );
            }
        m_glint = LoadTextureFromImage( image );
        UnloadImage( image );
        SetTextureFilter( m_glint, TEXTURE_FILTER_BILINEAR );
    }
    // A soft glow for the flame.
    {
        Image image = GenImageColor( 64, 64, BLANK );
        for ( int y = 0; y < 64; ++y )
            for ( int x = 0; x < 64; ++x )
            {
                const float dx = ( x + 0.5f ) / 32.0f - 1.0f, dy = ( y + 0.5f ) / 32.0f - 1.0f;
                const float a = clampf( 1.0f - std::sqrt( dx * dx + dy * dy ), 0.0f, 1.0f );
                ImageDrawPixel( &image, x, y, { 255, 255, 255, static_cast<unsigned char>( a * a * 255.0f ) } );
            }
        m_blob = LoadTextureFromImage( image );
        UnloadImage( image );
        SetTextureFilter( m_blob, TEXTURE_FILTER_BILINEAR );
    }
}

void Opening::place( WalkerS &w, float t ) const
{
    const int n = static_cast<int>( m_c.m_nations.size() );
    if ( w.m_torch )
    {
        // The runner: along his way, then up the steps (to the platform), then still.
        const PathS   path = torchPath();
        const float   d = ( t - TorchStart ) * TorchSpeed;
        if ( t < TorchStart )
        {
            w.m_at = { path.m_p.front().x, 0.0f, path.m_p.front().y };
            w.m_moving = false;
            w.m_yaw = Pi * 0.5f;
            return;
        }
        if ( d < path.length() )
        {
            Vector2       dir{ 1.0f, 0.0f };
            const Vector2 p = path.at( d, dir );
            w.m_at = { p.x, 0.0f, p.y };
            w.m_yaw = std::atan2( dir.x, dir.y );
            w.m_moving = true;
            return;
        }
        // On the steps: 11 steps from z = -11.9 to -16.4 (the platform), at a climber's pace.
        const float u = clampf( ( d - path.length() ) / 4.6f, 0.0f, 1.0f );
        const float z = lerpf( -11.4f, -16.3f, u );
        w.m_at = { 0.0f, TowerTop * clampf( ( -( z + 11.9f ) ) / 4.4f, 0.0f, 1.0f ), z };
        w.m_yaw = Pi;
        w.m_moving = u < 1.0f;
        return;
    }
    const PathS path = parade( w.m_nation, n );
    const float d = ( t - ParadeStart - ParadeGap * static_cast<float>( w.m_nation ) ) * WalkSpeed;
    Vector2     dir{ 1.0f, 0.0f };
    const Vector2 slot = slotOf( w.m_nation, n );
    const Vector2 off = rowOffset( w.m_slot );
    if ( d < 0.0f )
    {
        // Not in yet: beyond the gate, out of sight (the row behind the bearer by a stride or two).
        w.m_at = { -27.0f - 3.0f - 1.1f * static_cast<float>( w.m_slot ), 0.0f, 5.0f };
        w.m_moving = false;
        w.m_yaw = Pi * 0.5f;
        return;
    }
    // The bearer is on the path; the two behind him follow a little back on it, spread to his sides.
    const float back = w.m_slot == 0 ? 0.0f : 1.3f;
    const float len = path.length();
    if ( d - back < len )
    {
        const Vector2 p = path.at( d - back, dir );
        const Vector2 side = { dir.y, -dir.x };
        const float   spread = w.m_slot == 0 ? 0.0f : ( w.m_slot == 1 ? -0.65f : 0.65f );
        w.m_at = { p.x + side.x * spread, 0.0f, p.y + side.y * spread };
        w.m_yaw = std::atan2( dir.x, dir.y );
        w.m_moving = true;
        return;
    }
    // In place, facing the tower (the way's last stretch already ran towards it).
    w.m_at = { slot.x + off.x, 0.0f, slot.y + off.y };
    w.m_yaw = Pi;
    w.m_moving = false;
}

void Opening::pose( const Figure &figure, WalkerS &w, float dt )
{
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> p;
    const SkinModel                           &m = figure.body( w.m_body );
    const bool                                 run = w.m_torch && w.m_moving;
    w.m_gait += dt * ( w.m_moving ? ( run ? 1.7f : WalkSpeed / 1.4f ) : 1.0f );
    SkinState s;
    s.m_clip = w.m_moving ? figure.clip( w.m_body, run ? "Jog_Fwd_Loop" : "Walk_Loop" ) : figure.idleClip( w.m_body );
    if ( s.m_clip < 0 ) s.m_clip = figure.idleClip( w.m_body );
    s.m_prev = -1;
    s.m_time = w.m_gait;
    m.posed( s, p );
    // The flag bearer holds his pole in the right hand, the torch runner the torch; the arm goes up for it.
    const bool lift = w.m_torch || w.m_slot == 0;
    const int  upper = m.bone( "upperarm_r" ), lower = m.bone( "lowerarm_r" ), hand = m.bone( "hand_r" ), clavicle = m.bone( "clavicle_r" );
    if ( lift && upper >= 0 && lower >= 0 && hand >= 0 && clavicle >= 0 )
    {
        const float up = w.m_torch ? 1.0f : 0.55f;
        m.turn( p, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, -22.0f * DegToRad * up ), p[clavicle].translation );
        const Vector3 to = p[upper].translation + Vector3{ -0.20f, w.m_torch ? 0.55f : 0.30f, 0.12f };
        m.reach( p, upper, lower, hand, Vector3Lerp( p[hand].translation, to, up ), { -1.0f, 0.0f, -0.5f } );
    }
    if ( hand >= 0 ) w.m_hand = p[hand].translation;
    // Those who carry nothing wave to the stands with one arm (a clip of the motion library over the walk), the
    // second of a nation with the right, the third with the left, each on a time of their own.
    if ( !lift )
    {
        const int wave = m.clip( "Wave_Crowd" );
        if ( wave >= 0 )
        {
            static thread_local std::vector<Transform> q;
            const float length = m.length( wave );
            m.sample( wave, std::fmod( w.m_gait * 0.8f + static_cast<float>( w.m_nation ) * 1.3f + static_cast<float>( w.m_slot ) * 0.9f, length ), q );
            const bool left = w.m_slot == 2;
            if ( left ) m.mirror( q );
            m.layerLimb( p, q, m.bone( left ? "clavicle_l" : "clavicle_r" ), 1.0f );
        }
    }
    // The motion layer (not for those still behind the gate): it eases the step from walking into standing, the
    // hand keeps the flag's pole or the torch.
    {
        MotionCueS cue;
        cue.m_world = MatrixMultiply( MatrixRotateY( w.m_yaw ), MatrixTranslate( w.m_at.x, w.m_at.y, w.m_at.z ) );
        cue.m_clock = m_time;
        cue.m_hands[1] = lift ? 1.0f : 0.0f;
        cue.m_detail = w.m_at.x < -28.0f ? 0 : 2;
        w.m_motion.apply( m, p, cue );
    }
    m.skin( p, w.m_bones );
    applyBuild( m, w.m_bones, w.m_outfit.m_looks );
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( p[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    c = p[head].translation + Vector3RotateByQuaternion( { 0.0f, 0.175f, -0.015f }, turn );
    w.m_hatAt = MatrixMultiply( MatrixScale( 0.098f, 0.075f, 0.112f ), MatrixTranslate( c.x, c.y, c.z ) );
}

void Opening::updateCamera()
{
    updateShot();
    // The camera stays inside the field (the stands lie beyond it), where the shot is a ground-level one.
    if ( m_time < FlightAt && m_time > 5.0f && m_time < 36.0f && m_cam.position.y < 6.0f )
    {
        const float k = std::hypot( m_cam.position.x / ( FieldX - 1.0f ), m_cam.position.z / ( FieldZ - 1.0f ) );
        if ( k > 1.0f )
        {
            m_cam.position.x /= k;
            m_cam.position.z /= k;
        }
    }
}

void Opening::updateShot()
{
    const float t = m_time;
    const int   n = static_cast<int>( m_c.m_nations.size() );
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.projection = CAMERA_PERSPECTIVE;
    // The bearer of the nation that has come in last, the head of the column.
    int newest = 0;
    for ( int a = 0; a < n; ++a )
        if ( t >= ParadeStart + ParadeGap * static_cast<float>( a ) ) newest = a;
    Vector3 head = m_walkers.empty() ? Vector3{} : m_walkers[static_cast<size_t>( newest ) * 3].m_at;
    head.y = 1.3f;
    const WalkerS &runner = m_walkers.back();
    if ( t < 5.0f )
    {
        // From high above the gate, down into the stadium: the host's mountains behind.
        const float u = smooth01( t / 5.0f );
        m_cam.position = { lerpf( -46.0f, -22.0f, u ), lerpf( 30.0f, 7.0f, u ), lerpf( 34.0f, 17.0f, u ) };
        m_cam.target = { lerpf( 0.0f, -6.0f, u ), lerpf( 4.0f, 1.5f, u ), lerpf( -4.0f, 3.0f, u ) };
        m_cam.fovy = 46.0f;
    }
    else if ( t < 13.0f )
    {
        // Low in front of the field, the column coming towards it.
        m_cam.position = { lerpf( 8.0f, 2.0f, ( t - 5.0f ) / 8.0f ), 1.4f, 13.2f };
        m_cam.target = Vector3Lerp( m_cam.target, head, std::min( 1.0f, ( t - 5.0f ) * 0.8f ) );
        m_cam.fovy = 36.0f;
    }
    else if ( t < 21.0f )
    {
        // Beside the way, level with the faces, going along with the head of the column.
        Vector3 want = head + Vector3{ -1.5f, 0.5f, 5.5f };
        want.z = std::min( want.z, 13.2f );   // inside the field: the stands begin beyond it
        m_cam.position = Vector3Lerp( m_cam.position, want, 0.06f );
        m_cam.target = Vector3Lerp( m_cam.target, head, 0.12f );
        m_cam.fovy = 34.0f;
    }
    else if ( t < TorchStart )
    {
        // High over the field: the lines of the nations, the tower behind them.
        const float u = smooth01( ( t - 21.0f ) / ( TorchStart - 21.0f ) );
        m_cam.position = { lerpf( -8.0f, 6.0f, u ), lerpf( 20.0f, 15.0f, u ), lerpf( 34.0f, 28.0f, u ) };
        m_cam.target = { 0.0f, 0.5f, -2.0f };
        m_cam.fovy = 42.0f;
    }
    else if ( t < LitAt - 2.5f )
    {
        // Behind the runner and to the side, the tower ahead.
        const Vector3 at = runner.m_at + Vector3{ 0.0f, 1.2f, 0.0f };
        m_cam.position = Vector3Lerp( m_cam.position, at + Vector3{ 5.0f, 1.8f + 0.5f * runner.m_at.y, 7.0f }, 0.07f );
        m_cam.target = Vector3Lerp( m_cam.target, at + Vector3{ 0.0f, 0.2f, -2.0f }, 0.12f );
        m_cam.fovy = 40.0f;
    }
    else if ( t < LitAt )
    {
        // Low, from the foot of the steps, up at the runner on the platform.
        m_cam.position = { 6.0f, 1.0f, -7.0f };
        m_cam.target = { 0.0f, TowerTop + 1.3f, TowerZ - 0.4f };
        m_cam.fovy = 46.0f;
    }
    else if ( t < FlightAt )
    {
        // The flame blooms: the bowl from the field, a little to one side; the camera then tilts up to the sky, where the
        // first fireworks go off behind the tower.
        const float u = ( t - LitAt ) / ( FlightAt - LitAt );
        const float up = smooth01( ( u - 0.15f ) / 0.85f );
        m_cam.position = { lerpf( 5.0f, 2.0f, u ), lerpf( 3.2f, 4.6f, u ), lerpf( -5.0f, 2.0f, u ) };
        m_cam.target = { 0.0f, lerpf( TowerTop + 2.6f, 21.0f, up ), lerpf( TowerZ - 0.4f, -26.0f, up ) };
        m_cam.fovy = lerpf( 40.0f, 58.0f, up );
    }
    else
    {
        // The flight over the venues: up, round the stadium, the host's mountains laid out below.
        const float u = smooth01( ( t - FlightAt ) / ( Length - FlightAt ) );
        // Rising slowly in front of the stands, the stadium below, the tower and the fireworks beyond it, the host's
        // mountains behind them all.
        const float yaw = lerpf( 0.25f, 0.9f, u ), radius = lerpf( 34.0f, 48.0f, u );
        m_cam.position = { std::sin( yaw ) * radius, lerpf( 10.0f, 26.0f, u ), std::cos( yaw ) * radius };
        m_cam.target = { 0.0f, lerpf( 23.0f, 25.0f, u ), -14.0f };
        m_cam.fovy = lerpf( 54.0f, 60.0f, u );
    }
}

bool Opening::update( const InputS &in, const Figure &figure, Audio &audio, float dt )
{
    if ( !m_started )
    {
        m_started = true;
        audio.setCrowd( 0.3f, 0.6f );
        // The opening's own piece (made for it; its length is about the ceremony's) over the music the scene plays.
        commentary().openingMusic();
    }
    m_time += dt;
    for ( WalkerS &w : m_walkers )
    {
        place( w, m_time );
        pose( figure, w, dt );
    }
    updateCamera();
    m_fans.update( figure, m_time < 1.0f ? 0.6f : m_time > LitAt ? 1.0f : 0.8f, m_cam.position, dt );
    audio.setWind( 0.04f, 0.2f );
    audio.setSkis( 0.0f, 0.0f );
    audio.setCrowd( 0.3f, m_time > LitAt ? 1.0f : m_time > ParadeStart ? 0.75f : 0.5f );
    static unsigned seed = 1717u;
    Rng             rng( seed++ );
    // The flame: lit with the fanfare, it grows; its tongues are particles.
    if ( !m_lit && m_time >= LitAt )
    {
        m_lit = true;
        audio.fanfare( true );
    }
    m_flame = m_lit ? std::min( 1.0f, m_flame + dt * 0.8f ) : 0.0f;
    const Vector3 bowl = { 0.0f, TowerTop + 2.1f, TowerZ - 0.4f };
    // (Tongues by the clock, not by the frame: a hidden window runs at any rate.)
    m_flameAcc = m_flame > 0.0f ? m_flameAcc + dt * 120.0f : 0.0f;
    if ( m_flame > 0.0f )
        for ( ; m_flameAcc >= 1.0f; m_flameAcc -= 1.0f )
            m_sparks.push_back( { bowl + Vector3{ rng.range( -0.5f, 0.5f ), 0.0f, rng.range( -0.5f, 0.5f ) },
                                  { rng.range( -0.3f, 0.3f ), rng.range( 2.0f, 3.6f ) * m_flame, rng.range( -0.3f, 0.3f ) },
                                  0.8f, 0.8f, { 255, 160, 50, 255 }, 2 } );
    // The fireworks after the lighting, over the stadium and the mountains: from the fanfare on a shell every second or
    // so, in the last seconds a finale.
    {
        ShowS show;
        show.m_centre = { 0.0f, 0.0f, -14.0f };
        show.m_halfX = 28.0f;
        show.m_halfZ = 10.0f;
        show.m_low = 17.0f;
        show.m_high = 40.0f;
        show.m_size = 2.0f + 0.5f * smooth01( ( m_time - FinaleAt ) / 1.5f );
        show.m_rate = 2.0f;
        const Color pal[6] = { { 255, 80, 70, 255 }, { 255, 206, 70, 255 }, { 120, 190, 255, 255 },
                               { 250, 250, 255, 255 }, { 140, 240, 160, 255 }, { 255, 140, 220, 255 } };
        for ( int i = 0; i < 6; ++i ) show.m_palette[i] = pal[i];
        const float finale = smooth01( ( m_time - FinaleAt ) / 1.5f );
        m_show.run( show, dt, m_lit && m_time < Length - 1.2f, finale );
        m_show.update( dt );
        float strength = 0.0f;
        if ( m_show.burstHeard( &strength ) ) audio.thump( 0.12f + 0.3f * strength );
    }
    for ( SparkS &p : m_sparks ) p.m_life -= dt, p.m_pos = p.m_pos + p.m_vel * dt;
    std::erase_if( m_sparks, []( const SparkS &p ) { return p.m_life <= 0.0f; } );
    const bool skip = m_time > 1.0f && ( in.m_accept || in.m_back || in.m_pause || in.m_jump.m_action || in.m_camera );
    return !skip && m_time < Length;
}

void Opening::drawScene( Renderer &r, const Figure &figure, bool shadow )
{
    const bool night = m_light.m_night > 0.5f;
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_floor, SurfaceE::BUILT );
    r.draw( m_props, SurfaceE::BUILT );
    if ( !shadow )
    {
        // (The seats are too thin to throw a shadow worth the drawing.)
        r.draw( m_seats, SurfaceE::BUILT );
        r.draw( m_signs, SurfaceE::SIGN );
    }
    if ( night )
    {
        r.draw( m_lamps, SurfaceE::GLOW );
        r.draw( m_trim, SurfaceE::GLOW );
    }
    else
    {
        r.draw( m_lamps, SurfaceE::PLAIN, MatrixIdentity(), { 90, 92, 100, 255 } );
        r.draw( m_trim, SurfaceE::PLAIN );
    }
    m_fans.draw( r, figure );
    if ( figure.ready() )
        for ( const WalkerS &w : m_walkers )
        {
            if ( w.m_bones.empty() ) continue;
            // Not in yet (beyond the gate): not drawn.
            if ( w.m_at.x < -28.0f ) continue;
            const SkinModel &m = figure.body( w.m_body );
            const Matrix     world = heightAbout( MatrixMultiply( MatrixRotateY( w.m_yaw ), MatrixTranslate( w.m_at.x, w.m_at.y, w.m_at.z ) ),
                                                  w.m_outfit.m_looks );
            r.setSuit( w.m_outfit.m_suitA, w.m_outfit.m_suitB, w.m_outfit.m_suitC, w.m_outfit.m_layout, w.m_outfit.m_accent );
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;   // the face after the body
                const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
                if ( shadow )
                    r.drawSkinned( m.m_body.meshes[i], material, w.m_bones.data(), static_cast<int>( w.m_bones.size() ), world );
                else
                    r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, w.m_outfit.m_bib, w.m_outfit.m_nation, w.m_body == 1 ),
                                   w.m_bones.data(), static_cast<int>( w.m_bones.size() ), world );
            }
            drawFace( r, m, w.m_bones.data(), static_cast<int>( w.m_bones.size() ), world, w.m_outfit.m_looks, m_time );
            r.draw( m_cap, SurfaceE::PLAIN, MatrixMultiply( w.m_hatAt, world ), w.m_outfit.m_suitA );
        }
    if ( shadow ) return;
    drawSigns();
}

void Opening::drawSigns()
{
    rlDrawRenderBatchActive();
    const unsigned char b = static_cast<unsigned char>( 255.0f * m_bright );
    const Vector3       view = Vector3Normalize( m_cam.target - m_cam.position );
    // The flags the bearers carry: a thin pole from the hand, the nation's flag waving at its top.
    for ( const WalkerS &w : m_walkers )
    {
        if ( w.m_torch || w.m_slot != 0 || w.m_at.x < -28.0f ) continue;
        const Matrix  world = heightAbout( MatrixMultiply( MatrixRotateY( w.m_yaw ), MatrixTranslate( w.m_at.x, w.m_at.y, w.m_at.z ) ),
                                           w.m_outfit.m_looks );
        const Vector3 hand = Vector3Transform( w.m_hand, world );
        const Vector3 top = hand + Vector3{ 0.0f, 2.1f, 0.0f };
        const Vector3 side = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, view ) ) * 0.022f;
        rlBegin( RL_QUADS );
        rlColor4ub( static_cast<unsigned char>( 214 * m_bright ), static_cast<unsigned char>( 216 * m_bright ),
                    static_cast<unsigned char>( 222 * m_bright ), 255 );
        const Vector3 foot = hand - Vector3{ 0.0f, 0.5f, 0.0f };
        rlVertex3f( foot.x - side.x, foot.y, foot.z - side.z );
        rlVertex3f( foot.x + side.x, foot.y, foot.z + side.z );
        rlVertex3f( top.x + side.x, top.y, top.z + side.z );
        rlVertex3f( top.x - side.x, top.y, top.z - side.z );
        rlEnd();
        // The flag: it hangs from the pole's top, towards the carrier's right (so the broad side faces his front), waving.
        const Vector3 right = { std::cos( w.m_yaw ), 0.0f, -std::sin( w.m_yaw ) };
        constexpr int Cols = 8, Rows = 3;
        constexpr float W = 1.15f, H = 0.78f;
        rlSetTexture( flagTexture( w.m_outfit.m_nation.empty() ? "GER" : w.m_outfit.m_nation ).id );
        rlBegin( RL_QUADS );
        for ( int j = 0; j < Rows; ++j )
            for ( int i = 0; i < Cols; ++i )
            {
                const float shade = 0.84f + 0.16f * std::cos( m_time * 4.0f - ( i + 0.5f ) / Cols * 5.0f + static_cast<float>( w.m_nation ) );
                const unsigned char c = static_cast<unsigned char>( b * shade );
                rlColor4ub( c, c, c, 255 );
                const int idx[4][2] = { { i, j }, { i, j + 1 }, { i + 1, j + 1 }, { i + 1, j } };
                for ( const auto &q : idx )
                {
                    const float u = static_cast<float>( q[0] ) / Cols, v = static_cast<float>( q[1] ) / Rows;
                    const float wave = std::sin( m_time * 4.0f - u * 5.0f + static_cast<float>( w.m_nation ) ) * 0.12f * u;
                    const Vector3 fwd = { std::sin( w.m_yaw ), 0.0f, std::cos( w.m_yaw ) };
                    const Vector3 p = top - Vector3{ 0.0f, 0.05f, 0.0f } + right * ( 0.03f + u * W ) - Vector3{ 0.0f, v * H, 0.0f } + fwd * wave;
                    rlTexCoord2f( u, v );
                    rlVertex3f( p.x, p.y, p.z );
                }
            }
        rlEnd();
        rlSetTexture( 0 );
    }
    rlDrawRenderBatchActive();
    // The flame, the torch and the fireworks: additive glows and glints.
    BeginBlendMode( BLEND_ADDITIVE );
    rlDisableDepthMask();
    const WalkerS &runner = m_walkers.back();
    if ( !m_lit && m_time >= TorchStart && !runner.m_bones.empty() )
    {
        const Matrix  world = MatrixMultiply( MatrixRotateY( runner.m_yaw ), MatrixTranslate( runner.m_at.x, runner.m_at.y, runner.m_at.z ) );
        const Vector3 hand = Vector3Transform( runner.m_hand, world ) + Vector3{ 0.0f, 0.3f, 0.0f };
        const float   flick = 0.8f + 0.2f * std::sin( m_time * 23.0f );
        DrawBillboard( m_cam, m_blob, hand, 0.55f * flick, { 255, 150, 40, 255 } );
        DrawBillboard( m_cam, m_blob, hand + Vector3{ 0.0f, 0.1f, 0.0f }, 0.3f * flick, { 255, 230, 150, 255 } );
    }
    if ( m_flame > 0.0f )
    {
        const Vector3 bowl = { 0.0f, TowerTop + 2.1f, TowerZ - 0.4f };
        const float   flick = 0.9f + 0.1f * std::sin( m_time * 17.0f );
        DrawBillboard( m_cam, m_blob, bowl + Vector3{ 0.0f, 0.5f, 0.0f }, 4.2f * m_flame * flick, { 255, 120, 30, 200 } );
        DrawBillboard( m_cam, m_blob, bowl + Vector3{ 0.0f, 0.5f, 0.0f }, 2.2f * m_flame * flick, { 255, 220, 140, 255 } );
    }
    for ( const SparkS &p : m_sparks )
    {
        const float age = clampf( p.m_life / p.m_span, 0.0f, 1.0f );
        const Color c = { 255, static_cast<unsigned char>( 90 + 120 * age ), static_cast<unsigned char>( 30 + 80 * age * age ), static_cast<unsigned char>( 190.0f * age ) };
        DrawBillboard( m_cam, m_blob, p.m_pos, 0.35f + 0.9f * age * m_flame, c );
    }
    // The lamps' glows at dusk (dim) and under the floodlights (full): only those in front of the camera, and the nearer
    // ones larger on the screen by themselves.
    const float glow = clampf( m_light.m_night > 0.5f ? 1.0f : 0.35f + 0.5f * ( 1.0f - m_bright ), 0.0f, 1.0f );
    if ( glow > 0.01f )
        for ( const HaloS &h : m_halos )
        {
            if ( Vector3DotProduct( h.m_pos - m_cam.position, view ) < 1.0f ) continue;
            const float dist = Vector3Distance( h.m_pos, m_cam.position );
            const float k = clampf( 1.0f - 0.0045f * std::max( 0.0f, dist - 40.0f ), 0.25f, 1.0f );
            const float flick = 0.94f + 0.06f * std::sin( m_time * 5.0f + h.m_pos.x * 1.7f + h.m_pos.z * 0.9f );
            DrawBillboard( m_cam, m_blob, h.m_pos, h.m_size * flick, { h.m_color.r, h.m_color.g, h.m_color.b, static_cast<unsigned char>( 190.0f * glow * k ) } );
        }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
    m_show.draw( m_cam, m_glint, 1.0f );
}

void Opening::draw( Renderer &r, const Ui &ui, const Figure &figure, int quality, const std::string &hint )
{
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setLampLevel( 1.0f );
    r.setSnowExposure( 0.9f );
    const ResortS &resort = ::coldgold::resort( m_c.m_hostResort );
    r.setPanorama( resort.m_panorama, m_panoramaY, resort.m_panoramaTurn );
    r.shadowPass( { 0.0f, 1.0f, 0.0f }, 34.0f, m_light, [&]() { drawScene( r, figure, true ); } );
    r.begin( m_cam, m_light, m_time );
    r.setLampZone( -60.0f, 60.0f, 40.0f, 40.0f );
    r.setMarks( 0.0f, 0.0f, 0.0f, 0.0f );
    r.setShadow( { 0.0f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { 1.0f, 1.0f }, 0.0f );
    drawScene( r, figure, false );
    drawBeams( m_beams, m_cam, m_light, quality, 8.0f );
    r.end();
    // Every burst lights the sky a moment (a faint tinted veil, at night only).
    if ( m_light.m_night > 0.5f )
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
    const float black = std::max( 1.0f - smooth01( m_time / 0.8f ), smooth01( ( m_time - ( Length - 0.8f ) ) / 0.8f ) );
    if ( black > 0.0f )
        DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), { 0, 0, 0, static_cast<unsigned char>( 255.0f * black ) } );
}

void Opening::drawInsert( const Ui &ui, const std::string &hint ) const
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
    // The title over the first moments: the games and the host, large in the middle.
    const float title = smooth01( ( m_time - 0.8f ) / 0.7f ) * ( 1.0f - smooth01( ( m_time - 4.2f ) / 0.7f ) );
    if ( title > 0.01f )
    {
        // A dark veil under it, so that it reads on the snow too.
        DrawRectangleGradientV( 0, static_cast<int>( h * 0.22f ), static_cast<int>( w ), static_cast<int>( h * 0.30f ),
                                fade( { 6, 12, 26, 0 }, 1.0f ), fade( { 6, 12, 26, 150 }, title ) );
        DrawRectangleGradientV( 0, static_cast<int>( h * 0.42f ), static_cast<int>( w ), static_cast<int>( h * 0.12f ),
                                fade( { 6, 12, 26, 150 }, title ), fade( { 6, 12, 26, 0 }, 1.0f ) );
        ui.text( L( "Winterspiele", "Winter Games" ), w * 0.5f, h * 0.30f, 64 * s, fade( ink, title ), AlignE::CENTER );
        DrawRectangleRec( { w * 0.5f - 160 * s, h * 0.30f + 78 * s, 320 * s * title, 3 * s }, fade( accent, title ) );
        ui.text( L( "Er\xC3\xB6" "ffnungsfeier  \xC2\xB7  ", "Opening ceremony  \xC2\xB7  " ) + m_c.m_host, w * 0.5f, h * 0.30f + 92 * s, 28 * s,
                 fade( dim, title ), AlignE::CENTER );
    }
    // The lower third: the parade's nation (as it comes in), the torch, the events on the flight.
    std::string head, line;
    const int   n = static_cast<int>( m_c.m_nations.size() );
    if ( m_time >= ParadeStart && m_time < TorchStart - 1.0f )
    {
        const int a = std::clamp( static_cast<int>( ( m_time - ParadeStart ) / ParadeGap ), 0, n - 1 );
        head = L( "Einmarsch der Nationen", "Parade of nations" );
        line = nation( m_c.m_nations[a] ).m_code;
    }
    else if ( m_time >= TorchStart && m_time < LitAt + 2.0f )
    {
        head = L( "Das Feuer", "The flame" );
        line = L( "Der Fackell\xC3\xA4ufer erreicht den Turm", "The torch bearer reaches the tower" );
    }
    else if ( m_time >= FlightAt )
    {
        head = L( "Die Wettk\xC3\xA4mpfe", "The events" );
        const float u = ( m_time - FlightAt ) / ( Length - FlightAt );
        const int   k = std::clamp( static_cast<int>( u * static_cast<float>( m_c.m_venues.size() ) ), 0,
                                    std::max( 0, static_cast<int>( m_c.m_venues.size() ) - 1 ) );
        line = m_c.m_venues.empty() ? m_c.m_host : m_c.m_venues[static_cast<size_t>( k )];
    }
    if ( !head.empty() )
    {
        const float a = 1.0f;
        const float pw = std::max( ui.width( line, 26 * s ), ui.width( head, 18 * s ) ) + 70 * s, ph = 76 * s;
        const float px = 24 * s, py = h - ph - 24 * s;
        ui.panel( { px, py, pw, ph }, fade( { 10, 18, 34, 205 }, a ) );
        DrawRectangleRec( { px, py + 14 * s, 6 * s, ph - 28 * s }, fade( accent, a ) );
        ui.text( head, px + 22 * s, py + 9 * s, 17 * s, fade( accent, a ) );
        ui.text( line, px + 22 * s, py + 30 * s, 28 * s, fade( ink, a ) );
        if ( line.size() == 3 && m_time < TorchStart )
        {
            const Texture2D &flag = flagTexture( line );
            DrawTexturePro( flag, { 0, 0, static_cast<float>( flag.width ), static_cast<float>( flag.height ) },
                            { px + pw - 54 * s, py + 22 * s, 36 * s, 24 * s }, { 0, 0 }, 0.0f, WHITE );
        }
    }
    ui.text( hint, w - 28 * s, h - 46 * s, 20 * s, fade( dim, 0.8f ), AlignE::RIGHT );
}

}   // namespace coldgold
