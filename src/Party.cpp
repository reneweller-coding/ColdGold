/**
 * @file Party.cpp
 * @brief The party evening's rules (the events, the points, the joker, the standing) and its funny lines, and the check that
 *        plays whole evenings.
 * @author Rene Weller
 */
#include "Party.h"

#include "Career.h"
#include "Game.h"
#include "Lang.h"
#include "Rng.h"
#include "ShortTrack.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cstdio>
#include <numeric>
#include <set>

namespace coldgold
{

namespace
{

/** @brief Points of the ranks for two, three and four players (the best first; one more player never takes from the others). */
const int PointTable[5][4] = { { 0, 0, 0, 0 }, { 10, 0, 0, 0 }, { 10, 5, 0, 0 }, { 10, 6, 3, 0 }, { 10, 7, 5, 3 } };

/** @brief Replaces every `token` in `text` by `with`. */
void replaceAll( std::string &text, const std::string &token, const std::string &with )
{
    for ( size_t at = text.find( token ); at != std::string::npos; at = text.find( token, at + with.size() ) ) text.replace( at, token.size(), with );
}

/** @return the rank (0 the best, ties share the better rank) of each player by his place */
std::vector<int> ranksOf( const std::vector<int> &places )
{
    std::vector<int> rank( places.size(), 0 );
    auto             key = [&]( size_t i ) { return places[i] > 0 ? places[i] : 1000000; };
    for ( size_t i = 0; i < places.size(); ++i )
        for ( size_t j = 0; j < places.size(); ++j )
            if ( key( j ) < key( i ) ) ++rank[i];
    return rank;
}

}   // namespace

const std::vector<int> &partySports()
{
    static const std::vector<int> list = { D_JUMP,    D_DOWNHILL, D_GIANT,  D_SLALOM,  D_BOB,       D_SKELETON,   D_LUGE,    D_MOGULS,
                                           D_AERIALS, D_BIGAIR,   D_HALFPIPE, D_XC_SPRINT, D_SPEEDSKATE, D_CURLING, D_EISSTOCK,
                                           D_SKICROSS, D_SHORTTRACK, D_SLOPESTYLE, D_FIGURESKATING };
    return list;
}

void partyBegin( PartyS &p, int players, int events, unsigned seed, bool female, int difficulty, bool atOnce )
{
    p = PartyS();
    p.m_seed = seed | 1u;
    p.m_atOnce = atOnce;
    p.m_players = std::clamp( players, 2, PartyMaxPlayers );
    p.m_female = female;
    p.m_difficulty = std::clamp( difficulty, 0, 2 );
    for ( int i = 0; i < p.m_players; ++i )
    {
        PartyPlayerS q;
        q.m_name = std::string( L( "Spieler ", "Player " ) ) + std::to_string( i + 1 );
        p.m_p.push_back( q );
    }
    // The events: different sports, mixed by the seed, no two of one family in a row where it can be helped (jumps and
    // hills, sleds, ice, freestyle and snowboard).
    std::vector<int> sports = partySports();
    Rng              rng( p.m_seed );
    for ( size_t i = sports.size(); i > 1; --i ) std::swap( sports[i - 1], sports[static_cast<size_t>( rng.below( static_cast<int>( i ) ) )] );
    auto family = []( int d )
    {
        switch ( d )
        {
        case D_JUMP: return 0;
        case D_DOWNHILL:
        case D_GIANT:
        case D_SLALOM: return 1;
        case D_BOB:
        case D_SKELETON:
        case D_LUGE: return 2;
        case D_MOGULS:
        case D_AERIALS:
        case D_SKICROSS:
        case D_BIGAIR:
        case D_HALFPIPE:
        case D_SLOPESTYLE: return 3;
        case D_SPEEDSKATE:
        case D_SHORTTRACK:
        case D_CURLING:
        case D_EISSTOCK:
        case D_FIGURESKATING: return 4;
        default: return 5;
        }
    };
    const int n = std::clamp( events, PartyMinEvents, PartyMaxEvents );
    std::vector<int> picked;
    for ( int k = 0; k < n; ++k )
    {
        size_t at = 0;
        for ( size_t i = 0; i < sports.size(); ++i )
            if ( picked.empty() || family( sports[i] ) != family( picked.back() ) )
            {
                at = i;
                break;
            }
        picked.push_back( sports[at] );
        sports.erase( sports.begin() + static_cast<long>( at ) );
    }
    partySetEvents( p, picked );
}

void partySetEvents( PartyS &p, const std::vector<int> &disciplines )
{
    Rng rng( p.m_seed * 13u + 5u );
    p.m_events.clear();
    for ( int d : disciplines )
    {
        std::vector<int> places = careerRacePlaces( d );
        if ( d == D_SPEEDSKATE ) std::erase_if( places, []( int pl ) { return pl % CareerSkatePlaces != CareerSkate500; } );   // the 500 m: the quickest race
        if ( d == D_SHORTTRACK ) std::erase_if( places, []( int pl ) { return pl % ShortPlaces != 0; } );   // the 500 m too
        PartyEventS e;
        e.m_discipline = d;
        e.m_place = places.empty() ? 0 : places[static_cast<size_t>( rng.below( static_cast<int>( places.size() ) ) )];
        p.m_events.push_back( e );
    }
    p.m_event = 0;
    p.m_up = 0;
    p.m_now.assign( static_cast<size_t>( p.m_players ), 0 );
}

bool partyOver( const PartyS &p )
{
    return p.m_event >= static_cast<int>( p.m_events.size() );
}

bool partyJokerToggle( PartyS &p, int player )
{
    if ( player < 0 || player >= p.m_players || partyOver( p ) ) return false;
    if ( p.m_p[static_cast<size_t>( player )].m_jokerUsed ) return false;   // played: it counts once
    p.m_jokerNow[player] = !p.m_jokerNow[player];
    return p.m_jokerNow[player];
}

int partyAtOnceOf( int discipline, int players )
{
    players = std::clamp( players, 1, PartyMaxPlayers );
    switch ( discipline )
    {
    case D_SKICROSS:
    case D_SHORTTRACK: return players;                    // one heat of four (short track: of four to six), split four ways
    case D_SPEEDSKATE: return std::min( players, 2 );     // a pair; the 500 m's places are by time, so pairs compare
    case D_CURLING:
    case D_EISSTOCK: return players == 2 ? 2 : 1;         // the two against each other; three or four would leave one out
    default: return 1;
    }
}

int partyGroup( const PartyS &p )
{
    if ( partyOver( p ) || !p.m_atOnce || p.m_up < 0 || p.m_up >= p.m_players ) return 1;
    const int n = std::min( partyAtOnceOf( p.m_events[static_cast<size_t>( p.m_event )].m_discipline, p.m_players ), p.m_seats );
    return std::clamp( std::min( n, p.m_players - p.m_up ), 1, PartyMaxPlayers );
}

bool partyGroupDone( PartyS &p, const std::vector<int> &places )
{
    if ( partyOver( p ) || p.m_up < 0 || p.m_up >= p.m_players ) return false;
    const int n = partyGroup( p );
    for ( int k = 0; k < n; ++k ) p.m_now[static_cast<size_t>( p.m_up + k )] = k < static_cast<int>( places.size() ) ? std::max( places[static_cast<size_t>( k )], 0 ) : 0;
    p.m_up += n;
    return p.m_up < p.m_players;
}

bool partyRunDone( PartyS &p, int place )
{
    if ( partyOver( p ) || p.m_up < 0 || p.m_up >= p.m_players ) return false;
    p.m_now[static_cast<size_t>( p.m_up )] = std::max( place, 0 );
    ++p.m_up;
    return p.m_up < p.m_players;
}

int partyRankPoints( int players, int rank )
{
    return rank >= 0 && rank < 4 ? PointTable[std::clamp( players, 1, 4 )][rank] : 0;
}

void partyScore( PartyS &p )
{
    if ( partyOver( p ) ) return;
    const std::vector<int> rank = ranksOf( p.m_now );
    for ( int i = 0; i < p.m_players; ++i )
    {
        // Players of equal place share the points of the ranks they take together (rounded down).
        int sum = 0, group = 0;
        for ( int j = 0; j < p.m_players; ++j )
            if ( rank[static_cast<size_t>( j )] == rank[static_cast<size_t>( i )] )
            {
                sum += partyRankPoints( p.m_players, rank[static_cast<size_t>( i )] + group );
                ++group;
            }
        int gained = sum / std::max( group, 1 );
        PartyPlayerS &q = p.m_p[static_cast<size_t>( i )];
        if ( p.m_jokerNow[i] && !q.m_jokerUsed )
        {
            gained *= 2;
            q.m_jokerUsed = true;
            q.m_jokerEvent = p.m_event;
        }
        p.m_jokerNow[i] = false;
        q.m_points += gained;
        q.m_places.push_back( p.m_now[static_cast<size_t>( i )] );
        q.m_gained.push_back( gained );
    }
    ++p.m_event;
    p.m_up = 0;
    p.m_now.assign( static_cast<size_t>( p.m_players ), 0 );
}

int partyWins( const PartyS &p, int player )
{
    int wins = 0;
    const PartyPlayerS &q = p.m_p[static_cast<size_t>( player )];
    for ( size_t e = 0; e < q.m_places.size(); ++e )
    {
        if ( q.m_places[e] <= 0 ) continue;
        bool best = true;
        for ( const PartyPlayerS &o : p.m_p )
            if ( e < o.m_places.size() && o.m_places[e] > 0 && o.m_places[e] < q.m_places[e] ) best = false;
        wins += best ? 1 : 0;
    }
    return wins;
}

std::vector<int> partyStanding( const PartyS &p )
{
    std::vector<int> order( static_cast<size_t>( p.m_players ) );
    std::iota( order.begin(), order.end(), 0 );
    std::stable_sort( order.begin(), order.end(),
                      [&]( int a, int b )
                      {
                          const PartyPlayerS &x = p.m_p[static_cast<size_t>( a )], &y = p.m_p[static_cast<size_t>( b )];
                          if ( x.m_points != y.m_points ) return x.m_points > y.m_points;
                          return partyWins( p, a ) > partyWins( p, b );
                      } );
    return order;
}

std::vector<int> partyWinners( const PartyS &p )
{
    const std::vector<int> order = partyStanding( p );
    std::vector<int>       top;
    for ( int i : order )
        if ( p.m_p[static_cast<size_t>( i )].m_points == p.m_p[static_cast<size_t>( order.front() )].m_points &&
             partyWins( p, i ) == partyWins( p, order.front() ) )
            top.push_back( i );
    return top;
}

std::string partyEventLine( int discipline, unsigned variant )
{
    const char *de[2] = { "", "" }, *en[2] = { "", "" };
    switch ( discipline )
    {
    case D_JUMP:
        de[0] = "Ein Sprung, kein Zur\xC3\xBC" "ck: wer traut sich am weitesten?";
        en[0] = "One jump, no take-backs: who dares the furthest?";
        de[1] = "Der Anlauf ist lang, die Ausreden sind kurz.";
        en[1] = "The inrun is long, the excuses are short.";
        break;
    case D_DOWNHILL:
        de[0] = "Die Hocke ist Pflicht, die Vernunft optional.";
        en[0] = "The tuck is mandatory, good sense optional.";
        de[1] = "Wer bremst, verliert \xE2\x80\x93 wer st\xC3\xBCrzt, auch.";
        en[1] = "Who brakes loses; who falls does too.";
        break;
    case D_GIANT:
        de[0] = "Tor f\xC3\xBCr Tor, Schwung f\xC3\xBCr Schwung \xE2\x80\x93 und einmal nur.";
        en[0] = "Gate by gate, swing by swing, and only once.";
        de[1] = "Riesig ist nur der Slalom, nicht die Zeit.";
        en[1] = "Only the slalom is giant, not the time.";
        break;
    case D_SLALOM:
        de[0] = "Stangen sind keine Hindernisse, sondern Einladungen.";
        en[0] = "Poles are not obstacles, they are invitations.";
        de[1] = "Kurz, kurviger, kurzatmig.";
        en[1] = "Short, twisty, short of breath.";
        break;
    case D_BOB:
        de[0] = "Anschieben wie beim Umzug \xE2\x80\x93 nur schneller.";
        en[0] = "Pushing like on moving day, only faster.";
        de[1] = "Der Eiskanal verzeiht nichts, au\xC3\x9F" "er Applaus.";
        en[1] = "The ice channel forgives nothing but applause.";
        break;
    case D_SKELETON:
        de[0] = "Kopf voran, Mut vorweg.";
        en[0] = "Head first, courage first.";
        de[1] = "Wer hier blinzelt, verpasst die Kurve.";
        en[1] = "Blink here and you miss the curve.";
        break;
    case D_LUGE:
        de[0] = "Liegen kann jeder. Lenken auch?";
        en[0] = "Anyone can lie down. Steering too?";
        de[1] = "F\xC3\xBC\xC3\x9F" "e vor, Nerven aus Stahl.";
        en[1] = "Feet first, nerves of steel.";
        break;
    case D_MOGULS:
        de[0] = "Buckel sind die Massage der Piste.";
        en[0] = "Moguls are the slope's massage.";
        de[1] = "Die Knie sagen heute schon Danke.";
        en[1] = "The knees already say thank you.";
        break;
    case D_AERIALS:
        de[0] = "Hoch hinaus: die Landung ist der Teil, der z\xC3\xA4hlt.";
        en[0] = "Sky high: the landing is the part that counts.";
        de[1] = "Salto, Schraube, Daumen dr\xC3\xBC" "cken.";
        en[1] = "Flip, twist, fingers crossed.";
        break;
    case D_BIGAIR:
        de[0] = "Ein Sprung f\xC3\xBCr die Ewigkeit \xE2\x80\x93 oder f\xC3\xBCrs Foto.";
        en[0] = "One jump for eternity, or for the photo.";
        de[1] = "Schwung holen, abheben, Pose halten.";
        en[1] = "Swing, lift off, hold the pose.";
        break;
    case D_HALFPIPE:
        de[0] = "Rauf, runter, Applaus.";
        en[0] = "Up, down, applause.";
        de[1] = "Die Wand ist freundlich, wenn man sie lie\xC3\x9F" "t.";
        en[1] = "The wall is friendly to those who read it.";
        break;
    case D_FIGURESKATING:
        de[0] = "Drei Elemente, eine Musik, neun Richter.";
        en[0] = "Three elements, one tune, nine judges.";
        de[1] = "Erst der Sprung, dann die Pirouette \xE2\x80\x93 und am Ende l\xC3\xA4" "cheln.";
        en[1] = "First the jump, then the spin \xE2\x80\x93 and smile at the end.";
        break;
    case D_SLOPESTYLE:
        de[0] = "Sechs Features, ein Lauf, null Ausreden.";
        en[0] = "Six features, one run, no excuses.";
        de[1] = "Erst die Rails, dann die Kicker \xE2\x80\x93 und bitte auf den F\xC3\xBC\xC3\x9F" "en landen.";
        en[1] = "Rails first, then the kickers \xE2\x80\x93 and land on your feet, please.";
        break;
    case D_XC_SPRINT:
        de[0] = "Sechs Mann, eine Spur, kein Erbarmen.";
        en[0] = "Six of them, one track, no mercy.";
        de[1] = "Wer zuerst die Luft verliert, verliert die Spur.";
        en[1] = "Who runs out of air first loses the track.";
        break;
    case D_SPEEDSKATE:
        de[0] = "Links herum, immer links herum.";
        en[0] = "Left, always turning left.";
        de[1] = "Eine Runde und die Beine reden mit.";
        en[1] = "One lap and the legs start talking.";
        break;
    case D_CURLING:
        de[0] = "Ein End: wer schiebt am ruhigsten?";
        en[0] = "One end: who slides the calmest?";
        de[1] = "Wischen, bis die Schultern jammern.";
        en[1] = "Sweep until the shoulders complain.";
        break;
    case D_SKICROSS:
        de[0] = "Vier am Start, ein Zielfoto, keine Freunde.";
        en[0] = "Four at the gate, one photo finish, no friends.";
        de[1] = "Ellbogen rein, Wellen schlucken, Kurve zuerst.";
        en[1] = "Elbows in, swallow the rollers, first into the turn.";
        break;
    case D_SHORTTRACK:
        de[0] = "Viereinhalb Runden, eine Hand auf dem Eis.";
        en[0] = "Four and a half laps, one hand on the ice.";
        de[1] = "Innen vorbei ist auch vorbei.";
        en[1] = "Passing on the inside is still passing.";
        break;
    default:
        de[0] = "Wer legt den Stock am n\xC3\xA4" "chsten an die Daube?";
        en[0] = "Who lays the stock closest to the Daube?";
        de[1] = "Stock, Eis, Zuversicht.";
        en[1] = "Stock, ice, confidence.";
        break;
    }
    return L( de[variant % 2], en[variant % 2] );
}

std::string partyResultLine( const PartyS &p, int event )
{
    if ( event < 0 || p.m_players < 2 ) return "";
    // Who won, who was last, who played the joker and how it went.
    int                    first = -1, last = -1, joker = -1;
    std::vector<int>       places;
    for ( const PartyPlayerS &q : p.m_p ) places.push_back( event < static_cast<int>( q.m_places.size() ) ? q.m_places[static_cast<size_t>( event )] : 0 );
    const std::vector<int> rank = ranksOf( places );
    int                    tops = 0;
    for ( int i = 0; i < p.m_players; ++i )
    {
        if ( rank[static_cast<size_t>( i )] == 0 )
        {
            if ( first < 0 ) first = i;
            ++tops;
        }
        if ( last < 0 || rank[static_cast<size_t>( i )] >= rank[static_cast<size_t>( last )] ) last = i;
        if ( p.m_p[static_cast<size_t>( i )].m_jokerEvent == event ) joker = i;
    }
    const unsigned variant = p.m_seed / 7u + static_cast<unsigned>( event ) * 5u;
    const char    *de = "", *en = "";
    if ( tops > 1 )
    {
        de = "Gleichstand an der Spitze: {T} teilen sich den Ruhm.";
        en = "A tie at the top: {T} share the glory.";
    }
    else if ( joker >= 0 && joker == first )
    {
        de = "{J} z\xC3\xBCndet den Joker \xE2\x80\x93 und die Punkte z\xC3\xA4hlen doppelt!";
        en = "{J} plays the joker, and the points count double!";
    }
    else if ( joker >= 0 && joker == last )
    {
        de = "{J} setzte auf den Joker und landete ganz hinten. Mut hat seinen Preis.";
        en = "{J} bet on the joker and finished at the back. Courage has its price.";
    }
    else if ( variant % 3 == 0 )
    {
        de = "{W} gewinnt, {L} bleibt auf dem Boden der Tatsachen.";
        en = "{W} wins, {L} stays on the ground of facts.";
    }
    else if ( variant % 3 == 1 )
    {
        de = "{W} vorn, {L} hinten \xE2\x80\x93 so kann der Abend noch kippen.";
        en = "{W} ahead, {L} behind: the evening can still turn.";
    }
    else
    {
        de = "Applaus f\xC3\xBCr {W}. {L} nimmt es sportlich.";
        en = "Applause for {W}. {L} takes it sportingly.";
    }
    std::string t = L( de, en );
    replaceAll( t, "{W}", first >= 0 ? p.m_p[static_cast<size_t>( first )].m_name : std::string( "?" ) );
    // Everybody who shares the top: "A und B", "A, B und C".
    std::string tied;
    for ( int i = 0, k = 0; i < p.m_players; ++i )
    {
        if ( rank[static_cast<size_t>( i )] != 0 ) continue;
        if ( k > 0 ) tied += k + 1 == tops ? L( " und ", " and " ) : ", ";
        tied += p.m_p[static_cast<size_t>( i )].m_name;
        ++k;
    }
    replaceAll( t, "{T}", tied );
    replaceAll( t, "{L}", last >= 0 ? p.m_p[static_cast<size_t>( last )].m_name : std::string( "?" ) );
    replaceAll( t, "{J}", joker >= 0 ? p.m_p[static_cast<size_t>( joker )].m_name : std::string( "?" ) );
    return t;
}

std::string partyFinalLine( const PartyS &p )
{
    const std::vector<int> top = partyWinners( p );
    if ( top.empty() ) return "";
    std::string names;
    for ( size_t i = 0; i < top.size(); ++i ) names += ( i ? " + " : "" ) + p.m_p[static_cast<size_t>( top[i] )].m_name;
    const int points = p.m_p[static_cast<size_t>( top.front() )].m_points;
    std::string t = top.size() > 1 ? L( "Der Abend endet unentschieden: {W} mit {N} Punkten.", "The evening ends in a draw: {W} on {N} points." )
                                   : L( "Der Abend geh\xC3\xB6rt {W}: {N} Punkte!", "The evening belongs to {W}: {N} points!" );
    replaceAll( t, "{W}", names );
    replaceAll( t, "{N}", std::to_string( points ) );
    return t;
}

void checkParty( VerdictS &v )
{
    std::printf( "party:\n" );
    int  evenings = 0, eventsRun = 0, jokers = 0, ties = 0;
    bool over = true, adds = true, jokerOnce = true, jokerDoubles = true, standing = true, lines = true, events = true;
    for ( int players = 2; players <= PartyMaxPlayers; ++players )
        for ( int count = PartyMinEvents; count <= PartyMaxEvents; count += 3 )
        {
            PartyS p;
            partyBegin( p, players, count, 100u + static_cast<unsigned>( players * 10 + count ), players % 2 == 0, players % 3 );
            events = events && static_cast<int>( p.m_events.size() ) == count;
            std::set<int> kinds;
            for ( const PartyEventS &e : p.m_events )
            {
                kinds.insert( e.m_discipline );
                events = events && e.m_place >= 0 && e.m_place < careerPlacesOf( e.m_discipline ) && !careerPlaceName( e.m_discipline, e.m_place ).empty();
            }
            events = events && static_cast<int>( kinds.size() ) == count;
            // The same evening twice: once without jokers, once with player 0's joker on event 2 (and tried again on event 3).
            PartyS q = p;
            Rng    rng( 17u + static_cast<unsigned>( players ) );
            int    baseAtJoker = 0;
            while ( !partyOver( p ) )
            {
                // The places of the players: from the computer's field of thirty, some equal.
                std::vector<int> places;
                for ( int i = 0; i < players; ++i ) places.push_back( rng.range( 0.0f, 1.0f ) < 0.06f ? 0 : 1 + rng.below( 5 ) );
                const int event = p.m_event;
                if ( event == 2 )
                {
                    const bool on = partyJokerToggle( q, 0 );
                    jokers += on ? 1 : 0;
                    jokerOnce = jokerOnce && on;
                }
                if ( event == 3 ) jokerOnce = jokerOnce && !partyJokerToggle( q, 0 );   // played already: refused
                // Both evenings run the same places.
                while ( partyRunDone( p, places[static_cast<size_t>( p.m_up )] ) ) {}
                while ( partyRunDone( q, places[static_cast<size_t>( q.m_up )] ) ) {}
                std::vector<int> before;
                for ( const PartyPlayerS &s : p.m_p ) before.push_back( s.m_points );
                partyScore( p );
                partyScore( q );
                ++eventsRun;
                // The points of the event add up: the table's total, give or take what a shared place loses in rounding.
                int total = 0, table = 0;
                for ( int i = 0; i < players; ++i )
                {
                    total += p.m_p[static_cast<size_t>( i )].m_gained.back();
                    table += partyRankPoints( players, i );
                }
                adds = adds && total <= table && total >= table - 3 * players;
                for ( int i = 0; i < players; ++i )
                    adds = adds && p.m_p[static_cast<size_t>( i )].m_points == before[static_cast<size_t>( i )] + p.m_p[static_cast<size_t>( i )].m_gained.back();
                ties += ranksOf( places )[0] == ranksOf( places )[1] ? 1 : 0;
                if ( event == 2 ) baseAtJoker = p.m_p[0].m_gained.back();
                if ( event == 2 ) jokerDoubles = jokerDoubles && q.m_p[0].m_gained.back() == 2 * baseAtJoker;
                // The lines are there in both languages.
                const LangE lang = language();
                for ( LangE l : { LangE::DE, LangE::EN } )
                {
                    setLanguage( l );
                    lines = lines && !partyResultLine( p, event ).empty() && !partyEventLine( p.m_events[static_cast<size_t>( event )].m_discipline, 1u ).empty();
                }
                setLanguage( lang );
            }
            ++evenings;
            over = over && partyOver( p ) && partyOver( q ) && static_cast<int>( p.m_p[0].m_gained.size() ) == count;
            // The player with the joker has exactly what he gained at event 2 more, once (the rest of his points follow the same
            // places, so only that event differs).
            jokerDoubles = jokerDoubles && q.m_p[0].m_points == p.m_p[0].m_points + baseAtJoker && q.m_p[0].m_jokerUsed && q.m_p[0].m_jokerEvent == 2;
            const std::vector<int> order = partyStanding( p ), winners = partyWinners( p );
            for ( size_t i = 1; i < order.size(); ++i )
                standing = standing && p.m_p[static_cast<size_t>( order[i - 1] )].m_points >= p.m_p[static_cast<size_t>( order[i] )].m_points;
            standing = standing && !winners.empty() && winners.front() == order.front() && !partyFinalLine( p ).empty();
        }
    // At once: the sports that take several players run them in groups (one heat, a pair, a match); every player of the
    // evening runs every event exactly once, the places of a heat are its order, the points add up as on the hot seat.
    int  atOnceEvents = 0, groups = 0;
    bool everyone = true, atOnceAdds = true, hotSeatOff = true;
    for ( int players = 2; players <= PartyMaxPlayers; ++players )
        for ( const bool atOnce : { true, false } )
        {
            PartyS p;
            partyBegin( p, players, PartyMinEvents, 900u + static_cast<unsigned>( players ), false, 1, atOnce );
            p.m_events = { { D_SKICROSS, 0 }, { D_SHORTTRACK, 0 }, { D_SPEEDSKATE, CareerSkate500 }, { D_CURLING, 0 }, { D_JUMP, 0 }, { D_EISSTOCK, 0 } };
            Rng rng( 51u + static_cast<unsigned>( players ) );
            while ( !partyOver( p ) )
            {
                const int        event = p.m_event, at = partyAtOnceOf( p.m_events[static_cast<size_t>( event )].m_discipline, players );
                std::vector<int> runsOf( static_cast<size_t>( players ), 0 );
                int              runs = 0;
                for ( bool more = true; more; ++runs )
                {
                    const int up = p.m_up, n = partyGroup( p );
                    hotSeatOff = hotSeatOff && ( atOnce || n == 1 );
                    std::vector<int> places;
                    for ( int k = 0; k < n; ++k )
                    {
                        ++runsOf[static_cast<size_t>( up + k )];
                        places.push_back( k + 1 );
                    }
                    for ( size_t i = places.size(); i > 1; --i ) std::swap( places[i - 1], places[static_cast<size_t>( rng.below( static_cast<int>( i ) ) )] );   // the heat's order
                    if ( n == 1 ) places[0] = 1 + rng.below( 6 );
                    groups += n > 1 ? 1 : 0;
                    more = partyGroupDone( p, places ) && runs < 2 * PartyMaxPlayers;
                }
                for ( int i = 0; i < players; ++i ) everyone = everyone && runsOf[static_cast<size_t>( i )] == 1 && p.m_now[static_cast<size_t>( i )] > 0;
                everyone = everyone && runs == ( atOnce ? ( players + at - 1 ) / at : players );
                atOnceEvents += atOnce && at > 1 ? 1 : 0;
                partyScore( p );
                int total = 0, table = 0;
                for ( int i = 0; i < players; ++i )
                {
                    total += p.m_p[static_cast<size_t>( i )].m_gained.back();
                    table += partyRankPoints( players, i );
                }
                atOnceAdds = atOnceAdds && total <= table && total >= table - 3 * players;
            }
            for ( const PartyPlayerS &q : p.m_p ) everyone = everyone && q.m_places.size() == p.m_events.size();
        }
    // Two seats for four players (one pad and the keyboard): the heat of four runs as two heats of two.
    {
        PartyS p;
        partyBegin( p, 4, PartyMinEvents, 77u, false, 1, true );
        p.m_events = { { D_SKICROSS, 0 }, { D_JUMP, 0 }, { D_SHORTTRACK, 0 }, { D_CURLING, 0 }, { D_SPEEDSKATE, CareerSkate500 } };
        p.m_seats = 2;
        int runs = 0;
        while ( partyGroup( p ) == 2 && partyGroupDone( p, { 1, 2 } ) ) ++runs;
        everyone = everyone && runs == 1 && p.m_up == 4;
    }
    // The rule itself: the split screen's sports take everybody, the pair two, a match only two of two.
    const bool rule = partyAtOnceOf( D_SKICROSS, 4 ) == 4 && partyAtOnceOf( D_SHORTTRACK, 3 ) == 3 && partyAtOnceOf( D_SPEEDSKATE, 4 ) == 2 &&
                      partyAtOnceOf( D_CURLING, 2 ) == 2 && partyAtOnceOf( D_CURLING, 3 ) == 1 && partyAtOnceOf( D_JUMP, 4 ) == 1;
    v.fail( !rule, "party: the sports that run the players at once are not the ones with a split screen or a match", 0.0f );
    v.fail( !everyone, "party: at once, a player was left out of an event or ran it twice", static_cast<float>( groups ) );
    v.fail( !atOnceAdds, "party: at once, the points of an event do not add up to the table", 0.0f );
    v.fail( !hotSeatOff, "party: with \"at once\" off a group of several ran", 0.0f );
    v.fail( atOnceEvents == 0, "party: no event ran at once", 0.0f );
    v.fail( !events, "party: an evening's events are not different sports at places that exist", 0.0f );
    v.fail( !over, "party: an evening does not end after its events", static_cast<float>( evenings ) );
    v.fail( !adds, "party: the points of an event do not add up to the table", 0.0f );
    v.fail( !jokerOnce, "party: a joker was refused when new, or played twice", static_cast<float>( jokers ) );
    v.fail( !jokerDoubles, "party: the joker does not double the event's points once", 0.0f );
    v.fail( !standing, "party: the standing is not sorted, or the winner is not its first", 0.0f );
    v.fail( !lines, "party: an event has no line in one language", 0.0f );
    v.fail( ties == 0, "party: the check never had a tie", 0.0f );
    std::printf( "  %d evenings, %d events, %d jokers, %d ties; at once: %d events, %d groups of several\n", evenings, eventsRun, jokers, ties, atOnceEvents, groups );
}

}   // namespace coldgold
