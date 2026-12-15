/**
 * @file Slalom.cpp
 * @brief The slalom: menu entries, the race of two runs, camera, sound, HUD, the checks.
 * @author Rene Weller
 */
#include "Slalom.h"

#include "Broadcast.h"
#include "Commentary.h"

#include "Lang.h"
#include "MeshBuilder.h"
#include "Parallel.h"
#include "Physics.h"
#include "Rumble.h"
#include "Steam.h"

#include <algorithm>
#include <cstdio>

namespace coldgold
{

namespace
{

/** @return how many places slalom has */
int slalomInfoPlaces()
{
    return static_cast<int>( slalomSlopes().size() );
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string slalomInfoPlaceName( int place )
{
    return slalomSlopes()[std::clamp( place, 0, slalomInfoPlaces() - 1 )].m_name;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> slalomInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Slalom>( c, place );
}

/**
 * @param[in] s      the settings (the best times)
 * @param[in] place  the slope
 * @return the menu's line on it
 */
std::string slalomInfoLine( const SettingsS &s, int place )
{
    const SlopeSpecS &sp = slalomSlopes()[std::clamp( place, 0, slalomInfoPlaces() - 1 )];
    std::string       info = std::string( sp.note() ) + L( " \xC2\xB7 zwei L\xC3\xA4ufe", " \xC2\xB7 two runs" );
    const float       best = s.best( "slalom", sp.key() ).m_time;
    if ( best > 0.0f ) info += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    return info;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string slalomHelp( bool gamepad, const SettingsS &s )
{
    if ( gamepad )
        return L( "Stick: die Linie   \xC2\xB7   ", "Stick: the line   \xC2\xB7   " ) + triggerName( false ) + "/" +
               triggerName( true ) +
               L( ": die Kante jeder Links-/Rechtskurve, im Takt der Tore \xE2\x80\x93 tief gedr\xC3\xBC"
                  "ckt eng, zu tief rutscht",
                  ": each left/right turn's edge, in the gates' rhythm \xE2\x80\x93 deep is tight, too deep slides" );
    return L( "Pfeil halten: in die Kurve   \xC2\xB7   ", "Arrow held: into the turn   \xC2\xB7   " ) +
           keyName( s.m_keys[KA_ACTION] ) +
           L( " halten: die Kante greift   \xC2\xB7   Pfeil runter: bremsen",
              " held: the edge bites   \xC2\xB7   arrow down: check the speed" );
}

}   // namespace

void coarsePlayers( SlalomSlope &slope, int lane, int seeds, CoarseS &out )
{
    const SlalomRunS ref = simulateRun( slope, lane, nullptr, &slope.turns( lane ) );
    for ( int d = 0; d < 3; ++d )
        for ( int k = 0; k < seeds; ++k )
        {
            HumanS h;
            h.m_seed = 101u + static_cast<unsigned>( k * 7 + d );
            h.m_difficulty = d;
            const SlalomRunS r = simulateRun( slope, lane, nullptr, nullptr, PilotE::HUMAN, &h );
            ++out.m_runs[d];
            out.m_taps[d] += r.m_taps;
            out.m_onBeat[d] += r.m_onBeat;
            if ( r.m_finished )
            {
                ++out.m_finished[d];
                const float q = r.m_time / std::max( ref.m_time, 1.0f );
                out.m_ratio[d] += q;
                out.m_worst[d] = std::max( out.m_worst[d], q );
            }
            else
                ++out.m_missed[d];
        }
    // A player who does nothing at all.
    for ( int d = 0; d < 3; ++d )
    {
        const SlalomRunS r = simulateRun( slope, lane, nullptr, nullptr, PilotE::IDLE, nullptr );
        ++out.m_idle;
        if ( r.m_finished )
        {
            ++out.m_idleDown;
            out.m_idleBest = std::min( out.m_idleBest, r.m_time / std::max( ref.m_time, 1.0f ) );
        }
    }
}

void judgeCoarse( VerdictS &v, const std::string &what, const CoarseS &c )
{
    static const char *names[3] = { "beginner", "normal", "pro" };
    for ( int d = 0; d < 3; ++d )
    {
        const float mean = c.m_finished[d] > 0 ? c.m_ratio[d] / static_cast<float>( c.m_finished[d] ) : 0.0f;
        std::printf( "%-10s coarse player, %-8s: %2d of %2d down, mean %4.0f%% of the computer's time (slowest %3.0f%%), "
                     "%2d%% of the taps good\n",
                     what.c_str(), names[d], c.m_finished[d], c.m_runs[d], mean * 100.0f, c.m_worst[d] * 100.0f,
                     c.m_taps[d] > 0 ? 100 * c.m_onBeat[d] / c.m_taps[d] : 0 );
        // Beginner and normal: nobody misses a gate; pro: some do. Times: a coarse player is slower than the computer,
        // but not by much.
        if ( d < 2 )
            v.fail( c.m_finished[d] < c.m_runs[d],
                    what + ": a coarse player misses gates on " + names[d], static_cast<float>( c.m_missed[d] ) );
        else
            v.fail( c.m_finished[d] * 10 < c.m_runs[d] * 6, what + ": a coarse player misses gates too often on pro",
                    static_cast<float>( c.m_missed[d] ) );
        v.fail( c.m_finished[d] > 0 && mean > ( d == 0 ? 1.20f : 1.15f ),
                what + ": a coarse player is too slow on " + names[d], mean );
        v.fail( c.m_finished[d] > 0 && mean < 0.97f, what + ": a coarse player beats the computer on " + names[d], mean );
    }
    std::printf( "%-10s a player who does nothing: %d of %d down\n", what.c_str(), c.m_idleDown, c.m_idle );
    v.fail( c.m_idleDown > 0, what + ": a player who does nothing gets down", static_cast<float>( c.m_idleDown ) );
}

namespace
{

/**
 * @brief The checks: every slope's drop, gates and the computer's runs in the World Cup's ranges, the field's times
 *        on every difficulty, both runs added up, the second run's order; the parallel slalom's heats and bracket.
 * @param[in,out] v  the verdict
 */
void checkSlalom( VerdictS &v )
{
    std::printf( "\n=== Slalom ===\n" );
    CoarseS coarse;
    for ( const SlopeSpecS &spec : slalomSlopes() )
    {
        float ref[2] = {}, splits[2][2] = {};
        for ( int run = 0; run < 2; ++run )
        {
            SlalomSlope slope;
            slope.build( spec, false, run, false );
            int figures[4] = {};
            for ( const SlalomGateS &g : slope.gates( 0 ) ) ++figures[static_cast<int>( g.m_figure )];
            const SlalomRunS  r = simulateRun( slope, 0, nullptr, &slope.turns( 0 ) );
            const std::string name = std::string( spec.m_name ) + " " + std::to_string( run + 1 );
            std::printf(
                "%-16s drop %5.1f m  length %4.0f m  gates %2d (open %d delay %d hairpin %d flush %d)  %5.2f s  mean %4.1f top %4.1f m/s  "
                "clear %.2f m  hits %d%s\n",
                name.c_str(), slope.drop(), slope.finish(), r.m_gates, figures[0], figures[1], figures[2], figures[3],
                r.m_time, r.m_meanSpeed, r.m_topSpeed, r.m_clear, r.m_hits,
                r.m_finished                ? ""
                : r.m_out == OutE::STRADDLE ? "  STRADDLED"
                                            : "  MISSED" );
            v.fail( slope.drop() < 160.0f || slope.drop() > 220.0f, name + ": the drop is out of range (m)",
                    slope.drop() );
            v.fail( r.m_gates < 55 || r.m_gates > 70, name + ": gates out of range", static_cast<float>( r.m_gates ) );
            v.fail( figures[2] < 2 || figures[3] < 3 || figures[1] < 1,
                    name + ": a figure is missing (hairpin, flush, delay)", static_cast<float>( figures[2] ) );
            v.fail( !r.m_finished, name + ": the computer is out at gate", static_cast<float>( r.m_passed ) );
            v.fail( r.m_clear < 0.15f, name + ": the computer passes a pole too closely (m)", r.m_clear );
            coarsePlayers( slope, 0, 8, coarse );
            ref[run] = r.m_time;
            splits[run][0] = r.m_splits[0];
            splits[run][1] = r.m_splits[1];
        }
        // The field's best on every difficulty in a World Cup slalom's range; both runs add up; the second run goes
        // in the reverse order of the first one's best thirty.
        for ( int d = 0; d < 3; ++d )
        {
            SlalomField f;
            f.start( ref, splits, d, 1, false, 17u + d );
            const float none[2] = {};
            f.humanFinished( ref[0] * 1.1f, none );
            float best0 = 0.0f;
            for ( const EntrantS &e : f.field() )
                if ( e.m_runs[0] > 0.0f && ( best0 == 0.0f || e.m_runs[0] < best0 ) ) best0 = e.m_runs[0];
            std::vector<int> firstOrder;
            for ( int i = 0; i < static_cast<int>( f.field().size() ); ++i )
                if ( f.field()[i].m_runs[0] > 0.0f ) firstOrder.push_back( i );
            std::sort( firstOrder.begin(), firstOrder.end(),
                       [&]( int a, int b ) { return f.field()[a].m_runs[0] < f.field()[b].m_runs[0]; } );
            f.nextRun();
            const std::vector<int> second = f.order();
            bool                   reversed = static_cast<int>( second.size() ) ==
                            std::min<int>( SlalomField::Second, static_cast<int>( firstOrder.size() ) );
            for ( size_t k = 0; reversed && k < second.size(); ++k )
                reversed = second[k] == firstOrder[second.size() - 1 - k];
            while ( f.humanUp() >= 0 ) f.humanFinished( ref[1] * 1.1f, none );
            f.nextRun();
            float best1 = 0.0f;
            bool  adds = true;
            for ( int i = 0; i < static_cast<int>( f.field().size() ); ++i )
            {
                const EntrantS &e = f.field()[i];
                if ( e.m_runs[1] > 0.0f && ( best1 == 0.0f || e.m_runs[1] < best1 ) ) best1 = e.m_runs[1];
                if ( e.m_runs[0] > 0.0f && e.m_runs[1] > 0.0f )
                    adds = adds && std::fabs( f.total( i ) - e.m_runs[0] - e.m_runs[1] ) < 1e-3f;
            }
            const std::vector<int> st = f.standings();
            bool                   ordered = true;
            for ( size_t k = 1; k < st.size(); ++k )
            {
                const EntrantS &a = f.field()[st[k - 1]], &b = f.field()[st[k]];
                if ( a.m_runs[1] > 0.0f && b.m_runs[1] > 0.0f )
                    ordered = ordered && f.total( st[k - 1] ) <= f.total( st[k] );
            }
            std::printf(
                "%-16s %s  field %d  best run 1 %5.2f s  run 2 %5.2f s  second run reversed %s  totals add %s  podium %d\n",
                spec.m_name,
                d == 0   ? "easy  "
                : d == 1 ? "medium"
                         : "hard  ",
                static_cast<int>( f.field().size() ), best0, best1, reversed ? "yes" : "NO",
                adds && ordered ? "yes" : "NO", f.podium().m_count );
            v.fail( best0 < 45.0f || best0 > 60.0f,
                    std::string( spec.m_name ) + ": the field's best first run out of range (s)", best0 );
            v.fail( best1 < 45.0f || best1 > 60.0f,
                    std::string( spec.m_name ) + ": the field's best second run out of range (s)", best1 );
            v.fail( !reversed,
                    std::string( spec.m_name ) +
                        ": the second run's start list is not the first's best thirty reversed",
                    static_cast<float>( second.size() ) );
            v.fail( !adds || !ordered, std::string( spec.m_name ) + ": both runs do not add up to the standings",
                    0.0f );
            v.fail( f.field().size() < 30, std::string( spec.m_name ) + ": the field is too small",
                    static_cast<float>( f.field().size() ) );
            v.fail( f.podium().m_count != 3, std::string( spec.m_name ) + ": no podium",
                    static_cast<float>( f.podium().m_count ) );
        }
    }
    judgeCoarse( v, "slalom", coarse );
    checkParallel( v );
}

}   // namespace

const SportInfoS &slalomInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SLALOM;
        i.m_nameDe = "Slalom";
        i.m_nameEn = "Slalom";
        i.m_placeDe = "Hang";
        i.m_placeEn = "Slope";
        i.m_placeCount = slalomInfoPlaces;
        i.m_placeName = slalomInfoPlaceName;
        i.m_make = slalomInfoMake;
        i.m_info = slalomInfoLine;
        i.m_help = slalomHelp;
        i.m_suite = "slalom";
        i.m_check = checkSlalom;
        return i;
    }();
    return info;
}

Slalom::Slalom( SportContextS &c, int place )
{
    const int count = static_cast<int>( slalomSlopes().size() );
    m_spec = slalomSlopes()[std::clamp( place, 0, count - 1 )];
    m_light = lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_light.m_night > 0.5f ) commentary().venue( VenueE::NIGHT );   // the night slalom: the electronic beat
    if ( m_spec.m_light == W_DAY ) m_light.m_sunDir = { 0.35f, 0.62f, 0.70f };
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_design = c.m_settings.m_design;
    m_ghostOn = c.m_settings.m_ghost;
    m_event = c.m_event;
    m_closeup = c.m_launch.m_closeup;
    m_seed = 11u + m_spec.m_seed * 977u + c.m_weatherSeed;
    // The computer's clean runs on both settings: the field's times, the ghost before a player has one, the pulse.
    for ( int run = 0; run < 2; ++run )
    {
        SlalomSlope sim;
        sim.build( m_spec, false, run, false );
        const SlalomRunS r = simulateRun( sim, 0, &m_computer[run], &sim.turns( 0 ) );
        m_reference[run] = r.m_finished ? r.m_time : 55.0f;
        m_refSplits[run][0] = r.m_splits[0];
        m_refSplits[run][1] = r.m_splits[1];
        for ( const TurnS &t : sim.turns( 0 ) ) m_edges[run].push_back( t.m_edgeX );
    }
    m_slope.build( m_spec, false, 0, true );
    // The computer's line as a pale band on the snow, for beginners (as in the downhill).
    for ( int run = 0; run < 2; ++run )
    {
        std::vector<Vector3> path;
        GhostFrameS          g;
        for ( float t = 0.0f; m_computer[run].at( t, g ); t += 0.04f )
            if ( path.empty() || Vector3Distance( path.back(), { g.m_m.m12, 0.0f, g.m_m.m14 } ) > 0.5f )
                path.push_back( { g.m_m.m12, 0.0f, g.m_m.m14 } );
        MeshBuilder band;
        for ( size_t i = 1; i < path.size(); ++i )
        {
            const Vector3 a = path[i - 1], b = path[i];
            const Vector3 side = Vector3Normalize( Vector3CrossProduct( b - a, { 0, 1, 0 } ) ) * 0.22f;
            auto          on = [&]( Vector3 p ) { return Vector3{ p.x, m_slope.height( p.x, p.z ) + 0.03f, p.z }; };
            band.quad( on( a - side ), on( a + side ), on( b + side ), on( b - side ), { 150, 200, 200, 255 } );
        }
        m_line[run] = band.build();
    }
    loadSlalomGear();
    newRace();
}

Slalom::~Slalom()
{
    for ( Mesh &m : m_line )
        if ( m.vertexCount ) UnloadMesh( m );
    unloadSlalomGear();
}

std::string Slalom::ghostKey() const
{
    return m_spec.key() + " " + std::to_string( m_slope.run() + 1 );
}

void Slalom::setRun( int run )
{
    m_slope.setRun( run );
    std::vector<TurnS> &turns = m_slope.turns( 0 );
    for ( size_t k = 0; k < turns.size() && k < m_edges[run].size(); ++k ) turns[k].m_edgeX = m_edges[run][k];
    m_ghostMine[run] = m_best[run].load( "slalom", ghostKey() );
    if ( !m_ghostMine[run] ) m_best[run] = m_computer[run];
}

void Slalom::newRace()
{
    m_field.start( m_reference, m_refSplits, m_difficulty, m_players, m_female, m_seed++ );
    setRun( 0 );
    toStart();
}

void Slalom::dress( int human )
{
    // Player one in red, player two in blue (player one in the look chosen in the season).
    OutfitS     o;
    const Color main = human == 0 ? Color{ 210, 30, 40, 255 } : Color{ 30, 90, 210, 255 };
    o.m_suitA = main;
    o.m_suitB = { 245, 245, 245, 255 };
    o.m_suitC = { 40, 40, 46, 255 };
    o.m_helmet = main;
    o.m_skis = { 235, 235, 240, 255 };
    o.m_female = m_female;
    o.m_alpine = true;
    if ( human == 0 && m_design > 0 ) o = designOutfit( m_design, m_female, true );
    m_skier.dress( o );
    m_ghostSkier.dress( o );
}

void Slalom::toStart()
{
    m_human = std::max( 0, m_field.humanUp() );
    m_skier.reset( m_slope, 0 );
    m_skier.setAssist( m_difficulty );
    dress( m_human );
    m_phase = PhaseE::START;
    m_phaseTime = 0.0f;
    m_accum = 0.0f;
    m_rec.clear();
    m_splitShown = -1.0f;
    m_outShown = -1.0f;
    m_beat = m_beatOff = 0.0f;
    m_runTime = 0.0f;
    m_newBest = false;
    m_ghostGapOk = false;
    m_cut = true;
    m_marks.clearSpray();
    // The announcer: the second run, the start number, the nation.
    const int me = m_field.racerOf( m_human );
    if ( m_field.run() > 0 ) commentary().run( 2 );
    if ( me >= 0 ) commentary().startNumber( m_field.field()[me].m_bib, m_field.field()[me].m_nation );
}

void Slalom::runOver( SportContextS &c )
{
    const bool ok = m_skier.state() == SkierE::FINISHED;
    const int  run = m_field.run();
    const int  me = m_field.racerOf( m_human );
    m_runTime = ok ? m_skier.time() : -1.0f;
    const float splits[2] = { m_skier.splits()[0], m_skier.splits()[1] };
    m_field.humanFinished( m_runTime, splits );
    TraceLog( LOG_INFO, "SLALOM: %s run %d %.2f s, %d poles, %d of %d edges on the beat", m_spec.m_name, run + 1,
              m_runTime, m_skier.hits(), m_skier.onBeat(), m_skier.edgesSet() );
    if ( !ok )
    {
        commentary().between( true );
        return;
    }
    // A faster run than the ghost's becomes the ghost (not the demo's).
    if ( !c.m_launch.m_demo && ( !m_ghostMine[run] || m_runTime < m_best[run].time() ) )
    {
        m_rec.finish( m_runTime );
        m_rec.save( "slalom", ghostKey() );
        m_best[run] = m_rec;
        m_ghostMine[run] = true;
    }
    // The records: the best runs on each setting, and both runs together.
    RecordS &rec = c.m_settings.record( "slalom", m_spec.key() );
    if ( rec.m_splits[run] <= 0.0f || m_runTime < rec.m_splits[run] ) rec.m_splits[run] = m_runTime;
    if ( run == 1 && me >= 0 && m_field.field()[me].m_runs[0] > 0.0f )
    {
        const float total = m_field.field()[me].m_runs[0] + m_runTime;
        m_newBest = rec.m_time <= 0.0f || total < rec.m_time;
        if ( m_newBest )
        {
            rec.m_time = total;
            if ( !c.m_launch.m_demo )
            {
                c.m_audio.fanfare( false );
                c.m_settings.logRecord( "slalom:" + m_spec.key(), total );
                steamScore( "slalom:" + m_spec.key(), static_cast<int>( total * 1000.0f ), true );
            }
        }
    }
    // The announcer: the time (both runs together in the second), the place, a best; the commentator's verdict.
    const float shown = run == 1 && me >= 0 && m_field.field()[me].m_runs[0] > 0.0f ? m_field.field()[me].m_runs[0] + m_runTime : m_runTime;
    const float lead = m_field.leader();
    commentary().finish( shown, UnitE::TIME, m_field.place( m_human ), static_cast<int>( m_field.field().size() ),
                         m_newBest ? BestE::TIME : BestE::NONE, lead > 0.0f ? shown - lead : -1.0f );
}

void Slalom::next( SportContextS &c )
{
    m_cut = true;
    if ( m_phase == PhaseE::FINAL )
    {
        if ( m_event )
        {
            m_eventOver = true;   // the winter games go on with the medals
            m_done = true;
        }
        else
            newRace();
        return;
    }
    if ( m_phase == PhaseE::BETWEEN )
    {
        // The second run: a new course setting, the best thirty of the first in reverse order.
        m_field.nextRun();
        setRun( 1 );
        if ( m_field.humanUp() >= 0 )
        {
            toStart();
            return;
        }
        // No player among them: the second run goes by without one.
        m_field.nextRun();
        m_phase = PhaseE::FINAL;
        m_phaseTime = 0.0f;
        c.m_audio.cowbells( 3.0f );
        return;
    }
    if ( !m_field.runOver() )
    {
        toStart();   // the next player
        return;
    }
    if ( m_field.run() == 0 )
        m_phase = PhaseE::BETWEEN;
    else
    {
        m_field.nextRun();
        m_phase = PhaseE::FINAL;
        c.m_audio.cowbells( 3.0f );
    }
    m_phaseTime = 0.0f;
}

void Slalom::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_phaseTime += dt;
    m_skier.tick( dt );
    const bool demo = c.m_launch.m_demo;
    bool       action = in.m_jump.m_action;
    if ( in.m_back ) m_done = true;
    // The player's controls: the taps on the turns' sides (the stick, the arrows, the triggers), the stick held into
    // the turn, the stick back to check the speed.
    SlalomInputS control = slalomControls( in );
    control.m_tap = m_taps.read( control );
    if ( demo )
    {
        action = ( m_phase == PhaseE::START && m_phaseTime > 1.2f ) ||
                 ( m_phase == PhaseE::STOP && m_phaseTime > 4.5f ) ||
                 ( ( m_phase == PhaseE::BETWEEN || m_phase == PhaseE::FINAL ) && m_phaseTime > 6.0f );
    }
    switch ( m_phase )
    {
    case PhaseE::START:
        // Out of the gate: a push over the wand.
        if ( action )
        {
            m_skier.go();
            m_phase = PhaseE::RACE;
            m_phaseTime = 0.0f;
            c.m_audio.beep( true );
            commentary().go( GoE::COURSE );
            rumble( 0.25f, 0.2f, 0.15f );
        }
        break;
    case PhaseE::STOP:
        if ( m_phaseTime > 1.2f && action ) next( c );
        break;
    case PhaseE::BETWEEN:
    case PhaseE::FINAL:
        if ( m_phaseTime > 0.8f && action ) next( c );
        break;
    default: break;
    }

    if ( m_phase == PhaseE::RACE || m_phase == PhaseE::STOP )
    {
        m_accum += dt;
        while ( m_accum >= PhysicsStep )
        {
            // The demo's computer drives at every step, as in its clean run.
            m_skier.step( m_slope, m_phase != PhaseE::RACE ? SlalomInputS{}
                                   : demo                  ? m_skier.autopilot( m_slope )
                                                           : control );
            control.m_tap = 0;   // a tap is for one step
            m_accum -= PhysicsStep;
        }
        SkierEventsS &e = m_skier.events();
        if ( e.m_edge )
        {
            // A soft tick in the pad with every edge set; the pulse flashes green when it came on the beat.
            rumble( 0.0f, 0.22f, 0.05f );
            if ( std::fabs( e.m_edgeTiming ) < 0.1f )
                m_beat = 1.0f;
            else if ( e.m_edgeTiming < 5.0f )
                m_beatOff = 1.0f;
        }
        if ( e.m_hit )
        {
            c.m_audio.clack( 0.3f + 0.35f * e.m_hitStrength );
            rumble( 0.12f, 0.35f, 0.06f );
        }
        if ( e.m_split )
        {
            m_splitShown = 0.0f;
            m_splitIndex = m_skier.splits()[1] > 0.0f ? 1 : 0;
            // The announcer's split against the leader's (in the second run both runs together), as on the screen.
            int         who = -1;
            const int   run = m_field.run(), me = m_field.racerOf( m_human );
            const float first = run == 1 && me >= 0 ? m_field.field()[me].m_runs[0] : 0.0f;
            if ( m_field.leader( &who ) > 0.0f && who >= 0 && m_field.field()[who].m_splits[run][m_splitIndex] > 0.0f )
                commentary().split( first + m_skier.splits()[m_splitIndex] - ( run == 1 ? m_field.field()[who].m_runs[0] : 0.0f ) -
                                    m_field.field()[who].m_splits[run][m_splitIndex] );
        }
        if ( e.m_out )
        {
            m_outShown = 0.0f;
            rumble( 0.6f, 0.5f, 0.35f );
            commentary().react( ReactE::OUT );
        }
        if ( e.m_finish )
        {
            c.m_audio.cowbells( 4.0f );
            rumble( 0.2f, 0.5f, 0.5f );
        }
        if ( ( e.m_out || e.m_finish ) && m_phase == PhaseE::RACE )
        {
            m_phase = PhaseE::STOP;
            m_phaseTime = 0.0f;
            runOver( c );
        }
        e = {};
        if ( m_phase == PhaseE::RACE )
        {
            m_rec.record( m_skier.frameNow() );
            const float at = m_best[std::min( m_field.run(), 1 )].timeAt( m_skier.pos().x );
            m_ghostGapOk = m_ghostOn && at >= 0.0f;
            if ( m_ghostGapOk ) m_ghostGap = m_skier.time() - at;
        }
    }
    if ( m_splitShown >= 0.0f ) m_splitShown += dt;
    if ( m_outShown >= 0.0f ) m_outShown += dt;
    m_beat = std::max( 0.0f, m_beat - dt * 2.5f );
    m_beatOff = std::max( 0.0f, m_beatOff - dt * 2.5f );

    m_slope.updatePoles( dt );
    m_marks.mark( m_skier, 0, m_rng );
    m_marks.update( dt );
    const int   place = m_field.place( m_human );
    const bool  good = m_phase == PhaseE::STOP && m_skier.state() == SkierE::FINISHED && place > 0 && place <= 3;
    const float cheer = good && m_phaseTime > 1.6f ? smooth01( ( m_phaseTime - 1.6f ) / 0.6f ) : 0.0f;
    m_skier.pose( c.m_figure, m_slope, cheer );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.3f, 0.0f, 0.2f }, dt );
    const float speed = m_skier.speed();
    m_snowfall.stream( m_skier.vel(), m_phase == PhaseE::RACE ? clampf( ( speed - 8.0f ) / 10.0f, 0.0f, 0.6f ) : 0.0f );

    // The crowd: the nearer the finish the louder; a roar at the line, more for a good run; at night a whole arena.
    const float near = smooth01( ( m_skier.pos().x - ( m_slope.finish() - 260.0f ) ) / 240.0f );
    const float want = m_phase == PhaseE::STOP ? ( m_phaseTime < 4.0f ? 0.7f + 0.3f * ( good ? 1.0f : 0.0f ) : 0.45f )
                       : m_phase == PhaseE::FINAL ? 0.8f
                       : m_phase == PhaseE::RACE  ? 0.3f * near * m_spec.m_crowd
                                                  : 0.1f;
    m_cheer = approach( m_cheer, want, want > m_cheer ? 3.0f : 0.6f, dt );
    m_slope.updateFans( c.m_figure, m_cheer, m_cam.position, dt );
    const float fast = clampf( speed / 16.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.05f + 0.45f * fast * fast, 0.25f + 0.5f * fast );
    c.m_audio.setSkis( m_phase == PhaseE::RACE || m_phase == PhaseE::STOP
                           ? clampf( speed / 14.0f, 0.0f, 1.0f ) * 0.35f + m_skier.skid() * 0.45f
                           : 0.0f,
                       m_spec.m_light == W_CHANGING ? 0.35f : 0.15f );
    c.m_audio.setCrowd(
        0.08f + ( 0.25f + 0.5f * m_spec.m_crowd ) * std::max( near, m_phase == PhaseE::RACE ? 0.0f : 1.0f ), m_cheer );
    if ( m_phase == PhaseE::RACE ) rumbleHold( 0.0f, m_skier.skid() * 0.35f );
}

void Slalom::updateCamera( float dt )
{
    const Vector3 p = m_skier.pos();
    const float   mid = m_slope.courseZ( p.x );
    Vector3       wantPos{}, wantTarget{};
    float         wantFov = 56.0f, rate = 9.0f;
    bool          cut = false;
    const bool    racing = m_phase == PhaseE::RACE || ( m_phase == PhaseE::STOP && m_phaseTime < 0.9f );
    if ( m_phase == PhaseE::START || ( m_phase == PhaseE::RACE && p.x < 8.5f ) )
    {
        // In the gate and out of it: a television camera a little down the slope looks up at the racer and the
        // start house (until the camera behind him is clear of the start house's roof).
        wantPos = { 14.0f, m_slope.height( 14.0f, mid + 3.5f ) + 1.3f, mid + 3.5f };
        wantTarget = p + Vector3{ -0.6f, 0.9f, 0.0f };
        wantFov = 34.0f;
        cut = m_phase == PhaseE::START;
        rate = 20.0f;
    }
    else if ( racing )
    {
        // Behind and above the racer, down the fall line: the gates ahead in view, the racer swinging across the
        // picture from turn to turn (the camera follows the swings only halfway).
        const float back = 6.6f, ahead = 9.0f;
        const float cz = lerpf( mid, p.z, 0.55f ), tz = lerpf( mid, p.z, 0.4f );
        wantPos = { p.x - back, m_slope.height( p.x - back, cz ) + 2.5f, cz };
        wantTarget = { p.x + ahead, m_slope.height( p.x + ahead, tz ) + 0.5f, tz };
        wantFov = 54.0f + 6.0f * clampf( ( m_skier.speed() - 9.0f ) / 6.0f, 0.0f, 1.0f );
        rate = 10.0f;
        if ( p.x < 10.0f ) cut = true;   // the cut from the start's camera
    }
    else if ( m_phase == PhaseE::STOP )
    {
        // Beside the racer, turning with him as he stops (and cheers).
        wantPos = p + Vector3{ 5.5f, 2.0f, 5.0f };
        wantTarget = p + Vector3{ 0.0f, 0.9f, 0.0f };
        wantFov = 46.0f;
        rate = 2.5f;
    }
    else
    {
        // The finish arena, from the end of the run-out up the slope, drifting slowly.
        const float f = m_slope.finish(), sway = std::sin( m_clock * 0.15f ) * 8.0f;
        wantPos = { f + 75.0f, m_slope.height( f + 75.0f, mid ) + 9.0f, mid + sway };
        wantTarget = { f - 70.0f, m_slope.courseY( f - 70.0f ) + 4.0f, mid };
        wantFov = 52.0f;
        rate = 1.5f;
    }
    if ( m_closeup && m_phase != PhaseE::BETWEEN && m_phase != PhaseE::FINAL )
    {
        // Close to the racer, slowly round him, to look at the motion from every side.
        const float   yaw = std::atan2( m_skier.vel().z, std::max( m_skier.vel().x, 0.1f ) );
        const Vector3 fwd = { std::cos( yaw ), 0.0f, std::sin( yaw ) }, side = { -fwd.z, 0.0f, fwd.x };
        const float   orbit = m_clock * 0.35f;
        wantPos = p + ( side * std::cos( orbit ) - fwd * std::sin( orbit ) ) * 3.6f + Vector3{ 0.0f, 1.0f, 0.0f };
        wantTarget = p + Vector3{ 0.0f, 0.7f, 0.0f };
        wantFov = 42.0f;
        rate = 30.0f;
        cut = false;
    }
    if ( cut || m_cut )
    {
        m_camPos = wantPos;
        m_camTarget = wantTarget;
        m_fov = wantFov;
        m_cut = false;
    }
    m_camPos = approach3( m_camPos, wantPos, rate, dt );
    m_camTarget = approach3( m_camTarget, wantTarget, rate * 1.4f, dt );
    m_camPos.y = std::max( m_camPos.y, m_slope.height( m_camPos.x, m_camPos.z ) + 0.6f );
    m_fov = approach( m_fov, wantFov, 3.0f, dt );
    // The skis chatter on the hard snow: a fine shake, more where they slide.
    const float s =
        racing ? 0.012f * clampf( m_skier.speed() / 14.0f, 0.0f, 1.0f ) * ( 1.0f + 2.0f * m_skier.skid() ) : 0.0f;
    const Vector3 shake = { 0.0f, s * ( std::sin( m_clock * 47.0f ) + 0.6f * std::sin( m_clock * 83.0f + 2.0f ) ),
                            s * std::sin( m_clock * 31.0f + 1.0f ) };
    m_cam.position = m_camPos + shake;
    m_cam.target = m_camTarget + shake * 0.5f;
    m_cam.up = { 0.0f, 1.0f, 0.0f };
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Slalom::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.82f );
    const Matrix  rm = m_skier.world();
    const Vector3 at = m_skier.pos();
    const Vector3 sun = Vector3Normalize( m_light.m_sunDir );
    const bool    arena = m_phase == PhaseE::BETWEEN || m_phase == PhaseE::FINAL;
    // The ghost of the best run on this setting, alongside.
    GhostFrameS g;
    const int   run = std::min( m_field.run(), 1 );
    const bool  ghost = m_ghostOn && m_phase == PhaseE::RACE && m_best[run].at( m_skier.time(), g );
    if ( ghost ) m_ghostSkier.poseRecorded( c.m_figure, g );
    const float x0 = arena ? m_slope.finish() - 160.0f : at.x - 20.0f, x1 = arena ? m_slope.end() : at.x + 120.0f;
    auto        scene = [&]( bool shadow )
    {
        m_slope.drawScenery( r, c.m_figure, true );
        m_slope.drawPoles( r, x0, x1 );
        if ( !arena ) m_skier.draw( r, c.m_figure, rm );
        if ( shadow ) return;
        if ( ghost )
        {
            r.setGhost( true );
            m_ghostSkier.draw( r, c.m_figure, g.m_m );
            r.setGhost( false );
        }
        // The computer's line for beginners: a pale band on the snow, lit and shaded like it.
        if ( m_difficulty == 0 && m_phase == PhaseE::RACE )
            r.draw( m_line[run], SurfaceE::PLAIN, MatrixIdentity(),
                    colorBlind() ? Color{ 200, 220, 255, 255 } : WHITE );
        m_marks.draw( m_cam, sun );
        drawPulse( m_slope, m_skier, m_beat > 0.0f ? m_beat : -m_beatOff );
        m_snowfall.draw( m_cam );
    };
    const Vector3 focus = arena ? Vector3{ m_slope.finish() + 20.0f, m_slope.courseY( m_slope.finish() ),
                                           m_slope.courseZ( m_slope.finish() ) }
                                : at + Vector3{ 5.0f, 0.0f, 0.0f };
    m_slope.setPanorama( r );
    r.shadowPass( focus, arena ? 60.0f : 26.0f, m_light, [&]() { scene( true ); } );
    m_slope.tv().capture( r, m_cam, at, m_light, m_clock, [&]() { scene( true ); } );
    r.begin( m_cam, m_light, m_clock );
    m_slope.setLamps( r );
    r.setShadow( at + Vector3{ 0.0f, 0.6f, 0.0f }, { rm.m8, rm.m9, rm.m10 }, { 1.0f, 0.45f }, 0.5f );
    scene( false );
    if ( m_phase == PhaseE::RACE ) r.setMotionBlur( ( m_skier.speed() - 11.0f ) / 12.0f );
    r.end();
    drawHud( c );
}

void Slalom::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const int         run = std::min( m_field.run(), 1 );
    const int         me = m_field.racerOf( m_human );
    const float       first = me >= 0 && run == 1 ? m_field.field()[me].m_runs[0] : 0.0f;
    const RecordS     rec = c.m_settings.best( "slalom", m_spec.key() );
    const bool        racing = m_phase == PhaseE::START || m_phase == PhaseE::RACE || m_phase == PhaseE::STOP;

    // Top left: the slope, the run, the start number, the best time.
    ui.panel( { 24 * s, 24 * s, 440 * s, 84 * s }, glass );
    ui.text( std::string( m_spec.m_light == W_NIGHT && m_spec.m_crowd > 0.75f
                              ? L( "Nachtslalom \xC2\xB7 ", "Night slalom \xC2\xB7 " )
                              : "Slalom \xC2\xB7 " ) +
                 m_spec.m_name,
             40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_field.finished() ? std::string( L( "Endergebnis", "Final result" ) ) : runName( run );
    if ( racing && me >= 0 )
        sub += std::string( L( "  \xC2\xB7  Startnummer ", "  \xC2\xB7  bib " ) ) +
               std::to_string( m_field.field()[me].m_bib );
    if ( rec.m_time > 0.0f )
        sub += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( rec.m_time );
    if ( m_players > 1 && racing ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 19 * s, accent );

    const bool twoLines = run == 1 && first > 0.0f;
    if ( racing && m_phase != PhaseE::START )
    {
        // Top right: the run's time; in the second run the total below it; the gates.
        const float t = m_skier.time();
        ui.panel( { w - 244 * s, 24 * s, 220 * s, twoLines ? 128 * s : 104 * s }, glass );
        ui.text( raceClock( t ), w - 134 * s, 28 * s, 48 * s, ink, AlignE::CENTER );
        if ( twoLines )
            ui.text( std::string( L( "Gesamt ", "Total " ) ) + raceClock( first + t ), w - 134 * s, 80 * s, 22 * s, dim,
                     AlignE::CENTER );
        const int gates = static_cast<int>( m_slope.gates( 0 ).size() );
        ui.text( std::string( L( "Tor ", "Gate " ) ) + std::to_string( std::min( m_skier.nextGate() + 1, gates ) ) +
                     " / " + std::to_string( gates ),
                 w - 134 * s, ( twoLines ? 104 : 80 ) * s, 18 * s, dim, AlignE::CENTER );
    }
    // An intermediate time against the leader's (in the second run both runs together).
    if ( m_splitShown >= 0.0f && m_splitShown < 3.0f && m_phase == PhaseE::RACE )
    {
        int         who = -1;
        const float lead = m_field.leader( &who );
        const float mine = first + m_skier.splits()[m_splitIndex];
        std::string line = std::string( L( "Zwischenzeit ", "Split " ) ) + raceClock( m_skier.splits()[m_splitIndex] );
        Color       col = ink;
        if ( who >= 0 && lead > 0.0f )
        {
            const EntrantS &l = m_field.field()[who];
            const float     ref = ( run == 1 ? l.m_runs[0] : 0.0f ) + l.m_splits[run][m_splitIndex];
            if ( l.m_splits[run][m_splitIndex] > 0.0f )
            {
                line += "   " + number( mine - ref, 2, true );
                col = mine <= ref ? good : bad;
            }
        }
        ui.panel( { w * 0.5f - 240 * s, 110 * s, 480 * s, 54 * s }, glass );
        ui.text( line, w * 0.5f, 118 * s, 32 * s, col, AlignE::CENTER );
    }
    if ( m_ghostGapOk && m_phase == PhaseE::RACE && m_skier.time() > 2.0f )
    {
        const float y0 = ( twoLines ? 160 : 136 ) * s;
        ui.panel( { w - 244 * s, y0, 220 * s, 40 * s }, glass );
        ui.text( std::string( m_ghostMine[run] ? L( "Bestlauf ", "Best run " ) : L( "Computer ", "Computer " ) ) +
                     number( m_ghostGap, 2, true ),
                 w - 134 * s, y0 + 6 * s, 24 * s, m_ghostGap < 0.005f ? good : bad, AlignE::CENTER );
    }
    if ( m_phase == PhaseE::RACE )
    {
        // The edges at the bottom, the speed between them.
        drawEdgeGauge( ui, m_skier, w * 0.5f, hgt - 132 * s, 1.0f, c.m_gamepad );
        ui.text( number( m_skier.speed() * 3.6f, 0 ) + " km/h", w * 0.5f, hgt - 104 * s, 26 * s, ink, AlignE::CENTER );
    }
    if ( m_outShown >= 0.0f && m_outShown < 2.5f )
    {
        ui.text( m_skier.out() == OutE::STRADDLE ? L( "Eingef\xC3\xA4"
                                                      "delt!",
                                                      "Straddled!" )
                                                 : L( "Tor ausgelassen!", "Missed a gate!" ),
                 w * 0.5f, hgt * 0.28f, 52 * s, bad, AlignE::CENTER );
        ui.text( L( "Disqualifiziert", "Disqualified" ), w * 0.5f, hgt * 0.28f + 62 * s, 28 * s, dim, AlignE::CENTER );
    }

    if ( m_phase == PhaseE::START )
    {
        ui.panel( { w * 0.5f - 380 * s, hgt - 262 * s, 760 * s, 206 * s }, glass );
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        ui.text( who + act + L( ": aus dem Starthaus", ": out of the start house" ), w * 0.5f, hgt - 250 * s, 30 * s,
                 ink, AlignE::CENTER );
        const std::string keys =
            c.m_gamepad
                ? L( "Stick: die Linie   \xC2\xB7   ", "Stick: the line   \xC2\xB7   " ) + triggerName( false ) +
                      L( " Linkskurve, ", " left turn, " ) + triggerName( true ) +
                      L( " Rechtskurve: die Kante \xE2\x80\x93 so tief, wie die Kurve eng ist",
                         " right turn: the edge \xE2\x80\x93 as deep as the turn is tight" )
                : L( "Pfeil halten: in die Kurve   \xC2\xB7   ", "Arrow held: into the turn   \xC2\xB7   " ) + act +
                      L( " halten: die Kante greift   \xC2\xB7   Pfeil runter: bremsen",
                         " held: the edge bites   \xC2\xB7   arrow down: check the speed" );
        ui.text( keys, w * 0.5f, hgt - 204 * s, 19 * s, dim, AlignE::CENTER );
        ui.text( L( "Die Kante setzen, wenn sich der Ring am n\xC3\xA4"
                    "chsten Tor schlie\xC3\x9F"
                    "t \xC2\xB7 jede Stange auf ihrer Seite umfahren!",
                    "Set the edge as the ring at the next gate closes \xC2\xB7 round every pole on its side!" ),
                 w * 0.5f, hgt - 174 * s, 19 * s, dim, AlignE::CENTER );
        int         who2 = -1;
        const float lead = m_field.leader( &who2 );
        std::string line;
        if ( lead > 0.0f && who2 >= 0 )
        {
            if ( twoLines )
                line = std::string( L( "F\xC3\xBC"
                                       "hrung: ",
                                       "Leader: " ) ) +
                       m_field.field()[who2].m_name + " " + raceClock( lead ) +
                       L( "  \xC2\xB7  zum Sieg unter ", "  \xC2\xB7  to win: under " ) + raceClock( lead - first );
            else
                line = std::string( L( "Zu schlagen: ", "To beat: " ) ) + raceClock( lead ) + "  (" +
                       m_field.field()[who2].m_name + ")";
        }
        else
            line = L( "Du er\xC3\xB6"
                      "ffnest das Rennen",
                      "You open the race" );
        const int pos = m_field.startPosition( m_human );
        line += std::string( L( "   \xC2\xB7   Start ", "   \xC2\xB7   starter " ) ) + std::to_string( pos ) + "/" +
                std::to_string( m_field.order().size() );
        ui.text( line, w * 0.5f, hgt - 122 * s, 23 * s, accent, AlignE::CENTER );
    }

    if ( ( m_phase == PhaseE::STOP && m_phaseTime > 1.0f ) || m_phase == PhaseE::BETWEEN || m_phase == PhaseE::FINAL )
    {
        const float pw = 400 * s, tw = 640 * s, gap = 22 * s, ph = 500 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f;
        const TvReveal reveal( "slalom:run", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        const float cx = px + pw * 0.5f;
        float       y = py + 18 * s;
        if ( m_phase == PhaseE::STOP )
        {
            if ( m_players > 1 )
            {
                ui.text( Race::humanName( m_human, m_players ), cx, y, 24 * s, dim, AlignE::CENTER );
                y += 34 * s;
            }
            if ( m_runTime < 0.0f )
            {
                ui.text( L( "Disqualifiziert", "Disqualified" ), cx, y + 20 * s, 44 * s, bad, AlignE::CENTER );
                ui.text( m_skier.out() == OutE::STRADDLE
                             ? L( "Eine Stange zwischen den Ski: eingef\xC3\xA4"
                                  "delt.",
                                  "A pole between the skis: straddled." )
                             : L( "Ein Tor auf der falschen Seite passiert.", "A gate passed on the wrong side." ),
                         cx, y + 82 * s, 20 * s, dim, AlignE::CENTER );
            }
            else
            {
                ui.text( runName( run ) + "  " + raceClock( m_runTime ), cx, y + 10 * s, 38 * s, ink, AlignE::CENTER );
                if ( twoLines )
                    ui.text( std::string( L( "Gesamt ", "Total " ) ) + raceClock( first + m_runTime ), cx, y + 58 * s,
                             34 * s, m_newBest ? accent : ink, AlignE::CENTER );
                if ( m_newBest )
                    ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, y + 100 * s, 22 * s, accent, AlignE::CENTER );
                const int place = m_field.place( m_human );
                if ( place > 0 )
                    ui.text( std::string( L( "Platz ", "Place " ) ) + std::to_string( place ) +
                                 ( m_field.runOver() ? "" : L( " (vorl\xC3\xA4ufig)", " (for now)" ) ),
                             cx, y + 134 * s, 32 * s, place <= 3 ? accent : ink, AlignE::CENTER );
            }
            const int gates = static_cast<int>( m_slope.gates( 0 ).size() );
            ui.text( std::string( L( "Tore ", "Gates " ) ) + std::to_string( m_skier.nextGate() ) + " / " +
                         std::to_string( gates ),
                     cx, py + ph - 150 * s, 20 * s, dim, AlignE::CENTER );
            ui.text( std::string( L( "Kanten im Takt ", "Edges on the beat " ) ) + std::to_string( m_skier.onBeat() ) +
                         " / " + std::to_string( std::max( m_skier.edgesSet(), 1 ) ),
                     cx, py + ph - 120 * s, 20 * s, dim, AlignE::CENTER );
            ui.text( std::string( L( "Stangen geblockt ", "Poles blocked " ) ) + std::to_string( m_skier.hits() ), cx,
                     py + ph - 90 * s, 20 * s, dim, AlignE::CENTER );
        }
        else if ( m_phase == PhaseE::BETWEEN )
        {
            ui.text( L( "1. Lauf vorbei", "Run 1 is over" ), cx, y, 32 * s, ink, AlignE::CENTER );
            ui.text( L( "Der 2. Lauf: neu gesteckt,", "Run 2: a new setting," ), cx, y + 60 * s, 20 * s, dim,
                     AlignE::CENTER );
            ui.text( L( "die besten 30 in umgekehrter Reihenfolge:", "the best 30 in reverse order:" ), cx, y + 86 * s,
                     20 * s, dim, AlignE::CENTER );
            ui.text( L( "der F\xC3\xBC"
                        "hrende startet zuletzt.",
                        "the leader starts last." ),
                     cx, y + 112 * s, 20 * s, dim, AlignE::CENTER );
            for ( int h = 0; h < m_players; ++h )
            {
                const int         i = m_field.racerOf( h );
                const int         place = m_field.place( h );
                const std::string who = m_players > 1 ? Race::humanName( h, m_players ) + ": " : "";
                std::string       line;
                if ( i >= 0 && m_field.field()[i].m_runs[0] > 0.0f && place > 0 && place <= SlalomField::Second )
                    line = who + L( "Platz ", "place " ) + std::to_string( place ) +
                           L( " \xE2\x80\x93 Start als ", " \xE2\x80\x93 starts as no. " ) +
                           std::to_string( SlalomField::Second + 1 - place );
                else
                    line = who + ( i >= 0 && m_field.field()[i].m_runs[0] < 0.0f
                                       ? L( "ausgeschieden", "out" )
                                       : L( "nicht qualifiziert", "not qualified" ) );
                ui.text( line, cx, y + 170 * s + h * 40 * s, 24 * s, place > 0 && place <= 3 ? accent : ink,
                         AlignE::CENTER );
            }
        }
        else
        {
            ui.text( L( "Endergebnis", "Final result" ), cx, y, 32 * s, ink, AlignE::CENTER );
            const PodiumS            p = m_field.podium();
            static const char *const medalDe[3] = { "Gold", "Silber", "Bronze" };
            static const char *const medalEn[3] = { "Gold", "Silver", "Bronze" };
            for ( int k = 0; k < p.m_count; ++k )
                ui.text( std::string( L( medalDe[k], medalEn[k] ) ) + ":  " + p.m_name[k], cx, y + 70 * s + k * 40 * s,
                         26 * s, p.m_human[k] >= 0 ? accent : ink, AlignE::CENTER );
            for ( int h = 0; h < m_players; ++h )
            {
                const int place = m_field.place( h );
                ui.text( ( m_players > 1 ? Race::humanName( h, m_players ) + ": " : std::string() ) +
                             ( place > 0 ? std::string( L( "Platz ", "place " ) ) + std::to_string( place )
                                         : std::string( L( "ohne Platz", "unplaced" ) ) ),
                         cx, y + 220 * s + h * 38 * s, 26 * s, place > 0 && place <= 3 ? accent : ink, AlignE::CENTER );
            }
        }
        const std::string title = m_phase == PhaseE::FINAL     ? L( "Ergebnis", "Result" )
                                  : m_phase == PhaseE::BETWEEN ? L( "Nach dem 1. Lauf", "After run 1" )
                                                               : L( "Zwischenstand", "Standings" );
        m_field.draw( ui, { px + pw + gap, py, tw, ph }, title );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        std::string       nextLine;
        if ( m_phase == PhaseE::FINAL )
            nextLine = m_event
                           ? act + L( ": weiter zur Wertung", ": on to the standings" )
                           : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
        else if ( m_phase == PhaseE::BETWEEN )
            nextLine = act + L( ": zum 2. Lauf", ": on to run 2" );
        else if ( !m_field.runOver() && m_field.humanUp() >= 0 && m_field.humanUp() != m_human )
            nextLine = act + ": " + Race::humanName( m_field.humanUp(), m_players ) + L( " ist dran", "'s turn" );
        else
            nextLine = act + L( ": weiter", ": next" );
        ui.text( nextLine, w * 0.5f, py + ph + 14 * s, 26 * s, ink, AlignE::CENTER );
    }
}

std::string Slalom::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    if ( m_phase == PhaseE::START )
        return act + L( ": los \xE2\x80\x93 dann jede Kurve mit ihrer Kante, wenn sich der Ring am Tor schlie\xC3\x9F"
                        "t",
                        ": go \xE2\x80\x93 then each turn with its edge as the ring at the gate closes" );
    if ( m_phase != PhaseE::RACE ) return "";
    // The next turn: which way, and what goes wrong now.
    int dir = 0;
    for ( const TurnS &t : m_slope.turns( 0 ) )
        if ( t.m_x > m_skier.pos().x - 0.2f )
        {
            dir = t.m_dir;
            break;
        }
    if ( m_skier.over() > 0.25f )
        return c.m_gamepad ? L( "Zu viel Druck \xE2\x80\x93 die Kante rutscht und bremst: den Abzug weniger tief",
                                "Too much pressure \xE2\x80\x93 the edge slides and brakes: the trigger less deep" )
                           : L( "Zu schnell f\xC3\xBC"
                                "r die Kurve \xE2\x80\x93 die Ski rutschen",
                                "Too fast for the turn \xE2\x80\x93 the skis slide" );
    if ( m_skier.time() < 12.0f || m_skier.skid() > 0.4f )
    {
        if ( c.m_gamepad )
            return dir > 0
                       ? L( "Rechtskurve: Stick nach rechts, ", "Right turn: stick right, " ) + triggerName( true ) +
                             L( " dr\xC3\xBC"
                                "cken, wenn sich der Ring schlie\xC3\x9F"
                                "t",
                                " in as the ring closes" )
                       : L( "Linkskurve: Stick nach links, ", "Left turn: stick left, " ) + triggerName( false ) +
                             L( " dr\xC3\xBC"
                                "cken, wenn sich der Ring schlie\xC3\x9F"
                                "t",
                                " in as the ring closes" );
        return dir > 0
                   ? L( "Rechtskurve: Pfeil rechts und ", "Right turn: right arrow and " ) + act +
                         L( " halten", " held" )
                   : L( "Linkskurve: Pfeil links und ", "Left turn: left arrow and " ) + act + L( " halten", " held" );
    }
    return "";
}

float Slalom::guideTimeScale() const
{
    // Slower over the first gates, while the rhythm is learnt.
    return m_phase == PhaseE::RACE && m_skier.time() < 10.0f ? 0.7f : 1.0f;
}

}   // namespace coldgold
