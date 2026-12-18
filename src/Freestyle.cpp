/**
 * @file Freestyle.cpp
 * @brief Freestyle skiing: aerials and moguls in the menu, and their checks.
 * @author Rene Weller
 */
#include "Freestyle.h"

#include "Aerials.h"
#include "Lang.h"
#include "Moguls.h"
#include "Resort.h"

#include <cstdio>

namespace coldgold
{

namespace
{

/**
 * @param[in] place  a venue
 * @return its name
 */
std::string aerialsInfoPlaceName( int place ) { return aerialPlaceName( place ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> aerialsInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Aerials>( c, place );
}

/**
 * @param[in] place  a venue
 * @return its resort and nation for the picker
 */
std::string aerialsInfoResort( int place )
{
    const ResortS &r = resortByKey( aerialSites()[std::clamp( place, 0, aerialPlaces() - 1 )].m_resort );
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

/**
 * @param[in] place  a venue
 * @return its own light (WeatherE)
 */
int aerialsInfoLight( int place )
{
    return static_cast<int>( aerialSites()[std::clamp( place, 0, aerialPlaces() - 1 )].m_light );
}

/**
 * @param[in] s      the settings (the record)
 * @param[in] place  the venue
 * @return the menu's line on it
 */
std::string aerialsInfoLine( const SettingsS &s, int place )
{
    const AerialSiteS &site = aerialSites()[std::clamp( place, 0, aerialPlaces() - 1 )];
    const RecordS      rec = s.best( "aerials", aerialPlaceName( place ) );
    std::string        line = std::string( site.note() ) + L( " \xC2\xB7 drei Kicker \xC2\xB7 Quali, Finale 1 und 2", " \xC2\xB7 three kickers \xC2\xB7 qualification, finals 1 and 2" );
    if ( rec.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 Rekord ", " \xC2\xB7 record " ) ) + number( rec.m_points, 2 );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string aerialsInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s ), second = secondName( gamepad, s );
    (void)second;
    return std::string( L( "vor dem Sprung: den Trick w\xC3\xA4hlen \xC2\xB7 ", "before the jump: pick the trick \xC2\xB7 " ) ) + act +
           L( " am ersten Ring dr\xC3\xBC" "cken: Absprung \xC2\xB7 gedr\xC3\xBC" "ckt halten: Schrauben \xC2\xB7 ", " at the first ring: take-off \xC2\xB7 held: twists \xC2\xB7 " ) + act +
           L( " am zweiten Ring: Landung \xC3\xB6" "ffnen", " at the second ring: open up for the landing" );
}

/**
 * @brief The aerials' checks: the DD table, the judges' sum, the flip's integration, the computer landing every trick.
 * @param[in,out] v  the verdict
 */
void checkAerials( VerdictS &v )
{
    std::printf( "\nAerials\n" );
    // The DD table: within the FIS range, the known ones where the FIS has them.
    const auto &tricks = aerialTricks();
    for ( const AerialTrickS &t : tricks )
    {
        const float dd = trickDD( t );
        std::printf( "  %-6s %-28s DD %.3f\n", trickCode( t ).c_str(), trickName( t ).c_str(), dd );
        v.fail( dd < 1.9f || dd > 5.2f, "aerials: a DD out of range (" + trickCode( t ) + ")", dd );
    }
    // Every trick of the game against the FIS chart of 23 June 2023 (men, women).
    static const struct
    {
        const char *m_code;
        float       m_men, m_women;
    } fis[] = { { "bL", 2.050f, 2.050f },   { "bF", 2.300f, 2.300f },    { "bdF", 2.900f, 2.900f },   { "bLT", 2.600f, 2.600f },
                { "bLF", 2.900f, 2.900f },  { "bFF", 3.150f, 3.150f },   { "bFdF", 3.525f, 3.525f },  { "bLTF", 3.500f, 3.710f },
                { "bLFF", 3.800f, 4.028f }, { "bFFF", 4.050f, 4.293f },  { "bFdFF", 4.425f, 4.690f } };
    for ( const AerialTrickS &t : tricks )
    {
        bool known = false;
        for ( const auto &r : fis )
            if ( trickCode( t ) == r.m_code )
            {
                known = true;
                v.fail( std::fabs( trickDD( t, false ) - r.m_men ) > 0.0005f || std::fabs( trickDD( t, true ) - r.m_women ) > 0.0005f,
                        "aerials: the DD of " + trickCode( t ) + " is not the FIS table's", trickDD( t ) );
            }
        v.fail( !known, "aerials: a trick that is not in the FIS table (" + trickCode( t ) + ")", 0.0f );
    }
    v.fail( trickCode( tricks[7] ) != "bLTF", "aerials: lay-tuck-full is not called bLTF", 0.0f );
    // The judges: the highest and the lowest of five struck, the middle three times the DD.
    AerialScoreS s;
    const float  totals[5] = { 8.0f, 9.5f, 7.0f, 8.5f, 9.0f };
    for ( int j = 0; j < 5; ++j )
    {
        s.m_marks[j].m_air = totals[j] * 0.2f;
        s.m_marks[j].m_form = totals[j] * 0.5f;
        s.m_marks[j].m_landing = totals[j] * 0.3f;
    }
    s.m_dd = 4.425f;
    scoreAerial( s );
    std::printf( "  judges 8.0 9.5 7.0 8.5 9.0 x DD 4.425: sum %.2f, points %.3f (struck %d and %d)\n", s.m_sum, s.m_points, s.m_high + 1,
                 s.m_low + 1 );
    v.fail( std::fabs( s.m_sum - 25.5f ) > 0.01f || std::fabs( s.m_points - 112.8375f ) > 0.01f, "aerials: the judges' sum is wrong", s.m_points );
    v.fail( s.m_high != 1 || s.m_low != 2, "aerials: the wrong marks struck", static_cast<float>( s.m_high * 10 + s.m_low ) );
    // The flip: held for a time it turns as fast as the shape allows (less its quick start), let go it slows.
    const KickerS &k3 = kickerFor( 3 );
    const float    rate = flipRate( k3.m_spin, ShapeE::LAYOUT );
    const float    held = Aerials::rotationOf( k3.m_spin, ShapeE::LAYOUT, 2.0f, 0.0f );
    const float    lag = ( rate - OpenRate ) / 9.0f;
    std::printf( "  layout held 2.0 s on the triple kicker: %.1f degrees (%.2f turns; rate %.0f deg/s, start lag %.1f deg)\n", held,
                 held / 360.0f, rate, lag );
    v.fail( std::fabs( held - ( rate * 2.0f - lag ) ) > 6.0f, "aerials: a held layout flip turns wrongly", held );
    const float tuck = Aerials::rotationOf( k3.m_spin, ShapeE::TUCK, 1.0f, 0.0f );
    v.fail( tuck < 1.5f * Aerials::rotationOf( k3.m_spin, ShapeE::LAYOUT, 1.0f, 0.0f ), "aerials: the tuck turns no faster than the layout", tuck );
    const float after =
        Aerials::rotationOf( k3.m_spin, ShapeE::LAYOUT, 1.0f, 1.0f ) - Aerials::rotationOf( k3.m_spin, ShapeE::LAYOUT, 1.0f, 0.0f );
    std::printf( "  let go after 1.0 s: %.1f degrees more in the next second\n", after );
    v.fail( after > 60.0f || after < OpenRate * 0.9f, "aerials: the open body turns on wrongly", after );
    // The computer lands every trick (the demo's timing).
    int landed = 0;
    for ( size_t i = 0; i < tricks.size(); ++i )
    {
        const AerialJumpS  j = Aerials::simulate( tricks[i], 1.0f, 100u + static_cast<unsigned>( i ) );
        Rng                rng( 5u + static_cast<unsigned>( i ) );
        const AerialScoreS sc = judgeAerial( j, j.m_done.m_flips > 0 ? trickDD( j.m_done ) : 1.0f, rng );
        const bool ok = j.m_landed && !j.m_hand && trickCode( j.m_done ) == trickCode( tricks[i] ) && std::fabs( j.m_landError ) < 10.0f;
        landed += ok;
        std::printf( "  %-6s flown %-6s air %.2f s  height %4.1f m  pop %.2f  landing %+5.1f  twist %+5.1f  balance %.2f  open %.2f s"
                     "  -> %.1f x %.3f = %.2f%s\n",
                     trickCode( tricks[i] ).c_str(), trickCode( j.m_done ).c_str(), j.m_airTime, j.m_height, j.m_pop, j.m_landError,
                     j.m_twistError, j.m_balanceMax, j.m_openLead, sc.m_sum, sc.m_dd, sc.m_points, ok ? "" : "  !!" );
        v.fail( !ok, "aerials: the computer did not land " + trickCode( tricks[i] ), j.m_landError );
    }
    std::printf( "  the computer landed %d of %d tricks\n", landed, static_cast<int>( tricks.size() ) );
    // The landing drill: opening up at the right moment is perfect; a quarter of a second late or never is not.
    const DrillTryS right = Aerials::simulateDrill( 0.0f ), late = Aerials::simulateDrill( 0.25f ), never = Aerials::simulateDrill( -2.0f );
    std::printf( "  landing drill: on time: %s | 0.25 s late: %s | never: %s\n", right.m_text.c_str(), late.m_text.c_str(), never.m_text.c_str() );
    v.fail( !right.m_perfect, "aerials drill: opening up on time is not perfect", right.m_value );
    checkAerialsHuman( v );   // every venue, a coarse human, a player who does nothing
    v.fail( late.m_perfect || late.m_value < 12.0f, "aerials drill: opening up late is not told", late.m_value );
    v.fail( never.m_perfect || never.m_value < 40.0f || never.m_quality > 0.05f, "aerials drill: never opening up does not score badly", never.m_value );
}

/**
 * @param[in] place  a course
 * @return its name
 */
std::string mogulsInfoPlaceName( int place ) { return mogulCourses()[std::clamp( place, 0, mogulPlaces() - 1 )].m_name; }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> mogulsInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Moguls>( c, place );
}

/**
 * @param[in] place  a course
 * @return its resort and nation for the picker
 */
std::string mogulsInfoResort( int place )
{
    const ResortS &r = resortByKey( mogulCourses()[std::clamp( place, 0, mogulPlaces() - 1 )].m_resort );
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

/**
 * @param[in] place  a course
 * @return its own light (WeatherE)
 */
int mogulsInfoLight( int place )
{
    return static_cast<int>( mogulCourses()[std::clamp( place, 0, mogulPlaces() - 1 )].m_light );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  the course
 * @return the menu's line on it
 */
std::string mogulsInfoLine( const SettingsS &s, int place )
{
    const MogulCourseS &m = mogulCourses()[std::clamp( place, 0, mogulPlaces() - 1 )];
    const RecordS       rec = s.best( "moguls", m.m_name );
    std::string         line = std::string( L( m.m_noteDe, m.m_noteEn ) ) + L( " \xC2\xB7 zwei Schanzen \xC2\xB7 Quali, drei Finals",
                                                                           " \xC2\xB7 two air jumps \xC2\xB7 qualification, three finals" );
    if ( rec.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 Rekord ", " \xC2\xB7 record " ) ) + number( rec.m_points, 2 );
    if ( rec.m_time > 0.0f ) line += " \xC2\xB7 " + raceClock( rec.m_time ) + " s";
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string mogulsInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return std::string( L( "vor dem Lauf: das Sprungpaar w\xC3\xA4hlen \xC2\xB7 ", "before the run: pick the pair of jumps \xC2\xB7 " ) ) + act +
           L( " am Ring tippen, alle zwei Buckel: die Knie im Takt \xC2\xB7 Ring an der Kante: Absprung \xC2\xB7 Ring in der Luft: Landung",
              " at the ring, every two bumps: knees in the beat \xC2\xB7 ring at the lip: take-off \xC2\xB7 ring in the air: landing" );
}

/**
 * @brief The moguls' checks: the courses' lengths and slopes, the bumps' spacing, the scoring, the computer's run.
 * @param[in,out] v  the verdict
 */
void checkMoguls( VerdictS &v )
{
    std::printf( "\nMoguls\n" );
    // The scoring: five turn judges (middle three), two air judges times the DD, the time against the pace.
    MogulScoreS s;
    const float marks[5] = { 17.0f, 18.5f, 16.0f, 17.5f, 18.0f };
    for ( int j = 0; j < 5; ++j ) s.m_turnMarks[j] = marks[j];
    s.m_trick[0] = MogulTrickE::CORK;
    s.m_trick[1] = MogulTrickE::BACK_FULL;
    s.m_airMarks[0][0] = 8.0f, s.m_airMarks[1][0] = 9.0f, s.m_airMarks[0][1] = 8.4f, s.m_airMarks[1][1] = 8.6f;
    s.m_timePoints = mogulTimePoints( 24.0f, 25.0f );
    scoreMoguls( s );
    const float air = 8.5f * mogulTrickDD( MogulTrickE::CORK ) + 8.5f * mogulTrickDD( MogulTrickE::BACK_FULL );
    std::printf( "  turns 17.0 18.5 16.0 17.5 18.0 -> %.1f, air %.3f, time 24.0 s on a pace of 25.0 -> %.2f, total %.3f\n", s.m_turns, s.m_air,
                 s.m_timePoints, s.m_total );
    v.fail( std::fabs( s.m_turns - 52.5f ) > 0.01f, "moguls: the turns' sum is wrong", s.m_turns );
    v.fail( std::fabs( s.m_air - air ) > 0.01f, "moguls: the airs' sum is wrong", s.m_air );
    v.fail( std::fabs( s.m_timePoints - 17.5f ) > 0.01f, "moguls: the time's points are wrong", s.m_timePoints );
    v.fail( mogulTimePoints( 10.0f, 25.0f ) != 20.0f || mogulTimePoints( 60.0f, 25.0f ) != 0.0f, "moguls: the time's points leave 0 .. 20", 0.0f );
    v.fail( std::fabs( s.m_total - ( 52.5f + air + 17.5f ) ) > 0.01f, "moguls: the total is wrong", s.m_total );
    // Every course: its length and slope, the bumps' spacing, the computer's run in the time of the best.
    for ( int i = 0; i < mogulPlaces(); ++i )
    {
        const MogulCourseS &c = mogulCourses()[i];
        v.fail( c.m_length < 220.0f || c.m_length > 280.0f, std::string( "moguls: a course's length is out of range: " ) + c.m_name, c.m_length );
        v.fail( c.m_slope < 24.0f || c.m_slope > 31.0f, std::string( "moguls: a course's slope is out of range: " ) + c.m_name, c.m_slope );
        const MogulRunS r = Moguls::simulate( i, 7u + static_cast<unsigned>( i ) );
        Rng             rng( 3u + static_cast<unsigned>( i ) );
        const float     pace = c.m_length * MogulPacePerMetre + 1.5f;
        const MogulScoreS sc = judgeMoguls( r, pace, rng );
        std::printf( "  %-12s %3.0f m %4.1f deg: %s in %.2f s, %d bumps (%.2f m apart), rhythm %.2f, hips %.2f m/s, line %.2f m, "
                     "%d bucks, %d errors, %d falls\n",
                     c.m_name, c.m_length, c.m_slope, r.m_finished ? "finished" : "NOT finished", r.m_time, r.m_bumps,
                     r.m_bumps > 0 ? ( c.m_length - 40.0f ) / r.m_bumps : 0.0f, r.m_rhythm, r.m_quiet, r.m_line, r.m_bucks, r.m_stumbles, r.m_falls );
        for ( int k = 0; k < 2; ++k )
            std::printf( "    jump %d: %-10s air %.2f s, pop %.2f, missing %.0f deg%s\n", k + 1, mogulTrickName( r.m_trick[k] ), r.m_airTime[k], r.m_pop[k],
                         r.m_landError[k], r.m_airFall[k] ? ", FELL" : "" );
        std::printf( "    turns %.1f + air %.2f + time %.2f = %.2f\n", sc.m_turns, sc.m_air, sc.m_timePoints, sc.m_total );
        v.fail( !r.m_finished, std::string( "moguls: the computer did not finish " ) + c.m_name, r.m_time );
        v.fail( r.m_time < 22.0f || r.m_time > 30.0f, std::string( "moguls: the computer's time is not 22 .. 30 s on " ) + c.m_name, r.m_time );
        v.fail( r.m_falls > 0 || r.m_stumbles > 0, std::string( "moguls: the computer fell or stumbled on " ) + c.m_name,
                static_cast<float>( r.m_falls + r.m_stumbles ) );
        v.fail( r.m_trick[0] != MogulTrickE::CORK || r.m_trick[1] != MogulTrickE::BACK_FULL || r.m_landError[0] > 15.0f || r.m_landError[1] > 15.0f,
                std::string( "moguls: the computer did not land its jumps on " ) + c.m_name, r.m_landError[0] + r.m_landError[1] );
        v.fail( r.m_rhythm < 0.85f, std::string( "moguls: the computer is out of the beat on " ) + c.m_name, r.m_rhythm );
        v.fail( sc.m_total < 70.0f, std::string( "moguls: the computer's run scores too little on " ) + c.m_name, sc.m_total );
        // The beat matters: the knees a little late or early on every bump cost the turns' marks.
        if ( i == 0 )
            for ( float lag : { -0.06f, 0.06f, 0.12f } )
            {
                const MogulRunS   off = Moguls::simulate( i, 11u, lag );
                Rng               r2( 3u );
                const MogulScoreS so = judgeMoguls( off, pace, r2 );
                std::printf( "    the knees %+.2f s off the beat: rhythm %.2f, hips %.2f m/s, %d bucks, %d errors -> turns %.1f\n", lag, off.m_rhythm,
                             off.m_quiet, off.m_bucks, off.m_stumbles, so.m_turns );
                v.fail( so.m_turns > sc.m_turns - 5.0f, "moguls: being off the beat costs too little", so.m_turns );
            }
    }
    checkMogulsHuman( v );   // every course, a coarse human, a player who does nothing
    // The drill's section: knees on the beat is perfect on every course; late knees and knees never up are not.
    for ( int i = 0; i < mogulPlaces(); ++i )
    {
        const DrillTryS right = Moguls::simulateDrill( i, 0.0f, false ), late = Moguls::simulateDrill( i, 0.12f, false ),
                        idle = Moguls::simulateDrill( i, 0.0f, true );
        std::printf( "  %-12s drill: on the beat: %s | 0.12 s late: %s | idle: %s\n", mogulCourses()[i].m_name, right.m_text.c_str(),
                     late.m_text.c_str(), idle.m_text.c_str() );
        v.fail( !right.m_perfect, "moguls drill: knees on the beat are not perfect", right.m_value );
        v.fail( late.m_perfect, "moguls drill: knees late are perfect", late.m_value );
        v.fail( idle.m_perfect || idle.m_quality > 0.25f, "moguls drill: knees never up do not score badly", idle.m_value );
    }
}

}   // namespace

const SportInfoS &aerialsInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_AERIALS;
        i.m_nameDe = "Aerials";
        i.m_nameEn = "Aerials";
        i.m_placeDe = "Ort";
        i.m_placeEn = "Venue";
        i.m_placeCount = aerialPlaces;
        i.m_placeName = aerialsInfoPlaceName;
        i.m_make = aerialsInfoMake;
        i.m_info = aerialsInfoLine;
        i.m_help = aerialsInfoHelp;
        i.m_suite = "freestyle";
        i.m_check = checkAerials;
        i.m_placeResort = aerialsInfoResort;
        i.m_tutorial = aerialsTutorial;
        i.m_placeLight = aerialsInfoLight;
        return i;
    }();
    return info;
}

const SportInfoS &mogulsInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_MOGULS;
        i.m_nameDe = "Buckelpiste";
        i.m_nameEn = "Moguls";
        i.m_placeDe = "Piste";
        i.m_placeEn = "Course";
        i.m_placeCount = mogulPlaces;
        i.m_placeName = mogulsInfoPlaceName;
        i.m_make = mogulsInfoMake;
        i.m_info = mogulsInfoLine;
        i.m_help = mogulsInfoHelp;
        i.m_suite = "freestyle";
        i.m_check = checkMoguls;
        i.m_placeResort = mogulsInfoResort;
        i.m_tutorial = mogulsTutorial;
        i.m_placeLight = mogulsInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
