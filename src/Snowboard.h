/**
 * @file Snowboard.h
 * @brief What snowboard big air and the halfpipe share: the trick (a spin, a cork or a flip, a grab), how the board turns
 *        in the air while a button is held (and slows as it nears the wanted turn), the judges (five of them, the
 *        highest and the lowest struck), the competition in rounds with its computer field, the player's dress and the
 *        panels of the result.
 *
 * The air is the same in both sports: the player has called a trick (before the jump or the hit), holds the action button
 * to turn the board, lets go when the counter shows the wanted turn, holds the second button for the grab and meets the
 * landing. What the board really did is a BoardRunS; the judges mark it (difficulty, execution, amplitude, style).
 *
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "Figure.h"
#include "MathUtil.h"
#include "Race.h"
#include "Rng.h"
#include "Ui.h"

#include <functional>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief How the board turns in the air. */
enum class BoardFamilyE : int
{
    SPIN = 0,   ///< flat: about the vertical
    CORK = 1,   ///< off axis: the rider leans over while he turns (harder)
    FLIP = 2    ///< a somersault about the board's cross axis (back or forward)
};

/** @brief The grabs (a hand takes the board's edge). */
enum class GrabE : int
{
    MELON = 0,       ///< the front hand on the heel edge between the feet
    INDY = 1,        ///< the back hand on the toe edge between the feet
    STALEFISH = 2,   ///< the back hand on the heel edge behind the back foot
    TAIL = 3,        ///< the back hand on the tail
    NOSE = 4,        ///< the front hand on the nose
    METHOD = 5       ///< the front hand on the heel edge, the board kicked out behind
};

constexpr int GrabCount = 6;   ///< the grabs there are

/** @brief A trick as the player calls it. */
struct BoardTrickS
{
    BoardFamilyE m_family = BoardFamilyE::SPIN;   ///< how the board turns
    int          m_dir = 1;                       ///< +1 turning left (counter-clockwise from above; the back flip), -1 right
    int          m_degrees = 360;                 ///< the whole turn in degrees (0 .. 1620; a flip: 360 each)
    GrabE        m_grab = GrabE::MELON;           ///< the grab
};

/**
 * @param[in] g  a grab
 * @return its name as the sport says it
 */
const char *grabName( GrabE g );

/**
 * @param[in] t       a trick
 * @param[in] goofy   the rider stands goofy (right foot forward): his front side is the other way round
 * @param[in] grab    the grab's name is added
 * @return its name ("Frontside 720 Cork Melon", "Backflip")
 */
std::string trickName( const BoardTrickS &t, bool goofy, bool grab = true );

/**
 * @param[in] t  a trick
 * @return its difficulty 0 .. 40 (the turn and the family; the grab adds in the judges' view)
 */
float trickDifficulty( const BoardTrickS &t );

/**
 * @param[in] t  a trick
 * @return its direction as the competition counts it: 0 left, 1 right, with the flips apart (2 back, 3 forward)
 */
int trickDirection( const BoardTrickS &t );

/**
 * @param[in] degrees  a turn
 * @return the turn the board has really made once it lands: the nearest half turn
 */
inline int landedDegrees( float degrees ) { return static_cast<int>( std::floor( degrees / 180.0f + 0.5f ) ) * 180; }

/** @brief The board's turn about its axis while the action button is held: see spinStep(). */
struct SpinS
{
    float m_rot = 0.0f;    ///< what it has turned so far (degrees, above 0 the way the trick goes)
    float m_rate = 0.0f;   ///< how fast it turns now (degrees a second)
};

constexpr float SpinReleaseDecay = 14.0f;   ///< a released board's turn dies away at this rate (1/s): it coasts rate / 14 degrees

/**
 * @brief One step of the turn: held, the rate climbs to the family's top but eases off as the wanted turn comes near (the
 *        less the easier the level is, so a late release stays close); let go, the turn coasts to a stop.
 * @param[in,out] s           the turn
 * @param[in]     held        the action button is held
 * @param[in]     target      the wanted turn (degrees)
 * @param[in]     family      how it turns
 * @param[in]     difficulty  0 beginner .. 2 pro (how much the end of the turn is eased)
 * @param[in]     dt          seconds
 */
void spinStep( SpinS &s, bool held, float target, BoardFamilyE family, int difficulty, float dt );

/**
 * @param[in] family  how the board turns
 * @return its top rate (degrees a second)
 */
float spinTopRate( BoardFamilyE family );

/** @brief What a jump or a hit really showed: the judges' view of it. */
struct BoardRunS
{
    BoardTrickS m_called;               ///< what was called
    BoardTrickS m_done;                 ///< what was flown (the turn rounded to a half turn)
    bool        m_landed = false;       ///< on the board
    bool        m_fall = false;         ///< fell
    float       m_spinErr = 0.0f;       ///< the board's angle to the landing line at the touchdown (degrees, absolute)
    float       m_height = 0.0f;        ///< above the lip (m)
    float       m_distance = 0.0f;      ///< the flight's length (m)
    float       m_airTime = 0.0f;       ///< s
    float       m_pop = 0.0f;           ///< the take-off's quality 0 .. 1
    float       m_land = 0.0f;          ///< the landing's quality 0 .. 1 (the ring's verdict)
    float       m_grab = 0.0f;          ///< how long the grab was held cleanly (s)
    bool        m_grabLate = false;     ///< still grabbing when the board touched down
    int         m_wall = 0;             ///< the pipe: which wall (0 left, 1 right)
};

/** @brief A jump's or a hit's marks. */
struct BoardScoreS
{
    float m_judge[5] = {};      ///< the five judges' points (0 .. 100)
    int   m_high = 0;           ///< the struck highest
    int   m_low = 0;            ///< the struck lowest
    float m_points = 0.0f;      ///< the middle three's mean
    float m_difficulty = 0.0f;  ///< 0 .. 40
    float m_execution = 0.0f;   ///< 0 .. 30
    float m_amplitude = 0.0f;   ///< 0 .. 20
    float m_style = 0.0f;       ///< 0 .. 10
};

/**
 * @brief The judges' mark: the mean of the middle three of five (each judge sees the same four things a little
 *        differently).
 * @param[in]     parts  difficulty (0 .. 40), execution (0 .. 30), amplitude (0 .. 20), style (0 .. 10)
 * @param[in,out] rng    the judges' views
 * @return the score
 */
BoardScoreS scoreJudges( const float parts[4], Rng &rng );

/**
 * @brief The marks of one jump or hit.
 * @param[in]     r       what it showed
 * @param[in]     reach   the height that earns the full amplitude (m above the lip)
 * @param[in,out] rng     the judges' views
 * @return the score
 */
BoardScoreS judgeRun( const BoardRunS &r, float reach, Rng &rng );

/**
 * @brief A halfpipe run's marks: amplitude, difficulty, execution and variety of all its hits together.
 * @param[in]     hits  the hits
 * @param[in]     want  how many hits a full run has
 * @param[in]     reach the height above the lip that earns the full amplitude (m)
 * @param[in,out] rng   the judges' views
 * @return the score (the parts are the means, scaled like a single jump's)
 */
BoardScoreS judgePipe( const std::vector<BoardRunS> &hits, int want, float reach, Rng &rng );

/** @brief The hands on the controls for one step of the air: the action button's press and hold, the second button's hold. */
struct BoardCtrlS
{
    bool m_tap = false;    ///< the action button went down this step (the landing's ring)
    bool m_hold = false;   ///< the action button is held (the board turns)
    bool m_grab = false;   ///< the second button is held (the grab)
};

/** @brief What a flight's air needs from the sport that flies it. */
struct BoardAirSetupS
{
    BoardTrickS m_trick;                  ///< the trick called
    int         m_difficulty = 1;         ///< 0 beginner .. 2 pro
    bool        m_assistLand = false;     ///< the game lets go of the turn and lands the board (beginner)
    bool        m_assistGrab = false;     ///< the game grabs for the player
    bool        m_tapLanding = true;      ///< the landing is a ring to tap (big air); else only the turn counts (halfpipe)
    float       m_airTime = 2.5f;         ///< seconds until the board touches the snow (the flight is known at the take-off)
    float       m_pop = 1.0f;             ///< the take-off's quality 0 .. 1
    float       m_height = 0.0f;          ///< the flight's highest point above the lip (m)
    float       m_distance = 0.0f;        ///< the flight's length (m)
};

/**
 * @brief The air: the turn that runs while the action button is held and stops when it is let go, the grab, the landing's
 *        ring. The same for big air and the halfpipe, and for the checks that fly it without a window.
 */
class BoardAir
{
public:
    /**
     * @brief Starts a flight.
     * @param[in] s  what it is
     */
    void begin( const BoardAirSetupS &s );

    /**
     * @brief One physics step of the air (and of the landing's window, 0.3 s after the touchdown).
     * @param[in] dt  seconds
     * @param[in] c   the hands
     */
    void step( float dt, const BoardCtrlS &c );

    /** @return seconds in the air so far */
    float time() const { return m_time; }
    /** @return seconds until the touchdown (negative after it) */
    float left() const { return m_setup.m_airTime - m_time; }
    /** @return the board has touched down */
    bool touched() const { return m_time >= m_setup.m_airTime; }
    /** @return the landing window is over (a verdict is in) */
    bool done() const { return m_done; }
    /** @return what the turn would be if the button were let go now (the counter on screen) */
    float predicted() const { return m_spin.m_rot + m_spin.m_rate / SpinReleaseDecay; }
    /** @return the turn so far (degrees) */
    float rot() const { return m_spin.m_rot; }
    /** @return the turn's rate (degrees a second) */
    float rate() const { return m_spin.m_rate; }
    /** @return the turn wanted (degrees) */
    float target() const { return static_cast<float>( m_setup.m_trick.m_degrees ); }
    /** @return the grab 0 .. 1, smoothed, for the pose */
    float grabAmount() const { return m_grabAmt; }
    /** @return seconds the grab has been held cleanly */
    float grabHeld() const { return m_grabHeld; }
    /** @return the landing's ring was tapped (or the assist did it) */
    bool landTapped() const { return m_tapped; }
    /** @return the ring's verdict (NONE until a tap) */
    CueVerdictE landVerdict() const { return m_verdict; }
    /** @return seconds since the landing tap (for the verdict word) */
    float verdictAge() const { return m_verdictAge; }
    /** @return the button is held while the turn is complete: the player should let go now (the HUD's cue) */
    bool releaseNow() const { return m_hold && predicted() >= target() - 6.0f && target() > 0.0f; }
    /** @return the rotation matrix of the body about its centre (the spin, the cork's lean or the flip) */
    Matrix rotation() const;
    /** @return the setup */
    const BoardAirSetupS &setup() const { return m_setup; }

    /**
     * @brief What the flight showed, for the judges.
     * @return the run (landed or fallen, the turn really made, the grab, the landing)
     */
    BoardRunS result() const;

private:
    BoardAirSetupS m_setup;                 ///< what it is
    SpinS          m_spin;                  ///< the turn
    float          m_time = 0.0f;           ///< seconds since the take-off
    float          m_grabAmt = 0.0f;        ///< the grab, smoothed
    float          m_grabHeld = 0.0f;       ///< seconds held cleanly
    bool           m_grabNow = false;       ///< the second button is down now
    bool           m_hold = false;          ///< the action button is down now
    bool           m_tapped = false;        ///< the landing's ring was tapped
    CueVerdictE    m_verdict = CueVerdictE::NONE;   ///< its verdict
    float          m_verdictAge = 0.0f;     ///< seconds since it
    float          m_landQ = 0.0f;          ///< the landing's quality
    float          m_rotAtTouch = 0.0f;     ///< the turn at the touchdown
    bool           m_grabAtTouch = false;   ///< grabbing at the touchdown
    bool           m_done = false;          ///< the verdict is in
};

/** @brief A player's way of playing for the computer riders and the checks: how far off the beat its hands are. */
struct BoardHumanS
{
    float m_err = 0.0f;         ///< the timing error: each press or release is off by up to this many seconds (uniform)
    bool  m_idle = false;       ///< does nothing at all
    bool  m_grab = true;        ///< takes the grab
    bool  m_anticipate = false; ///< the take-off is never late (the computer riders)
};

/** @brief The hands of a computer rider or a simulated human on the air's controls: what it presses and when. */
class BoardPilot
{
public:
    /**
     * @brief A new jump: draws this jump's errors.
     * @param[in]     h    the way of playing
     * @param[in,out] rng  luck
     */
    void begin( const BoardHumanS &h, Rng &rng );

    /**
     * @param[in] untilLip  seconds until the lip (negative: gone by)
     * @return the take-off's press comes now (once)
     */
    bool popNow( float untilLip );

    /**
     * @brief The hands for one step of the air.
     * @param[in] a  the air
     * @return the controls
     */
    BoardCtrlS air( const BoardAir &a );

private:
    BoardHumanS m_h;               ///< the way of playing
    float       m_pop = 0.0f;      ///< the take-off's error (s, above 0 late)
    float       m_release = 0.0f;  ///< the turn's release error
    float       m_land = 0.0f;     ///< the landing's error
    float       m_grabFrom = 0.3f; ///< when the grab starts (share of the flight)
    bool        m_popped = false;  ///< the take-off's press is made
    bool        m_released = false;///< the turn is let go
    bool        m_landed = false;  ///< the landing's press is made
};

/** @brief One round of a competition. */
struct BoardRoundS
{
    const char *m_nameDe = "";   ///< its name, German
    const char *m_nameEn = "";   ///< ... English
    int         m_attempts = 3;  ///< runs each (1 .. 3)
    int         m_counted = 2;   ///< the best this many count (2: two in different directions)
    int         m_starters = 0;  ///< how many start (0: all)
};

constexpr int BoardMaxRounds = 2;    ///< rounds at most
constexpr int BoardMaxAttempts = 3;  ///< runs in a round at most

/** @brief One athlete of the field. */
struct BoardAthleteS
{
    std::string m_name;                                      ///< shown name
    std::string m_nation;                                    ///< three letters ("" for the players)
    int         m_human = -1;                                ///< -1 the computer, else the player (0, 1)
    float       m_level = 0.9f;                              ///< computer: how good (0.55 .. 1.05)
    float       m_score[BoardMaxRounds][BoardMaxAttempts];   ///< points per round and run (below 0: not yet)
    int         m_dir[BoardMaxRounds][BoardMaxAttempts];     ///< each run's direction (trickDirection())
    std::string m_what[BoardMaxRounds][BoardMaxAttempts];    ///< what was shown
    int         m_last = 0;                                  ///< the last round it started in
};

/**
 * @brief A computer athlete's run.
 * @param[in]  a        the athlete
 * @param[in]  round    the round
 * @param[in]  attempt  the run
 * @param[in]  rng      the day's luck
 * @param[out] what     what it showed
 * @param[out] dir      its direction (trickDirection())
 * @return its points (0 .. 100)
 */
using BoardComputerF = std::function<float( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )>;

/** @brief The competition: qualification and final, the computer's runs made as a round opens, the players in turn. */
class BoardEvent
{
public:
    /**
     * @brief A new competition.
     * @param[in] rounds      the format
     * @param[in] field       how many athletes in all (players included, at most 24)
     * @param[in] humans      1 or 2 players
     * @param[in] female      women's or men's field
     * @param[in] difficulty  0 easy .. 2 hard: the field's strength
     * @param[in] seed        the field and its form
     * @param[in] computer    the computer athletes' runs
     */
    void start( const std::vector<BoardRoundS> &rounds, int field, int humans, bool female, int difficulty, unsigned seed,
                BoardComputerF computer );

    /** @return how many rounds */
    int rounds() const { return static_cast<int>( m_rounds.size() ); }
    /** @return the round on now (rounds() when finished) */
    int round() const { return m_round; }
    /** @return the run on now in the round */
    int attempt() const { return m_attempt; }
    /** @return everything is decided */
    bool finished() const { return m_round >= rounds(); }
    /** @return the player whose turn it is (-1: none) */
    int humanUp() const;
    /** @return how many players */
    int humans() const { return m_humans; }
    /**
     * @param[in] r  a round
     * @return its format
     */
    const BoardRoundS &spec( int r ) const { return m_rounds[std::clamp( r, 0, rounds() - 1 )]; }
    /**
     * @param[in] r  a round
     * @return its name
     */
    std::string roundName( int r ) const;

    /**
     * @brief The player up has done his run.
     * @param[in] score  points (0 for a fall that scored nothing)
     * @param[in] what   what he showed
     * @param[in] dir    its direction (trickDirection())
     */
    void humanScored( float score, const std::string &what, int dir );

    /** @return the field */
    const std::vector<BoardAthleteS> &field() const { return m_field; }
    /**
     * @param[in] i  athlete
     * @param[in] r  round
     * @return what counts of his runs there: the best run, or the best two in different directions (below 0: none yet)
     */
    float total( int i, int r ) const;
    /**
     * @param[in] i  athlete
     * @param[in] r  round
     * @param[in] k  0 the best counted run's points, 1 the second (-1: none)
     * @return the counted runs' points
     */
    float counted( int i, int r, int k ) const;
    /**
     * @param[in] r  a round
     * @return those who start in it, best first
     */
    std::vector<int> standings( int r ) const;
    /** @return everybody by the final places */
    std::vector<int> finalOrder() const;
    /**
     * @param[in] human  a player
     * @return his athlete
     */
    int athleteOf( int human ) const;
    /**
     * @param[in] human  a player
     * @return his place: final once finished, else in the round on now among those who scored (0: none)
     */
    int place( int human ) const;
    /**
     * @param[in] human  a player
     * @return he is out (missed a cut) or the competition is over
     */
    bool out( int human ) const;
    /**
     * @param[in] r  a round
     * @return the total of the last place that goes on from it (0: the last round, or not enough scores yet)
     */
    float cutLine( int r ) const;
    /** @return the leader's total in the round on now (0 none) */
    float leader() const;
    /** @return the first three (once finished) */
    PodiumS podium() const;
    /**
     * @param[in] r  a round
     * @return how many go on from it (0: the last)
     */
    int advancing( int r ) const { return r + 1 < rounds() ? m_rounds[r + 1].m_starters : 0; }
    /**
     * @param[in] human  a player
     * @return the direction of the run he must not repeat for the second counted score to come (-1: none yet)
     */
    int directionTaken( int human ) const;

    /**
     * @brief A round's standings as a table, the cut marked.
     * @param[in] ui     text
     * @param[in] area   where
     * @param[in] r      the round (rounds(): the final result)
     * @param[in] title  above it
     */
    void draw( const Ui &ui, Rectangle area, int r, const std::string &title ) const;

private:
    std::vector<BoardRoundS>   m_rounds;                      ///< the format
    std::vector<BoardAthleteS> m_field;                       ///< everybody
    std::vector<int>           m_in[BoardMaxRounds];          ///< who starts in each round
    std::vector<int>           m_turns;                       ///< the players' turns still to go: athlete * 3 + run
    int                        m_round = 0;                   ///< the round on now
    int                        m_attempt = 0;                 ///< the run on now
    int                        m_humans = 1;                  ///< players
    BoardComputerF             m_computer;                    ///< the computer athletes' runs
    Rng                        m_rng{ 1 };                    ///< the day's luck

    /** @brief Opens the round on now: the computer athletes make their runs, the players line up. */
    void openRound();
    /** @brief Closes the round on now: the best go on; without a player left, the rest is decided at once. */
    void closeRound();
};

/**
 * @brief The computer athlete's run in the usual statistical way: a trick by the level and the round, the judges' sum by
 *        the level and the day, now and then a fall.
 * @param[in]  a        the athlete
 * @param[in]  round    the round (the final asks for more)
 * @param[in]  attempt  the run
 * @param[in]  rng      the day's luck
 * @param[out] what     the trick shown
 * @param[out] dir      its direction
 * @param[in]  pipe     the halfpipe (runs of hits, no flips)
 * @return the points
 */
float computerBoardRun( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir, bool pipe );

/**
 * @brief Dresses a rider: loose jacket and trousers in loud colours, a beanie-style helmet, goggles.
 * @param[out] o       the outfit
 * @param[in]  human   the player (0, 1)
 * @param[in]  female  a woman
 */
void dressBoarder( OutfitS &o, int human, bool female );

/**
 * @brief The five judges' marks as a panel (their points, the struck ones crossed out, the parts, the sum).
 * @param[in] ui      text
 * @param[in] area    where
 * @param[in] score   the marks
 * @param[in] what    a title line (the trick)
 * @param[in] newBest the run is a best
 */
void drawBoardJudges( const Ui &ui, Rectangle area, const BoardScoreS &score, const std::string &what, bool newBest );

}   // namespace coldgold
