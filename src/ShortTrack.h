/**
 * @file ShortTrack.h
 * @brief Short track on the 111.12 m oval of an outdoor rink at night: heats of four to six skaters, the rounds
 *        (heats, quarter-finals, semi-finals, final A and B; the 1500 m without quarter-finals), the first of each
 *        heat going on. In the pack: the slipstream, overtaking (on the outside, or diving inside at a curve),
 *        blocking, the left hand on the ice in the curves, falls into the padding, penalties for impeding (and the one
 *        brought down advanced by the referee), the lunge at the line.
 * @author Rene Weller
 */
#pragma once

#include "MultiPlayer.h"
#include "SkateCore.h"
#include "SkatePack.h"
#include "SkateVenue.h"
#include "Snowfall.h"
#include "SnowFx.h"
#include "SpeedFeel.h"
#include "Sport.h"
#include "SportRegistry.h"

#include <string>
#include <vector>

namespace coldgold
{

constexpr int ShortPlaces = 3;   ///< the distances: 500 m, 1000 m, 1500 m

/** @brief One of the short track field. */
struct ShortEntryS
{
    std::string m_name;          ///< shown name
    std::string m_nation;        ///< three letters ("" for the players)
    int         m_human = -1;    ///< the player (0 .. 3), -1 the computer
    float       m_level = 1.0f;  ///< computer: its strength
    float       m_best = 0.0f;   ///< its best time in a round (s; 0 none)
};

/** @brief A heat: who skates, how they came over the line. */
struct ShortHeatS
{
    std::vector<int>   m_who;        ///< the skaters (entries), by start position (the first inside)
    std::vector<int>   m_order;      ///< over the line: best first, the penalised and fallen out last
    std::vector<float> m_time;       ///< their times, as m_order (s; below 0: penalised)
    std::vector<int>   m_advanced;   ///< brought down by another and advanced by the referee (entries)
    bool               m_done = false;   ///< raced
};

/** @brief A round. */
struct ShortRoundS
{
    int                     m_kind = 0;     ///< 0 heats, 1 quarter-finals, 2 semi-finals, 3 finals (A, then B)
    int                     m_advance = 2;  ///< the first so many of each heat go on (semi-finals: to final A)
    std::vector<ShortHeatS> m_heats;        ///< its heats
};

/** @brief The rounds of a distance, from the heats to the finals; everybody ranked at the end. */
class ShortBracket
{
public:
    /**
     * @brief A new competition.
     * @param[in] place    the distance (0 500 m, 1 1000 m, 2 1500 m)
     * @param[in] entrants how many skate
     * @param[in] humans   the players' entries (they share a heat while they are in)
     */
    void start( int place, int entrants, const std::vector<int> &humans );

    /** @return the rounds so far */
    const std::vector<ShortRoundS> &rounds() const { return m_rounds; }
    /** @return the round on now */
    int round() const { return m_round; }
    /** @return all rounds are raced */
    bool over() const { return m_over; }

    /**
     * @brief A heat's result.
     * @param[in] heat      which heat of the round on now
     * @param[in] order     over the line, best first (entries; the penalised last)
     * @param[in] times     their times (below 0: penalised or out)
     * @param[in] advanced  brought down and advanced by the referee
     */
    void result( int heat, const std::vector<int> &order, const std::vector<float> &times, const std::vector<int> &advanced );

    /** @return the round on now is raced: the next is drawn (or the competition is over) */
    bool next();

    /**
     * @param[in] entry  a skater
     * @return its heat in the round on now (-1: not in it)
     */
    int heatOf( int entry ) const;

    /** @return everybody, the winner first (once over; before it the best guess) */
    std::vector<int> ranking() const;

    /**
     * @param[in] kind  a round's kind
     * @param[in] heat  its heat (finals: 0 A, 1 B)
     * @return its name ("Vorlauf 3", "Finale A")
     */
    static std::string heatName( int kind, int heat );

private:
    int                       m_place = 0;     ///< the distance
    int                       m_entrants = 32; ///< how many
    std::vector<int>          m_humans;        ///< the players' entries
    std::vector<ShortRoundS>  m_rounds;        ///< the rounds so far
    int                       m_round = 0;     ///< the one on now
    bool                      m_over = false;  ///< all raced

    /**
     * @brief Draws a round's heats: the qualified spread over them by how they did (snake order), the players
     *        together.
     * @param[in] kind     the round's kind
     * @param[in] who      the qualified, the best first
     * @param[in] heats    how many heats
     * @param[in] advance  how many of each go on
     */
    void draw( int kind, const std::vector<int> &who, int heats, int advance );
};

/** @brief The short track check's numbers. */
struct ShortCheckS
{
    float m_winner = 0.0f;    ///< the final A's winning time (s)
    float m_laps = 0.0f;      ///< laps of the distance
    int   m_entrants = 0;     ///< skaters
    int   m_ranked = 0;       ///< ranked at the end
    bool  m_unique = false;   ///< every place given once
    int   m_rounds = 0;       ///< rounds raced
    int   m_heats = 0;        ///< heats raced
    int   m_passes = 0;       ///< overtakes over all heats
    int   m_falls = 0;        ///< falls over all heats
    int   m_penalties = 0;    ///< penalties over all heats
};

/** @brief A simulated player's heat (the checks). */
struct ShortHumanS
{
    bool  m_finished = false;   ///< over the line
    bool  m_penalised = false;  ///< disqualified for impeding
    bool  m_fell = false;       ///< went down
    int   m_rank = 0;           ///< his place in the heat (a penalised one is last)
    int   m_size = 0;           ///< skaters in the heat
    float m_time = 0.0f;        ///< his time (s)
    float m_winner = 0.0f;      ///< the heat's best time (s)
};

/**
 * @brief The photo finish of a short track heat (PhotoFinish.h): the pack's last seconds kept as copies, the closest
 *        finish that counts picked out once its replay's window is on the tape, the pack and the line's camera of a
 *        moment of it for the slow replay. It needs no window (the checks race it with a PackRace alone).
 */
class ShortTape
{
public:
    /** @brief A new heat: nothing kept, the live camera. */
    void clear();

    /**
     * @brief Keeps this moment of the pack (one every 1/90 s at most; the last three seconds).
     * @param[in] skaters  the pack now
     * @param[in] clock    the race clock (s)
     */
    void record( const std::vector<SkaterS> &skaters, float clock );

    /**
     * @brief Looks at the finishes so far. Two over the line within PhotoFinishMargin make a close finish where the
     *        place counts (the win, the last place that goes on, a medal in the final A) or a player is one of them;
     *        once the replay's window is on the tape its moments are set aside. Of several the one that counts most
     *        is kept (a place that counts before a player's, the closer of two alike).
     * @param[in] skaters  the pack now
     * @param[in] clock    the race clock (s)
     * @param[in] penalty  per skater: penalised (out of the result)
     * @param[in] human    per skater: a player's
     * @param[in] advance  how many of the heat go on (0: a final)
     * @param[in] finalA   the final A: the medals count
     * @param[in] force    --photo-finish: any two make one (the closest of the heat is kept)
     */
    void watch( const std::vector<SkaterS> &skaters, float clock, const std::vector<bool> &penalty, const std::vector<bool> &human,
                int advance, bool finalA, bool force );

    /** @return a close finish is set aside */
    bool has() const { return m_has; }

    /** @return what it says (PhotoFinish.h) */
    const CloseFinishS &close() const { return m_close; }

    /**
     * @param[in] o        the oval
     * @param[in] tFinish  the finish line
     * @return the middle of the line where the two crossed, a hand's width past its paint (the line-scan's column
     *         shows the clean ice there, not the red line along its length)
     */
    Vector3 linePoint( const OvalS &o, float tFinish ) const;

    /**
     * @brief The replay at a moment: the pack then, the camera at the line from the infield, low, looking along it.
     *        Below 0 the replay is over and the camera is the live one again, exactly as it was.
     * @param[in]     t        seconds into the replay's span (below 0: the end)
     * @param[in]     o        the oval
     * @param[in]     tFinish  the finish line
     * @param[in,out] cam      the sport's camera
     * @return the replay runs
     */
    bool replay( float t, const OvalS &o, float tFinish, Camera3D &cam );

    /** @return the replay runs */
    bool replaying() const { return m_replayT >= 0.0f; }

    /** @return the pack as the replay shows it */
    const std::vector<SkaterS> &shown() const { return m_shown; }

    /**
     * @brief The pack at a moment of the replay.
     * @param[in]  t    seconds into the replay's span
     * @param[out] out  the skaters then
     * @return such a moment is on the tape
     */
    bool at( float t, std::vector<SkaterS> &out ) const;

    /** @return the moments on the tape now */
    int frames() const { return static_cast<int>( m_count ); }

private:
    /** @brief The pack at one moment. */
    struct FrameS
    {
        float                m_t = 0.0f;   ///< the race clock (s)
        std::vector<SkaterS> m_sk;         ///< the skaters then
    };
    std::vector<FrameS>  m_ring;             ///< the last seconds, round and round
    size_t               m_head = 0;         ///< where the next moment goes
    size_t               m_count = 0;        ///< moments in it
    std::vector<FrameS>  m_kept;             ///< the close finish's moments
    float                m_from = 0.0f;      ///< the race clock at the replay's start
    float                m_lineD = 2.0f;     ///< where across the track the two crossed (m out from the inner edge)
    int                  m_seen = 0;         ///< finishers whose pair with the next has been looked at
    int                  m_weight = -1;      ///< how much the kept one counts
    bool                 m_has = false;      ///< a close finish is kept
    CloseFinishS         m_close;            ///< ... what it says
    float                m_replayT = -1.0f;  ///< seconds into the replay (below 0: live)
    Camera3D             m_live = {};        ///< the live camera, kept while the replay runs
    std::vector<SkaterS> m_shown;            ///< the pack as the replay shows it

    /**
     * @param[in] i  0 the oldest moment on the ring
     * @return that moment
     */
    const FrameS &ring( size_t i ) const { return m_ring[( m_head + m_ring.size() - m_count + i ) % m_ring.size()]; }
};

/** @brief Short track. */
class ShortTrack : public Sport
{
public:
    /**
     * @param[in] place   a distance
     * @param[in] female  the women's
     * @return its records' name
     */
    static std::string recordKey( int place, bool female );

    /**
     * @param[in] place  a distance
     * @return its metres
     */
    static float distanceOf( int place );

    /**
     * @brief A whole competition of the computer's skaters, without a window.
     * @param[in] place   the distance
     * @param[in] female  the women's
     * @return the numbers
     */
    static ShortCheckS simulate( int place, bool female );

    /**
     * @brief A heat of a simulated player without a window: he taps in turn on the beat give or take an error, now and then
     *        misses a beat, puts the hand on the ice in the curves a little early or late (or never, when told), never
     *        touches the stick, and lunges at the line when it is shown. He races four computer skaters of the field's
     *        strength.
     * @param[in] place       the distance
     * @param[in] female      the women's
     * @param[in] difficulty  0 easy .. 2 hard
     * @param[in] error       how far off the beat his taps and holds come (s, either way)
     * @param[in] miss        the chance that he misses a beat
     * @param[in] noHand      he never holds the action (no hand on the ice)
     * @param[in] seed        randomness
     * @return his heat
     */
    static ShortHumanS simulateHuman( int place, bool female, int difficulty, float error, float miss, bool noHand, unsigned seed );

    /**
     * @brief The checks: every distance's times, laps, rounds, everybody ranked.
     * @param[in,out] v  the verdict
     */
    static void check( VerdictS &v );

    /**
     * @brief Builds the rink and the field.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the distance
     */
    ShortTrack( SportContextS &c, int place );
    ~ShortTrack() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override;
    bool        finished() const override { return m_phase == PhaseE::OVER || ( m_quick == 2 && m_eventOver ); }
    int         humanPlace( int human ) const override;
    int         fieldSize() const override { return m_quick == 2 ? quickHeatSize() : static_cast<int>( m_field.size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideHeight() const override { return 0.16f; }
    Camera3D   *camera() override { return &m_cam; }
    bool        takeCloseFinish( CloseFinishS &out ) override;
    void        replayAt( SportContextS &c, float t ) override;
    Vector3     finishLinePoint() const override { return m_tape.linePoint( m_oval, m_tFinish ); }

private:
    /** @brief Where the competition is. */
    enum class PhaseE
    {
        LINEUP,   ///< the players' heat is shown
        READY,    ///< on the line, "Ready"
        RACE,     ///< after the gun
        HEAT,     ///< the heat's result
        OVER      ///< the competition's result
    };

    int          m_place = 0;          ///< the distance
    int          m_site = 0;           ///< the venue (shortSites())
    bool         m_female = false;     ///< the women's field
    float        m_distance = 500.0f;  ///< metres
    OvalS        m_oval;               ///< the short track
    float        m_tFinish = 27.85f;   ///< the finish line
    SkateVenue   m_venue;              ///< the rink
    SkateMeshesS m_meshes;             ///< skates, glasses
    LightS       m_light;              ///< the light
    Snowfall     m_snowfall;           ///< flakes
    SnowFx      m_iceFx;              ///< the blades' scratches and shavings (SnowFx.h)
    bool        m_iceStop[4] = {};    ///< each skater's stop has thrown its shavings

    std::vector<ShortEntryS> m_field;  ///< everybody
    ShortBracket m_bracket;            ///< the rounds
    int          m_heat = -1;          ///< the players' heat in the round on now (-1: none left in)
    PackRace     m_pack;               ///< the heat on the ice
    std::vector<int> m_packEntry;      ///< ... the skaters' entries
    std::vector<bool> m_penalty;       ///< ... penalised
    std::vector<bool> m_downBy;        ///< ... brought down by another while in a place that goes on

    PhaseE       m_phase = PhaseE::LINEUP;   ///< where it is
    float        m_phaseTime = 0.0f;   ///< seconds in it
    float        m_clock = 0.0f;       ///< seconds since built
    float        m_gunAt = 1.3f;       ///< seconds after "Ready" the gun goes
    int          m_falseStarts = 0;    ///< in this heat
    std::string  m_message;            ///< a word on the screen
    float        m_messageTime = -1.0f;   ///< seconds shown
    int          m_messageFor = -1;    ///< for which player
    float        m_cheer = 0.0f;       ///< the crowd's mood
    bool         m_newBest[4] = {};    ///< the players' best times
    float        m_beatFelt[4] = {};   ///< the pad ticked for the window open now
    bool             m_wasLast[4] = {};   ///< each player has been last in the pack in this heat (the comeback)
    bool         m_heatOut[4] = {};    ///< the players are out of the competition

    int          m_players = 1;        ///< one to four
    int          m_difficulty = 1;     ///< 0 easy .. 2 hard
    bool         m_demo = false;       ///< the computer skates the players' skaters too
    bool         m_assistPass = false; ///< the overtake and the hand on the ice happen by themselves (assist( c, AssistE::SECOND ))
    bool         m_evPass = false;     ///< a player swung out round another this frame (the tutorial)
    int          m_tutPushes = 0;      ///< the tutorial: the first player's pushes seen so far
    int          m_tutOnBeat = 0;      ///< ... of them on the beat
    bool         m_event = false;      ///< a competition of the winter games
    int          m_quick = 0;          ///< the short form (Sport.h): 2 in a party evening, the players' heat alone
    bool         m_eventOver = false;  ///< ... over
    bool         m_done = false;       ///< back to the menu
    bool         m_closeup = false;    ///< --closeup
    float        m_closeAngle = 0.0f;  ///< --angle: the close-up from one side only (degrees; 0 orbiting)
    int          m_design = 0;         ///< player one's look
    SkateControls m_controls;          ///< the players' controls
    SkateInputS  m_in[4];              ///< this frame's
    SeatsS       m_seats;              ///< what each player plays with (the grid's chips)
    Rng          m_rng{ 17 };          ///< randomness

    Camera3D     m_cam = {};           ///< the camera
    Vector3      m_followed{};         ///< the skater it follows: his feet
    ChaseCam     m_chase;              ///< the chase view's smoothing, sway and shake (SpeedFeel.h)
    Vector3      m_camPos{};           ///< smoothed position
    Vector3      m_camTarget{};        ///< smoothed target
    float        m_fov = 50.0f;        ///< smoothed field of view
    int          m_view = 0;           ///< 0 behind, 1 high over the rink, 2 the television's from the stands

    /** @brief A chase camera of the 2x2 grid (three or four players): one picture each, smoothed. */
    struct QuarterCamS
    {
        Vector3  m_pos{};         ///< smoothed position
        Vector3  m_target{};      ///< smoothed target
        float    m_fov = 58.0f;   ///< smoothed field of view
        Camera3D m_cam{};         ///< the camera
    };
    int              m_gridHumans = 0;    ///< the players in this heat
    QuarterCamS      m_quarter[4];        ///< the players' pictures
    RenderTexture2D  m_quarterTex = {};   ///< one quarter of the screen, drawn without shadows and reflections

    // The photo finish (PhotoFinish.h): the heat's last seconds on the tape; when the heat is over and two crossed
    // within a tenth for a place that counts (or a player was one of them), the game shows the replay and the Zielfoto.
    ShortTape        m_tape;              ///< the tape
    bool             m_closeOffered = false;   ///< this heat's close finish has been looked for
    bool             m_closeReady = false;     ///< ... and waits to be taken
    bool             m_lungeNoted[4] = {};     ///< the players' blades thrown at the line in this heat, noted for the recap

    /** @brief A new competition: the field, the first round. */
    void newCompetition();
    /** @brief The computer's heats of the round on now are raced (without being seen). */
    void raceOthers();
    /** @brief The players' heat on the start line. */
    void lineUp();
    /**
     * @brief The heat's result into the bracket.
     * @param[in,out] c  what the game hands over (records)
     */
    void finishHeat( SportContextS &c );
    /** @brief On to the next round, or the end. */
    void nextRound();
    /**
     * @brief The photo finish's tape: the heat's last seconds kept, the close finishes looked at; when the heat is over,
     *        the closest that counts is offered to the game.
     * @param[in] c  what the game hands over (--photo-finish)
     */
    void watchFinish( SportContextS &c );

    /**
     * @brief A word on the screen.
     * @param[in] text    the word
     * @param[in] player  for whom (-1 everybody)
     */
    void say( const std::string &text, int player = -1 );

    /**
     * @param[in] human  a player
     * @return its skater on the ice, or null
     */
    const SkaterS *skaterOf( int human ) const;

    /**
     * @brief The camera: the shared one, and in the grid every player's chase camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );

    /**
     * @brief Aims a camera at a skater (or the pack) and moves it there smoothly.
     * @param[in,out] pos      its smoothed position
     * @param[in,out] target   its smoothed target
     * @param[in,out] fov      its smoothed field of view
     * @param[out]    cam      the camera
     * @param[in]     a        the skater it follows (null: the pack)
     * @param[in]     view     0 behind, 1 high over the rink, 2 the television's
     * @param[in]     closeup  --closeup
     * @param[in]     dt       seconds
     */
    void aimCamera( Vector3 &pos, Vector3 &target, float &fov, Camera3D &cam, const SkaterS *a, int view, bool closeup, float dt );

    /** @return the players have a picture each: a 2x2 grid (three or four of them in the heat; not in the photo finish's
     *          replay, which fills the screen) */
    bool grid() const { return m_players > 2 && m_phase != PhaseE::OVER && m_gridHumans >= 3 && !m_tape.replaying(); }

    /** @return the party's heat once raced (the players' heat of the first round; null: not yet) */
    const ShortHeatS *quickHeat() const;

    /** @return how many skated the party's heat (0: not yet) */
    int quickHeatSize() const
    {
        const ShortHeatS *h = quickHeat();
        return h ? static_cast<int>( h->m_order.size() ) : 0;
    }

    /** @return the players who are on the ice in this heat, by number */
    std::vector<int> presentHumans() const;

    /**
     * @brief The 3D scene seen from a camera.
     * @param[in,out] c     what the game hands over
     * @param[in]     cam   the camera
     * @param[in]     full  the whole screen's picture: shadows, the ice's mirror (else a quarter's, without)
     */
    void drawView( SportContextS &c, const Camera3D &cam, bool full );

    /**
     * @brief A player's panel: place, speed, the stride's rhythm, the strength.
     * @param[in,out] c      what the game hands over
     * @param[in]     human  the player
     * @param[in]     x      its left
     * @param[in]     y      its top
     * @param[in]     w      its width
     * @param[in]     s      the scale
     */
    void drawPlayerPanel( SportContextS &c, int human, float x, float y, float w, float s );

    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );
    /**
     * @brief The players' heat: who, from which position; or its result.
     * @param[in] ui    text
     * @param[in] area  where
     */
    void drawHeat( const Ui &ui, Rectangle area ) const;
    /**
     * @brief The competition's ranking.
     * @param[in] ui    text
     * @param[in] area  where
     */
    void drawRanking( const Ui &ui, Rectangle area ) const;
};

}   // namespace coldgold
