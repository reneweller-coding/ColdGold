/**
 * @file Sport.h
 * @brief A discipline beside ski jumping (downhill, bobsleigh, curling): what the game hands it and what it does in a
 *        frame.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Config.h"
#include "Figure.h"
#include "Input.h"
#include "PhotoFinish.h"
#include "Race.h"
#include "Renderer.h"
#include "Tutorial.h"
#include "Ui.h"

namespace coldgold
{

/** @brief What a discipline may use. */
/** @brief The Nordic combined's race after its jumping: who starts when (the Gundersen method). */
struct NordicS
{
    std::vector<std::string> m_names;         ///< the computer field, from the jumping
    std::vector<std::string> m_nations;       ///< their three letters
    std::vector<float>       m_delays;        ///< their start behind the leader (s)
    std::vector<float>       m_humanDelays;   ///< the players'
    std::vector<int>         m_humanPlaces;   ///< the players' places after the jumping
    int                      m_hill = 0;      ///< the hill they jumped (its resort and cross-country loop: JumpVenue.h)
};

struct SportContextS
{
    Renderer  &m_renderer;   ///< shaders
    Ui        &m_ui;         ///< text
    Audio     &m_audio;      ///< sound
    Figure    &m_figure;     ///< the athlete's body
    SettingsS &m_settings;   ///< settings and records
    const LaunchS &m_launch; ///< command line
    bool       m_gamepad;    ///< a gamepad is there (the hints name its buttons)
    bool       m_event = false;   ///< one competition of the winter games: after its result back to the game
    const NordicS *m_nordic = nullptr;   ///< the Nordic combined's race (biathlon's course without shooting)
    unsigned   m_weatherSeed = 0;   ///< a competition of a series: its weather (eventWeather(); 0 the place's own)
    bool       m_drill = false;   ///< the training drill: one skill ten times (the bob's start, a stage at the range)
    bool       m_tutorial = false;   ///< "Erste Schritte" runs on this start (Tutorial.h)
    Tutor     *m_tutor = nullptr;    ///< the running tutorial (null when none): report() what happens, or use tutorialEvent()
    int        m_quick = 0;   ///< the short form of a long format: 0 whole; 1 in the games, the season, the career and the daily
                              ///< challenge (the sprint: prologue and final; big air and halfpipe: the final); 2 in a party
                              ///< evening (the sprint: one heat of six; big air and halfpipe: the final with two runs)
};

/**
 * @brief A sport tells its tutorial what just happened (see Tutorial.h); nothing happens when no tutorial runs.
 * @param[in] c      the context
 * @param[in] event  the event's name as the steps of the tutorial know it
 */
inline void tutorialEvent( SportContextS &c, const char *event )
{
    if ( c.m_tutor ) c.m_tutor->report( event );
}

/** @brief The disciplines (the settings keep the number). */
enum DisciplineE : int
{
    D_JUMP = 0,       ///< ski jumping and ski flying
    D_DOWNHILL = 1,   ///< alpine downhill
    D_BOB = 2,        ///< two-man bobsleigh
    D_CURLING = 3,    ///< curling
    D_GIANT = 4,      ///< giant slalom
    D_SKELETON = 5,   ///< skeleton
    D_BIATHLON = 6,   ///< biathlon
    D_GAMES = 7,      ///< the winter games: all of them in a row, with medals
    D_NORDIC = 8,     ///< the Nordic combined: a jump, then a pursuit race (from the ski jumping menu)
    D_LUGE = 9,       ///< luge: feet first on the back, on the bob tracks
    D_SEASON = 10,    ///< the World Cup season: ten races, World Cup points, the overall standings
    D_SLALOM = 11,      ///< slalom (and the night slalom): short, quick turns through tight gates
    D_PARALLEL = 12,    ///< the parallel slalom: two side by side, knock-out heats
    D_SKICROSS = 13,    ///< ski cross: four at once over rollers, banked turns and jumps
    D_SPEEDSKATE = 14,  ///< speed skating on the 400 m oval, in pairs
    D_SHORTTRACK = 15,  ///< short track: a pack on the small oval
    D_AERIALS = 16,     ///< freestyle aerials: flips and twists off a kicker
    D_MOGULS = 17,      ///< freestyle moguls: bumps, two air jumps
    D_SKIMO = 18,       ///< the ski mountaineering sprint: up on skins, on foot, down
    D_EISSTOCK = 19,    ///< Eisstockschiessen: the stock slid at the target, the Daube
    D_CAREER = 20,      ///< the career: one athlete through ten seasons (Career.h)
    D_XC_SPRINT = 21,   ///< the cross-country sprint (a stand-in so far: XcSprint.cpp)
    D_BIGAIR = 22,      ///< snowboard big air (a stand-in so far: BigAir.cpp)
    D_HALFPIPE = 23,    ///< snowboard halfpipe (a stand-in so far: Halfpipe.cpp)
    D_PARTY = 24,       ///< the party evening "Winterabend": up to four players, short events, points between them (Party.h)
    D_SNOWBOARDCROSS = 25,   ///< snowboard cross: ski cross's courses and heats on boards (SnowboardCross.h)
    D_SLOPESTYLE = 26,       ///< snowboard slopestyle: rails, boxes and kickers on one run, judged (Slopestyle.h)
    D_FIGURESKATING = 27     ///< figure skating: a programme of jumps, spins and steps on the music's beat (FigSkate.h)
};

/**
 * @param[in] c    the context
 * @param[in] own  the place's own light (WeatherE)
 * @return the weather to race in: --weather, else a series' competition's, else the place's own
 */
inline int weatherOf( const SportContextS &c, int own )
{
    return c.m_launch.m_weather >= 0 ? c.m_launch.m_weather % WeatherKinds : eventWeather( own, c.m_weatherSeed );
}

/**
 * @brief The secondary actions a discipline may do for the player (the option "Hilfen": on the beginner's difficulty by
 *        default, always, or never). A discipline asks `assist( c, AssistE::X )` where it would else wait for the second
 *        button or a fine input, and does it by itself when the answer is true. Show the player what happens (a word, the
 *        HUD hint) so the automatic action never looks like a bug.
 */
enum class AssistE : int
{
    LUNGE,    ///< the lunge at the finish line (skating)
    TUCK,     ///< the tuck on straights (downhill, skating)
    BRAKE,    ///< braking before a gate or a curve
    LAND,     ///< the landing's timing (aerials, ski jumping)
    BREATH,   ///< holding the breath before a shot (biathlon)
    POLE,     ///< a pole push or a skate step between the beats
    BALANCE,  ///< levelling the body (stick held at an angle)
    SECOND    ///< any other secondary action
};

/**
 * @param[in] s           the settings (the option)
 * @param[in] kind        which action
 * @param[in] difficulty  the difficulty the sport runs at (0 beginner, 1 normal, 2 pro)
 * @return the discipline does it for the player
 */
inline bool assistOn( const SettingsS &s, AssistE kind, int difficulty )
{
    (void)kind;
    return s.m_assist == ASSIST_ALWAYS || ( s.m_assist == ASSIST_BEGINNER && difficulty == 0 );
}

/**
 * @param[in] c     the context (settings and difficulty)
 * @param[in] kind  which action
 * @return the discipline does it for the player
 */
inline bool assist( const SportContextS &c, AssistE kind )
{
    return assistOn( c.m_settings, kind, c.m_settings.m_difficulty );
}

/** @brief A discipline. */
class Sport
{
public:
    virtual ~Sport() = default;

    /**
     * @brief One frame: input and simulation.
     * @param[in,out] c   what the game hands over
     * @param[in]     in  the controls
     * @param[in]     dt  seconds
     */
    virtual void frame( SportContextS &c, const InputS &in, float dt ) = 0;

    /**
     * @brief Draws the frame (the 3D scene and the HUD; BeginDrawing has been called).
     * @param[in,out] c  what the game hands over
     */
    virtual void draw( SportContextS &c ) = 0;

    /** @return the player wants back to the menu */
    virtual bool done() const = 0;

    /** @return a competition of the winter games is over (its result seen) */
    virtual bool eventOver() const { return false; }

    /** @return its first three */
    virtual PodiumS podium() const { return {}; }

    /** @return the race (or game) went to its end: its podium counts (the achievements) */
    virtual bool finished() const { return false; }

    /**
     * @brief The guided play (with the option, until the player has finished this sport once): what to do now.
     * @param[in] c  the context (the keys' names)
     * @return the hint (empty: nothing to say)
     */
    virtual std::string guide( const SportContextS &c ) const
    {
        (void)c;
        return "";
    }

    /** @return the guided play's clock now (1 normal, below at its key moments: shooting, the weight) */
    virtual float guideTimeScale() const { return 1.0f; }

    /** @return where its panel goes (share of the screen's height from the top), clear of the sport's own HUD */
    virtual float guideHeight() const { return 0.12f; }

    /** @return the camera the sport draws with (the photo mode moves it while the sport stands still; null: none) */
    virtual Camera3D *camera() { return nullptr; }

    /**
     * @brief A close finish (PhotoFinish.h): when the race is over and two finished within PhotoFinishMargin, the sport
     *        returns it here once; the game then shows the slow replay and the Zielfoto.
     * @param[out] out  what to show
     * @return there is a close finish (not asked for again until a new race)
     */
    virtual bool takeCloseFinish( CloseFinishS &out )
    {
        (void)out;
        return false;
    }

    /**
     * @brief The photo finish's replay: puts the scene into the state `t` seconds into the recorded window (a copy of the
     *        poses, the camera at the line from the side) and keeps the HUD out of draw().
     * @param[in,out] c  the context
     * @param[in]     t  seconds into CloseFinishS::m_span; below 0: the replay is over, back to the live state
     */
    virtual void replayAt( SportContextS &c, float t )
    {
        (void)c;
        (void)t;
    }

    /** @return the middle of the finish line in the world (where the Zielfoto's column is taken) */
    virtual Vector3 finishLinePoint() const { return { 0.0f, 0.0f, 0.0f }; }

    /**
     * @brief The line of the place's best for the television's athlete card ("Bestzeit 1:23.45"; "" none known).
     * @param[in] s  the settings (the records)
     * @return the line in the language in use
     */
    virtual std::string bestLine( const SettingsS &s ) const
    {
        (void)s;
        return "";
    }

    /** @return how many take part in the result the places are of (0: not known; the daily challenge's field) */
    virtual int fieldSize() const { return 0; }

    /**
     * @param[in] human  a player (0, 1)
     * @return the player's place in the result (0: none)
     */
    virtual int humanPlace( int human ) const
    {
        (void)human;
        return 0;
    }

    /** @return the player whose run it is now, where two take turns (the highlight reel says whose a moment was);
     *          -1 not one of them alone (side by side, or not known) */
    virtual int activeHuman() const { return -1; }
};

}   // namespace coldgold
