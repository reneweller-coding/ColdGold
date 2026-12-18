/**
 * @file KissCry.cpp
 * @brief The kiss and cry: its platform, bench, backdrop and the coach on the bench.
 * @author Rene Weller
 */
#include "KissCry.h"

#include "Lang.h"
#include "MathUtil.h"
#include "MeshBuilder.h"

#include <raymath.h>

#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Raise = 0.20f;       ///< the platform's floor over the ground (m)
constexpr float SeatGap = 0.31f;     ///< the athlete and the coach this far either side of the bench's middle (m)

/**
 * @brief A frame from its axes and origin.
 * @param[in] x  first axis
 * @param[in] y  second
 * @param[in] z  third
 * @param[in] o  origin
 * @return the matrix
 */
Matrix frameOf( Vector3 x, Vector3 y, Vector3 z, Vector3 o )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = o.x, m.m13 = o.y, m.m14 = o.z;
    return m;
}

/**
 * @brief The coach's floor: the platform's (a flat floor at its height).
 * @param[in] context  the kiss and cry's frame
 * @return its height
 */
float platformFloor( const void *context, float, float )
{
    return static_cast<const Matrix *>( context )->m13;
}

}   // namespace

KissCry::~KissCry()
{
    unload();
}

void KissCry::unload()
{
    m_coach.unload();
    if ( !m_built ) return;
    UnloadMesh( m_props );
    UnloadMesh( m_glow );
    m_built = false;
}

void KissCry::place( Vector3 floor, Vector3 face, unsigned seed, MotionGroundF ground, const void *context )
{
    face.y = 0.0f;
    face = Vector3Length( face ) > 1e-3f ? Vector3Normalize( face ) : Vector3{ 0.0f, 0.0f, 1.0f };
    const Vector3 up = { 0.0f, 1.0f, 0.0f }, left = Vector3CrossProduct( up, face );
    m_ground = ground;
    m_groundOf = context;
    m_seed = seed;
    // The platform stands level at the highest of its corners' ground (and a little over it).
    float top = floor.y;
    if ( ground )
        for ( float sx : { -2.6f, 0.0f, 2.6f } )
            for ( float sz : { -1.2f, 0.0f, 1.2f } )
            {
                const Vector3 p = floor + left * sx + face * sz;
                top = std::fmax( top, ground( context, p.x, p.z ) );
            }
    m_frame = frameOf( left, up, face, { floor.x, top + Raise, floor.z } );
    m_seat = frameOf( left, up, face, Vector3Transform( { SeatGap, 0.0f, 0.0f }, m_frame ) );
    // The coach in his team's jacket on the other half of the bench, looking the same way.
    // (Never the bench's own colour: on a red bench a dark blue or green jacket, on a blue one a red or a dark one.)
    static const Color jackets[4] = {
        { 30, 50, 120, 255 }, { 20, 110, 70, 255 }, { 190, 40, 40, 255 }, { 40, 40, 48, 255 } };
    m_coach.clear();
    m_coach.setGround( &platformFloor, &m_frame );
    const Vector3 at = Vector3Transform( { -SeatGap, 0.0f, 0.0f }, m_frame );
    m_coach.add( SidelineE::BENCH, at, at + face * 10.0f, seed * 7u + 3u, jackets[( seed % 2u ? 0u : 2u ) + ( seed / 2u ) % 2u] );
    m_placed = true;
}

void KissCry::build()
{
    if ( m_built || !IsWindowReady() || !m_placed ) return;
    m_built = true;
    MeshBuilder props, glow;
    // Everything in the platform's own frame (x to the sitters' left, z the way they look; drawn with m_frame).
    auto box = []( MeshBuilder &mb, Vector3 c, float hx, float hy, float hz, Color col )
    { mb.box( c, { hx, 0.0f, 0.0f }, { 0.0f, hy, 0.0f }, { 0.0f, 0.0f, hz }, col ); };
    // The platform (down into the ground where it falls away) with a carpet, the bench with its back.
    box( props, { 0.0f, -0.40f, 0.0f }, 2.7f, 0.40f, 1.35f, { 196, 200, 210, 255 } );
    const Color red = m_seed % 2u ? Color{ 190, 30, 60, 255 } : Color{ 30, 70, 160, 255 };
    box( props, { 0.0f, 0.005f, 0.30f }, 2.4f, 0.006f, 1.0f, { 70, 72, 80, 255 } );
    box( props, { 0.0f, 0.43f, -0.05f }, 1.2f, 0.03f, 0.25f, red );
    box( props, { 0.0f, 0.20f, -0.08f }, 1.15f, 0.20f, 0.20f, { 90, 24, 40, 255 } );
    box( props, { 0.0f, 0.78f, -0.33f }, 1.2f, 0.28f, 0.04f, red );
    // The backdrop: a wall of panels in the venue's colours, a band across it and its frame.
    static const Color walls[4] = {
        { 40, 70, 150, 255 }, { 120, 40, 90, 255 }, { 30, 110, 120, 255 }, { 200, 90, 30, 255 } };
    const Color wall = walls[( m_seed / 3u ) % 4u];
    const Color dark = { static_cast<unsigned char>( wall.r * 0.6f ), static_cast<unsigned char>( wall.g * 0.6f ),
                         static_cast<unsigned char>( wall.b * 0.6f ), 255 };
    for ( int k = 0; k < 4; ++k )
        box( props, { -1.95f + 1.3f * k, 1.35f, -1.05f }, 0.63f, 1.35f, 0.06f, k % 2 ? wall : dark );
    box( props, { 0.0f, 1.80f, -0.98f }, 2.6f, 0.16f, 0.02f, { 245, 245, 248, 255 } );
    for ( int k = 0; k < 6; ++k )
        box( props, { -2.15f + 0.86f * k, 1.80f, -0.955f }, 0.30f, 0.07f, 0.01f,
             k % 2 ? Color{ 30, 30, 36, 255 } : wall );
    box( props, { 0.0f, 2.74f, -1.05f }, 2.65f, 0.04f, 0.08f, { 60, 62, 70, 255 } );
    // (A thin, warm strip: at night the bloom makes a bright bar of it.)
    box( glow, { 0.0f, 2.55f, -0.97f }, 1.5f, 0.035f, 0.02f, { 220, 196, 150, 255 } );
    // Flower boxes at both ends of the bench.
    static const Color petals[4] = {
        { 230, 50, 80, 255 }, { 250, 220, 80, 255 }, { 250, 250, 252, 255 }, { 210, 110, 200, 255 } };
    for ( float sx : { -1.75f, 1.75f } )
    {
        box( props, { sx, 0.22f, -0.40f }, 0.30f, 0.22f, 0.22f, { 240, 240, 240, 255 } );
        box( props, { sx, 0.50f, -0.40f }, 0.26f, 0.07f, 0.18f, { 40, 110, 50, 255 } );
        for ( int k = 0; k < 9; ++k )
            box( props, { sx - 0.21f + 0.052f * k, 0.60f + 0.05f * ( k % 3 ), -0.48f + 0.08f * ( k % 2 ) }, 0.035f,
                 0.035f, 0.035f, petals[k % 4] );
    }
    // The monitor for the marks on its post before the bench, its screen towards them.
    // (Off to the coach's side, out of the television camera's picture.)
    box( props, { -3.15f, 1.15f, 0.95f }, 0.03f, 1.15f, 0.03f, { 40, 40, 44, 255 } );
    box( props, { -2.85f, 2.15f, 0.95f }, 0.46f, 0.28f, 0.05f, { 24, 24, 28, 255 } );
    box( glow, { -2.85f, 2.15f, 0.895f }, 0.42f, 0.24f, 0.004f, { 60, 120, 210, 255 } );
    m_props = props.build();
    m_glow = glow.build();
}

void KissCry::update( const Figure &figure, float t, float mood, Vector3 camera, float dt )
{
    if ( !m_placed ) return;
    SidelineCueS cue;
    cue.m_focus = Vector3Transform( { 0.0f, 2.2f, 1.0f }, m_frame );
    cue.m_signal = t < ScoreAt ? -1.0f : t - ScoreAt;
    cue.m_mood = mood;
    cue.m_between = false;
    m_coach.update( figure, cue, camera, dt );
}

void KissCry::draw( Renderer &r, const Figure &figure ) const
{
    if ( !m_placed ) return;
    const_cast<KissCry *>( this )->build();
    if ( !m_built ) return;
    r.draw( m_props, SurfaceE::PLAIN, m_frame, WHITE );
    r.draw( m_glow, SurfaceE::GLOW, m_frame, WHITE );
    m_coach.draw( r, figure );
}

Camera3D KissCry::camera( float t ) const
{
    // Before the platform, a little to the athlete's side and above the eyes, pushing in slowly on the two.
    const float push = smooth01( t / ( Show + 1.0f ) );
    Camera3D    c{};
    // (The two a little left of the middle: the lower third stands on the right.)
    c.position = Vector3Transform( { 0.95f - 0.15f * push, 1.75f - 0.15f * push, 5.5f - 0.9f * push }, m_frame );
    c.target = Vector3Transform( { 0.42f, 1.0f, 0.0f }, m_frame );
    c.up = { 0.0f, 1.0f, 0.0f };
    c.fovy = 40.0f;
    c.projection = CAMERA_PERSPECTIVE;
    return c;
}

void KissCry::drawPanel( const Ui &ui, float t, const std::string &score, const std::string &place, bool best,
                         const std::string &hint, const std::string &title )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color ink = { 250, 250, 252, 255 }, dim = { 170, 182, 200, 255 }, accent = { 255, 196, 40, 255 };
    const float in = smooth01( t / 0.35f );
    const float pw = 420 * s, ph = 150 * s, px = w - pw - 32 * s, py = h - ph - 70 * s + ( 1.0f - in ) * 40 * s;
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, static_cast<unsigned char>( 200 * in ) } );
    ui.text( title, px + 20 * s, py + 12 * s, 26 * s, accent );
    if ( t < ScoreAt )
    {
        // Waiting: three dots that come and go.
        const int dots = 1 + static_cast<int>( t * 2.5f ) % 3;
        ui.text( std::string( L( "Die Wertung kommt", "The score is coming" ) ) + std::string( static_cast<size_t>( dots ), '.' ),
                 px + 20 * s, py + 64 * s, 22 * s, dim );
        return;
    }
    const float pop = 1.0f + 0.3f * ( 1.0f - smooth01( ( t - ScoreAt ) / 0.3f ) );
    ui.text( score, px + pw - 24 * s, py + 46 * s, 46 * s * pop, accent, AlignE::RIGHT );
    if ( !place.empty() ) ui.text( place, px + 20 * s, py + 62 * s, 22 * s, ink );
    if ( best ) ui.text( L( "Neue Bestleistung!", "New personal best!" ), px + 20 * s, py + 100 * s, 20 * s, goodColor() );
    if ( !hint.empty() ) ui.text( hint, w * 0.5f, h - 40 * s, 20 * s, dim, AlignE::CENTER );
}

CheerResultE KissCry::resultOf( int place, bool best, bool fell, float &mood )
{
    if ( fell )
    {
        mood = -0.6f;
        return CheerResultE::POOR;
    }
    if ( place == 1 )
    {
        mood = 1.0f;
        return CheerResultE::WIN;
    }
    if ( best )
    {
        mood = 0.9f;
        return CheerResultE::RECORD;
    }
    if ( place <= 3 )
    {
        mood = 0.7f;
        return CheerResultE::PODIUM;
    }
    if ( place <= 8 )
    {
        mood = 0.2f;
        return CheerResultE::GOOD;
    }
    mood = -0.5f;
    return CheerResultE::POOR;
}

}   // namespace coldgold
