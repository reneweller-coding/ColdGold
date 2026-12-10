/**
 * @file Biathlon.cpp
 * @brief Biathlon: the course, the athlete on the skis and at the range, the scope, the race.
 * @author Rene Weller
 */
#include "Biathlon.h"

#include "Achievements.h"

#include "Downhill.h"
#include "Lang.h"
#include "Steam.h"
#include "Physics.h"
#include "Props.h"
#include "Rumble.h"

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
constexpr float TuckCdA = 0.24f;         ///< ... in the tuck
constexpr float AirRho = 1.15f;          ///< air density (kg/m^3)
constexpr int   Laps = 3;                ///< laps of the race
constexpr float LoopLength = 75.0f;      ///< one penalty loop (m)
constexpr float LapLength = 750.0f;      ///< one lap (m)
constexpr float MissCost = 13.5f;        ///< seconds a penalty loop costs the field

/**
 * @brief The rifle on the athlete's back: along the spine (from the pelvis to the neck), a little across it, the
 *        barrel over the right shoulder.
 * @param[in] m  the body
 * @param[in] a  its pose
 * @return the rifle's matrix in the body's space (the rifle along its +z)
 */
Matrix carried( const SkinModel &m, const std::vector<Transform> &a )
{
    const int pelvis = m.bone( "pelvis" ), neck = m.bone( "neck_01" );
    if ( pelvis < 0 || neck < 0 ) return MatrixTranslate( 0.0f, 1.0f, -0.2f );
    const Vector3 lo = a[pelvis].translation, hi = a[neck].translation;
    Vector3       up = Vector3Normalize( hi - lo );
    // Its back: away from the chest, which faces the model's +z turned with the spine.
    Vector3 back = Vector3Normalize( Vector3CrossProduct( up, { 1.0f, 0.0f, 0.0f } ) );
    if ( back.z > 0.0f ) back = back * -1.0f;
    const Vector3 along = Vector3Normalize( up + Vector3{ -0.35f, 0.0f, 0.0f } );   // diagonal: barrel to the right
    const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, 0.0f, 1.0f }, along );
    const Vector3    at = Vector3Lerp( lo, hi, 0.25f ) + back * 0.16f;
    return MatrixMultiply( QuaternionToMatrix( q ), MatrixTranslate( at.x, at.y, at.z ) );
}

}   // namespace

const std::vector<BiathlonVenueS> &biathlonVenues()
{
    static const std::vector<BiathlonVenueS> venues = {
        { "Hochmoor", "3 \xC3\x97 750 m \xC2\xB7 sanfte Wellen \xC2\xB7 Wintersonne", "3 \xC3\x97 750 m \xC2\xB7 gentle rolls \xC2\xB7 winter sun", 0, 11,
          12.5f },
        { "Fichtental", "3 \xC3\x97 750 m \xC2\xB7 lange Anstiege \xC2\xB7 unter Flutlicht", "3 \xC3\x97 750 m \xC2\xB7 long climbs \xC2\xB7 floodlights", 2, 23,
          14.0f },
        { "Gamsalm", "3 \xC3\x97 750 m \xC2\xB7 steil und kurvig \xC2\xB7 im Schneetreiben", "3 \xC3\x97 750 m \xC2\xB7 steep and twisting \xC2\xB7 driving snow",
          3, 37, 13.5f },
    };
    return venues;
}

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

void Biathlon::buildCourse()
{
    // The control points: the stadium straight along +x through the origin (the line), then the lap through the
    // forest; a closed Catmull-Rom curve through them, scaled to the lap's length and sampled every metre.
    Rng                  rng( m_spec.m_seed * 7919u + 13u );
    std::vector<Vector2> cp = { { -90, 0 }, { -45, 0 }, { 0, 0 }, { 45, 0 }, { 90, 0 } };
    const Vector2        shape[] = { { 165, -30 }, { 215, -115 }, { 185, -210 }, { 85, -250 }, { -50, -225 }, { -150, -165 },
                                     { -190, -80 }, { -145, -15 } };
    for ( const Vector2 &p : shape ) cp.push_back( { p.x + rng.range( -20.0f, 20.0f ), p.y + rng.range( -20.0f, 20.0f ) } );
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
    std::vector<Vector2> pts = curve( LapLength / raw );
    m_half = 90.0f * LapLength / raw;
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
    if ( side == m_side )
    {
        q *= 0.3f;
        m_timing = 2;
    }
    m_flow = q > 0.9f ? std::min( 1.0f, m_flow + 0.12f ) : std::max( 0.0f, m_flow - 0.3f );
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
    const float ff = SkiFriction * Mass * Gravity;
    const float fd = 0.5f * AirRho * ( tuck ? TuckCdA : AirCdA ) * m_v * m_v;
    m_v = std::max( 0.0f, m_v + ( m_push + fg - ff - fd ) / Mass * dt );
    m_push *= std::exp( -dt / 0.15f );
    m_sinceStroke += dt;
    // The heart follows the work of the last seconds (more on the climbs); far over the limit the legs go sour.
    m_power -= m_power * 1.2f * dt;
    m_effort = clampf( m_power / PowerMax, 0.0f, 1.2f );
    const float target = tuck ? 92.0f : 64.0f + 125.0f * std::pow( clampf( m_effort, 0.0f, 1.1f ), 1.15f ) + std::max( grade, 0.0f ) * 60.0f;
    m_pulse += ( target - m_pulse ) * ( target > m_pulse ? 0.11f : 0.07f ) * dt;
    if ( m_pulse > 188.0f ) m_sour = true;
    if ( m_sour && m_pulse < 170.0f ) m_sour = false;
    m_maxPulse = std::max( m_maxPulse, m_pulse );
}

void Biathlon::autoSki( bool &push, int &side, bool &tuck ) const
{
    const float grade = at( m_s + 6.0f ).m_grade;
    tuck = grade < -0.045f && m_v > 7.0f;
    float when = beat();
    if ( m_pulse > 180.0f ) when += 0.15f;
    if ( m_sour ) when += 0.3f;
    if ( !m_nordic && m_lapNo < Laps - 1 && m_s > m_rangeAt - 160.0f && grade < 0.05f ) when += 0.12f;   // calmer before the range
    push = !tuck && m_sinceStroke >= when;
    side = m_side == 1 ? -1 : 1;
}

float Biathlon::toGo() const
{
    if ( m_nordic ) return std::max( 0.0f, m_lapLength - m_s );
    if ( m_lapNo < Laps - 1 ) return std::max( 0.0f, m_rangeAt - m_s );
    return std::max( 0.0f, m_lapLength - m_s );
}

BiathlonRunS Biathlon::simulate( int venue, bool geometry, bool nordic )
{
    Biathlon     b( venue );
    BiathlonRunS r;
    r.m_lap = b.m_lapLength;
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
    b.m_v = 3.0f;
    for ( b.m_lapNo = 0; b.m_lapNo < Laps; ++b.m_lapNo )
    {
        // The Nordic combined skips the range: whole laps.
        const float end = !nordic && b.m_lapNo < Laps - 1 ? b.m_rangeAt : b.m_lapLength;
        for ( b.m_s = b.m_lapNo == 0 || nordic ? 0.0f : b.m_rejoinAt - b.m_lapLength; b.m_s < end && ski < 2000.0f; )
        {
            bool push = false, tuck = false;
            int  side = 1;
            b.autoSki( push, side, tuck );
            if ( push ) b.stroke( side );
            b.ski( tuck, b.at( b.m_s ).m_grade, Step );
            b.m_s += b.m_v * Step;
            dist += b.m_v * Step;
            ski += Step;
        }
        if ( !nordic && b.m_lapNo < Laps - 1 )
        {
            // Onto the mat (slowing to 3 m/s), five shots, back onto the track; the pulse calms meanwhile.
            const float in = Vector3Distance( b.at( b.m_rangeAt ).m_pos, b.m_mat );
            const float out = Vector3Distance( b.m_mat, b.at( b.m_rejoinAt ).m_pos );
            time += in / 4.5f + ( b.m_lapNo == 0 ? 24.0f : 21.0f ) + out / 5.0f;
            b.m_pulse = std::max( 105.0f, b.m_pulse - 45.0f );
            b.m_v = 4.0f;
        }
    }
    r.m_ski = ski;
    r.m_time = time + ski;
    r.m_maxPulse = b.m_maxPulse;
    r.m_meanSpeed = dist / std::max( ski, 1.0f );
    r.m_finished = ski < 2000.0f;
    return r;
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
        if ( m_breath > 3.5f ) return L( "Luft holen \xE2\x80\x93 lass ", "Breathe \xE2\x80\x93 let go of " ) + letGo + L( " los, sonst zittert es st\xC3\xA4rker", " or the shaking grows" );
        if ( m_breath > 0.05f ) return fire + L( ": Schuss, wenn das Fadenkreuz ruhig auf der Scheibe steht", ": fire when the cross-hair rests on the target" );
        return std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( ": auf die Scheibe zielen, dann ", ": aim at the target, then hold " ) + hold +
               L( " halten: Luft anhalten", ": hold your breath" );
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
    m_index = std::clamp( c.m_settings.m_biathlon, 0, static_cast<int>( biathlonVenues().size() ) - 1 );
    m_spec = biathlonVenues()[m_index];
    m_light = lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_spec.m_light == 0 ) m_light.m_sunDir = { -0.35f, 0.55f, -0.75f };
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
    }
    m_drill = c.m_drill && !m_nordic;
    buildCourse();
    buildMeshes();
    m_reference = simulate( m_index, false, m_nordic ).m_time;
    newRace();
}

Biathlon::~Biathlon()
{
    for ( Mesh *m : { &m_ground, &m_track, &m_trees, &m_stadium, &m_crowd, &m_lamps, &m_disc, &m_ski, &m_pole, &m_rifle } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
}

void Biathlon::newRace()
{
    m_race.enableShooting( m_nordic ? 0 : 10, m_nordic ? 0.0f : MissCost );
    m_race.start( 1, m_reference, m_difficulty, m_players, m_female, static_cast<unsigned>( m_rng.next() ) );
    if ( m_nordic ) m_race.setPursuit( m_pursuit.m_names, m_pursuit.m_nations, m_pursuit.m_delays, m_pursuit.m_humanDelays );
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
    m_shots = 0;
    m_misses = 0;
    m_loopsLeft = 0;
    m_newBest = false;
    for ( bool &h : m_hit ) h = false;
    const PointS p = at( -6.0f );
    m_pos = p.m_pos;
    m_yaw = std::atan2( p.m_fwd.x, p.m_fwd.z );
    m_camPos = m_pos - p.m_fwd * 6.0f + Vector3{ 0.0f, 2.5f, 0.0f };
    m_camTarget = m_pos + p.m_fwd * 6.0f;
}

void Biathlon::drillStage()
{
    // Straight onto the mat with the pulse of an arrival from the lap; prone and standing in turn, as in the race.
    constexpr float ArrivalPulse = 165.0f;
    m_phase = PhaseE::SHOOT;
    m_phaseTime = 0.0f;
    m_stage = m_drillSeries.count() % 2;
    m_shots = 0;
    for ( bool &h : m_hit ) h = false;
    m_aim = { -330.0f, -140.0f };
    m_breath = m_breathRest = 0.0f;
    m_shotWait = 1.0f;
    m_aiTimer = 0.0f;
    m_v = 0.0f;
    m_time = 0.0f;
    m_lastShotAt = 0.0f;
    m_pulse = ArrivalPulse;
    m_pos = m_mat;
    m_yaw = 0.0f;
    m_flash = -1.0f;
    m_drillLook = -1.0f;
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

    for ( int j = 0; j < m_hfNz; ++j )
        for ( int i = 0; i < m_hfNx; ++i )
        {
            const float x = x0 + i * m_hfCell, z = z0 + j * m_hfCell;
            // The nearest piece of track (by the distance from its edge): its height there.
            float best = 1e9f, dist = 1e9f, ty = 0.0f, half = 4.0f;
            for ( const SegS &sg : segs )
            {
                const float ax = sg.b.x - sg.a.x, az = sg.b.z - sg.a.z;
                const float len2 = ax * ax + az * az;
                const float u = len2 > 1e-6f ? clampf( ( ( x - sg.a.x ) * ax + ( z - sg.a.z ) * az ) / len2, 0.0f, 1.0f ) : 0.0f;
                const float px = sg.a.x + ax * u - x, pz = sg.a.z + az * u - z;
                const float d = std::sqrt( px * px + pz * pz );
                if ( d - sg.half < best )
                {
                    best = d - sg.half;
                    dist = d;
                    ty = lerpf( sg.a.y, sg.b.y, u );
                    half = sg.half;
                }
            }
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

    // Forest: away from the track, the loop and the stadium.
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

    // The stadium: stands and spectators along the straight, the start arch, banners, the range with its mats and
    // target wall, fences round the penalty loop; floodlights at night.
    MeshBuilder       st, crowd, lamps;
    const Color       wood = { 150, 104, 66, 255 }, steel = { 82, 86, 96, 255 }, white = { 240, 240, 244, 255 };
    const Color       blue = { 30, 70, 170, 255 }, red = { 200, 32, 40, 255 }, dark = { 34, 36, 42, 255 };
    std::vector<Vector3> fanSpots, faceTo;
    for ( int row = 0; row < 6; ++row )
    {
        const float z = -14.0f - row * 1.4f, y = 0.45f + row * 0.55f;
        st.box( { -10.0f, y * 0.5f, z }, { 70.0f, 0, 0 }, { 0, y * 0.5f, 0 }, { 0, 0, 0.7f }, row % 2 ? steel : wood );
        for ( float x = -78.0f; x < 58.0f; x += 1.1f )
            if ( rng.uniform() < 0.8f ) addSpectator( crowd, { x + rng.range( -0.2f, 0.2f ), y, z }, rng );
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
    for ( int k = 0; k < 2; ++k )
        for ( float x = -m_half; x < m_half; x += 4.0f )
        {
            const float z = k == 0 ? -8.2f : 8.2f;
            const Color c = static_cast<int>( ( x + 200.0f ) / 4.0f ) % 3 == 0 ? blue : static_cast<int>( ( x + 200.0f ) / 4.0f ) % 3 == 1 ? white : red;
            st.box( { x + 2.0f, 0.5f, z }, { 1.95f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.04f }, c );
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
        auto mast = [&]( Vector3 base, Vector3 toward )
        {
            st.tube( base, base + Vector3{ 0, 16.0f, 0 }, 0.16f, 6, steel );
            const Vector3 d = Vector3Normalize( Vector3{ toward.x - base.x, 0.0f, toward.z - base.z } );
            lamps.box( base + Vector3{ 0, 16.2f, 0 } + d * 0.3f, { 0.7f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.7f }, { 255, 246, 220, 255 } );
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
    m_stadium = st.build();
    m_crowd = crowd.build();
    m_lamps = lamps.build();
    m_fans.build( fanSpots, 77 + m_spec.m_seed, faceTo );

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
        m_ski = s.build();
        MeshBuilder p;
        p.tube( { 0, 0, 0 }, { 0, -1.55f, 0 }, 0.011f, 5, WHITE );
        p.tube( { 0, 0.05f, 0 }, { 0, -0.12f, 0 }, 0.02f, 6, { 40, 40, 46, 255 } );
        m_pole = p.build();
        MeshBuilder r;
        r.box( { 0.0f, 0.0f, 0.15f }, { 0.025f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.42f }, { 46, 36, 30, 255 } );
        r.box( { 0.0f, 0.02f, 0.75f }, { 0.012f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.22f }, { 30, 30, 34, 255 } );
        r.box( { 0.0f, 0.07f, 0.25f }, { 0.018f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.1f }, { 30, 30, 34, 255 } );
        m_rifle = r.build();
    }
}

void Biathlon::fire( SportContextS &c )
{
    // The shot goes where the crosshair is now; the nearest target still up falls if it lies within the hit zone.
    const Vector2 shot = m_aim + m_sway;
    int           best = -1;
    float         bestD = 1e9f;
    for ( int i = 0; i < 5; ++i )
    {
        const float d = Vector2Distance( shot, target( i ) );
        if ( !m_hit[i] && d < bestD )
        {
            bestD = d;
            best = i;
        }
    }
    m_lastHit = best >= 0 && bestD <= hitRadius();
    if ( m_lastHit ) m_hit[best] = true;
    ++m_shots;
    m_lastShotAt = m_time;
    m_flash = 0.0f;
    m_shotWait = 0.55f;
    m_aim = m_aim + Vector2{ m_rng.range( -14.0f, 14.0f ), 55.0f };   // the recoil
    c.m_audio.thump( 0.35f );
    if ( m_lastHit ) c.m_audio.clack( 0.7f );
    if ( !m_demo ) rumble( 0.35f, 0.6f, 0.15f );
}

void Biathlon::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( m_flash >= 0.0f ) m_flash += dt;
    if ( m_strokeFlash >= 0.0f ) m_strokeFlash += dt;
    if ( in.m_back ) m_done = true;
    // The rhythm: the weight onto the other ski (the stick or the arrows to the other side) pushes off; holding a side
    // or hammering gives nothing. Back is the tuck.
    bool       tuck = in.m_jump.m_posture > 0.5f;
    const int  zone = in.m_jump.m_balance > 0.5f ? 1 : in.m_jump.m_balance < -0.5f ? -1 : 0;
    bool       push = zone != 0 && zone != m_stickSide;
    int        side = zone;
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
    // A push-off the player feels: a firmer knock on the beat, a lighter one off it.
    auto strokeFelt = [&]( int to )
    {
        stroke( to );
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
            drillStage();
            c.m_audio.beep( true );
            break;
        }
        if ( action )
        {
            m_phase = PhaseE::SKI;
            m_phaseTime = 0.0f;
            m_v = 2.0f;
            c.m_audio.beep( true );
        }
        break;
    case PhaseE::SKI:
    {
        m_time += dt;
        if ( push && !tuck ) strokeFelt( side );
        const int steps = std::max( 1, static_cast<int>( dt / Step + 0.5f ) );
        for ( int k = 0; k < steps; ++k )
        {
            ski( tuck, at( m_s ).m_grade, dt / steps );
            m_s += m_v * dt / steps;
        }
        m_tuck = tuck;
        if ( m_s >= m_lapLength )
        {
            m_s -= m_lapLength;
            ++m_lapNo;
        }
        if ( !m_nordic && m_lapNo < Laps - 1 && m_s >= m_rangeAt && m_s < m_rejoinAt )
        {
            // Into the range: off the track, onto the mat.
            m_phase = PhaseE::ARRIVE;
            m_phaseTime = 0.0f;
            m_from = at( m_s ).m_pos;
            m_to = m_mat;
            m_stage = m_lapNo;
        }
        if ( m_lapNo >= Laps )
        {
            m_phase = PhaseE::FINISHED;
            m_phaseTime = 0.0f;
            TraceLog( LOG_INFO, "BIATHLON: %s %.2f s, %d misses, max pulse %.0f", m_spec.m_name, m_time, m_misses, m_maxPulse );
            const int me = m_race.racerOf( m_human );
            m_race.humanMisses( m_misses );
            m_race.humanFinished( m_time );
            if ( m_misses == 0 && !m_demo && !m_nordic ) unlockAchievement( c.m_settings, "BIATHLON_CLEAN" );
            // The Nordic combined's best is the race alone (its start depends on the jumping).
            const float       total = m_nordic ? m_time : m_race.total( me );
            const std::string kind = m_nordic ? "nordic" : "biathlon";
            RecordS          &rec = c.m_settings.record( kind.c_str(), m_spec.m_name );
            m_newBest = total > 0.0f && ( rec.m_time <= 0.0f || total < rec.m_time );
            if ( m_newBest ) rec.m_time = total;
            if ( m_newBest && !m_demo )
            {
                c.m_audio.fanfare( false );
                c.m_settings.logRecord( kind + ":" + m_spec.m_name, total );
            }
            if ( m_newBest && !m_demo ) steamScore( kind + ":" + m_spec.m_name, static_cast<int>( total * 1000.0f ), true );
            c.m_audio.cowbells( 4.0f );
            m_cheer = 1.0f;
        }
        break;
    }
    case PhaseE::ARRIVE:
    {
        m_time += dt;
        m_v = approach( m_v, 3.0f, 1.2f, dt );
        const float d = Vector3Distance( m_from, m_to );
        const float u = std::min( 1.0f, Vector3Distance( m_from, m_pos ) / d + m_v * dt / d );
        m_pos = Vector3Lerp( m_from, m_to, u );
        m_pulse += ( 150.0f - m_pulse ) * 0.03f * dt;
        if ( u >= 1.0f )
        {
            m_phase = PhaseE::SHOOT;
            m_phaseTime = 0.0f;
            m_shots = 0;
            for ( bool &h : m_hit ) h = false;
            m_aim = { -330.0f, -140.0f };
            m_breath = m_breathRest = 0.0f;
            m_shotWait = 1.0f;
            m_aiTimer = 0.0f;
            m_v = 0.0f;
        }
        break;
    }
    case PhaseE::SHOOT:
    {
        m_time += dt;
        // The pulse calms; the crosshair sways with it, less while the breath is held (for four seconds; then the
        // air runs out and it sways more until he breathes again).
        m_pulse += ( 96.0f - m_pulse ) * 0.075f * dt;
        if ( m_demo )
        {
            int next = -1;
            for ( int i = 0; i < 5 && next < 0; ++i )
                if ( !m_hit[i] ) next = i;
            if ( next < 0 ) next = 4;
            const Vector2 want = target( next ) + Vector2{ m_rng.range( -2.0f, 2.0f ), 0.0f };
            const Vector2 d = want - m_aim;
            stick = Vector2Length( d ) > 3.0f ? Vector2Normalize( d ) : Vector2{ 0.0f, 0.0f };
            breathe = Vector2Length( d ) < 30.0f;
            m_aiTimer += dt;
            action = m_shotWait <= 0.0f && ( Vector2Distance( m_aim + m_sway, target( next ) ) < hitRadius() * 0.55f || m_aiTimer > 2.6f );
            if ( action ) m_aiTimer = 0.0f;
        }
        const float speed = m_stage == 0 ? 75.0f : 105.0f;
        m_aim = m_aim + stick * ( speed * dt );
        m_aim.x = clampf( m_aim.x, -420.0f, 420.0f );
        m_aim.y = clampf( m_aim.y, -220.0f, 220.0f );
        float calm = 1.0f;
        m_breathRest = std::max( 0.0f, m_breathRest - dt );
        if ( breathe && m_breathRest <= 0.0f )
        {
            m_breath += dt;
            calm = m_breath < 4.0f ? 0.3f : 1.7f;
        }
        else if ( m_breath > 0.0f )
        {
            m_breath = 0.0f;
            m_breathRest = 1.5f;
        }
        const float amp = ( m_stage == 0 ? 7.0f : 22.0f ) * ( 0.45f + ( m_pulse - 60.0f ) / 85.0f ) * calm;
        const float t = m_clock;
        m_sway = { amp * ( 0.8f * std::sin( 1.7f * t ) + 0.4f * std::sin( 4.3f * t + 0.7f ) ),
                   amp * ( 0.7f * std::sin( 1.3f * t + 1.1f ) + 0.4f * std::sin( 3.1f * t ) ) };
        m_shotWait -= dt;
        if ( action && m_shotWait <= 0.0f && m_shots < 5 ) fire( c );
        if ( m_drill && m_shots >= 5 && m_shotWait < -0.6f )
        {
            // The drill's stage is over: its hits (perfect: all five) and its time; then the next stage, or after the
            // tenth the summary at the start.
            if ( m_drillLook < 0.0f )
            {
                int hits = 0;
                for ( bool h : m_hit ) hits += h;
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
                    drillStage();
            }
            break;
        }
        if ( m_shots >= 5 && m_shotWait < -0.6f )
        {
            int hits = 0;
            for ( bool h : m_hit ) hits += h;
            m_misses += 5 - hits;
            m_loopsLeft = 5 - hits;
            m_phase = PhaseE::RETURN;
            m_phaseTime = 0.0f;
            m_from = m_mat;
            m_to = m_loopsLeft > 0 ? m_loop[0].m_pos : at( m_rejoinAt ).m_pos;
            m_v = 3.0f;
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
        m_v = std::max( m_v, 3.0f );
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
    if ( !m_demo && ( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ) ) rumbleHold( m_sour ? 0.25f : 0.0f, 0.05f * m_effort );

    // The crowd, the snow, the sound.
    const bool inStadium = std::fabs( m_pos.x ) < m_half + 20.0f && m_pos.z > -30.0f && m_pos.z < 90.0f;
    const float want = m_phase == PhaseE::FINISHED ? 1.0f : m_phase == PhaseE::SHOOT ? 0.1f : inStadium ? 0.6f : 0.25f;
    m_cheer = approach( m_cheer, want, 1.5f, dt );
    updateAthlete( c.m_figure, dt );
    updateCamera( dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float fast = clampf( m_v / 14.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + 0.35f * fast * fast, 0.3f + 0.4f * fast );
    c.m_audio.setSkis( m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP ? 0.12f + 0.3f * fast : 0.0f, 0.0f );
    c.m_audio.setCrowd( inStadium ? 0.45f : 0.15f, m_cheer );
}

void Biathlon::updateAthlete( const Figure &figure, float dt )
{
    ( void )dt;
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> a;
    const SkinModel &m = figure.body( m_body );
    const int        tpose = figure.clip( m_body, "A_TPose" ), aim = figure.clip( m_body, "Pistol_Aim_Neutral" );
    const int        spine = m.bone( "spine_01" ), pelvis = m.bone( "pelvis" ), head = m.head();
    Matrix           local = MatrixIdentity();
    const bool       shooting = m_phase == PhaseE::SHOOT;
    const bool       prone = shooting && m_stage == 0;
    if ( prone )
    {
        // Prone: face down on the mat, head towards the targets, the elbows down, the hands at the rifle before the
        // face, the chin up to the scope.
        m.sample( tpose >= 0 ? tpose : figure.idleClip( m_body ), 0.0f, a );
        for ( int side = 0; side < 2; ++side )
        {
            const std::string sfx = side == 0 ? "_l" : "_r";
            const float       x = side == 0 ? 0.10f : -0.10f;
            m.reach( a, m.bone( "upperarm" + sfx ), m.bone( "lowerarm" + sfx ), m.bone( "hand" + sfx ), { x, 1.70f, 0.16f },
                     { side == 0 ? 0.4f : -0.4f, 0.0f, 1.0f } );
        }
        m.turn( a, head, QuaternionFromAxisAngle( { 1, 0, 0 }, -0.75f ), a[head].translation );
        local = MatrixMultiply( MatrixRotateX( Pi * 0.5f ), MatrixTranslate( 0.0f, 0.22f, -0.95f ) );
        m_rifleAt = MatrixMultiply( MatrixRotateX( -Pi * 0.5f ), MatrixTranslate( 0.0f, 1.45f, 0.17f ) );
    }
    else if ( shooting )
    {
        // Standing: the rifle at the shoulder, both hands on it.
        m.sample( aim >= 0 ? aim : figure.idleClip( m_body ), 0.4f, a );
        m_rifleAt = MatrixTranslate( -0.02f, 1.42f, 0.02f );
    }
    else if ( m_phase == PhaseE::FINISHED || m_phase == PhaseE::START )
    {
        m.sample( figure.idleClip( m_body ), m_clock, a );
        m_rifleAt = carried( m, a );
    }
    else if ( m_tuck )
    {
        // The tuck downhill: the knees deep, the back flat, the hands before the face, the poles under the arms.
        m.sample( figure.idleClip( m_body ), 0.0f, a );
        if ( pelvis >= 0 ) m.shift( a, pelvis, { 0.0f, -0.34f, 0.04f } );
        if ( spine >= 0 ) m.turn( a, spine, QuaternionFromAxisAngle( { 1, 0, 0 }, 0.95f ), a[spine].translation );
        const int neck = m.bone( "neck_01" );
        if ( neck >= 0 ) m.turn( a, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, -0.6f ), a[neck].translation );
        for ( int side = 0; side < 2; ++side )
        {
            const std::string sfx = side == 0 ? "_l" : "_r";
            const float       sgn = side == 0 ? 1.0f : -1.0f;
            m.reach( a, m.bone( "thigh" + sfx ), m.bone( "calf" + sfx ), m.bone( "foot" + sfx ), { sgn * 0.13f, 0.09f, 0.02f },
                     { sgn * 0.2f, 0.0f, 1.0f } );
            m.reach( a, m.bone( "upperarm" + sfx ), m.bone( "lowerarm" + sfx ), m.bone( "hand" + sfx ), { 0.15f * sgn, 0.96f, 0.42f },
                     { sgn * 0.6f, -0.4f, -0.5f } );
        }
        m_rifleAt = carried( m, a );
    }
    else
    {
        // Skating (V2: a double pole with every leg push). One stroke runs from planting the poles to the next plant:
        //  - the push (u 0 .. 0.45): the weight moves from the old ski onto the new gliding one, the other leg pushes
        //    out to the side and a little back until it is straight, the body sinks and bends forward over the poles,
        //    the hands push down past the hips;
        //  - the recovery (0.45 .. 1): the pushing leg comes in under the body, lifted a little, the body rises, the
        //    arms swing forward and up to the next plant.
        // The hands' targets go from the shoulders, so they stay right however low and far forward the body is.
        m.sample( figure.idleClip( m_body ), 0.0f, a );
        const float u = clampf( m_sinceStroke / beat(), 0.0f, 1.0f );
        const float G = m_side == 0 ? 1.0f : static_cast<float>( m_side );
        const float gx = -G;   // the gliding ski's side in the model (x is left)
        const float push = smooth01( std::min( u / 0.45f, 1.0f ) );
        const float rec = smooth01( clampf( ( u - 0.45f ) / 0.55f, 0.0f, 1.0f ) );
        const float comp = u < 0.45f ? push : 1.0f - rec;     // how far down and forward the body is
        const float shiftX = gx * 0.10f * ( 2.0f * push - 1.0f );   // from over the old ski to over the new one
        const float hip = 0.22f + 0.12f * comp, lean = 0.20f + 0.32f * comp;
        if ( pelvis >= 0 )
        {
            m.shift( a, pelvis, { shiftX, -( 0.16f + 0.10f * comp ), 0.0f } );
            m.turn( a, pelvis, QuaternionFromAxisAngle( { 1, 0, 0 }, hip ), a[pelvis].translation );
        }
        for ( const char *name : { "spine_01", "spine_02" } )
        {
            const int b = m.bone( name );
            if ( b < 0 ) continue;
            m.turn( a, b, QuaternionFromAxisAngle( { 1, 0, 0 }, lean * 0.5f ), a[b].translation );
            m.turn( a, b, QuaternionFromAxisAngle( { 0, 0, 1 }, -shiftX * 0.4f ), a[b].translation );
        }
        // The head up again: the eyes on the track some ten metres ahead.
        const int neck = m.bone( "neck_01" );
        if ( neck >= 0 ) m.turn( a, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, -( hip + lean ) * 0.6f ), a[neck].translation );
        if ( head >= 0 ) m.turn( a, head, QuaternionFromAxisAngle( { 1, 0, 0 }, -( hip + lean ) * 0.45f + 0.12f ), a[head].translation );
        // The legs: the gliding one under the body, the pushing one out to the side and back, then in again.
        const Vector3 footG = { gx * 0.07f + shiftX * 0.5f, 0.09f, 0.04f };
        Vector3       footP;
        if ( u < 0.45f )
            footP = Vector3Lerp( { -gx * 0.10f, 0.09f, 0.04f }, { -gx * 0.52f, 0.09f, -0.18f }, push );
        else
        {
            const Vector3 p0 = { -gx * 0.52f, 0.09f, -0.18f }, p1 = { -gx * 0.34f, 0.27f, -0.24f }, p2 = { -gx * 0.10f, 0.11f, 0.06f };
            footP = p0 * ( ( 1 - rec ) * ( 1 - rec ) ) + p1 * ( 2 * rec * ( 1 - rec ) ) + p2 * ( rec * rec );
        }
        const char *gs = gx > 0.0f ? "_l" : "_r", *ps = gx > 0.0f ? "_r" : "_l";
        m.reach( a, m.bone( std::string( "thigh" ) + gs ), m.bone( std::string( "calf" ) + gs ), m.bone( std::string( "foot" ) + gs ), footG,
                 { gx * 0.25f, 0.0f, 1.0f } );
        m.reach( a, m.bone( std::string( "thigh" ) + ps ), m.bone( std::string( "calf" ) + ps ), m.bone( std::string( "foot" ) + ps ), footP,
                 { -gx * 0.35f, 0.0f, 1.0f } );
        // The arms: planted in front at shoulder height, pushed down past the hips and back, swung forward again.
        for ( int side = 0; side < 2; ++side )
        {
            const std::string sfx = side == 0 ? "_l" : "_r";
            const float       sgn = side == 0 ? 1.0f : -1.0f;
            const int         ub = m.bone( "upperarm" + sfx );
            if ( ub < 0 ) continue;
            const Vector3 sh = a[ub].translation;
            const Vector3 plant = sh + Vector3{ sgn * 0.06f, -0.05f, 0.40f }, low = sh + Vector3{ sgn * 0.14f, -0.50f, -0.40f };
            const Vector3 back = sh + Vector3{ sgn * 0.16f, -0.40f, -0.55f }, mid = sh + Vector3{ sgn * 0.12f, -0.32f, 0.10f };
            Vector3       hand;
            if ( u < 0.45f )
                hand = Vector3Lerp( plant, low, push );
            else if ( u < 0.55f )
                hand = Vector3Lerp( low, back, smooth01( ( u - 0.45f ) / 0.1f ) );
            else
            {
                const float k = smooth01( ( u - 0.55f ) / 0.45f );
                hand = back * ( ( 1 - k ) * ( 1 - k ) ) + mid * ( 2 * k * ( 1 - k ) ) + plant * ( k * k );
            }
            m.reach( a, ub, m.bone( "lowerarm" + sfx ), m.bone( "hand" + sfx ), hand, { sgn * 0.5f, -0.2f, -0.6f } );
        }
        m_rifleAt = carried( m, a );
    }
    m.skin( a, m_bones );
    // The skis under the feet. Skating, both point outward (the V), the pushing one more and set on its inner edge
    // while it pushes, its tail dropping when it is lifted. The poles from the hands: planted beside the feet, the
    // tips staying where they went in while the body passes them, let go when the arms are back, swung forward again.
    auto bonePos = [&]( const char *name ) { const int b = m.bone( name ); return b >= 0 ? a[b].translation : Vector3{}; };
    const bool  skating = m_phase == PhaseE::SKI || m_phase == PhaseE::LOOP || m_phase == PhaseE::RETURN || m_phase == PhaseE::ARRIVE;
    const bool  striding = skating && !m_tuck;
    const float u = clampf( m_sinceStroke / beat(), 0.0f, 1.0f );
    const float G = m_side == 0 ? 1.0f : static_cast<float>( m_side ), gx = -G;
    const float push = smooth01( std::min( u / 0.45f, 1.0f ) ), rec = smooth01( clampf( ( u - 0.45f ) / 0.55f, 0.0f, 1.0f ) );
    const float edge = striding ? 0.32f * ( u < 0.45f ? push : 1.0f - rec ) : 0.0f;
    for ( int side = 0; side < 2; ++side )
    {
        const float   sgn = side == 0 ? 1.0f : -1.0f;   // +1 the left ski (x is left)
        const bool    pushing = sgn * gx < 0.0f;
        const Vector3 f = bonePos( side == 0 ? "foot_l" : "foot_r" );
        const float   splay = striding ? ( pushing ? 0.30f : 0.18f ) : 0.03f;
        const float   y = std::max( 0.025f, f.y - 0.07f );
        const float   tail = clampf( ( y - 0.03f ) * 0.9f, 0.0f, 0.2f );
        const Matrix  rot = MatrixMultiply( MatrixMultiply( MatrixRotateZ( pushing ? sgn * edge : 0.0f ), MatrixRotateX( -tail ) ),
                                            MatrixRotateY( sgn * splay ) );
        ( side == 0 ? m_skiL : m_skiR ) = MatrixMultiply( rot, MatrixTranslate( f.x, y, f.z ) );
    }
    for ( int side = 0; side < 2; ++side )
    {
        const float   sgn = side == 0 ? 1.0f : -1.0f;
        const Vector3 hand = bonePos( side == 0 ? "hand_l" : "hand_r" );
        const Vector3 planted = { sgn * 0.34f, -0.02f, 0.30f - m_v * m_sinceStroke };   // where the tip went in
        Vector3       dir;
        float         len = 1.55f;
        if ( m_tuck || !skating )
            dir = m_tuck ? Vector3Normalize( { hand.x * 0.3f, -0.45f, -1.4f } ) : Vector3Normalize( { hand.x * 0.25f, -1.2f, -0.9f } );
        else if ( u < 0.5f && Vector3Distance( hand, planted ) < 1.6f )
        {
            dir = Vector3Normalize( planted - hand );
            len = clampf( Vector3Distance( hand, planted ), 1.2f, 1.55f );
        }
        else
        {
            // Let go: trailing back, then swung forward towards the next plant, the tip above the snow.
            const Vector3 release = Vector3Normalize( { sgn * 0.08f, -0.45f, -0.89f } );
            const Vector3 next = Vector3Normalize( Vector3{ sgn * 0.34f, 0.05f, 0.30f } - hand );
            dir = Vector3Normalize( Vector3Lerp( release, next, smooth01( clampf( ( u - 0.5f ) / 0.5f, 0.0f, 1.0f ) ) ) );
            if ( dir.y < -0.05f ) len = std::min( len, ( hand.y - 0.04f ) / -dir.y );
            len = std::max( len, 1.2f );
        }
        const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, -1.0f, 0.0f }, dir );
        ( side == 0 ? m_poleL : m_poleR ) = MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len / 1.55f, 1.0f ), QuaternionToMatrix( q ) ),
                                                            MatrixTranslate( hand.x, hand.y, hand.z ) );
    }
    const Quaternion turn = QuaternionMultiply( a[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    hc = a[head].translation + Vector3RotateByQuaternion( { 0, 1, 0 }, turn ) * 0.10f;
    m_hatAt = MatrixTranslate( hc.x, hc.y, hc.z );
    const float lean = striding ? gx * 0.08f * ( 2.0f * push - 1.0f ) : 0.0f;
    m_world = MatrixMultiply( local, MatrixMultiply( MatrixRotateY( m_yaw + lean ), MatrixTranslate( m_pos.x, m_pos.y, m_pos.z ) ) );
}

void Biathlon::updateCamera( float dt )
{
    const Vector3 fwd = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    Vector3       wantPos = m_pos - fwd * 5.5f + Vector3{ 0.0f, 2.4f, 0.0f };
    Vector3       wantTarget = m_pos + fwd * 6.0f + Vector3{ 0.0f, 0.9f, 0.0f };
    float         wantFov = 62.0f;
    float         rate = 5.0f;
    if ( m_phase == PhaseE::SHOOT || ( m_phase == PhaseE::ARRIVE && Vector3Distance( m_pos, m_mat ) < 3.5f ) )
    {
        // Behind the shooter, looking down the range at the targets.
        wantPos = m_mat + Vector3{ 0.9f, m_stage == 0 ? 1.7f : 2.1f, -4.2f };
        wantTarget = m_plates;
        wantFov = 46.0f;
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
        const Vector3 side = { fwd.z, 0.0f, -fwd.x };
        const float   orbit = m_clock * 0.35f;
        wantPos = m_pos + ( side * std::cos( orbit ) - fwd * std::sin( orbit ) ) * 3.4f + Vector3{ 0.0f, 1.1f, 0.0f };
        wantTarget = m_pos + Vector3{ 0.0f, 0.85f, 0.0f };
        wantFov = 42.0f;
        rate = 30.0f;
    }
    wantPos.y = std::max( wantPos.y, ground( wantPos.x, wantPos.z ) + 1.2f );
    m_camPos = approach3( m_camPos, wantPos, rate, dt );
    m_camTarget = approach3( m_camTarget, wantTarget, rate * 1.4f, dt );
    m_fov = approach( m_fov, wantFov, 2.0f, dt );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Biathlon::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setCrowd( m_cheer );
    const Vector3 fwd = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the snow.
    auto scene = [&]( bool shadow )
    {
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_track, SurfaceE::PISTE );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_stadium, SurfaceE::PLAIN );
    r.draw( m_lamps, SurfaceE::GLOW );
    r.draw( m_crowd, SurfaceE::CROWD );
    m_fans.draw( r, c.m_figure );
    // The player's targets: black, white once down.
    for ( int i = 0; i < 5; ++i )
    {
        const Vector3 p = m_plates + Vector3{ -target( i ).x * 0.001f, 0.0f, -0.03f };
        const Matrix  t = MatrixMultiply( MatrixScale( 0.0575f, 0.0575f, 1.0f ), MatrixTranslate( p.x, p.y, p.z ) );
        r.draw( m_disc, SurfaceE::GLOW, t, m_hit[i] ? Color{ 160, 160, 160, 255 } : Color{ 10, 10, 12, 255 } );
    }
    // The athlete.
    if ( c.m_figure.ready() && !m_bones.empty() )
    {
        r.setSuit( m_suit, { 245, 245, 245, 255 }, { 30, 32, 40, 255 } );
        const SkinModel &m = c.m_figure.body( m_body );
        for ( int i = 0; i < m.m_body.meshCount; ++i )
        {
            if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
            r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(), static_cast<int>( m_bones.size() ),
                           m_world );
        }
        r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, MatrixMultiply( MatrixScale( 0.92f, 0.8f, 0.92f ), MatrixMultiply( m_hatAt, m_world ) ),
                m_suit );
        const bool skis = m_phase != PhaseE::SHOOT;
        if ( skis )
        {
            const Color skiCol = { 52, 54, 64, 255 }, poleCol = { 40, 42, 50, 255 };   // dark, to stand out on the snow
            r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiL, m_world ), skiCol );
            r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiR, m_world ), skiCol );
            r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleL, m_world ), poleCol );
            r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleR, m_world ), poleCol );
        }
        r.draw( m_rifle, SurfaceE::PLAIN, MatrixMultiply( m_rifleAt, m_world ) );
    }
    if ( !shadow ) m_snowfall.draw( m_cam );
    };
    r.shadowPass( m_phase == PhaseE::SHOOT ? m_mat : m_pos + fwd * 6.0f, 40.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( -5000.0f, 5000.0f, 5000.0f, 400.0f );
    r.setShadow( m_pos + Vector3{ 0.0f, 0.7f, 0.0f }, fwd, { 1.2f, 0.45f }, m_phase == PhaseE::SHOOT && m_stage == 0 ? 0.0f : 0.45f );
    scene( false );
    r.end();
    if ( m_phase == PhaseE::SHOOT ) drawScope( c );
    drawHud( c );
}

void Biathlon::drawScope( SportContextS &c )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Vector2 mid = { w * 0.5f, h * 0.47f };
    const float   R = h * 0.36f, k = R / 430.0f;   // pixels per millimetre on the plate
    // Dark round the scope's circle; inside it the plate, the targets, the crosshair.
    DrawRing( mid, R, std::max( w, h ), 0.0f, 360.0f, 72, { 6, 8, 12, 235 } );
    DrawCircleV( mid, R, { 200, 206, 214, 255 } );
    DrawRectangleRec( { mid.x - 380 * k, mid.y - 120 * k, 760 * k, 240 * k }, { 245, 245, 247, 255 } );
    for ( int i = 0; i < 5; ++i )
    {
        const Vector2 p = { mid.x + target( i ).x * k, mid.y - target( i ).y * k };
        if ( m_hit[i] )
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
    const Vector2 x = { mid.x + ( m_aim.x + m_sway.x ) * k, mid.y - ( m_aim.y + m_sway.y ) * k };
    const Color   cross = m_breath > 0.0f && m_breath < 4.0f ? Color{ 40, 170, 80, 255 } : Color{ 200, 30, 30, 255 };
    DrawLineEx( { x.x - 40 * s, x.y }, { x.x - 8 * s, x.y }, 2.5f * s, cross );
    DrawLineEx( { x.x + 8 * s, x.y }, { x.x + 40 * s, x.y }, 2.5f * s, cross );
    DrawLineEx( { x.x, x.y - 40 * s }, { x.x, x.y - 8 * s }, 2.5f * s, cross );
    DrawLineEx( { x.x, x.y + 8 * s }, { x.x, x.y + 40 * s }, 2.5f * s, cross );
    DrawRing( x, hitRadius() * k - 1.5f * s, hitRadius() * k + 1.0f * s, 0, 360, 48, { cross.r, cross.g, cross.b, 120 } );
    if ( m_flash >= 0.0f && m_flash < 0.7f )
        c.m_ui.text( m_lastHit ? L( "Treffer", "Hit" ) : L( "Fehler", "Miss" ), mid.x, mid.y + R + 12 * s, 34 * s,
                     m_lastHit ? goodColor() : badColor(), AlignE::CENTER );
    // The breath meter.
    const float held = m_breath > 0.0f ? clampf( m_breath / 4.0f, 0.0f, 1.0f ) : 0.0f;
    DrawRectangleRec( { mid.x + R + 30 * s, mid.y - 90 * s, 14 * s, 180 * s }, { 20, 24, 34, 200 } );
    DrawRectangleRec( { mid.x + R + 30 * s, mid.y + 90 * s - 180 * s * ( 1.0f - held ), 14 * s, 180 * s * ( 1.0f - held ) },
                      m_breath >= 4.0f ? badColor() : Color{ 120, 200, 255, 255 } );
}

void Biathlon::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       accent = { 255, 196, 40, 255 }, good = goodColor(), bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float       best = c.m_settings.best( "biathlon", m_spec.m_name ).m_time;

    ui.panel( { 24 * s, 24 * s, 420 * s, 84 * s }, glass );
    ui.text( std::string( m_nordic ? L( "Nordische Kombination \xC2\xB7 ", "Nordic combined \xC2\xB7 " ) : "Biathlon \xC2\xB7 " ) + m_spec.m_name, 40 * s, 32 * s,
             28 * s, ink );
    std::string sub = std::string( L( "Runde ", "Lap " ) ) + std::to_string( std::min( m_lapNo + 1, Laps ) ) + " / " + std::to_string( Laps );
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
            ahead = number( toGo(), 0 ) + ( m_lapNo < Laps - 1 ? ( m_nordic ? std::string( L( " m bis Runde ", " m to lap " ) ) + std::to_string( m_lapNo + 2 )
                                                                           : std::string( L( " m zum Schie\xC3\x9F" "stand", " m to the range" ) ) )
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
        ui.text( kind + "  \xC2\xB7  " + std::to_string( std::min( m_shots + 1, 5 ) ) + " / 5", w * 0.5f, 26 * s, 34 * s, ink, AlignE::CENTER );
        if ( m_drill && m_drillLook >= 0.0f && m_drillSeries.count() > 0 )
        {
            // The stage's hits, under the scope where the shots' flash was, until the next stage begins.
            const DrillTryS &t = m_drillSeries.tries().back();
            ui.text( std::to_string( static_cast<int>( t.m_value ) ) + L( " von 5 getroffen", " of 5 hit" ), w * 0.5f, h * 0.83f + 12 * s,
                     34 * s, t.m_perfect ? good : accent, AlignE::CENTER );
        }
        ui.text( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( ": zielen   \xC2\xB7   ", ": aim   \xC2\xB7   " ) + act +
                     L( ": Schuss   \xC2\xB7   ", ": fire   \xC2\xB7   " ) + secondName( c.m_gamepad, c.m_settings ) +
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
        ui.text( who + act + ": Start", w * 0.5f, h - 236 * s, 30 * s, ink, AlignE::CENTER );
        if ( m_drill )
        {
            ui.text( L( "Training: zehn Schie\xC3\x9F" "einlagen, liegend und stehend im Wechsel \xE2\x80\x93 die Treffer z\xC3\xA4hlen.",
                        "Training: ten stages at the range, prone and standing in turn \xE2\x80\x93 the hits count." ),
                     w * 0.5f, h - 186 * s, 20 * s, dim, AlignE::CENTER );
            ui.text( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( ": zielen   \xC2\xB7   ", ": aim   \xC2\xB7   " ) +
                         secondName( c.m_gamepad, c.m_settings ) + L( " halten: Luft anhalten   \xC2\xB7   ", " held: hold your breath   \xC2\xB7   " ) + act +
                         L( ": Schuss", ": fire" ),
                     w * 0.5f, h - 152 * s, 20 * s, dim, AlignE::CENTER );
            return;
        }
        ui.text( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
                     L( " links und rechts im Wechsel: im Laufrhythmus abdr\xC3\xBC" "cken, wenn der Balken gr\xC3\xBCn ist   \xC2\xB7   zur\xC3\xBC" "ck: Hocke",
                        " left and right in turn: push off in the stride's rhythm, when the bar is green   \xC2\xB7   back: tuck" ),
                 w * 0.5f, h - 186 * s, 20 * s, dim, AlignE::CENTER );
        if ( m_nordic )
        {
            // The pursuit: the start behind the jumping's winner.
            const float delay = m_human < static_cast<int>( m_pursuit.m_humanDelays.size() ) ? m_pursuit.m_humanDelays[m_human] : 0.0f;
            const int   place = m_human < static_cast<int>( m_pursuit.m_humanPlaces.size() ) ? m_pursuit.m_humanPlaces[m_human] : 0;
            ui.text( std::string( L( "Verfolgung: nach dem Springen Platz ", "Pursuit: after the jumping place " ) ) + std::to_string( place ) +
                         ( delay > 0.05f ? std::string( L( ", Start mit +", ", start at +" ) ) + raceClock( delay ) : std::string( L( ", du startest als Erster", ", you start first" ) ) ),
                     w * 0.5f, h - 152 * s, 22 * s, accent, AlignE::CENTER );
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
        ui.text( std::to_string( 10 - m_misses ) + L( " von 10 getroffen", " of 10 hit" ), cx, py + 232 * s, 24 * s, m_misses == 0 ? good : dim,
                 AlignE::CENTER );
        ui.text( std::string( L( "h\xC3\xB6" "chster Puls ", "highest pulse " ) ) + number( m_maxPulse, 0 ), cx, py + 266 * s, 22 * s, dim,
                 AlignE::CENTER );
        m_race.draw( ui, { px + pw + gap, py, tw, ph }, m_race.finished() ? L( "Ergebnis", "Result" ) : L( "Zwischenstand", "Standings" ) );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        const std::string next = m_race.finished()
                                     ? ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" ) )
                                     : act + ": " + Race::humanName( m_race.humanUp(), m_players ) + L( " ist dran", "'s turn" );
        ui.text( next, w * 0.5f, py + ph + 14 * s, 26 * s, ink, AlignE::CENTER );
    }
}

}   // namespace coldgold
