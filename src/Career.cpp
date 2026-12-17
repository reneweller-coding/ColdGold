/**
 * @file Career.cpp
 * @brief The career's rules: the calendar of a season, the points of a race, the form, the experience, the sponsor, the
 *        file, and the check that plays whole careers.
 * @author Rene Weller
 */
#include "Career.h"

#include "Athletes.h"
#include "Biathlon.h"
#include "Bob.h"
#include "Config.h"
#include "Curling.h"
#include "Downhill.h"
#include "Game.h"
#include "Hill.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"
#include "SafeFile.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace coldgold
{

namespace
{

CareerBoostS g_boost;   ///< what the running career race uses

/** @brief World Cup points by place (the same table as the plain World Cup season). */
int cupPoints( int place )
{
    static const int Points[] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16 };
    return place >= 1 && place <= 15 ? Points[place - 1] : 0;
}

/** @brief Ranking points a medal race gives beyond its medal (the world championships, the winter games). */
int medalBonus( CalKindE kind, int place )
{
    static const int Worlds[] = { 200, 150, 100, 60, 50, 40, 30, 20 };
    static const int Games[] = { 300, 220, 150, 90, 70, 60, 50, 40 };
    if ( place < 1 || place > 8 ) return 0;
    return kind == CalKindE::GAMES ? Games[place - 1] : Worlds[place - 1];
}

/** @brief World Cup points of all seasons that bring each sponsor level (1 .. 5). */
constexpr int SponsorAt[5] = { 150, 500, 1000, 1800, 3000 };

/** @return a number kept within a range */
template <typename T>
T keep( T v, T lo, T hi )
{
    return std::clamp( v, lo, hi );
}

/** @brief The rivals' strength for a difficulty (the weakest of the ten). */
float weakestRival( int difficulty )
{
    return difficulty <= 0 ? 0.30f : difficulty == 1 ? 0.45f : 0.60f;
}

/**
 * @brief Gives the ten rivals a new season: no points, a little change of strength.
 * @param[in,out] c  the career
 */
void startSeason( CareerS &c )
{
    if ( c.m_rivals.empty() )
    {
        const std::vector<AthleteS> field = pickAthletes( c.m_female, 10, c.m_seed * 3u + 1u );
        Rng                         rng( c.m_seed );
        const float                 lo = weakestRival( c.m_difficulty );
        for ( size_t i = 0; i < field.size(); ++i )
        {
            CareerRivalS r;
            r.m_name = field[i].m_name;
            r.m_nation = field[i].m_nation;
            r.m_strength = lerpf( lo, 0.95f, static_cast<float>( i ) / 9.0f ) + rng.range( -0.04f, 0.04f );
            c.m_rivals.push_back( r );
        }
    }
    else
    {
        // Years pass: the field changes a little, now up, now down.
        Rng rng( c.m_seed * 977u + static_cast<unsigned>( c.m_season ) * 31u );
        for ( CareerRivalS &r : c.m_rivals ) r.m_strength = keep( r.m_strength + rng.range( -0.035f, 0.035f ), 0.25f, 0.97f );
    }
    for ( CareerRivalS &r : c.m_rivals ) r.m_points = 0;
    c.m_event = 0;
    c.m_points = 0;
    c.m_bonus = 0;
    c.m_trainings = 0;
    c.m_places.clear();
}

/** @return the sum of one field over the finished seasons */
template <typename F>
int summed( const CareerS &c, F field )
{
    int n = 0;
    for ( const CareerSeasonS &s : c.m_history ) n += field( s );
    return n;
}

}   // namespace

const CareerBoostS &careerBoost()
{
    return g_boost;
}

void setCareerBoost( const CareerBoostS &b )
{
    g_boost = b;
}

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
        case D_BOB:
        case D_SKELETON:
        case D_LUGE: n = static_cast<int>( bobTracks().size() ); break;
        case D_BIATHLON: n = static_cast<int>( biathlonVenues().size() ); break;
        case D_CURLING: n = static_cast<int>( curlingVenues().size() ); break;
        default: break;
        }
    return std::max( 1, n );
}

int skillOfDiscipline( int discipline )
{
    switch ( discipline )
    {
    case D_JUMP: return SK_TAKEOFF;
    case D_DOWNHILL:
    case D_GIANT: return SK_TUCK;
    case D_BIATHLON: return SK_STAMINA;
    default: return -1;
    }
}

const char *skillName( int skill )
{
    switch ( skill )
    {
    case SK_TAKEOFF: return L( "Absprung", "Take-off" );
    case SK_TUCK: return L( "Abfahrtshocke", "Tuck" );
    default: return L( "Ausdauer", "Stamina" );
    }
}

const char *skillEffect( int skill )
{
    switch ( skill )
    {
    case SK_TAKEOFF: return L( "Skispringen: das perfekte Absprungfenster wird breiter", "Ski jumping: the perfect take-off window gets wider" );
    case SK_TUCK: return L( "Abfahrt, Riesenslalom: die Hocke bremst weniger", "Downhill, giant slalom: the tuck drags less" );
    default: return L( "Biathlon: die Beine werden sp\xC3\xA4ter sauer", "Biathlon: the legs go sour later" );
    }
}

int skillLevel( const CareerS &c, int skill )
{
    if ( skill < 0 || skill >= SK_COUNT ) return 0;
    return keep( c.m_xp[skill] / SkillXpPerLevel, 0, SkillMaxLevel );
}

CareerBoostS careerBoostFor( const CareerS &c, int discipline )
{
    CareerBoostS b;
    const int    skill = skillOfDiscipline( discipline );
    if ( skill < 0 ) return b;
    // The form scales what the skill gives: a bad day takes a quarter off, a very good one adds a quarter.
    const float level = static_cast<float>( skillLevel( c, skill ) );
    const float form = 0.75f + 0.5f * keep( c.m_form, 0.1f, 1.0f );
    switch ( skill )
    {
    case SK_TAKEOFF: b.m_takeoff = 1.0f + std::min( 0.30f, 0.035f * level * form ); break;
    case SK_TUCK: b.m_tuckDrag = 1.0f - std::min( 0.08f, 0.011f * level * form ); break;
    default: b.m_pulseLimit = std::min( 10.0f, 1.3f * level * form ); break;
    }
    return b;
}

std::vector<CalEventS> careerCalendar( const CareerS &c )
{
    auto place = [&]( int d, int p, int shift ) { return ( p + shift ) % careerPlacesOf( d ); };
    std::vector<CalEventS> cup, worlds, games;
    const bool             allRound = c.m_main < 0;
    if ( allRound )
    {
        // The plain season's running order, the places turning from year to year.
        for ( int i = 0; i < SeasonEvents; ++i )
            cup.push_back( { SeasonProgram[i].m_discipline, place( SeasonProgram[i].m_discipline, SeasonProgram[i].m_place, c.m_season ),
                             CalKindE::CUP } );
        for ( int d : { D_JUMP, D_DOWNHILL, D_BIATHLON } )
            worlds.push_back( { d, place( d, d == D_JUMP ? 1 : 0, c.m_season * 2 + 1 ), CalKindE::WORLDS } );
        for ( int i = 0; i < GamesEvents; ++i )
            games.push_back( { GamesProgram[i].m_discipline, GamesProgram[i].m_place, CalKindE::GAMES } );
    }
    else
    {
        // A specialist: his discipline at eight places in turn, one place for the worlds and one for the games.
        for ( int i = 0; i < 8; ++i ) cup.push_back( { c.m_main, place( c.m_main, i, c.m_season * 3 ), CalKindE::CUP } );
        worlds.push_back( { c.m_main, place( c.m_main, 2, c.m_season * 5 + 1 ), CalKindE::WORLDS } );
        games.push_back( { c.m_main, place( c.m_main, 1, c.m_season * 2 + 1 ), CalKindE::GAMES } );
    }
    std::vector<CalEventS> out;
    const size_t           half = cup.size() / 2;
    out.insert( out.end(), cup.begin(), cup.begin() + half );
    if ( c.m_season % 2 == 1 ) out.insert( out.end(), worlds.begin(), worlds.end() );   // every other year
    out.insert( out.end(), cup.begin() + half, cup.end() );
    if ( c.m_season % 4 == 3 ) out.insert( out.end(), games.begin(), games.end() );     // every fourth year
    return out;
}

void careerBegin( CareerS &c )
{
    c.m_used = true;
    c.m_season = 0;
    c.m_form = 0.5f;
    c.m_rivals.clear();
    c.m_history.clear();
    startSeason( c );
}

void careerResult( CareerS &c, int place, int field )
{
    const std::vector<CalEventS> cal = careerCalendar( c );
    if ( c.m_event < 0 || c.m_event >= static_cast<int>( cal.size() ) ) return;
    const CalEventS &ev = cal[c.m_event];
    place = place > 0 ? place : 0;
    field = std::max( field, 2 );
    c.m_places.push_back( place );
    ++c.m_starts;
    if ( ev.m_kind == CalKindE::CUP )
    {
        // The rivals' places from their strength, around the player's own.
        Rng rng( c.m_seed * 131u + static_cast<unsigned>( c.m_season ) * 977u + static_cast<unsigned>( c.m_event ) * 7919u );
        std::vector<std::pair<float, size_t>> order;
        for ( size_t i = 0; i < c.m_rivals.size(); ++i ) order.push_back( { c.m_rivals[i].m_strength + rng.normal() * 0.12f, i } );
        std::sort( order.begin(), order.end(), []( const auto &a, const auto &b ) { return a.first > b.first; } );
        int p = 1;
        for ( const auto &o : order )
        {
            if ( p == place ) ++p;
            c.m_rivals[o.second].m_points += cupPoints( p++ );
        }
        c.m_points += cupPoints( place );
        c.m_total += cupPoints( place );
    }
    else
    {
        if ( place >= 1 && place <= 3 ) ++c.m_medals[place - 1];
        c.m_bonus += medalBonus( ev.m_kind, place );
    }
    // The streaks and the counts.
    if ( place == 1 ) ++c.m_wins;
    if ( place >= 1 && place <= 3 )
    {
        ++c.m_podiums;
        c.m_bestStreak = std::max( c.m_bestStreak, ++c.m_streak );
    }
    else
        c.m_streak = 0;
    // The form: a good place lifts it, a poor one (or a failed race) drops it, and so does a stretch without training.
    const float behind = place > 0 ? static_cast<float>( place - 1 ) / static_cast<float>( field - 1 ) : 1.0f;
    float       form = c.m_form + ( 0.55f - behind ) * 0.18f;
    if ( behind > 0.8f ) form -= 0.04f;
    if ( c.m_trainings == 0 ) form -= 0.01f;
    c.m_form = keep( form, 0.1f, 1.0f );
    // The experience of the discipline's skill.
    const int skill = skillOfDiscipline( ev.m_discipline );
    if ( skill >= 0 )
    {
        const int gain = ( ev.m_kind == CalKindE::CUP ? 8 : 14 ) + ( place == 1 ? 30 : place >= 1 && place <= 3 ? 20 : place >= 1 && place <= 10 ? 10 : 4 );
        c.m_xp[skill] = keep( c.m_xp[skill] + gain, 0, SkillMaxLevel * SkillXpPerLevel );
    }
    c.m_trainings = 0;
    ++c.m_event;
}

void careerTrained( CareerS &c, bool done )
{
    if ( !done || c.m_trainings >= 2 ) return;
    ++c.m_trainings;
    c.m_form = keep( c.m_form + 0.04f, 0.1f, 1.0f );
    const std::vector<CalEventS> cal = careerCalendar( c );
    if ( c.m_event >= 0 && c.m_event < static_cast<int>( cal.size() ) )
    {
        const int skill = skillOfDiscipline( cal[c.m_event].m_discipline );
        if ( skill >= 0 ) c.m_xp[skill] = keep( c.m_xp[skill] + 12, 0, SkillMaxLevel * SkillXpPerLevel );
    }
}

bool careerSeasonOver( const CareerS &c )
{
    return c.m_event >= static_cast<int>( careerCalendar( c ).size() );
}

int careerStanding( const CareerS &c )
{
    int place = 1;
    for ( const CareerRivalS &r : c.m_rivals )
        if ( r.m_points > c.m_points ) ++place;
    return place;
}

int careerRanking( const CareerS &c )
{
    const int mine = c.m_rank / 2 + c.m_points + c.m_bonus;
    int       place = 1;
    for ( const CareerRivalS &r : c.m_rivals )
        if ( r.m_rank / 2 + r.m_points > mine ) ++place;
    return place;
}

void careerEndSeason( CareerS &c )
{
    CareerSeasonS s;
    s.m_year = c.m_season + 1;
    s.m_place = careerStanding( c );
    s.m_points = c.m_points;
    for ( int k = 0; k < 3; ++k ) s.m_medals[k] = c.m_medals[k] - summed( c, [k]( const CareerSeasonS &h ) { return h.m_medals[k]; } );
    s.m_wins = c.m_wins - summed( c, []( const CareerSeasonS &h ) { return h.m_wins; } );
    c.m_history.push_back( s );
    if ( s.m_place == 1 ) ++c.m_cups;
    c.m_bestSeasonPoints = std::max( c.m_bestSeasonPoints, c.m_points );
    // The ranking carries half of what it was, and adds the season (the rivals' the same).
    c.m_rank = c.m_rank / 2 + c.m_points + c.m_bonus;
    for ( CareerRivalS &r : c.m_rivals ) r.m_rank = r.m_rank / 2 + r.m_points;
    c.m_sponsor = 0;
    for ( int k = 0; k < 5; ++k )
        if ( c.m_total >= SponsorAt[k] ) c.m_sponsor = k + 1;
    // The winter break: the form goes back halfway to normal.
    c.m_form = keep( 0.5f * c.m_form + 0.25f, 0.1f, 1.0f );
    ++c.m_season;
    if ( c.m_season >= CareerSeasons )
    {
        c.m_season = CareerSeasons;
        c.m_retired = true;
        c.m_event = 0;
        return;
    }
    startSeason( c );
}

bool careerLookOpen( const CareerS &c, int look )
{
    if ( look < 0 || look >= 8 ) return false;
    if ( look < 2 ) return true;
    if ( look == 7 ) return c.m_cups > 0;
    return c.m_sponsor >= look - 1;
}

const char *sponsorName( int level )
{
    switch ( keep( level, 0, 5 ) )
    {
    case 0: return L( "kein Sponsor", "no sponsor" );
    case 1: return L( "Ausr\xC3\xBC" "ster vor Ort", "Local outfitter" );
    case 2: return L( "Regionalsponsor", "Regional sponsor" );
    case 3: return L( "Nationalsponsor", "National sponsor" );
    case 4: return L( "Ausr\xC3\xBC" "stervertrag", "Equipment deal" );
    default: return L( "Titelsponsor", "Title sponsor" );
    }
}

int sponsorNextAt( const CareerS &c )
{
    return c.m_sponsor >= 5 ? 0 : SponsorAt[c.m_sponsor];
}

std::string careerFile( int slot )
{
    return dataDir() + "/career" + std::to_string( keep( slot, 0, CareerSlots - 1 ) + 1 ) + ".txt";
}

namespace
{

/** @return a path from UTF-8 text */
std::filesystem::path utf8Path( const std::string &s )
{
    return std::filesystem::path( std::u8string( s.begin(), s.end() ) );
}

}   // namespace

std::string careerUtf8( int cp )
{
    std::string s;
    if ( cp < 0x80 )
        s += static_cast<char>( cp );
    else if ( cp < 0x800 )
    {
        s += static_cast<char>( 0xC0 | ( cp >> 6 ) );
        s += static_cast<char>( 0x80 | ( cp & 0x3F ) );
    }
    else
    {
        s += static_cast<char>( 0xE0 | ( cp >> 12 ) );
        s += static_cast<char>( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
        s += static_cast<char>( 0x80 | ( cp & 0x3F ) );
    }
    return s;
}

bool careerNameChar( int cp )
{
    // Latin letters with their accents, digits, space and a few signs; the font has these.
    if ( cp == ' ' || cp == '-' || cp == '.' || cp == '\'' ) return true;
    if ( cp >= '0' && cp <= '9' ) return true;
    if ( ( cp >= 'A' && cp <= 'Z' ) || ( cp >= 'a' && cp <= 'z' ) ) return true;
    return cp >= 0xC0 && cp <= 0x17F && cp != 0xD7 && cp != 0xF7;
}

std::string careerCleanName( const std::string &s )
{
    // Whole UTF-8 characters only, sixteen at most.
    std::string out;
    int         count = 0;
    for ( size_t i = 0; i < s.size() && count < 16; )
    {
        const unsigned char u = static_cast<unsigned char>( s[i] );
        const size_t        len = u < 0x80 ? 1 : ( u >> 5 ) == 6 ? 2 : ( u >> 4 ) == 14 ? 3 : 0;
        if ( len == 0 || i + len > s.size() )
        {
            ++i;
            continue;
        }
        if ( len == 1 && u < 0x20 )
        {
            ++i;
            continue;
        }
        out.append( s, i, len );
        i += len;
        ++count;
    }
    while ( !out.empty() && out.back() == ' ' ) out.pop_back();
    return out;
}

void writeCareer( std::ostream &out, const CareerS &c )
{
    out << "coldgold-career 1 safe\n";
    out << "name=" << careerCleanName( c.m_name ) << "\n";
    out << "nation=" << c.m_nation << "\n";
    out << "female=" << ( c.m_female ? 1 : 0 ) << " look=" << c.m_look << " main=" << c.m_main << " difficulty=" << c.m_difficulty
        << " seed=" << c.m_seed << "\n";
    out << "season=" << c.m_season << " event=" << c.m_event << " retired=" << ( c.m_retired ? 1 : 0 ) << "\n";
    char buf[160];
    std::snprintf( buf, sizeof buf, "form=%.4f xp=%d,%d,%d trainings=%d", c.m_form, c.m_xp[0], c.m_xp[1], c.m_xp[2], c.m_trainings );
    out << buf << "\n";
    out << "points=" << c.m_points << " bonus=" << c.m_bonus << " rank=" << c.m_rank << " total=" << c.m_total << " sponsor=" << c.m_sponsor << "\n";
    out << "starts=" << c.m_starts << " wins=" << c.m_wins << " podiums=" << c.m_podiums << " cups=" << c.m_cups << " medals=" << c.m_medals[0] << ","
        << c.m_medals[1] << "," << c.m_medals[2] << " bestSeason=" << c.m_bestSeasonPoints << " streak=" << c.m_streak << " bestStreak="
        << c.m_bestStreak << "\n";
    for ( const CareerRivalS &r : c.m_rivals )
    {
        std::snprintf( buf, sizeof buf, "%.4f %d %d %s", r.m_strength, r.m_points, r.m_rank, r.m_nation.c_str() );
        out << "rival=" << buf << " " << r.m_name << "\n";
    }
    out << "places=";
    for ( size_t i = 0; i < c.m_places.size(); ++i ) out << ( i ? "," : "" ) << c.m_places[i];
    out << "\n";
    for ( const CareerSeasonS &s : c.m_history )
        out << "history=" << s.m_year << " " << s.m_place << " " << s.m_points << " " << s.m_medals[0] << " " << s.m_medals[1] << " " << s.m_medals[2]
            << " " << s.m_wins << "\n";
    out << "end=1\n";
}

bool readCareer( std::istream &in, CareerS &c )
{
    std::string line;
    if ( !std::getline( in, line ) || line.compare( 0, 15, "coldgold-career" ) != 0 ) return false;
    c = CareerS();
    c.m_used = true;
    c.m_rivals.clear();
    while ( std::getline( in, line ) )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        if ( line.compare( 0, 5, "name=" ) == 0 )
        {
            c.m_name = careerCleanName( line.substr( 5 ) );
            continue;
        }
        if ( line.compare( 0, 7, "nation=" ) == 0 )
        {
            c.m_nation = line.substr( 7, 3 );
            continue;
        }
        if ( line.compare( 0, 6, "rival=" ) == 0 )
        {
            CareerRivalS r;
            char         nation[8] = {};
            int          used = 0;
            if ( std::sscanf( line.c_str() + 6, "%f %d %d %7s %n", &r.m_strength, &r.m_points, &r.m_rank, nation, &used ) >= 4 && used > 0 )
            {
                r.m_nation = nation;
                r.m_name = line.substr( 6 + used );
                r.m_strength = keep( r.m_strength, 0.2f, 1.0f );
                r.m_points = keep( r.m_points, 0, 100000 );
                r.m_rank = keep( r.m_rank, 0, 1000000 );
                if ( c.m_rivals.size() < 10 ) c.m_rivals.push_back( r );
            }
            continue;
        }
        if ( line.compare( 0, 7, "places=" ) == 0 )
        {
            std::istringstream s( line.substr( 7 ) );
            int                p = 0;
            char               comma = 0;
            while ( s >> p )
            {
                c.m_places.push_back( keep( p, 0, 99 ) );
                s >> comma;
            }
            continue;
        }
        if ( line.compare( 0, 8, "history=" ) == 0 )
        {
            CareerSeasonS h;
            if ( std::sscanf( line.c_str() + 8, "%d %d %d %d %d %d %d", &h.m_year, &h.m_place, &h.m_points, &h.m_medals[0], &h.m_medals[1], &h.m_medals[2],
                              &h.m_wins ) == 7 &&
                 c.m_history.size() < static_cast<size_t>( CareerSeasons ) )
                c.m_history.push_back( h );
            continue;
        }
        // Lines of key=value pairs separated by spaces.
        std::istringstream s( line );
        std::string        pair;
        while ( s >> pair )
        {
            const size_t eq = pair.find( '=' );
            if ( eq == std::string::npos ) continue;
            const std::string k = pair.substr( 0, eq ), v = pair.substr( eq + 1 );
            const int         n = std::atoi( v.c_str() );
            if ( k == "female" ) c.m_female = n != 0;
            else if ( k == "look" ) c.m_look = keep( n, 0, 7 );
            else if ( k == "main" ) c.m_main = keep( n, -1, 99 );
            else if ( k == "difficulty" ) c.m_difficulty = keep( n, 0, 2 );
            else if ( k == "seed" ) c.m_seed = static_cast<unsigned>( std::strtoul( v.c_str(), nullptr, 10 ) );
            else if ( k == "season" ) c.m_season = keep( n, 0, CareerSeasons );
            else if ( k == "event" ) c.m_event = keep( n, 0, 99 );
            else if ( k == "retired" ) c.m_retired = n != 0;
            else if ( k == "form" ) c.m_form = keep( static_cast<float>( std::atof( v.c_str() ) ), 0.1f, 1.0f );
            else if ( k == "xp" )
                std::sscanf( v.c_str(), "%d,%d,%d", &c.m_xp[0], &c.m_xp[1], &c.m_xp[2] );
            else if ( k == "trainings" ) c.m_trainings = keep( n, 0, 2 );
            else if ( k == "points" ) c.m_points = keep( n, 0, 100000 );
            else if ( k == "bonus" ) c.m_bonus = keep( n, 0, 100000 );
            else if ( k == "rank" ) c.m_rank = keep( n, 0, 1000000 );
            else if ( k == "total" ) c.m_total = keep( n, 0, 1000000 );
            else if ( k == "sponsor" ) c.m_sponsor = keep( n, 0, 5 );
            else if ( k == "starts" ) c.m_starts = keep( n, 0, 100000 );
            else if ( k == "wins" ) c.m_wins = keep( n, 0, 100000 );
            else if ( k == "podiums" ) c.m_podiums = keep( n, 0, 100000 );
            else if ( k == "cups" ) c.m_cups = keep( n, 0, 100 );
            else if ( k == "medals" )
                std::sscanf( v.c_str(), "%d,%d,%d", &c.m_medals[0], &c.m_medals[1], &c.m_medals[2] );
            else if ( k == "bestSeason" ) c.m_bestSeasonPoints = keep( n, 0, 100000 );
            else if ( k == "streak" ) c.m_streak = keep( n, 0, 1000 );
            else if ( k == "bestStreak" ) c.m_bestStreak = keep( n, 0, 1000 );
        }
    }
    for ( int &x : c.m_xp ) x = keep( x, 0, SkillMaxLevel * SkillXpPerLevel );
    for ( int &m : c.m_medals ) m = keep( m, 0, 1000 );
    if ( c.m_name.empty() ) c.m_name = "Alex";
    // A career with no rivals (a damaged file) gets its field and starts the season again.
    if ( c.m_rivals.size() != 10 )
    {
        c.m_rivals.clear();
        startSeason( c );
    }
    return true;
}

bool careerTextValid( const std::string &text )
{
    if ( text.compare( 0, 15, "coldgold-career" ) != 0 ) return false;
    // A file of this writing says "safe" in its header and ends with a marker; one cut short does not.
    const size_t eol = text.find( '\n' );
    if ( eol == std::string::npos || text.substr( 0, eol ).find( "safe" ) == std::string::npos ) return true;   // the old writing
    size_t end = text.size();
    while ( end > 0 && ( text[end - 1] == '\n' || text[end - 1] == '\r' ) ) --end;
    return end >= 5 && text.compare( end - 5, 5, "end=1" ) == 0;
}

bool loadCareer( int slot, CareerS &c )
{
    // The file, or its backup when it is broken (SafeFile.h).
    std::string text;
    if ( !readSafely( utf8Path( careerFile( slot ) ), text, careerTextValid ) ) return false;
    std::istringstream in( text );
    CareerS            tmp;
    if ( !readCareer( in, tmp ) ) return false;
    c = tmp;
    return true;
}

bool saveCareer( int slot, const CareerS &c )
{
    std::ostringstream out;
    writeCareer( out, c );
    return writeSafely( utf8Path( careerFile( slot ) ), out.str(), careerTextValid );
}

void checkCareer( VerdictS &v )
{
    std::printf( "career:\n" );
    // Three whole careers with made-up results: an all-rounder, a ski jumper, a bobsledder.
    const int mains[3] = { -1, D_JUMP, D_BOB };
    for ( int k = 0; k < 3; ++k )
    {
        CareerS c;
        c.m_main = mains[k];
        c.m_name = "Test";
        c.m_female = k == 1;
        c.m_seed = 100u + static_cast<unsigned>( k );
        c.m_difficulty = k;
        careerBegin( c );
        Rng  rng( 5u + static_cast<unsigned>( k ) );
        int  races = 0, worlds = 0, games = 0, seasonsDone = 0;
        bool limits = true, saved = true, calendar = true;
        while ( !c.m_retired && races < 4000 )
        {
            const std::vector<CalEventS> cal = careerCalendar( c );
            calendar = calendar && !cal.empty() && cal.size() <= 30;
            for ( const CalEventS &e : cal )
            {
                if ( c.m_event == 0 )
                {
                    worlds += e.m_kind == CalKindE::WORLDS ? 1 : 0;
                    games += e.m_kind == CalKindE::GAMES ? 1 : 0;
                }
                calendar = calendar && e.m_place >= 0 && e.m_place < careerPlacesOf( e.m_discipline );
                if ( c.m_main >= 0 ) calendar = calendar && e.m_discipline == c.m_main;
            }
            if ( careerSeasonOver( c ) )
            {
                careerEndSeason( c );
                ++seasonsDone;
                continue;
            }
            // Training between the races (sometimes none), then a place from good to poor.
            for ( int t = 0; t < static_cast<int>( rng.range( 0.0f, 4.0f ) ); ++t ) careerTrained( c, true );
            const int field = 8 + static_cast<int>( rng.range( 0.0f, 8.0f ) );
            const int place = rng.range( 0.0f, 1.0f ) < 0.08f ? 0 : 1 + static_cast<int>( std::pow( rng.range( 0.0f, 1.0f ), 1.6f ) * static_cast<float>( field ) );
            careerResult( c, place, field );
            ++races;
            // Everything in its limits, after every race.
            limits = limits && c.m_form >= 0.1f && c.m_form <= 1.0f && c.m_points >= 0 && c.m_sponsor >= 0 && c.m_sponsor <= 5;
            for ( int s = 0; s < SK_COUNT; ++s ) limits = limits && skillLevel( c, s ) >= 0 && skillLevel( c, s ) <= SkillMaxLevel;
            for ( int d : { D_JUMP, D_DOWNHILL, D_GIANT, D_BIATHLON, D_BOB } )
            {
                const CareerBoostS b = careerBoostFor( c, d );
                limits = limits && b.m_takeoff >= 1.0f && b.m_takeoff <= 1.3001f && b.m_tuckDrag >= 0.92f && b.m_tuckDrag <= 1.0f &&
                         b.m_pulseLimit >= 0.0f && b.m_pulseLimit <= 10.0f;
            }
            // The file in text: written and read, it is the same career.
            if ( races % 7 == 0 )
            {
                std::ostringstream o1;
                writeCareer( o1, c );
                CareerS            back;
                std::istringstream in( o1.str() );
                std::ostringstream o2;
                saved = saved && readCareer( in, back );
                writeCareer( o2, back );
                saved = saved && o1.str() == o2.str();
            }
        }
        const std::string tag = std::string( "career " ) + ( k == 0 ? "all-rounder" : k == 1 ? "jumper" : "bob" ) + ": ";
        v.fail( !c.m_retired || seasonsDone != CareerSeasons, tag + "the ten seasons do not end in retirement", static_cast<float>( seasonsDone ) );
        v.fail( !limits, tag + "form, skills, points or boosts leave their limits", 0.0f );
        v.fail( !saved, tag + "a saved career does not load as it was", 0.0f );
        v.fail( !calendar, tag + "a calendar is empty, too long, or has a place that does not exist", 0.0f );
        v.fail( worlds == 0 || games == 0, tag + "no world championships or no winter games in ten seasons", static_cast<float>( worlds * 100 + games ) );
        v.fail( static_cast<int>( c.m_history.size() ) != CareerSeasons, tag + "history is not ten seasons", static_cast<float>( c.m_history.size() ) );
        int wins = 0;
        for ( const CareerSeasonS &s : c.m_history ) wins += s.m_wins;
        v.fail( wins != c.m_wins, tag + "the seasons' wins do not add up", static_cast<float>( wins ) );
        v.fail( c.m_total < c.m_bestSeasonPoints || c.m_cups > CareerSeasons, tag + "totals", static_cast<float>( c.m_total ) );
        std::printf( "  %s%d races, %d world and %d games races, %d cups, %d medals, sponsor %d, total %d points\n", tag.c_str(), races, worlds, games,
                     c.m_cups, c.m_medals[0] + c.m_medals[1] + c.m_medals[2], c.m_sponsor, c.m_total );
    }
    // A garbled file does not make a career, a name is cut to its limit.
    CareerS            junk;
    std::istringstream bad( "hello\n" );
    v.fail( readCareer( bad, junk ), "career: a stranger's file was read as a career", 0.0f );
    v.fail( careerCleanName( "01234567890123456789" ).size() != 16, "career: a long name is not cut", 0.0f );
}

}   // namespace coldgold
