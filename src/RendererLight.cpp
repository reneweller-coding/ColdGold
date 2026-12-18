/**
 * @file RendererLight.cpp
 * @brief The light of a scene: the weather's presets and names, a storm's gusts, the light's uniforms, the sky dome
 *        and the panorama painted round the horizon.
 * @author Rene Weller
 */
#include "RendererInternal.h"

#include "Config.h"
#include "GlExtra.h"
#include "Lang.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

namespace coldgold
{

namespace
{

constexpr float PanoramaRadius = 6000.0f;   ///< the panorama's ring round the eye (m; inside the far clip plane)

unsigned g_skySeed = 0;   ///< the seed of the competition whose weather was asked for last (eventWeather())
Vector3  g_storm{};       ///< the storm's push on the snowfall (stormDrift())

/**
 * @brief A storm's gusts: slow swells with quicker surges on them, the same for the snow, the trees and the haze.
 * @param[in] time  seconds
 * @return 0 a lull .. 1 a gust
 */
float gust( float time )
{
    const float g = 0.55f * std::sin( time * 0.53f ) + 0.30f * std::sin( time * 1.37f + 1.3f ) +
                    0.15f * std::sin( time * 3.1f + 0.4f );
    return smooth01( 0.5f + 0.5f * g );
}

/**
 * @param[in] h  a number
 * @return a value 0 .. 1 mixed from it
 */
float unit( uint32_t h )
{
    h ^= h >> 16;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return static_cast<float>( h & 0xFFFFFFu ) / static_cast<float>( 0x1000000 );
}

}   // namespace

float swayNow( const LightS &light, float time )
{
    return light.m_gale > 0.0f ? light.m_wind * ( 0.65f + 0.6f * gust( time ) ) : light.m_wind;
}

LightS lightPreset( int kind )
{
    LightS l;
    // The noon's grading: hardly any, a touch of contrast and colour, a clear blue in the shadows.
    l.m_grade = { { 0.0f, 0.004f, 0.012f }, { 1.0f, 1.0f, 1.0f }, 1.04f, 1.03f, 0.15f };
    switch ( kind )
    {
    case 1:   // sunset: a low warm sun ahead, a pink horizon
        l.m_sunDir = { 0.55f, 0.17f, 0.55f };
        // The sun's light pink and orange on the snow, the sky's a cold blue-violet in the shade (the snow's own white
        // throws it back from below, a little cooler still).
        l.m_sunColor = { 1.14f, 0.84f, 0.60f };
        l.m_skyAmbient = { 0.41f, 0.45f, 0.64f };
        l.m_groundAmbient = { 0.42f, 0.42f, 0.49f };
        l.m_fogColor = { 0.80f, 0.66f, 0.62f };
        l.m_fogDensity = 0.00036f;
        l.m_zenith = { 0.16f, 0.22f, 0.50f };
        l.m_horizon = { 1.00f, 0.60f, 0.42f };
        l.m_clouds = 0.3f;
        l.m_shadow = 0.8f;
        l.m_wind = 0.2f;
        l.m_bank = 0.010f;   // evening mist in the valley
        l.m_alpenglow = 0.85f;
        // Golden: warm light and cool blue-violet shadows, rich colours (a warm lift and a yellow gain made the snow in
        // the shade brown and mauve).
        l.m_grade = { { 0.006f, 0.004f, 0.016f }, { 1.05f, 0.99f, 0.90f }, 1.06f, 1.04f, 0.19f };
        break;
    case 2:   // night: floodlights from high above, a dark valley around the lit arena, stars
        l.m_sunDir = { 0.12f, 0.92f, 0.30f };
        l.m_sunColor = { 0.92f, 0.92f, 0.98f };
        l.m_skyAmbient = { 0.30f, 0.32f, 0.42f };
        l.m_groundAmbient = { 0.30f, 0.30f, 0.36f };
        l.m_fogColor = { 0.04f, 0.06f, 0.11f };
        l.m_fogDensity = 0.0009f;
        l.m_zenith = { 0.01f, 0.02f, 0.06f };
        l.m_horizon = { 0.05f, 0.08f, 0.16f };
        l.m_night = 1.0f;
        l.m_clouds = 0.0f;
        l.m_snow = 1.4f;
        l.m_shadow = 0.75f;
        {
            // The clear night's sky: a competition of a series has its own, else each day its own. The moon low
            // over the mountains ahead, between a slim crescent and nearly full; northern lights in about every
            // third night.
            const uint32_t seed = g_skySeed ? g_skySeed : static_cast<uint32_t>( std::time( nullptr ) / 86400 );
            const float    turn = ( unit( seed * 2654435761u + 11u ) - 0.5f ) * 1.1f;
            const float    high = 0.30f + 0.25f * unit( seed * 40503u + 5u );
            l.m_moonDir = { 0.71f * ( std::cos( turn ) - std::sin( turn ) ), high,
                            0.71f * ( std::sin( turn ) + std::cos( turn ) ) };
            l.m_moon = 0.14f + 0.72f * unit( seed * 69069u + 1u );
            l.m_aurora = unit( seed * 1103515245u + 12345u ) < 0.34f ? 0.6f + 0.4f * unit( seed * 7919u + 3u ) : 0.0f;
        }
        // Deep blue: the dark parts sink into blue, the floodlit snow stays white, the colours a little quieter.
        l.m_grade = { { 0.0f, 0.010f, 0.034f }, { 0.95f, 0.98f, 1.05f }, 0.94f, 1.06f, 0.24f };
        break;
    case 3:   // overcast: no sun to speak of, a white sky, snow falling
        l.m_sunDir = { 0.2f, 0.8f, 0.3f };
        l.m_sunColor = { 0.34f, 0.35f, 0.37f };
        l.m_skyAmbient = { 0.84f, 0.86f, 0.90f };
        l.m_groundAmbient = { 0.62f, 0.63f, 0.67f };
        l.m_fogColor = { 0.74f, 0.76f, 0.80f };
        l.m_fogDensity = 0.0011f;
        l.m_zenith = { 0.62f, 0.65f, 0.70f };
        l.m_horizon = { 0.78f, 0.80f, 0.84f };
        l.m_clouds = 1.0f;
        l.m_snow = 3.0f;
        l.m_shadow = 0.35f;
        l.m_wind = 0.75f;
        l.m_bank = 0.005f;
        // Flat and grey: the blacks lifted into a cool grey, the colours pale, little contrast.
        l.m_grade = { { 0.030f, 0.032f, 0.038f }, { 0.97f, 0.98f, 1.0f }, 0.80f, 0.92f, 0.12f };
        break;
    case 4:   // changing: sun between big clouds, their shadows drifting over the snow, a gusty wind
        l.m_sunColor = { 0.98f, 0.93f, 0.84f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.55f;
        l.m_cloudShadow = 0.6f;
        l.m_wind = 0.7f;
        l.m_snow = 0.35f;
        l.m_grade = { { 0.0f, 0.004f, 0.014f }, { 1.0f, 1.0f, 1.01f }, 1.02f, 1.03f, 0.16f };
        break;
    case 6:   // a blizzard: no sun, grey-white all round, the snow driven sideways in gusts, the trees bending
        l.m_sunDir = { 0.2f, 0.8f, 0.3f };
        l.m_sunColor = { 0.24f, 0.25f, 0.27f };
        l.m_skyAmbient = { 0.80f, 0.83f, 0.88f };
        l.m_groundAmbient = { 0.62f, 0.64f, 0.68f };
        l.m_fogColor = { 0.76f, 0.78f, 0.82f };
        l.m_fogDensity = 0.0055f;
        l.m_zenith = { 0.60f, 0.63f, 0.68f };
        l.m_horizon = { 0.74f, 0.76f, 0.80f };
        l.m_clouds = 1.0f;
        l.m_snow = 4.2f;
        l.m_shadow = 0.2f;
        l.m_wind = 2.0f;
        l.m_gale = 13.0f;
        // Flat and cold: the darks lifted into a blue-grey, the colours drained.
        l.m_grade = { { 0.036f, 0.042f, 0.054f }, { 0.95f, 0.97f, 1.0f }, 0.70f, 0.88f, 0.20f };
        break;
    case 7:   // sunrise: the sun just up on the other side, gold and orange over the horizon, long soft shadows
        l.m_sunDir = { -0.62f, 0.25f, -0.52f };
        l.m_sunColor = { 1.20f, 0.92f, 0.74f };
        l.m_skyAmbient = { 0.47f, 0.52f, 0.72f };   // the shade a cold blue under the clear morning sky
        l.m_groundAmbient = { 0.50f, 0.49f, 0.55f };
        l.m_fogColor = { 0.88f, 0.78f, 0.68f };
        l.m_fogDensity = 0.00034f;
        l.m_zenith = { 0.24f, 0.36f, 0.64f };
        l.m_horizon = { 1.00f, 0.70f, 0.48f };
        l.m_clouds = 0.2f;
        l.m_shadow = 0.85f;
        l.m_wind = 0.1f;
        l.m_snow = 0.0f;
        l.m_bank = 0.020f;   // morning mist in the valley
        l.m_alpenglow = 1.0f;
        // A clear cold morning: a little blue in the deepest shadows only, the snow in the light a warm cream (it was
        // pink and violet: the blue lift and the pink tint together).
        l.m_grade = { { 0.004f, 0.010f, 0.026f }, { 1.02f, 1.00f, 0.97f }, 1.05f, 1.03f, 0.18f };
        break;
    case 5:   // fog in the valley: sun above a white sea lying round the outrun, hardly a breath of wind
        l.m_fogColor = { 0.82f, 0.85f, 0.91f };
        l.m_horizon = { 0.80f, 0.85f, 0.93f };
        l.m_fogDensity = 0.0004f;
        l.m_clouds = 0.1f;
        l.m_bank = 0.035f;
        l.m_wind = 0.12f;
        l.m_snow = 0.0f;
        // Soft: the white of the fog lifts the darks, the colours a little milky.
        l.m_grade = { { 0.020f, 0.022f, 0.030f }, { 1.0f, 1.0f, 1.02f }, 0.92f, 0.95f, 0.13f };
        break;
    default: break;
    }
    return l;
}

Vector3 stormDrift()
{
    return g_storm;
}

float panoramaGround( Vector3 eye, float reach, const std::function<float( float, float )> &height )
{
    float lowest = 1e9f;
    for ( int i = 0; i < 72; ++i )
    {
        const float a = static_cast<float>( i ) / 72.0f * 2.0f * Pi;
        float       horizon = -1e9f;
        for ( float r = 60.0f; r <= reach; r += std::max( 20.0f, r * 0.04f ) )
            horizon =
                std::max( horizon, ( height( eye.x + r * std::cos( a ), eye.z + r * std::sin( a ) ) - eye.y ) / r );
        lowest = std::min( lowest, horizon );
    }
    // The ring is 6 km round the eye (drawPanorama()); a little lower still, so no seam of sky shows over the rim.
    return eye.y + lowest * PanoramaRadius - 20.0f;
}

int eventWeather( int own, unsigned seed )
{
    g_skySeed = seed;   // its night sky (lightPreset())
    if ( seed == 0 || own == W_NIGHT ) return own;   // a floodlit night stays one (and no night where no lamps are)
    uint32_t h = seed * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    if ( h % 100u < 40u ) return own;
    // Now and then a blizzard or a sunrise (from other bits, so the rest keep the weather they always had).
    if ( ( h >> 20 ) % 100u < 12u ) return ( h >> 28 ) & 1u ? W_BLIZZARD : W_SUNRISE;
    static constexpr int Others[6] = { W_DAY, W_CHANGING, W_SNOW, W_FOG, W_SUNSET, W_CHANGING };
    return Others[( h >> 8 ) % 6u];
}

const char *weatherName( int kind )
{
    switch ( kind )
    {
    case W_SUNSET: return L( "Abendsonne", "evening sun" );
    case W_NIGHT: return L( "Flutlicht", "floodlights" );
    case W_SNOW: return L( "Schneefall", "snowfall" );
    case W_CHANGING: return L( "wechselhaft", "sun and clouds" );
    case W_FOG: return L( "Nebel im Tal", "valley fog" );
    case W_BLIZZARD: return L( "Schneesturm", "blizzard" );
    case W_SUNRISE: return L( "Sonnenaufgang", "sunrise" );
    default: return L( "sonnig", "sunny" );
    }
}

void Renderer::setPanorama( int id, float groundY, float turn )
{
    m_panoId = id >= 0 && id < Panoramas ? id : P_NONE;
    m_panoY = groundY;
    m_panoTurn = turn;
    // The painting is loaded when a venue first asks for it (one at a time; at half its size on low quality).
    const bool half = m_quality == 0;
    if ( !m_ready || m_panoId < 0 || ( m_panoId == m_panoLoaded && half == m_panoHalf ) ) return;
    if ( m_panoTex.id > 0 ) UnloadTexture( m_panoTex );
    m_panoTex = {};
    m_panoLoaded = m_panoId;
    m_panoHalf = half;
    static const char *const Names[Panoramas] = { "alpine",  "prealps",    "dolomites",   "valley",      "nordic",
                                                  "city",    "fjord",      "lapland",     "japan",       "rockies",
                                                  "nordiclake", "plateau", "dusk",        "tatra",       "carpathians",
                                                  "pyrenees", "korea",     "tianshan",    "jura",        "coastrange" };
    const std::string        path = assetsDir() + "/textures/world/pano_" + Names[m_panoId] + ".png";
    Image                    img = LoadImage( path.c_str() );
    if ( img.data == nullptr ) return;   // without it the sky alone, as before
    if ( half ) ImageResize( &img, img.width / 2, img.height / 2 );
    m_panoTex = LoadTextureFromImage( img );
    UnloadImage( img );
    GenTextureMipmaps( &m_panoTex );
    SetTextureFilter( m_panoTex, TEXTURE_FILTER_TRILINEAR );
    SetTextureWrap( m_panoTex, TEXTURE_WRAP_REPEAT );
    // Round the circle it repeats; up and down it ends (wrapped, the small mipmaps would bleed its foot over the
    // peaks into the sky).
    const GlExtraS &g = glExtra();
    if ( g.bindTexture && g.texParameteri )
    {
        g.bindTexture( gl::Texture2d, m_panoTex.id );
        g.texParameteri( gl::Texture2d, gl::WrapT, gl::ClampToEdge );
        g.bindTexture( gl::Texture2d, 0 );
    }
    m_panoMat.maps[MATERIAL_MAP_DIFFUSE].texture = m_panoTex;
}

void Renderer::drawPanorama( Vector3 eye )
{
    if ( m_panoId < 0 || m_panoId != m_panoLoaded || m_panoTex.id == 0 ) return;
    // A ring 6 km round the eye (inside the far clip plane, behind every venue's scenery), as tall as its painting's
    // aspect asks (square pixels: make_world_textures.py gives each its height).
    const float radius = PanoramaRadius;
    const float height =
        2.0f * Pi * radius * static_cast<float>( m_panoTex.height ) / static_cast<float>( m_panoTex.width );
    const float turn = m_panoTurn / ( 2.0f * Pi );
    SetShaderValue( m_pano, GetShaderLocation( m_pano, "turn" ), &turn, SHADER_UNIFORM_FLOAT );
    const Matrix m = MatrixMultiply( MatrixScale( radius, height, radius ), MatrixTranslate( eye.x, m_panoY, eye.z ) );
    DrawMesh( m_panoRing, m_panoMat, m );
    rlDrawRenderBatchActive();
}

void Renderer::lightUniforms( Vector3 eye, const LightS &light, float time )
{
    m_time = time;
    const Vector3 sun = Vector3Normalize( light.m_sunDir );
    uniform( "sunDir", &sun, SHADER_UNIFORM_VEC3 );
    uniform( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
    uniform( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "groundAmbient", &light.m_groundAmbient, SHADER_UNIFORM_VEC3 );
    uniform( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    // A storm: the gusts thicken the driving snow (the sight closes and opens again), drive the flakes and bend the
    // trees; the snow on the ground streams along with them.
    const float storm = light.m_gale > 0.0f ? gust( time ) : 0.5f;
    const float fog = light.m_fogDensity * ( light.m_gale > 0.0f ? 0.75f + 0.5f * storm : 1.0f );
    uniform( "fogDensity", &fog, SHADER_UNIFORM_FLOAT );
    g_storm = Vector3{ WindDir.x, 0.0f, WindDir.y } * ( light.m_gale * ( 0.55f + 0.6f * storm ) );
    const float spin[4] = { WindDir.x, WindDir.y, time * light.m_gale * 0.8f,
                            clampf( light.m_gale / 12.0f, 0.0f, 1.0f ) * ( 0.55f + 0.45f * storm ) };
    uniform( "spindrift", spin, SHADER_UNIFORM_VEC4 );
    uniform( "camPos", &eye, SHADER_UNIFORM_VEC3 );
    uniform( "time", &time, SHADER_UNIFORM_FLOAT );
    uniform( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
    // A weak sun behind thick cloud (snowfall, a storm) casts only faint shadows; a clear day's, an evening's and
    // the floodlights' stay as they are.
    const float strength = ( light.m_sunColor.x + light.m_sunColor.y + light.m_sunColor.z ) / 3.0f;
    const float sunShade = clampf( ( strength - 0.15f ) / 0.45f, 0.2f, 1.0f );
    uniform( "sunShade", &sunShade, SHADER_UNIFORM_FLOAT );
    // The wind: the trees sway, the clouds and their shadows drift, fog banks move slowly through the valley.
    const Vector2 windDir = WindDir;
    const Vector3 sway = { windDir.x, windDir.y, swayNow( light, time ) };
    uniform( "treeSway", &sway, SHADER_UNIFORM_VEC3 );
    const Vector4 face = { eye.x, eye.y, eye.z, 1.0f };   // the far trees' pictures face the eye (the mirror's too)
    uniform( "treeView", &face, SHADER_UNIFORM_VEC4 );
    const float   drift = time * ( 0.012f + 0.05f * light.m_wind );
    const Vector3 cloudShadow = { windDir.x * drift, windDir.y * drift, light.m_cloudShadow * ( 1.0f - light.m_night ) };
    uniform( "cloudShadow", &cloudShadow, SHADER_UNIFORM_VEC3 );
    const float bank[4] = { m_bankY, m_bankH, m_bankOn ? light.m_bank : 0.0f, time * 0.004f };
    uniform( "fogBank", bank, SHADER_UNIFORM_VEC4 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "night" ), &light.m_night, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "clouds" ), &light.m_clouds, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "sunDir" ), &sun, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "zenith" ), &light.m_zenith, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "horizon" ), &light.m_horizon, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "fogColor" ), &light.m_fogColor, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "time" ), &time, SHADER_UNIFORM_FLOAT );
    // The night sky (a clear night: the moon, its light on the snow, the northern lights) and the alpenglow of a low
    // sun (the clearer the evening, the stronger).
    const bool    clear = light.m_night > 0.5f && light.m_clouds < 0.5f;
    const Vector3 moonDir = Vector3Normalize( light.m_moonDir );
    const float   moonAge = light.m_moon - std::floor( light.m_moon );
    const float   full = 0.5f - 0.5f * std::cos( moonAge * 2.0f * Pi );
    const Vector2 moon = { moonAge, clear && light.m_moon >= 0.0f ? 1.0f : 0.0f };
    const float   moonLight[4] = { moonDir.x, moonDir.y, moonDir.z, moon.y * 0.55f * ( 0.25f + 0.75f * full ) };
    const float   aurora = clear ? light.m_aurora : 0.0f;
    const float   alpenglow = light.m_alpenglow * ( 1.0f - light.m_night ) * ( 1.0f - 0.8f * light.m_clouds );
    uniform( "moonLight", moonLight, SHADER_UNIFORM_VEC4 );
    uniform( "alpenglow", &alpenglow, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "moonDir" ), &moonDir, SHADER_UNIFORM_VEC3 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "moon" ), &moon, SHADER_UNIFORM_VEC2 );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "aurora" ), &aurora, SHADER_UNIFORM_FLOAT );
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "alpenglow" ), &alpenglow, SHADER_UNIFORM_FLOAT );
    const float   skyWind = time * ( 0.003f + 0.012f * light.m_wind );
    const Vector2 skyDrift = { 0.80f * skyWind, 0.60f * skyWind };
    SetShaderValue( m_sky, GetShaderLocation( m_sky, "drift" ), &skyDrift, SHADER_UNIFORM_VEC2 );
    // The panorama's light: the same sun, sky, haze, moon, alpenglow, clouds' shadows and valley fog.
    if ( m_panoId >= 0 )
    {
        auto set = [this]( const char *name, const void *value, int type )
        { SetShaderValue( m_pano, GetShaderLocation( m_pano, name ), value, type ); };
        set( "sunColor", &light.m_sunColor, SHADER_UNIFORM_VEC3 );
        set( "skyAmbient", &light.m_skyAmbient, SHADER_UNIFORM_VEC3 );
        set( "fogColor", &light.m_fogColor, SHADER_UNIFORM_VEC3 );
        set( "fogDensity", &light.m_fogDensity, SHADER_UNIFORM_FLOAT );
        set( "night", &light.m_night, SHADER_UNIFORM_FLOAT );
        set( "clouds", &light.m_clouds, SHADER_UNIFORM_FLOAT );
        set( "alpenglow", &alpenglow, SHADER_UNIFORM_FLOAT );
        set( "moonLight", moonLight, SHADER_UNIFORM_VEC4 );
        set( "cloudShadow", &cloudShadow, SHADER_UNIFORM_VEC3 );
        set( "bank", &light.m_bank, SHADER_UNIFORM_FLOAT );
        set( "time", &time, SHADER_UNIFORM_FLOAT );
    }
}

void Renderer::drawSky( Vector3 eye )
{
    rlDisableDepthMask();
    rlDisableBackfaceCulling();
    const Matrix dome =
        MatrixMultiply( MatrixScale( 4000.0f, 4000.0f, 4000.0f ), MatrixTranslate( eye.x, eye.y, eye.z ) );
    DrawMesh( m_dome, m_skyMat, dome );
    rlDrawRenderBatchActive();
    drawPanorama( eye );
    rlEnableDepthMask();
    // The scene after it with its back faces culled (it was left to the order of the draws once: a mirrored inrun
    // groove showed at the old hills and vanished at the new ones, where a forest is drawn before it).
    sceneCulling();
}

}   // namespace coldgold
