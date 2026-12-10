/**
 * @file Props.cpp
 * @brief Spruces and spectators.
 * @author Rene Weller
 */
#include "Props.h"

namespace coldgold
{

namespace
{

/** @brief Jacket colours of the crowd. */
const Color Jackets[] = { { 200, 40, 40, 255 },  { 30, 80, 180, 255 },  { 240, 200, 40, 255 },
                          { 40, 40, 48, 255 },   { 230, 230, 235, 255 }, { 30, 140, 90, 255 },
                          { 230, 110, 30, 255 }, { 120, 40, 140, 255 }, { 90, 90, 96, 255 } };

}   // namespace

void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng )
{
    const float r = tall * rng.range( 0.24f, 0.30f );
    const Color green = mixColor( { 30, 54, 40, 255 }, { 46, 70, 50, 255 }, rng.uniform() );
    const Color snowy = mixColor( green, { 214, 222, 228, 255 }, rng.range( 0.45f, 0.75f ) );
    mb.setPivot( base );   // uv2: from the foot (SurfaceE::TREE sways the higher parts)
    mb.frustum( base, tall * 0.2f, tall * 0.035f, tall * 0.03f, 5, { 70, 52, 40, 255 }, { 70, 52, 40, 255 } );
    mb.frustum( base + Vector3{ 0, tall * 0.15f, 0 }, tall * 0.50f, r, 0.0f, 6, green, snowy );
    mb.frustum( base + Vector3{ 0, tall * 0.40f, 0 }, tall * 0.42f, r * 0.74f, 0.0f, 6, green, snowy );
    mb.frustum( base + Vector3{ 0, tall * 0.62f, 0 }, tall * 0.38f, r * 0.48f, 0.0f, 6, green, snowy );
    mb.clearPivot();
}

void addSpectator( MeshBuilder &mb, Vector3 feet, Rng &rng )
{
    const Color   jacket = Jackets[rng.below( 9 )];
    const Color   legs = scaleColor( Jackets[rng.below( 9 )], 0.55f );
    const Color   hat = rng.uniform() < 0.6f ? Jackets[rng.below( 9 )] : Color{ 214, 170, 140, 255 };
    const float   phase = rng.range( 0.0f, 6.28f );
    const float   tall = rng.range( 0.9f, 1.1f );
    const float   w = rng.range( 0.19f, 0.23f );
    const Vector2 body = { phase, 0.0f };
    mb.box( feet + Vector3{ 0, 0.40f * tall, 0 }, { w * 0.85f, 0, 0 }, { 0, 0.40f * tall, 0 }, { 0, 0, 0.12f }, legs,
            body );
    mb.box( feet + Vector3{ 0, 1.10f * tall, 0 }, { w, 0, 0 }, { 0, 0.32f * tall, 0 }, { 0, 0, 0.15f }, jacket, body );
    mb.box( feet + Vector3{ 0, 1.58f * tall, 0 }, { 0.11f, 0, 0 }, { 0, 0.13f, 0 }, { 0, 0, 0.11f }, hat, body );
    for ( int s = 0; s < 2; ++s )
    {
        const float   side = s == 0 ? 1.0f : -1.0f;
        const Vector3 shoulder = feet + Vector3{ side * ( w + 0.06f ), 1.38f * tall, 0 };
        mb.setPivot( shoulder );
        mb.box( shoulder + Vector3{ 0, -0.28f * tall, 0 }, { 0.055f, 0, 0 }, { 0, 0.28f * tall, 0 }, { 0, 0, 0.06f },
                jacket, { phase, s == 0 ? 1.0f : 2.0f } );
        mb.clearPivot();
    }
    if ( rng.uniform() < 0.06f )
    {
        const Color   f = Jackets[rng.below( 9 )];
        const Vector3 pole = feet + Vector3{ 0.25f, 0.9f, 0 };
        mb.box( pole + Vector3{ 0, 0.8f, 0 }, { 0.015f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.015f }, { 90, 70, 50, 255 },
                body );
        mb.setPivot( pole + Vector3{ 0, 1.6f, 0 } );
        mb.box( pole + Vector3{ 0.45f, 1.35f, 0 }, { 0.45f, 0, 0 }, { 0, 0.25f, 0 }, { 0, 0, 0.01f }, f, { phase, 3.0f } );
        mb.clearPivot();
    }
}

}   // namespace coldgold
