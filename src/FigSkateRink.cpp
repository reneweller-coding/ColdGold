/**
 * @file FigSkateRink.cpp
 * @brief Figure skating's rinks: fifteen venues of the resort pool (steel arenas, old timber halls, club rinks, natural
 *        ice on a lake, a pond, a fjord), the white boards with their sponsors, the judges' table with its nine judges,
 *        the kiss and cry with its bench, flowers and backdrop, the gate, the coach; the scene's passes and the gifts
 *        thrown onto the ice after a fine programme.
 * @author Rene Weller
 */
#include "FigSkate.h"

#include "Boards.h"
#include "Lang.h"
#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Puff.h"
#include "Resort.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float HalfX = 30.0f;    ///< the rink: half its length (m)
constexpr float HalfZ = 15.0f;    ///< ... half its width
constexpr float Corner = 8.5f;    ///< ... its corners' radius
constexpr float BoardH = 1.02f;   ///< the boards' height

/**
 * @brief A point on the boards' line (a rounded rectangle), counter-clockwise from the middle of the near side.
 * @param[in]  s    metres along it
 * @param[out] out  the outward normal there
 * @param[out] tan  the direction along it
 * @return the point
 */
Vector3 boardsAt( float s, Vector3 &out, Vector3 &tan )
{
    const float sx = HalfX - Corner, sz = HalfZ - Corner, arc = 0.5f * Pi * Corner;
    const float lens[8] = { 2.0f * sx, arc, 2.0f * sz, arc, 2.0f * sx, arc, 2.0f * sz, arc };
    float       per = 0.0f;
    for ( float l : lens ) per += l;
    s = std::fmod( s, per );
    if ( s < 0.0f ) s += per;
    // The near straight (z = -HalfZ) to +x, the right end, the far straight back to -x, the left end.
    const Vector2 starts[4] = { { -sx, -HalfZ }, { HalfX, -sz }, { sx, HalfZ }, { -HalfX, sz } };
    const Vector2 dirs[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    const Vector2 centres[4] = { { sx, -sz }, { sx, sz }, { -sx, sz }, { -sx, -sz } };
    for ( int k = 0; k < 4; ++k )
    {
        if ( s <= lens[2 * k] )
        {
            const Vector2 p = starts[k] + dirs[k] * s;
            tan = { dirs[k].x, 0.0f, dirs[k].y };
            out = { dirs[k].y, 0.0f, -dirs[k].x };
            return { p.x, 0.0f, p.y };
        }
        s -= lens[2 * k];
        if ( s <= lens[2 * k + 1] )
        {
            const float a0 = -0.5f * Pi + 0.5f * Pi * static_cast<float>( k );
            const float a = a0 + s / Corner;
            const Vector2 c = centres[k];
            out = { std::cos( a ), 0.0f, std::sin( a ) };
            tan = { -std::sin( a ), 0.0f, std::cos( a ) };
            return { c.x + Corner * out.x, 0.0f, c.y + Corner * out.z };
        }
        s -= lens[2 * k + 1];
    }
    out = { 0, 0, -1 };
    tan = { 1, 0, 0 };
    return { 0.0f, 0.0f, -HalfZ };
}

/** @return the boards' length round */
float boardsLength()
{
    return 4.0f * ( HalfX - Corner ) + 4.0f * ( HalfZ - Corner ) + 2.0f * Pi * Corner;
}

/**
 * @brief A round blob of a few faces (a blossom, a bear's head).
 * @param[in,out] mb     the mesh
 * @param[in]     c      its middle
 * @param[in]     r      its radius
 * @param[in]     color  its colour
 */
void blob( MeshBuilder &mb, Vector3 c, float r, Color color )
{
    constexpr int Seg = 6, Ring = 4;
    for ( int k = 0; k < Ring; ++k )
        for ( int a = 0; a < Seg; ++a )
        {
            auto p = [&]( int kk, int aa )
            {
                const float lat = Pi * ( 0.5f - static_cast<float>( kk ) / Ring ), th = 2.0f * Pi * static_cast<float>( aa ) / Seg;
                return c + Vector3{ std::cos( lat ) * std::sin( th ), std::sin( lat ), std::cos( lat ) * std::cos( th ) } * r;
            };
            mb.quad( p( k + 1, a ), p( k + 1, a + 1 ), p( k, a + 1 ), p( k, a ), color );
        }
}

}   // namespace

const std::vector<FsRinkS> &fsRinks()
{
    using H = HallKindE;
    static const std::vector<FsRinkS> list = {
        { "kristall_lakefront", "Kristallhalle Lakefront", "Lakefront Crystal Hall", "lakefront_city", H::MODERN_STEEL, W_DAY, 0.95f },
        { "eispalast_eisenbach", "Eispalast Eisenbach", "Ironbrook Ice Palace", "eisenbach", H::OLD_WOOD, W_DAY, 0.85f },
        { "seebuehne_havrelund", "Seeb\xC3\xBChne Havrelund", "Havrelund Lake Stage", "havrelund", H::OPEN_AIR, W_NIGHT, 0.6f },
        { "kuppel_kitamachi", "Kuppelhalle Kitamachi", "Kitamachi Dome", "kitamachi_dome", H::MODERN_STEEL, W_DAY, 0.97f },
        { "holzhalle_skogsvik", "Holzhalle Skogsvik", "Skogsvik Timber Hall", "skogsvik", H::OLD_WOOD, W_DAY, 0.8f },
        { "patinoire_les_sapins", "Patinoire Les Sapins", "The Firs Club Rink", "les_sapins", H::CLUB, W_DAY, 0.5f },
        { "dorfteich_almrausch", "Dorfteich Almrausch", "Alpenrose Village Pond", "almrausch", H::OPEN_AIR, W_DAY, 0.55f },
        { "arena_yukigamine", "Arena Yukigamine", "Snow Peak Arena", "yukigamine", H::MODERN_STEEL, W_DAY, 0.9f },
        { "eishalle_zlata_dolina", "Eishalle Zlat\xC3\xA1 Dolina", "Golden Valley Ice Hall", "zlata_dolina", H::OLD_WOOD, W_DAY, 0.7f },
        { "gletschersee", "Gletschersee Gletschertal", "Glacier Lake Glacier Valley", "gletschertal", H::OPEN_AIR, W_SUNSET, 0.5f },
        { "stadtrink_gruenau", "Stadtrink Gr\xC3\xBCnau", "Greenmeadow Town Rink", "gruenau", H::OPEN_AIR, W_SNOW, 0.6f },
        { "nordlicht_arena", "Nordlicht-Arena", "Northern Light Arena", "metropol_nord", H::MODERN_STEEL, W_DAY, 0.92f },
        { "eisclub_kaltenmoos", "Eisclub Kaltenmoos", "Coldmoss Ice Club", "kaltenmoos", H::CLUB, W_DAY, 0.45f },
        { "fjordbuehne_blaafjell", "Fjordb\xC3\xBChne Bl\xC3\xA5" "fjell", "Blue Fell Fjord Stage", "blaafjell", H::OPEN_AIR, W_SUNRISE, 0.5f },
        { "sternenhalle_hoshigaoka", "Sternenhalle Hoshigaoka", "Star Hill Hall", "hoshigaoka", H::MODERN_STEEL, W_NIGHT, 0.88f },
    };
    return list;
}

void FigSkate::buildRink( SportContextS &c )
{
    const int weather = weatherOf( c, m_rink.m_weather );
    HallSpecS spec;
    spec.m_kind = m_rink.m_hall;
    spec.m_rinkKind = RinkKindE::SHORT_TRACK;   // the same 60 by 30 m
    spec.m_rink = rinkOf( RinkKindE::SHORT_TRACK );
    spec.m_name = L( m_rink.m_nameDe, m_rink.m_nameEn );
    spec.m_seed = 101u + static_cast<unsigned>( m_place ) * 37u;
    spec.m_resort = resortIndex( m_rink.m_resort );
    spec.m_boards = false;   // the figure skaters' white boards are the sport's own
    spec.m_iceMesh = true;
    spec.m_fill = m_rink.m_fill;
    spec.m_night = weather == W_NIGHT;
    spec.m_quality = m_gfx;
    m_hall = std::make_unique<IceHall>();
    m_hall->build( spec );
    m_light = m_hall->light( m_hall->indoor() ? -1 : weather );
    // Indoors the white ice under the light grid fills most of the television's picture: graded a little down and
    // firmer, so the costumes stand out against it.
    if ( m_hall->indoor() )
    {
        m_light.m_grade.m_gain = { 0.92f, 0.94f, 0.97f };
        m_light.m_grade.m_contrast = 1.08f;
        m_light.m_grade.m_saturation = 1.06f;
    }
    m_zone = m_hall->lampZone();
    const bool open = !m_hall->indoor();

    MeshBuilder props, signs, glow;
    // The boards: white, a rounded top rail, the sponsors on their face towards the ice (natural ice: low planks).
    {
        const float per = boardsLength();
        const float step = per / std::floor( per / 2.8f );
        const float h = open ? 0.55f : BoardH;
        const Color body = open ? Color{ 236, 232, 222, 255 } : Color{ 244, 246, 248, 255 };
        const Color rail = open ? Color{ 150, 110, 70, 255 } : Color{ 210, 214, 222, 255 };
        int         k = 0;
        for ( float s = 0.0f; s < per - 1e-3f; s += step, ++k )
        {
            Vector3       n{}, t{}, n2{}, t2{};
            const Vector3 a = boardsAt( s, n, t ), b = boardsAt( s + step - 0.03f, n2, t2 );
            Vector3       nm{}, tm{};
            const Vector3 mid = boardsAt( s + step * 0.5f, nm, tm );
            const float   half = Vector3Distance( a, b ) * 0.5f;
            // The gate by the kiss and cry: an opening in the corner's boards.
            const Vector3 corner = { HalfX - Corner + Corner * 0.7071f, 0.0f, -( HalfZ - Corner + Corner * 0.7071f ) };
            if ( Vector3Distance( mid, corner ) < 1.3f ) continue;
            props.box( mid + nm * 0.07f + Vector3{ 0, h * 0.5f, 0 }, nm * 0.07f, { 0, h * 0.5f, 0 }, tm * half, body );
            props.box( mid + nm * 0.07f + Vector3{ 0, h + 0.035f, 0 }, nm * 0.10f, { 0, 0.035f, 0 }, tm * half, rail );
            if ( !open )
            {
                const Vector4 cell = signCell( SignE::SPONSOR, venueSponsor( 7u + static_cast<unsigned>( m_place ) * 5u, k / 2 ) );
                addSign( signs, a - n * 0.004f + Vector3{ 0, 0.12f, 0 }, b - n2 * 0.004f + Vector3{ 0, 0.12f, 0 }, { 0, h * 0.70f, 0 }, cell );
            }
        }
    }

    // The judges' table on the far side, raised behind the boards, with its cloth and lamps; nine judges.
    {
        const float z = HalfZ + 1.15f, riser = 0.55f;
        props.box( { 0.0f, riser * 0.5f, z + 0.35f }, { 7.6f, 0, 0 }, { 0, riser * 0.5f, 0 }, { 0, 0, 1.05f }, { 70, 72, 80, 255 } );
        props.box( { 0.0f, riser + 0.36f, z - 0.25f }, { 7.4f, 0, 0 }, { 0, 0.36f, 0 }, { 0, 0, 0.28f }, { 26, 38, 78, 255 } );
        props.box( { 0.0f, riser + 0.74f, z - 0.25f }, { 7.45f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.34f }, { 236, 238, 242, 255 } );
        if ( !open ) addSign( signs, { 7.2f, riser + 0.10f, z - 0.54f }, { -7.2f, riser + 0.10f, z - 0.54f }, { 0, 0.55f, 0 }, signCell( SignE::BANNER, 3 ) );
        const int count = m_gfx == 0 ? 3 : 9;
        for ( int i = 0; i < count; ++i )
        {
            const int   slot = count == 9 ? i : i + 3;
            const float x = -6.0f + 1.5f * static_cast<float>( slot );
            // A little lamp and a screen for each.
            props.box( { x + 0.35f, riser + 0.84f, z - 0.30f }, { 0.18f, 0, 0 }, { 0, 0.09f, 0 }, { 0, 0, 0.02f }, { 30, 30, 34, 255 } );
            glow.box( { x + 0.35f, riser + 0.85f, z - 0.322f }, { 0.16f, 0, 0 }, { 0, 0.075f, 0 }, { 0, 0, 0.004f }, { 160, 200, 250, 255 } );
            props.box( { x, riser + 0.24f, z + 0.42f }, { 0.24f, 0, 0 }, { 0, 0.24f, 0 }, { 0, 0, 0.22f }, { 40, 40, 46, 255 } );
            PersonS p;
            p.m_body = std::make_unique<FsBody>();
            p.m_look = fsLook( ( i % 3 ) == 1, 40u + static_cast<unsigned>( i ) * 7u );
            p.m_look.m_main = i % 2 ? Color{ 34, 36, 44, 255 } : Color{ 52, 44, 60, 255 };
            p.m_look.m_second = { 230, 230, 236, 255 };
            p.m_look.m_legs = { 30, 30, 36, 255 };
            p.m_look.m_skirt = false;
            p.m_phase = static_cast<float>( i ) * 1.37f;
            const Figure &fig = c.m_figure;
            float         seat = riser + 0.50f;
            if ( fig.ready() )
            {
                const int clip = fig.clip( p.m_look.m_female ? 1 : 0, "Sitting_Idle_Loop" );
                if ( clip >= 0 ) seat -= fig.body( p.m_look.m_female ? 1 : 0 ).hipHeight( clip ) - 0.10f;
            }
            p.m_world = MatrixMultiply( MatrixRotateY( Pi ), MatrixTranslate( x, seat, z + 0.42f ) );
            m_judges.push_back( std::move( p ) );
        }
    }

    // The kiss and cry in the corner by the gate, where no stand is (the long stands end short of the corners, the end
    // stands too): a low platform, the bench, the backdrop with the sponsors, flowers, a monitor for the marks. Built
    // in its own frame: f towards the ice, r to its right.
    {
        const Vector3 f = Vector3Normalize( { -1.0f, 0.0f, 1.0f } ), r = { f.z, 0.0f, -f.x };
        const Vector3 corner = { HalfX - Corner + Corner * 0.7071f, 0.0f, -( HalfZ - Corner + Corner * 0.7071f ) };
        const Vector3 at = corner - f * 2.05f;
        auto box = [&]( MeshBuilder &mb, Vector3 c, float hx, float hy, float hz, Color col )
        { mb.box( at + r * c.x + Vector3{ 0.0f, c.y, 0.0f } + f * c.z, r * hx, { 0, hy, 0 }, f * hz, col ); };
        box( props, { 0.0f, 0.10f, 0.0f }, 2.6f, 0.10f, 1.25f, { 200, 204, 214, 255 } );
        box( props, { 0.0f, 0.43f, -0.30f }, 1.3f, 0.05f, 0.26f, { 190, 30, 60, 255 } );
        box( props, { 0.0f, 0.30f, -0.32f }, 1.25f, 0.10f, 0.22f, { 120, 20, 40, 255 } );
        box( props, { 0.0f, 0.72f, -0.58f }, 1.3f, 0.30f, 0.05f, { 190, 30, 60, 255 } );
        // The backdrop: a wall of panels in the venue's colours with a band of sponsors.
        const Color wall = m_place % 3 == 0 ? Color{ 40, 70, 150, 255 } : m_place % 3 == 1 ? Color{ 120, 40, 90, 255 } : Color{ 30, 110, 120, 255 };
        box( props, { 0.0f, 1.35f, -1.05f }, 2.6f, 1.35f, 0.06f, wall );
        for ( int k = 0; k < 4; ++k )
        {
            const float x0 = -2.4f + 1.2f * static_cast<float>( k );
            addSign( signs, at + r * x0 - f * 0.98f + Vector3{ 0.0f, 1.75f, 0.0f }, at + r * ( x0 + 1.15f ) - f * 0.98f + Vector3{ 0.0f, 1.75f, 0.0f }, { 0, 0.29f, 0 },
                     signCell( SignE::SPONSOR, venueSponsor( 19u + static_cast<unsigned>( m_place ), k ) ) );
        }
        // A lit strip over the bench.
        box( glow, { 0.0f, 2.42f, -0.98f }, 1.6f, 0.12f, 0.02f, { 255, 236, 200, 255 } );
        // Flower boxes on both ends of the bench and the monitor on its arm.
        static const Color petals[4] = { { 230, 50, 80, 255 }, { 250, 220, 80, 255 }, { 250, 250, 252, 255 }, { 210, 110, 200, 255 } };
        for ( float sx : { -1.0f, 1.0f } )
        {
            box( props, { sx * 1.85f, 0.42f, -0.55f }, 0.32f, 0.22f, 0.22f, { 240, 240, 240, 255 } );
            const Vector3 flowers = at + r * ( sx * 1.85f ) - f * 0.55f + Vector3{ 0.0f, 0.42f, 0.0f };
            blob( props, flowers + Vector3{ 0.0f, 0.24f, 0.0f }, 0.22f, { 40, 110, 50, 255 } );
            for ( int k = 0; k < 9; ++k )
                blob( props, flowers + r * ( -0.24f + 0.06f * static_cast<float>( k ) ) + Vector3{ 0.0f, 0.30f + 0.05f * static_cast<float>( k % 3 ), 0.0f } +
                                 f * ( -0.08f + 0.08f * static_cast<float>( k % 2 ) ),
                      0.07f, petals[k % 4] );
        }
        box( props, { 1.7f, 1.35f, 0.55f }, 0.03f, 1.35f, 0.03f, { 40, 40, 44, 255 } );
        box( props, { 1.25f, 2.35f, 0.55f }, 0.48f, 0.30f, 0.05f, { 24, 24, 28, 255 } );
        box( glow, { 1.25f, 2.35f, 0.60f }, 0.44f, 0.26f, 0.004f, { 60, 120, 210, 255 } );
        m_kissAt = at - f * 0.30f + Vector3{ 0.0f, 0.48f, 0.0f };
        m_kissFace = f;
        const Figure &fig = c.m_figure;
        if ( fig.ready() )
        {
            const int clip = fig.clip( m_female ? 1 : 0, "Sitting_Idle_Loop" );
            if ( clip >= 0 ) m_kissAt.y = 0.48f - ( fig.body( m_female ? 1 : 0 ).hipHeight( clip ) - 0.10f );
        }
        m_gateAt = corner;
    }
    // The coach: in a team jacket.
    m_coach.m_body = std::make_unique<FsBody>();
    m_coach.m_look = fsLook( !m_female, 77u );
    m_coach.m_look.m_main = { 30, 60, 140, 255 };
    m_coach.m_look.m_second = { 240, 240, 245, 255 };
    m_coach.m_look.m_legs = { 30, 30, 36, 255 };
    m_coach.m_look.m_skirt = false;
    m_coach.m_look.m_bun = false;

    m_props = props.build();
    m_signs = signs.build();
    m_glow = glow.build();

    // The gifts: a bouquet in paper, a plush bear, a single rose.
    {
        MeshBuilder b;
        b.frustum( { 0.0f, 0.0f, 0.0f }, 0.22f, 0.02f, 0.07f, 6, { 240, 240, 236, 255 }, { 240, 240, 236, 255 } );
        for ( int f = 0; f < 6; ++f )
            blob( b, { 0.04f * std::cos( f * 1.05f ), 0.24f, 0.04f * std::sin( f * 1.05f ) }, 0.035f, WHITE );
        blob( b, { 0.0f, 0.27f, 0.0f }, 0.035f, WHITE );
        m_bouquet = b.build();
        MeshBuilder bear;
        blob( bear, { 0.0f, 0.08f, 0.0f }, 0.08f, WHITE );
        blob( bear, { 0.0f, 0.19f, 0.0f }, 0.06f, WHITE );
        blob( bear, { 0.045f, 0.24f, 0.0f }, 0.022f, WHITE );
        blob( bear, { -0.045f, 0.24f, 0.0f }, 0.022f, WHITE );
        blob( bear, { 0.07f, 0.03f, 0.04f }, 0.03f, WHITE );
        blob( bear, { -0.07f, 0.03f, 0.04f }, 0.03f, WHITE );
        m_bear = bear.build();
        MeshBuilder rose;
        rose.tube( { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.30f }, 0.004f, 4, { 40, 120, 40, 255 } );
        blob( rose, { 0.0f, 0.0f, 0.32f }, 0.025f, WHITE );
        m_rose = rose.build();
    }
}

void FigSkate::throwGifts( float strength )
{
    // After a fine programme the stands throw flowers and plush toys onto the ice, the more the finer.
    const int n = static_cast<int>( strength * strength * 26.0f );
    static const Color bouquets[5] = { { 230, 60, 90, 255 }, { 250, 200, 70, 255 }, { 250, 250, 250, 255 }, { 200, 100, 220, 255 }, { 250, 140, 60, 255 } };
    static const Color bears[4] = { { 160, 110, 70, 255 }, { 245, 245, 240, 255 }, { 240, 180, 200, 255 }, { 120, 170, 230, 255 } };
    for ( int i = 0; i < n; ++i )
    {
        GiftS g;
        const float side = m_rng.uniform() < 0.5f ? -1.0f : 1.0f;
        const bool  ends = m_rng.uniform() < 0.25f;
        g.m_pos = ends ? Vector3{ side * ( HalfX + 2.5f ), 3.0f, m_rng.range( -10.0f, 10.0f ) } : Vector3{ m_rng.range( -24.0f, 24.0f ), 3.0f, side * ( HalfZ + 2.5f ) };
        const Vector3 land = ends ? Vector3{ side * m_rng.range( 22.0f, 28.0f ), 0.0f, g.m_pos.z * 0.8f } : Vector3{ g.m_pos.x * 0.9f, 0.0f, side * m_rng.range( 8.0f, 14.0f ) };
        const float   flight = m_rng.range( 0.9f, 1.4f );
        g.m_vel = { ( land.x - g.m_pos.x ) / flight, 0.5f * 9.81f * flight - 3.0f / flight, ( land.z - g.m_pos.z ) / flight };
        g.m_pos.y += m_rng.range( 0.0f, 2.0f );
        g.m_spin = m_rng.range( 0.0f, 6.0f );
        g.m_kind = m_rng.uniform() < 0.55f ? 0 : m_rng.uniform() < 0.6f ? 1 : 2;
        g.m_color = g.m_kind == 1 ? bears[m_rng.below( 4 )] : g.m_kind == 2 ? Color{ 200, 20, 40, 255 } : bouquets[m_rng.below( 5 )];
        g.m_down = false;
        // They do not all fly at once.
        g.m_pos.y += 0.0f;
        g.m_vel = g.m_vel * 1.0f;
        m_gifts.push_back( g );
    }
}

void FigSkate::scene( SportContextS &c, bool shadow )
{
    Renderer &r = c.m_renderer;
    if ( m_hall ) m_hall->draw( r, c.m_figure );
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    if ( !shadow ) r.draw( m_glow, SurfaceE::GLOW );
    for ( const PersonS &j : m_judges ) j.m_body->draw( r, c.m_figure, j.m_look, false );
    if ( m_coach.m_body ) m_coach.m_body->draw( r, c.m_figure, m_coach.m_look, false );
    m_body.draw( r, c.m_figure, m_look, true );
    for ( const GiftS &g : m_gifts )
    {
        const Mesh  &mesh = g.m_kind == 0 ? m_bouquet : g.m_kind == 1 ? m_bear : m_rose;
        const Matrix at = g.m_down ? MatrixMultiply( MatrixMultiply( MatrixRotateX( g.m_kind == 1 ? 0.0f : 1.45f ), MatrixRotateY( g.m_spin ) ),
                                                     MatrixTranslate( g.m_pos.x, 0.0f, g.m_pos.z ) )
                                   : MatrixMultiply( MatrixMultiply( MatrixRotateX( g.m_spin ), MatrixRotateY( g.m_spin * 0.7f ) ),
                                                     MatrixTranslate( g.m_pos.x, g.m_pos.y, g.m_pos.z ) );
        r.draw( mesh, SurfaceE::PLAIN, at, g.m_color );
    }
    if ( shadow ) return;
    m_fx.draw( m_cam, m_light );
    m_snowfall.draw( m_cam );
}

void FigSkate::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    if ( m_light.m_night > 0.5f ) r.setLampLevel( 0.8f );
    if ( m_hall ) m_hall->setPanorama( r );
    const Vector3 focus = m_phase == PhaseE::KISS ? m_kissAt : m_phase == PhaseE::STANDINGS ? Vector3{ 0.0f, 0.0f, 0.0f } : m_pos;
    const float   spread = m_phase == PhaseE::STANDINGS ? 40.0f : clampf( Vector3Distance( m_cam.position, m_cam.target ) * 0.5f, 6.0f, 22.0f );
    r.shadowPass( focus, spread, m_light, [&]() { scene( c, true ); } );
    r.reflectionPass( m_cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( c, true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z, m_zone.w );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    scene( c, false );
    if ( m_phase == PhaseE::SKATE ) drawIceRing();
    r.end();
    drawHud( c );
}

}   // namespace coldgold
