/**
 * @file Aerials.cpp
 * @brief Freestyle aerials: the tricks and their DD, the judges, the site, the jump's physics, the computer jumper,
 *        the camera, the HUD.
 * @author Rene Weller
 */
#include "Aerials.h"

#include "Achievements.h"
#include "Boards.h"
#include "Broadcast.h"
#include "Commentary.h"

#include "Lang.h"
#include "Physics.h"
#include "Props.h"
#include "Puff.h"
#include "Resort.h"
#include "ResultBoard.h"
#include "Rumble.h"
#include "Steam.h"

#include <cstdio>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;    ///< physics step (s)
constexpr float Mass = 72.0f;          ///< the aerialist with skis (kg)
constexpr float InrunDrag = 0.42f;     ///< Cd A in the inrun's crouch (m^2)
constexpr float AirDrag = 0.50f;       ///< Cd A in the air (m^2)
constexpr float ComHeight = 0.92f;     ///< the centre of mass above the boots, the body straight (m)
constexpr float FlickOn = 0.70f;       ///< the stick across beyond this: a flick (a twist)
constexpr float FlickOff = 0.40f;      ///< ... back inside this before the next one
constexpr float FlipHold = 0.55f;      ///< the stick back beyond this: the flip is held
constexpr float PopBest = -0.02f;      ///< the best pop: a moment before the lip (s)
constexpr float LandTime = 1.0f;       ///< seconds the landing's balance lasts

/**
 * @param[in] a  degrees
 * @return the same angle in -180 .. 180
 */
float wrap180( float a )
{
    a = std::fmod( a + 180.0f, 360.0f );
    if ( a < 0.0f ) a += 360.0f;
    return a - 180.0f;
}

/** @brief Inrun, approach, table, knoll, landing hill, transition, outrun, the counter-slope at its end (a venue's own slopes). */
void profileOf( const AerialSiteS &s, AerialKeyS *k )
{
    const float x7 = 12.0f + s.m_landLen;
    const AerialKeyS keys[12] = { { -96.0f, 0.0f },     { -87.0f, 0.0f },     { -82.0f, s.m_inSlope },  { -36.0f, s.m_inSlope },
                                  { -14.0f, 0.0f },     { 6.0f, 0.0f },       { 12.0f, s.m_landSlope }, { x7, s.m_landSlope },
                                  { x7 + 18.0f, 0.0f }, { 106.0f, 0.0f },     { 118.0f, -9.0f },        { 140.0f, -9.0f } };
    for ( int i = 0; i < 12; ++i ) k[i] = keys[i];
}

/**
 * @param[in] x  along
 * @return the snow's half width there (m)
 */
float halfWidth( float x )
{
    if ( x < -16.0f ) return 11.5f;
    if ( x < 6.0f ) return lerpf( 11.5f, 14.0f, smooth01( ( x + 16.0f ) / 10.0f ) );
    if ( x < 60.0f ) return lerpf( 14.0f, 17.0f, smooth01( ( x - 6.0f ) / 30.0f ) );
    return lerpf( 17.0f, 22.0f, smooth01( ( x - 60.0f ) / 20.0f ) );
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The tricks, their DD, the judges.

std::string trickCode( const AerialTrickS &t )
{
    std::string s = "b";
    for ( int k = 0; k < t.m_flips && k < 3; ++k )
    {
        const int n = t.m_twists[k];
        if ( n == 0 )
            s += t.m_shape[k] == ShapeE::TUCK ? "T" : t.m_shape[k] == ShapeE::PIKE ? "P" : "L";
        else
            s += n == 1 ? "F" : n == 2 ? "dF" : "tF";
    }
    return s;
}

std::string trickName( const AerialTrickS &t )
{
    std::string s;
    for ( int k = 0; k < t.m_flips && k < 3; ++k )
    {
        const int n = t.m_twists[k];
        if ( k > 0 ) s += "-";
        if ( n == 0 )
            s += t.m_shape[k] == ShapeE::TUCK ? "Tuck" : t.m_shape[k] == ShapeE::PIKE ? "Pike" : "Lay";
        else
            s += n == 1 ? "Full" : n == 2 ? "Double Full" : "Triple Full";
    }
    if ( t.m_flips == 1 ) s = "Back " + s;
    return s;
}

float trickDD( const AerialTrickS &t, bool female )
{
    // The FIS table (Aerial Jump Code and Degree of Difficulty Chart, 23 June 2023): the same for both sexes up to the
    // doubles, the women's three-flip tricks a little higher. Keyed by the code the judges write.
    struct RowS
    {
        const char *m_code;   ///< the FIS jump code
        float       m_men;    ///< DD men
        float       m_women;  ///< DD women
    };
    static const RowS table[] = { { "bL", 2.050f, 2.050f },    { "bF", 2.300f, 2.300f },    { "bdF", 2.900f, 2.900f },
                                  { "bLT", 2.600f, 2.600f },   { "bLF", 2.900f, 2.900f },   { "bFF", 3.150f, 3.150f },
                                  { "bFdF", 3.525f, 3.525f },  { "bLTF", 3.500f, 3.710f },  { "bLFF", 3.800f, 4.028f },
                                  { "bFFF", 4.050f, 4.293f },  { "bFdFF", 4.425f, 4.690f } };
    const std::string                    code = trickCode( t );
    for ( const RowS &r : table )
        if ( code == r.m_code ) return female ? r.m_women : r.m_men;
    return 2.050f;   // not in the table (no trick of the game): the back lay's
}

const std::vector<AerialTrickS> &aerialTricks()
{
    static const std::vector<AerialTrickS> tricks = [] {
        auto make = []( int flips, int t0, int t1, int t2, ShapeE s0 = ShapeE::LAYOUT, ShapeE s1 = ShapeE::LAYOUT ) {
            AerialTrickS t;
            t.m_flips = flips;
            t.m_twists[0] = t0;
            t.m_twists[1] = t1;
            t.m_twists[2] = t2;
            t.m_shape[0] = s0;
            t.m_shape[1] = s1;
            return t;
        };
        return std::vector<AerialTrickS>{ make( 1, 0, 0, 0 ),                                // back lay
                                          make( 1, 1, 0, 0 ),                                // back full
                                          make( 1, 2, 0, 0 ),                                // back double full
                                          make( 2, 0, 0, 0, ShapeE::LAYOUT, ShapeE::TUCK ),  // lay-tuck
                                          make( 2, 0, 1, 0 ),                                // lay-full
                                          make( 2, 1, 1, 0 ),                                // full-full
                                          make( 2, 1, 2, 0 ),                                // full-double full
                                          make( 3, 0, 0, 1, ShapeE::LAYOUT, ShapeE::TUCK ),  // lay-tuck-full
                                          make( 3, 0, 1, 1 ),                                // lay-full-full
                                          make( 3, 1, 1, 1 ),                                // full-full-full
                                          make( 3, 1, 2, 1 ) };                              // full-double full-full
    }();
    return tricks;
}

const KickerS &kickerFor( int flips )
{
    // The single, the double and the triple kicker side by side: higher and steeper the more flips they are for;
    // each athlete starts as high up the inrun as his kicker's speed asks.
    static const KickerS kickers[3] = { { 2.1f, 52.0f, 13.0f, 0.55f, -7.0f },
                                        { 3.0f, 62.0f, 14.0f, 0.76f, 0.0f },
                                        { 3.8f, 70.0f, 15.5f, 0.95f, 7.0f } };
    return kickers[std::clamp( flips, 1, 3 ) - 1];
}

KickerS kickerAt( int flips, const AerialSiteS &site )
{
    KickerS k = kickerFor( flips );
    k.m_height *= site.m_kickH;
    k.m_angle += site.m_kickA;
    return k;
}

float flipRate( float spin, ShapeE shape )
{
    static const float factor[3] = { 1.0f, 1.3f, 1.6f };
    return spin * 360.0f * factor[static_cast<int>( shape )];
}

void scoreAerial( AerialScoreS &s )
{
    s.m_high = 0;
    s.m_low = 0;
    for ( int j = 1; j < 5; ++j )
    {
        if ( s.m_marks[j].total() > s.m_marks[s.m_high].total() ) s.m_high = j;
        if ( s.m_marks[j].total() < s.m_marks[s.m_low].total() ) s.m_low = j;
    }
    if ( s.m_high == s.m_low ) s.m_low = ( s.m_high + 1 ) % 5;
    s.m_sum = 0.0f;
    for ( int j = 0; j < 5; ++j )
        if ( j != s.m_high && j != s.m_low ) s.m_sum += s.m_marks[j].total();
    s.m_points = s.m_sum * s.m_dd;
}

AerialScoreS judgeAerial( const AerialJumpS &j, float dd, Rng &rng, const KickerS *kicker )
{
    AerialScoreS s;
    s.m_dd = dd;
    const KickerS &k = kicker ? *kicker : kickerFor( std::max( j.m_done.m_flips, 1 ) );
    const float    vy = k.m_speed * std::sin( k.m_angle * DegToRad );
    const float    expected = vy * vy / ( 2.0f * Gravity );
    const float    heightQ = clampf( ( j.m_height - 0.6f * expected ) / ( 0.4f * expected ), 0.0f, 1.0f );
    // Air: the take-off and the height. Form: the twists in the middle of their flips, the flips in one go, the shapes
    // held, the body opened in time. Landing: the skis meeting the slope, the balance, a hand down, a fall.
    // Even a clean jump keeps a little back: the judges give a perfect ten rarely.
    const float air = 2.0f * ( 0.25f + 0.45f * j.m_pop + 0.25f * heightQ );
    float       form = 4.85f - 1.1f * j.m_twistTiming - 0.45f * j.m_breaks - 0.8f * j.m_shapeMix -
                 3.0f * std::max( 0.0f, 0.25f - j.m_openLead );
    if ( j.m_done.m_flips == 0 ) form = std::min( form, 1.5f );
    float landing = 2.92f - 1.6f * std::max( 0.0f, std::fabs( j.m_landError ) - 6.0f ) / 30.0f -
                    1.2f * std::max( 0.0f, std::fabs( j.m_twistError ) - 10.0f ) / 45.0f -
                    1.4f * std::max( 0.0f, j.m_balanceMax - 0.3f ) / 0.7f;
    if ( j.m_hand ) landing = std::min( landing, 1.3f );
    if ( j.m_fall )
    {
        landing = 0.3f;
        form = std::min( form, 3.5f );
    }
    auto mark = [&]( float v, float hi ) { return clampf( std::round( ( v + 0.07f * rng.normal() ) * 10.0f ) / 10.0f, 0.0f, hi ); };
    for ( int i = 0; i < 5; ++i )
    {
        s.m_marks[i].m_air = mark( air, 2.0f );
        s.m_marks[i].m_form = mark( form, 5.0f );
        s.m_marks[i].m_landing = mark( landing, 3.0f );
    }
    scoreAerial( s );
    return s;
}

float Aerials::rotationOf( float spin, ShapeE shape, float seconds, float after )
{
    // As step() turns the body: towards the held rate quickly, back to the open body's own when let go.
    float rate = OpenRate, angle = 0.0f;
    for ( float t = 0.0f; t < seconds + after; t += Step )
    {
        const float want = t < seconds ? flipRate( spin, shape ) : OpenRate;
        rate = approach( rate, want, want > rate ? 9.0f : 12.0f, Step );
        angle += rate * Step;
    }
    return angle;
}

int aerialPlaces()
{
    return static_cast<int>( aerialSites().size() );
}

std::string aerialPlaceName( int place )
{
    return aerialSites()[std::clamp( place, 0, aerialPlaces() - 1 )].m_name;
}

int aerialPlaceLight( int place )
{
    return aerialSites()[std::clamp( place, 0, aerialPlaces() - 1 )].m_light;
}

// ---------------------------------------------------------------------------------------------------------------------
// The site.

void Aerials::buildProfile()
{
    profileOf( m_site, m_keys );
    const int n = static_cast<int>( ( m_keys[11].m_x - m_x0 ) / 0.1f ) + 2;
    m_y.assign( n, 0.0f );
    float y = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        m_y[i] = y;
        y -= std::tan( slopeAt( m_x0 + i * 0.1f ) * DegToRad ) * 0.1f;
    }
    // The table (where the kickers stand) is the zero.
    const float zero = m_y[static_cast<int>( ( 0.0f - m_x0 ) / 0.1f )];
    for ( float &v : m_y ) v -= zero;
}

float Aerials::slopeAt( float x ) const
{
    const int count = 12;
    if ( x <= m_keys[0].m_x ) return m_keys[0].m_angle;
    for ( int i = 0; i + 1 < count; ++i )
        if ( x < m_keys[i + 1].m_x )
            return lerpf( m_keys[i].m_angle, m_keys[i + 1].m_angle,
                          smooth01( ( x - m_keys[i].m_x ) / ( m_keys[i + 1].m_x - m_keys[i].m_x ) ) );
    return m_keys[count - 1].m_angle;
}

float Aerials::groundY( float x ) const
{
    const float f = clampf( ( x - m_x0 ) / 0.1f, 0.0f, static_cast<float>( m_y.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_y[i], m_y[i + 1], f - i );
}

float Aerials::laneY( float x, const KickerS &k ) const
{
    // The kicker: a circular arc from the flat approach up to the lip's angle and height.
    const float th = k.m_angle * DegToRad;
    const float r = k.m_height / ( 1.0f - std::cos( th ) );
    const float xb = -r * std::sin( th );
    if ( x >= xb && x <= 0.0f )
    {
        const float u = x - xb;
        return r - std::sqrt( std::max( r * r - u * u, 0.0f ) );
    }
    return groundY( x );
}

float Aerials::laneSlope( float x, const KickerS &k ) const
{
    const float th = k.m_angle * DegToRad;
    const float r = k.m_height / ( 1.0f - std::cos( th ) );
    const float xb = -r * std::sin( th );
    if ( x >= xb && x <= 0.0f ) return -std::asin( clampf( ( x - xb ) / r, 0.0f, 1.0f ) ) * RadToDeg;
    return slopeAt( x );
}

float Aerials::terrainY( float x, float z ) const
{
    const float hw = halfWidth( x ) + 1.5f;
    const float a = std::fabs( z );
    const float y = groundY( clampf( x, m_x0, 139.0f ) );
    if ( a <= hw ) return y;
    const float d = a - hw;
    // Beside the snow the ground rises in banks; further out the hills of the valley, the inrun's hill behind.
    const float rise = 0.18f * d + 0.0035f * std::min( d, 260.0f ) * std::min( d, 260.0f );
    const float hills = ( fbm( x * 0.005f + 4.0f, z * 0.005f - 2.0f ) - 0.5f ) * 260.0f * smooth01( ( d - 60.0f ) / 400.0f );
    const float bumps = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 5.0f * smooth01( d / 15.0f );
    return y + rise + hills + bumps;
}

float Aerials::startFor( const KickerS &k ) const
{
    // The start that gives the kicker its speed at the lip: found by halving, the inrun run without the player.
    auto lipSpeed = [&]( float x0 )
    {
        float x = x0, v = 1.5f;
        for ( int i = 0; i < 20000 && x < 0.0f; ++i )
        {
            const float a = laneSlope( x, k ) * DegToRad;
            const float acc = Gravity * std::sin( a ) - SnowFriction * Gravity * std::cos( a ) -
                              0.5f * AirDensity * InrunDrag * v * v / Mass;
            v = std::max( v + acc * Step, 0.3f );
            x += v * std::cos( a ) * Step;
        }
        return v;
    };
    float lo = -86.0f, hi = -24.0f;
    for ( int i = 0; i < 24; ++i )
    {
        const float mid = 0.5f * ( lo + hi );
        if ( lipSpeed( mid ) > k.m_speed )
            lo = mid;
        else
            hi = mid;
    }
    return 0.5f * ( lo + hi );
}

std::string Aerials::venueName() const
{
    return m_site.m_name;
}

float aerialComputerPoints( const FsAthleteS &a, int round, Rng &rng, std::string &what, bool female )
{
    // The trick by the athlete's level (the finals ask for a little more), the judges' sum by its
    // level and the day, now and then a fall.
    static const int men[5][2] = { { 5, 4 }, { 6, 5 }, { 7, 8 }, { 8, 9 }, { 9, 10 } };
    static const int women[5][2] = { { 1, 3 }, { 4, 3 }, { 4, 5 }, { 5, 6 }, { 6, 8 } };
    const int        tier = std::clamp( static_cast<int>( ( a.m_level - 0.60f ) / 0.09f ), 0, 4 );
    const int        which = round > 0 || rng.uniform() < 0.4f ? 1 : 0;
    const AerialTrickS &t = aerialTricks()[( female ? women : men )[tier][which]];
    what = trickCode( t );
    float sum = 18.5f + 9.0f * a.m_level + 1.3f * rng.normal();
    if ( rng.uniform() < 0.08f + 0.03f * round ) sum = rng.range( 8.0f, 14.0f );
    return trickDD( t, female ) * clampf( sum, 6.0f, 29.4f );
}

Aerials::Aerials( int place )
{
    m_place = std::clamp( place, 0, aerialPlaces() - 1 );
    m_site = aerialSites()[m_place];
    buildProfile();
}

Aerials::Aerials( SportContextS &c, int place ) : Aerials( place )
{
    m_resort = &resortByKey( m_site.m_resort );
    m_light = resortLight( *m_resort, weatherOf( c, m_site.m_light ) );
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_launch.m_difficulty >= 0 ? c.m_launch.m_difficulty : c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_eventMode = c.m_event;
    m_final = c.m_event && c.m_quick == 2;
    m_closeup = c.m_launch.m_closeup;
    m_drill = c.m_drill;
    if ( m_drill ) m_players = 1;
    m_humanCtl = !m_demo && !m_drill;
    m_assistTwist = assist( c, AssistE::SECOND );
    m_assistLand = assist( c, AssistE::LAND );
    m_tutorialOn = c.m_tutorial && !m_eventMode && m_players == 1;
    m_rng = Rng( 3141u + static_cast<unsigned>( GetTime() * 1000.0 ) * ( m_demo ? 0u : 1u ) + m_place * 7u );
    if ( c.m_weatherSeed ) m_rng = Rng( c.m_weatherSeed + m_place * 7u );   // a day's challenge: the same field
    buildMeshes( c.m_settings.m_graphics );
    m_body.load();
    {
        // The kiss and cry at the end of the outrun, past the stands before the scoreboard, looking back up the hill.
        const float x = 120.5f, z = -( halfWidth( x ) - 4.0f );
        m_kiss.place( { x, terrainY( x, z ), z }, { -1.0f, 0.0f, 0.35f }, 23u + static_cast<unsigned>( m_place ) * 3u,
                      []( const void *h, float x, float z ) { return static_cast<const Aerials *>( h )->terrainY( x, z ); },
                      this );
    }
    // The trick called last time here.
    m_pick = std::clamp( static_cast<int>( c.m_settings.stat( "aerials_pick" ) ), 0, static_cast<int>( aerialTricks().size() ) - 1 );
    if ( m_demo ) m_pick = 8;
    if ( m_tutorialOn && !m_demo ) m_pick = 1;   // the back full: it has a twist to hold for
    if ( m_drill ) m_pick = 0;   // the single back flip in the layout: the simplest trick, so only the opening counts
    newEvent();
    if ( m_drill ) drillStart();
}

Aerials::~Aerials()
{
    for ( Mesh *m : { &m_snow, &m_sides, &m_far, &m_trees, &m_props, &m_kickers, &m_lamps, &m_marks, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_body.unload();
    m_kiss.unload();
}

void Aerials::dress( int human )
{
    // Player one in the look chosen (or red), player two in blue: bright suits, white helmets as the aerialists wear.
    const Color main = human == 0 ? Color{ 214, 34, 46, 255 } : Color{ 30, 92, 214, 255 };
    m_outfit.m_suitA = main;
    m_outfit.m_suitB = { 250, 250, 250, 255 };
    m_outfit.m_suitC = scaleColor( main, 0.55f );
    m_outfit.m_helmet = { 240, 240, 244, 255 };
    m_outfit.m_skis = human == 0 ? Color{ 250, 200, 40, 255 } : Color{ 240, 240, 245, 255 };
    m_outfit.m_female = m_female;
    m_outfit.m_alpine = true;
}

void Aerials::newEvent()
{
    // The Olympic format: two qualification jumps (the better counts), twelve to final 1, six to final 2.
    std::vector<FsRoundS> rounds = { { "Qualifikation", "Qualification", 2, 0 },
                                     { "Finale 1", "Final 1", 1, 12 },
                                     { "Finale 2", "Final 2", 1, 6 } };
    if ( m_final ) rounds = { { "Finale", "Final", 2, 0 } };
    const bool female = m_female;
    m_event.start( rounds, 20, m_players, female, m_difficulty, static_cast<unsigned>( m_rng.next() ),
                   [female]( const FsAthleteS &a, int round, Rng &rng, std::string &what )
                   { return aerialComputerPoints( a, round, rng, what, female ); } );
    m_human = std::max( m_event.humanUp(), 0 );
    toTop();
}

void Aerials::toTop()
{
    m_phase = PhaseE::PICK;
    m_phaseTime = 0.0f;
    m_human = std::max( m_event.humanUp(), 0 );
    m_jumpRound = m_event.round();
    m_jumpAttempt = m_event.attempt();
    dress( m_human );
    // The announcer: the start number and the nation (once, however often the kicker is changed).
    const int me = m_event.athleteOf( m_human );
    if ( me >= 0 && me < static_cast<int>( m_event.field().size() ) && !m_drill )
        commentary().startNumber( me + 1, m_event.field()[me].m_nation );
    if ( m_demo )
    {
        // The demo calls more in the finals.
        if ( !m_drill ) m_pick = m_event.round() == 0 ? 8 : m_event.round() == 1 ? 9 : 10;
        m_demoPop = 0.010f * m_rng.normal();
    }
    m_trick = aerialTricks()[m_pick];
    const KickerS k = kick( m_trick.m_flips );
    m_laneZ = k.m_z;
    m_startX = startFor( k );
    m_s = m_startX;
    m_v = 0.0f;
    m_pos = { m_s, laneY( m_s, k ), m_laneZ };
    m_vel = { 0, 0, 0 };
    m_flip = 0.0f;
    m_flipRate = 0.0f;
    m_twist = 0.0f;
    m_twistGoal = 0.0f;
    m_shape = ShapeE::LAYOUT;
    m_shapeBlend[0] = 1.0f;
    m_shapeBlend[1] = m_shapeBlend[2] = 0.0f;
    m_flipping = false;
    m_popped = false;
    m_popAt = -1.0f;
    m_crouch = 0.0f;
    m_airTime = 0.0f;
    m_openAt = -1.0f;
    m_bal = m_side = 0.0f;
    m_absorb = 0.0f;
    m_jump = AerialJumpS{};
    m_twistCount = 0;
    for ( auto &row : m_shapeLog )
        for ( float &t : row ) t = 0.0f;
    m_flickArmed = true;
    m_popPending = false;
    m_lipTime = 0.0f;
    for ( int &f : m_autoFlicks ) f = 0;
    m_slide = 0.0f;
    m_kissT = -1.0f;
    m_body.tumble().stop();
    m_body.cheer().stop();
    m_body.seated( false );
    m_newBest = false;
    m_camCut = true;
    m_openCmd = false;
    m_popTapped = false;
    m_popVerdict = CueVerdictE::NONE;
    m_openVerdict = CueVerdictE::NONE;
    m_popAge = m_openAge = 9.0f;
}

void Aerials::drillStart()
{
    // A second and a bit before the lip at the kicker's speed: the computer has done the inrun.
    toTop();
    m_trick = aerialTricks()[0];
    const KickerS k = kick( m_trick.m_flips );
    m_phase = PhaseE::INRUN;
    m_phaseTime = 0.0f;
    m_v = k.m_speed;
    m_s = -1.15f * k.m_speed;
    m_pos = { m_s, laneY( m_s, k ), m_laneZ };
    m_drillJudged = false;
    m_drillOpen = false;
    m_drillSawBack = false;
}

void Aerials::drillHand( const InputS &in, float &back, float &side, bool &tuck, bool &pike, bool &pop )
{
    // The computer's hands for the pop and the landing's balance (and for the whole jump in the demo).
    float b = 0.0f, sd = 0.0f;
    bool  t = false, p = false;
    autopilot( b, sd, t, p, pop );
    back = side = 0.0f;
    tuck = pike = false;
    if ( m_demo )
    {
        back = b;
        side = sd;
        tuck = t;
        pike = p;
        return;
    }
    if ( m_phase == PhaseE::LAND )
    {
        back = b;
        side = sd;
    }
    else if ( m_phase == PhaseE::AIR )
    {
        // The flip is held from the lip; opening up is the player's: a tap of the action button as the ring closes.
        if ( !m_drillOpen && in.m_jump.m_action && m_airTime > 0.3f ) m_drillOpen = true;
        back = m_drillOpen ? 0.0f : 1.0f;
    }
}

void Aerials::updateDrill( SportContextS &c, bool action, float dt )
{
    // The summary waits for a press (the demo presses by itself); else a look at the verdict, then the next try.
    (void)c;
    if ( m_book.m_summary )
    {
        m_book.tick( dt );
        if ( ( action || ( m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
        {
            m_book.restart();
            drillStart();
        }
        return;
    }
    if ( m_book.tick( dt ) ) drillStart();
}

DrillTryS judgeLandingDrill( const AerialJumpS &j )
{
    // The skis against the slope at the touchdown: inside the judges' six degrees is perfect; the sign says whether the
    // body opened up too late (it turned on past the slope) or too early.
    const float e = j.m_landError;
    DrillTryS   t;
    t.m_value = std::fabs( e );
    t.m_perfect = std::fabs( e ) <= 6.0f;
    t.m_quality = clampf( 1.0f - std::fabs( e ) / 40.0f, 0.0f, 1.0f );
    if ( t.m_perfect )
        t.m_text = std::string( L( "Ski parallel zum Hang  \xC2\xB7  ", "Skis parallel to the slope  \xC2\xB7  " ) ) + number( std::fabs( e ), 0 ) + "\xC2\xB0";
    else
        t.m_text = std::string( e > 0.0f ? L( "Zu sp\xC3\xA4t ge\xC3\xB6" "ffnet: ", "Opened too late: " ) : L( "Zu fr\xC3\xBCh ge\xC3\xB6" "ffnet: ", "Opened too early: " ) ) +
                   number( std::fabs( e ), 0 ) + ( e > 0.0f ? L( "\xC2\xB0 \xC3\xBC" "berdreht", "\xC2\xB0 over-rotated" ) : L( "\xC2\xB0 unterdreht", "\xC2\xB0 under-rotated" ) );
    if ( j.m_fall ) t.m_text = std::string( L( "Sturz  \xC2\xB7  ", "Fall  \xC2\xB7  " ) ) + t.m_text;
    return t;
}

DrillTryS Aerials::simulateDrill( float late )
{
    Aerials a( 0 );
    a.m_rng = Rng( 7u );
    a.m_pick = 0;
    a.m_trick = aerialTricks()[0];
    a.m_demo = true;
    a.m_difficulty = 1;
    const KickerS k = a.kick( a.m_trick.m_flips );
    a.m_laneZ = k.m_z;
    a.m_v = k.m_speed;
    a.m_s = -1.15f * k.m_speed;
    a.m_pos = { a.m_s, a.laneY( a.m_s, k ), a.m_laneZ };
    a.m_phase = PhaseE::INRUN;
    float rightAt = -1.0f;   // when the computer would open up
    for ( int i = 0; i < 240 * 20 && !a.m_landedNow; ++i )
    {
        if ( a.m_phase == PhaseE::AIR ) a.predict();
        float back = 0.0f, side = 0.0f;
        bool  tuck = false, pike = false, pop = false;
        a.autopilot( back, side, tuck, pike, pop );
        if ( a.m_phase == PhaseE::AIR )
        {
            if ( rightAt < 0.0f && a.m_airTime > 0.08f && back < FlipHold ) rightAt = a.m_airTime;
            if ( a.m_airTime <= 0.08f || late < -1.0f || rightAt < 0.0f || a.m_airTime < rightAt + late ) back = 1.0f;
        }
        a.step( back, side, tuck, pike, pop );
    }
    return judgeLandingDrill( a.m_jump );
}

void Aerials::push()
{
    m_phase = PhaseE::INRUN;
    m_phaseTime = 0.0f;
    m_v = 1.5f;
    m_trick = aerialTricks()[m_pick];
}

// ---------------------------------------------------------------------------------------------------------------------
// The jump.

namespace
{

/**
 * @param[in] x  along the lane
 * @param[in] k  the kicker
 * @return metres along the snow to its lip
 */
float toLip( float x, const KickerS &k )
{
    const float th = k.m_angle * DegToRad;
    const float r = k.m_height / ( 1.0f - std::cos( th ) );
    const float xb = -r * std::sin( th );
    if ( x < xb ) return xb - x + r * th;
    return r * ( th - std::asin( clampf( ( x - xb ) / r, 0.0f, 1.0f ) ) );
}

/**
 * @brief How good a pop was.
 * @param[in] error       its moment against the best (s)
 * @param[in] difficulty  0 .. 2: how wide the ring's windows are
 * @return 0 .. 1
 */
float popQuality( float error, int difficulty )
{
    // The ring's verdicts as a number: perfect is the whole of it, good gives up to half again, a miss is a weak take-off.
    const CueWindowS w = cueWindow( difficulty );
    const float      e = std::fabs( error );
    if ( e <= w.m_perfect ) return 1.0f;
    if ( e <= w.m_good ) return lerpf( 1.0f, 0.62f, ( e - w.m_perfect ) / ( w.m_good - w.m_perfect ) );
    return 0.35f * std::exp( -( e - w.m_good ) / 0.12f );
}

}   // namespace

float Aerials::flipWanted() const
{
    // The skis parallel to the slope below: the trick's flips, less the slope's angle.
    const float x = std::max( m_pos.x + m_vel.x * m_toLand, 12.0f );
    return 360.0f * m_trick.m_flips - slopeAt( x );
}

float Aerials::flipIfOpened() const
{
    // The rate falls back to the open body's own (as step() lets it), then turns on at that until the snow.
    const float t = m_toLand;
    const float fall = 1.0f / 12.0f;
    const float extra = ( m_flipRate - OpenRate ) * fall * ( 1.0f - std::exp( -t / fall ) );
    return m_flip + OpenRate * t + extra;
}

int Aerials::flipIndex() const
{
    const float per = ( flipWanted() - m_flip0 ) / std::max( m_trick.m_flips, 1 );
    return std::clamp( static_cast<int>( ( m_flip - m_flip0 ) / std::max( per, 1.0f ) ), 0, std::max( m_trick.m_flips - 1, 0 ) );
}

float Aerials::flipShare() const
{
    const float per = ( flipWanted() - m_flip0 ) / std::max( m_trick.m_flips, 1 );
    const float u = ( m_flip - m_flip0 ) / std::max( per, 1.0f );
    return clampf( u - static_cast<float>( flipIndex() ), 0.0f, 1.0f );
}

void Aerials::takeOff()
{
    const KickerS k = kick( m_trick.m_flips );
    float          angle = k.m_angle;
    m_jump = AerialJumpS{};
    if ( m_popped )
    {
        // Popped on the kicker: early, the athlete leaves before its steepest part (flatter, lower).
        const float err = m_popAt - PopBest;
        angle -= 10.0f * clampf( -err / 0.25f, 0.0f, 1.0f );
        m_jump.m_pop = popQuality( err, m_difficulty );
        m_jump.m_popOffset = m_popAt;
    }
    else
        m_popPending = true;
    const float a = angle * DegToRad;
    m_vel = { m_v * std::cos( a ), m_v * std::sin( a ), 0.0f };
    if ( m_popped ) m_vel.y += 1.2f * m_jump.m_pop - 0.4f;
    // The body leaves square to the lip, turning back with the kicker's curve (the start of every flip).
    const float r = k.m_height / ( 1.0f - std::cos( k.m_angle * DegToRad ) );
    m_flip = angle;
    m_flip0 = angle;
    m_flipRate = std::max( OpenRate, 0.3f * m_v / r * RadToDeg );
    m_pos = { -ComHeight * std::sin( a ), k.m_height + ComHeight * std::cos( a ), m_laneZ };
    m_phase = PhaseE::AIR;
    m_phaseTime = 0.0f;
    m_airTime = 0.0f;
    m_lipTime = 0.0f;
    m_openCmd = false;
    m_openAt = -1.0f;
    m_flipping = false;
    m_flickArmed = true;
    m_toLand = 3.0f;
}

void Aerials::touchDown()
{
    const float a = slopeAt( m_pos.x );
    const float ar = a * DegToRad;
    // The flips done: the nearest whole number to the skis meeting the slope; the error is how far off they are.
    const int flips = std::clamp( static_cast<int>( std::floor( ( m_flip + a + 180.0f ) / 360.0f ) ), 0, 3 );
    m_jump.m_landError = wrap180( m_flip + a );
    m_jump.m_twistError = wrap180( m_twist );
    m_jump.m_airTime = m_airTime;
    m_jump.m_openLead = m_flipping ? 0.0f : m_openAt < 0.0f ? m_airTime : m_airTime - m_openAt;
    // The trick flown: the twists by the flip they were half done in, the shapes held most in each flip.
    AerialTrickS done;
    done.m_flips = flips;
    if ( flips > 0 )
    {
        const float per = ( 360.0f * flips - a - m_flip0 ) / flips;
        for ( int i = 0; i < m_twistCount; ++i )
        {
            const float u = ( m_twistMid[i] - m_flip0 ) / std::max( per, 1.0f );
            const int   kf = std::clamp( static_cast<int>( std::floor( u ) ), 0, flips - 1 );
            ++done.m_twists[kf];
            m_jump.m_twistTiming += std::max( 0.0f, std::fabs( u - kf - 0.5f ) - 0.18f );
        }
        for ( int kf = 0; kf < flips; ++kf )
        {
            float      sum[3] = { 0, 0, 0 };
            const int  b0 = std::clamp( static_cast<int>( kf * per / 15.0f ), 0, 89 );
            const int  b1 = std::clamp( static_cast<int>( ( kf + 1 ) * per / 15.0f ), b0 + 1, 90 );
            for ( int b = b0; b < b1; ++b )
                for ( int s = 0; s < 3; ++s ) sum[s] += m_shapeLog[b][s];
            const float total = sum[0] + sum[1] + sum[2];
            int         most = 0;
            for ( int s = 1; s < 3; ++s )
                if ( sum[s] > sum[most] ) most = s;
            done.m_shape[kf] = static_cast<ShapeE>( most );
            if ( total > 0.0f ) m_jump.m_shapeMix += 1.0f - sum[most] / total;
            done.m_twists[kf] = std::min( done.m_twists[kf], 3 );
        }
    }
    m_jump.m_done = done;
    // Onto the slope: the speed along it goes on, the legs take the rest.
    const Vector3 along = { std::cos( ar ), -std::sin( ar ), 0.0f };
    const Vector3 normal = { std::sin( ar ), std::cos( ar ), 0.0f };
    const float   into = -Vector3DotProduct( m_vel, normal );
    m_v = std::max( Vector3DotProduct( m_vel, along ), 2.0f );
    m_s = m_pos.x;
    m_pos = { m_s, groundY( m_s ), m_laneZ };
    m_absorb = clampf( into / 10.0f, 0.4f, 1.0f );
    m_landedNow = true;
    // (COLDGOLD_FALL: every landing a fall, to look at the falls.)
    const bool fall = flips == 0 || std::fabs( m_jump.m_landError ) > 55.0f || std::fabs( m_jump.m_twistError ) > 75.0f ||
                      tumbleForcedAt() >= 0.0f;
    m_phaseTime = 0.0f;
    if ( fall )
    {
        m_jump.m_fall = true;
        m_jump.m_balanceMax = 1.5f;
        m_phase = PhaseE::OUTRUN;
        m_slide = 1.0f;
        judge();
        return;
    }
    m_jump.m_landed = true;
    m_bal = m_jump.m_landError / 42.0f + 0.04f * m_rng.normal();
    m_side = m_jump.m_twistError / 55.0f + 0.04f * m_rng.normal();
    m_phase = PhaseE::LAND;
}

void Aerials::step( float back, float side, bool tuck, bool pike, bool pop )
{
    const KickerS k = kick( m_trick.m_flips );
    switch ( m_phase )
    {
    case PhaseE::INRUN:
    {
        const float a = laneSlope( m_s, k ) * DegToRad;
        const float acc = Gravity * std::sin( a ) - SnowFriction * Gravity * std::cos( a ) -
                          0.5f * AirDensity * InrunDrag * m_v * m_v / Mass;
        m_v = std::max( m_v + acc * Step, 0.3f );
        // A pop counts while the ring is open (an earlier press is not taken for one).
        const float ahead = toLip( m_s, k ) / std::max( m_v, 1.0f );
        if ( pop && !m_popped && ahead < cueWindow( m_difficulty ).m_open )
        {
            m_popped = true;
            m_popAt = -ahead;
        }
        m_s += m_v * std::cos( a ) * Step;
        m_pos = { m_s, laneY( m_s, k ), m_laneZ };
        // Down into the kicker's curve the legs give, then they extend with the pop.
        const float want = m_popped ? 0.0f : ahead < 0.9f ? 0.85f : 0.45f;
        m_crouch = approach( m_crouch, want, m_popped ? 14.0f : 6.0f, Step );
        if ( m_s >= 0.0f ) takeOff();
        break;
    }
    case PhaseE::AIR:
    {
        m_airTime += Step;
        m_lipTime += Step;
        // A late pop, still on the lip's edge; none at all after it.
        if ( m_popPending && ( pop || m_lipTime > 0.15f ) )
        {
            const float err = pop ? m_lipTime - PopBest : 1.0f;
            m_jump.m_pop = popQuality( err, m_difficulty ) * 0.85f;
            m_jump.m_popOffset = pop ? m_lipTime : 0.3f;
            m_vel.y += 1.2f * m_jump.m_pop - 0.6f;
            m_flipRate += 25.0f * ( 1.0f - m_jump.m_pop );   // kicked back by the lip
            m_popPending = false;
            m_popped = true;
        }
        const float sp = Vector3Length( m_vel );
        m_vel = m_vel + ( Vector3{ 0.0f, -Gravity, 0.0f } - m_vel * ( 0.5f * AirDensity * AirDrag * sp / Mass ) ) * Step;
        m_pos = m_pos + m_vel * Step;
        m_jump.m_height = std::max( m_jump.m_height, m_pos.y - ComHeight - k.m_height );
        // The shape: the tuck by the action held, the pike by the second button; straight otherwise.
        m_shape = tuck ? ShapeE::TUCK : pike ? ShapeE::PIKE : ShapeE::LAYOUT;
        const bool hold = back > FlipHold;
        if ( hold != m_flipping )
        {
            if ( !hold )
                m_openAt = m_airTime;
            else if ( m_openAt >= 0.0f && std::cos( m_flip * DegToRad ) < 0.0f )
                ++m_jump.m_breaks;   // stopped upside down and started again
            m_flipping = hold;
        }
        // The flip: the held shape's rate, or the open body's own, a little more or less with the stick.
        const float want = hold ? flipRate( k.m_spin, m_shape ) : OpenRate + 75.0f * clampf( back, -1.0f, FlipHold );
        m_flipRate = approach( m_flipRate, want, want > m_flipRate ? 9.0f : 12.0f, Step );
        m_flip += m_flipRate * Step;
        if ( hold )
        {
            const int b = std::clamp( static_cast<int>( ( m_flip - m_flip0 ) / 15.0f ), 0, 89 );
            m_shapeLog[b][static_cast<int>( m_shape )] += Step;
        }
        for ( int s = 0; s < 3; ++s )
        {
            const bool on = hold ? s == static_cast<int>( m_shape ) : s == 0;
            m_shapeBlend[s] = approach( m_shapeBlend[s], on ? 1.0f : 0.0f, 11.0f, Step );
        }
        // Twists: a flick of the stick asks for one full twist that way; it turns while the body is straight.
        if ( std::fabs( side ) < FlickOff ) m_flickArmed = true;
        if ( m_flickArmed && std::fabs( side ) > FlickOn && m_airTime > 0.05f )
        {
            m_twistGoal += side > 0.0f ? -360.0f : 360.0f;
            m_flickArmed = false;
        }
        if ( m_shapeBlend[0] > 0.6f )
        {
            const float before = m_twist;
            m_twist += clampf( m_twistGoal - m_twist, -TwistRate * Step, TwistRate * Step );
            // Half a twist done: the moment the judges see it in its flip.
            const float h0 = std::floor( std::fabs( before ) / 360.0f + 0.5f ), h1 = std::floor( std::fabs( m_twist ) / 360.0f + 0.5f );
            if ( h1 > h0 && m_twistCount < 12 ) m_twistMid[m_twistCount++] = m_flip;
        }
        // The snow: the centre of mass as high over it as the straight body; a short one on the table too.
        const float gx = m_pos.x;
        const float d = ( m_pos.y - groundY( gx ) ) * std::cos( slopeAt( gx ) * DegToRad );
        if ( m_vel.y < 0.0f && ( ( gx > 2.0f && d <= ComHeight ) || d <= ComHeight * 0.8f ) ) touchDown();
        break;
    }
    case PhaseE::LAND:
    {
        // Holding the landing: the lean grows by itself; the stick holds against it.
        static const float grow[3] = { 0.8f, 1.3f, 1.8f };
        const float        lambda = grow[std::clamp( m_difficulty, 0, 2 )];
        m_bal += ( lambda * m_bal + 2.6f * back ) * Step;
        m_side += ( lambda * m_side + 2.6f * side ) * Step;
        const float worst = std::max( std::fabs( m_bal ), std::fabs( m_side ) );
        m_jump.m_balanceMax = std::max( m_jump.m_balanceMax, worst );
        if ( worst > 1.0f )
        {
            if ( !m_jump.m_hand )
            {
                // A hand into the snow catches it once.
                m_jump.m_hand = true;
                m_bal *= 0.5f;
                m_side *= 0.5f;
            }
            else
            {
                m_jump.m_fall = true;
                m_jump.m_landed = false;
                m_slide = 1.0f;
                m_phase = PhaseE::OUTRUN;
                m_phaseTime = 0.0f;
                judge();
                break;
            }
        }
        [[fallthrough]];
    }
    case PhaseE::OUTRUN:
    {
        // Along the snow: the slope, the friction, a snowplough after the transition; a fall slides and stops sooner.
        const float a = slopeAt( m_s ) * DegToRad;
        float       acc = Gravity * std::sin( a ) - SnowFriction * Gravity * std::cos( a ) -
                    0.5f * AirDensity * InrunDrag * m_v * m_v / Mass;
        if ( m_s > 62.0f ) acc -= 2.6f;
        if ( m_slide > 0.0f ) acc -= 3.5f;
        m_v = std::max( m_v + acc * Step, 0.0f );
        m_s += m_v * std::cos( a ) * Step;
        m_pos = { m_s, groundY( m_s ), m_laneZ };
        m_absorb = approach( m_absorb, 0.0f, 2.2f, Step );
        if ( m_phase == PhaseE::LAND && m_phaseTime >= LandTime )
        {
            m_phase = PhaseE::OUTRUN;
            m_phaseTime = 0.0f;
            judge();
        }
        break;
    }
    default: break;
    }
}

// The computer's hands; a human's are these too, with the three things he decides held back: the pop (his tap at the
// take-off ring), the twists (his hold, unless they are automatic) and the opening up (his tap at the landing ring,
// unless it is automatic). The shapes, the flips and the landing's balance are the athlete's own.
void Aerials::autopilot( float &back, float &side, bool &tuck, bool &pike, bool &pop )
{
    back = side = 0.0f;
    tuck = pike = pop = false;
    const KickerS k = kick( m_trick.m_flips );
    switch ( m_phase )
    {
    case PhaseE::INRUN:
        // The pop just before the lip (the demo's own small error); a human taps it himself.
        if ( !m_humanCtl ) pop = toLip( m_s, k ) / std::max( m_v, 1.0f ) <= -PopBest + m_demoPop;
        break;
    case PhaseE::AIR:
    {
        if ( m_airTime < 0.08f ) break;
        const int kf = flipIndex();
        // Flip until opening now lands the skis on the slope, then steer the open body's last degrees.
        const float need = flipWanted() - flipIfOpened();
        const bool  opened = m_openAt >= 0.0f;
        // A human opens up when he taps (or the help does it at the right moment); the body opens by itself just before
        // the snow, so the flip does not go on through the touchdown.
        if ( m_humanCtl && !m_openCmd && ( ( m_assistLand && need <= 2.0f ) || m_toLand < 0.10f ) ) m_openCmd = true;
        const bool wantOpen = m_humanCtl ? m_openCmd : need <= 2.0f;
        if ( !opened && !wantOpen )
        {
            back = 1.0f;
            const ShapeE s = m_trick.m_twists[kf] > 0 ? ShapeE::LAYOUT : m_trick.m_shape[kf];
            tuck = s == ShapeE::TUCK;
            pike = s == ShapeE::PIKE;
            // The twists of this flip, their middle at its middle.
            const int n = m_trick.m_twists[kf];
            if ( n > 0 && m_autoFlicks[kf] < n )
            {
                const float flipTime = ( flipWanted() - m_flip0 ) / m_trick.m_flips / flipRate( k.m_spin, ShapeE::LAYOUT );
                const float share = ( 360.0f / TwistRate ) / std::max( flipTime, 0.1f );
                const float start = 0.5f - n * share * 0.5f + m_autoFlicks[kf] * share;
                const bool  idle = std::fabs( m_twistGoal - m_twist ) < 20.0f;
                const bool  allowed = !m_humanCtl || m_assistTwist || m_gateHold;
                if ( flipShare() >= start - 0.02f && idle && m_flickArmed && allowed )
                {
                    side = -1.0f;
                    ++m_autoFlicks[kf];
                }
            }
        }
        else
            back = clampf( need / 25.0f, -1.0f, FlipHold - 0.05f );
        break;
    }
    case PhaseE::LAND:
        back = clampf( -1.6f * m_bal, -1.0f, 1.0f );
        side = clampf( -1.6f * m_side, -1.0f, 1.0f );
        break;
    default: break;
    }
}

void Aerials::judge()
{
    const float dd = m_jump.m_done.m_flips > 0 ? trickDD( m_jump.m_done, m_female ) : 1.0f;
    m_score = judgeAerial( m_jump, dd, m_rng );
    m_judged = true;
    ++m_jumps;
}

AerialJumpS Aerials::simulate( const AerialTrickS &trick, float skill, unsigned seed )
{
    return simulateAt( 0, trick, skill, seed );
}

AerialJumpS Aerials::simulateAt( int place, const AerialTrickS &trick, float skill, unsigned seed )
{
    Aerials a( place );
    a.m_rng = Rng( seed );
    a.m_pick = 0;
    a.m_trick = trick;
    a.m_demo = true;
    a.m_difficulty = 1;
    const KickerS k = a.kick( trick.m_flips );
    a.m_laneZ = k.m_z;
    a.m_startX = a.startFor( k );
    a.m_s = a.m_startX;
    a.m_phase = PhaseE::INRUN;
    a.m_v = 1.5f;
    a.m_demoPop = ( 1.0f - clampf( skill, 0.0f, 1.0f ) ) * 0.06f * a.m_rng.normal();
    for ( int i = 0; i < 240 * 30 && a.m_phase != PhaseE::OUTRUN; ++i )
    {
        if ( a.m_phase == PhaseE::AIR ) a.predict();
        float back = 0.0f, side = 0.0f;
        bool  tuck = false, pike = false, pop = false;
        a.autopilot( back, side, tuck, pike, pop );
        a.step( back, side, tuck, pike, pop );
        if ( a.m_phase == PhaseE::LAND ) a.m_phaseTime += Step;
    }
    return a.m_jump;
}

float Aerials::startOf( int place, int flips )
{
    Aerials a( place );
    return a.startFor( a.kick( flips ) );
}

AerialJumpS Aerials::simulateHuman( int place, const AerialTrickS &trick, const AerialHumanS &h, int difficulty, unsigned seed )
{
    // The same hands as the frame's: the computer's, with the take-off, the twists and the opening up decided by the
    // human (taps where the rings are, a little off; the button held while the twists are due).
    Aerials a( place );
    a.m_rng = Rng( seed );
    a.m_pick = 0;
    a.m_trick = trick;
    a.m_demo = false;
    a.m_humanCtl = true;
    a.m_assistTwist = h.m_assistTwist;
    a.m_assistLand = h.m_assistLand;
    a.m_difficulty = std::clamp( difficulty, 0, 2 );
    const KickerS k = a.kick( trick.m_flips );
    a.m_laneZ = k.m_z;
    a.m_startX = a.startFor( k );
    a.m_s = a.m_startX;
    a.m_phase = PhaseE::INRUN;
    a.m_v = 1.5f;
    const CueWindowS win = cueWindow( a.m_difficulty );
    int              wanted = 0;
    for ( int t : trick.m_twists ) wanted += t;
    bool popDone = false;
    for ( int i = 0; i < 240 * 30 && a.m_phase != PhaseE::OUTRUN; ++i )
    {
        if ( a.m_phase == PhaseE::AIR ) a.predict();
        float back = 0.0f, side = 0.0f;
        bool  tuck = false, pike = false, pop = false;
        if ( h.m_plays )
        {
            // The take-off tap, this long after the ring's beat; the hold from then on until the twists are all done.
            if ( a.m_phase == PhaseE::INRUN && !popDone && a.untilLip() <= -h.m_popErr && a.untilLip() < win.m_open )
            {
                popDone = true;
                a.m_popTapped = true;
                a.m_popVerdict = cueJudge( a.untilLip(), win );
                a.m_popWait = true;
            }
            else if ( a.m_phase == PhaseE::AIR && a.m_popPending && !popDone && a.m_lipTime >= h.m_popErr )
            {
                popDone = true;
                a.m_popTapped = true;
                a.m_popWait = true;
            }
            const bool twistsDone = static_cast<int>( std::fabs( a.m_twistGoal ) / 360.0f + 0.5f ) >= wanted;
            a.m_gateHold = h.m_holds && popDone && a.m_airTime >= h.m_holdLate && !twistsDone;
            if ( a.m_phase == PhaseE::AIR && a.m_openAt < 0.0f && !a.m_openCmd && !a.m_assistLand && a.m_airTime > 0.3f )
            {
                const float until = a.untilOpen();
                if ( until < win.m_lead + 0.25f && until <= -h.m_openErr )
                {
                    a.m_openVerdict = cueJudge( until, win );
                    a.m_openCmd = true;
                }
            }
        }
        a.autopilot( back, side, tuck, pike, pop );
        a.step( back, side, tuck, pike, a.m_popWait );
        a.m_popWait = false;
        if ( a.m_phase == PhaseE::LAND ) a.m_phaseTime += Step;
    }
    a.m_jump.m_popVerdict = a.m_popVerdict;
    a.m_jump.m_openVerdict = a.m_openVerdict;
    return a.m_jump;
}

void Aerials::predict()
{
    // The centre of mass flies on (without drag; close enough for a second or two) until the body would touch.
    Vector3 p = m_pos, v = m_vel;
    float   t = 0.0f;
    for ( int i = 0; i < 500; ++i )
    {
        const float d = ( p.y - groundY( p.x ) ) * std::cos( slopeAt( p.x ) * DegToRad );
        if ( v.y < 0.0f && ( ( p.x > 2.0f && d <= ComHeight ) || d <= ComHeight * 0.8f ) ) break;
        v.y -= Gravity * 0.01f;
        p = p + v * 0.01f;
        t += 0.01f;
    }
    m_toLand = t;
}

KickerS Aerials::kick( int flips ) const
{
    return kickerAt( flips, m_site );
}

float Aerials::untilLip() const
{
    // The take-off ring's beat is a moment before the lip (PopBest); positive: it is still to come.
    return toLip( m_s, kick( m_trick.m_flips ) ) / std::max( m_v, 1.0f ) + PopBest;
}

float Aerials::untilOpen() const
{
    // The held flip runs on towards its rate (as step() turns it); opened at a moment, the body falls back to its own
    // slow turn. The moment after which the skis would meet the slope is the ring's beat.
    const KickerS k = kick( m_trick.m_flips );
    const float   want = flipWanted(), fall = 1.0f / 12.0f, target = flipRate( k.m_spin, m_shape );
    float         flip = m_flip, rate = m_flipRate;
    for ( float t = 0.0f; t < m_toLand; t += 0.01f )
    {
        const float left = m_toLand - t;
        const float after = flip + OpenRate * left + ( rate - OpenRate ) * fall * ( 1.0f - std::exp( -left / fall ) );
        if ( after >= want )
        {
            // Already past it (the beat has gone by): how late, from how far the body would over-turn.
            if ( t <= 0.0f ) return -( after - want ) / std::max( rate - OpenRate, 60.0f );
            return t;
        }
        rate = approach( rate, target, 9.0f, 0.01f );
        flip += rate * 0.01f;
    }
    return m_toLand;
}

void Aerials::taps( SportContextS &c, bool action )
{
    // A human's three decisions. The take-off: a tap while the ring is open, judged by its closing. The opening up: a
    // tap while the second ring closes (taps before it shows are not taken for it). The twists: the button held.
    (void)c;
    const CueWindowS win = cueWindow( m_difficulty );
    if ( m_phase == PhaseE::INRUN && action && !m_popTapped )
    {
        const float until = untilLip();
        if ( until < win.m_open )
        {
            m_popTapped = true;
            m_popVerdict = cueJudge( until, win );
            m_popAge = 0.0f;
            m_popWait = true;
        }
    }
    else if ( m_phase == PhaseE::AIR && action && m_popPending && !m_popTapped )
    {
        // Late, on the lip's edge.
        m_popTapped = true;
        m_popVerdict = CueVerdictE::LATE;
        m_popAge = 0.0f;
        m_popWait = true;
    }
    else if ( m_phase == PhaseE::AIR && action && m_openAt < 0.0f && !m_openCmd && !m_assistLand && m_airTime > 0.3f )
    {
        const float until = untilOpen();
        if ( until < win.m_lead + 0.25f )
        {
            m_openVerdict = cueJudge( until, win );
            m_openAge = 0.0f;
            m_openCmd = true;
        }
    }
    // The body opened without the tap (the help, or the last moment before the snow): the ring went by.
    if ( m_phase == PhaseE::AIR && m_openAt >= 0.0f && m_openVerdict == CueVerdictE::NONE && !m_assistLand )
    {
        m_openVerdict = CueVerdictE::LATE;
        m_openAge = 0.0f;
    }
}

void Aerials::reportTutorial( SportContextS &c )
{
    // The tutorial's moments: the ring at the lip, the tap, the twists due, the landing's ring and its tap.
    if ( !m_tutorialOn ) return;
    if ( m_phase == PhaseE::INRUN && untilLip() < 1.2f ) tutorialEvent( c, "ring" );
    if ( m_popTapped || m_popped ) tutorialEvent( c, "pop" );
    if ( m_phase == PhaseE::AIR )
    {
        if ( m_trick.m_twists[0] + m_trick.m_twists[1] + m_trick.m_twists[2] > 0 && m_airTime > 0.15f ) tutorialEvent( c, "twist" );
        if ( m_twistGoal != 0.0f ) tutorialEvent( c, "twisted" );
        if ( m_openAt < 0.0f && untilOpen() < 1.0f && m_airTime > 0.5f ) tutorialEvent( c, "landring" );
        if ( m_openAt >= 0.0f ) tutorialEvent( c, "landtap" );
    }
    if ( m_phase == PhaseE::RESULT ) tutorialEvent( c, "result" );
}

// ---------------------------------------------------------------------------------------------------------------------
// The body and the frame.

namespace
{

/**
 * @brief The straight body of the flips: the legs together, the arms out to the sides (in to the chest to twist).
 * @param[in] in  0 arms out .. 1 arms in
 * @return the pose
 */
SkierPoseS layoutPose( float in )
{
    SkierPoseS p;
    p.m_pelvis = { 0.0f, 0.96f, 0.0f };
    p.m_lean = -0.06f;
    p.m_nod = -0.15f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_foot[s] = { sg * 0.07f, 0.095f, 0.02f };
        p.m_knee[s] = { sg * 0.05f, 0.0f, 1.0f };
        // Out wide and a little up; to twist, folded across the chest (the left hand to the right shoulder).
        const Vector3 out = { sg * 0.74f, 1.42f, 0.02f }, chest = { -sg * 0.06f, 1.24f + 0.04f * sg, 0.17f };
        p.m_hand[s] = Vector3Lerp( out, chest, in );
        p.m_elbow[s] = { sg * 0.3f, -1.0f, -0.2f };
    }
    return p;
}

/** @return the tuck: the knees to the chest, the hands on the shins, the back round, the chin in */
SkierPoseS tuckPose()
{
    SkierPoseS p;
    p.m_pelvis = { 0.0f, 0.96f, 0.0f };
    p.m_lean = 1.05f;
    p.m_nod = 0.35f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_foot[s] = { sg * 0.10f, 0.80f, 0.14f };
        p.m_knee[s] = { sg * 0.10f, 0.45f, 1.0f };
        p.m_skiFwd[s] = { 0.0f, -0.53f, 0.85f };
        p.m_skiUp[s] = { 0.0f, 0.85f, 0.53f };
        p.m_hand[s] = { sg * 0.15f, 1.02f, 0.36f };
        p.m_elbow[s] = { sg * 0.8f, 0.0f, -0.4f };
    }
    return p;
}

/** @return the pike: the legs straight, the body folded over them, the hands to the shins */
SkierPoseS pikePose()
{
    SkierPoseS p;
    p.m_pelvis = { 0.0f, 0.96f, -0.02f };
    p.m_lean = 1.55f;
    p.m_nod = 0.30f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_foot[s] = { sg * 0.08f, 0.12f, 0.10f };
        p.m_knee[s] = { sg * 0.05f, 0.0f, 1.0f };
        p.m_hand[s] = { sg * 0.13f, 0.48f, 0.30f };
        p.m_elbow[s] = { sg * 0.8f, 0.3f, 0.0f };
    }
    return p;
}

/** @return opened for the landing: the knees a little bent, the arms forward and out, the eyes on the slope */
SkierPoseS openPose()
{
    SkierPoseS p = skiingPose( 0.25f );
    p.m_nod = 0.25f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_hand[s] = { sg * 0.50f, 1.22f, 0.34f };
        p.m_foot[s] = { sg * 0.08f, 0.095f, 0.03f };
    }
    return p;
}

/** @return the pop: the legs extended, the arms swung up over the head */
SkierPoseS popPose()
{
    SkierPoseS p = layoutPose( 0.0f );
    p.m_lean = 0.08f;
    p.m_nod = -0.25f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_hand[s] = { sg * 0.30f, 1.78f, 0.12f };
        p.m_elbow[s] = { sg * 0.6f, 0.0f, -0.8f };
    }
    return p;
}

/** @return down on the snow after a fall: on the back, sliding feet first, the hands in the snow */
SkierPoseS fallenPose()
{
    SkierPoseS p;
    p.m_pelvis = { 0.0f, 0.22f, -0.55f };
    p.m_lean = -1.25f;
    p.m_nod = 0.6f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_foot[s] = { sg * 0.16f, 0.20f, 0.35f };
        p.m_knee[s] = { sg * 0.2f, 1.0f, 0.3f };
        p.m_skiFwd[s] = { sg * 0.2f, 0.3f, 1.0f };
        p.m_hand[s] = { sg * 0.55f, 0.10f, -0.70f };
        p.m_elbow[s] = { sg * 1.0f, 0.3f, 0.0f };
    }
    return p;
}

}   // namespace

SkierPoseS Aerials::pose() const
{
    switch ( m_phase )
    {
    case PhaseE::PICK:
    {
        // Waiting at the start: tall, the hands resting forward, a slow breath.
        SkierPoseS p = skiingPose( 0.12f + 0.03f * std::sin( m_clock * 1.6f ) );
        for ( int s = 0; s < 2; ++s ) p.m_hand[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.26f, 0.98f, 0.22f };
        return p;
    }
    case PhaseE::INRUN:
    {
        // Down the inrun in a high crouch with the arms out in front; into the kicker's curve deeper; the pop.
        SkierPoseS p = skiingPose( lerpf( 0.30f, 0.85f, m_crouch ) );
        for ( int s = 0; s < 2; ++s ) p.m_hand[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.42f, p.m_pelvis.y + 0.35f, 0.42f };
        if ( m_popped ) p = mixPose( p, popPose(), smooth01( 1.0f - m_crouch / 0.85f ) );
        return p;
    }
    case PhaseE::AIR:
    {
        const float twisting = smooth01( std::fabs( m_twistGoal - m_twist ) / 60.0f );
        SkierPoseS  p = layoutPose( twisting );
        p = mixPose( p, pikePose(), m_shapeBlend[1] );
        p = mixPose( p, tuckPose(), m_shapeBlend[2] );
        // Off the kicker the arms still up from the pop; once opened for the landing, the landing's look.
        const float open = m_openAt >= 0.0f && !m_flipping ? smooth01( ( m_airTime - m_openAt ) / 0.3f ) : 0.0f;
        p = mixPose( p, openPose(), open * ( 1.0f - twisting ) );
        p = mixPose( popPose(), p, smooth01( m_airTime / 0.30f ) );
        return p;
    }
    case PhaseE::LAND:
    case PhaseE::OUTRUN:
    case PhaseE::RESULT:
    {
        if ( m_slide > 0.0f ) return fallenPose();
        // Deep into the landing, then up; the lean of the balance shows; a hand down reaches the snow.
        const float rise = m_phase == PhaseE::LAND ? 0.0f : smooth01( m_phaseTime / 1.2f );
        SkierPoseS  p = skiingPose( lerpf( 0.55f + 0.40f * m_absorb, 0.18f, rise ) );
        const float b = m_phase == PhaseE::LAND ? clampf( m_bal, -1.2f, 1.2f ) : 0.0f;
        const float sd = m_phase == PhaseE::LAND ? clampf( m_side, -1.2f, 1.2f ) : 0.0f;
        p.m_lean -= 0.45f * b;
        p.m_pelvis.z -= 0.16f * b;
        p.m_pelvis.x -= 0.12f * sd;
        p.m_side = -0.35f * sd;
        for ( int s = 0; s < 2; ++s )
        {
            const float sg = s == 0 ? 1.0f : -1.0f;
            p.m_hand[s] = { sg * ( 0.45f + 0.25f * std::fabs( sd ) ), p.m_pelvis.y + 0.30f, 0.40f - 0.2f * b };
        }
        if ( m_jump.m_hand && m_phase == PhaseE::LAND )
        {
            const int s = m_side > 0.0f ? 1 : 0;
            p.m_hand[s] = { ( s == 0 ? 1.0f : -1.0f ) * 0.55f, 0.05f, m_bal > 0.0f ? -0.45f : 0.35f };
        }
        // A clean landing: the arms up once standing in the outrun.
        if ( m_jump.m_landed && !m_jump.m_hand && m_phase != PhaseE::LAND && m_score.m_sum > 20.0f )
        {
            const float up = smooth01( ( m_phaseTime - 0.8f ) / 0.5f ) * ( m_phase == PhaseE::RESULT ? 1.0f : 1.0f );
            for ( int s = 0; s < 2; ++s )
                p.m_hand[s] = Vector3Lerp( p.m_hand[s], { ( s == 0 ? 1.0f : -1.0f ) * 0.36f, 2.0f, 0.12f }, up );
        }
        return p;
    }
    }
    return skiingPose( 0.2f );
}

Matrix Aerials::bodyMatrix() const
{
    if ( m_phase == PhaseE::AIR )
    {
        // Turned about the centre of mass: twisted about the body's own length, then flipped about the world's
        // axis across the jump (where the turning stays, as the athlete's spin does).
        const Quaternion base = QuaternionFromAxisAngle( { 0, 1, 0 }, 90.0f * DegToRad );
        const Quaternion q = QuaternionMultiply( QuaternionFromAxisAngle( { 0, 0, 1 }, m_flip * DegToRad ),
                                                 QuaternionMultiply( base, QuaternionFromAxisAngle( { 0, 1, 0 }, m_twist * DegToRad ) ) );
        const Vector3 x = Vector3RotateByQuaternion( { 1, 0, 0 }, q ), y = Vector3RotateByQuaternion( { 0, 1, 0 }, q );
        const Vector3 z = Vector3RotateByQuaternion( { 0, 0, 1 }, q );
        const Vector3 com = m_body.ready() ? m_body.com() : Vector3{ 0.0f, ComHeight, 0.0f };
        const Vector3 o = m_pos - ( x * com.x + y * com.y + z * com.z );
        Matrix        m = MatrixIdentity();
        m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
        m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
        m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
        m.m12 = o.x, m.m13 = o.y, m.m14 = o.z;
        return m;
    }
    // On the snow: square to it (on the kicker tilted back with its curve), turned across for the stop at the end.
    const KickerS k = kick( m_trick.m_flips );
    const float    a = ( m_phase == PhaseE::INRUN || m_phase == PhaseE::PICK ? laneSlope( m_s, k ) : slopeAt( m_s ) ) * DegToRad;
    Vector3        f = { std::cos( a ), -std::sin( a ), 0.0f };
    const Vector3  u = { std::sin( a ), std::cos( a ), 0.0f };
    f = Vector3RotateByAxisAngle( f, u, m_yaw );
    const Vector3 l = Vector3CrossProduct( u, f );
    Matrix        m = MatrixIdentity();
    m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = m_pos.x, m.m13 = m_pos.y + 0.02f, m.m14 = m_pos.z;
    return m;
}

void Aerials::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    float back = 0.0f, side = 0.0f;
    bool  tuck = false, pike = false;
    bool  action = in.m_jump.m_action;
    m_gateHold = in.m_hold;
    m_popAge += dt;
    m_openAge += dt;
    if ( m_demo )
    {
        // (the computer's hands are asked inside the physics loop only: asking twice would spend its twists)
        action = ( m_phase == PhaseE::PICK && m_phaseTime > 1.6f ) || ( m_phase == PhaseE::RESULT && m_phaseTime > 2.5f + m_kissLen );
    }
    if ( in.m_camera ) m_view = 1 - m_view;

    switch ( m_phase )
    {
    case PhaseE::PICK:
    {
        const int count = static_cast<int>( aerialTricks().size() );
        const int before = m_pick;
        if ( !m_demo && in.m_left ) m_pick = std::max( m_pick - 1, 0 );
        if ( !m_demo && in.m_right ) m_pick = std::min( m_pick + 1, count - 1 );
        if ( m_pick != before ) toTop();   // another kicker, another start
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "pick" );
        if ( action && m_phaseTime > 0.3f )
        {
            if ( !m_demo ) c.m_settings.m_stats["aerials_pick"] = static_cast<float>( m_pick );
            push();
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            tutorialEvent( c, "go" );
        }
        break;
    }
    case PhaseE::RESULT:
        if ( m_drill ) break;
        if ( m_phaseTime > 0.5f ) tutorialEvent( c, "result" );
        // (A button during the kiss and cry goes on to the tables.)
        if ( !m_demo && action && m_phaseTime > 0.8f && KissCry::shown( m_kissT, m_kissLen ) )
            m_kissT = m_kissLen;
        else if ( action && m_phaseTime > 0.8f )
        {
            if ( m_event.finished() && m_eventMode )
            {
                m_eventOver = true;
                m_done = true;
            }
            else if ( m_event.finished() )
                newEvent();
            else
                toTop();
        }
        break;
    default:
    {
        if ( m_humanCtl ) taps( c, action );
        const PhaseE before = m_phase;
        m_accum += dt;
        while ( m_accum >= Step )
        {
            if ( m_phase == PhaseE::AIR ) predict();
            bool pop = false;
            if ( m_drill )
                drillHand( in, back, side, tuck, pike, pop );
            else
                autopilot( back, side, tuck, pike, pop );   // the computer's hands; a human's are these with his three decisions
            m_popWait = m_popWait || pop;
            step( back, side, tuck, pike, m_popWait );
            m_popWait = false;
            m_accum -= Step;
        }
        if ( before == PhaseE::INRUN && m_phase == PhaseE::AIR && !m_demo ) rumble( 0.35f, 0.5f, 0.18f );
        reportTutorial( c );
        if ( m_phase == PhaseE::OUTRUN && m_v < 0.3f && m_phaseTime > 1.5f ) m_v = 0.0f;
        if ( m_phase == PhaseE::OUTRUN && ( ( m_v <= 0.0f && m_phaseTime > 2.0f ) || m_phaseTime > 7.5f ) )
        {
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
            startResult();
        }
        break;
    }
    }

    // The skis' tracks: down the inrun, broken off at the lip, on from the landing (a fall leaves none).
    {
        const bool on = dt > 0.0f && m_v > 0.3f && !m_jump.m_fall &&
                        ( m_phase == PhaseE::INRUN || m_phase == PhaseE::LAND || m_phase == PhaseE::OUTRUN );
        const float skid = clampf( std::fabs( m_yaw ) / 1.2f, 0.0f, 1.0f );
        for ( int k = 0; k < 2; ++k )
            m_tracks.add( k, m_pos + Vector3{ 0.0f, 0.03f, k == 0 ? 0.09f : -0.09f }, on, { 0.028f, skid, 1.0f } );
    }
    // The drill judges the touchdown at once and goes on after a look.
    if ( m_drill )
    {
        if ( m_landedNow && !m_drillJudged )
        {
            m_drillJudged = true;
            const DrillTryS t = judgeLandingDrill( m_jump );
            m_book.add( t );
            if ( t.m_perfect && !m_demo ) rumble( 0.0f, 0.4f, 0.12f );
        }
        m_judged = false;
        updateDrill( c, action, dt );
    }
    // The touchdown: a knock, a thump, the snow thrown up; a fall knocks harder.
    if ( m_landedNow )
    {
        m_landedNow = false;
        if ( !m_demo ) rumble( m_jump.m_fall ? 0.9f : 0.35f + 0.4f * m_absorb, 0.4f, m_jump.m_fall ? 0.6f : 0.3f );
        c.m_audio.thump( m_jump.m_fall ? 1.0f : 0.5f + 0.4f * m_absorb );
        if ( m_jump.m_fall ) commentary().react( ReactE::FALL );
        for ( int i = 0; i < 40; ++i )
        {
            SprayS s;
            s.m_pos = m_pos + Vector3{ m_rng.range( -0.4f, 0.4f ), 0.05f, m_rng.range( -0.5f, 0.5f ) };
            s.m_vel = Vector3{ m_v * 0.6f, -m_v * 0.3f, 0.0f } + Vector3{ m_rng.range( -1.5f, 2.0f ), m_rng.range( 0.5f, 2.5f ), m_rng.range( -2.5f, 2.5f ) };
            s.m_life = m_rng.range( 0.4f, 0.9f );
            m_spray.push_back( s );
        }
    }
    // The judges: the points into the competition, a record kept (not the demo's).
    if ( m_judged )
    {
        m_judged = false;
        m_event.humanScored( m_score.m_points, trickCode( m_jump.m_done ) );
        RecordS &rec = c.m_settings.record( "aerials", venueName() );
        m_newBest = m_score.m_points > rec.m_points;
        if ( m_newBest && !m_demo )
        {
            rec.m_points = m_score.m_points;
            c.m_settings.logRecord( "aerials:" + venueName(), m_score.m_points );
            steamScore( "aerials:" + venueName(), static_cast<int>( m_score.m_points * 100.0f ), false );
            c.m_audio.fanfare( false );
        }
        if ( m_jump.m_landed && m_score.m_sum > 20.0f ) c.m_audio.cowbells( 3.0f );
        // The achievements: a landing that stands, a triple somersault on its feet.
        if ( m_jump.m_landed && !m_jump.m_fall && !m_jump.m_hand )
        {
            if ( m_score.m_sum >= 24.0f ) unlockAchievement( c.m_settings, "AERIALS_STICK" );
            if ( m_jump.m_done.m_flips >= 3 ) unlockAchievement( c.m_settings, "AERIALS_TRIPLE" );
        }
        // The announcer: the points, the place, a best; the commentator's verdict.
        commentary().finish( m_score.m_points, UnitE::POINTS, m_event.place( m_human ), static_cast<int>( m_event.field().size() ),
                             m_newBest ? BestE::SCORE : BestE::NONE );
    }
    for ( SprayS &s : m_spray )
    {
        s.m_vel.y -= 7.0f * dt;
        s.m_vel = s.m_vel * std::exp( -2.0f * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    std::erase_if( m_spray, []( const SprayS &s ) { return s.m_life <= 0.0f; } );
    // The stop at the end of the outrun: turned across.
    m_yaw = approach( m_yaw, ( m_phase == PhaseE::OUTRUN || m_phase == PhaseE::RESULT ) && m_v < 6.0f && m_slide <= 0.0f ? 1.2f : 0.0f, 3.0f, dt );

    // A real fall (Tumble.h): thrown at the touch-down with the landing's speed onto the landing slope; the jumper gets
    // up and shows that all is well.
    if ( m_slide <= 0.0f )
        m_fallClock = -1.0f;
    else if ( m_fallClock < 0.0f )
    {
        const float  a = slopeAt( m_s ) * DegToRad;
        TumbleStartS ts;
        ts.m_frame = MatrixMultiply( MatrixRotateY( Pi * 0.5f ), MatrixMultiply( MatrixRotateZ( -a ), MatrixTranslate( m_s, groundY( m_s ), m_laneZ ) ) );
        ts.m_vel = Vector3{ std::cos( a ), -std::sin( a ), 0.0f } * m_v;
        ts.m_side = m_jump.m_twistError > 0.0f ? -1.0f : 1.0f;
        ts.m_cause = m_jump.m_landError > 0.0f ? TumbleCauseE::FORWARD : TumbleCauseE::BACK;
        ts.m_seed = static_cast<unsigned>( m_s * 11.0f ) + static_cast<unsigned>( m_clock * 7.0f ) + 3u;
        ts.m_spin = clampf( m_v / 14.0f, 0.6f, 1.3f );
        m_body.tumble().start(
            ts, []( const void *g, float x, float ) { return static_cast<const Aerials *>( g )->groundY( x ); }, this );
        m_fallClock = 0.0f;
    }
    else
        m_fallClock += dt;
    m_body.fallAt( m_fallClock );
    if ( m_kissT >= 0.0f ) m_kissT += dt;
    m_body.cheerAt( m_body.isSeated() ? m_kissT : -1.0f );
    {
        // The jumper's body with the motion layer, on the site's clock: the skis on the snow but in the air (on the kiss
        // and cry's bench after the run).
        MotionCueS cue;
        cue.m_world = m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
        cue.m_clock = m_clock;
        cue.m_feet[0] = cue.m_feet[1] = m_phase == PhaseE::AIR ? 0.0f : 1.0f;
        cue.m_cut = m_kissCut;
        m_kissCut = false;
        m_body.update( c.m_figure, m_female ? 1 : 0, pose(), &cue );
    }
    m_kiss.update( c.m_figure, m_body.isSeated() ? m_kissT : -1.0f, m_kissMood, m_cam.position, dt );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    // The crowd: a murmur, a roar for a clean landing, a groan (quieter) for a fall.
    const bool  good = m_jump.m_landed && ( m_phase == PhaseE::LAND || m_phase == PhaseE::OUTRUN || m_phase == PhaseE::RESULT );
    const float want = good ? ( m_phase == PhaseE::RESULT ? 0.5f : 1.0f ) : m_phase == PhaseE::AIR ? 0.45f : 0.15f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    const float speed = m_phase == PhaseE::AIR ? Vector3Length( m_vel ) : m_v;
    c.m_audio.setWind( 0.05f + 0.5f * clampf( speed / 20.0f, 0.0f, 1.0f ), 0.4f );
    c.m_audio.setSkis( m_phase == PhaseE::INRUN || ( m_phase == PhaseE::OUTRUN && m_slide <= 0.0f ) || m_phase == PhaseE::LAND
                           ? clampf( m_v / 18.0f, 0.0f, 1.0f ) * 0.4f
                           : 0.0f,
                       0.0f );
    c.m_audio.setCrowd( 0.35f, m_cheer );
}

void Aerials::updateCamera( float dt )
{
    const Matrix  bm = bodyMatrix();
    const Vector3 feet = { bm.m12, bm.m13, bm.m14 };
    const Vector3 centre = m_phase == PhaseE::AIR ? m_pos : feet + Vector3{ 0.0f, 0.9f, 0.0f };
    Vector3       pos = centre + Vector3{ -6.0f, 2.0f, -3.0f }, target = centre;
    float         fov = 50.0f, rate = 4.0f;
    switch ( m_phase )
    {
    case PhaseE::PICK:
        // Behind and above the athlete at the start: down the inrun to the kickers and the landing hill below.
        pos = feet + Vector3{ -5.5f, 2.6f, -2.2f };
        target = feet + Vector3{ 12.0f, -5.0f, 0.6f };
        fov = 52.0f;
        break;
    case PhaseE::INRUN:
        pos = feet + Vector3{ -6.5f, 2.4f, -2.6f };
        target = feet + Vector3{ 9.0f, -1.0f, 0.0f };
        fov = 54.0f;
        rate = 8.0f;
        break;
    case PhaseE::AIR:
        if ( m_view == 1 )
        {
            // Behind: the slope ahead, the athlete turning over above it.
            pos = m_pos + Vector3{ -9.0f, 2.5f, -3.0f };
            target = m_pos + Vector3{ 5.0f, -2.5f, 0.0f };
            fov = 55.0f;
            rate = 6.0f;
        }
        else
        {
            // The television's view from the judges' side, low and close beside the knoll, looking up: the athlete turns
            // over against the night sky (or the day's) rather than the shaded hillside across the lane; the landing hill
            // comes into the picture as the flight comes down.
            const float cx = clampf( 9.0f + m_pos.x * 0.3f, 9.0f, 16.0f );
            pos = { cx, groundY( cx ) + 1.0f, m_laneZ - 14.0f };
            target = m_pos + Vector3{ 0.4f, -0.2f, 0.0f };
            fov = clampf( 2.0f * std::atan( 3.0f / Vector3Distance( pos, m_pos ) ) * RadToDeg, 14.0f, 36.0f );
            rate = 6.0f;
        }
        break;
    case PhaseE::LAND:
    case PhaseE::OUTRUN:
        pos = { m_pos.x + 9.0f, groundY( m_pos.x + 9.0f ) + 2.4f, m_laneZ - 8.0f };
        target = centre;
        fov = 46.0f;
        rate = 5.0f;
        break;
    case PhaseE::RESULT:
        pos = { m_pos.x + 7.0f, groundY( m_pos.x + 7.0f ) + 2.0f, m_laneZ - 6.5f };
        target = centre + Vector3{ -3.0f, 0.6f, 0.0f };
        fov = 50.0f;
        rate = 2.0f;
        if ( m_body.isSeated() )
        {
            // The kiss and cry (cut to at the result).
            const Camera3D k = m_kiss.camera( m_kissT );
            pos = k.position;
            target = k.target;
            fov = k.fovy;
            rate = 30.0f;
        }
        break;
    }
    if ( m_closeup )
    {
        // Close round the athlete, slowly orbiting (to look at the motion).
        const float a = m_clock * 0.45f;
        pos = centre + Vector3{ 3.4f * std::cos( a ), 0.6f, 3.4f * std::sin( a ) };
        target = centre;
        fov = 46.0f;
        rate = 20.0f;
    }
    if ( m_camCut )
    {
        m_camPos = pos;
        m_camTarget = target;
        m_fov = fov;
        m_camCut = false;
    }
    m_camPos = approach3( m_camPos, pos, rate, dt );
    m_camTarget = approach3( m_camTarget, target, rate * 1.6f, dt );
    m_fov = approach( m_fov, fov, 3.0f, dt );
    m_camPos.y = std::max( m_camPos.y, terrainY( m_camPos.x, m_camPos.z ) + 0.6f );
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

// ---------------------------------------------------------------------------------------------------------------------
// The scenery.

void Aerials::buildMeshes( int graphics )
{
    m_tracks.clear();   // fresh snow
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    const float x0 = m_x0 + 0.5f, x1 = 139.0f;
    // The snow the athletes ski: inrun, approach, table, knoll, landing hill, outrun (blue dye at the edges, spruce
    // twigs along them). Finer where it bends.
    MeshBuilder piste, sides;
    auto        pisteVertex = [&]( float x, float v )
    {
        const float   hw = halfWidth( x ), z = v * hw, a = slopeAt( x ) * DegToRad;
        const Vector3 n = { std::sin( a ), std::cos( a ), 0.0f };
        piste.vertex2( { x, groundY( x ), z }, n, snow, { x, z }, { hw, 0.0f } );
    };
    auto terrainNormal = [&]( float x, float z )
    {
        const float e = 0.8f;
        const float dx = ( terrainY( x + e, z ) - terrainY( x - e, z ) ) / ( 2.0f * e );
        const float dz = ( terrainY( x, z + e ) - terrainY( x, z - e ) ) / ( 2.0f * e );
        return Vector3Normalize( { -dx, 1.0f, -dz } );
    };
    auto sideVertex = [&]( float x, float z )
    {
        const Vector3 n = terrainNormal( x, z );
        const float   rock = smooth01( ( 0.74f - n.y ) / 0.2f );
        sides.vertex( { x, terrainY( x, z ), z }, n, mixColor( snow, { 118, 114, 120, 255 }, rock * 0.8f ) );
    };
    const int   across = graphics >= 1 ? 14 : 8;
    const float beside[] = { 1.0f, 1.5f, 3.0f, 6.0f, 10.0f, 16.0f, 25.0f, 38.0f, 55.0f, 80.0f };
    for ( float x = x0; x < x1; )
    {
        const bool  bend = ( x > -40.0f && x < 16.0f ) || ( x > 36.0f && x < 62.0f );
        const float st = bend ? ( graphics >= 1 ? 0.5f : 1.0f ) : ( graphics >= 1 ? 1.5f : 3.0f );
        const float xa = x, xb = std::min( x + st, x1 );
        for ( int j = 0; j < across; ++j )
        {
            const float va = -1.0f + 2.0f * j / across, vb = -1.0f + 2.0f * ( j + 1 ) / across;
            pisteVertex( xa, va );
            pisteVertex( xb, vb );
            pisteVertex( xb, va );
            pisteVertex( xa, va );
            pisteVertex( xa, vb );
            pisteVertex( xb, vb );
        }
        for ( float sd : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < 10; ++j )
            {
                const float za = sd * ( halfWidth( xa ) + beside[j] - 1.0f ), zb = sd * ( halfWidth( xa ) + beside[j + 1] - 1.0f );
                const float wa = sd * ( halfWidth( xb ) + beside[j] - 1.0f ), wb = sd * ( halfWidth( xb ) + beside[j + 1] - 1.0f );
                if ( sd > 0.0f )
                {
                    sideVertex( xa, za );
                    sideVertex( xb, wb );
                    sideVertex( xb, wa );
                    sideVertex( xa, za );
                    sideVertex( xa, zb );
                    sideVertex( xb, wb );
                }
                else
                {
                    sideVertex( xa, za );
                    sideVertex( xb, wa );
                    sideVertex( xb, wb );
                    sideVertex( xa, za );
                    sideVertex( xb, wb );
                    sideVertex( xa, zb );
                }
            }
        x = xb;
    }
    m_snow = piste.build();
    m_sides = sides.build();

    // The valley around: a coarse grid of the same ground with hills, sunk where the finer meshes lie.
    MeshBuilder far;
    const float cell = 60.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = terrainY( x, z );
        if ( std::fabs( z ) < halfWidth( x ) + 80.0f && x > m_x0 && x < 139.0f ) y -= 12.0f;
        return y;
    };
    Rng rng( 77u + m_site.m_seed * 13u );
    for ( float x = -900.0f; x < 1000.0f; x += cell )
        for ( float z = -1200.0f; z < 1200.0f; z += cell )
        {
            const Vector3 p[4] = { { x, farY( x, z ), z },
                                   { x + cell, farY( x + cell, z ), z },
                                   { x + cell, farY( x + cell, z + cell ), z + cell },
                                   { x, farY( x, z + cell ), z + cell } };
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const Vector3 n = terrainNormal( p[o].x, p[o].z );
                const float   woods = smooth01( ( fbm( p[o].x * 0.003f + 1.0f, p[o].z * 0.003f ) - 0.45f ) * 5.0f );
                const float   rock = smooth01( ( 0.80f - n.y ) / 0.2f );
                Color         col = mixColor( snow, { 56, 72, 64, 255 }, woods * 0.8f );
                far.vertex( p[o], n, mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
            }
        }
    m_far = far.build();
    // The mountains painted beyond them: their foot at their rim, seen from above the kickers.
    m_panoramaY =
        panoramaGround( { 0.0f, terrainY( 0.0f, 0.0f ) + 25.0f, 0.0f }, 1150.0f, [&]( float x, float z )
                        { return x > -900.0f && x < 1000.0f && std::fabs( z ) < 1200.0f ? terrainY( x, z ) : -1e6f; } );

    // The three kickers: snow over a curved form, their lips dyed red, the lanes to them marked blue.
    MeshBuilder kick, marks;
    const Color kickSnow = { 236, 242, 250, 255 }, red = { 200, 30, 40, 255 }, blue = { 30, 70, 190, 255 }, green = { 30, 140, 70, 255 };
    for ( int f = 1; f <= 3; ++f )
    {
        const KickerS k = this->kick( f );
        const float    th = k.m_angle * DegToRad, r = k.m_height / ( 1.0f - std::cos( th ) ), xb = -r * std::sin( th );
        const float    w = 1.7f;
        const int      n = 16;
        for ( int i = 0; i < n; ++i )
        {
            const float   a0 = th * i / n, a1 = th * ( i + 1 ) / n;
            const float   xa = xb + r * std::sin( a0 ), xc = xb + r * std::sin( a1 );
            const float   ya = r * ( 1.0f - std::cos( a0 ) ), yc = r * ( 1.0f - std::cos( a1 ) );
            kick.quad( { xa, ya, k.m_z + w }, { xc, yc, k.m_z + w }, { xc, yc, k.m_z - w }, { xa, ya, k.m_z - w }, kickSnow );
            // The sides down to the approach.
            kick.quad( { xa, -0.1f, k.m_z + w }, { xc, -0.1f, k.m_z + w }, { xc, yc, k.m_z + w }, { xa, ya, k.m_z + w }, scaleColor( kickSnow, 0.92f ) );
            kick.quad( { xa, ya, k.m_z - w }, { xc, yc, k.m_z - w }, { xc, -0.1f, k.m_z - w }, { xa, -0.1f, k.m_z - w }, scaleColor( kickSnow, 0.92f ) );
            // A blue line along each edge of the top.
            for ( float sd : { -1.0f, 1.0f } )
            {
                const float z0 = k.m_z + sd * ( w - 0.05f ), z1 = k.m_z + sd * ( w - 0.17f );
                const float hi = std::max( z0, z1 ), lo = std::min( z0, z1 );
                marks.quad( { xa, ya + 0.02f, hi }, { xc, yc + 0.02f, hi }, { xc, yc + 0.02f, lo }, { xa, ya + 0.02f, lo }, blue );
            }
        }
        // The back of the kicker down to the table, and the red lip.
        const float back = 0.65f * k.m_height;
        kick.quad( { 0.0f, k.m_height, k.m_z + w }, { back, -0.1f, k.m_z + w }, { back, -0.1f, k.m_z - w }, { 0.0f, k.m_height, k.m_z - w },
                   scaleColor( kickSnow, 0.85f ) );
        kick.triangle( { 0.0f, -0.1f, k.m_z + w }, { back, -0.1f, k.m_z + w }, { 0.0f, k.m_height, k.m_z + w }, scaleColor( kickSnow, 0.9f ) );
        kick.triangle( { 0.0f, -0.1f, k.m_z - w }, { 0.0f, k.m_height, k.m_z - w }, { back, -0.1f, k.m_z - w }, scaleColor( kickSnow, 0.9f ) );
        const float lipA = th - 0.05f;
        const float xl = xb + r * std::sin( lipA ), yl = r * ( 1.0f - std::cos( lipA ) );
        marks.quad( { xl, yl + 0.03f, k.m_z + w }, { 0.0f, k.m_height + 0.03f, k.m_z + w }, { 0.0f, k.m_height + 0.03f, k.m_z - w },
                    { xl, yl + 0.03f, k.m_z - w }, red );
        // The lane up the inrun: two blue dashed lines, and a small wooden step where its athletes start.
        const float start = startFor( k );
        for ( float x = start + 1.0f; x < xb - 0.5f; x += 2.5f )
            for ( float sd : { -1.0f, 1.0f } )
            {
                const float z = k.m_z + sd * 1.9f, xe = std::min( x + 1.4f, xb - 0.5f );
                const float ya = groundY( x ) + 0.025f, ye = groundY( xe ) + 0.025f;
                marks.quad( { x, ya, z + 0.05f }, { xe, ye, z + 0.05f }, { xe, ye, z - 0.05f }, { x, ya, z - 0.05f }, blue );
            }
        // The start: a red line across the lane, a plank behind it to push off from.
        const float sy = groundY( start ), sa = slopeAt( start ) * DegToRad;
        marks.quad( { start - 0.06f, sy + 0.03f, k.m_z + 1.2f }, { start + 0.06f, sy + 0.03f, k.m_z + 1.2f }, { start + 0.06f, sy + 0.03f, k.m_z - 1.2f },
                    { start - 0.06f, sy + 0.03f, k.m_z - 1.2f }, red );
        kick.box( { start - 0.75f, groundY( start - 0.75f ) + 0.04f, k.m_z }, { 0.3f * std::cos( sa ), -0.3f * std::sin( sa ), 0 }, { 0, 0.07f, 0 },
                  { 0, 0, 0.9f }, { 150, 104, 66, 255 } );
    }
    // The table's end (the knoll) in red, then blue lines across the landing hill every four metres for the eyes.
    for ( float x = 6.0f; x < 46.0f; x += 4.0f )
    {
        const Color c = x < 7.0f ? red : x > 41.0f ? green : blue;
        const float hw = halfWidth( x ) - 1.0f;
        for ( float z = -hw; z < hw; z += 2.0f )
        {
            const float ze = std::min( z + 1.3f, hw ), y = groundY( x ) + 0.03f, a = slopeAt( x ) * DegToRad;
            const float dx = 0.08f * std::cos( a ), dy = -0.08f * std::sin( a );
            marks.quad( { x - dx, y - dy, z }, { x - dx, y - dy, ze }, { x + dx, y + dy, ze }, { x + dx, y + dy, z }, c );
        }
    }
    m_kickers = kick.build();
    m_marks = marks.build();

    // Props: the start hut, the judges' tower, boards, floodlight masts, stands, the scoreboard, flags.
    MeshBuilder             props, lamps;
    std::vector<SpectatorS> crowd;
    const Color wood = { 150, 102, 64, 255 }, steel = { 120, 124, 134, 255 }, dark = { 40, 42, 50, 255 };
    {
        const float y = groundY( -92.0f );
        props.box( { -93.0f, y + 1.6f, 0.0f }, { 2.5f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 4.0f }, wood );
        props.box( { -93.0f, y + 3.4f, 0.0f }, { 2.9f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 4.5f }, dark );
        props.box( { -90.45f, y + 1.8f, 0.0f }, { 0.04f, 0, 0 }, { 0, 0.7f, 0 }, { 0, 0, 2.5f }, { 60, 90, 130, 255 } );
    }
    {
        // The judges' tower on the near side of the landing hill: five judges behind glass, looking across.
        const float x = 21.0f, z = -( halfWidth( x ) + 9.0f );
        const float g = terrainY( x, z ) - 1.0f, top = groundY( 6.0f ) + 7.0f;
        const float tall = std::max( top - g, 6.0f );
        props.box( { x, g + tall * 0.5f, z }, { 4.5f, 0, 0 }, { 0, tall * 0.5f, 0 }, { 0, 0, 2.8f }, { 210, 210, 204, 255 } );
        props.box( { x, g + tall - 1.6f, z + 2.82f }, { 4.2f, 0, 0 }, { 0, 1.0f, 0 }, { 0, 0, 0.04f }, { 40, 64, 96, 255 } );
        props.box( { x, g + tall + 0.2f, z }, { 5.0f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 3.4f }, { 70, 72, 82, 255 } );
        props.box( { x, g + tall - 2.9f, z + 2.84f }, { 4.4f, 0, 0 }, { 0, 0.25f, 0 }, { 0, 0, 0.04f }, red );
        lamps.box( { x, g + tall - 1.6f, z + 2.80f }, { 4.0f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.01f }, { 255, 236, 200, 255 } );
    }
    // The sponsors' boards along the landing hill and the outrun, two of a kind in turn.
    MeshBuilder signs;
    int         seg = 0;
    for ( float x = 8.0f; x < 120.0f; x += 3.0f, ++seg )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float za = sd * ( halfWidth( x ) + 0.6f ), zb = sd * ( halfWidth( x + 3.0f ) + 0.6f );
            const float ya = groundY( x ), yb = groundY( x + 3.0f );
            addSign(
                signs, { x, ya + 0.1f, za }, { x + 3.0f, yb + 0.1f, zb }, { 0.0f, 0.85f, 0.0f },
                signCell( SignE::SPONSOR, venueSponsor( m_site.m_seed, seg / 2 + ( sd > 0 ? 3 : 0 ) ) ) );
        }
    // Floodlight masts on both sides, their lamps turned to the snow.
    m_floods.clear();
    for ( float x : { -72.0f, -40.0f, -10.0f, 18.0f, 46.0f, 80.0f, 112.0f } )
        for ( float sd : { -1.0f, 1.0f } )
        {
            if ( !m_site.m_masts ) break;
            const float z = sd * ( halfWidth( x ) + 6.5f ), g = terrainY( x, z );
            props.tube( { x, g - 0.5f, z }, { x, g + 24.0f, z }, 0.22f, 6, steel );
            props.box( { x, g + 24.3f, z }, { 1.4f, 0, 0 }, { 0, 0.9f, 0 }, { 0, 0, 0.3f }, { 70, 72, 80, 255 } );
            for ( int i = 0; i < 3; ++i )
                lamps.box( { x - 0.9f + 0.9f * i, g + 24.3f, z - sd * 0.32f }, { 0.38f, 0, 0 }, { 0, 0.38f, 0 }, { 0, 0, 0.02f },
                           { 255, 246, 220, 255 } );
            m_floods.push_back( { { x, g + 24.3f, z - sd * 0.4f }, { x + 3.0f, groundY( x + 3.0f ), sd * halfWidth( x ) * 0.3f }, 9.0f } );
        }
    // Stands on both sides of the outrun, the crowd in them; the fans at the boards before them.
    std::vector<Vector3> spots, look;
    for ( float sd : { -1.0f, 1.0f } )
        for ( int row = 0; row < m_site.m_rows; ++row )
        {
            const float xa = 66.0f, xb = 112.0f;
            const float z = sd * ( halfWidth( 80.0f ) + 6.0f + row * 0.9f );
            const float top = groundY( 80.0f ) + 0.45f * ( row + 1 ) + 0.4f, bottom = groundY( 80.0f ) - 2.0f;
            props.box( { 0.5f * ( xa + xb ), 0.5f * ( top + bottom ), z }, { 0.5f * ( xb - xa ), 0, 0 }, { 0, 0.5f * ( top - bottom ), 0 },
                       { 0, 0, 0.45f }, { 168, 168, 172, 255 } );
            for ( float x = xa + 1.0f; x < xb - 1.0f; x += 0.75f )
                if ( rng.uniform() < 0.82f ) addSpectator( crowd, { x, top, z }, { 20.0f, top, 0.0f }, rng );
        }
    for ( float x = 62.0f; x < 114.0f; x += 2.6f )
        for ( float sd : { -1.0f, 1.0f } )
        {
            const float z = sd * ( halfWidth( x ) + 2.4f );
            spots.push_back( { x + rng.range( -0.6f, 0.6f ), groundY( x ), z } );
            look.push_back( { 20.0f, groundY( 20.0f ) + 6.0f, 0.0f } );
        }
    m_fans.build( spots, 11u + m_site.m_seed, look, crowd );
    {
        // The scoreboard at the end of the outrun.
        const float x = 128.0f, g = groundY( x );
        props.box( { x, g + 7.0f, 0.0f }, { 0.3f, 0, 0 }, { 0, 3.2f, 0 }, { 0, 0, 7.0f }, dark );
        for ( float z : { -5.5f, 5.5f } ) props.tube( { x + 0.4f, g - 0.5f, z }, { x + 0.4f, g + 4.0f, z }, 0.25f, 6, steel );
        lamps.box( { x - 0.32f, g + 7.4f, 0.0f }, { 0.01f, 0, 0 }, { 0, 2.2f, 0 }, { 0, 0, 6.2f }, { 40, 60, 110, 255 } );
        // The timekeeper's banner under its screen.
        addSign( signs, { x - 0.32f, g + 4.3f, 6.2f }, { x - 0.32f, g + 4.3f, -6.2f }, { 0.0f, 1.5f, 0.0f },
                 signCell( SignE::BANNER, B_TIMING ) );
    }
    // Flags beside the knoll.
    const Color flags[] = { { 210, 30, 40, 255 }, { 30, 80, 190, 255 }, { 245, 200, 40, 255 }, { 30, 140, 80, 255 }, { 245, 245, 245, 255 } };
    for ( int i = 0; i < 10; ++i )
    {
        const float sd = i < 5 ? -1.0f : 1.0f, x = 2.0f + ( i % 5 ) * 2.2f, z = sd * ( halfWidth( x ) + 3.5f ), g = terrainY( x, z );
        props.tube( { x, g - 0.2f, z }, { x, g + 7.5f, z }, 0.05f, 5, { 210, 210, 215, 255 } );
        props.box( { x + 0.8f, g + 6.8f, z }, { 0.75f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.01f }, flags[i % 5] );
    }
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();

    // The resort's village, lifts and forest round the hill (the lane, the stands and the judges' tower kept free).
    {
        DressAreaS area;
        const float cx = 30.0f;
        area.m_centre = { cx, terrainY( cx, 0.0f ), 0.0f };
        area.m_view = area.m_centre;
        area.m_inner = 60.0f;
        area.m_radius = 600.0f;
        area.m_ground = [this]( float x, float z ) { return terrainY( x, z ); };
        std::vector<Vector2> path;
        for ( float x = -110.0f; x <= 150.0f; x += 25.0f ) path.push_back( { x, 0.0f } );
        area.keepOutPath( path, 30.0f );
        area.keepOutBox( { 90.0f, 0.0f }, 34.0f, 44.0f );
        area.keepOutBox( { 21.0f, -( halfWidth( 21.0f ) + 9.0f ) }, 12.0f, 12.0f );
        m_dress.build( *m_resort, area, graphics, m_light.m_night > 0.5f, m_site.m_seed );
    }
}

void Aerials::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.85f );
    const Matrix  bm = m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
    const Vector3 at = m_phase == PhaseE::AIR ? m_pos : Vector3{ bm.m12, bm.m13, bm.m14 };
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_far, SurfaceE::SNOW );
        r.draw( m_sides, SurfaceE::SNOW );
        r.draw( m_snow, SurfaceE::PISTE );
        r.draw( m_kickers, SurfaceE::SNOW );
        m_kiss.draw( r, c.m_figure );
        r.draw( m_marks, SurfaceE::PLAIN );
        r.draw( m_props, SurfaceE::BUILT );
        r.draw( m_signs, SurfaceE::SIGN );
        r.draw( m_lamps, SurfaceE::GLOW );
        m_dress.draw( r );
        m_fans.draw( r, c.m_figure );
        m_body.draw( r, c.m_figure, bm, m_outfit, false );
        if ( shadow ) return;
        m_tracks.draw( m_cam, m_light );
        beginPuffs();
        for ( const SprayS &s : m_spray )
        {
            const unsigned char a = static_cast<unsigned char>( clampf( s.m_life * 1.6f, 0.0f, 1.0f ) * 150.0f );
            drawPuff( m_cam, s.m_pos, 0.18f + 0.4f * clampf( 1.0f - s.m_life, 0.0f, 1.0f ), { 246, 249, 255, a },
                      Vector3Normalize( m_light.m_sunDir ) );
        }
        endPuffs();
        // Not through a long lens: a flake close to it would fill the picture.
        if ( m_cam.fovy > 16.0f ) m_snowfall.draw( m_cam );
        drawBeams( m_floods, m_cam, m_light, c.m_settings.m_graphics );   // the floodlights through the haze (at night)
    };
    // Each venue the mountains of its resort.
    r.setPanorama( m_resort->m_panorama, m_panoramaY, m_resort->m_panoramaTurn );
    r.shadowPass( at, 30.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    r.setLampZone( -110.0f, 145.0f, 60.0f, 70.0f );
    r.setFloods( m_floods );
    r.setSnowWear( 0.30f + 0.16f * static_cast<float>( m_event.round() ) + 0.08f * static_cast<float>( m_event.attempt() ) );
    r.setMarks( -1000.0f, 0.0f, 0.0f, 0.0f );
    const float h = m_phase == PhaseE::AIR ? std::max( m_pos.y - groundY( m_pos.x ), 0.0f ) : 0.0f;
    r.setShadow( { at.x, groundY( at.x ) + 0.05f, at.z }, { 1.0f, 0.0f, 0.0f }, { 0.9f + 0.03f * h, 0.5f + 0.02f * h },
                 0.5f * clampf( 1.0f - h / 25.0f, 0.3f, 1.0f ) );
    r.setSubject( at );
    scene( false );
    // The rings on the snow: at the lip for the take-off, where the skis will meet the hill for the opening up.
    if ( m_phase == PhaseE::INRUN && !m_popTapped && untilLip() < 1.2f )
    {
        const KickerS k = kick( m_trick.m_flips );
        drawCueRing3D( -0.4f, m_laneZ, k.m_height + 0.08f, untilLip(), 1.0f, false, [this, k]( float x, float ) { return laneY( x, k ) + 0.08f; } );
    }
    if ( m_phase == PhaseE::AIR && m_openAt < 0.0f && !m_openCmd && !m_assistLand && m_airTime > 0.3f && untilOpen() < 1.2f )
    {
        const float x = m_pos.x + m_vel.x * m_toLand;
        drawCueRing3D( x, m_laneZ, groundY( x ) + 0.06f, untilOpen(), 1.0f, false, [this]( float xx, float ) { return groundY( xx ) + 0.06f; } );
    }
    r.end();
    drawHud( c );
}

// ---------------------------------------------------------------------------------------------------------------------
// The HUD and the guide.

namespace
{

/**
 * @param[in] t  a trick
 * @param[in] k  one of its flips
 * @return the flip's word ("gestreckt", "Schraube", "Doppelschraube")
 */
std::string flipWord( const AerialTrickS &t, int k )
{
    const int n = t.m_twists[k];
    if ( n == 1 ) return L( "Schraube", "full" );
    if ( n == 2 ) return L( "Doppelschraube", "double full" );
    if ( n == 3 ) return L( "Dreifachschraube", "triple full" );
    return t.m_shape[k] == ShapeE::TUCK ? L( "gehockt", "tuck" ) : t.m_shape[k] == ShapeE::PIKE ? L( "gehechtet", "pike" ) : L( "gestreckt", "lay" );
}

/**
 * @param[in] flips  1 .. 3
 * @return its kicker's name
 */
const char *kickerName( int flips )
{
    return flips <= 1 ? L( "Einfach-Kicker", "single kicker" ) : flips == 2 ? L( "Doppel-Kicker", "double kicker" ) : L( "Dreifach-Kicker", "triple kicker" );
}

}   // namespace

void Aerials::drawCueHud( SportContextS &c )
{
    // The ring: closing at the lip (the take-off) or, in the air, for the opening up; its verdict above it.
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       ink = { 250, 250, 252, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const CueWindowS  win = cueWindow( m_difficulty );
    const Vector2     cueAt = { w * 0.5f, hgt * 0.60f };
    CueS              cue;
    cue.m_centre = cueAt;
    cue.m_scale = s * 1.35f;
    cue.m_lead = win.m_lead + 0.25f;
    cue.m_perfect = win.m_perfect;
    cue.m_late = win.m_good;
    const bool twists = m_trick.m_twists[0] + m_trick.m_twists[1] + m_trick.m_twists[2] > 0;
    if ( m_phase == PhaseE::INRUN )
    {
        const float until = untilLip();
        if ( until < cue.m_lead + 0.6f && !m_popTapped )
        {
            cue.m_until = until;
            drawCue( cue );
            drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
            ui.text( twists && !m_assistTwist ? act + L( " dr\xC3\xBC" "cken und halten: Absprung, dann Schraube", " press and hold: take-off, then the twist" )
                                               : act + L( " dr\xC3\xBC" "cken: der Absprung", " press: the take-off" ),
                     w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
        }
        else
            drawCueGlyph( ui, cueAt, s * 1.35f, act, false, 80.0f );
    }
    else if ( m_phase == PhaseE::AIR && m_openAt < 0.0f && !m_openCmd && m_airTime > 0.3f )
    {
        const float until = untilOpen();
        if ( m_assistLand )
        {
            if ( until < 1.0f ) ui.text( L( "Landung: automatisch", "Landing: automatic" ), w * 0.5f, cueAt.y, 24 * s, ink, AlignE::CENTER );
        }
        else if ( until < cue.m_lead + 0.2f )
        {
            cue.m_until = until;
            drawCue( cue );
            drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
            ui.text( act + L( ": \xC3\xB6" "ffnen, die Ski zum Hang", ": open up, the skis to the slope" ), w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
        }
    }
    if ( m_popVerdict != CueVerdictE::NONE && m_phase != PhaseE::AIR ) drawCueVerdict( ui, m_popVerdict, m_popAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_phase == PhaseE::AIR && m_popVerdict != CueVerdictE::NONE && m_openVerdict == CueVerdictE::NONE )
        drawCueVerdict( ui, m_popVerdict, m_popAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_openVerdict != CueVerdictE::NONE ) drawCueVerdict( ui, m_openVerdict, m_openAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
}

void Aerials::drawAirHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    // The flips of the trick: done, on now, to come.
    const int   kf = flipIndex();
    const float y = hgt - 74 * s;
    float       total = 0.0f;
    std::vector<std::string> words;
    for ( int k = 0; k < m_trick.m_flips; ++k )
    {
        words.push_back( flipWord( m_trick, k ) );
        total += ui.width( words.back(), 26 * s ) + ( k > 0 ? 40 * s : 0.0f );
    }
    ui.panel( { w * 0.5f - total * 0.5f - 24 * s, y - 10 * s, total + 48 * s, 48 * s }, glass );
    float x = w * 0.5f - total * 0.5f;
    for ( int k = 0; k < m_trick.m_flips; ++k )
    {
        if ( k > 0 ) x += 40 * s;
        const Color col = k < kf ? good : k == kf && m_openAt < 0.0f ? accent : dim;
        ui.text( words[k], x, y, 26 * s, col );
        x += ui.width( words[k], 26 * s );
    }
    drawCueHud( c );
    // The twists: a counter of what the hold has given, against what the trick asks.
    const int wanted = m_trick.m_twists[0] + m_trick.m_twists[1] + m_trick.m_twists[2];
    if ( wanted > 0 )
    {
        const int   done = std::min( static_cast<int>( std::fabs( m_twist ) / 360.0f + 0.06f ), wanted );
        const float cx = w * 0.5f, cy = hgt - 128 * s;
        ui.panel( { cx - 150 * s, cy - 26 * s, 300 * s, 52 * s }, glass );
        for ( int i = 0; i < wanted; ++i )
        {
            const Vector2 p = { cx - 130 * s + 26 * s + i * 34 * s, cy };
            DrawCircleV( p, 11 * s, i < done ? good : Color{ 60, 70, 90, 255 } );
            DrawCircleLinesV( p, 11 * s, ink );
        }
        std::string msg;
        Color       col = dim;
        if ( m_assistTwist )
            msg = L( "Schrauben: automatisch", "Twists: automatic" );
        else if ( done >= wanted && m_gateHold )
        {
            msg = L( "Loslassen!", "Let go!" );
            col = accent;
        }
        else if ( done < wanted && !m_gateHold && m_openAt < 0.0f )
        {
            msg = act + L( " halten", " hold" );
            col = ink;
        }
        else if ( done < wanted )
            msg = L( "Schraube \xE2\x80\xA6", "Twisting \xE2\x80\xA6" );
        ui.text( msg, cx + 150 * s - 14 * s, cy - 13 * s, 20 * s, col, AlignE::RIGHT );
    }
}

void Aerials::drillHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const std::string title = std::string( L( "Training: Landung ", "Training: landing " ) ) + "\xC3\x97" "10";
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( L( "Aerials", "Aerials" ) ) + " \xC2\xB7 " + venueName(), 40 * s, 32 * s, 28 * s, ink );
    ui.text( title, 40 * s, 70 * s, 20 * s, accent );
    if ( !m_book.m_summary && ( m_phase == PhaseE::AIR || m_phase == PhaseE::INRUN ) )
    {
        if ( m_phase == PhaseE::AIR ) drawAirHud( c );
        if ( !m_drillOpen )
            ui.text( act + L( ": \xC3\xB6" "ffnen, wenn sich der Ring schlie\xC3\x9Ft", ": open up as the ring closes" ), w * 0.5f, hgt * 0.78f,
                     22 * s, ink, AlignE::CENTER );
    }
    drawDrillHud( ui, m_book, title, L( "Winkel zum Hang", "Angle to the slope" ), true,
                  std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 0 ) + "\xC2\xB0",
                  L( "Ski parallel zum Hang", "Skis parallel to the slope" ),
                  act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ), 120 * s );
}

void Aerials::drawHud( SportContextS &c )
{
    if ( m_drill )
    {
        drillHud( c );
        return;
    }
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const RecordS     rec = c.m_settings.best( "aerials", venueName() );

    // The venue, the round, the jump, the player.
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( L( "Aerials", "Aerials" ) ) + " \xC2\xB7 " + venueName(), 40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_event.roundName( m_jumpRound );
    if ( m_event.spec( m_jumpRound ).m_attempts > 1 ) sub += std::string( L( "  \xC2\xB7  Sprung ", "  \xC2\xB7  jump " ) ) + std::to_string( m_jumpAttempt + 1 ) + "/2";
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    // The trick called and its DD; the line to beat.
    if ( m_phase != PhaseE::RESULT && !( m_phase == PhaseE::OUTRUN && m_phaseTime > 1.0f ) )
    {
        ui.panel( { w - 364 * s, 24 * s, 340 * s, 84 * s }, glass );
        ui.text( trickName( m_trick ), w - 194 * s, 30 * s, 24 * s, ink, AlignE::CENTER );
        ui.text( trickCode( m_trick ) + "  \xC2\xB7  DD " + number( trickDD( m_trick, m_female ), 3 ), w - 194 * s, 64 * s, 22 * s, accent, AlignE::CENTER );
        const float cut = m_event.cutLine( m_jumpRound ), lead = m_event.leader();
        std::string line;
        if ( cut > 0.0f )
            line = std::string( L( "Weiter ab ", "To go on: " ) ) + number( cut, 2 );
        else if ( lead > 0.0f )
            line = std::string( L( "F\xC3\xBChrung ", "Lead " ) ) + number( lead, 2 );
        if ( rec.m_points > 0.0f ) line += std::string( line.empty() ? "" : "  \xC2\xB7  " ) + L( "Rekord ", "Record " ) + number( rec.m_points, 2 );
        if ( !line.empty() )
        {
            ui.panel( { w - 364 * s, 114 * s, 340 * s, 40 * s }, glass );
            ui.text( line, w - 194 * s, 122 * s, 20 * s, dim, AlignE::CENTER );
        }
    }

    switch ( m_phase )
    {
    case PhaseE::PICK:
    {
        // The trick list: the called one in the middle, its flips spelled out, its kicker.
        const auto &tricks = aerialTricks();
        const float pw = 700 * s, ph = 340 * s, px = w * 0.5f - pw * 0.5f, py = hgt - ph - 40 * s;
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 210 } );
        for ( int d = -2; d <= 2; ++d )
        {
            const int i = m_pick + d;
            if ( i < 0 || i >= static_cast<int>( tricks.size() ) ) continue;
            const float y = py + 18 * s + ( d + 2 ) * 34 * s;
            const bool  me = d == 0;
            if ( me ) ui.panel( { px + 12 * s, y - 4 * s, pw - 24 * s, 34 * s }, { 255, 196, 40, 50 } );
            const Color col = me ? accent : d == -1 || d == 1 ? ink : dim;
            ui.text( trickName( tricks[i] ), px + 30 * s, y, me ? 26 * s : 22 * s, col );
            ui.text( trickCode( tricks[i] ), px + pw * 0.62f, y + 2 * s, 20 * s, dim );
            ui.text( "DD " + number( trickDD( tricks[i], m_female ), 3 ), px + pw - 30 * s, y, me ? 26 * s : 22 * s, col, AlignE::RIGHT );
        }
        std::string seq;
        for ( int k = 0; k < m_trick.m_flips; ++k )
            seq += ( k > 0 ? "  \xC2\xB7  " : "" ) + ordinal( k + 1, ". Salto ", ". flip " ) + flipWord( m_trick, k );
        ui.text( seq, w * 0.5f, py + 196 * s, 22 * s, ink, AlignE::CENTER );
        ui.text( std::string( kickerName( m_trick.m_flips ) ) + "  \xC2\xB7  " + number( kick( m_trick.m_flips ).m_speed * 3.6f, 0 ) +
                     L( " km/h an der Kante", " km/h at the lip" ),
                 w * 0.5f, py + 228 * s, 20 * s, dim, AlignE::CENTER );
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        ui.text( who + ( c.m_gamepad ? std::string( L( "Stick links/rechts", "Stick left/right" ) ) : std::string( L( "Pfeile links/rechts", "Arrows left/right" ) ) ) +
                     L( ": Sprung w\xC3\xA4hlen   \xC2\xB7   ", ": pick the trick   \xC2\xB7   " ) + act + L( ": los", ": go" ),
                 w * 0.5f, py + 260 * s, 22 * s, accent, AlignE::CENTER );
        int twistsPlanned = 0;
        for ( int t : m_trick.m_twists ) twistsPlanned += t;
        ui.textIn( std::string( L( "Dann: Ring an der Kante = ", "Then: the ring at the lip = " ) ) + act + L( " dr\xC3\xBC" "cken", " press" ) +
                     ( twistsPlanned > 0 ? std::string( L( ", ", ", " ) ) + act + L( " halten = Schrauben", " held = the twists" ) : std::string() ) +
                     L( "; zweiter Ring = Landung", "; the second ring = the landing" ),
                   w * 0.5f, py + 296 * s, 19 * s, pw - 40 * s, dim, AlignE::CENTER );
        break;
    }
    case PhaseE::INRUN:
    {
        // The coach has set the speed: shown, so it is clear the inrun needs no hands. The ring is the player's.
        const float speed = m_v * 3.6f, want = kick( m_trick.m_flips ).m_speed * 3.6f;
        ui.text( std::string( L( "Anfahrt automatisch  \xC2\xB7  ", "Inrun is automatic  \xC2\xB7  " ) ) + number( speed, 0 ) + " km/h  \xC2\xB7  " +
                     L( "Trainer: Tempo ", "coach: speed " ) + ( speed > want - 3.0f ? L( "passt", "is right" ) : L( "wird aufgebaut", "is building" ) ),
                 w * 0.5f, hgt * 0.80f, 20 * s, dim, AlignE::CENTER );
        drawCueHud( c );
        break;
    }
    case PhaseE::AIR:
        drawAirHud( c );
        break;
    case PhaseE::LAND:
    {
        // The landing holds itself; the verdict of the second ring stays up and the crowd's mood shows.
        drawCueHud( c );
        ui.text( m_jump.m_hand ? L( "Hand im Schnee!", "A hand down!" ) : L( "Landung", "Landing" ), w * 0.5f, hgt * 0.60f + 62 * s, 24 * s,
                 m_jump.m_hand ? bad : ink, AlignE::CENTER );
        break;
    }
    case PhaseE::OUTRUN:
    case PhaseE::RESULT:
    {
        // (The marks come in at the kiss and cry, after the outrun.)
        if ( m_phase == PhaseE::OUTRUN ) break;
        if ( m_phase == PhaseE::RESULT && KissCry::shown( m_kissT, m_kissLen ) )
        {
            KissCry::drawPanel( ui, m_kissT, number( m_score.m_points, 2 ),
                                std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) +
                                    ( m_jump.m_fall ? L( " \xC2\xB7 Sturz", " \xC2\xB7 fall" ) : "" ),
                                m_newBest && !m_demo,
                                m_demo ? std::string() : std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": weiter", ": continue" ) );
            break;
        }
        const float pw = 470 * s, tw = 600 * s, gap = 20 * s, ph = 500 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f + 20 * s;
        const TvReveal reveal( "aerials:card", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        const float cx = px + pw * 0.5f;
        float       y = py + 14 * s;
        if ( m_players > 1 )
        {
            ui.text( Race::humanName( m_human, m_players ), cx, y, 22 * s, dim, AlignE::CENTER );
            y += 28 * s;
        }
        const AerialTrickS &done = m_jump.m_done;
        ui.text( done.m_flips > 0 ? trickName( done ) + "  (" + trickCode( done ) + ")" : std::string( L( "kein Salto", "no flip" ) ), cx, y, 24 * s, ink,
                 AlignE::CENTER );
        y += 30 * s;
        if ( trickCode( done ) != trickCode( m_trick ) )
        {
            ui.text( std::string( L( "angesagt: ", "called: " ) ) + trickCode( m_trick ), cx, y, 18 * s, dim, AlignE::CENTER );
            y += 22 * s;
        }
        ui.text( number( m_score.m_points, 2 ), cx, y, 60 * s, m_newBest && !m_demo ? accent : ink, AlignE::CENTER );
        y += 70 * s;
        if ( m_newBest && !m_demo )
        {
            ui.text( L( "NEUER REKORD!", "NEW RECORD!" ), cx, y - 6 * s, 20 * s, accent, AlignE::CENTER );
            y += 20 * s;
        }
        // The five judges: air, form, landing; the highest and the lowest struck.
        const float c0 = px + 40 * s, cA = px + 190 * s, cF = px + 270 * s, cL = px + 350 * s, cT = px + pw - 36 * s;
        ui.text( L( "Luft", "Air" ), cA, y, 17 * s, dim, AlignE::CENTER );
        ui.text( "Form", cF, y, 17 * s, dim, AlignE::CENTER );
        ui.text( L( "Landung", "Landing" ), cL, y, 17 * s, dim, AlignE::CENTER );
        y += 24 * s;
        for ( int j = 0; j < 5; ++j )
        {
            const AerialMarkS &m = m_score.m_marks[j];
            const bool         struck = j == m_score.m_high || j == m_score.m_low;
            const Color        col = struck ? Color{ 120, 128, 145, 255 } : ink;
            ui.text( std::string( L( "Richter ", "Judge " ) ) + std::to_string( j + 1 ), c0, y, 19 * s, dim );
            ui.text( number( m.m_air, 1 ), cA, y, 20 * s, col, AlignE::CENTER );
            ui.text( number( m.m_form, 1 ), cF, y, 20 * s, col, AlignE::CENTER );
            ui.text( number( m.m_landing, 1 ), cL, y, 20 * s, col, AlignE::CENTER );
            ui.text( number( m.total(), 1 ), cT, y, 20 * s, col, AlignE::RIGHT );
            if ( struck ) DrawRectangleRec( { cA - 26 * s, y + 11 * s, cT - cA + 26 * s, 2 * s }, { 120, 128, 145, 255 } );
            y += 26 * s;
        }
        ui.text( number( m_score.m_sum, 1 ) + "  \xC3\x97  DD " + number( m_score.m_dd, 3 ) + "  =  " + number( m_score.m_points, 2 ), cx, y + 4 * s, 22 * s,
                 accent, AlignE::CENTER );
        y += 36 * s;
        // What the judges saw.
        std::string note;
        if ( m_jump.m_fall )
            note = L( "Sturz", "Fall" );
        else
        {
            const float e = m_jump.m_landError;
            note = std::fabs( e ) < 6.0f ? std::string( L( "Ski parallel zum Hang", "skis parallel to the slope" ) )
                                         : number( std::fabs( e ), 0 ) + ( e > 0.0f ? L( "\xC2\xB0 \xC3\xBC" "berdreht", "\xC2\xB0 over-rotated" ) : L( "\xC2\xB0 unterdreht", "\xC2\xB0 under-rotated" ) );
            if ( m_jump.m_hand ) note += L( "  \xC2\xB7  Hand im Schnee", "  \xC2\xB7  hand down" );
        }
        note += std::string( "  \xC2\xB7  " ) +
                ( m_jump.m_pop > 0.9f ? L( "Absprung perfekt", "perfect pop" ) : m_jump.m_popOffset < PopBest ? L( "Absprung zu fr\xC3\xBC" "h", "popped early" ) : L( "Absprung zu sp\xC3\xA4t", "popped late" ) );
        ui.text( note, cx, y, 18 * s, m_jump.m_fall ? bad : dim, AlignE::CENTER );
        y += 30 * s;
        // Where it stands: going on, out, or the medals.
        const int me = m_event.athleteOf( m_human );
        if ( m_phase == PhaseE::RESULT )
        {
            std::string line;
            Color       col = ink;
            if ( m_event.finished() )
            {
                const int p = m_event.place( m_human );
                static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
                static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
                line = std::string( L( "Platz ", "Place " ) ) + std::to_string( p );
                if ( p >= 1 && p <= 3 ) line += "  \xC2\xB7  " + std::string( L( medalDe[p - 1], medalEn[p - 1] ) );
                col = p <= 3 ? accent : ink;
            }
            else if ( m_event.round() > m_jumpRound )
            {
                const bool on = !m_event.out( m_human );
                line = on ? std::string( L( "Weiter: ", "On to " ) ) + m_event.roundName( m_event.round() ) : std::string( L( "Ausgeschieden", "Out" ) );
                col = on ? good : bad;
            }
            else if ( me >= 0 )
                line = std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) + L( " bisher", " so far" );
            ui.text( line, cx, py + ph - 48 * s, 30 * s, col, AlignE::CENTER );
            m_event.draw( ui, { px + pw + gap, py, tw, ph }, m_event.finished() ? m_event.rounds() : m_jumpRound,
                          m_event.finished() ? L( "Ergebnis", "Result" ) : m_event.roundName( m_jumpRound ) );
            const std::string back = backName( c.m_gamepad, c.m_settings );
            std::string       next;
            if ( m_event.finished() )
                next = m_eventMode ? act + L( ": weiter zur Wertung", ": on to the standings" )
                                   : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
            else
            {
                const int up = m_event.humanUp();
                next = act + ": " + ( m_players > 1 && up != m_human ? Race::humanName( up, m_players ) + L( " ist dran", "'s turn" )
                                                                     : m_event.roundName( m_event.round() ) );
            }
            drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 24 * s );
        }
        break;
    }
    }
}

std::string Aerials::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    switch ( m_phase )
    {
    case PhaseE::PICK:
        return L( "Links/rechts: den Sprung w\xC3\xA4hlen \xE2\x80\x93 mehr Salti und Schrauben z\xC3\xA4hlen mehr \xC2\xB7 ",
                  "Left/right: pick the trick \xE2\x80\x93 more flips and twists count more \xC2\xB7 " ) +
               act + L( ": los", ": go" );
    case PhaseE::INRUN: return act + L( " dr\xC3\xBC" "cken, wenn sich der Ring an der Kante schlie\xC3\x9Ft: der Absprung", " as the ring at the lip closes: the take-off" );
    case PhaseE::AIR:
    {
        if ( m_airTime < 0.15f ) return "";
        const int wanted = m_trick.m_twists[0] + m_trick.m_twists[1] + m_trick.m_twists[2];
        if ( m_openAt < 0.0f && untilOpen() < 1.2f && !m_assistLand )
            return act + L( " dr\xC3\xBC" "cken, wenn sich der zweite Ring schlie\xC3\x9Ft: \xC3\xB6" "ffnen, die Ski zum Hang", " as the second ring closes: open up, the skis to the slope" );
        if ( wanted > 0 && !m_assistTwist && static_cast<int>( std::fabs( m_twist ) / 360.0f + 0.06f ) < wanted )
            return act + L( " gedr\xC3\xBC" "ckt halten: die Schrauben (der Z\xC3\xA4hler zeigt sie)", " held: the twists (the counter shows them)" );
        if ( wanted > 0 && !m_assistTwist && m_gateHold && m_openAt < 0.0f ) return L( "Loslassen \xE2\x80\x93 dann der zweite Ring", "Let go \xE2\x80\x93 then the second ring" );
        return L( "Der Salto l\xC3\xA4uft von selbst", "The flip runs by itself" );
    }
    case PhaseE::LAND: return L( "Die Landung h\xC3\xA4lt der Springer selbst", "The jumper holds the landing himself" );
    default: return "";
    }
}

float Aerials::guideTimeScale() const
{
    if ( m_phase == PhaseE::INRUN )
        return toLip( m_s, kick( m_trick.m_flips ) ) / std::max( m_v, 1.0f ) < 0.6f ? 0.45f : 1.0f;
    if ( m_phase == PhaseE::AIR && m_openAt < 0.0f && m_flipping && untilOpen() < 0.7f ) return 0.4f;
    if ( m_phase == PhaseE::LAND ) return 0.6f;
    return 1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The kiss and cry.

void Aerials::startResult()
{
    m_kissT = -1.0f;
    if ( m_drill ) return;
    m_kissT = 0.0f;
    m_kissLen = KissCry::Show;
    const bool         fell = m_jump.m_fall || m_slide > 0.0f;
    const CheerResultE result = KissCry::resultOf( m_event.place( m_human ), m_newBest && !m_demo, fell, m_kissMood );
    if ( fell )
    {
        // The camera stays on the jumper getting up; the tables come when he has shown that all is well.
        if ( m_body.tumble().on() && m_fallClock >= 0.0f )
            m_kissLen = std::max( KissCry::Show, m_body.tumble().doneAt() - m_fallClock + 0.3f );
        return;
    }
    // To the bench: the jumper sits down beside the coach, both look up at the board, the score comes in.
    m_body.seated( true );
    m_body.cheer().start( result, static_cast<unsigned>( m_score.m_points * 10.0f ) + static_cast<unsigned>( m_human ), false,
                          KissCry::ScoreAt, true );
    m_kissCut = true;
    m_camCut = true;
    // (The stands answer a new leader or a record with a wave.)
    if ( result == CheerResultE::WIN || result == CheerResultE::RECORD ) m_fans.wave();
}

}   // namespace coldgold
