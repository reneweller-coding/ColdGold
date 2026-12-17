/**
 * @file SkatePack.h
 * @brief A race of many skaters at once on one oval: the mass start of speed skating and the heats of short track.
 *        Everybody skates the same physics; the computer's skaters ride in the slipstream, keep their line, pass on
 *        the outside when they go for the front, shut the inside door when they lead; bodies touching are sorted
 *        out, and who caused it is told (short track penalises impeding). On short track too fast a curve without
 *        the hand on the ice slides out into the padding.
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "SkateCore.h"

#include <vector>

namespace coldgold
{

/** @brief A computer skater's tactics in the pack. */
struct PackAiS
{
    float m_line = 0.6f;        ///< its line: distance out from the inner edge in the curves (m)
    float m_wantD = 0.6f;       ///< where it steers now (m)
    float m_effort = 0.8f;      ///< how hard it pushes now (0..1)
    float m_attack = 0.85f;     ///< the share of the race from which it goes for the front
    float m_aggression = 0.5f;  ///< how readily it passes (0..1)
    float m_spread = 0.05f;     ///< its timing's spread against the beat (share of it)
    int   m_passing = -1;       ///< the skater it is passing (-1 none)
    float m_think = 0.0f;       ///< seconds until it looks again
    bool  m_sprinter = false;   ///< mass start: it goes for the intermediate sprints' points
};

/**
 * @brief The timing cue of a player in a pack: no stick is needed to pass. When he rides right behind another, a ring
 *        closes on the action button every couple of seconds; a tap on the ring swings him out round the one ahead (a
 *        well timed one with a burst of power). In team pursuit the same ring asks the leader to swing out and drop back.
 */
struct PackCueS
{
    bool        m_on = false;        ///< the ring is showing
    float       m_until = 9.0f;      ///< seconds to the beat (negative: gone by)
    CueVerdictE m_verdict = CueVerdictE::NONE;   ///< the last tap's word
    float       m_verdictAge = 9.0f; ///< seconds since it
    int         m_mode = 0;          ///< 0 following, 1 swinging out (passing; team: out of the lead)
    float       m_modeTime = 0.0f;   ///< seconds in it
    int         m_target = -1;       ///< the skater being passed
    float       m_beatIn = -100.0f;  ///< seconds until the next beat (below -50: none planned)
    float       m_cool = 0.0f;       ///< seconds before the next pass may be asked
    bool        m_team = false;      ///< the ring asks for the team's lead change
};

/** @brief Something that happened between skaters. */
struct PackEventS
{
    int   m_kind = 0;           ///< 0 touched, 1 a fall, 2 impeding (m_a caused it), 3 a player swung out (m_a; strength 1 on the beat), 4 a team's lead change (m_a swung out)
    int   m_a = -1;             ///< who (the one at fault for impeding)
    int   m_b = -1;             ///< the other
    float m_strength = 0.0f;    ///< how hard (m/s)
};

/** @brief A simulated player's finger on the cue's button (the checks). */
struct PassPilotS
{
    float m_error = 0.1f;     ///< how far off the beat he taps (s, either way)
    float m_at = 0.0f;        ///< where in this beat he will tap (seconds to the beat)
    bool  m_armed = false;    ///< that is drawn for this beat
};

/**
 * @param[in]     c    the cue he sees
 * @param[in,out] p    his finger
 * @param[in,out] rng  randomness
 * @return he taps now
 */
bool passPilot( const PackCueS &c, PassPilotS &p, Rng &rng );

/**
 * @brief The pack's cue on the HUD: the call ("Ausscheren!", in team pursuit "Wechsel: nach hinten!"), the action button's
 *        glyph with the ring closing on it, and the word of the last tap.
 * @param[in] ui          text
 * @param[in] c           the cue
 * @param[in] cx          the middle (pixels)
 * @param[in] y           top (pixels)
 * @param[in] k           the HUD's scale
 * @param[in] button      the action's name on the key cap
 * @param[in] difficulty  0 easy .. 2 hard (the windows)
 */
void drawPackCue( const Ui &ui, const PackCueS &c, float cx, float y, float k, const std::string &button, int difficulty );

/** @brief The pack race. */
class PackRace
{
public:
    /**
     * @brief A new race.
     * @param[in] o          the oval
     * @param[in] shortTrack the short track's rules and curves
     * @param[in] finishP    metres of t from the start to the finish
     * @param[in] seed       randomness
     */
    void start( const OvalS &o, bool shortTrack, float finishP, unsigned seed );

    /**
     * @brief Adds a skater (on its start place: m_t0, m_d set).
     * @param[in] s   the skater
     * @param[in] ai  its tactics (unused for a player)
     */
    void add( const SkaterS &s, const PackAiS &ai );

    /**
     * @brief The pace the computer skaters keep through the race.
     * @param[in] early  effort over the first part
     * @param[in] mid    effort in the middle
     * @param[in] late   effort in the last part (before the sprint)
     * @param[in] slowShare  how much of the race is the early part
     */
    void setPace( float early, float mid, float late, float slowShare )
    {
        m_paceEarly = early;
        m_paceMid = mid;
        m_paceLate = late;
        m_slowShare = slowShare;
    }

    /**
     * @brief One step of the race.
     * @param[in]  humans  the players' controls (by player)
     * @param[in]  dt      seconds
     * @param[in]  body    the bodies' state is kept up (for drawing; off in the checks)
     * @param[out] events  what happened
     */
    void step( const SkateInputS *humans, float dt, bool body, std::vector<PackEventS> &events );

    /**
     * @brief The players' help and level: the pass starts by itself on the beat (and the hand goes on the ice by itself
     *        in short track's curves), the cue's windows by the difficulty.
     * @param[in] help        the secondary actions happen by themselves
     * @param[in] difficulty  0 easy .. 2 hard
     */
    void setHelp( bool help, int difficulty )
    {
        m_help = help;
        m_difficulty = difficulty;
    }

    /**
     * @brief Team pursuit: two teams of three on the same oval, each its own start and finish, drafting and passing only
     *        within a team; the leader swings out and drops back from time to time (the computer's on its own, a player's
     *        on the cue).
     * @param[in] on  teams on
     */
    void setTeams( bool on ) { m_teams = on; }

    /**
     * @param[in] base  the computer teams' pace as a share of the effort (the leader's; the others follow in the draft)
     */
    void setTeamPace( float base ) { m_teamBase = base; }

    /**
     * @param[in] team  0 or 1
     * @return the seconds at which the third of its skaters crossed the line (below 0: not yet)
     */
    float teamTime( int team ) const;

    /**
     * @param[in] i  a skater
     * @return its cue (a player's)
     */
    const PackCueS &cueOf( int i ) const { return m_cue[i]; }

    /** @return the skaters */
    std::vector<SkaterS> &skaters() { return m_sk; }
    /** @return the skaters */
    const std::vector<SkaterS> &skaters() const { return m_sk; }
    /** @return their tactics */
    std::vector<PackAiS> &ai() { return m_ai; }

    /** @return the order now: the finished by their time, then by how far along */
    std::vector<int> order() const;

    /** @return all are over the line or out */
    bool allDone() const;

    /** @return the race clock (s) */
    float clock() const { return m_clock; }

    /** @return metres of t from the start to the finish */
    float finishP() const { return m_finishP; }

    /** @return the oval */
    const OvalS &oval() const { return m_oval; }

    /**
     * @param[in] s  a skater
     * @return the curve's grip limit at its line and with or without the hand (m/s; short track)
     */
    float gripSpeed( const SkaterS &s ) const;

    /**
     * @brief A mass start's intermediate sprint is coming: the sprinters among the computer's go for it.
     * @param[in] on  the last 300 m before a sprint line
     */
    void setSprint( bool on ) { m_sprint = on; }

private:
    OvalS                m_oval;            ///< the oval
    bool                 m_short = false;   ///< short track
    float                m_finishP = 400.0f;   ///< metres of t to the finish
    float                m_clock = 0.0f;    ///< seconds since the gun
    std::vector<SkaterS> m_sk;              ///< everybody
    std::vector<PackAiS> m_ai;              ///< their tactics
    std::vector<float>   m_down;            ///< seconds down after a fall (-1: up)
    std::vector<PackCueS> m_cue;            ///< each skater's cue (a player's)
    bool                 m_help = false;    ///< see setHelp()
    int                  m_difficulty = 1;  ///< ... the level
    bool                 m_teams = false;   ///< see setTeams()
    float                m_teamBase = 0.78f;   ///< see setTeamPace()
    float                m_leadTime[2] = {};   ///< team pursuit: seconds the team's leader has led
    float                m_leadFor[2] = { 26.0f, 26.0f };   ///< ... how long the computer's leader leads this time
    int                  m_leader[2] = { -1, -1 };   ///< ... who leads
    Rng                  m_rng{ 5 };        ///< randomness
    float m_paceEarly = 0.7f, m_paceMid = 0.75f, m_paceLate = 0.85f, m_slowShare = 0.3f;   ///< see setPace()
    bool                 m_sprint = false;  ///< see setSprint()

    /**
     * @brief A computer skater decides its line and effort.
     * @param[in] i      which
     * @param[in] order  everybody, the leader first
     */
    void think( int i, const std::vector<int> &order );

    /**
     * @brief One beat of a player's cue.
     * @param[in]  i          the skater
     * @param[in]  available  something may be asked now
     * @param[in]  press      the action was pressed this frame
     * @param[in]  dt         seconds
     * @param[out] verdict    how the tap met the beat
     * @return the thing is done now (a tap on the ring, or by itself with the help)
     */
    bool cueStep( int i, bool available, bool press, float dt, CueVerdictE &verdict );

    /**
     * @param[in] i  a skater
     * @return the skater just ahead of it in the same lane and in reach (a pass is possible), or -1
     */
    int passTarget( int i ) const;

    /**
     * @brief A team's bookkeeping for a step: who leads, the swings that end, the computer leader's change.
     * @param[in] dt  seconds
     */
    void teamTick( float dt, std::vector<PackEventS> &events );

    /**
     * @brief A skater swings out of the lead of its team.
     * @param[in]     i        the skater
     * @param[in]     quality  1 clean .. 0 a ragged change (the one behind loses the draft)
     * @param[in,out] events   what happened
     */
    void startSwing( int i, float quality, std::vector<PackEventS> &events );

    /**
     * @param[in] i  a team skater
     * @return where it wants to be across and how hard it pushes: x the line (m out from the inner edge), y the effort
     */
    Vector2 teamPlan( int i ) const;
};

}   // namespace coldgold
