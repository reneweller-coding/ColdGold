/**
 * @file Snowboard.cpp
 * @brief The snowboard disciplines' shared part: tricks, the turn in the air, the judges, the competition, the dress.
 * @author Rene Weller
 */
#include "Snowboard.h"

#include "Athletes.h"
#include "Broadcast.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace coldgold
{

const char *grabName( GrabE g )
{
    static const char *const names[GrabCount] = { "Melon", "Indy", "Stalefish", "Tail", "Nose", "Method" };
    return names[std::clamp( static_cast<int>( g ), 0, GrabCount - 1 )];
}

std::string trickName( const BoardTrickS &t, bool goofy, bool grab )
{
    std::string s;
    if ( t.m_family == BoardFamilyE::FLIP )
    {
        const int flips = std::max( t.m_degrees / 360, 1 );
        const char *base = t.m_dir > 0 ? "Backflip" : "Frontflip";
        s = flips == 1 ? base : flips == 2 ? std::string( "Double " ) + base : std::to_string( flips ) + "x " + base;
    }
    else if ( t.m_degrees <= 0 )
        s = L( "Gerader Sprung", "Straight air" );
    else
    {
        const bool front = t.m_dir * ( goofy ? -1 : 1 ) > 0;
        s = std::string( front ? "Frontside " : "Backside " ) + std::to_string( t.m_degrees );
        if ( t.m_family == BoardFamilyE::CORK ) s += " Cork";
    }
    if ( grab ) s += std::string( " " ) + grabName( t.m_grab );
    return s;
}

float trickDifficulty( const BoardTrickS &t )
{
    const float r = static_cast<float>( t.m_degrees ) / 360.0f;
    float       d;
    switch ( t.m_family )
    {
    case BoardFamilyE::FLIP: d = 16.0f + 14.0f * ( r - 1.0f ); break;
    case BoardFamilyE::CORK: d = ( 10.0f + 7.2f * r ) * 1.08f + 4.0f; break;
    default: d = t.m_degrees <= 0 ? 6.0f : 10.0f + 7.2f * r; break;
    }
    return clampf( d, 0.0f, 40.0f );
}

int trickDirection( const BoardTrickS &t )
{
    if ( t.m_family == BoardFamilyE::FLIP ) return t.m_dir > 0 ? 2 : 3;
    return t.m_dir > 0 ? 0 : 1;
}

float spinTopRate( BoardFamilyE family )
{
    return family == BoardFamilyE::SPIN ? 660.0f : family == BoardFamilyE::CORK ? 600.0f : 560.0f;
}

void spinStep( SpinS &s, bool held, float target, BoardFamilyE family, int difficulty, float dt )
{
    if ( held )
    {
        // The turn eases off over the last 260 degrees, to a floor that is higher the harder the level: the beginner's
        // board is almost still when the counter shows the wanted turn, the pro's still turns hard.
        const float floorFrac = difficulty <= 0 ? 0.28f : difficulty == 1 ? 0.40f : 0.62f;
        const float want = spinTopRate( family ) * clampf( ( target - s.m_rot ) / 260.0f, floorFrac, 1.0f );
        s.m_rate += ( want - s.m_rate ) * ( 1.0f - std::exp( -6.0f * dt ) );
    }
    else
        s.m_rate *= std::exp( -SpinReleaseDecay * dt );
    s.m_rot += s.m_rate * dt;
}

namespace
{

/**
 * @brief The four parts of a run's marks.
 * @param[in]  r      the run
 * @param[in]  reach  the height that earns the full amplitude (m)
 * @param[out] parts  difficulty (0 .. 40), execution (0 .. 30), amplitude (0 .. 20), style (0 .. 10)
 */
void runParts( const BoardRunS &r, float reach, float parts[4] )
{
    const float grabQ = clampf( r.m_grab / 0.7f, 0.0f, 1.0f ) * ( r.m_grabLate ? 0.6f : 1.0f );
    const float spinQ = 1.0f - clampf( r.m_spinErr / 50.0f, 0.0f, 1.0f );
    float       D = trickDifficulty( r.m_done ) + ( r.m_grab >= 0.45f ? 2.5f : 0.0f );
    float       E = 30.0f * ( 0.30f * r.m_land + 0.34f * spinQ + 0.22f * grabQ + 0.14f * r.m_pop );
    float       A = 20.0f * clampf( 0.35f + 0.65f * r.m_height / std::max( reach, 1.0f ), 0.0f, 1.0f );
    float       S = 10.0f * ( 0.45f * grabQ + 0.25f * r.m_pop + 0.30f * clampf( static_cast<float>( r.m_done.m_degrees ) *
                                                                            ( r.m_done.m_family == BoardFamilyE::FLIP ? 1.5f : 1.0f ) / 1080.0f,
                                                                        0.0f, 1.0f ) );
    if ( r.m_fall )
    {
        D *= 0.6f;
        E = 3.0f + 2.0f * spinQ;
        A *= 0.7f;
        S *= 0.4f;
    }
    parts[0] = clampf( D, 0.0f, 40.0f );
    parts[1] = clampf( E, 0.0f, 30.0f );
    parts[2] = clampf( A, 0.0f, 20.0f );
    parts[3] = clampf( S, 0.0f, 10.0f );
}

}   // namespace

BoardScoreS scoreJudges( const float parts[4], Rng &rng )
{
    BoardScoreS s;
    s.m_difficulty = parts[0];
    s.m_execution = parts[1];
    s.m_amplitude = parts[2];
    s.m_style = parts[3];
    const float sum = parts[0] + parts[1] + parts[2] + parts[3];
    for ( int j = 0; j < 5; ++j )
    {
        // Each judge weighs the execution a little differently and has his own eye for the day.
        const float v = sum + 1.7f * rng.normal() + ( j % 2 == 0 ? 0.12f : -0.12f ) * ( parts[1] - 20.0f );
        s.m_judge[j] = std::round( clampf( v, 0.0f, 100.0f ) * 10.0f ) / 10.0f;
    }
    s.m_high = static_cast<int>( std::max_element( s.m_judge, s.m_judge + 5 ) - s.m_judge );
    s.m_low = static_cast<int>( std::min_element( s.m_judge, s.m_judge + 5 ) - s.m_judge );
    if ( s.m_low == s.m_high ) s.m_low = ( s.m_high + 1 ) % 5;
    float mid = 0.0f;
    for ( int j = 0; j < 5; ++j )
        if ( j != s.m_high && j != s.m_low ) mid += s.m_judge[j];
    s.m_points = std::round( mid / 3.0f * 10.0f ) / 10.0f;
    return s;
}

BoardScoreS judgeRun( const BoardRunS &r, float reach, Rng &rng )
{
    float parts[4];
    runParts( r, reach, parts );
    BoardScoreS s = scoreJudges( parts, rng );
    if ( r.m_fall ) s.m_points = std::min( s.m_points, 35.0f );
    return s;
}

BoardScoreS judgePipe( const std::vector<BoardRunS> &hits, int want, float reach, Rng &rng )
{
    want = std::max( want, 1 );
    float                   diff = 0.0f, exec = 0.0f, amp = 0.0f;
    std::set<int>           tricks, grabs, dirs;
    for ( const BoardRunS &h : hits )
    {
        float p[4];
        runParts( h, reach, p );
        diff += p[0] / 40.0f;
        exec += h.m_fall ? 0.05f : p[1] / 30.0f;
        amp += p[2] / 20.0f;
        if ( !h.m_fall )
        {
            tricks.insert( h.m_done.m_degrees * 10 + trickDirection( h.m_done ) );
            grabs.insert( static_cast<int>( h.m_done.m_grab ) );
            dirs.insert( trickDirection( h.m_done ) );
        }
    }
    const float n = static_cast<float>( want );
    const float var = clampf( 0.55f * static_cast<float>( tricks.size() ) / n + 0.30f * std::min<float>( static_cast<float>( grabs.size() ), 3.0f ) / 3.0f +
                                  ( dirs.size() > 1 ? 0.15f : 0.0f ),
                              0.0f, 1.0f );
    const float parts[4] = { 40.0f * diff / n, 30.0f * exec / n, 20.0f * amp / n, 10.0f * var };
    return scoreJudges( parts, rng );
}

// ---------------------------------------------------------------------------------------------------------------------
// The air.

void BoardAir::begin( const BoardAirSetupS &s )
{
    *this = BoardAir();
    m_setup = s;
}

void BoardAir::step( float dt, const BoardCtrlS &c )
{
    if ( m_done ) return;
    const float    before = m_time;
    const CueWindowS w = cueWindow( m_setup.m_difficulty );
    bool           hold = c.m_hold;
    bool           grab = c.m_grab;
    bool           tap = c.m_tap;
    const float    T = m_setup.m_airTime;
    if ( m_setup.m_assistLand )
    {
        // The beginner's game lets go of the turn by itself when the counter shows the wanted turn, and lands the board.
        if ( predicted() >= target() - 2.0f ) hold = false;
        if ( !m_tapped && m_time >= T - 0.01f ) tap = true;
    }
    if ( m_setup.m_assistGrab ) grab = m_time > 0.30f * T && m_time < 0.72f * T;
    if ( !touched() )
    {
        m_hold = hold;
        spinStep( m_spin, hold && m_setup.m_trick.m_degrees > 0, target(), m_setup.m_trick.m_family, m_setup.m_difficulty, dt );
        if ( grab && m_time > 0.15f && left() > 0.25f ) m_grabHeld += dt;
        m_grabNow = grab;
        m_grabAmt = approach( m_grabAmt, grab ? 1.0f : 0.0f, 7.0f, dt );
    }
    m_time += dt;
    if ( before < T && m_time >= T )
    {
        // The touchdown: the turn stops where it is.
        m_rotAtTouch = m_spin.m_rot;
        m_grabAtTouch = grab;
        m_spin.m_rate = 0.0f;
    }
    if ( touched() )
    {
        m_grabAmt = approach( m_grabAmt, 0.0f, 8.0f, dt );
        m_verdictAge += dt;
    }
    // The landing's ring: a tap from the window's start to 0.3 s after the touchdown.
    if ( m_setup.m_tapLanding && tap && !m_tapped && left() < w.m_open && m_time <= T + 0.30f )
    {
        const CueVerdictE v = cueJudge( left(), w );
        m_verdict = v;
        m_verdictAge = 0.0f;
        m_tapped = true;
        m_landQ = v == CueVerdictE::PERFECT ? 1.0f : v == CueVerdictE::GOOD ? 0.8f : 0.45f;
        if ( m_setup.m_assistLand ) m_landQ = std::max( m_landQ, 0.9f );
    }
    if ( m_time > T + 0.30f )
    {
        if ( m_setup.m_tapLanding && !m_tapped )
        {
            m_verdict = CueVerdictE::LATE;
            m_verdictAge = 0.0f;
            m_landQ = 0.30f;
        }
        m_done = true;
    }
}

Matrix BoardAir::rotation() const
{
    // The turn about the body's centre: flat, leaning over (a cork: the lean is largest half way and nil at the ends) or a
    // somersault about the board's cross axis.
    const float r = ( m_time >= m_setup.m_airTime ? m_rotAtTouch : m_spin.m_rot ) * DegToRad * static_cast<float>( m_setup.m_trick.m_dir );
    switch ( m_setup.m_trick.m_family )
    {
    case BoardFamilyE::FLIP: return MatrixRotateZ( r );
    case BoardFamilyE::CORK:
    {
        const float p = clampf( std::fabs( r ) * RadToDeg / std::max( target(), 180.0f ), 0.0f, 1.0f );
        const float lean = 0.95f * std::sin( Pi * p );
        return MatrixMultiply( MatrixRotateY( r ), MatrixRotateX( lean * static_cast<float>( m_setup.m_trick.m_dir ) ) );
    }
    default: return MatrixRotateY( r );
    }
}

BoardRunS BoardAir::result() const
{
    BoardRunS r;
    r.m_called = m_setup.m_trick;
    r.m_done = m_setup.m_trick;
    const float rot = touched() ? m_rotAtTouch : m_spin.m_rot;
    // A flip lands on its feet only when it has come round (a multiple of 360); the spins at every half turn.
    const bool  flip = m_setup.m_trick.m_family == BoardFamilyE::FLIP;
    const int   step = flip ? 360 : 180;
    const int   made = static_cast<int>( std::floor( rot / static_cast<float>( step ) + 0.5f ) ) * step;
    r.m_done.m_degrees = std::max( made, 0 );
    if ( flip && made <= 0 ) r.m_done.m_family = BoardFamilyE::SPIN;
    if ( r.m_done.m_degrees == 0 ) r.m_done.m_family = BoardFamilyE::SPIN;
    r.m_spinErr = std::fabs( rot - static_cast<float>( made ) );
    r.m_height = m_setup.m_height;
    r.m_distance = m_setup.m_distance;
    r.m_airTime = m_setup.m_airTime;
    r.m_pop = m_setup.m_pop;
    r.m_land = m_setup.m_tapLanding ? m_landQ : 1.0f - 0.5f * clampf( r.m_spinErr / 40.0f, 0.0f, 1.0f );
    r.m_grab = m_grabHeld;
    r.m_grabLate = m_grabAtTouch;
    // A fall: the board lands crooked, or half crooked with a missed ring.
    r.m_fall = r.m_spinErr > ( flip ? 50.0f : 60.0f ) || ( m_setup.m_tapLanding && m_landQ < 0.31f && r.m_spinErr > 35.0f );
    r.m_landed = !r.m_fall;
    return r;
}

void BoardPilot::begin( const BoardHumanS &h, Rng &rng )
{
    m_h = h;
    m_pop = rng.range( -h.m_err, h.m_err );
    if ( h.m_anticipate ) m_pop = -std::fabs( m_pop );
    m_release = rng.range( -h.m_err, h.m_err );
    m_land = rng.range( -h.m_err, h.m_err );
    m_grabFrom = 0.26f + rng.range( -0.5f, 0.5f ) * h.m_err;
    m_popped = m_released = m_landed = false;
}

bool BoardPilot::popNow( float untilLip )
{
    if ( m_h.m_idle || m_popped || untilLip > -m_pop ) return false;
    m_popped = true;
    return true;
}

BoardCtrlS BoardPilot::air( const BoardAir &a )
{
    BoardCtrlS c;
    if ( m_h.m_idle ) return c;
    // The turn: held from the take-off, let go when the counter shows the wanted turn (a human a little early or late).
    if ( !m_released && a.predicted() - a.rate() * m_release >= a.target() && a.target() > 0.0f ) m_released = true;
    c.m_hold = !m_released && a.target() > 0.0f;
    const float T = a.setup().m_airTime;
    c.m_grab = m_h.m_grab && a.time() > m_grabFrom * T && a.time() < ( m_grabFrom + 0.42f ) * T;
    if ( !m_landed && a.time() >= T + m_land )
    {
        m_landed = true;
        c.m_tap = true;
    }
    return c;
}

// ---------------------------------------------------------------------------------------------------------------------
// The competition.

void BoardEvent::start( const std::vector<BoardRoundS> &rounds, int field, int humans, bool female, int difficulty, unsigned seed,
                        BoardComputerF computer )
{
    m_rounds = rounds;
    if ( m_rounds.size() > static_cast<size_t>( BoardMaxRounds ) ) m_rounds.resize( BoardMaxRounds );
    m_humans = std::clamp( humans, 1, 2 );
    m_computer = std::move( computer );
    m_rng = Rng( seed * 2654435761u + 29u );
    m_field.clear();
    for ( std::vector<int> &in : m_in ) in.clear();
    m_turns.clear();
    const int   others = std::clamp( field, m_humans + 1, 24 ) - m_humans;
    const float lo = difficulty <= 0 ? 0.55f : difficulty == 1 ? 0.68f : 0.80f;
    const float hi = difficulty <= 0 ? 0.86f : difficulty == 1 ? 0.98f : 1.04f;
    const std::vector<AthleteS> names = pickAthletes( female, others, seed * 31u + 7u );
    for ( int i = 0; i < others; ++i )
    {
        BoardAthleteS a;
        a.m_name = names[i % names.size()].m_name;
        a.m_nation = names[i % names.size()].m_nation;
        a.m_level = lerpf( lo, hi, static_cast<float>( i ) / std::max( others - 1, 1 ) ) + m_rng.range( -0.02f, 0.02f );
        m_field.push_back( a );
    }
    for ( int h = 0; h < m_humans; ++h )
    {
        BoardAthleteS a;
        a.m_name = Race::humanName( h, m_humans );
        a.m_human = h;
        m_field.push_back( a );
    }
    for ( BoardAthleteS &a : m_field )
        for ( int r = 0; r < BoardMaxRounds; ++r )
            for ( int k = 0; k < BoardMaxAttempts; ++k )
            {
                a.m_score[r][k] = -1.0f;
                a.m_dir[r][k] = -1;
            }
    for ( size_t i = 0; i < m_field.size(); ++i ) m_in[0].push_back( static_cast<int>( i ) );
    m_round = 0;
    m_attempt = 0;
    openRound();
}

std::string BoardEvent::roundName( int r ) const
{
    if ( r >= rounds() ) return L( "Ergebnis", "Result" );
    return L( spec( r ).m_nameDe, spec( r ).m_nameEn );
}

int BoardEvent::humanUp() const
{
    if ( finished() || m_turns.empty() ) return -1;
    return m_field[m_turns.front() / BoardMaxAttempts].m_human;
}

void BoardEvent::openRound()
{
    const int r = m_round;
    const int attempts = std::clamp( m_rounds[r].m_attempts, 1, BoardMaxAttempts );
    m_turns.clear();
    for ( int i : m_in[r] )
    {
        BoardAthleteS &a = m_field[i];
        a.m_last = r;
        if ( a.m_human >= 0 ) continue;
        for ( int k = 0; k < attempts; ++k )
            a.m_score[r][k] = m_computer ? m_computer( a, r, k, m_rng, a.m_what[r][k], a.m_dir[r][k] ) : 0.0f;
    }
    // The players in turn, run by run: player one, player two, player one again ...
    for ( int k = 0; k < attempts; ++k )
        for ( int h = 0; h < m_humans; ++h )
            for ( int i : m_in[r] )
                if ( m_field[i].m_human == h ) m_turns.push_back( i * BoardMaxAttempts + k );
    m_attempt = m_turns.empty() ? 0 : m_turns.front() % BoardMaxAttempts;
    if ( m_turns.empty() ) closeRound();
}

void BoardEvent::closeRound()
{
    const int r = m_round;
    if ( r + 1 < rounds() )
    {
        const std::vector<int> order = standings( r );
        const int              n = std::min( static_cast<int>( order.size() ), std::max( 1, m_rounds[r + 1].m_starters ) );
        m_in[r + 1].assign( order.begin(), order.begin() + n );
        ++m_round;
        openRound();
        return;
    }
    m_round = rounds();
    m_turns.clear();
}

void BoardEvent::humanScored( float score, const std::string &what, int dir )
{
    if ( m_turns.empty() || finished() ) return;
    const int      turn = m_turns.front();
    BoardAthleteS &a = m_field[turn / BoardMaxAttempts];
    a.m_score[m_round][turn % BoardMaxAttempts] = std::max( score, 0.0f );
    a.m_what[m_round][turn % BoardMaxAttempts] = what;
    a.m_dir[m_round][turn % BoardMaxAttempts] = dir;
    m_turns.erase( m_turns.begin() );
    if ( m_turns.empty() )
        closeRound();
    else
        m_attempt = m_turns.front() % BoardMaxAttempts;
}

float BoardEvent::counted( int i, int r, int k ) const
{
    if ( i < 0 || i >= static_cast<int>( m_field.size() ) || r < 0 || r >= BoardMaxRounds ) return -1.0f;
    const BoardAthleteS &a = m_field[i];
    const int            n = std::clamp( m_rounds[std::min( r, rounds() - 1 )].m_attempts, 1, BoardMaxAttempts );
    const int            want = m_rounds[std::min( r, rounds() - 1 )].m_counted;
    // The best single run.
    float best = -1.0f;
    for ( int x = 0; x < n; ++x ) best = std::max( best, a.m_score[r][x] );
    if ( want < 2 ) return k == 0 ? best : -1.0f;
    // With two counted: the pair of runs in different directions with the highest sum (one alone if there is no such pair).
    float sum = -1.0f, p0 = -1.0f, p1 = -1.0f;
    for ( int x = 0; x < n; ++x )
        for ( int y = x + 1; y < n; ++y )
            if ( a.m_score[r][x] >= 0.0f && a.m_score[r][y] >= 0.0f && a.m_dir[r][x] != a.m_dir[r][y] && a.m_score[r][x] + a.m_score[r][y] > sum )
            {
                sum = a.m_score[r][x] + a.m_score[r][y];
                p0 = std::max( a.m_score[r][x], a.m_score[r][y] );
                p1 = std::min( a.m_score[r][x], a.m_score[r][y] );
            }
    if ( sum < 0.0f ) return k == 0 ? best : -1.0f;
    return k == 0 ? p0 : p1;
}

float BoardEvent::total( int i, int r ) const
{
    const float a = counted( i, r, 0 );
    if ( a < 0.0f ) return -1.0f;
    return a + std::max( counted( i, r, 1 ), 0.0f );
}

int BoardEvent::directionTaken( int human ) const
{
    const int me = athleteOf( human );
    if ( me < 0 || finished() ) return -1;
    const BoardAthleteS &a = m_field[me];
    // The direction of the best run so far in this round (the other one earns the second counted score).
    int   dir = -1;
    float best = -1.0f;
    for ( int k = 0; k < BoardMaxAttempts; ++k )
        if ( a.m_score[m_round][k] > best )
        {
            best = a.m_score[m_round][k];
            dir = a.m_dir[m_round][k];
        }
    return dir;
}

std::vector<int> BoardEvent::standings( int r ) const
{
    if ( r < 0 || r >= rounds() ) return finalOrder();
    std::vector<int> idx = m_in[r];
    std::stable_sort( idx.begin(), idx.end(), [&]( int a, int b ) { return total( a, r ) > total( b, r ); } );
    return idx;
}

std::vector<int> BoardEvent::finalOrder() const
{
    std::vector<int> idx( m_field.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [&]( int a, int b )
                      {
                          const int ra = m_field[a].m_last, rb = m_field[b].m_last;
                          if ( ra != rb ) return ra > rb;
                          return total( a, ra ) > total( b, rb );
                      } );
    return idx;
}

int BoardEvent::athleteOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_human == human ) return static_cast<int>( i );
    return -1;
}

int BoardEvent::place( int human ) const
{
    const int me = athleteOf( human );
    if ( me < 0 ) return 0;
    const std::vector<int> order = finished() ? finalOrder() : standings( m_round );
    if ( !finished() && total( me, m_round ) < 0.0f )
    {
        if ( m_round == 0 || m_field[me].m_last < m_round ) return 0;
        const std::vector<int> before = standings( m_round - 1 );
        for ( size_t k = 0; k < before.size(); ++k )
            if ( before[k] == me ) return static_cast<int>( k ) + 1;
        return 0;
    }
    for ( size_t k = 0; k < order.size(); ++k )
        if ( order[k] == me ) return static_cast<int>( k ) + 1;
    return 0;
}

bool BoardEvent::out( int human ) const
{
    if ( finished() ) return true;
    const int me = athleteOf( human );
    return std::find( m_in[m_round].begin(), m_in[m_round].end(), me ) == m_in[m_round].end();
}

float BoardEvent::cutLine( int r ) const
{
    const int n = advancing( r );
    if ( n <= 0 ) return 0.0f;
    const std::vector<int> order = standings( r );
    if ( static_cast<int>( order.size() ) <= n ) return 0.0f;
    return std::max( total( order[n - 1], r ), 0.0f );
}

float BoardEvent::leader() const
{
    if ( finished() ) return 0.0f;
    const std::vector<int> order = standings( m_round );
    return order.empty() ? 0.0f : std::max( total( order[0], m_round ), 0.0f );
}

PodiumS BoardEvent::podium() const
{
    PodiumS p;
    if ( !finished() ) return p;
    for ( int i : finalOrder() )
    {
        if ( p.m_count >= 3 ) break;
        p.m_name[p.m_count] = m_field[i].m_name;
        p.m_nation[p.m_count] = m_field[i].m_nation;
        p.m_human[p.m_count] = m_field[i].m_human;
        ++p.m_count;
    }
    return p;
}

void BoardEvent::draw( const Ui &ui, Rectangle area, int r, const std::string &title ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color medal[3] = { { 236, 190, 60, 255 }, { 200, 206, 216, 255 }, { 205, 128, 64, 255 } };
    const TvReveal reveal( this, area );
    ui.panel( area, { 10, 18, 34, 225 } );
    ui.text( title, area.x + area.width * 0.5f, area.y + 12 * s, 30 * s, ink, AlignE::CENTER );
    const bool             result = r >= rounds();
    const std::vector<int> order = result ? finalOrder() : standings( r );
    const int              cut = result ? 0 : advancing( r );
    const size_t           maxRows = 12;
    std::vector<int>       rows;
    for ( size_t k = 0; k < order.size() && rows.size() < maxRows; ++k ) rows.push_back( static_cast<int>( k ) );
    int replace = static_cast<int>( rows.size() ) - 1;
    for ( int h = 0; h < m_humans; ++h )
        for ( size_t k = maxRows; k < order.size(); ++k )
            if ( m_field[order[k]].m_human == h && replace >= 0 )
            {
                rows[replace--] = static_cast<int>( k );
                std::sort( rows.begin(), rows.end() );
            }
    if ( rows.empty() ) return;
    const float top = area.y + 58 * s, step = std::min( 30 * s, ( area.height - 70 * s ) / static_cast<float>( rows.size() ) );
    const float x0 = area.x + 22 * s, x1 = area.x + area.width - 22 * s;
    for ( size_t row = 0; row < rows.size(); ++row )
    {
        const int             k = rows[row];
        const int             i = order[k];
        const BoardAthleteS  &a = m_field[i];
        const float           y = top + row * step;
        const bool            me = a.m_human >= 0;
        const int             round = result ? a.m_last : r;
        const float           points = total( i, round );
        if ( me ) ui.panel( { area.x + 8 * s, y - 3 * s, area.width - 16 * s, step }, { 255, 196, 40, 40 } );
        if ( result && k < 3 )
            DrawCircleV( { x0 + 10 * s, y + step * 0.42f }, 8 * s, medal[k] );
        else
            ui.text( std::to_string( k + 1 ), x0 + 10 * s, y, 20 * s, dim, AlignE::CENTER );
        ui.text( a.m_name, x0 + 32 * s, y, 20 * s, me ? accent : ink );
        ui.text( a.m_nation, x0 + area.width * 0.40f, y, 18 * s, dim );
        // The runs: the counted ones lit, the others dim.
        const float c0 = counted( i, round, 0 ), c1 = counted( i, round, 1 );
        float       rx = x0 + area.width * 0.50f;
        for ( int x = 0; x < BoardMaxAttempts; ++x )
        {
            const float v = a.m_score[round][x];
            if ( v < 0.0f ) continue;
            const bool on = ( std::fabs( v - c0 ) < 1e-3f ) || ( c1 >= 0.0f && std::fabs( v - c1 ) < 1e-3f );
            ui.text( number( v, 1 ), rx, y + 3 * s, 16 * s, on ? ink : Color{ 120, 128, 145, 255 } );
            rx += 50 * s;
        }
        ui.text( points >= 0.0f ? number( points, 1 ) : std::string( "\xE2\x80\x93" ), x1, y, 20 * s, me ? accent : ink, AlignE::RIGHT );
        if ( cut > 0 && k == cut - 1 && static_cast<int>( order.size() ) > cut )
            DrawRectangleRec( { area.x + 14 * s, y + step - 4 * s, area.width - 28 * s, 2 * s }, { 255, 196, 40, 160 } );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The computer athletes, the dress, the panel.

float computerBoardRun( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir, bool pipe )
{
    // The trick by the level (the final asks for more); a computer rider on his later runs goes for more and falls more.
    static const int spins[5] = { 540, 720, 900, 1080, 1260 };
    const int        tier = std::clamp( static_cast<int>( ( a.m_level - 0.60f ) / 0.09f ), 0, 4 );
    const int        deg = spins[std::clamp( tier + ( round > 0 ? 1 : 0 ) + ( attempt == 2 ? 1 : 0 ) - ( attempt == 0 ? 1 : 0 ), 0, 4 )];
    BoardTrickS      t;
    t.m_family = !pipe && rng.uniform() < 0.25f ? BoardFamilyE::CORK : BoardFamilyE::SPIN;
    t.m_dir = rng.uniform() < 0.5f ? 1 : -1;
    t.m_degrees = deg;
    t.m_grab = static_cast<GrabE>( rng.below( GrabCount ) );
    dir = trickDirection( t );
    if ( pipe )
        what = std::string( L( "Run \xC2\xB7 h\xC3\xB6" "chster Drall ", "run \xC2\xB7 top spin " ) ) + std::to_string( deg );
    else
        what = trickName( t, false, false );
    const float skill = ( a.m_level - 0.55f ) / 0.50f;
    float       pts = 54.0f + 36.0f * skill + ( attempt > 0 ? 1.5f : 0.0f ) + 4.2f * rng.normal();
    if ( rng.uniform() < 0.09f + 0.03f * round + ( attempt == 2 ? 0.04f : 0.0f ) ) pts = rng.range( 14.0f, 36.0f );
    return std::round( clampf( pts, 8.0f, 99.0f ) * 10.0f ) / 10.0f;
}

void dressBoarder( OutfitS &o, int human, bool female )
{
    // Loud, loose clothes: the first player in a bright orange jacket over dark trousers, the second in electric blue.
    if ( human == 0 )
    {
        o.m_suitA = { 240, 96, 30, 255 };
        o.m_suitB = { 250, 240, 220, 255 };
        o.m_suitC = { 40, 56, 76, 255 };
        o.m_helmet = { 30, 34, 44, 255 };
    }
    else
    {
        o.m_suitA = { 36, 120, 235, 255 };
        o.m_suitB = { 246, 246, 250, 255 };
        o.m_suitC = { 52, 52, 60, 255 };
        o.m_helmet = { 240, 240, 244, 255 };
    }
    o.m_skis = human == 0 ? Color{ 250, 190, 40, 255 } : Color{ 40, 200, 220, 255 };
    o.m_female = female;
    o.m_alpine = false;
    o.m_layout = 0;
}

void drawBoardJudges( const Ui &ui, Rectangle area, const BoardScoreS &score, const std::string &what, bool newBest )
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    ui.panel( area, { 10, 18, 34, 225 } );
    const float cx = area.x + area.width * 0.5f;
    float       y = area.y + 14 * s;
    ui.text( what, cx, y, 24 * s, ink, AlignE::CENTER );
    y += 34 * s;
    ui.text( number( score.m_points, 1 ), cx, y, 62 * s, newBest ? accent : ink, AlignE::CENTER );
    y += 72 * s;
    if ( newBest )
    {
        ui.text( L( "NEUER REKORD!", "NEW RECORD!" ), cx, y - 8 * s, 20 * s, accent, AlignE::CENTER );
        y += 18 * s;
    }
    for ( int j = 0; j < 5; ++j )
    {
        const bool  struck = j == score.m_high || j == score.m_low;
        const Color col = struck ? Color{ 120, 128, 145, 255 } : ink;
        ui.text( std::string( L( "Richter ", "Judge " ) ) + std::to_string( j + 1 ), area.x + 40 * s, y, 20 * s, dim );
        ui.text( number( score.m_judge[j], 1 ), area.x + area.width - 40 * s, y, 22 * s, col, AlignE::RIGHT );
        if ( struck ) DrawRectangleRec( { area.x + 40 * s, y + 12 * s, area.width - 80 * s, 2 * s }, { 120, 128, 145, 255 } );
        y += 27 * s;
    }
    y += 6 * s;
    ui.text( std::string( L( "Schwierigkeit ", "Difficulty " ) ) + number( score.m_difficulty, 1 ) + "/40   " + L( "Ausf\xC3\xBChrung ", "Execution " ) +
                 number( score.m_execution, 1 ) + "/30",
             cx, y, 18 * s, dim, AlignE::CENTER );
    y += 24 * s;
    ui.text( std::string( L( "H\xC3\xB6he ", "Amplitude " ) ) + number( score.m_amplitude, 1 ) + "/20   " + L( "Stil ", "Style " ) + number( score.m_style, 1 ) + "/10",
             cx, y, 18 * s, dim, AlignE::CENTER );
}

}   // namespace coldgold
