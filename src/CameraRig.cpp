/**
 * @file CameraRig.cpp
 * @brief The camera.
 * @author Rene Weller
 */
#include "CameraRig.h"

#include "Physics.h"

namespace coldgold
{

namespace
{

/**
 * @brief The jumper's position in the world.
 * @param[in] j  the jump
 * @return x, y, z
 */
Vector3 worldPos( const Jumper &j )
{
    return { j.position().x, j.position().y, j.lateral() };
}

/**
 * @brief The middle of the jumper's body: over the feet when he sits or crouches, ahead of them along the skis when he
 *        lies over them in the air.
 * @param[in] j  the jump
 * @return in the world
 */
Vector3 bodyCentre( const Jumper &j )
{
    const PoseS  &pose = j.pose();
    const Vector3 f = { std::cos( pose.m_skiPitch ), std::sin( pose.m_skiPitch ), 0.0f };
    const Vector3 u = { -std::sin( pose.m_skiPitch ), std::cos( pose.m_skiPitch ), 0.0f };
    const float   lying = clampf( pose.m_flight + 0.5f * pose.m_extend, 0.0f, 1.0f );
    return worldPos( j ) + u * lerpf( 0.62f, 0.38f, lying ) + f * lerpf( -0.05f, 0.6f, lying );
}

constexpr float RailLead = 0.45f;   ///< the landing's camera cuts in this long before the snow (the jump's seconds)
constexpr float RailHold = 0.85f;   ///< ... stays close this far into the outrun (the jump's seconds: the slow motion)
constexpr float RailOut = 1.3f;     ///< ... then draws back over this long before the outrun's camera takes over

}   // namespace

void CameraRig::reset( const Jumper &j )
{
    const Vector3 p = worldPos( j );
    m_pos = p + Vector3{ -7.0f, 3.2f, 1.5f };
    m_target = p + Vector3{ 12.0f, -6.0f, 0.0f };
    m_fov = 55.0f;
    m_landingSet = false;
    m_rail = false;
    m_cam.up = { 0, 1, 0 };
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void CameraRig::updateCloseup( const Jumper &j, const World &world, float dt )
{
    // Fixed to the body's middle, which lies over the feet when he sits or crouches and ahead of them along the skis
    // when he lies over them in the air.
    m_closeTime += dt;
    const Vector3 centre = bodyCentre( j );
    const float   a = ( m_closeAngle < 0.0f ? 25.0f * m_closeTime : m_closeAngle ) * DegToRad;
    m_cam.position = centre + Vector3{ -std::cos( a ) * 3.4f, 0.3f, std::sin( a ) * 3.4f };
    // Behind him on the steep landing hill (or in front in the inrun) it would stand in the snow: lifted out of it.
    float ground = world.terrainY( m_cam.position.x, m_cam.position.z );
    if ( m_cam.position.x > 0.0f ) ground = std::max( ground, j.hill().groundY( m_cam.position.x ) );
    m_cam.position.y = std::max( m_cam.position.y, ground + 0.5f );
    m_cam.target = centre;
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = 45.0f;
    m_cam.projection = CAMERA_PERSPECTIVE;
    m_pos = m_cam.position;
    m_target = centre;
}

void CameraRig::updateRail( const Jumper &j, float out, float dt )
{
    // As the television's landing camera does: on a rail at the side of the landing hill, at a man's height over the
    // snow, a step ahead of him, so the telemark - the front leg out, the back knee down, the arms out - is seen from
    // the side and fills a good part of the picture. Inside the boards on narrow hills. It cuts in and runs with him
    // without lag (the slow motion of the touch-down is his clock, the camera keeps up with it); then it rises, falls
    // back and widens while he glides on, and the outrun's camera takes over from there.
    const Vector3 c = bodyCentre( j );
    const float   k = smooth01( out );
    const float   x = j.position().x + lerpf( 1.6f, -1.0f, k );
    const float   wide = j.hill().widthAt( j.hill().distanceAt( x ) ) * 0.5f - 1.5f;
    const float   side = std::min( lerpf( 6.4f, 9.0f, k ), std::max( 3.0f, wide ) );
    const Vector3 want = { x, j.hill().groundY( x ) + lerpf( 1.25f, 2.6f, k ), j.lateral() + side };
    m_pos = k > 0.0f ? approach3( m_pos, want, 5.0f, dt ) : want;
    m_target = c + Vector3{ 0.3f, -0.1f, 0.0f };
    m_fov = lerpf( 36.0f, 46.0f, k );
    m_cam.position = m_pos;
    m_cam.target = m_target;
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
    m_roll = 0.0f;
}

void CameraRig::update( const Jumper &j, const World &world, ViewE view, float dt )
{
    if ( m_closeup )
    {
        updateCloseup( j, world, dt );
        return;
    }
    // The landing: shortly before the snow the chase and the television cut to the rail camera beside the landing
    // hill (the helmet stays on his head); it stays a moment into the outrun, then the outrun's camera takes over from
    // where it stands.
    if ( view != ViewE::HELMET )
    {
        const PhaseE ph = j.phase();
        const bool   near = ph == PhaseE::FLIGHT && j.tookOff() && j.timeToImpact() < RailLead;
        const bool   after = ( ph == PhaseE::OUTRUN || ph == PhaseE::FALLEN ) && j.phaseTime() < RailHold + RailOut;
        if ( near || ( m_rail && after ) )
        {
            m_rail = true;
            updateRail( j, after ? ( j.phaseTime() - RailHold ) / RailOut : 0.0f, dt );
            return;
        }
    }
    if ( j.phase() == PhaseE::FLIGHT || j.phase() == PhaseE::INRUN || j.phase() == PhaseE::GATE ) m_rail = false;
    const Vector3 p = worldPos( j );
    const Vector2 v2 = j.velocity();
    const float   speed = j.speed();
    Vector3       dir = Vector3Normalize( Vector3{ v2.x, v2.y, 0.0f } + Vector3{ 1e-3f, 0, 0 } );
    Vector3       wantPos = m_pos, wantTarget = m_target;
    float         wantFov = 58.0f, posRate = 6.0f, targetRate = 10.0f;
    m_cam.up = { 0, 1, 0 };

    if ( !( view == ViewE::HELMET && j.phase() == PhaseE::FLIGHT && j.tookOff() ) ) m_helmetOn = false;
    switch ( j.phase() )
    {
    case PhaseE::GATE:
    {
        const InrunPointS g = j.hill().inrunAt( 0.0f );
        const Vector3     down = { std::cos( g.m_angle ), -std::sin( g.m_angle ), 0.0f };
        wantPos = p - down * 6.5f + Vector3{ 0.0f, 3.0f, 1.2f };
        wantTarget = p + down * 25.0f;
        wantFov = 55.0f;
        posRate = targetRate = 3.0f;
        break;
    }
    case PhaseE::INRUN:
    {
        // Low behind, the track rushing towards the edge; wider the faster.
        wantPos = p - dir * 3.6f + Vector3{ 0.0f, 1.35f, 0.0f };
        wantTarget = p + dir * 10.0f + Vector3{ 0.0f, -0.3f, 0.0f };
        wantFov = 50.0f + 14.0f * clampf( speed / 26.0f, 0.0f, 1.0f );
        posRate = 12.0f;
        targetRate = 16.0f;
        m_shake += dt * speed;
        break;
    }
    case PhaseE::FLIGHT:
    {
        if ( view == ViewE::TV )
        {
            // From the side and a little ahead, panning with him; inside the cleared strip beside the boards, above
            // the flags and the crowd.
            const float   d = j.distanceNow();
            const Vector2 q = j.hill().pointAtDistance( d + 14.0f );
            wantPos = { q.x, q.y + 7.0f, j.hill().widthAt( d + 14.0f ) * 0.5f + 6.0f };
            wantTarget = p + Vector3{ 3.0f, -0.5f, 0.0f };
            wantFov = 50.0f;
            posRate = 4.0f;
            targetRate = 20.0f;
            break;
        }
        if ( view == ViewE::HELMET && j.tookOff() )
        {
            // From his helmet: just in front of the goggles, looking along the flight and a little down at the hill
            // coming up. The camera is fixed to him (it moves in his frame, so it does not lag behind), and it banks
            // with him.
            const Vector3 eye = m_eye + m_eyeLook * 0.16f;
            if ( !m_helmetOn ) m_helmOff = m_pos - p;
            m_helmetOn = true;
            m_helmOff = approach3( m_helmOff, eye - p, 14.0f, dt );
            m_pos = p + m_helmOff;
            m_target = m_pos + Vector3Normalize( dir + Vector3{ 0.0f, -0.32f, 0.0f } ) * 12.0f;
            wantPos = m_pos;
            wantTarget = m_target;
            wantFov = 78.0f;
            break;
        }
        // Behind and above, looking down the slope he flies over; it falls away underneath.
        const float   t = smooth01( j.phaseTime() / 0.6f );
        const Vector3 flat = Vector3Normalize( Vector3{ dir.x, dir.y * 0.5f, 0.0f } );
        wantPos = p - flat * lerpf( 3.6f, 6.2f, t ) + Vector3{ 0.0f, lerpf( 1.35f, 2.5f, t ), lerpf( 0.0f, 1.5f, t ) };
        wantTarget = p + dir * 9.0f + Vector3{ 0.0f, -1.8f * t, 0.0f };
        wantFov = 60.0f + 8.0f * clampf( ( speed - 25.0f ) / 8.0f, 0.0f, 1.0f );
        posRate = 11.0f;
        targetRate = 15.0f;
        break;
    }
    case PhaseE::OUTRUN:
    case PhaseE::FALLEN:
    case PhaseE::STOPPED:
    {
        // A camera beside the landing area turns to follow him into the outrun (after the rail camera: at once the
        // last shot, from where the rail left off).
        if ( !m_landingSet )
        {
            const float   d = j.distanceNow() + 22.0f;
            const Vector2 q = j.hill().pointAtDistance( d );
            m_landingSpot = { q.x, q.y + 5.0f, j.hill().widthAt( d ) * 0.5f + 9.0f };
            m_landingSet = true;
        }
        const float since = j.phaseTime() + ( j.phase() == PhaseE::STOPPED ? 3.0f : 0.0f );
        wantPos = Vector3Lerp( m_pos, m_landingSpot, smooth01( since / 1.2f ) );
        wantTarget = p + Vector3{ 0.0f, 0.9f, 0.0f };
        wantFov = 50.0f;
        posRate = 2.5f;
        targetRate = 8.0f;
        if ( j.phase() == PhaseE::STOPPED || since > 2.0f || m_rail )
        {
            // Closer to him at the end, the crowd behind.
            const Vector3 crowd = world.crowdCentre();
            const Vector3 away =
                Vector3Normalize( Vector3{ p.x - crowd.x, 0.0f, p.z - crowd.z } + Vector3{ 0.3f, 0, 0 } );
            wantPos = p + away * 7.0f + Vector3{ 0.0f, 2.2f, 0.0f };
            wantTarget = p + Vector3{ 0.0f, 1.0f, 0.0f };
            wantFov = 46.0f;
            posRate = 1.2f;
        }
        break;
    }
    }

    m_pos = approach3( m_pos, wantPos, posRate, dt );
    m_target = approach3( m_target, wantTarget, targetRate, dt );
    m_fov = approach( m_fov, wantFov, 3.0f, dt );
    // Never below the ground.
    const float ground = world.terrainY( m_pos.x, m_pos.z );
    if ( m_pos.x > 0.0f ) m_pos.y = std::max( m_pos.y, std::max( ground, j.hill().groundY( m_pos.x ) ) + 0.8f );
    Vector3 shake = { 0, 0, 0 };
    if ( j.phase() == PhaseE::INRUN )
    {
        const float a = 0.012f * clampf( speed / 25.0f, 0.0f, 1.0f );
        shake = { 0.0f, a * std::sin( m_shake * 2.3f ), a * std::sin( m_shake * 1.7f + 1.0f ) };
    }
    m_cam.position = m_pos + shake;
    m_cam.target = m_target;
    // Seen from behind in the air the camera banks a little with the jumper: the horizon tips when he does.
    const bool behind = j.phase() == PhaseE::FLIGHT && j.tookOff() && view != ViewE::TV;
    const bool helmet = behind && view == ViewE::HELMET;
    m_roll = approach( m_roll, behind ? ( helmet ? 1.0f : 0.45f ) * TiltAngle * j.pose().m_tilt : 0.0f, helmet ? 20.0f : 5.0f, dt );
    const Vector3 look = Vector3Normalize( m_target - m_pos );
    const Vector3 side = Vector3Normalize( Vector3CrossProduct( look, Vector3{ 0, 1, 0 } ) );
    m_cam.up = Vector3{ 0, 1, 0 } * std::cos( m_roll ) + side * std::sin( m_roll );
    // A short widening as he leaves the table: the jump into the air.
    const float kick = j.phase() == PhaseE::FLIGHT && j.tookOff() ? 7.0f * std::exp( -j.airTime() / 0.45f ) : 0.0f;
    m_cam.fovy = m_fov + kick;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void CameraRig::orbit( const Hill &hill, const World &world, float time )
{
    // High above the landing hill, slowly drifting along it, looking up at the inrun against the sky.
    const float   d = hill.spec().m_k * ( 0.55f + 0.35f * std::sin( time * 0.04f ) );
    const Vector2 q = hill.pointAtDistance( d );
    m_pos = { q.x, q.y + 26.0f, 14.0f * std::sin( time * 0.07f ) };
    m_pos.y = std::max( m_pos.y, world.terrainY( m_pos.x, m_pos.z ) + 10.0f );
    const Vector2 look = hill.inrunAt( hill.inrunLength() * 0.55f ).m_pos;
    m_target = { look.x, look.y - 6.0f, 0.0f };
    m_cam.position = m_pos;
    m_cam.target = m_target;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = 50.0f;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

}   // namespace coldgold
