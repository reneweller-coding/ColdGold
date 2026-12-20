/**
 * @file AlpinePose.cpp
 * @brief The alpine racer's body: the postures of a World Cup racer, blended, bent onto the skeleton.
 *
 * Every frame the run's numbers become a posture (PlanS): where the hips are, how the upper body leans, tilts and
 * turns, where the head looks, where the skis stand on the snow and how they are turned and edged, where the hands go
 * and the poles point. A change of the kind of posture (the start, racing, flying, the finish, a fall) blends from the
 * posture shown into the new one; inside one kind the numbers move on their own, smoothly. A landing presses the body
 * down on a spring, the chest breathes. Then the posture is bent onto the figure: the hips placed and tipped, the spine
 * turned, the head nodded, the legs and arms reach their targets by two-bone IK, the feet stand on their skis, the
 * hands close round the grips and the wrists turn the poles where they should point.
 *
 * The hands, the elbows and the free poles are given in the frame of the upper body (out, along the spine, in front of
 * the chest): so they stay right however far the racer leans. Planted pole tips and a hand on the snow are given in
 * the ski frame.
 *
 * @author Rene Weller
 */
#include "AlpinePose.h"

#include "Gear.h"

#include "MeshBuilder.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace coldgold
{

namespace
{

using PlanS = AlpinePose::PlanS;

constexpr float SnowLift = 0.035f;    ///< the ski frame's origin above the snow (Downhill::racerMatrix())

/** @brief The motion layer for the racer: the poser blends its postures and springs its landings itself. */
const MotionTuneS AlpineMotion = []()
{
    MotionTuneS t;
    t.m_give = 0.4f;
    return t;
}();
constexpr float AnkleUp = 0.125f;     ///< the ankle above the ski's base: the plate, the binding, the boot's sole (m)
constexpr float AnkleBack = 0.05f;    ///< ... behind the ski's middle under the binding (m)
constexpr float PoleLength = 1.25f;   ///< a pole from the top of its grip to the tip (m)
constexpr float PoleBend = 0.21f;     ///< how far the bent downhill pole's tip stands off its grip's line (m)
constexpr float FallPivot = 0.60f;    ///< a fall turns the body about this height (m, about the hips)

/** @brief The kinds of posture (a change of kind blends). */
enum ModeE : int
{
    M_GATE = 0,     ///< in the start house
    M_START = 1,    ///< out of the gate, skating and poling
    M_RACE = 2,     ///< on the snow
    M_AIR = 3,      ///< flying
    M_FINISH = 4,   ///< after the line
    M_FALL = 5      ///< a fall
};

/**
 * @param[in] a  angle (rad)
 * @return a turn about x (positive: y towards +z)
 */
Quaternion qx( float a )
{
    return QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, a );
}

/**
 * @param[in] a  angle (rad)
 * @return a turn about y (positive: z towards +x)
 */
Quaternion qy( float a )
{
    return QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, a );
}

/**
 * @param[in] a  angle (rad)
 * @return a turn about z (positive: y towards -x)
 */
Quaternion qz( float a )
{
    return QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, a );
}

/**
 * @brief Two postures mixed, number by number.
 * @param[in] a  the one
 * @param[in] b  the other
 * @param[in] t  0 a .. 1 b
 * @return the mix
 */
PlanS mixPlan( const PlanS &a, const PlanS &b, float t )
{
    PlanS p;
    auto  f = [t]( float x, float y ) { return lerpf( x, y, t ); };
    auto  v = [t]( Vector3 x, Vector3 y ) { return Vector3Lerp( x, y, t ); };
    p.m_pelvis = v( a.m_pelvis, b.m_pelvis );
    p.m_hipPitch = f( a.m_hipPitch, b.m_hipPitch );
    p.m_hipYaw = f( a.m_hipYaw, b.m_hipYaw );
    p.m_lean = f( a.m_lean, b.m_lean );
    p.m_side = f( a.m_side, b.m_side );
    p.m_twist = f( a.m_twist, b.m_twist );
    p.m_round = f( a.m_round, b.m_round );
    p.m_nod = f( a.m_nod, b.m_nod );
    p.m_look = f( a.m_look, b.m_look );
    p.m_tilt = f( a.m_tilt, b.m_tilt );
    for ( int i = 0; i < 2; ++i )
    {
        p.m_ski[i] = v( a.m_ski[i], b.m_ski[i] );
        p.m_skiYaw[i] = f( a.m_skiYaw[i], b.m_skiYaw[i] );
        p.m_skiEdge[i] = f( a.m_skiEdge[i], b.m_skiEdge[i] );
        p.m_skiPitch[i] = f( a.m_skiPitch[i], b.m_skiPitch[i] );
        p.m_hand[i] = v( a.m_hand[i], b.m_hand[i] );
        p.m_handAt[i] = v( a.m_handAt[i], b.m_handAt[i] );
        p.m_handFix[i] = f( a.m_handFix[i], b.m_handFix[i] );
        p.m_pole[i] = v( a.m_pole[i], b.m_pole[i] );
        p.m_tip[i] = v( a.m_tip[i], b.m_tip[i] );
        p.m_plant[i] = f( a.m_plant[i], b.m_plant[i] );
    }
    p.m_elbow = v( a.m_elbow, b.m_elbow );
    p.m_knees = f( a.m_knees, b.m_knees );
    p.m_turn = f( a.m_turn, b.m_turn );
    p.m_roll = f( a.m_roll, b.m_roll );
    p.m_pitch = f( a.m_pitch, b.m_pitch );
    p.m_drop = f( a.m_drop, b.m_drop );
    p.m_fallen = f( a.m_fallen, b.m_fallen );
    return p;
}

/**
 * @brief The snow's height in the ski frame across the skis: the frame is rolled into the turn, so the snow under the
 *        inside ski lies higher than under the outside one (the inside leg is short, the outside one long).
 * @param[in] x     across (positive left)
 * @param[in] lean  the frame's lean into the turn (rad, positive right)
 * @return the height where a ski's base stands
 */
float snowY( float x, float lean )
{
    return -SnowLift + 0.006f - x * std::tan( clampf( lean, -1.2f, 1.2f ) );
}

/**
 * @brief Puts both skis on the snow.
 * @param[in,out] p     the posture
 * @param[in]     lean  the frame's lean
 */
void onSnow( PlanS &p, float lean )
{
    for ( int i = 0; i < 2; ++i ) p.m_ski[i].y = snowY( p.m_ski[i].x, lean );
}

/**
 * @brief The racer's stance on the snow, from the upright, athletic one of the giant slalom (0) to the deep egg of
 *        the downhill (1): the thighs level, the back flat over them, the head up, the hands together before the
 *        chin, the poles under the arms along the body, pointing back.
 * @param[in] t     0 upright .. 1 the egg
 * @param[in] kind  the discipline (the giant slalom stands wider, the slalom more compact, the hands further forward)
 * @return the posture
 */
PlanS stance( float t, AlpineKindE kind )
{
    PlanS p;
    t = clampf( t, 0.0f, 1.0f );
    p.m_pelvis = Vector3Lerp( { 0.0f, 0.72f, -0.18f }, { 0.0f, 0.50f, -0.19f }, t );
    p.m_hipPitch = lerpf( 0.40f, 0.80f, t );
    p.m_lean = lerpf( 0.68f, 1.33f, t );
    p.m_round = lerpf( 0.04f, -0.10f, t );
    p.m_nod = lerpf( -0.36f, -1.12f, t );
    const float w = lerpf( kind == AlpineKindE::DOWNHILL ? 0.13f
                           : kind == AlpineKindE::GIANT  ? 0.145f
                                                         : 0.135f,
                           0.11f, t );
    p.m_ski[0] = { w, 0.0f, 0.0f };
    p.m_ski[1] = { -w, 0.0f, 0.0f };
    for ( int i = 0; i < 2; ++i )
    {
        // Upright: the hands well ahead of the body and wide, at the belly's height, the forearms pointing forward
        // (as if holding a tray: never hanging beside the knees); tucked: together before the chin.
        p.m_hand[i] = Vector3Lerp( { 0.30f, -0.10f, 0.46f }, { 0.06f, 0.12f, 0.23f }, t );
        // The poles back along the body, under the arms in the tuck (their tips behind the hips, above the snow).
        p.m_pole[i] = Vector3Lerp( { 0.12f, -0.92f, -0.37f }, { 0.28f, -0.93f, -0.25f }, t );
    }
    // The elbows out and back standing; tucked, down and forward, in front of the knees.
    p.m_elbow = Vector3Lerp( { 0.6f, -0.2f, -0.5f }, { 0.35f, 0.25f, 0.9f }, t );
    if ( kind == AlpineKindE::SLALOM )
    {
        // Slalom: a little lower and quicker, the hands up and forward, ready for the next gate.
        p.m_pelvis.y -= 0.03f * ( 1.0f - t );
        for ( int i = 0; i < 2; ++i ) p.m_hand[i] = Vector3Lerp( p.m_hand[i], { 0.28f, -0.06f, 0.48f }, 1.0f - t );
    }
    return p;
}

/**
 * @brief Leans the stance into a turn with real angulation: the skis further on edge than the body leans, the knees
 *        and the hips inside, the upper body back towards upright and turned down the hill (counter-rotation), the
 *        head level, the inside ski leading, the inside hand forward (in the giant slalom's big turns on the snow).
 * @param[in,out] p      the posture
 * @param[in]     lean   the lean into the turn (rad, positive right)
 * @param[in]     tuck   0..1 how deep the stance is (a tucked turn angulates less)
 * @param[in]     kind   the discipline (the giant slalom's inside hand brushes the snow)
 * @param[in]     block  0..1 the slalom's outside hand punching the gate pole away
 */
void turnInto( PlanS &p, float lean, float tuck, AlpineKindE kind, float block )
{
    const float a = std::fabs( lean ), sg = lean >= 0.0f ? 1.0f : -1.0f;
    const float k = smooth01( a / 0.75f );
    const float in = -sg;                    // the inside of the turn, along x
    const int   inner = in > 0.0f ? 0 : 1;   // the inside ski (0 the left one)
    const float calm = 1.0f - 0.45f * tuck;
    const float edge = 0.26f * a * calm;
    p.m_skiEdge[0] += sg * edge;
    p.m_skiEdge[1] += sg * edge;
    p.m_pelvis.x += in * 0.10f * k * calm;
    p.m_pelvis.y -= 0.02f * k;
    p.m_knees += in * 0.55f * k;
    p.m_side += sg * 0.80f * a * ( 1.0f - 0.45f * tuck );
    p.m_twist += sg * 0.40f * a * ( 1.0f - 0.6f * tuck );
    p.m_hipYaw += sg * 0.14f * a;
    p.m_ski[inner].z += 0.11f * k;
    p.m_ski[1 - inner].z -= 0.03f * k;
    p.m_look += in * 0.22f * k;
    p.m_tilt += sg * 0.15f * a;
    p.m_hand[inner].z += 0.13f * k * calm;
    p.m_hand[inner].y += 0.07f * k * calm;
    p.m_hand[1 - inner].y -= 0.05f * k * calm;
    p.m_hand[1 - inner].x += 0.06f * k * calm;
    if ( block > 0.0f )
    {
        // Slalom: the outside hand punches across in front of the body and knocks the gate pole away.
        p.m_hand[1 - inner] =
            Vector3Lerp( p.m_hand[1 - inner], { -0.06f, -0.02f, 0.50f }, clampf( block, 0.0f, 1.0f ) );
        p.m_pole[1 - inner] = Vector3Lerp( p.m_pole[1 - inner], { 0.3f, -0.9f, -0.3f }, clampf( block, 0.0f, 1.0f ) );
    }
    if ( kind == AlpineKindE::GIANT )
    {
        // In a big turn the inside hand comes down to the snow and brushes it, the pole trailing.
        const float brush = smooth01( ( a - 0.50f ) / 0.25f ) * ( 1.0f - tuck );
        const float x = in * 0.62f;
        p.m_handAt[inner] = { x, snowY( x, lean ) + 0.05f, 0.30f };
        p.m_handFix[inner] = 0.85f * brush;
        // ... the pole trailing behind it along the skis, its tip off the snow.
        p.m_tip[inner] = p.m_handAt[inner] + Vector3{ in * 0.25f, -0.15f, -1.2f };
        p.m_plant[inner] = brush;
    }
}

/**
 * @brief A posture's local frame: a hockey stop's turn and lean, a fall's tumbling.
 * @param[in] p  the posture
 * @return the body's frame in the ski frame
 */
Matrix localOf( const PlanS &p )
{
    Matrix m = MatrixTranslate( 0.0f, -p.m_fallen * FallPivot, 0.0f );
    m = MatrixMultiply( m, MatrixRotateX( -p.m_pitch ) );
    m = MatrixMultiply( m, MatrixRotateZ( p.m_roll ) );
    m = MatrixMultiply( m, MatrixRotateY( p.m_turn ) );
    return MatrixMultiply( m, MatrixTranslate( 0.0f, p.m_drop, 0.0f ) );
}

/**
 * @brief A frame from three axes and an origin.
 * @param[in] x  first axis
 * @param[in] y  second
 * @param[in] z  third
 * @param[in] o  origin
 * @return the matrix
 */
Matrix frameOf( Vector3 x, Vector3 y, Vector3 z, Vector3 o )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = o.x, m.m13 = o.y, m.m14 = o.z;
    return m;
}

/**
 * @brief Where a knee goes in a ski boot: the boot leans the shin forward but holds it upright across the ski, so the
 *        knee lies over its ski, and skis on edge take the knees into the turn with them. Of the circle the knee can
 *        lie on (about the line from the hip to the ankle) the point where the shin stands upright across the ski, on
 *        the side the ski points to.
 * @param[in] hip     the hip joint
 * @param[in] ankle   where the ankle goes
 * @param[in] thigh   the thigh's length (hip to knee)
 * @param[in] shin    the shin's length (knee to ankle)
 * @param[in] across  the ski's axis across (the shin stands square to it)
 * @param[in] ahead   the side the knee bends to (the ski's forward)
 * @return the direction for SkinModel::reach(), from the hip-ankle line to the knee
 */
Vector3 bootKnee( Vector3 hip, Vector3 ankle, float thigh, float shin, Vector3 across, Vector3 ahead )
{
    const Vector3 to = ankle - hip;
    const float   len = Vector3Length( to );
    if ( len < 1e-4f || thigh < 1e-4f || shin < 1e-4f ) return ahead;
    const Vector3 u = to / len;
    const float   d = clampf( len, std::fabs( thigh - shin ) + 1e-3f, thigh + shin - 1e-3f );
    const float   cosA = clampf( ( thigh * thigh + d * d - shin * shin ) / ( 2.0f * thigh * d ), -1.0f, 1.0f );
    const float   r = thigh * std::sqrt( 1.0f - cosA * cosA );   // the circle's radius
    Vector3       e1 = across - u * Vector3DotProduct( across, u );
    const float   s = Vector3Length( e1 );
    if ( s < 1e-3f || r < 1e-4f ) return ahead;
    e1 = e1 / s;
    const Vector3 e2 = Vector3CrossProduct( u, e1 );
    // The knee at hip + u*thigh*cosA + r*(c*e1 + n*e2), the foot at hip + u*d; dot( across, knee - foot ) = 0
    // gives c (a leg that cannot stand so comes as close as it can).
    const float c = clampf( Vector3DotProduct( across, u ) * ( d - thigh * cosA ) / ( r * s ), -1.0f, 1.0f );
    const float n = std::sqrt( 1.0f - c * c ) * ( Vector3DotProduct( ahead, e2 ) >= 0.0f ? 1.0f : -1.0f );
    return e1 * c + e2 * n;
}

/** @brief The bones the poser moves, looked up once per body. */
struct BonesS
{
    int                    m_tpose = -1;              ///< the T-pose clip
    int                    m_pelvis = -1;             ///< pelvis
    int                    m_spine = -1;              ///< spine_01
    int                    m_spine2 = -1;             ///< spine_02
    int                    m_spine3 = -1;             ///< spine_03
    int                    m_neck = -1;               ///< neck_01
    int                    m_head = -1;               ///< the head
    int                    m_thigh[2] = { -1, -1 };   ///< thighs (left, right)
    int                    m_calf[2] = { -1, -1 };    ///< shins
    int                    m_foot[2] = { -1, -1 };    ///< feet
    int                    m_upper[2] = { -1, -1 };   ///< upper arms
    int                    m_lower[2] = { -1, -1 };   ///< forearms
    int                    m_hand[2] = { -1, -1 };    ///< hands
    int                    m_finger[2][4][3] = {};    ///< the fingers' three joints (index, middle, ring, pinky)
    int                    m_thumb[2][2] = {};        ///< the thumbs' first two joints
    bool                   m_ok = false;              ///< all there
    std::vector<Transform> m_rest;                    ///< the T-pose with the fists closed: where every posture starts
};

/**
 * @brief The bones of a body.
 * @param[in] figure  the figure
 * @param[in] body    0 male, 1 female
 * @return them
 */
const BonesS &bonesOf( const Figure &figure, int body )
{
    static BonesS bones[2];
    static bool   looked[2] = { false, false };
    BonesS       &b = bones[body];
    if ( looked[body] ) return b;
    looked[body] = true;
    const SkinModel &m = figure.body( body );
    b.m_tpose = figure.clip( body, "A_TPose" );
    b.m_pelvis = m.bone( "pelvis" );
    b.m_spine = m.bone( "spine_01" );
    b.m_spine2 = m.bone( "spine_02" );
    b.m_spine3 = m.bone( "spine_03" );
    b.m_neck = m.bone( "neck_01" );
    b.m_head = m.head();
    bool ok =
        b.m_tpose >= 0 && b.m_pelvis >= 0 && b.m_spine >= 0 && b.m_spine2 >= 0 && b.m_spine3 >= 0 && b.m_neck >= 0;
    const char *const sides[2] = { "_l", "_r" };
    const char *const fingers[4] = { "index", "middle", "ring", "pinky" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        b.m_thigh[s] = m.bone( "thigh" + sfx );
        b.m_calf[s] = m.bone( "calf" + sfx );
        b.m_foot[s] = m.bone( "foot" + sfx );
        b.m_upper[s] = m.bone( "upperarm" + sfx );
        b.m_lower[s] = m.bone( "lowerarm" + sfx );
        b.m_hand[s] = m.bone( "hand" + sfx );
        ok = ok && b.m_thigh[s] >= 0 && b.m_calf[s] >= 0 && b.m_foot[s] >= 0 && b.m_upper[s] >= 0 &&
             b.m_lower[s] >= 0 && b.m_hand[s] >= 0;
        for ( int f = 0; f < 4; ++f )
            for ( int j = 0; j < 3; ++j )
                b.m_finger[s][f][j] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( j + 1 ) + sfx );
        for ( int j = 0; j < 2; ++j ) b.m_thumb[s][j] = m.bone( "thumb_0" + std::to_string( j + 1 ) + sfx );
    }
    b.m_ok = ok;
    if ( !ok ) return b;
    // The fists closed round the grips: the fingers curled into the palm (the T-pose's palms face down).
    m.sample( b.m_tpose, 0.0f, b.m_rest );
    std::vector<Transform> &P = b.m_rest;
    for ( int s = 0; s < 2; ++s )
    {
        const float sd = s == 0 ? -1.0f : 1.0f;
        const float curl[3] = { 0.95f, 1.35f, 0.95f };
        for ( int f = 0; f < 4; ++f )
            for ( int j = 0; j < 3; ++j )
            {
                const int bone = b.m_finger[s][f][j];
                if ( bone >= 0 ) m.turn( P, bone, qz( sd * curl[j] ), P[bone].translation );
            }
        if ( b.m_thumb[s][1] >= 0 ) m.turn( P, b.m_thumb[s][1], qx( 0.6f ), P[b.m_thumb[s][1]].translation );
    }
    return b;
}

/**
 * @brief The giant slalom's start and the downhill's: in the house behind the wand, the poles planted beyond it, the
 *        body coiled forward over them, rocking to the gate's rhythm.
 * @param[in] s      the run
 * @param[in] clock  seconds (the rocking)
 * @return the posture
 */
PlanS gate( const AlpineStateS &s, float clock )
{
    PlanS       p = stance( 0.0f, s.m_kind );
    const float rock = std::sin( clock * 4.2f ) * ( 0.45f + 0.55f * smooth01( s.m_time / 2.5f ) );
    p.m_pelvis = { 0.0f, 0.70f - 0.03f * std::fabs( rock ), -0.15f + 0.08f * rock };
    p.m_hipPitch = 0.45f + 0.05f * rock;
    p.m_lean = 0.92f + 0.10f * rock;
    p.m_round = 0.12f;
    p.m_nod = -0.78f - 0.08f * rock;
    p.m_ski[0] = { 0.12f, 0.0f, 0.0f };
    p.m_ski[1] = { -0.12f, 0.0f, 0.0f };
    for ( int i = 0; i < 2; ++i )
    {
        const float sd = i == 0 ? 1.0f : -1.0f;
        p.m_hand[i] = { 0.24f, -0.12f, 0.34f };
        p.m_tip[i] = { sd * 0.36f, snowY( sd * 0.36f, 0.0f ) + 0.02f, 1.05f };
        p.m_plant[i] = 1.0f;
    }
    p.m_elbow = { 0.7f, -0.5f, -0.2f };
    onSnow( p, 0.0f );
    return p;
}

/**
 * @brief Out of the start: the explosion through the wand (pulled over the planted poles, the legs kicked back, the
 *        skis off the snow), then skating steps, each with a double-pole push.
 * @param[in] s  the run
 * @return the posture
 */
PlanS push( const AlpineStateS &s )
{
    PlanS       p = stance( 0.15f, s.m_kind );
    const float t = s.m_stroke;
    const float travel = t * std::max( s.m_speed, 2.0f ) * 0.85f;   // metres since the push (the tips stay put)
    if ( s.m_strokes <= 1 && t < 0.62f )
    {
        // The explosion: pulled forward over the poles planted beyond the wand, the legs swung back and up.
        const float u = clampf( t / 0.55f, 0.0f, 1.0f );
        const float pull = smooth01( u / 0.6f );
        const float kick = std::sin( Pi * clampf( ( u - 0.12f ) / 0.55f, 0.0f, 1.0f ) );
        p.m_pelvis = { 0.0f, 0.72f + 0.07f * kick, -0.15f + 0.28f * pull - 0.12f * smooth01( ( u - 0.6f ) / 0.4f ) };
        p.m_hipPitch = 0.45f + 0.2f * pull;
        p.m_lean = 0.92f + 0.16f * pull - 0.18f * smooth01( ( u - 0.7f ) / 0.3f );
        p.m_round = 0.12f;
        p.m_nod = -0.75f;
        for ( int i = 0; i < 2; ++i )
        {
            const float sd = i == 0 ? 1.0f : -1.0f;
            p.m_ski[i] = { sd * 0.12f, 0.0f, -0.16f * kick };
            p.m_hand[i] = Vector3Lerp( Vector3Lerp( { 0.24f, -0.12f, 0.34f }, { 0.21f, -0.55f, 0.0f }, pull ),
                                       { 0.24f, -0.75f, -0.15f }, smooth01( ( u - 0.55f ) / 0.45f ) );
            p.m_tip[i] = { sd * 0.36f, snowY( sd * 0.36f, 0.0f ) + 0.02f, 1.05f - travel };
            p.m_plant[i] = 1.0f - smooth01( ( u - 0.62f ) / 0.25f );
            p.m_pole[i] = { 0.12f, -0.95f, -0.22f };
        }
        p.m_elbow = { 0.6f, -0.3f, -0.6f };
        onSnow( p, 0.0f );
        for ( int i = 0; i < 2; ++i )
        {
            p.m_ski[i].y += 0.10f * kick;
            p.m_skiPitch[i] = -0.38f * kick;   // the tails up behind
        }
        return p;
    }
    // A skating step with a double-pole push: the poles planted ahead, the body folding down over them while one leg
    // pushes out to the side on its inner edge, the arms through past the hips; then the leg comes in under the body,
    // the body rises, the arms swing forward to the next plant.
    const float u = clampf( t / 0.6f, 0.0f, 1.0f );
    const float g = s.m_strokes % 2 == 0 ? 1.0f : -1.0f;   // the gliding ski's side (+1 the left one)
    const int   glide = g > 0.0f ? 0 : 1, kick = 1 - glide;
    const float drive = smooth01( std::min( u / 0.45f, 1.0f ) );
    const float back = smooth01( clampf( ( u - 0.45f ) / 0.55f, 0.0f, 1.0f ) );
    const float fold = u < 0.45f ? drive : 1.0f - back;
    const bool  exitDone = s.m_strokes <= 1;   // after the explosion only the arms come forward again
    p.m_pelvis = { exitDone ? 0.0f : g * 0.09f * ( 2.0f * drive - 1.0f ) * ( 1.0f - back ), 0.76f - 0.12f * fold,
                   -0.10f };
    p.m_hipPitch = 0.45f + 0.25f * fold;
    p.m_lean = 0.62f + 0.55f * fold;
    p.m_round = 0.08f + 0.12f * fold;
    p.m_nod = -0.45f - 0.45f * fold;
    for ( int i = 0; i < 2; ++i )
    {
        const float sd = i == 0 ? 1.0f : -1.0f;
        // Planted ahead at the beat, the tips staying where they went in while the body passes them.
        p.m_tip[i] = { sd * 0.33f, snowY( sd * 0.33f, 0.0f ) + 0.02f, 0.62f - travel };
        p.m_plant[i] = exitDone ? 0.0f : 1.0f - smooth01( ( u - 0.40f ) / 0.15f );
        const Vector3 plant = { 0.25f, -0.04f, 0.40f }, low = { 0.21f, -0.55f, 0.0f },
                      behind = { 0.24f, -0.75f, -0.15f };
        const Vector3 swing = { 0.27f, -0.30f, 0.16f };
        Vector3       hand;
        if ( exitDone )
            hand = Vector3Lerp( behind, swing, smooth01( u ) );
        else if ( u < 0.45f )
            hand = Vector3Lerp( plant, low, drive );
        else if ( u < 0.55f )
            hand = Vector3Lerp( low, behind, smooth01( ( u - 0.45f ) / 0.1f ) );
        else
        {
            const float k = smooth01( ( u - 0.55f ) / 0.45f );
            hand = behind * ( ( 1 - k ) * ( 1 - k ) ) + swing * ( 2 * k * ( 1 - k ) ) + plant * ( k * k );
        }
        p.m_hand[i] = hand;
        // Let go, the pole trails behind, then swings forward with the hand, the tip low ahead for the next plant.
        p.m_pole[i] =
            Vector3Lerp( { 0.10f, -0.95f, -0.22f }, { 0.12f, -0.97f, 0.15f }, smooth01( ( u - 0.5f ) / 0.5f ) );
    }
    p.m_elbow = { 0.6f, -0.3f, -0.5f };
    if ( !exitDone )
    {
        // The legs: the gliding ski under the body turned out a little, the other pushing out to the side and back,
        // on its inner edge, then lifted and brought in again.
        const float gx = g * 0.11f;
        p.m_ski[glide] = { gx + p.m_pelvis.x * 0.4f, 0.0f, 0.04f };
        p.m_skiYaw[glide] = g * 0.16f;
        Vector3 k;
        if ( u < 0.45f )
            k = Vector3Lerp( { -g * 0.12f, 0.0f, 0.02f }, { -g * 0.50f, 0.0f, -0.22f }, drive );
        else
            k = Vector3Lerp( { -g * 0.50f, 0.0f, -0.22f }, { -g * 0.12f, 0.0f, 0.02f }, back );
        p.m_ski[kick] = k;
        p.m_skiYaw[kick] = -g * ( 0.18f + 0.18f * fold );
        p.m_skiEdge[kick] = g * 0.35f * ( u < 0.45f ? drive : 1.0f - back );   // onto its inner edge
        onSnow( p, 0.0f );
        const float lift = u < 0.45f ? 0.0f : std::sin( Pi * back );
        p.m_ski[kick].y += 0.10f * lift;
        p.m_skiPitch[kick] = -0.12f * lift;
    }
    else
        onSnow( p, 0.0f );
    return p;
}

/**
 * @brief On the course: the stance as deep as the tuck, leaned into the turn, braking, absorbing a kicker's lip.
 * @param[in] s         the run
 * @param[in] leanRate  how fast the lean changes (rad/s): from one turn into the next the legs fold and let the body
 *                      cross over them low (the edge change of the World Cup racers)
 * @return the posture
 */
PlanS race( const AlpineStateS &s, float leanRate )
{
    // The downhill never stands quite upright at speed: a high tuck at least, the hands in front.
    const float b = clampf( s.m_brake, 0.0f, 1.0f );
    float       t = s.m_kind != AlpineKindE::DOWNHILL ? s.m_tuck : 0.3f + 0.7f * s.m_tuck;
    t *= 1.0f - 0.8f * b;
    PlanS p = stance( t, s.m_kind );
    turnInto( p, s.m_lean, t, s.m_kind, s.m_block );
    const float cross =
        smooth01( std::fabs( leanRate ) / 2.5f ) * ( 1.0f - smooth01( std::fabs( s.m_lean ) / 0.5f ) ) * ( 1.0f - t );
    p.m_pelvis.y -= 0.12f * cross;
    p.m_pelvis.z += 0.03f * cross;
    p.m_lean += 0.12f * cross;
    // Braking: wider, the skis in a little wedge on their inner edges, the body up and back.
    if ( b > 0.0f )
    {
        p.m_ski[0].x += 0.07f * b;
        p.m_ski[1].x -= 0.07f * b;
        p.m_skiYaw[0] -= 0.16f * b;
        p.m_skiYaw[1] += 0.16f * b;
        p.m_skiEdge[0] += 0.22f * b;
        p.m_skiEdge[1] -= 0.22f * b;
        p.m_pelvis.z -= 0.05f * b;
    }
    // Sliding sideways: more upright, the skis further apart.
    const float sk = clampf( s.m_skid, 0.0f, 1.0f ) * ( 1.0f - t );
    p.m_ski[0].x += 0.04f * sk;
    p.m_ski[1].x -= 0.04f * sk;
    // At a kicker's lip the legs suck up the pop and the body goes down and forward, to stay low over it.
    const float lip = smooth01( 1.0f - s.m_toLip / 0.35f ) * ( s.m_toLip >= 0.0f ? 1.0f : 0.0f );
    p.m_pelvis.y -= 0.13f * lip * ( 1.0f - 0.4f * t );
    p.m_lean += 0.16f * lip;
    p.m_nod -= 0.12f * lip;
    for ( int i = 0; i < 2; ++i ) p.m_hand[i].z += 0.08f * lip;
    onSnow( p, s.m_lean );
    return p;
}

/**
 * @brief In the air: compact off the lip, the arms forward, the legs reaching for the snow as it comes near; gone
 *        wrong (coming down far too steep) leaning back with the tips up and the arms circling.
 * @param[in] s      the run
 * @param[in] clock  seconds (the circling)
 * @return the posture
 */
PlanS air( const AlpineStateS &s, float clock )
{
    const float t = s.m_kind != AlpineKindE::DOWNHILL ? s.m_tuck : 0.3f + 0.7f * s.m_tuck;
    PlanS       p = stance( std::max( t, 0.45f ), s.m_kind );
    const float reach = smooth01( ( 1.6f - s.m_height ) / 1.3f ) * smooth01( ( s.m_time - 0.25f ) / 0.3f );
    const float tight = ( 1.0f - reach ) * smooth01( s.m_time / 0.15f + 0.4f );
    // Compact: the knees pulled up under the body, the back rounder; reaching, the legs long for the snow.
    p.m_pelvis.y = lerpf( std::min( p.m_pelvis.y, 0.58f ) - 0.10f * tight, std::max( p.m_pelvis.y, 0.66f ), reach );
    p.m_pelvis.z += 0.03f * tight;
    p.m_lean = lerpf( p.m_lean, 0.95f, 0.5f ) + 0.06f * tight - 0.15f * reach;
    p.m_round += 0.12f * tight;
    p.m_nod -= 0.10f;
    // The arms forward and out for the balance, the hands before the shoulders (tucked, they stay nearer the chin).
    const float arms = 1.0f - 0.35f * smooth01( ( t - 0.55f ) / 0.4f );
    for ( int i = 0; i < 2; ++i )
    {
        p.m_hand[i] = Vector3Lerp( p.m_hand[i], { 0.30f, 0.14f, 0.38f }, arms );
        p.m_pole[i] = Vector3Lerp( p.m_pole[i], { 0.22f, -0.92f, -0.25f }, arms );
    }
    p.m_elbow = Vector3Lerp( p.m_elbow, { 0.8f, -0.1f, 0.2f }, arms );
    const float wild = smooth01( ( s.m_sink - 6.0f ) / 2.5f );
    if ( wild > 0.0f )
    {
        p.m_lean = lerpf( p.m_lean, 0.20f, wild );
        p.m_hipPitch = lerpf( p.m_hipPitch, 0.1f, wild );
        p.m_pelvis.z -= 0.14f * wild;
        p.m_pelvis.y = lerpf( p.m_pelvis.y, 0.60f, wild );
        p.m_nod = lerpf( p.m_nod, -0.25f, wild );
        p.m_elbow = Vector3Lerp( p.m_elbow, { 0.9f, 0.0f, 0.0f }, wild );
        for ( int i = 0; i < 2; ++i )
        {
            const float   sd = i == 0 ? 1.0f : -1.0f;
            const float   a = clock * 9.0f + ( i == 0 ? 0.0f : 1.4f );
            const Vector3 circle = { 0.30f, -0.06f + 0.40f * std::cos( a ), 0.40f * std::sin( a ) };
            p.m_hand[i] = Vector3Lerp( p.m_hand[i], circle, wild );
            p.m_pole[i] = Vector3Lerp( p.m_pole[i], { 0.4f, -0.4f, -0.8f }, wild );
            p.m_ski[i].x += sd * 0.08f * wild;
            p.m_skiPitch[i] = 0.25f * wild;
        }
    }
    onSnow( p, s.m_lean );
    return p;
}

/**
 * @brief After the line: a hockey stop (the legs and the skis turned across, the upper body still facing down, the
 *        body laid against the slide, the edges throwing a cloud), then standing up: the poles raised for a best
 *        time (and later a ski lifted towards the cameras), the head down after a slow run, else a look at the board.
 * @param[in]  s      the run
 * @param[in]  clock  seconds (the breathing, the fists)
 * @param[out] spray  0..1 the cloud the edges throw
 * @return the posture
 */
PlanS finish( const AlpineStateS &s, float clock, float &spray )
{
    const float t = s.m_time, v = s.m_speed, side = s.m_side >= 0.0f ? 1.0f : -1.0f;
    const float across = smooth01( ( t - 0.10f ) / 0.32f );
    const float hard = across * clampf( ( v - 1.5f ) / 10.0f, 0.0f, 1.0f );
    const float up = smooth01( ( 3.0f - v ) / 2.0f ) * smooth01( ( t - 0.5f ) / 0.5f );
    spray = across * clampf( ( v - 2.0f ) / 7.0f, 0.0f, 1.0f );
    // Skidding across: low, the lean against the slide, angulated like a hard turn.
    const float lean = -side * 0.62f * hard;
    PlanS       p = stance( lerpf( 0.25f, 0.0f, up ), AlpineKindE::GIANT );
    turnInto( p, lean, 0.2f * ( 1.0f - up ), AlpineKindE::DOWNHILL, 0.0f );
    p.m_turn = side * 1.30f * across;
    p.m_roll = lean;
    p.m_twist -= side * 0.85f * across * ( 1.0f - 0.5f * up );
    p.m_hipYaw -= side * 0.30f * across;
    p.m_look -= side * 0.3f * across;
    // Standing: upright, the hands on the poles beside, out of breath.
    const PlanS still = [&]
    {
        PlanS q = stance( 0.0f, AlpineKindE::GIANT );
        q.m_turn = p.m_turn;
        q.m_twist = -side * 0.35f;
        q.m_hipYaw = -side * 0.10f;
        q.m_pelvis = { 0.0f, 0.88f, -0.07f };
        q.m_hipPitch = 0.18f;
        q.m_lean = 0.22f + 0.04f * std::sin( clock * 3.6f );
        q.m_nod = -0.18f;
        q.m_look = -side * 0.55f;   // to the board
        for ( int i = 0; i < 2; ++i )
        {
            const float sd = i == 0 ? 1.0f : -1.0f;
            q.m_hand[i] = { 0.30f, -0.42f, 0.22f };
            q.m_tip[i] = { sd * 0.40f, snowY( sd * 0.40f, 0.0f ) + 0.02f, 0.30f };
            q.m_plant[i] = 1.0f;
        }
        if ( s.m_slow )
        {
            // Disappointed: the head hanging, the shoulders round, leaning on the poles.
            q.m_nod = 0.55f;
            q.m_look = -side * 0.15f;
            q.m_round = 0.35f;
            q.m_lean = 0.42f;
            q.m_pelvis.z = -0.12f;
            for ( int i = 0; i < 2; ++i )
            {
                const float sd = i == 0 ? 1.0f : -1.0f;
                q.m_hand[i] = { 0.22f, -0.26f, 0.36f };
                q.m_tip[i] = { sd * 0.30f, snowY( sd * 0.30f, 0.0f ) + 0.02f, 0.55f };
            }
        }
        if ( s.m_best )
        {
            // A best time: the arms up, the poles raised high, the fists pumping; then a ski lifted to the cameras.
            const float joy = smooth01( ( t - 1.15f ) / 0.45f );
            const float pump = 0.05f * std::sin( clock * 8.0f );
            q.m_nod = lerpf( q.m_nod, -0.45f, joy );
            q.m_look = lerpf( q.m_look, -side * 0.25f, joy );
            q.m_lean = lerpf( q.m_lean, 0.02f, joy );
            for ( int i = 0; i < 2; ++i )
            {
                q.m_hand[i] = Vector3Lerp( q.m_hand[i], { 0.36f, 0.42f + pump, 0.10f }, joy );
                q.m_pole[i] = Vector3Lerp( q.m_pole[i], { 0.45f, 0.88f, 0.05f }, joy );
                q.m_plant[i] = 1.0f - joy;
            }
            q.m_elbow = Vector3Lerp( q.m_elbow, { 0.8f, 0.0f, -0.4f }, joy );
            const float lift = smooth01( ( t - 2.0f ) / 0.5f );
            const int   leg = side > 0.0f ? 1 : 0;   // the downhill ski, towards the cameras
            q.m_pelvis.x += ( leg == 0 ? -1.0f : 1.0f ) * 0.05f * lift;
            q.m_ski[leg].z += 0.30f * lift;
            q.m_skiPitch[leg] = 1.25f * lift;
            q.m_knees += ( leg == 0 ? 0.3f : -0.3f ) * lift;
        }
        return q;
    }();
    p = mixPlan( p, still, up );
    onSnow( p, lean );
    if ( s.m_best )
    {
        // The lifted ski stays up (onSnow() put it back on the snow).
        const int   leg = side > 0.0f ? 1 : 0;
        const float lift = smooth01( ( t - 2.0f ) / 0.5f ) * up;
        p.m_ski[leg].y += 0.50f * lift;
    }
    return p;
}

/**
 * @brief A fall: an edge caught, thrown back and to the side with the arms flung out, slammed down on the back, then
 *        sliding feet first and spinning slowly round, the knees up and the skis flat on the snow, the arms spread
 *        to brake; lying still, the head comes up, and the racer props himself up on the elbows.
 * @param[in] s  the run
 * @return the posture
 */
PlanS fall( const AlpineStateS &s )
{
    const float t = s.m_time, side = s.m_side >= 0.0f ? 1.0f : -1.0f;
    PlanS       p = stance( 0.55f, s.m_kind );
    const float thrown = smooth01( t / 0.35f );
    const float slam = smooth01( ( t - 0.22f ) / 0.45f );
    const float slide = smooth01( ( t - 0.5f ) / 2.6f );
    const float rest = smooth01( ( t - 3.0f ) / 1.0f );
    const float prop = smooth01( ( t - 4.2f ) / 0.9f );
    p.m_fallen = 1.0f;
    // Thrown back and over to the side, then flat on the back; sliding, the body rocks onto a hip and back and
    // spins round slowly as the snow brakes it.
    p.m_pitch = 0.45f * thrown + ( Pi * 0.5f - 0.45f ) * slam;
    p.m_roll = side * ( 0.6f * thrown - 0.6f * slam + 0.38f * std::sin( Pi * slide ) * ( 1.0f - rest ) );
    p.m_turn = side * 1.6f * slide;
    p.m_drop = lerpf( FallPivot, 0.20f + 0.08f * std::fabs( std::sin( p.m_roll ) ), slam );
    // The body: crouched as it was thrown, lying, then propped up.
    p.m_pelvis = { 0.0f, 0.62f, -0.10f };
    p.m_hipPitch = 0.3f;
    p.m_lean = lerpf( 0.55f, 0.12f, slam ) + 0.60f * prop;
    p.m_round = 0.1f;
    p.m_nod = lerpf( -0.35f, 0.50f, slam ) - 0.25f * rest * ( 1.0f - prop ) + 0.15f * prop;
    p.m_look = side * 0.35f * ( 1.0f - rest );
    // The skis: thrown up off the snow, then flat on it beside each other, the knees up (lying on the back the ski
    // frame's forward is the body's down, its up the body's front).
    for ( int i = 0; i < 2; ++i )
    {
        const float   sd = i == 0 ? 1.0f : -1.0f;
        const Vector3 lying = { sd * 0.19f, 0.04f + ( i == 0 ? 0.04f : -0.03f ), -0.23f };
        p.m_ski[i] = Vector3Lerp( { sd * 0.16f, 0.06f * thrown, 0.0f }, lying, slam );
        p.m_skiPitch[i] = -p.m_pitch + ( i == 0 ? 0.25f : -0.15f ) * thrown * ( 1.0f - slam );
        p.m_skiYaw[i] = sd * ( 0.12f + 0.25f * thrown * ( 1.0f - slam ) );
    }
    // The arms: flung out and up, then spread on the snow, the hands pressing in; at last the elbows under the body.
    for ( int i = 0; i < 2; ++i )
    {
        const Vector3 flung = { 0.50f, 0.22f, 0.12f + ( i == 0 ? 0.10f : -0.05f ) };
        const Vector3 spread = { 0.56f, -0.08f, -0.14f };
        const Vector3 elbows = { 0.26f, -0.38f, -0.26f };
        p.m_hand[i] = Vector3Lerp( Vector3Lerp( flung, spread, slam ), elbows, prop );
        p.m_pole[i] = Vector3Lerp( { 0.6f, 0.3f, -0.7f }, { 0.55f, -0.75f, -0.35f }, slam );
    }
    p.m_elbow = Vector3Lerp( { 0.6f, 0.2f, -0.6f }, { 0.3f, -0.2f, -0.9f }, prop );
    return p;
}

}   // namespace

AlpinePose::~AlpinePose()
{
    if ( !m_meshes ) return;
    for ( Mesh *m : { &m_ski, &m_plate, &m_poleBent, &m_poleStraight, &m_goggles, &m_cuff, &m_chin, &m_collar } )
        if ( m->vertexCount ) UnloadMesh( *m );
}

AlpinePose::PlanS AlpinePose::target( const AlpineStateS &s, int &mode )
{
    m_spray = 0.0f;
    switch ( s.m_phase )
    {
    case AlpinePhaseE::GATE: mode = M_GATE; return gate( s, m_clock );
    case AlpinePhaseE::AIR: mode = M_AIR; return air( s, m_clock );
    case AlpinePhaseE::FINISH: mode = M_FINISH; return finish( s, m_clock, m_spray );
    case AlpinePhaseE::FALL: mode = M_FALL; return fall( s );
    case AlpinePhaseE::RACE:
    default: break;
    }
    if ( s.m_stroke >= 0.0f && ( s.m_stroke < 0.62f || ( s.m_moreStrokes && s.m_stroke < 1.1f ) ) )
    {
        mode = M_START;
        return push( s );
    }
    mode = M_RACE;
    return race( s, m_leanRate );
}

void AlpinePose::update( const Figure &figure, const AlpineStateS &s, const OutfitS &outfit, float dt,
                         const Matrix *racer )
{
    m_clock += dt;
    m_kind = s.m_kind;
    if ( dt > 0.0f && !m_fresh ) m_leanRate = approach( m_leanRate, ( s.m_lean - m_leanBefore ) / dt, 12.0f, dt );
    m_leanBefore = s.m_lean;
    int         mode = M_RACE;
    const PlanS want = target( s, mode );
    if ( m_fresh )
    {
        m_shown = want;
        m_from = want;
        m_blend = 1.0f;
        m_comp = 0.0f;
        m_compVel = 0.0f;
        m_fresh = false;
    }
    else
    {
        // A new kind of posture blends from the one shown; a fall comes quick, out of the start slow into the tuck.
        if ( mode != m_mode )
        {
            m_from = m_shown;
            m_blend = 0.0f;
            m_blendTime = mode == M_FALL      ? 0.16f
                          : mode == M_AIR     ? 0.18f
                          : m_mode == M_AIR   ? 0.12f
                          : m_mode == M_START ? 0.45f
                                              : 0.3f;
        }
        else if ( mode == M_START && s.m_strokes != m_strokes )
        {
            m_from = m_shown;
            m_blend = 0.0f;
            m_blendTime = 0.12f;
        }
        m_blend = std::min( 1.0f, m_blend + dt / std::max( m_blendTime, 1e-3f ) );
        m_shown = mixPlan( m_from, want, smooth01( m_blend ) );
    }
    m_mode = mode;
    m_strokes = s.m_strokes;

    // A landing presses the body down into the legs, a spring that gives and comes back.
    if ( s.m_landed < m_landedBefore && s.m_landed < 0.25f )
        m_compVel += 0.5f + 1.5f * clampf( s.m_impact, 0.0f, 1.0f );
    m_landedBefore = s.m_landed;
    if ( dt > 0.0f )
        for ( float left = dt; left > 0.0f; left -= 0.01f )
        {
            const float h = std::min( left, 0.01f );
            m_compVel += ( -120.0f * m_comp - 13.0f * m_compVel ) * h;
            m_comp = clampf( m_comp + m_compVel * h, -0.05f, 0.24f );
        }
    PlanS shown = m_shown;
    shown.m_pelvis.y -= m_comp;
    shown.m_pelvis.z -= 0.25f * m_comp;
    shown.m_lean += 0.9f * m_comp;
    for ( int i = 0; i < 2; ++i ) shown.m_hand[i].z += 0.4f * m_comp;
    // The chest breathes: slowly in the gate, hard after the line.
    const float pant = mode == M_FINISH ? 1.0f : mode == M_GATE ? 0.5f : 0.15f;
    shown.m_round += pant * 0.035f * std::sin( m_clock * ( mode == M_FINISH ? 4.0f : 2.2f ) );
    m_local = localOf( shown );

    if ( !figure.ready() ) return;
    if ( !m_meshes ) buildMeshes();
    m_body = outfit.m_female ? 1 : 0;
    m_racer = racer;
    for ( int i = 0; i < 2; ++i ) m_plant[i] = shown.m_plant[i];
    m_pushing = mode == M_START;
    m_flying = mode == M_AIR || mode == M_FALL;
    m_falling = mode == M_FALL && m_fall.on() && racer;
    if ( m_falling ) m_fall.at( s.m_time );
    // (The feelings after the run once the hockey stop is done.)
    m_cheerT = mode == M_FINISH && m_cheer.on() && racer ? s.m_time - 1.3f : -1.0f;
    build( figure, shown );
    m_racer = nullptr;
}

void AlpinePose::build( const Figure &figure, const PlanS &p )
{
    const BonesS &b = bonesOf( figure, m_body );
    if ( !b.m_ok ) return;
    const SkinModel        &m = figure.body( m_body );
    std::vector<Transform> &P = m_posed;
    P = b.m_rest;
    const Quaternion footRest[2] = { P[b.m_foot[0]].rotation, P[b.m_foot[1]].rotation };
    const Quaternion handRest[2] = { P[b.m_hand[0]].rotation, P[b.m_hand[1]].rotation };

    // The hips, tipped forward with the lean and turned.
    m.shift( P, b.m_pelvis, p.m_pelvis - P[b.m_pelvis].translation );
    const Quaternion hips = QuaternionMultiply( qy( p.m_hipYaw ), qx( p.m_hipPitch ) );
    m.turn( P, b.m_pelvis, hips, P[b.m_pelvis].translation );
    // The upper body: turned (counter-rotation), leaned forward, tilted sideways (angulation); the upper back rounded.
    const Quaternion torso =
        QuaternionMultiply( qz( -p.m_side ), QuaternionMultiply( qx( p.m_lean ), qy( p.m_twist ) ) );
    m.turn( P, b.m_spine, QuaternionMultiply( torso, QuaternionInvert( hips ) ), P[b.m_spine].translation );
    const Vector3 lat = Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, torso );
    const Vector3 up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, torso );
    const Vector3 front = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, torso );
    m.turn( P, b.m_spine3, QuaternionFromAxisAngle( lat, p.m_round ), P[b.m_spine3].translation );
    // The head: nodded, turned and tilted against the upper body.
    {
        const Quaternion own =
            QuaternionMultiply( QuaternionMultiply( qy( p.m_look ), qx( p.m_nod ) ), qz( -p.m_tilt ) );
        m.turn( P, b.m_neck, QuaternionMultiply( QuaternionMultiply( torso, own ), QuaternionInvert( torso ) ),
                P[b.m_neck].translation );
    }

    // The legs: each ankle where its ski stands, the boot flat on the ski, the knee where the boot holds the shin: over
    // the ski, forward. Skis on edge take the knees into the turn; the posture's knees lean the shins a little further
    // in than the boots (a few degrees: a knee pushed in across its ski looked, from behind, bent backwards).
    for ( int s = 0; s < 2; ++s )
    {
        const Quaternion ski = QuaternionMultiply( qy( p.m_skiYaw[s] ),
                                                   QuaternionMultiply( qz( p.m_skiEdge[s] ), qx( -p.m_skiPitch[s] ) ) );
        const Vector3    boot = Vector3RotateByQuaternion( { 0.0f, AnkleUp, -AnkleBack }, ski );
        const Vector3    ahead = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, ski );
        const Vector3    square = Vector3RotateByQuaternion( Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, ski ),
                                                             QuaternionFromAxisAngle( ahead, -0.10f * p.m_knees ) );
        const int        th = b.m_thigh[s], ca = b.m_calf[s], foot = b.m_foot[s];
        const Vector3    ankle = p.m_ski[s] + boot;
        const Vector3    knee =
            bootKnee( P[th].translation, ankle, Vector3Distance( P[th].translation, P[ca].translation ),
                      Vector3Distance( P[ca].translation, P[foot].translation ), square, ahead );
        m.reach( P, th, ca, foot, ankle, knee );
        m.turn( P, foot,
                QuaternionMultiply( QuaternionMultiply( ski, footRest[s] ), QuaternionInvert( P[foot].rotation ) ),
                P[foot].translation );
        // The ski under the boot, where the leg could reach.
        const Vector3 at = P[foot].translation - boot;
        m_skiAt[s] = MatrixMultiply( QuaternionToMatrix( ski ), MatrixTranslate( at.x, at.y, at.z ) );
        // The boot's cuff round the shin.
        const Vector3 shin = Vector3Normalize( P[b.m_calf[s]].translation - P[foot].translation );
        Vector3       across = Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, ski );
        across = Vector3Normalize( across - shin * Vector3DotProduct( across, shin ) );
        const Vector3 o = P[foot].translation - shin * 0.035f;
        m_cuffAt[s] = frameOf( across, shin, Vector3CrossProduct( across, shin ), o );
    }

    // The arms: the hands to their places (in the upper body's frame, or fixed in the ski frame), the elbows as asked.
    const Vector3 neck = P[b.m_neck].translation;
    for ( int s = 0; s < 2; ++s )
    {
        const float   sd = s == 0 ? 1.0f : -1.0f;
        auto          dirOf = [&]( Vector3 v ) { return lat * ( sd * v.x ) + up * v.y + front * v.z; };
        const Vector3 target = Vector3Lerp( neck + dirOf( p.m_hand[s] ), p.m_handAt[s], p.m_handFix[s] );
        const int     hand = b.m_hand[s];
        const Vector3 out = lat * sd;
        // The fist round the grip, a little beyond the wrist towards the fingers.
        auto fistOf = [&]()
        {
            const Quaternion turned = QuaternionMultiply( P[hand].rotation, QuaternionInvert( handRest[s] ) );
            return P[hand].translation + Vector3RotateByQuaternion( { sd * 0.080f, -0.028f, 0.0f }, turned );
        };
        // Where the pole points (free in the upper body's frame, or to its planted tip), and the wrist turning the
        // grip along it (it runs through the fist from the index finger to the little one). Twice: the fist ends
        // where it was asked to be, however the wrist turned it.
        Vector3 dir = { 0.0f, -1.0f, 0.0f }, x = { 1.0f, 0.0f, 0.0f };
        float   len = PoleLength;
        Vector3 aim = target;
        for ( int pass = 0; pass < 2; ++pass )
        {
            m.reach( P, b.m_upper[s], b.m_lower[s], hand, aim, dirOf( p.m_elbow ) );
            dir = Vector3Normalize( dirOf( p.m_pole[s] ) );
            len = PoleLength;
            if ( p.m_plant[s] > 0.001f )
            {
                // Aimed so that the tip (off the shaft's line where the pole is bent) goes in where it was planted.
                Vector3 side = out - dir * Vector3DotProduct( out, dir );
                side = Vector3Length( side ) < 1e-3f ? lat : Vector3Normalize( side );
                const Vector3 to = p.m_tip[s] + side * ( m_kind == AlpineKindE::DOWNHILL ? PoleBend : 0.0f ) - fistOf();
                const float   d = Vector3Length( to );
                if ( d > 1e-3f )
                {
                    dir = Vector3Normalize( Vector3Lerp( dir, to * ( 1.0f / d ), p.m_plant[s] ) );
                    len = lerpf( PoleLength, clampf( d + 0.06f, 0.95f, PoleLength ), p.m_plant[s] );
                }
            }
            const Quaternion now = QuaternionMultiply( P[hand].rotation, QuaternionInvert( handRest[s] ) );
            const Vector3    grip0 = Vector3RotateByQuaternion( { 0.0f, 0.0f, -1.0f }, now );
            m.turn( P, hand, QuaternionFromVector3ToVector3( grip0, dir ), P[hand].translation );
            aim = aim + ( target - fistOf() );
        }
        // The pole's frame: along the shaft, its bend (inwards, round the body) towards -x.
        x = out - dir * Vector3DotProduct( out, dir );
        x = Vector3Length( x ) < 1e-3f ? lat : Vector3Normalize( x );
        const Vector3 top = fistOf() - dir * 0.06f;
        m_poleAt[s] = frameOf( x, dir * ( len / PoleLength ), Vector3CrossProduct( x, dir ), top );
    }

    m_centre = Vector3Lerp( P[b.m_pelvis].translation, P[b.m_spine3].translation, 0.6f );
    // Helmet and goggles ride on the head.
    {
        const int        head = b.m_head;
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    hu = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, turn );
        const Vector3    hf = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, turn );
        const Vector3    hl = Vector3CrossProduct( hu, hf );
        const Vector3    centre = P[head].translation + hu * 0.10f + hf * 0.01f;
        m_helmetAt = frameOf( hl, hu, hf, centre );
        m_gogglesAt = frameOf( hl, hu, hf, centre );
    }
    // The suit's collar round the neck, from its root to the head (y scaled to the neck's length).
    {
        const Vector3 a = P[b.m_neck].translation, y = P[b.m_head].translation - a;
        Vector3       x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
        if ( Vector3Length( x ) < 1e-4f ) x = Vector3CrossProduct( y, { 1.0f, 0.0f, 0.0f } );
        x = Vector3Normalize( x );
        m_neckAt = frameOf( x, y, Vector3Normalize( Vector3CrossProduct( x, y ) ), a );
    }

    // A real fall (Tumble.h) over the posture: its pose, the skis, the boots, the poles and the helmet carried onto it
    // (a ski that came off lies where it slid), its frame in place of the ski frame.
    if ( m_falling )
    {
        m_fall.pose( m, P );
        for ( int s = 0; s < 2; ++s )
        {
            m_skiAt[s] = m_fall.ski( s, m_fall.carry( m_skiAt[s], b.m_foot[s] ) );
            m_cuffAt[s] = m_fall.carry( m_cuffAt[s], b.m_calf[s] );
            m_poleAt[s] = m_fall.carry( m_poleAt[s], b.m_hand[s] );
        }
        m_helmetAt = m_fall.carry( m_helmetAt, b.m_head );
        m_gogglesAt = m_fall.carry( m_gogglesAt, b.m_head );
        m_neckAt = m_fall.carry( m_neckAt, b.m_neck );
        m_centre = m_fall.carry( m_centre, b.m_spine3 );
        m_local = MatrixMultiply( m_fall.world(), MatrixInvert( *m_racer ) );
    }
    // The feelings after the run (Cheer.h) over the standing racer: the poles, the helmet carried with the arms and
    // the head, the skis with the feet (a hop lifts them).
    if ( m_cheerT >= 0.0f )
    {
        m_cheer.pose( m, m_cheerT, P );
        for ( int s = 0; s < 2; ++s )
        {
            m_skiAt[s] = m_cheer.carry( m_skiAt[s], b.m_foot[s] );
            m_cuffAt[s] = m_cheer.carry( m_cuffAt[s], b.m_calf[s] );
            m_poleAt[s] = m_cheer.carry( m_poleAt[s], b.m_hand[s] );
        }
        m_helmetAt = m_cheer.carry( m_helmetAt, b.m_head );
        m_gogglesAt = m_cheer.carry( m_gogglesAt, b.m_head );
        m_neckAt = m_cheer.carry( m_neckAt, b.m_neck );
    }

    // The motion layer on the body's frame (the hockey stop's turn and a fall's tumbling in it): the skis planted but
    // in the air and a fall, the hands kept on planted poles; the pushes out of the start, the player's, at once.
    // (The poser's own blends and its landing spring stay: the layer adds the swing, the head and the contacts.)
    if ( m_racer )
    {
        MotionCueS cue;
        cue.m_world = MatrixMultiply( m_local, *m_racer );
        cue.m_clock = m_clock;
        cue.m_base = -SnowLift;
        for ( int s = 0; s < 2; ++s )
        {
            cue.m_feet[s] = m_flying ? 0.0f : 1.0f;
            cue.m_hands[s] = clampf( m_plant[s], 0.0f, 1.0f );
        }
        cue.m_snap = m_pushing ? 1.0f : 0.0f;
        cue.m_tune = &AlpineMotion;
        if ( m_falling ) m_fall.cue( cue, cue.m_world );
        if ( m_cheerT >= 0.0f )
        {
            m_cheer.cue( cue );
            cue.m_hands[0] = cue.m_hands[1] = 0.0f;
        }
        m_motion.apply( m, P, cue );
        if ( m_motion.active() )
        {
            for ( int s = 0; s < 2; ++s )
            {
                m_skiAt[s] = m_motion.carry( m_skiAt[s], b.m_foot[s] );
                m_cuffAt[s] = m_motion.carry( m_cuffAt[s], b.m_calf[s] );
                m_poleAt[s] = m_motion.shift( m_poleAt[s], b.m_hand[s] );
            }
            m_helmetAt = m_motion.carry( m_helmetAt, b.m_head );
            m_gogglesAt = m_motion.carry( m_gogglesAt, b.m_head );
            m_neckAt = m_motion.carry( m_neckAt, b.m_neck );
            m_centre = m_motion.carry( m_centre, b.m_spine3 );
        }
    }
    m.skin( P, m_bones );
}

void AlpinePose::buildMeshes()
{
    m_meshes = true;
    // A ski of 2.05 m: waisted under the binding (the sidecut that carves), the tip rising, the tail a little up;
    // white on top for the outfit's colour, a dark stripe, dark sidewalls and base.
    {
        MeshBuilder mb;
        const Color top = WHITE, wall = { 70, 72, 80, 255 }, base = { 28, 28, 32, 255 }, stripe = { 30, 30, 34, 255 };
        const int   n = 16;
        auto        at = [&]( int i, float &z, float &y, float &w, float &t )
        {
            const float u = static_cast<float>( i ) / ( n - 1 );   // 0 tail .. 1 tip
            z = lerpf( -0.98f, 1.07f, u );
            const float waist = std::fabs( z - 0.04f ) / 1.03f;
            w = 0.034f + 0.017f * waist * waist;
            y = 0.0f;
            if ( z > 0.86f ) y = 0.11f * smooth01( ( z - 0.86f ) / 0.21f );
            if ( z < -0.88f ) y = 0.025f * smooth01( ( -0.88f - z ) / 0.10f );
            t = lerpf( 0.006f, 0.016f, 1.0f - std::min( std::fabs( z ) / 1.0f, 1.0f ) );
        };
        for ( int i = 0; i + 1 < n; ++i )
        {
            float za, ya, wa, ta, zb, yb, wb, tb;
            at( i, za, ya, wa, ta );
            at( i + 1, zb, yb, wb, tb );
            const Vector3 a0 = { -wa, ya, za }, a1 = { wa, ya, za }, b0 = { -wb, yb, zb }, b1 = { wb, yb, zb };
            const Vector3 ua = { 0.0f, ta, 0.0f }, ub = { 0.0f, tb, 0.0f };
            mb.quad( a0 + ua, b0 + ub, b1 + ub, a1 + ua, top );
            mb.quad( a0, a1, b1, b0, base );
            mb.quad( a1 + ua, b1 + ub, b1, a1, wall );   // the edges face out (wound the other way they faced in)
            mb.quad( b0, b0 + ub, a0 + ua, a0, wall );
            // The stripe down the middle, a hair above the top.
            const Vector3 s = { 0.0f, 0.0012f, 0.0f };
            const float   sa = wa * 0.22f, sb = wb * 0.22f;
            if ( za > -0.9f && zb < 0.9f )
                mb.quad( Vector3{ -sa, ya, za } + ua + s, Vector3{ -sb, yb, zb } + ub + s,
                         Vector3{ sb, yb, zb } + ub + s, Vector3{ sa, ya, za } + ua + s, stripe );
        }
        mb.quad( { -0.034f, 0.006f, -0.98f }, { 0.034f, 0.006f, -0.98f }, { 0.034f, 0.0f, -0.98f },
                 { -0.034f, 0.0f, -0.98f }, wall );
        m_ski = mb.build();
    }
    // The race plate, the binding's toe and heel and the boot's lower shell, on the ski (not tinted).
    {
        MeshBuilder mb;
        const Color plate = { 150, 152, 160, 255 }, binding = { 46, 46, 52, 255 }, shell = { 30, 31, 36, 255 };
        const Color buckle = { 190, 192, 200, 255 };
        mb.box( { 0.0f, 0.026f, -0.03f }, { 0.036f, 0, 0 }, { 0, 0.010f, 0 }, { 0, 0, 0.30f }, plate );
        mb.box( { 0.0f, 0.050f, 0.17f }, { 0.040f, 0, 0 }, { 0, 0.016f, 0 }, { 0, 0, 0.05f }, binding );
        mb.box( { 0.0f, 0.054f, -0.20f }, { 0.040f, 0, 0 }, { 0, 0.020f, 0 }, { 0, 0, 0.06f }, binding );
        // The boot's lower shell: rounded sections from the heel to the toe, flat on the sole, high round the ankle
        // (where the cuff takes over), falling over the instep to the toe.
        const int n = 12, around = 14;
        auto      ring = [&]( int i, int k )
        {
            const float u = static_cast<float>( i ) / ( n - 1 );
            const float z = lerpf( -0.150f, 0.185f, u );
            const float top = z < 0.0f ? 0.200f : lerpf( 0.180f, 0.088f, smooth01( z / 0.185f ) );
            const float bottom = 0.036f;
            float       w = 0.051f + 0.007f * std::sin( Pi * u );
            float       h = 0.5f * ( top - bottom );
            const float end = u < 0.1f ? u / 0.1f : u > 0.82f ? ( 1.0f - u ) / 0.18f : 1.0f;   // round heel and toe
            w *= 0.55f + 0.45f * std::sqrt( clampf( end, 0.0f, 1.0f ) );
            h *= 0.75f + 0.25f * std::sqrt( clampf( end, 0.0f, 1.0f ) );
            const float a = 2.0f * Pi * k / around, c = std::cos( a ), sn = std::sin( a );
            auto soft = []( float v ) { return ( v < 0.0f ? -1.0f : 1.0f ) * std::pow( std::fabs( v ), 0.55f ); };
            return Vector3{ w * soft( c ), bottom + h + h * soft( sn ), z };
        };
        // (Wound to face out: the other way round the shell showed its inside, and vanished from outside with the back
        // faces culled.)
        for ( int i = 0; i + 1 < n; ++i )
            for ( int k = 0; k < around; ++k )
                mb.quad( ring( i, k ), ring( i, k + 1 ), ring( i + 1, k + 1 ), ring( i + 1, k ), shell );
        for ( int k = 0; k < around; ++k )
        {
            mb.triangle( ring( 0, k + 1 ), ring( 0, k ), { 0.0f, 0.11f, -0.150f }, shell );
            mb.triangle( ring( n - 1, k ), ring( n - 1, k + 1 ), { 0.0f, 0.06f, 0.185f }, shell );
        }
        mb.box( { 0.0f, 0.150f, 0.030f }, { 0.050f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.014f }, buckle );
        mb.box( { 0.0f, 0.118f, 0.095f }, { 0.040f, 0, 0 }, { 0, 0.006f, 0 }, { 0, 0, 0.012f }, buckle );
        m_plate = mb.build();
    }
    // The cuff round the shin (along +y from the ankle), with two buckles.
    {
        MeshBuilder mb;
        const Color shell = { 30, 31, 36, 255 }, buckle = { 190, 192, 200, 255 };
        const Color rim = { 70, 72, 80, 255 };
        const int   sides = 14;
        auto        at = [&]( int i, float y, float r )
        {
            const float a = 2.0f * Pi * i / sides;
            // A little higher at the back (the spoiler), the front a flatter tongue.
            const float back = std::cos( a ) < 0.0f ? -std::cos( a ) : 0.0f;
            return Vector3{ std::sin( a ) * r * 0.90f, y + ( y > 0.1f ? 0.025f * back : 0.0f ),
                            std::cos( a ) * r * 1.10f };
        };
        for ( int i = 0; i < sides; ++i )
        {
            mb.quad( at( i, -0.04f, 0.066f ), at( i + 1, -0.04f, 0.066f ), at( i + 1, 0.17f, 0.061f ),
                     at( i, 0.17f, 0.061f ), shell );
            mb.quad( at( i, 0.17f, 0.061f ), at( i + 1, 0.17f, 0.061f ), at( i + 1, 0.20f, 0.060f ),
                     at( i, 0.20f, 0.060f ), rim );
        }
        for ( float y : { 0.06f, 0.14f } )
            mb.box( { 0.0f, y, 0.074f }, { 0.04f, 0, 0 }, { 0, 0.007f, 0 }, { 0, 0, 0.006f }, buckle );
        m_cuff = mb.build();
    }
    // The poles, from the top of the grip down +y: the grip, the shaft, a small basket, the tip. The downhill's is
    // bent round the body below the grip (its tip off the line towards -x, inwards), the giant slalom's straight.
    for ( int k = 0; k < 2; ++k )
    {
        MeshBuilder mb;
        const Color grip = { 26, 26, 30, 255 }, shaft = { 196, 198, 206, 255 }, basket = { 30, 30, 34, 255 };
        const bool  bent = k == 0;
        auto        point = [&]( float y )
        {
            // The bend: straight to 0.30 m, curving over 0.25 m, then straight again (PoleBend off at the tip).
            if ( !bent || y < 0.30f ) return Vector3{ 0.0f, y, 0.0f };
            const float   a = 0.205f * smooth01( ( y - 0.30f ) / 0.25f );
            const float   s0 = std::min( y - 0.30f, 0.25f );
            const Vector3 mid = { -0.5f * s0 * std::sin( a ), 0.30f + s0, 0.0f };
            return y <= 0.55f ? mid : Vector3{ mid.x - ( y - 0.55f ) * std::sin( 0.205f ), y, 0.0f };
        };
        mb.tube( { 0.0f, -0.005f, 0.0f }, { 0.0f, 0.15f, 0.0f }, 0.016f, 8, grip );
        float last = 0.15f;
        for ( float y : { 0.30f, 0.38f, 0.46f, 0.55f, PoleLength - 0.10f } )
        {
            mb.tube( point( last ), point( y ), 0.0085f, 6, shaft );
            last = y;
        }
        const Vector3 b = point( PoleLength - 0.09f ), end = point( PoleLength );
        mb.tube( point( PoleLength - 0.10f ), end, 0.005f, 5, basket );
        mb.tube( b, b + Vector3{ 0.0f, 0.012f, 0.0f }, 0.034f, 10, basket );
        ( bent ? m_poleBent : m_poleStraight ) = mb.build();
    }
    // Goggles: a curved mirrored lens in a dark frame round the front of the helmet, a strap round the back (in the
    // helmet's frame: its centre at the origin, y up, z forward).
    {
        MeshBuilder mb;
        const Color frame = { 24, 24, 28, 255 }, lens = { 235, 150, 50, 255 }, strap = { 34, 34, 40, 255 };
        const int   n = 12;
        auto ring = [&]( float a, float y, float r ) { return Vector3{ std::sin( a ) * r, y, std::cos( a ) * r }; };
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = lerpf( -1.15f, 1.15f, static_cast<float>( i ) / n ),
                        a1 = lerpf( -1.15f, 1.15f, static_cast<float>( i + 1 ) / n );
            mb.quad( ring( a0, -0.072f, 0.128f ), ring( a1, -0.072f, 0.128f ), ring( a1, -0.004f, 0.140f ),
                     ring( a0, -0.004f, 0.140f ), frame );
            const float b0 = lerpf( -0.95f, 0.95f, static_cast<float>( i ) / n ),
                        b1 = lerpf( -0.95f, 0.95f, static_cast<float>( i + 1 ) / n );
            mb.quad( ring( b0, -0.064f, 0.133f ), ring( b1, -0.064f, 0.133f ), ring( b1, -0.012f, 0.1435f ),
                     ring( b0, -0.012f, 0.1435f ), lens );
            const float c0 = lerpf( 1.15f, 2.0f * Pi - 1.15f, static_cast<float>( i ) / n );
            const float c1 = lerpf( 1.15f, 2.0f * Pi - 1.15f, static_cast<float>( i + 1 ) / n );
            mb.quad( ring( c0, -0.050f, 0.1375f ), ring( c1, -0.050f, 0.1375f ), ring( c1, -0.022f, 0.1375f ),
                     ring( c0, -0.022f, 0.1375f ), strap );
        }
        m_goggles = mb.build();
    }
    // The slalom helmet's chin guard: a bar round in front of the chin, held by a strut from each side of the helmet.
    {
        MeshBuilder mb;
        const Color bar = { 34, 34, 40, 255 };
        auto ring = [&]( float a, float y, float r ) { return Vector3{ std::sin( a ) * r, y, std::cos( a ) * r }; };
        const int n = 8;
        for ( int i = 0; i < n; ++i )
        {
            const float a0 = lerpf( -0.85f, 0.85f, static_cast<float>( i ) / n ),
                        a1 = lerpf( -0.85f, 0.85f, static_cast<float>( i + 1 ) / n );
            mb.tube( ring( a0, -0.205f, 0.150f ), ring( a1, -0.205f, 0.150f ), 0.014f, 6, bar );
        }
        for ( float sd : { -1.0f, 1.0f } )
            mb.tube( ring( sd * 0.85f, -0.205f, 0.150f ), ring( sd * 1.45f, -0.07f, 0.128f ), 0.011f, 6, bar );
        m_chin = mb.build();
    }
    // The race suit's high collar: a short cone up the neck to the jaw, wide over the collarbones (the body's own
    // neck shows down to a V on the chest; a racer's suit closes right under the chin). Tinted with the suit.
    {
        MeshBuilder mb;
        mb.frustum( { 0, -0.8f, 0 }, 1.65f, 0.135f, 0.06f, 14, WHITE, WHITE );
        m_collar = mb.build();
    }
}

void AlpinePose::draw( Renderer &r, const Figure &figure, const Matrix &racer, const OutfitS &outfit, const SuitSnow *snow ) const
{
    if ( !figure.ready() || m_bones.empty() || !m_meshes ) return;
    const Matrix     w = world( racer );
    const SkinModel &m = figure.body( m_body );
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC, outfit.m_layout, outfit.m_accent );
    // The bib and the snow on the suit come with the material (not into the shadow map: it needs no colours).
    const bool decal = !r.inShadowPass() && ( outfit.m_bib > 0 || ( snow && snow->any() ) );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        // Only the body; the eyes and brows are under the goggles.
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
        if ( decal )
            r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, outfit.m_bib, outfit.m_nation, m_body == 1, snow ),
                           m_bones.data(), static_cast<int>( m_bones.size() ), w );
        else
            r.drawSkinned( m.m_body.meshes[i], material, m_bones.data(), static_cast<int>( m_bones.size() ), w );
    }
    // The downhill's skis are 2.15 m long, the giant slalom's 1.95 m, the slalom's 1.65 m.
    const float  skiLength = m_kind == AlpineKindE::DOWNHILL ? 1.05f : m_kind == AlpineKindE::GIANT ? 0.95f : 0.81f;
    const Matrix length = MatrixScale( 1.0f, 1.0f, skiLength );
    for ( int s = 0; s < 2; ++s )
    {
        const Matrix ski = MatrixMultiply( m_skiAt[s], w );
        r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( length, ski ), outfit.m_skis );
        r.draw( m_plate, SurfaceE::PLAIN, ski );
        r.draw( m_cuff, SurfaceE::PLAIN, MatrixMultiply( m_cuffAt[s], w ) );
        r.draw( m_kind == AlpineKindE::DOWNHILL ? m_poleBent : m_poleStraight, SurfaceE::PLAIN,
                MatrixMultiply( m_poleAt[s], w ) );
    }
    r.draw( m_collar, SurfaceE::PLAIN, MatrixMultiply( m_neckAt, w ), outfit.m_suitA );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( m_helmetAt, w ), outfit.m_helmet );
    // The goggles pushed up onto the helmet in the finish area (the eyes then show, blinking).
    const float lift = m_cheerT >= 0.0f ? smooth01( ( m_cheerT - 0.4f ) / 0.5f ) : 0.0f;
    r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( MatrixMultiply( gogglesLift( lift ), m_gogglesAt ), w ) );
    if ( m_kind == AlpineKindE::SLALOM ) r.draw( m_chin, SurfaceE::PLAIN, MatrixMultiply( m_gogglesAt, w ) );
    if ( lift > 0.3f ) drawFace( r, m, m_bones.data(), static_cast<int>( m_bones.size() ), w, outfit.m_looks );
}

void AlpinePose::eyes( const Matrix &racer, Vector3 &eye, Vector3 &look ) const
{
    const Matrix  g = MatrixMultiply( m_gogglesAt, world( racer ) );
    const Vector3 up = Vector3Normalize( Vector3{ g.m4, g.m5, g.m6 } );
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
    eye = Vector3{ g.m12, g.m13, g.m14 } + look * 0.09f - up * 0.035f;
}

void AlpinePose::mouth( const Matrix &racer, Vector3 &mouth, Vector3 &look ) const
{
    const Matrix  g = MatrixMultiply( m_gogglesAt, world( racer ) );
    const Vector3 up = Vector3Normalize( Vector3{ g.m4, g.m5, g.m6 } );
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
    mouth = Vector3{ g.m12, g.m13, g.m14 } + look * 0.12f - up * 0.13f;
}

void AlpinePose::sprayAt( const Matrix &racer, Vector3 &at, Vector3 &away ) const
{
    // A fall throws it up under the sliding body (its velocity: the way it slides).
    if ( m_falling )
    {
        at = m_fall.spot();
        const Vector3 v = m_fall.velocity();
        away = Vector3Length( v ) > 0.5f ? Vector3Normalize( Vector3{ v.x, 0.0f, v.z } ) : Vector3{ 1.0f, 0.0f, 0.0f };
        return;
    }
    // Between the skis, thrown on the way the racer still slides: the skis' bases face it.
    const Matrix  w = world( racer );
    const Vector3 a = Vector3Transform( { m_skiAt[0].m12, m_skiAt[0].m13, m_skiAt[0].m14 }, w );
    const Vector3 b = Vector3Transform( { m_skiAt[1].m12, m_skiAt[1].m13, m_skiAt[1].m14 }, w );
    at = Vector3Lerp( a, b, 0.5f );
    away = Vector3Normalize( Vector3{ racer.m8, 0.0f, racer.m10 } );
}

}   // namespace coldgold
