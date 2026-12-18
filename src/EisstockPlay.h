/**
 * @file EisstockPlay.h
 * @brief Eisstockschießen without pictures: the lane on natural ice and its two Zielfelder, the stocks and the Daube
 *        sliding and knocking each other over the ice's small waves and rough patches, the rules of the
 *        Mannschaftsspiel (who throws next, which stocks are dead, the Kehre's count) and of the Zielschießen (rings,
 *        Zielstock), and the computer's throws. The game (Eisstock.cpp) and the checks use it alike.
 *
 * The lane follows the IFI rule book (IER, Abb. 2, natural ice): 32 m between the run-up sills, the Abspielstelle
 * 1.5 m in front of each, the Zielfelder 3 m wide and 6 m long, the Mittelkreuz 24.5 m from the Abspielstelle. The
 * Kehren are played in turn towards the far and the near field.
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "Rng.h"

#include <algorithm>
#include <vector>

namespace coldgold
{

/** @brief The lane's measures and the sport's gear (metres, kilograms; a point on the ice is (X along, Z across)). */
namespace eisstock
{
constexpr float StockR = 0.137f;            ///< the stock's steel ring (274 mm across)
constexpr float StockMass = 5.2f;           ///< a stock: body, Stiel and winter sole
constexpr float StockMu = 0.10f;            ///< friction of a winter sole on natural ice
constexpr float DaubeR = 0.060f;            ///< the Daube (120 mm across)
constexpr float DaubeMass = 0.40f;          ///< ... of rubber
constexpr float DaubeMu = 0.20f;            ///< ... its studded underside grips
constexpr float NearSill = -1.5f;           ///< the run-up sill at the near end
constexpr float FarSill = 30.5f;            ///< ... at the far end
constexpr float NearSpot = 0.0f;            ///< the Abspielstelle at the near end
constexpr float FarSpot = 29.0f;            ///< ... at the far end
constexpr float Reach = 24.5f;              ///< from the Abspielstelle to the Mittelkreuz (Anspiellänge)
constexpr float FieldLength = 6.0f;         ///< a Zielfeld's length
constexpr float FieldHalf = 1.5f;           ///< half its width
constexpr float BankZ = 3.3f;               ///< the snow banks beside the lane
constexpr float ReleaseAhead = 0.62f;       ///< the stock leaves the hand this far in front of the Abspielstelle
constexpr float VMax = 11.0f;               ///< the hardest Schuss (m/s)
constexpr float LookStep = 1.0f / 120.0f;   ///< the step of the look-ahead (the computer's plans, the checks)
}   // namespace eisstock

/** @brief A stock or the Daube on the ice. */
struct IceBodyS
{
    Vector2 m_pos{};                        ///< centre (X along the lane, Z across; m)
    Vector2 m_vel{};                        ///< velocity (m/s)
    float   m_radius = eisstock::StockR;    ///< radius
    float   m_mass = eisstock::StockMass;   ///< mass
    float   m_mu = eisstock::StockMu;       ///< friction on the ice
    float   m_yaw = 0.0f;                   ///< turned about its axis (rad: the grip of the Stiel shows it)
    float   m_spin = 0.0f;                  ///< turning (rad/s; glancing hits set it going)
    int     m_team = 0;                     ///< 0, 1; -1 the Daube; 2 a Zielstock
    int     m_player = 0;                   ///< who threw it (0 .. 3)
    bool    m_dead = false;                 ///< out of the game (outside the field after a throw)
    bool    m_hit = false;                  ///< has met another body
};

/** @brief Two bodies met. */
struct IceHitS
{
    float m_strength = 0.0f;   ///< how fast they closed (m/s)
    int   m_a = 0;             ///< one
    int   m_b = 0;             ///< the other
};

/** @brief The ice under the lane: shallow waves and patches of more and less grip (natural ice is never even). */
struct IceS
{
    unsigned m_seed = 1;       ///< where the waves lie
    float    m_waves = 1.0f;   ///< how strongly they push a stock aside (0 even ice)
    float    m_rough = 1.0f;   ///< how much the grip varies (0 the same everywhere)
    float    m_pace = 1.0f;    ///< how fast the ice is: above 1 less friction (the weight scale stays that of plain ice)

    /**
     * @param[in] p  a point
     * @return the ice's slope there (rise per metre along X and Z)
     */
    Vector2 slope( Vector2 p ) const;

    /**
     * @param[in] p  a point
     * @return the grip there (a factor about 1 on the friction)
     */
    float grip( Vector2 p ) const;
};

/** @brief How a Kehre is counted. */
enum class EisScoringE : int
{
    OFFICIAL = 0,   ///< IER 451: a point for every stock nearer than the other team's best, four at most
    CLASSIC = 1     ///< the old Bavarian count: 3 for the best stock, 2 for each further, nine at most
};

/**
 * @param[in] scoring  the count
 * @return the most a team can get in one Kehre (four stocks each)
 */
inline int kehreMax( EisScoringE scoring )
{
    return scoring == EisScoringE::OFFICIAL ? 4 : 9;
}

/**
 * @param[in] stocks   the stocks that count (nearer than the other team's best, the best included)
 * @param[in] scoring  the count
 * @return the points
 */
inline int kehrePoints( int stocks, EisScoringE scoring )
{
    if ( stocks <= 0 ) return 0;
    return scoring == EisScoringE::OFFICIAL ? std::min( 4, stocks ) : std::min( 9, 3 + 2 * ( stocks - 1 ) );
}

/** @brief A Zielfeld: a stock touching it counts. */
struct FieldS
{
    float m_x0 = 21.5f;   ///< its line at the smaller X
    float m_x1 = 27.5f;   ///< its line at the larger X
    int   m_dir = 1;      ///< the throws come from the smaller X (+1) or from the larger (-1)
    EisScoringE m_scoring = EisScoringE::OFFICIAL;   ///< how a Kehre played in it is counted

    /** @return the Mittelkreuz */
    Vector2 cross() const { return { 0.5f * ( m_x0 + m_x1 ), 0.0f }; }

    /** @return the front line's X (the thrower's side) */
    float front() const { return m_dir > 0 ? m_x0 : m_x1; }
};

/** @brief A throw: the line and the weight. */
struct ThrowS
{
    float m_aim = 0.0f;     ///< across at the Mittelkreuz's distance, seen from the thrower (m; + his right)
    float m_speed = 6.9f;   ///< the speed as it leaves the hand (m/s)
};

/** @brief The count of a Kehre. */
struct KehreS
{
    int   m_team = -1;                  ///< the team that lies best (-1 nobody: no stock in the field, or a tie)
    int   m_points = 0;                 ///< its points (the field's EisScoringE: 1 a stock, or 3 + 2 for each further)
    int   m_stocks = 0;                 ///< the stocks that count
    bool  m_tie = false;                ///< both teams' best stocks lie equally near
    float m_best[2] = { 1e9f, 1e9f };   ///< each team's nearest stock (m, edge to edge; 1e9 none)
};

/** @brief What the computer throws. */
struct PlanS
{
    ThrowS  m_throw;      ///< the throw
    Vector2 m_target{};   ///< where it should stop, or what it should hit
    int     m_kind = 0;   ///< 0 placed at the Daube, 1 a Schuss at a stock, 2 the Daube moved
    float   m_value = 0.0f;   ///< how well the stocks lie after it, tried with the level's errors (rankPlans())
};

/** @brief The Zielschießen's tasks (IER 503 - 506). */
enum class ZielE : int
{
    RINGS = 0,   ///< the own stock into the rings (Durchgang 1, 3)
    KNOCK,       ///< the Zielstock out of the field, the own stock staying in (Durchgang 2)
    DEFLECT,     ///< hit the Zielstock, the own stock into the rings (Durchgang 4: A, B)
    BRING,       ///< hit the Zielstock into the middle rings (Durchgang 4: G, H)
    CARRY        ///< hit the Zielstock into the rear rings (Durchgang 4: E, F)
};

/** @brief One attempt of the Zielschießen. */
struct ZielTaskS
{
    ZielE   m_kind = ZielE::RINGS;   ///< what counts
    Vector2 m_rings{};               ///< the middle of the rings that count
    bool    m_rear = false;          ///< they are the rear rings (cut off by the field's lines)
    bool    m_stock = false;         ///< a Zielstock stands
    Vector2 m_stockAt{};             ///< ... here
    char    m_mark = ' ';            ///< its circle's letter (A .. H)
};

/** @brief A Mannschaftsspiel the computer played against itself (the checks). */
struct MatchS
{
    int   m_kehren = 0;          ///< Kehren played
    int   m_score[2] = {};       ///< Stockpunkte
    int   m_points[6][2] = {};   ///< per Kehre
    int   m_thrown[6][2] = {};   ///< stocks thrown per Kehre and team
    int   m_kinds[3] = {};       ///< throws placed, Schüsse, the Daube moved
    int   m_resets = 0;          ///< times the Daube went back on the Mittelkreuz
    float m_overlap = 0.0f;      ///< the deepest overlap of two bodies at rest (m)
    float m_nearest = 1e9f;      ///< the nearest stock to the Daube at a Kehre's end (m)
    bool  m_valid = true;        ///< every Kehre's points were those the count gives (0 .. 4, or 0, 3, 5, 7, 9)
};

/**
 * @param[in] dir      +1 towards the far field, -1 back towards the near one
 * @param[in] scoring  how a Kehre in it is counted
 * @return the Zielfeld of a Kehre in that direction
 */
FieldS fieldFor( int dir, EisScoringE scoring = EisScoringE::OFFICIAL );

/**
 * @param[in] dir  +1 towards the far field, -1 back
 * @return where the stock leaves the hand
 */
Vector2 releasePoint( int dir );

/**
 * @param[in] b  a body
 * @param[in] f  a field
 * @return it touches the field (its ring's outline on the lines counts)
 */
bool touches( const IceBodyS &b, const FieldS &f );

/**
 * @param[in] stock  a stock
 * @param[in] daube  the Daube
 * @return the shortest distance between them (m, edge to edge; 0 touching)
 */
float gapTo( const IceBodyS &stock, const IceBodyS &daube );

/**
 * @brief One step of everything on the ice: friction, the ice's slope, collisions (mass and bounce of steel and
 *        rubber), the snow banks and the sills.
 * @param[in,out] bodies  the bodies
 * @param[in]     ice     the ice
 * @param[in]     dt      seconds
 * @param[out]    hits    the collisions, if wanted
 */
void stepIce( std::vector<IceBodyS> &bodies, const IceS &ice, float dt, std::vector<IceHitS> *hits );

/**
 * @param[in] bodies  the bodies
 * @return something still moves
 */
bool anyMoving( const std::vector<IceBodyS> &bodies );

/**
 * @brief Everything until it rests.
 * @param[in,out] bodies  the bodies
 * @param[in]     ice     the ice
 * @param[in]     step    the time step
 */
void settleIce( std::vector<IceBodyS> &bodies, const IceS &ice, float step = eisstock::LookStep );

/**
 * @brief A thrown stock as it leaves the hand.
 * @param[in] t      the throw
 * @param[in] dir    the Kehre's direction
 * @param[in] team   whose
 * @param[in] slip   the line's error (rad)
 * @return the stock
 */
IceBodyS launched( const ThrowS &t, int dir, int team, float slip = 0.0f );

/**
 * @param[in] p  the backswing 0 .. 1
 * @return the speed it gives the stock (m/s): from a short push over the field to the hardest Schuss
 */
float speedForSwing( float p );

/**
 * @param[in] v  a speed (m/s)
 * @return the backswing that gives it (the inverse of speedForSwing)
 */
float swingForSpeed( float v );

/**
 * @param[in] v  a speed (m/s)
 * @return how far a lone stock with it slides on even ice, from the Abspielstelle (m)
 */
float slideFor( float v );

/**
 * @brief A lone stock until it rests.
 * @param[in]  s     the stock
 * @param[in]  ice   the ice
 * @param[out] path  points along the way, if wanted
 * @return where it rests
 */
Vector2 runAloneIce( IceBodyS s, const IceS &ice, std::vector<Vector2> *path = nullptr );

/**
 * @brief The line and weight that bring a lone stock to rest on a point.
 * @param[in] target  the point
 * @param[in] dir     the Kehre's direction
 * @param[in] ice     the ice
 * @return the throw
 */
ThrowS solvePlace( Vector2 target, int dir, const IceS &ice );

/**
 * @brief The line that takes a lone stock through a point at a speed.
 * @param[in] target  the point
 * @param[in] speed   the release speed
 * @param[in] dir     the Kehre's direction
 * @param[in] ice     the ice
 * @return the throw
 */
ThrowS solveHit( Vector2 target, float speed, int dir, const IceS &ice );

/**
 * @brief Counts a Kehre: the team with the stock nearest the Daube scores 3, and 2 more for each further stock
 *        nearer than the other team's best (at most 9); stocks outside the field do not count; equally near best
 *        stocks give nobody a point.
 * @param[in] bodies  the bodies (the Daube among them)
 * @param[in] f       the field
 * @return the count
 */
KehreS countKehre( const std::vector<IceBodyS> &bodies, const FieldS &f );

/**
 * @brief After a throw has come to rest: stocks outside the field are dead (moved off the ice); a Daube that left
 *        the field goes back on the Mittelkreuz, a stock on the cross pushed aside for it (IER 427).
 * @param[in,out] bodies  the bodies
 * @param[in]     f       the field
 * @return the Daube was put back
 */
bool tidyField( std::vector<IceBodyS> &bodies, const FieldS &f );

/**
 * @brief Who throws next (IER 421): the team that does not lie best, until it does or has no stock left; while no
 *        stock lies in the field, or both lie equally near, the team that threw last.
 * @param[in] bodies   the bodies
 * @param[in] f        the field
 * @param[in] thrown   stocks thrown per team in this Kehre
 * @param[in] last     the team that threw last (-1 none yet)
 * @param[in] anspiel  the team that begins the Kehre
 * @return the team (-1 the Kehre is over)
 */
int nextTeam( const std::vector<IceBodyS> &bodies, const FieldS &f, const int thrown[2], int last, int anspiel );

/**
 * @brief The computer's throw: placed stocks, Schüsse and the Daube moved, each tried ahead with the execution's
 *        errors of the level, the best kept; then thrown with those errors.
 * @param[in]     bodies  the bodies
 * @param[in]     f       the field
 * @param[in]     dir     the Kehre's direction
 * @param[in]     team    the throwing team
 * @param[in]     thrown  stocks thrown per team in this Kehre
 * @param[in]     level   0 easy .. 2 the best
 * @param[in]     ice     the ice
 * @param[in,out] rng     randomness
 * @return the plan (its throw with the errors in it)
 */
PlanS planThrow( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                 int level, const IceS &ice, Rng &rng );

/**
 * @brief planThrow()'s search alone: the best throw, without the errors it is thrown with (withErrors()). It reads
 *        only what it is given, so it may run on a worker thread.
 * @param[in] bodies  the bodies
 * @param[in] f       the field
 * @param[in] dir     the Kehre's direction
 * @param[in] team    the throwing team
 * @param[in] thrown  stocks thrown per team in this Kehre
 * @param[in] level   0 easy .. 2 the best
 * @param[in] ice     the ice
 * @return the plan
 */
PlanS planSearch( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                  int level, const IceS &ice );

/**
 * @brief planSearch()'s candidates, each tried ahead, the best first (the Moar's suggestions for a player). It reads only
 *        what it is given, so it may run on a worker thread.
 * @param[in] bodies  the bodies
 * @param[in] f       the field
 * @param[in] dir     the Kehre's direction
 * @param[in] team    the throwing team
 * @param[in] thrown  stocks thrown per team in this Kehre
 * @param[in] level   the execution's errors it is judged with
 * @param[in] ice     the ice
 * @return the candidates sorted by their value
 */
std::vector<PlanS> rankPlans( const std::vector<IceBodyS> &bodies, const FieldS &f, int dir, int team, const int thrown[2],
                              int level, const IceS &ice );

/**
 * @param[in] round    the Durchgang 0 .. 3
 * @param[in] attempt  the Versuch 0 .. 5
 * @return the task (on the far field)
 */
ZielTaskS zielTask( int round, int attempt );

/**
 * @param[in] centre  the rings' middle
 * @param[in] s       a stock
 * @return the points of the innermost ring its steel ring reaches (10, 8, 6, 4, 2, else 0)
 */
int ringPoints( Vector2 centre, const IceBodyS &s );

/**
 * @brief The bodies an attempt starts with: the Daube on the Mittelkreuz, the Zielstock if the task has one.
 * @param[in] t  the task
 * @return the bodies (the Daube first)
 */
std::vector<IceBodyS> zielBodies( const ZielTaskS &t );

/**
 * @brief The points of an attempt that has come to rest.
 * @param[in] t       the task
 * @param[in] bodies  the Daube, the Zielstock if there is one, the thrown stock last
 * @return 0 .. 10
 */
int zielPoints( const ZielTaskS &t, const std::vector<IceBodyS> &bodies );

/**
 * @brief The computer's line and weight for an attempt (the best it finds, without errors).
 * @param[in] t    the task
 * @param[in] ice  the ice
 * @return the throw
 */
ThrowS planZiel( const ZielTaskS &t, const IceS &ice );

/**
 * @brief A throw with the errors of a level.
 * @param[in]     t      the intended throw
 * @param[in]     level  0 easy .. 2 the best
 * @param[in,out] rng    randomness
 * @param[in]     scale  the errors' size over the level's own (a rival's form)
 * @return the throw as it comes out of the hand
 */
ThrowS withErrors( const ThrowS &t, int level, Rng &rng, float scale = 1.0f );

/**
 * @brief A whole Mannschaftsspiel of the computer against itself (the checks).
 * @param[in] levelA  the first team's level
 * @param[in] levelB  the second's
 * @param[in] seed    randomness
 * @param[in] ice     the ice
 * @param[in] scoring how the Kehren are counted
 * @return what happened
 */
MatchS playMatch( int levelA, int levelB, unsigned seed, const IceS &ice, EisScoringE scoring = EisScoringE::OFFICIAL );

/**
 * @brief A Mannschaftsspiel of a coarse human (team 0) against the computer (team 1), without a window: the human takes the
 *        Moar's first suggestion, holds the action and lets go up to `off` early or late, and the weight snaps to the mark
 *        within the perfect window (wider with the help). Or he does nothing useful: he lets go at once.
 * @param[in] level     the computer's level and the controls' (0 beginner .. 2 pro)
 * @param[in] seed      randomness
 * @param[in] ice       the ice
 * @param[in] scoring   how the Kehren are counted
 * @param[in] idle      the human lets go at once
 * @param[in] assisted  the help is on
 * @param[in] off       how far his letting go strays from the mark at most (s; 0.15 a coarse player, 0.3 a sloppy one)
 * @return what happened
 */
MatchS playHumanMatch( int level, unsigned seed, const IceS &ice, EisScoringE scoring, bool idle, bool assisted, float off = 0.15f );

}   // namespace coldgold
