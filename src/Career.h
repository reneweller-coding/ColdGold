/**
 * @file Career.h
 * @brief The career: one athlete through ten seasons. Every season is a calendar built from the games' machinery
 *        (World Cup races in every discipline, the world championships every other year, the winter games every fourth
 *        season), travelling through the nations of the resorts, with a form that rises and falls, skills of each sport
 *        that grow with experience and a training focus, named rivals with a head-to-head count, a newspaper's headlines
 *        after every event, sponsor goals that unlock looks, a World Cup standing, a ranking, a sponsor, and at the end a
 *        summary. This file is only the data and the rules (no window), so the checks can play whole careers; the screens
 *        are in GameCareer.cpp, the pool of events in CareerPool.cpp, the rivals, headlines and goals in CareerNews.cpp.
 * @author Rene Weller
 */
#pragma once

#include <iosfwd>
#include <string>
#include <vector>

namespace coldgold
{

struct VerdictS;

/** @brief How many save slots there are. */
constexpr int CareerSlots = 3;

/** @brief How many seasons a career lasts (then the athlete retires). */
constexpr int CareerSeasons = 10;

/** @brief How many named rivals a career has (the World Cup standing's field). */
constexpr int CareerRivalCount = 10;

/** @brief How many side sports an athlete may have beside the main sport. */
constexpr int CareerMaxSides = 2;

/** @brief The speed skating places: a venue and a distance in one number (SpeedSkating.h's SpeedPlaces, the team pursuit, the 500 m). */
constexpr int CareerSkatePlaces = 6, CareerSkateTeam = 5, CareerSkate500 = 0;

/** @brief A ski jumping place at or above this is the team competition on the hill (place minus this). */
constexpr int TeamJumpFlag = 100;

/** @brief The skills (experience in the sports they belong to makes them grow; the first three are the oldest). */
enum SkillE : int
{
    SK_TAKEOFF,   ///< ski jumping: the perfect take-off window gets a little wider
    SK_TUCK,      ///< downhill and giant slalom: the tuck is a little more slippery (less drag)
    SK_STAMINA,   ///< biathlon: the legs go sour at a higher pulse; sprint and ski mountaineering: wider timing windows
    SK_EDGE,      ///< slalom, parallel, ski cross, moguls: wider timing windows of the turns and jumps
    SK_START,     ///< bob, skeleton, luge: wider timing windows of the push and the line
    SK_GLIDE,     ///< speed skating and short track: wider timing windows of the stride and the passes
    SK_AIR,       ///< aerials, big air, halfpipe: wider timing windows of the take-off and the landing
    SK_TOUCH,     ///< curling and Eisstock: wider timing windows of the weight
    SK_COUNT
};

/** @brief The highest level of a skill. */
constexpr int SkillMaxLevel = 8;

/** @brief Experience points for one level. */
constexpr int SkillXpPerLevel = 150;

/** @brief How the calendar's races count. */
enum class CalKindE : int
{
    CUP = 0,      ///< a World Cup race: World Cup points
    WORLDS = 1,   ///< the world championships: medals and ranking points
    GAMES = 2     ///< the winter games: medals and ranking points
};

/** @brief One race of the calendar. */
struct CalEventS
{
    int      m_discipline = 0;   ///< a DisciplineE
    int      m_place = 0;        ///< where (the discipline's own list; a team format's place; TeamJumpFlag + hill)
    CalKindE m_kind = CalKindE::CUP;   ///< how it counts
};

/** @brief A rival in the World Cup standing (a named computer athlete who appears in the results). */
struct CareerRivalS
{
    std::string m_name;            ///< shown name
    std::string m_nation;          ///< three letters
    float       m_strength = 0.5f; ///< all-round strength 0..1
    int         m_points = 0;      ///< World Cup points of the season so far
    int         m_rank = 0;        ///< ranking points (over the seasons)
    int         m_beat = 0;        ///< events in which the player was ahead of him (all seasons)
    int         m_lost = 0;        ///< events in which he was ahead of the player
};

/** @brief What a headline is about (the text is made from the kind and the numbers, in the language in use). */
enum NewsKindE : int
{
    NEWS_WIN,          ///< the player won
    NEWS_PODIUM,       ///< a podium place
    NEWS_TOP10,        ///< a good place
    NEWS_MID,          ///< a place in the field
    NEWS_DNF,          ///< did not finish
    NEWS_RIVAL_WON,    ///< a rival won (or was ahead of the player on the podium)
    NEWS_BEAT_RIVAL,   ///< the player was ahead of his rival
    NEWS_LEAD,         ///< the player takes the lead of the World Cup
    NEWS_STREAK,       ///< podium places in a row
    NEWS_MEDAL,        ///< a medal at the worlds or the games
    NEWS_GOAL,         ///< a sponsor's goal reached
    NEWS_DUEL,         ///< the head-to-head with a rival is even or turns
    NEWS_SEASON,       ///< the season's end
    NEWS_KINDS
};

/** @brief One headline: numbers only, so that it can be told in either language (and kept in the file). */
struct NewsS
{
    int m_kind = NEWS_MID;   ///< a NewsKindE
    int m_discipline = 0;    ///< the event's discipline
    int m_place = 0;         ///< the event's place (venue)
    int m_result = 0;        ///< the player's place (0: did not finish)
    int m_rival = -1;        ///< the rival the headline is about (-1: none)
    int m_extra = 0;         ///< a number the kind needs (the streak, the goal's number, the standing)
    int m_season = 0;        ///< the season it happened in
};

/** @brief What a sponsor's goal asks. */
enum GoalKindE : int
{
    GOAL_PLACE,     ///< a place among the first m_target in a race of m_discipline
    GOAL_WINS,      ///< m_target wins this season
    GOAL_PODIUMS,   ///< m_target podium places this season
    GOAL_RIVAL,     ///< ahead of rival m_param in m_target events this season
    GOAL_PERFECT,   ///< a perfect take-off in m_target jumps in a row
    GOAL_STREAK,    ///< m_target podium places in a row
    GOAL_KINDS
};

/** @brief A sponsor's goal of the season. */
struct GoalS
{
    int  m_kind = GOAL_WINS;   ///< a GoalKindE
    int  m_discipline = 0;     ///< GOAL_PLACE: the discipline
    int  m_target = 1;         ///< the number it asks
    int  m_param = 0;          ///< GOAL_RIVAL: the rival
    int  m_progress = 0;       ///< how far (GOAL_PLACE: 1 when reached)
    bool m_done = false;       ///< reached
};

/** @brief A line of an event's result table (what the career screen shows after the race). */
struct ResultRowS
{
    int         m_place = 0;       ///< the place
    std::string m_name;            ///< the athlete
    std::string m_nation;          ///< three letters
    int         m_rival = -1;      ///< a rival's number (-1: no rival)
    bool        m_me = false;      ///< the player
    int         m_points = 0;      ///< World Cup points of the place (a cup race)
};

/** @brief What the last event brought: the table, the headline, the goals reached (not kept in the file). */
struct CareerLastS
{
    bool                    m_valid = false;   ///< there is a result to show
    int                     m_event = 0;       ///< its number in the calendar
    int                     m_place = 0;       ///< the player's place (0: did not finish)
    int                     m_points = 0;      ///< World Cup points won
    std::vector<ResultRowS> m_rows;            ///< the table: the first ten, then the player
    NewsS                   m_news;            ///< the headline
    std::vector<int>        m_goals;           ///< the goals reached in this event
    int                     m_look = -1;       ///< a look the goal unlocked (-1: none)
    int                     m_wax = -1;        ///< the wax the athlete raced on (WaxE; -1: none, not a snow sport)
    int                     m_waxFit = -1;     ///< how it suited the snow (careerWaxFit(); -1: none)
    std::vector<int>        m_duels;           ///< the rivals of the sport that raced (their numbers)
};

/** @brief The ski waxes (and the snowboard's base) the athlete may choose before a race on snow, cold to wet. */
enum WaxE : int
{
    WAX_COLD,        ///< hard, for cold dry snow (below about -10 degrees)
    WAX_UNIVERSAL,   ///< for the middle (-10 to -5 degrees)
    WAX_WARM,        ///< soft, for snow near freezing (-5 to -1.5 degrees)
    WAX_WET,         ///< with fluor and structure, for wet and new snow
    WAX_COUNT
};

/** @brief How many drills a training camp has. */
constexpr int CampDrills = 3;

/** @brief How many camps there are to name (campName()). */
constexpr int CampNames = 8;

/**
 * @brief A training camp between two seasons: three short drills of the athlete's sports (the existing training drills,
 *        ten tries each) with a goal; each raises the skill of its sport a little, more when the goal is reached.
 */
struct CampS
{
    int m_season = -1;                            ///< the season it comes before (-1: none open)
    int m_name = 0;                               ///< which camp (campName())
    int m_drill[CampDrills] = { -1, -1, -1 };     ///< the drills' disciplines (D_JUMP: the take-off), -1 none
    int m_result[CampDrills] = { -1, -1, -1 };    ///< the good tries of each (-1: not done yet)
};

/** @brief The snow of a race: what the weather and the day made of it (no window: CareerCamp.cpp). */
struct SnowS
{
    int   m_weather = 0;           ///< the race's weather (WeatherE)
    float m_temp = -6.0f;          ///< the snow's temperature (degrees)
    int   m_best = WAX_UNIVERSAL;  ///< the wax that suits it (WaxE)
    bool  m_new = false;           ///< new snow (snowfall, a blizzard)
};

/** @brief A finished season, for the summary. */
struct CareerSeasonS
{
    int m_year = 1;        ///< the season's number
    int m_place = 0;       ///< the final place in the World Cup
    int m_points = 0;      ///< the World Cup points
    int m_medals[3] = {};  ///< gold, silver, bronze at the world championships and the games
    int m_wins = 0;        ///< races won
};

/** @brief The athlete and everything the career has kept. */
struct CareerS
{
    bool        m_used = false;          ///< there is a career in this slot
    std::string m_name = "Alex";         ///< the athlete's name (UTF-8)
    std::string m_nation = "GER";        ///< three letters
    bool        m_female = false;        ///< the body
    int         m_look = 0;              ///< the look (DesignS)
    int         m_main = -1;             ///< the main discipline (a DisciplineE), -1 an all-rounder
    std::vector<int> m_sides;            ///< the side sports (up to CareerMaxSides disciplines beside the main one)
    int         m_difficulty = 1;        ///< the difficulty of the career
    unsigned    m_seed = 1;              ///< the career's own randomness (rivals, results of the field)
    int         m_calVersion = 3;        ///< 1: the old calendar (a file of before the pool), 2: the pool's, 3: with snowboard cross and slopestyle
    int         m_season = 0;            ///< the season now (0 .. CareerSeasons - 1)
    int         m_event = 0;             ///< the next race of this season's calendar
    float       m_form = 0.5f;           ///< the day's form 0.1 .. 1 (0.5 normal)
    int         m_xp[SK_COUNT] = {};     ///< experience of each skill
    int         m_focus = -1;            ///< the skill the training camp works on (-1: none)
    int         m_trainings = 0;         ///< drills since the last race (only the first two count)
    int         m_points = 0;            ///< World Cup points of the season so far
    int         m_bonus = 0;             ///< ranking points of this season's medal races (worlds, games)
    int         m_rank = 0;              ///< ranking points: half of the last, plus the season's
    int         m_total = 0;             ///< World Cup points of all seasons
    int         m_sponsor = 0;           ///< the sponsor's level 0 .. 5
    bool        m_retired = false;       ///< the last season is over
    int         m_starts = 0;            ///< races
    int         m_wins = 0;              ///< races won
    int         m_podiums = 0;           ///< podium places
    int         m_cups = 0;              ///< overall World Cups won
    int         m_medals[3] = {};        ///< gold, silver, bronze at the world championships and the games
    int         m_bestSeasonPoints = 0;  ///< the most World Cup points of one season
    int         m_streak = 0;            ///< podium places in a row now
    int         m_bestStreak = 0;        ///< the longest run of podium places
    int         m_perfectRun = 0;        ///< perfect take-offs in a row now (the jumping's goal)
    int         m_goalLooks = 0;         ///< looks the sponsors' goals gave (bit n: the look 8 + n)
    int         m_goalsDone = 0;         ///< goals reached in all seasons
    std::vector<CareerRivalS>  m_rivals;    ///< the ten rivals
    std::vector<int>           m_places;    ///< the player's place in each race of this season so far (0: none)
    std::vector<CareerSeasonS> m_history;   ///< the finished seasons
    std::vector<GoalS>         m_goals;     ///< this season's sponsor goals
    std::vector<NewsS>         m_news;      ///< the latest headlines (the newest last, at most eight)
    CareerLastS                m_last;      ///< the last event's result (not in the file)
    int                        m_wax = WAX_UNIVERSAL;   ///< the wax chosen for the next race on snow (WaxE)
    CampS                      m_camp;      ///< the training camp before this season (open until done or left)
};

/** @brief What the skills and the form do to the sports (neutral by default). */
struct CareerBoostS
{
    float m_takeoff = 1.0f;     ///< times the perfect take-off window
    float m_tuckDrag = 1.0f;    ///< times the tuck's drag
    float m_pulseLimit = 0.0f;  ///< beats per minute more before the legs go sour
    float m_cueWindow = 1.0f;   ///< times the timing cue's windows (Cue.h)
    float m_glide = 1.0f;       ///< times the snow's friction under the player's skis or board (the wax)
};

/** @return the boost the running sport uses (neutral outside a career race) */
const CareerBoostS &careerBoost();

/**
 * @brief Sets the boost (the game does it before a career race and takes it back after it).
 * @param[in] b  the boost
 */
void setCareerBoost( const CareerBoostS &b );

/**
 * @param[in] discipline  a DisciplineE
 * @return how many places (hills, courses, tracks, venues) it has
 */
int careerPlacesOf( int discipline );

/** @return the disciplines a career is raced in: all twenty sports, in the menu's order */
const std::vector<int> &careerSports();

/**
 * @param[in] calVersion  a career's calendar version (CareerS::m_calVersion)
 * @return the disciplines its calendars are made of (version 2 without the ones added later, so that a career under way
 *         keeps its calendar)
 */
const std::vector<int> &careerSportsOf( int calVersion );

/**
 * @param[in] discipline  a DisciplineE
 * @return its places of the single race (a venue; for the skaters venue and distance), team formats left out
 */
std::vector<int> careerRacePlaces( int discipline );

/**
 * @param[in] discipline  a DisciplineE
 * @return its places of the team formats (team jumping, the ski cross team, the team pursuit, the mixed relay), none for the others
 */
std::vector<int> careerTeamPlaces( int discipline );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] place       a place of the discipline (or TeamJumpFlag + hill)
 * @return it is a team format's place
 */
bool careerIsTeamPlace( int discipline, int place );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] place       a place of the discipline
 * @return its name in the language in use
 */
std::string careerPlaceName( int discipline, int place );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] place       a place of the discipline
 * @return the nation of its resort, three letters ("" for a venue that has none)
 */
std::string careerPlaceNation( int discipline, int place );

/**
 * @param[in] discipline  a DisciplineE
 * @return the skill its races train (SkillE), -1 none
 */
int skillOfDiscipline( int discipline );

/**
 * @param[in] skill  a skill
 * @return its shown name (in the language in use)
 */
const char *skillName( int skill );

/**
 * @param[in] skill  a skill
 * @return what it does (in the language in use)
 */
const char *skillEffect( int skill );

/**
 * @param[in] c      the career
 * @param[in] skill  a skill
 * @return its level 0 .. SkillMaxLevel
 */
int skillLevel( const CareerS &c, int skill );

/**
 * @param[in] c  the career
 * @return the skills that matter to this athlete: those of the main sport and the side sports, the training focus, and
 *         the skill of the next event (each once)
 */
std::vector<int> careerSkillsShown( const CareerS &c );

/**
 * @param[in] c           the career
 * @param[in] discipline  the race's discipline
 * @return the boost in that race: skill by form, within fair limits (the take-off window and the timing cues at most 30 %
 *         wider, the tuck's drag at most 8 % lower, the pulse limit at most 10 beats higher)
 */
CareerBoostS careerBoostFor( const CareerS &c, int discipline );

/**
 * @param[in] c  the career
 * @return this season's calendar
 */
std::vector<CalEventS> careerCalendar( const CareerS &c );

/**
 * @param[in] c  the career (a fresh one)
 * @brief Starts the first season: the rivals and the standing.
 */
void careerBegin( CareerS &c );

/**
 * @brief A race is over: points, form, experience, medals, the rivals' places and the head-to-head, the goals, the
 *        headline, and on to the next race.
 * @param[in,out] c         the career
 * @param[in]     place     the player's place (0: did not finish)
 * @param[in]     field     how many raced
 * @param[in]     perfectEnd  ski jumping: the perfect take-offs in a row at the end of this race's jumps (0 for the others)
 * @param[in]     perfectAll  ski jumping: every jump of the race was perfect, so that the run in a row goes on from the last race
 */
void careerResult( CareerS &c, int place, int field, int perfectEnd = 0, bool perfectAll = false );

/**
 * @brief A training drill was done: the form rises a little (twice per race at most) and so does the experience.
 * @param[in,out] c     the career
 * @param[in]     done  the drill went to its end
 */
void careerTrained( CareerS &c, bool done );

/**
 * @param[in] c  the career
 * @return every race of the season has been run
 */
bool careerSeasonOver( const CareerS &c );

/**
 * @brief Closes the season: its line in the history, the ranking, the sponsor, the break over the winter (the form
 *        goes back towards normal), the next season's rivals and goals; after the tenth the athlete retires.
 * @param[in,out] c  the career
 */
void careerEndSeason( CareerS &c );

/**
 * @param[in] c  the career
 * @return the player's place in this season's World Cup standing (1 the first)
 */
int careerStanding( const CareerS &c );

/**
 * @param[in] c  the career
 * @return the player's place in the ranking over the seasons (1 the first)
 */
int careerRanking( const CareerS &c );

/**
 * @param[in] c     the career
 * @param[in] look  a look (DesignS)
 * @return the sponsor lets the athlete wear it (the first two are free; the last of the old ones needs an overall World
 *         Cup; the four above are the sponsors' goals' rewards)
 */
bool careerLookOpen( const CareerS &c, int look );

/**
 * @param[in] level  a sponsor level
 * @return its name (in the language in use)
 */
const char *sponsorName( int level );

/**
 * @param[in] c     the career
 * @return the next sponsor level needs this many World Cup points in all (0: the highest is reached)
 */
int sponsorNextAt( const CareerS &c );

/**
 * @param[in] c           the career
 * @param[in] discipline  a discipline
 * @return the three rivals of that sport: numbers into c.m_rivals (the same persons every season)
 */
std::vector<int> careerSportRivals( const CareerS &c, int discipline );

/**
 * @param[in] c           the career
 * @param[in] rival       a rival's number
 * @param[in] discipline  a discipline
 * @return his strength in that sport (his all-round strength with a lean towards his sports)
 */
float careerRivalStrength( const CareerS &c, int rival, int discipline );

/**
 * @param[in] c  the career
 * @param[in] n  a headline
 * @return its text in the language in use (a template filled from the career's names and places)
 */
std::string careerHeadline( const CareerS &c, const NewsS &n );

/**
 * @param[in] c  the career
 * @param[in] g  a goal
 * @return what it asks, in the language in use ("Top 5 in Big Air")
 */
std::string careerGoalText( const CareerS &c, const GoalS &g );

/**
 * @param[in] c  the career
 * @param[in] g  a goal
 * @return how far it is ("2 / 3")
 */
std::string careerGoalProgress( const CareerS &c, const GoalS &g );

/**
 * @brief Fills the season's sponsor goals (three, chosen from what the calendar holds so that each can be reached).
 * @param[in,out] c  the career (its calendar and rivals are set)
 */
void careerMakeGoals( CareerS &c );

/**
 * @param[in] slot  0 .. CareerSlots - 1
 * @return the file of the slot (UTF-8 path in the data folder)
 */
std::string careerFile( int slot );

/**
 * @brief Writes a career.
 * @param[out] out  the text
 * @param[in]  c    the career
 */
void writeCareer( std::ostream &out, const CareerS &c );

/**
 * @brief Reads a career (every number brought within its limits; a file of the old writing loads as it was).
 * @param[in]  in  the text
 * @param[out] c   the career
 * @return it was a career file
 */
bool readCareer( std::istream &in, CareerS &c );

/**
 * @param[in]  slot  the slot
 * @param[out] c     the career (unused when the slot is empty)
 * @return the slot holds a career
 */
bool loadCareer( int slot, CareerS &c );

/**
 * @brief Saves a career in its slot.
 * @param[in] slot  the slot
 * @param[in] c     the career
 * @return it was written
 */
bool saveCareer( int slot, const CareerS &c );

/**
 * @param[in] text  a career file's text
 * @return it is whole (the old writing, or the new with its end marker; one cut short is not)
 */
bool careerTextValid( const std::string &text );

/**
 * @brief Cuts a typed name to what the career keeps: no control characters, at most 16 letters.
 * @param[in] s  the text (UTF-8)
 * @return the name
 */
std::string careerCleanName( const std::string &s );

/**
 * @param[in] codepoint  a typed character
 * @return it may go into a name (letters, digits, space, a few signs)
 */
bool careerNameChar( int codepoint );

/**
 * @param[in] codepoint  a Unicode character
 * @return it as UTF-8
 */
std::string careerUtf8( int codepoint );

/**
 * @param[in] discipline  a DisciplineE
 * @return a wax is chosen for it: a race on snow where the glide counts (ski jumping, the alpine races but the parallel,
 *         ski cross, biathlon, the sprint, ski mountaineering, big air)
 */
bool careerWaxSport( int discipline );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] place       a place of it (as the calendar has it)
 * @return the place's own weather (WeatherE), as its sport takes it before a series changes it
 */
int careerPlaceWeather( int discipline, int place );

/**
 * @param[in] discipline  a DisciplineE
 * @param[in] place       a place of it
 * @param[in] seed        the race's weather seed (eventWeather(); 0 the place's own)
 * @return the race's snow: its weather, temperature and the wax that suits it
 */
SnowS careerSnowOf( int discipline, int place, unsigned seed );

/**
 * @param[in] wax  a WaxE
 * @return its name in the language in use ("kalt", "nass")
 */
const char *waxName( int wax );

/**
 * @param[in] snow  a race's snow
 * @return a few words on it in the language in use ("-12 degrees, powdery")
 */
std::string snowWords( const SnowS &snow );

/**
 * @param[in] wax   the wax chosen (WaxE)
 * @param[in] best  the wax that suits the snow
 * @return 2 the right one, 1 a neighbour (no gain, no loss), 0 a poor one
 */
int careerWaxFit( int wax, int best );

/**
 * @param[in] fit  careerWaxFit()
 * @return what it does to the speed in percent (+0.4, 0, -0.6), as the result shows it
 */
float careerWaxPercent( int fit );

/**
 * @param[in] fit  careerWaxFit()
 * @return the factor on the snow's friction under the player that gives about careerWaxPercent()
 */
float careerWaxGlide( int fit );

/**
 * @param[in] fit  careerWaxFit()
 * @return the line of the result ("Wachs: passend +0,4 %")
 */
std::string careerWaxLine( int fit );

/**
 * @param[in] index  a camp (0 .. CampNames - 1)
 * @return its name in the language in use (made-up places)
 */
const char *campName( int index );

/**
 * @param[in] c  the career
 * @return the good tries of ten a camp drill asks (by the difficulty)
 */
int careerCampGoal( const CareerS &c );

/**
 * @brief Opens the training camp before the season now: three drills of the athlete's main and side sports (where they
 *        have one; an all-rounder's from the calendar), its name from the career's seed.
 * @param[in,out] c  the career
 */
void careerMakeCamp( CareerS &c );

/**
 * @param[in] c  the career
 * @return the camp before this season is open
 */
bool careerCampOpen( const CareerS &c );

/**
 * @brief A camp drill is done: its good tries are kept and its sport's skill grows (60 experience with the goal reached,
 *        20 without; nothing for a drill left early).
 * @param[in,out] c      the career
 * @param[in]     drill  which of the camp's drills
 * @param[in]     good   its good tries (-1: left early)
 * @return the experience it gave
 */
int careerCampDone( CareerS &c, int drill, int good );

/**
 * @brief The career's checks: whole careers are played with made-up results, saved and loaded; the form, the skills and
 *        the boosts stay within their limits; the calendars cover every discipline, the rivals appear in the results,
 *        the sponsors' goals can be reached, and a file of the old writing still loads.
 * @param[in,out] v  the verdict
 */
void checkCareer( VerdictS &v );

}   // namespace coldgold
