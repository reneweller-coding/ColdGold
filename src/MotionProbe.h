/**
 * @file MotionProbe.h
 * @brief The motion test bench: with COLDGOLD_BENCH=FILE.csv set, the joints of the figure in the picture are written
 *        down every frame, whatever sport draws it, and the camera goes round it: behind, left, in front, right.
 *        tools/motion_bench.py runs the sports with it, measures the knees, the feet and the jerks and makes a sheet.
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

namespace coldgold
{

class SkinModel;

/** @return the bench is running (COLDGOLD_BENCH) */
bool benchOn();

/**
 * @brief A body has been loaded: its meshes are known to the bench from now on.
 * @param[in] model  the body (it stays where it is)
 */
void benchKnow( const SkinModel *model );

/**
 * @brief A new frame: the figures of the last one are written down.
 * @param[in] dt    seconds since the last
 * @param[in] time  seconds since the start (the pictures' clock)
 */
void benchFrame( float dt, float time );

/**
 * @brief A figure is drawn (its first mesh counts, the others of the same bones are left out).
 * @param[in] mesh   one of its meshes
 * @param[in] bones  its skinning matrices
 * @param[in] count  how many
 * @param[in] world  where it stands
 */
void benchFigure( const Mesh &mesh, const Matrix *bones, int count, const Matrix &world );

/**
 * @brief The view a picture is drawn from while the bench runs.
 * @param[in] asked  the game's own camera (the figure nearest to its line of sight is the one looked at)
 * @return the camera beside the figure, or the game's when there is none
 */
Camera3D benchCamera( const Camera3D &asked );

/** @brief From where the next picture is taken. @param[in] view  0 behind, 1 left, 2 in front, 3 right */
void benchView( int view );

}   // namespace coldgold
