/**
 * @file Parallel.cpp
 * @brief The parallel slalom: bracket, heats side by side, split screen for two players, HUD, checks.
 * @author Rene Weller
 */
#include "Parallel.h"

#include "Achievements.h"
#include "Broadcast.h"
#include "Commentary.h"

#include "Athletes.h"
#include "Face.h"
#include "Lang.h"
#include "Physics.h"
#include "ResultBoard.h"
#include "Rumble.h"
#include "SpeedFeel.h"
#include "Slalom.h"
#include "Steam.h"
#include "Tutorial.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace coldgold
{

namespace
{

/** @brief The round of sixteen's pairs by seed, top half first (so 9 and 10 meet in the final at the soonest). */
constexpr int Pairs[8][2] = { { 1, 16 }, { 8, 9 }, { 5, 12 }, { 4, 13 }, { 3, 14 }, { 6, 11 }, { 7, 10 }, { 2, 15 } };

/** @return how many places parallel slalom has */
int parallelInfoPlaces()
{
    return static_cast<int>( parallelSlopes().size() );
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string parallelInfoPlaceName( int place )
{
    return parallelSlopes()[std::clamp( place, 0, parallelInfoPlaces() - 1 )].m_name;
}

/**
 * @param[in] place  one of them
 * @return its resort and nation for the picker's column
 */
std::string parallelInfoResort( int place )
{
    const SlopeSpecS &sp = parallelSlopes()[std::clamp( place, 0, parallelInfoPlaces() - 1 )];
    const ResortS    *r = alpineResort( sp.m_resort );
    return r ? resortColumn( *r ) : std::string( sp.m_place );
}

/**
 * @param[in] place  one of them
 * @return its own light (WeatherE): a city's floodlit evening duel
 */
int parallelInfoLight( int place )
{
    return static_cast<int>( parallelSlopes()[std::clamp( place, 0, parallelInfoPlaces() - 1 )].m_light );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> parallelInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Parallel>( c, place );
}

/**
 * @param[in] s      the settings (the best heat)
 * @param[in] place  the slope
 * @return the menu's line on it
 */
std::string parallelInfoLine( const SettingsS &s, int place )
{
    const SlopeSpecS &sp = parallelSlopes()[std::clamp( place, 0, parallelInfoPlaces() - 1 )];
    std::string       info = std::string( sp.note() ) + L( " \xC2\xB7 16 im K.-o.", " \xC2\xB7 16 in knock-out heats" );
    const float       best = s.best( "parallel", sp.key() ).m_time;
    if ( best > 0.0f )
        info += std::string( L( "  \xC2\xB7  bester Lauf ", "  \xC2\xB7  best heat " ) ) + raceClock( best );
    return info;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings
 * @return the menu's line on the controls
 */
std::string parallelHelp( bool gamepad, const SettingsS &s )
{
    std::string help = tapHelp( gamepad, 0 ) + "  \xC2\xB7  " + tapHelp( gamepad, 1 );
    if ( s.m_players > 1 )
        help += L( "  \xC2\xB7  zu zweit nebeneinander: Spieler 2 am Gamepad",
                   "  \xC2\xB7  two side by side: player 2 on a gamepad" );
    return help;
}

/**
 * @brief A gamepad's trigger as 0 released .. 1 fully pressed (as Input reads them).
 * @param[in]     raw   raylib's axis: -1 released .. 1 fully pressed
 * @param[in,out] seen  seen released: until then it counts as released
 * @return 0 .. 1
 */
float padTrigger( float raw, bool &seen )
{
    if ( raw < -0.9f ) seen = true;
    if ( !seen ) return 0.0f;
    return clampf( ( ( raw + 1.0f ) * 0.5f - 0.04f ) / 0.96f, 0.0f, 1.0f );
}

}   // namespace

void Bracket::start( int difficulty, int humans, bool female, unsigned seed )
{
    m_difficulty = std::clamp( difficulty, 0, 2 );
    m_seed = seed;
    m_round = 0;
    humans = std::clamp( humans, 1, 2 );
    for ( std::vector<HeatS> &h : m_heats ) h.clear();
    // The field: the best computers come close to the computer's clean run on the hardest level.
    const float                 lo = m_difficulty == 0 ? 1.040f : m_difficulty == 1 ? 1.012f : 1.000f;
    const float                 hi = m_difficulty == 0 ? 1.150f : m_difficulty == 1 ? 1.085f : 1.045f;
    Rng                         rng( seed );
    const int                   others = 16 - humans;
    const std::vector<AthleteS> names = pickAthletes( female, others, seed * 31u + 5u );
    m_field.assign( 16, DuelistS{} );
    // The players are seeded 9 and 10 (in different halves); the computers take the other seeds by their level.
    int k = 0;
    for ( int s = 1; s <= 16; ++s )
    {
        DuelistS &d = m_field[s - 1];
        d.m_seed = s;
        if ( s == 9 || ( s == 10 && humans > 1 ) )
        {
            d.m_human = s == 9 ? 0 : 1;
            d.m_name = Race::humanName( d.m_human, humans );
            continue;
        }
        d.m_name = names[k].m_name;
        d.m_nation = names[k].m_nation;
        d.m_level = lo + ( hi - lo ) * static_cast<float>( k ) / ( others - 1 ) + rng.range( -0.004f, 0.004f );
        ++k;
    }
    for ( const auto &p : Pairs )
    {
        HeatS h;
        h.m_racer[0] = p[0] - 1;
        h.m_racer[1] = p[1] - 1;
        m_heats[0].push_back( h );
    }
}

int Bracket::duelistOf( int human ) const
{
    for ( size_t i = 0; i < m_field.size(); ++i )
        if ( m_field[i].m_human == human ) return static_cast<int>( i );
    return -1;
}

int Bracket::heatOf( int human ) const
{
    if ( finished() ) return -1;
    const int                 d = duelistOf( human );
    const std::vector<HeatS> &heats = m_heats[m_round];
    for ( size_t k = 0; k < heats.size(); ++k )
        if ( heats[k].m_racer[0] == d || heats[k].m_racer[1] == d ) return static_cast<int>( k );
    return -1;
}

void Bracket::result( int heat, const float times[2], const int gates[2] )
{
    HeatS &h = m_heats[m_round][heat];
    for ( int s = 0; s < 2; ++s )
    {
        h.m_time[s] = times[s] > 0.0f ? times[s] : -1.0f;
        h.m_gates[s] = gates[s];
    }
    // The first over the line; out both, who got further.
    if ( h.m_time[0] > 0.0f && ( h.m_time[1] <= 0.0f || h.m_time[0] <= h.m_time[1] ) )
        h.m_winner = h.m_racer[0];
    else if ( h.m_time[1] > 0.0f )
        h.m_winner = h.m_racer[1];
    else
        h.m_winner = h.m_gates[1] > h.m_gates[0] ? h.m_racer[1] : h.m_racer[0];
}

void Bracket::raceOthers( float reference )
{
    if ( finished() ) return;
    for ( size_t k = 0; k < m_heats[m_round].size(); ++k )
    {
        HeatS &h = m_heats[m_round][k];
        if ( h.m_winner >= 0 || m_field[h.m_racer[0]].m_human >= 0 || m_field[h.m_racer[1]].m_human >= 0 ) continue;
        Rng   rng( m_seed * 7919u + static_cast<unsigned>( m_round ) * 104729u + static_cast<unsigned>( k ) * 613u +
                   11u );
        float times[2] = {};
        int   gates[2] = {};
        for ( int s = 0; s < 2; ++s )
        {
            const bool out = rng.uniform() < 0.05f;
            times[s] = out ? -1.0f : reference * m_field[h.m_racer[s]].m_level * ( 1.0f + rng.normal() * 0.008f );
            gates[s] = out ? rng.below( 20 ) : 99;
        }
        result( static_cast<int>( k ), times, gates );
    }
}

bool Bracket::roundDone() const
{
    if ( finished() ) return true;
    for ( const HeatS &h : m_heats[m_round] )
        if ( h.m_winner < 0 ) return false;
    return true;
}

void Bracket::nextRound()
{
    if ( finished() || !roundDone() ) return;
    const std::vector<HeatS> &now = m_heats[m_round];
    auto loser = []( const HeatS &h ) { return h.m_winner == h.m_racer[0] ? h.m_racer[1] : h.m_racer[0]; };
    if ( m_round < 2 )
        for ( size_t k = 0; k + 1 < now.size(); k += 2 )
        {
            HeatS h;
            h.m_racer[0] = now[k].m_winner;
            h.m_racer[1] = now[k + 1].m_winner;
            m_heats[m_round + 1].push_back( h );
        }
    else if ( m_round == 2 )
    {
        // The small final of the semi-finals' losers, then the final.
        HeatS small, final;
        small.m_racer[0] = loser( now[0] );
        small.m_racer[1] = loser( now[1] );
        final.m_racer[0] = now[0].m_winner;
        final.m_racer[1] = now[1].m_winner;
        m_heats[3] = { small, final };
    }
    ++m_round;
    if ( finished() ) rankAll();
}

void Bracket::rankAll()
{
    for ( DuelistS &d : m_field ) d.m_rank = 0;
    const HeatS &small = m_heats[3][0], &final = m_heats[3][1];
    auto         loser = []( const HeatS &h ) { return h.m_winner == h.m_racer[0] ? h.m_racer[1] : h.m_racer[0]; };
    m_field[final.m_winner].m_rank = 1;
    m_field[loser( final )].m_rank = 2;
    m_field[small.m_winner].m_rank = 3;
    m_field[loser( small )].m_rank = 4;
    // The losers of the quarter-finals 5th to 8th, of the round of sixteen 9th to 16th: by their time in the heat
    // they lost (out last, by the gates they got), then by seed.
    int next = 5;
    for ( int round : { 1, 0 } )
    {
        std::vector<std::pair<float, int>> lost;
        for ( const HeatS &h : m_heats[round] )
        {
            const int   s = h.m_winner == h.m_racer[0] ? 1 : 0;
            const float key = h.m_time[s] > 0.0f ? h.m_time[s] : 1000.0f - static_cast<float>( h.m_gates[s] );
            lost.push_back( { key + m_field[h.m_racer[s]].m_seed * 1e-4f, h.m_racer[s] } );
        }
        std::sort( lost.begin(), lost.end() );
        for ( const auto &l : lost ) m_field[l.second].m_rank = next++;
    }
}

PodiumS Bracket::podium() const
{
    PodiumS p;
    if ( !finished() ) return p;
    for ( int r = 1; r <= 3; ++r )
        for ( const DuelistS &d : m_field )
            if ( d.m_rank == r )
            {
                p.m_name[p.m_count] = d.m_name;
                p.m_nation[p.m_count] = d.m_nation;
                p.m_human[p.m_count] = d.m_human;
                ++p.m_count;
            }
    return p;
}

int Bracket::rank( int human ) const
{
    const int d = duelistOf( human );
    return d >= 0 ? m_field[d].m_rank : 0;
}

std::string Bracket::roundName( int round )
{
    switch ( round )
    {
    case 0: return L( "Achtelfinale", "Round of 16" );
    case 1: return L( "Viertelfinale", "Quarter-final" );
    case 2: return L( "Halbfinale", "Semi-final" );
    default: return L( "Finale", "Finals" );
    }
}

std::string Bracket::heatName( int round, int heat )
{
    if ( round == 3 ) return heat == 0 ? L( "Kleines Finale", "Small final" ) : L( "Finale", "Final" );
    return roundName( round );
}

void Bracket::draw( const Ui &ui, Rectangle area ) const
{
    const float s = Ui::scale();
    const Color ink = { 250, 250, 252, 255 }, dim = { 150, 160, 178, 255 }, accent = { 255, 196, 40, 255 };
    const Color red = { 225, 60, 60, 255 }, blue = { 80, 130, 240, 255 };
    const TvReveal reveal( this, area );   // built up as on television
    ui.panel( area, { 10, 18, 34, 225 } );
    const float colW = area.width / 4.0f;
    for ( int r = 0; r < Rounds; ++r )
    {
        const float x = area.x + r * colW + 10 * s;
        ui.text( roundName( r ), x + colW * 0.5f - 10 * s, area.y + 12 * s, 22 * s, r == m_round ? accent : ink,
                 AlignE::CENTER );
        const std::vector<HeatS> &heats = m_heats[r];
        const int                 slots = r == 3 ? 2 : 8 >> r;
        for ( int k = 0; k < slots; ++k )
        {
            // Each heat in the middle of the two it comes from; the finals stacked, the final on top.
            const int   row = r == 3 ? ( k == 1 ? 0 : 1 ) : k;
            const float span = ( area.height - 60 * s ) / static_cast<float>( r == 3 ? 4 : slots );
            const float y =
                area.y + 50 * s + ( r == 3 ? span * ( 1.0f + row * 1.6f ) : span * row ) + span * 0.5f - 22 * s;
            const float bw = colW - 20 * s, bh = 44 * s;
            ui.panel( { x, y, bw, bh }, { 255, 255, 255, static_cast<unsigned char>( r == 3 && k == 1 ? 34 : 18 ) } );
            if ( r == 3 ) ui.text( heatName( 3, k ), x + bw * 0.5f, y - 20 * s, 15 * s, dim, AlignE::CENTER );
            if ( k >= static_cast<int>( heats.size() ) ) continue;
            const HeatS &h = heats[k];
            for ( int side = 0; side < 2; ++side )
            {
                const int       d = h.m_racer[side];
                const DuelistS &du = m_field[d];
                const bool      won = h.m_winner == d, lost = h.m_winner >= 0 && !won;
                const float     ly = y + 3 * s + side * 20 * s;
                DrawRectangleRec( { x + 3 * s, ly + 3 * s, 4 * s, 14 * s }, side == 0 ? red : blue );
                std::string name = du.m_name;
                if ( name.size() > 18 ) name = name.substr( 0, 17 ) + ".";
                ui.text( name, x + 12 * s, ly, 16 * s, du.m_human >= 0 ? accent : lost ? dim : ink );
                if ( h.m_winner >= 0 )
                    ui.text( h.m_time[side] > 0.0f ? raceClock( h.m_time[side] ) : std::string( L( "aus", "DNF" ) ),
                             x + bw - 6 * s, ly, 15 * s, won ? ink : dim, AlignE::RIGHT );
            }
        }
    }
}

void checkParallel( VerdictS &v )
{
    std::printf( "\nParallel slalom\n" );
    CoarseS coarse;
    for ( const SlopeSpecS &spec : parallelSlopes() )
    {
        SlalomSlope slope;
        slope.build( spec, true, 0, false );
        float times[2] = {};
        for ( int lane = 0; lane < 2; ++lane )
        {
            const SlalomRunS  r = simulateRun( slope, lane, nullptr, &slope.turns( lane ) );
            const std::string name = std::string( spec.m_name ) + ( lane == 0 ? " red" : " blue" );
            std::printf( "%-20s drop %5.1f m  length %4.0f m  gates %2d  %5.2f s  mean %4.1f top %4.1f m/s  clear %.2f m  hits %d%s\n",
                         name.c_str(), slope.drop(), slope.finish(), r.m_gates, r.m_time, r.m_meanSpeed, r.m_topSpeed,
                         r.m_clear, r.m_hits, r.m_finished ? "" : "  OUT" );
            v.fail( !r.m_finished, name + ": the computer is out at gate", static_cast<float>( r.m_passed ) );
            v.fail( r.m_time < 20.0f || r.m_time > 25.0f, name + ": a heat out of range (s)", r.m_time );
            times[lane] = r.m_time;
            coarsePlayers( slope, lane, 8, coarse );
        }
        v.fail( std::fabs( times[0] - times[1] ) > 0.3f,
                std::string( spec.m_name ) + ": the two courses are not alike (s)", times[0] - times[1] );
        // The bracket ranks all sixteen, once each, on every difficulty and with two players; the players meet in the
        // finals at the soonest.
        for ( int d = 0; d < 3; ++d )
            for ( int humans = 1; humans <= 2; ++humans )
            {
                Bracket b;
                b.start( d, humans, false, 5u + d * 3u + humans );
                bool met = false;
                while ( !b.finished() )
                {
                    for ( int h = 0; h < humans; ++h )
                    {
                        const int heat = b.heatOf( h );
                        if ( heat < 0 || b.heats( b.round() )[heat].m_winner >= 0 ) continue;
                        const HeatS &hh = b.heats( b.round() )[heat];
                        met = met || ( b.field()[hh.m_racer[0]].m_human >= 0 && b.field()[hh.m_racer[1]].m_human >= 0 &&
                                       b.round() < 3 );
                        // A player wins the first two rounds, then loses.
                        const bool  first = b.field()[hh.m_racer[0]].m_human == h;
                        const float mine = b.round() < 2 ? times[0] * 0.99f : times[0] * 1.2f;
                        const float other = times[0] * 1.05f;
                        const float t[2] = { first ? mine : other, first ? other : mine };
                        const int   g[2] = { 99, 99 };
                        b.result( heat, t, g );
                    }
                    b.raceOthers( times[0] );
                    b.nextRound();
                }
                std::vector<int> ranks;
                for ( const DuelistS &du : b.field() ) ranks.push_back( du.m_rank );
                std::sort( ranks.begin(), ranks.end() );
                bool all = ranks.size() == 16;
                for ( int i = 0; all && i < 16; ++i ) all = ranks[i] == i + 1;
                std::printf( "%-20s bracket %s, %d player(s): places 1-16 %s, podium %d, player 1 %d.%s\n", spec.m_name,
                             d == 0   ? "easy  "
                             : d == 1 ? "medium"
                                      : "hard  ",
                             humans, all ? "yes" : "NO", b.podium().m_count, b.rank( 0 ),
                             met ? "  the players met too early" : "" );
                v.fail( !all, std::string( spec.m_name ) + ": the bracket does not rank all sixteen",
                        static_cast<float>( ranks.size() ) );
                v.fail( b.podium().m_count != 3, std::string( spec.m_name ) + ": no podium",
                        static_cast<float>( b.podium().m_count ) );
                v.fail( met, std::string( spec.m_name ) + ": the two players meet before the finals", 0.0f );
            }
    }
    judgeCoarse( v, "parallel", coarse );
}

/**
 * @return the parallel slalom's "Erste Schritte"
 */
const TutorialS *parallelTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Parallelslalom";
        tut.m_nameEn = "First steps: parallel slalom";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Zwei Kurse nebeneinander: du f\xC3\xA4hrst Rot, der Gegner Blau. Nach den T\xC3\xB6nen: {action} zum Absto\xC3\x9F" "en.",
              "Two courses side by side: you ski red, your rival blue. After the tones: {action} to push off.", "start", "go", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Vor jedem Tor schlie\xC3\x9Ft sich ein Ring. Tippe genau dann, wenn er sich schlie\xC3\x9Ft, die Seite des Tors an: {left} oder {right}.",
              "A ring closes in front of every gate. Tap the side of the gate exactly as it closes: {left} or {right}.", "turn", "tap", TutInputE::NONE, 0.35f, 0.0f );
        step( "Gr\xC3\xBCn und 'Perfekt!' hei\xC3\x9Ft: im Takt. Wer zuerst im Ziel ist, kommt weiter \xE2\x80\x93 jedes Tor im Takt spart Zehntel.",
              "Green and 'Perfect!' means on the beat. Whoever is over the line first goes on \xE2\x80\x93 every gate on the beat saves tenths.", "", "",
              TutInputE::NONE, 1.0f, 6.0f );
        step( "Noch eins \xE2\x80\x93 etwas schneller. Antippen, wenn der Ring sich schlie\xC3\x9Ft.", "Another one \xE2\x80\x93 a little faster. Tap as the ring closes.", "turn", "tap",
              TutInputE::NONE, 0.6f, 0.0f );
        step( "Du musst nur den Takt halten, die Linie findet der Fahrer selbst. Fahr weiter: es geht K.-o. mit 16 Fahrern.",
              "You only keep the beat, the skier finds the line himself. Carry on: it is a knock-out with sixteen racers.", "finish", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

const SportInfoS &parallelInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_PARALLEL;
        i.m_nameDe = "Parallelslalom";
        i.m_nameEn = "Parallel slalom";
        i.m_placeDe = "Hang";
        i.m_placeEn = "Slope";
        i.m_placeCount = parallelInfoPlaces;
        i.m_placeName = parallelInfoPlaceName;
        i.m_placeResort = parallelInfoResort;
        i.m_make = parallelInfoMake;
        i.m_info = parallelInfoLine;
        i.m_help = parallelHelp;
        i.m_tutorial = parallelTutorial;
        i.m_placeLight = parallelInfoLight;
        return i;
    }();
    return info;
}

Parallel::Parallel( SportContextS &c, int place )
{
    const int count = static_cast<int>( parallelSlopes().size() );
    m_spec = parallelSlopes()[std::clamp( place, 0, count - 1 )];
    if ( const ResortS *rs = alpineResort( m_spec.m_resort ) )
        m_light = resortLight( *rs, weatherOf( c, m_spec.m_light ) );
    else
        m_light = lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_design = c.m_settings.m_design;
    m_event = c.m_event;
    m_demo = c.m_launch.m_demo;
    m_seed = 23u + m_spec.m_seed * 911u + c.m_weatherSeed;
    // The computer's clean runs on both courses: the computers' pace and the rhythm's pulse.
    SlalomSlope sim;
    sim.build( m_spec, true, 0, false );
    float sum = 0.0f;
    for ( int lane = 0; lane < 2; ++lane )
    {
        const SlalomRunS r = simulateRun( sim, lane, &m_computer[lane], &sim.turns( lane ) );
        sum += r.m_finished ? r.m_time : 23.0f;
        for ( const TurnS &t : sim.turns( lane ) ) m_edges[lane].push_back( t.m_edgeX );
    }
    m_reference = sum * 0.5f;
    m_slope.build( m_spec, true, 0, true, c.m_settings.m_graphics );
    for ( int lane = 0; lane < 2; ++lane )
    {
        std::vector<TurnS> &turns = m_slope.turns( lane );
        for ( size_t k = 0; k < turns.size() && k < m_edges[lane].size(); ++k ) turns[k].m_edgeX = m_edges[lane][k];
    }
    m_best = c.m_settings.best( "parallel", m_spec.key() ).m_time;
    loadSlalomGear();
    newEvent();
}

Parallel::~Parallel()
{
    unloadSlalomGear();
}

int Parallel::padCount()
{
    int n = 0;
    for ( int i = 0; i < 4; ++i ) n += IsGamepadAvailable( i ) ? 1 : 0;
    return n;
}

int Parallel::padIndex( int k )
{
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) && k-- == 0 ) return i;
    return -1;
}

void Parallel::newEvent()
{
    m_bracket.start( m_difficulty, m_players, m_female, m_seed++ );
    m_newBest = false;
    setUpHeats();
    m_phase = PhaseE::BRACKET;
    m_phaseTime = 0.0f;
}

void Parallel::setUpHeats()
{
    m_racers.clear();
    m_ring[0].clear();
    m_ring[1].clear();
    m_closeReady = false;
    m_replayT = -1.0f;
    m_viewCount = 0;
    Rng       rng( m_seed * 131u + static_cast<unsigned>( m_bracket.round() ) * 17u );
    const int heats[2] = { m_bracket.heatOf( 0 ), m_players > 1 ? m_bracket.heatOf( 1 ) : -1 };
    m_views[0] = m_views[1] = ViewS{};
    for ( int h = 0; h < m_players; ++h )
    {
        if ( heats[h] < 0 ) continue;
        if ( h == 1 && heats[1] == heats[0] && m_viewCount == 1 )
        {
            // The two players against each other: the same heat, each on his half of the screen.
            ViewS &v = m_views[m_viewCount++];
            v.m_racer = m_views[0].m_rival;
            v.m_rival = m_views[0].m_racer;
            continue;
        }
        const HeatS &heat = m_bracket.heats( m_bracket.round() )[heats[h]];
        // Player one on the red course, player two on the blue one; both in one heat: red and blue.
        const int first = static_cast<int>( m_racers.size() );
        const int mine = m_bracket.field()[heat.m_racer[0]].m_human == h ? 0 : 1;
        for ( int side = 0; side < 2; ++side )
        {
            RacerS          r;
            const DuelistS &d = m_bracket.field()[heat.m_racer[side]];
            r.m_duelist = heat.m_racer[side];
            r.m_human = m_demo ? -1 : d.m_human;
            r.m_heat = heats[h];
            r.m_side = side;
            const int lane = side == mine ? h : 1 - h;
            r.m_skier.reset( m_slope, lane );
            r.m_skier.setAssist( m_difficulty );
            r.m_pace = std::max( 1.0f, d.m_human >= 0 ? 1.0f : d.m_level );
            // Now and then a computer straddles a pole: more often on the easier levels.
            const float slip = m_difficulty == 0 ? 0.10f : m_difficulty == 1 ? 0.06f : 0.04f;
            const int   gates = static_cast<int>( m_slope.gates( lane ).size() );
            if ( d.m_human < 0 && rng.uniform() < slip ) r.m_mistake = 3 + rng.below( std::max( 1, gates - 6 ) );
            r.m_react = rng.range( 0.15f, 0.30f );
            OutfitS o;
            if ( d.m_human >= 0 )
            {
                const Color main = d.m_human == 0 ? Color{ 210, 30, 40, 255 } : Color{ 30, 90, 210, 255 };
                o.m_suitA = main;
                o.m_helmet = main;
                o.m_suitB = { 245, 245, 245, 255 };
                o.m_suitC = { 40, 40, 46, 255 };
                if ( d.m_human == 0 && m_design > 0 ) o = designOutfit( m_design, m_female, true );
            }
            else
            {
                nationOutfit( o, d.m_nation );   // the nation's team suit
                o.m_looks = looksOf( d.m_name, m_female );   // his own height, build and face
            }
            o.m_skis = { 235, 235, 240, 255 };
            o.m_female = m_female;
            o.m_alpine = true;
            r.m_skier.dress( o );
            m_racers.push_back( r );
        }
        ViewS &v = m_views[m_viewCount++];
        v = ViewS{};
        v.m_racer = first + mine;
        v.m_rival = first + 1 - mine;
    }
    m_marks.clearSpray();
}

void Parallel::controls( const SportContextS &c, const InputS &in, SlalomInputS out[2], bool pushed[2] )
{
    const SettingsS &s = c.m_settings;
    out[0] = out[1] = SlalomInputS{};
    pushed[0] = pushed[1] = false;
    auto pad = [&]( int k, SlalomInputS &o, bool &push )
    {
        const int p = padIndex( k );
        if ( p < 0 ) return;
        float x = stickAxis( GetGamepadAxisMovement( p, GAMEPAD_AXIS_LEFT_X ), s.m_deadZone, s.m_stickSens );
        if ( IsGamepadButtonDown( p, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) x = -1.0f;
        if ( IsGamepadButtonDown( p, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) x = 1.0f;
        const float y = stickAxis( GetGamepadAxisMovement( p, GAMEPAD_AXIS_LEFT_Y ), s.m_deadZone, 100 );
        o.m_stick = x;
        o.m_check = clampf( ( y - 0.3f ) / 0.7f, 0.0f, 1.0f );
        o.m_left = padTrigger( GetGamepadAxisMovement( p, GAMEPAD_AXIS_LEFT_TRIGGER ), m_padSeen[p][0] );
        o.m_right = padTrigger( GetGamepadAxisMovement( p, GAMEPAD_AXIS_RIGHT_TRIGGER ), m_padSeen[p][1] );
        push = IsGamepadButtonPressed( p, s.m_pad[PA_ACTION] ) ||
               IsGamepadButtonPressed( p, GAMEPAD_BUTTON_RIGHT_TRIGGER_2 );
    };
    auto keys = [&]( bool bound, bool arrows, SlalomInputS &o, bool &push )
    {
        const bool left = ( bound && IsKeyDown( s.m_keys[KA_LEFT] ) ) || ( arrows && IsKeyDown( KEY_LEFT ) );
        const bool right = ( bound && IsKeyDown( s.m_keys[KA_RIGHT] ) ) || ( arrows && IsKeyDown( KEY_RIGHT ) );
        const bool down = ( bound && IsKeyDown( s.m_keys[KA_DOWN] ) ) || ( arrows && IsKeyDown( KEY_DOWN ) );
        o.m_stick = ( right ? 1.0f : 0.0f ) - ( left ? 1.0f : 0.0f );
        o.m_check = down ? 1.0f : 0.0f;
        push = bound ? IsKeyPressed( s.m_keys[KA_ACTION] )
                     : IsKeyPressed( KEY_RIGHT_CONTROL ) || IsKeyPressed( KEY_ENTER );
    };
    const int pads = padCount();
    if ( m_players < 2 || pads >= 2 )
    {
        // Player one as the game reads him: the keyboard and the first gamepad.
        out[0] = slalomControls( in );
        pushed[0] = in.m_jump.m_action;
        if ( m_players > 1 ) pad( 1, out[1], pushed[1] );
    }
    else if ( pads == 1 )
    {
        keys( true, true, out[0], pushed[0] );
        pad( 0, out[1], pushed[1] );
    }
    else
    {
        keys( true, false, out[0], pushed[0] );
        keys( false, true, out[1], pushed[1] );
    }
    // The taps: a flick, an arrow, a trigger past its middle (each player's own reader).
    for ( int k = 0; k < 2; ++k )
    {
        out[k].m_assist = true;
        out[k].m_tap = m_taps[k].read( out[k] );
    }
}

std::string Parallel::controlsName( int human ) const
{
    const int pads = padCount();
    if ( human == 0 )
        return pads >= 2 || m_players < 2 ? ( pads > 0 ? L( "Gamepad 1 oder Tastatur", "gamepad 1 or keyboard" )
                                                       : L( "Tastatur", "keyboard" ) )
                                          : L( "Tastatur", "keyboard" );
    if ( pads >= 2 ) return L( "Gamepad 2", "gamepad 2" );
    if ( pads == 1 ) return L( "Gamepad", "gamepad" );
    return L( "Pfeile und Strg rechts", "arrows and right Ctrl" );
}

void Parallel::recordPair()
{
    // Only a single player's heat (or the demo's) is kept: in the split screen the two pictures have no time for a replay.
    if ( m_phase != PhaseE::RACE || m_viewCount != 1 || m_views[0].m_racer < 0 || m_views[0].m_rival < 0 ) return;
    for ( int k = 0; k < 2; ++k )
    {
        const SlalomSkier &s = m_racers[k == 0 ? m_views[0].m_racer : m_views[0].m_rival].m_skier;
        if ( s.state() != SkierE::RACE && !( s.state() == SkierE::FINISHED && s.stateTime() < 1.4f ) ) continue;
        const float key = s.state() == SkierE::FINISHED ? s.time() + s.stateTime() : s.time();
        if ( !m_ring[k].empty() && key <= m_ring[k].back().m_key ) continue;
        m_ring[k].push_back( { key, s } );
        while ( m_ring[k].size() > 2 && m_ring[k].front().m_key < key - 2.6f ) m_ring[k].pop_front();
    }
}

void Parallel::judgeClose( const SportContextS &c )
{
    // Two over the line within a hair of each other: the photo finish. The heat is decided by the racers' times, and the
    // replay shows the two at matching times, so the winner crosses first.
    const bool single = m_viewCount == 1 && m_views[0].m_racer >= 0 && m_views[0].m_rival >= 0;
    if ( single && m_ring[0].size() > 8 && m_ring[1].size() > 8 )
    {
        const RacerS &a = m_racers[m_views[0].m_racer], &b = m_racers[m_views[0].m_rival];
        if ( a.m_skier.state() == SkierE::FINISHED && b.m_skier.state() == SkierE::FINISHED )
        {
            const float ta = a.m_skier.time(), tb = b.m_skier.time(), margin = std::fabs( ta - tb );
            if ( margin < PhotoFinishMargin || c.m_launch.m_photoFinish )
            {
                const bool    aFirst = ta <= tb;
                const RacerS &f = aFirst ? a : b, &l = aFirst ? b : a;
                m_close = {};
                m_close.m_margin = margin;
                m_close.m_nameA = m_bracket.field()[f.m_duelist].m_name;
                m_close.m_nameB = m_bracket.field()[l.m_duelist].m_name;
                m_close.m_timeA = std::min( ta, tb );
                m_close.m_timeB = std::max( ta, tb );
                m_closeFrom = m_close.m_timeA - 0.9f;
                m_close.m_scanFrom = 0.85f;
                m_close.m_scanTo = 0.9f + margin + 0.3f;
                m_close.m_span = m_close.m_scanTo + 0.3f;
                m_close.m_stretch = 8.0f;
                m_closeReady = true;
            }
        }
    }
}

bool Parallel::takeCloseFinish( CloseFinishS &out )
{
    if ( !m_closeReady ) return false;
    m_closeReady = false;
    out = m_close;
    return true;
}

Vector3 Parallel::finishLinePoint() const
{
    const float x = m_slope.finish(), z = m_slope.courseZ( x );
    return { x, m_slope.height( x, z ), z };
}

void Parallel::replayAt( SportContextS &c, float t )
{
    ( void )c;
    if ( t < 0.0f || m_ring[0].size() < 2 || m_ring[1].size() < 2 )
    {
        m_replayT = -1.0f;
        return;
    }
    m_replayT = t;
    // Each racer at the recorded moment: the pose of the nearer frame, his place blended between the two.
    const float at = m_closeFrom + t;
    for ( int k = 0; k < 2; ++k )
    {
        const std::deque<SnapS> &ring = m_ring[k];
        size_t                   i = 1;
        while ( i + 1 < ring.size() && ring[i].m_key < at ) ++i;
        const SnapS &p = ring[i - 1], &q = ring[i];
        const float  f = clampf( ( at - p.m_key ) / std::max( q.m_key - p.m_key, 1e-4f ), 0.0f, 1.0f );
        m_replaySk[k] = f < 0.5f ? p.m_skier : q.m_skier;
        const Matrix a = p.m_skier.world(), b = q.m_skier.world();
        const float *pa = &a.m0, *pb = &b.m0;
        float       *pm = &m_replayWorld[k].m0;
        for ( int j = 0; j < 16; ++j ) pm[j] = pa[j] + ( pb[j] - pa[j] ) * f;
    }
    // The camera: at the line, from the side of the slope, low, the finish line across the picture's middle.
    const Vector3 line = finishLinePoint();
    Camera3D     &cam = m_views[0].m_cam;
    cam.position = { line.x + 1.5f, line.y + 1.3f, line.z - 24.0f };
    cam.target = { line.x, line.y + 0.9f, line.z };
    cam.up = { 0.0f, 1.0f, 0.0f };
    cam.fovy = 30.0f;
    cam.projection = CAMERA_PERSPECTIVE;
}

void Parallel::drawReplay( SportContextS &c )
{
    Renderer     &r = c.m_renderer;
    const Vector3 line = finishLinePoint();
    r.setSnowExposure( 0.82f );
    auto scene = [&]( bool shadow )
    {
        m_slope.drawScenery( r, c.m_figure, true );
        m_slope.drawPoles( r, line.x - 80.0f, line.x + 60.0f );
        for ( int k = 0; k < 2; ++k ) m_replaySk[k].draw( r, c.m_figure, m_replayWorld[k] );
        ( void )shadow;
    };
    m_slope.setPanorama( r );
    r.shadowPass( line, 40.0f, m_light, [&]() { scene( true ); } );
    r.begin( m_views[0].m_cam, m_light, m_clock );
    m_slope.setLamps( r );
    r.setSnowWear( 0.40f + 0.14f * static_cast<float>( m_bracket.round() ) );   // each round's heats cut it deeper
    scene( false );
    r.end();
}

void Parallel::heatsOver( SportContextS &c )
{
    std::vector<int> done;
    for ( const RacerS &r : m_racers )
    {
        if ( std::find( done.begin(), done.end(), r.m_heat ) != done.end() ) continue;
        done.push_back( r.m_heat );
        float times[2] = {};
        int   gates[2] = {};
        for ( const RacerS &q : m_racers )
            if ( q.m_heat == r.m_heat )
            {
                times[q.m_side] = q.m_skier.state() == SkierE::FINISHED ? q.m_skier.time() : -1.0f;
                gates[q.m_side] = q.m_skier.nextGate();
            }
        m_bracket.result( r.m_heat, times, gates );
    }
    // The achievements: a duel won by a hair, a heat without a pole touched.
    for ( const RacerS &r : m_racers )
    {
        if ( m_bracket.field()[r.m_duelist].m_human < 0 || r.m_skier.state() != SkierE::FINISHED ) continue;
        if ( r.m_skier.hits() == 0 ) unlockAchievement( c.m_settings, "PARALLEL_CLEAN" );
        const HeatS &h = m_bracket.heats( m_bracket.round() )[r.m_heat];
        const float  mine = h.m_time[r.m_side], theirs = h.m_time[1 - r.m_side];
        if ( h.m_winner == r.m_duelist && theirs > 0.0f && theirs - mine < 0.05f ) unlockAchievement( c.m_settings, "PARALLEL_PHOTO" );
    }
    // The record: a player's fastest heat on this slope.
    for ( const RacerS &r : m_racers )
    {
        if ( m_bracket.field()[r.m_duelist].m_human < 0 || r.m_skier.state() != SkierE::FINISHED ) continue;
        const float t = r.m_skier.time();
        RecordS    &rec = c.m_settings.record( "parallel", m_spec.key() );
        if ( rec.m_time <= 0.0f || t < rec.m_time )
        {
            rec.m_time = t;
            m_best = t;
            m_newBest = true;
            if ( !m_demo )
            {
                c.m_audio.fanfare( false );
                c.m_settings.logRecord( "parallel:" + m_spec.key(), t );
                steamScore( "parallel:" + m_spec.key(), static_cast<int>( t * 1000.0f ), true );
            }
        }
    }
    // The announcer: the (first) player's time; the commentator: the duel won or lost, and by how much.
    if ( m_viewCount > 0 && m_views[0].m_racer >= 0 && m_views[0].m_racer < static_cast<int>( m_racers.size() ) )
    {
        const RacerS &me = m_racers[static_cast<size_t>( m_views[0].m_racer )];
        const HeatS  &h = m_bracket.heats( m_bracket.round() )[me.m_heat];
        const float   mine = h.m_time[me.m_side], theirs = h.m_time[1 - me.m_side];
        if ( mine > 0.0f ) commentary().finish( mine, UnitE::TIME, 0, 0, m_newBest ? BestE::TIME : BestE::NONE );
        commentary().duel( h.m_winner == me.m_duelist, mine > 0.0f && theirs > 0.0f ? std::fabs( mine - theirs ) : -1.0f );
    }
}

void Parallel::next( SportContextS &c )
{
    if ( m_phase == PhaseE::FINAL )
    {
        if ( m_event )
        {
            m_eventOver = true;
            m_done = true;
        }
        else
            newEvent();
        return;
    }
    if ( m_phase == PhaseE::BRACKET && m_viewCount > 0 )
    {
        // Into the start gates; the announcer names the round.
        for ( ViewS &v : m_views ) v.m_cut = true;
        m_phase = PhaseE::START;
        m_phaseTime = 0.0f;
        const int round = m_bracket.round(), heat = m_racers[m_views[0].m_racer].m_heat;
        commentary().round( round == 0 ? RoundE::EIGHTH : round == 1 ? RoundE::QUARTER : round == 2 ? RoundE::SEMI
                                                      : heat == 0  ? RoundE::SMALL_FINAL
                                                                   : RoundE::FINAL );
        return;
    }
    // The round's other heats, then on; with no player left the rest goes by without one.
    m_bracket.raceOthers( m_reference );
    m_bracket.nextRound();
    setUpHeats();
    while ( !m_bracket.finished() && m_viewCount == 0 )
    {
        m_bracket.raceOthers( m_reference );
        m_bracket.nextRound();
        setUpHeats();
    }
    m_newBest = false;
    m_phase = m_bracket.finished() ? PhaseE::FINAL : PhaseE::BRACKET;
    m_phaseTime = 0.0f;
    if ( m_phase == PhaseE::FINAL ) c.m_audio.cowbells( 3.0f );
}

void Parallel::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    if ( in.m_back ) m_done = true;
    SlalomInputS control[2];
    bool         pushed[2];
    controls( c, in, control, pushed );
    bool action = in.m_jump.m_action || pushed[1];
    if ( m_demo )
        action = ( m_phase == PhaseE::BRACKET && m_phaseTime > 3.0f ) ||
                 ( m_phase == PhaseE::RESULT && m_phaseTime > ( m_meet > 0.0f ? 6.4f : 3.5f ) ) ||
                 ( m_phase == PhaseE::FINAL && m_phaseTime > 6.0f );
    switch ( m_phase )
    {
    case PhaseE::BRACKET:
    case PhaseE::FINAL:
        if ( m_phaseTime > 0.6f && action ) next( c );
        break;
    case PhaseE::RESULT:
        if ( m_phaseTime > 1.2f && action ) next( c );
        break;
    default: break;
    }

    // The start: three short tones, the long one, the gates fall open; each racer pushes off with his own press (the
    // computers with their reflexes), a player who waits too long is pushed after two seconds.
    const float go = 2.4f;
    if ( m_phase == PhaseE::START )
    {
        if ( m_phaseTime > 0.3f ) tutorialEvent( c, "start" );
        for ( int k = 0; k < 3; ++k )
            if ( m_phaseTime >= 0.6f * ( k + 1 ) && m_phaseTime - dt < 0.6f * ( k + 1 ) ) c.m_audio.beep( false );
        if ( m_phaseTime >= go )
        {
            c.m_audio.beep( true );
            commentary().go( GoE::QUIET );
            m_phase = PhaseE::RACE;
            m_phaseTime = 0.0f;
        }
    }
    if ( m_phase == PhaseE::RACE )
    {
        bool allDone = true;
        for ( size_t i = 0; i < m_racers.size(); ++i )
        {
            RacerS      &r = m_racers[i];
            SlalomSkier &s = r.m_skier;
            s.tick( dt );
            if ( !r.m_pushed )
            {
                const bool press = r.m_human >= 0 ? pushed[r.m_human] : m_phaseTime >= r.m_react;
                if ( press || m_phaseTime > 2.0f )
                {
                    if ( r.m_human == 0 ) tutorialEvent( c, "go" );
                    s.go();
                    r.m_pushed = true;
                    r.m_accum = 0.0f;
                }
            }
            if ( r.m_pushed )
            {
                r.m_accum += dt;
                while ( r.m_accum >= PhysicsStep )
                {
                    // The computers drive at every step, as in their clean runs; the demo's racer in view taps the turns
                    // like a good player.
                    const bool         demoHand = m_demo && m_viewCount > 0 && static_cast<int>( i ) == m_views[0].m_racer;
                    const SlalomInputS ctl = r.m_human >= 0 ? control[r.m_human]
                                             : demoHand     ? s.demoHand( m_slope, 0.03f )
                                                            : s.autopilot( m_slope, r.m_pace, &m_computer[s.lane()] );
                    s.step( m_slope, s.state() == SkierE::RACE ? ctl : SlalomInputS{} );
                    if ( r.m_human >= 0 ) control[r.m_human].m_tap = 0;   // a tap is for one step
                    r.m_accum -= PhysicsStep;
                }
                if ( r.m_mistake >= 0 && s.nextGate() >= r.m_mistake ) s.disqualify( OutE::STRADDLE );
            }
            SkierEventsS &e = s.events();
            // The tutorial follows the first player: a ring closes in, a tap, the finish.
            if ( r.m_human == 0 && c.m_tutor )
            {
                if ( s.state() == SkierE::RACE && s.pendingTurn() < static_cast<int>( m_slope.turns( s.lane() ).size() ) && s.untilBeat( m_slope ) < 0.9f )
                    tutorialEvent( c, "turn" );
                if ( e.m_edge ) tutorialEvent( c, "tap" );
                if ( e.m_finish ) tutorialEvent( c, "finish" );
            }
            for ( int v = 0; v < m_viewCount; ++v )
                if ( m_views[v].m_racer == static_cast<int>( i ) )
                {
                    m_views[v].m_feed.note( e );
                    if ( e.m_out ) m_views[v].m_outShown = 0.0f;
                }
            if ( e.m_hit ) c.m_audio.clack( 0.25f + 0.3f * e.m_hitStrength );
            // The pad rumbles only for the player on the first gamepad.
            const bool mine =
                r.m_human == 0 ? padCount() >= 2 || m_players < 2 : r.m_human == 1 && padCount() == 1 && m_players > 1;
            if ( mine )
            {
                if ( e.m_edge ) rumble( 0.0f, 0.22f, 0.05f );
                if ( e.m_hit ) haptic( HapticE::CONTACT_SOFT );
                if ( e.m_out ) haptic( HapticE::CONTACT_HARD );
            }
            if ( e.m_finish ) c.m_audio.cowbells( 2.0f );
            if ( e.m_out && m_viewCount > 0 && static_cast<int>( i ) == m_views[0].m_racer ) commentary().react( ReactE::OUT );
            e = {};
            const bool stopped = ( s.state() == SkierE::FINISHED || s.state() == SkierE::OUT ) && s.stateTime() > 0.3f;
            allDone = allDone && stopped;
            m_marks.mark( s, static_cast<int>( i ), m_rng );
        }
        if ( allDone )
        {
            judgeClose( c );
            heatsOver( c );
            m_phase = PhaseE::RESULT;
            m_phaseTime = 0.0f;
        }
    }
    else if ( m_phase == PhaseE::RESULT )
        for ( RacerS &r : m_racers )
        {
            // Stopping after the line.
            r.m_skier.tick( dt );
            r.m_accum += dt;
            while ( r.m_accum >= PhysicsStep )
            {
                r.m_skier.step( m_slope, SlalomInputS{} );
                r.m_accum -= PhysicsStep;
            }
            r.m_skier.events() = {};
        }
    m_slope.updatePoles( dt );
    m_marks.update( dt );
    for ( ViewS &v : m_views )
    {
        v.m_feed.tick( dt );
        if ( v.m_outShown >= 0.0f ) v.m_outShown += dt;
    }
    // After the duel the two glide over to each other and shake hands (Embrace.h), the winner's free hand on the
    // other's arm: when both came through (one out of the course stays where he went out).
    const float glideFrom = 1.6f, glideTo = 3.8f, shakeAt = glideTo - 0.35f;
    m_meet = 0.0f;
    for ( int pass = 0; pass < 2; ++pass )
        for ( RacerS &r : m_racers )
        {
            const RacerS *o = nullptr;
            for ( const RacerS &q : m_racers )
                if ( &q != &r && q.m_heat == r.m_heat ) o = &q;
            const bool both = m_phase == PhaseE::RESULT && o && r.m_skier.state() == SkierE::FINISHED &&
                              o->m_skier.state() == SkierE::FINISHED;
            if ( !both )
            {
                r.m_skier.meet( {}, 0.0f, 0.0f, 0.0f );
                r.m_skier.embraceAt( -1.0f, MatrixIdentity() );
                r.m_skier.embrace().stop();
                continue;
            }
            if ( pass == 0 )
            {
                // Half way between where they stopped, facing each other: first the skis turn, then they glide.
                const Vector3 a = r.m_skier.pos(), b = o->m_skier.pos();
                Vector3       across = { b.x - a.x, 0.0f, b.z - a.z };
                const float   dist = std::max( Vector3Length( across ), 1e-3f );
                across = across * ( 1.0f / dist );
                Vector3 to = ( a + b ) * 0.5f - across * ( 0.5f * Embrace::gapOf( EmbraceE::HANDSHAKE ) );
                to.y = m_slope.height( to.x, to.z );
                const float w = smooth01( ( m_phaseTime - glideFrom - 0.3f ) / ( glideTo - glideFrom - 0.3f ) );
                r.m_skier.meet( to, std::atan2( across.z, across.x ), w,
                                smooth01( ( m_phaseTime - glideFrom ) / 0.8f ) );
                m_meet = std::max( m_meet, w );
            }
            else if ( m_phaseTime >= shakeAt )
            {
                const HeatS &h = m_bracket.heats( std::min( m_bracket.round(), Bracket::Rounds - 1 ) )[r.m_heat];
                if ( !r.m_skier.embrace().on() )
                    r.m_skier.embrace().start( EmbraceE::HANDSHAKE, h.m_winner == r.m_duelist ? 0 : 1, 2.0f );
                const Matrix mine = heightAbout( r.m_skier.world(), r.m_skier.outfit().m_looks );
                const Matrix theirs = heightAbout( o->m_skier.world(), o->m_skier.outfit().m_looks );
                r.m_skier.embraceAt( m_phaseTime - shakeAt, MatrixMultiply( theirs, MatrixInvert( mine ) ) );
            }
        }
    // The bodies (a winner cheers), the cameras, the crowd, the sound.
    for ( RacerS &r : m_racers )
    {
        const HeatS &h = m_bracket.heats( std::min( m_bracket.round(), Bracket::Rounds - 1 ) )[r.m_heat];
        const bool   won = m_phase == PhaseE::RESULT && h.m_winner == r.m_duelist;
        // The feelings after the duel (Cheer.h): the winner's joy; the other applauds him (a clap, then a wave), or,
        // out of the course, his disappointment.
        if ( m_phase == PhaseE::RESULT && m_phaseTime > 0.6f && r.m_skier.state() != SkierE::START )
        {
            if ( !r.m_skier.cheerUp().on() )
                r.m_skier.cheerUp().start( won ? CheerResultE::WIN
                                           : r.m_skier.state() == SkierE::OUT ? CheerResultE::POOR
                                                                             : CheerResultE::GOOD,
                                           won ? static_cast<unsigned>( r.m_duelist ) * 5u + 1u : 28u, true );
            // (Once the hands are shaken, the arms hang with the poles: no wave across the rival's face.)
            const bool shaken = r.m_skier.embrace().on() && m_phaseTime > shakeAt + 0.55f;
            r.m_skier.cheerAt( shaken ? -1.0f : m_phaseTime - 0.6f );
        }
        else
        {
            r.m_skier.cheerUp().stop();
            r.m_skier.cheerAt( -1.0f );
        }
        r.m_skier.pose( c.m_figure, m_slope,
                        won && m_phaseTime > 0.6f ? smooth01( ( m_phaseTime - 0.6f ) / 0.5f ) : 0.0f );
    }
    recordPair();
    const float wide = GetScreenWidth() / static_cast<float>( std::max( GetScreenHeight(), 1 ) );
    const float aspect = m_viewCount > 1 ? 0.5f * wide : wide;
    for ( int v = 0; v < std::max( m_viewCount, 1 ); ++v ) updateCamera( m_views[v], aspect, dt );
    m_snowfall.update( m_views[0].m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    float speed = 0.0f, nearest = 0.0f;
    for ( const RacerS &r : m_racers )
    {
        speed = std::max( speed, r.m_skier.speed() );
        nearest = std::max( nearest, smooth01( ( r.m_skier.pos().x - ( m_slope.finish() - 160.0f ) ) / 150.0f ) );
    }
    const float want = m_phase == PhaseE::RESULT ? ( m_phaseTime < 3.0f ? 1.0f : 0.5f )
                       : m_phase == PhaseE::RACE ? 0.25f + 0.5f * nearest
                                                 : 0.15f;
    m_cheer = approach( m_cheer, want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_slope.updateFans( c.m_figure, m_cheer, m_views[0].m_cam.position, dt );
    // The people at the edge: the starter between the gates through the lights, the coaches with the heat. (Between two
    // heats the view follows no racer for a moment: the camera's point stands in for him then.)
    const int     followed = m_viewCount > 0 ? m_views[0].m_racer : -1;
    const Vector3 nearPos = followed >= 0 && followed < static_cast<int>( m_racers.size() ) ? m_racers[static_cast<size_t>( followed )].m_skier.pos()
                                                                                       : m_views[0].m_cam.target;
    m_slope.updatePeople( c.m_figure, nearPos,
                          m_phase == PhaseE::RESULT ? 1.0f : m_phase == PhaseE::RACE ? 0.3f + 0.6f * nearest : 0.1f,
                          m_phase == PhaseE::START  ? std::min( m_phaseTime / 3.0f, 0.99f )
                          : m_phase == PhaseE::RACE ? 1.0f + m_phaseTime
                                                    : -1.0f,
                          m_phase != PhaseE::START && m_phase != PhaseE::RACE, m_views[0].m_cam.position, dt );
    const float fast = clampf( speed / 16.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + 0.4f * fast * fast, 0.25f + 0.5f * fast );
    c.m_audio.setSkis( m_phase == PhaseE::RACE ? fast * 0.4f : 0.0f, 0.15f );
    c.m_audio.setCrowd( 0.25f + 0.45f * m_spec.m_crowd, m_cheer );
}

void Parallel::updateCamera( ViewS &v, float aspect, float dt )
{
    Vector3 wantPos{}, wantTarget{};
    float   fov = 58.0f, rate = 8.0f;
    bool    cut = v.m_cut;
    if ( v.m_racer < 0 || m_phase == PhaseE::BRACKET || m_phase == PhaseE::FINAL )
    {
        // Between the heats: the finish arena from its end, up both courses.
        const float f = m_slope.finish(), mid = m_slope.courseZ( f );
        wantPos = { f + 70.0f, m_slope.height( f + 70.0f, mid ) + 9.0f, mid + 6.0f * std::sin( m_clock * 0.12f ) };
        wantTarget = { f - 80.0f, m_slope.courseY( f - 80.0f ) + 6.0f, mid };
        fov = 52.0f;
        rate = 1.5f;
    }
    else
    {
        const SlalomSkier &me = m_racers[v.m_racer].m_skier;
        const Vector3      p = me.pos();
        if ( m_phase == PhaseE::START ) v.m_outCam = false;
        const Vector3      q = v.m_rival >= 0 ? m_racers[v.m_rival].m_skier.pos() : p;
        const bool         narrow = aspect < 1.0f;
        const float        back = narrow ? 15.0f : 11.0f, up = narrow ? 7.0f : 5.0f;
        if ( m_phase == PhaseE::START || ( m_phase == PhaseE::RACE && p.x < back + 3.0f ) )
        {
            // In the gates and out of them: from down the slope, a little above, both racers and the start house
            // (until the camera behind them is clear of the start house's roof).
            const float zm = 0.5f * ( p.z + q.z ), cx = narrow ? 22.0f : 15.0f;
            wantPos = { cx, m_slope.height( cx, zm ) + 2.0f, lerpf( zm, p.z, 0.15f ) };
            wantTarget = { std::max( 0.0f, p.x - 1.0f ), m_slope.courseY( std::max( 0.0f, p.x - 1.0f ) ) + 0.8f, zm };
            fov = narrow ? 58.0f : 50.0f;
            cut = m_phase == PhaseE::START;
        }
        else if ( m_phase == PhaseE::RESULT || p.x > m_slope.finish() + 1.0f )
        {
            // Down the run-out, looking back at both of them: cut there as the racer crosses the line (the chase camera would
            // drift through the finish arch's legs), and never nearer than a few metres beyond the arch.
            const Vector3 m = ( p + q ) * 0.5f;
            const float   side = p.z > m.z ? 1.0f : -1.0f, cx = std::max( m.x + 20.0f, m_slope.finish() + 24.0f );
            wantPos = { cx, m_slope.height( cx, m.z ) + 9.0f, m.z + side * 9.0f };
            wantTarget = m + Vector3{ 0.0f, 0.9f, 0.0f };
            fov = narrow ? 60.0f : 46.0f;
            if ( m_meet > 0.0f )
            {
                // In closer as the two glide together for the handshake.
                const float   k = smooth01( m_meet );
                const Vector3 near = { m.x + 7.5f, m_slope.height( m.x + 7.5f, m.z ) + 2.3f, m.z + side * 2.6f };
                wantPos = Vector3Lerp( wantPos, near, k );
                wantTarget = Vector3Lerp( wantTarget, m + Vector3{ 0.0f, 1.15f, 0.0f }, k );
                fov = lerpf( fov, narrow ? 50.0f : 38.0f, k );
            }
            rate = 2.0f;
            if ( !v.m_outCam ) cut = true;
            v.m_outCam = true;
        }
        else
        {
            // Behind and above the two courses: the rival beside the player in the picture all the way while they
            // are close (a split screen's narrow half from further back, nearer the middle); far apart, the player.
            const bool  close = std::fabs( q.x - p.x ) < 22.0f;
            const float mid = m_slope.courseZ( p.x );
            const float cz = close ? lerpf( mid, p.z, narrow ? 0.15f : 0.35f ) : lerpf( mid, p.z, 0.8f );
            const float ahead = 9.0f, tz = close ? lerpf( mid, p.z, narrow ? 0.1f : 0.3f ) : p.z;
            wantPos = { p.x - back, m_slope.height( p.x - back, cz ) + up, cz };
            wantTarget = { p.x + ahead, m_slope.height( p.x + ahead, tz ) + 0.4f, tz };
            fov = narrow ? 66.0f : 58.0f;
            rate = 9.0f;
            if ( p.x < back + 4.0f ) cut = true;   // the cut from the start's camera
        }
    }
    if ( cut )
    {
        v.m_camPos = wantPos;
        v.m_camTarget = wantTarget;
        v.m_cut = false;
    }
    v.m_camPos = approach3( v.m_camPos, wantPos, rate, dt );
    v.m_camTarget = approach3( v.m_camTarget, wantTarget, rate * 1.4f, dt );
    v.m_camPos.y = std::max( v.m_camPos.y, m_slope.height( v.m_camPos.x, v.m_camPos.z ) + 0.6f );
    v.m_cam.position = v.m_camPos;
    v.m_cam.target = v.m_camTarget;
    v.m_cam.up = { 0.0f, 1.0f, 0.0f };
    v.m_cam.fovy = fov;
    v.m_cam.projection = CAMERA_PERSPECTIVE;
}

void Parallel::draw( SportContextS &c )
{
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    if ( m_replayT >= 0.0f )
    {
        drawReplay( c );
        return;
    }
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const bool  split = m_viewCount > 1 && m_phase != PhaseE::BRACKET && m_phase != PhaseE::FINAL;
    if ( split )
    {
        drawView( c, m_views[0], { 0.0f, 0.0f, w * 0.5f - 1.0f, h } );
        drawView( c, m_views[1], { w * 0.5f + 1.0f, 0.0f, w * 0.5f - 1.0f, h } );
        DrawRectangleRec( { w * 0.5f - 2.0f, 0.0f, 4.0f, h }, { 10, 18, 34, 255 } );
        drawViewHud( c, m_views[0], { 0.0f, 0.0f, w * 0.5f, h } );
        drawViewHud( c, m_views[1], { w * 0.5f, 0.0f, w * 0.5f, h } );
    }
    else
    {
        drawView( c, m_views[0], { 0.0f, 0.0f, w, h } );
        drawViewHud( c, m_views[0], { 0.0f, 0.0f, w, h } );
    }

    // The title, and between the heats the bracket.
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, accent = { 255, 196, 40, 255 },
                dim = { 190, 200, 215, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    if ( !split )
    {
        ui.panel( { 24 * s, 24 * s, 470 * s, 84 * s }, glass );
        ui.text( std::string( L( "Parallelslalom \xC2\xB7 ", "Parallel slalom \xC2\xB7 " ) ) + m_spec.m_name, 40 * s,
                 32 * s, 28 * s, ink );
        std::string sub = m_bracket.finished() ? std::string( L( "Endstand", "Final standings" ) )
                                               : Bracket::roundName( m_bracket.round() );
        if ( m_best > 0.0f )
            sub += std::string( L( "  \xC2\xB7  bester Lauf ", "  \xC2\xB7  best heat " ) ) + raceClock( m_best );
        ui.text( sub, 40 * s, 70 * s, 19 * s, accent );
    }
    if ( m_phase == PhaseE::BRACKET || m_phase == PhaseE::FINAL )
    {
        const float     bw = std::min( w - 60 * s, 1150 * s ), bh = std::min( h - 260 * s, 520 * s );
        const Rectangle area = { w * 0.5f - bw * 0.5f, 130 * s, bw, bh };
        m_bracket.draw( ui, area );
        float y = area.y + bh + 14 * s;
        if ( m_phase == PhaseE::BRACKET )
        {
            // Who races whom now, on which course and with what.
            for ( int v = 0; v < m_viewCount; ++v )
            {
                const RacerS   &me = m_racers[m_views[v].m_racer];
                const RacerS   &other = m_racers[m_views[v].m_rival];
                const DuelistS &du = m_bracket.field()[other.m_duelist];
                const int       human = m_bracket.field()[me.m_duelist].m_human;
                std::string     line =
                    ( m_players > 1 ? Race::humanName( human, m_players ) + ": " : std::string() ) +
                    Bracket::heatName( m_bracket.round(), me.m_heat ) + L( " gegen ", " against " ) + du.m_name +
                    ( du.m_nation.empty() ? std::string() : " (" + du.m_nation + ")" ) +
                    ( me.m_skier.lane() == 0 ? L( "  \xC2\xB7  roter Kurs", "  \xC2\xB7  red course" )
                                             : L( "  \xC2\xB7  blauer Kurs", "  \xC2\xB7  blue course" ) );
                if ( m_players > 1 ) line += "  \xC2\xB7  " + controlsName( human );
                ui.text( line, w * 0.5f, y, 24 * s, accent, AlignE::CENTER );
                y += 32 * s;
            }
            ui.text( act + L( ": in die Startbox", ": into the start gate" ) + "    " +
                         backName( c.m_gamepad, c.m_settings ) + L( ": Men\xC3\xBC", ": menu" ),
                     w * 0.5f, y + 6 * s, 24 * s, ink, AlignE::CENTER );
        }
        else
        {
            const PodiumS            p = m_bracket.podium();
            static const char *const medalDe[3] = { "Gold", "Silber", "Bronze" };
            static const char *const medalEn[3] = { "Gold", "Silver", "Bronze" };
            std::string              line;
            for ( int k = 0; k < p.m_count; ++k )
                line += ( k ? "    " : "" ) + std::string( L( medalDe[k], medalEn[k] ) ) + ": " + p.m_name[k];
            ui.text( line, w * 0.5f, y, 24 * s, ink, AlignE::CENTER );
            std::string mine;
            for ( int hmn = 0; hmn < m_players; ++hmn )
                mine += ( hmn ? "    " : "" ) +
                        ( m_players > 1 ? Race::humanName( hmn, m_players ) + ": " : std::string() ) +
                        L( "Platz ", "place " ) + std::to_string( m_bracket.rank( hmn ) );
            ui.text( mine, w * 0.5f, y + 34 * s, 26 * s, accent, AlignE::CENTER );
            drawBoardFoot( ui, m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                             : act + L( ": neues Turnier", ": new event" ) + "    " +
                                   backName( c.m_gamepad, c.m_settings ) + L( ": Men\xC3\xBC", ": menu" ),
                     w * 0.5f, y + 74 * s, 23 * s );
        }
    }
}

void Parallel::drawView( SportContextS &c, const ViewS &v, Rectangle area )
{
    Renderer     &r = c.m_renderer;
    const bool    split = area.width < GetScreenWidth() * 0.75f;
    const bool    first = area.x < 1.0f;
    const bool    racing = v.m_racer >= 0 && m_phase != PhaseE::BRACKET && m_phase != PhaseE::FINAL;
    const Vector3 sun = Vector3Normalize( m_light.m_sunDir );
    r.setSnowExposure( 0.82f );
    // Within the Deck's budget: in a split screen the fans move only on high graphics.
    const bool fans = !split || c.m_settings.m_graphics >= 2;
    Vector3    at = m_views[0].m_camTarget;
    float      x0 = m_slope.finish() - 160.0f, x1 = m_slope.end();
    if ( racing )
    {
        const Vector3 p = m_racers[v.m_racer].m_skier.pos();
        at = p;
        x0 = p.x - 20.0f;
        x1 = p.x + 110.0f;
    }
    auto scene = [&]( bool shadow )
    {
        m_slope.drawScenery( r, c.m_figure, fans );
        m_slope.drawPoles( r, x0, x1 );
        if ( racing )
            for ( int k : { v.m_racer, v.m_rival } )
                if ( k >= 0 ) m_racers[k].m_skier.draw( r, c.m_figure, m_racers[k].m_skier.world() );
        if ( shadow ) return;
        m_marks.draw( v.m_cam, m_light, c.m_settings.m_graphics );
        if ( racing && ( m_racers[v.m_racer].m_human >= 0 || m_demo ) )
            drawPulse( m_slope, m_racers[v.m_racer].m_skier, v.m_feed.flash() );
        if ( first ) m_snowfall.draw( v.m_cam );
    };
    m_slope.setPanorama( r );
    // One shadow map for both halves (made for the first), kept for the second.
    if ( first )
        r.shadowPass( at + Vector3{ 4.0f, 0.0f, 0.0f }, racing ? 30.0f : 60.0f, m_light, [&]() { scene( true ); } );
    if ( split ) r.setView( area, first );
    r.begin( v.m_cam, m_light, m_clock );
    m_slope.setLamps( r );
    r.setSnowWear( 0.40f + 0.14f * static_cast<float>( m_bracket.round() ) );   // each round's heats cut it deeper
    if ( racing )
    {
        const Matrix rm = m_racers[v.m_racer].m_skier.world();
        r.setShadow( at + Vector3{ 0.0f, 0.6f, 0.0f }, { rm.m8, rm.m9, rm.m10 }, { 1.0f, 0.45f }, 0.5f );
    }
    if ( m_phase == PhaseE::RACE && racing && c.m_settings.m_graphics >= 1 )
        r.setSnowStreaks( 0.5f * snowStreaks( m_racers[v.m_racer].m_skier.speed(), 5.0f, 14.0f ) );
    scene( false );
    if ( m_phase == PhaseE::RACE && racing && !split )
        r.setMotionBlur( ( m_racers[v.m_racer].m_skier.speed() - 11.0f ) / 12.0f );
    r.end();
}

void Parallel::drawViewHud( SportContextS &c, const ViewS &v, Rectangle area )
{
    if ( v.m_racer < 0 || m_phase == PhaseE::BRACKET || m_phase == PhaseE::FINAL ) return;
    Ui                &ui = c.m_ui;
    const float        s = Ui::scale();
    const float        cx = area.x + area.width * 0.5f, k = area.width < GetScreenWidth() * 0.75f ? 0.85f : 1.0f;
    const Color        glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color        red = { 225, 60, 60, 255 }, blue = { 80, 130, 240, 255 }, accent = { 255, 196, 40, 255 };
    const RacerS      &me = m_racers[v.m_racer];
    const RacerS      &other = m_racers[v.m_rival];
    const SlalomSkier &a = me.m_skier, &b = other.m_skier;
    const DuelistS    &du = m_bracket.field()[me.m_duelist], &dv = m_bracket.field()[other.m_duelist];
    const int          human = du.m_human;
    const bool         split = k < 1.0f;
    const bool         gamepad = m_players > 1 ? ( human == 0 ? padCount() >= 2 : padCount() >= 1 ) : c.m_gamepad;

    // The duel at the top: both names on their courses' colours, the times, the gap now.
    const float bw = std::min( area.width - 40 * s, 560 * s * k ), bx = cx - bw * 0.5f, by = ( split ? 20 : 120 ) * s;
    ui.panel( { bx, by, bw, 92 * s * k }, glass );
    for ( int side = 0; side < 2; ++side )
    {
        const SlalomSkier &q = side == 0 ? a : b;
        const DuelistS    &d = side == 0 ? du : dv;
        const float        ly = by + ( 8 + side * 40 ) * s * k;
        DrawRectangleRec( { bx + 10 * s, ly + 4 * s, 8 * s, 26 * s * k }, q.lane() == 0 ? red : blue );
        ui.text( d.m_name, bx + 28 * s, ly, 24 * s * k, d.m_human >= 0 ? accent : ink );
        const std::string t = q.state() == SkierE::OUT     ? std::string( L( "aus", "DNF" ) )
                              : q.state() == SkierE::START ? std::string( "\xE2\x80\x93" )
                                                           : raceClock( q.time() );
        ui.text( t, bx + bw - 12 * s, ly, 26 * s * k, q.state() == SkierE::FINISHED ? accent : ink, AlignE::RIGHT );
    }
    if ( m_phase == PhaseE::RACE && a.state() == SkierE::RACE && b.state() == SkierE::RACE && a.time() > 1.0f )
    {
        // Ahead or behind: the distance between them in time at their speed.
        const float gap = ( b.pos().x - a.pos().x ) / std::max( 0.5f * ( a.vel().x + b.vel().x ), 3.0f );
        ui.text( ( gap > 0.0f ? std::string( "+" ) : std::string( "-" ) ) + raceClock( std::fabs( gap ) ), cx,
                 by + 96 * s * k, 30 * s * k, gap > 0.0f ? badColor() : goodColor(), AlignE::CENTER );
    }
    if ( m_phase == PhaseE::START )
    {
        // The lights: three red, then the gates open.
        for ( int i = 0; i < 3; ++i )
        {
            const bool on = m_phaseTime >= 0.6f * ( i + 1 );
            DrawCircleV( { cx + ( i - 1.0f ) * 46 * s * k, area.height * 0.36f }, 16 * s * k,
                         on ? Color{ 230, 40, 40, 255 } : Color{ 60, 20, 20, 200 } );
        }
        const std::string key = gamepad ? actionName( true, c.m_settings )
                                : human == 1 && padCount() == 0 && m_players > 1
                                    ? std::string( L( "Strg rechts", "right Ctrl" ) )
                                    : keyName( c.m_settings.m_keys[KA_ACTION] );
        ui.text( ( m_players > 1 ? Race::humanName( human, m_players ) + ": " : std::string() ) + key +
                     L( " beim Gr\xC3\xBCn: abstossen", " on green: push off" ),
                 cx, area.height * 0.36f + 34 * s * k, 24 * s * k, ink, AlignE::CENTER );
    }
    if ( m_phase == PhaseE::RACE && a.state() == SkierE::START )
        for ( int i = 0; i < 3; ++i )
            DrawCircleV( { cx + ( i - 1.0f ) * 46 * s * k, area.height * 0.36f }, 16 * s * k, { 60, 220, 90, 255 } );
    if ( m_phase == PhaseE::RACE && a.state() == SkierE::RACE )
    {
        if ( ( human >= 0 && !m_demo ) || ( m_demo && &me == &m_racers[m_views[0].m_racer] ) ) drawRhythm( ui, m_slope, a, v.m_feed, cx, area.height - 124 * s * k, k, gamepad );
        ui.text( number( a.speed() * 3.6f, 0 ) + " km/h", cx, area.height - 34 * s * k, 22 * s * k, ink, AlignE::CENTER );
    }
    if ( v.m_outShown >= 0.0f && v.m_outShown < 2.5f )
        ui.text( a.out() == OutE::STRADDLE ? L( "Eingef\xC3\xA4"
                                                "delt!",
                                                "Straddled!" )
                                           : L( "Tor ausgelassen!", "Missed a gate!" ),
                 cx, area.height * 0.32f, 46 * s * k, badColor(), AlignE::CENTER );
    if ( m_phase == PhaseE::RESULT )
    {
        const HeatS &h = m_bracket.heats( std::min( m_bracket.round(), Bracket::Rounds - 1 ) )[me.m_heat];
        const bool   won = h.m_winner == me.m_duelist;
        const float  ta = h.m_time[me.m_side], tb = h.m_time[other.m_side];
        std::string  line = won ? std::string( L( "Gewonnen!", "Won!" ) )
                               : m_bracket.round() >= 3 ? std::string( L( "Verloren", "Lost" ) )
                                                        : std::string( L( "Ausgeschieden", "Out" ) );
        if ( ta > 0.0f && tb > 0.0f ) line += "   " + number( ta - tb, 2, true );
        ui.panel( { cx - std::min( 300 * s * k, area.width * 0.48f ), area.height * 0.30f - 10 * s,
                    std::min( 600 * s * k, area.width * 0.96f ), 120 * s * k },
                  glass );
        ui.text( ( m_players > 1 ? Race::humanName( human, m_players ) + ": " : std::string() ) + line, cx,
                 area.height * 0.30f, 44 * s * k, won ? accent : ink, AlignE::CENTER );
        const int   round = m_bracket.round();
        std::string sub;
        if ( round == 3 )
            sub = me.m_heat == 1 ? ( won ? L( "Turniersieg!", "The event won!" ) : L( "Platz 2", "Second place" ) )
                                 : ( won ? L( "Platz 3", "Third place" ) : L( "Platz 4", "Fourth place" ) );
        else if ( won )
            sub = std::string( L( "weiter ins ", "on to the " ) ) + Bracket::roundName( round + 1 );
        else if ( round == 2 )
            sub = L( "ins kleine Finale um Bronze", "into the small final for bronze" );
        if ( m_newBest && a.state() == SkierE::FINISHED && human >= 0 )
            sub += std::string( sub.empty() ? "" : "  \xC2\xB7  " ) + L( "neuer Bestlauf", "best heat ever" );
        ui.text( sub, cx, area.height * 0.30f + 56 * s * k, 24 * s * k, dim, AlignE::CENTER );
        if ( m_phaseTime > 1.2f && area.x < 1.0f )
            ui.text( actionName( c.m_gamepad, c.m_settings ) + L( ": weiter", ": next" ), GetScreenWidth() * 0.5f,
                     area.height - 60 * s, 26 * s, ink, AlignE::CENTER );
    }
}

std::string Parallel::guide( const SportContextS &c ) const
{
    if ( m_phase == PhaseE::START )
        return actionName( c.m_gamepad, c.m_settings ) +
               L( " erst beim gr\xC3\xBCnen Licht \xE2\x80\x93 dann jede Kurve antippen, wenn sich der Ring am Tor schlie\xC3\x9F"
                  "t",
                  " on the green light only \xE2\x80\x93 then tap each turn as the ring at the gate closes" );
    if ( m_phase == PhaseE::RACE && m_viewCount > 0 && m_views[0].m_racer >= 0 && m_views[0].m_racer < static_cast<int>( m_racers.size() ) &&
         m_racers[static_cast<size_t>( m_views[0].m_racer )].m_skier.time() < 8.0f )
    {
        const SlalomSkier        &me = m_racers[m_views[0].m_racer].m_skier;
        const std::vector<TurnS> &turns = m_slope.turns( me.lane() );
        if ( me.pendingTurn() < static_cast<int>( turns.size() ) )
            return tapHint( c.m_gamepad, turns[me.pendingTurn()].m_dir, GradeE::NONE );
    }
    return "";
}

}   // namespace coldgold
