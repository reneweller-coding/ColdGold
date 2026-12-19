/**
 * @file SkimoRacer.cpp
 * @brief The ski mountaineer's race: strides, the heart, kick turns and transitions, the bootpack, the descent, the
 *        computer's tactics, six at once.
 * @author Rene Weller
 */
#include "SkimoRacer.h"

#include "Tumble.h"

#include "Career.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 120.0f;    ///< physics step (s)
constexpr float RedZone = 186.0f;        ///< above this pulse the legs go sour
constexpr float Mass = 70.0f;            ///< the racer with its kit (kg)
constexpr float Gravity = 9.81f;         ///< m/s^2
constexpr float SkiFriction = 0.05f;     ///< light race skis, the skins just off
constexpr float AirRho = 1.1f;           ///< air density (kg/m^3)
constexpr float UprightCdA = 0.72f;      ///< drag area standing, the backpack on (m^2)
constexpr float TuckCdA = 0.38f;         ///< ... in the tuck (high: the backpack, the light boots)
constexpr float SkimoFallSeconds = 3.2f; ///< a fall on the descent: down, sliding, up again and on (s)
constexpr float EdgeFallSpeed = 11.0f;   ///< into the soft snow at the edge faster than this (m/s) ...
constexpr float EdgeFallAngle = 0.22f;   ///< ... heading across it more than this (rad): over the skis
constexpr float LandFallAngle = 0.30f;   ///< landing off the kicker with the skis this far across (rad): down
constexpr float SkinGap = 2.0f;          ///< the closest one racer follows another on skins (m)
constexpr float BootGap = 1.3f;          ///< ... on foot
constexpr float FumbleTime = 0.8f;       ///< a fumble's cost before the step comes again (s)

/** @brief The sequences: what to press and what each press does. */
const SkimoRecipeS Recipes[SQ_COUNT] = {
    // A kick turn: one ring (the pole planted); the ski swung round and the other brought after it follow by themselves.
    { 3, { SI_ACTION, SI_ACTION, SI_ACTION, 0 }, { 0.32f, 0.55f, 0.5f, 0.0f }, 0.45f,
      { "Stock setzen", "Ski umsetzen", "nachziehen", "" }, { "plant the pole", "swing the ski", "bring the other", "" }, 6 },
    { 3, { SI_ACTION, SI_ACTION, SI_ACTION, 0 }, { 0.32f, 0.55f, 0.5f, 0.0f }, 0.45f,
      { "Stock setzen", "Ski umsetzen", "nachziehen", "" }, { "plant the pole", "swing the ski", "bring the other", "" }, 6 },
    // T1: two rings - the skis off (both feet out by themselves), then onto the backpack (picked up first).
    { 4, { SI_ACTION, SI_ACTION, SI_ACTION, SI_ACTION }, { 0.55f, 0.55f, 0.75f, 1.15f }, 0.6f,
      { "Ski l\xC3\xB6sen", "zweiter Ski", "Ski aufnehmen", "auf den Rucksack" },
      { "skis off", "second foot", "pick up the skis", "onto the pack" }, 10 },
    // T2: two rings - the skis off the pack onto the snow, then the boots in (the second boot by itself).
    { 4, { SI_ACTION, SI_ACTION, SI_ACTION, SI_ACTION }, { 1.0f, 0.55f, 0.55f, 0.55f }, 0.6f,
      { "Ski vom Rucksack", "hinlegen", "Stiefel rein", "zweiter Stiefel" }, { "skis off the pack", "lay them down", "boots in", "second boot" }, 10 },
    // T3: two rings - the skins off (the second by itself), then stowed and the boots locked for the descent.
    { 4, { SI_ACTION, SI_ACTION, SI_ACTION, SI_ACTION }, { 0.85f, 0.85f, 0.65f, 0.6f }, 0.6f,
      { "Felle ab", "zweites Fell", "Felle verstauen", "Schuhe zu" }, { "skins off", "second skin", "stow the skins", "lock the boots" }, 10 },
};

/**
 * @param[in] fwd  a level direction
 * @return its heading (0 along +z, positive to the left)
 */
float yawOf( Vector3 fwd )
{
    return std::atan2( fwd.x, fwd.z );
}

}   // namespace

const SkimoRecipeS &skimoRecipe( int seq )
{
    return Recipes[std::clamp( seq, 0, SQ_COUNT - 1 )];
}

SkimoRulesS skimoRules( int difficulty )
{
    SkimoRulesS r;
    r.m_window = difficulty <= 0 ? 0.15f : difficulty == 1 ? 0.11f : 0.085f;
    r.m_early = difficulty <= 0 ? 0.86f : difficulty == 1 ? 0.92f : 0.96f;
    r.m_gatePenalty = 5.0f;
    return r;
}

void SkimoHeat::add( const SkimoRacerS &r )
{
    SkimoRacerS n = r;
    n.m_mode = SkimoModeE::WAIT;
    n.m_lane = std::clamp( n.m_slot, 0, 5 );
    n.m_s = 0.0f;
    n.m_off = m_course.laneOffset( n.m_lane, 0.0f );
    n.m_foot[0] = n.m_foot[1] = 0.0f;
    n.m_swingFrom = n.m_swingTo = 0.0f;
    n.m_time = n.m_finish = n.m_penalty = 0.0f;
    m_racers.push_back( n );
    m_pending.push_back( {} );
}

void SkimoHeat::go()
{
    m_started = true;
    for ( SkimoRacerS &r : m_racers )
    {
        r.m_mode = SkimoModeE::SKIN;
        r.m_since = 2.0f;
    }
}

bool SkimoHeat::over() const
{
    for ( const SkimoRacerS &r : m_racers )
        if ( r.m_finish <= 0.0f ) return false;
    return !m_racers.empty();
}

std::vector<int> SkimoHeat::order() const
{
    std::vector<int> idx( m_racers.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [this]( int a, int b )
                      {
                          const SkimoRacerS &ra = m_racers[a], &rb = m_racers[b];
                          const bool         fa = ra.m_finish > 0.0f, fb = rb.m_finish > 0.0f;
                          if ( fa != fb ) return fa;
                          if ( fa ) return ra.m_finish < rb.m_finish;
                          return ra.m_s > rb.m_s;
                      } );
    return idx;
}

std::vector<SkimoHeat::EventS> SkimoHeat::takeEvents()
{
    std::vector<EventS> e;
    e.swap( m_events );
    return e;
}

float SkimoHeat::slide( const SkimoRacerS &r ) const
{
    const float g = std::max( 0.0f, m_course.at( r.m_s + 0.5f ).m_grade );
    const float base = r.m_mode == SkimoModeE::BOOT ? ( g > 0.25f ? 0.32f + 0.22f * g : 0.40f ) : 0.40f + 0.30f * std::min( g, 0.45f );
    return base * r.m_level * ( 1.0f + 0.3f * r.m_acid );
}

float SkimoHeat::strideLength( const SkimoRacerS &r ) const
{
    const float g = std::max( 0.0f, m_course.at( r.m_s + 0.5f ).m_grade );
    if ( r.m_mode == SkimoModeE::BOOT ) return 0.62f;
    return clampf( 1.92f - 1.6f * g, 1.0f, 1.55f ) * ( 1.0f - 0.1f * r.m_acid );
}

void SkimoHeat::stride( int i, int foot )
{
    SkimoRacerS &r = m_racers[i];
    const float  T = slide( r ), T0 = T / ( 1.0f + 0.3f * r.m_acid );
    const float  interval = r.m_since;
    const bool   early = interval < T * m_rules.m_early;
    const bool   same = foot != r.m_stance;   // the foot sliding now pressed again
    float        q = 1.0f;
    r.m_timing = 0;
    if ( early )
    {
        // The ski has not finished its slide: the skin slips, the stride is half lost and costs breath.
        q = 0.35f;
        r.m_timing = -1;
        r.m_pulse += 1.5f;
    }
    if ( same )
    {
        q = std::min( q, 0.3f );
        r.m_timing = 2;
    }
    // The moving foot from where it is to a stride ahead of the other (on foot: the next step up).
    const int   other = 1 - foot;
    const float from = r.m_foot[foot];
    float       to = from;
    if ( r.m_mode == SkimoModeE::BOOT )
    {
        if ( q > 0.5f )
        {
            to = r.m_foot[other] + strideLength( r );
            // On the steep part the steps: the first one above the other foot's.
            for ( int k = 0; k < m_course.steps(); ++k )
            {
                const float sk = m_course.stepAt( k );
                if ( sk > r.m_foot[other] + 0.05f && sk < r.m_foot[other] + 0.8f )
                {
                    to = sk;
                    break;
                }
            }
        }
    }
    else
        to = same ? from + 0.25f : r.m_foot[other] + strideLength( r ) * q;
    r.m_swingFrom = from;
    r.m_swingTo = std::max( to, from );
    r.m_swingTime = clampf( early ? T : interval, T, 0.95f ) * ( r.m_mode == SkimoModeE::BOOT ? 0.85f : 1.0f );
    if ( !same ) r.m_stance = other;
    // The pace of the strides: the share of the fastest cadence (a slip counts as flat out).
    const float I = early ? 1.15f : clampf( T0 / std::max( interval, 0.05f ), 0.0f, 1.12f );
    r.m_intensity = lerpf( r.m_intensity, I, 0.3f );
    r.m_interval = interval;
    r.m_since = 0.0f;
    r.m_strideAge = 0.0f;
    m_events.push_back( { i, early || same ? 2 : 1, q } );
}

void SkimoHeat::heart( SkimoRacerS &r, float want, float dt )
{
    r.m_pulse += ( want - r.m_pulse ) * ( want > r.m_pulse ? 0.13f : 0.08f ) * dt;
    if ( r.m_pulse > RedZone )
    {
        r.m_acid = std::min( 1.0f, r.m_acid + ( r.m_pulse - RedZone ) * 0.0055f * dt );
        r.m_red += dt;
    }
    else if ( r.m_pulse < 172.0f )
        r.m_acid = std::max( 0.0f, r.m_acid - 0.010f * dt );
    r.m_maxPulse = std::max( r.m_maxPulse, r.m_pulse );
}

float SkimoHeat::limit( int i ) const
{
    // The racer ahead in the same lane (on skins or on foot, turning or changing): no closer than a ski's length.
    const SkimoRacerS &r = m_racers[i];
    float              lim = 1e9f;
    const float        gap = r.m_mode == SkimoModeE::BOOT ? BootGap : SkinGap;
    for ( size_t j = 0; j < m_racers.size(); ++j )
    {
        if ( static_cast<int>( j ) == i ) continue;
        const SkimoRacerS &o = m_racers[j];
        if ( o.m_mode == SkimoModeE::WAIT || o.m_mode == SkimoModeE::DOWN || o.m_mode == SkimoModeE::DONE ) continue;
        const bool ahead = o.m_s > r.m_s + 1e-3f || ( std::fabs( o.m_s - r.m_s ) <= 1e-3f && static_cast<int>( j ) < i );
        if ( !ahead || o.m_s - r.m_s > gap + 4.0f ) continue;
        if ( std::fabs( o.m_off - r.m_off ) > 0.7f ) continue;
        lim = std::min( lim, o.m_s - gap );
    }
    return lim;
}

void SkimoHeat::overtake( int i )
{
    // Held up where the track is wide enough for two (or more): into a free lane beside.
    SkimoRacerS &r = m_racers[i];
    const int    n = m_course.lanes( r.m_s + 1.0f );
    if ( n < 2 || n > 2 || r.m_s > m_course.ends( SkimoPartE::SKIN2 ) ) return;
    if ( limit( i ) - r.m_s > 0.6f ) return;
    for ( int l = 0; l < n; ++l )
    {
        if ( l == r.m_lane ) continue;
        const float lo = m_course.laneOffset( l, r.m_s );
        bool        free = true;
        for ( size_t j = 0; j < m_racers.size() && free; ++j )
        {
            if ( static_cast<int>( j ) == i ) continue;
            const SkimoRacerS &o = m_racers[j];
            if ( o.m_mode == SkimoModeE::DOWN || o.m_mode == SkimoModeE::DONE || o.m_mode == SkimoModeE::WAIT ) continue;
            const bool there = std::fabs( o.m_off - lo ) < 0.8f || ( o.m_lane == l && std::fabs( o.m_off - r.m_off ) < 0.3f );
            if ( there && o.m_s > r.m_s - 1.8f && o.m_s < r.m_s + SkinGap + 1.5f ) free = false;
        }
        if ( free )
        {
            r.m_lane = l;
            return;
        }
    }
}

void SkimoHeat::moveFeet( int i, float dt )
{
    SkimoRacerS &r = m_racers[i];
    const int    f = 1 - r.m_stance;   // the foot sliding (or stepping)
    float        want = r.m_foot[f];
    if ( r.m_swingTime > 0.0f )
    {
        const float p = clampf( r.m_since / r.m_swingTime, 0.0f, 1.0f );
        const float e = 0.5f * ( p + smooth01( p ) );
        want = lerpf( r.m_swingFrom, r.m_swingTo, e );
    }
    // No foot past the next kick turn's corner or the next transition's place.
    float cap = 1e9f;
    if ( r.m_corner < static_cast<int>( m_course.corners().size() ) ) cap = m_course.corners()[r.m_corner].m_s;
    if ( r.m_trans < 3 ) cap = std::min( cap, m_course.stop( r.m_trans ) );
    want = std::min( want, cap );
    // The body between the feet stays a ski's length behind the racer ahead.
    const float lim = limit( i );
    const float most = 2.0f * lim - r.m_foot[r.m_stance];
    r.m_blocked = want > most;
    want = std::min( want, most );
    want = std::max( want, r.m_foot[f] );
    const float before = r.m_s;
    r.m_foot[f] = want;
    r.m_s = 0.5f * ( r.m_foot[0] + r.m_foot[1] );
    r.m_v = ( r.m_s - before ) / dt;
}

void SkimoHeat::beginSequence( SkimoRacerS &r, int kind )
{
    r.m_seq = SkimoSeqS{};
    r.m_seq.m_kind = kind;
    planPress( r );
}

void SkimoHeat::planPress( SkimoRacerS &r )
{
    if ( r.m_human >= 0 ) return;
    const SkimoRecipeS &rec = skimoRecipe( r.m_seq.m_kind );
    const float         w = m_rules.m_window;
    if ( r.m_rng.uniform() < r.m_fumble )
        r.m_seq.m_aiAt = rec.m_ring - 2.0f * w - 0.06f - r.m_rng.uniform() * 0.1f;   // too early: a fumble
    else
        r.m_seq.m_aiAt = rec.m_ring + clampf( r.m_rng.normal() * ( 0.25f * w + 0.4f * r.m_fumble ), -1.8f * w, 0.25f );
}

bool SkimoHeat::sequence( int i, const SkimoControlS &c, float dt )
{
    SkimoRacerS        &r = m_racers[i];
    SkimoSeqS          &q = r.m_seq;
    const SkimoRecipeS &rec = skimoRecipe( q.m_kind );
    const float         w = m_rules.m_window;
    q.m_clock += dt;
    q.m_total += dt;
    switch ( q.m_state )
    {
    case 0:
    {
        // A step that runs by itself goes on as soon as the one before is done (no ring, no wait).
        if ( rec.m_autoMask & ( 1 << q.m_step ) )
        {
            q.m_state = 1;
            q.m_clock = 0.0f;
            q.m_judge = 1;
            break;
        }
        // A player the game helps taps by itself as the ring closes.
        SkimoControlS help;
        if ( r.m_human >= 0 && r.m_helpSeq && q.m_clock >= rec.m_ring ) help.m_press[SI_ACTION] = true;
        // The ring closes; the press counts by how near to its closing it comes. Too early or the wrong input: a
        // fumble, and the step comes again.
        int pressed = -1;
        for ( int k = 0; k < SI_COUNT && pressed < 0; ++k )
            if ( c.m_press[k] || help.m_press[k] ) pressed = k;
        if ( r.m_human < 0 && q.m_clock >= q.m_aiAt ) pressed = rec.m_in[q.m_step];
        if ( pressed < 0 ) break;
        const float err = q.m_clock - rec.m_ring;
        q.m_judgeAge = 0.0f;
        if ( pressed != rec.m_in[q.m_step] || err < -2.0f * w )
        {
            q.m_judge = pressed != rec.m_in[q.m_step] ? -2 : -1;
            q.m_lost += FumbleTime + q.m_clock;
            q.m_state = 2;
            q.m_clock = 0.0f;
            ++q.m_errors;
            m_events.push_back( { i, 4, 0.0f } );
            break;
        }
        if ( err < -w )
            q.m_judge = 1;
        else if ( err <= w )
        {
            q.m_judge = 2;
            ++q.m_perfect;
        }
        else
        {
            q.m_judge = 0;
            q.m_lost += err - w;
        }
        q.m_state = 1;
        q.m_clock = 0.0f;
        m_events.push_back( { i, 3, static_cast<float>( q.m_judge ) } );
        break;
    }
    case 1:
        if ( q.m_clock >= rec.m_act[q.m_step] )
        {
            ++q.m_step;
            q.m_state = 0;
            q.m_clock = 0.0f;
            if ( q.m_step >= rec.m_count ) return true;
            planPress( r );
        }
        break;
    default:
        if ( q.m_clock >= FumbleTime )
        {
            q.m_state = 0;
            q.m_clock = 0.0f;
            planPress( r );
        }
        break;
    }
    return false;
}

void SkimoHeat::descend( int i, const SkimoControlS &c, float dt )
{
    SkimoRacerS &r = m_racers[i];
    const float  hw = m_course.halfWidth( r.m_s );
    // Down after a fall: the body slides to a stop on the line it had, then the racer is up and on.
    if ( r.m_fallT >= 0.0f )
    {
        r.m_fallT += dt;
        r.m_v = std::max( 0.0f, r.m_v - 6.0f * dt );
        r.m_phi = approach( r.m_phi, 0.0f, 1.5f, dt );
        r.m_tuck = 0.0f;
        r.m_lean = 0.0f;
        r.m_air = false;
        r.m_land = 0.0f;
        r.m_s += r.m_v * dt;
        r.m_y = m_course.place( r.m_s, r.m_off ).y;
        r.m_vy = 0.0f;
        if ( r.m_fallT >= SkimoFallSeconds )
        {
            r.m_fallT = -1.0f;
            r.m_v = std::max( r.m_v, 2.0f );
        }
    }
    else
    {
        // Steering: the skis' heading against the piste's; less of it in the tuck and at speed.
        r.m_tuck = approach( r.m_tuck, c.m_tuck ? 1.0f : 0.0f, 4.0f, dt );
        const float phiMax = ( 0.5f - 0.22f * r.m_tuck ) * clampf( 10.0f / std::max( r.m_v, 1.0f ), 0.35f, 1.0f );
        const float before = r.m_phi;
        if ( !r.m_air ) r.m_phi = approach( r.m_phi, clampf( c.m_steer, -1.0f, 1.0f ) * phiMax, 5.0f, dt );
        const float turnRate = ( r.m_phi - before ) / dt;
        // Along: gravity down the slope, the skis' friction, the air, and what carving a turn costs.
        const SkimoPointS p = m_course.at( r.m_s );
        const float       g = p.m_grade;
        float             a = -Gravity * g / std::sqrt( 1.0f + g * g );
        if ( !r.m_air ) a -= SkiFriction * ( r.m_human >= 0 ? careerBoost().m_glide : 1.0f ) * Gravity + 2.2f * r.m_phi * r.m_phi * r.m_v;   // a career's wax
        a -= 0.5f * AirRho * lerpf( UprightCdA, TuckCdA, r.m_tuck ) * r.m_v * r.m_v / Mass;
        r.m_v = std::max( 0.0f, r.m_v + a * dt );
        // On the flat top and in the stadium the racer skates on: never slower than a skating pace.
        if ( r.m_s < m_course.finish() && !r.m_air ) r.m_v = std::max( r.m_v, 4.8f );
        // Across: the heading carries the racer over; the piste's edge is soft snow.
        r.m_off += r.m_v * std::sin( r.m_phi ) * dt;
        if ( std::fabs( r.m_off ) > hw - 0.4f )
        {
            // Into the soft snow at the piste's edge: fast and steering across it the skis stop dead and the racer goes over
            // them; slower or nearly along it, it only brakes.
            if ( r.m_v > EdgeFallSpeed && std::fabs( r.m_phi ) > EdgeFallAngle && r.m_off * r.m_phi > 0.0f )
                fall( i, false );
            r.m_off = std::copysign( hw - 0.4f, r.m_off );
            r.m_phi *= 0.8f;
            r.m_v = std::max( 0.0f, r.m_v - 3.0f * dt );
        }
        // Others close beside: the one behind gives way.
        for ( size_t j = 0; j < m_racers.size(); ++j )
        {
            const SkimoRacerS &o = m_racers[j];
            if ( static_cast<int>( j ) == i || o.m_mode != SkimoModeE::DOWN ) continue;
            if ( o.m_s > r.m_s && o.m_s - r.m_s < 2.5f && std::fabs( o.m_off - r.m_off ) < 1.2f )
                r.m_off += ( r.m_off >= o.m_off ? 1.0f : -1.0f ) * 1.5f * dt;
        }
        // Up and down: on the snow it follows the ground; where the ground falls away faster than gravity pulls (the
        // kicker's lip), it flies until it meets the snow again.
        const float sNext = r.m_s + r.m_v * std::cos( r.m_phi ) * dt;
        const float yNext = m_course.place( sNext, r.m_off ).y;
        if ( !r.m_air )
        {
            const float vyGround = ( yNext - r.m_y ) / dt;
            if ( r.m_v > 6.0f && vyGround < r.m_vy - Gravity * dt - 0.4f )
            {
                r.m_air = true;
                r.m_airTime = 0.0f;
            }
            else
            {
                r.m_y = yNext;
                r.m_vy = vyGround;
            }
        }
        if ( r.m_air )
        {
            r.m_vy -= Gravity * dt;
            r.m_y += r.m_vy * dt;
            r.m_airTime += dt;
            if ( r.m_y <= yNext )
            {
                const float ground = ( m_course.place( sNext + 0.5f, r.m_off ).y - yNext ) / 0.5f * r.m_v;
                const float impact = std::max( 0.0f, ground - r.m_vy );
                r.m_land = clampf( impact / 6.0f, 0.2f, 1.0f );
                r.m_air = false;
                r.m_y = yNext;
                r.m_vy = ground;
                m_events.push_back( { i, 8, impact } );
                // Landed with the skis across the way it flies: they catch, and down it goes.
                if ( std::fabs( r.m_phi ) > LandFallAngle ) fall( i, true );
            }
        }
        r.m_land = std::max( 0.0f, r.m_land - 2.5f * dt );
        r.m_lean = approach( r.m_lean, clampf( turnRate * 0.25f + r.m_phi * 0.5f, -0.5f, 0.5f ) * clampf( r.m_v / 10.0f, 0.0f, 1.0f ), 6.0f, dt );
        if ( r.m_fallT < 0.0f ) r.m_s = sNext;
        // (COLDGOLD_FALL: the player thrown after so many seconds of the descent, to look at it.)
        if ( i == m_watched && r.m_falls == 0 && tumbleForcedAt() >= 0.0f && r.m_time >= tumbleForcedAt() ) fall( i, false );
    }
    // The gates: between the flags or a penalty.
    const std::vector<SkimoGateS> &gates = m_course.gates();
    while ( r.m_gate < static_cast<int>( gates.size() ) && r.m_s >= gates[r.m_gate].m_s )
    {
        const SkimoGateS &gt = gates[r.m_gate];
        const bool        through = std::fabs( r.m_off - gt.m_off ) <= gt.m_half;
        if ( !through )
        {
            ++r.m_missed;
            r.m_penalty += m_rules.m_gatePenalty;
        }
        m_events.push_back( { i, through ? 6 : 7, 0.0f } );
        ++r.m_gate;
    }
    if ( r.m_s >= m_course.finish() )
    {
        r.m_finish = r.m_time + r.m_penalty;
        r.m_splits[3] = r.m_time;
        r.m_mode = SkimoModeE::DONE;
        m_events.push_back( { i, 9, r.m_finish } );
    }
}

void SkimoHeat::fall( int i, bool landing )
{
    SkimoRacerS &r = m_racers[i];
    if ( r.m_fallT >= 0.0f ) return;
    r.m_fallT = 0.0f;
    r.m_fallV = r.m_v;
    r.m_fallSide = r.m_phi > 0.0f ? -1.0f : 1.0f;   // the skis went left: the body over to the right
    r.m_fallBack = landing;
    ++r.m_falls;
    m_events.push_back( { i, 10, r.m_v } );
}

void SkimoHeat::step( int i, const SkimoControlS &c, float dt )
{
    SkimoRacerS &r = m_racers[i];
    if ( r.m_mode != SkimoModeE::WAIT && r.m_mode != SkimoModeE::DONE ) r.m_time += dt;
    r.m_since += dt;
    r.m_strideAge += dt;
    r.m_seq.m_judgeAge += dt;
    switch ( r.m_mode )
    {
    case SkimoModeE::WAIT: heart( r, 92.0f, dt ); break;
    case SkimoModeE::SKIN:
    case SkimoModeE::BOOT:
    {
        // A stride: the left or the right foot, or the action for the next foot in turn.
        if ( c.m_press[SI_LEFT] )
            stride( i, 0 );
        else if ( c.m_press[SI_RIGHT] )
            stride( i, 1 );
        else if ( c.m_press[SI_ACTION] )
            stride( i, r.m_stance );
        // The lanes: fewer where the track narrows; one beside when held up where it is wide.
        const int n = m_course.lanes( r.m_s + 1.0f );
        if ( n == 1 )
            r.m_lane = 0;
        else if ( n == 2 && r.m_lane > 1 )
            r.m_lane = r.m_lane >= 3 ? 1 : 0;
        overtake( i );
        moveFeet( i, dt );
        // The lane's middle, or the place in the transition coming up.
        float want = m_course.laneOffset( r.m_lane, r.m_s );
        if ( r.m_trans < 3 && r.m_s > m_course.stop( r.m_trans ) - 4.0f )
            want = ( r.m_slot - 2.5f ) * 1.5f;
        const float move = 1.2f * dt;
        r.m_off += clampf( want - r.m_off, -move, move );
        // The work: the strides' pace, more on the steep and on foot; easing off between strides.
        if ( r.m_since > 1.3f ) r.m_intensity -= r.m_intensity * dt / 2.5f;
        const float g = clampf( m_course.at( r.m_s ).m_grade / 0.4f, 0.0f, 1.0f );
        heart( r, 62.0f + 128.0f * std::pow( std::max( r.m_intensity, 0.0f ), 1.3f ) + ( r.m_mode == SkimoModeE::BOOT ? 18.0f : 14.0f ) * g +
                      8.0f * r.m_acid,
               dt );
        // At a corner: the kick turn. At a transition's place: the change.
        const std::vector<SkimoCornerS> &cs = m_course.corners();
        if ( r.m_mode == SkimoModeE::SKIN && r.m_corner < static_cast<int>( cs.size() ) && r.m_s >= cs[r.m_corner].m_s - 0.12f )
        {
            const SkimoCornerS &k = cs[r.m_corner];
            r.m_mode = SkimoModeE::KICK;
            r.m_v = 0.0f;
            r.m_foot[0] = r.m_foot[1] = r.m_s = k.m_s;
            r.m_yawIn = k.m_yawIn;
            r.m_yawOut = k.m_yawOut;
            r.m_yaw = k.m_yawIn;
            beginSequence( r, k.m_turn > 0 ? SQ_KICK_LEFT : SQ_KICK_RIGHT );
        }
        else if ( r.m_trans < 3 && r.m_s >= m_course.stop( r.m_trans ) - 0.12f )
        {
            r.m_mode = SkimoModeE::TRANS;
            r.m_v = 0.0f;
            r.m_foot[0] = r.m_foot[1] = r.m_s = m_course.stop( r.m_trans );
            r.m_yaw = yawOf( m_course.at( r.m_s - 0.6f ).m_fwd );
            beginSequence( r, SQ_T1 + r.m_trans );
        }
        break;
    }
    case SkimoModeE::KICK:
    case SkimoModeE::TRANS:
    {
        heart( r, 128.0f, dt );
        r.m_v = 0.0f;
        // A kick turn turns the body as its steps go: half round with the first ski, all the way with the second.
        if ( r.m_mode == SkimoModeE::KICK )
        {
            float d = r.m_yawOut - r.m_yawIn;
            d = std::atan2( std::sin( d ), std::cos( d ) );
            const float u = r.m_seq.m_step == 0 ? 0.0f : r.m_seq.m_step == 1 ? ( r.m_seq.m_state == 1 ? 0.5f * smooth01( r.m_seq.m_clock / 0.55f ) : 0.0f )
                                                                              : 0.5f + ( r.m_seq.m_state == 1 ? 0.5f * smooth01( r.m_seq.m_clock / 0.5f ) : 0.0f );
            r.m_yaw = r.m_yawIn + d * u;
        }
        if ( !sequence( i, c, dt ) ) break;
        // The value: 0 a flaw, 1 a perfect kick turn, 2 a perfect transition.
        const bool flawless = r.m_seq.m_errors == 0 && r.m_seq.m_perfect == skimoRecipe( r.m_seq.m_kind ).m_count;
        m_events.push_back( { i, 5, flawless ? ( r.m_seq.m_kind >= SQ_T1 ? 2.0f : 1.0f ) : 0.0f } );
        if ( r.m_seq.m_errors == 0 && r.m_seq.m_perfect == skimoRecipe( r.m_seq.m_kind ).m_count ) ++r.m_perfects;
        r.m_seqLost += r.m_seq.m_lost;
        r.m_since = 2.0f;
        r.m_intensity *= 0.5f;
        if ( r.m_mode == SkimoModeE::KICK )
        {
            ++r.m_corner;
            r.m_mode = SkimoModeE::SKIN;
            r.m_s = r.m_foot[0] = r.m_foot[1] = r.m_s + 0.01f;
            r.m_swingFrom = r.m_swingTo = r.m_s;
            r.m_seq.m_kind = -1;
            break;
        }
        const int k = r.m_trans;
        r.m_splits[k] = r.m_time;
        ++r.m_trans;
        r.m_seq.m_kind = -1;
        if ( k < 2 )
        {
            // On foot up the bootpack, or on skins up the ridge; the next part's lane nearest the place.
            r.m_mode = k == 0 ? SkimoModeE::BOOT : SkimoModeE::SKIN;
            r.m_lane = r.m_slot >= 3 ? 1 : 0;
            r.m_swingFrom = r.m_swingTo = r.m_s;
            break;
        }
        // Into the descent: the place in the transition put into the descent's frame (it heads off to the side).
        {
            const float   s0 = r.m_s;
            const Vector3 lt = m_course.left( s0 - 0.6f ), fd = m_course.at( s0 + 0.5f ).m_fwd, ld = m_course.left( s0 + 0.5f );
            const Vector3 d = lt * r.m_off;
            r.m_s = s0 + Vector3DotProduct( d, fd );
            r.m_off = Vector3DotProduct( d, ld );
        }
        r.m_mode = SkimoModeE::DOWN;
        r.m_v = 2.6f;
        r.m_phi = 0.0f;
        r.m_air = false;
        r.m_y = m_course.place( r.m_s, r.m_off ).y;
        r.m_vy = 0.0f;
        break;
    }
    case SkimoModeE::DOWN:
        descend( i, c, dt );
        heart( r, 120.0f, dt );
        break;
    case SkimoModeE::DONE:
    {
        // Over the line: gliding out to a stop in the stadium, the poles up.
        r.m_v = std::max( 0.0f, r.m_v - ( r.m_v > 8.0f ? 6.0f : 3.5f ) * dt );
        r.m_tuck = approach( r.m_tuck, 0.0f, 3.0f, dt );
        r.m_lean = approach( r.m_lean, 0.0f, 3.0f, dt );
        r.m_phi = approach( r.m_phi, 0.0f, 3.0f, dt );
        r.m_s = std::min( r.m_s + r.m_v * dt, m_course.length() - 1.0f );
        r.m_off = approach( r.m_off, ( r.m_slot - 2.5f ) * 1.8f, 0.8f, dt );
        r.m_y = m_course.place( r.m_s, r.m_off ).y;
        r.m_air = false;
        heart( r, 105.0f, dt );
        break;
    }
    }
}

SkimoControlS SkimoHeat::autopilot( int i, float dt )
{
    ( void )dt;
    SkimoRacerS  &r = m_racers[i];
    SkimoControlS c;
    switch ( r.m_mode )
    {
    case SkimoModeE::SKIN:
    case SkimoModeE::BOOT:
    {
        // The pace: its cruising pace; harder off the start (for a good place before the single track) and up the
        // ridge (the descent comes next); a little calmer on foot; easing off near the red zone and with sour legs.
        float            pace = r.m_pace;
        const SkimoPartE part = m_course.part( r.m_s );
        if ( part == SkimoPartE::START && r.m_s < 70.0f ) pace += r.m_attack;
        if ( part == SkimoPartE::SKIN2 ) pace += r.m_attack * 0.8f;
        if ( part == SkimoPartE::BOOT ) pace -= 0.03f;
        if ( r.m_pulse > r.m_ease ) pace -= 0.08f;
        if ( r.m_acid > 0.2f ) pace -= 0.04f;
        const float want = slide( r ) / clampf( pace, 0.6f, 1.0f ) * ( 1.0f + r.m_rng.range( -0.015f, 0.015f ) );
        if ( r.m_since >= want ) c.m_press[r.m_stance == 0 ? SI_LEFT : SI_RIGHT] = true;
        break;
    }
    case SkimoModeE::DOWN:
    {
        // The line: through each gate a little inside its middle, back to the middle for the kicker; steered towards
        // it with a little lead; the tuck where it runs straight.
        const std::vector<SkimoGateS> &gates = m_course.gates();
        const float                    look = r.m_s + std::max( 4.0f, r.m_v * 0.45f );
        float                          target = 0.0f;
        const int                      next = r.m_gate;
        const float sPrev = next > 0 ? gates[next - 1].m_s : m_course.begins( SkimoPartE::DESCENT );
        const float oPrev = next > 0 ? gates[next - 1].m_off * 0.8f : 0.0f;
        const float sNext = next < static_cast<int>( gates.size() ) ? gates[next].m_s : m_course.kicker();
        const float oNext = next < static_cast<int>( gates.size() ) ? gates[next].m_off * 0.8f : 0.0f;
        target = lerpf( oPrev, oNext, smooth01( ( look - sPrev ) / std::max( sNext - sPrev, 1.0f ) ) );
        target += r.m_lineErr * std::sin( r.m_s * 0.05f + static_cast<float>( r.m_slot ) );
        const float err = target - r.m_off;
        c.m_steer = clampf( err * 0.5f - r.m_phi * 1.4f, -1.0f, 1.0f );
        c.m_tuck = std::fabs( err ) < 0.9f && ( sNext - r.m_s > 22.0f || next >= static_cast<int>( gates.size() ) ) && r.m_lineErr < 1.2f;
        break;
    }
    default: break;
    }
    return c;
}

void SkimoHeat::update( float dt, const SkimoControlS *controls )
{
    if ( controls )
        for ( size_t i = 0; i < m_racers.size(); ++i )
            if ( m_racers[i].m_human >= 0 )
            {
                for ( int k = 0; k < SI_COUNT; ++k ) m_pending[i].m_press[k] = m_pending[i].m_press[k] || controls[i].m_press[k];
                m_pending[i].m_steer = controls[i].m_steer;
                m_pending[i].m_tuck = controls[i].m_tuck;
            }
    m_rest += dt;
    while ( m_rest >= Step )
    {
        m_rest -= Step;
        if ( m_started ) m_clock += Step;
        for ( size_t i = 0; i < m_racers.size(); ++i )
        {
            if ( m_racers[i].m_puppet ) continue;
            SkimoControlS c;
            if ( controls && m_racers[i].m_human >= 0 )
            {
                c = m_pending[i];
                for ( bool &p : m_pending[i].m_press ) p = false;
                // The descent: a neutral stick leaves the line through the gates and the tuck to the autopilot.
                if ( m_racers[i].m_mode == SkimoModeE::DOWN )
                {
                    const SkimoControlS ai = autopilot( static_cast<int>( i ), Step );
                    if ( std::fabs( c.m_steer ) < 0.15f ) c.m_steer = ai.m_steer;
                    if ( !c.m_tuck ) c.m_tuck = ai.m_tuck;
                }
            }
            else
                c = autopilot( static_cast<int>( i ), Step );
            step( static_cast<int>( i ), c, Step );
        }
    }
}

SkimoLookS SkimoHeat::look( int i ) const
{
    const SkimoRacerS &r = m_racers[i];
    SkimoLookS         L;
    L.m_mode = r.m_mode;
    L.m_pulse = r.m_pulse;
    L.m_v = r.m_v;
    L.m_clock = m_clock + static_cast<float>( i ) * 1.7f;
    L.m_grade = m_course.at( r.m_s ).m_grade;
    L.m_onBack = r.m_mode == SkimoModeE::BOOT || ( r.m_mode == SkimoModeE::TRANS && r.m_trans == 1 );
    L.m_skins = r.m_trans < 2 || ( r.m_trans == 2 && r.m_mode != SkimoModeE::DOWN && r.m_mode != SkimoModeE::DONE );
    L.m_seq = r.m_seq.m_kind;
    L.m_seqStep = r.m_seq.m_step;
    L.m_seqState = r.m_seq.m_state;
    if ( r.m_seq.m_kind >= 0 )
    {
        const SkimoRecipeS &rec = skimoRecipe( r.m_seq.m_kind );
        const float         len = r.m_seq.m_state == 1 ? rec.m_act[std::min( r.m_seq.m_step, rec.m_count - 1 )] : r.m_seq.m_state == 2 ? FumbleTime : rec.m_ring;
        L.m_seqU = clampf( r.m_seq.m_clock / std::max( len, 0.01f ), 0.0f, 1.0f );
    }
    L.m_yawIn = r.m_yawIn;
    L.m_yawOut = r.m_yawOut;
    const float fwdYaw = yawOf( m_course.at( r.m_s ).m_fwd );
    auto        leftOf = []( float yaw ) { return Vector3{ std::cos( yaw ), 0.0f, -std::sin( yaw ) }; };
    auto        fwdOf = []( float yaw ) { return Vector3{ std::sin( yaw ), 0.0f, std::cos( yaw ) }; };
    // The snow's slope under a ski heading this way.
    auto        slopeAlong = [&]( Vector3 p, float yaw )
    {
        const Vector3 f = fwdOf( yaw ) * 0.4f;
        return std::atan( ( m_course.height( p.x + f.x, p.z + f.z ) - m_course.height( p.x - f.x, p.z - f.z ) ) / 0.8f );
    };
    switch ( r.m_mode )
    {
    case SkimoModeE::DOWN:
    case SkimoModeE::DONE:
    {
        L.m_pos = m_course.place( r.m_s, r.m_off );
        L.m_pos.y = r.m_y;
        L.m_yaw = fwdYaw + r.m_phi;
        L.m_tuck = r.m_tuck;
        L.m_lean = r.m_lean;
        L.m_air = r.m_air ? r.m_airTime : 0.0f;
        L.m_land = r.m_land;
        if ( r.m_fallT >= 0.0f )
        {
            L.m_fallT = r.m_fallT;
            L.m_fallVel = m_course.at( r.m_s ).m_fwd * r.m_fallV;
            L.m_fallSide = r.m_fallSide;
            L.m_fallBack = r.m_fallBack;
            L.m_ground = []( const void *d, float x, float z ) { return static_cast<const SkimoCourse *>( d )->height( x, z ); };
            L.m_groundOf = &m_course;
        }
        const float pitch = r.m_air ? std::atan2( r.m_vy, std::max( r.m_v, 1.0f ) ) * 0.6f : std::atan( m_course.at( r.m_s ).m_grade );
        for ( int k = 0; k < 2; ++k )
        {
            L.m_foot[k] = L.m_pos + leftOf( L.m_yaw ) * ( k == 0 ? 0.12f : -0.12f );
            L.m_footYaw[k] = L.m_yaw;
            L.m_footPitch[k] = pitch;
        }
        L.m_swing = 1.0f;
        break;
    }
    case SkimoModeE::KICK:
    {
        // The corner: the uphill ski (inside the turn) lifted and swung round first, the other after it; each one
        // turns about its own binding beside the corner, the tips crossing over the tails.
        const Vector3 C = m_course.place( r.m_s, 0.0f );
        L.m_pos = C;
        L.m_yaw = r.m_yaw;
        float d = r.m_yawOut - r.m_yawIn;
        d = std::atan2( std::sin( d ), std::cos( d ) );
        const int   inner = d > 0.0f ? 0 : 1;
        const int   step = r.m_seq.m_step, state = r.m_seq.m_state;
        const float u = L.m_seqU;
        for ( int k = 0; k < 2; ++k )
        {
            const int mine = k == inner ? 1 : 2;   // the step that moves this ski
            float     fu = step > mine ? 1.0f : step == mine && state == 1 ? smooth01( u ) : 0.0f;
            float     lift = step == mine && state == 1 ? std::sin( Pi * u ) : 0.0f;
            if ( step == mine && state == 2 ) lift = 0.4f * std::sin( Pi * std::min( 1.0f, u * 1.6f ) );   // a fumble: it slips back
            const float yaw = r.m_yawIn + d * fu;
            L.m_footYaw[k] = yaw;
            // Kicked up by the tip: the tail stays on the snow as the pivot, the binding rises with the tip.
            L.m_lift[k] = 0.72f * std::sin( 0.7f * lift );
            L.m_foot[k] = C + leftOf( yaw ) * ( k == 0 ? 0.13f : -0.13f ) + fwdOf( yaw ) * ( 0.72f * ( 1.0f - std::cos( 0.7f * lift ) ) );
            L.m_footPitch[k] = slopeAlong( L.m_foot[k], yaw ) + 0.7f * lift;
        }
        // The poles: planted wide, the uphill one ahead, the other behind, from the first step on.
        const bool planted = step > 0 || ( state == 1 && u > 0.5f );
        const Vector3 fi = fwdOf( r.m_yawIn ), li = leftOf( r.m_yawIn );
        for ( int k = 0; k < 2; ++k )
        {
            const float side = k == 0 ? 1.0f : -1.0f;
            const bool  up = k == inner;
            const Vector3 p = C + li * ( side * 0.55f ) + fi * ( up ? 0.25f : -0.40f );
            L.m_plant[k] = { p.x, m_course.height( p.x, p.z ), p.z };
            L.m_planted[k] = planted;
        }
        L.m_swing = 1.0f;
        break;
    }
    case SkimoModeE::TRANS:
    {
        L.m_pos = m_course.place( r.m_s, r.m_off );
        L.m_yaw = yawOf( m_course.at( r.m_s - 0.6f ).m_fwd );
        // T3's last step turns the racer towards the descent.
        if ( r.m_seq.m_kind == SQ_T3 && r.m_seq.m_step >= 3 )
        {
            float d = yawOf( m_course.at( r.m_s + 1.0f ).m_fwd ) - L.m_yaw;
            d = std::atan2( std::sin( d ), std::cos( d ) );
            L.m_yaw += d * ( r.m_seq.m_step > 3 ? 1.0f : r.m_seq.m_state == 1 ? smooth01( L.m_seqU ) : 0.0f );
        }
        for ( int k = 0; k < 2; ++k )
        {
            L.m_foot[k] = L.m_pos + leftOf( L.m_yaw ) * ( k == 0 ? 0.12f : -0.12f );
            L.m_footYaw[k] = L.m_yaw;
            L.m_footPitch[k] = 0.0f;
        }
        L.m_swing = 1.0f;
        break;
    }
    default:
    {
        // On skins or on foot: the feet where they are along the track, the body between them. On skins the stride
        // is drawn shorter than it runs (0.62): the standing ski glides on a little as the skins let it, so the
        // feet never stand wider apart than a racer's legs reach.
        L.m_pos = m_course.place( r.m_s, r.m_off );
        L.m_yaw = fwdYaw;
        const bool  boot = r.m_mode == SkimoModeE::BOOT;
        const float scale = boot ? 1.0f : r.m_mode == SkimoModeE::WAIT ? 0.0f : 0.62f;
        for ( int k = 0; k < 2; ++k )
        {
            const float side = k == 0 ? 0.12f : -0.12f;
            float       fs = r.m_s + ( r.m_foot[k] - r.m_s ) * scale;
            if ( r.m_mode == SkimoModeE::WAIT ) fs = r.m_s + ( k == 0 ? 0.18f : -0.12f );   // ready: the left foot ahead
            L.m_foot[k] = m_course.place( fs, r.m_off + side );
            L.m_footYaw[k] = L.m_yaw;
            L.m_footPitch[k] = boot ? 0.0f : std::atan( m_course.at( fs ).m_grade );
        }
        L.m_stance = r.m_stance;
        L.m_swing = r.m_swingTime > 0.0f ? clampf( r.m_since / r.m_swingTime, 0.0f, 1.0f ) : 1.0f;
        const int f = 1 - r.m_stance;
        if ( boot )
            L.m_lift[f] = ( r.m_swingTo - r.m_swingFrom > 0.05f ? 0.14f : 0.0f ) * std::sin( Pi * L.m_swing );
        else
            L.m_lift[f] = 0.015f * std::sin( Pi * L.m_swing );
        // The pole on the side of the moving foot went in ahead as the stride began and pushes while the body passes
        // it; the other swings forward.
        const float bodyStart = 0.5f * ( r.m_foot[r.m_stance] + r.m_swingFrom );
        for ( int k = 0; k < 2; ++k )
        {
            const float side = k == 0 ? 1.0f : -1.0f;
            if ( r.m_mode == SkimoModeE::WAIT )
            {
                L.m_plant[k] = m_course.place( r.m_s + 0.15f, r.m_off + side * 0.38f );
                L.m_planted[k] = true;
                continue;
            }
            L.m_plant[k] = m_course.place( bodyStart + ( boot ? 0.55f : 0.42f ), r.m_off + side * 0.30f );
            L.m_planted[k] = k == f && L.m_swing < 0.92f && r.m_since < 1.2f;
        }
        break;
    }
    }
    // Everything stands on the groomed track, a few centimetres over the snow beneath it.
    const Vector3 top = { 0.0f, SkimoCourse::trackTop(), 0.0f };
    L.m_pos = L.m_pos + top;
    for ( int k = 0; k < 2; ++k )
    {
        L.m_foot[k] = L.m_foot[k] + top;
        L.m_plant[k] = L.m_plant[k] + top;
    }
    return L;
}

float skimoSolo( const SkimoCourse &course, const SkimoRulesS &rules, float level, float pace, float *splits )
{
    SkimoHeat   h( course, rules );
    SkimoRacerS r;
    r.m_level = level;
    r.m_pace = pace;
    r.m_ease = 184.0f;
    r.m_fumble = 0.0f;
    r.m_lineErr = 0.0f;
    r.m_slot = 2;
    r.m_rng.reseed( 99 );
    h.add( r );
    h.go();
    for ( int k = 0; k < 120 * 900 && !h.over(); ++k ) h.update( Step, nullptr );
    const SkimoRacerS &done = h.racers()[0];
    if ( splits )
        for ( int k = 0; k < 4; ++k ) splits[k] = done.m_splits[k];
    return done.m_finish > 0.0f ? done.m_finish : -1.0f;
}

}   // namespace coldgold
