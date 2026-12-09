/**
 * @file Renderer.h
 * @brief The shaders and the per-frame light: sky, sun, fog, the jumper's shadow on the snow, the hill's lines.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

namespace coldgold
{

/** @brief Surface modes of the lit shader. */
enum class SurfaceE : int
{
    PLAIN = 0,   ///< vertex colours, lit
    HILL = 1,    ///< the landing hill: snow and paint
    CROWD = 2,   ///< spectators who jump
    SNOW = 3,    ///< snow-covered terrain
    BODY = 4,    ///< the jumper's suit
    GLOW = 5,    ///< lamps: their own light, no fog
    PISTE = 6,   ///< a groomed race piste (uv: along, across; uv2.x: half width)
    ICE = 7,     ///< the bob channel's ice (uv: along, angle; uv2: radius, the lip's distance from the floor's middle)
    SHEET = 8,   ///< a curling sheet (uv: metres along from the near hack, across)
    GHOST = 9    ///< a recorded run: pale, glassy, see-through
};

/** @brief The light of a scene. */
struct LightS
{
    Vector3 m_sunDir = { -0.20f, 0.60f, 0.78f };         ///< towards the sun: from the side (normalized on use)
    Vector3 m_sunColor = { 1.02f, 0.95f, 0.84f };        ///< sun
    Vector3 m_skyAmbient = { 0.46f, 0.55f, 0.72f };      ///< light from above
    Vector3 m_groundAmbient = { 0.40f, 0.40f, 0.45f };   ///< light from below (snow)
    Vector3 m_fogColor = { 0.66f, 0.75f, 0.88f };        ///< haze
    float   m_fogDensity = 0.00032f;                     ///< per metre
    Vector3 m_zenith = { 0.20f, 0.40f, 0.78f };          ///< sky overhead
    Vector3 m_horizon = { 0.64f, 0.75f, 0.90f };         ///< sky at the horizon
    float   m_night = 0.0f;                              ///< 1: stars, the floodlights only light the arena
    float   m_clouds = 0.0f;                             ///< 0 a few clouds .. 1 overcast
    float   m_snow = 1.0f;                               ///< how much snow falls (the flakes around the camera)
    float   m_shadow = 1.0f;                             ///< how dark the jumper's shadow is
};

/**
 * @brief The light of a hill's competition.
 * @param[in] kind  day, sunset, night, overcast
 * @return its light
 */
LightS lightPreset( int kind );

/** @brief Draws with the game's shaders. */
class Renderer
{
public:
    /** @brief Compiles the shaders. */
    void init();

    /** @brief Frees them. */
    void shutdown();

    /**
     * @brief Starts a 3D frame: the clip planes, the light's uniforms, the sky.
     * @param[in] camera  the view
     * @param[in] light   the light
     * @param[in] time    seconds (clouds, the crowd)
     */
    void begin( const Camera3D &camera, const LightS &light, float time );

    /** @brief Ends the 3D frame. */
    void end();

    /**
     * @brief The jumper's shadow for the following draws.
     * @param[in] pos       his centre
     * @param[in] axis      along his skis
     * @param[in] size      half length, half width (m)
     * @param[in] strength  0 none .. 1 black
     */
    void setShadow( Vector3 pos, Vector3 axis, Vector2 size, float strength );

    /**
     * @brief The hill's lines.
     * @param[in] k       K point (m)
     * @param[in] hs      hill size (m)
     * @param[in] target  the line to beat (m; 0 none)
     * @param[in] glow    its glow 0..1
     */
    void setMarks( float k, float hs, float target, float glow );

    /**
     * @brief At night: the box the floodlights light (outside it the world is dark).
     * @param[in] x0         start along the hill
     * @param[in] x1         end along the hill
     * @param[in] halfWidth  half its width
     * @param[in] falloff    over how many metres the light fades out (0: the hills' wide default)
     */
    void setLampZone( float x0, float x1, float halfWidth, float falloff = 0.0f );

    /**
     * @brief How wildly the crowd jumps.
     * @param[in] jump  0 calm .. 1 wild
     */
    void setCrowd( float jump );

    /**
     * @brief The jumper's suit colours.
     * @param[in] a  main
     * @param[in] b  second
     * @param[in] c  legs
     */
    void setSuit( Color a, Color b, Color c );

    /**
     * @brief Draws a mesh with the lit shader.
     * @param[in] mesh       the mesh
     * @param[in] mode       its surface
     * @param[in] transform  model matrix
     * @param[in] tint       colour factor
     */
    void draw( const Mesh &mesh, SurfaceE mode, const Matrix &transform = MatrixIdentity(), Color tint = WHITE );

    /**
     * @brief Draws a skinned mesh (the jumper's body).
     * @param[in] mesh       the mesh (bind pose)
     * @param[in] material   its material (the albedo texture)
     * @param[in] bones      skin matrices
     * @param[in] count      how many
     * @param[in] transform  model matrix
     */
    void drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                      const Matrix &transform );

    /**
     * @brief Everything drawn until it is turned off again is a ghost: see-through, behind nothing it hides.
     * @param[in] on  on
     */
    void setGhost( bool on );

    /** @return the camera position of the frame */
    Vector3 cameraPosition() const { return m_camPos; }

private:
    Shader   m_lit = {};       ///< scenery
    Shader   m_skin = {};      ///< the jumper
    Shader   m_sky = {};       ///< sky dome
    Material m_litMat = {};    ///< scenery material
    Material m_skyMat = {};    ///< sky material
    Mesh     m_dome = {};      ///< sky sphere
    int      m_litMode = -1;   ///< uniform locations
    int      m_skinMode = -1;
    Vector3  m_camPos = {};     ///< this frame's camera
    bool     m_ready = false;   ///< compiled
    bool     m_ghost = false;   ///< drawing a ghost

    /**
     * @brief Sets a uniform on both lit programs.
     * @param[in] name   uniform name
     * @param[in] value  value
     * @param[in] type   SHADER_UNIFORM_...
     */
    void uniform( const char *name, const void *value, int type );
};

}   // namespace coldgold
