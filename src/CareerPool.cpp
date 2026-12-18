/**
 * @file CareerPool.cpp
 * @brief The career's pool of events: which places every discipline races at (single races and team formats), where
 *        they lie (the resort's nation), and the season's calendar made from them. A season travels through the nations:
 *        the events of a nation are raced one after the other, then the circus moves on to the next.
 * @author Rene Weller
 */
#include "Career.h"

#include "Biathlon.h"
#include "Bob.h"
#include "Curling.h"
#include "Downhill.h"
#include "Game.h"
#include "Hill.h"
#include "JumpVenue.h"
#include "Lang.h"
#include "Rng.h"
#include "SportRegistry.h"

#include <algorithm>
#include <map>
#include <tuple>

namespace coldgold
{

namespace
{

/** @return the part of a resort column ("Gamskar, AUT") after the comma, three capital letters or nothing */
std::string nationOfColumn( const std::string &column )
{
    const size_t comma = column.rfind( ", " );
    if ( comma == std::string::npos ) return "";
    const std::string n = column.substr( comma + 2 );
    if ( n.size() != 3 ) return "";
    for ( char ch : n )
        if ( ch < 'A' || ch > 'Z' ) return "";
    return n;
}

/** @return the number of ski cross courses (the places are the courses, then the team format on them) */
int skiCrossCourseCount()
{
    const SportInfoS *info = sportInfo( D_SKICROSS );
    return info ? std::max( 1, info->m_placeCount() / 2 ) : 1;
}

/** @return a number that mixes a few small ones (a place walks through the list in steps) */
unsigned mix( unsigned a, unsigned b, unsigned c )
{
    unsigned h = a * 2654435761u + b * 40503u + c * 9973u + 17u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    return h;
}

/** @brief The key of a cached calendar. */
using CalKeyT = std::tuple<int, int, int, int, unsigned, int, int>;

}   // namespace

int careerPlacesOf( int discipline )
{
    int n = 1;
    if ( const SportInfoS *info = sportInfo( discipline ) )
        n = info->m_placeCount();
    else
        switch ( discipline )
        {
        case D_JUMP: n = static_cast<int>( hillSpecs().size() ); break;
        case D_DOWNHILL:
        case D_GIANT: n = static_cast<int>( downhillCourses().size() ); break;
        case D_BOB:    // (the tracks, then the same in the format: the monobob, the doubles luge)
        case D_LUGE: n = 2 * static_cast<int>( bobTracks().size() ); break;
        case D_SKELETON: n = static_cast<int>( bobTracks().size() ); break;
        case D_BIATHLON: n = biathlonPlaceCount(); break;   // the venues, then the mixed relay on three of them
        case D_CURLING: n = static_cast<int>( curlingVenues().size() ); break;
        default: break;
        }
    return std::max( 1, n );
}

int gamesPlace( const GamesEventS &ev )
{
    if ( ev.m_place < TeamPlaceBase ) return ev.m_place;
    const std::vector<int> list = careerTeamPlaces( ev.m_discipline );
    return list.empty() ? 0 : list[static_cast<size_t>( ev.m_place - TeamPlaceBase ) % list.size()];
}

const std::vector<int> &careerSports()
{
    return careerSportsOf( 4 );
}

const std::vector<int> &careerSportsOf( int calVersion )
{
    static const std::vector<int> list = { D_JUMP,    D_DOWNHILL,   D_GIANT,   D_SLALOM,   D_PARALLEL, D_SKICROSS,  D_MOGULS,
                                           D_AERIALS, D_BIATHLON,   D_XC_SPRINT, D_SKIMO,  D_BOB,      D_SKELETON,  D_LUGE,
                                           D_SPEEDSKATE, D_SHORTTRACK, D_CURLING, D_EISSTOCK, D_BIGAIR, D_HALFPIPE };
    // (Version 3 adds snowboard cross and slopestyle: a career begun before keeps its calendars.)
    static const std::vector<int> list3 = []
    {
        std::vector<int> l = list;
        l.push_back( D_SNOWBOARDCROSS );
        l.push_back( D_SLOPESTYLE );
        return l;
    }();
    // (Version 4 adds figure skating.)
    static const std::vector<int> list4 = []
    {
        std::vector<int> l = list3;
        l.push_back( D_FIGURESKATING );
        return l;
    }();
    return calVersion >= 4 ? list4 : calVersion >= 3 ? list3 : list;
}

std::vector<int> careerRacePlaces( int discipline )
{
    std::vector<int> out;
    switch ( discipline )
    {
    case D_BIATHLON:
        for ( int i = 0; i < static_cast<int>( biathlonVenues().size() ); ++i ) out.push_back( i );
        break;
    case D_SKICROSS:
        for ( int i = 0; i < skiCrossCourseCount(); ++i ) out.push_back( i );
        break;
    case D_SNOWBOARDCROSS:   // (its venues, then the team format on them, like ski cross)
    case D_BOB:              // (the tracks, then the monobob or the doubles on them)
    case D_LUGE:
    case D_XC_SPRINT:        // (the courses, then the team sprint on them)
        for ( int i = 0; i < careerPlacesOf( discipline ) / 2; ++i ) out.push_back( i );
        break;
    case D_SPEEDSKATE:
        for ( int i = 0; i < careerPlacesOf( D_SPEEDSKATE ); ++i )
            if ( i % CareerSkatePlaces != CareerSkateTeam ) out.push_back( i );
        break;
    default:
        for ( int i = 0; i < careerPlacesOf( discipline ); ++i ) out.push_back( i );
        break;
    }
    return out;
}

std::vector<int> careerTeamPlaces( int discipline )
{
    std::vector<int> out;
    switch ( discipline )
    {
    case D_JUMP:
        for ( int i = 0; i < careerPlacesOf( D_JUMP ); ++i ) out.push_back( TeamJumpFlag + i );
        break;
    case D_BIATHLON:
        for ( int i = static_cast<int>( biathlonVenues().size() ); i < biathlonPlaceCount(); ++i ) out.push_back( i );
        break;
    case D_SKICROSS:
        for ( int i = skiCrossCourseCount(); i < 2 * skiCrossCourseCount(); ++i ) out.push_back( i );
        break;
    case D_SNOWBOARDCROSS:
    case D_BOB:    // the monobob and the doubles luge: the places after the tracks (a format, raced like a team format)
    case D_LUGE:
    case D_XC_SPRINT:   // the team sprint
        for ( int i = careerPlacesOf( discipline ) / 2; i < careerPlacesOf( discipline ); ++i ) out.push_back( i );
        break;
    case D_SPEEDSKATE:
        for ( int i = 0; i < careerPlacesOf( D_SPEEDSKATE ); ++i )
            if ( i % CareerSkatePlaces == CareerSkateTeam ) out.push_back( i );
        break;
    default: break;
    }
    return out;
}

bool careerIsTeamPlace( int discipline, int place )
{
    switch ( discipline )
    {
    case D_JUMP: return place >= TeamJumpFlag;
    case D_BIATHLON: return place >= static_cast<int>( biathlonVenues().size() );
    case D_SKICROSS: return place >= skiCrossCourseCount();
    case D_SNOWBOARDCROSS:
    case D_BOB:
    case D_LUGE:
    case D_XC_SPRINT: return place >= careerPlacesOf( discipline ) / 2;
    case D_SPEEDSKATE: return place % CareerSkatePlaces == CareerSkateTeam;
    default: return false;
    }
}

std::string careerPlaceName( int discipline, int place )
{
    if ( discipline == D_JUMP )
    {
        const bool  team = place >= TeamJumpFlag;
        const int   hill = ( team ? place - TeamJumpFlag : place ) % static_cast<int>( hillSpecs().size() );
        std::string name = hillSpecs()[static_cast<size_t>( hill )].m_name;
        return team ? name + std::string( L( " (Team)", " (team)" ) ) : name;
    }
    if ( discipline == D_BIATHLON ) return biathlonPlace( place ).m_name;
    if ( const SportInfoS *info = sportInfo( discipline ) ) return info->m_placeName( place % careerPlacesOf( discipline ) );
    switch ( discipline )
    {
    case D_DOWNHILL:
    case D_GIANT: return downhillCourses()[static_cast<size_t>( place ) % downhillCourses().size()].m_name;
    case D_BOB:
    case D_SKELETON:
    case D_LUGE: return bobPlaceName( discipline, place % ( 2 * static_cast<int>( bobTracks().size() ) ) );
    default: return curlingVenues()[static_cast<size_t>( place ) % curlingVenues().size()].m_name;
    }
}

std::string careerPlaceNation( int discipline, int place )
{
    std::string column;
    switch ( discipline )
    {
    case D_JUMP: column = hillResortColumn( ( place >= TeamJumpFlag ? place - TeamJumpFlag : place ) % static_cast<int>( hillSpecs().size() ) ); break;
    case D_DOWNHILL:
    case D_GIANT: column = downhillPlaceResort( place % careerPlacesOf( discipline ) ); break;
    case D_BOB:
    case D_SKELETON:
    case D_LUGE: column = bobPlaceResort( place % careerPlacesOf( discipline ) ); break;
    case D_BIATHLON: column = biathlonPlaceResort( place ); break;
    case D_CURLING: column = curlingPlaceResort( place % careerPlacesOf( discipline ) ); break;
    default:
        if ( const SportInfoS *info = sportInfo( discipline ) )
            if ( info->m_placeResort ) column = info->m_placeResort( place % careerPlacesOf( discipline ) );
        break;
    }
    return nationOfColumn( column );
}

namespace
{

/**
 * @param[in] c        the career (its seed and season)
 * @param[in] d        a discipline
 * @param[in] k        which race of that discipline this season
 * @param[in] nation   a nation to race in when the discipline has a venue there ("": any)
 * @return a place of the single race, walking through the list from season to season
 */
int pickRace( const CareerS &c, int d, int k, const std::string &nation )
{
    const std::vector<int> list = careerRacePlaces( d );
    if ( !nation.empty() )
    {
        std::vector<int> there;
        for ( int p : list )
            if ( careerPlaceNation( d, p ) == nation ) there.push_back( p );
        if ( !there.empty() ) return there[mix( c.m_seed, static_cast<unsigned>( c.m_season * 7 + k ), static_cast<unsigned>( d ) ) % there.size()];
    }
    return list[mix( c.m_seed, static_cast<unsigned>( c.m_season * 5 + k * 3 ), static_cast<unsigned>( d ) ) % list.size()];
}

/** @return a team format's place of a discipline (a venue in `nation` when there is one) */
int pickTeam( const CareerS &c, int d, const std::string &nation )
{
    const std::vector<int> list = careerTeamPlaces( d );
    if ( !nation.empty() )
    {
        std::vector<int> there;
        for ( int p : list )
            if ( careerPlaceNation( d, p ) == nation ) there.push_back( p );
        if ( !there.empty() ) return there[mix( c.m_seed, static_cast<unsigned>( c.m_season ), static_cast<unsigned>( d ) + 400u ) % there.size()];
    }
    return list[mix( c.m_seed, static_cast<unsigned>( c.m_season ), static_cast<unsigned>( d ) + 400u ) % list.size()];
}

/**
 * @param[in] c  a specialist's career
 * @return his sport's team format (or the format on its places: the monobob, the doubles, the team sprint) is in his
 *         calendars (a career of calendar version 2 knows only the team formats it had)
 */
bool formatOn( const CareerS &c )
{
    if ( careerTeamPlaces( c.m_main ).empty() ) return false;
    return c.m_calVersion >= 3 || ( c.m_main != D_BOB && c.m_main != D_LUGE && c.m_main != D_XC_SPRINT );
}

/** @brief The plain World Cup season as it was when the first careers were written (fourteen races). */
const GamesEventS LegacySeason[] = { { D_JUMP, 1 },     { D_DOWNHILL, 0 }, { D_SLALOM, 2 },  { D_GIANT, 1 },    { D_SKICROSS, 0 }, { D_BIATHLON, 0 }, { D_LUGE, 2 },
                                     { D_AERIALS, 0 }, { D_BOB, 0 },      { D_SPEEDSKATE, 0 }, { D_SKIMO, 0 },  { D_JUMP, 4 },     { D_MOGULS, 0 },   { D_CURLING, 0 } };

/** @brief The classic winter games as they were then (seven competitions). */
const GamesEventS LegacyGames[] = { { D_JUMP, 1 }, { D_DOWNHILL, 0 }, { D_GIANT, 1 }, { D_BIATHLON, 0 }, { D_BOB, 0 }, { D_SKELETON, 1 }, { D_CURLING, 0 } };

/** @brief The old calendar (a career file before the pool): the plain season's order, one place for the worlds and the games. */
std::vector<CalEventS> legacyCalendar( const CareerS &c )
{
    // (The bob's and the luge's places as they were then: the tracks alone, before the monobob and the doubles.)
    auto place = [&]( int d, int p, int shift ) { return ( p + shift ) % ( d == D_BOB || d == D_LUGE || d == D_XC_SPRINT ? careerPlacesOf( d ) / 2 : careerPlacesOf( d ) ); };
    std::vector<CalEventS> cup, worlds, games;
    if ( c.m_main < 0 )
    {
        for ( const GamesEventS &e : LegacySeason ) cup.push_back( { e.m_discipline, place( e.m_discipline, e.m_place, c.m_season ), CalKindE::CUP } );
        for ( int d : { D_JUMP, D_DOWNHILL, D_BIATHLON } )
            worlds.push_back( { d, place( d, d == D_JUMP ? 1 : 0, c.m_season * 2 + 1 ), CalKindE::WORLDS } );
        for ( const GamesEventS &e : LegacyGames ) games.push_back( { e.m_discipline, e.m_place, CalKindE::GAMES } );
    }
    else
    {
        for ( int i = 0; i < 8; ++i ) cup.push_back( { c.m_main, place( c.m_main, i, c.m_season * 3 ), CalKindE::CUP } );
        worlds.push_back( { c.m_main, place( c.m_main, 2, c.m_season * 5 + 1 ), CalKindE::WORLDS } );
        games.push_back( { c.m_main, place( c.m_main, 1, c.m_season * 2 + 1 ), CalKindE::GAMES } );
    }
    std::vector<CalEventS> out;
    const size_t           half = cup.size() / 2;
    out.insert( out.end(), cup.begin(), cup.begin() + static_cast<long>( half ) );
    if ( c.m_season % 2 == 1 ) out.insert( out.end(), worlds.begin(), worlds.end() );
    out.insert( out.end(), cup.begin() + static_cast<long>( half ), cup.end() );
    if ( c.m_season % 4 == 3 ) out.insert( out.end(), games.begin(), games.end() );
    return out;
}

/** @brief Puts the events of a nation together, nation by nation, the first nation turning from season to season. */
void travelOrder( const CareerS &c, std::vector<CalEventS> &events )
{
    std::vector<std::string> nations;
    for ( const CalEventS &e : events )
    {
        const std::string n = careerPlaceNation( e.m_discipline, e.m_place );
        if ( std::find( nations.begin(), nations.end(), n ) == nations.end() ) nations.push_back( n );
    }
    std::sort( nations.begin(), nations.end() );
    if ( !nations.empty() ) std::rotate( nations.begin(), nations.begin() + static_cast<long>( mix( c.m_seed, static_cast<unsigned>( c.m_season ), 3u ) % nations.size() ), nations.end() );
    auto rankOf = [&]( const CalEventS &e )
    {
        const std::string n = careerPlaceNation( e.m_discipline, e.m_place );
        return static_cast<int>( std::find( nations.begin(), nations.end(), n ) - nations.begin() );
    };
    std::stable_sort( events.begin(), events.end(), [&]( const CalEventS &a, const CalEventS &b ) { return rankOf( a ) < rankOf( b ); } );
}

/** @return this season's calendar of the pool (version 2) */
std::vector<CalEventS> poolCalendar( const CareerS &c )
{
    const std::vector<int> &sports = careerSportsOf( c.m_calVersion );
    const int               n = static_cast<int>( sports.size() );
    std::vector<CalEventS>  cup, worlds, games;
    // The team formats: team jumping, the ski cross team, the team pursuit, the mixed relay.
    static const int Teams[4] = { D_JUMP, D_SKICROSS, D_SPEEDSKATE, D_BIATHLON };
    if ( c.m_main < 0 )
    {
        // An all-rounder: twelve of the twenty sports (a window that moves on every season, so that each comes round) and
        // two of the four team formats.
        const int start = ( c.m_season * 7 + static_cast<int>( c.m_seed % 5u ) ) % n;
        for ( int i = 0; i < 12; ++i )
        {
            const int d = sports[static_cast<size_t>( ( start + i ) % n )];
            cup.push_back( { d, pickRace( c, d, 0, "" ), CalKindE::CUP } );
        }
        for ( int j = 0; j < 2; ++j )
        {
            const int d = Teams[( c.m_season * 2 + j ) % 4];
            cup.push_back( { d, pickTeam( c, d, "" ), CalKindE::CUP } );
        }
    }
    else
    {
        // A specialist: his sport six times (and its team format once), each side sport twice, two guests from the others.
        for ( int k = 0; k < 6; ++k ) cup.push_back( { c.m_main, pickRace( c, c.m_main, k, "" ), CalKindE::CUP } );
        if ( formatOn( c ) ) cup.push_back( { c.m_main, pickTeam( c, c.m_main, "" ), CalKindE::CUP } );
        for ( int s : c.m_sides )
            for ( int k = 0; k < 2; ++k ) cup.push_back( { s, pickRace( c, s, k, "" ), CalKindE::CUP } );
        std::vector<int> others;
        for ( int d : sports )
            if ( d != c.m_main && std::find( c.m_sides.begin(), c.m_sides.end(), d ) == c.m_sides.end() ) others.push_back( d );
        for ( int j = 0; j < 2 && !others.empty(); ++j )
        {
            const int d = others[static_cast<size_t>( c.m_season * 2 + j + static_cast<int>( c.m_seed % 3u ) ) % others.size()];
            cup.push_back( { d, pickRace( c, d, 0, "" ), CalKindE::CUP } );
        }
    }
    travelOrder( c, cup );
    // The worlds (every other year) and the games (every fourth): in one nation, a venue there for each sport where it has one.
    const std::string host = cup.empty() ? std::string() : careerPlaceNation( cup[cup.size() / 2].m_discipline, cup[cup.size() / 2].m_place );
    if ( c.m_season % 2 == 1 )
    {
        std::vector<int> ds;
        if ( c.m_main < 0 )
            ds = { D_JUMP, D_DOWNHILL, D_BIATHLON, sports[static_cast<size_t>( c.m_season * 3 % n )] };
        else
        {
            ds.push_back( c.m_main );
            for ( int s : c.m_sides ) ds.push_back( s );
        }
        for ( size_t i = 0; i < ds.size(); ++i )
            if ( std::find( ds.begin(), ds.begin() + static_cast<long>( i ), ds[i] ) == ds.begin() + static_cast<long>( i ) )
                worlds.push_back( { ds[i], pickRace( c, ds[i], 9, host ), CalKindE::WORLDS } );
    }
    if ( c.m_season % 4 == 3 )
    {
        if ( c.m_main < 0 )
        {
            for ( int d : { D_JUMP, D_DOWNHILL, D_GIANT, D_BIATHLON, D_BOB, D_SKELETON, D_CURLING, D_XC_SPRINT, D_BIGAIR, D_HALFPIPE } )
                games.push_back( { d, pickRace( c, d, 11, host ), CalKindE::GAMES } );
            games.push_back( { D_SPEEDSKATE, pickTeam( c, D_SPEEDSKATE, host ), CalKindE::GAMES } );
        }
        else
        {
            games.push_back( { c.m_main, pickRace( c, c.m_main, 11, host ), CalKindE::GAMES } );
            for ( int s : c.m_sides ) games.push_back( { s, pickRace( c, s, 11, host ), CalKindE::GAMES } );
            if ( formatOn( c ) ) games.push_back( { c.m_main, pickTeam( c, c.m_main, host ), CalKindE::GAMES } );
        }
    }
    std::vector<CalEventS> out;
    const size_t           half = cup.size() / 2;
    out.insert( out.end(), cup.begin(), cup.begin() + static_cast<long>( half ) );
    out.insert( out.end(), worlds.begin(), worlds.end() );
    out.insert( out.end(), cup.begin() + static_cast<long>( half ), cup.end() );
    out.insert( out.end(), games.begin(), games.end() );
    return out;
}

}   // namespace

std::vector<CalEventS> careerCalendar( const CareerS &c )
{
    // The screens ask for it every frame: the last one is kept (it depends on these numbers only).
    static CalKeyT                key;
    static std::vector<CalEventS> kept;
    const int                     sidesKey = c.m_sides.empty() ? -1 : c.m_sides[0] * 64 + ( c.m_sides.size() > 1 ? c.m_sides[1] : 63 );
    const CalKeyT                 now{ c.m_main, sidesKey, c.m_season, c.m_calVersion, c.m_seed, 0, 0 };
    if ( !kept.empty() && now == key ) return kept;
    kept = c.m_calVersion < 2 ? legacyCalendar( c ) : poolCalendar( c );
    key = now;
    return kept;
}

}   // namespace coldgold
