/**
 * @file Opening.cpp
 * @brief The opening ceremony of the winter games.
 * @author Rene Weller
 */
#include "Opening.h"

#include "Assets.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "Props.h"
#include "Resort.h"
#include "Rng.h"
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
constexpr int   Tiers = 6;             ///< rows of seats
constexpr float TowerZ = -17.0f;       ///< where the cauldron's tower stands
constexpr float TowerTop = 5.5f;       ///< the platform's height
constexpr float ParadeStart = 4.5f;    ///< when the first nation comes in (s)
constexpr float ParadeGap = 2.2f;      ///< seconds between two nations
constexpr float WalkSpeed = 2.4f;      ///< m/s of the parade
constexpr float TorchStart = 28.0f;    ///< when the runner sets off
constexpr float TorchSpeed = 4.2f;     ///< m/s of the runner
constexpr float LitAt = 38.5f;         ///< when the flame is lit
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

}   // namespace

Opening::Opening( const CeremonyS &c, const Figure &figure ) : m_c( c )
{
    m_light = lightPreset( c.m_weather );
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
    for ( Mesh *m : { &m_ground, &m_props, &m_trees, &m_lamps, &m_cap, &m_bowl } )
        if ( m->vertexCount ) UnloadMesh( *m );
    for ( Texture2D *t : { &m_glint, &m_blob } )
        if ( t->id > 0 ) UnloadTexture( *t );
    m_fans.unload();
}

void Opening::buildStadium()
{
    m_ground = ceremonyGround();
    m_panoramaY = panoramaGround( { 0.0f, 3.0f, 0.0f }, 3300.0f, []( float x, float z ) { return ceremonyGroundAt( x, z ); } );
    Rng         rng( 8123u );
    MeshBuilder props, lamps, trees;
    m_spectators.clear();
    // The stands: rows of seats on an oval round the field, rising outward; a gap at the gate (left) and at the tower.
    for ( int r = 0; r < Tiers; ++r )
        for ( int s = 0; s < 72; ++s )
        {
            const float a0 = 2.0f * Pi * static_cast<float>( s ) / 72.0f, a1 = 2.0f * Pi * static_cast<float>( s + 1 ) / 72.0f;
            const float am = 0.5f * ( a0 + a1 );
            // angle 0 is towards +z (the cameras), pi/2 towards +x; the gate lies at -x (3 pi / 2), the tower at -z (pi)
            if ( std::fabs( am - 1.5f * Pi ) < 0.16f || std::fabs( am - Pi ) < 0.22f ) continue;
            const float ax = FieldX + 2.5f + 0.95f * static_cast<float>( r ), az = FieldZ + 2.5f + 0.95f * static_cast<float>( r );
            const float x = std::sin( am ) * ax, z = std::cos( am ) * az;
            const Vector3 tan = Vector3Normalize( { std::cos( am ) * ax, 0.0f, -std::sin( am ) * az } );
            const Vector3 out = { tan.z, 0.0f, -tan.x };
            const float   top = 0.45f * static_cast<float>( r + 1 );
            const float   len = 0.5f * std::hypot( std::sin( a1 ) * ax - std::sin( a0 ) * ax, std::cos( a1 ) * az - std::cos( a0 ) * az ) + 0.05f;
            props.box( { x, top * 0.5f - 0.3f, z }, tan * len, { 0, top * 0.5f + 0.3f, 0 }, out * 0.475f, { 168, 168, 174, 255 } );
            if ( s % 2 == 0 && r % 2 == 1 )
                for ( int k = 0; k < 2; ++k )
                    if ( rng.uniform() < 0.8f )
                        addSpectator( m_spectators, { x + tan.x * ( k - 0.5f ) * 2.2f, top, z + tan.z * ( k - 0.5f ) * 2.2f },
                                      { 0.0f, top, 0.0f }, rng );
        }
    // The tower: stairs up to a platform, a column with the bowl on it.
    for ( int k = 0; k < 11; ++k )
    {
        const float h = TowerTop * static_cast<float>( k + 1 ) / 11.0f;
        props.box( { 0.0f, h * 0.5f, -11.9f + -0.45f * static_cast<float>( k ) }, { 1.3f, 0, 0 }, { 0, h * 0.5f, 0 }, { 0, 0, 0.23f },
                   { 226, 228, 234, 255 } );
    }
    props.box( { 0.0f, TowerTop * 0.5f, TowerZ - 0.2f }, { 2.0f, 0, 0 }, { 0, TowerTop * 0.5f, 0 }, { 0, 0, 1.6f }, { 214, 216, 224, 255 } );
    props.box( { 0.0f, TowerTop + 0.02f, TowerZ - 0.2f }, { 2.05f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 1.65f }, { 232, 188, 64, 255 } );
    props.tube( { 0.0f, TowerTop, TowerZ - 0.4f }, { 0.0f, TowerTop + 1.9f, TowerZ - 0.4f }, 0.22f, 10, { 232, 234, 240, 255 } );
    // Masts with banners' poles round the top of the stands, and the floodlights.
    m_beams.clear();
    for ( int k = 0; k < 8; ++k )
    {
        const float a = 2.0f * Pi * ( static_cast<float>( k ) + 0.5f ) / 8.0f;
        if ( std::fabs( a - 1.5f * Pi ) < 0.3f || std::fabs( a - Pi ) < 0.3f ) continue;
        const float   x = std::sin( a ) * ( FieldX + 11.0f ), z = std::cos( a ) * ( FieldZ + 11.0f );
        const float   h = 17.0f;
        const Vector3 head = { x, h, z };
        props.tube( { x, -0.3f, z }, head, 0.2f, 6, { 120, 126, 136, 255 } );
        const Vector3 in = Vector3Normalize( Vector3{ -x, 0.0f, -z } );
        lamps.box( head + in * 0.2f, { in.z * 0.9f, 0, -in.x * 0.9f }, { 0, 0.55f, 0 }, { in.x * 0.04f, 0, in.z * 0.04f },
                   { 255, 246, 220, 255 } );
        m_beams.push_back( { head + in * 0.3f, { x * 0.15f, 0.6f, z * 0.15f }, 7.5f } );
    }
    // The forest round the stadium.
    for ( int i = 0; i < 900; ++i )
    {
        const float a = rng.range( 0.0f, 2.0f * Pi ), r = rng.range( 46.0f, 190.0f );
        const float x = std::sin( a ) * r, z = std::cos( a ) * r;
        if ( fbm( x * 0.02f + 4.0f, z * 0.02f ) < 0.40f ) continue;
        addTree( trees, { x, ceremonyGroundAt( x, z ) - 0.3f, z }, rng.range( 8.0f, 19.0f ), rng );
    }
    m_props = props.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_cap = GenMeshSphere( 1.0f, 10, 14 );
    m_bowl = GenMeshCylinder( 1.0f, 0.55f, 18 );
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
        w.m_at = { 0.0f, TowerTop * clampf( ( -( z + 11.9f ) ) / 4.5f, 0.0f, 1.0f ), z };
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
    m.skin( p, w.m_bones );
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
        // The flame blooms: the bowl from the field, a little to one side, the crowd's lights behind it.
        const float u = ( t - LitAt ) / ( FlightAt - LitAt );
        m_cam.position = { lerpf( 5.0f, 2.0f, u ), lerpf( 3.2f, 4.6f, u ), lerpf( -5.0f, 2.0f, u ) };
        m_cam.target = { 0.0f, TowerTop + 2.6f, TowerZ - 0.4f };
        m_cam.fovy = 40.0f;
    }
    else
    {
        // The flight over the venues: up, round the stadium, the host's mountains laid out below.
        const float u = smooth01( ( t - FlightAt ) / ( Length - FlightAt ) );
        const float yaw = lerpf( 0.35f, 2.3f, u ), radius = lerpf( 34.0f, 120.0f, u );
        m_cam.position = { std::sin( yaw ) * radius, lerpf( 12.0f, 105.0f, u ), std::cos( yaw ) * radius };
        m_cam.target = { 0.0f, lerpf( 6.0f, 0.0f, u ), 0.0f };
        m_cam.fovy = lerpf( 48.0f, 52.0f, u );
    }
}

bool Opening::update( const InputS &in, const Figure &figure, Audio &audio, float dt )
{
    if ( !m_started )
    {
        m_started = true;
        audio.setCrowd( 0.3f, 0.6f );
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
    // The fireworks after the lighting, over the stadium and the mountains (visible at night above all).
    if ( m_lit && m_time > m_nextRocket && m_time < Length - 2.0f )
    {
        m_nextRocket = m_time + rng.range( 0.35f, 0.75f );
        const Vector3 from = { rng.range( -22.0f, 22.0f ), 4.0f, rng.range( -22.0f, -9.0f ) };
        m_sparks.push_back( { from, { rng.range( -2.0f, 2.0f ), rng.range( 15.0f, 19.0f ), 0.0f }, 1.0f, 1.0f, { 255, 226, 160, 255 }, 0 } );
    }
    std::vector<SparkS> born;
    for ( SparkS &p : m_sparks )
    {
        p.m_life -= dt;
        p.m_pos = p.m_pos + p.m_vel * dt;
        if ( p.m_kind == 0 )
        {
            p.m_vel.y -= 5.0f * dt;
            if ( p.m_life <= 0.0f )
            {
                static const Color pal[6] = { { 255, 80, 70, 255 }, { 255, 206, 70, 255 }, { 120, 190, 255, 255 },
                                              { 250, 250, 255, 255 }, { 140, 240, 160, 255 }, { 255, 140, 220, 255 } };
                const Color tint = pal[rng.below( 6 )];
                for ( int i = 0; i < 56; ++i )
                {
                    const float y = 1.0f - 2.0f * ( static_cast<float>( i ) + 0.5f ) / 56.0f, r = std::sqrt( 1.0f - y * y );
                    const float a = 2.4f * static_cast<float>( i ), life = rng.range( 1.5f, 2.2f );
                    born.push_back( { p.m_pos, Vector3{ std::cos( a ) * r, y, std::sin( a ) * r } * rng.range( 6.0f, 8.5f ), life, life,
                                      i % 6 == 0 ? Color{ 255, 250, 235, 255 } : tint, 1 } );
                }
            }
        }
        else if ( p.m_kind == 1 )
        {
            p.m_vel = p.m_vel * std::max( 0.0f, 1.0f - 1.5f * dt );
            p.m_vel.y -= 5.0f * dt;
        }
    }
    std::erase_if( m_sparks, []( const SparkS &p ) { return p.m_life <= 0.0f; } );
    for ( const SparkS &p : born ) m_sparks.push_back( p );
    const bool skip = m_time > 1.0f && ( in.m_accept || in.m_back || in.m_pause || in.m_jump.m_action || in.m_camera );
    return !skip && m_time < Length;
}

void Opening::drawScene( Renderer &r, const Figure &figure, bool shadow )
{
    const bool night = m_light.m_night > 0.5f;
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_props, SurfaceE::BUILT );
    if ( night )
        r.draw( m_lamps, SurfaceE::GLOW );
    else
        r.draw( m_lamps, SurfaceE::PLAIN, MatrixIdentity(), { 90, 92, 100, 255 } );
    // The cauldron's bowl on its column.
    r.draw( m_bowl, SurfaceE::PLAIN, MatrixMultiply( MatrixScale( 1.0f, 1.0f, 1.0f ), MatrixTranslate( 0.0f, TowerTop + 1.5f, TowerZ - 0.4f ) ),
            { 228, 188, 70, 255 } );
    m_fans.draw( r, figure );
    if ( figure.ready() )
        for ( const WalkerS &w : m_walkers )
        {
            if ( w.m_bones.empty() ) continue;
            // Not in yet (beyond the gate): not drawn.
            if ( w.m_at.x < -28.0f ) continue;
            const SkinModel &m = figure.body( w.m_body );
            const Matrix     world = MatrixMultiply( MatrixRotateY( w.m_yaw ), MatrixTranslate( w.m_at.x, w.m_at.y, w.m_at.z ) );
            r.setSuit( w.m_outfit.m_suitA, w.m_outfit.m_suitB, w.m_outfit.m_suitC, w.m_outfit.m_layout, w.m_outfit.m_accent );
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                if ( i < static_cast<int>( m.m_skinned.size() ) && !m.m_skinned[i] ) continue;
                const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
                if ( shadow || m.m_body.meshes[i].vertexCount < 3000 )
                    r.drawSkinned( m.m_body.meshes[i], material, w.m_bones.data(), static_cast<int>( w.m_bones.size() ), world );
                else
                    r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, w.m_outfit.m_bib, w.m_outfit.m_nation, w.m_body == 1 ),
                                   w.m_bones.data(), static_cast<int>( w.m_bones.size() ), world );
            }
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
        const Matrix  world = MatrixMultiply( MatrixRotateY( w.m_yaw ), MatrixTranslate( w.m_at.x, w.m_at.y, w.m_at.z ) );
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
        if ( p.m_kind == 2 )
        {
            const Color c = { 255, static_cast<unsigned char>( 90 + 120 * age ), static_cast<unsigned char>( 30 + 80 * age * age ), static_cast<unsigned char>( 190.0f * age ) };
            DrawBillboard( m_cam, m_blob, p.m_pos, 0.35f + 0.9f * age * m_flame, c );
            continue;
        }
        const float fade = p.m_kind == 0 ? 1.0f : age * age;
        const Color c = { p.m_color.r, p.m_color.g, p.m_color.b, static_cast<unsigned char>( 255.0f * fade ) };
        DrawBillboard( m_cam, m_glint, p.m_pos, p.m_kind == 0 ? 2.2f : 1.0f + 1.6f * age, c );
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    EndBlendMode();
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
    drawInsert( ui, hint );
    const float black = std::max( 1.0f - smooth01( m_time / 0.8f ), smooth01( ( m_time - ( Length - 0.8f ) ) / 0.8f ) );
    if ( black > 0.0f )
        DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), { 0, 0, 0, static_cast<unsigned char>( 255.0f * black ) } );
}

void Opening::drawInsert( const Ui &ui, const std::string &hint ) const
{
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
