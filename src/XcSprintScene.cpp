/**
 * @file XcSprintScene.cpp
 * @brief The sprint's scenery (the loop, the snow, the stadium, the resort's village and forest), its picture and its HUD.
 * @author Rene Weller
 */
#include "XcSprint.h"

#include "Biathlon.h"
#include "Boards.h"
#include "Downhill.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Props.h"
#include "SuitDecal.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

void XcSprint::buildCourse()
{
    m_loop.build( m_spec );
    m_terrain.build( m_loop, m_spec.m_seed );
    m_linePoint = { 0.0f, 0.0f, 0.0f };
}

void XcSprint::buildMeshes()
{
    Rng rng( m_spec.m_seed * 31u + 5u );
    // Snow: the height grid.
    {
        MeshBuilder snow;
        auto        P = [&]( int i, int j )
        {
            return Vector3{ m_terrain.m_x0 + static_cast<float>( i ) * m_terrain.m_cell, m_terrain.m_hf[static_cast<size_t>( j ) * static_cast<size_t>( m_terrain.m_nx ) + static_cast<size_t>( i )],
                            m_terrain.m_z0 + static_cast<float>( j ) * m_terrain.m_cell };
        };
        const Color white = m_resort->m_snow;
        for ( int j = 0; j + 1 < m_terrain.m_nz; ++j )
            for ( int i = 0; i + 1 < m_terrain.m_nx; ++i )
            {
                const Vector3 a = P( i, j ), b = P( i + 1, j ), c = P( i + 1, j + 1 ), d = P( i, j + 1 );
                snow.triangle( a, c, b, white );
                snow.triangle( a, d, c, white );
            }
        m_ground = snow.build();
    }
    // The groomed track: the loop 8 m wide (the straight 14 m).
    {
        MeshBuilder track;
        const auto &pts = m_loop.m_pts;
        for ( size_t i = 0; i < pts.size(); ++i )
        {
            const SprintPointS &a = pts[i], &b = pts[( i + 1 ) % pts.size()];
            const bool          sa = std::fabs( a.m_pos.x ) < m_loop.m_half && std::fabs( a.m_pos.z ) < 3.0f, sb = std::fabs( b.m_pos.x ) < m_loop.m_half && std::fabs( b.m_pos.z ) < 3.0f;
            const float         wa = sa ? 7.0f : 4.0f, wb = sb ? 7.0f : 4.0f;
            const Vector3       la = { -a.m_fwd.z, 0.0f, a.m_fwd.x }, lb = { -b.m_fwd.z, 0.0f, b.m_fwd.x };
            const Vector3       up = { 0.0f, 1.0f, 0.0f };
            const Vector3       p0 = a.m_pos + la * wa + up * 0.02f, p1 = a.m_pos - la * wa + up * 0.02f;
            const Vector3       p2 = b.m_pos - lb * wb + up * 0.02f, p3 = b.m_pos + lb * wb + up * 0.02f;
            const Color         c = { 240, 244, 250, 255 };
            const float         s0 = static_cast<float>( i ), s1 = s0 + 1.0f;
            track.vertex2( p0, up, c, { s0, wa }, { wa, 0 } );
            track.vertex2( p2, up, c, { s1, -wb }, { wb, 0 } );
            track.vertex2( p1, up, c, { s0, -wa }, { wa, 0 } );
            track.vertex2( p0, up, c, { s0, wa }, { wa, 0 } );
            track.vertex2( p3, up, c, { s1, wb }, { wb, 0 } );
            track.vertex2( p2, up, c, { s1, -wb }, { wb, 0 } );
        }
        m_track = track.build();
    }
    // The resort's village, lifts and forest round the loop, the loop and the stadium kept free.
    {
        float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
        for ( const SprintPointS &p : m_loop.m_pts )
        {
            x0 = std::min( x0, p.m_pos.x );
            x1 = std::max( x1, p.m_pos.x );
            z0 = std::min( z0, p.m_pos.z );
            z1 = std::max( z1, p.m_pos.z );
        }
        DressAreaS area;
        area.m_centre = { 0.5f * ( x0 + x1 ), 0.0f, 0.5f * ( z0 + z1 ) };
        area.m_view = area.m_centre;
        area.m_inner = 0.0f;
        area.m_radius = std::min( 520.0f, 0.5f * std::max( x1 - x0, z1 - z0 ) + 260.0f );
        area.m_ground = [this]( float x, float z ) { return m_terrain.ground( x, z ); };
        std::vector<Vector2> path;
        for ( size_t i = 0; i < m_loop.m_pts.size(); i += 5 ) path.push_back( { m_loop.m_pts[i].m_pos.x, m_loop.m_pts[i].m_pos.z } );
        path.push_back( { m_loop.m_pts[0].m_pos.x, m_loop.m_pts[0].m_pos.z } );
        area.keepOutPath( path, 12.0f );
        area.keepOutBox( { -10.0f, 0.0f }, m_loop.m_half + 40.0f, 60.0f );
        m_dress.build( *m_resort, area, m_gfx, m_light.m_night > 0.5f, m_spec.m_seed );
    }
    // The stadium: stands with spectators along the straight, the arch over the line, boards along the straight,
    // floodlights at night.
    MeshBuilder st, lamps, signs;
    std::vector<SpectatorS> crowd;
    const Color             wood = { 150, 104, 66, 255 }, steel = { 82, 86, 96, 255 }, white = { 240, 240, 244, 255 };
    const Color             red = { 200, 32, 40, 255 }, dark = { 34, 36, 42, 255 };
    std::vector<Vector3>    fanSpots, faceTo;
    for ( int row = 0; row < 6; ++row )
    {
        const float z = -14.0f - static_cast<float>( row ) * 1.4f, y = 0.45f + static_cast<float>( row ) * 0.55f;
        st.box( { -10.0f, y * 0.5f, z }, { 70.0f, 0, 0 }, { 0, y * 0.5f, 0 }, { 0, 0, 0.7f }, row % 2 ? steel : wood );
        for ( float x = -78.0f; x < 58.0f; x += 1.1f )
            if ( rng.uniform() < 0.8f ) addSpectator( crowd, { x + rng.range( -0.2f, 0.2f ), y, z }, { x, y, 0.0f }, rng );
    }
    st.box( { -10.0f, 4.6f, -22.5f }, { 71.0f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 1.6f }, dark );   // the roof
    for ( float x = -78.0f; x <= 58.0f; x += 17.0f ) st.tube( { x, 0.0f, -22.0f }, { x, 4.5f, -22.0f }, 0.12f, 6, steel );
    // The line, the arch, the boards.
    st.box( { 0.0f, 0.03f, 0.0f }, { 0.07f, 0, 0 }, { 0, 0.01f, 0 }, { 0, 0, 7.0f }, red );
    for ( float z : { -8.0f, 8.0f } ) st.box( { 0.0f, 2.6f, z }, { 0.35f, 0, 0 }, { 0, 2.6f, 0 }, { 0, 0, 0.35f }, red );
    st.box( { 0.0f, 5.6f, 0.0f }, { 0.5f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 8.3f }, red );
    st.box( { -0.52f, 5.6f, 0.0f }, { 0.02f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, 6.0f }, white );
    addSign( signs, { -0.56f, 5.06f, 4.4f }, { -0.56f, 5.06f, -4.4f }, { 0.0f, 1.08f, 0.0f }, signCell( SignE::BANNER, B_FINISH ) );
    addSign( signs, { 0.52f, 5.06f, -4.4f }, { 0.52f, 5.06f, 4.4f }, { 0.0f, 1.08f, 0.0f }, signCell( SignE::BANNER, B_START ) );
    for ( int k = 0; k < 2; ++k )
        for ( float x = -m_loop.m_half; x < m_loop.m_half; x += 4.0f )
        {
            const float z = k == 0 ? -8.2f : 8.2f;
            st.box( { x + 2.0f, 0.5f, z }, { 1.95f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.04f }, white );
            const Vector4 cell = signCell( SignE::SPONSOR, venueSponsor( m_spec.m_seed, static_cast<int>( ( x + 200.0f ) / 8.0f ) + k * 3 ) );
            for ( float face : { -0.046f, 0.046f } )
                addSign( signs, { x + 0.05f, 0.03f, z + face }, { x + 3.95f, 0.03f, z + face }, { 0.0f, 0.94f, 0.0f }, cell );
        }
    for ( float x = -60.0f; x < 50.0f; x += 4.0f )
    {
        fanSpots.push_back( { x + rng.range( -0.8f, 0.8f ), 0.0f, -10.5f } );
        faceTo.push_back( { x, 0.0f, 0.0f } );
    }
    // Fans at the steepest climb.
    size_t steep = 0;
    for ( size_t i = 0; i < m_loop.m_pts.size(); ++i )
        if ( m_loop.m_pts[i].m_grade > m_loop.m_pts[steep].m_grade ) steep = i;
    for ( int k = -6; k <= 6; ++k )
    {
        const SprintPointS &p = m_loop.m_pts[( steep + m_loop.m_pts.size() + static_cast<size_t>( k * 2 + 200 ) ) % m_loop.m_pts.size()];
        const Vector3       l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
        for ( float side : { -6.0f, 6.0f } )
        {
            const Vector3 at = p.m_pos + l * side;
            fanSpots.push_back( { at.x, m_terrain.ground( at.x, at.z ), at.z } );
            faceTo.push_back( p.m_pos );
        }
    }
    if ( m_light.m_night > 0.5f )
    {
        auto mast = [&]( Vector3 base, Vector3 toward )
        {
            st.tube( base, base + Vector3{ 0, 16.0f, 0 }, 0.16f, 6, steel );
            const Vector3 d = Vector3Normalize( Vector3{ toward.x - base.x, 0.0f, toward.z - base.z } );
            lamps.box( base + Vector3{ 0, 16.2f, 0 } + d * 0.3f, { 0.7f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.7f }, { 255, 246, 220, 255 } );
        };
        for ( float x = -90.0f; x <= 90.0f; x += 45.0f ) mast( { x, 0.0f, -28.0f }, { x, 0.0f, 0.0f } );
        for ( size_t i = 30; i < m_loop.m_pts.size(); i += 60 )
        {
            const SprintPointS &p = m_loop.m_pts[i];
            const Vector3       l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
            const Vector3       b = p.m_pos + l * ( i % 120 < 60 ? 7.0f : -7.0f );
            mast( { b.x, m_terrain.ground( b.x, b.z ), b.z }, p.m_pos );
        }
    }
    m_stadium = st.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_fans.build( fanSpots, 77 + m_spec.m_seed, faceTo, crowd );
    {
        // Life at the edge (Sideline.h): the starter on the infield beside the start, a little behind the line (out of
        // the finish camera's picture), his arm up through the wait and down at the go; coaches on the stands' side
        // past the line and on the infield further on, shouting their athletes on.
        const SprintPointS  line = m_loop.at( 0.0f );
        const Vector3       out = { -line.m_fwd.z, 0.0f, line.m_fwd.x };
        const Color         cRed = { 200, 40, 44, 255 }, cBlue = { 30, 70, 150, 255 }, cGreen = { 40, 130, 70, 255 };
        const unsigned      seed = m_spec.m_seed;
        m_people.clear();
        m_people.setGround( []( const void *d, float x, float z )
                            { return static_cast<const SprintTerrainS *>( d )->ground( x, z ); },
                            &m_terrain );
        m_people.add( SidelineE::STARTER, line.m_pos + out * 5.0f - line.m_fwd * 3.0f, line.m_pos, 3u + seed, cRed );
        m_people.add( SidelineE::COACH, line.m_pos - out * 5.2f + line.m_fwd * 14.0f, line.m_pos, 5u + seed, cBlue );
        const SprintPointS on = m_loop.at( 60.0f );
        const Vector3      onOut = { -on.m_fwd.z, 0.0f, on.m_fwd.x };
        m_people.add( SidelineE::COACH, on.m_pos + onOut * 5.0f, m_loop.at( 40.0f ).m_pos, 7u + seed, cGreen );
    }
    // A ski and a pole.
    {
        MeshBuilder s;
        s.box( { 0.0f, 0.012f, 0.15f }, { 0.024f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.92f }, WHITE );
        s.box( { 0.0f, 0.03f, 1.02f }, { 0.024f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.06f }, WHITE );
        // The binding under the boot: its pin under the ball of the foot, the heel free.
        addBinding( s, { 0.0f, 0.024f, -0.07f }, 0.13f, 0.012f, BindingE::NORDIC, WHITE );
        m_ski = s.build();
        m_pole = Biathlete::buildPole();
    }
}

void XcSprint::drawSkier( SportContextS &c, const Biathlete &a, int body, Color suit, int bib, const LooksS &looks )
{
    Renderer &r = c.m_renderer;
    if ( !c.m_figure.ready() || a.m_bones.empty() ) return;
    // The skier's height about the feet, the build on the bones.
    const Matrix     world = heightAbout( a.m_world, looks );
    r.setSuit( suit, { 245, 245, 245, 255 }, { 30, 32, 40, 255 } );
    const SkinModel &m = c.m_figure.body( body );
    const std::vector<Matrix> &bones = withBuild( m, a.m_bones, looks );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
        if ( r.inShadowPass() )
            r.drawSkinned( m.m_body.meshes[i], material, bones.data(), static_cast<int>( bones.size() ), world );
        else
            r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, bib, "", body == 1 ), bones.data(), static_cast<int>( bones.size() ), world );
    }
    drawFace( r, m, bones.data(), static_cast<int>( bones.size() ), world, looks );
    const Matrix hat = MatrixMultiply( MatrixScale( 0.93f, 0.74f, 0.97f ), MatrixMultiply( a.m_hat, world ) );
    r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, hat, suit );
    const Color skiCol = { 52, 54, 64, 255 };
    for ( int k = 0; k < 2; ++k )
    {
        r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( a.m_ski[k], world ), skiCol );
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( a.m_pole[k], world ) );
    }
}

void XcSprint::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    const SkierS *f = focus();
    const Vector3 at = f ? f->m_pos : Vector3{ 0.0f, 0.0f, 0.0f };
    const Vector3 fwd = f ? Vector3{ std::sin( f->m_yaw ), 0.0f, std::cos( f->m_yaw ) } : Vector3{ 1.0f, 0.0f, 0.0f };
    const bool    replay = m_replayT >= 0.0f;
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_ground, SurfaceE::SNOW );
        r.draw( m_track, SurfaceE::PISTE );
        m_dress.draw( r );
        r.draw( m_stadium, SurfaceE::BUILT );
        r.draw( m_signs, SurfaceE::SIGN );
        r.draw( m_lamps, SurfaceE::GLOW );
        m_fans.draw( r, c.m_figure );
        m_people.draw( r, c.m_figure );
        for ( size_t i = 0; i < m_sk.size(); ++i )
        {
            const SkierS &s = m_sk[i];
            if ( shadow && !r.inShadowArea( s.m_pos ) ) continue;
            const bool named = !s.m_human && s.m_entry >= 0 && s.m_entry < static_cast<int>( m_field.size() );
            drawSkier( c, replay && i < m_replayFig.size() ? m_replayFig[i] : s.m_fig, s.m_body, s.m_suit, s.m_bib,
                       named ? looksOf( m_field[static_cast<size_t>( s.m_entry )].m_name, s.m_body == 1 ) : LooksS{} );
        }
        if ( !shadow )
        {
            m_fx.setQuality( c.m_settings.m_graphics );
            m_fx.draw( m_cam, m_light );
            m_snowfall.draw( m_cam );
        }
    };
    r.setPanorama( m_resort->m_panorama, m_terrain.ground( 0.0f, 0.0f ) + 30.0f, m_resort->m_panoramaTurn );
    r.shadowPass( at + fwd * 6.0f, 40.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( -5000.0f, 5000.0f, 5000.0f, 400.0f );
    r.setShadow( at + Vector3{ 0.0f, 0.7f, 0.0f }, fwd, { 1.2f, 0.45f }, 0.45f );
    const bool racing = m_phase == PhaseE::RACE && f && !replay;
    if ( racing ) r.setSnowStreaks( snowStreaks( f->m_b.m_v, 3.0f, 12.0f ) );
    scene( false );
    if ( racing ) r.setMotionBlur( speedBlur( f->m_b.m_v, 8.0f, 14.0f, 0.28f ) );
    r.end();
    if ( !replay ) drawHud( c );
}

// ----------------------------------------------------------------------------------------------------------------------
// The HUD

namespace
{

/** @brief One row of a table. */
struct RowS
{
    int         m_place = 0;       ///< the place (0: none shown)
    std::string m_name;            ///< the name
    std::string m_nation;          ///< the nation
    std::string m_right;           ///< the time or a word
    bool        m_human = false;   ///< a player's row
    bool        m_on = false;      ///< goes on (a mark)
};

/**
 * @brief A table in a panel.
 * @param[in] ui     text
 * @param[in] area   where
 * @param[in] title  above it
 * @param[in] rows   the rows
 */
void drawTable( const Ui &ui, Rectangle area, const std::string &title, const std::vector<RowS> &rows )
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    ui.panel( area, { 10, 18, 34, 225 } );
    ui.text( title, area.x + area.width * 0.5f, area.y + 12 * s, 28 * s, ink, AlignE::CENTER );
    const float top = area.y + 56 * s, step = std::min( 32 * s, ( area.height - 70 * s ) / static_cast<float>( std::max<size_t>( rows.size(), 1 ) ) );
    const float x0 = area.x + 20 * s, x1 = area.x + area.width - 20 * s;
    for ( size_t r = 0; r < rows.size(); ++r )
    {
        const RowS &row = rows[r];
        const float y = top + static_cast<float>( r ) * step;
        if ( row.m_human ) ui.panel( { area.x + 8 * s, y - 3 * s, area.width - 16 * s, step }, { 255, 196, 40, 40 } );
        if ( row.m_place > 0 ) ui.text( std::to_string( row.m_place ), x0 + 14 * s, y, 20 * s, row.m_on ? goodColor() : dim, AlignE::CENTER );
        ui.text( row.m_name, x0 + 40 * s, y, 20 * s, row.m_human ? accent : ink );
        ui.text( row.m_nation, x0 + area.width * 0.52f, y, 18 * s, dim );
        ui.text( row.m_right, x1, y, 20 * s, row.m_human ? accent : ink, AlignE::RIGHT );
    }
}

}   // namespace

void XcSprint::drawResult( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float pw = 420 * s, tw = 600 * s, gap = 24 * s, ph = 480 * s;
    const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = h * 0.5f - ph * 0.5f, cx = px + pw * 0.5f;
    std::vector<RowS> rows;
    std::string       title;
    if ( m_phase == PhaseE::OVER )
    {
        // The end: the final's six, the players' places.
        std::vector<const EntryS *> order;
        for ( const EntryS &e : m_field ) order.push_back( &e );
        std::sort( order.begin(), order.end(), []( const EntryS *a, const EntryS *b ) { return a->m_place < b->m_place; } );
        for ( size_t k = 0; k < order.size() && rows.size() < 10; ++k )
        {
            RowS r;
            r.m_place = order[k]->m_place;
            r.m_name = order[k]->m_name;
            r.m_nation = order[k]->m_nation;
            r.m_right = order[k]->m_place <= 6 ? raceClock( order[k]->m_heatTime ) : "";
            r.m_human = order[k]->m_human >= 0;
            rows.push_back( r );
        }
        for ( const EntryS &e : m_field )
            if ( e.m_human >= 0 && e.m_place > 10 )
            {
                rows.back() = { e.m_place, e.m_name, e.m_nation, std::string( L( "ausgeschieden", "out" ) ), true, false };
            }
        title = L( "Endstand", "Final standings" );
    }
    else if ( m_stage == StageE::QUAL )
    {
        std::vector<const EntryS *> order;
        for ( const EntryS &e : m_field ) order.push_back( &e );
        std::sort( order.begin(), order.end(), []( const EntryS *a, const EntryS *b ) { return a->m_qual < b->m_qual; } );
        for ( size_t k = 0; k < order.size() && rows.size() < 10; ++k )
        {
            if ( order[k]->m_qual > 1e5f ) continue;
            RowS r;
            r.m_place = static_cast<int>( k ) + 1;
            r.m_name = order[k]->m_name;
            r.m_nation = order[k]->m_nation;
            r.m_right = raceClock( order[k]->m_qual );
            r.m_human = order[k]->m_human >= 0;
            r.m_on = r.m_place <= 24;
            rows.push_back( r );
        }
        for ( const EntryS &e : m_field )
            if ( e.m_human >= 0 && e.m_qual < 1e5f && e.m_qualPlace > 10 && !rows.empty() )
                rows.back() = { e.m_qualPlace, e.m_name, e.m_nation, raceClock( e.m_qual ), true, e.m_qualPlace <= 24 };
        title = L( "Qualifikation", "Prologue" );
    }
    else if ( m_heat < static_cast<int>( m_heats.size() ) )
    {
        std::vector<const EntryS *> order;
        for ( int e : m_heats[static_cast<size_t>( m_heat )] ) order.push_back( &m_field[static_cast<size_t>( e )] );
        std::sort( order.begin(), order.end(),
                   []( const EntryS *a, const EntryS *b ) { return ( a->m_heatTime > 0.0f ? a->m_heatTime : 1e6f ) < ( b->m_heatTime > 0.0f ? b->m_heatTime : 1e6f ); } );
        const float lead = order.empty() ? 0.0f : order[0]->m_heatTime;
        for ( size_t k = 0; k < order.size(); ++k )
        {
            RowS r;
            r.m_place = static_cast<int>( k ) + 1;
            r.m_name = order[k]->m_name;
            r.m_nation = order[k]->m_nation;
            r.m_right = order[k]->m_heatTime > 0.0f ? raceClock( order[k]->m_heatTime ) + ( k > 0 ? "  +" + number( order[k]->m_heatTime - lead, 2 ) : "" ) : "\xE2\x80\x93";
            r.m_human = order[k]->m_human >= 0;
            r.m_on = m_stage == StageE::FINAL || k < 3;
            rows.push_back( r );
        }
        title = stageName() + "  \xC2\xB7  " + ( m_stage == StageE::FINAL ? "" : std::string( L( "Lauf ", "heat " ) ) + std::to_string( m_heat + 1 ) );
    }
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
    const EntryS *me = nullptr;
    for ( const EntryS &e : m_field )
        if ( e.m_human == m_humanNow && e.m_human >= 0 ) me = &e;
    if ( m_players > 1 && me ) ui.text( me->m_name, cx, py + 16 * s, 26 * s, dim, AlignE::CENTER );
    if ( m_phase == PhaseE::OVER )
    {
        int place = me ? me->m_place : 0;
        for ( const EntryS &e : m_field )
            if ( e.m_human == 0 ) place = e.m_place;
        ui.text( std::string( L( "Platz ", "Place " ) ) + std::to_string( place ), cx, py + 60 * s, 56 * s, place <= 3 ? accent : ink, AlignE::CENTER );
        static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
        static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
        if ( place >= 1 && place <= 3 ) ui.text( L( medalDe[place - 1], medalEn[place - 1] ), cx, py + 134 * s, 36 * s, accent, AlignE::CENTER );
        ui.text( stageReached( me ), cx, py + 200 * s, 22 * s, dim, AlignE::CENTER );
    }
    else
    {
        ui.text( raceClock( m_resultTime ), cx, py + 54 * s, 60 * s, m_newBest ? accent : ink, AlignE::CENTER );
        if ( m_newBest && m_stage == StageE::QUAL ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, py + 126 * s, 24 * s, accent, AlignE::CENTER );
        ui.text( std::string( L( "Platz ", "Place " ) ) + std::to_string( m_resultPlace ) + ( m_stage == StageE::QUAL ? " / 30" : " / 6" ), cx, py + 168 * s, 36 * s, ink,
                 AlignE::CENTER );
        const char *verdictDe = m_stage == StageE::FINAL ? "" : m_resultAdvance ? "Weiter!" : "Ausgeschieden";
        const char *verdictEn = m_stage == StageE::FINAL ? "" : m_resultAdvance ? "Through!" : "Out";
        ui.text( L( verdictDe, verdictEn ), cx, py + 232 * s, 30 * s, m_resultAdvance ? goodColor() : badColor(), AlignE::CENTER );
        if ( m_team )
            ui.text( m_partnerLeg ? L( "Dein Partner ist die Teilstrecke gelaufen.", "Your partner skied this leg." )
                                  : L( "Die Zeit des Teams nach dieser Teilstrecke.", "The team's time after this leg." ),
                     cx, py + 280 * s, 20 * s, dim, AlignE::CENTER );
        else if ( m_stage == StageE::QUAL )
            ui.text( L( "Die besten 24 kommen weiter.", "The best 24 go on." ), cx, py + 280 * s, 20 * s, dim, AlignE::CENTER );
        else if ( m_stage != StageE::FINAL )
            ui.text( L( "Die ersten drei kommen weiter.", "The first three go on." ), cx, py + 280 * s, 20 * s, dim, AlignE::CENTER );
    }
    drawTable( ui, { px + pw + gap, py, tw, ph }, title, rows );
    const std::string back = backName( c.m_gamepad, c.m_settings );
    std::string       next = act + L( ": weiter", ": on" );
    if ( m_phase == PhaseE::OVER ) next = m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neuer Wettkampf    ", ": new event    " ) + back + L( ": Men\xC3\xBC", ": menu" );
    ui.text( next, w * 0.5f, py + ph + 14 * s, 26 * s, ink, AlignE::CENTER );
}

std::string XcSprint::stageReached( const EntryS *e ) const
{
    if ( !e ) return "";
    switch ( e->m_out )
    {
    case 0: return L( "in der Qualifikation ausgeschieden", "out in the prologue" );
    case 1: return L( "im Viertelfinale ausgeschieden", "out in the quarterfinal" );
    case 2: return L( "im Halbfinale ausgeschieden", "out in the semifinal" );
    default: return L( "im Finale", "in the final" );
    }
}

void XcSprint::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color accent = { 255, 196, 40, 255 }, good = goodColor(), bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const SkierS     *f = focus();
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( L( "Langlauf-Sprint \xC2\xB7 ", "Cross-country sprint \xC2\xB7 " ) ) + m_spec.m_name, 40 * s, 32 * s, 26 * s, ink );
    std::string sub = stageName();
    if ( m_stage != StageE::QUAL && m_stage != StageE::FINAL ) sub += std::string( "  \xC2\xB7  " ) + L( "Lauf ", "heat " ) + std::to_string( m_heat + 1 );
    if ( m_players > 1 && f && f->m_human ) sub = Race::humanName( m_humanNow, m_players ) + "  \xC2\xB7  " + sub;
    if ( f && m_stage != StageE::QUAL && m_phase == PhaseE::RACE ) sub += std::string( "  \xC2\xB7  " ) + L( "Platz ", "place " ) + std::to_string( f->m_place ) + " / " + std::to_string( m_sk.size() );
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );
    if ( m_phase == PhaseE::RESULT || m_phase == PhaseE::OVER )
    {
        drawResult( c );
        return;
    }
    ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
    ui.text( raceTime( m_time ), w - 134 * s, 30 * s, 48 * s, ink, AlignE::CENTER );
    if ( m_phase == PhaseE::INTRO && m_tutorialOn ) return;   // the tutorial's panel says it
    if ( m_phase == PhaseE::INTRO )
    {
        ui.panel( { w * 0.5f - 340 * s, h - 250 * s, 680 * s, 190 * s }, glass );
        const bool human = f && f->m_human;
        ui.text( ( human && m_players > 1 ? Race::humanName( m_humanNow, m_players ) + ":  " : std::string() ) + act + ": Start", w * 0.5f, h - 236 * s, 30 * s, ink, AlignE::CENTER );
        ui.text( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
                     L( " links und rechts im Wechsel, wenn sich der Ring schlie\xC3\x9Ft   \xC2\xB7   im Windschatten: ", " left and right in turn as the ring closes   \xC2\xB7   in the draft: " ) +
                     act + L( " zum \xC3\x9C" "berholen", " to overtake" ),
                 w * 0.5f, h - 186 * s, 19 * s, dim, AlignE::CENTER );
        if ( m_stage == StageE::QUAL )
            ui.text( L( "Zeitlauf gegen die Uhr: die besten 24 von 30 kommen weiter.", "Time trial against the clock: the best 24 of 30 go on." ), w * 0.5f, h - 152 * s, 21 * s,
                     accent, AlignE::CENTER );
        else
        {
            std::string who;
            for ( const SkierS &k : m_sk )
                if ( !k.m_human ) who += ( who.empty() ? "" : ", " ) + m_field[static_cast<size_t>( k.m_entry )].m_name;
            ui.text( std::string( L( "Gegen: ", "Against: " ) ) + who, w * 0.5f, h - 152 * s, 17 * s, dim, AlignE::CENTER );
            ui.text( m_team ? L( "Teamsprint: jedes Team startet mit seinem Abstand, am Ziel der Ring zur \xC3\x9C" "bergabe.",
                                 "Team sprint: every team starts its gap behind, at the line the ring for the exchange." )
                     : m_stage == StageE::FINAL ? L( "Das Finale: sechs, ein Ziel.", "The final: six, one finish." ) : L( "Die ersten drei kommen weiter.", "The first three go on." ),
                     w * 0.5f, h - 116 * s, 22 * s, accent, AlignE::CENTER );
        }
        return;
    }
    if ( !f ) return;
    // The pulse, the rhythm bar, the speed.
    const float px = 24 * s, py = h - 128 * s;
    ui.panel( { px, py, 330 * s, 104 * s }, glass );
    const Color pc = f->m_b.m_sour ? bad : f->m_b.m_pulse > 175.0f ? accent : good;
    ui.text( number( f->m_b.m_pulse, 0 ) + L( " Puls", " bpm" ), px + 16 * s, py + 8 * s, 34 * s, pc );
    if ( f->m_b.m_sour ) ui.text( L( "\xC3\x9C" "bers\xC3\xA4uert!", "Gone sour!" ), px + 190 * s, py + 16 * s, 22 * s, bad );
    const float grade = m_loop.at( f->m_b.m_s ).m_grade;
    const float T = f->m_b.beat( grade ), span = T * 1.5f, bx = px + 40 * s, bw = 250 * s, by = py + 58 * s;
    DrawRectangleRec( { bx, by, bw, 14 * s }, { 30, 36, 50, 220 } );
    DrawRectangleRec( { bx + bw * ( T - m_window ) / span, by, bw * 2.0f * m_window / span, 14 * s }, Color{ good.r, good.g, good.b, 230 } );
    if ( !m_tuck )
        DrawRectangleRec( { bx + bw * std::min( f->m_b.m_sinceStroke / span, 1.0f ) - 2 * s, by - 4 * s, 4 * s, 22 * s }, ink );
    const bool  right = f->m_b.m_side != 1;
    const float ax = right ? bx + bw + 16 * s : bx - 16 * s, ay = by + 7 * s, d = right ? 1.0f : -1.0f;
    DrawTriangle( { ax + d * 10 * s, ay }, { ax - d * 6 * s, ay - ( right ? 9 : -9 ) * s }, { ax - d * 6 * s, ay + ( right ? 9 : -9 ) * s },
                  f->m_b.m_sinceStroke > T - m_window ? good : dim );
    ui.text( f->m_draft < 0.99f ? L( "Windschatten", "in the draft" ) : m_tuck ? L( "Hocke", "tuck" ) : L( "Rhythmus", "rhythm" ), px + 16 * s, py + 76 * s, 18 * s,
             f->m_draft < 0.99f ? good : dim );
    ui.text( number( f->m_b.m_v * 3.6f, 0 ) + " km/h", px + 314 * s, py + 76 * s, 18 * s, dim, AlignE::RIGHT );
    // The rhythm's ring, with the word of the last push.
    if ( !m_tuck && f->m_finish < 0.0f && f->m_fallT < 0.0f )
    {
        CueS cue;
        cue.m_centre = { w * 0.5f, h * 0.2f };
        cue.m_scale = s * 1.5f;
        cue.m_until = clampf( T - f->m_b.m_sinceStroke, -0.3f, 1.0f );
        cue.m_lead = 0.7f;
        cue.m_perfect = m_window;
        cue.m_late = m_window + 0.12f;
        ui.panel( { w * 0.5f - 120 * s, h * 0.2f - 66 * s, 240 * s, 150 * s }, Color{ 10, 18, 34, 130 } );
        drawCue( cue );
        drawCueGlyph( ui, cue.m_centre, s * 1.1f, right ? ">" : "<", f->m_b.m_sinceStroke > T - m_window - 0.25f, 64.0f );
        ui.text( right ? L( "rechts", "right" ) : L( "links", "left" ), w * 0.5f, h * 0.2f + 36 * s, 17 * s, dim, AlignE::CENTER );
        if ( m_verdictAge < 1.2f ) drawCueVerdict( ui, m_verdict, m_verdictAge, w * 0.5f, h * 0.2f - 62 * s, s * 1.2f );
    }
    // The overtaking ring (sitting in the draft) and the lunge's ring at the line: to the right of the rhythm's.
    const float toLine = m_loop.m_length - f->m_b.m_s;
    const float rx = w * 0.5f + 200 * s, ry = h * 0.2f;
    if ( f->m_human && f->m_finish < 0.0f )
    {
        const bool lunge = toLine < XcLungeReach && !f->m_lungeDone;
        const bool pass = !lunge && f->m_draft < 0.99f && toLine > 40.0f;
        if ( lunge || pass )
        {
            CueS cue;
            cue.m_centre = { rx, ry };
            cue.m_scale = s * 1.5f;
            const CueWindowS cw = cueWindow( m_difficulty );
            cue.m_perfect = cw.m_perfect;
            cue.m_late = cw.m_good;
            cue.m_lead = 1.0f;
            const float until = lunge ? toLine / std::max( f->m_b.m_v, 1.0f ) : XcOvCycle - std::fmod( f->m_ovClock, XcOvCycle );
            cue.m_until = clampf( until, -0.3f, 1.0f );
            ui.panel( { rx - 120 * s, ry - 66 * s, 240 * s, 150 * s }, Color{ 10, 18, 34, 130 } );
            if ( until < 1.05f ) drawCue( cue );
            drawCueGlyph( ui, cue.m_centre, s * 1.1f, act, until < 0.6f, 72.0f );
            ui.text( lunge ? ( m_team && m_leg < 5 ? L( "\xC3\x9C" "bergabe!", "Exchange!" ) : L( "Ausfallschritt!", "Lunge!" ) ) : L( "\xC3\x9C" "berholen", "overtake" ), rx,
                     ry + 36 * s, 18 * s, accent, AlignE::CENTER );
        }
        if ( m_ovAge < 1.2f ) drawCueVerdict( ui, m_ovVerdict, m_ovAge, rx, ry - 62 * s, s * 1.2f );
        if ( m_lungeAge < 1.2f ) drawCueVerdict( ui, m_lungeVerdict, m_lungeAge, rx, ry - 62 * s, s * 1.2f );
    }
    ui.panel( { w * 0.5f - 170 * s, h - 76 * s, 340 * s, 50 * s }, glass );
    ui.text( toLine > 0.0f ? number( std::max( toLine, 0.0f ), 0 ) + L( " m bis ins Ziel", " m to the finish" ) : std::string( L( "Im Ziel", "Finished" ) ), w * 0.5f, h - 66 * s, 26 * s, ink,
             AlignE::CENTER );
}

}   // namespace coldgold
