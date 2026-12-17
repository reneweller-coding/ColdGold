/**
 * @file BiathlonVenues.cpp
 * @brief The biathlon venues: the three old stadiums with their classic forests, then twelve in resorts of the pool
 *        (Resort.h), each with an outline of its own for the loop, its climbs, its lap, its light; and the mixed relay
 *        on three of the loops. Their names are the keys of the records: appended only, never renamed or reordered.
 * @author Rene Weller
 */
#include "Biathlon.h"

#include "AlpineVenue.h"
#include "Lang.h"

#include <algorithm>
#include <deque>

namespace coldgold
{

namespace
{

/** @brief One of the twelve new venues, before its texts are made. */
struct NewVenueS
{
    const char *m_name;     ///< its name (the record's key)
    const char *m_resort;   ///< the pool's resort
    int         m_light;    ///< the weather's number (WeatherE)
    unsigned    m_seed;     ///< the loop's seed (found so that the loop can be skied: see BiathlonCheck.cpp)
    float       m_hills;    ///< how high the climbs go (m)
    float       m_lap;      ///< the lap (m)
    int         m_shape;    ///< the outline
    float       m_wobble;   ///< the outline's shaking (m)
};

/** @return the new venues */
const NewVenueS *newVenues( int &count )
{
    static const NewVenueS v[] = {
        { "Polarmorgen", "kaamosvaara", W_SUNRISE, 45u, 8.0f, 715.0f, 1, 18.0f },
        { "Sternenhain", "havrelund", W_NIGHT, 53u, 14.0f, 740.0f, 4, 6.0f },
        { "Gipfelrunde", "silberjoch", W_DAY, 70u, 17.0f, 790.0f, 2, 14.0f },
        { "Nebelwiese", "campo_nebbia", W_FOG, 73u, 12.5f, 735.0f, 3, 20.0f },
        { "Fjordkante", "ytterhavn", W_SUNSET, 83u, 10.0f, 705.0f, 5, 12.0f },
        { "Granitpass", "skalna_hala", W_CHANGING, 98u, 15.5f, 765.0f, 2, 22.0f },
        { "Zederh\xC3\xB6" "he", "cedar_flats", W_DAY, 101u, 13.0f, 780.0f, 0, 24.0f },
        { "Schneeglocke", "yukigamine", W_SNOW, 113u, 12.0f, 750.0f, 5, 16.0f },
        { "Stadtschleife", "metropol_nord", W_NIGHT, 127u, 6.5f, 720.0f, 1, 10.0f },
        { "Hochmesa", "mesa_alta", W_DAY, 133u, 9.0f, 800.0f, 1, 26.0f },
        { "Buchenkamm", "bukovy_hreben", W_SUNSET, 149u, 14.0f, 760.0f, 3, 20.0f },
        { "Regenwaldrunde", "hemlock_inlet", W_SUNRISE, 157u, 11.5f, 740.0f, 4, 6.0f },
    };
    count = static_cast<int>( sizeof( v ) / sizeof( v[0] ) );
    return v;
}

/**
 * @param[in] light  a WeatherE
 * @param[in] english  the language
 * @return the light as a phrase
 */
const char *lightWord( int light, bool english )
{
    switch ( light )
    {
    case W_SUNSET: return english ? "evening light" : "Abendlicht";
    case W_NIGHT: return english ? "floodlights" : "unter Flutlicht";
    case W_SNOW: return english ? "driving snow" : "im Schneetreiben";
    case W_FOG: return english ? "in the fog" : "im Nebel";
    case W_CHANGING: return english ? "sun and clouds" : "wechselhaft";
    case W_SUNRISE: return english ? "sunrise" : "Morgenrot";
    default: return english ? "winter sun" : "Wintersonne";
    }
}

/**
 * @param[in] hills    the climbs' height (m)
 * @param[in] english  the language
 * @return the land as a phrase
 */
const char *landWord( float hills, bool english )
{
    if ( hills < 8.0f ) return english ? "almost flat" : "fast eben";
    if ( hills < 12.0f ) return english ? "gentle rolls" : "sanfte Wellen";
    if ( hills < 15.0f ) return english ? "long climbs" : "lange Anstiege";
    return english ? "steep and hard" : "steil und hart";
}

/** @return the places: the venues, then the relays */
const std::vector<BiathlonVenueS> &places()
{
    static std::deque<std::string>   texts;   // the lines live as long as the program (BiathlonVenueS keeps pointers)
    static std::vector<BiathlonVenueS> all = [&]
    {
        std::vector<BiathlonVenueS> out = biathlonVenues();
        const int base = static_cast<int>( out.size() );
        // The relay on three loops: the old moor, the night in the city, the thin air of the cedars.
        struct RelayS
        {
            int         m_venue;
            const char *m_name;
        };
        static const RelayS relays[] = { { 0, "Mixed-Staffel Hochmoor" }, { 11, "Mixed-Staffel Stadtschleife" }, { 9, "Mixed-Staffel Zederh\xC3\xB6" "he" } };
        for ( const RelayS &r : relays )
        {
            BiathlonVenueS v = out[std::min( r.m_venue, base - 1 )];
            v.m_name = r.m_name;
            texts.push_back( std::string( "Mixed-Staffel \xC2\xB7 4 Etappen \xC2\xB7 2 \xC3\x97 " ) + std::to_string( static_cast<int>( v.m_lapLen ) ) +
                             " m mit Reserve-Patronen \xC2\xB7 Wechselzone" );
            v.m_note = texts.back().c_str();
            texts.push_back( std::string( "Mixed relay \xC2\xB7 4 legs \xC2\xB7 2 \xC3\x97 " ) + std::to_string( static_cast<int>( v.m_lapLen ) ) +
                             " m with spare rounds \xC2\xB7 tag zone" );
            v.m_noteEn = texts.back().c_str();
            v.m_relay = true;
            v.m_base = r.m_venue;
            out.push_back( v );
        }
        return out;
    }();
    return all;
}

}   // namespace

std::vector<Vector2> biathlonOutline( int shape )
{
    // The loop's control points beside the stadium straight (x along it through the line, z away from the stands); the
    // loop is scaled to the venue's lap length. Eight outlines of different character; the classic one is the first.
    switch ( shape )
    {
    case 1: return { { 170, -20 }, { 240, -70 }, { 250, -130 }, { 140, -150 }, { 20, -120 }, { -90, -140 }, { -210, -120 }, { -200, -40 } };   // wide and shallow
    case 2: return { { 150, -40 }, { 190, -150 }, { 140, -290 }, { 20, -330 }, { -100, -290 }, { -150, -200 }, { -130, -100 }, { -120, -20 } };   // deep
    case 3: return { { 170, -30 }, { 220, -110 }, { 150, -190 }, { 40, -150 }, { -40, -230 }, { -140, -240 }, { -200, -130 }, { -150, -20 } };   // a notch
    case 4: return { { 160, -40 }, { 225, -110 }, { 200, -200 }, { 110, -250 }, { 0, -215 }, { -70, -250 }, { -170, -200 }, { -200, -110 }, { -150, -30 } };   // two humps
    case 5: return { { 140, -40 }, { 175, -110 }, { 120, -185 }, { 20, -200 }, { -100, -185 }, { -160, -120 }, { -150, -40 } };   // compact
    default: return { { 165, -30 }, { 215, -115 }, { 185, -210 }, { 85, -250 }, { -50, -225 }, { -150, -165 }, { -190, -80 }, { -145, -15 } };
    }
}

const std::vector<BiathlonVenueS> &biathlonVenues()
{
    static std::deque<std::string>   texts;
    static const std::vector<BiathlonVenueS> venues = [&]
    {
        std::vector<BiathlonVenueS> out = {
            { "Hochmoor", "3 \xC3\x97 750 m \xC2\xB7 sanfte Wellen \xC2\xB7 Wintersonne", "3 \xC3\x97 750 m \xC2\xB7 gentle rolls \xC2\xB7 winter sun", 0, 11,
              12.5f },
            { "Fichtental", "3 \xC3\x97 750 m \xC2\xB7 lange Anstiege \xC2\xB7 unter Flutlicht", "3 \xC3\x97 750 m \xC2\xB7 long climbs \xC2\xB7 floodlights", 2, 23,
              14.0f },
            { "Gamsalm", "3 \xC3\x97 750 m \xC2\xB7 steil und kurvig \xC2\xB7 im Schneetreiben", "3 \xC3\x97 750 m \xC2\xB7 steep and twisting \xC2\xB7 driving snow",
              3, 37, 13.5f },
        };
        int               n = 0;
        const NewVenueS  *nv = newVenues( n );
        for ( int i = 0; i < n; ++i )
        {
            const NewVenueS &s = nv[i];
            const ResortS   &r = resortByKey( s.m_resort );
            const std::string lap = std::to_string( static_cast<int>( s.m_lap ) );
            texts.push_back( "3 \xC3\x97 " + lap + " m \xC2\xB7 " + landWord( s.m_hills, false ) + " \xC2\xB7 " + lightWord( s.m_light, false ) + " \xC2\xB7 " +
                             r.m_nameDe );
            const char *de = texts.back().c_str();
            texts.push_back( "3 \xC3\x97 " + lap + " m \xC2\xB7 " + landWord( s.m_hills, true ) + " \xC2\xB7 " + lightWord( s.m_light, true ) + " \xC2\xB7 " +
                             r.m_nameEn );
            BiathlonVenueS v{ s.m_name, de, texts.back().c_str(), s.m_light, s.m_seed, s.m_hills };
            v.m_resort = s.m_resort;
            v.m_lapLen = s.m_lap;
            v.m_shape = s.m_shape;
            v.m_wobble = s.m_wobble;
            out.push_back( v );
        }
        return out;
    }();
    return venues;
}

int biathlonPlaceCount()
{
    return static_cast<int>( places().size() );
}

const BiathlonVenueS &biathlonPlace( int i )
{
    return places()[static_cast<size_t>( std::clamp( i, 0, biathlonPlaceCount() - 1 ) )];
}

std::string biathlonPlaceResort( int i )
{
    const BiathlonVenueS &v = biathlonPlace( i );
    const ResortS        *r = alpineResort( v.m_resort );
    return r ? resortColumn( *r ) : std::string( "\xE2\x80\x93" );
}

}   // namespace coldgold
