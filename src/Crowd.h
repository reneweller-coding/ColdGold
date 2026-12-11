/**
 * @file Crowd.h
 * @brief The spectators' shared kit: the jumper's two bodies dressed for the stands (bobble hats, beanies, scarves,
 *        flags, banners, phones skinned to their bones), the crowd's animations baked into a texture of bone matrices,
 *        the bodies once more with a tenth of their triangles for the middle distance, and the far crowd painted from
 *        the same bodies into an atlas of pictures (eight sides from two heights, a few frames of every clip).
 *
 * Every spectator is drawn with GPU instancing in one of three levels, all from the same baked animation:
 *  - near: the full body, its bones read from the texture at its clip and time;
 *  - middle: the simplified body, the same bones, hundreds in one draw call;
 *  - far: a picture facing the camera, chosen by the side it is seen from and the clip's frame, lit by its normals
 *    as the bodies are (the sun, the shadow map, the floodlights, the fog).
 * A spectator moving between levels is drawn in both for a while, each through a complementary screen-door dither
 * (the lit shader's FAN and IMPOSTOR modes), so nobody pops.
 *
 * @author Rene Weller
 */
#pragma once

#include "Figure.h"
#include "Renderer.h"

#include <vector>

namespace coldgold
{

/** @brief The crowd's clips: the library's own and the cheering, clapping and waving made on top of them. */
enum class CrowdClipE : int
{
    IDLE = 0,        ///< standing about
    CHAT = 1,        ///< talking to the neighbour
    FOLD = 2,        ///< arms folded against the cold
    CALL = 3,        ///< on the phone
    FILM = 4,        ///< filming with the phone held up
    CLAP = 5,        ///< clapping in front of the chest
    CHEER = 6,       ///< both arms up, waving
    JUMP = 7,        ///< jumping for joy, arms up
    FLAG_HOLD = 8,   ///< a flag held upright in front
    FLAG_WAVE = 9,   ///< ... swung over the head
    HOLD2 = 10,      ///< a banner or a scarf held in both hands in front
    RAISE2 = 11,     ///< ... raised over the head, swaying
    WAVE = 12,       ///< the Mexican wave: up with the arms and down again (once)
    COUNT = 13       ///< how many
};

/** @brief How many clips. */
constexpr int CrowdClips = static_cast<int>( CrowdClipE::COUNT );

/** @brief What a vertex of the crowd's bodies belongs to (a spectator shows only its own things). */
enum class CrowdPartE : int
{
    BODY = 0,         ///< the body (dressed by the shader)
    BOBBLE_HAT = 1,   ///< a knitted hat
    BOBBLE = 2,       ///< ... its bobble
    SCARF = 3,        ///< a scarf round the neck
    POLE = 4,         ///< a flag's pole in the right hand
    FLAG = 5,         ///< ... its cloth (fluttering)
    BANNER = 6,       ///< a banner between the hands
    HELD = 7,         ///< a scarf stretched between the hands
    PHONE = 8         ///< a phone in the right hand
};

/** @brief What a spectator holds. */
enum class CrowdItemE : int
{
    NONE = 0,     ///< the hands free
    FLAG = 1,     ///< a flag
    BANNER = 2,   ///< a banner, both hands
    SCARF = 3,    ///< a scarf held up, both hands
    PHONE = 4     ///< a phone
};

/** @brief The meshes a body is drawn with. */
enum class CrowdMeshE : int
{
    FULL = 0,     ///< every triangle (near)
    MEDIUM = 1,   ///< a third of them, the clothes as they are (a body 160 to 260 pixels tall)
    SIMPLE = 2,   ///< the simplified body (26 to 160 pixels)
    LOW = 3       ///< simplified further: far bodies, shadow maps and the half-size reflection
};

/** @brief How a spectator looks. */
struct CrowdLookS
{
    Color m_jacket{};                       ///< jacket (or ski suit)
    Color m_stripe{};                       ///< its stripes, the bobble, the gloves' cuffs
    Color m_trousers{};                     ///< trousers
    Color m_hat{};                          ///< hat and scarf (a knitted set)
    Color m_skin{};                         ///< skin tint (white: as painted)
    int   m_body = 0;                       ///< 0 male, 1 female
    int   m_style = 0;                      ///< the jacket: 0 plain, 1 chest band, 2 two-tone yoke, 3 sleeve stripes,
                                            ///< 4 one-piece ski suit, 5 Nordic pattern band
    bool       m_hatOn = true;              ///< wears a hat
    bool       m_bobble = true;             ///< ... with a bobble
    bool       m_scarf = false;             ///< a scarf round the neck
    bool       m_paint = false;             ///< the nation's colours painted on the cheeks
    CrowdItemE m_item = CrowdItemE::NONE;   ///< what the hands hold
    int        m_nation = 0;                ///< whose flag, banner, scarf, face paint (nationAt())
    float      m_scale = 1.0f;              ///< body size
    float      m_girth = 1.0f;              ///< how stout (the clothes' padding times this: 0.5 slim .. 1.9 stout)
};

/** @brief One spectator as the instanced draws read it (four vec4 attributes). */
struct CrowdInstanceS
{
    float m_place[4];   ///< feet x, y, z; facing (rad about y, 0 along +z)
    float m_anim[4];    ///< bones: row of the clip's frame (fraction between frames), row of the clip fading out,
                        ///< its share, the body's scale; pictures: the frame, 0, 0, the scale
    float m_lookA[4];   ///< jacket, stripe, trousers, hat as 0xRRGGBB
    float m_lookB[4];   ///< skin as 0xRRGGBB, the style's bits, the girth (the clothes' padding: 1 as made), the
                        ///< dither between levels (see Fans.cpp)
};

/** @brief The shared kit of the crowd: bodies, baked animation, pictures, programs. */
class CrowdKit
{
public:
    /**
     * @brief The kit, made on the first call from the figure's bodies (and kept while the game runs).
     * @param[in] figure  the bodies and their clips
     * @return the kit (ready() false if the bodies are missing)
     */
    static CrowdKit &get( const Figure &figure );

    /**
     * @brief Hands the programs to the renderer (once), so they get the light's, the shadows' and the mirror's
     *        uniforms as the scenery's do.
     * @param[in,out] r  the renderer
     */
    void attach( Renderer &r );

    /** @return it can draw */
    bool ready() const { return m_ready; }

    /**
     * @param[in] clip  a clip
     * @return its length (s)
     */
    float length( CrowdClipE clip ) const { return m_clip[static_cast<int>( clip )].m_length; }

    /**
     * @param[in] clip  a clip
     * @return it loops
     */
    bool loops( CrowdClipE clip ) const { return m_clip[static_cast<int>( clip )].m_loop; }

    /**
     * @brief Where a clip's pose at a time lies in the bone texture.
     * @param[in] body  0 male, 1 female
     * @param[in] clip  the clip
     * @param[in] time  seconds into it (a loop wraps, else it holds its ends)
     * @return the row, its fraction the way to the next frame
     */
    float row( int body, CrowdClipE clip, float time ) const;

    /**
     * @brief The picture of a clip's pose at a time (its nearest frame).
     * @param[in] body  0 male, 1 female
     * @param[in] clip  the clip
     * @param[in] item  what the hands hold (banner and scarf have pictures of their own)
     * @param[in] time  seconds into it
     * @return the frame's index in the atlas (times the rings and the sides)
     */
    float frame( int body, CrowdClipE clip, CrowdItemE item, float time ) const;

    /**
     * @brief Draws bodies, instanced.
     * @param[in,out] r         the renderer (its pass decides the program)
     * @param[in]     body      0 male, 1 female
     * @param[in]     mesh      the level of detail (a shadow map and the reflection take LOW for SIMPLE)
     * @param[in]     vbo       the instances (CrowdInstanceS)
     * @param[in]     first     the first of them
     * @param[in]     count     how many
     */
    void drawBodies( Renderer &r, int body, CrowdMeshE mesh, unsigned vbo, int first, int count ) const;

    /**
     * @brief Draws pictures, instanced.
     * @param[in,out] r      the renderer
     * @param[in]     vbo    the instances (CrowdInstanceS)
     * @param[in]     first  the first of them
     * @param[in]     count  how many
     */
    void drawPictures( Renderer &r, unsigned vbo, int first, int count ) const;

private:
    /** @brief A mesh on the graphics card in the crowd's vertex layout. */
    struct GpuMeshS
    {
        unsigned m_vao = 0;     ///< vertex array
        unsigned m_vbo = 0;     ///< vertices
        unsigned m_ebo = 0;     ///< indices (16 bit)
        int      m_count = 0;   ///< indices
    };

    /** @brief A clip in the textures. */
    struct ClipS
    {
        float m_length = 1.0f;     ///< seconds
        bool  m_loop = true;       ///< loops
        int   m_frames = 0;        ///< baked frames (a loop's first once more at its end)
        int   m_row[2] = {};       ///< its first row per body
        float m_period = 1.0f;     ///< the pictures' cycle (s): the clip's length, or the clap's or the wave's beat
        int   m_pictures = 4;      ///< frames in the atlas per cycle
        int   m_cell[2][2] = {};   ///< its first atlas frame per body, per item (banner, scarf; the rest: [0])
    };

    static constexpr float BakeRate = 24.0f;    ///< baked frames a second
    static constexpr int   Sides = 8;           ///< the pictures' sides
    static constexpr int   Rings = 2;           ///< ... seen from a little below and from above
    static constexpr float RingLow = -4.0f;     ///< the lower ring's elevation (degrees)
    static constexpr float RingHigh = 22.0f;    ///< the upper ring's
    static constexpr int   CellW = 20;          ///< a picture's width (pixels)
    static constexpr int   CellHpx = 40;        ///< ... height
    static constexpr float CellWm = 1.7f;       ///< ... the width it shows (m)
    static constexpr float CellH = 3.4f;        ///< ... the height (m)
    static constexpr float CellFoot = -0.15f;   ///< ... its lower edge below the feet (m)

    bool     m_ready = false;       ///< made
    bool     m_attached = false;    ///< attach() done
    GpuMeshS m_full[2];             ///< the full bodies
    GpuMeshS m_medium[2];           ///< ... a third of the triangles
    GpuMeshS m_simple[2];           ///< ... simplified
    GpuMeshS m_low[2];              ///< ... further: all a shadow map and the half-size reflection can tell
    GpuMeshS m_quad;                ///< a picture's quad
    unsigned m_bones = 0;           ///< the bone texture (RGBA32F, three texels a bone, a row a frame)
    int      m_boneW = 0;           ///< its width
    int      m_boneH = 0;           ///< its height
    unsigned m_atlas[3] = {};       ///< the pictures: masks; normal, skin, cloth; bands, cloth uv
    int      m_atlasW = 0;          ///< their width
    int      m_atlasH = 0;          ///< ... height
    unsigned m_flags = 0;           ///< every nation's flag and scarf pattern (texture1 of the FAN mode)
    Vector4  m_flagCells{};         ///< its layout: columns, rows, the scarves' first row, 0
    int      m_pictureFrames = 0;   ///< frames in the atlas (each from every side)
    unsigned m_skinTex[2] = {};     ///< the bodies' painted skin
    ClipS    m_clip[CrowdClips];    ///< the clips
    Shader   m_body = {};           ///< bodies: lit
    Shader   m_bodyDepth = {};      ///< ... into the shadow map
    Shader   m_picture = {};        ///< pictures: lit
    Shader   m_pictureDepth = {};   ///< ... into the shadow map

    /**
     * @brief Makes everything.
     * @param[in] figure  the bodies and their clips
     * @return it worked
     */
    bool build( const Figure &figure );

    /**
     * @brief The bodies dressed: the body and every hat, scarf, flag, banner and phone, skinned, in one mesh.
     * @param[in] m       the body
     * @param[in] female  the female body (the things sit a little lower and closer)
     * @param[in] simple  the clothes with fewer segments
     * @param[in] bodyTriangles  the triangles the body is simplified to (0: all of them)
     * @return the mesh
     */
    GpuMeshS dress( const SkinModel &m, bool female, bool simple, int bodyTriangles );

    /**
     * @brief Bakes every clip of both bodies into the bone texture.
     * @param[in] figure  the bodies
     */
    void bake( const Figure &figure );

    /** @brief Paints the far pictures from the simplified bodies. */
    void paintPictures();

    /**
     * @brief Sets a program's view, its textures and draws.
     * @param[in] s        the program
     * @param[in] mesh     the mesh
     * @param[in] vbo      the instances
     * @param[in] first    the first
     * @param[in] count    how many
     * @param[in] picture  the atlas's textures, else the bones and the flags
     * @param[in] body     whose skin (bodies)
     */
    void drawWith( const Shader &s, const GpuMeshS &mesh, unsigned vbo, int first, int count, bool picture,
                   int body ) const;
};

/**
 * @brief The pose of a crowd clip at a time (CrowdPose.cpp): a clip of the library, the arms set on it by hand for
 *        the clapping, cheering, flags and banners.
 * @param[in]  m      the body
 * @param[in]  clips  the library clips' indices on it: idle, talking, folded arms, on the phone
 * @param[in]  clip   the crowd clip
 * @param[in]  time   seconds into it
 * @param[out] pose   each bone's place in the model's space
 */
void crowdPose( const SkinModel &m, const int clips[4], CrowdClipE clip, float time, std::vector<Transform> &pose );

}   // namespace coldgold
