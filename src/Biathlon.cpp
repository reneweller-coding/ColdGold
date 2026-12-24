/**
 * @file Biathlon.cpp
 * @brief Biathlon: the course, the athlete on the skis and at the range, the scope, the race.
 * @author Rene Weller
 */
#include "Biathlon.h"

#include "Broadcast.h"
#include "Career.h"
#include "Commentary.h"
#include "Cue.h"
#include "LoadTimes.h"

#include "Achievements.h"
#include "Boards.h"

#include "Downhill.h"
#include "JumpVenue.h"
#include "Lang.h"
#include "ResultBoard.h"
#include "Steam.h"
#include "Physics.h"
#include "Props.h"
#include "Rumble.h"
#include "SuitDecal.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 120.0f;    ///< physics step (s)
constexpr float Mass = 78.0f;            ///< the athlete with skis and rifle (kg)
constexpr float PowerMax = 450.0f;       ///< flat out (W)
constexpr float SkiFriction = 0.03f;     ///< skating skis on groomed snow
constexpr float AirCdA = 0.45f;          ///< drag area upright (m^2)
constexpr float FallSeconds = 3.6f;      ///< a fall in a bend: down, sliding, up again and on (s)
constexpr float StepTurnBrake = 1.8f;    ///< upright through a bend too sharp for the tuck: the step turns brake so (m/s^2)
constexpr float TuckCdA = 0.24f;         ///< ... in the tuck
constexpr float AirRho = 1.15f;          ///< air density (kg/m^3)
bool            g_humanSki = false;      ///< the skiing is the player's (a career's stamina counts only for him)
constexpr int   Laps = 3;                ///< laps of the race
constexpr float LoopLength = 75.0f;      ///< one penalty loop (m)
constexpr float LapLength = 750.0f;      ///< one lap (m)
constexpr float MissCost = 13.5f;        ///< seconds a penalty loop costs the field
constexpr float ProneReady = 2.6f;       ///< seconds from the mat to the rifle at the cheek, lying down
constexpr float StandReady = 1.6f;       ///< ... standing
constexpr float ProneUp = 1.6f;          ///< seconds getting up after a prone stage
constexpr float StandUp = 1.1f;          ///< ... after a standing one
constexpr float MatTop = 0.04f;          ///< the shooting mat's top over the snow (m)

}   // namespace

const char *BiathlonVenueS::note() const
{
    return L( m_note, m_noteEn );
}

Biathlon::Biathlon( int venue )
{
    m_index = std::clamp( venue, 0, static_cast<int>( biathlonVenues().size() ) - 1 );
    m_spec = biathlonVenues()[m_index];
    buildCourse();
    reset();
}

Biathlon::Biathlon( const BiathlonVenueS &spec )
{
    m_spec = spec;
    buildCourse();
    reset();
}

void Biathlon::buildCourse()
{
    // The control points: the stadium straight along +x through the origin (the line), then the lap through the
    // forest; a closed Catmull-Rom curve through them, scaled to the lap's length and sampled every metre.
    Rng                  rng( m_spec.m_seed * 7919u + 13u );
    std::vector<Vector2> cp = { { -90, 0 }, { -45, 0 }, { 0, 0 }, { 45, 0 }, { 90, 0 } };
    const std::vector<Vector2> shape = biathlonOutline( m_spec.m_shape );
    const float                 wobble = m_spec.m_wobble;
    for ( const Vector2 &p : shape ) cp.push_back( { p.x + rng.range( -wobble, wobble ), p.y + rng.range( -wobble, wobble ) } );
    auto curve = [&]( float scale )
    {
        std::vector<Vector2> pts;
        const int            n = static_cast<int>( cp.size() );
        for ( int i = 0; i < n; ++i )
        {
            const Vector2 p0 = cp[( i + n - 1 ) % n] * scale, p1 = cp[i] * scale, p2 = cp[( i + 1 ) % n] * scale,
                          p3 = cp[( i + 2 ) % n] * scale;
            for ( int k = 0; k < 60; ++k )
            {
                const float t = k / 60.0f, t2 = t * t, t3 = t2 * t;
                pts.push_back( ( p1 * 2.0f + ( p2 - p0 ) * t + ( p0 * 2.0f - p1 * 5.0f + p2 * 4.0f - p3 ) * t2 +
                                 ( p1 * 3.0f - p0 - p2 * 3.0f + p3 ) * t3 ) *
                               0.5f );
            }
        }
        return pts;
    };
    auto length = []( const std::vector<Vector2> &pts )
    {
        float l = 0.0f;
        for ( size_t i = 0; i < pts.size(); ++i ) l += Vector2Distance( pts[i], pts[( i + 1 ) % pts.size()] );
        return l;
    };
    // The whole course is scaled to the lap's length; the stadium is built round the straight as it comes out.
    const float          raw = length( curve( 1.0f ) );
    const float          lapLen = m_spec.m_lapLen > 100.0f ? m_spec.m_lapLen : LapLength;
    std::vector<Vector2> pts = curve( lapLen / raw );
    m_half = 90.0f * lapLen / raw;
    // Every metre, starting at the line (the point nearest the origin), on the straight heading +x.
    size_t start = 0;
    for ( size_t i = 0; i < pts.size(); ++i )
        if ( Vector2Length( pts[i] ) < Vector2Length( pts[start] ) ) start = i;
    std::rotate( pts.begin(), pts.begin() + static_cast<long>( start ), pts.end() );
    std::vector<Vector2> metre;
    {
        float carry = 0.0f;
        metre.push_back( pts[0] );
        for ( size_t i = 0; i < pts.size(); ++i )
        {
            const Vector2 a = pts[i], b = pts[( i + 1 ) % pts.size()];
            const float   d = Vector2Distance( a, b );
            float         u = 1.0f - carry;
            while ( u <= d )
            {
                metre.push_back( Vector2Lerp( a, b, u / d ) );
                u += 1.0f;
            }
            carry = d - ( u - 1.0f );
        }
        if ( Vector2Distance( metre.back(), metre.front() ) < 0.5f ) metre.pop_back();
    }
    m_lapLength = static_cast<float>( metre.size() );
    // Heights: rolling climbs and descents around the lap; level wherever it runs through the stadium, rising out of
    // it over a long way.
    const float L = m_lapLength;
    const float ph[3] = { rng.range( 0.0f, 6.28f ), rng.range( 0.0f, 6.28f ), rng.range( 0.0f, 6.28f ) };
    m_lap.assign( metre.size(), {} );
    for ( size_t i = 0; i < metre.size(); ++i )
    {
        const float s = static_cast<float>( i );
        const float w = smooth01( ( outsideStadium( metre[i].x, metre[i].y ) - 5.0f ) / 110.0f );
        const float u = 2.0f * Pi * s / L;
        const float y = m_spec.m_hills * w *
                        ( 0.55f * std::sin( u + ph[0] ) + 0.30f * std::sin( 2.0f * u + ph[1] ) + 0.15f * std::sin( 3.0f * u + ph[2] ) );
        m_lap[i].m_pos = { metre[i].x, y, metre[i].y };
    }
    for ( size_t i = 0; i < m_lap.size(); ++i )
    {
        const PointS &a = m_lap[( i + m_lap.size() - 1 ) % m_lap.size()], &b = m_lap[( i + 1 ) % m_lap.size()];
        Vector3       f = b.m_pos - a.m_pos;
        const float   run = std::sqrt( f.x * f.x + f.z * f.z );
        m_lap[i].m_grade = f.y / std::max( run, 0.1f );
        f.y = 0.0f;
        m_lap[i].m_fwd = Vector3Normalize( f );
    }
    m_rangeAt = L - 60.0f;
    m_rejoinAt = L - 18.0f;
    m_groundY = 0.0f;
    // The range beside the straight: the player's mat 30 m off it, his plate 50 m further.
    m_mat = { -24.0f, 0.0f, 30.0f };
    m_plates = { -24.0f, 0.85f, 80.0f };
    // The penalty loop: an oval of 75 m between the straight and the mats.
    m_loop.clear();
    const float a = 15.2f, b = 7.0f;
    const Vector2 centre = { -8.0f, 14.0f };
    std::vector<Vector2> oval;
    for ( int k = 0; k < 720; ++k )
    {
        const float t = 2.0f * Pi * k / 720.0f + Pi * 0.5f;   // from the side nearest the mats
        oval.push_back( { centre.x + a * std::cos( t ), centre.y + b * std::sin( t ) } );
    }
    float acc = 0.0f, next = 0.0f;
    for ( size_t k = 0; k < oval.size() && m_loop.size() < 75; ++k )
    {
        const Vector2 p = oval[k], q = oval[( k + 1 ) % oval.size()];
        const float   d = Vector2Distance( p, q );
        while ( next <= acc + d && m_loop.size() < 75 )
        {
            const Vector2 at = Vector2Lerp( p, q, ( next - acc ) / d );
            PointS        pt;
            pt.m_pos = { at.x, 0.0f, at.y };
            pt.m_fwd = Vector3Normalize( Vector3{ q.x - p.x, 0.0f, q.y - p.y } );
            m_loop.push_back( pt );
            next += 1.0f;
        }
        acc += d;
    }
}

Biathlon::PointS Biathlon::at( float s ) const
{
    const float L = m_lapLength;
    s = std::fmod( std::fmod( s, L ) + L, L );
    const int     i = static_cast<int>( s );
    const float   u = s - i;
    const PointS &p = m_lap[i % m_lap.size()], &q = m_lap[( i + 1 ) % m_lap.size()];
    PointS        r;
    r.m_pos = Vector3Lerp( p.m_pos, q.m_pos, u );
    r.m_fwd = Vector3Normalize( Vector3Lerp( p.m_fwd, q.m_fwd, u ) );
    r.m_grade = lerpf( p.m_grade, q.m_grade, u );
    return r;
}

Biathlon::PointS Biathlon::atLoop( float s ) const
{
    const float L = static_cast<float>( m_loop.size() );
    s = std::fmod( std::fmod( s, L ) + L, L );
    const int     i = static_cast<int>( s );
    const float   u = s - i;
    const PointS &p = m_loop[i % m_loop.size()], &q = m_loop[( i + 1 ) % m_loop.size()];
    PointS        r;
    r.m_pos = Vector3Lerp( p.m_pos, q.m_pos, u );
    r.m_fwd = Vector3Normalize( Vector3Lerp( p.m_fwd, q.m_fwd, u ) );
    return r;
}

float Biathlon::curveAt( float s, bool loop ) const
{
    const PointS a = loop ? atLoop( s - 3.0f ) : at( s - 3.0f ), b = loop ? atLoop( s + 3.0f ) : at( s + 3.0f );
    float        d = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
    d = std::atan2( std::sin( d ), std::cos( d ) );
    return d / 6.0f;
}

float Biathlon::bendGrip() const
{
    // The skis have no edges to speak of: in the tuck a bend holds about 0.4 g (more for the beginner, less for the pro).
    return m_difficulty == 0 ? 4.6f : m_difficulty == 1 ? 3.8f : 3.5f;
}

bool Biathlon::hotAhead( float seconds ) const
{
    const float grip = bendGrip() * 0.92f, reach = m_v * seconds;
    for ( float d = 0.0f; d <= reach; d += 2.0f )
        if ( at( m_s + d ).m_grade < 0.0f && m_v * m_v * std::fabs( curveAt( m_s + d ) ) > grip ) return true;
    return false;
}

float Biathlon::beat() const
{
    const float grade = at( m_s ).m_grade;
    return clampf( 0.74f - 0.03f * ( m_v - 6.0f ) - 1.4f * std::max( grade, 0.0f ), 0.48f, 0.9f );
}

void Biathlon::stroke( int side )
{
    // On the beat a full push; too early it is wasted (and the heart races); late the glide has run out; the same
    // ski twice is a stumble.
    const float t = m_sinceStroke, T = beat();
    float       q = 1.0f;
    if ( t < T - m_window )
    {
        q = 0.15f + 0.35f * clampf( t / ( T - m_window ), 0.0f, 1.0f );
        m_pulse += 1.5f;
    }
    else if ( t > T + m_window )
        q = clampf( 1.0f - ( t - T - m_window ) / 0.6f, 0.35f, 1.0f );
    m_timing = t < T - m_window ? -1 : t > T + m_window ? 1 : 0;
    m_cueStroke = cueJudge( T - t, { m_window, m_window + 0.12f, 0.0f, 0.0f } );
    if ( side == m_side )
    {
        q *= 0.3f;
        m_timing = 2;
        m_cueStroke = CueVerdictE::WRONG_SIDE;
    }
    m_flow = q > 0.9f ? std::min( 1.0f, m_flow + 0.12f ) : std::max( 0.0f, m_flow - 0.3f );
    ++m_strokes;
    const float energy = 240.0f * q * ( m_sour ? 0.55f : 1.0f ) * ( 1.0f + 0.08f * m_flow );
    m_push += energy / ( 0.15f * std::max( m_v, 1.2f ) );
    m_power += energy * 1.2f;
    m_quality = q;
    m_side = side;
    m_sinceStroke = 0.0f;
    m_strokeFlash = 0.0f;
}

void Biathlon::ski( bool tuck, float grade, float dt )
{
    // The push's force fades in a sixth of a second; gravity along the slope, the skis' friction and the air go on.
    const float fg = -Mass * Gravity * grade / std::sqrt( 1.0f + grade * grade );
    const float ff = SkiFriction * ( g_humanSki ? careerBoost().m_glide : 1.0f ) * Mass * Gravity;   // a career's wax under the player's skis
    const float fd = 0.5f * AirRho * ( tuck ? TuckCdA : AirCdA ) * m_v * m_v;
    m_v = std::max( 0.0f, m_v + ( m_push + fg - ff - fd ) / Mass * dt );
    m_push *= std::exp( -dt / 0.15f );
    m_sinceStroke += dt;
    // The heart follows the work of the last seconds (more on the climbs); far over the limit the legs go sour.
    m_power -= m_power * 1.2f * dt;
    m_effort = clampf( m_power / PowerMax, 0.0f, 1.2f );
    const float target = tuck ? 92.0f : 64.0f + 125.0f * std::pow( clampf( m_effort, 0.0f, 1.1f ), 1.15f ) + std::max( grade, 0.0f ) * 60.0f;
    m_pulse += ( target - m_pulse ) * ( target > m_pulse ? 0.11f : 0.07f ) * dt;
    if ( m_pulse > 188.0f + ( g_humanSki ? careerBoost().m_pulseLimit : 0.0f ) ) m_sour = true;
    if ( m_sour && m_pulse < 170.0f ) m_sour = false;
    m_maxPulse = std::max( m_maxPulse, m_pulse );
}

void Biathlon::autoSki( bool &push, int &side, bool &tuck ) const
{
    const float grade = at( m_s + 6.0f ).m_grade;
    tuck = grade < -0.045f && m_v > 7.0f && !hotAhead( 1.2f );   // upright into a sharp downhill bend
    float when = beat();
    if ( m_pulse > 180.0f ) when += 0.15f;
    if ( m_sour ) when += 0.3f;
    if ( m_lapNo < m_shootLaps && m_s > m_rangeAt - 160.0f && grade < 0.05f ) when += 0.12f;   // calmer before the range
    push = !tuck && m_sinceStroke >= when;
    side = m_side == 1 ? -1 : 1;
}

float Biathlon::toGo() const
{
    if ( m_lapNo < m_shootLaps ) return std::max( 0.0f, m_rangeAt - m_s );
    return std::max( 0.0f, m_lapLength - m_s );
}

namespace
{

constexpr float RangeSeconds = 15.2f;   ///< what a clean stage at the range takes from the rifle at the cheek to the fifth shot (s)

}   // namespace

BiathlonRunS Biathlon::simulate( int venue, bool geometry, bool nordic, const BiathlonVenueS *own, bool relayLeg )
{
    Biathlon     b = own ? Biathlon( *own ) : Biathlon( venue );
    BiathlonRunS r;
    r.m_lap = b.m_lapLength;
    if ( nordic ) b.m_shootLaps = 0;
    if ( relayLeg )
    {
        b.m_laps = 2;
        b.m_shootLaps = 2;
    }
    if ( geometry )
    {
        // The snow must stay under the groomed track (across its whole width), the bends must be skiable, the lap
        // must not run through the banners along the straight.
        b.buildTerrain();
        r.m_snowAbove = -1.0f;
        r.m_minRadius = 1e9f;
        r.m_crossing = 1e9f;
        const size_t n = b.m_lap.size();
        for ( size_t i = 0; i < n; ++i )
        {
            const PointS &p = b.m_lap[i];
            const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
            const bool    straight = std::fabs( p.m_pos.x ) < b.m_half && std::fabs( p.m_pos.z ) < 3.0f;
            const float   hw = straight ? 7.0f : 4.0f;
            for ( float off = -hw; off <= hw; off += 0.5f )
            {
                const Vector3 q = p.m_pos + l * off;
                r.m_snowAbove = std::max( r.m_snowAbove, b.ground( q.x, q.z ) - ( p.m_pos.y + 0.02f ) );
            }
            const Vector3 a = b.m_lap[( i + n - 4 ) % n].m_pos, c = b.m_lap[( i + 4 ) % n].m_pos;
            const float   A = Vector2Distance( { p.m_pos.x, p.m_pos.z }, { c.x, c.z } ), B = Vector2Distance( { a.x, a.z }, { c.x, c.z } ),
                        C = Vector2Distance( { a.x, a.z }, { p.m_pos.x, p.m_pos.z } );
            const float cross = std::fabs( ( p.m_pos.x - a.x ) * ( c.z - a.z ) - ( p.m_pos.z - a.z ) * ( c.x - a.x ) );
            if ( cross > 1e-4f ) r.m_minRadius = std::min( r.m_minRadius, A * B * C / ( 2.0f * cross ) );
            // The banners: z = +-8.2 for |x| < the straight's half.
            if ( !straight && std::fabs( p.m_pos.x ) < b.m_half + 2.0f )
                r.m_crossing = std::min( r.m_crossing, std::min( std::fabs( p.m_pos.z - 8.2f ), std::fabs( p.m_pos.z + 8.2f ) ) );
        }
        for ( const PointS &p : b.m_loop ) r.m_snowAbove = std::max( r.m_snowAbove, b.ground( p.m_pos.x, p.m_pos.z ) - 0.02f );
    }
    for ( size_t i = 0; i < b.m_lap.size(); ++i )
    {
        r.m_maxGrade = std::max( r.m_maxGrade, std::fabs( b.m_lap[i].m_grade ) );
        const float dy = b.m_lap[( i + 1 ) % b.m_lap.size()].m_pos.y - b.m_lap[i].m_pos.y;
        if ( dy > 0.0f ) r.m_climb += dy;
    }
    // The computer athlete's race: the laps at its pace, the range at the times a clean shooting takes there.
    float time = 0.0f, ski = 0.0f, dist = 0.0f;
    bool  hot = false;
    b.m_v = 3.0f;
    for ( b.m_lapNo = 0; b.m_lapNo < b.m_laps; ++b.m_lapNo )
    {
        // The Nordic combined skips the range: whole laps.
        const bool  range = b.m_lapNo < b.m_shootLaps;
        const float end = range ? b.m_rangeAt : b.m_lapLength;
        for ( b.m_s = b.m_lapNo == 0 ? 0.0f : b.m_rejoinAt - b.m_lapLength; b.m_s < end && ski < 2000.0f; )
        {
            bool push = false, tuck = false;
            int  side = 1;
            b.autoSki( push, side, tuck );
            if ( push ) b.stroke( side );
            // The downhill bends: how hard the tuck is pushed out (the first lap counts the hot ones).
            const float lat = b.m_v * b.m_v * std::fabs( b.curveAt( b.m_s ) );
            if ( b.at( b.m_s ).m_grade < 0.0f )
            {
                r.m_bendLat = std::max( r.m_bendLat, lat );
                if ( lat > 3.0f && !hot && b.m_lapNo == 0 ) ++r.m_hotBends;
                hot = lat > 3.0f;
            }
            b.ski( tuck, b.at( b.m_s ).m_grade, Step );
            if ( lat > b.bendGrip() && b.at( b.m_s ).m_grade < 0.0f ) b.m_v = std::max( 0.0f, b.m_v - StepTurnBrake * Step );
            b.m_s += b.m_v * Step;
            dist += b.m_v * Step;
            ski += Step;
        }
        if ( range )
        {
            // Onto the mat (slowing to 3 m/s, stopping), down, five shots, up again, back onto the track; the pulse
            // calms meanwhile.
            const float in = Vector3Distance( b.at( b.m_rangeAt ).m_pos, b.m_mat );
            const float out = Vector3Distance( b.m_mat, b.at( b.m_rejoinAt ).m_pos );
            const float down = b.m_lapNo == 0 ? ProneReady + ProneUp : StandReady + StandUp;
            time += in / 4.5f + RangeSeconds + ( relayLeg ? 1.5f : 0.0f ) + down + out / 5.0f;
            b.m_pulse = std::max( 105.0f, b.m_pulse - 45.0f );
            b.m_v = 4.0f;
        }
    }
    if ( relayLeg ) time += ( b.m_lapLength - b.m_rejoinAt ) / 6.0f;
    r.m_ski = ski;
    r.m_time = time + ski;
    r.m_maxPulse = b.m_maxPulse;
    r.m_meanSpeed = dist / std::max( ski, 1.0f );
    r.m_finished = ski < 2000.0f;
    return r;
}

BiathlonRunS Biathlon::simulateHuman( const BiathlonVenueS &venue, const BiathlonHumanS &human )
{
    Biathlon b( venue );
    b.m_nordic = !human.m_range;
    if ( !human.m_range ) b.m_shootLaps = 0;
    b.m_window = human.m_difficulty == 0 ? 0.2f : human.m_difficulty == 1 ? 0.14f : 0.1f;
    BiathlonRunS r;
    r.m_lap = b.m_lapLength;
    Rng   rng( human.m_seed * 2654435761u + 17u );
    Rng   rngShot( human.m_seed * 40503u + 5u );
    float time = 0.0f;
    float err = rng.range( -human.m_error, human.m_error );
    int   side = 1;
    b.m_v = 3.0f;
    g_humanSki = true;
    float penalty = 0.0f;   // the penalty loops and the range, which the clock of the skiing does not hold
    for ( b.m_lapNo = 0; b.m_lapNo < Laps; ++b.m_lapNo )
    {
        const bool  range = b.m_lapNo < b.m_shootLaps;
        const float end = range ? b.m_rangeAt : b.m_lapLength;
        for ( b.m_s = b.m_lapNo == 0 || !human.m_range ? 0.0f : b.m_rejoinAt - b.m_lapLength; b.m_s < end && time < 2000.0f; )
        {
            if ( !human.m_idle )
            {
                float when = std::max( 0.1f, b.beat() + err );
                if ( b.m_pulse > 180.0f ) when += 0.15f;   // the pulse shown in red: a little calmer
                if ( b.m_sour ) when += 0.3f;
                if ( b.m_sinceStroke >= when )
                {
                    // Left, right, left ... (with the help the game takes the side whichever way the stick went).
                    side = b.m_side == 1 ? -1 : 1;
                    b.stroke( side );
                    ++r.m_strokes;
                    r.m_onBeat += b.m_timing == 0 ? 1 : 0;
                    err = rng.range( -human.m_error, human.m_error );
                }
            }
            b.ski( false, b.at( b.m_s ).m_grade, Step );
            b.m_s += b.m_v * Step;
            time += Step;
            if ( b.m_sour ) r.m_sourTime += Step;
        }
        if ( !range || time >= 2000.0f ) continue;
        // The range: arrive, get down, aim (the beginner's crosshair is lined up by the game, the normal one nearly), hold
        // the breath when the ring appears, fire as it closes, 0.12 s off; get up, away; a penalty loop for every miss.
        const float in = Vector3Distance( b.at( b.m_rangeAt ).m_pos, b.m_mat );
        const float out = Vector3Distance( b.m_mat, b.at( b.m_rejoinAt ).m_pos );
        const int   stage = b.m_lapNo;
        const float ready = stage == 0 ? ProneReady : StandReady;
        float       pulse = b.m_pulse;
        const float arrive = in / 4.5f;
        for ( float t = 0.0f; t < arrive; t += 1.0f / 60.0f ) pulse += ( 150.0f - pulse ) * 0.03f / 60.0f;
        RangeS rg;
        rg.begin( stage, human.m_difficulty >= 2 ? AimModeE::FREE : human.m_difficulty == 0 ? AimModeE::LINED_UP : AimModeE::NUDGED,
                  human.m_difficulty == 0, 5, rngShot );
        rg.m_wait = ready + 0.15f;
        float shotErr = rngShot.range( -human.m_error, human.m_error );
        float held = 0.0f;
        float t = 0.0f;
        const CueWindowS cw = cueWindow( human.m_difficulty );
        for ( ; t < 90.0f; t += 1.0f / 60.0f )
        {
            pulse += ( 96.0f - pulse ) * 0.075f / 60.0f;
            const bool  up = t >= ready - 0.1f;
            const float until = rg.until();
            RangeInputS ri;
            ri.m_hold = human.m_holds && until < 1.0f;
            ri.m_fire = until <= shotErr && until > shotErr - 0.3f;
            const float untilBefore = until;
            if ( rg.step( 1.0f / 60.0f, ri, pulse, up, rngShot ) )
            {
                ++r.m_shots;
                r.m_shotsOnRing += std::fabs( untilBefore ) <= cw.m_good ? 1 : 0;
                shotErr = rngShot.range( -human.m_error, human.m_error );
            }
            held = rg.m_breath;
            if ( rg.over() && rg.m_wait < -0.6f ) break;
        }
        ( void )held;
        const int hits = rg.hits();
        r.m_hits += hits;
        const float down = stage == 0 ? ProneUp : StandUp;
        const float away = arrive + t + down + out / 5.0f;
        r.m_rangeTime += away;
        penalty += away + static_cast<float>( 5 - hits ) * MissCost;
        b.m_pulse = std::max( 105.0f, pulse );
        b.m_v = 4.0f;
        b.m_power = 0.0f;
        b.m_push = 0.0f;
    }
    g_humanSki = false;
    r.m_ski = time;
    r.m_time = time + penalty;
    r.m_maxPulse = b.m_maxPulse;
    r.m_meanSpeed = 3.0f * b.m_lapLength / std::max( time, 1.0f );
    r.m_finished = time < 2000.0f;
    return r;
}

float Biathlon::biathlonReference( const BiathlonVenueS &venue, int difficulty )
{
    // Three skiers' luck, the mean time without the penalty loops; the field's middle as Race::start() lays it out.
    float sum = 0.0f;
    for ( unsigned k = 0; k < 3; ++k )
    {
        BiathlonHumanS h;
        h.m_difficulty = std::min( difficulty, 1 );   // the pro's crosshair is aimed by hand: the normal human stands for him
        h.m_range = true;
        h.m_seed = 2000u + k;
        const BiathlonRunS r = simulateHuman( venue, h );
        sum += r.m_time - static_cast<float>( 10 - r.m_hits ) * MissCost;
    }
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    return sum / 3.0f / ( 0.5f * ( lo + hi ) );
}

float Biathlon::nordicReference( const BiathlonVenueS &venue, int difficulty )
{
    // Three skiers' luck, the mean time; the field's middle as Race::start() lays it out.
    float sum = 0.0f;
    for ( unsigned k = 0; k < 3; ++k )
    {
        BiathlonHumanS h;
        h.m_difficulty = difficulty;
        h.m_range = false;
        h.m_seed = 1000u + k;
        sum += simulateHuman( venue, h ).m_time;
    }
    const float lo = difficulty <= 0 ? 1.060f : difficulty == 1 ? 1.018f : 0.985f;
    const float hi = difficulty <= 0 ? 1.160f : difficulty == 1 ? 1.090f : 1.045f;
    return sum / 3.0f / ( 0.5f * ( lo + hi ) );
}

std::string Biathlon::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings ), breath = secondName( c.m_gamepad, c.m_settings );
    const std::string sticks = c.m_gamepad ? L( "Stick links und rechts", "Stick left and right" ) : L( "Pfeile links und rechts", "Arrows left and right" );
    switch ( m_phase )
    {
    case PhaseE::START: return act + L( ": los", ": go" );
    case PhaseE::SKI:
        if ( m_sour ) return L( "\xC3\x9C" "bers\xC3\xA4uert: ruhiger laufen, bis der Puls sinkt", "Gone sour: run calmer until the pulse drops" );
        if ( m_pulse > 178.0f ) return L( "Puls hoch: etwas ruhiger laufen, sonst \xC3\xBC" "bers\xC3\xA4uerst du (ab 188)", "Pulse high: run a little calmer or you go sour (at 188)" );
        if ( m_phaseTime < 8.0f )
            return sticks + L( " im Wechsel, wenn der Balken gr\xC3\xBCn ist \xE2\x80\x93 im Takt, nicht schnell", " in turn when the bar is green \xE2\x80\x93 in rhythm, not fast" );
        if ( m_fallT >= 0.0f )
            return L( "Gest\xC3\xBCrzt: in der Hocke zu schnell in die Kurve \xE2\x80\x93 vor scharfen Kurven aufrichten",
                      "Fallen: too fast into the bend in the tuck \xE2\x80\x93 stand up before sharp bends" );
        if ( m_bendWarn )
            return L( "Scharfe Kurve: aus der Hocke aufrichten, sonst st\xC3\xBCrzt du", "Sharp bend: stand up out of the tuck or you fall" );
        if ( m_tuck ) return L( "Hocke: bergab rollen lassen und den Puls senken", "Tuck: let it roll downhill and bring the pulse down" );
        return "";
    case PhaseE::ARRIVE: return L( "Am Schie\xC3\x9F" "stand: der Puls sinkt, je ruhiger du ankommst", "At the range: the calmer you arrive, the lower the pulse" );
    case PhaseE::SHOOT:
    {
        // With a gamepad the right trigger too: half pressed the breath, pressed through the shot.
        const std::string rt = triggerName( true );
        const std::string letGo = c.m_gamepad ? breath + "/" + rt : breath;
        const std::string fire = c.m_gamepad ? act + L( " oder ", " or " ) + rt + L( " ganz durch", " pressed through" ) : act;
        const std::string hold = c.m_gamepad ? breath + L( " oder ", " or " ) + rt + L( " halb", " half" ) : breath;
        if ( m_rg.m_breath > 3.5f ) return L( "Luft holen \xE2\x80\x93 lass ", "Breathe \xE2\x80\x93 let go of " ) + letGo + L( " los, sonst zittert es st\xC3\xA4rker", " or the shaking grows" );
        if ( m_rg.until() < 0.9f && m_rg.until() > -0.3f ) return fire + L( ": Schuss, wenn sich der Ring schlie\xC3\x9Ft", ": fire as the ring closes" );
        if ( m_rg.m_autoBreath ) return L( "Warte, bis sich der Ring schlie\xC3\x9Ft: dann ", "Wait for the ring to close: then " ) + fire;
        return hold + L( " halten (Luft anhalten), dann ", " held (hold your breath), then " ) + fire + L( ", wenn sich der Ring schlie\xC3\x9Ft", " as the ring closes" );
    }
    case PhaseE::LOOP: return L( "Strafrunde: jeder Fehlschuss kostet eine Runde von 75 m", "Penalty loop: every miss costs a 75 m loop" );
    default: return "";
    }
}

int Biathlon::humanPlace( int human ) const
{
    return m_race.place( human );
}

float Biathlon::guideTimeScale() const
{
    // The first time at the range a little slower: time to aim.
    return m_phase == PhaseE::SHOOT ? 0.65f : 1.0f;
}

Biathlon::Biathlon( SportContextS &c )
{
    loadMark( "biathlon: begin" );
    // The place: a venue, or the mixed relay on a venue's loop (a place of its own after the venues). A competition of
    // the Nordic combined or a drill has no relay: the loop's venue then.
    const int place = std::clamp( c.m_settings.m_biathlon, 0, biathlonPlaceCount() - 1 );
    m_spec = biathlonPlace( place );
    m_relay = m_spec.m_relay && !c.m_nordic && !c.m_drill;
    m_index = m_spec.m_relay ? m_spec.m_base : place;
    if ( m_spec.m_relay && !m_relay ) m_spec = biathlonVenues()[m_index];
    // The Nordic combined races on the loop of the hill it jumped, in the same resort (JumpVenue.h).
    if ( c.m_nordic )
    {
        m_index = std::clamp( c.m_nordic->m_hill, 0, nordicVenueCount() - 1 );
        m_spec = nordicVenue( m_index );
    }
    if ( m_spec.m_resort ) m_resort = &resortByKey( m_spec.m_resort );
    m_light = m_resort ? resortLight( *m_resort, weatherOf( c, m_spec.m_light ) ) : lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_spec.m_light == 0 && !m_resort ) m_light.m_sunDir = { -0.35f, 0.55f, -0.75f };
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_body = m_female ? 1 : 0;
    m_demo = c.m_launch.m_demo;
    m_closeup = c.m_launch.m_closeup;
    m_design = c.m_settings.m_design;
    m_event = c.m_event;
    m_window = m_difficulty == 0 ? 0.2f : m_difficulty == 1 ? 0.14f : 0.1f;
    if ( c.m_nordic )
    {
        m_nordic = true;
        m_pursuit = *c.m_nordic;
        m_shootLaps = 0;
    }
    if ( m_relay )
    {
        m_laps = 2;
        m_shootLaps = 2;
        // The default is the last leg, 5 minutes of skiing; the demo skis all four.
        m_legChoice = m_demo ? 4 : 0;
        chooseLegs();
    }
    m_drill = c.m_drill && !m_nordic;
    m_tutorialOn = c.m_tutorial && !m_nordic && !m_drill && !m_relay;
    m_gfx = std::clamp( c.m_settings.m_graphics, 0, 2 );
    buildCourse();
    loadMark( "biathlon: course" );
    buildMeshes();
    loadMark( "biathlon: meshes" );
    if ( m_relay )
    {
        // A leg of the computer: two laps with a shooting after each. The team mates of the player ski at the middle of
        // the field's pace, with a penalty loop and a half.
        const float ratio = biathlonReference( biathlonVenues()[m_index], m_difficulty ) / std::max( simulate( m_index ).m_time, 1.0f );
        m_legRef = simulate( m_index, false, false, nullptr, true ).m_time * ratio;
        const float lo = m_difficulty <= 0 ? 1.060f : m_difficulty == 1 ? 1.018f : 0.985f, hi = m_difficulty <= 0 ? 1.160f : m_difficulty == 1 ? 1.090f : 1.045f;
        m_mateLeg = m_legRef * 0.5f * ( lo + hi ) + 1.5f * MissCost;
        m_reference = 4.0f * m_legRef;
    }
    else
        m_reference = m_nordic ? nordicReference( m_spec, m_difficulty ) : biathlonReference( m_spec, m_difficulty );
    loadMark( "biathlon: reference race" );
    newRace();
    if ( !m_drill ) commentary().raceStart( m_race, m_human );
    loadMark( "biathlon: ready" );
}

Biathlon::~Biathlon()
{
    for ( Mesh *m :
          { &m_ground, &m_track, &m_trees, &m_stadium, &m_lamps, &m_disc, &m_ski, &m_pole, &m_rifle,
                  &m_strap, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_tv.unload();
    m_people.unload();
    m_rangePeople.unload();
}

void Biathlon::newRace()
{
    m_race.enableShooting( m_nordic ? 0 : m_relay ? 8 : 10, m_nordic ? 0.0f : MissCost );
    m_race.start( 1, m_reference, m_difficulty, m_players, m_female, static_cast<unsigned>( m_rng.next() ) );
    if ( m_nordic ) m_race.setPursuit( m_pursuit.m_names, m_pursuit.m_nations, m_pursuit.m_delays, m_pursuit.m_humanDelays );
    if ( m_relay )
    {
        // The field are teams: a nation each.
        std::vector<std::string> names, nations;
        for ( const RacerS &r : m_race.field() )
            if ( r.m_human < 0 )
            {
                names.push_back( std::string( L( "Staffel ", "Team " ) ) + r.m_nation );
                nations.push_back( r.m_nation );
            }
        m_race.setPursuit( names, nations, std::vector<float>( names.size(), 0.0f ), { 0.0f, 0.0f } );
    }
    m_human = 0;
    m_suit = m_design > 0 ? design( m_design ).m_suitA : Color{ 30, 90, 210, 255 };
    reset();
}

void Biathlon::reset()
{
    m_phase = PhaseE::START;
    m_lapNo = 0;
    m_s = 0.0f;
    m_v = 0.0f;
    m_pulse = 78.0f;
    m_sour = false;
    m_time = 0.0f;
    m_phaseTime = 0.0f;
    m_push = m_power = m_effort = m_flow = 0.0f;
    m_sinceStroke = 1.0f;
    m_side = 0;
    m_strokeFlash = -1.0f;
    m_maxPulse = 0.0f;
    m_stage = 0;
    m_misses = 0;
    m_loopsLeft = 0;
    m_newBest = false;
    m_fallT = -1.0f;
    m_falls = 0;
    m_bendWarn = false;
    m_upAt = -1.0f;
    m_athlete.snap();
    m_rg.begin( 0, AimModeE::LINED_UP, true, 5, m_rng );
    m_shotVerdict = CueVerdictE::NONE;
    m_shotAge = 9.0f;
    if ( m_relay )
    {
        m_leg = m_firstLeg;
        m_tagged = false;
        m_tagLoss = 0.0f;
        m_tagVerdict = CueVerdictE::NONE;
        m_tagAge = 9.0f;
        m_tagUntil = 9.0f;
        m_mateS = 3.0f;
        m_mateV = 0.0f;
        m_mateSince = 0.0f;
        m_mateLat = 1.6f;
        m_legStart = 0.0f;
        for ( float &t : m_legTimes ) t = 0.0f;
        setLegBody();
    }
    const PointS p = at( -6.0f );
    m_pos = p.m_pos;
    m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    m_camPos = m_pos - p.m_fwd * 6.0f + Vector3{ 0.0f, 2.5f, 0.0f };
    m_camTarget = m_pos + p.m_fwd * 6.0f;
    setupSplits();
}

void Biathlon::chooseLegs()
{
    // 0 the last leg, 1 the third, 2 the second, 3 the first, 4 all four.
    if ( m_legChoice >= 4 )
    {
        m_firstLeg = 0;
        m_lastLeg = 3;
    }
    else
        m_firstLeg = m_lastLeg = 3 - m_legChoice;
    m_leg = m_firstLeg;
    setLegBody();
}

void Biathlon::setLegBody()
{
    // The mixed relay: two women, then two men.
    if ( !m_relay ) return;
    m_body = m_leg < 2 ? 1 : 0;
    m_athlete.snap();
}

void Biathlon::tagNow( SportContextS &c, float until )
{
    if ( m_tagged ) return;
    m_tagged = true;
    // Tapped as the ring closes (in the windows) the tag is clean; too soon it costs a stumble, not at all or late a
    // moment at the line.
    const CueWindowS w = cueWindow( m_difficulty );
    m_tagVerdict = until < -0.05f ? CueVerdictE::LATE : cueJudge( until, w );
    m_tagAge = 0.0f;
    const float loss = m_tagVerdict == CueVerdictE::PERFECT ? 0.0f : m_tagVerdict == CueVerdictE::GOOD ? 0.3f : 0.9f;
    m_time += loss;
    m_tagLoss += loss;
    c.m_audio.clack( 0.9f );
    tutorialEvent( c, m_tagVerdict == CueVerdictE::PERFECT || m_tagVerdict == CueVerdictE::GOOD ? "tag_ok" : "tag_bad" );
    if ( !m_demo ) rumble( 0.45f, 0.55f, 0.2f );
}

void Biathlon::nextLeg( SportContextS &c )
{
    // The next athlete skis on from where his partner went; the player is him now (the cameras jump with him).
    ++m_leg;
    setLegBody();
    m_lapNo = 0;
    m_s = m_mateS;
    m_fallT = -1.0f;
    m_v = std::max( m_mateV, 2.0f );
    m_pulse = 78.0f;
    m_sour = false;
    m_power = m_push = m_effort = m_flow = 0.0f;
    m_sinceStroke = 1.0f;
    m_side = 0;
    m_stage = 0;
    m_tagged = false;
    m_tagUntil = 9.0f;
    m_upAt = -1.0f;
    m_phase = PhaseE::SKI;
    m_phaseTime = 0.0f;
    m_legStart = m_time;
    if ( m_relay ) m_board.begin();
    m_mateS = 3.0f;
    m_mateV = 0.0f;
    m_mateLat = 1.6f;
    m_chase.reset();
    commentary().go( GoE::QUIET );
    c.m_audio.beep( true );
}

void Biathlon::setupSplits()
{
    // The points: every range's entry and exit; the Nordic combined has no range, its laps end at a point each. The
    // leader's times are modelled from the distance skied and a fixed time a stage takes (the race's winner, shooting
    // included); the relay's legs have no leader to hold against.
    const int stops = m_nordic ? std::max( 0, m_laps - 1 ) : 2 * m_shootLaps;
    m_board = SplitBoard( std::max( 1, stops ) );
    if ( m_drill || stops <= 0 ) return;
    for ( int k = 0; k < stops; ++k )
    {
        if ( m_nordic )
            m_board.setLabel( k, std::string( L( "Runde ", "Lap " ) ) + std::to_string( k + 1 ) );
        else if ( k % 2 == 0 )
            m_board.setLabel( k, std::string( L( "Schie\xC3\x9F" "stand ", "Range " ) ) + std::to_string( k / 2 + 1 ) );
        else
            m_board.setLabel( k, std::string( L( "Nach Schie\xC3\x9F" "stand ", "Leaving range " ) ) + std::to_string( k / 2 + 1 ) );
    }
    if ( m_relay ) return;
    const float lead = m_race.leaderAfter( 0 );
    const std::vector<int> order = m_race.standings();
    if ( lead <= 0.0f || order.empty() ) return;
    const std::string who = m_race.field()[static_cast<size_t>( order[0] )].m_name;
    if ( m_nordic )
    {
        for ( int k = 0; k < stops; ++k ) m_board.leader( k, lead * static_cast<float>( k + 1 ) / static_cast<float>( m_laps ), who );
        return;
    }
    constexpr float StageSeconds = 27.0f;   // the mat, the shots, getting up, away: what a stage takes the field's best
    const float     skipped = m_rejoinAt - m_rangeAt;
    const float     total = static_cast<float>( m_laps ) * m_lapLength - skipped * static_cast<float>( m_shootLaps );
    const float     skiTime = std::max( 0.5f * lead, lead - StageSeconds * static_cast<float>( m_shootLaps ) );
    for ( int j = 0; j < m_shootLaps; ++j )
    {
        const float d = static_cast<float>( j ) * ( m_lapLength - skipped ) + m_rangeAt;
        const float at = skiTime * d / std::max( total, 1.0f ) + StageSeconds * static_cast<float>( j );
        m_board.leader( 2 * j, at, who );
        m_board.leader( 2 * j + 1, at + StageSeconds, who );
    }
}

void Biathlon::splitPoint( int k )
{
    if ( m_drill ) return;
    m_board.reach( k, m_time - ( m_relay ? m_legStart : 0.0f ) );
}

void Biathlon::finishRace( SportContextS &c )
{
    m_phase = PhaseE::FINISHED;
    m_phaseTime = 0.0f;
    if ( m_relay )
    {
        // The team's legs after the player's are the team mates', at the middle of the field's pace.
        m_legTimes[m_leg] = m_time - m_legStart;
        m_time += m_mateLeg * static_cast<float>( 3 - m_lastLeg );
    }
    TraceLog( LOG_INFO, "BIATHLON: %s %.2f s, %d misses, max pulse %.0f", m_spec.m_name, m_time, m_misses, m_maxPulse );
    tutorialEvent( c, "finish" );
    const int me = m_race.racerOf( m_human );
    m_race.humanMisses( m_misses );
    m_race.humanFinished( m_time );
    if ( m_misses == 0 && !m_demo && !m_nordic && !m_relay ) unlockAchievement( c.m_settings, "BIATHLON_CLEAN" );
    // The Nordic combined's best is the race alone (its start depends on the jumping); the relay's, the team's time with
    // the player on all four legs.
    const float       total = m_nordic ? m_time : m_race.total( me );
    const std::string kind = m_nordic ? "nordic" : "biathlon";
    const bool        counts = !m_relay || m_legChoice == 4;
    RecordS          &rec = c.m_settings.record( kind.c_str(), m_spec.m_name );
    const float       before = m_nordic ? nordicBest( c.m_settings, m_index ) : rec.m_time;   // the Nordic's old loops too
    m_newBest = counts && total > 0.0f && ( before <= 0.0f || total < before );
    if ( m_newBest ) rec.m_time = total;
    if ( m_newBest && !m_demo )
    {
        c.m_audio.fanfare( false );
        c.m_settings.logRecord( kind + ":" + m_spec.m_name, total );
    }
    if ( m_newBest && !m_demo ) steamScore( kind + ":" + m_spec.m_name, static_cast<int>( total * 1000.0f ), true );
    c.m_audio.cowbells( 4.0f );
    m_cheer = 1.0f;
    if ( m_newBest || m_race.place( m_human ) == 1 ) m_fans.wave();   // a record, a new leader: the stands' wave
    commentary().raceFinish( m_race, m_human, m_newBest ? BestE::TIME : BestE::NONE );
}

void Biathlon::updateMate( const Figure &figure, float dt )
{
    if ( !m_relay || m_leg >= 3 ) return;
    // The next athlete waits beside the track just past the line; with the tag he steps onto it and skates away.
    const bool going = m_tagged;
    if ( going )
    {
        m_mateV = approach( m_mateV, 5.5f, 2.4f, dt );
        m_mateS += m_mateV * dt;
        m_mateLat = approach( m_mateLat, 0.0f, 3.0f, dt );
        m_mateSince += dt;
        if ( m_mateSince > 0.6f )
        {
            m_mateSince = 0.0f;
            m_mateSide = -m_mateSide;
            ++m_mateStrokes;
        }
    }
    const PointS  p = at( m_mateS );
    const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
    BiathleteInS  in;
    in.m_pos = p.m_pos + l * m_mateLat;
    in.m_pos.y = p.m_pos.y;
    in.m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    in.m_body = m_leg + 1 < 2 ? 1 : 0;
    in.m_act = going ? BiathleteActE::SKATE : BiathleteActE::START;
    in.m_actTime = m_phaseTime;
    in.m_v = m_mateV;
    in.m_sinceStroke = m_mateSince;
    in.m_beat = 0.6f;
    in.m_side = m_mateSide;
    in.m_strokes = m_mateStrokes;
    in.m_pulse = 90.0f;
    m_mate.update( figure, in, dt );
}

void Biathlon::beginRange( const SportContextS &c, float wait )
{
    // How the crosshair gets onto a target: by itself and exactly with the help (the beginner's default), by itself but
    // a little off, or by the stick alone (the pro). The breath is held for the player with the help. The computer
    // lines up exactly.
    const bool     help = m_demo || assist( c, AssistE::SECOND );
    const AimModeE mode = help ? AimModeE::LINED_UP : m_difficulty >= 2 ? AimModeE::FREE : AimModeE::NUDGED;
    m_rg.begin( m_stage, mode, m_demo || assist( c, AssistE::BREATH ), m_relay ? 8 : 5, m_rng );
    m_rg.m_wait = wait;
    m_shotVerdict = CueVerdictE::NONE;
    m_shotAge = 9.0f;
    m_aiError = m_rng.range( -0.05f, 0.05f );
}

void Biathlon::drillStage( SportContextS &c )
{
    // Straight onto the mat with the pulse of an arrival from the lap; prone and standing in turn, as in the race.
    constexpr float ArrivalPulse = 165.0f;
    m_phase = PhaseE::SHOOT;
    m_phaseTime = 0.0f;
    m_stage = m_drillSeries.count() % 2;
    beginRange( c, 1.0f );
    m_aiTimer = 0.0f;
    m_v = 0.0f;
    m_time = 0.0f;
    m_lastShotAt = 0.0f;
    m_pulse = ArrivalPulse;
    m_pos = m_mat;
    m_yaw = 0.0f;
    m_flash = -1.0f;
    m_drillLook = -1.0f;
    // The drill starts in position, the rifle at the cheek.
    m_ready = 0.0f;
    m_upAt = -1.0f;
    m_onMat = MatTop;
    m_athlete.snap();
    // The camera behind the shooter at once (as updateCamera() puts it at the range).
    m_camPos = m_mat + Vector3{ 0.9f, m_stage == 0 ? 1.7f : 2.1f, -4.2f };
    m_camTarget = m_plates;
    m_fov = 46.0f;
}

float Biathlon::outsideStadium( float x, float z ) const
{
    const float dx = std::max( std::fabs( x ) - ( m_half + 25.0f ), 0.0f );
    const float dz = std::max( { -45.0f - z, z - 100.0f, 0.0f } );
    return std::sqrt( dx * dx + dz * dz );
}

void Biathlon::buildTerrain()
{
    // The bounds: the lap and 150 m around it, the range included.
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for ( const PointS &p : m_lap )
    {
        x0 = std::min( x0, p.m_pos.x );
        x1 = std::max( x1, p.m_pos.x );
        z0 = std::min( z0, p.m_pos.z );
        z1 = std::max( z1, p.m_pos.z );
    }
    z1 = std::max( z1, 110.0f );
    x0 -= 150.0f, x1 += 150.0f, z0 -= 150.0f, z1 += 150.0f;
    m_hfX0 = x0;
    m_hfZ0 = z0;
    m_hfNx = static_cast<int>( ( x1 - x0 ) / m_hfCell ) + 2;
    m_hfNz = static_cast<int>( ( z1 - z0 ) / m_hfCell ) + 2;
    m_hf.assign( static_cast<size_t>( m_hfNx ) * m_hfNz, 0.0f );

    // The track's pieces (the lap and the penalty loop), each with its height and half width.
    struct SegS
    {
        Vector3 a, b;
        float   half;
    };
    std::vector<SegS> segs;
    for ( size_t i = 0; i < m_lap.size(); ++i )
    {
        const PointS &p = m_lap[i], &q = m_lap[( i + 1 ) % m_lap.size()];
        const bool    straight = std::fabs( p.m_pos.x ) < m_half && std::fabs( p.m_pos.z ) < 3.0f;
        segs.push_back( { p.m_pos, q.m_pos, straight ? 7.0f : 4.0f } );
    }
    for ( size_t i = 0; i < m_loop.size(); ++i )
        segs.push_back( { m_loop[i].m_pos, m_loop[( i + 1 ) % m_loop.size()].m_pos, 2.5f } );

    // The pieces sorted into buckets, so that a grid point looks for its nearest piece in rings of buckets round it (a
    // brute-force search over every piece for every point was most of the venue's load time).
    constexpr float Bucket = 16.0f;
    const int       bnx = static_cast<int>( ( x1 - x0 ) / Bucket ) + 2, bnz = static_cast<int>( ( z1 - z0 ) / Bucket ) + 2;
    std::vector<std::vector<int>> buckets( static_cast<size_t>( bnx ) * bnz );
    for ( size_t k = 0; k < segs.size(); ++k )
    {
        const float mx = 0.5f * ( segs[k].a.x + segs[k].b.x ), mz = 0.5f * ( segs[k].a.z + segs[k].b.z );
        const int   bi = std::clamp( static_cast<int>( ( mx - x0 ) / Bucket ), 0, bnx - 1 ), bj = std::clamp( static_cast<int>( ( mz - z0 ) / Bucket ), 0, bnz - 1 );
        buckets[static_cast<size_t>( bj ) * bnx + bi].push_back( static_cast<int>( k ) );
    }
    // The nearest piece of track (by the distance from its edge) to a point: its height there and how far it is; searched in
    // rings of buckets round the point, as far out as asked.
    struct NearS
    {
        float m_ty = 0.0f, m_dist = 1e9f, m_half = 4.0f, m_best = 1e9f;
    };
    auto search = [&]( float x, float z, int maxRing )
    {
        NearS     n;
        const int ci = std::clamp( static_cast<int>( ( x - x0 ) / Bucket ), 0, bnx - 1 ), cj = std::clamp( static_cast<int>( ( z - z0 ) / Bucket ), 0, bnz - 1 );
        for ( int ring = 0; ring < maxRing; ++ring )
        {
            // Nothing in a ring further out can be nearer than its inner edge less a piece's length and widest half.
            if ( n.m_best < 1e8f && static_cast<float>( ring - 1 ) * Bucket - 1.5f - 7.0f > n.m_best ) break;
            for ( int bj2 = cj - ring; bj2 <= cj + ring; ++bj2 )
            {
                if ( bj2 < 0 || bj2 >= bnz ) continue;
                const bool edgeRow = bj2 == cj - ring || bj2 == cj + ring;
                for ( int bi2 = ci - ring; bi2 <= ci + ring; bi2 += edgeRow || ring == 0 ? 1 : 2 * ring )
                {
                    if ( bi2 < 0 || bi2 >= bnx ) continue;
                    for ( int k : buckets[static_cast<size_t>( bj2 ) * bnx + bi2] )
                    {
                        const SegS &sg = segs[static_cast<size_t>( k )];
                        const float ax = sg.b.x - sg.a.x, az = sg.b.z - sg.a.z;
                        const float len2 = ax * ax + az * az;
                        const float u = len2 > 1e-6f ? clampf( ( ( x - sg.a.x ) * ax + ( z - sg.a.z ) * az ) / len2, 0.0f, 1.0f ) : 0.0f;
                        const float px = sg.a.x + ax * u - x, pz = sg.a.z + az * u - z;
                        const float d = std::sqrt( px * px + pz * pz );
                        if ( d - sg.half < n.m_best )
                        {
                            n.m_best = d - sg.half;
                            n.m_dist = d;
                            n.m_ty = lerpf( sg.a.y, sg.b.y, u );
                            n.m_half = sg.half;
                        }
                    }
                }
            }
        }
        return n;
    };
    // A coarse lattice (one node a bucket) of the exact answer, for the land far from the track, where the smooth hills
    // dominate and an exact answer to the centimetre does not show; near the track every grid point is searched.
    const int            cnx = bnx + 1, cnz = bnz + 1;
    std::vector<NearS>   lattice( static_cast<size_t>( cnx ) * cnz );
    for ( int j = 0; j < cnz; ++j )
        for ( int i = 0; i < cnx; ++i )
            lattice[static_cast<size_t>( j ) * cnx + i] = search( x0 + i * Bucket, z0 + j * Bucket, std::max( bnx, bnz ) );
    for ( int j = 0; j < m_hfNz; ++j )
        for ( int i = 0; i < m_hfNx; ++i )
        {
            const float x = x0 + i * m_hfCell, z = z0 + j * m_hfCell;
            const float gx = ( x - x0 ) / Bucket, gz = ( z - z0 ) / Bucket;
            const int   li = std::clamp( static_cast<int>( gx ), 0, cnx - 2 ), lj = std::clamp( static_cast<int>( gz ), 0, cnz - 2 );
            const float fx = clampf( gx - li, 0.0f, 1.0f ), fz = clampf( gz - lj, 0.0f, 1.0f );
            const NearS &n00 = lattice[static_cast<size_t>( lj ) * cnx + li], &n10 = lattice[static_cast<size_t>( lj ) * cnx + li + 1];
            const NearS &n01 = lattice[static_cast<size_t>( lj + 1 ) * cnx + li], &n11 = lattice[static_cast<size_t>( lj + 1 ) * cnx + li + 1];
            auto         bil = [&]( float NearS::*f ) { return lerpf( lerpf( n00.*f, n10.*f, fx ), lerpf( n01.*f, n11.*f, fx ), fz ); };
            NearS        coarse;
            coarse.m_ty = bil( &NearS::m_ty );
            coarse.m_dist = bil( &NearS::m_dist );
            coarse.m_half = bil( &NearS::m_half );
            // 0 near the track (exact), 1 far from it (the lattice's), a blend between.
            float t = smooth01( ( coarse.m_dist - 55.0f ) / 30.0f );
            NearS n = coarse;
            if ( t < 1.0f )
            {
                const NearS e = search( x, z, 8 );
                if ( e.m_best < 1e8f )
                {
                    n.m_ty = lerpf( e.m_ty, coarse.m_ty, t );
                    n.m_dist = lerpf( e.m_dist, coarse.m_dist, t );
                    n.m_half = lerpf( e.m_half, coarse.m_half, t );
                }
            }
            const float ty = n.m_ty, dist = n.m_dist, half = n.m_half;
            // Away from the track hills rise (and the land falls away here and there); the stadium is level; close
            // to the track the snow lies exactly under it (a little lower: the groomed track lies on top).
            const float away = std::max( dist - ( half + 3.0f ), 0.0f );
            const float hills = 7.0f * std::sin( x / 41.0f + m_spec.m_seed ) + 5.0f * std::sin( z / 33.0f + 1.0f ) +
                                3.0f * std::sin( ( x + z ) / 19.0f );
            float       h = ty + smooth01( away / 45.0f ) * ( hills + away * 0.12f );
            h = lerpf( h, m_groundY, 1.0f - smooth01( outsideStadium( x, z ) / 30.0f ) );
            const float corridor = 1.0f - smooth01( ( dist - ( half + 2.5f ) ) / 4.0f );
            m_hf[static_cast<size_t>( j ) * m_hfNx + i] = lerpf( h, ty - 0.05f, corridor );
        }
}

float Biathlon::ground( float x, float z ) const
{
    // The grid's triangles, split the way the mesh splits them (from a corner to the opposite one).
    if ( m_hf.empty() ) return m_groundY;
    const float gx = clampf( ( x - m_hfX0 ) / m_hfCell, 0.0f, m_hfNx - 1.001f );
    const float gz = clampf( ( z - m_hfZ0 ) / m_hfCell, 0.0f, m_hfNz - 1.001f );
    const int   i = static_cast<int>( gx ), j = static_cast<int>( gz );
    const float fx = gx - i, fz = gz - j;
    auto        H = [&]( int a, int b ) { return m_hf[static_cast<size_t>( b ) * m_hfNx + a]; };
    const float ha = H( i, j ), hb = H( i + 1, j ), hc = H( i + 1, j + 1 ), hd = H( i, j + 1 );
    return fx >= fz ? ha + ( hb - ha ) * fx + ( hc - hb ) * fz : ha + ( hd - ha ) * fz + ( hc - hd ) * fx;
}

void Biathlon::buildMeshes()
{
    m_tracks.clear();
    Rng rng( m_spec.m_seed * 31u + 5u );
    // The bounds: the lap and 150 m around it.
    float x0 = 1e9f, x1 = -1e9f, z0 = 1e9f, z1 = -1e9f;
    for ( const PointS &p : m_lap )
    {
        x0 = std::min( x0, p.m_pos.x );
        x1 = std::max( x1, p.m_pos.x );
        z0 = std::min( z0, p.m_pos.z );
        z1 = std::max( z1, p.m_pos.z );
    }
    z1 = std::max( z1, 110.0f );
    x0 -= 150.0f, x1 += 150.0f, z0 -= 150.0f, z1 += 150.0f;

    // Snow: the height grid.
    buildTerrain();
    loadMark( "  biathlon: terrain" );
    {
        MeshBuilder snow;
        auto P = [&]( int i, int j ) {
            return Vector3{ m_hfX0 + i * m_hfCell, m_hf[static_cast<size_t>( j ) * m_hfNx + i], m_hfZ0 + j * m_hfCell };
        };
        const Color white = { 246, 248, 252, 255 };
        for ( int j = 0; j + 1 < m_hfNz; ++j )
            for ( int i = 0; i + 1 < m_hfNx; ++i )
            {
                const Vector3 a = P( i, j ), b = P( i + 1, j ), c = P( i + 1, j + 1 ), d = P( i, j + 1 );
                snow.triangle( a, c, b, white );
                snow.triangle( a, d, c, white );
            }
        m_ground = snow.build();
    }
    loadMark( "  biathlon: snow mesh" );

    // The groomed track: the lap 8 m wide (the straight 14 m), the penalty loop 5 m.
    {
        MeshBuilder track;
        auto ribbon = [&]( const std::vector<PointS> &pts, auto halfWidth )
        {
            for ( size_t i = 0; i < pts.size(); ++i )
            {
                const PointS &a = pts[i], &b = pts[( i + 1 ) % pts.size()];
                const float   wa = halfWidth( a ), wb = halfWidth( b );
                const Vector3 la = { -a.m_fwd.z, 0.0f, a.m_fwd.x }, lb = { -b.m_fwd.z, 0.0f, b.m_fwd.x };
                const Vector3 up = { 0.0f, 1.0f, 0.0f };
                const Vector3 p0 = a.m_pos + la * wa + up * 0.02f, p1 = a.m_pos - la * wa + up * 0.02f;
                const Vector3 p2 = b.m_pos - lb * wb + up * 0.02f, p3 = b.m_pos + lb * wb + up * 0.02f;
                const Color   c = { 240, 244, 250, 255 };
                const float   s0 = static_cast<float>( i ), s1 = s0 + 1.0f;
                track.vertex2( p0, up, c, { s0, wa }, { wa, 0 } );
                track.vertex2( p2, up, c, { s1, -wb }, { wb, 0 } );
                track.vertex2( p1, up, c, { s0, -wa }, { wa, 0 } );
                track.vertex2( p0, up, c, { s0, wa }, { wa, 0 } );
                track.vertex2( p3, up, c, { s1, wb }, { wb, 0 } );
                track.vertex2( p2, up, c, { s1, -wb }, { wb, 0 } );
            }
        };
        ribbon( m_lap, [this]( const PointS &p ) { return std::fabs( p.m_pos.x ) < m_half && std::fabs( p.m_pos.z ) < 3.0f ? 7.0f : 4.0f; } );
        ribbon( m_loop, []( const PointS & ) { return 2.5f; } );
        m_track = track.build();
    }

    loadMark( "  biathlon: track mesh" );
    // The resort's village, lifts and forest round the loop, the loop and the stadium kept free.
    if ( m_resort )
    {
        DressAreaS area;
        area.m_centre = { 10.0f, 0.0f, -100.0f };
        area.m_view = area.m_centre;
        area.m_inner = 0.0f;
        area.m_radius = 340.0f;
        area.m_ground = [this]( float x, float z ) { return ground( x, z ); };
        std::vector<Vector2> path;
        for ( size_t i = 0; i < m_lap.size(); i += 5 ) path.push_back( { m_lap[i].m_pos.x, m_lap[i].m_pos.z } );
        path.push_back( { m_lap[0].m_pos.x, m_lap[0].m_pos.z } );
        area.keepOutPath( path, 12.0f );
        area.keepOutBox( { -10.0f, 30.0f }, m_half + 40.0f, 90.0f );
        m_dress.build( *m_resort, area, m_gfx, m_light.m_night > 0.5f, m_spec.m_seed );
    }
    // Forest: away from the track, the loop and the stadium.
    else
    {
        MeshBuilder trees;
        for ( int k = 0; k < 2600; ++k )
        {
            const float x = rng.range( x0 + 10.0f, x1 - 10.0f ), z = rng.range( z0 + 10.0f, z1 - 10.0f );
            if ( std::fabs( x ) < m_half + 30.0f && z > -50.0f && z < 110.0f ) continue;
            float near = 1e9f;
            for ( size_t i = 0; i < m_lap.size(); i += 2 )
                near = std::min( near, Vector2Distance( { x, z }, { m_lap[i].m_pos.x, m_lap[i].m_pos.z } ) );
            if ( near < 9.0f ) continue;
            addTree( trees, { x, ground( x, z ) - 0.2f, z }, rng.range( 7.0f, 15.0f ), rng );
        }
        m_trees = trees.build();
    }

    loadMark( "  biathlon: forest or dressing" );
    // The stadium: stands and spectators along the straight, the start arch, banners, the range with its mats and
    // target wall, fences round the penalty loop; floodlights at night.
    MeshBuilder st, lamps, signs;
    std::vector<SpectatorS> crowd;
    const Color       wood = { 150, 104, 66, 255 }, steel = { 82, 86, 96, 255 }, white = { 240, 240, 244, 255 };
    const Color       blue = { 30, 70, 170, 255 }, red = { 200, 32, 40, 255 }, dark = { 34, 36, 42, 255 };
    std::vector<Vector3> fanSpots, faceTo;
    for ( int row = 0; row < 6; ++row )
    {
        const float z = -14.0f - row * 1.4f, y = 0.45f + row * 0.55f;
        st.box( { -10.0f, y * 0.5f, z }, { 70.0f, 0, 0 }, { 0, y * 0.5f, 0 }, { 0, 0, 0.7f }, row % 2 ? steel : wood );
        for ( float x = -78.0f; x < 58.0f; x += 1.1f )
            if ( rng.uniform() < 0.8f ) addSpectator( crowd, { x + rng.range( -0.2f, 0.2f ), y, z }, { x, y, 0.0f }, rng );
    }
    st.box( { -10.0f, 4.6f, -22.5f }, { 71.0f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 1.6f }, dark );   // the roof
    for ( float x = -78.0f; x <= 58.0f; x += 17.0f ) st.tube( { x, 0.0f, -22.0f }, { x, 4.5f, -22.0f }, 0.12f, 6, steel );
    for ( float x = -60.0f; x < 50.0f; x += 4.0f )
    {
        fanSpots.push_back( { x + rng.range( -0.8f, 0.8f ), 0.0f, -10.5f } );
        faceTo.push_back( { x, 0.0f, 0.0f } );
    }
    // The start and finish arch over the line, banners along the straight on both sides.
    for ( float z : { -8.0f, 8.0f } ) st.box( { 0.0f, 2.6f, z }, { 0.35f, 0, 0 }, { 0, 2.6f, 0 }, { 0, 0, 0.35f }, red );
    st.box( { 0.0f, 5.6f, 0.0f }, { 0.5f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 8.3f }, red );
    st.box( { -0.52f, 5.6f, 0.0f }, { 0.02f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, 6.0f }, white );
    // On the arch's beam ZIEL towards the arriving racers, START on its other face.
    addSign( signs, { -0.56f, 5.06f, 4.4f }, { -0.56f, 5.06f, -4.4f }, { 0.0f, 1.08f, 0.0f },
             signCell( SignE::BANNER, B_FINISH ) );
    addSign( signs, { 0.52f, 5.06f, -4.4f }, { 0.52f, 5.06f, 4.4f }, { 0.0f, 1.08f, 0.0f },
             signCell( SignE::BANNER, B_START ) );
    // The sponsors' boards along the straight, white, printed on both faces.
    for ( int k = 0; k < 2; ++k )
        for ( float x = -m_half; x < m_half; x += 4.0f )
        {
            const float z = k == 0 ? -8.2f : 8.2f;
            st.box( { x + 2.0f, 0.5f, z }, { 1.95f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.04f }, white );
            const Vector4 cell = signCell(
                SignE::SPONSOR, venueSponsor( m_spec.m_seed, static_cast<int>( ( x + 200.0f ) / 8.0f ) + k * 3 ) );
            for ( float face : { -0.046f, 0.046f } )
                addSign( signs, { x + 0.05f, 0.03f, z + face }, { x + 3.95f, 0.03f, z + face }, { 0.0f, 0.94f, 0.0f },
                         cell );
        }
    // The range: thirty mats, lane numbers, the target wall 50 m away with five black targets per lane, a snow berm
    // behind it; the player's lane gets its own targets (they fall when hit).
    for ( int lane = 0; lane < 30; ++lane )
    {
        const float x = -46.0f + lane * 1.55f;
        st.box( { x, 0.02f, 30.0f }, { 0.6f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 1.1f }, blue );
        st.box( { x, 0.45f, 28.6f }, { 0.25f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 0.03f }, white );
        st.box( { x, 0.85f, 80.02f }, { 0.4f, 0, 0 }, { 0, 0.16f, 0 }, { 0, 0, 0.02f }, white );
        if ( std::fabs( x - m_mat.x ) > 0.5f )
            for ( int i = 0; i < 5; ++i )
                st.box( { x - ( i - 2 ) * 0.125f, 0.85f, 79.99f }, { 0.055f, 0, 0 }, { 0, 0.055f, 0 }, { 0, 0, 0.01f }, dark );
    }
    st.box( { -23.0f, 0.5f, 80.3f }, { 25.0f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.25f }, wood );
    st.box( { -23.0f, 1.6f, 84.0f }, { 28.0f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 3.5f }, white );
    for ( float x : { -48.0f, 2.0f } ) st.box( { x, 0.6f, 55.0f }, { 0.08f, 0, 0 }, { 0, 0.6f, 0 }, { 0, 0, 25.0f }, steel );
    // Little posts round the penalty loop.
    for ( size_t i = 0; i < m_loop.size(); i += 5 )
    {
        const PointS &p = m_loop[i];
        const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
        for ( float side : { -3.4f, 3.4f } ) st.tube( p.m_pos + l * side, p.m_pos + l * side + Vector3{ 0, 0.7f, 0 }, 0.03f, 4, red );
    }
    // Fans at the steepest climb.
    size_t steep = 0;
    for ( size_t i = 0; i < m_lap.size(); ++i )
        if ( m_lap[i].m_grade > m_lap[steep].m_grade ) steep = i;
    for ( int k = -6; k <= 6; ++k )
    {
        const PointS &p = m_lap[( steep + m_lap.size() + k * 2 ) % m_lap.size()];
        const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
        for ( float side : { -6.0f, 6.0f } )
        {
            const Vector3 at = p.m_pos + l * side;
            fanSpots.push_back( { at.x, ground( at.x, at.z ), at.z } );
            faceTo.push_back( p.m_pos );
        }
    }
    if ( m_light.m_night > 0.5f )
    {
        // Floodlights: masts round the stadium and every 60 m along the lap.
        m_floods.clear();
        auto mast = [&]( Vector3 base, Vector3 toward )
        {
            st.tube( base, base + Vector3{ 0, 16.0f, 0 }, 0.16f, 6, steel );
            const Vector3 d = Vector3Normalize( Vector3{ toward.x - base.x, 0.0f, toward.z - base.z } );
            lamps.box( base + Vector3{ 0, 16.2f, 0 } + d * 0.3f, { 0.7f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.7f }, { 255, 246, 220, 255 } );
            m_floods.push_back( { base + Vector3{ 0, 16.2f, 0 } + d * 0.4f, toward, 8.0f } );
        };
        for ( float x = -90.0f; x <= 90.0f; x += 45.0f ) mast( { x, 0.0f, -28.0f }, { x, 0.0f, 0.0f } );
        for ( float x = -45.0f; x <= 0.0f; x += 45.0f ) mast( { x, 0.0f, 58.0f }, { x, 0.0f, 30.0f } );
        for ( size_t i = 30; i < m_lap.size(); i += 60 )
        {
            const PointS &p = m_lap[i];
            const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
            const Vector3 b = p.m_pos + l * ( i % 120 < 60 ? 7.0f : -7.0f );
            mast( { b.x, ground( b.x, b.z ), b.z }, p.m_pos );
        }
        m_zone = { -1.0f, -1.0f, -1.0f };
    }
    loadMark( "  biathlon: stadium shapes" );
    m_stadium = st.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    loadMark( "  biathlon: stadium meshes" );
    m_fans.build( fanSpots, 77 + m_spec.m_seed, faceTo, crowd );
    loadMark( "  biathlon: fans" );

    // The TV: the video wall beyond the straight, looking at the stands and the line; cranes beside the finish arch
    // and where the lap comes into the stadium, a cameraman behind the mats, three along the lap (the TV picture
    // comes from the one nearest the athlete), photographers kneeling past the line.
    {
        const Vector3 wall = { 34.0f, ground( 34.0f, 24.0f ), 24.0f };
        m_tv.wall( wall, { -0.3f, 0.0f, -1.0f }, 10.0f, 2.4f, m_spec.m_name );
        m_tv.crane( { 14.0f, 0.0f, 13.0f }, 7.0f, { -12.0f, 0.0f, 0.0f } );
        m_tv.crane( { -m_half - 6.0f, 0.0f, 11.0f }, 6.5f, { -m_half + 20.0f, 0.0f, 0.0f } );
        m_tv.cameraman( { 4.0f, 0.0f, 26.0f }, m_mat );
        const size_t n = m_lap.size();
        for ( int k = 1; k <= 3; ++k )
        {
            const size_t  i = n * k / 4;
            const PointS &p = m_lap[i];
            const Vector3 l = { -p.m_fwd.z, 0.0f, p.m_fwd.x };
            const Vector3 at = p.m_pos + l * ( k % 2 ? 6.0f : -6.0f );
            m_tv.cameraman( { at.x, ground( at.x, at.z ), at.z }, m_lap[( i + n - 25 ) % n].m_pos );
        }
        for ( int i = 0; i < 4; ++i )
            m_tv.photographer( { 4.0f + i * 1.7f, 0.0f, 10.2f + ( i % 2 ) * 0.6f }, { -18.0f, 0.0f, 0.0f } );
        m_tv.avoid( m_resort ? m_dress.forest() : m_trees );
        m_tv.build();
    }
    {
        // Life at the edge (Sideline.h): the starter beside the line (his arm up while the athlete waits, down at the
        // go) and a coach across the track a little on; at the range two officials walking the line behind the mats
        // and the coaches bent to their spotting scopes beside the range, looking down the lanes at the targets.
        const MotionGroundF ground = []( const void *d, float x, float z )
        { return static_cast<const Biathlon *>( d )->ground( x, z ); };
        const Color         cRed = { 200, 40, 44, 255 }, cBlue = { 30, 70, 150, 255 }, cYellow = { 230, 190, 40, 255 };
        const unsigned      seed = m_spec.m_seed;
        m_people.clear();
        m_people.setGround( ground, this );
        m_people.add( SidelineE::STARTER, { 1.2f, 0.0f, 4.0f }, { 0.0f, 0.0f, 0.0f }, 3u + seed, cRed );
        m_people.add( SidelineE::COACH, { 7.0f, 0.0f, -4.2f }, { 0.0f, 0.0f, 0.0f }, 5u + seed, cBlue );
        m_rangePeople.clear();
        m_rangePeople.setGround( ground, this );
        for ( int k = 0; k < 2; ++k )
            m_rangePeople.add( SidelineE::STARTER, { m_mat.x + ( k == 0 ? -6.2f : 7.75f ), 0.0f, 27.3f },
                               { m_mat.x, 0.0f, 30.0f }, 13u + seed + static_cast<unsigned>( k ), cYellow );
        for ( int k = 0; k < 3; ++k )
        {
            const float x = k < 2 ? 1.4f + 1.5f * static_cast<float>( k ) : -48.6f;
            m_rangePeople.add( SidelineE::SCOPE, { x, 0.0f, 27.6f - 0.4f * static_cast<float>( k ) },
                               { x, 0.0f, 80.0f },
                               21u + seed + static_cast<unsigned>( k ), k == 1 ? cRed : cBlue );
        }
    }

    // A target (a flat disc facing the shooter), a ski, a pole, the rifle.
    {
        MeshBuilder disc;
        for ( int k = 0; k < 24; ++k )
        {
            const float a = 2.0f * Pi * k / 24.0f, b = 2.0f * Pi * ( k + 1 ) / 24.0f;
            disc.triangle( { 0, 0, 0 }, { std::cos( b ), std::sin( b ), 0 }, { std::cos( a ), std::sin( a ), 0 }, WHITE );
        }
        m_disc = disc.build();
        MeshBuilder s;
        s.box( { 0.0f, 0.012f, 0.15f }, { 0.024f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.92f }, WHITE );
        s.box( { 0.0f, 0.03f, 1.02f }, { 0.024f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.06f }, WHITE );
        // The binding under the boot: its pin under the ball of the foot, the heel free.
        addBinding( s, { 0.0f, 0.024f, -0.07f }, 0.13f, 0.012f, BindingE::NORDIC, WHITE );
        m_ski = s.build();
        m_pole = Biathlete::buildPole();
        m_rifle = Biathlete::buildRifle();
        m_strap = Biathlete::buildStrap();
    }
}

bool Biathlon::scopeUp() const
{
    // In the drill always; in the race once he is down and until the fifth shot's result has been seen.
    if ( m_phase != PhaseE::SHOOT ) return false;
    return m_drill || ( m_phaseTime >= m_ready - 0.1f && m_upAt < 0.0f );
}

float Biathlon::upTime() const
{
    return m_stage == 0 ? ProneUp : StandUp;
}

void Biathlon::onShot( SportContextS &c, float until )
{
    // The range has judged the shot (RangeS::step); what it means for the game: the flash, the word of the ring, the
    // sound, the pad, the commentator.
    m_lastShotAt = m_time;
    m_flash = 0.0f;
    m_shotVerdict = cueJudge( until, cueWindow( m_difficulty ) );
    m_shotAge = 0.0f;
    c.m_audio.thump( 0.35f );
    if ( m_rg.m_lastHit ) c.m_audio.clack( 0.7f );
    if ( !m_rg.m_lastHit && !m_drill ) commentary().react( ReactE::MISS, 0.6f );
    tutorialEvent( c, m_rg.m_lastHit ? "shot_hit" : "shot" );
    // The pad: a firm knock for a hit, a dull double one for a miss.
    if ( !m_demo ) rumble( m_rg.m_lastHit ? 0.35f : 0.6f, m_rg.m_lastHit ? 0.6f : 0.15f, m_rg.m_lastHit ? 0.15f : 0.22f );
}

void Biathlon::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( m_flash >= 0.0f ) m_flash += dt;
    if ( m_strokeFlash >= 0.0f ) m_strokeFlash += dt;
    if ( in.m_back ) m_done = true;
    if ( m_phase != PhaseE::SKI ) m_fallT = -1.0f;   // (a fall ends with the lap's skiing: the range, the line)
    // The rhythm: the weight onto the other ski (the stick or the arrows to the other side) pushes off; holding a side
    // or hammering gives nothing. Back is the tuck.
    bool       tuck = in.m_jump.m_posture > 0.5f;
    const int  zone = in.m_jump.m_balance > 0.5f ? 1 : in.m_jump.m_balance < -0.5f ? -1 : 0;
    bool       push = zone != 0 && zone != m_stickSide;
    int        side = zone;
    // The Nordic combined, with the help: the game picks the ski each push goes onto (a push is a swing of the stick to
    // either side); the player's task is the timing alone.
    if ( push && assist( c, AssistE::POLE ) ) side = m_side == 1 ? -1 : 1;
    m_stickSide = zone;
    bool       action = in.m_jump.m_action;
    // The right trigger at the range: half pressed it holds the breath, pressed through it fires one shot, and it has
    // to come back below half before the next. There only the keys and buttons fire besides it (the trigger as a
    // button would fire at half travel).
    bool       triggerShot = false;
    if ( in.m_triggerRight < 0.5f )
        m_triggerArmed = true;
    else if ( in.m_triggerRight > 0.9f && m_triggerArmed )
    {
        triggerShot = true;
        m_triggerArmed = false;
    }
    if ( m_phase == PhaseE::SHOOT ) action = in.m_actionButton || triggerShot;
    bool       breathe = in.m_alt || in.m_triggerRight >= 0.3f;
    Vector2    stick = { in.m_jump.m_balance, -in.m_jump.m_posture };
    if ( m_demo )
    {
        autoSki( push, side, tuck );
        const float wait = m_drill && m_drillSeries.full() ? 5.0f : 1.5f;   // a drill's summary stays a while
        action = ( m_phase == PhaseE::START && m_phaseTime > wait ) || ( m_phase == PhaseE::FINISHED && m_phaseTime > 8.0f );
        stick = { 0.0f, 0.0f };
        breathe = false;
    }
    else if ( assist( c, AssistE::TUCK ) && m_phase == PhaseE::SKI )
    {
        // With the help the downhill tuck comes by itself (the stick back is then only for the player who wants it).
        bool autoPush = false;
        int  autoSide = 0;
        bool autoTuck = false;
        autoSki( autoPush, autoSide, autoTuck );
        tuck = tuck || autoTuck;
    }
    // "Erste Schritte": what holds now (a step waits for its event, which a frame carries once).
    if ( m_phase == PhaseE::START ) tutorialEvent( c, "race_ready" );
    if ( m_phase == PhaseE::SKI ) tutorialEvent( c, "skiing" );
    if ( m_phase == PhaseE::SKI && m_s > m_rangeAt - 120.0f && m_lapNo < m_shootLaps ) tutorialEvent( c, "range_near" );
    // A push-off the player feels: a firmer knock on the beat, a lighter one off it.
    auto strokeFelt = [&]( int to )
    {
        stroke( to );
        tutorialEvent( c, m_timing == 0 ? "stroke_ok" : "stroke" );
        if ( m_demo ) return;
        if ( m_timing == 0 )
            rumble( 0.15f, 0.35f, 0.1f );
        else
            rumble( 0.0f, 0.1f + 0.15f * m_quality, 0.08f );
    };

    switch ( m_phase )
    {
    case PhaseE::START:
        if ( m_drill && m_drillSeries.full() )
        {
            // The drill's summary: a press begins a new series (the next one starts).
            if ( action )
            {
                m_drillSeries.clear();
                m_phaseTime = 0.0f;
            }
            break;
        }
        if ( action && m_drill )
        {
            drillStage( c );
            c.m_audio.beep( true );
            break;
        }
        if ( m_relay && !m_demo && m_leg == m_firstLeg && m_time <= 0.0f )
        {
            // Which legs he skis: left and right (one leg of the four, or all of them).
            if ( in.m_left ) m_legChoice = ( m_legChoice + 4 ) % 5;
            if ( in.m_right ) m_legChoice = ( m_legChoice + 1 ) % 5;
            if ( in.m_left || in.m_right ) chooseLegs();
        }
        if ( action )
        {
            m_phase = PhaseE::SKI;
            m_phaseTime = 0.0f;
            m_v = 2.0f;
            tutorialEvent( c, "go" );
            if ( m_tutorialOn || c.m_launch.m_debug )
            {
                // "Erste Schritte" (and --debug, to look at the range quickly): the first lap begins 250 m before the range.
                m_s = std::max( 0.0f, m_rangeAt - 250.0f );
                m_pulse = 120.0f;
            }
            if ( m_relay && m_time <= 0.0f ) m_time = m_mateLeg * static_cast<float>( m_firstLeg );   // the team's legs before his
            m_legStart = m_time;
            if ( m_relay ) m_board.begin();
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            commentary().react( ReactE::START, 0.6f );
        }
        break;
    case PhaseE::SKI:
    {
        m_time += dt;
        if ( m_fallT >= 0.0f ) push = tuck = false;   // down: nothing to push with
        if ( push && !tuck ) strokeFelt( side );
        const int steps = std::max( 1, static_cast<int>( dt / Step + 0.5f ) );
        for ( int k = 0; k < steps; ++k )
        {
            const float h = dt / steps;
            if ( m_fallT >= 0.0f )
            {
                // Down: the body slides to a stop, then he is up and on (his figure shows the fall).
                m_fallT += h;
                m_v = std::max( 0.0f, m_v - 7.0f * h );
                m_s += m_v * h;
                if ( m_fallT >= FallSeconds )
                {
                    m_fallT = -1.0f;
                    m_v = std::max( m_v, 1.5f );
                    m_sinceStroke = 1.0f;
                }
                continue;
            }
            g_humanSki = true;
            ski( tuck, at( m_s ).m_grade, h );
            g_humanSki = false;
            m_s += m_v * h;
            // A downhill bend: in the tuck too fast through it the skis go and he falls; upright he takes it with step
            // turns, braking as much as it needs. (COLDGOLD_FALL: a fall after so many seconds, to look at it.)
            const float lat = m_v * m_v * std::fabs( curveAt( m_s ) );
            const bool  forced = tumbleForcedAt() >= 0.0f && m_time >= tumbleForcedAt() && m_falls == 0;
            if ( ( lat > bendGrip() && at( m_s ).m_grade < 0.0f ) || forced )
            {
                if ( tuck || forced )
                {
                    m_fallT = 0.0f;
                    m_fallV = m_v;
                    ++m_falls;
                    m_flow = 0.0f;
                    m_pulse += 6.0f;
                    tuck = false;
                    if ( !m_demo ) rumble( 0.7f, 0.9f, 0.35f );
                    commentary().react( ReactE::FALL );
                }
                else
                    m_v = std::max( 0.0f, m_v - StepTurnBrake * h );
            }
        }
        m_tuck = tuck;
        m_bendWarn = m_tuck && m_fallT < 0.0f && hotAhead( 2.4f );
        if ( m_s >= m_lapLength )
        {
            m_s -= m_lapLength;
            ++m_lapNo;
            if ( m_nordic && m_lapNo < m_laps ) splitPoint( m_lapNo - 1 );
            if ( m_lapNo == m_laps - 1 && !m_relay ) commentary().round( RoundE::LAST_LAP );
            if ( c.m_launch.m_debug && m_lapNo < m_laps ) m_s = std::max( m_s, m_rangeAt - 200.0f );   // --debug: the next range soon
        }
        // The relay: the last metres to the tag at the line. The ring closes as he reaches it; a tap in the green hands
        // over cleanly, a tap too soon costs a stumble. Nothing tapped: the tag is made at the line, late.
        if ( m_relay && m_leg < 3 && m_lapNo == m_laps - 1 && m_s >= m_rejoinAt )
        {
            m_tagUntil = ( m_lapLength - m_s ) / std::max( m_v, 1.0f );
            if ( action && !m_tagged && m_tagUntil < 1.6f ) tagNow( c, m_tagUntil );
            if ( m_demo && !m_tagged && m_tagUntil < 0.05f ) tagNow( c, 0.0f );
        }
        else
            m_tagUntil = 9.0f;
        if ( m_lapNo < m_shootLaps && m_s >= m_rangeAt && m_s < m_rejoinAt )
        {
            // Into the range: off the track, onto the mat.
            m_phase = PhaseE::ARRIVE;
            m_phaseTime = 0.0f;
            m_from = at( m_s ).m_pos;
            m_to = m_mat;
            m_stage = m_lapNo;
            splitPoint( 2 * m_lapNo );
        }
        if ( m_lapNo >= m_laps )
        {
            if ( m_relay && m_leg < 3 )
            {
                // The leg is over at the line: the tag (late if he did not tap), then the next athlete is away.
                if ( !m_tagged ) tagNow( c, -0.4f );
                m_phase = PhaseE::TAG;
                m_phaseTime = 0.0f;
                m_legTimes[m_leg] = m_time - m_legStart;
                tutorialEvent( c, "tag" );
            }
            else
                finishRace( c );
        }
        break;
    }
    case PhaseE::TAG:
    {
        // The tag is given: he glides on past the line, the next one is away along the lap. After a moment the next leg
        // is the player's, or the rest of the team's.
        m_v = approach( m_v, 2.0f, 1.2f, dt );
        m_sinceStroke += dt;
        const PointS p = at( m_lapLength );
        m_pos = m_pos + p.m_fwd * ( m_v * dt );
        m_cheer = approach( m_cheer, 0.8f, 1.5f, dt );
        if ( m_phaseTime >= 2.2f )
        {
            if ( m_leg < m_lastLeg )
                nextLeg( c );
            else
                finishRace( c );
        }
        break;
    }
    case PhaseE::ARRIVE:
    {
        // Skating in easily (the figure keeps its own stride), gliding the last metres, slowing to a stop on the
        // mat.
        m_time += dt;
        const float d = Vector3Distance( m_from, m_to );
        const float left = Vector3Distance( m_pos, m_to );
        m_v = std::min( approach( m_v, 3.0f, 1.2f, dt ), 0.5f + std::sqrt( 2.0f * 1.1f * left ) );
        m_sinceStroke += dt;
        if ( left > 6.0f && m_sinceStroke > beat() )
        {
            m_side = m_side > 0 ? -1 : 1;
            m_sinceStroke = 0.0f;
            ++m_strokes;
        }
        const float u = std::min( 1.0f, Vector3Distance( m_from, m_pos ) / d + m_v * dt / d );
        m_pos = Vector3Lerp( m_from, m_to, u );
        m_pulse += ( 150.0f - m_pulse ) * 0.03f * dt;
        if ( u >= 1.0f )
        {
            m_phase = PhaseE::SHOOT;
            m_phaseTime = 0.0f;
            // Down onto the mat first: the poles down, the rifle off the back, lying down (or standing side on).
            m_ready = m_stage == 0 ? ProneReady : StandReady;
            beginRange( c, m_ready + 0.15f );
            tutorialEvent( c, "range" );
            m_upAt = -1.0f;
            m_aiTimer = 0.0f;
            m_v = 0.0f;
        }
        break;
    }
    case PhaseE::SHOOT:
    {
        m_time += dt;
        // The pulse calms; the crosshair sways with it, less while the breath is held (for four seconds; then the
        // air runs out and it sways more until he breathes again), and swells and ebbs with the breath: the ring closes
        // on the calm moment.
        m_pulse += ( 96.0f - m_pulse ) * 0.075f * dt;
        m_shotAge += dt;
        if ( m_demo )
        {
            // The computer holds its breath as the ring appears and fires as it closes (a little off, each shot its own).
            const float until = m_rg.until();
            stick = { 0.0f, 0.0f };
            breathe = until < 1.0f;
            action = until <= m_aiError && until > m_aiError - 0.3f;
            if ( action ) m_aiError = m_rng.range( -0.06f, 0.06f );
        }
        // Getting down and getting up: no aiming, no breath held.
        const bool up = scopeUp();
        if ( !up )
        {
            stick = { 0.0f, 0.0f };
            breathe = false;
            action = false;
        }
        RangeInputS ri;
        ri.m_stick = stick;
        ri.m_hold = breathe;
        ri.m_fire = action;
        const float untilBefore = m_rg.until();
        if ( m_rg.step( dt, ri, m_pulse, up, m_rng ) ) onShot( c, untilBefore );
        if ( m_drill && m_rg.over() && m_rg.m_wait < -0.6f )
        {
            // The drill's stage is over: its hits (perfect: all five) and its time; then the next stage, or after the
            // tenth the summary at the start.
            if ( m_drillLook < 0.0f )
            {
                const int hits = m_rg.hits();
                DrillTryS done;
                done.m_value = static_cast<float>( hits );
                done.m_perfect = hits == 5;
                done.m_quality = static_cast<float>( hits ) / 5.0f;
                done.m_text = std::string( m_stage == 0 ? L( "liegend ", "prone " ) : L( "stehend ", "standing " ) ) + std::to_string( hits ) +
                              " / 5  \xC2\xB7  " + number( m_lastShotAt, 1 ) + " s";
                m_drillSeries.add( done );
                m_drillLook = 0.0f;
            }
            m_drillLook += dt;
            if ( m_drillLook >= DrillLook )
            {
                if ( m_drillSeries.full() )
                    reset();
                else
                    drillStage( c );
            }
            break;
        }
        // The fifth shot's result seen, he gets up, the rifle onto the back, the poles from the snow; then away.
        if ( m_rg.over() && m_rg.m_wait < -0.6f && m_upAt < 0.0f ) m_upAt = m_phaseTime;
        if ( m_upAt >= 0.0f && m_phaseTime - m_upAt >= upTime() )
        {
            const int hits = m_rg.hits();
            m_misses += 5 - hits;
            m_loopsLeft = 5 - hits;
            if ( hits == 5 && !m_drill ) commentary().react( ReactE::CLEAN );
            m_phase = PhaseE::RETURN;
            m_phaseTime = 0.0f;
            m_from = m_mat;
            m_to = m_loopsLeft > 0 ? m_loop[0].m_pos : at( m_rejoinAt ).m_pos;
            m_v = 1.0f;
            m_s = 0.0f;
            TraceLog( LOG_INFO, "BIATHLON: %s shooting %d: %d of 5", m_stage == 0 ? "prone" : "standing", m_stage + 1, hits );
        }
        break;
    }
    case PhaseE::RETURN:
    {
        m_time += dt;
        if ( push ) strokeFelt( side );
        ski( false, 0.0f, dt );
        m_v = std::max( m_v, std::min( 3.0f, 1.0f + 2.5f * m_phaseTime ) );   // off the mat from standing
        m_tuck = false;
        const float d = std::max( Vector3Distance( m_from, m_to ), 0.1f );
        const float u = std::min( 1.0f, Vector3Distance( m_from, m_pos ) / d + m_v * dt / d );
        m_pos = Vector3Lerp( m_from, m_to, u );
        if ( u >= 1.0f )
        {
            m_phaseTime = 0.0f;
            if ( m_loopsLeft > 0 )
            {
                m_phase = PhaseE::LOOP;
                m_s = 0.0f;
            }
            else
            {
                m_phase = PhaseE::SKI;
                m_s = m_rejoinAt;
                splitPoint( 2 * m_stage + 1 );
            }
        }
        break;
    }
    case PhaseE::LOOP:
    {
        m_time += dt;
        if ( push ) strokeFelt( side );
        ski( false, 0.0f, dt );
        m_s += m_v * dt;
        m_tuck = false;
        if ( m_s >= LoopLength * m_loopsLeft )
        {
            m_loopsLeft = 0;
            m_phase = PhaseE::RETURN;
            m_phaseTime = 0.0f;
            m_from = atLoop( m_s ).m_pos;
            m_pos = m_from;
            m_to = at( m_rejoinAt ).m_pos;
        }
        break;
    }
    case PhaseE::FINISHED:
        m_v = approach( m_v, 0.0f, 2.5f, dt );
        m_pulse += ( 110.0f - m_pulse ) * 0.05f * dt;
        if ( m_phaseTime > 1.5f && action )
        {
            if ( m_race.finished() && m_event )
            {
                m_eventOver = true;   // the winter games go on with the medals
                m_done = true;
            }
            else if ( m_race.finished() )
                newRace();
            else
            {
                m_human = m_race.humanUp();
                m_suit = m_human == 0 ? ( m_design > 0 ? design( m_design ).m_suitA : Color{ 30, 90, 210, 255 } ) : Color{ 200, 32, 40, 255 };
                reset();
            }
            if ( !m_done ) commentary().raceStart( m_race, m_human );
        }
        break;
    }
    // The stride's rhythm without looking at the bar: a light tick on the pad when the window opens, once a stride
    // (not in the tuck, not for the computer).
    const bool striding = ( m_phase == PhaseE::SKI && !m_tuck ) || m_phase == PhaseE::LOOP || m_phase == PhaseE::RETURN;
    if ( m_sinceStroke < beat() - m_window )
        m_windowFelt = false;
    else if ( !m_windowFelt )
    {
        m_windowFelt = true;
        if ( striding && !m_demo ) rumble( 0.0f, 0.3f, 0.06f );
    }

    // Where the athlete is and where he faces.
    if ( m_phase == PhaseE::SKI || m_phase == PhaseE::START )
    {
        const PointS p = at( m_phase == PhaseE::START ? -6.0f : m_s );
        m_pos = p.m_pos;
        m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    }
    else if ( m_phase == PhaseE::LOOP )
    {
        const PointS p = atLoop( m_s );
        m_pos = p.m_pos;
        m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    }
    else if ( m_phase == PhaseE::ARRIVE || m_phase == PhaseE::RETURN )
    {
        const Vector3 d = m_to - m_from;
        const float   want = m_phase == PhaseE::ARRIVE && Vector3Distance( m_pos, m_to ) < 4.0f ? 0.0f : std::atan2( d.x, d.z );
        float         diff = want - m_yaw;
        diff = std::atan2( std::sin( diff ), std::cos( diff ) );
        m_yaw += diff * std::min( 1.0f, 4.0f * dt );
    }
    else if ( m_phase == PhaseE::SHOOT )
        m_yaw = 0.0f;   // towards the targets (+z)
    else if ( m_phase == PhaseE::FINISHED )
    {
        const PointS p = at( m_lapLength );
        m_pos = m_pos + p.m_fwd * ( m_v * dt );
    }
    else if ( m_phase == PhaseE::TAG )
    {
        const PointS p = at( m_lapLength );
        m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    }
    m_tagAge += dt;
    updateMate( c.m_figure, dt );
    if ( !m_demo && ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ) ) rumbleHold( m_sour ? 0.25f : 0.0f, 0.05f * m_effort );

    // The crowd, the snow, the sound.
    const bool inStadium = std::fabs( m_pos.x ) < m_half + 20.0f && m_pos.z > -30.0f && m_pos.z < 90.0f;
    const float want = m_phase == PhaseE::FINISHED || m_phase == PhaseE::TAG ? 1.0f : m_phase == PhaseE::SHOOT ? 0.1f : inStadium ? 0.6f : 0.25f;
    m_cheer = approach( m_cheer, want, 1.5f, dt );
    updateAthlete( c.m_figure, dt );
    updateCamera( dt );
    if ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ) m_fans.react( m_pos, 0.6f );   // as the athlete passes
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    {
        // The people at the edge: the starter's arm through the wait and down at the go; the coaches at the scopes
        // up and clapping at a clean series.
        SidelineCueS cue;
        cue.m_focus = m_pos;
        cue.m_excite = m_phase == PhaseE::START                              ? 0.6f
                       : m_phase == PhaseE::SKI && m_lapNo == 0 && m_s < 80.0f ? 1.0f
                                                                               : 0.1f;
        cue.m_signal = m_phase == PhaseE::START && !m_drill ? std::min( m_phaseTime / 2.5f, 0.99f )
                       : m_phase == PhaseE::SKI && m_lapNo == 0 && m_phaseTime < 2.5f ? 1.0f + m_phaseTime : -1.0f;
        cue.m_between = false;
        m_people.update( c.m_figure, cue, m_cam.position, dt );
        int hits = 0;
        for ( bool h : m_rg.m_hit ) hits += h ? 1 : 0;
        const bool atRange = m_phase == PhaseE::ARRIVE || m_phase == PhaseE::SHOOT;
        cue.m_excite = m_phase == PhaseE::SHOOT && m_rg.m_shots >= 5 && hits == 5 ? 1.0f : atRange ? 0.5f : 0.15f;
        cue.m_signal = -1.0f;
        m_rangePeople.update( c.m_figure, cue, m_cam.position, dt );
    }
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float fast = clampf( m_v / 14.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + 0.35f * fast * fast, 0.3f + 0.4f * fast );
    c.m_audio.setSkis( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ? 0.12f + 0.3f * fast : 0.0f, 0.0f );
    c.m_audio.setCrowd( inStadium ? 0.45f : 0.15f, m_cheer );
}

void Biathlon::updateAthlete( const Figure &figure, float dt )
{
    // What the athlete does, for his figure: the act, the stride, the slope and the bend under him, the effort, the
    // range's stage, the line ahead.
    BiathleteInS in;
    in.m_pos = m_pos;
    // On the mat he stands (and lies) on its top.
    {
        const float dx = std::max( std::fabs( m_pos.x - m_mat.x ) - 0.6f, 0.0f );
        const float dz = std::max( std::fabs( m_pos.z - m_mat.z ) - 1.1f, 0.0f );
        m_onMat = approach( m_onMat, dx + dz < 0.05f ? MatTop : 0.0f, 12.0f, dt );
        in.m_pos.y += m_onMat;
    }
    in.m_yaw = m_yaw;
    in.m_body = m_body;
    in.m_actTime = m_phaseTime;
    in.m_v = m_v;
    in.m_sinceStroke = m_sinceStroke;
    in.m_beat = beat();
    in.m_side = m_side;
    in.m_strokes = m_strokes;
    in.m_pulse = m_pulse;
    in.m_tired = m_sour ? 1.0f : clampf( ( m_pulse - 168.0f ) / 20.0f, 0.0f, 0.8f );
    in.m_ready = m_ready;
    in.m_upAt = m_upAt;
    in.m_upTime = upTime();
    in.m_shots = m_rg.m_shots;
    in.m_sinceShot = m_flash;
    in.m_sway = m_rg.m_sway;
    in.m_holding = m_phase == PhaseE::SHOOT && m_rg.m_breath > 0.0f;
    // A fall: thrown out of the bend (its outside), sliding on along the track.
    if ( m_fallT >= 0.0f && m_phase == PhaseE::SKI )
    {
        in.m_fallT = m_fallT;
        in.m_fallUpBy = FallSeconds - 0.3f;
        in.m_fallVel = at( m_s ).m_fwd * m_fallV;
        in.m_fallSide = curveAt( m_s ) > 0.0f ? -1.0f : 1.0f;
        in.m_ground = []( const void *d, float x, float z ) { return static_cast<const Biathlon *>( d )->ground( x, z ); };
        in.m_groundOf = this;
    }
    // The bend: how the heading turns per metre along the track.
    auto bend = [&]( float s, bool loop )
    {
        const PointS a = loop ? atLoop( s - 1.5f ) : at( s - 1.5f ), b = loop ? atLoop( s + 1.5f ) : at( s + 1.5f );
        float        d = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
        d = std::atan2( std::sin( d ), std::cos( d ) );
        return d / 3.0f;
    };
    switch ( m_phase )
    {
    case PhaseE::START: in.m_act = BiathleteActE::START; break;
    case PhaseE::SKI:
        in.m_act = BiathleteActE::SKATE;
        in.m_grade = at( m_s ).m_grade;
        in.m_gradeAhead = at( m_s + 4.0f ).m_grade;
        in.m_curve = bend( m_s, false );
        in.m_tuck = m_tuck;
        if ( m_lapNo == m_laps - 1 && !( m_relay && m_leg < 3 ) ) in.m_toLine = m_lapLength - m_s;
        break;
    case PhaseE::LOOP:
        in.m_act = BiathleteActE::SKATE;
        in.m_curve = bend( m_s, true );
        break;
    case PhaseE::RETURN: in.m_act = BiathleteActE::SKATE; break;
    case PhaseE::ARRIVE:
        in.m_act = BiathleteActE::ARRIVE;
        in.m_toStop = Vector3Distance( m_pos, m_to );
        break;
    case PhaseE::SHOOT: in.m_act = m_stage == 0 ? BiathleteActE::PRONE : BiathleteActE::STANDING; break;
    case PhaseE::TAG: in.m_act = BiathleteActE::SKATE; break;
    case PhaseE::FINISHED:
    {
        in.m_act = BiathleteActE::FINISH;
        // The feelings after the race (Cheer.h) while he glides out, before he sinks to his knees: a win, a record,
        // a medal, a decent race (a poor one: only the sinking down).
        const int place = humanPlace( m_human );
        if ( !m_drill && place > 0 && ( place <= 10 || m_newBest ) )
        {
            in.m_feel = static_cast<int>( m_newBest && !m_demo ? CheerResultE::RECORD
                                          : place == 1         ? CheerResultE::WIN
                                          : place <= 3         ? CheerResultE::PODIUM
                                                               : CheerResultE::GOOD );
            in.m_feelT = m_phaseTime - 0.9f;
            in.m_feelLen = 2.8f;
        }
        break;
    }
    }
    m_athlete.update( figure, in, dt );
    m_tracks.addPair( 0, m_athlete.m_ski, m_athlete.m_world, dt > 0.0f && in.m_fallT < 0.0f, { 0.022f, 0.0f, 0.8f } );
    // The breath in the cold, harder with the pulse: just in front of the mouth, below the hat.
    const Matrix  hat = MatrixMultiply( m_athlete.m_hat, m_athlete.m_world );
    const Vector3 up = Vector3Normalize( Vector3{ m_athlete.m_world.m4, m_athlete.m_world.m5, m_athlete.m_world.m6 } );
    const Vector3 ahead = Vector3Normalize( Vector3{ m_athlete.m_world.m8, m_athlete.m_world.m9, m_athlete.m_world.m10 } );
    const Vector3 mouth = Vector3{ hat.m12, hat.m13, hat.m14 } - up * 0.17f + ahead * 0.10f;
    m_breathClouds.update( mouth, ahead, Vector3{}, clampf( ( m_pulse - 70.0f ) / 110.0f, 0.0f, 1.0f ), dt );
}

void Biathlon::updateCamera( float dt )
{
    const Vector3 fwd = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    // On the skis: the low chase camera of SpeedFeel.h: the field of view opens with the speed, the picture sways with
    // the weight from ski to ski, leans into the bends and shakes at a stumble.
    const bool chase = ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ) && !m_closeup;
    if ( chase )
    {
        if ( !m_chaseOn ) m_chase.reset();
        m_chaseOn = true;
        ChaseSpecS spec;
        spec.m_up = 1.55f;
        spec.m_back = 4.3f;
        spec.m_side = 0.5f;
        spec.m_lookAhead = 8.0f;
        spec.m_lookUp = 0.85f;
        spec.m_vSlow = 3.0f;
        spec.m_vFast = 11.0f;
        spec.m_fovSlow = 58.0f;
        spec.m_fovFast = 68.0f;
        spec.m_sway = 0.10f;
        spec.m_bank = 0.10f;
        ChaseSubjectS sub;
        sub.m_pos = m_pos;
        sub.m_fwd = fwd;
        sub.m_speed = m_v;
        sub.m_sway = m_tuck ? 0.0f : static_cast<float>( m_side ) * std::cos( clampf( m_sinceStroke / std::max( beat(), 0.3f ), 0.0f, 1.0f ) * Pi );
        const PointS a = m_phase == PhaseE::LOOP ? atLoop( m_s - 1.5f ) : at( m_s - 1.5f ), b = m_phase == PhaseE::LOOP ? atLoop( m_s + 1.5f ) : at( m_s + 1.5f );
        float        turn = std::atan2( b.m_fwd.x, b.m_fwd.z ) - std::atan2( a.m_fwd.x, a.m_fwd.z );
        turn = std::atan2( std::sin( turn ), std::cos( turn ) );
        sub.m_roll = clampf( turn * 4.0f, -0.6f, 0.6f );
        const ChaseWantS want = m_chase.follow( spec, sub, dt );
        m_chase.update( want, dt );
        m_cam = m_chase.camera();
        m_cam.position.y = std::max( m_cam.position.y, ground( m_cam.position.x, m_cam.position.z ) + 0.9f );
        m_camPos = m_cam.position;
        m_camTarget = m_cam.target;
        m_fov = m_cam.fovy;
        return;
    }
    m_chaseOn = false;
    Vector3       wantPos = m_pos - fwd * 5.5f + Vector3{ 0.0f, 2.4f, 0.0f };
    Vector3       wantTarget = m_pos + fwd * 6.0f + Vector3{ 0.0f, 0.9f, 0.0f };
    float         wantFov = 62.0f;
    float         rate = 5.0f;
    if ( m_phase == PhaseE::SHOOT && !scopeUp() )
    {
        // Getting down or up: half behind him, on him.
        wantPos = m_mat + Vector3{ 1.9f, 1.5f, -3.0f };
        wantTarget = m_mat + Vector3{ 0.0f, 0.55f, 0.3f };
        wantFov = 44.0f;
        rate = 3.0f;
    }
    else if ( m_phase == PhaseE::SHOOT || ( m_phase == PhaseE::ARRIVE && Vector3Distance( m_pos, m_mat ) < 3.5f ) )
    {
        // Behind the shooter, looking down the range at the targets.
        wantPos = m_mat + Vector3{ 0.9f, m_stage == 0 ? 1.7f : 2.1f, -4.2f };
        wantTarget = m_plates;
        wantFov = 46.0f;
        rate = 3.0f;
    }
    else if ( m_phase == PhaseE::TAG )
    {
        // Across the track from the waiting athlete, looking at the line.
        const PointS  line = at( m_lapLength );
        const Vector3 l = { -line.m_fwd.z, 0.0f, line.m_fwd.x };
        wantPos = line.m_pos - l * 8.0f - line.m_fwd * 5.0f + Vector3{ 0.0f, 1.9f, 0.0f };
        wantTarget = line.m_pos + line.m_fwd * 3.0f + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 50.0f;
        rate = 3.0f;
    }
    else if ( m_phase == PhaseE::FINISHED && m_phaseTime > 1.0f )
    {
        // Beside the line, the stands behind.
        wantPos = m_pos + Vector3{ 2.0f, 2.2f, 7.0f };
        wantTarget = m_pos + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 50.0f;
        rate = 2.0f;
    }
    if ( m_closeup )
    {
        // Close to the athlete, slowly round him, to look at the motion from every side.
        // Low at the hips when he lies or kneels.
        const Vector3 side = { fwd.z, 0.0f, -fwd.x };
        const float   orbit = m_clock * 0.35f, dist = 3.4f;
        const float   hips = std::max( 0.25f, m_athlete.m_hips );
        const bool    lying = m_phase == PhaseE::SHOOT && m_stage == 0;
        const Vector3 centre = { 0.0f, 0.0f, lying ? -0.4f : 0.0f };
        const Vector3 c = m_pos + Vector3RotateByQuaternion( centre, QuaternionFromAxisAngle( { 0, 1, 0 }, m_yaw ) );
        wantPos = c + ( side * std::cos( orbit ) - fwd * std::sin( orbit ) ) * dist;
        wantPos.y += 0.25f + hips;
        wantTarget = c + Vector3{ 0.0f, hips * 0.9f, 0.0f };
        wantFov = 42.0f;
        rate = 30.0f;
    }
    wantPos.y = std::max( wantPos.y, ground( wantPos.x, wantPos.z ) + ( m_closeup ? 0.35f : 1.2f ) );
    m_camPos = approach3( m_camPos, wantPos, rate, dt );
    m_camTarget = approach3( m_camTarget, wantTarget, rate * 1.4f, dt );
    m_fov = approach( m_fov, wantFov, 2.0f, dt );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Biathlon::drawAthlete( SportContextS &c, const Biathlete &a, int body, Color suit, int bib, bool rifle,
                            const LooksS &looks )
{
    Renderer &r = c.m_renderer;
    if ( !c.m_figure.ready() || a.m_bones.empty() ) return;
    const Matrix &world = a.m_world;
    r.setSuit( suit, { 245, 245, 245, 255 }, { 30, 32, 40, 255 } );
    const SkinModel &m = c.m_figure.body( body );
    // The start number on the bib (not in the shadow map: it needs no colours).
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
        if ( r.inShadowPass() )
            r.drawSkinned( m.m_body.meshes[i], material, a.m_bones.data(), static_cast<int>( a.m_bones.size() ), world );
        else
            r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, bib, "", body == 1 ), a.m_bones.data(), static_cast<int>( a.m_bones.size() ), world );
    }
    drawFace( r, m, a.m_bones.data(), static_cast<int>( a.m_bones.size() ), world, looks );
    const Matrix hat = MatrixMultiply( MatrixScale( 0.93f, 0.74f, 0.97f ), MatrixMultiply( a.m_hat, world ) );
    r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, hat, suit );
    const Color skiCol = { 52, 54, 64, 255 };   // dark, to stand out on the snow
    for ( int k = 0; k < 2; ++k )
    {
        r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( a.m_ski[k], world ), skiCol );
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( a.m_pole[k], world ) );
    }
    if ( rifle ) r.draw( m_rifle, SurfaceE::PLAIN, MatrixMultiply( a.m_rifle, world ) );   // none in the Nordic
    for ( int k = 0; k < a.m_strapCount && rifle; ++k ) r.draw( m_strap, SurfaceE::PLAIN, MatrixMultiply( a.m_straps[k], world ) );
}

void Biathlon::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    const Vector3 fwd = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the snow.
    auto scene = [&]( bool shadow )
    {
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_track, SurfaceE::PISTE );
    if ( m_trees.vertexCount ) r.draw( m_trees, SurfaceE::TREE );
    if ( m_resort ) m_dress.draw( r );
    r.draw( m_stadium, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    m_fans.draw( r, c.m_figure );
    m_people.draw( r, c.m_figure );
    m_rangePeople.draw( r, c.m_figure );
    m_tv.draw( r );
    // The player's targets: black, white once down.
    for ( int i = 0; i < 5; ++i )
    {
        const Vector3 p = m_plates + Vector3{ -target( i ).x * 0.001f, 0.0f, -0.03f };
        const Matrix  t = MatrixMultiply( MatrixScale( 0.0575f, 0.0575f, 1.0f ), MatrixTranslate( p.x, p.y, p.z ) );
        r.draw( m_disc, SurfaceE::GLOW, t, m_rg.m_hit[i] ? Color{ 160, 160, 160, 255 } : Color{ 10, 10, 12, 255 } );
    }
    // The athlete: the body, the hat, the skis on the boots, the poles (in the fists or on the snow), the rifle, the
    // sling; in the relay the next one waiting at the line.
    drawAthlete( c, m_athlete, m_body, m_suit, m_race.racerOf( m_human ) + 1, !m_nordic );
    if ( m_relay && m_leg < 3 && ( m_phase == PhaseE::TAG || ( m_phase == PhaseE::SKI && m_lapNo == m_laps - 1 && m_s > m_rangeAt - 60.0f ) ) )
        drawAthlete( c, m_mate, m_leg + 1 < 2 ? 1 : 0, m_suit, m_race.racerOf( m_human ) + 1, false );
    if ( !shadow ) m_tracks.draw( m_cam, m_light );
    if ( !shadow ) m_breathClouds.draw( m_cam, m_light );
    if ( !shadow ) m_snowfall.draw( m_cam );
    };
    // The mountains painted round the horizon (no far terrain here: their foot at about the horizon, in the haze):
    // the moor before the foothills, the spruce valley before the fells of the north, the alp under high peaks.
    static constexpr int Panoramas[] = { P_PREALPS, P_NORDIC, P_ALPINE };
    if ( m_resort )
        r.setPanorama( m_resort->m_panorama, ground( 0.0f, 0.0f ) + 30.0f, m_resort->m_panoramaTurn );
    else
        r.setPanorama( Panoramas[m_index % 3], ground( 0.0f, 0.0f ) + 30.0f, 0.6f + 1.3f * m_index );
    r.shadowPass( m_phase == PhaseE::SHOOT ? m_mat : m_pos + fwd * 6.0f, 40.0f, m_light, [&]() { scene( true ); } );
    m_tv.capture( r, m_cam, m_pos, m_light, m_clock, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( -5000.0f, 5000.0f, 5000.0f, 400.0f );
    r.setFloods( m_floods );
    r.setSnowWear( 0.28f + 0.12f * static_cast<float>( m_lapNo ) );
    r.setShadow( m_pos + Vector3{ 0.0f, 0.7f, 0.0f }, fwd, { 1.2f, 0.45f }, m_phase == PhaseE::SHOOT && m_stage == 0 ? 0.0f : 0.45f );
    // The speed: the snow's structure streams past, a blur towards the edges from about 30 km/h (subtle, never a smear).
    const bool racing = ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ) && !m_closeup;
    if ( racing ) r.setSnowStreaks( snowStreaks( m_v, 3.0f, 12.0f ) );
    scene( false );
    if ( racing ) r.setMotionBlur( speedBlur( m_v, 8.0f, 14.0f, 0.28f ) );
    r.end();
    if ( scopeUp() ) drawScope( c, m_closeup );
    drawHud( c );
}

void Biathlon::drawScope( SportContextS &c, bool inset )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Vector2 mid = inset ? Vector2{ w - h * 0.2f, h * 0.36f } : Vector2{ w * 0.5f, h * 0.47f };
    const float   R = h * ( inset ? 0.15f : 0.36f ), k = R / 430.0f;   // pixels per millimetre on the plate
    // Dark round the scope's circle (or only a rim, small in the corner); inside it the plate, the targets, the
    // crosshair.
    if ( inset )
        DrawRing( mid, R, R + 6.0f * s, 0.0f, 360.0f, 72, { 6, 8, 12, 235 } );
    else
        DrawRing( mid, R, std::max( w, h ), 0.0f, 360.0f, 72, { 6, 8, 12, 235 } );
    DrawCircleV( mid, R, { 200, 206, 214, 255 } );
    DrawRectangleRec( { mid.x - 380 * k, mid.y - 120 * k, 760 * k, 240 * k }, { 245, 245, 247, 255 } );
    for ( int i = 0; i < 5; ++i )
    {
        const Vector2 p = { mid.x + target( i ).x * k, mid.y - target( i ).y * k };
        if ( m_rg.m_hit[i] )
        {
            DrawCircleV( p, 57.5f * k, { 250, 250, 250, 255 } );
            DrawRing( p, 54.0f * k, 57.5f * k, 0, 360, 48, { 20, 20, 24, 255 } );
        }
        else
        {
            DrawCircleV( p, 57.5f * k, { 16, 16, 20, 255 } );
            if ( m_stage == 0 ) DrawRing( p, 21.5f * k, 22.5f * k, 0, 360, 48, { 90, 90, 96, 255 } );   // the prone hit zone
        }
    }
    const Vector2 x = { mid.x + ( m_rg.m_aim.x + m_rg.m_sway.x ) * k, mid.y - ( m_rg.m_aim.y + m_rg.m_sway.y ) * k };
    const Color   cross = m_rg.m_breath > 0.0f && m_rg.m_breath < 4.0f ? Color{ 40, 170, 80, 255 } : Color{ 200, 30, 30, 255 };
    DrawLineEx( { x.x - 40 * s, x.y }, { x.x - 8 * s, x.y }, 2.5f * s, cross );
    DrawLineEx( { x.x + 8 * s, x.y }, { x.x + 40 * s, x.y }, 2.5f * s, cross );
    DrawLineEx( { x.x, x.y - 40 * s }, { x.x, x.y - 8 * s }, 2.5f * s, cross );
    DrawLineEx( { x.x, x.y + 8 * s }, { x.x, x.y + 40 * s }, 2.5f * s, cross );
    DrawRing( x, hitRadius() * k - 1.5f * s, hitRadius() * k + 1.0f * s, 0, 360, 48, { cross.r, cross.g, cross.b, 120 } );
    if ( m_flash >= 0.0f && m_flash < 0.7f )
        c.m_ui.text( m_rg.m_lastHit ? L( "Treffer", "Hit" ) : L( "Fehler", "Miss" ), mid.x, mid.y + R + 12 * s, 34 * s,
                     m_rg.m_lastHit ? goodColor() : badColor(), AlignE::CENTER );
    // The breath meter.
    const float held = m_rg.m_breath > 0.0f ? clampf( m_rg.m_breath / 4.0f, 0.0f, 1.0f ) : 0.0f;
    DrawRectangleRec( { mid.x + R + 30 * s, mid.y - 90 * s, 14 * s, 180 * s }, { 20, 24, 34, 200 } );
    DrawRectangleRec( { mid.x + R + 30 * s, mid.y + 90 * s - 180 * s * ( 1.0f - held ), 14 * s, 180 * s * ( 1.0f - held ) },
                      m_rg.m_breath >= 4.0f ? badColor() : Color{ 120, 200, 255, 255 } );
    if ( inset ) return;
    // One task: fire as the ring closes (the sway is calmest then). The breath held calms it further; the game holds it
    // for the beginner.
    const float until = m_rg.until();
    const float rx = mid.x + R + 120 * s, ry = mid.y;
    CueS        cue;
    cue.m_centre = { rx, ry };
    cue.m_scale = s * 1.4f;
    cue.m_until = clampf( until, -0.3f, 1.0f );
    cue.m_lead = 1.0f;
    const CueWindowS cw = cueWindow( m_difficulty );
    cue.m_perfect = cw.m_perfect;
    cue.m_late = cw.m_good;
    c.m_ui.panel( { rx - 78 * s, ry - 96 * s, 156 * s, 214 * s }, Color{ 10, 18, 34, 150 } );
    if ( until < 1.0f && until > -0.35f && m_rg.m_wait < 0.3f ) drawCue( cue );
    drawCueGlyph( c.m_ui, cue.m_centre, s * 1.2f, actionName( c.m_gamepad, c.m_settings ), until < 0.5f && until > -0.3f, 72.0f );
    c.m_ui.text( L( "Schuss", "Shot" ), rx, ry + 52 * s, 18 * s, { 190, 200, 215, 255 }, AlignE::CENTER );
    if ( m_shotAge < 1.2f ) drawCueVerdict( c.m_ui, m_shotVerdict, m_shotAge, rx, ry - 92 * s, s * 1.1f );
    if ( m_drill ) return;   // the drill's list stands there
    const float lx = mid.x - R - 120 * s;
    c.m_ui.panel( { lx - 78 * s, ry - 96 * s, 156 * s, 214 * s }, Color{ 10, 18, 34, 150 } );
    drawCueGlyph( c.m_ui, { lx, ry }, s * 1.2f, m_rg.m_autoBreath ? std::string( "~" ) : secondName( c.m_gamepad, c.m_settings ), m_rg.m_breath > 0.0f, 72.0f );
    c.m_ui.text( m_rg.m_autoBreath ? L( "Luft: automatisch", "breath: automatic" ) : L( "Luft anhalten", "hold breath" ), lx, ry + 52 * s, 17 * s,
                 { 190, 200, 215, 255 }, AlignE::CENTER );
    if ( m_rg.m_mode != AimModeE::LINED_UP )
        c.m_ui.text( m_rg.m_mode == AimModeE::NUDGED ? L( "Stick: nachf\xC3\xBChren", "stick: nudge" ) : L( "Stick: zielen", "stick: aim" ), lx, ry + 78 * s, 17 * s,
                     { 190, 200, 215, 255 }, AlignE::CENTER );
}

void Biathlon::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       accent = { 255, 196, 40, 255 }, good = goodColor(), bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float       best = m_nordic ? nordicBest( c.m_settings, m_index ) : c.m_settings.best( "biathlon", m_spec.m_name ).m_time;

    ui.panel( { 24 * s, 24 * s, 420 * s, 84 * s }, glass );
    ui.text( std::string( m_nordic ? L( "Nordische Kombination \xC2\xB7 ", "Nordic combined \xC2\xB7 " ) : "Biathlon \xC2\xB7 " ) + m_spec.m_name, 40 * s, 32 * s,
             28 * s, ink );
    std::string sub = std::string( L( "Runde ", "Lap " ) ) + std::to_string( std::min( m_lapNo + 1, m_laps ) ) + " / " + std::to_string( m_laps );
    if ( m_relay ) sub = std::string( L( "Etappe ", "Leg " ) ) + std::to_string( m_leg + 1 ) + " / 4  \xC2\xB7  " + sub;
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    if ( !m_nordic ) sub += std::string( L( "  \xC2\xB7  Fehler ", "  \xC2\xB7  misses " ) ) + std::to_string( m_misses );
    if ( best > 0.0f ) sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    // The drill: its name instead of the lap; its stages in a list beside the scope (after the tenth the summary).
    const std::string drillName = std::string( L( "Training: Schie\xC3\x9F" "en ", "Training: shooting " ) ) + "\xC3\x97" "10";
    if ( m_drill ) sub = drillName;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );
    const bool summary = m_drill && m_phase == PhaseE::START && m_drillSeries.full();
    if ( m_drill && !summary ) drawDrillList( ui, 24 * s, 120 * s, 320 * s, L( "Treffer", "Hits" ), m_drillSeries, m_drillLook >= 0.0f );
    if ( summary )
    {
        const DrillTryS  &top = m_drillSeries.tries()[m_drillSeries.best( false )];
        const std::string back = c.m_gamepad ? "B" : "Esc";
        drawDrillSummary( ui, drillName, m_drillSeries, std::string( L( "Bester Versuch: ", "Best try: " ) ) + top.m_text,
                          std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_drillSeries.mean(), 1 ) + L( " Treffer", " hits" ),
                          std::string( L( "Fehlerfrei: ", "Clean: " ) ) + std::to_string( m_drillSeries.perfect() ) + L( " von ", " of " ) +
                              std::to_string( DrillTries ),
                          act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ) );
        return;
    }
    ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
    ui.text( raceTime( m_time ), w - 134 * s, 30 * s, 48 * s, ink, AlignE::CENTER );

    if ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP || m_phase == PhaseE::RETURN || m_phase == PhaseE::ARRIVE )
    {
        // The pulse, the effort, the speed; what is ahead.
        const float px = 24 * s, py = h - 128 * s;
        ui.panel( { px, py, 330 * s, 104 * s }, glass );
        const Color pc = m_sour ? bad : m_pulse > 175.0f ? accent : good;
        ui.text( number( m_pulse, 0 ) + L( " Puls", " bpm" ), px + 16 * s, py + 8 * s, 34 * s, pc );
        if ( m_sour ) ui.text( L( "\xC3\x9C" "bers\xC3\xA4uert!", "Gone sour!" ), px + 190 * s, py + 16 * s, 22 * s, bad );
        // A sharp downhill bend ahead that would throw the tuck: the warning, blinking.
        if ( m_bendWarn && m_phase == PhaseE::SKI )
        {
            Color warn = bad;
            warn.a = static_cast<unsigned char>( 255.0f * ( 0.65f + 0.35f * std::sin( m_clock * 12.0f ) ) );
            ui.text( L( "Scharfe Kurve \xE2\x80\x93 aufrichten!", "Sharp bend \xE2\x80\x93 stand up!" ), w * 0.5f, h * 0.3f, 46 * s, warn, AlignE::CENTER );
        }
        // The rhythm: the bar runs from the last push; in its green part the next one gives most. The arrow shows
        // the side the weight goes to next.
        const float T = beat(), span = T * 1.5f, bx = px + 40 * s, bw = 250 * s, by = py + 58 * s;
        DrawRectangleRec( { bx, by, bw, 14 * s }, { 30, 36, 50, 220 } );
        DrawRectangleRec( { bx + bw * ( T - m_window ) / span, by, bw * 2.0f * m_window / span, 14 * s },
                          Color{ goodColor().r, goodColor().g, goodColor().b, 230 } );
        if ( !m_tuck )
            DrawRectangleRec( { bx + bw * std::min( m_sinceStroke / span, 1.0f ) - 2 * s, by - 4 * s, 4 * s, 22 * s }, ink );
        const bool  right = m_side != 1;
        const float ax = right ? bx + bw + 16 * s : bx - 16 * s, ay = by + 7 * s, d = right ? 1.0f : -1.0f;
        DrawTriangle( { ax + d * 10 * s, ay }, { ax - d * 6 * s, ay - ( right ? 9 : -9 ) * s }, { ax - d * 6 * s, ay + ( right ? 9 : -9 ) * s },
                      m_sinceStroke > T - m_window ? good : dim );
        // The Nordic combined: the same rhythm as a ring that closes round the side to push to, with the verdict's word
        // (a tap in the green is "Perfekt!"): one clear task, the timing.
        if ( m_phase == PhaseE::SKI && !m_tuck && m_tagUntil > 1.7f && m_fallT < 0.0f )
        {
            CueS cue;
            cue.m_centre = { w * 0.5f, h * 0.2f };
            cue.m_scale = s * 1.5f;
            cue.m_until = clampf( T - m_sinceStroke, -0.3f, 1.0f );
            cue.m_lead = 0.7f;
            cue.m_perfect = m_window;
            cue.m_late = m_window + 0.12f;
            ui.panel( { w * 0.5f - 120 * s, h * 0.2f - 66 * s, 240 * s, 150 * s }, Color{ 10, 18, 34, 130 } );
            drawCue( cue );
            drawCueGlyph( ui, cue.m_centre, s * 1.1f, right ? ">" : "<", m_sinceStroke > T - m_window - 0.25f, 64.0f );
            ui.text( right ? L( "rechts", "right" ) : L( "links", "left" ), w * 0.5f, h * 0.2f + 36 * s, 17 * s, dim, AlignE::CENTER );
            if ( m_strokeFlash >= 0.0f ) drawCueVerdict( ui, m_cueStroke, m_strokeFlash, w * 0.5f, h * 0.2f - 62 * s, s * 1.2f );
        }
        if ( m_relay && m_phase == PhaseE::SKI && m_tagUntil < 1.7f && !m_tagged )
        {
            // The tag: tap as the ring closes, as he reaches the line.
            CueS cue;
            cue.m_centre = { w * 0.5f, h * 0.2f };
            cue.m_scale = s * 1.5f;
            cue.m_until = clampf( m_tagUntil, -0.3f, 1.0f );
            cue.m_lead = 1.0f;
            const CueWindowS cw = cueWindow( m_difficulty );
            cue.m_perfect = cw.m_perfect;
            cue.m_late = cw.m_good;
            ui.panel( { w * 0.5f - 120 * s, h * 0.2f - 66 * s, 240 * s, 150 * s }, Color{ 10, 18, 34, 130 } );
            drawCue( cue );
            drawCueGlyph( ui, cue.m_centre, s * 1.1f, act, m_tagUntil < 0.7f, 64.0f );
            ui.text( L( "Abklatschen!", "Tag!" ), w * 0.5f, h * 0.2f + 36 * s, 19 * s, accent, AlignE::CENTER );
        }
        std::string state = m_tuck ? L( "Hocke", "tuck" ) : L( "Rhythmus", "rhythm" );
        Color       stateCol = dim;
        if ( !m_tuck && m_strokeFlash >= 0.0f && m_strokeFlash < 0.5f )
        {
            state = m_timing == 0    ? L( "Im Takt!", "On the beat!" )
                    : m_timing < 0   ? L( "Zu fr\xC3\xBC" "h", "Too early" )
                    : m_timing == 1  ? L( "Zu sp\xC3\xA4t", "Too late" )
                                     : L( "Gleicher Ski!", "Same ski twice!" );
            stateCol = m_timing == 0 ? good : accent;
        }
        ui.text( state, px + 16 * s, py + 76 * s, 18 * s, stateCol );
        ui.text( number( m_v * 3.6f, 0 ) + " km/h", px + 314 * s, py + 76 * s, 18 * s, dim, AlignE::RIGHT );
        std::string ahead;
        if ( m_phase == PhaseE::LOOP )
            ahead = std::string( L( "Strafrunde ", "penalty loop " ) ) + std::to_string( static_cast<int>( m_s / LoopLength ) + 1 ) + " / " +
                    std::to_string( m_loopsLeft );
        else if ( m_phase == PhaseE::SKI )
            ahead = number( toGo(), 0 ) + ( m_lapNo < m_shootLaps ? std::string( L( " m zum Schie\xC3\x9F" "stand", " m to the range" ) )
                                            : m_nordic && m_lapNo < m_laps - 1 ? std::string( L( " m bis Runde ", " m to lap " ) ) + std::to_string( m_lapNo + 2 )
                                            : m_relay && m_leg < 3 ? std::string( L( " m zur Wechselzone", " m to the tag zone" ) )
                                                                   : std::string( L( " m ins Ziel", " m to the finish" ) ) );
        if ( !ahead.empty() )
        {
            ui.panel( { w * 0.5f - 170 * s, h - 76 * s, 340 * s, 50 * s }, glass );
            ui.text( ahead, w * 0.5f, h - 66 * s, 26 * s, ink, AlignE::CENTER );
        }
    }
    if ( m_phase == PhaseE::SHOOT )
    {
        const std::string kind = m_stage == 0 ? L( "Liegend", "Prone" ) : L( "Stehend", "Standing" );
        ui.text( kind + "  \xC2\xB7  " + std::to_string( std::min( m_rg.m_shots + 1, m_rg.m_rounds ) ) + " / " + std::to_string( m_rg.m_rounds ) +
                     ( m_rg.spare() && !m_rg.over() ? std::string( L( "  \xC2\xB7  Reserve-Patrone", "  \xC2\xB7  spare round" ) ) : std::string() ),
                 w * 0.5f, 26 * s, 34 * s, ink, AlignE::CENTER );
        if ( m_drill && m_drillLook >= 0.0f && m_drillSeries.count() > 0 )
        {
            // The stage's hits, under the scope where the shots' flash was, until the next stage begins.
            const DrillTryS &t = m_drillSeries.tries().back();
            ui.text( std::to_string( static_cast<int>( t.m_value ) ) + L( " von 5 getroffen", " of 5 hit" ), w * 0.5f, h * 0.83f + 12 * s,
                     34 * s, t.m_perfect ? good : accent, AlignE::CENTER );
        }
        ui.text( act + L( ": Schuss, wenn sich der Ring schlie\xC3\x9Ft   \xC2\xB7   ", ": fire as the ring closes   \xC2\xB7   " ) + secondName( c.m_gamepad, c.m_settings ) +
                     L( " halten: Luft anhalten", " held: hold your breath" ) +
                     ( c.m_gamepad ? "   \xC2\xB7   " + triggerName( true ) + L( " halb: Luft anhalten, ganz durch: Schuss", " half: hold your breath, through: fire" )
                                   : std::string() ),
                 w * 0.5f, h - 44 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( number( m_pulse, 0 ) + L( " Puls", " bpm" ), 40 * s, h - 60 * s, 30 * s, m_pulse > 150.0f ? accent : good );
    }
    if ( m_phase == PhaseE::START )
    {
        ui.panel( { w * 0.5f - 340 * s, h - 250 * s, 680 * s, 190 * s }, glass );
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        ui.text( who + act + L( ": Start", ": start" ), w * 0.5f, h - 236 * s, 30 * s, ink, AlignE::CENTER );
        if ( m_drill )
        {
            ui.text( L( "Training: zehn Schie\xC3\x9F" "einlagen, liegend und stehend im Wechsel \xE2\x80\x93 die Treffer z\xC3\xA4hlen.",
                        "Training: ten stages at the range, prone and standing in turn \xE2\x80\x93 the hits count." ),
                     w * 0.5f, h - 186 * s, 20 * s, dim, AlignE::CENTER );
            ui.text( secondName( c.m_gamepad, c.m_settings ) + L( " halten: Luft anhalten   \xC2\xB7   ", " held: hold your breath   \xC2\xB7   " ) + act +
                         L( ": Schuss, wenn sich der Ring schlie\xC3\x9Ft", ": fire as the ring closes" ),
                     w * 0.5f, h - 152 * s, 20 * s, dim, AlignE::CENTER );
            return;
        }
        ui.textIn( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
                     L( " links und rechts im Wechsel: im Laufrhythmus abdr\xC3\xBC" "cken, wenn der Balken gr\xC3\xBCn ist   \xC2\xB7   zur\xC3\xBC" "ck: Hocke",
                        " left and right in turn: push off in the stride's rhythm, when the bar is green   \xC2\xB7   back: tuck" ),
                 w * 0.5f, h - 186 * s, 20 * s, 640 * s, dim, AlignE::CENTER );
        if ( m_nordic )
        {
            // The pursuit: the start behind the jumping's winner.
            const float delay = m_human < static_cast<int>( m_pursuit.m_humanDelays.size() ) ? m_pursuit.m_humanDelays[m_human] : 0.0f;
            const int   place = m_human < static_cast<int>( m_pursuit.m_humanPlaces.size() ) ? m_pursuit.m_humanPlaces[m_human] : 0;
            ui.text( std::string( L( "Verfolgung: nach dem Springen Platz ", "Pursuit: after the jumping place " ) ) + std::to_string( place ) +
                         ( delay > 0.05f ? std::string( L( ", Start mit +", ", start at +" ) ) + raceClock( delay ) : std::string( L( ", du startest als Erster", ", you start first" ) ) ),
                     w * 0.5f, h - 152 * s, 22 * s, accent, AlignE::CENTER );
        }
        else if ( m_relay )
        {
            // The legs the player skis: left and right choose. Spare rounds, the tag at the line.
            static const char *const legDe[5] = { "Schlussetappe (4)", "Etappe 3", "Etappe 2", "Startetappe (1)", "alle vier Etappen" };
            static const char *const legEn[5] = { "the anchor leg (4)", "leg 3", "leg 2", "the first leg (1)", "all four legs" };
            ui.text( std::string( L( "Mixed-Staffel: du l\xC3\xA4ufst ", "Mixed relay: you ski " ) ) + L( legDe[m_legChoice], legEn[m_legChoice] ) +
                         ( m_demo || m_time > 0.0f ? "" : L( "     \xE2\x97\x84 \xE2\x96\xBA w\xC3\xA4hlen", "     \xE2\x97\x84 \xE2\x96\xBA to choose" ) ),
                     w * 0.5f, h - 152 * s, 22 * s, accent, AlignE::CENTER );
            ui.text( L( "Drei Reserve-Patronen je Schie\xC3\x9F" "en, einzeln geladen. Am Ende der Etappe: Abklatschen, wenn sich der Ring schlie\xC3\x9Ft.",
                        "Three spare rounds a stage, loaded one by one. At the end of the leg: tag as the ring closes." ),
                     w * 0.5f, h - 120 * s, 18 * s, dim, AlignE::CENTER );
        }
        else
            ui.text( L( "Zweimal schie\xC3\x9F" "en: liegend, dann stehend. Jeder Fehler: eine Strafrunde von 75 m.",
                        "Shoot twice: prone, then standing. Every miss: a penalty loop of 75 m." ),
                     w * 0.5f, h - 152 * s, 20 * s, dim, AlignE::CENTER );
        const std::vector<int> order = m_race.standings();
        const float            lead = m_race.leaderAfter( 0 );
        if ( lead > 0.0f && !order.empty() )
            ui.text( std::string( L( "Zu schlagen: ", "To beat: " ) ) + raceClock( lead ) + "  (" + m_race.field()[order[0]].m_name + ")", w * 0.5f,
                     h - 110 * s, 24 * s, accent, AlignE::CENTER );
    }
    if ( m_phase == PhaseE::FINISHED && m_phaseTime > 1.0f )
    {
        const float pw = 420 * s, tw = 600 * s, gap = 24 * s, ph = 470 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = h * 0.5f - ph * 0.5f, cx = px + pw * 0.5f;
        const TvReveal reveal( "biathlon:race", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        if ( m_players > 1 ) ui.text( Race::humanName( m_human, m_players ), cx, py + 16 * s, 26 * s, dim, AlignE::CENTER );
        ui.text( raceClock( m_time ), cx, py + 54 * s, 60 * s, m_newBest ? accent : ink, AlignE::CENTER );
        if ( m_newBest ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, py + 126 * s, 24 * s, accent, AlignE::CENTER );
        const int place = m_race.place( m_human );
        if ( place > 0 )
        {
            static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
            static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
            std::string line = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
            if ( place <= 3 && m_race.finished() ) line += "  \xC2\xB7  " + std::string( L( medalDe[place - 1], medalEn[place - 1] ) );
            ui.text( line, cx, py + 168 * s, 36 * s, place <= 3 ? accent : ink, AlignE::CENTER );
        }
        const int shots = m_relay ? 10 * ( m_lastLeg - m_firstLeg + 1 ) : 10;
        ui.text( std::to_string( shots - m_misses ) + L( " von ", " of " ) + std::to_string( shots ) + L( " getroffen", " hit" ), cx, py + 232 * s, 24 * s,
                 m_misses == 0 ? good : dim, AlignE::CENTER );
        if ( m_relay && m_tagLoss > 0.0f )
            ui.text( std::string( L( "Wechsel kosteten ", "tags cost " ) ) + number( m_tagLoss, 1 ) + " s", cx, py + 300 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( std::string( L( "h\xC3\xB6" "chster Puls ", "highest pulse " ) ) + number( m_maxPulse, 0 ), cx, py + 266 * s, 22 * s, dim,
                 AlignE::CENTER );
        m_race.draw( ui, { px + pw + gap, py, tw, ph }, m_race.finished() ? L( "Ergebnis", "Result" ) : L( "Zwischenstand", "Standings" ) );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        const std::string next = m_race.finished()
                                     ? ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" ) )
                                     : act + ": " + Race::humanName( m_race.humanUp(), m_players ) + L( " ist dran", "'s turn" );
        drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 26 * s );
    }
}

}   // namespace coldgold
