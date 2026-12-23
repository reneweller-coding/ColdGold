/**
 * @file SkiCrossPose.cpp
 * @brief The ski cross racer's body, its gear and their drawing.
 * @author Rene Weller
 */
#include "SkiCrossPose.h"

#include "BootLeg.h"
#include "Gear.h"

#include "MeshBuilder.h"

namespace coldgold
{

namespace
{

/** @brief A posture's hips, spine and head in the racer's frame. */
struct KeyS
{
    Vector3 m_pelvis;   ///< pelvis bone
    float   m_lean;     ///< spine's lean forward from upright (degrees)
    float   m_nod;      ///< head's nod against the spine (degrees, negative: looks up)
};

constexpr float PoleLength = 1.18f;   ///< a ski cross pole (m)

/** @brief The motion layer for the racers: their own folding over the rollers already gives, so a landing less. */
const MotionTuneS SkiCrossMotion = []()
{
    MotionTuneS t;
    t.m_give = 0.5f;
    return t;
}();

/**
 * @brief A blended posture.
 * @param[in] keys     the postures
 * @param[in] weights  their weights (summing to about 1)
 * @param[in] n        how many
 * @return the blend
 */
KeyS blend( const KeyS *keys, const float *weights, int n )
{
    KeyS  k = { { 0, 0, 0 }, 0, 0 };
    float sum = 0.0f;
    for ( int i = 0; i < n; ++i ) sum += weights[i];
    sum = std::max( sum, 1e-3f );
    for ( int i = 0; i < n; ++i )
    {
        const float w = weights[i] / sum;
        k.m_pelvis = k.m_pelvis + keys[i].m_pelvis * w;
        k.m_lean += keys[i].m_lean * w;
        k.m_nod += keys[i].m_nod * w;
    }
    return k;
}

/**
 * @param[in] t  0 .. 1
 * @return up and down again over t: 0 .. 1 .. 0
 */
float hump( float t )
{
    return t <= 0.0f || t >= 1.0f ? 0.0f : std::sin( t * Pi );
}

}   // namespace

void poseSkiCross( const Figure &figure, const SxPoseInS &in, SxPoseOutS &out, const Matrix *world )
{
    if ( !figure.ready() ) return;
    const int                                  b = in.m_body;
    const SkinModel                           &m = figure.body( b );
    static thread_local std::vector<Transform> P, idle;
    const int                                  tpose = figure.clip( b, "A_TPose" );
    // The symmetric T-pose as the base; standing up after the line, a little of the idle clip's life.
    m.sample( tpose >= 0 ? tpose : figure.idleClip( b ), 0.0f, P );
    const float fall = clampf( in.m_fall, 0.0f, 1.0f );
    const float gate = clampf( in.m_gate, 0.0f, 1.0f ) * ( 1.0f - fall );
    const float rest = ( 1.0f - fall ) * ( 1.0f - gate );
    const float upright = rest * clampf( 1.0f - in.m_stance, 0.0f, 1.0f );
    if ( upright > 0.01f )
    {
        m.sample( figure.idleClip( b ), in.m_time, idle );
        SkinModel::mix( P, idle, upright * 0.7f );
    }

    // The postures: standing, the race stance (knees and hips bent, the back at forty degrees, the eyes ahead), the
    // tuck (the chest low over the thighs), crouched in the gate, fallen.
    const KeyS  keys[5] = { { { 0.0f, 0.90f, -0.05f }, 8.0f, 0.0f },
                            { { 0.0f, 0.72f, -0.20f }, 38.0f, -30.0f },
                            { { 0.0f, 0.56f, -0.25f }, 68.0f, -56.0f },
                            { { 0.0f, 0.64f, -0.26f }, 48.0f, -34.0f },
                            { { 0.0f, 0.24f, -0.35f }, -60.0f, 20.0f } };
    const float stance = clampf( in.m_stance, 0.0f, 1.0f ), tuck = clampf( in.m_tuck, 0.0f, 1.0f );
    const float w[5] = { upright, rest * stance * ( 1.0f - tuck ), rest * stance * tuck, gate, fall };
    KeyS        k = blend( keys, w, 5 );
    const float live = 1.0f - fall;
    // Rocking in the gate with the cadence; thrown forward by the pull; folded legs (the upper body keeps its
    // height less than the hips, so it bends over); upright a little in the air; bent over the poles' push.
    k.m_pelvis.z += gate * in.m_rock * 0.10f;
    k.m_lean += gate * in.m_rock * 8.0f;
    const float pull = in.m_pull >= 0.0f ? hump( clampf( in.m_pull / 0.8f, 0.0f, 1.0f ) ) : 0.0f;
    k.m_pelvis.z += 0.24f * pull;
    k.m_pelvis.y -= 0.05f * pull;
    k.m_lean += 24.0f * pull;
    k.m_nod -= 12.0f * pull;
    const float comp = clampf( in.m_comp, 0.0f, 1.0f ) * live;
    k.m_pelvis.y -= 0.20f * comp;
    k.m_pelvis.z -= 0.05f * comp;
    k.m_lean += 14.0f * comp;
    k.m_nod -= 10.0f * comp;
    k.m_lean -= 8.0f * in.m_air * live;
    // A double-pole push: the body folds over the poles as the arms drive down, rises again as they swing forward.
    const float poleK = in.m_pole >= 0.0f ? ( in.m_pole < 0.4f ? smooth01( in.m_pole / 0.4f )
                                                               : 1.0f - smooth01( ( in.m_pole - 0.4f ) / 0.6f ) )
                                          : 0.0f;
    k.m_lean += ( 32.0f * poleK - 10.0f * ( in.m_pole >= 0.0f && in.m_pole < 0.08f ? 1.0f : 0.0f ) ) * live;
    k.m_pelvis.y -= 0.10f * poleK * live;
    k.m_pelvis.z -= 0.06f * poleK * live;
    k.m_nod -= 14.0f * poleK * live;
    // Skating: the hips over the gliding ski, moving across with each step.
    const float skate = in.m_skate >= 0.0f ? clampf( in.m_skate, 0.0f, 1.0f ) : -1.0f;
    const float glide = static_cast<float>( -in.m_skateSide );   // x is left
    const float push = skate >= 0.0f ? smooth01( std::min( skate / 0.45f, 1.0f ) ) : 0.0f;
    const float rec = skate >= 0.0f ? smooth01( clampf( ( skate - 0.45f ) / 0.55f, 0.0f, 1.0f ) ) : 0.0f;
    if ( skate >= 0.0f ) k.m_pelvis.x += glide * 0.08f * ( push - rec ) * live;
    // Into a berm the knees and hips go to the inside, the upper body stays more upright (angulation).
    const float lean = clampf( in.m_lean, -0.9f, 0.9f ) * rest;
    k.m_pelvis.x += lean * 0.12f;

    std::vector<Transform> &T = P;
    const int               pelvis = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    m.shift( T, pelvis, k.m_pelvis - T[pelvis].translation );
    {
        const Vector3 now = Vector3Normalize( T[neck].translation - T[spine].translation );
        const float   l = k.m_lean * DegToRad;
        const Vector3 want = { 0.0f, std::cos( l ), std::sin( l ) };
        m.turn( T, spine, QuaternionFromVector3ToVector3( now, want ), T[spine].translation );
        m.turn( T, spine, QuaternionFromAxisAngle( { 0, 0, 1 }, lean * 0.45f ), T[spine].translation );
    }
    m.turn( T, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, k.m_nod * DegToRad ), T[neck].translation );

    // The legs: the feet on their skis a little wider than the hips; skating, the pushing one out to the side and
    // back, then in again lifted; fallen, anywhere.
    const char *sides[2] = { "_l", "_r" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        const float       side = s == 0 ? 1.0f : -1.0f;
        Vector3           foot = { side * 0.12f, 0.095f, -0.06f };
        float             yaw = 0.0f;
        if ( skate >= 0.0f && side != glide )
        {
            const Vector3 out0 = { side * 0.44f, 0.095f, -0.26f };
            if ( skate < 0.45f )
                foot = Vector3Lerp( foot, out0, push );
            else
                foot = Vector3Lerp( out0, foot, rec ) + Vector3{ 0.0f, 0.14f * hump( rec ), 0.0f };
            yaw = side * 0.32f * ( skate < 0.45f ? push : 1.0f - rec );
        }
        else if ( skate >= 0.0f )
            yaw = side * 0.10f;
        const Vector3 fallen = s == 0 ? Vector3{ 0.15f, 0.15f, 0.40f } : Vector3{ -0.15f, 0.20f, 0.30f };
        foot = Vector3Lerp( foot, fallen, fall );
        const int thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), fb = m.bone( "foot" + sfx ),
                  ball = m.bone( "ball" + sfx );
        // The boot holds the shin over its ski; skating, the pushing leg goes out beside it on the ski's edge.
        const Vector3 ahead = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
        if ( skate >= 0.0f && side != glide )
            m.reach( T, thigh, calf, fb, foot, ahead );
        else
            reachInBoot( m, T, thigh, calf, fb, foot, { std::cos( yaw ), 0.0f, -std::sin( yaw ) }, ahead );
        const Vector3 along = { std::sin( yaw ) * 0.896f, -0.445f, std::cos( yaw ) * 0.896f };
        const Vector3 now = Vector3Normalize( T[ball].translation - T[fb].translation );
        m.turn( T, fb, QuaternionFromVector3ToVector3( now, along ), T[fb].translation );
        const Vector3 ankle = T[fb].translation;
        Matrix        ski = MatrixMultiply( MatrixScale( 1.0f, 1.0f, 0.72f ), MatrixRotateY( yaw ) );
        ski = MatrixMultiply( ski, MatrixTranslate( ankle.x, std::max( 0.0f, ankle.y - 0.095f ), ankle.z + 0.02f ) );
        ( s == 0 ? out.m_skiL : out.m_skiR ) = ski;
    }

    // The arms: their targets from the shoulders (so they stay right however the body bends), or at places of their
    // own (the gate's handles, standing, fallen); then what moves them: the air, the pull, the poles, a stumble.
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        const float       side = s == 0 ? 1.0f : -1.0f;
        const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
        const Vector3 sh = T[upper].translation;
        const Vector3 race = sh + Vector3{ side * 0.10f, -0.40f, 0.34f };
        const float   sum = std::max( w[0] + w[1] + w[2] + w[3] + w[4], 1e-3f );
        Vector3       target = Vector3{ side * 0.34f, 0.86f, 0.05f } * ( w[0] / sum ) + race * ( w[1] / sum ) +
                               ( sh + Vector3{ side * 0.02f, -0.20f, 0.30f } ) * ( w[2] / sum ) +
                               Vector3{ side * 0.38f, 0.80f, 0.36f } * ( w[3] / sum ) +
                               Vector3{ side * 0.60f, 0.30f, -0.50f } * ( w[4] / sum );
        target =
            Vector3Lerp( target, sh + Vector3{ side * 0.13f, -0.20f, 0.50f }, clampf( in.m_air, 0.0f, 1.0f ) * live );
        if ( in.m_pull >= 0.0f )
        {
            // From the handles past the hips: the arms throw the body out.
            const float   p = clampf( in.m_pull / 0.8f, 0.0f, 1.0f );
            const Vector3 from = { side * 0.38f, 0.80f, 0.36f }, to = sh + Vector3{ side * 0.24f, -0.55f, -0.32f };
            const float   wPull = p < 0.7f ? 1.0f : 1.0f - smooth01( ( p - 0.7f ) / 0.3f );
            target = Vector3Lerp( target, Vector3Lerp( from, to, smooth01( p / 0.6f ) ), wPull * live );
        }
        if ( in.m_pole >= 0.0f )
        {
            // Planted in front, pushed down past the hips and back, swung forward again into the stance.
            const float   p = clampf( in.m_pole, 0.0f, 1.0f );
            const Vector3 plant = sh + Vector3{ side * 0.10f, -0.02f, 0.52f },
                          low = sh + Vector3{ side * 0.20f, -0.66f, -0.38f };
            const Vector3 h = p < 0.4f ? Vector3Lerp( plant, low, smooth01( p / 0.4f ) )
                                       : Vector3Lerp( low, race, smooth01( ( p - 0.4f ) / 0.6f ) );
            target = Vector3Lerp( target, h, smooth01( p / 0.06f ) * live );
        }
        if ( skate >= 0.0f )
            target = target + Vector3{ 0.0f, 0.0f, ( side == glide ? 0.18f : -0.22f ) * hump( skate ) } * live;
        if ( in.m_wobble > 0.01f )
        {
            const float   a = in.m_time * 10.0f + ( s == 0 ? 0.0f : 2.2f );
            const Vector3 circle = sh + Vector3{ side * 0.45f, 0.25f * std::cos( a ), 0.25f * std::sin( a ) };
            target = Vector3Lerp( target, circle, clampf( in.m_wobble, 0.0f, 1.0f ) * live );
        }
        if ( in.m_cheer > 0.0f )
        {
            target = Vector3Lerp( target, Vector3{ side * 0.30f, 2.02f, 0.10f }, in.m_cheer );
            const int clavicle = m.bone( "clavicle" + sfx );
            m.turn( T, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, side * 22.0f * DegToRad * in.m_cheer ),
                    T[clavicle].translation );
        }
        m.reach( T, upper, lower, hand, target, { side * 0.5f, -0.2f, -0.6f } );

        // The pole from the grip: back under the arm in the stance and the tuck, out behind in the air, planted
        // beside the feet in a push (its tip staying where it went in while the racer passes it).
        const Vector3 grip = T[hand].translation;
        Vector3       dir = Vector3Normalize( Vector3{ side * 0.10f, -0.50f, -0.86f } ) * ( w[0] + w[1] ) +
                            Vector3Normalize( Vector3{ side * 0.04f, -0.28f, -1.0f } ) * w[2] +
                            Vector3Normalize( Vector3{ side * 0.10f, -0.60f, -0.80f } ) * w[3] +
                            Vector3Normalize( Vector3{ side * 0.2f, -0.2f, -1.0f } ) * w[4];
        dir = Vector3Normalize( Vector3Lerp( Vector3Normalize( dir ),
                                             Vector3Normalize( { side * 0.18f, -0.40f, -0.90f } ),
                                             clampf( in.m_air, 0.0f, 1.0f ) ) );
        float len = PoleLength;
        if ( in.m_pole >= 0.0f && in.m_pole < 0.55f )
        {
            const Vector3 tip = { side * 0.32f, 0.02f, 0.40f - std::max( in.m_speed, 1.0f ) * in.m_pole * 0.5f };
            const float   d = Vector3Distance( grip, tip );
            if ( d < 1.6f )
            {
                dir = Vector3Normalize( tip - grip );
                len = clampf( d, 0.9f, PoleLength );
            }
        }
        // Never into the snow.
        if ( dir.y < -0.05f ) len = std::min( len, std::max( 0.6f, ( grip.y - 0.02f ) / -dir.y ) );
        const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, -1.0f, 0.0f }, dir );
        ( s == 0 ? out.m_poleL : out.m_poleR ) =
            MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len / PoleLength, 1.0f ), QuaternionToMatrix( q ) ),
                            MatrixTranslate( grip.x, grip.y, grip.z ) );
    }

    // Helmet and goggles ride on the head.
    {
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( T[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    hu = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    hf = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    hl = Vector3CrossProduct( hu, hf );
        const Vector3    centre = T[head].translation + hu * 0.10f + hf * 0.01f;
        const Vector3 g = centre + hf * 0.115f - hu * 0.02f;
        Matrix        gm = MatrixIdentity();
        gm.m0 = hl.x, gm.m1 = hl.y, gm.m2 = hl.z;
        gm.m4 = hu.x, gm.m5 = hu.y, gm.m6 = hu.z;
        gm.m8 = hf.x, gm.m9 = hf.y, gm.m10 = hf.z;
        gm.m12 = centre.x, gm.m13 = centre.y, gm.m14 = centre.z;
        out.m_helmet = gm;   // (the shell turns with the head)
        gm.m12 = g.x, gm.m13 = g.y, gm.m14 = g.z;
        out.m_goggles = gm;
    }

    // A real fall (Tumble.h) over the posture, its turns and bounces on the racer's own slide; the skis, the poles and
    // the helmet carried onto it.
    out.m_tumbling = world && in.m_fallT >= 0.0f && out.m_tumble.on();
    if ( out.m_tumbling )
    {
        Tumble &f = out.m_tumble;
        f.at( in.m_fallT );
        f.pose( m, T );
        const int footL = m.bone( "foot_l" ), footR = m.bone( "foot_r" ), head = m.head();
        out.m_skiL = f.ski( 0, f.carry( out.m_skiL, footL ) );
        out.m_skiR = f.ski( 1, f.carry( out.m_skiR, footR ) );
        out.m_poleL = f.carry( out.m_poleL, m.bone( "hand_l" ) );
        out.m_poleR = f.carry( out.m_poleR, m.bone( "hand_r" ) );
        out.m_helmet = f.carry( out.m_helmet, head );
        out.m_goggles = f.carry( out.m_goggles, head );
        out.m_fallAt = f.frameAt( { world->m12, world->m13, world->m14 } );
    }

    // The feelings after the heat (Cheer.h): the winner's joy, the second's relief, the others' disappointment.
    const bool cheering = world && in.m_cheerT >= 0.0f && in.m_place > 0 && !out.m_tumbling;
    out.m_lift = cheering ? smooth01( ( in.m_cheerT - 0.5f ) / 0.5f ) : 0.0f;
    if ( !cheering )
        out.m_cheerUp.stop();
    else
    {
        if ( !out.m_cheerUp.on() )
            out.m_cheerUp.start( in.m_place == 1   ? CheerResultE::WIN
                                 : in.m_place == 2 ? CheerResultE::PODIUM
                                                   : CheerResultE::POOR,
                                 static_cast<unsigned>( in.m_body * 3 + in.m_place * 5 ) + static_cast<unsigned>( in.m_time ), true );
        out.m_cheerUp.pose( m, in.m_cheerT, T );
        const int footL = m.bone( "foot_l" ), footR = m.bone( "foot_r" ), head = m.head();
        out.m_skiL = out.m_cheerUp.carry( out.m_skiL, footL );
        out.m_skiR = out.m_cheerUp.carry( out.m_skiR, footR );
        out.m_poleL = out.m_cheerUp.carry( out.m_poleL, m.bone( "hand_l" ) );
        out.m_poleR = out.m_cheerUp.carry( out.m_poleR, m.bone( "hand_r" ) );
        out.m_helmet = out.m_cheerUp.carry( out.m_helmet, head );
        out.m_goggles = out.m_cheerUp.carry( out.m_goggles, head );
    }

    // The motion layer: the skis planted but in the air, for the lifted ski of a skating step and when down; the
    // hands on the gate's handles.
    if ( world )
    {
        MotionCueS cue;
        cue.m_world = *world;
        cue.m_clock = in.m_time;
        cue.m_tune = &SkiCrossMotion;
        // The player's timed actions (the pull, a pole push, a skating step) show at once.
        cue.m_snap = in.m_pull >= 0.0f || in.m_pole >= 0.0f || in.m_skate >= 0.0f ? 1.0f : 0.0f;
        for ( int s = 0; s < 2; ++s )
        {
            const float side = s == 0 ? 1.0f : -1.0f;
            float       planted = ( 1.0f - clampf( in.m_air, 0.0f, 1.0f ) ) * ( 1.0f - fall );
            if ( skate >= 0.45f && side != glide ) planted *= 1.0f - hump( rec );
            cue.m_feet[s] = planted;
            cue.m_hands[s] = gate;
        }
        if ( out.m_tumbling ) out.m_tumble.cue( cue, out.m_fallAt );
        if ( cheering )
        {
            out.m_cheerUp.cue( cue );
            cue.m_hands[0] = cue.m_hands[1] = 0.0f;
        }
        out.m_motion.apply( m, T, cue );
        if ( out.m_motion.active() )
        {
            const int footL = m.bone( "foot_l" ), footR = m.bone( "foot_r" ), head = m.head();
            out.m_skiL = out.m_motion.carry( out.m_skiL, footL );
            out.m_skiR = out.m_motion.carry( out.m_skiR, footR );
            out.m_poleL = out.m_motion.shift( out.m_poleL, m.bone( "hand_l" ) );
            out.m_poleR = out.m_motion.shift( out.m_poleR, m.bone( "hand_r" ) );
            out.m_helmet = out.m_motion.carry( out.m_helmet, head );
            out.m_goggles = out.m_motion.carry( out.m_goggles, head );
        }
    }
    if ( cheering )
    {
        const Vector3 middle = { out.m_helmet.m12, out.m_helmet.m13, out.m_helmet.m14 };
        out.m_poleL = polePastHead( out.m_poleL, -1.0f, middle, true );
        out.m_poleR = polePastHead( out.m_poleR, -1.0f, middle, false );
    }
    m.skin( T, out.m_bones );
}

void SxGearS::build()
{
    // The ski: a little wider at the tip and the tail, its tip bent up.
    {
        MeshBuilder mb;
        const float z[] = { -1.05f, -0.95f, 1.30f, 1.40f, 1.48f, 1.55f, 1.60f };
        const float y[] = { 0.02f, 0.0f, 0.0f, 0.012f, 0.035f, 0.07f, 0.11f };
        const float wd[] = { 0.055f, 0.058f, 0.060f, 0.060f, 0.055f, 0.045f, 0.030f };
        const float t = 0.012f;
        const Color top = WHITE, side = { 150, 150, 155, 255 }, sole = { 30, 30, 34, 255 };
        for ( int i = 0; i + 1 < 7; ++i )
        {
            const Vector3 a = { 0, y[i], z[i] }, b = { 0, y[i + 1], z[i + 1] };
            const Vector3 la = { wd[i], 0, 0 }, lb = { wd[i + 1], 0, 0 }, up = { 0, t, 0 };
            // Each face counter-clockwise seen from outside (the top up, the sole down).
            mb.quad( b - lb + up, b + lb + up, a + la + up, a - la + up, top );
            mb.quad( a + la - up, b + lb - up, b - lb - up, a - la - up, sole );
            mb.quad( a + la + up, b + lb + up, b + lb - up, a + la - up, side );
            mb.quad( b - lb - up, b - lb + up, a - la + up, a - la - up, side );
        }
        addBinding( mb, { 0.0f, t, -0.02f }, 0.17f, 0.05f, BindingE::ALPINE );
        m_ski = mb.build();
    }
    // The pole: the moulded grip with its strap, the shaft, the basket (Gear.h); the fist round the grip's middle.
    m_pole = gearPole( PoleLength + 0.06f, 0.045f, { 70, 72, 80, 255 } );
    {
        MeshBuilder mb;
        m_goggles = gearGoggles();
    }
}

void SxGearS::unload()
{
    for ( Mesh *m : { &m_ski, &m_pole, &m_goggles } )
        if ( m->vertexCount ) UnloadMesh( *m );
    *this = SxGearS{};
}

void drawSkiCross( Renderer &r, const Figure &figure, const SxGearS &gear, const SxPoseOutS &pose, const Matrix &racer,
                   int body, const OutfitS &outfit )
{
    if ( !figure.ready() || pose.m_bones.empty() ) return;
    // A fall's own frame; the racer's height about the skis' soles, the build on the bones.
    const Matrix     world = heightAbout( pose.m_tumbling ? pose.m_fallAt : racer, outfit.m_looks );
    const SkinModel &m = figure.body( body );
    const std::vector<Matrix> &bones = withBuild( m, pose.m_bones, outfit.m_looks );
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC, outfit.m_layout, outfit.m_accent );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;   // the eyes and brows are under the goggles
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], bones.data(),
                       static_cast<int>( bones.size() ), world );
    }
    r.draw( gear.m_ski, SurfaceE::PLAIN, MatrixMultiply( pose.m_skiL, world ), outfit.m_skis );
    r.draw( gear.m_ski, SurfaceE::PLAIN, MatrixMultiply( pose.m_skiR, world ), outfit.m_skis );
    // (The grip's top a hand above the fist: the pole's tip where it was.)
    const Matrix grip = MatrixTranslate( 0.0f, 0.06f, 0.0f );
    r.draw( gear.m_pole, SurfaceE::PLAIN, MatrixMultiply( grip, MatrixMultiply( pose.m_poleL, world ) ) );
    r.draw( gear.m_pole, SurfaceE::PLAIN, MatrixMultiply( grip, MatrixMultiply( pose.m_poleR, world ) ) );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( pose.m_helmet, world ), outfit.m_helmet );
    r.draw( gear.m_goggles, SurfaceE::PLAIN, MatrixMultiply( gogglesOn( pose.m_goggles, pose.m_lift ), world ),
            lensColor( static_cast<int>( outfit.m_looks.m_seed % 6u ) ) );
    if ( pose.m_lift > 0.3f )
        drawFace( r, m, bones.data(), static_cast<int>( bones.size() ), world, outfit.m_looks );
}

}   // namespace coldgold
