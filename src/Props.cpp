/**
 * @file Props.cpp
 * @brief Snowy conifers (their shapes and how a forest is planted) and spectators.
 * @author Rene Weller
 */
#include "Props.h"

#include <cstdint>

namespace coldgold
{

namespace
{

/** @brief Jacket colours of the crowd. */
const Color Jackets[] = { { 200, 40, 40, 255 },  { 30, 80, 180, 255 },  { 240, 200, 40, 255 },
                          { 40, 40, 48, 255 },   { 230, 230, 235, 255 }, { 30, 140, 90, 255 },
                          { 230, 110, 30, 255 }, { 120, 40, 140, 255 }, { 90, 90, 96, 255 } };

/** @brief A picture's place in the trees' atlas (assets/textures/trees/branches.png, see tools/make_trees.py). */
struct AtlasCellS
{
    float m_u0;   ///< its left edge
    float m_v0;   ///< its top edge (v runs down the picture)
    float m_u1;   ///< its right edge
    float m_v1;   ///< its bottom edge
};

constexpr AtlasCellS BranchSpruceA = { 0.0f, 0.0f, 0.5f, 0.25f };   ///< a spruce branch heavy with snow (stem left)
constexpr AtlasCellS BranchSpruceB = { 0.5f, 0.0f, 1.0f, 0.25f };   ///< ... less snow on it
constexpr AtlasCellS BranchFir = { 0.0f, 0.25f, 0.5f, 0.5f };       ///< a silver fir's branch
constexpr AtlasCellS BranchDead = { 0.5f, 0.25f, 1.0f, 0.5f };      ///< bare grey twigs with a little snow
constexpr AtlasCellS TopSpruce = { 0.0f, 0.5f, 0.25f, 1.0f };       ///< a spruce's top from the side (leader up)
constexpr AtlasCellS TopFir = { 0.375f, 0.5f, 0.625f, 1.0f };       ///< a fir's top
constexpr AtlasCellS BarkSpruce = { 0.25f, 0.5f, 0.375f, 1.0f };    ///< spruce bark, seamless across
constexpr AtlasCellS BarkDead = { 0.625f, 0.5f, 0.75f, 1.0f };      ///< weathered grey dead wood

/** @brief The vertex colours' alpha tells the tree shader what a vertex is (see SurfaceE::TREE). */
constexpr unsigned char CardAlpha = 191;    ///< a branch card: its underside shows when seen from below
constexpr unsigned char SolidAlpha = 159;   ///< textured, the same from both sides (the trunk, the top's cards)
constexpr unsigned char FarAlpha = 64;      ///< the far picture

/** @brief The shape of a kind of tree, one unit high. */
struct TreeShapeS
{
    const AtlasCellS *m_branch;      ///< its branches' picture
    const AtlasCellS *m_top;         ///< its top's (null: a broken top)
    const AtlasCellS *m_bark;        ///< its trunk's
    float             m_crownBase;   ///< where its lowest branches grow
    float             m_crownTop;    ///< ... its highest
    float             m_radius;      ///< how far the lowest branches reach
    float             m_taper;       ///< how the reach falls off upwards (1: a straight cone; less: fuller, rounder)
    int               m_layers;      ///< layers of branches
    int               m_cardsLow;    ///< branches in a layer at the bottom
    int               m_cardsHigh;   ///< ... at the top
    float             m_droopIn;     ///< how steeply the branches fall near the trunk (rad)
    float             m_droopOut;    ///< ... at their tips (snow weighs them down)
    float             m_width;       ///< a card's width over its length
    float             m_trunk;       ///< the trunk's radius at the foot
    float             m_trunkTop;    ///< how high the trunk reaches
    float             m_topFrom;     ///< where the top's cards start (they reach to the top)
    float             m_missing;     ///< share of the branches broken off
};

/** @brief The kinds' shapes (TreeKindE's order). */
const TreeShapeS Shapes[TreeKinds] = {
    { &BranchSpruceA, &TopSpruce, &BarkSpruce, 0.08f, 0.82f, 0.25f, 0.95f, 12, 6, 3, 0.22f, 0.70f, 0.88f, 0.013f, 0.97f,
      0.72f, 0.0f },
    { &BranchSpruceB, &TopSpruce, &BarkSpruce, 0.11f, 0.83f, 0.21f, 0.90f, 11, 6, 3, 0.28f, 0.80f, 0.86f, 0.012f, 0.97f,
      0.73f, 0.0f },
    { &BranchFir, &TopFir, &BarkSpruce, 0.12f, 0.80f, 0.23f, 0.70f, 10, 6, 3, 0.10f, 0.40f, 0.88f, 0.014f, 0.96f, 0.70f,
      0.0f },
    { &BranchSpruceA, &TopSpruce, &BarkSpruce, 0.02f, 0.76f, 0.36f, 0.95f, 7, 7, 4, 0.18f, 0.60f, 0.90f, 0.020f, 0.90f,
      0.64f, 0.0f },
    { &BranchDead, nullptr, &BarkDead, 0.16f, 0.80f, 0.17f, 0.85f, 8, 4, 3, 0.35f, 0.85f, 0.60f, 0.016f, 0.86f, 0.0f,
      0.3f },
};

/**
 * @param[in] c  a cell of the atlas
 * @param[in] s  across it, left to right (0..1)
 * @param[in] t  down it, top to bottom (0..1)
 * @return the texture coordinates there (a few texels inside its edges: the neighbours do not bleed in)
 */
Vector2 atlas( const AtlasCellS &c, float s, float t )
{
    const float inset = 3.0f / 1024.0f;
    return { lerpf( c.m_u0 + inset, c.m_u1 - inset, s ), lerpf( c.m_v0 + inset, c.m_v1 - inset, t ) };
}

/**
 * @param[in] bits  random bits
 * @param[in] k     which sixteen of them
 * @return a value 0 .. 1 from them
 */
float unitOf( uint64_t bits, int k )
{
    return static_cast<float>( ( bits >> ( 16 * k ) ) & 0xFFFFu ) / 65535.0f;
}

/** @brief The outline a kind's far picture is cut to: half widths (of the picture's) at heights (of the picture's). */
struct OutlineS
{
    static constexpr int Levels = 6;    ///< heights
    float                m_v[Levels];   ///< from the picture's foot (0) up
    float                m_w[Levels];   ///< half the width there
};

/**
 * @param[in] kind  a TreeKindE
 * @return the outline that holds its shape (made once from the shape: the widest reach of its cards and trunk round
 *         each height, a little wider for the mipmaps' soft edge and the instances' stretch)
 */
const OutlineS &outlineOf( int kind )
{
    static OutlineS made[TreeKinds];
    static bool     done[TreeKinds] = {};
    OutlineS       &o = made[kind];
    if ( done[kind] ) return o;
    done[kind] = true;
    MeshBuilder mb;
    buildTreeShape( mb, kind );
    const std::vector<float> &p = mb.positions();
    const TreePictureS        pic = treePicture( kind );
    float                     top = 0.0f;
    for ( size_t i = 1; i < p.size(); i += 3 ) top = std::max( top, p[i] );
    // The heights (of the tree): its foot, then up to its top; the picture's heights from them.
    const float y[OutlineS::Levels] = { -pic.m_below, 0.12f, 0.32f, 0.52f, 0.74f, top + 0.01f };
    float       band[OutlineS::Levels - 1] = {};
    for ( size_t i = 0; i + 2 < p.size(); i += 3 )
    {
        const float r = std::hypot( p[i], p[i + 2] );
        for ( int k = 0; k + 1 < OutlineS::Levels; ++k )
            if ( p[i + 1] >= y[k] - 0.02f && p[i + 1] <= y[k + 1] + 0.02f ) band[k] = std::max( band[k], r );
    }
    for ( int k = 0; k < OutlineS::Levels; ++k )
    {
        const float r = std::max( k > 0 ? band[k - 1] : 0.0f, k + 1 < OutlineS::Levels ? band[k] : 0.0f );
        o.m_v[k] = ( y[k] + pic.m_below ) / pic.m_height;
        o.m_w[k] = clampf( ( r * 1.12f + 0.012f ) / pic.m_halfWidth, 0.08f, 1.0f );
    }
    return o;
}

}   // namespace

TreePictureS treePicture( int kind )
{
    // The box holds the widest branches; the young tree is wider than tall pictures are (a quarter of their height
    // either side), so its box is taller than the tree.
    if ( kind == TREE_YOUNG ) return { 0.42f, 1.68f, 0.05f };
    return { 0.32f, 1.28f, 0.03f };
}

void buildTreeShape( MeshBuilder &mb, int kind )
{
    const TreeShapeS &s = Shapes[std::clamp( kind, 0, TreeKinds - 1 )];
    Rng               rng( 7919u * static_cast<uint64_t>( kind ) + 17u );
    const Vector3     up = { 0.0f, 1.0f, 0.0f };
    auto              grey = []( float f, unsigned char a )
    {
        const unsigned char v = static_cast<unsigned char>( clampf( f, 0.0f, 1.0f ) * 255.0f );
        return Color{ v, v, v, a };
    };

    // The trunk: a six-sided cone with bark, from a little under the snow to where the top hides it.
    const int   sides = 6;
    const float y0 = -0.03f, y1 = s.m_trunkTop, r0 = s.m_trunk, r1 = s.m_trunk * 0.12f;
    for ( int i = 0; i < sides; ++i )
    {
        const float   a0 = 2.0f * Pi * i / sides, a1 = 2.0f * Pi * ( i + 1 ) / sides;
        const Vector3 d0 = { std::cos( a0 ), 0.0f, std::sin( a0 ) }, d1 = { std::cos( a1 ), 0.0f, std::sin( a1 ) };
        const Vector3 b0 = d0 * r0 + up * y0, b1 = d1 * r0 + up * y0, t0 = d0 * r1 + up * y1, t1 = d1 * r1 + up * y1;
        const float   s0 = static_cast<float>( i ) / sides, s1 = static_cast<float>( i + 1 ) / sides;
        const Color   c = grey( 0.62f, SolidAlpha );
        // Counter-clockwise seen from outside: the foot round, then up.
        mb.vertex( b0, d0, c, atlas( *s.m_bark, s0, 1.0f ) );
        mb.vertex( t1, d1, c, atlas( *s.m_bark, s1, 0.0f ) );
        mb.vertex( b1, d1, c, atlas( *s.m_bark, s1, 1.0f ) );
        mb.vertex( b0, d0, c, atlas( *s.m_bark, s0, 1.0f ) );
        mb.vertex( t0, d0, c, atlas( *s.m_bark, s0, 0.0f ) );
        mb.vertex( t1, d1, c, atlas( *s.m_bark, s1, 0.0f ) );
    }

    // The layers of branches: each a ring of cards from the trunk outwards, hanging a little near the trunk and more
    // towards the tips, the rings turned against each other so the gaps do not line up. Each card bends once (two
    // quads), so seen from the side a layer has some depth; inside, near the trunk, it is darker.
    for ( int k = 0; k < s.m_layers; ++k )
    {
        const float t = s.m_layers > 1 ? static_cast<float>( k ) / ( s.m_layers - 1 ) : 0.0f;
        const float step = ( s.m_crownTop - s.m_crownBase ) / std::max( s.m_layers - 1, 1 );
        const float y = s.m_crownBase + ( s.m_crownTop - s.m_crownBase ) * t + rng.range( -0.25f, 0.25f ) * step;
        const float reach = s.m_radius * std::pow( std::max( 1.0f - t * 0.92f, 0.02f ), s.m_taper ) + 0.015f;
        const int   cards = static_cast<int>(
            std::lround( lerpf( static_cast<float>( s.m_cardsLow ), static_cast<float>( s.m_cardsHigh ), t ) ) );
        const float turn = k * 2.39996f + rng.range( 0.0f, 1.0f );
        const float layerShade = 0.80f + 0.20f * t;
        for ( int c = 0; c < cards; ++c )
        {
            if ( rng.uniform() < s.m_missing ) continue;
            const float   a = turn + 2.0f * Pi * c / cards + rng.range( -0.25f, 0.25f ) * 2.0f * Pi / cards;
            const Vector3 d = { std::cos( a ), 0.0f, std::sin( a ) }, side = { -std::sin( a ), 0.0f, std::cos( a ) };
            const float   dropIn = s.m_droopIn + rng.range( -0.06f, 0.06f );
            const float   dropOut = s.m_droopOut + rng.range( -0.10f, 0.10f );
            const float   len = 2.0f * reach * rng.range( 0.88f, 1.08f ) / ( std::cos( dropIn ) + std::cos( dropOut ) );
            const float   half = len * s.m_width * 0.5f;
            const Vector3 root = up * y + d * ( s.m_trunk * 0.4f );
            const Vector3 mid = root + ( d * std::cos( dropIn ) - up * std::sin( dropIn ) ) * ( len * 0.5f );
            const Vector3 tip = mid + ( d * std::cos( dropOut ) - up * std::sin( dropOut ) ) * ( len * 0.5f );
            const Vector3 at[3] = { root, mid, tip };
            Vector3       l[3], r[3], n[3];
            Color         col[3];
            for ( int j = 0; j < 3; ++j )
            {
                // A card is flat across, but its edges dip a little (the twigs hang to the sides).
                l[j] = at[j] - side * half - up * ( half * 0.18f * j );
                r[j] = at[j] + side * half - up * ( half * 0.18f * j );
                n[j] = Vector3Normalize( d * ( 0.30f + 0.25f * j ) + up * 0.85f );
                col[j] = grey( layerShade * ( j == 0 ? 0.55f + 0.2f * t : j == 1 ? 0.85f : 1.0f ), CardAlpha );
            }
            for ( int j = 0; j < 2; ++j )
            {
                const float u0 = j * 0.5f, u1 = u0 + 0.5f;
                // Counter-clockwise seen from above: the card's upper side (the snow) is its front.
                mb.vertex( l[j], n[j], col[j], atlas( *s.m_branch, u0, 0.0f ) );
                mb.vertex( r[j], n[j], col[j], atlas( *s.m_branch, u0, 1.0f ) );
                mb.vertex( r[j + 1], n[j + 1], col[j + 1], atlas( *s.m_branch, u1, 1.0f ) );
                mb.vertex( l[j], n[j], col[j], atlas( *s.m_branch, u0, 0.0f ) );
                mb.vertex( r[j + 1], n[j + 1], col[j + 1], atlas( *s.m_branch, u1, 1.0f ) );
                mb.vertex( l[j + 1], n[j + 1], col[j + 1], atlas( *s.m_branch, u1, 0.0f ) );
            }
        }
    }

    // The top: two crossed upright cards with the picture of a treetop, its leader at the very top. Their normals
    // lean outwards from the trunk, so the side towards the sun is the lit one from wherever it is seen.
    if ( s.m_top )
    {
        const float h0 = s.m_topFrom, h1 = 1.0f, half = ( h1 - h0 ) * 0.25f;
        const float turn = rng.range( 0.0f, Pi );
        for ( int q = 0; q < 2; ++q )
        {
            const float   a = turn + q * Pi * 0.5f;
            const Vector3 side = { std::cos( a ), 0.0f, std::sin( a ) };
            const Vector3 lb = up * h0 - side * half, rb = up * h0 + side * half;
            const Vector3 rt = up * h1 + side * half, lt = up * h1 - side * half;
            const Vector3 nl = Vector3Normalize( side * -0.7f + up * 0.7f ),
                          nr = Vector3Normalize( side * 0.7f + up * 0.7f );
            const Color   c = grey( 1.0f, SolidAlpha );
            mb.vertex( lb, nl, c, atlas( *s.m_top, 0.0f, 1.0f ) );
            mb.vertex( rb, nr, c, atlas( *s.m_top, 1.0f, 1.0f ) );
            mb.vertex( rt, nr, c, atlas( *s.m_top, 1.0f, 0.0f ) );
            mb.vertex( lb, nl, c, atlas( *s.m_top, 0.0f, 1.0f ) );
            mb.vertex( rt, nr, c, atlas( *s.m_top, 1.0f, 0.0f ) );
            mb.vertex( lt, nl, c, atlas( *s.m_top, 0.0f, 0.0f ) );
        }
    }
}

void addTree( MeshBuilder &mb, Vector3 base, float tall, Rng &rng )
{
    // Three draws, as the cones took before, so every venue keeps its forest where it was (and the crowd after it).
    const uint64_t a = rng.next(), b = rng.next(), c = rng.next();
    const float    pick = unitOf( a, 0 );
    const int      kind = pick < 0.05f   ? TREE_DEAD
                          : pick < 0.14f ? TREE_YOUNG
                          : pick < 0.32f ? TREE_FIR
                          : pick < 0.66f ? TREE_SPRUCE_A
                                         : TREE_SPRUCE_B;
    if ( kind == TREE_YOUNG ) tall *= lerpf( 0.30f, 0.45f, unitOf( a, 1 ) );
    if ( kind == TREE_DEAD ) tall *= 0.9f;
    const float  wide = lerpf( 0.86f, 1.14f, unitOf( b, 0 ) ), deep = wide * lerpf( 0.9f, 1.1f, unitOf( b, 1 ) );
    const float  turn = unitOf( c, 0 ) * 2.0f * Pi;
    const Matrix place =
        MatrixMultiply( MatrixMultiply( MatrixScale( wide * tall, tall, deep * tall ), MatrixRotateY( turn ) ),
                        MatrixTranslate( base.x, base.y, base.z ) );
    mb.beginPart( base, tall );
    mb.place( kind, place );
    // The far look: the kind's baked picture on a card standing on the trunk's line; the shader turns it to face
    // the view (its normal's x is how far each corner lies to the side) and sways it as the tree would. The card is
    // cut to the tree's outline (outlineOf()), so little of it is empty: fewer pixels to throw away.
    const TreePictureS pic = treePicture( kind );
    const float        half = pic.m_halfWidth * tall * wide, lo = -pic.m_below * tall;
    const float        hi = lo + pic.m_height * tall;
    const float        u0 = static_cast<float>( kind ) / static_cast<float>( TreeKinds );
    const float        u1 = static_cast<float>( kind + 1 ) / static_cast<float>( TreeKinds );
    const Color        white = { 255, 255, 255, FarAlpha };
    auto               corner = [&]( float s, float v )
    {
        const float h = lerpf( lo, hi, v );
        mb.vertex2( { base.x, base.y + h, base.z }, { s * half, 0.0f, 0.0f }, white,
                    { lerpf( u0, u1, 0.5f + 0.5f * s ), v }, { 0.0f, h } );
    };
    const OutlineS &o = outlineOf( kind );
    for ( int k = 0; k + 1 < OutlineS::Levels; ++k )
    {
        corner( -o.m_w[k], o.m_v[k] );
        corner( o.m_w[k], o.m_v[k] );
        corner( o.m_w[k + 1], o.m_v[k + 1] );
        corner( -o.m_w[k], o.m_v[k] );
        corner( o.m_w[k + 1], o.m_v[k + 1] );
        corner( -o.m_w[k + 1], o.m_v[k + 1] );
    }
    mb.endPart();
}

void addSpectator( MeshBuilder &mb, Vector3 feet, Rng &rng )
{
    const Color   jacket = Jackets[rng.below( 9 )];
    const Color   legs = scaleColor( Jackets[rng.below( 9 )], 0.55f );
    const Color   hat = rng.uniform() < 0.6f ? Jackets[rng.below( 9 )] : Color{ 214, 170, 140, 255 };
    const float   phase = rng.range( 0.0f, 6.28f );
    const float   tall = rng.range( 0.9f, 1.1f );
    const float   w = rng.range( 0.19f, 0.23f );
    const Vector2 body = { phase, 0.0f };
    mb.box( feet + Vector3{ 0, 0.40f * tall, 0 }, { w * 0.85f, 0, 0 }, { 0, 0.40f * tall, 0 }, { 0, 0, 0.12f }, legs,
            body );
    mb.box( feet + Vector3{ 0, 1.10f * tall, 0 }, { w, 0, 0 }, { 0, 0.32f * tall, 0 }, { 0, 0, 0.15f }, jacket, body );
    mb.box( feet + Vector3{ 0, 1.58f * tall, 0 }, { 0.11f, 0, 0 }, { 0, 0.13f, 0 }, { 0, 0, 0.11f }, hat, body );
    for ( int s = 0; s < 2; ++s )
    {
        const float   side = s == 0 ? 1.0f : -1.0f;
        const Vector3 shoulder = feet + Vector3{ side * ( w + 0.06f ), 1.38f * tall, 0 };
        mb.setPivot( shoulder );
        mb.box( shoulder + Vector3{ 0, -0.28f * tall, 0 }, { 0.055f, 0, 0 }, { 0, 0.28f * tall, 0 }, { 0, 0, 0.06f },
                jacket, { phase, s == 0 ? 1.0f : 2.0f } );
        mb.clearPivot();
    }
    if ( rng.uniform() < 0.06f )
    {
        const Color   f = Jackets[rng.below( 9 )];
        const Vector3 pole = feet + Vector3{ 0.25f, 0.9f, 0 };
        mb.box( pole + Vector3{ 0, 0.8f, 0 }, { 0.015f, 0, 0 }, { 0, 0.8f, 0 }, { 0, 0, 0.015f }, { 90, 70, 50, 255 },
                body );
        mb.setPivot( pole + Vector3{ 0, 1.6f, 0 } );
        mb.box( pole + Vector3{ 0.45f, 1.35f, 0 }, { 0.45f, 0, 0 }, { 0, 0.25f, 0 }, { 0, 0, 0.01f }, f, { phase, 3.0f } );
        mb.clearPivot();
    }
}

}   // namespace coldgold
