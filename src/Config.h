/**
 * @file Config.h
 * @brief Settings and records (kept between runs), the command line, where the assets are, the Steam Deck.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace coldgold
{

constexpr int MaxHills = 8;     ///< records kept per hill
constexpr int MaxCourses = 8;   ///< records kept per downhill course and per bob track

/** @brief What is kept between runs. */
struct SettingsS
{
    int   m_hill = 1;                    ///< hill chosen last
    int   m_difficulty = 1;              ///< difficulty chosen last
    bool  m_female = false;              ///< the jumper's body
    int   m_view = 0;                    ///< camera view in the air
    bool  m_fullscreen = false;          ///< display mode
    float m_volume = 0.8f;               ///< master volume
    int   m_windowWidth = 1280;          ///< window size
    int   m_windowHeight = 800;          ///< window size
    float m_record[MaxHills] = {};       ///< the longest standing jump per hill (m)
    float m_bestPoints[MaxHills] = {};   ///< the most points per hill
    int   m_discipline = 0;              ///< 0 ski jumping, 1 downhill, 2 bobsleigh, 3 curling
    int   m_course = 0;                  ///< the downhill course chosen last
    int   m_track = 0;                   ///< the bob track chosen last
    float m_downhillBest[MaxCourses] = {};        ///< each downhill course's best time (s)
    float m_downhillSplits[MaxCourses][3] = {};   ///< its split times
    float m_bobBest[MaxCourses] = {};             ///< each bob track's best time (s, two runs)
    int   m_venue = 0;                            ///< the curling venue chosen last
    int   m_curlGames = 0;                        ///< curling games played to the end
    int   m_curlWins = 0;                         ///< ... and won
};

/** @brief What the command line asks for. */
struct LaunchS
{
    bool        m_sim = false;        ///< --sim: the physics check
    bool        m_check = false;      ///< --check: fail on bad numbers
    bool        m_skeleton = false;   ///< --skeleton: print the rig
    bool        m_demo = false;       ///< --demo: the computer jumps
    bool        m_play = false;       ///< --play: straight to the gate
    int         m_hill = -1;          ///< --hill N (with --sport: the course, track or venue)
    int         m_difficulty = -1;    ///< --difficulty N (0 easy .. 2 hard)
    int         m_width = 0;          ///< --size WxH
    int         m_height = 0;         ///< --size WxH
    int         m_display = -1;       ///< --windowed (0) / --fullscreen (1)
    float       m_quitAfter = 0.0f;   ///< --quit-after S
    float       m_shotAt = -1.0f;     ///< --shot-at S (with --screenshot)
    std::string m_screenshot;         ///< --screenshot file.png
    bool        m_mute = false;       ///< --mute
    bool        m_debug = false;      ///< --debug: markers and positions
    bool        m_tv = false;         ///< --tv: the television view in the air
    bool        m_compete = false;    ///< --compete: straight into a competition
    int         m_sport = -1;         ///< --sport N: straight into a discipline (1 downhill, 2 bobsleigh, 3 curling)
    bool        m_cheer = false;      ///< --cheer: the crowd cheers all the time (to look at it)
    std::string m_audioTest;          ///< --audio-test file.wav: renders a jump's sound and prints its levels
    int         m_pose = -1;          ///< --pose N: shows the figure in one posture, close up (to look at it)
    float       m_poseAngle = 0.0f;   ///< --angle A: from where (degrees; 0 behind, 90 the side, 180 the front)
};

/**
 * @brief Reads the command line.
 * @param[in] argc  count
 * @param[in] argv  arguments
 * @return the options
 */
LaunchS parseCommandLine( int argc, char **argv );

/**
 * @brief Reads the settings.
 * @param[out] s  the settings (defaults where the file says nothing)
 * @return there was a file
 */
bool loadSettings( SettingsS &s );

/**
 * @brief Writes the settings.
 * @param[in] s  the settings
 */
void saveSettings( const SettingsS &s );

/** @return the game runs on a Steam Deck */
bool runningOnSteamDeck();

/** @return the assets folder (beside the program, else the source tree's) */
std::string assetsDir();

}   // namespace coldgold
