/**
 * @file Parallel.h
 * @brief The parallel slalom: two courses side by side (red and blue), a knock-out bracket of sixteen (round of
 *        sixteen, quarter-finals, semi-finals, the small final and the final), each heat one run side by side, the
 *        first over the line goes on. Two players race at the same time, side by side on a split screen: player one
 *        on the keyboard or the first gamepad, player two on the second (with one gamepad: player one on the keyboard,
 *        player two on the gamepad).
 * @author Rene Weller
 */
#pragma once

#include "Ghost.h"
#include "PhotoFinish.h"
#include "SlalomSkier.h"
#include "SlalomSlope.h"
#include "Snowfall.h"
#include "SportRegistry.h"

#include <deque>
#include <string>
#include <vector>

namespace coldgold
{

/**
 * @brief The parallel slalom's checks: both courses' heats in range and alike, the bracket ranks everybody.
 * @param[in,out] v  the verdict
 */
void checkParallel( VerdictS &v );

/** @brief One of the sixteen. */
struct DuelistS
{
    std::string m_name;           ///< shown name
    std::string m_nation;         ///< three letters ("" for the players)
    int         m_human = -1;     ///< -1 the computer, else the player (0, 1)
    float       m_level = 1.0f;   ///< computer: its time over the computer's clean run
    int         m_seed = 0;       ///< its seed (1 the best)
    int         m_rank = 0;       ///< its final place (0 not yet)
};

/** @brief A heat: two racers side by side, the first over the line goes on. */
struct HeatS
{
    int   m_racer[2] = { -1, -1 };   ///< on the red course and the blue one (duelists)
    float m_time[2] = {};            ///< their times (s; 0 not yet, below 0 out)
    int   m_gates[2] = {};           ///< gates passed (who went out further on wins when both are out)
    int   m_winner = -1;             ///< who goes on (-1 not raced yet)
};

/** @brief The bracket of sixteen. */
class Bracket
{
public:
    /** @brief Its rounds: round of sixteen, quarter-finals, semi-finals, the finals (the small final and the final). */
    static constexpr int Rounds = 4;

    /**
     * @brief Draws the sixteen and pairs them by seed (1 against 16, 8 against 9 ...); the players seeded 9 and 10,
     *        so they meet in the final at the soonest.
     * @param[in] difficulty  0 easy .. 2 hard (the field's strength)
     * @param[in] humans      1 or 2 players
     * @param[in] female      women's or men's field
     * @param[in] seed        randomness
     */
    void start( int difficulty, int humans, bool female, unsigned seed );

    /** @return the round on now (Rounds when over) */
    int round() const { return m_round; }
    /** @return all heats raced */
    bool finished() const { return m_round >= Rounds; }
    /**
     * @param[in] round  a round
     * @return its heats (the finals: the small final first, then the final)
     */
    const std::vector<HeatS> &heats( int round ) const { return m_heats[round]; }
    /** @return the sixteen */
    const std::vector<DuelistS> &field() const { return m_field; }
    /**
     * @param[in] human  a player
     * @return his heat in this round (-1: none, he is out)
     */
    int heatOf( int human ) const;
    /**
     * @param[in] human  a player
     * @return his duelist
     */
    int duelistOf( int human ) const;
    /**
     * @brief A heat's result.
     * @param[in] heat   which (this round)
     * @param[in] times  both racers' times (0 or less: out)
     * @param[in] gates  both racers' gates passed
     */
    void result( int heat, const float times[2], const int gates[2] );
    /**
     * @brief The heats of this round without a player: the computers race them.
     * @param[in] reference  the computer's clean run (s)
     */
    void raceOthers( float reference );
    /** @return every heat of this round has been raced */
    bool roundDone() const;
    /** @brief On to the next round (the winners on, the semi-finals' losers into the small final); the places. */
    void nextRound();
    /** @return the first three (once over) */
    PodiumS podium() const;
    /**
     * @param[in] human  a player
     * @return his final place (0 not yet)
     */
    int rank( int human ) const;
    /**
     * @param[in] round  a round
     * @return its name ("Achtelfinale" / "Round of 16" ...)
     */
    static std::string roundName( int round );
    /**
     * @param[in] round  a round
     * @param[in] heat   a heat of it
     * @return the heat's name (the finals: the small final, the final)
     */
    static std::string heatName( int round, int heat );

    /**
     * @brief The bracket as a picture: four columns of heats, the winners bright, the players in gold.
     * @param[in] ui    text
     * @param[in] area  where
     */
    void draw( const Ui &ui, Rectangle area ) const;

private:
    std::vector<DuelistS> m_field;            ///< the sixteen
    std::vector<HeatS>    m_heats[Rounds];    ///< each round's heats
    int                   m_round = 0;        ///< the round on now
    int                   m_difficulty = 1;   ///< the field's strength
    unsigned              m_seed = 1;         ///< randomness

    /** @brief The places once all is raced (the final, the small final, then the losers of each round by time). */
    void rankAll();
};

/** @brief The parallel slalom. */
class Parallel : public Sport
{
public:
    /**
     * @brief Builds the slope, finds the computer's runs on both courses, draws the bracket.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  the slope
     */
    Parallel( SportContextS &c, int place );
    ~Parallel() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override { return m_bracket.podium(); }
    bool        finished() const override { return m_bracket.finished(); }
    int         humanPlace( int human ) const override { return m_bracket.rank( human ); }
    int         fieldSize() const override { return static_cast<int>( m_bracket.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideHeight() const override { return 0.37f; }
    Camera3D   *camera() override { return &m_views[0].m_cam; }
    bool        takeCloseFinish( CloseFinishS &out ) override;
    void        replayAt( SportContextS &c, float t ) override;
    Vector3     finishLinePoint() const override;

private:
    /** @brief Where the event is. */
    enum class PhaseE
    {
        BRACKET,   ///< the bracket before a heat
        START,     ///< in the start gates, the lights counting down
        RACE,      ///< racing
        RESULT,    ///< the heat's result
        FINAL      ///< all over: the places
    };

    /** @brief A racer on the slope now. */
    struct RacerS
    {
        SlalomSkier m_skier;            ///< the racer
        int         m_duelist = -1;     ///< who (the bracket's)
        int         m_human = -1;       ///< the player steering (-1 the computer)
        int         m_heat = -1;        ///< its heat (this round)
        int         m_side = 0;         ///< its place in the heat (0 red, 1 blue)
        float       m_pace = 1.0f;      ///< computer: its pace against its best
        int         m_mistake = -1;     ///< computer: the gate where it goes out (-1 none)
        float       m_react = 0.2f;     ///< seconds from the light to its push
        bool        m_pushed = false;   ///< out of the gate
        float       m_accum = 0.0f;     ///< physics time not stepped yet
    };

    /** @brief A picture on the screen: one player's heat. */
    struct ViewS
    {
        int      m_racer = -1;         ///< the player's racer it follows
        int      m_rival = -1;         ///< the racer beside it
        Camera3D m_cam{};              ///< its camera
        Vector3  m_camPos{};           ///< smoothed
        Vector3  m_camTarget{};        ///< smoothed
        bool     m_cut = true;         ///< the next move is a cut
        bool     m_outCam = false;     ///< the run-out camera is on (after the racer's finish)
        RhythmFeedS m_feed;            ///< the last tap's verdict (the pulse flashes, the words)
        float    m_outShown = -1.0f;   ///< seconds the player's disqualification has been shown
    };

    SlopeSpecS          m_spec{};                    ///< the slope
    SlalomSlope         m_slope;                     ///< ... built
    Bracket             m_bracket;                   ///< the sixteen
    std::vector<RacerS> m_racers;                    ///< the racers of the heats on now (two or four)
    ViewS               m_views[2];                  ///< one, or two side by side
    SlalomTaps          m_taps[2];                   ///< the taps found in each player's controls
    int                 m_viewCount = 1;             ///< how many
    PhaseE              m_phase = PhaseE::BRACKET;   ///< where the event is
    float               m_phaseTime = 0.0f;          ///< seconds in it
    float               m_reference = 23.0f;         ///< the computer's clean run (s)
    Ghost               m_computer[2];               ///< ... recorded on each course (the computers' pace)
    std::vector<float>  m_edges[2];                  ///< where the computer set each turn's edge, on each course (x)
    int                 m_players = 1;               ///< one or two
    int                 m_difficulty = 1;            ///< the field's strength
    bool                m_female = false;            ///< women's or men's field
    int                 m_design = 0;                ///< player one's look
    bool                m_event = false;             ///< one competition of the winter games
    bool                m_eventOver = false;         ///< ... over
    bool                m_done = false;              ///< back to the menu
    bool                m_demo = false;              ///< the computer plays
    unsigned            m_seed = 1;                  ///< randomness
    // The photo finish (PhotoFinish.h): the last seconds of the first player's heat, kept racer by racer by his own race time
    // (the heat is decided by the times, so the two are shown at matching times), and what the replay shows.
    struct SnapS
    {
        float       m_key = 0.0f;   ///< the racer's race time (after the line: time plus seconds since)
        SlalomSkier m_skier;        ///< a copy of him at that moment
    };
    std::deque<SnapS> m_ring[2];            ///< the racer and his rival
    bool              m_closeReady = false; ///< a close finish waits to be taken
    CloseFinishS      m_close;              ///< ... what it says
    float             m_closeFrom = 0.0f;   ///< the replay's first moment, in race time
    float             m_replayT = -1.0f;    ///< the replay's moment (below 0: none)
    SlalomSkier       m_replaySk[2];        ///< the two racers as the replay shows them
    Matrix            m_replayWorld[2] = {};   ///< ... where they stand
    float               m_clock = 0.0f;              ///< seconds since the slope was built
    float               m_cheer = 0.0f;              ///< the crowd's mood
    float               m_meet = 0.0f;               ///< 0..1 the two of a duel have glided together (the camera)
    float               m_best = 0.0f;               ///< the fastest heat of a player today
    bool                m_newBest = false;           ///< ... a new record
    bool                m_padSeen[4][2] = {};        ///< each gamepad's triggers seen released
    Rng                 m_rng{ 2718 };               ///< the spray's randomness
    SnowMarks           m_marks;                     ///< tracks and spray
    Snowfall            m_snowfall;                  ///< flakes round the first view's camera
    LightS              m_light;                     ///< the light

    /** @brief Keeps the photo finish's recording (the first view's pair), once a frame. */
    void recordPair();
    /**
     * @brief The heat is over: was it close (two finishes within PhotoFinishMargin)? Makes the photo finish ready.
     * @param[in] c  what the game hands over
     */
    void judgeClose( const SportContextS &c );
    /**
     * @brief The photo finish's replay: the scene at the line from the side, the two racers at the recorded moment.
     * @param[in,out] c  what the game hands over
     */
    void drawReplay( SportContextS &c );

    /** @brief A new event: the bracket drawn. */
    void newEvent();
    /** @brief The round's heats with players onto the slope (one view each). */
    void setUpHeats();
    /**
     * @brief The players' controls this frame (the keyboard and the gamepads shared out).
     * @param[in]  c       what the game hands over
     * @param[in]  in      the devices as the game reads them
     * @param[out] out     each player's controls
     * @param[out] pushed  each player's start push
     */
    void controls( const SportContextS &c, const InputS &in, SlalomInputS out[2], bool pushed[2] );
    /**
     * @brief The heats on now are over: the results into the bracket, the records.
     * @param[in,out] c  what the game hands over
     */
    void heatsOver( SportContextS &c );
    /**
     * @brief On from a result or the bracket.
     * @param[in,out] c  what the game hands over
     */
    void next( SportContextS &c );
    /**
     * @brief A view's camera.
     * @param[in,out] v       the view
     * @param[in]     aspect  its width over its height
     * @param[in]     dt      seconds
     */
    void updateCamera( ViewS &v, float aspect, float dt );
    /**
     * @brief Draws one view.
     * @param[in,out] c     what the game hands over
     * @param[in]     v     the view
     * @param[in]     area  where on the screen
     */
    void drawView( SportContextS &c, const ViewS &v, Rectangle area );
    /**
     * @brief The HUD of one view.
     * @param[in,out] c     what the game hands over
     * @param[in]     v     the view
     * @param[in]     area  where on the screen
     */
    void drawViewHud( SportContextS &c, const ViewS &v, Rectangle area );
    /**
     * @param[in] human  a player
     * @return his controls in words
     */
    std::string controlsName( int human ) const;
    /** @return how many gamepads are there */
    static int padCount();
    /**
     * @param[in] k  0 the first gamepad there, 1 the second
     * @return its index (-1 none)
     */
    static int padIndex( int k );
};

}   // namespace coldgold
