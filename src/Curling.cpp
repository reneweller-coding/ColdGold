/**
 * @file Curling.cpp
 * @brief Curling: the sheet and its venue, the stones' physics (friction, curl, sweeping, collisions), the rules, the
 *        computer's shots, the players on the ice, camera, sound, HUD.
 * @author Rene Weller
 */
#include "Curling.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Physics.h"
#include "Props.h"
#include "Race.h"
#include "Rumble.h"

#include <rlgl.h>

#include <algorithm>

namespace coldgold
{

namespace
{

// The sheet, in metres along from the near hack (x) and across from the centre line (y).
constexpr float StoneR = 0.145f;     ///< a stone's radius
constexpr float Half = 2.375f;       ///< half the sheet's width
constexpr float StartX = 0.9f;       ///< the stone in front of the hack
constexpr float ReleaseX = 9.6f;     ///< it leaves the hand here, before the near hog line
constexpr float NearHog = 10.06f;    ///< near hog line
constexpr float FarHog = 32.01f;     ///< far hog line: a stone has to pass it
constexpr float Tee = 38.41f;        ///< the far tee line, through the button
constexpr float BackLine = 40.24f;   ///< behind it a stone is out
constexpr float FarHack = 42.07f;    ///< the far hack
constexpr float SheetEnd = 43.4f;    ///< the boards at the end
constexpr float House = 1.829f;      ///< the house's radius (the twelve-foot ring)
constexpr float StartSheet = -1.3f;  ///< the sheet begins behind the near hack

constexpr float Mu = 0.0088f;        ///< friction of a stone on pebbled ice
constexpr float SweptMu = 0.80f;     ///< ... where it is swept
constexpr float Curl = 0.0052f;      ///< how strongly a turning stone curls (grows as it slows)
constexpr float SweptCurl = 0.55f;   ///< ... less where it is swept
constexpr float Restitution = 0.88f; ///< granite on granite
constexpr float SimStep = 1.0f / 120.0f;

const Color Handles[2] = { { 214, 36, 40, 255 }, { 250, 204, 40, 255 } };
const Color SuitA[2] = { { 196, 24, 36, 255 }, { 24, 52, 140, 255 } };
const Color SuitB[2] = { { 246, 246, 248, 255 }, { 245, 200, 40, 255 } };
const Color SuitC[2] = { { 30, 30, 36, 255 }, { 20, 24, 40, 255 } };
const char *const TeamName[2] = { "Du", "Computer" };

/** @brief Two stones met. */
struct HitS
{
    float m_strength;   ///< how fast they closed (m/s)
    int   m_a, m_b;     ///< which
};

/** @return a point of the sheet in the world (y up) */
inline Vector3 onSheet( Vector2 p, float y = 0.0f )
{
    return { p.x, y, p.y };
}

/** @return a stone is still moving */
inline bool moving( const StoneS &s )
{
    return s.m_inPlay && ( s.m_vel.x * s.m_vel.x + s.m_vel.y * s.m_vel.y ) > 1e-10f;
}

/**
 * @brief One step of all stones: friction, the curl of a turning stone (stronger as it slows), collisions, the
 *        boards and the back line.
 * @param[in,out] stones  the stones
 * @param[in]     dt      seconds
 * @param[in]     swept   the stone the brooms work in front of (-1 none)
 * @param[out]    hits    collisions, if wanted
 */
void stepStones( std::vector<StoneS> &stones, float dt, int swept, std::vector<HitS> *hits )
{
    for ( int i = 0; i < static_cast<int>( stones.size() ); ++i )
    {
        StoneS &s = stones[i];
        if ( !s.m_inPlay ) continue;
        const float v = Vector2Length( s.m_vel );
        if ( v < 1e-5f )
        {
            s.m_vel = { 0.0f, 0.0f };
            continue;
        }
        const bool  sw = i == swept;
        const float decel = Mu * ( sw ? SweptMu : 1.0f ) * Gravity;
        if ( v <= decel * dt )
        {
            s.m_vel = { 0.0f, 0.0f };
            continue;
        }
        const Vector2 dir = s.m_vel / v;
        const Vector2 right = { -dir.y, dir.x };
        const float   lateral = Curl * s.m_spin * ( sw ? SweptCurl : 1.0f ) / ( v + 0.25f );
        s.m_vel = dir * ( v - decel * dt ) + right * ( lateral * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_turn -= s.m_spin * ( 0.3f + 0.25f * v ) * dt;
    }
    for ( size_t i = 0; i < stones.size(); ++i )
        for ( size_t j = i + 1; j < stones.size(); ++j )
        {
            StoneS &a = stones[i], &b = stones[j];
            if ( !a.m_inPlay || !b.m_inPlay ) continue;
            const Vector2 d = b.m_pos - a.m_pos;
            const float   dist = Vector2Length( d );
            if ( dist >= 2.0f * StoneR || dist < 1e-6f ) continue;
            const Vector2 n = d / dist;
            const float   overlap = 2.0f * StoneR - dist;
            a.m_pos = a.m_pos - n * ( overlap * 0.5f );
            b.m_pos = b.m_pos + n * ( overlap * 0.5f );
            const float closing = Vector2DotProduct( a.m_vel - b.m_vel, n );
            if ( closing <= 0.0f ) continue;
            const float impulse = 0.5f * ( 1.0f + Restitution ) * closing;
            a.m_vel = a.m_vel - n * impulse;
            b.m_vel = b.m_vel + n * impulse;
            a.m_spin *= 0.3f;
            b.m_spin *= 0.3f;
            a.m_touched = b.m_touched = true;
            if ( hits ) hits->push_back( { closing, static_cast<int>( i ), static_cast<int>( j ) } );
        }
    for ( StoneS &s : stones )
    {
        if ( !s.m_inPlay ) continue;
        if ( std::fabs( s.m_pos.y ) + StoneR > Half || s.m_pos.x - StoneR > BackLine || s.m_pos.x + StoneR > SheetEnd )
        {
            s.m_inPlay = false;
            s.m_vel = { 0.0f, 0.0f };
        }
    }
}

/**
 * @brief A stone alone on the sheet until it stops (no collisions): where it ends, its path.
 * @param[in]  s       the stone
 * @param[out] path    points along the way, if wanted
 * @param[in]  untilX  stop when it passes this far along (to aim a hit)
 * @param[out] stayed  it stopped on the sheet
 * @return where it is at the end
 */
Vector2 runAlone( StoneS s, std::vector<Vector2> *path = nullptr, float untilX = 1e9f, bool *stayed = nullptr )
{
    std::vector<StoneS> one{ s };
    one[0].m_inPlay = true;
    const float dt = 1.0f / 60.0f;
    for ( int k = 0; k < 60 * 60; ++k )
    {
        const Vector2 before = one[0].m_pos;
        stepStones( one, dt, -1, nullptr );
        if ( path && k % 6 == 0 ) path->push_back( one[0].m_pos );
        if ( one[0].m_pos.x >= untilX && before.x < untilX )
        {
            const float t = ( untilX - before.x ) / std::max( one[0].m_pos.x - before.x, 1e-6f );
            if ( stayed ) *stayed = true;
            return Vector2Lerp( before, one[0].m_pos, t );
        }
        if ( !one[0].m_inPlay || !moving( one[0] ) ) break;
    }
    if ( stayed ) *stayed = one[0].m_inPlay;
    return one[0].m_pos;
}

/** @return the release speed for a place of the weight needle (0..1): from short of the hog line to a hard hit */
float speedForWeight( float p )
{
    const float stop = p <= 0.8f ? 26.0f + p / 0.8f * 16.5f : 42.5f + ( p - 0.8f ) / 0.2f * 52.5f;
    return std::sqrt( 2.0f * Mu * Gravity * ( stop - ReleaseX ) );
}

/** @return the needle's place for a speed (the inverse of speedForWeight) */
float weightForSpeed( float v )
{
    const float stop = ReleaseX + v * v / ( 2.0f * Mu * Gravity );
    return stop <= 42.5f ? ( stop - 26.0f ) / 16.5f * 0.8f : 0.8f + ( stop - 42.5f ) / 52.5f * 0.2f;
}

/** @return the delivery's direction: from the stone in front of the hack to the skip's broom on the far tee line */
Vector2 aimDir( float broom )
{
    return Vector2Normalize( { Tee - StartX, broom } );
}

/**
 * @brief The stone of a shot as it leaves the hand.
 * @param[in] shot   aim, weight, turn
 * @param[in] team   whose
 * @param[in] error  a slip of the release (rad)
 * @return the stone
 */
StoneS launched( const ShotS &shot, int team, float error = 0.0f )
{
    const Vector2 aim = aimDir( shot.m_broom );
    const Vector2 dir = Vector2Rotate( aim, error );
    StoneS        s;
    s.m_pos = Vector2{ StartX, 0.0f } + aim * ( ( ReleaseX - StartX ) / aim.x );
    s.m_vel = dir * shot.m_speed;
    s.m_spin = shot.m_spin;
    s.m_team = team;
    return s;
}

/**
 * @brief Aims a draw: the broom and the weight that bring a lone stone to rest on a spot.
 * @param[in] target  the spot
 * @param[in] spin    the turn
 * @return the shot
 */
ShotS solveDraw( Vector2 target, float spin )
{
    ShotS shot;
    shot.m_spin = spin;
    shot.m_broom = target.y * ( Tee - StartX ) / ( target.x - StartX );
    shot.m_speed = std::sqrt( 2.0f * Mu * Gravity * ( target.x - ReleaseX ) );
    for ( int it = 0; it < 5; ++it )
    {
        const Vector2 end = runAlone( launched( shot, 0 ) );
        const float   run = std::max( end.x - ReleaseX, 1.0f );
        shot.m_speed *= std::sqrt( ( target.x - ReleaseX ) / run );
        shot.m_broom -= ( end.y - target.y ) * ( Tee - StartX ) / std::max( end.x - StartX, 1.0f );
        shot.m_broom = clampf( shot.m_broom, -2.2f, 2.2f );
    }
    return shot;
}

/**
 * @brief Aims a hit: the broom that brings a lone stone through a point at a given speed.
 * @param[in] target  the point
 * @param[in] spin    the turn
 * @param[in] speed   the release speed
 * @return the shot
 */
ShotS solveHit( Vector2 target, float spin, float speed )
{
    ShotS shot;
    shot.m_spin = spin;
    shot.m_speed = speed;
    shot.m_broom = target.y * ( Tee - StartX ) / ( target.x - StartX );
    for ( int it = 0; it < 4; ++it )
    {
        const Vector2 at = runAlone( launched( shot, 0 ), nullptr, target.x );
        shot.m_broom -= ( at.y - target.y ) * ( Tee - StartX ) / ( target.x - StartX );
        shot.m_broom = clampf( shot.m_broom, -2.2f, 2.2f );
    }
    return shot;
}

/** @brief All stones until they stop (the computer's look ahead). */
void settle( std::vector<StoneS> &stones )
{
    for ( int k = 0; k < 60 * 45; ++k )
    {
        stepStones( stones, 1.0f / 60.0f, -1, nullptr );
        bool any = false;
        for ( const StoneS &s : stones ) any = any || moving( s );
        if ( !any ) break;
    }
}

/** @brief The hog line rule: a thrown stone that did not clear the far hog line and hit nothing is removed. */
void hogRule( StoneS &s )
{
    if ( s.m_inPlay && s.m_pos.x - StoneR < FarHog && !s.m_touched ) s.m_inPlay = false;
}

/**
 * @brief Counts the house: the team with the stone closest to the button scores one for each of its stones closer
 *        than the other team's closest.
 * @param[in]  stones  the stones
 * @param[out] team    who scores (-1 nobody)
 * @return how many
 */
int countHouse( const std::vector<StoneS> &stones, int &team )
{
    std::vector<std::pair<float, int>> in;
    for ( const StoneS &s : stones )
    {
        if ( !s.m_inPlay ) continue;
        const float d = Vector2Distance( s.m_pos, { Tee, 0.0f } );
        if ( d - StoneR <= House ) in.push_back( { d, s.m_team } );
    }
    std::sort( in.begin(), in.end() );
    team = -1;
    if ( in.empty() ) return 0;
    team = in[0].second;
    int n = 0;
    while ( n < static_cast<int>( in.size() ) && in[n].second == team ) ++n;
    return n;
}

/**
 * @brief How good the stones lie for a team: the points as they stand, and before the last stone a little for every
 *        stone in the house and for guards in front of it.
 * @param[in] stones  the stones
 * @param[in] team    for whom
 * @param[in] last    the end's last stone (only the points count)
 * @return the value
 */
float judge( const std::vector<StoneS> &stones, int team, bool last )
{
    int         scorer = -1;
    const int   n = countHouse( stones, scorer );
    float       e = scorer < 0 ? 0.0f : ( scorer == team ? 1.0f : -1.0f ) * n;
    if ( last ) return e;
    e *= 0.8f;
    for ( const StoneS &s : stones )
    {
        if ( !s.m_inPlay ) continue;
        const float d = Vector2Distance( s.m_pos, { Tee, 0.0f } );
        if ( d - StoneR <= House ) e += s.m_team == team ? 0.15f : -0.15f;
        else if ( s.m_pos.x > FarHog && s.m_pos.x < Tee - House && std::fabs( s.m_pos.y ) < 1.2f )
            e += s.m_team == team ? 0.10f : -0.06f;
    }
    return e;
}

// ---- The players' postures (the skeleton's model space: x to the left, y up, z forward) ----

/** @brief Leans the back forward (rad from upright). */
void leanBack( const SkinModel &m, std::vector<Transform> &P, float lean )
{
    const int     spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
    const Vector3 want = { 0.0f, std::cos( lean ), std::sin( lean ) };
    m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
}

/** @brief Sets a foot on a point, the knee bending to one side, the foot along a direction (ankle to ball). */
void setFoot( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 target, Vector3 bend,
              Vector3 along )
{
    const int thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx );
    const int ball = m.bone( "ball" + sfx );
    m.reach( P, thigh, calf, foot, target, bend );
    const Vector3 now = Vector3Normalize( P[ball].translation - P[foot].translation );
    m.turn( P, foot, QuaternionFromVector3ToVector3( now, Vector3Normalize( along ) ), P[foot].translation );
}

/** @brief Puts a hand on a point. */
void setHand( const SkinModel &m, std::vector<Transform> &P, const std::string &sfx, Vector3 target, Vector3 bend )
{
    m.reach( P, m.bone( "upperarm" + sfx ), m.bone( "lowerarm" + sfx ), m.bone( "hand" + sfx ), target, bend );
}

/** @return a frame at a point whose y axis runs along a direction and whose x axis lies across the sheet */
Matrix frameAlong( Vector3 origin, Vector3 yAxis )
{
    const Vector3 y = Vector3Normalize( yAxis );
    Vector3       x = Vector3CrossProduct( { 1.0f, 0.0f, 0.0f }, y );
    x = Vector3Length( x ) < 1e-3f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3Normalize( x );
    const Vector3 z = Vector3CrossProduct( x, y );
    Matrix        m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = origin.x, m.m13 = origin.y, m.m14 = origin.z;
    return m;
}

/** @return the yaw that makes a figure face along a direction of the sheet */
inline float facing( Vector2 dir )
{
    return std::atan2( dir.x, dir.y );
}

/**
 * @brief A figure holds a broom with both hands: its head on (or over) a point, the handle up towards the body.
 * @param[in]     m       the body
 * @param[in,out] P       its pose
 * @param[in,out] cu      the figure (its world matrix is set; the broom's matrix is written)
 * @param[in]     head    the broom's head (world)
 * @param[in]     top     where the handle points to (world)
 */
void holdBroom( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, Vector3 head, Vector3 top )
{
    const Vector3 dir = Vector3Normalize( top - head );
    cu.m_broomAt = frameAlong( head, dir );
    const Matrix  toBody = MatrixInvert( cu.m_world );
    const Vector3 low = Vector3Transform( head + dir * 0.62f, toBody );
    const Vector3 high = Vector3Transform( head + dir * 1.08f, toBody );
    // The hand on the side of the broom's head holds it low.
    const bool headRight = Vector3Transform( head, toBody ).x < 0.0f;
    setHand( m, P, headRight ? "_r" : "_l", low, { headRight ? -1.0f : 1.0f, -0.3f, -0.5f } );
    setHand( m, P, headRight ? "_l" : "_r", high, { headRight ? 1.0f : -1.0f, -0.4f, -0.6f } );
}

/** @brief Skins a posed figure and places its cap. */
void finish( const SkinModel &m, const std::vector<Transform> &P, CurlerS &cu )
{
    m.skin( P, cu.m_bones );
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
    const Vector3    at = P[head].translation + up * 0.11f;
    cu.m_hatAt = MatrixMultiply( MatrixScale( 1.02f, 0.78f, 1.02f ), MatrixTranslate( at.x, at.y, at.z ) );
}

/** @brief Builds a figure's world matrix from its place and facing. */
void placeCurler( CurlerS &cu )
{
    cu.m_world = MatrixMultiply( MatrixRotateY( cu.m_yaw ), MatrixTranslate( cu.m_pos.x, cu.m_pos.y, cu.m_pos.z ) );
}

}   // namespace

std::string VenueS::note() const
{
    return L( m_note, m_noteEn );
}

const std::vector<VenueS> &curlingVenues()
{
    static const std::vector<VenueS> venues = {
        { "Bergsee", "zugefrorener See \xC2\xB7 Abendlicht", "a frozen lake \xC2\xB7 evening light", 1, 1 },
        { "Kurpark", "Lichterketten und Flutlicht \xC2\xB7 Nacht", "fairy lights and floodlights \xC2\xB7 night", 2, 2 },
        { "Gletscherblick", "Mittagssonne vor dem Gletscher", "midday sun before the glacier", 0, 3 },
        { "Hüttensee", "kleine Bahn am Waldrand \xC2\xB7 Schneetreiben", "a small sheet by the forest \xC2\xB7 driving snow", 3, 4 },
    };
    return venues;
}

Curling::Curling( SportContextS &c )
{
    m_index = std::clamp( c.m_settings.m_venue, 0, static_cast<int>( curlingVenues().size() ) - 1 );
    m_spec = curlingVenues()[m_index];
    m_audio = &c.m_audio;
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_demo = c.m_launch.m_demo;
    m_endsChosen = std::clamp( c.m_settings.m_curlEnds, 2, 8 );
    m_event = c.m_event;
    if ( m_event )
    {
        // The final against a national team.
        static const char *const nations[] = { "NOR", "SUI", "CAN", "SWE", "GBR", "ITA", "JPN", "USA" };
        Rng                      pick( static_cast<unsigned>( GetTime() * 1000.0 ) + 17u );
        const int                a = pick.below( 8 );
        m_rival = nations[a];
        m_third = nations[( a + 1 + pick.below( 7 ) ) % 8];
    }
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_light = lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_spec.m_light == 0 ) m_light.m_sunDir = { 0.35f, 0.62f, -0.55f };
    m_playerBody = c.m_settings.m_female ? 1 : 0;
    m_thrower.m_body = m_playerBody;
    m_sweeper[0].m_body = 1;
    m_sweeper[1].m_body = 0;
    m_skip.m_body = 0;
    buildMeshes();
    newGame();
}

Curling::Curling( int difficulty, unsigned seed )
{
    m_difficulty = std::clamp( difficulty, 0, 2 );
    m_demo = true;
    m_rng.reseed( seed );
    newGame();
}

bool Curling::cpuSweeps() const
{
    return m_planDraw && runAlone( m_stones[m_current] ).x < m_planTarget.x - 0.2f;
}

bool Curling::advanceEnd()
{
    const bool lastEnd = m_end + 1 >= m_ends;
    if ( lastEnd && m_score[0] == m_score[1] && m_ends < 10 ) ++m_ends;   // an extra end decides a tie
    if ( m_end + 1 >= m_ends ) return true;
    ++m_end;
    startEnd();
    return false;
}

CurlingCheckS Curling::simulate( int difficulty, unsigned seed )
{
    CurlingCheckS r;
    auto restOf = []( std::vector<StoneS> stones, int swept )
    {
        for ( int k = 0; k < 120 * 60; ++k )
        {
            stepStones( stones, SimStep, swept, nullptr );
            if ( !moving( stones.back() ) ) break;
        }
        return stones.back();
    };
    // Lone draws to the button, around it and to guards, both turns: the solver brings them where it aims.
    for ( float spin : { 1.0f, -1.0f } )
        for ( Vector2 t : { Vector2{ Tee, 0.0f }, Vector2{ Tee - 0.45f, 0.35f }, Vector2{ Tee + 0.45f, -0.4f },
                            Vector2{ Tee - 3.3f, 0.0f }, Vector2{ Tee - 3.1f, 0.55f } } )
            r.m_drawMiss = std::max( r.m_drawMiss, Vector2Distance( runAlone( launched( solveDraw( t, spin ), 0 ) ), t ) );
    // The curl: aimed straight down the centre, each turn curls to its own side, as far.
    for ( int k = 0; k < 2; ++k )
    {
        ShotS straight;
        straight.m_broom = 0.0f;
        straight.m_spin = k == 0 ? 1.0f : -1.0f;
        straight.m_speed = speedForWeight( 0.62f );
        r.m_curl[k] = runAlone( launched( straight, 0 ) ).y;
    }
    // Sweeping: the same draw, swept all the way, runs further.
    {
        const StoneS draw = launched( solveDraw( { Tee, 0.0f }, 1.0f ), 0 );
        std::vector<StoneS> one{ draw };
        one[0].m_inPlay = true;
        r.m_sweepGain = restOf( one, 0 ).m_pos.x - restOf( one, -1 ).m_pos.x;
    }
    // A hit on a stone sitting on the button clears it out of the house.
    {
        StoneS sitter;
        sitter.m_pos = { Tee, 0.0f };
        sitter.m_team = 1;
        sitter.m_inPlay = true;
        std::vector<StoneS> stones{ sitter, launched( solveHit( sitter.m_pos, 1.0f, 3.0f ), 0 ) };
        stones[1].m_inPlay = true;
        settle( stones );
        r.m_takeout = !stones[0].m_inPlay || Vector2Distance( stones[0].m_pos, { Tee, 0.0f } ) - StoneR > House;
    }
    // A head-on hit hands the momentum on (granite on granite).
    {
        StoneS a, b;
        a.m_pos = { 30.0f, 0.0f };
        a.m_vel = { 2.0f, 0.0f };
        a.m_inPlay = true;
        b.m_pos = { 30.0f + 2.0f * StoneR + 0.05f, 0.0f };
        b.m_inPlay = true;
        std::vector<StoneS> two{ a, b };
        for ( int k = 0; k < 120; ++k )
        {
            const float before = two[0].m_vel.x;
            stepStones( two, SimStep, -1, nullptr );
            if ( two[1].m_vel.x > 0.0f )
            {
                r.m_momentum = ( two[0].m_vel.x + two[1].m_vel.x ) / before;
                break;
            }
        }
    }
    // The rules: a stone that stops short of the far hog line untouched is out; the house is counted by the closest.
    {
        StoneS shortOne;
        shortOne.m_pos = { FarHog - 1.0f, 0.0f };
        shortOne.m_inPlay = true;
        hogRule( shortOne );
        StoneS past = shortOne;
        past.m_pos = { FarHog + 1.0f, 0.0f };
        past.m_inPlay = true;
        hogRule( past );
        r.m_hogRule = !shortOne.m_inPlay && past.m_inPlay;
        auto at = []( float d, int team )
        {
            StoneS s;
            s.m_pos = { Tee + d, 0.0f };
            s.m_team = team;
            s.m_inPlay = true;
            return s;
        };
        int       teamA = -1, teamB = -1, teamC = -1;
        const int a = countHouse( { at( 0.1f, 0 ), at( -0.5f, 0 ), at( 0.8f, 1 ), at( 1.2f, 0 ) }, teamA );
        const int b = countHouse( { at( 0.3f, 1 ), at( 0.2f, 0 ), at( 2.5f, 1 ) }, teamB );
        const int c = countHouse( { at( -2.6f, 0 ), at( 2.4f, 1 ) }, teamC );
        r.m_counting = a == 2 && teamA == 0 && b == 1 && teamB == 0 && c == 0 && teamC == -1;
    }

    // A whole game, the computer against itself: every stone planned, thrown, swept and counted as in the demo.
    Curling                         g( difficulty, seed );
    std::vector<float>              misses[2];
    for ( int guard = 0; guard < 8 * 8 + 8; ++guard )
    {
        g.beginDelivery( g.m_plan );
        g.release();
        float aiTimer = 0.0f;
        for ( int k = 0; k < 120 * 70; ++k )
        {
            aiTimer -= SimStep;
            if ( aiTimer <= 0.0f )
            {
                aiTimer = 0.15f;
                g.m_sweeping = moving( g.m_stones[g.m_current] ) && g.cpuSweeps();
            }
            stepStones( g.m_stones, SimStep, g.m_sweeping ? g.m_current : -1, nullptr );
            bool any = false;
            for ( const StoneS &s : g.m_stones ) any = any || moving( s );
            if ( !any ) break;
        }
        for ( StoneS &s : g.m_stones ) s.m_vel = { 0.0f, 0.0f };
        g.m_sweeping = false;
        g.applyRules();
        const StoneS &thrown = g.m_stones[g.m_current];
        if ( g.m_planDraw )
        {
            ++r.m_draws[thrown.m_team];
            misses[thrown.m_team].push_back( thrown.m_inPlay ? Vector2Distance( thrown.m_pos, g.m_planTarget ) : 9.0f );
        }
        g.nextStone();
        if ( g.m_phase == PhaseE::END )
        {
            r.m_inHouse += g.m_lastPoints;
            if ( g.advanceEnd() ) break;
        }
    }
    r.m_ends = g.m_end + 1;
    r.m_score[0] = g.m_score[0];
    r.m_score[1] = g.m_score[1];
    for ( int t = 0; t < 2; ++t )
        if ( !misses[t].empty() )
        {
            std::sort( misses[t].begin(), misses[t].end() );
            r.m_drawMedian[t] = misses[t][misses[t].size() / 2];
        }
    return r;
}

Curling::~Curling()
{
    for ( Mesh *m : { &m_sheet, &m_ground, &m_props, &m_trees, &m_crowd, &m_lamps, &m_stone, &m_handle, &m_broom } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    if ( m_audio )
    {
        m_audio->setStone( 0.0f );
        m_audio->setSweep( 0.0f );
    }
}

void Curling::buildMeshes()
{
    Rng rng( 3131 + m_spec.m_seed * 17u );

    // The sheet: one piece of ice; its rings and lines come from the shader (uv: metres along, across).
    {
        MeshBuilder sheet;
        const Color ice = { 246, 250, 255, 255 };
        for ( float x = StartSheet; x < SheetEnd - 1e-3f; x += 2.0f )
        {
            const float x1 = std::min( x + 2.0f, SheetEnd );
            const Vector3 n = { 0, 1, 0 };
            const Vector2 a = { x, -Half }, b = { x1, -Half }, cc = { x1, Half }, d = { x, Half };
            for ( Vector2 p : { a, cc, b, a, d, cc } ) sheet.vertex( onSheet( p ), n, ice, p );
        }
        m_sheet = sheet.build();
    }

    // The frozen lake, flat around the sheet, the shore and the mountains rising beyond.
    const Vector2 lakeAt = { 21.0f, 0.0f };
    auto lake = [&]( float x, float z ) {
        const float dx = ( x - lakeAt.x ) / 115.0f, dz = ( z - lakeAt.y ) / 72.0f;
        return std::sqrt( dx * dx + dz * dz );
    };
    auto groundAt = [&]( float x, float z ) {
        const float e = lake( x, z );
        if ( e < 1.0f ) return -0.05f;
        const float out = e - 1.0f;
        const float hills = ( fbm( x * 0.004f + m_spec.m_seed, z * 0.004f ) - 0.5f ) * 260.0f * smooth01( ( out - 0.6f ) / 3.0f );
        return -0.05f + 18.0f * out + 70.0f * out * out + std::max( hills, -30.0f * out );
    };
    {
        const float step = 14.0f, extent = 900.0f;
        const int   n = static_cast<int>( 2.0f * extent / step ) + 1;
        std::vector<float> grid( static_cast<size_t>( n ) * n );
        for ( int k = 0; k < n; ++k )
            for ( int i = 0; i < n; ++i )
                grid[static_cast<size_t>( k ) * n + i] = groundAt( lakeAt.x - extent + i * step, lakeAt.y - extent + k * step );
        auto g = [&]( int i, int k ) { return grid[static_cast<size_t>( std::clamp( k, 0, n - 1 ) ) * n + std::clamp( i, 0, n - 1 )]; };
        MeshBuilder ground;
        for ( int k = 0; k + 1 < n; ++k )
            for ( int i = 0; i + 1 < n; ++i )
            {
                const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
                Vector3   p[4], nn[4];
                for ( int q = 0; q < 4; ++q )
                {
                    p[q] = { lakeAt.x - extent + ci[q] * step, g( ci[q], ck[q] ), lakeAt.y - extent + ck[q] * step };
                    const float dx = ( g( ci[q] + 1, ck[q] ) - g( ci[q] - 1, ck[q] ) ) / ( 2.0f * step );
                    const float dz = ( g( ci[q], ck[q] + 1 ) - g( ci[q], ck[q] - 1 ) ) / ( 2.0f * step );
                    nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
                }
                const int order[6] = { 0, 2, 1, 0, 3, 2 };
                for ( int o : order )
                {
                    const float onLake = 1.0f - smooth01( ( lake( p[o].x, p[o].z ) - 0.97f ) / 0.08f );
                    const float rock = smooth01( ( 0.80f - nn[o].y ) / 0.2f );
                    const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.42f ) * 5.0f ) * ( 1.0f - onLake );
                    Color col = mixColor( { 242, 246, 252, 255 }, { 206, 220, 236, 255 }, onLake );
                    col = mixColor( col, { 58, 72, 66, 255 }, woods * 0.75f );
                    ground.vertex( p[o], nn[o], mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
                }
            }
        m_ground = ground.build();
    }

    MeshBuilder props, crowd, lamps, trees;
    std::vector<Vector3> fanSpots, fanLook;
    const Color wood = { 158, 110, 70, 255 }, darkWood = { 104, 74, 50, 255 }, snow = { 244, 247, 252, 255 };
    const Color metal = { 70, 72, 80, 255 };

    // The hacks: rubber blocks for the feet.
    for ( float x : { 0.0f, FarHack } )
        for ( float side : { -1.0f, 1.0f } )
            props.box( onSheet( { x, side * 0.08f }, 0.02f ), { 0.1f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.06f }, { 30, 30, 34, 255 } );
    // Wooden bumpers along the sides and at the ends, snow banks outside them.
    for ( float side : { -1.0f, 1.0f } )
    {
        props.box( onSheet( { 0.5f * ( StartSheet + SheetEnd ), side * ( Half + 0.05f ) }, 0.08f ),
                   { 0.5f * ( SheetEnd - StartSheet ), 0, 0 }, { 0, 0.08f, 0 }, { 0, 0, 0.05f }, wood );
        props.box( onSheet( { 0.5f * ( StartSheet + SheetEnd ), side * ( Half + 0.65f ) }, 0.2f ),
                   { 0.5f * ( SheetEnd - StartSheet ) + 1.0f, 0, 0 }, { 0, 0.25f, 0 }, { 0, 0, 0.5f }, snow );
    }
    for ( float x : { StartSheet - 0.05f, SheetEnd + 0.05f } )
        props.box( onSheet( { x, 0.0f }, 0.1f ), { 0.05f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, Half + 0.1f }, wood );
    props.box( onSheet( { SheetEnd + 0.8f, 0.0f }, 0.25f ), { 0.6f, 0, 0 }, { 0, 0.3f, 0 }, { 0, 0, Half + 1.2f }, snow );

    // The stands on the right of the sheet: wooden tiers, a coloured front, the crowd on them; the fans in front.
    const Color boards[] = { { 22, 70, 170, 255 }, { 245, 245, 245, 255 }, { 210, 36, 40, 255 }, { 245, 196, 36, 255 } };
    for ( int row = 0; row < 5; ++row )
    {
        const float z = 4.7f + row * 0.9f, top = 0.35f + row * 0.42f;
        props.box( { 22.0f, 0.5f * ( top - 0.05f ), z }, { 15.0f, 0, 0 }, { 0, 0.5f * ( top + 0.05f ), 0 }, { 0, 0, 0.45f },
                   row % 2 ? wood : mixColor( wood, darkWood, 0.3f ) );
        if ( row > 0 )
            for ( float x = 7.6f; x < 36.5f; x += 0.72f )
                if ( rng.uniform() < 0.85f ) addSpectator( crowd, { x + rng.range( -0.1f, 0.1f ), top, z + rng.range( -0.1f, 0.1f ) }, rng );
    }
    for ( int k = 0; k < 10; ++k )
        props.quad( { 7.0f + k * 3.0f, 0.05f, 4.23f }, { 10.0f + k * 3.0f, 0.05f, 4.23f }, { 10.0f + k * 3.0f, 0.36f, 4.23f },
                    { 7.0f + k * 3.0f, 0.36f, 4.23f }, boards[k % 4] );
    for ( float x = 7.5f; x < 36.5f; x += 1.3f )
        if ( rng.uniform() < 0.8f )
        {
            fanSpots.push_back( { x + rng.range( -0.2f, 0.2f ), -0.05f, 3.75f + rng.range( -0.1f, 0.1f ) } );
            fanLook.push_back( { x + 3.0f, 0.0f, 0.0f } );
        }
    // Fans standing on the left, behind the bank and the poles; more behind the far end.
    for ( int row = 0; row < 2; ++row )
        for ( float x = 7.0f + row * 0.7f; x < 37.0f; x += 1.4f )
            if ( rng.uniform() < 0.6f )
            {
                fanSpots.push_back( { x + rng.range( -0.2f, 0.2f ), -0.05f, -( 4.4f + row * 1.0f + rng.range( -0.1f, 0.1f ) ) } );
                fanLook.push_back( { x + 3.0f, 0.0f, 0.0f } );
            }
    for ( float z = -2.6f; z < 2.7f; z += 0.9f )
        if ( rng.uniform() < 0.7f )
        {
            fanSpots.push_back( { SheetEnd + 2.1f + rng.range( -0.2f, 0.2f ), -0.05f, z } );
            fanLook.push_back( { Tee, 0.0f, 0.0f } );
        }

    // The club house beyond the far end: a chalet with a pitched roof, warm windows, a scoreboard beside it.
    {
        const Vector3 at = { SheetEnd + 9.0f, 0.0f, 0.0f };
        props.box( at + Vector3{ 0, 2.2f, 0 }, { 4.0f, 0, 0 }, { 0, 2.25f, 0 }, { 0, 0, 7.0f }, wood );
        const Color roof = { 70, 62, 60, 255 };
        props.quad( at + Vector3{ -4.8f, 4.3f, -7.6f }, at + Vector3{ 0.0f, 6.6f, -7.6f }, at + Vector3{ 0.0f, 6.6f, 7.6f },
                    at + Vector3{ -4.8f, 4.3f, 7.6f }, roof );
        props.quad( at + Vector3{ 4.8f, 4.3f, -7.6f }, at + Vector3{ 0.0f, 6.6f, -7.6f }, at + Vector3{ 0.0f, 6.6f, 7.6f },
                    at + Vector3{ 4.8f, 4.3f, 7.6f }, roof );
        props.triangle( at + Vector3{ -4.0f, 4.45f, -7.0f }, at + Vector3{ 0.0f, 6.4f, -7.0f }, at + Vector3{ 4.0f, 4.45f, -7.0f }, wood );
        props.triangle( at + Vector3{ -4.0f, 4.45f, 7.0f }, at + Vector3{ 0.0f, 6.4f, 7.0f }, at + Vector3{ 4.0f, 4.45f, 7.0f }, wood );
        props.box( at + Vector3{ -4.02f, 1.1f, 0 }, { 0.03f, 0, 0 }, { 0, 1.1f, 0 }, { 0, 0, 0.6f }, darkWood );
        for ( float z : { -5.0f, -2.6f, 2.6f, 5.0f } )
            lamps.box( at + Vector3{ -4.03f, 2.2f, z }, { 0.02f, 0, 0 }, { 0, 0.55f, 0 }, { 0, 0, 0.7f }, { 255, 214, 150, 255 } );
        props.box( { SheetEnd + 3.0f, 2.6f, 6.2f }, { 0.08f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 1.8f }, { 22, 24, 30, 255 } );
        for ( float z : { 4.6f, 7.8f } ) props.tube( { SheetEnd + 3.0f, -0.05f, z }, { SheetEnd + 3.0f, 2.0f, z }, 0.06f, 5, metal );
    }

    // String lights along both sides: poles, sagging wires, coloured bulbs.
    const Color bulbs[] = { { 255, 236, 190, 255 }, { 255, 190, 90, 255 }, { 255, 110, 90, 255 }, { 140, 220, 140, 255 },
                            { 140, 180, 255, 255 } };
    for ( float side : { -1.0f, 1.0f } )
    {
        const float z = side > 0.0f ? 3.3f : -3.6f;
        for ( float x = -2.0f; x < 47.0f; x += 8.0f )
        {
            props.tube( { x, -0.05f, z }, { x, 4.1f, z }, 0.05f, 5, darkWood );
            if ( x + 8.0f > 47.0f ) break;
            Vector3 last = { x, 4.0f, z };
            int     bulb = 0;
            for ( int k = 1; k <= 10; ++k )
            {
                const float   t = k / 10.0f;
                const Vector3 p = { x + 8.0f * t, 4.0f - 2.0f * 0.55f * 2.0f * t * ( 1.0f - t ), z };
                props.tube( last, p, 0.008f, 3, { 30, 30, 34, 255 } );
                lamps.cube( p - Vector3{ 0, 0.06f, 0 }, { 0.07f, 0.09f, 0.07f }, bulbs[( bulb++ + static_cast<int>( x ) ) % 5] );
                last = p;
            }
        }
    }
    // Floodlights at night.
    if ( m_spec.m_light == 2 )
        for ( float x : { -3.0f, 22.0f, 47.0f } )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float z = side * ( x == 22.0f ? 11.5f : 9.0f );
                props.tube( { x, -0.05f, z }, { x, 13.0f, z }, 0.16f, 6, { 128, 132, 142, 255 } );
                props.box( { x, 13.2f, z }, { 0.9f, 0, 0 }, { 0, 0.45f, 0 }, { 0, 0, 0.25f }, metal );
                lamps.box( { x, 13.2f, z - side * 0.27f }, { 0.8f, 0, 0 }, { 0, 0.38f, 0 }, { 0, 0, 0.02f }, { 255, 246, 220, 255 } );
            }

    // Forest on the shore.
    for ( float x = -160.0f; x < 210.0f; x += 8.0f )
        for ( float z = -150.0f; z < 150.0f; z += 8.0f )
        {
            const float px = x + rng.range( -3.5f, 3.5f ), pz = z + rng.range( -3.5f, 3.5f );
            const float e = lake( px, pz );
            if ( e < 1.04f || e > 2.6f ) continue;
            if ( fbm( px * 0.02f + 5.0f, pz * 0.02f ) < 0.40f ) continue;
            addTree( trees, { px, groundAt( px, pz ) - 0.3f, pz }, rng.range( 8.0f, 17.0f ), rng );
        }

    m_props = props.build();
    m_crowd = crowd.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_fans.build( fanSpots, 41 + m_spec.m_seed, fanLook );
    m_zone = { -8.0f, 50.0f, 5.5f };

    // A granite stone turned on a lathe: the running band underneath, the striking band round its waist, a dark
    // patch on the ice under it.
    {
        MeshBuilder stone;
        const Vector2 profile[] = { { 0.0f, 0.012f },   { 0.055f, 0.012f }, { 0.065f, 0.0f },   { 0.078f, 0.004f },
                                    { 0.115f, 0.013f }, { 0.135f, 0.029f }, { 0.145f, 0.050f }, { 0.145f, 0.068f },
                                    { 0.137f, 0.089f }, { 0.118f, 0.104f }, { 0.07f, 0.113f },  { 0.0f, 0.114f } };
        const int     count = sizeof( profile ) / sizeof( profile[0] ), around = 24;
        for ( int k = 0; k + 1 < count; ++k )
        {
            const Vector2 a = profile[k], b = profile[k + 1];
            Vector2       nn = { b.y - a.y, -( b.x - a.x ) };
            if ( k == 0 || k == count - 2 ) nn = { 0.0f, k == 0 ? -1.0f : 1.0f };
            nn = Vector2Normalize( nn );
            if ( nn.y < 0.0f && k > 2 ) nn = Vector2Scale( nn, -1.0f );
            const float midY = 0.5f * ( a.y + b.y );
            const Color col = midY > 0.045f && midY < 0.07f ? Color{ 176, 178, 184, 255 }
                              : midY > 0.095f                ? Color{ 96, 98, 106, 255 }
                                                             : Color{ 128, 130, 138, 255 };
            for ( int j = 0; j < around; ++j )
            {
                const float t0 = 2.0f * Pi * j / around, t1 = 2.0f * Pi * ( j + 1 ) / around;
                const Vector3 p00 = { a.x * std::cos( t0 ), a.y, a.x * std::sin( t0 ) }, p01 = { a.x * std::cos( t1 ), a.y, a.x * std::sin( t1 ) };
                const Vector3 p10 = { b.x * std::cos( t0 ), b.y, b.x * std::sin( t0 ) }, p11 = { b.x * std::cos( t1 ), b.y, b.x * std::sin( t1 ) };
                const Vector3 n0 = { nn.x * std::cos( t0 ), nn.y, nn.x * std::sin( t0 ) }, n1 = { nn.x * std::cos( t1 ), nn.y, nn.x * std::sin( t1 ) };
                stone.vertex( p00, n0, col );
                stone.vertex( p10, n0, col );
                stone.vertex( p11, n1, col );
                stone.vertex( p00, n0, col );
                stone.vertex( p11, n1, col );
                stone.vertex( p01, n1, col );
            }
        }
        for ( int j = 0; j < around; ++j )
        {
            const float t0 = 2.0f * Pi * j / around, t1 = 2.0f * Pi * ( j + 1 ) / around;
            stone.triangle( { 0.0f, 0.0015f, 0.0f }, { 0.175f * std::cos( t1 ), 0.0015f, 0.175f * std::sin( t1 ) },
                            { 0.175f * std::cos( t0 ), 0.0015f, 0.175f * std::sin( t0 ) }, { 96, 104, 116, 255 } );
        }
        stone.tube( { 0.0f, 0.11f, 0.0f }, { 0.0f, 0.135f, 0.0f }, 0.024f, 8, { 60, 62, 68, 255 } );
        m_stone = stone.build();
        MeshBuilder handle;
        const Color white = { 245, 245, 245, 255 };
        handle.box( { 0.015f, 0.152f, 0.0f }, { 0.078f, 0, 0 }, { 0, 0.017f, 0 }, { 0, 0, 0.023f }, white );
        handle.box( { -0.058f, 0.136f, 0.0f }, { 0.016f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.021f }, white );
        m_handle = handle.build();
    }
    // A broom: the pad at the origin, the handle along +y.
    {
        MeshBuilder broom;
        broom.box( { 0.0f, 0.022f, 0.0f }, { 0.12f, 0, 0 }, { 0, 0.022f, 0 }, { 0, 0, 0.045f }, { 70, 70, 80, 255 } );
        broom.tube( { 0.0f, 0.04f, 0.0f }, { 0.0f, 1.25f, 0.0f }, 0.014f, 6, { 225, 225, 230, 255 } );
        m_broom = broom.build();
    }
}

void Curling::newGame()
{
    m_score[0] = m_score[1] = 0;
    for ( auto &e : m_endPoints ) e[0] = e[1] = 0;
    m_end = 0;
    m_ends = m_endsChosen;
    m_hammer = 1;   // the computer has the last stone of the first end: the player throws first
    m_lastScorer = -1;
    m_counted = false;
    m_shot = m_playerShot = {};
    startEnd();
}

void Curling::startEnd()
{
    m_stones.clear();
    m_thrown = 0;
    m_current = -1;
    beginThrow();
}

int Curling::throwing() const
{
    return m_thrown % 2 == 0 ? 1 - m_hammer : m_hammer;
}

std::string Curling::guide( const SportContextS &c ) const
{
    if ( m_demo ) return "";
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const bool        cpu = computerThrows();
    switch ( m_phase )
    {
    case PhaseE::AIM:
        if ( cpu ) return "";
        return L( "Besen dorthin setzen, wo der Stein hin soll \xE2\x80\x93 er curlt am Ende ab; dann ", "Put the broom where the stone should go \xE2\x80\x93 it curls at the end; then " ) + act;
    case PhaseE::WEIGHT:
        if ( cpu ) return "";
        return act + L( ", wenn die Nadel im gr\xC3\xBCnen Feld (Haus) steht", " when the needle is in the green field (house)" );
    case PhaseE::TRAVEL:
        if ( cpu ) return "";
        return act + L( " halten: wischen, wenn der Stein zu kurz zu werden droht", " held: sweep when the stone looks short" );
    case PhaseE::SETTLE:
        return L( "Punkte f\xC3\xBCr jeden Stein n\xC3\xA4her an der Mitte als der beste der anderen", "A point for every stone nearer the centre than the others' best" );
    default: return "";
    }
}

int Curling::humanPlace( int human ) const
{
    // Two teams: the winner first.
    const PodiumS p = podium();
    if ( p.m_count == 0 ) return 0;
    return p.m_human[0] == human ? 1 : 2;
}

float Curling::guideTimeScale() const
{
    // The weight needle slower the first time.
    return m_phase == PhaseE::WEIGHT && !computerThrows() ? 0.55f : 1.0f;
}

bool Curling::computerThrows() const
{
    return m_demo || ( throwing() == 1 && m_players < 2 );
}

std::string Curling::teamName( int team ) const
{
    if ( m_players > 1 ) return Race::humanName( team, 2 );
    if ( team == 0 ) return L( "Du", "You" );
    return m_event ? "Team " + m_rival : "Computer";
}

bool Curling::finished() const
{
    return m_phase == PhaseE::OVER;
}

PodiumS Curling::podium() const
{
    // The final: its winner gold, its loser silver; the bronze went to a third team.
    PodiumS     p;
    const int   win = m_score[0] > m_score[1] ? 0 : 1;
    const int   order[2] = { win, 1 - win };
    for ( int k = 0; k < 2; ++k )
    {
        const int t = order[k];
        p.m_name[k] = teamName( t );
        p.m_human[k] = t == 0 || m_players > 1 ? t : -1;
        p.m_nation[k] = p.m_human[k] >= 0 ? "" : m_rival;
    }
    p.m_name[2] = "Team " + m_third;
    p.m_nation[2] = m_third;
    p.m_count = 3;
    return p;
}

void Curling::beginThrow()
{
    m_phase = PhaseE::AIM;
    m_phaseTime = 0.0f;
    m_needle = 0.0f;
    m_needleDir = 1.0f;
    m_needlePasses = 0;
    m_released = false;
    m_sweeping = false;
    m_restShown = false;
    m_path.clear();
    m_current = -1;
    const int team = throwing();
    m_thrower.m_body = team == 0 ? m_playerBody : ( m_thrown / 2 ) % 2;
    m_throwerPos = { StartX - 0.55f, 0.0f };
    m_dir = { 1.0f, 0.0f };
    for ( int k = 0; k < 2; ++k )
    {
        m_sweeper[k].m_pos = onSheet( { NearHog + 2.0f + k * 0.6f, k == 0 ? -2.0f : 2.0f } );
        m_sweeper[k].m_yaw = facing( { -1.0f, 0.0f } );
        m_sweeper[k].m_speed = 0.0f;
    }
    if ( computerThrows() )
    {
        planShot();
        m_shot.m_spin = m_plan.m_spin;
    }
    else
        m_shot = m_playerShot;
}

void Curling::planShot()
{
    const int   team = throwing();
    const bool  last = m_thrown == 7;
    const int   level = m_demo && team == 0 ? 2 : m_difficulty;
    const float sigmaBroom[3] = { 0.13f, 0.08f, 0.045f }, sigmaSpeed[3] = { 0.020f, 0.012f, 0.007f };
    struct CandS
    {
        ShotS   m_shot;
        Vector2 m_target;
        bool    m_draw;
    };
    std::vector<CandS> cands;
    for ( float spin : { 1.0f, -1.0f } )
    {
        for ( Vector2 t : { Vector2{ Tee, 0.0f }, Vector2{ Tee - 0.45f, 0.35f }, Vector2{ Tee - 0.45f, -0.35f },
                            Vector2{ Tee + 0.45f, 0.4f }, Vector2{ Tee + 0.45f, -0.4f } } )
            cands.push_back( { solveDraw( t, spin ), t, true } );
        if ( !last && m_thrown < 6 )
            for ( Vector2 t : { Vector2{ Tee - 3.3f, 0.0f }, Vector2{ Tee - 3.1f, 0.55f }, Vector2{ Tee - 3.1f, -0.55f } } )
                cands.push_back( { solveDraw( t, spin ), t, true } );
        for ( const StoneS &s : m_stones )
            if ( s.m_inPlay && s.m_team != team && s.m_pos.x > FarHog - 0.5f )
                cands.push_back( { solveHit( s.m_pos, spin, 3.0f ), s.m_pos, false } );
    }
    float best = -1e9f;
    for ( const CandS &cand : cands )
    {
        float total = 0.0f;
        for ( int k = 0; k < 3; ++k )
        {
            ShotS shot = cand.m_shot;
            if ( k > 0 )
            {
                const float sgn = k == 1 ? 1.0f : -1.0f;
                shot.m_broom += sgn * sigmaBroom[level];
                shot.m_speed *= 1.0f + sgn * sigmaSpeed[level];
            }
            std::vector<StoneS> look = m_stones;
            look.push_back( launched( shot, team ) );
            settle( look );
            hogRule( look.back() );
            total += judge( look, team, last );
        }
        const float value = total / 3.0f + ( cand.m_draw ? 0.02f : 0.0f );
        if ( value > best )
        {
            best = value;
            m_plan = cand.m_shot;
            m_planTarget = cand.m_target;
            m_planDraw = cand.m_draw;
        }
    }
    // The execution is not perfect; a draw goes a little light, so the sweepers can carry it.
    m_plan.m_broom += m_rng.normal() * sigmaBroom[level];
    m_plan.m_speed *= 1.0f + m_rng.normal() * sigmaSpeed[level] - ( m_planDraw ? 0.012f : 0.0f );
}

void Curling::beginDelivery( const ShotS &shot )
{
    m_shot = shot;
    if ( !computerThrows() ) m_playerShot = shot;
    StoneS s;
    s.m_pos = { StartX, 0.0f };
    s.m_team = throwing();
    s.m_spin = shot.m_spin;
    m_stones.push_back( s );
    m_current = static_cast<int>( m_stones.size() ) - 1;
    m_dir = aimDir( shot.m_broom );
    // The push out of the hack, then the slide: fast enough to leave the hand at the shot's speed.
    const float a = Mu * Gravity;
    float       v = shot.m_speed;
    for ( int it = 0; it < 3; ++it ) v = std::sqrt( shot.m_speed * shot.m_speed + 2.0f * a * std::max( ReleaseX - StartX - 0.45f * v, 0.0f ) );
    m_vStart = v;
    m_deliverSpeed = 0.0f;
    m_phase = PhaseE::DELIVER;
    m_phaseTime = 0.0f;
}

void Curling::release()
{
    StoneS     &s = m_stones[m_current];
    const float slip[3] = { 0.0f, 0.0008f, 0.0016f };
    const float error = computerThrows() ? 0.0f : m_rng.normal() * slip[m_difficulty];
    const StoneS go = launched( m_shot, s.m_team, error );
    s.m_pos = go.m_pos;
    s.m_vel = go.m_vel;
    s.m_spin = go.m_spin;
    m_released = true;
    m_throwerSpeed = m_deliverSpeed;
    m_phase = PhaseE::TRAVEL;
    m_phaseTime = 0.0f;
    m_accum = 0.0f;
    m_aiTimer = 0.0f;
}

void Curling::applyRules()
{
    if ( m_current >= 0 ) hogRule( m_stones[m_current] );
    if ( m_current >= 0 )
    {
        const StoneS &s = m_stones[m_current];
        TraceLog( LOG_INFO, "CURLING: stone %d (%s, %s) at %.2f %.2f%s, %.2f m from the button", m_thrown + 1, TeamName[s.m_team],
                  m_planDraw ? "draw" : "hit", s.m_pos.x, s.m_pos.y, s.m_inPlay ? "" : " (out)",
                  Vector2Distance( s.m_pos, { Tee, 0.0f } ) );
    }
    // A good shot lifts the crowd: a stone close to the button, or a hit that clears one out.
    if ( m_current >= 0 && m_stones[m_current].m_inPlay &&
         Vector2Distance( m_stones[m_current].m_pos, { Tee, 0.0f } ) < 0.45f )
        m_cheer = 1.0f;
}

void Curling::nextStone()
{
    ++m_thrown;
    if ( m_thrown >= 8 )
    {
        countEnd();
        m_phase = PhaseE::END;
        m_phaseTime = 0.0f;
        return;
    }
    beginThrow();
}

void Curling::countEnd()
{
    int       team = -1;
    const int n = countHouse( m_stones, team );
    m_lastScorer = n > 0 ? team : -1;
    m_lastPoints = n;
    TraceLog( LOG_INFO, "CURLING: at %.1f s end %d: %s %d, score %d:%d", m_clock, m_end + 1, n > 0 ? TeamName[team] : "blank", n,
              m_score[0] + ( team == 0 ? n : 0 ), m_score[1] + ( team == 1 ? n : 0 ) );
    if ( n > 0 )
    {
        m_score[team] += n;
        m_endPoints[m_end][team] = n;
        m_hammer = 1 - team;   // the team that scored gives up the last stone
        m_cheer = 1.0f;
    }
}

void Curling::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool cpu = computerThrows();
    const bool press = in.m_jump.m_action || in.m_accept;
    std::vector<HitS> hits;
    float             scale = 1.0f;

    switch ( m_phase )
    {
    case PhaseE::AIM:
        if ( cpu )
        {
            // The skip walks the broom to the computer's aim.
            m_shot.m_broom = approach( m_shot.m_broom, m_plan.m_broom, 3.0f, dt );
            if ( m_phaseTime > ( m_demo ? 0.8f : 1.4f ) )
            {
                m_phase = PhaseE::WEIGHT;
                m_phaseTime = 0.0f;
            }
            break;
        }
        m_shot.m_broom = clampf( m_shot.m_broom + in.m_jump.m_balance * 1.1f * dt, -2.1f, 2.1f );
        if ( in.m_up || in.m_down ) m_shot.m_spin = -m_shot.m_spin;
        if ( press )
        {
            m_phase = PhaseE::WEIGHT;
            m_phaseTime = 0.0f;
            m_needle = 0.0f;
            m_needleDir = 1.0f;
        }
        break;
    case PhaseE::WEIGHT:
        if ( cpu )
        {
            m_needle = approach( m_needle, clampf( weightForSpeed( m_plan.m_speed ), 0.0f, 1.0f ), 4.0f, dt );
            if ( m_phaseTime > ( m_demo ? 0.4f : 0.8f ) ) beginDelivery( m_plan );
            break;
        }
        {
            const float period[3] = { 2.2f, 1.6f, 1.15f };
            m_needle += m_needleDir * dt / period[m_difficulty];
            if ( m_needle > 1.0f || m_needle < 0.0f )
            {
                m_needle = clampf( m_needle, 0.0f, 1.0f );
                m_needleDir = -m_needleDir;
                ++m_needlePasses;
            }
            if ( in.m_up || in.m_down ) m_shot.m_spin = -m_shot.m_spin;
            if ( press )
            {
                ShotS shot = m_shot;
                shot.m_speed = speedForWeight( m_needle );
                beginDelivery( shot );
            }
        }
        break;
    case PhaseE::DELIVER:
    {
        scale = cpu ? ( m_demo ? 2.0f : 1.5f ) : 1.0f;
        const float t = m_phaseTime * scale, step = dt * scale;
        m_deliverSpeed = t < 0.9f ? m_vStart * t / 0.9f : std::max( m_deliverSpeed - Mu * Gravity * step, 0.3f );
        StoneS &s = m_stones[m_current];
        s.m_pos = s.m_pos + m_dir * ( m_deliverSpeed * step );
        m_throwerPos = s.m_pos - m_dir * 0.62f;
        if ( s.m_pos.x >= ReleaseX )
        {
            release();
            if ( !computerThrows() ) rumble( 0.1f, 0.25f, 0.12f );
        }
        break;
    }
    case PhaseE::TRAVEL:
    {
        const StoneS &mine = m_stones[m_current];
        scale = m_demo ? 3.0f : ( cpu ? ( in.m_hold ? 7.0f : 2.6f ) : 1.6f );
        // Sweeping: the player holds the button; the computer sweeps a draw that would stop short.
        if ( !moving( mine ) )
            m_sweeping = false;
        else if ( !cpu )
            m_sweeping = in.m_hold;
        else
        {
            m_aiTimer -= dt * scale;
            if ( m_aiTimer <= 0.0f )
            {
                m_aiTimer = 0.15f;
                m_sweeping = cpuSweeps();
            }
        }
        if ( m_sweeping ) m_sweepTime += dt * scale;
        m_accum += dt * scale;
        int guard = 0;
        while ( m_accum >= SimStep && guard++ < 400 )
        {
            stepStones( m_stones, SimStep, m_sweeping ? m_current : -1, &hits );
            m_accum -= SimStep;
        }
        // The thrower slides on after letting go.
        m_throwerSpeed = std::max( 0.0f, m_throwerSpeed - 1.3f * dt * scale );
        m_throwerPos = m_throwerPos + m_dir * ( m_throwerSpeed * dt * scale );
        // The help: where the stone would stop without more sweeping.
        m_restShown = !cpu && m_difficulty < 2 && moving( mine );
        if ( m_restShown ) m_restAt = runAlone( mine );
        bool any = false;
        for ( const StoneS &s : m_stones ) any = any || moving( s );
        if ( !any || m_phaseTime > 70.0f )
        {
            for ( StoneS &s : m_stones ) s.m_vel = { 0.0f, 0.0f };
            applyRules();
            m_phase = PhaseE::SETTLE;
            m_phaseTime = 0.0f;
            m_sweeping = false;
            m_restShown = false;
        }
        break;
    }
    case PhaseE::SETTLE:
        if ( m_phaseTime > ( m_demo ? 0.8f : ( cpu ? 1.4f : 2.2f ) ) || ( press && m_phaseTime > 0.4f ) ) nextStone();
        break;
    case PhaseE::END:
        if ( m_phaseTime > ( m_demo ? 2.5f : 5.0f ) || ( press && m_phaseTime > 1.0f ) )
        {
            if ( advanceEnd() )
            {
                m_phase = PhaseE::OVER;
                m_phaseTime = 0.0f;
                if ( !m_counted && !m_demo && m_players < 2 )
                {
                    ++c.m_settings.m_curlGames;
                    if ( m_score[0] > m_score[1] ) ++c.m_settings.m_curlWins;
                }
                m_counted = true;
                m_cheer = 1.0f;
                c.m_audio.cowbells( 4.0f );
            }
        }
        break;
    case PhaseE::OVER:
        if ( press && m_phaseTime > 1.5f )
        {
            if ( m_event )
            {
                m_eventOver = true;   // the winter games go on with the medals
                m_done = true;
            }
            else
                newGame();
        }
        if ( m_demo && m_phaseTime > 4.0f ) newGame();
        break;
    }

    // The help on the easy level: the path a draw would take, while aiming.
    m_path.clear();
    if ( !cpu && m_difficulty == 0 && ( m_phase == PhaseE::AIM || m_phase == PhaseE::WEIGHT ) )
    {
        ShotS shot = m_shot;
        shot.m_speed = m_phase == PhaseE::WEIGHT ? speedForWeight( m_needle ) : speedForWeight( weightForSpeed( std::sqrt( 2.0f * Mu * Gravity * ( Tee - ReleaseX ) ) ) );
        runAlone( launched( shot, 0 ), &m_path );
    }

    // Sound and crowd: the stones rumble, the brooms brush, stone clacks on stone.
    float fastest = m_phase == PhaseE::DELIVER ? m_deliverSpeed : 0.0f;
    for ( const StoneS &s : m_stones ) fastest = std::max( fastest, s.m_inPlay ? Vector2Length( s.m_vel ) : 0.0f );
    c.m_audio.setStone( clampf( fastest / 3.0f, 0.0f, 1.0f ) * 0.8f );
    c.m_audio.setSweep( m_sweeping ? 1.0f : 0.0f );
    if ( m_sweeping && !computerThrows() ) rumbleHold( 0.0f, 0.18f );
    float strongest = 0.0f;
    for ( const HitS &h : hits ) strongest = std::max( strongest, h.m_strength );
    if ( strongest > 0.05f )
    {
        c.m_audio.clack( clampf( strongest / 2.5f, 0.0f, 1.0f ) );
        rumble( 0.15f + 0.6f * clampf( strongest / 2.5f, 0.0f, 1.0f ), 0.5f, 0.25f );
        if ( strongest > 1.2f ) m_cheer = std::max( m_cheer, 0.8f );
    }
    m_cheer = std::max( 0.0f, m_cheer - 0.3f * dt );
    c.m_audio.setCrowd( 0.3f, m_cheer );
    c.m_audio.setWind( 0.0f, 0.0f );
    c.m_audio.setSkis( 0.0f, 1.0f );

    updateCurlers( c.m_figure, dt * ( m_phase == PhaseE::TRAVEL || m_phase == PhaseE::DELIVER ? scale : 1.0f ) );
    updateCamera( dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.1f }, dt );
}

void Curling::updateCurlers( const Figure &figure, float dt )
{
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> P;
    const int team = throwing();

    // The thrower: in the hack crouched over the stone, the slide in the lunge, the follow-through, then up.
    {
        CurlerS         &cu = m_thrower;
        const SkinModel &m = figure.body( cu.m_body );
        const int        crouch = figure.clip( cu.m_body, "Crouch_Idle_Loop" );
        m.sample( crouch >= 0 ? crouch : figure.idleClip( cu.m_body ), m_clock, P );
        cu.m_pos = onSheet( m_throwerPos );
        cu.m_yaw = facing( m_dir );
        placeCurler( cu );
        // How far into the lunge, and how far up again after the slide.
        float lunge = 0.0f, up = 0.0f;
        if ( m_phase == PhaseE::DELIVER ) lunge = smooth01( m_phaseTime * 2.0f );
        if ( m_released )
        {
            lunge = 1.0f;
            up = m_throwerSpeed > 0.05f ? 0.0f : smooth01( ( m_phaseTime - 2.0f ) / 1.2f );
            if ( m_phase != PhaseE::TRAVEL ) up = 1.0f;
        }
        const Vector3 setPelvis = { 0, 0.47f, -0.28f }, lungePelvis = { 0, 0.40f, -0.30f }, standPelvis = { 0, 0.92f, -0.02f };
        const Vector3 pelvisAt = Vector3Lerp( Vector3Lerp( setPelvis, lungePelvis, lunge ), standPelvis, up );
        const float   lean = lerpf( lerpf( 62.0f, 66.0f, lunge ), 10.0f, up ) * DegToRad;
        const int     pelvis = m.bone( "pelvis" );
        m.shift( P, pelvis, pelvisAt - P[pelvis].translation );
        leanBack( m, P, lean );
        const Vector3 footL = Vector3Lerp( Vector3Lerp( { 0.12f, 0.08f, 0.12f }, { 0.09f, 0.08f, 0.10f }, lunge ), { 0.12f, 0.08f, 0.0f }, up );
        const Vector3 footR = Vector3Lerp( Vector3Lerp( { -0.13f, 0.09f, -0.62f }, { -0.16f, 0.07f, -1.02f }, lunge ), { -0.12f, 0.08f, 0.0f }, up );
        setFoot( m, P, "_l", footL, { 0.15f, 0.0f, 1.0f }, { 0.0f, -0.445f, 0.896f } );
        setFoot( m, P, "_r", footR, Vector3Lerp( { -0.1f, -1.0f, 0.3f }, { -0.15f, 0.0f, 1.0f }, up ),
                 Vector3Lerp( { 0.0f, -0.55f, -0.83f }, { 0.0f, -0.445f, 0.896f }, up ) );
        // The right hand on the stone's handle until it lets go; the left holds the broom out for balance.
        const Matrix toBody = MatrixInvert( cu.m_world );
        if ( !m_released )
        {
            const Vector2 stoneAt = m_current >= 0 ? m_stones[m_current].m_pos : Vector2{ StartX, 0.0f };
            setHand( m, P, "_r", Vector3Transform( onSheet( stoneAt, 0.15f ), toBody ), { -1.0f, -0.2f, -0.5f } );
        }
        else
            setHand( m, P, "_r", Vector3Lerp( { -0.08f, 0.34f, 0.60f }, { -0.30f, 0.85f, 0.10f }, up ), { -1.0f, -0.2f, -0.5f } );
        const Vector3 headLocal = Vector3Lerp( { 0.72f, 0.02f, 0.58f }, { 0.34f, 0.02f, 0.32f }, up );
        const Vector3 topLocal = Vector3Lerp( { 0.30f, 0.62f, -0.05f }, { 0.28f, 1.30f, 0.20f }, up );
        const Vector3 head = Vector3Transform( headLocal, cu.m_world ), top = Vector3Transform( topLocal, cu.m_world );
        const Vector3 dir = Vector3Normalize( top - head );
        cu.m_broomAt = frameAlong( head, dir );
        setHand( m, P, "_l", Vector3Transform( head + dir * 0.75f, toBody ), { 1.0f, -0.3f, -0.4f } );
        finish( m, P, cu );
    }

    // The sweepers wait beside the sheet, then run with the stone, one on each side, brooms in front of it.
    const bool    escort = m_released && m_current >= 0 && moving( m_stones[m_current] );
    const Vector2 stone = m_current >= 0 ? m_stones[m_current].m_pos : Vector2{ StartX, 0.0f };
    Vector2       along = { 1.0f, 0.0f };
    if ( m_current >= 0 && moving( m_stones[m_current] ) ) along = Vector2Normalize( m_stones[m_current].m_vel );
    const Vector2 across = { -along.y, along.x };
    for ( int k = 0; k < 2; ++k )
    {
        CurlerS         &cu = m_sweeper[k];
        const SkinModel &m = figure.body( cu.m_body );
        const float      side = k == 0 ? -1.0f : 1.0f;   // which side of the stone
        Vector2          at = { cu.m_pos.x, cu.m_pos.z };
        if ( escort )
        {
            const Vector2 want = stone + along * ( 0.75f + 0.25f * k ) + across * ( side * 0.78f );
            const Vector2 d = want - at;
            const float   dist = Vector2Length( d );
            const float   v = std::min( dist / std::max( dt, 1e-4f ), 5.0f );
            if ( dist > 1e-4f ) at = at + d * ( std::min( v * dt, dist ) / dist );
            cu.m_speed = approach( cu.m_speed, Vector2Length( m_stones[m_current].m_vel ) + std::min( dist, 2.0f ), 6.0f, dt );
            cu.m_yaw = approach( cu.m_yaw, facing( Vector2Rotate( along, -side * 0.45f ) ), 6.0f, dt );
        }
        else
            cu.m_speed = approach( cu.m_speed, 0.0f, 4.0f, dt );
        cu.m_pos = onSheet( at );
        placeCurler( cu );
        const int jog = figure.clip( cu.m_body, "Jog_Fwd_Loop" );
        if ( cu.m_speed > 0.25f && jog >= 0 )
        {
            cu.m_clip += dt * clampf( cu.m_speed / 2.6f, 0.45f, 1.3f );
            m.sample( jog, cu.m_clip, P );
        }
        else
            m.sample( figure.idleClip( cu.m_body ), m_clock + k * 1.7f, P );
        const bool working = escort && m_phase == PhaseE::TRAVEL;
        leanBack( m, P, ( working ? ( m_sweeping ? 0.62f : 0.48f ) : 0.12f ) );
        Vector3 head, top;
        if ( working )
        {
            const float osc = m_sweeping ? 0.17f * std::sin( m_sweepTime * 2.0f * Pi * 4.2f + k * Pi ) : 0.0f;
            const Vector2 pad = stone + along * ( 0.42f + 0.12f * k ) + across * ( osc + side * 0.05f );
            head = onSheet( pad, m_sweeping ? 0.0f : 0.05f );
            top = cu.m_pos + Vector3{ 0.0f, 1.05f, 0.0f } + onSheet( along * 0.15f - across * ( side * 0.05f ) );
        }
        else
        {
            head = Vector3Transform( { 0.30f * -side, 0.02f, 0.30f }, cu.m_world );
            top = Vector3Transform( { 0.22f * -side, 1.30f, 0.15f }, cu.m_world );
        }
        holdBroom( m, P, cu, head, top );
        finish( m, P, cu );
    }

    // The skip: in the far house behind the broom that marks the aim; then behind the house, watching.
    {
        CurlerS &cu = m_skip;
        cu.m_body = team == 0 ? 0 : 1;
        const SkinModel &m = figure.body( cu.m_body );
        const bool aiming = m_phase == PhaseE::AIM || m_phase == PhaseE::WEIGHT || m_phase == PhaseE::DELIVER;
        const Vector2 mark = { Tee, m_shot.m_broom };
        const Vector2 want = aiming ? mark + Vector2{ 0.65f, 0.0f } : Vector2{ BackLine + 1.0f, clampf( m_shot.m_broom * 0.5f, -1.2f, 1.2f ) };
        Vector2       at = { cu.m_pos.x, cu.m_pos.z };
        at = Vector2Lerp( at, want, 1.0f - std::exp( -dt * 4.0f ) );
        cu.m_pos = onSheet( at );
        cu.m_yaw = facing( { -1.0f, 0.0f } );
        placeCurler( cu );
        m.sample( figure.idleClip( cu.m_body ), m_clock * 0.9f + 3.0f, P );
        leanBack( m, P, aiming ? 0.32f : 0.10f );
        const Vector3 head = aiming ? onSheet( mark, 0.0f ) : Vector3Transform( { 0.28f, 0.02f, 0.30f }, cu.m_world );
        const Vector3 top = aiming ? cu.m_pos + Vector3{ -0.12f, 1.12f, 0.12f } : Vector3Transform( { 0.22f, 1.30f, 0.15f }, cu.m_world );
        holdBroom( m, P, cu, head, top );
        finish( m, P, cu );
    }
}

void Curling::updateCamera( float dt )
{
    Vector3 wantPos{}, wantTarget{};
    float   wantFov = 45.0f;
    // The house seen from high up in front of it.
    const Vector3 houseFrom = { Tee - 9.5f, 8.6f, 0.0f }, houseAt = { Tee + 0.4f, 0.0f, 0.0f };
    switch ( m_phase )
    {
    case PhaseE::AIM:
    case PhaseE::WEIGHT:
        // A long lens from behind the hack, down the sheet to the skip and the house.
        wantPos = { -6.0f, 2.4f, 0.0f };
        wantTarget = { Tee - 1.2f, 0.2f, 0.0f };
        wantFov = 13.0f;
        break;
    case PhaseE::DELIVER:
    {
        const Vector2 s = m_stones[m_current].m_pos;
        wantPos = onSheet( s - m_dir * 4.2f, 1.55f );
        wantTarget = onSheet( s + m_dir * 9.0f, 0.1f );
        wantFov = 40.0f;
        break;
    }
    case PhaseE::TRAVEL:
    {
        const StoneS &s = m_stones[m_current];
        Vector2       along = moving( s ) ? Vector2Normalize( s.m_vel ) : Vector2{ 1.0f, 0.0f };
        along = Vector2Normalize( Vector2Lerp( { 1.0f, 0.0f }, along, 0.4f ) );
        const Vector3 chasePos = onSheet( s.m_pos - along * 5.0f, 2.0f );
        const Vector3 chaseAt = onSheet( s.m_pos + along * 7.0f, 0.0f );
        const float   k = smooth01( ( s.m_pos.x - 21.0f ) / 8.0f );
        wantPos = Vector3Lerp( chasePos, houseFrom, k );
        wantTarget = Vector3Lerp( chaseAt, houseAt, k );
        wantFov = lerpf( 42.0f, 38.0f, k );
        break;
    }
    case PhaseE::SETTLE:
    case PhaseE::END:
        wantPos = houseFrom;
        wantTarget = houseAt;
        wantFov = 38.0f;
        break;
    case PhaseE::OVER:
        wantPos = { Tee - 16.0f, 5.5f, -10.0f };
        wantTarget = { Tee - 5.0f, 0.5f, 1.0f };
        wantFov = 50.0f;
        break;
    }
    // Cuts between the views, smooth inside them.
    static PhaseE shown = PhaseE::OVER;
    const bool    cut = m_camPos.y == 0.0f || ( shown != m_phase && ( m_phase == PhaseE::AIM || m_phase == PhaseE::DELIVER || m_phase == PhaseE::OVER ) );
    shown = m_phase;
    if ( cut )
    {
        m_camPos = wantPos;
        m_camTarget = wantTarget;
        m_fov = wantFov;
    }
    m_camPos = approach3( m_camPos, wantPos, 5.0f, dt );
    m_camTarget = approach3( m_camTarget, wantTarget, 6.0f, dt );
    m_fov = approach( m_fov, wantFov, 4.0f, dt );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Curling::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setCrowd( m_cheer );
    // The park at night under softer floodlights: it should look like night.
    if ( m_light.m_night > 0.5f ) r.setLampLevel( 0.72f );
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the help on the ice and the snow.
    auto scene = [&]( bool shadow )
    {
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_sheet, SurfaceE::SHEET );
    r.draw( m_props, SurfaceE::PLAIN );
    r.draw( m_lamps, SurfaceE::GLOW );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_crowd, SurfaceE::CROWD );
    m_fans.draw( r, c.m_figure );

    // The stones on the sheet, and the ones still to be thrown beside the near house.
    int left[2] = { 4, 4 };
    for ( const StoneS &s : m_stones ) --left[s.m_team];
    for ( const StoneS &s : m_stones )
    {
        if ( !s.m_inPlay ) continue;
        const Matrix at = MatrixMultiply( MatrixRotateY( s.m_turn ), MatrixTranslate( s.m_pos.x, 0.0f, s.m_pos.y ) );
        r.draw( m_stone, SurfaceE::PLAIN, at );
        r.draw( m_handle, SurfaceE::PLAIN, at, Handles[s.m_team] );
    }
    for ( int t = 0; t < 2; ++t )
        for ( int k = 0; k < left[t]; ++k )
        {
            const Matrix at = MatrixTranslate( -0.95f + k * 0.34f, 0.0f, ( t == 0 ? -1.0f : 1.0f ) * ( Half - 0.32f ) );
            r.draw( m_stone, SurfaceE::PLAIN, at );
            r.draw( m_handle, SurfaceE::PLAIN, at, Handles[t] );
        }

    // The players: the throwing team.
    if ( c.m_figure.ready() )
    {
        const int team = throwing();
        r.setSuit( SuitA[team], SuitB[team], SuitC[team] );
        for ( const CurlerS *cu : { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip } )
        {
            if ( cu->m_bones.empty() ) continue;
            const SkinModel &m = c.m_figure.body( cu->m_body );
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], cu->m_bones.data(),
                               static_cast<int>( cu->m_bones.size() ), cu->m_world );
            }
            r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, MatrixMultiply( cu->m_hatAt, cu->m_world ), SuitA[team] );
            if ( cu->m_broom ) r.draw( m_broom, SurfaceE::PLAIN, cu->m_broomAt, SuitB[team] );
        }
    }
    if ( shadow ) return;

    // The easy level's help on the ice: the path, and where the stone would stop.
    rlBegin( RL_QUADS );
    auto mark = [&]( Vector2 p, float size, Color col ) {
        rlColor4ub( col.r, col.g, col.b, col.a );
        const Vector3 q = onSheet( p, 0.004f );
        rlVertex3f( q.x - size, q.y, q.z );
        rlVertex3f( q.x, q.y, q.z + size );
        rlVertex3f( q.x + size, q.y, q.z );
        rlVertex3f( q.x, q.y, q.z - size );
    };
    for ( size_t i = 0; i < m_path.size(); i += 2 ) mark( m_path[i], 0.05f, { 40, 220, 120, 200 } );
    if ( m_restShown )
        for ( int k = 0; k < 16; ++k )
        {
            const float a = 2.0f * Pi * k / 16.0f;
            mark( m_restAt + Vector2{ std::cos( a ), std::sin( a ) } * StoneR * 1.25f, 0.025f, { 40, 220, 120, 230 } );
        }
    rlEnd();
    m_snowfall.draw( m_cam );
    };
    // The shadow map round what lies close in front of the camera (sharp there; the far end matters less).
    const Vector3 look = Vector3Normalize( m_cam.target - m_cam.position );
    r.shadowPass( m_cam.position + look * 20.0f, 34.0f, m_light, [&]() { scene( true ); } );
    r.reflectionPass( m_cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z, 14.0f );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    scene( false );
    r.end();
    drawHud( c );
}

void Curling::drawHouseMap( Rectangle rect ) const
{
    const float x0 = 30.6f, x1 = SheetEnd;
    const float scale = rect.height / ( x1 - x0 );
    auto        map = [&]( Vector2 p ) {
        return Vector2{ rect.x + ( p.y + Half ) * scale, rect.y + ( x1 - p.x ) * scale };
    };
    DrawRectangleRec( rect, { 236, 242, 250, 235 } );
    const Vector2 button = map( { Tee, 0.0f } );
    DrawCircleV( button, House * scale, { 26, 76, 200, 255 } );
    DrawCircleV( button, 1.22f * scale, { 236, 242, 250, 255 } );
    DrawCircleV( button, 0.61f * scale, { 210, 26, 30, 255 } );
    DrawCircleV( button, 0.152f * scale, { 236, 242, 250, 255 } );
    const Color lineCol = { 30, 30, 40, 255 };
    for ( float x : { Tee, BackLine } )
        DrawLineEx( map( { x, -Half } ), map( { x, Half } ), 1.0f, lineCol );
    DrawLineEx( map( { FarHog, -Half } ), map( { FarHog, Half } ), 2.5f, { 210, 26, 30, 255 } );
    DrawLineEx( map( { x0, 0.0f } ), map( { FarHack, 0.0f } ), 1.0f, lineCol );
    for ( size_t i = 0; i < m_path.size(); i += 2 )
        if ( m_path[i].x > x0 ) DrawCircleV( map( m_path[i] ), 1.5f, { 30, 170, 90, 255 } );
    if ( m_restShown && m_restAt.x > x0 ) DrawCircleLinesV( map( m_restAt ), StoneR * scale, { 20, 150, 70, 255 } );
    for ( const StoneS &s : m_stones )
    {
        if ( !s.m_inPlay || s.m_pos.x < x0 - StoneR ) continue;
        const Vector2 p = map( s.m_pos );
        DrawCircleV( p, StoneR * scale + 1.0f, { 60, 62, 70, 255 } );
        DrawCircleV( p, StoneR * scale * 0.72f, Handles[s.m_team] );
    }
    if ( m_phase == PhaseE::AIM || m_phase == PhaseE::WEIGHT )
    {
        const Vector2 b = map( { Tee, m_shot.m_broom } );
        DrawLineEx( { b.x - 5, b.y - 5 }, { b.x + 5, b.y + 5 }, 2.0f, { 20, 20, 24, 255 } );
        DrawLineEx( { b.x - 5, b.y + 5 }, { b.x + 5, b.y - 5 }, 2.0f, { 20, 20, 24, 255 } );
    }
    DrawRectangleLinesEx( rect, 1.0f, { 20, 26, 40, 255 } );
}

void Curling::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const int   team = throwing();
    const bool  cpu = computerThrows();

    // Where and when.
    ui.panel( { 24 * s, 24 * s, 330 * s, 84 * s }, glass );
    ui.text( std::string( "Curling \xC2\xB7 " ) + m_spec.m_name, 40 * s, 32 * s, 28 * s, ink );
    const std::string endName = m_end >= m_endsChosen ? L( "Zusatzend", "Extra end" )
                                                       : "End " + std::to_string( m_end + 1 ) + L( " von ", " of " ) + std::to_string( m_endsChosen );
    ui.text( endName + L( "  \xC2\xB7  Stein ", "  \xC2\xB7  stone " ) + std::to_string( std::min( m_thrown + 1, 8 ) ) + L( " von 8", " of 8" ), 40 * s, 68 * s, 20 * s, accent );

    // The score: both teams, the hammer, the stones left.
    {
        const float pw = 360 * s, px = w * 0.5f - pw * 0.5f;
        ui.panel( { px, 24 * s, pw, 76 * s }, glass );
        int left[2] = { 4, 4 };
        for ( const StoneS &st : m_stones ) --left[st.m_team];
        for ( int t = 0; t < 2; ++t )
        {
            const float cx = px + ( t == 0 ? 0.25f : 0.75f ) * pw;
            ui.text( teamName( t ), cx, 30 * s, 20 * s, t == team && m_phase != PhaseE::END && m_phase != PhaseE::OVER ? accent : dim,
                     AlignE::CENTER );
            ui.text( std::to_string( m_score[t] ), cx, 50 * s, 34 * s, ink, AlignE::CENTER );
            for ( int k = 0; k < left[t]; ++k )
                DrawCircleV( { cx - 27 * s + k * 18 * s, 92 * s }, 5 * s, Handles[t] );
            if ( t == m_hammer )
                DrawCircleV( { cx + ( t == 0 ? -1.0f : 1.0f ) * 52 * s, 68 * s }, 6 * s, { 250, 250, 252, 255 } );
        }
        ui.text( ":", px + pw * 0.5f, 50 * s, 34 * s, dim, AlignE::CENTER );
    }

    // The house from above.
    const float mapH = 330 * s, mapW = mapH * ( 2.0f * Half ) / ( SheetEnd - 30.6f );
    drawHouseMap( { w - mapW - 24 * s, 24 * s, mapW, mapH } );

    // What to do now.
    const float by = h - 150 * s;
    if ( m_phase == PhaseE::AIM && !cpu )
    {
        ui.panel( { w * 0.5f - 330 * s, by, 660 * s, 112 * s }, glass );
        ui.text( std::string( L( "Drall: ", "Curl: " ) ) +
                     ( m_shot.m_spin > 0.0f ? L( "im Uhrzeigersinn \xE2\x80\x93 curlt nach rechts", "clockwise \xE2\x80\x93 curls to the right" )
                                            : L( "gegen den Uhrzeigersinn \xE2\x80\x93 curlt nach links", "anticlockwise \xE2\x80\x93 curls to the left" ) ),
                 w * 0.5f, by + 12 * s, 26 * s, accent, AlignE::CENTER );
        ui.text( std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
                     L( " links/rechts: Besen des Skips (Ziel)  \xC2\xB7  hoch/runter: Drall  \xC2\xB7  ", " left/right: the skip's broom (aim)  \xC2\xB7  up/down: curl  \xC2\xB7  " ) +
                     act + L( ": Gewicht", ": weight" ), w * 0.5f,
                 by + 50 * s, 19 * s, ink, AlignE::CENTER );
        ui.text( L( "Der Stein l\xC3\xA4uft auf den Besen zu und curlt zum Ende hin ab.", "The stone runs at the broom and curls away near the end." ), w * 0.5f, by + 78 * s, 17 * s, dim,
                 AlignE::CENTER );
    }
    if ( m_phase == PhaseE::WEIGHT || ( m_phase == PhaseE::AIM && cpu ) || ( m_phase == PhaseE::DELIVER && !cpu ) )
    {
        if ( m_phase != PhaseE::AIM )
        {
            // The weight scale: too light, guard, the house, too far, a hit.
            const float bw = 640 * s, bx = w * 0.5f - bw * 0.5f, bh = 26 * s, y = by + 40 * s;
            ui.panel( { bx - 16 * s, by, bw + 32 * s, 112 * s }, glass );
            struct ZoneS
            {
                float       m_from, m_to;
                Color       m_col;
                const char *m_name;
            };
            const float guardFrom = weightForSpeed( std::sqrt( 2.0f * Mu * Gravity * ( FarHog + StoneR - ReleaseX ) ) );
            const float houseFrom = weightForSpeed( std::sqrt( 2.0f * Mu * Gravity * ( Tee - House - ReleaseX ) ) );
            const float houseTo = weightForSpeed( std::sqrt( 2.0f * Mu * Gravity * ( Tee + House - ReleaseX ) ) );
            const ZoneS zones[] = { { 0.0f, guardFrom, { 150, 156, 170, 255 }, L( "zu kurz", "too short" ) },
                                    { guardFrom, houseFrom, { 70, 150, 220, 255 }, "Guard" },
                                    { houseFrom, houseTo, { 60, 190, 110, 255 }, L( "Haus", "House" ) },
                                    { houseTo, 0.8f, { 200, 150, 60, 255 }, L( "zu weit", "too long" ) },
                                    { 0.8f, 1.0f, { 210, 70, 60, 255 }, "Takeout" } };
            for ( const ZoneS &z : zones )
            {
                DrawRectangleRec( { bx + z.m_from * bw, y, ( z.m_to - z.m_from ) * bw, bh }, z.m_col );
                ui.text( z.m_name, bx + 0.5f * ( z.m_from + z.m_to ) * bw, y + bh + 6 * s, 16 * s, ink, AlignE::CENTER );
            }
            const float nx = bx + clampf( m_phase == PhaseE::DELIVER ? weightForSpeed( m_shot.m_speed ) : m_needle, 0.0f, 1.0f ) * bw;
            DrawRectangleRec( { nx - 3 * s, y - 8 * s, 6 * s, bh + 16 * s }, ink );
            ui.text( cpu ? teamName( team ) + L( " w\xC3\xA4hlt das Gewicht", " chooses the weight" ) : act + L( ": Gewicht festlegen und abgeben", ": set the weight and release" ), w * 0.5f, by + 8 * s,
                     20 * s, accent, AlignE::CENTER );
        }
        else
        {
            ui.panel( { w * 0.5f - 260 * s, by + 40 * s, 520 * s, 60 * s }, glass );
            ui.text( L( "Der Computer zielt \xE2\x80\xA6", "The computer takes aim \xE2\x80\xA6" ), w * 0.5f, by + 54 * s, 24 * s, ink, AlignE::CENTER );
        }
    }
    if ( m_phase == PhaseE::TRAVEL )
    {
        ui.panel( { w * 0.5f - 260 * s, by + 40 * s, 520 * s, 60 * s }, glass );
        if ( !cpu )
            ui.text( m_sweeping ? std::string( L( "Wischen! \xE2\x80\x93 der Stein l\xC3\xA4uft weiter und gerader", "Sweep! \xE2\x80\x93 the stone runs further and straighter" ) )
                                : act + L( " halten: wischen", " held: sweep" ), w * 0.5f, by + 54 * s,
                     24 * s, m_sweeping ? accent : ink, AlignE::CENTER );
        else
            ui.text( std::string( m_sweeping ? L( "Es wird gewischt", "Sweeping" ) : team == 0 ? L( "Dein Stein", "Your stone" ) : L( "Stein des Computers", "The computer's stone" ) ) +
                         "  \xC2\xB7  " + act + L( " halten: schneller", " held: faster" ),
                     w * 0.5f, by + 56 * s, 22 * s, ink, AlignE::CENTER );
    }
    if ( m_phase == PhaseE::SETTLE && m_current >= 0 && !m_stones[m_current].m_inPlay )
    {
        ui.panel( { w * 0.5f - 220 * s, by + 40 * s, 440 * s, 60 * s }, glass );
        ui.text( m_stones[m_current].m_pos.x - StoneR < FarHog && !m_stones[m_current].m_touched ? L( "Nicht \xC3\xBC" "ber die Hog Line \xE2\x80\x93 raus", "Short of the hog line \xE2\x80\x93 out" )
                                                                                              : L( "Der Stein ist aus dem Spiel", "The stone is out of play" ),
                 w * 0.5f, by + 56 * s, 22 * s, ink, AlignE::CENTER );
    }

    // An end counted, the game over: the scoreboard.
    if ( m_phase == PhaseE::END || m_phase == PhaseE::OVER )
    {
        const int   ends = m_ends;
        const float pw = 140 * s + ends * 46 * s + 80 * s, ph = 230 * s;
        const float px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f;
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        std::string title;
        if ( m_phase == PhaseE::OVER && m_players > 1 )
            title = teamName( m_score[0] > m_score[1] ? 0 : 1 ) + L( " gewinnt!", " wins!" );
        else if ( m_phase == PhaseE::OVER )
            title = m_score[0] > m_score[1] ? L( "Sieg!", "You win!" ) : L( "Niederlage", "Defeat" );
        else if ( m_lastScorer < 0 )
            title = L( "Leeres End", "Blank end" );
        else if ( m_players > 1 )
            title = teamName( m_lastScorer ) + L( " punktet ", " scores " ) + std::to_string( m_lastPoints );
        else
            title = std::string( m_lastScorer == 0 ? L( "Du punktest ", "You score " ) : L( "Der Computer punktet ", "The computer scores " ) ) +
                    std::to_string( m_lastPoints );
        ui.text( title, w * 0.5f, py + 16 * s, 36 * s, m_phase == PhaseE::OVER || m_lastScorer == 0 ? accent : ink, AlignE::CENTER );
        for ( int e = 0; e < ends; ++e )
            ui.text( std::to_string( e + 1 ), px + 140 * s + e * 46 * s + 23 * s, py + 76 * s, 18 * s, dim, AlignE::CENTER );
        ui.text( "Ges.", px + 140 * s + ends * 46 * s + 40 * s, py + 76 * s, 18 * s, dim, AlignE::CENTER );
        for ( int t = 0; t < 2; ++t )
        {
            const float y = py + 104 * s + t * 40 * s;
            DrawCircleV( { px + 26 * s, y + 13 * s }, 8 * s, Handles[t] );
            ui.text( teamName( t ), px + 42 * s, y, 24 * s, ink );
            for ( int e = 0; e <= std::min( m_end, ends - 1 ); ++e )
                ui.text( std::to_string( m_endPoints[e][t] ), px + 140 * s + e * 46 * s + 23 * s, y, 24 * s,
                         m_endPoints[e][t] > 0 ? ink : dim, AlignE::CENTER );
            ui.text( std::to_string( m_score[t] ), px + 140 * s + ends * 46 * s + 40 * s, y, 26 * s, accent, AlignE::CENTER );
        }
        ui.text( m_phase == PhaseE::OVER ? ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Spiel  \xC2\xB7  ", ": new game  \xC2\xB7  " ) + backName( c.m_gamepad, c.m_settings ) + L( ": Men\xC3\xBC", ": menu" ) ) : act + L( ": weiter", ": next" ), w * 0.5f, py + ph - 36 * s,
                 18 * s, dim, AlignE::CENTER );
    }
}

}   // namespace coldgold
