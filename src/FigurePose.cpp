/**
 * @file FigurePose.cpp
 * @brief The jumper's postures, from the bar to the end of the outrun, set on the skeleton by hand.
 *
 * Each phase of the jump is a posture in the skis' frame (x to his left, y up from the soles, z forward along the
 * skis), and the jump's look blends them by its weights; so every change of phase is a glide from one posture into
 * the next, nothing jumps. What they look like, as on a World Cup hill:
 *  - on the bar the seat rests on it, the skis lie in the track ahead, the knees are bent about a right angle, the
 *    upper body is upright to the world (so it leans back against the steep track) and the hands hold the bar beside
 *    the hips; a look down to the table, then ahead again; the push-off shoves the hands against the bar until the
 *    arms are long, then they let go and swing back;
 *  - the inrun tuck is deep: the knees far forward over the toes, the seat behind the heels, the back flat and only
 *    rising a little towards the head, the chest on the thighs, the arms laid back along the body with the hands
 *    beside and behind the seat, the eyes ahead down the track; the stick's corrections shift the hips;
 *  - the take-off drives the hips forward rather than up, the legs straighten explosively, the arms come forward and
 *    down to the sides and the upper body stays low over the skis;
 *  - in the air the body lays itself down over the skis as they come up and open into the V, almost parallel to them
 *    and far forward, the hips stretched, the arms close along the body and a little away from it, the hands open
 *    with the palms down, the head up looking ahead; the stick and the gusts move the hands and the hips;
 *  - for the landing the upper body rises, the V closes, the arms go out to the sides at shoulder height and one
 *    ski slides forward: the telemark, its knees giving under the impact; too late for it, both feet stay side by
 *    side in a squat;
 *  - in the outrun he stands up and glides, brakes in a snowplough and turns his skis across to stop, then lifts his
 *    arms, waves and raises a ski after a good jump, or shakes his head after a poor one;
 *  - a fall throws him about and rolls him over, then he slides on his back and sits up.
 *
 * @author Rene Weller
 */
#include "Figure.h"

namespace coldgold
{

namespace
{

constexpr float AnkleX = 0.11f;     ///< the ankles off the middle in the track (the skis 0.22 m apart, World's grooves)
constexpr float AnkleY = 0.095f;    ///< the ankle over the ski's sole (ski, binding, boot)
constexpr float AnkleZ = -0.09f;    ///< the ankle behind the binding
constexpr float FootDown = 26.4f;   ///< the foot from the ankle to its ball, below the ski's line (deg)
constexpr float FootLength = 0.174f;   ///< ankle to ball (m)
/// The start bar as World draws it (buildStructures(), drawGateBar()): this far behind the feet at the gate ...
constexpr float BarBack = 0.58f;
/// ... and its top this high over the skis' soles (0.40 m over the deck to its middle, 0.045 m thick, the figure
/// 0.035 m over the deck).
constexpr float BarTop = 0.41f;

/** @brief A posture of the sport, in the skis' frame (x to his left, y up from the soles, z forward). */
struct PostureS
{
    Vector3 m_pelvis;     ///< the pelvis bone
    float   m_tilt;       ///< the pelvis tipped forward (deg)
    float   m_lean;       ///< the chest's lean forward from the skis' normal (deg)
    float   m_round;      ///< 0: the back bends low and stays flat, 1: the bend spread along the spine
    float   m_side;       ///< the spine bent to his left (deg)
    float   m_gaze;       ///< where the eyes look, degrees above the skis' line
    float   m_shake;      ///< the head turned to his left (deg)
    Vector3 m_footL;      ///< left ankle
    Vector3 m_footR;      ///< right ankle
    float   m_heelL;      ///< left heel lifted, the ball of the foot still on the ski (deg the foot tips down)
    float   m_heelR;      ///< right heel
    float   m_liftL;      ///< left ski lifted with the foot, its tip up (deg)
    float   m_liftR;      ///< right ski
    float   m_yawL;       ///< left ski's tip turned to his left (deg)
    float   m_yawR;       ///< right ski's tip turned to his left (deg)
    float   m_rollL;      ///< left ski rolled, its outer edge down (deg)
    float   m_rollR;      ///< right ski rolled, its outer edge down (deg)
    float   m_knees;      ///< the knees pushed out (positive) or in
    Vector3 m_handL;      ///< left hand from its shoulder in arm lengths: down the body, out, to the back
    Vector3 m_handR;      ///< right hand likewise (out to his right)
    Vector3 m_gripL;      ///< left hand at a fixed place (skis' frame), weighted by m_grip
    Vector3 m_gripR;      ///< right hand at a fixed place
    float   m_grip;       ///< 0..1 the hands hold fixed places (the bar)
    Vector3 m_releaseL;   ///< the blend only: where the holding hands go when the place is out of reach
    Vector3 m_releaseR;   ///< ... the right one
    Vector3 m_elbow;      ///< where the elbows point: down the body, out, to the back
    Vector3 m_palm;       ///< where the palms face: down the body, out, to the back
    float   m_curl;       ///< the fingers closed, 0..1
};

/**
 * @brief Adds a weighted posture to a blend. The hands held at fixed places add apart from those placed from the
 *        shoulders, so the arm stage can let go of a place out of reach.
 * @param[in,out] a  the blend so far
 * @param[in]     b  the posture
 * @param[in]     w  its weight
 */
void accumulate( PostureS &a, const PostureS &b, float w )
{
    a.m_pelvis = a.m_pelvis + b.m_pelvis * w;
    a.m_tilt += b.m_tilt * w;
    a.m_lean += b.m_lean * w;
    a.m_round += b.m_round * w;
    a.m_side += b.m_side * w;
    a.m_gaze += b.m_gaze * w;
    a.m_shake += b.m_shake * w;
    a.m_footL = a.m_footL + b.m_footL * w;
    a.m_footR = a.m_footR + b.m_footR * w;
    a.m_heelL += b.m_heelL * w;
    a.m_heelR += b.m_heelR * w;
    a.m_liftL += b.m_liftL * w;
    a.m_liftR += b.m_liftR * w;
    a.m_yawL += b.m_yawL * w;
    a.m_yawR += b.m_yawR * w;
    a.m_rollL += b.m_rollL * w;
    a.m_rollR += b.m_rollR * w;
    a.m_knees += b.m_knees * w;
    const float free = w * ( 1.0f - b.m_grip ), held = w * b.m_grip;
    a.m_handL = a.m_handL + b.m_handL * free;
    a.m_handR = a.m_handR + b.m_handR * free;
    a.m_releaseL = a.m_releaseL + b.m_handL * held;
    a.m_releaseR = a.m_releaseR + b.m_handR * held;
    a.m_gripL = a.m_gripL + b.m_gripL * held;
    a.m_gripR = a.m_gripR + b.m_gripR * held;
    a.m_grip += held;
    a.m_elbow = a.m_elbow + b.m_elbow * w;
    a.m_palm = a.m_palm + b.m_palm * w;
    a.m_curl += b.m_curl * w;
}

/**
 * @param[in] p  a point on his left
 * @return the same on his right
 */
Vector3 mirror( Vector3 p )
{
    return { -p.x, p.y, p.z };
}

/**
 * @brief Turns a vector about the x axis.
 * @param[in] v    the vector
 * @param[in] deg  degrees, positive leans it forward (y towards z)
 * @return the turned vector
 */
Vector3 pitched( Vector3 v, float deg )
{
    const float c = std::cos( deg * DegToRad ), s = std::sin( deg * DegToRad );
    return { v.x, v.y * c - v.z * s, v.y * s + v.z * c };
}

/**
 * @brief How far the ankle rises when the heel comes off the ski and the ball stays on it.
 * @param[in] heel  degrees the foot tips down
 * @return metres
 */
float heelRise( float heel )
{
    return FootLength * ( std::sin( ( FootDown + heel ) * DegToRad ) - std::sin( FootDown * DegToRad ) );
}

/**
 * @brief A smooth window in time: rises over a ramp from its start, falls over a ramp from its end.
 * @param[in] t     the time
 * @param[in] from  its start
 * @param[in] to    its end
 * @param[in] ramp  how long a ramp takes
 * @return 0..1
 */
float window( float t, float from, float to, float ramp )
{
    return smooth01( ( t - from ) / ramp ) * ( 1.0f - smooth01( ( t - to ) / ramp ) );
}

/**
 * @brief Both feet in the track.
 * @param[in,out] q  the posture
 */
void inTrack( PostureS &q )
{
    q.m_footL = { AnkleX, AnkleY, AnkleZ };
    q.m_footR = mirror( q.m_footL );
    q.m_knees = 0.15f;
}

/**
 * @brief Seated on the bar, the push-off and the look down the inrun.
 * @param[in] pose  the look
 * @return the posture
 */
PostureS seated( const PoseS &pose )
{
    // Upright to the world: the steep track's angle taken off the lean, so he leans back against it.
    const float slope = pose.m_skiPitch / DegToRad;
    const float look = smooth01( pose.m_look );
    PostureS    q = {};
    inTrack( q );
    q.m_pelvis = { 0.0f, BarTop + 0.085f, -BarBack - 0.02f };
    q.m_tilt = -6.0f + slope;
    q.m_lean = 30.0f + 8.0f * look + slope;
    q.m_round = 0.75f;
    q.m_gaze = lerpf( -12.0f, -50.0f, look ) - slope;
    // The hands on the bar beside the hips; slid away from it, the arms stretch back until it is out of reach.
    q.m_grip = 1.0f;
    q.m_gripL = { 0.25f, BarTop + 0.025f, -BarBack - pose.m_push };
    q.m_gripR = mirror( q.m_gripL );
    q.m_handL = q.m_handR = { 0.97f, 0.22f, 0.10f };
    q.m_elbow = { 0.0f, 0.6f, 1.0f };
    q.m_palm = { 1.0f, 0.0f, 0.0f };
    q.m_curl = 0.85f;
    return q;
}

/**
 * @brief The inrun's tuck.
 * @param[in] deep  0..1 taken deeper (the button held for a take-off by releasing)
 * @return the posture
 */
PostureS tucked( float deep )
{
    // The knees far forward over the toes (about 60 degrees between thigh and shin, deeper held), the seat behind
    // the heels, the back flat and rising a little to the head, the chest on the thighs.
    PostureS q = {};
    inTrack( q );
    q.m_pelvis = { 0.0f, lerpf( 0.53f, 0.47f, deep ), lerpf( -0.25f, -0.27f, deep ) };
    q.m_tilt = lerpf( 52.0f, 60.0f, deep );
    q.m_lean = lerpf( 77.0f, 83.0f, deep );
    q.m_round = 0.2f;
    q.m_gaze = -6.0f;
    // The arms laid back along the body, the hands beside and behind the seat.
    q.m_handL = q.m_handR = { 0.98f, 0.24f, -0.10f };
    q.m_elbow = { 0.0f, 0.6f, 1.0f };
    q.m_palm = { 0.0f, -0.8f, 0.6f };
    q.m_curl = 0.25f;
    return q;
}

/**
 * @brief The take-off's extension, at the moment the skis leave the edge.
 * @param[in] hips  the hip joints' middle seen from the pelvis bone
 * @return the posture
 */
PostureS extended( Vector3 hips )
{
    // The legs nearly straight and 36 degrees forward: the hips have gone forward, not up. The upper body stays low
    // over the skis, the arms come forward and down to the sides.
    PostureS    q = {};
    const float legs = 36.0f * DegToRad, reach = 0.81f;
    inTrack( q );
    q.m_tilt = 42.0f;
    q.m_pelvis = Vector3{ 0.0f, AnkleY + reach * std::cos( legs ), AnkleZ + reach * std::sin( legs ) } -
                 pitched( { 0.0f, hips.y, hips.z }, q.m_tilt );
    q.m_lean = 56.0f;
    q.m_round = 0.1f;
    q.m_gaze = -14.0f;
    q.m_handL = q.m_handR = { 0.95f, 0.26f, -0.18f };
    q.m_elbow = { 0.0f, 0.6f, 0.7f };
    q.m_palm = { 0.0f, -0.6f, 0.8f };
    q.m_curl = 0.2f;
    return q;
}

/**
 * @brief The flight: the V and the body laid down over it.
 * @param[in] spread  0..1 the V open
 * @param[in] hips    the hip joints' middle seen from the pelvis bone
 * @return the posture
 */
PostureS flying( float spread, Vector3 hips )
{
    // Before the V is open the body is still rising out of the take-off; open, the legs lie only 9 degrees over the
    // skis' plane and the trunk in line with them: almost parallel to the skis and far forward between them, the
    // tips up beside the head.
    PostureS    q = {};
    const float s = clampf( spread, 0.0f, 1.0f );
    const float fx = lerpf( AnkleX, 0.30f, s );
    const float legs = lerpf( 20.0f, 9.0f, s ) * DegToRad;
    const float reach = std::sqrt( 0.82f * 0.82f - ( fx - 0.089f ) * ( fx - 0.089f ) );
    q.m_footL = { fx, AnkleY, AnkleZ };
    q.m_footR = mirror( q.m_footL );
    q.m_knees = 0.15f + 0.08f * s;   // over the skis, which carry the knees out with them (the yaw below)
    q.m_yawL = 15.0f * s;
    q.m_yawR = -15.0f * s;
    q.m_rollL = q.m_rollR = 8.0f * s;
    q.m_tilt = lerpf( 66.0f, 80.0f, s );
    q.m_pelvis = Vector3{ 0.0f, AnkleY + reach * std::sin( legs ), AnkleZ + reach * std::cos( legs ) } -
                 pitched( { 0.0f, hips.y, hips.z }, q.m_tilt );
    q.m_lean = lerpf( 72.0f, 81.0f, s );
    q.m_round = 0.05f;
    q.m_gaze = -24.0f;
    // The arms close along the body and a little away from it, the hands open, palms down.
    q.m_handL = q.m_handR = { 0.97f, 0.30f, -0.10f };
    q.m_elbow = { 0.0f, 1.0f, 0.3f };
    q.m_palm = { 0.0f, 0.15f, -1.0f };
    q.m_curl = 0.0f;
    return q;
}

/**
 * @brief The landing: the telemark, or both feet side by side; the knees give under the impact.
 * @param[in] pose  the look
 * @return the posture
 */
PostureS landing( const PoseS &pose )
{
    // The telemark: the left ski forward, the right knee low, its heel off the ski; the upper body risen, the arms out
    // to the sides at shoulder height, a little forward.
    PostureS tele = {};
    tele.m_pelvis = { 0.0f, 0.60f, -0.08f };
    tele.m_tilt = 14.0f;
    tele.m_lean = 20.0f;
    tele.m_round = 0.35f;
    tele.m_gaze = -12.0f;
    tele.m_footL = { 0.12f, AnkleY, 0.28f };
    tele.m_heelR = 38.0f;
    tele.m_footR = { -0.12f, AnkleY + heelRise( tele.m_heelR ), -0.42f };
    tele.m_knees = 0.1f;
    tele.m_handL = tele.m_handR = { -0.02f, 0.94f, -0.28f };
    tele.m_elbow = { 0.5f, 0.0f, 1.0f };
    tele.m_palm = { 1.0f, 0.0f, 0.0f };
    tele.m_curl = 0.15f;
    // Too late for it: a squat on both feet, the body thrown forward over them, the arms held out in front.
    PostureS both = {};
    inTrack( both );
    both.m_footL.z = both.m_footR.z = -0.06f;
    both.m_pelvis = { 0.0f, 0.56f, -0.22f };
    both.m_tilt = 32.0f;
    both.m_lean = 42.0f;
    both.m_round = 0.4f;
    both.m_gaze = -16.0f;
    both.m_handL = both.m_handR = { 0.38f, 0.55f, -0.74f };
    both.m_elbow = { 0.5f, 0.3f, 1.0f };
    both.m_palm = { 1.0f, 0.0f, 0.0f };
    both.m_curl = 0.3f;
    PostureS    q = {};
    const float f = clampf( pose.m_twoFeet, 0.0f, 1.0f );
    accumulate( q, tele, 1.0f - f );
    accumulate( q, both, f );
    // The impact sinks the hips, the upper body bows over the knees.
    const float a = clampf( pose.m_absorb, 0.0f, 1.0f );
    q.m_pelvis = q.m_pelvis + Vector3{ 0.0f, -0.12f, -0.03f } * a;
    q.m_tilt += 8.0f * a;
    q.m_lean += 12.0f * a;
    return q;
}

/**
 * @brief Standing in the outrun, gliding, braking.
 * @param[in] pose  the look
 * @return the posture
 */
PostureS standing( const PoseS &pose )
{
    PostureS glide = {};
    inTrack( glide );
    glide.m_pelvis = { 0.0f, 0.85f, -0.06f };
    glide.m_tilt = 6.0f;
    glide.m_lean = 10.0f;
    glide.m_round = 0.3f;
    glide.m_gaze = -4.0f;
    glide.m_handL = glide.m_handR = { 0.95f, 0.22f, -0.04f };
    glide.m_elbow = { 0.0f, 0.2f, 1.0f };
    glide.m_palm = { 0.0f, -1.0f, 0.0f };
    glide.m_curl = 0.45f;
    // The snowplough: the tips together, the tails pushed out, the knees in over the toes (a little more, on the
    // edges: not as far as a knock-kneed body), lower and forward, the arms out in front.
    PostureS plough = glide;
    plough.m_footL = { 0.30f, AnkleY, -0.14f };
    plough.m_footR = mirror( plough.m_footL );
    plough.m_yawL = -9.5f;
    plough.m_yawR = 9.5f;
    plough.m_rollL = plough.m_rollR = -12.0f;
    plough.m_knees = -0.05f;
    plough.m_pelvis = { 0.0f, 0.74f, -0.14f };
    plough.m_tilt = 16.0f;
    plough.m_lean = 24.0f;
    plough.m_gaze = -10.0f;
    plough.m_handL = plough.m_handR = { 0.62f, 0.50f, -0.52f };
    plough.m_palm = { 1.0f, 0.0f, 0.0f };
    PostureS    q = {};
    const float b = clampf( pose.m_brake, 0.0f, 1.0f );
    accumulate( q, glide, 1.0f - b );
    accumulate( q, plough, b );
    return q;
}

/**
 * @brief A fall: thrown onto his back, the limbs out, the skis splayed; at rest he sits up.
 * @param[in] pose  the look
 * @param[in] rest  seconds at rest
 * @return the posture
 */
PostureS fallen( const PoseS &pose, float rest )
{
    PostureS lying = {};
    lying.m_pelvis = { 0.0f, 0.15f, -0.72f };
    lying.m_tilt = -70.0f;
    lying.m_lean = -84.0f;
    lying.m_round = 0.4f;
    lying.m_gaze = 20.0f;
    lying.m_footL = { 0.22f, AnkleY + 0.02f, -0.06f };
    lying.m_footR = { -0.16f, AnkleY + 0.14f, 0.04f };
    lying.m_liftR = 14.0f;
    lying.m_yawL = 24.0f;
    lying.m_yawR = -38.0f;
    lying.m_rollL = 20.0f;
    lying.m_rollR = -15.0f;
    lying.m_knees = 0.5f;
    lying.m_handL = { -0.05f, 0.95f, 0.25f };
    lying.m_handR = { 0.25f, 0.90f, 0.20f };
    lying.m_elbow = { 0.0f, 0.0f, 1.0f };
    lying.m_palm = { 0.0f, 0.0f, -1.0f };
    lying.m_curl = 0.3f;
    // At rest he sits up in the snow, propped on his hands behind him.
    PostureS up = lying;
    up.m_pelvis = { 0.0f, 0.14f, -0.70f };
    up.m_tilt = -35.0f;
    up.m_lean = -22.0f;
    up.m_gaze = -10.0f;
    up.m_handL = up.m_handR = { 0.97f, 0.40f, 0.30f };
    up.m_elbow = { 0.0f, 0.3f, 1.0f };
    up.m_palm = { 1.0f, 0.0f, 0.0f };
    PostureS    q = {};
    const float u = pose.m_clock > 0.0f ? smooth01( ( rest - 1.0f ) / 0.9f ) : 0.0f;
    accumulate( q, lying, 1.0f - u );
    accumulate( q, up, u );
    return q;
}

/**
 * @brief The alpine racer's postures (the downhill), kept as they were: the tuck with the hands in front and the
 *        poles under the arms, standing, a fall.
 * @param[in] which  1 tuck, 5 standing, 6 fallen
 * @return the posture
 */
PostureS alpine( int which )
{
    PostureS q = {};
    inTrack( q );
    q.m_elbow = { 0.0f, 0.4f, 1.0f };
    q.m_curl = 0.6f;
    const float arm = 0.547f;
    if ( which == 1 )
    {
        q.m_pelvis = { 0.0f, 0.55f, -0.22f };
        q.m_lean = 76.0f;
        q.m_gaze = 58.0f - 76.0f;
        q.m_handL = q.m_handR = Vector3{ -0.12f, 0.16f, -0.40f } * ( 1.0f / arm );
    }
    else if ( which == 5 )
    {
        q.m_pelvis = { 0.0f, 0.90f, -0.05f };
        q.m_lean = 8.0f;
        q.m_gaze = -8.0f;
        q.m_grip = 1.0f;
        q.m_gripL = { 0.34f, 0.86f, 0.05f };
        q.m_handL = q.m_handR = { 0.95f, 0.25f, -0.1f };
    }
    else
    {
        q.m_pelvis = { 0.0f, 0.22f, -0.35f };
        q.m_lean = -65.0f;
        q.m_gaze = 45.0f;
        q.m_footL = { 0.15f, 0.15f, 0.40f };
        q.m_footR = { -0.15f, 0.20f, 0.30f };
        q.m_grip = 1.0f;
        q.m_gripL = { 0.60f, 0.30f, -0.50f };
        q.m_handL = q.m_handR = { 0.3f, 0.9f, 0.2f };
    }
    q.m_gripR = mirror( q.m_gripL );
    return q;
}

}   // namespace

void Figure::findRig( int i )
{
    const SkinModel &m = m_body[i];
    RigS            &g = m_rig[i];
    g.m_found = true;
    g.m_pelvis = m.bone( "pelvis" );
    g.m_spine[0] = m.bone( "spine_01" );
    g.m_spine[1] = m.bone( "spine_02" );
    g.m_spine[2] = m.bone( "spine_03" );
    g.m_neck = m.bone( "neck_01" );
    g.m_head = m.head();
    const char *const      fingers[4] = { "index", "middle", "ring", "pinky" };
    std::vector<Transform> t;
    m.sample( m_tpose[i], 0.0f, t );
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = s == 0 ? "_l" : "_r";
        g.m_clavicle[s] = m.bone( "clavicle" + sfx );
        g.m_upper[s] = m.bone( "upperarm" + sfx );
        g.m_lower[s] = m.bone( "lowerarm" + sfx );
        g.m_hand[s] = m.bone( "hand" + sfx );
        g.m_thigh[s] = m.bone( "thigh" + sfx );
        g.m_calf[s] = m.bone( "calf" + sfx );
        g.m_foot[s] = m.bone( "foot" + sfx );
        g.m_ball[s] = m.bone( "ball" + sfx );
        for ( int f = 0; f < 4; ++f )
            for ( int j = 0; j < 3; ++j )
                g.m_finger[s][f][j] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( j + 1 ) + sfx );
        for ( int j = 0; j < 3; ++j ) g.m_thumb[s][j] = m.bone( "thumb_0" + std::to_string( j + 1 ) + sfx );
        // In the T-pose the palms face down.
        if ( g.m_hand[s] >= 0 )
            g.m_palm[s] =
                Vector3RotateByQuaternion( { 0.0f, -1.0f, 0.0f }, QuaternionInvert( t[g.m_hand[s]].rotation ) );
    }
    if ( g.m_upper[0] >= 0 && g.m_lower[0] >= 0 && g.m_hand[0] >= 0 )
        g.m_arm = Vector3Distance( t[g.m_upper[0]].translation, t[g.m_lower[0]].translation ) +
                  Vector3Distance( t[g.m_lower[0]].translation, t[g.m_hand[0]].translation );
    if ( g.m_pelvis >= 0 && g.m_thigh[0] >= 0 && g.m_thigh[1] >= 0 )
        g.m_hips = ( t[g.m_thigh[0]].translation + t[g.m_thigh[1]].translation ) * 0.5f - t[g.m_pelvis].translation;
}

void Figure::posture( const PoseS &pose, float cheer )
{
    const SkinModel &m = m_body[m_which];
    if ( !m_rig[m_which].m_found ) findRig( m_which );
    const RigS             &g = m_rig[m_which];
    std::vector<Transform> &P = m_posed;
    if ( g.m_pelvis < 0 || g.m_spine[0] < 0 || g.m_neck < 0 || g.m_hand[0] < 0 || g.m_foot[0] < 0 ) return;
    // The small motions run on the look's own clock (a replay's slow motion slows them too); --pose has none.
    const bool  posing = pose.m_clock <= 0.0f;
    const float clock = posing ? m_time : pose.m_clock;
    const float rest = posing ? m_time : pose.m_rest;

    // The postures, blended by the jump's weights.
    const float    w[7] = { pose.m_sit,      pose.m_tuck,  pose.m_extend, pose.m_flight,
                            pose.m_telemark, pose.m_stand, pose.m_fall };
    const PostureS q[7] = { seated( pose ),
                            m_alpine ? alpine( 1 ) : tucked( clampf( pose.m_deep, 0.0f, 1.0f ) ),
                            extended( g.m_hips ),
                            flying( pose.m_vSpread, g.m_hips ),
                            landing( pose ),
                            m_alpine ? alpine( 5 ) : standing( pose ),
                            m_alpine ? alpine( 6 ) : fallen( pose, rest ) };
    float          sum = 0.0f;
    for ( float v : w ) sum += v;
    float share[7] = {};
    if ( sum < 1e-3f )
        share[5] = 1.0f;
    else
        for ( int i = 0; i < 7; ++i ) share[i] = w[i] / sum;
    PostureS p = {};
    // The hips are blended around the feet, by the legs' length and their angle, not on a straight line: so out of
    // the tuck the legs straighten while the hips swing forward (a straight line would carry them forward low, the
    // knees kneeling), and from the take-off into the air the body swings down over the skis.
    float reach = 0.0f, angle = 0.0f;
    for ( int i = 0; i < 7; ++i )
        if ( share[i] > 0.0f )
        {
            accumulate( p, q[i], share[i] );
            const Vector3 d = q[i].m_pelvis - ( q[i].m_footL + q[i].m_footR ) * 0.5f;
            reach += share[i] * std::sqrt( d.y * d.y + d.z * d.z );
            angle += share[i] * std::atan2( d.z, d.y );
        }
    {
        const Vector3 feet = ( p.m_footL + p.m_footR ) * 0.5f;
        p.m_pelvis = { p.m_pelvis.x, feet.y + reach * std::cos( angle ), feet.z + reach * std::sin( angle ) };
    }
    const float air = share[3] + 0.5f * share[2], fall = share[6];

    // The inrun: the stick's corrections shift the hips over the edges, the hand on that side comes out a little.
    const float steerTuck = clampf( pose.m_steer, -1.0f, 1.0f ) * share[1];
    p.m_pelvis.x -= 0.035f * steerTuck;
    p.m_side += 4.0f * steerTuck;
    p.m_handL.y += 0.10f * std::max( 0.0f, -steerTuck );
    p.m_handR.y += 0.10f * std::max( 0.0f, steerTuck );
    // The air: the hands and the hips answer the stick and the gusts, and are never quite still.
    const float correct = clampf( pose.m_steer + 1.5f * pose.m_gust, -1.0f, 1.0f ) * air;
    p.m_side += 6.0f * correct;
    p.m_handL = p.m_handL + Vector3{ 0.05f * correct, 0.12f * correct + 0.03f * air * std::sin( clock * 1.9f ), 0.0f };
    p.m_handR =
        p.m_handR + Vector3{ -0.05f * correct, -0.12f * correct + 0.03f * air * std::sin( clock * 2.3f + 1.0f ), 0.0f };
    // A broken flight: the legs scissor and the V collapses.
    const float flail = clampf( pose.m_flail, 0.0f, 1.0f );
    p.m_footL.z += 0.20f * flail * std::sin( clock * 9.0f );
    p.m_footR.z -= 0.20f * flail * std::sin( clock * 9.0f );
    p.m_yawL *= 1.0f - 0.5f * flail;
    p.m_yawR *= 1.0f - 0.5f * flail;
    // A fall: thrown about while fast.
    const float tumble = clampf( pose.m_tumble, 0.0f, 1.0f ) * fall;
    p.m_footL =
        p.m_footL + Vector3{ 0.10f * std::sin( clock * 6.1f ), 0.16f * std::max( 0.0f, std::sin( clock * 5.3f ) ),
                             0.15f * std::sin( clock * 4.7f ) } *
                        tumble;
    p.m_footR = p.m_footR + Vector3{ -0.12f * std::sin( clock * 5.7f + 1.0f ),
                                     0.18f * std::max( 0.0f, std::sin( clock * 4.9f + 2.0f ) ),
                                     0.12f * std::sin( clock * 6.3f ) } *
                                tumble;
    p.m_gaze += 25.0f * tumble * std::sin( clock * 3.1f );
    // At rest after a good jump: arms up, punched up, then a wave with the right arm while the left ski comes up.
    const float joy = std::max( clampf( cheer, 0.0f, 1.0f ), m_alpine ? 0.0f : clampf( pose.m_joy, 0.0f, 1.0f ) );
    const float wave = m_alpine ? 0.0f : joy * window( rest, 1.3f, 5.0f, 0.4f );
    const float lift = m_alpine ? 0.0f : joy * window( rest, 1.7f, 3.9f, 0.35f ) * share[5];
    p.m_footL = Vector3Lerp( p.m_footL, Vector3{ 0.17f, AnkleY + 0.36f, 0.12f }, lift );
    p.m_liftL += 40.0f * lift;
    p.m_yawL = lerpf( p.m_yawL, 12.0f, lift );
    p.m_pelvis.x -= 0.06f * lift;
    p.m_side -= 5.0f * lift;
    p.m_curl = lerpf( p.m_curl, 0.9f, joy * ( 1.0f - wave ) );
    p.m_gaze = lerpf( p.m_gaze, 8.0f, joy * 0.6f );
    // After a poor one: the head shaken, then hanging, the hands on the hips.
    const float sad = clampf( pose.m_sad, 0.0f, 1.0f );
    p.m_shake += 24.0f * sad * std::sin( clock * 7.5f ) * window( rest, 0.5f, 2.6f, 0.3f );
    p.m_gaze -= 26.0f * sad * smooth01( ( rest - 2.2f ) / 0.6f );
    const float hips = sad * smooth01( ( rest - 1.0f ) / 0.6f ) * share[5];

    // Hips and spine: the pelvis placed and tipped, the rest of the lean low in the back for a flat one, spread along
    // it for a round one; the side bend in the waist.
    m.shift( P, g.m_pelvis, p.m_pelvis - P[g.m_pelvis].translation );
    const Vector3 lateral = { 1.0f, 0.0f, 0.0f };
    m.turn( P, g.m_pelvis, QuaternionFromAxisAngle( lateral, p.m_tilt * DegToRad ), P[g.m_pelvis].translation );
    {
        const float r = m_alpine ? 0.0f : clampf( p.m_round, 0.0f, 1.0f );
        const float share3[3] = { m_alpine ? 1.0f : lerpf( 0.70f, 0.30f, r ),
                                  m_alpine ? 0.0f : lerpf( 0.20f, 0.36f, r ),
                                  m_alpine ? 0.0f : lerpf( 0.10f, 0.34f, r ) };
        const float bend = p.m_lean - p.m_tilt;
        for ( int i = 0; i < 3; ++i )
            if ( g.m_spine[i] >= 0 )
                m.turn( P, g.m_spine[i], QuaternionFromAxisAngle( lateral, bend * share3[i] * DegToRad ),
                        P[g.m_spine[i]].translation );
        if ( std::fabs( p.m_side ) > 0.01f )
        {
            const Vector3 up = Vector3Normalize( P[g.m_neck].translation - P[g.m_spine[0]].translation );
            const Vector3 k = Vector3Normalize( Vector3CrossProduct( up, lateral ) );
            m.turn( P, g.m_spine[0], QuaternionFromAxisAngle( k, p.m_side * DegToRad ), P[g.m_spine[0]].translation );
        }
    }
    // The head: the neck and the head share the turn to where the eyes look, no further than a neck bends.
    {
        auto turned = [&]( int bone, Vector3 v )
        {
            return Vector3RotateByQuaternion(
                v, QuaternionMultiply( P[bone].rotation, QuaternionInvert( m.bindPose( bone ).rotation ) ) );
        };
        const Vector3 face = turned( g.m_head, { 0.0f, 0.0f, 1.0f } );
        const Vector3 chestUp = Vector3Normalize( P[g.m_neck].translation -
                                                  P[g.m_spine[2] >= 0 ? g.m_spine[2] : g.m_spine[0]].translation );
        const float   chest = std::atan2( -chestUp.z, chestUp.y ) / DegToRad;   // the chest's front, above the skis
        const float   now = std::atan2( face.y, face.z ) / DegToRad;
        const float   want = chest + clampf( p.m_gaze - chest, -40.0f, 78.0f );
        const float   turn = -( want - now ) * DegToRad;
        m.turn( P, g.m_neck, QuaternionFromAxisAngle( lateral, 0.55f * turn ), P[g.m_neck].translation );
        m.turn( P, g.m_head, QuaternionFromAxisAngle( lateral, 0.45f * turn ), P[g.m_head].translation );
        if ( std::fabs( p.m_shake ) > 0.01f )
            m.turn( P, g.m_head,
                    QuaternionFromAxisAngle( Vector3Normalize( turned( g.m_head, { 0.0f, 1.0f, 0.0f } ) ),
                                             p.m_shake * DegToRad ),
                    P[g.m_head].translation );
    }

    // Legs, feet and skis.
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        const int   foot = g.m_foot[s];
        // The knee over its ski (a ski turned out takes its knee with it, as a body's knees go over the toes), lying up.
        const float yaw = ( s == 0 ? p.m_yawL : p.m_yawR ) * DegToRad;
        m.reach( P, g.m_thigh[s], g.m_calf[s], foot, s == 0 ? p.m_footL : p.m_footR,
                 { std::sin( yaw ) + side * p.m_knees, 2.0f * fall, std::cos( yaw ) } );
        // The foot along its ski: turned with it, tipped down when the heel is up, tipped up with a lifted ski.
        const float   heel = s == 0 ? p.m_heelL : p.m_heelR, raised = s == 0 ? p.m_liftL : p.m_liftR;
        const float   down = ( FootDown + heel - raised ) * DegToRad;
        const Vector3 along = { std::sin( yaw ) * std::cos( down ), -std::sin( down ),
                                std::cos( yaw ) * std::cos( down ) };
        if ( g.m_ball[s] >= 0 )
        {
            const Vector3 now = Vector3Normalize( P[g.m_ball[s]].translation - P[foot].translation );
            m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
        }
        // The ski under it: on the snow while the heel lifts off it, raised with the foot otherwise.
        const Vector3 ankle = P[foot].translation;
        const float   roll = side * ( s == 0 ? p.m_rollL : p.m_rollR ) * DegToRad;
        const float   y = std::max( 0.0f, ankle.y - AnkleY - heelRise( heel ) );
        Matrix        ski = MatrixScale( 1.0f, 1.0f, m_alpine ? 0.74f : 1.0f );
        ski = MatrixMultiply( ski, MatrixRotateZ( -roll ) );
        ski = MatrixMultiply( ski, MatrixRotateX( -raised * DegToRad ) );
        ski = MatrixMultiply( ski, MatrixRotateY( yaw ) );
        ski = MatrixMultiply( ski, MatrixTranslate( ankle.x, y, ankle.z + 0.02f ) );
        ( s == 0 ? m_skiL : m_skiR ) = ski;
    }

    // Arms and hands: the targets taken from the shoulders where the spine left them (down the body, out, to the
    // back), or fixed places for the hands to hold, let go of once out of reach.
    const Vector3 axis = Vector3Normalize( P[g.m_neck].translation - P[g.m_pelvis].translation );
    const Vector3 back = Vector3Normalize( Vector3CrossProduct( axis, lateral ) );
    const float   arm = g.m_arm;
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        const int   upper = g.m_upper[s], lower = g.m_lower[s], hand = g.m_hand[s];
        if ( upper < 0 || lower < 0 ) continue;
        // Arms up raise the shoulders with them.
        if ( joy > 0.0f && g.m_clavicle[s] >= 0 )
            m.turn( P, g.m_clavicle[s], QuaternionFromAxisAngle( { 0, 0, 1 }, side * 22.0f * DegToRad * joy ),
                    P[g.m_clavicle[s]].translation );
        const Vector3 shoulder = P[upper].translation;
        auto          body = [&]( Vector3 v ) { return axis * -v.x + lateral * ( side * v.y ) + back * v.z; };
        const Vector3 grip = s == 0 ? p.m_gripL : p.m_gripR;
        Vector3       target = shoulder * ( 1.0f - p.m_grip ) + body( s == 0 ? p.m_handL : p.m_handR ) * arm;
        if ( p.m_grip > 1e-3f )
        {
            const Vector3 place = grip * ( 1.0f / p.m_grip );
            const float   hold = 1.0f - smooth01( ( Vector3Distance( shoulder, place ) / arm - 1.0f ) / 0.25f );
            target = target + grip * hold +
                     ( shoulder * p.m_grip + body( s == 0 ? p.m_releaseL : p.m_releaseR ) * arm ) * ( 1.0f - hold );
        }
        Vector3 elbow = body( p.m_elbow );
        Vector3 palm = body( p.m_palm );
        if ( joy > 0.0f )
        {
            if ( m_alpine )
                target = Vector3Lerp( target, Vector3{ side * 0.30f, 2.02f, 0.10f }, joy );
            else
            {
                const Vector3 up = { -1.0f + 0.14f * std::sin( clock * 8.0f ) *
                                                 ( 1.0f - smooth01( ( rest - 1.0f ) / 0.4f ) ),
                                     0.34f, 0.04f };
                const Vector3 waving = { -0.80f, 0.42f + 0.24f * std::sin( clock * 7.0f ), -0.20f };
                target =
                    Vector3Lerp( target, shoulder + body( s == 1 ? Vector3Lerp( up, waving, wave ) : up ) * arm, joy );
                palm = Vector3Lerp( palm, body( { 0.0f, -0.4f, -1.0f } ), joy );
            }
        }
        if ( hips > 0.0f )
        {
            target = Vector3Lerp( target, shoulder + body( { 0.52f, 0.50f, 0.02f } ) * arm, hips );
            elbow = Vector3Lerp( elbow, body( { 0.0f, 1.0f, 0.2f } ), hips );
        }
        if ( tumble > 0.01f )
        {
            const float   a = clock * 6.0f + side;
            const Vector3 flung = { -0.3f + 0.5f * std::sin( a ), 0.85f, 0.4f * std::cos( a ) };
            target = Vector3Lerp( target, shoulder + body( flung ) * arm, 0.8f * tumble );
        }
        // A broken flight: the arms circle.
        if ( flail > 0.01f )
        {
            const float   a = clock * 11.0f + ( s == 0 ? 0.0f : 2.0f );
            const Vector3 circle = shoulder + lateral * ( side * 0.42f ) + back * ( 0.32f * std::sin( a ) ) +
                                   axis * ( 0.32f * std::cos( a ) );
            target = Vector3Lerp( target, circle, flail );
        }
        m.reach( P, upper, lower, hand, target, m_alpine ? back + lateral * ( side * 0.4f ) : elbow );
        // The palm turned to face where it should: the forearm takes half the twist, the wrist the rest.
        if ( !m_alpine && Vector3Length( palm ) > 1e-3f )
        {
            const Vector3 fore = Vector3Normalize( P[hand].translation - P[lower].translation );
            const Vector3 now = Vector3RotateByQuaternion( g.m_palm[s], P[hand].rotation );
            Vector3       a = now - fore * Vector3DotProduct( now, fore );
            Vector3       b = palm - fore * Vector3DotProduct( palm, fore );
            if ( Vector3Length( a ) > 1e-3f && Vector3Length( b ) > 1e-3f )
            {
                a = Vector3Normalize( a );
                b = Vector3Normalize( b );
                // Near half a turn the way round is ambiguous: the twist fades out there, so it never flips over.
                const float full =
                    std::atan2( Vector3DotProduct( Vector3CrossProduct( a, b ), fore ), Vector3DotProduct( a, b ) );
                const float twist = full * ( 1.0f - smooth01( ( std::fabs( full ) - 2.2f ) / 0.8f ) );
                m.turn( P, lower, QuaternionFromAxisAngle( fore, 0.5f * twist ), P[lower].translation );
                m.turn( P, hand, QuaternionFromAxisAngle( fore, 0.5f * twist ), P[hand].translation );
            }
        }
        // The fingers closed as far as the posture holds them.
        if ( !m_alpine && p.m_curl > 0.02f )
        {
            const Vector3 n = Vector3Normalize( Vector3RotateByQuaternion( g.m_palm[s], P[hand].rotation ) );
            for ( int f = 0; f < 4; ++f )
                for ( int j = 0; j < 3; ++j )
                {
                    const int b = g.m_finger[s][f][j];
                    if ( b < 0 ) continue;
                    const int     tip = j < 2 ? g.m_finger[s][f][j + 1] : -1;
                    const Vector3 dir = tip >= 0 ? Vector3Normalize( P[tip].translation - P[b].translation )
                                                 : Vector3Normalize( P[b].translation - P[hand].translation );
                    const Vector3 hinge = Vector3CrossProduct( dir, n );
                    if ( Vector3Length( hinge ) < 1e-3f ) continue;
                    m.turn( P, b,
                            QuaternionFromAxisAngle( Vector3Normalize( hinge ),
                                                     p.m_curl * ( j == 1 ? 70.0f : 50.0f ) * DegToRad ),
                            P[b].translation );
                }
            if ( g.m_thumb[s][0] >= 0 )
            {
                const Vector3 dir = Vector3Normalize( P[g.m_thumb[s][0]].translation - P[hand].translation );
                const Vector3 hinge = Vector3CrossProduct( dir, n );
                if ( Vector3Length( hinge ) > 1e-3f )
                    m.turn( P, g.m_thumb[s][0],
                            QuaternionFromAxisAngle( Vector3Normalize( hinge ), p.m_curl * 30.0f * DegToRad ),
                            P[g.m_thumb[s][0]].translation );
            }
        }
        if ( m_alpine )
        {
            // The pole from the grip, back along the body and down.
            const Vector3 at0 = P[hand].translation;
            const Vector3 dir =
                Vector3Normalize( axis * -0.8f + Vector3{ 0.0f, -0.35f, 0.0f } + lateral * ( side * 0.06f ) );
            Vector3 ax = Vector3CrossProduct( dir, { 0.0f, 0.0f, 1.0f } );
            ax = Vector3Length( ax ) < 1e-3f ? Vector3{ 1.0f, 0.0f, 0.0f } : Vector3Normalize( ax );
            const Vector3 az = Vector3CrossProduct( ax, dir );
            const Vector3 at = at0 - dir * 0.08f;
            Matrix        pm = MatrixIdentity();
            pm.m0 = ax.x, pm.m1 = ax.y, pm.m2 = ax.z;
            pm.m4 = dir.x, pm.m5 = dir.y, pm.m6 = dir.z;
            pm.m8 = az.x, pm.m9 = az.y, pm.m10 = az.z;
            pm.m12 = at.x, pm.m13 = at.y, pm.m14 = at.z;
            ( s == 0 ? m_poleL : m_poleR ) = pm;
        }
    }

    // The stop: the skis turned across, the body leaning away from the slide while it still slides.
    if ( std::fabs( pose.m_turn ) > 1e-3f )
    {
        const float roll = -0.17f * clampf( pose.m_brake, 0.0f, 1.0f ) * clampf( pose.m_turn / 1.35f, -1.0f, 1.0f );
        const Quaternion r = QuaternionMultiply( QuaternionFromAxisAngle( { 0, 1, 0 }, pose.m_turn ),
                                                 QuaternionFromAxisAngle( { 0, 0, 1 }, roll ) );
        for ( Transform &t : P )
        {
            t.translation = Vector3RotateByQuaternion( t.translation, r );
            t.rotation = QuaternionMultiply( r, t.rotation );
        }
        const Matrix rm = QuaternionToMatrix( r );
        m_skiL = MatrixMultiply( m_skiL, rm );
        m_skiR = MatrixMultiply( m_skiR, rm );
        m_poleL = MatrixMultiply( m_poleL, rm );
        m_poleR = MatrixMultiply( m_poleR, rm );
    }
    // A fall: the jump's matrix rolls him about the skis' line, under his body lying on the snow; shifted so that the
    // roll turns about his body's own line instead, he rolls over the snow (the skis swinging round him) and not
    // through it.
    if ( !m_alpine && pose.m_fall > 0.01f && std::fabs( pose.m_spin ) > 1e-4f )
    {
        const float   r = pose.m_spin * pose.m_fall, h = 0.17f * clampf( pose.m_fall, 0.0f, 1.0f );
        const Vector3 d = { -h * std::sin( r ), h * std::cos( r ) - h, 0.0f };
        for ( Transform &t : P ) t.translation = t.translation + d;
        const Matrix dm = MatrixTranslate( d.x, d.y, d.z );
        m_skiL = MatrixMultiply( m_skiL, dm );
        m_skiR = MatrixMultiply( m_skiR, dm );
    }
}

}   // namespace coldgold
