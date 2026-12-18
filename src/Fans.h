/**
 * @file Fans.h
 * @brief A venue's crowd: the fans in front and the spectators in the stands, all of them the jumper's skinned bodies
 *        in winter clothes - bobble hats, scarves, jackets with stripes, ski suits, now and then face paint, flags,
 *        banners, scarves held up, phones - standing about, chatting, phoning, clapping, cheering, jumping, filming,
 *        swinging flags; a Mexican wave runs through a stand now and then, and they go wild when a jump goes far, a
 *        time is the best or an athlete passes close by (react()).
 *
 * Near the camera they are full bodies (the medium mesh below 320 pixels), further off simplified ones (the lowest mesh
 * below 110 pixels, in shadow maps and in the half-size reflection), far away pictures, all drawn instanced from the
 * same baked animation (Crowd.h); the levels are chosen by the size on the screen and blend into each other.
 *
 * @author Rene Weller
 */
#pragma once

#include "Crowd.h"
#include "Figure.h"
#include "Props.h"
#include "Renderer.h"

#include <vector>

namespace coldgold
{

/**
 * @brief How many spectators the crowd draws as what (the graphics options set it): full bodies 24 / 40 / 80,
 *        simplified bodies 250 / 400 / 900 at most, the rest as pictures.
 * @param[in] level  0 low, 1 medium, 2 high
 */
void setCrowdLevel( int level );

/** @return the level set last (0 low .. 2 high; venues built later size their crowd by it) */
int crowdLevel();

/** @brief A venue's crowd. */
class Fans
{
public:
    Fans() = default;
    Fans( const Fans & ) = delete;
    Fans &operator=( const Fans & ) = delete;
    ~Fans();

    /**
     * @brief Places the crowd.
     * @param[in] spots   where the fans in front stand (livelier, flags more often)
     * @param[in] seed    their looks
     * @param[in] faceTo  what each fan looks at (empty: the hill, turned a little up it)
     * @param[in] stands  the spectators in the stands and along the course (addSpectator())
     */
    void build( const std::vector<Vector3> &spots, unsigned seed, const std::vector<Vector3> &faceTo = {},
                const std::vector<SpectatorS> &stands = {} );

    /**
     * @brief Moves them on: their clips, the wave, the levels for this camera.
     * @param[in] figure  the bodies and clips
     * @param[in] excite  the crowd's mood 0..1 (a quick rise sets them jumping)
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float excite, Vector3 camera, float dt );

    /**
     * @brief Those near a place cheer harder for a while (an athlete passing, a stone landing).
     * @param[in] where     the place
     * @param[in] strength  0 .. 1
     */
    void react( Vector3 where, float strength );

    /**
     * @brief A Mexican wave through every stand now (a record, a close decision): it starts within a second, also
     *        while the crowd cheers anyway, and runs round once.
     */
    void wave();

    /**
     * @brief Draws them (in the shadow pass their shadows, in the mirror pass their reflection).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /** @brief Frees everything. */
    void unload();

private:
    /** @brief One spectator. */
    struct FanS
    {
        Vector3    m_pos{};                        ///< feet
        float      m_yaw = 0.0f;                   ///< facing
        CrowdLookS m_look;                         ///< clothes and things
        float      m_lookA[4] = {};                ///< ... packed for the instances
        float      m_lookB[2] = {};                ///< ... skin, style
        float      m_phase = 0.0f;                 ///< own offset into the clips (s)
        float      m_zeal = 1.0f;                  ///< how wildly this one cheers
        float      m_threshold = 0.4f;             ///< the mood from which on it cheers
        CrowdClipE m_calm = CrowdClipE::IDLE;      ///< its clip when calm
        CrowdClipE m_lively = CrowdClipE::CHEER;   ///< ... when cheering
        CrowdClipE m_clip = CrowdClipE::IDLE;      ///< playing
        CrowdClipE m_prev = CrowdClipE::IDLE;      ///< fading out
        float      m_fade = 1.0f;                  ///< 0 .. 1 through the crossfade
        float      m_prevTime = 0.0f;              ///< where the clip fading out stopped
        float      m_waveAt = -1.0f;               ///< when the Mexican wave reaches it (below 0: none)
        float      m_boost = 0.0f;                 ///< extra mood from react()
        float      m_lod = 2.0f;                   ///< the level: 0 full body, 1 simplified, 2 picture (between: both)
        int        m_level = 2;                    ///< ... the one it heads for by its size on the screen
        bool       m_front = false;                ///< a fan in front
        bool       m_cheering = false;             ///< cheering now (with some hysteresis)
    };

    /** @brief A stand for the wave: spectators in a row, their places along it. */
    struct StandS
    {
        std::vector<int>   m_members;        ///< the spectators
        std::vector<float> m_along;          ///< ... their places along it (m)
        float              m_from = 0.0f;    ///< its start (m)
        float              m_to = 0.0f;      ///< its end (m)
        float              m_next = 0.0f;    ///< when the next wave starts (s)
        float              m_until = 0.0f;   ///< when the one running ends (s)
    };

    /** @brief The instances' parts in one buffer. */
    enum SegmentE : int
    {
        NEAR_M = 0,   ///< full bodies, male
        NEAR_F,       ///< ... female
        MID_M,        ///< simplified bodies, male
        MID_F,        ///< ... female
        FAR,          ///< pictures
        SHADOW_M,     ///< the shadow map's bodies (simplified, no screen door), male
        SHADOW_F,     ///< ... female
        SHADOW_FAR,   ///< ... its pictures
        LOW_M,        ///< the simplified bodies far off (below LowPx), the lowest mesh, male
        LOW_F,        ///< ... female
        MEDIUM_M,     ///< the full bodies a medium size on the screen (below MediumPx), the medium mesh, male
        MEDIUM_F,     ///< ... female
        SEGMENTS      ///< how many
    };

    std::vector<FanS>           m_fans;                   ///< everybody
    std::vector<StandS>         m_stands;                 ///< the stands a wave runs through
    std::vector<CrowdInstanceS> m_instances;              ///< this frame's, by segment
    int                         m_first[SEGMENTS] = {};   ///< each segment's first instance
    int                         m_count[SEGMENTS] = {};   ///< ... how many
    unsigned                    m_vbo = 0;                ///< the instances on the graphics card
    size_t                      m_vboSize = 0;            ///< its bytes
    // What a shadow map or the TV picture shows of them (draw() hands those passes only the spectators inside their view).
    mutable std::vector<CrowdInstanceS> m_seen;                ///< the spectators of the pass's view, by segment
    mutable unsigned                    m_seenVbo = 0;         ///< ... on the graphics card
    mutable size_t                      m_seenSize = 0;        ///< its bytes
    mutable int                         m_seenFirst[SEGMENTS] = {};   ///< each segment's first instance in it
    mutable int                         m_seenCount[SEGMENTS] = {};   ///< ... how many
    float                       m_time = 0.0f;            ///< seconds
    float                       m_excite = 0.0f;          ///< the crowd's mood
    float                       m_roar = 0.0f;            ///< seconds left of jumping for joy
    float                       m_calmMood = 0.0f;        ///< the mood followed slowly (a quick rise above it roars)
    unsigned                    m_seed = 1u;              ///< the waves' randomness
    float                       m_waveUntil = -1.0f;      ///< wave() asked for one at once: until then (s)

    /** @brief Finds the stands (spectators standing close together in rows) for the wave. */
    void findStands();

    /**
     * @brief The Mexican waves: started now and then in a calm moment, each spectator's turn set.
     */
    void waves();
};

}   // namespace coldgold
