/**
 * @file Battery.h
 * @brief The Steam Deck's battery: how long it lasts at the present drain, read from the kernel's power supply files
 *        (`/sys/class/power_supply/BAT1`: energy_now and power_now in micro-watt-hours and micro-watts). Only the Deck
 *        shows it; on a PC, or when the files say nothing, there is no estimate and nothing is drawn.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace coldgold
{

/** @brief What the battery files said at one moment. */
struct BatteryReadingS
{
    bool  m_present = false;       ///< a battery with readable numbers
    bool  m_discharging = false;   ///< running on the battery (not charging, not full)
    float m_energyWh = 0.0f;       ///< what is left (watt-hours)
    float m_powerW = 0.0f;         ///< what is drawn now (watts)
    int   m_percent = -1;          ///< the charge in percent (-1 unknown)
};

/**
 * @brief Reads a battery's directory.
 * @param[in] dir  e.g. "/sys/class/power_supply/BAT1"
 * @return what its files say (m_present false when there are none or they are unreadable)
 */
BatteryReadingS readBattery( const std::string &dir );

/**
 * @param[in] hours  a time
 * @return "2:40 h" (rounded to the minute)
 */
std::string batteryHoursText( float hours );

/** @brief The estimate of the remaining play time: the drain is smoothed, as it jumps with every scene. */
class Battery
{
public:
    /**
     * @brief Looks at the files now and then (every two seconds).
     * @param[in] dt  seconds since the last call
     */
    void update( float dt );

    /** @return an estimate can be shown: on the Deck (or with COLDGOLD_BATTERY_DIR set), discharging, a drain above 1 W */
    bool known() const { return m_known; }

    /** @return the remaining hours at the smoothed drain (0 when not known) */
    float hoursLeft() const { return m_known ? m_hours : 0.0f; }

    /** @return the charge in percent (-1 unknown) */
    int percent() const { return m_known ? m_percent : -1; }

    /** @return "Akku ≈ 2:40 h" / "Battery ≈ 2:40 h" (empty when not known) */
    std::string text() const;

    /**
     * @brief Feeds one reading in, as update() does with the files' (for the checks).
     * @param[in] r  a reading
     */
    void feed( const BatteryReadingS &r );

private:
    bool  m_started = false;   ///< the directory has been looked for
    bool  m_enabled = false;   ///< a directory to read
    std::string m_dir;         ///< the battery's directory
    float m_clock = 100.0f;    ///< seconds since the last look
    bool  m_known = false;     ///< an estimate is there
    float m_power = 0.0f;      ///< the smoothed drain (W)
    float m_hours = 0.0f;      ///< the estimate
    int   m_percent = -1;      ///< the charge
};

}   // namespace coldgold
