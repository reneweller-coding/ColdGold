/**
 * @file FigSkate.h
 * @brief Figure skating as a rhythm sport: the player picks the programme's elements (or takes the suggestion), skates
 *        them to the game's music with timing inputs only (the rings of Cue.h on the music's beat: the jumps' take-off
 *        and landing, the spins' entry, rhythm, changes and exit, the steps' taps with the accents, the spirals), waits
 *        in the kiss and cry for the nine judges' marks, and sees the field: the short programme and the free skating,
 *        their total decides (the short forms: the free skating alone, the party evening's "Kuer-Haeppchen"). Women's
 *        and men's events, computer skaters with plausible scores by the difficulty, one or two players taking turns.
 *        Twelve rinks and more: the ice halls of IceHall.h and natural ice in the resorts, with the judges' table, the
 *        kiss and cry, flowers and plush toys thrown onto the ice after a fine programme.
 * @author Rene Weller
 */
#pragma once

#include "FigSkateBody.h"
#include "FigSkateRules.h"
#include "IceHall.h"
#include "SnowFx.h"
#include "Snowfall.h"
#include "Sport.h"
#include "SportRegistry.h"
#include "Training.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief A rink of figure skating. */
struct FsRinkS
{
    const char *m_key;      ///< the records' key (only ever appended, never renamed)
    const char *m_nameDe;   ///< its name, German (UTF-8)
    const char *m_nameEn;   ///< ... English
    const char *m_resort;   ///< the resort it lies in (Resort.h)
    HallKindE   m_hall;     ///< the building (OPEN_AIR: natural ice on the resort's lake)
    int         m_weather;  ///< open air: its light (WeatherE)
    float       m_fill;     ///< how full the stands are
};

/** @return the rinks */
const std::vector<FsRinkS> &fsRinks();

/** @return figure skating: its entry for the menu, the game and the checks */
const SportInfoS &figSkateInfo();

/**
 * @brief The figure skating checks (FigSkateCheck.cpp).
 * @param[in,out] v  the verdict
 */
void figSkateCheck( VerdictS &v );

/** @brief The figure skating sport. */
class FigSkate : public Sport
{
public:
    /**
     * @brief Builds the rink and the competition.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the rink
     */
    FigSkate( SportContextS &c, int place );
    ~FigSkate() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override;
    bool        finished() const override { return m_finished; }
    int         humanPlace( int human ) const override;
    int         fieldSize() const override { return static_cast<int>( m_field.size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideHeight() const override { return 0.14f; }
    Camera3D   *camera() override { return &m_cam; }
    std::string bestLine( const SettingsS &s ) const override;
    int         activeHuman() const override { return m_phase == PhaseE::STANDINGS ? -1 : m_human; }

private:
    /** @brief Where the competition is. */
    enum class PhaseE
    {
        PICK,       ///< the programme is chosen
        INTRO,      ///< the skater glides to the start, the name is called
        SKATE,      ///< the programme
        BOW,        ///< the closing pose, the bow, the flowers
        KISS,       ///< the kiss and cry: the marks come in
        STANDINGS   ///< the segment's standings, or the final result
    };

    /** @brief A thing thrown onto the ice after a fine programme. */
    struct GiftS
    {
        Vector3 m_pos;      ///< where
        Vector3 m_vel;      ///< flying
        float   m_spin;     ///< its turn (rad)
        int     m_kind;     ///< 0 a bouquet, 1 a plush bear, 2 a single rose
        Color   m_color;    ///< its colour
        bool    m_down;     ///< lying on the ice
    };

    /** @brief A judge or the coach: a seated or standing body. */
    struct PersonS
    {
        std::unique_ptr<FsBody> m_body;   ///< the body
        FsLookS                 m_look;   ///< the clothes
        Matrix                  m_world = MatrixIdentity();   ///< where
        float                   m_phase = 0.0f;   ///< the clip's offset
    };

    // The rink (FigSkateRink.cpp).
    /**
     * @brief Builds the hall and the rink's own things.
     * @param[in] c  the context (the settings' graphics)
     */
    void buildRink( SportContextS &c );
    /**
     * @brief Draws the scene (shadow, mirror and frame).
     * @param[in,out] c       the context
     * @param[in]     shadow  the shadow or the mirror pass
     */
    void scene( SportContextS &c, bool shadow );
    /**
     * @brief The gifts thrown onto the ice.
     * @param[in] strength  how fine the programme was (0 .. 1)
     */
    void throwGifts( float strength );

    // The competition (FigSkate.cpp).
    /** @brief A new competition: the field, the segments. */
    void newEvent();
    /** @brief A segment begins: the start order, the computer skaters' marks. */
    void startSegment();
    /** @brief On to the next skater: the computer's are shown as skated, a player's turn opens the pick. */
    void advance();
    /** @brief The player's turn: the programme is picked. */
    void toPick();
    /** @brief The programme starts. */
    void startProgram();
    /** @brief The programme is over: the judges. */
    void judgeNow( SportContextS &c );
    /** @return the segment on now */
    FsSegmentE segment() const { return m_segments[static_cast<size_t>( std::clamp( m_seg, 0, static_cast<int>( m_segments.size() ) - 1 ) )]; }
    /**
     * @param[in] seg  a segment (-1: the total of all segments so far)
     * @return the field's order in it (best first; those without a mark at the end)
     */
    std::vector<int> standings( int seg ) const;
    /**
     * @param[in] i  a skater
     * @return his total so far
     */
    float totalOf( int i ) const;

    // The skating (FigSkate.cpp).
    /**
     * @brief The skater moves on: speed, place, facing, the moment for the posture.
     * @param[in] c   the context
     * @param[in] dt  seconds
     */
    void moveSkater( SportContextS &c, float dt );
    /** @return the moment of the programme for the body */
    FsMomentS moment() const;
    /**
     * @param[in] e    a jump element on now
     * @param[in] sub  its jump
     * @return how the jump came down as far as its landing's ring tells already
     */
    FsLandE landFor( int e, int sub ) const;
    /**
     * @brief The path the programme follows on the ice.
     * @param[in]  s      metres along it
     * @param[out] tan    its direction there
     * @param[out] curve  its curvature (1/m, + to the left)
     * @return the point
     */
    Vector3 pathAt( float s, Vector3 &tan, float &curve ) const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /** @brief Poses the people. */
    void poseAll( SportContextS &c );

    // The HUD (FigSkateHud.cpp).
    /** @brief Everything over the picture. */
    void drawHud( SportContextS &c );
    /** @brief The programme's choice. */
    void drawPick( SportContextS &c );
    /** @brief The rings of the programme. */
    void drawRings( SportContextS &c );
    /** @brief The next take-off's or spin's ring on the ice (in the 3D pass). */
    void drawIceRing();
    /** @brief The kiss and cry's marks. */
    void drawKiss( SportContextS &c );
    /** @brief The standings. */
    void drawStandings( SportContextS &c );
    /**
     * @brief The hall's video cube: the skater's marks as they come in, the leader in the standings.
     * @param[in] c  the context (the font)
     */
    void updateCube( SportContextS &c );
    /**
     * @brief The pick's input.
     * @param[in] c   the context
     * @param[in] in  the controls
     */
    void pickInput( SportContextS &c, const InputS &in );

    // The place.
    int                      m_place = 0;          ///< the rink
    FsRinkS                  m_rink{};             ///< ... its row
    std::unique_ptr<IceHall> m_hall;               ///< the hall or the lake round the rink
    LightS                   m_light;              ///< the light
    Vector4                  m_zone{ -40.0f, 40.0f, 30.0f, 20.0f };   ///< the lamps' zone
    Mesh                     m_props = {};         ///< the judges' stand, the kiss and cry, the gate (BUILT)
    Mesh                     m_signs = {};         ///< their boards (SIGN)
    Mesh                     m_glow = {};          ///< lamps (GLOW)
    Mesh                     m_bouquet = {};       ///< a bouquet
    Mesh                     m_bear = {};          ///< a plush bear
    Mesh                     m_rose = {};          ///< a rose
    Snowfall                 m_snowfall;           ///< open air: the flakes
    SnowFx                   m_fx;                 ///< the blades' tracings, the shavings, the spray of a stop
    int                      m_gfx = 2;            ///< graphics level
    std::vector<PersonS>     m_judges;             ///< the panel at its table
    PersonS                  m_coach;              ///< the coach in the kiss and cry
    Vector3                  m_kissAt{};           ///< the kiss and cry's bench (its middle)
    Vector3                  m_kissFace{ -0.7f, 0.0f, 0.7f };   ///< ... the way it faces (towards the ice)
    Vector3                  m_gateAt{};           ///< the gate onto the ice
    std::vector<GiftS>       m_gifts;              ///< flowers and plush toys on the ice

    // The competition.
    std::vector<FsSkaterS>  m_field;               ///< everybody
    std::vector<FsSegmentE> m_segments;            ///< the segments skated
    int                     m_seg = 0;             ///< the segment on now
    std::vector<int>        m_order;               ///< its start order
    int                     m_turn = 0;            ///< the next in it
    int                     m_human = 0;           ///< the player skating now
    int                     m_players = 1;         ///< one or two
    int                     m_difficulty = 1;      ///< 0 .. 2
    bool                    m_female = false;      ///< women's or men's
    bool                    m_demo = false;        ///< the computer skates
    bool                    m_eventMode = false;   ///< one competition of a series
    int                     m_quick = 0;           ///< the short form (Sport.h)
    bool                    m_eventOver = false;   ///< ... over
    bool                    m_done = false;        ///< back to the menu
    bool                    m_finished = false;    ///< the last segment is over
    bool                    m_closeup = false;     ///< the camera orbits close (--closeup)
    bool                    m_tutorial = false;    ///< "Erste Schritte" runs
    bool                    m_drill = false;       ///< the training drill: a jump and a spin in turn, ten times
    DrillBookS              m_book;                ///< ... its tries
    bool                    m_drillJudged = false; ///< ... this try's element is judged
    Rng                     m_rng{ 4711 };         ///< the day's luck
    unsigned                m_seed = 1u;           ///< ... its seed

    // The player's programme.
    PhaseE                  m_phase = PhaseE::PICK;   ///< where it is
    float                   m_phaseTime = 0.0f;    ///< seconds in it
    std::vector<FsElementS> m_plan[2][3];          ///< each player's programme per segment
    int                     m_music[2][3] = {};    ///< ... its music
    int                     m_row = 0;             ///< the pick's row
    FsPerformer             m_perf;                ///< the programme being skated
    FsPilot                 m_pilot;               ///< the demo's hands
    FsScoreS                m_score;               ///< the marks of the last programme
    std::vector<FsResultS>  m_results;             ///< ... per element
    bool                    m_judged = false;      ///< the marks are in
    bool                    m_newBest = false;     ///< ... a best
    float                   m_musicT = -1.0f;      ///< the music's clock seen last (s; -1 none yet)
    bool                    m_musicOn = false;     ///< the programme's music was asked for
    bool                    m_heldBefore = false;  ///< the action held last frame
    float                   m_sideBefore = 0.0f;   ///< the stick's or the keys' side last frame
    float                   m_trigBefore[2] = {};  ///< the triggers last frame
    int                     m_lastSeen = -1;       ///< the last ring whose verdict was shown
    CueVerdictE             m_verdict = CueVerdictE::NONE;   ///< its word
    float                   m_verdictAge = 9.0f;   ///< seconds since
    std::string             m_word;                ///< the last element's line ("3Lz+3T  +1.84")
    Color                   m_wordColor = WHITE;   ///< ... its colour
    float                   m_wordAge = 9.0f;      ///< ... seconds since
    int                     m_shownResults = 0;    ///< elements whose line was shown
    float                   m_cheer = 0.0f;        ///< the crowd's mood

    // The skater on the ice.
    FsBody      m_body;                    ///< the body
    FsLookS     m_look;                    ///< ... the costume
    float       m_s = 0.0f;                ///< metres along the path
    float       m_v = 0.0f;                ///< speed (m/s)
    Vector3     m_pos{};                   ///< on the ice (world)
    float       m_y = 0.0f;                ///< above the ice (a jump)
    Vector3     m_tan{ 1.0f, 0.0f, 0.0f }; ///< the way of travel
    float       m_curve = 0.0f;            ///< the path's curvature
    float       m_heading = 0.0f;          ///< the way of travel as a yaw, unwrapped (rad)
    float       m_yaw = 0.0f;              ///< the body's facing (rad, unwrapped)
    float       m_faceOff = 0.0f;          ///< the facing against the travel (0 forward, pi backward, more for turns)
    float       m_turnRate = 9.0f;         ///< how fast the facing follows (rad/s)
    float       m_roll = 0.0f;             ///< the lean into the curve (rad)
    float       m_stroke = 0.0f;           ///< the stroking's phase
    float       m_load = 0.0f;             ///< the take-off knee loaded
    float       m_spinYaw = 0.0f;          ///< the spin's turn
    Vector3     m_spinAt{};                ///< the spin's centre
    bool        m_spinWas = false;         ///< spinning last frame
    float       m_stageAt = -9.0f;         ///< the spin's position changed (s of the programme)
    int         m_stageWas = 0;            ///< ... from
    float       m_faceTarget = 0.0f;       ///< where the facing's offset goes
    FsMomentS   m_moment;                  ///< what the body does this frame
    float       m_accum = 0.0f;            ///< the performer's time not stepped yet
    bool        m_altBefore = false;       ///< the second button held last frame
    float       m_airYaw = 0.0f;           ///< the facing at the take-off
    float       m_airTurns = 0.0f;         ///< ... the turns the jump gets
    float       m_airSpan = 0.5f;          ///< ... its flight (s)
    float       m_airFrom = 0.0f;          ///< ... its take-off (s of the programme)
    bool        m_spiralWas = false;       ///< a spiral held last frame
    float       m_spiralAt = 0.0f;         ///< ... since
    int         m_airSub = -1;             ///< the jump in the air (-1 none)
    float       m_fallAt = -9.0f;          ///< a fall's time (s of the programme)
    int         m_landSeen = -1;           ///< the last landing whose verdict the body has shown (element * 2 + jump)
    float       m_rejoin = 0.0f;           ///< a spin's centre blending back onto the path (1 .. 0)
    Vector3     m_rejoinFrom{};            ///< ... from where
    int         m_stepSeen = -1;           ///< the last step turned
    float       m_stepAt = -9.0f;          ///< ... its time
    float       m_clock = 0.0f;            ///< seconds since the start
    float       m_progT = -1.0f;           ///< the programme's clock this frame (-1 not running)
    bool        m_cut = true;              ///< the next pose and camera cut
    bool        m_chipsDone[2] = {};       ///< a stop's shavings thrown

    // The camera.
    Camera3D m_cam = {};          ///< the camera
    int      m_view = 0;          ///< 0 television, 1 close, 2 high
    Vector3  m_camPos{};          ///< smoothed
    Vector3  m_camTarget{};       ///< smoothed
    float    m_fov = 30.0f;       ///< smoothed
};

}   // namespace coldgold
