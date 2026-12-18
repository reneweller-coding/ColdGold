/**
 * @file JumpVenue.cpp
 * @brief The hills' resorts and the Nordic combined's venues (see JumpVenue.h).
 * @author Rene Weller
 */
#include "JumpVenue.h"

#include "Lang.h"

#include <algorithm>
#include <vector>

namespace coldgold
{

namespace
{

/** @brief The lines on a loop (German, English), kept for the lifetime of the program (BiathlonVenueS holds pointers). */
struct LoopTextS
{
    std::string m_de;   ///< German
    std::string m_en;   ///< English
};

}   // namespace

const ResortS *hillResort( const HillSpecS &spec )
{
    if ( spec.m_resort.empty() ) return nullptr;
    const int i = resortIndex( spec.m_resort );
    return i < 0 ? nullptr : &resort( i );
}

std::string hillResortColumn( int index )
{
    const std::vector<HillSpecS> &hills = hillSpecs();
    const ResortS                *r = hillResort( hills[std::clamp( index, 0, static_cast<int>( hills.size() ) - 1 )] );
    return r ? std::string( resortName( *r ) ) + ", " + r->m_nation : std::string( "\xE2\x80\x93" );
}

LightS hillLight( const HillSpecS &spec, int weather )
{
    const int kind = weather >= 0 ? weather : static_cast<int>( spec.m_light );
    const ResortS *r = hillResort( spec );
    return r ? resortLight( *r, kind ) : lightPreset( kind );
}

int nordicVenueCount()
{
    return static_cast<int>( hillSpecs().size() );
}

BiathlonVenueS nordicVenue( int hill )
{
    const std::vector<HillSpecS> &hills = hillSpecs();
    const int                     i = std::clamp( hill, 0, static_cast<int>( hills.size() ) - 1 );
    const HillSpecS              &spec = hills[i];
    const ResortS                *r = hillResort( spec );
    // The texts live as long as the program: one set per hill.
    static std::vector<LoopTextS> texts;
    if ( texts.size() < hills.size() ) texts.resize( hills.size() );
    LoopTextS &t = texts[i];
    // The loop's climb follows the land: flat in a city or on a lake shore, steep in the Tatra.
    const float relief = spec.m_relief >= 0.0f ? spec.m_relief : r ? r->m_relief : 0.6f;
    const float climb = 5.0f + 12.0f * relief + 0.15f * static_cast<float>( spec.m_seed % 7u );
    t.m_de = std::string( "3 \xC3\x97 750 m \xC2\xB7 " ) + ( climb > 13.5f ? "lange Anstiege" : climb > 9.0f ? "sanfte H\xC3\xBCgel" : "fast eben" ) +
             " \xC2\xB7 " + ( r ? std::string( resortName( *r ) ) : spec.m_name );
    t.m_en = std::string( "3 \xC3\x97 750 m \xC2\xB7 " ) + ( climb > 13.5f ? "long climbs" : climb > 9.0f ? "gentle rolls" : "almost flat" ) +
             " \xC2\xB7 " + ( r ? std::string( resortName( *r ) ) : spec.m_name );
    BiathlonVenueS v{ spec.m_name.c_str(), t.m_de.c_str(), t.m_en.c_str(), static_cast<int>( spec.m_light ), spec.m_seed * 5u + 3u, climb };
    v.m_resort = spec.m_resort.empty() ? nullptr : spec.m_resort.c_str();
    // The loop's shape comes from its seed; the first seed (from the hill's own) whose loop can be skied - no tight bend,
    // no wall, the snow under the track, clear of the stadium's banners - is the loop (found once, the same every time).
    static std::vector<unsigned> seeds;
    if ( seeds.size() < hills.size() ) seeds.resize( hills.size(), 0u );
    if ( seeds[i] == 0u )
    {
        unsigned seed = v.m_seed;
        for ( int tries = 0; tries < 24; ++tries, seed += 1013u )
        {
            v.m_seed = seed;
            const BiathlonRunS run = Biathlon::simulate( 0, true, true, &v );
            if ( run.m_snowAbove <= 0.0f && run.m_minRadius >= 12.5f && run.m_crossing >= 1.5f && run.m_maxGrade <= 0.2f ) break;
        }
        seeds[i] = v.m_seed;
    }
    v.m_seed = seeds[i];
    return v;
}

float nordicBest( const SettingsS &s, int hill )
{
    constexpr int                 OldHills = 8;   // the hills before every hill had its loop (their names never change)
    const std::vector<HillSpecS> &hills = hillSpecs();
    const int                     i = std::clamp( hill, 0, static_cast<int>( hills.size() ) - 1 );
    float                         best = s.best( "nordic", hills[i].m_name ).m_time;
    if ( i >= OldHills ) return best;
    const std::string kind = "nordic:";
    for ( auto it = s.m_records.lower_bound( kind ); it != s.m_records.end() && it->first.compare( 0, kind.size(), kind ) == 0; ++it )
    {
        const std::string name = it->first.substr( kind.size() );
        const bool        onHill = std::any_of( hills.begin(), hills.end(), [&]( const HillSpecS &h ) { return h.m_name == name; } );
        if ( onHill || it->second.m_time <= 0.0f ) continue;
        if ( best <= 0.0f || it->second.m_time < best ) best = it->second.m_time;
    }
    return best;
}

}   // namespace coldgold
