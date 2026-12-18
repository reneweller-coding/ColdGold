/**
 * @file CareerNews.cpp
 * @brief The career's story: the rivals (named computer athletes who appear in every result table, three of them a sport,
 *        with a head-to-head count), the headlines a small newspaper prints after an event (templates in both languages),
 *        and the sponsors' goals (what they ask, how far they are, what reaching them gives).
 * @author Rene Weller
 */
#include "CareerInternal.h"

#include "Athletes.h"
#include "Game.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <numeric>

namespace coldgold
{

namespace
{

/** @brief World Cup points by place (the same table as the plain World Cup season). */
int cupPoints( int place )
{
    static const int Points[] = { 100, 80, 60, 50, 45, 40, 36, 32, 29, 26, 24, 22, 20, 18, 16 };
    return place >= 1 && place <= 15 ? Points[place - 1] : 0;
}

/** @brief Replaces every `token` in `text` by `with`. */
void replaceAll( std::string &text, const std::string &token, const std::string &with )
{
    for ( size_t at = text.find( token ); at != std::string::npos; at = text.find( token, at + with.size() ) ) text.replace( at, token.size(), with );
}

/** @return the name of a rival (or "?" when the number is out of the list) */
std::string rivalName( const CareerS &c, int rival )
{
    return rival >= 0 && rival < static_cast<int>( c.m_rivals.size() ) ? c.m_rivals[static_cast<size_t>( rival )].m_name : std::string( "?" );
}

/** @return a name of a medal */
const char *medalWord( int place )
{
    return place == 1 ? L( "Gold", "gold" ) : place == 2 ? L( "Silber", "silver" ) : L( "Bronze", "bronze" );
}

}   // namespace

std::vector<int> careerSportRivals( const CareerS &c, int discipline )
{
    std::vector<int> order( c.m_rivals.size() );
    std::iota( order.begin(), order.end(), 0 );
    Rng rng( static_cast<uint64_t>( c.m_seed ) * 31u + static_cast<uint64_t>( discipline ) * 7u + 11u );
    for ( size_t i = order.size(); i > 1; --i ) std::swap( order[i - 1], order[static_cast<size_t>( rng.below( static_cast<int>( i ) ) )] );
    order.resize( std::min<size_t>( order.size(), 3 ) );
    std::sort( order.begin(), order.end() );
    return order;
}

float careerRivalStrength( const CareerS &c, int rival, int discipline )
{
    if ( rival < 0 || rival >= static_cast<int>( c.m_rivals.size() ) ) return 0.5f;
    Rng   rng( static_cast<uint64_t>( c.m_seed ) * 7919u + static_cast<uint64_t>( rival ) * 131u + static_cast<uint64_t>( discipline ) * 17u + 5u );
    float s = c.m_rivals[static_cast<size_t>( rival )].m_strength + rng.range( -0.10f, 0.10f );
    const std::vector<int> mine = careerSportRivals( c, discipline );
    if ( std::find( mine.begin(), mine.end(), rival ) != mine.end() ) s += 0.05f;   // a rival of the sport is at home in it
    // Where the nations are not alike, a rival's nation counts a little: a Korean on the short track, a Norwegian on the hill.
    const int sport = discipline == D_JUMP ? 0 : discipline == D_SPEEDSKATE ? 1 : discipline == D_SHORTTRACK ? 2 : -1;
    if ( sport >= 0 ) s += ( nationStrength( c.m_rivals[static_cast<size_t>( rival )].m_nation, static_cast<NationSportE>( sport ) ) - 0.5f ) * 0.12f;
    return std::clamp( s, 0.2f, 0.98f );
}

void careerPlaceRivals( CareerS &c, const CalEventS &ev, int eventIndex, int place, int field, std::vector<int> &rivalPlace )
{
    const int rivals = static_cast<int>( c.m_rivals.size() );
    field = std::max( field, rivals + 2 );
    // Everybody of the field with his day's form: the ten rivals by their strength in the sport, three strangers who are
    // strong, the rest weaker than the weakest rival (so a good player's points are the same as ever).
    struct EntryS
    {
        float       m_form;
        int         m_rival;
        std::string m_name, m_nation;
    };
    std::vector<EntryS> all;
    Rng                 rng( static_cast<uint64_t>( c.m_seed ) * 131u + static_cast<uint64_t>( c.m_season ) * 977u + static_cast<uint64_t>( eventIndex ) * 7919u + 3u );
    for ( int i = 0; i < rivals; ++i )
        all.push_back( { careerRivalStrength( c, i, ev.m_discipline ) + rng.normal() * 0.12f, i, c.m_rivals[static_cast<size_t>( i )].m_name,
                         c.m_rivals[static_cast<size_t>( i )].m_nation } );
    static const char *const nations[] = { "AUT", "NOR", "SUI", "POL", "SLO", "JPN", "FIN", "GER", "KOR", "CHN" };
    constexpr int            Nations = static_cast<int>( sizeof( nations ) / sizeof( nations[0] ) );
    const int                strangers = std::min( 3 + 20, field - rivals - 1 );
    const int                nameSeed = static_cast<int>( c.m_seed % 1000u );
    for ( int k = 0; k < strangers; ++k )
    {
        const char *nation = nations[( k * 3 + eventIndex + c.m_season ) % Nations];
        const std::vector<std::string> pool = teamNames( nation, c.m_female, 10, static_cast<unsigned>( nameSeed + k * 13 + eventIndex ) );
        std::string name = pool[static_cast<size_t>( rng.below( static_cast<int>( pool.size() ) ) )];
        bool        taken = name == c.m_name;
        for ( const EntryS &e : all ) taken = taken || e.m_name == name;
        if ( taken ) name += " " + std::string( 1, static_cast<char>( 'A' + k ) ) + ".";
        const float form = k < 3 ? rng.range( 0.55f, 0.90f ) : rng.range( 0.05f, 0.28f );
        all.push_back( { form, -1, name, nation } );
    }
    std::sort( all.begin(), all.end(), []( const EntryS &a, const EntryS &b ) { return a.m_form > b.m_form; } );
    // The places: the player's own is fixed; the others fill the rest in order.
    rivalPlace.assign( static_cast<size_t>( rivals ), 0 );
    CareerLastS &last = c.m_last;
    last = CareerLastS();
    last.m_valid = true;
    last.m_event = eventIndex;
    last.m_place = place;
    const bool cup = ev.m_kind == CalKindE::CUP;
    int        p = 1;
    for ( const EntryS &e : all )
    {
        if ( p == place ) ++p;
        if ( e.m_rival >= 0 )
        {
            rivalPlace[static_cast<size_t>( e.m_rival )] = p;
            if ( cup ) c.m_rivals[static_cast<size_t>( e.m_rival )].m_points += cupPoints( p );
        }
        if ( p <= 10 )
        {
            ResultRowS r;
            r.m_place = p;
            r.m_name = e.m_name;
            r.m_nation = e.m_nation;
            r.m_rival = e.m_rival;
            r.m_points = cup ? cupPoints( p ) : 0;
            last.m_rows.push_back( r );
        }
        ++p;
    }
    // The player's row: in its place among the first ten, or after them.
    ResultRowS me;
    me.m_place = place;
    me.m_name = c.m_name;
    me.m_nation = c.m_nation;
    me.m_me = true;
    me.m_points = cup ? cupPoints( place ) : 0;
    if ( place >= 1 && place <= 10 )
    {
        // The table holds the first ten without him: he takes his place and the tenth drops out.
        auto at = std::find_if( last.m_rows.begin(), last.m_rows.end(), [&]( const ResultRowS &r ) { return r.m_place > place; } );
        last.m_rows.insert( at, me );
        if ( last.m_rows.size() > 10 ) last.m_rows.pop_back();
    }
    else
        last.m_rows.push_back( me );
    last.m_points = me.m_points;
    last.m_duels = careerSportRivals( c, ev.m_discipline );
    // The head-to-head: the player against each rival (a race not finished is lost to everybody who finished).
    for ( int i = 0; i < rivals; ++i )
    {
        CareerRivalS &r = c.m_rivals[static_cast<size_t>( i )];
        const bool    ahead = place > 0 && place < rivalPlace[static_cast<size_t>( i )];
        if ( ahead )
            ++r.m_beat;
        else
            ++r.m_lost;
    }
}

int careerGoalCode( const GoalS &g )
{
    return g.m_kind * 10000 + std::clamp( g.m_discipline, 0, 99 ) * 100 + std::clamp( g.m_target, 0, 99 );
}

std::string careerGoalText( const CareerS &c, const GoalS &g )
{
    std::string t;
    switch ( g.m_kind )
    {
    case GOAL_PLACE: t = L( "Unter die ersten {N} im {D}", "Top {N} in {D}" ); break;
    case GOAL_WINS: t = g.m_target == 1 ? L( "Ein Rennen der Saison gewinnen", "Win a race this season" ) : L( "{N} Rennen der Saison gewinnen", "Win {N} races this season" ); break;
    case GOAL_PODIUMS: t = L( "{N} Podestpl\xC3\xA4tze in dieser Saison", "{N} podium places this season" ); break;
    case GOAL_RIVAL: t = L( "{R} in {N} Rennen schlagen", "Beat {R} in {N} events" ); break;
    case GOAL_PERFECT: t = L( "Perfekter Absprung in {N} Spr\xC3\xBCngen hintereinander", "A perfect take-off in {N} jumps in a row" ); break;
    default: t = L( "{N} Podien in Folge", "{N} podiums in a row" ); break;
    }
    replaceAll( t, "{N}", std::to_string( g.m_target ) );
    replaceAll( t, "{D}", disciplineName( g.m_discipline ) );
    replaceAll( t, "{R}", rivalName( c, g.m_param ) );
    return t;
}

std::string careerGoalProgress( const CareerS &c, const GoalS &g )
{
    ( void )c;
    if ( g.m_done ) return L( "erreicht", "reached" );
    if ( g.m_kind == GOAL_PLACE ) return g.m_progress > 0 ? std::string( L( "Bestplatz ", "best place " ) ) + std::to_string( g.m_progress ) : std::string( "\xE2\x80\x93" );
    return std::to_string( g.m_progress ) + " / " + std::to_string( g.m_target );
}

void careerMakeGoals( CareerS &c )
{
    c.m_goals.clear();
    const std::vector<CalEventS> cal = careerCalendar( c );
    Rng                          rng( static_cast<uint64_t>( c.m_seed ) * 13u + static_cast<uint64_t>( c.m_season ) * 101u + 3u );
    std::vector<int>             disciplines;
    for ( const CalEventS &e : cal )
        if ( e.m_kind == CalKindE::CUP && std::find( disciplines.begin(), disciplines.end(), e.m_discipline ) == disciplines.end() ) disciplines.push_back( e.m_discipline );
    if ( disciplines.empty() ) return;
    const int topN = c.m_difficulty <= 0 ? 8 : c.m_difficulty == 1 ? 5 : 3;
    // 1. A place in a sport of the calendar (the main sport comes up most often: it is the athlete's business).
    {
        GoalS g;
        g.m_kind = GOAL_PLACE;
        g.m_discipline = c.m_main >= 0 && std::find( disciplines.begin(), disciplines.end(), c.m_main ) != disciplines.end()
                             ? ( rng.uniform() < 0.5f ? c.m_main : disciplines[static_cast<size_t>( rng.below( static_cast<int>( disciplines.size() ) ) )] )
                             : disciplines[static_cast<size_t>( rng.below( static_cast<int>( disciplines.size() ) ) )];
        g.m_target = topN;
        c.m_goals.push_back( g );
    }
    // 2. Beat a rival of a sport of the calendar.
    {
        GoalS g;
        g.m_kind = GOAL_RIVAL;
        const int d = disciplines[static_cast<size_t>( rng.below( static_cast<int>( disciplines.size() ) ) )];
        const std::vector<int> mine = careerSportRivals( c, d );
        g.m_discipline = d;
        g.m_param = mine.empty() ? 0 : mine[static_cast<size_t>( rng.below( static_cast<int>( mine.size() ) ) )];
        g.m_target = c.m_difficulty >= 2 ? 4 : 3;
        c.m_goals.push_back( g );
    }
    // 3. Something about the season: the take-offs where ski jumping is on the calendar, else wins, podiums or a streak.
    {
        GoalS g;
        const bool jumping = std::find( disciplines.begin(), disciplines.end(), static_cast<int>( D_JUMP ) ) != disciplines.end();
        const int  pick = rng.below( jumping ? 4 : 3 );
        if ( pick == 3 )
        {
            g.m_kind = GOAL_PERFECT;
            g.m_discipline = D_JUMP;
            g.m_target = 3;
        }
        else if ( pick == 0 )
        {
            g.m_kind = GOAL_WINS;
            g.m_target = 1;
        }
        else if ( pick == 1 )
        {
            g.m_kind = GOAL_PODIUMS;
            g.m_target = c.m_difficulty <= 0 ? 2 : c.m_difficulty == 1 ? 3 : 4;
        }
        else
        {
            g.m_kind = GOAL_STREAK;
            g.m_target = 2;
        }
        c.m_goals.push_back( g );
    }
}

void careerUpdateGoals( CareerS &c, const CalEventS &ev, int place, const std::vector<int> &rivalPlace, int perfectEnd, bool perfectAll )
{
    if ( ev.m_discipline == D_JUMP )
        c.m_perfectRun = perfectAll ? c.m_perfectRun + perfectEnd : perfectEnd;
    int wins = 0, podiums = 0;
    for ( int p : c.m_places )
    {
        wins += p == 1 ? 1 : 0;
        podiums += p >= 1 && p <= 3 ? 1 : 0;
    }
    for ( size_t i = 0; i < c.m_goals.size(); ++i )
    {
        GoalS &g = c.m_goals[i];
        if ( g.m_done ) continue;
        switch ( g.m_kind )
        {
        case GOAL_PLACE:
            if ( ev.m_discipline == g.m_discipline && place > 0 && ( g.m_progress == 0 || place < g.m_progress ) ) g.m_progress = place;
            if ( g.m_progress > 0 && g.m_progress <= g.m_target ) g.m_done = true;
            break;
        case GOAL_WINS: g.m_progress = wins; break;
        case GOAL_PODIUMS: g.m_progress = podiums; break;
        case GOAL_RIVAL:
            if ( place > 0 && g.m_param >= 0 && g.m_param < static_cast<int>( rivalPlace.size() ) && place < rivalPlace[static_cast<size_t>( g.m_param )] ) ++g.m_progress;
            break;
        case GOAL_PERFECT: g.m_progress = std::max( g.m_progress, c.m_perfectRun ); break;
        default: g.m_progress = std::max( g.m_progress, c.m_streak ); break;
        }
        if ( g.m_kind != GOAL_PLACE && g.m_progress >= g.m_target ) g.m_done = true;
        if ( !g.m_done ) continue;
        // Reached: the first four goals of a career each unlock a look of the sponsors; later ones add ranking points.
        ++c.m_goalsDone;
        c.m_last.m_goals.push_back( static_cast<int>( i ) );
        if ( c.m_goalsDone <= 4 )
        {
            c.m_goalLooks |= 1 << ( c.m_goalsDone - 1 );
            c.m_last.m_look = 7 + c.m_goalsDone;
        }
        else
            c.m_bonus += 40;
    }
}

NewsS careerChooseNews( const CareerS &c, const CalEventS &ev, int place, bool tookLead, const std::vector<int> &rivalPlace )
{
    NewsS n;
    n.m_discipline = ev.m_discipline;
    n.m_place = ev.m_place;
    n.m_result = place;
    n.m_season = c.m_season;
    // The nearest rival of the sport (by the places) and whether the player was ahead of him.
    int nearest = -1, gap = 99;
    for ( int r : careerSportRivals( c, ev.m_discipline ) )
    {
        const int rp = rivalPlace[static_cast<size_t>( r )];
        const int d = std::abs( rp - ( place > 0 ? place : 30 ) );
        if ( d < gap )
        {
            gap = d;
            nearest = r;
        }
    }
    n.m_rival = nearest;
    if ( !c.m_last.m_goals.empty() )
    {
        const GoalS &g = c.m_goals[static_cast<size_t>( c.m_last.m_goals.front() )];
        n.m_kind = NEWS_GOAL;
        n.m_extra = careerGoalCode( g );
        n.m_rival = g.m_kind == GOAL_RIVAL ? g.m_param : -1;
    }
    else if ( tookLead )
        n.m_kind = NEWS_LEAD;
    else if ( ev.m_kind != CalKindE::CUP && place >= 1 && place <= 3 )
    {
        n.m_kind = NEWS_MEDAL;
        n.m_extra = place;
    }
    else if ( place == 1 )
        n.m_kind = NEWS_WIN;
    else if ( place > 0 && nearest >= 0 && rivalPlace[static_cast<size_t>( nearest )] < place && place <= 12 && gap <= 2 )
        n.m_kind = NEWS_RIVAL_WON;
    else if ( place > 0 && nearest >= 0 && rivalPlace[static_cast<size_t>( nearest )] > place && place <= 12 && gap <= 2 )
        n.m_kind = NEWS_BEAT_RIVAL;
    else if ( c.m_streak >= 3 && place >= 1 && place <= 3 )
    {
        n.m_kind = NEWS_STREAK;
        n.m_extra = c.m_streak;
    }
    else if ( place >= 1 && place <= 3 )
        n.m_kind = NEWS_PODIUM;
    else if ( place >= 1 && place <= 10 )
        n.m_kind = NEWS_TOP10;
    else if ( place > 0 )
        n.m_kind = NEWS_MID;
    else
        n.m_kind = NEWS_DNF;
    // A duel that has become even after several events is news of its own on a quiet day.
    if ( ( n.m_kind == NEWS_MID || n.m_kind == NEWS_TOP10 ) && nearest >= 0 )
    {
        const CareerRivalS &r = c.m_rivals[static_cast<size_t>( nearest )];
        if ( r.m_beat + r.m_lost >= 4 && std::abs( r.m_beat - r.m_lost ) <= 1 )
        {
            n.m_kind = NEWS_DUEL;
            n.m_extra = r.m_beat * 100 + r.m_lost;
        }
    }
    return n;
}

std::string careerHeadline( const CareerS &c, const NewsS &n )
{
    const int   variant = ( n.m_season * 7 + n.m_place * 3 + n.m_discipline + n.m_result ) % 3;
    const char *de = "", *en = "";
    switch ( n.m_kind )
    {
    case NEWS_WIN:
        de = variant == 0 ? "{P} gewinnt: {D} in {V}" : variant == 1 ? "Triumph in {V}: {P} siegt ({D})" : "Gold f\xC3\xBCr {P} \xE2\x80\x93 {D}, {V}";
        en = variant == 0 ? "{P} wins: {D} in {V}" : variant == 1 ? "Triumph in {V}: {P} takes it ({D})" : "Gold for {P}: {D}, {V}";
        break;
    case NEWS_PODIUM:
        de = variant == 0 ? "{P} aufs Podest: Platz {N} ({D}, {V})" : variant == 1 ? "Stark in {V}: {P} wird {N}. ({D})" : "Treppchen f\xC3\xBCr {P} \xE2\x80\x93 Rang {N} ({D}, {V})";
        en = variant == 0 ? "{P} on the podium: {N}. ({D}, {V})" : variant == 1 ? "Strong in {V}: {P} is {N}. ({D})" : "A step up for {P}: rank {N} ({D}, {V})";
        break;
    case NEWS_TOP10:
        de = variant == 0 ? "{P} in den Punkten: Platz {N} ({D}, {V})" : variant == 1 ? "Solider Auftritt in {V}: {P} wird {N}. ({D})" : "{P} bleibt im Rennen: Rang {N} ({D})";
        en = variant == 0 ? "{P} among the points: {N}. ({D}, {V})" : variant == 1 ? "A solid showing in {V}: {P} is {N}. ({D})" : "{P} stays in the hunt: rank {N} ({D})";
        break;
    case NEWS_MID:
        de = variant == 0 ? "{P} kommt in {V} nicht in Fahrt: Platz {N} ({D})" : variant == 1 ? "Mittelfeld in {V}: {P} wird {N}. ({D})" : "Ein Tag zum Vergessen? {P} nur {N}. in {V}";
        en = variant == 0 ? "{P} never gets going in {V}: {N}. ({D})" : variant == 1 ? "Midfield in {V}: {P} is {N}. ({D})" : "A day to forget? {P} only {N}. in {V}";
        break;
    case NEWS_DNF:
        de = variant == 0 ? "Ausfall: {P} sieht in {V} das Ziel nicht ({D})" : variant == 1 ? "Pech f\xC3\xBCr {P}: kein Ergebnis in {V} ({D})" : "{V}: das Aus f\xC3\xBCr {P} ({D})";
        en = variant == 0 ? "Out: {P} does not see the finish in {V} ({D})" : variant == 1 ? "Bad luck for {P}: no result in {V} ({D})" : "{V}: the end of the day for {P} ({D})";
        break;
    case NEWS_RIVAL_WON:
        de = variant == 0 ? "{R} schl\xC3\xA4gt {P}: Rivalen-Duell in {V} geht an {R} ({D})" : variant == 1 ? "{R} vorn, {P} dahinter \xE2\x80\x93 Platz {N} in {V}" : "Rivalen unter sich: {R} l\xC3\xA4sst {P} in {V} nichts \xC3\xBC" "brig";
        en = variant == 0 ? "{R} beats {P}: the rivalry in {V} goes to {R} ({D})" : variant == 1 ? "{R} ahead, {P} behind: {N}. in {V}" : "Rivals head to head: {R} leaves {P} nothing in {V}";
        break;
    case NEWS_BEAT_RIVAL:
        de = variant == 0 ? "{P} l\xC3\xA4sst {R} in {V} hinter sich ({D})" : variant == 1 ? "Duell gewonnen: {P} vor {R} ({D}, {V})" : "{R} muss sich {P} beugen \xE2\x80\x93 Platz {N} in {V}";
        en = variant == 0 ? "{P} leaves {R} behind in {V} ({D})" : variant == 1 ? "Duel won: {P} ahead of {R} ({D}, {V})" : "{R} has to bow to {P}: {N}. in {V}";
        break;    case NEWS_LEAD:
        de = variant == 0 ? "{P} \xC3\xBC" "bernimmt die Weltcup-F\xC3\xBChrung!" : variant == 1 ? "Weltcup-Spitze: {P} an der Tabellenspitze" : "Gelbes Trikot f\xC3\xBCr {P}: Platz 1 im Weltcup";
        en = variant == 0 ? "{P} takes the World Cup lead!" : variant == 1 ? "On top of the World Cup: {P} leads the table" : "{P} in the leader's seat: first in the World Cup";
        break;
    case NEWS_STREAK:
        de = variant == 0 ? "{X} Podien in Folge: {P} ist nicht zu stoppen" : variant == 1 ? "Serie h\xC3\xA4lt: {X}. Podest hintereinander f\xC3\xBCr {P}" : "{P} auf der Erfolgsspur: {X} Podien am St\xC3\xBC" "ck";
        en = variant == 0 ? "{X} podiums in a row: {P} cannot be stopped" : variant == 1 ? "The run goes on: {X} podiums in a row for {P}" : "{P} on a roll: {X} podiums on the trot";
        break;
    case NEWS_MEDAL:
        de = variant == 0 ? "{M} f\xC3\xBCr {P}: {D} in {V}" : variant == 1 ? "{P} holt {M} in {V} ({D})" : "{M}-Medaille: {P} jubelt in {V} ({D})";
        en = variant == 0 ? "{M} for {P}: {D} in {V}" : variant == 1 ? "{P} wins {M} in {V} ({D})" : "A {M} medal: {P} celebrates in {V} ({D})";
        break;
    case NEWS_GOAL:
        de = variant == 0 ? "Sponsorenziel erreicht: {G}" : variant == 1 ? "Die Geldgeber jubeln: {G} \xE2\x80\x93 geschafft!" : "{P} liefert: {G}";
        en = variant == 0 ? "Sponsor goal reached: {G}" : variant == 1 ? "The sponsors cheer: {G}, done!" : "{P} delivers: {G}";
        break;
    case NEWS_DUEL:
        de = variant == 0 ? "{P} gegen {R}: die Bilanz steht {A}:{B}" : variant == 1 ? "Wieder ein Duell: {P} und {R} liegen {A}:{B} gleichauf" : "Kopf an Kopf: {P} und {R} nach {T} Duellen {A}:{B}";
        en = variant == 0 ? "{P} against {R}: the record stands {A}-{B}" : variant == 1 ? "Another duel: {P} and {R} level at {A}-{B}" : "Neck and neck: {P} and {R} at {A}-{B} after {T} duels";
        break;
    default:
        de = "Saisonende: {P} wird {N}. im Weltcup";
        en = "Season over: {P} finishes {N}. in the World Cup";
        break;
    }
    std::string t = L( de, en );
    const std::string place = std::to_string( n.m_result );
    replaceAll( t, "{P}", c.m_name );
    replaceAll( t, "{D}", disciplineName( n.m_discipline ) );
    replaceAll( t, "{V}", careerPlaceName( n.m_discipline, n.m_place ) );
    replaceAll( t, "{R}", rivalName( c, n.m_rival ) );
    replaceAll( t, "{N}", n.m_kind == NEWS_SEASON ? std::to_string( n.m_extra ) : place );
    replaceAll( t, "{X}", std::to_string( n.m_extra ) );
    replaceAll( t, "{M}", medalWord( n.m_extra ) );
    replaceAll( t, "{E}", L( "Spielen", "Games" ) );
    replaceAll( t, "{A}", std::to_string( n.m_extra / 100 ) );
    replaceAll( t, "{B}", std::to_string( n.m_extra % 100 ) );
    replaceAll( t, "{T}", std::to_string( n.m_extra / 100 + n.m_extra % 100 ) );
    if ( n.m_kind == NEWS_GOAL )
    {
        GoalS g;
        g.m_kind = n.m_extra / 10000;
        g.m_discipline = n.m_extra / 100 % 100;
        g.m_target = n.m_extra % 100;
        g.m_param = n.m_rival;
        replaceAll( t, "{G}", careerGoalText( c, g ) );
    }
    return t;
}

}   // namespace coldgold
