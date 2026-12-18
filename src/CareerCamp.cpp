/**
 * @file CareerCamp.cpp
 * @brief The career's material and training camps: the snow of a race (its weather and the day make a temperature, the
 *        temperature the wax that suits it), the wax the athlete picks against it and what it does to the glide, and the
 *        training camp between two seasons (three drills of the athlete's sports with a goal, each raising a skill a
 *        little). Data and rules only, no window: the screens are in GameCareer.cpp.
 * @author Rene Weller
 */
#include "Career.h"

#include "Biathlon.h"
#include "BigAir.h"
#include "Downhill.h"
#include "Game.h"
#include "Halfpipe.h"
#include "Hill.h"
#include "Lang.h"
#include "Moguls.h"
#include "Aerials.h"
#include "Renderer.h"
#include "SkiCrossCourse.h"
#include "SkimoCourse.h"
#include "SlalomSlope.h"
#include "XcSprint.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

namespace
{

/** @return a number that mixes a few small ones (the day's part of the snow's temperature, the camp's name) */
unsigned mixed( unsigned a, unsigned b, unsigned c )
{
    unsigned h = a * 2654435761u ^ ( b * 40503u + 0x9E3779B9u ) ^ ( c * 9973u );
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    h *= 3266489917u;
    h ^= h >> 16;
    return h;
}

/**
 * @param[in] list  a sport's places (each with its m_light)
 * @param[in] i     a place
 * @return its own weather (WeatherE), the first place's for one out of the list
 */
template <typename T>
int lightOf( const std::vector<T> &list, int i )
{
    if ( list.empty() ) return W_DAY;
    return static_cast<int>( list[static_cast<size_t>( std::clamp( i, 0, static_cast<int>( list.size() ) - 1 ) )].m_light );
}

/** @brief The drills a camp may hold when the athlete's own sports have too few, in the order they are taken. */
constexpr int CampFallback[] = { D_JUMP, D_SLALOM, D_SKICROSS, D_BIATHLON, D_BOB, D_SPEEDSKATE, D_MOGULS, D_AERIALS, D_EISSTOCK };

/** @return the discipline has a training drill (ski jumping its take-off, the game's own) */
bool drillOf( int discipline )
{
    return discipline == D_JUMP || hasDrill( discipline );
}

}   // namespace

bool careerWaxSport( int discipline )
{
    switch ( discipline )
    {
    case D_JUMP:
    case D_DOWNHILL:
    case D_GIANT:
    case D_SLALOM:
    case D_SKICROSS:
    case D_BIATHLON:
    case D_XC_SPRINT:
    case D_SKIMO:
    case D_BIGAIR: return true;
    default: return false;
    }
}

int careerPlaceWeather( int discipline, int place )
{
    switch ( discipline )
    {
    case D_JUMP: return lightOf( hillSpecs(), place >= TeamJumpFlag ? place - TeamJumpFlag : place );
    case D_DOWNHILL:
    case D_GIANT: return lightOf( downhillCourses(), place );
    case D_BIATHLON: return biathlonPlace( std::clamp( place, 0, biathlonPlaceCount() - 1 ) ).m_light;
    case D_SLALOM: return lightOf( slalomSlopes(), place );
    case D_PARALLEL: return lightOf( parallelSlopes(), place );
    case D_SKICROSS: return lightOf( skiCrossCourses(), skiCrossCourses().empty() ? 0 : place % static_cast<int>( skiCrossCourses().size() ) );
    case D_MOGULS: return lightOf( mogulCourses(), place );
    case D_AERIALS: return lightOf( aerialSites(), place );
    case D_XC_SPRINT: return lightOf( sprintCourses(), place );
    case D_SKIMO: return lightOf( skimoVenues(), place );
    case D_BIGAIR: return lightOf( bigAirVenues(), place );
    case D_HALFPIPE: return lightOf( pipeVenues(), place );
    default: return W_DAY;
    }
}

SnowS careerSnowOf( int discipline, int place, unsigned seed )
{
    // The weather of the race as its sport will take it; the snow's temperature from the weather (a clear night is the
    // coldest, snowfall and fog in the valley lie near freezing) and the day's own few degrees either way.
    SnowS s;
    s.m_weather = std::clamp( eventWeather( careerPlaceWeather( discipline, place ), seed ), 0, WeatherKinds - 1 );
    static const float Base[8] = { -6.0f, -8.5f, -13.0f, -2.0f, -5.0f, -3.5f, -10.0f, -11.5f };
    const unsigned     h = mixed( seed, static_cast<unsigned>( discipline ) + 31u, static_cast<unsigned>( place ) + 7u );
    const float        day = ( static_cast<float>( h % 1001u ) / 1000.0f - 0.5f ) * 5.0f;
    s.m_temp = Base[std::clamp( s.m_weather, 0, 7 )] + day;
    s.m_new = s.m_weather == W_SNOW || s.m_weather == W_BLIZZARD;
    s.m_best = s.m_temp <= -10.0f ? WAX_COLD : s.m_temp <= -5.0f ? WAX_UNIVERSAL : s.m_temp <= -1.5f ? WAX_WARM : WAX_WET;
    if ( s.m_new && s.m_temp > -4.0f ) s.m_best = WAX_WET;   // new snow near freezing is wet snow
    return s;
}

const char *waxName( int wax )
{
    switch ( wax )
    {
    case WAX_COLD: return L( "kalt", "cold" );
    case WAX_WARM: return L( "warm", "warm" );
    case WAX_WET: return L( "nass", "wet" );
    default: return L( "universal", "universal" );
    }
}

std::string snowWords( const SnowS &snow )
{
    char degrees[24];
    std::snprintf( degrees, sizeof degrees, "%d \xC2\xB0" "C", static_cast<int>( std::lround( snow.m_temp ) ) );
    const char *kind = snow.m_best == WAX_COLD        ? L( "pulvrig und hart", "powdery and hard" )
                       : snow.m_best == WAX_UNIVERSAL ? L( "trocken", "dry" )
                       : snow.m_best == WAX_WARM      ? L( "feucht", "damp" )
                                                      : L( "nass", "wet" );
    return std::string( degrees ) + ", " + ( snow.m_new ? std::string( L( "Neuschnee, ", "new snow, " ) ) : std::string() ) + kind;
}

int careerWaxFit( int wax, int best )
{
    const int off = std::abs( std::clamp( wax, 0, WAX_COUNT - 1 ) - std::clamp( best, 0, WAX_COUNT - 1 ) );
    return off == 0 ? 2 : off == 1 ? 1 : 0;
}

float careerWaxPercent( int fit )
{
    return fit >= 2 ? 0.4f : fit == 1 ? 0.0f : -0.6f;
}

float careerWaxGlide( int fit )
{
    // A few percent of the snow's friction: on the fast courses the air takes most, so the speed moves by a few tenths.
    return fit >= 2 ? 0.94f : fit == 1 ? 1.0f : 1.08f;
}

std::string careerWaxLine( int fit )
{
    if ( fit < 0 ) return "";
    const char *word = fit >= 2 ? L( "passend", "right" ) : fit == 1 ? L( "fast passend", "close" ) : L( "daneben", "wrong" );
    char        pct[32];
    const float p = careerWaxPercent( fit );
    if ( p == 0.0f )
        std::snprintf( pct, sizeof pct, "\xC2\xB1" "0 %%" );
    else
        std::snprintf( pct, sizeof pct, "%+.1f %%", static_cast<double>( p ) );
    std::string number = pct;
    if ( language() == LangE::DE ) std::replace( number.begin(), number.end(), '.', ',' );
    return std::string( L( "Wachs: ", "Wax: " ) ) + word + " " + number;
}

const char *campName( int index )
{
    static const char *const De[CampNames] = { "Gletscherlager Firnhorn",          "H\xC3\xB6hentraining am Silberkar",
                                                "Nordlicht-Woche in Kaamosvaara",   "Schneecamp am Blauen See",
                                                "Wintertage auf der Hirschenalm",   "Trainingswoche Eisenspitz",
                                                "Fr\xC3\xBChwinterlager Wei\xC3\x9F" "bachtal", "H\xC3\xBCttenlager am Kr\xC3\xA4henjoch" };
    static const char *const En[CampNames] = { "Firnhorn Glacier Camp",           "Silberkar Altitude Camp",
                                                "Kaamosvaara Northern Lights Week", "Blue Lake Snow Camp",
                                                "Hirschenalm Winter Days",          "Eisenspitz Training Week",
                                                "Weissbach Valley Early Winter Camp", "Kraehenjoch Hut Camp" };
    const int i = std::clamp( index, 0, CampNames - 1 );
    return L( De[i], En[i] );
}

int careerCampGoal( const CareerS &c )
{
    return 4 + std::clamp( c.m_difficulty, 0, 2 );
}

void careerMakeCamp( CareerS &c )
{
    CampS camp;
    camp.m_season = c.m_season;
    camp.m_name = static_cast<int>( mixed( c.m_seed, static_cast<unsigned>( c.m_season ), 77u ) % static_cast<unsigned>( CampNames ) );
    // The athlete's own sports first (main, then the side sports), then the season's others in an order of the seed, then
    // the general ones: each sport once, only those with a drill.
    std::vector<int> pool;
    auto             add = [&pool]( int d )
    {
        if ( d >= 0 && drillOf( d ) && std::find( pool.begin(), pool.end(), d ) == pool.end() ) pool.push_back( d );
    };
    add( c.m_main );
    for ( int s : c.m_sides ) add( s );
    std::vector<int> season;
    for ( const CalEventS &e : careerCalendar( c ) )
        if ( drillOf( e.m_discipline ) && std::find( season.begin(), season.end(), e.m_discipline ) == season.end() ) season.push_back( e.m_discipline );
    for ( size_t i = season.size(); i > 1; --i ) std::swap( season[i - 1], season[mixed( c.m_seed, static_cast<unsigned>( c.m_season ), static_cast<unsigned>( i ) ) % i] );
    for ( int d : season ) add( d );
    for ( int d : CampFallback ) add( d );
    for ( int k = 0; k < CampDrills && k < static_cast<int>( pool.size() ); ++k ) camp.m_drill[k] = pool[static_cast<size_t>( k )];
    c.m_camp = camp;
}

bool careerCampOpen( const CareerS &c )
{
    return !c.m_retired && c.m_camp.m_season >= 0 && c.m_camp.m_season == c.m_season;
}

int careerCampDone( CareerS &c, int drill, int good )
{
    if ( !careerCampOpen( c ) || drill < 0 || drill >= CampDrills || c.m_camp.m_drill[drill] < 0 || c.m_camp.m_result[drill] >= 0 || good < 0 ) return 0;
    c.m_camp.m_result[drill] = std::min( good, 10 );
    const int skill = skillOfDiscipline( c.m_camp.m_drill[drill] );
    if ( skill < 0 ) return 0;
    const int gain = good >= careerCampGoal( c ) ? 60 : 20;
    const int before = c.m_xp[skill];
    c.m_xp[skill] = std::clamp( c.m_xp[skill] + gain, 0, SkillMaxLevel * SkillXpPerLevel );
    return c.m_xp[skill] - before;
}

}   // namespace coldgold
