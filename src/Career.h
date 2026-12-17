/**
 * @file Career.h
 * @brief The career: one athlete through ten seasons. Every season is a calendar built from the games' machinery
 *        (World Cup races, the world championships every other year, the winter games every fourth season), with a
 *        form that rises and falls, experience that sharpens three skills a little, a World Cup standing, a ranking, a
 *        sponsor that unlocks looks, and at the end a summary. This file is only the data and the rules (no window), so
 *        the checks can play whole careers; the screens are in GameCareer.cpp.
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

/** @brief The three skills (experience in the discipline they belong to makes them grow). */
enum SkillE : int
{
    SK_TAKEOFF,   ///< ski jumping: the perfect take-off window gets a little wider
    SK_TUCK,      ///< downhill and giant slalom: the tuck is a little more slippery (less drag)
    SK_STAMINA,   ///< biathlon: the legs go sour at a higher pulse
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
    int      m_place = 0;        ///< where (the discipline's own list)
    CalKindE m_kind = CalKindE::CUP;   ///< how it counts
};

/** @brief A rival in the World Cup standing. */
struct CareerRivalS
{
    std::string m_name;            ///< shown name
    std::string m_nation;          ///< three letters
    float       m_strength = 0.5f; ///< all-round strength 0..1
    int         m_points = 0;      ///< World Cup points of the season so far
    int         m_rank = 0;        ///< ranking points (over the seasons)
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
    int         m_difficulty = 1;        ///< the difficulty of the career
    unsigned    m_seed = 1;              ///< the career's own randomness (rivals, results of the field)
    int         m_season = 0;            ///< the season now (0 .. CareerSeasons - 1)
    int         m_event = 0;             ///< the next race of this season's calendar
    float       m_form = 0.5f;           ///< the day's form 0.1 .. 1 (0.5 normal)
    int         m_xp[SK_COUNT] = {};     ///< experience of each skill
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
    std::vector<CareerRivalS>  m_rivals;    ///< the ten rivals
    std::vector<int>           m_places;    ///< the player's place in each race of this season so far (0: none)
    std::vector<CareerSeasonS> m_history;   ///< the finished seasons
};

/** @brief What the skills and the form do to the sports (neutral by default). */
struct CareerBoostS
{
    float m_takeoff = 1.0f;     ///< times the perfect take-off window
    float m_tuckDrag = 1.0f;    ///< times the tuck's drag
    float m_pulseLimit = 0.0f;  ///< beats per minute more before the legs go sour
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
 * @param[in] c           the career
 * @param[in] discipline  the race's discipline
 * @return the boost in that race: skill by form, within fair limits (the take-off window at most 30 % wider, the tuck's
 *         drag at most 8 % lower, the pulse limit at most 10 beats higher)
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
 * @brief A race is over: points, form, experience, medals, and on to the next race.
 * @param[in,out] c      the career
 * @param[in]     place  the player's place (0: did not finish)
 * @param[in]     field  how many raced
 */
void careerResult( CareerS &c, int place, int field );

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
 *        goes back towards normal), the next season's rivals; after the tenth the athlete retires.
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
 * @return the sponsor lets the athlete wear it (the first two are free; the last needs an overall World Cup)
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
 * @brief Reads a career (every number brought within its limits).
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
 * @brief The career's checks: whole careers are played with made-up results, saved and loaded; the form, the skills and
 *        the boosts stay within their limits.
 * @param[in,out] v  the verdict
 */
void checkCareer( VerdictS &v );

}   // namespace coldgold
