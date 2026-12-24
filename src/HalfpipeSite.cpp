/**
 * @file HalfpipeSite.cpp
 * @brief The halfpipe venues (fourteen superpipes in resorts of the pool: day and night, snowfall, sunset, fog, different
 *        lengths and wall heights) and their scenery: the pipe's snow with the cutter's grooves, the decks, the stands and
 *        the crowd on both lips, the judges' tower, the masts, the resort's dressing; and the frame's drawing.
 * @author Rene Weller
 */
#include "Halfpipe.h"

#include "Boards.h"
#include "Lang.h"
#include "Physics.h"


namespace coldgold
{

const std::vector<PipeVenueS> &pipeVenues()
{
    // name, resort, light, seed, length, radius, vertical bit, flat bottom, fall, hits. Walls from 5.7 to 6.9 m.
    static const std::vector<PipeVenueS> v = {
        { "Silberrinne", "silberjoch", W_DAY, 3, 180.0f, 6.4f, 0.5f, 6.5f, 17.0f, 6, "blauer Himmel, Gletscher am Rand", "a blue sky, glaciers at the rim" },
        { "Mondrinne", "havrelund", W_NIGHT, 5, 170.0f, 6.2f, 0.5f, 6.0f, 16.0f, 6, "Flutlicht \xC3\xBC" "ber dem zugefrorenen See", "floodlights over the frozen lake" },
        { "Flockenrinne", "kaltenmoos", W_SNOW, 7, 160.0f, 5.8f, 0.45f, 5.5f, 17.0f, 5, "Schneefall, kurze Rinne, gut zum Lernen", "snowfall, a short pipe, good for learning" },
        { "Abendrinne", "cima_rosada", W_SUNSET, 9, 175.0f, 6.6f, 0.55f, 6.5f, 17.0f, 6, "Abendrot auf den Dolomiten", "sunset on the Dolomites" },
        { "Polarrinne", "kaamosvaara", W_SUNRISE, 11, 150.0f, 5.8f, 0.4f, 5.0f, 16.0f, 5, "tiefes Morgenrot, kurz und steil", "a deep red dawn, short and steep" },
        { "Adlerpipe", "eagle_ridge", W_DAY, 13, 185.0f, 6.8f, 0.6f, 7.0f, 18.0f, 6, "die gro\xC3\x9F" "e Rinne der Rockies", "the big pipe of the Rockies" },
        { "Zedernrinne", "cedar_flats", W_CHANGING, 15, 170.0f, 6.4f, 0.5f, 6.0f, 17.0f, 6, "Sonne und Wolken, d\xC3\xBC" "nne Luft", "sun and clouds, thin air" },
        { "Gezeitenpipe", "tidewater_peak", W_SNOW, 17, 165.0f, 6.0f, 0.5f, 6.0f, 17.0f, 6, "feuchter Schnee, Regenwald am Hang", "wet snow, rain forest on the slope" },
        { "Nebelrinne", "kasumidake", W_FOG, 19, 150.0f, 5.8f, 0.45f, 5.5f, 16.0f, 5, "Nebel im Tal, Pagoden am Rand", "fog in the valley, pagodas at the rim" },
        { "Yukirinne", "yukigamine", W_DAY, 21, 175.0f, 6.5f, 0.55f, 6.0f, 17.0f, 6, "Zedernw\xC3\xA4lder und blauer Himmel", "cedar forests and a blue sky" },
        { "Tafelpipe", "mesa_alta", W_DAY, 23, 180.0f, 7.0f, 0.6f, 7.0f, 18.0f, 6, "die h\xC3\xB6" "chste Rinne, 2600 m", "the highest pipe, 2600 m" },
        { "Lichterrinne", "les_sapins", W_NIGHT, 25, 165.0f, 6.2f, 0.5f, 6.0f, 17.0f, 6, "Nachtrinne im Jura, Flutlicht", "a night pipe in the Jura, floodlights" },
        { "Fjordpipe", "blaafjell", W_SUNSET, 27, 155.0f, 6.0f, 0.5f, 5.8f, 16.0f, 5, "Abendlicht \xC3\xBC" "ber dem Fjord", "evening light over the fjord" },
        { "Buchenrinne", "bukovy_hreben", W_NIGHT, 29, 160.0f, 6.0f, 0.5f, 6.0f, 17.0f, 5, "Nacht \xC3\xBC" "ber den Buchenw\xC3\xA4ldern", "night over the beech woods" },
    };
    return v;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scenery.

void Halfpipe::buildMeshes()
{
    m_fx.tracks().clear();
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    const bool  night = m_light.m_night > 0.5f;
    const float alpha = m_spec.m_slope * DegToRad, ca = std::cos( alpha ), sa = std::sin( alpha );
    const float L = m_spec.m_length;
    Rng         rng( 61u + m_spec.m_seed * 19u );
    auto        W = [&]( float x, float y, float z ) { return Vector3{ x * ca + y * sa, -x * sa + y * ca, z }; };

    // The pipe's snow: a grid along its length and across its profile (the cutter's grooves are the surface's own).
    std::vector<float> rows;
    for ( float s = -m_sLip; s < m_sLip - 0.01f; )
    {
        rows.push_back( s );
        const float a = std::fabs( s );
        s += a < 0.5f * m_spec.m_flat - 0.01f ? ( m_gfx >= 1 ? 1.6f : 3.0f ) : ( m_gfx >= 1 ? 0.55f : 1.0f );
    }
    rows.push_back( m_sLip );
    MeshBuilder piste;
    auto        vert = [&]( float x, float s )
    {
        float z, y, a;
        profile( s, z, y, a );
        const float sg = s < 0.0f ? -1.0f : 1.0f;
        const Vector3 n = W( 0.0f, std::cos( a ), -std::sin( a ) * sg );
        piste.vertex2( W( x, y, z ), n, snow, { x, s }, { 90.0f, 0.0f } );
    };
    const float xStart = -14.0f, xEnd = L + 30.0f, dx = m_gfx >= 1 ? 2.0f : 4.0f;
    for ( float x = xStart; x < xEnd; x += dx )
        for ( size_t j = 0; j + 1 < rows.size(); ++j )
        {
            const float a = rows[j], b = rows[j + 1], x1 = x + dx;
            vert( x, a );
            vert( x1, b );
            vert( x1, a );
            vert( x, a );
            vert( x, b );
            vert( x1, b );
        }
    m_snow = piste.build();

    // The decks and the banks outside the lips, in world coordinates (terrainY).
    MeshBuilder sides;
    auto        sideVertex = [&]( float x, float z )
    {
        const float e = 0.8f;
        const float dxh = ( terrainY( x + e, z ) - terrainY( x - e, z ) ) / ( 2.0f * e );
        const float dzh = ( terrainY( x, z + e ) - terrainY( x, z - e ) ) / ( 2.0f * e );
        const Vector3 n = Vector3Normalize( { -dxh, 1.0f, -dzh } );
        sides.vertex( { x, terrainY( x, z ) - 0.02f, z }, n, mixColor( snow, { 118, 114, 120, 255 }, smooth01( ( 0.74f - n.y ) / 0.2f ) * 0.8f ) );
    };
    const float lipW = m_lipZ;
    const float beside[] = { 0.0f, 1.5f, m_deck, m_deck + 1.5f, m_deck + 4.0f, m_deck + 8.0f, m_deck + 14.0f, m_deck + 22.0f, m_deck + 34.0f, m_deck + 55.0f, m_deck + 90.0f };
    const int   nb = static_cast<int>( sizeof( beside ) / sizeof( beside[0] ) );
    const float xw0 = -40.0f, xw1 = L * ca + 50.0f, stepx = m_gfx >= 1 ? 3.0f : 6.0f;
    for ( float x = xw0; x < xw1; x += stepx )
        for ( float sd : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < nb; ++j )
            {
                const float za = sd * ( lipW + beside[j] ), zb = sd * ( lipW + beside[j + 1] );
                const float x1 = x + stepx;
                if ( sd > 0.0f )
                {
                    sideVertex( x, za );
                    sideVertex( x1, zb );
                    sideVertex( x1, za );
                    sideVertex( x, za );
                    sideVertex( x, zb );
                    sideVertex( x1, zb );
                }
                else
                {
                    sideVertex( x, za );
                    sideVertex( x1, za );
                    sideVertex( x1, zb );
                    sideVertex( x, za );
                    sideVertex( x1, zb );
                    sideVertex( x, zb );
                }
            }
    // The pipe's ends: a wall of snow across the top, the bank across the bottom end.
    {
        const float hw = m_lipZ;
        const Vector3 a = W( xStart, 0.0f, -hw ), b = W( xStart, m_lipY, -hw ), c = W( xStart, m_lipY, hw ), d = W( xStart, 0.0f, hw );
        sides.quad( a, b, c, d, scaleColor( snow, 0.9f ) );
    }
    m_sides = sides.build();

    // The valley round about: a coarse grid.
    MeshBuilder far;
    const float cell = 70.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = terrainY( x, z );
        if ( std::fabs( z ) < m_lipZ + m_deck + 70.0f && x > xw0 && x < xw1 ) y -= 10.0f;
        return y;
    };
    for ( float x = -900.0f; x < 1000.0f; x += cell )
        for ( float z = -1200.0f; z < 1200.0f; z += cell )
        {
            const Vector3 p[4] = { { x, farY( x, z ), z }, { x + cell, farY( x + cell, z ), z }, { x + cell, farY( x + cell, z + cell ), z + cell }, { x, farY( x, z + cell ), z + cell } };
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const float woods = smooth01( ( fbm( p[o].x * 0.003f + 1.0f, p[o].z * 0.003f ) - 0.45f ) * 5.0f );
                far.vertex( p[o], { 0.0f, 1.0f, 0.0f }, mixColor( snow, { 56, 72, 64, 255 }, woods * 0.7f ) );
            }
        }
    m_far = far.build();
    m_panoramaY = panoramaGround( { 0.0f, terrainY( 0.5f * L * ca, 0.0f ) + 25.0f, 0.0f }, 1150.0f,
                                  [&]( float x, float z ) { return x > -900.0f && x < 1000.0f && std::fabs( z ) < 1200.0f ? farY( x, z ) : -1e6f; } );

    // The decks' furniture: coping marks, boards along both lips, stands, the judges' tower, masts, flags, the banner.
    MeshBuilder steelMesh, lamps, marks, signs;
    const Color steel = { 118, 124, 136, 255 }, dark = { 40, 42, 50, 255 }, red = { 200, 30, 40, 255 }, blue = { 30, 70, 190, 255 }, wood = { 150, 102, 64, 255 };
    for ( float sd : { -1.0f, 1.0f } )
    {
        // A dye line along each lip on the deck, and the lip's red coping down the wall's top. (The line hung over the
        // pipe beside the lip once, a few centimetres up: from the pipe it was seen from below and vanished.)
        float topZ, topY, topA, lowZ, lowY, lowA;
        profile( sd * m_sLip, topZ, topY, topA );
        profile( sd * ( m_sLip - 0.2f ), lowZ, lowY, lowA );
        const float off = -sd * 0.015f;   // a little off the wall's snow, into the pipe
        for ( float x = 0.0f; x < L + 28.0f; x += 4.0f )
        {
            const float zIn = sd * ( m_lipZ + 0.05f ), zOut = sd * ( m_lipZ + 0.3f ), y = m_lipY + 0.01f;
            marks.quadFacing( W( x, y, zIn ), W( x + 3.4f, y, zIn ), W( x + 3.4f, y, zOut ), W( x, y, zOut ), W( 0.0f, 1.0f, 0.0f ), red );
            marks.quadFacing( W( x, topY, topZ + off ), W( x + 4.0f, topY, topZ + off ), W( x + 4.0f, lowY, lowZ + off ), W( x, lowY, lowZ + off ),
                              W( 0.0f, 0.0f, -sd ), red );   // (unbroken, unlike the dye line)
        }
        // Blue dye on the walls where the rider rides up (every ten metres a mark).
        for ( float x = 0.0f; x < L + 28.0f; x += 10.0f )
        {
            float z, y, ang;
            profile( sd * ( 0.5f * m_spec.m_flat + 0.2f ), z, y, ang );
            // (Mirrored for the other wall: wound so that it faces up on both.)
            marks.quadFacing( W( x, 0.03f, sd * ( 0.5f * m_spec.m_flat + 0.1f ) ), W( x + 0.2f, 0.03f, sd * ( 0.5f * m_spec.m_flat + 0.1f ) ),
                              W( x + 0.2f, 0.03f, sd * ( 0.5f * m_spec.m_flat - 0.5f ) ), W( x, 0.03f, sd * ( 0.5f * m_spec.m_flat - 0.5f ) ),
                              W( 0.0f, 1.0f, 0.0f ), blue );
        }
        // The boards along the lip, facing the pipe.
        int seg = 0;
        for ( float x = 0.0f; x < L + 24.0f; x += 3.0f, ++seg )
        {
            const Vector3 a = W( x, m_lipY + 0.05f, sd * ( m_lipZ + m_deck - 0.6f ) ), b = W( x + 3.0f, m_lipY + 0.05f, sd * ( m_lipZ + m_deck - 0.6f ) );
            addSign( signs, a, b, { 0.0f, 0.9f, 0.0f }, signCell( SignE::SPONSOR, venueSponsor( m_spec.m_seed, seg + ( sd > 0 ? 3 : 0 ) ) ) );
        }
    }
    // The start: a hut on the left deck at the top, a gate over the first lip.
    {
        const Vector3 c = W( 4.0f, m_lipY + 1.6f, -( m_lipZ + 2.4f ) );
        steelMesh.box( c, { 2.5f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 1.8f }, wood );
        steelMesh.box( c + Vector3{ 0, 1.8f, 0 }, { 2.9f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 2.2f }, dark );
    }
    // The stands on both decks in the lower two thirds, the crowd in them; the fans at the boards.
    std::vector<SpectatorS> crowd;
    std::vector<Vector3>    spots, look;
    const Vector3           watch = W( 0.55f * L, 0.0f, 0.0f );
    const float             standA = 0.30f * L, standB = L + 14.0f;
    for ( float sd : { -1.0f, 1.0f } )
        for ( int row = 0; row < ( m_gfx >= 1 ? 6 : 4 ); ++row )
        {
            const float z = sd * ( m_lipZ + m_deck + 0.8f + static_cast<float>( row ) * 0.95f );
            const float xm = 0.5f * ( standA + standB ) * ca;
            const float base = terrainY( xm, z ) - 0.3f, top = base + 0.55f * static_cast<float>( row + 1 ) + 0.3f;
            const Vector3 a = W( standA, 0, 0 ), b = W( standB, 0, 0 );
            // A long box along the slope, built from short ones to follow the fall.
            for ( float x = standA; x < standB; x += 8.0f )
            {
                const float xe = std::min( x + 8.0f, standB ), xmid = 0.5f * ( x + xe ) * ca - 0.0f;
                const float b0 = terrainY( xmid, z ) - 0.3f, t0 = b0 + 0.55f * static_cast<float>( row + 1 ) + 0.3f;
                const Vector3 e0 = W( x, 0, 0 ), e1 = W( xe, 0, 0 );
                steelMesh.box( { xmid, 0.5f * ( b0 + t0 ), z }, { 0.5f * ( e1.x - e0.x ), 0.5f * ( e1.y - e0.y ), 0 }, { 0, 0.5f * ( t0 - b0 ), 0 }, { 0, 0, 0.5f }, { 168, 168, 174, 255 } );
                for ( float xx = x + 0.5f; xx < xe - 0.5f; xx += 0.85f )
                    if ( rng.uniform() < 0.85f ) addSpectator( crowd, { xx * ca, terrainY( xx * ca, z ) - 0.3f + 0.55f * static_cast<float>( row + 1 ) + 0.3f, z }, watch, rng );
            }
            ( void )a;
            ( void )b;
            ( void )top;
        }
    for ( float x = 2.0f; x < L; x += 2.8f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( m_lipZ + 1.4f );
            const Vector3 p = W( x + rng.range( -0.6f, 0.6f ), m_lipY, z );
            spots.push_back( { p.x, p.y, p.z } );
            look.push_back( W( x, 0.5f, 0.0f ) );
        }
    m_fans.build( spots, 11u + m_spec.m_seed, look, crowd );
    // The judges' tower on the right deck two thirds down, a TV tower opposite.
    {
        const float   x = 0.66f * L;
        const Vector3 p = W( x, m_lipY, m_lipZ + m_deck + 7.0f );
        const float   g = terrainY( p.x, p.z ) - 0.5f, tall = 8.0f;
        steelMesh.box( { p.x, g + tall * 0.5f, p.z }, { 4.2f, 0, 0 }, { 0, tall * 0.5f, 0 }, { 0, 0, 2.6f }, { 210, 210, 204, 255 } );
        steelMesh.box( { p.x, g + tall - 1.6f, p.z - 2.62f }, { 3.9f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.04f }, { 40, 64, 96, 255 } );
        steelMesh.box( { p.x, g + tall + 0.2f, p.z }, { 4.6f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 3.2f }, { 70, 72, 82, 255 } );
        lamps.box( { p.x, g + tall - 1.6f, p.z - 2.66f }, { 3.7f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.01f }, { 255, 236, 200, 255 } );
        // The TV tower is a mast like the floodlights (left out beside the flying rider, whom it would cross).
        MeshBuilder   tower;
        const Vector3 q = W( 0.4f * L, m_lipY, -( m_lipZ + m_deck + 6.0f ) );
        const float   g2 = terrainY( q.x, q.z );
        for ( float dxs : { -1.5f, 1.5f } ) tower.tube( { q.x + dxs, g2 - 0.5f, q.z }, { q.x + dxs, g2 + 11.0f, q.z }, 0.15f, 6, steel );
        tower.box( { q.x, g2 + 11.3f, q.z }, { 2.0f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, 1.4f }, dark );
        m_mastSteel.push_back( tower.build() );
        m_mastLamps.push_back( Mesh{} );
        m_mastX.push_back( 0.4f * L );
    }
    // The floodlights, one small mesh each: the one beside the flying rider is left out of the picture (see draw()), so that no
    // pole stands across the in-air camera's view.
    m_floods.clear();
    for ( float x = 6.0f; x < L + 20.0f; x += 30.0f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            MeshBuilder   pole, glow;
            const Vector3 p = W( x, m_lipY, sd * ( m_lipZ + m_deck + 3.0f + ( night ? 6.0f : 0.0f ) ) );
            const float   g = terrainY( p.x, p.z );
            pole.tube( { p.x, g - 0.5f, p.z }, { p.x, g + 22.0f, p.z }, 0.2f, 6, steel );
            pole.box( { p.x, g + 22.3f, p.z }, { 1.3f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.3f }, { 70, 72, 80, 255 } );
            for ( int i = 0; i < 3; ++i )
                glow.box( { p.x - 0.8f + 0.8f * static_cast<float>( i ), g + 22.3f, p.z - sd * 0.32f }, { 0.34f, 0, 0 }, { 0, 0.34f, 0 }, { 0, 0, 0.02f }, { 255, 246, 220, 255 } );
            m_floods.push_back( { { p.x, g + 22.3f, p.z - sd * 0.4f }, W( x + 3.0f, 0.5f, -sd * m_lipZ * 0.45f ), 8.0f } );
            m_mastSteel.push_back( pole.build() );
            m_mastLamps.push_back( glow.build() );
            m_mastX.push_back( x );
        }
    {
        const Vector3 c = W( L + 12.0f, m_lipY - 1.0f, 0.0f );
        for ( float z : { -1.0f, 1.0f } ) steelMesh.tube( { c.x, c.y - 4.0f, z * ( m_lipZ - 1.0f ) }, { c.x, c.y + 6.0f, z * ( m_lipZ - 1.0f ) }, 0.25f, 6, steel );
        steelMesh.box( { c.x, c.y + 6.0f, 0.0f }, { 0.3f, 0, 0 }, { 0, 0.6f, 0 }, { 0, 0, m_lipZ }, red );
        addSign( signs, { c.x - 0.35f, c.y + 6.0f - 0.6f, m_lipZ - 1.0f }, { c.x - 0.35f, c.y + 6.0f - 0.6f, -( m_lipZ - 1.0f ) }, { 0.0f, 1.2f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
    }
    m_steel = steelMesh.build();
    m_marks = marks.build();
    m_signs = signs.build();
    m_lamps = lamps.build();

    // The resort's village, lifts and forest round the pipe, which stays free with its decks and stands.
    {
        DressAreaS area;
        const float cx = 0.5f * L * ca;
        area.m_centre = { cx, terrainY( cx, 0.0f ), 0.0f };
        area.m_view = area.m_centre;
        area.m_inner = 40.0f;
        area.m_radius = 640.0f;
        area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
        std::vector<Vector2> path;
        for ( float x = -20.0f; x <= L * ca + 40.0f; x += 25.0f ) path.push_back( { x, 0.0f } );
        area.keepOutPath( path, m_lipZ + m_deck + 24.0f );
        m_dress.build( *m_resort, area, m_gfx, night, m_spec.m_seed );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The picture.

void Halfpipe::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( m_light.m_snow > 0.2f ? 1.12f : 0.85f );   // in a snowfall the dim light would turn the pipe grey
    const Matrix  bm = m_replay.on() ? m_replay.world() : m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
    const Vector3 at = m_replay.on() ? m_replay.subject()
                       : m_leg == LegE::AIR && m_phase == PhaseE::RIDE ? m_pos : Vector3{ bm.m12, bm.m13, bm.m14 };
    const float   alpha = m_spec.m_slope * DegToRad;
    const Vector3 atW = m_leg == LegE::AIR && m_phase == PhaseE::RIDE && !m_replay.on()
                            ? Vector3{ m_pos.x * std::cos( alpha ) + m_pos.y * std::sin( alpha ), -m_pos.x * std::sin( alpha ) + m_pos.y * std::cos( alpha ), m_pos.z }
                            : at;
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_far, SurfaceE::SNOW );
        r.draw( m_sides, SurfaceE::SNOW );
        r.draw( m_snow, SurfaceE::PISTE );
        r.draw( m_marks, SurfaceE::PLAIN );
        r.draw( m_steel, SurfaceE::BUILT );
        m_dress.draw( r );
        r.draw( m_signs, SurfaceE::SIGN );
        r.draw( m_lamps, SurfaceE::GLOW );
        for ( size_t i = 0; i < m_mastX.size(); ++i )
            if ( !( m_phase == PhaseE::RIDE && m_leg == LegE::AIR && std::fabs( m_mastX[i] - ( m_pos.x - 4.0f ) ) < 28.0f ) )
            {
                r.draw( m_mastSteel[i], SurfaceE::BUILT );
                if ( m_mastLamps[i].vertexCount ) r.draw( m_mastLamps[i], SurfaceE::GLOW );
            }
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
    r.shadowPass( atW, 30.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( -50.0f, m_spec.m_length * std::cos( alpha ) + 60.0f, 70.0f, 70.0f );
    r.setFloods( m_floods );
    r.setSnowWear( 0.25f + 0.18f * static_cast<float>( m_event.round() ) + 0.10f * static_cast<float>( m_event.attempt() ) );
    r.setMarks( -1000.0f, 0.0f, 0.0f, 0.0f );
    r.setShadow( { atW.x, terrainY( atW.x, atW.z ) + 0.05f, atW.z }, { 1.0f, 0.0f, 0.0f }, { 0.9f, 0.5f }, 0.45f );
    r.setSubject( atW );
    const bool riding = m_phase == PhaseE::RIDE && m_leg != LegE::AIR;
    const float speed = std::sqrt( m_vxNow * m_vxNow + m_w * m_w );
    if ( riding ) r.setSnowStreaks( snowStreaks( speed, 4.0f, 14.0f ) );
    scene( false );
    if ( riding && !m_replay.on() ) r.setMotionBlur( speedBlur( speed, 8.0f, 15.0f, 0.22f ) );
    if ( m_replay.on() && c.m_settings.m_graphics >= 1 ) r.setMotionBlur( m_replay.blur() );   // the super slow motion
    r.end();
    drawHud( c );
}

}   // namespace coldgold
