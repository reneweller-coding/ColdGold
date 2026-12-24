/**
 * @file SkimoScene.cpp
 * @brief The ski mountaineering venue's scenery.
 * @author Rene Weller
 */
#include "SkimoScene.h"

#include "Boards.h"
#include "Props.h"
#include "Rng.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float Cell = 2.0f;   ///< the near snow's grid (m)

}   // namespace

void SkimoScene::build( const SkimoCourse &c, const LightS &light )
{
    unload();
    const std::vector<SkimoPointS> &pts = c.points();
    Rng                             rng( c.spec().m_seed * 31u + 7u );
    const Color                     white = { 246, 248, 252, 255 }, rock = { 118, 114, 116, 255 };
    const float                     zTop = c.at( c.stop( 2 ) ).m_pos.z;
    const float                     x0 = -150.0f, x1 = 170.0f, z0 = -130.0f, z1 = zTop + 160.0f;
    m_stadium = { 10.0f, 0.0f, -30.0f };

    // The snow near the course: a grid of the mountain's heights, rock showing where it is steep.
    {
        const int          nx = static_cast<int>( ( x1 - x0 ) / Cell ) + 1, nz = static_cast<int>( ( z1 - z0 ) / Cell ) + 1;
        std::vector<float> h( static_cast<size_t>( nx ) * nz );
        for ( int j = 0; j < nz; ++j )
            for ( int i = 0; i < nx; ++i ) h[static_cast<size_t>( j ) * nx + i] = c.height( x0 + i * Cell, z0 + j * Cell );
        auto H = [&]( int i, int j ) { return h[static_cast<size_t>( std::clamp( j, 0, nz - 1 ) ) * nx + std::clamp( i, 0, nx - 1 )]; };
        auto P = [&]( int i, int j ) { return Vector3{ x0 + i * Cell, H( i, j ), z0 + j * Cell }; };
        auto N = [&]( int i, int j ) { return Vector3Normalize( { H( i - 1, j ) - H( i + 1, j ), 2.0f * Cell, H( i, j - 1 ) - H( i, j + 1 ) } ); };
        MeshBuilder snow;
        auto        put = [&]( int i, int j )
        {
            const Vector3 n = N( i, j );
            snow.vertex( P( i, j ), n, mixColor( white, rock, smooth01( ( 0.70f - n.y ) / 0.16f ) ) );
        };
        for ( int j = 0; j + 1 < nz; ++j )
            for ( int i = 0; i + 1 < nx; ++i )
            {
                put( i, j ), put( i + 1, j + 1 ), put( i + 1, j );
                put( i, j ), put( i, j + 1 ), put( i + 1, j + 1 );
            }
        m_snow = snow.build();
    }

    // The peaks around: a coarse grid of the same ground with mountains rising further out, sunk under the near snow.
    {
        const float  step = 40.0f, cx = 10.0f, cz = zTop * 0.5f;
        auto         farY = [&]( float x, float z )
        {
            const float d = std::sqrt( ( x - cx ) * ( x - cx ) + ( z - cz ) * ( z - cz ) );
            float       y = c.height( x, z ) + smooth01( ( d - 280.0f ) / 320.0f ) * ( 130.0f + 260.0f * fbm( x * 0.0016f + 7.0f, z * 0.0016f ) );
            if ( x > x0 + 6.0f && x < x1 - 6.0f && z > z0 + 6.0f && z < z1 - 6.0f ) y -= 15.0f;
            return y;
        };
        MeshBuilder far;
        for ( float x = -1300.0f; x < 1300.0f; x += step )
            for ( float z = -1000.0f; z < 1700.0f; z += step )
            {
                const Vector3 p[4] = { { x, farY( x, z ), z }, { x + step, farY( x + step, z ), z }, { x + step, farY( x + step, z + step ), z + step },
                                       { x, farY( x, z + step ), z + step } };
                const int     order[6] = { 0, 2, 1, 0, 3, 2 };
                for ( int o : order )
                {
                    const float   e = 8.0f;
                    const Vector3 n = Vector3Normalize( { farY( p[o].x - e, p[o].z ) - farY( p[o].x + e, p[o].z ), 2.0f * e,
                                                          farY( p[o].x, p[o].z - e ) - farY( p[o].x, p[o].z + e ) } );
                    const float   woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.42f ) * 5.0f ) * smooth01( ( 120.0f - p[o].y ) / 80.0f );
                    Color         col = mixColor( white, { 52, 66, 62, 255 }, woods * 0.8f );
                    far.vertex( p[o], n, mixColor( col, { 106, 104, 110, 255 }, smooth01( ( 0.78f - n.y ) / 0.2f ) * 0.85f ) );
                }
            }
        m_far = far.build();
        // The mountains painted beyond: their foot at the rim of these, seen from above the middle of the course.
        m_panoramaY = panoramaGround(
            { cx, c.height( cx, cz ) + 30.0f, cz }, 1250.0f, [&]( float x, float z )
            { return x > -1300.0f && x < 1300.0f && z > -1000.0f && z < 1700.0f ? farY( x, z ) : -1e6f; } );
    }

    // The groomed snow: the descent's piste, and the stadium's start area up the first metres.
    MeshBuilder piste, marks, props, lamps, signs;
    std::vector<SpectatorS> crowd;
    {
        const Vector3 up = { 0.0f, 1.0f, 0.0f };
        auto          ribbon = [&]( float s0, float s1, auto halfAt )
        {
            for ( float s = s0; s + 1.0f <= s1; s += 1.0f )
            {
                const float wa = halfAt( s ), wb = halfAt( s + 1.0f );
                for ( int j = 0; j < 8; ++j )
                {
                    const float va = -wa + 2.0f * wa * j / 8.0f, va1 = -wa + 2.0f * wa * ( j + 1 ) / 8.0f;
                    const float vb = -wb + 2.0f * wb * j / 8.0f, vb1 = -wb + 2.0f * wb * ( j + 1 ) / 8.0f;
                    auto        P = [&]( float ss, float v ) { return c.place( ss, v ) + Vector3{ 0.0f, 0.06f, 0.0f }; };
                    const Color col = { 240, 244, 250, 255 };
                    piste.vertex2( P( s, va ), up, col, { s, va }, { wa, 0 } );
                    piste.vertex2( P( s + 1.0f, vb1 ), up, col, { s + 1.0f, vb1 }, { wb, 0 } );
                    piste.vertex2( P( s, va1 ), up, col, { s, va1 }, { wa, 0 } );
                    piste.vertex2( P( s, va ), up, col, { s, va }, { wa, 0 } );
                    piste.vertex2( P( s + 1.0f, vb ), up, col, { s + 1.0f, vb }, { wb, 0 } );
                    piste.vertex2( P( s + 1.0f, vb1 ), up, col, { s + 1.0f, vb1 }, { wb, 0 } );
                }
            }
        };
        ribbon( c.begins( SkimoPartE::DESCENT ) + 1.0f, c.length(), [&]( float s ) { return c.halfWidth( s ) + 0.8f; } );
        ribbon( -8.0f, c.begins( SkimoPartE::SKIN1 ) - 4.0f, [&]( float s ) { return s < 26.0f ? 5.6f : lerpf( 5.6f, 2.0f, smooth01( ( s - 26.0f ) / 10.0f ) ); } );
    }

    // The skin track: a packed lane for each racer side by side, the two grooves of the skis in each; the steps of
    // the bootpack, two lines of them.
    {
        const Color lane = { 228, 234, 245, 255 }, groove = { 192, 204, 224, 255 };
        auto        strip = [&]( float s0, float s1, float off, float half, float lift, Color col )
        {
            for ( float s = s0; s + 0.5f <= s1; s += 0.5f )
            {
                const float   sb = s + 0.5f;
                const Vector3 la = c.left( s ), lb = c.left( sb );
                // At a kick turn's corner the lane bends at once: both sides of it meet at the corner.
                const Vector3 a = c.at( s ).m_pos + la * off, b = c.at( sb ).m_pos + lb * off;
                auto          on = [&]( Vector3 p, Vector3 l, float v ) { Vector3 q = p + l * v; q.y = c.height( q.x, q.z ) + lift; return q; };
                const Vector3 a0 = on( a, la, -half ), a1 = on( a, la, half ), b0 = on( b, lb, -half ), b1 = on( b, lb, half );
                marks.triangle( a0, b1, a1, col );
                marks.triangle( a0, b0, b1, col );
            }
        };
        auto lanesOf = [&]( float s0, float s1 )
        {
            // Split into stretches of the same number of lanes.
            float from = s0;
            int   n = c.lanes( s0 + 0.1f );
            for ( float s = s0; s <= s1; s += 0.5f )
            {
                const int k = s >= s1 ? -1 : c.lanes( s + 0.1f );
                if ( k == n ) continue;
                for ( int l = 0; l < n; ++l )
                {
                    const float o = c.laneOffset( l, from + 0.1f );
                    strip( from, s, o, 0.45f, 0.05f, lane );
                    strip( from, s, o + 0.12f, 0.035f, 0.058f, groove );
                    strip( from, s, o - 0.12f, 0.035f, 0.058f, groove );
                }
                from = s;
                n = k;
            }
        };
        lanesOf( c.begins( SkimoPartE::START ) + 26.0f, c.begins( SkimoPartE::T1 ) );
        lanesOf( c.ends( SkimoPartE::T2 ), c.begins( SkimoPartE::T3 ) );
        // In the stadium the six start lanes, marked off by blue lines.
        for ( int l = 0; l <= 6; ++l )
        {
            const float o = ( l - 3.0f ) * 1.6f;
            strip( -2.0f, 10.0f, o, 0.04f, 0.075f, { 40, 80, 190, 255 } );
        }
        strip( -0.06f, 0.06f, 0.0f, 4.9f, 0.08f, { 200, 30, 40, 255 } );   // the start line
        // The steps: a level tread cut into the slope at each, its lip throwing a little shadow.
        for ( int l = 0; l < 2; ++l )
            for ( int k = 0; k < c.steps(); ++k )
            {
                const float   s = c.stepAt( k ), off = ( l - 0.5f ) * 1.1f;
                const Vector3 f = c.at( s ).m_fwd, lv = c.left( s );
                const Vector3 p = c.place( s, off );
                marks.box( p - f * 0.13f + Vector3{ 0.0f, 0.0f, 0.0f }, lv * 0.21f, { 0.0f, 0.06f, 0.0f }, f * 0.14f, { 238, 242, 250, 255 } );
                marks.box( p - f * 0.27f + Vector3{ 0.0f, -0.05f, 0.0f }, lv * 0.21f, { 0.0f, 0.05f, 0.0f }, f * 0.012f, { 150, 166, 196, 255 } );
            }
    }

    // The transition areas: level, marked by low boards and an arch at the way in; fans along them.
    std::vector<Vector3> fanSpots, faceTo;
    const Color          boards[3] = { { 220, 40, 40, 255 }, { 245, 245, 245, 255 }, { 30, 80, 190, 255 } };
    const Color          steel = { 80, 84, 94, 255 }, orange = { 240, 110, 30, 255 };
    for ( int k = 0; k < 3; ++k )
    {
        const SkimoPartE part = k == 0 ? SkimoPartE::T1 : k == 1 ? SkimoPartE::T2 : SkimoPartE::T3;
        const float      s0 = c.begins( part ) - 1.0f, s1 = k == 2 ? c.stop( 2 ) + 2.0f : c.ends( part ) + 1.0f;
        const float      half = 5.6f;
        const Vector3    f = c.at( c.stop( k ) - 0.6f ).m_fwd;
        const Vector3    l = { f.z, 0.0f, -f.x };
        const Vector3    mid = c.place( 0.5f * ( s0 + s1 ), 0.0f );
        const float      len = s1 - s0;
        // The mat of packed snow.
        marks.box( mid + Vector3{ 0.0f, 0.03f, 0.0f }, l * half, { 0.0f, 0.03f, 0.0f }, f * ( len * 0.5f ), { 222, 230, 244, 255 } );
        for ( float side : { -1.0f, 1.0f } )
        {
            for ( float d = -len * 0.5f; d < len * 0.5f; d += 1.2f )
            {
                const Vector3 p = mid + l * ( side * ( half + 0.3f ) ) + f * ( d + 0.6f );
                const float   y = c.height( p.x, p.z );
                props.box( { p.x, y + 0.3f, p.z }, l * 0.03f, { 0.0f, 0.3f, 0.0f }, f * 0.58f,
                           boards[static_cast<int>( ( d + 20.0f ) / 1.2f ) % 3] );
            }
            for ( float d = -len * 0.5f + 0.7f; d < len * 0.5f; d += 2.8f )
            {
                const Vector3 p = mid + l * ( side * ( half + 1.6f ) ) + f * d;
                fanSpots.push_back( { p.x, c.height( p.x, p.z ), p.z } );
                faceTo.push_back( mid );
            }
        }
        // The arch at the way in.
        const Vector3 a = c.place( s0, 0.0f );
        for ( float side : { -1.0f, 1.0f } )
        {
            const Vector3 p = a + l * ( side * ( half + 0.4f ) );
            const float   y = c.height( p.x, p.z );
            props.box( { p.x, y + 1.6f, p.z }, l * 0.25f, { 0.0f, 1.6f, 0.0f }, f * 0.25f, orange );
        }
        props.box( a + Vector3{ 0.0f, 3.45f, 0.0f }, l * ( half + 0.65f ), { 0.0f, 0.35f, 0.0f }, f * 0.25f, orange );
        props.box( a + Vector3{ 0.0f, 3.45f, 0.0f } - f * 0.26f, l * ( 1.2f ), { 0.0f, 0.22f, 0.0f }, f * 0.01f, boards[k == 1 ? 2 : 1] );
    }

    // The bootpack: ropes on posts either side, fans close behind them cheering the racers up.
    {
        const float s0 = c.begins( SkimoPartE::BOOT ), s1 = c.begins( SkimoPartE::T2 );
        for ( float side : { -1.0f, 1.0f } )
        {
            Vector3 last{};
            bool    first = true;
            for ( float s = s0 + 1.0f; s < s1; s += 3.0f )
            {
                const Vector3 p = c.place( s, side * 1.9f );
                props.tube( p - Vector3{ 0.0f, 0.2f, 0.0f }, p + Vector3{ 0.0f, 1.0f, 0.0f }, 0.025f, 4, steel );
                const Vector3 top = p + Vector3{ 0.0f, 0.95f, 0.0f };
                if ( !first ) props.tube( last, top, 0.012f, 4, orange );
                last = top;
                first = false;
            }
            for ( float s = s0 + 2.0f; s < s1 - 1.0f; s += 2.6f )
            {
                const Vector3 p = c.place( s, side * ( 3.4f + rng.range( 0.0f, 0.8f ) ) );
                fanSpots.push_back( p );
                faceTo.push_back( c.place( s + 1.0f, 0.0f ) );
            }
        }
    }

    // The descent: nets along the steep parts, the gates, the kicker.
    {
        const float d0 = c.begins( SkimoPartE::DESCENT ) + 20.0f, d1 = c.finish() - 20.0f;
        for ( float s = d0; s < d1; s += 4.0f )
        {
            if ( c.at( s ).m_grade > -0.22f ) continue;
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 a = c.place( s, side * ( c.halfWidth( s ) + 2.0f ) ), b = c.place( s + 4.0f, side * ( c.halfWidth( s + 4.0f ) + 2.0f ) );
                props.sheet( a + Vector3{ 0, 0.15f, 0 }, b + Vector3{ 0, 0.15f, 0 }, b + Vector3{ 0, 1.6f, 0 }, a + Vector3{ 0, 1.6f, 0 }, orange );
                props.tube( a - Vector3{ 0, 0.2f, 0 }, a + Vector3{ 0, 1.7f, 0 }, 0.03f, 4, steel );
            }
        }
        for ( const SkimoGateS &g : c.gates() )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 p = c.place( g.m_s, g.m_off + side * g.m_half ), f = c.at( g.m_s ).m_fwd;
                const Vector3 l = { f.z, 0.0f, -f.x };
                const Color   col = g.m_red ? Color{ 215, 30, 35, 255 } : Color{ 30, 70, 200, 255 };
                for ( float d : { 0.0f, 0.7f } )
                {
                    const Vector3 b = p - l * ( side * d );
                    props.tube( b - Vector3{ 0, 0.2f, 0 }, b + Vector3{ 0, 1.8f, 0 }, 0.02f, 4, { 230, 230, 230, 255 } );
                }
                const Vector3 q = p - l * ( side * 0.7f );
                props.sheet( p + Vector3{ 0, 0.75f, 0 }, q + Vector3{ 0, 0.75f, 0 }, q + Vector3{ 0, 1.7f, 0 }, p + Vector3{ 0, 1.7f, 0 }, col );
            }
        // The kicker: a ramp of packed snow on the piste, its lip marked blue.
        const float   k0 = c.kicker(), half = SkimoCourse::kickerHalf();
        const Color   snowCol = { 236, 241, 250, 255 };
        for ( float d = 0.0f; d < SkimoCourse::kickerLength() + 1.6f; d += 0.25f )
        {
            const float   dn = d + 0.25f;
            auto          top = [&]( float dd, float v ) { return c.place( k0 + dd, v ) + Vector3{ 0.0f, 0.06f, 0.0f }; };
            auto          foot = [&]( float dd, float v ) { const Vector3 p = c.at( k0 + dd ).m_pos + c.left( k0 + dd ) * v; return Vector3{ p.x, c.height( p.x, p.z ) - 0.05f, p.z }; };
            props.triangle( top( d, -half ), top( dn, half ), top( d, half ), snowCol );
            props.triangle( top( d, -half ), top( dn, -half ), top( dn, half ), snowCol );
            for ( float side : { -1.0f, 1.0f } )
            {
                const float v = side * half;
                const Color sideCol = { 214, 222, 236, 255 };
                if ( side > 0 )
                {
                    props.triangle( foot( d, v ), top( dn, v ), foot( dn, v ), sideCol );
                    props.triangle( foot( d, v ), top( d, v ), top( dn, v ), sideCol );
                }
                else
                {
                    props.triangle( foot( d, v ), foot( dn, v ), top( dn, v ), sideCol );
                    props.triangle( foot( d, v ), top( dn, v ), top( d, v ), sideCol );
                }
            }
        }
        {
            const float   d = SkimoCourse::kickerLength() - 0.06f;
            const Vector3 p = c.place( k0 + d, 0.0f ) + Vector3{ 0.0f, 0.07f, 0.0f };
            props.box( p, c.left( k0 + d ) * half, { 0.0f, 0.012f, 0.0f }, c.at( k0 + d ).m_fwd * 0.06f, { 30, 80, 200, 255 } );
        }
    }

    // The stadium: the start arch over the six lanes, the finish arch, boards along the finish straight, the stands
    // behind with the crowd, a screen; fans along the start and the finish.
    {
        const Color red = { 200, 30, 40, 255 }, blue = { 30, 70, 170, 255 };
        auto        arch = [&]( Vector3 at, Vector3 l, float half, Color col, int banner )
        {
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 p = at + l * ( side * half );
                props.box( { p.x, c.height( p.x, p.z ) + 2.4f, p.z }, l * 0.35f, { 0.0f, 2.4f, 0.0f }, { 0.35f, 0.0f, 0.35f }, col );
            }
            props.box( at + Vector3{ 0.0f, 5.1f, 0.0f }, l * ( half + 0.35f ), { 0.0f, 0.5f, 0.0f }, Vector3CrossProduct( l, { 0, 1, 0 } ) * 0.4f, col );
            props.box( at + Vector3{ 0.0f, 5.1f, 0.0f } + Vector3CrossProduct( l, { 0, 1, 0 } ) * 0.42f, l * ( half * 0.6f ), { 0.0f, 0.3f, 0.0f },
                       Vector3CrossProduct( l, { 0, 1, 0 } ) * 0.01f, { 245, 245, 245, 255 } );
            // Its banner over the white panel, as long as the panel, its letters in shape.
            const Vector3 face = at + Vector3{ 0.0f, 5.1f, 0.0f } + Vector3CrossProduct( l, { 0, 1, 0 } ) * 0.44f;
            const float   w = std::min( half * 0.6f, 3.6f );
            addSign( signs, face + l * w - Vector3{ 0.0f, w / 8.0f, 0.0f },
                     face - l * w - Vector3{ 0.0f, w / 8.0f, 0.0f }, { 0.0f, w / 4.0f, 0.0f },
                     signCell( SignE::BANNER, banner ) );
        };
        arch( c.place( 0.5f, 0.0f ), c.left( 0.5f ), 5.6f, red, B_START );
        arch( c.place( c.finish(), 0.0f ), c.left( c.finish() ), c.halfWidth( c.finish() ) + 1.2f, blue, B_FINISH );
        // Boards along the finish straight and the run-out.
        for ( float s = c.finish() - 40.0f; s < c.length() - 2.0f; s += 2.0f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float   o = side * ( c.halfWidth( s ) + 1.0f );
                const Vector3 a = c.place( s, o ), b = c.place( s + 2.0f, side * ( c.halfWidth( s + 2.0f ) + 1.0f ) );
                // A board over every other gap between the posts (its picture keeps its shape).
                if ( static_cast<int>( s / 2.0f ) % 2 == 0 )
                {
                    const Vector3 e = c.place( s + 4.0f, side * ( c.halfWidth( s + 4.0f ) + 1.0f ) );
                    addSign( signs, a + Vector3{ 0, 0.05f, 0 }, e + Vector3{ 0, 0.05f, 0 }, { 0.0f, 0.9f, 0.0f },
                             signCell( SignE::SPONSOR, venueSponsor( c.spec().m_seed, static_cast<int>( s / 4.0f ) +
                                                                                          ( side > 0.0f ? 3 : 0 ) ) ) );
                }
                if ( s < c.finish() + 6.0f && static_cast<int>( s / 2.0f ) % 2 == 0 )
                {
                    const Vector3 f = c.place( s + 1.0f, side * ( c.halfWidth( s ) + 2.2f ) );
                    fanSpots.push_back( f );
                    faceTo.push_back( c.place( s + 1.0f, 0.0f ) );
                }
            }
        // Boards and fans along the start straight.
        for ( float s = 2.0f; s < 26.0f; s += 2.0f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const Vector3 a = c.place( s, side * 6.4f ), b = c.place( s + 2.0f, side * 6.4f );
                if ( static_cast<int>( s / 2.0f ) % 2 == 1 )
                {
                    const Vector3 e = c.place( s + 4.0f, side * 6.4f );
                    addSign( signs, a + Vector3{ 0, 0.05f, 0 }, e + Vector3{ 0, 0.05f, 0 }, { 0.0f, 0.9f, 0.0f },
                             signCell( SignE::SPONSOR,
                                       venueSponsor( c.spec().m_seed + 1u,
                                                     static_cast<int>( s / 4.0f ) + ( side > 0.0f ? 3 : 0 ) ) ) );
                }
                if ( static_cast<int>( s / 2.0f ) % 2 == 0 )
                {
                    fanSpots.push_back( c.place( s + 1.0f, side * 7.6f ) );
                    faceTo.push_back( c.place( s + 1.0f, 0.0f ) );
                }
            }
        // The stands behind, facing up the mountain.
        const Color wood = { 150, 104, 66, 255 }, grey = { 90, 94, 104, 255 };
        for ( int row = 0; row < 7; ++row )
        {
            const float z = -46.0f - row * 1.3f, y = 0.5f + row * 0.55f;
            props.box( { 8.0f, y * 0.5f, z }, { 34.0f, 0, 0 }, { 0, y * 0.5f, 0 }, { 0, 0, 0.65f }, row % 2 ? grey : wood );
            for ( float x = -25.0f; x < 41.0f; x += 1.0f )
                if ( rng.uniform() < 0.78f ) addSpectator( crowd, { x + rng.range( -0.2f, 0.2f ), y, z }, { x, y, 0.0f }, rng );
        }
        props.box( { 8.0f, 5.4f, -55.5f }, { 35.0f, 0, 0 }, { 0, 0.12f, 0 }, { 0, 0, 1.4f }, { 40, 42, 50, 255 } );
        for ( float x = -26.0f; x <= 42.0f; x += 17.0f ) props.tube( { x, 0.0f, -55.0f }, { x, 5.3f, -55.0f }, 0.12f, 6, steel );
        // A screen beside the stands.
        props.box( { 52.0f, 6.0f, -40.0f }, { 4.5f, 0, 0 }, { 0, 2.6f, 0 }, { 0, 0, 0.15f }, { 18, 20, 26, 255 } );
        props.tube( { 49.0f, 0.0f, -40.2f }, { 49.0f, 3.5f, -40.2f }, 0.15f, 6, steel );
        props.tube( { 55.0f, 0.0f, -40.2f }, { 55.0f, 3.5f, -40.2f }, 0.15f, 6, steel );
    }

    // At the resort a chairlift beside the course: towers, the cable, a few chairs.
    if ( c.index() == 0 )
    {
        const float lx = 102.0f;
        Vector3     last{};
        for ( float z = -60.0f; z <= zTop + 40.0f; z += 45.0f )
        {
            const float   y = c.height( lx, z );
            const Vector3 top = { lx, y + 10.0f, z };
            props.tube( { lx, y - 0.5f, z }, top, 0.3f, 6, steel );
            props.box( top, { 2.2f, 0, 0 }, { 0, 0.15f, 0 }, { 0, 0, 0.2f }, steel );
            if ( z > -60.0f )
                for ( float side : { -1.8f, 1.8f } )
                {
                    props.tube( last + Vector3{ side, 0.0f, 0.0f }, top + Vector3{ side, 0.0f, 0.0f }, 0.03f, 4, { 40, 40, 44, 255 } );
                    for ( float u = 0.2f; u < 1.0f; u += 0.3f )
                    {
                        const Vector3 at = Vector3Lerp( last, top, u ) + Vector3{ side, -0.3f - 0.6f * std::sin( Pi * u ), 0.0f };
                        props.tube( at, at - Vector3{ 0, 1.4f, 0 }, 0.02f, 4, steel );
                        props.box( at - Vector3{ 0, 1.6f, 0 }, { 0.5f, 0, 0 }, { 0, 0.05f, 0 }, { 0, 0, 0.25f }, { 200, 40, 40, 255 } );
                    }
                }
            last = top;
        }
    }

    // Floodlights at night: masts beside the course every 40 m, in turn left and right, and round the stadium.
    m_lampsOn = light.m_night > 0.5f;
    if ( m_lampsOn )
    {
        m_floods.clear();
        auto mast = [&]( Vector3 base, Vector3 toward )
        {
            props.tube( base - Vector3{ 0, 0.5f, 0 }, base + Vector3{ 0, 15.0f, 0 }, 0.16f, 6, steel );
            const Vector3 d = Vector3Normalize( Vector3{ toward.x - base.x, 0.0f, toward.z - base.z } );
            lamps.box( base + Vector3{ 0, 15.2f, 0 } + d * 0.3f, { 0.7f, 0, 0 }, { 0, 0.35f, 0 }, { 0, 0, 0.7f }, { 255, 246, 220, 255 } );
            m_floods.push_back( { base + Vector3{ 0, 15.2f, 0 } + d * 0.4f, toward, 8.0f } );
        };
        int k = 0;
        for ( float s = 12.0f; s < c.length() - 10.0f; s += 40.0f, ++k )
        {
            const float   side = k % 2 ? 1.0f : -1.0f;
            const float   off = c.part( s ) == SkimoPartE::DESCENT ? c.halfWidth( s ) + 6.0f : 7.0f;
            const Vector3 p = c.place( s, side * off );
            mast( p, c.place( s, 0.0f ) );
        }
        for ( float x = -25.0f; x <= 45.0f; x += 35.0f ) mast( { x, 0.0f, -60.0f }, { x, 0.0f, -10.0f } );
    }

    // The forest: on the valley's sides and above, away from the course, the stadium and the lift.
    {
        MeshBuilder trees;
        for ( int k = 0; k < 2600; ++k )
        {
            const float x = rng.range( x0 + 8.0f, x1 - 8.0f ), z = rng.range( z0 + 8.0f, z1 - 8.0f );
            if ( x > -70.0f && x < 80.0f && z < 8.0f && z > -80.0f ) continue;   // the stadium
            if ( c.index() == 0 && std::fabs( x - 102.0f ) < 9.0f ) continue;    // the lift
            if ( fbm( x * 0.02f + 5.0f, z * 0.02f ) < 0.42f ) continue;
            float near = 1e9f;
            for ( size_t i = 0; i < pts.size(); i += 4 )
                near = std::min( near, Vector2Distance( { x, z }, { pts[i].m_pos.x, pts[i].m_pos.z } ) );
            if ( near < 16.0f ) continue;
            if ( c.normal( x, z ).y < 0.82f ) continue;
            addTree( trees, { x, c.height( x, z ) - 0.2f, z }, rng.range( 7.0f, 15.0f ), rng );
        }
        m_trees = trees.build();
    }

    m_track = piste.build();
    m_marks = marks.build();
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_fans.build( fanSpots, 53 + c.spec().m_seed, faceTo, crowd );
}

void SkimoScene::unload()
{
    for ( Mesh *m : { &m_snow, &m_far, &m_track, &m_marks, &m_trees, &m_props, &m_lamps, &m_signs } )
        if ( m->vertexCount )
        {
            UnloadMesh( *m );
            *m = {};
        }
    m_fans.unload();
}

void SkimoScene::draw( Renderer &r, const Figure &figure ) const
{
    r.draw( m_far, SurfaceE::SNOW );
    r.draw( m_snow, SurfaceE::SNOW );
    r.draw( m_track, SurfaceE::PISTE );
    r.draw( m_marks, SurfaceE::PLAIN );
    r.draw( m_trees, SurfaceE::TREE );
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    if ( m_lamps.vertexCount ) r.draw( m_lamps, SurfaceE::GLOW );
    m_fans.draw( r, figure );
}

void SkimoScene::update( const Figure &figure, float excite, Vector3 camera, float dt )
{
    m_fans.update( figure, excite, camera, dt );
}

}   // namespace coldgold
