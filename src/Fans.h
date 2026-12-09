/**
 * @file Fans.h
 * @brief The fans in front of the crowd: the jumper's skinned bodies in winter clothes and bobble hats, standing about
 *        in their idle clip, cheering with their arms up, waving and jumping when a jump goes far.
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Renderer.h"

#include <vector>

namespace coldgold
{

/** @brief One fan. */
struct FanS
{
    Vector3             m_pos{};          ///< feet
    float               m_yaw = 0.0f;     ///< facing (rad about y; 0 looks along +z)
    int                 m_body = 0;       ///< 0 male, 1 female
    Color               m_jacket{};       ///< clothes
    Color               m_stripe{};       ///< second colour (scarf, stripe)
    Color               m_trousers{};     ///< legs
    Color               m_hat{};          ///< bobble hat
    float               m_phase = 0.0f;   ///< own rhythm
    float               m_clip = 0.0f;    ///< seconds into the idle clip
    float               m_zeal = 1.0f;    ///< how wildly this one cheers
    std::vector<Matrix> m_bones;          ///< skin matrices of this frame
    Matrix              m_hatAt{};        ///< the hat (model space)
    Matrix              m_bobbleAt{};     ///< its bobble
    bool                m_near = false;   ///< near enough to be drawn this frame
};

/** @brief All fans of a hill. */
/**
 * @brief How many fans move and are drawn at most (the nearest; the graphics options set it).
 * @param[in] count  at most so many
 */
void setFanBudget( int count );

class Fans
{
public:
    /**
     * @brief Places the fans.
     * @param[in] spots  where they stand (World::fanSpots())
     * @param[in] seed   their looks
     * @param[in] faceTo  what each looks at (empty: the hill, turned a little up it)
     */
    void build( const std::vector<Vector3> &spots, unsigned seed, const std::vector<Vector3> &faceTo = {} );

    /**
     * @brief Poses them.
     * @param[in] figure  the bodies and clips
     * @param[in] excite  the crowd's mood 0..1
     * @param[in] camera  where the camera is (far fans are not posed or drawn)
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float excite, Vector3 camera, float dt );

    /**
     * @brief Draws them.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /** @brief Frees the meshes. */
    void unload();

private:
    std::vector<FanS> m_fans;          ///< everybody
    Mesh              m_hat = {};      ///< a bobble hat (unit sphere)
    float             m_time = 0.0f;   ///< seconds
    float             m_excite = 0.0f; ///< the crowd's mood
};

}   // namespace coldgold
