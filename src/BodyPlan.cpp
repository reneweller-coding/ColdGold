/**
 * @file BodyPlan.cpp
 * @brief Postures as numbers and the skeleton bent into them.
 * @author Rene Weller
 */
#include "BodyPlan.h"

#include "MathUtil.h"

#include <raymath.h>

#include <map>
#include <string>

namespace coldgold
{

namespace
{

/**
 * @brief A value held within bounds by plain comparisons. (MSVC 14.52 miscompiled the std::min / std::max of clampf()
 *        in this file: it read the address of a bound from a slot it had never written.)
 * @param[in] v   the value
 * @param[in] lo  lower bound
 * @param[in] hi  upper bound
 * @return v within [lo, hi]
 */
inline float clip( float v, float lo, float hi )
{
    return v < lo ? lo : ( v > hi ? hi : v );
}

/**
 * @brief Smoothstep of a parameter held to [0, 1] (as smooth01(), with clip()).
 * @param[in] t  parameter
 * @return 0..1 with zero slope at both ends
 */
inline float ease( float t )
{
    t = clip( t, 0.0f, 1.0f );
    return t * t * ( 3.0f - 2.0f * t );
}

/** @return a turn about the figure's x (positive: its up tips forward) */
Quaternion qx( float a )
{
    return QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, a );
}

/** @return a turn about the figure's y (positive: its forward turns to the left) */
Quaternion qy( float a )
{
    return QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, a );
}

/** @return a turn about the figure's z (positive: its up tips to the right) */
Quaternion qz( float a )
{
    return QuaternionFromAxisAngle( { 0.0f, 0.0f, 1.0f }, a );
}

/**
 * @brief A turn from two pairs of directions: the first pair's onto the second's (the second of each pair is made
 *        square to the first).
 * @param[in] a0  first direction before
 * @param[in] b0  second direction before
 * @param[in] a1  first direction after
 * @param[in] b1  second direction after
 * @return the turn
 */
Quaternion turnOnto( Vector3 a0, Vector3 b0, Vector3 a1, Vector3 b1 )
{
    auto frame = []( Vector3 a, Vector3 b )
    {
        a = Vector3Normalize( a );
        b = b - a * Vector3DotProduct( a, b );
        if ( Vector3Length( b ) < 1e-5f )
            b = std::fabs( a.y ) < 0.9f ? Vector3{ 0.0f, 1.0f, 0.0f } : Vector3{ 1.0f, 0.0f, 0.0f };
        b = Vector3Normalize( b - a * Vector3DotProduct( a, b ) );
        const Vector3 c = Vector3CrossProduct( a, b );
        Matrix        m = MatrixIdentity();
        m.m0 = a.x, m.m1 = a.y, m.m2 = a.z;
        m.m4 = b.x, m.m5 = b.y, m.m6 = b.z;
        m.m8 = c.x, m.m9 = c.y, m.m10 = c.z;
        return m;
    };
    const Matrix f0 = frame( a0, b0 ), f1 = frame( a1, b1 );
    return QuaternionNormalize( QuaternionFromMatrix( MatrixMultiply( MatrixTranspose( f0 ), f1 ) ) );
}

/**
 * @brief Gives a bone (and all on it) a turn in the figure's frame, about its own joint.
 * @param[in]     m     the body
 * @param[in,out] P     the pose
 * @param[in]     bone  the bone
 * @param[in]     want  its turn
 */
void orient( const SkinModel &m, std::vector<Transform> &P, int bone, Quaternion want )
{
    if ( bone < 0 ) return;
    m.turn( P, bone, QuaternionMultiply( want, QuaternionInvert( P[bone].rotation ) ), P[bone].translation );
}

}   // namespace

BodyPlanS mixPlan( const BodyPlanS &a, const BodyPlanS &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    auto      f = [t]( float x, float y ) { return x + ( y - x ) * t; };
    auto      v = [t]( Vector3 x, Vector3 y ) { return Vector3Lerp( x, y, t ); };
    BodyPlanS p;
    p.m_pelvis = v( a.m_pelvis, b.m_pelvis );
    p.m_hipPitch = f( a.m_hipPitch, b.m_hipPitch );
    p.m_hipRoll = f( a.m_hipRoll, b.m_hipRoll );
    p.m_hipYaw = f( a.m_hipYaw, b.m_hipYaw );
    p.m_lean = f( a.m_lean, b.m_lean );
    p.m_side = f( a.m_side, b.m_side );
    p.m_twist = f( a.m_twist, b.m_twist );
    p.m_round = f( a.m_round, b.m_round );
    p.m_nod = f( a.m_nod, b.m_nod );
    p.m_look = f( a.m_look, b.m_look );
    p.m_tilt = f( a.m_tilt, b.m_tilt );
    for ( int s = 0; s < 2; ++s )
    {
        p.m_shrug[s] = f( a.m_shrug[s], b.m_shrug[s] );
        p.m_hand[s] = v( a.m_hand[s], b.m_hand[s] );
        p.m_handAt[s] = v( a.m_handAt[s], b.m_handAt[s] );
        p.m_handFix[s] = f( a.m_handFix[s], b.m_handFix[s] );
        p.m_elbow[s] = v( a.m_elbow[s], b.m_elbow[s] );
        p.m_palm[s] = v( a.m_palm[s], b.m_palm[s] );
        p.m_foot[s] = v( a.m_foot[s], b.m_foot[s] );
        p.m_knee[s] = v( a.m_knee[s], b.m_knee[s] );
        p.m_flat[s] = f( a.m_flat[s], b.m_flat[s] );
        p.m_toes[s] = f( a.m_toes[s], b.m_toes[s] );
        p.m_toesOut[s] = f( a.m_toesOut[s], b.m_toesOut[s] );
        p.m_toesTo[s] = v( a.m_toesTo[s], b.m_toesTo[s] );
        p.m_soleTo[s] = v( a.m_soleTo[s], b.m_soleTo[s] );
        p.m_footFix[s] = f( a.m_footFix[s], b.m_footFix[s] );
    }
    return p;
}

BodyPlanS standingPlan()
{
    BodyPlanS p;
    p.m_pelvis = { 0.0f, 0.935f, -0.04f };
    p.m_lean = 0.03f;
    p.m_nod = 0.05f;
    for ( int s = 0; s < 2; ++s )
    {
        p.m_hand[s] = { 0.07f, -0.46f, 0.05f };
        p.m_elbow[s] = { 0.35f, 0.0f, -1.0f };
        p.m_palm[s] = { -1.0f, 0.0f, 0.0f };
        p.m_foot[s] = { 0.12f, 0.086f, -0.07f };
        p.m_toesOut[s] = 0.12f;
    }
    return p;
}

BodyPlanS benchPlan( float feetY, float feetX )
{
    BodyPlanS p = standingPlan();
    // The pelvis bone a hand over the seat, a little back on it; the upper body upright with a slight lean.
    p.m_pelvis = { 0.0f, 0.56f, -0.04f };
    p.m_lean = 0.10f;
    p.m_nod = 0.06f;
    for ( int s = 0; s < 2; ++s )
    {
        // The feet below the knees (the wider apart, the more the knees go out over them), the hands on the knees.
        p.m_foot[s] = { feetX, feetY, 0.42f };
        p.m_knee[s] = { 0.15f + 0.6f * ( feetX - 0.15f ), 0.5f, 1.0f };
        p.m_handAt[s] = { 0.16f + 0.5f * ( feetX - 0.15f ), 0.60f, 0.36f };
        p.m_handFix[s] = 1.0f;
        p.m_elbow[s] = { 0.6f, -0.2f, -0.6f };
        p.m_palm[s] = { 0.0f, -1.0f, 0.0f };
        p.m_toesOut[s] = 0.15f;
    }
    return p;
}

const BodyRigS &bodyRig( const SkinModel &m )
{
    static std::map<const SkinModel *, BodyRigS> rigs;
    auto                                         it = rigs.find( &m );
    if ( it != rigs.end() ) return it->second;
    BodyRigS                &r = rigs[&m];
    std::vector<std::string> names;
    std::vector<int>         parents;
    std::vector<Transform>   bind;
    for ( int b = 0; b < m.bones(); ++b )
    {
        names.push_back( m.boneName( b ) );
        parents.push_back( m.parent( b ) );
        bind.push_back( m.bindPose( b ) );
    }
    r.m_rig = Motion::rigOf( names, parents, bind );
    const int tpose = m.clip( "A_TPose" );
    if ( tpose >= 0 )
        m.sample( tpose, 0.0f, r.m_rest );
    else
        r.m_rest = bind;
    r.m_ok = r.m_rig.m_ok && static_cast<int>( r.m_rest.size() ) == m.bones();
    return r;
}

void poseBody( const SkinModel &m, const BodyPlanS &p, std::vector<Transform> &P, bool whole )
{
    const BodyRigS &br = bodyRig( m );
    if ( !br.m_ok || static_cast<int>( P.size() ) != m.bones() ) return;
    const Motion::RigS           &g = br.m_rig;
    const std::vector<Transform> &R = br.m_rest;

    // The hips: placed and tipped; everything on them follows, and is then set bone by bone from the trunk out.
    const Quaternion hips =
        QuaternionMultiply( qy( p.m_hipYaw ), QuaternionMultiply( qz( -p.m_hipRoll ), qx( p.m_hipPitch ) ) );
    if ( whole )
    {
        if ( g.m_root >= 0 ) orient( m, P, g.m_root, R[g.m_root].rotation );
        m.shift( P, g.m_pelvis, p.m_pelvis - P[g.m_pelvis].translation );
        orient( m, P, g.m_pelvis, QuaternionMultiply( hips, R[g.m_pelvis].rotation ) );
    }

    // The upper body: its whole turn on the lowest spine bone, the rounding on the upper back.
    const Quaternion torso =
        QuaternionMultiply( qz( -p.m_side ), QuaternionMultiply( qx( p.m_lean ), qy( p.m_twist ) ) );
    const Vector3 lat = Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, torso );
    const Vector3 up = Vector3RotateByQuaternion( { 0.0f, 1.0f, 0.0f }, torso );
    const Vector3 front = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, torso );
    for ( int i = 0; i < 3; ++i )
    {
        const int b = g.m_spine[i];
        if ( b < 0 ) continue;
        const float      round = i == 0 ? 0.0f : p.m_round * ( i == 1 ? 0.45f : 1.0f );
        const Quaternion q = QuaternionMultiply( QuaternionFromAxisAngle( lat, round ), torso );
        orient( m, P, b, QuaternionMultiply( q, R[b].rotation ) );
    }
    const Quaternion chest = QuaternionMultiply( QuaternionFromAxisAngle( lat, p.m_round * 1.45f ), torso );
    // The head against the upper body: nodded, turned, tilted (the neck takes a third, the head the rest).
    {
        const Quaternion own =
            QuaternionMultiply( QuaternionMultiply( qy( p.m_look ), qx( p.m_nod ) ), qz( -p.m_tilt ) );
        const Quaternion head = QuaternionMultiply( chest, own );
        const Quaternion neck = QuaternionMultiply( chest, QuaternionSlerp( QuaternionIdentity(), own, 0.35f ) );
        if ( g.m_neck >= 0 ) orient( m, P, g.m_neck, QuaternionMultiply( neck, R[g.m_neck].rotation ) );
        if ( g.m_head >= 0 ) orient( m, P, g.m_head, QuaternionMultiply( head, R[g.m_head].rotation ) );
    }

    // The arms: the shoulders raised, the arm set to the T-pose's on the chest, the hand reached by IK with the elbow
    // where asked, the wrist turning the palm.
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        const int   cl = g.m_clavicle[s], ua = g.m_upper[s], la = g.m_lower[s], hd = g.m_hand[s];
        if ( ua < 0 || la < 0 || hd < 0 ) continue;
        if ( cl >= 0 )
        {
            const Quaternion shrug = QuaternionFromAxisAngle( front, -side * p.m_shrug[s] );
            orient( m, P, cl, QuaternionMultiply( QuaternionMultiply( shrug, chest ), R[cl].rotation ) );
        }
        orient( m, P, ua, QuaternionMultiply( chest, R[ua].rotation ) );
        orient( m, P, la, QuaternionMultiply( chest, R[la].rotation ) );
        auto          dirOf = [&]( Vector3 v ) { return lat * ( side * v.x ) + up * v.y + front * v.z; };
        const Vector3 shoulder = P[ua].translation;
        const Vector3 fixed = { side * p.m_handAt[s].x, p.m_handAt[s].y, p.m_handAt[s].z };
        const Vector3 target =
            Vector3Lerp( shoulder + dirOf( p.m_hand[s] ), fixed, clip( p.m_handFix[s], 0.0f, 1.0f ) );
        m.reach( P, ua, la, hd, target, dirOf( p.m_elbow[s] ) );
        // The wrist: the fingers on along the forearm, the palm turned as asked (the T-pose's palms face down, its
        // fingers point out to the side).
        const Vector3 arm = Vector3Normalize( P[hd].translation - P[la].translation );
        Vector3 palm = Vector3Length( p.m_palm[s] ) > 1e-3f ? dirOf( p.m_palm[s] ) : dirOf( { 0.0f, -1.0f, 0.0f } );
        if ( std::fabs( Vector3DotProduct( Vector3Normalize( palm ), arm ) ) > 0.97f )
            palm = dirOf( { 0.0f, 0.0f, -1.0f } );
        const Quaternion wrist = turnOnto( { side, 0.0f, 0.0f }, { 0.0f, -1.0f, 0.0f }, arm, palm );
        orient( m, P, hd, QuaternionMultiply( wrist, R[hd].rotation ) );
    }

    if ( !whole ) return;
    // The legs: the thighs set to the hips', the ankles reached by IK with the knees where asked, the feet flat on the
    // floor or carried by the shin, as a ski boot carries the foot.
    for ( int s = 0; s < 2; ++s )
    {
        const float side = s == 0 ? 1.0f : -1.0f;
        const int   th = g.m_thigh[s], ca = g.m_calf[s], ft = g.m_foot[s];
        if ( th < 0 || ca < 0 || ft < 0 ) continue;
        orient( m, P, th, QuaternionMultiply( hips, R[th].rotation ) );
        orient( m, P, ca, QuaternionMultiply( hips, R[ca].rotation ) );
        const Vector3 ankle = { side * p.m_foot[s].x, p.m_foot[s].y, p.m_foot[s].z };
        const Vector3 knee = { side * p.m_knee[s].x, p.m_knee[s].y, p.m_knee[s].z };
        m.reach( P, th, ca, ft, ankle, knee );
        // Flat: toes forward, turned out and raised. Carried: the sole square to the shin, the toes the way the knee
        // points (a ski boot round the foot).
        const Vector3 shin = Vector3Normalize( P[ft].translation - P[ca].translation );
        Vector3       toes = knee - shin * Vector3DotProduct( knee, shin );
        if ( Vector3Length( toes ) < 1e-3f ) toes = Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, hips );
        const Quaternion carried = turnOnto( { 0.0f, -1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, shin, toes );
        const Quaternion base = QuaternionSlerp( carried, QuaternionIdentity(), clip( p.m_flat[s], 0.0f, 1.0f ) );
        const Quaternion own = QuaternionMultiply( qy( side * p.m_toesOut[s] ), qx( -p.m_toes[s] ) );
        Quaternion       foot = QuaternionMultiply( base, own );
        // ... or exactly as asked (the toes and the sole: a ski lying on the snow, standing across a slope).
        if ( p.m_footFix[s] > 0.001f )
        {
            const Vector3    to = { side * p.m_toesTo[s].x, p.m_toesTo[s].y, p.m_toesTo[s].z };
            const Vector3    sole = { side * p.m_soleTo[s].x, p.m_soleTo[s].y, p.m_soleTo[s].z };
            const Quaternion fixed = turnOnto( { 0.0f, 0.0f, 1.0f }, { 0.0f, -1.0f, 0.0f }, to, sole );
            foot = QuaternionSlerp( foot, fixed, clip( p.m_footFix[s], 0.0f, 1.0f ) );
        }
        orient( m, P, ft, QuaternionMultiply( foot, R[ft].rotation ) );
    }
}

void turnPose( std::vector<Transform> &P, Quaternion q, Vector3 pivot )
{
    for ( Transform &t : P )
    {
        t.translation = pivot + Vector3RotateByQuaternion( t.translation - pivot, q );
        t.rotation = QuaternionMultiply( q, t.rotation );
    }
}

Matrix carryOn( const Matrix &thing, const Transform &from, const Transform &to )
{
    const Matrix undo =
        MatrixMultiply( MatrixTranslate( -from.translation.x, -from.translation.y, -from.translation.z ),
                        QuaternionToMatrix( QuaternionInvert( from.rotation ) ) );
    return MatrixMultiply( MatrixMultiply( thing, undo ), SkinModel::matrix( to ) );
}

Vector3 carryOn( Vector3 p, const Transform &from, const Transform &to )
{
    const Vector3 local = Vector3RotateByQuaternion( p - from.translation, QuaternionInvert( from.rotation ) );
    return to.translation + Vector3RotateByQuaternion( local, to.rotation );
}

}   // namespace coldgold
