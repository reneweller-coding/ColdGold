/**
 * @file VideoWall.h
 * @brief The television at a venue: a video wall in the finish area that shows the live TV picture (a second camera,
 *        drawn small and every few frames, see Renderer::tvPass()) under the venue's name, camera cranes whose booms
 *        pan after the action, cameramen behind their cameras on tripods, photographers kneeling with long lenses.
 *
 * The TV picture comes from the crane or the cameraman nearest the action: the director cuts to the next one as the
 * athlete passes it, and the camera zooms so the athlete fills about a third of the picture. On low graphics no picture
 * is drawn; the wall shows the venue's name instead.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "MeshBuilder.h"
#include "Renderer.h"

#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief The TV crews, cranes and the video wall of one venue. */
class VideoWall
{
public:
    /**
     * @brief The video wall: a screen of 16:9 on two steel legs, a black frame round it, a lit banner with the venue's
     *        name above it.
     * @param[in] foot    the ground between its legs
     * @param[in] facing  the way the screen looks (only its horizontal part counts)
     * @param[in] width   the screen's width (m)
     * @param[in] high    the screen's lower edge above the ground (m)
     * @param[in] name    the venue's name (UTF-8)
     */
    void wall( Vector3 foot, Vector3 facing, float width, float high, const std::string &name );

    /**
     * @brief A camera crane: a dolly, a column, a long boom with a counterweight; the camera hangs at its end and the
     *        boom pans after the action (a camera the TV picture can come from).
     * @param[in] foot   its foot on the ground
     * @param[in] reach  the boom's length ahead of the column (m)
     * @param[in] aim    where it looks when nothing happens
     */
    void crane( Vector3 foot, float reach, Vector3 aim );

    /**
     * @brief A cameraman behind a camera on a tripod, turning with it after the action (a TV camera too).
     * @param[in] feet      where the tripod stands (the platform's foot)
     * @param[in] aim       where it looks when nothing happens
     * @param[in] platform  the height of a scaffold platform under it (0: none), to see over nets and boards (m)
     */
    void cameraman( Vector3 feet, Vector3 aim, float platform = 0.0f );

    /**
     * @brief A photographer kneeling with a long white lens; now and then a flash when the athlete comes near.
     * @param[in] feet  where they kneel
     * @param[in] aim   where they look
     */
    void photographer( Vector3 feet, Vector3 aim );

    /**
     * @brief The venue's forest (a mesh of addTree()): the director does not cut to a camera with trees in its way.
     * @param[in] forest  the forest's mesh
     */
    void avoid( const Mesh &forest ) { m_forest = forest.vaoId; }

    /** @brief Uploads all of it (after the last wall, crane, cameraman, photographer). */
    void build();

    /** @brief Frees it. */
    void unload();

    /**
     * @brief This frame's turn of the cameras after the action and, every few frames while a wall is in sight, the
     *        TV picture from the one nearest it. Call before Renderer::begin(), after its shadow pass.
     * @param[in] r        the renderer
     * @param[in] view     this frame's camera (the one begin() gets)
     * @param[in] subject  where the action is (the athlete's feet)
     * @param[in] light    the light
     * @param[in] time     seconds (the venue's clock)
     * @param[in] scene    draws the scene (as for the shadow pass: the casters are enough)
     */
    void capture( Renderer &r, const Camera3D &view, Vector3 subject, const LightS &light, float time,
                  const std::function<void()> &scene );

    /**
     * @brief Draws the wall, the cranes, the crews (in the scene; in the shadow pass they cast, the screen does not).
     * @param[in] r  the renderer
     */
    void draw( Renderer &r ) const;

    /** @return nothing was added */
    bool empty() const { return m_cams.empty() && m_walls.empty() && m_shooters.empty(); }

private:
    /** @brief A camera that turns: a crane's or a tripod's. */
    struct CamS
    {
        Vector3 m_pivot{};        ///< where it turns (the column's top, the tripod's head)
        float   m_reach = 0.0f;   ///< a crane's boom ahead of the pivot (0: a tripod)
        float   m_yaw = 0.0f;     ///< where it points (rad, raylib's turn about y of +x)
        float   m_pitch = 0.0f;   ///< a crane's boom up or down (rad)
        float   m_rest = 0.0f;    ///< where it points when nothing happens
        Mesh    m_boom = {};      ///< a crane's boom with its camera (about the pivot, along +x)
    };

    /**
     * @param[in] c  a camera
     * @return where its picture is seen from (just ahead of its lens)
     */
    static Vector3 eyeOf( const CamS &c );

    /**
     * @param[in] from  a camera's eye
     * @param[in] to    what it looks at
     * @return no tree of the forest (avoid()) stands in between
     */
    bool clearView( Vector3 from, Vector3 to ) const;

    /** @brief A video wall. */
    struct WallS
    {
        Vector3         m_centre{};       ///< the screen's middle
        Vector3         m_facing{};       ///< the way it looks
        float           m_width = 8.0f;   ///< the screen's width
        std::string     m_name;           ///< the venue
        Mesh            m_screen = {};    ///< the screen
        Mesh            m_banner = {};    ///< the name's banner
        RenderTexture2D m_still = {};     ///< what the screen shows without a TV picture
        RenderTexture2D m_sign = {};      ///< the banner's lettering
    };

    /** @brief A photographer. */
    struct ShooterS
    {
        Vector3 m_lens{};         ///< the front of the lens (the flash)
        float   m_phase = 0.0f;   ///< when their flashes come
    };

    std::vector<CamS>     m_cams;           ///< the cranes' and the tripods' cameras
    std::vector<WallS>    m_walls;          ///< the video walls
    std::vector<ShooterS> m_shooters;       ///< the photographers
    MeshBuilder           m_build;          ///< what does not move, collected until build()
    Mesh                  m_static = {};    ///< ... uploaded
    Mesh                  m_head = {};      ///< a tripod's camera and its cameraman (about the head, along +x)
    Mesh                  m_flash = {};     ///< a photographer's flash
    int                   m_live = -1;      ///< the camera on air
    float                 m_onAir = 0.0f;   ///< since when
    float                 m_last = -1.0f;   ///< the last capture's time
    Vector3               m_look{};         ///< where the TV camera looks (smoothed)
    float                 m_fov = 20.0f;    ///< its zoom (smoothed)
    Vector3               m_subject{};      ///< the action, last seen
    float                 m_night = 0.0f;   ///< the light's night (the flashes are a night's)
    bool                  m_seen = false;   ///< a wall was in sight last frame
    unsigned              m_forest = 0;     ///< the forest's mesh (avoid())
};

}   // namespace coldgold
