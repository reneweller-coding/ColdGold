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
#include "SpeedSkating.h"

#include <cmath>
#include <cstdio>

namespace coldgold
{

namespace
{

/** @return how many places speed skating has: its distances */
int speedSkatingInfoPlaces() { return SpeedPlaces; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string speedSkatingInfoPlaceName( int place )
{
    switch ( place )
    {
    case SP_500: return "500 m";
    case SP_1000: return "1000 m";
    case SP_1500: return "1500 m";
    case SP_LONG: return L( "5000 m \xC2\xB7 Frauen 3000 m", "5000 m \xC2\xB7 women 3000 m" );
    default: return L( "Massenstart", "Mass start" );
    }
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
    const bool  female = s.m_female;
    std::string line;
    switch ( place )
    {
    case SP_500: line = L( "Gerade und eine Runde, im Paar \xC2\xB7 Flutlicht", "A straight and a lap, in pairs \xC2\xB7 floodlights" ); break;
    case SP_1000: line = L( "2\xC2\xBD Runden im Paar, versetzter Start \xC2\xB7 Sonne", "2\xC2\xBD laps in pairs, staggered start \xC2\xB7 sunshine" ); break;
    case SP_1500: line = L( "3\xC2\xBE Runden im Paar \xC2\xB7 Abendsonne", "3\xC2\xBE laps in pairs \xC2\xB7 evening sun" ); break;
    case SP_LONG:
        line = female ? L( "Frauen 3000 m: 7\xC2\xBD Runden im Paar \xE2\x80\x93 die Kraft einteilen", "Women's 3000 m: 7\xC2\xBD laps in pairs \xE2\x80\x93 pace yourself" )
                      : L( "5000 m: 12\xC2\xBD Runden im Paar \xE2\x80\x93 die Kraft einteilen", "5000 m: 12\xC2\xBD laps in pairs \xE2\x80\x93 pace yourself" );
        break;
    default: line = L( "16 Runden im Feld, Sprintpunkte nach Runde 4, 8, 12 \xC2\xB7 Flutlicht", "16 laps in a pack, sprint points after laps 4, 8, 12 \xC2\xB7 floodlights" ); break;
    }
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
    return pushKeys( gamepad, 1, 0 ) + L( " im Wechsel: abdr\xC3\xBC" "cken (im Takt)   \xC2\xB7   ", " in turn: push (on the beat)   \xC2\xB7   " ) + steerKeys( gamepad, 1, 0 ) +
           L( ": Kurve   \xC2\xB7   ", ": curves   \xC2\xB7   " ) + holdKey( gamepad, s, 1, 0 ) +
           L( " halten: H\xC3\xA4nde auf den R\xC3\xBC" "cken, vor dem Ziel dr\xC3\xBC" "cken: Kufe vor", " held: hands on the back, pressed at the line: lunge" );
}

/**
 * @brief Speed skating's checks: every distance's computer times, laps, lane changes and starts; the mass start.
 * @param[in,out] v  the verdict
 */
void speedSkatingCheck( VerdictS &v )
{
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
    // The start drill: pushes exactly on the beat are perfect and quicker over the first hundred metres than pushes a
    // third of a beat late; no push at all does not get there.
    const DrillTryS right = SpeedSkating::simulateDrill( 0.0f ), late = SpeedSkating::simulateDrill( 0.35f ), none = SpeedSkating::simulateDrill( -2.0f );
    std::printf( "start drill: on the beat %s | a third late %s | no push %s\n", right.m_text.c_str(), late.m_text.c_str(), none.m_text.c_str() );
    v.fail( !right.m_perfect, "speed skating drill: pushes on the beat are not perfect", right.m_value );
    v.fail( late.m_perfect || late.m_value < right.m_value + 0.1f, "speed skating drill: late pushes are not slower and not told", late.m_value );
    v.fail( none.m_perfect || none.m_value < SkateDrillLimit - 0.01f || none.m_quality > 0.05f, "speed skating drill: no push does not score badly", none.m_value );
}

/** @return how many places short track has: its distances */
int shortTrackInfoPlaces() { return ShortPlaces; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string shortTrackInfoPlaceName( int place )
{
    switch ( place )
    {
    case 0: return "500 m";
    case 1: return "1000 m";
    default: return "1500 m";
    }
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
    std::string line;
    switch ( place )
    {
    case 0: line = L( "4\xC2\xBD Runden: Vorlauf, Viertel-, Halbfinale, Finale \xC2\xB7 Eisbahn bei Nacht", "4\xC2\xBD laps: heats, quarter-, semi-final, final \xC2\xB7 rink at night" ); break;
    case 1: line = L( "9 Runden: Vorlauf, Viertel-, Halbfinale, Finale", "9 laps: heats, quarter-, semi-final, final" ); break;
    default: line = L( "13\xC2\xBD Runden: Vorlauf, Halbfinale, Finale \xE2\x80\x93 taktisch", "13\xC2\xBD laps: heats, semi-final, final \xE2\x80\x93 tactical" ); break;
    }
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
    return pushKeys( gamepad, 1, 0 ) + L( " im Wechsel: abdr\xC3\xBC" "cken   \xC2\xB7   Stick: Linie, \xC3\xBC" "berholen   \xC2\xB7   ",
                                          " in turn: push   \xC2\xB7   stick: line, overtaking   \xC2\xB7   " ) +
           holdKey( gamepad, s, 1, 0 ) + L( " halten: in der Kurve die Hand aufs Eis, vor dem Ziel dr\xC3\xBC" "cken: Kufe vor", " held: the hand on the ice in curves, pressed at the line: lunge" );
}

}   // namespace

const SportInfoS &speedSkatingInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SPEEDSKATE;
        i.m_nameDe = "Eisschnelllauf";
        i.m_nameEn = "Speed skating";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Distance";
        i.m_placeCount = speedSkatingInfoPlaces;
        i.m_placeName = speedSkatingInfoPlaceName;
        i.m_make = speedSkatingInfoMake;
        i.m_info = speedSkatingInfoLine;
        i.m_help = skatingHelp;
        i.m_suite = "skating";
        i.m_check = speedSkatingCheck;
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
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Distance";
        i.m_placeCount = shortTrackInfoPlaces;
        i.m_placeName = shortTrackInfoPlaceName;
        i.m_make = shortTrackInfoMake;
        i.m_info = shortTrackInfoLine;
        i.m_help = shortTrackHelp;
        i.m_suite = "skating";
        i.m_check = ShortTrack::check;
        return i;
    }();
    return info;
}

}   // namespace coldgold
