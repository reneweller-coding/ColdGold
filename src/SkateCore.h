/**
 * @file SkateCore.h
 * @brief What speed skating and short track share: the oval (two straights, two half circles, skated with left
 *        turns), the skater's stride in rhythm (the left and the right push, each a tap on a trigger or key that
 *        starts a whole push, its strength the trigger's travel, its timing against a beat that quickens with the
 *        speed, a ring closing on the next side's glyph as the cue), the physics with
 *        the air and the legs going sour, the computer's rhythm, the controls of up to two players, and the body:
 *        the deep crouch with the back near level, the long side pushes, the crossovers in the curves, the hands
 *        on the back or the arms swinging, the clap skates, the lunge at the line.
 *
 * The skater lives on track coordinates: t runs along the oval's measured line (metres, 0 at the start of the home
 * straight), d is the distance out from the inner edge. On a straight a metre of t is a metre skated; in a curve a
 * skater further out skates more metres for the same t (ovalStretch()).
 *
 * @author Rene Weller
 */
#pragma once

#include "Cheer.h"
#include "Figure.h"
#include "Input.h"
#include "MathUtil.h"
#include "Motion.h"
#include "Renderer.h"
#include "Rng.h"
#include "SnowFx.h"
#include "Tumble.h"
#include "Ui.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

// ---- The oval ----

/** @brief A skating oval, skated counter-clockwise seen from above (every curve turns left). */
struct OvalS
{
    float m_straight = 110.465f;  ///< a straight's length (m)
    float m_radius = 26.0f;       ///< the curves' inner edge (d = 0) (m)
    float m_measure = 2.5f;       ///< the line t is measured along: its distance out from the inner edge (m)
    float m_width = 8.0f;         ///< the racing width out from the inner edge (m)

    /** @return a lap along the line t is measured on (m) */
    float lap() const { return 2.0f * m_straight + 2.0f * Pi * ( m_radius + m_measure ); }
    /** @return a curve along that line (m) */
    float curve() const { return Pi * ( m_radius + m_measure ); }
};

/**
 * @return the 400 m oval: two lanes of 4 m, curves of 26 m inside; a lap is 400 m between the lanes' measured lines
 *         (half a metre in from each lane's inner edge), so an inner and an outer lap together are 800 m
 */
OvalS longOval();

/** @return the short track: 111.12 m a lap, straights of 28.85 m, the blocks on a radius of 8 m */
OvalS shortOval();

/**
 * @param[in] o  the oval
 * @param[in] t  a track coordinate
 * @return it within [0, lap)
 */
float wrapT( const OvalS &o, float t );

/**
 * @param[in] o  the oval
 * @param[in] t  a track coordinate
 * @return its part: 0 the home straight, 1 the first curve, 2 the back straight, 3 the second curve
 */
int ovalPart( const OvalS &o, float t );

/**
 * @param[in] o  the oval
 * @param[in] t  a track coordinate
 * @return it lies in a curve
 */
inline bool inCurve( const OvalS &o, float t ) { return ovalPart( o, t ) % 2 == 1; }

/**
 * @brief How far into a curve, smoothly: the crossovers begin a few metres before it and end a few after it.
 * @param[in] o       the oval
 * @param[in] t       a track coordinate
 * @param[in] before  metres before the curve the blend begins
 * @param[in] after   metres after it the blend has ended
 * @return 0 on a straight .. 1 in a curve
 */
float curveBlend( const OvalS &o, float t, float before, float after );

/**
 * @brief A point of the oval.
 * @param[in]  o    the oval
 * @param[in]  t    a track coordinate
 * @param[in]  d    the distance out from the inner edge (m)
 * @param[out] fwd  the direction of travel there (may be null)
 * @return the point on the ice (y 0)
 */
Vector3 ovalPoint( const OvalS &o, float t, float d, Vector3 *fwd = nullptr );

/**
 * @param[in] o  the oval
 * @param[in] t  a track coordinate
 * @param[in] d  the distance out from the inner edge (m)
 * @return metres skated per metre of t: 1 on a straight, more further out in a curve
 */
float ovalStretch( const OvalS &o, float t, float d );

/**
 * @param[in] o  the oval
 * @param[in] t  a track coordinate
 * @param[in] d  the distance out from the inner edge (m)
 * @return the curve's radius there (0 on a straight)
 */
float ovalRadius( const OvalS &o, float t, float d );

// ---- The controls ----

/** @brief What one skater is told to do in a frame (a player's controls, or the computer's). */
struct SkateInputS
{
    float m_pushL = 0.0f;    ///< the left push: the left trigger's travel 0..1 (a key: 1 while held)
    float m_pushR = 0.0f;    ///< the right push: the right trigger's travel 0..1
    float m_steer = 0.0f;    ///< -1 inward (left, into the curves) .. 1 outward
    bool  m_hold = false;    ///< the action held (the raw button; short track: in a curve the hand on the ice)
    bool  m_press = false;   ///< the action pressed this frame: the start, the lunge at the line
    bool  m_sprint = false;  ///< a player on the long track: the arms swing, more power, the legs tire faster
};

/** @brief Reads the players' skating controls: triggers, stick and action of up to four gamepads, or the keys. */
class SkateControls
{
public:
    /**
     * @brief This frame's controls of the players.
     * @param[in]  in       the game's controls (the first player's keys and pad together)
     * @param[in]  s        the settings (the action's button)
     * @param[in]  players  one or two
     * @param[out] out      the players' controls
     */
    void read( const InputS &in, const SettingsS &s, int players, SkateInputS out[2] );

    /**
     * @brief This frame's controls of up to four players: a gamepad each in the order of the players, the keyboard
     *        (every key, the arrows too) for the first without a pad, nothing for the rest (the computer skates them).
     * @param[in]  in       the game's controls
     * @param[in]  s        the settings (the action's button)
     * @param[in]  players  one to four
     * @param[out] out      the players' controls
     */
    void readMany( const InputS &in, const SettingsS &s, int players, SkateInputS out[4] );

    /**
     * @param[in] player  0 .. 3
     * @return the player skates with a gamepad (the hints name its triggers)
     */
    bool padOf( int player ) const { return m_pad[player] >= 0; }

    /**
     * @param[in] player  0 .. 3
     * @return the player has no device: the computer skates for him
     */
    bool computerOf( int player ) const { return m_computer[player]; }

private:
    int  m_pad[4] = { -1, -1, -1, -1 };    ///< each player's gamepad (-1: the keys)
    bool m_computer[4] = {};               ///< no pad and no keys left: the computer
    bool m_seen[4][2] = {};                ///< each pad's triggers have been seen released
    bool m_wasDown[4] = {};                ///< each player's action was held last frame
};

/**
 * @param[in] gamepad  the player has a gamepad
 * @param[in] players  how many play (two on one keyboard split it)
 * @param[in] player   which
 * @return the keys or triggers that push ("LT / RT", "A / D")
 */
std::string pushKeys( bool gamepad, int players, int player );

/**
 * @param[in] gamepad  the player has a gamepad
 * @param[in] players  how many play
 * @param[in] player   which
 * @return what steers into a curve ("Stick links", "W")
 */
std::string steerKeys( bool gamepad, int players, int player );

/**
 * @param[in] gamepad  the player has a gamepad
 * @param[in] s        the settings (the action's binding)
 * @param[in] players  how many play
 * @param[in] player   which
 * @return the action's button or key for this player
 */
std::string holdKey( bool gamepad, const SettingsS &s, int players, int player );

// ---- The skater ----

/** @brief Where a foot is in its stride. */
enum class FootE : int
{
    GLIDE = 0,   ///< on the ice under the body, carrying the weight
    DRIVE,       ///< pushing out to the side
    RECOVER,     ///< lifted, coming back under the body
    HOVER        ///< back under the body, just above the ice, ready to be set down
};

/** @brief One foot. */
struct FootS
{
    FootE   m_state = FootE::GLIDE;   ///< where in the stride
    float   m_p = 0.0f;               ///< the drive's time used (0..1)
    float   m_q = 0.0f;               ///< the recovery's progress (0..1)
    float   m_ext = 0.0f;             ///< how far out the leg has pushed (0 under the body .. 1 fully out)
    float   m_travel = 0.0f;          ///< the push's mean travel so far (its strength)
    Vector3 m_at{};                   ///< the ankle now (the skater's level frame: x left, y up, z forward)
    Vector3 m_from{};                 ///< where its recovery began
    float   m_clap = 0.0f;            ///< the clap skate's heel lifted off the blade (0..1)
};

/** @brief The stride: two feet pushing in turn. */
struct StrideS
{
    FootS m_foot[2];                  ///< 0 left, 1 right
    int   m_last = -1;                ///< the foot that pushed last (-1 none yet)
    float m_since = 9.0f;             ///< seconds since the last push began
    float m_beat = 0.9f;              ///< the beat when it began (s)
    float m_drive = 0.36f;            ///< its drive's length (s)
    float m_quality = 1.0f;           ///< the last push's timing as a share of its power
    int   m_timing = 0;               ///< the last push: -2 slipped, -1 early, 0 on the beat, 1 late, 2 the same foot
    float m_flash = -1.0f;            ///< seconds since a push was tried (the HUD's word)
    float m_flow = 0.0f;              ///< pushes on the beat in a row lift it (0..1)
    float m_hold = 0.0f;              ///< how well the curve is held: the crossovers' rhythm (0..1)
    float m_slip = -1.0f;             ///< seconds since a blade slipped (-1: none)
    bool  m_armed[2] = { true, true };   ///< each trigger has come back since its last push
    float m_window = 0.14f;           ///< how near the beat a push counts as on it (share of the beat)
    int   m_pushes = 0;               ///< pushes in the race
    int   m_onBeat = 0;               ///< ... of them on the beat
    bool  m_tap = false;              ///< a player: a press starts a whole push that runs its length by itself
    float m_peak = 0.0f;              ///< tap: the trigger's deepest travel in the push's first tenth of a second
    float m_force = 1.0f;             ///< tap: the push's strength (0.45 .. 1)
    float m_err = 0.0f;               ///< the last push's timing against the beat (share of the beat; + late)
    bool  m_perfect = false;          ///< the last push was well within the window
    int   m_misses = 0;               ///< beats gone by without a push in the race (a slow skater loses rhythm)
};

/** @brief How a skater is posed. */
enum class StanceE : int
{
    STAND = 0,   ///< upright, waiting
    START,       ///< at the line, crouched for the start
    SKATE,       ///< racing
    COAST,       ///< after the line: up, gliding out
    CHEER,       ///< arms up
    FALL         ///< down, sliding
};

/** @brief A skater's moments beyond the race (kept apart: a copy of the skater, a recorded moment, shares them). */
struct SkaterFeelS
{
    Tumble m_fall;           ///< a real fall: on the side, sliding out into the padding, up again (Tumble.h)
    float  m_ice = 0.0f;     ///< ... the ice's height (its surface)
    float  m_from = -1e9f;   ///< ... when it began (the pose's clock)
    Cheer  m_cheer;          ///< the feelings after the race (Cheer.h)
};

/** @brief A skater: on the oval, the stride, the legs' reserve, the body. */
struct SkaterS
{
    // Who.
    std::string m_name;                  ///< shown name
    std::string m_nation;                ///< three letters ("" for the players)
    int         m_human = -1;            ///< the player (0, 1), -1 the computer
    int         m_body = 0;              ///< 0 male, 1 female
    Color       m_suitA = { 30, 90, 200, 255 };     ///< suit, main
    Color       m_suitB = { 240, 240, 245, 255 };   ///< suit, stripes
    Color       m_suitC = { 20, 40, 110, 255 };     ///< suit, legs
    float       m_level = 1.0f;          ///< computer: its strength (1 the best)
    bool        m_short = false;         ///< a short track skater (helmet, the hand on the ice)

    // On the oval.
    float m_t0 = 0.0f;                   ///< where it started (track coordinate)
    float m_p = 0.0f;                    ///< metres of t since the start
    float m_d = 0.5f;                    ///< distance out from the inner edge (m)
    float m_dVel = 0.0f;                 ///< ... its rate (m/s)
    float m_v = 0.0f;                    ///< speed (m/s)
    float m_dist = 0.0f;                 ///< metres skated
    float m_finish = -1.0f;              ///< the time over the line (s; below 0: not yet)
    bool  m_out = false;                 ///< disqualified or fallen out
    int   m_lane = 0;                    ///< pairs: 0 the inner lane, 1 the outer one

    // The legs.
    StrideS m_stride;                    ///< the pushes
    float m_powerMax = 1000.0f;          ///< the power of full pushes on the beat (W)
    float m_cp = 760.0f;                 ///< the power that can be held for long (W)
    float m_reserveMax = 20000.0f;       ///< the work above it the legs have (J)
    float m_reserve = 20000.0f;          ///< ... left
    float m_powerAvg = 0.0f;             ///< the power of the last seconds (W)
    bool  m_sour = false;                ///< the legs have gone sour
    float m_dragK = 0.29f;               ///< the air and the ice: k of k v^2 with the hands on the back
    float m_mass = 75.0f;                ///< kg
    float m_draft = 0.0f;                ///< 0..1 in another's slipstream

    // The body's state.
    StanceE m_stance = StanceE::STAND;   ///< how it is posed
    float m_stanceTime = 0.0f;           ///< seconds in it
    bool  m_back = true;                 ///< the hands on the back
    float m_backBlend = 1.0f;            ///< ... smoothly (1 on the back, 0 swinging)
    bool  m_hand = false;                ///< short track: the left hand on the ice
    float m_handBlend = 0.0f;            ///< ... smoothly
    float m_curve = 0.0f;                ///< in a curve (0..1, smoothly)
    float m_roll = 0.0f;                 ///< the lean into the curve (rad)
    float m_lunge = -1.0f;               ///< seconds into the lunge at the line (-1 none)
    float m_bob = 0.0f;                  ///< the body's rise and fall with the stride
    float m_swing = 0.0f;                ///< the arms' swing (-1 the left arm back .. 1 the right arm back)
    float m_headYaw = 0.0f;              ///< the head turned (rad, + left)

    // Pose (for drawing).
    std::vector<Matrix> m_bones;         ///< skin matrices
    Matrix m_world = MatrixIdentity();   ///< body to world
    Matrix m_blade[2] = { MatrixIdentity(), MatrixIdentity() };   ///< the blades (body space)
    Matrix m_hoodAt = MatrixIdentity();  ///< the hood or helmet (body space)
    Matrix m_glassesAt = MatrixIdentity();   ///< the glasses (body space)
    Vector3 m_pos{};                     ///< on the ice (world)
    Vector3 m_fwd{ 1.0f, 0.0f, 0.0f };   ///< heading (world)
    float m_poseAge = 1.0f;              ///< seconds since posed (far skaters are posed less often)
    std::shared_ptr<SkaterFeelS> m_feel; ///< a real fall, the feelings after the race (made when needed)
    float m_feelT = -1.0f;               ///< the feelings after the race: seconds since they began (below 0: none; the
                                         ///< CHEER stance shows a win's by itself)
    int   m_feelKind = 0;                ///< ... what the race was worth (CheerResultE)
    std::shared_ptr<Motion> m_motion;    ///< the motion layer's springs (made at the first pose; a copy of the
                                         ///< skater, a recorded moment, shares them and is drawn, not posed)
    float m_aiJitter = 0.0f;             ///< computer: its next push's error against the beat (share of the beat)
    float m_aiEffort = 0.85f;            ///< computer: how hard it pushes now (0..1)
    float m_pull = 1.0f;                 ///< player: how hard a curve pulls outwards (the difficulty: easier below 1)
    float m_spray = -1.0f;               ///< seconds since the blades threw up ice (a slip, a block, a fall; -1 none)
    float m_chips = -1.0f;               ///< seconds since a push threw up ice at speed (-1 none)
    int   m_chipFoot = 0;                ///< ... from which blade
    float m_cruise = 1.0f;               ///< player: a push's share of the full power without the sprint (the pace)
    bool  m_sprint = false;              ///< player: sprinting now (the arms swing, the legs tire faster)
    bool  m_autoLunge = false;           ///< player: the lunge at the line happens by itself (the easy level)
    float m_dLine = 0.5f;                ///< player in a pack: the line he held on the last straight (a curve carries him out from it)
    float m_sway = 0.0f;                 ///< the weight shifting side to side with the strokes (-1 left .. 1 right; the camera)
    int   m_team = 0;                    ///< team pursuit: its team (the draft, the contact and the lead change are within a team)
    float m_goal = -1.0f;                ///< its own finish (metres of t since its start), below 0 the race's
    float m_boost = 0.0f;                ///< seconds left of a well-timed overtake's extra push
    float m_leadSwing = -1.0f;           ///< team pursuit: seconds since it swung out of the lead (-1: in the line)
};

/**
 * @brief A computer or player skater's engine for a field.
 * @param[in,out] s       the skater
 * @param[in]     female  a woman
 * @param[in]     level   its strength (1 the best of the computer's)
 */
void setEngine( SkaterS &s, bool female, float level );

/**
 * @param[in] v      speed (m/s)
 * @param[in] curve  in a curve (0..1): the crossovers' quicker beat
 * @return the time a stride should take (s): quicker at speed
 */
float strideBeat( float v, float curve );

/**
 * @brief The stride for a step: a new push when a trigger comes down (its timing against the beat decides its
 *        power), the drive while it is held (its travel the force), the recovery, the feet set down.
 * @param[in,out] s      the skater
 * @param[in]     in     its controls
 * @param[in]     curve  in a curve (0..1)
 * @param[in]     dt     seconds
 * @return the work the legs did in the step (J)
 */
float strideStep( SkaterS &s, const SkateInputS &in, float curve, float dt );

/**
 * @brief The speed for a step: the push's work, the air (less in a slipstream; the arms swinging catch more of it)
 *        and the ice; the legs' reserve going down above the power they can hold, back up below it.
 * @param[in,out] s     the skater
 * @param[in]     work  the legs' work in the step (J)
 * @param[in]     dt    seconds
 */
void skateMove( SkaterS &s, float work, float dt );

/**
 * @brief The ice of the venue the race is on: harder, colder and thinner air is faster (SkateSites.h works it out from
 *        the hall and the altitude), softer natural ice slower. It divides the air's and the ice's drag of every skater
 *        until it is set again; the checks and the venues without one run on 1.
 * @param[in] pace  1 plain, above 1 faster
 */
void setIcePace( float pace );

/** @return the ice pace set (setIcePace()) */
float icePace();

/**
 * @brief The computer's rhythm: pushes on the beat (a little off now and then), as hard as told.
 * @param[in,out] s       the skater (its next error is drawn)
 * @param[in]     effort  how hard (0..1)
 * @param[in]     curve   in a curve (0..1)
 * @param[in]     spread  its timing's spread (share of the beat)
 * @param[in,out] rng     randomness
 * @param[out]    out     its triggers (steer, hold and press are left as they are)
 */
void autoStride( SkaterS &s, float effort, float curve, float spread, Rng &rng, SkateInputS &out );

/**
 * @brief A new race: on the line, still, the legs fresh.
 * @param[in,out] s  the skater
 */
void resetSkater( SkaterS &s );

/**
 * @param[in] o  the oval
 * @param[in] s  a skater
 * @return its track coordinate now
 */
inline float trackOf( const OvalS &o, const SkaterS &s ) { return wrapT( o, s.m_t0 + s.m_p ); }

/**
 * @brief Moves a skater along the oval at its speed: further out in a curve, the same speed covers less of t.
 * @param[in,out] s   the skater
 * @param[in]     o   the oval
 * @param[in]     dt  seconds
 */
void advanceOnOval( SkaterS &s, const OvalS &o, float dt );

/**
 * @brief A player's sideways speed: on a straight the stick moves the skater across (where the race allows it); in a
 *        curve the pull outwards is held by the stick into the curve, as well as the crossovers' rhythm grips (and
 *        on short track the hand on the ice).
 * @param[in] s       the skater
 * @param[in] o       the oval
 * @param[in] steer   the stick (-1 inward .. 1 outward)
 * @param[in] across  on a straight the stick moves it across (the pack; not in a pair's lanes)
 * @return the sideways speed it wants (m/s, + outward)
 */
float steerLateral( const SkaterS &s, const OvalS &o, float steer, bool across );

/**
 * @brief What the action held does to the body's physics: the hands on the back on the straights, on short track the
 *        hand on the ice in a curve (updateBody() does this too; without drawing call this instead).
 * @param[in,out] s     the skater
 * @param[in]     o     the oval
 * @param[in]     hold  the action held
 * @param[in]     dt    seconds
 */
void updateHold( SkaterS &s, const OvalS &o, bool hold, float dt );

/**
 * @brief The body's state from the skater's place and controls: where on the ice and heading where, how far into a
 *        curve, the lean into it, the arms on the back or swinging, the hand on the ice, the stride's bob.
 * @param[in,out] s     the skater
 * @param[in]     o     the oval
 * @param[in]     hold  the action held (the hands on the back; short track, in a curve: the hand on the ice)
 * @param[in]     dt    seconds
 */
void updateBody( SkaterS &s, const OvalS &o, bool hold, float dt );

// ---- The body ----

/** @brief The skates and the glasses. */
struct SkateMeshesS
{
    Mesh m_blade = {};     ///< a long track clap skate's blade and tube (the ankle's foot point at the origin)
    Mesh m_short = {};     ///< a short track blade, high on its holder, set to the left
    Mesh m_glasses = {};   ///< wrap-around glasses
    Mesh m_block = {};     ///< a rubber block of the curves (and of the warm-up lane)

    /** @brief Builds them. */
    void build();
    /** @brief Frees them. */
    void unload();
};

/**
 * @brief Poses a skater from its stride, its stance, the curve and the lean.
 * @param[in]     figure  the bodies
 * @param[in,out] s       the skater (bones, blades, hood and world matrix are written)
 * @param[in]     clock   seconds (the idle clip)
 */
void poseSkater( const Figure &figure, SkaterS &s, float clock );

/**
 * @brief Moves the feet's animation on (the ankles' places in the skater's level frame).
 * @param[in,out] s   the skater
 * @param[in]     dt  seconds
 */
void animateFeet( SkaterS &s, float dt );

/**
 * @brief Draws a posed skater.
 * @param[in,out] r       the renderer
 * @param[in]     figure  the bodies
 * @param[in]     s       the skater
 * @param[in]     meshes  skates and glasses
 */
void drawSkater( Renderer &r, const Figure &figure, const SkaterS &s, const SkateMeshesS &meshes );

/**
 * @brief A skater between two recorded moments (the photo finish's slow replay): its place and its pose blended entry
 *        by entry (the moments are a few milliseconds apart: no need for more), the rest of its state the earlier one's.
 * @param[in] a  the earlier moment
 * @param[in] b  the later one
 * @param[in] f  0 a .. 1 b
 * @return the skater in between
 */
SkaterS blendSkater( const SkaterS &a, const SkaterS &b, float f );

/**
 * @brief Ice chips thrown up by the blades: a slipped push, a block hit, a skater sliding on the ice (inside the 3D
 *        pass, after the scene).
 * @param[in] camera  the view
 * @param[in] s       the skater
 * @param[in] sunDir  towards the sun (normalized)
 */
void drawIceSpray( const Camera3D &camera, const SkaterS &s, Vector3 sunDir );

/**
 * @brief A skater's marks on the ice (SnowFx): the fine white scratch behind each blade on the ice, a push's shavings
 *        with a glint and a puff of frost, and at the end of the glide out the shavings of the stop (call once a frame).
 * @param[in,out] fx       the sport's thrown ice
 * @param[in]     s        the skater
 * @param[in]     who      which skater (0 .. 3: a scratch for each blade)
 * @param[in,out] stopped  this skater's stop has thrown its shavings
 */
void iceMarks( SnowFx &fx, const SkaterS &s, int who, bool &stopped );

/**
 * @brief Where a skater's leading blade tip is, ahead of its place on the ice (the lunge throws it forward).
 * @param[in] s  the skater
 * @return metres ahead of the body
 */
float bladeLead( const SkaterS &s );

/** @brief A simulated player's fingers (the checks): when the next tap comes. */
struct TapPilotS
{
    float m_error = 0.1f;   ///< how far off the beat a tap comes (s, either way)
    float m_miss = 0.0f;    ///< the chance of missing a beat (above 1: he never taps)
    float m_delay = 0.0f;   ///< seconds after the last push that the next tap comes
    int   m_seen = -1;      ///< pushes seen so far
    int   m_side = 0;       ///< the side being tapped
    float m_down = -1.0f;   ///< seconds the key has been down (-1: up)
};

/**
 * @brief The simulated player's controls for a step: a tap each time the beat's moment (and his error) has come, on the
 *        side after the last one.
 * @param[in]     s      the skater
 * @param[in,out] p      the fingers
 * @param[in,out] rng    randomness
 * @param[in]     curve  in a curve (0..1)
 * @param[in]     sprint hold the sprint
 * @param[in]     dt     seconds
 * @param[out]    out    the controls
 */
void tapPilot( const SkaterS &s, TapPilotS &p, Rng &rng, float curve, bool sprint, float dt, SkateInputS &out );

/**
 * @brief The suit colours of a nation (the players: their look).
 * @param[in]     nation  three letters
 * @param[in,out] s       the skater
 */
void nationSuit( const std::string &nation, SkaterS &s );

/**
 * @param[in] foot     0 the left side, 1 the right
 * @param[in] gamepad  the player has a gamepad
 * @param[in] players  how many play
 * @param[in] player   which
 * @return what taps that side ("LT", "A", an arrow)
 */
std::string sideName( int foot, bool gamepad, int players, int player );

/**
 * @brief The HUD's stroke cue, as the slalom's ring: the two sides' glyphs with the next one lit and a ring closing
 *        onto it, green while a tap would be on the beat, the word on the last push above it.
 * @param[in] ui       text
 * @param[in] s        the skater
 * @param[in] curve    in a curve (0..1)
 * @param[in] cx       the middle
 * @param[in] y        top
 * @param[in] k        pixels per design pixel
 * @param[in] gamepad  name the triggers (else the keys)
 * @param[in] players  how many play (the keys)
 * @param[in] player   which
 * @param[in] wide     a bad rhythm has carried the skater wide (0 no .. 1 very)
 */
void drawStrokeCue( const Ui &ui, const SkaterS &s, float curve, float cx, float y, float k, bool gamepad, int players, int player, float wide );

}   // namespace coldgold
