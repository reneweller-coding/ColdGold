/**
 * @file EisstockPlay.cpp
 * @brief Eisstockschießen without pictures: the ice, the stocks' and the Daube's physics, the rules of both games
 *        and the computer's throws.
 * @author Rene Weller
 */
#include "EisstockPlay.h"

#include "Cue.h"
#include "EisstockLook.h"

#include "Physics.h"

#include <algorithm>

namespace coldgold
{

using namespace eisstock;

namespace
{

constexpr float SteelBounce = 0.82f;    ///< steel ring on steel ring (the body's damping insert takes the rest)
constexpr float RubberBounce = 0.55f;   ///< a stock on the rubber Daube
constexpr float Tie = 0.001f;           ///< nearer than this counts as equally near (the measure's millimetre)

/**
 * @brief The computer's skill per level, the errors of its execution: the line at the Mittelkreuz (m), the speed (share).
 *        The beginner's rival is a guest at the village rink (his placed stocks miss the Daube by more than a metre), the
 *        normal one a club player (half a metre, now and then a stock too long), the pro a Moar of the national team.
 */
constexpr float AimSigma[3] = { 0.30f, 0.11f, 0.05f };
constexpr float SpeedSigma[3] = { 0.036f, 0.014f, 0.007f };

/**
 * @param[in] p    a point
 * @param[in] dir  the Kehre's direction
 * @return how far it lies along the throw from the release point (m)
 */
float alongOf( Vector2 p, int dir )
{
    return ( p.x - releasePoint( dir ).x ) * static_cast<float>( dir );
}

/**
 * @brief A lone stock until it passes a distance along the throw (to aim a hit).
 * @param[in]  s       the stock
 * @param[in]  ice     the ice
 * @param[in]  along   the distance from the release point
 * @param[in]  dir     the Kehre's direction
 * @param[out] passed  it got that far
 * @return where it crossed it (or rested)
 */
Vector2 passAt( IceBodyS s, const IceS &ice, float along, int dir, bool &passed )
{
    std::vector<IceBodyS> one{ s };
    passed = false;
    for ( int k = 0; k < 120 * 40; ++k )
    {
        const Vector2 before = one[0].m_pos;
        stepIce( one, ice, LookStep, nullptr );
        const float a0 = alongOf( before, dir ), a1 = alongOf( one[0].m_pos, dir );
        if ( a1 >= along && a0 < along )
        {
            passed = true;
            return Vector2Lerp( before, one[0].m_pos, ( along - a0 ) / std::max( a1 - a0, 1e-6f ) );
        }
        if ( !anyMoving( one ) ) break;
    }
    return one[0].m_pos;
}

/**
 * @brief How good the ice lies for a team: the count as it stands; while stocks are still to come a little less of it,
 *        and a little for each stock near the Daube (they are hard to get past).
 * @param[in] b     the bodies
 * @param[in] f     the field
 * @param[in] team  for whom
 * @param[in] left  stocks still to be thrown in the Kehre (both teams)
 * @return the value
 */
float judgeIce( const std::vector<IceBodyS> &b, const FieldS &f, int team, int left )
{
    const KehreS k = countKehre( b, f );
    float        e = k.m_team == team ? static_cast<float>( k.m_points )
                     : k.m_team >= 0  ? -static_cast<float>( k.m_points )
                                      : 0.0f;
    if ( left <= 0 ) return e;
    e *= 0.85f;
    const IceBodyS &daube = b[0];
    for ( const IceBodyS &s : b )
    {
        if ( s.m_dead || s.m_team < 0 || s.m_team > 1 || !touches( s, f ) ) continue;
        const float g = gapTo( s, daube );
        if ( g < 1.0f ) e += ( s.m_team == team ? 0.25f : -0.25f ) * ( 1.0f - g );
    }
    return e;
}

/**
 * @return a stock of a team placed on the ice at rest
 * @param[in] at    where
 * @param[in] team  whose (2 a Zielstock)
 */
IceBodyS stockAt( Vector2 at, int team )
{
    IceBodyS s;
    s.m_pos = at;
    s.m_team = team;
    return s;
}

/** @return the Daube at rest on a point */
IceBodyS daubeAt( Vector2 at )
{
    IceBodyS d;
    d.m_pos = at;
    d.m_radius = DaubeR;
    d.m_mass = DaubeMass;
    d.m_mu = DaubeMu;
    d.m_team = -1;
    return d;
}

}   // namespace

Vector2 IceS::slope( Vector2 p ) const
{
    if ( m_waves <= 0.0f ) return { 0.0f, 0.0f };
    // A height field of a few millimetres: long, shallow waves and shorter ripples (frozen wind and the hose).
    const float sx = static_cast<float>( m_seed % 97u ) * 1.37f, sz = static_cast<float>( m_seed % 89u ) * 2.11f;
    auto        height = [&]( float x, float z )
    {
        return 0.0150f * ( valueNoise( x / 6.5f + sx, z / 4.0f + sz ) - 0.5f ) +
               0.0060f * ( valueNoise( x / 2.6f - sz, z / 1.8f + sx ) - 0.5f );
    };
    const float e = 0.2f;
    return Vector2{ height( p.x + e, p.y ) - height( p.x - e, p.y ), height( p.x, p.y + e ) - height( p.x, p.y - e ) } *
           ( m_waves / ( 2.0f * e ) );
}

float IceS::grip( Vector2 p ) const
{
    if ( m_rough <= 0.0f ) return 1.0f;
    const float sx = static_cast<float>( m_seed % 83u ) * 1.91f;
    return 1.0f + 0.07f * m_rough * ( 2.0f * valueNoise( p.x / 2.3f + sx, p.y / 1.6f - sx ) - 1.0f );
}

FieldS fieldFor( int dir, EisScoringE scoring )
{
    FieldS f;
    f.m_scoring = scoring;
    if ( dir > 0 )
    {
        f.m_x0 = NearSpot + Reach - 0.5f * FieldLength;
        f.m_x1 = f.m_x0 + FieldLength;
    }
    else
    {
        f.m_x1 = FarSpot - Reach + 0.5f * FieldLength;
        f.m_x0 = f.m_x1 - FieldLength;
    }
    f.m_dir = dir > 0 ? 1 : -1;
    return f;
}

Vector2 releasePoint( int dir )
{
    return dir > 0 ? Vector2{ NearSpot + ReleaseAhead, 0.0f } : Vector2{ FarSpot - ReleaseAhead, 0.0f };
}

bool touches( const IceBodyS &b, const FieldS &f )
{
    const Vector2 near = { clampf( b.m_pos.x, f.m_x0, f.m_x1 ), clampf( b.m_pos.y, -FieldHalf, FieldHalf ) };
    return Vector2Distance( near, b.m_pos ) <= b.m_radius;
}

float gapTo( const IceBodyS &stock, const IceBodyS &daube )
{
    return std::max( 0.0f, Vector2Distance( stock.m_pos, daube.m_pos ) - stock.m_radius - daube.m_radius );
}

void stepIce( std::vector<IceBodyS> &bodies, const IceS &ice, float dt, std::vector<IceHitS> *hits )
{
    // Sliding: the sole's friction (more or less where the ice is rougher) and the ice's slope.
    for ( IceBodyS &b : bodies )
    {
        if ( b.m_dead ) continue;
        const float v = Vector2Length( b.m_vel );
        b.m_yaw += b.m_spin * dt;
        b.m_spin *= std::exp( -( v > 0.05f ? 0.7f : 6.0f ) * dt );
        if ( v < 1e-5f )
        {
            b.m_vel = { 0.0f, 0.0f };
            continue;
        }
        const float decel = b.m_mu * ice.grip( b.m_pos ) * Gravity / ice.m_pace;
        if ( v <= decel * dt )
        {
            b.m_vel = { 0.0f, 0.0f };
            continue;
        }
        const Vector2 dir = b.m_vel / v;
        b.m_vel = dir * ( v - decel * dt ) - ice.slope( b.m_pos ) * ( Gravity * dt );
        b.m_pos = b.m_pos + b.m_vel * dt;
    }
    // Collisions: steel rings bounce well, the rubber Daube less; the light Daube flies off a heavy stock.
    for ( size_t i = 0; i < bodies.size(); ++i )
        for ( size_t j = i + 1; j < bodies.size(); ++j )
        {
            IceBodyS &a = bodies[i], &b = bodies[j];
            if ( a.m_dead || b.m_dead ) continue;
            const Vector2 d = b.m_pos - a.m_pos;
            const float   dist = Vector2Length( d ), reach = a.m_radius + b.m_radius;
            if ( dist >= reach || dist < 1e-6f ) continue;
            const Vector2 n = d / dist;
            const float   ia = 1.0f / a.m_mass, ib = 1.0f / b.m_mass, sum = ia + ib;
            const float   overlap = reach - dist;
            a.m_pos = a.m_pos - n * ( overlap * ia / sum );
            b.m_pos = b.m_pos + n * ( overlap * ib / sum );
            const float closing = Vector2DotProduct( a.m_vel - b.m_vel, n );
            if ( closing <= 0.0f ) continue;
            const float bounce = a.m_team < 0 || b.m_team < 0 ? RubberBounce : SteelBounce;
            const float j0 = ( 1.0f + bounce ) * closing / sum;
            a.m_vel = a.m_vel - n * ( j0 * ia );
            b.m_vel = b.m_vel + n * ( j0 * ib );
            // A glancing blow sets them turning (only to look at: the grip of the Stiel swings round).
            const Vector2 t = { -n.y, n.x };
            const float   slide = Vector2DotProduct( a.m_vel - b.m_vel, t );
            a.m_spin += slide * 2.5f / a.m_radius * 0.1f;
            b.m_spin -= slide * 2.5f / b.m_radius * 0.1f;
            a.m_hit = b.m_hit = true;
            if ( hits ) hits->push_back( { closing, static_cast<int>( i ), static_cast<int>( j ) } );
        }
    // The snow banks swallow a stock, the wooden sills at the ends give it a dull knock back.
    for ( size_t i = 0; i < bodies.size(); ++i )
    {
        IceBodyS &b = bodies[i];
        if ( b.m_dead ) continue;
        const float side = b.m_pos.y > 0.0f ? 1.0f : -1.0f;
        if ( std::fabs( b.m_pos.y ) + b.m_radius > BankZ )
        {
            b.m_pos.y = side * ( BankZ - b.m_radius );
            if ( b.m_vel.y * side > 0.0f )
            {
                b.m_vel.y *= -0.15f;
                b.m_vel.x *= 0.5f;
            }
        }
        for ( float sill : { NearSill, FarSill } )
        {
            const float s = sill > 0.0f ? 1.0f : -1.0f;
            if ( ( b.m_pos.x + s * b.m_radius - sill ) * s > 0.0f )
            {
                b.m_pos.x = sill - s * b.m_radius;
                if ( b.m_vel.x * s > 0.0f )
                {
                    if ( hits ) hits->push_back( { std::fabs( b.m_vel.x ), static_cast<int>( i ), -1 } );
                    b.m_vel.x *= -0.3f;
                    b.m_vel.y *= 0.7f;
                }
            }
        }
    }
}

bool anyMoving( const std::vector<IceBodyS> &bodies )
{
    for ( const IceBodyS &b : bodies )
        if ( !b.m_dead && Vector2LengthSqr( b.m_vel ) > 1e-8f ) return true;
    return false;
}

void settleIce( std::vector<IceBodyS> &bodies, const IceS &ice, float step )
{
    const int steps = static_cast<int>( 60.0f / step );
    for ( int k = 0; k < steps && anyMoving( bodies ); ++k ) stepIce( bodies, ice, step, nullptr );
    for ( IceBodyS &b : bodies ) b.m_vel = { 0.0f, 0.0f };
}

IceBodyS launched( const ThrowS &t, int dir, int team, float slip )
{
    const Vector2 from = releasePoint( dir );
    const Vector2 at = { fieldFor( dir ).cross().x, static_cast<float>( dir ) * t.m_aim };
    IceBodyS      s;
    s.m_pos = from;
    s.m_vel = Vector2Rotate( Vector2Normalize( at - from ), slip ) * t.m_speed;
    s.m_team = team;
    return s;
}

float slideFor( float v )
{
    return ReleaseAhead + v * v / ( 2.0f * StockMu * Gravity );
}

float speedForSwing( float p )
{
    // Three quarters of the swing reach from a short push to the field's back line, the last quarter is the Schuss.
    auto reach = []( float d ) { return std::sqrt( 2.0f * StockMu * Gravity * std::max( d - ReleaseAhead, 0.1f ) ); };
    p = clampf( p, 0.0f, 1.0f );
    if ( p <= 0.75f ) return reach( 4.0f + p * ( 27.5f - 4.0f ) / 0.75f );
    return lerpf( reach( 27.5f ), VMax, ( p - 0.75f ) / 0.25f );
}

float swingForSpeed( float v )
{
    const float top = speedForSwing( 0.75f );
    if ( v >= top ) return clampf( 0.75f + 0.25f * ( v - top ) / ( VMax - top ), 0.0f, 1.0f );
    const float d = slideFor( v );
    return clampf( ( d - 4.0f ) * 0.75f / ( 27.5f - 4.0f ), 0.0f, 1.0f );
}

Vector2 runAloneIce( IceBodyS s, const IceS &ice, std::vector<Vector2> *path )
{
    std::vector<IceBodyS> one{ s };
    one[0].m_dead = false;
    for ( int k = 0; k < 120 * 40; ++k )
    {
        stepIce( one, ice, LookStep, nullptr );
        if ( path && k % 6 == 0 ) path->push_back( one[0].m_pos );
        if ( !anyMoving( one ) ) break;
    }
    return one[0].m_pos;
}

ThrowS solvePlace( Vector2 target, int dir, const IceS &ice )
{
    const Vector2 from = releasePoint( dir );
    const float   crossAlong = alongOf( fieldFor( dir ).cross(), dir );
    const float   want = std::max( alongOf( target, dir ), 1.0f );
    ThrowS        t;
    t.m_aim = target.y * static_cast<float>( dir ) * crossAlong / want;
    t.m_speed = std::sqrt( 2.0f * StockMu * Gravity * Vector2Distance( target, from ) );
    for ( int it = 0; it < 6; ++it )
    {
        const Vector2 end = runAloneIce( launched( t, dir, 0 ), ice );
        const float   run = std::max( alongOf( end, dir ), 0.5f );
        t.m_speed = std::min( t.m_speed * std::sqrt( want / run ), VMax );
        t.m_aim -= ( end.y - target.y ) * static_cast<float>( dir ) * crossAlong / run;
        t.m_aim = clampf( t.m_aim, -2.6f, 2.6f );
    }
    return t;
}

ThrowS solveHit( Vector2 target, float speed, int dir, const IceS &ice )
{
    const float crossAlong = alongOf( fieldFor( dir ).cross(), dir );
    const float want = std::max( alongOf( target, dir ), 1.0f );
    ThrowS      t;
    t.m_speed = std::min( speed, VMax );
    t.m_aim = target.y * static_cast<float>( dir ) * crossAlong / want;
    for ( int it = 0; it < 4; ++it )
    {
        bool          passed = false;
        const Vector2 at = passAt( launched( t, dir, 0 ), ice, want, dir, passed );
        if ( !passed ) t.m_speed = std::min( t.m_speed * 1.1f, VMax );
        t.m_aim -= ( at.y - target.y ) * static_cast<float>( dir ) * crossAlong / want;
        t.m_aim = clampf( t.m_aim, -2.6f, 2.6f );
    }
    return t;
}

KehreS countKehre( const std::vector<IceBodyS> &bodies, const FieldS &f )
{
    KehreS          k;
    const IceBodyS *daube = nullptr;
    for ( const IceBodyS &b : bodies )
        if ( b.m_team < 0 ) daube = &b;
    if ( !daube ) return k;
    std::vector<float> near[2];
    for ( const IceBodyS &b : bodies )
    {
        if ( b.m_dead || b.m_team < 0 || b.m_team > 1 || !touches( b, f ) ) continue;
        near[b.m_team].push_back( gapTo( b, *daube ) );
    }
    for ( int t = 0; t < 2; ++t )
    {
        std::sort( near[t].begin(), near[t].end() );
        if ( !near[t].empty() ) k.m_best[t] = near[t][0];
    }
    if ( near[0].empty() && near[1].empty() ) return k;
    if ( std::fabs( k.m_best[0] - k.m_best[1] ) < Tie )
    {
        k.m_tie = true;
        return k;
    }
    const int lead = k.m_best[0] < k.m_best[1] ? 0 : 1;
    int       n = 0;
    for ( float d : near[lead] )
        if ( d < k.m_best[1 - lead] - Tie ) ++n;
    k.m_team = lead;
    k.m_stocks = n;
    k.m_points = kehrePoints( n, f.m_scoring );
    return k;
}

bool tidyField( std::vector<IceBodyS> &bodies, const FieldS &f )
{
    for ( IceBodyS &b : bodies )
    {
        b.m_vel = { 0.0f, 0.0f };
        if ( b.m_team >= 0 && !b.m_dead && !touches( b, f ) ) b.m_dead = true;
    }
    IceBodyS *daube = nullptr;
    for ( IceBodyS &b : bodies )
        if ( b.m_team < 0 ) daube = &b;
    if ( !daube || touches( *daube, f ) ) return false;
    // Back on the Mittelkreuz; a stock lying there goes aside (or, centred on it, towards the front line).
    daube->m_pos = f.cross();
    for ( int pass = 0; pass < 6; ++pass )
    {
        bool moved = false;
        for ( IceBodyS &s : bodies )
        {
            if ( s.m_dead || s.m_team < 0 ) continue;
            const float   reach = s.m_radius + daube->m_radius + 0.003f;
            const Vector2 d = s.m_pos - daube->m_pos;
            if ( Vector2Length( d ) >= reach ) continue;
            if ( std::fabs( d.y ) > 0.01f )
                s.m_pos.y = daube->m_pos.y +
                            ( d.y > 0.0f ? 1.0f : -1.0f ) * std::sqrt( std::max( reach * reach - d.x * d.x, 0.0f ) );
            else
                s.m_pos.x = daube->m_pos.x - static_cast<float>( f.m_dir ) * reach;
            moved = true;
        }
        // Stocks pushed onto others make room in turn.
        for ( size_t i = 0; i < bodies.size(); ++i )
            for ( size_t j = i + 1; j < bodies.size(); ++j )
            {
                IceBodyS &a = bodies[i], &b = bodies[j];
                if ( a.m_dead || b.m_dead || a.m_team < 0 || b.m_team < 0 ) continue;
                const Vector2 d = b.m_pos - a.m_pos;
                const float   dist = Vector2Length( d ), reach = a.m_radius + b.m_radius;
                if ( dist >= reach || dist < 1e-6f ) continue;
                b.m_pos = b.m_pos + d / dist * ( reach - dist + 0.002f );
                moved = true;
            }
        if ( !moved ) break;
    }
    return true;
}

int nextTeam( const std::vector<IceBodyS> &bodies, const FieldS &f, const int thrown[2], int last, int anspiel )
{
    if ( thrown[0] >= 4 && thrown[1] >= 4 ) return -1;
    if ( thrown[0] >= 4 ) return 1;
    if ( thrown[1] >= 4 ) return 0;
    if ( last < 0 ) return anspiel;
    const KehreS k = countKehre( bodies, f );
    return k.m_team < 0 ? last : 1 - k.m_team;
}

ThrowS withErrors( const ThrowS &t, int level, Rng &rng, float scale )
{
    level = std::clamp( level, 0, 2 );
    ThrowS out = t;
    out.m_aim += rng.normal() * AimSigma[level] * scale;
    out.m_speed = std::min( out.m_speed * ( 1.0f + rng.normal() * SpeedSigma[level] * scale ), VMax );
    return out;
}

PlanS planThrow( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                 int level, const IceS &ice, Rng &rng )
{
    PlanS plan = planSearch( bodies, f, dir, team, thrown, level, ice );
    plan.m_throw = withErrors( plan.m_throw, level, rng );
    return plan;
}

PlanS planSearch( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                  int level, const IceS &ice )
{
    return rankPlans( bodies, f, dir, team, thrown, level, ice ).front();
}

std::vector<PlanS> rankPlans( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                              int level, const IceS &ice )
{
    level = std::clamp( level, 0, 2 );
    const IceBodyS    &daube = bodies[0];
    const Vector2      fwd = { static_cast<float>( dir ), 0.0f }, right = { 0.0f, static_cast<float>( dir ) };
    const float        touch = StockR + DaubeR;
    std::vector<PlanS> cands;
    auto               inField = [&]( Vector2 p )
    {
        return Vector2{ clampf( p.x, f.m_x0 + 0.2f, f.m_x1 - 0.2f ),
                        clampf( p.y, -FieldHalf + 0.15f, FieldHalf - 0.15f ) };
    };
    // Placed: up against the Daube in front, beside it, behind it, and a stock short of it that guards.
    const Vector2 spots[] = { { -touch - 0.02f, 0.0f }, { -0.2f, 0.25f },        { -0.2f, -0.25f }, { 0.08f, 0.3f },
                              { 0.08f, -0.3f },         { touch + 0.04f, 0.0f }, { -0.75f, 0.05f } };
    for ( Vector2 o : spots )
    {
        const Vector2 p = inField( daube.m_pos + fwd * o.x + right * o.y );
        cands.push_back( { solvePlace( p, dir, ice ), p, 0 } );
    }
    // Schüsse at the other team's stocks in the field: square on, and a little off so the own stock stays.
    for ( const IceBodyS &s : bodies )
    {
        if ( s.m_dead || s.m_team != 1 - team || !touches( s, f ) ) continue;
        for ( float off : { 0.0f, -0.07f, 0.07f } )
            cands.push_back( { solveHit( s.m_pos + right * off, 8.6f, dir, ice ), s.m_pos, 1 } );
        cands.push_back( { solveHit( s.m_pos, 10.4f, dir, ice ), s.m_pos, 1 } );
    }
    // The Daube moved on: hit it with a weight that would have run a metre past it.
    {
        const float v = std::sqrt( 2.0f * StockMu * Gravity * ( alongOf( daube.m_pos, dir ) + 1.2f ) );
        for ( float off : { 0.0f, -0.05f, 0.05f } )
            cands.push_back( { solveHit( daube.m_pos + right * off, v, dir, ice ), daube.m_pos, 2 } );
    }
    // Each tried with the level's errors: on the line, left and right of it, a little short and a little long.
    const int left = ( 4 - thrown[0] ) + ( 4 - thrown[1] ) - 1;
    for ( PlanS &c : cands )
    {
        float total = 0.0f;
        for ( int k = 0; k < 5; ++k )
        {
            ThrowS t = c.m_throw;
            if ( k == 1 || k == 2 ) t.m_aim += ( k == 1 ? 1.0f : -1.0f ) * AimSigma[level];
            if ( k == 3 || k == 4 ) t.m_speed *= 1.0f + ( k == 3 ? 1.0f : -1.0f ) * SpeedSigma[level];
            std::vector<IceBodyS> look = bodies;
            look.push_back( launched( t, dir, team ) );
            settleIce( look, ice );
            tidyField( look, f );
            total += judgeIce( look, f, team, left );
        }
        c.m_value = total / 5.0f + ( c.m_kind == 0 ? 0.05f : 0.0f );
    }
    std::stable_sort( cands.begin(), cands.end(), []( const PlanS &a, const PlanS &b ) { return a.m_value > b.m_value; } );
    return cands;
}

ZielTaskS zielTask( int round, int attempt )
{
    const FieldS  f = fieldFor( 1 );
    const Vector2 cross = f.cross();
    const float   frontRow = f.m_x0 + 1.15f, backRow = f.m_x1 - 1.15f, edge = FieldHalf - 0.15f;
    const Vector2 rearL = { f.m_x1 - 0.6f, -edge }, rearR = { f.m_x1 - 0.6f, edge };
    // The Zielstock's circles (IER Abb. 4), seen from the Abspielstelle: left is -Z.
    struct MarkS
    {
        char    m_mark;
        Vector2 m_at;
    };
    const MarkS a = { 'A', { frontRow, -edge } }, b = { 'B', { frontRow, edge } }, c = { 'C', { backRow, -edge } };
    const MarkS d = { 'D', { backRow, edge } }, e = { 'E', { cross.x, -0.75f } }, ff = { 'F', { cross.x, 0.75f } };
    const MarkS g = { 'G', { frontRow, -0.65f } }, h = { 'H', { frontRow, 0.65f } };
    ZielTaskS   t;
    t.m_rings = cross;
    attempt = std::clamp( attempt, 0, 5 );
    auto stock = [&]( const MarkS &m )
    {
        t.m_stock = true;
        t.m_stockAt = m.m_at;
        t.m_mark = m.m_mark;
    };
    switch ( std::clamp( round, 0, 3 ) )
    {
    case 0: t.m_kind = ZielE::RINGS; break;
    case 1:
    {
        const MarkS order[6] = { a, b, c, d, e, ff };
        t.m_kind = ZielE::KNOCK;
        stock( order[attempt] );
        break;
    }
    case 2:
        t.m_kind = ZielE::RINGS;
        t.m_rear = true;
        t.m_rings = attempt < 3 ? rearL : rearR;
        break;
    default:
    {
        const MarkS order[6] = { a, b, g, h, e, ff };
        stock( order[attempt] );
        t.m_kind = attempt < 2 ? ZielE::DEFLECT : attempt < 4 ? ZielE::BRING : ZielE::CARRY;
        if ( t.m_kind == ZielE::CARRY )
        {
            t.m_rear = true;
            t.m_rings = attempt == 4 ? rearL : rearR;
        }
        break;
    }
    }
    return t;
}

int ringPoints( Vector2 centre, const IceBodyS &s )
{
    const float d = Vector2Distance( s.m_pos, centre ) - s.m_radius;
    const float rings[5] = { 0.1f, 0.4f, 0.7f, 1.0f, 1.3f };
    for ( int k = 0; k < 5; ++k )
        if ( d <= rings[k] ) return 10 - 2 * k;
    return 0;
}

std::vector<IceBodyS> zielBodies( const ZielTaskS &t )
{
    std::vector<IceBodyS> b{ daubeAt( fieldFor( 1 ).cross() ) };
    if ( t.m_stock ) b.push_back( stockAt( t.m_stockAt, 2 ) );
    return b;
}

int zielPoints( const ZielTaskS &t, const std::vector<IceBodyS> &bodies )
{
    const FieldS    f = fieldFor( 1 );
    const IceBodyS &own = bodies.back();
    const IceBodyS *target = t.m_stock && bodies.size() > 2 ? &bodies[1] : nullptr;
    const bool      ownIn = touches( own, f );
    switch ( t.m_kind )
    {
    case ZielE::RINGS: return ownIn ? ringPoints( t.m_rings, own ) : 0;
    case ZielE::KNOCK:
        if ( !target || !target->m_hit ) return 0;
        if ( touches( *target, f ) ) return 2;
        return ownIn ? 10 : 5;
    case ZielE::DEFLECT: return target && target->m_hit && ownIn ? ringPoints( t.m_rings, own ) : 0;
    case ZielE::BRING:
    case ZielE::CARRY: return target && target->m_hit && touches( *target, f ) ? ringPoints( t.m_rings, *target ) : 0;
    }
    return 0;
}

ThrowS planZiel( const ZielTaskS &t, const IceS &ice )
{
    const FieldS  f = fieldFor( 1 );
    const Vector2 fwd = { 1.0f, 0.0f };
    if ( t.m_kind == ZielE::RINGS )
    {
        // Into the middle: up against the Daube in front of it; the rear rings are free.
        const Vector2 at = t.m_rear ? t.m_rings : t.m_rings - fwd * ( StockR + DaubeR + 0.01f );
        return solvePlace( at, 1, ice );
    }
    // A hit: the speeds that suit the task, the line a little left and right of the Zielstock's middle; each tried
    // on the line, the best few again with the errors of a good thrower.
    std::vector<float> speeds;
    const float        reach = std::sqrt( 2.0f * StockMu * Gravity * alongOf( t.m_stockAt, 1 ) );
    if ( t.m_kind == ZielE::KNOCK )
        speeds = { 7.6f, 8.4f, 9.2f, 10.0f, 10.8f };
    else
        for ( float add : { 0.15f, 0.35f, 0.6f, 0.9f, 1.25f, 1.65f, 2.1f, 2.6f } ) speeds.push_back( reach + add );
    const float crossAlong = alongOf( f.cross(), 1 ), stockAlong = alongOf( t.m_stockAt, 1 );
    struct TryS
    {
        ThrowS m_throw;
        float  m_points;
    };
    std::vector<TryS> tries;
    auto              shoot = [&]( const ThrowS &th )
    {
        std::vector<IceBodyS> b = zielBodies( t );
        b.push_back( launched( th, 1, 0 ) );
        settleIce( b, ice );
        return static_cast<float>( zielPoints( t, b ) );
    };
    for ( float v : speeds )
    {
        const ThrowS centre = solveHit( t.m_stockAt, v, 1, ice );
        for ( int k = -10; k <= 10; ++k )
        {
            ThrowS th = centre;
            th.m_aim += k * 0.026f * crossAlong / stockAlong;
            tries.push_back( { th, shoot( th ) } );
        }
    }
    std::sort( tries.begin(), tries.end(), []( const TryS &a, const TryS &b ) { return a.m_points > b.m_points; } );
    ThrowS best = tries.front().m_throw;
    float  bestValue = -1.0f;
    for ( size_t i = 0; i < std::min<size_t>( 6, tries.size() ); ++i )
    {
        float total = tries[i].m_points;
        for ( int k = 0; k < 4; ++k )
        {
            ThrowS th = tries[i].m_throw;
            if ( k < 2 )
                th.m_aim += ( k == 0 ? 1.0f : -1.0f ) * AimSigma[2] * 0.5f;
            else
                th.m_speed *= 1.0f + ( k == 2 ? 1.0f : -1.0f ) * SpeedSigma[2] * 0.5f;
            total += shoot( th );
        }
        if ( total > bestValue )
        {
            bestValue = total;
            best = tries[i].m_throw;
        }
    }
    return best;
}

MatchS playMatch( int levelA, int levelB, unsigned seed, const IceS &ice, EisScoringE scoring )
{
    MatchS r;
    Rng    rng( seed );
    for ( int kehre = 0; kehre < 6; ++kehre )
    {
        const int             dir = kehre % 2 == 0 ? 1 : -1, anspiel = kehre % 2;
        const FieldS          f = fieldFor( dir, scoring );
        std::vector<IceBodyS> bodies{ daubeAt( f.cross() ) };
        int                   thrown[2] = { 0, 0 }, last = -1;
        for ( int guard = 0; guard < 8; ++guard )
        {
            const int team = nextTeam( bodies, f, thrown, last, anspiel );
            if ( team < 0 ) break;
            const PlanS plan = planThrow( bodies, f, dir, team, thrown, team == 0 ? levelA : levelB, ice, rng );
            ++r.m_kinds[std::clamp( plan.m_kind, 0, 2 )];
            IceBodyS s = launched( plan.m_throw, dir, team );
            s.m_player = thrown[team];
            bodies.push_back( s );
            settleIce( bodies, ice, PhysicsStep );
            for ( size_t i = 0; i < bodies.size(); ++i )
                for ( size_t j = i + 1; j < bodies.size(); ++j )
                    if ( !bodies[i].m_dead && !bodies[j].m_dead )
                        r.m_overlap = std::max( r.m_overlap, bodies[i].m_radius + bodies[j].m_radius -
                                                                 Vector2Distance( bodies[i].m_pos, bodies[j].m_pos ) );
            if ( tidyField( bodies, f ) ) ++r.m_resets;
            ++thrown[team];
            last = team;
        }
        const KehreS k = countKehre( bodies, f );
        r.m_thrown[kehre][0] = thrown[0];
        r.m_thrown[kehre][1] = thrown[1];
        if ( k.m_team >= 0 )
        {
            r.m_points[kehre][k.m_team] = k.m_points;
            r.m_score[k.m_team] += k.m_points;
        }
        r.m_valid = r.m_valid && ( scoring == EisScoringE::OFFICIAL
                                       ? k.m_points >= 0 && k.m_points <= 4 && k.m_points == std::min( 4, k.m_stocks )
                                       : k.m_points == 0 || k.m_points == 3 || k.m_points == 5 || k.m_points == 7 || k.m_points == 9 );
        r.m_nearest = std::min( { r.m_nearest, k.m_best[0], k.m_best[1] } );
        ++r.m_kehren;
    }
    return r;
}

MatchS playHumanMatch( int level, unsigned seed, const IceS &ice, EisScoringE scoring, bool idle, bool assisted, float off )
{
    MatchS r;
    Rng    rng( seed ), human( seed * 7u + 5u );
    level = std::clamp( level, 0, 2 );
    const float slips[3] = { 0.0f, 0.0015f, 0.003f };
    const float tau = swingTau( level ), perfect = cueWindow( level ).m_perfect;
    for ( int kehre = 0; kehre < 6; ++kehre )
    {
        const int             dir = kehre % 2 == 0 ? 1 : -1, anspiel = kehre % 2;
        const FieldS          f = fieldFor( dir, scoring );
        std::vector<IceBodyS> bodies{ daubeAt( f.cross() ) };
        int                   thrown[2] = { 0, 0 }, last = -1;
        for ( int guard = 0; guard < 8; ++guard )
        {
            const int team = nextTeam( bodies, f, thrown, last, anspiel );
            if ( team < 0 ) break;
            IceBodyS s;
            if ( team == 1 )
            {
                const PlanS plan = planThrow( bodies, f, dir, team, thrown, level, ice, rng );
                ++r.m_kinds[std::clamp( plan.m_kind, 0, 2 )];
                s = launched( plan.m_throw, dir, team );
            }
            else if ( idle )
            {
                // Let go at once: a tiny swing, the stock hardly leaves the hand.
                ThrowS t;
                t.m_aim = 0.0f;
                t.m_speed = speedForSwing( swingAt( 0.05f, tau ) );
                s = launched( t, dir, team );
            }
            else
            {
                const PlanS plan = rankPlans( bodies, f, dir, team, thrown, 1, ice ).front();
                ++r.m_kinds[std::clamp( plan.m_kind, 0, 2 )];
                const float star = holdFor( swingForSpeed( plan.m_throw.m_speed ), tau );
                const float e = human.range( -off, off );   // + early: up to `off` either way
                const float reach = perfect * ( assisted ? 1.5f : 1.0f );
                const float held = std::fabs( e ) <= reach ? star : ( star - e ) + ( e > 0.0f ? reach : -reach );
                ThrowS      t = plan.m_throw;
                t.m_speed = speedForSwing( swingAt( std::max( held, 0.0f ), tau ) );
                s = launched( t, dir, team, human.normal() * slips[level] );
            }
            s.m_player = thrown[team];
            bodies.push_back( s );
            settleIce( bodies, ice, PhysicsStep );
            for ( size_t i = 0; i < bodies.size(); ++i )
                for ( size_t j = i + 1; j < bodies.size(); ++j )
                    if ( !bodies[i].m_dead && !bodies[j].m_dead )
                        r.m_overlap = std::max( r.m_overlap, bodies[i].m_radius + bodies[j].m_radius -
                                                                 Vector2Distance( bodies[i].m_pos, bodies[j].m_pos ) );
            if ( tidyField( bodies, f ) ) ++r.m_resets;
            ++thrown[team];
            last = team;
        }
        const KehreS k = countKehre( bodies, f );
        r.m_thrown[kehre][0] = thrown[0];
        r.m_thrown[kehre][1] = thrown[1];
        if ( k.m_team >= 0 )
        {
            r.m_points[kehre][k.m_team] = k.m_points;
            r.m_score[k.m_team] += k.m_points;
        }
        r.m_nearest = std::min( { r.m_nearest, k.m_best[0], k.m_best[1] } );
        ++r.m_kehren;
    }
    return r;
}

}   // namespace coldgold
