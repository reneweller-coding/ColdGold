/**
 * @file SlopestyleSite.cpp
 * @brief The slopestyle venues (fourteen parks in resorts of the pool, each with its own order of rails, box and wall and
 *        its own kickers) and their scenery: the lane, the jibs in steel and wood, the start hut, the stands and the crowd
 *        at the bottom, the masts, the resort's dressing; and the frame's drawing.
 * @author Rene Weller
 */
#include "Slopestyle.h"

#include "Boards.h"
#include "Cue.h"
#include "Lang.h"
#include "Props.h"

namespace coldgold
{

namespace
{

constexpr SlopeFeatureE R = SlopeFeatureE::RAIL;     ///< (short names for the venues' table)
constexpr SlopeFeatureE B = SlopeFeatureE::BOX;      ///< ...
constexpr SlopeFeatureE W = SlopeFeatureE::WALL;     ///< ...
constexpr SlopeFeatureE K = SlopeFeatureE::KICKER;   ///< ...

}   // namespace

const std::vector<SlopestyleVenueS> &slopestyleVenues()
{
    // name, resort, light, seed, the six features (a jib's length in metres, a kicker's size 1 small .. 3 big), a line.
    static const std::vector<SlopestyleVenueS> v = {
        { "Gletscherpark", "silberjoch", W_DAY, 3, { { R, 10.0f }, { B, 12.0f }, { W, 7.0f }, { K, 1.0f }, { K, 2.0f }, { K, 3.0f } },
          "Rail, Box, Wand, drei Kicker unter dem Gletscher", "rail, box, wall, three kickers below the glacier" },
        { "Rosengarten", "cima_rosada", W_SUNSET, 7, { { B, 11.0f }, { R, 12.0f }, { W, 6.0f }, { K, 1.2f }, { K, 2.0f }, { K, 2.8f } },
          "Box zuerst, lange Rail, rosa T\xC3\xBCrme im Abendlicht", "the box first, a long rail, pink spires in the evening light" },
        { "Moospark", "kaltenmoos", W_SNOW, 11, { { R, 8.0f }, { W, 6.0f }, { B, 10.0f }, { K, 1.0f }, { K, 1.6f }, { K, 2.2f } },
          "kleiner Park im Schneefall, gut zum Lernen", "a small park in the snowfall, good for learning" },
        { "Adlerhorst", "eagle_ridge", W_DAY, 13, { { R, 13.0f }, { B, 13.0f }, { W, 8.0f }, { K, 1.4f }, { K, 2.4f }, { K, 3.0f } },
          "gro\xC3\x9F" "e Linie in den Rockies, lange Jibs", "a big line in the Rockies, long jibs" },
        { "Nebelpark", "kasumidake", W_FOG, 17, { { W, 7.0f }, { R, 10.0f }, { B, 12.0f }, { K, 1.0f }, { K, 2.0f }, { K, 2.8f } },
          "die Wand zuerst, Nebel im Tal, Pagoden am Hang", "the wall first, fog in the valley, pagodas on the slope" },
        { "Polarlicht", "kaamosvaara", W_SUNRISE, 19, { { B, 12.0f }, { W, 7.0f }, { R, 11.0f }, { K, 1.2f }, { K, 2.2f }, { K, 2.8f } },
          "tiefes Morgenrot \xC3\xBC" "ber den Fjells", "a deep red dawn over the fells" },
        { "Zedernhang", "cedar_flats", W_CHANGING, 23, { { R, 11.0f }, { B, 10.0f }, { W, 7.0f }, { K, 1.2f }, { K, 2.0f }, { K, 3.0f } },
          "Sonne und Wolken, breite Landungen", "sun and clouds, wide landings" },
        { "Tempelpark", "hoshigaoka", W_SUNSET, 29, { { W, 6.0f }, { B, 11.0f }, { R, 12.0f }, { K, 1.0f }, { K, 2.2f }, { K, 3.0f } },
          "Abendglut \xC3\xBC" "ber den Tempeld\xC3\xA4" "chern", "evening glow over the temple roofs" },
        { "Tafelberg", "mesa_alta", W_DAY, 31, { { R, 12.0f }, { W, 8.0f }, { B, 12.0f }, { K, 1.4f }, { K, 2.2f }, { K, 3.0f } },
          "d\xC3\xBC" "nne Luft, Tafelberge am Horizont", "thin air, mesas on the horizon" },
        { "Felsenpark", "torre_pallida", W_SUNSET, 37, { { B, 10.0f }, { R, 10.0f }, { W, 7.0f }, { K, 1.0f }, { K, 2.0f }, { K, 2.6f } },
          "bleiche Felst\xC3\xBC" "rme, Abendsonne", "pale rock towers, evening sun" },
        { "Almpark", "almrausch", W_NIGHT, 41, { { R, 9.0f }, { B, 11.0f }, { W, 6.0f }, { K, 1.0f }, { K, 1.8f }, { K, 2.6f } },
          "Flutlicht \xC3\xBC" "ber der Alm, Nachtsession", "floodlights over the alpine meadow, a night session" },
        { "Murmelbahn", "val_marmotte", W_CHANGING, 43, { { W, 7.0f }, { R, 12.0f }, { B, 10.0f }, { K, 1.2f }, { K, 2.0f }, { K, 2.8f } },
          "wechselnde Wolken, lange Rail", "drifting clouds, a long rail" },
        { "Hallenhang", "skalna_hala", W_SNOW, 47, { { B, 13.0f }, { R, 9.0f }, { W, 8.0f }, { K, 1.0f }, { K, 2.0f }, { K, 2.4f } },
          "Schneetreiben in der Tatra", "driving snow in the Tatras" },
        { "Fjordpark", "blaafjell", W_NIGHT, 53, { { R, 11.0f }, { W, 7.0f }, { B, 12.0f }, { K, 1.2f }, { K, 2.2f }, { K, 3.0f } },
          "Flutlicht \xC3\xBC" "ber dem Fjord", "floodlights over the fjord" },
    };
    return v;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scenery.

void Slopestyle::buildMeshes()
{
    m_fx.tracks().clear();
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    const bool  night = m_light.m_night > 0.5f;
    Rng         rng( 41u + m_spec.m_seed * 19u );

    // The lane, finer where the ground bends (the kickers).
    MeshBuilder piste;
    auto        pisteVertex = [&]( float x, float v )
    {
        const float   hw = halfWidth( x ), z = v * hw, a = slopeAt( x ) * DegToRad;
        const Vector3 n = { std::sin( a ), std::cos( a ), 0.0f };
        piste.vertex2( { x, groundY( x ), z }, n, snow, { x, z }, { hw, 0.0f } );
    };
    const int across = m_gfx >= 1 ? 8 : 4;
    auto      bend = [&]( float x )
    {
        for ( const PieceS &p : m_pieces )
            if ( p.m_kind == SlopeFeatureE::KICKER && x > p.m_a - 1.0f && x < p.m_landEnd + 11.0f ) return true;
        return x < 26.0f;
    };
    for ( float x = m_x0; x < m_xEnd - 1.0f; )
    {
        const float st = bend( x ) ? ( m_gfx >= 1 ? 0.5f : 1.0f ) : ( m_gfx >= 1 ? 2.5f : 5.0f );
        const float xa = x, xb = std::min( x + st, m_xEnd - 1.0f );
        for ( int j = 0; j < across; ++j )
        {
            const float va = -1.0f + 2.0f * static_cast<float>( j ) / static_cast<float>( across );
            const float vb = -1.0f + 2.0f * static_cast<float>( j + 1 ) / static_cast<float>( across );
            pisteVertex( xa, va );
            pisteVertex( xb, vb );
            pisteVertex( xb, va );
            pisteVertex( xa, va );
            pisteVertex( xa, vb );
            pisteVertex( xb, vb );
        }
        x = xb;
    }
    m_snow = piste.build();

    // The ground beside the lane: a grid with rows closer to the lane; the kickers' flanks fall to the park's shoulders.
    MeshBuilder sides;
    auto        terrainNormal = [&]( float x, float z )
    {
        const float e = 0.8f;
        const float dx = ( terrainY( x + e, z ) - terrainY( x - e, z ) ) / ( 2.0f * e );
        const float dz = ( terrainY( x, z + e ) - terrainY( x, z - e ) ) / ( 2.0f * e );
        return Vector3Normalize( { -dx, 1.0f, -dz } );
    };
    auto sideVertex = [&]( float x, float z )
    {
        const Vector3 n = terrainNormal( x, z );
        const float   rock = smooth01( ( 0.74f - n.y ) / 0.2f );
        sides.vertex( { x, terrainY( x, z ) - 0.02f, z }, n, mixColor( snow, { 118, 114, 120, 255 }, rock * 0.6f ) );
    };
    // (The first row starts at the lane's edge: it began 0.6 m outside once, and through the slit the kickers' flanks
    // were seen from inside.)
    const float beside[] = { -1.2f, 0.8f, 2.0f, 4.0f, 7.0f, 11.0f, 17.0f, 26.0f, 40.0f, 60.0f, 90.0f };
    const int   rows = static_cast<int>( sizeof( beside ) / sizeof( beside[0] ) );
    for ( float x = m_x0; x < m_xEnd - 1.0f; )
    {
        const float st = bend( x ) ? ( m_gfx >= 1 ? 1.0f : 2.0f ) : ( m_gfx >= 1 ? 3.0f : 6.0f );
        const float xa = x, xb = std::min( x + st, m_xEnd - 1.0f );
        for ( float sd : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < rows; ++j )
            {
                const float za = sd * ( halfWidth( xa ) + 1.2f + beside[j] ), zb = sd * ( halfWidth( xa ) + 1.2f + beside[j + 1] );
                const float wa = sd * ( halfWidth( xb ) + 1.2f + beside[j] ), wb = sd * ( halfWidth( xb ) + 1.2f + beside[j + 1] );
                if ( sd > 0.0f )
                {
                    sideVertex( xa, za );
                    sideVertex( xb, wb );
                    sideVertex( xb, wa );
                    sideVertex( xa, za );
                    sideVertex( xa, zb );
                    sideVertex( xb, wb );
                }
                else
                {
                    sideVertex( xa, za );
                    sideVertex( xb, wa );
                    sideVertex( xb, wb );
                    sideVertex( xa, za );
                    sideVertex( xb, wb );
                    sideVertex( xa, zb );
                }
            }
        x = xb;
    }
    m_sides = sides.build();

    // The valley round about: a coarse grid, sunk under the park.
    MeshBuilder far;
    const float cell = 60.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = terrainY( x, z );
        if ( std::fabs( z ) < halfWidth( clampf( x, m_x0, m_xEnd - 1.0f ) ) + 90.0f && x > m_x0 && x < m_xEnd ) y -= 12.0f;
        return y;
    };
    for ( float x = -900.0f; x < 1400.0f; x += cell )
        for ( float z = -1200.0f; z < 1200.0f; z += cell )
        {
            const Vector3 p[4] = { { x, farY( x, z ), z }, { x + cell, farY( x + cell, z ), z }, { x + cell, farY( x + cell, z + cell ), z + cell }, { x, farY( x, z + cell ), z + cell } };
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const float woods = smooth01( ( fbm( p[o].x * 0.003f + 1.0f, p[o].z * 0.003f ) - 0.45f ) * 5.0f );
                far.vertex( p[o], { 0.0f, 1.0f, 0.0f }, mixColor( snow, { 56, 72, 64, 255 }, woods * 0.8f ) );
            }
        }
    m_far = far.build();
    m_panoramaY = panoramaGround( { 0.5f * m_finish, groundY( 0.5f * m_finish ) + 25.0f, 0.0f }, 1150.0f,
                                  [&]( float x, float z ) { return x > -900.0f && x < 1400.0f && std::fabs( z ) < 1200.0f ? farY( x, z ) : -1e6f; } );

    // The jibs: a steel rail on posts, a box with a plastic top, a wooden wall beside the lane on its frame.
    MeshBuilder built, steel, lamps, marks, signs;
    const Color post = { 70, 74, 84, 255 }, wood = { 156, 110, 70, 255 }, red = { 200, 30, 40, 255 }, blue = { 30, 70, 190, 255 };
    const Color top = { 214, 218, 226, 255 }, paint = { 230, 60, 40, 255 };
    for ( const PieceS &p : m_pieces )
    {
        const float len = p.m_b - p.m_a;
        switch ( p.m_kind )
        {
        case SlopeFeatureE::RAIL:
            // The rail along its length, a post every two metres, a short kink-free ramp of snow at its start.
            for ( float x = p.m_a; x < p.m_b - 0.01f; x += 0.5f )
            {
                const float xe = std::min( x + 0.5f, p.m_b );
                steel.tube( { x, jibTop( p, x ) - 0.04f, p.m_z }, { xe, jibTop( p, xe ) - 0.04f, p.m_z }, 0.045f, 8, top );
            }
            for ( float x = p.m_a + 0.4f; x < p.m_b; x += 2.0f ) built.tube( { x, groundY( x ) - 0.3f, p.m_z }, { x, jibTop( p, x ) - 0.08f, p.m_z }, 0.05f, 6, post );
            break;
        case SlopeFeatureE::BOX:
        {
            // The box: a body in the park's colour, the slick top a little wider than the board's slide. (Its sides and
            // its front were wound inside out once: with the back faces culled the box showed its inside.)
            for ( float x = p.m_a; x < p.m_b - 0.01f; x += 1.0f )
            {
                const float xe = std::min( x + 1.0f, p.m_b );
                const float ya = jibTop( p, x ), yb = jibTop( p, xe );
                for ( float sd : { -1.0f, 1.0f } )
                    built.quadFacing( { x, ya - 0.04f, sd * 0.32f }, { xe, yb - 0.04f, sd * 0.32f }, { xe, groundY( xe ) - 0.2f, sd * 0.32f },
                                      { x, groundY( x ) - 0.2f, sd * 0.32f }, { 0.0f, 0.0f, sd }, paint );
                steel.quad( { x, ya, -0.34f }, { x, ya, 0.34f }, { xe, yb, 0.34f }, { xe, yb, -0.34f }, top );
            }
            // Its front towards the rider and its back end.
            for ( const float x : { p.m_a, p.m_b } )
                built.quadFacing( { x, groundY( x ) - 0.2f, -0.32f }, { x, jibTop( p, x ), -0.32f }, { x, jibTop( p, x ), 0.32f },
                                  { x, groundY( x ) - 0.2f, 0.32f }, { x == p.m_a ? -1.0f : 1.0f, 0.0f, 0.0f }, scaleColor( paint, 0.8f ) );
            break;
        }
        case SlopeFeatureE::WALL:
        {
            // The wall: planks on a frame, leaning a little back from the lane, its face towards the rider. (The face and
            // the back were wound the wrong way round once: the face vanished from the lane and the darker back showed.)
            const float z = p.m_z, in = z > 0.0f ? -1.0f : 1.0f;   // the way to the lane
            const float x0 = p.m_a - 0.5f, x1 = p.m_b + 0.5f;
            for ( float x = x0; x < x1 - 0.01f; x += 1.0f )
            {
                const float xe = std::min( x + 1.0f, x1 );
                const float ya = groundY( x ), yb = groundY( xe );
                built.quadFacing( { x, ya - 0.2f, z }, { xe, yb - 0.2f, z }, { xe, yb + 2.4f, z - in * 0.25f }, { x, ya + 2.4f, z - in * 0.25f },
                                  { 0.0f, 0.0f, in }, wood );
                built.quadFacing( { x, ya + 2.4f, z - in * 0.45f }, { xe, yb + 2.4f, z - in * 0.45f }, { xe, yb - 0.2f, z - in * 0.45f },
                                  { x, ya - 0.2f, z - in * 0.45f }, { 0.0f, 0.0f, -in }, scaleColor( wood, 0.7f ) );
                built.tube( { x, ya - 0.2f, z - in * 0.7f }, { x, ya + 2.3f, z - in * 0.35f }, 0.06f, 5, post );
            }
            built.quadFacing( { x0, groundY( x0 ) + 2.4f, z - in * 0.25f }, { x1, groundY( x1 ) + 2.4f, z - in * 0.25f },
                              { x1, groundY( x1 ) + 2.4f, z - in * 0.45f }, { x0, groundY( x0 ) + 2.4f, z - in * 0.45f }, { 0.0f, 1.0f, 0.0f }, paint );
            // Its ends, closed between the face and the back.
            for ( const float x : { x0, x1 } )
                built.quadFacing( { x, groundY( x ) - 0.2f, z }, { x, groundY( x ) + 2.4f, z - in * 0.25f }, { x, groundY( x ) + 2.4f, z - in * 0.45f },
                                  { x, groundY( x ) - 0.2f, z - in * 0.45f }, { x == x0 ? -1.0f : 1.0f, 0.0f, 0.0f }, scaleColor( wood, 0.8f ) );
            break;
        }
        case SlopeFeatureE::KICKER:
        {
            // The kicker's lip marked red, the knuckle blue, lines across the landing every four metres.
            const float hw = halfWidth( p.m_b ) - 0.5f;
            marks.quad( { p.m_b - 0.5f, groundY( p.m_b - 0.5f ) + 0.03f, hw }, { p.m_b, groundY( p.m_b ) + 0.03f, hw }, { p.m_b, groundY( p.m_b ) + 0.03f, -hw },
                        { p.m_b - 0.5f, groundY( p.m_b - 0.5f ) + 0.03f, -hw }, red );
            for ( float x = p.m_deck; x < p.m_landEnd; x += 4.0f )
            {
                const Color col = x < p.m_deck + 1.0f ? blue : Color{ 40, 150, 80, 255 };
                const float h = halfWidth( x ) - 0.6f, y = groundY( x ) + 0.03f, a = slopeAt( x ) * DegToRad;
                const float dx = 0.08f * std::cos( a ), dy = -0.08f * std::sin( a );
                for ( float z = -h; z < h; z += 2.0f )
                {
                    const float ze = std::min( z + 1.3f, h );
                    marks.quad( { x - dx, y - dy, z }, { x - dx, y - dy, ze }, { x + dx, y + dy, ze }, { x + dx, y + dy, z }, col );
                }
            }
            break;
        }
        }
        ( void )len;
    }
    // The start: a hut and a gate on the deck.
    {
        const float y = groundY( -26.0f );
        built.box( { -26.0f, y + 1.6f, 0.0f }, { 2.4f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 3.4f }, wood );
        built.box( { -26.0f, y + 3.4f, 0.0f }, { 2.9f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 4.0f }, { 40, 42, 50, 255 } );
        for ( float sd : { -1.0f, 1.0f } ) built.tube( { -4.0f, groundY( -4.0f ), sd * 3.0f }, { -4.0f, groundY( -4.0f ) + 3.0f, sd * 3.0f }, 0.1f, 6, red );
        addSign( signs, { -4.0f, groundY( -4.0f ) + 2.4f, 3.0f }, { -4.0f, groundY( -4.0f ) + 2.4f, -3.0f }, { 0.0f, 0.6f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
    }
    // Dye lines along the lane's edges.
    for ( float x = 0.0f; x < m_finish; x += 3.0f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( halfWidth( x ) - 0.35f ), xe = x + 1.5f;
            marks.quad( { x, groundY( x ) + 0.03f, z + 0.05f }, { xe, groundY( xe ) + 0.03f, z + 0.05f }, { xe, groundY( xe ) + 0.03f, z - 0.05f },
                        { x, groundY( x ) + 0.03f, z - 0.05f }, blue );
        }
    // The finish line.
    {
        const float hw = halfWidth( m_finish ) - 0.4f, y = groundY( m_finish ) + 0.03f;
        marks.quad( { m_finish - 0.3f, y, hw }, { m_finish + 0.3f, y, hw }, { m_finish + 0.3f, y, -hw }, { m_finish - 0.3f, y, -hw }, red );
    }

    // The stands at the bottom, both sides of the finish area, with the crowd; the judges' tower; the finish banner.
    std::vector<SpectatorS> crowd;
    std::vector<Vector3>    spots, look;
    const float             standA = m_finish - 12.0f, standB = m_finish + 30.0f;
    const Vector3           watch = { m_finish - 30.0f, groundY( m_finish - 30.0f ) + 8.0f, 0.0f };
    for ( float sd : { -1.0f, 1.0f } )
        for ( int row = 0; row < 6; ++row )
        {
            const float xm = 0.5f * ( standA + standB );
            const float z = sd * ( halfWidth( xm ) + 4.0f + static_cast<float>( row ) * 1.0f );
            const float base = terrainY( xm, z ) - 0.4f;
            const float tp = base + 0.55f * static_cast<float>( row + 1 ) + 0.5f;
            built.box( { xm, 0.5f * ( tp + base ), z }, { 0.5f * ( standB - standA ), 0, 0 }, { 0, 0.5f * ( tp - base ), 0 }, { 0, 0, 0.5f }, { 168, 168, 174, 255 } );
            for ( float x = standA + 1.0f; x < standB - 1.0f; x += 0.8f )
                if ( rng.uniform() < 0.85f ) addSpectator( crowd, { x, tp, z }, watch, rng );
        }
    {
        const float x = m_finish - 4.0f, z = -( halfWidth( x ) + 9.0f );
        const float g = terrainY( x, z ) - 0.5f, tall = 8.0f;
        built.box( { x, g + tall * 0.5f, z }, { 3.5f, 0, 0 }, { 0, tall * 0.5f, 0 }, { 0, 0, 2.4f }, { 210, 210, 204, 255 } );
        built.box( { x, g + tall - 1.6f, z + 2.42f }, { 3.2f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.04f }, { 40, 64, 96, 255 } );
        built.box( { x, g + tall + 0.2f, z }, { 4.0f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 3.0f }, { 70, 72, 82, 255 } );
        lamps.box( { x, g + tall - 1.6f, z + 2.46f }, { 3.0f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.01f }, { 255, 236, 200, 255 } );
    }
    {
        const float x = m_finish + 2.0f, g = groundY( x ), hw = halfWidth( x ) - 1.0f;
        for ( float z : { -hw, hw } ) built.tube( { x, g - 0.5f, z }, { x, g + 4.2f, z }, 0.22f, 6, { 120, 126, 138, 255 } );
        built.box( { x, g + 4.6f, 0.0f }, { 0.2f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, hw }, { 40, 42, 50, 255 } );
        addSign( signs, { x - 0.22f, g + 4.15f, hw - 0.4f }, { x - 0.22f, g + 4.15f, -hw + 0.4f }, { 0.0f, 0.9f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
    }
    // Sponsors' boards along the finish area (below the last landing: the kickers' side cameras look over open snow).
    int seg = 0;
    for ( float x = m_pieces.back().m_landEnd + 6.0f; x < m_finish + 34.0f; x += 3.0f, ++seg )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float za = sd * ( halfWidth( x ) + 0.5f ), zb = sd * ( halfWidth( x + 3.0f ) + 0.5f );
            addSign( signs, { x, groundY( x ) + 0.1f, za }, { x + 3.0f, groundY( x + 3.0f ) + 0.1f, zb }, { 0.0f, 0.85f, 0.0f },
                     signCell( SignE::SPONSOR, venueSponsor( m_spec.m_seed, seg / 2 + ( sd > 0 ? 3 : 0 ) ) ) );
        }
    // Floodlight masts along the course (lit at night).
    m_floods.clear();
    for ( float x = 10.0f; x < m_finish + 30.0f; x += 42.0f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( halfWidth( x ) + 9.0f ), g = terrainY( x, z );
            built.tube( { x, g - 0.5f, z }, { x, g + 18.0f, z }, 0.18f, 6, { 118, 124, 136, 255 } );
            built.box( { x, g + 18.3f, z }, { 1.1f, 0, 0 }, { 0, 0.7f, 0 }, { 0, 0, 0.25f }, { 70, 72, 80, 255 } );
            for ( int i = 0; i < 2; ++i )
                lamps.box( { x - 0.45f + 0.9f * static_cast<float>( i ), g + 18.3f, z - sd * 0.27f }, { 0.34f, 0, 0 }, { 0, 0.34f, 0 }, { 0, 0, 0.02f },
                           { 255, 246, 220, 255 } );
            m_floods.push_back( { { x, g + 18.3f, z - sd * 0.4f }, { x + 4.0f, groundY( x + 4.0f ), sd * halfWidth( x ) * 0.35f }, 8.0f } );
        }
    // The fans along the finish area's boards.
    for ( float x = m_finish - 40.0f; x < m_finish + 30.0f; x += 2.4f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            spots.push_back( { x + rng.range( -0.6f, 0.6f ), groundY( x ), sd * ( halfWidth( x ) + 2.0f ) } );
            look.push_back( watch );
        }
    m_fans.build( spots, 13u + m_spec.m_seed, look, crowd );
    m_built = built.build();
    m_steel = steel.build();
    m_marks = marks.build();
    m_signs = signs.build();
    m_lamps = lamps.build();

    // The resort round the park (the lane and the stands kept free).
    {
        DressAreaS area;
        const float cx = 0.5f * m_finish;
        area.m_centre = { cx, terrainY( cx, 0.0f ), 0.0f };
        area.m_view = area.m_centre;
        area.m_inner = 50.0f;
        area.m_radius = 620.0f;
        area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
        std::vector<Vector2> path;
        for ( float x = m_x0 - 20.0f; x <= m_xEnd; x += 25.0f ) path.push_back( { x, 0.0f } );
        area.keepOutPath( path, 34.0f );
        area.keepOutBox( { 0.5f * ( standA + standB ), 0.0f }, 0.5f * ( standB - standA ) + 10.0f, 44.0f );
        m_dress.build( *m_resort, area, m_gfx, night, m_spec.m_seed );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The picture.

void Slopestyle::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.85f );
    const Matrix  bm = m_replay.on() ? m_replay.world() : m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
    const Vector3 at = m_replay.on()              ? m_replay.subject()
                       : m_phase == PhaseE::AIR ? m_pos
                                                : Vector3{ bm.m12, bm.m13, bm.m14 };
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_far, SurfaceE::SNOW );
        r.draw( m_sides, SurfaceE::SNOW );
        r.draw( m_snow, SurfaceE::PISTE );
        r.draw( m_marks, SurfaceE::PLAIN );
        r.draw( m_built, SurfaceE::BUILT );
        r.draw( m_steel, SurfaceE::PLAIN );
        m_dress.draw( r );
        r.draw( m_signs, SurfaceE::SIGN );
        r.draw( m_lamps, SurfaceE::GLOW );
        if ( !shadow ) m_fans.draw( r, c.m_figure );
        m_body.draw( r, c.m_figure, bm, m_outfit, m_human % 4 );
        m_kiss.draw( r, c.m_figure );
        if ( shadow ) return;
        m_fx.setQuality( m_gfx );
        m_fx.draw( m_cam, m_light );
        if ( m_cam.fovy > 16.0f ) m_snowfall.draw( m_cam );
        drawBeams( m_floods, m_cam, m_light, c.m_settings.m_graphics );   // the floodlights through the haze (at night)
    };
    r.setPanorama( m_resort->m_panorama, m_panoramaY, m_resort->m_panoramaTurn );
    r.shadowPass( at, 30.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( m_x0 - 20.0f, m_xEnd + 30.0f, 60.0f, 70.0f );
    r.setFloods( m_floods );
    r.setSnowWear( 0.25f + 0.18f * static_cast<float>( m_event.round() ) + 0.10f * static_cast<float>( m_event.attempt() ) );
    r.setMarks( -1000.0f, 0.0f, 0.0f, 0.0f );
    const float h = m_phase == PhaseE::AIR ? std::max( m_pos.y - groundY( m_pos.x ), 0.0f ) : at.y - groundY( at.x );
    r.setShadow( { at.x, groundY( at.x ) + 0.05f, at.z }, { 1.0f, 0.0f, 0.0f }, { 0.9f + 0.03f * h, 0.5f + 0.02f * h }, 0.5f * clampf( 1.0f - h / 30.0f, 0.3f, 1.0f ) );
    r.setSubject( at );
    scene( false );
    if ( ( m_phase == PhaseE::RIDE || m_phase == PhaseE::JIB ) && !m_replay.on() )
        r.setMotionBlur( speedBlur( m_v, 8.0f, 20.0f, 0.25f ) );
    if ( m_replay.on() && c.m_settings.m_graphics >= 1 ) r.setMotionBlur( m_replay.blur() );   // the super slow motion
    if ( m_phase == PhaseE::AIR && m_air.left() < 1.2f && !m_air.landTapped() )
        drawCueRing3D( m_air.setup().m_distance, m_z, groundY( m_air.setup().m_distance ) + 0.05f, m_air.left(), 1.0f, false,
                       [this]( float x, float ) { return groundY( x ) + 0.05f; } );
    r.end();
    drawHud( c );
}

}   // namespace coldgold
