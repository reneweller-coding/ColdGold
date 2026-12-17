/**
 * @file SkateSites.cpp
 * @brief The venues' tables: names, resorts, halls, light, crowds, ice.
 * @author Rene Weller
 */
#include "SkateSites.h"

#include "AlpineVenue.h"
#include "Lang.h"

#include <algorithm>

namespace coldgold
{

namespace
{

constexpr HallKindE STEEL = HallKindE::MODERN_STEEL, WOOD = HallKindE::OLD_WOOD, CLUB = HallKindE::CLUB, OPEN = HallKindE::OPEN_AIR;

}   // namespace

const std::vector<SkateSiteS> &longSites()
{
    // Never rename or reorder: records and saved places refer to the numbers. The first is the classic valley oval.
    static const std::vector<SkateSiteS> sites = {
        { "talring", "Talring Eisenbach", "Valley Oval Ironbrook", "eisenbach", OPEN, W_DAY, 0.7f, 1.0f, true },
        { "nordkreuz", "Nordkreuz-Arena", "Northcross Arena", "metropol_nord", STEEL, W_DAY, 0.95f, 1.012f, false },
        { "holzhalle_skogsvik", "Holzhalle Skogsvik", "Skogsvik Timber Hall", "skogsvik", WOOD, W_DAY, 0.78f, 0.995f, false },
        { "club_kaltenmoos", "Eisclub Kaltenmoos", "Coldmoss Ice Club", "kaltenmoos", CLUB, W_DAY, 0.45f, 0.985f, false },
        { "seeoval_havrelund", "Seeoval Havrelund", "Lake Oval Oat Grove", "havrelund", OPEN, W_NIGHT, 0.5f, 0.965f, false },
        { "hoehenoval_mesa", "H\xC3\xB6" "henoval Mesa Alta", "Altitude Oval High Mesa", "mesa_alta", OPEN, W_DAY, 0.4f, 1.0f, false },
        { "flutlicht_lakefront", "Flutlichtoval Lakefront", "Floodlit Oval Lakefront", "lakefront_city", OPEN, W_NIGHT, 0.75f, 0.985f, false },
        { "kuppel_kitamachi", "Kuppelhalle Kitamachi", "Kitamachi Dome", "kitamachi_dome", STEEL, W_DAY, 0.98f, 1.016f, false },
        { "dolina_halle", "Eishalle Zlata Dolina", "Golden Valley Ice Hall", "zlata_dolina", WOOD, W_DAY, 0.62f, 0.99f, false },
        { "fjordoval_blaafjell", "Fjordoval Bl\xC3\xA5" "fjell", "Fjord Oval Blue Fell", "blaafjell", OPEN, W_DAY, 0.5f, 0.975f, false },
        { "gletscheroval", "Gletscheroval Gletschertal", "Glacier Oval Glacier Valley", "gletschertal", OPEN, W_CHANGING, 0.45f, 0.98f, false },
        { "halle_hoshigaoka", "Halle Hoshigaoka", "Star Hill Hall", "hoshigaoka", STEEL, W_DAY, 0.82f, 1.004f, false },
        { "tidewater_halle", "Vereinshalle Tidewater", "Tidewater Club Hall", "tidewater_peak", CLUB, W_DAY, 0.38f, 0.99f, false },
    };
    return sites;
}

const std::vector<SkateSiteS> &shortSites()
{
    static const std::vector<SkateSiteS> sites = {
        { "nachtring", "Nachtring Eisenbach", "Night Rink Ironbrook", "eisenbach", OPEN, W_NIGHT, 0.85f, 1.0f, true },
        { "kristallarena", "Kristallarena Lakefront", "Crystal Arena Lakefront", "lakefront_city", STEEL, W_DAY, 0.96f, 1.01f, false },
        { "holzhalle_jodlowa", "Holzhalle Jod\xC5\x82owa", "Fir Glade Timber Hall", "jodlowa_polana", WOOD, W_DAY, 0.74f, 0.995f, false },
        { "club_les_sapins", "Patinoire Les Sapins", "The Firs Club Rink", "les_sapins", CLUB, W_DAY, 0.42f, 0.985f, false },
        { "seerink_koivuranta", "Seerink Koivuranta", "Lake Rink Birch Shore", "koivuranta", OPEN, W_SUNRISE, 0.45f, 0.965f, false },
        { "dorfrink_almrausch", "Dorfrink Almrausch", "Village Rink Alpenrose", "almrausch", OPEN, W_DAY, 0.55f, 0.975f, false },
        { "nachtrink_vaarakero", "Nachtrink Vaarakero", "Night Rink Fell Ridge", "vaarakero", OPEN, W_NIGHT, 0.5f, 0.97f, false },
        { "dome_fuyunomori", "Kuppelhalle Fuyunomori", "Winter Wood Dome", "fuyunomori", STEEL, W_DAY, 0.94f, 1.014f, false },
        { "halle_skalni", "Eishalle Sk\xC3\xA1ln\xC3\xAD Sedlo", "Rocky Saddle Hall", "skalni_sedlo", WOOD, W_DAY, 0.66f, 0.99f, false },
        { "hochrink_cedar", "Hochrink Cedar Flats", "High Rink Cedar Flats", "cedar_flats", OPEN, W_CHANGING, 0.4f, 1.0f, false },
        { "club_eagle_ridge", "Eisclub Eagle Ridge", "Eagle Ridge Ice Club", "eagle_ridge", CLUB, W_DAY, 0.36f, 0.99f, false },
        { "arena_yukigamine", "Arena Yukigamine", "Snow Peak Arena", "yukigamine", STEEL, W_DAY, 0.88f, 1.006f, false },
        { "stadtrink_gruenau", "Stadtrink Gr\xC3\xBC" "nau", "Greenmeadow Town Rink", "gruenau", OPEN, W_SNOW, 0.6f, 0.975f, false },
    };
    return sites;
}

const ResortS &siteResort( const SkateSiteS &s )
{
    return resortByKey( s.m_resort );
}

float siteIcePace( const SkateSiteS &s )
{
    return s.m_pace * glideFactor( siteResort( s ) );
}

std::string siteName( const SkateSiteS &s )
{
    return L( s.m_nameDe, s.m_nameEn );
}

std::string siteResortColumn( const SkateSiteS &s )
{
    return resortColumn( siteResort( s ) );
}

int siteQuality( int graphics )
{
    return std::clamp( graphics, 0, 2 );
}

}   // namespace coldgold
