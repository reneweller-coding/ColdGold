/**
 * @file TrickReplay.cpp
 * @brief The snowboard run's replay: the kept frames, the biggest air picked, the cameras.
 * @author Rene Weller
 */
#include "TrickReplay.h"

#include "MathUtil.h"

#include <raymath.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float AirRate = 1.0f / 61.0f;     ///< kept so often in the air (s; a little under a frame at 60)
constexpr float SnowRate = 1.0f / 21.0f;    ///< ... on the snow (shown at speed only, round the jump)
constexpr size_t MostFrames = 4000;         ///< a long slopestyle run at most (some 20 MB)
constexpr float  Before = 1.0f;             ///< the replay begins so long before the take-off (s)
constexpr float  After = 1.0f;              ///< ... and ends so long after the landing
constexpr float  Pace = 0.9f;               ///< its own pace (the slow motion round the top on it)

}   // namespace

void TrickReplay::clear()
{
    m_frames.clear();
    m_on = false;
}

void TrickReplay::record( float t, const Matrix &world, const SnowboardBody &body, bool air )
{
    if ( m_on ) return;
    if ( !m_frames.empty() )
    {
        if ( t < m_frames.back().m_t ) m_frames.clear();   // (a new run without clear())
        else if ( t - m_frames.back().m_t < ( air || m_frames.back().m_air ? AirRate : SnowRate ) )
            return;
    }
    if ( m_frames.size() >= MostFrames ) m_frames.erase( m_frames.begin(), m_frames.begin() + MostFrames / 4 );
    FrameS f;
    f.m_t = t;
    f.m_world = world;
    f.m_air = air;
    f.m_shot = body.shot();
    if ( f.m_shot.m_bones.empty() ) return;
    m_frames.push_back( std::move( f ) );
}

bool TrickReplay::start( const std::function<Vector3( Vector3 top )> &tvEye )
{
    m_on = false;
    // The longest flight of the run (a kicker's, the biggest hit out of the pipe).
    int   from = -1, to = -1;
    float best = 0.4f;
    for ( int i = 0; i < static_cast<int>( m_frames.size() ); ++i )
    {
        if ( !m_frames[i].m_air ) continue;
        int j = i;
        while ( j + 1 < static_cast<int>( m_frames.size() ) && m_frames[j + 1].m_air ) ++j;
        if ( m_frames[j].m_t - m_frames[i].m_t > best )
        {
            best = m_frames[j].m_t - m_frames[i].m_t;
            from = i;
            to = j;
        }
        i = j;
    }
    if ( from < 0 ) return false;
    // Its top: the super slow motion round it, the television camera beside it.
    int top = from;
    for ( int i = from; i <= to; ++i )
        if ( m_frames[i].m_world.m13 > m_frames[top].m_world.m13 ) top = i;
    const Matrix &w = m_frames[top].m_world;
    m_eye = tvEye( { w.m12, w.m13, w.m14 } );
    m_t = std::max( m_frames.front().m_t, m_frames[from].m_t - Before );
    m_end = std::min( m_frames.back().m_t, m_frames[to].m_t + After );
    m_director.start( ReplayCamE::TV, { m_frames[top].m_t } );
    m_head = { 1.0f, 0.0f, 0.0f };
    m_on = true;
    m_at = subject();
    return true;
}

bool TrickReplay::update( float dt, bool skip, bool camera )
{
    if ( !m_on ) return false;
    if ( skip )
    {
        m_on = false;
        return false;
    }
    if ( camera ) m_director.next();
    m_t += dt * Pace * m_director.pace( m_t );
    if ( m_t >= m_end ) m_on = false;
    return m_on;
}

int TrickReplay::frameAt( float t ) const
{
    if ( m_frames.empty() ) return -1;
    const auto it = std::upper_bound( m_frames.begin(), m_frames.end(), t,
                                      []( float v, const FrameS &f ) { return v < f.m_t; } );
    return std::max( 0, static_cast<int>( it - m_frames.begin() ) - 1 );
}

void TrickReplay::show( SnowboardBody &body ) const
{
    const int i = frameAt( m_t );
    if ( i < 0 ) return;
    const FrameS &a = m_frames[i];
    if ( i + 1 >= static_cast<int>( m_frames.size() ) ||
         a.m_shot.m_bones.size() != m_frames[i + 1].m_shot.m_bones.size() ||
         a.m_shot.m_tumbling != m_frames[i + 1].m_shot.m_tumbling )
    {
        body.show( a.m_shot );
        return;
    }
    // Between two kept moments the skin blends (in the slow motion the limbs move on smoothly, not frame by frame).
    const FrameS &b = m_frames[i + 1];
    const float   f = clampf( ( m_t - a.m_t ) / std::max( b.m_t - a.m_t, 1e-4f ), 0.0f, 1.0f );
    static thread_local SnowboardBody::ShotS s;
    s = a.m_shot;
    for ( size_t k = 0; k < s.m_bones.size(); ++k )
    {
        float       *p = &s.m_bones[k].m0;
        const float *q = &b.m_shot.m_bones[k].m0;
        for ( int e = 0; e < 16; ++e ) p[e] += ( q[e] - p[e] ) * f;
    }
    body.show( s );
}

Matrix TrickReplay::world() const
{
    const int i = frameAt( m_t );
    if ( i < 0 ) return MatrixIdentity();
    const FrameS &a = m_frames[i];
    if ( i + 1 >= static_cast<int>( m_frames.size() ) ) return a.m_world;
    const FrameS &b = m_frames[i + 1];
    const float   f = clampf( ( m_t - a.m_t ) / std::max( b.m_t - a.m_t, 1e-4f ), 0.0f, 1.0f );
    // The place along a line, the turn along the shortest arc (a spin stays a spin).
    const Quaternion qa = QuaternionFromMatrix( a.m_world ), qb = QuaternionFromMatrix( b.m_world );
    const Quaternion q = QuaternionSlerp( qa, qb, f );
    const Vector3    pa = { a.m_world.m12, a.m_world.m13, a.m_world.m14 };
    const Vector3    p = Vector3Lerp( pa, { b.m_world.m12, b.m_world.m13, b.m_world.m14 }, f );
    return MatrixMultiply( QuaternionToMatrix( q ), MatrixTranslate( p.x, p.y, p.z ) );
}

Vector3 TrickReplay::subject() const
{
    const Matrix w = world();
    return Vector3{ w.m12, w.m13, w.m14 } + Vector3{ w.m4, w.m5, w.m6 } * 0.9f;
}

Camera3D TrickReplay::camera( const std::function<float( float, float )> &ground, float dt )
{
    const Vector3 at = subject();
    if ( dt > 0.0f && Vector3Distance( at, m_at ) > 0.02f )
    {
        const Vector3 d = { at.x - m_at.x, 0.0f, at.z - m_at.z };
        if ( Vector3Length( d ) > 0.01f ) m_head = d;
    }
    m_at = at;
    if ( m_director.kind() == ReplayCamE::DRONE ) return m_director.drone( at, m_head, ground, dt );
    if ( m_director.kind() == ReplayCamE::CABLE ) return m_director.cable( at, m_head, ground, dt );
    // The television camera on its tripod: panning with the rider on a long lens, the rider filling the picture.
    Camera3D cam = {};
    cam.position = m_eye;
    cam.target = at;
    cam.up = { 0.0f, 1.0f, 0.0f };
    const float far = std::max( Vector3Distance( m_eye, at ), 1.0f );
    cam.fovy = clampf( 2.0f * std::atan( 3.0f / far ) * RadToDeg, 9.0f, 50.0f );
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

}   // namespace coldgold
