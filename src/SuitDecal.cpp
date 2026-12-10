/**
 * @file SuitDecal.cpp
 * @brief The snow on the suit.
 * @author Rene Weller
 */
#include "SuitDecal.h"

#include "MathUtil.h"

#include <cstring>

namespace coldgold
{

namespace
{

// The snow's picture: the whole body in the rest pose (x -0.96 .. 0.96, y 0 .. 1.92), the front left, the back right.
constexpr float SnowHalf = 0.96f, SnowHigh = 1.92f;
constexpr int   SnowW = 128, SnowH = 128;

/** @brief A part of the body that can lie in the snow: a bone, or the middle between it and the next. */
struct PartS
{
    const char *m_from;     ///< the bone
    const char *m_to;       ///< the next one (null: the bone itself)
    float       m_radius;   ///< how thick the body is there (m)
};

const PartS Parts[] = { { "pelvis", nullptr, 0.15f },        { "spine_02", nullptr, 0.15f },     { "spine_03", "neck_01", 0.15f },
                        { "upperarm_l", "lowerarm_l", 0.07f }, { "lowerarm_l", "hand_l", 0.06f }, { "hand_l", nullptr, 0.05f },
                        { "upperarm_r", "lowerarm_r", 0.07f }, { "lowerarm_r", "hand_r", 0.06f }, { "hand_r", nullptr, 0.05f },
                        { "thigh_l", "calf_l", 0.09f },       { "calf_l", "foot_l", 0.07f },     { "thigh_r", "calf_r", 0.09f },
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
        const int   j0 = std::max( static_cast<int>( cy - rp ) - 1, 0 ), j1 = std::min( static_cast<int>( cy + rp ) + 1, SnowH - 1 );
        for ( int j = j0; j <= j1; ++j )
            for ( int i = i0; i <= i1; ++i )
            {
                const float d = std::hypot( static_cast<float>( i ) + 0.5f - cx, static_cast<float>( j ) + 0.5f - cy ) / rp;
                if ( d >= 1.0f ) continue;
                const float    w = ( 1.0f - d * d ) * ( 1.0f - d * d );
                unsigned char &m = m_mask[static_cast<size_t>( j ) * 2 * SnowW + i];
                m = static_cast<unsigned char>( std::max( static_cast<float>( m ), std::min( 180.0f, m + amount * w * 255.0f ) ) );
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
        const Quaternion turn = QuaternionMultiply( pose[a].rotation, QuaternionInvert( model.bindPose( a ).rotation ) );
        const Vector3    side = Vector3RotateByQuaternion( down, QuaternionInvert( turn ) );
        const Vector3    rest = ( model.bindPose( a ).translation + model.bindPose( b ).translation ) * 0.5f + side * part.m_radius;
        const float      press = smooth01( ( reach - h ) / 0.08f ) * std::min( dt * 1.1f, 1.0f );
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

SuitMaterial::SuitMaterial( const Material &body, const SuitSnow *snow )
{
    m_material = body;
    if ( body.maps ) std::memcpy( m_maps, body.maps, sizeof( m_maps ) );
    m_material.maps = m_maps;
    // The shader learns from the colour what lies on the suit: blue off, snow (the BODY mode keeps no other use
    // for it).
    const bool hasSnow = snow && snow->any();
    m_maps[MATERIAL_MAP_DIFFUSE].color = { 255, 255, static_cast<unsigned char>( hasSnow ? 0 : 255 ), 255 };
    if ( hasSnow ) m_maps[MATERIAL_MAP_NORMAL].texture = snow->texture();
}

}   // namespace coldgold
