/**
 * @file SkiCross.cpp
 * @brief Ski cross: a competition of 32 in heats of four on a built course, from the 1/8 finals to the final. The
 *        player races every heat he is in (two players together, one above the other on a split screen; three or
 *        four in a 2x2 grid), the
 *        computer the others; the camera runs low behind the player with the pack in view; the finish can be seen
 *        again slowly.
 * @author Rene Weller
 */
#include "SkiCross.h"

#include "Achievements.h"
#include "AlpineVenue.h"
#include "Broadcast.h"
#include "Cue.h"
#include "Commentary.h"

#include "Fans.h"
#include "Lang.h"
#include "MultiPlayer.h"
#include "Nations.h"
#include "Puff.h"
#include "ReplayCam.h"
#include "Rumble.h"
#include "Sideline.h"
#include "SkiCrossCup.h"
#include "SkiCrossPose.h"
#include "SkiCrossRacer.h"
#include "SkiCrossScenery.h"
#include "SnowFx.h"
#include "SnowboardCross.h"
#include "Snowfall.h"
#include "SpeedFeel.h"
#include "Steam.h"
#include "Tutorial.h"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <deque>

namespace coldgold
{

namespace
{

/** @brief A nation's race suit. */
struct KitS
{
    const char *m_nation;   ///< three letters
    Color       m_a;        ///< suit, main
    Color       m_b;        ///< suit, second
    Color       m_c;        ///< suit, legs
};

const KitS Kits[] = { { "SUI", { 200, 25, 35, 255 }, { 245, 245, 245, 255 }, { 40, 40, 46, 255 } },
                      { "FRA", { 30, 60, 150, 255 }, { 245, 245, 245, 255 }, { 25, 35, 80, 255 } },
                      { "CAN", { 205, 30, 40, 255 }, { 245, 245, 245, 255 }, { 30, 30, 36, 255 } },
                      { "SWE", { 30, 90, 180, 255 }, { 250, 205, 40, 255 }, { 25, 50, 110, 255 } },
                      { "AUT", { 220, 40, 45, 255 }, { 245, 245, 245, 255 }, { 30, 30, 36, 255 } },
                      { "GER", { 30, 30, 34, 255 }, { 220, 40, 40, 255 }, { 245, 200, 40, 255 } },
                      { "ITA", { 40, 110, 200, 255 }, { 245, 245, 245, 255 }, { 25, 50, 110, 255 } },
                      { "USA", { 25, 40, 90, 255 }, { 210, 40, 45, 255 }, { 245, 245, 245, 255 } },
                      { "NOR", { 200, 30, 40, 255 }, { 25, 40, 100, 255 }, { 245, 245, 245, 255 } },
                      { "CZE", { 245, 245, 245, 255 }, { 30, 60, 160, 255 }, { 200, 30, 40, 255 } },
                      { "SLO", { 30, 120, 70, 255 }, { 245, 245, 245, 255 }, { 30, 60, 150, 255 } },
                      { "JPN", { 245, 245, 245, 255 }, { 200, 25, 40, 255 }, { 30, 30, 36, 255 } },
                      { "FIN", { 245, 245, 245, 255 }, { 30, 70, 170, 255 }, { 25, 40, 90, 255 } },
                      { "SVK", { 30, 60, 150, 255 }, { 245, 245, 245, 255 }, { 200, 30, 40, 255 } },
                      { "AUS", { 30, 120, 70, 255 }, { 245, 200, 40, 255 }, { 25, 60, 40, 255 } },
                      { "KOR", { 245, 245, 248, 255 }, { 0, 71, 160, 255 }, { 20, 32, 80, 255 } },
                      { "CHN", { 210, 30, 30, 255 }, { 250, 210, 40, 255 }, { 130, 15, 20, 255 } } };

/** @brief The bibs' colours in the gates' order: red, green, blue, yellow. */
const Color Bibs[4] = { { 220, 35, 40, 255 }, { 40, 170, 70, 255 }, { 35, 90, 220, 255 }, { 245, 200, 35, 255 } };

/** @brief The bibs' names. */
const char *const BibDe[4] = { "Rot", "Gr\xC3\xBCn", "Blau", "Gelb" };
const char *const BibEn[4] = { "red", "green", "blue", "yellow" };   ///< ... in English

/**
 * @param[in] s  the settings
 * @param[in] k  a key action
 * @return the key bound to it is down
 */
bool keyDown( const SettingsS &s, int k )
{
    return IsKeyDown( s.m_keys[k] ) || ( s.m_keys[k] == KEY_LEFT_SHIFT && IsKeyDown( KEY_RIGHT_SHIFT ) );
}

}   // namespace

/** @brief Ski cross. */
class SkiCross : public Sport
{
public:
    /**
     * @brief Builds the course and the competition.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the course
     * @param[in]     board  snowboard cross: its venues, the riders on boards, their start (pull, paddles, pumps)
     */
    SkiCross( SportContextS &c, int place, bool board = false );
    ~SkiCross() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override;
    bool finished() const override { return m_cup.over() || ( m_quick == 2 && m_eventOver ); }
    int humanPlace( int human ) const override { return m_quick == 2 ? quickPlace( human ) : m_team ? teamPlace() : m_cup.place( human ); }
    int fieldSize() const override
    {
        return m_quick == 2 ? 4 : m_team ? static_cast<int>( m_cup.teams().size() ) : static_cast<int>( m_cup.field().size() );
    }
    std::string guide( const SportContextS &c ) const override;
    float guideTimeScale() const override;
    float guideHeight() const override { return 0.16f; }
    Camera3D *camera() override { return m_photo ? &m_replayCam : &m_view[0].m_cam; }
    bool takeCloseFinish( CloseFinishS &out ) override;
    void replayAt( SportContextS &c, float t ) override;
    Vector3 finishLinePoint() const override { return m_course.point( m_course.finish(), 0.0f, 0.6f ); }

private:
    /** @brief Where the competition is. */
    enum class StageE
    {
        INTRO,    ///< the four in the gates, their names: the player starts the heat
        RACE,     ///< the heat
        RESULT,   ///< the heat's order: who goes on
        ROUND,    ///< the round's heats, the bracket
        FINAL     ///< the competition's result: the podium, the places
    };

    /** @brief One racer's look this frame. */
    struct LookS
    {
        SxPoseInS  m_in;         ///< what the body shows
        SxPoseOutS m_pose;       ///< posed
        Matrix     m_world{};    ///< where
        const SxCourse *m_course = nullptr;   ///< a fall's surface: the course ...
        float           m_fallS = 0.0f;       ///< ... near where the racer fell (m along)
        OutfitS    m_outfit;     ///< colours
        int        m_body = 0;   ///< 0 male, 1 female
        bool       m_goofy = false;   ///< snowboard cross: right foot forward
        int        m_design = 0;      ///< ... the board's graphics
    };

    /** @brief A view: the whole screen, or a player's half. */
    struct ViewS
    {
        int      m_racer = 0;     ///< the racer it follows
        Vector3  m_pos{};         ///< smoothed position
        Vector3  m_target{};      ///< smoothed target
        float    m_fov = 70.0f;   ///< smoothed field of view
        float    m_kick = 0.0f;   ///< a knock (landing, contact) dying away
        float    m_bank = 0.0f;   ///< the lean of the picture into a berm (rad, smoothed)
        bool     m_cut = true;    ///< the next frame jumps there
        int      m_mode = -1;     ///< which camera it was last frame (a change cuts)
        Camera3D m_cam{};         ///< the camera
    };

    /** @brief A word for a player: how the beat, the pump, the jump went. */
    struct FeedS
    {
        std::string m_text;            ///< the word
        Color       m_color = WHITE;   ///< its colour
        float       m_time = -1.0f;    ///< seconds shown (below 0: none)
    };

    /** @brief A moment of the heat for the slow motion. */
    struct TapeS
    {
        float                    m_t = 0.0f;   ///< heat clock
        std::array<SxPoseInS, 4> m_in;         ///< the bodies
        std::array<Matrix, 4>    m_world;      ///< where
    };

    /** @brief Snow thrown up. */
    struct SprayS
    {
        Vector3 m_pos;    ///< position
        Vector3 m_vel;    ///< velocity
        float   m_life;   ///< seconds left
        float   m_size;   ///< how big
    };

    // The course and its scenery.
    bool       m_snowboard = false;   ///< snowboard cross (the same sport with snowboarders, SnowboardCross.h)
    SnowboardBody m_boardBody;    ///< snowboard cross: the riders' boards, goggles and loose clothes (built once)
    std::array<SnowboardBody, 4> m_riders;   ///< ... a posed body each (copies sharing m_boardBody's meshes)
    int        m_place = 0;   ///< which course
    bool       m_team = false;   ///< the team format: three skiers a nation, a team ranking from the heats
    SxCourse   m_course;      ///< the course
    SxSceneryS m_scene;       ///< its meshes
    SxGearS    m_gear;        ///< the racers' gear
    LightS     m_light;       ///< the light
    const ResortS *m_resort = nullptr;   ///< the resort the course lies in
    Snowfall   m_snowfall;    ///< flakes round the camera
    Fans       m_fans;        ///< fans at the finish
    Sideline   m_people;      ///< the starter, the coaches and the marshals at the edge (Sideline.h)

    // The competition and the heat on now.
    SxCup       m_cup;                     ///< the bracket
    SxHeat      m_heat;                    ///< the heat
    int         m_heatIndex = 0;           ///< its index in the round
    bool        m_spectate = false;        ///< no player in it: the final watched
    bool        m_recorded = false;        ///< its result is in the cup
    StageE      m_stage = StageE::INTRO;   ///< where
    float       m_stageTime = 0.0f;        ///< seconds in it
    float       m_clock = 0.0f;            ///< seconds since the course was built
    float       m_accum = 0.0f;            ///< physics time not stepped yet
    float       m_overTime = -1.0f;        ///< seconds since the heat ended (below 0: on)
    int         m_players = 1;             ///< one to four players
    SeatsS      m_seats;                   ///< what each plays with
    int         m_difficulty = 1;          ///< the field's strength
    bool        m_female = false;          ///< women's or men's field
    int         m_design = 0;              ///< player one's look
    bool        m_goofy = false;           ///< snowboard cross: player one rides goofy (his stance from big air)
    bool        m_event = false;           ///< one competition of the winter games
    int         m_quick = 0;               ///< the short form (Sport.h): 2 in a party evening, the players' heat of four alone
    bool        m_eventOver = false;       ///< ... over, its result seen
    bool        m_done = false;            ///< back to the menu
    unsigned    m_seed = 1;                ///< randomness of the competition
    bool        m_drill = false;           ///< the training drill: the start ten times
    DrillBookS  m_book;                    ///< its tries
    bool        m_drillJudged = false;     ///< this try's start has its verdict
    int         m_beatHeard = -1;          ///< the last start beat sounded
    float       m_cheer = 0.0f;            ///< the crowd's mood
    bool        m_newBest = false;         ///< a player's heat time is the course's best
    std::string m_bestBy;                  ///< ... whose

    // The racers' looks, the views, the players' words.
    std::array<LookS, 4> m_look;                  ///< the four
    bool                 m_forcedFall = false;    ///< COLDGOLD_FALL has thrown the viewed racer down
    ViewS                m_view[4];               ///< the views
    int                  m_views = 1;             ///< how many (two: halves, three or four: a 2x2 grid)
    bool                 m_leaderView = false;    ///< the grid's last quarter shows the heat's leader (three players)
    FeedS                m_feed[4];               ///< the players' words
    struct HelpS
    {
        bool m_start = false, m_pump = false, m_jump = false, m_pass = false, m_lunge = false;   ///< what is automatic
    }                    m_help[4];               ///< the helps of each player (the option "Hilfen")
    CueVerdictE          m_tapVerdict[4] = {};    ///< the last tap's verdict, per player
    int                  m_tapKind[4] = { -1, -1, -1, -1 };   ///< ... what it was for
    float                m_tapAge[4] = { 9.0f, 9.0f, 9.0f, 9.0f };   ///< ... seconds ago
    unsigned             m_tapSeen[4] = {};       ///< the racer's tap count last seen
    bool                 m_triggerSeen[4] = {};   ///< a raw pad's triggers seen released
    RenderTexture2D      m_half = {};             ///< a half of the split screen
    SplitBoard           m_board{ 3 };            ///< the television's split banners: the first of the heat is the leader

    // The slow motion of the finish.
    std::deque<TapeS> m_tape;                  ///< the last seconds of the heat
    bool              m_replay = false;        ///< it runs
    bool              m_photo = false;         ///< ... as the photo finish's replay (PhotoFinish.h)
    bool              m_closeReady = false;    ///< a close finish waits to be taken
    bool              m_closeChecked = false;  ///< this heat's finish has been looked at
    CloseFinishS      m_close;                 ///< what the photo finish shows
    float             m_closeFrom = 0.0f;      ///< the replay's first moment (heat clock)
    bool              m_replayShown = false;   ///< --replay: once
    float             m_replayT = 0.0f;        ///< its moment (heat clock)
    float             m_replayEnd = 0.0f;      ///< where it stops
    Camera3D          m_replayCam{};           ///< the television camera at the line
    ReplayDirector    m_director;              ///< ... or the drone, the cable camera (the camera button); the finish
                                               ///< in super slow motion
    Vector3           m_replayAt{};            ///< the winner's place a frame ago (the moving cameras' heading)
    Vector3           m_replayHead{ 0.0f, 0.0f, 1.0f };   ///< ... the way he goes
    TapeS             m_replayFrame;           ///< the moment shown

    std::vector<SprayS> m_spray;         ///< snow thrown up
    SnowFx              m_fx;            ///< the hockey stops' sheets of snow and the carving edges' spray
    bool                m_stopped[4] = {};   ///< the racer's hockey stop has thrown its sheet
    Rng                 m_rng{ 5150 };   ///< randomness

    /** @brief A new competition. */
    void newCup();
    /**
     * @brief Sets up a heat of the round on now.
     * @param[in] index     the heat
     * @param[in] spectate  no player in it (the final watched)
     */
    void setupHeat( int index, bool spectate );
    /**
     * @brief Races a heat without a window and puts its result into the cup.
     * @param[in] index  the heat of the round on now
     */
    void simulateHeat( int index );
    /**
     * @brief The heat raced: its result into the cup, the records, the round's other heats.
     * @param[in,out] c  the context (the records)
     */
    void recordHeat( SportContextS &c );
    /** @brief On from the round's bracket: the next heat with a player, the final to watch, or the result. */
    void nextHeat();
    /**
     * @brief The players' controls this frame.
     * @param[in]  c    the context (the bindings)
     * @param[in]  in   the game's input (player one, or everything)
     * @param[out] out  per player
     */
    void readControls( const SportContextS &c, const InputS &in, SxControlS out[4] );
    /**
     * @brief Sound, rumble, words and snow for what happened to the racers.
     * @param[in,out] c  the context
     */
    void events( SportContextS &c );
    /**
     * @brief A word for a player.
     * @param[in] human  the player
     * @param[in] text   the word
     * @param[in] color  its colour
     */
    void say( int human, const std::string &text, Color color );
    /** @brief The racers' bodies and places in the world. */
    void updateLooks();
    /**
     * @param[in] r  a racer
     * @return its frame in the world
     */
    Matrix racerMatrix( const SxRacerS &r ) const;
    /**
     * @brief A view's camera.
     * @param[in,out] v        the view
     * @param[in]     closeup  orbit close round the racer (--closeup)
     * @param[in]     dt       seconds
     */
    void updateView( ViewS &v, bool closeup, float dt );
    /**
     * @brief The slow motion: its moment and its camera.
     * @param[in] dt  seconds
     */
    void updateReplay( float dt );
    /** @brief Two skiers over the line within a tenth of a second (one of them a player's, or the final watched): the photo finish. */
    void checkCloseFinish( bool force );
    /**
     * @brief The 3D scene into the current target.
     * @param[in,out] c      the context
     * @param[in]     cam    the camera
     * @param[in]     racer  the racer the view follows
     * @param[in]     split  a half of the split screen (no shadow map)
     */
    void drawScene( SportContextS &c, const Camera3D &cam, int racer, bool split );
    /**
     * @brief A player's display during the heat.
     * @param[in,out] c     the context
     * @param[in]     v     the view
     * @param[in]     area  its part of the screen
     */
    void drawHud( SportContextS &c, const ViewS &v, Rectangle area );
    /**
     * @brief The start's beats as a row of dots with a cursor, each graded once pressed.
     * @param[in,out] c     the context
     * @param[in]     me    the player's racer
     * @param[in]     area  the player's part of the screen
     * @param[in]     s     the scale
     */
    void drawStartRhythm( SportContextS &c, const SxRacerS &me, Rectangle area, float s );
    /**
     * @brief The drill's display: its name, the rhythm, the tries, the verdict, the summary.
     * @param[in,out] c  the context
     */
    void drillHud( SportContextS &c );
    /**
     * @brief The drill's frame: the start judged once its last beat is over, a look at the verdict, the next try.
     * @param[in] c    the context
     * @param[in] go   the action was pressed
     * @param[in] dt   seconds
     */
    void updateDrill( SportContextS &c, bool go, float dt );
    /**
     * @brief The screens between the heats.
     * @param[in,out] c  the context
     */
    void drawScreens( SportContextS &c );
    /**
     * @param[in] e  an entry of the field
     * @return its shown name with its nation
     */
    std::string entryName( int e ) const;
    /** @return the racers the players ride in this heat (-1: none) */
    std::array<int, 4> humanRacers() const;
    /** @return the key of the records */
    std::string key() const { return m_course.spec().key() + ( m_team ? " Team" : "" ); }
    /** @return the records' sport ("skicross", snowboard cross "sbx") */
    const char *recordSport() const { return m_snowboard ? "sbx" : "skicross"; }
    /** @return the courses of the discipline */
    const std::vector<SxCourseSpecS> &courses() const { return m_snowboard ? snowboardCrossCourses() : skiCrossCourses(); }
    /** @return the discipline's name and a dot before the course's ("Skicross \xC2\xB7 ") */
    std::string sportLabel() const
    {
        return m_snowboard ? L( "Snowboardcross \xC2\xB7 ", "Snowboard cross \xC2\xB7 " ) : L( "Skicross \xC2\xB7 ", "Ski cross \xC2\xB7 " );
    }
    /** @return the place of the players' team in the team ranking (0: not over) */
    int teamPlace() const;
    /** @return the party's heat once raced (the first round's heat with the players; null: not yet) */
    const SxHeatS *quickHeat() const;
    /**
     * @param[in] human  a player
     * @return his place in the party's heat (0: not raced)
     */
    int quickPlace( int human ) const;
};

SkiCross::SkiCross( SportContextS &c, int place, bool board ) : m_snowboard( board )
{
    // The places: the courses one by one, then the same courses again in the team format.
    const int count = static_cast<int>( courses().size() );
    m_team = place >= count;
    m_place = std::clamp( m_team ? place - count : place, 0, count - 1 );
    m_course.build( courses()[m_place] );
    m_heat.setBoard( m_snowboard );
    if ( m_snowboard )
    {
        // One set of boards and clothes' shapes; each rider poses a copy of it (only m_boardBody frees them).
        m_boardBody.load();
        m_riders.fill( m_boardBody );
    }
    m_resort = alpineResort( m_course.spec().m_resort );
    m_light = m_resort ? resortLight( *m_resort, weatherOf( c, m_course.spec().m_light ) )
                       : lightPreset( weatherOf( c, m_course.spec().m_light ) );
    m_scene.build( m_course, m_light.m_night > 0.5f, m_resort, c.m_settings.m_graphics );
    m_gear.build();
    m_fans.build( m_scene.m_fanSpots, 31u + m_course.spec().m_seed, m_scene.m_fanLook, m_scene.m_spectators );
    {
        // Life at the edge (Sideline.h): the starter on the ramp beside the gates, his arm up through the cadence and
        // down at the gate's drop, a coach across from him; marshals with flags beside the course's second half; a
        // coach on either side of the run-out. On the course's snow where they stand on it, else on the ground.
        m_people.clear();
        m_people.setGround(
            []( const void *d, float x, float z )
            {
                const SxCourse &cs = *static_cast<const SxCourse *>( d );
                float           s = 0.0f, u = 0.0f;
                if ( cs.locate( { x, 0.0f, z }, s, u ) < 0.5f && std::fabs( u ) < cs.halfWidth( s ) + 0.3f )
                    return cs.ground( s, u );
                return cs.terrain( x, z );
            },
            &m_course );
        const Color   red = { 200, 40, 44, 255 }, blue = { 30, 70, 150, 255 }, orange = { 235, 120, 30, 255 };
        const unsigned seed = m_course.spec().m_seed;
        const Vector3 gates = m_course.point( 0.0f, 0.0f );
        const float   hw0 = m_course.halfWidth( 1.6f );
        m_people.add( SidelineE::STARTER, m_course.point( 1.6f, -( hw0 - 0.45f ) ), gates, 3u + seed, red );
        m_people.add( SidelineE::COACH, m_course.point( 2.4f, hw0 - 0.45f ), gates, 5u + seed, blue );
        const float f = m_course.finish();
        for ( int k = 0; k < 2; ++k )
        {
            const float s = f * ( 0.55f + 0.2f * static_cast<float>( k ) ), sd = k == 0 ? 1.0f : -1.0f;
            m_people.add( SidelineE::FLAG, m_course.point( s, sd * ( m_course.halfWidth( s ) + 2.0f ) ),
                          m_course.point( s - 25.0f, 0.0f ), 21u + seed + static_cast<unsigned>( k ), orange );
        }
        for ( int k = 0; k < 2; ++k )
        {
            const float s = f + 16.0f + 3.0f * static_cast<float>( k ), sd = k == 0 ? 1.0f : -1.0f;
            m_people.add( SidelineE::COACH, m_course.point( s, sd * ( m_course.halfWidth( s ) - 0.8f ) ),
                          m_course.point( f - 12.0f, 0.0f ), 11u + seed + static_cast<unsigned>( k ), k == 0 ? blue : red );
        }
    }
    m_quick = c.m_event && !c.m_drill ? c.m_quick : 0;
    m_players = std::clamp( c.m_settings.m_players, 1, c.m_event && m_quick != 2 ? 2 : MaxPlayers );   // a party's heat: up to four
    m_difficulty =
        std::clamp( c.m_launch.m_difficulty >= 0 ? c.m_launch.m_difficulty : c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_design = c.m_settings.m_design;
    m_goofy = c.m_settings.stat( "snowboard_goofy" ) > 0.5f;
    m_event = c.m_event;
    m_drill = c.m_drill;
    if ( m_drill ) m_players = 1;
    for ( HelpS &h : m_help )   // (the tutorial shows every ring: nothing automatic)
    {
        h.m_start = assist( c, AssistE::POLE );
        h.m_pump = assist( c, AssistE::SECOND );
        h.m_jump = assist( c, AssistE::LAND );
        h.m_pass = assist( c, AssistE::SECOND );
        h.m_lunge = assist( c, AssistE::LUNGE );
        if ( c.m_tutorial ) h = HelpS{};
    }
    m_seed = c.m_weatherSeed ? c.m_weatherSeed : static_cast<unsigned>( GetRandomValue( 1, 1 << 30 ) );
    if ( c.m_launch.m_demo ) m_seed = 7u + m_place;
    newCup();
}

SkiCross::~SkiCross()
{
    m_boardBody.unload();
    m_scene.unload();
    m_gear.unload();
    m_fans.unload();
    m_people.unload();
    if ( m_half.id > 0 ) UnloadRenderTexture( m_half );
}

void SkiCross::newCup()
{
    m_cup.start( m_players, m_female, m_difficulty, m_seed++, m_team );
    m_newBest = false;
    setupHeat( m_cup.humanHeat(), false );
}

const SxHeatS *SkiCross::quickHeat() const
{
    // The party's heat: the first round's heat the players raced (they are all in one).
    if ( m_cup.field().empty() ) return nullptr;
    for ( int i = 0; i < SxCup::heats( 0 ); ++i )
    {
        const SxHeatS &x = m_cup.heat( 0, i );
        if ( !x.m_done ) continue;
        for ( int k = 0; k < 4; ++k )
            if ( x.m_order[k] >= 0 && m_cup.field()[static_cast<size_t>( x.m_order[k] )].m_human >= 0 ) return &x;
    }
    return nullptr;
}

int SkiCross::quickPlace( int human ) const
{
    const SxHeatS *x = quickHeat();
    if ( !x ) return 0;
    for ( int k = 0; k < 4; ++k )
        if ( x->m_order[k] >= 0 && m_cup.field()[static_cast<size_t>( x->m_order[k] )].m_human == human ) return k + 1;
    return 0;
}

int SkiCross::teamPlace() const
{
    if ( !m_cup.over() ) return 0;
    const std::vector<SxTeamS> teams = m_cup.teams();
    for ( size_t i = 0; i < teams.size(); ++i )
        if ( teams[i].m_human ) return static_cast<int>( i ) + 1;
    return 0;
}

PodiumS SkiCross::podium() const
{
    if ( m_quick == 2 )
    {
        // The party's heat: its first three.
        PodiumS        p;
        const SxHeatS *x = m_eventOver ? quickHeat() : nullptr;
        for ( int k = 0; x && k < 3 && x->m_order[k] >= 0; ++k )
        {
            const SxEntryS &e = m_cup.field()[static_cast<size_t>( x->m_order[k] )];
            p.m_name[k] = e.m_name;
            p.m_nation[k] = e.m_nation;
            p.m_human[k] = e.m_human;
            p.m_count = k + 1;
        }
        return p;
    }
    if ( !m_team ) return m_cup.podium();
    PodiumS p;
    if ( !m_cup.over() ) return p;
    const std::vector<SxTeamS> teams = m_cup.teams();
    for ( size_t k = 0; k < 3 && k < teams.size(); ++k )
    {
        p.m_name[k] = teams[k].m_nation;
        p.m_nation[k] = teams[k].m_nation;
        p.m_human[k] = teams[k].m_human ? 0 : -1;
        p.m_count = static_cast<int>( k ) + 1;
    }
    return p;
}

std::string SkiCross::entryName( int e ) const
{
    const SxEntryS &x = m_cup.field()[e];
    return x.m_nation.empty() ? x.m_name : x.m_name + " (" + x.m_nation + ")";
}

std::array<int, 4> SkiCross::humanRacers() const
{
    std::array<int, 4> h = { -1, -1, -1, -1 };
    if ( m_spectate ) return h;
    for ( size_t i = 0; i < m_heat.racers().size(); ++i )
        if ( m_heat.racers()[i].m_human >= 0 ) h[m_heat.racers()[i].m_human] = static_cast<int>( i );
    return h;
}

void SkiCross::setupHeat( int index, bool spectate )
{
    m_heatIndex = index;
    m_spectate = spectate;
    m_recorded = false;
    const SxHeatS        &h = m_cup.heat( m_cup.round(), index );
    std::vector<SxRacerS> racers( 4 );
    for ( int k = 0; k < 4; ++k )
    {
        const SxEntryS &e = m_cup.field()[h.m_entries[k]];
        racers[k].m_entry = h.m_entries[k];
        racers[k].m_bib = k;
        racers[k].m_human = spectate ? -1 : e.m_human;
        racers[k].m_skill = e.m_human >= 0 ? 0.95f : e.m_skill;   // the demo rides the players' racers well
        // Their looks: the nation's suit, the players' red and blue (player one in his chosen look).
        LookS &l = m_look[k];
        l.m_body = m_female ? 1 : 0;
        OutfitS o;
        o.m_female = m_female;
        o.m_alpine = true;
        if ( e.m_human >= 0 )
        {
            const Color main = playerColor( e.m_human );
            o.m_suitA = main;
            o.m_suitB = { 245, 245, 245, 255 };
            o.m_suitC = { 40, 40, 46, 255 };
            o.m_helmet = main;
            o.m_skis = { 235, 235, 240, 255 };
            if ( e.m_human == 0 && m_design > 0 ) o = designOutfit( m_design, m_female, true );
        }
        else
        {
            KitS kit = Kits[0];
            for ( const KitS &x : Kits )
                if ( e.m_nation == x.m_nation ) kit = x;
            o.m_suitA = kit.m_a;
            o.m_suitB = kit.m_b;
            o.m_suitC = kit.m_c;
            o.m_helmet = kit.m_b;
            o.m_skis = kit.m_a;
            o.m_layout = suitLayout( e.m_nation );   // the nation's layout, its panels in the gate's colour
            o.m_accent = suitAccent( e.m_nation );
        }
        // The bib over the suit: its panels in the gate's colour, so the four are told apart in the pack.
        o.m_suitB = Bibs[k];
        // Each rival his own height, build and face (by the name: the same in every heat).
        if ( e.m_human < 0 ) o.m_looks = looksOf( e.m_name, m_female );
        l.m_goofy = false;
        l.m_design = 0;
        if ( m_snowboard )
        {
            // A snowboarder's bib is the vest over his jacket (the jacket's colour here: it is most of him from behind),
            // the nation's colours on the trousers, cuffs and helmet; player one rides his stance from big air, the
            // others theirs from their entry.
            const Color nation = o.m_suitA, legs = o.m_suitC;
            o.m_suitA = Bibs[k];
            o.m_suitB = nation;
            o.m_suitC = e.m_human >= 0 ? Color{ 52, 56, 66, 255 } : mixColor( legs, nation, 0.35f );
            o.m_skis = { 30, 34, 42, 255 };   // the goggles' lens
            l.m_goofy = e.m_human == 0 ? m_goofy : ( h.m_entries[k] * 7 + 3 ) % 5 < 2;
            l.m_design = ( h.m_entries[k] + k ) % SnowboardBody::BoardDesigns;
        }
        l.m_outfit = o;
    }
    m_heat.setDifficulty( m_difficulty );
    m_heat.start( &m_course, racers, m_seed * 131u + m_cup.round() * 17u + index );
    m_board.begin();
    m_drillJudged = false;
    m_stage = StageE::INTRO;
    m_stageTime = 0.0f;
    m_accum = 0.0f;
    m_overTime = -1.0f;
    m_beatHeard = -1;
    m_tape.clear();
    m_replay = false;
    m_photo = false;
    m_closeChecked = false;
    m_spray.clear();
    m_fx.clear();
    for ( bool &b : m_stopped ) b = false;
    // One picture a player in the heat: one whole, two halves, three or four in a grid (a third player's fourth quarter
    // follows the heat's leader).
    const std::array<int, 4> hr = humanRacers();
    int                      seen = 0;
    for ( int p = 0; p < MaxPlayers; ++p )
        if ( hr[p] >= 0 ) m_view[seen++].m_racer = hr[p];
    m_views = seen <= 1 ? 1 : seen == 2 ? 2 : 4;
    m_leaderView = seen == 3;
    if ( seen == 0 ) m_view[0].m_racer = 0;
    for ( int v = std::max( seen, 1 ); v < MaxPlayers; ++v ) m_view[v].m_racer = m_view[0].m_racer;
    for ( ViewS &v : m_view ) v.m_cut = true;
    m_seats.assign( m_players );
    for ( FeedS &f : m_feed ) f.m_time = -1.0f;
    updateLooks();
    // The announcer names the round (the finals: the small one, the big one).
    const int round = m_cup.round();
    commentary().round( round == 0 ? RoundE::EIGHTH : round == 1 ? RoundE::QUARTER : round == 2 ? RoundE::SEMI
                                                  : index == 0 ? RoundE::SMALL_FINAL
                                                               : RoundE::FINAL );
}

void SkiCross::simulateHeat( int index )
{
    const SxHeatS        &h = m_cup.heat( m_cup.round(), index );
    std::vector<SxRacerS> racers( 4 );
    for ( int k = 0; k < 4; ++k )
    {
        racers[k].m_entry = h.m_entries[k];
        racers[k].m_bib = k;
        racers[k].m_skill = m_cup.field()[h.m_entries[k]].m_skill;
    }
    SxHeat heat;
    heat.setBoard( m_snowboard );
    heat.setDifficulty( m_difficulty );
    heat.start( &m_course, racers, m_seed * 131u + m_cup.round() * 17u + index );
    heat.runToEnd();
    const std::vector<int> order = heat.order();
    int                    o[4];
    float                  t[4];
    for ( int k = 0; k < 4; ++k )
    {
        o[k] = order[k];
        t[k] = heat.racers()[order[k]].m_finish;
    }
    m_cup.result( index, o, t );
}

void SkiCross::recordHeat( SportContextS &c )
{
    if ( m_recorded ) return;
    m_recorded = true;
    m_heat.runToEnd();
    const std::vector<int> order = m_heat.order();
    int                    o[4];
    float                  t[4];
    for ( int k = 0; k < 4; ++k )
    {
        o[k] = order[k];
        t[k] = m_heat.racers()[order[k]].m_finish;
    }
    m_cup.result( m_heatIndex, o, t );
    // A player's heat time against the course's best.
    m_newBest = false;
    if ( !c.m_launch.m_demo && !m_spectate )
        for ( const SxRacerS &r : m_heat.racers() )
        {
            if ( r.m_human < 0 || r.m_finish <= 0.0f ) continue;
            RecordS &rec = c.m_settings.record( recordSport(), key() );
            if ( rec.m_time <= 0.0f || r.m_finish < rec.m_time )
            {
                rec.m_time = r.m_finish;
                m_newBest = true;
                m_bestBy = Race::humanName( r.m_human, m_players );
                c.m_settings.logRecord( std::string( recordSport() ) + ":" + key(), r.m_finish );
                steamScore( std::string( recordSport() ) + ":" + key(), static_cast<int>( r.m_finish * 1000.0f ), true );
            }
        }
    if ( m_newBest ) c.m_audio.fanfare( false );
    // The round's other heats (not the final after a player's small final: that one is watched).
    if ( m_cup.round() < 3 )
        for ( int h = 0; h < SxCup::heats( m_cup.round() ); ++h )
            if ( !m_cup.heat( m_cup.round(), h ).m_done ) simulateHeat( h );
}

void SkiCross::nextHeat()
{
    m_cup.advance();
    while ( !m_cup.over() )
    {
        const int r = m_cup.round();
        const int h = m_cup.humanHeat();
        if ( r < 3 )
        {
            if ( h >= 0 )
            {
                setupHeat( h, false );
                return;
            }
            for ( int i = 0; i < SxCup::heats( r ); ++i ) simulateHeat( i );
            m_cup.advance();
            continue;
        }
        // The finals: the small final first, then the final; a player's raced, the final watched without one.
        for ( int i = 0; i < 2; ++i )
            if ( !m_cup.heat( 3, i ).m_done )
            {
                if ( i == h || i == 1 )
                {
                    setupHeat( i, i != h );
                    return;
                }
                simulateHeat( i );
            }
        m_cup.advance();
    }
    m_stage = StageE::FINAL;
    m_stageTime = 0.0f;
}

void SkiCross::readControls( const SportContextS &c, const InputS &in, SxControlS out[4] )
{
    // One player: the game's input. Two: with two pads player one has the game's input and player two the second
    // pad; with one pad player one has it and player two the keyboard; without a pad the keyboard is shared (player
    // one the bound keys, player two the arrows with Enter or the right Ctrl).
    const SettingsS &s = c.m_settings;
    auto             fromInput = [&]( SxControlS &o )
    {
        o.m_steer = in.m_jump.m_balance;
        o.m_tuck = std::max( in.m_triggerRight, in.m_jump.m_posture < -0.6f ? 1.0f : 0.0f );
        o.m_brake = std::max( in.m_triggerLeft, in.m_jump.m_posture > 0.6f ? 1.0f : 0.0f );
        o.m_press = in.m_actionButton;
        o.m_hold = in.m_holdButton;
    };
    auto fromPad = [&]( int pad, int who, SxControlS &o )
    {
        o.m_steer = stickAxis( GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_X ), s.m_deadZone, s.m_stickSens );
        if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_LEFT ) ) o.m_steer = -1.0f;
        if ( IsGamepadButtonDown( pad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) o.m_steer = 1.0f;
        const float rt = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_RIGHT_TRIGGER ),
                    lt = GetGamepadAxisMovement( pad, GAMEPAD_AXIS_LEFT_TRIGGER );
        if ( rt < -0.9f && lt < -0.9f ) m_triggerSeen[who] = true;   // some pads say 0 until a trigger was moved
        o.m_tuck = m_triggerSeen[who] ? clampf( ( rt + 1.0f ) * 0.5f, 0.0f, 1.0f ) : 0.0f;
        o.m_brake = m_triggerSeen[who] ? clampf( ( lt + 1.0f ) * 0.5f, 0.0f, 1.0f ) : 0.0f;
        o.m_hold = IsGamepadButtonDown( pad, s.m_pad[PA_ACTION] );
        o.m_press = IsGamepadButtonPressed( pad, s.m_pad[PA_ACTION] );
    };
    auto fromKeys = [&]( bool arrows, SxControlS &o )
    {
        const bool left = arrows ? IsKeyDown( KEY_LEFT ) : keyDown( s, KA_LEFT ),
                   right = arrows ? IsKeyDown( KEY_RIGHT ) : keyDown( s, KA_RIGHT );
        o.m_steer = ( right ? 1.0f : 0.0f ) - ( left ? 1.0f : 0.0f );
        o.m_tuck = ( arrows ? IsKeyDown( KEY_UP ) : keyDown( s, KA_UP ) ) ? 1.0f : 0.0f;
        o.m_brake = ( arrows ? IsKeyDown( KEY_DOWN ) : keyDown( s, KA_DOWN ) ) ? 1.0f : 0.0f;
        o.m_hold = arrows ? IsKeyDown( KEY_ENTER ) || IsKeyDown( KEY_RIGHT_CONTROL ) : keyDown( s, KA_ACTION );
        o.m_press = arrows ? IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_RIGHT_CONTROL )
                           : IsKeyPressed( s.m_keys[KA_ACTION] );
    };
    for ( int p = 0; p < MaxPlayers; ++p ) out[p] = SxControlS{};
    const std::array<int, 4> hr = humanRacers();
    if ( m_players < 2 || ( m_views < 2 && m_players == 2 && hr[1] < 0 ) )
    {
        fromInput( out[0] );
        out[1] = out[0];
        return;
    }
    int pads[4] = {}, n = 0;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) ) pads[n++] = i;
    if ( m_players > 2 )
    {
        // Three or four: a gamepad each in the order of the players, the keyboard (every key, the arrows too) for the
        // first without a pad; whoever is left has the computer ride his racer.
        for ( int p = 0; p < m_players; ++p )
        {
            const SeatS &seat = m_seats.seat( p );
            if ( seat.m_pad >= 0 )
                fromPad( seat.m_pad, p, out[p] );
            else if ( seat.m_keys )
            {
                fromKeys( false, out[p] );
                SxControlS arrows;
                fromKeys( true, arrows );
                if ( arrows.m_steer != 0.0f || arrows.m_press || arrows.m_hold || arrows.m_tuck > 0.0f || arrows.m_brake > 0.0f )
                    out[p] = arrows;
            }
            else
                out[p].m_auto = true;
        }
        return;
    }
    if ( hr[0] < 0 )
    {
        // Player two alone (player one is out): still on his second pad; without one on the keyboard and the pad.
        if ( n >= 2 )
            fromPad( pads[1], 1, out[1] );
        else
            fromInput( out[1] );
        out[0] = out[1];
        return;
    }
    if ( n >= 2 )
    {
        fromInput( out[0] );
        fromPad( pads[1], 1, out[1] );
    }
    else if ( n == 1 )
    {
        fromPad( pads[0], 0, out[0] );
        fromKeys( true, out[1] );
        SxControlS bound;
        fromKeys( false, bound );
        if ( bound.m_steer != 0.0f || bound.m_press || bound.m_hold || bound.m_tuck > 0.0f || bound.m_brake > 0.0f )
            out[1] = bound;
    }
    else
    {
        fromKeys( false, out[0] );
        fromKeys( true, out[1] );
    }
}

void SkiCross::say( int human, const std::string &text, Color color )
{
    if ( human < 0 || human >= MaxPlayers ) return;
    m_feed[human] = { text, color, 0.0f };
}

void SkiCross::events( SportContextS &c )
{
    const bool demo = c.m_launch.m_demo;
    const int  viewed = m_view[0].m_racer;
    for ( size_t i = 0; i < m_heat.racers().size(); ++i )
    {
        SxRacerS      &r = m_heat.racers()[i];
        const unsigned e = r.m_events;
        r.m_events = 0;
        const int  who = m_spectate ? -1 : r.m_human;
        const bool p1 = who == 0 && !demo;
        const bool near = static_cast<int>( i ) == viewed || who >= 0;
        if ( e & SX_GATE_BUMP )
            say( who, L( "Zu fr\xC3\xBCh \xE2\x80\x93 am Gatter!", "Too early \xE2\x80\x93 against the gate!" ),
                 badColor() );
        if ( e & ( SX_BEAT_PERFECT | SX_BEAT_GOOD | SX_BEAT_MISS ) )
        {
            // The grade of the beat just judged.
            int beat = -1;
            for ( int k = SxLastBeat; k >= SxGoBeat; --k )
                if ( r.m_beatQ[k] >= 0.0f )
                {
                    beat = k;
                    break;
                }
            const std::string name = beat >= 0 ? std::string( beatName( beat, m_snowboard ) ) + ": " : "";
            if ( e & SX_BEAT_PERFECT )
            {
                say( who, name + L( "perfekt!", "perfect!" ), goodColor() );
                if ( p1 ) rumble( 0.15f, 0.35f, 0.12f );
            }
            else if ( e & SX_BEAT_GOOD )
                say( who, name + L( "gut", "good" ), { 250, 250, 252, 255 } );
            else
                say( who, name + L( "daneben", "missed" ), warnColor() );
        }
        if ( ( e & SX_GO ) && who == 0 ) tutorialEvent( c, "go" );
        if ( ( e & SX_GO ) && p1 ) rumble( 0.35f, 0.3f, 0.2f );
        if ( ( e & SX_TAP ) && who >= 0 && r.m_tapSeq != m_tapSeen[who] )
        {
            // The word of the tap on its ring (the start's beats have their own words).
            m_tapSeen[who] = r.m_tapSeq;
            if ( who == 0 )
                tutorialEvent( c, r.m_tapKind == static_cast<int>( SxTapE::PUMP )    ? "pump_tap"
                                  : r.m_tapKind == static_cast<int>( SxTapE::JUMP )  ? "jump_tap"
                                  : r.m_tapKind == static_cast<int>( SxTapE::PASS )  ? "pass_tap"
                                  : r.m_tapKind == static_cast<int>( SxTapE::LUNGE ) ? "lunge_tap"
                                                                                     : "start_tap" );
            m_tapKind[who] = r.m_tapKind;
            m_tapVerdict[who] = cueJudge( r.m_tapUntil, cueWindow( m_difficulty ) );
            m_tapAge[who] = 0.0f;
            if ( p1 && r.m_tapKind == static_cast<int>( SxTapE::PUMP ) && m_tapVerdict[who] == CueVerdictE::PERFECT )
                rumble( 0.0f, 0.25f, 0.1f );
        }
        if ( ( e & SX_PASS ) && who >= 0 )
        {
            say( who, L( "Raus aus dem Windschatten!", "Out of the slipstream!" ), goodColor() );
            if ( p1 ) rumble( 0.3f, 0.5f, 0.2f );
        }
        if ( ( e & SX_LUNGE ) && who >= 0 )
            say( who, m_snowboard ? L( "Brett nach vorn!", "Board throw!" ) : L( "Hechtsprung!", "Lunge!" ), goodColor() );
        if ( e & SX_PREJUMP )
            say( who, L( "Vorgesprungen \xE2\x80\x93 tief und schnell!", "Pre-jumped \xE2\x80\x93 low and fast!" ),
                 goodColor() );
        if ( e & SX_BIG_AIR )
            say( who, L( "Zu sp\xC3\xA4t \xE2\x80\x93 weiter Flug!", "Too late \xE2\x80\x93 big air!" ), warnColor() );
        if ( e & SX_HARD ) say( who, L( "Harte Landung", "Hard landing" ), badColor() );
        if ( e & SX_CRASH )
        {
            // The real fall (Tumble.h): thrown with the racer's speed, on the course's snow near where it happened
            // (its height found through the course's frame there), up again in time to race on.
            LookS &l = m_look[i];
            l.m_course = &m_course;
            l.m_fallS = r.m_s;
            TumbleStartS ts;
            ts.m_frame = racerMatrix( r );
            ts.m_vel = m_course.tangent( r.m_s ) * r.m_v + Vector3{ 0.0f, r.m_vy, 0.0f };
            ts.m_side = r.m_lean > 0.0f ? -1.0f : 1.0f;
            ts.m_cause = r.m_air ? TumbleCauseE::BACK : TumbleCauseE::EDGE;
            ts.m_seed = static_cast<unsigned>( r.m_s * 13.0f ) + static_cast<unsigned>( i ) * 977u + 5u;
            ts.m_spin = clampf( r.m_v / 20.0f, 0.5f, 1.2f );
            ts.m_quick = true;
            ts.m_upBy = 3.0f;
            ts.m_face = m_course.tangent( r.m_s );
            const MotionGroundF ground = []( const void *c, float x, float z )
            {
                const LookS    &k = *static_cast<const LookS *>( c );
                const SxCourse &cs = *k.m_course;
                Vector3         t = cs.tangent( k.m_fallS ), lf = cs.left( k.m_fallS );
                t.y = 0.0f;
                lf.y = 0.0f;
                const Vector3 o = cs.point( k.m_fallS, 0.0f ), d = { x - o.x, 0.0f, z - o.z };
                return cs.ground( k.m_fallS + Vector3DotProduct( d, Vector3Normalize( t ) ),
                                  Vector3DotProduct( d, Vector3Normalize( lf ) ) );
            };
            if ( m_snowboard )
            {
                // A snowboarder: the board under both boots, the rider's own frame (sideways to the skier's).
                ts.m_gear = TumbleGearE::BOARD;
                ts.m_frame = MatrixMultiply( MatrixRotateY( l.m_goofy ? 0.5f * Pi : -0.5f * Pi ), ts.m_frame );
                m_riders[static_cast<size_t>( i )].tumble().start( ts, ground, &l );
            }
            else
                l.m_pose.m_tumble.start( ts, ground, &l );
            say( who, L( "Sturz!", "Crash!" ), badColor() );
            if ( who >= 0 ) commentary().react( ReactE::FALL );
            if ( p1 ) haptic( HapticE::FALL );
            if ( near ) c.m_audio.thump( 0.9f );
        }
        if ( e & SX_PUMP_DONE )
        {
            const float kmh = r.m_pumpGain * 3.6f;
            if ( kmh > 0.6f )
                say( who, std::string( L( "Gepumpt  +", "Pumped  +" ) ) + number( kmh, 1 ) + " km/h", goodColor() );
            else if ( kmh < -0.6f )
                say( who,
                     std::string( L( "Gegen die Wellen  ", "Against the rollers  " ) ) + number( kmh, 1 ) + " km/h",
                     badColor() );
        }
        if ( e & SX_LAND )
        {
            if ( p1 ) rumble( clampf( 0.2f + r.m_into * 0.08f, 0.2f, 1.0f ), 0.35f, 0.3f );
            if ( near ) c.m_audio.thump( clampf( r.m_into / 9.0f, 0.15f, 0.9f ) );
            for ( ViewS &v : m_view )
                if ( v.m_racer == static_cast<int>( i ) )
                    v.m_kick = std::max( v.m_kick, clampf( r.m_into / 8.0f, 0.1f, 1.0f ) );
            // A burst of powder from the skis.
            const Vector3 p = m_course.point( r.m_s, r.m_u );
            for ( int k = 0; k < 10; ++k )
                m_spray.push_back(
                    { p + Vector3{ m_rng.range( -0.4f, 0.4f ), 0.1f, m_rng.range( -0.4f, 0.4f ) },
                      Vector3{ m_rng.range( -2.5f, 2.5f ), m_rng.range( 0.8f, 2.8f ), m_rng.range( -2.5f, 2.5f ) } +
                          m_course.tangent( r.m_s ) * ( r.m_v * 0.4f ),
                      m_rng.range( 0.5f, 1.0f ), m_rng.range( 0.3f, 0.6f ) } );
        }
        if ( e & SX_BUMP )
        {
            if ( near ) c.m_audio.clack( 0.6f );
            if ( p1 ) rumble( 0.45f, 0.6f, 0.25f );
            if ( who >= 0 && !( e & SX_CRASH ) && r.m_wobble > 0.4f )
                say( who, L( "Kontakt!", "Contact!" ), warnColor() );
            for ( ViewS &v : m_view )
                if ( v.m_racer == static_cast<int>( i ) ) v.m_kick = std::max( v.m_kick, 0.35f );
        }
        if ( ( e & SX_WALL ) && p1 ) rumble( 0.3f, 0.5f, 0.25f );
        if ( e & SX_FINISH )
        {
            int place = 1;
            for ( const SxRacerS &o : m_heat.racers() )
                if ( &o != &r && o.m_finish >= 0.0f && o.m_finish < r.m_finish ) ++place;
            if ( who >= 0 )
            {
                // The announcer: the place; the commentator: through or out (a photo finish where it was one).
                bool photo = false;
                for ( const SxRacerS &o : m_heat.racers() )
                    photo = photo || ( &o != &r && o.m_finish >= 0.0f && std::fabs( o.m_finish - r.m_finish ) < 0.05f );
                commentary().place( place );
                if ( photo && place == 1 ) unlockAchievement( c.m_settings, m_snowboard ? "SBX_PHOTO" : "SKICROSS_PHOTO" );
                if ( photo )
                    commentary().react( ReactE::PHOTO );
                else
                    commentary().duel( m_cup.round() >= 3 ? place == 1 : place <= 2, -1.0f );
                say( who,
                     std::string( L( "Platz ", "Place " ) ) + std::to_string( place ) +
                         ( m_cup.round() >= 3 ? ""
                           : place <= 2       ? L( "  \xC2\xB7  weiter!", "  \xC2\xB7  through!" )
                                              : L( "  \xC2\xB7  raus", "  \xC2\xB7  out" ) ),
                     place <= 2 ? goodColor() : badColor() );
                if ( p1 ) haptic( HapticE::FINISH );
            }
            if ( place == 1 || who >= 0 ) c.m_audio.cowbells( 3.0f );
        }
    }
}

void SkiCross::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_stageTime += dt;
    for ( FeedS &f : m_feed )
        if ( f.m_time >= 0.0f && ( f.m_time += dt ) > 2.2f ) f.m_time = -1.0f;
    for ( float &a : m_tapAge ) a += dt;
    const bool demo = c.m_launch.m_demo;
    SxControlS ctl[MaxPlayers];
    readControls( c, in, ctl );
    for ( int p = 0; p < MaxPlayers; ++p )
    {
        ctl[p].m_helpStart = m_help[p].m_start;
        ctl[p].m_helpPump = m_help[p].m_pump;
        ctl[p].m_helpJump = m_help[p].m_jump;
        ctl[p].m_helpPass = m_help[p].m_pass;
        ctl[p].m_helpLunge = m_help[p].m_lunge;
    }
    bool       go = in.m_jump.m_action || in.m_accept;
    const bool back = in.m_back;
    for ( int p = 0; p < m_players && m_players > 1; ++p ) go = go || ( ctl[p].m_press && !ctl[p].m_auto );

    // The slow motion of the finish: any button ends it.
    if ( m_replay )
    {
        // (The camera button changes between the television camera, the drone and the cable camera.)
        if ( in.m_camera && !m_photo )
            m_director.next();
        else if ( go || back || in.m_camera )
            m_replay = false;
        updateReplay( dt );
        go = false;
    }

    switch ( m_stage )
    {
    case StageE::INTRO:
        tutorialEvent( c, "intro" );
        if ( back )
            m_done = true;
        else if ( ( go && m_stageTime > 0.3f ) || ( ( demo || m_spectate ) && m_stageTime > 2.5f ) ||
                  ( m_drill && !m_book.m_summary && m_stageTime > 1.0f ) )
        {
            m_stage = StageE::RACE;
            m_stageTime = 0.0f;
            go = false;
        }
        break;
    case StageE::RACE:
    {
        if ( back && m_spectate )
        {
            recordHeat( c );
            m_stage = StageE::ROUND;
            m_stageTime = 0.0f;
            break;
        }
        // Back leaves the heat as it does in every other sport (it was only the spectator's way out: a player had to ride the
        // whole heat to the end before the result let him go; the random player of --fuzz found it).
        if ( back && !demo )
        {
            m_done = true;
            break;
        }
        // The heat at its fixed step; a press counts in the first step of the frame only.
        const std::array<int, 4> hr = humanRacers();
        SxControlS               per[4];
        for ( int h = 0; h < MaxPlayers; ++h )
            if ( hr[h] >= 0 ) per[hr[h]] = ctl[h];
        m_accum = std::min( m_accum + dt, 0.25f );
        // (COLDGOLD_FALL: the viewed racer down after so many seconds of the heat, to look at the falls.)
        if ( tumbleForcedAt() >= 0.0f && m_heat.raceTime() > tumbleForcedAt() && !m_forcedFall )
        {
            m_forcedFall = true;
            m_heat.throwDown( m_view[0].m_racer );
        }
        while ( m_accum >= SxStep )
        {
            m_heat.step( per, demo || m_spectate );
            for ( SxControlS &p : per ) p.m_press = false;
            m_accum -= SxStep;
        }
        // The television's splits: the first rider of the heat to pass a point is the leader the player is held against; the
        // banner names the player's place in the heat there.
        if ( !m_spectate && !m_drill && hr[0] >= 0 && m_heat.raceTime() > 0.0f && m_course.finish() > 1.0f )
        {
            const float rt = m_heat.raceTime();
            for ( size_t i = 0; i < m_heat.racers().size(); ++i )
            {
                const SxRacerS &o = m_heat.racers()[i];
                if ( static_cast<int>( i ) != hr[0] && o.m_entry >= 0 )
                    m_board.note( std::min( 1.0f, o.m_s / m_course.finish() ), rt, m_cup.field()[static_cast<size_t>( o.m_entry )].m_name );
            }
            const SxRacerS &me = m_heat.racers()[static_cast<size_t>( hr[0] )];
            const std::vector<int> order = m_heat.order();
            const int place = static_cast<int>( std::find( order.begin(), order.end(), hr[0] ) - order.begin() ) + 1;
            m_board.player( std::min( 1.0f, me.m_s / m_course.finish() ), rt, std::string( L( "Platz ", "Place " ) ) + std::to_string( place ) );
        }
        // The starter's cadence: three beats, the gate drops on the fourth; then the rhythm ticks on.
        const float t = m_heat.clock();
        while ( m_beatHeard < SxLastBeat && t >= m_heat.beatTime( m_beatHeard + 1 ) )
        {
            ++m_beatHeard;
            if ( m_beatHeard < SxGoBeat )
                c.m_audio.beep( false );
            else if ( m_beatHeard == SxGoBeat )
            {
                c.m_audio.beep( true );
                c.m_audio.clack( 1.0f );
                if ( !m_drill ) commentary().go( GoE::QUIET );
            }
            else
                c.m_audio.clack( 0.35f );
            // The rhythm in the hands too: a light tick on every beat (players only).
            if ( !demo && hr[0] >= 0 && m_heat.racers()[hr[0]].m_nextBeat <= SxLastBeat ) rumble( 0.0f, 0.18f, 0.06f );
        }
        events( c );
        if ( hr[0] >= 0 && c.m_tutor )
        {
            // The rings of the first player for "Erste Schritte".
            const SxHeat::CueInfoS cu = m_heat.cue( hr[0] );
            if ( cu.m_until < 1.2f )
                switch ( cu.m_kind )
                {
                case SxTapE::START: tutorialEvent( c, "gate_cue" ); break;
                case SxTapE::PUMP: tutorialEvent( c, "rollers_cue" ); break;
                case SxTapE::JUMP: tutorialEvent( c, "lip_cue" ); break;
                case SxTapE::PASS: tutorialEvent( c, "pass_cue" ); break;
                case SxTapE::LUNGE: tutorialEvent( c, "lunge_cue" ); break;
                default: break;
                }
            if ( m_heat.racers()[hr[0]].m_state == SxStateE::FINISHED ) tutorialEvent( c, "finish" );
        }
        if ( m_drill )
        {
            updateDrill( c, go, dt );
            break;
        }
        // The first player's place in the pack: a place won is an overtaking move for the commentator.
        if ( hr[0] >= 0 && m_heat.racers()[hr[0]].m_state != SxStateE::FINISHED )
        {
            const std::vector<int> order = m_heat.order();
            commentary().position( static_cast<int>( std::find( order.begin(), order.end(), hr[0] ) - order.begin() ) );
        }
        // The players through: the rest of the heat at once on a press; the heat over: its result soon after.
        bool humansDone = !m_spectate;
        for ( int h = 0; h < MaxPlayers; ++h )
            if ( hr[h] >= 0 && m_heat.racers()[hr[h]].m_state != SxStateE::FINISHED ) humansDone = false;
        if ( humansDone && go && !m_heat.over() ) m_heat.runToEnd();
        if ( m_heat.over() && m_overTime < 0.0f )
        {
            m_overTime = 0.0f;
            checkCloseFinish( c.m_launch.m_photoFinish );
        }
        if ( m_overTime >= 0.0f && ( m_overTime += dt ) > 2.5f )
        {
            recordHeat( c );
            m_stage = StageE::RESULT;
            m_stageTime = 0.0f;
        }
        break;
    }
    case StageE::RESULT:
        if ( !m_replay && m_tape.size() > 2 && ( in.m_camera || ( c.m_launch.m_replay && !m_replayShown ) ) )
        {
            // The slow motion: from a few seconds before the first over the line until the second is through.
            const std::vector<int> order = m_heat.order();
            float                  first = 1e9f, second = 0.0f;
            for ( int k = 0; k < 2; ++k )
            {
                const float f = m_heat.racers()[order[k]].m_finish + m_heat.goTime();
                first = std::min( first, f );
                second = std::max( second, f );
            }
            m_replay = true;
            m_replayShown = true;
            m_replayT = std::max( m_tape.front().m_t, first - 4.0f );
            m_replayEnd = std::min( m_tape.back().m_t, ( second - first < 1.0f ? second : first ) + 1.5f );
            // The television camera first; the line crossings in super slow motion.
            m_director.start( ReplayCamE::TV, { first, second } );
            {
                const Matrix &w = m_tape.front().m_world[static_cast<size_t>( order[0] )];
                m_replayAt = { w.m12, w.m13, w.m14 };
            }
            updateReplay( 0.0f );
            go = false;
        }
        if ( back && !m_replay )
            m_done = true;
        else if ( ( go && m_stageTime > 0.5f ) || ( demo && !m_replay && m_stageTime > 4.0f ) )
        {
            if ( m_quick == 2 && m_event )
            {
                // The party's heat is the whole event: its order are the places.
                m_eventOver = true;
                m_done = true;
            }
            m_stage = StageE::ROUND;
            m_stageTime = 0.0f;
        }
        break;
    case StageE::ROUND:
        if ( back )
            m_done = true;
        else if ( ( go && m_stageTime > 0.4f ) || ( demo && m_stageTime > 3.5f ) )
            nextHeat();
        break;
    case StageE::FINAL:
        if ( m_stageTime <= dt && !demo )
        {
            // The best place on this course.
            RecordS &rec = c.m_settings.record( recordSport(), key() );
            for ( int h = 0; h < m_players; ++h )
            {
                const int p = m_team ? teamPlace() : m_cup.place( h );
                if ( p > 0 && ( rec.m_points <= 0.0f || p < rec.m_points ) ) rec.m_points = static_cast<float>( p );
            }
        }
        if ( back )
            m_done = true;
        else if ( ( go && m_stageTime > 0.8f ) || ( demo && m_stageTime > 6.0f ) )
        {
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newCup();
        }
        break;
    }

    updateLooks();
    // The tape for the slow motion: the heat's last twelve seconds.
    if ( m_stage == StageE::RACE )
    {
        TapeS t;
        t.m_t = m_heat.clock();
        for ( int k = 0; k < 4; ++k )
        {
            t.m_in[k] = m_look[k].m_in;
            t.m_world[k] = m_look[k].m_world;
        }
        m_tape.push_back( t );
        while ( !m_tape.empty() && m_tape.front().m_t < t.m_t - 12.0f ) m_tape.pop_front();
    }
    // Watching (or no player), the camera follows the leader.
    const std::array<int, 4> hr = humanRacers();
    if ( hr[0] < 0 && hr[1] < 0 && hr[2] < 0 && hr[3] < 0 ) m_view[0].m_racer = m_heat.order()[0];
    if ( m_leaderView ) m_view[3].m_racer = m_heat.order()[0];
    for ( int v = 0; v < m_views; ++v ) updateView( m_view[v], c.m_launch.m_closeup, dt );
    if ( m_views < 2 ) m_view[1] = m_view[0];

    // Snow thrown up in the turns and after a fall; over the line a hockey stop's sheet of snow once the racer brakes
    // (SnowFx).
    int who = -1;
    for ( const SxRacerS &r : m_heat.racers() )
    {
        ++who;
        if ( who < 4 && !m_replay )
        {
            const bool over = r.m_state == SxStateE::FINISHED;
            if ( over && !m_stopped[who] && !r.m_air && r.m_v < 14.0f && r.m_v > 4.0f )
            {
                m_fx.hockeyStop( m_course.point( r.m_s, r.m_u ), m_course.tangent( r.m_s ) * r.m_v );
                m_stopped[who] = true;
            }
            else if ( !over )
                m_stopped[who] = false;
            if ( r.m_state == SxStateE::RACE && !r.m_air )
                m_fx.carve( m_course.point( r.m_s, r.m_u ), m_course.left( r.m_s ) * ( r.m_lean > 0.0f ? -1.0f : 1.0f ),
                            m_course.tangent( r.m_s ) * r.m_v, clampf( ( std::fabs( r.m_lean ) - 0.15f ) / 0.55f, 0.0f, 1.0f ), dt );
        }
        if ( r.m_air || r.m_state == SxStateE::GATE || r.m_v < 6.0f ) continue;
        const float rate =
            r.m_state == SxStateE::CRASH ? 1.0f : clampf( std::fabs( r.m_lean ) * 1.6f - 0.35f, 0.0f, 1.0f );
        if ( m_rng.uniform() < rate * dt * 40.0f )
        {
            const Vector3 p = m_course.point( r.m_s, r.m_u );
            const Vector3 side = m_course.left( r.m_s ) * ( r.m_lean > 0.0f ? -1.0f : 1.0f );
            m_spray.push_back( { p + Vector3{ 0, 0.1f, 0 },
                                 m_course.tangent( r.m_s ) * ( r.m_v * 0.5f ) + side * m_rng.range( 1.0f, 3.5f ) +
                                     Vector3{ 0, m_rng.range( 0.8f, 2.4f ), 0 },
                                 m_rng.range( 0.35f, 0.8f ), m_rng.range( 0.25f, 0.5f ) } );
        }
    }
    for ( SprayS &s : m_spray )
    {
        s.m_vel.y -= 6.0f * dt;
        s.m_vel = s.m_vel * std::exp( -2.2f * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    std::erase_if( m_spray, []( const SprayS &s ) { return s.m_life <= 0.0f; } );
    if ( m_spray.size() > 900 ) m_spray.erase( m_spray.begin(), m_spray.begin() + 200 );
    m_fx.update( dt );

    // The crowd, the snow, the sound.
    const SxRacerS &me = m_heat.racers()[m_view[0].m_racer];
    const float     toFinish = m_course.finish() - me.m_s;
    const float near = clampf( smooth01( 1.0f - toFinish / 250.0f ) + ( me.m_s < 40.0f ? 0.5f : 0.0f ), 0.0f, 1.0f );
    const float want = m_stage == StageE::RACE ? 0.25f + 0.6f * near : m_stage == StageE::FINAL ? 0.9f : 0.3f;
    m_cheer = approach( m_cheer, c.m_launch.m_cheer ? 1.0f : want, 1.5f, dt );
    if ( m_stage == StageE::RACE ) m_fans.react( m_course.point( me.m_s, me.m_u ), 0.6f );   // as the pack passes
    m_fans.update( c.m_figure, m_cheer, m_view[0].m_cam.position, dt );
    {
        // The people at the edge: the starter with the cadence, the coaches and the flags with the pack.
        SidelineCueS cue;
        cue.m_focus = m_course.point( me.m_s, me.m_u );
        cue.m_excite = m_stage == StageE::RACE ? 0.3f + 0.7f * near : 0.2f;
        const float t = m_heat.clock(), drop = m_heat.goTime(), first = m_heat.beatTime( 1 );
        cue.m_signal = m_stage != StageE::RACE || t < first - 0.4f ? -1.0f
                       : t < drop ? clampf( ( t - first + 0.4f ) / ( drop - first + 0.4f ), 0.0f, 0.99f )
                                  : 1.0f + ( t - drop );
        cue.m_between = false;
        m_people.update( c.m_figure, cue, m_view[0].m_cam.position, dt );
    }
    m_snowfall.update( m_view[0].m_cam.position, m_light.m_snow, { 0.4f, 0.0f, 0.2f }, dt );
    m_snowfall.stream( m_replay ? Vector3{} : m_course.tangent( me.m_s ) * me.m_v,
                       m_stage == StageE::RACE ? clampf( ( me.m_v - 10.0f ) / 14.0f, 0.0f, 1.0f ) : 0.0f );
    const float air = m_stage == StageE::RACE ? clampf( me.m_v / 24.0f, 0.0f, 1.0f ) : 0.0f;
    c.m_audio.setWind( 0.05f + 0.7f * air * air, 0.3f + 0.6f * air );
    c.m_audio.setSkis( me.m_air || m_stage != StageE::RACE || me.m_state == SxStateE::GATE
                           ? 0.0f
                           : clampf( me.m_v / 22.0f, 0.0f, 1.0f ) * 0.5f,
                       0.0f );
    c.m_audio.setCrowd( 0.15f + 0.35f * near, m_cheer );
    if ( m_stage == StageE::RACE && !demo && hr[0] >= 0 )
    {
        const SxRacerS &p = m_heat.racers()[hr[0]];
        if ( p.m_state == SxStateE::RACE && !p.m_air )
            rumbleHold( clampf( ( p.m_v - 12.0f ) / 40.0f, 0.0f, 0.2f ),
                        clampf( std::fabs( p.m_lean ) * 0.4f, 0.0f, 0.3f ) );
    }
}

Matrix SkiCross::racerMatrix( const SxRacerS &r ) const
{
    const Vector3 t = m_course.tangent( r.m_s ), l = m_course.left( r.m_s );
    const Vector3 heading = t * std::cos( r.m_psi ) + l * std::sin( r.m_psi );
    // On the snow the skis lie on it; in the air they stay near the slope below, as the racers hold them.
    Vector3 n = m_course.normal( r.m_s, r.m_u );
    if ( r.m_air ) n = Vector3Normalize( Vector3Lerp( n, { 0, 1, 0 }, 0.25f ) );
    Vector3 f = Vector3Normalize( heading - n * Vector3DotProduct( heading, n ) );
    Vector3 u = n;
    Vector3 lft = Vector3CrossProduct( u, f );
    float   roll = r.m_lean * 0.8f;
    float   pitch = 0.0f;
    if ( r.m_state == SxStateE::CRASH )
    {
        // Tumbling: over the side and head over heels, dying away.
        roll += r.m_crashSpin;
        pitch = 0.6f * std::sin( r.m_crashSpin * 0.7f );
    }
    const Vector3 u2 = u * std::cos( roll ) + lft * std::sin( roll );
    const Vector3 l2 = lft * std::cos( roll ) - u * std::sin( roll );
    u = u2;
    lft = l2;
    if ( pitch != 0.0f )
    {
        const Vector3 f2 = f * std::cos( pitch ) - u * std::sin( pitch );
        u = Vector3Normalize( u * std::cos( pitch ) + f * std::sin( pitch ) );
        f = f2;
    }
    f = Vector3CrossProduct( lft, u );
    const Vector3 p = m_course.point( r.m_s, r.m_u );
    Matrix        m = MatrixIdentity();
    m.m0 = lft.x, m.m1 = lft.y, m.m2 = lft.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = p.x, m.m13 = r.m_y + 0.02f, m.m14 = p.z;
    return m;
}

void SkiCross::updateLooks()
{
    const float            beat = ( m_heat.clock() - SxFirstBeat ) / SxBeat;
    const std::vector<int> order = m_heat.order();
    for ( size_t i = 0; i < m_heat.racers().size() && i < 4; ++i )
    {
        const SxRacerS &r = m_heat.racers()[i];
        LookS          &l = m_look[i];
        SxPoseInS       p;
        p.m_body = l.m_body;
        p.m_time = m_clock + i * 0.77f;
        p.m_speed = r.m_v;
        switch ( r.m_state )
        {
        case SxStateE::GATE:
            // Crouched at the handles, rocking back and forth with the starter's cadence (a breath before it).
            p.m_gate = 1.0f;
            p.m_rock = m_stage == StageE::RACE && beat > -1.0f ? 0.85f * std::sin( ( beat + 0.25f ) * 2.0f * Pi )
                                                               : 0.15f * std::sin( m_clock * 1.3f + i );
            break;
        case SxStateE::RACE:
        case SxStateE::FINISHED:
        {
            const bool through = r.m_state == SxStateE::FINISHED;
            p.m_stance = through ? 1.0f - smooth01( r.m_stateTime / 1.4f ) : 1.0f;
            p.m_tuck = r.m_tuck;
            p.m_comp = r.m_comp;
            p.m_air = r.m_air ? smooth01( r.m_airTime / 0.18f ) : 0.0f;
            p.m_pull = r.m_pullT >= 0.0f ? r.m_pullT / 0.6f * 0.8f : -1.0f;
            p.m_pole = r.m_poleT >= 0.0f ? r.m_poleT / 0.5f : -1.0f;
            p.m_skate = r.m_skateT >= 0.0f ? r.m_skateT / 0.5f : -1.0f;
            p.m_skateSide = r.m_skateSide;
            p.m_lean = r.m_lean;
            p.m_wobble = r.m_wobble;
            if ( through && !order.empty() && order[0] == static_cast<int>( i ) )
                p.m_cheer = smooth01( ( r.m_stateTime - 1.0f ) / 0.6f );
            // (Through the line and slowed down: the feelings by the place, Cheer.h.)
            if ( through && r.m_stateTime > 1.4f )
                for ( size_t k = 0; k < order.size(); ++k )
                    if ( order[k] == static_cast<int>( i ) )
                    {
                        p.m_cheerT = r.m_stateTime - 1.4f;
                        p.m_place = static_cast<int>( k ) + 1;
                    }
            break;
        }
        case SxStateE::CRASH:
            p.m_fall = smooth01( r.m_stateTime / 0.25f ) * ( 1.0f - smooth01( ( r.m_stateTime - 2.4f ) / 0.6f ) );
            p.m_fallT = r.m_stateTime;
            break;
        }
        l.m_in = p;
        l.m_world = racerMatrix( r );
    }
}

void SkiCross::updateView( ViewS &v, bool closeup, float dt )
{
    const SxRacerS &r = m_heat.racers()[v.m_racer];
    const Vector3 at = { m_look[v.m_racer].m_world.m12, m_look[v.m_racer].m_world.m13, m_look[v.m_racer].m_world.m14 };
    const float   fast = clampf( ( r.m_v - 8.0f ) / 16.0f, 0.0f, 1.0f );
    Vector3       wantPos, wantTarget;
    float         wantFov = 64.0f + 22.0f * fast;
    float         rate = 9.0f;
    int           mode = 0;
    // The start's camera until the racer has left the start house behind and comes down the ramp past it.
    bool gate =
        m_stage == StageE::INTRO ||
        ( m_stage == StageE::RACE && ( r.m_state == SxStateE::GATE || r.m_s < 5.5f ) && m_heat.raceTime() < 4.0f );
    if ( gate )
    {
        // The start: down the ramp, low, looking back up at the four in their gates under the start house.
        mode = 1;
        wantPos = m_course.point( 7.0f, 0.5f, 1.15f );
        wantTarget = m_course.point( -0.6f, 0.0f, 0.95f );
        wantFov = 56.0f;
        // As they come, the camera turns with the player down the ramp.
        if ( m_stage == StageE::RACE && r.m_s > 0.5f )
            wantTarget = Vector3Lerp( wantTarget, at + Vector3{ 0.0f, 0.9f, 0.0f }, smooth01( r.m_s / 6.0f ) );
    }
    else if ( r.m_state == SxStateE::FINISHED && r.m_stateTime > 1.2f )
    {
        // Through: high over the run-out, looking back up through the arch at the next racer to come over the line
        // (when all are through, at the line).
        mode = 2;
        const float f = m_course.finish();
        wantPos = m_course.point( f + 34.0f, 0.0f, 5.0f );
        wantTarget = m_course.point( f - 6.0f, 0.0f, 1.0f );
        float next = -1.0f;
        for ( size_t k = 0; k < m_heat.racers().size(); ++k )
            if ( m_heat.racers()[k].m_state != SxStateE::FINISHED && m_heat.racers()[k].m_s > next )
                next = m_heat.racers()[k].m_s;
        if ( next > 0.0f ) wantTarget = m_course.point( clampf( next, f - 45.0f, f - 6.0f ), 0.0f, 1.0f );
        wantFov = 50.0f;
        rate = 3.0f;
    }
    else
    {
        // Behind, low, closer and wider the faster; looking along the course ahead (into the berm), drawn towards
        // the racers ahead, pulled back a little when one is alongside.
        const float back = std::min( lerpf( 4.8f, 3.6f, fast ), std::max( 2.5f, r.m_s - 1.0f ) ),
                    up = lerpf( 1.9f, 1.35f, fast );
        wantPos = m_course.point( r.m_s - back, r.m_u * 0.75f );
        wantPos.y = std::max( wantPos.y, r.m_y - back * 0.35f ) + up;
        wantTarget = m_course.point( r.m_s + 9.0f, r.m_u * 0.5f, 0.6f );
        Vector3 pack{};
        float   weight = 0.0f;
        bool    beside = false;
        for ( size_t k = 0; k < m_heat.racers().size(); ++k )
        {
            if ( static_cast<int>( k ) == v.m_racer ) continue;
            const SxRacerS &o = m_heat.racers()[k];
            const float     gap = o.m_s - r.m_s;
            if ( gap > 1.5f && gap < 26.0f && o.m_state != SxStateE::FINISHED )
            {
                const float w = 1.0f - gap / 26.0f;
                pack = pack + Vector3{ m_look[k].m_world.m12, m_look[k].m_world.m13 + 0.8f, m_look[k].m_world.m14 } * w;
                weight += w;
            }
            if ( gap > -4.0f && gap <= 1.5f ) beside = true;
            // Someone right behind, between the camera and the player: up over his head.
            if ( gap < -0.5f && gap > -back - 1.5f && std::fabs( o.m_u - r.m_u ) < 2.2f )
                wantPos.y += 1.1f * ( 1.0f - std::fabs( o.m_u - r.m_u ) / 2.2f );
        }
        if ( weight > 0.0f )
            wantTarget = Vector3Lerp( wantTarget, pack * ( 1.0f / weight ), 0.3f * std::min( weight, 1.0f ) );
        if ( beside )
        {
            wantFov += 7.0f;
            wantPos = wantPos + ( wantPos - at ) * 0.18f;
        }
        if ( r.m_air )
        {
            const float lift = smooth01( r.m_airTime / 0.4f );
            wantPos.y += 1.2f * lift;
            wantTarget.y -= 0.8f * lift;
        }
        if ( r.m_state == SxStateE::CRASH ) wantFov = 55.0f;
    }
    if ( closeup && m_stage == StageE::RACE && m_heat.raceTime() > 0.0f )
    {
        // Close to the racer, slowly round him, to look at the body from every side.
        mode = 3;
        const Vector3 f = m_course.tangent( r.m_s ), side = m_course.left( r.m_s );
        const float   orbit = m_clock * 0.45f;
        gate = false;
        wantPos = at + ( side * std::cos( orbit ) + f * std::sin( orbit ) ) * 3.0f + Vector3{ 0.0f, 1.0f, 0.0f };
        wantTarget = at + Vector3{ 0.0f, 0.75f, 0.0f };
        wantFov = 44.0f;
        rate = 40.0f;
    }
    if ( mode != v.m_mode ) v.m_cut = true;
    v.m_mode = mode;
    // Never under the snow.
    float       s = 0.0f, u = 0.0f;
    const float beyond = m_course.locate( wantPos, s, u );
    float       ground = m_course.terrain( wantPos.x, wantPos.z );
    if ( beyond < 1.0f && std::fabs( u ) < m_course.halfWidth( s ) + 2.0f )
        ground =
            std::max( ground, m_course.ground( s, u ) + ( std::fabs( u ) > m_course.halfWidth( s ) ? 1.0f : 0.0f ) );
    wantPos.y = std::max( wantPos.y, ground + 0.7f );
    if ( v.m_cut )
    {
        v.m_pos = wantPos;
        v.m_target = wantTarget;
        v.m_fov = wantFov;
        v.m_cut = false;
    }
    v.m_pos = approach3( v.m_pos, wantPos, rate, dt );
    v.m_target = approach3( v.m_target, wantTarget, rate * 1.4f, dt );
    v.m_fov = approach( v.m_fov, wantFov, 3.0f, dt );
    // The skis chatter at speed, a landing or a shoulder knocks the picture.
    v.m_kick = std::max( 0.0f, v.m_kick - dt * 3.0f );
    const float   chatter = mode == 0 && !r.m_air ? 0.022f * fast : 0.0f;
    const float   k = chatter + 0.09f * v.m_kick * v.m_kick;
    const Vector3 shake = { 0.0f, k * ( std::sin( m_clock * 47.0f ) + 0.6f * std::sin( m_clock * 83.0f + 2.0f ) ),
                            k * std::sin( m_clock * 31.0f + 1.0f ) };
    // The chase view leans into the berms and slides a little with the lean (the speed feel helper's bank and sway).
    v.m_bank = approach( v.m_bank, mode == 0 && !r.m_air ? clampf( r.m_lean * 0.16f * fast, -0.14f, 0.14f ) : 0.0f, 4.0f, dt );
    const Vector3 look = Vector3Normalize( v.m_target - v.m_pos );
    const Vector3 slide = Vector3Normalize( Vector3CrossProduct( look, { 0.0f, 1.0f, 0.0f } ) ) * ( v.m_bank * 1.6f );
    v.m_cam.position = v.m_pos + shake + slide;
    v.m_cam.target = v.m_target + shake * 0.5f;
    v.m_cam.up = Vector3RotateByAxisAngle( { 0.0f, 1.0f, 0.0f }, look, v.m_bank );
    v.m_cam.fovy = v.m_fov;
    v.m_cam.projection = CAMERA_PERSPECTIVE;
}

void SkiCross::checkCloseFinish( bool force )
{
    if ( m_closeChecked || m_tape.size() < 3 || false ) return;
    m_closeChecked = true;
    const std::vector<int> order = m_heat.order();
    const std::array<int, 4> hr = humanRacers();
    // The pairs that matter: the winner and the second; before the finals also the second and the third (one goes on).
    for ( int k = 0; k < ( m_cup.round() < 3 ? 2 : 1 ); ++k )
    {
        const SxRacerS &a = m_heat.racers()[order[k]], &b = m_heat.racers()[order[k + 1]];
        if ( a.m_finish < 0.0f || b.m_finish < 0.0f || ( b.m_finish - a.m_finish >= PhotoFinishMargin && !( force && k == 0 ) ) ) continue;
        const bool human = a.m_human >= 0 || b.m_human >= 0;
        if ( !human && !m_spectate ) continue;
        (void)hr;
        // The replay's window: the line's crossing 1.6 s in, the tape must reach back that far.
        const float cross = m_heat.goTime() + a.m_finish;
        if ( m_tape.front().m_t > cross - 1.6f ) continue;
        m_close.m_margin = b.m_finish - a.m_finish;
        m_close.m_nameA = entryName( a.m_entry );
        m_close.m_nameB = entryName( b.m_entry );
        m_close.m_timeA = a.m_finish;
        m_close.m_timeB = b.m_finish;
        m_close.m_span = 2.4f;
        m_close.m_scanFrom = 1.45f;
        m_close.m_scanTo = 1.9f;
        m_close.m_stretch = 8.0f;
        m_closeFrom = cross - 1.6f;
        m_closeReady = true;
        return;
    }
}

bool SkiCross::takeCloseFinish( CloseFinishS &out )
{
    if ( !m_closeReady ) return false;
    m_closeReady = false;
    out = m_close;
    return true;
}

void SkiCross::replayAt( SportContextS &c, float t )
{
    (void)c;
    if ( t < 0.0f || m_tape.size() < 2 )
    {
        m_photo = false;
        m_replay = false;
        return;
    }
    const float at = m_closeFrom + t;
    size_t      i = 0;
    while ( i + 1 < m_tape.size() && m_tape[i + 1].m_t < at ) ++i;
    m_replayFrame = m_tape[i];
    // The camera at the track's edge just past the line, low, looking across it (a finish camera: the line-scan picture
    // takes the column of the line, so the skiers must cross it sideways).
    const float   f = m_course.finish();
    const Vector3 line = m_course.point( f, 0.0f, 0.9f );
    m_replayCam.position = m_course.point( f + 13.0f, -( m_course.halfWidth( f + 13.0f ) - 1.5f ), 1.2f );
    m_replayCam.target = line;
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy = 34.0f;
    m_replayCam.projection = CAMERA_PERSPECTIVE;
    m_photo = true;
    m_replay = true;
}

void SkiCross::updateReplay( float dt )
{
    m_replayT += dt * 0.35f * m_director.pace( m_replayT );
    if ( m_replayT >= m_replayEnd || m_tape.empty() )
    {
        m_replay = false;
        return;
    }
    size_t i = 0;
    while ( i + 1 < m_tape.size() && m_tape[i + 1].m_t < m_replayT ) ++i;
    m_replayFrame = m_tape[i];
    // A television camera on a platform beside the finish straight, its long lens on the first two, panning with
    // them as they come down, pass it and cross the line.
    // (Close behind the winner the second shares the picture; far behind, the winner alone.)
    const std::vector<int> order = m_heat.order();
    const Matrix          &a = m_replayFrame.m_world[order[0]], &b = m_replayFrame.m_world[order[1]];
    const float            gap = m_heat.racers()[order[1]].m_finish - m_heat.racers()[order[0]].m_finish;
    const float            spread = Vector3Distance( { a.m12, a.m13, a.m14 }, { b.m12, b.m13, b.m14 } );
    const Vector3          mid = gap < 1.0f && spread < 25.0f
                                     ? Vector3Lerp( { a.m12, a.m13, a.m14 }, { b.m12, b.m13, b.m14 }, 0.4f )
                                     : Vector3{ a.m12, a.m13, a.m14 };
    const float            f = m_course.finish() - 22.0f;
    const Vector3          eye = m_course.point( f, -( m_course.halfWidth( f ) + 9.5f ), 6.0f );
    const float            frame = gap < 1.0f && spread < 25.0f ? 3.0f + 0.5f * spread : 3.0f;
    m_replayCam.position = eye;
    m_replayCam.target = mid + Vector3{ 0.0f, 0.9f, 0.0f };
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy =
        clampf( 2.0f * std::atan( frame / std::max( Vector3Distance( eye, mid ), 1.0f ) ) * RadToDeg, 4.0f, 60.0f );
    m_replayCam.projection = CAMERA_PERSPECTIVE;
    // The drone and the cable camera on the winner instead (ReplayCam.h).
    const Vector3 lead = { a.m12, a.m13, a.m14 };
    if ( dt > 0.0f && Vector3Distance( lead, m_replayAt ) > 0.02f ) m_replayHead = lead - m_replayAt;
    m_replayAt = lead;
    const auto ground = [this]( float x, float z ) { return m_course.terrain( x, z ); };
    if ( m_director.kind() == ReplayCamE::DRONE )
        m_replayCam = m_director.drone( lead + Vector3{ 0.0f, 0.8f, 0.0f }, m_replayHead, ground, dt );
    else if ( m_director.kind() == ReplayCamE::CABLE )
        m_replayCam = m_director.cable( lead + Vector3{ 0.0f, 0.8f, 0.0f }, m_replayHead, ground, dt );
}

void SkiCross::drawScene( SportContextS &c, const Camera3D &cam, int racer, bool split )
{
    Renderer &r = c.m_renderer;
    // The racers' bodies (from the tape in the slow motion).
    std::array<Matrix, 4> world, boardWorld;
    for ( int k = 0; k < 4; ++k )
    {
        const SxPoseInS &in = m_replay ? m_replayFrame.m_in[k] : m_look[k].m_in;
        world[k] = m_replay ? m_replayFrame.m_world[k] : m_look[k].m_world;
        if ( !m_snowboard )
        {
            poseSkiCross( c.m_figure, in, m_look[k].m_pose, &world[k] );
            continue;
        }
        // A snowboarder stands sideways: his frame (x along the board towards its nose for a regular rider, z the way
        // his chest faces) turned a quarter about the skier's up. The motion layer as for the skiers: the body lags
        // and settles over the board on the race's (or the tape's) clock, the feet on the board, the pull out of the
        // gate and a skating push shown at once.
        boardWorld[k] = MatrixMultiply( MatrixRotateY( m_look[k].m_goofy ? 0.5f * Pi : -0.5f * Pi ), world[k] );
        // A real fall on the rider's own slide (Tumble.h), the feelings after the heat by the place (Cheer.h).
        SnowboardBody &rider = m_riders[static_cast<size_t>( k )];
        const bool     falling = in.m_fallT >= 0.0f && rider.tumble().on();
        const bool     cheering = in.m_cheerT >= 0.0f && in.m_place > 0 && !falling;
        if ( !cheering )
            rider.cheer().stop();
        else if ( !rider.cheer().on() )
            rider.cheer().start( in.m_place == 1   ? CheerResultE::WIN
                                 : in.m_place == 2 ? CheerResultE::PODIUM
                                                   : CheerResultE::POOR,
                                 static_cast<unsigned>( k ) * 31u + static_cast<unsigned>( m_heatIndex ) * 7u + 2u, false );
        rider.cheerAt( cheering ? in.m_cheerT : -1.0f );
        rider.fallAt( falling ? in.m_fallT : -1.0f );
        MotionCueS cue;
        cue.m_world = boardWorld[k];
        cue.m_clock = in.m_time;
        cue.m_snap = !falling && ( in.m_pull >= 0.0f || in.m_skate >= 0.0f ) ? 1.0f : 0.0f;
        rider.update( c.m_figure, m_look[k].m_body, boardCrossPose( in, m_look[k].m_goofy ), &cue );
    }
    const Vector3 focus = { world[racer].m12, world[racer].m13, world[racer].m14 };
    const float   gate = m_heat.gateOpen();
    auto          scene = [&]( bool shadow )
    {
        r.draw( m_scene.m_far, SurfaceE::SNOW );
        r.draw( m_scene.m_terrain, SurfaceE::SNOW );
        r.draw( m_scene.m_walls, SurfaceE::SNOW );
        r.draw( m_scene.m_track, SurfaceE::PISTE );
        r.draw( m_scene.m_trees, SurfaceE::TREE );
        m_scene.drawDressing( r, shadow ? focus : cam.position );
        r.draw( m_scene.m_props, SurfaceE::BUILT );
        r.draw( m_scene.m_signs, SurfaceE::SIGN );
        r.draw( m_scene.m_lamps, SurfaceE::GLOW );
        // The gates: standing up, then falling forward onto the snow.
        // (Its frame right-handed: x across, y up, z down the course; a mirrored one turned the bars' faces inwards and
        // they vanished with the back faces culled.)
        const Vector3 t = m_course.tangent( 0.0f ), l = Vector3Normalize( Vector3CrossProduct( { 0.0f, 1.0f, 0.0f }, t ) );
        for ( float lane : SxGateLanes )
        {
            const Vector3 p = m_course.point( 0.06f, lane );
            Matrix        m = MatrixIdentity();
            m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
            m.m8 = t.x, m.m9 = t.y, m.m10 = t.z;
            m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
            r.draw( m_scene.m_gateBar, SurfaceE::PLAIN, MatrixMultiply( MatrixRotateX( gate * 1.45f ), m ) );
        }
        if ( !shadow ) r.draw( m_scene.m_lines, SurfaceE::PLAIN );
        m_fans.draw( r, c.m_figure );
        m_people.draw( r, c.m_figure );
        m_scene.m_tv.draw( r );
        for ( int k = 0; k < 4; ++k )
            if ( m_snowboard )
                m_riders[k].draw( r, c.m_figure, boardWorld[k], m_look[k].m_outfit, m_look[k].m_design );
            else
                drawSkiCross( r, c.m_figure, m_gear, m_look[k].m_pose, world[k], m_look[k].m_body, m_look[k].m_outfit );
        if ( shadow ) return;
        // Without the shadow map: a soft dark spot under each racer.
        if ( !r.shadows() )
        {
            rlBegin( RL_TRIANGLES );
            for ( int k = 0; k < 4; ++k )
            {
                const SxRacerS     &q = m_heat.racers()[k];
                const float         h = q.m_y - m_course.ground( q.m_s, q.m_u );
                const unsigned char a = static_cast<unsigned char>( 90.0f * clampf( 1.0f - h / 8.0f, 0.2f, 1.0f ) );
                const Vector3       tt = m_course.tangent( q.m_s ), ll = m_course.left( q.m_s );
                const Vector3       p0 = m_course.point( q.m_s, q.m_u, 0.03f );
                for ( int j = 0; j < 12; ++j )
                {
                    const float   a0 = 2.0f * Pi * j / 12.0f, a1 = 2.0f * Pi * ( j + 1 ) / 12.0f;
                    const Vector3 e0 = p0 + tt * ( 0.9f * std::cos( a0 ) ) + ll * ( 0.35f * std::sin( a0 ) );
                    const Vector3 e1 = p0 + tt * ( 0.9f * std::cos( a1 ) ) + ll * ( 0.35f * std::sin( a1 ) );
                    rlColor4ub( 30, 40, 60, a );
                    rlVertex3f( p0.x, p0.y, p0.z );
                    rlColor4ub( 30, 40, 60, 0 );
                    rlVertex3f( e1.x, e1.y, e1.z );
                    rlVertex3f( e0.x, e0.y, e0.z );
                }
            }
            rlEnd();
        }
        beginPuffs();
        for ( const SprayS &s : m_spray )
        {
            const unsigned char a = static_cast<unsigned char>( clampf( s.m_life * 2.0f, 0.0f, 1.0f ) * 110.0f );
            drawPuff( cam, s.m_pos, s.m_size + 0.4f * clampf( 1.0f - s.m_life, 0.0f, 1.0f ), { 246, 249, 255, a },
                      Vector3Normalize( m_light.m_sunDir ) );
        }
        endPuffs();
        m_fx.setQuality( split ? std::min( c.m_settings.m_graphics, 1 ) : c.m_settings.m_graphics );
        m_fx.draw( cam, m_light );
        if ( !split ) m_snowfall.draw( cam );
    };
    // Each course its own mountains: the classic under glaciers, the summit jump below pale towers, the night course
    // before the foothills.
    const unsigned seed = m_course.spec().m_seed;
    if ( m_resort )
        r.setPanorama( m_resort->m_panorama, m_scene.m_panoramaY, m_resort->m_panoramaTurn );
    else
        r.setPanorama( seed == 7u ? P_DOLOMITES : seed == 11u ? P_PREALPS : P_ALPINE, m_scene.m_panoramaY, 0.5f * seed );
    if ( !split )
    {
        r.shadowPass( focus + m_course.tangent( m_heat.racers()[racer].m_s ) * 10.0f, 40.0f, m_light,
                      [&]() { scene( true ); } );
        // The video wall's live picture: the heat's leader.
        int lead = 0;
        for ( int k = 1; k < 4; ++k )
            if ( m_heat.racers()[k].m_s > m_heat.racers()[lead].m_s ) lead = k;
        m_scene.m_tv.capture( r, cam, { world[lead].m12, world[lead].m13, world[lead].m14 }, m_light, m_clock,
                              [&]() { scene( true ); } );
    }
    r.setReplay( m_replay );
    r.begin( cam, m_light, m_clock );
    // The groomer's corduroy and the ski tracks stream past near the camera (not in a split screen or the replay).
    if ( !split && !m_replay && c.m_settings.m_graphics >= 1 )
        r.setSnowStreaks( snowStreaks( m_stage == StageE::RACE ? m_heat.racers()[racer].m_v : 0.0f ) );
    r.setLampZone( m_scene.m_zone.x, m_scene.m_zone.y, m_scene.m_zone.z, 140.0f );
    r.setMarks( m_course.finish(), 0.0f, 0.0f, 0.0f );
    r.setShadow( focus + Vector3{ 0.0f, 0.6f, 0.0f }, m_course.tangent( m_heat.racers()[racer].m_s ), { 1.1f, 0.45f },
                 0.0f );
    scene( false );
    const SxRacerS &me = m_heat.racers()[racer];
    if ( !m_replay && !split && m_stage == StageE::RACE && me.m_state == SxStateE::RACE )
        r.setMotionBlur( c.m_settings.m_graphics >= 1 ? speedBlur( me.m_v, 9.0f, 24.0f, 0.5f ) : 0.0f );
    if ( m_replay && !m_photo && c.m_settings.m_graphics >= 1 ) r.setMotionBlur( m_director.blur( m_replayT ) );
    r.end();
}

void SkiCross::draw( SportContextS &c )
{
    Renderer   &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.82f );
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const bool  split = m_views > 1 && !m_replay && m_stage == StageE::RACE;
    if ( !split )
    {
        drawScene( c, m_replay ? m_replayCam : m_view[0].m_cam, m_view[0].m_racer, false );
        if ( m_photo ) return;   // the photo finish draws its own overlay
        if ( m_replay )
        {
            drawReplayBadge( c.m_ui, actionName( c.m_gamepad, c.m_settings ) + L( ": zur\xC3\xBC"
                                                                                  "ck",
                                                                                  ": back" ) );
            return;
        }
        if ( m_stage == StageE::RACE ) drawHud( c, m_view[0], { 0.0f, 0.0f, w, h } );
    }
    else
    {
        // Two players: each his half, one above the other; three or four: a 2x2 grid (with three the fourth quarter
        // follows the heat's leader). Drawn without the shadow map and the after-effects (the pictures a frame stay
        // within the Steam Deck's time that way; a grid's pictures are a quarter of the screen each).
        const Rectangle cell0 = viewCell( 0, m_views, w, h );
        const int       rw = static_cast<int>( GetRenderWidth() * cell0.width / w ),
                        rh = static_cast<int>( GetRenderHeight() * cell0.height / h );
        if ( m_half.id == 0 || m_half.texture.width != rw || m_half.texture.height != rh )
        {
            if ( m_half.id > 0 ) UnloadRenderTexture( m_half );
            m_half = LoadRenderTexture( rw, rh );
        }
        r.setQuality( 0 );
        for ( int v = 0; v < m_views; ++v )
        {
            const Rectangle cell = viewCell( v, m_views, w, h );
            BeginTextureMode( m_half );
            ClearBackground( fog );
            drawScene( c, m_view[v].m_cam, m_view[v].m_racer, true );
            EndTextureMode();
            DrawTexturePro( m_half.texture, { 0.0f, 0.0f, static_cast<float>( rw ), static_cast<float>( -rh ) }, cell,
                            { 0.0f, 0.0f }, 0.0f, WHITE );
        }
        r.setQuality( c.m_settings.m_graphics );
        drawSeams( m_views, w, h );
        for ( int v = 0; v < m_views; ++v )
        {
            const Rectangle cell = viewCell( v, m_views, w, h );
            drawHud( c, m_view[v], cell );
            const int who = m_heat.racers()[m_view[v].m_racer].m_human;
            const float s = Ui::scale() * ( m_views > 2 ? 0.7f : 0.72f );
            if ( m_leaderView && v == 3 )
            {
                const Rectangle chip = { cell.x, cell.y + 22 * s, cell.width, 30 * s };
                c.m_ui.panel( { chip.x + chip.width * 0.5f - 110 * s, chip.y, 220 * s, chip.height }, { 10, 18, 34, 190 } );
                c.m_ui.text( L( "Spitze des Laufs", "Heat leader" ), chip.x + chip.width * 0.5f, chip.y + 4 * s, 18 * s,
                             { 250, 250, 252, 255 }, AlignE::CENTER );
            }
            else if ( who >= 0 )
            {
                drawPlayerChip( c.m_ui, cell, who, m_players, m_seats.label( who, m_players ), s, m_views > 2 ? 22.0f : 46.0f );
                if ( m_views > 2 )
                    DrawRectangleLinesEx( { cell.x + 2, cell.y + 2, cell.width - 4, cell.height - 4 }, 3.0f, playerColor( who ) );
            }
        }
    }
    drawScreens( c );
}

void SkiCross::updateDrill( SportContextS &c, bool go, float dt )
{
    // After its last beat the start is judged; the heat runs on while the verdict is shown, then the gate is set up
    // again. The summary waits for a press (the demo presses by itself).
    if ( m_book.m_summary )
    {
        m_book.tick( dt );
        if ( ( go || ( c.m_launch.m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
        {
            m_book.restart();
            setupHeat( m_cup.humanHeat(), false );
        }
        return;
    }
    const int me = humanRacers()[0];
    if ( !m_drillJudged && me >= 0 && m_heat.raceTime() > SxBeat * ( SxLastBeat - SxGoBeat ) + 0.45f )
    {
        m_drillJudged = true;
        const DrillTryS t = judgeStartDrill( m_heat.racers()[me] );
        m_book.add( t );
        if ( t.m_perfect ) haptic( HapticE::CUE_PERFECT );
    }
    if ( m_book.tick( dt ) ) setupHeat( m_cup.humanHeat(), false );
}

void SkiCross::drillHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const std::string title = std::string( L( "Training: Start ", "Training: start " ) ) + "\xC3\x97" "10";
    ui.panel( { 20 * s, 18 * s, 430 * s, 74 * s }, glass );
    ui.text( sportLabel() + m_course.spec().m_name, 34 * s, 24 * s, 28 * s, ink );
    ui.text( title, 34 * s, 58 * s, 19 * s, accent );
    const int me = humanRacers()[0];
    if ( me >= 0 && !m_book.m_summary )
    {
        drawStartRhythm( c, m_heat.racers()[me], { 0.0f, 0.0f, w, h }, s );
        if ( m_heat.racers()[me].m_state != SxStateE::GATE )
            ui.text( number( m_heat.racers()[me].m_v * 3.6f, 0 ) + " km/h", w * 0.5f, h - 58 * s, 36 * s, ink, AlignE::CENTER );
        else
            ui.text( act + L( ": im Takt, das Gatter f\xC3\xA4llt auf den vierten Schlag", ": on the beat, the gate drops on the fourth" ),
                     w * 0.5f, h - 58 * s, 22 * s, ink, AlignE::CENTER );
    }
    drawDrillHud( ui, m_book, title, L( "Start im Takt", "Start on the beat" ), false,
                  std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 0 ) + " %",
                  L( "Alle sechs Schl\xC3\xA4ge auf den Punkt", "All six beats on the spot" ),
                  act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ), 120 * s );
}

void SkiCross::drawStartRhythm( SportContextS &c, const SxRacerS &me, Rectangle area, float s )
{
    Ui               &ui = c.m_ui;
    const float       x0 = area.x, y0 = area.y, w = area.width, h = area.height;
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 },
                      accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float       rt = m_heat.raceTime();
    if ( rt < SxBeat * ( SxLastBeat - SxGoBeat ) + 0.8f )
    {
        const float cx = x0 + w * 0.5f, cy = y0 + h - 140 * s, gap = 46 * s;
        const float now = ( m_heat.clock() - SxFirstBeat ) / SxBeat;
        ui.panel( { cx - 5.2f * gap, cy - 34 * s, 10.4f * gap, 80 * s }, glass );
        for ( int k = 0; k <= SxLastBeat; ++k )
        {
            const float px = cx + ( k - 4.0f ) * gap;
            const bool  goBeat = k == SxGoBeat;
            const float pulse = std::exp( -std::fabs( now - k ) * 5.0f );
            Color       col = k < SxGoBeat ? Color{ 150, 160, 180, 255 } : goBeat ? accent : ink;
            if ( k >= SxGoBeat && me.m_beatQ[k] >= 0.0f )
                col = me.m_beatQ[k] >= 1.0f   ? goodColor()
                      : me.m_beatQ[k] >= 0.6f ? Color{ 200, 230, 255, 255 }
                      : me.m_beatQ[k] > 0.0f  ? warnColor()
                                              : badColor();
            DrawCircleV( { px, cy }, ( goBeat ? 15.0f : 11.0f ) * s * ( 1.0f + 0.45f * pulse ), col );
        }
        // The cursor runs along the beats.
        const float cur = cx + ( clampf( now, -0.5f, SxLastBeat + 0.5f ) - 4.0f ) * gap;
        DrawRectangle( static_cast<int>( cur - 1.5f * s ), static_cast<int>( cy - 26 * s ), static_cast<int>( 3 * s ),
                       static_cast<int>( 52 * s ), { 255, 255, 255, 200 } );
        const char *label = now < SxGoBeat - 0.5f ? L( "Achtung \xE2\x80\xA6", "Attention \xE2\x80\xA6" )
                            : now < SxGoBeat + 0.5f
                                ? "GO!"
                                : beatName( std::clamp( static_cast<int>( std::round( now ) ), SxGoBeat, SxLastBeat ), m_snowboard );
        ui.text( std::string( label ) + "   " + act, cx, cy + 22 * s, 20 * s, dim, AlignE::CENTER );
    }
}

void SkiCross::drawHud( SportContextS &c, const ViewS &v, Rectangle area )
{
    if ( m_drill )
    {
        drillHud( c );
        return;
    }
    Ui               &ui = c.m_ui;
    const bool        quarter = area.width < GetScreenWidth() * 0.75f;
    const float       s = Ui::scale() * ( quarter ? 0.62f : area.height < GetScreenHeight() * 0.75f ? 0.72f : 1.0f );
    const float       x0 = area.x, y0 = area.y, w = area.width, h = area.height;
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 },
                      accent = { 255, 196, 40, 255 };
    const SxRacerS   &me = m_heat.racers()[v.m_racer];
    const int         who = m_spectate ? -1 : me.m_human;
    const std::string act = actionName( c.m_gamepad, c.m_settings );

    // Top left: the heat, the course; top right: the clock.
    const float topW = quarter ? 280 * s : 430 * s, orderW = quarter ? 250 * s : 330 * s;
    ui.panel( { x0 + 20 * s, y0 + 18 * s, topW, 74 * s }, glass );
    ui.text( SxCup::heatName( m_cup.round(), m_heatIndex ), x0 + 34 * s, y0 + 24 * s, 28 * s, ink );
    std::string sub = sportLabel() + m_course.spec().m_name;
    if ( m_players > 1 && who >= 0 && !quarter ) sub = Race::humanName( who, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, x0 + 34 * s, y0 + 58 * s, 19 * s, accent );
    const float t = std::max( 0.0f, me.m_finish >= 0.0f ? me.m_finish : m_heat.raceTime() );
    ui.panel( { x0 + w - 224 * s, y0 + 18 * s, 204 * s, 62 * s }, glass );
    ui.text( raceClock( t ), x0 + w - 122 * s, y0 + 22 * s, 44 * s, ink, AlignE::CENTER );

    // Left: the heat's order now, a line under the second (the first two go on).
    const std::vector<int> order = m_heat.order();
    const float            ly = y0 + 104 * s;
    ui.panel( { x0 + 20 * s, ly, orderW, ( 4 * 34 + 14 ) * s }, glass );
    for ( int k = 0; k < 4; ++k )
    {
        const SxRacerS &o = m_heat.racers()[order[k]];
        const float     ry = ly + ( 8 + k * 34 ) * s;
        DrawRectangle( static_cast<int>( x0 + 30 * s ), static_cast<int>( ry + 5 * s ), static_cast<int>( 10 * s ),
                       static_cast<int>( 22 * s ), Bibs[o.m_bib] );
        const bool  mine = order[k] == v.m_racer && who >= 0;
        const Color col = mine ? accent : o.m_state == SxStateE::CRASH ? badColor() : ink;
        ui.text( std::to_string( k + 1 ) + ".", x0 + 48 * s, ry, 24 * s, col );
        std::string name = m_cup.field()[o.m_entry].m_name;
        const size_t keep = quarter ? 11 : 18;
        if ( name.size() > keep ) name = name.substr( 0, keep - 1 ) + ".";
        ui.text( name, x0 + 78 * s, ry + 2 * s, 21 * s, col );
        if ( k > 0 )
        {
            // The gap to the leader in seconds, from the distance at this one's speed.
            const SxRacerS &lead = m_heat.racers()[order[0]];
            const float     gap = o.m_finish >= 0.0f && lead.m_finish >= 0.0f
                                      ? o.m_finish - lead.m_finish
                                      : ( lead.m_s - o.m_s ) / std::max( o.m_v, 5.0f );
            ui.text( "+" + number( std::max( gap, 0.0f ), 1 ), x0 + orderW + 10 * s, ry + 3 * s, 19 * s, dim, AlignE::RIGHT );
        }
        if ( k == 1 && m_cup.round() < 3 )
            DrawRectangle( static_cast<int>( x0 + 30 * s ), static_cast<int>( ry + 31 * s ),
                           static_cast<int>( orderW - 20 * s ), static_cast<int>( 2 * s ), goodColor() );
    }

    // Top middle: the course with the four on it, the lips marked.
    {
        // (A quarter of the screen: along its bottom edge, narrower.)
        const float bw = quarter ? 260 * s : 400 * s, bx = x0 + w * 0.5f - bw * 0.5f,
                    by = quarter ? y0 + h - 14 * s : y0 + 26 * s;
        DrawRectangleRounded( { bx, by, bw, 8 * s }, 1.0f, 6, { 255, 255, 255, 70 } );
        for ( const SxLipS &lip : m_course.lips() )
            DrawRectangle( static_cast<int>( bx + bw * lip.m_s / m_course.finish() ), static_cast<int>( by - 3 * s ),
                           static_cast<int>( 2 * s ), static_cast<int>( 14 * s ), { 90, 150, 255, 200 } );
        for ( int k = 3; k >= 0; --k )
        {
            const SxRacerS &o = m_heat.racers()[order[k]];
            const float     px = bx + bw * clampf( o.m_s / m_course.finish(), 0.0f, 1.0f );
            DrawCircleV( { px, by + 4 * s }, ( order[k] == v.m_racer ? 9.0f : 7.0f ) * s, Bibs[o.m_bib] );
            if ( order[k] == v.m_racer ) DrawCircleLinesV( { px, by + 4 * s }, 10.0f * s, ink );
        }
    }

    // Bottom: the speed; the slipstream.
    if ( me.m_state != SxStateE::GATE )
        ui.text( number( me.m_v * 3.6f, 0 ) + " km/h", x0 + w * 0.5f, y0 + h - 58 * s, 36 * s, ink, AlignE::CENTER );
    if ( me.m_draft > 0.25f && me.m_state == SxStateE::RACE )
        ui.text( L( "Windschatten", "Slipstream" ), x0 + w * 0.5f, y0 + h - 92 * s, 22 * s,
                 { 140, 210, 255, static_cast<unsigned char>( 120 + 135 * me.m_draft ) }, AlignE::CENTER );

    // The start's rhythm: three beats, GO, then the pull, two pole pushes, three skating steps, each graded.
    if ( who >= 0 ) drawStartRhythm( c, me, area, s );

    // One task at a time: a ring closes round the button's glyph (the start's beat, the rollers' first crest, the
    // pre-jump before a lip, the burst out of a slipstream, the lunge at the line); the word of the last tap rises
    // above it. What the helps do by themselves is named under it.
    if ( who >= 0 && !m_replay )
    {
        const SxHeat::CueInfoS cu = m_heat.cue( v.m_racer );
        const bool             helped = cu.m_kind == SxTapE::PUMP ? m_help[who].m_pump
                                        : cu.m_kind == SxTapE::JUMP  ? m_help[who].m_jump
                                        : cu.m_kind == SxTapE::PASS  ? m_help[who].m_pass
                                        : cu.m_kind == SxTapE::LUNGE ? m_help[who].m_lunge
                                                                     : false;
        const float cx = x0 + w * 0.5f, cy = y0 + h * 0.60f;
        if ( cu.m_kind != SxTapE::NONE && cu.m_until < cu.m_lead )
        {
            CueS cue;
            cue.m_centre = { cx, cy };
            cue.m_scale = s;
            cue.m_until = clampf( cu.m_until, -0.3f, cu.m_lead );
            cue.m_lead = cu.m_lead;
            const CueWindowS cw = cueWindow( m_difficulty );
            cue.m_perfect = cw.m_perfect;
            cue.m_late = cw.m_good;
            if ( !helped ) drawCue( cue );
            drawCueGlyph( ui, cue.m_centre, s, helped ? std::string( "~" ) : act, !helped && cu.m_until < 0.5f, 70.0f );
            const char *what = cu.m_kind == SxTapE::START  ? L( "Start", "Start" )
                               : cu.m_kind == SxTapE::PUMP ? L( "Wellen pumpen", "Pump the rollers" )
                               : cu.m_kind == SxTapE::JUMP ? L( "Vorspringen", "Pre-jump" )
                               : cu.m_kind == SxTapE::PASS ? L( "\xC3\x9C"
                                                                "berholen",
                                                                "Pass" )
                               : m_snowboard                ? L( "Brett \xC3\xBC" "ber die Linie", "Board over the line" )
                                                           : L( "Hechtsprung ins Ziel", "Lunge at the line" );
            ui.text( std::string( what ) + ( helped ? L( "  \xC2\xB7  automatisch", "  \xC2\xB7  automatic" ) : "" ), cx,
                     cy + 40 * s, 20 * s, dim, AlignE::CENTER );
        }
        if ( m_tapAge[who] < 1.2f && m_tapKind[who] != static_cast<int>( SxTapE::START ) )
            drawCueVerdict( ui, m_tapVerdict[who], m_tapAge[who], cx, cy - 70 * s, s );
    }

    // The player's word.
    if ( who >= 0 && m_feed[who].m_time >= 0.0f )
    {
        const float a = clampf( ( 2.2f - m_feed[who].m_time ) / 0.4f, 0.0f, 1.0f );
        Color       col = m_feed[who].m_color;
        col.a = static_cast<unsigned char>( 255 * a );
        ui.text( m_feed[who].m_text, x0 + w * 0.5f, y0 + h * 0.26f, 34 * s, col, AlignE::CENTER );
    }
    if ( m_spectate )
        ui.text( std::string( L( "Du schaust zu  \xC2\xB7  ", "Watching  \xC2\xB7  " ) ) +
                     backName( c.m_gamepad, c.m_settings ) +
                     L( ": \xC3\xBC"
                        "berspringen",
                        ": skip" ),
                 x0 + w * 0.5f, y0 + h - 30 * s, 20 * s, dim, AlignE::CENTER );
    else if ( me.m_state == SxStateE::FINISHED && !m_heat.over() )
        ui.text( act + L( ": Lauf zu Ende rechnen", ": finish the heat at once" ), x0 + w * 0.5f, y0 + h - 30 * s,
                 20 * s, dim, AlignE::CENTER );
}

void SkiCross::drawScreens( SportContextS &c )
{
    if ( m_drill ) return;
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 225 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 },
                      accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const int         round = std::min( m_cup.round(), SxCup::Rounds - 1 );

    if ( m_stage == StageE::INTRO )
    {
        // The four in the gates: bibs, names; how the start goes.
        const SxHeatS &x = m_cup.heat( m_cup.round(), m_heatIndex );
        const float    pw = 820 * s, ph = ( m_views > 2 ? 352 : 330 ) * s, px = w * 0.5f - pw * 0.5f, py = h - ph - 30 * s;
        const TvReveal reveal( "skicross:gates", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, glass );
        ui.text( SxCup::heatName( x.m_round, x.m_index ) + "  \xC2\xB7  " + m_course.spec().m_name, w * 0.5f,
                 py + 12 * s, 32 * s, ink, AlignE::CENTER );
        for ( int k = 0; k < 4; ++k )
        {
            const int       e = x.m_entries[k];
            const SxEntryS &en = m_cup.field()[e];
            const float     ry = py + ( 62 + k * 34 ) * s;
            DrawRectangle( static_cast<int>( px + 40 * s ), static_cast<int>( ry + 4 * s ), static_cast<int>( 16 * s ),
                           static_cast<int>( 24 * s ), Bibs[k] );
            ui.text( L( BibDe[k], BibEn[k] ), px + 66 * s, ry + 2 * s, 20 * s, dim );
            ui.text( entryName( e ), px + 160 * s, ry, 24 * s, en.m_human >= 0 ? accent : ink );
            ui.text( std::string( L( "Setzplatz ", "Seed " ) ) + std::to_string( en.m_seed ), px + pw - 40 * s,
                     ry + 2 * s, 20 * s, dim, AlignE::RIGHT );
        }
        const std::string how =
            m_spectate ? std::string( L( "Das Finale \xE2\x80\x93 du schaust zu", "The final \xE2\x80\x93 you watch" ) )
                       : act + L( ": in den Start  \xC2\xB7  das Gatter f\xC3\xA4llt auf den vierten Schlag",
                                  ": into the start  \xC2\xB7  the gate drops on the fourth beat" );
        ui.text( how, w * 0.5f, py + 206 * s, 22 * s, ink, AlignE::CENTER );
        if ( !m_spectate )
        {
            ui.text( m_snowboard ? L( "Start im Takt: Zug, dreimal Paddeln, zweimal Pumpen (Einsteiger: nur das Gatter)  \xC2\xB7  die ersten zwei kommen weiter",
                                  "Start on the beat: pull, three paddles, two pumps (Beginner: only the gate)  \xC2\xB7  the first two go on" )
                             : L( "Start im Takt: Zug, zweimal Stockschub, dreimal Skating (Einsteiger: nur das Gatter)  \xC2\xB7  die ersten zwei kommen weiter",
                                  "Start on the beat: pull, two pole pushes, three skating steps (Beginner: only the gate)  \xC2\xB7  the first two go on" ),
                     w * 0.5f, py + 238 * s, 18 * s, dim, AlignE::CENTER );
            std::string keys;
            if ( m_views > 1 && m_players > 2 )
            {
                // Three or four: who plays with what, each in his colour (two columns).
                const std::array<int, 4> hr = humanRacers();
                int                      shown = 0;
                for ( int p = 0; p < m_players; ++p )
                {
                    if ( hr[p] < 0 ) continue;
                    const float cx = w * 0.5f + ( shown % 2 == 0 ? -190.0f : 190.0f ) * s, cy = py + ( 266 + 26 * ( shown / 2 ) ) * s;
                    DrawRectangleRec( { cx - 170 * s, cy + 2 * s, 8 * s, 20 * s }, playerColor( p ) );
                    ui.text( Race::humanName( p, m_players ) + ": " + m_seats.label( p, m_players ), cx - 154 * s, cy, 18 * s, ink );
                    ++shown;
                }
            }
            else if ( m_views > 1 )
            {
                int pads = 0;
                for ( int i = 0; i < 4; ++i ) pads += IsGamepadAvailable( i ) ? 1 : 0;
                keys = pads >= 2 ? L( "Spieler 1: erstes Gamepad (oder Tastatur)  \xC2\xB7  Spieler 2: zweites Gamepad",
                                      "Player 1: first gamepad (or keyboard)  \xC2\xB7  Player 2: second gamepad" )
                       : pads == 1 ? L( "Spieler 1: Gamepad  \xC2\xB7  Spieler 2: Tastatur (Pfeile, Enter)",
                                        "Player 1: gamepad  \xC2\xB7  Player 2: keyboard (arrows, Enter)" )
                                   : L( "Spieler 1: belegte Tasten  \xC2\xB7  Spieler 2: Pfeile, Enter / Strg rechts",
                                        "Player 1: bound keys  \xC2\xB7  Player 2: arrows, Enter / right Ctrl" );
            }
            else
                keys = m_snowboard ? act + L( " im Ring: Wellen, Vorsprung, \xC3\x9C"
                                          "berholen, Brett ins Ziel  \xC2\xB7  Linie, Hocke und Bremse macht der Fahrer selbst",
                                          " in the ring: rollers, pre-jump, pass, board throw  \xC2\xB7  the rider keeps the line, crouches and brakes himself" )
                               : act + L( " im Ring: Wellen, Vorsprung, \xC3\x9C"
                                          "berholen, Hechtsprung  \xC2\xB7  Linie, Hocke und Bremse macht der Fahrer selbst",
                                          " in the ring: rollers, pre-jump, pass, lunge  \xC2\xB7  the skier keeps the line, tucks and brakes himself" );
            if ( !keys.empty() ) ui.text( keys, w * 0.5f, py + 266 * s, 17 * s, dim, AlignE::CENTER );
        }
        ui.text( back + L( ": Men\xC3\xBC", ": menu" ), w * 0.5f, py + ( m_views > 2 ? 322 : 296 ) * s, 17 * s, dim, AlignE::CENTER );
        return;
    }
    if ( m_stage == StageE::RESULT && !m_replay )
    {
        // The heat's order, the times, who goes on.
        const SxHeatS &x = m_cup.heat( m_cup.round(), m_heatIndex );
        const float    pw = 680 * s, ph = 330 * s, px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f;
        const TvReveal reveal( "skicross:heat", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, glass );
        ui.text( m_quick == 2 ? std::string( L( "Der Lauf des Abends", "The evening's heat" ) ) : SxCup::heatName( x.m_round, x.m_index ), w * 0.5f, py + 12 * s, 34 * s, ink,
                 AlignE::CENTER );
        for ( int k = 0; k < 4; ++k )
        {
            const int   e = x.m_order[k];
            const float ry = py + ( 66 + k * 40 ) * s;
            const bool  on = k < 2;
            const bool  human = m_cup.field()[e].m_human >= 0;
            int         bib = 0;
            for ( int b = 0; b < 4; ++b )
                if ( x.m_entries[b] == e ) bib = b;
            DrawRectangle( static_cast<int>( px + 30 * s ), static_cast<int>( ry + 4 * s ), static_cast<int>( 14 * s ),
                           static_cast<int>( 26 * s ), Bibs[bib] );
            ui.text( std::to_string( k + 1 ) + ".  " + entryName( e ), px + 56 * s, ry, 26 * s, human ? accent : ink );
            ui.text( x.m_times[k] > 0.0f ? raceClock( x.m_times[k] ) : L( "nicht im Ziel", "not through" ),
                     px + pw - 140 * s, ry + 2 * s, 22 * s, dim, AlignE::RIGHT );
            if ( x.m_round < 3 && m_quick != 2 )
                ui.text( on ? L( "weiter", "through" ) : L( "raus", "out" ), px + pw - 24 * s, ry + 2 * s, 22 * s,
                         on ? goodColor() : badColor(), AlignE::RIGHT );
        }
        if ( m_newBest )
            ui.text( m_bestBy + L( ": neue Bestzeit auf dieser Strecke!", ": a new best time on this course!" ),
                     w * 0.5f, py + 236 * s, 22 * s, accent, AlignE::CENTER );
        const std::string next = act + L( ": weiter", ": on" ) + "    " + cameraName( c.m_gamepad, c.m_settings ) +
                                 L( ": Zieleinlauf in Zeitlupe", ": the finish in slow motion" );
        ui.text( next, w * 0.5f, py + ph - 44 * s, 22 * s, ink, AlignE::CENTER );
        return;
    }
    if ( m_stage == StageE::ROUND )
    {
        // The round's heats: who is through.
        DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 8, 14, 28, 150 } );
        ui.text( SxCup::roundName( round ), w * 0.5f, 26 * s, 42 * s, ink, AlignE::CENTER );
        const int   n = SxCup::heats( round );
        const int   cols = std::min( n, 4 );
        const float bw = std::min( 300 * s, ( w - 80 * s ) / cols - 16 * s ),
                    gx = ( w - cols * ( bw + 16 * s ) ) * 0.5f + 8 * s;
        for ( int i = 0; i < n; ++i )
        {
            const SxHeatS &x = m_cup.heat( round, i );
            const float    bx = gx + ( i % cols ) * ( bw + 16 * s ), by = 100 * s + ( i / cols ) * 170 * s;
            ui.panel( { bx, by, bw, 150 * s }, glass );
            ui.text( SxCup::heatName( x.m_round, x.m_index ), bx + 12 * s, by + 6 * s, 20 * s, accent );
            for ( int k = 0; k < 4; ++k )
            {
                const int   e = x.m_done ? x.m_order[k] : x.m_entries[k];
                const bool  human = e >= 0 && m_cup.field()[e].m_human >= 0;
                const bool  on = x.m_done && ( k < 2 || x.m_round == 3 );
                std::string line = ( x.m_done ? std::to_string( k + 1 ) + ".  " : "" ) + entryName( e );
                if ( line.size() > 30 ) line = line.substr( 0, 29 ) + ".";
                ui.text( line, bx + 14 * s, by + ( 36 + k * 27 ) * s, 19 * s, human ? accent : on ? ink : dim );
                if ( x.m_done && k == 1 && x.m_round < 3 )
                    DrawRectangle( static_cast<int>( bx + 12 * s ), static_cast<int>( by + ( 36 + 2 * 27 - 3 ) * s ),
                                   static_cast<int>( bw - 24 * s ), static_cast<int>( 2 * s ), goodColor() );
            }
        }
        bool any = false;
        for ( int hm = 0; hm < m_players; ++hm ) any = any || m_cup.humanIn( hm );
        bool through = false;
        if ( round < 3 )
        {
            const SxHeatS &mine = m_cup.heat( round, m_heatIndex );
            for ( int k = 0; k < 2; ++k )
                if ( mine.m_done && mine.m_order[k] >= 0 && m_cup.field()[mine.m_order[k]].m_human >= 0 )
                    through = true;
        }
        std::string status;
        if ( round >= 3 )
            status = act + L( ": zum Ergebnis", ": to the result" );
        else if ( through )
            status = act + ": " + SxCup::roundName( round + 1 );
        else
            status = act + L( ": weiter \xE2\x80\x93 das Finale ansehen", ": on \xE2\x80\x93 watch the final" );
        (void)any;
        ui.text( status + "    " + back + L( ": Men\xC3\xBC", ": menu" ), w * 0.5f, h - 56 * s, 24 * s, ink,
                 AlignE::CENTER );
        return;
    }
    if ( m_stage == StageE::FINAL )
    {
        // The podium, the players' places, then the whole field in two columns (4 to 18, 19 to 32).
        DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 8, 14, 28, 170 } );
        ui.text( sportLabel() + m_course.spec().m_name, w * 0.5f, 20 * s, 40 * s, ink, AlignE::CENTER );
        if ( m_team )
        {
            // The team ranking: the points of each nation's skiers (100 for a win ... 1 for the 30th place).
            const std::vector<SxTeamS> teams = m_cup.teams();
            ui.text( std::string( L( "Mannschaftswertung \xC2\xB7 ", "Team ranking \xC2\xB7 " ) ) +
                         L( "Punkte der Fahrer einer Nation", "the points of a nation's skiers" ),
                     w * 0.5f, 74 * s, 24 * s, dim, AlignE::CENTER );
            const Color medal[3] = { { 245, 200, 40, 255 }, { 200, 205, 215, 255 }, { 205, 130, 70, 255 } };
            const float x0 = w * 0.5f - 330 * s, rowH = 36 * s, y0 = 118 * s;
            for ( size_t k = 0; k < teams.size() && k < 11; ++k )
            {
                const SxTeamS &t = teams[k];
                const float    y = y0 + static_cast<float>( k ) * rowH;
                if ( t.m_human ) DrawRectangle( static_cast<int>( x0 - 12 * s ), static_cast<int>( y - 3 * s ), static_cast<int>( 684 * s ), static_cast<int>( rowH - 2 * s ), { 255, 196, 40, 50 } );
                if ( k < 3 ) DrawRectangle( static_cast<int>( x0 - 12 * s ), static_cast<int>( y - 3 * s ), static_cast<int>( 6 * s ), static_cast<int>( rowH - 2 * s ), medal[k] );
                const Color col = t.m_human ? accent : ink;
                ui.text( std::to_string( k + 1 ) + ".", x0 + 20 * s, y, 24 * s, col, AlignE::RIGHT );
                ui.text( t.m_nation, x0 + 40 * s, y, 24 * s, col );
                // The skiers and their places.
                std::string who;
                for ( const SxEntryS &e : m_cup.field() )
                    if ( e.m_nation == t.m_nation )
                        who += ( who.empty() ? "" : ", " ) + std::to_string( e.m_place );
                ui.text( L( "Pl\xC3\xA4tze ", "places " ) + who, x0 + 150 * s, y + 4 * s, 18 * s, t.m_human ? accent : dim );
                ui.text( std::to_string( t.m_points ), x0 + 660 * s, y, 24 * s, col, AlignE::RIGHT );
            }
            std::string mine = L( "Dein Team: Platz ", "Your team: place " ) + std::to_string( teamPlace() );
            for ( int hm = 0; hm < m_players; ++hm )
                mine += "    " + Race::humanName( hm, m_players ) + ": " + L( "Platz ", "place " ) + std::to_string( m_cup.place( hm ) );
            ui.text( mine, w * 0.5f, y0 + 11 * rowH + 14 * s, 24 * s, accent, AlignE::CENTER );
            const std::string nextT = m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                                              : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back +
                                                    L( ": Men\xC3\xBC", ": menu" );
            ui.text( nextT, w * 0.5f, h - 50 * s, 24 * s, ink, AlignE::CENTER );
            return;
        }
        const std::vector<int> rank = m_cup.ranking();
        const Color            medal[3] = { { 245, 200, 40, 255 }, { 200, 205, 215, 255 }, { 205, 130, 70, 255 } };
        const float            podX[3] = { w * 0.5f, w * 0.5f - 290 * s, w * 0.5f + 290 * s },
                               podH[3] = { 110 * s, 82 * s, 62 * s };
        const float            base = 300 * s;   // the podium's foot
        for ( int k = 0; k < 3; ++k )
        {
            DrawRectangle( static_cast<int>( podX[k] - 130 * s ), static_cast<int>( base - podH[k] ),
                           static_cast<int>( 260 * s ), static_cast<int>( podH[k] ), medal[k] );
            ui.text( std::to_string( k + 1 ), podX[k], base - podH[k] + 6 * s, 40 * s, { 30, 30, 36, 255 },
                     AlignE::CENTER, false );
            ui.text( entryName( rank[k] ), podX[k], base - podH[k] - 34 * s, 24 * s,
                     m_cup.field()[rank[k]].m_human >= 0 ? accent : ink, AlignE::CENTER );
        }
        for ( int k = 3; k < SxCup::Field; ++k )
        {
            const int   col = k < 18 ? 0 : 1, row = k < 18 ? k - 3 : k - 18;
            const float tx = w * 0.5f + ( col == 0 ? -520 : 40 ) * s, ty = 362 * s + row * 22 * s;
            const bool  human = m_cup.field()[rank[k]].m_human >= 0;
            ui.text( std::to_string( k + 1 ) + ".  " + entryName( rank[k] ), tx, ty, 18 * s, human ? accent : dim );
        }
        std::string mine;
        for ( int hm = 0; hm < m_players; ++hm )
        {
            if ( !mine.empty() ) mine += "    ";
            mine +=
                Race::humanName( hm, m_players ) + ": " + L( "Platz ", "place " ) + std::to_string( m_cup.place( hm ) );
        }
        ui.text( mine, w * 0.5f, base + 14 * s, 26 * s, accent, AlignE::CENTER );
        const std::string next = m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                                         : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back +
                                               L( ": Men\xC3\xBC", ": menu" );
        ui.text( next, w * 0.5f, h - 50 * s, 24 * s, ink, AlignE::CENTER );
    }
}

std::string SkiCross::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    if ( m_stage == StageE::INTRO )
        return act +
               L( " startet den Lauf. Dann z\xC3\xA4hlt der Starter: drei Piepser, beim vierten f\xC3\xA4llt das Gatter \xE2\x80\x93 genau dann ",
                  " starts the heat. Then the starter counts: three beeps, on the fourth the gate drops \xE2\x80\x93 press " ) +
               act +
               L( " dr\xC3\xBC"
                  "cken und im Takt weiter.",
                  " right then and on in the rhythm." );
    if ( m_stage != StageE::RACE ) return "";
    const std::array<int, 4> hr = humanRacers();
    if ( hr[0] < 0 ) return "";
    const SxRacerS &me = m_heat.racers()[hr[0]];
    if ( me.m_state == SxStateE::GATE || m_heat.raceTime() < SxBeat * ( SxLastBeat - SxGoBeat ) + 0.3f )
        return std::string( L( "Im Takt dr\xC3\xBC"
                               "cken: ",
                               "Press on the beat: " ) ) +
               act +
               ( m_snowboard ? L( " \xE2\x80\x93 Zug aus dem Gatter, dreimal Paddeln mit den H\xC3\xA4nden, zweimal Pumpen \xC3\xBC"
                              "ber die ersten Wellen.",
                              " \xE2\x80\x93 the pull out of the gate, three paddles with the hands, two pumps over the first waves." )
                         : L( " \xE2\x80\x93 Zug aus dem Gatter, zweimal Stockschub, dreimal Skating.",
                              " \xE2\x80\x93 the pull out of the gate, two pole pushes, three skating steps." ) );
    if ( me.m_state != SxStateE::RACE ) return "";
    if ( const SxLipS *lip = m_course.nextLip( me.m_s );
         lip && ( lip->m_s - me.m_s ) / std::max( me.m_v, 2.0f ) < 1.6f )
        return std::string( L( "Kante: ", "Lip: " ) ) + act +
               L( " im Ring dr\xC3\xBC"
                  "cken \xE2\x80\x93 Vorspringen h\xC3\xA4lt dich tief, zu sp\xC3\xA4t fliegst du weit und landest hart.",
                  " in the ring \xE2\x80\x93 the pre-jump keeps you low, too late and you fly far and land hard." );
    if ( m_course.rollerStretch( me.m_s + me.m_v * 1.0f ) >= 0 )
        return std::string( L( "Wellen: ", "Rollers: " ) ) + act +
               ( m_snowboard ? L( " einmal im Ring \xE2\x80\x93 dann dr\xC3\xBC" "ckt der Fahrer das Brett in jedes Wellental.",
                              " once in the ring \xE2\x80\x93 then the rider presses the board into every trough." )
                         : L( " einmal im Ring \xE2\x80\x93 dann pumpt der Fahrer die ganze Folge.",
                              " once in the ring \xE2\x80\x93 then the skier pumps the whole stretch." ) );
    float dist = 0.0f;
    if ( m_course.nextTurn( me.m_s, 40.0f, dist ) != 0 )
        return m_snowboard ? L( "Steilkurve: der Fahrer legt das Brett auf die Kante, h\xC3\xA4lt die Linie und bremst selbst. Den Stick brauchst du nicht.",
                            "Berm: the rider puts the board on its edge, keeps the line and brakes himself. You do not need the stick." )
                       : L( "Steilkurve: der Fahrer h\xC3\xA4lt die Linie und bremst selbst. Den Stick brauchst du nicht.",
                            "Berm: the skier keeps the line and brakes himself. You do not need the stick." );
    return L( "Dicht hinter einem anderen: Windschatten, und alle paar Sekunden ein Ring zum \xC3\x9C"
              "berholen.",
              "Close behind another: the slipstream, and every few seconds a ring to pass." );
}

float SkiCross::guideTimeScale() const
{
    if ( m_stage != StageE::RACE ) return 1.0f;
    const std::array<int, 4> hr = humanRacers();
    if ( hr[0] < 0 ) return 1.0f;
    const SxRacerS &me = m_heat.racers()[hr[0]];
    // Slower at the start's beats and just before a lip.
    if ( m_heat.raceTime() < SxBeat * ( SxLastBeat - SxGoBeat ) + 0.3f ) return 0.7f;
    if ( const SxLipS *lip = m_course.nextLip( me.m_s );
         lip && me.m_state == SxStateE::RACE && ( lip->m_s - me.m_s ) / std::max( me.m_v, 2.0f ) < 0.9f )
        return 0.55f;
    return 1.0f;
}

namespace
{

/** @return how many places ski cross has */
int skiCrossInfoPlaces()
{
    return 2 * static_cast<int>( skiCrossCourses().size() );   // the courses, then the same in the team format
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string skiCrossInfoPlaceName( int place )
{
    const int courses = static_cast<int>( skiCrossCourses().size() );
    const int p = std::clamp( place, 0, skiCrossInfoPlaces() - 1 );
    return std::string( skiCrossCourses()[p % courses].m_name ) + ( p >= courses ? L( "  \xC2\xB7  Team", "  \xC2\xB7  Team" ) : "" );
}

/**
 * @param[in] place  one of them
 * @return its resort and nation for the place chooser's column
 */
std::string skiCrossInfoResort( int place )
{
    const int courses = static_cast<int>( skiCrossCourses().size() );
    const ResortS *r = alpineResort( skiCrossCourses()[std::clamp( place, 0, skiCrossInfoPlaces() - 1 ) % courses].m_resort );
    return r ? resortColumn( *r ) : std::string();
}

/**
 * @param[in] place  one of them
 * @return its course's own light (WeatherE), the team format's too
 */
int skiCrossInfoLight( int place )
{
    const int courses = static_cast<int>( skiCrossCourses().size() );
    return static_cast<int>( skiCrossCourses()[std::clamp( place, 0, skiCrossInfoPlaces() - 1 ) % courses].m_light );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> skiCrossInfoMake( SportContextS &c, int place )
{
    return std::make_unique<SkiCross>( c, place );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  a course
 * @return the menu's line on it
 */
std::string skiCrossInfoLine( const SettingsS &s, int place )
{
    const int            courses = static_cast<int>( skiCrossCourses().size() );
    const bool           team = place >= courses;
    const SxCourseSpecS &spec = skiCrossCourses()[std::clamp( place, 0, skiCrossInfoPlaces() - 1 ) % courses];
    std::string          line = team ? std::string( L( "Team: drei Fahrer je Nation, Punkte aus den L\xC3\xA4ufen  \xC2\xB7  ", "Team: three skiers a nation, points from the heats  \xC2\xB7  " ) ) + spec.note() : std::string( spec.note() );
    const RecordS        rec = s.best( "skicross", team ? spec.key() + " Team" : spec.key() );
    if ( rec.m_time > 0.0f )
        line += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best time " ) ) + raceClock( rec.m_time );
    if ( rec.m_points > 0.0f )
        line += std::string( L( "  \xC2\xB7  bester Platz ", "  \xC2\xB7  best place " ) ) +
                std::to_string( static_cast<int>( rec.m_points ) );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string skiCrossInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return act + L( " im Ring: Start, Wellen, Vorsprung, \xC3\x9C"
                    "berholen, Hechtsprung  \xC2\xB7  ",
                    " in the ring: start, rollers, pre-jump, pass, lunge  \xC2\xB7  " ) +
           ( gamepad ? std::string( L( "Stick/Trigger: Linie, Hocke, Bremse (nur wenn du willst)", "stick/triggers: line, tuck, brake (only if you like)" ) )
                     : std::string( L( "Pfeile: Linie, Hocke, Bremse (nur wenn du willst)", "arrows: line, tuck, brake (only if you like)" ) ) );
}

/** @return ski cross' "Erste Schritte": the start's beat, the rollers' ring, the pre-jump, the burst past, the lunge */
const TutorialS *skiCrossTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Skicross";
        tut.m_nameEn = "First steps: ski cross";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Willkommen am Start! Vier Fahrer in den Toren. {action}: los geht's.", "Welcome to the start! Four skiers in the gates. {action}: off we go.",
              "intro", "", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Der Starter z\xC3\xA4hlt drei T\xC3\xB6ne, beim vierten f\xC3\xA4llt das Gatter. Tippe {action}, wenn sich der Ring schlie\xC3\x9Ft.",
              "The starter counts three beeps, the gate drops on the fourth. Tap {action} as the ring closes.", "gate_cue", "go", TutInputE::NONE,
              0.5f, 0.0f );
        step( "Danach Stockschub und Skating: jeder Punkt unten ist ein Tipp im Takt. Auf Einsteiger l\xC3\xA4uft das von selbst.",
              "Then poles and skating: every dot below is a tap on the beat. On Beginner it runs by itself.", "go", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Wellen! Vor jeder Wellenfolge schlie\xC3\x9Ft sich ein Ring. Ein Tipp darin, und der Fahrer pumpt die ganze Folge.",
              "Rollers! A ring closes before every stretch of them. One tap in it and the skier pumps the whole stretch.", "rollers_cue", "pump_tap",
              TutInputE::NONE, 0.4f, 0.0f );
        step( "Vor jeder Kante schlie\xC3\x9Ft sich wieder ein Ring: Tipp = vorspringen, dann fliegst du flach und weit.",
              "Another ring before every lip: tap to pre-jump, and you fly low and far.", "lip_cue", "jump_tap", TutInputE::NONE, 0.4f, 0.0f );
        step( "Hinter einem Fahrer ziehst du im Windschatten. Kommt der Ring: Tipp = ausscheren und vorbei. Daneben getippt kostet Tempo.",
              "Behind a skier you ride his slipstream. When the ring comes, tap to pull out and pass. A wrong tap costs speed.", "pass_cue", "pass_tap",
              TutInputE::NONE, 0.5f, 0.0f );
        step( "Linie, Hocke und Bremsen macht der Fahrer von selbst. Wer will: {stick} w\xC3\xA4hlt die Spur, die Trigger geben Hocke und Bremse.",
              "The skier keeps the line, tucks and brakes by himself. If you like: {stick} picks the lane, the triggers tuck and brake.", "", "",
              TutInputE::NONE, 1.0f, 6.0f );
        step( "Kurz vor dem Ziel noch ein Ring: Tipp = Hechtsprung \xC3\xBC" "ber die Linie.", "One more ring before the line: tap to lunge across it.",
              "lunge_cue", "lunge_tap", TutInputE::NONE, 0.4f, 0.0f );
        step( "Die ersten zwei jedes Laufs kommen weiter: Achtelfinale, Viertelfinale, Halbfinale, Finale. Viel Erfolg!",
              "The first two of every heat go through: 1/8 final, quarter, semi, final. Good luck!", "finish", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

std::unique_ptr<Sport> makeCrossSport( SportContextS &c, int place, bool board )
{
    return std::make_unique<SkiCross>( c, place, board );
}

const SportInfoS &skiCrossInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SKICROSS;
        i.m_nameDe = "Skicross";
        i.m_nameEn = "Ski cross";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = skiCrossInfoPlaces;
        i.m_placeName = skiCrossInfoPlaceName;
        i.m_placeResort = skiCrossInfoResort;
        i.m_make = skiCrossInfoMake;
        i.m_info = skiCrossInfoLine;
        i.m_help = skiCrossInfoHelp;
        i.m_suite = "skicross";
        i.m_check = skiCrossCheck;
        i.m_tutorial = skiCrossTutorial;
        i.m_placeLight = skiCrossInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
