/**
 * @file AerialSite.cpp
 * @brief The aerials venues: fourteen hills in resorts of the pool, each with its own inrun, landing slope and length,
 *        kicker size, light, stands and floodlights. The first three are the original ones (their names are the records'
 *        keys, so the table only grows at its end).
 * @author Rene Weller
 */
#include "Aerials.h"

#include "Lang.h"
#include "Renderer.h"

namespace coldgold
{

const char *AerialSiteS::note() const
{
    return L( m_noteDe, m_noteEn );
}

const std::vector<AerialSiteS> &aerialSites()
{
    // name, resort, light, seed, inrun slope, landing slope, landing length, kicker height factor, lip angle added,
    // floodlight masts, rows of stands. The standard hill (24, 37, 28, 1, 0) is the original three's.
    static const std::vector<AerialSiteS> v = {
        { "Lichterberg", "almrausch", W_NIGHT, 7, 24.0f, 37.0f, 28.0f, 1.00f, 0.0f, true, 9,
          "Nachtspringen unter Flutlicht \xC2\xB7 37\xC2\xB0 Landehang", "night jumping under floodlights \xC2\xB7 37\xC2\xB0 landing hill" },
        { "Sonnwendhang", "cima_rosada", W_SUNSET, 21, 24.0f, 37.0f, 28.0f, 1.00f, 0.0f, true, 9,
          "Abendsonne \xC2\xB7 37\xC2\xB0 Landehang", "evening sun \xC2\xB7 37\xC2\xB0 landing hill" },
        { "Kristallkogel", "silberjoch", W_DAY, 33, 24.0f, 37.0f, 28.0f, 1.00f, 0.0f, true, 9,
          "Pulverschnee und blauer Himmel", "powder snow and a blue sky" },
        { "Parkterrasse", "lakefront_city", W_DAY, 55, 23.0f, 35.0f, 26.0f, 0.94f, 0.0f, false, 6,
          "Schanze im Stadtpark, Hochh\xC3\xA4user hinter den B\xC3\xA4umen", "a hill in the city park, high-rises behind the trees" },
        { "Flutlichtwiese", "havrelund", W_NIGHT, 59, 25.0f, 38.0f, 30.0f, 1.05f, 1.0f, true, 9,
          "Nachtspringen am schwedischen Waldrand, Flutlicht \xC3\xBC" "ber dem Eis", "night jumping at a Swedish forest edge, floodlights over the ice" },
        { "Fjordkante", "ytterhavn", W_DAY, 63, 24.0f, 36.0f, 32.0f, 1.02f, 0.0f, false, 5,
          "langer Landehang \xC3\xBC" "ber dem Fjord, Boote im Hafen", "a long landing hill above the fjord, boats in the harbour" },
        { "Eisgrat", "gletschertal", W_CHANGING, 67, 26.0f, 39.0f, 26.0f, 1.08f, 1.5f, false, 4,
          "hochalpin auf 2150 m, steiler Hang, d\xC3\xBC" "nne Luft", "high alpine at 2150 m, a steep hill, thin air" },
        { "Nordlichthang", "kaamosvaara", W_SUNRISE, 71, 23.0f, 36.0f, 30.0f, 0.96f, -1.0f, false, 3,
          "Morgenrot \xC3\xBC" "ber den Fjells, kleine Trib\xC3\xBC" "ne", "red dawn over the fells, a small stand" },
        { "Tempelhang", "hoshigaoka", W_NIGHT, 75, 24.0f, 37.0f, 28.0f, 1.00f, 0.0f, true, 8,
          "Nachtspringen zwischen Tempeld\xC3\xA4" "chern", "night jumping between temple roofs" },
        { "Adlerhorst", "eagle_ridge", W_DAY, 79, 25.0f, 38.0f, 32.0f, 1.10f, 1.5f, false, 6,
          "gro\xC3\x9F" "e Kicker in den Rockies, Blockh\xC3\xA4user am Hang", "big kickers in the Rockies, log lodges on the slope" },
        { "Kupferkessel", "cedar_flats", W_CHANGING, 83, 24.0f, 36.0f, 30.0f, 1.00f, 0.0f, false, 5,
          "Wolkenschatten \xC3\xBC" "ber dem Kessel auf 2400 m", "cloud shadows over the bowl at 2400 m" },
        { "Tannengrund", "les_sapins", W_FOG, 87, 23.0f, 34.0f, 34.0f, 0.92f, -1.5f, false, 4,
          "Nebel zwischen den Tannen, sanfter Landehang", "fog between the firs, a gentle landing hill" },
        { "Mesahang", "mesa_alta", W_DAY, 91, 25.0f, 37.0f, 28.0f, 1.04f, 1.0f, false, 3,
          "d\xC3\xBC" "nne Luft, Tafelberge am Horizont", "thin air, mesas on the horizon" },
        { "Talwiese", "gruenau", W_SNOW, 95, 24.0f, 35.0f, 28.0f, 0.98f, 0.0f, false, 7,
          "Schneetreiben \xC3\xBC" "ber dem Talst\xC3\xA4" "dtchen", "driving snow over the valley town" },
    };
    return v;
}

}   // namespace coldgold
