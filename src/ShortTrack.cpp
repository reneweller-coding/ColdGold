/**
 * @file ShortTrack.cpp
 * @brief Short track: the bracket of rounds, the heats in the pack (the players' on the ice, the others simulated),
 *        penalties and the referee's advancement, the rink at night, camera, sound, HUD, the checks.
 * @author Rene Weller
 */
#include "ShortTrack.h"

#include "Achievements.h"
#include "Broadcast.h"
#include "Commentary.h"
#include "Highlights.h"

#include "Athletes.h"
#include "Lang.h"
#include "Race.h"
#include "ResultBoard.h"
#include "SkateSites.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <numeric>

namespace coldgold
{

namespace
{

constexpr float SimStep = 1.0f / 60.0f;   ///< the hidden heats' step (s)

/** @brief Skaters of the short track nations, to fill the field beyond the game's own list (invented names). */
const AthleteS ExtraMen[] = { { "Min-jun Seo", "KOR" },     { "Hao Lin", "CHN" },          { "Sjoerd Wiersma", "NED" }, { "Bence Kiss", "HUN" },
                              { "Ji-hoon Bae", "KOR" },     { "Yifan Zhou", "CHN" },       { "Daan Hoekstra", "NED" },  { "Olivier Gagnon", "CAN" },
                              { "Matteo Confortola", "ITA" }, { "Dong-hyun Yoo", "KOR" }, { "Wei Tang", "CHN" },       { "Levente Varga", "HUN" } };
const AthleteS ExtraWomen[] = { { "Seo-yeon Han", "KOR" },  { "Xinyi Wang", "CHN" },       { "Femke Postma", "NED" },   { "Zs\xC3\xB3" "fia Balogh", "HUN" },
                                { "Ha-eun Jeon", "KOR" },   { "Mengyao Liu", "CHN" },      { "Lotte de Boer", "NED" },  { "Kim Boutin-Lavoie", "CAN" },
                                { "Arianna Valcepina", "ITA" }, { "Su-ah Moon", "KOR" },  { "Ying Qu", "CHN" },        { "Petra Jasz", "HUN" } };

/**
 * @param[in] place  a distance
 * @return its laps
 */
float lapsOf( int place )
{
    return place == 0 ? 4.5f : place == 1 ? 9.0f : 13.5f;
}

/**
 * @brief The pace of a distance: the 500 m all out, the 1000 m faster from the half on, the 1500 m slow for long,
 *        then very fast.
 * @param[in,out] pack   the race
 * @param[in]     place  the distance
 */
void setPaceOf( PackRace &pack, int place )
{
    switch ( place )
    {
    case 0: pack.setPace( 0.96f, 0.96f, 1.0f, 0.0f ); break;
    case 1: pack.setPace( 0.68f, 0.76f, 0.95f, 0.4f ); break;
    default: pack.setPace( 0.50f, 0.60f, 0.92f, 0.5f ); break;
    }
}

/**
 * @brief A heat on its start line.
 * @param[in,out] pack     the race
 * @param[in]     o        the oval
 * @param[in]     tFinish  the finish line
 * @param[in]     place    the distance
 * @param[in]     field    everybody
 * @param[in]     who      the heat's skaters, by start position
 * @param[in]     female   the women's
 * @param[in]     seed     randomness
 * @param[out]    entries  the pack's skaters' entries
 */
void heatOnLine( PackRace &pack, const OvalS &o, float tFinish, int place, const std::vector<ShortEntryS> &field, const std::vector<int> &who, bool female,
                 unsigned seed, std::vector<int> &entries )
{
    const float laps = lapsOf( place );
    pack.start( o, true, laps * o.lap(), seed );
    setPaceOf( pack, place );
    Rng rng( seed * 7u + 1u );
    entries.clear();
    for ( size_t k = 0; k < who.size(); ++k )
    {
        const ShortEntryS &e = field[who[k]];
        SkaterS            s;
        s.m_name = e.m_name;
        s.m_nation = e.m_nation;
        s.m_human = e.m_human;
        setEngine( s, female, e.m_human >= 0 ? 1.0f : e.m_level );
        s.m_short = true;
        resetSkater( s );
        s.m_t0 = wrapT( o, tFinish - laps * o.lap() );
        s.m_d = 0.6f + 1.0f * static_cast<float>( k ) * ( who.size() > 4 ? 0.95f : 1.2f );
        s.m_stance = StanceE::START;
        nationSuit( e.m_nation, s );
        PackAiS ai;
        ai.m_line = 0.35f + 0.25f * rng.uniform();
        // The stronger go for the front earlier; on the 500 m from the start.
        ai.m_attack = place == 0 ? 0.15f + 0.5f * rng.uniform() : 0.55f + 0.35f * rng.uniform() - 0.6f * ( e.m_level - 0.95f );
        ai.m_aggression = 0.3f + 0.6f * rng.uniform();
        ai.m_spread = clampf( 0.03f + ( 1.0f - e.m_level ) * 0.6f, 0.03f, 0.09f );
        pack.add( s, ai );
        entries.push_back( who[k] );
    }
}

/** @brief A heat's outcome. */
struct OutcomeS
{
    std::vector<int>   m_order;      ///< over the line (entries), the penalised last
    std::vector<float> m_time;       ///< as m_order
    std::vector<int>   m_advanced;   ///< brought down and advanced
    int                m_falls = 0;  ///< falls
    int                m_penalties = 0;   ///< penalties
    int                m_passes = 0;      ///< overtakes
};

/**
 * @brief Reads the pack's events of a step: who is penalised, who was brought down while going through.
 * @param[in]     pack      the race
 * @param[in]     events    this step's
 * @param[in]     advance   how many of the heat go on
 * @param[in,out] penalty   per skater
 * @param[in,out] downBy    per skater: brought down while in a place that goes on
 * @param[in,out] out       counts
 */
void readEvents( const PackRace &pack, const std::vector<PackEventS> &events, int advance, std::vector<bool> &penalty, std::vector<bool> &downBy, OutcomeS &out )
{
    const std::vector<int> order = pack.order();
    for ( const PackEventS &e : events )
    {
        if ( e.m_kind == 2 && e.m_a >= 0 && !penalty[e.m_a] )
        {
            penalty[e.m_a] = true;
            ++out.m_penalties;
        }
        if ( e.m_kind == 1 )
        {
            ++out.m_falls;
            if ( e.m_b >= 0 )
            {
                int place = 0;
                for ( size_t k = 0; k < order.size(); ++k )
                    if ( order[k] == e.m_a ) place = static_cast<int>( k );
                if ( place < advance ) downBy[e.m_a] = true;
            }
        }
    }
}

/**
 * @brief The result of a heat that is over: the order, the times, the penalised to the end.
 * @param[in]  pack     the race
 * @param[in]  entries  its skaters' entries
 * @param[in]  penalty  per skater
 * @param[in]  downBy   per skater
 * @param[out] out      the outcome
 */
void heatResult( const PackRace &pack, const std::vector<int> &entries, const std::vector<bool> &penalty, const std::vector<bool> &downBy, OutcomeS &out )
{
    out.m_order.clear();
    out.m_time.clear();
    out.m_advanced.clear();
    const std::vector<int> order = pack.order();
    for ( int pass = 0; pass < 2; ++pass )
        for ( int i : order )
        {
            if ( penalty[i] != ( pass == 1 ) ) continue;
            out.m_order.push_back( entries[i] );
            const SkaterS &s = pack.skaters()[i];
            out.m_time.push_back( penalty[i] || s.m_out ? -1.0f : s.m_finish );
        }
    for ( size_t i = 0; i < entries.size(); ++i )
        if ( downBy[i] && !penalty[i] ) out.m_advanced.push_back( entries[i] );
}

/**
 * @brief A heat raced to its end without a window.
 * @param[in] o        the oval
 * @param[in] tFinish  the finish line
 * @param[in] place    the distance
 * @param[in] field    everybody
 * @param[in] who      the heat
 * @param[in] advance  how many go on
 * @param[in] female   the women's
 * @param[in] seed     randomness
 * @return the outcome
 */
OutcomeS raceHeat( const OvalS &o, float tFinish, int place, const std::vector<ShortEntryS> &field, const std::vector<int> &who, int advance, bool female,
                   unsigned seed )
{
    PackRace         pack;
    std::vector<int> entries;
    heatOnLine( pack, o, tFinish, place, field, who, female, seed, entries );
    for ( SkaterS &s : pack.skaters() ) s.m_stance = StanceE::SKATE;
    std::vector<bool>       penalty( entries.size(), false ), downBy( entries.size(), false );
    std::vector<PackEventS> events;
    OutcomeS                out;
    const SkateInputS       none[2] = {};
    std::vector<int>        last = pack.order();
    while ( !pack.allDone() && pack.clock() < 400.0f )
    {
        events.clear();
        pack.step( none, SimStep, false, events );
        readEvents( pack, events, advance, penalty, downBy, out );
        const std::vector<int> now = pack.order();
        for ( size_t k = 0; k < now.size(); ++k )
            if ( now[k] != last[k] ) ++out.m_passes;
        last = now;
    }
    out.m_passes /= 2;
    heatResult( pack, entries, penalty, downBy, out );
    return out;
}

}   // namespace

// ---- The bracket ----

void ShortBracket::start( int place, int entrants, const std::vector<int> &humans )
{
    m_place = place;
    m_entrants = entrants;
    m_humans = humans;
    m_rounds.clear();
    m_round = 0;
    m_over = false;
    std::vector<int> all( entrants );
    std::iota( all.begin(), all.end(), 0 );
    // The 1500 m: heats of six, the first three on, then semi-finals; the others heats of four, the first two on.
    if ( place == 2 )
        draw( 0, all, entrants / 6, 3 );
    else
        draw( 0, all, entrants / 4, 2 );
}

void ShortBracket::draw( int kind, const std::vector<int> &who, int heats, int advance )
{
    ShortRoundS r;
    r.m_kind = kind;
    r.m_advance = advance;
    r.m_heats.resize( heats );
    for ( size_t i = 0; i < who.size(); ++i )
    {
        const int row = static_cast<int>( i ) / heats, col = static_cast<int>( i ) % heats;
        r.m_heats[row % 2 == 0 ? col : heats - 1 - col].m_who.push_back( who[i] );
    }
    // Players still in: they all join the first one's heat (each takes the place of a computer skater, who goes to his).
    std::vector<int> in;
    for ( int h : m_humans )
        if ( std::find( who.begin(), who.end(), h ) != who.end() ) in.push_back( h );
    auto heatOfEntry = [&]( int entry )
    {
        for ( int k = 0; k < heats; ++k )
            if ( std::find( r.m_heats[k].m_who.begin(), r.m_heats[k].m_who.end(), entry ) != r.m_heats[k].m_who.end() ) return k;
        return -1;
    };
    for ( size_t i = 1; i < in.size(); ++i )
    {
        const int ha = heatOfEntry( in[0] ), hb = heatOfEntry( in[i] );
        if ( ha < 0 || hb < 0 || ha == hb ) continue;
        std::vector<int> &a = r.m_heats[ha].m_who, &b = r.m_heats[hb].m_who;
        for ( int &x : a )
            if ( std::find( in.begin(), in.end(), x ) == in.end() )
            {
                std::replace( b.begin(), b.end(), in[i], x );
                x = in[i];
                break;
            }
    }
    m_rounds.push_back( r );
}

void ShortBracket::result( int heat, const std::vector<int> &order, const std::vector<float> &times, const std::vector<int> &advanced )
{
    ShortHeatS &h = m_rounds[m_round].m_heats[heat];
    h.m_order = order;
    h.m_time = times;
    h.m_advanced = advanced;
    h.m_done = true;
}

bool ShortBracket::next()
{
    const ShortRoundS &r = m_rounds[m_round];
    for ( const ShortHeatS &h : r.m_heats )
        if ( !h.m_done ) return false;
    if ( r.m_kind == 3 )
    {
        m_over = true;
        return true;
    }
    // The qualified: the first of each heat (not penalised), and who the referee advanced; best first.
    struct QS
    {
        int   m_entry, m_place;
        float m_time;
    };
    std::vector<QS> q, rest;
    for ( const ShortHeatS &h : r.m_heats )
    {
        for ( size_t k = 0; k < h.m_order.size(); ++k )
        {
            const bool ok = h.m_time[k] >= 0.0f;
            const bool adv = std::find( h.m_advanced.begin(), h.m_advanced.end(), h.m_order[k] ) != h.m_advanced.end();
            if ( ok && static_cast<int>( k ) < r.m_advance )
                q.push_back( { h.m_order[k], static_cast<int>( k ), h.m_time[k] } );
            else if ( adv )
                q.push_back( { h.m_order[k], r.m_advance, 999.0f } );
            else if ( ok )
                rest.push_back( { h.m_order[k], static_cast<int>( k ), h.m_time[k] } );
        }
    }
    auto better = []( const QS &a, const QS &b ) { return a.m_place != b.m_place ? a.m_place < b.m_place : a.m_time < b.m_time; };
    std::sort( q.begin(), q.end(), better );
    std::sort( rest.begin(), rest.end(), better );
    std::vector<int> who;
    for ( const QS &x : q ) who.push_back( x.m_entry );
    if ( r.m_kind == 2 )
    {
        // From the semi-finals: the qualified into final A, the others who finished into final B.
        ShortRoundS f;
        f.m_kind = 3;
        f.m_advance = 0;
        f.m_heats.resize( 2 );
        f.m_heats[0].m_who = who;
        for ( const QS &x : rest ) f.m_heats[1].m_who.push_back( x.m_entry );
        m_rounds.push_back( f );
        ++m_round;
        return true;
    }
    const bool quarter = r.m_kind == 0 && m_place != 2;
    draw( quarter ? 1 : 2, who, quarter ? 4 : 2, m_place == 2 ? 3 : 2 );
    ++m_round;
    return true;
}

int ShortBracket::heatOf( int entry ) const
{
    if ( m_rounds.empty() ) return -1;
    const ShortRoundS &r = m_rounds[m_round];
    for ( size_t k = 0; k < r.m_heats.size(); ++k )
        if ( std::find( r.m_heats[k].m_who.begin(), r.m_heats[k].m_who.end(), entry ) != r.m_heats[k].m_who.end() ) return static_cast<int>( k );
    return -1;
}

std::vector<int> ShortBracket::ranking() const
{
    // From the finals back: final A, final B, then each round's eliminated by their place in the heat and time.
    std::vector<int>  out;
    std::vector<bool> placed( m_entrants, false );
    for ( int ri = static_cast<int>( m_rounds.size() ) - 1; ri >= 0; --ri )
    {
        const ShortRoundS &r = m_rounds[ri];
        if ( r.m_kind == 3 )
        {
            for ( const ShortHeatS &h : r.m_heats )
                for ( int e : h.m_done ? h.m_order : h.m_who )
                    if ( !placed[e] )
                    {
                        placed[e] = true;
                        out.push_back( e );
                    }
            continue;
        }
        struct ES
        {
            int   m_entry, m_place;
            float m_time;
        };
        std::vector<ES> el;
        for ( const ShortHeatS &h : r.m_heats )
        {
            const std::vector<int> &list = h.m_done ? h.m_order : h.m_who;
            for ( size_t k = 0; k < list.size(); ++k )
            {
                const int e = list[k];
                if ( placed[e] ) continue;
                const float t = h.m_done && k < h.m_time.size() ? h.m_time[k] : 0.0f;
                el.push_back( { e, t < 0.0f ? 99 : static_cast<int>( k ), t < 0.0f ? 999.0f : t } );
            }
        }
        std::stable_sort( el.begin(), el.end(), []( const ES &a, const ES &b ) { return a.m_place != b.m_place ? a.m_place < b.m_place : a.m_time < b.m_time; } );
        for ( const ES &x : el )
        {
            placed[x.m_entry] = true;
            out.push_back( x.m_entry );
        }
    }
    for ( int e = 0; e < m_entrants; ++e )
        if ( !placed[e] ) out.push_back( e );
    return out;
}

std::string ShortBracket::heatName( int kind, int heat )
{
    switch ( kind )
    {
    case 0: return std::string( L( "Vorlauf ", "Heat " ) ) + std::to_string( heat + 1 );
    case 1: return std::string( L( "Viertelfinale ", "Quarter-final " ) ) + std::to_string( heat + 1 );
    case 2: return std::string( L( "Halbfinale ", "Semi-final " ) ) + std::to_string( heat + 1 );
    default: return heat == 0 ? L( "Finale A", "Final A" ) : L( "Finale B", "Final B" );
    }
}

// ---- The photo finish's tape ----

namespace
{

constexpr float  TapeSeconds = 3.0f;          ///< the ring keeps this many seconds
constexpr float  TapeStep = 1.0f / 90.0f;     ///< at most one moment in this time (s)
constexpr size_t TapeFrames = 300;            ///< the ring's moments (three seconds at 90 a second, and some)
constexpr float  ReplayBefore = 0.9f;         ///< the replay begins this long before the first is over the line (s)
constexpr float  ReplayAfter = 0.6f;          ///< ... and ends this long after the second (s)
constexpr float  PastPaint = 0.12f;           ///< the line-scan's column this far past the line's middle (its paint is 8 cm wide)

}   // namespace

void ShortTape::clear()
{
    m_count = 0;
    m_head = 0;
    m_kept.clear();
    m_seen = 0;
    m_weight = -1;
    m_has = false;
    m_close = {};
    m_replayT = -1.0f;
    m_shown.clear();
}

void ShortTape::record( const std::vector<SkaterS> &skaters, float clock )
{
    if ( m_ring.size() != TapeFrames ) m_ring.resize( TapeFrames );
    if ( m_count > 0 && clock - ring( m_count - 1 ).m_t < TapeStep ) return;
    // The slot is reused: its skaters are assigned over the old ones (no new memory once the ring is round).
    FrameS &f = m_ring[m_head];
    f.m_t = clock;
    f.m_sk = skaters;
    m_head = ( m_head + 1 ) % m_ring.size();
    m_count = std::min( m_count + 1, m_ring.size() );
    while ( m_count > 2 && ring( 0 ).m_t < clock - TapeSeconds ) --m_count;
}

void ShortTape::watch( const std::vector<SkaterS> &skaters, float clock, const std::vector<bool> &penalty, const std::vector<bool> &human,
                       int advance, bool finalA, bool force )
{
    // Over the line and in the result, in the order they crossed.
    std::vector<int> over;
    for ( size_t i = 0; i < skaters.size(); ++i )
        if ( skaters[i].m_finish >= 0.0f && !skaters[i].m_out && !( i < penalty.size() && penalty[i] ) ) over.push_back( static_cast<int>( i ) );
    std::sort( over.begin(), over.end(), [&]( int a, int b ) { return skaters[a].m_finish < skaters[b].m_finish; } );
    for ( int k = m_seen; k + 1 < static_cast<int>( over.size() ); ++k )
    {
        const SkaterS &a = skaters[over[k]], &b = skaters[over[k + 1]];
        if ( clock < b.m_finish + ReplayAfter ) break;   // the replay's end is not on the tape yet
        m_seen = k + 1;
        const int   place = k + 1;
        const float margin = b.m_finish - a.m_finish;
        const bool  counts = place == 1 || ( finalA ? place <= 3 : place == advance );
        const bool  player = ( static_cast<size_t>( over[k] ) < human.size() && human[over[k]] ) ||
                            ( static_cast<size_t>( over[k + 1] ) < human.size() && human[over[k + 1]] );
        // (--photo-finish: every pair counts, the closest is shown.)
        if ( ( margin >= PhotoFinishMargin || !( counts || player ) ) && !force ) continue;
        const int weight = force ? 4 : ( counts ? 2 : 0 ) + ( player ? 1 : 0 );
        if ( m_has && ( weight < m_weight || ( weight == m_weight && margin >= m_close.m_margin ) ) ) continue;
        // The tape must reach back to shortly before the first was over the line.
        if ( m_count < 3 || ring( 0 ).m_t > a.m_finish - 0.3f ) continue;
        const float from = std::max( a.m_finish - ReplayBefore, ring( 0 ).m_t ), to = b.m_finish + ReplayAfter;
        m_kept.clear();
        for ( size_t i = 0; i < m_count; ++i )
        {
            const FrameS &f = ring( i );
            const bool    inside = f.m_t >= from && f.m_t <= to;
            const bool    edge = ( i + 1 < m_count && ring( i + 1 ).m_t > from && f.m_t < from ) || ( i > 0 && ring( i - 1 ).m_t < to && f.m_t > to );
            if ( inside || edge ) m_kept.push_back( f );
        }
        if ( m_kept.size() < 2 ) continue;
        m_from = m_kept.front().m_t;
        // Where across the track they crossed: the line's camera looks along the line to there.
        float dA = a.m_d, dB = b.m_d;
        for ( const FrameS &f : m_kept )
            if ( f.m_t <= a.m_finish )
            {
                dA = f.m_sk[over[k]].m_d;
                dB = f.m_sk[over[k + 1]].m_d;
            }
        m_lineD = 0.5f * ( dA + dB );
        m_close = {};
        m_close.m_margin = margin;
        m_close.m_nameA = a.m_name;
        m_close.m_nameB = b.m_name;
        m_close.m_timeA = a.m_finish;
        m_close.m_timeB = b.m_finish;
        m_close.m_span = to - m_from;
        m_close.m_scanFrom = std::max( 0.0f, a.m_finish - 0.05f - m_from );
        m_close.m_scanTo = std::min( m_close.m_span, b.m_finish + 0.30f - m_from );
        m_close.m_stretch = 8.0f;
        m_weight = weight;
        m_has = true;
    }
}

Vector3 ShortTape::linePoint( const OvalS &o, float tFinish ) const
{
    return ovalPoint( o, tFinish + PastPaint, m_lineD );
}

bool ShortTape::at( float t, std::vector<SkaterS> &out ) const
{
    if ( m_kept.size() < 2 || t < 0.0f ) return false;
    const float at = m_from + t;
    size_t      i = 1;
    while ( i + 1 < m_kept.size() && m_kept[i].m_t < at ) ++i;
    const FrameS &p = m_kept[i - 1], &q = m_kept[i];
    if ( p.m_sk.size() != q.m_sk.size() ) return false;
    const float f = clampf( ( at - p.m_t ) / std::max( q.m_t - p.m_t, 1e-4f ), 0.0f, 1.0f );
    out.resize( p.m_sk.size() );
    for ( size_t k = 0; k < p.m_sk.size(); ++k ) out[k] = blendSkater( p.m_sk[k], q.m_sk[k], f );
    return true;
}

bool ShortTape::replay( float t, const OvalS &o, float tFinish, Camera3D &cam )
{
    if ( t < 0.0f || !m_has || !at( t, m_shown ) )
    {
        // Over: the live camera as it was (the chase camera goes on from there next frame).
        if ( m_replayT >= 0.0f ) cam = m_live;
        m_replayT = -1.0f;
        return false;
    }
    if ( m_replayT < 0.0f ) m_live = cam;
    m_replayT = t;
    // The finish camera: in the infield on the line's own line, low, its lens along the line, so that the line runs down
    // the picture's middle and the skaters cross it from the side.
    Vector3       fwd = { 1.0f, 0.0f, 0.0f };
    const Vector3 line = ovalPoint( o, tFinish + PastPaint, m_lineD, &fwd );
    const Vector3 out = { -fwd.z, 0.0f, fwd.x };
    cam.position = line - out * 9.0f + Vector3{ 0.0f, 1.1f, 0.0f };
    cam.target = line + Vector3{ 0.0f, 0.85f, 0.0f };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 34.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    return true;
}

// ---- The checks ----

std::string ShortTrack::recordKey( int place, bool female )
{
    static const char *const names[ShortPlaces] = { "500 m", "1000 m", "1500 m" };
    return std::string( names[std::clamp( place, 0, ShortPlaces - 1 )] ) + ( female ? " (F)" : "" );
}

float ShortTrack::distanceOf( int place )
{
    return place == 0 ? 500.0f : place == 1 ? 1000.0f : 1500.0f;
}

ShortCheckS ShortTrack::simulate( int place, bool female )
{
    ShortCheckS out;
    const OvalS o = shortOval();
    const float tF = o.m_straight - 1.0f;
    out.m_laps = lapsOf( place );
    const int entrants = place == 2 ? 24 : 32;
    std::vector<ShortEntryS> field;
    for ( int i = 0; i < entrants; ++i )
    {
        ShortEntryS e;
        e.m_name = "S" + std::to_string( i );
        e.m_nation = "KOR";
        e.m_level = 1.0f - 0.06f * static_cast<float>( i ) / ( entrants - 1 );
        field.push_back( e );
    }
    ShortBracket bracket;
    bracket.start( place, entrants, {} );
    out.m_entrants = entrants;
    unsigned seed = 300u + static_cast<unsigned>( place ) * 1000u + ( female ? 77u : 0u );
    while ( !bracket.over() )
    {
        const ShortRoundS &r = bracket.rounds()[bracket.round()];
        for ( size_t h = 0; h < r.m_heats.size(); ++h )
        {
            if ( r.m_heats[h].m_who.empty() )
            {
                bracket.result( static_cast<int>( h ), {}, {}, {} );
                continue;
            }
            const OutcomeS oc = raceHeat( o, tF, place, field, r.m_heats[h].m_who, r.m_kind == 3 ? 0 : r.m_advance, female, ++seed );
            out.m_falls += oc.m_falls;
            out.m_penalties += oc.m_penalties;
            out.m_passes += oc.m_passes;
            ++out.m_heats;
            if ( r.m_kind == 3 && h == 0 && !oc.m_time.empty() ) out.m_winner = oc.m_time[0];
            bracket.result( static_cast<int>( h ), oc.m_order, oc.m_time, oc.m_advanced );
        }
        ++out.m_rounds;
        if ( !bracket.next() ) break;
    }
    const std::vector<int> rank = bracket.ranking();
    out.m_ranked = static_cast<int>( rank.size() );
    std::vector<int> seen( entrants, 0 );
    for ( int e : rank )
        if ( e >= 0 && e < entrants ) ++seen[e];
    out.m_unique = std::all_of( seen.begin(), seen.end(), []( int n ) { return n == 1; } );
    return out;
}

ShortHumanS ShortTrack::simulateHuman( int place, bool female, int difficulty, float error, float miss, bool noHand, unsigned seed )
{
    ShortHumanS      out;
    const OvalS      o = shortOval();
    const float      tF = o.m_straight - 1.0f;
    const float      best = difficulty == 0 ? 0.935f : difficulty == 1 ? 0.97f : 1.0f;
    std::vector<ShortEntryS> field;
    std::vector<int>         who;
    for ( int i = 0; i < 5; ++i )
    {
        ShortEntryS e;
        e.m_name = "S" + std::to_string( i );
        e.m_nation = "KOR";
        e.m_level = best - 0.012f * static_cast<float>( i );
        e.m_human = i == 2 ? 0 : -1;
        field.push_back( e );
        who.push_back( i );
    }
    PackRace pack;
    std::vector<int> entries;
    heatOnLine( pack, o, tF, place, field, who, female, seed, entries );
    Rng       rng( seed * 13u + 5u );
    TapPilotS pilot;
    pilot.m_error = error;
    pilot.m_miss = miss;
    const float window = difficulty == 0 ? 0.20f : difficulty == 1 ? 0.14f : 0.10f;
    for ( SkaterS &s : pack.skaters() )
    {
        s.m_stance = StanceE::SKATE;
        s.m_stride.m_window = window;
        s.m_pull = s.m_human >= 0 ? ( difficulty == 0 ? 0.6f : difficulty == 1 ? 0.85f : 1.0f ) : 1.0f;
        s.m_cruise = place == 0 ? 0.95f : place == 1 ? 0.90f : 0.80f;
        s.m_autoLunge = s.m_human >= 0 && difficulty == 0;
    }
    std::vector<bool>       penalty( entries.size(), false ), downBy( entries.size(), false );
    std::vector<PackEventS> events;
    OutcomeS                oc;
    SkateInputS             in[4] = {};
    int                     me = 0;
    for ( size_t i = 0; i < pack.skaters().size(); ++i )
        if ( pack.skaters()[i].m_human == 0 ) me = static_cast<int>( i );
    pack.setHelp( difficulty == 0, difficulty );
    PassPilotS passer;
    passer.m_error = error;
    const float holdShift = error * rng.range( -1.0f, 1.0f );   // his hand comes a little early or late, the same in every curve
    while ( !pack.allDone() && pack.clock() < 400.0f )
    {
        const SkaterS &k = pack.skaters()[me];
        const float    t = trackOf( o, k );
        tapPilot( k, pilot, rng, curveBlend( o, t, 2.5f, 2.0f ), false, SimStep, in[0] );
        in[0].m_hold = !noHand && curveBlend( o, wrapT( o, t - k.m_v * holdShift ), 5.0f, 1.0f ) > 0.2f;
        const float toGo = pack.finishP() - k.m_p;
        in[0].m_press = ( toGo < 0.40f * std::max( k.m_v, 1.0f ) && toGo > 0.0f && k.m_lunge < 0.0f ) || ( miss <= 1.5f && passPilot( pack.cueOf( me ), passer, rng ) );
        events.clear();
        pack.step( in, SimStep, false, events );
        readEvents( pack, events, 2, penalty, downBy, oc );
        for ( const PackEventS &e : events )
            if ( e.m_kind == 1 && e.m_a == me ) out.m_fell = true;
    }
    heatResult( pack, entries, penalty, downBy, oc );
    out.m_size = static_cast<int>( oc.m_order.size() );
    for ( size_t k = 0; k < oc.m_order.size(); ++k )
        if ( oc.m_order[k] == 2 )
        {
            out.m_rank = static_cast<int>( k ) + 1;
            out.m_time = oc.m_time[k];
        }
    out.m_finished = pack.skaters()[me].m_finish >= 0.0f;
    out.m_penalised = penalty[me];
    out.m_winner = oc.m_time.empty() ? 0.0f : oc.m_time[0];
    return out;
}

void ShortTrack::check( VerdictS &v )
{
    std::printf( "\n=== Short track ===\n" );
    struct RangeS
    {
        int   m_place;    // the distance
        bool  m_female;   // the women's
        float m_lo, m_hi; // the final's winning time (s)
        int   m_rounds;   // rounds
    };
    const RangeS ranges[] = { { 0, false, 39.5f, 43.0f, 4 }, { 1, false, 81.0f, 90.0f, 4 }, { 2, false, 128.0f, 142.0f, 3 },
                              { 0, true, 41.5f, 45.5f, 4 },  { 1, true, 85.0f, 95.0f, 4 },  { 2, true, 134.0f, 150.0f, 3 } };
    for ( const RangeS &r : ranges )
    {
        const ShortCheckS c = simulate( r.m_place, r.m_female );
        const std::string name = std::to_string( static_cast<int>( distanceOf( r.m_place ) ) ) + " m" + ( r.m_female ? " (women)" : "" );
        std::printf( "%-16s final won in %s, %.1f laps; %d skaters, %d rounds, %d heats, all ranked once: %s; overtakes %d, falls %d, penalties %d\n",
                     name.c_str(), raceClock( c.m_winner ).c_str(), c.m_laps, c.m_entrants, c.m_rounds, c.m_heats, c.m_unique ? "yes" : "NO", c.m_passes, c.m_falls,
                     c.m_penalties );
        v.fail( c.m_winner < r.m_lo || c.m_winner > r.m_hi, "short track: " + name + " winning time out of range (s)", c.m_winner );
        v.fail( std::fabs( c.m_laps * shortOval().lap() - distanceOf( r.m_place ) ) > 1.0f, "short track: " + name + " laps don't make the distance (m)",
                c.m_laps * shortOval().lap() );
        v.fail( c.m_rounds != r.m_rounds, "short track: " + name + " rounds", static_cast<float>( c.m_rounds ) );
        v.fail( c.m_ranked != c.m_entrants || !c.m_unique, "short track: " + name + " not everybody ranked once", static_cast<float>( c.m_ranked ) );
        v.fail( c.m_passes < c.m_heats, "short track: " + name + " hardly any overtaking", static_cast<float>( c.m_passes ) );
        v.fail( c.m_penalties > c.m_heats, "short track: " + name + " too many penalties", static_cast<float>( c.m_penalties ) );
        v.fail( c.m_falls > c.m_heats, "short track: " + name + " too many falls", static_cast<float>( c.m_falls ) );
    }

    // Three and four players: they start in one heat and stay together while they are in; four humans in a heat race
    // it (the computer's hands) with all four ranked, and the competition ranks everybody once.
    for ( int humans = 3; humans <= 4; ++humans )
    {
        const OvalS o = shortOval();
        const float tF = o.m_straight - 1.0f;
        std::vector<ShortEntryS> field;
        std::vector<int>         who;
        for ( int i = 0; i < 32; ++i )
        {
            ShortEntryS e;
            e.m_name = "S" + std::to_string( i );
            e.m_nation = "KOR";
            e.m_level = 1.0f - 0.06f * static_cast<float>( i ) / 31.0f;
            if ( i >= 5 && i < 5 + humans ) e.m_human = i - 5, who.push_back( i );
            field.push_back( e );
        }
        ShortBracket bracket;
        bracket.start( 0, 32, who );
        bool together = true;
        int  ranked = 0, heats = 0;
        unsigned seed = 900u + humans;
        while ( !bracket.over() )
        {
            const ShortRoundS &r = bracket.rounds()[bracket.round()];
            int                heatOfFirst = -1;
            int                inRound = 0;
            for ( int e : who )
            {
                const int hh = bracket.heatOf( e );
                if ( hh < 0 ) continue;
                ++inRound;
                if ( heatOfFirst < 0 ) heatOfFirst = hh;
                together = together && ( r.m_kind == 3 || hh == heatOfFirst );   // (the finals A and B may split them)
            }
            if ( bracket.round() == 0 )
                v.fail( inRound != humans, "short track: not every player is in round one", static_cast<float>( inRound ) );
            for ( size_t h = 0; h < r.m_heats.size(); ++h )
            {
                if ( r.m_heats[h].m_who.empty() )
                {
                    bracket.result( static_cast<int>( h ), {}, {}, {} );
                    continue;
                }
                std::vector<ShortEntryS> hands = field;   // the computer's hands for the players' skaters too
                for ( ShortEntryS &x : hands ) x.m_human = -1;
                const OutcomeS oc = raceHeat( o, tF, 0, hands, r.m_heats[h].m_who, r.m_kind == 3 ? 0 : r.m_advance, false, ++seed );
                if ( static_cast<int>( h ) == heatOfFirst && bracket.round() == 0 )
                {
                    ranked = static_cast<int>( oc.m_order.size() );
                    std::printf( "%d players in one heat: %zu ranked, winner %s\n", humans, oc.m_order.size(), raceClock( oc.m_time[0] ).c_str() );
                }
                ++heats;
                bracket.result( static_cast<int>( h ), oc.m_order, oc.m_time, oc.m_advanced );
            }
            if ( !bracket.next() ) break;
        }
        const std::vector<int> rank = bracket.ranking();
        std::vector<int>       seen( 32, 0 );
        for ( int e : rank )
            if ( e >= 0 && e < 32 ) ++seen[e];
        v.fail( !together, "short track: the players are not in one heat", static_cast<float>( humans ) );
        v.fail( ranked != 4, "short track: a heat of players does not rank four", static_cast<float>( ranked ) );
        v.fail( rank.size() != 32 || !std::all_of( seen.begin(), seen.end(), []( int n ) { return n == 1; } ),
                "short track: not everybody ranked once with several players", static_cast<float>( rank.size() ) );
    }

    // The player's taps: a coarse player (taps and the hand on the ice at the moments shown, 0.125 s off, no stick) skates
    // the heat to its end on the easy and the normal level without a penalty, mid-field on normal; one who does
    // nothing does not do well.
    std::printf( "\n--- the player's taps ---\n" );
    for ( int place = 0; place < ShortPlaces; ++place )
        for ( int diff = 0; diff < 2; ++diff )
        {
            int   finished = 0, penalised = 0, fell = 0, rankSum = 0, idleBest = 9;
            float gapSum = 0.0f;
            const int runs = 4;
            for ( int k = 0; k < runs; ++k )
            {
                const ShortHumanS h = simulateHuman( place, false, diff, 0.125f, 0.06f, false, 40u + static_cast<unsigned>( k ) * 17u + static_cast<unsigned>( place ) );
                finished += h.m_finished ? 1 : 0;
                penalised += h.m_penalised ? 1 : 0;
                fell += h.m_fell ? 1 : 0;
                rankSum += h.m_rank;
                gapSum += h.m_time > 0.0f ? h.m_time - h.m_winner : 99.0f;
                const ShortHumanS idle = simulateHuman( place, false, diff, 0.0f, 2.0f, true, 70u + static_cast<unsigned>( k ) );
                idleBest = std::min( idleBest, idle.m_finished && !idle.m_penalised ? idle.m_rank : 9 );
            }
            std::printf( "%4d m %-6s finished %d/%d, penalties %d, falls %d, mean place %.1f of 5 (%.2f s behind the winner), doing nothing at best place %d\n", static_cast<int>( distanceOf( place ) ),
                         diff == 0 ? "easy" : "normal", finished, runs, penalised, fell, static_cast<float>( rankSum ) / runs, gapSum / runs, idleBest );
            v.fail( finished < runs, "short track taps: a coarse player does not finish a heat", static_cast<float>( finished ) );
            v.fail( penalised > 0, "short track taps: a coarse player is penalised", static_cast<float>( penalised ) );
            v.fail( fell > 0, "short track taps: a coarse player falls", static_cast<float>( fell ) );
            v.fail( diff == 1 && ( static_cast<float>( rankSum ) / runs < 2.0f || static_cast<float>( rankSum ) / runs > 4.0f ), "short track taps: a coarse player on normal is not mid-field (place)",
                    static_cast<float>( rankSum ) / runs );
            v.fail( idleBest <= 3, "short track taps: doing nothing finishes in the top three", static_cast<float>( idleBest ) );
        }

    // The photo finish: heats of five of one strength until two cross within a tenth for a place that counts. The tape
    // keeps it; its replay shows the winner's blade at the line at his time and leaves the live pack alone; the camera
    // looks along the line while it runs, and is the live one again, exactly, when it ends.
    std::printf( "\n--- the photo finish ---\n" );
    {
        const OvalS              o = shortOval();
        const float              tF = o.m_straight - 1.0f;
        std::vector<ShortEntryS> five( 5 );
        for ( int i = 0; i < 5; ++i )
        {
            five[i].m_name = std::string( "Skater " ) + static_cast<char>( 'A' + i );
            five[i].m_nation = "NED";
        }
        const std::vector<int> who = { 0, 1, 2, 3, 4 };
        int                    heats = 0;
        bool                   found = false;
        for ( unsigned seed = 1; seed <= 80 && !found; ++seed )
        {
            PackRace         pack;
            std::vector<int> entries;
            heatOnLine( pack, o, tF, 0, five, who, false, seed * 13u + 1u, entries );
            for ( SkaterS &s : pack.skaters() ) s.m_stance = StanceE::SKATE;
            std::vector<bool>       penalty( 5, false ), downBy( 5, false ), human( 5, false );
            std::vector<PackEventS> events;
            OutcomeS                counts;
            const SkateInputS       none[2] = {};
            ShortTape               tape;
            float                   after = 0.0f;
            while ( after < 1.0f && pack.clock() < 200.0f )
            {
                events.clear();
                pack.step( none, SimStep, true, events );
                readEvents( pack, events, 2, penalty, downBy, counts );
                tape.record( pack.skaters(), pack.clock() );
                tape.watch( pack.skaters(), pack.clock(), penalty, human, 2, false, false );
                if ( pack.allDone() ) after += SimStep;
            }
            ++heats;
            if ( !tape.has() ) continue;
            found = true;
            const CloseFinishS &cf = tape.close();
            std::printf( "a close finish in heat %d: %s %s, %s %s, margin %.3f s, replay %.2f s (scan %.2f .. %.2f), %d moments on the tape\n", heats,
                         cf.m_nameA.c_str(), raceClock( cf.m_timeA ).c_str(), cf.m_nameB.c_str(), raceClock( cf.m_timeB ).c_str(), cf.m_margin, cf.m_span,
                         cf.m_scanFrom, cf.m_scanTo, tape.frames() );
            v.fail( cf.m_margin < 0.0f || cf.m_margin >= PhotoFinishMargin || cf.m_timeB < cf.m_timeA, "short track photo finish: the margin is not a close finish's",
                    cf.m_margin );
            v.fail( cf.m_nameA.empty() || cf.m_nameA == cf.m_nameB, "short track photo finish: the two are not named", 0.0f );
            v.fail( cf.m_span < 1.2f || cf.m_span > 2.0f || cf.m_scanFrom >= cf.m_scanTo || cf.m_scanTo > cf.m_span, "short track photo finish: the replay's window",
                    cf.m_span );
            // The replay at the winner's time: his leading blade at the line.
            const std::vector<SkaterS> live = pack.skaters();
            std::vector<SkaterS>       then;
            const bool                 ok = tape.at( cf.m_scanFrom + 0.05f, then );
            float                      gap = 99.0f;
            for ( const SkaterS &s : then )
                if ( s.m_name == cf.m_nameA ) gap = s.m_p + bladeLead( s ) - pack.finishP();
            std::printf( "the winner's blade at his time in the replay: %+.2f m from the line\n", gap );
            v.fail( !ok || std::fabs( gap ) > 0.3f, "short track photo finish: the replay does not show the winner at the line at his time", gap );
            // The camera: along the line while the replay runs, the live one again after it.
            Camera3D cam = {};
            cam.position = { 3.0f, 9.0f, 21.0f };
            cam.target = { 1.0f, 0.5f, 2.0f };
            cam.up = { 0.0f, 1.0f, 0.0f };
            cam.fovy = 47.0f;
            cam.projection = CAMERA_PERSPECTIVE;
            const Camera3D was = cam;
            const bool     runs = tape.replay( 0.6f, o, tF, cam ) && tape.replaying();
            Vector3        fwd{};
            ovalPoint( o, tF, 2.0f, &fwd );
            const Vector3 look = Vector3Normalize( cam.target - cam.position );
            const Vector3 line = tape.linePoint( o, tF );
            const float   along = std::fabs( Vector3DotProduct( Vector3Normalize( Vector3{ look.x, 0.0f, look.z } ), fwd ) );
            const float   aside = std::fabs( Vector3DotProduct( line - cam.position, fwd ) );
            v.fail( !runs || along > 0.01f || aside > 0.01f, "short track photo finish: the replay's camera does not look along the line", along + aside );
            const bool ends = !tape.replay( -1.0f, o, tF, cam ) && !tape.replaying();
            const bool back = std::memcmp( &cam, &was, sizeof( Camera3D ) ) == 0;
            v.fail( !ends || !back, "short track photo finish: replayAt( -1 ) does not give the live camera back", back ? 0.0f : 1.0f );
            bool same = live.size() == pack.skaters().size();
            for ( size_t i = 0; same && i < live.size(); ++i )
                same = live[i].m_p == pack.skaters()[i].m_p && live[i].m_finish == pack.skaters()[i].m_finish;
            v.fail( !same, "short track photo finish: the replay touches the live pack", 0.0f );
        }
        v.fail( !found, "short track photo finish: none in heats of five of one strength", static_cast<float>( heats ) );
    }
}

// ---- The sport ----

ShortTrack::ShortTrack( SportContextS &c, int place )
{
    // A place is a venue and a distance in one number (SkateSites.h); the old places are the classic rink's distances.
    const int sites = static_cast<int>( shortSites().size() );
    m_site = std::clamp( place / ShortPlaces, 0, sites - 1 );
    m_place = std::clamp( place, 0, ShortPlaces * sites - 1 ) % ShortPlaces;
    const SkateSiteS &site = shortSites()[m_site];
    m_female = c.m_settings.m_female;
    m_distance = distanceOf( m_place );
    m_quick = c.m_event && !c.m_drill ? c.m_quick : 0;
    m_players = std::clamp( c.m_settings.m_players, 1, c.m_event && m_quick != 2 ? 2 : MaxPlayers );   // a party's heat: up to four
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_demo = c.m_launch.m_demo;
    m_assistPass = assist( c, AssistE::SECOND );
    m_event = c.m_event;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    m_design = c.m_settings.m_design;
    m_rng.reseed( static_cast<unsigned>( GetTime() * 1000.0 ) + 11u + static_cast<unsigned>( m_place ) * 71u );
    if ( m_demo || c.m_launch.m_quitAfter > 0.0f ) m_rng.reseed( 4321u + static_cast<unsigned>( m_place ) );
    if ( c.m_weatherSeed ) m_rng.reseed( c.m_weatherSeed + static_cast<unsigned>( m_place ) * 71u );   // a day's challenge: the same field
    m_oval = shortOval();
    m_tFinish = m_oval.m_straight - 1.0f;
    const int  weather = weatherOf( c, site.m_weather );
    const bool indoor = !site.m_classic && site.m_hall != HallKindE::OPEN_AIR;
    m_light = lightPreset( weather );
    std::vector<CrossLineS> lines;
    lines.push_back( { m_tFinish, 0.0f, m_oval.m_width + 0.3f, 0.08f, { 200, 30, 36, 255 } } );
    for ( int p = 0; p < ShortPlaces; ++p )
    {
        const float t0 = wrapT( m_oval, m_tFinish - lapsOf( p ) * m_oval.lap() );
        if ( std::fabs( t0 - m_tFinish ) > 0.5f ) lines.push_back( { t0, 0.0f, m_oval.m_width + 0.3f, 0.05f, { 30, 60, 150, 255 } } );
    }
    if ( site.m_classic )
    {
        m_light = lightPreset( weatherOf( c, W_NIGHT ) );
        m_venue.buildShort( m_oval, lines, 5u );
        setIcePace( 1.0f );
    }
    else
    {
        m_venue.buildShortSite( site, m_oval, lines, 21u + static_cast<unsigned>( m_site ) * 5u, !indoor && weather == W_NIGHT, siteQuality( c.m_settings.m_graphics ) );
        m_light = m_venue.hallLight( indoor ? -1 : weather );
        setIcePace( siteIcePace( site ) );
    }
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );   // the arena under its lights
    m_meshes.build();
    newCompetition();
}

ShortTrack::~ShortTrack()
{
    setIcePace( 1.0f );
    m_venue.unload();
    m_meshes.unload();
}

void ShortTrack::say( const std::string &text, int player )
{
    m_message = text;
    m_messageTime = 0.0f;
    m_messageFor = player;
}

const SkaterS *ShortTrack::skaterOf( int human ) const
{
    if ( m_phase != PhaseE::READY && m_phase != PhaseE::RACE && m_phase != PhaseE::HEAT && m_phase != PhaseE::LINEUP ) return nullptr;
    for ( const SkaterS &s : m_pack.skaters() )
        if ( s.m_human == human ) return &s;
    return nullptr;
}

void ShortTrack::newCompetition()
{
    // The field: the game's invented athletes and short track skaters of the strong nations; seeded best first, by the
    // nations' strength on the short track with chance (Korea, China, Canada, the Netherlands mostly at the top).
    const int entrants = m_place == 2 ? 24 : 32;
    const int others = entrants - m_players;
    const unsigned pick = m_rng.below( 100000 ) + 5u;
    std::vector<AthleteS> names = pickAthletes( m_female, std::min( others, 24 ), pick );
    for ( const AthleteS &a : m_female ? ExtraWomen : ExtraMen )
        if ( static_cast<int>( names.size() ) < others ) names.push_back( a );
    orderByNation( names, NationSportE::SHORT_TRACK, pick );
    const float best = m_difficulty == 0 ? 0.935f : m_difficulty == 1 ? 0.97f : 1.0f;
    m_field.clear();
    for ( int i = 0; i < others; ++i )
    {
        ShortEntryS e;
        e.m_name = names[i].m_name;
        e.m_nation = names[i].m_nation;
        e.m_level = best - 0.06f * static_cast<float>( i ) / std::max( 1, others - 1 );
        m_field.push_back( e );
    }
    // The players seeded in the upper middle of the field.
    std::vector<int> humans;
    const int        seedAt = entrants / 3;
    for ( int h = 0; h < m_players; ++h )
    {
        ShortEntryS e;
        e.m_name = Race::humanName( h, m_players );
        e.m_human = h;
        e.m_level = 1.0f;
        m_field.insert( m_field.begin() + seedAt + h, e );
    }
    for ( int i = 0; i < static_cast<int>( m_field.size() ); ++i )
        if ( m_field[i].m_human >= 0 ) humans.push_back( i );
    m_bracket.start( m_place, entrants, humans );
    for ( int p = 0; p < MaxPlayers; ++p ) m_heatOut[p] = m_newBest[p] = false;
    m_heat = -1;
    for ( int e : humans ) m_heat = std::max( m_heat, m_bracket.heatOf( e ) );
    raceOthers();
    lineUp();
}

void ShortTrack::raceOthers()
{
    const ShortRoundS &r = m_bracket.rounds()[m_bracket.round()];
    for ( size_t h = 0; h < r.m_heats.size(); ++h )
    {
        if ( static_cast<int>( h ) == m_heat || r.m_heats[h].m_done ) continue;
        if ( r.m_heats[h].m_who.empty() )
        {
            m_bracket.result( static_cast<int>( h ), {}, {}, {} );
            continue;
        }
        const OutcomeS oc = raceHeat( m_oval, m_tFinish, m_place, m_field, r.m_heats[h].m_who, r.m_kind == 3 ? 0 : r.m_advance, m_female, m_rng.below( 100000 ) + 9u );
        for ( size_t k = 0; k < oc.m_order.size(); ++k )
        {
            ShortEntryS &e = m_field[oc.m_order[k]];
            if ( oc.m_time[k] > 0.0f && ( e.m_best <= 0.0f || oc.m_time[k] < e.m_best ) ) e.m_best = oc.m_time[k];
        }
        m_bracket.result( static_cast<int>( h ), oc.m_order, oc.m_time, oc.m_advanced );
    }
}

void ShortTrack::lineUp()
{
    m_phase = PhaseE::LINEUP;
    m_phaseTime = 0.0f;
    m_falseStarts = 0;
    m_message.clear();
    if ( m_heat < 0 ) return;
    const ShortHeatS &h = m_bracket.rounds()[m_bracket.round()].m_heats[m_heat];
    heatOnLine( m_pack, m_oval, m_tFinish, m_place, m_field, h.m_who, m_female, m_rng.below( 100000 ) + 3u, m_packEntry );
    m_gridHumans = 0;
    for ( const SkaterS &s : m_pack.skaters() ) m_gridHumans += s.m_human >= 0 ? 1 : 0;
    m_pack.setHelp( m_assistPass, m_difficulty );
    for ( SkaterS &s : m_pack.skaters() )
    {
        s.m_stance = StanceE::STAND;
        s.m_stride.m_window = m_difficulty == 0 ? 0.20f : m_difficulty == 1 ? 0.14f : 0.10f;
        s.m_pull = s.m_human >= 0 ? ( m_difficulty == 0 ? 0.6f : m_difficulty == 1 ? 0.85f : 1.0f ) : 1.0f;
        s.m_cruise = m_place == 0 ? 0.95f : m_place == 1 ? 0.90f : 0.80f;   // the pace of the distance; the sprint adds the rest
        s.m_autoLunge = s.m_human >= 0 && m_difficulty == 0;
        if ( s.m_human >= 0 && m_players > 2 )
        {
            // Three or four: everybody in his colour, as the chips and the frames of his quarter.
            s.m_suitA = playerColor( s.m_human );
            s.m_suitB = { 245, 245, 245, 255 };
            s.m_suitC = { 40, 40, 46, 255 };
        }
        else if ( s.m_human == 0 )
        {
            const OutfitS look = designOutfit( m_design, m_female, false );
            s.m_suitA = look.m_suitA;
            s.m_suitB = look.m_suitB;
            s.m_suitC = look.m_suitC;
        }
        else if ( s.m_human == 1 )
        {
            s.m_suitA = { 200, 30, 40, 255 };
            s.m_suitB = { 245, 245, 245, 255 };
            s.m_suitC = { 40, 40, 46, 255 };
        }
    }
    m_penalty.assign( m_pack.skaters().size(), false );
    m_downBy.assign( m_pack.skaters().size(), false );
    for ( bool &w : m_wasLast ) w = false;
    m_tape.clear();
    m_closeOffered = false;
    m_closeReady = false;
    for ( bool &n : m_lungeNoted ) n = false;
    m_seats.assign( m_players );
    // The announcer: the round (from the quarter-finals on), then to the start.
    const int kind = m_bracket.rounds()[m_bracket.round()].m_kind;
    if ( kind >= 1 ) commentary().round( kind == 1 ? RoundE::QUARTER : kind == 2 ? RoundE::SEMI : m_heat == 0 ? RoundE::FINAL : RoundE::SMALL_FINAL );
    commentary().go( GoE::MARKS );
}

void ShortTrack::finishHeat( SportContextS &c )
{
    OutcomeS oc;
    heatResult( m_pack, m_packEntry, m_penalty, m_downBy, oc );
    for ( size_t k = 0; k < oc.m_order.size(); ++k )
    {
        ShortEntryS &e = m_field[oc.m_order[k]];
        if ( oc.m_time[k] > 0.0f && ( e.m_best <= 0.0f || oc.m_time[k] < e.m_best ) ) e.m_best = oc.m_time[k];
        // The players' best times.
        if ( e.m_human >= 0 && !m_demo && oc.m_time[k] > 0.0f )
        {
            const std::string key = recordKey( m_place, m_female );
            RecordS          &rec = c.m_settings.record( "shorttrack", key );
            if ( rec.m_time <= 0.0f || oc.m_time[k] < rec.m_time )
            {
                rec.m_time = oc.m_time[k];
                m_newBest[e.m_human] = true;
                c.m_settings.logRecord( "shorttrack:" + key, oc.m_time[k] );
                steamScore( "shorttrack:" + key, static_cast<int>( oc.m_time[k] * 1000.0f ), true );
                c.m_audio.fanfare( false );
            }
        }
    }
    // The achievements: a heat won without a penalty or a fall, a heat won after being last.
    if ( !oc.m_order.empty() && oc.m_time[0] > 0.0f )
        for ( size_t i = 0; i < m_pack.skaters().size(); ++i )
        {
            if ( m_pack.skaters()[i].m_human < 0 || m_packEntry[i] != oc.m_order[0] || m_penalty[i] ) continue;
            if ( !m_downBy[i] && !m_pack.skaters()[i].m_out ) unlockAchievement( c.m_settings, "SHORTTRACK_CLEAN" );
            if ( m_wasLast[m_pack.skaters()[i].m_human] ) unlockAchievement( c.m_settings, "SHORTTRACK_COMEBACK" );
        }
    m_bracket.result( m_heat, oc.m_order, oc.m_time, oc.m_advanced );
    c.m_audio.cowbells( 3.0f );
    // The announcer: the first player's place in the heat; the commentator: through or out.
    const ShortRoundS &round = m_bracket.rounds()[m_bracket.round()];
    for ( size_t k = 0; k < oc.m_order.size(); ++k )
        if ( m_field[oc.m_order[k]].m_human == 0 )
        {
            if ( oc.m_time[k] <= 0.0f )
            {
                commentary().between( true );
                break;
            }
            commentary().place( static_cast<int>( k ) + 1 );
            commentary().duel( round.m_kind == 3 ? k == 0 : static_cast<int>( k ) < round.m_advance, -1.0f );
        }
}

void ShortTrack::nextRound()
{
    if ( !m_bracket.next() ) return;
    // The players still in? Their heat in the new round; when none is left, the rest is raced at once.
    while ( !m_bracket.over() )
    {
        m_heat = -1;
        for ( size_t i = 0; i < m_field.size(); ++i )
            if ( m_field[i].m_human >= 0 ) m_heat = std::max( m_heat, m_bracket.heatOf( static_cast<int>( i ) ) );
        raceOthers();
        if ( m_heat >= 0 )
        {
            lineUp();
            return;
        }
        if ( !m_bracket.next() ) break;
    }
    m_phase = PhaseE::OVER;
    m_phaseTime = 0.0f;
}

const ShortHeatS *ShortTrack::quickHeat() const
{
    if ( m_heat < 0 || m_bracket.rounds().empty() ) return nullptr;
    const ShortRoundS &r = m_bracket.rounds()[static_cast<size_t>( m_bracket.round() )];
    if ( m_heat >= static_cast<int>( r.m_heats.size() ) || !r.m_heats[static_cast<size_t>( m_heat )].m_done ) return nullptr;
    return &r.m_heats[static_cast<size_t>( m_heat )];
}

PodiumS ShortTrack::podium() const
{
    PodiumS p;
    if ( m_quick == 2 )
    {
        // The party's heat: its first three.
        const ShortHeatS *h = m_eventOver ? quickHeat() : nullptr;
        for ( size_t k = 0; h && k < h->m_order.size() && p.m_count < 3; ++k )
        {
            const ShortEntryS &e = m_field[static_cast<size_t>( h->m_order[k] )];
            p.m_name[p.m_count] = e.m_name;
            p.m_nation[p.m_count] = e.m_nation;
            p.m_human[p.m_count] = e.m_human;
            ++p.m_count;
        }
        return p;
    }
    if ( !m_bracket.over() ) return p;
    for ( int e : m_bracket.ranking() )
    {
        if ( p.m_count >= 3 ) break;
        p.m_name[p.m_count] = m_field[e].m_name;
        p.m_nation[p.m_count] = m_field[e].m_nation;
        p.m_human[p.m_count] = m_field[e].m_human;
        ++p.m_count;
    }
    return p;
}

int ShortTrack::humanPlace( int human ) const
{
    if ( m_quick == 2 )
    {
        // The party's heat: the order over the line (the penalised last).
        const ShortHeatS *h = quickHeat();
        for ( size_t k = 0; h && k < h->m_order.size(); ++k )
            if ( m_field[static_cast<size_t>( h->m_order[k] )].m_human == human ) return static_cast<int>( k ) + 1;
        return 0;
    }
    if ( !m_bracket.over() ) return 0;
    const std::vector<int> rank = m_bracket.ranking();
    for ( size_t k = 0; k < rank.size(); ++k )
        if ( m_field[rank[k]].m_human == human ) return static_cast<int>( k ) + 1;
    return 0;
}

std::string ShortTrack::guide( const SportContextS &c ) const
{
    if ( m_demo ) return "";
    const bool        pad = m_controls.padOf( 0 );
    const std::string hold = holdKey( pad, c.m_settings, m_players, 0 );
    const SkaterS    *s = skaterOf( 0 );
    switch ( m_phase )
    {
    case PhaseE::LINEUP: return hold + L( ": an den Start \xE2\x80\x93 die Ersten des Laufs kommen weiter", ": to the start \xE2\x80\x93 the first of the heat go on" );
    case PhaseE::READY: return L( "Ruhig halten bis zum Schuss", "Keep still until the gun" );
    case PhaseE::RACE:
        if ( !s || s->m_finish >= 0.0f ) return "";
        if ( m_pack.finishP() - s->m_p < 30.0f )
            return m_difficulty == 0 ? std::string( L( "Gleich ist das Ziel \xE2\x80\x93 die Kufe wirft der L\xC3\xA4ufer selbst vor", "The line is near \xE2\x80\x93 the blade goes forward by itself" ) )
                                     : hold + L( " noch einmal dr\xC3\xBC" "cken, wenn \xE2\x80\x9E" "Jetzt\xE2\x80\x9C erscheint: Kufe vor", " pressed again when \xE2\x80\x9CNow\xE2\x80\x9D shows: blade forward" );
        if ( s->m_curve > 0.5f )
            return hold + L( " halten: die Hand aufs Eis \xE2\x80\x93 enger und schneller durch die Kurve; weiter im Takt antippen", " held: the hand on the ice \xE2\x80\x93 tighter and faster through the curve; keep tapping in rhythm" );
        if ( m_pack.cueOf( static_cast<int>( s - m_pack.skaters().data() ) ).m_on )
            return hold + L( " auf dem Ring: ausscheren und vorbei \xE2\x80\x93 gut getimt mit einem Schub", " on the ring: swing out and past \xE2\x80\x93 well timed with a burst of power" );
        return L( "Die Linie h\xC3\xA4lt der L\xC3\xA4ufer selbst; vor dem Vordermann erscheint ein Ring zum \xC3\x9C" "berholen (Stick optional: selbst die Linie w\xC3\xA4hlen)",
                  "The skater keeps his line himself; behind a slower one a ring shows for the overtake (stick optional: choose the line yourself)" );
    default: return "";
    }
}

void ShortTrack::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( m_messageTime >= 0.0f ) m_messageTime += dt;
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    if ( in.m_camera ) m_view = ( m_view + 1 ) % 3;
    m_controls.readMany( in, c.m_settings, m_players, m_in );
    m_seats.assign( m_players );
    // Only the action (or Enter) moves on: the triggers push, a push must never start or skip anything.
    const bool press = m_in[0].m_press || m_in[1].m_press || m_in[2].m_press || m_in[3].m_press;
    std::vector<PackEventS> events;
    switch ( m_phase )
    {
    case PhaseE::LINEUP:
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "intro" );
        if ( ( press && m_phaseTime > 0.8f ) || ( m_demo && m_phaseTime > 3.0f ) )
        {
            m_phase = PhaseE::READY;
            tutorialEvent( c, "ready" );
            m_phaseTime = 0.0f;
            m_gunAt = 1.1f + 0.6f * m_rng.uniform();
            c.m_audio.beep( false );
            commentary().go( GoE::SET );
            for ( SkaterS &s : m_pack.skaters() ) s.m_stance = StanceE::START, s.m_stanceTime = 0.0f;
        }
        break;
    case PhaseE::READY:
    {
        int jumped = -1;
        if ( !m_demo && m_phaseTime > 0.25f )
            for ( int h = 0; h < m_players; ++h )
                if ( m_in[h].m_pushL > 0.35f || m_in[h].m_pushR > 0.35f ) jumped = h;
        if ( jumped >= 0 )
        {
            // A false start: the second one in a heat is penalised.
            ++m_falseStarts;
            say( m_falseStarts > 1 ? L( "Zweiter Fehlstart \xE2\x80\x93 Strafe", "Second false start \xE2\x80\x93 penalty" ) : L( "Fehlstart!", "False start!" ), jumped );
            if ( m_falseStarts > 1 )
                for ( size_t i = 0; i < m_pack.skaters().size(); ++i )
                    if ( m_pack.skaters()[i].m_human == jumped ) m_penalty[i] = true;
            rumble( 0.3f, 0.2f, 0.25f );
            m_phase = PhaseE::LINEUP;
            m_phaseTime = -1.0f;
            for ( SkaterS &s : m_pack.skaters() ) s.m_stance = StanceE::STAND;
            break;
        }
        if ( m_phaseTime >= m_gunAt )
        {
            m_phase = PhaseE::RACE;
            tutorialEvent( c, "gun" );
            m_phaseTime = 0.0f;
            c.m_audio.thump( 0.8f );
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            if ( !m_demo ) rumble( 0.35f, 0.0f, 0.12f );
            for ( SkaterS &s : m_pack.skaters() ) s.m_stance = StanceE::SKATE, s.m_stanceTime = 0.0f;
        }
        break;
    }
    case PhaseE::RACE:
    case PhaseE::HEAT:
    {
        SkateInputS cmd[4] = { m_in[0], m_in[1], m_in[2], m_in[3] };
        std::vector<SkaterS> &sk = m_pack.skaters();
        // The demo and the players without a device (three or four players): the computer skates them.
        for ( SkaterS &s : sk )
            if ( m_demo || ( s.m_human >= 0 && m_controls.computerOf( s.m_human ) ) ) s.m_human = -1;
        const float leadBefore = sk.empty() ? 0.0f : std::max_element( sk.begin(), sk.end(), []( const SkaterS &a, const SkaterS &b ) { return a.m_p < b.m_p; } )->m_p;
        m_pack.step( cmd, dt, true, events );
        for ( size_t i = 0; i < sk.size(); ++i ) sk[i].m_human = m_field[m_packEntry[i]].m_human;
        if ( m_phase == PhaseE::RACE )
        {
            OutcomeS counts;
            const int advance = m_bracket.rounds()[m_bracket.round()].m_kind == 3 ? 0 : m_bracket.rounds()[m_bracket.round()].m_advance;
            std::vector<bool> penaltyBefore = m_penalty;
            readEvents( m_pack, events, advance, m_penalty, m_downBy, counts );
            for ( const PackEventS &e : events )
            {
                const int a = e.m_a >= 0 ? sk[e.m_a].m_human : -1, b = e.m_b >= 0 ? sk[e.m_b].m_human : -1;
                if ( e.m_kind == 2 && e.m_a >= 0 && !penaltyBefore[e.m_a] )
                {
                    if ( a >= 0 && !m_demo ) say( L( "Strafe: Behinderung \xE2\x80\x93 disqualifiziert", "Penalty: impeding \xE2\x80\x93 disqualified" ), a );
                    else if ( b >= 0 && !m_demo ) say( std::string( L( "Behindert \xE2\x80\x93 Strafe f\xC3\xBC" "r ", "Impeded \xE2\x80\x93 penalty for " ) ) + sk[e.m_a].m_name, b );
                    if ( a >= 0 && !m_demo ) rumble( 0.4f, 0.3f, 0.3f );
                    if ( a == 0 ) commentary().react( ReactE::OUT );
                }
                if ( e.m_kind == 1 )
                {
                    if ( a >= 0 && !m_demo )
                    {
                        say( e.m_b >= 0 && m_downBy[e.m_a] ? L( "Gest\xC3\xBCrzt \xE2\x80\x93 vom Schiedsrichter weitergesetzt", "Down \xE2\x80\x93 advanced by the referee" )
                                                            : L( "Gest\xC3\xBCrzt \xE2\x80\x93 in die Polster", "Down \xE2\x80\x93 into the padding" ),
                             a );
                        rumble( 0.8f, 0.5f, 0.5f );
                    }
                    if ( a == 0 ) commentary().react( ReactE::FALL );
                    if ( a >= 0 ) m_chase.bump( 0.8f );
                    m_cheer = 1.0f;
                }
                if ( e.m_kind == 0 && ( a >= 0 || b >= 0 ) && !m_demo ) rumble( 0.15f, 0.25f, 0.12f );
                if ( e.m_kind == 0 && ( a >= 0 || b >= 0 ) ) m_chase.bump( 0.3f );
                if ( e.m_kind == 3 && a >= 0 && !m_demo ) m_evPass = true;
                if ( e.m_kind == 3 && a >= 0 && !m_demo ) say( e.m_strength > 0.5f ? L( "Vorbei! Der Schwung tr\xC3\xA4gt", "Past! The momentum carries" ) : L( "Ausgeschert", "Swung out" ), a );
            }
            // The tutorial: the first player's pushes, the curve and the hand, the ring that asks for the overtake, the lunge.
            if ( c.m_tutor )
                if ( const SkaterS *me = skaterOf( 0 ) )
                {
                    if ( me->m_stride.m_pushes > m_tutPushes ) tutorialEvent( c, "push" );
                    if ( me->m_stride.m_onBeat > m_tutOnBeat ) tutorialEvent( c, "pushGood" );
                    m_tutPushes = me->m_stride.m_pushes;
                    m_tutOnBeat = me->m_stride.m_onBeat;
                    if ( me->m_curve > 0.5f ) tutorialEvent( c, "curve" );
                    if ( me->m_hand ) tutorialEvent( c, "hand" );
                    if ( m_pack.cueOf( static_cast<int>( me - sk.data() ) ).m_on ) tutorialEvent( c, "passDue" );
                    if ( m_evPass ) tutorialEvent( c, "passed" );
                    const float toGo = m_pack.finishP() - me->m_p;
                    if ( me->m_lunge < 0.0f && toGo < 0.62f * me->m_v + 1.0f && toGo > 0.08f * me->m_v ) tutorialEvent( c, "lungeDue" );
                    if ( me->m_lunge >= 0.0f ) tutorialEvent( c, "lunge" );
                }
            m_evPass = false;
            // A competition's recap: the blade thrown at the line, each player's, heat by heat.
            for ( int h = 0; h < m_players && h < MaxPlayers; ++h )
                if ( const SkaterS *s = skaterOf( h ) )
                    if ( s->m_lunge >= 0.2f && !s->m_out && !m_lungeNoted[h] )
                    {
                        m_lungeNoted[h] = true;
                        const ShortRoundS &round = m_bracket.rounds()[m_bracket.round()];
                        const std::string  words = std::string( L( "Kufe vor \xC2\xB7 ", "Blade forward \xC2\xB7 " ) ) +
                                                  ShortBracket::heatName( round.m_kind, m_heat );
                        highlights().noteEvent( HighlightE::SCENE, words, number( s->m_v * 3.6f, 0 ) + " km/h", 0.0f,
                                                m_players > 1 ? Race::humanName( h, m_players ) : std::string() );
                    }
            // The bell for the last lap.
            const float lead = std::max_element( sk.begin(), sk.end(), []( const SkaterS &x, const SkaterS &y ) { return x.m_p < y.m_p; } )->m_p;
            if ( leadBefore < m_pack.finishP() - m_oval.lap() && lead >= m_pack.finishP() - m_oval.lap() )
            {
                c.m_audio.beep( false );
                commentary().round( RoundE::LAST_LAP );
            }
            // The first player's place in the pack: a place won is an overtaking move for the commentator.
            const std::vector<int> order = m_pack.order();
            for ( size_t k = 0; k < order.size(); ++k )
            {
                if ( sk[order[k]].m_human == 0 && sk[order[k]].m_finish < 0.0f ) commentary().position( static_cast<int>( k ) );
                // Last in the field after the first third of the race: a win from here is a comeback.
                if ( sk[order[k]].m_human >= 0 && sk[order[k]].m_human < MaxPlayers && k + 1 == order.size() && order.size() >= 4 &&
                     sk[order[k]].m_p > 0.3f * m_pack.finishP() )
                    m_wasLast[sk[order[k]].m_human] = true;
            }
            if ( m_pack.allDone() && m_phaseTime > 0.5f )
            {
                finishHeat( c );
                m_phase = PhaseE::HEAT;
                tutorialEvent( c, "finish" );
                m_phaseTime = 0.0f;
                m_cheer = 1.0f;
                for ( size_t i = 0; i < sk.size(); ++i )
                {
                    const ShortHeatS &h = m_bracket.rounds()[m_bracket.round()].m_heats[m_heat];
                    if ( sk[i].m_human >= 0 && !h.m_order.empty() && h.m_order[0] == m_packEntry[i] && !m_penalty[i] )
                        sk[i].m_stance = StanceE::CHEER, sk[i].m_stanceTime = 0.0f;
                    else if ( sk[i].m_human >= 0 && !sk[i].m_out )
                    {
                        // The others' feelings by their place in the heat (Cheer.h): through as second, out behind.
                        const auto at = std::find( h.m_order.begin(), h.m_order.end(), m_packEntry[i] );
                        const int  place = at == h.m_order.end() ? 9 : static_cast<int>( at - h.m_order.begin() ) + 1;
                        sk[i].m_feelT = 0.0f;
                        sk[i].m_feelKind =
                            static_cast<int>( place == 2 && !m_penalty[i] ? CheerResultE::GOOD : CheerResultE::POOR );
                    }
                }
            }
        }
        else if ( ( press && m_phaseTime > 1.5f ) || ( m_demo && m_phaseTime > 5.0f ) )
        {
            if ( m_quick == 2 && m_event )
            {
                // The party's heat is the whole event: its order are the places.
                m_eventOver = true;
                m_done = true;
            }
            else
                nextRound();
        }
        break;
    }
    case PhaseE::OVER:
        if ( ( press && m_phaseTime > 1.5f ) || ( m_demo && m_phaseTime > 7.0f ) )
        {
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newCompetition();
        }
        break;
    }
    if ( m_phase == PhaseE::LINEUP || m_phase == PhaseE::READY )
        for ( SkaterS &s : m_pack.skaters() ) updateBody( s, m_oval, false, dt );
    // The pad ticks when the beat's window opens.
    if ( !m_demo && m_phase == PhaseE::RACE )
        for ( int h = 0; h < m_players; ++h )
        {
            const SkaterS *s = skaterOf( h );
            if ( !s || s->m_finish >= 0.0f || m_controls.computerOf( h ) ) continue;
            const StrideS &st = s->m_stride;
            const float    T = strideBeat( s->m_v, s->m_curve );
            if ( st.m_last >= 0 && st.m_since > T * ( 1.0f - st.m_window ) && st.m_since < T )
            {
                if ( m_beatFelt[h] == 0.0f ) rumble( 0.0f, 0.12f, 0.05f );
                m_beatFelt[h] = 1.0f;
            }
            else
                m_beatFelt[h] = 0.0f;
        }
    m_cheer = approach( m_cheer, m_phase == PhaseE::RACE ? 0.45f : m_phase == PhaseE::OVER ? 0.8f : 0.2f, 0.8f, dt );
    if ( c.m_launch.m_cheer ) m_cheer = 1.0f;
    for ( SkaterS &s : m_pack.skaters() ) poseSkater( c.m_figure, s, m_clock );
    watchFinish( c );
    // The blades' marks in the ice: the first four of the pack.
    {
        int who = 0;
        for ( const SkaterS &s : m_pack.skaters() )
        {
            if ( who >= 4 ) break;
            iceMarks( m_iceFx, s, who, m_iceStop[who] );
            ++who;
        }
        m_iceFx.update( dt );
    }
    updateCamera( dt );
    m_venue.update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.2f, 0.0f, 0.1f }, dt );
    const SkaterS *me = skaterOf( 0 );
    const float    fast = me ? clampf( me->m_v / 13.0f, 0.0f, 1.0f ) : 0.0f;
    c.m_audio.setSkis( m_phase == PhaseE::RACE ? 0.15f + 0.35f * fast : 0.0f, 1.0f );
    c.m_audio.setWind( 0.04f + 0.45f * fast * fast, 0.25f + 0.5f * fast );
    // Every push scrapes the blade over the ice, in time, on its side.
    if ( me && m_phase == PhaseE::RACE && me->m_chips == 0.0f )
        c.m_audio.scrape( ( 0.35f + 0.65f * fast ) * ( 0.5f + 0.5f * me->m_stride.m_force ), me->m_stride.m_last == 0 ? -0.6f : 0.6f );
    c.m_audio.setCrowd( 0.4f, m_cheer );
}

void ShortTrack::watchFinish( SportContextS &c )
{
    // On the tape from the last half lap on (the leader's) until a second after the heat is over.
    const std::vector<SkaterS> &sk = m_pack.skaters();
    if ( m_heat < 0 || sk.empty() ) return;
    float lead = 0.0f;
    for ( const SkaterS &s : sk ) lead = std::max( lead, s.m_p );
    const bool racing = m_phase == PhaseE::RACE && lead > m_pack.finishP() - 0.5f * m_oval.lap();
    if ( racing || ( m_phase == PhaseE::HEAT && m_phaseTime < 1.2f ) )
    {
        m_tape.record( sk, m_pack.clock() );
        std::vector<bool> human( sk.size(), false );
        for ( size_t i = 0; i < sk.size() && i < m_packEntry.size(); ++i ) human[i] = m_field[m_packEntry[i]].m_human >= 0;
        const ShortRoundS &round = m_bracket.rounds()[m_bracket.round()];
        m_tape.watch( sk, m_pack.clock(), m_penalty, human, round.m_kind == 3 ? 0 : round.m_advance, round.m_kind == 3 && m_heat == 0,
                      c.m_launch.m_photoFinish );
    }
    // The heat is over and every pair's replay is on the tape: the closest finish that counts goes to the game.
    if ( m_phase == PhaseE::HEAT && !m_closeOffered && m_phaseTime >= ReplayAfter + 0.05f )
    {
        m_closeOffered = true;
        m_closeReady = m_tape.has();
    }
}

bool ShortTrack::takeCloseFinish( CloseFinishS &out )
{
    if ( !m_closeReady ) return false;
    m_closeReady = false;
    out = m_tape.close();
    return true;
}

void ShortTrack::replayAt( SportContextS &c, float t )
{
    ( void )c;
    m_tape.replay( t, m_oval, m_tFinish, m_cam );
}

void ShortTrack::updateCamera( float dt )
{
    const SkaterS *a = skaterOf( 0 );
    if ( !a || m_demo )
    {
        const std::vector<int> order = m_pack.order();
        a = m_pack.skaters().empty() ? nullptr : &m_pack.skaters()[order.empty() ? 0 : order[std::min<size_t>( 1, order.size() - 1 )]];
    }
    if ( a ) m_followed = a->m_pos;
    // Two players, or the demo: the television's camera over the pack.
    const int view = ( m_players > 1 || m_demo ) && m_view == 0 ? 2 : m_view;
    aimCamera( m_camPos, m_camTarget, m_fov, m_cam, a, view, m_closeup, dt );
    // Three or four players: a chase camera each (behind the skater; before the start from the line's side).
    if ( grid() )
        for ( int h = 0; h < m_players; ++h )
            if ( const SkaterS *s = skaterOf( h ) )
                aimCamera( m_quarter[h].m_pos, m_quarter[h].m_target, m_quarter[h].m_fov, m_quarter[h].m_cam, s, 0, false, dt );
}

void ShortTrack::aimCamera( Vector3 &pos, Vector3 &target, float &fov, Camera3D &cam, const SkaterS *a, int view, bool closeup, float dt )
{
    // The pack's middle: everybody still racing; once all are over the line, the skater followed.
    Vector3 mid{};
    int     n = 0;
    for ( const SkaterS &s : m_pack.skaters() )
        if ( s.m_finish < 0.0f || m_phase != PhaseE::RACE )
        {
            mid = mid + s.m_pos;
            ++n;
        }
    mid = n ? mid * ( 1.0f / n ) : a ? a->m_pos : Vector3{};
    Vector3 wantPos{}, wantTarget{};
    float   wantFov = 50.0f, rate = 4.0f;
    const Vector3 fwd = a ? a->m_fwd : Vector3{ 1, 0, 0 };
    const Vector3 out = { -fwd.z, 0.0f, fwd.x };
    const Vector3 at = a ? a->m_pos : mid;
    if ( m_phase == PhaseE::LINEUP || m_phase == PhaseE::READY )
    {
        wantPos = at + fwd * 6.5f + out * 3.0f + Vector3{ 0.0f, 1.7f, 0.0f };
        wantTarget = mid + Vector3{ 0.0f, 0.6f, 0.0f };
        wantFov = 50.0f;
        rate = 3.0f;
    }
    else if ( view == 0 && a && &cam == &m_cam && !closeup )
    {
        // The speed skating's chase camera (SpeedFeel.h), a little higher and further back so that the pack ahead shows: it
        // widens with the speed, sways with the strokes, banks in the curves and lags on a burst.
        ChaseSubjectS subject;
        subject.m_pos = a->m_pos;
        subject.m_fwd = fwd;
        subject.m_speed = a->m_v;
        subject.m_sway = a->m_sway;
        subject.m_roll = a->m_roll;
        ChaseSpecS spec;
        spec.m_up = 1.4f;   // lower: from higher up the crouch looked like crawling
        spec.m_back = 3.6f;
        spec.m_side = 0.7f;
        spec.m_lookUp = 0.5f;
        spec.m_vFast = 13.5f;
        spec.m_fovSlow = 52.0f;
        spec.m_fovFast = 64.0f;
        ChaseWantS want = m_chase.follow( spec, subject, dt );
        want.m_sway = want.m_sway;
        want.m_out = out;
        m_chase.update( want, dt );
        cam = m_chase.camera();
        pos = cam.position;
        target = cam.target;
        fov = cam.fovy;
        return;
    }
    else if ( view == 0 )
    {
        wantPos = at - fwd * 4.2f + out * 0.9f + Vector3{ 0.0f, 2.3f, 0.0f };
        wantTarget = at + fwd * 5.0f + Vector3{ 0.0f, 0.3f, 0.0f };
        wantFov = 58.0f;
        rate = 6.0f;
    }
    else if ( view == 1 )
    {
        wantPos = Vector3{ mid.x * 0.6f, 21.0f, mid.z * 0.4f + 20.0f };
        wantTarget = mid;
        wantFov = 44.0f;
        rate = 3.0f;
    }
    else
    {
        // The television's platform between the boards and the stand, high enough to see over the padding. It stays with the
        // players' skaters (a single one's with those near); without any with the leader and those near him, over the line too. (The middle of the whole pack
        // lies on empty ice as soon as the pack is strung out round the rink.)
        const std::vector<SkaterS> &all = m_pack.skaters();
        const std::vector<int>      order = m_pack.order();
        const std::vector<int>      humans = presentHumans();
        const Vector3               head = !humans.empty() ? skaterOf( humans[0] )->m_pos : order.empty() ? mid : all[order[0]].m_pos;
        std::vector<Vector3>        group;
        Vector3                     run{};
        float                       sum = 0.0f;
        mid = Vector3{};
        auto add = [&]( const SkaterS &s, float w ) {
            mid = mid + s.m_pos * w;
            run = run + s.m_fwd * ( s.m_v * w );
            sum += w;
            if ( w > 0.5f ) group.push_back( s.m_pos );
        };
        if ( humans.size() > 1 )
            for ( int h : humans ) add( *skaterOf( h ), 1.0f );
        else
            for ( const SkaterS &s : all ) add( s, std::clamp( ( 11.0f - Vector3Distance( s.m_pos, head ) ) / 5.0f, 0.0f, 1.0f ) );
        mid = sum > 0.0f ? mid * ( 1.0f / sum ) : head;
        rate = 4.0f;
        wantPos = Vector3{ mid.x * 0.7f, 5.2f, 16.3f };
        // A little ahead of them, as much as the smoothing lags behind.
        wantTarget = mid + ( sum > 0.0f ? run * ( 0.8f / ( sum * rate * 1.4f ) ) : Vector3{} ) + Vector3{ 0.0f, 0.2f, 0.0f };
        // As near as the group allows: some 7 m of height at the skaters, wider until all of the group are in the picture.
        const Vector3 look = Vector3Normalize( wantTarget - wantPos );
        const Vector3 side = Vector3Normalize( Vector3CrossProduct( look, Vector3{ 0, 1, 0 } ) );
        float         half = std::clamp( 3.5f / std::max( 1.0f, Vector3Distance( wantPos, wantTarget ) ), 0.17f, 0.45f );
        for ( const Vector3 &p : group )
        {
            const Vector3 d = p - wantPos;
            half = std::max( half, ( std::fabs( Vector3DotProduct( d, side ) ) + 1.5f ) / std::max( 1.0f, Vector3DotProduct( d, look ) ) / 1.6f );
        }
        wantFov = 2.0f * std::atan( std::min( half, 0.62f ) ) * RAD2DEG;
    }
    if ( closeup && a )
    {
        // Round the skater, or from one side only (--angle: 0 behind, 90 the inside, 180 the front); the body a little
        // above the middle, its blades clear of the panel at the bottom.
        const float orbit = m_closeAngle != 0.0f ? ( m_closeAngle + 90.0f ) * DegToRad : m_clock * 0.35f;
        wantPos = a->m_pos + ( out * std::cos( orbit ) - fwd * std::sin( orbit ) ) * 3.2f + Vector3{ 0.0f, 1.0f, 0.0f };
        wantTarget = a->m_pos + Vector3{ 0.0f, 0.45f, 0.0f };
        wantFov = 44.0f;
        rate = 30.0f;
    }
    if ( pos.y == 0.0f )
    {
        pos = wantPos;
        target = wantTarget;
        fov = wantFov;
    }
    pos = approach3( pos, wantPos, rate, dt );
    target = approach3( target, wantTarget, rate * 1.4f, dt );
    fov = approach( fov, wantFov, 3.0f, dt );
    cam.position = pos;
    cam.target = target;
    cam.up = { 0, 1, 0 };
    cam.fovy = fov;
    cam.projection = CAMERA_PERSPECTIVE;
}

std::vector<int> ShortTrack::presentHumans() const
{
    std::vector<int> out;
    for ( int h = 0; h < m_players; ++h )
        if ( skaterOf( h ) ) out.push_back( h );
    return out;
}

void ShortTrack::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ), static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    if ( m_light.m_night > 0.5f ) r.setLampLevel( 0.62f );
    if ( !grid() )
        drawView( c, m_cam, true );
    else
    {
        // Three or four players: a 2x2 grid, a quarter each in order (with three the fourth shows the television's
        // picture). Drawn without the shadow map, the ice's mirror and the after-effects: four pictures of a quarter
        // of the screen stay within the Steam Deck's time that way.
        const float     w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
        const Rectangle cell0 = viewCell( 0, 4, w, h );
        const int       rw = static_cast<int>( GetRenderWidth() * cell0.width / w ), rh = static_cast<int>( GetRenderHeight() * cell0.height / h );
        if ( m_quarterTex.id == 0 || m_quarterTex.texture.width != rw || m_quarterTex.texture.height != rh )
        {
            if ( m_quarterTex.id > 0 ) UnloadRenderTexture( m_quarterTex );
            m_quarterTex = LoadRenderTexture( rw, rh );
        }
        const std::vector<int> humans = presentHumans();
        r.setQuality( 0 );
        for ( int q = 0; q < 4; ++q )
        {
            const Camera3D &cam = q < static_cast<int>( humans.size() ) ? m_quarter[humans[q]].m_cam : m_cam;
            BeginTextureMode( m_quarterTex );
            ClearBackground( fog );
            drawView( c, cam, false );
            EndTextureMode();
            DrawTexturePro( m_quarterTex.texture, { 0.0f, 0.0f, static_cast<float>( rw ), static_cast<float>( -rh ) }, viewCell( q, 4, w, h ), { 0.0f, 0.0f },
                            0.0f, WHITE );
        }
        r.setQuality( c.m_settings.m_graphics );
        drawSeams( 4, w, h );
    }
    if ( !m_tape.replaying() ) drawHud( c );   // the photo finish's replay is the picture alone
}

void ShortTrack::drawView( SportContextS &c, const Camera3D &cam, bool full )
{
    Renderer &r = c.m_renderer;
    // The photo finish's replay shows the tape's copies of the pack.
    const std::vector<SkaterS> &skaters = m_tape.replaying() ? m_tape.shown() : m_pack.skaters();
    auto      scene = [&]( bool shadow )
    {
        m_venue.draw( r, c.m_figure );
        for ( const SkaterS &s : skaters ) drawSkater( r, c.m_figure, s, m_meshes );
        if ( shadow ) return;
        for ( const SkaterS &s : skaters ) drawIceSpray( cam, s, Vector3Normalize( m_light.m_sunDir ) );
        m_iceFx.setQuality( full ? c.m_settings.m_graphics : std::min( c.m_settings.m_graphics, 1 ) );
        m_iceFx.draw( cam, m_light );
        if ( full ) m_snowfall.draw( cam );
    };
    m_venue.setPanorama( r );
    if ( full )
    {
        const Vector3 look = Vector3Normalize( cam.target - cam.position );
        r.shadowPass( cam.position + look * 10.0f, 24.0f, m_light, [&]() { scene( true ); } );
        // The ice mirrors the skaters, the boards and the lamps.
        r.reflectionPass( cam, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, m_light, m_clock, [&]() { scene( true ); } );
    }
    r.begin( cam, m_light, m_clock );
    const Vector4 zone = m_venue.lampZone();
    r.setLampZone( zone.x, zone.y, zone.z, zone.w );
    r.setShadow( { 0.0f, -100.0f, 0.0f }, { 1, 0, 0 }, { 0.1f, 0.1f }, 0.0f );
    r.setSubject( m_followed + Vector3{ 0.0f, 0.8f, 0.0f } );   // the photo mode's focus
    scene( false );
    // The ice runs by: a blur towards the edges from about 30 km/h, never a smear.
    if ( full && m_phase == PhaseE::RACE && ( m_view == 0 ) && !m_demo )
        if ( const SkaterS *me = skaterOf( 0 ) ) r.setMotionBlur( speedBlur( me->m_v, 8.5f, 15.0f, 0.34f ) );
    r.end();
}

void ShortTrack::drawHeat( const Ui &ui, Rectangle area ) const
{
    const TvReveal reveal( "shorttrack:heat", area );
    const ShortRoundS &r = m_bracket.rounds()[m_bracket.round()];
    if ( m_heat < 0 ) return;
    const ShortHeatS &h = r.m_heats[m_heat];
    BoardS            b;
    b.m_title = m_quick == 2 ? std::string( L( "Der Lauf des Abends", "The evening's heat" ) ) : ShortBracket::heatName( r.m_kind, m_heat );
    b.m_note = m_quick == 2 ? std::string( L( "die Reihenfolge im Ziel sind die Pl\xC3\xA4tze", "the order over the line is the result" ) )
               : r.m_kind == 3 ? std::string( m_heat == 0 ? L( "um die Medaillen", "for the medals" ) : L( "um die Pl\xC3\xA4tze dahinter", "for the places behind" ) )
                             : std::to_string( r.m_advance ) + ( r.m_kind == 2 ? L( " ins Finale A, die anderen ins Finale B", " to final A, the others to final B" )
                                                                               : L( " kommen weiter", " go on" ) );
    b.m_nationAt = 0.56f;
    const bool              raced = h.m_done;
    const std::vector<int> &list = raced ? h.m_order : h.m_who;
    for ( size_t k = 0; k < list.size(); ++k )
    {
        const ShortEntryS &e = m_field[list[k]];
        const bool         moved = std::find( h.m_advanced.begin(), h.m_advanced.end(), list[k] ) != h.m_advanced.end();
        const bool         on = raced && r.m_kind != 3 && ( ( static_cast<int>( k ) < r.m_advance && h.m_time[k] >= 0.0f ) || moved );
        BoardRowS          row;
        row.m_place = static_cast<int>( k ) + 1;
        row.m_placeTone = on ? BoardToneE::GOOD : BoardToneE::DIM;
        row.m_name = e.m_name;
        row.m_nation = e.m_nation;
        row.m_human = e.m_human >= 0;
        row.m_resultTone = on ? BoardToneE::GOOD : BoardToneE::INK;
        if ( raced )
            row.m_result = h.m_time[k] < 0.0f ? std::string( L( "Strafe", "penalty" ) ) : raceClock( h.m_time[k] );
        else
            row.m_result = std::string( L( "Startplatz ", "start " ) ) + std::to_string( k + 1 );
        if ( raced && moved ) row.m_result += L( "  (weitergesetzt)", "  (advanced)" );
        b.m_rows.push_back( row );
    }
    drawResultTable( ui, area, b );
}

void ShortTrack::drawRanking( const Ui &ui, Rectangle area ) const
{
    const TvReveal         reveal( "shorttrack:ranking", area );
    const std::vector<int> rank = m_bracket.ranking();
    BoardS                 b;
    b.m_title = L( "Endstand", "Final ranking" );
    b.m_medals = true;
    b.m_nationAt = 0.56f;
    b.m_heads = { { L( "Bestzeit", "Best time" ), 1.0f - 22.0f * Ui::scale() / area.width, BoardToneE::DIM, true } };   // (not in the order of the places)
    for ( int k : boardPlaces( static_cast<int>( rank.size() ), 10, [&]( int i ) { return m_field[rank[i]].m_human >= 0; } ) )
    {
        const ShortEntryS &e = m_field[rank[k]];
        BoardRowS          r;
        r.m_place = k + 1;
        r.m_name = e.m_name;
        r.m_nation = e.m_nation;
        r.m_human = e.m_human >= 0;
        r.m_result = e.m_best > 0.0f ? raceClock( e.m_best ) : "\xE2\x80\x93";
        b.m_rows.push_back( r );
    }
    drawResultTable( ui, area, b );
}

void ShortTrack::drawPlayerPanel( SportContextS &c, int hIdx, float px, float ppy, float pw, float s )
{
    Ui                         &ui = c.m_ui;
    const Color                 glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const ShortRoundS          &round = m_bracket.rounds()[m_bracket.round()];
    const SkaterS              *me = skaterOf( hIdx );
    const std::vector<SkaterS> &sk = m_pack.skaters();
    const std::vector<int>      order = m_pack.order();
    if ( !me ) return;
    ui.panel( { px, ppy, pw, 170 * s }, glass );
    int place = 1;
    for ( size_t k = 0; k < order.size(); ++k )
        if ( &sk[order[k]] == me ) place = static_cast<int>( k ) + 1;
    std::string head = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
    if ( m_players > 1 && !grid() ) head = Race::humanName( hIdx, m_players ) + "  \xC2\xB7  " + head;
    ui.text( head, px + 14 * s, ppy + 6 * s, 20 * s, round.m_kind != 3 && place <= round.m_advance ? goodColor() : accent );
    // The speed, large.
    ui.text( number( me->m_v * 3.6f, 0 ), px + pw - 84 * s, ppy + 2 * s, 46 * s, ink, AlignE::RIGHT );
    ui.text( "km/h", px + pw - 78 * s, ppy + 22 * s, 20 * s, dim );
    drawPackCue( ui, m_pack.cueOf( static_cast<int>( me - sk.data() ) ), px + pw * 0.5f, ppy - 108 * s, s, holdKey( m_controls.padOf( hIdx ), c.m_settings, m_players, hIdx ), m_difficulty );
    drawStrokeCue( ui, *me, me->m_curve, px + pw * 0.5f, ppy + 40 * s, s, m_controls.padOf( hIdx ), m_players, hIdx, 0.0f );
    const float share = me->m_reserve / std::max( 1.0f, me->m_reserveMax );
    DrawRectangleRec( { px + 14 * s, ppy + 140 * s, pw - 28 * s, 8 * s }, { 30, 36, 50, 220 } );
    DrawRectangleRec( { px + 14 * s, ppy + 140 * s, ( pw - 28 * s ) * share, 8 * s }, me->m_sour ? badColor() : share < 0.3f ? warnColor() : goodColor() );
    std::string what = me->m_sour ? L( "Beine sauer!", "Legs gone sour!" ) : L( "Kraft", "Strength" );
    // Too fast for this curve without the hand: it slides out.
    if ( me->m_curve > 0.3f && me->m_v > m_pack.gripSpeed( *me ) * 0.96f ) what += std::string( "   \xC2\xB7   " ) + L( "zu schnell!", "too fast!" );
    ui.text( what, px + 14 * s, ppy + 151 * s, 16 * s, me->m_sour ? badColor() : dim );
    const std::string act = holdKey( m_controls.padOf( hIdx ), c.m_settings, m_players, hIdx );
    if ( me->m_hand )
        ui.text( L( "Hand aufs Eis", "hand on the ice" ), px + pw - 14 * s, ppy + 151 * s, 16 * s, accent, AlignE::RIGHT );
    else if ( me->m_sprint )
        ui.text( "SPRINT", px + pw - 14 * s, ppy + 151 * s, 16 * s, accent, AlignE::RIGHT );
    else
        ui.text( act + L( " halten: Sprint, in der Kurve Hand aufs Eis", " held: sprint, in curves the hand on the ice" ), px + pw - 14 * s, ppy + 151 * s, 16 * s, dim, AlignE::RIGHT );
}

void ShortTrack::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = holdKey( m_controls.padOf( 0 ), c.m_settings, m_players, 0 );
    const ShortRoundS &round = m_bracket.rounds()[m_bracket.round()];
    const bool         grid = this->grid();   // a quarter of the screen each

    // Where: the distance, the round and heat.
    std::string sub = m_heat >= 0 && m_phase != PhaseE::OVER ? ShortBracket::heatName( round.m_kind, m_heat ) : std::string( L( "Endstand", "Final ranking" ) );
    if ( m_heat >= 0 && m_phase != PhaseE::OVER && round.m_kind != 3 ) sub += std::string( "  \xC2\xB7  " ) + std::to_string( round.m_advance ) + L( " kommen weiter", " go on" );
    const float best = c.m_settings.best( "shorttrack", recordKey( m_place, m_female ) ).m_time;
    if ( best > 0.0f ) sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    if ( !grid )
    {
        ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
        ui.text( std::string( L( "Shorttrack \xC2\xB7 ", "Short track \xC2\xB7 " ) ) + std::to_string( static_cast<int>( m_distance ) ) + " m", 40 * s, 30 * s, 28 * s, ink );
        ui.text( sub, 40 * s, 70 * s, 18 * s, accent );
    }
    else
    {
        // The grid: the heat and the clock where the four pictures meet; each quarter its player's chip and frame.
        const std::vector<int> humans = presentHumans();
        const float            cw = 330 * s, ch = ( m_phase == PhaseE::RACE || m_phase == PhaseE::HEAT ? 84.0f : 52.0f ) * s;
        ui.panel( { w * 0.5f - cw * 0.5f, h * 0.5f - ch * 0.5f, cw, ch }, { 10, 18, 34, 215 } );
        ui.text( std::string( L( "Shorttrack ", "Short track " ) ) + std::to_string( static_cast<int>( m_distance ) ) + " m  \xC2\xB7  " + ShortBracket::heatName( round.m_kind, m_heat ),
                 w * 0.5f, h * 0.5f - ch * 0.5f + 6 * s, 18 * s, accent, AlignE::CENTER );
        if ( m_phase == PhaseE::RACE || m_phase == PhaseE::HEAT )
        {
            float lead = 0.0f;
            for ( const SkaterS &k : m_pack.skaters() ) lead = std::max( lead, k.m_p );
            const float lapsLeft = std::max( 0.0f, ( m_pack.finishP() - lead ) / m_oval.lap() );
            ui.text( raceClock( m_pack.clock() ), w * 0.5f - 70 * s, h * 0.5f - 10 * s, 34 * s, ink, AlignE::CENTER );
            ui.text( lapsLeft < 1.0f && lapsLeft > 0.0f ? std::string( L( "letzte Runde!", "last lap!" ) )
                                                        : number( std::ceil( lapsLeft * 2.0f ) * 0.5f, 1 ) + L( " Runden", " laps" ),
                     w * 0.5f + 90 * s, h * 0.5f - 2 * s, 20 * s, lapsLeft < 1.0f ? accent : dim, AlignE::CENTER );
        }
        for ( size_t q = 0; q < humans.size(); ++q )
        {
            const Rectangle cell = viewCell( static_cast<int>( q ), 4, w, h );
            drawPlayerChip( ui, cell, humans[q], m_players, m_demo ? std::string( L( "Computer", "Computer" ) ) : m_seats.label( humans[q], m_players ), s * 0.75f );
            DrawRectangleLinesEx( { cell.x + 2, cell.y + 2, cell.width - 4, cell.height - 4 }, 3.0f, playerColor( humans[q] ) );
        }
        if ( humans.size() == 3 )
        {
            // The fourth quarter: the television's picture, the order of the pack.
            const Rectangle cell = viewCell( 3, 4, w, h );
            const float     ps = s * 0.75f;
            ui.panel( { cell.x + cell.width * 0.5f - 90 * ps, cell.y + 22 * ps, 180 * ps, 30 * ps }, { 10, 18, 34, 190 } );
            ui.text( L( "Fernsehbild", "Television" ), cell.x + cell.width * 0.5f, cell.y + 26 * ps, 18 * ps, ink, AlignE::CENTER );
            if ( m_phase == PhaseE::RACE || m_phase == PhaseE::HEAT )
            {
                const std::vector<int> order = m_pack.order();
                const float            rx = cell.x + cell.width - 214 * ps, ry = cell.y + 64 * ps, rowh = 24 * ps;
                ui.panel( { rx, ry, 200 * ps, 12 * ps + rowh * static_cast<float>( order.size() ) }, glass );
                for ( size_t k = 0; k < order.size(); ++k )
                {
                    const SkaterS &x = m_pack.skaters()[order[k]];
                    const Color    col = m_penalty[order[k]] ? badColor() : x.m_human >= 0 ? playerColor( x.m_human ) : ink;
                    ui.text( std::to_string( k + 1 ) + ". " + x.m_name, rx + 10 * ps, ry + 6 * ps + static_cast<float>( k ) * rowh, 16 * ps, col );
                }
            }
        }
    }

    // The race: the clock, the laps, the order.
    if ( m_phase == PhaseE::RACE || m_phase == PhaseE::HEAT )
    {
        const std::vector<SkaterS> &sk = m_pack.skaters();
        const std::vector<int>      order = m_pack.order();
        float                       lead = 0.0f;
        for ( const SkaterS &k : sk ) lead = std::max( lead, k.m_p );
        if ( !grid )
        {
        ui.panel( { w - 264 * s, 24 * s, 240 * s, 96 * s }, glass );
        ui.text( raceClock( m_pack.clock() ), w - 144 * s, 28 * s, 46 * s, ink, AlignE::CENTER );
        const float lapsLeft = std::max( 0.0f, ( m_pack.finishP() - lead ) / m_oval.lap() );
        ui.text( lapsLeft < 1.0f && lapsLeft > 0.0f ? std::string( L( "letzte Runde!", "last lap!" ) )
                                                    : std::string( L( "noch ", "" ) ) + number( std::ceil( lapsLeft * 2.0f ) * 0.5f, 1 ) + L( " Runden", " laps to go" ),
                 w - 144 * s, 82 * s, 20 * s, lapsLeft < 1.0f ? accent : dim, AlignE::CENTER );
        const float py = 132 * s;
        ui.panel( { w - 264 * s, py, 240 * s, 18 * s + 28 * s * order.size() }, glass );
        for ( size_t k = 0; k < order.size(); ++k )
        {
            const SkaterS &x = sk[order[k]];
            const bool     mine = x.m_human >= 0;
            const Color    col = m_penalty[order[k]] ? badColor() : mine ? accent : ink;
            ui.text( std::to_string( k + 1 ) + ". " + x.m_name, w - 252 * s, py + 8 * s + k * 28 * s, 18 * s, col );
            if ( m_penalty[order[k]] ) ui.text( L( "Strafe", "penalty" ), w - 36 * s, py + 8 * s + k * 28 * s, 16 * s, badColor(), AlignE::RIGHT );
            else if ( x.m_finish >= 0.0f ) ui.text( raceClock( x.m_finish ), w - 36 * s, py + 8 * s + k * 28 * s, 16 * s, dim, AlignE::RIGHT );
        }
        }
        // The players' panels (a grid's: in the player's own quarter).
        if ( m_phase == PhaseE::RACE )
        {
            const std::vector<int> humans = presentHumans();
            for ( size_t q = 0; q < humans.size(); ++q )
            {
                const int hIdx = humans[q];
                if ( grid )
                {
                    const Rectangle cell = viewCell( static_cast<int>( q ), 4, w, h );
                    const float     ps = s * 0.72f, pw = std::min( 470 * ps, cell.width - 16 * s );
                    drawPlayerPanel( c, hIdx, cell.x + ( cell.width - pw ) * 0.5f, cell.y + cell.height - 186 * ps, pw, ps );
                }
                else
                {
                    const float cx = m_players > 1 ? ( q == 0 ? w * 0.27f : w * 0.73f ) : w * 0.5f;
                    drawPlayerPanel( c, hIdx, cx - 235 * s, h - 186 * s, 470 * s, s );
                    // The first strokes' big word near the skater, and the lunge's prompt before the line.
                    const SkaterS *me = skaterOf( hIdx );
                    if ( me && me->m_finish < 0.0f )
                    {
                        const bool padOf = m_controls.padOf( hIdx );
                        if ( me->m_stride.m_pushes < 6 )
                        {
                            const int next = me->m_stride.m_last == 0 ? 1 : 0;
                            ui.text( next == 0 ? L( "Links!", "Left!" ) : L( "Rechts!", "Right!" ), cx, h * 0.27f, 64 * s, accent, AlignE::CENTER );
                            ui.text( sideName( next, padOf, m_players, hIdx ), cx, h * 0.27f + 68 * s, 26 * s, ink, AlignE::CENTER );
                        }
                        const float toGo = m_pack.finishP() - me->m_p;
                        if ( me->m_lunge < 0.0f && !me->m_autoLunge && toGo < 0.62f * me->m_v + 1.0f && toGo > 0.08f * me->m_v )
                            ui.text( L( "Jetzt: ", "Now: " ) + holdKey( padOf, c.m_settings, m_players, hIdx ) + L( " \xE2\x80\x93 Kufe vor!", " \xE2\x80\x93 blade forward!" ), cx, h * 0.27f, 46 * s, accent,
                                     AlignE::CENTER );
                    }
                }
            }
        }
    }

    // The line-up and the start.
    if ( m_phase == PhaseE::LINEUP || m_phase == PhaseE::READY )
    {
        drawHeat( ui, { w * 0.5f - 300 * s, h * 0.5f - 230 * s, 600 * s, 110 * s + 32 * s * ( m_heat >= 0 ? round.m_heats[m_heat].m_who.size() : 4 ) } );
        if ( m_phase == PhaseE::READY )
            ui.text( L( "Fertig \xE2\x80\xA6", "Ready \xE2\x80\xA6" ), w * 0.5f, h - 120 * s, 40 * s, accent, AlignE::CENTER );
        else
        {
            const bool pad = m_controls.padOf( 0 );
            if ( grid )
            {
                ui.panel( { w * 0.5f - 400 * s, h - 134 * s, 800 * s, 92 * s }, { 10, 18, 34, 215 } );
                ui.text( L( "Jeder mit seiner Aktionstaste: an den Start", "Everybody on his action button: to the start" ), w * 0.5f, h - 128 * s, 24 * s, ink, AlignE::CENTER );
                ui.text( L( "Gamepad: LT / RT im Wechsel antippen, Stick Linie, Aktionstaste halten: Sprint, in der Kurve Hand aufs Eis  \xC2\xB7  Tastatur: A / D oder Pfeil links / rechts, W / S, Shift",
                            "Gamepad: tap LT / RT in turn, stick for the line, action held: sprint, in curves the hand on the ice  \xC2\xB7  keyboard: A / D or left / right arrow, W / S, Shift" ),
                         w * 0.5f, h - 96 * s, 15 * s, dim, AlignE::CENTER );
                ui.text( L( "Hineinziehen oder von hinten auffahren ist Behinderung: Strafe", "Cutting in or running into someone is impeding: penalty" ), w * 0.5f, h - 72 * s, 15 * s, dim,
                         AlignE::CENTER );
            }
            else
            {
            ui.panel( { w * 0.5f - 380 * s, h - 150 * s, 760 * s, 110 * s }, glass );
            ui.text( m_demo ? std::string( L( "Zum Start", "To the start" ) ) : act + L( ": an den Start", ": to the start" ), w * 0.5f, h - 140 * s, 28 * s, ink, AlignE::CENTER );
            ui.text( pushKeys( pad, m_players, 0 ) + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F" "t   \xC2\xB7   ", " in turn as the ring closes   \xC2\xB7   " ) + L( "\xC3\x9C" "berholen: Ring auf ", "overtaking: the ring on " ) + act,
                     w * 0.5f, h - 104 * s, 18 * s, dim, AlignE::CENTER );
            ui.text( L( "Hineinziehen oder von hinten auffahren ist Behinderung: Strafe", "Cutting in or running into someone is impeding: penalty" ), w * 0.5f, h - 74 * s, 17 * s,
                     dim, AlignE::CENTER );
            }
        }
    }

    // A word.
    if ( m_messageTime >= 0.0f && m_messageTime < 2.8f && !m_message.empty() )
    {
        const std::string who = m_players > 1 && m_messageFor >= 0 ? Race::humanName( m_messageFor, m_players ) + ": " : "";
        if ( grid && m_messageFor >= 0 )
        {
            // In the quarter of the player it is for.
            const std::vector<int> humans = presentHumans();
            const auto             at = std::find( humans.begin(), humans.end(), m_messageFor );
            if ( at != humans.end() )
            {
                const Rectangle cell = viewCell( static_cast<int>( at - humans.begin() ), 4, w, h );
                ui.text( m_message, cell.x + cell.width * 0.5f, cell.y + cell.height * 0.3f, 22 * s, accent, AlignE::CENTER );
            }
        }
        else
            ui.text( who + m_message, w * 0.5f, h * 0.30f, 30 * s, accent, AlignE::CENTER );
    }

    // The heat's result.
    if ( m_phase == PhaseE::HEAT && m_phaseTime > 1.0f )
    {
        const float pw = 600 * s, ph = 110 * s + 32 * s * round.m_heats[m_heat].m_order.size();
        drawHeat( ui, { w * 0.5f - pw * 0.5f, h * 0.5f - ph * 0.5f, pw, ph } );
        for ( int hIdx = 0; hIdx < m_players; ++hIdx )
            if ( m_newBest[hIdx] )
                ui.text( std::string( m_players > 1 ? Race::humanName( hIdx, m_players ) + ": " : "" ) + L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), w * 0.5f,
                         h * 0.5f - ph * 0.5f - 40 * s - hIdx * 34 * s, 26 * s, accent, AlignE::CENTER );
        drawBoardFoot( ui, act + L( ": weiter", ": next" ), w * 0.5f, h * 0.5f + ph * 0.5f + 14 * s, 24 * s );
    }

    // The competition's end.
    if ( m_phase == PhaseE::OVER && m_phaseTime > 0.5f )
    {
        const float pw = 380 * s, tw = 600 * s, gap = 24 * s, ph = 430 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = h * 0.5f - ph * 0.5f, cx = px + pw * 0.5f;
        const TvReveal reveal( "shorttrack:end", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        float y = py + 24 * s;
        for ( int hIdx = 0; hIdx < m_players; ++hIdx )
        {
            const int place = humanPlace( hIdx );
            if ( m_players > 1 ) ui.text( Race::humanName( hIdx, m_players ), cx, y, 22 * s, dim, AlignE::CENTER ), y += 30 * s;
            static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
            static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
            std::string line = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
            if ( place >= 1 && place <= 3 ) line += "  \xC2\xB7  " + std::string( L( medalDe[place - 1], medalEn[place - 1] ) );
            ui.text( line, cx, y, 40 * s, place <= 3 ? accent : ink, AlignE::CENTER );
            y += 56 * s;
            // How far it went, and the player's fastest race.
            int until = -1;
            for ( const ShortRoundS &r : m_bracket.rounds() )
                for ( const ShortHeatS &heat : r.m_heats )
                    for ( int e : heat.m_who )
                        if ( m_field[static_cast<size_t>( e )].m_human == hIdx ) until = std::max( until, r.m_kind );
            const char *const went[4] = { L( "bis in den Vorlauf", "as far as the heats" ), L( "bis ins Viertelfinale", "as far as the quarter-final" ),
                                          L( "bis ins Halbfinale", "as far as the semi-final" ), L( "bis ins Finale", "all the way to the final" ) };
            if ( until >= 0 ) ui.text( went[std::min( until, 3 )], cx, y, 22 * s, dim, AlignE::CENTER ), y += 32 * s;
            for ( const ShortEntryS &e : m_field )
                if ( e.m_human == hIdx && e.m_best > 0.0f )
                    ui.text( std::string( L( "Bestzeit ", "best time " ) ) + raceClock( e.m_best ), cx, y, 22 * s, dim, AlignE::CENTER ), y += 32 * s;
            y += 14 * s;
        }
        drawRanking( ui, { px + pw + gap, py, tw, ph } );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        const std::string next = m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                                         : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
        drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 24 * s );
    }
}

}   // namespace coldgold
