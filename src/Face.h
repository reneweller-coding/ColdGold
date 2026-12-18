/**
 * @file Face.h
 * @brief The athletes' faces up close and who they are in the frame: eyes that look and blink, brows in the hair's
 *        colour, and a height and a build of their own, all decided by the name, so an athlete looks the same at
 *        every venue, on the podium and in the replay.
 *
 * The Quaternius bodies carry their eyes and brows as small meshes on the head bone. Here the eyes are split into a
 * left and a right one, so each can turn about its own middle towards what the athlete looks at; a lid, a shell of
 * the face's own skin a little larger than the eyeball, sweeps down over it now and then (a blink every few seconds,
 * now and then a double one). The brows take the hair's colour (seven from black to red), the eyes keep their brown.
 * The build widens or slims the trunk and the limbs across their bones (the joints stay where they are, so whatever
 * the sport sets in the hands or under the feet still fits); the height scales the whole athlete about the feet.
 * The crowd is left as it is: it has its own kit (CrowdKit.cpp).
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <string>
#include <vector>

namespace coldgold
{

class Renderer;
class SkinModel;

/** @brief Who an athlete is in the face and the frame: decided by the name, the same every time. */
struct LooksS
{
    float    m_height = 1.0f;   ///< the whole figure's scale about the feet (0.94 .. 1.06)
    float    m_build = 1.0f;    ///< the trunk's and the limbs' girth across their bones (0.90 .. 1.12)
    int      m_hair = 1;        ///< the hair's and the brows' colour (hairColor())
    unsigned m_seed = 0;        ///< the blinks' rhythm and the glances
};

/**
 * @brief An athlete's looks from the name (and the body: women are a little shorter on average, men a little broader).
 * @param[in] name    the shown name ("" gives the plain looks: height and build 1)
 * @param[in] female  the body
 * @return the looks
 */
LooksS looksOf( const std::string &name, bool female );

/**
 * @param[in] i  a looks' hair (LooksS::m_hair)
 * @return its colour (black, dark brown, brown, light brown, dark blond, blond, red)
 */
Color hairColor( int i );

/**
 * @brief How far the lids are down at a time: a blink every three to six seconds (fast down, a moment shut, a little
 *        slower up), now and then two in a row.
 * @param[in] time  seconds (any clock that runs on)
 * @param[in] seed  the looks' seed
 * @return 0 open .. 1 shut
 */
float blinkAt( float time, unsigned seed );

/**
 * @brief Draws the face's parts on a skinned body: the eyes turned towards a point, the lids in their blink, the
 *        brows in the hair's colour. Draw the body itself (its biggest mesh) as before; this skips the shadow pass.
 * @param[in,out] r      the renderer (its suit set as for the body: the lids take the skin from the body's texture)
 * @param[in]     m      the body
 * @param[in]     bones  this frame's skin matrices
 * @param[in]     count  how many
 * @param[in]     world  the body's model matrix (as for the body)
 * @param[in]     looks  the athlete's looks
 * @param[in]     time   seconds on any running clock (the blinks; below 0: the renderer's clock)
 * @param[in]     gaze   where the eyes look in the world (null: straight ahead of the head)
 */
void drawFace( Renderer &r, const SkinModel &m, const Matrix *bones, int count, const Matrix &world,
               const LooksS &looks, float time = -1.0f, const Vector3 *gaze = nullptr );

/**
 * @brief Puts the build onto a frame's skin matrices: the trunk and the limbs widened or slimmed across their bones
 *        about their own axes in the rest pose; the head, the hands and the feet keep their size.
 * @param[in]     m      the body
 * @param[in,out] bones  the skin matrices from SkinModel::skin()
 * @param[in]     looks  the athlete's looks (its height is not applied here: see heightAbout())
 */
void applyBuild( const SkinModel &m, std::vector<Matrix> &bones, const LooksS &looks );

/**
 * @brief A frame's skin matrices with the build on them, for drawing (the pose's own stay as they are).
 * @param[in] m      the body
 * @param[in] bones  the skin matrices
 * @param[in] looks  the athlete's looks
 * @return @p bones itself where the build is plain, else a copy with it (good until the next call on this thread)
 */
const std::vector<Matrix> &withBuild( const SkinModel &m, const std::vector<Matrix> &bones, const LooksS &looks );

/**
 * @brief The height as a model matrix: the athlete scaled about a point of its own frame (the feet, the skis' sole).
 * @param[in] world  the athlete's model matrix
 * @param[in] looks  the looks
 * @param[in] feet   the point that stays (the model's space)
 * @return the model matrix with the height in it (the gear drawn with it scales along)
 */
Matrix heightAbout( const Matrix &world, const LooksS &looks, Vector3 feet = { 0.0f, 0.0f, 0.0f } );

/**
 * @brief Finds and makes a body's face ahead (with the figure: the first frame that shows it does not wait for the
 *        texture's read-back and the brows' colours).
 * @param[in] m  the body
 */
void prepareFace( const SkinModel &m );

/** @brief Frees the faces' meshes and textures (with the figure). */
void unloadFaces();

}   // namespace coldgold
