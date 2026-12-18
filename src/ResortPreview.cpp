/**
 * @file ResortPreview.cpp
 * @brief The preview of the resort pool and the ice halls (see ResortPreview.h): builds a venue-less stand-in world
 *        (a bowl of terrain with a course through it, or a hall or lake) and draws it with the game's renderer under
 *        an orbiting camera.
 * @author Rene Weller
 */
#include "ResortPreview.h"

#include "Assets.h"
#include "Fans.h"
#include "Figure.h"
#include "IceHall.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Renderer.h"
#include "Resort.h"
#include "ResortDress.h"

#include <raylib.h>
#include <rlgl.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief The command line's preview options. */
struct OptionsS
{
    bool        m_resort = false;     ///< --resort
    bool        m_resortAll = false;  ///< ... all
    bool        m_pano = false;       ///< ... pano: one resort for each panorama, seen from the middle over a flat land
    int         m_resortIndex = 0;    ///< ... which
    bool        m_hall = false;       ///< --hall
    bool        m_hallAll = false;    ///< ... all
    int         m_hallKind = 1;       ///< ... which kind
    int         m_rink = 0;           ///< --rink
    int         m_view = 0;           ///< --view
    bool        m_close = false;      ///< --close: a resort's camera looks at its first hamlet
    bool        m_night = false;      ///< --night
    float       m_angle = -1000.0f;   ///< --angle (degrees; none: turning)
    float       m_dist = 0.0f;        ///< --dist
    float       m_height = 0.0f;      ///< --height
};

/** @return the options of the command line */
OptionsS parseOptions( int argc, char **argv )
{
    OptionsS o;
    for ( int i = 1; i < argc; ++i )
    {
        const std::string a = argv[i];
        auto              next = [&]() { return i + 1 < argc ? std::string( argv[++i] ) : std::string(); };
        if ( a == "--resort" )
        {
            const std::string v = next();
            o.m_resort = true;
            if ( v == "all" ) o.m_resortAll = true;
            else if ( v == "pano" )
            {
                o.m_resortAll = true;
                o.m_pano = true;
            }
            else if ( !v.empty() && ( std::isdigit( static_cast<unsigned char>( v[0] ) ) != 0 ) ) o.m_resortIndex = std::atoi( v.c_str() );
            else
                o.m_resortIndex = std::max( 0, resortIndex( v ) );
        }
        else if ( a == "--hall" )
        {
            const std::string v = next();
            o.m_hall = true;
            if ( v == "all" ) o.m_hallAll = true;
            else
                o.m_hallKind = std::clamp( std::atoi( v.c_str() ), 0, static_cast<int>( HallKindE::Kinds ) - 1 );
        }
        else if ( a == "--rink" ) o.m_rink = std::clamp( std::atoi( next().c_str() ), 0, static_cast<int>( RinkKindE::Rinks ) - 1 );
        else if ( a == "--view" ) o.m_view = std::clamp( std::atoi( next().c_str() ), 0, 2 );
        else if ( a == "--night" ) o.m_night = true;
        else if ( a == "--close" ) o.m_close = true;
        else if ( a == "--angle" ) o.m_angle = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--dist" ) o.m_dist = static_cast<float>( std::atof( next().c_str() ) );
        else if ( a == "--height" ) o.m_height = static_cast<float>( std::atof( next().c_str() ) );
    }
    return o;
}

/** @brief A scene the preview draws: its parts as functions. */
struct SceneS
{
    std::string                                    m_label;                   ///< what the picture shows
    LightS                                         m_light;                   ///< the light
    bool                                           m_ice = false;             ///< the ice mirrors (a hall, a rink)
    float                                          m_shadowRadius = 90.0f;    ///< the shadow map's reach
    Vector4                                        m_zone{ -100, 100, 60, 30 };   ///< the lamp zone
    std::function<void( Renderer &, bool )>        m_draw;                    ///< draws the scene
    std::function<void( Renderer & )>              m_panorama;                ///< sets the panorama
    std::function<void( float, Vector3 )>          m_update;                  ///< moves it
    std::function<Camera3D( float )>               m_camera;                  ///< the camera at a time
    std::function<void()>                          m_unload;                  ///< frees it
    Vector3                                        m_hamlet{};                ///< a resort's first hamlet
};

/** @brief A camera looking at a point from an angle (degrees), a distance and a height. */
Camera3D orbit( Vector3 target, float angleDeg, float dist, float height, float fov = 55.0f )
{
    Camera3D c{};
    const float a = angleDeg * DegToRad;
    c.position = { target.x + std::cos( a ) * dist, target.y + height, target.z + std::sin( a ) * dist };
    c.target = target;
    c.up = { 0, 1, 0 };
    c.fovy = fov;
    c.projection = CAMERA_PERSPECTIVE;
    return c;
}

// ------------------------------------------------------------------------------------------------ a resort's world

/** @brief The stand-in terrain of a resort: a flat floor, the land rising round it, a corridor kept level. */
struct TerrainS
{
    float    m_relief = 0.8f;   ///< steepness
    unsigned m_seed = 1u;       ///< shape
    float    m_lake = 280.0f;   ///< the floor's radius

    /** @return the distance to the course (the centre line along x, 300 m each way) */
    static float courseDistance( float x, float z )
    {
        const float cx = std::clamp( x, -300.0f, 300.0f );
        return std::hypot( x - cx, z );
    }

    /** @return the height at a place */
    float height( float x, float z ) const
    {
        const float d = std::hypot( x, z ) / m_lake;
        if ( d <= 1.0f ) return 0.0f;
        const float t = d - 1.0f;
        const float n = fbm( x * 0.004f + static_cast<float>( m_seed % 811u ), z * 0.004f );
        float       h = m_relief * ( std::pow( t, 1.3f ) * 75.0f + n * 45.0f * smooth01( t * 1.5f ) );
        h += 1.4f * smooth01( t * 8.0f ) * ( 1.0f - smooth01( t * 2.0f ) );
        h = std::min( h, m_relief * 260.0f );
        return h * smooth01( ( courseDistance( x, z ) - 26.0f ) / 70.0f );
    }
};

/** @brief The ground as a mesh: snow, rock on the steep, dark patches of forest floor. */
Mesh groundMesh( const TerrainS &t, const ResortS &r, float &panoramaY )
{
    const float        step = 18.0f, extent = 1000.0f;
    const int          n = static_cast<int>( 2.0f * extent / step ) + 1;
    std::vector<float> grid( static_cast<size_t>( n ) * n );
    for ( int k = 0; k < n; ++k )
        for ( int i = 0; i < n; ++i ) grid[static_cast<size_t>( k ) * n + i] = t.height( -extent + static_cast<float>( i ) * step, -extent + static_cast<float>( k ) * step );
    panoramaY = panoramaGround( { 0.0f, 4.0f, 0.0f }, extent - 20.0f, [&]( float x, float z ) { return std::fabs( x ) < extent && std::fabs( z ) < extent ? t.height( x, z ) : -1e6f; } );
    auto        g = [&]( int i, int k ) { return grid[static_cast<size_t>( std::clamp( k, 0, n - 1 ) ) * n + std::clamp( i, 0, n - 1 )]; };
    MeshBuilder mb;
    for ( int k = 0; k + 1 < n; ++k )
        for ( int i = 0; i + 1 < n; ++i )
        {
            const int ci[4] = { i, i + 1, i + 1, i }, ck[4] = { k, k, k + 1, k + 1 };
            Vector3   p[4], nn[4];
            for ( int q = 0; q < 4; ++q )
            {
                p[q] = { -extent + static_cast<float>( ci[q] ) * step, g( ci[q], ck[q] ) - 0.05f, -extent + static_cast<float>( ck[q] ) * step };
                const float dx = ( g( ci[q] + 1, ck[q] ) - g( ci[q] - 1, ck[q] ) ) / ( 2.0f * step );
                const float dz = ( g( ci[q], ck[q] + 1 ) - g( ci[q], ck[q] - 1 ) ) / ( 2.0f * step );
                nn[q] = Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
            }
            const int order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const float rock = smooth01( ( 0.76f - nn[o].y ) / 0.2f );
                const float woods = smooth01( ( fbm( p[o].x * 0.003f, p[o].z * 0.003f ) - 0.45f ) * 5.0f ) * smooth01( p[o].y / 12.0f ) * r.m_treeDensity;
                const Color col = mixColor( r.m_snow, { 58, 72, 66, 255 }, woods * 0.6f );
                const float trod = TerrainS::courseDistance( p[o].x, p[o].z ) < 24.0f ? 0.5f : 0.0f;
                mb.vertex( p[o], nn[o], mixColor( mixColor( col, { 104, 102, 108, 255 }, rock * 0.8f ), { 204, 214, 232, 255 }, trod ) );
            }
        }
    return mb.build();
}

/** @brief A stand-in venue: the course's ribbon with poles, a finish arch, and a core of trodden snow. */
Mesh venueMesh( bool night )
{
    MeshBuilder mb;
    const Color blue = { 150, 190, 235, 255 }, red = { 210, 50, 50, 255 }, steel = { 120, 126, 136, 255 };
    for ( float x = -300.0f; x < 300.0f; x += 6.0f )
        for ( Vector3 v : { Vector3{ x, 0.02f, -9.0f }, { x, 0.02f, 9.0f }, { x + 6.0f, 0.02f, 9.0f }, { x, 0.02f, -9.0f }, { x + 6.0f, 0.02f, 9.0f }, { x + 6.0f, 0.02f, -9.0f } } )
            mb.vertex( v, { 0, 1, 0 }, blue );
    for ( float x = -300.0f; x <= 300.0f; x += 20.0f )
        for ( float z : { -10.0f, 10.0f } ) mb.tube( { x, 0.0f, z }, { x, 2.2f, z }, 0.05f, 4, red );
    // A finish arch and two flag masts: something of a venue's size to judge the village against.
    mb.tube( { 150.0f, 0.0f, -11.0f }, { 150.0f, 7.0f, -11.0f }, 0.2f, 6, steel );
    mb.tube( { 150.0f, 0.0f, 11.0f }, { 150.0f, 7.0f, 11.0f }, 0.2f, 6, steel );
    mb.box( { 150.0f, 7.2f, 0.0f }, { 0.3f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 11.4f }, night ? Color{ 255, 240, 200, 255 } : Color{ 220, 40, 40, 255 } );
    return mb.build();
}

/** @brief The scene of a resort. */
std::shared_ptr<SceneS> resortScene( const ResortS &r, bool night, int quality, int weather, bool pano )
{
    auto s = std::make_shared<SceneS>();
    auto terrain = std::make_shared<TerrainS>();
    terrain->m_relief = pano ? std::min( r.m_relief, 0.10f ) : r.m_relief;
    terrain->m_seed = r.m_seed;
    auto panoY = std::make_shared<float>( 0.0f );
    auto ground = std::make_shared<Mesh>( groundMesh( *terrain, r, *panoY ) );
    auto venue = std::make_shared<Mesh>( venueMesh( night ) );
    auto dress = std::make_shared<ResortDressing>();
    DressAreaS area;
    area.m_centre = { 0, 0, 0 };
    area.m_inner = 70.0f;
    area.m_radius = 700.0f;
    area.m_ground = [terrain]( float x, float z ) { return terrain->height( x, z ); };
    area.m_view = { 0, 0, 0 };
    area.keepOutPath( { { -300.0f, 0.0f }, { 300.0f, 0.0f } }, 24.0f );
    area.m_floodSpacing = night ? 60.0f : 0.0f;
    area.m_floodReach = 260.0f;
    const double t0 = GetTime();
    dress->build( r, area, quality, night );
    const DressStatsS &st = dress->stats();
    std::printf( "RESORT %-18s %-3s %-14s alt %4.0f m  %d houses %d hotels %d masts %d cabins %d trees %d lamps %d vertices  built in %.2f s\n", r.m_key.c_str(),
                 r.m_nation.c_str(), regionName( r.m_region ), r.m_altitude, st.m_houses, st.m_hotels, st.m_masts, st.m_cabins, st.m_trees, st.m_lamps, st.m_vertices,
                 GetTime() - t0 );
    s->m_label = std::string( resortName( r ) ) + "  \xC2\xB7  " + r.m_nation + "  \xC2\xB7  " + regionName( r.m_region ) + "  \xC2\xB7  " +
                 std::to_string( static_cast<int>( r.m_altitude ) ) + " m";
    s->m_light = resortLight( r, weather );
    s->m_hamlet = dress->hamletCentres().empty() ? Vector3{ 0.0f, 0.0f, 0.0f } : dress->hamletCentres()[0];
    s->m_shadowRadius = 110.0f;
    s->m_zone = { -300.0f, 300.0f, 70.0f, 40.0f };
    s->m_draw = [ground, venue, dress]( Renderer &rd, bool )
    {
        rd.draw( *ground, SurfaceE::SNOW );
        rd.draw( *venue, SurfaceE::BUILT );
        dress->draw( rd );
    };
    s->m_panorama = [&r, panoY]( Renderer &rd ) { rd.setPanorama( r.m_panorama, *panoY, r.m_panoramaTurn ); };
    s->m_update = []( float, Vector3 ) {};
    s->m_unload = [ground, venue, dress]()
    {
        UnloadMesh( *ground );
        UnloadMesh( *venue );
        dress->unload();
    };
    return s;
}

// ------------------------------------------------------------------------------------------------- a hall's world

/** @brief The scene of a hall (or the open-air rink). */
std::shared_ptr<SceneS> hallScene( HallKindE kind, RinkKindE rink, int resortIdx, bool night, int quality, int view, const Figure &figure, int weather,
                                   float distOverride, float heightOverride )
{
    auto s = std::make_shared<SceneS>();
    auto hall = std::make_shared<IceHall>();
    HallSpecS spec;
    spec.m_kind = kind;
    spec.m_rinkKind = rink;
    spec.m_rink = rinkOf( rink );
    static const char *const Names[] = { "Altes Eisstadion", "Arena am Fluss", "Vereinshalle", "Eisbahn am See" };
    spec.m_name = Names[static_cast<int>( kind )];
    spec.m_seed = 3u + static_cast<unsigned>( kind ) * 5u + static_cast<unsigned>( rink );
    spec.m_resort = resortIdx;
    spec.m_night = night;
    spec.m_quality = quality;
    const double t0 = GetTime();
    hall->build( spec );
    const HallStatsS &st = hall->stats();
    static const char *const RinkNames[] = { "oval", "short track", "curling", "eisstock" };
    static const char *const KindNames[] = { "old wooden hall", "modern steel hall", "club hall", "open air" };
    std::printf( "HALL %-18s %-12s %d vertices, %d spectators, %d lights, %d banners, hall %.0f x %.0f m, height %.0f m, built in %.2f s\n",
                 KindNames[static_cast<int>( kind )], RinkNames[static_cast<int>( rink )], st.m_vertices, st.m_spectators, st.m_lights, st.m_banners, 2.0f * st.m_halfX,
                 2.0f * st.m_halfZ, st.m_height, GetTime() - t0 );
    s->m_label = std::string( KindNames[static_cast<int>( kind )] ) + "  \xC2\xB7  " + RinkNames[static_cast<int>( rink )] + ( night ? "  \xC2\xB7  night" : "" );
    s->m_light = hall->light( weather );
    s->m_ice = true;
    s->m_shadowRadius = 60.0f;
    s->m_zone = hall->lampZone();
    s->m_draw = [hall, &figure]( Renderer &rd, bool ) { hall->draw( rd, figure ); };
    s->m_panorama = [hall]( Renderer &rd ) { hall->setPanorama( rd ); };
    s->m_update = [hall, &figure]( float dt, Vector3 cam ) { hall->update( figure, 0.5f, cam, dt ); };
    s->m_unload = [hall]() { hall->unload(); };
    const RinkS rk = spec.m_rink;
    const bool  open = kind == HallKindE::OPEN_AIR;
    const float standTop = st.m_standTop + 0.6f;
    const float standZ = rk.m_halfZ + 2.4f + 0.85f * static_cast<float>( st.m_standRows ) + 0.4f;
    s->m_camera = [rk, open, view, standTop, standZ, distOverride, heightOverride]( float angle ) -> Camera3D
    {
        Camera3D c{};
        c.up = { 0, 1, 0 };
        c.fovy = 60.0f;
        c.projection = CAMERA_PERSPECTIVE;
        if ( view == 1 )
        {
            // Low on the ice at one end, looking along the rink.
            c.position = { rk.m_centre.x - rk.m_halfX * 0.9f, 1.7f, rk.m_centre.y + std::sin( angle * DegToRad ) * rk.m_halfZ * 0.3f };
            c.target = { rk.m_centre.x + rk.m_halfX * 0.3f, 3.0f, rk.m_centre.y };
            c.fovy = 70.0f;
        }
        else if ( view == 2 )
        {
            // From the top of a long stand across the ice.
            c.position = { rk.m_centre.x + std::sin( angle * DegToRad ) * rk.m_halfX * 0.3f, standTop + 1.0f, rk.m_centre.y + standZ };
            c.target = { rk.m_centre.x, 1.0f, rk.m_centre.y - rk.m_halfZ * 0.4f };
            c.fovy = 65.0f;
        }
        else
        {
            const float R = distOverride > 0.0f ? distOverride : std::max( rk.m_halfZ * 0.6f, rk.m_halfX * 0.3f ) * ( open ? 1.5f : 1.0f );
            const float a = angle * DegToRad;
            c.position = { rk.m_centre.x + std::cos( a ) * R, heightOverride != 0.0f ? heightOverride : open ? 20.0f : 9.0f, rk.m_centre.y + std::sin( a ) * R * 0.7f };
            c.target = { rk.m_centre.x, 3.0f, rk.m_centre.y };
        }
        return c;
    };
    return s;
}

// ------------------------------------------------------------------------------------------------------ the loop

/** @brief The label font: the embedded one with the letters the names need. */
Font labelFont()
{
    int                  bytes = 0;
    const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &bytes );
    if ( !data || bytes <= 0 ) return GetFontDefault();
    std::vector<int> cps;
    for ( int c = 32; c < 128; ++c ) cps.push_back( c );
    for ( int c = 160; c < 400; ++c ) cps.push_back( c );
    Font f = LoadFontFromMemory( ".ttf", data, bytes, 30, cps.data(), static_cast<int>( cps.size() ) );
    SetTextureFilter( f.texture, TEXTURE_FILTER_BILINEAR );
    return f;
}

/** @brief Saves the framebuffer as a picture. */
void saveShot( const std::string &file )
{
    const int      w = GetRenderWidth(), h = GetRenderHeight();
    unsigned char *pixels = rlReadScreenPixels( w, h );
    Image          shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    ExportImage( shot, file.c_str() );
    UnloadImage( shot );
}

/** @return a file name with a number before its extension */
std::string numbered( const std::string &base, int n )
{
    std::string name = base;
    const size_t dot = name.rfind( '.' );
    char         num[16];
    std::snprintf( num, sizeof( num ), "_%03d", n );
    name.insert( dot == std::string::npos ? name.size() : dot, num );
    return name;
}

/** @brief One frame of a scene. */
void drawFrame( Renderer &r, SceneS &s, const Camera3D &cam, float t, const Font &font )
{
    BeginDrawing();
    r.setLampLevel( 1.0f );
    r.setSnowExposure( 1.0f );
    if ( s.m_panorama ) s.m_panorama( r );
    const Vector3 look = Vector3Normalize( cam.target - cam.position );
    const Vector3 focus = cam.position + look * 30.0f;
    r.shadowPass( focus, s.m_shadowRadius, s.m_light, [&]() { s.m_draw( r, true ); } );
    if ( s.m_ice ) r.reflectionPass( cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, s.m_light, t, [&]() { s.m_draw( r, true ); } );
    r.begin( cam, s.m_light, t );
    r.setLampZone( s.m_zone.x, s.m_zone.y, s.m_zone.z, s.m_zone.w );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    s.m_draw( r, false );
    r.end();
    DrawTextEx( font, s.m_label.c_str(), { 17.0f, 13.0f }, 30.0f, 1.0f, { 0, 0, 0, 200 } );
    DrawTextEx( font, s.m_label.c_str(), { 16.0f, 12.0f }, 30.0f, 1.0f, { 250, 250, 252, 255 } );
    EndDrawing();
}

}   // namespace

bool resortPreviewRequested( int argc, char **argv )
{
    for ( int i = 1; i < argc; ++i )
        if ( !std::strcmp( argv[i], "--resort" ) || !std::strcmp( argv[i], "--hall" ) ) return true;
    return false;
}

bool resortCheckRequested( int argc, char **argv )
{
    for ( int i = 1; i < argc; ++i )
        if ( !std::strcmp( argv[i], "--resort-check" ) ) return true;
    return false;
}

int runResortCheck()
{
    std::string report;
    const bool  ok = checkResorts( &report );
    std::printf( "resorts: %d, styles: %d, %s\n", resortCount(), static_cast<int>( RegionE::Regions ), ok ? "all valid" : "FAULTS" );
    if ( !ok ) std::printf( "%s", report.c_str() );
    // The rest of the pool's promises: the weather presets exist, the glide and the cost go the right way.
    bool more = true;
    for ( const ResortS &r : resorts() )
    {
        if ( glideFactor( r ) < 0.999f || enduranceCost( r ) < 0.999f )
        {
            std::printf( "%s: the air's numbers are off\n", r.m_key.c_str() );
            more = false;
        }
    }
    if ( glideFactor( resortByKey( "gletschertal" ) ) <= glideFactor( resortByKey( "blaafjell" ) ) )
    {
        std::printf( "the glacier valley should glide faster than the fjord\n" );
        more = false;
    }
    std::fflush( stdout );
    return ok && more ? 0 : 1;
}

int runResortPreview( int argc, char **argv, const LaunchS &launch )
{
    const OptionsS o = parseOptions( argc, argv );
    setLanguage( static_cast<LangE>( std::max( launch.m_language, 0 ) ) );
    const int quality = launch.m_graphics >= 0 ? std::clamp( launch.m_graphics, 0, 2 ) : 2;
    Renderer  renderer;
    renderer.init();
    renderer.setQuality( quality );
    setCrowdLevel( quality );
    Figure figure;
    if ( !figure.load( assetsDir() ) ) TraceLog( LOG_WARNING, "PREVIEW: the figure's assets are missing" );
    const Font font = labelFont();

    // The jobs: one scene each (a single one, or all of them in turn).
    struct JobS
    {
        bool        m_hall;
        int         m_a;   ///< a resort's number, a hall's kind
        int         m_b;   ///< a hall's rink
        int         m_view;
    };
    std::vector<JobS> jobs;
    if ( o.m_resort )
    {
        if ( o.m_pano )
        {
            // The first resort of each panorama.
            for ( int p = 0; p < Panoramas; ++p )
                for ( int i = 0; i < resortCount(); ++i )
                    if ( resort( i ).m_panorama == p )
                    {
                        jobs.push_back( { false, i, 0, 0 } );
                        break;
                    }
        }
        else if ( o.m_resortAll )
            for ( int i = 0; i < resortCount(); ++i ) jobs.push_back( { false, i, 0, 0 } );
        else
            jobs.push_back( { false, o.m_resortIndex, 0, 0 } );
    }
    if ( o.m_hall )
    {
        if ( o.m_hallAll )
            for ( int k = 0; k < static_cast<int>( HallKindE::Kinds ); ++k )
                for ( int rk = 0; rk < static_cast<int>( RinkKindE::Rinks ); ++rk )
                    for ( int v : { 0, 1, 2 } ) jobs.push_back( { true, k, rk, v } );
        else
            jobs.push_back( { true, o.m_hallKind, o.m_rink, o.m_view } );
    }
    const bool  all = ( o.m_resortAll || o.m_hallAll ) && !launch.m_bench;
    const float quit = launch.m_quitAfter > 0.0f ? launch.m_quitAfter : 12.0f;
    float       t = 0.0f;
    int         shot = 0;
    std::vector<float> frameTimes;

    for ( size_t j = 0; j < jobs.size(); ++j )
    {
        const JobS &job = jobs[j];
        std::shared_ptr<SceneS> scene;
        const int weather = o.m_night ? W_NIGHT : launch.m_weather;
        if ( job.m_hall )
            scene = hallScene( static_cast<HallKindE>( job.m_a ), static_cast<RinkKindE>( job.m_b ), -1, weather == W_NIGHT, quality, job.m_view, figure, weather, o.m_dist, o.m_height );
        else
        {
            const ResortS &r = resort( job.m_a );
            scene = resortScene( r, ( weather >= 0 ? weather : r.m_weather ) == W_NIGHT, quality, weather, o.m_pano );
            const float dist = o.m_dist > 0.0f ? o.m_dist : 150.0f, height = o.m_height != 0.0f ? o.m_height : 24.0f;
            const bool  pano = o.m_pano;
            const Vector3 hamlet = scene->m_hamlet;
            scene->m_camera = [dist, height, o, pano, hamlet]( float angle ) -> Camera3D
            {
                const float a = o.m_angle > -999.0f ? o.m_angle : angle;
                if ( o.m_close ) return orbit( hamlet + Vector3{ 0.0f, 6.0f, 0.0f }, a, o.m_dist > 0.0f ? dist : 60.0f, o.m_height != 0.0f ? height : 16.0f );
                if ( !pano ) return orbit( { 0.0f, 10.0f, 0.0f }, a, dist, height );
                // From the middle over a flat land at the horizon: the panorama's turn is part of the picture.
                Camera3D c{};
                c.position = { 0.0f, 5.0f, 0.0f };
                c.target = { std::cos( a * DegToRad ) * 300.0f, 5.0f + 300.0f * 0.045f, std::sin( a * DegToRad ) * 300.0f };
                c.up = { 0, 1, 0 };
                c.fovy = 75.0f;
                c.projection = CAMERA_PERSPECTIVE;
                return c;
            };
        }
        const float angle0 = o.m_angle > -999.0f ? o.m_angle : 30.0f;
        float       time = 0.0f;
        int         frames = 0;
        while ( !WindowShouldClose() )
        {
            const float dt = std::min( GetFrameTime(), 0.05f );
            time += dt;
            t += dt;
            ++frames;
            const float angle = o.m_angle > -999.0f ? o.m_angle : angle0 + 20.0f * ( all ? 0.0f : t );
            const Camera3D cam = scene->m_camera( angle );
            scene->m_update( dt, cam.position );
            drawFrame( renderer, *scene, cam, time, font );
            if ( launch.m_bench && t > 3.0f ) frameTimes.push_back( dt );
            if ( all )
            {
                // A few frames to settle (the shadow map, the crowd's first clips), then the picture and the next scene.
                // The renderer's wipe of a camera cut has to be over (a second), else the last scene shows through.
                if ( frames >= 4 && time >= 1.2f )
                {
                    saveShot( numbered( launch.m_screenshot.empty() ? "preview.png" : launch.m_screenshot, static_cast<int>( j ) ) );
                    break;
                }
                continue;
            }
            const std::string &file = launch.m_screenshot;
            if ( !file.empty() && launch.m_shotAt >= 0.0f )
            {
                if ( launch.m_shotEvery > 0.0f && t >= launch.m_shotAt + launch.m_shotEvery * static_cast<float>( shot ) )
                {
                    saveShot( numbered( file, shot++ ) );
                }
                else if ( launch.m_shotEvery <= 0.0f && shot == 0 && t >= launch.m_shotAt )
                {
                    saveShot( file );
                    ++shot;
                }
            }
            if ( t >= quit ) break;
        }
        if ( scene->m_unload ) scene->m_unload();
        scene.reset();
        if ( !all && t >= quit ) break;
    }
    if ( launch.m_bench && !frameTimes.empty() )
    {
        std::vector<float> f = frameTimes;
        std::sort( f.begin(), f.end() );
        double sum = 0.0;
        for ( float x : f ) sum += x;
        const float mean = static_cast<float>( sum / static_cast<double>( f.size() ) );
        auto        pct = [&]( float p ) { return f[std::min( f.size() - 1, static_cast<size_t>( p * static_cast<float>( f.size() ) ) )]; };
        std::printf( "BENCH preview graphics=%d size=%dx%d frames=%zu mean=%.2fms fps=%.0f p95=%.2fms p99=%.2fms\n", quality, GetRenderWidth(), GetRenderHeight(), f.size(),
                     mean * 1000.0f, 1.0f / mean, pct( 0.95f ) * 1000.0f, pct( 0.99f ) * 1000.0f );
        std::fflush( stdout );
    }
    releaseHallTextures();
    if ( font.texture.id != GetFontDefault().texture.id ) UnloadFont( font );
    renderer.shutdown();
    return 0;
}

}   // namespace coldgold
