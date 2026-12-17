/**
 * @file Resort.h
 * @brief The pool of winter resorts every sport's venues are placed in: thirty-eight original places in fourteen of
 *        the game's nations, each with a name, a region style (its mountains, its trees, its village), a painted
 *        panorama, an altitude (thin air: faster on the ice, harder for the lungs), a typical weather and light, the
 *        colour of its snow and of its lamps at night.
 *
 * A venue picks a resort by its key (never renamed, only appended) and asks it for the look: Renderer::setPanorama(
 * resort.m_panorama, ... ), resortLight() for the light, ResortDressing (ResortDress.h) for its village, lifts, trees
 * and lamps. The places are made up; the nations are real, the names are not real venues.
 *
 * @author Rene Weller
 */
#pragma once

#include "Props.h"
#include "Renderer.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The landscape styles of the resorts (several resorts each). */
enum class RegionE : int
{
    HIGH_ALPS = 0,      ///< glaciated granite peaks over dark forests, chalet villages
    DOLOMITES = 1,      ///< pale limestone spires, stone and wood villages, sparse forest
    PRE_ALPS = 2,       ///< soft forested foothills, farms and broad-roofed chalets
    VALLEY_TOWN = 3,    ///< a broad Alpine valley with a town, a church and a river
    NORDIC_FOREST = 4,  ///< endless spruce forests, red and ochre wooden houses, frozen lakes, low hills
    FJORD = 5,          ///< the coast: steep snowy mountains out of dark water, red boat houses
    LAPLAND = 6,        ///< treeless round fells, snow-laden ghost spruces, long blue hours
    TATRA = 7,          ///< a compact range of sharp granite, dwarf pine, steep shingle huts
    CARPATHIANS = 8,    ///< long wide wooded ridges, bare beech woods under rime, wooden churches
    PYRENEES = 9,       ///< dry rugged ridges, stone villages, little forest
    ROCKIES = 10,       ///< broad pyramids of layered rock, pine forests, log lodges
    COAST_RANGE = 11,   ///< maritime glaciated peaks over dense rain forest, snowfall most days
    JAPAN_ALPS = 12,    ///< steep cedar forests white with snow, mist, tiered tile roofs, a pagoda
    KOREAN_HILLS = 13,  ///< layered rounded granite hills, bare woods, hotels with tiled roofs
    CITY = 14,          ///< a big city's stadium district: towers, a television tower, sodium lamps
    HIGH_PLATEAU = 15,  ///< a dry high plateau or basin: mesas, steppe, sparse juniper, ranch lodges, thin air
    Regions = 16        ///< how many
};

/** @brief How a resort's buildings look (ResortDress.cpp builds them). */
enum class VillageE : int
{
    CHALETS = 0,       ///< Alpine chalets: stone and plaster below, dark timber above, wide snowy roofs, balconies
    NORDIC_WOOD = 1,   ///< planked houses in red ochre, yellow and white with white trim, steep dark roofs
    STONE = 2,         ///< grey stone houses with slate roofs, a bell tower
    HIGHLAND = 3,      ///< steep shingle roofs on dark timber, porches, a wooden church
    LOG_LODGE = 4,     ///< log cabins and big lodges with green roofs and stone chimneys, silos
    MODERN = 5,        ///< concrete and glass boxes, flat snowy roofs, long hotel slabs
    CITY = 6,          ///< towers with lit window bands, blocks, a television tower
    PAGODA = 7,        ///< whitewashed halls with tiered tiled roofs and up-swept eaves, a pagoda
    Villages = 8       ///< how many
};

/** @brief The colour of the night's lamps in the village and on the masts. */
enum class LampE : int
{
    WARM = 0,     ///< warm white (windows and street lamps alike)
    COLD = 1,     ///< cold white street lamps, warm windows
    SODIUM = 2,   ///< orange street lamps (a city's)
    Lamps = 3     ///< how many
};

/** @brief One resort. */
struct ResortS
{
    std::string m_key;        ///< stable key (records and saves use it; never changed, the pool only grows)
    std::string m_nameDe;     ///< name in German (UTF-8)
    std::string m_nameEn;     ///< name in English (differs only where a name translates)
    std::string m_nation;     ///< three letters, one of Nations.cpp's
    RegionE     m_region = RegionE::HIGH_ALPS;   ///< the landscape style
    int         m_panorama = P_ALPINE;           ///< its painted mountains (PanoramaE)
    float       m_panoramaTurn = 0.0f;           ///< turned about the vertical (rad): which part stands where
    float       m_altitude = 1000.0f;            ///< the venue's height above the sea (m)
    int         m_weather = W_DAY;               ///< its typical weather and light (WeatherE) when the venue has no own
    VillageE    m_village = VillageE::CHALETS;   ///< its buildings
    int         m_houses = 14;                   ///< houses in its villages (hotels not counted)
    int         m_hotels = 2;                    ///< hotels and lodges
    int         m_lifts = 1;                     ///< lift lines up the slopes (a gondola or a chair lift each)
    float       m_treeDensity = 0.6f;            ///< 0 none .. 1 dense forest
    float       m_treeLine = 300.0f;             ///< how far above the venue's floor trees grow (m)
    TreeMixS    m_mix;                           ///< the shares of the tree kinds
    float       m_relief = 0.8f;                 ///< how steeply the land rises round the venue: 0 flat .. 1 steep
    Color       m_snow = { 244, 247, 253, 255 };      ///< the colour of its snow
    Color       m_lamp = { 255, 214, 150, 255 };      ///< the colour of its lamps at night
    LampE       m_lampKind = LampE::WARM;             ///< the kind of its street lamps
    unsigned    m_seed = 1u;                     ///< its own randomness (the dressing's layout)
};

/** @return how many resorts there are */
int resortCount();

/**
 * @param[in] index  a resort's number (wrapped, so any number gives a resort)
 * @return the resort
 */
const ResortS &resort( int index );

/** @return all of them, in the order of their numbers (new ones are only appended) */
const std::vector<ResortS> &resorts();

/**
 * @param[in] key  a resort's key
 * @return its number, -1 for an unknown key
 */
int resortIndex( const std::string &key );

/**
 * @param[in] key  a resort's key
 * @return the resort, or the first for an unknown key
 */
const ResortS &resortByKey( const std::string &key );

/**
 * @param[in] region  a landscape style
 * @return the numbers of the resorts of that style
 */
std::vector<int> resortsOfRegion( RegionE region );

/**
 * @param[in] r  a resort
 * @return its name in the language of the game
 */
const char *resortName( const ResortS &r );

/**
 * @param[in] region  a landscape style
 * @return its name in the language of the game
 */
const char *regionName( RegionE region );

/**
 * @param[in] r        a resort
 * @param[in] weather  a WeatherE (below 0: the resort's own)
 * @return the light of the weather at this place: the preset with the resort's haze, sun and tint (a city's grey
 *         haze, Lapland's low pink sun, a plateau's thin clear air, a fjord's blue)
 */
LightS resortLight( const ResortS &r, int weather = -1 );

/**
 * @param[in] altitude  metres above the sea
 * @return the air's density against the sea level's (1 at the sea, 0.78 at 2000 m): less drag for skaters and sleds,
 *         a longer glide, thinner for the lungs
 */
float airDensity( float altitude );

/**
 * @param[in] r  a resort
 * @return how much faster than at the sea a body glides on ice or snow here (1 at the sea, about 1.03 at 2000 m: the
 *         drag falls with the air's density)
 */
float glideFactor( const ResortS &r );

/**
 * @param[in] r  a resort
 * @return how much more an endurance effort costs here (1 at the sea level, 1.18 at 2400 m): stamina drains by it
 */
float enduranceCost( const ResortS &r );

/**
 * @brief Checks the pool: unique keys, a nation Nations.cpp knows, a valid style and village, a panorama that exists as
 *        a file and every style with at least two resorts.
 * @param[out] report  what is wrong, one line each (may be null)
 * @return no fault
 */
bool checkResorts( std::string *report );

}   // namespace coldgold
