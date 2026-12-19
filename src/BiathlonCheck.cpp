/**
 * @file BiathlonCheck.cpp
 * @brief The checks of biathlon's second round (--sim --check --suite biathlon): the venues and their resorts, the
 *        range's rules (the sway, the spare rounds), the mixed relay, and a simulated coarse human on every venue - one who
 *        pushes where the ring closes, holds his breath when the shot's ring appears and fires as it closes, 0.12 s off at
 *        the worst, never a fine stick angle - who must finish every venue on the beginner's and the normal difficulty
 *        and land mid-field, while one who does nothing does clearly worse.
 * @author Rene Weller
 */
#include "Biathlon.h"

#include "AlpineVenue.h"
#include "Race.h"
#include "Resort.h"
#include "SportRegistry.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

namespace coldgold
{

namespace
{

constexpr float MissCostSeconds = 13.5f;   ///< what a penalty loop costs the field (Biathlon.cpp's MissCost)

/** @brief What the coarse humans of one difficulty did over a venue's seeds. */
struct TotalS
{
    int   m_runs = 0;         ///< runs
    int   m_finished = 0;     ///< ... that reached the line
    float m_place = 0.0f;     ///< the sum of the places among the field of ten computers (1 the winner)
    int   m_shots = 0;        ///< shots
    int   m_hits = 0;         ///< ... hits
    int   m_onRing = 0;       ///< ... fired within the good window of the ring
    int   m_strokes = 0;      ///< pushes
    int   m_onBeat = 0;       ///< ... on the beat
    int   m_sour = 0;         ///< runs in which he went sour

    /** @return the mean place */
    float place() const { return m_finished > 0 ? m_place / static_cast<float>( m_finished ) : 0.0f; }
};

/** @brief The range's own rules: the calm moment, the spare rounds, the sway. */
void checkRange( VerdictS &v )
{
    std::printf( "\n=== Biathlon range ===\n" );
    Rng rng( 5u );
    // The ring's moment: the sway is least there, at the height of the swell it is most.
    RangeS calm, wild;
    calm.begin( 1, AimModeE::LINED_UP, false, 5, rng );
    wild.begin( 1, AimModeE::LINED_UP, false, 5, rng );
    float calmSway = 0.0f, wildSway = 0.0f;
    RangeInputS none;
    for ( int k = 0; k < 600; ++k )
    {
        calm.step( 1.0f / 60.0f, none, 150.0f, true, rng );
        wild.step( 1.0f / 60.0f, none, 150.0f, true, rng );
        if ( k > 120 && std::fabs( calm.until() ) < 0.05f ) calmSway = std::max( calmSway, Vector2Length( calm.m_sway ) );
        if ( k > 120 && std::fabs( wild.until() ) > RangeS::CycleSeconds * 0.45f ) wildSway = std::max( wildSway, Vector2Length( wild.m_sway ) );
    }
    std::printf( "standing sway at the ring's moment %.1f mm, at the swell %.1f mm\n", calmSway, wildSway );
    v.fail( wildSway < 2.5f * std::max( calmSway, 1.0f ), "range: the sway does not swell and ebb with the breath (mm)", wildSway );
    // Spare rounds: a stage of eight rounds goes on while a target is up; a stage of five ends after five.
    RangeS five, eight;
    five.begin( 1, AimModeE::LINED_UP, false, 5, rng );
    eight.begin( 1, AimModeE::LINED_UP, false, 8, rng );
    RangeInputS fire;
    fire.m_fire = true;
    for ( int k = 0; k < 2400; ++k )
    {
        five.m_hit[0] = false;
        five.step( 1.0f / 60.0f, fire, 150.0f, true, rng );
        eight.step( 1.0f / 60.0f, fire, 150.0f, true, rng );
    }
    v.fail( five.m_shots != 5, "range: a stage of five rounds does not stop after five", static_cast<float>( five.m_shots ) );
    v.fail( eight.m_shots > 8 || ( eight.hits() < 5 && eight.m_shots != 8 ), "range: a stage of eight rounds does not use its spares", static_cast<float>( eight.m_shots ) );
    v.fail( !eight.over(), "range: the relay's stage never ends", static_cast<float>( eight.m_shots ) );
}

/** @brief The venues: names, resorts, lights, outlines. */
void checkVenues( VerdictS &v )
{
    std::printf( "\n=== Biathlon venues ===\n" );
    const std::vector<BiathlonVenueS> &venues = biathlonVenues();
    const int                          n = static_cast<int>( venues.size() );
    v.fail( n < 12, "venues: fewer than twelve", static_cast<float>( n ) );
    v.fail( biathlonPlaceCount() != n + 3, "venues: the relay places are not three", static_cast<float>( biathlonPlaceCount() ) );
    std::set<std::string> names, resorts;
    std::set<int>         shapes;
    std::set<int>         laps;
    int                   night = 0, snowFog = 0, inPool = 0;
    for ( int i = 0; i < biathlonPlaceCount(); ++i )
    {
        const BiathlonVenueS &s = biathlonPlace( i );
        v.fail( !names.insert( s.m_name ).second, std::string( s.m_name ) + ": the name is twice", static_cast<float>( i ) );
        v.fail( !s.m_note || !*s.m_note || !s.m_noteEn || !*s.m_noteEn, std::string( s.m_name ) + ": a line is missing", static_cast<float>( i ) );
        const std::string col = biathlonPlaceResort( i );
        v.fail( col.empty(), std::string( s.m_name ) + ": no resort column for the place chooser", static_cast<float>( i ) );
        if ( i < 3 || s.m_relay ) continue;
        const ResortS *r = alpineResort( s.m_resort );
        v.fail( !r, std::string( s.m_name ) + ": no resort of the pool", static_cast<float>( i ) );
        if ( !r ) continue;
        ++inPool;
        v.fail( !resorts.insert( r->m_key ).second, std::string( s.m_name ) + ": the resort is another venue's", static_cast<float>( i ) );
        shapes.insert( s.m_shape * 1000 + static_cast<int>( s.m_lapLen / 20.0f ) );
        laps.insert( static_cast<int>( s.m_hills ) );
        night += s.m_light == W_NIGHT ? 1 : 0;
        snowFog += s.m_light == W_SNOW || s.m_light == W_FOG ? 1 : 0;
        const BiathlonRunS run = Biathlon::simulate( i );
        std::printf( "%2d %-16s %-26s light %d  lap %3.0f m  hills %4.1f m  outline %d  bends %.1f m/s2, %d hot\n", i, s.m_name, col.c_str(), s.m_light,
                     s.m_lapLen, s.m_hills, s.m_shape, run.m_bendLat, run.m_hotBends );
    }
    v.fail( inPool < 9, "venues: fewer than nine venues in resorts of the pool", static_cast<float>( inPool ) );
    v.fail( night < 2, "venues: fewer than two floodlit nights among the new", static_cast<float>( night ) );
    v.fail( snowFog < 1, "venues: no fog or snowfall among the new", static_cast<float>( snowFog ) );
    v.fail( shapes.size() < 9 || laps.size() < 8, "venues: the new loops do not differ enough", static_cast<float>( shapes.size() ) );
    // The first three keep their names (the records are keyed by them).
    v.fail( std::string( venues[0].m_name ) != "Hochmoor" || std::string( venues[1].m_name ) != "Fichtental" || std::string( venues[2].m_name ) != "Gamsalm",
            "venues: the old names changed", 0.0f );
}

/** @brief The mixed relay: a leg's time, the field of teams. */
void checkRelay( VerdictS &v )
{
    std::printf( "\n=== Biathlon mixed relay ===\n" );
    for ( int i = 0; i < biathlonPlaceCount(); ++i )
    {
        const BiathlonVenueS &s = biathlonPlace( i );
        if ( !s.m_relay ) continue;
        const BiathlonRunS leg = Biathlon::simulate( s.m_base, false, false, nullptr, true );
        const BiathlonRunS race = Biathlon::simulate( s.m_base, false, false, nullptr, false );
        std::printf( "%-28s a leg %6.1f s (a race %6.1f s)\n", s.m_name, leg.m_time, race.m_time );
        v.fail( !leg.m_finished, std::string( s.m_name ) + ": the leg is not finished", leg.m_time );
        v.fail( leg.m_time < 180.0f || leg.m_time > 420.0f, std::string( s.m_name ) + ": a leg's time is out of range (s)", leg.m_time );
        v.fail( s.m_base < 0 || s.m_base >= static_cast<int>( biathlonVenues().size() ), std::string( s.m_name ) + ": no loop of a venue", static_cast<float>( s.m_base ) );
    }
}

/** @brief A coarse human on every venue. */
void checkHumans( VerdictS &v )
{
    std::printf( "\n=== Biathlon coarse human ===\n" );
    static const char *const names3[3] = { "beginner", "normal", "pro" };
    constexpr int            Seeds = 3;
    const int                n = static_cast<int>( biathlonVenues().size() );
    TotalS                   total[2], idle[2];
    for ( int i = 0; i < n; ++i )
    {
        const BiathlonVenueS &venue = biathlonVenues()[i];
        for ( int d = 0; d < 2; ++d )
        {
            const float ref = Biathlon::biathlonReference( venue, d );
            TotalS here;
            for ( int k = 0; k < Seeds + 1; ++k )
            {
                BiathlonHumanS h;
                h.m_difficulty = d;
                h.m_seed = static_cast<unsigned>( 11 + 7 * k + 101 * d + 13 * i );
                h.m_range = true;
                h.m_idle = k == Seeds;
                const BiathlonRunS r = Biathlon::simulateHuman( venue, h );
                TotalS            &t = h.m_idle ? idle[d] : total[d];
                TotalS            &venueT = h.m_idle ? idle[d] : here;
                ++t.m_runs;
                if ( !h.m_idle ) ++venueT.m_runs;
                if ( !r.m_finished ) continue;
                // His place among the field of ten as the game sets it.
                Race race;
                race.enableShooting( 10, MissCostSeconds );
                race.start( 1, ref, d, 1, false, 100u + static_cast<unsigned>( k + 7 * i ) );
                race.humanFinished( r.m_time );
                const int place = race.place( 0 );
                ++t.m_finished;
                t.m_place += static_cast<float>( place );
                t.m_shots += r.m_shots;
                t.m_hits += r.m_hits;
                t.m_onRing += r.m_shotsOnRing;
                t.m_strokes += r.m_strokes;
                t.m_onBeat += r.m_onBeat;
                t.m_sour += r.m_sourTime > 0.5f ? 1 : 0;
                if ( !h.m_idle )
                {
                    ++venueT.m_finished;
                    venueT.m_place += static_cast<float>( place );
                }
            }
            v.fail( here.m_finished < here.m_runs, std::string( venue.m_name ) + ": a coarse human on " + names3[d] + " does not finish",
                    static_cast<float>( here.m_runs - here.m_finished ) );
            std::printf( "%-16s %-8s mean place %4.1f of 11\n", venue.m_name, names3[d], here.place() );
            // On every single venue mid-field: not the winner, not at the very back.
            v.fail( here.place() > 10.0f || ( d == 1 && here.place() < 2.0f ), std::string( venue.m_name ) + ": a coarse human on " + names3[d] + " is not mid-field (mean place)", here.place() );
        }
    }
    for ( int d = 0; d < 2; ++d )
    {
        const TotalS &t = total[d], &z = idle[d];
        const int     hitPct = t.m_shots > 0 ? 100 * t.m_hits / ( 2 * t.m_finished * 5 ) : 0;
        std::printf( "coarse human, %-8s: %3d of %3d finish, mean place %4.1f of 11, %d%% of the targets hit (%d shots, %d%% fired in the ring's window), "
                     "%d%% of the pushes on the beat, %d runs sour\n",
                     names3[d], t.m_finished, t.m_runs, t.place(), hitPct, t.m_shots, t.m_shots > 0 ? 100 * t.m_onRing / t.m_shots : 0,
                     t.m_strokes > 0 ? 100 * t.m_onBeat / t.m_strokes : 0, t.m_sour );
        std::printf( "doing nothing, %-8s: %3d of %3d finish\n", names3[d], z.m_finished, z.m_runs );
        const std::string tag = std::string( "a coarse human on " ) + names3[d] + " ";
        v.fail( t.m_finished < t.m_runs, tag + "does not finish every venue", static_cast<float>( t.m_runs - t.m_finished ) );
        v.fail( t.place() > 9.0f || ( d == 1 && t.place() < 3.0f ), tag + "is not mid-field (mean place)", t.place() );
        v.fail( hitPct < 45 || ( d == 1 && hitPct > 97 ), tag + "hits out of range (% of the targets)", static_cast<float>( hitPct ) );
        v.fail( t.m_shots > 0 && 100 * t.m_onRing / t.m_shots < 70, tag + "misses the ring too often (% in the good window)", 0.0f );
        v.fail( z.m_finished > 0, "doing nothing finishes", static_cast<float>( z.m_finished ) );
    }
}

/** @brief Looks for loop seeds that can be skied (COLDGOLD_SEED_SEARCH set): the first seeds, from the venue's own, whose loop has no tight bend. */
void searchSeeds()
{
    if ( !std::getenv( "COLDGOLD_SEED_SEARCH" ) ) return;
    for ( int i = 3; i < static_cast<int>( biathlonVenues().size() ); ++i )
    {
        BiathlonVenueS spec = biathlonVenues()[i];
        for ( unsigned k = 0; k < 400; ++k )
        {
            spec.m_seed = biathlonVenues()[i].m_seed + k;
            const BiathlonRunS r = Biathlon::simulate( 0, true, false, &spec );
            if ( r.m_snowAbove <= 0.0f && r.m_minRadius >= 13.0f && r.m_crossing >= 2.0f && r.m_maxGrade <= 0.19f && r.m_climb >= 4.0f )
            {
                std::printf( "SEED %s %u (radius %.1f, climb %.1f)\n", spec.m_name, spec.m_seed, r.m_minRadius, r.m_climb );
                break;
            }
        }
    }
}

}   // namespace

void checkBiathlonPlaces( VerdictS &v )
{
    searchSeeds();
    checkVenues( v );
    checkRange( v );
    checkRelay( v );
    checkHumans( v );
}

}   // namespace coldgold
