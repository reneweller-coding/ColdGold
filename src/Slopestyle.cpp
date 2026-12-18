/**
 * @file Slopestyle.cpp
 * @brief Snowboard slopestyle: the course's profile from its six features, the run's physics (the snow, the jibs, the
 *        kickers' flights), the tricks of the three lines, the judges' overall impression, the competition, the computer
 *        rider, the pose and the camera.
 * @author Rene Weller
 */
#include "Slopestyle.h"

#include "Achievements.h"
#include "Commentary.h"
#include "Lang.h"
#include "Physics.h"
#include "Rumble.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;     ///< physics step (s)
constexpr float BoardFriction = 0.040f;  ///< the board on the snow
constexpr float DragK = 0.0030f;        ///< 0.5 rho Cd A / m on the snow (1/m)
constexpr float AirDragK = 0.0024f;     ///< ... in the air, the body open
constexpr float ComHeight = 0.80f;      ///< the centre of mass above the board (m)
constexpr float BaseSlope = 11.0f;      ///< the slope between the features (degrees)
constexpr float Approach = 30.0f;       ///< the stretch before a feature where the rider sets his speed (m)

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The tricks of the lines and the judges.

const char *SlopestyleVenueS::note() const
{
    return L( m_noteDe, m_noteEn );
}

BoardTrickS slopeKickerTrick( int line, int k )
{
    // Safe: a 360, a 540, a 720; medium: 540, 720, 900; full: 720, 1080 and a cork 1080 off the big one. The spins go
    // left and right in turn, each kicker its own grab.
    static const int deg[SlopeLines][3] = { { 360, 540, 720 }, { 540, 720, 900 }, { 720, 1080, 1080 } };
    static const GrabE grabs[3] = { GrabE::MELON, GrabE::INDY, GrabE::STALEFISH };
    BoardTrickS t;
    const int   l = std::clamp( line, 0, SlopeLines - 1 ), i = std::clamp( k, 0, 2 );
    t.m_degrees = deg[l][i];
    t.m_family = l == 2 && i == 2 ? BoardFamilyE::CORK : BoardFamilyE::SPIN;
    t.m_dir = i % 2 == 0 ? 1 : -1;
    t.m_grab = grabs[i];
    return t;
}

SlopeJibTrickS slopeJibTrick( SlopeFeatureE kind, int line )
{
    const int l = std::clamp( line, 0, SlopeLines - 1 );
    switch ( kind )
    {
    case SlopeFeatureE::BOX:
    {
        static const SlopeJibTrickS t[SlopeLines] = { { "50-50", "50-50", 0.28f, false, 0.0f },
                                                      { "Nose Press", "Nose press", 0.50f, false, 0.0f },
                                                      { "270 auf Boardslide", "270 on boardslide", 0.76f, true, 270.0f } };
        return t[l];
    }
    case SlopeFeatureE::WALL:
    {
        static const SlopeJibTrickS t[SlopeLines] = { { "Wallride", "Wall ride", 0.34f, false, 0.0f },
                                                      { "Wallride 180 raus", "Wall ride 180 out", 0.56f, false, 0.0f },
                                                      { "Wallride 360 raus", "Wall ride 360 out", 0.80f, false, 0.0f } };
        return t[l];
    }
    default:
    {
        static const SlopeJibTrickS t[SlopeLines] = { { "50-50", "50-50", 0.25f, false, 0.0f },
                                                      { "Boardslide", "Boardslide", 0.50f, true, 0.0f },
                                                      { "Frontside 270 Lipslide", "Frontside 270 lipslide", 0.82f, true, 270.0f } };
        return t[l];
    }
    }
}

BoardScoreS judgeSlopeRun( const SlopeRunS &run, Rng &rng )
{
    // The overall impression: how hard the six tricks are (the kickers weigh half as much again as the jibs), how clean,
    // how high off the kickers, how stylish (the grabs, the pops). A fall takes much off the execution; a feature ridden past
    // gives nothing.
    float diff = 0.0f, exec = 0.0f, amp = 0.0f, style = 0.0f, weight = 0.0f, kickers = 0.0f;
    for ( int i = 0; i < 6; ++i )
    {
        const SlopeFeatureRunS &f = run.m_feature[i];
        const bool              kicker = f.m_amplitude > 0.0f || i >= 3;
        const float             w = kicker ? 1.5f : 1.0f;
        weight += w;
        if ( !f.m_done || f.m_skipped ) continue;
        diff += w * f.m_difficulty * ( f.m_fall ? 0.5f : 1.0f );
        exec += w * ( f.m_fall ? 0.1f : f.m_execution );
        style += w * ( f.m_fall ? 0.0f : f.m_style );
        if ( kicker )
        {
            amp += f.m_fall ? 0.3f * f.m_amplitude : f.m_amplitude;
            kickers += 1.0f;
        }
    }
    float parts[4];
    parts[0] = clampf( 40.0f * diff / std::max( weight, 1.0f ), 0.0f, 40.0f );
    parts[1] = clampf( 30.0f * exec / std::max( weight, 1.0f ) - 4.0f * static_cast<float>( run.m_falls ), 0.0f, 30.0f );
    parts[2] = clampf( 20.0f * ( 0.3f + 0.7f * amp / 3.0f ), 0.0f, 20.0f );
    parts[3] = clampf( 10.0f * style / std::max( weight, 1.0f ), 0.0f, 10.0f );
    ( void )kickers;
    BoardScoreS s = scoreJudges( parts, rng );
    if ( run.m_falls > 0 ) s.m_points = std::min( s.m_points, 50.0f - 10.0f * static_cast<float>( run.m_falls - 1 ) );
    return s;
}

float computerSlopeRun( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
{
    // The line by the level (the final and the later runs ask for more), the judges' sum by the level and the day, now and
    // then a fall somewhere on the course.
    const float skill = ( a.m_level - 0.55f ) / 0.50f;
    const int   line = std::clamp( static_cast<int>( skill * 2.6f + ( round > 0 ? 0.4f : 0.0f ) + ( attempt > 0 ? 0.3f : 0.0f ) ), 0, 2 );
    const BoardTrickS last = slopeKickerTrick( line, 2 );
    what = std::string( L( "Lauf \xC2\xB7 ", "run \xC2\xB7 " ) ) + slopeJibTrick( SlopeFeatureE::RAIL, line ).m_nameEn + " \xC2\xB7 " + trickName( last, false, false );
    dir = 0;
    float pts = 50.0f + 38.0f * skill + ( attempt > 0 ? 1.5f : 0.0f ) + 4.5f * rng.normal();
    if ( rng.uniform() < 0.12f + 0.03f * static_cast<float>( round ) + ( attempt == 2 ? 0.04f : 0.0f ) ) pts = rng.range( 18.0f, 48.0f );
    return std::round( clampf( pts, 8.0f, 98.0f ) * 10.0f ) / 10.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The course's profile.

Slopestyle::Slopestyle( int place )
{
    m_place = std::clamp( place, 0, static_cast<int>( slopestyleVenues().size() ) - 1 );
    m_spec = slopestyleVenues()[static_cast<size_t>( m_place )];
    buildProfile();
}

void Slopestyle::buildProfile()
{
    // From the start deck down: the drop-in, then each feature with its approach. A jib lies on the slope (a down rail, a
    // box, a wall beside the lane); a kicker is a ramp curving up into its lip, a table, the knuckle, a steep landing and the
    // transition back into the slope. The heights follow from the angles, every 10 cm.
    m_pieces.clear();
    float cursor = 26.0f;
    int   jibs = 0, kicks = 0;
    for ( const SlopeFeatureS &f : m_spec.m_feature )
    {
        PieceS p;
        p.m_kind = f.m_kind;
        if ( f.m_kind == SlopeFeatureE::KICKER )
        {
            const float s = clampf( f.m_size, 1.0f, 3.0f );
            p.m_index = kicks++;
            p.m_a = cursor + 22.0f + 4.0f * s;            // the ramp's start
            p.m_b = p.m_a + 7.0f + 2.0f * s;              // the lip
            p.m_lipAngle = 26.0f + 1.5f * s;
            p.m_deck = p.m_b + 1.0f + 6.0f + 6.0f * s;    // the knuckle
            p.m_landEnd = p.m_deck + 3.0f + 14.0f + 6.0f * s;
            p.m_height = 1.0f + 0.6f * s;
            cursor = p.m_landEnd + 16.0f;
        }
        else
        {
            p.m_index = jibs++;
            p.m_a = cursor + 16.0f;
            p.m_b = p.m_a + clampf( f.m_size, 5.0f, 16.0f );
            p.m_height = f.m_kind == SlopeFeatureE::RAIL ? 0.72f : f.m_kind == SlopeFeatureE::BOX ? 0.50f : 1.15f;
            p.m_speed = f.m_kind == SlopeFeatureE::WALL ? 9.5f : 8.5f;
            p.m_z = f.m_kind == SlopeFeatureE::WALL ? 4.6f : 0.0f;
            cursor = p.m_b + 14.0f;
        }
        m_pieces.push_back( p );
    }
    m_finish = cursor + 34.0f;
    m_xEnd = m_finish + 70.0f;
    m_x0 = -34.0f;

    auto angleAt = [&]( float x )
    {
        // The slope at x (degrees, above 0 falling).
        if ( x < -3.0f ) return 3.0f;
        if ( x < 16.0f ) return lerpf( 3.0f, 21.0f, smooth01( ( x + 3.0f ) / 4.0f ) );
        float a = lerpf( 21.0f, BaseSlope, smooth01( ( x - 16.0f ) / 8.0f ) );
        for ( const PieceS &p : m_pieces )
        {
            if ( p.m_kind != SlopeFeatureE::KICKER || x < p.m_a || x > p.m_landEnd + 10.0f ) continue;
            const float land = 30.0f + 1.0f * ( p.m_height - 1.0f );
            if ( x < p.m_b )
                a = lerpf( BaseSlope, -p.m_lipAngle, smooth01( ( x - p.m_a ) / ( p.m_b - p.m_a ) ) );
            else if ( x < p.m_b + 1.0f )
                a = 34.0f;   // the lip's edge
            else if ( x < p.m_deck )
                a = 2.0f;    // the table
            else if ( x < p.m_deck + 3.0f )
                a = lerpf( 2.0f, land, smooth01( ( x - p.m_deck ) / 3.0f ) );
            else if ( x < p.m_landEnd )
                a = land;
            else
                a = lerpf( land, BaseSlope - 2.0f, smooth01( ( x - p.m_landEnd ) / 10.0f ) );
        }
        if ( x > m_finish - 30.0f ) a = lerpf( a, 5.0f, smooth01( ( x - m_finish + 30.0f ) / 20.0f ) );
        if ( x > m_finish + 20.0f ) a = lerpf( 5.0f, -6.0f, smooth01( ( x - m_finish - 20.0f ) / 30.0f ) );   // the bank that stops him
        return a;
    };
    const float dx = 0.1f;
    const int   n = static_cast<int>( ( m_xEnd - m_x0 ) / dx ) + 2;
    m_y.assign( static_cast<size_t>( n ), 0.0f );
    float y = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        m_y[static_cast<size_t>( i )] = y;
        y -= std::tan( angleAt( m_x0 + ( static_cast<float>( i ) + 0.5f ) * dx ) * DegToRad ) * dx;
    }
    // Each kicker's speed at the lip: the flight from it (a good pop) comes down a third of the way down the landing.
    for ( PieceS &p : m_pieces )
    {
        if ( p.m_kind != SlopeFeatureE::KICKER ) continue;
        const float la = -slopeAt( p.m_b - 0.4f ) * DegToRad;
        p.m_sweet = p.m_deck + 3.0f + 0.32f * ( p.m_landEnd - p.m_deck - 3.0f );
        float lo = 8.0f, hi = 34.0f;
        for ( int it = 0; it < 22; ++it )
        {
            const float mid = 0.5f * ( lo + hi );
            float       t = 0.0f, apex = 0.0f, landX = 0.0f;
            predictFlight( { p.m_b, groundY( p.m_b ) + ComHeight, 0.0f }, { mid * std::cos( la ), mid * std::sin( la ) + 1.1f, 0.0f }, t, apex, landX );
            if ( landX < p.m_sweet )
                lo = mid;
            else
                hi = mid;
        }
        p.m_speed = 0.5f * ( lo + hi );
    }
}

float Slopestyle::groundY( float x ) const
{
    const float f = clampf( ( x - m_x0 ) / 0.1f, 0.0f, static_cast<float>( m_y.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_y[static_cast<size_t>( i )], m_y[static_cast<size_t>( i + 1 )], f - static_cast<float>( i ) );
}

float Slopestyle::slopeAt( float x ) const
{
    return std::atan( ( groundY( x - 0.4f ) - groundY( x + 0.4f ) ) / 0.8f ) * RadToDeg;
}

float Slopestyle::halfWidth( float x ) const
{
    float hw = 7.5f;
    for ( const PieceS &p : m_pieces )
        if ( p.m_kind == SlopeFeatureE::KICKER && x > p.m_a - 6.0f && x < p.m_landEnd + 12.0f )
            hw = std::max( hw, lerpf( 7.5f, 10.5f, smooth01( ( x - p.m_a + 6.0f ) / 6.0f ) * ( 1.0f - smooth01( ( x - p.m_landEnd ) / 12.0f ) ) ) );
    if ( x > m_finish - 20.0f ) hw = std::max( hw, lerpf( 7.5f, 16.0f, smooth01( ( x - m_finish + 20.0f ) / 25.0f ) ) );
    return hw;
}

float Slopestyle::terrainY( float x, float z ) const
{
    const float cx = clampf( x, m_x0, m_xEnd - 0.2f );
    const float hw = halfWidth( cx ) + 1.2f;
    const float a = std::fabs( z );
    // Beside the lane the slope's own line (not the kickers' humps): the shoulders of the park.
    float line = groundY( cx );
    for ( const PieceS &p : m_pieces )
        if ( p.m_kind == SlopeFeatureE::KICKER && cx > p.m_a && cx < p.m_landEnd + 10.0f )
        {
            const float t = clampf( ( cx - p.m_a ) / ( p.m_landEnd + 10.0f - p.m_a ), 0.0f, 1.0f );
            const float straight = lerpf( groundY( p.m_a ), groundY( p.m_landEnd + 10.0f ), t );
            line = lerpf( line, std::min( line, straight ), smooth01( ( a - hw ) / 6.0f ) );
        }
    if ( a <= hw ) return groundY( cx );
    const float d = a - hw;
    // (Open slopes beside the park, gently rising: the kickers' flights stand against the sky and the far mountains.)
    const float rise = 0.07f * d + 0.0009f * std::min( d, 300.0f ) * std::min( d, 300.0f );
    const float hills = ( fbm( x * 0.005f + 2.0f + 0.01f * m_spec.m_seed, z * 0.005f - 1.0f ) - 0.5f ) * 180.0f * smooth01( ( d - 60.0f ) / 400.0f );
    const float bumps = ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 3.0f * smooth01( d / 15.0f );
    return line + rise + hills + bumps;
}

void Slopestyle::predictFlight( Vector3 pos, Vector3 vel, float &time, float &apex, float &landX ) const
{
    time = 0.0f;
    apex = 0.0f;
    const float y0 = pos.y - ComHeight;
    for ( int i = 0; i < 4000; ++i )
    {
        const float speed = Vector3Length( vel );
        vel.y -= Gravity * Step;
        vel = vel - vel * ( AirDragK * speed * Step );
        pos = pos + vel * Step;
        time += Step;
        apex = std::max( apex, pos.y - ComHeight - y0 );
        if ( pos.y - ComHeight <= groundY( pos.x ) && time > 0.1f ) break;
    }
    landX = pos.x;
}

float Slopestyle::jibTop( const PieceS &p, float x ) const
{
    return groundY( x ) + ( p.m_kind == SlopeFeatureE::WALL ? 0.0f : p.m_height );
}

// ---------------------------------------------------------------------------------------------------------------------
// The competition.

Slopestyle::Slopestyle( SportContextS &c, int place ) : Slopestyle( place )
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
    m_gfx = std::clamp( c.m_settings.m_graphics, 0, 2 );
    m_assist = assist( c, AssistE::BALANCE ) && !c.m_tutorial;
    m_rng = Rng( 4711u + static_cast<unsigned>( GetTime() * 1000.0 ) * ( m_demo ? 0u : 1u ) + static_cast<unsigned>( m_place ) * 13u );
    if ( c.m_weatherSeed ) m_rng = Rng( c.m_weatherSeed + static_cast<unsigned>( m_place ) * 13u );
    m_lucky = Rng( 77u + static_cast<unsigned>( m_place ) );
    m_goofy[0] = c.m_settings.stat( "snowboard_goofy" ) > 0.5f;
    m_goofy[1] = !m_goofy[0];
    m_line = std::clamp( static_cast<int>( c.m_settings.stat( "slopestyle_line" ) + 0.5f ), 0, SlopeLines - 1 );
    if ( c.m_settings.stat( "slopestyle_line" ) <= 0.0f && m_difficulty > 0 ) m_line = 1;
    buildMeshes();
    m_body.load();
    {
        // The kiss and cry in the finish area below the stands, beside the lane, looking back up the course.
        const float x = m_finish + 44.0f, z = halfWidth( x ) - 5.0f;
        m_kiss.place( { x, terrainY( x, z ), z }, { -1.0f, 0.0f, -0.55f }, 11u + static_cast<unsigned>( m_place ) * 5u,
                      []( const void *h, float x, float z ) { return static_cast<const Slopestyle *>( h )->terrainY( x, z ); },
                      this );
    }
    newEvent();
}

Slopestyle::~Slopestyle()
{
    for ( Mesh *m : { &m_snow, &m_sides, &m_far, &m_built, &m_steel, &m_signs, &m_lamps, &m_marks } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_body.unload();
    m_kiss.unload();
}

void Slopestyle::newEvent()
{
    // Qualification: two runs, the better counts; the final of ten: three runs, the best counts. The short form: the final
    // alone (two runs in a party evening).
    std::vector<BoardRoundS> rounds = { { "Qualifikation", "Qualification", 2, 1, 0 }, { "Finale", "Final", 3, 1, 10 } };
    if ( m_quick > 0 ) rounds = { { "Finale", "Final", m_quick == 2 ? 2 : 3, 1, 0 } };
    m_event.start( rounds, 20, m_players, m_female, m_difficulty, static_cast<unsigned>( m_rng.next() ),
                   []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
                   { return computerSlopeRun( a, round, attempt, rng, what, dir ); } );
    toTop();
}

void Slopestyle::toTop()
{
    m_replay.clear();
    m_replayed = m_resultAfter = false;
    m_phase = PhaseE::PICK;
    m_phaseTime = 0.0f;
    m_human = std::max( m_event.humanUp(), 0 );
    m_round = m_event.round();
    m_attempt = m_event.attempt();
    dressBoarder( m_outfit, m_human, m_female );
    const int me = m_event.athleteOf( m_human );
    if ( me >= 0 && me < static_cast<int>( m_event.field().size() ) ) commentary().startNumber( me + 1, m_event.field()[static_cast<size_t>( me )].m_nation );
    m_s = -8.0f;
    m_z = 0.0f;
    m_v = 0.0f;
    m_next = 0;
    m_kick = -1;
    m_air = BoardAir();
    m_popQ = 0.0f;
    m_popTapped = false;
    m_onTapped = m_offTapped = false;
    m_balance = 0.0f;
    m_slide = 0.0f;
    m_fallClock = -1.0f;
    m_kissT = -1.0f;
    m_body.tumble().stop();
    m_body.cheer().stop();
    m_body.seated( false );
    m_absorb = 0.0f;
    m_spinShow = 0.0f;
    m_run = SlopeRunS{};
    m_score = BoardScoreS{};
    m_judged = false;
    m_newBest = false;
    m_verdict = CueVerdictE::NONE;
    m_wordAge = 9.0f;
    m_camCut = true;
    m_chase.reset();
    m_tapWait = false;
    m_pos = { m_s, groundY( m_s ), 0.0f };
    // The demo's line: medium, the full one in the final's last run.
    if ( m_demo ) m_line = m_round > 0 && m_attempt == 2 ? 2 : 1;
}

void Slopestyle::push()
{
    m_phase = PhaseE::RIDE;
    m_phaseTime = 0.0f;
    m_v = 1.0f;
    m_run.m_line = m_line;
    m_camCut = true;
    m_hands = BoardHumanS{};
    m_hands.m_err = 0.03f;
    m_hands.m_anticipate = true;
    m_handErr = 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// The run.

float Slopestyle::nextRing( int &kind ) const
{
    kind = 0;
    if ( m_phase == PhaseE::JIB && m_next < 6 )
    {
        const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
        const float   v = std::max( m_v, 1.0f );
        if ( m_beat < m_beats )
        {
            kind = 2;
            return static_cast<float>( m_beat + 1 ) * SlopeBeat - m_jibClock;
        }
        if ( !m_offTapped )
        {
            kind = 3;
            return ( p.m_b - m_s ) / v;
        }
        return 9.0f;
    }
    if ( m_phase != PhaseE::RIDE || m_next >= 6 || m_slide > 0.0f ) return 9.0f;
    const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
    const float   v = std::max( m_v, 1.0f );
    if ( p.m_kind == SlopeFeatureE::KICKER )
    {
        if ( m_popTapped ) return 9.0f;
        kind = 4;
        return ( p.m_b - m_s ) / v;
    }
    if ( m_onTapped ) return 9.0f;
    kind = 1;
    return ( p.m_a - m_s ) / v;
}

void Slopestyle::say( const std::string &text, Color color )
{
    m_word = text;
    m_wordColor = color;
    m_wordAge = 0.0f;
}

void Slopestyle::takeOff()
{
    const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
    m_kick = m_next;
    const float la = -slopeAt( p.m_b - 0.4f ) * DegToRad;
    const float speed = m_v * ( 0.95f + 0.05f * m_popQ );
    m_vel = { speed * std::cos( la ), speed * std::sin( la ) + 1.4f * m_popQ, 0.0f };
    m_pos = { p.m_b, groundY( p.m_b ) + ComHeight, m_z };
    float t = 0.0f, apex = 0.0f, landX = 0.0f;
    predictFlight( m_pos, m_vel, t, apex, landX );
    m_trick = slopeKickerTrick( m_line, p.m_index );
    BoardAirSetupS s;
    s.m_trick = m_trick;
    s.m_difficulty = m_difficulty;
    s.m_assistLand = m_assist;
    s.m_assistGrab = m_assist;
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
    m_camCut = true;
}

void Slopestyle::touchDown()
{
    const float   x = m_pos.x;
    const float   a = slopeAt( x ) * DegToRad;
    const Vector3 tangent = { std::cos( a ), -std::sin( a ), 0.0f };
    m_s = x;
    m_v = std::max( Vector3DotProduct( m_vel, tangent ), 2.0f ) * 0.94f;
    m_pos = { x, groundY( x ), m_z };
    m_landedNow = true;
    m_absorb = 1.0f;
    m_phase = PhaseE::RIDE;
    m_phaseTime = 0.0f;
    m_camCut = true;
}

void Slopestyle::leaveJib()
{
    // The jib's marks: the start's tap, the balance beats, the pop off; a fall off the side counts as a fall.
    const PieceS        &p = m_pieces[static_cast<size_t>( m_next )];
    const SlopeJibTrickS t = slopeJibTrick( p.m_kind, m_line );
    SlopeFeatureRunS    &f = m_run.m_feature[m_next];
    f.m_done = true;
    f.m_difficulty = t.m_difficulty;
    const float beats = m_beats > 0 ? m_beatSum / static_cast<float>( m_beats ) : 1.0f;
    f.m_execution = clampf( 0.30f * m_onQ + 0.45f * beats + 0.25f * m_offQ - 0.3f * m_balance, 0.0f, 1.0f );
    f.m_style = clampf( 0.5f * m_offQ + 0.5f * m_onQ, 0.0f, 1.0f );
    f.m_trick = L( t.m_nameDe, t.m_nameEn );
    if ( f.m_fall )
        say( f.m_trick + L( "  \xC2\xB7  abgerutscht", "  \xC2\xB7  slipped off" ), badColor() );
    else
        say( f.m_trick + ( f.m_execution > 0.85f ? L( "  \xC2\xB7  sauber!", "  \xC2\xB7  clean!" ) : f.m_execution > 0.6f ? L( "  \xC2\xB7  gut", "  \xC2\xB7  good" )
                                                                                                                         : L( "  \xC2\xB7  wackelig", "  \xC2\xB7  shaky" ) ),
             f.m_execution > 0.6f ? goodColor() : warnColor() );
    m_phase = PhaseE::RIDE;
    m_phaseTime = 0.0f;
    m_spinShow = 0.0f;
    ++m_next;
    m_onTapped = m_offTapped = false;
}

void Slopestyle::step( bool tap, bool hold, bool grab )
{
    const CueWindowS w = cueWindow( m_difficulty );
    m_verdictAge += Step;
    switch ( m_phase )
    {
    case PhaseE::RIDE:
    {
        // The kicker flown last: its landing's window runs on a moment, then its marks.
        if ( m_kick >= 0 )
        {
            BoardCtrlS c;
            c.m_tap = tap;
            c.m_hold = hold;
            c.m_grab = grab;
            if ( !m_air.done() )
            {
                m_air.step( Step, c );
                tap = false;
            }
            if ( m_air.done() )
            {
                const PieceS     &p = m_pieces[static_cast<size_t>( m_kick )];
                BoardRunS         r = m_air.result();
                if ( tumbleForcedAt() >= 0.0f ) r.m_fall = true;   // (COLDGOLD_FALL: down at every kicker's landing)
                r.m_pop = m_popQ;
                SlopeFeatureRunS &f = m_run.m_feature[m_kick];
                f.m_done = true;
                f.m_fall = r.m_fall;
                f.m_difficulty = trickDifficulty( r.m_done ) / 40.0f;
                const float spinQ = 1.0f - clampf( r.m_spinErr / 50.0f, 0.0f, 1.0f );
                const float grabQ = clampf( r.m_grab / 0.7f, 0.0f, 1.0f ) * ( r.m_grabLate ? 0.6f : 1.0f );
                f.m_execution = clampf( 0.35f * r.m_land + 0.40f * spinQ + 0.25f * m_popQ, 0.0f, 1.0f );
                f.m_amplitude = clampf( 0.4f + 0.6f * m_apex / ( 2.0f + 1.6f * p.m_height ), 0.05f, 1.0f );
                f.m_style = clampf( 0.65f * grabQ + 0.35f * m_popQ, 0.0f, 1.0f );
                f.m_trick = trickName( r.m_done, m_goofy[m_human] );
                if ( r.m_fall )
                {
                    ++m_run.m_falls;
                    m_slide = 1.0f;
                    say( f.m_trick + L( "  \xC2\xB7  Sturz", "  \xC2\xB7  fall" ), badColor() );
                }
                else
                    say( f.m_trick + ( f.m_execution > 0.85f ? L( "  \xC2\xB7  gestanden!", "  \xC2\xB7  stomped!" ) : L( "  \xC2\xB7  gelandet", "  \xC2\xB7  landed" ) ),
                         f.m_execution > 0.7f ? goodColor() : warnColor() );
                m_kick = -1;
                m_next = std::max( m_next, static_cast<int>( &p - m_pieces.data() ) + 1 );
            }
        }
        const float a = slopeAt( m_s ) * DegToRad;
        const bool  fell = m_slide > 0.0f;
        float       acc = Gravity * std::sin( a ) - ( fell ? 0.35f : BoardFriction ) * Gravity * std::cos( a ) - DragK * m_v * m_v;
        m_v = std::max( m_v + acc * Step, 0.0f );
        // A fall: sliding, then up again and on.
        if ( fell )
        {
            m_slide += Step;
            if ( m_slide > 2.2f )
            {
                m_slide = 0.0f;
                m_v = std::max( m_v, 4.0f );
            }
        }
        // The rider sets his speed for the next feature on the stretch before it (a check turn, a straight run).
        const PieceS *next = m_next < 6 ? &m_pieces[static_cast<size_t>( m_next )] : nullptr;
        if ( next && !fell )
        {
            const float at = next->m_kind == SlopeFeatureE::KICKER ? next->m_b : next->m_a;
            if ( m_s > at - Approach && m_s < at ) m_v = approach( m_v, next->m_speed, next->m_kind == SlopeFeatureE::KICKER ? 6.0f : 4.0f, Step );
            // Towards the feature's line across the lane (the wall stands at the side: just inside it, then onto it).
            const float wantZ = next->m_kind == SlopeFeatureE::WALL ? next->m_z - 1.6f : next->m_z;
            m_z = approach( m_z, m_s > at - 40.0f ? wantZ : 0.0f, 1.6f, Step );
        }
        else if ( !next )
        {
            m_z = approach( m_z, 0.0f, 1.0f, Step );
            if ( m_s > m_finish ) m_v = std::max( m_v - 3.0f * Step, 0.0f );
        }
        // A tap: the ring of the next feature (a jib's start, a kicker's lip).
        if ( tap && next && !fell && m_kick < 0 )
        {
            int         kind = 0;
            const float until = nextRing( kind );
            if ( kind == 1 && until <= w.m_open && until > -w.m_good )
            {
                m_verdict = cueJudge( until, w );
                m_verdictAge = 0.0f;
                m_onTapped = true;
                m_onQ = m_verdict == CueVerdictE::PERFECT ? 1.0f : m_verdict == CueVerdictE::GOOD ? 0.75f : 0.35f;
            }
            else if ( kind == 4 && until <= w.m_open )
            {
                m_verdict = cueJudge( until, w );
                m_verdictAge = 0.0f;
                m_popTapped = true;
                m_popQ = m_verdict == CueVerdictE::PERFECT ? 1.0f : m_verdict == CueVerdictE::GOOD ? 0.75f : 0.35f;
            }
        }
        m_s += m_v * std::cos( a ) * Step;
        m_pos = { m_s, groundY( m_s ), m_z };
        m_absorb = approach( m_absorb, 0.0f, 2.5f, Step );
        if ( next && !fell )
        {
            if ( next->m_kind == SlopeFeatureE::KICKER && m_s >= next->m_b && m_kick < 0 )
            {
                if ( !m_popTapped )
                {
                    m_popQ = 0.1f;
                    m_verdict = CueVerdictE::LATE;
                    m_verdictAge = 0.0f;
                }
                takeOff();
                m_popTapped = false;
            }
            else if ( next->m_kind != SlopeFeatureE::KICKER && m_s >= next->m_a && ( m_onTapped || m_s >= next->m_a + m_v * w.m_good ) )
            {
                // (A late tap still gets on, within the ring's good window.)
                if ( m_onTapped )
                {
                    // Onto the jib: the balance's beats while it lasts, the pop off at its end.
                    m_phase = PhaseE::JIB;
                    m_phaseTime = 0.0f;
                    m_jibClock = 0.0f;
                    m_v = next->m_speed;
                    m_beat = 0;
                    m_beats = std::max( 1, static_cast<int>( ( ( next->m_b - next->m_a ) / m_v - 0.3f ) / SlopeBeat ) );
                    m_beatSum = 0.0f;
                    m_balance = 0.0f;
                    m_offTapped = false;
                    m_offQ = 0.0f;
                    m_z = next->m_kind == SlopeFeatureE::WALL ? next->m_z - 0.45f : next->m_z;
                }
                else
                {
                    // The ring missed: the rider rides past it.
                    SlopeFeatureRunS &f = m_run.m_feature[m_next];
                    f.m_done = true;
                    f.m_skipped = true;
                    f.m_trick = L( "ausgelassen", "skipped" );
                    say( L( "Verpasst \xE2\x80\x93 vorbei am Feature", "Missed \xE2\x80\x93 past the feature" ), badColor() );
                    ++m_next;
                }
            }
        }
        if ( m_next >= 6 && m_kick < 0 && m_s >= m_finish && !m_judged ) judge();
        break;
    }
    case PhaseE::JIB:
    {
        const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
        m_jibClock += Step;
        m_phaseTime += 0.0f;
        // The board slides on, a little slower; the balance drifts off unless a beat puts it right.
        m_v = std::max( m_v - 0.25f * Step, 5.0f );
        m_s += m_v * std::cos( slopeAt( m_s ) * DegToRad ) * Step;
        m_balance += ( m_assist ? 0.04f : 0.10f ) * Step;
        m_spinShow = approach( m_spinShow, 0.0f, 900.0f, Step );
        if ( tap )
        {
            int         kind = 0;
            const float until = nextRing( kind );
            if ( kind == 2 && std::fabs( until ) < 0.3f )
            {
                const CueVerdictE v = cueJudge( until, w );
                const float       q = v == CueVerdictE::PERFECT ? 1.0f : v == CueVerdictE::GOOD ? 0.7f : 0.25f;
                m_beatSum += q;
                m_balance = std::max( 0.0f, m_balance - 0.30f * q ) + ( q < 0.5f ? 0.18f : 0.0f );
                ++m_beat;
                m_verdict = v;
                m_verdictAge = 0.0f;
            }
            else if ( kind == 3 && until <= w.m_open )
            {
                m_verdict = cueJudge( until, w );
                m_verdictAge = 0.0f;
                m_offTapped = true;
                m_offQ = m_verdict == CueVerdictE::PERFECT ? 1.0f : m_verdict == CueVerdictE::GOOD ? 0.75f : 0.35f;
            }
        }
        // A beat gone by untapped (the beginner's help keeps the board level by itself).
        while ( m_beat < m_beats && m_jibClock > static_cast<float>( m_beat + 1 ) * SlopeBeat + w.m_good )
        {
            if ( m_assist )
                m_beatSum += 0.8f;
            else
                m_balance += 0.40f;
            ++m_beat;
        }
        if ( m_balance >= 1.0f )
        {
            // Off the side: a fall on the jib.
            m_run.m_feature[m_next].m_fall = true;
            ++m_run.m_falls;
            m_slide = 0.01f;
            leaveJib();
            break;
        }
        m_pos = { m_s, jibTop( p, m_s ), m_z };
        if ( m_s >= p.m_b )
        {
            if ( m_assist && !m_offTapped ) m_offQ = 0.7f;
            leaveJib();
        }
        break;
    }
    case PhaseE::AIR:
    {
        const float speed = Vector3Length( m_vel );
        m_vel.y -= Gravity * Step;
        m_vel = m_vel - m_vel * ( AirDragK * speed * Step );
        m_pos = m_pos + m_vel * Step;
        m_airTime += Step;
        const PieceS &p = m_pieces[static_cast<size_t>( m_kick )];
        m_apex = std::max( m_apex, m_pos.y - ComHeight - groundY( p.m_b ) );
        BoardCtrlS c;
        c.m_tap = tap;
        c.m_hold = hold;
        c.m_grab = grab;
        m_air.step( Step, c );
        if ( m_pos.y - ComHeight <= groundY( m_pos.x ) && m_airTime > 0.1f ) touchDown();
        break;
    }
    default: break;
    }
}

void Slopestyle::judge()
{
    m_judged = true;
    m_score = judgeSlopeRun( m_run, m_rng );
    m_phase = PhaseE::RESULT;
    m_phaseTime = 0.0f;
}

SlopeRunS Slopestyle::simulate( int venue, int line, const BoardHumanS &human, int diff, bool assist, unsigned seed )
{
    // The courses are built once and reset for every run.
    static std::vector<std::unique_ptr<Slopestyle>> sites;
    const int count = static_cast<int>( slopestyleVenues().size() );
    if ( sites.empty() ) sites.resize( static_cast<size_t>( count ) );
    const size_t index = static_cast<size_t>( std::clamp( venue, 0, count - 1 ) );
    if ( !sites[index] ) sites[index].reset( new Slopestyle( venue ) );
    Slopestyle &s = *sites[index];
    s.m_difficulty = diff;
    s.m_assist = assist;
    s.m_line = line;
    s.m_demo = false;
    s.m_lucky = Rng( seed * 7919u + 11u );
    s.m_rng = Rng( seed * 131u + 5u );
    s.m_human = 0;
    s.m_phase = PhaseE::PICK;
    s.m_s = -8.0f;
    s.m_z = 0.0f;
    s.m_next = 0;
    s.m_kick = -1;
    s.m_air = BoardAir();
    s.m_popTapped = s.m_onTapped = s.m_offTapped = false;
    s.m_slide = 0.0f;
    s.m_run = SlopeRunS{};
    s.m_judged = false;
    s.push();
    s.m_hands = human;
    s.m_handErr = 0.0f;
    for ( int i = 0; i < 240 * 200 && !s.m_judged; ++i )
    {
        bool tap = false, hold = false, grab = false;
        s.pilot( tap, hold, grab );
        s.step( tap, hold, grab );
    }
    if ( !s.m_judged ) s.judge();
    return s.m_run;
}

void Slopestyle::pilot( bool &tap, bool &hold, bool &grab )
{
    // The computer's hands: each ring tapped with its own small error, the kickers by big air's pilot.
    tap = hold = grab = false;
    if ( m_hands.m_idle ) return;
    if ( m_phase == PhaseE::AIR || ( m_phase == PhaseE::RIDE && m_kick >= 0 ) )
    {
        const BoardCtrlS c = m_pilot.air( m_air );
        tap = c.m_tap;
        hold = c.m_hold;
        grab = c.m_grab;
        return;
    }
    int         kind = 0;
    const float until = nextRing( kind );
    if ( kind == 0 ) return;
    if ( kind == 4 )
    {
        if ( until > 1.5f ) m_pilot.begin( m_hands, m_lucky );
        tap = m_pilot.popNow( until - Step );   // (a step early, as for the rings)
        return;
    }
    // A new ring: its error.
    if ( kind != m_pilotKind || m_beat != m_pilotBeat || until > 1.0f )
    {
        m_handErr = m_hands.m_err > 0.0f ? m_lucky.range( -m_hands.m_err, m_hands.m_err ) : 0.0f;
        if ( m_hands.m_anticipate ) m_handErr = std::fabs( m_handErr );
        m_pilotKind = kind;
        m_pilotBeat = m_beat;
    }
    if ( until <= m_handErr + Step && until > -0.25f ) tap = true;   // (a step early: the press counts before the step moves on)
}

// ---------------------------------------------------------------------------------------------------------------------
// The pose, the body, the frame.

BoardPoseS Slopestyle::pose() const
{
    BoardLookS l;
    l.m_goofy = m_goofy[m_human];
    l.m_flex = 0.35f + 0.5f * m_absorb;
    l.m_arms = 0.2f;
    switch ( m_phase )
    {
    case PhaseE::PICK: l.m_flex = 0.2f; break;
    case PhaseE::RIDE:
    {
        // A crouch into a kicker's lip, the legs springing at it.
        if ( m_next < 6 && m_pieces[static_cast<size_t>( m_next )].m_kind == SlopeFeatureE::KICKER )
        {
            const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
            const float   kick = smooth01( ( m_s - p.m_a + 4.0f ) / 6.0f ) * ( 1.0f - smooth01( ( m_s - p.m_b + 1.5f ) / 1.5f ) );
            l.m_flex = std::max( l.m_flex, 0.45f + 0.35f * kick );
            l.m_arms = 0.4f;
        }
        l.m_fall = m_slide > 0.0f;
        break;
    }
    case PhaseE::JIB:
    {
        // Balancing: the knees soft, the arms out, the body rocking with the board's wobble.
        l.m_flex = 0.42f;
        l.m_arms = 0.0f;
        l.m_lean = 0.25f * m_balance * std::sin( m_clock * 9.0f );
        l.m_roll = 0.10f * m_balance * std::sin( m_clock * 11.0f );
        break;
    }
    case PhaseE::AIR:
        l.m_flex = 0.34f + 0.40f * m_air.grabAmount();
        l.m_arms = clampf( m_air.rate() / 420.0f, 0.0f, 1.0f );
        l.m_grab = m_air.grabAmount();
        l.m_grabKind = m_trick.m_grab;
        l.m_lift = 0.04f;
        l.m_flex = std::max( l.m_flex, 0.62f * ( 1.0f - smooth01( m_airTime / 0.35f ) ) );
        l.m_headTurn = 0.4f * clampf( m_air.rate() / 400.0f, 0.0f, 1.0f ) + 0.3f;
        break;
    case PhaseE::RESULT:
        l.m_flex = 0.15f;
        l.m_fall = m_slide > 0.0f;
        break;
    }
    return poseOf( l );
}

Matrix Slopestyle::bodyMatrix() const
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
    if ( m_phase == PhaseE::JIB && m_next < 6 )
    {
        const PieceS        &p = m_pieces[static_cast<size_t>( m_next )];
        const SlopeJibTrickS t = slopeJibTrick( p.m_kind, m_line );
        if ( p.m_kind == SlopeFeatureE::WALL )
        {
            // On the wall's face: the board's base against it, the rider leaning out over the lane.
            const Matrix r = MatrixMultiply( MatrixMultiply( yaw, MatrixRotateX( -0.95f ) ), MatrixRotateZ( -a ) );
            return MatrixMultiply( r, MatrixTranslate( m_s, groundY( m_s ) + 0.95f, p.m_z - 0.10f ) );
        }
        // Across the rail (a slide: the chest down the course) or along it; turned onto it with the spin.
        const float  turn = ( t.m_across ? 0.5f * Pi : 0.0f ) + m_spinShow * DegToRad;
        const Matrix r = MatrixMultiply( MatrixMultiply( yaw, MatrixRotateY( turn ) ), MatrixRotateZ( -a ) );
        return MatrixMultiply( r, MatrixTranslate( m_s, jibTop( p, m_s ) + 0.02f, m_z ) );
    }
    Matrix r = MatrixMultiply( yaw, MatrixRotateZ( -a ) );
    if ( m_slide > 0.0f ) r = MatrixMultiply( MatrixMultiply( yaw, MatrixRotateX( goofy ? 1.25f : -1.25f ) ), MatrixRotateZ( -a ) );
    return MatrixMultiply( r, MatrixTranslate( m_s, groundY( m_s ), m_z ) );
}

void Slopestyle::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_wordAge += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool action = in.m_jump.m_action;
    // The replay of the run's biggest air (TrickReplay.h) before the kiss and cry: the action button skips it, the
    // camera button changes the camera.
    if ( m_replay.on() && m_replay.update( dt, action && !m_demo, in.m_camera ) )
    {
        m_replay.show( m_body );
        m_cam = m_replay.camera( [this]( float x, float z ) { return terrainY( x, z ); }, dt );
        m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
        c.m_audio.setSkis( 0.0f, 0.0f );
        c.m_audio.setWind( 0.05f, 0.4f );
        c.m_audio.setCrowd( 0.35f, m_cheer );
        return;
    }
    if ( m_resultAfter )
    {
        m_resultAfter = false;
        m_phaseTime = 0.5f;   // (the result's clock from here: the kiss and cry in full)
        startResult();
    }
    switch ( m_phase )
    {
    case PhaseE::PICK:
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "pick" );
        if ( !m_demo )
        {
            if ( in.m_left ) m_line = std::max( m_line - 1, 0 );
            if ( in.m_right ) m_line = std::min( m_line + 1, SlopeLines - 1 );
        }
        if ( ( !m_demo && action && m_phaseTime > 0.35f ) || ( m_demo && m_phaseTime > 1.8f ) )
        {
            if ( !m_demo ) c.m_settings.m_stats["slopestyle_line"] = static_cast<float>( m_line );
            push();
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            tutorialEvent( c, "go" );
        }
        break;
    case PhaseE::RESULT:
        m_accum += dt;
        while ( m_accum >= Step )
        {
            m_v = std::max( m_v - 4.0f * Step, 0.0f );
            m_s = std::min( m_s + m_v * Step, m_xEnd - 6.0f );
            m_pos = { m_s, groundY( m_s ), m_z };
            m_accum -= Step;
        }
        // (A button during the kiss and cry goes on to the tables.)
        if ( !m_demo && action && m_phaseTime > 0.8f && KissCry::shown( m_kissT ) )
            m_kissT = KissCry::Show;
        else if ( m_demo ? m_phaseTime > 3.0f + KissCry::Show : ( action && m_phaseTime > 0.8f ) )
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
        const int    fallsBefore = m_run.m_falls;
        m_accum += dt;
        while ( m_accum >= Step && m_phase != PhaseE::RESULT )
        {
            bool tap = false, hold = false, grab = false;
            if ( m_demo )
                pilot( tap, hold, grab );
            else
            {
                tap = m_tapWait;
                hold = in.m_hold;
                grab = in.m_alt;
            }
            m_tapWait = false;
            step( tap, hold, grab );
            m_accum -= Step;
        }
        if ( before != PhaseE::AIR && m_phase == PhaseE::AIR && !m_demo ) haptic( HapticE::LAUNCH );
        if ( before != PhaseE::JIB && m_phase == PhaseE::JIB )
        {
            c.m_audio.clack( 0.7f );
            if ( !m_demo ) rumble( 0.2f, 0.4f, 0.12f );
        }
        if ( m_run.m_falls > fallsBefore )
        {
            commentary().react( ReactE::FALL );
            if ( !m_demo ) haptic( HapticE::FALL );
            c.m_audio.thump( 0.9f );
        }
        if ( m_phase == PhaseE::JIB && !m_demo ) rumbleHold( 0.05f + 0.1f * m_balance, 0.12f );
        // The tutorial's moments.
        int         kind = 0;
        const float until = nextRing( kind );
        if ( until < 1.2f )
            tutorialEvent( c, kind == 1 ? "jib_cue" : kind == 2 ? "beat_cue" : kind == 3 ? "off_cue" : kind == 4 ? "lip_cue" : "" );
        if ( m_phase == PhaseE::JIB && m_beat > 0 ) tutorialEvent( c, "beat_tap" );
        if ( m_phase == PhaseE::AIR )
        {
            tutorialEvent( c, "spin" );
            if ( m_air.releaseNow() ) tutorialEvent( c, "target" );
            if ( in.m_alt ) tutorialEvent( c, "grabbed" );
            if ( m_air.left() < 1.0f ) tutorialEvent( c, "landring" );
        }
        if ( m_phase == PhaseE::RESULT ) tutorialEvent( c, "result" );
        break;
    }
    }

    // The touchdown: a knock, the snow thrown up.
    if ( m_landedNow )
    {
        m_landedNow = false;
        c.m_audio.thump( 0.7f );
        for ( int i = 0; i < 40; ++i )
        {
            SprayS s;
            s.m_pos = m_pos + Vector3{ m_rng.range( -0.4f, 0.4f ), 0.05f, m_rng.range( -0.5f, 0.5f ) };
            s.m_vel = Vector3{ m_v * 0.6f, 1.0f, 0.0f } + Vector3{ m_rng.range( -1.5f, 2.0f ), m_rng.range( 0.5f, 2.8f ), m_rng.range( -2.8f, 2.8f ) };
            s.m_life = m_rng.range( 0.4f, 0.9f );
            m_spray.push_back( s );
        }
        m_chase.bump( 0.4f );
        if ( !m_demo ) haptic( HapticE::LANDING_SOFT, 0.6f );
    }
    // The speed check before a feature throws snow off the board's edge.
    if ( m_phase == PhaseE::RIDE && m_next < 6 && m_slide <= 0.0f && m_v > 4.0f )
    {
        const PieceS &p = m_pieces[static_cast<size_t>( m_next )];
        const float   at = p.m_kind == SlopeFeatureE::KICKER ? p.m_b : p.m_a;
        if ( m_s > at - Approach && m_s < at - 4.0f && m_v > p.m_speed + 0.5f && m_rng.uniform() < dt * 30.0f )
        {
            SprayS s;
            s.m_pos = m_pos + Vector3{ 0.0f, 0.1f, 0.0f };
            s.m_vel = { m_v * 0.5f, m_rng.range( 0.6f, 1.8f ), ( m_goofy[m_human] ? -1.0f : 1.0f ) * m_rng.range( 1.0f, 3.0f ) };
            s.m_life = m_rng.range( 0.3f, 0.7f );
            m_spray.push_back( s );
        }
    }
    for ( SprayS &s : m_spray )
    {
        s.m_vel.y -= 7.0f * dt;
        s.m_vel = s.m_vel * std::exp( -2.0f * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    std::erase_if( m_spray, []( const SprayS &s ) { return s.m_life <= 0.0f; } );

    // The run marked: the score into the competition, the record.
    if ( m_judged && m_phase == PhaseE::RESULT && m_phaseTime <= dt )
    {
        std::string what = slopeJibTrick( SlopeFeatureE::RAIL, m_line ).m_nameEn;
        for ( int i = 5; i >= 0; --i )
            if ( m_run.m_feature[i].m_done && !m_run.m_feature[i].m_skipped && !m_run.m_feature[i].m_trick.empty() )
            {
                what = m_run.m_feature[i].m_trick;
                break;
            }
        m_event.humanScored( m_score.m_points, std::string( L( "Lauf \xC2\xB7 ", "run \xC2\xB7 " ) ) + what, 0 );
        RecordS &rec = c.m_settings.record( "slopestyle", venueName() );
        m_newBest = m_score.m_points > rec.m_points;
        if ( m_newBest && !m_demo )
        {
            rec.m_points = m_score.m_points;
            c.m_settings.logRecord( "slopestyle:" + venueName(), m_score.m_points );
            c.m_audio.fanfare( false );
        }
        if ( m_run.m_falls == 0 && m_score.m_points > 70.0f ) c.m_audio.cowbells( 3.0f );
        if ( !m_demo && m_run.m_falls == 0 && m_run.m_line == 2 ) unlockAchievement( c.m_settings, "SLOPESTYLE_FULL" );
        commentary().finish( m_score.m_points, UnitE::POINTS, m_event.place( m_human ), static_cast<int>( m_event.field().size() ),
                             m_newBest ? BestE::SCORE : BestE::NONE );
        if ( m_run.m_falls > 0 ) m_slide = 0.0f;
        // The replay first: the television camera beside the kicker's landing, as in the flight.
        if ( !m_replayed && !c.m_tutorial )
        {
            m_replayed = true;
            const float side = m_goofy[m_human] ? -1.0f : 1.0f;
            m_resultAfter = m_replay.start( [this, side]( Vector3 top ) {
                const float cx = top.x + 6.0f, z = side * ( halfWidth( cx ) + 6.0f );
                return Vector3{ cx, std::max( terrainY( cx, z ) + 1.6f, top.y - 2.0f ), z };
            } );
        }
        if ( !m_resultAfter ) startResult();
    }

    // A real fall (Tumble.h) while the rider slides (on the sport's own slide: up again and on in time); the kiss and
    // cry's bench after the run.
    if ( m_slide <= 0.0f )
        m_fallClock = -1.0f;
    else if ( m_fallClock < 0.0f )
        startFall();
    else
        m_fallClock += dt;
    if ( m_kissT >= 0.0f ) m_kissT += dt;
    m_body.fallAt( m_fallClock );
    m_body.cheerAt( m_body.isSeated() ? m_kissT : -1.0f );
    if ( m_fallClock >= 0.0f || m_body.isSeated() )
    {
        // (The motion layer only for these: the run's own poses are posed by hand.)
        MotionCueS cue;
        cue.m_world = m_body.isSeated() ? m_kiss.seat() : bodyMatrix();
        cue.m_clock = m_clock;
        cue.m_cut = m_kissCut || m_fallClock == 0.0f;
        m_kissCut = false;
        m_body.update( c.m_figure, m_female ? 1 : 0, pose(), &cue );
    }
    else
        m_body.update( c.m_figure, m_female ? 1 : 0, pose() );
    if ( m_phase == PhaseE::RIDE || m_phase == PhaseE::JIB || m_phase == PhaseE::AIR )
        m_replay.record( m_clock, bodyMatrix(), m_body, m_phase == PhaseE::AIR );
    m_kiss.update( c.m_figure, m_body.isSeated() ? m_kissT : -1.0f, m_kissMood, m_cam.position, dt );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float want = m_phase == PhaseE::RESULT ? ( m_run.m_falls == 0 ? 0.9f : 0.3f ) : m_phase == PhaseE::AIR ? 0.6f : 0.3f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    const float speed = m_phase == PhaseE::AIR ? Vector3Length( m_vel ) : m_v;
    c.m_audio.setWind( 0.05f + 0.55f * clampf( speed / 22.0f, 0.0f, 1.0f ), 0.4f );
    c.m_audio.setSkis( m_phase == PhaseE::RIDE && m_slide <= 0.0f ? clampf( m_v / 18.0f, 0.0f, 1.0f ) * 0.5f : 0.0f, 0.0f );
    c.m_audio.setCrowd( 0.2f + 0.4f * clampf( m_s / std::max( m_finish, 1.0f ), 0.0f, 1.0f ), m_cheer );
}

// ---------------------------------------------------------------------------------------------------------------------
// The camera.

void Slopestyle::updateCamera( float dt )
{
    const Matrix  bm = bodyMatrix();
    const Vector3 feet = { bm.m12, bm.m13, bm.m14 };
    const Vector3 centre = m_phase == PhaseE::AIR ? m_pos : Vector3{ m_s, ( m_phase == PhaseE::JIB ? feet.y : groundY( m_s ) ) + 0.9f, m_z };
    float         side = m_goofy[m_human] ? -1.0f : 1.0f;   // the side of the rider's chest
    // (Towards a wall ride the camera keeps to the lane's open side, so the wall never stands between it and the rider.)
    if ( m_next < 6 && m_pieces[static_cast<size_t>( m_next )].m_kind == SlopeFeatureE::WALL && m_s > m_pieces[static_cast<size_t>( m_next )].m_a - 45.0f &&
         m_phase != PhaseE::AIR )
        side = -1.0f;
    Vector3       pos = centre + Vector3{ -6.0f, 2.0f, 3.0f * side }, target = centre;
    float         fov = 50.0f, rate = 4.0f;
    bool          chase = false;
    switch ( m_phase )
    {
    case PhaseE::PICK:
        // Behind and above at the top: down the course, the first features below.
        pos = feet + Vector3{ -6.0f, 2.6f, -2.4f * side };
        target = feet + Vector3{ 16.0f, -5.0f, 0.4f };
        fov = 56.0f;
        break;
    case PhaseE::RIDE:
    case PhaseE::JIB:
    {
        // The chase camera, low behind and a little to the side of the chest; on a jib further out to the side, so the
        // slide is seen across.
        const float   a = slopeAt( m_s ) * DegToRad;
        const Vector3 tangent = { std::cos( a ), -std::sin( a ), 0.0f }, normal = { std::sin( a ), std::cos( a ), 0.0f };
        const bool    jib = m_phase == PhaseE::JIB;
        ChaseWantS    want;
        want.m_pos = feet - tangent * ( jib ? 3.6f : 5.0f ) + normal * ( jib ? 1.4f : 1.7f ) + Vector3{ 0.0f, 0.0f, ( jib ? 3.2f : 1.6f ) * side };
        want.m_target = feet + tangent * ( jib ? 5.0f : 9.0f ) + normal * 0.5f;
        want.m_fov = lerpf( 54.0f, 70.0f, clampf( ( m_v - 4.0f ) / 16.0f, 0.0f, 1.0f ) );
        want.m_rate = 9.0f;
        want.m_posRate = 12.0f;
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
        // From the side of the kicker's landing, level with the rider: the turn against the sky and the hills, the landing
        // coming into the picture.
        // (Close beside the table and low: he flies above the camera, the sky and the far mountains behind him.)
        const PieceS &p = m_pieces[static_cast<size_t>( std::max( m_kick, 0 ) )];
        const float   cx = clampf( 0.5f * ( p.m_b + p.m_deck ) + ( m_pos.x - p.m_b ) * 0.25f, p.m_b - 2.0f, p.m_landEnd );
        const float   z = side * ( halfWidth( cx ) + 4.5f );
        pos = { cx, std::max( terrainY( cx, z ) + 1.3f, groundY( p.m_deck ) + 1.2f ), z };   // (above the table's edge: it never hides him)
        target = m_pos + Vector3{ 0.5f, -0.5f, 0.0f };
        fov = clampf( 2.0f * std::atan( 4.5f / Vector3Distance( pos, m_pos ) ) * RadToDeg, 20.0f, 56.0f );
        rate = 8.0f;
        break;
    }
    case PhaseE::RESULT:
    {
        // From below the finish, looking back up: the rider coming to a stop, the stands, the course above.
        const float cx = std::min( m_s + 16.0f, m_xEnd - 10.0f );
        const float z = side * 6.0f;
        pos = { cx, groundY( cx ) + 3.2f, z };
        target = centre + Vector3{ -3.0f, 0.6f, 0.0f };
        fov = 48.0f;
        rate = 2.0f;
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
        const float a = m_clock * 0.45f;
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
// The fall and the kiss and cry.

void Slopestyle::startFall()
{
    // Thrown with the run's speed down the slope (off a rail: from its top down to the snow beside it); quick, the run
    // goes on: up again by the time the slide is over.
    const float  a = slopeAt( m_s ) * DegToRad;
    TumbleStartS ts;
    ts.m_frame = bodyMatrix();
    ts.m_vel = Vector3{ std::cos( a ), -std::sin( a ), 0.0f } * std::max( m_v, 3.0f );
    ts.m_side = m_goofy[m_human] ? -1.0f : 1.0f;
    ts.m_cause = m_phase == PhaseE::JIB || m_slide < 0.5f ? TumbleCauseE::SIDE : TumbleCauseE::BACK;
    ts.m_gear = TumbleGearE::BOARD;
    ts.m_seed = static_cast<unsigned>( m_run.m_falls ) * 37u + static_cast<unsigned>( m_s * 3.0f ) + 11u;
    ts.m_spin = clampf( m_v / 16.0f, 0.5f, 1.1f );
    ts.m_quick = true;
    ts.m_upBy = 2.1f;
    ts.m_face = { std::cos( a ), -std::sin( a ), 0.0f };
    m_body.tumble().start(
        ts, []( const void *h, float x, float ) { return static_cast<const Slopestyle *>( h )->groundY( x ); }, this );
    m_fallClock = 0.0f;
}

void Slopestyle::startResult()
{
    // To the bench: the rider sits down beside the coach, both look up at the board, the score comes in.
    m_kissT = 0.0f;
    const CheerResultE result =
        KissCry::resultOf( m_event.place( m_human ), m_newBest && !m_demo, m_run.m_falls > 1, m_kissMood );
    m_body.seated( true );
    m_body.cheer().start( result, static_cast<unsigned>( m_score.m_points * 10.0f ) + static_cast<unsigned>( m_human ), false,
                          KissCry::ScoreAt, true );
    m_kissCut = true;
    m_camCut = true;
    // (The stands answer a new leader or a record with a wave.)
    if ( result == CheerResultE::WIN || result == CheerResultE::RECORD ) m_fans.wave();
}

}   // namespace coldgold
