/**
 * @file TechCheck.cpp
 * @brief The checks of the test tools (part of `--sim --check --suite core`): the battery estimate, the frame rate caps
 *        and the random player of `--fuzz`.
 * @author Rene Weller
 */
#include "Battery.h"
#include "Config.h"
#include "FramePace.h"
#include "Fuzz.h"
#include "SportRegistry.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace coldgold
{

namespace
{

/**
 * @param[in] dir    a folder
 * @param[in] name   a file
 * @param[in] text   its content
 */
void put( const std::filesystem::path &dir, const char *name, const std::string &text )
{
    std::ofstream( dir / name ) << text << "\n";
}

/** @brief The battery files of the Deck, read from a folder made here, and the estimate made of them. */
void checkBattery( VerdictS &v )
{
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "coldgold_battery_check";
    std::filesystem::create_directories( dir );
    put( dir, "energy_now", "30000000" );   // 30 Wh
    put( dir, "power_now", "10000000" );    // 10 W
    put( dir, "capacity", "55" );
    put( dir, "status", "Discharging" );
    BatteryReadingS r = readBattery( dir.string() );
    v.fail( !r.m_present || !r.m_discharging || std::fabs( r.m_energyWh - 30.0f ) > 1e-3f || std::fabs( r.m_powerW - 10.0f ) > 1e-3f || r.m_percent != 55,
            "battery: the files are not read", r.m_energyWh );
    Battery b;
    b.feed( r );
    v.fail( !b.known() || std::fabs( b.hoursLeft() - 3.0f ) > 0.01f, "battery: 30 Wh at 10 W are not three hours", b.hoursLeft() );
    v.fail( batteryHoursText( 2.0f + 40.0f / 60.0f ) != "2:40 h", "battery: the time's text", 0.0f );
    // The drain is smoothed: a jump to 20 W moves the estimate only part of the way.
    r.m_powerW = 20.0f;
    b.feed( r );
    v.fail( b.hoursLeft() > 2.9f || b.hoursLeft() < 1.6f, "battery: the drain is not smoothed", b.hoursLeft() );
    // Charging, a missing file and a drain of nothing: no estimate (and nothing drawn).
    put( dir, "status", "Charging" );
    Battery c;
    c.feed( readBattery( dir.string() ) );
    v.fail( c.known() || !c.text().empty(), "battery: an estimate while charging", c.hoursLeft() );
    Battery d;
    d.feed( readBattery( ( dir / "nothing" ).string() ) );
    v.fail( d.known(), "battery: an estimate without files", 0.0f );
    put( dir, "status", "Discharging" );
    put( dir, "power_now", "0" );
    Battery e;
    e.feed( readBattery( dir.string() ) );
    v.fail( e.known(), "battery: an estimate at zero drain", 0.0f );
    std::filesystem::remove_all( dir );
    // The Deck OLED: charge, current and voltage instead of energy and power (4000 mAh at 7.5 V = 30 Wh; -1.2 A = 9 W).
    std::filesystem::create_directories( dir );
    put( dir, "charge_now", "4000000" );
    put( dir, "current_now", "-1200000" );
    put( dir, "voltage_now", "7500000" );
    put( dir, "capacity", "61" );
    put( dir, "status", "Discharging" );
    const BatteryReadingS o = readBattery( dir.string() );
    v.fail( !o.m_present || std::fabs( o.m_energyWh - 30.0f ) > 1e-3f || std::fabs( o.m_powerW - 9.0f ) > 1e-3f || o.m_percent != 61,
            "battery: the OLED's charge, current and voltage are not read", o.m_powerW );
    std::filesystem::remove_all( dir );
}

/** @brief The frame rates: the Deck's 40, 45, 60 and 90 are offered, and a cap that the screen's rate divides keeps the sync. */
void checkFrameCaps( VerdictS &v )
{
    int found = 0;
    for ( int cap : FrameCaps ) found += ( cap == 40 || cap == 45 || cap == 60 || cap == 90 ) ? 1 : 0;
    v.fail( found != 4, "frame rate: the options do not offer 40, 45, 60 and 90", static_cast<float>( found ) );
    v.fail( !capFitsScreen( 45, 90 ) || !capFitsScreen( 90, 90 ) || !capFitsScreen( 30, 60 ) || !capFitsScreen( 40, 40 ),
            "frame rate: a rate the screen divides does not fit", 0.0f );
    v.fail( capFitsScreen( 45, 60 ) || capFitsScreen( 40, 60 ) || capFitsScreen( 60, 90 ), "frame rate: a rate that does not divide the screen's fits", 0.0f );
    v.fail( !capFitsScreen( 0, 60 ) || !capFitsScreen( 45, 0 ), "frame rate: no cap or an unknown screen does not fit", 0.0f );
    v.fail( !capFitsScreen( 90, 89 ) || !capFitsScreen( 45, 89 ) || !capFitsScreen( 30, 89 ) || capFitsScreen( 60, 89 ),
            "frame rate: the Deck OLED's 89.89 Hz (reported as 89) is not taken as 90", 0.0f );
    // The saved rate comes back, also the new ones.
    for ( int cap : { 45, 90 } )
    {
        SettingsS s;
        s.m_frameCap = cap;
        std::ostringstream out;
        writeSettings( out, s );
        SettingsS back;
        std::istringstream in( out.str() );
        readSettings( in, back );
        v.fail( back.m_frameCap != cap, "frame rate: a saved rate does not come back", static_cast<float>( cap ) );
    }
}

/** @brief A hash of what a random player does in a few minutes. */
unsigned long long fuzzHash( unsigned seed, bool &finite )
{
    FuzzPad            pad( seed );
    unsigned long long h = 1469598103934665603ull;
    auto               mix = [&h]( unsigned long long x ) { h = ( h ^ x ) * 1099511628211ull; };
    for ( int i = 0; i < 3600; ++i )
    {
        const InputS in = pad.next( 1.0f / 30.0f );
        finite = finite && std::isfinite( in.m_jump.m_balance ) && std::isfinite( in.m_jump.m_posture ) && std::isfinite( in.m_triggerLeft ) &&
                 std::isfinite( in.m_triggerRight ) && std::fabs( in.m_jump.m_balance ) <= 1.0f && std::fabs( in.m_jump.m_posture ) <= 1.0f &&
                 in.m_triggerLeft >= 0.0f && in.m_triggerLeft <= 1.0f && in.m_triggerRight >= 0.0f && in.m_triggerRight <= 1.0f;
        mix( ( in.m_accept ? 1u : 0u ) | ( in.m_back ? 2u : 0u ) | ( in.m_up ? 4u : 0u ) | ( in.m_down ? 8u : 0u ) | ( in.m_left ? 16u : 0u ) |
             ( in.m_right ? 32u : 0u ) | ( in.m_pause ? 64u : 0u ) | ( in.m_camera ? 128u : 0u ) | ( in.m_hold ? 256u : 0u ) | ( in.m_alt ? 512u : 0u ) );
        mix( static_cast<unsigned long long>( ( in.m_jump.m_balance + 2.0f ) * 1000.0f ) );
    }
    return h;
}

/** @brief The random player: the same seed the same inputs, other seeds other ones, every value in range, every control used. */
void checkFuzzPad( VerdictS &v )
{
    bool finite = true;
    const unsigned long long a = fuzzHash( 7, finite ), b = fuzzHash( 7, finite ), c = fuzzHash( 8, finite );
    v.fail( a != b, "fuzz: the same seed gives other inputs", 0.0f );
    v.fail( a == c, "fuzz: two seeds give the same inputs", 0.0f );
    v.fail( !finite, "fuzz: an input is out of range", 0.0f );
    // Every control comes up within two minutes.
    FuzzPad pad( 3 );
    bool    seen[10] = {};
    for ( int i = 0; i < 3600; ++i )
    {
        const InputS in = pad.next( 1.0f / 30.0f );
        const bool   flags[10] = { in.m_accept, in.m_back, in.m_up, in.m_down, in.m_left, in.m_right, in.m_pause, in.m_camera, in.m_hold, in.m_alt };
        for ( int k = 0; k < 10; ++k ) seen[k] = seen[k] || flags[k];
    }
    int all = 0;
    for ( bool s : seen ) all += s ? 1 : 0;
    v.fail( all != 10, "fuzz: a control is never used", static_cast<float>( all ) );
    // The player who wants out: back on a menu page, down and accept in the pause menu, accept in a ceremony.
    FuzzPad     out( 1 );
    EscapeViewS page;
    page.m_overlay = true;
    bool back = false;
    for ( int i = 0; i < 60; ++i ) back = back || out.escape( page, 1.0f / 30.0f ).m_back;
    v.fail( !back, "fuzz: the way out does not go back from a menu page", 0.0f );
    EscapeViewS pause;
    pause.m_paused = true;
    pause.m_inGame = true;
    pause.m_pauseItem = 0;
    bool down = false;
    for ( int i = 0; i < 30; ++i ) down = down || out.escape( pause, 1.0f / 30.0f ).m_down;
    pause.m_pauseItem = 2;
    bool accept = false;
    for ( int i = 0; i < 30; ++i ) accept = accept || out.escape( pause, 1.0f / 30.0f ).m_accept;
    v.fail( !down || !accept, "fuzz: the way out does not reach \"to the menu\" in the pause menu", 0.0f );
    EscapeViewS ceremony;
    ceremony.m_ceremony = true;
    bool skip = false;
    for ( int i = 0; i < 30; ++i ) skip = skip || out.escape( ceremony, 1.0f / 30.0f ).m_accept;
    v.fail( !skip, "fuzz: the way out does not skip a ceremony", 0.0f );
}

}   // namespace

void checkTech( VerdictS &v )
{
    checkBattery( v );
    checkFrameCaps( v );
    checkFuzzPad( v );
}

}   // namespace coldgold
