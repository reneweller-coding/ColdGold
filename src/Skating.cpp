/**
 * @file Skating.cpp
 * @brief Speed skating and short track in the menu: their places (the distances), the menu's lines, their start and
 *        their checks (the computer's times in range, the laps, the lane changes, the staggered starts, the mass
 *        start's points, the short track's rounds ranking everybody).
 * @author Rene Weller
 */
#include "Skating.h"

#include "Lang.h"
#include "ShortTrack.h"
#include "SkateSites.h"
#include "SpeedSkating.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace coldgold
{

namespace
{

/**
 * @param[in] site  a venue
 * @return it is a hall (the classic open-air rink and natural ice are not)
 */
bool skateSiteIndoor( const SkateSiteS &site ) { return !site.m_classic && site.m_hall != HallKindE::OPEN_AIR; }

/**
 * @param[in] place  a place (venue * distances + distance)
 * @return the speed skating venue is a hall
 */
bool speedSkatingIndoor( int place )
{
    const int sites = static_cast<int>( longSites().size() );
    return skateSiteIndoor( longSites()[static_cast<size_t>( std::clamp( place / SpeedPlaces, 0, sites - 1 ) )] );
}

/**
 * @param[in] place  a place (venue * distances + distance)
 * @return the short track venue is a hall
 */
bool shortTrackIndoor( int place )
{
    const int sites = static_cast<int>( shortSites().size() );
    return skateSiteIndoor( shortSites()[static_cast<size_t>( std::clamp( place / ShortPlaces, 0, sites - 1 ) )] );
}

/**
 * @param[in] site  a venue
 * @return what kind of place it is, in a few words ("Stahlhalle, 40 m", "Natureis, Nacht, 2600 m")
 */
std::string skateSiteTag( const SkateSiteS &site )
{
    const char *kind = site.m_classic                         ? L( "Freiluftbahn", "open-air rink" )
                       : site.m_hall == HallKindE::MODERN_STEEL ? L( "Stahlhalle", "steel arena" )
                       : site.m_hall == HallKindE::OLD_WOOD   ? L( "Holzhalle", "timber hall" )
                       : site.m_hall == HallKindE::CLUB       ? L( "Vereinshalle", "club hall" )
                                                              : L( "Natureis", "natural ice" );
    std::string out = kind;
    if ( site.m_hall == HallKindE::OPEN_AIR || site.m_classic )
        out += site.m_weather == W_NIGHT ? L( ", Nacht", ", night" ) : site.m_weather == W_SNOW ? L( ", Schneefall", ", snowfall" ) : "";
    out += ", " + std::to_string( static_cast<int>( siteResort( site ).m_altitude ) ) + " m";
    return out;
}

/** @return how many places speed skating has: every venue with every distance (venue * distances + distance) */
int speedSkatingInfoPlaces() { return static_cast<int>( longSites().size() ) * SpeedPlaces; }

/**
 * @param[in] place  a place
 * @return the venue and the resort's name for the chooser's column
 */
std::string speedSkatingInfoResort( int place )
{
    const int site = std::clamp( place / SpeedPlaces, 0, static_cast<int>( longSites().size() ) - 1 );
    return siteResortColumn( longSites()[site] );
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string speedSkatingInfoPlaceName( int place )
{
    const int site = std::clamp( place / SpeedPlaces, 0, static_cast<int>( longSites().size() ) - 1 );
    std::string d;
    switch ( place % SpeedPlaces )
    {
    case SP_500: d = "500 m"; break;
    case SP_1000: d = "1000 m"; break;
    case SP_1500: d = "1500 m"; break;
    case SP_LONG: d = L( "5000 m \xC2\xB7 Frauen 3000 m", "5000 m \xC2\xB7 women 3000 m" ); break;
    case SP_MASS: d = L( "Massenstart", "Mass start" ); break;
    default: d = L( "Teamverfolgung", "Team pursuit" ); break;
    }
    return siteName( longSites()[site] ) + "  \xC2\xB7  " + d;
}

/** @return a place's venue alone */
std::string speedSkatingInfoVenue( int place )
{
    return siteName( longSites()[std::clamp( place / SpeedPlaces, 0, static_cast<int>( longSites().size() ) - 1 )] );
}

/** @return a place's distance alone */
std::string speedSkatingInfoDistance( int place )
{
    const std::string full = speedSkatingInfoPlaceName( place ), venue = speedSkatingInfoVenue( place );
    return full.substr( std::min( full.size(), venue.size() + 5 ) );   // after "  \xC2\xB7  "
}

/**
 * @param[in] c      the context
 * @param[in] place  the distance
 * @return the discipline
 */
std::unique_ptr<Sport> speedSkatingInfoMake( SportContextS &c, int place )
{
    return std::make_unique<SpeedSkating>( c, place );
}

/**
 * @param[in] s      the settings (the records, the field)
 * @param[in] place  the distance
 * @return the menu's line on it
 */
std::string speedSkatingInfoLine( const SettingsS &s, int place )
{
    const bool        female = s.m_female;
    const SkateSiteS &site = longSites()[std::clamp( place / SpeedPlaces, 0, static_cast<int>( longSites().size() ) - 1 )];
    place %= SpeedPlaces;
    std::string line, light;   // the classic oval's distances each have their own light
    switch ( place )
    {
    case SP_500: line = L( "Gerade und eine Runde, im Paar", "A straight and a lap, in pairs" ); light = L( "Flutlicht", "floodlights" ); break;
    case SP_1000: line = L( "2\xC2\xBD Runden im Paar, versetzter Start", "2\xC2\xBD laps in pairs, staggered start" ); light = L( "Sonne", "sunshine" ); break;
    case SP_1500: line = L( "3\xC2\xBE Runden im Paar", "3\xC2\xBE laps in pairs" ); light = L( "Abendsonne", "evening sun" ); break;
    case SP_LONG:
        line = female ? L( "Frauen 3000 m: 7\xC2\xBD Runden im Paar \xE2\x80\x93 die Kraft einteilen", "Women's 3000 m: 7\xC2\xBD laps in pairs \xE2\x80\x93 pace yourself" )
                      : L( "5000 m: 12\xC2\xBD Runden im Paar \xE2\x80\x93 die Kraft einteilen", "5000 m: 12\xC2\xBD laps in pairs \xE2\x80\x93 pace yourself" );
        break;
    case SP_MASS:
        line = L( "16 Runden im Feld, Sprintpunkte nach Runde 4, 8, 12", "16 laps in a pack, sprint points after laps 4, 8, 12" );
        light = L( "Flutlicht", "floodlights" );
        break;
    default:
        line = female ? L( "6 Runden zu dritt im Windschatten, vorn wechseln \xE2\x80\x93 gegen ein Team", "6 laps as three in the draft, swap the lead \xE2\x80\x93 against a team" )
                      : L( "8 Runden zu dritt im Windschatten, vorn wechseln \xE2\x80\x93 gegen ein Team", "8 laps as three in the draft, swap the lead \xE2\x80\x93 against a team" );
        break;
    }
    if ( site.m_classic && !light.empty() ) line += "  \xC2\xB7  " + light;
    if ( !site.m_classic ) line += "  \xC2\xB7  " + skateSiteTag( site );
    const float best = s.best( "speedskate", SpeedSkating::recordKey( place, female ) ).m_time;
    if ( best > 0.0f ) line += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the action's binding)
 * @return the menu's line on the controls
 */
std::string skatingHelp( bool gamepad, const SettingsS &s )
{
    return pushKeys( gamepad, 1, 0 ) + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F" "t   \xC2\xB7   ", " tapped in turn as the ring closes   \xC2\xB7   " ) +
           holdKey( gamepad, s, 1, 0 ) + L( " halten: Sprint (kostet Kraft)   \xC2\xB7   vor dem Ziel: Kufe vor, wenn es angezeigt wird",
                                            " held: sprint (costs strength)   \xC2\xB7   before the line: lunge when shown" );
}

/**
 * @brief Speed skating's checks: every distance's computer times, laps, lane changes and starts; the mass start.
 * @param[in,out] v  the verdict
 */
void speedSkatingCheck( VerdictS &v )
{
    // The venues: at least twelve for each sport, unique keys, every resort exists, the ice's pace sane, the names filled,
    // the first one the classic, and a place is a venue and a distance (the old places are the first venue's).
    for ( int sport = 0; sport < 2; ++sport )
    {
        const std::vector<SkateSiteS> &sites = sport == 0 ? longSites() : shortSites();
        std::vector<std::string>       keys;
        int                            halls[4] = {};
        for ( const SkateSiteS &s : sites )
        {
            keys.push_back( s.m_key );
            ++halls[static_cast<int>( s.m_hall )];
            v.fail( resortIndex( s.m_resort ) < 0, std::string( "skating venues: unknown resort of " ) + s.m_key, 0.0f );
            v.fail( siteIcePace( s ) < 0.95f || siteIcePace( s ) > 1.07f, std::string( "skating venues: the ice's pace of " ) + s.m_key, siteIcePace( s ) );
            v.fail( !*s.m_nameDe || !*s.m_nameEn || s.m_fill <= 0.0f || s.m_fill > 1.0f, std::string( "skating venues: a name or the crowd of " ) + s.m_key, s.m_fill );
        }
        std::sort( keys.begin(), keys.end() );
        v.fail( std::adjacent_find( keys.begin(), keys.end() ) != keys.end(), "skating venues: a key twice", 0.0f );
        v.fail( sites.size() < 12 || !sites[0].m_classic, "skating venues: fewer than twelve or the classic one is not first", static_cast<float>( sites.size() ) );
        v.fail( halls[0] < 2 || halls[1] < 2 || halls[2] < 2 || halls[3] < 3, "skating venues: not a mix of halls and open air", static_cast<float>( halls[3] ) );
        std::printf( "%s: %zu venues (%d steel, %d wood, %d club, %d open air)\n", sport == 0 ? "speed skating" : "short track", sites.size(), halls[1], halls[0], halls[2], halls[3] );
    }
    v.fail( speedSkatingInfoPlaces() != static_cast<int>( longSites().size() ) * SpeedPlaces, "skating venues: the places are not venues times distances", 0.0f );
    std::printf( "\n=== Speed skating ===\n" );
    struct RangeS
    {
        int   m_place;       // the distance
        bool  m_female;      // the women's
        float m_lo, m_hi;    // the best computer's time (s)
        float m_laps;        // laps
        int   m_crossings;   // lane changes
        float m_stagger;     // the outer start ahead (m)
    };
    const RangeS ranges[] = { { SP_500, false, 34.0f, 38.0f, 1.25f, 1, 0.0f },        { SP_1000, false, 68.0f, 75.0f, 2.5f, 2, 12.566f },
                              { SP_1500, false, 105.0f, 115.0f, 3.75f, 4, -12.566f }, { SP_LONG, false, 365.0f, 390.0f, 12.5f, 12, 12.566f },
                              { SP_500, true, 36.5f, 41.0f, 1.25f, 1, 0.0f },         { SP_1000, true, 72.0f, 80.0f, 2.5f, 2, 12.566f },
                              { SP_1500, true, 111.0f, 122.0f, 3.75f, 4, -12.566f },  { SP_LONG, true, 230.0f, 250.0f, 7.5f, 7, 12.566f },
                              { SP_MASS, false, 450.0f, 480.0f, 16.0f, 0, 0.0f },     { SP_MASS, true, 470.0f, 520.0f, 16.0f, 0, 0.0f } };
    for ( const RangeS &r : ranges )
    {
        const SpeedCheckS c = SpeedSkating::simulate( r.m_place, r.m_female );
        const float       dist = SpeedSkating::distanceOf( r.m_place, r.m_female );
        const std::string name = std::string( r.m_place == SP_MASS ? "mass start" : std::to_string( static_cast<int>( dist ) ) + " m" ) + ( r.m_female ? " (women)" : "" );
        if ( r.m_place == SP_MASS )
        {
            std::printf( "%-16s winner %s, last %s, %d ranked, %d points, sprints %s, winner's reserve left %.0f %%\n", name.c_str(), raceClock( c.m_best ).c_str(),
                         raceClock( c.m_slowest ).c_str(), c.m_ranked, c.m_points, c.m_pointsOk ? "ok" : "WRONG", c.m_reserve * 100.0f );
            v.fail( c.m_best < r.m_lo || c.m_best > r.m_hi, "speed skating: " + name + " winner's time out of range (s)", c.m_best );
            v.fail( c.m_ranked != 14, "speed skating: mass start ranks the wrong number", static_cast<float>( c.m_ranked ) );
            v.fail( c.m_points != 3 * 6 + 139, "speed skating: mass start points do not add up", static_cast<float>( c.m_points ) );
            v.fail( !c.m_pointsOk, "speed skating: mass start sprint points wrong", 0.0f );
            v.fail( std::fabs( c.m_laps - r.m_laps ) > 0.01f, "speed skating: mass start laps", c.m_laps );
            continue;
        }
        std::printf( "%-16s best %s (first pass %s, reserve %.0f %%, sour at %.0f %%, %.0f %% on the beat), hard field's slowest %s; %.2f laps, "
                     "%d lane changes, skated %.2f / %.2f m, outer start %+.2f m\n",
                     name.c_str(), raceClock( c.m_best ).c_str(), raceClock( c.m_split ).c_str(), c.m_reserve * 100.0f, c.m_sourAt * 100.0f, c.m_onBeat * 100.0f,
                     raceClock( c.m_slowest ).c_str(), c.m_laps,
                     c.m_crossings, c.m_skated[0], c.m_skated[1], c.m_stagger );
        v.fail( c.m_best < r.m_lo || c.m_best > r.m_hi, "speed skating: " + name + " best computer time out of range (s)", c.m_best );
        v.fail( c.m_slowest < c.m_best || c.m_slowest > c.m_best * 1.06f, "speed skating: " + name + " field spread out of range (s)", c.m_slowest );
        v.fail( std::fabs( c.m_laps - r.m_laps ) > 0.01f, "speed skating: " + name + " laps", c.m_laps );
        v.fail( c.m_crossings != r.m_crossings, "speed skating: " + name + " lane changes", static_cast<float>( c.m_crossings ) );
        v.fail( std::fabs( c.m_skated[0] - dist ) > 0.1f || std::fabs( c.m_skated[1] - dist ) > 0.1f, "speed skating: " + name + " lanes skate unequal distances (m)",
                c.m_skated[0] - c.m_skated[1] );
        // A curve's worth of the outer lane's extra length (4 pi m), a little less or more where the start lies in a curve.
        v.fail( r.m_stagger == 0.0f ? std::fabs( c.m_stagger ) > 0.3f : c.m_stagger * r.m_stagger < 0.0f || std::fabs( std::fabs( c.m_stagger ) - 12.566f ) > 1.2f,
                "speed skating: " + name + " staggered start (m)", c.m_stagger );
        // Sour legs in the last metres of the final kick are allowed; before them the pace is wrong.
        v.fail( c.m_sourAt < 0.96f, "speed skating: " + name + " the best computer goes sour too early (share of the race)", c.m_sourAt );
    }
    // The team pursuit: a team alone on the oval skates its laps in the draft, the leader changing now and then; the
    // times are the third skater's.
    for ( int w = 0; w < 2; ++w )
    {
        const SpeedCheckS c = SpeedSkating::simulateTeam( w == 1, 1.0f, 5u );
        const std::string name = std::string( "team pursuit " ) + ( w == 1 ? "(women)" : "(men)" );
        std::printf( "%-24s %.1f laps in %s, %d lead changes, the first legs go sour at %.0f %% of the race\n", name.c_str(), c.m_laps, raceClock( c.m_best ).c_str(), c.m_crossings,
                     c.m_sourAt * 100.0f );
        v.fail( c.m_best < ( w == 1 ? 170.0f : 225.0f ) || c.m_best > ( w == 1 ? 195.0f : 250.0f ), "speed skating: " + name + " time out of range (s)", c.m_best );
        v.fail( c.m_crossings < static_cast<int>( c.m_laps ) - 3 || c.m_crossings > static_cast<int>( c.m_laps ) + 2, "speed skating: " + name + " lead changes", static_cast<float>( c.m_crossings ) );
        v.fail( c.m_sourAt < 0.9f, "speed skating: " + name + " the legs go sour too early (share of the race)", c.m_sourAt );
    }
    // The start drill: pushes exactly on the beat are perfect and quicker over the first hundred metres than pushes a
    // third of a beat late; no push at all does not get there.
    const DrillTryS right = SpeedSkating::simulateDrill( 0.0f ), late = SpeedSkating::simulateDrill( 0.35f ), none = SpeedSkating::simulateDrill( -2.0f );
    std::printf( "start drill: on the beat %s | a third late %s | no push %s\n", right.m_text.c_str(), late.m_text.c_str(), none.m_text.c_str() );
    v.fail( !right.m_perfect, "speed skating drill: pushes on the beat are not perfect", right.m_value );
    v.fail( late.m_perfect || late.m_value < right.m_value + 0.1f, "speed skating drill: late pushes are not slower and not told", late.m_value );
    v.fail( none.m_perfect || none.m_value < SkateDrillLimit - 0.01f || none.m_quality > 0.05f, "speed skating drill: no push does not score badly", none.m_value );

    // The player's taps: a coarse player (taps only, no stick, 0.125 s off the beat either way, a few missed beats)
    // finishes every distance on the easy and the normal level without being disqualified, and on normal lands in the
    // middle of the computer's field; a player on the beat lands near the top; one who does nothing does not finish;
    // on the hard level a very sloppy player can be disqualified (after a warning).
    std::printf( "\n--- the player's taps ---\n" );
    struct CaseS
    {
        int   m_place;
        bool  m_female;
        float m_sprint;   // the on-beat player's sprint (m)
    };
    const CaseS cases[] = { { SP_500, false, -1.0f }, { SP_1000, false, 300.0f }, { SP_1500, false, 250.0f }, { SP_LONG, false, 150.0f },
                            { SP_LONG, true, 150.0f }, { SP_MASS, false, 500.0f }, { SP_TEAM, false, 150.0f }, { SP_TEAM, true, 150.0f } };
    bool sloppyOut = false;
    for ( const CaseS &k : cases )
    {
        const std::string name = std::string( k.m_place == SP_MASS ? "mass start" : k.m_place == SP_TEAM ? "team pursuit" : std::to_string( static_cast<int>( SpeedSkating::distanceOf( k.m_place, k.m_female ) ) ) + " m" ) + ( k.m_female ? " (women)" : "" );
        const HumanRunS easy = SpeedSkating::simulateHuman( k.m_place, k.m_female, 0, 0.125f, 0.06f, 0.0f, 11u );
        const HumanRunS normal = SpeedSkating::simulateHuman( k.m_place, k.m_female, 1, 0.125f, 0.06f, 0.0f, 12u );
        const HumanRunS beat = SpeedSkating::simulateHuman( k.m_place, k.m_female, 1, 0.01f, 0.0f, k.m_sprint, 13u );
        const HumanRunS idle = SpeedSkating::simulateHuman( k.m_place, k.m_female, 1, 0.0f, 2.0f, 0.0f, 14u );
        const HumanRunS hard = SpeedSkating::simulateHuman( k.m_place, k.m_female, 2, 0.30f, 0.25f, 0.0f, 15u );
        std::printf( "%-16s easy %s (place %d)  normal %s (place %d, %.0f %% on beat, field %s .. %s, out to %.1f m)  on the beat %s (place %d)  idle %s  hard+sloppy %s%s%s\n",
                     name.c_str(), easy.m_finished ? raceClock( easy.m_time ).c_str() : "--", easy.m_rank, normal.m_finished ? raceClock( normal.m_time ).c_str() : "--", normal.m_rank,
                     normal.m_onBeat * 100.0f, raceClock( normal.m_best ).c_str(), raceClock( normal.m_last ).c_str(), normal.m_dlMax,
                     beat.m_finished ? raceClock( beat.m_time ).c_str() : "--", beat.m_rank, idle.m_finished ? raceClock( idle.m_time ).c_str() : "does not finish",
                     hard.m_finished ? raceClock( hard.m_time ).c_str() : "--", hard.m_out ? " DISQUALIFIED" : "", hard.m_warned ? " (warned)" : "" );
        v.fail( !easy.m_finished || easy.m_out, "speed skating taps: " + name + " a coarse player on easy does not finish", 0.0f );
        v.fail( !normal.m_finished || normal.m_out, "speed skating taps: " + name + " a coarse player on normal does not finish", 0.0f );
        const int lo = k.m_place == SP_MASS || k.m_place == SP_TEAM ? 3 : 5, hi = 12;
        v.fail( normal.m_rank < lo || normal.m_rank > hi, "speed skating taps: " + name + " a coarse player on normal is not mid-field (place)", static_cast<float>( normal.m_rank ) );
        // In a pack his place is the pack's, and in a team the third skater's (the team's chance), not his rhythm's alone.
        v.fail( !beat.m_finished || ( k.m_place != SP_MASS && k.m_place != SP_TEAM && beat.m_rank > 3 ), "speed skating taps: " + name + " a player on the beat is not near the top (place)", static_cast<float>( beat.m_rank ) );
        v.fail( k.m_place != SP_MASS && k.m_place != SP_TEAM && beat.m_finished && normal.m_finished && beat.m_rank >= normal.m_rank, "speed skating taps: " + name + " the rhythm does not pay", static_cast<float>( beat.m_rank ) );
        v.fail( idle.m_finished, "speed skating taps: " + name + " doing nothing finishes", idle.m_time );
        sloppyOut = sloppyOut || hard.m_out;
    }
    v.fail( !sloppyOut, "speed skating taps: a very sloppy player on the hard level is never disqualified", 0.0f );
}

/** @return how many places short track has: every venue with every distance (venue * distances + distance) */
int shortTrackInfoPlaces() { return static_cast<int>( shortSites().size() ) * ShortPlaces; }

/**
 * @param[in] place  a place
 * @return its own light (WeatherE): the classic night rink under floodlights, the other venues their own
 */
int shortTrackInfoLight( int place )
{
    const int         sites = static_cast<int>( shortSites().size() );
    const SkateSiteS &site = shortSites()[static_cast<size_t>( std::clamp( place / ShortPlaces, 0, sites - 1 ) )];
    return site.m_classic ? static_cast<int>( W_NIGHT ) : site.m_weather;
}

/**
 * @param[in] place  a place
 * @return the resort's name and nation for the chooser's column
 */
std::string shortTrackInfoResort( int place )
{
    return siteResortColumn( shortSites()[std::clamp( place / ShortPlaces, 0, static_cast<int>( shortSites().size() ) - 1 )] );
}

/**
 * @param[in] place  one of them
 * @return its name: the venue and the distance
 */
std::string shortTrackInfoPlaceName( int place )
{
    const SkateSiteS &site = shortSites()[std::clamp( place / ShortPlaces, 0, static_cast<int>( shortSites().size() ) - 1 )];
    return siteName( site ) + "  \xC2\xB7  " + ( place % ShortPlaces == 0 ? "500 m" : place % ShortPlaces == 1 ? "1000 m" : "1500 m" );
}

/** @return a place's venue alone */
std::string shortTrackInfoVenue( int place )
{
    return siteName( shortSites()[std::clamp( place / ShortPlaces, 0, static_cast<int>( shortSites().size() ) - 1 )] );
}

/** @return a place's distance alone */
std::string shortTrackInfoDistance( int place )
{
    return place % ShortPlaces == 0 ? "500 m" : place % ShortPlaces == 1 ? "1000 m" : "1500 m";
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> shortTrackInfoMake( SportContextS &c, int place )
{
    return std::make_unique<ShortTrack>( c, place );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  the distance
 * @return the menu's line on it
 */
std::string shortTrackInfoLine( const SettingsS &s, int place )
{
    const SkateSiteS &site = shortSites()[std::clamp( place / ShortPlaces, 0, static_cast<int>( shortSites().size() ) - 1 )];
    place %= ShortPlaces;
    std::string line;
    switch ( place )
    {
    case 0: line = L( "4\xC2\xBD Runden: Vorlauf, Viertel-, Halbfinale, Finale", "4\xC2\xBD laps: heats, quarter-, semi-final, final" ); break;
    case 1: line = L( "9 Runden: Vorlauf, Viertel-, Halbfinale, Finale", "9 laps: heats, quarter-, semi-final, final" ); break;
    default: line = L( "13\xC2\xBD Runden: Vorlauf, Halbfinale, Finale \xE2\x80\x93 taktisch", "13\xC2\xBD laps: heats, semi-final, final \xE2\x80\x93 tactical" ); break;
    }
    line += "  \xC2\xB7  " + skateSiteTag( site );
    const float best = s.best( "shorttrack", ShortTrack::recordKey( place, s.m_female ) ).m_time;
    if ( best > 0.0f ) line += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best " ) ) + raceClock( best );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the action's binding)
 * @return the menu's line on the controls
 */
std::string shortTrackHelp( bool gamepad, const SettingsS &s )
{
    return pushKeys( gamepad, 1, 0 ) + L( " im Wechsel antippen, wenn sich der Ring schlie\xC3\x9F" "t   \xC2\xB7   Ring zum \xC3\x9C" "berholen: die Aktionstaste   \xC2\xB7   ",
                                          " tapped in turn as the ring closes   \xC2\xB7   the ring to overtake: the action button   \xC2\xB7   " ) +
           holdKey( gamepad, s, 1, 0 ) + L( " halten: Sprint, in der Kurve die Hand aufs Eis   \xC2\xB7   vor dem Ziel: Kufe vor", " held: sprint, in curves the hand on the ice   \xC2\xB7   before the line: lunge" );
}

int g_tutorialMode = 0;   ///< see setSkatingTutorialMode()

/**
 * @brief Adds one step to a tutorial.
 * @param[in,out] tut   the tutorial
 * @param[in]     de    the text, German
 * @param[in]     en    ... English
 * @param[in]     show  the event that shows it
 * @param[in]     done  the event that completes it
 * @param[in]     in    the press that completes it
 * @param[in]     slow  the clock's speed while it is shown
 * @param[in]     time  seconds of a message
 */
void addStep( TutorialS &tut, const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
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
}

/** @brief The first steps of every skating tutorial: to the line, still until the gun, the taps on the ring. */
void startSteps( TutorialS &t )
{
    addStep( t, "{action}: an die Startlinie.", "{action}: to the start line.", "intro", "ready", TutInputE::ACTION, 1.0f, 0.0f );
    addStep( t, "Ruhig halten, bis der Schuss f\xC3\xA4llt. Wer vorher dr\xC3\xBC" "ckt, hat einen Fehlstart.", "Keep still until the gun. Pushing before it is a false start.", "ready", "gun",
             TutInputE::NONE, 1.0f, 0.0f );
    addStep( t, "Los! Tippe abwechselnd {left} und {right}, wenn sich der Ring am Symbol schlie\xC3\x9Ft. Ein kurzes Antippen gen\xC3\xBCgt.",
             "Go! Tap {left} and {right} in turn as the ring at the symbol closes. A short tap is enough.", "gun", "pushGood", TutInputE::NONE, 0.5f, 0.0f );
    addStep( t, "'Perfekt!' hei\xC3\x9Ft: genau im Takt. Zu fr\xC3\xBC" "h oder zu sp\xC3\xA4t kostet Tempo, zweimal dieselbe Seite rutscht weg.",
             "'Perfect!' means exactly on the beat. Early or late costs speed, the same side twice slips.", "", "", TutInputE::NONE, 1.0f, 6.0f );
}

/** @return the speed skating's "Erste Schritte": the start, the beat of the pushes, the curve, the lunge; for the mass start the overtake, for the team pursuit the lead change */
const TutorialS *skatingTutorial()
{
    static const TutorialS pairs = []
    {
        TutorialS t;
        t.m_nameDe = "Erste Schritte: Eisschnelllauf";
        t.m_nameEn = "First steps: speed skating";
        startSteps( t );
        addStep( t, "Weiter im Wechsel. Je schneller du wirst, desto k\xC3\xBCrzer wird der Takt.", "Keep alternating. The faster you get, the shorter the beat.", "", "curve", TutInputE::NONE, 1.0f, 0.0f );
        addStep( t, "Kurve: weiter im Takt tippen. Die Linie h\xC3\xA4lt der L\xC3\xA4ufer selbst, aus dem Takt wird er weit getragen.",
                 "Curve: keep tapping in rhythm. The skater holds the line himself, out of rhythm he is carried wide.", "curve", "", TutInputE::NONE, 1.0f, 6.0f );
        addStep( t, "Kurz vor dem Ziel: Kufe vor! {action} dr\xC3\xBC" "cken, sobald 'Jetzt' erscheint (auf Einsteiger macht er das von selbst).",
                 "Just before the line: blade forward! Press {action} as 'Now' shows (on beginner he does it by himself).", "lungeDue", "lunge", TutInputE::ACTION, 0.4f, 0.0f );
        addStep( t, "Im Ziel! Weiter geht es mit der n\xC3\xA4" "chsten Runde.", "Over the line! The next race follows.", "finish", "", TutInputE::NONE, 1.0f, 5.0f );
        return t;
    }();
    static const TutorialS mass = []
    {
        TutorialS t;
        t.m_nameDe = "Erste Schritte: Massenstart";
        t.m_nameEn = "First steps: mass start";
        startSteps( t );
        addStep( t, "Im Feld f\xC3\xA4hrst du im Windschatten des Vordermanns: das spart Kraft. Die Linie h\xC3\xA4lt der L\xC3\xA4ufer selbst, auch ohne Stick.",
                 "In the pack you ride in the slipstream of the one ahead: it saves strength. The skater keeps his line himself, no stick needed.", "", "", TutInputE::NONE, 1.0f, 7.0f );
        addStep( t, "Kommst du nicht vorbei? {action} dr\xC3\xBC" "cken, wenn sich der Ring schlie\xC3\x9Ft: der L\xC3\xA4ufer schert aus und zieht vorbei \xE2\x80\x93 gut getimt mit einem Schub.",
                 "Stuck behind? Press {action} as the ring closes: the skater swings out and goes past \xE2\x80\x93 well timed with a burst of power.", "passDue", "passed", TutInputE::NONE, 0.4f, 0.0f );
        addStep( t, "Vorbei! Nach Runde 4, 8 und 12 gibt es Sprintpunkte, am Ende z\xC3\xA4hlt der Schlusssprint. Viel Erfolg!",
                 "Past! Sprint points after laps 4, 8 and 12, and the final sprint counts at the end. Good luck!", "", "", TutInputE::NONE, 1.0f, 7.0f );
        return t;
    }();
    static const TutorialS team = []
    {
        TutorialS t;
        t.m_nameDe = "Erste Schritte: Teamverfolgung";
        t.m_nameEn = "First steps: team pursuit";
        startSteps( t );
        addStep( t, "Du f\xC3\xBChrst dein Team: die zwei anderen fahren im Windschatten hinter dir. Weiter im Takt, auch in den Kurven.",
                 "You lead your team: the other two ride in your slipstream. Keep the rhythm, in the curves too.", "", "", TutInputE::NONE, 1.0f, 7.0f );
        addStep( t, "Nach etwa einer Runde ruft das Team den Wechsel: {action} dr\xC3\xBC" "cken, wenn sich der Ring schlie\xC3\x9Ft \xE2\x80\x93 du scherst aus, f\xC3\xA4llst nach hinten und der Zweite f\xC3\xBChrt.",
                 "After about a lap the team calls the change: press {action} as the ring closes \xE2\x80\x93 you swing out, drop back and the second one leads.", "swingDue", "swung", TutInputE::NONE, 0.4f, 0.0f );
        addStep( t, "Jetzt im Windschatten: weniger Kraft. Gleich f\xC3\xBChrst du wieder. Im Ziel z\xC3\xA4hlt der Dritte deines Teams \xE2\x80\x93 bleib dran!",
                 "Now in the slipstream: less effort. You lead again soon. At the line the third of your team counts \xE2\x80\x93 stay with them!", "", "", TutInputE::NONE, 1.0f, 8.0f );
        return t;
    }();
    return g_tutorialMode == 2 ? &team : g_tutorialMode == 1 ? &mass : &pairs;
}

/** @return short track's "Erste Schritte": the taps, the hand on the ice, the overtake, the lunge */
const TutorialS *shortTrackTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Shorttrack";
        tut.m_nameEn = "First steps: short track";
        startSteps( tut );
        addStep( tut, "Im Pulk h\xC3\xA4lt der L\xC3\xA4ufer seine Linie selbst, dicht hinter dem Vordermann im Windschatten. Weiter im Takt.",
                 "In the pack the skater keeps his line himself, close behind the one ahead in the slipstream. Keep the rhythm.", "", "", TutInputE::NONE, 1.0f, 6.0f );
        addStep( tut, "Kurve: {action} halten \xE2\x80\x93 die Hand aufs Eis, enger und schneller. Ohne sie rutscht er bei Tempo hinaus (auf Einsteiger geht die Hand von selbst runter).",
                 "Curve: hold {action} \xE2\x80\x93 the hand on the ice, tighter and faster. Without it he slides out at speed (on beginner the hand goes down by itself).", "curve", "hand", TutInputE::NONE, 0.6f, 0.0f );
        addStep( tut, "Vor dir ist einer langsamer? {action} dr\xC3\xBC" "cken, wenn sich der Ring schlie\xC3\x9Ft: der L\xC3\xA4ufer schert aus und zieht vorbei. Nicht in andere hineinziehen \xE2\x80\x93 das gibt eine Strafe.",
                 "Somebody slower ahead? Press {action} as the ring closes: the skater swings out and goes past. Never cut into others \xE2\x80\x93 that is a penalty.", "passDue", "passed", TutInputE::NONE, 0.4f, 0.0f );
        addStep( tut, "Kurz vor dem Ziel: Kufe vor! {action} dr\xC3\xBC" "cken, sobald 'Jetzt' erscheint (auf Einsteiger macht er das von selbst).",
                 "Just before the line: blade forward! Press {action} as 'Now' shows (on beginner he does it by himself).", "lungeDue", "lunge", TutInputE::ACTION, 0.4f, 0.0f );
        addStep( tut, "Im Ziel! Die Ersten des Laufs kommen weiter.", "Over the line! The first of the heat go on.", "finish", "", TutInputE::NONE, 1.0f, 5.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

void setSkatingTutorialMode( int mode )
{
    g_tutorialMode = mode;
}

const SportInfoS &speedSkatingInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SPEEDSKATE;
        i.m_nameDe = "Eisschnelllauf";
        i.m_nameEn = "Speed skating";
        i.m_placeCount = speedSkatingInfoPlaces;
        i.m_placeName = speedSkatingInfoPlaceName;
        i.m_placeResort = speedSkatingInfoResort;
        i.m_placeSub = SpeedPlaces;
        i.m_placeVenue = speedSkatingInfoVenue;
        i.m_placeSubName = speedSkatingInfoDistance;
        i.m_placeDe = "Eisbahn und Strecke";
        i.m_placeEn = "Rink and distance";
        i.m_make = speedSkatingInfoMake;
        i.m_info = speedSkatingInfoLine;
        i.m_help = skatingHelp;
        i.m_suite = "skating";
        i.m_check = speedSkatingCheck;
        i.m_tutorial = skatingTutorial;
        i.m_placeLight = speedSkatingLight;
        i.m_placeIndoor = speedSkatingIndoor;
        return i;
    }();
    return info;
}

const SportInfoS &shortTrackInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SHORTTRACK;
        i.m_nameDe = "Shorttrack";
        i.m_nameEn = "Short track";
        i.m_placeCount = shortTrackInfoPlaces;
        i.m_placeName = shortTrackInfoPlaceName;
        i.m_placeResort = shortTrackInfoResort;
        i.m_placeSub = ShortPlaces;
        i.m_placeVenue = shortTrackInfoVenue;
        i.m_placeSubName = shortTrackInfoDistance;
        i.m_placeDe = "Eisbahn und Strecke";
        i.m_placeEn = "Rink and distance";
        i.m_make = shortTrackInfoMake;
        i.m_info = shortTrackInfoLine;
        i.m_help = shortTrackHelp;
        i.m_suite = "skating";
        i.m_check = ShortTrack::check;
        i.m_tutorial = shortTrackTutorial;
        i.m_placeLight = shortTrackInfoLight;
        i.m_placeIndoor = shortTrackIndoor;
        return i;
    }();
    return info;
}

}   // namespace coldgold
