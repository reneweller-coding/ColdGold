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

/** @brief Something that happened between skaters. */
struct PackEventS
{
    int   m_kind = 0;           ///< 0 touched, 1 a fall, 2 impeding (m_a caused it)
    int   m_a = -1;             ///< who (the one at fault for impeding)
    int   m_b = -1;             ///< the other
    float m_strength = 0.0f;    ///< how hard (m/s)
};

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
    void step( const SkateInputS humans[2], float dt, bool body, std::vector<PackEventS> &events );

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
    Rng                  m_rng{ 5 };        ///< randomness
    float m_paceEarly = 0.7f, m_paceMid = 0.75f, m_paceLate = 0.85f, m_slowShare = 0.3f;   ///< see setPace()
    bool                 m_sprint = false;  ///< see setSprint()

    /**
     * @brief A computer skater decides its line and effort.
     * @param[in] i      which
     * @param[in] order  everybody, the leader first
     */
    void think( int i, const std::vector<int> &order );
};

}   // namespace coldgold
