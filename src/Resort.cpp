/**
 * @file Resort.cpp
 * @brief The resort pool: a profile for each landscape style (its village, its forest, its relief, its colours), and
 *        one row for each resort that picks a style, a panorama, an altitude, a weather and a name.
 * @author Rene Weller
 */
#include "Resort.h"

#include "Config.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Nations.h"

#include <cmath>
#include <set>

namespace coldgold
{

namespace
{

/** @brief What every resort of a landscape style has in common (a resort's row changes the rest). */
struct ProfileS
{
    const char *m_de;        ///< the style's name in German
    const char *m_en;        ///< ... in English
    VillageE    m_village;   ///< its buildings
    int         m_houses;    ///< houses
    int         m_hotels;    ///< hotels and lodges
    int         m_lifts;     ///< lift lines
    float       m_density;   ///< forest density
    float       m_treeLine;  ///< tree line above the venue (m)
    TreeMixS    m_mix;       ///< tree kinds
    float       m_relief;    ///< steepness of the land round the venue
    Color       m_snow;      ///< snow
    Color       m_lamp;      ///< the lamps' colour at night
    LampE       m_lampKind;  ///< the street lamps' kind
};

/** @brief The styles, in RegionE's order. */
const ProfileS Profiles[static_cast<int>( RegionE::Regions )] = {
    // HIGH_ALPS: the dark forest thins out early; heavy-snow spruces, a few firs.
    { "Hochalpen", "High Alps", VillageE::CHALETS, 14, 2, 2, 0.55f, 300.0f, { 0.04f, 0.08f, 0.14f, 0.42f },
      1.00f, { 244, 247, 253, 255 }, { 255, 214, 150, 255 }, LampE::WARM },
    // DOLOMITES: sparse forest, pale scree, snow a shade warm from the rock dust.
    { "Dolomiten", "Dolomites", VillageE::CHALETS, 12, 2, 2, 0.38f, 230.0f, { 0.05f, 0.14f, 0.12f, 0.36f },
      1.00f, { 247, 243, 239, 255 }, { 255, 208, 140, 255 }, LampE::WARM },
    // PRE_ALPS: the foothills are forested to the top; many firs.
    { "Voralpen", "Pre-Alps", VillageE::CHALETS, 18, 1, 1, 0.82f, 650.0f, { 0.05f, 0.09f, 0.28f, 0.30f },
      0.55f, { 243, 246, 252, 255 }, { 255, 216, 156, 255 }, LampE::WARM },
    // VALLEY_TOWN: a town on the valley floor; the slopes behind it forested.
    { "Talstadt", "Valley town", VillageE::CHALETS, 26, 3, 1, 0.62f, 400.0f, { 0.05f, 0.09f, 0.18f, 0.34f },
      0.70f, { 241, 245, 251, 255 }, { 255, 220, 168, 255 }, LampE::COLD },
    // NORDIC_FOREST: endless dense spruce, flat; young trees at the edge of clearings.
    { "Nordischer Wald", "Nordic forest", VillageE::NORDIC_WOOD, 12, 1, 0, 0.96f, 900.0f, { 0.03f, 0.13f, 0.10f, 0.44f },
      0.22f, { 236, 242, 251, 255 }, { 255, 224, 176, 255 }, LampE::COLD },
    // FJORD: birch and spruce on the lower slopes only; blue shadows.
    { "Fjord", "Fjord coast", VillageE::NORDIC_WOOD, 14, 1, 1, 0.50f, 240.0f, { 0.08f, 0.14f, 0.10f, 0.36f },
      0.90f, { 237, 244, 253, 255 }, { 255, 222, 172, 255 }, LampE::COLD },
    // LAPLAND: round fells, few trees, the snow-laden "ghost" spruces; the cold blue light.
    { "Lappland", "Lapland fell", VillageE::NORDIC_WOOD, 7, 1, 0, 0.42f, 130.0f, { 0.02f, 0.22f, 0.04f, 0.58f },
      0.30f, { 232, 240, 253, 255 }, { 255, 226, 180, 255 }, LampE::WARM },
    // TATRA: sharp granite, dwarf pine (young bushy trees), steep wooden huts.
    { "Tatra", "Tatra", VillageE::HIGHLAND, 12, 1, 1, 0.58f, 340.0f, { 0.05f, 0.22f, 0.10f, 0.38f },
      0.95f, { 243, 246, 252, 255 }, { 255, 212, 148, 255 }, LampE::WARM },
    // CARPATHIANS: wide wooded ridges; bare beech woods show as grey dead trees.
    { "Karpaten", "Carpathians", VillageE::HIGHLAND, 16, 1, 1, 0.86f, 700.0f, { 0.22f, 0.08f, 0.14f, 0.28f },
      0.45f, { 240, 244, 250, 255 }, { 255, 210, 146, 255 }, LampE::WARM },
    // PYRENEES: dry ridges, stone villages, little forest, snow dusted with warm dust.
    { "Pyren\xC3\xA4" "en", "Pyrenees", VillageE::STONE, 12, 1, 2, 0.30f, 220.0f, { 0.10f, 0.16f, 0.12f, 0.34f },
      0.80f, { 247, 245, 240, 255 }, { 255, 206, 138, 255 }, LampE::WARM },
    // ROCKIES: broad rock, pine forest, log lodges.
    { "Rocky Mountains", "Rocky Mountains", VillageE::LOG_LODGE, 8, 3, 2, 0.80f, 450.0f, { 0.06f, 0.08f, 0.18f, 0.40f },
      0.80f, { 242, 246, 253, 255 }, { 255, 218, 160, 255 }, LampE::WARM },
    // COAST_RANGE: dense rain forest, heavy snow.
    { "K\xC3\xBC" "stengebirge", "Coast range", VillageE::LOG_LODGE, 8, 2, 1, 1.00f, 520.0f, { 0.04f, 0.10f, 0.12f, 0.48f },
      0.85f, { 238, 243, 250, 255 }, { 255, 220, 166, 255 }, LampE::COLD },
    // JAPAN_ALPS: cedar-like firs, mist, tiled roofs.
    { "Japanische Alpen", "Japanese Alps", VillageE::PAGODA, 14, 2, 2, 0.80f, 560.0f, { 0.05f, 0.08f, 0.34f, 0.30f },
      0.80f, { 245, 247, 252, 255 }, { 255, 216, 154, 255 }, LampE::WARM },
    // KOREAN_HILLS (the enum's old name; the region is the Japanese hill country, the game has no Korea): rounded hills, bare
    // broadleaf woods (grey), a few pines.
    { "Japanisches H\xC3\xBCgelland", "Japanese hill country", VillageE::PAGODA, 10, 3, 1, 0.62f, 420.0f, { 0.34f, 0.08f, 0.10f, 0.26f },
      0.50f, { 244, 246, 250, 255 }, { 255, 224, 176, 255 }, LampE::COLD },
    // CITY: a park's few trees; a stadium among towers.
    { "Gro\xC3\x9F" "stadt", "Big city", VillageE::CITY, 24, 3, 0, 0.14f, 40.0f, { 0.20f, 0.10f, 0.10f, 0.30f },
      0.05f, { 238, 240, 244, 255 }, { 255, 178, 92, 255 }, LampE::SODIUM },
    // HIGH_PLATEAU: mesas, steppe, a few junipers; the air thin and dry.
    { "Hochplateau", "High plateau", VillageE::LOG_LODGE, 6, 2, 1, 0.14f, 110.0f, { 0.14f, 0.20f, 0.04f, 0.30f },
      0.35f, { 247, 245, 239, 255 }, { 255, 210, 140, 255 }, LampE::WARM },
};

/** @brief One resort's row: what it changes from its style's profile. */
struct RowS
{
    const char *m_key;       ///< stable key
    const char *m_de;        ///< German name (UTF-8)
    const char *m_en;        ///< English name
    const char *m_nation;    ///< three letters
    RegionE     m_region;    ///< style
    int         m_panorama;  ///< PanoramaE
    float       m_turn;      ///< the panorama's turn (rad)
    float       m_altitude;  ///< m
    int         m_weather;   ///< WeatherE
    float       m_size;      ///< the village's size against its style's
    float       m_density;   ///< the forest's density against its style's
};

/**
 * Appended only: records and saves use the keys, so no row is ever renamed, removed or reordered.
 * The places are made up (the nations are real, the names are not real venues).
 */
const RowS Rows[] = {
    // High Alps
    { "silberjoch", "Silberjoch", "Silverpass", "AUT", RegionE::HIGH_ALPS, P_ALPINE, 0.0f, 1850.0f, W_DAY, 1.0f, 1.0f },
    { "gletschertal", "Gletschertal", "Glacier Valley", "SUI", RegionE::HIGH_ALPS, P_ALPINE, 2.2f, 2150.0f, W_CHANGING, 0.8f, 0.8f },
    { "val_marmotte", "Val Marmotte", "Marmot Valley", "FRA", RegionE::HIGH_ALPS, P_ALPINE, 4.1f, 1950.0f, W_SUNRISE, 1.2f, 1.1f },
    // Dolomites
    { "torre_pallida", "Torre Pallida", "Pale Tower", "ITA", RegionE::DOLOMITES, P_DOLOMITES, 0.0f, 1650.0f, W_DAY, 1.0f, 1.0f },
    { "cima_rosada", "Cima Rosada", "Rose Peak", "ITA", RegionE::DOLOMITES, P_DUSK, 0.0f, 1900.0f, W_SUNSET, 0.9f, 0.9f },
    { "campo_nebbia", "Campo Nebbia", "Fog Field", "ITA", RegionE::DOLOMITES, P_DOLOMITES, 3.0f, 1500.0f, W_FOG, 1.1f, 1.2f },
    // Pre-Alps
    { "kaltenmoos", "Kaltenmoos", "Coldmoss", "GER", RegionE::PRE_ALPS, P_PREALPS, 0.0f, 820.0f, W_SNOW, 1.0f, 1.0f },
    { "almrausch", "Almrausch", "Alpenrose", "AUT", RegionE::PRE_ALPS, P_PREALPS, 2.0f, 1150.0f, W_DAY, 1.1f, 0.9f },
    { "les_sapins", "Les Sapins", "The Firs", "FRA", RegionE::PRE_ALPS, P_JURA, 0.0f, 1050.0f, W_CHANGING, 0.9f, 1.1f },
    { "zlata_dolina", "Zlata Dolina", "Golden Valley", "SLO", RegionE::PRE_ALPS, P_JURA, 3.0f, 1100.0f, W_SUNSET, 1.0f, 1.0f },
    // Valley towns
    { "eisenbach", "Eisenbach", "Ironbrook", "SUI", RegionE::VALLEY_TOWN, P_VALLEY, 0.0f, 1100.0f, W_DAY, 1.0f, 1.0f },
    { "gruenau", "Gr\xC3\xBCnau", "Greenmeadow", "GER", RegionE::VALLEY_TOWN, P_VALLEY, 3.0f, 700.0f, W_SNOW, 1.2f, 0.9f },
    // Nordic forests and lakes
    { "skogsvik", "Skogsvik", "Forest Bay", "SWE", RegionE::NORDIC_FOREST, P_NORDIC, 0.0f, 320.0f, W_SNOW, 1.0f, 1.0f },
    { "havrelund", "Havrelund", "Oat Grove", "SWE", RegionE::NORDIC_FOREST, P_NORDICLAKE, 0.0f, 180.0f, W_NIGHT, 0.9f, 1.0f },
    { "koivuranta", "Koivuranta", "Birch Shore", "FIN", RegionE::NORDIC_FOREST, P_NORDICLAKE, 3.0f, 150.0f, W_SUNRISE, 0.8f, 1.1f },
    // Fjords
    { "blaafjell", "Bl\xC3\xA5" "fjell", "Blue Fell", "NOR", RegionE::FJORD, P_FJORD, 0.0f, 60.0f, W_DAY, 1.0f, 1.0f },
    { "ytterhavn", "Ytterhavn", "Outer Harbour", "NOR", RegionE::FJORD, P_FJORD, 3.3f, 30.0f, W_SUNSET, 1.2f, 0.8f },
    // Lapland
    { "kaamosvaara", "Kaamosvaara", "Polar Night Fell", "FIN", RegionE::LAPLAND, P_LAPLAND, 0.0f, 420.0f, W_SUNRISE, 1.0f, 1.0f },
    { "vaarakero", "Vaarakero", "Fell Ridge", "SWE", RegionE::LAPLAND, P_LAPLAND, 3.0f, 520.0f, W_NIGHT, 0.9f, 1.2f },
    // Tatra
    { "skalna_hala", "Skalna Hala", "Rocky Pasture", "POL", RegionE::TATRA, P_TATRA, 0.0f, 1400.0f, W_CHANGING, 1.0f, 1.0f },
    { "skalni_sedlo", "Sk\xC3\xA1ln\xC3\xAD Sedlo", "Rocky Saddle", "CZE", RegionE::TATRA, P_TATRA, 2.5f, 1100.0f, W_DAY, 1.1f, 1.1f },
    // Carpathians
    { "bukovy_hreben", "Bukov\xC3\xBD H\xC5\x99" "eben", "Beech Ridge", "CZE", RegionE::CARPATHIANS, P_CARPATHIANS, 0.0f, 900.0f, W_SNOW, 1.0f, 1.0f },
    { "jodlowa_polana", "Jod\xC5\x82owa Polana", "Fir Glade", "POL", RegionE::CARPATHIANS, P_CARPATHIANS, 3.0f, 850.0f, W_FOG, 1.0f, 1.1f },
    // Pyrenees
    { "col_pierre_seche", "Col Pierre S\xC3\xA8" "che", "Dry Stone Pass", "FRA", RegionE::PYRENEES, P_PYRENEES, 0.0f, 1900.0f, W_DAY, 1.0f, 1.0f },
    { "estany_blau", "Estany Blau", "Blue Tarn", "FRA", RegionE::PYRENEES, P_PYRENEES, 2.8f, 1750.0f, W_SUNSET, 0.9f, 0.9f },
    // Rocky Mountains
    { "eagle_ridge", "Eagle Ridge", "Eagle Ridge", "CAN", RegionE::ROCKIES, P_ROCKIES, 0.0f, 1650.0f, W_DAY, 1.0f, 1.0f },
    { "cedar_flats", "Cedar Flats", "Cedar Flats", "USA", RegionE::ROCKIES, P_ROCKIES, 3.0f, 2400.0f, W_CHANGING, 0.9f, 0.9f },
    // Coast range
    { "tidewater_peak", "Tidewater Peak", "Tidewater Peak", "CAN", RegionE::COAST_RANGE, P_COASTRANGE, 0.0f, 800.0f, W_SNOW, 1.0f, 1.0f },
    { "hemlock_inlet", "Hemlock Inlet", "Hemlock Inlet", "USA", RegionE::COAST_RANGE, P_COASTRANGE, 3.0f, 650.0f, W_SUNRISE, 0.9f, 1.0f },
    // Japanese Alps and the Japanese hill country
    { "yukigamine", "Yukigamine", "Snow Peak Ridge", "JPN", RegionE::JAPAN_ALPS, P_JAPAN, 0.0f, 1300.0f, W_DAY, 1.0f, 1.0f },
    { "kasumidake", "Kasumidake", "Mist Peak", "JPN", RegionE::JAPAN_ALPS, P_JAPAN, 3.0f, 1000.0f, W_FOG, 1.1f, 1.0f },
    { "hoshigaoka", "Hoshigaoka", "Star Hill", "JPN", RegionE::KOREAN_HILLS, P_KOREA, 0.0f, 600.0f, W_SUNSET, 1.0f, 1.0f },
    { "fuyunomori", "Fuyunomori", "Winter Wood", "JPN", RegionE::KOREAN_HILLS, P_KOREA, 3.0f, 450.0f, W_SNOW, 1.1f, 1.0f },
    // Big-city stadiums
    { "metropol_nord", "Metropol Nord", "Metropolis North", "GER", RegionE::CITY, P_CITY, 0.0f, 40.0f, W_NIGHT, 1.0f, 1.0f },
    { "lakefront_city", "Lakefront City", "Lakefront City", "USA", RegionE::CITY, P_CITY, 2.1f, 190.0f, W_SUNSET, 1.2f, 1.0f },
    { "kitamachi_dome", "Kitamachi Dome", "North Town Dome", "JPN", RegionE::CITY, P_CITY, 4.2f, 15.0f, W_NIGHT, 1.1f, 1.0f },
    // High plateaus
    { "mesa_alta", "Mesa Alta", "High Mesa", "USA", RegionE::HIGH_PLATEAU, P_PLATEAU, 0.0f, 2600.0f, W_DAY, 1.0f, 1.0f },
    { "basin_crest", "Basin Crest", "Basin Crest", "USA", RegionE::HIGH_PLATEAU, P_TIANSHAN, 0.0f, 2450.0f, W_CHANGING, 1.0f, 1.0f },
};

/** @return the pool: the rows on their styles' profiles (made at the first call) */
std::vector<ResortS> makePool()
{
    std::vector<ResortS> pool;
    unsigned             k = 0;
    for ( const RowS &row : Rows )
    {
        const ProfileS &p = Profiles[static_cast<int>( row.m_region )];
        ResortS         r;
        r.m_key = row.m_key;
        r.m_nameDe = row.m_de;
        r.m_nameEn = row.m_en;
        r.m_nation = row.m_nation;
        r.m_region = row.m_region;
        r.m_panorama = row.m_panorama;
        r.m_panoramaTurn = row.m_turn;
        r.m_altitude = row.m_altitude;
        r.m_weather = row.m_weather;
        r.m_village = p.m_village;
        r.m_houses = std::max( 3, static_cast<int>( p.m_houses * row.m_size + 0.5f ) );
        r.m_hotels = p.m_hotels;
        r.m_lifts = p.m_lifts;
        r.m_treeDensity = clampf( p.m_density * row.m_density, 0.0f, 1.0f );
        r.m_treeLine = p.m_treeLine;
        r.m_mix = p.m_mix;
        r.m_relief = p.m_relief;
        r.m_snow = p.m_snow;
        r.m_lamp = p.m_lamp;
        r.m_lampKind = p.m_lampKind;
        // A seed from the key (stable when rows are appended).
        unsigned h = 2166136261u;
        for ( char c : r.m_key ) h = ( h ^ static_cast<unsigned char>( c ) ) * 16777619u;
        r.m_seed = h;
        // The altitude tints the snow a little: dry cold high snow is bluer-white, low wet snow greyer.
        r.m_snow = mixColor( r.m_snow, { 236, 240, 248, 255 }, clampf( 0.08f * ( 1000.0f - row.m_altitude ) / 1000.0f, 0.0f, 0.12f ) );
        pool.push_back( r );
        ++k;
    }
    return pool;
}

}   // namespace

const std::vector<ResortS> &resorts()
{
    static const std::vector<ResortS> pool = makePool();
    return pool;
}

int resortCount()
{
    return static_cast<int>( resorts().size() );
}

const ResortS &resort( int index )
{
    const int n = resortCount();
    return resorts()[static_cast<size_t>( ( ( index % n ) + n ) % n )];
}

int resortIndex( const std::string &key )
{
    const std::vector<ResortS> &pool = resorts();
    for ( size_t i = 0; i < pool.size(); ++i )
        if ( pool[i].m_key == key ) return static_cast<int>( i );
    return -1;
}

const ResortS &resortByKey( const std::string &key )
{
    return resort( std::max( resortIndex( key ), 0 ) );
}

std::vector<int> resortsOfRegion( RegionE region )
{
    std::vector<int> out;
    for ( int i = 0; i < resortCount(); ++i )
        if ( resorts()[static_cast<size_t>( i )].m_region == region ) out.push_back( i );
    return out;
}

const char *resortName( const ResortS &r )
{
    return L( r.m_nameDe.c_str(), r.m_nameEn.c_str() );
}

const char *regionName( RegionE region )
{
    const ProfileS &p = Profiles[std::clamp( static_cast<int>( region ), 0, static_cast<int>( RegionE::Regions ) - 1 )];
    return L( p.m_de, p.m_en );
}

LightS resortLight( const ResortS &r, int weather )
{
    LightS l = lightPreset( weather >= 0 ? weather % WeatherKinds : r.m_weather );
    const bool day = l.m_night < 0.5f;
    // High air is clearer and drier: thinner haze, a deeper sky.
    const float high = clampf( ( r.m_altitude - 800.0f ) / 1800.0f, 0.0f, 1.0f );
    l.m_fogDensity *= 1.0f - 0.35f * high;
    if ( high > 0.0f ) l.m_zenith = Vector3{ l.m_zenith.x * ( 1.0f - 0.18f * high ), l.m_zenith.y * ( 1.0f - 0.10f * high ), l.m_zenith.z };
    switch ( r.m_region )
    {
    case RegionE::CITY:
        // A city's haze: thicker, grey, a little warm at its lamps' height.
        l.m_fogDensity *= 1.8f;
        l.m_fogColor = Vector3{ 0.62f, 0.64f, 0.69f } * ( day ? 1.0f : 0.5f );
        if ( day ) l.m_horizon = Vector3{ 0.68f, 0.71f, 0.77f };
        l.m_aurora = 0.0f;   // no northern lights over a city's lamps
        break;
    case RegionE::LAPLAND:
        // The sun stays low: long pink light, a rosy alpenglow on the far snow.
        if ( day )
        {
            l.m_sunDir = Vector3{ -0.55f, 0.20f, 0.80f };
            l.m_sunColor = Vector3{ 1.05f, 0.80f, 0.68f };
            l.m_alpenglow = std::max( l.m_alpenglow, 0.7f );
        }
        break;
    case RegionE::FJORD:
    case RegionE::COAST_RANGE:
        // Salt air: a blue haze over the water.
        l.m_fogColor = Vector3{ l.m_fogColor.x * 0.92f, l.m_fogColor.y * 0.98f, l.m_fogColor.z * 1.04f };
        l.m_fogDensity *= 1.1f;
        break;
    case RegionE::HIGH_PLATEAU:
        // Dry, thin, very clear: a hard sun and deep shadows.
        l.m_fogDensity *= 0.7f;
        if ( day ) l.m_shadow = std::min( 1.0f, l.m_shadow * 1.1f );
        break;
    case RegionE::DOLOMITES:
        if ( day ) l.m_alpenglow = std::max( l.m_alpenglow, 0.35f );
        break;
    default: break;
    }
    return l;
}

float airDensity( float altitude )
{
    return std::exp( -std::max( altitude, 0.0f ) / 8400.0f );
}

float glideFactor( const ResortS &r )
{
    // Drag falls with the air's density and is most of what slows a skater or a sled: at 2000 m (density 0.79) a
    // lap is some 3 % quicker.
    return 1.0f + 0.14f * ( 1.0f - airDensity( r.m_altitude ) );
}

float enduranceCost( const ResortS &r )
{
    return 1.0f + 0.085f * std::max( 0.0f, r.m_altitude - 600.0f ) / 1000.0f;
}

bool checkResorts( std::string *report )
{
    std::string                bad;
    std::set<std::string>      keys;
    int                        perRegion[static_cast<int>( RegionE::Regions )] = {};
    const std::string          dir = assetsDir() + "/textures/world/";
    static const char *const   Files[Panoramas] = { "alpine",     "prealps", "dolomites", "valley", "nordic",   "city",
                                                    "fjord",      "lapland", "japan",     "rockies", "nordiclake", "plateau",
                                                    "dusk",       "tatra",   "carpathians", "pyrenees", "korea", "tianshan",
                                                    "jura",       "coastrange" };
    for ( const ResortS &r : resorts() )
    {
        if ( r.m_key.empty() || !keys.insert( r.m_key ).second ) bad += "key empty or twice: " + r.m_key + "\n";
        if ( nation( r.m_nation ).m_code != r.m_nation ) bad += r.m_key + ": unknown nation " + r.m_nation + "\n";
        const int region = static_cast<int>( r.m_region ), village = static_cast<int>( r.m_village );
        if ( region < 0 || region >= static_cast<int>( RegionE::Regions ) ) bad += r.m_key + ": bad region\n";
        else
            ++perRegion[region];
        if ( village < 0 || village >= static_cast<int>( VillageE::Villages ) ) bad += r.m_key + ": bad village\n";
        if ( r.m_panorama < 0 || r.m_panorama >= Panoramas ) bad += r.m_key + ": bad panorama\n";
        else if ( !FileExists( ( dir + "pano_" + Files[r.m_panorama] + ".png" ).c_str() ) )
            bad += r.m_key + ": panorama file pano_" + Files[r.m_panorama] + ".png is missing\n";
        if ( r.m_nameDe.empty() || r.m_nameEn.empty() ) bad += r.m_key + ": no name\n";
        if ( r.m_altitude < -10.0f || r.m_altitude > 3500.0f ) bad += r.m_key + ": altitude out of range\n";
        if ( r.m_weather < 0 || r.m_weather >= WeatherKinds ) bad += r.m_key + ": bad weather\n";
    }
    for ( int g = 0; g < static_cast<int>( RegionE::Regions ); ++g )
        if ( perRegion[g] < 2 ) bad += std::string( "fewer than two resorts of the style " ) + Profiles[g].m_en + "\n";
    // Every panorama is used by somebody.
    for ( int p = 0; p < Panoramas; ++p )
    {
        bool used = false;
        for ( const ResortS &r : resorts() ) used = used || r.m_panorama == p;
        if ( !used ) bad += std::string( "panorama " ) + Files[p] + " is used by no resort\n";
    }
    if ( report ) *report = bad;
    return bad.empty();
}

}   // namespace coldgold
