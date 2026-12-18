/**
 * @file Curling.cpp
 * @brief Curling: the sheet and its venue, the stones' physics (friction, curl, sweeping, collisions), the rules, the
 *        computer's shots, the teams on the ice (the delivery, the sweepers, the skip's calls, the reactions),
 *        camera, sound, HUD.
 * @author Rene Weller
 */
#include "Curling.h"

#include "Boards.h"
#include "Broadcast.h"
#include "Commentary.h"
#include "AlpineVenue.h"
#include "IceHall.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Nations.h"
#include "Physics.h"
#include "Props.h"
#include "Race.h"
#include "Resort.h"
#include "Tutorial.h"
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

constexpr float MuBase = 0.0088f;        ///< friction of a stone on pebbled ice
constexpr float SweptMu = 0.80f;     ///< ... where it is swept
constexpr float CurlBase = 0.0052f;      ///< how strongly a turning stone curls (grows as it slows)
constexpr float SweptCurl = 0.55f;   ///< ... less where it is swept
constexpr float Restitution = 0.88f; ///< granite on granite
constexpr float SimStep = 1.0f / 120.0f;

float g_icePace = 1.0f;   ///< the venue's ice: above 1 it is keener (a stone runs further for the same weight)
float g_iceCurl = 1.0f;   ///< ... how much a turning stone curls on it

/** @return the friction of the venue's ice (the weight scale itself stays fixed: keen ice carries the same weight further) */
inline float mu()
{
    return MuBase / g_icePace;
}

/** @return how strongly a turning stone curls on the venue's ice */
inline float curlK()
{
    return CurlBase * g_iceCurl;
}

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
        const float decel = mu() * ( sw ? SweptMu : 1.0f ) * Gravity;
        if ( v <= decel * dt )
        {
            s.m_vel = { 0.0f, 0.0f };
            continue;
        }
        const Vector2 dir = s.m_vel / v;
        const Vector2 right = { -dir.y, dir.x };
        const float   lateral = curlK() * s.m_spin * ( sw ? SweptCurl : 1.0f ) / ( v + 0.25f );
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
    return std::sqrt( 2.0f * MuBase * Gravity * ( stop - ReleaseX ) );
}

/** @return the needle's place for a speed (the inverse of speedForWeight) */
float weightForSpeed( float v )
{
    const float stop = ReleaseX + v * v / ( 2.0f * MuBase * Gravity );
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
    shot.m_speed = std::sqrt( 2.0f * mu() * Gravity * ( target.x - ReleaseX ) );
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

// ---- The delivery: where the stone and the thrower are along the line from the hack to the skip's broom ----

constexpr float StanceX = 0.45f;     ///< the stone in front of the hack while the thrower is settled
constexpr float Settle = 0.35f;      ///< seconds settled in the hack before the backswing
constexpr float WindUp = 1.15f;      ///< ... the backswing done, the push begins
constexpr float BackSwing = 0.2f;    ///< how far the stone is drawn back
constexpr float PushTime = 0.9f;     ///< the push out of the hack (the stone speeds up)
constexpr float SlideReach = 0.55f;  ///< in the slide the stone runs this far in front of the sliding foot
constexpr float TurnAngle = 60.0f * DegToRad;   ///< the handle at ten (in-turn) or two o'clock (out-turn) at first

/**
 * @brief The handle's angle of a stone on the line of delivery: its grip towards the thrower, turned by what is still
 *        to come of the turn (an in-turn starts at ten o'clock and is turned clockwise to twelve, an out-turn from
 *        two the other way).
 * @param[in] dir   the line of delivery
 * @param[in] spin  +1 clockwise (in-turn), -1 counter-clockwise
 * @param[in] left  the share of the turn still to come 0..1
 * @return the angle for StoneS::m_turn
 */
float handleAngle( Vector2 dir, float spin, float left )
{
    return std::atan2( dir.y, -dir.x ) + spin * TurnAngle * left;
}

/**
 * @param[in] hall  a hall (or null)
 * @param[in] p     a camera position
 * @return the position kept under the hall's roof and inside its walls (an open-air rink: unchanged)
 */
Vector3 insideHall( const IceHall *hall, Vector3 p )
{
    if ( !hall || !hall->indoor() ) return p;
    const HallStatsS &st = hall->stats();
    const Vector2     mid = hall->spec().m_rink.m_centre;
    p.y = std::min( p.y, std::max( st.m_height - 0.8f, 2.0f ) );
    p.x = clampf( p.x, mid.x - st.m_halfX + 0.8f, mid.x + st.m_halfX - 0.8f );
    p.z = clampf( p.z, mid.y - st.m_halfZ + 0.8f, mid.y + st.m_halfZ - 0.8f );
    return p;
}

/**
 * @brief The weight a tap on the needle gives: within the perfect window of the mark it is the mark's weight exactly, beyond
 *        it only what exceeds the window counts.
 * @param[in] needle  where the needle stood (0..1)
 * @param[in] mark    the shot's weight
 * @param[in] reach   the perfect window in needle units
 * @return the weight
 */
float magnetWeight( float needle, float mark, float reach )
{
    const float slip = needle - mark;
    return clampf( std::fabs( slip ) <= reach ? mark : needle - ( slip > 0.0f ? reach : -reach ), 0.0f, 1.0f );
}

/** @brief The period of the weight needle's run up the scale per level (s). */
constexpr float NeedlePeriod[3] = { 2.2f, 1.6f, 1.15f };

}   // namespace

std::string VenueS::note() const
{
    return L( m_note, m_noteEn );
}

std::string VenueS::resortColumn() const
{
    return m_resort[0] ? coldgold::resortColumn( resortByKey( m_resort ) ) : std::string();
}

const std::vector<VenueS> &curlingVenues()
{
    constexpr int STEEL = static_cast<int>( HallKindE::MODERN_STEEL ), WOOD = static_cast<int>( HallKindE::OLD_WOOD ),
                  CLUB = static_cast<int>( HallKindE::CLUB ), OPEN = static_cast<int>( HallKindE::OPEN_AIR );
    // Never rename or reorder: the saved place is the number. The four classic lakes first, then the pool's venues.
    static const std::vector<VenueS> venues = {
        { "Bergsee", "zugefrorener See \xC2\xB7 Abendlicht", "a frozen lake \xC2\xB7 evening light", 1, 1, "bergsee" },
        { "Kurpark", "Lichterketten und Flutlicht \xC2\xB7 Nacht", "fairy lights and floodlights \xC2\xB7 night", 2, 2, "kurpark" },
        { "Gletscherblick", "Mittagssonne vor dem Gletscher", "midday sun before the glacier", 0, 3, "gletscherblick" },
        { "H\xC3\xBCttensee", "kleine Bahn am Waldrand \xC2\xB7 Schneetreiben", "a small sheet by the forest \xC2\xB7 driving snow", 3, 4, "huettensee" },
        { "Metropol-Arena", "gro\xC3\x9F" "e Stahlhalle \xC2\xB7 schnelles, gleichm\xC3\xA4\xC3\x9Figes Eis", "a big steel arena \xC2\xB7 fast, even ice",
          W_DAY, 5, "metropol_arena", "metropol_nord", STEEL, 0.95f, 1.03f, 0.85f },
        { "Nordstadt-Dom", "Kuppelhalle mit vollen R\xC3\xA4ngen \xC2\xB7 sehr schnelles Eis", "a domed hall, packed stands \xC2\xB7 very fast ice",
          W_DAY, 6, "nordstadt_dom", "kitamachi_dome", STEEL, 0.98f, 1.05f, 0.78f },
        { "Holzhalle Val Marmotte", "alte Halle \xC2\xB7 langsames Eis, viel Drall", "an old hall \xC2\xB7 slow ice, lots of curl",
          W_DAY, 7, "holzhalle_marmotte", "val_marmotte", WOOD, 0.7f, 0.95f, 1.35f },
        { "Halle Torre Pallida", "Holzhalle unter dem Felsturm", "a timber hall under the rock tower",
          W_DAY, 8, "halle_pallida", "torre_pallida", WOOD, 0.6f, 0.97f, 1.2f },
        { "Eishalle Estany Blau", "dunkle Holzhalle \xC2\xB7 ruhiges Publikum", "a dim timber hall \xC2\xB7 a quiet crowd",
          W_DAY, 9, "halle_estany", "estany_blau", WOOD, 0.45f, 0.99f, 1.1f },
        { "Curlingclub Almrausch", "kleine Vereinshalle \xC2\xB7 ein paar Freunde sehen zu", "a small club hall \xC2\xB7 a few friends watching",
          W_DAY, 10, "club_almrausch", "almrausch", CLUB, 0.32f, 0.96f, 1.22f },
        { "Clubhaus Hemlock Inlet", "Vereinshalle an der Bucht", "a club hall by the inlet",
          W_DAY, 11, "club_hemlock", "hemlock_inlet", CLUB, 0.4f, 0.98f, 1.15f },
        { "Halle Bukov\xC3\xBD H\xC5\x99" "eben", "schlichte Vereinshalle \xC2\xB7 Eis mit viel Drall", "a plain club hall \xC2\xB7 ice with lots of curl",
          W_DAY, 12, "halle_bukovy", "bukovy_hreben", CLUB, 0.28f, 0.95f, 1.32f },
        { "Bergsee Silberjoch", "Natureis auf dem Bergsee \xC2\xB7 d\xC3\xBCnne Luft, schnelles Eis", "natural ice on a mountain lake \xC2\xB7 thin air, fast ice",
          W_DAY, 13, "bergsee_silberjoch", "silberjoch", OPEN, 0.5f, 1.06f, 0.9f },
        { "Flutlichtbahn Ytterhavn", "Flutlicht am Hafenbecken \xC2\xB7 Nacht", "floodlights by the harbour basin \xC2\xB7 night",
          W_NIGHT, 14, "flutlicht_ytterhavn", "ytterhavn", OPEN, 0.65f, 0.96f, 1.25f },
        { "Kaamos-Bahn", "Morgenlicht \xC3\xBC" "ber dem Fjell \xC2\xB7 kaltes, tr\xC3\xA4ges Eis", "morning light over the fell \xC2\xB7 cold, sluggish ice",
          W_SUNRISE, 15, "kaamos_bahn", "kaamosvaara", OPEN, 0.4f, 0.93f, 1.3f },
        { "Dorfbahn Eagle Ridge", "Schneefall \xC3\xBC" "ber dem Holzdorf", "snowfall over the log village",
          W_SNOW, 16, "dorfbahn_eagle", "eagle_ridge", OPEN, 0.55f, 0.98f, 1.15f },
    };
    return venues;
}

std::string curlingPlaceResort( int place )
{
    const std::vector<VenueS> &v = curlingVenues();
    return v[static_cast<size_t>( std::clamp( place, 0, static_cast<int>( v.size() ) - 1 ) )].resortColumn();
}

Curling::Curling( SportContextS &c )
{
    m_index = std::clamp( c.m_settings.m_venue, 0, static_cast<int>( curlingVenues().size() ) - 1 );
    m_spec = curlingVenues()[m_index];
    g_icePace = m_spec.m_pace;
    g_iceCurl = m_spec.m_curl;
    m_audio = &c.m_audio;
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_demo = c.m_launch.m_demo;
    m_endsChosen = c.m_event && c.m_quick == 2 ? 1 : std::clamp( c.m_settings.m_curlEnds, 2, 8 );   // a party evening plays one end
    m_event = c.m_event;
    m_tutorialRun = c.m_tutorial;
    if ( m_event )
    {
        // The final against a national team.
        static const char *const nations[] = { "NOR", "SUI", "CAN", "SWE", "GBR", "ITA", "JPN", "USA", "KOR", "CHN" };
        constexpr int            Nations = static_cast<int>( sizeof( nations ) / sizeof( nations[0] ) );
        Rng                      pick( static_cast<unsigned>( GetTime() * 1000.0 ) + 17u );
        const int                a = pick.below( Nations );
        m_rival = nations[a];
        m_third = nations[( a + 1 + pick.below( Nations - 1 ) ) % Nations];
    }
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    const int weather = weatherOf( c, m_spec.m_light );
    if ( m_spec.m_hall >= 0 )
    {
        // A hall or the resort's frozen lake round the sheet: the rink's middle is the sheet's.
        HallSpecS spec;
        spec.m_kind = static_cast<HallKindE>( m_spec.m_hall );
        spec.m_rinkKind = RinkKindE::CURLING;
        spec.m_rink = rinkOf( RinkKindE::CURLING );
        spec.m_rink.m_centre = { 0.5f * ( StartSheet + SheetEnd ), 0.0f };
        spec.m_name = m_spec.m_name;
        spec.m_seed = m_spec.m_seed;
        spec.m_resort = resortIndex( m_spec.m_resort );
        spec.m_boards = true;
        spec.m_iceMesh = false;
        spec.m_fill = m_spec.m_fill;
        spec.m_night = weather == W_NIGHT;
        spec.m_quality = std::clamp( c.m_settings.m_graphics, 0, 2 );
        m_hall = std::make_unique<IceHall>();
        m_hall->build( spec );
        m_hallZone = m_hall->lampZone();
        m_light = m_hall->light( m_hall->indoor() ? -1 : weather );
    }
    else
        m_light = lightPreset( weather );
    if ( m_spec.m_light == 0 && m_spec.m_hall < 0 ) m_light.m_sunDir = { 0.35f, 0.62f, -0.55f };
    m_playerBody = c.m_settings.m_female ? 1 : 0;
    m_thrower.m_body = m_playerBody;
    m_sweeper[0].m_body = 1;
    m_sweeper[1].m_body = 0;
    m_skip.m_body = 0;
    m_rivals[0].m_body = 1;
    m_rivals[1].m_body = 0;
    buildMeshes();
    buildGear();
    // The coin: a fresh toss each time (the demo's the same each time, its pictures repeatable).
    if ( !m_demo ) m_coin.reseed( static_cast<uint64_t>( GetTime() * 1000.0 ) * 2654435761u + 29u );
    newGame();
}

Curling::Curling( int difficulty, unsigned seed, int venue )
{
    m_difficulty = std::clamp( difficulty, 0, 2 );
    m_demo = true;
    g_icePace = g_iceCurl = 1.0f;
    if ( venue >= 0 )
    {
        const VenueS &v = curlingVenues()[static_cast<size_t>( std::min( venue, static_cast<int>( curlingVenues().size() ) - 1 ) )];
        g_icePace = v.m_pace;
        g_iceCurl = v.m_curl;
    }
    m_rng.reseed( seed );
    m_coin.reseed( seed * 7919u + 3u );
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

CurlingCheckS Curling::simulate( int difficulty, unsigned seed, int venue, bool game )
{
    CurlingCheckS r;
    if ( venue >= 0 )
    {
        const VenueS &v = curlingVenues()[static_cast<size_t>( std::min( venue, static_cast<int>( curlingVenues().size() ) - 1 ) )];
        g_icePace = v.m_pace;
        g_iceCurl = v.m_curl;
    }
    else
        g_icePace = g_iceCurl = 1.0f;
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

    if ( !game ) return r;

    // A whole game, the computer against itself: every stone planned, thrown, swept and counted as in the demo.
    Curling                         g( difficulty, seed, venue );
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

CurlingHumanS Curling::simulateHuman( int difficulty, int games, bool idle, int venue )
{
    CurlingHumanS out;
    const float   slip[3] = { 0.0f, 0.0008f, 0.0016f };
    for ( int game = 0; game < games; ++game )
    {
        Curling g( difficulty, 701u + static_cast<unsigned>( game ) * 13u, venue );
        Rng     human( 31u + static_cast<unsigned>( game ) * 7u );
        g.m_simHuman = true;
        out.m_firstHammer += g.m_hammer == 0 ? 1 : 0;   // the coin's (newGame())
        g.beginThrow();   // the first stone's plan was made for the computer: make it again as a human's
        for ( int guard = 0; guard < 10 * 8 + 8; ++guard )
        {
            const bool mine = g.throwing() == 0;
            if ( mine )
            {
                if ( idle )
                {
                    // He taps at once: the needle is still at the bottom of the scale and the stone dies short.
                    ShotS shot = g.m_plan;
                    shot.m_speed = speedForWeight( 0.0f );
                    g.m_planDraw = false;
                    g.beginDelivery( shot );
                }
                else
                {
                    g.offerShots();
                    // The tap: up to 0.15 s early or late (mostly a little), the needle running up its scale.
                    const float err = clampf( human.normal() * 0.07f, -0.15f, 0.15f );
                    const float reach = cueWindow( difficulty ).m_perfect / NeedlePeriod[difficulty];
                    const float mark = clampf( weightForSpeed( g.m_plan.m_speed ), 0.0f, 1.0f );
                    ShotS       shot = g.m_shot;
                    shot.m_broom = g.m_plan.m_broom;
                    shot.m_spin = g.m_plan.m_spin;
                    shot.m_speed = speedForWeight( magnetWeight( mark - err / NeedlePeriod[difficulty], mark, reach ) );
                    g.beginDelivery( shot );
                }
            }
            else
                g.beginDelivery( g.m_plan );
            g.release();
            if ( mine ) g.m_stones[g.m_current].m_vel = Vector2Rotate( g.m_stones[g.m_current].m_vel, human.normal() * slip[difficulty] );
            // The brooms: the computer's by its own rule; the human's follow the skip's call after a reaction time.
            float aiTimer = 0.0f, callTimer = 0.0f;
            bool  want = false, sweeping = false;
            float delay = difficulty == 0 ? 0.1f : human.range( 0.25f, 0.45f );
            for ( int k = 0; k < 120 * 70; ++k )
            {
                aiTimer -= SimStep;
                if ( aiTimer <= 0.0f )
                {
                    aiTimer = 0.1f;
                    const bool now = moving( g.m_stones[g.m_current] ) && g.cpuSweeps();
                    if ( mine )
                    {
                        if ( now != want )
                        {
                            want = now;
                            callTimer = 0.0f;
                            delay = difficulty == 0 ? 0.1f : human.range( 0.25f, 0.45f );
                        }
                    }
                    else
                        sweeping = now;
                }
                if ( mine )
                {
                    callTimer += SimStep;
                    if ( !idle && callTimer >= delay ) sweeping = want;
                }
                stepStones( g.m_stones, SimStep, sweeping ? g.m_current : -1, nullptr );
                bool any = false;
                for ( const StoneS &s : g.m_stones ) any = any || moving( s );
                if ( !any ) break;
            }
            for ( StoneS &s : g.m_stones ) s.m_vel = { 0.0f, 0.0f };
            g.applyRules();
            const int hammer = g.m_hammer;
            g.nextStone();
            if ( g.m_phase == PhaseE::END )
            {
                // The last stone of the next end: the team that did not score; after a blank end the same team.
                ++out.m_ends;
                out.m_humanHammer += hammer == 0 ? 1 : 0;
                out.m_hammerWrong += g.m_hammer != ( g.m_lastScorer >= 0 ? 1 - g.m_lastScorer : hammer ) ? 1 : 0;
            }
            if ( g.m_phase == PhaseE::END && g.advanceEnd() ) break;
        }
        ++out.m_games;
        out.m_wins += g.m_score[0] > g.m_score[1] ? 1 : 0;
        out.m_ties += g.m_score[0] == g.m_score[1] ? 1 : 0;
        out.m_points += static_cast<float>( g.m_score[0] );
        out.m_against += static_cast<float>( g.m_score[1] );
    }
    if ( games > 0 )
    {
        out.m_points /= static_cast<float>( games );
        out.m_against /= static_cast<float>( games );
    }
    return out;
}

int Curling::coinTosses( int players, int games )
{
    Curling g( 1, 77u );
    g.m_players = std::clamp( players, 1, 2 );
    int first = 0;
    for ( int k = 0; k < games; ++k )
    {
        g.newGame();
        first += g.m_hammer == 0 ? 1 : 0;
    }
    return first;
}

Curling::~Curling()
{
    for ( Mesh *m :
          { &m_sheet, &m_iceRest, &m_ground, &m_props, &m_trees, &m_lamps, &m_stone, &m_handle, &m_broom, &m_pad,
                  &m_signs } )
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

    const bool classic = m_spec.m_hall < 0;
    if ( !classic )
    {
        buildHallVenue();
        return;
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
        // The mountains painted beyond them: their foot at their rim, seen from the lake.
        m_panoramaY = panoramaGround( { lakeAt.x, 3.0f, lakeAt.y }, extent - 20.0f,
                                      [&]( float x, float z )
                                      {
                                          const bool in =
                                              std::fabs( x - lakeAt.x ) < extent && std::fabs( z - lakeAt.y ) < extent;
                                          return in ? groundAt( x, z ) : -1e6f;
                                      } );
    }

    MeshBuilder             props, lamps, trees;
    std::vector<SpectatorS> crowd;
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
    for ( int row = 0; row < 5; ++row )
    {
        const float z = 4.7f + row * 0.9f, top = 0.35f + row * 0.42f;
        props.box( { 22.0f, 0.5f * ( top - 0.05f ), z }, { 15.0f, 0, 0 }, { 0, 0.5f * ( top + 0.05f ), 0 }, { 0, 0, 0.45f },
                   row % 2 ? wood : mixColor( wood, darkWood, 0.3f ) );
        if ( row > 0 )
            for ( float x = 7.6f; x < 36.5f; x += 0.72f )
                if ( rng.uniform() < 0.85f )
                    addSpectator( crowd, { x + rng.range( -0.1f, 0.1f ), top, z + rng.range( -0.1f, 0.1f ) }, { x, top, 0.0f }, rng );
    }
    // The front: the event's and the sponsors' long banners in turn.
    MeshBuilder      signs;
    static const int Fronts[] = { B_EVENT, B_WATER, B_RADIO, B_SKIS, B_TIMING };
    for ( int k = 0; k < 10; ++k )
        addSign( signs, { 7.0f + k * 3.0f, 0.05f, 4.23f }, { 10.0f + k * 3.0f, 0.05f, 4.23f }, { 0.0f, 0.36f, 0.0f },
                 signCell( SignE::BANNER, Fronts[( k + m_index ) % 5] ) );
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
        // The two slopes mirror each other: each wound to face up and out, its underside (seen from the sheet, under
        // the eaves) a dark board facing down; the gables face out at both ends.
        for ( float s : { -1.0f, 1.0f } )
        {
            const Vector3 e0 = at + Vector3{ 4.8f * s, 4.3f, -7.6f }, r0 = at + Vector3{ 0.0f, 6.6f, -7.6f };
            const Vector3 r1 = at + Vector3{ 0.0f, 6.6f, 7.6f }, e1 = at + Vector3{ 4.8f * s, 4.3f, 7.6f };
            const Vector3 out = { 2.3f * s, 4.8f, 0.0f };
            props.quadFacing( e0, r0, r1, e1, out, roof );
            props.quadFacing( e0, r0, r1, e1, out * -1.0f, darkWood );
        }
        props.triangle( at + Vector3{ -4.0f, 4.45f, -7.0f }, at + Vector3{ 0.0f, 6.4f, -7.0f }, at + Vector3{ 4.0f, 4.45f, -7.0f }, wood );
        props.triangle( at + Vector3{ 4.0f, 4.45f, 7.0f }, at + Vector3{ 0.0f, 6.4f, 7.0f }, at + Vector3{ -4.0f, 4.45f, 7.0f }, wood );
        props.box( at + Vector3{ -4.02f, 1.1f, 0 }, { 0.03f, 0, 0 }, { 0, 1.1f, 0 }, { 0, 0, 0.6f }, darkWood );
        // The tea maker's board over its door.
        addSign( signs, at + Vector3{ -4.04f, 3.3f, 1.4f }, at + Vector3{ -4.04f, 3.3f, -1.4f }, { 0.0f, 0.7f, 0.0f },
                 signCell( SignE::SPONSOR, 10 ) );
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
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_trees = trees.build();
    m_fans.build( fanSpots, 41 + m_spec.m_seed, fanLook, crowd );
    m_zone = { -8.0f, 50.0f, 5.5f };

}

void Curling::buildHallVenue()
{
    // The sheet lies in the middle of the rink; the building (or the lake) is the IceHall's. What is left here: the rest
    // of the rink's ice round the sheet (its uv far off the sheet's markings, so none are painted on it), the hacks and
    // the wooden bumpers along the sheet.
    const RinkS   rk = m_hall->spec().m_rink;
    const float   x0 = rk.m_centre.x - rk.m_halfX, x1 = rk.m_centre.x + rk.m_halfX, z0 = -rk.m_halfZ, z1 = rk.m_halfZ;
    const Color   iceColor = { 240, 246, 253, 255 };
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    {
        MeshBuilder rest;
        auto        patch = [&]( float xa, float xb, float za, float zb )
        {
            const int nx = std::max( 1, static_cast<int>( ( xb - xa ) / 4.0f ) ), nz = std::max( 1, static_cast<int>( ( zb - za ) / 4.0f ) );
            for ( int i = 0; i < nx; ++i )
                for ( int k = 0; k < nz; ++k )
                {
                    const float   a0 = xa + ( xb - xa ) * i / nx, a1 = xa + ( xb - xa ) * ( i + 1 ) / nx;
                    const float   b0 = za + ( zb - za ) * k / nz, b1 = za + ( zb - za ) * ( k + 1 ) / nz;
                    const Vector2 q[4] = { { a0, b0 }, { a1, b0 }, { a1, b1 }, { a0, b1 } };
                    for ( int o : { 0, 2, 1, 0, 3, 2 } ) rest.vertex( onSheet( q[o] ), up, iceColor, { q[o].x + 200.0f, q[o].y + 200.0f } );
                }
        };
        patch( x0, x1, z0, -Half );
        patch( x0, x1, Half, z1 );
        patch( x0, StartSheet, -Half, Half );
        patch( SheetEnd, x1, -Half, Half );
        m_iceRest = rest.build();
    }
    MeshBuilder     props;
    const Color     wood = { 158, 110, 70, 255 };
    for ( float x : { 0.0f, FarHack } )
        for ( float side : { -1.0f, 1.0f } )
            props.box( onSheet( { x, side * 0.08f }, 0.02f ), { 0.1f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.06f }, { 30, 30, 34, 255 } );
    for ( float side : { -1.0f, 1.0f } )
        props.box( onSheet( { 0.5f * ( StartSheet + SheetEnd ), side * ( Half + 0.05f ) }, 0.08f ),
                   { 0.5f * ( SheetEnd - StartSheet ), 0, 0 }, { 0, 0.08f, 0 }, { 0, 0, 0.05f }, wood );
    for ( float x : { StartSheet - 0.05f, SheetEnd + 0.05f } )
        props.box( onSheet( { x, 0.0f }, 0.1f ), { 0.05f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, Half + 0.1f }, wood );
    m_props = props.build();
}

void Curling::buildGear()
{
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
    // A broom in two parts, the pad flat on its swivel whatever the handle's angle: the pad (its sole on the
    // origin, the long side along x) and the handle (along +y from the pad's top).
    {
        MeshBuilder pad;
        pad.box( { 0.0f, 0.03f, 0.0f }, { 0.11f, 0, 0 }, { 0, 0.016f, 0 }, { 0, 0, 0.042f }, { 235, 235, 240, 255 } );
        pad.box( { 0.0f, 0.007f, 0.0f }, { 0.108f, 0, 0 }, { 0, 0.007f, 0 }, { 0, 0, 0.040f }, { 40, 40, 46, 255 } );
        pad.box( { 0.0f, 0.05f, 0.0f }, { 0.03f, 0, 0 }, { 0, 0.008f, 0 }, { 0, 0, 0.02f }, { 60, 60, 66, 255 } );
        m_pad = pad.build();
        MeshBuilder broom;
        broom.tube( { 0.0f, 0.0f, 0.0f }, { 0.0f, curler::HandleLength - 0.04f, 0.0f }, 0.014f, 6,
                    { 225, 225, 230, 255 } );
        m_broom = broom.build();
    }
}

void Curling::newGame()
{
    m_score[0] = m_score[1] = 0;
    for ( auto &e : m_endPoints ) e[0] = e[1] = 0;
    m_end = 0;
    m_ends = m_endsChosen;
    // A coin toss gives the last stone of the first end (the hammer, worth a point or two), as at a real game; after that
    // it goes to the team that did not score (countEnd()). "Erste Schritte": the player throws first.
    m_hammer = m_tutorialRun ? 1 : m_coin.below( 2 );
    m_tossTime = 0.0f;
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
        return L( "Der Skip schl\xC3\xA4gt Sch\xC3\xBCsse vor: links/rechts w\xC3\xA4hlt, dann ", "The skip suggests shots: left/right chooses, then " ) + act;
    case PhaseE::WEIGHT:
        if ( cpu ) return "";
        return act + L( ", wenn sich der Ring um die Taste schlie\xC3\x9Ft (Nadel auf der Marke)", " as the ring closes (needle on the mark)" );
    case PhaseE::TRAVEL:
        if ( cpu ) return "";
        return act + L( " halten, solange der Skip \"Wischen!\" ruft", " held while the skip calls \"Sweep!\"" );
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
    if ( team == 0 ) return Race::humanName( 0, 1 );
    return m_event ? L( "Team ", "Team " ) + m_rival : L( "Computer", "Computer" );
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
    m_options.clear();
    m_cueVerdict = CueVerdictE::NONE;
    const int team = throwing();
    m_thrower.m_body = team == 0 ? m_playerBody : ( m_thrown / 2 ) % 2;
    m_dir = { 1.0f, 0.0f };
    m_along = m_dir;
    m_deliverT = 0.0f;
    m_deliverU = StanceX;
    m_deliverSpeed = 0.0f;
    m_slideU = 0.0f;
    m_riseT = 0.0f;
    m_throwerSpeed = 0.0f;
    m_peeled = false;
    m_offFor = 0.0f;
    m_sweepHeld = 0.0f;
    m_calledSweep = false;
    m_wantSweep = false;
    m_sinceCall = 0.0f;
    m_call = CallE::NONE;
    m_callShown = 0.0f;
    m_verdict = 0;
    m_swing = 0.0f;
    m_judgeBefore = judge( m_stones, team, m_thrown == 7 );
    // A new stone: the team gets ready, the sweepers by the near hog line, the skip in the house, the other team's
    // skip and vice behind it.
    for ( int k = 0; k < 2; ++k )
    {
        CurlerS &cu = m_sweeper[k];
        cu.m_pos = onSheet( { NearHog + 0.4f + 0.8f * k, k == 0 ? -1.0f : 1.0f } );
        cu.m_yaw = curler::facing( { -1.0f, k == 0 ? 0.35f : -0.35f } );
    }
    m_skip.m_pos = onSheet( { Tee + 0.5f, 0.0f } );
    m_skip.m_yaw = curler::facing( { -1.0f, 0.0f } );
    m_rivals[0].m_pos = onSheet( { BackLine + 0.7f, -0.8f } );
    m_rivals[1].m_pos = onSheet( { BackLine + 0.95f, 0.8f } );
    for ( CurlerS *cu : { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip, &m_rivals[0], &m_rivals[1] } )
    {
        cu->m_vel = { 0.0f, 0.0f };
        cu->m_placed = false;
        cu->m_effort = 0.0f;
        cu->m_react = 0.0f;
    }
    for ( CurlerS &cu : m_rivals ) cu.m_yaw = curler::facing( { -1.0f, 0.0f } );
    if ( computerThrows() )
    {
        if ( !( m_simHuman && team == 0 ) ) planShot();
        m_shot.m_spin = m_plan.m_spin;
    }
    else
    {
        // The skip's suggestions for the player's stone: the best first, the broom already there.
        offerShots();
        m_shot.m_broom = m_plan.m_broom;
        m_shot.m_speed = m_plan.m_speed;
    }
    m_dir = aimDir( m_shot.m_broom );
}

std::vector<Curling::CandidateS> Curling::rankShots( int team, int level, bool last ) const
{
    const float sigmaBroom[3] = { 0.13f, 0.08f, 0.045f }, sigmaSpeed[3] = { 0.020f, 0.012f, 0.007f };
    std::vector<CandidateS> cands;
    for ( float spin : { 1.0f, -1.0f } )
    {
        for ( Vector2 t : { Vector2{ Tee, 0.0f }, Vector2{ Tee - 0.45f, 0.35f }, Vector2{ Tee - 0.45f, -0.35f },
                            Vector2{ Tee + 0.45f, 0.4f }, Vector2{ Tee + 0.45f, -0.4f } } )
            cands.push_back( { solveDraw( t, spin ), t, true, OptionKindE::HOUSE, 0.0f } );
        if ( !last && m_thrown < 6 )
            for ( Vector2 t : { Vector2{ Tee - 3.3f, 0.0f }, Vector2{ Tee - 3.1f, 0.55f }, Vector2{ Tee - 3.1f, -0.55f } } )
                cands.push_back( { solveDraw( t, spin ), t, true, OptionKindE::GUARD, 0.0f } );
        for ( const StoneS &s : m_stones )
            if ( s.m_inPlay && s.m_team != team && s.m_pos.x > FarHog - 0.5f )
                cands.push_back( { solveHit( s.m_pos, spin, 3.0f ), s.m_pos, false, OptionKindE::TAKEOUT, 0.0f } );
    }
    for ( CandidateS &cand : cands )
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
        cand.m_value = total / 3.0f + ( cand.m_draw ? 0.02f : 0.0f );
    }
    std::stable_sort( cands.begin(), cands.end(), []( const CandidateS &a, const CandidateS &b ) { return a.m_value > b.m_value; } );
    return cands;
}

void Curling::planShot()
{
    const int   team = throwing();
    const bool  last = m_thrown == 7;
    const int   level = m_demo && team == 0 ? 2 : m_difficulty;
    const float sigmaBroom[3] = { 0.13f, 0.08f, 0.045f }, sigmaSpeed[3] = { 0.020f, 0.012f, 0.007f };
    const CandidateS best = rankShots( team, level, last ).front();
    m_plan = best.m_shot;
    m_planTarget = best.m_target;
    m_planDraw = best.m_draw;
    // The execution is not perfect; a draw goes a little light, so the sweepers can carry it.
    m_plan.m_broom += m_rng.normal() * sigmaBroom[level];
    m_plan.m_speed *= 1.0f + m_rng.normal() * sigmaSpeed[level] - ( m_planDraw ? 0.012f : 0.0f );
}

void Curling::offerShots()
{
    // The skip's suggestions: the best of each kind (a draw to the house, a guard, a takeout), the best of all first. A
    // player who does not want to think takes the first; the broom walks to each as it is chosen.
    const int   team = throwing();
    const bool  last = m_thrown == 7;
    const std::vector<CandidateS> ranked = rankShots( team, 1, last );
    m_options.clear();
    m_option = 0;
    auto has = [&]( const CandidateS &c )
    {
        for ( const CandidateS &o : m_options )
            if ( o.m_kind == c.m_kind && Vector2Distance( o.m_target, c.m_target ) < 0.3f ) return true;
        return false;
    };
    m_options.push_back( ranked.front() );
    const int most = m_difficulty == 2 ? 6 : 4;
    for ( OptionKindE kind : { OptionKindE::HOUSE, OptionKindE::GUARD, OptionKindE::TAKEOUT, OptionKindE::HOUSE, OptionKindE::HOUSE } )
    {
        if ( static_cast<int>( m_options.size() ) >= most ) break;
        for ( const CandidateS &c : ranked )
            if ( c.m_kind == kind && !has( c ) && ( kind != OptionKindE::HOUSE || c.m_value > ranked.front().m_value - 1.0f ) )
            {
                m_options.push_back( c );
                break;
            }
    }
    applyOption();
}

void Curling::applyOption()
{
    const CandidateS &o = m_options[static_cast<size_t>( m_option )];
    m_planTarget = o.m_target;
    m_planDraw = o.m_draw;
    m_plan = o.m_shot;
    m_shot.m_spin = o.m_shot.m_spin;
}

void Curling::beginDelivery( const ShotS &shot )
{
    m_shot = shot;
    if ( !computerThrows() ) m_playerShot = shot;
    m_dir = aimDir( shot.m_broom );
    StoneS s;
    s.m_pos = stanceStone();
    s.m_team = throwing();
    s.m_spin = shot.m_spin;
    s.m_turn = handleAngle( m_dir, s.m_spin, 1.0f );
    m_stones.push_back( s );
    m_current = static_cast<int>( m_stones.size() ) - 1;
    // The push out of the hack, then the slide: fast enough to leave the hand at the shot's speed.
    const float a = mu() * Gravity;
    float       v = shot.m_speed;
    for ( int it = 0; it < 3; ++it )
        v = std::sqrt( shot.m_speed * shot.m_speed +
                       2.0f * a * std::max( ReleaseX - StanceX - 0.5f * PushTime * v, 0.0f ) );
    m_vStart = v;
    m_deliverSpeed = 0.0f;
    m_deliverT = 0.0f;
    m_deliverU = StanceX;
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
    m_outAtRelease = 0;
    for ( const StoneS &o : m_stones ) m_outAtRelease += !o.m_inPlay;
    commentary().go( GoE::QUIET );   // the loudspeakers' music only between the ends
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
    // The announcer: the end and its points; the commentator: a steal (scored without the last stone).
    commentary().end( m_end + 1, false, n );
    if ( n > 0 && team != m_hammer ) commentary().react( ReactE::CU_STEAL, 0.8f );
    commentary().between( true );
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
    m_tossTime += dt;
    m_phaseTime += dt;
    m_callShown = std::max( 0.0f, m_callShown - dt );
    m_cueAge += dt;
    if ( m_tutPending )
    {
        tutorialEvent( c, m_tutPending );
        m_tutPending = nullptr;
    }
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
            // The skip walks the broom to the computer's aim; the thrower lines up with it.
            m_shot.m_broom = approach( m_shot.m_broom, m_plan.m_broom, 3.0f, dt );
            m_dir = aimDir( m_shot.m_broom );
            if ( m_phaseTime > ( m_demo ? 0.8f : 1.4f ) )
            {
                m_phase = PhaseE::WEIGHT;
                m_phaseTime = 0.0f;
            }
            break;
        }
        // The skip's suggestions: left and right choose between them (a draw into the house, a guard, a takeout), the
        // broom walks to the one chosen; up or down turns the other way; the action takes it.
        if ( m_options.empty() ) offerShots();
        if ( in.m_left || in.m_right )
        {
            const int n = static_cast<int>( m_options.size() );
            m_option = ( m_option + ( in.m_right ? 1 : n - 1 ) ) % n;
            applyOption();
            tutorialEvent( c, "pick" );
        }
        if ( in.m_up || in.m_down )
        {
            CandidateS &o = m_options[static_cast<size_t>( m_option )];
            const float spin = -o.m_shot.m_spin;
            o.m_shot = o.m_draw ? solveDraw( o.m_target, spin ) : solveHit( o.m_target, spin, 3.0f );
            applyOption();
        }
        m_shot.m_broom = approach( m_shot.m_broom, m_plan.m_broom, 6.0f, dt );
        m_shot.m_speed = m_plan.m_speed;
        m_dir = aimDir( m_shot.m_broom );
        if ( press && m_phaseTime > 0.15f )
        {
            tutorialEvent( c, "pick" );
            m_phase = PhaseE::WEIGHT;
            m_phaseTime = 0.0f;
            m_needle = 0.0f;
            m_needleDir = 1.0f;
            m_cueVerdict = CueVerdictE::NONE;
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
            // The needle runs up the scale and back; a ring closes round the button as it reaches the mark of the shot
            // chosen. A press within the perfect window is the mark's weight exactly, beyond it the slip counts.
            const float *period = NeedlePeriod;
            const float mark = clampf( weightForSpeed( m_plan.m_speed ), 0.0f, 1.0f );
            m_needle += m_needleDir * dt / period[m_difficulty];
            if ( m_needle > 1.0f || m_needle < 0.0f )
            {
                m_needle = clampf( m_needle, 0.0f, 1.0f );
                m_needleDir = -m_needleDir;
                ++m_needlePasses;
            }
            if ( press && m_phaseTime > 0.12f )
            {
                const CueWindowS win = cueWindow( m_difficulty );
                const float      slip = m_needle - mark, reach = win.m_perfect / period[m_difficulty];
                const float      until = -slip * m_needleDir * period[m_difficulty];
                m_cueVerdict = cueJudge( until, win );
                m_cueAge = 0.0f;
                if ( m_cueVerdict == CueVerdictE::PERFECT && !m_demo ) rumble( 0.0f, 0.3f, 0.08f );
                ShotS            shot = m_shot;
                shot.m_speed = speedForWeight( magnetWeight( m_needle, mark, reach ) );
                beginDelivery( shot );
            }
        }
        break;
    case PhaseE::DELIVER:
    {
        scale = cpu ? ( m_demo ? 1.3f : 1.25f ) : 1.0f;
        const float step = dt * scale;
        m_deliverT += step;
        if ( m_deliverT < WindUp )
        {
            // Settled in the hack; the stone drawn back in a small backswing while the hips rise, and forward again.
            const float k = clampf( ( m_deliverT - Settle ) / ( WindUp - Settle ), 0.0f, 1.0f );
            m_deliverU = StanceX - BackSwing * std::sin( Pi * k ) * std::sin( Pi * k );
            m_deliverSpeed = 0.0f;
        }
        else
        {
            // The push out of the hack, then the long slide.
            const float push = m_deliverT - WindUp;
            m_deliverSpeed = push < PushTime ? m_vStart * push / PushTime
                                             : std::max( m_deliverSpeed - mu() * Gravity * step, 0.3f );
            m_deliverU += m_deliverSpeed * step;
        }
        StoneS &s = m_stones[m_current];
        s.m_pos = onLine( m_deliverU );
        // The hand turns the handle to twelve o'clock in the last metre before it lets go.
        s.m_turn = handleAngle( m_dir, s.m_spin, 1.0f - smooth01( ( s.m_pos.x - ( ReleaseX - 1.3f ) ) / 1.3f ) );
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
        scale = m_demo || cpu ? ( in.m_hold ? 7.0f : 2.2f ) : 1.6f;
        const bool before = m_sweeping;
        // Sweeping: the player holds the button; the computer sweeps a draw that would stop short.
        if ( !moving( mine ) )
            m_sweeping = false;
        else if ( !cpu )
        {
            // The skip calls "Sweep!" while a draw would stop short of its spot and "Off!" when it will do. Holding the
            // button sweeps; on the beginner's level the sweepers do it by themselves at the skip's call.
            m_aiTimer -= dt * scale;
            if ( m_aiTimer <= 0.0f )
            {
                m_aiTimer = 0.1f;
                const bool want = cpuSweeps();
                if ( want != m_wantSweep )
                {
                    m_wantSweep = want;
                    shout( want ? CallE::SWEEP : CallE::OFF );
                }
            }
            m_sweeping = in.m_hold || ( m_wantSweep && assist( c, AssistE::SECOND ) );
            if ( m_sweeping && !before ) commentary().react( ReactE::CU_SWEEP, 0.25f );
        }
        else
        {
            m_aiTimer -= dt * scale;
            if ( m_aiTimer <= 0.0f )
            {
                m_aiTimer = 0.15f;
                m_sweeping = cpuSweeps();
            }
        }
        m_sweepHeld = m_sweeping == before ? m_sweepHeld + dt * scale : 0.0f;
        m_sinceCall += dt * scale;
        m_offFor = m_sweeping || mine.m_pos.x < Tee - House - 0.3f ? 0.0f : m_offFor + dt * scale;
        if ( moving( mine ) && cpu ) callSweeping();
        m_accum += dt * scale;
        int guard = 0;
        while ( m_accum >= SimStep && guard++ < 400 )
        {
            stepStones( m_stones, SimStep, m_sweeping ? m_current : -1, &hits );
            m_accum -= SimStep;
        }
        // The thrower slides on after letting go.
        m_throwerSpeed = std::max( 0.0f, m_throwerSpeed - 1.3f * dt * scale );
        m_slideU += m_throwerSpeed * dt * scale;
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
            // The teams see what it was worth: the skip shouts, the sweepers meet for a high five.
            m_verdict = judgeShot( m_swing );
            TraceLog( LOG_INFO, "CURLING: at %.1f s the shot is %s (%+.2f)", m_clock,
                      m_verdict > 0 ? "good" : m_verdict < 0 ? "poor" : "so-so", m_swing );
            if ( m_verdict != 0 ) shout( m_verdict > 0 ? CallE::GOOD : CallE::BAD );
            // The commentator on the stone (the player's own more often than the rival's): a double, a takeout, on
            // the button, in the house, a guard, too light or too heavy, or just a good one.
            {
                const StoneS &st = m_stones[m_current];
                int           out = 0;
                for ( const StoneS &o : m_stones ) out += !o.m_inPlay;
                const int   taken = out - m_outAtRelease - ( st.m_inPlay ? 0 : 1 );
                const float d = Vector2Distance( st.m_pos, { Tee, 0.0f } ), chance = st.m_team == 0 ? 0.7f : 0.35f;
                if ( taken >= 2 )
                    commentary().react( ReactE::CU_DOUBLE, chance + 0.2f );
                else if ( taken == 1 && m_verdict >= 0 )
                    commentary().react( ReactE::CU_TAKEOUT, chance );
                else if ( st.m_inPlay && d < 0.35f )
                    commentary().react( ReactE::CU_BUTTON, chance );
                else if ( st.m_inPlay && d - StoneR <= House && m_verdict > 0 )
                    commentary().react( ReactE::CU_HOUSE, chance * 0.7f );
                else if ( st.m_inPlay && st.m_pos.x > FarHog && st.m_pos.x < Tee - House && m_verdict > 0 )
                    commentary().react( ReactE::CU_GUARD, chance * 0.6f );
                else if ( !st.m_inPlay && !st.m_touched )
                    commentary().react( st.m_pos.x < Tee ? ReactE::CU_LIGHT : ReactE::CU_HEAVY, chance * 0.6f );
                else if ( m_verdict > 0 )
                    commentary().react( ReactE::CU_GOOD, chance * 0.5f );
            }
            for ( CurlerS *cu : { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip, &m_rivals[0], &m_rivals[1] } )
                cu->m_react = 0.0f;
            // In front of the house, clear of the stones in it.
            m_meet = { std::min( 0.5f * ( m_sweeper[0].m_pos.x + m_sweeper[1].m_pos.x ), Tee - House - 0.55f ),
                       clampf( 0.5f * ( m_sweeper[0].m_pos.z + m_sweeper[1].m_pos.z ), -0.8f, 0.8f ) };
        }
        break;
    }
    case PhaseE::SETTLE:
        // Long enough to see the teams' reactions.
        if ( m_phaseTime > ( m_demo || cpu ? 2.5f : 2.9f ) || ( press && m_phaseTime > 0.4f ) ) nextStone();
        break;
    case PhaseE::END:
        if ( m_phaseTime > ( m_demo ? 2.5f : 5.0f ) || ( press && m_phaseTime > 1.0f ) )
        {
            if ( !advanceEnd() )
            {
                if ( m_end + 1 == m_ends ) commentary().react( ReactE::CU_LASTEND, 0.8f );
            }
            else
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
        if ( m_demo && m_phaseTime > 7.2f )
        {
            // The demo goes on by itself: a new game, or in a series (the games, a party evening) on to its standings.
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newGame();
        }
        break;
    }

    // "Erste Schritte": the moments of a player's throw, told a frame after they happened (a step that has just appeared
    // does not take the event of the same frame).
    if ( m_phase != m_tutPhase )
    {
        m_tutPhase = m_phase;
        if ( !cpu || m_phase == PhaseE::SETTLE )
            switch ( m_phase )
            {
            case PhaseE::AIM: m_tutPending = "aim"; break;
            case PhaseE::WEIGHT: m_tutPending = "weight"; break;
            case PhaseE::DELIVER: m_tutPending = "deliver"; break;
            case PhaseE::TRAVEL: m_tutPending = "travel"; break;
            case PhaseE::SETTLE: m_tutPending = "settle"; break;
            default: break;
            }
    }

    // The help on the easy level: the path a draw would take, while aiming.
    m_path.clear();
    if ( !cpu && m_difficulty == 0 && ( m_phase == PhaseE::AIM || m_phase == PhaseE::WEIGHT ) )
    {
        ShotS shot = m_shot;
        shot.m_speed = m_phase == PhaseE::WEIGHT ? speedForWeight( m_needle ) : speedForWeight( weightForSpeed( std::sqrt( 2.0f * mu() * Gravity * ( Tee - ReleaseX ) ) ) );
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
        if ( !m_demo ) rumble( 0.15f + 0.6f * clampf( strongest / 2.5f, 0.0f, 1.0f ), 0.5f, 0.25f );
        if ( strongest > 1.2f ) m_cheer = std::max( m_cheer, 0.8f );
    }
    m_cheer = std::max( 0.0f, m_cheer - 0.3f * dt );
    c.m_audio.setCrowd( 0.3f, m_cheer );
    c.m_audio.setWind( 0.0f, 0.0f );
    c.m_audio.setSkis( 0.0f, 1.0f );

    updateCurlers( c.m_figure, dt * ( m_phase == PhaseE::TRAVEL || m_phase == PhaseE::DELIVER ? scale : 1.0f ), dt );
    updateCamera( dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    if ( m_hall ) m_hall->update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.1f }, dt );
}

Vector2 Curling::onLine( float u ) const
{
    return Vector2{ StartX, 0.0f } + m_dir * ( u - StartX );
}

Vector2 Curling::stanceStone() const
{
    return onLine( StanceX );
}

Vector2 Curling::clearOfStones( Vector2 spot, float room ) const
{
    for ( int pass = 0; pass < 3; ++pass )
        for ( const StoneS &s : m_stones )
        {
            if ( !s.m_inPlay ) continue;
            const Vector2 d = spot - s.m_pos;
            const float   dist = Vector2Length( d ), need = room + StoneR;
            if ( dist < need ) spot = s.m_pos + ( dist > 1e-3f ? d / dist : Vector2{ 1.0f, 0.0f } ) * need;
        }
    return spot;
}

void Curling::shout( CallE call )
{
    m_call = call;
    m_callShown = 1.2f;
    m_sinceCall = 0.0f;
    if ( call == CallE::SWEEP || call == CallE::HARD ) m_calledSweep = true;
    if ( call == CallE::OFF ) m_calledSweep = false;
}

void Curling::callSweeping()
{
    // A change has to hold a moment before the skip shouts it (the computer's brooms may flicker on and off).
    if ( m_sweepHeld < 0.25f ) return;
    if ( m_sweeping && !m_calledSweep )
        shout( CallE::SWEEP );
    else if ( !m_sweeping && m_calledSweep )
        shout( CallE::OFF );
    else if ( m_sweeping && m_sinceCall > 2.4f )
        shout( CallE::HARD );
}

int Curling::judgeShot( float &gain ) const
{
    gain = 0.0f;
    if ( m_current < 0 ) return 0;
    const StoneS &s = m_stones[m_current];
    gain = judge( m_stones, s.m_team, m_thrown == 7 ) - m_judgeBefore;
    // Short of the hog line, through the house or off the side without touching anything: wasted.
    if ( !s.m_inPlay && !s.m_touched ) return -1;
    int         scorer = -1;
    countHouse( m_stones, scorer );
    const bool shotStone = scorer == s.m_team && s.m_inPlay && Vector2Distance( s.m_pos, { Tee, 0.0f } ) < 0.7f;
    if ( gain > 0.3f || shotStone ) return 1;
    return gain < -0.25f ? -1 : 0;
}

void Curling::updateCurlers( const Figure &figure, float dt, float realDt )
{
    if ( !figure.ready() ) return;
    // The running stone's direction, smoothed: after a hit the sweepers turn with it, not at once.
    if ( m_current >= 0 && m_released && moving( m_stones[m_current] ) )
        m_along = Vector2Normalize(
            Vector2Lerp( m_along, Vector2Normalize( m_stones[m_current].m_vel ), 1.0f - std::exp( -6.0f * dt ) ) );
    else if ( !m_released )
        m_along = m_dir;
    // The brooms' strokes: quick, but in a time lapse never quicker on the screen than the eye can follow.
    const float strokes = 2.0f * Pi * std::min( 4.2f * dt, 6.0f * realDt );
    for ( CurlerS *cu : { &m_sweeper[0], &m_sweeper[1], &m_skip } ) cu->m_stroke += strokes;
    for ( CurlerS *cu : { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip, &m_rivals[0], &m_rivals[1] } )
        cu->m_clock += dt;
    const bool settled = m_phase == PhaseE::SETTLE || m_phase == PhaseE::END || m_phase == PhaseE::OVER;
    if ( settled )
        for ( CurlerS *cu : { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip, &m_rivals[0], &m_rivals[1] } )
            cu->m_react += dt;
    poseThrower( figure, dt );
    poseSweepers( figure, dt );
    poseSkip( figure, dt );
    poseRivals( figure, dt );
}

void Curling::poseThrower( const Figure &figure, float dt )
{
    static thread_local std::vector<Transform> P;
    CurlerS         &cu = m_thrower;
    const SkinModel &m = figure.body( cu.m_body );
    m.sample( figure.idleClip( cu.m_body ), m_clock, P );

    // How far into the delivery: the hips lifted in the backswing, down in the slide, up again after it.
    const float t = m_phase == PhaseE::DELIVER ? m_deliverT : 0.0f;
    const float k = clampf( ( t - Settle ) / ( WindUp - Settle ), 0.0f, 1.0f );
    const float lift = std::sin( Pi * k ) * std::sin( Pi * k );
    const float slide = m_released ? 1.0f : smooth01( ( t - ( WindUp - 0.3f ) ) / 0.8f );
    if ( m_released && m_throwerSpeed < 0.05f ) m_riseT += dt;
    const float rise = m_released ? smooth01( ( m_riseT - 0.4f ) / 1.2f ) : 0.0f;
    // The figure stands on its sliding foot; in the hack that is the hack itself.
    if ( !m_released ) m_slideU = slide * ( m_deliverU - SlideReach );
    cu.m_pos = onSheet( onLine( m_slideU ) );
    cu.m_yaw = curler::facing( m_dir );
    curler::place( cu );

    // The postures in the thrower's model space (x to the left, z down the line): settled in the hack and at the top
    // of the backswing (given from the hack), down in the slide and standing again (given from the sliding foot).
    const float rootU = m_slideU;
    auto        hack = [rootU]( Vector3 p ) { return p - Vector3{ 0.0f, 0.0f, rootU }; };
    Vector3     pelvis = Vector3Lerp( hack( Vector3Lerp( { 0.02f, 0.42f, -0.22f }, { 0.02f, 0.50f, -0.30f }, lift ) ),
                                      { -0.02f, 0.38f, -0.17f }, slide );
    pelvis = Vector3Lerp( pelvis, { 0.0f, 0.87f, -0.03f }, rise );
    Vector3 slider = Vector3Lerp( hack( Vector3Lerp( { 0.16f, 0.10f, -0.02f }, { 0.16f, 0.10f, -0.30f }, lift ) ),
                                  { 0.03f, 0.10f, 0.0f }, slide );
    slider = Vector3Lerp( slider, { 0.12f, 0.10f, 0.02f }, rise );
    // The hack foot stays in the hack until the leg is stretched; then it is dragged behind, toe down, the instep on
    // the ice. Getting up, it comes forward under the body.
    const Vector3 inHack = hack( { -0.09f, 0.12f, -0.16f } );
    const Vector3 dragged = { -0.22f, 0.08f, -0.17f - 0.70f };
    const float   drag = slide * smooth01( ( dragged.z - inHack.z ) / 0.3f );
    Vector3       trail = Vector3Lerp( inHack, dragged, drag );
    trail.z = lerpf( inHack.z, std::max( inHack.z, dragged.z ), slide );
    trail = Vector3Lerp( trail, { -0.12f, 0.10f, -0.06f }, rise );
    trail.y += std::sin( Pi * rise ) * 0.14f;
    const Vector3 flat = { 0.0f, -0.5f, 0.86f };
    const Vector3 trailAlong =
        Vector3Lerp( Vector3Lerp( { 0.0f, -0.62f, 0.78f }, { -0.05f, -0.35f, -0.94f }, drag ), flat, rise );
    const Vector3 trailKnee = Vector3Lerp( Vector3Lerp( { -0.15f, 0.8f, 0.8f }, { -0.2f, -1.0f, 0.1f }, drag ),
                                           { -0.15f, 0.0f, 1.0f }, rise );
    const float   lean = lerpf( lerpf( lerpf( 1.22f, 1.25f, lift ), 1.15f, slide ), 0.12f, rise );

    curler::hips( m, P, pelvis );
    curler::bend( m, P, lean, 0.0f, lerpf( -0.1f, 0.0f, rise ) );
    curler::foot( m, P, "_l", slider, Vector3Lerp( { 0.15f, 0.6f, 1.0f }, { 0.1f, 0.0f, 1.0f }, rise ), flat );
    curler::foot( m, P, "_r", trail, trailKnee, trailAlong );
    curler::look( m, P, curler::toModel( cu, onSheet( { Tee, m_shot.m_broom }, 0.6f ) ), 0.9f );

    // The throwing hand on the handle's grip over the back of the stone, the wrist turning with it; after the release
    // the arm stays out towards the broom, then comes down as the thrower gets up.
    const int hand = m.bone( "hand_r" );
    if ( !m_released )
    {
        const Vector2 stoneAt = m_current >= 0 ? m_stones[m_current].m_pos : stanceStone();
        const float   turn = m_current >= 0 ? m_stones[m_current].m_turn : handleAngle( m_dir, m_shot.m_spin, 1.0f );
        const Vector2 g = stoneAt + Vector2{ std::cos( turn ), -std::sin( turn ) } * 0.05f;
        m_followHand = curler::toModel( cu, onSheet( g, 0.165f ) );
        curler::grip( m, P, "_r", m_followHand, { -0.6f, 0.5f, -0.6f } );
        const float wrist = turn - handleAngle( m_dir, 0.0f, 0.0f );
        m.turn( P, hand, QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, wrist ), P[hand].translation );
    }
    else
    {
        const Vector3 reach = m_followHand + Vector3{ 0.0f, 0.06f, 0.06f };
        curler::grip( m, P, "_r", Vector3Lerp( reach, { -0.2f, 0.86f, 0.1f }, rise ), { -0.6f, 0.5f, -0.6f } );
    }
    // The broom in the free hand, its pad on the ice out to the side: the stabiliser in the slide.
    const Vector3 pad = Vector3Lerp( Vector3Lerp( hack( { 0.85f, 0.0f, 0.45f } ), { 0.80f, 0.0f, 0.75f }, slide ),
                                     { 0.30f, 0.0f, 0.26f }, rise );
    const Vector3 grip = Vector3Lerp( Vector3Lerp( hack( { 0.40f, 0.36f, 0.12f } ), { 0.44f, 0.34f, 0.30f }, slide ),
                                      { 0.27f, 0.98f, 0.20f }, rise );
    curler::holdBroom( m, P, cu, "_l", curler::toWorld( cu, pad ), curler::toWorld( cu, grip ), { 0.9f, 0.2f, -0.4f } );
    if ( rise > 0.95f ) react( m, P, cu, m_verdict, "_l" );
    curler::finish( m, P, cu );
}

void Curling::moveTo( CurlerS &cu, Vector2 target, Vector2 carry, float most, float dt )
{
    const Vector2 at = { cu.m_pos.x, cu.m_pos.z };
    Vector2       want = carry + ( target - at ) * 3.0f;
    const float   v = Vector2Length( want );
    if ( v > most ) want = want * ( most / v );
    cu.m_vel = Vector2Lerp( cu.m_vel, want, 1.0f - std::exp( -7.0f * dt ) );
    const Vector2 next = at + cu.m_vel * dt;
    cu.m_pos = onSheet( next );
}

void Curling::poseSweeping( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, Vector2 stone, float ahead,
                            float phase ) const
{
    const float   e = cu.m_effort;
    const Vector2 across = { -m_along.y, m_along.x };
    curler::legs( m, P, cu, lerpf( 0.82f, 0.71f, e ), lerpf( 0.06f, 0.15f, e ) );
    curler::bend( m, P, lerpf( 0.55f, 1.2f, e ) );
    // The pad scrubs across the stone's way just in front of its running band; with the brooms off it hovers ahead.
    const float   stroke = e * 0.14f * std::sin( cu.m_stroke + phase );
    const Vector2 at = { cu.m_pos.x, cu.m_pos.z };
    const float   side = Vector2DotProduct( at - stone, across ) >= 0.0f ? 1.0f : -1.0f;
    const Vector2 rest = stone + m_along * ( ahead + ( 1.0f - e ) * 0.1f ) + across * ( side * ( 1.0f - e ) * 0.25f );
    const float   high = ( 1.0f - e ) * 0.22f;
    const Vector3 pad = onSheet( rest + across * stroke, high );
    const float   rock = curler::toModel( cu, pad ).z - curler::toModel( cu, onSheet( rest, high ) ).z;
    // The upper hand at the hip on the side the stone comes from, rocking a little with the strokes.
    const float   trail = curler::toModel( cu, onSheet( at - m_along ) ).x > 0.0f ? 1.0f : -1.0f;
    const Vector3 upper =
        curler::toWorld( cu, { trail * 0.06f, lerpf( 1.0f, 0.8f, e ), lerpf( 0.3f, 0.26f, e ) + 0.3f * rock } );
    curler::sweepGrip( m, P, cu, pad, upper );
    curler::look( m, P, curler::toModel( cu, onSheet( stone + m_along * 0.3f, 0.0f ) ), 0.8f );
}

void Curling::staffBroom( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, const std::string &sfx )
{
    const float s = sfx == "_l" ? 1.0f : -1.0f;
    curler::holdBroom( m, P, cu, sfx, curler::toWorld( cu, { s * 0.30f, 0.0f, 0.22f } ),
                       curler::toWorld( cu, { s * 0.27f, 0.98f, 0.16f } ), { s * 0.9f, -0.3f, -0.5f } );
}

void Curling::react( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, int mood, const std::string &broom )
{
    const std::string other = broom == "_l" ? "_r" : "_l";
    if ( mood > 0 ) curler::fistPump( m, P, other, cu.m_react - 0.15f );
    if ( mood >= 0 ) return;
    // Both hands on the head, the broom hanging down the back from one of them.
    const float w =
        smooth01( ( cu.m_react - 0.15f ) / 0.35f ) * ( 1.0f - smooth01( ( cu.m_react - 2.4f ) / 0.5f ) );
    if ( w <= 0.0f ) return;
    const Vector3 padWas = cu.m_padPos;
    curler::handOnHead( m, P, other, w );
    curler::handOnHead( m, P, broom, w );
    const Vector3 hold = curler::toWorld( cu, curler::handGrip( m, P, broom ) );
    const float   s = broom == "_l" ? 1.0f : -1.0f;
    const Vector3 hang = curler::toWorld( cu, curler::handGrip( m, P, broom ) + Vector3{ s * 0.2f, -1.0f, -0.5f } );
    curler::layBroom( cu, Vector3Lerp( padWas, hang, w ), hold );
}

void Curling::poseSweepers( const Figure &figure, float dt )
{
    static thread_local std::vector<Transform> P;
    const StoneS *st = m_current >= 0 ? &m_stones[m_current] : nullptr;
    const Vector2 stone = st ? st->m_pos : stanceStone();
    const Vector2 vel =
        m_phase == PhaseE::DELIVER ? m_dir * m_deliverSpeed : ( st && st->m_inPlay ? st->m_vel : Vector2{} );
    const bool    running = st && st->m_inPlay && Vector2Length( vel ) > 0.02f;
    const Vector2 across = { -m_along.y, m_along.x };   // to the right of the stone's way
    const bool    settled = m_phase == PhaseE::SETTLE || m_phase == PhaseE::END || m_phase == PhaseE::OVER;
    // Behind the tee line only one may sweep (the skip), and a stopped stone needs nobody; in the house the skip's
    // "Off!" sends them aside too (until the brooms are wanted again).
    if ( m_released && ( !running || stone.x > Tee - 0.1f ) ) m_peeled = true;
    const bool calledOff = m_peeled || m_offFor > 0.8f;
    const float apart = Vector3Distance( m_sweeper[0].m_pos, m_sweeper[1].m_pos );
    for ( int k = 0; k < 2; ++k )
    {
        CurlerS         &cu = m_sweeper[k];
        const SkinModel &m = figure.body( cu.m_body );
        const float      side = k == 0 ? -1.0f : 1.0f;
        const Vector2    at = { cu.m_pos.x, cu.m_pos.z };
        const Vector2    waitAt = onLine( NearHog + 0.4f + 0.8f * k ) + Vector2{ -m_dir.y, m_dir.x } * side;
        m.sample( figure.idleClip( cu.m_body ), m_clock * 0.9f + k * 1.7f, P );
        if ( stageOver( m, P, cu, k, dt ) ) continue;
        // With the stone from when it comes near them by the hog line until they peel off.
        const bool escort = !calledOff && !settled && running && ( m_released || stone.x > waitAt.x - 2.6f );
        if ( escort )
        {
            // Beside its way and a little ahead, facing it, moving sideways with it.
            moveTo( cu, stone + m_along * ( k == 0 ? 0.3f : 0.65f ) + across * ( side * 0.8f ), vel, 6.0f, dt );
            cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( across * ( -side ) - m_along * 0.3f ), 10.0f,
                                            dt );
            cu.m_effort = approach( cu.m_effort, m_sweeping && m_released ? 1.0f : 0.0f, 7.0f, dt );
            curler::place( cu );
            curler::walk( cu, dt, 0.46f + 0.1f * cu.m_effort );
            poseSweeping( m, P, cu, stone, k == 0 ? 0.36f : 0.62f, k * Pi );
            curler::finish( m, P, cu );
            continue;
        }
        const bool waiting = !m_released && !settled;
        Vector2    target = waitAt, face = Vector2{ -1.0f, 0.0f } - Vector2{ -m_dir.y, m_dir.x } * ( side * 0.35f );
        if ( !waiting )
        {
            // Off to the side of the house's front half, outside the rings, watching the stone.
            target = clearOfStones( { std::min( at.x, Tee - 1.2f ), side * 1.95f }, 0.3f );
            face = stone - at;
            if ( settled && m_verdict > 0 )
            {
                // A good one: they meet for a high five.
                const Vector2 away =
                    Vector2Length( at - m_meet ) > 0.05f ? Vector2Normalize( at - m_meet ) : Vector2{ 0.0f, side };
                const Vector2 partner = { m_sweeper[1 - k].m_pos.x, m_sweeper[1 - k].m_pos.z };
                target = clearOfStones( m_meet + away * 0.55f, 0.3f );
                face = partner - at;
            }
        }
        moveTo( cu, target, {}, waiting ? 2.5f : 2.3f, dt );
        if ( Vector2Length( face ) > 1e-3f )
            cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( face ), 6.0f, dt );
        cu.m_effort = approach( cu.m_effort, 0.0f, 7.0f, dt );
        curler::place( cu );
        curler::walk( cu, dt, waiting ? 0.42f : 0.32f );
        if ( waiting )
        {
            // Ready beside the hog line: crouched, the pad on the ice in front.
            curler::legs( m, P, cu, 0.8f, 0.08f );
            curler::bend( m, P, 0.5f );
            curler::sweepGrip( m, P, cu, curler::toWorld( cu, { side * 0.12f, 0.0f, 0.6f } ),
                               curler::toWorld( cu, { side * 0.05f, 0.92f, 0.28f } ) );
            curler::look( m, P, curler::toModel( cu, onSheet( stone, 0.3f ) ), 0.8f );
            curler::finish( m, P, cu );
            continue;
        }
        curler::legs( m, P, cu, 0.87f, 0.0f );
        curler::bend( m, P, 0.12f );
        curler::look( m, P, curler::toModel( cu, onSheet( stone, 0.2f ) ), 0.7f );
        staffBroom( m, P, cu, "_l" );
        if ( settled && m_verdict > 0 )
        {
            // The slap: right hand to right hand above the middle between them, once they are close.
            if ( apart > 1.35f ) cu.m_react = 0.0f;
            const float up = smooth01( cu.m_react / 0.3f ) * ( 1.0f - smooth01( ( cu.m_react - 0.6f ) / 0.4f ) );
            if ( up > 0.0f )
            {
                const Vector3 mid = ( m_sweeper[0].m_pos + m_sweeper[1].m_pos ) * 0.5f;
                const Vector3 slap = curler::toModel( cu, { mid.x, 1.72f, mid.z } );
                curler::grip( m, P, "_r", Vector3Lerp( curler::handGrip( m, P, "_r" ), slap, up ),
                              { -1.0f, -0.5f, -0.3f } );
            }
        }
        else if ( settled )
            react( m, P, cu, m_verdict, "_l" );
        curler::finish( m, P, cu );
    }
}

void Curling::poseSkip( const Figure &figure, float dt )
{
    static thread_local std::vector<Transform> P;
    CurlerS &cu = m_skip;
    cu.m_body = throwing() == 0 ? 0 : 1;
    const SkinModel &m = figure.body( cu.m_body );
    m.sample( figure.idleClip( cu.m_body ), m_clock * 0.9f + 3.0f, P );
    if ( stageOver( m, P, cu, 2, dt ) ) return;
    const StoneS *st = m_current >= 0 ? &m_stones[m_current] : nullptr;
    const Vector2 stone = st ? st->m_pos : stanceStone();
    const bool    running = m_released && st && st->m_inPlay && moving( *st );
    const bool    settled = m_phase == PhaseE::SETTLE || m_phase == PhaseE::END || m_phase == PhaseE::OVER;
    const Vector2 mark = { Tee, m_shot.m_broom };
    const Vector2 at = { cu.m_pos.x, cu.m_pos.z };
    const Vector2 across = { -m_along.y, m_along.x };

    // Behind the tee line the skip sweeps the own stone.
    if ( running && m_sweeping && stone.x > Tee - 0.1f )
    {
        const float side = Vector2DotProduct( at - stone, across ) >= 0.0f ? 1.0f : -1.0f;
        moveTo( cu, stone + m_along * 0.7f + across * ( side * 0.8f ), st->m_vel, 5.0f, dt );
        cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( across * ( -side ) - m_along * 0.3f ), 10.0f, dt );
        cu.m_effort = approach( cu.m_effort, 1.0f, 7.0f, dt );
        curler::place( cu );
        curler::walk( cu, dt, 0.5f );
        poseSweeping( m, P, cu, stone, 0.45f, 0.0f );
        curler::finish( m, P, cu );
        return;
    }
    cu.m_effort = approach( cu.m_effort, 0.0f, 7.0f, dt );
    if ( !m_released )
    {
        // Behind the broom in the house, facing the thrower: the broom's pad is the target (on top of a stone that
        // lies there).
        moveTo( cu, clearOfStones( mark + Vector2{ 0.5f, 0.0f }, 0.3f ), {}, 3.0f, dt );
        bool onStone = false;
        for ( const StoneS &s : m_stones )
            onStone = onStone || ( s.m_inPlay && Vector2Distance( s.m_pos, mark ) < StoneR + 0.06f );
        cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( m_dir * -1.0f ), 8.0f, dt );
        curler::place( cu );
        curler::walk( cu, dt, 0.4f );
        curler::legs( m, P, cu, 0.7f, 0.12f );
        curler::bend( m, P, 0.5f );
        curler::look( m, P, curler::toModel( cu, onSheet( onLine( 0.5f ), 0.5f ) ), 0.9f );
        // The free arm out to the side the stone will curl to, as the thrower sees it.
        const std::string arm = m_shot.m_spin > 0.0f ? "_l" : "_r";
        const float       s = arm == "_l" ? 1.0f : -1.0f;
        curler::holdBroom( m, P, cu, arm == "_l" ? "_r" : "_l", onSheet( mark, onStone ? 0.175f : 0.0f ),
                           curler::toWorld( cu, { -s * 0.05f, 0.9f, 0.42f } ), { -s * 0.9f, -0.2f, -0.4f } );
        curler::grip( m, P, arm, P[m.bone( "upperarm" + arm )].translation + Vector3{ s * 0.56f, -0.14f, 0.14f },
                      { s * 0.3f, -1.0f, -0.3f } );
        curler::finish( m, P, cu );
        return;
    }
    // In the house, crouched, lined up with the stone's way, calling; out of the way of the stones.
    const Vector2 want =
        clearOfStones( { Tee + 0.8f, clampf( 0.5f * ( stone.y + m_shot.m_broom ), -1.4f, 1.4f ) }, 0.35f );
    moveTo( cu, settled ? at : want, {}, 2.0f, dt );
    if ( !settled || Vector2Length( stone - at ) > 0.3f )
        cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( stone - at ), 5.0f, dt );
    curler::place( cu );
    curler::walk( cu, dt, 0.42f );
    const bool off = !settled && m_call == CallE::OFF && m_callShown > 0.0f;
    const bool hurry = !settled && m_sweeping;
    curler::legs( m, P, cu, settled || off ? 0.86f : 0.69f, settled || off ? 0.0f : 0.13f );
    curler::bend( m, P, settled ? 0.12f : off ? 0.2f : 0.6f );
    curler::look( m, P, curler::toModel( cu, onSheet( stone, 0.1f ) ), 0.9f );
    if ( settled )
    {
        staffBroom( m, P, cu, "_r" );
        react( m, P, cu, m_verdict, "_r" );
    }
    else if ( hurry )
    {
        // "Sweep!": the broom banged on the ice in front, the other arm beckoning.
        const float beat = std::fabs( std::sin( m_clock * Pi * 2.4f ) );
        const Vector3 pad = curler::toWorld( cu, { -0.12f, 0.25f * beat, 0.55f } );
        curler::holdBroom( m, P, cu, "_r", pad, pad + Vector3{ 0.0f, 0.92f, 0.0f } + ( cu.m_pos - pad ) * 0.12f,
                           { -0.9f, -0.2f, -0.4f } );
        const float wave = 0.5f + 0.5f * std::sin( m_clock * Pi * 3.0f );
        const Vector3 beckon = { 0.3f, -0.1f + 0.15f * wave, 0.42f - 0.28f * wave };
        curler::grip( m, P, "_l", P[m.bone( "upperarm_l" )].translation + beckon, { 0.6f, -1.0f, -0.2f } );
    }
    else if ( off )
    {
        // "Off!": up, both arms out to the sides, the broom held out flat.
        const Vector3 shoulderR = P[m.bone( "upperarm_r" )].translation;
        const Vector3 hand = shoulderR + Vector3{ -0.52f, -0.12f, 0.16f };
        curler::grip( m, P, "_l", P[m.bone( "upperarm_l" )].translation + Vector3{ 0.52f, -0.12f, 0.16f },
                      { 0.3f, -1.0f, -0.4f } );
        curler::holdBroom( m, P, cu, "_r", curler::toWorld( cu, hand + Vector3{ -0.75f, -0.08f, 0.45f } ),
                           curler::toWorld( cu, hand ), { -0.3f, -1.0f, -0.4f } );
    }
    else
    {
        // Watching: the pad on the ice in front, both hands on top of the handle.
        curler::holdBroom( m, P, cu, "_r", curler::toWorld( cu, { 0.0f, 0.0f, 0.55f } ),
                           curler::toWorld( cu, { -0.04f, 0.82f, 0.4f } ), { -0.9f, -0.2f, -0.5f } );
        curler::grip( m, P, "_l", curler::handGrip( m, P, "_r" ) + Vector3{ 0.07f, 0.04f, 0.0f },
                      { 0.9f, -0.2f, -0.5f } );
    }
    curler::finish( m, P, cu );
}

bool Curling::stageOver( const SkinModel &m, std::vector<Transform> &P, CurlerS &cu, int who, float dt )
{
    if ( m_phase != PhaseE::OVER )
    {
        m_embraceAt[who] = -1.0f;
        m_embrace[who].stop();
        return false;
    }
    CurlerS *const all[5] = { &m_sweeper[0], &m_sweeper[1], &m_skip, &m_rivals[0], &m_rivals[1] };
    // The team on the ice (the sweepers, the skip) threw the last stone; the rivals are the other one.
    const int   own = throwing();
    const int   winner = m_score[0] > m_score[1] ? 0 : m_score[1] > m_score[0] ? 1 : -1;
    const bool  ownWon = winner == own;
    const float tau = m_phaseTime, shakeFrom = 3.2f;
    // Who is whose partner now, how, and where: first the winners hug in front of the house, then the skips shake
    // hands, and a sweeper with the other team's vice beside them.
    int      partner = -1, role = 0;
    EmbraceE kind = EmbraceE::HUG;
    Vector2  spot = m_meet;
    if ( tau < shakeFrom )
    {
        if ( ownWon && who <= 1 )
            partner = 1 - who, role = who;
        else if ( !ownWon && winner >= 0 && who >= 3 )
            partner = who == 3 ? 4 : 3, role = who - 3, spot = m_meet + Vector2{ -1.7f, 0.0f };
    }
    else
    {
        kind = EmbraceE::HANDSHAKE;
        const bool ownSide = who <= 2;
        role = ownSide == ownWon ? 0 : 1;   // the winner lays his hand on the other's arm
        if ( who == 2 || who == 3 )
            partner = who == 2 ? 3 : 2, spot = m_meet + Vector2{ -1.6f, -1.1f };
        else if ( who == 0 || who == 4 )
            partner = who == 0 ? 4 : 0, spot = m_meet + Vector2{ -1.6f, 1.1f };
    }
    const Vector2 at = { cu.m_pos.x, cu.m_pos.z };
    const float   start = tau < shakeFrom ? 0.6f : shakeFrom;
    if ( partner < 0 || ( m_embraceAt[who] >= 0.0f && ( tau < shakeFrom ) != ( m_embraceAt[who] < shakeFrom ) ) )
    {
        m_embraceAt[who] = -1.0f;
        m_embrace[who].stop();
    }
    // The pair side by side along the sheet, facing each other (the camera sees them from the side).
    const float   gap = Embrace::gapOf( kind );
    const Vector2 target = partner < 0 ? at : spot + Vector2{ ( role == 0 ? -0.5f : 0.5f ) * gap, 0.0f };
    const Vector2 toward = { role == 0 ? 1.0f : -1.0f, 0.0f };
    const Vector2 way = target - at;
    if ( partner >= 0 )
    {
        moveTo( cu, target, {}, 2.0f, dt );
        const Vector2 face = Vector2Length( way ) > 0.7f ? way : toward;
        cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( face ), 6.0f, dt );
    }
    else
        moveTo( cu, at, {}, 1.0f, dt );
    curler::place( cu );
    curler::walk( cu, dt, 0.32f );
    curler::legs( m, P, cu, 0.87f, 0.0f );
    curler::bend( m, P, 0.1f );
    // Both there: the gesture begins (and the brooms are laid down on the ice beside them).
    if ( partner >= 0 && m_embraceAt[who] < 0.0f && tau > start )
    {
        const CurlerS &o = *all[partner];
        const Vector2  oAt = { o.m_pos.x, o.m_pos.z };
        const Vector2  oTarget = spot + Vector2{ ( role == 0 ? 0.5f : -0.5f ) * gap, 0.0f };
        if ( Vector2Length( way ) < 0.25f && Vector2Length( oTarget - oAt ) < 0.25f )
        {
            m_embraceAt[who] = tau;
            m_embrace[who].start( kind, role, kind == EmbraceE::HUG ? 2.2f : 2.0f );
        }
    }
    if ( m_embraceAt[who] >= 0.0f )
    {
        curler::layBroom( cu, curler::toWorld( cu, { 0.42f, 0.0f, -0.25f } ),
                          curler::toWorld( cu, { 0.55f, 0.03f, -1.5f } ) );
        const Matrix inMine = MatrixMultiply( all[partner]->m_world, MatrixInvert( cu.m_world ) );
        m_embrace[who].pose( m, tau - m_embraceAt[who], inMine, P );
    }
    else
        staffBroom( m, P, cu, "_l" );
    curler::finish( m, P, cu );
    return true;
}

void Curling::poseRivals( const Figure &figure, float dt )
{
    static thread_local std::vector<Transform> P;
    const StoneS *st = m_current >= 0 ? &m_stones[m_current] : nullptr;
    const Vector2 stone = st ? st->m_pos : stanceStone();
    const bool    settled = m_phase == PhaseE::SETTLE || m_phase == PhaseE::END || m_phase == PhaseE::OVER;
    // Crouching to see the line as the stone comes down to the house.
    const bool coming = m_released && st && moving( *st ) && stone.x > FarHog - 4.0f;
    for ( int k = 0; k < 2; ++k )
    {
        CurlerS &cu = m_rivals[k];
        cu.m_body = k == 0 ? 1 - m_skip.m_body : m_skip.m_body;
        const SkinModel &m = figure.body( cu.m_body );
        m.sample( figure.idleClip( cu.m_body ), m_clock * 0.85f + 5.0f + k * 2.3f, P );
        if ( stageOver( m, P, cu, 3 + k, dt ) ) continue;
        const Vector2 at = { cu.m_pos.x, cu.m_pos.z };
        cu.m_yaw = curler::turnTowards( cu.m_yaw, curler::facing( stone - at ), 4.0f, dt );
        moveTo( cu, at, {}, 1.0f, dt );
        curler::place( cu );
        curler::walk( cu, dt, 0.34f );
        curler::legs( m, P, cu, coming ? 0.74f : 0.86f, coming ? 0.1f : 0.0f );
        curler::bend( m, P, coming ? 0.5f : 0.18f );
        curler::look( m, P, curler::toModel( cu, onSheet( stone, 0.1f ) ), 0.8f );
        // The other team sees it the other way round: their skip is glad of a miss, both are dismayed when a shot
        // takes the house from them.
        const int mood = !settled ? 0 : m_verdict > 0 && m_swing > 1.0f ? -1 : m_verdict < 0 && k == 0 ? 1 : 0;
        if ( mood != 0 )
        {
            staffBroom( m, P, cu, "_r" );
            react( m, P, cu, mood, "_r" );
        }
        else
        {
            // Both hands stacked on the top of the broom, its pad on the ice in front.
            const Vector3 top = curler::toWorld( cu, { 0.0f, coming ? 0.86f : 1.0f, coming ? 0.42f : 0.32f } );
            curler::holdBroom( m, P, cu, "_r", curler::toWorld( cu, { 0.0f, 0.0f, 0.45f } ), top,
                               { -0.9f, -0.3f, -0.4f } );
            curler::grip( m, P, "_l", curler::handGrip( m, P, "_r" ) + Vector3{ 0.02f, 0.07f, 0.0f },
                          { 0.9f, -0.3f, -0.4f } );
        }
        curler::finish( m, P, cu );
    }
}

void Curling::updateCamera( float dt )
{
    Vector3 wantPos{}, wantTarget{};
    float   wantFov = 45.0f;
    // The house seen from up in front of it and a little to the side: the stones, and the players around it.
    const Vector3 houseFrom = { Tee - 8.4f, 5.8f, 1.2f }, houseAt = { Tee + 0.3f, 0.0f, 0.0f };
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
        // Low beside and behind the thrower: the crouch in the hack, the push, the long slide.
        const Vector2 s = m_stones[m_current].m_pos;
        const Vector2 right = { -m_dir.y, m_dir.x };
        wantPos = onSheet( s - m_dir * 2.6f + right * 2.3f, 0.95f );
        wantTarget = onSheet( s + m_dir * 0.9f, 0.3f );
        wantFov = 42.0f;
        break;
    }
    case PhaseE::TRAVEL:
    {
        const StoneS &s = m_stones[m_current];
        Vector2       along = moving( s ) ? Vector2Normalize( s.m_vel ) : Vector2{ 1.0f, 0.0f };
        along = Vector2Normalize( Vector2Lerp( { 1.0f, 0.0f }, along, 0.4f ) );
        // Behind the stone and off to the right, high enough to see both sweepers past the thrower; then the house.
        const Vector2 right = { -along.y, along.x };
        const Vector3 chasePos = onSheet( s.m_pos - along * 4.4f + right * 2.2f, 2.2f );
        const Vector3 chaseAt = onSheet( s.m_pos + along * 2.5f - right * 0.3f, 0.2f );
        const float   k = smooth01( ( s.m_pos.x - 26.0f ) / 7.0f );
        wantPos = Vector3Lerp( chasePos, houseFrom, k );
        wantTarget = Vector3Lerp( chaseAt, houseAt, k );
        wantFov = lerpf( 44.0f, 40.0f, k );
        break;
    }
    case PhaseE::SETTLE:
    case PhaseE::END:
        wantPos = houseFrom;
        wantTarget = houseAt;
        wantFov = 40.0f;
        break;
    case PhaseE::OVER:
    {
        // From the side of the sheet onto the teams in front of the house (stageOver()): the winners' hug, then the
        // handshakes; the players low in the picture under the result's board.
        const Vector2 c = m_meet + Vector2{ -1.0f, 0.0f };
        wantPos = onSheet( c + Vector2{ -3.4f, -4.6f }, 2.9f );
        wantTarget = onSheet( c, 1.45f );
        wantFov = 48.0f;
        break;
    }
    }
    wantPos = insideHall( m_hall.get(), wantPos );
    wantTarget = insideHall( m_hall.get(), wantTarget );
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
    // The park at night under softer floodlights: it should look like night.
    if ( m_light.m_night > 0.5f ) r.setLampLevel( 0.72f );
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the help on the ice and the snow.
    auto scene = [&]( bool shadow )
    {
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_sheet, SurfaceE::SHEET );
    if ( m_iceRest.vertexCount ) r.draw( m_iceRest, SurfaceE::SHEET );
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    r.draw( m_trees, SurfaceE::TREE );
    m_fans.draw( r, c.m_figure );
    if ( m_hall ) m_hall->draw( r, c.m_figure );

    // The stones on the sheet, and the ones still to be thrown beside the near house.
    int left[2] = { 4, 4 };
    for ( const StoneS &s : m_stones ) --left[s.m_team];
    if ( m_current < 0 && ( m_phase == PhaseE::AIM || m_phase == PhaseE::WEIGHT ) )
    {
        // The next stone already in front of the hack, its handle showing the chosen turn.
        const int     t = throwing();
        const Vector2 p = stanceStone();
        const Matrix  at = MatrixMultiply( MatrixRotateY( handleAngle( m_dir, m_shot.m_spin, 1.0f ) ),
                                           MatrixTranslate( p.x, 0.0f, p.y ) );
        r.draw( m_stone, SurfaceE::PLAIN, at );
        r.draw( m_handle, SurfaceE::PLAIN, at, Handles[t] );
        --left[t];
    }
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

    // The players: the throwing team, and the other team's skip and vice behind the house.
    if ( c.m_figure.ready() )
    {
        const int throws = throwing();
        for ( int t : { throws, 1 - throws } )
        {
            // The national team against one player in its nation's layout (in the team's colours).
            const bool rival = t == 1 && m_players < 2;
            r.setSuit( SuitA[t], SuitB[t], SuitC[t], rival ? suitLayout( m_rival ) : 0, suitAccent( rival ? m_rival : "" ) );
            const std::initializer_list<const CurlerS *> team = { &m_thrower, &m_sweeper[0], &m_sweeper[1], &m_skip };
            const std::initializer_list<const CurlerS *> rivals = { &m_rivals[0], &m_rivals[1] };
            int who = 0;
            for ( const CurlerS *cu : t == throws ? team : rivals )
            {
                ++who;
                if ( cu->m_bones.empty() ) continue;
                const SkinModel &m = c.m_figure.body( cu->m_body );
                for ( int i = 0; i < m.m_body.meshCount; ++i )
                {
                    if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                    r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], cu->m_bones.data(),
                                   static_cast<int>( cu->m_bones.size() ), cu->m_world );
                }
                // Each curler a face of its own (by team and place in it).
                drawFace( r, m, cu->m_bones.data(), static_cast<int>( cu->m_bones.size() ), cu->m_world,
                          looksOf( "curl" + std::to_string( t * 8 + who ), cu->m_body == 1 ) );
                r.draw( c.m_figure.helmet(), SurfaceE::PLAIN, MatrixMultiply( cu->m_hatAt, cu->m_world ), SuitA[t] );
                if ( !cu->m_broom ) continue;
                r.draw( m_pad, SurfaceE::PLAIN, cu->m_padAt, SuitA[t] );
                r.draw( m_broom, SurfaceE::PLAIN, cu->m_handleAt, SuitC[t] );
            }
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
    // Each lake its own mountains: the mountain lake under glaciers, the spa park in a valley town, the glacier view,
    // the hut's lake below pale towers.
    static constexpr int Panoramas[] = { P_ALPINE, P_VALLEY, P_ALPINE, P_DOLOMITES };
    if ( m_hall )
        m_hall->setPanorama( r );
    else
        r.setPanorama( Panoramas[m_index % 4], m_panoramaY, 0.5f + 2.1f * m_index );
    r.shadowPass( m_cam.position + look * 20.0f, 34.0f, m_light, [&]() { scene( true ); } );
    r.reflectionPass( m_cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    if ( m_hall )
        r.setLampZone( m_hallZone.x, m_hallZone.y, m_hallZone.z, m_hallZone.w );
    else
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
                                                       : L( "End ", "End " ) + std::to_string( m_end + 1 ) + L( " von ", " of " ) + std::to_string( m_endsChosen );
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
        // The coin toss, until the game's first stone leaves the hand: whose is the last stone (the white dot).
        if ( m_end == 0 && m_thrown == 0 && !m_released && !m_tutorialRun )
        {
            const float       a = clampf( m_tossTime / 0.4f, 0.0f, 1.0f );
            const std::string toss = std::string( L( "M\xC3\xBCnzwurf  \xC2\xB7  letzter Stein (Hammer): ", "Coin toss  \xC2\xB7  last stone (hammer): " ) ) +
                                     teamName( m_hammer );
            const float       tw = ui.width( toss, 18 * s ) + 28 * s;
            ui.panel( { w * 0.5f - tw * 0.5f, 106 * s, tw, 30 * s }, ColorAlpha( glass, a * static_cast<float>( glass.a ) / 255.0f ) );
            ui.text( toss, w * 0.5f, 111 * s, 18 * s, ColorAlpha( ink, a ), AlignE::CENTER );
        }
    }

    // The house from above.
    const float mapH = 330 * s, mapW = mapH * ( 2.0f * Half ) / ( SheetEnd - 30.6f );
    drawHouseMap( { w - mapW - 24 * s, 24 * s, mapW, mapH } );

    // The skip's call in a speech bubble over the head (at the top of the screen when the skip is not in view).
    if ( m_call != CallE::NONE && m_callShown > 0.0f && c.m_figure.ready() )
    {
        std::string say;
        switch ( m_call )
        {
        case CallE::SWEEP: say = L( "Wischen!", "Sweep!" ); break;
        case CallE::HARD: say = L( "Hart! Hart!", "Hurry hard!" ); break;
        case CallE::OFF: say = L( "Stopp!", "Off!" ); break;
        case CallE::GOOD: say = L( "Ja! Super!", "Yes! Great shot!" ); break;
        case CallE::BAD: say = L( "Oh nein \xE2\x80\xA6", "Oh no \xE2\x80\xA6" ); break;
        default: break;
        }
        const float   size = 24 * s, bw = ui.width( say, size ) + 26 * s, bh = size + 14 * s;
        const Vector3 head = m_skip.m_headAt + Vector3{ 0.0f, 0.15f, 0.0f };
        const Vector3 look = Vector3Normalize( m_cam.target - m_cam.position );
        Vector2       at = GetWorldToScreen( head, m_cam );
        const bool    seen = Vector3DotProduct( head - m_cam.position, look ) > 0.5f && at.x > 0.0f && at.x < w &&
                          at.y > 0.0f && at.y < h;
        if ( !seen ) at = { w * 0.5f, 150 * s + bh };
        at.x = clampf( at.x, bw * 0.5f + 12 * s, w - bw * 0.5f - 12 * s );
        at.y = clampf( at.y, 118 * s + bh, h - 170 * s );
        // In quickly, out softly.
        const float         fade = clampf( m_callShown / 0.25f, 0.0f, 1.0f ) *
                                   clampf( ( 1.2f - m_callShown ) / 0.08f + 0.3f, 0.0f, 1.0f );
        const unsigned char a = static_cast<unsigned char>( 235.0f * fade );
        const Rectangle     box = { at.x - bw * 0.5f, at.y - bh - 10 * s, bw, bh };
        DrawRectangleRounded( box, 0.45f, 8, { 252, 252, 250, a } );
        if ( seen )
            DrawTriangle( { at.x - 7 * s, box.y + bh - 1 }, { at.x, at.y - 1 }, { at.x + 7 * s, box.y + bh - 1 },
                          { 252, 252, 250, a } );
        ui.text( say, at.x, box.y + 6 * s, size, { 20, 26, 40, a }, AlignE::CENTER, false );
    }

    // What to do now.
    const float by = h - 150 * s;
    if ( m_phase == PhaseE::AIM && !cpu && !m_options.empty() )
    {
        // The skip's suggestions as chips; the one chosen lit. The broom on the ice shows where the stone should go.
        const float pw = 720 * s;
        ui.panel( { w * 0.5f - pw * 0.5f, by - 6 * s, pw, 118 * s }, glass );
        ui.text( std::string( L( "Schuss w\xC3\xA4hlen: ", "Choose the shot: " ) ) + std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( " links/rechts", " left/right" ),
                 w * 0.5f, by + 2 * s, 20 * s, ink, AlignE::CENTER );
        const int   n = static_cast<int>( m_options.size() );
        const float cw = ( pw - 40 * s ) / static_cast<float>( n ), cy = by + 34 * s;
        int         seen[3] = {};
        for ( int i = 0; i < n; ++i )
        {
            const CandidateS &o = m_options[static_cast<size_t>( i )];
            std::string       name = o.m_kind == OptionKindE::HOUSE    ? L( "Ins Haus", "Into the house" )
                                     : o.m_kind == OptionKindE::GUARD  ? L( "Guard davor", "Guard in front" )
                                                                       : L( "Stein rausschlagen", "Take a stone out" );
            if ( ++seen[static_cast<int>( o.m_kind )] > 1 ) name += " " + std::to_string( seen[static_cast<int>( o.m_kind )] );
            const Rectangle box = { w * 0.5f - pw * 0.5f + 20 * s + i * cw + 4 * s, cy, cw - 8 * s, 36 * s };
            DrawRectangleRounded( box, 0.35f, 6, i == m_option ? Color{ 255, 196, 40, 235 } : Color{ 60, 72, 96, 200 } );
            ui.text( name, box.x + box.width * 0.5f, box.y + 6 * s, 20 * s, i == m_option ? Color{ 20, 26, 40, 255 } : ink, AlignE::CENTER, false );
        }
        ui.text( std::string( L( "Drall: ", "Curl: " ) ) +
                     ( m_shot.m_spin > 0.0f ? L( "im Uhrzeigersinn", "clockwise" ) : L( "gegen den Uhrzeigersinn", "anticlockwise" ) ) +
                     L( "  \xC2\xB7  hoch/runter: Drall wechseln  \xC2\xB7  ", "  \xC2\xB7  up/down: other curl  \xC2\xB7  " ) + act + L( ": weiter", ": on" ),
                 w * 0.5f, by + 78 * s, 18 * s, dim, AlignE::CENTER );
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
            const float guardFrom = weightForSpeed( std::sqrt( 2.0f * mu() * Gravity * ( FarHog + StoneR - ReleaseX ) ) );
            const float houseFrom = weightForSpeed( std::sqrt( 2.0f * mu() * Gravity * ( Tee - House - ReleaseX ) ) );
            const float houseTo = weightForSpeed( std::sqrt( 2.0f * mu() * Gravity * ( Tee + House - ReleaseX ) ) );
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
            if ( !cpu )
            {
                // The mark of the shot chosen: the needle is to be stopped here.
                const float mx = bx + clampf( weightForSpeed( m_plan.m_speed ), 0.0f, 1.0f ) * bw;
                DrawTriangle( { mx - 9 * s, y - 16 * s }, { mx + 9 * s, y - 16 * s }, { mx, y - 2 * s }, accent );
                DrawRectangleRec( { mx - 1.5f * s, y - 2 * s, 3 * s, bh + 4 * s }, { 20, 26, 40, 255 } );
            }
            DrawRectangleRec( { nx - 3 * s, y - 8 * s, 6 * s, bh + 16 * s }, ink );
            ui.text( cpu ? teamName( team ) + L( " w\xC3\xA4hlt das Gewicht", " chooses the weight" ) : L( "Gewicht: auf die Marke tippen, wenn sich der Ring schlie\xC3\x9Ft", "Weight: tap on the mark as the ring closes" ), w * 0.5f, by + 8 * s,
                     20 * s, accent, AlignE::CENTER );
            if ( !cpu && m_phase == PhaseE::WEIGHT )
            {
                const CueWindowS win = cueWindow( m_difficulty );
                const float     *period = NeedlePeriod;
                const float      mark = clampf( weightForSpeed( m_plan.m_speed ), 0.0f, 1.0f );
                const float      steps = m_needleDir > 0.0f ? ( mark >= m_needle ? mark - m_needle : 2.0f - m_needle - mark )
                                                            : ( mark <= m_needle ? m_needle - mark : m_needle + mark );
                CueS             cue;
                cue.m_centre = { w * 0.5f + bw * 0.5f - 60 * s, by - 38 * s };
                cue.m_scale = s;
                cue.m_until = steps * period[m_difficulty];
                cue.m_lead = win.m_lead;
                cue.m_perfect = win.m_perfect;
                cue.m_late = win.m_good;
                drawCue( cue );
                drawCueGlyph( ui, cue.m_centre, s, act, true );
            }
        }
        else
        {
            ui.panel( { w * 0.5f - 260 * s, by + 40 * s, 520 * s, 60 * s }, glass );
            ui.text( L( "Der Computer zielt \xE2\x80\xA6", "The computer takes aim \xE2\x80\xA6" ), w * 0.5f, by + 54 * s, 24 * s, ink, AlignE::CENTER );
        }
    }
    if ( m_phase == PhaseE::TRAVEL )
    {
        ui.panel( { w * 0.5f - 300 * s, by + 40 * s, 600 * s, 60 * s }, glass );
        if ( !cpu )
        {
            // The skip's call as a plain task: while it says sweep, hold the button.
            const bool autoSweep = assist( c, AssistE::SECOND );
            std::string say;
            Color       col = ink;
            if ( m_sweeping )
            {
                say = L( "Wischen! \xE2\x80\x93 der Stein l\xC3\xA4uft weiter und gerader", "Sweep! \xE2\x80\x93 the stone runs further and straighter" );
                col = accent;
            }
            else if ( m_wantSweep )
            {
                say = act + L( " halten: wischen!", " held: sweep!" );
                col = accent;
            }
            else
                say = L( "Der Stein l\xC3\xA4uft von allein \xE2\x80\x93 nicht wischen", "The stone runs fine \xE2\x80\x93 no sweeping" );
            ui.text( say, w * 0.5f, by + 50 * s, 24 * s, col, AlignE::CENTER );
            if ( autoSweep )
                ui.text( L( "Hilfe: die Kehrer wischen auf Zuruf des Skips von selbst", "Help: the sweepers sweep at the skip's call by themselves" ),
                         w * 0.5f, by + 78 * s, 16 * s, dim, AlignE::CENTER );
        }
        else
            ui.text( std::string( m_sweeping ? L( "Es wird gewischt", "Sweeping" ) : team == 0 ? L( "Dein Stein", "Your stone" ) : L( "Stein des Computers", "The computer's stone" ) ) +
                         "  \xC2\xB7  " + act + L( " halten: schneller", " held: faster" ),
                     w * 0.5f, by + 56 * s, 22 * s, ink, AlignE::CENTER );
    }
    // How the tap met the mark.
    if ( !cpu && m_cueVerdict != CueVerdictE::NONE ) drawCueVerdict( ui, m_cueVerdict, m_cueAge, w * 0.5f, by - 100 * s, s );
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
        // (After the game high up: the teams hug and shake hands below it.)
        const float px = w * 0.5f - pw * 0.5f, py = m_phase == PhaseE::OVER ? h * 0.14f : h * 0.5f - ph * 0.5f;
        const TvReveal reveal( "curling:board", { px, py, pw, ph } );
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
        ui.text( L( "Ges.", "Total" ), px + 140 * s + ends * 46 * s + 40 * s, py + 76 * s, 18 * s, dim, AlignE::CENTER );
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

const TutorialS *curlingTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Curling";
        tut.m_nameEn = "First steps: curling";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Dein Skip schl\xC3\xA4gt dir Sch\xC3\xBCsse vor: ins Haus, ein Guard davor oder ein Rauswurf. {left} / {right} w\xC3\xA4hlt einen aus \xE2\x80\x93 der Besen zeigt, wo der Stein hin soll.",
              "Your skip suggests shots: into the house, a guard in front, or a takeout. {left} / {right} chooses one \xE2\x80\x93 the broom shows where the stone should go.",
              "aim", "pick", 1.0f, 0.0f );
        step( "{action}: Schuss best\xC3\xA4tigen.", "{action}: confirm the shot.", "", "weight", 1.0f, 0.0f );
        step( "Jetzt das Gewicht: Die Nadel l\xC3\xA4uft die Skala hoch. Tippe {action}, wenn sich der Ring um die Taste schlie\xC3\x9Ft \xE2\x80\x93 dann sitzt die Nadel auf der Marke.",
              "Now the weight: the needle runs up the scale. Tap {action} as the ring round the button closes \xE2\x80\x93 then the needle is on the mark.",
              "weight", "deliver", 0.5f, 0.0f );
        step( "Gr\xC3\xBCn und 'Perfekt!' hei\xC3\x9Ft: genau getroffen. Zu fr\xC3\xBCh wird der Stein zu leicht, zu sp\xC3\xA4t zu hart.",
              "Green and 'Perfect!' means on the mark. Early makes the stone too light, late too heavy.", "deliver", "", 1.0f, 5.0f );
        step( "Der Stein l\xC3\xA4uft. Ruft der Skip 'Wischen!', halte {action} gedr\xC3\xBC" "ckt, bis er 'Stopp!' ruft: das tr\xC3\xA4gt den Stein weiter und l\xC3\xA4sst ihn weniger curlen.",
              "The stone runs. When the skip calls 'Sweep!', hold {action} until he calls 'Off!': that carries the stone further and curls it less.",
              "travel", "settle", 0.8f, 0.0f );
        step( "Der Stein, der am n\xC3\xA4" "chsten an der Mitte liegt, punktet. Vier Ends mit je vier Steinen \xE2\x80\x93 viel Erfolg!",
              "The stone nearest the centre scores. Four ends of four stones \xE2\x80\x93 good luck!", "settle", "", 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

}   // namespace coldgold
