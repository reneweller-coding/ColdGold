/**
 * @file Opening.h
 * @brief The opening ceremony of the winter games: a stadium of the host resort at dusk or night, the nations' parade
 *        (three athletes a nation behind their flag bearer, walking in one after the other and lining up in front of the
 *        cauldron), the runner with the torch up the steps, the flame being lit with the fanfare, fireworks over the stadium ending in a finale, and a
 *        sweep high over the host's mountains while the games' events are named. About fifty seconds, any button
 *        skips it. Everything is original: no rings, no emblem, no real names; the flame is a plain bowl on a tower.
 *
 * It is staged by Ceremony (CeremonyS::m_opening): the ceremony hands its update and draw to it.
 *
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Ceremony.h"
#include "Fans.h"
#include "Figure.h"
#include "Fireworks.h"
#include "Input.h"
#include "LightBeams.h"
#include "MeshBuilder.h"
#include "Motion.h"
#include "Renderer.h"
#include "Ui.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The opening ceremony's staging. */
class Opening
{
public:
    static constexpr float Length = 52.0f;   ///< how long it lasts (s)

    /**
     * @brief Builds the stadium and dresses the parade.
     * @param[in] c       what it celebrates (the nations, the host, the venues)
     * @param[in] figure  the bodies
     */
    Opening( const CeremonyS &c, const Figure &figure );
    ~Opening();
    Opening( const Opening & ) = delete;
    Opening &operator=( const Opening & ) = delete;

    /**
     * @brief On by a frame.
     * @param[in]     in      the controls (a button skips it)
     * @param[in]     figure  the bodies and their clips
     * @param[in,out] audio   the fanfare, the crowd
     * @param[in]     dt      seconds
     * @return it goes on (false: over or skipped)
     */
    bool update( const InputS &in, const Figure &figure, Audio &audio, float dt );

    /**
     * @brief Draws it (BeginDrawing has been called).
     * @param[in,out] r        the renderer
     * @param[in]     ui       text
     * @param[in]     figure   the bodies
     * @param[in]     quality  the graphics level
     * @param[in]     hint     how to skip
     */
    void draw( Renderer &r, const Ui &ui, const Figure &figure, int quality, const std::string &hint );

    /** @return seconds since it began (for the screenshots' timing) */
    float time() const { return m_time; }

private:
    /** @brief One walker of the parade (or the torch runner). */
    struct WalkerS
    {
        OutfitS             m_outfit;      ///< suit, bib
        int                 m_body = 0;    ///< 0 male, 1 female
        int                 m_nation = 0;  ///< its place in the parade
        int                 m_slot = 0;    ///< 0 the flag bearer, 1 and 2 the two behind him
        bool                m_torch = false;   ///< the torch runner
        Vector3             m_at{};        ///< where the feet are
        float               m_yaw = 0.0f;  ///< the heading (rad; 0 along +z)
        float               m_gait = 0.0f; ///< seconds into the walking clip
        bool                m_moving = false;   ///< walking (else standing)
        Vector3             m_hand{};      ///< the right hand (model space, turned: in the walker's frame)
        std::vector<Matrix> m_bones;       ///< this frame's skin matrices
        Matrix              m_hatAt{};     ///< the cap
        Motion              m_motion;      ///< the motion layer
    };

    /** @brief A spark of the fireworks or a lick of the flame. */
    struct SparkS
    {
        Vector3 m_pos;      ///< where
        Vector3 m_vel;      ///< its velocity
        float   m_life;     ///< seconds left
        float   m_span;     ///< seconds in all
        Color   m_color;    ///< its colour
        int     m_kind;     ///< 0 a rocket, 1 a spark, 2 a flame
    };

    /** @brief A halo of light round a lamp (a soft glow billboard at dusk and at night). */
    struct HaloS
    {
        Vector3 m_pos;     ///< the lamp
        float   m_size;    ///< the glow's size (m)
        Color   m_color;   ///< its colour
    };

    CeremonyS                m_c;           ///< what it celebrates
    std::vector<WalkerS>     m_walkers;     ///< the parade, then the runner
    LightS                   m_light;       ///< the light
    Fans                     m_fans;        ///< the crowd in the stands
    std::vector<SpectatorS>  m_spectators;  ///< ... dressed by m_fans
    std::vector<BeamS>       m_beams;       ///< the floodlights' beams
    Mesh                     m_ground = {}; ///< the ground and the hills round it
    Mesh                     m_props = {};  ///< the stands (timber, steel, seats), the tower, the masts (BUILT)
    Mesh                     m_seats = {};  ///< the seat shells (BUILT; no shadow)
    Mesh                     m_trim = {};   ///< the coloured light strip on the stands' rim and the strings of pennants
    Mesh                     m_signs = {};  ///< banners, sponsors' boards, the flags on the rim (SIGN)
    Mesh                     m_floor = {};  ///< the marks on the field: the parade's ribbon, the places, the emblem (BUILT)
    std::vector<HaloS>       m_halos;       ///< the lamps' glows
    Fireworks                m_show;        ///< the fireworks after the lighting, the finale
    int                      m_quality = 2; ///< the graphics level the stadium was built for
    Mesh                     m_trees = {};  ///< the forest round the stadium
    Mesh                     m_lamps = {};  ///< the floodlights' lamps
    Mesh                     m_cap = {};    ///< a cap, a bowl of flame (unit sphere)
    Texture2D                m_glint = {};  ///< a spark's star
    Texture2D                m_blob = {};   ///< a soft glow (the flame, the lamps' halo)
    float                    m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond
    Camera3D                 m_cam = {};    ///< the camera
    float                    m_time = 0.0f; ///< seconds since it began
    float                    m_bright = 1.0f;   ///< how bright the unlit signs and flags are drawn
    float                    m_flame = 0.0f;    ///< how big the flame is (0 unlit .. 1)
    bool                     m_started = false;   ///< the first frame has run
    bool                     m_lit = false;       ///< the flame has been lit (the fanfare sounded)
    float                    m_nextRocket = 0.0f; ///< when the next rocket goes up
    float                    m_flameAcc = 0.0f;   ///< the flame's tongues owed (they are born by the clock)
    std::vector<SparkS>      m_sparks;      ///< the fireworks and the flame's tongues
    Vector3                  m_focus{};     ///< where the camera looks (the parade's head)

    /** @brief Builds the stadium's meshes. */
    void buildStadium();
    /**
     * @brief The marks on the field (the parade's ribbon, the nations' places, the torch's way, the emblem).
     * @param[in,out] mb     the mesh to add them to (BUILT)
     * @param[in,out] signs  the flags that lie on them (SIGN)
     */
    void buildField( MeshBuilder &mb, MeshBuilder &signs );
    /** @brief Paints the glints. */
    void buildTextures();
    /**
     * @brief Where a nation's walker is at a time: along the entrance's path to his place in the line.
     * @param[in,out] w  the walker (its place, heading and gait are set)
     * @param[in]     t  seconds since the parade began
     */
    void place( WalkerS &w, float t ) const;
    /**
     * @brief Poses a walker.
     * @param[in] figure  the bodies
     * @param[in] w       the walker
     * @param[in] dt      seconds
     */
    void pose( const Figure &figure, WalkerS &w, float dt );
    /** @brief The camera at this moment. */
    void updateCamera();
    /** @brief The shot's own camera (before it is kept inside the field). */
    void updateShot();
    /**
     * @brief The scene.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     shadow  the shadow map's pass
     */
    void drawScene( Renderer &r, const Figure &figure, bool shadow );
    /** @brief The unlit pieces: the flags, the flame, the sparks. */
    void drawSigns();
    /**
     * @brief The television insert: the title, the host, the events named on the flight.
     * @param[in] ui    text
     * @param[in] hint  how to skip
     */
    void drawInsert( const Ui &ui, const std::string &hint ) const;
};

}   // namespace coldgold
