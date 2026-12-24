/**
 * @file BigAirSite.cpp
 * @brief The big air venues (five scaffold ramps in cities at night, nine kickers in resorts of the pool) and their
 *        scenery: the lane, the steel, the stands and the crowd, the lamps, the resort's dressing; and the frame's drawing.
 * @author Rene Weller
 */
#include "BigAir.h"

#include "Boards.h"
#include "BigAirInternal.h"
#include "Lang.h"
#include "Physics.h"


namespace coldgold
{

const std::vector<BigAirVenueS> &bigAirVenues()
{
    // name, resort, light, style, seed, speed at the lip, in-run slope, lip angle, landing slope, lip above the landing's top,
    // landing length. The cities' ramps are the big ones; the hill kickers are smaller and softer.
    static const std::vector<BigAirVenueS> v = {
        { "Stadionring", "metropol_nord", W_NIGHT, BigAirStyleE::STADIUM, 3, 23.0f, 31.0f, 33.0f, 37.0f, 3.0f, 32.0f,
          "Ger\xC3\xBC" "stturm im Stadion, Flutlicht, Trib\xC3\xBC" "nen rundum", "scaffold ramp in the stadium, floodlights, stands all round" },
        { "Hochhausschlucht", "lakefront_city", W_NIGHT, BigAirStyleE::TOWERS, 5, 22.5f, 30.0f, 32.0f, 36.0f, 3.2f, 30.0f,
          "Ger\xC3\xBC" "st zwischen Hochh\xC3\xA4usern, Leuchtreklame", "scaffold between high-rises, neon signs" },
        { "Hafenkante", "ytterhavn", W_NIGHT, BigAirStyleE::HARBOUR, 9, 23.5f, 32.0f, 34.0f, 38.0f, 3.0f, 34.0f,
          "Rampe am Kai, Kr\xC3\xA4ne und Container", "ramp on the quay, cranes and containers" },
        { "Kuppelplatz", "kitamachi_dome", W_NIGHT, BigAirStyleE::DOME, 12, 22.0f, 30.0f, 31.0f, 36.0f, 2.8f, 30.0f,
          "vor der leuchtenden Kuppel, ein Ring aus Bannern", "in front of the lit dome, a ring of banners" },
        { "Gleisfeld", "eisenbach", W_NIGHT, BigAirStyleE::TOWERS, 17, 21.5f, 29.0f, 30.0f, 35.0f, 3.0f, 28.0f,
          "kleine Stadtrampe \xC3\xBC" "ber dem alten Bahnhofsplatz", "a small city ramp over the old station square" },
        { "Gipfelkante", "silberjoch", W_DAY, BigAirStyleE::MOUNTAIN, 21, 21.5f, 27.0f, 31.0f, 36.0f, 2.6f, 30.0f,
          "Kicker unter Gletschern, blauer Himmel", "a kicker under glaciers, a blue sky" },
        { "Rosenspitz", "cima_rosada", W_SUNSET, BigAirStyleE::MOUNTAIN, 25, 21.0f, 26.0f, 30.0f, 35.0f, 2.5f, 28.0f,
          "rosa T\xC3\xBCrme im Abendlicht", "pink spires in the evening light" },
        { "Moosbuckel", "kaltenmoos", W_SNOW, BigAirStyleE::MOUNTAIN, 29, 20.5f, 25.0f, 29.0f, 34.0f, 2.5f, 28.0f,
          "kleiner Kicker im Schneefall, gut zum Lernen", "a small kicker in the snowfall, good for learning" },
        { "Adlerkamm", "eagle_ridge", W_DAY, BigAirStyleE::MOUNTAIN, 33, 22.5f, 28.0f, 33.0f, 37.0f, 3.0f, 32.0f,
          "gro\xC3\x9F" "er Kicker in den Rockies", "a big kicker in the Rockies" },
        { "Nebelgrat", "kasumidake", W_FOG, BigAirStyleE::MOUNTAIN, 37, 21.5f, 27.0f, 31.0f, 36.0f, 2.6f, 30.0f,
          "Nebel \xC3\xBC" "ber dem Tal, Pagoden am Hang", "fog over the valley, pagodas on the slope" },
        { "Polarhang", "kaamosvaara", W_SUNRISE, BigAirStyleE::MOUNTAIN, 41, 21.0f, 26.0f, 30.0f, 35.0f, 2.6f, 28.0f,
          "tiefes Morgenrot \xC3\xBC" "ber den Fjells", "a deep red dawn over the fells" },
        { "Kupferpass", "cedar_flats", W_CHANGING, BigAirStyleE::MOUNTAIN, 45, 22.0f, 27.0f, 32.0f, 36.0f, 2.8f, 30.0f,
          "Sonne und Wolken auf 2400 m", "sun and clouds at 2400 m" },
        { "Sternh\xC3\xBC" "gel", "hoshigaoka", W_SUNSET, BigAirStyleE::MOUNTAIN, 49, 21.5f, 27.0f, 31.0f, 35.0f, 2.6f, 30.0f,
          "Abendglut \xC3\xBC" "ber den Tempeld\xC3\xA4" "chern", "evening glow over the temple roofs" },
        { "Hochmesa", "mesa_alta", W_DAY, BigAirStyleE::MOUNTAIN, 53, 22.0f, 28.0f, 32.0f, 36.0f, 2.8f, 32.0f,
          "d\xC3\xBCnne Luft, Tafelberge am Horizont", "thin air, mesas on the horizon" },
    };
    return v;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scenery.

void BigAir::buildMeshes()
{
    m_fx.tracks().clear();
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    const bool  night = m_light.m_night > 0.5f;
    const bool  mountain = !m_scaffold;
    Rng         rng( 31u + m_spec.m_seed * 17u );

    // The lane: the in-run with the lip, then the landing hill and the outrun (the gap between is left to the ground).
    MeshBuilder piste;
    auto        pisteVertex = [&]( float x, float v )
    {
        const float   hw = halfWidth( x ), z = v * hw, a = slopeAt( x ) * DegToRad;
        const Vector3 n = { std::sin( a ), std::cos( a ), 0.0f };
        piste.vertex2( { x, groundY( x ), z }, n, snow, { x, z }, { hw, 0.0f } );
    };
    const int across = m_gfx >= 1 ? 8 : 4;
    auto      strip = [&]( float xa0, float xb0, float fine, float coarse )
    {
        for ( float x = xa0; x < xb0; )
        {
            const bool  bend = ( x > -BigAirKickerLength - 2.0f && x < 2.0f ) || ( x > m_deck - 2.0f && x < m_deck + 6.0f ) ||
                               ( x > m_deck + m_spec.m_landLen - 2.0f && x < m_deck + m_spec.m_landLen + 20.0f );
            const float st = bend ? fine : coarse;
            const float xa = x, xb = std::min( x + st, xb0 );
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
    };
    strip( m_startX - 7.0f, 0.0f, m_gfx >= 1 ? 0.5f : 1.0f, m_gfx >= 1 ? 2.5f : 5.0f );
    strip( m_deck, m_xEnd - 1.0f, m_gfx >= 1 ? 0.7f : 1.4f, m_gfx >= 1 ? 2.5f : 5.0f );
    m_snow = piste.build();

    // The ground beside the lane (and in the gap): a grid with rows closer to the lane.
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
        sides.vertex( { x, terrainY( x, z ) - 0.02f, z }, n, mixColor( snow, { 118, 114, 120, 255 }, rock * 0.8f ) );
    };
    // (The first row starts at the lane's edge: it began 0.6 m outside once, and through the slit the kickers' flanks
    // were seen from inside.)
    const float beside[] = { -1.2f, 0.8f, 2.0f, 4.0f, 7.0f, 11.0f, 17.0f, 26.0f, 40.0f, 60.0f, 90.0f };
    const int   rows = static_cast<int>( sizeof( beside ) / sizeof( beside[0] ) );
    const float step = m_gfx >= 1 ? 2.0f : 4.0f;
    for ( float x = m_startX - 7.0f; x < m_xEnd - 1.0f; )
    {
        const bool  bend = x > -4.0f && x < m_deck + 12.0f;
        const float st = bend ? ( m_gfx >= 1 ? 1.0f : 2.0f ) : step * 1.6f;
        const float xa = x, xb = std::min( x + st, m_xEnd - 1.0f );
        for ( float sd : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < rows; ++j )
            {
                // On a scaffold the in-run stands free on its steel: its first row would hang from the lane's edge down
                // to the floor, a curtain of snow that hid the lattice from the side and was seen from behind from the
                // lane (it vanished there and showed the floor anyway).
                if ( m_scaffold && j == 0 && xa < 0.0f ) continue;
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
        // The gap: its floor between the lip and the landing hill, and the kicker's front wall under the lip.
        if ( xb > 0.0f && xa < m_deck )
        {
            const float a0 = std::max( xa, 0.0f ), b0 = std::min( xb, m_deck );
            const float hw = halfWidth( 0.5f * ( a0 + b0 ) ), y = groundY( 0.5f * ( a0 + b0 ) );
            sides.quad( { a0, y, -hw }, { a0, y, hw }, { b0, y, hw }, { b0, y, -hw }, scaleColor( snow, 0.9f ) );
        }
        x = xb;
    }
    {
        // The front of the kicker: a wall from the lip down to the floor of the gap, and the same under the landing hill's top.
        const float hw = halfWidth( 0.0f ), y0 = groundY( 0.5f ), y1 = m_yLip;
        sides.quad( { 0.0f, y0, hw }, { 0.0f, y0, -hw }, { 0.0f, y1, -hw }, { 0.0f, y1, hw }, scaleColor( snow, 0.85f ) );
        const float hd = halfWidth( m_deck );
        sides.quad( { m_deck, groundY( m_deck - 1.0f ), -hd }, { m_deck, groundY( m_deck - 1.0f ), hd }, { m_deck, m_yDeck, hd }, { m_deck, m_yDeck, -hd },
                    scaleColor( snow, 0.85f ) );
    }
    m_sides = sides.build();

    // The valley round about: a coarse grid, sunk where the finer meshes lie (a city's floor is flat).
    MeshBuilder far;
    const float cell = mountain ? 60.0f : 90.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = mountain ? terrainY( x, z ) : -0.25f;
        if ( mountain && std::fabs( z ) < halfWidth( clampf( x, m_x0, m_xEnd - 1.0f ) ) + 90.0f && x > m_x0 && x < m_xEnd ) y -= 12.0f;
        return y;
    };
    for ( float x = -900.0f; x < 1000.0f; x += cell )
        for ( float z = -1200.0f; z < 1200.0f; z += cell )
        {
            const Vector3 p[4] = { { x, farY( x, z ), z }, { x + cell, farY( x + cell, z ), z }, { x + cell, farY( x + cell, z + cell ), z + cell }, { x, farY( x, z + cell ), z + cell } };
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const float woods = mountain ? smooth01( ( fbm( p[o].x * 0.003f + 1.0f, p[o].z * 0.003f ) - 0.45f ) * 5.0f ) : 0.0f;
                far.vertex( p[o], { 0.0f, 1.0f, 0.0f }, mixColor( snow, { 56, 72, 64, 255 }, woods * 0.8f ) );
            }
        }
    m_far = far.build();
    m_panoramaY = panoramaGround( { 0.0f, groundY( m_deck ) + 25.0f, 0.0f }, 1150.0f,
                                  [&]( float x, float z ) { return x > -900.0f && x < 1000.0f && std::fabs( z ) < 1200.0f ? farY( x, z ) : -1e6f; } );

    // The steel: the scaffold under the in-run, the start deck, the judges' tower, masts, stands, the venue's own pieces.
    MeshBuilder steelMesh, lamps, marks, signs;
    const Color steel = { 118, 124, 136, 255 }, dark = { 40, 42, 50, 255 }, wood = { 150, 102, 64, 255 }, red = { 200, 30, 40, 255 };
    const Color blue = { 30, 70, 190, 255 }, green = { 30, 140, 70, 255 };
    if ( m_scaffold )
    {
        // The ramp rests on a lattice of steel: posts either side every seven metres, cross beams every eight metres up,
        // diagonals between them, a rail along each edge of the lane.
        const float hw = halfWidth( -20.0f ) + 0.5f;
        for ( float x = m_startX; x < -0.5f; x += 7.0f )
        {
            const float xe = std::min( x + 7.0f, -0.5f );
            const float y0 = groundY( x ) - 0.8f, y1 = groundY( xe ) - 0.8f;
            for ( float sd : { -1.0f, 1.0f } )
            {
                steelMesh.tube( { x, 0.0f, sd * hw }, { x, y0, sd * hw }, 0.16f, 6, steel );
                steelMesh.tube( { x, y0, sd * hw }, { xe, y1, sd * hw }, 0.12f, 6, steel );   // the rail of the deck
                for ( float h = 8.0f; h < y0; h += 8.0f )
                {
                    steelMesh.tube( { x, h, sd * hw }, { xe, std::min( h + 8.0f, y1 ), sd * hw }, 0.08f, 5, steel );   // the diagonal
                    steelMesh.tube( { x, h, -hw }, { x, h, hw }, 0.09f, 5, steel );                                    // the cross beam
                }
            }
            steelMesh.tube( { x, y0, -hw }, { x, y0, hw }, 0.12f, 6, steel );
        }
        // The deck under the lane, the side walls of the ramp: from the start deck down (it rose behind the start once,
        // a dark slope above the start deck), the deck seen from below, the walls from the sides.
        for ( float x = m_startX; x < 0.0f; x += 4.0f )
        {
            const float xe = std::min( x + 4.0f, 0.0f ), hwl = halfWidth( x ) + 0.3f;
            const float ya = groundY( x ), yb = groundY( xe );
            steelMesh.quadFacing( { x, ya - 0.7f, -hwl }, { x, ya - 0.7f, hwl }, { xe, yb - 0.7f, hwl }, { xe, yb - 0.7f, -hwl }, { 0.0f, -1.0f, 0.0f }, dark );
            steelMesh.quadFacing( { x, ya, hwl }, { xe, yb, hwl }, { xe, yb - 0.7f, hwl }, { x, ya - 0.7f, hwl }, { 0.0f, 0.0f, 1.0f }, steel );
            steelMesh.quadFacing( { x, ya - 0.7f, -hwl }, { xe, yb - 0.7f, -hwl }, { xe, yb, -hwl }, { x, ya, -hwl }, { 0.0f, 0.0f, -1.0f }, steel );
            // The walls' tops: the strip between the lane's snow and the wall closed (it looked down to the floor).
            for ( float sd : { -1.0f, 1.0f } )
            {
                const float in = sd * halfWidth( x ), ine = sd * halfWidth( xe );
                steelMesh.quadFacing( { x, ya, in }, { xe, yb, ine }, { xe, yb, sd * hwl }, { x, ya, sd * hwl }, { 0.0f, 1.0f, 0.0f }, steel );
            }
            // A rail on the deck's edge.
            for ( float sd : { -1.0f, 1.0f } )
                steelMesh.tube( { x, ya + 0.9f, sd * hwl }, { xe, yb + 0.9f, sd * hwl }, 0.04f, 4, { 230, 230, 236, 255 } );
        }
        // The start deck: a platform with a gate, level with the start (its top stood a few metres higher once, at the
        // height of the ramp four metres further up: it hid the rider from the camera behind him), on posts.
        {
            const float y = groundY( m_startX );
            steelMesh.box( { m_startX - 4.5f, y - 0.4f, 0.0f }, { 4.0f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 3.4f }, dark );
            for ( float sd : { -1.0f, 1.0f } ) steelMesh.tube( { m_startX - 8.0f, 0.0f, sd * 3.0f }, { m_startX - 8.0f, y - 0.8f, sd * 3.0f }, 0.16f, 6, steel );
            for ( float sd : { -1.0f, 1.0f } ) steelMesh.tube( { m_startX - 1.0f, y, sd * 2.6f }, { m_startX - 1.0f, y + 3.4f, sd * 2.6f }, 0.1f, 6, red );
            steelMesh.tube( { m_startX - 1.0f, y + 3.4f, -2.6f }, { m_startX - 1.0f, y + 3.4f, 2.6f }, 0.1f, 6, red );
            lamps.box( { m_startX - 1.0f, y + 3.2f, 0.0f }, { 0.03f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 2.4f }, { 255, 230, 160, 255 } );
        }
        // The pit under the gap: a dark shaft, the kicker's wall in steel.
        steelMesh.box( { 0.1f, 0.5f * m_yLip, 0.0f }, { 0.1f, 0, 0 }, { 0, 0.5f * m_yLip, 0 }, { 0, 0, halfWidth( 0.0f ) + 0.3f }, scaleColor( steel, 0.8f ) );
    }
    else
    {
        // A hill's kicker: a start hut at the top, the lane marked, wooden steps at the start. The hut stands back from
        // the start, behind the camera that looks down the lane while the trick is called (5.5 m behind the rider: it
        // stood inside the hut, under its roof).
        const float hut = m_startX - 9.0f;
        const float y = groundY( hut + 1.0f );
        steelMesh.box( { hut, y + 1.6f, 0.0f }, { 2.4f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 3.4f }, wood );
        steelMesh.box( { hut, y + 3.4f, 0.0f }, { 2.9f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 4.0f }, dark );
        steelMesh.box( { hut + 2.45f, y + 1.8f, 0.0f }, { 0.04f, 0, 0 }, { 0, 0.7f, 0 }, { 0, 0, 2.4f }, { 60, 90, 130, 255 } );
    }
    // Dye lines: along the in-run's edges, the lip red, lines across the landing hill every four metres.
    for ( float x = m_startX; x < -0.6f; x += 2.5f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( halfWidth( x ) - 0.35f ), xe = std::min( x + 1.4f, -0.6f );
            marks.quad( { x, groundY( x ) + 0.03f, z + 0.05f }, { xe, groundY( xe ) + 0.03f, z + 0.05f }, { xe, groundY( xe ) + 0.03f, z - 0.05f },
                        { x, groundY( x ) + 0.03f, z - 0.05f }, blue );
        }
    {
        const float hw = halfWidth( 0.0f );
        marks.quad( { -0.5f, groundY( -0.5f ) + 0.03f, hw }, { 0.0f, m_yLip + 0.03f, hw }, { 0.0f, m_yLip + 0.03f, -hw }, { -0.5f, groundY( -0.5f ) + 0.03f, -hw }, red );
    }
    for ( float x = m_deck + 1.0f; x < m_deck + m_spec.m_landLen + 14.0f; x += 4.0f )
    {
        const Color col = x < m_deck + 2.0f ? red : x > m_deck + m_spec.m_landLen + 2.0f ? green : blue;
        const float hw = halfWidth( x ) - 0.6f, y = groundY( x ) + 0.03f, a = slopeAt( x ) * DegToRad;
        const float dx = 0.08f * std::cos( a ), dy = -0.08f * std::sin( a );
        for ( float z = -hw; z < hw; z += 2.0f )
        {
            const float ze = std::min( z + 1.3f, hw );
            marks.quad( { x - dx, y - dy, z }, { x - dx, y - dy, ze }, { x + dx, y + dy, ze }, { x + dx, y + dy, z }, col );
        }
    }

    // The venue's frame: stands on both sides of the landing, boards, the judges' tower, the masts, the banners.
    std::vector<SpectatorS> crowd;
    std::vector<Vector3>    spots, look;
    const float             standA = m_deck - 6.0f, standB = m_deck + m_spec.m_landLen + 26.0f;
    const Vector3           watch = { m_deck + 14.0f, groundY( m_deck + 14.0f ) + 6.0f, 0.0f };
    for ( float sd : { -1.0f, 1.0f } )
        for ( int row = 0; row < standRows(); ++row )
        {
            const float z = sd * standZ( row );
            const float tall = 0.55f * static_cast<float>( row + 1 ) + 0.9f;   // to the top from 0.8 m in the ground (the slope bends under a piece)
            // A city's stand stands level on the floor in one piece; a mountain's follows the slope in short pieces, so that
            // none rises from the falling hill as a wall in front of the cameras.
            const float piece = mountain ? 3.0f : standB - standA;
            for ( float xa = standA; xa < standB - 0.01f; xa += piece )
            {
                const float   xb = std::min( xa + piece, standB );
                const Vector3 a = { xa, standTop( row, xa ), z }, b = { xb, standTop( row, xb ), z };
                steelMesh.box( ( a + b ) * 0.5f - Vector3{ 0.0f, 0.5f * tall, 0.0f }, ( b - a ) * 0.5f, { 0, 0.5f * tall, 0 }, { 0, 0, 0.5f },
                               { 168, 168, 174, 255 } );
            }
            for ( float x = standA + 1.0f; x < standB - 1.0f; x += 0.8f )
                if ( rng.uniform() < 0.85f ) addSpectator( crowd, { x, standTop( row, x ), z }, watch, rng );
        }
    // A roof over each stand in the stadium; the dome's ring of banners; the harbour's cranes and containers.
    if ( m_spec.m_style == BigAirStyleE::STADIUM )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float xm = 0.5f * ( standA + standB ), z = sd * ( halfWidth( xm ) + 4.0f + groundY( m_deck + 4.0f ) / 1.3f + 4.5f );
            steelMesh.box( { xm, 14.0f, z + sd * 1.5f }, { 0.5f * ( standB - standA ) + 2.0f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, 6.0f }, dark );
            for ( float x = standA; x <= standB; x += 14.0f ) steelMesh.tube( { x, 0.0f, z + sd * 6.5f }, { x, 14.0f, z + sd * 6.5f }, 0.25f, 6, steel );
            lamps.box( { xm, 13.65f, z + sd * 1.5f }, { 0.5f * ( standB - standA ), 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 5.0f }, { 255, 244, 214, 255 } );
        }
    if ( m_spec.m_style == BigAirStyleE::HARBOUR )
    {
        for ( int i = 0; i < 26; ++i )
        {
            const float x = rng.range( m_deck - 30.0f, m_deck + 110.0f ), z = ( rng.uniform() < 0.5f ? -1.0f : 1.0f ) * rng.range( 36.0f, 70.0f );
            const Color cols[4] = { { 200, 60, 40, 255 }, { 40, 90, 160, 255 }, { 230, 170, 40, 255 }, { 50, 130, 90, 255 } };
            for ( int k = 0; k < 1 + static_cast<int>( rng.uniform() * 3.0f ); ++k )
                steelMesh.box( { x, 1.3f + 2.6f * static_cast<float>( k ), z }, { 6.0f, 0, 0 }, { 0, 1.3f, 0 }, { 0, 0, 1.25f }, cols[rng.below( 4 )] );
        }
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float x = m_deck + 60.0f, z = sd * 52.0f;
            for ( float dxs : { -4.0f, 4.0f } ) steelMesh.tube( { x + dxs, 0.0f, z }, { x + dxs, 38.0f, z }, 0.5f, 6, { 220, 120, 30, 255 } );
            steelMesh.tube( { x - 30.0f, 38.0f, z }, { x + 20.0f, 38.0f, z }, 0.6f, 6, { 220, 120, 30, 255 } );
            lamps.box( { x - 30.0f, 38.0f, z }, { 0.2f, 0.2f, 0.2f }, { 0, 0.2f, 0 }, { 0, 0, 0.2f }, { 255, 80, 60, 255 } );
        }
    }
    if ( m_spec.m_style == BigAirStyleE::DOME )
    {
        // The dome behind the outrun: a ring of lit panels on a drum, a lit crown.
        const float x = m_xEnd + 40.0f;
        steelMesh.frustum( { x, 0.0f, 0.0f }, 24.0f, 44.0f, 44.0f, 24, { 150, 156, 170, 255 }, { 150, 156, 170, 255 } );
        steelMesh.frustum( { x, 24.0f, 0.0f }, 20.0f, 44.0f, 6.0f, 24, { 190, 196, 208, 255 }, { 220, 226, 236, 255 }, true );
        for ( int k = 0; k < 24; ++k )
        {
            const float a = 2.0f * Pi * static_cast<float>( k ) / 24.0f;
            lamps.box( { x - 44.2f * std::cos( a ), 14.0f, 44.2f * std::sin( a ) }, { 0.1f, 0, 0 }, { 0, 7.0f, 0 }, { 0, 0, 0.9f }, { 120, 200, 255, 255 } );
        }
    }
    // The judges' tower and the TV tower beside the landing.
    {
        const float x = m_deck + 6.0f, z = -( halfWidth( x ) + ( m_scaffold ? groundY( x ) / 1.3f + 3.0f : 6.0f ) );
        const float g = terrainY( x, z ) - 0.5f, tall = 9.0f;
        steelMesh.box( { x, g + tall * 0.5f, z }, { 4.5f, 0, 0 }, { 0, tall * 0.5f, 0 }, { 0, 0, 2.6f }, { 210, 210, 204, 255 } );
        steelMesh.box( { x, g + tall - 1.6f, z + 2.62f }, { 4.2f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.04f }, { 40, 64, 96, 255 } );
        steelMesh.box( { x, g + tall + 0.2f, z }, { 5.0f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 3.2f }, { 70, 72, 82, 255 } );
        lamps.box( { x, g + tall - 1.6f, z + 2.66f }, { 4.0f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.01f }, { 255, 236, 200, 255 } );
    }
    // Sponsors' boards along the lane's edges and the outrun, the result banner at the end.
    int seg = 0;
    for ( float x = m_deck; x < m_xEnd - 12.0f; x += 3.0f, ++seg )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float za = sd * ( halfWidth( x ) + 0.5f ), zb = sd * ( halfWidth( x + 3.0f ) + 0.5f );
            addSign( signs, { x, groundY( x ) + 0.1f, za }, { x + 3.0f, groundY( x + 3.0f ) + 0.1f, zb }, { 0.0f, 0.85f, 0.0f },
                     signCell( SignE::SPONSOR, venueSponsor( m_spec.m_seed, seg / 2 + ( sd > 0 ? 3 : 0 ) ) ) );
        }
    {
        const float x = m_xEnd - 6.0f, g = groundY( x );
        steelMesh.box( { x, g + 6.5f, 0.0f }, { 0.3f, 0, 0 }, { 0, 3.0f, 0 }, { 0, 0, 7.5f }, dark );
        for ( float z : { -6.0f, 6.0f } ) steelMesh.tube( { x + 0.4f, g - 0.5f, z }, { x + 0.4f, g + 3.6f, z }, 0.25f, 6, steel );
        lamps.box( { x - 0.32f, g + 6.9f, 0.0f }, { 0.01f, 0, 0 }, { 0, 2.0f, 0 }, { 0, 0, 6.8f }, { 40, 60, 110, 255 } );
        addSign( signs, { x - 0.32f, g + 4.0f, 6.6f }, { x - 0.32f, g + 4.0f, -6.6f }, { 0.0f, 1.65f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
    }
    // The floodlights: masts along both sides, the heads turned to the lane.
    m_floods.clear();
    for ( float x : { m_deck - 16.0f, m_deck + 4.0f, m_deck + 24.0f, m_deck + 44.0f, m_deck + 66.0f } )
        for ( float sd : { -1.0f, 1.0f } )
        {
            // (on a mountain behind the stands and the camera towers, not among the people)
            const float z = sd * ( m_scaffold ? halfWidth( x ) + groundY( x ) / 1.3f + 9.0f : standZ( standRows() - 1 ) + 6.0f ), g = terrainY( x, z );
            steelMesh.tube( { x, g - 0.5f, z }, { x, g + 26.0f, z }, 0.22f, 6, steel );
            steelMesh.box( { x, g + 26.3f, z }, { 1.4f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.3f }, { 70, 72, 80, 255 } );
            for ( int i = 0; i < 3; ++i )
                lamps.box( { x - 0.9f + 0.9f * static_cast<float>( i ), g + 26.3f, z - sd * 0.32f }, { 0.38f, 0, 0 }, { 0, 0.38f, 0 }, { 0, 0, 0.02f },
                           { 255, 246, 220, 255 } );
            m_floods.push_back( { { x, g + 26.3f, z - sd * 0.4f }, { x + 3.0f, groundY( x + 3.0f ), sd * halfWidth( x ) * 0.3f }, 9.0f } );
        }
    // The fans in front of the boards.
    for ( float x = m_deck + 2.0f; x < m_xEnd - 10.0f; x += 2.6f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( halfWidth( x ) + 2.0f );
            spots.push_back( { x + rng.range( -0.6f, 0.6f ), groundY( x ), z } );
            look.push_back( watch );
        }
    m_fans.build( spots, 11u + m_spec.m_seed, look, crowd );
    m_steel = steelMesh.build();
    m_marks = marks.build();
    m_signs = signs.build();
    m_lamps = lamps.build();

    // The resort's village, lifts, forest, towers round the lane (the lane, the stands and the start kept free).
    {
        DressAreaS area;
        const float cx = m_deck + 30.0f;
        area.m_centre = { cx, terrainY( cx, 0.0f ), 0.0f };
        area.m_view = area.m_centre;
        area.m_inner = 55.0f;
        area.m_radius = mountain ? 620.0f : 420.0f;
        area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
        std::vector<Vector2> path;
        for ( float x = m_startX - 20.0f; x <= m_xEnd; x += 25.0f ) path.push_back( { x, 0.0f } );
        area.keepOutPath( path, m_scaffold ? 52.0f : 30.0f );
        area.keepOutBox( { 0.5f * ( standA + standB ), 0.0f }, 0.5f * ( standB - standA ) + 10.0f, 44.0f );
        if ( m_spec.m_style == BigAirStyleE::DOME ) area.keepOutBox( { m_xEnd + 40.0f, 0.0f }, 56.0f, 56.0f );
        if ( m_spec.m_style == BigAirStyleE::HARBOUR ) area.keepOutBox( { m_deck + 40.0f, 0.0f }, 90.0f, 80.0f );
        m_dress.build( *m_resort, area, m_gfx, night, m_spec.m_seed );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The picture.

void BigAir::draw( SportContextS &c )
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
        r.draw( m_snow, m_scaffold ? SurfaceE::SNOW : SurfaceE::PISTE );
        r.draw( m_marks, SurfaceE::PLAIN );
        r.draw( m_steel, SurfaceE::BUILT );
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
    r.shadowPass( at, 34.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( m_startX - 30.0f, m_xEnd + 40.0f, 80.0f, 90.0f );
    r.setFloods( m_floods );
    r.setSnowBuilt( m_scaffold );
    r.setSnowWear( 0.25f + 0.18f * static_cast<float>( m_event.round() ) + 0.10f * static_cast<float>( m_event.attempt() ) );
    r.setMarks( -1000.0f, 0.0f, 0.0f, 0.0f );
    const float h = m_phase == PhaseE::AIR || m_replay.on() ? std::max( at.y - groundY( at.x ), 0.0f ) : 0.0f;
    r.setShadow( { at.x, groundY( at.x ) + 0.05f, at.z }, { 1.0f, 0.0f, 0.0f }, { 0.9f + 0.03f * h, 0.5f + 0.02f * h }, 0.5f * clampf( 1.0f - h / 30.0f, 0.3f, 1.0f ) );
    r.setSubject( at );
    const bool riding = m_phase == PhaseE::INRUN;
    scene( false );
    if ( riding && !m_replay.on() ) r.setMotionBlur( speedBlur( m_v, 9.0f, 21.0f, 0.30f ) );
    if ( m_replay.on() && c.m_settings.m_graphics >= 1 ) r.setMotionBlur( m_replay.blur() );   // the super slow motion
    if ( m_phase == PhaseE::AIR && m_air.left() < 1.2f && !m_air.landTapped() )
        drawCueRing3D( m_air.setup().m_distance, 0.0f, groundY( m_air.setup().m_distance ) + 0.05f, m_air.left(), 1.0f, false,
                       [this]( float x, float ) { return groundY( x ) + 0.05f; } );
    r.end();
    drawHud( c );
}

}   // namespace coldgold
