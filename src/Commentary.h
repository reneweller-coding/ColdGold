/**
 * @file Commentary.h
 * @brief What the stadium announcer and the television commentator say, and which music plays: the sports call it
 *        with one line at their key moments (a start, a split, a finish, a fall), the game once a frame with the
 *        scene. The announcer's calls are composed from spoken parts (numbers 0-300, "Komma", "Meter", the places,
 *        the nations), the commentator picks one of a group of lively reactions, never the same twice in a row and
 *        with a cooldown, so the commentary never chatters. Player names are never spoken: start numbers and
 *        nations instead. The voices follow the game's language.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Race.h"

#include <deque>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace coldgold
{

struct SettingsS;

/** @brief Where the game is, for the music. */
enum class SceneE : int
{
    MENU = 0,       ///< the title menu: the main theme
    GAMES = 1,      ///< the winter games' or the season's overview
    EVENT = 2,      ///< at a venue: the loudspeakers' music between the runs
    CEREMONY = 3    ///< the victory ceremony: the anthem
};

/** @brief The loudspeakers' music at a venue. */
enum class VenueE : int
{
    STADIUM = 0,   ///< energetic pop rock in the finish area
    BRASS = 1,     ///< a Bavarian brass band (Eisstock, the curling park)
    NIGHT = 2      ///< a cool electronic beat (the night events, ski cross)
};

/** @brief How a start is called. */
enum class GoE : int
{
    COURSE = 0,   ///< "Achtung! ... Abfahrt frei!"
    TRACK = 1,    ///< "Bahn frei!"
    LIGHT = 2,    ///< "Die Ampel steht auf Grün!" (ski jumping)
    MARKS = 3,    ///< "Auf die Plätze!" (speed skating, short track)
    SET = 4,      ///< "Fertig!"
    QUIET = 5     ///< nothing said: the run begins (the music goes)
};

/** @brief What a result is measured in. */
enum class UnitE : int
{
    TIME = 0,     ///< seconds: "eine Minute zweiundfünfzig Komma drei vier"
    METRES = 1,   ///< metres: "hundertachtunddreißig Komma fünf Meter"
    POINTS = 2,   ///< points: "hundertzwölf Komma vier Punkte"
    NONE = 3      ///< no value said (only the place)
};

/** @brief A best the announcer calls out. */
enum class BestE : int
{
    NONE = 0,       ///< none
    TIME = 1,       ///< "Neue Bestzeit!"
    DISTANCE = 2,   ///< "Neue Bestweite!"
    SCORE = 3,      ///< "Neue Bestleistung!"
    HILL = 4,       ///< "Neuer Schanzenrekord!"
    TRACK = 5,      ///< "Neuer Bahnrekord!"
    COURSE = 6      ///< "Neuer Streckenrekord!"
};

/** @brief A round of a knock-out event, or the last lap. */
enum class RoundE : int
{
    EIGHTH = 0,        ///< "Achtelfinale!"
    QUARTER = 1,       ///< "Viertelfinale!"
    SEMI = 2,          ///< "Halbfinale!"
    SMALL_FINAL = 3,   ///< "Kleines Finale!"
    FINAL = 4,         ///< "Finale!"
    LAST_LAP = 5       ///< "Letzte Runde!"
};

/** @brief The commentator's reactions (each a group of lines in assets/voice/<language>/). */
enum class ReactE : int
{
    GREAT = 0,     ///< "Was für ein Lauf!", "Weltklasse!" ...
    GOOD,          ///< "Sauber gemacht." ...
    CLOSE,         ///< "Das wird eng!" ...
    BAD,           ///< "Da war mehr drin." ...
    FAST,          ///< "Was für ein Tempo!" ...
    AIR,           ///< "Weit, weit, weit!" ...
    START,         ///< "Los geht's!" ...
    FALL,          ///< "Sturz!" ...
    TELEMARK,      ///< "Telemark!" ...
    TAKEOFF,       ///< "Perfekter Absprung!" ...
    LEAD,          ///< "Platz eins!", "Das ist die neue Führung!" ...
    MISS,          ///< biathlon: "Daneben!"
    CLEAN,         ///< biathlon: "Alle getroffen, fehlerfrei!"
    OVERTAKE,      ///< "Und vorbei!"
    PHOTO,         ///< "Fotofinish!"
    GATE,          ///< "Tor verpasst!"
    OUT,           ///< "Das war's, ausgeschieden."
    CU_GOOD,       ///< curling: "Guter Stein!"
    CU_TAKEOUT,    ///< "Schöner Takeout!"
    CU_DOUBLE,     ///< "Ein doppelter Takeout!"
    CU_HOUSE,      ///< "Der liegt im Haus!"
    CU_BUTTON,     ///< "Mitten auf den Button!"
    CU_GUARD,      ///< "Ein guter Guard."
    CU_LIGHT,      ///< "Zu kurz."
    CU_HEAVY,      ///< "Zu lang, der geht durch."
    CU_STEAL,      ///< "Ein gestohlener Punkt!"
    CU_SWEEP,      ///< "Da wird kräftig gewischt!"
    CU_LASTEND,    ///< "Das letzte End!"
    ES_DAUBE,      ///< Eisstock: "Ganz nah an der Daube!"
    ES_HIT,        ///< "Treffer! Der fliegt raus!"
    ES_DAUBEMOVE,  ///< "Die Daube wandert!"
    ES_GOOD,       ///< "Ein schöner Schuss!"
    ES_SHORT,      ///< "Der bleibt zu kurz."
    ES_LONG,       ///< "Zu weit!"
    ES_KEHRE,      ///< "Die Kehre ist entschieden!"
    ES_LIES,       ///< "Der liegt gut!"
    COUNT
};

/** @brief The announcer, the commentator and the music (one per game; commentary() gives it). */
class Commentary
{
public:
    /**
     * @brief Starts the sound (the music and voice stream; without a device nothing is said or played).
     * @param[in] device  the audio device is open
     */
    void init( bool device );

    /** @brief Stops it (before the audio device closes). */
    void shutdown();

    /**
     * @brief Once a frame: the levels and options, the music of the scene, a fanfare's ducking; the synthesised
     *        sound (the crowd, the wind) steps back under a voice and, in the ceremony, under the anthem.
     * @param[in]     scene     where the game is
     * @param[in]     settings  the options (music, commentary, volumes)
     * @param[in]     demo      the computer plays (no music, as before)
     * @param[in,out] audio     the synthesised sound (its fanfares duck the music; its volume is set here)
     * @param[in]     dt        seconds
     */
    void frame( SceneE scene, const SettingsS &settings, bool demo, Audio &audio, float dt );

    /** @return the generated music is there (else the synthesised title tune plays) */
    static bool hasMusic();

    /**
     * @brief A venue begins (a sport, a hill): its loudspeakers' music plays until the first start.
     * @param[in] discipline  DisciplineE
     * @param[in] weather     WeatherE (the night: the electronic beat)
     * @param[in] place       the discipline's place (curling: 1 the park: the brass band)
     */
    void enter( int discipline, int weather, int place );

    /**
     * @brief Another music for this venue.
     * @param[in] venue  which
     */
    void venue( VenueE venue );

    /**
     * @brief A programme's own music (figure skating): while set it plays at full level in place of the venue's and the
     *        race's, whatever else happens; "" gives the music back to the venue.
     * @param[in] cue  assets/music/<cue>.ogg, or ""
     */
    void programme( const std::string &cue ) { m_programme = cue; }

    /**
     * @brief The loudspeakers' music between the runs: on (after what is being said) or off (a run is on).
     * @param[in] on  it plays
     */
    void between( bool on );

    /**
     * @brief The announcer: "Startnummer elf, aus Norwegen."
     * @param[in] bib     the start number (0: none)
     * @param[in] nation  three letters ("" the players: Germany)
     */
    void startNumber( int bib, const std::string &nation );

    /**
     * @brief The start is called; the loudspeakers' music goes.
     * @param[in] kind  how
     */
    void go( GoE kind );

    /**
     * @brief The announcer: "Zwischenzeit: zwölf Hundertstel vor."
     * @param[in] delta  seconds against the best (below 0: ahead)
     */
    void split( float delta );

    /**
     * @brief A run's result: the announcer calls the value and the place (and a best), the commentator gives a
     *        verdict, then the loudspeakers' music comes back.
     * @param[in] value   the time, the distance or the points
     * @param[in] unit    which
     * @param[in] place   the place now (0: none said)
     * @param[in] field   how many are in the field (for the verdict; 0 unknown)
     * @param[in] best    a best to call
     * @param[in] behind  seconds (or metres, points) behind the leader where that is known (below 0: unknown)
     */
    void finish( float value, UnitE unit, int place, int field, BestE best, float behind = -1.0f );

    /**
     * @brief A player of a race at the start: the run ("Lauf zwei", from the second on), the start number, the nation.
     * @param[in] race   the race
     * @param[in] human  the player up
     */
    void raceStart( const Race &race, int human );

    /**
     * @brief A player of a race has finished (Race::humanFinished called): the time of the counted runs, the place,
     *        a best, the verdict; out of the race the commentator says so.
     * @param[in] race   the race
     * @param[in] human  the player
     * @param[in] best   a best to call
     */
    void raceFinish( const Race &race, int human, BestE best );

    /**
     * @brief The announcer: a place alone ("Platz drei").
     * @param[in] place  1..30
     */
    void place( int place );

    /**
     * @brief The announcer: a best.
     * @param[in] kind  which
     */
    void best( BestE kind );

    /**
     * @brief The announcer: a round of a knock-out event, or the last lap.
     * @param[in] kind  which
     */
    void round( RoundE kind );

    /**
     * @brief The announcer: "Lauf zwei".
     * @param[in] n  the run (1..)
     */
    void run( int n );

    /**
     * @brief The announcer: an end of curling or a Kehre of Eisstock, and its points.
     * @param[in] n       the end (1..)
     * @param[in] kehre   Eisstock's Kehre (else curling's end)
     * @param[in] points  the points scored in it (0: none said)
     */
    void end( int n, bool kehre, int points );

    /**
     * @brief The commentator reacts (with a chance, a cooldown and never the same line twice in a row).
     * @param[in] kind    what
     * @param[in] chance  0..1 how likely
     */
    void react( ReactE kind, float chance = 1.0f );

    /**
     * @brief The commentator's verdict on a run (after the announcer's calls).
     * @param[in] place   the place (1 the lead)
     * @param[in] field   the field's size (0 unknown)
     * @param[in] behind  behind the leader (below 0: unknown)
     */
    void verdict( int place, int field, float behind );

    /**
     * @brief The leader's lap, once a frame: the announcer calls the last lap once.
     * @param[in] lap   the lap being skated (0 the first)
     * @param[in] laps  how many
     */
    void lap( int lap, int laps );

    /**
     * @brief The player's position in a pack race, once a frame (0 the lead): a place won is an overtaking move for
     *        the commentator (not in the first seconds after the start, where the field sorts itself).
     * @param[in] pos  the position now (below 0: not racing)
     */
    void position( int pos );

    /**
     * @brief The commentator's verdict on a heat of a knock-out event or a duel (after the announcer's calls).
     * @param[in] won     the player goes on (won the duel, among the heat's first)
     * @param[in] margin  seconds to the next one (below 0: unknown)
     */
    void duel( bool won, float margin );

    /**
     * @brief A competition is over: a jingle for the podium or the results, then the loudspeakers' music.
     * @param[in] podium  its first three (the players' places among them)
     */
    void competitionOver( const PodiumS &podium );

    /** @brief The games' opening begins: its own piece of music, if music is on and the piece has been made. */
    void openingMusic();

    /**
     * @brief The victory ceremony: "Meine Damen und Herren, die Siegerehrung!", bronze, silver, gold.
     * @param[in] podium  its first three
     */
    void ceremony( const PodiumS &podium );

    /**
     * @brief The winter games' or the season's overview, once a frame: the opening, the players' medals, what
     *        comes next, the end (each said once).
     * @param[in] stage   the competitions done
     * @param[in] count   the competitions of the programme
     * @param[in] season  the World Cup season (else the winter games)
     * @param[in] next    the next competition's DisciplineE (-1 none)
     * @param[in] last    the last competition's podium (null: none yet)
     */
    void games( int stage, int count, bool season, int next, const PodiumS *last );

    /** @return what the announcer and the commentator were asked to say so far (the offline render prints it) */
    std::vector<std::string> &log() { return m_log; }

    /**
     * @brief Keeps the lines asked for in log() (the offline render).
     * @param[in] on  keep them
     */
    void setLogging( bool on ) { m_logging = on; }

    /** @return the words being spoken this moment, for the subtitles ("" nothing) */
    const std::string &subtitle() const { return m_subtitle; }

    /**
     * @param[in] parts  a call's parts (the names of the voice files; "" a pause)
     * @return its words in the language in use, as the subtitle shows them (the texts of assets/voice/<language>/subtitles.txt)
     */
    std::string subtitleOf( const std::vector<std::string> &parts );

private:
    /**
     * @brief Says a line when the commentary is on.
     * @param[in] parts      its parts
     * @param[in] tv         the commentator (else the announcer)
     * @param[in] maxWait    how long it may wait
     * @param[in] droppable  dropped when another line is speaking
     * @param[in] delay      not before
     * @return it was asked for
     */
    bool say( const std::vector<std::string> &parts, bool tv, float maxWait, bool droppable = false, float delay = 0.0f );

    /**
     * @brief The commentator's line of a group.
     * @param[in] kind       the group
     * @param[in] chance     how likely
     * @param[in] droppable  only when nothing else is said (a live moment)
     * @param[in] maxWait    how long it may wait
     */
    void tv( ReactE kind, float chance, bool droppable, float maxWait );

    /** @brief Counts the commentator's lines of each group in the language in use. */
    void countGroups();

    /** @return 0..1 */
    float uniform();

    SceneE      m_scene = SceneE::MENU;      ///< where the game is
    VenueE      m_venue = VenueE::STADIUM;   ///< the venue's music
    bool        m_voices = true;             ///< the commentary option
    bool        m_music = true;              ///< music wanted (the option, not in the demo)
    std::string m_programme;                 ///< a programme's own music (programme()), or none
    bool        m_between = false;           ///< the loudspeakers' music wanted
    float       m_betweenAt = 0.0f;          ///< not before (s)
    float       m_runAt = -99.0f;            ///< when the run on began (the dynamic score builds from it)
    float       m_bump = 0.0f;               ///< 0 .. 1 how much has happened lately (a swell on the score, fading)
    bool        m_sting = false;             ///< a photo finish's stab is to sound
    bool        m_winner = false;            ///< the player has won: the music is up and bright after the finish
    float       m_time = 0.0f;               ///< seconds
    int         m_fanfares = -1;             ///< the fanfares seen
    int         m_lang = -1;                 ///< the language the groups were counted in
    int         m_groups[static_cast<int>( ReactE::COUNT )] = {};   ///< lines per group
    int         m_last[static_cast<int>( ReactE::COUNT )][2] = {};  ///< the group's last two picks (1-based)
    std::string m_lastTv;                    ///< the commentator's last line
    float       m_tvAt = -100.0f;            ///< when the commentator last spoke (asked)
    float       m_synthDuck = 1.0f;          ///< the synthesised sound's level under the voices (eased)
    std::vector<float> m_tvTimes;            ///< the commentator's lines of the last minute
    int         m_gamesSeen = -1;            ///< the overview's stage already spoken about
    int         m_position = -1;             ///< the player's position in a pack (-1 none)
    int         m_lap = -1;                  ///< the lap seen last (-1 none)
    int         m_bib = -1;                  ///< the start number called last
    float       m_bibAt = -100.0f;           ///< when
    float       m_goAt = -100.0f;            ///< when the last run started
    unsigned    m_seed = 0x2545F491u;        ///< the picks' randomness
    std::vector<std::string> m_log;          ///< the lines asked for, when logging (the offline render)
    std::map<std::string, std::string> m_texts;   ///< the subtitle texts of the language in use
    int         m_textsLang = -1;            ///< ... which language they are of
    std::deque<std::pair<unsigned, std::string>> m_said;   ///< the lines given to the voices: their number and words
    unsigned    m_serial = 0;                ///< the last line's number
    std::string m_subtitle;                  ///< what is spoken now
    float       m_subtitleUntil = 0.0f;      ///< a silent logging run: until when it stands (s)
    bool        m_logging = false;           ///< keep them
};

/** @return the game's commentary */
Commentary &commentary();

}   // namespace coldgold
