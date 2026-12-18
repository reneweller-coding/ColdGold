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
    const float k = radius / 0.135f;
    const Color frame = { 22, 22, 26, 255 }, rim = { 34, 34, 40, 255 }, strap = { 70, 70, 78, 255 };
    const Color lensTop = { 255, 255, 255, 255 }, lensMid = { 196, 196, 200, 255 }, lensLow = { 84, 84, 92, 255 };
    // The lower edge rises over the nose in the middle.
    auto bottom = [&]( float a, float lift ) { return k * ( -0.072f + lift + 0.020f * std::max( 0.0f, 1.0f - std::fabs( a ) / 0.30f ) ); };
    // The frame: a band from temple to temple, wider at its top (over the brow), its lower edge over the nose.
    band( mb, -1.18f, 1.18f, 16, [&]( float a ) { return around( a, bottom( a, 0.0f ), k * 0.128f ); },
          [&]( float a ) { return around( a, -0.002f * k, k * 0.140f ); }, frame, frame );
    // The lens a little in front of it, mirrored: a bright sheen along its top, the colour, deep and dark below.
    auto lens = [&]( float a, float t )
    {
        const float y = lerpf( bottom( a, 0.007f ), -0.011f * k, t );
        return around( a, y, k * lerpf( 0.1335f, 0.1445f, t ) );
    };
    band( mb, -0.98f, 0.98f, 16, [&]( float a ) { return lens( a, 0.0f ); }, [&]( float a ) { return lens( a, 0.62f ); },
          lensLow, lensMid );
    band( mb, -0.98f, 0.98f, 16, [&]( float a ) { return lens( a, 0.62f ); }, [&]( float a ) { return lens( a, 1.0f ); },
          lensMid, lensTop );
    // The frame's lips round the lens: along its top (the vents), along its bottom, and its ends at the temples.
    band( mb, -1.04f, 1.04f, 16, [&]( float a ) { return around( a, -0.012f * k, k * 0.1462f ); },
          [&]( float a ) { return around( a, -0.001f * k, k * 0.1465f ); }, rim, rim );
    band( mb, -1.04f, 1.04f, 16, [&]( float a ) { return around( a, bottom( a, -0.002f ), k * 0.1325f ); },
          [&]( float a ) { return around( a, bottom( a, 0.008f ), k * 0.1345f ); }, rim, rim );
    for ( float side : { -1.0f, 1.0f } )
    {
        const float a0 = side > 0.0f ? 0.96f : -1.04f, a1 = a0 + 0.08f;
        band( mb, a0, a1, 1, [&]( float a ) { return around( a, bottom( a, -0.002f ), k * 0.1345f ); },
              [&]( float a ) { return around( a, -0.001f * k, k * 0.1465f ); }, rim, rim );
    }
    // The strap round the back of the helmet, a lighter line along its middle.
    band( mb, 1.18f, 2.0f * Pi - 1.18f, 16, [&]( float a ) { return around( a, -0.050f * k, k * 0.1375f ); },
          [&]( float a ) { return around( a, -0.022f * k, k * 0.1375f ); }, strap, strap );
    band( mb, 1.18f, 2.0f * Pi - 1.18f, 16, [&]( float a ) { return around( a, -0.039f * k, k * 0.1385f ); },
          [&]( float a ) { return around( a, -0.033f * k, k * 0.1385f ); }, lensTop, lensTop );
    return mb.build();
}

Matrix gogglesLift( float up )
{
    // Turned up about the helmet's middle: from over the eyes (some 15 degrees below its middle) to its front, above
    // the brow; the strap goes round lower at the back.
    return MatrixRotateX( -0.82f * clampf( up, 0.0f, 1.0f ) );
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
