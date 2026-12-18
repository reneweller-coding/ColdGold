/**
 * @file Jumper.cpp
 * @brief One jump: inrun, take-off, flight, landing, outrun.
 * @author Rene Weller
 */
#include "Jumper.h"

#include "Career.h"

#include "Physics.h"
#include "Tumble.h"

namespace coldgold
{

namespace
{

constexpr float BalanceRate = 2.0f;      ///< how fast the stick moves the balance (1/s)
constexpr float TiltRate = 1.9f;         ///< how fast the stick moves the tilt in the air (1/s)
constexpr float TakeoffSpin = 0.45f;     ///< decay of the take-off's roll (s)
constexpr float LateTakeoff = 0.20f;     ///< after the edge the jump is missed (s)
constexpr float MinLandingAir = 0.45f;   ///< the landing button counts after this much air (s)
constexpr float HoldArms = 0.8f;         ///< by releasing: the button still held from the start arms after this (s)

// The perfect take-off window is 13, 8 and 4 frames wide at 60 frames a second (and the beginners get the last
// moments before the edge in slow motion besides, see Game::updateJump).
const DifficultyS Difficulties[DifficultyCount] = {
    // name        perfect sigma  restore instab turb  track wind  landing timing landing
    { "Einsteiger", 0.110f, 0.200f, 2.0f, 0.15f, 0.55f, 0.55f, 0.6f, 1.25f, true, true },
    { "Normal", 0.065f, 0.110f, 1.4f, 0.40f, 0.90f, 0.90f, 1.0f, 1.00f, true, true },
    { "Profi", 0.032f, 0.060f, 0.7f, 0.65f, 1.25f, 1.25f, 1.3f, 0.90f, false, false },
};

/**
 * @brief One step of an Ornstein-Uhlenbeck process (mean-reverting noise).
 * @param[in,out] x      the value
 * @param[in]     tau    correlation time (s)
 * @param[in]     sigma  standard deviation
 * @param[in]     dt     step (s)
 * @param[in,out] rng    randomness
 */
void ou( float &x, float tau, float sigma, float dt, Rng &rng )
{
    x += -x / tau * dt + sigma * std::sqrt( 2.0f * dt / tau ) * rng.normal();
}

}   // namespace

const DifficultyS &difficulty( int index )
{
    const int i = std::clamp( index, 0, DifficultyCount - 1 );
    // A career's take-off skill widens the perfect window (a copy per difficulty, so a jumper's pointer stays valid).
    const float widen = careerBoost().m_takeoff;
    if ( widen == 1.0f ) return Difficulties[i];
    static DifficultyS boosted[DifficultyCount];
    boosted[i] = Difficulties[i];
    boosted[i].m_takeoffPerfect *= widen;
    return boosted[i];
}

void Jumper::reset( const Hill &hill, const DifficultyS &diff, unsigned seed )
{
    *this = Jumper();
    m_hill = &hill;
    m_diff = &diff;
    m_rng.reseed( seed );
    m_phase = PhaseE::GATE;
    m_pos = hill.inrunAt( 0.0f ).m_pos;
    m_pose.m_sit = 1.0f;
    m_pose.m_skiPitch = -hill.spec().m_inrunAngle * DegToRad;
}

void Jumper::start()
{
    if ( m_phase != PhaseE::GATE ) return;
    m_phase = PhaseE::INRUN;
    m_phaseTime = 0.0f;
    m_runSpeed = 1.0f;   // the push-off from the bar
    m_startU = m_u;
}

void Jumper::setGate( float u )
{
    if ( m_phase != PhaseE::GATE ) return;
    m_u = std::clamp( u, 0.0f, 0.5f * m_hill->inrunLength() );
    m_pos = m_hill->inrunAt( m_u ).m_pos;
}

void Jumper::startNearEdge( float seconds )
{
    if ( m_phase != PhaseE::GATE ) return;
    start();
    // The clean run once to the snow tells when the edge comes; up to where this one stops it is the very same run
    // (the same inputs, the same disturbances).
    Jumper probe = *this;
    probe.runAhead( 1e9f );
    runAhead( probe.m_edgeTime - seconds );
}

void Jumper::startInFlight( float seconds )
{
    if ( m_phase != PhaseE::GATE ) return;
    start();
    Jumper probe = *this;
    probe.runAhead( 1e9f );
    runAhead( probe.m_time - seconds );   // the probe stopped in the snow
}

void Jumper::runAhead( float until )
{
    Wind calm;
    calm.setSteady( 0.0f );
    const bool release = m_byRelease;
    m_byRelease = false;   // the clean jump presses
    while ( m_time + 0.5f * PhysicsStep < until && ( m_phase == PhaseE::INRUN || m_phase == PhaseE::FLIGHT ) )
    {
        JumpInputS in;
        if ( m_phase == PhaseE::INRUN )
        {
            in.m_balance = clampf( -3.0f * m_balance, -1.0f, 1.0f );
            in.m_action = timeToEdge() <= -TakeoffBestOffset;
        }
        else if ( m_tookOff )
        {
            in.m_posture = 1.0f;
            in.m_balance = clampf( -( 3.6f * m_tilt + 0.4f * m_tiltRate ), -1.0f, 1.0f );
        }
        step( in, calm );
    }
    m_byRelease = release;
}

float Jumper::timeToEdge() const
{
    if ( m_phase != PhaseE::INRUN ) return 0.0f;
    return ( m_hill->inrunLength() - m_u ) / std::max( m_runSpeed, 0.1f );
}

float Jumper::heightAboveGround() const
{
    if ( m_phase != PhaseE::FLIGHT ) return 0.0f;
    return m_pos.y - m_hill->groundY( m_pos.x );
}

float Jumper::timeToImpact() const
{
    if ( m_phase != PhaseE::FLIGHT ) return 0.0f;
    const float h = heightAboveGround();
    const float slope = std::tan( m_hill->groundAngle( m_pos.x ) );
    const float closing = -( m_vel.y + m_vel.x * slope );   // how fast the gap shrinks
    if ( closing < 0.05f ) return 99.0f;
    return h / closing;
}

void Jumper::step( const JumpInputS &in, const Wind &wind )
{
    const float dt = PhysicsStep;
    if ( m_phase != PhaseE::GATE ) m_time += dt;
    m_phaseTime += dt;
    switch ( m_phase )
    {
    case PhaseE::GATE: break;

    case PhaseE::INRUN:
    {
        // The track shakes more the faster it goes and pushes the balance off; its grooves pull the skis back to the
        // middle, and the stick helps.
        const float sigma = 0.55f * m_diff->m_trackNoise * clampf( m_runSpeed / 24.0f, 0.2f, 1.2f );
        ou( m_trackNoise, 0.40f, sigma, dt, m_rng );
        m_balance += ( -m_diff->m_restore * m_balance + m_trackNoise + in.m_balance * BalanceRate ) * dt;
        m_balance = clampf( m_balance, -1.0f, 1.0f );
        m_steer = in.m_balance;
        float friction = TrackFriction * careerBoost().m_glide * ( 1.0f + 2.0f * m_balance * m_balance );   // a career's wax
        if ( std::fabs( m_balance ) > 0.995f ) friction *= 3.0f;   // out of the track
        const InrunPointS p = m_hill->inrunAt( m_u );
        // The inrun lies in the lee of the hill: little of the wind reaches it.
        const float acc = slopeAccel( m_runSpeed, p.m_angle, p.m_curvature, friction, TuckDragArea,
                                      WindEffect * wind.headAt( p.m_pos.x ) );
        m_runSpeed = std::max( 0.5f, m_runSpeed + acc * dt );
        m_u += m_runSpeed * dt;
        m_balanceSum += std::fabs( m_balance ) * dt;
        m_lateral = -0.12f * m_balance;
        // The take-off: the press, or with the option the release (followed in every step).
        const bool jump = m_byRelease ? released( in, dt ) : in.m_action;
        if ( jump && !m_pressed )
        {
            m_pressed = true;
            m_pressTime = m_time;
        }
        const InrunPointS q = m_hill->inrunAt( m_u );
        m_pos = q.m_pos;
        m_vel = Vector2{ std::cos( q.m_angle ), -std::sin( q.m_angle ) } * m_runSpeed;
        if ( m_u >= m_hill->inrunLength() )
        {
            const float over = m_u - m_hill->inrunLength();
            m_edgeTime = m_time - over / m_runSpeed;
            m_report.m_inrunSpeed = m_runSpeed;
            m_report.m_balanceError = m_balanceSum / std::max( m_phaseTime, 0.1f );
            const float alpha = m_hill->spec().m_tableAngle * DegToRad;
            m_vel = Vector2{ std::cos( alpha ), -std::sin( alpha ) } * m_runSpeed;
            m_pos = m_vel * ( over / m_runSpeed );
            m_phase = PhaseE::FLIGHT;
            m_phaseTime = 0.0f;
            if ( m_pressed )
                takeOff( m_pressTime - m_edgeTime, false );
            else
                m_pending = true;
        }
        break;
    }

    case PhaseE::FLIGHT:
    {
        if ( m_pending )
        {
            const float late = m_time - m_edgeTime;
            if ( m_byRelease ? released( in, dt ) : in.m_action )
                takeOff( late, false );
            else if ( late > LateTakeoff )
                takeOff( late, true );
        }
        float landing = 0.0f;
        if ( m_tookOff )
        {
            const float since = m_time - m_takeoffTime;
            // The stick pulled back opens the V (half pulled, half as fast); once open it stays.
            const float pull = clampf( in.m_posture, 0.0f, 1.0f );
            if ( pull > 0.05f && m_vOpen < 1.0f )
            {
                m_vOpen = std::min( 1.0f, m_vOpen + pull * dt / VOpenTime );
                if ( m_vOpen >= 1.0f ) m_report.m_vOpenTime = since;
            }
            // The take-off leaves the body rolling to a side; gusts and the flight's own unrest tip it further. The
            // stick left/right holds it level.
            const float drift = m_drift0 * std::exp( -since / TakeoffSpin );
            ou( m_tiltNoise, 0.55f, 0.42f * m_diff->m_turbulence, dt, m_rng );
            const float push = 0.30f * wind.gust();
            m_steer = in.m_balance;
            m_gust = push;
            m_tiltRate = in.m_balance * TiltRate + drift + m_diff->m_instability * m_tilt + m_tiltNoise + push;
            m_tilt = clampf( m_tilt + m_tiltRate * dt, -MaxPosture, MaxPosture );
            if ( in.m_action && since > MinLandingAir && !m_landPressed )
            {
                m_landPressed = true;
                m_landPressTime = m_time;
            }
            if ( m_landPressed ) m_landBlend = std::min( 1.0f, m_landBlend + dt / 0.25f );
            landing = m_landBlend;
            m_tiltSum += std::fabs( m_tilt ) * dt;
            m_report.m_postureMax = std::max( m_report.m_postureMax, std::fabs( m_tilt ) );
            if ( std::fabs( m_tilt ) > BrokenPosture ) m_report.m_brokenTime += dt;
        }
        // Before the jump is made the jumper is still crouched: poor lift.
        const AeroS   aero = m_tookOff ? flightAero( m_vOpen, m_tilt, landing ) : flightAero( 0.0f, 0.0f, 0.0f );
        const float   head = wind.headAt( m_pos.x );
        const float   slope = m_pos.x > 0.0f ? m_hill->groundAngle( m_pos.x ) : 0.0f;
        const Vector2 acc = flightAccel( m_vel, slopeWind( head, slope ), aero );
        m_vel = m_vel + acc * dt;
        m_pos = m_pos + m_vel * dt;
        m_windSum += head * dt;
        // A tilted body turns part of its lift sideways: the jumper drifts towards the low side.
        const float flow = Vector2Length( m_vel );
        const float bank = m_tookOff ? std::sin( m_tilt * TiltAngle ) : 0.0f;
        const float sideLift = 0.5f * AirDensity * flow * flow * aero.m_lift / JumperMass * bank;
        m_lateralVel += ( sideLift + wind.side() * 0.06f - m_lateralVel * 0.6f ) * dt;
        const float room = std::max( 1.0f, 0.5f * m_hill->widthAt( std::max( 0.0f, distanceNow() ) ) - 1.5f );
        m_lateral = clampf( m_lateral + m_lateralVel * dt, -room, room );
        m_report.m_maxHeight = std::max( m_report.m_maxHeight, heightAboveGround() );
        if ( m_pos.x > 1.0f && m_pos.y <= m_hill->groundY( m_pos.x ) ) touchDown();
        break;
    }

    case PhaseE::OUTRUN:
    case PhaseE::FALLEN:
    {
        const bool  fallen = m_phase == PhaseE::FALLEN;
        const float angle = m_hill->angleAtDistance( m_along );
        const float curvature = std::max( 0.0f, m_hill->curvatureAtDistance( m_along ) );
        float       acc = slopeAccel( m_runSpeed, angle, curvature, fallen ? 0.32f : SnowFriction,
                                      fallen ? 0.8f : StandDragArea, wind.headAt( m_pos.x ) );
        // Braking in the outrun: a snowplough once the slope is flat; at the end of a flat outrun hard. Where the
        // outrun climbs a counter hill, the hill does the rest (and the end of the profile is the last resort).
        const bool climbs = m_hill->spec().m_counterHill > 0.0f;
        if ( m_along > m_hill->transitionEnd() + ( climbs ? 5.0f : 10.0f ) ) acc -= 3.2f;
        if ( m_along > ( climbs ? m_hill->profileLength() - 12.0f : m_hill->outrunEnd() - 8.0f ) ) acc -= 6.0f;
        m_runSpeed = std::max( 0.0f, m_runSpeed + acc * dt );
        m_along += m_runSpeed * dt;
        m_pos = m_hill->pointAtDistance( m_along );
        m_vel = Vector2{ std::cos( angle ), -std::sin( angle ) } * m_runSpeed;
        m_lateral = approach( m_lateral, 0.0f, 0.3f, dt );
        if ( m_runSpeed < 0.3f && m_phaseTime > 1.0f ) m_phase = PhaseE::STOPPED;
        break;
    }

    case PhaseE::STOPPED: break;
    }
    updatePose( dt );
}

void Jumper::takeOff( float offset, bool missed )
{
    m_pending = false;
    m_tookOff = true;
    m_takeoffTime = m_time;
    const float sigma = m_diff->m_takeoffSigma, perfect = m_diff->m_takeoffPerfect;
    float       q = missed ? 0.0f : takeoffQuality( offset, perfect, sigma );
    // A crooked body at the edge cannot push straight.
    const float b = m_balance;
    q *= 1.0f - 0.35f * b * b;
    const float alpha = m_hill->spec().m_tableAngle * DegToRad;
    m_vel = m_vel + Vector2{ std::sin( alpha ), std::cos( alpha ) } * takeoffImpulse( q );

    const bool early = offset < TakeoffBestOffset;
    if ( missed )
        m_report.m_takeoff = TakeoffE::MISSED;
    else if ( std::fabs( offset - TakeoffBestOffset ) <= perfect )
        m_report.m_takeoff = TakeoffE::PERFECT;
    else if ( q > 0.6f )
        m_report.m_takeoff = early ? TakeoffE::GOOD_EARLY : TakeoffE::GOOD_LATE;
    else
        m_report.m_takeoff = early ? TakeoffE::EARLY : TakeoffE::LATE;
    m_report.m_takeoffOffset = offset;
    m_report.m_takeoffQuality = q;

    // The body leaves the table rolling a little to a side: more after a crooked inrun or a poorly timed jump.
    const float side = m_rng.uniform() < 0.5f ? -1.0f : 1.0f;
    m_drift0 = 1.1f * b + side * ( 0.25f + 0.9f * ( 1.0f - q ) );
    m_tilt = 0.0f;
    m_holding = false;
}

bool Jumper::released( const JumpInputS &in, float dt )
{
    // A press here arms the release at once, so a quick tap jumps as it comes up (and a press without a hold, the
    // Enter key's, jumps as it goes down). The button still held from the start at the gate arms it only after a
    // moment: the tap that started the jump is no take-off.
    if ( in.m_action ) m_armed = true;
    m_holdTime = in.m_hold ? m_holdTime + dt : 0.0f;
    if ( m_holdTime >= HoldArms ) m_armed = true;
    m_holding = in.m_hold;
    if ( !m_armed || in.m_hold ) return false;
    m_armed = false;
    return true;
}

void Jumper::touchDown()
{
    const float   theta = m_hill->groundAngle( m_pos.x );
    const Vector2 tangent = { std::cos( theta ), -std::sin( theta ) };
    const Vector2 normal = { std::sin( theta ), std::cos( theta ) };
    const float   impact = -Vector2DotProduct( m_vel, normal );
    const float   along = Vector2DotProduct( m_vel, tangent );
    const float   lead = m_landPressed ? m_time - m_landPressTime : -1.0f;
    const float   scale = m_diff->m_landingScale;

    LandingE type;
    float    limit, postureLimit;
    if ( lead < 0.10f )
    {
        type = LandingE::UNCLEAN;
        limit = 2.6f;
        postureLimit = 0.8f;
    }
    else if ( lead < 0.22f )
    {
        type = LandingE::TWO_FOOTED;
        limit = 6.2f;
        postureLimit = 1.1f;
    }
    else
    {
        type = lead <= 0.85f ? LandingE::TELEMARK : LandingE::EARLY_TELEMARK;
        limit = 5.2f;
        postureLimit = 1.0f;
    }
    // (COLDGOLD_FALL: every landing a fall, to look at the falls.)
    const bool fall = impact > limit * scale || std::fabs( m_tilt ) > postureLimit * scale || !m_tookOff ||
                      tumbleForcedAt() >= 0.0f;

    m_report.m_landing = fall ? LandingE::FALL : type;
    m_report.m_landingLead = lead;
    m_report.m_impact = impact;
    m_report.m_landingSpeed = Vector2Length( m_vel );
    m_report.m_flightTime = m_time - m_edgeTime;
    const float air = std::max( m_time - m_takeoffTime, 0.1f );
    m_report.m_postureMean = m_tiltSum / air;
    m_report.m_wind = m_windSum / std::max( m_report.m_flightTime, 0.1f );
    const float raw = m_hill->distanceAt( m_pos.x );
    m_report.m_distance = std::floor( raw * 2.0f ) / 2.0f;

    m_along = raw;
    m_runSpeed = std::max( 0.0f, along ) * ( fall ? 0.75f : 0.97f );
    m_pos = m_hill->pointAtDistance( m_along );
    m_phase = fall ? PhaseE::FALLEN : PhaseE::OUTRUN;
    m_phaseTime = 0.0f;
}

void Jumper::updatePose( float dt )
{
    PoseS &p = m_pose;
    auto   ease = [&]( float &v, float target, float rate ) { v = approach( v, target, rate, dt ); };

    p.m_clock += dt;

    float      sit = 0, tuck = 0, deep = 0, extend = 0, flight = 0, telemark = 0, stand = 0, fall = 0, spread = 0;
    float      look = 0, brake = 0, joy = 0, sad = 0, absorb = 0;
    float      turn = p.m_turn, twoFeet = p.m_twoFeet;
    float      tuckRate = 5.0f, extendRate = 14.0f, flightRate = 7.0f;
    float      pitch = p.m_skiPitch;
    bool       pushing = false;   // sliding off the bar: the distance itself leads from sitting to the tuck
    const bool fell = m_report.m_landing == LandingE::FALL;
    switch ( m_phase )
    {
    case PhaseE::GATE:
        sit = 1.0f;
        pitch = -m_hill->inrunAt( m_u ).m_angle;
        // Seated, a look down the inrun to the table, then ahead again to the coach's flag.
        look = m_phaseTime > 0.7f && m_phaseTime < 2.0f ? 1.0f : 0.0f;
        p.m_push = 0.0f;
        break;
    case PhaseE::INRUN:
    {
        pitch = -m_hill->inrunAt( m_u ).m_angle;
        // The push-off: the hands shove against the bar as the skis begin to slide, the seat comes off it, and within
        // the first metre and a half the body has sunk into the tuck.
        p.m_push = std::min( m_u - m_startU, 3.0f );
        const float off = smooth01( p.m_push / 1.4f );
        pushing = off < 1.0f;
        sit = 1.0f - off;
        tuck = off;
        // The jump starts with the button: the legs drive the body up and forward out of the tuck before the edge.
        // Held for a take-off by releasing, the button takes it deeper first, coiled to spring.
        if ( m_pressed )
        {
            extend = 1.0f;
            tuck = 0.0f;
            pushing = false;
            tuckRate = 18.0f;
            extendRate = 16.0f;
        }
        else if ( m_holding )
            deep = 1.0f;
        break;
    }
    case PhaseE::FLIGHT:
    {
        if ( !m_tookOff )
        {
            tuck = 1.0f;
            if ( m_holding ) deep = 1.0f;
            pitch = std::atan2( m_vel.y, m_vel.x );
            break;
        }
        // An explosive extension off the edge, then at once the body lays itself forward over the skis while they
        // come up towards it and open.
        const float since = m_time - m_takeoffTime;
        extend = since < 0.14f ? 1.0f : 0.0f;
        flight = since < 0.06f ? 0.0f : 1.0f;
        tuckRate = 18.0f;
        extendRate = since < 0.14f ? 16.0f : 9.0f;
        flightRate = 8.0f;
        spread = m_vOpen;
        twoFeet = 0.0f;
        // The skis fly at an angle of attack: about 30 degrees above the path in the V, steeper before it opens.
        const float path = std::atan2( m_vel.y, m_vel.x );
        const float attack = ( 30.0f + 12.0f * ( 1.0f - m_vOpen ) ) * DegToRad * smooth01( since / 0.35f );
        pitch = path + attack;
        if ( m_landPressed )
        {
            telemark = 1.0f;
            flight = 0.0f;
            spread = 0.0f;
            pitch = lerpf( pitch, -m_hill->groundAngle( m_pos.x ), m_landBlend );
        }
        break;
    }
    case PhaseE::OUTRUN:
    {
        pitch = -m_hill->angleAtDistance( m_along );
        if ( m_phaseTime < 1.6f )
            telemark = 1.0f;
        else
            stand = 1.0f;
        // Too late for a telemark: both feet side by side, and the impact sinks the knees for a moment.
        twoFeet = m_report.m_landing == LandingE::TWO_FOOTED || m_report.m_landing == LandingE::UNCLEAN ? 1.0f : 0.0f;
        absorb = m_phaseTime < 0.12f ? clampf( m_report.m_impact / 4.5f, 0.35f, 1.0f ) : 0.0f;
        // Where the physics brakes, a snowplough; slow, the skis turned across to the left to stop.
        const bool climbs = m_hill->spec().m_counterHill > 0.0f;
        if ( m_along > m_hill->transitionEnd() + ( climbs ? 5.0f : 10.0f ) && m_phaseTime >= 1.6f )
        {
            brake = m_runSpeed > 1.0f ? 1.0f : 0.0f;
            if ( m_runSpeed < 7.0f ) turn = 1.35f;
        }
        break;
    }
    case PhaseE::FALLEN:
        pitch = -m_hill->angleAtDistance( m_along );
        fall = 1.0f;
        if ( m_phaseTime < 0.5f * PhysicsStep ) p.m_tumble = 1.0f;   // thrown at the touch-down
        break;
    case PhaseE::STOPPED:
        pitch = -m_hill->angleAtDistance( m_along );
        if ( fell )
            fall = 1.0f;
        else
            stand = 1.0f;
        break;
    }
    // At rest (or all but): arms up, a wave and a ski raised for a good jump (as the crowd cheers it), the head shaken
    // for a poor one.
    const bool resting = m_phase == PhaseE::STOPPED ||
                         ( ( m_phase == PhaseE::OUTRUN || m_phase == PhaseE::FALLEN ) && m_runSpeed < 1.5f );
    if ( resting )
    {
        const bool good = !fell && m_report.m_distance >= m_hill->spec().m_k - 3.0f;
        joy = good ? 1.0f : 0.0f;
        sad = good ? 0.0f : 1.0f;
    }
    if ( pushing )
    {
        p.m_sit = sit;
        p.m_tuck = tuck;
    }
    else
    {
        ease( p.m_sit, sit, 6.0f );
        ease( p.m_tuck, tuck, tuckRate );
    }
    ease( p.m_deep, deep, 6.0f );
    ease( p.m_extend, extend, extendRate );
    ease( p.m_flight, flight, flightRate );
    ease( p.m_telemark, telemark, 9.0f );
    ease( p.m_stand, stand, 3.0f );
    ease( p.m_fall, fall, 6.0f );
    ease( p.m_vSpread, spread, 9.0f );
    ease( p.m_skiPitch, pitch, m_phase == PhaseE::FLIGHT ? 10.0f : 20.0f );
    const bool air = m_phase == PhaseE::FLIGHT && m_tookOff;
    ease( p.m_tilt, air ? m_tilt : 0.0f, air ? 15.0f : 4.0f );
    ease( p.m_balance, m_phase == PhaseE::INRUN ? m_balance : 0.0f, 10.0f );
    ease( p.m_flail, air && std::fabs( m_tilt ) > BrokenPosture * 0.85f ? 1.0f : 0.0f, 6.0f );
    ease( p.m_look, look, 3.0f );
    ease( p.m_steer, m_phase == PhaseE::INRUN || air ? m_steer : 0.0f, 8.0f );
    ease( p.m_gust, air ? m_gust : 0.0f, 5.0f );
    ease( p.m_twoFeet, twoFeet, 12.0f );
    ease( p.m_absorb, absorb, absorb > p.m_absorb ? 30.0f : 3.0f );
    ease( p.m_brake, brake, 2.5f );
    ease( p.m_turn, turn, 1.8f );
    ease( p.m_joy, joy, 3.0f );
    ease( p.m_sad, sad, 3.0f );
    p.m_rest = resting ? p.m_rest + dt : 0.0f;
    // A fall: thrown about and rolled over while fast; as it calms the roll comes round onto his back and he slides on.
    p.m_fallT = m_phase == PhaseE::FALLEN || ( m_phase == PhaseE::STOPPED && fell ) ? std::max( p.m_fallT, 0.0f ) + dt
                                                                                    : -1.0f;
    if ( m_phase == PhaseE::FALLEN || ( m_phase == PhaseE::STOPPED && fell ) )
    {
        ease( p.m_tumble, 0.0f, 1.1f );
        p.m_spin += m_runSpeed * 0.9f * std::max( 0.0f, p.m_tumble - 0.25f ) * dt;
        const float round = std::round( p.m_spin / ( 2.0f * PI ) ) * 2.0f * PI;
        p.m_spin = approach( p.m_spin, round, 3.0f * ( 1.0f - p.m_tumble ), dt );
    }
}

}   // namespace coldgold
