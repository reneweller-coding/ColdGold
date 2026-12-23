/**
 * @file FreestyleBody.cpp
 * @brief The freestyle skier's body.
 * @author Rene Weller
 */
#include "FreestyleBody.h"

#include "BootLeg.h"
#include "Gear.h"

#include "MeshBuilder.h"

namespace coldgold
{

namespace
{

/**
 * @brief A direction mixed with another, kept a unit vector.
 * @param[in] a  at t = 0
 * @param[in] b  at t = 1
 * @param[in] t  0 .. 1
 * @return the direction
 */
Vector3 mixDir( Vector3 a, Vector3 b, float t )
{
    const Vector3 v = Vector3Lerp( a, b, t );
    return Vector3Length( v ) < 1e-4f ? b : Vector3Normalize( v );
}

/**
 * @brief A matrix from three axes and a place.
 * @param[in] x  the first axis
 * @param[in] y  the second
 * @param[in] z  the third
 * @param[in] p  the place
 * @return the matrix
 */
Matrix frame( Vector3 x, Vector3 y, Vector3 z, Vector3 p )
{
    Matrix m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m4 = y.x, m.m5 = y.y, m.m6 = y.z;
    m.m8 = z.x, m.m9 = z.y, m.m10 = z.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

/**
 * @brief A twin-tip freestyle ski, 1.72 m: the binding a little behind the middle, the tip and the tail bent up.
 * @return the mesh (white on top: the draw tints it)
 */
Mesh buildTwinTip()
{
    MeshBuilder mb;
    const float w = 0.054f, t = 0.011f;
    const Color top = WHITE, side = scaleColor( WHITE, 0.55f ), sole = { 30, 30, 34, 255 };
    const float z[] = { -0.82f, -0.78f, -0.72f, -0.62f, 0.62f, 0.74f, 0.82f, 0.88f, 0.92f };
    const float y[] = { 0.075f, 0.045f, 0.018f, 0.0f, 0.0f, 0.014f, 0.040f, 0.075f, 0.105f };
    const int   n = static_cast<int>( sizeof( z ) / sizeof( z[0] ) );
    for ( int i = 0; i + 1 < n; ++i )
    {
        const Vector3 a = { 0, y[i], z[i] }, b = { 0, y[i + 1], z[i + 1] };
        const Vector3 lx = { w, 0, 0 }, up = { 0, t, 0 };
        // Each face counter-clockwise seen from outside (the top up, the sole down).
        mb.quad( b - lx + up, b + lx + up, a + lx + up, a - lx + up, top );
        mb.quad( a + lx - up, b + lx - up, b - lx - up, a - lx - up, sole );
        mb.quad( a + lx + up, b + lx + up, b + lx - up, a + lx - up, side );
        mb.quad( b - lx - up, b - lx + up, a - lx + up, a - lx - up, side );
    }
    // The two ends closed (the tail out to -z, the tip out to +z): open, the inside of the top and the sole showed.
    {
        const Vector3 lx = { w, 0, 0 }, up = { 0, t, 0 };
        const Vector3 a = { 0, y[0], z[0] }, b = { 0, y[n - 1], z[n - 1] };
        mb.quad( a - lx + up, a + lx + up, a + lx - up, a - lx - up, side );
        mb.quad( b + lx + up, b - lx + up, b - lx - up, b + lx - up, side );
    }
    // A dark stripe along the top, the binding on its plate.
    mb.quad( { -0.011f, t + 0.001f, 0.60f }, { 0.011f, t + 0.001f, 0.60f }, { 0.011f, t + 0.001f, -0.60f },
             { -0.011f, t + 0.001f, -0.60f }, { 26, 26, 30, 255 } );
    addBinding( mb, { 0.0f, t, -0.02f }, 0.17f, 0.044f, BindingE::ALPINE, { 236, 236, 240, 255 } );
    return mb.build();
}

}   // namespace

SkierPoseS mixPose( const SkierPoseS &a, const SkierPoseS &b, float t )
{
    t = clampf( t, 0.0f, 1.0f );
    SkierPoseS p;
    p.m_pelvis = Vector3Lerp( a.m_pelvis, b.m_pelvis, t );
    p.m_lean = lerpf( a.m_lean, b.m_lean, t );
    p.m_side = lerpf( a.m_side, b.m_side, t );
    p.m_twist = lerpf( a.m_twist, b.m_twist, t );
    p.m_nod = lerpf( a.m_nod, b.m_nod, t );
    p.m_fist = lerpf( a.m_fist, b.m_fist, t );
    for ( int s = 0; s < 2; ++s )
    {
        p.m_foot[s] = Vector3Lerp( a.m_foot[s], b.m_foot[s], t );
        p.m_skiFwd[s] = mixDir( a.m_skiFwd[s], b.m_skiFwd[s], t );
        p.m_skiUp[s] = mixDir( a.m_skiUp[s], b.m_skiUp[s], t );
        p.m_knee[s] = mixDir( a.m_knee[s], b.m_knee[s], t );
        p.m_hand[s] = Vector3Lerp( a.m_hand[s], b.m_hand[s], t );
        p.m_elbow[s] = mixDir( a.m_elbow[s], b.m_elbow[s], t );
        p.m_pole[s] = Vector3Lerp( a.m_pole[s], b.m_pole[s], t );
    }
    return p;
}

SkierPoseS skiingPose( float flex )
{
    // The hips sink and go back as the knees bend; the chest comes forward over the boots, the head stays up and
    // looks ahead; the hands in front, a little wider than the hips, the poles' tips trailing back.
    flex = clampf( flex, 0.0f, 1.0f );
    SkierPoseS p;
    p.m_pelvis = { 0.0f, lerpf( 0.90f, 0.56f, flex ), lerpf( -0.05f, -0.24f, flex ) };
    p.m_lean = lerpf( 0.16f, 0.80f, flex );
    p.m_nod = -p.m_lean * 0.55f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sg = s == 0 ? 1.0f : -1.0f;
        p.m_foot[s] = { sg * 0.10f, 0.095f, 0.0f };
        p.m_knee[s] = { sg * 0.12f, 0.0f, 1.0f };
        p.m_hand[s] = { sg * lerpf( 0.30f, 0.33f, flex ), p.m_pelvis.y + lerpf( 0.16f, 0.30f, flex ), lerpf( 0.28f, 0.40f, flex ) };
        p.m_elbow[s] = { sg * 0.7f, -0.4f, -0.5f };
        p.m_pole[s] = { sg * 0.45f, 0.05f, -0.50f };
    }
    return p;
}

void SkierBody::load()
{
    if ( m_ready ) return;
    m_skiMesh = buildTwinTip();
    m_poleMesh = gearPole( 1.20f, 0.042f, { 70, 74, 84, 255 } );   // (Gear.h: the grip, its strap, the basket)
    m_goggles = gearGoggles();
    m_ready = true;
}

void SkierBody::unload()
{
    if ( !m_ready ) return;
    UnloadMesh( m_skiMesh );
    UnloadMesh( m_poleMesh );
    UnloadMesh( m_goggles );
    m_ready = false;
}

void SkierBody::update( const Figure &figure, int body, const SkierPoseS &p, const MotionCueS *cue )
{
    if ( !figure.ready() || !m_ready ) return;
    m_body = std::clamp( body, 0, 1 );
    const SkinModel &m = figure.body( m_body );
    BonesS          &b = m_rig[m_body];
    if ( !b.m_found )
    {
        b.m_pelvis = m.bone( "pelvis" );
        b.m_spine = m.bone( "spine_01" );
        b.m_spine2 = m.bone( "spine_02" );
        b.m_neck = m.bone( "neck_01" );
        b.m_head = m.head();
        const char *sfx[2] = { "_l", "_r" };
        for ( int s = 0; s < 2; ++s )
        {
            const std::string x = sfx[s];
            b.m_thigh[s] = m.bone( "thigh" + x );
            b.m_calf[s] = m.bone( "calf" + x );
            b.m_foot[s] = m.bone( "foot" + x );
            b.m_ball[s] = m.bone( "ball" + x );
            b.m_upper[s] = m.bone( "upperarm" + x );
            b.m_lower[s] = m.bone( "lowerarm" + x );
            b.m_hand[s] = m.bone( "hand" + x );
            const char *fingers[4] = { "index", "middle", "ring", "pinky" };
            for ( int f = 0; f < 4; ++f )
                for ( int k = 0; k < 3; ++k )
                    b.m_finger[s][f][k] = m.bone( std::string( fingers[f] ) + "_0" + std::to_string( k + 1 ) + x );
            for ( int k = 0; k < 3; ++k ) b.m_thumb[s][k] = m.bone( "thumb_0" + std::to_string( k + 1 ) + x );
        }
        b.m_found = true;
    }
    if ( b.m_pelvis < 0 || b.m_spine < 0 || b.m_neck < 0 ) return;
    // The base: the symmetric T-pose (the idle clip stands crooked), then everything set by hand.
    const int tpose = figure.clip( m_body, "A_TPose" );
    m.sample( tpose >= 0 ? tpose : figure.idleClip( m_body ), 0.0f, m_posed );
    std::vector<Transform> &P = m_posed;
    m.shift( P, b.m_pelvis, p.m_pelvis - P[b.m_pelvis].translation );

    // The spine in two parts, the lower one leaning more: a tuck rounds the back instead of folding at one joint.
    // Then the shoulders turn about it (the twist; the quiet upper body over the turning legs).
    const float lower = b.m_spine2 >= 0 ? 0.6f : 1.0f;
    {
        const float   l = p.m_lean * lower;
        const Vector3 now = Vector3Normalize( P[b.m_neck].translation - P[b.m_spine].translation );
        const Vector3 want = Vector3Normalize( { std::sin( p.m_side ), std::cos( l ) * std::cos( p.m_side ), std::sin( l ) * std::cos( p.m_side ) } );
        m.turn( P, b.m_spine, QuaternionFromVector3ToVector3( now, want ), P[b.m_spine].translation );
    }
    const int upperSpine = b.m_spine2 >= 0 ? b.m_spine2 : b.m_spine;
    if ( b.m_spine2 >= 0 )
        m.turn( P, b.m_spine2, QuaternionFromAxisAngle( { 1, 0, 0 }, p.m_lean * ( 1.0f - lower ) ), P[b.m_spine2].translation );
    {
        const Vector3 axis = Vector3Normalize( P[b.m_neck].translation - P[upperSpine].translation );
        m.turn( P, upperSpine, QuaternionFromAxisAngle( axis, p.m_twist ), P[upperSpine].translation );
    }
    // The head nods about the line of the shoulders.
    if ( b.m_upper[0] >= 0 && b.m_upper[1] >= 0 )
    {
        const Vector3 lateral = Vector3Normalize( P[b.m_upper[0]].translation - P[b.m_upper[1]].translation );
        m.turn( P, b.m_neck, QuaternionFromAxisAngle( lateral, p.m_nod ), P[b.m_neck].translation );
    }

    // The legs reach the ankles; each foot set flat on its ski, the ski under it.
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_thigh[s] < 0 || b.m_calf[s] < 0 || b.m_foot[s] < 0 ) continue;
        const Vector3 u = Vector3Normalize( p.m_skiUp[s] );
        Vector3       f = p.m_skiFwd[s] - u * Vector3DotProduct( p.m_skiFwd[s], u );
        f = Vector3Length( f ) < 1e-4f ? Vector3{ 0, 0, 1 } : Vector3Normalize( f );
        // The knee where the boot holds the shin: over its ski.
        reachInBoot( m, P, b.m_thigh[s], b.m_calf[s], b.m_foot[s], p.m_foot[s], Vector3CrossProduct( u, f ), f );
        if ( b.m_ball[s] >= 0 )
        {
            const Vector3 along = Vector3Normalize( f * 0.896f - u * 0.445f );
            const Vector3 now = Vector3Normalize( P[b.m_ball[s]].translation - P[b.m_foot[s]].translation );
            m.turn( P, b.m_foot[s], QuaternionFromVector3ToVector3( now, along ), P[b.m_foot[s]].translation );
        }
        const Vector3 ankle = P[b.m_foot[s]].translation;
        m_ski[s] = frame( Vector3CrossProduct( u, f ), u, f, ankle - u * 0.095f + f * 0.02f );
    }

    // The arms reach the hands; the fingers close round the grips (each finger curled at its three joints about the
    // line of the knuckles, as the bob crew's round their bars); the poles from the fists towards their tips.
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_upper[s] < 0 || b.m_lower[s] < 0 || b.m_hand[s] < 0 ) continue;
        m.reach( P, b.m_upper[s], b.m_lower[s], b.m_hand[s], p.m_hand[s], p.m_elbow[s] );
        const int index = b.m_finger[s][0][0], middle = b.m_finger[s][1][0], pinky = b.m_finger[s][3][0];
        Vector3   grip = P[b.m_hand[s]].translation;
        if ( p.m_fist > 0.01f && index >= 0 && middle >= 0 && pinky >= 0 )
        {
            const Vector3 across = Vector3Normalize( P[index].translation - P[pinky].translation );
            const float   sign = s == 0 ? -1.0f : 1.0f;
            const float   bend[3] = { 1.15f, 1.35f, 0.9f };
            for ( int f = 0; f < 4; ++f )
                for ( int k = 0; k < 3; ++k )
                {
                    const int j = b.m_finger[s][f][k];
                    if ( j >= 0 ) m.turn( P, j, QuaternionFromAxisAngle( across, sign * bend[k] * p.m_fist ), P[j].translation );
                }
            for ( int k = 1; k < 3; ++k )
            {
                const int j = b.m_thumb[s][k];
                if ( j >= 0 ) m.turn( P, j, QuaternionFromAxisAngle( across, sign * 0.5f * p.m_fist ), P[j].translation );
            }
            // The grip in the fist, a little short of the knuckles, not at the wrist.
            grip = Vector3Lerp( grip, P[middle].translation, 0.8f * p.m_fist );
        }
        Vector3       dir = p.m_pole[s] - grip;
        dir = Vector3Length( dir ) < 1e-3f ? Vector3{ 0, -1, 0 } : Vector3Normalize( dir );
        const Vector3 y = dir * -1.0f;
        Vector3       x = Vector3CrossProduct( y, { 0.0f, 0.0f, 1.0f } );
        x = Vector3Length( x ) < 1e-3f ? Vector3{ 1, 0, 0 } : Vector3Normalize( x );
        m_poleAt[s] = frame( x, y, Vector3CrossProduct( x, y ), grip );
        m_handAt[s] = grip;
        m_tipAt[s] = grip + dir * 1.17f;
    }

    // Seated on the kiss and cry's bench (KissCry.h): the whole body sat down, the skis flat on the floor before the
    // bench under the boots, the poles carried with the hands.
    if ( m_seated )
    {
        m_stance = P;
        poseBody( m, benchPlan( 0.095f, 0.15f ), P );
        for ( int s = 0; s < 2; ++s )
        {
            if ( b.m_foot[s] < 0 || b.m_hand[s] < 0 ) continue;
            const Vector3 ankle = P[b.m_foot[s]].translation;
            m_ski[s] = frame( { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { ankle.x, 0.0f, ankle.z + 0.02f } );
            m_poleAt[s] = carryOn( m_poleAt[s], m_stance[b.m_hand[s]], P[b.m_hand[s]] );
            m_handAt[s] = carryOn( m_handAt[s], m_stance[b.m_hand[s]], P[b.m_hand[s]] );
            m_tipAt[s] = carryOn( m_tipAt[s], m_stance[b.m_hand[s]], P[b.m_hand[s]] );
        }
    }

    // A real fall (Tumble.h) over the pose, on the skier's own slide: the skis (one may come off) and the poles
    // carried onto it.
    m_tumbling = cue && m_fallT >= 0.0f && m_fall.on() && !m_seated;
    if ( m_tumbling )
    {
        m_fall.at( m_fallT );
        m_fall.pose( m, P );
        for ( int s = 0; s < 2; ++s )
        {
            m_ski[s] = m_fall.ski( s, m_fall.carry( m_ski[s], b.m_foot[s] ) );
            m_poleAt[s] = m_fall.carry( m_poleAt[s], b.m_hand[s] );
            m_handAt[s] = m_fall.carry( m_handAt[s], b.m_hand[s] );
            m_tipAt[s] = m_fall.carry( m_tipAt[s], b.m_hand[s] );
        }
        m_fallAt = m_fall.frameAt( { cue->m_world.m12, cue->m_world.m13, cue->m_world.m14 } );
    }
    // The feelings after the run (Cheer.h) over the standing (or seated) skier: the skis with the feet (a hop lifts
    // them), the poles with the hands.
    const bool cheering = !m_tumbling && m_cheerT >= 0.0f && m_cheer.on();
    if ( cheering )
    {
        m_cheer.pose( m, m_cheerT, P );
        for ( int s = 0; s < 2; ++s )
        {
            if ( b.m_foot[s] >= 0 ) m_ski[s] = m_cheer.carry( m_ski[s], b.m_foot[s] );
            if ( b.m_hand[s] < 0 ) continue;
            m_poleAt[s] = m_cheer.carry( m_poleAt[s], b.m_hand[s] );
            const Matrix h = m_cheer.carry( MatrixTranslate( m_handAt[s].x, m_handAt[s].y, m_handAt[s].z ), b.m_hand[s] );
            const Matrix t = m_cheer.carry( MatrixTranslate( m_tipAt[s].x, m_tipAt[s].y, m_tipAt[s].z ), b.m_hand[s] );
            m_handAt[s] = { h.m12, h.m13, h.m14 };
            m_tipAt[s] = { t.m12, t.m13, t.m14 };
        }
    }

    // The motion layer; the skis, the poles and the hands go with their bones (the helmet and the centre of mass follow
    // the pose it leaves).
    if ( cue )
    {
        MotionCueS c = *cue;
        if ( m_tumbling ) m_fall.cue( c, m_fallAt );
        if ( cheering )
        {
            m_cheer.cue( c );
            c.m_hands[0] = c.m_hands[1] = 0.0f;
        }
        m_motion.apply( m, P, c );
        if ( m_motion.active() )
            for ( int s = 0; s < 2; ++s )
            {
                m_ski[s] = m_motion.carry( m_ski[s], b.m_foot[s] );
                m_poleAt[s] = m_motion.shift( m_poleAt[s], b.m_hand[s] );
                m_handAt[s] = m_motion.carry( m_handAt[s], b.m_hand[s] );
                m_tipAt[s] = m_motion.carry( m_tipAt[s], b.m_hand[s] );
            }
    }

    if ( cheering )
        for ( int s = 0; s < 2; ++s )
            if ( b.m_hand[s] >= 0 )
                m_poleAt[s] = polePastHead( m_poleAt[s], -1.0f, P[b.m_head].translation + Vector3{ 0.0f, 0.10f, 0.0f }, s == 0 );

    // Helmet and goggles ride on the head.
    {
        const int        head = b.m_head;
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( up, fwd );
        const Vector3    centre = P[head].translation + up * 0.10f + fwd * 0.01f;
        m_helmetAt = frame( left, up, fwd, centre );   // (the shell turns with the head)
        m_gogglesAt = frame( left, up, fwd, centre + fwd * 0.115f - up * 0.02f );
    }

    // The centre of mass: the hips and the trunk carry most, the legs with boots and skis a good share.
    Vector3 feet = { 0, 0, 0 }, hands = { 0, 0, 0 };
    for ( int s = 0; s < 2; ++s )
    {
        if ( b.m_foot[s] >= 0 ) feet = feet + P[b.m_foot[s]].translation * 0.5f;
        if ( b.m_hand[s] >= 0 ) hands = hands + P[b.m_hand[s]].translation * 0.5f;
    }
    const Vector3 knees = b.m_calf[0] >= 0 && b.m_calf[1] >= 0 ? ( P[b.m_calf[0]].translation + P[b.m_calf[1]].translation ) * 0.5f : feet;
    m_com = P[b.m_pelvis].translation * 0.38f + P[b.m_neck].translation * 0.22f + P[b.m_head].translation * 0.06f + hands * 0.08f +
            knees * 0.14f + feet * 0.12f;
    m.skin( P, m_bones );
}

void SkierBody::draw( Renderer &r, const Figure &figure, const Matrix &at, const OutfitS &outfit, bool poles ) const
{
    if ( !figure.ready() || !m_ready || m_bones.empty() ) return;
    const Matrix &world = shown( at );   // a fall's own frame
    const SkinModel &m = figure.body( m_body );
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC, outfit.m_layout, outfit.m_accent );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        // Only the body; the eyes and brows are under the goggles.
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], m_bones.data(),
                       static_cast<int>( m_bones.size() ), world );
    }
    for ( int s = 0; s < 2; ++s ) r.draw( m_skiMesh, SurfaceE::PLAIN, MatrixMultiply( m_ski[s], world ), outfit.m_skis );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( m_helmetAt, world ), outfit.m_helmet );
    r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( gogglesOn( m_gogglesAt, 0.0f ), world ), { 230, 140, 40, 255 } );
    if ( poles )
        for ( int s = 0; s < 2; ++s )   // (the grip's top a hand above the fist)
            r.draw( m_poleMesh, SurfaceE::PLAIN, MatrixMultiply( MatrixTranslate( 0.0f, 0.05f, 0.0f ), MatrixMultiply( m_poleAt[s], world ) ), WHITE );
}

}   // namespace coldgold
