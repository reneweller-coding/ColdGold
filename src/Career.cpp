/**
 * @file Career.cpp
 * @brief The career's rules: the points of a race, the form, the skills and the training focus, the sponsor, the file, and
 *        the check that plays whole careers. The pool of events and the calendar are in CareerPool.cpp, the rivals, the
 *        headlines and the goals in CareerNews.cpp.
 * @author Rene Weller
 */
#include "Career.h"

#include "Athletes.h"
#include "CareerInternal.h"
#include "Config.h"
#include "Game.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"
#include "SafeFile.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>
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
 * @brief Gives the ten rivals a new season: no points, a little change of strength; and the season's sponsor goals.
 * @param[in,out] c  the career
 */
void startSeason( CareerS &c )
{
    if ( c.m_rivals.empty() )
    {
        const std::vector<AthleteS> field = pickAthletes( c.m_female, CareerRivalCount, c.m_seed * 3u + 1u );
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
    c.m_perfectRun = 0;
    careerMakeGoals( c );
}

/** @return the sum of one field over the finished seasons */
template <typename F>
int summed( const CareerS &c, F field )
{
    int n = 0;
    for ( const CareerSeasonS &s : c.m_history ) n += field( s );
    return n;
}

/** @brief A headline goes into the newspaper (the latest eight stay). */
void printNews( CareerS &c, const NewsS &n )
{
    c.m_news.push_back( n );
    while ( c.m_news.size() > 8 ) c.m_news.erase( c.m_news.begin() );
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

int skillOfDiscipline( int discipline )
{
    switch ( discipline )
    {
    case D_JUMP: return SK_TAKEOFF;
    case D_DOWNHILL:
    case D_GIANT: return SK_TUCK;
    case D_BIATHLON:
    case D_XC_SPRINT:
    case D_SKIMO: return SK_STAMINA;
    case D_SLALOM:
    case D_PARALLEL:
    case D_SKICROSS:
    case D_SNOWBOARDCROSS:
    case D_MOGULS: return SK_EDGE;
    case D_BOB:
    case D_SKELETON:
    case D_LUGE: return SK_START;
    case D_SPEEDSKATE:
    case D_SHORTTRACK:
    case D_FIGURESKATING: return SK_GLIDE;
    case D_AERIALS:
    case D_BIGAIR:
    case D_HALFPIPE:
    case D_SLOPESTYLE: return SK_AIR;
    case D_CURLING:
    case D_EISSTOCK: return SK_TOUCH;
    default: return -1;
    }
}

const char *skillName( int skill )
{
    switch ( skill )
    {
    case SK_TAKEOFF: return L( "Absprung", "Take-off" );
    case SK_TUCK: return L( "Abfahrtshocke", "Tuck" );
    case SK_STAMINA: return L( "Ausdauer", "Stamina" );
    case SK_EDGE: return L( "Kantengriff", "Edge grip" );
    case SK_START: return L( "Startkraft", "Start power" );
    case SK_GLIDE: return L( "Gleitgef\xC3\xBChl", "Glide feel" );
    case SK_AIR: return L( "Luftgef\xC3\xBChl", "Air sense" );
    default: return L( "Fingerspitzen", "Fine touch" );
    }
}

const char *skillEffect( int skill )
{
    switch ( skill )
    {
    case SK_TAKEOFF: return L( "Skispringen: das perfekte Absprungfenster wird breiter", "Ski jumping: the perfect take-off window gets wider" );
    case SK_TUCK: return L( "Abfahrt, Riesenslalom: die Hocke bremst weniger", "Downhill, giant slalom: the tuck drags less" );
    case SK_STAMINA: return L( "Biathlon: die Beine werden sp\xC3\xA4ter sauer; Sprint, Skibergsteigen: weitere Zeitfenster", "Biathlon: the legs go sour later; sprint, ski mountaineering: wider timing windows" );
    case SK_EDGE: return L( "Slalom, Parallel, Skicross, Buckelpiste: weitere Zeitfenster", "Slalom, parallel, ski cross, moguls: wider timing windows" );
    case SK_START: return L( "Bob, Skeleton, Rodeln: weitere Zeitfenster", "Bob, skeleton, luge: wider timing windows" );
    case SK_GLIDE: return L( "Eisschnelllauf, Shorttrack: weitere Zeitfenster", "Speed skating, short track: wider timing windows" );
    case SK_AIR: return L( "Aerials, Big Air, Halfpipe: weitere Zeitfenster", "Aerials, big air, halfpipe: wider timing windows" );
    default: return L( "Curling, Eisstock: weitere Zeitfenster", "Curling, Eisstock: wider timing windows" );
    }
}

int skillLevel( const CareerS &c, int skill )
{
    if ( skill < 0 || skill >= SK_COUNT ) return 0;
    return keep( c.m_xp[skill] / SkillXpPerLevel, 0, SkillMaxLevel );
}

std::vector<int> careerSkillsShown( const CareerS &c )
{
    std::vector<int> out;
    auto             add = [&]( int skill )
    {
        if ( skill >= 0 && std::find( out.begin(), out.end(), skill ) == out.end() ) out.push_back( skill );
    };
    if ( c.m_main >= 0 ) add( skillOfDiscipline( c.m_main ) );
    for ( int s : c.m_sides ) add( skillOfDiscipline( s ) );
    add( c.m_focus );
    const std::vector<CalEventS> cal = careerCalendar( c );
    if ( c.m_event >= 0 && c.m_event < static_cast<int>( cal.size() ) ) add( skillOfDiscipline( cal[static_cast<size_t>( c.m_event )].m_discipline ) );
    // An all-rounder with little to show: the two skills furthest on.
    std::vector<int> byXp;
    for ( int k = 0; k < SK_COUNT; ++k ) byXp.push_back( k );
    std::sort( byXp.begin(), byXp.end(), [&]( int a, int b ) { return c.m_xp[a] > c.m_xp[b]; } );
    for ( size_t i = 0; i < byXp.size() && out.size() < 4; ++i )
        if ( c.m_xp[byXp[i]] > 0 ) add( byXp[i] );
    if ( out.size() > 4 ) out.resize( 4 );
    return out;
}

CareerBoostS careerBoostFor( const CareerS &c, int discipline )
{
    CareerBoostS b;
    const int    skill = skillOfDiscipline( discipline );
    if ( skill < 0 ) return b;
    // The form scales what the skill gives: a bad day takes a quarter off, a very good one adds a quarter.
    const float level = static_cast<float>( skillLevel( c, skill ) );
    const float form = 0.75f + 0.5f * keep( c.m_form, 0.1f, 1.0f );
    const float wider = 1.0f + std::min( 0.30f, 0.035f * level * form );
    switch ( skill )
    {
    case SK_TAKEOFF: b.m_takeoff = wider; break;
    case SK_TUCK: b.m_tuckDrag = 1.0f - std::min( 0.08f, 0.011f * level * form ); break;
    case SK_STAMINA:
        if ( discipline == D_BIATHLON )
            b.m_pulseLimit = std::min( 10.0f, 1.3f * level * form );
        else
            b.m_cueWindow = wider;
        break;
    default: b.m_cueWindow = wider; break;
    }
    return b;
}

void careerBegin( CareerS &c )
{
    c.m_used = true;
    c.m_season = 0;
    c.m_calVersion = 4;
    c.m_form = 0.5f;
    c.m_rivals.clear();
    c.m_history.clear();
    c.m_news.clear();
    // Side sports: no doubles, not the main sport, at most two.
    std::vector<int> sides;
    for ( int s : c.m_sides )
        if ( s != c.m_main && skillOfDiscipline( s ) >= 0 && std::find( sides.begin(), sides.end(), s ) == sides.end() && static_cast<int>( sides.size() ) < CareerMaxSides )
            sides.push_back( s );
    c.m_sides = c.m_main < 0 ? std::vector<int>() : sides;
    startSeason( c );
}

void careerResult( CareerS &c, int place, int field, int perfectEnd, bool perfectAll )
{
    const std::vector<CalEventS> cal = careerCalendar( c );
    if ( c.m_event < 0 || c.m_event >= static_cast<int>( cal.size() ) ) return;
    const CalEventS &ev = cal[static_cast<size_t>( c.m_event )];
    place = place > 0 ? place : 0;
    field = std::max( field, 2 );
    const int standingBefore = careerStanding( c );
    c.m_places.push_back( place );
    ++c.m_starts;
    // The rivals' places (the ten and the strangers round them, the player where he finished) and the head-to-head.
    std::vector<int> rivalPlace;
    careerPlaceRivals( c, ev, c.m_event, place, field, rivalPlace );
    if ( ev.m_kind == CalKindE::CUP )
    {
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
    // The experience of the discipline's skill, and of the training camp's focus.
    const int skill = skillOfDiscipline( ev.m_discipline );
    if ( skill >= 0 )
    {
        const int gain = ( ev.m_kind == CalKindE::CUP ? 8 : 14 ) + ( place == 1 ? 30 : place >= 1 && place <= 3 ? 20 : place >= 1 && place <= 10 ? 10 : 4 );
        c.m_xp[skill] = keep( c.m_xp[skill] + gain, 0, SkillMaxLevel * SkillXpPerLevel );
    }
    if ( c.m_focus >= 0 && c.m_focus < SK_COUNT ) c.m_xp[c.m_focus] = keep( c.m_xp[c.m_focus] + 16, 0, SkillMaxLevel * SkillXpPerLevel );
    // The sponsors' goals, then what the newspaper makes of it.
    careerUpdateGoals( c, ev, place, rivalPlace, perfectEnd, perfectAll );
    const bool tookLead = ev.m_kind == CalKindE::CUP && standingBefore != 1 && careerStanding( c ) == 1 && c.m_event >= 2;
    NewsS      news = careerChooseNews( c, ev, place, tookLead, rivalPlace );
    c.m_last.m_news = news;
    printNews( c, news );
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
        const int skill = skillOfDiscipline( cal[static_cast<size_t>( c.m_event )].m_discipline );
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
    NewsS end;
    end.m_kind = NEWS_SEASON;
    end.m_extra = s.m_place;
    end.m_season = c.m_season;
    end.m_discipline = c.m_main >= 0 ? c.m_main : D_JUMP;
    printNews( c, end );
    // The ranking carries half of what it was, and adds the season (the rivals' the same).
    c.m_rank = c.m_rank / 2 + c.m_points + c.m_bonus;
    for ( CareerRivalS &r : c.m_rivals ) r.m_rank = r.m_rank / 2 + r.m_points;
    c.m_sponsor = 0;
    for ( int k = 0; k < 5; ++k )
        if ( c.m_total >= SponsorAt[k] ) c.m_sponsor = k + 1;
    // The winter break: the form goes back halfway to normal.
    c.m_form = keep( 0.5f * c.m_form + 0.25f, 0.1f, 1.0f );
    c.m_last = CareerLastS();
    ++c.m_season;
    if ( c.m_season >= CareerSeasons )
    {
        c.m_season = CareerSeasons;
        c.m_retired = true;
        c.m_event = 0;
        c.m_goals.clear();
        return;
    }
    startSeason( c );
    careerMakeCamp( c );   // the camp between the seasons
}

bool careerLookOpen( const CareerS &c, int look )
{
    if ( look < 0 || look >= DesignCount ) return false;
    if ( look < 2 ) return true;
    if ( look == 7 ) return c.m_cups > 0;
    if ( look >= 8 ) return ( c.m_goalLooks & ( 1 << ( look - 8 ) ) ) != 0;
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
    out << "coldgold-career 2 safe\n";
    out << "name=" << careerCleanName( c.m_name ) << "\n";
    out << "nation=" << c.m_nation << "\n";
    out << "female=" << ( c.m_female ? 1 : 0 ) << " look=" << c.m_look << " main=" << c.m_main << " difficulty=" << c.m_difficulty
        << " seed=" << c.m_seed << "\n";
    out << "calver=" << c.m_calVersion << " focus=" << c.m_focus << " perfectRun=" << c.m_perfectRun << " goalLooks=" << c.m_goalLooks
        << " goalsDone=" << c.m_goalsDone << " wax=" << c.m_wax << "\n";
    const CampS &camp = c.m_camp;
    out << "camp=" << camp.m_season << "," << camp.m_name;
    for ( int k = 0; k < CampDrills; ++k ) out << "," << camp.m_drill[k];
    for ( int k = 0; k < CampDrills; ++k ) out << "," << camp.m_result[k];
    out << "\n";
    out << "sides=";
    for ( size_t i = 0; i < c.m_sides.size(); ++i ) out << ( i ? "," : "" ) << c.m_sides[i];
    out << "\n";
    out << "season=" << c.m_season << " event=" << c.m_event << " retired=" << ( c.m_retired ? 1 : 0 ) << "\n";
    char buf[200];
    std::snprintf( buf, sizeof buf, "form=%.4f trainings=%d", c.m_form, c.m_trainings );
    out << buf << "\n";
    out << "xp=";
    for ( int k = 0; k < SK_COUNT; ++k ) out << ( k ? "," : "" ) << c.m_xp[k];
    out << "\n";
    out << "points=" << c.m_points << " bonus=" << c.m_bonus << " rank=" << c.m_rank << " total=" << c.m_total << " sponsor=" << c.m_sponsor << "\n";
    out << "starts=" << c.m_starts << " wins=" << c.m_wins << " podiums=" << c.m_podiums << " cups=" << c.m_cups << " medals=" << c.m_medals[0] << ","
        << c.m_medals[1] << "," << c.m_medals[2] << " bestSeason=" << c.m_bestSeasonPoints << " streak=" << c.m_streak << " bestStreak="
        << c.m_bestStreak << "\n";
    for ( const CareerRivalS &r : c.m_rivals )
    {
        std::snprintf( buf, sizeof buf, "%.4f %d %d %s", r.m_strength, r.m_points, r.m_rank, r.m_nation.c_str() );
        out << "rival=" << buf << " " << r.m_name << "\n";
    }
    out << "h2h=";
    for ( size_t i = 0; i < c.m_rivals.size(); ++i ) out << ( i ? ";" : "" ) << c.m_rivals[i].m_beat << "," << c.m_rivals[i].m_lost;
    out << "\n";
    out << "places=";
    for ( size_t i = 0; i < c.m_places.size(); ++i ) out << ( i ? "," : "" ) << c.m_places[i];
    out << "\n";
    for ( const CareerSeasonS &s : c.m_history )
        out << "history=" << s.m_year << " " << s.m_place << " " << s.m_points << " " << s.m_medals[0] << " " << s.m_medals[1] << " " << s.m_medals[2]
            << " " << s.m_wins << "\n";
    for ( const GoalS &g : c.m_goals )
        out << "goal=" << g.m_kind << "," << g.m_discipline << "," << g.m_target << "," << g.m_param << "," << g.m_progress << "," << ( g.m_done ? 1 : 0 ) << "\n";
    for ( const NewsS &n : c.m_news )
        out << "news=" << n.m_kind << "," << n.m_discipline << "," << n.m_place << "," << n.m_result << "," << n.m_rival << "," << n.m_extra << "," << n.m_season
            << "\n";
    out << "end=1\n";
}

bool readCareer( std::istream &in, CareerS &c )
{
    std::string line;
    if ( !std::getline( in, line ) || line.compare( 0, 15, "coldgold-career" ) != 0 ) return false;
    c = CareerS();
    c.m_used = true;
    c.m_rivals.clear();
    c.m_calVersion = 1;   // a file without "calver" is of the old writing: it keeps its old calendar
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
        if ( line.compare( 0, 6, "sides=" ) == 0 )
        {
            std::istringstream s( line.substr( 6 ) );
            int                d = 0;
            char               comma = 0;
            while ( s >> d )
            {
                if ( d >= 0 && d < 40 && c.m_sides.size() < static_cast<size_t>( CareerMaxSides ) ) c.m_sides.push_back( d );
                s >> comma;
            }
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
                r.m_name = line.substr( 6 + static_cast<size_t>( used ) );
                r.m_strength = keep( r.m_strength, 0.2f, 1.0f );
                r.m_points = keep( r.m_points, 0, 100000 );
                r.m_rank = keep( r.m_rank, 0, 1000000 );
                if ( c.m_rivals.size() < static_cast<size_t>( CareerRivalCount ) ) c.m_rivals.push_back( r );
            }
            continue;
        }
        if ( line.compare( 0, 4, "h2h=" ) == 0 )
        {
            // The head-to-head of the rivals in their order: "beat,lost;beat,lost;..." (read after the rivals).
            std::istringstream s( line.substr( 4 ) );
            std::string        item;
            size_t             i = 0;
            while ( std::getline( s, item, ';' ) && i < c.m_rivals.size() )
            {
                int a = 0, b = 0;
                if ( std::sscanf( item.c_str(), "%d,%d", &a, &b ) == 2 )
                {
                    c.m_rivals[i].m_beat = keep( a, 0, 100000 );
                    c.m_rivals[i].m_lost = keep( b, 0, 100000 );
                }
                ++i;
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
        if ( line.compare( 0, 5, "goal=" ) == 0 )
        {
            GoalS g;
            int   done = 0;
            if ( std::sscanf( line.c_str() + 5, "%d,%d,%d,%d,%d,%d", &g.m_kind, &g.m_discipline, &g.m_target, &g.m_param, &g.m_progress, &done ) == 6 && c.m_goals.size() < 6 )
            {
                g.m_kind = keep( g.m_kind, 0, GOAL_KINDS - 1 );
                g.m_discipline = keep( g.m_discipline, 0, 99 );
                g.m_target = keep( g.m_target, 1, 99 );
                g.m_param = keep( g.m_param, 0, CareerRivalCount - 1 );
                g.m_progress = keep( g.m_progress, 0, 999 );
                g.m_done = done != 0;
                c.m_goals.push_back( g );
            }
            continue;
        }
        if ( line.compare( 0, 5, "camp=" ) == 0 )
        {
            // The training camp: its season, its name, the three drills' sports and their good tries (a file of before the
            // camps has none: no camp is open).
            CampS camp;
            int   n[2 + 2 * CampDrills] = {};
            if ( std::sscanf( line.c_str() + 5, "%d,%d,%d,%d,%d,%d,%d,%d", &n[0], &n[1], &n[2], &n[3], &n[4], &n[5], &n[6], &n[7] ) == 2 + 2 * CampDrills )
            {
                camp.m_season = keep( n[0], -1, CareerSeasons );
                camp.m_name = keep( n[1], 0, CampNames - 1 );
                for ( int k = 0; k < CampDrills; ++k )
                {
                    camp.m_drill[k] = n[2 + k] >= 0 && skillOfDiscipline( n[2 + k] ) >= 0 ? keep( n[2 + k], 0, 99 ) : -1;
                    camp.m_result[k] = camp.m_drill[k] >= 0 ? keep( n[2 + CampDrills + k], -1, 10 ) : -1;
                }
                c.m_camp = camp;
            }
            continue;
        }
        if ( line.compare( 0, 5, "news=" ) == 0 )
        {
            NewsS n;
            if ( std::sscanf( line.c_str() + 5, "%d,%d,%d,%d,%d,%d,%d", &n.m_kind, &n.m_discipline, &n.m_place, &n.m_result, &n.m_rival, &n.m_extra, &n.m_season ) == 7 &&
                 c.m_news.size() < 8 )
            {
                n.m_kind = keep( n.m_kind, 0, NEWS_KINDS - 1 );
                n.m_discipline = keep( n.m_discipline, 0, 99 );
                n.m_place = keep( n.m_place, 0, 999 );
                n.m_result = keep( n.m_result, 0, 99 );
                n.m_rival = keep( n.m_rival, -1, CareerRivalCount - 1 );
                c.m_news.push_back( n );
            }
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
            else if ( k == "look" ) c.m_look = keep( n, 0, DesignCount - 1 );
            else if ( k == "main" ) c.m_main = keep( n, -1, 99 );
            else if ( k == "difficulty" ) c.m_difficulty = keep( n, 0, 2 );
            else if ( k == "seed" ) c.m_seed = static_cast<unsigned>( std::strtoul( v.c_str(), nullptr, 10 ) );
            else if ( k == "calver" ) c.m_calVersion = keep( n, 1, 4 );
            else if ( k == "focus" ) c.m_focus = keep( n, -1, SK_COUNT - 1 );
            else if ( k == "perfectRun" ) c.m_perfectRun = keep( n, 0, 999 );
            else if ( k == "goalLooks" ) c.m_goalLooks = keep( n, 0, 15 );
            else if ( k == "goalsDone" ) c.m_goalsDone = keep( n, 0, 10000 );
            else if ( k == "wax" ) c.m_wax = keep( n, 0, WAX_COUNT - 1 );
            else if ( k == "season" ) c.m_season = keep( n, 0, CareerSeasons );
            else if ( k == "event" ) c.m_event = keep( n, 0, 99 );
            else if ( k == "retired" ) c.m_retired = n != 0;
            else if ( k == "form" ) c.m_form = keep( static_cast<float>( std::atof( v.c_str() ) ), 0.1f, 1.0f );
            else if ( k == "xp" )
            {
                // Eight numbers; a file of the old writing has the first three only.
                std::istringstream xs( v );
                int                x = 0;
                char               comma = 0;
                for ( int i = 0; i < SK_COUNT && ( xs >> x ); ++i )
                {
                    c.m_xp[i] = x;
                    xs >> comma;
                }
            }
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
    const bool noRivals = c.m_rivals.size() != static_cast<size_t>( CareerRivalCount );
    if ( noRivals )
    {
        c.m_rivals.clear();
        startSeason( c );
    }
    else if ( c.m_goals.empty() && !c.m_retired )
        careerMakeGoals( c );   // a file of before the goals: this season's get made now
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

namespace
{

/** @brief A career of the old writing (before the pool, the goals and the head-to-head), as it was kept on disk. */
const char *const OldFile =
    "coldgold-career 1 safe\n"
    "name=Mara Lindner\n"
    "nation=AUT\n"
    "female=1 look=1 main=-1 difficulty=1 seed=21\n"
    "season=2 event=3 retired=0\n"
    "form=0.6100 xp=310,90,45 trainings=1\n"
    "points=420 bonus=150 rank=900 total=1500 sponsor=3\n"
    "starts=30 wins=4 podiums=9 cups=1 medals=1,0,2 bestSeason=700 streak=2 bestStreak=3\n"
    "rival=0.4500 300 800 NOR Ida Berg\n"
    "rival=0.5000 280 700 SUI Lara Keller\n"
    "rival=0.5500 260 600 POL Zofia Nowak\n"
    "rival=0.6000 240 500 FIN Emma Laine\n"
    "rival=0.6500 220 400 JPN Yuki Sato\n"
    "rival=0.7000 200 300 SLO Nika Kos\n"
    "rival=0.7500 180 200 GER Lena Weber\n"
    "rival=0.8000 160 100 AUT Anna Huber\n"
    "rival=0.8500 140 90 NOR Sara Dahl\n"
    "rival=0.9000 120 80 SUI Sina Meier\n"
    "places=3,1,5\n"
    "history=1 4 650 0 0 1 2\n"
    "history=2 2 700 1 0 1 2\n"
    "end=1\n";

/** @return the player's place list of a calendar's events kept in range (every place of every event must exist) */
bool calendarInRange( const std::vector<CalEventS> &cal )
{
    for ( const CalEventS &e : cal )
    {
        if ( skillOfDiscipline( e.m_discipline ) < 0 ) return false;
        if ( e.m_discipline == D_JUMP && e.m_place >= TeamJumpFlag )
        {
            if ( e.m_place - TeamJumpFlag >= careerPlacesOf( D_JUMP ) ) return false;
            continue;
        }
        if ( e.m_place < 0 || e.m_place >= careerPlacesOf( e.m_discipline ) ) return false;
        if ( careerPlaceName( e.m_discipline, e.m_place ).empty() ) return false;
    }
    return true;
}

}   // namespace

void checkCareer( VerdictS &v )
{
    std::printf( "career:\n" );
    // Four whole careers with made-up results: an all-rounder, a ski jumper with two side sports, a bobsledder, a sprinter.
    const int mains[4] = { -1, D_JUMP, D_BOB, D_XC_SPRINT };
    for ( int k = 0; k < 4; ++k )
    {
        CareerS c;
        c.m_main = mains[k];
        c.m_name = "Test";
        c.m_female = k == 1;
        c.m_seed = 100u + static_cast<unsigned>( k );
        c.m_difficulty = k % 3;
        if ( k == 1 ) c.m_sides = { D_BIGAIR, D_SKIMO };
        careerBegin( c );
        Rng  rng( 5u + static_cast<unsigned>( k ) );
        int  races = 0, worlds = 0, games = 0, seasonsDone = 0, newsMade = 0, rivalRows = 0, teamEvents = 0;
        bool limits = true, saved = true, calendar = true, travelled = true, results = true;
        std::set<int> seen;
        while ( !c.m_retired && races < 4000 )
        {
            const std::vector<CalEventS> cal = careerCalendar( c );
            calendar = calendar && !cal.empty() && cal.size() <= 30 && calendarInRange( cal );
            for ( const CalEventS &e : cal )
            {
                if ( c.m_event == 0 )
                {
                    worlds += e.m_kind == CalKindE::WORLDS ? 1 : 0;
                    games += e.m_kind == CalKindE::GAMES ? 1 : 0;
                    teamEvents += careerIsTeamPlace( e.m_discipline, e.m_place ) ? 1 : 0;
                    seen.insert( e.m_discipline );
                }
            }
            // The cup races of a season travel: the nations come one after the other (no nation twice with another between).
            if ( c.m_event == 0 )
            {
                std::vector<std::string> run;
                for ( const CalEventS &e : cal )
                {
                    if ( e.m_kind != CalKindE::CUP ) continue;
                    const std::string n = careerPlaceNation( e.m_discipline, e.m_place );
                    if ( run.empty() || run.back() != n ) run.push_back( n );
                }
                std::set<std::string> distinct( run.begin(), run.end() );
                travelled = travelled && run.size() == distinct.size();
            }
            if ( careerSeasonOver( c ) )
            {
                careerEndSeason( c );
                ++seasonsDone;
                continue;
            }
            // Training between the races (sometimes none), a focus now and then, then a place from good to poor.
            for ( int t = 0; t < static_cast<int>( rng.range( 0.0f, 4.0f ) ); ++t ) careerTrained( c, true );
            c.m_focus = races % 5 == 0 ? static_cast<int>( rng.range( 0.0f, static_cast<float>( SK_COUNT ) ) ) : c.m_focus;
            const int field = 12 + static_cast<int>( rng.range( 0.0f, 20.0f ) );
            const int place = rng.range( 0.0f, 1.0f ) < 0.08f ? 0 : 1 + static_cast<int>( std::pow( rng.range( 0.0f, 1.0f ), 1.6f ) * static_cast<float>( field ) );
            careerResult( c, place, field, races % 3, races % 4 == 0 );
            ++races;
            // The table of the event: ten rows and the player's own, a rival in it; a headline for it.
            const CareerLastS &last = c.m_last;
            bool               hasRival = false, hasMe = false;
            for ( const ResultRowS &r : last.m_rows )
            {
                hasRival = hasRival || r.m_rival >= 0;
                hasMe = hasMe || r.m_me;
                rivalRows += r.m_rival >= 0 ? 1 : 0;
            }
            results = results && last.m_valid && hasRival && hasMe && last.m_rows.size() >= 10 && last.m_rows.size() <= 11 && !careerHeadline( c, last.m_news ).empty() &&
                      careerSportRivals( c, last.m_news.m_discipline ).size() == 3;
            ++newsMade;
            // Everything in its limits, after every race.
            limits = limits && c.m_form >= 0.1f && c.m_form <= 1.0f && c.m_points >= 0 && c.m_sponsor >= 0 && c.m_sponsor <= 5 && c.m_news.size() <= 8;
            for ( int s = 0; s < SK_COUNT; ++s ) limits = limits && skillLevel( c, s ) >= 0 && skillLevel( c, s ) <= SkillMaxLevel;
            for ( int d : careerSports() )
            {
                const CareerBoostS b = careerBoostFor( c, d );
                limits = limits && b.m_takeoff >= 1.0f && b.m_takeoff <= 1.3001f && b.m_tuckDrag >= 0.92f && b.m_tuckDrag <= 1.0f && b.m_pulseLimit >= 0.0f &&
                         b.m_pulseLimit <= 10.0f && b.m_cueWindow >= 1.0f && b.m_cueWindow <= 1.3001f;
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
                saved = saved && o1.str() == o2.str() && careerTextValid( o1.str() ) && back.m_goals.size() == c.m_goals.size() && back.m_news.size() == c.m_news.size();
            }
        }
        const std::string tag = std::string( "career " ) + ( k == 0 ? "all-rounder" : k == 1 ? "jumper" : k == 2 ? "bob" : "sprinter" ) + ": ";
        v.fail( !c.m_retired || seasonsDone != CareerSeasons, tag + "the ten seasons do not end in retirement", static_cast<float>( seasonsDone ) );
        v.fail( !limits, tag + "form, skills, points or boosts leave their limits", 0.0f );
        v.fail( !saved, tag + "a saved career does not load as it was", 0.0f );
        v.fail( !calendar, tag + "a calendar is empty, too long, or has a place that does not exist", 0.0f );
        v.fail( !travelled, tag + "a season's cup races do not travel from nation to nation", 0.0f );
        v.fail( !results, tag + "an event's result table has no rival or no player, or a headline is empty", static_cast<float>( rivalRows ) );
        v.fail( worlds == 0 || games == 0, tag + "no world championships or no winter games in ten seasons", static_cast<float>( worlds * 100 + games ) );
        v.fail( static_cast<int>( c.m_history.size() ) != CareerSeasons, tag + "history is not ten seasons", static_cast<float>( c.m_history.size() ) );
        int wins = 0;
        for ( const CareerSeasonS &s : c.m_history ) wins += s.m_wins;
        v.fail( wins != c.m_wins, tag + "the seasons' wins do not add up", static_cast<float>( wins ) );
        v.fail( c.m_total < c.m_bestSeasonPoints || c.m_cups > CareerSeasons, tag + "totals", static_cast<float>( c.m_total ) );
        // The head-to-head: every event counts for every rival, as a win or a loss.
        int duels = 0;
        for ( const CareerRivalS &r : c.m_rivals ) duels += r.m_beat + r.m_lost;
        v.fail( duels != c.m_starts * CareerRivalCount, tag + "the head-to-head does not add up", static_cast<float>( duels ) );
        // Every discipline comes round: a season's sports across ten seasons (an all-rounder's all twenty; a specialist's own).
        if ( k == 0 ) v.fail( static_cast<int>( seen.size() ) != static_cast<int>( careerSports().size() ), tag + "ten seasons do not cover every discipline", static_cast<float>( seen.size() ) );
        if ( k == 0 ) v.fail( teamEvents < 10, tag + "the team formats are missing in the calendars", static_cast<float>( teamEvents ) );
        if ( k > 0 ) v.fail( !seen.count( c.m_main ), tag + "the main sport is missing in the calendars", 0.0f );
        if ( k == 1 ) v.fail( !seen.count( D_BIGAIR ) || !seen.count( D_SKIMO ), tag + "a side sport is missing in the calendars", 0.0f );
        std::printf( "  %s%d races, %d world and %d games races, %d sports, %d team events, %d cups, %d medals, sponsor %d, total %d points, %d rival rows\n", tag.c_str(), races,
                     worlds, games, static_cast<int>( seen.size() ), teamEvents, c.m_cups, c.m_medals[0] + c.m_medals[1] + c.m_medals[2], c.m_sponsor, c.m_total, rivalRows );
    }
    // The sponsors' goals can be reached: a career that wins everything reaches the first four rewards in its first seasons,
    // each unlocking its look; one that finishes last reaches none of the place goals.
    {
        CareerS c;
        c.m_main = D_JUMP;
        c.m_seed = 7u;
        c.m_difficulty = 1;
        c.m_name = "Winner";
        careerBegin( c );
        int goalsMade = static_cast<int>( c.m_goals.size() ), kinds = 0;
        for ( int season = 0; season < 3; ++season )
        {
            for ( const GoalS &g : c.m_goals ) kinds |= 1 << g.m_kind;
            while ( !careerSeasonOver( c ) ) careerResult( c, 1, 20, 3, true );
            bool allDone = !c.m_goals.empty();
            for ( const GoalS &g : c.m_goals ) allDone = allDone && g.m_done;
            v.fail( !allDone, "career goals: a season of wins does not reach every goal", static_cast<float>( season ) );
            careerEndSeason( c );
            goalsMade += static_cast<int>( c.m_goals.size() );
        }
        v.fail( c.m_goalsDone < 6, "career goals: the goals reached are not counted", static_cast<float>( c.m_goalsDone ) );
        v.fail( !careerLookOpen( c, 8 ) || !careerLookOpen( c, 11 ), "career goals: the first four goals do not unlock their looks", static_cast<float>( c.m_goalLooks ) );
        v.fail( goalsMade < 9, "career goals: a season does not have three goals", static_cast<float>( goalsMade ) );
        std::printf( "  goals: %d made, %d reached, looks %d, kinds %d\n", goalsMade, c.m_goalsDone, c.m_goalLooks, kinds );
        CareerS last;
        last.m_main = -1;
        last.m_seed = 9u;
        careerBegin( last );
        while ( !careerSeasonOver( last ) ) careerResult( last, 30, 30, 0, false );
        bool placeGoalDone = false;
        for ( const GoalS &g : last.m_goals ) placeGoalDone = placeGoalDone || ( g.m_kind == GOAL_PLACE && g.m_done );
        v.fail( placeGoalDone, "career goals: a season of last places reaches a place goal", 0.0f );
    }
    // A file of the old writing still loads (its calendar stays the old one), is brought up to date when saved, and loads again.
    {
        std::istringstream in( OldFile );
        CareerS            old;
        const bool         ok = readCareer( in, old );
        v.fail( !ok || old.m_name != "Mara Lindner" || old.m_calVersion != 1 || old.m_rivals.size() != 10 || old.m_xp[0] != 310 || old.m_xp[3] != 0 || old.m_season != 2 ||
                    old.m_event != 3 || old.m_places.size() != 3 || old.m_history.size() != 2 || old.m_goals.empty(),
                "career: a file of the old writing does not load as it was", 0.0f );
        v.fail( careerCalendar( old ).size() != 14u || !calendarInRange( careerCalendar( old ) ), "career: the old calendar is not the old one", 0.0f );
        std::ostringstream out;
        writeCareer( out, old );
        std::istringstream again( out.str() );
        CareerS            news;
        v.fail( !readCareer( again, news ) || news.m_calVersion != 1 || news.m_xp[0] != 310 || news.m_rivals[3].m_name != "Emma Laine" || !careerTextValid( out.str() ),
                "career: an old file saved anew does not load again", 0.0f );
        // It plays on: a race, the head-to-head starts.
        careerResult( old, 2, 14, 0, false );
        v.fail( old.m_event != 4 || old.m_news.empty() || old.m_last.m_rows.empty(), "career: an old career does not play on", 0.0f );
        // A file cut short is not whole.
        const std::string cut = out.str().substr( 0, out.str().size() - 8 );
        v.fail( careerTextValid( cut ) || !careerTextValid( OldFile ), "career: a cut file is taken for whole", 0.0f );
        std::printf( "  old file: loaded, %zu events in its calendar, played on\n", careerCalendar( old ).size() );
    }
    // The material: every wax suits some race's snow, the right one helps and a poor one costs (a little), the snow follows
    // the weather (a floodlit night is colder than snowfall); a wax and a camp are kept in the file.
    {
        int   bestCount[WAX_COUNT] = {}, races = 0;
        float nightCold = 0.0f, snowfallCold = 0.0f;
        int   nights = 0, snowfalls = 0;
        bool  snowSane = true;
        for ( int d : careerSports() )
        {
            if ( !careerWaxSport( d ) ) continue;
            for ( int place : careerRacePlaces( d ) )
                for ( unsigned seed = 1u; seed < 40u; seed += 3u )
                {
                    const SnowS snow = careerSnowOf( d, place, seed * 7919u + 13u );
                    snowSane = snowSane && snow.m_temp > -20.0f && snow.m_temp < 2.0f && snow.m_best >= 0 && snow.m_best < WAX_COUNT;
                    ++bestCount[snow.m_best];
                    ++races;
                    if ( snow.m_weather == W_NIGHT ) nightCold += snow.m_temp, ++nights;
                    if ( snow.m_weather == W_SNOW ) snowfallCold += snow.m_temp, ++snowfalls;
                }
        }
        bool everyWax = true;
        for ( int w = 0; w < WAX_COUNT; ++w ) everyWax = everyWax && bestCount[w] > races / 50;
        v.fail( !snowSane, "career wax: a race's snow is out of its range", 0.0f );
        v.fail( !everyWax, "career wax: a wax never suits a race (or nearly never)", static_cast<float>( races ) );
        v.fail( nights == 0 || snowfalls == 0 || nightCold / static_cast<float>( nights ) > snowfallCold / static_cast<float>( snowfalls ) - 5.0f,
                "career wax: the floodlit nights are not colder than the snowfalls", 0.0f );
        const bool fits = careerWaxFit( WAX_COLD, WAX_COLD ) == 2 && careerWaxFit( WAX_UNIVERSAL, WAX_COLD ) == 1 && careerWaxFit( WAX_WET, WAX_COLD ) == 0 &&
                          careerWaxPercent( 2 ) > 0.0f && careerWaxPercent( 0 ) < 0.0f && careerWaxPercent( 1 ) == 0.0f && careerWaxGlide( 2 ) < 1.0f &&
                          careerWaxGlide( 0 ) > 1.0f && careerWaxGlide( 2 ) > 0.9f && careerWaxGlide( 0 ) < 1.1f;
        v.fail( !fits, "career wax: the right wax does not help a little, or a poor one does not cost a little", 0.0f );
        const LangE lang = language();
        bool        lines = true;
        for ( LangE l : { LangE::DE, LangE::EN } )
        {
            setLanguage( l );
            for ( int f = 0; f <= 2; ++f ) lines = lines && !careerWaxLine( f ).empty();
            for ( int w = 0; w < WAX_COUNT; ++w ) lines = lines && waxName( w )[0] != 0;
            for ( int k = 0; k < CampNames; ++k ) lines = lines && campName( k )[0] != 0;
        }
        setLanguage( lang );
        setLanguage( LangE::DE );
        lines = lines && careerWaxLine( 2 ).find( "+0,4" ) != std::string::npos;
        setLanguage( lang );
        v.fail( !lines, "career wax: a wax, a camp or the result's line has no text in one language", 0.0f );
        std::printf( "  wax: %d races, best kalt/universal/warm/nass %d/%d/%d/%d, night %.1f, snowfall %.1f degrees\n", races, bestCount[0], bestCount[1], bestCount[2],
                     bestCount[3], static_cast<double>( nightCold / static_cast<float>( std::max( nights, 1 ) ) ),
                     static_cast<double>( snowfallCold / static_cast<float>( std::max( snowfalls, 1 ) ) ) );
    }
    // The training camp: one opens with every new season, its drills are sports with a drill (the athlete's own first), a
    // drill done raises its skill once (more with the goal), the camp is kept in the file, and an old file opens none.
    {
        CareerS c;
        c.m_name = "Camp";
        c.m_main = D_SLALOM;
        c.m_sides = { D_BIGAIR, D_SPEEDSKATE };
        c.m_seed = 5u;
        careerBegin( c );
        while ( !careerSeasonOver( c ) ) careerResult( c, 4, 30, 0, false );
        careerEndSeason( c );
        bool campOk = careerCampOpen( c ) && c.m_camp.m_drill[0] == D_SLALOM;
        for ( int k = 0; k < CampDrills; ++k ) campOk = campOk && c.m_camp.m_drill[k] >= 0 && ( c.m_camp.m_drill[k] == D_JUMP || hasDrill( c.m_camp.m_drill[k] ) );
        campOk = campOk && c.m_camp.m_drill[1] == D_SPEEDSKATE;   // big air has no drill: the next own sport
        const int skill = skillOfDiscipline( D_SLALOM ), before = c.m_xp[skill];
        const int got = careerCampDone( c, 0, careerCampGoal( c ) );
        const int again = careerCampDone( c, 0, 10 );
        const int miss = careerCampDone( c, 1, 0 );
        const int early = careerCampDone( c, 2, -1 );
        campOk = campOk && got == 60 && c.m_xp[skill] == before + 60 && again == 0 && miss == 20 && early == 0 && c.m_camp.m_result[2] == -1;
        c.m_wax = WAX_WET;
        std::ostringstream out;
        writeCareer( out, c );
        std::istringstream in( out.str() );
        CareerS            back;
        campOk = campOk && readCareer( in, back ) && careerCampOpen( back ) && back.m_camp.m_result[0] == careerCampGoal( c ) && back.m_camp.m_result[1] == 0 &&
                 back.m_camp.m_result[2] == -1 && back.m_camp.m_name == c.m_camp.m_name && back.m_wax == WAX_WET;
        std::istringstream oldIn( OldFile );
        CareerS            old;
        campOk = campOk && readCareer( oldIn, old ) && !careerCampOpen( old ) && old.m_wax == WAX_UNIVERSAL;
        // An all-rounder's camp comes from the season's sports; a damaged camp line is kept within its limits.
        CareerS all;
        all.m_seed = 8u;
        careerBegin( all );
        careerMakeCamp( all );
        for ( int k = 0; k < CampDrills; ++k ) campOk = campOk && all.m_camp.m_drill[k] >= 0;
        std::istringstream bent( "coldgold-career 2 safe\ncamp=3,99,999,-7,5,77,-9,4\nend=1\n" );
        CareerS            odd;
        campOk = campOk && readCareer( bent, odd ) && odd.m_camp.m_name == CampNames - 1 && odd.m_camp.m_drill[0] == -1 && odd.m_camp.m_drill[1] == -1 &&
                 odd.m_camp.m_result[0] == -1 && odd.m_camp.m_result[2] == 4;
        v.fail( !campOk, "career camp: a camp is not opened, raised or kept as it should", static_cast<float>( got ) );
        std::printf( "  camp: %s with %d, %d, %d; +%d experience for the goal\n", campName( c.m_camp.m_name ), c.m_camp.m_drill[0], c.m_camp.m_drill[1], c.m_camp.m_drill[2], got );
    }
    // A garbled file does not make a career, a name is cut to its limit.
    CareerS            junk;
    std::istringstream bad( "hello\n" );
    v.fail( readCareer( bad, junk ), "career: a stranger's file was read as a career", 0.0f );
    v.fail( careerCleanName( "01234567890123456789" ).size() != 16, "career: a long name is not cut", 0.0f );
}

}   // namespace coldgold
