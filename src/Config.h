/**
 * @file Config.h
 * @brief Settings and records (kept between runs), the command line, where the assets are, the Steam Deck.
 * @author Rene Weller
 */
#pragma once

#include <array>
#include <iosfwd>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a key can be bound to (the arrow keys, Enter and the gamepad always work too). */
enum KeyActionE : int
{
    KA_LEFT,     ///< steer left, the menu
    KA_RIGHT,    ///< steer right
    KA_UP,       ///< forward, the menu
    KA_DOWN,     ///< back (the jump's V), brake
    KA_ACTION,   ///< the action: take-off, landing, tuck, push, fire, accept
    KA_SECOND,   ///< the second button: hold the breath, cancel the sweep
    KA_CAMERA,   ///< change the view
    KA_COUNT
};

/** @return the keys out of the box (raylib's key codes: A, D, W, S, Space, left Shift, C) */
inline std::array<int, KA_COUNT> defaultKeys() { return { 65, 68, 87, 83, 32, 340, 67 }; }

/** @brief What a gamepad button can be bound to (the stick, the d-pad and the triggers always stay as they are). */
enum PadActionE : int
{
    PA_ACTION,   ///< the action: start, take-off, landing, tuck, push, fire, accept
    PA_SECOND,   ///< the second button: hold the breath
    PA_CAMERA,   ///< change the view, the replay
    PA_PAUSE,    ///< pause
    PA_BACK,     ///< back, to the menu, cancel
    PA_COUNT
};

/** @return the gamepad's buttons out of the box (raylib's GamepadButton: A, X, Y, Start, B) */
inline std::array<int, PA_COUNT> defaultPad() { return { 7, 8, 5, 15, 6 }; }

/** @brief How many gamepad buttons an action can go on. */
constexpr int PadButtonCount = 8;

/** @brief The gamepad buttons an action can go on (raylib's GamepadButton: A, B, X, Y, LB, RB, Start, Select). */
constexpr int PadButtons[PadButtonCount] = { 7, 6, 8, 5, 9, 11, 15, 13 };

/** @brief The left stick's dead zones to choose from (%): steps of 5, and 12, the one it always had. */
constexpr int DeadZones[] = { 0, 5, 10, 12, 15, 20, 25, 30 };

/** @brief How many dead zones there are to choose from. */
constexpr int DeadZoneCount = static_cast<int>( sizeof( DeadZones ) / sizeof( DeadZones[0] ) );

/** @brief The values of SettingsS::m_assist ("Hilfen" in the options). */
enum AssistModeE : int
{
    ASSIST_BEGINNER = 0,   ///< the secondary actions are automatic on the beginner's difficulty (the default)
    ASSIST_ALWAYS = 1,     ///< on every difficulty
    ASSIST_OFF = 2         ///< never: the player does everything
};

/** @brief The best results on one hill, downhill course or bob track. */
struct RecordS
{
    float m_distance = 0.0f;   ///< ski jumping: the longest standing jump (m)
    float m_points = 0.0f;     ///< ski jumping: the most points
    float m_time = 0.0f;       ///< downhill, bobsleigh: the best time (s; the bob's two runs together)
    float m_splits[3] = {};    ///< downhill: the best run's split times
};

/**
 * @brief What is kept between runs: settings and records. The records are kept under the place's name, so new hills,
 *        courses and tracks can come in any order.
 */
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
    int   m_discipline = 0;              ///< 0 ski jumping, 1 downhill, 2 bobsleigh, 3 curling
    int   m_course = 0;                  ///< the downhill course chosen last
    int   m_track = 0;                   ///< the bob track chosen last
    int   m_venue = 0;                            ///< the curling venue chosen last
    int   m_curlGames = 0;                        ///< curling games played to the end
    int   m_curlWins = 0;                         ///< ... and won
    int   m_curlEnds = 4;                         ///< curling: ends of a game (2, 4, 6, 8)
    int   m_players = 1;                          ///< one player, or two taking turns (ski cross and short track: up to four at once)
    int   m_biathlon = 0;                         ///< the biathlon venue chosen last
    bool  m_vibration = true;                     ///< the gamepad rumbles
    int   m_language = 0;                         ///< LangE: 0 Deutsch, 1 English, 2 French, 3 Italian, 4 Norwegian
    bool  m_ghost = true;                         ///< the best run comes along as a ghost
    int   m_graphics = 2;                         ///< 0 low (no shadows, no effects), 1 medium, 2 high
    bool  m_showFps = false;                      ///< frames per second in a corner
    int   m_frameCap = -1;                        ///< frames per second at most (0 unlimited, 60, 40, 30; -1 not chosen
                                                  ///< yet: 60 on the Steam Deck, else unlimited)
    int   m_flightSlow = 1;                       ///< ski jumping: slow motion in the air (0 off, 1 light, 2 strong)
    bool  m_gateChoice = false;                   ///< ski jumping: the player picks a lower gate for compensation
    bool  m_takeoffRelease = false;               ///< ski jumping: the take-off is the button's release (held in the inrun)
    bool  m_guide = true;                         ///< ski jumping: the guided jump (slows at the key moments, says what to do)
    int   m_hudScale = 100;                       ///< the HUD's size in percent (90 .. 130, steps of 10)
    int   m_assist = 0;                           ///< helpers for secondary actions (AssistModeE): 0 on beginner, 1 always, 2 off
    bool  m_colorBlind = false;                   ///< blue/orange instead of green/red for good and bad
    bool  m_music = true;                         ///< the title music and the fanfares
    bool  m_commentary = true;                    ///< the stadium announcer and the television commentator speak
    int   m_eisScoring = 0;                       ///< Eisstockschießen: how a Kehre is counted (0 official IER 451, 1 classic 3 + 2)
    bool  m_subtitles = false;                    ///< the words of the commentary written on the screen
    bool  m_recap = true;                         ///< a single competition ends with its recap (Highlights.h)
    int   m_sledSteer = 0;                        ///< bob, skeleton, luge: 0 the stick steers the curves, 1 a tap on each curve's ring
    float m_musicVolume = 0.8f;                   ///< the music's volume (0..1, under the master volume)
    float m_voiceVolume = 1.0f;                   ///< the voices' volume (0..1, under the master volume)
    bool  m_teamAll = false;                      ///< team competition: the player jumps all four of the team
    int   m_design = 0;                           ///< the look the player wears (DesignS; unlocked in the season)
    std::array<int, KA_COUNT> m_keys = defaultKeys();   ///< the keyboard's bindings
    std::array<int, PA_COUNT> m_pad = defaultPad();     ///< the gamepad's bindings (raylib's GamepadButton)
    int   m_deadZone = 12;                        ///< the left stick's dead zone (%, one of DeadZones)
    int   m_stickSens = 100;                      ///< the left stick's sensitivity (%, 50 .. 150; full deflection stays full)
    std::set<std::string> m_achievements;         ///< the achievements got (their ids)
    std::map<std::string, RecordS> m_records;     ///< by "hill:", "downhill:" or "bob:" and the name
    std::map<std::string, float> m_stats;         ///< counters of the statistics page, by name
    std::map<int, int> m_tutorial;                ///< "Erste Schritte" by DisciplineE: 0 unseen, 1 seen, 2 never (TutorialStateE)
    std::map<int, int> m_places;                  ///< the disciplines in their own files: the place chosen last, by DisciplineE
    std::map<std::string, std::vector<float>> m_recordLog;   ///< each record's history, the last ten, by "hill:<name>" ...

    /**
     * @brief Counts for the statistics.
     * @param[in] what  the counter
     * @param[in] by    how much
     */
    void count( const std::string &what, float by = 1.0f ) { m_stats[what] += by; }

    /**
     * @param[in] discipline  a discipline in its own files (DisciplineE)
     * @return the place chosen last there (0 at first)
     */
    int place( int discipline ) const
    {
        const auto it = m_places.find( discipline );
        return it == m_places.end() ? 0 : it->second;
    }

    /**
     * @param[in] what  the counter
     * @return its value (0 when never counted)
     */
    float stat( const std::string &what ) const
    {
        const auto it = m_stats.find( what );
        return it == m_stats.end() ? 0.0f : it->second;
    }

    /**
     * @brief A new record, kept in its history (the last ten).
     * @param[in] key    "hill:<name>", "downhill:<course>" ...
     * @param[in] value  the distance or the time
     */
    void logRecord( const std::string &key, float value )
    {
        std::vector<float> &v = m_recordLog[key];
        v.push_back( value );
        if ( v.size() > 10 ) v.erase( v.begin() );
    }

    /**
     * @brief The records of a place, to change them.
     * @param[in] kind  "hill", "downhill" or "bob"
     * @param[in] name  the place's shown name
     * @return its records (new and empty the first time)
     */
    RecordS &record( const char *kind, const std::string &name ) { return m_records[std::string( kind ) + ":" + name]; }

    /**
     * @brief The records of a place, to show them.
     * @param[in] kind  "hill", "downhill" or "bob"
     * @param[in] name  the place's shown name
     * @return its records (empty when there are none)
     */
    RecordS best( const char *kind, const std::string &name ) const
    {
        const auto it = m_records.find( std::string( kind ) + ":" + name );
        return it == m_records.end() ? RecordS{} : it->second;
    }
};

/** @brief The frame rates the options offer: unlimited, then the caps (frames per second). The Steam Deck's screen
 *         runs at 40, 45, 60 or 90 Hz; each cap has its rate (see FramePace.h). */
constexpr int FrameCaps[] = { 0, 90, 60, 45, 40, 30 };

/** @brief What the command line asks for. */
struct LaunchS
{
    bool        m_sim = false;        ///< --sim: the physics check
    bool        m_check = false;      ///< --check: fail on bad numbers
    std::string m_suite;              ///< --suite NAME: only one part of the check (jumping, downhill, bob, curling,
                                      ///< settings)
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
    float       m_shotEvery = 0.0f;   ///< --shot-every S: from --shot-at on a picture every S seconds (name_NNN.png)
    std::string m_screenshot;         ///< --screenshot file.png
    bool        m_mute = false;       ///< --mute
    bool        m_debug = false;      ///< --debug: markers and positions
    bool        m_tv = false;         ///< --tv: the television view in the air
    bool        m_helmet = false;     ///< --helmet: the helmet camera in the air
    int         m_gate = -1;          ///< --gate N: the player picks the gate, N gates down (to look at it)
    bool        m_compete = false;    ///< --compete: straight into a competition
    bool        m_daily = false;      ///< --daily: straight into the day's challenge
    bool        m_team = false;       ///< --team: straight into a team competition
    bool        m_nordic = false;     ///< --nordic: straight into the Nordic combined
    bool        m_season = false;     ///< --season: straight into the World Cup season
    bool        m_steamList = false;  ///< --steam-list: prints what Steamworks needs (achievements, leaderboards), then ends
    int         m_party = 0;          ///< --party N: straight into a party evening of N players (2 .. 4; with --demo the computer plays them)
    std::string m_career;             ///< --career slots|create|hub|season|retired: straight into a career's screen (to look at it)
    float       m_streaks = 0.0f;     ///< --streaks A: the piste's near-field tracks at strength A in every sport (to look at them)
    bool        m_photoFinish = false;   ///< --photo-finish: every pair counts as a close finish (to look at the replay)
    bool        m_picker = false;     ///< --picker: the place chooser opens at the start, whatever the number of places (to look at it)
    bool        m_tutorial = false;   ///< --tutorial: with --sport N the discipline's "Erste Schritte" (to look at them)
    int         m_sport = -1;         ///< --sport N: straight into a discipline (1 downhill, 2 bobsleigh, 3 curling)
    int         m_item = 0;           ///< --item N: the menu's entry chosen at the start (screenshots)
    int         m_drill = 0;          ///< --drill N: straight into a training drill (ski jumping: 1 the take-off,
                                      ///< 2 the landing; with --sport 2 or 6 the bob's start, the biathlon's shooting)
    bool        m_cheer = false;      ///< --cheer: the crowd cheers all the time (to look at it)
    bool        m_replay = false;     ///< --replay: the demo shows the slow motion once (to look at it)
    bool        m_closeup = false;    ///< --closeup: the camera close beside the athlete (to look at the motion)
    bool        m_podium = false;     ///< --podium: straight into a victory ceremony (--team N members a step, --weather, --night: to look at it)
    bool        m_noHud = false;      ///< --no-hud: the ceremonies without their captions (for the menu's pictures)
    int         m_podiumTeam = 1;     ///< --team N together with --podium: members on each step (the lead's --team is a flag)
    bool        m_opening = false;    ///< --opening: straight into the winter games' opening ceremony (to look at it)
    bool        m_highlights = false; ///< --highlights: straight into a highlight reel of sample moments (to look at it)
    bool        m_recap = false;      ///< --recap: the demo's competition (--sport N) ends with its recap (to look at it)
    bool        m_ceremony = false;   ///< --ceremony: the demo celebrates its podiums too (to look at the ceremony)
    bool        m_flyover = false;    ///< --flyover: the demo flies over the venue before its first start too
    float       m_photoAt = -1.0f;    ///< --photo-at S: the photo mode at S seconds, turning slowly, one photo saved
    int         m_weather = -1;       ///< --weather N: this light and weather everywhere (WeatherE, to look at it)
    bool        m_games = false;      ///< --games: straight into the winter games
    bool        m_tour = false;       ///< --tour: straight into the ski jumping tour
    int         m_graphics = -1;      ///< --graphics N: 0 low, 1 medium, 2 high (this run only)
    int         m_page = -1;          ///< --page N: the title menu's page (MenuPageE in Game.h: 0 the sport, 1 options, 2 keys, 3 achievements,
                                      ///< 4 statistics, 5 the gamepad, 7 the main menu, 8 the tiles, 9 the day, 10 the athlete, 11 .. 14 the options' pages)
    int         m_padStyle = -1;      ///< --pad xbox|deck|ps|nintendo: as if such a gamepad were there (its buttons' names)
    std::string m_achievement;        ///< --achievement ID: unlocked at the start (to look at the notice, to try Steam)
    int         m_language = -1;      ///< --lang de|en|fr|it|no (this run only; LangE)
    bool        m_bench = false;      ///< --bench: every discipline for a while at each quality, frame times printed
    bool        m_commentaryLog = false;   ///< --commentary-log: prints every line the commentary says, at the end (silent runs)
    std::string m_audioTest;          ///< --audio-test file.wav: renders a jump's sound and prints its levels
    std::string m_raceTest;           ///< --race-test file.wav: renders one race's dynamic score and prints its levels
    std::string m_musicTest;          ///< --music-test file.wav: renders the title music and the fanfares
    int         m_pose = -1;          ///< --pose N: shows the figure in one posture, close up (to look at it; 8 the deep tuck)
    float       m_poseAngle = 0.0f;   ///< --angle A: from where (degrees; 0 behind, 90 the side, 180 the front)
    std::string m_clip;               ///< --clip NAME: with --pose, a clip of the motion library played on the body
    std::string m_clipFile = "anim_library3.glb";   ///< --clip-file F: the library (in models/quaternius)
    float       m_clipAt = -1.0f;     ///< --clip-at S: held at that second (else running; with --shot-every each
                                      ///< picture shows the clip at its number times that step)
    int         m_fpsCap = -1;        ///< --fps-cap N: this frame rate for this run (0 unlimited; not saved)
    bool        m_pace = false;       ///< --pace: the frame times printed like --bench's, but at the chosen rate and sync
    float       m_soak = 0.0f;        ///< --soak MINUTES: every discipline in turn in the demo, memory and frame times to a CSV
    float       m_fuzz = 0.0f;        ///< --fuzz SECONDS [seed]: random inputs through the menus and sports, soft-locks sought
    unsigned    m_fuzzSeed = 1;       ///< --fuzz's second number
    std::string m_sweep;              ///< --sweep DIR: the fixed set of pictures (tools/sweep.py), written there
    std::string m_sweepSet;           ///< --sweep-set NAME: only the shots of this group (a menu page, a discipline's name)
    std::string m_log;                ///< --log FILE: where --soak writes its CSV (default soak.csv in the data folder)

};

/**
 * @brief Reads the command line.
 * @param[in] argc  count
 * @param[in] argv  arguments
 * @return the options
 */
LaunchS parseCommandLine( int argc, char **argv );

/** @return the folder of the settings, the records and the ghosts (UTF-8) */
std::string dataDir();

/** @return the game's version as CMake's project version has it ("0.2.0") */
inline const char *gameVersion()
{
#ifdef COLDGOLD_VERSION
    return COLDGOLD_VERSION;
#else
    return "0.0.0";
#endif
}

/**
 * @brief Reads the settings.
 * @param[out] s  the settings (defaults where the file says nothing)
 * @return there was a file
 */
bool loadSettings( SettingsS &s );

/**
 * @brief Writes the settings safely (SafeFile.h): beside the file first, then renamed over it, the file before it kept
 *        as settings.ini.bak.
 * @param[in] s  the settings
 * @return it is written
 */
bool saveSettings( const SettingsS &s );

/**
 * @param[in] text  a settings file's text
 * @return it is whole: of the old format, or of the new with its end marker (a file cut short is not)
 */
bool settingsTextValid( const std::string &text );

/**
 * @brief Reads settings in the file's format (also the old one, whose records were numbered by place).
 * @param[in]  in  the text
 * @param[out] s   the settings (defaults where the text says nothing)
 */
void readSettings( std::istream &in, SettingsS &s );

/**
 * @brief Writes settings in the file's format.
 * @param[out] out  the text
 * @param[in]  s    the settings
 */
void writeSettings( std::ostream &out, const SettingsS &s );

/** @return the game runs on a Steam Deck */
bool runningOnSteamDeck();

/** @return the assets folder (beside the program, else the source tree's) */
std::string assetsDir();

}   // namespace coldgold
