/**
 * @file Game.h
 * @brief The game: the title menu, the jump from the gate to the score, the records.
 * @author Rene Weller
 */
#pragma once

#include "MenuArt.h"
#include "Audio.h"
#include "Battery.h"
#include "Autopilot.h"
#include "Breath.h"
#include "Career.h"
#include "CameraRig.h"
#include "Ceremony.h"
#include "Highlights.h"
#include "Party.h"
#include "Fans.h"
#include "Flyover.h"
#include "Competition.h"
#include "Config.h"
#include "Figure.h"
#include "Ghost.h"
#include "GhostShare.h"
#include "Hill.h"
#include "Input.h"
#include "Jumper.h"
#include "JumpAssist.h"
#include "PhotoFinish.h"
#include "ReplayCam.h"
#include "Renderer.h"
#include "Scoring.h"
#include "Sport.h"
#include "SuitDecal.h"
#include "Training.h"
#include "Ui.h"
#include "Wind.h"
#include "World.h"

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief Where the game is. */
enum class StateE
{
    TITLE,   ///< the menu over a flight across the hill
    GATE,    ///< on the bar, waiting for green
    JUMP,    ///< from the push-off to standing still
    RESULT,  ///< the score
    SPORT,   ///< another discipline runs
    GAMES    ///< the winter games: the programme and the medal table between two competitions
};

/** @brief The title's pages. Back always leads to the page above (parentPage()). */
enum MenuPageE : int
{
    PAGE_SPORT = 0,        ///< one sport's page (or the winter games' and the season's): the same places in every sport
    PAGE_OPTIONS = 1,      ///< the options' groups
    PAGE_KEYS = 2,         ///< the key bindings
    PAGE_ACHIEVEMENTS = 3, ///< the achievements
    PAGE_STATS = 4,        ///< the statistics
    PAGE_PAD = 5,          ///< the gamepad bindings
    PAGE_GHOSTS = 6,       ///< (only for --page 6: the helpers' page with the ghosts' page over it)
    PAGE_HOME = 7,         ///< the main menu
    PAGE_SPORTS = 8,       ///< the sports' tiles
    PAGE_DAILY = 9,        ///< the day's challenges of all sports
    PAGE_ATHLETE = 10,     ///< the athlete
    PAGE_OPT_PICTURE = 11, ///< options: the picture
    PAGE_OPT_SOUND = 12,   ///< options: the sound
    PAGE_OPT_CONTROLS = 13,///< options: the controls
    PAGE_OPT_HELP = 14,    ///< options: the helpers in the game
    PAGE_CREDITS = 15,     ///< who and what the game is made of
    PAGE_COUNT             ///< how many
};

/** @brief The title menu's entries. */
enum ItemE : int
{
    ITEM_HOME_CONTINUE,   ///< main menu: the sport or series played last
    ITEM_HOME_SPORTS,  ///< main menu: a single competition (the sports' tiles)
    ITEM_HOME_CAREER,  ///< main menu: the career
    ITEM_HOME_SEASON,  ///< main menu: the World Cup season
    ITEM_HOME_GAMES,   ///< main menu: the winter games
    ITEM_HOME_PARTY,   ///< main menu: the party evening
    ITEM_HOME_DAILY,   ///< main menu: the day's challenges of all sports
    ITEM_HOME_ATHLETE, ///< main menu: the athlete (body, look, achievements, statistics)
    ITEM_FORMAT,       ///< a sport's page: which competition (team, tour, monobob, distance, ends, count ...)
    ITEM_COURSE,       ///< downhill: the course; bobsleigh: the track
    ITEM_TRAINING,     ///< training: ski jumping free jumps or a drill (left/right), bobsleigh and biathlon their drill
    ITEM_COMPETITION,  ///< ski jumping: competition
    ITEM_TOUR,         ///< ski jumping: the tour over four hills
    ITEM_DAILY,        ///< ski jumping: the day's challenge
    ITEM_TEAM,         ///< ski jumping: the team competition (left/right: one jumper or all four)
    ITEM_NORDIC,       ///< ski jumping: the Nordic combined (a jump, then the pursuit)
    ITEM_DESIGN,       ///< the look the player wears (left/right through the unlocked ones)
    ITEM_HILL,         ///< ski jumping: the hill
    ITEM_DIFFICULTY,   ///< ski jumping: the difficulty
    ITEM_GENDER,       ///< the athlete's body
    ITEM_VIEW,         ///< ski jumping: the camera in the air
    ITEM_PLAYERS,      ///< one player, or two taking turns
    ITEM_ENDS,         ///< curling: ends of a game
    ITEM_SCORING,      ///< Eisstockschießen: the count of a Kehre (official or classic)
    ITEM_SLEDSTEER,    ///< bob, skeleton, luge: the curves steered with the stick or tapped
    ITEM_START,        ///< another sport: go
    ITEM_TUTORIAL,     ///< another sport: "Erste Schritte" (only where the sport has them); ski jumping: its own
    ITEM_TUTORIAL_NORDIC,   ///< ski jumping: "Erste Schritte" of the Nordic combined
    ITEM_OPTIONS,      ///< the options' page
    ITEM_QUIT,         ///< leave
    ITEM_OPT_VOLUME,   ///< options: the volume
    ITEM_OPT_LANGUAGE, ///< options: Deutsch / English
    ITEM_OPT_GRAPHICS, ///< options: high, medium, low
    ITEM_OPT_DISPLAY,  ///< options: window or full screen
    ITEM_OPT_VIBRATION,///< options: the gamepad rumbles
    ITEM_OPT_DEADZONE, ///< options: the left stick's dead zone
    ITEM_OPT_SENSITIVITY, ///< options: the left stick's sensitivity
    ITEM_OPT_GHOST,    ///< options: the best run as a ghost
    ITEM_OPT_SLOWMO,   ///< options: slow motion in the air
    ITEM_OPT_TAKEOFF,  ///< options: ski jumping, the take-off by pressing or by releasing
    ITEM_OPT_GATE,     ///< options: ski jumping, the player picks the gate
    ITEM_OPT_GUIDE,    ///< options: ski jumping, the guided jump
    ITEM_OPT_ASSIST,   ///< options: the helpers (on beginner, always, off)
    ITEM_OPT_HUDSCALE, ///< options: the HUD's size (90 to 130 %)
    ITEM_OPT_COLORS,   ///< options: the colour-blind palette
    ITEM_OPT_MUSIC,    ///< options: the title music and the fanfares
    ITEM_OPT_FRAMERATE,///< options: the frame rate (unlimited, 60, 40, 30)
    ITEM_OPT_MUSIC_VOLUME,  ///< options: the music's volume
    ITEM_OPT_COMMENTARY,    ///< options: the announcer and the commentator speak
    ITEM_OPT_VOICE_VOLUME,  ///< options: the voices' volume
    ITEM_OPT_SUBTITLES,     ///< options: the commentary's words on the screen
    ITEM_OPT_RECAP,    ///< options: a single competition ends with its recap
    ITEM_OPT_FPS,      ///< options: frames per second shown
    ITEM_OPT_KEYS,     ///< options: the key bindings' page
    ITEM_OPT_PAD,      ///< options: the gamepad bindings' page
    ITEM_ACHIEVEMENTS, ///< options: the achievements' page
    ITEM_STATS,        ///< options: the statistics' page
    ITEM_OPT_GHOSTS,   ///< options: the ghosts to share (export, import: GameGhosts.cpp)
    ITEM_GROUP_PICTURE,     ///< options: the picture's page
    ITEM_GROUP_SOUND,       ///< options: the sound's page
    ITEM_GROUP_CONTROLS,    ///< options: the controls' page
    ITEM_GROUP_HELP,        ///< options: the page of the helpers in the game
    ITEM_CREDITS,      ///< options: the credits' page
    ITEM_BACK,         ///< a page back
    ITEM_KEY_RESET,    ///< keys: the keys out of the box
    ITEM_PAD_RESET,    ///< gamepad: the buttons out of the box
    ITEM_KEY_FIRST,    ///< keys: the first action (KeyActionE follow)
    ITEM_PAD_FIRST = ITEM_KEY_FIRST + static_cast<int>( KA_COUNT ),   ///< gamepad: the first action (PadActionE follow)
    ITEM_DAILY_FIRST = ITEM_PAD_FIRST + static_cast<int>( PA_COUNT )   ///< the day's challenges: the first sport of the list (dailySports())
};

/** @brief The disciplines (their numbers stay: they are kept in the settings and used on the command line). */

/** @brief A competition of the winter games. */
struct GamesEventS
{
    int m_discipline;   ///< which
    int m_place;        ///< where (hill, course, track or venue)
};

/** @brief The ski jump's training drills (their numbers are the menu's choice and --drill's). */
enum class DrillE : int
{
    NONE = 0,      ///< free training jumps, or no training at all
    TAKEOFF = 1,   ///< the take-off ten times: from a few seconds before the edge
    LANDING = 2    ///< the telemark ten times: from the air, well before the snow
};

/**
 * @brief A place of TeamPlaceBase and more in a programme means "a team format of the discipline" (the ski cross team, the team
 *        pursuit, the mixed relay); gamesPlace() turns it into the discipline's own place. Ski jumping's team competition is
 *        TeamJumpFlag + hill.
 */
constexpr int TeamPlaceBase = 1000;

/**
 * @param[in] ev  an event of a programme
 * @return the discipline's own place of it (a team format's place found, a plain place as it is)
 */
int gamesPlace( const GamesEventS &ev );

/** @brief The winter games' programme (the classic ten). */
inline const GamesEventS GamesProgram[] = { { D_JUMP, 1 },     { D_DOWNHILL, 0 }, { D_GIANT, 1 },    { D_BIATHLON, 0 },
                                            { D_BOB, 0 },      { D_SKELETON, 1 }, { D_CURLING, 0 }, { D_XC_SPRINT, 0 },
                                            { D_BIGAIR, 0 },   { D_HALFPIPE, 0 } };
/** @brief How many competitions the winter games have. */
constexpr int GamesEvents = static_cast<int>( sizeof( GamesProgram ) / sizeof( GamesProgram[0] ) );
/** @brief The big winter games: every discipline once (about two hours). */
inline const GamesEventS GamesGrandProgram[] = { { D_JUMP, 1 },     { D_DOWNHILL, 0 },   { D_SLALOM, 2 },     { D_GIANT, 1 },
                                                 { D_SKICROSS, 0 }, { D_MOGULS, 0 },     { D_AERIALS, 0 },    { D_BIATHLON, 0 },
                                                 { D_SKIMO, 0 },    { D_BOB, 0 },        { D_SKELETON, 1 },   { D_LUGE, 2 },
                                                 { D_SPEEDSKATE, 0 }, { D_SHORTTRACK, 0 }, { D_EISSTOCK, 0 }, { D_CURLING, 0 },
                                                 { D_PARALLEL, 0 }, { D_XC_SPRINT, 5 },  { D_BIGAIR, 4 },     { D_HALFPIPE, 3 },
                                                 { D_SNOWBOARDCROSS, 2 }, { D_SLOPESTYLE, 0 }, { D_FIGURESKATING, 0 }, { D_BOB, TeamPlaceBase + 1 }, { D_LUGE, TeamPlaceBase + 2 },
                                                 { D_XC_SPRINT, TeamPlaceBase + 4 },
                                                 { D_JUMP, TeamJumpFlag + 1 }, { D_SKICROSS, TeamPlaceBase }, { D_SPEEDSKATE, TeamPlaceBase },
                                                 { D_BIATHLON, TeamPlaceBase } };
/** @brief How many competitions the big winter games have. */
constexpr int GamesGrandEvents = static_cast<int>( sizeof( GamesGrandProgram ) / sizeof( GamesGrandProgram[0] ) );
/** @brief The tour's hills, in order (the last under floodlights). */
inline const int TourHills[] = { 3, 1, 0, 4 };
/** @brief How many hills the tour has. */
constexpr int TourStages = 4;

/** @brief A line of the medal table. */
struct MedalRowS
{
    std::string m_name;          ///< a nation's letters, or a player's name
    bool        m_human = false; ///< a player
    int         m_medals[3] = {};   ///< gold, silver, bronze
};

/** @brief A line of the tour's standings. */
struct TourRowS
{
    std::string m_name;          ///< shown name
    std::string m_nation;        ///< three letters
    int         m_human = -1;    ///< a player (0, 1), -1 the computer
    float       m_points = 0.0f; ///< points of all hills so far
};

/** @brief The World Cup season's races, in order. */
inline const GamesEventS SeasonProgram[] = { { D_JUMP, 1 },     { D_DOWNHILL, 0 }, { D_SLALOM, 2 },  { D_GIANT, 1 },
                                             { D_SKICROSS, 0 }, { D_BIATHLON, 0 }, { D_LUGE, 2 },    { D_AERIALS, 0 },
                                             { D_BOB, 0 },      { D_SPEEDSKATE, 0 }, { D_SKIMO, 0 }, { D_JUMP, 4 },
                                             { D_MOGULS, 0 },   { D_CURLING, 0 },    { D_XC_SPRINT, 3 }, { D_BIGAIR, 1 },
                                             { D_HALFPIPE, 2 }, { D_SKICROSS, TeamPlaceBase }, { D_SPEEDSKATE, TeamPlaceBase + 1 },
                                             { D_BIATHLON, TeamPlaceBase }, { D_SNOWBOARDCROSS, 0 },
                                             { D_SLOPESTYLE, 1 }, { D_BOB, TeamPlaceBase + 3 }, { D_FIGURESKATING, 3 } };
/** @brief How many races a season has. */
constexpr int SeasonEvents = static_cast<int>( sizeof( SeasonProgram ) / sizeof( SeasonProgram[0] ) );

/** @brief A line of the World Cup's overall standings. */
struct SeasonRowS
{
    std::string m_name;            ///< shown name
    std::string m_nation;          ///< three letters ("" for the players)
    float       m_strength = 0.0f; ///< the computer's all-round strength 0..1
    int         m_points = 0;      ///< World Cup points so far
    int         m_human = -1;      ///< a player (0, 1), -1 the computer
};

/**
 * @param[in] d  a discipline
 * @return its name in the language in use
 */
const char *disciplineName( int d );

/** @brief A column of the sports' tiles. */
struct SportGroupS
{
    const char *m_name;        ///< its name, German
    const char *m_nameEn;      ///< its name, English
    int         m_sports[5];   ///< its sports (DisciplineE; -1 none; D_NORDIC is ski jumping's page for the Nordic combined)
};

/// The sports' tiles: every sport once (a tile's picture lies at the same row and column of assets/textures/menu/tiles.jpg).
inline const SportGroupS SportGroups[] = {
    { "Nordisch", "Nordic", { D_JUMP, D_NORDIC, D_XC_SPRINT, D_BIATHLON, D_SKIMO } },
    { "Alpin", "Alpine", { D_DOWNHILL, D_GIANT, D_SLALOM, D_PARALLEL, D_SKICROSS } },
    { "Freestyle", "Freestyle", { D_MOGULS, D_AERIALS, -1, -1, -1 } },
    { "Snowboard", "Snowboard", { D_HALFPIPE, D_BIGAIR, D_SLOPESTYLE, D_SNOWBOARDCROSS, -1 } },
    { "Eiskanal", "Ice track", { D_BOB, D_SKELETON, D_LUGE, -1, -1 } },
    { "Eis", "Ice", { D_SPEEDSKATE, D_SHORTTRACK, D_FIGURESKATING, D_CURLING, D_EISSTOCK } } };
constexpr int SportColumns = static_cast<int>( sizeof( SportGroups ) / sizeof( SportGroups[0] ) );   ///< columns of tiles
constexpr int SportRows = 5;                                                                        ///< the most rows of a column

/** @param[in] index  0 .. 2 @return the difficulty's name in the language */
const char *difficultyName( int index );

/** @return the hill's name for the menus, with its kind and size */
std::string hillTitle( const HillSpecS &s );

/** @return what a discipline's training drill is, for "Training: ... x 10" (with a space at the end; "" none) */
std::string drillWord( int discipline );

/** @return how many sports the tiles have (the Nordic combined is a competition of the ski jumping, not one of its own) */
int sportCount();

/** @brief A snow particle. */
struct ParticleS
{
    Vector3 m_pos;    ///< position
    Vector3 m_vel;    ///< velocity
    float   m_life;   ///< seconds left
    float   m_size;   ///< edge length
};

/** @brief A moment of the jump, for the replay. */
struct JumpFrameS
{
    float  m_t = 0.0f;        ///< seconds since the push-off
    Matrix m_m{};             ///< the jumper's matrix
    PoseS  m_pose;            ///< his posture
    float  m_height = 0.0f;   ///< over the ground
};

/** @return today's date as YYYYMMDD (local time) */
int todayDate();

/**
 * @param[in] date  YYYYMMDD
 * @return the day's challenge's seed (wind and unrest)
 */
unsigned dailySeedOf( int date );

/**
 * @param[in] date  YYYYMMDD
 * @return the day's challenge's hill
 */
int dailyHillOf( int date );

/**
 * @param[in] discipline  a DisciplineE
 * @return the discipline has a training drill beside its race (ski jumping has its own, a menu choice)
 */
bool hasDrill( int discipline );

/**
 * @param[in] discipline  a DisciplineE
 * @return the discipline has a daily challenge of its own (a race against the computer field, three tries a day)
 */
bool hasDaily( int discipline );

/**
 * @param[in] date        YYYYMMDD
 * @param[in] discipline  a DisciplineE
 * @return the day's challenge's seed in that discipline (its weather and its computer field)
 */
unsigned dailySportSeed( int date, int discipline );

/**
 * @param[in] date        YYYYMMDD
 * @param[in] discipline  a DisciplineE
 * @param[in] places      how many places the discipline has
 * @return the day's place (hill, course, track, venue) in that discipline
 */
int dailySportPlace( int date, int discipline, int places );

/**
 * @param[in] date        YYYYMMDD
 * @param[in] discipline  a DisciplineE
 * @return the day's field is the women's
 */
bool dailySportFemale( int date, int discipline );

/**
 * @param[in] date        YYYYMMDD
 * @param[in] discipline  a DisciplineE
 * @param[in] what        the value ("tries", "place", "field", "spot")
 * @return its key in the statistics
 */
std::string dailySportKey( int date, int discipline, const char *what );

struct TechS;   // the test modes' state (GameTech.cpp)

/** @brief The game. */
class Game
{
public:
    /**
     * @brief Creates the game.
     * @param[in,out] settings  kept between runs (the records go in here)
     * @param[in]     launch    the command line
     */
    Game( SettingsS &settings, const LaunchS &launch );

    /**
     * @brief Loads everything (the window is open).
     * @return false if something essential is missing
     */
    bool init();

    /**
     * @brief One frame: input, simulation, drawing.
     * @param[in] dt  seconds
     */
    void frame( float dt );

    /** @brief Frees everything. */
    void shutdown();

    /** @return the player asked to quit */
    bool wantsQuit() const { return m_quit; }

    /** @brief Gives back the settings a discipline's daily challenge changed (before they are saved). */
    void endDailySport();

    /**
     * @brief After the frame: the picture of a sweep, the numbers of a soak, the checks of a fuzz (the test modes of
     *        GameTech.cpp; nothing happens without them).
     */
    void techAfter();

    /** @return the length of every step the main loop should take (0: the real time of the frame; the tech modes fix it) */
    float techStep() const;

    /** @return the test modes run without a window on screen, and nothing they do is saved */
    bool techMode() const { return m_tech != nullptr; }

    /** @return the program's exit code (0; 3 when --fuzz or --sweep found something) */
    int exitCode() const { return m_exitCode; }


private:
    SettingsS &m_settings;   ///< settings and records
    LaunchS    m_launch;     ///< command line

    Renderer                   m_renderer;                ///< shaders
    Ui                         m_ui;                      ///< text
    Audio                      m_audio;                   ///< sound
    Input                      m_input;                   ///< devices
    Hill                       m_hill;                    ///< the hill
    World                      m_world;                   ///< its scenery
    Wind                       m_wind;                    ///< its wind
    Jumper                     m_jumper;                  ///< the jump
    Figure                     m_figure;                  ///< the jumper's body
    Fans                       m_fans;                    ///< the animated fans at the boards
    OutfitS                    m_outfit;                  ///< his looks
    CameraRig                  m_camera;                  ///< the view
    LightS                     m_light;                   ///< the light
    std::unique_ptr<Autopilot> m_pilot;                   ///< the computer jumps (demo)
    std::unique_ptr<Sport>     m_sport;                   ///< another discipline, while it runs
    Competition                m_competition;             ///< the competition
    bool                       m_inCompetition = false;   ///< a competition runs (else training)
    int                        m_jumpHuman = 0;           ///< the player jumping now (two take turns)
    bool                       m_tour = false;            ///< the tour runs
    int                        m_tourStage = 0;           ///< its hill (0 .. 3)
    unsigned                   m_tourSeed = 1;            ///< its field (the same on every hill)
    bool                       m_tourAdded = false;       ///< this hill's points are counted
    std::vector<TourRowS>      m_tourRows;                ///< its standings
    bool                       m_games = false;           ///< the winter games run
    int                        m_gamesStage = 0;          ///< the competition on now (programSize(): over)
    bool                       m_gamesGrand = false;      ///< the big winter games (every discipline) run
    unsigned                   m_gamesSeed = 1;           ///< their fields
    std::vector<MedalRowS>     m_medals;                  ///< the medal table
    std::vector<PodiumS>       m_podiums;                 ///< each competition's first three
    int                        m_savedDiscipline = 0;     ///< the menu's choice before the games
    int                        m_savedPlace[4] = {};      ///< ... and its places (course, track, venue, biathlon)

    StateE   m_state = StateE::TITLE;   ///< where the game is
    bool     m_paused = false;          ///< the pause menu is up
    int      m_pauseItem = 0;           ///< its choice
    int      m_menuItem = 0;            ///< the title menu's choice
    int      m_achPage = 0;             ///< the achievements page shown
    int      m_menuPage = PAGE_HOME;    ///< the title's page (MenuPageE)
    int      m_gridCol = 0;             ///< the sports' tiles: the column chosen
    int      m_gridRow = 0;             ///< ... and the row
    int      m_jumpFormat = 0;          ///< ski jumping: 0 the single competition, 1 the team, 2 the team all four oneself, 3 the tour
    MenuArt  m_menuArt;                 ///< the pictures behind the menu
    int      m_tileMedals[SportColumns][SportRows] = {};   ///< the tiles' medals at the difficulty chosen (counted when the page opens)
    int      m_tilePlaces[SportColumns][SportRows] = {};   ///< ... and their places
    int      m_medalToast = 0;          ///< the medal just won for the first time, to show (MedalE; 0 none)
    std::string m_medalText;            ///< ... and where
    float    m_medalTime = 0.0f;        ///< ... for how long it has been shown
    int      m_keyWait = -1;            ///< the action waiting for its new key (-1 none)
    int      m_padWait = -1;            ///< the action waiting for its new gamepad button (-1 none)
    int      m_toast = -1;              ///< the achievement shown (-1 none)
    float    m_toastTime = 0.0f;        ///< for how long
    std::vector<float> m_benchFrames;   ///< --bench: the frame times
    double   m_benchUpdate = 0.0;       ///< --bench: the sports' updating (s, summed)
    double   m_benchDraw = 0.0;         ///< --bench: the sports' drawing on the processor (s, summed)
    float    m_time = 0.0f;             ///< seconds since start
    float    m_stateTime = 0.0f;        ///< seconds in the state
    float    m_accum = 0.0f;            ///< physics time not stepped yet
    float    m_timeScale = 1.0f;        ///< the jump's clock against the real one (slower in the air)
    bool     m_pendingAction = false;   ///< a button press for the next physics step
    int      m_hillIndex = -1;          ///< the hill loaded
    unsigned m_round = 0;               ///< jumps so far (seeds)
    bool     m_quit = false;            ///< leave
    int      m_exitCode = 0;            ///< what main returns
    Battery  m_battery;                 ///< the Steam Deck's battery estimate (shown in the options, on the pause screen and with the fps)
    float    m_dt = 1.0f / 60.0f;       ///< this frame's step (what frame() was given: the test modes fix it)
    std::shared_ptr<TechS> m_tech;     ///< --soak, --fuzz or --sweep runs (GameTech.cpp)
    bool     m_shotTaken = false;       ///< the screenshot of --screenshot
    int      m_shotCount = 0;           ///< the pictures of --shot-every so far
    bool     m_gamepad = false;         ///< a gamepad is there (the hints name its buttons)
    Camera3D m_poseCam{};               ///< --pose: the close camera
    Matrix   m_poseAt{};                ///< --pose: where the figure stands
    int      m_clipState = 0;           ///< --pose with --clip: 0 not looked for yet, 1 shown, -1 not found

    bool                   m_green = false;              ///< the start light is green
    int                    m_countdown = 10;             ///< seconds left to start (shown)
    PhaseE                 m_lastPhase = PhaseE::GATE;   ///< the jump's phase last frame
    float                  m_cheer = 0.0f;               ///< the jumper's arms up
    Breath                 m_breath;                     ///< the jumper's breath in the cold
    float                  m_breathEffort = 0.0f;        ///< how hard he breathes after the jump (1 at the landing)
    SuitSnow               m_suitSnow;                   ///< the snow a fall has left on his suit (until the next jump)
    int                    m_weatherKind = 0;            ///< the jumping's weather now (WeatherE)
    std::unique_ptr<Ceremony> m_ceremony;                ///< the victory ceremony, while it runs
    std::unique_ptr<HighlightReel> m_reel;               ///< the highlight reel, while it runs (Highlights.h)
    bool                   m_recapArmed = false;         ///< a single competition is on: its recap follows its result
    bool                   m_recapFinal = false;         ///< ... its result is final (the recap when the sport moves on)
    std::string            m_recapTitle;                 ///< ... its title, as it was then
    std::vector<std::string> m_recapLines;               ///< ... the players' places, as they were then
    std::function<void()>  m_afterCeremony;              ///< what comes after it
    bool                   m_sportCeremony = false;      ///< the sport's final result has had its ceremony
    float                  m_finishedFor = 0.0f;         ///< seconds the sport's result has been final
    bool                   m_altWas = false;             ///< the second button was held last frame
    std::unique_ptr<Flyover> m_flyover;                  ///< the flight over the venue before the first start, while it runs
    int                    m_flownHill = -1;             ///< the hill flown over last (the tour's next hill is flown over anew)
    bool                   m_sportFlyover = false;       ///< the sport just started: the flight first
    bool                   m_cardPending = false;        ///< the athlete card is still to come (after the flight over the venue)
    Camera3D               m_flyoverEnd{};               ///< the sport's start camera (the flight lands in it)
    float                  m_crowdExcite = 0.0f;         ///< the crowd's mood 0..1
    float                  m_target = 0.0f;              ///< the line to beat (m)
    ScoreS                 m_score;                      ///< the last jump's points
    bool                   m_newRecord = false;          ///< the last jump set a hill record
    int                    m_gate = 0;                   ///< gates the player has gone down (with the option)
    float                  m_metresPerGate = 2.0f;       ///< what a gate costs the best jumper on this hill (m)
    Ghost                  m_jumpGhost;                  ///< the record jump on this hill
    Ghost                  m_jumpTake;                   ///< the player's jump being recorded
    bool                   m_guideEnded = false;         ///< the guided jump has just switched itself off
    bool                   m_sportFinished = false;      ///< the sport's result was final last frame
    /** @brief A point of the tracks left in the snow of the landing hill and the outrun (kept for the session). */
    struct MarkS
    {
        Vector3  m_pos;     ///< between the skis, on the snow
        float    m_width;   ///< 0.11: two ski grooves; wider: a fall's smear
        unsigned m_run;     ///< which jump (marks of one jump are joined)
    };
    std::vector<MarkS>     m_marks;                      ///< the session's tracks on this hill
    int                    m_sportDiscipline = 0;        ///< which sport runs (D_DOWNHILL ...)
    float                  m_autosaveClock = 0.0f;       ///< seconds since the settings were last written
    int                    m_markKey = -1;               ///< where the crash log's marker says the game is (a number of state and sport)
    bool                   m_placePick = false;          ///< the place chooser is open
    int                    m_placeCursor = 0;            ///< its choice
    int                    m_placeScroll = 0;            ///< the first place shown
    int                    m_statsMax = 0;               ///< how far it can scroll
    int                    m_statsScroll = 0;            ///< the statistics page: lines scrolled off the lists
    PhotoFinish            m_photoFinish;                ///< the slow replay and the Zielfoto of a close finish
    bool                   m_photoFinishWas = false;     ///< it ran last frame (the sport is told when it ends)
    Tutor                  m_tutor;                      ///< "Erste Schritte" in progress
    int                    m_tutorOffer = -1;            ///< the question's choice (0 yes, 1 later, 2 never; -1 not asked)
    int                    m_playersSaved = 0;           ///< the players' number before a tutorial made it one (0 none)
    int                    m_tutorKind = -1;             ///< the question is for ski jumping (D_JUMP) or the Nordic combined (D_NORDIC); -1 another sport
    int                    m_tutorItem = -1;             ///< ... the menu entry that is carried out after the answer
    bool                   m_sportDrill = false;         ///< ... its training drill (no guided play: it has its own hints)
    bool                   m_daily = false;              ///< the day's challenge runs
    int                    m_teamHumans = 1;             ///< team competition: jumpers of the team the players jump
    bool                   m_nordic = false;             ///< the Nordic combined's jumping runs (its race follows)
    bool                   m_season = false;             ///< the games' machinery runs the World Cup season
    std::vector<SeasonRowS> m_seasonRows;                ///< its overall standings
    std::vector<int>       m_seasonPlaces;               ///< player one's place in each race so far
    std::vector<int>       m_unlockedNow;                ///< looks the season just unlocked
    bool                   m_career = false;             ///< the games' machinery runs a career's season (m_season is on too)
    int                    m_careerScreen = 0;           ///< 0 none, 1 the slots, 2 creating, 3 the hub, 4 season over, 5 retired, 6 the event's result, 7 goals and rivals, 8 the training camp
    int                    m_careerCampDrill = -1;       ///< the training camp's drill running (-1: none)
    int                    m_careerSlot = 0;             ///< the slot in use
    int                    m_careerItem = 0;             ///< the cursor of the career's screens
    bool                   m_careerAsk = false;          ///< the slots' question: overwrite this career?
    bool                   m_careerAltWas = false;       ///< the second button was held last frame
    CareerS                m_careerData;                 ///< the career being played
    CareerS                m_careerSlots[CareerSlots];   ///< what the slots hold (for their lines)
    std::vector<CalEventS> m_careerCal;                  ///< this season's calendar
    int                    m_careerField = 0;            ///< how many raced in the race just run
    int                    m_careerPerfectEnd = 0;       ///< ski jumping in the race just run: perfect take-offs in a row at its end
    bool                   m_careerPerfectAll = true;    ///< ... every jump of it had a perfect take-off
    int                    m_careerJumps = 0;            ///< ... the jumps counted so far
    int                    m_careerPage = 0;             ///< the goals and rivals page: 0 goals, 1 rivals, 2 skills and headlines
    // The party evening "Winterabend" (GameParty.cpp): the games' machinery with its own running order and a hot seat.
    bool                   m_ghostPage = false;          ///< the page of the ghosts to share is up (over the options)
    int                    m_ghostItem = 0;              ///< its cursor: the own runs, then the imported ones
    std::vector<OwnGhostS> m_ghostOwn;                   ///< the own best runs to export
    std::vector<SharedGhostS> m_ghostIn;                 ///< the good imported ghosts
    int                    m_ghostRefused = 0;           ///< files in the import folder that were refused
    std::string            m_ghostNote;                  ///< what the last action did (a file written)
    bool                   m_party = false;              ///< the games' machinery runs a party evening (m_games is on too)
    int                    m_partyScreen = 0;            ///< 0 none, 1 set up, 2 the table between two events, 3 the hand-over to the player up, 4 the end
    int                    m_partyItem = 0;              ///< the cursor of its screens
    PartyS                 m_partyData;                  ///< the evening
    int                    m_partySetup[4] = { 3, 6, 1, 1 };   ///< set up: players, events, the difficulty, at once where possible
    int                    m_partyPlaces[PartyMaxPlayers] = {};   ///< the places of the players of the run just over (a group at once)
    bool                   m_partyKept = false;          ///< the settings below are the menu's, kept while the evening runs
    int                    m_partyKeep[4] = {};          ///< players, difficulty, female, look before the evening
    int                    m_ceremonyTeam = 1;           ///< athletes on each step of the next ceremony (a team format: 2 .. 3)
    bool                   m_ceremonyMixed = false;      ///< ... a man and a woman (the mixed relay)
    std::vector<std::string> m_careerNews;               ///< what the last season changed (sponsor, looks)
    CareerS                m_create;                     ///< the athlete being made
    int                    m_createRow = 0;              ///< the creating's cursor
    int                    m_createName = 0;             ///< the name chosen from the list
    bool                   m_createTyped = false;        ///< the name was typed
    int                    m_createMain = 0;             ///< the main discipline's place in the list (0 an all-rounder)
    int                    m_createSide[2] = {};         ///< the side sports' places in the list (0 none)
    int                    m_careerNext = 3;             ///< the screen after the event's result (the hub or the season's end)
    bool                   m_careerKept = false;         ///< the settings below are the menu's, kept while the career runs
    int                    m_careerKeep[4] = {};         ///< female, look, difficulty, players before the career
    NordicS                m_nordicStart;                ///< the race's starting order, from the jumping
    int                    m_dailyDate = 0;              ///< its date (YYYYMMDD)
    int                    m_dailyHill = 0;              ///< its hill
    unsigned               m_dailySeed = 0;              ///< its wind and the jumper's unrest, the same for everyone
    int                    m_dailyDifficulty = 1;        ///< the difficulty chosen before it (given back after it)
    bool                   m_dailySport = false;         ///< a discipline's daily challenge runs
    int                    m_dsDate = 0;                 ///< its date (YYYYMMDD)
    int                    m_dsDiscipline = 0;           ///< its discipline
    int                    m_dsKept[4] = {};             ///< what it changed in the settings: difficulty, players, woman, place
    std::vector<float>     m_dailyField;                 ///< the computer field's points in the same conditions, best first
    bool                   m_dailyCounted = false;       ///< the last jump was one of the day's three
    int                    m_drillPick = 0;              ///< the training chosen in the menu (DrillE; NONE: free jumps)
    DrillE                 m_drill = DrillE::NONE;       ///< the drill running
    DrillSeries            m_drillSeries;                ///< its tries
    float                  m_drillShown = -1.0f;         ///< seconds the try's verdict has been shown (-1: the try runs)
    std::vector<float>     m_history;                    ///< distances of this session on this hill
    std::vector<ParticleS> m_particles;                  ///< snow thrown up
    std::vector<Vector3>   m_flakes;                     ///< snow falling around the camera (the speed shows in it)
    Rng                    m_rng{ 77 };                  ///< randomness for the looks
    std::vector<JumpFrameS> m_jumpRec;                   ///< this jump, every frame (the replay)
    float                  m_jumpClock = 0.0f;           ///< seconds since the push-off
    float                  m_takeoffAt = -1.0f;          ///< when he left the table
    float                  m_landAt = -1.0f;             ///< when he landed
    bool                   m_replay = false;             ///< the slow motion runs
    float                  m_replayT = 0.0f;             ///< its moment in the jump
    float                  m_replayEnd = 0.0f;           ///< where it stops
    JumpFrameS             m_replayFrame;                ///< the moment shown
    Camera3D               m_replayCam{};                ///< the television camera
    ReplayDirector         m_director;                   ///< the replay's drone and super slow motion (ReplayCam.h)
    // The photo mode: everything stands still, a free camera turns round what was in view.
    bool                   m_photo = false;              ///< on
    Camera3D               m_photoCam{};                 ///< its camera
    Camera3D               m_photoBack{};                ///< a sport's camera before it (put back afterwards)
    Vector3                m_photoTarget{};              ///< what it turns round (and is sharp)
    float                  m_photoYaw = 0.0f;            ///< round it (rad)
    float                  m_photoPitch = 0.3f;          ///< above it (rad)
    float                  m_photoDist = 10.0f;          ///< from it (m)
    int                    m_photoDof = 1;               ///< the depth of field: 0 off, 1 soft, 2 strong
    bool                   m_photoSave = false;          ///< save this frame's picture
    std::string            m_photoNote;                  ///< where the last one went
    float                  m_photoNoteTime = 0.0f;       ///< for how long it is still shown
    float                  m_gaugeAlpha = 1.0f;          ///< the flight's level gauge: faded back while he lies well
    JumpAssistS            m_assist;                     ///< what the game does for the player in this jump (JumpAssist.h)
    CueVerdictE            m_cueTakeoff = CueVerdictE::NONE;   ///< how the take-off was timed (the word shown)
    float                  m_cueTakeoffAge = 9.0f;       ///< seconds since
    CueVerdictE            m_cueLand = CueVerdictE::NONE;      ///< how the telemark was timed
    float                  m_cueLandAge = 9.0f;          ///< seconds since
    bool                   m_tookOffSeen = false;        ///< the take-off was handled (its word, its knock)
    bool                   m_landSet = false;            ///< the telemark was set (its knock)
    int                    m_targetKind = 0;             ///< m_target is: 0 the K point, 1 the hill record, 2 the leader
    bool                   m_photoTried = false;         ///< --photo-at has opened the photo mode
    bool                   m_replayShown = false;        ///< --replay: shown once
    Rng                    m_judges{ 1234 };             ///< the judges' own views

    /**
     * @brief Loads a hill and builds its scenery.
     * @param[in] index  into hillSpecs()
     */
    void loadHill( int index );

    /** @return the chosen discipline's place in the settings (its course, track or venue) */
    int &placeChoice();
    /** @return how many places the chosen discipline has */
    int placeCount() const;
    /**
     * @param[in] i  a place
     * @return its name
     */
    std::string placeName( int i ) const;
    /**
     * @brief The menu's two lines of a discipline at a place.
     * @param[in]  discipline  the discipline
     * @param[in]  course      the place (in ski jumping the hill's number)
     * @param[out] info        the line on the place: length, key fact, best
     * @param[out] help        the line on the controls
     */
    void menuTexts( int discipline, int course, std::string &info, std::string &help );

    /** @brief Opens the place chooser (a scrolling list of all places of the discipline; ski jumping: the hills). */
    void openPlacePick();

    /** @brief The chooser's keys. */
    void updatePlacePick( const InputS &in );

    /** @brief Draws the chooser over the menu. */
    void drawPlacePick();

    /** @return how many places the chooser would list (0: the entry cycles instead; one place, or the games' programmes) */
    int pickerPlaces() const;

    /** @return the bob's and the luge's places are their tracks once in each format: how many tracks (0 another sport) */
    int formatBlock() const;

    /** @return the page is the Nordic combined's (ski jumping with its race) */
    bool nordicPage() const { return m_settings.m_discipline == D_JUMP && m_settings.place( D_NORDIC ) == 1; }

    /** @return the discipline the page is about: the chosen one, or D_NORDIC */
    int pageSport() const { return nordicPage() ? static_cast<int>( D_NORDIC ) : m_settings.m_discipline; }

    /**
     * @brief Chooses a sport for its page.
     * @param[in] sport  DisciplineE (D_NORDIC: ski jumping's page for the Nordic combined)
     */
    void chooseSport( int sport );

    /** @return the competition formats the sport's page offers (1: nothing to choose) */
    int formatCount() const;

    /** @return the format chosen (0 .. formatCount() - 1) */
    int formatNow() const;

    /** @brief Another format. @param[in] dir  -1 or 1 */
    void stepFormat( int dir );

    /** @return the format's name in the language */
    std::string formatName() const;

    /** @brief Another place of the same format. @param[in] dir  -1 or 1 */
    void stepPlace( int dir );

    /** @return the page's place without the format's part ("Hahnberg", not "Hahnberg 1000 m") */
    std::string placeTitle() const;

    /** @return the resort and nation of a place of the chosen discipline ("" none) */
    std::string placeResort( int place ) const;

    /** @brief Opens a page. @param[in] page  MenuPageE @param[in] item  the entry chosen */
    void openPage( int page, int item = 0 );

    /** @return the page above */
    int parentPage( int page ) const;

    /** @brief One page up, onto the entry that opened the one left. */
    void menuBack();

    /** @brief Back from the career or a party evening into the main menu. @param[in] item  its entry there */
    void homeAt( int item );

    /** @return an entry shown but not to be chosen (the sport has nothing there) */
    bool itemOff( int item ) const;

    /** @return an entry's text ("name:  value") @param[in] item  ItemE @param[out] cycles  left and right change it */
    std::string itemLabel( int item, bool &cycles ) const;

    /** @return what an entry does, in a sentence or two */
    std::string itemInfo( int item ) const;

    /** @return the sports with a challenge of the day, in the tiles' order */
    const std::vector<int> &dailySports() const;

    /** @brief The tiles' keys. */
    void updateSportGrid( const InputS &in );

    /** @brief The best medal at a place. @return MedalE @param[in] sport  DisciplineE @param[in] place  its place @param[in] difficulty  0 .. 2 */
    int medalAt( int sport, int place, int difficulty ) const;

    /** @brief A competition is over: its medal for the place, if it is the best there so far. */
    void noteMedal( int sport, int place, int rank, int field );

    /** @brief The medals of a sport at a difficulty. @param[out] places  its places @return how many of them have one */
    int medalsOf( int sport, int difficulty, int &places );

    /** @return the athlete stands before the menu (the athlete's page) */
    bool athletePage() const { return m_state == StateE::TITLE && m_menuPage == PAGE_ATHLETE && !m_sport && m_launch.m_pose < 0; }

    /** @brief The athlete's page: the figure in the chosen look, the camera going round it a little. */
    void updateAthleteView( float dt );

    /** @brief The menu's picture for the page shown. */
    void updateMenuArt( float dt );

    /** @brief The page's name and where it is in the menu. */
    void drawMenuHead( const std::string &title, const std::string &above );

    /** @brief The keys at the foot. */
    void drawMenuFoot( bool changes );

    /** @brief The page's entries. @param[in] x, y, width  where @param[in] step  the rows' distance @return the lower edge */
    float drawMenuList( float x, float y, float width, float step );

    /** @brief The pages. */
    void drawHomePage();
    void drawSportGrid();
    void drawSportPage();
    void drawDailyPage();
    void drawListPage();

    /** @brief The last days of a sport's daily challenge. */
    void drawDailyDays( Rectangle r );

    /** @return the names the hints use for the buttons (drawn as key caps) */
    std::vector<std::string> keyNames() const;

    /** @return the menu's name of the direction keys */
    std::string stickName() const;

    /** @return the title menu's entries for the chosen discipline */
    std::vector<int> titleItems() const;

    /**
     * @brief Starts the chosen discipline (not ski jumping).
     * @param[in] event  one competition of the winter games
     * @param[in] drill  its training drill instead of the race (bobsleigh, biathlon)
     * @param[in] tutorial  with its "Erste Schritte" (Tutorial.h)
     */
    void startSport( bool event = false, bool drill = false, bool tutorial = false );

    /**
     * @brief The first start of a discipline that has a tutorial: asks "Erste Schritte? Ja / Spaeter / Nie".
     * @return the question is up (the start waits for the answer)
     */
    bool offerTutorial();

    /** @brief The question's keys: answers it (starts the sport with or without the tutorial). */
    void updateTutorOffer( const InputS &in );

    /**
     * @brief The first start of ski jumping's free jumps, its competition or the Nordic combined: asks "Erste Schritte?".
     * @param[in] item  the menu entry that was chosen (carried out after the answer)
     * @return the question is up
     */
    bool offerJumpTutorial( int item );

    /**
     * @brief "Erste Schritte" of ski jumping, or of the Nordic combined: a free jump (the Nordic combined's competition) with
     *        the tutorial's panel.
     * @param[in] nordic  the Nordic combined's
     */
    void startJumpTutorial( bool nordic );

    /** @brief Carries out a menu entry that starts something (free jumps, competition, Nordic combined, tour, start ...). */
    void activateItem( int item );

    /** @brief Starts the Nordic combined: one competition jump, then the pursuit on the cross-country loop of the hill. */
    void startNordicCombined();

    /** @brief Tells the tutorial what the jump is doing (every frame: a step that is not up yet waits for its event). */
    void tutorJumpEvents();

    /** @brief Draws the question over the menu. */
    void drawTutorOffer();

    /**
     * @brief Starts a ski jumping drill: ten tries of one skill.
     * @param[in] drill  which
     */
    void startDrill( DrillE drill );
    /** @brief The drill's next try: the jumper a few seconds before the edge, or in the air. */
    void startDrillTry();
    /**
     * @brief The drill's try runs: its verdict once it is judged, after a short look the next try or the summary.
     * @param[in] dt  seconds
     */
    void updateDrill( float dt );
    /**
     * @brief The summary after the tenth try: a new series or the menu.
     * @param[in] in  controls
     */
    void updateDrillSummary( const InputS &in );
    /** @return the drill's name ("Absprung x10") */
    std::string drillName() const;
    /**
     * @param[in] r  the try's jump
     * @return the drill's verdict on it, in words
     */
    std::string drillWords( const JumpReportS &r ) const;
    /** @brief The drill over the jump's HUD: its tries, the verdict just made. */
    void drawDrill();
    /** @brief The drill's summary after the tenth try. */
    void drawDrillEnd();
    /** @return victory ceremonies are on (not in the demo, unless --ceremony asks for them) */
    bool ceremonies() const { return !m_launch.m_demo || m_launch.m_ceremony; }

    /**
     * @param[in] human  a player (0, 1)
     * @return the player's look: player one in the look chosen, else blue (a woman red), two players blue and red
     */
    OutfitS playerOutfit( int human ) const;

    /**
     * @brief Starts the victory ceremony.
     * @param[in] podium   the first three
     * @param[in] places   the players' places (0: none)
     * @param[in] bibs     the three's start numbers (0: none)
     * @param[in] title    what was won and where
     * @param[in] weather  its light (WeatherE)
     * @param[in] after    what comes after it (empty: back to where it was)
     */
    void startCeremony( const PodiumS &podium, const int places[2], const int bibs[3], const std::string &title, int weather,
                        std::function<void()> after );

    /**
     * @brief The ski jumping competition is over: its ceremony (the tour's after its last hill, with the tour's
     *        standings), then on.
     * @param[in] after  what comes after it
     */
    void startJumpCeremony( std::function<void()> after );

    /**
     * @brief The sport's competition is over: its ceremony.
     * @param[in] podium  its first three
     * @param[in] places  the players' places
     * @param[in] after   what comes after it (empty: back to the sport's result)
     */
    void startSportCeremony( const PodiumS &podium, const int places[2], std::function<void()> after );
    /**
     * @brief The highlight reel of this session's best moments (nothing when none was kept; any button skips it).
     * @param[in] recap  the closing card's lines (the first in gold)
     */
    void startReel( const std::vector<std::string> &recap );
    /**
     * @brief The reel by a frame.
     * @param[in] in  the controls
     * @param[in] dt  seconds
     */
    void runReel( const InputS &in, float dt );
    /** @brief The still of a moment the commentator reported, taken right after the frame was drawn. */
    void grabHighlight();
    /**
     * @brief The still of a moment of the scene alone: the frame as it is (the display drawn over the scene) is kept,
     *        the scene's picture drawn once more over the screen, the still taken of it, the frame put back as it was.
     * @param[in] recompose  the display is on the screen already: the scene's last picture once more first (a sport's
     *                       draw); else the scene alone is there now (the ski jumping's, before its display)
     */
    void grabClean( bool recompose );
    /**
     * @brief A single competition begins (or none: off): its moments are kept for its recap, when the option is on and
     *        it is one played from the discipline's menu (not a series, the party, the daily challenge, the tour, a
     *        tutorial, a drill or the demo; --recap: the demo too).
     * @param[in] on  such a competition begins
     */
    void armRecap( bool on );
    /** @brief The competition's result is final: its title and the players' places are kept for the recap's cards. */
    void noteRecapResult();
    /** @brief The competition's recap, when it has two moments or more (the next competition's are kept from now). */
    void startRecap();
    /** @brief The winter games' opening ceremony (skippable), then the games' screen goes on. */
    void startOpening();
    /** @brief --podium: a sample victory ceremony (the launch options choose its weather and team size). */
    void startPodiumPreview();
    /** @brief The television's athlete card for the player of the race that has just started (Broadcast.h). */
    void announceAthlete();

    /**
     * @brief A frame of the victory ceremony.
     * @param[in] in  controls
     * @param[in] dt  seconds
     */
    void runCeremony( const InputS &in, float dt );

    /** @return the weather of the sport running (WeatherE: --weather, the series', the place's own) */
    int sportWeather() const;

    /** @return the sport running is in a hall (its place under a roof: no weather to name) */
    bool sportIndoor() const;

    /** @return the weather of the sport running in words for the slate ("Schneefall"), or "in der Halle" */
    std::string sportWeatherName() const;

    /** @return the sport's name and place ("Ski-Abfahrt \xC2\xB7 Teufelsgrat") */
    std::string sportTitle() const;

    /** @brief The sign over a sport's final result: the victory ceremony on the second button. */
    void drawCeremonyOffer();

    /** @return the flights over the venue are on (not in the demo, unless --flyover asks for them) */
    bool flyovers() const { return ( !m_launch.m_demo || m_launch.m_flyover ) && m_launch.m_pose < 0; }

    /** @brief The flight over the hill: from the valley up the landing hill and the inrun, round the start, behind the bar. */
    void startJumpFlyover();

    /**
     * @brief The flight over the hill goes on (the jumper waits on the bar; the start's light after it).
     * @param[in] in  controls (any button skips)
     * @param[in] dt  seconds
     */
    void updateFlyover( const InputS &in, float dt );

    /** @brief The flight's lower third over the hill: the hill, the weather, the event. */
    void drawFlyover();

    /** @return the sport's event for the flight's lower third ("1. Lauf") */
    std::string sportEvent() const;

    /** @brief The tour's next hill: its competition with the tour's field. */
    void startTourStage();
    /** @brief Adds this hill's points to the tour's standings. */
    void addTour();
    /** @brief The winter games begin: the programme. */
    void startGames();
    /** @brief The games' next competition. */
    void startGamesEvent();
    /**
     * @brief A competition of the games is over: its medals.
     * @param[in] podium  its first three
     */
    void finishGamesEvent( const PodiumS &podium, int place0 = 0, int place1 = 0 );

    /** @brief Starts the World Cup season (the games' running order with points instead of medals). */
    void startSeason();

    /** @return the running order of the games or the season */
    const GamesEventS *program() const;

    /** @return how many competitions it has */
    int programSize() const;

    /**
     * @param[in] i  a look
     * @return the player may wear it (its World Cup points reached, or a season won)
     */
    bool designUnlocked( int i ) const;
    /** @brief The games are over or left: the menu's choices back. */
    void endGames();
    /**
     * @brief The medal table between two competitions.
     * @param[in] in  controls
     */
    void updateGames( const InputS &in );
    /** @brief Draws the programme and the medal table. */
    void drawGames();
    /**
     * @brief The tour's standings.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] a  opacity
     */
    void drawTour( float x, float y, float a );

    /** @brief Saves the frame as a picture when the command line asks for it. */
    void takeScreenshot();

    /** @brief Puts the jumper on the bar with new wind. */
    void toGate();

    /**
     * @brief The title menu.
     * @param[in] in  controls
     */
    void updateTitle( const InputS &in );
    /** @brief The key bindings' page: takes the next key for the action that waits for one. */
    void waitForKey();
    /**
     * @brief The gamepad bindings' page: takes the next gamepad button for the action that waits for one.
     * @param[in] in  controls (a direction cancels)
     */
    void waitForButton( const InputS &in );
    /** @brief Frames per second in a corner (the options). */
    void drawFps();
    /**
     * @brief A new achievement, shown for a few seconds at the top.
     * @param[in] dt  seconds
     */
    void drawToast( float dt );

    /** @brief The commentary's words being spoken, in a band low on the screen (the option "Untertitel"). */
    void drawSubtitle();
    /** @brief The achievements' page: all of them, got or not. */
    void drawAchievements();
    /** @brief --bench: the frame times of this run, printed. */
    void printBench() const;

    /**
     * @brief Waiting on the bar.
     * @param[in] in  controls
     * @param[in] dt  seconds
     */
    void updateGate( const InputS &in, float dt );

    /**
     * @brief The jump runs.
     * @param[in] in  controls
     * @param[in] dt  seconds
     */
    void updateJump( const InputS &in, float dt );

    /**
     * @brief The score is shown.
     * @param[in] in  controls
     */
    void updateResult( const InputS &in );

    /**
     * @brief The pause menu.
     * @param[in] in  controls
     */
    void updatePause( const InputS &in );

    /**
     * @brief Into the photo mode.
     * @param[in] from    the view it starts from
     * @param[in] target  what it turns round and is sharp on (the athlete)
     */
    void startPhoto( const Camera3D &from, Vector3 target );

    /** @return this competition's weather seed (eventWeather(); 0 outside a series) */
    unsigned weatherSeed() const;

    /** @return the middle of the jumper's body as shown */
    Vector3 jumperCentre() const;

    /**
     * @brief The photo mode's controls: turn, move off, zoom, the depth of field, a picture.
     * @param[in] in  the input
     * @param[in] dt  seconds
     * @return still on (false: it was left)
     */
    bool updatePhoto( const InputS &in, float dt );

    /** @return its depth of field's strength for the renderer */
    float photoAperture() const;

    /** @brief After its picture: saves it if asked, then its help over it. */
    void finishPhoto();

    /** @brief The photo mode's help and the last picture's name. */
    void drawPhoto();

    /** @return the photo mode is asked for now (its button, --photo-at) */
    bool photoWanted();

    /** @return the view the jump is seen from now */
    const Camera3D &jumpView() const;

    /**
     * @brief The sound follows the jump.
     * @param[in] dt  seconds
     */
    void updateSound( float dt );

    /**
     * @brief --pose: holds one posture for a close look.
     * @param[in] dt  seconds
     */
    void updatePoseView( float dt );

    /**
     * @brief Snow flies.
     * @param[in] dt  seconds
     */
    void updateParticles( float dt );

    /**
     * @brief The jumper's body after its pose: his breath in the cold, the snow a fall leaves on his suit.
     * @param[in] dt  seconds
     */
    void updateBody( float dt );

    /**
     * @brief Throws up snow.
     * @param[in] at     where
     * @param[in] count  how many particles
     * @param[in] speed  how fast they go
     * @param[in] along  the direction of travel
     */
    void spray( Vector3 at, int count, float speed, Vector3 along );

    /** @return the jumper's model matrix (the ski frame) */
    Matrix jumperMatrix() const;
    /** @return the jumper's matrix as shown: in the replay the recorded one */
    Matrix shownJumper() const { return m_replay ? m_replayFrame.m_m : jumperMatrix(); }
    /**
     * @brief Records this moment of the jump.
     * @param[in] dt  seconds
     */
    void recordJump( float dt );
    /**
     * @brief The slow motion of the jump: its moment, its camera; any button ends it.
     * @param[in] in  controls
     * @param[in] dt  seconds
     */
    void updateReplay( const InputS &in, float dt );

    /** @brief Draws the 3D scene. */
    void drawScene();

    /** @brief Paints the take-off zone on the table (difficulties with the take-off bar). */
    void drawTakeoffZone();

    /**
     * @param[in] from  the page left (MenuPageE)
     * @return the index of the item that opened it, on the page shown now
     */
    int openerIndex( int from ) const;

    /** @return how many players' jumps a round of the competition has (two players, or a team's jumpers) */
    int humansPerRound() const { return m_inCompetition && m_competition.teams() ? m_teamHumans : m_settings.m_players; }

    /**
     * @brief The team competition's standings.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] a  fade 0..1
     */
    void drawTeamStandings( float x, float y, float a );

    /** @brief The Nordic combined's race after its jumping: the starting order, then the course. */
    void startNordicRace();

    /** @brief Starts the day's challenge: its hill, its wind, the field's points in the same conditions. */
    void startDaily();

    /** @brief Leaves it: the difficulty and the hill chosen before. */
    void endDaily();

    /** @brief Starts the day's challenge of the discipline in the menu: its place and weather by the date. */
    void startDailySport();

    /**
     * @brief A daily challenge's race is over: its place counts as a try (three a day), the best is kept.
     * @param[in] finished  it went to its end
     * @param[in] place     the player's place
     * @param[in] field     how many were in it
     */
    void finishDailySport( bool finished, int place, int field );

    /**
     * @param[in] discipline  a DisciplineE
     * @return the last days' results of the discipline's daily challenge, newest first (date, best place, field)
     */
    std::vector<std::array<int, 3>> dailyHistory( int discipline ) const;

    /**
     * @param[in] points  a result
     * @return its place among the day's computer field (1 the best)
     */
    int dailyPlace( float points ) const;

    /** @brief The World Cup season between its races: the running order with the player's places, the standings. */
    void drawSeason();

    /** @brief The career's slots: the list, then the screens of GameCareer.cpp open from there. */
    void openCareer();
    /** @brief Draws the career's screen (slots, creating an athlete, the hub, the season's end, the retirement). */
    void drawCareer();
    /**
     * @brief The career's screens.
     * @param[in] in  controls
     */
    void updateCareer( const InputS &in );
    /** @brief Makes the games' machinery run the career's season (calendar, athlete's look and difficulty). */
    void careerRun();
    /** @brief The career's race is over: points, form, experience; on to the hub or the season's end. */
    void careerFinished( int place );
    /** @brief A training drill is over: the form rises, back to the hub. */
    void careerDrillDone( bool done );
    /** @brief Starts the training drill of the next race's discipline (the hub's training entry). */
    void careerTrain();
    /**
     * @brief Starts a drill of the training camp (Career.h, CampS).
     * @param[in] drill  which of its drills
     */
    void careerCampDrill( int drill );
    /** @brief Leaves the career for the title menu (it is saved). */
    void careerLeave();
    /** @brief The settings, the boost and the player's name as they were before the career. */
    void careerRestore();
    /** @brief Starts a new athlete in the slot: the creating's screen. */
    void careerCreate( int slot );
    /** @brief The athlete is made: the first season. */
    void careerBeginNew();
    /** @return the drill of the next race can be trained (and what it is called) */
    bool careerDrillOf( std::string *name = nullptr ) const;
    /** @brief The next race goes. */
    void careerStartEvent();
    /** @brief Saves the career in its slot. */
    void careerSave();
    /** @brief Reads what the slots hold. */
    void careerReadSlots();
    /** @brief Draws the season's calendar and the standings (the hub's, the season end's). */
    void drawCareerSeason( float a, bool compact );
    /** @brief The sponsors' looks of goals reached go into the settings (every part of the game can wear them). */
    void careerLooksToSettings();

    /** @brief Opens the party evening's set-up (--party N goes on to the first event). */
    void openParty();
    /** @brief The party's screens: set up, the table between two events, the hand-over, the end. */
    void updateParty( const InputS &in );
    /** @brief Draws the party's screens. */
    void drawParty();
    /** @brief The player up runs his turn of the event coming (the games' machinery starts the sport). */
    void partyStartRun();
    /** @brief A turn is over: the next player, or the points and the table; the end after the last event. */
    void partyFinished( int place );
    /** @brief Leaves the evening for the title menu. */
    void partyLeave();
    /** @brief The settings and the players' names as they were before the evening. */
    void partyRestore();

    /** @brief The statistics' page: what was done how often, the records and how they grew. */
    void drawStats();
    /** @brief The credits' page: the game's author, the libraries, bodies and motions, and what was generated with AI. */
    void drawCredits();
    /** @brief Opens the page of the ghosts to share: reads the own best runs and the import folder. */
    void openGhostPage();
    /**
     * @brief The ghosts' page: export an own run, choose an imported one to race against, back.
     * @param[in] in  controls
     */
    void updateGhostPage( const InputS &in );
    /** @brief Draws the ghosts' page (over the title's background). */
    void drawGhostPage();

    /** @return the guided jump is on for this jump */
    bool guiding() const;

    /** @return the guided jump's clock at this moment (1 normal, below at its key moments) */
    float guideSlow() const;

    /** @return what the guided jump says now (empty: nothing) */
    std::string guideText() const;

    /**
     * @brief The guided play's panel at the top: what to do now.
     * @param[in] text  the hint (empty: nothing is drawn)
     */
    void drawGuidePanel( const std::string &text, float height = 0.12f );

    /** @brief The title menu. */
    void drawTitle();
    /** @brief The HUD on the bar. */
    void drawGate();
    /** @brief The HUD of the jump. */
    void drawJump();
    /** @brief The score board. */
    void drawResult();
    /** @brief The pause menu. */
    void drawPause();
    /**
     * @brief The competition's standings.
     * @param[in] x  left
     * @param[in] y  top
     * @param[in] a  opacity
     */
    void drawStandings( float x, float y, float a );
    /** @brief The wind gauge. */
    void drawWindGauge( float x, float y, float head );

    /** @return the name of the action button (A, or the space bar) */
    std::string actionKey() const { return actionName( m_gamepad, m_settings ); }
    /** @return the name of the back button (B, or Esc) */
    std::string backKey() const { return backName( m_gamepad, m_settings ); }

    /** @return the jump is the player's (not the demo's) */
    bool playerJumps() const { return !m_pilot; }

    // ---- The test modes (GameTech.cpp)
    /** @brief Starts the mode the command line asks for (called when the game is loaded). */
    void techInit();
    /**
     * @brief Before the frame's own input: the mode's player takes the controls (a fuzz's random one, a soak's and a
     *        sweep's change of discipline and place).
     * @param[in,out] in  the controls the devices gave; the mode may replace them
     * @param[in]     dt  seconds
     */
    void techInput( InputS &in, float dt );
    /** @brief Back to a plain menu: everything that runs is ended (a soak and a sweep move on from there). */
    void techToTitle();
    /**
     * @brief Starts a discipline's demo at a place, from the menu.
     * @param[in] discipline  a DisciplineE
     * @param[in] place       the place's index (hill, course, track, venue)
     */
    void techStart( int discipline, int place );
    /** @return the number of places of a discipline */
    int techPlaces( int discipline );
    /** @return a number that changes whenever the screen does (the state, the page, the sport, the overlays) */
    int techSignature() const;
    /** @return the screen is the main menu with nothing over it */
    bool techAtHome() const;
    /** @brief A soak's CSV line and the step to the next discipline. @param[in] dt seconds */
    void techSoak( float dt );
    /** @brief A fuzz's player and its watch for soft-locks. @param[in,out] in the controls @param[in] dt seconds */
    void techFuzz( InputS &in, float dt );
    /** @brief A sweep's jobs. @param[in] dt seconds */
    void techSweep( float dt );
};

}   // namespace coldgold
