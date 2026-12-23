/**
 * @file MotionCheck.cpp
 * @brief The checks of the motion layer (part of `--sim --check --suite core`), on a small skeleton of its own (no
 *        model, no window): the springs settle without overshooting, 30, 60 and 90 frames a second give the same
 *        pose, a cut snaps, a planted ski stays on a slope and over a bump, and the layer switched off leaves the pose
 *        exactly as it was.
 * @author Rene Weller
 */
#include "BootLeg.h"
#include "MathUtil.h"
#include "Motion.h"
#include "SportRegistry.h"

#include <raymath.h>

#include <cmath>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief The test skeleton: Quaternius' bone names, a person of 1.75 m standing in the rest pose. */
struct BodyS
{
    std::vector<std::string> m_names;   ///< per bone
    std::vector<int>         m_parent;  ///< per bone
    std::vector<Transform>   m_bind;    ///< the rest pose
    Motion::RigS             m_rig;     ///< the layer's view of it
};

/**
 * @param[in] b  the body
 * @param[in] n  a bone's name
 * @return its index
 */
int boneOf( const BodyS &b, const char *n )
{
    for ( size_t i = 0; i < b.m_names.size(); ++i )
        if ( b.m_names[i] == n ) return static_cast<int>( i );
    return -1;
}

/** @return the test skeleton */
const BodyS &testBody()
{
    static BodyS b = []()
    {
        BodyS r;
        auto  add = [&]( const char *name, const char *parent, Vector3 at )
        {
            int p = -1;
            for ( size_t i = 0; i < r.m_names.size(); ++i )
                if ( parent && r.m_names[i] == parent ) p = static_cast<int>( i );
            r.m_names.push_back( name );
            r.m_parent.push_back( p );
            r.m_bind.push_back( { at, QuaternionIdentity(), { 1.0f, 1.0f, 1.0f } } );
        };
        add( "root", nullptr, { 0.0f, 0.0f, 0.0f } );
        add( "pelvis", "root", { 0.0f, 0.95f, 0.0f } );
        add( "spine_01", "pelvis", { 0.0f, 1.05f, 0.0f } );
        add( "spine_02", "spine_01", { 0.0f, 1.20f, 0.0f } );
        add( "spine_03", "spine_02", { 0.0f, 1.35f, 0.0f } );
        add( "neck_01", "spine_03", { 0.0f, 1.50f, 0.0f } );
        add( "Head", "neck_01", { 0.0f, 1.60f, 0.0f } );
        for ( int s = 0; s < 2; ++s )
        {
            const float       x = s == 0 ? 1.0f : -1.0f;
            const std::string f = s == 0 ? "_l" : "_r";
            add( ( "clavicle" + f ).c_str(), "spine_03", { 0.05f * x, 1.45f, 0.0f } );
            add( ( "upperarm" + f ).c_str(), ( "clavicle" + f ).c_str(), { 0.18f * x, 1.45f, 0.0f } );
            add( ( "lowerarm" + f ).c_str(), ( "upperarm" + f ).c_str(), { 0.18f * x, 1.17f, 0.0f } );
            add( ( "hand" + f ).c_str(), ( "lowerarm" + f ).c_str(), { 0.18f * x, 0.92f, 0.0f } );
            add( ( "index_01" + f ).c_str(), ( "hand" + f ).c_str(), { 0.18f * x, 0.84f, 0.02f } );
            add( ( "thigh" + f ).c_str(), "pelvis", { 0.10f * x, 0.92f, 0.0f } );
            add( ( "calf" + f ).c_str(), ( "thigh" + f ).c_str(), { 0.10f * x, 0.50f, 0.0f } );
            add( ( "foot" + f ).c_str(), ( "calf" + f ).c_str(), { 0.10f * x, 0.095f, 0.0f } );
            add( ( "ball" + f ).c_str(), ( "foot" + f ).c_str(), { 0.10f * x, 0.02f, 0.15f } );
        }
        r.m_rig = Motion::rigOf( r.m_names, r.m_parent, r.m_bind );
        static int identity = 0;
        r.m_rig.m_model = &identity;
        return r;
    }();
    return b;
}

/** @brief Turns a bone and all on it about its joint (the model's space). */
void turnBone( const BodyS &b, std::vector<Transform> &P, int bone, Quaternion q )
{
    const Vector3 pivot = P[bone].translation;
    for ( int i : b.m_rig.m_below[bone] )
    {
        P[i].translation = pivot + Vector3RotateByQuaternion( P[i].translation - pivot, q );
        P[i].rotation = QuaternionNormalize( QuaternionMultiply( q, P[i].rotation ) );
    }
}

/** @brief Bends a leg so that its ankle reaches a point, the knee forward. */
void plant( const BodyS &b, std::vector<Transform> &P, int s, Vector3 ankle )
{
    const int     th = b.m_rig.m_thigh[s], ca = b.m_rig.m_calf[s], ft = b.m_rig.m_foot[s];
    const Vector3 a = P[th].translation, to = ankle - a;
    const float   la = Vector3Distance( a, P[ca].translation );
    const float   lb = Vector3Distance( P[ca].translation, P[ft].translation );
    const float   d = clampf( Vector3Length( to ), 0.05f, la + lb - 1e-3f );
    const Vector3 u = Vector3Normalize( to );
    Vector3       side = Vector3{ 0.0f, 0.0f, 1.0f } - u * u.z;
    side = Vector3Normalize( side );
    const float   cosA = clampf( ( la * la + d * d - lb * lb ) / ( 2.0f * la * d ), -1.0f, 1.0f );
    const Vector3 knee = a + u * ( la * cosA ) + side * ( la * std::sqrt( 1.0f - cosA * cosA ) );
    const Vector3 thighNow = Vector3Normalize( P[ca].translation - a );
    turnBone( b, P, th, QuaternionFromVector3ToVector3( thighNow, Vector3Normalize( knee - a ) ) );
    const Vector3 goal = a + u * d;
    turnBone( b, P, ca,
              QuaternionFromVector3ToVector3( Vector3Normalize( P[ft].translation - P[ca].translation ),
                                              Vector3Normalize( goal - P[ca].translation ) ) );
}

/**
 * @brief A sport's posture on the test body.
 * @param[in] crouch  0 upright .. 1 deep (the hips down, the knees forward)
 * @param[in] lean    the spine tipped forward (rad)
 * @param[in] arms    the arms swung forward, the left one (rad; the right one back)
 * @param[in] stride  the left foot forward, the right one back (m)
 * @param[in] look    the head turned to the left (rad)
 * @return the pose (the model's space)
 */
std::vector<Transform> posture( float crouch, float lean, float arms, float stride, float look )
{
    const BodyS           &b = testBody();
    std::vector<Transform> P = b.m_bind;
    const int              pelvis = b.m_rig.m_pelvis;
    const Vector3          hip = { 0.0f, 0.95f - 0.30f * crouch, -0.06f * crouch };
    for ( int i : b.m_rig.m_below[pelvis] )
        P[i].translation = P[i].translation + ( hip - b.m_bind[pelvis].translation );
    turnBone( b, P, b.m_rig.m_spine[0], QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, lean ) );
    turnBone( b, P, b.m_rig.m_upper[0], QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -arms ) );
    turnBone( b, P, b.m_rig.m_upper[1], QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, arms ) );
    for ( int s = 0; s < 2; ++s )
        turnBone( b, P, b.m_rig.m_lower[s], QuaternionFromAxisAngle( { 1.0f, 0.0f, 0.0f }, -0.4f ) );
    turnBone( b, P, b.m_rig.m_head, QuaternionFromAxisAngle( { 0.0f, 1.0f, 0.0f }, look ) );
    plant( b, P, 0, { 0.11f, 0.095f, stride } );
    plant( b, P, 1, { -0.11f, 0.095f, -stride } );
    return P;
}

/** @return the largest distance between two poses' joints (m) */
float apart( const std::vector<Transform> &a, const std::vector<Transform> &b )
{
    float most = 0.0f;
    for ( size_t i = 0; i < a.size() && i < b.size(); ++i )
        most = std::max( most, Vector3Distance( a[i].translation, b[i].translation ) );
    return most;
}

/**
 * @brief A run of the test body: standing, then at 0.4 s a hard switch into a crouch with the arms forward; the
 *        frame running forward at 14 m/s and braking from 0.6 s, a stride swinging all along; sampled every 1/30 s.
 * @param[in] fps    frames a second
 * @param[in] hard   the switch is a jump (else the same blended over 0.15 s)
 * @return the left hand and the head, every 1/30 s
 */
std::vector<Vector3> runAt( int fps, bool hard )
{
    const BodyS         &b = testBody();
    Motion               motion;
    std::vector<Vector3> out;
    const int            frames = static_cast<int>( 1.2f * static_cast<float>( fps ) + 0.5f );
    const int            every = fps / 30;
    for ( int i = 0; i <= frames; ++i )
    {
        const float t = static_cast<float>( i ) / static_cast<float>( fps );
        const float k = hard ? ( t >= 0.4f - 1e-4f ? 1.0f : 0.0f ) : smooth01( ( t - 0.4f ) / 0.15f );
        std::vector<Transform> P =
            posture( 0.6f * k, 0.5f * k, 1.1f * k, 0.15f * std::sin( t * 5.0f ), 0.3f * std::sin( t * 2.0f ) );
        const float braking = std::max( 0.0f, t - 0.6f );
        const float z = 14.0f * t - 4.0f * braking * braking;
        MotionCueS  cue;
        cue.m_world = MatrixTranslate( 0.0f, 0.0f, z );
        cue.m_clock = t;
        motion.apply( b.m_rig, P, cue );
        if ( i % every == 0 )
        {
            out.push_back( P[b.m_rig.m_hand[0]].translation );
            const Transform &head = P[b.m_rig.m_head];
            out.push_back( head.translation + Vector3RotateByQuaternion( { 0.0f, 0.0f, 0.2f }, head.rotation ) );
        }
    }
    return out;
}

/**
 * @param[in] x  along the slope (m)
 * @return the test slope: 25 % down, a bump of 0.35 m across it at x = 6 m
 */
float testGround( const void *, float, float z )
{
    return -0.25f * z + 0.35f * std::exp( -( z - 6.0f ) * ( z - 6.0f ) / 1.2f );
}

/** @brief The knee over the ski (BootLeg.h): from standing into the deepest tuck it stays before the leg and over the
 *         ski, and moves without a jump. */
void checkKnee( VerdictS &v )
{
    const float   thigh = 0.43f, shin = 0.42f;
    const Vector3 hip = { 0.0f, 0.90f, 0.0f }, across = { 1.0f, 0.0f, 0.0f };
    Vector3       before{};
    float         jump = 0.0f, low = 1.0f;
    for ( int i = 0; i <= 200; ++i )
    {
        const float   k = static_cast<float>( i ) / 200.0f;
        const Vector3 ankle = Vector3Lerp( { 0.0f, 0.10f, 0.0f }, { 0.0f, 0.72f, 0.33f }, k );
        const Vector3 ahead = Vector3Normalize( Vector3Lerp( { 0.0f, 0.0f, 1.0f }, { 0.0f, -0.5f, 0.86f }, k ) );
        const Vector3 up = Vector3CrossProduct( ahead, across );
        const Vector3 side = bootKnee( hip, ankle, thigh, shin, across, ahead, 0.55f );
        low = std::min( low, Vector3DotProduct( side, ahead ) + Vector3DotProduct( side, up ) );
        if ( i > 0 ) jump = std::max( jump, Vector3Distance( side, before ) );
        before = side;
    }
    v.fail( low < 0.5f, "motion: a knee in a ski boot bends the wrong way (tuck)", low );
    v.fail( jump > 0.1f, "motion: a knee in a ski boot jumps to the other side", jump );
}

/** @brief The arms: an elbow the sport puts to the other side of a held hand goes round to it while the hand stays; and
 *         a timed action whose posture switches hard shows no jump, yet is there at once. */
void checkArms( VerdictS &v )
{
    const BodyS &b = testBody();
    const int    up = b.m_rig.m_upper[0], low = b.m_rig.m_lower[0], hand = b.m_rig.m_hand[0];
    // The elbow turned about the line from the shoulder to the hand, a half turn at 0.4 s.
    auto held = [&]( bool other )
    {
        std::vector<Transform> P = posture( 0.4f, 0.3f, 1.0f, 0.1f, 0.0f );
        const Vector3          line = Vector3Normalize( P[hand].translation - P[up].translation );
        turnBone( b, P, up, QuaternionFromAxisAngle( line, other ? 2.9f : 0.0f ) );
        return P;
    };
    Motion  motion;
    float   step = 0.0f, off = 0.0f, late = 0.0f;
    Vector3 before{};
    for ( int i = 0; i <= 90; ++i )
    {
        const std::vector<Transform> aim = held( i >= 24 );
        std::vector<Transform>       P = aim;
        MotionCueS                   cue;
        cue.m_clock = static_cast<float>( i ) / 60.0f;
        cue.m_hands[0] = 1.0f;
        cue.m_snap = i >= 22 && i < 30 ? 1.0f : 0.0f;   // (a push lets the change through)
        motion.apply( b.m_rig, P, cue );
        if ( i > 0 ) step = std::max( step, Vector3Distance( P[low].translation, before ) );
        before = P[low].translation;
        off = std::max( off, Vector3Distance( P[hand].translation, aim[hand].translation ) );
        late = Vector3Distance( P[low].translation, aim[low].translation );
    }
    v.fail( step > 0.035f, "motion: the elbow of a held hand flips (m a frame)", step );
    v.fail( off > 0.01f, "motion: a held hand leaves its place while the elbow turns (m)", off );
    v.fail( late > 0.03f, "motion: the elbow of a held hand does not arrive (m)", late );

    Motion quick;
    step = 0.0f;
    float soon = 1.0f;
    for ( int i = 0; i <= 60; ++i )
    {
        const std::vector<Transform> aim = posture( 0.3f, 0.3f, i >= 24 ? 1.3f : 0.2f, 0.1f, 0.0f );
        std::vector<Transform>       P = aim;
        MotionCueS                   cue;
        cue.m_clock = static_cast<float>( i ) / 60.0f;
        cue.m_snap = i >= 24 && i < 36 ? 1.0f : 0.0f;
        quick.apply( b.m_rig, P, cue );
        if ( i > 0 ) step = std::max( step, Vector3Distance( P[hand].translation, before ) );
        before = P[hand].translation;
        if ( i == 32 ) soon = Vector3Distance( P[hand].translation, aim[hand].translation );
    }
    v.fail( step > 0.25f, "motion: a timed action's posture jumps (m a frame)", step );
    v.fail( soon > 0.06f, "motion: a timed action shows late (m, after 0.13 s)", soon );
}

/** @brief The layer's checks. */
void checkLayer( VerdictS &v )
{
    const BodyS &b = testBody();
    v.fail( !b.m_rig.m_ok, "motion: the test body's bones are not found", 0.0f );
    if ( !b.m_rig.m_ok ) return;
    const int hand = b.m_rig.m_hand[0];

    // The springs settle: a hard switch is taken up (the first frame still near the old pose), eased out within a
    // third of a second, and never beyond the new pose.
    {
        Motion                       motion;
        const std::vector<Transform> a = posture( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f );
        const std::vector<Transform> c = posture( 0.6f, 0.5f, 1.1f, 0.0f, 0.0f );
        const Vector3                from = a[hand].translation, to = c[hand].translation;
        const Vector3                span = to - from;
        const float                  length = Vector3Length( span );
        float                        first = -1.0f, worst = 0.0f, late = 0.0f;
        for ( int i = 0; i <= 90; ++i )
        {
            std::vector<Transform> P = i < 30 ? a : c;
            MotionCueS             cue;
            cue.m_clock = static_cast<float>( i ) / 60.0f;
            motion.apply( b.m_rig, P, cue );
            if ( i < 30 ) continue;
            const float done = Vector3DotProduct( P[hand].translation - from, span ) / ( length * length );
            if ( i == 30 ) first = done;
            worst = std::max( worst, done - 1.0f );
            if ( i >= 30 + 24 ) late = std::max( late, Vector3Distance( P[hand].translation, to ) );
        }
        v.fail( first > 0.35f, "motion: a hard switch shows at once (share of the way in the first frame)", first );
        v.fail( worst > 0.03f, "motion: the spring overshoots the new pose (share)", worst );
        v.fail( late > 0.015f, "motion: the spring has not settled after 0.4 s (m)", late );
    }

    // 30, 60 and 90 frames a second: the same pose at the same moments.
    for ( int h = 0; h < 2; ++h )
    {
        const std::vector<Vector3> a = runAt( 30, h == 1 ), c = runAt( 60, h == 1 ), d = runAt( 90, h == 1 );
        float                      most = 0.0f;
        for ( size_t i = 0; i < a.size() && i < c.size() && i < d.size(); ++i )
        {
            most = std::max( most, std::max( Vector3Distance( a[i], c[i] ), Vector3Distance( a[i], d[i] ) ) );
        }
        v.fail( a.size() != c.size() || a.size() != d.size(), "motion: the frame-rate runs differ in length",
                static_cast<float>( a.size() ) );
        v.fail( most > ( h == 1 ? 0.06f : 0.02f ),
                h == 1 ? "motion: 30/60/90 fps differ after a hard switch (m)" : "motion: 30/60/90 fps differ (m)",
                most );
    }

    // Deterministic: the same run twice, the same numbers.
    {
        const std::vector<Vector3> a = runAt( 60, true ), c = runAt( 60, true );
        bool                       same = a.size() == c.size();
        for ( size_t i = 0; same && i < a.size(); ++i ) same = a[i].x == c[i].x && a[i].y == c[i].y && a[i].z == c[i].z;
        v.fail( !same, "motion: the same run gives other numbers", 0.0f );
    }

    // A cut snaps: whatever was still being eased, the pose is the sport's again.
    {
        Motion motion;
        for ( int i = 0; i < 40; ++i )
        {
            const float            k = i < 20 ? 0.0f : 1.0f;
            std::vector<Transform> P = posture( 0.8f * k, 0.6f * k, 1.2f * k, 0.0f, 0.0f );
            MotionCueS             cue;
            cue.m_clock = static_cast<float>( i ) / 60.0f;
            cue.m_world = MatrixTranslate( 0.0f, 0.0f, 12.0f * cue.m_clock * ( i < 25 ? 1.0f : 0.2f ) );
            motion.apply( b.m_rig, P, cue );
        }
        const std::vector<Transform> want = posture( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f );
        std::vector<Transform>       P = want;
        MotionCueS                   cue;
        cue.m_clock = 41.0f / 60.0f;
        cue.m_cut = true;
        motion.apply( b.m_rig, P, cue );
        v.fail( apart( P, want ) > 1e-4f, "motion: a cut does not snap to the pose (m)", apart( P, want ) );
        // ... and a clock that went back (a replay's start) as well.
        Motion again;
        for ( int i = 0; i < 20; ++i )
        {
            std::vector<Transform> Q = posture( i < 10 ? 0.0f : 0.8f, 0.0f, i < 10 ? 0.0f : 1.2f, 0.0f, 0.0f );
            MotionCueS             c2;
            c2.m_clock = 3.0f + static_cast<float>( i ) / 60.0f;
            again.apply( b.m_rig, Q, c2 );
        }
        std::vector<Transform> Q = want;
        MotionCueS             c2;
        c2.m_clock = 1.0f;
        again.apply( b.m_rig, Q, c2 );
        v.fail( apart( Q, want ) > 1e-4f, "motion: a replay's start does not snap to the pose (m)", apart( Q, want ) );
        // carry() is the identity when nothing moved.
        const Matrix  thing = MatrixMultiply( MatrixRotateY( 0.4f ), MatrixTranslate( 0.1f, 0.05f, 0.3f ) );
        const Matrix  moved = again.carry( thing, b.m_rig.m_foot[0] );
        const Vector3 p = Vector3Transform( { 0.2f, 0.1f, 1.0f }, thing );
        const Vector3 q = Vector3Transform( { 0.2f, 0.1f, 1.0f }, moved );
        v.fail( Vector3Distance( p, q ) > 1e-4f, "motion: carry() moves a thing on an unchanged bone (m)",
                Vector3Distance( p, q ) );
    }

    // The layer off (detail 0, as COLDGOLD_MOTION=0): the pose exactly as the sport made it.
    {
        Motion motion;
        bool   same = true;
        for ( int i = 0; i < 30; ++i )
        {
            const std::vector<Transform> want = posture( i < 15 ? 0.0f : 0.7f, 0.3f, i < 15 ? 0.0f : 1.0f, 0.1f, 0.2f );
            std::vector<Transform>       P = want;
            MotionCueS                   cue;
            cue.m_clock = static_cast<float>( i ) / 60.0f;
            cue.m_detail = 0;
            motion.apply( b.m_rig, P, cue );
            for ( size_t k = 0; k < P.size(); ++k )
            {
                const Transform &x = P[k], &y = want[k];
                same = same && x.translation.x == y.translation.x && x.translation.y == y.translation.y &&
                       x.translation.z == y.translation.z && x.rotation.x == y.rotation.x &&
                       x.rotation.y == y.rotation.y && x.rotation.z == y.rotation.z && x.rotation.w == y.rotation.w;
            }
            same = same && !motion.active();
        }
        v.fail( !same, "motion: the layer switched off changes the pose", 0.0f );
    }

    // A planted foot set down elsewhere from one frame to the next slides over; one that moves steadily (a foot standing
    // in the snow while the body passes it) stays exactly where the sport has it.
    {
        Motion motion;
        const int foot = b.m_rig.m_foot[0];
        float     step = 0.0f, late = 0.0f, lag = 0.0f;
        Vector3   before{};
        for ( int i = 0; i <= 90; ++i )
        {
            const float            t = static_cast<float>( i ) / 60.0f;
            const float            at = t < 0.5f ? 0.0f : t < 1.0f ? 0.11f : 0.11f - 1.0f * ( t - 1.0f ) * 0.5f;
            std::vector<Transform> P = posture( 0.4f, 0.4f, 0.3f, at, 0.0f );
            const Vector3          want = P[foot].translation;
            MotionCueS             cue;
            cue.m_clock = t;
            motion.apply( b.m_rig, P, cue );
            const Vector3 now = P[foot].translation;
            if ( i > 0 && t < 0.99f ) step = std::max( step, Vector3Distance( now, before ) );
            if ( t > 0.85f && t < 0.99f ) late = std::max( late, Vector3Distance( now, want ) );
            if ( t > 1.05f ) lag = std::max( lag, Vector3Distance( now, want ) );
            before = now;
        }
        v.fail( step > 0.06f, "motion: a planted foot jumps with the posture (m a frame)", step );
        v.fail( late > 0.005f, "motion: a planted foot does not arrive (m)", late );
        v.fail( lag > 0.005f, "motion: a steadily moving planted foot lags (m)", lag );
    }

    // Contact: the frame runs down a slope over a bump, level and only roughly at the snow's height (as a sport's
    // frame may be); the planted skis stay on the snow, under the binding and along the ski.
    {
        Motion motion;
        float  worst = 0.0f, worstTip = 0.0f, frameY = testGround( nullptr, 0.0f, 0.0f );
        for ( int i = 0; i <= 120; ++i )
        {
            const float t = static_cast<float>( i ) / 60.0f, z = 2.0f + 8.0f * t;
            // The frame's height eased after the ground's: over the bump it lags by several centimetres.
            frameY = lerpf( frameY, testGround( nullptr, 0.0f, z ), 0.4f );
            std::vector<Transform> P = posture( 0.4f, 0.3f, 0.3f, 0.35f, 0.0f );
            MotionCueS             cue;
            cue.m_clock = t;
            cue.m_world = MatrixTranslate( 0.0f, frameY, z );
            cue.m_ground = testGround;
            motion.apply( b.m_rig, P, cue );
            if ( i < 10 ) continue;
            for ( int s = 0; s < 2; ++s )
            {
                const int     foot = b.m_rig.m_foot[s];
                const Vector3 ankle = posture( 0.4f, 0.3f, 0.3f, 0.35f, 0.0f )[foot].translation;
                // The ski's sole under the binding and 0.5 m ahead of it, as the sport hung the ski on the foot.
                const Vector3 sole =
                    Vector3Transform( motion.carry( Vector3{ ankle.x, 0.0f, ankle.z }, foot ), cue.m_world );
                const Vector3 tip =
                    Vector3Transform( motion.carry( Vector3{ ankle.x, 0.0f, ankle.z + 0.5f }, foot ), cue.m_world );
                worst = std::max( worst, std::fabs( sole.y - testGround( nullptr, sole.x, sole.z ) ) );
                // (Along the ski only away from the bump: a stiff ski cannot follow its curve.)
                if ( std::fabs( tip.z - 6.0f ) > 2.5f )
                    worstTip = std::max( worstTip, std::fabs( tip.y - testGround( nullptr, tip.x, tip.z ) ) );
            }
        }
        v.fail( worst > 0.02f, "motion: a planted ski leaves the snow under the binding (m)", worst );
        v.fail( worstTip > 0.02f, "motion: a planted ski does not lie along the slope (m)", worstTip );
    }
}

}   // namespace

void checkMotion( VerdictS &v )
{
    checkKnee( v );
    checkArms( v );
    checkLayer( v );
}

}   // namespace coldgold
