/**
 * @file MotionProbe.cpp
 * @brief The motion test bench: see MotionProbe.h.
 * @author Rene Weller
 */
#include "MotionProbe.h"

#include "Skin.h"

#include <raymath.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief The head's bone. */
constexpr const char *HeadBone = "Head";
/** @brief The joints written down, by their bones' names. */
constexpr const char *Joints[] = { "pelvis",  "neck_01",    HeadBone, "thigh_l",    "calf_l",     "foot_l", "ball_l", "thigh_r",
                                   "calf_r",  "foot_r",     "ball_r", "upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r",
                                   "hand_r" };
constexpr int JointCount = static_cast<int>( std::size( Joints ) );
/** @brief The feet among them, and how far ahead of an ankle its sole's point is written (flat in the rest pose). */
constexpr int   Feet[2] = { 5, 9 };
constexpr float SoleAhead = 0.15f;

/** @brief A body's joints. */
struct RigS
{
    const SkinModel            *m_model = nullptr;
    std::array<int, JointCount> m_bone = {};   ///< their bones (-1: this body has none)
};

/** @brief A figure of a frame. */
struct FigureS
{
    const void                     *m_id = nullptr;   ///< its bones' buffer: the same figure next frame
    std::array<Vector3, JointCount> m_at = {};        ///< its joints in the world
    Vector3                         m_sole[2] = {};   ///< a point ahead of each ankle, along the sole
};

/** @brief The bench. */
struct BenchS
{
    std::FILE            *m_file = nullptr;
    std::vector<RigS>     m_rigs;
    std::vector<FigureS>  m_figures;       ///< this frame's
    const void           *m_target = nullptr;   ///< the figure looked at
    Vector3               m_at = {};       ///< its hips, last frame
    Vector3               m_pace = {};     ///< metres a second
    Vector3               m_ahead = { 1.0f, 0.0f, 0.0f };   ///< the way it looks, level, smoothed
    float                 m_dt = 1.0f / 60.0f;
    bool                  m_known = false;
    int                   m_view = 0;
    long                  m_frame = 0;
};

BenchS &bench()
{
    static BenchS b;
    return b;
}

}   // namespace

bool benchOn()
{
    static const bool on = []
    {
        const char *file = std::getenv( "COLDGOLD_BENCH" );
        if ( !file || !*file ) return false;
        bench().m_file = std::fopen( file, "w" );
        if ( !bench().m_file ) return false;
        std::fprintf( bench().m_file, "frame,time,dt,figure,target" );
        for ( const char *j : Joints ) std::fprintf( bench().m_file, ",%s_x,%s_y,%s_z", j, j, j );
        std::fprintf( bench().m_file, ",sole_l_x,sole_l_y,sole_l_z,sole_r_x,sole_r_y,sole_r_z\n" );
        return true;
    }();
    return on;
}

void benchKnow( const SkinModel *model )
{
    if ( !benchOn() ) return;
    RigS r;
    r.m_model = model;
    for ( int j = 0; j < JointCount; ++j ) r.m_bone[j] = model->bone( Joints[j] );
    if ( r.m_bone[2] < 0 ) r.m_bone[2] = model->bone( "head" );
    bench().m_rigs.push_back( r );
}

void benchFigure( const Mesh &mesh, const Matrix *bones, int count, const Matrix &world )
{
    BenchS &b = bench();
    for ( const FigureS &f : b.m_figures )
        if ( f.m_id == bones ) return;
    if ( !mesh.vboId ) return;
    for ( const RigS &r : b.m_rigs )
    {
        const Model &body = r.m_model->m_body;
        if ( body.boneCount != count ) continue;
        bool mine = false;
        for ( int i = 0; i < body.meshCount && !mine; ++i ) mine = body.meshes[i].vboId && body.meshes[i].vboId[0] == mesh.vboId[0];
        if ( !mine ) continue;
        FigureS f;
        f.m_id = bones;
        for ( int j = 0; j < JointCount; ++j )
            if ( const int k = r.m_bone[j]; k >= 0 )
                f.m_at[j] = Vector3Transform( Vector3Transform( body.bindPose[k].translation, bones[k] ), world );
        for ( int s = 0; s < 2; ++s )
            if ( const int k = r.m_bone[Feet[s]]; k >= 0 )
                f.m_sole[s] = Vector3Transform( Vector3Transform( Vector3Add( body.bindPose[k].translation, { 0.0f, 0.0f, SoleAhead } ), bones[k] ), world );
        b.m_figures.push_back( f );
        return;
    }
}

void benchFrame( float dt, float time )
{
    if ( !benchOn() ) return;
    BenchS &b = bench();
    b.m_dt = dt > 1e-4f ? dt : 1.0f / 60.0f;
    const FigureS *seen = nullptr;
    for ( const FigureS &f : b.m_figures )
        if ( f.m_id == b.m_target ) seen = &f;
    if ( seen )
    {
        const Vector3 hips = seen->m_at[0];
        const Vector3 pace = Vector3Scale( Vector3Subtract( hips, b.m_at ), 1.0f / b.m_dt );
        b.m_pace = b.m_known && Vector3Length( pace ) < 60.0f ? pace : Vector3{};
        // The way it looks: across its hips, turned by a quarter; followed slowly, so that a spin is seen as one.
        const Vector3 across = Vector3Subtract( seen->m_at[7], seen->m_at[3] );   // from its left hip to the right one
        const Vector3 ahead = { across.z, 0.0f, -across.x };
        if ( Vector3Length( ahead ) > 0.02f ) b.m_ahead = Vector3Normalize( Vector3Lerp( b.m_ahead, Vector3Normalize( ahead ), b.m_known ? 0.06f : 1.0f ) );
        b.m_at = hips;
        b.m_known = true;
        std::fprintf( b.m_file, "%ld,%.4f,%.5f,%p,1", b.m_frame, static_cast<double>( time ), static_cast<double>( dt ), seen->m_id );
        for ( const Vector3 &p : seen->m_at ) std::fprintf( b.m_file, ",%.4f,%.4f,%.4f", static_cast<double>( p.x ), static_cast<double>( p.y ), static_cast<double>( p.z ) );
        for ( const Vector3 &p : seen->m_sole ) std::fprintf( b.m_file, ",%.4f,%.4f,%.4f", static_cast<double>( p.x ), static_cast<double>( p.y ), static_cast<double>( p.z ) );
        std::fprintf( b.m_file, "\n" );
    }
    else
        b.m_known = false;
    ++b.m_frame;
    if ( b.m_frame % 60 == 0 ) std::fflush( b.m_file );
}

Camera3D benchCamera( const Camera3D &asked )
{
    BenchS &b = bench();
    // The figure nearest to the game's line of sight; the one looked at stays it while it is drawn near by.
    const Vector3 to = Vector3Normalize( Vector3Subtract( asked.target, asked.position ) );
    const void   *best = nullptr;
    float         least = 1e9f;
    for ( const FigureS &f : b.m_figures )
    {
        const Vector3 d = Vector3Subtract( f.m_at[0], asked.position );
        const float   along = Vector3DotProduct( d, to );
        if ( along < 0.2f || along > 60.0f ) continue;
        float off = Vector3Length( Vector3Subtract( d, Vector3Scale( to, along ) ) ) + along * 0.03f;
        if ( f.m_id == b.m_target ) off = off < 6.0f ? off * 0.25f : off;
        if ( off < least )
        {
            least = off;
            best = f.m_id;
        }
    }
    b.m_figures.clear();   // the figures of this frame are drawn from here on
    if ( best && best != b.m_target )
    {
        b.m_target = best;
        b.m_known = false;
    }
    if ( !b.m_known ) return asked;
    // Beside it, where it will be in this frame.
    const Vector3 body = Vector3Add( b.m_at, Vector3Scale( b.m_pace, b.m_dt ) );
    const float   a = static_cast<float>( b.m_view ) * PI * 0.5f, c = std::cos( a ), s = std::sin( a );
    const Vector3 back = { -b.m_ahead.x, 0.0f, -b.m_ahead.z }, left = { b.m_ahead.z, 0.0f, -b.m_ahead.x };
    const Vector3 from = Vector3Add( Vector3Scale( back, c ), Vector3Scale( left, s ) );
    Camera3D      cam = asked;
    cam.target = body;
    cam.target.y -= 0.08f;
    cam.position = Vector3Add( body, Vector3Scale( from, 2.9f ) );
    cam.position.y += 0.25f;
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 42.0f;
    return cam;
}

void benchView( int view )
{
    bench().m_view = view & 3;
}

}   // namespace coldgold
