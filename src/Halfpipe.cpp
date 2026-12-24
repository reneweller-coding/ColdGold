/**
 * @file Halfpipe.cpp
 * @brief Snowboard halfpipe: the pipe's shape, the board's rides up and down the walls (a one-dimensional run across the
 *        pipe with the energy the pumps and the slope feed it), the hits in the air, the competition, the computer rider,
 *        the camera.
 * @author Rene Weller
 */
#include "Halfpipe.h"

#include "Achievements.h"

#include "Commentary.h"
#include "Lang.h"
#include "Physics.h"
#include "Rumble.h"

#include <memory>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;         ///< physics step (s)
constexpr float WallAngle = 84.0f * DegToRad;   ///< where the transition ends and the vertical bit begins
constexpr float Keep = 0.85f;               ///< the share of the lateral energy that is kept from one crossing to the next
constexpr float BaseGain = 50.0f;           ///< what the slope adds at every crossing (m^2/s^2)
constexpr float LandLoss = 0.92f;           ///< the share of the energy kept at a landing
constexpr float ComHeight = 0.80f;          ///< the centre of mass above the board (m)
constexpr float PipeReach = 5.5f;           ///< the height above the lip that earns the full amplitude (m)
constexpr float DropBelow = 1.9f;           ///< how far below the lip a hit comes down (m)

/**
 * @param[in] pump  the pump's verdict
 * @return the energy it adds at the crossing (m^2/s^2)
 */
float pumpEnergy( CueVerdictE pump )
{
    return pump == CueVerdictE::PERFECT ? 15.0f : pump == CueVerdictE::GOOD ? 8.5f : pump == CueVerdictE::NONE ? 0.0f : 2.5f;
}

/**
 * @param[in] x  first axis
 * @param[in] y  second
 * @param[in] z  third
 * @return the rotation those axes make
 */
Quaternion axesQuaternion( Vector3 x, Vector3 y, Vector3 z )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    return QuaternionFromMatrix( m );
}

}   // namespace

const char *PipeVenueS::note() const
{
    return L( m_noteDe, m_noteEn );
}

float PipeVenueS::wall() const
{
    return m_radius * ( 1.0f - std::cos( WallAngle ) ) + m_vert * std::sin( WallAngle );
}

int pipePlaces()
{
    return static_cast<int>( pipeVenues().size() );
}

std::string pipePlaceName( int place )
{
    return pipeVenues()[static_cast<size_t>( std::clamp( place, 0, pipePlaces() - 1 ) )].m_name;
}

// ---------------------------------------------------------------------------------------------------------------------
// The pipe.

Halfpipe::Halfpipe( int place )
{
    m_place = std::clamp( place, 0, pipePlaces() - 1 );
    m_spec = pipeVenues()[static_cast<size_t>( m_place )];
    m_hitsWanted = m_spec.m_hits;
    buildPipe();
    m_plan = defaultPlan( 1, m_hitsWanted );
}

void Halfpipe::buildPipe()
{
    const PipeVenueS &v = m_spec;
    m_arcEnd = WallAngle * v.m_radius;
    m_sLip = 0.5f * v.m_flat + m_arcEnd + v.m_vert;
    m_lipZ = 0.5f * v.m_flat + v.m_radius * std::sin( WallAngle ) + v.m_vert * std::cos( WallAngle );
    m_lipY = v.wall();
    // The speed down the pipe: the length that is left after the drop-in and the run-out, over the hits' time.
    m_vx = clampf( ( v.m_length - 46.0f ) / ( static_cast<float>( v.m_hits ) * 6.3f ), 3.6f, 6.5f );
}

float Halfpipe::floorY( float x ) const
{
    return -x * std::sin( m_spec.m_slope * DegToRad );
}

void Halfpipe::profile( float s, float &z, float &y, float &angle ) const
{
    const float a = std::fabs( s ), sg = s < 0.0f ? -1.0f : 1.0f, f2 = 0.5f * m_spec.m_flat, R = m_spec.m_radius;
    if ( a <= f2 )
    {
        z = s;
        y = 0.0f;
        angle = 0.0f;
    }
    else if ( a <= f2 + m_arcEnd )
    {
        const float phi = ( a - f2 ) / R;
        z = sg * ( f2 + R * std::sin( phi ) );
        y = R * ( 1.0f - std::cos( phi ) );
        angle = phi;
    }
    else
    {
        const float b = std::min( a - f2 - m_arcEnd, m_spec.m_vert );
        z = sg * ( f2 + R * std::sin( WallAngle ) + b * std::cos( WallAngle ) );
        y = R * ( 1.0f - std::cos( WallAngle ) ) + b * std::sin( WallAngle );
        angle = WallAngle;
    }
}

float Halfpipe::terrainY( float x, float z ) const
{
    // In the pipe its own profile; outside the lips a deck, then the walls' snow falls away to the valley, which rises
    // again in hills far off.
    const float a = std::fabs( z );
    const float alpha = m_spec.m_slope * DegToRad;
    const float cx = clampf( x, -30.0f, m_spec.m_length * std::cos( alpha ) + 30.0f );
    const float base = -std::tan( alpha ) * cx;
    if ( a < m_lipZ )
    {
        // Invert the profile: the arc length at this distance from the middle.
        const float f2 = 0.5f * m_spec.m_flat;
        float       y = 0.0f;
        if ( a > f2 )
        {
            const float d = std::min( a - f2, m_spec.m_radius * std::sin( WallAngle ) );
            y = m_spec.m_radius - std::sqrt( std::max( m_spec.m_radius * m_spec.m_radius - d * d, 0.0f ) );
            if ( a - f2 > m_spec.m_radius * std::sin( WallAngle ) )
                y = m_spec.m_radius * ( 1.0f - std::cos( WallAngle ) ) + ( a - f2 - m_spec.m_radius * std::sin( WallAngle ) ) * std::tan( WallAngle );
        }
        return base + y / std::cos( alpha );
    }
    const float d = a - m_lipZ;
    const float deckY = base + m_lipY / std::cos( alpha );
    if ( d < m_deck ) return deckY;
    const float e = d - m_deck;
    const float fall = ( m_lipY + 4.0f ) * smooth01( e / 24.0f );
    const float hills = ( fbm( x * 0.006f + 3.0f, z * 0.006f - 1.0f ) - 0.5f ) * 160.0f * smooth01( ( e - 40.0f ) / 300.0f );
    const float rise = 0.0030f * std::max( e - 24.0f, 0.0f ) * std::max( e - 24.0f, 0.0f );
    return deckY - fall + rise + hills + ( fbm( x * 0.03f, z * 0.03f ) - 0.5f ) * 2.5f * smooth01( e / 20.0f );
}

std::vector<Halfpipe::SlotS> Halfpipe::defaultPlan( int diff, int hits )
{
    static const int deg[3][6] = { { 180, 180, 360, 360, 540, 540 }, { 360, 540, 540, 720, 720, 900 }, { 540, 720, 900, 900, 1080, 1080 } };
    static const GrabE grabs[6] = { GrabE::INDY, GrabE::MELON, GrabE::STALEFISH, GrabE::NOSE, GrabE::METHOD, GrabE::TAIL };
    std::vector<SlotS> plan;
    for ( int i = 0; i < hits; ++i )
    {
        SlotS s;
        s.m_degrees = deg[std::clamp( diff, 0, 2 )][std::min( i, 5 )];
        s.m_dir = i % 2 == 0 ? 1 : -1;
        s.m_grab = grabs[i % 6];
        plan.push_back( s );
    }
    return plan;
}

// ---------------------------------------------------------------------------------------------------------------------
// The run.

Halfpipe::Halfpipe( SportContextS &c, int place ) : Halfpipe( place )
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
    m_assistPump = assist( c, AssistE::POLE );
    m_rng = Rng( 4242u + static_cast<unsigned>( GetTime() * 1000.0 ) * ( m_demo ? 0u : 1u ) + static_cast<unsigned>( m_place ) * 13u );
    if ( c.m_weatherSeed ) m_rng = Rng( c.m_weatherSeed + static_cast<unsigned>( m_place ) * 13u );
    m_lucky = Rng( 7u + static_cast<unsigned>( m_place ) );
    m_goofy[0] = c.m_settings.stat( "snowboard_goofy" ) > 0.5f;
    m_goofy[1] = !m_goofy[0];
    buildMeshes();
    m_body.load();
    {
        // The kiss and cry below the pipe, past the finish banner on the flat bottom, looking back up the pipe.
        const float alpha = m_spec.m_slope * DegToRad, x = ( m_spec.m_length + 26.0f ) * std::cos( alpha );
        m_kiss.place( { x, terrainY( x, 0.0f ), 0.0f }, { -1.0f, 0.0f, 0.0f }, 5u + static_cast<unsigned>( m_place ) * 3u,
                      []( const void *h, float x, float z ) { return static_cast<const Halfpipe *>( h )->terrainY( x, z ); },
                      this );
    }
    newEvent();
}

Halfpipe::~Halfpipe()
{
    for ( Mesh *m : { &m_snow, &m_sides, &m_far, &m_steel, &m_signs, &m_lamps, &m_marks } )
        if ( m->vertexCount ) UnloadMesh( *m );
    for ( std::vector<Mesh> *v : { &m_mastSteel, &m_mastLamps } )
        for ( Mesh &m : *v )
            if ( m.vertexCount ) UnloadMesh( m );
    m_fans.unload();
    m_body.unload();
    m_kiss.unload();
}

void Halfpipe::dress( int human )
{
    dressBoarder( m_outfit, human, m_female );
}

void Halfpipe::newEvent()
{
    // The short form (the games, the season, the daily challenge, the party): the final alone, all twenty start.
    std::vector<BoardRoundS> rounds = { { "Qualifikation", "Qualification", 2, 1, 0 }, { "Finale", "Final", 3, 1, 12 } };
    if ( m_quick > 0 ) rounds = { { "Finale", "Final", m_quick == 2 ? 1 : 3, 1, 0 } };
    m_event.start( rounds, 20, m_players, m_female, m_difficulty, static_cast<unsigned>( m_rng.next() ),
                   []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
                   { return computerBoardRun( a, round, attempt, rng, what, dir, true ); } );
    m_plan = defaultPlan( m_difficulty, m_hitsWanted );
    toTop();
}

void Halfpipe::toTop()
{
    m_replay.clear();
    m_replayed = false;
    m_phase = PhaseE::PLAN;
    m_phaseTime = 0.0f;
    m_human = std::max( m_event.humanUp(), 0 );
    m_runRound = m_event.round();
    m_runAttempt = m_event.attempt();
    dress( m_human );
    const int me = m_event.athleteOf( m_human );
    if ( me >= 0 && me < static_cast<int>( m_event.field().size() ) ) commentary().startNumber( me + 1, m_event.field()[static_cast<size_t>( me )].m_nation );
    m_cursor = 0;
    m_hit = 0;
    m_hits.clear();
    m_fell = false;
    m_slide = 0.0f;
    m_fallClock = -1.0f;
    m_kissT = -1.0f;
    m_body.tumble().stop();
    m_body.cheer().stop();
    m_body.seated( false );
    m_runOver = false;
    m_outTime = 0.0f;
    m_runTime = 0.0f;
    m_x = 2.0f;
    m_vxNow = 0.0f;
    m_s = -( m_sLip - 0.25f );
    m_w = 0.0f;
    m_leg = LegE::DOWN;
    m_air = BoardAir();
    m_pumped = false;
    m_pumpGain = 0.0f;
    m_pumpVerdict = CueVerdictE::NONE;
    m_popVerdict = CueVerdictE::NONE;
    m_popTapped = false;
    m_popQ = 0.0f;
    m_newBest = false;
    m_score = BoardScoreS{};
    m_judgedRun = false;
    m_tapWait = false;
    m_camCut = true;
    m_blend = 1.0f;
    m_wall = 0;
    float z, y, a;
    profile( m_s, z, y, a );
    m_pos = { m_x, y, z };
}

void Halfpipe::dropIn()
{
    m_phase = PhaseE::RIDE;
    m_phaseTime = 0.0f;
    m_runTime = 0.0f;
    m_w = 6.4f;      // a push off the platform: the first hit is a small one
    m_leg = LegE::DOWN;
    if ( m_demo )
    {
        m_model = BoardHumanS{};
        m_model.m_err = 0.03f;
        m_model.m_anticipate = true;
    }
    m_pilot.begin( m_model, m_lucky );
    m_pumpPilot.begin( m_model, m_lucky );
}

float Halfpipe::untilBottom() const
{
    // The crossing of the middle, the board run on from here (the pump's ring must close exactly there).
    float s = m_s, w = m_w, t = 0.0f;
    if ( s * w >= 0.0f && std::fabs( s ) > 0.5f * m_spec.m_flat ) return 9.0f;   // going up: no crossing ahead
    for ( int i = 0; i < 4000; ++i )
    {
        float z, y, a;
        profile( s, z, y, a );
        w += ( -Gravity * std::sin( a ) * ( s < 0.0f ? -1.0f : 1.0f ) - 0.0012f * w * std::fabs( w ) ) * Step;
        const float s0 = s;
        s += w * Step;
        t += Step;
        if ( s0 * s <= 0.0f ) return t;
    }
    return 9.0f;
}

float Halfpipe::untilLip() const
{
    float s = m_s, w = m_w, t = 0.0f;
    for ( int i = 0; i < 6000; ++i )
    {
        float z, y, a;
        profile( s, z, y, a );
        const float s0 = s;
        w += ( -Gravity * std::sin( a ) * ( s < 0.0f ? -1.0f : 1.0f ) - 0.0012f * w * std::fabs( w ) ) * Step;
        s += w * Step;
        t += Step;
        if ( s0 * s <= 0.0f )
        {
            // The crossing's energy.
            const float v2 = w * w * Keep + BaseGain + pumpEnergy( m_pumpVerdict );
            w = ( w < 0.0f ? -1.0f : 1.0f ) * std::sqrt( v2 );
        }
        if ( std::fabs( s ) >= m_sLip && s * w > 0.0f ) return t;
        if ( w * ( s < 0.0f ? -1.0f : 1.0f ) < 0.0f && std::fabs( s ) > 0.5f * m_spec.m_flat && t > 0.3f && i > 0 && s * w < 0.0f && std::fabs( w ) < 0.05f ) return 9.0f;
    }
    return 9.0f;
}

void Halfpipe::crossBottom()
{
    // The energy at the middle: what was kept, what the slope gives and what the pump added.
    const float v2 = m_w * m_w * Keep + BaseGain + pumpEnergy( m_pumpVerdict );
    m_w = ( m_w < 0.0f ? -1.0f : 1.0f ) * std::sqrt( v2 );
    m_pumped = false;
    m_sinceCross = 0.0f;
    m_pumpVerdict = pumpEnergy( m_pumpVerdict ) > 0.0f ? m_pumpVerdict : CueVerdictE::NONE;
    m_leg = LegE::UP;
    m_popTapped = false;
    m_popQ = 0.0f;
    m_popVerdict = CueVerdictE::NONE;
}

void Halfpipe::takeOff()
{
    const float sg = m_s < 0.0f ? -1.0f : 1.0f;
    m_wall = sg < 0.0f ? 0 : 1;
    m_wLip = std::fabs( m_w );
    const float vy = m_wLip * std::sin( WallAngle ) + 0.8f * m_popQ;
    const float T = ( vy + std::sqrt( vy * vy + 2.0f * Gravity * DropBelow ) ) / Gravity;
    // The landing: on the transition DropBelow under the lip, a little inside it.
    const float phi = std::acos( clampf( 1.0f - ( m_lipY - DropBelow ) / m_spec.m_radius, -1.0f, 1.0f ) );
    m_sLand = sg * ( 0.5f * m_spec.m_flat + phi * m_spec.m_radius );
    float zl, yl, al;
    profile( m_sLand, zl, yl, al );
    m_zLand = zl;
    BoardAirSetupS s;
    const SlotS &sl = slot();
    s.m_trick = { BoardFamilyE::SPIN, sl.m_dir, sl.m_degrees, sl.m_grab };
    s.m_difficulty = m_difficulty;
    s.m_assistLand = m_assistLand;
    s.m_assistGrab = m_assistGrab;
    s.m_tapLanding = false;
    s.m_airTime = T;
    s.m_pop = m_popQ;
    s.m_height = vy * vy / ( 2.0f * Gravity );
    s.m_distance = m_vxNow * T;
    m_air.begin( s );
    m_airT = 0.0f;
    m_airTime = T;
    m_apex = s.m_height;
    m_leg = LegE::AIR;
    m_qFrom = m_lastRot;
    m_blend = 0.0f;
}

void Halfpipe::touchDown()
{
    const float sg = m_wall == 0 ? -1.0f : 1.0f;
    const float vyI = std::sqrt( 2.0f * Gravity * ( m_apex + DropBelow ) );
    float       z, y, a;
    profile( m_sLand, z, y, a );
    m_s = m_sLand;
    m_w = -sg * vyI * std::sin( a ) * std::sqrt( LandLoss );
    m_leg = LegE::DOWN;
    m_landedNow = true;
    m_pumped = false;
    m_pumpVerdict = CueVerdictE::NONE;
    m_qFrom = m_lastRot;
    m_blend = 0.0f;
    m_pumpPilot.begin( m_model, m_lucky );
}

void Halfpipe::step( const BoardCtrlS &c )
{
    const CueWindowS win = cueWindow( m_difficulty );
    m_runTime += Step;
    // The speed down the pipe eases up to its pace.
    m_vxNow = approach( m_vxNow, m_fell ? 0.0f : m_vx, 1.2f, Step );
    m_x += m_vxNow * Step;
    if ( m_fell )
    {
        m_w *= std::exp( -1.4f * Step );
        m_vxNow *= std::exp( -1.2f * Step );
    }
    if ( m_leg == LegE::AIR )
    {
        m_airT += Step;
        m_air.step( Step, c );
        // A press just after the lip is a late take-off.
        if ( c.m_tap && !m_popTapped && m_airT < 0.30f )
        {
            m_popTapped = true;
            m_popVerdict = CueVerdictE::LATE;
            m_popAge = 0.0f;
            m_popQ = 0.35f;
        }
        const float sg = m_wall == 0 ? -1.0f : 1.0f;
        const float u = clampf( m_airT / m_airTime, 0.0f, 1.0f );
        const float vy = std::sqrt( 2.0f * Gravity * m_apex );
        const float zl = std::fabs( m_zLand );
        m_pos.y = m_lipY + vy * m_airT - 0.5f * Gravity * m_airT * m_airT;
        m_pos.z = sg * ( lerpf( m_lipZ, zl, u ) + 0.9f * std::sin( Pi * u ) );
        m_pos.x = m_x;
        if ( m_airT >= m_airTime ) touchDown();
        return;
    }
    // Riding: the board runs up and down the walls.
    float z, y, a;
    profile( m_s, z, y, a );
    const float sg = m_s < 0.0f ? -1.0f : 1.0f;
    const float sOld = m_s;
    m_w += ( -Gravity * std::sin( a ) * sg - 0.0012f * m_w * std::fabs( m_w ) ) * Step;
    m_s += m_w * Step;
    m_leg = m_s * m_w > 0.0f && std::fabs( m_s ) > 0.5f * m_spec.m_flat ? LegE::UP : LegE::DOWN;
    if ( sOld * m_s <= 0.0f && m_w != 0.0f ) crossBottom();
    profile( m_s, z, y, a );
    m_pos = { m_x, y, z };
    // The pump at the bottom: a press as the ring closes (the beginner's game pumps by itself, fairly).
    if ( m_leg == LegE::DOWN && !m_pumped && !m_fell )
    {
        const float lead = untilBottom();
        if ( c.m_tap && lead <= win.m_open )
        {
            m_pumpVerdict = cueJudge( lead, win );
            m_pumpAge = 0.0f;
            m_pumped = true;
        }
        else if ( m_assistPump && lead < 0.03f )
        {
            m_pumpVerdict = CueVerdictE::GOOD;
            m_pumpAge = 0.0f;
            m_pumped = true;
        }
    }
    // A pump a moment after the middle still counts, a little (the word says it was late).
    m_sinceCross += Step;
    if ( m_leg == LegE::UP && !m_pumped && !m_popTapped && m_sinceCross < 0.30f && c.m_tap && !m_fell )
    {
        m_pumpVerdict = CueVerdictE::LATE;
        m_pumpAge = 0.0f;
        m_pumped = true;
        m_w = ( m_w < 0.0f ? -1.0f : 1.0f ) * std::sqrt( m_w * m_w + pumpEnergy( CueVerdictE::LATE ) );
    }
    else if ( m_leg == LegE::UP && !m_popTapped && c.m_tap && !m_fell && m_sinceCross >= 0.30f )
    {
        const float lead = untilLip();
        if ( lead <= win.m_open )
        {
            m_popVerdict = cueJudge( lead, win );
            m_popQ = m_popVerdict == CueVerdictE::PERFECT ? 1.0f : m_popVerdict == CueVerdictE::GOOD ? 0.75f : 0.35f;
            m_popAge = 0.0f;
            m_popTapped = true;
        }
    }
    // At the lip: off into the air (when there is speed for it and hits left).
    if ( m_leg == LegE::UP && std::fabs( m_s ) >= m_sLip )
    {
        if ( m_hit < m_hitsWanted && !m_fell && std::fabs( m_w ) > 2.0f )
        {
            if ( !m_popTapped )
            {
                m_popQ = 0.1f;
                m_popVerdict = CueVerdictE::LATE;
                m_popAge = 0.0f;
            }
            takeOff();
        }
        else
        {
            // No more hits (or no speed): over the lip's edge it turns back.
            m_s = sg * m_sLip;
            m_w = -sg * std::min( std::fabs( m_w ), 3.0f ) * 0.5f;
        }
    }
    if ( m_runOver ) m_outTime += Step;
}

void Halfpipe::judge()
{
    m_score = judgePipe( m_hits, m_hitsWanted, PipeReach, m_rng );
    m_judgedRun = true;
}

PipeRunS Halfpipe::simulate( int venue, const std::vector<SlotS> &plan, const BoardHumanS &human, int diff, bool assist, unsigned seed )
{
    static std::vector<std::unique_ptr<Halfpipe>> sites;
    if ( sites.empty() ) sites.resize( static_cast<size_t>( pipePlaces() ) );
    const size_t index = static_cast<size_t>( std::clamp( venue, 0, pipePlaces() - 1 ) );
    if ( !sites[index] ) sites[index].reset( new Halfpipe( venue ) );
    Halfpipe &h = *sites[index];
    Rng       rng( seed * 6007u + 5u );
    h.m_difficulty = diff;
    h.m_assistLand = h.m_assistGrab = h.m_assistPump = assist;
    h.m_plan = plan;
    h.toTop();
    h.m_runOver = false;
    h.m_demo = false;
    h.m_model = human;
    h.m_lucky = rng;
    h.dropIn();
    PipeRunS out;
    for ( int i = 0; i < 240 * 90 && !( h.m_runOver && h.m_outTime > 2.0f ) && h.m_x < h.m_spec.m_length; ++i )
    {
        BoardCtrlS c;
        if ( h.m_leg == LegE::AIR )
        {
            c = h.m_pilot.air( h.m_air );
            if ( !h.m_popTapped ) c.m_tap = h.m_pilot.popNow( -h.m_airT );
        }
        else if ( h.m_leg == LegE::UP )
            c.m_tap = h.m_pilot.popNow( h.untilLip() ) || ( !h.m_pumped && h.m_sinceCross < 0.30f && h.m_pumpPilot.popNow( -h.m_sinceCross ) );
        else if ( !h.m_pumped )
            c.m_tap = h.m_pumpPilot.popNow( h.untilBottom() );
        const LegE before = h.m_leg;
        h.step( c );
        if ( before == LegE::UP && h.m_leg == LegE::AIR ) h.m_pilot.begin( human, h.m_lucky );
        if ( before == LegE::DOWN && h.m_leg == LegE::UP ) h.m_pilot.begin( human, h.m_lucky );
        if ( h.m_leg == LegE::AIR && h.m_air.done() && h.m_airT >= h.m_airTime - 1e-4f )
        {
            // (touchDown ran inside step: the hit is judged when its window is over)
        }
        if ( h.m_landedNow )
        {
            h.m_landedNow = false;
            BoardRunS r = h.m_air.result();
            r.m_pop = h.m_popQ;
            r.m_wall = h.m_wall;
            h.m_hits.push_back( r );
            out.m_maxHeight = std::max( out.m_maxHeight, r.m_height );
            ++h.m_hit;
            if ( r.m_fall )
            {
                h.m_fell = true;
                h.m_runOver = true;
            }
            else if ( h.m_hit >= h.m_hitsWanted )
                h.m_runOver = true;
        }
    }
    out.m_hits = h.m_hits;
    out.m_fell = h.m_fell;
    out.m_time = h.m_runTime;
    Rng judges( seed * 31u + 3u );
    out.m_score = judgePipe( out.m_hits, h.m_hitsWanted, PipeReach, judges );
    return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// The pose and the body.

BoardPoseS Halfpipe::pose() const
{
    BoardLookS l;
    l.m_goofy = m_goofy[m_human];
    if ( m_phase == PhaseE::PLAN )
    {
        l.m_flex = 0.22f;
        l.m_arms = 0.0f;
        return poseOf( l );
    }
    if ( m_leg == LegE::AIR )
    {
        l.m_flex = 0.34f + 0.40f * m_air.grabAmount();
        l.m_arms = clampf( m_air.rate() / 420.0f, 0.0f, 1.0f );
        l.m_grab = m_air.grabAmount();
        l.m_grabKind = slot().m_grab;
        l.m_lift = 0.04f;
        l.m_flex = std::max( l.m_flex, 0.6f * ( 1.0f - smooth01( m_airT / 0.3f ) ) );
        l.m_headTurn = 0.7f;
        // The shoulders lead the spin off the lip, then the body has caught up.
        l.m_wind = spinWay() * 0.40f * ( 1.0f - smooth01( m_airT / 0.40f ) );
        return poseOf( l );
    }
    // Riding: a crouch that deepens where the wall curves up, the arms out.
    float z, y, a;
    profile( m_s, z, y, a );
    l.m_flex = 0.40f + 0.30f * std::min( a / 0.8f, 1.0f ) + ( m_slide > 0.0f ? 0.0f : 0.0f );
    l.m_arms = 0.1f;
    l.m_fall = m_fell;
    // Up the wall to a hit: the shoulders and the arms wind up against the spin's way, and just before the lip they
    // throw round into it.
    if ( m_leg == LegE::UP && m_hit < m_hitsWanted && !m_fell )
    {
        const float t = untilLip();
        const float load = smooth01( ( 0.75f - t ) / 0.40f ), release = smooth01( ( 0.18f - t ) / 0.18f );
        l.m_wind = spinWay() * ( -0.70f * load * ( 1.0f - release ) + 0.40f * release );
    }
    if ( m_blend < 1.0f && m_leg == LegE::DOWN && m_airT > 0.0f ) l.m_flex = 0.8f - 0.4f * m_blend;
    return poseOf( l );
}

Quaternion Halfpipe::orientation() const
{
    // The orientation in the pipe's own frame (x down the pipe, y up from the floor's plane, z across).
    const bool   goofy = m_goofy[m_human] != m_switch;
    const Matrix yaw = MatrixRotateY( goofy ? Pi : 0.0f );
    Quaternion   q;
    if ( m_leg == LegE::AIR )
    {
        Matrix r = MatrixMultiply( yaw, m_air.rotation() );
        q = QuaternionFromMatrix( r );
    }
    else
    {
        float z, y, a;
        profile( m_s, z, y, a );
        const float   sg = m_s < 0.0f ? -1.0f : 1.0f;
        const Vector3 v = { m_vxNow, m_w * std::sin( a ) * sg, m_w * std::cos( a ) };
        const Vector3 n = { 0.0f, std::cos( a ), -std::sin( a ) * sg };
        Vector3       h = Vector3Length( v ) < 0.3f ? Vector3{ 1.0f, 0.0f, 0.0f } : Vector3Normalize( v );
        h = Vector3Normalize( h - n * Vector3DotProduct( h, n ) );
        q = axesQuaternion( h, n, Vector3CrossProduct( h, n ) );
        // The yaw (goofy, switch) first.
        q = QuaternionMultiply( QuaternionFromMatrix( yaw ), q );
    }
    Quaternion cur = q;
    if ( m_blend < 1.0f )
    {
        // A normalized mix of the old and the wanted orientation (the shorter way round).
        const float t = smooth01( m_blend );
        Quaternion  from = m_qFrom;
        if ( from.x * q.x + from.y * q.y + from.z * q.z + from.w * q.w < 0.0f ) from = { -from.x, -from.y, -from.z, -from.w };
        cur = QuaternionNormalize( { lerpf( from.x, q.x, t ), lerpf( from.y, q.y, t ), lerpf( from.z, q.z, t ), lerpf( from.w, q.w, t ) } );
    }
    return cur;
}

Matrix Halfpipe::bodyMatrix() const
{
    // The orientation tilted with the pipe, the board's place in the world.
    const float   alpha = m_spec.m_slope * DegToRad;
    const Matrix  R = MatrixMultiply( QuaternionToMatrix( orientation() ), MatrixRotateZ( -alpha ) );
    Vector3       where = m_pos;
    const Vector3 com = m_body.com();
    // The rider's origin: the board's middle on the snow (or, in the air, the body's centre of mass at m_pos).
    const Vector3 p = { where.x * std::cos( alpha ) + where.y * std::sin( alpha ), -where.x * std::sin( alpha ) + where.y * std::cos( alpha ), where.z };
    if ( m_leg == LegE::AIR )
    {
        const Vector3 off = Vector3Transform( com, R );
        return MatrixMultiply( R, MatrixTranslate( p.x - off.x, p.y - off.y, p.z - off.z ) );
    }
    return MatrixMultiply( R, MatrixTranslate( p.x, p.y, p.z ) );
}

Vector3 Halfpipe::pipeToWorld( Vector3 p ) const
{
    const float alpha = m_spec.m_slope * DegToRad;
    return { p.x * std::cos( alpha ) + p.y * std::sin( alpha ), -p.x * std::sin( alpha ) + p.y * std::cos( alpha ), p.z };
}

// ---------------------------------------------------------------------------------------------------------------------
// The frame.

void Halfpipe::planInput( SportContextS &c, const InputS &in )
{
    ( void )c;
    const int n = static_cast<int>( m_plan.size() );
    if ( in.m_left ) m_cursor = ( m_cursor + n - 1 ) % n;
    if ( in.m_right ) m_cursor = ( m_cursor + 1 ) % n;
    SlotS &s = m_plan[static_cast<size_t>( m_cursor )];
    if ( in.m_up ) s.m_degrees = std::min( s.m_degrees + 180, 1080 );
    if ( in.m_down ) s.m_degrees = std::max( s.m_degrees - 180, 0 );
    if ( in.m_alt && !m_altWas ) s.m_grab = static_cast<GrabE>( ( static_cast<int>( s.m_grab ) + 1 ) % GrabCount );
    if ( in.m_camera ) s.m_dir = -s.m_dir;
}

void Halfpipe::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_popAge += dt;
    m_pumpAge += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool action = in.m_jump.m_action;
    // The replay of the run's biggest hit (TrickReplay.h) before the kiss and cry: the action button skips it, the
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
    switch ( m_phase )
    {
    case PhaseE::PLAN:
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "plan" );
        if ( !m_demo ) planInput( c, in );
        if ( ( !m_demo && action && m_phaseTime > 0.35f ) || ( m_demo && m_phaseTime > 1.6f ) )
        {
            dropIn();
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            tutorialEvent( c, "go" );
        }
        break;
    case PhaseE::RESULT:
        // (A button during the kiss and cry goes on to the tables.)
        if ( !m_demo && action && m_phaseTime > 0.8f && KissCry::shown( m_kissT, m_kissLen ) )
            m_kissT = m_kissLen;
        else if ( m_demo ? m_phaseTime > 3.0f + m_kissLen : ( action && m_phaseTime > 0.8f ) )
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
    case PhaseE::RIDE:
    {
        if ( action ) m_tapWait = true;
        m_accum += dt;
        const LegE legBefore = m_leg;
        while ( m_accum >= Step )
        {
            BoardCtrlS ctrl;
            if ( m_demo )
            {
                if ( m_leg == LegE::AIR )
                {
                    ctrl = m_pilot.air( m_air );
                    if ( !m_popTapped ) ctrl.m_tap = m_pilot.popNow( -m_airT );
                }
                else if ( m_leg == LegE::UP )
                    ctrl.m_tap = m_pilot.popNow( untilLip() ) || ( !m_pumped && m_sinceCross < 0.30f && m_pumpPilot.popNow( -m_sinceCross ) );
                else if ( !m_pumped )
                    ctrl.m_tap = m_pumpPilot.popNow( untilBottom() );
            }
            else
            {
                ctrl.m_tap = m_tapWait;
                ctrl.m_hold = in.m_hold;
                ctrl.m_grab = in.m_alt;
            }
            m_tapWait = false;
            const LegE before = m_leg;
            step( ctrl );
            if ( before == LegE::UP && m_leg == LegE::AIR && m_demo )
                m_pilot.begin( m_model, m_lucky );
            if ( before == LegE::DOWN && m_leg == LegE::UP && m_demo )
                m_pilot.begin( m_model, m_lucky );
            if ( m_landedNow )
            {
                BoardRunS r = m_air.result();
                // (COLDGOLD_FALL: down at the first landing after so many seconds, to look at the falls.)
                if ( tumbleForcedAt() >= 0.0f && m_runTime > tumbleForcedAt() ) r.m_fall = true, r.m_landed = false;
                r.m_pop = m_popQ;
                r.m_wall = m_wall;
                m_hits.push_back( r );
                ++m_hit;
                if ( r.m_fall )
                {
                    m_fell = true;
                    m_slide = 1.0f;
                    m_runOver = true;
                    startFall();
                    commentary().react( ReactE::FALL );
                }
                else if ( m_hit >= m_hitsWanted )
                    m_runOver = true;
                if ( !m_demo ) ( r.m_fall ? haptic( HapticE::FALL ) : haptic( HapticE::LANDING_SOFT, r.m_land ) );
                m_landedNow = false;
                m_sprayNow = true;
            }
            m_accum -= Step;
            if ( m_runOver && m_outTime > 2.2f ) break;
        }
        if ( m_blend < 1.0f ) m_blend = std::min( m_blend + dt / 0.28f, 1.0f );
        if ( legBefore == LegE::UP && m_leg == LegE::AIR && !m_demo ) haptic( HapticE::LAUNCH );
        // The tutorial's moments.
        if ( m_leg == LegE::DOWN && untilBottom() < 1.2f ) tutorialEvent( c, "pump" );
        if ( m_pumped ) tutorialEvent( c, "pumped" );
        if ( m_leg == LegE::UP && untilLip() < 1.2f ) tutorialEvent( c, "lip" );
        if ( m_leg == LegE::AIR )
        {
            tutorialEvent( c, "air" );
            if ( m_air.releaseNow() ) tutorialEvent( c, "target" );
            if ( in.m_alt ) tutorialEvent( c, "grabbed" );
        }
        if ( m_sprayNow )
        {
            m_sprayNow = false;
            tutorialEvent( c, "landed" );
            c.m_audio.thump( 0.7f );
            const Vector3 vel = dt > 0.0f ? ( m_pos - m_fxLast ) * ( 1.0f / dt ) : Vector3{ m_vxNow, 0.0f, 0.0f };
            m_fx.landing( pipeToWorld( m_pos ), pipeToWorld( Vector3Length( vel ) < 40.0f ? vel : Vector3{ m_vxNow, 0.0f, 0.0f } ), 0.6f );
        }
        const bool end = m_x >= m_spec.m_length - 2.0f || ( m_runOver && m_outTime > 2.2f ) || m_runTime > 90.0f;
        if ( end && !m_judgedRun && !m_replayed && !m_tutorialOn )
        {
            // The replay first: the television camera high on the other deck (above the people there), across the pipe
            // from the hit.
            m_replayed = true;
            const float alpha = m_spec.m_slope * DegToRad;
            m_replay.start( [this, alpha]( Vector3 top ) {
                const float x = top.x * std::cos( alpha ) - top.y * std::sin( alpha );
                const float z = top.z > 0.0f ? -( m_lipZ + 4.5f ) : m_lipZ + 4.5f, y = m_lipY + 7.0f, cx = x - 6.0f;
                return Vector3{ cx * std::cos( alpha ) + y * std::sin( alpha ),
                                -cx * std::sin( alpha ) + y * std::cos( alpha ), z };
            } );
            if ( m_replay.on() ) break;
        }
        if ( end && !m_judgedRun )
        {
            judge();
            // The achievements: every hit of the plan stood, and a hit as high as the full amplitude asks.
            bool every = !m_fell && static_cast<int>( m_hits.size() ) >= m_hitsWanted;
            for ( const BoardRunS &hit : m_hits )
            {
                every = every && hit.m_landed;
                if ( hit.m_landed && hit.m_height >= PipeReach ) unlockAchievement( c.m_settings, "HALFPIPE_HIGH" );
            }
            if ( every ) unlockAchievement( c.m_settings, "HALFPIPE_ALLHITS" );
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
            m_event.humanScored( m_score.m_points,
                                 std::to_string( static_cast<int>( m_hits.size() ) ) + L( " Tricks", " hits" ) + ( m_fell ? L( " \xC2\xB7 Sturz", " \xC2\xB7 fall" ) : "" ), 0 );
            RecordS &rec = c.m_settings.record( "halfpipe", venueName() );
            m_newBest = m_score.m_points > rec.m_points;
            if ( m_newBest && !m_demo )
            {
                rec.m_points = m_score.m_points;
                c.m_settings.logRecord( "halfpipe:" + venueName(), m_score.m_points );
                c.m_audio.fanfare( false );
            }
            commentary().finish( m_score.m_points, UnitE::POINTS, m_event.place( m_human ), static_cast<int>( m_event.field().size() ),
                                 m_newBest ? BestE::SCORE : BestE::NONE );
            startResult();
            tutorialEvent( c, "result" );
        }
        break;
    }
    }
    m_altWas = in.m_alt;
    // The board's edge biting into the walls throws snow down towards the flat, the more the higher up the wall. (The
    // pipe's frame is tilted with the slope: the spray goes into the world's, or it flew metres above the pipe.)
    if ( m_phase == PhaseE::RIDE && m_leg != LegE::AIR && dt > 0.0f )
    {
        const Vector3 vel = ( m_pos - m_fxLast ) * ( 1.0f / dt );
        if ( Vector3Length( vel ) < 40.0f )
            m_fx.carve( pipeToWorld( m_pos ), { 0.0f, 0.0f, m_pos.z > 0.0f ? -1.0f : 1.0f }, pipeToWorld( vel ),
                        clampf( std::fabs( m_pos.z ) / 7.0f, 0.3f, 1.0f ), dt );
    }
    m_fxLast = m_pos;
    m_fx.tracks().add( 0, pipeToWorld( m_pos + Vector3{ 0.0f, 0.03f, m_pos.z > 1.0f ? -0.02f : m_pos.z < -1.0f ? 0.02f : 0.0f } ),
                       m_phase == PhaseE::RIDE && m_leg != LegE::AIR, { 0.05f, 0.1f, 1.0f } );
    m_fx.update( dt );
    m_lastRot = orientation();   // what the next blend (take-off, landing) starts from
    if ( m_fallClock >= 0.0f ) m_fallClock += dt;
    if ( m_kissT >= 0.0f ) m_kissT += dt;
    {
        // The rider's body with the motion layer, on the site's clock: a real fall on its own path, the kiss and cry's
        // bench after the run.
        MotionCueS cue;
        cue.m_world = bodyMatrix();
        cue.m_clock = m_clock;
        m_body.fallAt( m_fallClock );
        if ( m_fallClock >= 0.0f )
        {
            m_body.tumble().at( m_fallClock );
            const Vector3 o = m_body.tumble().spot();
            cue.m_world = MatrixTranslate( o.x, o.y, o.z );
        }
        m_body.cheerAt( m_body.isSeated() ? m_kissT : -1.0f );
        if ( m_body.isSeated() ) cue.m_world = m_kiss.seat();
        cue.m_cut = m_kissCut;
        m_kissCut = false;
        m_body.update( c.m_figure, m_female ? 1 : 0, pose(), &cue );
        if ( m_phase == PhaseE::RIDE ) m_replay.record( m_clock, bodyMatrix(), m_body, m_leg == LegE::AIR );
    }
    m_kiss.update( c.m_figure, m_body.isSeated() ? m_kissT : -1.0f, m_kissMood, m_cam.position, dt );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float want = m_leg == LegE::AIR ? 0.6f : m_phase == PhaseE::RESULT ? 0.5f : 0.3f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    const float speed = std::sqrt( m_vxNow * m_vxNow + m_w * m_w );
    c.m_audio.setWind( 0.05f + 0.5f * clampf( speed / 16.0f, 0.0f, 1.0f ), 0.4f );
    c.m_audio.setSkis( m_phase == PhaseE::RIDE && m_leg != LegE::AIR && !m_fell ? clampf( speed / 14.0f, 0.0f, 1.0f ) * 0.5f : 0.0f, 0.0f );
    c.m_audio.setCrowd( 0.35f, m_cheer );
}

// ---------------------------------------------------------------------------------------------------------------------
// The camera.

void Halfpipe::updateCamera( float dt )
{
    const float   alpha = m_spec.m_slope * DegToRad;
    auto          W = [&]( float x, float y, float z ) { return Vector3{ x * std::cos( alpha ) + y * std::sin( alpha ), -x * std::sin( alpha ) + y * std::cos( alpha ), z }; };
    const Vector3 rider = m_phase == PhaseE::PLAN ? W( m_x, 0.0f, m_s < 0.0f ? -m_lipZ : m_lipZ ) : W( m_pos.x, m_pos.y + ( m_leg == LegE::AIR ? 0.0f : 0.9f ), m_pos.z );
    Vector3       pos = rider, target = rider;
    float         fov = 50.0f, rate = 4.0f;
    switch ( m_phase )
    {
    case PhaseE::PLAN:
        // The pipe seen from above its top: both walls, the whole run ahead.
        pos = W( -6.0f, m_lipY + 5.5f, 0.0f );
        target = W( 40.0f, 0.0f, 0.0f );
        fov = 62.0f;
        rate = 3.0f;
        break;
    case PhaseE::RIDE:
        if ( m_leg == LegE::AIR )
        {
            // Close on the air: from the pipe's middle, across to the wall the rider flies over.
            pos = W( m_pos.x - 9.0f, std::max( m_pos.y * 0.5f, 1.5f ) + 2.0f, 0.0f );
            target = rider;
            fov = clampf( 2.0f * std::atan( 3.4f / Vector3Distance( pos, rider ) ) * RadToDeg, 14.0f, 45.0f );
            rate = 6.0f;
        }
        else
        {
            // Behind and above, down the pipe, both walls in the picture.
            pos = W( m_pos.x - 13.0f, 4.6f, m_pos.z * 0.25f );
            target = W( m_pos.x + 7.0f, 1.8f, m_pos.z * 0.6f );
            fov = lerpf( 52.0f, 62.0f, clampf( std::fabs( m_w ) / 14.0f, 0.0f, 1.0f ) );
            rate = 9.0f;
        }
        break;
    case PhaseE::RESULT:
        pos = W( m_pos.x - 9.0f, 3.0f, 3.0f );
        target = W( m_pos.x + 1.0f, 1.5f, 0.0f );
        fov = 50.0f;
        rate = 2.0f;
        break;
    }
    if ( m_fallClock >= 0.0f )
    {
        // A fall: from up the pipe and above, on the tumbling, sliding body until it stands again.
        const Vector3 body = m_body.tumble().centre();
        pos = body + Vector3{ -7.5f * std::cos( alpha ), 3.2f + 7.5f * std::sin( alpha ), -body.z * 0.35f + 1.5f };
        target = body;
        fov = 44.0f;
        rate = 5.0f;
    }
    if ( m_body.isSeated() )
    {
        // The kiss and cry (cut to at the result).
        const Camera3D k = m_kiss.camera( m_kissT );
        pos = k.position;
        target = k.target;
        fov = k.fovy;
        rate = 30.0f;
    }
    if ( m_closeup )
    {
        const float a = m_closeAngle != 0.0f ? m_closeAngle * DegToRad : m_clock * 0.45f;   // --angle: fixed
        pos = rider + Vector3{ 3.4f * std::cos( a ), 0.6f, 3.4f * std::sin( a ) };
        target = rider;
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
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0, 1, 0 };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

// ---------------------------------------------------------------------------------------------------------------------
// The fall and the kiss and cry.

void Halfpipe::startFall()
{
    // In the world: the pipe's velocity on the wall (along it, and down the wall's arc) turned with the pipe's fall.
    const float alpha = m_spec.m_slope * DegToRad, ca = std::cos( alpha ), sa = std::sin( alpha );
    float       z, y, a;
    profile( m_s, z, y, a );
    const float   sg = m_s < 0.0f ? -1.0f : 1.0f;
    const Vector3 v = { m_vxNow, m_w * std::sin( a ) * sg, m_w * std::cos( a ) };
    TumbleStartS  ts;
    ts.m_frame = bodyMatrix();
    ts.m_vel = { v.x * ca + v.y * sa, -v.x * sa + v.y * ca, v.z };
    ts.m_side = sg;
    ts.m_cause = m_hits.empty() || m_hits.back().m_land < 0.3f ? TumbleCauseE::BACK : TumbleCauseE::SIDE;
    ts.m_gear = TumbleGearE::BOARD;
    ts.m_seed = static_cast<unsigned>( m_hit ) * 61u + static_cast<unsigned>( m_x * 5.0f ) + 3u;
    ts.m_spin = clampf( Vector3Length( ts.m_vel ) / 14.0f, 0.5f, 1.2f );
    ts.m_face = { ca, -sa, 0.0f };
    m_body.tumble().start(
        ts, []( const void *h, float x, float z ) { return static_cast<const Halfpipe *>( h )->terrainY( x, z ); },
        this );
    m_fallClock = 0.0f;
}

void Halfpipe::startResult()
{
    m_kissT = 0.0f;
    const CheerResultE result = KissCry::resultOf( m_event.place( m_human ), m_newBest && !m_demo, m_fell, m_kissMood );
    m_kissLen = KissCry::Show;
    if ( m_fell )
    {
        // The camera stays on the rider getting up; the tables come when he has shown that all is well.
        if ( m_body.tumble().on() )
            m_kissLen = std::max( KissCry::Show, m_body.tumble().doneAt() - std::max( m_fallClock, 0.0f ) + 0.3f );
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
