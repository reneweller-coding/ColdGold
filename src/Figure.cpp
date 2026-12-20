/**
 * @file Figure.cpp
 * @brief The skinned jumper.
 * @author Rene Weller
 */
#include "Figure.h"

#include "DiskCache.h"
#include "MeshBuilder.h"
#include "Nations.h"
#include "SuitDecal.h"

#include <cstdlib>


namespace coldgold
{

namespace
{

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
        // Each face counter-clockwise seen from outside (the top up, the sole down): wound the other way round they
        // turned inwards, and with the back faces culled the skis showed their dark soles from above.
        mb.quad( b - lx + up, b + lx + up, a + lx + up, a - lx + up, top );
        mb.quad( a + lx - up, b + lx - up, b - lx - up, a - lx - up, sole );
        mb.quad( a + lx + up, b + lx + up, b + lx - up, a + lx - up, side );
        mb.quad( b - lx - up, b - lx + up, a - lx + up, a - lx - up, side );
    }
    mb.quad( { -w, t, -1.05f }, { w, t, -1.05f }, { w, -t, -1.05f }, { -w, -t, -1.05f }, side );
    // A dark stripe down the middle and the binding (a jumping binding: the heel free on its cable).
    mb.quad( { -0.012f, t + 0.001f, 1.25f }, { 0.012f, t + 0.001f, 1.25f }, { 0.012f, t + 0.001f, -1.0f },
             { -0.012f, t + 0.001f, -1.0f }, { 20, 20, 24, 255 } );
    addBinding( mb, { 0.0f, t, -0.02f }, 0.16f, 0.04f, BindingE::JUMP );
    return mb.build();
}

}   // namespace

bool Figure::load( const std::string &assets )
{
    const std::string dir = assets + "/models/quaternius/";
    const char *const bodies[2] = { "Superhero_Male_FullBody.gltf", "Superhero_Female_FullBody.gltf" };
    // The first start has nothing on disk yet: both libraries are parsed side by side, meanwhile the bodies load.
    if ( !cacheHasAny( "skinclips" ) )
    {
        SkinModel::prefetchAnimations( dir + "anim_library.glb" );
        SkinModel::prefetchAnimations( dir + "anim_library2.glb" );
        SkinModel::prefetchAnimations( dir + "anim_library3.glb" );
    }
    // The athletes' own bodies (MetaHumans, tools/make_athlete_mh.py: one mesh with head and body, eyes, brows, ankle
    // boots, standing in the libraries' T-pose, the Quaternius bone names, their own "A_TPose" as the reference) where
    // they are; else Quaternius' base bodies. COLDGOLD_BODY=quaternius asks for the base bodies.
    const std::string adir = assets + "/models/athletes/";
    const char *const athletes[2] = { "Athlete_Male.glb", "Athlete_Female.glb" };
    const char       *force = std::getenv( "COLDGOLD_BODY" );
    const bool        base = force && std::string( force ) == "quaternius";
    for ( int b = 0; b < 2; ++b )
    {
        if ( !base && FileExists( ( adir + athletes[b] ).c_str() ) )
        {
            if ( !m_body[b].load( adir + athletes[b], adir + athletes[b] ) ) return false;
        }
        else
        {
            if ( !FileExists( ( dir + bodies[b] ).c_str() ) ) return false;
            if ( !m_body[b].load( dir + bodies[b], dir + "anim_library2.glb" ) ) return false;
        }
        m_body[b].addClips( dir + "anim_library.glb", { "Idle_Loop", "Sprint_Loop", "Sitting_Idle_Loop", "Jog_Fwd_Loop",
                                                        "Walk_Loop", "Crouch_Idle_Loop", "Idle_Talking_Loop" } );
        m_body[b].addClips( dir + "anim_library2.glb",
                            { "A_TPose", "Idle_FoldArms_Loop", "Yes", "Idle_TalkingPhone_Loop" } );
        // The motion library of the celebrations and the people who wait (Cheer.h, Ceremony.cpp, Sideline.cpp): from
        // the files beside it (a missing one leaves the hand-posed reactions).
        if ( FileExists( ( dir + "anim_library3.glb" ).c_str() ) )
            m_body[b].addClips( dir + "anim_library3.glb",
                                { "Cheer_ArmsUp", "Cheer_JumpJoy", "Cheer_FistPump", "Cheer_FistsSky", "Clap_Loop", "Wave_Crowd",
                                  "Wave_BothArms", "Wave_Hello", "Wave_LeftHand", "Shrug", "Shrug_Small", "Sad_HeadDown",
                                  "Sad_HeadShake", "Idle_Proud_Loop", "Idle_Elated_Loop", "Idle_Akimbo_Loop",
                                  "Idle_ArmsFolded_Loop", "Idle_HandsInPockets_Loop", "Idle_Cold_Loop", "Idle_Weight_Loop",
                                  "Idle_LookAround_Loop", "Idle_ArmsCrossed_Loop", "Idle_Neutral_Loop", "Idle_Old_Loop" } );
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
    for ( const SkinModel &b : m_body ) prepareFace( b );
    m_ski = buildSki( WHITE );
    m_helmet = GenMeshSphere( 0.135f, 12, 16 );
    m_shell = gearHelmet();
    m_goggles = gearGoggles();
    m_pole = gearPole( 1.28f, 0.045f, WHITE );   // (down -y from the grip's top: turned over where it is drawn)
    m_ready = true;
    return true;
}

bool Figure::previewClip( const std::string &file, const std::string &name )
{
    if ( !m_ready || !FileExists( file.c_str() ) ) return false;
    for ( int b = 0; b < 2; ++b )
    {
        m_preview[b] = m_body[b].clip( name );
        if ( m_preview[b] < 0 && m_body[b].addClips( file, { name } ) > 0 ) m_preview[b] = m_body[b].clip( name );
        if ( m_preview[b] < 0 )
        {
            m_preview[0] = m_preview[1] = -1;
            return false;
        }
    }
    return true;
}

void Figure::unload()
{
    if ( !m_ready ) return;
    unloadFaces();
    for ( SkinModel &b : m_body ) UnloadModel( b.m_body );
    UnloadMesh( m_ski );
    UnloadMesh( m_helmet );
    UnloadMesh( m_shell );
    UnloadMesh( m_goggles );
    UnloadMesh( m_pole );
    m_ready = false;
}

namespace
{

/** @brief The motion layer on the ground: the jumper's own absorbing takes most of a landing. */
const MotionTuneS JumperGround = []()
{
    MotionTuneS t;
    t.m_give = 0.6f;
    return t;
}();

/** @brief ... in the air: the flight's posture is held, a gust only stirs it. */
const MotionTuneS JumperAir = []()
{
    MotionTuneS t;
    t.m_give = 0.6f;
    t.m_sway = 0.3f;
    t.m_swing = 0.3f;
    t.m_lead = 0.0f;
    return t;
}();

}   // namespace

void Figure::update( const PoseS &pose, float cheer, const OutfitS &outfit, float dt, const Matrix *world )
{
    if ( !m_ready ) return;
    m_time += dt;
    m_which = outfit.m_female ? 1 : 0;
    m_alpine = outfit.m_alpine;
    const SkinModel &m = m_body[m_which];
    // A library's clip looked at (--clip): the clip alone, no posture, no motion layer.
    const bool preview = m_preview[m_which] >= 0;
    if ( preview ) m.sample( m_preview[m_which], m_previewAt, m_posed );
    // The base: the symmetric T-pose for the postures of the sport (the idle clip stands crooked, one shoulder
    // higher), blended towards the idle clip where the jumper just stands or sits, for its life.
    else
        m.sample( m_tpose[m_which], 0.0f, m_posed );
    const float relaxed = preview ? 0.0f : clampf( pose.m_stand + pose.m_sit, 0.0f, 1.0f ) * 0.7f;
    if ( relaxed > 0.01f )
    {
        static thread_local std::vector<Transform> idle;
        m_state.m_clip = m_idle[m_which];
        m_state.m_prev = -1;
        m_state.m_time = m_time;
        m.posed( m_state, idle );
        SkinModel::mix( m_posed, idle, relaxed );
    }

    if ( !preview ) posture( pose, cheer );

    // A real fall (Tumble.h) over the posture: its turns and bounces on the jumper's own slide down the hill, the
    // skis (one may come off) and the poles carried onto it.
    m_tumbling = world && pose.m_fallT >= 0.0f && m_fall.on() && m_rig[m_which].m_found;
    if ( m_tumbling )
    {
        const RigS &g = m_rig[m_which];
        m_fall.at( pose.m_fallT );
        m_fall.pose( m, m_posed );
        m_skiL = m_fall.ski( 0, m_fall.carry( m_skiL, g.m_foot[0] ) );
        m_skiR = m_fall.ski( 1, m_fall.carry( m_skiR, g.m_foot[1] ) );
        m_poleL = m_fall.carry( m_poleL, g.m_hand[0] );
        m_poleR = m_fall.carry( m_poleR, g.m_hand[1] );
        m_fallAt = m_fall.frameAt( { world->m12, world->m13, world->m14 } );
    }
    // The feelings after the jump (Cheer.h) once he stands at rest in the outrun, the skis carried with the feet.
    m_cheering = world && !m_tumbling && m_cheerUp.on() && pose.m_rest > 0.15f && m_rig[m_which].m_found;
    if ( m_cheering )
    {
        const RigS &g = m_rig[m_which];
        m_cheerUp.pose( m, pose.m_rest - 0.15f, m_posed );
        m_skiL = m_cheerUp.carry( m_skiL, g.m_foot[0] );
        m_skiR = m_cheerUp.carry( m_skiR, g.m_foot[1] );
    }

    // The motion layer, on the look's own clock (a replay's slow motion and its start are the layer's too): the skis
    // planted but in the flight and a fall, the hands on the bar while seated; the take-off and the landing, the
    // player's timed actions, show at once.
    if ( world && pose.m_clock > 0.0f && !preview )
    {
        MotionCueS  cue;
        const float air = clampf( pose.m_flight + pose.m_fall, 0.0f, 1.0f );
        cue.m_world = *world;
        cue.m_clock = pose.m_clock;
        cue.m_feet[0] = cue.m_feet[1] = 1.0f - air;
        cue.m_hands[0] = cue.m_hands[1] = clampf( pose.m_sit, 0.0f, 1.0f ) * ( 1.0f - smooth01( pose.m_push / 0.6f ) );
        cue.m_snap = clampf( 10.0f * pose.m_extend + 6.0f * pose.m_telemark * pose.m_flight, 0.0f, 1.0f );
        cue.m_tune = pose.m_flight > 0.5f ? &JumperAir : &JumperGround;
        if ( m_tumbling ) m_fall.cue( cue, m_fallAt );
        if ( m_cheering )
        {
            m_cheerUp.cue( cue );
            cue.m_hands[0] = cue.m_hands[1] = 0.0f;
        }
        m_motion.apply( m, m_posed, cue );
        if ( m_motion.active() && m_rig[m_which].m_found )
        {
            const RigS &g = m_rig[m_which];
            m_skiL = m_motion.carry( m_skiL, g.m_foot[0] );
            m_skiR = m_motion.carry( m_skiR, g.m_foot[1] );
            m_poleL = m_motion.shift( m_poleL, g.m_hand[0] );
            m_poleR = m_motion.shift( m_poleR, g.m_hand[1] );
        }
    }

    // Helmet and goggles ride on the head.
    const std::vector<Transform> &P = m_posed;
    {
        const int        head = m.head();
        const Quaternion turn = QuaternionMultiply( P[head].rotation, QuaternionInvert( m.bindPose( head ).rotation ) );
        const Vector3    up = Vector3RotateByQuaternion( { 0, 1, 0 }, turn );
        const Vector3    fwd = Vector3RotateByQuaternion( { 0, 0, 1 }, turn );
        const Vector3    left = Vector3CrossProduct( up, fwd );
        const Vector3    centre = P[head].translation + up * 0.10f + fwd * 0.01f;
        const Vector3    g = centre + fwd * 0.115f - up * 0.02f;
        Matrix           b = MatrixIdentity();
        b.m0 = left.x, b.m1 = left.y, b.m2 = left.z;
        b.m4 = up.x, b.m5 = up.y, b.m6 = up.z;
        b.m8 = fwd.x, b.m9 = fwd.y, b.m10 = fwd.z;
        b.m12 = centre.x, b.m13 = centre.y, b.m14 = centre.z;
        m_helmetAt = b;   // (the shell turns with the head)
        b.m12 = g.x, b.m13 = g.y, b.m14 = g.z;
        m_gogglesAt = b;
    }
    // The goggles up on the helmet once the jumper stands at rest in the outrun (down again for the next jump).
    m_lift = world ? smooth01( ( pose.m_rest - 0.45f ) / 0.5f ) : 0.0f;
    m.skin( P, m_bones );
    applyBuild( m, m_bones, outfit.m_looks );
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
    { "Weltcup-Gold", "World Cup gold", { 220, 170, 40, 255 }, { 250, 250, 250, 255 }, { 120, 90, 20, 255 }, { 240, 200, 60, 255 }, { 240, 200, 60, 255 }, 0, true },
    // The sponsors' rewards for goals reached in the career (suit, helmet and the board's colours go together).
    { "Frostbiss", "Frostbite", { 200, 235, 250, 255 }, { 30, 120, 200, 255 }, { 90, 140, 190, 255 }, { 30, 120, 200, 255 }, { 200, 235, 250, 255 }, GoalLookPoints, false },
    { "Steinbock", "Ibex", { 120, 90, 60, 255 }, { 240, 225, 190, 255 }, { 60, 45, 30, 255 }, { 240, 225, 190, 255 }, { 120, 90, 60, 255 }, GoalLookPoints, false },
    { "Morgenrot", "Dawn", { 235, 90, 110, 255 }, { 255, 205, 120, 255 }, { 90, 40, 80, 255 }, { 255, 205, 120, 255 }, { 235, 90, 110, 255 }, GoalLookPoints, false },
    { "Kristall", "Crystal", { 70, 70, 90, 255 }, { 120, 235, 235, 255 }, { 35, 35, 50, 255 }, { 120, 235, 235, 255 }, { 70, 70, 90, 255 }, GoalLookPoints, false } };

}   // namespace

void nationOutfit( OutfitS &o, const std::string &code )
{
    const SuitDesignS &d = suitDesign( code );
    o.m_suitA = d.m_a;
    o.m_suitB = d.m_b;
    o.m_suitC = d.m_c;
    o.m_accent = d.m_accent;
    o.m_helmet = d.m_helmet;
    o.m_layout = d.m_layout;
}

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
    const Matrix g = MatrixMultiply( m_gogglesAt, shown( world ) );
    eye = { g.m12, g.m13, g.m14 };
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
}

void Figure::mouth( const Matrix &world, Vector3 &mouth, Vector3 &look ) const
{
    // Below the goggles and a little in front of the face.
    const Matrix  g = MatrixMultiply( m_gogglesAt, shown( world ) );
    const Vector3 up = Vector3Normalize( Vector3{ g.m4, g.m5, g.m6 } );
    look = Vector3Normalize( Vector3{ g.m8, g.m9, g.m10 } );
    mouth = Vector3{ g.m12, g.m13, g.m14 } - up * 0.085f + look * 0.01f;
}

void Figure::draw( Renderer &r, const Matrix &at, const OutfitS &outfit, const SuitSnow *snow ) const
{
    if ( !m_ready ) return;
    const Matrix &world = shown( at );   // a fall's own frame
    const SkinModel &m = m_body[m_which];
    r.setSuit( outfit.m_suitA, outfit.m_suitB, outfit.m_suitC, outfit.m_layout, outfit.m_accent );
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
    const bool preview = m_preview[m_which] >= 0;
    if ( !preview )
    {
        r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiL, world ), outfit.m_skis );
        r.draw( m_ski, SurfaceE::PLAIN, MatrixMultiply( m_skiR, world ), outfit.m_skis );
    }
    r.draw( m_shell, SurfaceE::HELMET, MatrixMultiply( m_helmetAt, world ), outfit.m_helmet );
    r.draw( m_goggles, SurfaceE::PLAIN, MatrixMultiply( gogglesOn( m_gogglesAt, m_lift ), world ),
            lensColor( static_cast<int>( outfit.m_looks.m_seed % 6u ) ) );
    // The eyes once the goggles are up.
    if ( m_lift > 0.3f ) drawFace( r, m, m_bones.data(), static_cast<int>( m_bones.size() ), world, outfit.m_looks );
    if ( m_alpine && !preview )
    {
        // The poles run along +y from the fist: the gear's pole turned over, its grip's middle in the fist.
        const Matrix flip = MatrixMultiply( MatrixTranslate( 0.0f, 0.06f, 0.0f ), MatrixRotateX( Pi ) );
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( flip, MatrixMultiply( m_poleL, world ) ), { 60, 62, 70, 255 } );
        r.draw( m_pole, SurfaceE::PLAIN, MatrixMultiply( flip, MatrixMultiply( m_poleR, world ) ), { 60, 62, 70, 255 } );
    }
}

}   // namespace coldgold
