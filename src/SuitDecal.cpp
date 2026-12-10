/**
 * @file SuitDecal.cpp
 * @brief The start number's bib and the snow on the suit.
 * @author Rene Weller
 */
#include "SuitDecal.h"

#include "Assets.h"
#include "MathUtil.h"
#include "Nations.h"

#include <cstring>
#include <map>

namespace coldgold
{

namespace
{

// The bib's picture: the front and the back panel side by side, each 0.4 m across the chest (x -0.2 .. 0.2 of the
// rest pose) and 0.52 m down from the shoulders (y 1.46 .. 0.94), at 640 pixels a metre. The shader (Shaders.h,
// BODY) reads it with the same numbers.
constexpr float BibLeft = -0.2f, BibTop = 1.46f, BibWide = 0.4f, BibHigh = 0.52f;
constexpr int   PanelW = 256, PanelH = 333;
// The snow's picture: the whole body in the rest pose (x -0.96 .. 0.96, y 0 .. 1.92), the front left, the back right.
constexpr float SnowHalf = 0.96f, SnowHigh = 1.92f;
constexpr int   SnowW = 128, SnowH = 128;

/** @return the digits' font for the bibs (Barlow, built into the program; made on first use) */
const Font &bibFont()
{
    static Font font = {};
    static bool tried = false;
    if ( !tried )
    {
        tried = true;
        int                  size = 0;
        const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &size );
        int                  cps[40];
        int                  n = 0;
        for ( int c = '0'; c <= '9'; ++c ) cps[n++] = c;
        for ( int c = 'A'; c <= 'Z'; ++c ) cps[n++] = c;
        cps[n++] = ' ';
        if ( data && size > 0 ) font = LoadFontFromMemory( ".ttf", data, size, 128, cps, n );
        if ( font.glyphCount == 0 ) font = GetFontDefault();
    }
    return font;
}

/**
 * @brief Inside the bib's outline: a vest panel from the hips to the shoulders, a round neckline at the top, its
 *        lower corners rounded.
 * @param[in] x       across (m)
 * @param[in] y       up (m)
 * @param[in] back    the back panel (a higher neckline)
 * @param[in] narrow  the female body's narrower waist and chest
 * @param[in] margin  the outline drawn in by this much (the piping's inner edge)
 * @return inside
 */
bool inBib( float x, float y, bool back, bool narrow, float margin )
{
    const float bottom = 0.975f + margin, top = 1.435f - margin;
    if ( y < bottom || y > top ) return false;
    float hw = lerpf( 0.148f, 0.165f, smooth01( ( y - 0.975f ) / 0.30f ) );
    // Over the shoulders it narrows into the straps.
    hw -= 0.03f * smooth01( ( y - 1.37f ) / 0.065f );
    if ( narrow ) hw *= 0.86f;
    hw -= margin;
    const float ax = std::fabs( x );
    if ( ax > hw ) return false;
    // The lower corners, rounded.
    const float r = 0.022f;
    if ( y < bottom + r && ax > hw - r && std::hypot( ax - ( hw - r ), y - ( bottom + r ) ) > r ) return false;
    // The neckline.
    const float neck = ( back ? 0.068f : 0.082f ) + margin;
    return x * x + ( y - 1.445f ) * ( y - 1.445f ) > neck * neck;
}

/**
 * @brief Paints one panel of a bib.
 * @param[in,out] image   the bib's picture
 * @param[in]     x0      the panel's left edge in it (pixels)
 * @param[in]     back    the back panel
 * @param[in]     number  the start number
 * @param[in]     code    the nation's three letters
 * @param[in]     female  the female body
 */
void paintPanel( Image &image, int x0, bool back, int number, const std::string &code, bool female )
{
    const NationS &n = nation( code );
    Color *const   px = static_cast<Color *>( image.data );
    // The piping in the nation's suit colour (its second where the first is white), the cloth white.
    Color edge = n.m_suit[0];
    if ( edge.r + edge.g + edge.b > 600 ) edge = n.m_suit[1];
    const Color cloth = { 246, 246, 248, 255 };
    for ( int j = 0; j < PanelH; ++j )
        for ( int i = 0; i < PanelW; ++i )
        {
            int inside = 0, r = 0, g = 0, b = 0;
            for ( int s = 0; s < 4; ++s )
            {
                const float u = ( static_cast<float>( i ) + 0.25f + 0.5f * static_cast<float>( s % 2 ) ) / PanelW;
                const float v = ( static_cast<float>( j ) + 0.25f + 0.5f * static_cast<float>( s / 2 ) ) / PanelH;
                const float x = BibLeft + u * BibWide, y = BibTop - v * BibHigh;
                if ( !inBib( x, y, back, female, 0.0f ) ) continue;
                ++inside;
                // The nation's colours in three bands along the hem, the piping round the rest.
                Color c = cloth;
                if ( y < 1.043f )
                    c = n.m_colors[y > 1.021f ? 0 : y > 0.999f ? 1 : 2];
                else if ( !inBib( x, y, back, female, 0.007f ) )
                    c = edge;
                r += c.r;
                g += c.g;
                b += c.b;
            }
            if ( inside == 0 ) continue;
            px[j * image.width + x0 + i] = { static_cast<unsigned char>( r / inside ),
                                             static_cast<unsigned char>( g / inside ),
                                             static_cast<unsigned char>( b / inside ),
                                             static_cast<unsigned char>( inside * 255 / 4 ) };
        }
    auto toPx = [&]( float x, float y )
    { return Vector2{ x0 + ( x - BibLeft ) / BibWide * PanelW, ( BibTop - y ) / BibHigh * PanelH }; };
    const Font &font = bibFont();
    // The start number in the middle, black and heavy (drawn a few times, a little apart).
    const std::string num = std::to_string( number );
    const float       size = 0.19f / BibHigh * PanelH;
    const Vector2     m = MeasureTextEx( font, num.c_str(), size, 0.0f );
    const Vector2     at = toPx( 0.0f, 1.272f );
    for ( int k = 0; k < 9; ++k )
    {
        const Vector2 o = { static_cast<float>( k % 3 - 1 ) * 2.2f, static_cast<float>( k / 3 - 1 ) * 2.0f };
        ImageDrawTextEx( &image, font, num.c_str(), { at.x - m.x * 0.5f + o.x, at.y + o.y }, size, 0.0f,
                         { 22, 24, 30, 255 } );
    }
    // Above it the nation: its flag and its letters.
    const float   fs = 0.034f / BibHigh * PanelH;
    const Vector2 f0 = toPx( -0.105f, 1.352f ), f1 = toPx( -0.045f, 1.312f );
    paintFlag( image, { f0.x, f0.y, f1.x - f0.x, f1.y - f0.y }, code );
    const std::string letters = n.m_code;
    for ( int k = 0; k < 2; ++k )
        ImageDrawTextEx( &image, font, letters.c_str(), { toPx( -0.033f, 0.0f ).x + k * 1.0f, f0.y - fs * 0.12f }, fs,
                         1.0f, { 22, 24, 30, 255 } );
    // Under it the event's name, small.
    const float       es = 0.026f / BibHigh * PanelH;
    const std::string ev = "COLD GOLD";
    const Vector2     em = MeasureTextEx( font, ev.c_str(), es, 2.0f );
    const Vector2     ea = toPx( 0.0f, 1.082f );
    for ( int k = 0; k < 2; ++k )
        ImageDrawTextEx( &image, font, ev.c_str(), { ea.x - em.x * 0.5f + k * 0.8f, ea.y }, es, 2.0f,
                         { 40, 70, 150, 255 } );
}

/** @brief A bib's picture on the graphics card. */
struct BibS
{
    Texture2D m_texture = {};   ///< front and back
    unsigned  m_used = 0;       ///< when it was last asked for
};

/**
 * @param[in] number  the start number
 * @param[in] code    the nation's three letters
 * @param[in] female  the female body
 * @return the bib's picture (made on first use; the last two dozen are kept)
 */
const Texture2D &bibTexture( int number, const std::string &code, bool female )
{
    static std::map<std::string, BibS> cache;
    static unsigned                    clock = 0;
    const std::string key = std::to_string( number ) + ":" + nation( code ).m_code + ( female ? ":f" : ":m" );
    ++clock;
    auto it = cache.find( key );
    if ( it != cache.end() )
    {
        it->second.m_used = clock;
        return it->second.m_texture;
    }
    if ( cache.size() >= 24 )
    {
        auto oldest = cache.begin();
        for ( auto i = cache.begin(); i != cache.end(); ++i )
            if ( i->second.m_used < oldest->second.m_used ) oldest = i;
        UnloadTexture( oldest->second.m_texture );
        cache.erase( oldest );
    }
    Image image = GenImageColor( 2 * PanelW, PanelH, BLANK );
    paintPanel( image, 0, false, number, code, female );
    paintPanel( image, PanelW, true, number, code, female );
    BibS b;
    b.m_texture = LoadTextureFromImage( image );
    UnloadImage( image );
    GenTextureMipmaps( &b.m_texture );
    SetTextureFilter( b.m_texture, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( b.m_texture, TEXTURE_WRAP_CLAMP );
    b.m_used = clock;
    return cache.emplace( key, b ).first->second.m_texture;
}

/** @brief A part of the body that can lie in the snow: a bone, or the middle between it and the next. */
struct PartS
{
    const char *m_from;     ///< the bone
    const char *m_to;       ///< the next one (null: the bone itself)
    float       m_radius;   ///< how thick the body is there (m)
};

const PartS Parts[] = { { "pelvis", nullptr, 0.15f },          { "spine_02", nullptr, 0.15f },
                        { "spine_03", "neck_01", 0.15f },      { "upperarm_l", "lowerarm_l", 0.07f },
                        { "lowerarm_l", "hand_l", 0.06f },     { "hand_l", nullptr, 0.05f },
                        { "upperarm_r", "lowerarm_r", 0.07f }, { "lowerarm_r", "hand_r", 0.06f },
                        { "hand_r", nullptr, 0.05f },          { "thigh_l", "calf_l", 0.09f },
                        { "calf_l", "foot_l", 0.07f },         { "thigh_r", "calf_r", 0.09f },
                        { "calf_r", "foot_r", 0.07f } };

}   // namespace

SuitSnow::~SuitSnow()
{
    if ( m_texture.id > 0 ) UnloadTexture( m_texture );
}

void SuitSnow::clear()
{
    if ( !m_any ) return;
    std::fill( m_mask.begin(), m_mask.end(), static_cast<unsigned char>( 0 ) );
    m_any = false;
    m_dirty = true;
}

void SuitSnow::splat( float x, float y, bool back, float radius, float amount )
{
    if ( m_mask.empty() ) m_mask.assign( static_cast<size_t>( 2 * SnowW ) * SnowH, 0 );
    // A patch is a few blobs round the point, each a little off and of its own size: snow sticks unevenly.
    const float pxm = SnowW / ( 2.0f * SnowHalf );   // pixels a metre
    for ( int k = 0; k < 3; ++k )
    {
        m_seed = m_seed * 1664525u + 1013904223u;
        const float ox = ( static_cast<float>( ( m_seed >> 8 ) & 255u ) / 255.0f - 0.5f ) * radius * 0.9f;
        const float oy = ( static_cast<float>( ( m_seed >> 16 ) & 255u ) / 255.0f - 0.5f ) * radius * 0.9f;
        const float rr = radius * ( 0.55f + 0.35f * static_cast<float>( ( m_seed >> 24 ) & 255u ) / 255.0f );
        const float cx = ( x + ox + SnowHalf ) * pxm + ( back ? SnowW : 0 ), cy = ( SnowHigh - y - oy ) * pxm;
        const float rp = std::max( rr * pxm, 1.0f );
        const int   i0 = std::max( static_cast<int>( cx - rp ) - 1, back ? SnowW : 0 );
        const int   i1 = std::min( static_cast<int>( cx + rp ) + 1, back ? 2 * SnowW - 1 : SnowW - 1 );
        const int   j0 = std::max( static_cast<int>( cy - rp ) - 1, 0 ),
                    j1 = std::min( static_cast<int>( cy + rp ) + 1, SnowH - 1 );
        for ( int j = j0; j <= j1; ++j )
            for ( int i = i0; i <= i1; ++i )
            {
                const float d =
                    std::hypot( static_cast<float>( i ) + 0.5f - cx, static_cast<float>( j ) + 0.5f - cy ) / rp;
                if ( d >= 1.0f ) continue;
                const float    w = ( 1.0f - d * d ) * ( 1.0f - d * d );
                unsigned char &m = m_mask[static_cast<size_t>( j ) * 2 * SnowW + i];
                m = static_cast<unsigned char>(
                    std::max( static_cast<float>( m ), std::min( 180.0f, m + amount * w * 255.0f ) ) );
            }
    }
    m_any = true;
    m_dirty = true;
}

void SuitSnow::touch( const SkinModel &model, const std::vector<Transform> &pose, const Matrix &world,
                      const std::function<float( float x, float z )> &ground, float dt )
{
    if ( pose.empty() ) return;
    // The world's down in the model's space (the model's axes are the matrix's columns).
    const Vector3 down = { -world.m1, -world.m5, -world.m9 };
    for ( const PartS &part : Parts )
    {
        const int a = model.bone( part.m_from ), b = part.m_to ? model.bone( part.m_to ) : a;
        if ( a < 0 || b < 0 || a >= static_cast<int>( pose.size() ) || b >= static_cast<int>( pose.size() ) ) continue;
        const Vector3 posed = ( pose[a].translation + pose[b].translation ) * 0.5f;
        const Vector3 p = Vector3Transform( posed, world );
        const float   h = p.y - ground( p.x, p.z );
        const float   reach = part.m_radius + 0.05f;
        if ( h > reach ) continue;
        // The side that lies on the snow, in the rest pose: the down direction turned back by the bone's turn.
        const Quaternion turn =
            QuaternionMultiply( pose[a].rotation, QuaternionInvert( model.bindPose( a ).rotation ) );
        const Vector3 side = Vector3RotateByQuaternion( down, QuaternionInvert( turn ) );
        const Vector3 rest =
            ( model.bindPose( a ).translation + model.bindPose( b ).translation ) * 0.5f + side * part.m_radius;
        const float press = smooth01( ( reach - h ) / 0.08f ) * std::min( dt * 1.1f, 1.0f );
        // Lying on the front or the back: that side; on a flank: a little of both.
        if ( side.z > 0.25f ) splat( rest.x, rest.y, false, part.m_radius * 1.1f, press );
        if ( side.z < -0.25f ) splat( rest.x, rest.y, true, part.m_radius * 1.1f, press );
        if ( std::fabs( side.z ) <= 0.25f )
        {
            splat( rest.x, rest.y, false, part.m_radius * 0.8f, press * 0.4f );
            splat( rest.x, rest.y, true, part.m_radius * 0.8f, press * 0.4f );
        }
    }
}

const Texture2D &SuitSnow::texture() const
{
    if ( m_texture.id == 0 )
    {
        Image image = GenImageColor( 2 * SnowW, SnowH, BLACK );
        ImageFormat( &image, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE );
        m_texture = LoadTextureFromImage( image );
        UnloadImage( image );
        SetTextureFilter( m_texture, TEXTURE_FILTER_BILINEAR );
        SetTextureWrap( m_texture, TEXTURE_WRAP_CLAMP );
        m_dirty = !m_mask.empty();
    }
    if ( m_dirty && !m_mask.empty() && m_texture.id > 0 ) UpdateTexture( m_texture, m_mask.data() );
    m_dirty = false;
    return m_texture;
}

SuitMaterial::SuitMaterial( const Material &body, int bib, const std::string &nation, bool female,
                            const SuitSnow *snow )
{
    m_material = body;
    if ( body.maps ) std::memcpy( m_maps, body.maps, sizeof( m_maps ) );
    m_material.maps = m_maps;
    // The shader learns from the colour what lies on the suit: green off, a bib; blue off, snow (the BODY mode keeps
    // no other use for it).
    const bool hasBib = bib > 0, hasSnow = snow && snow->any();
    m_maps[MATERIAL_MAP_DIFFUSE].color = { 255, static_cast<unsigned char>( hasBib ? 0 : 255 ),
                                           static_cast<unsigned char>( hasSnow ? 0 : 255 ), 255 };
    if ( hasBib ) m_maps[MATERIAL_MAP_SPECULAR].texture = bibTexture( bib, nation, female );
    if ( hasSnow ) m_maps[MATERIAL_MAP_NORMAL].texture = snow->texture();
}

}   // namespace coldgold
