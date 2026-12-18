/**
 * @file EisstockPeople.cpp
 * @brief The people on the ice stock lane: the thrower's swing (the stock rising behind him like a pendulum, the step
 *        forward, the release low over the ice, the follow-through), the Moar pointing out the line at the field, the
 *        team mates waiting with their stocks and cheering, the walk to the field.
 * @author Rene Weller
 */
#include "Eisstock.h"

#include "EisstockLook.h"
#include "Rumble.h"

#include <algorithm>

namespace coldgold
{

using namespace eisstock;

namespace
{

// ---- Postures on the skeleton (its model space: x to the left, y up, z forward) ----

/** @brief Leans the back forward (rad from upright) about the lowest spine bone. */
void leanBack( const SkinModel &m, std::vector<Transform> &P, float lean )
{
    const int     spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
    const Vector3 want = { 0.0f, std::cos( lean ), std::sin( lean ) };
    m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
}

/** @brief Sets a foot on a point, its knee bending one way, the foot along a direction (ankle to ball). */
void setFoot( const SkinModel &m, std::vector<Transform> &P, const char *sfx, Vector3 target, Vector3 bend,
              Vector3 along )
{
    const std::string s = sfx;
    const int         thigh = m.bone( "thigh" + s ), calf = m.bone( "calf" + s ), foot = m.bone( "foot" + s ),
                      ball = m.bone( "ball" + s );
    m.reach( P, thigh, calf, foot, target, bend );
    const Vector3 now = Vector3Normalize( P[ball].translation - P[foot].translation );
    m.turn( P, foot, QuaternionFromVector3ToVector3( now, Vector3Normalize( along ) ), P[foot].translation );
}

/** @brief Puts a hand on a point, the elbow bending one way. */
void setHand( const SkinModel &m, std::vector<Transform> &P, const char *sfx, Vector3 target, Vector3 bend )
{
    const std::string s = sfx;
    m.reach( P, m.bone( "upperarm" + s ), m.bone( "lowerarm" + s ), m.bone( "hand" + s ), target, bend );
}

/** @brief Both arms up and waving (the shoulders with them), as glad team mates do. */
void cheerArms( const SkinModel &m, std::vector<Transform> &P, float cheer, float time )
{
    const char *sides[2] = { "_l", "_r" };
    for ( int k = 0; k < 2; ++k )
    {
        const std::string sfx = sides[k];
        const float       side = k == 0 ? 1.0f : -1.0f;
        const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
        const int clavicle = m.bone( "clavicle" + sfx );
        m.turn( P, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, side * 18.0f * DegToRad * cheer ),
                P[clavicle].translation );
        const float   w = time * 8.0f + k * 1.3f;
        const Vector3 up = P[upper].translation +
                           Vector3{ side * ( 0.15f + 0.12f * std::sin( w ) ), 0.52f, 0.06f + 0.05f * std::cos( w ) };
        m.reach( P, upper, lower, hand, Vector3Lerp( P[hand].translation, up, cheer ), { side, 0.0f, -0.5f } );
    }
}

/**
 * @brief Moves a posture through the motion layer (the feet on the ice but a lifted one, the throwing hand on the
 *        stock), skins it and sits its cap on the head.
 * @param[in]     m      the body
 * @param[in,out] P      its pose (the posture in, the pose shown out)
 * @param[in,out] p      the person
 * @param[in]     stock  the right hand holds the stock
 */
void finishPerson( const SkinModel &m, std::vector<Transform> &P, EisPersonS &p, bool stock = false )
{
    static const MotionTuneS tune = []()
    {
        MotionTuneS t;
        t.m_weight = 0.6f;
        return t;
    }();
    MotionCueS cue;
    cue.m_world = p.m_world;
    cue.m_clock = p.m_clock;
    cue.m_tune = &tune;
    const int feet[2] = { m.bone( "foot_l" ), m.bone( "foot_r" ) };
    for ( int s = 0; s < 2; ++s )
        cue.m_feet[s] = feet[s] >= 0 ? 1.0f - smooth01( ( P[feet[s]].translation.y - 0.13f ) / 0.06f ) : 1.0f;
    cue.m_hands[1] = stock ? 1.0f : 0.0f;
    p.m_motion.apply( m, P, cue );
    m.skin( P, p.m_bones );
    const int        head = m.head();
    const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
    const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
    const Vector3    c = P[head].translation + up * 0.115f;
    p.m_hatAt = MatrixMultiply( MatrixScale( 0.118f, 0.098f, 0.118f ), MatrixTranslate( c.x, c.y, c.z ) );
}

/** @return the yaw that makes a figure face along a direction on the ice */
inline float facing( Vector2 dir )
{
    return std::atan2( dir.x, dir.y );
}

/** @return an angle moved towards another the short way round */
float approachAngle( float now, float want, float rate, float dt )
{
    float d = want - now;
    while ( d > Pi ) d -= 2.0f * Pi;
    while ( d < -Pi ) d += 2.0f * Pi;
    return now + d * ( 1.0f - std::exp( -rate * dt ) );
}

/** @brief What one is doing on the ice. */
enum class RoleE
{
    WAITING,    ///< behind the Abspielstelle with the team
    THROWING,   ///< at the Abspielstelle
    POINTING,   ///< the Moar behind the field, showing the line
    WATCHING,   ///< beside the field
    REFEREE     ///< the Zielschießen's referee beside the field
};

}   // namespace

void Eisstock::updateSwing( const InputS &in, float dt, bool cpu )
{
    m_swingTime += dt;
    switch ( m_swing )
    {
    case SwingE::READY:
        // The stock hangs from the hand, swaying a little.
        m_arm = approach( m_arm, 0.10f + 0.03f * std::sin( m_clock * 1.3f ), 4.0f, dt );
        break;
    case SwingE::BACK:
    {
        // Held: the stock rises behind the thrower, quickly at first, slowing towards the top like a pendulum.
        m_swingP = swingAt( m_swingTime, swingTau( m_difficulty ) );
        m_arm = -( 0.35f + 1.55f * m_swingP );
        if ( cpu ? m_swingTime >= m_holdFor : !in.m_hold )
        {
            if ( !cpu && !m_options.empty() )
            {
                // The weight is the swing the hold reached; let go within the perfect window of the mark (wider with the
                // help) and it is the mark's exactly, beyond it only what exceeds the window counts.
                const CueWindowS win = cueWindow( m_difficulty );
                const float      tau = swingTau( m_difficulty ), star = optionHold(), e = star - m_swingTime;
                const float      reach = win.m_perfect * ( m_assisted ? 1.5f : 1.0f );
                const float      held = std::fabs( e ) <= reach ? star : m_swingTime + ( e > 0.0f ? reach : -reach );
                m_swingP = swingAt( std::max( held, 0.0f ), tau );
                m_arm = -( 0.35f + 1.55f * m_swingP );
                m_cueVerdict = cueJudge( e, win );
                m_cueAge = 0.0f;
                if ( m_cueVerdict == CueVerdictE::PERFECT ) rumble( 0.0f, 0.3f, 0.08f );
            }
            m_swing = SwingE::FORWARD;
            m_swingTime = 0.0f;
            m_armFrom = m_arm;
        }
        break;
    }
    case SwingE::FORWARD:
    {
        // Let go: it falls forward, quickest at the bottom, where it leaves the hand.
        const float k = std::min( m_swingTime / ( 0.40f + 0.14f * m_swingP ), 1.0f );
        m_arm = m_armFrom * std::cos( 0.5f * Pi * k );
        if ( k >= 1.0f )
        {
            release();
            m_swing = SwingE::FOLLOW;
            m_swingTime = 0.0f;
        }
        break;
    }
    case SwingE::FOLLOW:
        // The arm swings on after the stock, higher after a hard throw.
        m_arm = ( 0.8f + 0.7f * m_swingP ) * std::sin( 0.5f * Pi * std::min( m_swingTime / 0.38f, 1.0f ) );
        if ( m_swingTime > 1.1f )
        {
            m_swing = SwingE::UP;
            m_swingTime = 0.0f;
        }
        break;
    case SwingE::UP: m_arm = approach( m_arm, 0.05f, 2.5f, dt ); break;
    }
}

void Eisstock::poseThrower( const Figure &figure, EisPersonS &p )
{
    static thread_local std::vector<Transform> P;
    const SkinModel                           &m = figure.body( p.m_body );
    m.sample( figure.idleClip( p.m_body ), m_clock, P );
    // How far into the backswing, the lunge forward and the standing up again.
    float       back = 0.0f, lunge = 0.0f, up = 0.0f;
    const float reach = 0.45f + 0.55f * m_swingP;
    switch ( m_swing )
    {
    case SwingE::READY: break;
    case SwingE::BACK: back = smooth01( m_swingTime / 0.35f ) * reach; break;
    case SwingE::FORWARD:
        lunge = smooth01( m_swingTime / ( 0.40f + 0.14f * m_swingP ) * 1.1f );
        back = reach * ( 1.0f - lunge );
        break;
    case SwingE::FOLLOW:
        lunge = 1.0f;
        up = smooth01( ( m_swingTime - 0.8f ) / 0.9f ) * 0.4f;
        break;
    case SwingE::UP:
        lunge = 1.0f;
        up = 0.4f + 0.6f * smooth01( m_swingTime / 1.0f );
        break;
    }
    // The hips: settled over the feet, back and a little down in the backswing, low and forward in the lunge.
    const Vector3 stand = { 0.0f, 0.90f, -0.02f }, backed = { 0.0f, 0.78f, -0.10f }, low = { 0.0f, 0.64f, 0.26f },
                  risen = { 0.0f, 0.92f, 0.30f };
    const Vector3 hips = Vector3Lerp( Vector3Lerp( Vector3Lerp( stand, backed, back ), low, lunge ), risen, up );
    const float   lean = lerpf( lerpf( lerpf( 10.0f, 40.0f, back ), 46.0f, lunge ), 12.0f, up ) * DegToRad;
    const int     pelvis = m.bone( "pelvis" );
    m.shift( P, pelvis, hips - P[pelvis].translation );
    leanBack( m, P, lean );
    // The feet: side by side at the Abspielstelle; the left steps forward into the lunge, the right stays back on
    // its toes; standing up, the right comes forward beside it.
    const Vector3 flat = { 0.0f, -0.445f, 0.896f }, toes = { 0.0f, -0.86f, 0.51f };
    const Vector3 leftFoot = Vector3Lerp( Vector3Lerp( { 0.13f, 0.086f, 0.05f }, { 0.16f, 0.086f, 0.66f }, lunge ),
                                          { 0.15f, 0.086f, 0.64f }, up );
    const Vector3 rightFoot = Vector3Lerp( Vector3Lerp( { -0.12f, 0.086f, -0.06f }, { -0.07f, 0.13f, -0.18f }, lunge ),
                                           { -0.11f, 0.086f, 0.52f }, up );
    setFoot( m, P, "_l", leftFoot, { 0.1f, 0.0f, 1.0f }, flat );
    setFoot( m, P, "_r", rightFoot, Vector3Lerp( { -0.1f, 0.0f, 1.0f }, { -0.1f, -0.7f, 0.7f }, lunge * ( 1.0f - up ) ),
             Vector3Lerp( flat, toes, lunge * ( 1.0f - up ) ) );
    // The stock's grip on an arc about the right shoulder (a pendulum), so low at the bottom that the stock touches
    // the ice in the lunge; the stock hangs along the arm.
    const Vector3 shoulder = P[m.bone( "upperarm_r" )].translation;
    const float   radius = clampf( shoulder.y - 0.42f, 0.40f, 0.60f );
    Vector3       grip = { shoulder.x - 0.09f, shoulder.y - radius * std::cos( m_arm ),
                           shoulder.z + radius * std::sin( m_arm ) };
    Vector3       axis = Vector3Normalize( shoulder - grip );
    Vector3       bottom = grip - axis * 0.40f;
    if ( bottom.y < 0.004f )
    {
        grip.y += 0.004f - bottom.y;
        bottom.y = 0.004f;
    }
    setHand( m, P, "_r", grip + axis * 0.05f, { -1.0f, 0.0f, -0.4f } );
    // The free hand: forward for balance in the backswing, on the left knee in the lunge, hanging once up.
    const Vector3 balance = { 0.24f, 1.02f - 0.15f * back, 0.40f }, knee = { 0.17f, 0.55f, 0.42f },
                  hang = { 0.26f, 0.86f, 0.04f };
    const Vector3 free = Vector3Lerp( Vector3Lerp( Vector3Lerp( hang, balance, back ), knee, lunge ), hang, up );
    setHand( m, P, "_l", free, { 1.0f, -0.2f, -0.5f } );
    finishPerson( m, P, p, true );
    // The stock in the hand, in the world: its axis along the arm, the grip's bend towards where he looks.
    const Vector3 y =
        Vector3Normalize( Vector3Transform( axis, MatrixMultiply( MatrixRotateY( p.m_yaw ), MatrixIdentity() ) ) );
    Vector3 x = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, QuaternionFromAxisAngle( { 0, 1, 0 }, p.m_yaw ) );
    x = Vector3Normalize( x - y * Vector3DotProduct( x, y ) );
    const Vector3 z = Vector3CrossProduct( x, y );
    const Vector3 o = Vector3Transform( bottom, p.m_world );
    Matrix        s = MatrixIdentity();
    s.m0 = x.x, s.m1 = x.y, s.m2 = x.z;
    s.m4 = y.x, s.m5 = y.y, s.m6 = y.z;
    s.m8 = z.x, s.m9 = z.y, s.m10 = z.z;
    s.m12 = o.x, s.m13 = o.y, s.m14 = o.z;
    m_inHand = s;
}

void Eisstock::updatePeople( const Figure &figure, float dt )
{
    const float   d = static_cast<float>( m_dir );
    const Vector2 spot = { m_dir > 0 ? NearSpot : FarSpot, 0.0f }, fwd = { d, 0.0f }, right = { 0.0f, d };
    const FieldS  f = field();
    const Vector2 cross = f.cross();
    const Vector2 aimPoint = { cross.x, d * m_aim.m_aim };
    const Vector2 from = releasePoint( m_dir );
    const float   sim = m_phase == PhaseE::TRAVEL ? dt * m_fast : dt;
    const bool    aiming = m_phase == PhaseE::AIM || m_phase == PhaseE::SWING;
    EisPersonS   &thr = thrower();
    if ( !figure.ready() )
    {
        // Without bodies the stock in the hand still sits at the release point (the release starts from it).
        m_inHand = MatrixTranslate( from.x, 0.0f, from.y );
        return;
    }
    static thread_local std::vector<Transform> P;
    int                                        waiting[2] = {};
    for ( int t = 0; t < 2; ++t )
        for ( int k = 0; k < 4; ++k )
        {
            EisPersonS &p = m_people[t][k];
            if ( !p.m_shown ) continue;
            p.m_clock += sim;
            p.m_cheer = std::max( 0.0f, p.m_cheer - 0.4f * dt );
            const float side = t == 0 ? -1.0f : 1.0f;   // the first team's side is the thrower's left
            // Who does what, and where that is.
            RoleE      role = RoleE::WAITING;
            Vector2    goal{};
            float      face = facing( fwd );
            const bool thrown = m_thrown[t] > k || ( &p == &thr && m_current >= 0 );
            if ( &p == &thr && !( k == 0 && !m_target && thrown && m_swing == SwingE::UP ) )
            {
                role = RoleE::THROWING;
                goal = spot - fwd * 0.1f - right * 0.31f;
                face = facing( Vector2Normalize( aimPoint - from ) );
            }
            else if ( m_target && t == 1 )
            {
                role = RoleE::REFEREE;
                goal = cross + fwd * 1.4f + right * ( FieldHalf + 1.2f );
                face = facing( Vector2Normalize( fwd * -0.8f - right * 0.6f ) );
            }
            else if ( !m_target && k == 0 && thrown )
            {
                // The Moar, once he has thrown, leads from the field: behind its back line while his team aims (he
                // stays put there, his arm shows the line), beside it otherwise.
                if ( t == m_team && aiming )
                {
                    role = RoleE::POINTING;
                    goal = { cross.x + d * ( 0.5f * FieldLength + 0.6f ), side * d * 0.45f };
                    face = facing( fwd * -1.0f );
                }
                else
                {
                    role = RoleE::WATCHING;
                    goal = cross + fwd * 0.9f + right * ( side * ( FieldHalf + 0.9f ) );
                    face = facing( Vector2Normalize( cross - goal ) );
                }
            }
            else
            {
                const int j = waiting[t]++;
                // Behind the Abspielstelle, each team on its own side, out of the thrower's way (IER 443).
                goal = spot - fwd * ( 1.1f + 0.9f * static_cast<float>( j / 2 ) ) +
                       right * ( side * ( 2.1f + 0.75f * static_cast<float>( j % 2 ) ) );
                face = facing( Vector2Normalize( fwd - right * ( side * 0.25f ) ) );
            }
            // Getting there: at once when the picture cuts, else walking (the Moar jogs to the field along the side).
            Vector2    at = p.m_at;
            const bool far = Vector2Distance( goal, at ) > 8.0f;
            const bool field = role == RoleE::POINTING || role == RoleE::WATCHING;
            if ( m_snapAll || ( m_cut && !( field && far ) ) )
            {
                p.m_motion.reset();
                at = goal;
                p.m_speed = 0.0f;
                p.m_yaw = face;
            }
            else
            {
                Vector2 to = goal;
                if ( field && std::fabs( goal.x - at.x ) > 1.5f ) to = { goal.x, side * d * ( FieldHalf + 1.0f ) };
                if ( field && std::fabs( at.y ) < FieldHalf + 0.6f && std::fabs( goal.x - at.x ) > 1.5f )
                    to = { at.x + d * 0.6f, side * d * ( FieldHalf + 1.0f ) };
                const float dist = Vector2Distance( to, at );
                if ( dist > 0.03f )
                {
                    const float speed = dist > 4.0f ? 3.4f : 1.3f;
                    const float step = std::min( dist, speed * sim );
                    at = at + ( to - at ) * ( step / dist );
                    p.m_speed = step / std::max( sim, 1e-4f );
                    p.m_yaw = approachAngle( p.m_yaw, facing( to - p.m_at ), 8.0f, sim );
                }
                else
                    p.m_speed = approach( p.m_speed, 0.0f, 6.0f, sim );
                if ( p.m_speed < 0.3f ) p.m_yaw = approachAngle( p.m_yaw, face, 5.0f, dt );
            }
            p.m_at = at;
            p.m_world = MatrixMultiply( MatrixRotateY( p.m_yaw ), MatrixTranslate( at.x, 0.0f, at.y ) );

            const SkinModel &m = figure.body( p.m_body );
            if ( role == RoleE::THROWING )
            {
                poseThrower( figure, p );
                continue;
            }
            if ( p.m_speed > 0.25f )
            {
                // Walking or jogging.
                const bool jog = p.m_speed > 2.0f;
                const int  clip = figure.clip( p.m_body, jog ? "Jog_Fwd_Loop" : "Walk_Loop" );
                p.m_clip += sim * clampf( p.m_speed / ( jog ? 3.0f : 1.3f ), 0.5f, 1.4f );
                m.sample( clip >= 0 ? clip : figure.idleClip( p.m_body ), p.m_clip, P );
                finishPerson( m, P, p );
                continue;
            }
            // Standing: some with folded arms; the Moar bent forward, pointing at the line on the ice.
            const int  fold = figure.clip( p.m_body, "Idle_FoldArms_Loop" );
            const bool folds = fold >= 0 && p.m_cheer < 0.05f &&
                               ( role == RoleE::REFEREE || ( role == RoleE::WATCHING && t != m_team ) || k == 2 );
            m.sample( folds ? fold : figure.idleClip( p.m_body ), m_clock * 0.9f + 1.7f * k + 3.1f * t, P );
            if ( role == RoleE::POINTING )
            {
                const int pelvis = m.bone( "pelvis" );
                m.shift( P, pelvis, { 0.0f, -0.15f, -0.07f } );
                leanBack( m, P, 0.55f );
                setFoot( m, P, "_l", { 0.19f, 0.086f, 0.10f }, { 0.2f, 0.0f, 1.0f }, { 0.1f, -0.445f, 0.89f } );
                setFoot( m, P, "_r", { -0.19f, 0.086f, -0.02f }, { -0.2f, 0.0f, 1.0f }, { -0.1f, -0.445f, 0.89f } );
                // He holds a hand out low over the line, just behind the field (the arm on the line's side); the
                // other rests on the knee.
                const Vector2 over = { cross.x + d * ( 0.5f * FieldLength + 0.1f ), aimPoint.y };
                const Vector3 target = Vector3Transform( onIce( over, 0.32f ), MatrixInvert( p.m_world ) );
                const bool    leftArm = target.x > 0.0f;
                const Vector3 sh = P[m.bone( leftArm ? "upperarm_l" : "upperarm_r" )].translation;
                const Vector3 reach =
                    Vector3Length( target - sh ) > 0.56f ? sh + Vector3Normalize( target - sh ) * 0.56f : target;
                setHand( m, P, leftArm ? "_l" : "_r", reach, { leftArm ? 1.0f : -1.0f, 0.0f, -0.3f } );
                setHand( m, P, leftArm ? "_r" : "_l", { leftArm ? -0.18f : 0.18f, 0.50f, 0.30f },
                         { leftArm ? -1.0f : 1.0f, 0.0f, -0.5f } );
            }
            if ( p.m_cheer > 0.02f && role != RoleE::POINTING )
                cheerArms( m, P, smooth01( p.m_cheer * 1.6f ), m_clock + k );
            finishPerson( m, P, p );
        }
    m_snapAll = false;
}

}   // namespace coldgold
