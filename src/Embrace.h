/**
 * @file Embrace.h
 * @brief Two athletes together after a run ("Umarmung, Abklatschen, Handschlag"): team mates hugging at the finish,
 *        slapping a high five, standing arm in arm on the podium, and the rivals' handshake after a duel - the hands
 *        reaching the partner's real body (its back, its shoulders, its hand), wherever the sport has the two stand.
 *
 * Each gesture is a posture of one body (BodyPlan.h) built from where the partner stands: the sport gives the
 * partner's figure frame in the athlete's own (both the same size or not, turned any way), and the hands go to points on
 * the partner - over its shoulders or round its back for a hug, onto the far shoulder or the hip for arm in arm, to the
 * meeting point between the two shoulders for a high five or a handshake. The two of a pair take the two roles (in a
 * hug one's arms go over, the other's under; in a handshake the one lays his free hand on the other's arm), so their
 * arms never pass through each other, and as both reckon the meeting points from the same two shoulders, their hands
 * meet. Everything is a function of the seconds since the start, so a replay shows the same.
 *
 * A sport hooks it in like a cheer: it brings the two to their places (gapOf() apart, facing each other or side by side),
 * start() for each with its role, pose() over its own pose every frame with the partner's frame, carry() for what the
 * hands hold. A posture made of several (two neighbours on a podium step) is built with armTo() and trunkTo().
 *
 * @author Rene Weller
 */
#pragma once

#include "BodyPlan.h"
#include "Motion.h"
#include "Skin.h"

#include <raylib.h>

#include <vector>

namespace coldgold
{

/** @brief A gesture of two. */
enum class EmbraceE
{
    HUG,         ///< face to face, the arms round each other (role 0 over the shoulders, role 1 round the back), patting
    HIGH_FIVE,   ///< a hand slapped against the partner's high over the heads (the hand on the partner's side; face
                 ///< to face the right one)
    HANDSHAKE,   ///< face to face, the right hands shaken (role 0 lays the left one on the partner's arm)
    SHOULDERS    ///< side by side, an arm round the partner (role 0 on its far shoulder, role 1 round its waist)
};

/** @brief One athlete's part in a gesture of two. */
class Embrace
{
public:
    /**
     * @brief Starts a gesture.
     * @param[in] kind    what
     * @param[in] role    0 or 1 (the two of a pair take one each)
     * @param[in] length  seconds until it is let go (the arms then go back to the sport's within half a second)
     */
    void start( EmbraceE kind, int role, float length );

    /** @brief Ends it (the next run). */
    void stop() { m_on = false; }

    /** @return a gesture is shown */
    bool on() const { return m_on; }

    /** @return what it is */
    EmbraceE kind() const { return m_kind; }

    /** @return its seconds until let go */
    float length() const { return m_length; }

    /**
     * @brief Poses the gesture over the sport's pose (the upper body; the legs stay the sport's).
     * @param[in]     m        the body
     * @param[in]     t        seconds since start() (a replay gives its own)
     * @param[in]     partner  the partner's figure frame in this one's (its model matrix times the inverse of this
     *                         one's: MatrixMultiply( partnerWorld, MatrixInvert( ownWorld ) ))
     * @param[in,out] P        in: the sport's pose; out: the gesture's
     */
    void pose( const SkinModel &m, float t, const Matrix &partner, std::vector<Transform> &P );

    /**
     * @brief Moves a thing the sport hung on a bone of its pose to that bone in the gesture's.
     * @param[in] thing  its matrix (the figure's frame) on the sport's pose
     * @param[in] bone   the bone
     * @return its matrix on the gesture's pose
     */
    Matrix carry( const Matrix &thing, int bone ) const;

    /**
     * @brief carry() for a point.
     * @param[in] p     a point on the sport's pose
     * @param[in] bone  the bone
     * @return where it is on the gesture's pose
     */
    Vector3 carry( Vector3 p, int bone ) const;

    /**
     * @brief Tells the motion layer: the head's own look and the hands are the gesture's.
     * @param[in,out] cue  the sport's cue
     */
    void cue( MotionCueS &cue ) const;

    /**
     * @brief How far apart the two stand for a gesture (their middles, m).
     * @param[in] kind  the gesture
     * @return the gap
     */
    static float gapOf( EmbraceE kind );

    /**
     * @param[in] kind  the gesture
     * @return when the hands meet (s after the start; a slap's moment)
     */
    static float contactAt( EmbraceE kind );

    /**
     * @brief How far the gesture has taken over from the sport's posture.
     * @param[in] kind    the gesture
     * @param[in] t       seconds since the start
     * @param[in] length  seconds until let go
     * @return 0 the sport's .. 1 the gesture's
     */
    static float weightAt( EmbraceE kind, float t, float length );

    /**
     * @brief The whole posture of a gesture (the arms and the upper body).
     * @param[in] kind     the gesture
     * @param[in] role     0 or 1
     * @param[in] t        seconds since the start
     * @param[in] length   seconds until let go
     * @param[in] partner  the partner's figure frame in this one's
     * @return the posture (what the gesture does not use stands as standingPlan())
     */
    static BodyPlanS planOf( EmbraceE kind, int role, float t, float length, const Matrix &partner );

    /**
     * @brief One arm's part in a gesture, over a posture (the arm blends from the posture's to the gesture's).
     * @param[in,out] p        the posture
     * @param[in]     s        the arm: 0 left, 1 right
     * @param[in]     kind     the gesture
     * @param[in]     role     0 or 1
     * @param[in]     t        seconds since the start
     * @param[in]     length   seconds until let go
     * @param[in]     partner  the partner's figure frame in this one's
     */
    static void armTo( BodyPlanS &p, int s, EmbraceE kind, int role, float t, float length, const Matrix &partner );

    /**
     * @brief The upper body's part in a gesture (turned and leaning to the partner, the head beside his in a hug).
     * @param[in,out] p        the posture
     * @param[in]     kind     the gesture
     * @param[in]     role     0 or 1
     * @param[in]     t        seconds since the start
     * @param[in]     length   seconds until let go
     * @param[in]     partner  the partner's figure frame in this one's
     * @param[in]     share    how much of it (two neighbours: half each)
     */
    static void trunkTo( BodyPlanS &p, EmbraceE kind, int role, float t, float length, const Matrix &partner,
                         float share = 1.0f );

    /**
     * @brief The arm a gesture uses alone (a high five, arm in arm: the one on the partner's side; a handshake: the
     *        right one).
     * @param[in] kind     the gesture
     * @param[in] partner  the partner's figure frame in this one's
     * @return 0 left, 1 right (a hug: both, 1 is returned)
     */
    static int armOf( EmbraceE kind, const Matrix &partner );

    /**
     * @brief Opens a hand flat (the fingers and the thumb as in the T-pose against the hand): a hand held up for a
     *        high five, a wave.
     * @param[in]     m  the body
     * @param[in,out] P  the pose
     * @param[in]     s  the hand: 0 left, 1 right
     * @param[in]     w  0 as it is .. 1 flat
     */
    static void openHand( const SkinModel &m, std::vector<Transform> &P, int s, float w );

private:
    bool                   m_on = false;              ///< shown
    EmbraceE               m_kind = EmbraceE::HUG;    ///< what
    int                    m_role = 0;                ///< which part
    float                  m_length = 2.0f;           ///< seconds until let go
    std::vector<Transform> m_from;                    ///< the sport's pose this frame
    std::vector<Transform> m_to;                      ///< the gesture's
};

}   // namespace coldgold
