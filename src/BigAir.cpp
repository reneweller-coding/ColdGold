/**
 * @file BigAir.cpp
 * @brief Snowboard big air: the profile and the run's physics, the competition, the computer rider, the camera.
 * @author Rene Weller
 */
#include "BigAir.h"

#include "Achievements.h"
#include "Career.h"

#include "BigAirInternal.h"
#include "Commentary.h"
#include "Highlights.h"
#include "Lang.h"
#include "Physics.h"
#include "Rumble.h"

#include <cstdio>
#include <memory>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;       ///< physics step (s)
constexpr float RampFriction = 0.040f;    ///< the board on the ramp's snow
constexpr float RampDrag = 0.2475f;       ///< 0.5 rho Cd A in the crouch (kg/m); divided by the mass in use
constexpr float RiderMass = 78.0f;        ///< rider and board (kg)

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The site's profile.

const char *BigAirVenueS::note() const
{
    return L( m_noteDe, m_noteEn );
}

int bigAirPlaces()
{
    return static_cast<int>( bigAirVenues().size() );
}

std::string bigAirPlaceName( int place )
{
    return bigAirVenues()[static_cast<size_t>( std::clamp( place, 0, bigAirPlaces() - 1 ) )].m_name;
}

const std::vector<int> &bigAirDegrees( BoardFamilyE f )
{
    static const std::vector<int> spin = { 180, 360, 540, 720, 900, 1080, 1260, 1440 };
    static const std::vector<int> cork = { 540, 720, 900, 1080, 1260, 1440 };
    static const std::vector<int> flip = { 360, 720 };
    return f == BoardFamilyE::SPIN ? spin : f == BoardFamilyE::CORK ? cork : flip;
}

int bigAirNearestDegrees( BoardFamilyE f, int deg )
{
    const std::vector<int> &l = bigAirDegrees( f );
    int                     best = l[0];
    for ( int d : l )
        if ( std::abs( d - deg ) < std::abs( best - deg ) ) best = d;
    return best;
}

bool bigAirSafe( const BoardTrickS &t, int difficulty )
{
    static const float limit[3] = { 24.0f, 31.0f, 41.0f };
    return trickDifficulty( t ) <= limit[std::clamp( difficulty, 0, 2 )];
}

BigAir::BigAir( int place )
{
    m_place = std::clamp( place, 0, bigAirPlaces() - 1 );
    m_spec = bigAirVenues()[static_cast<size_t>( m_place )];
    m_scaffold = m_spec.m_style != BigAirStyleE::MOUNTAIN;
    buildProfile();
}

void BigAir::buildProfile()
{
    const BigAirVenueS &v = m_spec;
    const float         dx = 0.1f;
    const float         la = v.m_lipAngle * DegToRad;
    auto                inAngle = [&]( float x )
    {
        // The slope at x (degrees, above 0 falling): the in-run, the curve up into the lip.
        if ( x <= -BigAirKickerLength ) return v.m_inAngle;
        return lerpf( v.m_inAngle, -v.m_lipAngle, smooth01( ( x + BigAirKickerLength ) / BigAirKickerLength ) );
    };
    m_x0 = -200.0f;
    auto build = [&]( float deck )
    {
        m_deck = deck;
        const float landEnd = deck + v.m_landLen + 16.0f;
        const float endX = landEnd + 46.0f;
        m_xEnd = endX;
        const int n = static_cast<int>( ( endX - m_x0 ) / dx ) + 2;
        m_y.assign( static_cast<size_t>( n ), 0.0f );
        auto landAngle = [&]( float x )
        {
            if ( x < deck ) return 0.0f;
            float a = lerpf( 0.0f, v.m_landAngle, smooth01( ( x - deck ) / 4.0f ) ) * ( 1.0f - smooth01( ( x - ( deck + v.m_landLen ) ) / 16.0f ) );
            if ( x > landEnd + 26.0f ) a = -8.0f * smooth01( ( x - landEnd - 26.0f ) / 12.0f );   // the bank that stops the rider
            return a;
        };
        // The landing from the top down, then lifted so that the flat outrun is zero.
        float              yRel = 0.0f;
        std::vector<float> land;
        for ( float x = deck; x <= endX + dx; x += dx )
        {
            land.push_back( yRel );
            yRel -= std::tan( landAngle( x + 0.5f * dx ) * DegToRad ) * dx;
        }
        const float flat = land[static_cast<size_t>( ( landEnd + 4.0f - deck ) / dx )];
        m_yDeck = -flat;
        m_yLip = m_yDeck + v.m_drop;
        const float pit = std::max( m_yDeck - 2.0f, 0.0f );
        const int   i0 = static_cast<int>( std::lround( -m_x0 / dx ) );
        for ( int i = 0; i < n; ++i )
        {
            const float x = m_x0 + static_cast<float>( i ) * dx;
            if ( x >= deck )
                m_y[static_cast<size_t>( i )] = m_yDeck + land[std::min<size_t>( static_cast<size_t>( ( x - deck ) / dx ), land.size() - 1 )];
            else if ( x > 0.0f )
                m_y[static_cast<size_t>( i )] = pit;
        }
        m_y[static_cast<size_t>( i0 )] = m_yLip;
        for ( int i = i0 - 1; i >= 0; --i )
        {
            const float x = m_x0 + ( static_cast<float>( i ) + 0.5f ) * dx;
            m_y[static_cast<size_t>( i )] = m_y[static_cast<size_t>( i + 1 )] + std::tan( inAngle( x ) * DegToRad ) * dx;
        }
    };
    // The landing hill's top goes where a good jump comes down on its upper third: found by halving (the farther the hill's top
    // stands, the farther the jump comes down, a little more than one for one).
    auto reach = [&]( float deck )
    {
        build( deck );
        const Vector3 pos = { 0.0f, m_yLip + BigAirComHeight, 0.0f };
        const Vector3 vel = { v.m_speed * 0.99f * std::cos( la ), v.m_speed * 0.99f * std::sin( la ) + 1.1f, 0.0f };
        float         t = 0, apex = 0, landX = 0;
        predictFlight( pos, vel, t, apex, landX );
        return landX - deck - ( 0.34f * v.m_landLen + 3.0f );
    };
    float dLo = 10.0f, dHi = 90.0f;
    for ( int it = 0; it < 14; ++it )
    {
        const float mid = 0.5f * ( dLo + dHi );
        if ( reach( mid ) > 0.0f )
            dLo = mid;
        else
            dHi = mid;
    }
    const float deck = 0.5f * ( dLo + dHi );
    build( deck );
    // The start: where the in-run gives the speed the venue wants at the lip (halving, the ramp run without a rider).
    auto lipSpeedFrom = [&]( float x0 )
    {
        float x = x0, speed = 0.8f;
        for ( int i = 0; i < 60000 && x < 0.0f; ++i )
        {
            const float a = slopeAt( x ) * DegToRad;
            const float acc = Gravity * std::sin( a ) - RampFriction * Gravity * std::cos( a ) - RampDrag * speed * speed / RiderMass;
            speed = std::max( speed + acc * Step, 0.3f );
            x += speed * std::cos( a ) * Step;
        }
        return speed;
    };
    float lo = -195.0f, hi = -22.0f;
    for ( int i = 0; i < 26; ++i )
    {
        const float mid = 0.5f * ( lo + hi );
        if ( lipSpeedFrom( mid ) > v.m_speed )
            lo = mid;
        else
            hi = mid;
    }
    m_startX = 0.5f * ( lo + hi );
    m_lipSpeed = lipSpeedFrom( m_startX );
    m_s = m_startX;
}

float BigAir::groundY( float x ) const
{
    const float f = clampf( ( x - m_x0 ) / 0.1f, 0.0f, static_cast<float>( m_y.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_y[static_cast<size_t>( i )], m_y[static_cast<size_t>( i + 1 )], f - static_cast<float>( i ) );
}

float BigAir::slopeAt( float x ) const
{
    return std::atan( ( groundY( x - 0.4f ) - groundY( x + 0.4f ) ) / 0.8f ) * RadToDeg;
}

float BigAir::halfWidth( float x ) const
{
    const float narrow = m_scaffold ? 3.2f : 4.5f;
    if ( x < -10.0f ) return narrow;
    if ( x < m_deck ) return lerpf( narrow, 8.5f, smooth01( ( x + 10.0f ) / std::max( m_deck + 10.0f, 1.0f ) ) );
    return lerpf( 8.5f, 12.5f, smooth01( ( x - m_deck ) / 30.0f ) );
}

float BigAir::terrainY( float x, float z ) const
{
    const float cx = clampf( x, m_x0, m_xEnd - 0.2f );
    const float hw = halfWidth( cx ) + 1.2f;
    const float a = std::fabs( z );
    const float edge = groundY( cx );
    if ( a <= hw ) return edge;
    const float d = a - hw;
    if ( m_scaffold )
    {
        // The landing hill is a built mound: its flanks fall away steeply to the stadium floor.
        return cx >= m_deck - 1.0f ? std::max( 0.0f, edge - d * 1.3f ) : 0.0f;
    }
    // A hillside: the banks rise beside the lane, the hills of the valley further out.
    const float rise = 0.20f * d + 0.0035f * std::min( d, 260.0f ) * std::min( d, 260.0f );
    const float hills = ( fbm( x * 0.005f + 4.0f, z * 0.005f - 2.0f ) - 0.5f ) * 200.0f * smooth01( ( d - 60.0f ) / 400.0f );
    const float bumps = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 4.0f * smooth01( d / 15.0f );
    return edge + rise + hills + bumps;
}

void BigAir::predictFlight( Vector3 pos, Vector3 vel, float &time, float &apex, float &landX ) const
{
    time = 0.0f;
    apex = 0.0f;
    for ( int i = 0; i < 4000; ++i )
    {
        const float speed = Vector3Length( vel );
        vel.y -= Gravity * Step;
        vel = vel - vel * ( BigAirDragK * speed * Step );
        pos = pos + vel * Step;
        time += Step;
        apex = std::max( apex, pos.y - BigAirComHeight - m_yLip );
        if ( pos.y - BigAirComHeight <= groundY( pos.x ) ) break;
    }
    landX = pos.x;
}

float BigAir::lipSpeed( int venue )
{
    const BigAir b( venue );
    return b.m_lipSpeed;
}

void BigAir::landingZone( int venue, float &landing, float &deck, float &air )
{
    const BigAir b( venue );
    const float  la = b.m_spec.m_lipAngle * DegToRad;
    float        apex = 0.0f;
    b.predictFlight( { 0.0f, b.m_yLip + BigAirComHeight, 0.0f },
                     { b.m_lipSpeed * 0.994f * std::cos( la ), b.m_lipSpeed * 0.994f * std::sin( la ) + 1.4f, 0.0f }, air, apex, landing );
    deck = b.m_deck;
}

// ---------------------------------------------------------------------------------------------------------------------
// The run.

BigAir::BigAir( SportContextS &c, int place ) : BigAir( place )
{
    m_resort = &resortByKey( m_spec.m_resort );
    m_light = resortLight( *m_resort, weatherOf( c, m_spec.m_light ) );
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_launch.m_difficulty >= 0 ? c.m_launch.m_difficulty : c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_eventMode = c.m_event;
    m_quick = c.m_event ? std::clamp( c.m_quick, 0, 2 ) : 0;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    m_gfx = std::clamp( c.m_settings.m_graphics, 0, 2 );
    m_tutorialOn = c.m_tutorial && !m_eventMode && m_players == 1;
    m_assistLand = assist( c, AssistE::LAND );
    m_assistGrab = assist( c, AssistE::SECOND );
    m_rng = Rng( 2718u + static_cast<unsigned>( GetTime() * 1000.0 ) * ( m_demo ? 0u : 1u ) + static_cast<unsigned>( m_place ) * 11u );
    if ( c.m_weatherSeed ) m_rng = Rng( c.m_weatherSeed + static_cast<unsigned>( m_place ) * 11u );
    m_lucky = Rng( 99u + static_cast<unsigned>( m_place ) );
    m_goofy[0] = c.m_settings.stat( "snowboard_goofy" ) > 0.5f;
    m_goofy[1] = !m_goofy[0];
    buildMeshes();
    m_body.load();
    {
        // The kiss and cry at the end of the outrun, inside the boards before the banner, looking back up the landing.
        const float x = m_xEnd - 17.0f, z = halfWidth( x ) - 4.6f;
        m_kiss.place( { x, terrainY( x, z ), z }, { -1.0f, 0.0f, -0.55f }, 17u + static_cast<unsigned>( m_place ) * 3u,
                      []( const void *h, float x, float z ) { return static_cast<const BigAir *>( h )->terrainY( x, z ); },
                      this );
    }
    newEvent();
}

BigAir::~BigAir()
{
    for ( Mesh *m : { &m_snow, &m_sides, &m_far, &m_steel, &m_signs, &m_lamps, &m_marks } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_body.unload();
    m_kiss.unload();
}

void BigAir::dress( int human )
{
    dressBoarder( m_outfit, human, m_female );
}

void BigAir::newEvent()
{
    // The short form (the games, the season, the daily challenge, the party): the final alone, all twenty start.
    std::vector<BoardRoundS> rounds = { { "Qualifikation", "Qualification", 3, 2, 0 }, { "Finale", "Final", 3, 2, 12 } };
    if ( m_quick > 0 ) rounds = { { "Finale", "Final", m_quick == 2 ? 1 : 3, m_quick == 2 ? 1 : 2, 0 } };
    m_event.start( rounds, 20, m_players, m_female, m_difficulty, static_cast<unsigned>( m_rng.next() ),
                   []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
                   { return computerBoardRun( a, round, attempt, rng, what, dir, false ); } );
    toTop();
}

BoardTrickS BigAir::demoTrick() const
{
    // The computer rider: a spin that grows run by run and round by round, each run the other way round, a new grab each.
    static const int deg[2][3] = { { 540, 720, 900 }, { 720, 900, 1080 } };
    BoardTrickS      t;
    t.m_family = m_jumpAttempt == 2 && m_jumpRound > 0 ? BoardFamilyE::CORK : BoardFamilyE::SPIN;
    t.m_degrees = deg[std::clamp( m_jumpRound, 0, 1 )][std::clamp( m_jumpAttempt, 0, 2 )];
    t.m_dir = m_jumpAttempt % 2 == 0 ? 1 : -1;
    t.m_grab = static_cast<GrabE>( ( m_jumpAttempt * 2 + m_jumpRound ) % GrabCount );
    return t;
}

BoardTrickS BigAir::defaultTrick( SportContextS &c ) const
{
    BoardTrickS t;
    t.m_family = static_cast<BoardFamilyE>( std::clamp( static_cast<int>( c.m_settings.stat( "bigair_family" ) ), 0, 1 ) );
    t.m_degrees = bigAirNearestDegrees( t.m_family, c.m_settings.stat( "bigair_deg" ) > 0.0f ? static_cast<int>( c.m_settings.stat( "bigair_deg" ) ) : 540 );
    t.m_dir = c.m_settings.stat( "bigair_dir" ) < 0.0f ? -1 : 1;
    t.m_grab = static_cast<GrabE>( std::clamp( static_cast<int>( c.m_settings.stat( "bigair_grab" ) ), 0, GrabCount - 1 ) );
    // The beginner starts with a safe trick, and the second run goes the other way round (it is the one that counts twice).
    if ( m_assistLand && !bigAirSafe( t, 0 ) )
    {
        t.m_degrees = 540;
        t.m_family = BoardFamilyE::SPIN;
    }
    const int taken = m_event.directionTaken( m_human );
    if ( taken >= 0 && taken == trickDirection( t ) ) t.m_dir = -t.m_dir;
    return t;
}

void BigAir::toTop()
{
    m_replay.clear();
    m_replayed = false;
    m_phase = PhaseE::PICK;
    m_phaseTime = 0.0f;
    m_human = std::max( m_event.humanUp(), 0 );
    m_jumpRound = m_event.round();
    m_jumpAttempt = m_event.attempt();
    dress( m_human );
    const int me = m_event.athleteOf( m_human );
    if ( me >= 0 && me < static_cast<int>( m_event.field().size() ) ) commentary().startNumber( me + 1, m_event.field()[static_cast<size_t>( me )].m_nation );
    m_s = m_startX;
    m_v = 0.0f;
    m_pos = { m_s, groundY( m_s ), 0.0f };
    m_vel = { 0, 0, 0 };
    m_air = BoardAir();
    m_popQ = 0.0f;
    m_popVerdict = CueVerdictE::NONE;
    m_popAge = 9.0f;
    m_popTapped = false;
    m_apex = 0.0f;
    m_airTime = 0.0f;
    m_crouch = 0.3f;
    m_absorb = 0.0f;
    m_slide = 0.0f;
    m_kissT = -1.0f;
    m_body.tumble().stop();
    m_body.cheer().stop();
    m_body.seated( false );
    m_braked = false;
    m_newBest = false;
    m_tapWait = false;
    m_run = BoardRunS{};
    m_score = BoardScoreS{};
    m_camCut = true;
    m_chase.reset();
    m_pickFresh = true;
    m_judgedRun = false;
    m_judged = false;
    m_trick = m_demo ? demoTrick() : m_trick;
}

void BigAir::push()
{
    m_phase = PhaseE::INRUN;
    m_phaseTime = 0.0f;
    m_v = 0.8f;
    m_popTapped = false;
    m_popQ = 0.0f;
    m_popVerdict = CueVerdictE::NONE;
    m_camCut = true;
    BoardHumanS h;
    h.m_err = 0.03f;
    h.m_anticipate = true;
    m_pilot.begin( h, m_lucky );
}

float BigAir::untilLip() const
{
    // The in-run flown on from here without changes: the ring must close exactly at the lip.
    float x = m_s, v = std::max( m_v, 0.3f ), t = 0.0f;
    for ( int i = 0; i < 12000 && x < 0.0f; ++i )
    {
        const float a = slopeAt( x ) * DegToRad;
        v = std::max( v + ( Gravity * std::sin( a ) - RampFriction * Gravity * std::cos( a ) - RampDrag * v * v / RiderMass ) * Step, 0.3f );
        x += v * std::cos( a ) * Step;
        t += Step;
    }
    return t;
}

void BigAir::takeOff()
{
    m_apexNoted = m_popNoted = false;
    const float la = m_spec.m_lipAngle * DegToRad;
    const float f = 0.94f + 0.06f * m_popQ;
    const float speed = m_v * f;
    m_vel = { speed * std::cos( la ), speed * std::sin( la ) + 1.4f * m_popQ, 0.0f };
    m_pos = { 0.0f, m_yLip + BigAirComHeight, 0.0f };
    float t = 0, apex = 0, landX = 0;
    predictFlight( m_pos, m_vel, t, apex, landX );
    BoardAirSetupS s;
    s.m_trick = m_trick;
    s.m_difficulty = m_difficulty;
    s.m_assistLand = m_assistLand;
    s.m_assistGrab = m_assistGrab;
    s.m_tapLanding = true;
    s.m_airTime = t;
    s.m_pop = m_popQ;
    s.m_height = apex;
    s.m_distance = landX;
    m_air.begin( s );
    m_airTime = 0.0f;
    m_apex = 0.0f;
    m_phase = PhaseE::AIR;
    m_phaseTime = 0.0f;
    m_crouch = 0.15f;
    m_camCut = true;   // the cut from the chase camera to the television's view
}

void BigAir::touchDown()
{
    const float   x = m_pos.x;
    const float   a = slopeAt( x ) * DegToRad;
    const Vector3 tangent = { std::cos( a ), -std::sin( a ), 0.0f };
    m_s = x;
    m_v = std::max( Vector3DotProduct( m_vel, tangent ), 0.0f ) * 0.93f;
    m_pos = { x, groundY( x ), 0.0f };
    m_landedNow = true;
    m_absorb = 1.0f;
    m_phase = PhaseE::OUTRUN;
    m_phaseTime = 0.0f;
}

void BigAir::step( const BoardCtrlS &c )
{
    switch ( m_phase )
    {
    case PhaseE::INRUN:
    {
        if ( c.m_tap && !m_popTapped )
        {
            const CueWindowS w = cueWindow( m_difficulty );
            const float      lead = untilLip();
            if ( lead <= w.m_open )
            {
                m_popVerdict = cueJudge( lead, w );
                m_popQ = m_popVerdict == CueVerdictE::PERFECT ? 1.0f : m_popVerdict == CueVerdictE::GOOD ? 0.75f : 0.35f;
                m_popAge = 0.0f;
                m_popTapped = true;
            }
        }
        const float a = slopeAt( m_s ) * DegToRad;
        m_v = std::max( m_v + ( Gravity * std::sin( a ) - RampFriction * careerBoost().m_glide * Gravity * std::cos( a ) - RampDrag * m_v * m_v / RiderMass ) * Step, 0.3f );   // a career's base
        m_s += m_v * std::cos( a ) * Step;
        m_pos = { m_s, groundY( m_s ), 0.0f };
        if ( m_s >= 0.0f )
        {
            if ( !m_popTapped )
            {
                m_popQ = 0.1f;
                m_popVerdict = CueVerdictE::LATE;
                m_popAge = 0.0f;
            }
            takeOff();
        }
        break;
    }
    case PhaseE::AIR:
    {
        const float speed = Vector3Length( m_vel );
        m_vel.y -= Gravity * Step;
        m_vel = m_vel - m_vel * ( BigAirDragK * speed * Step );
        m_pos = m_pos + m_vel * Step;
        m_airTime += Step;
        m_apex = std::max( m_apex, m_pos.y - BigAirComHeight - m_yLip );
        // A press just after the lip is a late take-off: the word, a poor pop in the judges' eyes.
        if ( c.m_tap && !m_popTapped && m_airTime < 0.30f )
        {
            m_popTapped = true;
            m_popVerdict = CueVerdictE::LATE;
            m_popAge = 0.0f;
            m_popQ = 0.35f;
        }
        m_air.step( Step, c );
        if ( m_pos.y - BigAirComHeight <= groundY( m_pos.x ) ) touchDown();
        break;
    }
    case PhaseE::OUTRUN:
    case PhaseE::RESULT:
    {
        // The landing's window runs on for a moment; the board rides on (also behind the judges' card, which comes up as soon as
        // the run is marked, so the rider does not stand about without a score).
        if ( !m_air.done() ) m_air.step( Step, c );
        const float a = slopeAt( m_s ) * DegToRad;
        const bool  fell = m_slide > 0.0f;
        float       acc = Gravity * std::sin( a ) - ( fell ? 0.30f : RampFriction ) * Gravity * std::cos( a ) - 0.0016f * m_v * m_v;
        if ( std::fabs( a ) < 0.12f && ( m_phaseTime > 1.0f || m_phase == PhaseE::RESULT ) ) acc -= 3.6f;
        m_v = std::max( m_v + acc * Step, 0.0f );
        m_s = std::min( m_s + m_v * std::cos( a ) * Step, m_xEnd - 3.0f );
        m_pos = { m_s, groundY( m_s ), 0.0f };
        m_absorb = approach( m_absorb, 0.0f, 3.0f, Step );
        m_phaseTime += 0.0f;
        break;
    }
    default: break;
    }
}

void BigAir::judge()
{
    m_run = m_air.result();
    m_run.m_pop = m_popQ;
    if ( tumbleForcedAt() >= 0.0f ) m_run.m_fall = true;   // (COLDGOLD_FALL: every landing a fall, to look at them)
    m_score = judgeRun( m_run, BigAirAmplitudeReach, m_rng );
    if ( m_run.m_fall ) m_slide = 1.0f;
    ++m_jumps;
    m_judged = true;
}

BoardRunS BigAir::simulate( int venue, const BoardTrickS &trick, const BoardHumanS &human, int diff, bool assist, unsigned seed )
{
    // The sites are built once (the profile takes a moment) and reset for every jump.
    static std::vector<std::unique_ptr<BigAir>> sites;
    if ( sites.empty() ) sites.resize( static_cast<size_t>( bigAirPlaces() ) );
    const size_t index = static_cast<size_t>( std::clamp( venue, 0, bigAirPlaces() - 1 ) );
    if ( !sites[index] ) sites[index].reset( new BigAir( venue ) );
    BigAir &b = *sites[index];
    Rng     rng( seed * 7919u + 13u );
    b.m_difficulty = diff;
    b.m_assistLand = b.m_assistGrab = assist;
    b.m_trick = trick;
    b.m_air = BoardAir();
    b.m_popTapped = false;
    b.m_popQ = 0.0f;
    b.m_airTime = 0.0f;
    b.m_apex = 0.0f;
    b.m_slide = 0.0f;
    b.m_phaseTime = 0.0f;
    b.m_pilot.begin( human, rng );
    b.m_phase = PhaseE::INRUN;
    b.m_s = b.m_startX;
    b.m_v = 0.8f;
    for ( int i = 0; i < 240 * 30 && !( b.m_phase == PhaseE::OUTRUN && b.m_air.done() ); ++i )
    {
        BoardCtrlS c;
        if ( b.m_phase == PhaseE::INRUN )
            c.m_tap = b.m_pilot.popNow( b.untilLip() );
        else
        {
            c = b.m_pilot.air( b.m_air );
            if ( b.m_phase == PhaseE::AIR && !b.m_popTapped ) c.m_tap = b.m_pilot.popNow( -b.m_airTime );
        }
        b.step( c );
    }
    BoardRunS r = b.m_air.result();
    r.m_pop = b.m_popQ;
    return r;
}

// ---------------------------------------------------------------------------------------------------------------------
// The pose and the body.

BoardPoseS BigAir::pose() const
{
    BoardLookS l;
    l.m_goofy = m_goofy[m_human];
    switch ( m_phase )
    {
    case PhaseE::PICK:
        l.m_flex = 0.22f;
        l.m_arms = 0.0f;
        break;
    case PhaseE::INRUN:
    {
        // A crouch, deeper through the curve into the lip, then the legs spring.
        const float x = m_s;
        const float kick = smooth01( ( x + BigAirKickerLength ) / 7.0f ) * ( 1.0f - smooth01( ( x + 4.5f ) / 4.0f ) );
        l.m_flex = 0.55f + 0.30f * kick - 0.55f * smooth01( ( x + 3.0f ) / 3.0f );
        l.m_arms = 0.5f;
        l.m_lean = 0.1f;
        // The wind-up for a spin: through the curve the shoulders and the arms turn against the spin's way, and in
        // the last metre and a half before the lip they throw round into it (the board follows in the air).
        const float dir = m_trick.m_family == BoardFamilyE::FLIP || m_trick.m_degrees <= 0 ? 0.0f : static_cast<float>( m_trick.m_dir );
        const float load = smooth01( ( x + 9.0f ) / 5.0f ), release = smooth01( ( x + 1.6f ) / 1.6f );
        l.m_wind = dir * ( -0.75f * load * ( 1.0f - release ) + 0.45f * release );
        break;
    }
    case PhaseE::AIR:
    {
        l.m_flex = 0.34f + 0.40f * m_air.grabAmount();
        l.m_arms = clampf( m_air.rate() / 420.0f, 0.0f, 1.0f );
        l.m_grab = m_air.grabAmount();
        l.m_grabKind = m_trick.m_grab;
        l.m_lift = 0.04f;
        // Just off the lip the knees are still bent from the take-off.
        l.m_flex = std::max( l.m_flex, 0.62f * ( 1.0f - smooth01( m_airTime / 0.35f ) ) );
        l.m_headTurn = 0.4f * clampf( m_air.rate() / 400.0f, 0.0f, 1.0f ) + 0.3f;
        // The shoulders lead the spin off the lip, then the body has caught up.
        {
            const float dir = m_trick.m_family == BoardFamilyE::FLIP || m_trick.m_degrees <= 0 ? 0.0f : static_cast<float>( m_trick.m_dir );
            l.m_wind = dir * 0.45f * ( 1.0f - smooth01( m_airTime / 0.45f ) );
        }
        break;
    }
    default:
        l.m_flex = 0.35f + 0.50f * m_absorb;
        l.m_arms = 0.2f;
        l.m_fall = m_slide > 0.0f;
        break;
    }
    return poseOf( l );
}

Matrix BigAir::bodyMatrix() const
{
    const bool   goofy = m_goofy[m_human];
    const Matrix yaw = MatrixRotateY( goofy ? Pi : 0.0f );
    if ( m_phase == PhaseE::AIR )
    {
        const float   pitch = clampf( std::atan2( m_vel.y, m_vel.x ), -0.9f, 0.9f ) * 0.55f;
        const Matrix  r = MatrixMultiply( MatrixMultiply( yaw, m_air.rotation() ), MatrixRotateZ( pitch ) );
        const Vector3 off = Vector3Transform( m_body.com(), r );
        return MatrixMultiply( r, MatrixTranslate( m_pos.x - off.x, m_pos.y - off.y, m_pos.z - off.z ) );
    }
    const float a = slopeAt( m_s ) * DegToRad;
    Matrix      r = MatrixMultiply( yaw, MatrixRotateZ( -a ) );
    if ( m_slide > 0.0f ) r = MatrixMultiply( MatrixMultiply( yaw, MatrixRotateX( goofy ? 1.25f : -1.25f ) ), MatrixRotateZ( -a ) );
    return MatrixMultiply( r, MatrixTranslate( m_s, groundY( m_s ), m_pos.z ) );
}

// ---------------------------------------------------------------------------------------------------------------------
// The frame.

void BigAir::pickInput( SportContextS &c, const InputS &in )
{
    BoardTrickS &t = m_trick;
    if ( m_pickFresh )
    {
        m_pickFresh = false;
        t = defaultTrick( c );
    }
    if ( in.m_left ) t.m_dir = 1;
    if ( in.m_right ) t.m_dir = -1;
    const std::vector<int> &l = bigAirDegrees( t.m_family );
    int                     idx = 0;
    for ( size_t i = 0; i < l.size(); ++i )
        if ( l[i] == t.m_degrees ) idx = static_cast<int>( i );
    if ( in.m_up ) idx = std::min( idx + 1, static_cast<int>( l.size() ) - 1 );
    if ( in.m_down ) idx = std::max( idx - 1, 0 );
    t.m_degrees = l[static_cast<size_t>( idx )];
    if ( in.m_camera )
    {
        t.m_family = static_cast<BoardFamilyE>( ( static_cast<int>( t.m_family ) + 1 ) % 3 );
        t.m_degrees = bigAirNearestDegrees( t.m_family, t.m_degrees );
    }
    if ( in.m_alt && !m_altWas ) t.m_grab = static_cast<GrabE>( ( static_cast<int>( t.m_grab ) + 1 ) % GrabCount );
}

void BigAir::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_popAge += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool action = in.m_jump.m_action;
    // The replay of the run (TrickReplay.h) before the kiss and cry: the action button skips it, the camera button
    // changes the camera.
    if ( m_replay.on() && m_replay.update( dt, action && !m_demo, in.m_camera ) )
    {
        m_replay.show( m_body );
        m_cam = m_replay.camera( [this]( float x, float z ) { return sightY( x, z ); }, dt );   // the drone over the stands too
        m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
        c.m_audio.setSkis( 0.0f, 0.0f );
        c.m_audio.setWind( 0.05f, 0.4f );
        c.m_audio.setCrowd( 0.35f, m_cheer );
        return;
    }
    switch ( m_phase )
    {
    case PhaseE::PICK:
    {
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "pick" );
        if ( !m_demo ) pickInput( c, in );
        if ( !m_demo && action && m_phaseTime > 0.35f )
        {
            c.m_settings.m_stats["bigair_family"] = static_cast<float>( static_cast<int>( m_trick.m_family ) );
            c.m_settings.m_stats["bigair_deg"] = static_cast<float>( m_trick.m_degrees );
            c.m_settings.m_stats["bigair_dir"] = static_cast<float>( m_trick.m_dir );
            c.m_settings.m_stats["bigair_grab"] = static_cast<float>( static_cast<int>( m_trick.m_grab ) );
        }
        if ( ( !m_demo && action && m_phaseTime > 0.35f ) || ( m_demo && m_phaseTime > 1.6f ) )
        {
            push();
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            tutorialEvent( c, "go" );
        }
        break;
    }
    case PhaseE::RESULT:
        m_accum += dt;
        while ( m_accum >= PhysicsStep )
        {
            step( BoardCtrlS{} );
            m_accum -= PhysicsStep;
        }
        // (A button during the kiss and cry goes on to the tables.)
        if ( !m_demo && action && m_phaseTime > 0.8f && KissCry::shown( m_kissT, m_kissLen ) )
            m_kissT = m_kissLen;
        else if ( m_demo ? m_phaseTime > 2.5f + m_kissLen : ( action && m_phaseTime > 0.8f ) )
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
        if ( action ) m_tapWait = true;
        const PhaseE before = m_phase;
        m_accum += dt;
        while ( m_accum >= PhysicsStep )
        {
            BoardCtrlS ctrl;
            if ( m_demo )
            {
                if ( m_phase == PhaseE::INRUN )
                    ctrl.m_tap = m_pilot.popNow( untilLip() );
                else
                {
                    ctrl = m_pilot.air( m_air );
                    if ( m_phase == PhaseE::AIR && !m_popTapped ) ctrl.m_tap = m_pilot.popNow( -m_airTime );
                }
            }
            else
            {
                ctrl.m_tap = m_tapWait;
                ctrl.m_hold = in.m_hold;
                ctrl.m_grab = in.m_alt;
            }
            m_tapWait = false;
            step( ctrl );
            m_accum -= PhysicsStep;
        }
        if ( before == PhaseE::INRUN && m_phase == PhaseE::AIR && !m_demo ) haptic( HapticE::LAUNCH );
        // The tutorial's moments.
        if ( m_phase == PhaseE::INRUN && untilLip() < 1.2f ) tutorialEvent( c, "ring" );
        if ( m_popTapped ) tutorialEvent( c, "pop" );
        if ( m_phase == PhaseE::AIR )
        {
            tutorialEvent( c, "spin" );
            if ( m_air.releaseNow() ) tutorialEvent( c, "target" );
            if ( m_air.time() > 0.3f * m_air.setup().m_airTime ) tutorialEvent( c, "grab" );
            if ( in.m_alt ) tutorialEvent( c, "grabbed" );
            if ( m_air.left() < 1.0f ) tutorialEvent( c, "landring" );
        }
        if ( m_air.landTapped() ) tutorialEvent( c, "landtap" );
        const bool over = m_phase == PhaseE::OUTRUN &&
                          ( ( m_v <= 0.05f && m_phaseTime > 2.0f ) || ( m_judgedRun && m_phaseTime > 1.8f ) ||
                            m_phaseTime > 8.0f );
        if ( over && !m_replayed && !m_tutorialOn )
        {
            // The replay first: the television camera beside the kicker as in the flight.
            m_replayed = true;
            const float side = m_goofy[m_human] ? -1.0f : 1.0f;
            m_replay.start( [this, side]( Vector3 top ) {
                const float cx = clampf( 10.0f + top.x * 0.45f, 8.0f, m_deck + 30.0f );
                return clearView( Vector3{ cx, std::max( { terrainY( cx, sideZ( side ) ) + 3.0f, top.y - 1.0f, cameraTower( cx ) } ), sideZ( side ) }, top );
            } );
        }
        else if ( over && !m_replay.on() )
        {
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
            startResult();
            tutorialEvent( c, "result" );
        }
        break;
    }
    }
    m_altWas = in.m_alt;

    // A competition's recap: a perfect pop, the rider just off the lip (the chase camera turning to the side); the rider at
    // the top of the flight, in the middle of the trick.
    if ( m_phase == PhaseE::AIR && !m_popNoted && m_airTime >= 0.25f )
    {
        m_popNoted = true;
        if ( m_popVerdict == CueVerdictE::PERFECT )
            highlights().noteEvent( HighlightE::PERFECT, L( "Perfekter Absprung", "Perfect pop" ), "", m_popQ );
    }
    if ( m_phase == PhaseE::AIR && !m_apexNoted && m_vel.y <= 0.0f )
    {
        m_apexNoted = true;
        highlights().noteEvent( HighlightE::SCENE, L( "Hoch \xC3\xBC" "ber dem Kicker", "High above the kicker" ), number( m_apex, 1 ) + " m",
                                m_apex );
    }

    // The touchdown: a knock, the snow thrown up.
    if ( m_landedNow )
    {
        m_landedNow = false;
        c.m_audio.thump( 0.8f );
        m_fx.landing( m_pos, { m_v, 0.0f, 0.0f }, 0.9f );   // from the height of a big air kicker: a big ring of snow
        m_chase.bump( 0.5f );
    }
    // The landing's window closes after a moment: the judges mark the run.
    if ( ( m_phase == PhaseE::OUTRUN || m_phase == PhaseE::RESULT ) && m_air.done() && !m_judgedRun && m_air.touched() )
    {
        m_judgedRun = true;
        judge();
        if ( !m_demo ) ( m_run.m_fall ? haptic( HapticE::FALL ) : haptic( HapticE::LANDING_SOFT, m_run.m_land ) );
        if ( m_run.m_fall ) commentary().react( ReactE::FALL );
    }
    if ( m_judged )
    {
        m_judged = false;
        m_event.humanScored( m_score.m_points, trickName( m_run.m_done, m_goofy[m_human] ), trickDirection( m_run.m_done ) );
        RecordS &rec = c.m_settings.record( "bigair", venueName() );
        m_newBest = m_score.m_points > rec.m_points;
        if ( m_newBest && !m_demo )
        {
            rec.m_points = m_score.m_points;
            c.m_settings.logRecord( "bigair:" + venueName(), m_score.m_points );
            c.m_audio.fanfare( false );
        }
        if ( m_run.m_landed && m_score.m_points > 75.0f ) c.m_audio.cowbells( 3.0f );
        if ( m_run.m_landed && m_run.m_land >= 0.95f ) unlockAchievement( c.m_settings, "BIGAIR_STICK" );
        if ( m_run.m_landed && m_run.m_done.m_degrees >= 1080 ) unlockAchievement( c.m_settings, "BIGAIR_1080" );
        commentary().finish( m_score.m_points, UnitE::POINTS, m_event.place( m_human ), static_cast<int>( m_event.field().size() ),
                             m_newBest ? BestE::SCORE : BestE::NONE );
    }
    // The stop in the finish (the outrun's flat brakes the board): the board turned across, a sheet of snow ahead.
    const bool braking = ( m_phase == PhaseE::OUTRUN || m_phase == PhaseE::RESULT ) && m_slide <= 0.0f && m_v > 4.0f &&
                         std::fabs( slopeAt( m_s ) * DegToRad ) < 0.12f && m_phaseTime > 1.0f;
    if ( braking && !m_braked )
    {
        m_braked = true;
        m_fx.hockeyStop( m_pos, { m_v, 0.0f, 0.0f } );
    }
    m_fx.tracks().add( 0, m_pos + Vector3{ 0.0f, 0.03f, 0.0f },
                       ( m_phase == PhaseE::INRUN || m_phase == PhaseE::OUTRUN || m_phase == PhaseE::RESULT ) && m_slide <= 0.0f && m_v > 0.3f,
                       { 0.06f, m_braked ? 0.8f : 0.1f, 1.0f } );
    m_fx.update( dt );

    // A real fall (Tumble.h): thrown at the touch-down with the run's speed, on the landing slope, the board under
    // the boots; the rider gets up and shows that all is well.
    if ( m_slide <= 0.0f )
        m_fallClock = -1.0f;
    else if ( m_fallClock < 0.0f )
    {
        const float  a = slopeAt( m_s ) * DegToRad;
        const Matrix r = MatrixMultiply( MatrixRotateY( m_goofy[m_human] ? Pi : 0.0f ), MatrixRotateZ( -a ) );
        TumbleStartS ts;
        ts.m_frame = MatrixMultiply( r, MatrixTranslate( m_s, groundY( m_s ), m_pos.z ) );
        ts.m_vel = Vector3{ std::cos( a ), -std::sin( a ), 0.0f } * m_v;
        ts.m_side = m_goofy[m_human] ? -1.0f : 1.0f;
        ts.m_cause = TumbleCauseE::SIDE;
        ts.m_gear = TumbleGearE::BOARD;
        ts.m_seed = static_cast<unsigned>( m_jumps ) * 53u + static_cast<unsigned>( m_s * 3.0f ) + 7u;
        ts.m_spin = clampf( m_v / 16.0f, 0.5f, 1.2f );
        m_body.tumble().start(
            ts, []( const void *b, float x, float ) { return static_cast<const BigAir *>( b )->groundY( x ); }, this );
        m_fallClock = 0.0f;
    }
    else
        m_fallClock += dt;
    m_body.fallAt( m_fallClock );
    if ( m_kissT >= 0.0f ) m_kissT += dt;
    m_body.cheerAt( m_body.isSeated() ? m_kissT : -1.0f );
    {
        // The rider's body with the motion layer, on the site's clock (on the kiss and cry's bench after the run).
        MotionCueS cue;
        cue.m_world = m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
        cue.m_clock = m_clock;
        cue.m_cut = m_kissCut;
        m_kissCut = false;
        m_body.update( c.m_figure, m_female ? 1 : 0, pose(), &cue );
        if ( m_phase == PhaseE::INRUN || m_phase == PhaseE::AIR || m_phase == PhaseE::OUTRUN )
            m_replay.record( m_clock, bodyMatrix(), m_body, m_phase == PhaseE::AIR );
    }
    m_kiss.update( c.m_figure, m_body.isSeated() ? m_kissT : -1.0f, m_kissMood, m_cam.position, dt );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const bool  good = m_air.touched() && m_run.m_landed;
    const float want = good ? ( m_phase == PhaseE::RESULT ? 0.5f : 1.0f ) : m_phase == PhaseE::AIR ? 0.5f : 0.2f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    const float speed = m_phase == PhaseE::AIR ? Vector3Length( m_vel ) : m_v;
    c.m_audio.setWind( 0.05f + 0.55f * clampf( speed / 24.0f, 0.0f, 1.0f ), 0.4f );
    c.m_audio.setSkis( m_phase == PhaseE::INRUN || ( m_phase == PhaseE::OUTRUN && m_slide <= 0.0f ) ? clampf( m_v / 20.0f, 0.0f, 1.0f ) * 0.5f : 0.0f, 0.0f );
    c.m_audio.setCrowd( 0.35f, m_cheer );
}

// ---------------------------------------------------------------------------------------------------------------------
// The camera.

float BigAir::sideZ( float side ) const
{
    // Where the television camera stands across the lane: beyond the stands at the landing (the mound's flank and the stands
    // lie within), on the side of the rider's chest.
    const float flank = m_scaffold ? groundY( m_deck + 4.0f ) / 1.3f : 0.0f;
    // On a mountain the stands follow the slope close beside the lane: the camera stands on its tower behind the last row
    // (cameraLift() puts it over the people's heads).
    if ( !m_scaffold ) return side * ( standZ( standRows() - 1 ) + 2.5f );
    return side * ( halfWidth( m_deck + 8.0f ) + 1.2f + flank + 11.0f );
}

int BigAir::standRows() const
{
    return m_spec.m_style == BigAirStyleE::MOUNTAIN ? 4 : m_spec.m_style == BigAirStyleE::STADIUM ? 9 : 6;
}

float BigAir::standZ( int row ) const
{
    const float xm = m_deck + 0.5f * m_spec.m_landLen + 10.0f;   // the middle of the stands (buildMeshes())
    const float flank = m_scaffold ? groundY( m_deck + 4.0f ) / 1.3f : 0.0f;
    return halfWidth( xm ) + 4.0f + flank + static_cast<float>( row ) * 1.0f;
}

float BigAir::standTop( int row, float x ) const
{
    const float xm = m_deck + 0.5f * m_spec.m_landLen + 10.0f;
    const float base = terrainY( m_scaffold ? xm : x, standZ( row ) ) - 0.4f;
    return base + 0.55f * static_cast<float>( row + 1 ) + 0.5f;
}

float BigAir::sightY( float x, float z ) const
{
    float       y = terrainY( x, z );
    const float a = std::fabs( z );
    // The stands beside the landing.
    if ( x > m_deck - 6.0f && x < m_deck + m_spec.m_landLen + 26.0f && a > standZ( 0 ) - 0.6f && a < standZ( standRows() - 1 ) + 0.6f )
    {
        const int row = std::clamp( static_cast<int>( std::lround( a - standZ( 0 ) ) ), 0, standRows() - 1 );
        y = std::max( y, standTop( row, x ) + 1.8f );   // the people on it too
    }
    // The fans in front of the boards along the landing and the outrun, arms up (buildMeshes()).
    if ( x > m_deck + 1.0f && x < m_xEnd - 9.0f && std::fabs( a - ( halfWidth( x ) + 2.0f ) ) < 0.8f ) y = std::max( y, groundY( x ) + 2.3f );
    // The judges' tower on the left of the landing (buildMeshes()).
    const float tx = m_deck + 6.0f, tz = -( halfWidth( tx ) + ( m_scaffold ? groundY( tx ) / 1.3f + 3.0f : 6.0f ) );
    if ( std::fabs( x - tx ) < 5.5f && std::fabs( z - tz ) < 3.6f ) y = std::max( y, terrainY( tx, tz ) + 9.7f );
    return y;
}

float BigAir::cameraTower( float x ) const
{
    // A mountain's cameras beside the stands stand on towers 4 m over the last row's heads; a city's on the stadium's gantry.
    if ( m_scaffold || x < m_deck - 8.0f || x > m_deck + m_spec.m_landLen + 28.0f ) return -1000.0f;
    return standTop( standRows() - 1, x ) + 1.8f + 4.0f;
}

Vector3 BigAir::clearView( Vector3 pos, Vector3 target ) const
{
    // Along the first three quarters of the line of sight (what stands near the rider belongs in the picture): where
    // something stands above it, lift the camera so far that the line passes over it with room growing with the distance
    // from the camera, so that on the long lens it stays under the picture's lower edge (lifting the camera by h lifts the
    // line at t by h * (1 - t)).
    float lift = 0.0f;
    for ( int k = 1; k <= 12; ++k )
    {
        const float   t = static_cast<float>( k ) / 16.0f;
        const Vector3 p = pos + ( target - pos ) * t;
        const float   need = sightY( p.x, p.z ) + 0.5f + 0.2f * Vector3Distance( pos, p ) - p.y;
        if ( need > 0.0f ) lift = std::max( lift, need / ( 1.0f - t ) );
    }
    return pos + Vector3{ 0.0f, std::min( lift, 25.0f ), 0.0f };
}

void BigAir::updateCamera( float dt )
{
    const Matrix  bm = bodyMatrix();
    const Vector3 feet = { bm.m12, bm.m13, bm.m14 };
    const Vector3 centre = m_phase == PhaseE::AIR ? m_pos : feet + Vector3{ 0.0f, 0.9f, 0.0f };
    const float   side = m_goofy[m_human] ? -1.0f : 1.0f;   // the camera stands on the side of the rider's chest
    Vector3       pos = centre + Vector3{ -6.0f, 2.0f, 3.0f * side }, target = centre;
    float         fov = 50.0f, rate = 4.0f;
    bool          chase = false;
    switch ( m_phase )
    {
    case PhaseE::PICK:
        // Behind and above the rider at the top: down the ramp to the lip and the landing hill below.
        pos = feet + Vector3{ -5.5f, 2.2f, -2.6f * side };
        target = feet + Vector3{ 14.0f, -5.0f, 0.4f };
        fov = 54.0f;
        break;
    case PhaseE::INRUN:
    {
        // The chase camera, low and close behind along the slope: the field of view opens with the speed, the ramp streams past.
        const float   a = slopeAt( m_s ) * DegToRad;
        const Vector3 tangent = { std::cos( a ), -std::sin( a ), 0.0f }, normal = { std::sin( a ), std::cos( a ), 0.0f };
        ChaseWantS    want;
        want.m_pos = feet - tangent * 4.6f + normal * 1.5f + Vector3{ 0.0f, 0.0f, 1.5f * side };
        want.m_target = feet + tangent * 9.0f + normal * 0.5f;
        want.m_fov = lerpf( 54.0f, 72.0f, clampf( ( m_v - 4.0f ) / 18.0f, 0.0f, 1.0f ) );
        want.m_rate = 9.0f;
        want.m_posRate = 14.0f;
        want.m_sway = 0.0f;
        want.m_out = { 0.0f, 0.0f, side };
        if ( m_camCut ) m_chase.reset();
        m_chase.update( want, dt );
        m_cam = m_chase.camera();
        m_camPos = m_cam.position;
        m_camTarget = m_cam.target;
        m_fov = m_cam.fovy;
        m_camCut = false;
        chase = true;
        break;
    }
    case PhaseE::AIR:
    {
        // The television's view from the side, level with the rider (a gantry above the stands): the stadium's lights, the towers
        // or the hills stand behind him, not the black sky; the landing hill comes into the picture as the flight comes down.
        const float cx = clampf( 10.0f + m_pos.x * 0.45f, 8.0f, m_deck + 30.0f );
        pos = { cx, std::max( { terrainY( cx, sideZ( side ) ) + 3.0f, m_pos.y - 1.0f, cameraTower( cx ) } ), sideZ( side ) };
        target = m_pos + Vector3{ 0.5f, -0.6f, 0.0f };
        pos = clearView( pos, target );   // over the stands and the tower beside the landing, not into them
        fov = clampf( 2.0f * std::atan( 3.4f / Vector3Distance( pos, m_pos ) ) * RadToDeg, 12.0f, 40.0f );
        rate = 5.0f;
        break;
    }
    case PhaseE::OUTRUN:
    case PhaseE::RESULT:
    {
        // From the mound's shoulder beside the landing, ahead of the rider and looking back: he rides out into the picture, the
        // lane, the boards and the stands behind him. The camera stays well short of the finish banner (whose back is a dark
        // panel) and above the flanks, never in the slope.
        const float cx = std::min( m_pos.x + ( m_phase == PhaseE::RESULT ? 14.0f : 11.0f ), m_xEnd - 16.0f );
        const float z = side * ( halfWidth( cx ) + 12.0f );
        pos = { cx, std::max( { groundY( cx ) + 5.5f, terrainY( cx, z ) + 1.5f, cameraTower( cx ) } ), z };
        target = centre + Vector3{ -1.0f, 0.0f, 0.0f };
        pos = clearView( pos, target );
        fov = m_phase == PhaseE::RESULT ? 46.0f : 40.0f;
        rate = m_phase == PhaseE::RESULT ? 2.0f : 4.0f;
        if ( m_body.isSeated() )
        {
            // The kiss and cry (cut to at the result).
            const Camera3D k = m_kiss.camera( m_kissT );
            pos = k.position;
            target = k.target;
            fov = k.fovy;
            rate = 30.0f;
            chase = false;
        }
        break;
    }
    }
    if ( m_closeup )
    {
        const float a = m_closeAngle != 0.0f ? m_closeAngle * DegToRad : m_clock * 0.45f;   // --angle: fixed
        pos = centre + Vector3{ 3.4f * std::cos( a ), 0.6f, 3.4f * std::sin( a ) };
        target = centre;
        fov = 46.0f;
        rate = 20.0f;
        chase = false;
    }
    if ( !chase )
    {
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
        m_camPos.y = std::max( m_camPos.y, std::max( terrainY( m_camPos.x, m_camPos.z ), groundY( m_camPos.x ) - 1.0f ) + 1.0f );
        m_cam.position = m_camPos;
        m_cam.target = m_camTarget;
        m_cam.up = { 0, 1, 0 };
        m_cam.fovy = m_fov;
        m_cam.projection = CAMERA_PERSPECTIVE;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The kiss and cry.

void BigAir::startResult()
{
    m_kissT = 0.0f;
    m_kissLen = KissCry::Show;
    const bool         fell = m_run.m_fall || m_slide > 0.0f;
    const CheerResultE result = KissCry::resultOf( m_event.place( m_human ), m_newBest && !m_demo, fell, m_kissMood );
    if ( fell )
    {
        // The camera stays on the rider getting up; the tables come when he has shown that all is well.
        if ( m_body.tumble().on() && m_fallClock >= 0.0f )
            m_kissLen = std::max( KissCry::Show, m_body.tumble().doneAt() - m_fallClock + 0.3f );
        return;
    }
    // To the bench: the rider sits down beside the coach, both look up at the board, the score comes in.
    m_body.seated( true );
    m_body.cheer().start( result, static_cast<unsigned>( m_score.m_points * 10.0f ) + static_cast<unsigned>( m_human ), false,
                          KissCry::ScoreAt, true );
    m_kissCut = true;
    m_camCut = true;
    // (The stands answer a new leader or a record with a wave.)
    if ( result == CheerResultE::WIN || result == CheerResultE::RECORD ) m_fans.wave();
}

}   // namespace coldgold
