/**
 * @file Gear.cpp
 * @brief The athletes' small gear: goggles, visors, poles, boots and bindings.
 * @author Rene Weller
 */
#include "Gear.h"

#include "MathUtil.h"
#include "MeshBuilder.h"

namespace coldgold
{

namespace
{

/** @brief A point round the helmet's middle: a angle from the front (+z) towards +x, at a height and a radius. */
Vector3 around( float a, float y, float r )
{
    return { std::sin( a ) * r, y, std::cos( a ) * r };
}

/**
 * @brief A strip round the helmet's front between two heights, each column's corners from a function, the faces
 *        turned out; the colours may differ at the top and the bottom (a lens's coating).
 * @param[in,out] mb      the builder
 * @param[in]     a0      the first angle
 * @param[in]     a1      the last
 * @param[in]     n       columns
 * @param[in]     low     (angle) -> the lower corner
 * @param[in]     high    (angle) -> the upper corner
 * @param[in]     bottom  the colour at the bottom
 * @param[in]     top     ... at the top
 */
template <class Low, class High>
void band( MeshBuilder &mb, float a0, float a1, int n, Low low, High high, Color bottom, Color top )
{
    for ( int i = 0; i < n; ++i )
    {
        const float   u0 = lerpf( a0, a1, static_cast<float>( i ) / n ), u1 = lerpf( a0, a1, static_cast<float>( i + 1 ) / n );
        const Vector3 p[4] = { low( u0 ), low( u1 ), high( u1 ), high( u0 ) };
        const Vector3 out0 = Vector3Normalize( Vector3{ std::sin( u0 ), 0.15f, std::cos( u0 ) } );
        const Vector3 out1 = Vector3Normalize( Vector3{ std::sin( u1 ), 0.15f, std::cos( u1 ) } );
        // Counter-clockwise seen from outside: the angle runs towards +x, which is on the right of one looking at
        // the helmet's front (and on his right too behind it, looking at its back).
        mb.vertex( p[0], out0, bottom );
        mb.vertex( p[1], out1, bottom );
        mb.vertex( p[2], out1, top );
        mb.vertex( p[0], out0, bottom );
        mb.vertex( p[2], out1, top );
        mb.vertex( p[3], out0, top );
    }
}


// The head gear's measures, in the helmet's frame (its middle 10 cm over the head bone and 1 cm in front of it, the head's
// axes), for the Quaternius heads: the eyes at that middle's height and 7 cm in front of it, the crown 11 cm over it, the
// back of the head 10 cm behind it, the face 10 cm in front of it, the ears 9 cm to the sides.
constexpr float ShellY = -0.004f, ShellZ = -0.010f;                    ///< the helmet shell's middle
constexpr float ShellX = 0.102f, ShellH = 0.130f, ShellD = 0.122f;     ///< ... its half width, height and depth
constexpr float EyeY = 0.0f;                                           ///< between the eyes
constexpr float StrapZ = -0.0135f, StrapX = 0.108f, StrapD = 0.1235f;  ///< the goggles' plan: an ellipse round the head

/** @brief A point on the goggles' plan ellipse (scaled out by s): an angle from the front towards +x, a height. */
Vector3 onPlan( float a, float y, float s )
{
    return { StrapX * s * std::sin( a ), y, StrapZ + StrapD * s * std::cos( a ) };
}

/** @brief Its outward normal (a little up: the shell curves). */
Vector3 planNormal( float a )
{
    return Vector3Normalize( Vector3{ std::sin( a ) / StrapX, 0.12f, std::cos( a ) / StrapD } );
}

/**
 * @brief A strip round the head on the goggles' plan between two heights (each column's corners from a function:
 *        height, how far out), the faces turned out, the colours differing at the top and the bottom.
 */
template <class Low, class High>
void plan( MeshBuilder &mb, float a0, float a1, int n, Low low, High high, Color bottom, Color top )
{
    for ( int i = 0; i < n; ++i )
    {
        const float    u0 = lerpf( a0, a1, static_cast<float>( i ) / n ), u1 = lerpf( a0, a1, static_cast<float>( i + 1 ) / n );
        const Vector2  l0 = low( u0 ), l1 = low( u1 ), h0 = high( u0 ), h1 = high( u1 );
        const Vector3  p[4] = { onPlan( u0, l0.x, l0.y ), onPlan( u1, l1.x, l1.y ), onPlan( u1, h1.x, h1.y ),
                                onPlan( u0, h0.x, h0.y ) };
        const Vector3 n0 = planNormal( u0 ), n1 = planNormal( u1 );
        mb.vertex( p[0], n0, bottom );
        mb.vertex( p[1], n1, bottom );
        mb.vertex( p[2], n1, top );
        mb.vertex( p[0], n0, bottom );
        mb.vertex( p[2], n1, top );
        mb.vertex( p[3], n0, top );
    }
}

}   // namespace

Color lensColor( int i )
{
    static const Color Lens[6] = { { 236, 140, 40, 255 }, { 70, 150, 236, 255 }, { 236, 196, 70, 255 },
                                   { 220, 60, 60, 255 },  { 80, 200, 140, 255 }, { 170, 100, 230, 255 } };
    return Lens[( i % 6 + 6 ) % 6];
}

Mesh gearGoggles( float radius )
{
    MeshBuilder mb;
    // (The radius is the old round helmet's; the athletes' heads are all one size now, only a bare head's goggles sit a
    // hair closer.)
    const float sc = radius < 0.125f ? 0.985f : 1.0f;
    const Color frame = { 22, 22, 26, 255 }, rim = { 34, 34, 40, 255 }, strap = { 70, 70, 78, 255 };
    const Color lensTop = { 255, 255, 255, 255 }, lensMid = { 196, 196, 200, 255 }, lensLow = { 84, 84, 92, 255 };
    // The lower edge rises over the nose in the middle.
    auto bottom = [&]( float a, float lift ) { return EyeY - 0.034f + lift + 0.020f * std::max( 0.0f, 1.0f - std::fabs( a ) / 0.30f ); };
    const float top = EyeY + 0.028f;
    // The frame: a band from temple to temple, its ends tapering into the strap (a thin band right round the back).
    auto taper = []( float a ) { return smooth01( ( std::fabs( a ) - 0.95f ) / 0.22f ); };
    constexpr float StrapLow = -0.012f, StrapHigh = 0.020f;
    plan( mb, -1.17f, 1.17f, 20,
          [&]( float a ) { return Vector2{ lerpf( bottom( a, -0.006f ), StrapLow, taper( a ) ), sc * 1.0f }; },
          [&]( float a ) { return Vector2{ lerpf( top + 0.008f, StrapHigh, taper( a ) ), sc * 1.0f }; }, frame, frame );
    // The lens a little in front of it: a bright sheen along its top, the colour, deep and dark below.
    auto lens = [&]( float a, float t ) { return Vector2{ lerpf( bottom( a, 0.004f ), top, t ), sc * 1.034f }; };
    plan( mb, -0.97f, 0.97f, 18, [&]( float a ) { return lens( a, 0.0f ); }, [&]( float a ) { return lens( a, 0.62f ); },
          lensLow, lensMid );
    plan( mb, -0.97f, 0.97f, 18, [&]( float a ) { return lens( a, 0.62f ); }, [&]( float a ) { return lens( a, 1.0f ); },
          lensMid, lensTop );
    // The frame's lips along the lens's top (the vents) and its bottom.
    plan( mb, -1.0f, 1.0f, 18, [&]( float ) { return Vector2{ top - 0.001f, sc * 1.036f }; },
          [&]( float ) { return Vector2{ top + 0.006f, sc * 1.036f }; }, rim, rim );
    plan( mb, -1.0f, 1.0f, 18, [&]( float a ) { return Vector2{ bottom( a, -0.004f ), sc * 1.036f }; },
          [&]( float a ) { return Vector2{ bottom( a, 0.004f ), sc * 1.036f }; }, rim, rim );
    // The strap round the back of the head, a lighter line along its middle.
    plan( mb, 1.17f, 2.0f * Pi - 1.17f, 18, [&]( float ) { return Vector2{ StrapLow, sc * 1.0f }; },
          [&]( float ) { return Vector2{ StrapHigh, sc * 1.0f }; }, strap, strap );
    plan( mb, 1.17f, 2.0f * Pi - 1.17f, 18, [&]( float ) { return Vector2{ 0.0f, sc * 1.004f }; },
          [&]( float ) { return Vector2{ 0.006f, sc * 1.004f }; }, lensTop, lensTop );
    return mb.build();
}

Mesh gearHelmet()
{
    MeshBuilder mb;
    const Color shell = { 255, 255, 255, 255 }, lining = { 46, 46, 52, 255 }, strap = { 30, 30, 34, 255 };
    // The lower edge of the shell by the angle from the front: over the brow at the front, down to the ears at the
    // sides (the ear flaps), lower still at the nape.
    auto rim = []( float yaw )
    {
        const float a = std::fabs( yaw );
        const float front = 0.051f, ears = -0.034f, nape = -0.064f;
        if ( a < 0.62f ) return front;
        if ( a < 1.48f ) return lerpf( front, ears, smooth01( ( a - 0.62f ) / 0.86f ) );
        return lerpf( ears, nape, smooth01( ( a - 1.48f ) / 1.66f ) );
    };
    constexpr int Yaws = 48, Rows = 14;
    auto point = [&]( float yaw, float lat, float grow )
    {
        // On the ellipsoid: latitude 0 at its middle height, up to pi / 2 at the crown.
        return Vector3{ ( ShellX + grow ) * std::cos( lat ) * std::sin( yaw ), ShellY + ( ShellH + grow ) * std::sin( lat ),
                        ShellZ + ( ShellD + grow ) * std::cos( lat ) * std::cos( yaw ) };
    };
    auto normal = [&]( float yaw, float lat )
    {
        return Vector3Normalize( Vector3{ std::cos( lat ) * std::sin( yaw ) / ShellX, std::sin( lat ) / ShellH,
                                          std::cos( lat ) * std::cos( yaw ) / ShellD } );
    };
    for ( int i = 0; i < Yaws; ++i )
    {
        const float y0 = -Pi + 2.0f * Pi * static_cast<float>( i ) / Yaws, y1 = -Pi + 2.0f * Pi * static_cast<float>( i + 1 ) / Yaws;
        const float l0 = std::asin( clampf( ( rim( y0 ) - ShellY ) / ShellH, -1.0f, 1.0f ) );
        const float l1 = std::asin( clampf( ( rim( y1 ) - ShellY ) / ShellH, -1.0f, 1.0f ) );
        for ( int j = 0; j < Rows; ++j )
        {
            const float t0 = static_cast<float>( j ) / Rows, t1 = static_cast<float>( j + 1 ) / Rows;
            // (Rows nearer the crown a little finer by squaring: the shell curves most there.)
            const float la0 = lerpf( l0, 0.5f * Pi, t0 ), la1 = lerpf( l0, 0.5f * Pi, t1);
            const float lb0 = lerpf( l1, 0.5f * Pi, t0 ), lb1 = lerpf( l1, 0.5f * Pi, t1 );
            // Outside: counter-clockwise seen from outside (the yaw runs towards +x, to the right seen from the front).
            const Vector3 a = point( y0, la0, 0.0f ), b = point( y1, lb0, 0.0f ), c = point( y1, lb1, 0.0f ), d = point( y0, la1, 0.0f );
            mb.vertex( a, normal( y0, la0 ), shell );
            mb.vertex( b, normal( y1, lb0 ), shell );
            mb.vertex( c, normal( y1, lb1 ), shell );
            mb.vertex( a, normal( y0, la0 ), shell );
            mb.vertex( c, normal( y1, lb1 ), shell );
            mb.vertex( d, normal( y0, la1 ), shell );
            // Inside, 7 mm in: the lining, seen from the face's opening and from under.
            const Vector3 ia = point( y0, la0, -0.007f ), ib = point( y1, lb0, -0.007f ), ic = point( y1, lb1, -0.007f ),
                          id = point( y0, la1, -0.007f );
            const Vector3 na = Vector3Negate( normal( y0, la0 ) ), nb = Vector3Negate( normal( y1, lb0 ) ),
                          nc = Vector3Negate( normal( y1, lb1 ) ), nd = Vector3Negate( normal( y0, la1 ) );
            mb.vertex( ia, na, lining );
            mb.vertex( ic, nc, lining );
            mb.vertex( ib, nb, lining );
            mb.vertex( ia, na, lining );
            mb.vertex( id, nd, lining );
            mb.vertex( ic, nc, lining );
        }
        // The lower edge: a thin rim from the outside to the lining.
        const Vector3 o0 = point( y0, l0, 0.0f ), o1 = point( y1, l1, 0.0f ), i0 = point( y0, l0, -0.007f ), i1 = point( y1, l1, -0.007f );
        const Vector3 down = { 0.0f, -1.0f, 0.0f };
        mb.vertex( o0, down, shell );
        mb.vertex( i0, down, shell );
        mb.vertex( i1, down, shell );
        mb.vertex( o0, down, shell );
        mb.vertex( i1, down, shell );
        mb.vertex( o1, down, shell );
    }
    // The chin strap: from the ear flaps down the cheeks and under the chin.
    for ( float side : { -1.0f, 1.0f } )
    {
        const Vector3 p0 = { side * 0.093f, -0.030f, -0.030f }, p1 = { side * 0.072f, -0.085f, 0.008f },
                      p2 = { side * 0.040f, -0.118f, 0.040f }, p3 = { 0.0f, -0.124f, 0.046f };
        mb.tube( p0, p1, 0.0045f, 5, strap );
        mb.tube( p1, p2, 0.0045f, 5, strap );
        mb.tube( p2, p3, 0.0045f, 5, strap );
    }
    return mb.build();
}

Matrix gogglesLift( float up )
{
    // Turned up about the helmet's middle: from over the eyes (some 15 degrees below its middle) to its front, above
    // the brow; the strap goes round lower at the back.
    // (A little forward first: the lens must clear the shell's front where it comes to lie on it.)
    const float u = clampf( up, 0.0f, 1.0f );
    return MatrixMultiply( MatrixTranslate( 0.0f, 0.0f, 0.014f * u ), MatrixRotateX( -0.62f * u ) );
}

Matrix gogglesOn( const Matrix &gogglesAt, float up )
{
    return MatrixMultiply( MatrixMultiply( gogglesLift( up ), MatrixTranslate( 0.0f, 0.02f, -0.115f ) ), gogglesAt );
}

Mesh gearVisor()
{
    MeshBuilder mb;
    const Color smoke = { 34, 38, 48, 255 }, gleam = { 150, 160, 178, 255 }, hinge = { 26, 26, 30, 255 };
    // The shield from temple to temple, standing a little off the shell and flaring at its lower edge.
    band( mb, -1.30f, 1.30f, 18, []( float a ) { return around( a, -0.088f, 0.152f - 0.004f * std::fabs( a ) ); },
          []( float a ) { return around( a, 0.030f, 0.143f ); }, smoke, smoke );
    // Its upper edge catching the light, and the lower one's lip.
    band( mb, -1.30f, 1.30f, 18, []( float a ) { return around( a, 0.030f, 0.1435f ); },
          []( float a ) { return around( a, 0.040f, 0.1405f ); }, gleam, gleam );
    band( mb, -1.30f, 1.30f, 18, []( float a ) { return around( a, -0.094f, 0.1545f - 0.004f * std::fabs( a ) ); },
          []( float a ) { return around( a, -0.086f, 0.1525f - 0.004f * std::fabs( a ) ); }, hinge, hinge );
    // The hinges: small round plates on the shell at the temples.
    for ( float side : { -1.0f, 1.0f } )
    {
        const float   a = side * 1.36f;
        const Vector3 out = { std::sin( a ), 0.0f, std::cos( a ) };
        mb.tube( out * 0.134f + Vector3{ 0.0f, -0.025f, 0.0f }, out * 0.147f + Vector3{ 0.0f, -0.025f, 0.0f }, 0.016f, 8, hinge );
    }
    return mb.build();
}

Mesh gearPole( float length, float basket, Color shaft )
{
    MeshBuilder mb;
    const Color grip = { 28, 28, 32, 255 }, strap = { 46, 46, 52, 255 }, steel = { 170, 174, 182, 255 };
    // The grip: a moulded handle, thicker at its top (the knob the palm rests on), the finger ridges below.
    mb.frustum( { 0.0f, -0.16f, 0.0f }, 0.13f, 0.014f, 0.019f, 8, grip, grip );
    mb.frustum( { 0.0f, -0.03f, 0.0f }, 0.03f, 0.020f, 0.015f, 8, grip, grip, true );
    for ( int i = 0; i < 3; ++i ) mb.tube( { 0.0f, -0.07f - 0.025f * i, 0.0f }, { 0.0f, -0.075f - 0.025f * i, 0.0f }, 0.0175f, 8, grip );
    // The strap: a flat loop out of the top of the grip, hanging round the wrist.
    for ( float side : { -1.0f, 1.0f } )
        mb.box( { side * 0.022f, -0.035f, 0.0f }, { 0.004f, 0.0f, 0.0f }, { 0.0f, 0.045f, 0.0f }, { 0.0f, 0.0f, 0.009f }, strap );
    mb.box( { 0.0f, -0.08f, 0.0f }, { 0.026f, 0.0f, 0.0f }, { 0.0f, 0.004f, 0.0f }, { 0.0f, 0.0f, 0.009f }, strap );
    // The shaft, tapering towards the tip, the steel tip.
    mb.frustum( { 0.0f, -length + 0.03f, 0.0f }, length - 0.19f, 0.0065f, 0.0095f, 6, shaft, shaft );
    mb.frustum( { 0.0f, -length, 0.0f }, 0.03f, 0.002f, 0.006f, 6, steel, steel );
    // The basket a hand above the tip: a dark disc with a raised hub.
    if ( basket > 0.0f )
    {
        mb.frustum( { 0.0f, -length + 0.085f, 0.0f }, 0.012f, basket, basket * 0.92f, 12, grip, grip, true );
        mb.frustum( { 0.0f, -length + 0.085f, 0.0f }, 0.03f, 0.014f, 0.009f, 8, grip, grip, true );
    }
    return mb.build();
}

void addBinding( MeshBuilder &mb, Vector3 at, float half, float height, BindingE kind, Color color )
{
    const Color plate = { 40, 40, 46, 255 }, metal = { 170, 174, 182, 255 }, dark = { 26, 26, 30, 255 };
    auto        box = [&]( float x, float y, float z, float hx, float hy, float hz, Color c )
    { mb.box( at + Vector3{ x, y, z }, { hx, 0, 0 }, { 0, hy, 0 }, { 0, 0, hz }, c ); };
    if ( kind == BindingE::NORDIC )
    {
        // The guide rib under the boot, the bar and its housing at the toe.
        box( 0.0f, 0.5f * height, -0.02f, 0.028f, 0.5f * height, half * 0.85f, plate );
        box( 0.0f, 0.6f * height, half - 0.02f, 0.036f, 0.6f * height, 0.035f, color );
        box( 0.0f, 1.15f * height, half - 0.045f, 0.038f, 0.006f, 0.008f, metal );
        return;
    }
    if ( kind == BindingE::JUMP )
    {
        // A low plate, the toe piece over the front of the boot, the wedge under the heel, the heel's cable round
        // the back of the boot to the toe piece.
        box( 0.0f, 0.35f * height, -0.02f, 0.034f, 0.35f * height, half * 0.92f, plate );
        box( 0.0f, 0.85f * height, half - 0.035f, 0.038f, 0.45f * height, 0.045f, color );
        box( 0.0f, 0.95f * height, -half + 0.05f, 0.03f, 0.25f * height, 0.04f, dark );
        for ( float side : { -1.0f, 1.0f } )
            mb.tube( at + Vector3{ side * 0.040f, 1.1f * height, half - 0.07f }, at + Vector3{ side * 0.040f, 1.7f * height, -half + 0.02f },
                     0.004f, 4, metal );
        mb.tube( at + Vector3{ -0.040f, 1.7f * height, -half + 0.02f }, at + Vector3{ 0.040f, 1.7f * height, -half + 0.02f }, 0.004f, 4, metal );
        return;
    }
    // Alpine: the plate under the boot, the toe piece's housing and its jaw over the boot's toe, the heel piece and
    // its lever, the brakes' arms folded along the ski beside the heel.
    box( 0.0f, 0.45f * height, -0.02f, 0.036f, 0.45f * height, half * 0.95f, plate );
    box( 0.0f, 0.75f * height, half + 0.01f, 0.036f, 0.75f * height, 0.04f, color );
    box( 0.0f, 1.45f * height, half - 0.025f, 0.03f, 0.15f * height, 0.022f, dark );
    box( 0.0f, 0.85f * height, -half - 0.02f, 0.037f, 0.85f * height, 0.045f, color );
    box( 0.0f, 1.55f * height, -half + 0.012f, 0.031f, 0.15f * height, 0.02f, dark );
    box( 0.0f, 1.25f * height, -half - 0.07f, 0.016f, 0.10f * height, 0.03f, metal );
    for ( float side : { -1.0f, 1.0f } )
        mb.tube( at + Vector3{ side * 0.042f, 0.5f * height, -half - 0.01f }, at + Vector3{ side * 0.046f, 0.25f * height, -half + 0.12f },
                 0.004f, 4, metal );
}

}   // namespace coldgold
