/**
 * @file Cheer.h
 * @brief Feelings after a run ("Gefuehle nach dem Lauf"), shared by the sports: a small library of celebrations and
 *        reactions posed on the skeleton - both arms up, a fist pumped, a hop for joy, the fingers to the sky, the hands
 *        on the helmet in disbelief, clapping and waving to the crowd; the head down, a shrug, a pole tapped on the snow;
 *        looking up at the scoreboard while waiting for the score - picked by the result with some variety and played
 *        as a short sequence (the last one held).
 *
 * The upper body is posed from BodyPlan.h, or - for the reactions the motion library has a clip of (anim_library3:
 * Cheer_*, Clap_Loop, Wave_*, Shrug, Sad_HeadDown) - taken from that clip, mirrored for the left hand; the legs stay
 * where the sport has them (the skis, the board, the blades planted where they stood): the hips only sink into the
 * knees for a bounce or rise off the snow for a hop (a clip's own sinking and rising give them). Everything is a
 * function of the seconds since the reaction began, so a replay shows the same.
 *
 * A sport hooks it in like the fall: start() at the finish (with the result), pose() over its own pose with the
 * seconds since then, the things on the body moved with carry(), the motion layer told with cue().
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

/** @brief What the run was worth to the athlete. */
enum class CheerResultE
{
    WIN,      ///< the best of all (a win, the lead)
    RECORD,   ///< a record (the hill's, the course's, a best ever)
    PODIUM,   ///< a medal's place, a strong run
    GOOD,     ///< a decent run, a personal best
    POOR,     ///< a disappointment
    WAIT      ///< the score is not out yet: looking up at the board
};

/** @brief One reaction of the library. */
enum class CheerKindE
{
    ARMS_UP,      ///< both arms up in a V, bouncing on the knees, shouting
    FIST_PUMP,    ///< a fist pumped down hard, three times
    HOP,          ///< a hop for joy, the arms up
    SKY,          ///< both fists high to the sky, the head back
    HELMET_JOY,   ///< the hands on the helmet in disbelief, then up
    CLAP,         ///< clapping to the crowd
    WAVE,         ///< waving to the crowd
    HEAD_DOWN,    ///< the head down, the hands on the hips
    HELMET_SAD,   ///< the hands on the helmet, the head shaking slowly
    SHRUG,        ///< the shoulders up, the palms open
    POLE_TAP,     ///< a pole tapped on the snow, the head down
    BOARD         ///< looking up at the scoreboard, the hands on the hips
};

/**
 * @brief A pole in a fist turned past the head: a reaction turns the hand, and the pole fixed in it could go through the
 *        neck or the helmet.
 * @param[in] pole  the pole's matrix (its shaft along its own y, the grip at its origin; the figure's frame)
 * @param[in] tip   1 the tip lies along +y, -1 along -y
 * @param[in] head  the head's middle (the figure's frame)
 * @param[in] left  the left hand's pole (a shaft right through the head goes to that side)
 * @return the matrix, turned about the grip so that the shaft passes the head
 */
Matrix polePastHead( const Matrix &pole, float tip, Vector3 head, bool left );

/** @brief The reactions after a run, for one athlete. */
class Cheer
{
public:
    /**
     * @brief Starts a reaction.
     * @param[in] result  what the run was worth
     * @param[in] seed    the variety (the same seed, the same reaction)
     * @param[in] poles   the hands hold poles (a pole tap is possible)
     * @param[in] wait    seconds of looking up at the board first (0: at once)
     * @param[in] seated  on a bench (the kiss and cry): the upper body only, no bounce and no hop
     */
    void start( CheerResultE result, unsigned seed, bool poles, float wait = 0.0f, bool seated = false );

    /** @brief Ends it (the next run). */
    void stop() { m_on = false; }

    /** @return a reaction is shown */
    bool on() const { return m_on; }

    /** @return what the run was worth */
    CheerResultE result() const { return m_result; }

    /**
     * @brief Poses the reaction over the sport's pose.
     * @param[in]     m  the body
     * @param[in]     t  seconds since start() (a replay gives its own)
     * @param[in,out] P  in: the sport's pose (its legs and its gear stay); out: the reaction's
     */
    void pose( const SkinModel &m, float t, std::vector<Transform> &P );

    /**
     * @brief Moves a thing the sport hung on a bone of its pose to that bone in the reaction's.
     * @param[in] thing  its matrix (the figure's frame) on the sport's pose
     * @param[in] bone   the bone
     * @return its matrix on the reaction's pose
     */
    Matrix carry( const Matrix &thing, int bone ) const;

    /**
     * @brief Tells the motion layer: the feet free during a hop, the head's swing calm.
     * @param[in,out] cue  the sport's cue
     */
    void cue( MotionCueS &cue ) const;

    /**
     * @brief The posture of a reaction at a moment (the library itself; the checks look at it).
     * @param[in] kind  the reaction
     * @param[in] t     seconds into it
     * @param[in] side  the arm that waves, pumps or taps: 1 the right, -1 the left
     * @param[out] drop  how far the hips sink (m; below 0: they rise)
     * @param[out] hop   how far the feet leave the snow (m)
     * @return the upper body's posture
     */
    static BodyPlanS planOf( CheerKindE kind, float t, float side, float &drop, float &hop );

    /** @brief How many reactions the library has. */
    static constexpr int Kinds = 12;

private:
    bool                   m_on = false;                    ///< shown
    CheerResultE           m_result = CheerResultE::GOOD;   ///< what the run was worth
    CheerKindE             m_seq[3] = {};                   ///< the sequence ...
    float                  m_len[3] = {};                   ///< ... each one's seconds (the last is held)
    int                    m_count = 0;                     ///< ... how many
    float                  m_side = 1.0f;                   ///< the arm that waves (1 right, -1 left)
    unsigned               m_var = 0;                       ///< which of a reaction's clips (a wave has four)
    float                  m_hop = 0.0f;                    ///< this frame's hop (m)
    bool                   m_seated = false;                ///< on a bench: the hips and the legs stay
    std::vector<Transform> m_from;                          ///< the sport's pose this frame
    std::vector<Transform> m_to;                            ///< the reaction's

    /**
     * @brief One reaction of the sequence at a moment, on the sport's pose.
     * @param[in]  m     the body
     * @param[in]  i     its place in the sequence
     * @param[in]  t     seconds into it (it may run on past its length: the last is held)
     * @param[out] out   the sport's pose (m_from) with the reaction's upper body and the hips' sinking
     * @param[out] hop   how far the feet left the snow (m)
     */
    void reaction( const SkinModel &m, int i, float t, std::vector<Transform> &out, float &hop ) const;
};

}   // namespace coldgold
