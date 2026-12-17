/**
 * @file SkimoCourse.cpp
 * @brief The ski mountaineering sprint's course: the mountain, the line up and down it, the gates, the kicker.
 * @author Rene Weller
 */
#include "SkimoCourse.h"

#include "Lang.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float ZMin = -300.0f;      ///< the profiles begin here (m up the hill)
constexpr float ZMax = 800.0f;       ///< ... and end here
constexpr float TableStep = 0.5f;    ///< their spacing (m)
constexpr float StartZ = -24.0f;     ///< the start line, up the hill
constexpr float KickerLength = 8.0f; ///< the kicker's ramp to its lip (m)
constexpr float KickerLip = 0.85f;   ///< its lip over the snow (m)

/**
 * @brief The slope up the hill between knots, linearly.
 * @param[in] knots  (z, slope) in order
 * @param[in] z      up the hill
 * @return the slope there
 */
float slopeAt( const std::vector<Vector2> &knots, float z )
{
    if ( z <= knots.front().x ) return knots.front().y;
    for ( size_t i = 1; i < knots.size(); ++i )
        if ( z <= knots[i].x )
        {
            const float u = ( z - knots[i - 1].x ) / std::max( knots[i].x - knots[i - 1].x, 1e-4f );
            return lerpf( knots[i - 1].y, knots[i].y, u );
        }
    return knots.back().y;
}

/**
 * @brief A profile's heights: the slope integrated from ZMin, zero at z = 0.
 * @param[in] knots  (z, slope) in order
 * @return heights every TableStep
 */
std::vector<float> integrate( const std::vector<Vector2> &knots )
{
    const int          n = static_cast<int>( ( ZMax - ZMin ) / TableStep ) + 1;
    std::vector<float> h( static_cast<size_t>( n ), 0.0f );
    for ( int i = 1; i < n; ++i )
    {
        const float z = ZMin + i * TableStep;
        h[i] = h[i - 1] + 0.5f * ( slopeAt( knots, z - TableStep ) + slopeAt( knots, z ) ) * TableStep;
    }
    const float zero = h[static_cast<size_t>( -ZMin / TableStep )];
    for ( float &v : h ) v -= zero;
    return h;
}

/**
 * @param[in] fwd  a level direction
 * @return its heading (rad; 0 along +z, positive turning left)
 */
float yawOf( Vector3 fwd )
{
    return std::atan2( fwd.x, fwd.z );
}

}   // namespace

const std::vector<SkimoVenueS> &skimoVenues()
{
    // The first climb, the face and its switchbacks, the bootpack, the ridge: each venue its own mix, all about
    // 75 m of height and a little over three minutes for the best.
    static const std::vector<SkimoVenueS> venues = {
        { "Kreuzjoch", "Stadionkurs im Skigebiet \xC2\xB7 Wintersonne", "Stadium course at a ski resort \xC2\xB7 winter sun", 0, 7,
          0.15f, 30.0f, 0.47f, 78.0f, 30.0f, 0.27f, 15.0f, 50.0f, 0.20f, 8, "almrausch" },
        { "L\xC3\xA4rchenhang", "Nachtsprint unter Flutlicht \xC2\xB7 enge Spitzkehren", "Night sprint under floodlights \xC2\xB7 tight kick turns",
          2, 19, 0.14f, 26.0f, 0.50f, 80.0f, 24.0f, 0.28f, 14.0f, 50.0f, 0.20f, 9, "havrelund" },
        { "Firnkessel", "hochalpin \xC2\xB7 steiler Bootpack \xC2\xB7 Abendsonne", "high alpine \xC2\xB7 steep bootpack \xC2\xB7 evening sun", 1, 31,
          0.15f, 28.0f, 0.46f, 80.0f, 34.0f, 0.27f, 19.0f, 54.0f, 0.20f, 8, "gletschertal" },
        // The venues after the first three (only ever appended: the records are keyed by name), each in its own resort.
        { "Gipfelgrat", "Bootpack \xC3\xBC" "ber den Grat \xC2\xB7 Stufen im Fels \xC2\xB7 wechselhaft", "Bootpack over the ridge \xC2\xB7 steps in the rock \xC2\xB7 changing", 4, 43,
          0.15f, 28.0f, 0.46f, 70.0f, 30.0f, 0.27f, 21.0f, 50.0f, 0.20f, 8, "skalna_hala" },
        { "Langer Atem", "lange Fellanstiege \xC2\xB7 weite Spitzkehren \xC2\xB7 Morgenlicht", "long skin climbs \xC2\xB7 wide kick turns \xC2\xB7 morning light", 7, 47,
          0.12f, 60.0f, 0.40f, 100.0f, 40.0f, 0.24f, 11.0f, 66.0f, 0.16f, 7, "kaamosvaara" },
        { "Steilkante", "steile Abfahrt mit vielen Toren \xC2\xB7 Sonne", "steep descent with many gates \xC2\xB7 sunshine", 0, 53,
          0.16f, 26.0f, 0.48f, 76.0f, 28.0f, 0.30f, 15.0f, 48.0f, 0.22f, 11, "col_pierre_seche" },
        { "N\xC3\xA4" "chtlicher J\xC3\xA4ger", "Rennen mit Stirnlampen \xC2\xB7 Nacht", "race with headlamps \xC2\xB7 night", 2, 59,
          0.15f, 30.0f, 0.47f, 78.0f, 26.0f, 0.28f, 14.0f, 50.0f, 0.20f, 9, "vaarakero" },
        { "Stadtsprint", "kurzer Sprint im Skiort \xC2\xB7 viel Publikum", "short sprint in the resort \xC2\xB7 big crowd", 0, 61,
          0.17f, 24.0f, 0.45f, 60.0f, 22.0f, 0.28f, 12.0f, 40.0f, 0.22f, 6, "eisenbach" },
        { "Sonnenkar", "weites Kar \xC2\xB7 Abendrot \xC2\xB7 steinige Pyren\xC3\xA4" "en", "wide cirque \xC2\xB7 sunset \xC2\xB7 stony Pyrenees", 1, 67,
          0.15f, 34.0f, 0.44f, 84.0f, 36.0f, 0.26f, 16.0f, 54.0f, 0.20f, 8, "estany_blau" },
        { "Eisrinne", "Schneefall \xC2\xB7 steile Spur \xC2\xB7 Zedernwald", "snowfall \xC2\xB7 steep track \xC2\xB7 cedar forest", 3, 71,
          0.14f, 30.0f, 0.50f, 72.0f, 24.0f, 0.30f, 18.0f, 44.0f, 0.22f, 10, "yukigamine" },
        { "Karwand", "Felswand im Hochgebirge \xC2\xB7 Wolkenschatten", "rock wall in the high mountains \xC2\xB7 cloud shadows", 4, 73,
          0.15f, 32.0f, 0.46f, 80.0f, 32.0f, 0.27f, 19.0f, 50.0f, 0.20f, 8, "eagle_ridge" },
        { "Fjellr\xC3\xBC" "cken", "langer R\xC3\xBC" "cken \xC3\xBC" "ber dem Fjord \xC2\xB7 Abendsonne", "long back above the fjord \xC2\xB7 evening sun", 1, 79,
          0.13f, 40.0f, 0.42f, 90.0f, 34.0f, 0.25f, 13.0f, 60.0f, 0.18f, 7, "blaafjell" },
    };
    return venues;
}

const char *SkimoVenueS::note() const
{
    return L( m_note, m_noteEn );
}

SkimoCourse::SkimoCourse( int venue )
{
    m_index = std::clamp( venue, 0, static_cast<int>( skimoVenues().size() ) - 1 );
    m_spec = skimoVenues()[m_index];
    buildMountain();
    buildLine();
}

float SkimoCourse::lookup( const std::vector<float> &table, float z )
{
    const float g = clampf( ( z - ZMin ) / TableStep, 0.0f, static_cast<float>( table.size() ) - 1.001f );
    const int   i = static_cast<int>( g );
    return lerpf( table[i], table[i + 1], g - i );
}

float SkimoCourse::wallMask( float x )
{
    // The wall stands on the left of the face (the switchbacks' side); it fades out over 36 m towards the descent.
    return 1.0f - smooth01( ( x - 4.0f ) / 36.0f );
}

void SkimoCourse::buildMountain()
{
    // Up the hill: the valley falling away behind the stadium, the stadium level, the first climb, the face, the first
    // shelf, the wall (its base slope here, the rest on the left only), the second shelf, the ridge, the top shelf,
    // the mountain rising behind it.
    const SkimoVenueS &v = m_spec;
    const float        zA = 12.0f + v.m_lowLength;
    m_zB = zA + 14.0f + v.m_face;
    // The wall: its height from the ramps in and out, the shelves' bit, and the steep part between them.
    const float wallLen = std::max( 8.0f, ( v.m_wall - 3.3f ) / 0.74f );
    m_zC = m_zB + 16.0f + wallLen;
    m_zD = m_zC + 14.0f + v.m_ridge;
    const std::vector<Vector2> base = { { ZMin, -0.06f },
                                        { -70.0f, -0.06f },
                                        { -40.0f, 0.0f },
                                        { 0.0f, 0.0f },
                                        { 12.0f, v.m_low },
                                        { zA, v.m_low },
                                        { zA + 14.0f, v.m_steep },
                                        { m_zB, v.m_steep },
                                        { m_zB + 6.0f, 0.03f },
                                        { m_zB + 12.0f, 0.03f },
                                        { m_zB + 16.0f, 0.30f },
                                        { m_zC, 0.30f },
                                        { m_zC + 4.0f, 0.03f },
                                        { m_zC + 10.0f, 0.03f },
                                        { m_zC + 14.0f, v.m_ridgeSlope },
                                        { m_zD, v.m_ridgeSlope },
                                        { m_zD + 4.0f, 0.02f },
                                        { m_zD + 16.0f, 0.02f },
                                        { m_zD + 50.0f, 0.55f },
                                        { m_zD + 200.0f, 0.55f },
                                        { m_zD + 260.0f, 0.25f },
                                        { ZMax, 0.25f } };
    const std::vector<Vector2> wall = {
        { ZMin, 0.0f }, { m_zB + 12.0f, 0.0f }, { m_zB + 16.0f, 0.28f }, { m_zC, 0.60f }, { m_zC + 4.0f, 0.0f }, { ZMax, 0.0f } };
    m_base = integrate( base );
    m_wallH = integrate( wall );
}

float SkimoCourse::height( float x, float z ) const
{
    float h = lookup( m_base, z ) + wallMask( x ) * lookup( m_wallH, z );
    // Away from the course the valley's sides rise in rolling hills (the course lies in a bowl).
    const float side = std::fabs( x - 10.0f ) - 78.0f;
    if ( side > 0.0f )
    {
        const float away = smooth01( side / 50.0f );
        h += away * ( 16.0f * ( fbm( x * 0.007f + 3.1f, z * 0.007f ) - 0.45f ) + 0.16f * side );
    }
    return h;
}

Vector3 SkimoCourse::normal( float x, float z ) const
{
    const float e = 0.5f;
    const float hx = height( x + e, z ) - height( x - e, z ), hz = height( x, z + e ) - height( x, z - e );
    return Vector3Normalize( { -hx, 2.0f * e, -hz } );
}

void SkimoCourse::buildLine()
{
    const SkimoVenueS &v = m_spec;
    const float        zA = 12.0f + v.m_lowLength;
    const float        xR = -8.0f, xL = xR - v.m_band;   // the switchbacks swing between these
    std::vector<Vector2> line;                            // the ground plan every half metre
    std::vector<SkimoPartE> parts;
    const float step = spacing();
    auto add = [&]( Vector2 p, SkimoPartE part )
    {
        line.push_back( p );
        parts.push_back( part );
    };
    auto gradient = [&]( Vector2 p )
    {
        const float e = 0.5f;
        return Vector2{ ( height( p.x + e, p.y ) - height( p.x - e, p.y ) ) / ( 2.0f * e ),
                        ( height( p.x, p.y + e ) - height( p.x, p.y - e ) ) / ( 2.0f * e ) };
    };

    // The start straight: up the hill from the line until the face begins to steepen.
    Vector2 p = { xR, StartZ };
    while ( p.y < zA + 3.0f )
    {
        add( p, SkimoPartE::START );
        p.y += step;
    }
    // The switchbacks: traced at a constant grade like a mountain road; at the edges of their band a corner (a kick
    // turn). The heading eases round between the straight and the first leg, and from the last leg onto the shelf.
    m_corners.clear();
    Vector2 dir = { 0.0f, 1.0f };
    float   side = -1.0f;   // the first leg goes towards -x
    while ( p.y < m_zB + 6.0f && line.size() < 20000 )
    {
        add( p, SkimoPartE::SKIN1 );
        const Vector2 g = gradient( p );
        const float   gl = std::sqrt( g.x * g.x + g.y * g.y );
        Vector2       want = { 0.0f, 1.0f };
        if ( gl > v.m_legGrade + 0.01f && p.y < m_zB + 1.0f )
        {
            const Vector2 n = { g.x / gl, g.y / gl };
            Vector2       t = { n.y, -n.x };
            if ( t.x * side < 0.0f ) t = { -t.x, -t.y };
            const float a = v.m_legGrade / gl;
            want = n * a + t * std::sqrt( 1.0f - a * a );
        }
        else if ( gl > 0.01f )
            want = { g.x / gl * 0.3f, std::max( g.y / gl, 0.6f ) };
        want = Vector2Normalize( want );
        dir = Vector2Normalize( Vector2Lerp( dir, want, 0.12f ) );
        p = p + dir * step;
        const bool atEdge = ( side < 0.0f && p.x <= xL ) || ( side > 0.0f && p.x >= xR );
        if ( atEdge && p.y < m_zB - 4.0f )
        {
            // The corner: the next leg goes the other way, the heading turns at once (on the spot, in the kick turn).
            SkimoCornerS c;
            c.m_s = static_cast<float>( line.size() ) * step;
            c.m_yawIn = std::atan2( dir.x, dir.y );
            side = -side;
            const Vector2 n = { g.x / gl, g.y / gl };
            Vector2       t = { n.y, -n.x };
            if ( t.x * side < 0.0f ) t = { -t.x, -t.y };
            const float a = std::min( v.m_legGrade / gl, 1.0f );
            dir = Vector2Normalize( n * a + t * std::sqrt( 1.0f - a * a ) );
            c.m_yawOut = std::atan2( dir.x, dir.y );
            float d = c.m_yawOut - c.m_yawIn;
            d = std::atan2( std::sin( d ), std::cos( d ) );
            c.m_turn = d > 0.0f ? 1 : -1;
            m_corners.push_back( c );
        }
    }
    // The first shelf: straight up the hill (the heading eases round), the first transition.
    auto straightUp = [&]( float toZ, SkimoPartE part )
    {
        while ( p.y < toZ )
        {
            add( p, part );
            dir = Vector2Normalize( Vector2Lerp( dir, { 0.0f, 1.0f }, 0.25f ) );
            p = p + dir * step;
        }
    };
    straightUp( m_zB + 11.5f, SkimoPartE::T1 );
    straightUp( m_zC + 4.5f, SkimoPartE::BOOT );
    straightUp( m_zC + 9.5f, SkimoPartE::T2 );
    // The ridge slants towards the descent's side, so the top lies near where the descent drops away.
    {
        const float   rise = m_zD + 2.0f - p.y;
        const Vector2 slant = Vector2Normalize( { clampf( ( -6.0f - p.x ) / std::max( rise, 1.0f ), -0.6f, 0.6f ), 1.0f } );
        while ( p.y < m_zD + 2.0f )
        {
            add( p, SkimoPartE::SKIN2 );
            dir = Vector2Normalize( Vector2Lerp( dir, slant, 0.08f ) );
            p = p + dir * step;
        }
    }
    straightUp( m_zD + 4.0f, SkimoPartE::SKIN2 );
    // On the top shelf the track turns towards the descent's side: the third transition faces along the descent, so
    // the racers' places side by side in it are their places across the descent's start.
    while ( dir.x < 0.97f && line.size() < 20000 )
    {
        add( p, SkimoPartE::SKIN2 );
        dir = Vector2Normalize( Vector2Lerp( dir, { 1.0f, 0.0f }, 0.09f ) );
        p = p + dir * step;
    }
    dir = { 1.0f, 0.0f };
    for ( int k = 0; k < 8; ++k )
    {
        add( p, SkimoPartE::T3 );
        p = p + dir * step;
    }
    const Vector2 top = p;

    // The descent: a smooth line through points down the right half of the face, a little different at each venue,
    // straight over the kicker, into the stadium.
    Rng                  rng( v.m_seed * 977u + 3u );
    auto                 jitter = [&]( float r ) { return rng.range( -r, r ); };
    const float          xT = top.x, zT = top.y;
    std::vector<Vector2> cp = { { xT - 4.0f, zT },
                                top,
                                { xT + 9.0f, zT + 1.0f },
                                { xT + 22.0f, zT - 4.0f },
                                { 44.0f + jitter( 3.0f ), m_zD - 16.0f },
                                { 54.0f + jitter( 3.0f ), m_zC + 6.0f },
                                { 40.0f + jitter( 3.0f ), m_zB + 8.0f },
                                { 56.0f + jitter( 3.0f ), m_zB - 22.0f },
                                { 40.0f + jitter( 3.0f ), zA + 26.0f },
                                { 51.0f + jitter( 2.0f ), zA + 2.0f },
                                { 44.0f, 34.0f },
                                { 42.0f, 22.0f },
                                { 40.0f, 4.0f },
                                { 36.0f, -14.0f },
                                { 32.0f, -42.0f },
                                { 30.0f, -60.0f } };
    std::vector<Vector2> dense;
    for ( size_t i = 1; i + 2 < cp.size(); ++i )
        for ( int k = 0; k < 40; ++k )
        {
            const float   t = k / 40.0f, t2 = t * t, t3 = t2 * t;
            const Vector2 p0 = cp[i - 1], p1 = cp[i], p2 = cp[i + 1], p3 = cp[i + 2];
            dense.push_back( ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 +
                               ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) *
                             0.5f );
        }
    dense.push_back( cp[cp.size() - 2] );
    // Resampled every half metre from the top; past the finish line (in the stadium) the run-out.
    {
        add( top, SkimoPartE::DESCENT );
        float carry = 0.0f;
        bool  past = false;
        for ( size_t i = 0; i + 1 < dense.size(); ++i )
        {
            const Vector2 a = dense[i], b = dense[i + 1];
            const float   d = Vector2Distance( a, b );
            float         u = step - carry;
            while ( u <= d )
            {
                const Vector2 q = Vector2Lerp( a, b, u / d );
                past = past || q.y <= -14.0f;
                add( q, past ? SkimoPartE::RUNOUT : SkimoPartE::DESCENT );
                u += step;
            }
            carry = d - ( u - step );
        }
    }

    // Every point: its height, heading and grade; where the parts begin.
    const size_t n = line.size();
    m_pts.assign( n, {} );
    for ( size_t i = 0; i < n; ++i )
    {
        m_pts[i].m_pos = { line[i].x, height( line[i].x, line[i].y ), line[i].y };
        m_pts[i].m_part = parts[i];
    }
    for ( size_t i = 0; i < n; ++i )
    {
        const size_t a = i > 0 ? i - 1 : i, b = i + 1 < n ? i + 1 : i;
        Vector3      f = m_pts[b].m_pos - m_pts[a].m_pos;
        // At a corner the heading is the leg's going on (the kick turn turns the racer there).
        if ( i + 1 < n && i > 0 )
        {
            const Vector3 f1 = m_pts[i + 1].m_pos - m_pts[i].m_pos, f0 = m_pts[i].m_pos - m_pts[i - 1].m_pos;
            if ( f0.x * f1.x + f0.z * f1.z < 0.6f * step * step ) f = f1;
        }
        const float run = std::sqrt( f.x * f.x + f.z * f.z );
        m_pts[i].m_grade = f.y / std::max( run, 0.05f );
        f.y = 0.0f;
        m_pts[i].m_fwd = Vector3Normalize( f );
    }
    for ( float &b : m_begin ) b = -1.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const int k = static_cast<int>( m_pts[i].m_part );
        if ( m_begin[k] < 0.0f ) m_begin[k] = static_cast<float>( i ) * step;
    }
    m_length = static_cast<float>( n - 1 ) * step;
    m_finish = begins( SkimoPartE::RUNOUT );
    m_stop[0] = begins( SkimoPartE::T1 ) + 3.0f;
    m_stop[1] = begins( SkimoPartE::T2 ) + 2.5f;
    m_stop[2] = begins( SkimoPartE::DESCENT );
    m_vertical = at( m_stop[2] ).m_pos.y - at( 0.0f ).m_pos.y;
    m_bootHeight = at( m_stop[1] ).m_pos.y - at( m_stop[0] ).m_pos.y;

    // The bootpack's steps: one wherever the line has risen another step's height on its steep part.
    m_steps.clear();
    {
        const float s0 = begins( SkimoPartE::BOOT ), s1 = begins( SkimoPartE::T2 );
        float       last = at( s0 ).m_pos.y;
        for ( float s = s0; s < s1; s += 0.05f )
        {
            const SkimoPointS q = at( s );
            if ( q.m_grade < 0.25f )
            {
                last = q.m_pos.y;
                continue;
            }
            if ( q.m_pos.y - last >= stepRise() )
            {
                m_steps.push_back( s );
                last = q.m_pos.y;
            }
        }
    }

    // The kicker: on the straight above the stadium.
    m_kicker = m_finish;
    for ( float s = begins( SkimoPartE::DESCENT ); s < m_finish; s += step )
        if ( at( s ).m_pos.z < 24.0f )
        {
            m_kicker = s;
            break;
        }

    // The gates: spread down the descent between the top and the kicker, set in turn to either side of the line (the
    // first towards the inside of the first bend), so the racer swings from one to the next.
    m_gates.clear();
    const float g0 = begins( SkimoPartE::DESCENT ) + 30.0f, g1 = m_kicker - 20.0f;
    float       first = 1.0f;
    {
        const Vector3 fa = at( g0 - 6.0f ).m_fwd, fb = at( g0 + 6.0f ).m_fwd;
        first = fa.z * fb.x - fa.x * fb.z >= 0.0f ? 1.0f : -1.0f;   // > 0: the line bends to the left
    }
    for ( int k = 0; k < v.m_gates; ++k )
    {
        SkimoGateS g;
        g.m_s = g0 + ( g1 - g0 ) * static_cast<float>( k ) / static_cast<float>( std::max( 1, v.m_gates - 1 ) );
        g.m_off = ( k % 2 == 0 ? first : -first ) * 3.0f;
        g.m_red = k % 2 == 0;
        m_gates.push_back( g );
    }
}

float SkimoCourse::ends( SkimoPartE p ) const
{
    const int k = static_cast<int>( p );
    return k + 1 < 9 ? m_begin[k + 1] : m_length;
}

SkimoPartE SkimoCourse::part( float s ) const
{
    const int i = std::clamp( static_cast<int>( s / spacing() ), 0, static_cast<int>( m_pts.size() ) - 1 );
    return m_pts[i].m_part;
}

SkimoPointS SkimoCourse::at( float s ) const
{
    const float g = clampf( s / spacing(), 0.0f, static_cast<float>( m_pts.size() ) - 1.001f );
    const int   i = static_cast<int>( g );
    const float u = g - i;
    const SkimoPointS &p = m_pts[i], &q = m_pts[i + 1];
    SkimoPointS        r;
    r.m_pos = Vector3Lerp( p.m_pos, q.m_pos, u );
    // At a kick turn's corner the heading jumps: no blend across it.
    r.m_fwd = Vector3DotProduct( p.m_fwd, q.m_fwd ) < 0.7f ? ( u < 0.5f ? p.m_fwd : q.m_fwd )
                                                           : Vector3Normalize( Vector3Lerp( p.m_fwd, q.m_fwd, u ) );
    r.m_grade = lerpf( p.m_grade, q.m_grade, u );
    r.m_part = u < 0.5f ? p.m_part : q.m_part;
    return r;
}

Vector3 SkimoCourse::left( float s ) const
{
    const Vector3 f = at( s ).m_fwd;
    return { f.z, 0.0f, -f.x };
}

float SkimoCourse::kickerLength()
{
    return KickerLength;
}

float SkimoCourse::kickerRise( float d )
{
    // A ramp curving up (its lip a little upward against the slope below), a short steep back to the snow.
    if ( d <= 0.0f ) return 0.0f;
    if ( d <= KickerLength )
    {
        const float u = d / KickerLength;
        return KickerLip * u * u;
    }
    if ( d <= KickerLength + 1.6f ) return KickerLip * ( 1.0f - ( d - KickerLength ) / 1.6f );
    return 0.0f;
}

Vector3 SkimoCourse::place( float s, float off ) const
{
    const SkimoPointS p = at( s );
    const Vector3     l = { p.m_fwd.z, 0.0f, -p.m_fwd.x };
    Vector3           q = p.m_pos + l * off;
    q.y = height( q.x, q.z );
    if ( s >= m_kicker - 1.0f && s < m_kicker + KickerLength + 2.0f && std::fabs( off ) < kickerHalf() + 0.5f )
        q.y += kickerRise( s - m_kicker ) * ( 1.0f - smooth01( ( std::fabs( off ) - kickerHalf() ) / 0.5f ) );
    return q;
}

int SkimoCourse::lanes( float s ) const
{
    switch ( part( s ) )
    {
    case SkimoPartE::START: return s < 28.0f ? 6 : s < begins( SkimoPartE::SKIN1 ) - 6.0f ? 2 : 1;
    case SkimoPartE::SKIN1: return 1;
    case SkimoPartE::T1:
    case SkimoPartE::T2:
    case SkimoPartE::T3:
    case SkimoPartE::DESCENT:
    case SkimoPartE::RUNOUT: return 6;
    case SkimoPartE::BOOT:
    case SkimoPartE::SKIN2: return 2;
    }
    return 1;
}

float SkimoCourse::laneOffset( int lane, float s ) const
{
    const int n = lanes( s );
    if ( n <= 1 ) return 0.0f;
    const float gap = n == 6 ? 1.6f : part( s ) == SkimoPartE::BOOT ? 1.1f : 1.4f;
    return ( std::clamp( lane, 0, n - 1 ) - ( n - 1 ) * 0.5f ) * gap;
}

float SkimoCourse::halfWidth( float s ) const
{
    const float d = s - begins( SkimoPartE::DESCENT );
    if ( d < 30.0f ) return lerpf( 4.5f, 7.0f, smooth01( d / 30.0f ) );
    if ( s > m_finish - 30.0f ) return lerpf( 7.0f, 10.0f, smooth01( ( s - m_finish + 30.0f ) / 30.0f ) );
    return 7.0f;
}

float SkimoCourse::stepAt( int k ) const
{
    if ( m_steps.empty() ) return begins( SkimoPartE::BOOT );
    return m_steps[static_cast<size_t>( std::clamp( k, 0, static_cast<int>( m_steps.size() ) - 1 ) )];
}

}   // namespace coldgold
