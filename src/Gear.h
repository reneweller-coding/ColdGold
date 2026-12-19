/**
 * @file Gear.h
 * @brief The athletes' small gear, shared by the sports: goggles (down over the eyes in the race, pushed up onto the
 *        helmet or the cap after it), the sliding sports' visors, ski poles with their grips, straps and baskets, the
 *        skis' bindings.
 *
 * Each piece is a mesh in its own frame, as the sports place it: the goggles and the visor in the helmet's (its middle
 * at the origin, y up, z forward, a shell of 0.135 m), a pole from its grip down -y, a binding added to a ski's own
 * mesh as it is built. Colours are baked in where they
 * stay (black frames, steel, rubber); what a sport tints (the goggles' lens) is white in the mesh.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

namespace coldgold
{

class MeshBuilder;

/** @brief The goggles' lenses: the mirrored colours of the field (orange, blue, gold, red, green, violet). */
Color lensColor( int i );

/**
 * @brief Goggles round the front of a helmet: a curved double lens (white, tinted when drawn: lighter at its top like
 *        a mirror coating) in a black frame with a notch for the nose, the vents along its top, a strap round the back.
 * @param[in] radius  the helmet's radius it sits on (0.135 the figures' helmet; a bare head or a cap: 0.115)
 * @return the mesh (in the helmet's frame)
 */
Mesh gearGoggles( float radius = 0.135f );

/**
 * @brief A racing helmet that fits the bodies' heads: a hard shell over the skull from the brow to the nape, the ear
 *        flaps down at the sides, the face open, a lining and a chin strap. White (tinted when drawn; the shader's helmet
 *        paints its stripe and a nation's flashes by where a point of it lies).
 * @return the mesh (in the helmet's frame: the middle 10 cm over the head bone and 1 cm before it, the head's axes)
 */
Mesh gearHelmet();

/**
 * @brief The goggles' lift on the helmet: turned up about its middle from over the eyes onto its front.
 * @param[in] up  0 down over the eyes .. 1 up on the helmet
 * @return a matrix to put in front of the goggles' frame on the helmet
 */
Matrix gogglesLift( float up );

/**
 * @brief Where gearGoggles() go for a sport's goggles' frame (the old box's: its middle a little in front of and below
 *        the helmet's middle), lifted.
 * @param[in] gogglesAt  the sport's goggles' frame (the helmet's axes, at centre + forward 0.115 - up 0.02)
 * @param[in] up         0 down over the eyes .. 1 up on the helmet
 * @return the goggles' model matrix (before the athlete's world)
 */
Matrix gogglesOn( const Matrix &gogglesAt, float up );

/**
 * @brief The bob's, the luge's and the skeleton's visor: a smoked shield curved round the front of the helmet from
 *        temple to temple, its upper edge catching the light, the hinges at the sides.
 * @return the mesh (in the helmet's frame)
 */
Mesh gearVisor();

/**
 * @brief A ski pole: the shaft (tinted), a moulded grip with a strap loop, the tip and a basket.
 * @param[in] length  from the top of the grip to the tip (m)
 * @param[in] basket  the basket's radius (an alpine pole 0.045, a cross-country pole's small one 0.03)
 * @param[in] shaft   the shaft's colour
 * @return the mesh (the grip's top at the origin, the pole down -y)
 */
Mesh gearPole( float length, float basket, Color shaft );

/** @brief The kinds of ski binding. */
enum class BindingE
{
    ALPINE,   ///< toe and heel pieces on a raised plate, the brakes' arms beside the heel (alpine, ski cross, freestyle)
    JUMP,     ///< a ski jumping binding: the toe piece far forward, the heel free on its cable, a wedge under it
    NORDIC    ///< a cross-country binding: a short bar at the toe, the guide rib under the boot
};

/**
 * @brief Adds a binding to a ski being built: the plate under the boot (dark, the boot's sole on it) and the pieces
 *        that hold it.
 * @param[in,out] mb      the ski's builder
 * @param[in]     at      the plate's middle at the ski's top (the ski's frame: x across, y up, z to the tip)
 * @param[in]     half    half the plate's length (the boot's ends: the toe at +half, the heel at -half)
 * @param[in]     height  the plate's height over the ski (where the boot's sole stands)
 * @param[in]     kind    the binding
 * @param[in]     color   the pieces' colour
 */
void addBinding( MeshBuilder &mb, Vector3 at, float half, float height, BindingE kind,
                 Color color = { 200, 36, 44, 255 } );

}   // namespace coldgold
