/**
 * @file FigSkate.cpp
 * @brief Figure skating: the competition (the field, the segments, the start orders, the players' turns), the
 *        programme skated to its music (the controls, the performer, the music's clock), the skater on the ice (the
 *        path, the speed, the facing, the jumps' flight, the spins, the steps' turns, the falls) and the camera.
 * @author Rene Weller
 */
#include "FigSkate.h"

#include "Achievements.h"
#include "Athletes.h"
#include "Commentary.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Physics.h"
#include "Race.h"
#include "Rumble.h"
#include "Soundtrack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

namespace
{

constexpr float Step = PhysicsStep;   ///< the performer's step (s)
constexpr float PathA = 21.0f;        ///< the programme's figure eight: half its length (m)
constexpr float PathB = 8.6f;         ///< ... half its width
constexpr float G = 9.81f;            ///< gravity

/** @return an angle wrapped into (-pi, pi] */
float wrapAngle( float a )
{
    while ( a > Pi ) a -= 2.0f * Pi;
    while ( a <= -Pi ) a += 2.0f * Pi;
    return a;
}

/**
 * @param[in] from  an unwrapped angle
 * @param[in] base  the angle wanted (any turn)
 * @return base plus whole turns, nearest to from
 */
float nearestTurn( float from, float base )
{
    return base + 2.0f * Pi * std::round( ( from - base ) / ( 2.0f * Pi ) );
}

/** @brief The figure eight's arc length, tabulated once: u at equal steps of arc. */
struct PathTableS
{
    std::vector<float> m_u;    ///< the parameter at every metre's tenth
    float              m_len = 0.0f;   ///< the loop's length (m)
};

/** @return the table */
const PathTableS &pathTable()
{
    static const PathTableS t = []
    {
        PathTableS out;
        constexpr int N = 4096;
        std::vector<float> s( N + 1, 0.0f );
        Vector2            prev = { 0.0f, 0.0f };
        for ( int i = 1; i <= N; ++i )
        {
            const float   u = 2.0f * Pi * static_cast<float>( i ) / N;
            const Vector2 p = { PathA * std::sin( u ), PathB * std::sin( 2.0f * u ) };
            s[static_cast<size_t>( i )] = s[static_cast<size_t>( i ) - 1] + Vector2Distance( p, prev );
            prev = p;
        }
        out.m_len = s.back();
        const int M = static_cast<int>( out.m_len * 10.0f ) + 1;
        out.m_u.resize( static_cast<size_t>( M ) + 1 );
        int j = 0;
        for ( int k = 0; k <= M; ++k )
        {
            const float want = std::min( static_cast<float>( k ) * 0.1f, out.m_len );
            while ( j < N && s[static_cast<size_t>( j ) + 1] < want ) ++j;
            const float a = s[static_cast<size_t>( j )], b = s[static_cast<size_t>( std::min( j + 1, N ) )];
            const float f = b > a ? ( want - a ) / ( b - a ) : 0.0f;
            out.m_u[static_cast<size_t>( k )] = 2.0f * Pi * ( static_cast<float>( j ) + f ) / N;
        }
        return out;
    }();
    return t;
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The competition.

FigSkate::FigSkate( SportContextS &c, int place )
{
    m_place = std::clamp( place, 0, static_cast<int>( fsRinks().size() ) - 1 );
    m_rink = fsRinks()[static_cast<size_t>( m_place )];
    m_drill = c.m_drill;
    m_players = m_drill ? 1 : std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_launch.m_difficulty >= 0 ? c.m_launch.m_difficulty : c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_demo = c.m_launch.m_demo;
    m_eventMode = c.m_event;
    m_quick = c.m_event ? std::clamp( c.m_quick, 0, 2 ) : 0;
    m_closeup = c.m_launch.m_closeup;
    m_gfx = std::clamp( c.m_settings.m_graphics, 0, 2 );
    m_tutorial = c.m_tutorial;
    m_seed = m_demo ? 4711u + static_cast<unsigned>( m_place ) * 13u : static_cast<unsigned>( GetTime() * 1000.0 ) * 7u + 4711u;
    if ( c.m_weatherSeed ) m_seed = c.m_weatherSeed + static_cast<unsigned>( m_place ) * 13u;
    m_rng.reseed( m_seed );
    m_fx.setQuality( m_gfx );
    buildRink( c );
    m_body.load( c.m_figure );
    commentary().enter( D_FIGURESKATING, weatherOf( c, m_rink.m_weather ), m_place );
    for ( const FsMusicS &m : fsMusic() ) soundtrack().prefetch( m.m_cue );
    newEvent();
    // The camera from the start (a tutorial's first words may hold the clock before the first frame).
    m_cut = true;
    updateCamera( 0.0f );
    poseAll( c );
}

FigSkate::~FigSkate()
{
    commentary().programme( "" );
    for ( Mesh *m : { &m_props, &m_signs, &m_glow, &m_bouquet, &m_bear, &m_rose } )
        if ( m->vertexCount ) UnloadMesh( *m );
}

void FigSkate::newEvent()
{
    m_field.clear();
    m_finished = false;
    const int total = m_drill ? m_players : m_quick == 2 ? 8 : 12;
    for ( int h = 0; h < m_players; ++h )
    {
        FsSkaterS s;
        s.m_name = Race::humanName( h, m_players );
        s.m_human = h;
        m_field.push_back( s );
    }
    const int                   others = total - m_players;
    const std::vector<AthleteS> names = pickAthletes( m_female, std::max( others, 1 ), m_seed * 31u + 7u );
    for ( int k = 0; k < others; ++k )
    {
        FsSkaterS s;
        s.m_name = names[static_cast<size_t>( k ) % names.size()].m_name;
        s.m_nation = names[static_cast<size_t>( k ) % names.size()].m_nation;
        s.m_skill = fieldSkill( m_difficulty, k, others );
        m_field.push_back( s );
    }
    m_segments.clear();
    if ( m_quick == 2 || m_tutorial || m_drill )
        m_segments.push_back( FsSegmentE::SNACK );
    else if ( m_quick == 1 )
        m_segments.push_back( FsSegmentE::FREE );
    else
        m_segments = { FsSegmentE::SHORT, FsSegmentE::FREE };
    // COLDGOLD_FIGSEG=free: the free skating alone (to look at its elements).
    if ( const char *seg = std::getenv( "COLDGOLD_FIGSEG" ); seg && std::string( seg ) == "free" ) m_segments = { FsSegmentE::FREE };
    m_seg = 0;
    startSegment();
}

void FigSkate::startSegment()
{
    const int n = static_cast<int>( m_field.size() );
    m_order.clear();
    if ( m_seg > 0 )
    {
        // The free skating: in reverse order of the standings so far, the leaders last.
        m_order = standings( -1 );
        std::reverse( m_order.begin(), m_order.end() );
    }
    else
    {
        // The draw: the computer's skaters at random, the players in the second half.
        std::vector<int> cpu, people;
        for ( int i = 0; i < n; ++i ) ( m_field[static_cast<size_t>( i )].m_human >= 0 ? people : cpu ).push_back( i );
        for ( size_t i = cpu.size(); i > 1; --i ) std::swap( cpu[i - 1], cpu[static_cast<size_t>( m_rng.below( static_cast<int>( i ) ) )] );
        m_order = cpu;
        for ( size_t h = 0; h < people.size(); ++h )
        {
            const int at = std::clamp( n / 2 + static_cast<int>( h ) * 2 + m_rng.below( 2 ), 0, static_cast<int>( m_order.size() ) );
            m_order.insert( m_order.begin() + at, people[h] );
        }
    }
    for ( int k = 0; k < n; ++k ) m_field[static_cast<size_t>( m_order[static_cast<size_t>( k )] )].m_order[std::min( m_seg, 1 )] = k;
    m_turn = 0;
    advance();
}

void FigSkate::advance()
{
    const int seg = std::min( m_seg, 1 );
    while ( m_turn < static_cast<int>( m_order.size() ) )
    {
        FsSkaterS &s = m_field[static_cast<size_t>( m_order[static_cast<size_t>( m_turn )] )];
        if ( s.m_human >= 0 && s.m_score[seg] < 0.0f )
        {
            m_human = s.m_human;
            toPick();
            return;
        }
        if ( s.m_human < 0 && s.m_score[seg] < 0.0f )
        {
            // A computer skater's programme: marked as it comes up.
            std::string best;
            s.m_marks[seg] = computerProgram( s, segment(), m_female, m_difficulty, m_seed * 977u + static_cast<unsigned>( m_order[static_cast<size_t>( m_turn )] ) * 31u + static_cast<unsigned>( m_seg ) * 7u, best );
            s.m_score[seg] = s.m_marks[seg].m_total;
            if ( !best.empty() ) s.m_best = best;
        }
        ++m_turn;
    }
    // The segment is over.
    m_phase = PhaseE::STANDINGS;
    m_phaseTime = 0.0f;
    m_cut = true;
    if ( m_seg + 1 >= static_cast<int>( m_segments.size() ) && !m_finished )
    {
        m_finished = true;
        commentary().between( true );
    }
}

void FigSkate::toPick()
{
    m_phase = PhaseE::PICK;
    m_phaseTime = 0.0f;
    m_row = 0;
    m_cut = true;
    const int kind = static_cast<int>( segment() );
    std::vector<FsElementS> &plan = m_plan[m_human][kind];
    if ( plan.empty() )
    {
        // The programme picked last time (the settings keep each slot's choice), else the suggestion.
        plan = suggestedProgram( segment(), m_female, suggestionSkill( m_difficulty ) );
        m_music[m_human][kind] = ( kind + m_human * 2 + ( m_female ? 0 : 2 ) ) % std::min( 4, static_cast<int>( fsMusic().size() ) );   // the programme pieces
        // The short bite to the calm pieces (the quick ones would make it shorter than half a minute).
        if ( segment() == FsSegmentE::SNACK ) m_music[m_human][kind] = 4;   // the short exhibition piece
    }
    m_look = fsLook( m_female, m_human == 0 ? 3u : 8u );
    const int me = m_order[static_cast<size_t>( std::min( m_turn, static_cast<int>( m_order.size() ) - 1 ) )];
    commentary().startNumber( m_field[static_cast<size_t>( me )].m_order[std::min( m_seg, 1 )] + 1, "" );
    // The skater waits by the gate.
    m_s = 0.0f;
    m_v = 0.0f;
    m_pos = m_gateAt + m_kissFace * 2.5f;
    m_y = 0.0f;
    m_tan = { 1.0f, 0.0f, 0.0f };
    m_heading = m_yaw = 0.0f;
    m_faceOff = m_faceTarget = 0.0f;
    m_body.reset();
    if ( m_demo || m_tutorial || m_drill ) plan = suggestedProgram( segment(), m_female, m_demo ? 0.62f : suggestionSkill( m_difficulty ) );
    if ( m_drill )
    {
        // The drill: one element a try, a jump and a spin in turn, straight from the start.
        const std::vector<FsElementS> full = suggestedProgram( FsSegmentE::SNACK, m_female, suggestionSkill( m_difficulty ) );
        plan = { full[static_cast<size_t>( m_book.m_series.count() % 2 == 0 ? 0 : 1 )] };
        m_music[m_human][kind] = 0;
        m_drillJudged = false;
        startProgram();
        return;
    }
    if ( m_tutorial )
    {
        m_phase = PhaseE::INTRO;
        m_phaseTime = 0.0f;
    }
}

void FigSkate::startProgram()
{
    const int kind = static_cast<int>( segment() );
    m_phase = PhaseE::SKATE;
    m_phaseTime = 0.0f;
    m_perf.begin( buildTimeline( m_plan[m_human][kind], m_music[m_human][kind], segment(), m_difficulty ) );
    FsPilotS hands;
    hands.m_error = 0.035f;
    // COLDGOLD_FIGSLOPPY=1: the demo's hands shaky (to look at the falls and the step-outs).
    if ( const char *sloppy = std::getenv( "COLDGOLD_FIGSLOPPY" ); sloppy && sloppy[0] >= '1' ) hands.m_error = sloppy[0] == '2' ? 0.45f : 0.22f;
    m_pilot.begin( hands, m_seed + static_cast<unsigned>( m_turn ) * 3u );
    m_judged = false;
    m_newBest = false;
    m_lastSeen = -1;
    m_shownResults = 0;
    m_wordAge = 9.0f;
    m_verdictAge = 9.0f;
    m_musicT = -1.0f;
    m_musicOn = true;
    m_fallAt = -9.0f;
    m_landSeen = -1;
    m_airSub = -1;
    m_spinWas = false;
    m_stepSeen = -1;
    m_stageWas = 0;
    m_chipsDone[0] = m_chipsDone[1] = false;
    m_gifts.clear();
    m_fx.clear();
    // From the start spot: the figure eight's middle, facing the judges.
    m_s = 0.0f;
    m_v = 0.0f;
    Vector3 tan{};
    float   curve = 0.0f;
    m_pos = pathAt( 0.0f, tan, curve );
    m_tan = tan;
    m_heading = std::atan2( tan.x, tan.z );
    m_faceOff = nearestTurn( 0.0f, -m_heading );   // facing the judges' table (+z)
    m_yaw = m_heading + m_faceOff;
    m_faceTarget = m_faceOff;
    m_cut = true;
    commentary().programme( fsMusic()[static_cast<size_t>( m_perf.timeline().m_music )].m_cue );
    commentary().between( false );
    // COLDGOLD_FIGLOG=1: the programme's elements on the clock (to aim screenshots at them).
    static const bool log = std::getenv( "COLDGOLD_FIGLOG" ) && std::getenv( "COLDGOLD_FIGLOG" )[0] == '1';
    if ( log )
    {
        const FsTimelineS &tl = m_perf.timeline();
        std::printf( "figskate: programme at clock %.2f, length %.1f\n", m_clock, tl.m_length );
        for ( size_t e = 0; e < tl.m_spans.size(); ++e )
            std::printf( "  %-8s start %.2f core %.2f end %.2f\n", elementCode( tl.m_elements[e] ).c_str(), m_clock + tl.m_spans[e].m_start,
                         m_clock + tl.m_spans[e].m_core, m_clock + tl.m_spans[e].m_end );
        std::fflush( stdout );
    }
}

void FigSkate::judgeNow( SportContextS &c )
{
    const int seg = std::min( m_seg, 1 );
    Rng       judges( m_seed * 13u + static_cast<unsigned>( m_turn ) * 101u + 9u );
    m_score = judgeProgram( m_perf, m_female, judges, m_results );
    m_judged = true;
    const int me = m_order[static_cast<size_t>( std::min( m_turn, static_cast<int>( m_order.size() ) - 1 ) )];
    FsSkaterS &s = m_field[static_cast<size_t>( me )];
    s.m_marks[seg] = m_score;
    s.m_score[seg] = m_score.m_total;
    float top = -1.0f;
    for ( size_t e = 0; e < m_results.size(); ++e )
    {
        const FsElemE k = m_perf.timeline().m_elements[e].m_kind;
        if ( ( k == FsElemE::JUMP || k == FsElemE::COMBO ) && !m_results[e].m_fall && m_results[e].m_base > top )
        {
            top = m_results[e].m_base;
            s.m_best = m_results[e].m_code;
        }
    }
    if ( m_demo ) return;
    // The records: the best short programme and the best free skating at this rink.
    const FsSegmentE kind = segment();
    if ( kind != FsSegmentE::SNACK )
    {
        RecordS &rec = c.m_settings.record( kind == FsSegmentE::SHORT ? "figskate_sp" : "figureskating", m_rink.m_key );
        m_newBest = m_score.m_total > rec.m_points;
        if ( m_newBest )
        {
            rec.m_points = m_score.m_total;
            c.m_settings.logRecord( std::string( kind == FsSegmentE::SHORT ? "figskate_sp:" : "figureskating:" ) + m_rink.m_key, m_score.m_total );
        }
    }
    c.m_settings.count( "figskate_programs" );
    c.m_settings.count( "figskate_falls", static_cast<float>( m_score.m_falls ) );
    // The achievements: a clean programme (every jump landed, no fall), a quadruple landed clean.
    bool clean = m_score.m_falls == 0, quad = false;
    for ( size_t e = 0; e < m_results.size(); ++e )
    {
        const FsElementS &el = m_perf.timeline().m_elements[e];
        if ( el.m_kind != FsElemE::JUMP && el.m_kind != FsElemE::COMBO ) continue;
        for ( int j = 0; j < ( el.m_kind == FsElemE::COMBO ? 2 : 1 ); ++j )
        {
            clean = clean && m_results[e].m_land[j] == FsLandE::CLEAN;
            quad = quad || ( m_results[e].m_turns[j] >= 4 && m_results[e].m_land[j] == FsLandE::CLEAN && m_results[e].m_under[j] == 0 );
        }
    }
    if ( clean && kind != FsSegmentE::SNACK ) unlockAchievement( c.m_settings, "FIGSKATE_CLEAN" );
    if ( quad ) unlockAchievement( c.m_settings, "FIGSKATE_QUAD" );
}

std::vector<int> FigSkate::standings( int seg ) const
{
    std::vector<int> out;
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i ) out.push_back( i );
    auto value = [&]( int i ) { return seg < 0 ? totalOf( i ) : m_field[static_cast<size_t>( i )].m_score[std::clamp( seg, 0, 1 )]; };
    std::stable_sort( out.begin(), out.end(), [&]( int a, int b ) { return value( a ) > value( b ); } );
    return out;
}

float FigSkate::totalOf( int i ) const
{
    const FsSkaterS &s = m_field[static_cast<size_t>( i )];
    float            t = 0.0f;
    bool             any = false;
    for ( int k = 0; k < 2; ++k )
        if ( s.m_score[k] >= 0.0f )
        {
            t += s.m_score[k];
            any = true;
        }
    return any ? t : -1.0f;
}

PodiumS FigSkate::podium() const
{
    PodiumS p;
    if ( !m_finished ) return p;
    const std::vector<int> order = standings( -1 );
    for ( int k = 0; k < 3 && k < static_cast<int>( order.size() ); ++k )
    {
        const FsSkaterS &s = m_field[static_cast<size_t>( order[static_cast<size_t>( k )] )];
        p.m_name[k] = s.m_name;
        p.m_nation[k] = s.m_nation;
        p.m_human[k] = s.m_human;
        p.m_count = k + 1;
    }
    return p;
}

int FigSkate::humanPlace( int human ) const
{
    if ( !m_finished ) return 0;
    const std::vector<int> order = standings( -1 );
    for ( size_t k = 0; k < order.size(); ++k )
        if ( m_field[static_cast<size_t>( order[k] )].m_human == human ) return static_cast<int>( k ) + 1;
    return 0;
}

std::string FigSkate::bestLine( const SettingsS &s ) const
{
    const RecordS sp = s.best( "figskate_sp", m_rink.m_key ), fs = s.best( "figureskating", m_rink.m_key );
    if ( sp.m_points <= 0.0f && fs.m_points <= 0.0f ) return "";
    std::string line;
    if ( sp.m_points > 0.0f ) line += std::string( L( "Kurzprogramm ", "Short " ) ) + number( sp.m_points, 2 );
    if ( fs.m_points > 0.0f ) line += std::string( line.empty() ? "" : "  \xC2\xB7  " ) + L( "K\xC3\xBCr ", "Free " ) + number( fs.m_points, 2 );
    return line;
}

// ---------------------------------------------------------------------------------------------------------------------
// The skater on the ice.

Vector3 FigSkate::pathAt( float s, Vector3 &tan, float &curve ) const
{
    const PathTableS &t = pathTable();
    float             w = std::fmod( s, t.m_len );
    if ( w < 0.0f ) w += t.m_len;
    const float  f = w * 10.0f;
    const size_t i = std::min( static_cast<size_t>( f ), t.m_u.size() - 2 );
    const float  u = lerpf( t.m_u[i], t.m_u[i + 1], f - static_cast<float>( i ) );
    const Vector2 p = { PathA * std::sin( u ), PathB * std::sin( 2.0f * u ) };
    const Vector2 d = { PathA * std::cos( u ), 2.0f * PathB * std::cos( 2.0f * u ) };
    const Vector2 dd = { -PathA * std::sin( u ), -4.0f * PathB * std::sin( 2.0f * u ) };
    const float   len = std::max( Vector2Length( d ), 1e-4f );
    tan = { d.x / len, 0.0f, d.y / len };
    // The curvature, + to the left of the way of travel (seen from above, x right and z down the screen: the cross
    // product's sign flips).
    curve = -( d.x * dd.y - d.y * dd.x ) / ( len * len * len );
    return { p.x, 0.0f, p.y };
}

void FigSkate::moveSkater( SportContextS &c, float dt )
{
    ( void )c;
    FsMomentS mo;
    mo.m_female = m_female;
    mo.m_speed = m_v;
    float       vWant = 0.0f, accel = 2.0f;
    bool        back = false, onPath = true, spin = false;
    float       turnRate = 8.5f;
    const float t = m_progT;
    m_y = 0.0f;
    if ( m_phase != PhaseE::SKATE )
    {
        // Before and after the programme: to the start, the bow, standing.
        switch ( m_phase )
        {
        case PhaseE::INTRO:
        {
            mo.m_move = m_phaseTime < 2.6f ? FsMoveE::GLIDE : FsMoveE::STAND;
            mo.m_stroke = m_stroke;
            vWant = m_phaseTime < 1.8f ? 4.0f : 0.0f;
            accel = 2.8f;
            onPath = false;
            // From the gate to the middle of the ice, slowing.
            Vector3     tan{};
            float       curve = 0.0f;
            const Vector3 start = pathAt( 0.0f, tan, curve );
            const Vector3 to = start - m_pos;
            const float   d = Vector3Length( to );
            if ( d > 0.05f )
            {
                const Vector3 dir = to / d;
                m_pos = m_pos + dir * std::min( d, std::max( m_v, 0.4f ) * dt );
                m_tan = dir;
            }
            if ( mo.m_move == FsMoveE::STAND ) m_faceTarget = nearestTurn( m_faceOff, -m_heading );
            break;
        }
        case PhaseE::BOW:
            mo.m_move = m_phaseTime < 1.2f ? FsMoveE::FINAL : m_phaseTime < 3.4f ? FsMoveE::BOW : FsMoveE::GLIDE;
            mo.m_t = std::max( 0.0f, m_phaseTime - 1.2f );
            if ( m_score.m_falls == 0 && m_phaseTime > 1.2f && m_phaseTime < 2.0f && !m_results.empty() )
            {
                mo.m_move = FsMoveE::CHEER;
                mo.m_t = m_phaseTime - 1.2f;
            }
            onPath = false;
            vWant = 0.0f;
            break;
        default:
            mo.m_move = FsMoveE::STAND;
            onPath = false;
            break;
        }
    }
    else
    {
        const FsTimelineS &tl = m_perf.timeline();
        const int          e = m_perf.element();
        const bool         beforeAll = tl.m_spans.empty() || t < tl.m_spans.front().m_start;
        const bool         afterAll = !tl.m_spans.empty() && t >= tl.m_spans.back().m_out;
        mo.m_move = FsMoveE::GLIDE;
        vWant = 5.4f;
        if ( beforeAll )
        {
            // The opening pose until the music's fourth beat, then off.
            mo.m_move = FsMoveE::STAND;
            vWant = 0.0f;
            m_v = 0.0f;
        }
        else if ( afterAll )
        {
            // Out of the last element into the closing pose: slowing to a stop on the final beat.
            float fin = tl.m_length - 2.6f;
            for ( const FsCueS &cue : tl.m_cues )
                if ( cue.m_kind == FsCueE::FINAL ) fin = cue.m_time;
            const float left = fin - t;
            vWant = left > 0.0f ? std::min( 4.0f, left * 1.6f ) : 0.0f;
            accel = 3.0f;
            if ( m_perf.finalAt() >= 0.0f || left < 0.15f )
            {
                // The stop into the closing pose throws up a little ice.
                if ( m_moment.m_move != FsMoveE::FINAL && m_v > 1.0f ) m_fx.shave( m_body.bladePoint( 0 ), m_tan, 0.25f + 0.1f * m_v );
                mo.m_move = FsMoveE::FINAL;
                vWant = 0.0f;
                m_v = std::max( 0.0f, m_v - 6.0f * dt );
                m_faceTarget = nearestTurn( m_faceOff, -m_heading );   // to the judges
                turnRate = 6.0f;
            }
        }
        else if ( e >= 0 )
        {
            const FsElementS &el = tl.m_elements[static_cast<size_t>( e )];
            const FsSpanS    &sp = tl.m_spans[static_cast<size_t>( e )];
            mo.m_flair = 0.5f + 0.5f * std::sin( static_cast<float>( e ) * 1.7f );
            switch ( el.m_kind )
            {
            case FsElemE::JUMP:
            case FsElemE::COMBO:
            {
                // The take-off's ring, as it stands now (moved by a take-off that came early or late).
                float t0 = sp.m_core;
                for ( const FsCueS &cue : tl.m_cues )
                    if ( cue.m_element == e && cue.m_kind == FsCueE::TAKEOFF && cue.m_sub == 0 ) t0 = cue.m_time;
                const bool mine = m_perf.jumpElement() == e;
                int        sub = -1;
                for ( int j = 0; j < 2; ++j )
                    if ( mine && m_perf.takeoffAt( j ) >= 0.0f ) sub = j;
                const FsJumpS &jump = el.m_jump[std::max( sub, 0 )];
                mo.m_jump = jump.m_kind;
                back = jump.m_kind != FsJumpE::AXEL && t > t0 - 2.3f;
                vWant = t > t0 - 1.2f ? 5.0f : 5.8f;
                // The touchdown: when the landing's ring closes, whenever the press comes (a late press is a landing
                // caught late: a wobble first, then perhaps the fall).
                float touch = m_perf.landAt( sub >= 0 ? sub : 0 );
                if ( sub >= 0 && touch < 0.0f )
                    for ( const FsCueS &cue : tl.m_cues )
                        if ( cue.m_element == e && cue.m_kind == FsCueE::LAND && cue.m_sub == sub ) touch = cue.m_time;
                if ( sub >= 0 && m_perf.result( e ).m_land[sub] == FsLandE::POPPED && m_perf.landAt( sub ) >= 0.0f ) touch = m_perf.landAt( sub );
                if ( sub >= 0 && t < touch )
                {
                    // In the air: from the take-off to the touchdown.
                    const float land = touch;
                    const float popped = m_perf.result( e ).m_land[sub] == FsLandE::POPPED;
                    const float t1 = m_perf.takeoffAt( sub ), span = std::max( ( land > t1 ? land : t1 + jumpAirTime( jump ) ) - t1, 0.2f );
                    const float u = clampf( ( t - t1 ) / span, 0.0f, 1.0f );
                    mo.m_move = FsMoveE::AIR;
                    mo.m_u = u;
                    mo.m_open = smooth01( ( u - 0.78f ) / 0.22f );
                    if ( m_airSub != sub || m_perf.jumpElement() != e )
                    {
                        m_airSub = sub;
                        m_airYaw = m_yaw;
                        // How far round it gets: the take-off's timing (a quarter short, under-rotated, a turn down).
                        float turns = static_cast<float>( jump.m_turns ) + ( jump.m_kind == FsJumpE::AXEL ? 0.5f : 0.0f );
                        if ( popped > 0.5f ) turns = jump.m_kind == FsJumpE::AXEL ? 1.5f : 1.0f;
                        for ( size_t i = 0; i < tl.m_cues.size(); ++i )
                        {
                            const FsCueS &cue = tl.m_cues[i];
                            if ( cue.m_element != e || cue.m_kind != FsCueE::TAKEOFF || cue.m_sub != sub ) continue;
                            const FsVerdictS &v = m_perf.verdict( static_cast<int>( i ) );
                            const float       d = std::fabs( v.m_err );
                            if ( v.m_verdict != CueVerdictE::PERFECT && v.m_verdict != CueVerdictE::GOOD && popped < 0.5f )
                                turns -= d <= 1.6f * cue.m_good ? 0.25f : d <= 2.4f * cue.m_good ? 0.4f : 0.7f;
                        }
                        m_airTurns = turns;
                        m_airSpan = span;
                        m_airFrom = t1;
                        // The pick or the edge throws up a little ice.
                        const int foot = toeJump( jump.m_kind ) ? ( jump.m_kind == FsJumpE::TOE ? 0 : 1 ) : ( jump.m_kind == FsJumpE::LOOP ? 1 : 0 );
                        m_fx.shave( toeJump( jump.m_kind ) ? m_body.toePoint( foot ) : m_body.bladePoint( foot ), m_tan * -1.0f, 0.35f );
                        c.m_audio.scrape( 0.4f, 0.0f );
                    }
                    // The rotation: quick in the middle of the flight, slowing into the landing.
                    const float rot = u - std::sin( 2.0f * Pi * u ) / ( 2.0f * Pi ) * 0.3f;
                    m_yaw = m_airYaw + 2.0f * Pi * m_airTurns * rot;
                    turnRate = 0.0f;
                    const float h = 0.5f * G * ( span * 0.5f ) * ( span * 0.5f );
                    m_y = 4.0f * h * u * ( 1.0f - u );
                    vWant = m_v;
                }
                else if ( sub >= 0 )
                {
                    // Down: the landing (a fall, a step-out ...), or a combination's second take-off coming.
                    const float   landT = touch;
                    const bool    known = m_perf.landAt( sub ) >= 0.0f;
                    FsLandE       how = m_perf.result( e ).m_done ? m_perf.result( e ).m_land[sub] : landFor( e, sub );
                    if ( !known && t - touch > 0.10f ) how = FsLandE::STEPOUT;   // down, the press not come yet: a wobble
                    if ( m_airSub == sub )
                    {
                        // Touchdown: the facing back onto the ice (a short rotation finishes on the blade), the
                        // shavings, the knock.
                        m_airSub = -1;
                        m_faceOff = m_faceTarget = m_yaw - m_heading;
                        m_fx.shave( m_body.bladePoint( 1 ), m_tan, 0.45f );
                        c.m_audio.thump( 0.45f );
                    }
                    // The landing's verdict: a fall (once), or a clean landing the crowd likes.
                    const int key = e * 2 + sub;
                    if ( known && m_landSeen != key )
                    {
                        m_landSeen = key;
                        if ( how == FsLandE::FALL )
                        {
                            m_fallAt = t;
                            m_fx.shave( m_body.bladePoint( 1 ), m_tan, 0.9f );
                            c.m_audio.thump( 0.8f );
                            commentary().react( ReactE::FALL );
                            if ( !m_demo ) haptic( HapticE::LANDING_HARD, 0.8f );
                        }
                        else
                        {
                            if ( !m_demo ) haptic( HapticE::LANDING_SOFT, 0.6f );
                            if ( how == FsLandE::CLEAN && m_hall ) m_hall->fans().react( m_pos, 0.5f );
                        }
                    }
                    back = true;
                    turnRate = 14.0f;
                    mo.m_move = FsMoveE::LAND;
                    mo.m_t = t - landT;
                    mo.m_land = how == FsLandE::POPPED ? FsLandE::CLEAN : how;
                    vWant = 4.4f;
                    // A combination: the second jump's approach is the first one's landing.
                    if ( el.m_kind == FsElemE::COMBO && sub == 0 && m_perf.result( e ).m_land[1] != FsLandE::POPPED && how != FsLandE::FALL )
                    {
                        float t1 = -1.0f;
                        for ( const FsCueS &cue : tl.m_cues )
                            if ( cue.m_element == e && cue.m_kind == FsCueE::TAKEOFF && cue.m_sub == 1 ) t1 = cue.m_time;
                        if ( t1 > 0.0f && t > t1 - 0.30f )
                        {
                            mo.m_move = FsMoveE::PREP;
                            mo.m_jump = el.m_jump[1].m_kind;
                            mo.m_u = clampf( ( t - ( t1 - 0.30f ) ) / 0.30f, 0.0f, 1.0f );
                            mo.m_load = m_load;
                        }
                    }
                    if ( mo.m_move == FsMoveE::LAND && mo.m_t > 1.6f ) back = mo.m_t < 2.0f;
                }
                else if ( t > t0 - 1.1f )
                {
                    // The take-off's last second: on the edge, loading the knee as the action is held.
                    mo.m_move = FsMoveE::PREP;
                    mo.m_u = clampf( ( t - ( t0 - 1.1f ) ) / 1.1f, 0.0f, 1.0f );
                    mo.m_load = m_load;
                    turnRate = 10.0f;
                }
                break;
            }
            case FsElemE::SPIN:
            {
                mo.m_spin = el.m_spin;
                if ( m_perf.spinning() )
                {
                    spin = true;
                    onPath = false;
                    if ( !m_spinWas ) m_spinAt = m_pos;
                    mo.m_move = FsMoveE::SPIN;
                    mo.m_rate = m_perf.spinRate();
                    mo.m_stage = m_perf.spinStage();
                    if ( mo.m_stage != m_stageWas )
                    {
                        m_stageWas = mo.m_stage;
                        m_stageAt = t;
                    }
                    mo.m_stageT = t - m_stageAt;
                    mo.m_in = clampf( ( t - m_perf.spinFrom() ) / 0.45f, 0.0f, 1.0f );
                    vWant = 0.0f;
                    m_v = std::max( 0.0f, m_v - 8.0f * dt );
                    m_yaw += 2.0f * Pi * m_perf.spinRate() * smooth01( mo.m_in * 1.3f ) * dt;
                    turnRate = 0.0f;
                    // The spin wanders off its centre when its rhythm goes.
                    const float wander = m_perf.travel();
                    m_spinAt = m_spinAt + Vector3{ std::cos( m_clock * 1.3f ), 0.0f, std::sin( m_clock * 1.1f ) } * ( wander * 0.35f * dt );
                    m_pos = m_spinAt;
                }
                else if ( m_perf.spinTo() >= 0.0f && t >= m_perf.spinTo() && m_perf.spinFrom() >= sp.m_start )
                {
                    // Out of the spin backwards on the right foot, the arms out, gathering speed.
                    if ( m_spinWas )
                    {
                        m_rejoin = 1.0f;
                        m_rejoinFrom = m_pos;
                        m_fx.shave( m_body.bladePoint( 1 ), m_tan, 0.3f );
                    }
                    back = t - m_perf.spinTo() < 1.6f;
                    turnRate = 12.0f;
                    mo.m_move = FsMoveE::LAND;
                    mo.m_t = t - m_perf.spinTo() + 0.3f;
                    vWant = 3.6f;
                }
                else
                {
                    // The approach: slowing on a forward edge into the spin's entry.
                    vWant = t > sp.m_core - 2.0f ? 2.4f : 4.6f;
                }
                break;
            }
            case FsElemE::STEPS:
            {
                vWant = 3.3f;
                if ( t >= sp.m_core - 0.3f && t <= sp.m_end + 0.6f && m_perf.lastStep() >= 0 && m_perf.lastStepAt() >= sp.m_start )
                {
                    mo.m_move = FsMoveE::STEP;
                    mo.m_side = m_perf.lastStep();
                    mo.m_t = t - m_perf.lastStepAt();
                    mo.m_accent = m_perf.lastStepAccent();
                    // Each step a turn: a three turn changes forward and backward, a twizzle goes all the way round.
                    if ( m_perf.lastStepAt() != m_stepAt )
                    {
                        m_stepAt = m_perf.lastStepAt();
                        m_faceTarget += ( mo.m_side == 0 ? 1.0f : -1.0f ) * ( mo.m_accent ? 2.0f * Pi : Pi );
                        m_fx.shave( m_body.bladePoint( mo.m_side ), m_tan * -1.0f, 0.15f );
                    }
                    turnRate = mo.m_accent ? 30.0f : 16.0f;
                }
                break;
            }
            case FsElemE::CHOREO:
            {
                vWant = 4.6f;
                // Which hold: the first a spiral, the second a spread eagle.
                int sub = 0;
                for ( const FsCueS &cue : tl.m_cues )
                    if ( cue.m_element == e && cue.m_kind == FsCueE::SPIRAL_IN && t >= cue.m_time - cue.m_open ) sub = cue.m_sub;
                if ( m_perf.spiral() )
                {
                    if ( !m_spiralWas ) m_spiralAt = t;
                    mo.m_move = FsMoveE::SPIRAL;
                    mo.m_side = sub;
                    mo.m_in = clampf( ( t - m_spiralAt ) / 0.5f, 0.0f, 1.0f );
                    vWant = sub == 0 ? 5.2f : 4.2f;
                    if ( sub == 1 ) m_faceTarget = nearestTurn( m_faceOff, ( m_curve >= 0.0f ? -0.5f : 0.5f ) * Pi );
                }
                else if ( m_perf.lastStep() >= 0 && m_perf.lastStepAt() >= sp.m_core && t - m_perf.lastStepAt() < 0.7f )
                {
                    mo.m_move = FsMoveE::STEP;
                    mo.m_side = m_perf.lastStep();
                    mo.m_t = t - m_perf.lastStepAt();
                    vWant = 3.6f;
                }
                m_spiralWas = m_perf.spiral();
                break;
            }
            }
        }
        // A fall takes over whatever was planned: down, sliding, up.
        if ( m_fallAt >= 0.0f && t - m_fallAt < 1.75f )
        {
            mo.m_move = FsMoveE::FALL;
            mo.m_t = t - m_fallAt;
            vWant = 0.0f;
            accel = 3.5f;
            turnRate = 2.0f;
        }
        m_spinWas = spin;
    }

    // The speed and the place on the path.
    m_v = approach( m_v, vWant, m_v < vWant ? accel : accel * 1.3f, dt );
    if ( onPath )
    {
        m_s += m_v * dt;
        Vector3     tan{};
        float       curve = 0.0f;
        Vector3     p = pathAt( m_s, tan, curve );
        if ( m_rejoin > 0.0f )
        {
            m_rejoin = std::max( 0.0f, m_rejoin - dt / 0.8f );
            p = Vector3Lerp( p, m_rejoinFrom, smooth01( m_rejoin ) );
        }
        m_pos = p;
        m_tan = tan;
        m_curve = curve;
    }
    else
        m_curve = 0.0f;
    // The way of travel as an unwrapped yaw; the facing follows its offset against it (backward: half a turn more),
    // or is set outright (in the air, in a spin).
    const float h = std::atan2( m_tan.x, m_tan.z );
    m_heading += wrapAngle( h - m_heading );
    if ( turnRate <= 0.0f )
        m_faceOff = m_faceTarget = m_yaw - m_heading;
    else
    {
        if ( mo.m_move == FsMoveE::GLIDE || mo.m_move == FsMoveE::PREP || mo.m_move == FsMoveE::LAND )
        {
            float want = nearestTurn( m_faceTarget, back ? Pi : 0.0f );
            // Between forward and backward: a three turn, into the curve (on a straight one to the left).
            if ( std::fabs( std::fabs( want - m_faceTarget ) - Pi ) < 0.05f ) want = m_faceTarget + ( m_curve >= 0.0f ? Pi : -Pi );
            m_faceTarget = want;
        }
        m_faceOff = approach( m_faceOff, m_faceTarget, turnRate, dt );
        m_yaw = m_heading + m_faceOff;
    }
    // Facing against the travel: the body's frame decides what is forward.
    const float rel = wrapAngle( m_yaw - m_heading );
    mo.m_back = clampf( ( std::fabs( rel ) - 0.5f * Pi ) / ( 0.25f * Pi ) * 0.5f + 0.5f, 0.0f, 1.0f );
    mo.m_curve = m_curve;
    mo.m_speed = m_v;
    // The strokes: a cycle every two metres or so at speed, slower when the skater is slow.
    if ( mo.m_move == FsMoveE::GLIDE ) m_stroke += dt * clampf( 0.25f + m_v * 0.11f, 0.2f, 0.85f );
    mo.m_stroke = m_stroke;
    // The lean into the curve: the speed's pull against gravity.
    const float leanWant = mo.m_move == FsMoveE::GLIDE || mo.m_move == FsMoveE::LAND || mo.m_move == FsMoveE::SPIRAL || mo.m_move == FsMoveE::PREP
                               ? clampf( std::atan( m_v * m_v * m_curve / G ), -0.38f, 0.38f )
                               : 0.0f;
    m_roll = approach( m_roll, leanWant, 1.4f, dt );
    m_moment = mo;
}

FsLandE FigSkate::landFor( int e, int sub ) const
{
    // Before the element is over, the landing's ring says how it came down (the performer decides it with the
    // element's end; this is what the body shows meanwhile).
    const FsTimelineS &tl = m_perf.timeline();
    for ( size_t i = 0; i < tl.m_cues.size(); ++i )
    {
        const FsCueS &cue = tl.m_cues[i];
        if ( cue.m_element != e || cue.m_kind != FsCueE::LAND || cue.m_sub != sub ) continue;
        if ( m_perf.result( e ).m_land[sub] == FsLandE::POPPED ) return FsLandE::POPPED;
        if ( !m_perf.judged( static_cast<int>( i ) ) ) return FsLandE::CLEAN;
        const FsVerdictS &v = m_perf.verdict( static_cast<int>( i ) );
        const float       d = std::fabs( v.m_err );
        switch ( v.m_verdict )
        {
        case CueVerdictE::PERFECT:
        case CueVerdictE::GOOD: return FsLandE::CLEAN;
        case CueVerdictE::EARLY: return d <= 1.7f * cue.m_good ? FsLandE::TWOFOOT : FsLandE::FALL;
        case CueVerdictE::LATE: return d <= 1.7f * cue.m_good ? FsLandE::STEPOUT : FsLandE::FALL;
        default: return FsLandE::FALL;
        }
    }
    return FsLandE::CLEAN;
}

FsMomentS FigSkate::moment() const
{
    return m_moment;
}

void FigSkate::poseAll( SportContextS &c )
{
    // The skater: on the ice or on the kiss and cry's bench.
    const Vector3 up0 = { 0.0f, 1.0f, 0.0f };
    if ( m_phase == PhaseE::KISS )
    {
        const Vector3 right = { m_kissFace.z, 0.0f, -m_kissFace.x };
        const float   yaw = std::atan2( m_kissFace.x, m_kissFace.z );
        const Vector3 at = m_kissAt - right * 0.35f;
        const Matrix  seat = MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( at.x, at.y, at.z ) );
        m_body.poseClip( c.m_figure, m_look, "Sitting_Idle_Loop", m_clock, seat, m_judged && m_phaseTime > 3.2f ? smooth01( ( m_phaseTime - 3.2f ) / 0.4f ) : 0.0f );
    }
    else
    {
        const Vector3 left = { m_tan.z, 0.0f, -m_tan.x };
        const Vector3 up = Vector3Normalize( up0 + left * std::tan( m_roll ) );
        const Vector3 face = { std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
        Vector3       z = face - up * Vector3DotProduct( face, up );
        z = Vector3Normalize( z );
        const Vector3 x = Vector3CrossProduct( up, z );
        Matrix        w = MatrixIdentity();
        w.m0 = x.x, w.m1 = x.y, w.m2 = x.z;
        w.m4 = up.x, w.m5 = up.y, w.m6 = up.z;
        w.m8 = z.x, w.m9 = z.y, w.m10 = z.z;
        w.m12 = m_pos.x, w.m13 = m_pos.y + m_y, w.m14 = m_pos.z;
        const FsPostureS post = postureOf( m_moment );
        const bool       quick = m_moment.m_move == FsMoveE::AIR || m_moment.m_move == FsMoveE::SPIN || m_moment.m_move == FsMoveE::LAND;
        const float      snap = m_moment.m_move == FsMoveE::AIR && m_moment.m_u < 0.15f ? 1.0f : 0.0f;
        const float      flare = m_moment.m_move == FsMoveE::SPIN ? clampf( ( m_perf.spinRate() - 1.0f ) / 2.6f, 0.0f, 1.0f ) * smooth01( m_moment.m_in )
                                 : m_moment.m_move == FsMoveE::AIR ? 0.55f
                                 : quick ? 0.1f : 0.0f;
        const Vector3 ahead = m_pos + m_tan * 6.0f + Vector3{ 0.0f, 1.2f, 0.0f };
        m_body.pose( c.m_figure, m_look, post, w, m_clock, snap, m_cut, ahead, flare );
    }
    // The coach beside the bench: sitting with the skater in the kiss and cry, else standing by the gate.
    if ( m_coach.m_body )
    {
        const Vector3 right = { m_kissFace.z, 0.0f, -m_kissFace.x };
        const float   yaw = std::atan2( m_kissFace.x, m_kissFace.z );
        if ( m_phase == PhaseE::KISS )
        {
            const Vector3 at = m_kissAt + right * 0.42f;
            m_coach.m_body->poseClip( c.m_figure, m_coach.m_look, "Sitting_Idle_Loop", m_clock * 0.9f + 3.0f,
                                      MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( at.x, at.y, at.z ) ), 0.0f );
        }
        else
        {
            // Standing by the boards at the gate, arms folded, watching.
            const Vector3 at = m_gateAt - m_kissFace * 0.9f + right * 1.4f;
            m_coach.m_body->poseClip( c.m_figure, m_coach.m_look, "Idle_FoldArms_Loop", m_clock + 1.0f,
                                      MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( at.x, 0.0f, at.z ) ), 0.0f );
        }
    }
    // The judges: their own slow loops (a few frames apart, they hardly move).
    for ( size_t i = 0; i < m_judges.size(); ++i )
    {
        PersonS &j = m_judges[i];
        if ( ( static_cast<int>( m_clock * 30.0f ) + static_cast<int>( i ) ) % 3 != 0 && !m_cut ) continue;
        j.m_body->poseClip( c.m_figure, j.m_look, "Sitting_Idle_Loop", m_clock * 0.6f + j.m_phase, j.m_world, 0.0f );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The frame.

void FigSkate::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_wordAge += dt;
    m_verdictAge += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    if ( in.m_camera && m_phase == PhaseE::SKATE ) m_view = ( m_view + 1 ) % 3;
    const bool action = in.m_jump.m_action;
    m_progT = -1.0f;
    switch ( m_phase )
    {
    case PhaseE::PICK:
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "pick" );
        if ( m_demo )
        {
            if ( m_phaseTime > 1.6f )
            {
                m_phase = PhaseE::INTRO;
                m_phaseTime = 0.0f;
            }
        }
        else
            pickInput( c, in );
        break;
    case PhaseE::INTRO:
        if ( m_phaseTime > 3.4f || ( !m_demo && action && m_phaseTime > 0.5f ) )
        {
            startProgram();
            tutorialEvent( c, "go" );
        }
        break;
    case PhaseE::SKATE:
    {
        // The music's clock: the programme keeps to the beat the player hears. Until the music plays (it is being
        // decoded) the programme waits in its opening pose, at most a second.
        const FsMusicS &mu = fsMusic()[static_cast<size_t>( m_perf.timeline().m_music )];
        const double    ms = soundtrack().musicSeconds( mu.m_cue );
        const bool      waiting = ms < 0.0 && m_musicT < 0.0f && m_phaseTime < 1.0f && !m_demo && soundtrack().ready();
        // The player's hands: the action held, the second button's press, left and right taps (the stick, the keys,
        // the triggers: each a press as it crosses half its travel).
        FsHandsS h;
        h.m_hold = in.m_hold;
        const float side = in.m_jump.m_balance;
        h.m_left = ( side < -0.55f && m_sideBefore >= -0.55f ) || ( in.m_triggerLeft > 0.5f && m_trigBefore[0] <= 0.5f );
        h.m_right = ( side > 0.55f && m_sideBefore <= 0.55f ) || ( in.m_triggerRight > 0.5f && m_trigBefore[1] <= 0.5f );
        h.m_second = in.m_alt && !m_altBefore;
        m_sideBefore = side;
        m_trigBefore[0] = in.m_triggerLeft;
        m_trigBefore[1] = in.m_triggerRight;
        m_altBefore = in.m_alt;
        if ( !waiting )
        {
            m_accum += dt;
            bool first = true;
            while ( m_accum >= Step )
            {
                FsHandsS step = h;
                if ( m_demo )
                    step = m_pilot.hands( m_perf, Step );
                else if ( !first )
                    step.m_left = step.m_right = step.m_second = false;
                m_perf.step( Step, step );
                m_accum -= Step;
                first = false;
            }
            if ( ms >= 0.0 )
            {
                // The music's place, in the programme's time (its loops counted by the programme's clock).
                const float ours = m_perf.time();
                float       want = std::floor( ours / mu.m_loop ) * mu.m_loop + static_cast<float>( ms );
                if ( want - ours > 0.5f * mu.m_loop ) want -= mu.m_loop;
                if ( ours - want > 0.5f * mu.m_loop ) want += mu.m_loop;
                const float err = want - ours;
                if ( m_musicT < 0.0f || std::fabs( err ) > 0.25f )
                    m_perf.nudge( std::fabs( err ) < 2.0f ? err : 0.0f );
                else
                    m_perf.nudge( err * std::min( 1.0f, dt * 3.0f ) );
                m_musicT = static_cast<float>( ms );
            }
        }
        m_progT = m_perf.time();
        // The load of a take-off: the knee bends while the action is held.
        m_load = approach( m_load, m_perf.held() ? clampf( m_perf.heldFor() / 0.35f, 0.0f, 1.0f ) : 0.0f, 6.0f, dt );
        // The rings' words and the elements' lines.
        const int last = m_perf.lastJudged();
        if ( last != m_lastSeen && last >= 0 )
        {
            m_lastSeen = last;
            const FsVerdictS &v = m_perf.verdict( last );
            const FsCueS     &cue = m_perf.timeline().m_cues[static_cast<size_t>( last )];
            m_verdict = v.m_verdict;
            m_verdictAge = 0.0f;
            if ( !m_demo )
            {
                if ( v.m_verdict == CueVerdictE::PERFECT ) haptic( HapticE::CUE_PERFECT );
                else if ( v.m_verdict == CueVerdictE::GOOD ) haptic( HapticE::CUE_GOOD );
                else haptic( HapticE::CUE_MISS );
            }
            if ( cue.m_kind == FsCueE::TAKEOFF && v.m_verdict != CueVerdictE::NONE ) tutorialEvent( c, "takeoff" );
            if ( cue.m_kind == FsCueE::LAND ) tutorialEvent( c, "landed" );
            if ( cue.m_kind == FsCueE::ENTRY ) tutorialEvent( c, "spin" );
            if ( cue.m_kind == FsCueE::BEAT ) tutorialEvent( c, "beat" );
            if ( cue.m_kind == FsCueE::EXIT ) tutorialEvent( c, "exit" );
            if ( cue.m_kind == FsCueE::FINAL ) tutorialEvent( c, "final" );
        }
        while ( m_shownResults < static_cast<int>( m_perf.results().size() ) && m_perf.result( m_shownResults ).m_done )
        {
            const FsResultS  &r = m_perf.result( m_shownResults );
            const FsElementS &el = m_perf.timeline().m_elements[static_cast<size_t>( m_shownResults )];
            // The element's line: its code as credited and how it went.
            std::string word = r.m_code;
            Color       col = goodColor();
            if ( r.m_fall )
            {
                word += L( "  Sturz", "  fall" );
                col = badColor();
            }
            else if ( r.m_missed || r.m_base <= 0.0f )
            {
                word += L( "  ausgelassen", "  left out" );
                col = badColor();
            }
            else if ( r.m_goe < -0.5f )
                col = warnColor();
            else if ( r.m_goe > 1.5f )
                word += L( "  sauber!", "  clean!" );
            if ( el.m_kind == FsElemE::SPIN && !r.m_missed ) word += std::string( "  " ) + std::to_string( static_cast<int>( r.m_revs ) ) + L( " Umdr.", " revs" );
            if ( el.m_kind == FsElemE::STEPS ) word += std::string( "  " ) + L( "Kombo ", "combo " ) + std::to_string( r.m_combo );
            m_word = word;
            m_wordColor = col;
            m_wordAge = 0.0f;
            if ( !r.m_fall && r.m_goe > 1.5f )
            {
                m_cheer = std::min( 1.0f, m_cheer + 0.35f );
                commentary().react( el.m_kind == FsElemE::SPIN || el.m_kind == FsElemE::STEPS ? ReactE::GOOD : ReactE::GREAT, 0.5f );
            }
            ++m_shownResults;
        }
        // Rings coming for the tutorial.
        for ( int i = m_perf.nextCue(); i < static_cast<int>( m_perf.timeline().m_cues.size() ); ++i )
        {
            const FsCueS &cue = m_perf.timeline().m_cues[static_cast<size_t>( i )];
            if ( cue.m_time - m_progT > 1.2f ) break;
            tutorialEvent( c, cue.m_kind == FsCueE::TAKEOFF ? "takeoff_cue" : cue.m_kind == FsCueE::LAND ? "land_cue" : cue.m_kind == FsCueE::ENTRY ? "spin_cue"
                              : cue.m_kind == FsCueE::BEAT ? "beat_cue" : cue.m_kind == FsCueE::CHANGE ? "change_cue" : cue.m_kind == FsCueE::EXIT ? "exit_cue" : "" );
        }
        if ( m_drill )
        {
            // The drill: each try's element judged by its grade of execution; the next try after its verdict.
            if ( !m_drillJudged && !m_book.m_summary && m_perf.result( 0 ).m_done )
            {
                const FsResultS &r = m_perf.result( 0 );
                DrillTryS        tr;
                tr.m_value = r.m_base > 0.0f ? r.m_goe : -5.0f;
                tr.m_quality = clampf( ( tr.m_value + 3.0f ) / 6.0f, 0.0f, 1.0f );
                tr.m_perfect = r.m_perfect == r.m_cues && !r.m_fall;
                tr.m_text = r.m_code + "  " + number( tr.m_value, 1, true ) + ( r.m_fall ? L( "  Sturz", "  fall" ) : "" );
                m_book.add( tr );
                m_drillJudged = true;
                if ( tr.m_perfect && !m_demo ) rumble( 0.0f, 0.4f, 0.12f );
            }
            if ( m_book.m_summary )
            {
                m_book.tick( dt );
                if ( ( action || ( m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
                {
                    m_book.restart();
                    toPick();
                }
            }
            else if ( m_drillJudged && m_book.tick( dt ) )
                toPick();
            break;
        }
        if ( m_perf.over() )
        {
            judgeNow( c );
            commentary().programme( "" );
            m_phase = PhaseE::BOW;
            m_phaseTime = 0.0f;
            const float fine = clampf( ( m_score.m_total / std::max( 1.0f, componentFactor( segment(), m_female ) * 30.0f + 40.0f ) - 0.4f ) / 0.6f, 0.0f, 1.0f );
            throwGifts( m_score.m_falls == 0 ? fine : fine * 0.4f );
            m_cheer = 0.6f + 0.4f * fine;
            if ( m_hall ) m_hall->fans().react( m_pos, 0.6f + 0.4f * fine );
        }
        break;
    }
    case PhaseE::BOW:
        if ( m_phaseTime > 4.2f || ( !m_demo && action && m_phaseTime > 1.0f ) )
        {
            m_phase = PhaseE::KISS;
            m_phaseTime = 0.0f;
            m_cut = true;
        }
        break;
    case PhaseE::KISS:
        if ( m_phaseTime > 2.8f && m_phaseTime - dt <= 2.8f )
        {
            // The marks come in.
            const int me = m_order[static_cast<size_t>( std::min( m_turn, static_cast<int>( m_order.size() ) - 1 ) )];
            int       place = 1, skated = 0;
            const int seg = std::min( m_seg, 1 );
            for ( const FsSkaterS &s : m_field )
                if ( s.m_score[seg] >= 0.0f )
                {
                    ++skated;
                    if ( s.m_score[seg] > m_field[static_cast<size_t>( me )].m_score[seg] ) ++place;
                }
            commentary().finish( m_score.m_total, UnitE::POINTS, place, skated, m_newBest ? BestE::SCORE : BestE::NONE );
            updateCube( c );
            c.m_audio.fanfare( place == 1 );
            tutorialEvent( c, "result" );
        }
        if ( m_demo ? m_phaseTime > 7.0f : ( action && m_phaseTime > 3.4f ) )
        {
            ++m_turn;
            m_cut = true;
            advance();
        }
        break;
    case PhaseE::STANDINGS:
        if ( m_demo ? m_phaseTime > 6.0f : ( action && m_phaseTime > 0.8f ) )
        {
            if ( m_seg + 1 < static_cast<int>( m_segments.size() ) )
            {
                ++m_seg;
                startSegment();
            }
            else if ( m_eventMode )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
            {
                if ( !m_demo && humanPlace( 0 ) == 1 ) unlockAchievement( c.m_settings, "FIGSKATE_WIN" );
                newEvent();
            }
        }
        break;
    }
    if ( m_finished && !m_demo && humanPlace( 0 ) == 1 && m_phase == PhaseE::STANDINGS && m_phaseTime <= dt ) unlockAchievement( c.m_settings, "FIGSKATE_WIN" );

    moveSkater( c, dt );
    poseAll( c );
    // The blades' tracings on the ice, the stops' shavings.
    if ( m_phase == PhaseE::SKATE || m_phase == PhaseE::INTRO )
        for ( int s = 0; s < 2; ++s )
        {
            const Vector3 b = m_body.bladePoint( s );
            m_fx.blade( s, { b.x, 0.004f, b.z }, b.y < 0.03f && m_y < 0.01f );
        }
    m_fx.update( dt );
    // The gifts fly and land.
    for ( GiftS &g : m_gifts )
    {
        if ( g.m_down ) continue;
        g.m_vel.y -= G * dt;
        g.m_pos = g.m_pos + g.m_vel * dt;
        g.m_spin += 6.0f * dt;
        if ( g.m_pos.y <= 0.05f )
        {
            g.m_pos.y = 0.05f;
            g.m_down = true;
        }
    }
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.2f, 0.0f, 0.1f }, dt );
    const float want = m_phase == PhaseE::SKATE ? 0.25f : m_phase == PhaseE::BOW ? 0.9f : 0.2f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, want > m_cheer ? 2.0f : 0.25f, dt );
    if ( m_hall ) m_hall->update( c.m_figure, m_cheer, m_cam.position, dt );
    c.m_audio.setSkis( m_phase == PhaseE::SKATE && m_y < 0.01f ? clampf( m_v / 7.0f, 0.0f, 1.0f ) * 0.35f : 0.0f, 1.0f );
    c.m_audio.setWind( 0.02f, 0.3f );
    c.m_audio.setCrowd( 0.25f, m_cheer );
    m_cut = false;
}

void FigSkate::updateCamera( float dt )
{
    const Vector3 hip = m_pos + Vector3{ 0.0f, 0.95f + m_y * 0.6f, 0.0f };
    Vector3       pos{}, at{};
    float         fov = 30.0f;
    bool          snap = m_cut;
    switch ( m_phase )
    {
    case PhaseE::PICK:
    {
        // The skater by the gate, the camera slowly round: the costume close.
        const float a = 0.6f + m_phaseTime * 0.18f;
        at = m_pos + Vector3{ 0.0f, 1.05f, 0.0f };
        pos = at + Vector3{ std::sin( a ) * 3.6f, 0.45f, std::cos( a ) * 3.6f };
        fov = 38.0f;
        // COLDGOLD_FIGCAM=judges: the panel at its table instead (to look at it).
        if ( const char *cam = std::getenv( "COLDGOLD_FIGCAM" ); cam && std::string( cam ) == "judges" )
        {
            pos = { -3.0f, 2.3f, 9.5f };
            at = { 0.0f, 1.3f, 16.0f };
            fov = 46.0f;
        }
        break;
    }
    case PhaseE::KISS:
    {
        // On the ice in front of the corner, over the boards, onto the bench.
        const Vector3 right = { m_kissFace.z, 0.0f, -m_kissFace.x };
        at = m_kissAt + Vector3{ 0.0f, 0.55f, 0.0f };
        pos = m_kissAt + m_kissFace * 4.4f + right * ( -0.7f + 0.2f * std::sin( m_phaseTime * 0.3f ) ) + Vector3{ 0.0f, 1.55f, 0.0f };
        fov = 38.0f;
    }
        break;
    case PhaseE::STANDINGS:
    {
        const float a = m_phaseTime * 0.05f;
        at = { 0.0f, 0.0f, 0.0f };
        pos = { std::sin( a ) * 34.0f, 16.0f, -std::cos( a ) * 30.0f };
        fov = 50.0f;
        break;
    }
    default:
    {
        if ( m_closeup && m_phase == PhaseE::SKATE )
        {
            // --closeup: round the skater at a few metres, for the animations.
            const float a = m_clock * 0.45f;
            at = hip + Vector3{ 0.0f, -0.05f, 0.0f };
            pos = at + Vector3{ std::sin( a ) * 3.4f, 0.25f, std::cos( a ) * 3.4f };
            fov = 42.0f;
            snap = true;
            break;
        }
        // The television camera on the near side, high in the stand; it pans and zooms with the skater (closer in
        // the spins, the jumps and the steps).
        const bool  close = m_moment.m_move == FsMoveE::SPIN || m_moment.m_move == FsMoveE::AIR || m_moment.m_move == FsMoveE::STEP ||
                           m_moment.m_move == FsMoveE::PREP || m_moment.m_move == FsMoveE::FINAL || m_phase == PhaseE::BOW;
        if ( m_phase == PhaseE::INTRO )
        {
            // The rink and its hall (or its lake) wide from high in a corner as the skater glides to the start.
            const float a = m_phaseTime * 0.04f;
            pos = { -27.0f + 3.0f * a, 10.5f, -19.0f };
            at = hip * 0.6f + Vector3{ 0.0f, 0.0f, 0.0f };
            fov = 52.0f;
        }
        else if ( m_view == 1 )
        {
            const Vector3 behind = Vector3Normalize( Vector3{ -m_tan.x + 0.6f * m_tan.z, 0.0f, -m_tan.z - 0.6f * m_tan.x } );
            pos = hip + behind * 6.0f + Vector3{ 0.0f, 1.2f, 0.0f };
            at = hip;
            fov = 40.0f;
        }
        else if ( m_view == 2 )
        {
            pos = { m_pos.x * 0.4f, 17.0f, -28.0f };
            at = hip;
            fov = 34.0f;
        }
        else
        {
            // (Over the near boards on its rail: clear of every hall's stands, banners and roof.)
            pos = { clampf( m_pos.x * 0.75f, -21.0f, 21.0f ), 7.2f, -14.2f };
            at = hip + m_tan * ( m_v * 0.12f );
            const float dist = Vector3Distance( pos, at );
            const float frame = close ? 4.6f : 7.6f;
            fov = 2.0f * std::atan( 0.5f * frame / std::max( dist, 1.0f ) ) * RadToDeg;
        }
        break;
    }
    }
    if ( snap )
    {
        m_camPos = pos;
        m_camTarget = at;
        m_fov = fov;
    }
    else
    {
        m_camPos = approach3( m_camPos, pos, 3.0f, dt );
        m_camTarget = approach3( m_camTarget, at, 6.0f, dt );
        m_fov = approach( m_fov, fov, 6.0f, dt );
    }
    m_cam.position = m_camPos;
    m_cam.target = m_camTarget;
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

}   // namespace coldgold
