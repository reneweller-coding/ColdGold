/**
 * @file SkateCore.cpp
 * @brief The ovals, the controls, the stride and its physics, the computer's rhythm, the skater's body.
 * @author Rene Weller
 */
#include "SkateCore.h"

#include "Cue.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "Puff.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float G = 9.81f;          ///< gravity (m/s^2)
constexpr float BladeH = 0.156f;    ///< the ankle above the blade's edge: 8.6 cm of foot, 7 cm of skate (m)
constexpr float SprintBoost = 0.14f;   ///< the sprint adds this much to a player's push (share of the full power)
constexpr float Reach = 0.875f;     ///< the leg from the hip joint to the ankle, nearly straight (m)

/** @return a 2D point on a quadratic Bezier curve */
inline Vector3 bezier( Vector3 a, Vector3 b, Vector3 c, float u )
{
    return a * ( ( 1.0f - u ) * ( 1.0f - u ) ) + b * ( 2.0f * u * ( 1.0f - u ) ) + c * ( u * u );
}

/**
 * @brief From the skater's level frame (x left, y up from the ice, z along the heading) into the body's frame, which
 *        leans into the curve by the roll about the blade's line on the ice.
 * @param[in] p     a point in the level frame
 * @param[in] roll  the lean (rad, + to the left)
 * @return the point in the body's frame
 */
inline Vector3 toBody( Vector3 p, float roll )
{
    const float c = std::cos( roll ), s = std::sin( roll );
    return { p.x * c - p.y * s, p.x * s + p.y * c, p.z };
}

/**
 * @brief A trigger read straight from a gamepad, as the game's input does it.
 * @param[in]     raw   raylib's axis: -1 released .. 1 fully pressed
 * @param[in,out] seen  the trigger has been seen released (until then a pad without a mapping reads half pressed)
 * @return 0 .. 1
 */
float padTrigger( float raw, bool &seen )
{
    if ( raw < -0.9f ) seen = true;
    if ( !seen ) return 0.0f;
    return clampf( ( ( raw + 1.0f ) * 0.5f - 0.04f ) / 0.96f, 0.0f, 1.0f );
}

/**
 * @brief Lays the back forward: the pelvis tipped and the spine's three bones each set at its own angle, so that the
 *        line from the hips to the neck leans by the given angle from upright and the back is rounded over it like a
 *        skater's (the low back steeper, the upper back flatter, the shoulders rolled over the chest); bent a little to
 *        one side.
 * @param[in]     m     the body
 * @param[in,out] P     its pose
 * @param[in]     lean  the hips-to-neck line from upright (rad)
 * @param[in]     side  the sideways bend (rad, + to the left)
 */
void bendBack( const SkinModel &m, std::vector<Transform> &P, float lean, float side )
{
    const int bones[5] = { m.bone( "pelvis" ), m.bone( "spine_01" ), m.bone( "spine_02" ), m.bone( "spine_03" ),
                           m.bone( "neck_01" ) };
    // Each segment's lean against the whole line's (its lengths weigh them: 13, 11, 13, 21 cm, the mean comes out
    // two degrees under the line's, which the last segment's longer arm makes up).
    const float round[4] = { -14.0f * DegToRad, -6.0f * DegToRad, 2.0f * DegToRad, 8.0f * DegToRad };
    for ( int k = 0; k < 4; ++k )
    {
        if ( bones[k] < 0 || bones[k + 1] < 0 ) continue;
        const float   a = lean + round[k];
        const Vector3 want = Vector3Normalize( { std::sin( side ), std::cos( a ), std::sin( a ) } );
        const Vector3 now = Vector3Normalize( P[bones[k + 1]].translation - P[bones[k]].translation );
        m.turn( P, bones[k], QuaternionFromVector3ToVector3( now, want ), P[bones[k]].translation );
    }
}

/**
 * @brief A frame (as a matrix) from its up and forward directions and its origin.
 * @param[in] origin  where
 * @param[in] up      its y
 * @param[in] fwd     its z (made square to y)
 * @return the matrix
 */
Matrix frameOf( Vector3 origin, Vector3 up, Vector3 fwd )
{
    const Vector3 y = Vector3Normalize( up );
    Vector3       z = fwd - y * Vector3DotProduct( fwd, y );
    z = Vector3Length( z ) < 1e-4f ? Vector3{ 0.0f, 0.0f, 1.0f } : Vector3Normalize( z );
    const Vector3 x = Vector3CrossProduct( y, z );
    Matrix        r = MatrixIdentity();
    r.m0 = x.x, r.m1 = x.y, r.m2 = x.z;
    r.m4 = y.x, r.m5 = y.y, r.m6 = y.z;
    r.m8 = z.x, r.m9 = z.y, r.m10 = z.z;
    r.m12 = origin.x, r.m13 = origin.y, r.m14 = origin.z;
    return r;
}

/**
 * @brief A new push of one foot: its timing against the beat decides its power; the other foot is set down.
 * @param[in,out] s      the skater
 * @param[in]     f      the foot (0 left, 1 right)
 * @param[in]     curve  in a curve (0..1)
 * @return a push began (not the same foot twice)
 */
bool tryPush( SkaterS &s, int f, float curve )
{
    StrideS &st = s.m_stride;
    st.m_flash = 0.0f;
    if ( f == st.m_last )
    {
        // The same foot twice: it is still the one out; nothing happens.
        st.m_timing = 2;
        st.m_flow = std::max( 0.0f, st.m_flow - 0.3f );
        return false;
    }
    const float T = strideBeat( s.m_v, curve );
    const float e = st.m_last < 0 ? 0.0f : ( st.m_since - T ) / T;
    const float w = st.m_window;
    float       q = 1.0f;
    float       hold = 1.0f;   // what the push does for holding the line in a curve
    int         timing = 0;
    st.m_err = e;
    st.m_perfect = false;
    if ( st.m_tap )
    {
        // A player's push: well inside the window it is whole, a little off it is nearly so, outside it weaker, far too
        // early the blade slips. The line through a curve follows the same grades.
        const float a = std::fabs( e );
        if ( e < -0.5f )
        {
            q = 0.35f;
            hold = 0.0f;
            timing = -2;
            st.m_slip = 0.0f;
        }
        else if ( a <= w )
        {
            q = 1.0f - 0.04f * a / w;
            st.m_perfect = a <= 0.55f * w;
            hold = st.m_perfect ? 1.0f : 0.8f;
        }
        else if ( e < 0.0f )
        {
            q = lerpf( 0.95f, 0.78f, clampf( ( -e - w ) / ( 0.5f - w ), 0.0f, 1.0f ) );
            hold = 0.3f;
            timing = -1;
        }
        else
        {
            q = std::max( 0.88f, 0.95f - 0.4f * ( e - w ) );
            hold = 0.3f;
            timing = 1;
        }
    }
    else if ( e < -0.45f )
    {
        // Far too early: the other blade was still out, set down at speed it skids.
        q = 0.2f;
        timing = -2;
        st.m_slip = 0.0f;
    }
    else if ( e < -w )
    {
        q = 0.55f + 0.45f * ( e + 0.45f ) / ( 0.45f - w );
        timing = -1;
    }
    else if ( e > w )
    {
        q = std::max( 0.6f, 1.0f - 0.9f * ( e - w ) );
        timing = 1;
    }
    st.m_flow = timing == 0 ? std::min( 1.0f, st.m_flow + 0.12f ) : std::max( 0.0f, st.m_flow - 0.3f );
    if ( curve > 0.3f ) st.m_hold = lerpf( st.m_hold, st.m_tap ? hold : q, 0.45f );
    FootS &other = st.m_foot[1 - f];
    other.m_state = FootE::GLIDE;
    other.m_clap = 0.0f;
    FootS &foot = st.m_foot[f];
    foot.m_state = FootE::DRIVE;
    foot.m_p = 0.0f;
    foot.m_travel = 0.0f;
    // A player's push covers the time since the last one (a long wait is a longer push, a hurried one is smaller): no
    // gain in tapping fast or in missing a beat, only the timing's grade counts.
    st.m_beat = st.m_tap && st.m_last >= 0 ? clampf( st.m_since, 0.55f * T, 1.35f * T ) : T;
    st.m_last = f;
    st.m_since = 0.0f;
    st.m_drive = 0.42f * T;
    st.m_quality = q;
    st.m_timing = timing;
    ++st.m_pushes;
    if ( timing == 0 ) ++st.m_onBeat;
    return true;
}

}   // namespace

// ---- The oval ----

OvalS longOval()
{
    return OvalS{};
}

OvalS shortOval()
{
    OvalS o;
    o.m_straight = 28.85f;
    o.m_radius = 8.0f;
    o.m_measure = 0.5f;
    o.m_width = 6.0f;
    return o;
}

float wrapT( const OvalS &o, float t )
{
    const float lap = o.lap();
    t = std::fmod( t, lap );
    return t < 0.0f ? t + lap : t;
}

int ovalPart( const OvalS &o, float t )
{
    t = wrapT( o, t );
    const float L = o.m_straight, C = o.curve();
    if ( t < L ) return 0;
    if ( t < L + C ) return 1;
    if ( t < 2.0f * L + C ) return 2;
    return 3;
}

float curveBlend( const OvalS &o, float t, float before, float after )
{
    t = wrapT( o, t );
    const float L = o.m_straight, C = o.curve(), lap = o.lap();
    // The distance into the nearer curve's span, from its start (negative before it) to its end.
    float best = 0.0f;
    for ( float start : { L, 2.0f * L + C } )
    {
        float u = t - start;
        if ( u < -lap * 0.5f ) u += lap;
        if ( u > lap * 0.5f ) u -= lap;
        float k = 0.0f;
        if ( u < 0.0f )
            k = smooth01( 1.0f + u / before );
        else if ( u < C )
            k = 1.0f;
        else
            k = smooth01( 1.0f - ( u - C ) / after );
        best = std::max( best, k );
    }
    return best;
}

Vector3 ovalPoint( const OvalS &o, float t, float d, Vector3 *fwd )
{
    t = wrapT( o, t );
    const float L = o.m_straight, Lh = 0.5f * L, C = o.curve(), r = o.m_radius + d;
    Vector3     p{}, f{};
    if ( t < L )
    {
        p = { -Lh + t, 0.0f, r };
        f = { 1.0f, 0.0f, 0.0f };
    }
    else if ( t < L + C )
    {
        const float a = ( t - L ) / C * Pi;
        p = { Lh + r * std::sin( a ), 0.0f, r * std::cos( a ) };
        f = { std::cos( a ), 0.0f, -std::sin( a ) };
    }
    else if ( t < 2.0f * L + C )
    {
        p = { Lh - ( t - L - C ), 0.0f, -r };
        f = { -1.0f, 0.0f, 0.0f };
    }
    else
    {
        const float a = ( t - 2.0f * L - C ) / C * Pi;
        p = { -Lh - r * std::sin( a ), 0.0f, -r * std::cos( a ) };
        f = { -std::cos( a ), 0.0f, std::sin( a ) };
    }
    if ( fwd ) *fwd = f;
    return p;
}

float ovalStretch( const OvalS &o, float t, float d )
{
    return inCurve( o, t ) ? ( o.m_radius + d ) / ( o.m_radius + o.m_measure ) : 1.0f;
}

float ovalRadius( const OvalS &o, float t, float d )
{
    return inCurve( o, t ) ? o.m_radius + d : 0.0f;
}

// ---- The controls ----

void SkateControls::read( const InputS &in, const SettingsS &s, int players, SkateInputS out[2] )
{
    SkateInputS four[4];
    readMany( in, s, std::min( players, 2 ), four );
    out[0] = four[0];
    out[1] = four[1];
}

void SkateControls::readMany( const InputS &in, const SettingsS &s, int players, SkateInputS out[4] )
{
    for ( int p = 0; p < 4; ++p )
    {
        out[p] = SkateInputS{};
        m_computer[p] = false;
    }
    int pads[4], n = 0;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) ) pads[n++] = i;
    // Who has which pad: one player takes the first; two take one each, or the second plays on the keys.
    for ( int p = 0; p < 4; ++p ) m_pad[p] = p < players && n > p ? pads[p] : -1;
    // Three or four: the first player without a pad has the keyboard, the others none.
    int keyboard = -1;
    if ( players > 2 )
        for ( int p = 0; p < players && keyboard < 0; ++p )
            if ( m_pad[p] < 0 ) keyboard = p;
    for ( int p = 0; p < players && players > 2; ++p ) m_computer[p] = m_pad[p] < 0 && p != keyboard;
    // The keys: one player uses both halves of the keyboard; two share it (the left half and the right half),
    // unless the first has a pad, then the second has all the keys.
    const bool split = players > 1 && m_pad[0] < 0;
    for ( int p = 0; p < std::min( players, 4 ); ++p )
    {
        SkateInputS &o = out[p];
        const bool   whole = players < 2 || p == keyboard;   // one player (or the keyboard's) has both halves
        const bool   left = whole || ( players == 2 && ( ( split && p == 0 ) || ( !split && p == 1 && m_pad[1] < 0 ) ) );
        const bool   right = whole || ( players == 2 && ( ( split && p == 1 ) || ( !split && p == 1 && m_pad[1] < 0 ) ) );
        bool         hold = false;
        if ( left )
        {
            o.m_pushL = std::max( o.m_pushL, IsKeyDown( KEY_A ) ? 1.0f : 0.0f );
            o.m_pushR = std::max( o.m_pushR, IsKeyDown( KEY_D ) ? 1.0f : 0.0f );
            if ( IsKeyDown( KEY_W ) ) o.m_steer = -0.9f;
            if ( IsKeyDown( KEY_S ) ) o.m_steer = 0.9f;
            hold = hold || IsKeyDown( KEY_LEFT_SHIFT ) || ( whole && IsKeyDown( s.m_keys[KA_ACTION] ) );
        }
        if ( right )
        {
            o.m_pushL = std::max( o.m_pushL, IsKeyDown( KEY_LEFT ) ? 1.0f : 0.0f );
            o.m_pushR = std::max( o.m_pushR, IsKeyDown( KEY_RIGHT ) ? 1.0f : 0.0f );
            if ( IsKeyDown( KEY_UP ) ) o.m_steer = -0.9f;
            if ( IsKeyDown( KEY_DOWN ) ) o.m_steer = 0.9f;
            hold = hold || IsKeyDown( KEY_RIGHT_SHIFT ) || IsKeyDown( KEY_RIGHT_CONTROL ) || IsKeyDown( KEY_ENTER ) ||
                   ( players == 2 && IsKeyDown( KEY_SPACE ) && !split );
        }
        const int pad = m_pad[p];
        if ( pad >= 0 )
        {
            o.m_pushL = std::max( o.m_pushL, padTrigger( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER ), m_seen[pad][0] ) );
            o.m_pushR = std::max( o.m_pushR, padTrigger( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER ), m_seen[pad][1] ) );
            // Pads whose triggers are buttons, and the shoulder buttons as well.
            if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_TRIGGER_2 ) || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_TRIGGER_1 ) )
                o.m_pushL = std::max( o.m_pushL, 1.0f );
            if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 ) || IsGamepadButtonDown( pad, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 ) )
                o.m_pushR = std::max( o.m_pushR, 1.0f );
            const float x = stickAxis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ), s.m_deadZone, s.m_stickSens );
            if ( std::fabs( x ) > std::fabs( o.m_steer ) ) o.m_steer = x;
            if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) o.m_steer = -1.0f;
            if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) o.m_steer = 1.0f;
            hold = hold || IsGamepadButtonDown( pad, s.m_pad[PA_ACTION] );
        }
        o.m_hold = hold;
        o.m_press = hold && !m_wasDown[p];
        m_wasDown[p] = hold;
    }
    ( void )in;
}

std::string pushKeys( bool gamepad, int players, int player )
{
    if ( gamepad ) return triggerName( false ) + " / " + triggerName( true );
    if ( players == 2 ) return player == 0 ? "A / D" : L( "Pfeil links / rechts", "left / right arrow" );
    return "A / D " + std::string( L( "oder Pfeil links / rechts", "or left / right arrow" ) );
}

std::string steerKeys( bool gamepad, int players, int player )
{
    if ( gamepad ) return L( "Stick links", "stick left" );
    if ( players == 2 ) return player == 0 ? "W" : L( "Pfeil hoch", "Up arrow" );
    return "W / " + std::string( L( "Pfeil hoch", "Up arrow" ) );
}

std::string holdKey( bool gamepad, const SettingsS &s, int players, int player )
{
    if ( gamepad ) return padButtonName( s.m_pad[PA_ACTION] );
    if ( players == 2 ) return player == 0 ? "Shift" : L( "Shift rechts", "right Shift" );
    return keyName( s.m_keys[KA_ACTION] );
}

// ---- The stride and the physics ----

void setEngine( SkaterS &s, bool female, float level )
{
    // A man at his best holds 760 W for a 5000 m and pushes 1000 W in a sprint; the air and the ice take k v^2 with
    // k 0.265 (the crouch's drag and the push's losses together), 4.4 N of friction. A woman a little less of both.
    s.m_level = level;
    s.m_powerMax = ( female ? 780.0f : 1000.0f ) * level;
    s.m_cp = ( female ? 570.0f : 760.0f ) * level;
    s.m_reserveMax = ( female ? 16000.0f : 20000.0f ) * level;
    s.m_reserve = s.m_reserveMax;
    s.m_dragK = female ? 0.245f : 0.265f;
    s.m_mass = female ? 64.0f : 75.0f;
    s.m_body = female ? 1 : 0;
}

float strideBeat( float v, float curve )
{
    return clampf( 0.92f - 0.024f * v, 0.56f, 0.92f ) * lerpf( 1.0f, 0.82f, clampf( curve, 0.0f, 1.0f ) );
}

float strideStep( SkaterS &s, const SkateInputS &in, float curve, float dt )
{
    StrideS &st = s.m_stride;
    st.m_since += dt;
    if ( s.m_boost > 0.0f ) s.m_boost = std::max( 0.0f, s.m_boost - dt );
    if ( st.m_flash >= 0.0f ) st.m_flash += dt;
    if ( st.m_slip >= 0.0f ) st.m_slip = st.m_slip > 1.2f ? -1.0f : st.m_slip + dt;
    // Without pushes in a curve the hold on it fades.
    if ( curve > 0.3f && st.m_since > 1.6f * strideBeat( s.m_v, curve ) ) st.m_hold = std::max( 0.0f, st.m_hold - 0.8f * dt );
    if ( curve < 0.05f ) st.m_hold = std::min( 1.0f, st.m_hold + 0.5f * dt );
    const float travel[2] = { clampf( in.m_pushL, 0.0f, 1.0f ), clampf( in.m_pushR, 0.0f, 1.0f ) };
    s.m_sprint = st.m_tap && in.m_sprint;
    // A new push: a trigger coming down past a third of its travel, after it came back up.
    for ( int f = 0; f < 2; ++f )
    {
        if ( travel[f] < 0.12f ) st.m_armed[f] = true;
        if ( !st.m_armed[f] || travel[f] < 0.30f ) continue;
        st.m_armed[f] = false;
        if ( tryPush( s, f, curve ) ) st.m_peak = travel[f];
    }
    // The push's power: full on the beat, a tenth more with the arms swinging, less when the legs are sour.
    const float power = s.m_powerMax * ( s.m_sour ? 0.62f : 1.0f ) * ( 1.0f + 0.10f * ( 1.0f - s.m_backBlend ) ) * ( s.m_boost > 0.0f ? 1.12f : 1.0f ) *
                        ( 1.0f + 0.05f * st.m_flow );
    float work = 0.0f;
    for ( int f = 0; f < 2; ++f )
    {
        FootS &foot = st.m_foot[f];
        switch ( foot.m_state )
        {
        case FootE::DRIVE:
        {
            // The computer's (and a held trigger's) drive goes on while the trigger is held, its travel the force. A
            // player's push is a tap: it runs its whole length by itself, its force what the trigger reached in the
            // first tenth of a second, the pace (and the sprint) scaling it. A stride's work is the power times the
            // beat, so pushing on the beat gives the power on average.
            float x = travel[f];
            if ( st.m_tap )
            {
                if ( foot.m_p * st.m_drive < 0.10f ) st.m_peak = std::max( st.m_peak, x );
                st.m_force = clampf( st.m_peak, 0.45f, 1.0f );
                x = st.m_force * ( s.m_cruise + ( in.m_sprint ? SprintBoost : 0.0f ) );
            }
            if ( ( !st.m_tap && x < 0.06f ) || foot.m_p >= 1.0f )
            {
                foot.m_state = FootE::RECOVER;
                foot.m_q = 0.0f;
                foot.m_from = foot.m_at;
                break;
            }
            const float step = std::min( dt, ( 1.0f - foot.m_p ) * st.m_drive );
            work += x * st.m_quality * power * ( st.m_beat / st.m_drive ) * step;
            const float shown = st.m_tap ? st.m_force : x;
            foot.m_travel = foot.m_p > 0.0f ? lerpf( foot.m_travel, shown, step / std::max( st.m_drive * foot.m_p, step ) ) : shown;
            foot.m_p += step / st.m_drive;
            break;
        }
        case FootE::RECOVER:
            foot.m_q += dt / ( 0.45f * st.m_beat );
            if ( foot.m_q >= 1.0f )
            {
                foot.m_q = 1.0f;
                foot.m_state = FootE::HOVER;
            }
            break;
        default: break;
        }
    }
    return work;
}

namespace
{
float g_icePace = 1.0f;   ///< see setIcePace()
}

void setIcePace( float pace )
{
    g_icePace = clampf( pace, 0.9f, 1.1f );
}

float icePace()
{
    return g_icePace;
}

void skateMove( SkaterS &s, float work, float dt )
{
    float v = s.m_v;
    if ( work > 0.0f )
    {
        // The blade grips only so hard: from a standstill the push is held by the ice, not by the legs' power.
        const float to = std::sqrt( v * v + 2.0f * work / s.m_mass );
        v = std::min( to, v + 7.5f * dt );
    }
    const float swing = 1.0f - s.m_backBlend;
    float       k = s.m_dragK * ( 1.0f + 0.07f * swing ) * ( 1.0f - 0.30f * clampf( s.m_draft, 0.0f, 1.0f ) ) / g_icePace;
    if ( s.m_stance == StanceE::COAST || s.m_stance == StanceE::STAND || s.m_stance == StanceE::CHEER ) k *= 1.8f;
    const float friction = 0.006f * s.m_mass * G * ( s.m_stance == StanceE::FALL ? 25.0f : 1.0f ) / g_icePace;
    v = std::max( 0.0f, v - ( k * v * v + friction ) / s.m_mass * dt );
    s.m_v = v;
    // The legs: above the power they can hold the reserve goes, below it comes back; empty, they are sour.
    const float p = work / std::max( dt, 1e-4f );
    s.m_powerAvg += ( p - s.m_powerAvg ) * ( 1.0f - std::exp( -dt / 2.5f ) );
    const float load = s.m_powerAvg * ( 1.0f + 0.08f * swing + ( s.m_sprint ? 0.22f : 0.0f ) );
    if ( load > s.m_cp )
        s.m_reserve -= ( load - s.m_cp ) * dt;
    else
        s.m_reserve = std::min( s.m_reserveMax, s.m_reserve + ( s.m_cp - load ) * 0.8f * dt );
    if ( s.m_reserve <= 0.0f )
    {
        s.m_reserve = 0.0f;
        s.m_sour = true;
    }
    if ( s.m_sour && s.m_reserve > 0.25f * s.m_reserveMax ) s.m_sour = false;
}

void autoStride( SkaterS &s, float effort, float curve, float spread, Rng &rng, SkateInputS &out )
{
    StrideS &st = s.m_stride;
    out.m_pushL = out.m_pushR = 0.0f;
    // Hold the trigger of a foot that drives.
    for ( int f = 0; f < 2; ++f )
        if ( st.m_foot[f].m_state == FootE::DRIVE ) ( f == 0 ? out.m_pushL : out.m_pushR ) = std::max( effort, 0.1f );
    const int   next = st.m_last == 1 ? 0 : 1;
    const float T = strideBeat( s.m_v, curve );
    if ( st.m_foot[next].m_state != FootE::DRIVE && st.m_armed[next] && st.m_since >= T * ( 1.0f + s.m_aiJitter ) )
    {
        ( next == 0 ? out.m_pushL : out.m_pushR ) = std::max( effort, 0.31f );
        s.m_aiJitter = clampf( rng.normal() * spread, -0.4f, 0.4f );
    }
}

void resetSkater( SkaterS &s )
{
    s.m_feelT = -1.0f;
    s.m_p = 0.0f;
    s.m_dVel = 0.0f;
    s.m_v = 0.0f;
    s.m_dist = 0.0f;
    s.m_finish = -1.0f;
    s.m_out = false;
    s.m_stride = StrideS{};
    s.m_reserve = s.m_reserveMax;
    s.m_powerAvg = 0.0f;
    s.m_sour = false;
    s.m_draft = 0.0f;
    s.m_stance = StanceE::START;
    s.m_stanceTime = 0.0f;
    s.m_back = false;
    s.m_backBlend = 0.0f;
    s.m_hand = false;
    s.m_handBlend = 0.0f;
    s.m_lunge = -1.0f;
    s.m_aiJitter = 0.0f;
    for ( int f = 0; f < 2; ++f ) s.m_stride.m_foot[f].m_at = { f == 0 ? 0.10f : -0.10f, 0.0f, 0.03f };
}

void advanceOnOval( SkaterS &s, const OvalS &o, float dt )
{
    const float t = trackOf( o, s );
    s.m_p += s.m_v * dt / ovalStretch( o, t, s.m_d );
    s.m_dist += s.m_v * dt;
}

float steerLateral( const SkaterS &s, const OvalS &o, float steer, bool across )
{
    const float t = trackOf( o, s );
    if ( !inCurve( o, t ) ) return across ? steer * 1.7f : 0.0f;
    // The curve pulls outwards with the speed. A good rhythm of strokes crosses over on the line by itself (and the
    // hand on the ice holds it too); a bad one carries the skater wider. The stick into the curve tightens the line
    // (a little: it is optional), the stick outwards widens it.
    const float r = o.m_radius + std::max( s.m_d, 0.0f );
    const float pull = s.m_v * s.m_v / r * 0.08f * s.m_pull;
    const float slop = clampf( 1.0f - s.m_stride.m_hold, 0.0f, 1.0f ) * ( 1.0f - 0.45f * s.m_handBlend );
    const float in = std::max( 0.0f, -steer );
    float       vel = pull * ( 0.9f * slop - 0.8f * in );
    // A bad rhythm carries him only so far out of the line he came in on.
    if ( s.m_d > s.m_dLine + 1.8f * slop && vel > 0.0f ) vel = 0.0f;
    if ( steer > 0.0f ) vel += steer * 0.8f;
    return vel;
}

void updateHold( SkaterS &s, const OvalS &o, bool hold, float dt )
{
    // The arms on the back when held; on short track in a curve the left hand goes down to the ice instead.
    const float t = trackOf( o, s );
    const bool  inCurveNow = curveBlend( o, t, s.m_short ? 2.5f : 6.0f, s.m_short ? 2.0f : 5.0f ) > 0.5f;
    s.m_back = hold && !( s.m_short && inCurveNow );
    s.m_hand = s.m_short && hold && inCurveNow && s.m_v > 6.0f;
    s.m_backBlend = approach( s.m_backBlend, s.m_back ? 1.0f : 0.0f, 5.0f, dt );
    s.m_handBlend = approach( s.m_handBlend, s.m_hand ? 1.0f : 0.0f, 7.0f, dt );
}

void updateBody( SkaterS &s, const OvalS &o, bool hold, float dt )
{
    const float t = trackOf( o, s );
    Vector3     fwd{};
    s.m_pos = ovalPoint( o, t, s.m_d, &fwd );
    // Moving sideways turns the heading a little out of the line.
    const float slant = s.m_v > 0.5f ? std::atan2( s.m_dVel, s.m_v ) : 0.0f;
    const Vector3 out = { -fwd.z, 0.0f, fwd.x };   // to the right of the heading: outwards
    s.m_fwd = Vector3Normalize( fwd + out * std::tan( clampf( slant, -0.4f, 0.4f ) ) );
    const bool  shortTrack = s.m_short;
    const float k = curveBlend( o, t, shortTrack ? 2.5f : 6.0f, shortTrack ? 2.0f : 5.0f );
    s.m_curve = approach( s.m_curve, k, 6.0f, dt );
    // The lean: what the curve asks for at this speed (on the short track's tight curves far over).
    const float r = o.m_radius + std::max( s.m_d, 0.0f );
    float       lean = std::atan( s.m_v * s.m_v / ( G * r ) ) * s.m_curve;
    lean = std::min( lean, shortTrack ? 0.74f : 0.75f );   // (far over looked like crawling from the high TV camera)
    // On a straight a little over the gliding foot.
    const StrideS &st = s.m_stride;
    if ( st.m_last >= 0 && s.m_stance == StanceE::SKATE )
    {
        const FootS &p = st.m_foot[st.m_last];
        const float  side = st.m_last == 0 ? -1.0f : 1.0f;   // over the other foot: right when the left pushes
        lean += ( 1.0f - s.m_curve ) * side * 0.05f * ( p.m_state == FootE::DRIVE ? p.m_ext : 1.0f ) * clampf( s.m_v / 8.0f, 0.0f, 1.0f );
    }
    if ( s.m_stance != StanceE::SKATE ) lean = 0.0f;
    s.m_roll = approach( s.m_roll, lean, 5.0f, dt );
    updateHold( s, o, hold, dt );
    // The swing: the arms are pendulums in step with the legs, one stroke a half swing. The arm on the pushing leg's
    // side swings back as the leg goes out and is furthest back as the push ends (half a beat in), then comes forward
    // through the next stroke while the other leg pushes; under the body the arms pass at their quickest. Without a
    // next push they come to rest under the shoulders.
    float swing = 0.0f;
    if ( st.m_last >= 0 && s.m_stance == StanceE::SKATE )
    {
        const float u = clampf( st.m_since / std::max( st.m_beat, 0.3f ), 0.0f, 1.0f );
        swing = ( st.m_last == 1 ? 1.0f : -1.0f ) * std::sin( Pi * u );
    }
    s.m_swing = approach( s.m_swing, swing, 16.0f, dt );
    // The hips sink a little into each push and rise as the leg comes back.
    float bob = 0.0f;
    if ( st.m_last >= 0 )
    {
        const FootS &p = st.m_foot[st.m_last];
        bob = p.m_state == FootE::DRIVE ? -0.025f * std::sin( Pi * 0.5f * p.m_ext ) : p.m_state == FootE::RECOVER ? -0.025f * ( 1.0f - p.m_q ) : 0.0f;
    }
    s.m_bob = approach( s.m_bob, bob, 10.0f, dt );
    s.m_headYaw = approach( s.m_headYaw, 0.28f * s.m_curve, 3.0f, dt );
    // The weight over the gliding foot: the camera sways with it. A push at speed throws up a few chips of ice.
    float sway = 0.0f;
    if ( st.m_last >= 0 && s.m_stance == StanceE::SKATE )
    {
        const FootS &p = st.m_foot[st.m_last];
        sway = ( st.m_last == 0 ? -1.0f : 1.0f ) * ( p.m_state == FootE::DRIVE ? 0.4f + 0.6f * p.m_ext : 1.0f ) * clampf( s.m_v / 9.0f, 0.0f, 1.0f );
    }
    s.m_sway = approach( s.m_sway, sway, 7.0f, dt );
    if ( s.m_chips >= 0.0f ) s.m_chips = s.m_chips > 0.55f ? -1.0f : s.m_chips + dt;
    if ( st.m_last >= 0 && st.m_since == 0.0f && st.m_timing != 2 && s.m_v > 5.0f && s.m_stance == StanceE::SKATE )
    {
        s.m_chips = 0.0f;
        s.m_chipFoot = st.m_last;
    }
    s.m_stanceTime += dt;
    if ( s.m_feelT >= 0.0f ) s.m_feelT += dt;
    if ( s.m_stride.m_slip >= 0.0f && s.m_stride.m_slip < dt * 1.5f ) s.m_spray = 0.0f;
    if ( s.m_stance == StanceE::FALL && s.m_v > 1.0f ) s.m_spray = 0.0f;
    if ( s.m_spray >= 0.0f ) s.m_spray = s.m_spray > 0.6f ? -1.0f : s.m_spray + dt;
    if ( s.m_lunge >= 0.0f ) s.m_lunge += dt;
    if ( s.m_lunge > 1.1f ) s.m_lunge = -1.0f;
    animateFeet( s, dt );
}

void iceMarks( SnowFx &fx, const SkaterS &s, int who, bool &stopped )
{
    if ( s.m_bones.empty() ) return;
    // The scratches: each blade while it carries or pushes on the ice.
    for ( int k = 0; k < 2; ++k )
    {
        const Matrix b = MatrixMultiply( s.m_blade[k], s.m_world );
        const FootE  f = s.m_stride.m_foot[k].m_state;
        const bool   down = s.m_stance != StanceE::FALL && s.m_v > 0.5f &&
                          ( s.m_stance != StanceE::SKATE || f == FootE::GLIDE || f == FootE::DRIVE );
        fx.blade( who * 2 + k, { b.m12, 0.0f, b.m14 }, down );
    }
    // A push at speed: shavings off the pushing blade, out to its side and back.
    if ( s.m_chips == 0.0f && s.m_stance == StanceE::SKATE )
    {
        const Matrix  b = MatrixMultiply( s.m_blade[s.m_chipFoot], s.m_world );
        const Vector3 out = Vector3{ -s.m_fwd.z, 0.0f, s.m_fwd.x } * ( s.m_chipFoot == 0 ? -1.0f : 1.0f );
        fx.shave( { b.m12, 0.02f, b.m14 }, Vector3Normalize( out - s.m_fwd * 0.6f ), 0.25f + 0.5f * clampf( ( s.m_v - 5.0f ) / 11.0f, 0.0f, 1.0f ) );
    }
    // Gliding out after the line, the skater stops: the blades turned across scrape a spray of shavings ahead.
    if ( s.m_stance == StanceE::COAST )
    {
        if ( !stopped && s.m_v < 4.0f && s.m_v > 1.0f )
        {
            fx.shave( { s.m_world.m12, 0.02f, s.m_world.m14 }, s.m_fwd, 0.9f );
            stopped = true;
        }
    }
    else if ( s.m_stance == StanceE::SKATE )
        stopped = false;
}

void drawIceSpray( const Camera3D &camera, const SkaterS &s, Vector3 sunDir )
{
    if ( s.m_bones.empty() ) return;
    // A push at speed: a few chips and a puff of frost off the blade that pushed, out to its side and back, quicker
    // and wider the faster the skater is.
    if ( s.m_chips >= 0.0f )
    {
        const float   life = 1.0f - s.m_chips / 0.55f, speed = clampf( ( s.m_v - 5.0f ) / 11.0f, 0.0f, 1.0f );
        const Vector3 out = { -s.m_fwd.z, 0.0f, s.m_fwd.x };
        const float   side = s.m_chipFoot == 0 ? -1.0f : 1.0f;   // the left foot pushes out to the left of the heading
        const Matrix  b = MatrixMultiply( s.m_blade[s.m_chipFoot], s.m_world );
        const Vector3 at = { b.m12, 0.02f, b.m14 };
        unsigned      h = static_cast<unsigned>( s.m_t0 * 100.0f + s.m_p * 3.0f ) * 2654435761u + 91u;
        beginPuffs();
        for ( int k = 0; k < 6; ++k )
        {
            h = h * 1664525u + 1013904223u;
            const float   u = static_cast<float>( h >> 8 & 0xffff ) / 65535.0f, v = static_cast<float>( h >> 20 & 0x3ff ) / 1023.0f;
            const float   go = s.m_chips * ( 0.9f + 1.6f * u ) * ( 0.6f + 0.8f * speed );
            const Vector3 p = at + out * ( side * go * ( 0.5f + v ) ) - s.m_fwd * ( go * 1.3f ) + Vector3{ 0.0f, go * ( 0.7f - 1.5f * s.m_chips ) * v, 0.0f };
            drawPuff( camera, p, 0.035f, { 245, 250, 255, static_cast<unsigned char>( 220.0f * life ) }, sunDir );
        }
        const Vector3 puff = at + out * ( side * s.m_chips * 0.7f ) - s.m_fwd * ( s.m_chips * 1.6f ) + Vector3{ 0.0f, 0.05f + 0.25f * s.m_chips, 0.0f };
        drawPuff( camera, puff, 0.14f + 0.32f * s.m_chips, { 228, 238, 250, static_cast<unsigned char>( 75.0f * life * speed ) }, sunDir );
        endPuffs();
    }
    if ( s.m_spray < 0.0f ) return;
    // A fan of fine chips off the blades, outwards and up, settling as it fades; seeded by the skater so it holds still.
    const float   life = 1.0f - s.m_spray / 0.6f;
    const Vector3 out = { -s.m_fwd.z, 0.0f, s.m_fwd.x };
    unsigned      h = static_cast<unsigned>( s.m_t0 * 100.0f ) * 2654435761u + 77u;
    beginPuffs();
    for ( int f = 0; f < 2; ++f )
    {
        const Matrix  b = MatrixMultiply( s.m_blade[f], s.m_world );
        const Vector3 at = { b.m12, 0.02f, b.m14 };
        for ( int k = 0; k < 7; ++k )
        {
            h = h * 1664525u + 1013904223u;
            const float   u = static_cast<float>( h >> 8 & 0xffff ) / 65535.0f, v = static_cast<float>( h >> 20 & 0x3ff ) / 1023.0f;
            const float   go = s.m_spray * ( 1.2f + 1.8f * u );
            const Vector3 p = at + out * ( go * ( 0.6f + v ) ) - s.m_fwd * ( go * 0.8f ) + Vector3{ 0.0f, go * ( 0.9f - 1.4f * s.m_spray ) * v, 0.0f };
            drawPuff( camera, p, 0.04f, { 245, 250, 255, static_cast<unsigned char>( 230.0f * life ) }, sunDir );
            drawPuff( camera, p, 0.20f + 0.3f * s.m_spray, { 225, 236, 250, static_cast<unsigned char>( 55.0f * life ) }, sunDir );
        }
    }
    endPuffs();
}

namespace
{

/** @brief Two matrices blended entry by entry. */
Matrix blendMatrix( const Matrix &a, const Matrix &b, float f )
{
    Matrix       m;
    const float *pa = &a.m0, *pb = &b.m0;
    float       *pm = &m.m0;
    for ( int i = 0; i < 16; ++i ) pm[i] = pa[i] + ( pb[i] - pa[i] ) * f;
    return m;
}

}   // namespace

SkaterS blendSkater( const SkaterS &a, const SkaterS &b, float f )
{
    SkaterS s = a;
    s.m_pos = Vector3Lerp( a.m_pos, b.m_pos, f );
    s.m_p = a.m_p + ( b.m_p - a.m_p ) * f;
    s.m_d = a.m_d + ( b.m_d - a.m_d ) * f;
    s.m_world = blendMatrix( a.m_world, b.m_world, f );
    for ( int i = 0; i < 2; ++i ) s.m_blade[i] = blendMatrix( a.m_blade[i], b.m_blade[i], f );
    s.m_hoodAt = blendMatrix( a.m_hoodAt, b.m_hoodAt, f );
    s.m_glassesAt = blendMatrix( a.m_glassesAt, b.m_glassesAt, f );
    if ( a.m_bones.size() == b.m_bones.size() )
        for ( size_t i = 0; i < a.m_bones.size(); ++i ) s.m_bones[i] = blendMatrix( a.m_bones[i], b.m_bones[i], f );
    return s;
}

float bladeLead( const SkaterS &s )
{
    float kick = 0.0f;
    if ( s.m_lunge >= 0.0f ) kick = s.m_lunge < 0.55f ? smooth01( s.m_lunge / 0.2f ) : 1.0f - smooth01( ( s.m_lunge - 0.55f ) / 0.5f );
    return 0.33f + 0.62f * kick;
}

void nationSuit( const std::string &nation, SkaterS &s )
{
    struct SuitS
    {
        const char *m_nation;
        Color       m_a, m_b, m_c;
    };
    static const SuitS suits[] = {
        { "NED", { 240, 110, 20, 255 }, { 250, 250, 250, 255 }, { 220, 90, 10, 255 } },
        { "NOR", { 190, 20, 40, 255 }, { 245, 245, 245, 255 }, { 20, 40, 110, 255 } },
        { "GER", { 30, 30, 34, 255 }, { 230, 30, 40, 255 }, { 30, 30, 34, 255 } },
        { "AUT", { 220, 30, 40, 255 }, { 250, 250, 250, 255 }, { 200, 20, 30, 255 } },
        { "SUI", { 200, 20, 30, 255 }, { 250, 250, 250, 255 }, { 30, 30, 34, 255 } },
        { "ITA", { 20, 70, 160, 255 }, { 250, 250, 250, 255 }, { 20, 60, 140, 255 } },
        { "JPN", { 20, 30, 90, 255 }, { 220, 30, 40, 255 }, { 20, 30, 90, 255 } },
        { "CAN", { 210, 30, 40, 255 }, { 245, 245, 245, 255 }, { 30, 30, 34, 255 } },
        { "USA", { 24, 40, 110, 255 }, { 210, 30, 40, 255 }, { 24, 40, 110, 255 } },
        { "KOR", { 245, 245, 248, 255 }, { 30, 60, 170, 255 }, { 200, 30, 40, 255 } },
        { "CHN", { 210, 30, 30, 255 }, { 250, 210, 40, 255 }, { 200, 25, 25, 255 } },
        { "POL", { 245, 245, 245, 255 }, { 210, 30, 40, 255 }, { 210, 30, 40, 255 } },
        { "FIN", { 245, 245, 248, 255 }, { 20, 60, 150, 255 }, { 20, 60, 150, 255 } },
        { "SLO", { 30, 80, 170, 255 }, { 250, 250, 250, 255 }, { 40, 150, 80, 255 } },
        { "SWE", { 30, 80, 170, 255 }, { 250, 210, 30, 255 }, { 30, 80, 170, 255 } },
        { "CZE", { 30, 60, 150, 255 }, { 245, 245, 245, 255 }, { 210, 30, 40, 255 } },
        { "FRA", { 30, 50, 140, 255 }, { 245, 245, 245, 255 }, { 210, 30, 40, 255 } },
        { "RUS", { 245, 245, 245, 255 }, { 30, 60, 170, 255 }, { 210, 30, 40, 255 } },
    };
    for ( const SuitS &k : suits )
        if ( nation == k.m_nation )
        {
            s.m_suitA = k.m_a;
            s.m_suitB = k.m_b;
            s.m_suitC = k.m_c;
            return;
        }
    // A nation without its own colours: from its letters.
    unsigned h = 2166136261u;
    for ( char c : nation ) h = ( h ^ static_cast<unsigned char>( c ) ) * 16777619u;
    const Color base = { static_cast<unsigned char>( 40 + h % 180 ), static_cast<unsigned char>( 40 + ( h >> 8 ) % 180 ),
                         static_cast<unsigned char>( 40 + ( h >> 16 ) % 180 ), 255 };
    s.m_suitA = base;
    s.m_suitB = { 240, 240, 240, 255 };
    s.m_suitC = scaleColor( base, 0.6f );
}

// ---- The body ----

void SkateMeshesS::build()
{
    // The clap skate in its hinge's frame: the hinge under the ball of the foot at the sole (the origin), x left,
    // y up, z forward. A thin steel blade 47 cm long with its tip well ahead of the toe, the black tube on it, the
    // hinge's post in front and the heel's post behind (the heel lifts off it at the end of a push: the clap).
    // A blade's steel from its side outline (z along, y up; a convex outline: the ground edge, the nose turned up),
    // as thin as the blade, its edge round the outline.
    auto blade = [&]( MeshBuilder &b, const std::vector<Vector2> &outline, float x, float half, Color steel )
    {
        Vector2 mid = { 0.0f, 0.0f };
        for ( const Vector2 &p : outline ) mid = mid + p * ( 1.0f / static_cast<float>( outline.size() ) );
        const size_t n = outline.size();
        for ( size_t i = 0; i < n; ++i )
        {
            const Vector2 a = outline[i], c = outline[( i + 1 ) % n];
            for ( float side : { -1.0f, 1.0f } )
                b.quadFacing( { x + side * half, mid.y, mid.x }, { x + side * half, a.y, a.x }, { x + side * half, c.y, c.x },
                              { x + side * half, c.y, c.x }, { side, 0.0f, 0.0f }, steel );
            const Vector2 e = c - a;
            Vector2       out = { e.y, -e.x };
            if ( ( a.x - mid.x ) * out.x + ( a.y - mid.y ) * out.y < 0.0f ) out = out * -1.0f;
            b.quadFacing( { x - half, a.y, a.x }, { x + half, a.y, a.x }, { x + half, c.y, c.x }, { x - half, c.y, c.x },
                          { 0.0f, out.y, out.x }, scaleColor( steel, 1.08f ) );
        }
    };
    {
        MeshBuilder b;
        const Color steel = { 214, 218, 228, 255 }, tube = { 28, 28, 34, 255 }, post = { 60, 62, 70, 255 };
        const Color spring = { 150, 154, 164, 255 };
        // The long blade: flat on the ice from the heel to under the toes, its nose a rounded hook well ahead.
        blade( b, { { -0.285f, -0.070f }, { 0.150f, -0.070f }, { 0.180f, -0.068f }, { 0.200f, -0.063f }, { 0.212f, -0.054f },
                    { 0.214f, -0.045f }, { 0.205f, -0.040f }, { -0.280f, -0.042f }, { -0.288f, -0.050f } },
               0.0f, 0.0055f, steel );
        b.box( { 0.0f, -0.033f, -0.055f }, { 0.010f, 0, 0 }, { 0, 0.010f, 0 }, { 0, 0, 0.215f }, tube );
        b.box( { 0.0f, -0.012f, 0.0f }, { 0.016f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.028f }, post );
        b.box( { 0.0f, -0.012f, -0.205f }, { 0.016f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.030f }, post );
        // The clap's hinge under the ball of the foot and its spring.
        b.tube( { -0.018f, -0.022f, 0.022f }, { 0.018f, -0.022f, 0.022f }, 0.005f, 6, spring );
        b.box( { 0.0f, -0.016f, -0.03f }, { 0.004f, 0, 0 }, { 0, 0.004f, 0 }, { 0, 0, 0.03f }, spring );
        m_blade = b.build();
    }
    // The short track skate: a shorter, bent blade high on its holder, set to the left of the boot (towards the
    // curves) so the boot clears the ice when leaning far over.
    {
        MeshBuilder b;
        const Color steel = { 214, 218, 228, 255 }, holder = { 210, 210, 216, 255 };
        // Its rocker: the ground edge curved, high at both ends.
        blade( b, { { -0.27f, -0.064f }, { -0.15f, -0.071f }, { 0.0f, -0.072f }, { 0.10f, -0.070f }, { 0.14f, -0.066f },
                    { 0.155f, -0.058f }, { 0.150f, -0.050f }, { -0.27f, -0.050f } },
               0.018f, 0.0055f, steel );
        b.box( { 0.018f, -0.034f, -0.06f }, { 0.007f, 0, 0 }, { 0, 0.016f, 0 }, { 0, 0, 0.19f }, holder );
        b.box( { 0.010f, -0.010f, 0.0f }, { 0.018f, 0, 0 }, { 0, 0.010f, 0 }, { 0, 0, 0.035f }, holder );
        b.box( { 0.010f, -0.010f, -0.20f }, { 0.018f, 0, 0 }, { 0, 0.010f, 0 }, { 0, 0, 0.035f }, holder );
        m_short = b.build();
    }
    // Wrap-around glasses: a band of dark glass round the front of the face (its middle at the origin, z forward).
    {
        MeshBuilder b;
        const Color glass = { 24, 30, 44, 255 }, frame = { 230, 230, 236, 255 };
        const int   n = 6;
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = ( -0.5f + static_cast<float>( i ) / n ) * 2.2f, a1 = ( -0.5f + static_cast<float>( i + 1 ) / n ) * 2.2f;
            const float r = 0.098f;
            const Vector3 p0 = { r * std::sin( a0 ), 0.0f, r * std::cos( a0 ) - r }, p1 = { r * std::sin( a1 ), 0.0f, r * std::cos( a1 ) - r };
            b.quad( p0 + Vector3{ 0, -0.018f, 0 }, p1 + Vector3{ 0, -0.018f, 0 }, p1 + Vector3{ 0, 0.018f, 0 }, p0 + Vector3{ 0, 0.018f, 0 },
                    i == 0 || i == n - 1 ? frame : glass );
        }
        m_glasses = b.build();
    }
    // A rubber block of the curves.
    {
        MeshBuilder b;
        b.frustum( { 0.0f, 0.0f, 0.0f }, 0.07f, 0.075f, 0.05f, 10, { 30, 30, 34, 255 }, { 50, 50, 56, 255 }, true );
        m_block = b.build();
    }
}

void SkateMeshesS::unload()
{
    for ( Mesh *m : { &m_blade, &m_short, &m_glasses, &m_block } )
        if ( m->vertexCount ) UnloadMesh( *m );
    *this = SkateMeshesS{};
}

void animateFeet( SkaterS &s, float dt )
{
    StrideS    &st = s.m_stride;
    const float k = s.m_curve;
    // How far the other foot is through its stride (its drive, then its recovery): the gliding foot drifts with it.
    auto through = []( const FootS &f )
    {
        switch ( f.m_state )
        {
        case FootE::DRIVE: return 0.5f * f.m_p;
        case FootE::RECOVER: return 0.5f + 0.5f * f.m_q;
        default: return 1.0f;
        }
    };
    for ( int f = 0; f < 2; ++f )
    {
        FootS      &ft = st.m_foot[f];
        const float sg = f == 0 ? 1.0f : -1.0f;   // +1 the left foot (x is left)
        if ( ft.m_state == FootE::DRIVE )
            ft.m_ext = approach( ft.m_ext, smooth01( ft.m_p ) * ( 0.55f + 0.45f * ft.m_travel ), 30.0f, dt );
        else if ( ft.m_state == FootE::GLIDE || ft.m_state == FootE::HOVER )
            ft.m_ext = approach( ft.m_ext, 0.0f, 10.0f, dt );
        // On a straight: the gliding foot under the hip, the push straight out to the side and a little back, the
        // recovery lifted, the heel trailing high behind, the knee swinging in under the body, back under the hip.
        Vector3 straight{};
        switch ( ft.m_state )
        {
        case FootE::GLIDE: straight = { sg * 0.10f, 0.0f, 0.03f }; break;
        case FootE::DRIVE: straight = { sg * ( 0.10f + 0.60f * ft.m_ext ), 0.0f, 0.03f - 0.20f * ft.m_ext }; break;
        case FootE::RECOVER: straight = bezier( ft.m_from, { sg * 0.28f, 0.30f, -0.34f }, { sg * 0.11f, 0.04f, 0.02f }, smooth01( ft.m_q ) ); break;
        case FootE::HOVER: straight = { sg * 0.11f, 0.04f, 0.03f }; break;
        }
        // In a curve (a left turn): the right foot pushes out and crosses over in front of the left; the left foot
        // pushes under the body to the right, behind the right one, and comes back to the inside.
        Vector3     curve{};
        const float u = smooth01( through( st.m_foot[1 - f] ) );
        if ( f == 1 )
            switch ( ft.m_state )
            {
            case FootE::GLIDE: curve = Vector3Lerp( { 0.22f, 0.0f, 0.13f }, { -0.08f, 0.0f, 0.0f }, u ); break;
            case FootE::DRIVE: curve = { -0.08f - 0.52f * ft.m_ext, 0.0f, -0.12f * ft.m_ext }; break;
            case FootE::RECOVER: curve = bezier( ft.m_from, { -0.04f, 0.26f, 0.06f }, { 0.22f, 0.03f, 0.13f }, smooth01( ft.m_q ) ); break;
            case FootE::HOVER: curve = { 0.22f, 0.03f, 0.13f }; break;
            }
        else
            switch ( ft.m_state )
            {
            case FootE::GLIDE: curve = Vector3Lerp( { 0.10f, 0.0f, 0.0f }, { 0.06f, 0.0f, 0.0f }, u ); break;
            case FootE::DRIVE: curve = { 0.06f - 0.60f * ft.m_ext, 0.0f, -0.17f * ft.m_ext }; break;
            case FootE::RECOVER: curve = bezier( ft.m_from, { -0.22f, 0.17f, -0.26f }, { 0.10f, 0.03f, 0.0f }, smooth01( ft.m_q ) ); break;
            case FootE::HOVER: curve = { 0.10f, 0.03f, 0.0f }; break;
            }
        // Short track: the pushes shorter (the lean is far deeper), the feet closer.
        Vector3 target = Vector3Lerp( straight, curve, k );
        if ( s.m_short ) target.x *= lerpf( 1.0f, 0.72f, k );
        // The start's first steps: on the blade's tips, out in a V, short.
        ft.m_at = approach3( ft.m_at, target, 26.0f, dt );
        // The clap: at the end of the push the heel lifts off the blade, it snaps back as the foot leaves the ice.
        float clap = 0.0f;
        if ( !s.m_short )
        {
            if ( ft.m_state == FootE::DRIVE ) clap = smooth01( ( ft.m_ext - 0.7f ) / 0.25f );
            if ( ft.m_state == FootE::RECOVER ) clap = 1.0f - smooth01( ft.m_q / 0.18f );
        }
        ft.m_clap = clap;
    }
}

void poseSkater( const Figure &figure, SkaterS &s, float clock )
{
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> P;
    const SkinModel &m = figure.body( s.m_body );
    const int        tpose = figure.clip( s.m_body, "A_TPose" );
    const int        pelvis = m.bone( "pelvis" ), neck = m.bone( "neck_01" ), head = m.head();
    const bool       upright = s.m_stance == StanceE::STAND || s.m_stance == StanceE::CHEER;
    const StrideS   &st = s.m_stride;
    float            roll = s.m_roll;

    if ( upright )
    {
        // Standing about: the idle clip, lifted onto the skates.
        m.sample( figure.idleClip( s.m_body ), clock + s.m_t0 * 0.37f, P );
        m.shift( P, pelvis, { 0.0f, 0.07f, 0.0f } );
        if ( s.m_stance == StanceE::CHEER )
        {
            const float up = smooth01( s.m_stanceTime * 2.5f );
            for ( int side = 0; side < 2; ++side )
            {
                const std::string sfx = side == 0 ? "_l" : "_r";
                const float       sg = side == 0 ? 1.0f : -1.0f;
                const float       wave = 0.06f * std::sin( clock * 7.0f + side * 2.0f );
                m.reach( P, m.bone( "upperarm" + sfx ), m.bone( "lowerarm" + sfx ), m.bone( "hand" + sfx ),
                         Vector3Lerp( P[m.bone( "hand" + sfx )].translation, { sg * ( 0.36f + wave ), 2.12f, 0.12f }, up ),
                         { sg * 0.6f, 0.0f, -0.6f } );
            }
        }
        for ( int f = 0; f < 2; ++f )
        {
            const int     ball = m.bone( f == 0 ? "ball_l" : "ball_r" );
            const Vector3 b = P[ball].translation;
            s.m_blade[f] = frameOf( { b.x, b.y - 0.015f, b.z }, { 0, 1, 0 }, { 0, 0, 1 } );
        }
        roll = 0.0f;
    }
    else
    {
        m.sample( tpose >= 0 ? tpose : figure.idleClip( s.m_body ), 0.0f, P );
        // The stance: the hips' height and place, the back's lean from upright (the line from the hips to the neck).
        // Racing, the back lies nearly flat, 18 degrees above the ice with the hands on it, 24 with the arms swinging
        // (the chest comes up a little for them); the knees bent to about 95 degrees, the hips behind the blades.
        float       hipY = 0.72f, hipZ = -0.17f;
        float       lean = lerpf( 70.0f, 76.0f, s.m_backBlend ) * DegToRad;
        const float t = s.m_stanceTime;
        float       kick = 0.0f;
        if ( s.m_lunge >= 0.0f ) kick = s.m_lunge < 0.55f ? smooth01( s.m_lunge / 0.2f ) : 1.0f - smooth01( ( s.m_lunge - 0.55f ) / 0.5f );
        switch ( s.m_stance )
        {
        case StanceE::START:
            // Crouched at the line, deeper at "Ready"; out of it the first strides run on the blades' tips.
            hipY = 0.70f;
            hipZ = -0.12f;
            lean = 52.0f * DegToRad;
            break;
        case StanceE::COAST:
        {
            const float up = smooth01( t / 2.5f );
            hipY = lerpf( 0.76f, 0.90f, up );
            hipZ = lerpf( -0.16f, -0.08f, up );
            lean = lerpf( lean, 38.0f * DegToRad, up );
            break;
        }
        case StanceE::FALL:
            hipY = 0.40f;
            hipZ = -0.05f;
            lean = 20.0f * DegToRad;
            break;
        default:
        {
            // Racing: a little lower at full speed; up and down with the push; the lunge drops the hips.
            const float early = s.m_short ? 0.0f : 1.0f - smooth01( s.m_v / 7.0f );
            hipY = 0.70f - 0.02f * s.m_curve + s.m_bob + 0.05f * early - 0.12f * kick;
            hipZ = -0.17f - 0.10f * kick;
            lean = lerpf( lean, 50.0f * DegToRad, early ) - 12.0f * DegToRad * kick;
            // Short track: lower in the knees and tighter (the feet closer, the curves far deeper), the back a little
            // higher than on the long track's straights, for the quick steps and the looks over the shoulder in the pack.
            if ( s.m_short )
            {
                lean -= 6.0f * DegToRad;
                hipY -= 0.03f;
            }
            break;
        }
        }
        // The weight over the gliding foot: the hips follow it sideways.
        float weightX = 0.0f;
        if ( st.m_last >= 0 )
        {
            const int    p = st.m_last, g = 1 - p;
            const FootS &pf = st.m_foot[p];
            const float  ext = pf.m_state == FootE::DRIVE ? pf.m_ext : 1.0f;
            weightX = lerpf( toBody( st.m_foot[p].m_at, roll ).x * 0.4f, toBody( st.m_foot[g].m_at, roll ).x, ext ) * 0.7f;
            if ( s.m_stance != StanceE::SKATE ) weightX = 0.0f;
        }
        m.shift( P, pelvis, Vector3{ weightX, hipY, hipZ } - P[pelvis].translation );
        bendBack( m, P, lean, -weightX * 0.6f + ( s.m_stance == StanceE::SKATE ? 0.10f * s.m_curve : 0.0f ) );
        // The head up again, the neck stretched back out of the flat back: the eyes on the ice some ten metres ahead;
        // into the curve, towards its exit.
        if ( neck >= 0 ) m.turn( P, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, -lean * 0.55f ), P[neck].translation );
        if ( head >= 0 )
        {
            m.turn( P, head, QuaternionFromAxisAngle( { 1, 0, 0 }, -lean * 0.42f - 0.10f ), P[head].translation );
            m.turn( P, head, QuaternionFromAxisAngle( { 0, 1, 0 }, s.m_headYaw ), P[head].translation );
        }

        // The legs: each ankle from its blade's contact with the ice. A blade leans with the body; the pushing one
        // further, onto its inner edge, as the leg reaches out.
        for ( int f = 0; f < 2; ++f )
        {
            const FootS      &ft = st.m_foot[f];
            const float       sg = f == 0 ? 1.0f : -1.0f;
            const std::string sfx = f == 0 ? "_l" : "_r";
            const int         thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx );
            const int         ball = m.bone( "ball" + sfx );
            Vector3           contact = ft.m_at;
            float             toeOut = 0.0f;
            switch ( s.m_stance )
            {
            case StanceE::START:
            {
                // The front foot along the line's direction, the back one turned out behind it.
                const float go = smooth01( t / 0.4f );
                contact = f == 0 ? Vector3{ 0.08f, 0.0f, 0.22f } : Vector3{ -0.16f, 0.0f, -0.30f };
                toeOut = f == 0 ? 0.25f : -1.05f * go;
                break;
            }
            case StanceE::COAST: contact = { sg * 0.13f, 0.0f, f == 0 ? 0.10f : -0.05f }; break;
            case StanceE::FALL: contact = { sg * 0.20f, 0.05f, 0.60f }; break;
            default:
                // The pushing foot turns its toe out as it pushes; out of the start it runs in a V.
                toeOut = sg * ( ft.m_state == FootE::DRIVE ? 0.08f + 0.10f * ft.m_ext : 0.03f );
                toeOut += sg * 0.45f * ( 1.0f - smooth01( s.m_v / 6.0f ) ) * ( s.m_short ? 0.6f : 1.0f );
                break;
            }
            // The lunge: the front blade kicked far ahead, the other leg trailing with its knee down.
            if ( kick > 0.0f && s.m_stance == StanceE::SKATE )
            {
                const bool front = st.m_last < 0 ? f == 0 : f != st.m_last;
                contact = Vector3Lerp( contact, front ? Vector3{ sg * 0.08f, 0.0f, 0.62f } : Vector3{ sg * 0.12f, 0.02f, -0.62f }, kick );
            }
            const Vector3 hip = P[thigh].translation;
            const Vector3 hipLevel = toBody( hip, -roll );
            float         edge = roll;
            if ( s.m_stance == StanceE::SKATE && ft.m_state == FootE::DRIVE )
                edge += std::atan2( hipLevel.x - contact.x, std::max( 0.3f, hipLevel.y ) ) * 0.85f;
            else if ( s.m_stance == StanceE::SKATE )
                edge += std::atan2( hipLevel.x - contact.x, std::max( 0.3f, hipLevel.y ) ) * 0.35f;
            const Vector3 upLevel = { std::sin( edge ), std::cos( edge ), 0.0f };
            const float   clapRise = 0.13f * std::sin( ft.m_clap * 0.40f );
            Vector3       ankle = toBody( contact + upLevel * BladeH + Vector3{ 0.0f, clapRise, 0.0f }, roll );
            // Out of reach: drawn in towards the hip.
            const Vector3 toAnkle = ankle - hip;
            if ( Vector3Length( toAnkle ) > Reach ) ankle = hip + Vector3Normalize( toAnkle ) * Reach;
            m.reach( P, thigh, calf, foot, ankle, { sg * 0.22f, -0.05f, 1.0f } );
            // The foot along its blade, its toe pitched down by the clap (or hanging in the air).
            const float   air = ft.m_state == FootE::RECOVER ? 0.25f * std::sin( Pi * ft.m_q ) : 0.0f;
            const float   pitch = 26.4f * DegToRad + 0.40f * ft.m_clap + air;
            const Vector3 alongLevel = { std::sin( toeOut ) * std::cos( pitch ), -std::sin( pitch ), std::cos( toeOut ) * std::cos( pitch ) };
            const Vector3 along = toBody( alongLevel, roll );
            const Vector3 now = Vector3Normalize( P[ball].translation - P[foot].translation );
            m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
            // The blade from the hinge under the ball: flat along the heading's direction of its toe, on its edge.
            const Vector3 up = toBody( upLevel, roll );
            const Vector3 fwd = toBody( { std::sin( toeOut ), 0.0f, std::cos( toeOut ) }, roll );
            const Vector3 b = P[ball].translation - up * 0.015f;
            s.m_blade[f] = frameOf( b, up, fwd );
        }

        // The arms: on the back, swinging, or (short track) the left hand down on the ice in the curve.
        const Vector3 s1 = P[m.bone( "spine_01" )].translation, s2 = P[m.bone( "spine_02" )].translation;
        const Vector3 axis = Vector3Normalize( P[neck].translation - s1 );
        const Vector3 lateral = { 1.0f, 0.0f, 0.0f };
        const Vector3 backN = Vector3Normalize( Vector3CrossProduct( axis, lateral ) );   // out of the back
        for ( int side = 0; side < 2; ++side )
        {
            const std::string sfx = side == 0 ? "_l" : "_r";
            const float       sg = side == 0 ? 1.0f : -1.0f;
            const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
            const Vector3 sh = P[upper].translation;
            // On the back: the hands on the lower back, the left under the right, the elbows out.
            const Vector3 small = s1 + ( s2 - s1 ) * 0.4f + backN * 0.12f;
            const Vector3 onBack = small + lateral * ( sg * 0.03f ) + backN * ( side == 0 ? 0.0f : 0.035f ) - axis * 0.02f;
            // Swinging: each arm a nearly straight pendulum from its shoulder, square to the flat back. The arm of the
            // pushing leg's side swings back and up until its hand is over the back, the other forward and in, its
            // hand under the chin; under the body they pass low over the ice. A sprinter's swing is wide, a tired or
            // slow one shorter.
            const float   sw = s.m_swing * sg;   // +1 this arm forward (m_swing: +1 the right arm back)
            const float   wide = lerpf( 0.75f, 1.0f, clampf( ( s.m_v - 6.0f ) / 6.0f, 0.0f, 1.0f ) );
            const float   th = sw * wide * ( sw > 0.0f ? 82.0f : 112.0f ) * DegToRad;
            Vector3       armDir = axis * std::sin( th ) - backN * std::cos( th );
            armDir = Vector3Normalize( armDir + lateral * ( sg * ( sw > 0.0f ? -0.45f * sw : 0.25f * -sw ) ) );
            const Vector3 swing = sh + armDir * 0.47f;
            // (The elbow's point turns with the arm: back while it hangs, down when it is forward, up when it is back.)
            const Vector3 elbow = axis * -std::cos( th ) - backN * std::sin( th ) + lateral * ( sg * 0.35f );
            float         backW = s.m_backBlend;
            // In a curve the inner (left) hand stays on the back, the right arm swings unless both are held back.
            if ( side == 0 ) backW = std::max( backW, s.m_curve * 0.9f );
            Vector3 target = Vector3Lerp( swing, onBack, backW );
            Vector3 bend = Vector3Lerp( elbow, lateral * ( sg * 1.0f ) + backN * 0.7f, backW );
            switch ( s.m_stance )
            {
            case StanceE::START:
                // One arm forward over the front knee, the other back.
                target = side == 0 ? sh - backN * 0.38f + axis * 0.30f - lateral * 0.05f : sh - axis * 0.40f + backN * 0.10f + lateral * ( sg * 0.10f );
                bend = backN * -0.5f + lateral * ( sg * 0.5f );
                break;
            case StanceE::COAST:
            {
                // Up and gliding out: the hands come onto the knees.
                const int     knee = m.bone( "calf" + sfx );
                const Vector3 k = P[knee].translation + Vector3{ sg * 0.02f, 0.06f, 0.07f };
                target = Vector3Lerp( target, k, smooth01( t / 1.5f ) );
                break;
            }
            case StanceE::FALL: target = sh + Vector3{ sg * 0.45f, -0.1f, 0.25f }; break;
            default: break;
            }
            // Short track: the left hand down to the ice, inside the left blade, its fingertips on the ice.
            if ( side == 0 && s.m_handBlend > 0.01f && s.m_stance == StanceE::SKATE )
            {
                const Vector3 ice = toBody( { 0.62f, 0.05f, 0.30f }, roll );
                target = Vector3Lerp( target, ice, s.m_handBlend );
                bend = Vector3Lerp( bend, Vector3{ 0.6f, 0.4f, -0.5f }, s.m_handBlend );
            }
            m.reach( P, upper, lower, hand, target, bend );
        }
    }

    // The feelings after the race (Cheer.h) over the skater's pose: a win's by itself in the CHEER stance, the others'
    // as the sport sets them; the blades go with the feet.
    const float feelT = s.m_feelT >= 0.0f ? s.m_feelT : s.m_stance == StanceE::CHEER ? s.m_stanceTime : -1.0f;
    if ( feelT >= 0.0f && s.m_stance != StanceE::FALL )
    {
        if ( !s.m_feel ) s.m_feel = std::make_shared<SkaterFeelS>();
        Cheer &ch = s.m_feel->m_cheer;
        if ( !ch.on() )
            ch.start( s.m_feelT >= 0.0f ? static_cast<CheerResultE>( s.m_feelKind ) : CheerResultE::WIN,
                      static_cast<unsigned>( s.m_t0 * 13.0f ) + static_cast<unsigned>( s.m_name.size() ) * 7u + 1u, false );
        ch.pose( m, feelT, P );
        for ( int f = 0; f < 2; ++f ) s.m_blade[f] = ch.carry( s.m_blade[f], m.bone( f == 0 ? "foot_l" : "foot_r" ) );
    }
    else if ( s.m_feel )
        s.m_feel->m_cheer.stop();

    // The hood (or the short track's helmet) and the glasses on the head.
    {
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    hood = P[head].translation + up * 0.095f - fwd * ( s.m_short ? 0.0f : 0.022f );
        const Matrix     rot = frameOf( { 0, 0, 0 }, up, fwd );
        s.m_hoodAt = MatrixMultiply( MatrixMultiply( s.m_short ? MatrixScale( 1.06f, 0.95f, 1.10f ) : MatrixScale( 0.93f, 0.86f, 0.98f ), rot ),
                                     MatrixTranslate( hood.x, hood.y, hood.z ) );
        const Vector3 g = P[head].translation + up * 0.075f + fwd * 0.098f;
        s.m_glassesAt = frameOf( g, up, fwd );
    }
    // Into the world: the lean into the curve about the blades' line, the heading, the place on the ice. A fall
    // lays the body on its side, sliding outwards.
    float lie = 0.0f;
    if ( s.m_stance == StanceE::FALL ) lie = -1.35f * smooth01( s.m_stanceTime / 0.35f );
    const float yaw = std::atan2( s.m_fwd.x, s.m_fwd.z );
    s.m_world = MatrixMultiply( MatrixMultiply( MatrixRotateZ( -( roll + lie ) ), MatrixRotateY( yaw ) ),
                                MatrixTranslate( s.m_pos.x, s.m_pos.y + ( lie != 0.0f ? 0.12f * smooth01( s.m_stanceTime / 0.35f ) : 0.0f ), s.m_pos.z ) );
    // A real fall (Tumble.h) in place of the plain lying on the side: the blades gone from under the skater, thrown
    // onto the hip with the race's speed, the long slide on the ice (it grips little) on the sport's own way out
    // into the padding, up again in time to race on.
    bool tumbling = false;
    if ( s.m_stance == StanceE::FALL )
    {
        if ( !s.m_feel ) s.m_feel = std::make_shared<SkaterFeelS>();
        SkaterFeelS &f = *s.m_feel;
        const float  from = clock - s.m_stanceTime;
        if ( !f.m_fall.on() || std::fabs( from - f.m_from ) > 0.4f )
        {
            f.m_from = from;
            f.m_ice = s.m_pos.y;
            TumbleStartS ts;
            ts.m_frame = MatrixMultiply( MatrixMultiply( MatrixRotateZ( -roll ), MatrixRotateY( yaw ) ),
                                         MatrixTranslate( s.m_pos.x, s.m_pos.y, s.m_pos.z ) );
            ts.m_vel = s.m_fwd * std::max( s.m_v, 4.0f );
            ts.m_side = -1.0f;   // (the ovals turn left: thrown out to the right)
            ts.m_cause = TumbleCauseE::SIDE;
            ts.m_gear = TumbleGearE::SKATES;
            ts.m_grip = 0.35f;
            ts.m_seed = static_cast<unsigned>( s.m_t0 * 17.0f ) + static_cast<unsigned>( s.m_dist ) * 3u + 5u;
            ts.m_spin = clampf( s.m_v / 14.0f, 0.5f, 1.0f );
            ts.m_quick = true;
            ts.m_upBy = 2.6f;
            ts.m_face = s.m_fwd;
            f.m_fall.start( ts, []( const void *c, float, float ) { return *static_cast<const float *>( c ); }, &f.m_ice );
        }
        f.m_fall.at( s.m_stanceTime );
        f.m_fall.pose( m, P );
        for ( int k = 0; k < 2; ++k ) s.m_blade[k] = f.m_fall.carry( s.m_blade[k], m.bone( k == 0 ? "foot_l" : "foot_r" ) );
        s.m_hoodAt = f.m_fall.carry( s.m_hoodAt, head );
        s.m_glassesAt = f.m_fall.carry( s.m_glassesAt, head );
        s.m_world = f.m_fall.frameAt( s.m_pos );
        tumbling = true;
    }

    // The motion layer: the blades on the ice but for a foot coming back through the air, the short track's hand on
    // the ice; a push, the player's, shows at once. The blades and the hood go with their bones.
    {
        if ( !s.m_motion ) s.m_motion = std::make_shared<Motion>();
        static const MotionTuneS tune = []()
        {
            MotionTuneS t;
            t.m_weight = 0.4f;
            return t;
        }();
        MotionCueS cue;
        cue.m_world = s.m_world;
        cue.m_clock = clock;
        cue.m_tune = &tune;
        cue.m_feet[0] = cue.m_feet[1] = s.m_stance == StanceE::FALL ? 0.0f : 1.0f;
        if ( !upright && s.m_stance != StanceE::FALL )
            for ( int f = 0; f < 2; ++f )
            {
                const FootE state = st.m_foot[f].m_state;
                cue.m_feet[f] = state == FootE::GLIDE || state == FootE::DRIVE ? 1.0f : 0.0f;
            }
        cue.m_hands[0] = s.m_stance == StanceE::SKATE ? clampf( s.m_handBlend, 0.0f, 1.0f ) : 0.0f;
        cue.m_snap = st.m_since < 0.12f ? 1.0f : 0.0f;
        if ( tumbling ) s.m_feel->m_fall.cue( cue, s.m_world );
        if ( feelT >= 0.0f && s.m_feel && s.m_feel->m_cheer.on() ) s.m_feel->m_cheer.cue( cue );
        s.m_motion->apply( m, P, cue );
        if ( s.m_motion->active() )
        {
            for ( int f = 0; f < 2; ++f )
                s.m_blade[f] = s.m_motion->carry( s.m_blade[f], m.bone( f == 0 ? "foot_l" : "foot_r" ) );
            s.m_hoodAt = s.m_motion->carry( s.m_hoodAt, head );
            s.m_glassesAt = s.m_motion->carry( s.m_glassesAt, head );
        }
    }
    m.skin( P, s.m_bones );
    s.m_poseAge = 0.0f;
}

void drawSkater( Renderer &r, const Figure &figure, const SkaterS &s, const SkateMeshesS &meshes )
{
    if ( !figure.ready() || s.m_bones.empty() ) return;
    // The computer's skaters in their nation's layout, the players in their own.
    r.setSuit( s.m_suitA, s.m_suitB, s.m_suitC, s.m_human >= 0 ? 0 : suitLayout( s.m_nation ), suitAccent( s.m_nation ) );
    const SkinModel &m = figure.body( s.m_body );
    // The computer's skaters each a build of their own (by the name), on the bones only: the blades stay on the ice.
    const LooksS               looks = s.m_human >= 0 ? LooksS{} : looksOf( s.m_name, s.m_body == 1 );
    const std::vector<Matrix> &bones = withBuild( m, s.m_bones, looks );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], bones.data(),
                       static_cast<int>( bones.size() ), s.m_world );
    }
    const Color helmet = s.m_short ? mixColor( s.m_suitB, { 250, 250, 250, 255 }, 0.4f ) : s.m_suitA;
    r.draw( figure.helmet(), SurfaceE::PLAIN, MatrixMultiply( s.m_hoodAt, s.m_world ), helmet );
    if ( r.inShadowPass() ) return;
    r.draw( meshes.m_glasses, SurfaceE::PLAIN, MatrixMultiply( s.m_glassesAt, s.m_world ) );
    for ( int f = 0; f < 2; ++f )
        r.draw( s.m_short ? meshes.m_short : meshes.m_blade, SurfaceE::PLAIN, MatrixMultiply( s.m_blade[f], s.m_world ) );
}

std::string sideName( int foot, bool gamepad, int players, int player )
{
    if ( gamepad ) return triggerName( foot == 1 );
    if ( players > 1 && player == 1 ) return foot == 0 ? L( "Pfeil links", "Left arrow" ) : L( "Pfeil rechts", "Right arrow" );
    return foot == 0 ? "A" : "D";
}

void drawStrokeCue( const Ui &ui, const SkaterS &s, float curve, float cx, float y, float k, bool gamepad, int players, int player, float wide )
{
    const StrideS &st = s.m_stride;
    const Color    warn = { 255, 190, 60, 255 }, bad = badColor();
    const float    T = strideBeat( s.m_v, curve ), win = st.m_window;
    const int      next = st.m_last == 0 ? 1 : st.m_last == 1 ? 0 : -1;
    const float    until = st.m_last < 0 ? 0.0f : T - st.m_since;   // seconds until the beat (negative: late)
    const Vector2  mid = { cx, y + 40 * k };
    const float    gap = 100 * k;
    // The two sides' glyphs: the next one lit, the other one dim.
    for ( int f = 0; f < 2; ++f )
        drawCueGlyph( ui, { mid.x + ( f == 0 ? -gap : gap ), mid.y }, k, sideName( f, gamepad, players, player ),
                      next == f || next < 0 );
    // The ring closes onto the next glyph over a beat; it is green while a push would be on the beat, amber before it,
    // red when the beat has gone by.
    if ( next >= 0 || st.m_last < 0 )
        for ( const float side : { -1.0f, 1.0f } )
        {
            if ( next >= 0 && ( next == 0 ? -1.0f : 1.0f ) != side ) continue;
            CueS cue;
            cue.m_centre = { next < 0 ? mid.x + side * gap : mid.x + ( next == 0 ? -gap : gap ), mid.y };
            cue.m_scale = k;
            cue.m_until = st.m_last < 0 ? 0.0f : until;
            cue.m_lead = T;
            cue.m_perfect = cue.m_late = win * T;
            cue.m_target = 21.0f;
            cue.m_spread = 30.0f;
            drawCue( cue );
        }
    // The word on the last push above the cue; "far" beside it when a bad rhythm carries the skater wide.
    if ( st.m_flash >= 0.0f )
    {
        CueVerdictE v = CueVerdictE::WRONG_SIDE;
        switch ( st.m_timing )
        {
        case -2: v = CueVerdictE::SLIPPED; break;
        case -1: v = CueVerdictE::EARLY; break;
        case 0: v = st.m_perfect ? CueVerdictE::PERFECT : CueVerdictE::GOOD; break;
        case 1: v = CueVerdictE::LATE; break;
        default: break;
        }
        drawCueVerdict( ui, v, st.m_flash * 1.1f, mid.x, y - 24 * k, k );
    }
    if ( wide > 0.0f )
        ui.text( L( "weit", "wide" ), mid.x + gap + 62 * k, mid.y - 13 * k, 24 * k, wide > 0.6f ? bad : warn, AlignE::LEFT );
}

void tapPilot( const SkaterS &s, TapPilotS &p, Rng &rng, float curve, bool sprint, float dt, SkateInputS &out )
{
    out = SkateInputS{};
    if ( p.m_miss > 1.5f ) return;   // does nothing at all
    const StrideS &st = s.m_stride;
    const float    T = strideBeat( s.m_v, curve );
    if ( st.m_pushes != p.m_seen )
    {
        p.m_seen = st.m_pushes;
        p.m_delay = T + p.m_error * rng.range( -1.0f, 1.0f );
        if ( rng.uniform() < p.m_miss ) p.m_delay += T;
    }
    if ( p.m_down < 0.0f && st.m_since >= p.m_delay )
    {
        p.m_down = 0.0f;
        p.m_side = st.m_last == 1 ? 0 : 1;
    }
    if ( p.m_down >= 0.0f )
    {
        ( p.m_side == 0 ? out.m_pushL : out.m_pushR ) = 1.0f;
        p.m_down += dt;
        if ( p.m_down > 0.05f ) p.m_down = -1.0f;
    }
    out.m_hold = sprint;
}

}   // namespace coldgold
