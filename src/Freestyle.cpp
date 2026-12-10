/**
 * @file Freestyle.cpp
 * @brief Freestyle skiing: aerials and moguls in the menu, and their checks.
 * @author Rene Weller
 */
#include "Freestyle.h"

#include "Aerials.h"
#include "Lang.h"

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
 * @param[in] s      the settings (the record)
 * @param[in] place  the venue
 * @return the menu's line on it
 */
std::string aerialsInfoLine( const SettingsS &s, int place )
{
    const RecordS     rec = s.best( "aerials", aerialPlaceName( place ) );
    const std::string light = aerialPlaceLight( place ) == W_NIGHT ? L( "Flutlicht", "floodlights" ) : weatherName( aerialPlaceLight( place ) );
    std::string       line = light + L( " \xC2\xB7 drei Kicker, 37\xC2\xB0 Landehang \xC2\xB7 Quali, Finale 1 und 2",
                                        " \xC2\xB7 three kickers, 37\xC2\xB0 landing hill \xC2\xB7 qualification, finals 1 and 2" );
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
    return act + L( ": Absprung an der Kante \xC2\xB7 Stick zur\xC3\xBC" "ck halten: Salto \xC2\xB7 zur Seite tippen: Schraube \xC2\xB7 ",
                    ": pop at the lip \xC2\xB7 stick back held: flip \xC2\xB7 flick sideways: twist \xC2\xB7 " ) +
           act + "/" + second + L( " halten: Hocke/Hecht \xC2\xB7 loslassen: \xC3\xB6" "ffnen", " held: tuck/pike \xC2\xB7 let go: open up" );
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
    v.fail( std::fabs( trickDD( tricks[9] ) - 4.425f ) > 0.001f, "aerials: full-full-full is not 4.425", trickDD( tricks[9] ) );
    v.fail( std::fabs( trickDD( tricks[10] ) - 4.900f ) > 0.001f, "aerials: full-double full-full is not 4.900", trickDD( tricks[10] ) );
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
}

/** @return how many places moguls has */
int mogulsInfoPlaces() { return 1; }

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string mogulsInfoPlaceName( int place ) { return std::to_string( place + 1 ); }

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> mogulsInfoMake( SportContextS &c, int place )
{
    ( void )place;
    return makePlaceholder( c, "Buckelpiste", "Moguls" );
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
        i.m_placeCount = mogulsInfoPlaces;
        i.m_placeName = mogulsInfoPlaceName;
        i.m_make = mogulsInfoMake;
        return i;
    }();
    return info;
}

}   // namespace coldgold
