/**
 * @file SkimoBody.cpp
 * @brief A ski mountaineer's body posed for each part of the race, and its kit.
 * @author Rene Weller
 */
#include "SkimoBody.h"

#include "BootLeg.h"
#include "MeshBuilder.h"
#include "Nations.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @brief The motion layer for the racers: steps, so the weight goes over the standing foot. */
const MotionTuneS SkimoMotion = []()
{
    MotionTuneS t;
    t.m_weight = 1.0f;
    t.m_give = 0.5f;
    return t;
}();

constexpr float PoleLength = 1.35f;   ///< a race pole (m)
constexpr float SkiTail = 0.72f;      ///< the ski behind the binding (m)
constexpr float SkiTip = 0.88f;       ///< ... in front of it
constexpr float Boot = 0.095f;        ///< the ankle over the boot's sole (m)
constexpr float OnSki = 0.03f;        ///< the sole over the snow on a ski (m)

/**
 * @param[in] a  from
 * @param[in] b  to
 * @param[in] t  0..1
 * @return a matrix between two (translation and rotation blended; the scale is one)
 */
Matrix blendMatrix( const Matrix &a, const Matrix &b, float t )
{
    if ( t <= 0.0f ) return a;
    if ( t >= 1.0f ) return b;
    const Quaternion qa = QuaternionFromMatrix( a ), qb = QuaternionFromMatrix( b );
    const Quaternion q = QuaternionSlerp( qa, qb, t );
    Matrix           m = QuaternionToMatrix( q );
    m.m12 = lerpf( a.m12, b.m12, t );
    m.m13 = lerpf( a.m13, b.m13, t );
    m.m14 = lerpf( a.m14, b.m14, t );
    return m;
}

/**
 * @param[in] m  a matrix
 * @param[in] p  a point in its space
 * @return the point through it
 */
Vector3 through( const Matrix &m, Vector3 p )
{
    return Vector3Transform( p, m );
}

/**
 * @brief A pole from its grip along a direction.
 * @param[in] grip  the hand
 * @param[in] dir   towards the tip (unit)
 * @param[in] len   how long it is drawn
 * @return its matrix
 */
Matrix poleFrom( Vector3 grip, Vector3 dir, float len )
{
    const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, -1.0f, 0.0f }, Vector3Normalize( dir ) );
    return MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, len / PoleLength, 1.0f ), QuaternionToMatrix( q ) ),
                           MatrixTranslate( grip.x, grip.y, grip.z ) );
}

/**
 * @param[in] p  progress of a step's motion
 * @return up quickly, held, down quickly (0..1..0)
 */
float held( float p )
{
    return smooth01( std::min( p * 3.5f, 1.0f ) ) * smooth01( std::min( ( 1.0f - p ) * 3.5f, 1.0f ) );
}

}   // namespace

void SkimoBody::build()
{
    // A race ski: short and light, the tip curving up, a small binding; its base at y = 0.
    {
        MeshBuilder s;
        const Color top = WHITE, base = { 40, 42, 48, 255 }, binding = { 34, 34, 38, 255 };
        s.box( { 0.0f, 0.009f, ( SkiTip - 0.16f - SkiTail ) * 0.5f }, { 0.033f, 0, 0 }, { 0, 0.009f, 0 },
               { 0, 0, ( SkiTip - 0.16f + SkiTail ) * 0.5f }, top );
        // The tip: two pieces bending up.
        const Vector3 t0 = { 0.0f, 0.009f, SkiTip - 0.16f }, t1 = { 0.0f, 0.03f, SkiTip - 0.06f }, t2 = { 0.0f, 0.075f, SkiTip };
        auto          piece = [&]( Vector3 a, Vector3 b )
        {
            const Vector3 mid = ( a + b ) * 0.5f, along = ( b - a ) * 0.5f;
            const Vector3 up = Vector3Normalize( Vector3CrossProduct( along, { 1.0f, 0.0f, 0.0f } ) ) * -0.008f;
            s.box( mid, { 0.031f, 0, 0 }, up, along, top );
        };
        piece( t0, t1 );
        piece( t1, t2 );
        s.box( { 0.0f, -0.001f, ( SkiTip - SkiTail ) * 0.5f - 0.08f }, { 0.032f, 0, 0 }, { 0, 0.0015f, 0 }, { 0, 0, ( SkiTip + SkiTail ) * 0.5f - 0.1f }, base );
        // The binding: the toe piece and the heel unit.
        s.box( { 0.0f, 0.028f, 0.06f }, { 0.024f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.035f }, binding );
        s.box( { 0.0f, 0.03f, -0.24f }, { 0.022f, 0, 0 }, { 0, 0.014f, 0 }, { 0, 0, 0.03f }, binding );
        m_ski = s.build();
    }
    // A skin: one metre of strip from z = 0, just under the base (the colour comes with the draw).
    {
        MeshBuilder s;
        s.box( { 0.0f, -0.004f, 0.5f }, { 0.03f, 0, 0 }, { 0, 0.0025f, 0 }, { 0, 0, 0.5f }, WHITE );
        m_skin = s.build();
    }
    // A pole: the shaft, the grip with its strap, a small basket.
    {
        MeshBuilder p;
        p.tube( { 0, 0, 0 }, { 0, -PoleLength, 0 }, 0.009f, 5, { 220, 222, 228, 255 } );
        p.tube( { 0, 0.04f, 0 }, { 0, -0.12f, 0 }, 0.017f, 6, { 36, 36, 42, 255 } );
        p.tube( { 0, -PoleLength + 0.07f, 0 }, { 0, -PoleLength + 0.08f, 0 }, 0.035f, 8, { 30, 30, 34, 255 } );
        m_pole = p.build();
    }
    // The backpack: slim, dark, a coloured band and the straps that hold the skis.
    {
        MeshBuilder b;
        b.box( { 0, 0, 0 }, { 0.13f, 0, 0 }, { 0, 0.18f, 0 }, { 0, 0, 0.055f }, { 34, 36, 44, 255 } );
        b.box( { 0, 0.07f, 0.057f }, { 0.131f, 0, 0 }, { 0, 0.025f, 0 }, { 0, 0, 0.004f }, { 236, 120, 30, 255 } );
        for ( float y : { -0.12f, 0.12f } ) b.box( { 0, y, 0.06f }, { 0.15f, 0, 0 }, { 0, 0.012f, 0 }, { 0, 0, 0.01f }, { 20, 20, 24, 255 } );
        m_pack = b.build();
    }
    {
        MeshBuilder c;
        c.box( { 0, 0, 0 }, { 0.5f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.5f }, WHITE );
        m_box = c.build();
    }
}

void SkimoBody::unload()
{
    for ( Mesh *m : { &m_ski, &m_skin, &m_pole, &m_pack, &m_box } )
        if ( m->vertexCount ) UnloadMesh( *m );
}

void SkimoBody::pose( const Figure &figure, int body, const SkimoLookS &L, SkimoPoseS &o ) const
{
    o.m_ready = false;
    if ( !figure.ready() ) return;
    static thread_local std::vector<Transform> P, idle;
    const SkinModel &m = figure.body( body );
    const int        tpose = figure.clip( body, "A_TPose" );
    // The symmetric T-pose as the base, a little of the idle clip in it for life.
    m.sample( tpose >= 0 ? tpose : figure.idleClip( body ), 0.0f, P );
    m.sample( figure.idleClip( body ), L.m_clock, idle );
    SkinModel::mix( P, idle, 0.2f );
    const int pelvisB = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), spine2 = m.bone( "spine_02" ), neck = m.bone( "neck_01" );
    const int head = m.head();
    if ( pelvisB < 0 || spine < 0 || neck < 0 ) return;

    // The body's frame: upright on the snow at its point, facing its heading; in the descent it banks into the turn.
    const float roll = L.m_mode == SkimoModeE::DOWN ? -L.m_lean : 0.0f;
    o.m_world = MatrixMultiply( MatrixMultiply( MatrixRotateZ( roll ), MatrixRotateY( L.m_yaw ) ), MatrixTranslate( L.m_pos.x, L.m_pos.y, L.m_pos.z ) );
    const Matrix inv = MatrixInvert( o.m_world );
    auto         toModel = [&]( Vector3 w ) { return Vector3Transform( w, inv ); };

    // The posture to be filled in by what the racer does.
    Vector3     snow[2], foot[2];         // the snow under each binding, the ankle
    float       footYaw[2] = {}, footPitch[2] = {};
    bool        onSki[2] = { true, true };
    for ( int k = 0; k < 2; ++k )
    {
        snow[k] = toModel( L.m_foot[k] );
        footYaw[k] = L.m_footYaw[k] - L.m_yaw;
        footPitch[k] = L.m_footPitch[k];
    }
    Vector3 pelvis = { 0.0f, 0.90f, -0.04f };
    float   lean = 0.10f, side = 0.0f, hipYaw = 0.0f, twist = 0.0f, nod = 0.0f;
    Vector3 hand[2] = { { 0.20f, 0.85f, 0.10f }, { -0.20f, 0.85f, 0.10f } };
    bool    handFromShoulder[2] = { true, true };
    Vector3 handRel[2] = { { 0.18f, -0.52f, 0.10f }, { -0.18f, -0.52f, 0.10f } };   // from the shoulder
    int     poleMode[2] = { 0, 0 };   // 0 hanging from the wrist, 1 to its tip in the snow, 2 back under the arm, 3 free swing
    Vector3 poleTip[2] = {};
    float   poleSwing[2] = {};         // the free swing: 0 trailing .. 1 forward
    // The skis: on the feet, or placed (on the snow, in the hands, on the back) by a share of each.
    enum SkiAtE
    {
        ON_FEET,
        ON_SNOW,
        IN_HANDS,
        ON_BACK
    };
    SkiAtE skiFrom[2] = { ON_FEET, ON_FEET }, skiTo[2] = { ON_FEET, ON_FEET };
    float  skiT[2] = {};
    Vector3 snowSki[2] = { { 0.12f, 0.0f, 0.0f }, { -0.12f, 0.0f, 0.0f } };   // where skis put down lie
    o.m_skin[0] = o.m_skin[1] = L.m_skins ? 1.0f : 0.0f;
    o.m_strip[0] = o.m_strip[1] = false;
    int   ripping = -1;   // T3: the ski whose skin comes off now
    float rip = 0.0f;     // ... how far
    float ripHold = 0.0f; // ... how high the ski is lifted
    bool  stow = false;   // T3: the hands at the chest
    float stowT = 0.0f;
    float bootsT = 0.0f;  // T3: the hands at the boots

    const float g = clampf( L.m_grade, -0.6f, 0.9f );
    auto        progress = [&L]( int step )
    {
        // How far the sequence's step has come: done, moving now, or not yet (a fumble tries and falls back).
        if ( L.m_seqStep > step ) return 1.0f;
        if ( L.m_seqStep < step ) return 0.0f;
        if ( L.m_seqState == 1 ) return L.m_seqU;
        if ( L.m_seqState == 2 ) return 0.35f * std::sin( Pi * L.m_seqU );
        return 0.0f;
    };
    const float fumble = L.m_seqState == 2 ? std::sin( Pi * L.m_seqU ) : 0.0f;

    switch ( L.m_mode )
    {
    case SkimoModeE::WAIT:
    {
        // On the line: the weight forward over the front foot, the poles planted beside, ready to go.
        const float my = 0.5f * ( snow[0].y + snow[1].y );
        pelvis = { 0.0f, my + 0.84f, 0.0f };
        lean = 0.38f;
        nod = -0.3f;
        for ( int k = 0; k < 2; ++k )
        {
            const float sg = k == 0 ? 1.0f : -1.0f;
            handRel[k] = { sg * 0.22f, -0.42f, 0.30f };
            poleMode[k] = 1;
            poleTip[k] = toModel( L.m_plant[k] );
        }
        break;
    }
    case SkimoModeE::SKIN:
    {
        // The stride: the hips between the feet and over the standing one, lower the longer the stride; the body
        // leans into the slope; the hips turn with the forward leg and the shoulders against them; the arms swing
        // against the legs, the pole on the moving foot's side pushing.
        const float mid = 0.5f * ( snow[0].z + snow[1].z ), my = 0.5f * ( snow[0].y + snow[1].y );
        const float sep = std::fabs( snow[0].z - snow[1].z );
        const float up = clampf( g, 0.0f, 0.5f );
        const float st = L.m_stance == 0 ? 1.0f : -1.0f;
        const float bob = std::sin( Pi * L.m_swing );
        pelvis = { 0.035f * st * ( 1.0f - bob ), my + 0.89f - 0.32f * sep * sep - 0.05f * up - 0.025f * bob, mid + 0.05f + 0.12f * up };
        lean = 0.20f + 0.50f * up + 0.04f * bob;
        nod = -lean * 0.65f;
        hipYaw = -0.16f * ( snow[0].z - snow[1].z ) / 0.9f;
        twist = -hipYaw * 1.6f;
        for ( int k = 0; k < 2; ++k )
        {
            const float sg = k == 0 ? 1.0f : -1.0f;
            const float fw = clampf( -( snow[k].z - mid ) / 0.45f, -1.0f, 1.0f );   // this arm forward as its foot is back
            handRel[k] = { sg * 0.17f, -0.50f + 0.12f * fw, 0.10f + 0.32f * fw };
            if ( L.m_planted[k] )
            {
                poleMode[k] = 1;
                poleTip[k] = toModel( L.m_plant[k] );
            }
            else
            {
                poleMode[k] = 3;
                poleSwing[k] = 0.5f * ( fw + 1.0f );
            }
        }
        break;
    }
    case SkimoModeE::KICK:
    {
        // The kick turn: the weight on the ski standing, the other kicked up by its tip and swung round; the poles
        // planted wide; the body turning with the skis.
        const float my = std::min( snow[0].y, snow[1].y );
        Vector3     centre = ( snow[0] + snow[1] ) * 0.5f;
        const float lifted = std::max( L.m_lift[0], L.m_lift[1] );
        const int   stand = L.m_lift[0] > L.m_lift[1] ? 1 : 0;
        if ( lifted > 0.02f ) centre = Vector3Lerp( centre, snow[stand], 0.6f );
        pelvis = { centre.x * 0.8f, my + 0.86f - 0.06f * clampf( lifted / 0.4f, 0.0f, 1.0f ), centre.z - 0.02f };
        lean = 0.24f + 0.1f * fumble;
        side = ( stand == 0 ? 1.0f : -1.0f ) * 0.06f * clampf( lifted / 0.4f, 0.0f, 1.0f );
        nod = 0.15f;
        // The shoulders and the hips open towards the new way before the skis have come round (the eyes lead), the
        // body over the ski it stands on.
        {
            const float still = std::remainder( L.m_yawOut - L.m_yaw, 2.0f * Pi );
            twist = clampf( 0.50f * still, -0.75f, 0.75f );
            hipYaw = clampf( 0.18f * still, -0.30f, 0.30f );
        }
        for ( int k = 0; k < 2; ++k )
        {
            const float sg = k == 0 ? 1.0f : -1.0f;
            handRel[k] = { sg * 0.30f, -0.42f, 0.12f };
            if ( L.m_planted[k] )
            {
                poleMode[k] = 1;
                poleTip[k] = toModel( L.m_plant[k] );
            }
            else
                poleMode[k] = 0;
        }
        break;
    }
    case SkimoModeE::BOOT:
    {
        // Up the steps: the skis on the back, the knee of the stepping leg high, the body leaning into the slope,
        // the pole on that side planted on the slope above.
        const float mid = 0.5f * ( snow[0].z + snow[1].z );
        const float lo = std::min( snow[0].y, snow[1].y ), hi = std::max( snow[0].y, snow[1].y );
        const float st = L.m_stance == 0 ? 1.0f : -1.0f;
        const float steep = clampf( g / 0.85f, 0.0f, 1.0f );
        pelvis = { 0.04f * st, lerpf( lo, hi, 0.35f ) + 0.80f - 0.08f * steep, mid + 0.02f };
        lean = 0.22f + 0.42f * steep;
        nod = -lean * 0.55f;
        hipYaw = -0.10f * ( snow[0].z - snow[1].z ) / 0.4f;
        twist = -hipYaw;
        for ( int k = 0; k < 2; ++k )
        {
            onSki[k] = false;
            skiFrom[k] = skiTo[k] = ON_BACK;
            const float sg = k == 0 ? 1.0f : -1.0f;
            const float fw = clampf( -( snow[k].z - mid ) / 0.25f, -1.0f, 1.0f );
            handRel[k] = { sg * 0.20f, -0.45f + 0.1f * fw, 0.22f + 0.15f * fw };
            if ( L.m_planted[k] )
            {
                poleMode[k] = 1;
                poleTip[k] = toModel( L.m_plant[k] );
            }
            else
            {
                poleMode[k] = 3;
                poleSwing[k] = 0.5f * ( fw + 1.0f );
            }
        }
        break;
    }
    case SkimoModeE::TRANS:
    {
        const float my = 0.5f * ( snow[0].y + snow[1].y );
        if ( L.m_seq == SQ_T1 )
        {
            // T1: out of the bindings (each foot steps off to the side), the skis picked up together, swung onto the
            // backpack over the shoulder.
            const float p0 = progress( 0 ), p1 = progress( 1 ), p2 = progress( 2 ), p3 = progress( 3 );
            for ( int k = 0; k < 2; ++k )
            {
                const float sg = k == 0 ? 1.0f : -1.0f, p = k == 0 ? p0 : p1;
                snowSki[k] = { snow[k].x, my, snow[k].z };
                snow[k].x += sg * 0.22f * smooth01( p );
                snow[k].z -= 0.06f * smooth01( p );
                onSki[k] = p < 0.5f;
                if ( p > 0.0f && p < 1.0f ) snow[k].y += 0.09f * std::sin( Pi * p );
                skiFrom[k] = ON_SNOW;
                skiTo[k] = IN_HANDS;
                skiT[k] = smooth01( ( p2 - 0.5f ) / 0.5f );
                if ( p3 > 0.0f )
                {
                    skiFrom[k] = IN_HANDS;
                    skiTo[k] = ON_BACK;
                    skiT[k] = smooth01( p3 );
                }
            }
            const float c = std::sin( Pi * std::min( p2 * 1.25f, 1.0f ) );   // down to the skis and up again
            pelvis = { 0.0f, my + 0.90f - 0.40f * c, -0.06f - 0.12f * c };
            lean = 0.12f + 0.95f * c;
            nod = 0.35f * c;
            for ( int k = 0; k < 2; ++k )
            {
                const float sg = k == 0 ? 1.0f : -1.0f;
                handFromShoulder[k] = false;
                const Vector3 rest = { sg * 0.24f, my + 0.86f, 0.10f };
                const Vector3 skis = { sg * 0.10f, my + 0.18f, 0.02f };
                const Vector3 hold = { sg * 0.08f, my + 1.02f, 0.30f };
                const Vector3 over = { sg * 0.16f, my + 1.62f, -0.06f };
                Vector3       h = rest;
                if ( p2 > 0.0f && p2 < 1.0f ) h = p2 < 0.5f ? Vector3Lerp( rest, skis, smooth01( p2 / 0.5f ) ) : Vector3Lerp( skis, hold, smooth01( ( p2 - 0.5f ) / 0.5f ) );
                if ( p2 >= 1.0f ) h = hold;
                if ( p3 > 0.0f ) h = p3 < 0.6f ? Vector3Lerp( hold, over, smooth01( p3 / 0.6f ) ) : Vector3Lerp( over, rest, smooth01( ( p3 - 0.6f ) / 0.4f ) );
                h.y -= 0.12f * fumble;
                hand[k] = h;
            }
        }
        else if ( L.m_seq == SQ_T2 )
        {
            // T2: the skis off the backpack over the shoulder, laid down side by side, a step back; the left boot in,
            // the right.
            const float p0 = progress( 0 ), p1 = progress( 1 ), p2 = progress( 2 ), p3 = progress( 3 );
            const float back = smooth01( p1 );
            for ( int k = 0; k < 2; ++k )
            {
                const float p = k == 0 ? p2 : p3;
                snowSki[k] = { k == 0 ? 0.13f : -0.13f, my, 0.0f };
                Vector3 off = snow[k];
                off.z -= 0.32f * back;
                Vector3 on = { snowSki[k].x, my, 0.0f };
                snow[k] = Vector3Lerp( off, on, smooth01( p ) );
                if ( p > 0.0f && p < 1.0f ) snow[k].y += 0.10f * std::sin( Pi * p );
                onSki[k] = p >= 1.0f;
                skiFrom[k] = ON_BACK;
                skiTo[k] = IN_HANDS;
                skiT[k] = smooth01( p0 );
                if ( p1 > 0.0f )
                {
                    skiFrom[k] = IN_HANDS;
                    skiTo[k] = ON_SNOW;
                    skiT[k] = smooth01( p1 );
                }
                if ( p >= 1.0f ) skiFrom[k] = skiTo[k] = ON_FEET;
            }
            const float c = std::sin( Pi * p1 );
            const float fz = 0.5f * ( snow[0].z + snow[1].z );
            pelvis = { 0.0f, my + 0.90f - 0.36f * c, fz - 0.05f - 0.06f * c };
            lean = 0.12f + 0.85f * c;
            nod = 0.3f * c + 0.15f * ( p2 + p3 > 0.0f && p3 < 1.0f ? 1.0f : 0.0f );
            for ( int k = 0; k < 2; ++k )
            {
                const float sg = k == 0 ? 1.0f : -1.0f;
                handFromShoulder[k] = false;
                const Vector3 rest = { sg * 0.24f, my + 0.86f, fz + 0.10f };
                const Vector3 over = { sg * 0.16f, my + 1.62f, -0.06f };
                const Vector3 hold = { sg * 0.08f, my + 1.02f, 0.30f };
                const Vector3 low = { sg * 0.10f, my + 0.30f, 0.05f };
                Vector3       h = rest;
                if ( p0 > 0.0f && p0 < 1.0f ) h = p0 < 0.4f ? Vector3Lerp( rest, over, smooth01( p0 / 0.4f ) ) : Vector3Lerp( over, hold, smooth01( ( p0 - 0.4f ) / 0.6f ) );
                if ( p0 >= 1.0f && p1 <= 0.0f ) h = hold;
                if ( p1 > 0.0f ) h = p1 < 0.6f ? Vector3Lerp( hold, low, smooth01( p1 / 0.6f ) ) : Vector3Lerp( low, rest, smooth01( ( p1 - 0.6f ) / 0.4f ) );
                h.y -= 0.12f * fumble;
                hand[k] = h;
            }
        }
        else
        {
            // T3: each ski lifted by the knee, the hand at its tip ripping the skin off towards the tail; both skins
            // stuffed into the suit; down to the boots to lock them.
            const float p0 = progress( 0 ), p1 = progress( 1 ), p2 = progress( 2 ), p3 = progress( 3 );
            for ( int k = 0; k < 2; ++k )
            {
                const float p = k == 0 ? p0 : p1;
                const float h = held( p );
                snow[k].y += 0.34f * h;
                snow[k].z += 0.16f * h;
                footPitch[k] = 0.95f * h;
                o.m_skin[k] = p >= 1.0f ? 0.0f : 1.0f - smooth01( ( p - 0.22f ) / 0.6f );
                if ( p > 0.0f && p < 1.0f )
                {
                    ripping = k;
                    rip = smooth01( ( p - 0.22f ) / 0.6f );
                    ripHold = h;
                }
            }
            stow = p2 > 0.0f;
            stowT = std::sin( Pi * p2 );
            bootsT = std::sin( Pi * p3 );
            const float lift = std::max( held( p0 ), held( p1 ) );
            const int   stand = held( p0 ) > held( p1 ) ? 1 : 0;
            const float c = 0.35f * lift + bootsT;
            pelvis = { lift > 0.05f ? ( stand == 0 ? 0.05f : -0.05f ) : 0.0f, my + 0.88f - 0.10f * lift - 0.34f * bootsT, -0.04f - 0.08f * c };
            lean = 0.15f + 0.45f * lift + 0.75f * bootsT;
            nod = 0.35f * c;
            // The skins in the hands until they are stowed.
            for ( int k = 0; k < 2; ++k )
            {
                const float p = k == 0 ? p0 : p1;
                o.m_strip[k] = p >= 0.25f && p2 < 0.6f;
            }
            for ( int k = 0; k < 2; ++k ) handFromShoulder[k] = false;
            for ( int k = 0; k < 2; ++k )
            {
                const float sg = k == 0 ? 1.0f : -1.0f;
                hand[k] = { sg * 0.24f, my + 0.86f, 0.12f };
                if ( stow ) hand[k] = Vector3Lerp( hand[k], { sg * 0.07f, my + 1.22f, 0.17f }, stowT );
                if ( bootsT > 0.0f ) hand[k] = Vector3Lerp( hand[k], { sg * 0.13f, my + 0.30f, 0.10f }, bootsT );
                hand[k].y -= 0.10f * fumble;
            }
        }
        for ( int k = 0; k < 2; ++k ) poleMode[k] = 0;
        break;
    }
    case SkimoModeE::DOWN:
    case SkimoModeE::DONE:
    {
        // The descent: from an upright stance into the tuck, giving at a landing, a little stretched in the air; in
        // the run-out upright, the poles down.
        const float t = clampf( L.m_tuck, 0.0f, 1.0f ) * ( L.m_mode == SkimoModeE::DONE ? 0.0f : 1.0f );
        const float my = 0.5f * ( snow[0].y + snow[1].y );
        const float air = L.m_air > 0.0f ? std::min( L.m_air * 4.0f, 1.0f ) : 0.0f;
        const float give = L.m_land;
        pelvis = { 0.0f, my + lerpf( 0.80f, 0.53f, t ) - 0.16f * give + 0.03f * air, lerpf( -0.07f, -0.22f, t ) };
        lean = lerpf( 0.38f, 1.05f, t ) + 0.15f * give - 0.1f * air;
        nod = -lean * 0.7f;
        for ( int k = 0; k < 2; ++k )
        {
            const float sg = k == 0 ? 1.0f : -1.0f;
            handRel[k] = Vector3Lerp( { sg * 0.24f, -0.42f, 0.36f }, { sg * 0.15f, -0.30f, 0.50f }, t );
            if ( L.m_mode == SkimoModeE::DONE ) handRel[k] = { sg * 0.22f, -0.50f, 0.14f };
            poleMode[k] = L.m_mode == SkimoModeE::DONE ? 0 : 2;
        }
        break;
    }
    }

    // On the skeleton: the hips placed and turned, the spine leant (and bent to the side), the shoulders turned against
    // the hips, the head up to look ahead.
    m.shift( P, pelvisB, pelvis - P[pelvisB].translation );
    if ( std::fabs( hipYaw ) > 1e-4f ) m.turn( P, pelvisB, QuaternionFromAxisAngle( { 0, 1, 0 }, hipYaw ), P[pelvisB].translation );
    {
        const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
        const Vector3 want = Vector3Normalize( { -std::sin( side ), std::cos( lean ) * std::cos( side ), std::sin( lean ) } );
        m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
    }
    if ( spine2 >= 0 && std::fabs( twist - hipYaw ) > 1e-4f )
    {
        const Vector3 axis = Vector3Normalize( P[neck].translation - P[spine2].translation );
        m.turn( P, spine2, QuaternionFromAxisAngle( axis, twist - hipYaw ), P[spine2].translation );
    }
    m.turn( P, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, nod ), P[neck].translation );

    // The legs to the feet, each foot along its ski (or flat on the snow, a step).
    const char *sfx[2] = { "_l", "_r" };
    for ( int k = 0; k < 2; ++k )
    {
        const std::string s = sfx[k];
        const int     thigh = m.bone( "thigh" + s ), calf = m.bone( "calf" + s ), fb = m.bone( "foot" + s ), ball = m.bone( "ball" + s );
        if ( thigh < 0 || calf < 0 || fb < 0 ) continue;
        foot[k] = snow[k] + Vector3{ 0.0f, Boot + ( onSki[k] ? OnSki : 0.0f ) + L.m_lift[k], 0.0f };
        // The boot holds the shin over its ski.
        const Quaternion q = QuaternionMultiply( QuaternionFromAxisAngle( { 1, 0, 0 }, -footPitch[k] ), QuaternionFromAxisAngle( { 0, 1, 0 }, footYaw[k] ) );
        reachInBoot( m, P, thigh, calf, fb, foot[k], Vector3RotateByQuaternion( { 1.0f, 0.0f, 0.0f }, q ), Vector3RotateByQuaternion( { 0.0f, 0.0f, 1.0f }, q ) );
        if ( ball >= 0 )
        {
            const Vector3    along = Vector3RotateByQuaternion( { 0.0f, -0.445f, 0.896f }, q );
            const Vector3    now = Vector3Normalize( P[ball].translation - P[fb].translation );
            m.turn( P, fb, QuaternionFromVector3ToVector3( now, along ), P[fb].translation );
        }
    }

    // The backpack between the shoulder blades, along the spine.
    {
        const Vector3 lo = P[pelvisB].translation, hi = P[neck].translation;
        const Vector3 up = Vector3Normalize( hi - lo );
        Vector3       back = Vector3Normalize( Vector3CrossProduct( up, { 1.0f, 0.0f, 0.0f } ) );
        if ( back.z > 0.0f ) back = back * -1.0f;
        const Vector3 right = Vector3CrossProduct( up, back );
        const Vector3 at = Vector3Lerp( lo, hi, 0.58f ) + back * 0.13f;
        Matrix        f = MatrixIdentity();
        f.m0 = -right.x, f.m1 = -right.y, f.m2 = -right.z;
        f.m4 = up.x, f.m5 = up.y, f.m6 = up.z;
        f.m8 = -back.x, f.m9 = -back.y, f.m10 = -back.z;
        f.m12 = at.x, f.m13 = at.y, f.m14 = at.z;
        o.m_pack = f;
    }

    // The skis: on the feet, on the snow, in the hands, on the back (strapped to the pack, tips up in a narrow V).
    for ( int k = 0; k < 2; ++k )
    {
        const float sg = k == 0 ? 1.0f : -1.0f;
        auto        place = [&]( SkiAtE at )
        {
            switch ( at )
            {
            case ON_SNOW: return MatrixTranslate( snowSki[k].x, snowSki[k].y, snowSki[k].z );
            case IN_HANDS:
            {
                const Matrix r = MatrixMultiply( MatrixRotateX( -Pi * 0.5f + 0.25f ), MatrixRotateZ( sg * 0.05f ) );
                return MatrixMultiply( r, MatrixTranslate( sg * 0.07f, snow[k].y * 0.0f + 0.5f * ( snow[0].y + snow[1].y ) + 0.86f, 0.36f ) );
            }
            case ON_BACK:
            {
                const Matrix local = MatrixMultiply( MatrixMultiply( MatrixRotateX( -Pi * 0.5f ), MatrixRotateZ( sg * 0.10f ) ),
                                                     MatrixTranslate( sg * 0.09f, 0.32f, -0.09f ) );
                return MatrixMultiply( local, o.m_pack );
            }
            default:
            {
                const Vector3 base = snow[k] + Vector3{ 0.0f, L.m_lift[k], 0.0f };
                return MatrixMultiply( MatrixMultiply( MatrixRotateX( -footPitch[k] ), MatrixRotateY( footYaw[k] ) ), MatrixTranslate( base.x, base.y, base.z ) );
            }
            }
        };
        o.m_ski[k] = blendMatrix( place( skiFrom[k] ), place( skiTo[k] ), skiT[k] );
    }

    // The arms: to where the hands go (from the shoulders, so they stay right however the body leans), or held at a
    // ski's tip while its skin comes off.
    for ( int k = 0; k < 2; ++k )
    {
        const std::string s = sfx[k];
        const float       sg = k == 0 ? 1.0f : -1.0f;
        const int         upper = m.bone( "upperarm" + s ), lower = m.bone( "lowerarm" + s ), hb = m.bone( "hand" + s );
        if ( upper < 0 || lower < 0 || hb < 0 ) continue;
        Vector3 target = handFromShoulder[k] ? P[upper].translation + handRel[k] : hand[k];
        if ( ripping == k )
        {
            // From the tip along the ski to its tail, a little above it.
            const Vector3 tip = through( o.m_ski[k], { 0.0f, 0.06f, SkiTip - 0.05f } ), tail = through( o.m_ski[k], { 0.0f, 0.10f, -SkiTail + 0.25f } );
            target = Vector3Lerp( hand[k], Vector3Lerp( tip, tail, rip ), smooth01( ripHold * 1.5f ) );
        }
        const Vector3 axis = Vector3Normalize( P[neck].translation - P[pelvisB].translation );
        const Vector3 back = Vector3Normalize( Vector3CrossProduct( axis, { 1.0f, 0.0f, 0.0f } ) );
        m.reach( P, upper, lower, hb, target, back + Vector3{ sg * 0.5f, -0.2f, 0.0f } );
    }

    // The feelings after the line (Cheer.h): the upper body's reaction, the skis on the feet and the pack carried.
    const bool feeling = L.m_feel >= 0 && L.m_feelT >= 0.0f;
    if ( !feeling )
        o.m_cheer.stop();
    else
    {
        if ( !o.m_cheer.on() )
            o.m_cheer.start( static_cast<CheerResultE>( L.m_feel ), static_cast<unsigned>( L.m_pos.x * 5.0f ) + 7u, true );
        o.m_cheer.pose( m, L.m_feelT, P );
        const int chest = m.bone( "spine_03" );
        for ( int k = 0; k < 2; ++k )
        {
            const SkiAtE at = skiT[k] < 0.5f ? skiFrom[k] : skiTo[k];
            if ( at == ON_FEET )
                o.m_ski[k] = o.m_cheer.carry( o.m_ski[k], m.bone( std::string( "foot" ) + sfx[k] ) );
            else if ( at == ON_BACK )
                o.m_ski[k] = o.m_cheer.carry( o.m_ski[k], chest );
        }
        o.m_pack = o.m_cheer.carry( o.m_pack, chest );
    }

    // A fall on the descent (Tumble.h): over the side into the soft snow, or onto the back off the kicker; sliding, up
    // again and on. The skis and the pack carried onto its pose, its frame where the race has the racer.
    const bool falling = L.m_fallT >= 0.0f && L.m_ground;
    if ( !falling && o.m_fall.on() ) o.m_fall.stop();
    if ( falling )
    {
        if ( !o.m_fall.on() )
        {
            TumbleStartS ts;
            ts.m_frame = o.m_world;
            ts.m_vel = L.m_fallVel;
            ts.m_side = L.m_fallSide;
            ts.m_cause = L.m_fallBack ? TumbleCauseE::BACK : TumbleCauseE::EDGE;
            ts.m_gear = TumbleGearE::SKIS;
            ts.m_seed = static_cast<unsigned>( std::fabs( L.m_pos.x ) * 5.0f + std::fabs( L.m_pos.z ) * 3.0f ) + 11u;
            ts.m_quick = true;
            ts.m_keepSkis = true;
            ts.m_upBy = 2.9f;
            ts.m_spin = 0.7f;
            ts.m_face = { std::sin( L.m_yaw ), 0.0f, std::cos( L.m_yaw ) };
            o.m_fall.start( ts, L.m_ground, L.m_groundOf );
        }
        o.m_fall.at( L.m_fallT );
        o.m_fall.pose( m, P );
        const int chest = m.bone( "spine_03" );
        for ( int k = 0; k < 2; ++k ) o.m_ski[k] = o.m_fall.ski( k, o.m_fall.carry( o.m_ski[k], m.bone( std::string( "foot" ) + sfx[k] ) ) );
        o.m_pack = o.m_fall.carry( o.m_pack, chest );
        o.m_world = o.m_fall.frameAt( L.m_pos );
    }

    // The motion layer: the weight over the standing foot, a lifted foot free, the hands kept on skis they carry or
    // strip; a press of a sequence (a kick turn, a transition) shows at once. The skis on the feet and on the back and
    // the pack go with their bones.
    {
        MotionCueS cue;
        cue.m_world = o.m_world;
        cue.m_clock = L.m_clock;
        cue.m_tune = &SkimoMotion;
        for ( int k = 0; k < 2; ++k )
        {
            cue.m_feet[k] = 1.0f - smooth01( L.m_lift[k] / 0.05f );
            const bool carrying = skiTo[k] == IN_HANDS || ( skiFrom[k] == IN_HANDS && skiT[k] < 1.0f );
            cue.m_hands[k] = carrying || ripping == k ? 1.0f : 0.0f;
        }
        cue.m_snap = L.m_seq >= 0 && L.m_seqState == 1 ? 1.0f : 0.0f;
        if ( falling ) o.m_fall.cue( cue, o.m_world );
        o.m_motion.apply( m, P, cue );
        if ( o.m_motion.active() )
        {
            const int chest = m.bone( "spine_03" );
            for ( int k = 0; k < 2; ++k )
            {
                const SkiAtE at = skiT[k] < 0.5f ? skiFrom[k] : skiTo[k];
                if ( at == ON_FEET )
                    o.m_ski[k] = o.m_motion.carry( o.m_ski[k], m.bone( std::string( "foot" ) + sfx[k] ) );
                else if ( at == ON_BACK )
                    o.m_ski[k] = o.m_motion.carry( o.m_ski[k], chest );
            }
            o.m_pack = o.m_motion.carry( o.m_pack, chest );
        }
    }

    m.skin( P, o.m_bones );

    // The poles from the hands.
    for ( int k = 0; k < 2; ++k )
    {
        const float sg = k == 0 ? 1.0f : -1.0f;
        const int   hb = m.bone( std::string( "hand" ) + sfx[k] );
        if ( hb < 0 ) continue;
        const Vector3 grip = P[hb].translation;
        Vector3       dir = { 0.0f, -1.0f, 0.1f };
        float         len = PoleLength;
        switch ( poleMode[k] )
        {
        case 1:
        {
            // Planted: towards its tip in the snow; drawn to it (a little into the snow when the hand is close, out
            // of it as the arm swings past and lets go).
            const Vector3 d = poleTip[k] - grip;
            dir = Vector3Normalize( d );
            len = std::min( PoleLength, Vector3Length( d ) + 0.05f );
            len = std::max( len, 0.9f );
            break;
        }
        case 2:
            // The descent: held low and back, the tips trailing above the snow; in the tuck back under the arms,
            // nearly level.
            dir = Vector3Normalize( Vector3Lerp( { sg * 0.10f, -0.80f, -0.55f }, { sg * 0.06f, -0.28f, -1.0f }, clampf( L.m_tuck, 0.0f, 1.0f ) ) );
            break;
        case 3:
        {
            // Swinging: trailing back after the push, forward to the next plant, the tip kept off the snow.
            dir = Vector3Normalize( Vector3Lerp( { sg * 0.06f, -0.70f, -0.70f }, { sg * 0.08f, -0.95f, 0.30f }, poleSwing[k] ) );
            const float ground = 0.5f * ( snow[0].y + snow[1].y ) + g * ( grip.z + dir.z * len );
            const float tipY = grip.y + dir.y * len;
            if ( tipY < ground + 0.06f )
            {
                const float want = -( grip.y - ground - 0.06f ) / len;
                const float h = std::sqrt( std::max( 0.0f, 1.0f - want * want ) );
                const float hl = std::sqrt( dir.x * dir.x + dir.z * dir.z );
                if ( hl > 1e-3f ) dir = { dir.x / hl * h, want, dir.z / hl * h };
            }
            break;
        }
        default:
            // Hanging from the wrist strap.
            dir = Vector3Normalize( { sg * 0.10f, -1.0f, 0.18f } );
            break;
        }
        o.m_pole[k] = poleFrom( grip, dir, len );
    }

    // The skins in the hands: from the ski to the hand while ripped, then folded in the hand.
    for ( int k = 0; k < 2; ++k )
    {
        if ( !o.m_strip[k] ) continue;
        const int     hb = m.bone( std::string( "hand" ) + sfx[k] );
        const Vector3 h = hb >= 0 ? P[hb].translation : Vector3{};
        if ( ripping == k && rip < 1.0f )
        {
            const float   attached = o.m_skin[k];
            const Vector3 end = through( o.m_ski[k], { 0.0f, -0.004f, -SkiTail + attached * ( SkiTail + SkiTip ) } );
            o.m_stripA[k] = end;
            o.m_stripB[k] = h;
        }
        else
        {
            o.m_stripA[k] = h;
            o.m_stripB[k] = h + Vector3{ 0.0f, -0.42f + 0.25f * stowT, 0.03f };
        }
    }

    // The helmet on the head.
    {
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    hu = Vector3RotateByQuaternion( { 0, 1, 0 }, turn ), hf = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    hl = Vector3CrossProduct( hu, hf );
        const Vector3    hc = P[head].translation + hu * 0.10f + hf * 0.01f;
        o.m_hat = MatrixIdentity();   // (the shell turns with the head)
        o.m_hat.m0 = hl.x, o.m_hat.m1 = hl.y, o.m_hat.m2 = hl.z;
        o.m_hat.m4 = hu.x, o.m_hat.m5 = hu.y, o.m_hat.m6 = hu.z;
        o.m_hat.m8 = hf.x, o.m_hat.m9 = hf.y, o.m_hat.m10 = hf.z;
        o.m_hat.m12 = hc.x, o.m_hat.m13 = hc.y, o.m_hat.m14 = hc.z;
        o.m_head = Vector3Transform( hc, o.m_world );
    }
    o.m_ready = true;
}

void SkimoBody::draw( Renderer &r, const Figure &figure, int body, const SkimoPoseS &p, const Color suit[3], bool skins,
                      int layout, Color accent, const LooksS &looks ) const
{
    if ( !p.m_ready || !figure.ready() ) return;
    r.setSuit( suit[0], suit[1], suit[2], layout, accent );
    const SkinModel &m = figure.body( body );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        r.drawSkinned( m.m_body.meshes[i], m.m_body.materials[m.m_body.meshMaterial[i]], p.m_bones.data(), static_cast<int>( p.m_bones.size() ), p.m_world );
    }
    drawFace( r, m, p.m_bones.data(), static_cast<int>( p.m_bones.size() ), p.m_world, looks );
    r.draw( figure.shell(), SurfaceE::HELMET, MatrixMultiply( p.m_hat, p.m_world ), suit[0] );
    r.draw( m_pack, SurfaceE::PLAIN, MatrixMultiply( p.m_pack, p.m_world ) );
    const Color skiCol = { 238, 240, 244, 255 }, skinCol = { 214, 74, 44, 255 }, poleCol = { 60, 62, 70, 255 };
    for ( int k = 0; k < 2; ++k )
    {
        const Matrix ski = MatrixMultiply( p.m_ski[k], p.m_world );
        r.draw( m_ski, SurfaceE::PLAIN, ski, mixColor( suit[0], skiCol, 0.45f ) );
        if ( skins && p.m_skin[k] > 0.01f && !r.inShadowPass() )
        {
            const float len = ( SkiTail + SkiTip - 0.06f ) * p.m_skin[k];
            r.draw( m_skin, SurfaceE::PLAIN, MatrixMultiply( MatrixMultiply( MatrixScale( 1.0f, 1.0f, len ), MatrixTranslate( 0.0f, 0.0f, -SkiTail + 0.03f ) ), ski ),
                    skinCol );
        }
        if ( p.m_strip[k] && !r.inShadowPass() )
        {
            // A ripped skin: a thin strip between its two ends.
            const Vector3 a = p.m_stripA[k], b = p.m_stripB[k];
            const Vector3 d = b - a;
            const float   l = Vector3Length( d );
            if ( l > 0.02f )
            {
                const Quaternion q = QuaternionFromVector3ToVector3( { 0.0f, 0.0f, 1.0f }, d / l );
                const Vector3    c = ( a + b ) * 0.5f;
                const Matrix     t = MatrixMultiply( MatrixMultiply( MatrixScale( 0.06f, 0.006f, l ), QuaternionToMatrix( q ) ), MatrixTranslate( c.x, c.y, c.z ) );
                r.draw( m_box, SurfaceE::PLAIN, MatrixMultiply( t, p.m_world ), skinCol );
            }
        }
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( p.m_pole[k], p.m_world ), poleCol );
    }
}

}   // namespace coldgold
