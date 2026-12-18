/**
 * @file MeshBuilder.h
 * @brief Collects triangles (position, normal, colour, texture coordinates) and uploads them as a raylib mesh.
 *
 * The meshes are not indexed, so a mesh may hold more than 65536 vertices (the terrain, the forest). A forest is built
 * in parts (one a tree), sorted into cells the renderer draws near or far as a whole.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <vector>

namespace coldgold
{

/** @brief Something placed into a mesh that the renderer draws by itself near the camera (a tree's branches). */
struct PlacedS
{
    int     m_kind = 0;       ///< what (a shape of the renderer's own, see Props.h)
    Matrix  m_transform{};    ///< where, turned and scaled
    Vector3 m_at{};           ///< its foot
    float   m_reach = 0.0f;   ///< how far round its foot it reaches (m)
};

/** @brief One cell of a mesh built in parts (MeshBuilder::beginPart()): drawn near or far as a whole. */
struct MeshCellS
{
    Vector3              m_centre{};        ///< the middle of its parts
    float                m_radius = 0.0f;   ///< how far round it they reach (m)
    int                  m_first = 0;       ///< its first vertex (the parts' far look)
    int                  m_count = 0;       ///< ... how many
    std::vector<PlacedS> m_placed;          ///< what is placed in it (the parts' near look)
};

/** @brief A mesh built in parts: the vertices outside any part first (always drawn), then the cells. */
struct MeshCellsS
{
    int                    m_shared = 0;   ///< vertices before the first cell
    std::vector<MeshCellS> m_cells;        ///< the cells
};

/**
 * @param[in] vao  a mesh's vertex array (Mesh::vaoId)
 * @return its cells if MeshBuilder::build() made it from parts, else null
 */
const MeshCellsS *meshCells( unsigned vao );

/** @brief Builds a mesh triangle by triangle. */
class MeshBuilder
{
public:
    /** @brief Cells of a mesh built in parts are this wide (m). */
    static constexpr float CellSize = 48.0f;

    /**
     * @brief The vertices from now on belong to a part of the mesh that stands at a place (a forest's tree): the
     *        parts are sorted into square cells when the mesh is built, which the renderer draws or leaves out one by
     *        one (meshCells()); a part's own vertices are its look from afar, what place() puts into it its look near.
     * @param[in] at     its place (its foot)
     * @param[in] reach  how far round its place it reaches (m)
     */
    void beginPart( Vector3 at, float reach );

    /** @brief The part ends. */
    void endPart();

    /**
     * @brief Places a shape into the part begun last (its look near the camera; the renderer draws it).
     * @param[in] kind       which shape
     * @param[in] transform  where, turned and scaled
     */
    void place( int kind, const Matrix &transform );

    /**
     * @brief Adds a triangle with a flat normal.
     * @param[in] a      corner (counter-clockwise seen from the front)
     * @param[in] b      corner
     * @param[in] c      corner
     * @param[in] color  colour
     * @param[in] uv     texture coordinates of all three corners
     */
    void triangle( Vector3 a, Vector3 b, Vector3 c, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds one vertex (three make a triangle).
     * @param[in] p      position
     * @param[in] n      normal
     * @param[in] color  colour
     * @param[in] uv     texture coordinates
     */
    void vertex( Vector3 p, Vector3 n, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds one vertex with second texture coordinates of its own.
     * @param[in] p      position
     * @param[in] n      normal
     * @param[in] color  colour
     * @param[in] uv     texture coordinates
     * @param[in] uv2    second texture coordinates
     */
    void vertex2( Vector3 p, Vector3 n, Color color, Vector2 uv, Vector2 uv2 );

    /**
     * @brief From now on every vertex carries its offset from this point (x and y) as its second texture
     *        coordinates: a shader can bend it about the point (the trees swaying from their foot).
     * @param[in] pivot  the point
     */
    void setPivot( Vector3 pivot )
    {
        m_pivot = pivot;
        m_hasPivot = true;
    }

    /** @brief The second texture coordinates are zero again. */
    void clearPivot() { m_hasPivot = false; }

    /**
     * @brief Adds a quad (two triangles) with a flat normal.
     * @param[in] a      corner (counter-clockwise seen from the front)
     * @param[in] b      corner
     * @param[in] c      corner
     * @param[in] d      corner
     * @param[in] color  colour
     * @param[in] uv     texture coordinates of all corners
     */
    void quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds a thin sheet seen from both of its sides (a gate's flag, a fence's panel, a pennant): the quad and
     *        its back, so that it shows with the back faces culled whichever way it is wound.
     * @param[in] a      corner
     * @param[in] b      corner
     * @param[in] c      corner
     * @param[in] d      corner
     * @param[in] color  colour
     */
    void sheet( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color );

    /**
     * @brief Adds a quad facing the given way: wound so that its front looks towards @p towards, whichever order the
     *        corners come in (a side's faces mirrored for the other side).
     * @param[in] a        corner
     * @param[in] b        corner
     * @param[in] c        corner
     * @param[in] d        corner
     * @param[in] towards  the way the front should face
     * @param[in] color    colour
     * @param[in] uv       texture coordinates of all corners
     */
    void quadFacing( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 towards, Color color,
                     Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds a box.
     * @param[in] centre  centre
     * @param[in] axisX   half extent and direction of the first axis
     * @param[in] axisY   half extent and direction of the second axis
     * @param[in] axisZ   half extent and direction of the third axis
     * @param[in] color   colour
     * @param[in] uv      texture coordinates of all corners
     */
    void box( Vector3 centre, Vector3 axisX, Vector3 axisY, Vector3 axisZ, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds an axis-aligned box.
     * @param[in] centre  centre
     * @param[in] size    full extents
     * @param[in] color   colour
     */
    void cube( Vector3 centre, Vector3 size, Color color );

    /**
     * @brief Adds a cone or a cylinder (a frustum) standing on its base.
     * @param[in] base       centre of the base
     * @param[in] height     height (along +y)
     * @param[in] radiusLow  radius at the base
     * @param[in] radiusTop  radius at the top
     * @param[in] sides      sides
     * @param[in] color      colour of the base
     * @param[in] colorTop   colour of the top
     * @param[in] capped     close the top
     */
    void frustum( Vector3 base, float height, float radiusLow, float radiusTop, int sides, Color color, Color colorTop,
                  bool capped = false );

    /**
     * @brief Adds a cylinder between two points.
     * @param[in] a       one end
     * @param[in] b       the other end
     * @param[in] radius  radius
     * @param[in] sides   sides
     * @param[in] color   colour
     */
    void tube( Vector3 a, Vector3 b, float radius, int sides, Color color );

    /** @return the positions so far (x, y, z per vertex) */
    const std::vector<float> &positions() const { return m_pos; }

    /** @return how many vertices so far */
    size_t size() const { return m_pos.size() / 3; }

    /** @return nothing added */
    bool empty() const { return m_pos.empty(); }

    /**
     * @brief Uploads the mesh to the GPU.
     * @return the mesh (vertexCount 0 when empty)
     */
    Mesh build() const;

private:
    std::vector<float>         m_pos;   ///< xyz per vertex
    std::vector<float>         m_nrm;   ///< xyz per vertex
    std::vector<float>         m_uv;    ///< uv per vertex
    std::vector<unsigned char> m_col;   ///< rgba per vertex
    std::vector<float>         m_uv2;   ///< second uv per vertex (offset from the pivot)
    Vector3                    m_pivot{};          ///< see setPivot()
    bool                       m_hasPivot = false; ///< a pivot is set
    bool                       m_anyPivot = false; ///< some vertex had one (the mesh gets texcoords2)

    /** @brief A part (beginPart()): its vertices and what is placed in it. */
    struct PartS
    {
        Vector3              m_at{};           ///< its place
        float                m_reach = 0.0f;   ///< its reach (m)
        size_t               m_first = 0;      ///< its first vertex
        size_t               m_end = 0;        ///< one past its last
        std::vector<PlacedS> m_placed;         ///< what is placed in it
    };
    std::vector<PartS> m_parts;            ///< the parts so far
    bool               m_inPart = false;   ///< between beginPart() and endPart()
};

}   // namespace coldgold
