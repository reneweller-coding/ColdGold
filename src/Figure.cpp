/**
 * @file Figure.cpp
 * @brief The skinned jumper.
 * @author Rene Weller
 */
#include "Figure.h"

#include "MeshBuilder.h"
#include "SuitDecal.h"

namespace coldgold
{

namespace
{

/** @brief A posture of the sport, in the ski frame (x left, y up from the ski, z forward). */
struct PresetS
{
    Vector3 m_pelvis;   ///< pelvis bone
    float   m_lean;     ///< spine's lean forward from upright (deg)
    float   m_nod;      ///< head's nod relative to the spine (deg, negative: looks up)
    Vector3 m_handL;    ///< left hand
    Vector3 m_handR;    ///< right hand
    Vector3 m_footL;    ///< left ankle
    Vector3 m_footR;    ///< right ankle
    float   m_spread;   ///< 0..1 skis in a V
};

/**
 * @brief Blends presets.
 * @param[in] a  sum so far
 * @param[in] b  preset
 * @param[in] w  its weight
 */
void accumulate( PresetS &a, const PresetS &b, float w )
{
    a.m_pelvis = a.m_pelvis + b.m_pelvis * w;
    a.m_lean += b.m_lean * w;
    a.m_nod += b.m_nod * w;
    a.m_handL = a.m_handL + b.m_handL * w;
    a.m_handR = a.m_handR + b.m_handR * w;
    a.m_footL = a.m_footL + b.m_footL * w;
    a.m_footR = a.m_footR + b.m_footR * w;
    a.m_spread += b.m_spread * w;
}

/**
 * @brief A mirrored pair of hands or feet.
 * @param[in] p  the left one
 * @return the right one
 */
Vector3 mirror( Vector3 p )
{
    return { -p.x, p.y, p.z };
}

/**
 * @brief Builds one ski: the binding at the origin, the tip bent up at +z.
 * @param[in] top  colour of the top
 * @return the mesh
 */
Mesh buildSki( Color top )
{
    MeshBuilder mb;
    const float w = 0.058f, t = 0.012f;
    const Color side = scaleColor( top, 0.55f );
    const Color sole = { 30, 30, 34, 255 };
    // The body of the ski as segments along z, the last ones rising into the tip.
    const float z[] = { -1.05f, 1.30f, 1.40f, 1.48f, 1.55f, 1.60f };
    const float y[] = { 0.0f, 0.0f, 0.012f, 0.035f, 0.07f, 0.11f };
    for ( int i = 0; i + 1 < 6; ++i )
    {
        const Vector3 a = { 0, y[i], z[i] }, b = { 0, y[i + 1], z[i + 1] };
        const Vector3 lx = { w, 0, 0 }, up = { 0, t, 0 };
        mb.quad( a - lx + up, a + lx + up, b + lx + up, b - lx + up, i == 0 ? top : top );
        mb.quad( a - lx - up, b - lx - up, b + lx - up, a + lx - up, sole );
        mb.quad( a + lx - up, b + lx - up, b + lx + up, a + lx + up, side );
        mb.quad( a - lx - up, a - lx + up, b - lx + up, b - lx - up, side );
    }
    mb.quad( { -w, -t, -1.05f }, { w, -t, -1.05f }, { w, t, -1.05f }, { -w, t, -1.05f }, side );
    // A dark stripe down the middle and the binding.
    mb.quad( { -0.012f, t + 0.001f, -1.0f }, { 0.012f, t + 0.001f, -1.0f }, { 0.012f, t + 0.001f, 1.25f },
             { -0.012f, t + 0.001f, 1.25f }, { 20, 20, 24, 255 } );
    mb.cube( { 0, t + 0.02f, -0.02f }, { 0.08f, 0.04f, 0.32f }, { 40, 40, 46, 255 } );
    return mb.build();
}

}   // namespace

bool Figure::load( const std::string &assets )
{
    const std::string dir = assets + "/models/quaternius/";
    const char *const bodies[2] = { "Superhero_Male_FullBody.gltf", "Superhero_Female_FullBody.gltf" };
    for ( int b = 0; b < 2; ++b )
    {
        if ( !FileExists( ( dir + bodies[b] ).c_str() ) ) return false;
        if ( !m_body[b].load( dir + bodies[b], dir + "anim_library2.glb" ) ) return false;
        m_body[b].addClips( dir + "anim_library.glb", { "Idle_Loop", "Sprint_Loop", "Sitting_Idle_Loop", "Jog_Fwd_Loop",
                                                        "Walk_Loop", "Crouch_Idle_Loop" } );
        m_body[b].addClips( dir + "anim_library2.glb", { "A_TPose", "Idle_FoldArms_Loop", "Yes" } );
        m_idle[b] = m_body[b].clip( "Idle_Loop" );
        m_tpose[b] = m_body[b].clip( "A_TPose" );
        if ( m_idle[b] < 0 || m_tpose[b] < 0 ) return false;
        for ( int i = 0; i < m_body[b].m_body.meshCount; ++i )
        {
            Texture2D &t =
                m_body[b].m_body.materials[m_body[b].m_body.meshMaterial[i]].maps[MATERIAL_MAP_ALBEDO].texture;
            if ( t.id > 0 )
            {
                GenTextureMipmaps( &t );
                SetTextureFilter( t, TEXTURE_FILTER_TRILINEAR );
            }
        }
    }
    m_ski = buildSki( WHITE );
    m_helmet = GenMeshSphere( 0.135f, 12, 16 );
    m_goggles = GenMeshCube( 0.20f, 0.055f, 0.05f );
    m_pole = GenMeshCylinder( 0.011f, 1.22f, 6 );
    m_ready = true;
    return true;
}

void Figure::unload()
{
    if ( !m_ready ) return;
    for ( SkinModel &b : m_body ) UnloadModel( b.m_body );
    UnloadMesh( m_ski );
    UnloadMesh( m_helmet );
    UnloadMesh( m_goggles );
    UnloadMesh( m_pole );
    m_ready = false;
}

void Figure::update( const PoseS &pose, float cheer, const OutfitS &outfit, float dt )
{
    if ( !m_ready ) return;
    m_time += dt;
    m_which = outfit.m_female ? 1 : 0;
    m_alpine = outfit.m_alpine;
    const SkinModel &m = m_body[m_which];
    // The base: the symmetric T-pose for the postures of the sport (the idle clip stands crooked, one shoulder
    // higher), blended towards the idle clip where the jumper just stands or sits, for its life.
    m.sample( m_tpose[m_which], 0.0f, m_posed );
    const float relaxed = clampf( pose.m_stand + pose.m_sit, 0.0f, 1.0f ) * 0.7f;
    if ( relaxed > 0.01f )
    {
        static thread_local std::vector<Transform> idle;
        m_state.m_clip = m_idle[m_which];
        m_state.m_prev = -1;
        m_state.m_time = m_time;
        m.posed( m_state, idle );
        SkinModel::mix( m_posed, idle, relaxed );
    }

    // The presets (feet as ankles on the skis, hands where they go).
    // In the track the skis run 0.22 m apart, centre to centre (the grooves of World::buildStructures()).
    const Vector3 feet = { 0.11f, 0.095f, -0.09f };
    // Upright off the table, laid flat over the skis as the V opens.
    const float   lean = lerpf( 52.0f, 70.0f, clampf( pose.m_vSpread, 0.0f, 1.0f ) );
    const float   rad = lean * DegToRad;
    const float   spreadX = 0.11f + 0.16f;
    const Vector3 flyFoot = { spreadX, 0.095f, -0.09f };
    const Vector3 flyPelvis =
        Vector3{ 0.0f, 0.095f, -0.09f } + Vector3{ 0.0f, std::cos( rad ), std::sin( rad ) } * 0.86f;
    const Vector3 flyHand = flyPelvis + Vector3{ 0.30f, 0.06f, -0.10f };
    // On the bar: the hips on it, behind the feet; upright to the world, so leaning back against the steep track.
    const PresetS sit = {
        { 0, 0.60f, -0.44f }, -6, 12, { 0.30f, 0.60f, -0.36f }, mirror( { 0.30f, 0.60f, -0.36f } ), feet,
        mirror( feet ),       0
    };
    // The tuck; held deeper for a take-off by releasing: the hips lower and further back, the chest flat on the thighs.
    const float   deep = clampf( pose.m_deep, 0.0f, 1.0f );
    const PresetS tuck = { { 0, lerpf( 0.55f, 0.45f, deep ), lerpf( -0.22f, -0.29f, deep ) },
                           lerpf( 76.0f, 85.0f, deep ),
                           lerpf( -58.0f, -64.0f, deep ),
                           { 0.24f, 0.46f, -0.36f },
                           mirror( { 0.24f, 0.46f, -0.36f } ),
                           feet,
                           mirror( feet ),
                           0 };
    const PresetS extend = {
        { 0, 0.92f, 0.12f }, 48, -25, { 0.30f, 0.80f, -0.42f }, mirror( { 0.30f, 0.80f, -0.42f } ), feet,
        mirror( feet ),      0
    };
    const PresetS flight = { flyPelvis, lean + 6.0f, -48, flyHand, mirror( flyHand ), flyFoot, mirror( flyFoot ), 1 };
    const PresetS telemark = { { 0, 0.66f, -0.12f },
                               18,
                               0,
                               { 0.72f, 1.05f, 0.25f },
                               mirror( { 0.72f, 1.05f, 0.25f } ),
                               { 0.12f, 0.095f, 0.28f },
                               { -0.12f, 0.17f, -0.48f },
                               0 };
    const PresetS stand = {
        { 0, 0.90f, -0.05f }, 8, 0, { 0.34f, 0.86f, 0.05f }, mirror( { 0.34f, 0.86f, 0.05f } ), feet, mirror( feet ), 0
    };
    const PresetS fall = { { 0, 0.22f, -0.35f },
                           -65,
                           20,
                           { 0.60f, 0.30f, -0.50f },
                           mirror( { 0.60f, 0.30f, -0.50f } ),
                           { 0.15f, 0.15f, 0.40f },
                           { -0.15f, 0.20f, 0.30f },
                           0 };

    const float    w[7] = { pose.m_sit,      pose.m_tuck,  pose.m_extend, pose.m_flight,
                            pose.m_telemark, pose.m_stand, pose.m_fall };
    const PresetS *presets[7] = { &sit, &tuck, &extend, &flight, &telemark, &stand, &fall };
    float          sum = 0.0f;
    for ( float v : w ) sum += v;
    PresetS p = {};
    if ( sum < 1e-3f )
        p = stand;
    else
        for ( int i = 0; i < 7; ++i ) accumulate( p, *presets[i], w[i] / sum );
    p.m_spread = clampf( pose.m_vSpread, 0.0f, 1.0f ) * ( w[3] / std::max( sum, 1e-3f ) );
    // The feet move apart for the V.
    p.m_footL.x = lerpf( p.m_footL.x, spreadX, p.m_spread );
    p.m_footR.x = lerpf( p.m_footR.x, -spreadX, p.m_spread );
    // On the skeleton: hips, spine, head, legs, feet, arms.
    std::vector<Transform> &P = m_posed;
    const int               pelvis = m.bone( "pelvis" ), spine = m.bone( "spine_01" ), neck = m.bone( "neck_01" );
    m.shift( P, pelvis, p.m_pelvis - P[pelvis].translation );
    {
        const Vector3 now = Vector3Normalize( P[neck].translation - P[spine].translation );
        const float   l = p.m_lean * DegToRad;
        const Vector3 want = { 0.0f, std::cos( l ), std::sin( l ) };
        m.turn( P, spine, QuaternionFromVector3ToVector3( now, want ), P[spine].translation );
    }
    m.turn( P, neck, QuaternionFromAxisAngle( { 1, 0, 0 }, p.m_nod * DegToRad ), P[neck].translation );
    const char *sides[2] = { "_l", "_r" };
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        const int         thigh = m.bone( "thigh" + sfx ), calf = m.bone( "calf" + sfx ), foot = m.bone( "foot" + sfx );
        const int         ball = m.bone( "ball" + sfx );
        const Vector3     target = s == 0 ? p.m_footL : p.m_footR;
        m.reach( P, thigh, calf, foot, target, { s == 0 ? 0.15f : -0.15f, 0.0f, 1.0f } );
        // The foot flat on its ski (turned out with the V).
        const float   yaw = ( s == 0 ? 1.0f : -1.0f ) * 12.0f * DegToRad * p.m_spread;
        const Vector3 along = { std::sin( yaw ) * 0.896f, -0.445f, std::cos( yaw ) * 0.896f };
        const Vector3 now = Vector3Normalize( P[ball].translation - P[foot].translation );
        m.turn( P, foot, QuaternionFromVector3ToVector3( now, along ), P[foot].translation );
        // The ski under it.
        const Vector3 ankle = P[foot].translation;
        Matrix        ski = MatrixMultiply( MatrixScale( 1.0f, 1.0f, outfit.m_alpine ? 0.74f : 1.0f ), MatrixRotateY( yaw ) );
        ski = MatrixMultiply( ski, MatrixTranslate( ankle.x, 0.0f, ankle.z + 0.02f ) );
        if ( s == 0 )
            m_skiL = ski;
        else
            m_skiR = ski;
    }

    // The arms. In the tuck, at the take-off and in the air they lie along the body: their targets are taken from
    // the shoulders where the spine's turn left them, a little out and behind, the elbows to the back. On the bar,
    // in the telemark, standing and in a fall the hands go to places of their own.
    const Vector3 axis = Vector3Normalize( P[neck].translation - P[pelvis].translation );
    const Vector3 lateral = { 1.0f, 0.0f, 0.0f };
    const Vector3 back = Vector3Normalize( Vector3CrossProduct( axis, lateral ) );
    const float   total = std::max( sum, 1e-3f );
    for ( int s = 0; s < 2; ++s )
    {
        const std::string sfx = sides[s];
        const float       side = s == 0 ? 1.0f : -1.0f;
        const int upper = m.bone( "upperarm" + sfx ), lower = m.bone( "lowerarm" + sfx ), hand = m.bone( "hand" + sfx );
        const Vector3 shoulder = P[upper].translation;
        auto along = [&]( float down, float out, float behind ) {
            return shoulder - axis * down + lateral * ( side * out ) + back * behind;
        };
        auto own = [&]( const PresetS &q ) { return s == 0 ? q.m_handL : q.m_handR; };
        Vector3 target = { 0.0f, 0.0f, 0.0f };
        if ( sum < 1e-3f )
            target = own( stand );
        else
        {
            // tuck: close behind the hips (jumping), or in front of the knees, the poles under the arms (alpine)
            target = target + ( m_alpine ? along( -0.12f, 0.16f, -0.40f ) : along( 0.44f, -0.03f, 0.12f ) ) * ( w[1] / total );
            target = target + along( 0.40f, 0.02f, 0.20f ) * ( w[2] / total );    // take-off: swung back
            target = target + along( 0.48f, 0.02f, 0.07f ) * ( w[3] / total );    // flight: along the sides
            target = target + own( sit ) * ( w[0] / total ) + own( telemark ) * ( w[4] / total ) +
                     own( stand ) * ( w[5] / total ) + own( fall ) * ( w[6] / total );
        }
        // Arms up for a good jump: the shoulders rise with them.
        if ( cheer > 0.0f )
        {
            target = Vector3Lerp( target, Vector3{ side * 0.30f, 2.02f, 0.10f }, cheer );
            const int clavicle = m.bone( "clavicle" + sfx );
            m.turn( P, clavicle, QuaternionFromAxisAngle( { 0, 0, 1 }, side * 22.0f * DegToRad * cheer ),
                    P[clavicle].translation );
        }
        // A broken flight: the arms circle.
        if ( pose.m_flail > 0.01f )
        {
            const float   a = m_time * 11.0f + ( s == 0 ? 0.0f : 2.0f );
            const Vector3 circle = P[upper].translation + lateral * ( side * 0.42f ) + back * ( 0.32f * std::sin( a ) ) +
                                   axis * ( 0.32f * std::cos( a ) );
            target = Vector3Lerp( target, circle, pose.m_flail );
        }
        m.reach( P, upper, lower, hand, target, back + lateral * ( side * 0.4f ) );
        if ( m_alpine )
        {
            // The pole from the grip, back along the body and down.
            const Vector3 grip = P[hand].translation;
            const Vector3 dir = Vector3Normalize( axis * -0.8f + Vector3{ 0.0f, -0.35f, 0.0f } + lateral * ( side * 0.06f ) );
            Vector3       ax = Vector3CrossProduct( dir, { 0.0f, 0.0f, 1.0f } );
            ax = Vector3Length( ax ) < 1e-3f ? Vector3{ 1.0f, 0.0f, 0.0f } : Vector3Normalize( ax );
            const Vector3 az = Vector3CrossProduct( ax, dir );
            const Vector3 at = grip - dir * 0.08f;
            Matrix        pm = MatrixIdentity();
            pm.m0 = ax.x, pm.m1 = ax.y, pm.m2 = ax.z;
            pm.m4 = dir.x, pm.m5 = dir.y, pm.m6 = dir.z;
            pm.m8 = az.x, pm.m9 = az.y, pm.m10 = az.z;
            pm.m12 = at.x, pm.m13 = at.y, pm.m14 = at.z;
            ( s == 0 ? m_poleL : m_poleR ) = pm;
        }
    }

    // Helmet and goggles ride on the head.
    {
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( up, fwd );
        const Vector3    centre = P[head].translation + up * 0.10f + fwd * 0.01f;
        m_helmetAt = MatrixTranslate( centre.x, centre.y, centre.z );
        const Vector3 g = centre + fwd * 0.115f - up * 0.02f;
        Matrix        b = MatrixIdentity();
        b.m0 = left.x, b.m1 = left.y, b.m2 = left.z;
        b.m4 = up.x, b.m5 = up.y, b.m6 = up.z;
        b.m8 = fwd.x, b.m9 = fwd.y, b.m10 = fwd.z;
        b.m12 = g.x, b.m13 = g.y, b.m14 = g.z;
        m_gogglesAt = b;
    }
    m.skin( P, m_bones );
}

namespace
{

const DesignS Designs[DesignCount] = {
    { "Klassik", "Classic", { 30, 90, 200, 255 }, { 240, 240, 245, 255 }, { 20, 40, 110, 255 }, { 235, 235, 240, 255 }, { 250, 200, 30, 255 }, 0, false },
    { "Signal", "Signal", { 200, 30, 40, 255 }, { 245, 245, 245, 255 }, { 40, 40, 46, 255 }, { 200, 30, 40, 255 }, { 240, 240, 240, 255 }, 0, false },
    { "Nachtflug", "Night flight", { 30, 30, 36, 255 }, { 230, 180, 40, 255 }, { 20, 20, 26, 255 }, { 230, 180, 40, 255 }, { 30, 30, 36, 255 }, 150, false },
    { "Gletscher", "Glacier", { 120, 200, 240, 255 }, { 250, 250, 255, 255 }, { 40, 90, 140, 255 }, { 250, 250, 255, 255 }, { 120, 200, 240, 255 }, 300, false },
    { "Tanne", "Fir", { 30, 110, 60, 255 }, { 240, 240, 240, 255 }, { 20, 50, 30, 255 }, { 30, 110, 60, 255 }, { 240, 240, 240, 255 }, 500, false },
    { "Polarlicht", "Aurora", { 100, 50, 170, 255 }, { 60, 220, 200, 255 }, { 30, 20, 60, 255 }, { 60, 220, 200, 255 }, { 100, 50, 170, 255 }, 800, false },
    { "Lava", "Lava", { 240, 110, 20, 255 }, { 30, 30, 30, 255 }, { 60, 20, 10, 255 }, { 30, 30, 30, 255 }, { 240, 110, 20, 255 }, 1200, false },
    { "Weltcup-Gold", "World Cup gold", { 220, 170, 40, 255 }, { 250, 250, 250, 255 }, { 120, 90, 20, 255 }, { 240, 200, 60, 255 }, { 240, 200, 60, 255 }, 0, true } };

}   // namespace

const DesignS &design( int i )
{
    return Designs[std::clamp( i, 0, DesignCount - 1 )];
}

OutfitS designOutfit( int i, bool female, bool alpine )
{
    const DesignS &d = design( i );
    OutfitS        o;
    o.m_suitA = d.m_suitA;
    o.m_suitB = d.m_suitB;
    o.m_suitC = d.m_suitC;
    o.m_helmet = d.m_helmet;
    o.m_skis = d.m_skis;
    o.m_female = female;
    o.m_alpine = alpine;
    return o;
}

void Figure::eyes( const Matrix &world, Vector3 &eye, Vector3 &look ) const
{
    const Matrix g = MatrixMultiply( m_gogglesAt, world );
    eye = { g.m12, g.m13, g.m14 };
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
}

void Figure::mouth( const Matrix &world, Vector3 &mouth, Vector3 &look ) const
{
    // Below the goggles and a little in front of the face.
    const Matrix  g = MatrixMultiply( m_gogglesAt, world );
    const Vector3 up = Vector3Normalize( Vector3{ g.m4, g.m5, g.m6 } );
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
    mouth = Vector3{ g.m12, g.m13, g.m14 } - up * 0.085f + look * 0.01f;
}

void Figure::draw( Renderer &r, const Matrix &world, const OutfitS &outfit, const SuitSnow *snow ) const
{
    if ( !m_ready ) return;
    const SkinModel &m = m_body[m_which];
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC );
    // The bib and the snow on the suit come with the material (not into the shadow map: it needs no colours).
    const bool decal = !r.inShadowPass() && ( outfit.m_bib > 0 || ( snow && snow->any() ) );
    for ( int i = 0; i < m.m_body.meshCount; ++i )
    {
        // Only the body; the eyes and brows are under the goggles.
        if ( m.m_body.meshes[i].vertexCount < 3000 ) continue;
        const Material &material = m.m_body.materials[m.m_body.meshMaterial[i]];
        if ( decal )
            r.drawSkinned( m.m_body.meshes[i], SuitMaterial( material, outfit.m_bib, outfit.m_nation, m_which == 1, snow ),
                           m_bones.data(), static_cast<int>( m_bones.size() ), world );
        else
            r.drawSkinned( m.m_body.meshes[i], material, m_bones.data(), static_cast<int>( m_bones.size() ), world );
    }
    r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiL, world ), outfit.m_skis );
    r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiR, world ), outfit.m_skis );
    r.draw( m_helmet, SurfaceE::PLAIN, MatrixMultiply( m_helmetAt, world ), outfit.m_helmet );
    r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( m_gogglesAt, world ), { 230, 140, 40, 255 } );
    if ( m_alpine )
    {
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleL, world ), { 60, 62, 70, 255 } );
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( m_poleR, world ), { 60, 62, 70, 255 } );
    }
}

}   // namespace coldgold
