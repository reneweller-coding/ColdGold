/**
 * @file Hill.cpp
 * @brief The hills and their geometry.
 * @author Rene Weller
 */
#include "Hill.h"

#include "Physics.h"

namespace coldgold
{

namespace
{

constexpr float XStep = 0.1f;     ///< sampling of the landing profile along the reference flight (m)
constexpr float ArcStep = 0.1f;   ///< sampling of the profile after the reference landing (m)

/**
 * @brief The height of a path at an x (linear between its points).
 * @param[in] path  points with growing x
 * @param[in] x     where
 * @return y
 */
float pathY( const std::vector<Vector2> &path, float x )
{
    if ( x <= path.front().x ) return path.front().y;
    if ( x >= path.back().x ) return path.back().y;
    size_t lo = 0, hi = path.size() - 1;
    while ( hi - lo > 1 )
    {
        const size_t mid = ( lo + hi ) / 2;
        if ( path[mid].x <= x )
            lo = mid;
        else
            hi = mid;
    }
    const float t = ( x - path[lo].x ) / std::max( path[hi].x - path[lo].x, 1e-6f );
    return lerpf( path[lo].y, path[hi].y, t );
}

/**
 * @brief The clearance the profile keeps below the reference flight.
 * @param[in] xi      x over the reference landing's x (0..1)
 * @param[in] table   the table's height
 * @param[in] shape   how high the flight passes over the knoll
 * @return metres
 */
float clearance( float xi, float table, float shape )
{
    xi = clampf( xi, 0.0f, 1.0f );
    return ( 1.0f - xi ) * ( table + shape * xi );
}

}   // namespace

const std::vector<HillSpecS> &hillSpecs()
{
    static const std::vector<HillSpecS> specs = []
    {
        std::vector<HillSpecS> v;
        HillSpecS              n;
        n.m_name = "Talblick";
        n.m_kind = "Normalschanze";
        n.m_k = 95.0f;
        n.m_hs = 106.0f;
        n.m_kPoints = 60.0f;
        n.m_meterValue = 2.0f;
        n.m_inrunAngle = 35.0f;
        n.m_tableAngle = 10.5f;
        n.m_r1 = 88.0f;
        n.m_tableLength = 6.0f;
        n.m_inrunLength = 82.0f;
        n.m_tableHeight = 2.6f;
        n.m_clearance = 5.5f;
        n.m_r2 = 95.0f;
        n.m_outrun = 80.0f;
        n.m_widthBase = 10.0f;
        n.m_widthK = 26.0f;
        n.m_widthOutrun = 44.0f;
        n.m_headFactor = 7.0f;
        n.m_tailFactor = 8.5f;
        n.m_windMean = 0.3f;
        n.m_windSpread = 0.7f;
        n.m_gustiness = 0.4f;
        n.m_seed = 11;
        v.push_back( n );

        HillSpecS l;
        l.m_name = "Silberkamm";
        l.m_kind = "Großschanze";
        l.m_seed = 23;
        v.push_back( l );

        HillSpecS f;
        f.m_name = "Himmelsleiter";
        f.m_kind = "Flugschanze";
        f.m_k = 200.0f;
        f.m_hs = 235.0f;
        f.m_kPoints = 120.0f;
        f.m_meterValue = 1.2f;
        f.m_inrunAngle = 37.0f;
        f.m_tableAngle = 11.0f;
        f.m_r1 = 125.0f;
        f.m_tableLength = 8.0f;
        f.m_inrunLength = 118.0f;
        f.m_tableHeight = 4.0f;
        f.m_clearance = 12.0f;
        f.m_r2 = 150.0f;
        f.m_outrun = 120.0f;
        f.m_widthBase = 14.0f;
        f.m_widthK = 40.0f;
        f.m_widthOutrun = 64.0f;
        f.m_headFactor = 10.8f;
        f.m_tailFactor = 13.1f;
        f.m_windMean = 0.5f;
        f.m_windSpread = 1.1f;
        f.m_gustiness = 0.6f;
        f.m_seed = 37;
        v.push_back( f );

        // The new hills come after the first three, so the records kept by index stay where they were.
        HillSpecS b;   // a short outrun that ends uphill: the counter slope brakes the jumper
        b.m_name = "Bergsee";
        b.m_kind = "Großschanze";
        b.m_k = 115.0f;
        b.m_hs = 128.0f;
        b.m_meterValue = 1.8f;
        b.m_inrunAngle = 35.0f;
        b.m_tableAngle = 11.0f;
        b.m_r1 = 98.0f;
        b.m_tableLength = 6.5f;
        b.m_inrunLength = 91.0f;
        b.m_tableHeight = 3.0f;
        b.m_clearance = 6.8f;
        b.m_r2 = 100.0f;
        b.m_outrun = 28.0f;
        b.m_counterHill = 14.0f;
        b.m_widthBase = 12.0f;
        b.m_widthK = 29.0f;
        b.m_widthOutrun = 46.0f;
        b.m_headFactor = 7.6f;
        b.m_tailFactor = 9.2f;
        b.m_light = LightE::SUNSET;
        b.m_seed = 53;
        v.push_back( b );

        HillSpecS n2;   // under floodlights
        n2.m_name = "Lichterberg";
        n2.m_kind = "Großschanze";
        n2.m_k = 130.0f;
        n2.m_hs = 145.0f;
        n2.m_meterValue = 1.8f;
        n2.m_inrunAngle = 36.0f;
        n2.m_tableAngle = 11.0f;
        n2.m_r1 = 105.0f;
        n2.m_tableLength = 6.8f;
        n2.m_inrunLength = 98.0f;
        n2.m_tableHeight = 3.2f;
        n2.m_clearance = 7.5f;
        n2.m_r2 = 110.0f;
        n2.m_outrun = 95.0f;
        n2.m_widthBase = 13.0f;
        n2.m_widthK = 31.0f;
        n2.m_widthOutrun = 50.0f;
        n2.m_headFactor = 8.4f;
        n2.m_tailFactor = 10.2f;
        n2.m_windMean = 0.2f;
        n2.m_windSpread = 0.7f;
        n2.m_gustiness = 0.35f;
        n2.m_light = LightE::NIGHT;
        n2.m_seed = 67;
        v.push_back( n2 );

        HillSpecS a;   // the biggest: a flying hill in grey weather and falling snow
        a.m_name = "Adlerwand";
        a.m_kind = "Flugschanze";
        a.m_k = 215.0f;
        a.m_hs = 250.0f;
        a.m_kPoints = 120.0f;
        a.m_meterValue = 1.2f;
        a.m_inrunAngle = 38.0f;
        a.m_tableAngle = 11.0f;
        a.m_r1 = 130.0f;
        a.m_tableLength = 8.5f;
        a.m_inrunLength = 124.0f;
        a.m_tableHeight = 4.2f;
        a.m_clearance = 13.0f;
        a.m_r2 = 160.0f;
        a.m_outrun = 130.0f;
        a.m_widthBase = 15.0f;
        a.m_widthK = 42.0f;
        a.m_widthOutrun = 68.0f;
        a.m_headFactor = 11.5f;
        a.m_tailFactor = 13.9f;
        a.m_windMean = 0.6f;
        a.m_windSpread = 1.2f;
        a.m_gustiness = 0.7f;
        a.m_light = LightE::OVERCAST;
        a.m_seed = 79;
        v.push_back( a );

        HillSpecS m;   // a small hill to learn on, in the sun
        m.m_name = "Wiesenbühl";
        m.m_kind = "Mittelschanze";
        m.m_k = 75.0f;
        m.m_hs = 85.0f;
        m.m_kPoints = 60.0f;
        m.m_meterValue = 2.2f;
        m.m_inrunAngle = 34.0f;
        m.m_tableAngle = 10.5f;
        m.m_r1 = 76.0f;
        m.m_tableLength = 5.5f;
        m.m_inrunLength = 70.0f;
        m.m_tableHeight = 2.2f;
        m.m_clearance = 4.4f;
        m.m_r2 = 82.0f;
        m.m_outrun = 70.0f;
        m.m_widthBase = 9.0f;
        m.m_widthK = 22.0f;
        m.m_widthOutrun = 40.0f;
        m.m_headFactor = 6.2f;
        m.m_tailFactor = 7.5f;
        m.m_windMean = 0.2f;
        m.m_windSpread = 0.6f;
        m.m_gustiness = 0.35f;
        m.m_seed = 89;
        v.push_back( m );

        HillSpecS p;   // ski flying at night
        p.m_name = "Polarstern";
        p.m_kind = "Flugschanze";
        p.m_k = 185.0f;
        p.m_hs = 215.0f;
        p.m_kPoints = 120.0f;
        p.m_meterValue = 1.2f;
        p.m_inrunAngle = 36.5f;
        p.m_tableAngle = 11.0f;
        p.m_r1 = 120.0f;
        p.m_tableLength = 7.8f;
        p.m_inrunLength = 112.0f;
        p.m_tableHeight = 3.8f;
        p.m_clearance = 11.0f;
        p.m_r2 = 145.0f;
        p.m_outrun = 115.0f;
        p.m_widthBase = 13.5f;
        p.m_widthK = 38.0f;
        p.m_widthOutrun = 60.0f;
        p.m_headFactor = 10.2f;
        p.m_tailFactor = 12.4f;
        p.m_windMean = 0.4f;
        p.m_windSpread = 1.0f;
        p.m_gustiness = 0.5f;
        p.m_light = LightE::NIGHT;
        p.m_seed = 97;
        v.push_back( p );
        return v;
    }();
    return specs;
}

InrunPointS Hill::inrunAt( float u ) const
{
    const float alpha = m_spec.m_tableAngle * DegToRad;
    const float gamma = m_spec.m_inrunAngle * DegToRad;
    const float r1 = m_spec.m_r1;
    const float table = m_spec.m_tableLength;
    const float arc = r1 * ( gamma - alpha );
    const float back = m_spec.m_inrunLength - u;   // metres back up from the edge
    auto        down = []( float a ) { return Vector2{ std::cos( a ), -std::sin( a ) }; };
    InrunPointS p;
    if ( back <= table )
    {
        p.m_pos = down( alpha ) * ( -back );
        p.m_angle = alpha;
        return p;
    }
    const Vector2 tableStart = down( alpha ) * ( -table );
    const Vector2 centre = tableStart + Vector2{ std::sin( alpha ), std::cos( alpha ) } * r1;
    auto          onArc = [&]( float phi ) { return centre - Vector2{ std::sin( phi ), std::cos( phi ) } * r1; };
    if ( back <= table + arc )
    {
        const float phi = alpha + ( back - table ) / r1;
        p.m_pos = onArc( phi );
        p.m_angle = phi;
        p.m_curvature = 1.0f / r1;
        return p;
    }
    p.m_pos = onArc( gamma ) - down( gamma ) * ( back - table - arc );
    p.m_angle = gamma;
    return p;
}

void Hill::build( const HillSpecS &spec )
{
    m_spec = spec;
    const float alpha = spec.m_tableAngle * DegToRad;

    // The reference inrun: a clean tuck from the gate, a push-off of 1 m/s.
    float u = 0.0f, v = 1.0f;
    while ( u < spec.m_inrunLength )
    {
        const InrunPointS p = inrunAt( u );
        v += slopeAccel( v, p.m_angle, p.m_curvature, TrackFriction, TuckDragArea, 0.0f ) * PhysicsStep;
        u += v * PhysicsStep;
    }
    m_refSpeed = v;

    // The reference flight: a perfect take-off, the V opened at once, level, no wind, in free air.
    Vector2 pos = { 0.0f, 0.0f };
    Vector2 vel = Vector2{ std::cos( alpha ), -std::sin( alpha ) } * v +
                  Vector2{ std::sin( alpha ), std::cos( alpha ) } * takeoffImpulse( 1.0f );
    float   air = 0.0f;
    m_refPath.clear();
    m_refPath.push_back( pos );
    while ( pos.x < spec.m_hs * 1.6f && pos.y > -spec.m_hs * 1.2f )
    {
        const AeroS aero = flightAero( std::min( air / VOpenTime, 1.0f ), 0.0f, 0.0f );
        air += PhysicsStep;
        vel = vel + flightAccel( vel, Vector2{ 0.0f, 0.0f }, aero ) * PhysicsStep;
        pos = pos + vel * PhysicsStep;
        m_refPath.push_back( pos );
    }

    // The landing profile under the flight: find the x where it must meet the path to be refDistance long.
    m_refDistance = spec.m_k + spec.m_refShare * ( spec.m_hs - spec.m_k );
    auto profileY = [&]( float x, float xLand )
    { return pathY( m_refPath, x ) - clearance( x / xLand, spec.m_tableHeight, spec.m_clearance ); };
    auto arcLength = [&]( float xLand )
    {
        float len = 0.0f, px = 0.0f, py = profileY( 0.0f, xLand );
        for ( float x = XStep; x <= xLand + 1e-4f; x += XStep )
        {
            const float y = profileY( x, xLand );
            len += std::hypot( x - px, y - py );
            px = x;
            py = y;
        }
        return len;
    };
    float lo = 0.3f * m_refDistance, hi = std::min( m_refDistance, m_refPath.back().x - 1.0f );
    for ( int i = 0; i < 50; ++i )
    {
        const float mid = 0.5f * ( lo + hi );
        if ( arcLength( mid ) < m_refDistance )
            lo = mid;
        else
            hi = mid;
    }
    const float xLand = 0.5f * ( lo + hi );

    m_points.clear();
    m_dist.clear();
    m_maxClearance = 0.0f;
    float dist = 0.0f;
    for ( float x = 0.0f; x <= xLand + 1e-4f; x += XStep )
    {
        const Vector2 p = { x, profileY( x, xLand ) };
        if ( !m_points.empty() ) dist += Vector2Distance( p, m_points.back() );
        m_points.push_back( p );
        m_dist.push_back( dist );
        m_maxClearance = std::max( m_maxClearance, pathY( m_refPath, x ) - p.y );
    }

    // After the reference landing: the slope's angle, easing by two degrees to the hill size, the transition, the
    // flat outrun, then a short counter slope - or, where the hill has one, a real counter hill that brakes the
    // jumper on its own, with a little plateau on top.
    const size_t  n = m_points.size();
    const Vector2 d = m_points[n - 1] - m_points[n - 10];
    const float   landAngle = std::atan2( -d.y, d.x );
    const float   easeEnd = std::max( spec.m_hs + 2.0f, dist + 1.0f );
    const float   easeFrom = dist;
    float         theta = landAngle;
    Vector2       p = m_points.back();
    m_transitionEnd = 0.0f;
    m_outrunEnd = 0.0f;
    float counter = 0.0f;
    float riseFrom = 0.0f;
    bool  topped = false;
    for ( int guard = 0; guard < 100000; ++guard )
    {
        if ( dist < easeEnd )
            theta = landAngle - 2.0f * DegToRad * ( dist - easeFrom ) / ( easeEnd - easeFrom );
        else if ( theta > 0.0f && m_transitionEnd == 0.0f )
        {
            theta -= ArcStep / spec.m_r2;
            if ( theta <= 0.0f )
            {
                theta = 0.0f;
                m_transitionEnd = dist;
            }
        }
        else if ( dist < m_transitionEnd + spec.m_outrun )
            theta = 0.0f;
        else if ( spec.m_counterHill > 0.0f )
        {
            if ( m_outrunEnd == 0.0f )
            {
                m_outrunEnd = dist;
                riseFrom = p.y;
            }
            const float risen = p.y - riseFrom;
            if ( risen < spec.m_counterHill - 2.5f && !topped )
                theta = std::max( theta - ArcStep / 55.0f, -17.0f * DegToRad );
            else
            {
                topped = true;
                theta = std::min( theta + ArcStep / 30.0f, 0.0f );
                if ( theta >= 0.0f )
                {
                    counter += ArcStep;
                    if ( counter > 25.0f ) break;
                }
            }
        }
        else
        {
            if ( m_outrunEnd == 0.0f ) m_outrunEnd = dist;
            theta = std::max( theta - ArcStep / 45.0f, -10.0f * DegToRad );
            counter += ArcStep;
            if ( counter > 40.0f ) break;
        }
        p = p + Vector2{ std::cos( theta ), -std::sin( theta ) } * ArcStep;
        dist += ArcStep;
        m_points.push_back( p );
        m_dist.push_back( dist );
    }
}

size_t Hill::segmentAtX( float x ) const
{
    if ( x <= m_points.front().x ) return 0;
    if ( x >= m_points.back().x ) return m_points.size() - 2;
    size_t lo = 0, hi = m_points.size() - 1;
    while ( hi - lo > 1 )
    {
        const size_t mid = ( lo + hi ) / 2;
        if ( m_points[mid].x <= x )
            lo = mid;
        else
            hi = mid;
    }
    return lo;
}

size_t Hill::segmentAtDistance( float d ) const
{
    if ( d <= 0.0f ) return 0;
    if ( d >= m_dist.back() ) return m_dist.size() - 2;
    const auto it = std::upper_bound( m_dist.begin(), m_dist.end(), d );
    return static_cast<size_t>( std::max<std::ptrdiff_t>( 0, ( it - m_dist.begin() ) - 1 ) );
}

float Hill::groundY( float x ) const
{
    if ( x <= 0.0f ) return m_points.front().y;
    const size_t i = segmentAtX( x );
    const float  t = ( x - m_points[i].x ) / std::max( m_points[i + 1].x - m_points[i].x, 1e-6f );
    return lerpf( m_points[i].y, m_points[i + 1].y, clampf( t, 0.0f, 1.0f ) );
}

float Hill::groundAngle( float x ) const
{
    const size_t  i = segmentAtX( std::max( x, 0.0f ) );
    const Vector2 d = m_points[i + 1] - m_points[i];
    return std::atan2( -d.y, d.x );
}

float Hill::distanceAt( float x ) const
{
    if ( x <= 0.0f ) return 0.0f;
    const size_t i = segmentAtX( x );
    const float  t = ( x - m_points[i].x ) / std::max( m_points[i + 1].x - m_points[i].x, 1e-6f );
    return lerpf( m_dist[i], m_dist[i + 1], clampf( t, 0.0f, 1.0f ) );
}

Vector2 Hill::pointAtDistance( float d ) const
{
    const size_t i = segmentAtDistance( d );
    const float  t = ( d - m_dist[i] ) / std::max( m_dist[i + 1] - m_dist[i], 1e-6f );
    return Vector2Lerp( m_points[i], m_points[i + 1], clampf( t, 0.0f, 1.0f ) );
}

float Hill::angleAtDistance( float d ) const
{
    const size_t  i = segmentAtDistance( d );
    const Vector2 v = m_points[i + 1] - m_points[i];
    return std::atan2( -v.y, v.x );
}

float Hill::curvatureAtDistance( float d ) const
{
    return ( angleAtDistance( d - 1.0f ) - angleAtDistance( d + 1.0f ) ) / 2.0f;
}

float Hill::widthAt( float d ) const
{
    if ( d <= 0.0f ) return m_spec.m_widthBase;
    if ( d < m_spec.m_k ) return lerpf( m_spec.m_widthBase, m_spec.m_widthK, d / m_spec.m_k );
    if ( d < m_transitionEnd )
        return lerpf( m_spec.m_widthK, m_spec.m_widthOutrun,
                      smooth01( ( d - m_spec.m_k ) / std::max( m_transitionEnd - m_spec.m_k, 1.0f ) ) );
    return m_spec.m_widthOutrun;
}

}   // namespace coldgold
