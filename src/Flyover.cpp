/**
 * @file Flyover.cpp
 * @brief The flight over the venue.
 * @author Rene Weller
 */
#include "Flyover.h"

#include "Lang.h"
#include "MathUtil.h"

namespace coldgold
{

namespace
{

/**
 * @brief A Catmull-Rom curve's point between its second and third points.
 * @param[in] p0  the point before
 * @param[in] p1  the segment's start
 * @param[in] p2  its end
 * @param[in] p3  the point after
 * @param[in] t   0 .. 1 along the segment
 * @return the point
 */
Vector3 catmull( Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, float t )
{
    const float t2 = t * t, t3 = t2 * t;
    return ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 +
             ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) *
           0.5f;
}

/**
 * @brief A point on a curve through points.
 * @param[in] pts  the points
 * @param[in] i    the segment (from pts[i] to pts[i + 1])
 * @param[in] t    0 .. 1 along it
 * @return the point
 */
Vector3 onCurve( const std::vector<Vector3> &pts, int i, float t )
{
    const int n = static_cast<int>( pts.size() );
    return catmull( pts[std::max( i - 1, 0 )], pts[i], pts[i + 1], pts[std::min( i + 2, n - 1 )], t );
}

}   // namespace

Flyover::Flyover( std::vector<Vector3> eyes, std::vector<Vector3> targets, float fovy, float length )
    : m_eyes( std::move( eyes ) ), m_targets( std::move( targets ) ), m_fovy( fovy ),
      m_length( std::max( length, 0.5f ) )
{
    m_targets.resize( m_eyes.size(), m_eyes.empty() ? Vector3{} : m_eyes.back() );
    if ( !m_eyes.empty() )
    {
        m_cam.position = m_eyes.front();
        m_cam.target = m_targets.front();
    }
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = fovy;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

Flyover Flyover::downInto( const Camera3D &end, float height, float length )
{
    // From high above and behind the start's camera (away from where it looks, a little to the side), down along a
    // curve into it, looking first over the start out along the way ahead, then at it.
    Vector3 f = end.target - end.position;
    f.y = 0.0f;
    f = Vector3Length( f ) < 0.1f ? Vector3{ 1.0f, 0.0f, 0.0f } : Vector3Normalize( f );
    const Vector3        s = { -f.z, 0.0f, f.x }, up = { 0.0f, 1.0f, 0.0f };
    const Vector3        e = end.position, t = end.target;
    const float          h = height;
    std::vector<Vector3> eyes = { e - f * ( h * 1.7f ) + s * ( h * 0.8f ) + up * h,
                                  e - f * ( h * 0.8f ) + s * ( h * 0.42f ) + up * ( h * 0.46f ),
                                  e - f * ( h * 0.18f ) + s * ( h * 0.08f ) + up * ( h * 0.09f ) };
    std::vector<Vector3> targets = { t + f * ( h * 0.5f ), t + f * ( h * 0.18f ), t + f * ( h * 0.02f ) };
    return Flyover( std::move( eyes ), std::move( targets ), 55.0f, length );
}

bool Flyover::update( const InputS &in, float dt, const Camera3D &end )
{
    m_time += dt;
    const bool skip = m_time > 0.25f && ( in.m_accept || in.m_back || in.m_pause || in.m_jump.m_action || in.m_camera );
    if ( skip || m_time >= m_length || m_eyes.empty() ) return false;
    // The start's camera is the flight's last point; the way is measured, so the camera keeps an even pace along it,
    // slow as it sets off and as it lands.
    std::vector<Vector3> eyes = m_eyes, targets = m_targets;
    eyes.push_back( end.position );
    targets.push_back( end.target );
    std::vector<float> lengths;
    float              total = 0.0f;
    for ( size_t i = 0; i + 1 < eyes.size(); ++i )
    {
        lengths.push_back( std::max( Vector3Distance( eyes[i], eyes[i + 1] ), 0.01f ) );
        total += lengths.back();
    }
    const float u = m_time / m_length;
    const float ease = u * u * u * ( u * ( u * 6.0f - 15.0f ) + 10.0f );   // smoother than smoothstep at both ends
    float       s = ease * total;
    int         i = 0;
    while ( i + 1 < static_cast<int>( lengths.size() ) && s > lengths[i] )
    {
        s -= lengths[i];
        ++i;
    }
    const float t = clampf( s / lengths[i], 0.0f, 1.0f );
    m_cam.position = onCurve( eyes, i, t );
    m_cam.target = onCurve( targets, i, t );
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = lerpf( m_fovy, end.fovy, smooth01( ease * 1.15f - 0.15f ) );
    m_cam.projection = end.projection;
    return true;
}

void Flyover::drawInsert( const Ui &ui, const std::string &venue, const std::string &detail,
                          const std::string &hint ) const
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float u = m_time / m_length;
    const float a = smooth01( ( u - 0.08f ) / 0.12f ) * ( 1.0f - smooth01( ( u - 0.9f ) / 0.08f ) );
    auto        fade = [a]( Color c )
    {
        c.a = static_cast<unsigned char>( c.a * clampf( a, 0.0f, 1.0f ) );
        return c;
    };
    // The lower third, sliding in from the left: a gold bar, the venue, the weather and the event.
    const float lw = std::max( ui.width( venue, 30 * s ), ui.width( detail, 19 * s ) ) + 64 * s;
    const float lx = 24 * s - ( 1.0f - a ) * 40 * s, ly = h - 132 * s, lh = 74 * s;
    ui.panel( { lx, ly, lw, lh }, fade( { 10, 18, 34, 200 } ) );
    DrawRectangleRec( { lx, ly + 12 * s, 7 * s, lh - 24 * s }, fade( { 255, 196, 40, 255 } ) );
    ui.text( venue, lx + 28 * s, ly + 9 * s, 30 * s, fade( { 250, 250, 252, 255 } ) );
    ui.text( detail, lx + 28 * s, ly + 45 * s, 19 * s, fade( { 255, 196, 40, 255 } ) );
    // Live, top left.
    const float blink = std::fmod( static_cast<float>( GetTime() ), 1.2f ) < 0.8f ? 1.0f : 0.35f;
    ui.panel( { 24 * s, 24 * s, 96 * s, 36 * s }, fade( { 10, 18, 34, 190 } ) );
    DrawCircleV( { 44 * s, 42 * s }, 7 * s, fade( { 230, 40, 40, static_cast<unsigned char>( 255 * blink ) } ) );
    ui.text( "LIVE", 58 * s, 31 * s, 20 * s, fade( { 250, 250, 252, 255 } ) );
    ui.text( hint, w - 28 * s, h - 46 * s, 20 * s, fade( { 190, 200, 215, 255 } ), AlignE::RIGHT );
}

}   // namespace coldgold
