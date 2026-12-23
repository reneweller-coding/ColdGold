/**
 * @file Bob.cpp
 * @brief The bobsleigh: channel, scenery, sled physics, camera, sound, HUD.
 * @author Rene Weller
 */
#include "Bob.h"

#include "Gear.h"

#include "Boards.h"
#include "Broadcast.h"
#include "Commentary.h"
#include "GhostShare.h"

#include "AlpineVenue.h"
#include "Downhill.h"
#include "Puff.h"
#include "Lang.h"
#include "ResultBoard.h"
#include "Steam.h"
#include "Physics.h"
#include "Props.h"
#include "Rumble.h"
#include "SuitDecal.h"

#include <rlgl.h>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 240.0f;   ///< physics step (s)
constexpr float SledDrag = 0.0004f;     ///< air drag per (m/s)^2 (Cd A 0.29 m^2, 390 kg with the crew)
constexpr float SkeletonDrag = 0.00058f;   ///< ... the skeleton (Cd A 0.11 m^2, 115 kg with the athlete)
constexpr float LugeDrag = 0.00043f;       ///< ... the luge, feet first and flat (Cd A 0.09 m^2, 112 kg with the athlete)
constexpr float IceFriction = 0.005f;   ///< runners on ice
constexpr float PushLength = 50.0f;     ///< the crew pushes this far (m)
constexpr float SkidLoss = 0.5f;       ///< deceleration of a sled that is not held on its line, at 1 g of load (m/s^2)

}   // namespace

Bob::Bob( SportContextS &c, bool skeleton, bool luge )
{
    // The places after the tracks are the same tracks in the format (the monobob, the doubles luge).
    const int tracks = static_cast<int>( bobTracks().size() );
    m_index = std::clamp( std::max( c.m_settings.m_track, 0 ) % tracks, 0, tracks - 1 );
    m_spec = bobTracks()[m_index];
    m_skeleton = skeleton || luge;
    m_luge = luge;
    m_drag = luge ? LugeDrag : skeleton ? SkeletonDrag : SledDrag;
    m_pushMax = luge ? 10.0f : skeleton ? 11.0f : 12.5f;
    m_pushLength = luge ? 22.0f : PushLength;
    // The track's resort: its light, its air (the new tracks: thinner at height), its panorama and village.
    m_resort = alpineResort( m_spec.m_resort );
    if ( m_resort && m_spec.m_thin ) m_drag *= airDensity( m_resort->m_altitude );
    m_light = m_resort ? resortLight( *m_resort, weatherOf( c, m_spec.m_light ) ) : lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_spec.m_light == 0 && !m_resort ) m_light.m_sunDir = { 0.3f, 0.65f, 0.6f };
    m_assist = assist( c, AssistE::BALANCE );
    m_stick = c.m_settings.m_sledSteer == 0;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    // The crew: the pilot (the player's body) runs beside the sled at the push bar and hops in first, at 33 m; the
    // brakeman pushes at the tail a few strides longer, his steps a quarter stride after the pilot's, and jumps in at
    // 46 m, just before the push stretch ends.
    m_crew[0].m_body = c.m_settings.m_female ? 1 : 0;
    m_crew[0].m_boardAt = 33.0f;
    m_crew[1].m_body = 0;
    m_crew[1].m_boardAt = 46.0f;
    m_crew[1].m_offset = 0.25f;
    // Skeleton: the athlete sprints beside the sled, the right hand on its handle, and dives on at 30 m.
    if ( m_skeleton ) m_crew[0].m_boardAt = 30.0f;
    // Luge: seated on the sled from the start, paddling; lying back after the last stroke.
    if ( m_luge ) m_crew[0].m_boardAt = 16.0f;
    setFormat( ( !skeleton || luge ) && c.m_settings.m_track >= tracks );
    m_graphics = c.m_settings.m_graphics;
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_event = c.m_event;
    m_oneRun = c.m_event && c.m_quick == 2;
    m_drill = c.m_drill;
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_ghostOn = c.m_settings.m_ghost;
    m_design = c.m_settings.m_design;
    buildChannel();
    buildMeshes();
    reset();
    // Until a player has a best run, the computer's run comes along as the ghost.
    Ghost         computer;
    const BobRunS ref = simulate( m_index, &computer, m_skeleton && !m_luge, m_luge, m_mono || m_doubles );
    m_reference = ref.m_time;
    m_pushReference = ref.m_start;
    m_ghostMine = m_best.load( kind(), m_spec.key() );
    m_ownBest = m_ghostMine ? m_best.time() : 0.0f;
    if ( !m_ghostMine ) m_best = computer;
    ghostChosen( kind(), m_spec.key(), m_best, m_ghostFrom );   // a shared ghost chosen for this track takes its place
    newRace();
    if ( !m_drill ) commentary().raceStart( m_race, m_human );
}

void Bob::newRace()
{
    m_race.start( m_oneRun ? 1 : 2, m_reference, m_difficulty, m_players, m_female, static_cast<unsigned>( m_rng.next() ) );
    if ( m_doubles ) m_race.pairNames( m_female );   // the sleds of two
    m_human = 0;
    m_runIndex = 0;
    m_newBest = false;
    dress( 0 );
}

void Bob::dress( int human )
{
    // Player one's crew in red, player two's in blue.
    m_suit = human == 0 ? Color{ 196, 24, 36, 255 } : Color{ 30, 90, 210, 255 };
    m_helmet = { 240, 240, 244, 255 };
    if ( human == 0 && m_design > 0 )
    {
        // The look chosen; the helmet set off from the suit (a helmet in the suit's colour melts into it).
        const DesignS &d = design( m_design );
        m_suit = d.m_suitA;
        const bool same = std::abs( d.m_helmet.r - d.m_suitA.r ) + std::abs( d.m_helmet.g - d.m_suitA.g ) +
                              std::abs( d.m_helmet.b - d.m_suitA.b ) < 60;
        m_helmet = same ? d.m_suitB : d.m_helmet;
    }
    m_crew[0].m_body = m_female ? 1 : 0;
    m_crew[1].m_body = m_female ? 1 : 0;
}

Bob::Bob( int track, bool skeleton, bool luge )
{
    m_index = std::clamp( track, 0, static_cast<int>( bobTracks().size() ) - 1 );
    m_spec = bobTracks()[m_index];
    m_skeleton = skeleton || luge;
    m_luge = luge;
    m_drag = luge ? LugeDrag : skeleton ? SkeletonDrag : SledDrag;
    m_pushMax = luge ? 10.0f : skeleton ? 11.0f : 12.5f;
    m_pushLength = luge ? 22.0f : PushLength;
    m_resort = alpineResort( m_spec.m_resort );
    if ( m_resort && m_spec.m_thin ) m_drag *= airDensity( m_resort->m_altitude );
    buildChannel();
    reset();
}

void Bob::setFormat( bool on )
{
    // The monobob: one athlete pushes a sled of 162 kg alone (the push gains less, the lighter sled carries less against
    // the air). The doubles luge: two athletes pull off and paddle together and lie one on the other (more weight, the
    // same front: a little faster once going); both board at the luge's mark.
    const bool was = m_mono;
    m_mono = on && !m_skeleton;
    m_doubles = on && m_luge;
    if ( m_mono != was && m_sled.vertexCount && !m_luge && !m_skeleton ) buildBobSled();   // the shell's seats
    if ( m_mono )
    {
        m_drag *= 1.22f;
        m_pushMax = 11.4f;
    }
    if ( m_doubles )
    {
        m_drag *= 0.90f;
        m_pushMax = 10.4f;
        m_crew[1].m_boardAt = m_crew[0].m_boardAt;
    }
}

BobRunS Bob::simulate( int track, Ghost *ghost, bool skeleton, bool luge, bool format )
{
    Bob     b( track, skeleton, luge );
    b.setFormat( format );
    BobRunS r;
    r.m_length = b.m_finish;
    r.m_closest = 1e9f;
    for ( size_t i = 0; i < b.m_channel.size(); i += 2 )
        for ( size_t j = i + 80; j < b.m_channel.size(); j += 2 )
            r.m_closest = std::min( r.m_closest, std::hypot( b.m_channel[i].m_pos.x - b.m_channel[j].m_pos.x,
                                                             b.m_channel[i].m_pos.z - b.m_channel[j].m_pos.z ) );
    // The push as the demo crew does it (a press every 0.18 s), then the run at the physics step.
    const float dt = 1.0f / 60.0f;
    b.m_run = RunE::PUSH;
    b.m_v = 2.0f;
    for ( float t = 0.0f; b.m_run == RunE::PUSH && t < 30.0f; t += dt )
    {
        b.push( b.m_sincePush >= b.pushBeat(), dt );
        if ( ghost ) ghost->record( { b.m_time, b.m_s, b.sledMatrix(), b.m_phi, 0.0f } );
    }
    r.m_start = b.m_startTime;
    b.m_line = 1.0f;   // the computer pilot holds the line perfectly
    while ( b.m_run == RunE::RIDE && b.m_time < 300.0f )
    {
        b.step( 0.0f );
        b.m_time += Step;
        r.m_topSpeed = std::max( r.m_topSpeed, b.m_v );
        r.m_maxG = std::max( r.m_maxG, b.m_g );
        if ( ghost ) ghost->record( { b.m_time, b.m_s, b.sledMatrix(), b.m_phi, 0.0f } );
        if ( b.m_s >= b.m_finish ) break;
    }
    if ( ghost ) ghost->finish( b.m_time );
    r.m_finished = b.m_run == RunE::RIDE && b.m_s >= b.m_finish;
    r.m_crashed = b.m_run == RunE::CRASHED;
    r.m_crashAt = r.m_crashed ? b.m_s : 0.0f;
    r.m_time = b.m_time;
    return r;
}

void Bob::updateReplay( float dt )
{
    m_replayT += dt * 0.4f * m_director.pace( m_replayT );
    if ( m_replayT >= m_replayEnd || !m_tape.at( m_replayT, m_replayFrame ) )
    {
        m_replay = false;
        return;
    }
    // The sled's speed on the tape (the crew's ride shows it).
    if ( dt > 0.0f )
        m_replayV = approach( m_replayV, ( m_replayFrame.m_progress - m_replayS ) / ( dt * 0.4f ), 8.0f, dt );
    m_replayS = m_replayFrame.m_progress;
    // Television cameras every 80 m: in a curve at its inside lip, looking at the sled high on the outer wall; on a
    // straight above the middle of the channel like a bridge, the sled coming towards it.
    const float    s = m_replayFrame.m_progress;
    const int      k = static_cast<int>( std::ceil( ( s + 12.0f ) / 80.0f ) );
    const float    cs = std::min( k * 80.0f, m_finish - 60.0f );
    const ChannelS ch = at( cs );
    Vector3        eye = ch.m_pos + Vector3{ 0.0f, 7.0f, 0.0f };
    if ( std::fabs( ch.m_curve ) > 0.004f )
        eye = ch.m_pos + ch.m_left * ( ( ch.m_curve > 0.0f ? 1.0f : -1.0f ) * ( ch.m_radius + 1.5f ) ) + Vector3{ 0.0f, 3.0f, 0.0f };
    const Vector3 sled = { m_replayFrame.m_m.m12, m_replayFrame.m_m.m13, m_replayFrame.m_m.m14 };
    m_replayCam.position = eye;
    m_replayCam.target = sled + Vector3{ 0.0f, 0.5f, 0.0f };
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy = clampf( 2.0f * std::atan( 2.6f / Vector3Distance( eye, sled ) ) * RadToDeg, 7.0f, 60.0f );
    m_replayCam.projection = CAMERA_PERSPECTIVE;
    // The drone and the cable camera instead (the camera button changes between them; ReplayCam.h): above the
    // channel's floor, wherever the sled rides up the wall.
    if ( dt > 0.0f && Vector3Distance( sled, m_replayAt ) > 0.02f ) m_replayHead = sled - m_replayAt;
    m_replayAt = sled;
    const float floorY = at( s ).m_pos.y;
    const auto  ground = [floorY]( float, float ) { return floorY + 0.5f; };
    if ( m_director.kind() == ReplayCamE::DRONE )
        m_replayCam = m_director.drone( sled + Vector3{ 0.0f, 0.5f, 0.0f }, m_replayHead, ground, dt );
    else if ( m_director.kind() == ReplayCamE::CABLE )
        m_replayCam = m_director.cable( sled + Vector3{ 0.0f, 0.5f, 0.0f }, m_replayHead, ground, dt );
}

float Bob::pushJudge()
{
    // One shove a stride, on the ring's beat (the beat after the last push, quicker as the sled gets faster): on the beat
    // it is full, within the good window nearly, too early it is wasted, late it is weaker.
    const CueWindowS w = cueWindow( m_difficulty );
    const float      until = pushBeat() - m_sincePush;
    m_verdict = cueJudge( until, w );
    m_verdictAge = 0.0f;
    ++m_pushes;
    switch ( m_verdict )
    {
    case CueVerdictE::PERFECT: return 1.0f;
    case CueVerdictE::GOOD:
        return 1.0f - 0.45f * clampf( ( std::fabs( until ) - w.m_perfect ) / std::max( w.m_good - w.m_perfect, 0.01f ), 0.0f, 1.0f );
    case CueVerdictE::EARLY: ++m_offBeat; return 0.2f;
    default: ++m_offBeat; return clampf( 0.5f - ( -until - w.m_good ) / 0.6f, 0.25f, 0.5f );
    }
}

float Bob::tapQuality( float until, const CueWindowS &w ) const
{
    // The nearer the beat the calmer the line: dead on it (a few hundredths of a second) it is held perfectly, at the edge of
    // the good window about a third of the way down to nothing; outside the window the tap was wasted (the pilot's own
    // line, as with no tap).
    const float d = std::fabs( until );
    if ( d > w.m_good ) return baseLine();
    return std::max( baseLine(), 1.0f - 0.65f * std::max( 0.0f, d - 0.02f ) / w.m_good );
}

void Bob::rideCues( bool tap, float dt )
{
    m_verdictAge += dt;
    const CueWindowS w = cueWindow( m_difficulty );
    const float      v = std::max( m_v, 8.0f );
    const int        n = static_cast<int>( m_cues.size() );
    // A cue whose moment has gone by with no tap: the pilot holds the line alone, as well as he can.
    while ( m_cueNext < n && m_s > m_cues[m_cueNext].m_at + v * w.m_good )
    {
        m_cueQ[m_cueNext] = baseLine();
        m_verdict = CueVerdictE::LATE;
        m_verdictAge = 0.0f;
        ++m_cueNext;
    }
    m_cueUntil = 9.0f;
    if ( m_cueNext < n )
    {
        m_cueUntil = ( m_cues[m_cueNext].m_at - m_s ) / v;
        if ( tap && m_cueUntil <= w.m_open )
        {
            m_verdict = cueJudge( m_cueUntil, w );
            m_verdictAge = 0.0f;
            m_cueQ[m_cueNext] = tapQuality( m_cueUntil, w );
            ++m_tapCount;
            if ( m_verdict == CueVerdictE::PERFECT || m_verdict == CueVerdictE::GOOD ) ++m_tapGood;
            ++m_cueNext;
            m_cueUntil = m_cueNext < n ? ( m_cues[m_cueNext].m_at - m_s ) / v : 9.0f;
        }
    }
    // How well the line is held now: over a curve's stretch what its tap earned (or the pilot's own base), between the
    // curves a calm straight's.
    float want = 1.0f;
    for ( int i = 0; i < n; ++i )
        if ( m_s >= m_cues[i].m_at && m_s <= m_cues[i].m_to && m_cueQ[i] >= 0.0f ) want = m_cueQ[i];
    m_line = approach( m_line, want, 10.0f, dt );
}

void Bob::push( bool press, float dt )
{
    m_time += dt;
    m_sincePush += dt;
    if ( press )
    {
        const float q = pushJudge();
        m_v = std::min( m_pushMax, m_v + q * std::max( 0.3f, 2.9f - 0.2f * m_v ) * ( m_luge ? 0.8f : m_skeleton ? 0.92f : 1.0f ) *
                                        ( m_mono ? 0.86f : m_doubles ? 1.05f : 1.0f ) );
        m_sincePush = 0.0f;
    }
    m_v = std::max( 0.0f, m_v + ( Gravity * 0.15f * 0.6f - 0.3f ) * dt );
    m_s += m_v * dt;
    if ( m_s >= m_pushLength )
    {
        m_run = RunE::RIDE;
        m_startTime = m_time;
    }
}

std::string Bob::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    switch ( m_run )
    {
    case RunE::READY:
        return m_luge ? act + L( ": abziehen \xE2\x80\x93 dann im Takt paddeln", ": pull off \xE2\x80\x93 then paddle in the rhythm" )
                      : act + L( ": los \xE2\x80\x93 dann im Laufschritt-Takt weiter dr\xC3\xBC" "cken", ": go \xE2\x80\x93 then keep pressing in the running rhythm" );
    case RunE::PUSH:
        return L( "Nicht h\xC3\xA4mmern: ", "Don't mash: " ) + act + L( " erst, wenn sich der Ring schlie\xC3\x9Ft", " only as the ring closes" );
    case RunE::RIDE:
        if ( m_stick )
        {
            // High on a wall: steer it down (the stick moves the sled up the left wall when pushed right). Only when it
            // climbs on near the lip: riding high in a curve is how a sled goes round it.
            const ChannelS ch = at( m_s );
            const float    top = m_phi > 0.0f ? ch.m_topLeft : ch.m_topRight;
            const float    climb = m_phi > 0.0f ? m_phiRate : -m_phiRate;
            if ( std::fabs( m_phi ) > 0.88f * top && climb > 0.25f && top > 0.6f )
                return m_phi > 0.0f ? L( "Zu hoch an der linken Wand \xE2\x80\x93 Stick sanft nach links", "Too high on the left wall \xE2\x80\x93 stick gently left" )
                                    : L( "Zu hoch an der rechten Wand \xE2\x80\x93 Stick sanft nach rechts", "Too high on the right wall \xE2\x80\x93 stick gently right" );
            if ( m_runTime < 8.0f )
                return ( c.m_gamepad ? L( "Stick links/rechts oder ", "Stick left/right or " ) + triggerName( false ) + "/" + triggerName( true )
                                     : std::string( L( "Pfeile links/rechts", "Arrows left/right" ) ) ) +
                       L( ": sanft gegen das Schaukeln lenken, nicht dagegen k\xC3\xA4mpfen", ": steer gently against the rocking, don't fight it" );
            return "";
        }
        // The pilot steers and keeps the rocking down by himself; the player gives the moment of each curve.
        if ( m_runTime < 10.0f || m_cueUntil < 2.0f )
            return std::string( L( "Vor jeder Kurve: ", "Before each curve: " ) ) + act +
                   L( " tippen, wenn sich der Ring schlie\xC3\x9Ft \xE2\x80\x93 das h\xC3\xA4lt die Linie ruhig", " as the ring closes \xE2\x80\x93 that keeps the line calm" );
        return "";
    default: return "";
    }
}

int Bob::humanPlace( int human ) const
{
    return m_race.place( human );
}

float Bob::guideTimeScale() const
{
    return 1.0f;   // the start's rhythm and the ride want the real clock
}

std::string Bob::bestLine( const SettingsS &s ) const
{
    const float t = s.best( kind(), m_spec.key() ).m_time;
    return t > 0.0f ? std::string( L( "Bestzeit ", "Best time " ) ) + raceClock( t ) : std::string();
}

namespace
{
bool g_sledStick = true;   ///< the option "Eiskanal-Steuerung" (setSledSteerStick())
}   // namespace

void setSledSteerStick( bool stick )
{
    g_sledStick = stick;
}

bool sledSteerStick()
{
    return g_sledStick;
}

Bob::~Bob()
{
    for ( Mesh *m : { &m_ice, &m_walls, &m_ground, &m_trees, &m_sled, &m_lamps, &m_start, &m_lever, &m_bar[0],
                  &m_bar[1], &m_visor, &m_collar, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    m_people.unload();
    m_tv.unload();
}

void Bob::buildChannel()
{
    // The curvature metre by metre, then smoothed so the curves ease in and out.
    std::vector<float> curve;
    std::vector<int>   number;
    int                n = 0;
    for ( const Vector3 &piece : m_spec.m_layout )
    {
        const float length = piece.x, radius = piece.y, turnDeg = piece.z;
        if ( radius <= 0.0f )
        {
            for ( int i = 0; i < static_cast<int>( length ); ++i )
            {
                curve.push_back( 0.0f );
                number.push_back( 0 );
            }
            continue;
        }
        ++n;
        const int len = static_cast<int>( radius * std::fabs( turnDeg ) * DegToRad );
        for ( int i = 0; i < len; ++i )
        {
            curve.push_back( ( turnDeg > 0.0f ? 1.0f : -1.0f ) / radius );
            number.push_back( n );
        }
    }
    m_curves = n;
    const int          total = static_cast<int>( curve.size() );
    std::vector<float> smooth( total, 0.0f );
    for ( int i = 0; i < total; ++i )
    {
        float sum = 0.0f;
        int   cnt = 0;
        for ( int k = -7; k <= 7; ++k )
        {
            const int j = i + k;
            if ( j < 0 || j >= total ) continue;
            sum += curve[j];
            ++cnt;
        }
        smooth[i] = sum / cnt;
    }
    m_finish = static_cast<float>( total ) - 140.0f;
    m_channel.clear();
    Vector3 pos = { 0.0f, 0.0f, 0.0f };
    float   heading = 0.0f;
    for ( int i = 0; i < total; ++i )
    {
        const float s = static_cast<float>( i );
        float       grade = m_spec.m_grade + 0.035f * std::sin( s / 80.0f ) + 0.02f * std::sin( s / 37.0f );
        if ( s < 70.0f ) grade = 0.15f;
        if ( s > m_finish ) grade = lerpf( 0.03f, -0.10f, smooth01( ( s - m_finish ) / 40.0f ) );
        ChannelS c;
        c.m_pos = pos;
        c.m_curve = smooth[i];
        c.m_number = number[i];
        c.m_forward = Vector3Normalize( Vector3{ std::cos( heading ), -grade, std::sin( heading ) } );
        c.m_left = { -std::sin( heading ), 0.0f, std::cos( heading ) };
        c.m_up = Vector3Normalize( Vector3CrossProduct( c.m_left, c.m_forward ) );
        const float k = clampf( std::fabs( c.m_curve ) / 0.03f, 0.0f, 1.0f );
        c.m_radius = 1.5f + 1.7f * k;
        // In a curve the outer wall rises over vertical, the inner one stays low.
        // (A natural-ice track's walls are lower all round.)
        const float outer = lerpf( 1.25f, 1.85f, k ) * m_spec.m_wall, inner = lerpf( 1.25f, 0.75f, k ) * m_spec.m_wall;
        c.m_topLeft = c.m_curve > 0.0f ? inner : outer;
        c.m_topRight = c.m_curve > 0.0f ? outer : inner;
        m_channel.push_back( c );
        heading += c.m_curve;
        pos = pos + Vector3{ std::cos( heading ), -grade, std::sin( heading ) };
    }
    buildCues();
}

void Bob::buildCues()
{
    // One cue for every curve, but curves close behind each other share one (the tap holds the line through both): a
    // cue comes at a curve's first metre, three metres early, and never before the push is over and the crew aboard.
    m_cues.clear();
    const int   n = static_cast<int>( m_channel.size() );
    const float first = m_pushLength + 8.0f;
    for ( int i = 0; i < n; ++i )
    {
        const int number = m_channel[i].m_number;
        if ( number == 0 || ( i > 0 && m_channel[i - 1].m_number == number ) ) continue;
        int last = i;
        while ( last + 1 < n && m_channel[last + 1].m_number == number ) ++last;
        if ( static_cast<float>( i ) > m_finish - 30.0f ) break;
        if ( !m_cues.empty() && static_cast<float>( i ) - m_cues.back().m_at < 42.0f )
        {
            m_cues.back().m_to = static_cast<float>( last ) + 25.0f;
            continue;
        }
        BobCueS cue;
        cue.m_number = number;
        cue.m_side = m_channel[( i + last ) / 2].m_curve > 0.0f ? 1.0f : -1.0f;
        cue.m_at = std::max( static_cast<float>( i ) - 3.0f, first );
        cue.m_from = cue.m_at - 12.0f;
        cue.m_to = static_cast<float>( last ) + 25.0f;
        m_cues.push_back( cue );
    }
    m_cueQ.assign( m_cues.size(), -1.0f );
    m_cueNext = 0;
}

ChannelS Bob::at( float s ) const
{
    const float f = clampf( s, 0.0f, static_cast<float>( m_channel.size() - 2 ) );
    const int   i = static_cast<int>( f );
    const float t = f - i;
    const ChannelS &a = m_channel[i], &b = m_channel[i + 1];
    ChannelS        c = a;
    c.m_pos = Vector3Lerp( a.m_pos, b.m_pos, t );
    c.m_forward = Vector3Normalize( Vector3Lerp( a.m_forward, b.m_forward, t ) );
    c.m_left = Vector3Normalize( Vector3Lerp( a.m_left, b.m_left, t ) );
    c.m_up = Vector3Normalize( Vector3Lerp( a.m_up, b.m_up, t ) );
    c.m_curve = lerpf( a.m_curve, b.m_curve, t );
    c.m_radius = lerpf( a.m_radius, b.m_radius, t );
    c.m_topLeft = lerpf( a.m_topLeft, b.m_topLeft, t );
    c.m_topRight = lerpf( a.m_topRight, b.m_topRight, t );
    return c;
}

float Bob::iceHeight( const void *bob, float x, float z )
{
    const float R = static_cast<const Bob *>( bob )->at( z ).m_radius;
    const float a = std::min( std::fabs( x ), 0.995f * R );
    return R - std::sqrt( R * R - a * a );
}

Vector3 Bob::iceWall( const void *bob, Vector3 p )
{
    const ChannelS c = static_cast<const Bob *>( bob )->at( p.z );
    const float    left = 0.96f * c.m_radius * std::sin( std::min( c.m_topLeft, 1.45f ) );
    const float    right = 0.96f * c.m_radius * std::sin( std::min( c.m_topRight, 1.45f ) );
    if ( p.x > left ) return { left - p.x, 0.0f, 0.0f };
    if ( p.x < -right ) return { -right - p.x, 0.0f, 0.0f };
    return { 0.0f, 0.0f, 0.0f };
}

Matrix Bob::channelToWorld( float s ) const
{
    const ChannelS c = at( s );
    const Vector3  o = c.m_pos - c.m_forward * s;
    Matrix         m = MatrixIdentity();
    m.m0 = c.m_left.x, m.m1 = c.m_left.y, m.m2 = c.m_left.z;
    m.m4 = c.m_up.x, m.m5 = c.m_up.y, m.m6 = c.m_up.z;
    m.m8 = c.m_forward.x, m.m9 = c.m_forward.y, m.m10 = c.m_forward.z;
    m.m12 = o.x, m.m13 = o.y, m.m14 = o.z;
    return m;
}

void Bob::throwOff()
{
    // The sled lies high on the wall at the lip (the channel's space: x across, z along): its frame there, and each
    // athlete on it, thrown down the wall and on along the channel with the sled's speed, onto the hip; on the ice
    // they slide far before they come to rest beside it, get up and wave.
    const ChannelS c = at( m_s );
    const float    R = c.m_radius, phi = m_phi, side = phi >= 0.0f ? 1.0f : -1.0f;
    Matrix         sled = MatrixIdentity();
    sled.m0 = std::cos( phi ), sled.m1 = std::sin( phi ), sled.m2 = 0.0f;
    sled.m4 = -std::sin( phi ), sled.m5 = std::cos( phi ), sled.m6 = 0.0f;
    sled.m8 = 0.0f, sled.m9 = 0.0f, sled.m10 = 1.0f;
    sled.m12 = R * std::sin( phi ) - 0.05f * std::sin( phi );
    sled.m13 = R * ( 1.0f - std::cos( phi ) ) + 0.05f * std::cos( phi );
    sled.m14 = m_s;
    for ( int who = 0; who < crewCount(); ++who )
    {
        TumbleStartS ts;
        ts.m_frame = MatrixMultiply( m_crew[who].m_local, sled );
        ts.m_vel = { -side * ( 2.2f + 0.8f * static_cast<float>( who ) ), 0.6f, m_v * 0.8f };
        ts.m_side = side;
        ts.m_cause = TumbleCauseE::SIDE;
        ts.m_gear = TumbleGearE::NONE;
        ts.m_grip = 0.6f;   // (the suit scrubs on the ice)
        ts.m_seed = 7u + 13u * static_cast<unsigned>( who ) + static_cast<unsigned>( m_s );
        ts.m_face = { 0.0f, 0.0f, 1.0f };
        ts.m_spin = 0.8f + 0.15f * static_cast<float>( who );
        m_fall[who].start( ts, &Bob::iceHeight, this, &Bob::iceWall );
    }
}

Vector3 Bob::onIce( const ChannelS &c, float phi, float lift )
{
    const Vector3 centre = c.m_pos + c.m_up * c.m_radius;
    return centre + ( c.m_left * std::sin( phi ) - c.m_up * std::cos( phi ) ) * ( c.m_radius - lift );
}

void Bob::buildMeshes()
{
    // The channel: glossy ice inside (its paint and runner grooves come from the shader: uv along and the angle,
    // uv2 the radius and the angle over the wall's height), the lip, white walls outside down to a foundation,
    // boards on the outside and lamps along the lips every few metres (they rush past: the speed shows in them).
    MeshBuilder    ice, walls, lamps, signs;
    const Color iceColor = { 236, 243, 251, 255 }, wall = { 236, 238, 242, 255 }, lip = { 250, 250, 252, 255 };
    const unsigned seed = m_spec.m_seed;
    const int   cols = 18;
    auto        ring = [&]( const ChannelS &c, int j ) {
        return lerpf( -c.m_topRight, c.m_topLeft, static_cast<float>( j ) / cols );
    };
    for ( size_t i = 0; i + 1 < m_channel.size(); ++i )
    {
        const ChannelS &a = m_channel[i], &b = m_channel[i + 1];
        const float     sa = static_cast<float>( i ), sb = sa + 1.0f;
        for ( int j = 0; j < cols; ++j )
        {
            const float   pa0 = ring( a, j ), pa1 = ring( a, j + 1 ), pb0 = ring( b, j ), pb1 = ring( b, j + 1 );
            const Vector3 q[4] = { onIce( a, pa0, 0 ), onIce( b, pb0, 0 ), onIce( b, pb1, 0 ), onIce( a, pa1, 0 ) };
            const float   ph[4] = { pa0, pb0, pb1, pa1 };
            const ChannelS *cs[4] = { &a, &b, &b, &a };
            const float   ss[4] = { sa, sb, sb, sa };
            // Wound to face into the channel (counter-clockwise seen from inside): the shader turns a face seen from
            // behind round, and a face turned away would lose the sun's light and its glint on the ice.
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const ChannelS &c = *cs[o];
                const Vector3   n = Vector3Normalize( c.m_up * std::cos( ph[o] ) - c.m_left * std::sin( ph[o] ) );
                const float     top = ph[o] >= 0.0f ? c.m_topLeft : c.m_topRight;
                ice.vertex2( q[o], n, iceColor, { ss[o], ph[o] }, { c.m_radius, top * c.m_radius } );
            }
        }
        for ( int side = 0; side < 2; ++side )
        {
            const float   ta = side == 0 ? a.m_topLeft : -a.m_topRight, tb = side == 0 ? b.m_topLeft : -b.m_topRight;
            const Vector3 ia = onIce( a, ta, 0 ), ib = onIce( b, tb, 0 );
            const Vector3 outA = Vector3Normalize( a.m_left * std::sin( ta ) - a.m_up * std::cos( ta ) );
            const Vector3 outB = Vector3Normalize( b.m_left * std::sin( tb ) - b.m_up * std::cos( tb ) );
            const Vector3 oa = ia + outA * 0.3f, ob = ib + outB * 0.3f;
            // (The two sides mirror each other: the lip is wound to face up, the wall below it out, on both.)
            walls.quadFacing( ia, oa, ob, ib, { 0.0f, 1.0f, 0.0f }, lip );
            const Vector3 fa = { oa.x, a.m_pos.y - 3.0f, oa.z }, fb = { ob.x, b.m_pos.y - 3.0f, ob.z };
            walls.quadFacing( oa, fa, fb, ob, outA, wall );
            // The sponsors' boards on the outside just under the lip, two metres each, bent round the curves.
            const Vector3 down = { 0.0f, -0.55f, 0.0f };
            const Vector3 out = Vector3Normalize( Vector3{ outA.x, 0.0f, outA.z } ) * 0.02f;
            addSignPart( signs, ob + out + down, oa + out + down, { 0.0f, 0.5f, 0.0f },
                         signCell( SignE::SPONSOR, venueSponsor( seed, static_cast<int>( i / 2 ) + 3 * side ) ),
                         i % 2 == 0 ? 0.5f : 0.0f, i % 2 == 0 ? 1.0f : 0.5f );
            // A lamp post on the lip every twelve metres (the start has its own masts).
            if ( i % 12 == 0 && i > 60 )
            {
                walls.tube( ia + outA * 0.15f, ia + outA * 0.15f + Vector3{ 0, 1.2f, 0 }, 0.03f, 5, { 70, 72, 80, 255 } );
                lamps.cube( ia + outA * 0.15f + Vector3{ 0, 1.25f, 0 }, { 0.16f, 0.1f, 0.16f }, { 255, 246, 220, 255 } );
            }
        }
    }
    m_ice = ice.build();
    m_walls = walls.build();

    // The mountain: a grid whose height follows the channel nearby (a little below it) and rises away from it.
    Vector3 lo = m_channel.front().m_pos, hi = lo;
    for ( const ChannelS &c : m_channel )
    {
        lo = Vector3Min( lo, c.m_pos );
        hi = Vector3Max( hi, c.m_pos );
    }
    const Vector3 benchStart = at( 20.0f ).m_pos, benchFinish = at( m_finish + 50.0f ).m_pos;
    const float step = 12.0f, margin = 900.0f;
    const int   nx = static_cast<int>( ( hi.x - lo.x + 2 * margin ) / step ) + 1;
    const int   nz = static_cast<int>( ( hi.z - lo.z + 2 * margin ) / step ) + 1;
    std::vector<float> grid( static_cast<size_t>( nx ) * nz );
    auto groundAt = [&]( float x, float z ) {
        float best = 1e30f, y = 0.0f;
        for ( size_t i = 0; i < m_channel.size(); i += 3 )
        {
            const float d = ( m_channel[i].m_pos.x - x ) * ( m_channel[i].m_pos.x - x ) +
                            ( m_channel[i].m_pos.z - z ) * ( m_channel[i].m_pos.z - z );
            if ( d < best )
            {
                best = d;
                y = m_channel[i].m_pos.y;
            }
        }
        const float d = std::sqrt( best );
        const float rise = 0.12f * std::max( 0.0f, d - 10.0f ) + 0.00015f * d * d;
        const float hills = ( fbm( x * 0.004f, z * 0.004f ) - 0.5f ) * 200.0f * smooth01( ( d - 150.0f ) / 500.0f );
        const float bumps = ( fbm( x * 0.02f + 4.0f, z * 0.02f ) - 0.5f ) * 10.0f * smooth01( d / 40.0f );
        float       h = y - 2.2f + rise + hills + bumps;
        if ( m_resort )
        {
            // The resort's villages stand on benches beside the start and the finish: the land there levels out a
            // little above the ice (and rises gently away from it), so chalets and hotels can sit on it.
            for ( const Vector3 &q : { benchStart, benchFinish } )
            {
                const float dq = std::hypot( x - q.x, z - q.z );
                const float along = 1.0f - smooth01( ( dq - 170.0f ) / 90.0f );
                const float across = smooth01( ( d - 16.0f ) / 24.0f );
                h = lerpf( h, y + 0.8f + 0.02f * std::min( d, 160.0f ), along * across );
            }
        }
        return h;
    };
    for ( int k = 0; k < nz; ++k )
        for ( int i = 0; i < nx; ++i ) grid[static_cast<size_t>( k ) * nx + i] = groundAt( lo.x - margin + i * step, lo.z - margin + k * step );
    auto g = [&]( int i, int k ) { return grid[static_cast<size_t>( std::clamp( k, 0, nz - 1 ) ) * nx + std::clamp( i, 0, nx - 1 )]; };
    MeshBuilder ground;
    for ( int k = 0; k + 1 < nz; ++k )
        for ( int i = 0; i + 1 < nx; ++i )
        {
            const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
            Vector3   p[4], nn[4];
            for ( int q = 0; q < 4; ++q )
            {
                p[q] = { lo.x - margin + ci[q] * step, g( ci[q], ck[q] ), lo.z - margin + ck[q] * step };
                const float dx = ( g( ci[q] + 1, ck[q] ) - g( ci[q] - 1, ck[q] ) ) / ( 2.0f * step );
                const float dz = ( g( ci[q], ck[q] + 1 ) - g( ci[q], ck[q] - 1 ) ) / ( 2.0f * step );
                nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
            }
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const float rock = smooth01( ( 0.80f - nn[o].y ) / 0.2f );
                const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.42f ) * 5.0f );
                Color       col = mixColor( m_resort ? m_resort->m_snow : Color{ 242, 246, 252, 255 }, { 58, 72, 66, 255 }, woods * 0.8f );
                ground.vertex( p[o], nn[o], mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ) );
            }
        }
    m_ground = ground.build();
    auto groundY = [&]( float x, float z ) {
        const float fx = ( x - ( lo.x - margin ) ) / step, fz = ( z - ( lo.z - margin ) ) / step;
        const int   i = static_cast<int>( fx ), k = static_cast<int>( fz );
        const float tx = fx - i, tz = fz - k;
        return lerpf( lerpf( g( i, k ), g( i + 1, k ), tx ), lerpf( g( i, k + 1 ), g( i + 1, k + 1 ), tx ), tz );
    };
    // The mountains painted beyond it: their foot at its rim, seen from above the middle of the channel.
    {
        const Vector3 mid = m_channel[m_channel.size() / 2].m_pos;
        m_panoramaY = panoramaGround( mid + Vector3{ 0.0f, 20.0f, 0.0f }, margin + 0.5f * Vector3Distance( lo, hi ),
                                      [&]( float x, float z )
                                      {
                                          const bool in = x > lo.x - margin + step && x < hi.x + margin - 2.0f * step &&
                                                          z > lo.z - margin + step && z < hi.z + margin - 2.0f * step;
                                          return in ? groundY( x, z ) : -1e6f;
                                      } );
    }

    // Forest away from the channel; spectators on the outer side of the curves and at the finish.
    Rng         rng( 4242 + m_spec.m_seed * 31u );
    MeshBuilder             trees;
    std::vector<SpectatorS> crowd;
    std::vector<Vector3> fanSpots, fanLook;   // the fans at the start and in the curves
    // In a resort the forest is the resort's: its density and mix of trees, none above its tree line; round the start
    // and the finish the resort's own dressing (village, lifts, forest) takes over.
    const float forestCut = m_resort ? 0.40f + 0.30f * ( 1.0f - m_resort->m_treeDensity ) : 0.44f;
    const float lineY = m_resort ? benchFinish.y + m_resort->m_treeLine : 1e6f;
    for ( float x = lo.x - 250.0f; x < hi.x + 250.0f; x += 9.0f )
        for ( float z = lo.z - 250.0f; z < hi.z + 250.0f; z += 9.0f )
        {
            const float px = x + rng.range( -4.0f, 4.0f ), pz = z + rng.range( -4.0f, 4.0f );
            if ( fbm( px * 0.012f + 9.0f, pz * 0.012f ) < forestCut ) continue;
            if ( m_resort && ( groundY( px, pz ) > lineY + 40.0f * ( fbm( px * 0.01f, pz * 0.01f ) - 0.5f ) ||
                               std::hypot( px - benchStart.x, pz - benchStart.z ) < 250.0f ||
                               std::hypot( px - benchFinish.x, pz - benchFinish.z ) < 250.0f ) )
                continue;
            bool near = false;
            for ( size_t i = 0; i < m_channel.size() && !near; i += 4 )
                near = std::fabs( m_channel[i].m_pos.x - px ) < 16.0f && std::fabs( m_channel[i].m_pos.z - pz ) < 16.0f;
            if ( near ) continue;
            if ( m_resort )
                addTree( trees, { px, groundY( px, pz ) - 0.3f, pz }, rng.range( 9.0f, 20.0f ), rng, m_resort->m_mix );
            else
                addTree( trees, { px, groundY( px, pz ) - 0.3f, pz }, rng.range( 9.0f, 20.0f ), rng );
        }
    m_trees = trees.build();
    if ( m_resort )
    {
        // The resort's villages at both ends of the track: houses, hotels, lifts, forest and lamps round the start
        // deck and round the finish arena, the channel's corridor kept free.
        const bool night = m_spec.m_light == W_NIGHT;
        std::vector<Vector2> path;
        for ( size_t i = 0; i < m_channel.size(); i += 30 ) path.push_back( { m_channel[i].m_pos.x, m_channel[i].m_pos.z } );
        path.push_back( { m_channel.back().m_pos.x, m_channel.back().m_pos.z } );
        auto dressAt = [&]( ResortDressing &dress, Vector3 centre, float radius, float inner, unsigned seedOf )
        {
            DressAreaS area;
            area.m_centre = centre;
            area.m_view = centre;
            area.m_inner = inner;
            area.m_radius = radius;
            area.m_ground = [&]( float x, float z ) { return groundY( x, z ); };
            area.keepOutPath( path, 28.0f );
            dress.build( *m_resort, area, std::min( m_graphics, 1 ), night, seedOf );
        };
        m_zoneStart = benchStart;
        m_zoneFinish = benchFinish;
        dressAt( m_dressFinish, benchFinish, 230.0f, 30.0f, m_spec.m_seed );
        dressAt( m_dressStart, benchStart, 200.0f, 36.0f, m_spec.m_seed + 101u );
        const DressStatsS &f = m_dressFinish.stats(), &t = m_dressStart.stats();
        TraceLog( LOG_INFO, "BOB: %s dressing: finish %d houses %d hotels %d masts %d trees %d lamps; start %d houses %d hotels %d trees",
                  m_spec.m_name, f.m_houses, f.m_hotels, f.m_masts, f.m_trees, f.m_lamps, t.m_houses, t.m_hotels, t.m_trees );
    }
    for ( size_t i = 0; i < m_channel.size(); i += 1 )
    {
        const ChannelS &c = m_channel[i];
        const bool      curveCrowd = std::fabs( c.m_curve ) > 0.02f && i % 2 == 0;
        const bool      finishCrowd = static_cast<float>( i ) > m_finish - 60.0f && static_cast<float>( i ) < m_finish + 40.0f;
        if ( !curveCrowd && !finishCrowd ) continue;
        for ( int side = 0; side < 2; ++side )
        {
            const bool outer = ( side == 0 ) == ( c.m_curve < 0.0f );
            if ( curveCrowd && !finishCrowd && !outer ) continue;
            const float   top = side == 0 ? c.m_topLeft : -c.m_topRight;
            const Vector3 rim = onIce( c, top, 0 );
            const Vector3 out = Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } ) * ( side == 0 ? 1.0f : -1.0f );
            for ( int r = 0; r < 3; ++r )
            {
                if ( rng.uniform() > 0.7f ) continue;
                const Vector3 p = rim + out * ( 2.4f + r * 1.0f + rng.range( -0.3f, 0.3f ) ) +
                                  c.m_forward * rng.range( -0.4f, 0.4f );
                const Vector3 feet = { p.x, std::max( groundY( p.x, p.z ), rim.y - 1.4f ) + r * 0.25f, p.z };
                // The front row in the curves: real fans, watching the ice where the sleds come from.
                if ( r == 0 && rng.uniform() < 0.45f )
                {
                    fanSpots.push_back( feet );
                    fanLook.push_back( m_channel[i >= 8 ? i - 8 : 0].m_pos );
                    continue;
                }
                addSpectator( crowd, feet, m_channel[i >= 8 ? i - 8 : 0].m_pos, rng );
            }
        }
    }
    // The start: the start house the sled comes out of, a wooden deck along both sides of the start straight with a
    // rail hung with banners, spectators behind it, a chequered arch over the ice, light barriers at 15 m and 50 m,
    // flags and two floodlight masts.
    MeshBuilder start;
    {
        const ChannelS c0 = at( 0.0f );
        const Vector3  f = Vector3Normalize( Vector3{ c0.m_forward.x, 0.0f, c0.m_forward.z } );
        const Vector3  l = c0.m_left;
        const Vector3  base = c0.m_pos;
        const Color    wood = { 168, 120, 78, 255 }, darkWood = { 112, 80, 54, 255 }, metal = { 96, 98, 108, 255 };
        // A point beside the channel: so far out from the lip, so high above it; before the ice starts the start
        // straight's line goes on backwards.
        auto edge = [&]( float s, float side, float dist, float dy ) {
            const ChannelS c = at( std::max( s, 0.0f ) );
            const float    top = side > 0.0f ? c.m_topLeft : c.m_topRight;
            const Vector3  out = Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } ) * side;
            const Vector3  lipAt = onIce( c, side * top, 0 ) + c.m_forward * std::min( s, 0.0f );
            return lipAt + out * ( 0.3f + dist ) + Vector3{ 0.0f, dy, 0.0f };
        };
        auto down = [&]( Vector3 p ) { return Vector3{ p.x, std::min( groundY( p.x, p.z ), p.y - 0.5f ) - 0.3f, p.z }; };

        // The start house: walls to the ground, the dark gate the sled comes out of, a window band, the roof, a red
        // board over the gate.
        const Vector3 house = base - f * 5.6f;
        const float   floorY = std::min( groundY( house.x, house.z ), base.y - 3.0f );
        start.box( { house.x, 0.5f * ( floorY + base.y + 5.5f ), house.z }, f * 4.0f,
                   Vector3{ 0, 0.5f * ( base.y + 5.5f - floorY ), 0 }, l * 6.0f, { 222, 214, 200, 255 } );
        start.box( house + f * 4.02f + Vector3{ 0, 1.25f, 0 }, f * 0.03f, { 0, 1.25f, 0 }, l * 1.4f, { 24, 26, 32, 255 } );
        start.box( house + f * 4.02f + Vector3{ 0, 3.9f, 0 }, f * 0.03f, { 0, 0.55f, 0 }, l * 4.8f, { 70, 110, 150, 255 } );
        start.box( house + f * 4.06f + Vector3{ 0, 2.85f, 0 }, f * 0.05f, { 0, 0.3f, 0 }, l * 2.0f, { 200, 28, 38, 255 } );
        addSign( signs, house + f * 4.13f + l * 2.4f + Vector3{ 0, 2.55f, 0 },
                 house + f * 4.13f - l * 2.4f + Vector3{ 0, 2.55f, 0 }, { 0.0f, 0.6f, 0.0f },
                 signCell( SignE::BANNER, B_START ) );
        start.box( house + f * 0.5f + Vector3{ 0, 5.7f, 0 }, f * 5.0f, { 0, 0.2f, 0 }, l * 6.8f, { 62, 64, 74, 255 } );
        for ( float side : { -1.0f, 1.0f } )
            start.box( house + f * 4.02f + l * ( side * 1.55f ) + Vector3{ 0, 1.35f, 0 }, f * 0.06f, { 0, 1.35f, 0 },
                       l * 0.12f, { 200, 28, 38, 255 } );
        // From the gate to the ice: a short slab of ice at the floor's height.
        start.box( base - f * 0.8f + Vector3{ 0, -0.12f, 0 }, f * 0.82f, { 0, 0.12f, 0 }, l * 1.4f, { 232, 240, 250, 255 } );

        const float s0 = -1.6f, s1 = 58.0f, ds = 2.0f;
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float s = s0; s < s1; s += ds )
            {
                const float sn = s + ds;
                const int   piece = static_cast<int>( ( s - s0 ) / ds );
                // The deck: its top, the outer edge, legs every four metres.
                const Vector3 a0 = edge( s, side, -0.3f, -0.08f ), a1 = edge( s, side, 5.4f, -0.08f );
                const Vector3 b0 = edge( sn, side, -0.3f, -0.08f ), b1 = edge( sn, side, 5.4f, -0.08f );
                // (The two sides mirror each other: each face is wound towards where it is seen from.)
                start.quadFacing( a0, b0, b1, a1, { 0, 1, 0 }, piece % 2 ? wood : mixColor( wood, darkWood, 0.25f ) );
                start.quadFacing( a1, b1, b1 - Vector3{ 0, 0.3f, 0 }, a1 - Vector3{ 0, 0.3f, 0 }, a1 - a0, darkWood );
                if ( piece % 2 == 0 )
                    for ( float d : { 0.6f, 5.2f } )
                    {
                        const Vector3 top = edge( s, side, d, -0.3f );
                        start.tube( down( top ), top, 0.09f, 5, darkWood );
                    }
                // The rail along the ice and its banners in blocks of colour.
                const Vector3 r0 = edge( s, side, 0.9f, 0.0f ), r1 = edge( sn, side, 0.9f, 0.0f );
                start.tube( r0, r0 + Vector3{ 0, 1.05f, 0 }, 0.03f, 5, metal );
                start.tube( r0 + Vector3{ 0, 1.05f, 0 }, r1 + Vector3{ 0, 1.05f, 0 }, 0.025f, 5, metal );
                const Vector3 in = Vector3Normalize( Vector3{ l.x, 0.0f, l.z } ) * ( -side * 0.04f );
                addSign( signs, r0 + in + Vector3{ 0, 0.3f, 0 }, r1 + in + Vector3{ 0, 0.3f, 0 }, { 0.0f, 0.55f, 0.0f },
                         signCell( SignE::SPONSOR, venueSponsor( seed + 2u, piece / 2 + ( side > 0.0f ? 1 : 0 ) ) ) );
                // Fans on the deck behind the rail (densest at the very start), watching the ice a little up the
                // track; a last row of the simple crowd behind them.
                const float keen = s < 24.0f ? 0.9f : 0.6f;
                for ( int row = 0; row < 3; ++row )
                    for ( float d = 0.0f; d < ds; d += 0.9f )
                    {
                        if ( rng.uniform() > ( row < 2 ? keen : 0.45f ) ) continue;
                        const float   at0 = s + d;
                        const Vector3 p = Vector3Lerp( edge( s, side, 1.6f + row * 1.0f, -0.08f ),
                                                       edge( sn, side, 1.6f + row * 1.0f, -0.08f ), d / ds ) +
                                          Vector3{ rng.range( -0.15f, 0.15f ), 0.0f, rng.range( -0.15f, 0.15f ) };
                        if ( row == 2 )
                        {
                            addSpectator( crowd, p, at( std::max( 0.0f, at0 - 5.0f ) ).m_pos, rng );
                            continue;
                        }
                        fanSpots.push_back( p );
                        fanLook.push_back( at( std::max( 0.0f, at0 - 5.0f ) ).m_pos + Vector3{ 0, 0.5f, 0 } );
                    }
                // Flags on the deck's outer edge.
                if ( piece % 4 == 0 )
                {
                    static const char *const Codes[] = { "GER", "SUI", "AUT", "ITA", "USA",
                                                         "CAN", "NOR", "CZE", "POL", "SWE" };
                    const Vector3  pole = edge( s, side, 5.2f, 0.0f );
                    const ChannelS cs = at( std::max( s, 0.0f ) );
                    start.tube( pole, pole + Vector3{ 0, 5.0f, 0 }, 0.04f, 5, { 210, 210, 215, 255 } );
                    addFlag( signs, pole + Vector3{ 0, 4.9f, 0 }, cs.m_forward, 1.3f, Codes[rng.below( 10 )], s );
                }
            }
        }
        // The chequered arch over the ice at four metres.
        {
            const Vector3 pl = edge( 4.0f, 1.0f, 0.4f, 0.0f ), pr = edge( 4.0f, -1.0f, 0.4f, 0.0f );
            start.tube( pl, pl + Vector3{ 0, 4.4f, 0 }, 0.13f, 6, { 200, 28, 38, 255 } );
            start.tube( pr, pr + Vector3{ 0, 4.4f, 0 }, 0.13f, 6, { 200, 28, 38, 255 } );
            const int cells = 14;
            for ( int i = 0; i < cells; ++i )
                for ( int j = 0; j < 2; ++j )
                {
                    const Vector3 a = Vector3Lerp( pr, pl, static_cast<float>( i ) / cells ) + Vector3{ 0, 3.6f + 0.4f * j, 0 };
                    const Vector3 b = Vector3Lerp( pr, pl, static_cast<float>( i + 1 ) / cells ) + Vector3{ 0, 3.6f + 0.4f * j, 0 };
                    // Seen from up the track and from below it: both its sides.
                    start.sheet( a, b, b + Vector3{ 0, 0.4f, 0 }, a + Vector3{ 0, 0.4f, 0 },
                                 ( i + j ) % 2 ? Color{ 20, 20, 24, 255 } : Color{ 245, 245, 245, 255 } );
                }
        }
        // The light barriers at 15 m (the clock starts) and at 50 m (the start time).
        for ( float s : { 15.0f, PushLength } )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 p = edge( s, side, 0.05f, 0.0f );
                start.tube( p, p + Vector3{ 0, 1.2f, 0 }, 0.045f, 6, { 50, 52, 60, 255 } );
                start.box( p + Vector3{ 0, 1.25f, 0 }, { 0.09f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 0.09f }, { 230, 40, 40, 255 } );
            }
        // The luge's start handles: a post up from the ice either side of the sled's place, a grip on top the athlete
        // pulls on (BobCrew.cpp has them at 0.55 m ahead of the sled, 0.33 m out, 0.58 m up).
        if ( m_luge )
            for ( float side : { -1.0f, 1.0f } )
            {
                const ChannelS c = at( 0.55f );
                const Vector3  post = c.m_pos + c.m_left * ( side * 0.42f ) + c.m_up * iceAt( 0.42f, c.m_radius );
                const Vector3  grip = c.m_pos + c.m_left * ( side * 0.33f ) + c.m_up * 0.58f;
                start.tube( post - c.m_up * 0.05f, grip - c.m_up * 0.02f, 0.025f, 6, metal );
                start.tube( grip - c.m_forward * 0.07f, grip + c.m_forward * 0.07f, 0.024f, 6, { 30, 30, 34, 255 } );
            }
        // Two floodlight masts beside the house.
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 m = base - f * 3.0f + l * ( side * 9.5f );
            const float   gy = groundY( m.x, m.z );
            start.tube( { m.x, gy - 0.5f, m.z }, { m.x, base.y + 16.0f, m.z }, 0.2f, 6, { 128, 132, 142, 255 } );
            start.box( { m.x, base.y + 16.2f, m.z }, f * 0.3f, { 0, 0.6f, 0 }, l * 1.4f, { 70, 72, 80, 255 } );
            lamps.box( Vector3{ m.x, base.y + 16.2f, m.z } + f * 0.32f, f * 0.03f, { 0, 0.5f, 0 }, l * 1.3f, { 255, 246, 220, 255 } );
        }
    }
    m_start = start.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_zone = { lo.x - 30.0f, hi.x + 30.0f, std::max( std::fabs( lo.z ), std::fabs( hi.z ) ) + 20.0f };
    std::vector<Vector3> spots, look;
    for ( float s = m_finish - 30.0f; s < m_finish + 20.0f; s += 6.0f )
    {
        const ChannelS c = at( s );
        for ( int side = 0; side < 2; ++side )
        {
            const float   top = side == 0 ? c.m_topLeft : -c.m_topRight;
            const Vector3 rim = onIce( c, top, 0 );
            const Vector3 out = Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } ) * ( side == 0 ? 1.0f : -1.0f );
            const Vector3 p = rim + out * 1.2f;
            spots.push_back( { p.x, rim.y - 1.2f, p.z } );
            look.push_back( c.m_pos );
        }
    }
    spots.insert( spots.end(), fanSpots.begin(), fanSpots.end() );
    look.insert( look.end(), fanLook.begin(), fanLook.end() );
    m_fans.build( spots, 31 + m_spec.m_seed, look, crowd );
    placePeople();

    // The TV: the video wall past the line beside the run-out, looking back up the track; a crane behind the finish
    // crowd; cameramen on platforms behind the crowd outside three curves (inside them the forest stands in the
    // picture's way); photographers between the rim and the crowd by the line.
    {
        auto outOf = []( const ChannelS &c, float side )
        { return Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } ) * side; };
        auto rimOf = [&]( const ChannelS &c, float side )
        { return onIce( c, side > 0.0f ? c.m_topLeft : -c.m_topRight, 0 ); };
        const ChannelS e = at( m_finish + 35.0f );
        const Vector3  w = rimOf( e, 1.0f ) + outOf( e, 1.0f ) * 11.0f;
        const Vector3  back = Vector3Normalize( Vector3{ -e.m_forward.x, 0.0f, -e.m_forward.z } );
        m_tv.wall( { w.x, groundY( w.x, w.z ), w.z }, back * 0.85f - outOf( e, 1.0f ) * 0.5f, 9.0f, 2.6f,
                   m_spec.m_name );
        const ChannelS f = at( m_finish - 15.0f );
        const Vector3  cr = rimOf( f, -1.0f ) + outOf( f, -1.0f ) * 7.0f;
        m_tv.crane( { cr.x, groundY( cr.x, cr.z ), cr.z }, 7.5f, at( m_finish - 60.0f ).m_pos );
        for ( float share : { 0.3f, 0.55f, 0.8f } )
        {
            const ChannelS c = at( share * m_finish );
            const float    outer = c.m_curve < 0.0f ? 1.0f : -1.0f;
            const Vector3  rim = rimOf( c, outer ), p = rim + outOf( c, outer ) * 5.6f;
            const float    feet = std::max( groundY( p.x, p.z ), rim.y - 1.4f );
            m_tv.cameraman( { p.x, feet, p.z }, at( share * m_finish - 30.0f ).m_pos,
                            clampf( rim.y + 1.2f - feet, 0.0f, 3.5f ) );
        }
        for ( int i = 0; i < 4; ++i )
        {
            const ChannelS c = at( m_finish + 3.0f + ( i / 2 ) * 6.0f );
            const float    side = i % 2 ? 1.0f : -1.0f;
            const Vector3  p = rimOf( c, side ) + outOf( c, side ) * 1.9f;
            m_tv.photographer( { p.x, rimOf( c, side ).y - 1.0f, p.z }, at( m_finish - 30.0f ).m_pos );
        }
        m_tv.avoid( m_trees );
        m_tv.build();
    }

    buildBobSled();
    // The brake lever: a steel bar up from its pivot by the brakeman's hip, a black grip at its top.
    {
        const Color steel = { 70, 72, 80, 255 }, cockpit = { 26, 26, 32, 255 };
        MeshBuilder lever;
        lever.tube( { 0, 0, 0 }, { 0, 0.40f, 0 }, 0.014f, 6, steel );
        lever.tube( { 0, 0.33f, 0 }, { 0, 0.43f, 0 }, 0.022f, 6, cockpit );
        lever.box( { 0, 0, 0 }, { 0.02f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.03f }, steel );
        m_lever = lever.build();
    }
    // The helmets' visor: a smoked shield curved round the front of the helmet (it shows where the athlete looks).
    {
        m_visor = gearVisor();
        // The suits' collar: a short cone up the neck, wide over the shoulders (crewNeck() scales y to the neck).
        MeshBuilder collar;
        collar.frustum( { 0, -0.8f, 0 }, 1.65f, 0.135f, 0.06f, 14, WHITE, WHITE );
        m_collar = collar.build();
    }
    if ( m_luge )
        buildLugeSled();
    else if ( m_skeleton )
        buildSkeletonSled();
}

void Bob::buildBobSled()
{
    if ( m_sled.vertexCount ) UnloadMesh( m_sled );
    for ( Mesh &b : m_bar )
        if ( b.vertexCount ) UnloadMesh( b );
    // The sled: a lofted shell (red, a white band along its flanks, the dark cockpit where the crew sits), its
    // nose cowling, chrome runners, the push bars at the front and the handles at the tail. The monobob's shell is a
    // one-seater: its tail half a metre shorter, the cockpit closed behind the pilot.
    MeshBuilder sled;
    const Color shell = { 196, 24, 36, 255 }, band = { 246, 246, 248, 255 }, cockpit = { 26, 26, 32, 255 };
    const Color chrome = { 205, 210, 220, 255 }, steel = { 70, 72, 80, 255 };
    const float zsTwo[] = { -1.35f, -1.22f, -0.95f, -0.35f, 0.25f, 0.75f, 1.08f, 1.30f, 1.46f };
    const float zsOne[] = { -0.92f, -0.82f, -0.62f, -0.22f, 0.25f, 0.75f, 1.08f, 1.30f, 1.46f };
    const float *zs = m_mono ? zsOne : zsTwo;
    const float  tail = zs[0], open = m_mono ? -0.32f : -1.1f;   // the shell's end, the cockpit's back
    const float ws[] = { 0.29f, 0.34f, 0.365f, 0.37f, 0.37f, 0.355f, 0.30f, 0.20f, 0.05f };
    const float y0s[] = { 0.13f, 0.10f, 0.09f, 0.09f, 0.09f, 0.09f, 0.10f, 0.14f, 0.24f };
    const float y1s[] = { 0.43f, 0.47f, 0.48f, 0.47f, 0.50f, 0.60f, 0.56f, 0.45f, 0.30f };
    const int   around = 16;
    auto        section = [&]( int k, int a, Vector3 &p, Vector3 &n ) {
        const float ang = 2.0f * Pi * a / around;
        const float c = std::cos( ang ), s = std::sin( ang );
        const float sx = std::copysign( std::pow( std::fabs( c ), 0.55f ), c );
        const float sy = std::copysign( std::pow( std::fabs( s ), 0.55f ), s );
        const float mid = 0.5f * ( y0s[k] + y1s[k] ), hh = 0.5f * ( y1s[k] - y0s[k] );
        p = { ws[k] * sx, mid + hh * sy, zs[k] };
        n = Vector3Normalize( Vector3{ c / std::max( ws[k], 0.05f ), s / std::max( hh, 0.05f ), 0.0f } );
    };
    for ( int k = 0; k + 1 < 9; ++k )
        for ( int a = 0; a < around; ++a )
        {
            Vector3 p[4], n[4];
            section( k, a, p[0], n[0] );
            section( k + 1, a, p[1], n[1] );
            section( k + 1, ( a + 1 ) % around, p[2], n[2] );
            section( k, ( a + 1 ) % around, p[3], n[3] );
            const float ang = 2.0f * Pi * ( a + 0.5f ) / around;
            const float s = std::sin( ang ), zc = 0.5f * ( zs[k] + zs[k + 1] );
            Color       col = shell;
            if ( std::fabs( s ) < 0.25f && std::cos( ang ) != 0.0f ) col = band;   // the flanks' band
            if ( s > 0.8f && zc > open && zc < 0.6f ) col = cockpit;                // the open top
            // Wound to face out (the other way round the shell was seen from inside: with the back faces culled the
            // sled showed its far inner side).
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order ) sled.vertex( p[o], n[o], col );
        }
    // The tail and the tip of the nose closed.
    for ( int a = 0; a < around; ++a )
    {
        Vector3 p0, p1, n0;
        section( 0, a, p0, n0 );
        section( 0, ( a + 1 ) % around, p1, n0 );
        sled.triangle( { 0.0f, 0.5f * ( y0s[0] + y1s[0] ), zs[0] }, p1, p0, shell );
        section( 8, a, p0, n0 );
        section( 8, ( a + 1 ) % around, p1, n0 );
        sled.triangle( { 0.0f, 0.5f * ( y0s[8] + y1s[8] ), zs[8] }, p0, p1, shell );
    }
    for ( float x : { -0.27f, 0.27f } )
    {
        sled.box( { x, 0.045f, 0.55f }, { 0.012f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.38f }, chrome );
        const float rear = tail + 0.55f;   // the rear runners under the tail
        sled.box( { x, 0.045f, rear }, { 0.012f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.38f }, chrome );
        sled.box( { x, 0.10f, 0.55f }, { 0.03f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.2f }, steel );
        sled.box( { x, 0.10f, rear }, { 0.03f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.2f }, steel );
        // The push bars at the front, out and up from the flanks to the height of a runner's hands (meshes of their
        // own: the pilot pulls them in once aboard); the handles at the tail, back and up; black grips where the
        // hands hold.
        const float   sx = std::copysign( 1.0f, x );
        const Vector3 barA = { sx * 0.36f, 0.42f, 0.63f }, barB = { sx * 0.60f, 0.62f, 0.63f };
        MeshBuilder   bar;
        bar.tube( barA - ( barB - barA ) * 0.5f, barB, 0.018f, 6, steel );
        bar.tube( Vector3Lerp( barA, barB, 0.42f ), barB, 0.024f, 6, cockpit );
        m_bar[x > 0.0f ? 0 : 1] = bar.build();
        const Vector3 tailA = { x * 0.8f, 0.43f, tail + 0.05f }, tailB = { x * 0.8f, 0.665f, tail - 0.23f };
        sled.tube( tailA, tailB, 0.018f, 6, steel );
        sled.tube( Vector3Lerp( tailA, tailB, 0.72f ), tailB, 0.024f, 6, cockpit );
    }
    // The steering ropes from the nose to the pilot's rings (the hands hold the rings).
    for ( float x : { -0.13f, 0.13f } )
    {
        sled.tube( { x, 0.40f, 0.74f }, { x * 0.4f, 0.34f, 1.25f }, 0.007f, 4, { 30, 30, 34, 255 } );
        sled.tube( { x, 0.37f, 0.72f }, { x, 0.43f, 0.72f }, 0.012f, 5, chrome );
    }
    m_sled = sled.build();
}

void Bob::buildLugeSled()
{
    if ( m_sled.vertexCount ) UnloadMesh( m_sled );
    MeshBuilder sled;
    const Color shell = { 22, 40, 120, 255 }, rim = { 230, 230, 236, 255 }, steel = { 205, 210, 220, 255 };
    // The seat shell (1.0 m by 0.40 m) a hand over the ice, its rim, the two bridges to the runners.
    sled.box( { 0.0f, 0.14f, -0.05f }, { 0.20f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.50f }, shell );
    for ( float x : { -0.20f, 0.20f } ) sled.box( { x, 0.16f, -0.05f }, { 0.012f, 0, 0 }, { 0, 0.03f, 0 }, { 0, 0, 0.50f }, rim );
    for ( float z : { -0.35f, 0.30f } ) sled.box( { 0.0f, 0.09f, z }, { 0.22f, 0, 0 }, { 0, 0.04f, 0 }, { 0, 0, 0.03f }, steel );
    // The runners with their steels, curving up in front into the bows the calves lie in.
    for ( float x : { -0.21f, 0.21f } )
    {
        sled.tube( { x, 0.02f, -0.60f }, { x, 0.02f, 0.40f }, 0.018f, 6, steel );
        sled.tube( { x, 0.02f, 0.40f }, { x, 0.10f, 0.62f }, 0.018f, 6, steel );
        sled.tube( { x, 0.10f, 0.62f }, { x * 0.8f, 0.24f, 0.70f }, 0.016f, 6, shell );
        sled.tube( { x, 0.02f, -0.60f }, { x, 0.07f, -0.68f }, 0.016f, 6, steel );
        // The handles beside the hips.
        sled.tube( { std::copysign( 0.20f, x ), 0.17f, -0.30f }, { std::copysign( 0.26f, x ), 0.20f, -0.30f }, 0.012f, 4, rim );
    }
    m_sled = sled.build();
}

void Bob::buildSkeletonSled()
{
    if ( m_sled.vertexCount ) UnloadMesh( m_sled );
    MeshBuilder sled;
    const Color carbon = { 34, 36, 42, 255 }, edge = { 196, 24, 36, 255 }, chrome = { 205, 210, 220, 255 };
    // The tray (1.15 m by 0.38 m), its red rim, the bumpers at both ends.
    sled.box( { 0.0f, 0.085f, 0.0f }, { 0.19f, 0, 0 }, { 0, 0.018f, 0 }, { 0, 0, 0.575f }, carbon );
    for ( float x : { -0.19f, 0.19f } ) sled.box( { x, 0.10f, 0.0f }, { 0.012f, 0, 0 }, { 0, 0.02f, 0 }, { 0, 0, 0.575f }, edge );
    for ( float z : { -0.59f, 0.59f } ) sled.box( { 0.0f, 0.095f, z }, { 0.2f, 0, 0 }, { 0, 0.025f, 0 }, { 0, 0, 0.02f }, edge );
    // Two round runners under it, a little longer, and the handles at its sides by the shoulders.
    for ( float x : { -0.16f, 0.16f } )
    {
        sled.tube( { x, 0.025f, -0.66f }, { x, 0.025f, 0.66f }, 0.016f, 6, chrome );
        sled.tube( { x, 0.025f, 0.66f }, { x, 0.06f, 0.70f }, 0.014f, 6, chrome );
        for ( float z : { -0.45f, 0.0f, 0.45f } ) sled.tube( { x, 0.03f, z }, { x, 0.075f, z }, 0.012f, 4, chrome );
        sled.tube( { std::copysign( 0.19f, x ), 0.10f, 0.30f }, { std::copysign( 0.21f, x ), 0.13f, 0.38f }, 0.012f, 4, chrome );
    }
    m_sled = sled.build();
}

void Bob::reset()
{
    m_run = RunE::READY;
    m_sincePush = 0.0f;
    m_offBeat = 0;
    m_s = 0.0f;
    m_v = 0.0f;
    m_phi = 0.0f;
    m_phiRate = 0.0f;
    m_time = 0.0f;
    m_board.begin();
    m_boardReady = false;
    m_startTime = 0.0f;
    m_runTime = 0.0f;
    m_maxSpeed = 0.0f;
    m_maxG = 0.0f;
    m_bump = 0.0f;
    // The crew out of the sled, set for the next start; the camera at the start's side again.
    for ( CrewS &cm : m_crew )
    {
        cm.m_board = 0.0f;
        cm.m_sag = cm.m_sagRate = cm.m_curve = 0.0f;
    }
    m_stride = m_strideFix = 0.0f;
    m_brake = m_cheerArms = m_sitUp = 0.0f;
    m_celebrate = false;
    m_panelNow = false;
    m_swing = -1.0f;
    m_rock = 0.0f;
    m_cueNext = 0;
    m_cueQ.assign( m_cues.size(), -1.0f );
    m_cueUntil = 9.0f;
    m_line = 1.0f;
    m_selfSteer = -1.0f;
    m_steerNow = 0.0f;
    m_verdict = CueVerdictE::NONE;
    m_verdictAge = 9.0f;
    m_pushes = 0;
    m_tapCount = m_tapGood = m_wallHits = 0;
    m_chase.reset();
    m_sparks.clear();
    m_iceFx.clear();
    m_crashClock = -1.0f;
    for ( int k = 0; k < 2; ++k )
    {
        m_fall[k].stop();
        m_crew[k].m_off = false;
    }
    const ChannelS c = at( 0.0f );
    m_chase.reset();   // the camera cuts to the start, no sweep from where the last run ended
}

void Bob::step( float steer )
{
    const float    dt = Step;
    const ChannelS c = at( m_s );
    const float    centripetal = m_v * m_v * c.m_curve;
    const float    load = std::sqrt( Gravity * Gravity + centripetal * centripetal );
    m_g = load / Gravity;
    if ( m_run == RunE::CRASHED )
    {
        // (A luge, a skeleton without its athlete slides on further.)
        m_v = std::max( 0.0f, m_v - ( m_skeleton ? 3.5f : 6.0f ) * dt );
        m_s += m_v * dt;
        return;
    }
    // Along the channel: gravity down its slope, the runners' friction (more in a curve, where the bob is pressed
    // into the ice), the air, and the rocking that scrubs speed.
    const float slope = -c.m_forward.y;
    float       a = Gravity * slope - IceFriction * load - m_drag * m_v * m_v - 0.22f * m_phiRate * m_phiRate;
    if ( m_run == RunE::RIDE ) a -= SkidLoss * ( 1.0f - m_line ) * load / Gravity;
    // After the line the sled runs out; the brake (the bob's rake, the slider's toes, the luger's heels) stops it.
    if ( m_run == RunE::FINISHED ) a -= 2.5f + 5.0f * m_brake;
    m_v = std::max( 0.0f, m_v + a * dt );
    m_s += m_v * dt;
    // Across: the curve pushes the bob up the outer wall, gravity pulls it down, the pilot steers: the player's stick or
    // ropes, and the pilot's own hands against the rocking, as well as the line is held (the curves' taps, m_line).
    if ( m_selfSteer >= 0.0f )
    {
        // The stick: the line is as calm as the hands keep it. Rocking across the channel scrubs the runners sideways
        // (the skid loss above); the harder the difficulty, the less rocking it takes.
        const float rock = m_difficulty == 0 ? 0.4f : m_difficulty == 1 ? 0.45f : 0.8f;
        m_line = approach( m_line, clampf( 1.0f - std::fabs( m_phiRate ) * rock, 0.0f, 1.0f ), 4.0f, dt );
    }
    float lineGain = m_selfSteer >= 0.0f ? m_selfSteer : 1.0f - ( 1.0f - m_line ) * ( 1.0f - m_line );
    {
        // Near the lip the pilot's reflex takes over whatever the line: a sled climbing the last of the wall is hauled back.
        const float top = m_phi > 0.0f ? c.m_topLeft : c.m_topRight;
        const float edge = smooth01( ( std::fabs( m_phi ) - 0.78f * top ) / std::max( 0.2f * top, 0.05f ) );
        if ( m_phi * m_phiRate > 0.0f ) lineGain = std::max( lineGain, 0.9f * edge );
    }
    m_steerNow = m_run == RunE::RIDE ? clampf( steer + lineGain * clampf( -m_phiRate * 0.8f, -1.0f, 1.0f ), -1.0f, 1.0f ) : 0.0f;
    const float accel = ( -centripetal * std::cos( m_phi ) - Gravity * std::sin( m_phi ) ) / c.m_radius +
                        m_steerNow * 1.6f - 1.2f * m_phiRate;
    m_phiRate += accel * dt;
    m_phi += m_phiRate * dt;
    // The walls: a touch of the low wall bounces off and costs speed; too far over the high lip the bob tips.
    for ( int side = 0; side < 2; ++side )
    {
        const float top = side == 0 ? c.m_topLeft : c.m_topRight;
        const float phi = side == 0 ? m_phi : -m_phi, rate = side == 0 ? m_phiRate : -m_phiRate;
        if ( phi <= top ) continue;
        // A bob or a luge tips over the lip (the pilot's help catches it: "Hilfen"; the luger is thrown off the sled,
        // throwOff()); the skeleton's athlete only scrapes the wall, as always, and that costs. (COLDGOLD_FALL forces a
        // skeleton crash to look at it.)
        if ( rate > 1.1f && top > 1.4f && !m_skeleton && !m_assist )
        {
            m_run = RunE::CRASHED;
            TraceLog( LOG_INFO, "BOB: %s crashed at %.0f m", m_spec.m_name, m_s );
            m_runTime = 0.0f;
            return;
        }
        const float back = side == 0 ? 1.0f : -1.0f;
        m_phi = back * top;
        m_phiRate = -back * std::fabs( rate ) * 0.35f;
        m_v *= 1.0f - ( m_skeleton ? 0.07f : 0.04f ) * std::min( std::fabs( rate ), 2.0f );
        m_bump = 1.0f;
        ++m_wallHits;
    }
}

void Bob::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_runTime += dt;
    // The triggers are the sled's two steering ropes: the right one pulls to the right, the left one to the left,
    // together with the stick.
    float steer = clampf( in.m_jump.m_balance + in.m_triggerRight - in.m_triggerLeft, -1.0f, 1.0f );
    bool  action = in.m_jump.m_action;
    // The slow motion of the run, from the result: any button ends it.
    if ( m_replay )
    {
        if ( in.m_camera )
            m_director.next();
        else if ( in.m_jump.m_action || in.m_back )
            m_replay = false;
        updateReplay( dt );
        action = false;
    }
    else if ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime > 1.2f && !m_tape.empty() &&
              ( in.m_camera || ( c.m_launch.m_replay && !m_replayShown ) ) )
    {
        m_replay = true;
        m_replayShown = true;
        m_replayEnd = m_clock - 0.5f;
        m_replayT = std::max( m_replayEnd - 12.0f, 0.0f );
        // A sled's replay starts on the television cameras in the curves; the finish line in the super slow motion.
        m_director.start( ReplayCamE::TV, { m_finishClock } );
        updateReplay( 0.0f );
        action = false;
    }
    else if ( in.m_back )
        m_done = true;
    const bool human = !c.m_launch.m_demo;
    if ( c.m_launch.m_demo && !m_replay )
    {
        // The computer pilot: pushes on the beat, holds the line perfectly, steers against the rocking by itself.
        steer = 0.0f;
        m_line = 1.0f;
        // A drill's summary stays a while.
        const float wait = m_drill && m_drillSeries.full() ? 5.0f : 1.0f;
        action = ( m_run == RunE::READY && m_runTime > wait ) || ( m_run == RunE::PUSH && m_sincePush >= pushBeat() ) ||
                 ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime > panelAt() + 3.0f );
    }

    // The luger rocks the sled to and fro at the start handles, waiting; once off, the sled is where it is.
    m_rock = m_luge && m_run == RunE::READY ? -0.16f * ( 0.5f - 0.5f * std::cos( 2.0f * Pi * m_runTime / 1.3f ) )
                                            : approach( m_rock, 0.0f, 12.0f, dt );
    switch ( m_run )
    {
    case RunE::READY:
        if ( m_runTime > 0.3f ) tutorialEvent( c, "start" );
        if ( m_drill && m_drillSeries.full() )
        {
            // The drill's summary: a press begins a new series (the next one starts).
            if ( action )
            {
                m_drillSeries.clear();
                m_runTime = 0.0f;
            }
            break;
        }
        if ( action )
        {
            m_rec.clear();
            m_tape.clear();
            if ( human ) rumble( 0.2f, 0.2f, 0.15f );
            m_verdict = CueVerdictE::NONE;
            m_run = RunE::PUSH;
            m_runTime = 0.0f;
            tutorialEvent( c, "go" );
            m_v = 2.0f;   // the first heave
            m_sincePush = 0.0f;
            m_stride = m_strideFix = 0.0f;   // the first step lands with the heave
            m_beatSeen = pushBeat();
            c.m_audio.beep( true );
            if ( !m_drill ) commentary().go( GoE::TRACK );
        }
        break;
    case RunE::PUSH:
    {
        // The crew runs beside the sled: every press drives it on, then they jump in. The rhythm can be felt: a light
        // tick on the pad when the window opens, a firmer knock for a push on the beat (for a player, not the demo).
        const CueWindowS win = cueWindow( m_difficulty );
        const float      opens = pushBeat() - win.m_good;
        const bool       wasOpen = m_sincePush >= opens;
        const float      since = m_sincePush + dt;
        m_verdictAge += dt;
        push( action, dt );
        stride( action, since, dt );
        tutorialEvent( c, "push" );
        if ( m_pushes >= 3 ) tutorialEvent( c, "pushed" );
        if ( m_run == RunE::RIDE && !m_drill ) commentary().split( m_startTime - m_pushReference );   // the start time
        // The pad: a firm knock for a push on the beat, a dull one off it; a light tick when the window opens.
        if ( human && action )
        {
            if ( m_verdict == CueVerdictE::PERFECT || m_verdict == CueVerdictE::GOOD )
                rumble( 0.2f, 0.4f, 0.1f );
            else
                rumble( 0.0f, 0.15f, 0.08f );
        }
        else if ( human && !wasOpen && m_sincePush >= opens && m_run == RunE::PUSH )
            rumble( 0.0f, 0.3f, 0.06f );

        if ( m_drill && m_run == RunE::RIDE )
        {
            // The drill's try ends with the push: the start time; perfect when every push came on the beat.
            DrillTryS t;
            t.m_value = m_startTime;
            t.m_perfect = m_offBeat == 0;
            t.m_quality = clampf( 1.0f - ( m_startTime - m_pushReference ), 0.0f, 1.0f );
            t.m_text = number( m_startTime, 2 ) + " s  \xC2\xB7  " +
                       ( m_offBeat == 0 ? std::string( L( "alle im Takt", "all on the beat" ) )
                                        : std::to_string( m_offBeat ) + L( " nicht im Takt", " off the beat" ) );
            m_drillSeries.add( t );
            m_drillLook = 0.0f;
        }
        break;
    }
    case RunE::RIDE:
        m_time += dt;
        if ( !m_drill && !m_replay )
        {
            // The television's split against the leader (his total in the shape of the best run's pace; the second
            // run has no leader's single run to compare with).
            if ( !m_boardReady )
            {
                m_boardReady = true;
                const float lead = m_runIndex == 0 ? m_race.leaderAfter( 0 ) : 0.0f;
                const std::vector<int> order = m_race.standings();
                if ( lead > 0.0f && m_best.time() > 0.0f && !order.empty() )
                    for ( int k = 0; k < m_board.points(); ++k )
                    {
                        const float at = m_best.timeAt( m_finish * static_cast<float>( k + 1 ) / static_cast<float>( m_board.points() + 1 ) );
                        if ( at > 0.0f ) m_board.leader( k, lead * at / m_best.time(), m_race.field()[order[0]].m_name );
                    }
            }
            m_board.player( m_s / m_finish, m_time );
        }
        if ( m_stick && human && !m_drill && !m_replay )
        {
            // The stick steers (the old control, the owner's choice): no taps, the line is what the hands make of it (step());
            // the pilot helps against the rocking only with "Hilfen". A curve coming and the first steering go to the tutorial.
            m_selfSteer = m_assist ? 0.5f : 0.0f;
            m_verdictAge += dt;
            const float v = std::max( m_v, 8.0f );
            for ( const BobCueS &cue : m_cues )
                if ( cue.m_at > m_s )
                {
                    if ( ( cue.m_at - m_s ) / v < 1.6f ) tutorialEvent( c, "curve" );
                    break;
                }
            if ( std::fabs( steer ) > 0.3f ) tutorialEvent( c, "steer" );
        }
        else if ( !m_drill && ( human || c.m_launch.m_debug ) && !m_replay )
        {
            // (--debug shows the cues to the computer's run too, to look at them; it holds the line perfectly all the same.)
            m_selfSteer = -1.0f;
            const int before = m_cueNext;
            rideCues( action, dt );
            if ( !human ) m_line = 1.0f;
            if ( m_cueUntil < cueWindow( m_difficulty ).m_lead ) tutorialEvent( c, "curve" );
            if ( m_cueNext > before && m_verdict != CueVerdictE::LATE )
            {
                tutorialEvent( c, "tap" );
                if ( human && ( m_verdict == CueVerdictE::PERFECT || m_verdict == CueVerdictE::GOOD ) ) rumble( 0.15f, 0.3f, 0.08f );
            }
        }
        else
            m_verdictAge += dt;
        if ( m_drill )
        {
            // A short look down the track, then back to the start for the next try.
            m_drillLook += dt;
            if ( m_drillLook >= DrillLook )
            {
                m_drillLook = -1.0f;
                reset();
                m_runTime = 0.0f;
            }
            break;
        }
        if ( m_s >= m_finish )
        {
            m_run = RunE::FINISHED;
            m_finishClock = m_clock;
            m_runTime = 0.0f;
            TraceLog( LOG_INFO, "BOB: %s run %d %.2f s, start %.2f s, top %.1f km/h, %.1f g", m_spec.m_name, m_runIndex + 1,
                      m_time, m_startTime, m_maxSpeed * 3.6f, m_maxG );
            // A faster run than the ghost's becomes the ghost (not the demo's).
            if ( !c.m_launch.m_demo && ( m_ownBest <= 0.0f || m_time < m_ownBest ) )
            {
                m_rec.finish( m_time );
                m_rec.save( kind(), m_spec.key() );
                m_ownBest = m_time;
                if ( m_ghostFrom.empty() ) m_best = m_rec;   // a shared ghost stays the one raced against
                m_ghostMine = true;
            }
            const int me = m_race.racerOf( m_human );
            m_race.humanFinished( m_time );
            m_celebrate = m_race.place( m_human ) == 1;   // the best time so far, or the win
            const float total = m_race.total( me );
            m_newBest = false;
            if ( m_race.done( me ) == 2 && total > 0.0f )
            {
                float &best = c.m_settings.record( kind(), m_spec.key() ).m_time;
                m_newBest = best <= 0.0f || total < best;
                if ( m_newBest ) best = total;
                m_celebrate = m_celebrate || m_newBest;
                if ( m_newBest && !c.m_launch.m_demo )
                {
                    c.m_audio.fanfare( false );
                    c.m_settings.logRecord( std::string( kind() ) + ":" + m_spec.key(), total );
                }
                if ( m_newBest && !c.m_launch.m_demo ) steamScore( std::string( kind() ) + ":" + m_spec.key(), static_cast<int>( total * 1000.0f ), true );
            }
            c.m_audio.cowbells( 4.0f );
            if ( human ) haptic( HapticE::FINISH );
            commentary().raceFinish( m_race, m_human, m_newBest ? BestE::TIME : BestE::NONE );
        }
        break;
    case RunE::FINISHED:
    case RunE::CRASHED:
        if ( m_drill )
        {
            // In the drill only a crash right after the start comes here: back to the start.
            if ( m_runTime > 1.2f )
            {
                reset();
                m_runTime = 0.0f;
            }
            break;
        }
        if ( m_runTime > 1.2f && action && m_runTime < panelAt() )
            m_panelNow = true;   // the result at once (the crew's finish cut short)
        else if ( m_runTime > 1.2f && action )
        {
            // The other crew's run, the second run, or a new race once everybody is through.
            if ( m_race.finished() && m_event )
            {
                m_eventOver = true;   // the winter games go on with the medals
                m_done = true;
            }
            else if ( m_race.finished() )
                newRace();
            else
            {
                m_human = m_race.humanUp();
                m_runIndex = m_race.run();
                m_newBest = false;
                dress( m_human );
            }
            reset();
            if ( !m_done ) commentary().raceStart( m_race, m_human );
        }
        break;
    }
    const RunE  before = m_run;
    const float bumpBefore = m_bump;
    if ( m_run == RunE::RIDE || m_run == RunE::FINISHED || m_run == RunE::CRASHED )
    {
        m_accum += dt;
        while ( m_accum >= Step )
        {
            step( steer );
            m_accum -= Step;
        }
    }
    if ( m_run == RunE::RIDE && !m_replay && tumbleForcedAt() >= 0.0f && m_runTime > tumbleForcedAt() )
    {
        // (COLDGOLD_FALL: the sled tips over the lip after so many seconds of the ride, to look at a crash.)
        const ChannelS ch = at( m_s );
        m_phi = m_phi >= 0.0f ? ch.m_topLeft : -ch.m_topRight;
        m_run = RunE::CRASHED;
        m_runTime = 0.0f;
    }
    if ( m_run == RunE::RIDE && !m_drill && m_v >= 34.0f && m_maxSpeed < 34.0f ) commentary().react( ReactE::FAST, 0.6f );
    m_maxSpeed = std::max( m_maxSpeed, m_v );
    if ( m_run == RunE::RIDE ) m_maxG = std::max( m_maxG, m_g );
    // The pilot pulls the push bars in a moment after landing in the seat.
    m_barsIn = m_crew[0].m_board >= 0.8f ? std::min( 1.0f, m_barsIn + dt / 0.35f ) : 0.0f;
    // The hands, shoulders and knees show the steering, a little softened.
    m_steerShown = approach( m_steerShown, m_run == RunE::RIDE ? m_steerNow : 0.0f, 10.0f, dt );
    // After the line: the brake goes on (the brakeman hauls the levers, the slider's toes, the luger's heels go down),
    // the slider gets up onto the knees once slow; arms up for a best time or a win.
    if ( m_run == RunE::FINISHED )
    {
        m_brake = smooth01( ( m_runTime - 0.3f ) / 0.45f );
        if ( m_v < 12.0f || m_runTime > 2.2f ) m_sitUp = std::min( 1.0f, m_sitUp + dt / 0.7f );
        const bool up = m_celebrate && ( m_luge ? m_runTime > 1.5f : m_skeleton ? m_sitUp > 0.9f : true );
        m_cheerArms = up ? std::min( 1.0f, m_cheerArms + dt / 0.35f ) : 0.0f;
    }
    else if ( m_run != RunE::CRASHED )
        m_brake = m_sitUp = m_cheerArms = 0.0f;

    // The pad: the curves press (a low hum with the g), a wall knocks, a crash hits hard.
    if ( human && m_run == RunE::RIDE && !m_drill )
        rumbleHold( clampf( ( m_g - 1.6f ) / 5.0f, 0.0f, 0.45f ), clampf( m_v / 45.0f, 0.0f, 1.0f ) * 0.12f );
    if ( m_bump > bumpBefore + 0.5f )
    {
        if ( human ) rumble( 0.55f, 0.8f, 0.3f );
        m_chase.bump( 0.8f );
        if ( m_run == RunE::RIDE && !m_drill ) commentary().react( ReactE::BAD, 0.5f );   // a wall: time lost
    }
    if ( before == RunE::RIDE && m_run == RunE::CRASHED )
    {
        // Seen until the sled has stopped (the luger until he is up again); the luge throws its athletes off.
        m_crashClock = m_clock;
        m_crashShow = clampf( m_v / 6.0f + 0.6f, 2.5f, 6.5f );
        m_scrapeAt = 0.0f;
        if ( m_skeleton ) throwOff();   // (the luge too)
        if ( human ) rumble( 1.0f, 0.9f, 1.0f );
        m_chase.bump( 1.0f );
        if ( !m_drill ) m_race.humanFinished( -1.0f );
        if ( !m_drill ) commentary().react( ReactE::FALL );
    }
    // The tape for the replay: the run and three seconds after it.
    if ( m_run == RunE::PUSH || m_run == RunE::RIDE ||
         ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime < 3.0f ) )
        m_tape.record( { m_clock, m_s, sledMatrix(), m_phi, 0.0f } );
    // This run for the ghost, and the gap to the ghost.
    if ( m_run == RunE::PUSH || m_run == RunE::RIDE )
    {
        m_rec.record( { m_time, m_s, sledMatrix(), m_phi, 0.0f } );
        const float at = m_best.timeAt( m_s );
        m_ghostGapOk = m_ghostOn && at >= 0.0f && m_s > 5.0f;
        if ( m_ghostGapOk ) m_ghostGap = m_time - at;
    }
    m_bump = approach( m_bump, 0.0f, 6.0f, dt );

    // Ice chips where the runners scrape (a rocking bob, a wall touch).
    const Matrix  sm = sledMatrix();
    const Vector3 sp = { sm.m12, sm.m13, sm.m14 };
    if ( m_run == RunE::RIDE && ( std::fabs( m_phiRate ) > 0.5f || m_bump > 0.3f ) )
        for ( int i = 0; i < 3; ++i )
            m_sparks.push_back( { sp + Vector3{ m_rng.range( -0.3f, 0.3f ), 0.05f, m_rng.range( -0.3f, 0.3f ) },
                                  Vector3{ m_rng.range( -2.0f, 2.0f ), m_rng.range( 0.5f, 2.5f ), m_rng.range( -2.0f, 2.0f ) },
                                  m_rng.range( 0.2f, 0.5f ) } );
    // A crashed sled on its flank: ice chips and a fine dust off the wall where it scrapes along, a rasp now and then.
    if ( m_run == RunE::CRASHED && m_v > 0.8f && !m_replay )
    {
        const ChannelS ch = at( m_s );
        const float    side = m_phi >= 0.0f ? 1.0f : -1.0f;
        const float    wallAt = lerpf( m_phi, side * 0.55f, smooth01( ( m_runTime - 0.15f ) / 1.4f ) );
        const Vector3  touch = onIce( ch, wallAt, 0.0f );
        const Vector3  inward = Vector3Normalize( ch.m_up * std::cos( wallAt ) - ch.m_left * std::sin( wallAt ) );
        const float    much = clampf( m_v / 20.0f, 0.1f, 1.0f );
        const int      chips = static_cast<int>( ( m_graphics >= 2 ? 90.0f : 45.0f ) * much * dt + m_rng.uniform() );
        for ( int i = 0; i < chips; ++i )
        {
            const Vector3 vel = ch.m_forward * ( m_v * m_rng.range( 0.2f, 0.6f ) ) +
                                inward * m_rng.range( 0.8f, 3.0f ) + Vector3{ 0.0f, m_rng.range( 0.3f, 1.5f ), 0.0f };
            m_sparks.push_back( { touch + ch.m_forward * m_rng.range( -1.2f, 1.2f ) + inward * 0.05f, vel,
                                  m_rng.range( 0.25f, 0.6f ) } );
        }
        m_iceFx.iceDust( touch, ch.m_forward * m_v, inward, much, dt );
        if ( m_runTime > m_scrapeAt )
        {
            c.m_audio.scrape( 0.35f + 0.5f * much, side > 0.0f ? -0.4f : 0.4f );
            m_scrapeAt = m_runTime + 0.16f + 0.2f * ( 1.0f - much );
        }
    }
    if ( m_run == RunE::CRASHED && m_skeleton && m_fall[0].on() )
        m_crashShow = std::max( 2.5f, std::min( m_fall[0].doneAt() - 0.4f, 11.0f ) );
    // The brake throws up shaved ice while the sled still runs.
    if ( m_run == RunE::FINISHED && m_brake > 0.05f && m_v > 1.0f )
    {
        const float much = m_brake * clampf( m_v / 25.0f, 0.15f, 1.0f );
        if ( m_luge )
            for ( float side : { -1.0f, 1.0f } ) sprayAt( { side * 0.30f, 0.03f, 0.56f }, much * 0.6f, dt );
        else if ( m_skeleton )
            for ( float side : { -1.0f, 1.0f } ) sprayAt( { side * 0.13f, 0.03f, -1.08f }, much * 0.6f, dt );
        else
            sprayAt( { 0.0f, 0.03f, -0.95f }, much, dt );
    }
    for ( SparkS &s : m_sparks )
    {
        s.m_vel.y -= ( s.m_size > 0.0f ? 5.0f : 8.0f ) * dt;
        if ( s.m_size > 0.0f ) s.m_vel = s.m_vel * std::exp( -2.5f * dt );   // the puffs hang in the air
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    if ( m_run == RunE::RIDE && m_v > 15.0f && m_rng.uniform() < 0.6f )
    {
        const Vector3 back = { -sm.m8, -sm.m9, -sm.m10 };
        m_sparks.push_back( { sp + back * 1.3f + Vector3{ m_rng.range( -0.3f, 0.3f ), 0.05f, m_rng.range( -0.3f, 0.3f ) },
                              back * m_rng.range( 1.0f, 4.0f ) + Vector3{ 0.0f, m_rng.range( 0.3f, 1.2f ), 0.0f },
                              m_rng.range( 0.15f, 0.35f ) } );
    }
    std::erase_if( m_sparks, []( const SparkS &s ) { return s.m_life <= 0.0f; } );
    // High in a curve at speed the runners sweep a fine dust of ice off the wall, outwards (SnowFx).
    if ( m_run == RunE::RIDE && !m_replay )
    {
        const Vector3 ahead = { sm.m8, sm.m9, sm.m10 }, side = { sm.m0, sm.m1, sm.m2 };
        const float   curve = clampf( ( std::fabs( m_phi ) - 0.25f ) / 0.6f, 0.0f, 1.0f ) * clampf( ( m_v - 12.0f ) / 20.0f, 0.0f, 1.0f );
        m_iceFx.iceDust( sp, ahead * m_v, side * ( m_phi > 0.0f ? 1.0f : -1.0f ), curve, dt );
    }
    m_iceFx.update( dt );
    updateCrew( c.m_figure, dt );
    // The crew jumps in: a thump through the sled and the picture.
    if ( m_boardWas < 0.5f && m_crew[0].m_board >= 0.5f )
    {
        if ( human ) rumble( 0.45f, 0.3f, 0.2f );
        m_chase.bump( 0.3f );
    }
    m_boardWas = m_crew[0].m_board;
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.4f, 0.0f, 0.2f }, dt );
    m_snowfall.stream( m_replay || m_run != RunE::RIDE ? Vector3{} : at( m_s ).m_forward * m_v,
                       m_run == RunE::RIDE && !m_replay ? clampf( ( m_v - 10.0f ) / 25.0f, 0.0f, 1.0f ) : 0.0f );

    // Sound: the runners on the ice, the air, the crowd at the curves and the finish.
    const ChannelS ch = at( m_s );
    // A curve begins: the picture takes a knock, the harder the faster the sled is.
    if ( m_run == RunE::RIDE && ch.m_number > 0 && ch.m_number != m_curveSeen )
        m_chase.bump( ( 0.12f + 0.22f * clampf( ( m_v - 15.0f ) / 20.0f, 0.0f, 1.0f ) ) * ( m_graphics >= 1 ? 1.0f : 0.0f ) );
    m_curveSeen = m_run == RunE::RIDE ? ch.m_number : 0;
    const float    crowd = std::fabs( ch.m_curve ) > 0.02f ? 0.5f : 0.15f;
    const float    want = m_run == RunE::FINISHED ? ( m_runTime < 4.0f ? 1.0f : 0.4f ) : std::fabs( ch.m_curve ) > 0.02f ? 0.25f : 0.0f;
    m_cheer = approach( m_cheer, want, want > m_cheer ? 3.0f : 0.6f, dt );
    if ( m_run == RunE::RIDE ) m_fans.react( ch.m_pos, 0.8f );   // the curve's fans as the sled thunders past
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    {
        // The starter and the coaches on the start's deck: the arm up while the crew sets, down at the go; the
        // coaches shout the crew off and watch the sled away.
        SidelineCueS cue;
        const Matrix sled = sledMatrix();
        cue.m_focus = { sled.m12, sled.m13, sled.m14 };
        cue.m_excite = m_run == RunE::PUSH ? 0.6f : m_run == RunE::RIDE && m_s < 120.0f ? 1.0f : 0.1f;
        cue.m_signal = m_replay ? -1.0f : m_run == RunE::READY ? std::min( m_runTime / 2.5f, 0.99f ) : m_run == RunE::PUSH ? 1.0f + m_runTime : -1.0f;
        cue.m_between = false;
        m_people.update( c.m_figure, cue, m_cam.position, dt );
    }
    // The air's rush and the runners' roar follow the speed (the roar louder in a curve, where the sled presses into the ice).
    const float fast = clampf( m_v / 38.0f, 0.0f, 1.0f );
    const float press = clampf( ( m_g - 1.0f ) / 4.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.04f + 0.6f * fast * fast, 0.25f + 0.7f * fast );
    c.m_audio.setSkis( m_run == RunE::RIDE || m_run == RunE::FINISHED ? 0.10f + 0.5f * fast + 0.15f * press * fast + 0.3f * m_bump : 0.0f, 1.0f );
    c.m_audio.setCrowd( crowd, m_cheer );
}

void Bob::sprayAt( Vector3 at, float much, float dt )
{
    // Shaved ice: a fan of white puffs thrown up and out from the brake; they keep some of the sled's speed and fall
    // behind it.
    const Matrix  sm = sledMatrix();
    const Vector3 l = { sm.m0, sm.m1, sm.m2 }, u = { sm.m4, sm.m5, sm.m6 }, fw = { sm.m8, sm.m9, sm.m10 };
    const Vector3 p = Vector3{ sm.m12, sm.m13, sm.m14 } + l * at.x + u * at.y + fw * at.z;
    const float   rate = ( m_graphics >= 2 ? 160.0f : m_graphics == 1 ? 100.0f : 45.0f ) * much;   // puffs a second
    const int     n = static_cast<int>( rate * dt + m_crewRng.uniform() );
    for ( int i = 0; i < n; ++i )
    {
        SparkS s;
        s.m_pos = p + l * m_crewRng.range( -0.08f, 0.08f );
        s.m_vel = fw * ( m_v * m_crewRng.range( 0.3f, 0.65f ) ) + u * m_crewRng.range( 0.8f, 2.4f ) +
                  l * m_crewRng.range( -1.5f, 1.5f );
        s.m_life = m_crewRng.range( 0.35f, 0.8f );
        s.m_size = m_crewRng.range( 0.10f, 0.26f );
        m_sparks.push_back( s );
    }
}

Matrix Bob::sledMatrix() const
{
    const ChannelS c = at( m_s );
    float          phi = m_phi, at = m_phi, lift = 0.0f;
    if ( m_run == RunE::CRASHED )
    {
        // Tipped over the lip: rolled onto its side and sliding back down the wall, on along the channel lying on its
        // flank against the lower wall (the crew inside), until it stops.
        const float side = m_phi >= 0.0f ? 1.0f : -1.0f, roll = std::min( m_runTime * 3.4f, 1.5f );
        at = lerpf( m_phi, side * 0.55f, smooth01( ( m_runTime - 0.15f ) / 1.4f ) );
        phi = at + side * roll;
        lift = ( m_skeleton ? 0.2f : 0.36f ) * std::sin( roll );
    }
    const Vector3 n = Vector3Normalize( c.m_up * std::cos( phi ) - c.m_left * std::sin( phi ) );
    const Vector3 wall = Vector3Normalize( c.m_up * std::cos( at ) - c.m_left * std::sin( at ) );
    const Vector3 f = c.m_forward;
    const Vector3 l = Vector3Normalize( Vector3CrossProduct( n, f ) );
    const Vector3 u = Vector3CrossProduct( f, l );
    const Vector3 p = onIce( c, at, 0.0f ) + u * 0.02f + wall * lift;
    Matrix        m = MatrixIdentity();
    m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

void Bob::updateCamera( float dt )
{
    const Matrix   sm = sledMatrix();
    const Vector3  p = { sm.m12, sm.m13, sm.m14 }, up = { sm.m4, sm.m5, sm.m6 }, fw = { sm.m8, sm.m9, sm.m10 };
    const ChannelS c = at( m_s );
    const ChannelS ahead = at( m_s + 10.0f );
    // Behind and above, between the channel's up and the sled's (so the banking shows but does not throw the view).
    const Vector3 lift = Vector3Normalize( c.m_up * 1.4f + up * 0.6f + Vector3{ 0, 0.8f, 0 } );
    // The faster, the lower and closer behind the sled: the ice rushes past right under the lens. The skeleton's
    // camera lower and closer (the athlete's head is a hand above the ice), the luge's higher: over the athlete's
    // head along the body to the feet.
    const float fast = clampf( ( m_v - 15.0f ) / 20.0f, 0.0f, 1.0f );
    const float behind = m_luge ? lerpf( 3.1f, 2.6f, fast ) : m_skeleton ? lerpf( 2.7f, 2.2f, fast ) : lerpf( 3.7f, 2.8f, fast );
    const float high = m_luge       ? lerpf( 1.9f, 1.5f, fast )
                       : m_skeleton ? lerpf( 0.85f, 0.62f, fast )
                                    : lerpf( 1.35f, 0.95f, fast );
    const Vector3 rideTarget = onIce( ahead, m_phi * 0.6f, 0.0f ) + Vector3{ 0, m_skeleton ? 0.25f : 0.5f, 0 };
    // The field of view opens with the speed (the lower graphics levels a little less: SpeedFeel.h).
    const float   tier = m_graphics >= 2 ? 1.0f : m_graphics == 1 ? 0.8f : 0.5f;
    const float   rideFov = ( m_skeleton ? 72.0f : 68.0f ) + 28.0f * tier * smooth01( ( m_v - 10.0f ) / 28.0f );
    // A place on a circle round the sled: from ahead (0) over its left (pi/2) to behind (pi), so far, so high;
    // never further out to the side than the lip (beyond it stand the start's arch, the light barriers, the rail
    // and the crowd).
    auto orbit = [&]( float a, float dist, float h ) {
        const float d = std::min( dist, 1.3f / std::max( std::sin( a ), 0.05f ) );
        return p + c.m_forward * ( std::cos( a ) * d ) + c.m_left * ( std::sin( a ) * d ) + lift * h;
    };
    Vector3 wantPos = orbit( Pi, behind, high ), wantTarget = rideTarget;
    float   wantFov = rideFov;

    // The start: a camera ahead and to the left, above the lip, sees the crew set and then sprinting, more and more
    // from the side as they run; once they jump in it swings round behind the sled (and stays there for the ride).
    const bool started = m_run == RunE::READY || m_run == RunE::PUSH || ( m_run == RunE::RIDE && m_swing < 1.0f );
    if ( started )
    {
        const bool  boarding = m_crew[crewCount() - 1].m_board > 0.0f || m_run == RunE::RIDE;
        if ( boarding && m_swing < 0.0f ) m_swing = 0.0f;
        if ( m_swing >= 0.0f ) m_swing = std::min( 1.0f, m_swing + dt / 1.2f );
        const float   along = smooth01( m_s / ( m_pushLength * 0.6f ) );
        const bool    single = m_luge || m_skeleton;
        const float   ahead0 = lerpf( single ? 3.6f : 5.8f, single ? 2.8f : 4.0f, along );
        const float   a0 = std::atan2( 1.25f, ahead0 ), d0 = std::hypot( 1.25f, ahead0 ), h0 = single ? 1.45f : 1.7f;
        // The crew's middle: between the pilot and the brakeman; the slider beside the sled; the luger on it.
        const Vector3 crew =
            p + fw * ( m_luge ? -0.05f : m_skeleton ? -0.15f : -0.75f ) + up * ( m_luge ? 0.45f : 0.55f );
        const float   k = smooth01( std::max( m_swing, 0.0f ) );
        wantPos = orbit( lerpf( a0, Pi, k ), lerpf( d0, behind, k ), lerpf( h0, high, k ) + 0.9f * std::sin( Pi * k ) );
        wantTarget = Vector3Lerp( crew, rideTarget, smooth01( ( k - 0.55f ) / 0.45f ) );   // the crew kept in view
        wantFov = lerpf( 48.0f, rideFov, k );
    }
    // Over the line: the camera swings from behind round to the front-left, to see the brake go on and the crew sit
    // up (the result comes up a little later).
    if ( m_run == RunE::FINISHED )
    {
        const float   k = smooth01( ( m_runTime - 0.25f ) / 1.1f );
        const Vector3 crew = p + fw * ( m_luge ? -0.1f : m_skeleton ? -0.3f : -0.5f ) + up * 0.6f;
        wantPos = orbit( lerpf( Pi, 0.36f, k ), lerpf( behind, m_luge || m_skeleton ? 3.4f : 4.4f, k ),
                         lerpf( high, m_luge || m_skeleton ? 1.5f : 1.8f, k ) + 0.9f * std::sin( Pi * k ) );
        wantTarget = Vector3Lerp( rideTarget, crew, k );
        wantFov = lerpf( rideFov, 50.0f, k );
    }
    if ( m_run == RunE::CRASHED && m_runTime > 1.5f )
    {
        // From up the channel onto the sled sliding on its flank and stopping (inside the channel, clear of its walls
        // and the crowd beyond); after a luge's crash on the athlete sliding and getting up beside it.
        Vector3 subject = p;
        float   along = m_s;
        if ( m_skeleton && m_crew[0].m_off )
        {
            subject = { m_crew[0].m_away.m12, m_crew[0].m_away.m13, m_crew[0].m_away.m14 };
            along = m_fall[0].centre().z;
        }
        const ChannelS back = at( std::max( 0.0f, along - 7.5f ) );
        wantPos = back.m_pos + back.m_up * ( back.m_radius + 1.1f );
        wantTarget = subject + Vector3{ 0.0f, 0.3f, 0.0f };
        wantFov = 46.0f;
    }
    const float rate = m_run == RunE::CRASHED ? 4.0f : 14.0f;
    ChaseWantS  want;
    want.m_pos = wantPos;
    want.m_target = wantTarget;
    want.m_fov = wantFov;
    want.m_rate = rate;
    want.m_posRate = rate;
    want.m_out = Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } );
    // The picture leans a little with the sled up the wall (not on the lower levels).
    want.m_bank = m_run == RunE::RIDE && !m_replay ? clampf( -m_phi * 0.10f * tier, -0.16f, 0.16f ) : 0.0f;
    if ( m_run == RunE::READY ) m_chase.reset();   // a cut to the start, not a sweep from where the last run ended
    m_chase.update( want, dt );
    // The runners rattle on the ice: a fine, quick shake that grows with the speed, a hard one at a wall (the chase
    // camera's own shake adds the knocks of the curves' entries and the walls).
    const float   s = ( 0.024f + 0.06f * m_bump ) * smooth01( ( m_v - 5.0f ) / 30.0f ) * ( m_graphics >= 1 ? 1.0f : 0.0f );
    const Vector3 shake = { s * std::sin( m_clock * 41.0f ), s * ( std::sin( m_clock * 53.0f + 1.0f ) + 0.5f * std::sin( m_clock * 89.0f ) ),
                            s * std::sin( m_clock * 29.0f ) };
    m_cam = m_chase.camera();
    m_cam.position = m_cam.position + shake;
    m_cam.target = m_cam.target + shake * 0.5f;
    if ( m_closeup && m_run != RunE::CRASHED && !m_replay )
    {
        // --closeup: close round the sled in its own frame (so it stays inside the channel up the walls), at the
        // crew's height, to look at the bodies from every side (--angle: from one side only: 0 behind, 90 the left,
        // 180 ahead); fixed to the sled, it keeps up at any speed.
        const float   a = m_closeAngle != 0.0f ? Pi - m_closeAngle * DegToRad : m_clock * 0.4f;
        const float   dist = m_luge || m_skeleton ? 2.3f : 3.4f;
        const float   d = std::min( dist, 1.25f / std::max( std::fabs( std::sin( a ) ), 0.05f ) );
        const Vector3 left = Vector3CrossProduct( up, fw );
        const Vector3 crew = p + fw * ( m_luge ? -0.1f : m_skeleton ? -0.2f : -0.6f ) + up * 0.35f;
        m_cam.position = crew + fw * ( std::cos( a ) * d ) + left * ( std::sin( a ) * d ) + up * ( m_luge || m_skeleton ? 0.95f : 0.8f );
        m_cam.target = crew;
        m_cam.up = up;
        m_cam.fovy = 56.0f;
    }
}

void Bob::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    // (The luge rocks a hand to and fro at its start handles: drawn there, the run starts where it stands.)
    const Matrix sm = m_replay ? m_replayFrame.m_m : MatrixMultiply( MatrixTranslate( 0.0f, 0.0f, m_rock ), sledMatrix() );
    const Vector3 up = { sm.m4, sm.m5, sm.m6 }, fwd = { sm.m8, sm.m9, sm.m10 };
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the ghost, the ice chips, the snow.
    auto scene = [&]( bool shadow )
    {
    // The sled with its crew; then the ghost's sled, see-through, with the crew as they sit now.
    auto sledWithCrew = [&]( const Matrix &at )
    {
        r.draw( m_sled, SurfaceE::PLAIN, at );
        // The push bars, pulled into the flanks once the pilot is aboard; the brake levers beside the brakeman,
        // hauled back after the line.
        if ( !m_skeleton )
            for ( int b = 0; b < 2; ++b )
            {
                const float  in = 0.3f * smooth01( m_barsIn );
                const Matrix slide = MatrixTranslate( ( b == 0 ? -0.77f : 0.77f ) * in, -0.64f * in, 0.0f );
                r.draw( m_bar[b], SurfaceE::PLAIN, MatrixMultiply( slide, at ) );
            }
        if ( !m_skeleton && !m_mono )   // (the monobob's pilot brakes alone: no brakeman's lever behind him)
            for ( float side : { -1.0f, 1.0f } )
            {
                const Matrix pivot = MatrixTranslate( side * BobLeverPivot.x, BobLeverPivot.y, BobLeverPivot.z );
                r.draw( m_lever, SurfaceE::PLAIN, MatrixMultiply( MatrixMultiply( MatrixRotateX( leverAngle() ), pivot ), at ) );
            }
        if ( !c.m_figure.ready() ) return;
        // The suits' second colour: white bands at the knees and caps on the fronts of the shoulders, the caps half
        // the suit's colour. The luger lies with the arms along the body, the fronts of the shoulders turned up to
        // the sky: there pale red caps would look like bare skin, so the luger's second colour is the suit's own,
        // darker - darker shoulders, the knee bands dark.
        r.setSuit( m_suit, m_luge ? scaleColor( m_suit, 0.5f ) : Color{ 246, 246, 248, 255 }, { 40, 40, 46, 255 } );
        for ( int who = 0; who < crewCount(); ++who )
        {
            const CrewS &cm = m_crew[who];
            if ( cm.m_bones.empty() ) continue;
            const SkinModel &m = c.m_figure.body( cm.m_body );
            const Matrix     world = cm.m_off ? cm.m_away : MatrixMultiply( cm.m_local, at );
            // The start number on the bib (not in the shadow map: it needs no colours).
            const int bib = m_race.racerOf( m_human ) + 1;
            for ( int i = 0; i < m.m_body.meshCount; ++i )
            {
                if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
                const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
                if ( r.inShadowPass() )
                    r.drawSkinned( m.m_body.meshes[i], material, cm.m_bones.data(), static_cast<int>( cm.m_bones.size() ), world );
                else
                    r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, bib, "", cm.m_body == 1 ), cm.m_bones.data(),
                                   static_cast<int>( cm.m_bones.size() ), world );
            }
            r.draw( m_collar, SurfaceE::PLAIN, MatrixMultiply( cm.m_neckAt, world ), m_suit );
            const Matrix helmet = MatrixMultiply( cm.m_helmetAt, world );
            r.draw( c.m_figure.helmet(), SurfaceE::HELMET, helmet, m_helmet );
            r.draw( m_visor, SurfaceE::PLAIN, helmet );   // (in the helmet's own frame)
        }
    };
    // Near to far, the open ground and the ice last: what the sled, the walls, the stands and the trees cover is then
    // never shaded (early depth test; at the start, with the stands beside the camera, that was the 99th percentile).
    sledWithCrew( sm );
    r.draw( m_walls, SurfaceE::BUILT );
    r.draw( m_start, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    r.draw( m_trees, SurfaceE::TREE );
    if ( m_resort )
    {
        // The villages are far from most of the track: they are drawn while the sled is within sight of them (the shadow,
        // mirror and television passes only when it is quite near).
        const Vector3 sp = { sm.m12, sm.m13, sm.m14 };
        const float   reach = shadow ? 220.0f : 1100.0f;
        if ( std::hypot( sp.x - m_zoneFinish.x, sp.z - m_zoneFinish.z ) < reach ) m_dressFinish.draw( r );
        if ( std::hypot( sp.x - m_zoneStart.x, sp.z - m_zoneStart.z ) < reach ) m_dressStart.draw( r );
    }
    m_fans.draw( r, c.m_figure );
    m_people.draw( r, c.m_figure );
    m_tv.draw( r );
    r.draw( m_ground, SurfaceE::SNOW );
    r.draw( m_ice, SurfaceE::ICE );
    if ( shadow ) return;
    GhostFrameS g;
    if ( m_ghostOn && !m_replay && m_run == RunE::RIDE && m_best.at( m_time, g ) )
    {
        r.setGhost( true );
        sledWithCrew( g.m_m );
        r.setGhost( false );
    }
    // Ice chips from the runners: small bright glints in a little haze of ice dust.
    beginPuffs();
    const Vector3 sunTo = Vector3Normalize( m_light.m_sunDir );
    for ( const SparkS &s : m_sparks )
        if ( Vector3Distance( s.m_pos, m_cam.position ) > 1.8f )
        {
            const float life = clampf( s.m_life * 4.0f, 0.0f, 1.0f );
            if ( s.m_size > 0.0f )
            {
                // Shaved ice from the brake: soft white puffs that grow as they drift and thin out.
                const float fade = clampf( s.m_life * 2.5f, 0.0f, 1.0f );
                drawPuff( m_cam, s.m_pos, s.m_size * ( 1.0f + 1.5f * std::max( 0.0f, 0.8f - s.m_life ) ),
                          { 244, 248, 255, static_cast<unsigned char>( fade * 150.0f ) }, sunTo );
                continue;
            }
            drawPuff( m_cam, s.m_pos, 0.05f, { 245, 250, 255, static_cast<unsigned char>( life * 255.0f ) }, sunTo );
            drawPuff( m_cam, s.m_pos, 0.22f, { 225, 238, 255, static_cast<unsigned char>( life * 45.0f ) }, sunTo );
        }
    endPuffs();
    if ( !shadow )
    {
        m_iceFx.setQuality( c.m_settings.m_graphics );
        m_iceFx.draw( m_cam, m_light );
        m_snowfall.draw( m_cam );
    }
    };
    // Each track its own mountains: the forest gorge before the foothills, the sunset track under glaciers, the
    // night tracks in the north and the Alps, the driving snow below rock towers, the sunny one above a valley.
    static constexpr int Panoramas[] = { P_PREALPS, P_ALPINE, P_NORDIC, P_DOLOMITES, P_VALLEY, P_ALPINE };
    if ( m_resort )
        r.setPanorama( m_resort->m_panorama, m_panoramaY, m_resort->m_panoramaTurn );
    else
        r.setPanorama( Panoramas[m_index % 6], m_panoramaY, 0.9f * m_index );
    r.shadowPass( Vector3{ sm.m12, sm.m13, sm.m14 } + fwd * 8.0f, 40.0f, m_light, [&]() { scene( true ); } );
    r.reflectionPass( m_replay ? m_replayCam : m_cam, Vector3{ sm.m12, sm.m13, sm.m14 } - up * 0.02f, up, m_light,
                      m_clock, [&]() { scene( true ); }, 16.0f );
    m_tv.capture( r, m_replay ? m_replayCam : m_cam, { sm.m12, sm.m13, sm.m14 }, m_light, m_clock,
                  [&]() { scene( true ); } );
    r.setReplay( m_replay );
    r.begin( m_replay ? m_replayCam : m_cam, m_light, m_clock );
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z );
    r.setShadow( Vector3{ sm.m12, sm.m13, sm.m14 } + up * 0.4f, fwd, { 1.5f, 0.5f }, 0.5f );
    // The ice's near field streams past with the speed (scratches along the channel), the edges of the picture smear: both
    // by the graphics level (none on the lowest).
    if ( !m_replay && ( m_run == RunE::RIDE || m_run == RunE::FINISHED ) && m_graphics >= 1 )
        r.setSnowStreaks( snowStreaks( m_v, 8.0f, 30.0f ) );
    scene( false );
    if ( !m_replay && ( m_run == RunE::RIDE || m_run == RunE::FINISHED ) )
        r.setMotionBlur( speedBlur( m_v, 12.0f, 34.0f, 0.55f ) * ( m_graphics >= 2 ? 1.0f : m_graphics == 1 ? 0.6f : 0.0f ) );
    // The super slow motion round the finish line smears what moves.
    if ( m_replay && m_graphics >= 1 ) r.setMotionBlur( m_director.blur( m_replayT ) );
    r.end();
    if ( m_replay )
    {
        drawReplayBadge( c.m_ui, actionName( c.m_gamepad, c.m_settings ) + L( ": zur\xC3\xBC" "ck", ": back" ) + "    " +
                                     cameraName( c.m_gamepad, c.m_settings ) + L( ": Kamera", ": camera" ) );
        return;
    }
    drawHud( c );
}

void Bob::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color accent = { 255, 196, 40, 255 }, bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float best = c.m_settings.best( kind(), m_spec.key() ).m_time;
    const Color good = goodColor();
    ui.panel( { 24 * s, 24 * s, 400 * s, 84 * s }, glass );
    ui.text( std::string( m_doubles ? L( "Doppelsitzer \xC2\xB7 ", "Doubles luge \xC2\xB7 " ) : m_luge ? L( "Rodeln \xC2\xB7 ", "Luge \xC2\xB7 " )
                          : m_skeleton ? "Skeleton \xC2\xB7 " : m_mono ? "Monobob \xC2\xB7 " : "Bob \xC2\xB7 " ) + m_spec.m_name, 40 * s, 32 * s,
             28 * s, ink );
    std::string sub = runName( m_runIndex );
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    if ( best > 0.0f ) sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceTime( best );
    // The drill: its name instead of the run; its tries in a list (after the tenth the summary instead).
    const std::string drillName = std::string( L( "Training: Start ", "Training: start " ) ) + "\xC3\x97" "10";
    if ( m_drill ) sub = drillName;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );
    const bool summary = m_drill && m_run == RunE::READY && m_drillSeries.full();
    if ( m_drill && !summary )
        drawDrillList( ui, 24 * s, 120 * s, 400 * s, L( "Startzeiten", "Start times" ), m_drillSeries, m_drillLook >= 0.0f );
    if ( summary )
    {
        const DrillTryS  &top = m_drillSeries.tries()[m_drillSeries.best( true )];
        const std::string back = c.m_gamepad ? "B" : "Esc";
        drawDrillSummary( ui, drillName, m_drillSeries, std::string( L( "Bester Versuch: ", "Best try: " ) ) + top.m_text,
                          std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_drillSeries.mean(), 2 ) + " s",
                          std::string( L( "Alle Schritte im Takt: ", "Every push on the beat: " ) ) + std::to_string( m_drillSeries.perfect() ) +
                              L( " von ", " of " ) + std::to_string( DrillTries ),
                          act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ) );
        return;
    }
    ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
    ui.text( raceTime( m_time ), w - 134 * s, 30 * s, 48 * s, ink, AlignE::CENTER );
    if ( m_ghostGapOk && m_run == RunE::RIDE )
    {
        // The gap to the ghost.
        ui.panel( { w - 244 * s, 100 * s, 220 * s, 44 * s }, glass );
        ui.text( ( !m_ghostFrom.empty() ? ghostLabel( m_ghostFrom ) : std::string( m_ghostMine ? L( "Bestlauf ", "Best run " ) : L( "Computer ", "Computer " ) ) ) +
                     number( m_ghostGap, 2, true ),
                 w - 134 * s, 106 * s, 26 * s, m_ghostGap < 0.005f ? good : bad, AlignE::CENTER );
    }
    if ( m_run == RunE::RIDE || m_run == RunE::FINISHED )
    {
        ui.text( number( m_v * 3.6f, 0 ) + " km/h", w * 0.5f - 90 * s, h - 70 * s, 40 * s, ink, AlignE::CENTER );
        ui.text( number( m_g, 1 ) + " g", w * 0.5f + 110 * s, h - 70 * s, 40 * s, m_g > 4.0f ? accent : ink, AlignE::CENTER );
        const ChannelS ch = at( m_s );
        if ( ch.m_number > 0 )
            ui.text( std::string( L( "Kurve ", "Curve " ) ) + std::to_string( ch.m_number ), w * 0.5f, 40 * s, 30 * s, dim,
                     AlignE::CENTER );
        if ( m_startTime > 0.0f && m_time - m_startTime < 3.0f )
            ui.text( std::string( L( "Startzeit ", "Start time " ) ) + number( m_startTime, 2 ) + " s", w * 0.5f, h * 0.34f,
                     34 * s, accent, AlignE::CENTER );
    }
    if ( m_run == RunE::PUSH )
    {
        // The push: one slim panel low down (the crew's sprint is to be seen): what to do, the ring closing round the button
        // at the beat of the next stride (quicker as the sled gets faster), the verdict, the speed.
        const CueWindowS win = cueWindow( m_difficulty );
        const float      T = pushBeat();
        const Vector2    mid = { w * 0.5f - 130 * s, h - 92 * s };
        ui.panel( { w * 0.5f - 320 * s, h - 170 * s, 640 * s, 130 * s }, glass );
        if ( m_verdict != CueVerdictE::NONE && m_verdictAge < 1.1f ) drawCueVerdict( ui, m_verdict, m_verdictAge, w * 0.5f, h - 206 * s, s );
        ui.text( m_luge       ? act + L( " im Takt: paddeln", " in the rhythm: paddle" )
                 : m_skeleton ? act + L( " im Laufschritt-Takt: anlaufen", " in the running rhythm: sprint" )
                              : act + L( " im Laufschritt-Takt: anschieben", " in the running rhythm: push" ),
                 w * 0.5f, h - 164 * s, 26 * s, accent, AlignE::CENTER );
        drawCueGlyph( ui, mid, s, act, T - m_sincePush < win.m_lead, 84.0f );
        CueS cue;
        cue.m_centre = mid;
        cue.m_scale = s;
        cue.m_until = T - m_sincePush;
        cue.m_lead = std::min( win.m_lead, T * 0.95f );
        cue.m_perfect = win.m_perfect;
        cue.m_late = win.m_good;
        drawCue( cue );
        ui.text( std::string( L( "Nicht schneller: ", "No faster: " ) ) + L( "ein Tipp pro Schritt", "one tap a stride" ), mid.x + 190 * s,
                 mid.y - 22 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( number( m_v * 3.6f, 0 ) + " km/h", mid.x + 190 * s, mid.y + 6 * s, 34 * s, ink, AlignE::CENTER );
    }
    if ( m_run == RunE::RIDE && ( ( !c.m_launch.m_demo && !m_stick ) || c.m_launch.m_debug ) && !m_drill && !m_cues.empty() )
    {
        // The curves' cue: the pilot steers, the player gives the moment. The ring closes round the button before each
        // curve; its arrow shows which way the curve turns.
        const CueWindowS win = cueWindow( m_difficulty );
        const Vector2    mid = { w * 0.5f, h - 150 * s };
        const bool       pending = m_cueNext < static_cast<int>( m_cues.size() ) && m_cueUntil < 2.6f;
        DrawRectangleRounded( { mid.x - 150 * s, mid.y - 44 * s, 300 * s, 88 * s }, 0.3f, 8, { 10, 18, 34, static_cast<unsigned char>( pending ? 170 : 90 ) } );
        drawCueGlyph( ui, mid, s, act, pending && m_cueUntil < win.m_lead, 84.0f );
        if ( pending )
        {
            CueS cue;
            cue.m_centre = mid;
            cue.m_scale = s;
            cue.m_until = m_cueUntil;
            cue.m_lead = win.m_lead;
            cue.m_perfect = win.m_perfect;
            cue.m_late = win.m_good;
            drawCue( cue );
            const BobCueS &next = m_cues[m_cueNext];
            const float    side = next.m_side > 0.0f ? -1.0f : 1.0f, q = 9.0f * s;   // a left curve: the arrow to the left
            DrawTriangle( { mid.x + side * 128 * s, mid.y }, { mid.x + side * 114 * s, mid.y + q }, { mid.x + side * 114 * s, mid.y - q }, ink );
            ui.text( std::string( L( "Kurve ", "Curve " ) ) + std::to_string( next.m_number ), mid.x - side * 100 * s, mid.y - 12 * s, 20 * s, dim,
                     AlignE::CENTER );
        }
        if ( m_verdict != CueVerdictE::NONE && m_verdictAge < 1.1f ) drawCueVerdict( ui, m_verdict, m_verdictAge, mid.x, mid.y - 84 * s, s );
    }
    if ( m_run == RunE::READY )
    {
        ui.panel( { w * 0.5f - 320 * s, h - 236 * s, 640 * s, 176 * s }, glass );
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        ui.text( who + act + L( ": Start", ": start" ), w * 0.5f, h - 222 * s, 32 * s, ink, AlignE::CENTER );
        if ( m_drill )
        {
            ui.text( L( "Training: nur der Start, zehnmal \xE2\x80\x93 die Startzeit \xC3\xBC" "ber die Anschubstrecke z\xC3\xA4hlt.",
                        "Training: only the start, ten times \xE2\x80\x93 the time over the push stretch counts." ),
                     w * 0.5f, h - 172 * s, 22 * s, dim, AlignE::CENTER );
            ui.text( L( "Perfekt: jeder Tipp, wenn der Ring sich schlie\xC3\x9Ft \xE2\x80\x93 nicht schneller dr\xC3\xBC" "cken.",
                        "Perfect: every tap as the ring closes \xE2\x80\x93 don't press faster." ),
                     w * 0.5f, h - 140 * s, 20 * s, dim, AlignE::CENTER );
        }
        else if ( m_stick )
        {
            ui.text( ( c.m_gamepad ? std::string( L( "Stick oder ", "Stick or " ) ) + triggerName( false ) + "/" + triggerName( true )
                                   : std::string( L( "Pfeile links/rechts", "Arrows left/right" ) ) ) +
                         L( ": sanft gegen das Schaukeln lenken, nicht dagegen k\xC3\xA4mpfen.", ": steer gently against the rocking, don't fight it." ),
                     w * 0.5f, h - 172 * s, 22 * s, dim, AlignE::CENTER );
            ui.text( m_skeleton ? L( "Schaukeln und Bandenkontakt kosten Zeit.", "Rocking and touching the walls cost time." )
                                : L( "Schaukeln kostet Zeit \xE2\x80\x93 zu hoch \xC3\xBC" "ber die Kante kippt der Bob.",
                                     "Rocking costs time \xE2\x80\x93 too high over the lip and the bob tips over." ),
                     w * 0.5f, h - 140 * s, 20 * s, dim, AlignE::CENTER );
        }
        else
        {
            ui.text( act + L( ": vor jeder Kurve tippen, wenn sich der Ring schlie\xC3\x9Ft \xE2\x80\x93 das h\xC3\xA4lt die Linie ruhig.",
                              ": tap before each curve as the ring closes \xE2\x80\x93 that keeps the line calm." ),
                     w * 0.5f, h - 172 * s, 22 * s, dim, AlignE::CENTER );
            ui.text( m_skeleton ? L( "Schaukeln und Bandenkontakt kosten Zeit; der Stick lenkt zus\xC3\xA4tzlich.",
                                     "Rocking and touching the walls cost time; the stick steers on top." )
                                : L( "Schaukeln kostet Zeit \xE2\x80\x93 zu hoch \xC3\xBC" "ber die Kante kippt der Bob.",
                                     "Rocking costs time \xE2\x80\x93 too high over the lip and the bob tips over." ),
                     w * 0.5f, h - 140 * s, 20 * s, dim, AlignE::CENTER );
        }
        const float lead = m_race.leaderAfter( m_runIndex );
        if ( lead > 0.0f && !m_drill )
            ui.text( std::string( L( "Zu schlagen nach dem ", "To beat after " ) ) +
                         ( language() == LangE::EN ? L( "Lauf ", "run " ) + std::to_string( m_runIndex + 1 ) : runName( m_runIndex ) ) + ": " + raceClock( lead ),
                     w * 0.5f, h - 104 * s, 24 * s, accent, AlignE::CENTER );
    }
    if ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime > panelAt() )
    {
        const float pw = 420 * s, tw = 580 * s, gap = 24 * s, ph = 470 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = h * 0.5f - ph * 0.5f, cx = px + pw * 0.5f;
        const TvReveal reveal( "bob:run", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        if ( m_players > 1 ) ui.text( Race::humanName( m_human, m_players ), cx, py + 16 * s, 26 * s, dim, AlignE::CENTER );
        const int me = m_race.racerOf( m_human );
        if ( m_run == RunE::CRASHED )
        {
            ui.text( L( "Gest\xC3\xBCrzt", "Crashed" ), cx, py + 60 * s, 52 * s, bad, AlignE::CENTER );
            ui.text( m_skeleton ? L( "Zu hart in die Kante \xE2\x80\x93 vom Schlitten geworfen.",
                                     "Too hard into the lip \xE2\x80\x93 thrown off the sled." )
                                : L( "Zu hoch \xC3\xBC" "ber die Kante \xE2\x80\x93 der Bob ist gekippt.",
                                     "Too high over the lip \xE2\x80\x93 the bob tipped over." ),
                     cx, py + 134 * s, 20 * s, dim, AlignE::CENTER );
        }
        else if ( me >= 0 )
        {
            const RacerS &r = m_race.field()[me];
            ui.text( runName( m_runIndex ) + "  " + raceClock( m_time ), cx, py + 54 * s, 40 * s,
                     ink, AlignE::CENTER );
            ui.text( std::string( "Start " ) + number( m_startTime, 2 ) + " s  \xC2\xB7  " + number( m_maxSpeed * 3.6f, 1 ) +
                         " km/h  \xC2\xB7  " + number( m_maxG, 1 ) + " g",
                     cx, py + 106 * s, 20 * s, dim, AlignE::CENTER );
            if ( m_race.done( me ) == 2 && r.m_runs[0] > 0.0f && r.m_runs[1] > 0.0f )
            {
                ui.text( std::string( L( "Gesamt ", "Total " ) ) + raceClock( r.m_runs[0] + r.m_runs[1] ), cx, py + 146 * s,
                         44 * s, m_newBest ? accent : ink, AlignE::CENTER );
                if ( m_newBest ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, py + 204 * s, 24 * s, accent, AlignE::CENTER );
            }
            const int place = m_race.place( m_human );
            if ( place > 0 )
            {
                static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
                static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
                std::string line = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
                if ( place <= 3 && m_race.finished() ) line += "  \xC2\xB7  " + std::string( L( medalDe[place - 1], medalEn[place - 1] ) );
                ui.text( line, cx, py + 246 * s, 34 * s, place <= 3 ? accent : ink, AlignE::CENTER );
            }
        }
        m_race.draw( ui, { px + pw + gap, py, tw, ph },
                     m_race.finished() ? L( "Ergebnis", "Result" )
                                       : std::string( L( "Stand nach dem ", "After run " ) ) + std::to_string( std::max( m_race.run(), 1 ) ) +
                                             L( ". Lauf", "" ) );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        std::string       next;
        if ( m_race.finished() )
            next = ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" ) );
        else if ( m_players > 1 && m_race.humanUp() != m_human )
            next = act + ": " + Race::humanName( m_race.humanUp(), m_players ) + L( " ist dran", "'s turn" );
        else
            next = act + ": " + runName( m_race.run() );
        if ( !m_tape.empty() ) next += "    " + cameraName( c.m_gamepad, c.m_settings ) + L( ": Zeitlupe", ": replay" );
        drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 26 * s );
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The people at the edge.

float Bob::deckY( float x, float z ) const
{
    // Along the start straight (its line goes on backwards before the ice), the side's lip a little lower.
    const ChannelS c0 = at( 0.0f );
    const Vector3  f = Vector3Normalize( Vector3{ c0.m_forward.x, 0.0f, c0.m_forward.z } );
    const Vector3  d = { x - c0.m_pos.x, 0.0f, z - c0.m_pos.z };
    const float    s = Vector3DotProduct( d, f );
    const ChannelS c = at( clampf( s, 0.0f, 60.0f ) );
    const float    side = Vector3DotProduct( d, Vector3{ c0.m_left.x, 0.0f, c0.m_left.z } ) >= 0.0f ? 1.0f : -1.0f;
    const Vector3  lip = onIce( c, side * ( side > 0.0f ? c.m_topLeft : c.m_topRight ), 0.0f );
    return lip.y + c.m_forward.y * std::min( s, 0.0f ) - 0.08f;
}

void Bob::placePeople()
{
    // On the deck between the lip and the rail (the crowd stands behind it): the starter beside the gate, a coach a
    // few metres down on the other side, another where the crew jumps in.
    m_people.clear();
    m_people.setGround( []( const void *b, float x, float z ) { return static_cast<const Bob *>( b )->deckY( x, z ); }, this );
    auto beside = [this]( float s, float side )
    {
        const ChannelS c = at( std::max( s, 0.0f ) );
        const float    top = side > 0.0f ? c.m_topLeft : c.m_topRight;
        const Vector3  out = Vector3Normalize( Vector3{ c.m_left.x, 0.0f, c.m_left.z } ) * side;
        return onIce( c, side * top, 0.0f ) + c.m_forward * std::min( s, 0.0f ) + out * 0.75f;
    };
    const Color    red = { 200, 40, 44, 255 }, blue = { 30, 70, 150, 255 };
    const unsigned seed = m_spec.m_seed;
    const Vector3  gate = at( 0.0f ).m_pos;
    m_people.add( SidelineE::STARTER, beside( 1.2f, 1.0f ), gate, 3u + seed, red );
    m_people.add( SidelineE::COACH, beside( 7.0f, -1.0f ), at( 3.0f ).m_pos, 5u + seed, blue );
    m_people.add( SidelineE::COACH, beside( 30.0f, 1.0f ), at( 20.0f ).m_pos, 6u + seed, blue );
}

}   // namespace coldgold
