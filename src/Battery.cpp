/**
 * @file Battery.cpp
 * @brief The battery estimate of the Steam Deck.
 * @author Rene Weller
 */
#include "Battery.h"

#include "Config.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

namespace coldgold
{

namespace
{

/**
 * @param[in] path  a file with one number
 * @param[out] out  the number
 * @return it was read
 */
bool readNumber( const std::string &path, double &out )
{
    std::ifstream f( path );
    return static_cast<bool>( f >> out );
}

}   // namespace

BatteryReadingS readBattery( const std::string &dir )
{
    BatteryReadingS r;
    double          energy = 0.0, power = 0.0, capacity = -1.0;
    if ( !readNumber( dir + "/energy_now", energy ) || !readNumber( dir + "/power_now", power ) )
    {
        // The Deck OLED's battery gives charge and current instead (micro-amp-hours, micro-amps) with the voltage
        // (micro-volts): the same energy and drain once multiplied (the current's sign differs between drivers).
        double charge = 0.0, current = 0.0, voltage = 0.0;
        if ( !readNumber( dir + "/charge_now", charge ) || !readNumber( dir + "/current_now", current ) ||
             !readNumber( dir + "/voltage_now", voltage ) )
            return r;
        energy = charge * voltage / 1.0e6;
        power = std::fabs( current ) * voltage / 1.0e6;
    }
    readNumber( dir + "/capacity", capacity );
    std::string   status;
    std::ifstream sf( dir + "/status" );
    std::getline( sf, status );
    r.m_present = energy >= 0.0 && power >= 0.0;
    r.m_discharging = status.rfind( "Discharging", 0 ) == 0;
    r.m_energyWh = static_cast<float>( energy / 1.0e6 );   // micro-watt-hours
    r.m_powerW = static_cast<float>( power / 1.0e6 );      // micro-watts
    r.m_percent = capacity >= 0.0 ? static_cast<int>( capacity ) : -1;
    return r;
}

std::string batteryHoursText( float hours )
{
    const int minutes = static_cast<int>( std::lround( std::max( hours, 0.0f ) * 60.0f ) );
    char      buf[24];
    std::snprintf( buf, sizeof buf, "%d:%02d h", minutes / 60, minutes % 60 );
    return buf;
}

void Battery::feed( const BatteryReadingS &r )
{
    // Not on the battery, or no sensible drain (the Deck reads 0 W for a moment while it wakes): no estimate.
    if ( !r.m_present || !r.m_discharging || r.m_powerW < 1.0f )
    {
        m_known = false;
        m_power = 0.0f;
        return;
    }
    // The drain jumps with every scene: a slow average (about twenty seconds at two-second looks).
    m_power = m_power <= 0.0f ? r.m_powerW : m_power + ( r.m_powerW - m_power ) * 0.15f;
    m_hours = r.m_energyWh / m_power;
    m_percent = r.m_percent;
    m_known = m_hours > 0.0f && m_hours < 24.0f;
}

void Battery::update( float dt )
{
    if ( !m_started )
    {
        m_started = true;
        // COLDGOLD_BATTERY_DIR: a folder with the same files (the checks and the screenshots on a PC use it).
        const char *over = std::getenv( "COLDGOLD_BATTERY_DIR" );
        if ( over && *over )
        {
            m_dir = over;
            m_enabled = true;
        }
        else if ( runningOnSteamDeck() )
        {
            m_dir = "/sys/class/power_supply/BAT1";
            m_enabled = true;
        }
    }
    if ( !m_enabled ) return;
    m_clock += dt;
    if ( m_clock < 2.0f ) return;
    m_clock = 0.0f;
    feed( readBattery( m_dir ) );
}

std::string Battery::text() const
{
    if ( !m_known ) return {};
    return std::string( L( "Akku \xE2\x89\x88 ", "Battery \xE2\x89\x88 " ) ) + batteryHoursText( m_hours );
}

}   // namespace coldgold
