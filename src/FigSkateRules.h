/**
 * @file FigSkateRules.h
 * @brief Figure skating's rules without a window: the elements (six jumps from the single to the quadruple, jump
 *        combinations, four spins, the step sequence, the choreographic sequence) and their base values, the
 *        programmes (the short programme, the free skating, the party's short "Kuer-Haeppchen") and their slots, the
 *        music's beat grid, the timeline of rings a programme lays on that grid, the performer that turns the player's
 *        presses into what the elements showed, the simulated hands of the computer skaters, and the judges: grade of
 *        execution (-5 .. +5) from nine judges with the highest and the lowest struck, three programme components, the
 *        falls' deduction.
 *
 * How the elements are skated (every input is timing, none is mashing):
 *  - **Jump:** the action is pressed and held while the take-off ring closes (the skater sinks into the take-off
 *    knee) and let go as it closes: the take-off. The rotations happen by themselves; the landing's ring closes as the
 *    blade comes down: a press then is the landing (clean, a step-out, two feet, or a fall when it is missed). The
 *    more rotations, the smaller the windows. A combination: the second jump's take-off ring follows the landing at
 *    once (keep the landing's press held and let go on it).
 *  - **Spin:** press and hold the action on the entry ring; while it is held the spin's rhythm runs on the beat, left
 *    and right in turn (the stick, the keys or the triggers) keeping its speed and its centre; the second button on a
 *    change ring changes the position; let go on the exit ring.
 *  - **Step sequence:** left and right on the beat with the music's accents (a double on the last beat of a phrase),
 *    a combo meter counts the taps in a row.
 *  - **Choreographic sequence:** a spiral (hold, let go on the ring), steps on the beat, a spread eagle (hold, let go).
 *  - **Closing pose:** a press on the last beat.
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "Rng.h"

#include <string>
#include <vector>

namespace coldgold
{

// ---- The elements ----

/** @brief The six jumps, by base value (toe jumps vault off the toe pick, edge jumps off the edge). */
enum class FsJumpE : int
{
    TOE = 0,       ///< toe loop: right back outside edge, left toe pick
    SALCHOW = 1,   ///< Salchow: left back inside edge
    LOOP = 2,      ///< loop (Rittberger): right back outside edge
    FLIP = 3,      ///< flip: left back inside edge, right toe pick
    LUTZ = 4,      ///< Lutz: left back outside edge, right toe pick
    AXEL = 5       ///< Axel: forward off the left outside edge, half a turn more
};

constexpr int FsJumpKinds = 6;   ///< how many jumps there are

/** @brief One jump: what and how often round. */
struct FsJumpS
{
    FsJumpE m_kind = FsJumpE::TOE;   ///< the jump
    int     m_turns = 3;             ///< 1 single .. 4 quadruple (an Axel's half turn more is in its kind)
};

/** @brief The spins. */
enum class FsSpinE : int
{
    UPRIGHT = 0,   ///< upright, the free leg crossed, at the end the arms over the head
    SIT = 1,       ///< the skating knee bent deep, the free leg forward
    CAMEL = 2,     ///< torso and free leg level, like a scale
    COMBO = 3      ///< camel, sit and upright one after the other
};

constexpr int FsSpinKinds = 4;   ///< how many spins there are

/** @brief The kinds of element. */
enum class FsElemE : int
{
    JUMP = 0,     ///< a solo jump
    COMBO = 1,    ///< a jump combination (two jumps)
    SPIN = 2,     ///< a spin
    STEPS = 3,    ///< the step sequence
    CHOREO = 4    ///< the choreographic sequence
};

/** @brief One element of a programme. */
struct FsElementS
{
    FsElemE m_kind = FsElemE::JUMP;   ///< what kind
    FsJumpS m_jump[2];                ///< a jump (the first), a combination (both)
    FsSpinE m_spin = FsSpinE::UPRIGHT;   ///< a spin
};

/** @brief The segments of a competition. */
enum class FsSegmentE : int
{
    SHORT = 0,   ///< the short programme: six elements
    FREE = 1,    ///< the free skating: nine elements
    SNACK = 2    ///< the party evening's "Kuer-Haeppchen": three elements in about forty seconds
};

/** @brief What a slot of a programme takes. */
enum class FsSlotE : int
{
    JUMP = 0,     ///< any solo jump
    AXEL = 1,     ///< an Axel
    SOLO = 2,     ///< a solo jump that is no Axel
    COMBO = 3,    ///< a jump combination
    SPIN = 4,     ///< a spin in one position
    SPINCOMBO = 5,   ///< the combination spin
    STEPS = 6,    ///< the step sequence
    CHOREO = 7    ///< the choreographic sequence
};

/**
 * @param[in] j  a jump
 * @return its base value (points)
 */
float jumpBase( const FsJumpS &j );

/**
 * @param[in] s      a spin
 * @param[in] level  its level 1 .. 4 (0: the base level "B")
 * @return its base value
 */
float spinBase( FsSpinE s, int level );

/**
 * @param[in] level  the step sequence's level 1 .. 4 (0: "B")
 * @return its base value
 */
float stepsBase( int level );

/** @return the choreographic sequence's base value (fixed) */
float choreoBase();

/**
 * @param[in] e  an element
 * @return its base value as planned (spins and steps at level 4)
 */
float plannedBase( const FsElementS &e );

/**
 * @param[in] j  a jump
 * @return its short code ("3Lz", "2A")
 */
std::string jumpCode( const FsJumpS &j );

/**
 * @param[in] e      an element
 * @param[in] level  spins and steps: the level reached (-1: none yet, as planned)
 * @return its code ("3Lz+3T", "CCoSp4", "StSq3", "ChSq1")
 */
std::string elementCode( const FsElementS &e, int level = -1 );

/**
 * @param[in] e  an element
 * @return its name in the language in use ("Dreifacher Lutz + dreifacher Toeloop", "Sitzpirouette")
 */
std::string elementName( const FsElementS &e );

/**
 * @param[in] j  a jump
 * @return its name ("Dreifacher Rittberger", "Triple loop")
 */
std::string jumpName( const FsJumpS &j );

/**
 * @param[in] j  a jump
 * @return how much smaller its windows are (1 a triple Lutz; above 1 easier, below harder)
 */
float jumpWindowScale( const FsJumpS &j );

/**
 * @param[in] j  a jump
 * @return seconds in the air
 */
float jumpAirTime( const FsJumpS &j );

/**
 * @param[in] k  a jump
 * @return it vaults off the toe pick (toe loop, flip, Lutz)
 */
inline bool toeJump( FsJumpE k ) { return k == FsJumpE::TOE || k == FsJumpE::FLIP || k == FsJumpE::LUTZ; }

// ---- The programmes ----

/**
 * @param[in] seg  a segment
 * @return its slots in their order
 */
const std::vector<FsSlotE> &segmentSlots( FsSegmentE seg );

/**
 * @param[in] slot  a slot
 * @return what may be skated there, by base value (easiest first)
 */
const std::vector<FsElementS> &slotOptions( FsSlotE slot );

/**
 * @param[in] seg         the segment
 * @param[in] female      women's (else men's)
 * @param[in] skill       0 a beginner .. 1 the world's best
 * @return a programme for that skill (the "Vorschlag" and the computer skaters')
 */
std::vector<FsElementS> suggestedProgram( FsSegmentE seg, bool female, float skill );

/**
 * @param[in] difficulty  0 beginner, 1 normal, 2 pro
 * @return the skill the suggestion for a player is made for
 */
float suggestionSkill( int difficulty );

// ---- The music ----

/** @brief A piece of the game's music a programme is skated to. */
struct FsMusicS
{
    const char *m_cue;      ///< assets/music/<cue>.ogg
    const char *m_nameDe;   ///< the programme's title, German
    const char *m_nameEn;   ///< ... English
    float       m_bpm;      ///< its tempo
    float       m_phase;    ///< the first beat after the loop's start (s)
    float       m_loop;     ///< the loop's length (s): the beat grid starts anew with every loop
};

/** @return the pieces: the programmes' own four, the short exhibition piece, then the game's loops */
const std::vector<FsMusicS> &fsMusic();

/**
 * @brief The beats of a piece, loop after loop.
 * @param[in] m      the piece
 * @param[in] until  up to this many seconds
 * @return the beats' times (s from the music's start)
 */
std::vector<float> beatGrid( const FsMusicS &m, float until );

// ---- The timeline ----

/** @brief What a ring asks for. */
enum class FsCueE : int
{
    TAKEOFF = 0,   ///< a jump: held before, let go on the ring
    LAND,          ///< a jump's landing: a press on the ring
    ENTRY,         ///< a spin: press and hold on the ring
    BEAT,          ///< a spin's rhythm or a step: left or right on the ring
    CHANGE,        ///< a spin's change of position: the second button on the ring
    EXIT,          ///< a spin's end: let go on the ring
    SPIRAL_IN,     ///< a spiral or a spread eagle: press and hold on the ring
    SPIRAL_OUT,    ///< ... let go on the ring
    FINAL          ///< the closing pose: a press on the ring
};

/** @brief One ring of a programme. */
struct FsCueS
{
    float  m_time = 0.0f;     ///< when it closes (s of the programme)
    FsCueE m_kind = FsCueE::BEAT;   ///< what it asks for
    int    m_side = 0;        ///< BEAT: 0 left, 1 right
    int    m_element = -1;    ///< the element it belongs to (-1: the closing pose)
    int    m_sub = 0;         ///< a combination's second jump (1); a spin's change (1, 2)
    float  m_perfect = 0.08f; ///< its windows (s either side)
    float  m_good = 0.17f;    ///< ...
    float  m_open = 0.5f;     ///< taken this long before it
    float  m_late = 0.34f;    ///< ... and this long after it
    bool   m_accent = false;  ///< a step on the music's accent (a double)
};

/** @brief When an element is skated. */
struct FsSpanS
{
    float m_start = 0.0f;   ///< its approach begins
    float m_core = 0.0f;    ///< its first ring
    float m_end = 0.0f;     ///< its last ring
    float m_out = 0.0f;     ///< the glide out of it is over (the next approach begins)
};

/** @brief A programme laid on its music: the rings in their order, the elements' times. */
struct FsTimelineS
{
    std::vector<FsElementS> m_elements;   ///< the elements
    std::vector<FsSpanS>    m_spans;      ///< ... when
    std::vector<FsCueS>     m_cues;       ///< the rings, in time
    float                   m_length = 0.0f;   ///< the programme's end (s)
    float                   m_beat = 0.6f;     ///< seconds a beat
    int                     m_music = 0;       ///< the piece (fsMusic())
    FsSegmentE              m_segment = FsSegmentE::SHORT;   ///< which segment
};

/**
 * @brief Lays a programme on its music.
 * @param[in] elements    the elements in their order
 * @param[in] music       the piece (fsMusic())
 * @param[in] segment     the segment
 * @param[in] difficulty  0 .. 2 (the windows)
 * @return the timeline
 */
FsTimelineS buildTimeline( const std::vector<FsElementS> &elements, int music, FsSegmentE segment, int difficulty );

// ---- The performance ----

/** @brief The hands in one step. */
struct FsHandsS
{
    bool m_hold = false;     ///< the action is held
    bool m_left = false;     ///< left was tapped this step
    bool m_right = false;    ///< right was tapped this step
    bool m_second = false;   ///< the second button was pressed this step
};

/** @brief How a jump came down. */
enum class FsLandE : int
{
    CLEAN = 0,    ///< on one foot, flowing out
    STEPOUT = 1,  ///< stepped out of it (the free foot down)
    TWOFOOT = 2,  ///< landed on both feet
    FALL = 3,     ///< fell
    POPPED = 4    ///< not taken off: opened up to a single
};

/** @brief What an element showed. */
struct FsResultS
{
    bool        m_done = false;      ///< over and judged
    bool        m_missed = false;    ///< not skated at all (a spin never entered)
    bool        m_fall = false;      ///< a fall in it
    int         m_level = 0;         ///< spins and steps: 0 "B" .. 4
    int         m_turns[2] = {};     ///< jumps: rotations credited
    int         m_under[2] = {};     ///< jumps: 0 full, 1 a quarter short, 2 under-rotated, 3 downgraded
    FsLandE     m_land[2] = { FsLandE::CLEAN, FsLandE::CLEAN };   ///< jumps: how they came down
    bool        m_second = false;    ///< a combination: its second jump was skated
    float       m_goe = 0.0f;        ///< the execution before the judges (-5 .. 5)
    float       m_quality = 0.0f;    ///< its rings' mean quality 0 .. 1
    int         m_cues = 0;          ///< its rings
    int         m_hits = 0;          ///< ... met (perfect or good)
    int         m_perfect = 0;       ///< ... perfect
    int         m_combo = 0;         ///< the step sequence: the longest run of hits
    float       m_revs = 0.0f;       ///< spins: revolutions
    float       m_base = 0.0f;       ///< the base value credited
    float       m_judged = 0.0f;     ///< the panel's grade of execution (-5 .. 5, the trimmed mean)
    float       m_score = 0.0f;      ///< base value plus grade of execution
    std::string m_code;              ///< its code as credited ("3Lz<+2T", "CSp3")
};

/** @brief A ring's verdict and when it came. */
struct FsVerdictS
{
    CueVerdictE m_verdict = CueVerdictE::NONE;   ///< the word (NONE: missed)
    float       m_err = 0.0f;                    ///< seconds before the ring (+ early)
    float       m_at = -1.0f;                    ///< when (s of the programme; -1 not yet)
};

/**
 * @brief Plays a programme's rings against the hands, step by step: the player's, the demo's and the computer
 *        skaters' (the same rules for all).
 */
class FsPerformer
{
public:
    /**
     * @brief Begins a programme.
     * @param[in] tl  the timeline (kept as a copy: the landing rings move with the real take-off)
     */
    void begin( const FsTimelineS &tl );

    /**
     * @brief One step.
     * @param[in] dt     seconds
     * @param[in] hands  the hands in it
     */
    void step( float dt, const FsHandsS &hands );

    /** @return seconds into the programme */
    float time() const { return m_time; }
    /**
     * @brief Moves the clock (the music's own clock corrects it).
     * @param[in] by  seconds (small: within a step)
     */
    void nudge( float by ) { m_time += by; }
    /** @return the timeline (the landing rings where they are now) */
    const FsTimelineS &timeline() const { return m_tl; }
    /** @return the programme is over (its last ring judged, its length reached) */
    bool over() const { return m_time >= m_tl.m_length; }
    /**
     * @param[in] i  a ring
     * @return its verdict (NONE: not yet or missed; see judged())
     */
    const FsVerdictS &verdict( int i ) const { return m_verdicts[static_cast<size_t>( i )]; }
    /**
     * @param[in] i  a ring
     * @return it is over (met or missed)
     */
    bool judged( int i ) const { return m_judged[static_cast<size_t>( i )]; }
    /** @return the first ring not judged yet (m_cues.size(): none) */
    int nextCue() const { return m_first; }
    /**
     * @param[in] e  an element
     * @return what it showed so far
     */
    const FsResultS &result( int e ) const { return m_results[static_cast<size_t>( e )]; }
    /** @return every element's result */
    const std::vector<FsResultS> &results() const { return m_results; }
    /** @return the element on now: its approach has begun, it is not over (-1 none) */
    int element() const;
    /** @return the action is held */
    bool held() const { return m_held; }
    /** @return seconds the action has been held (0 not held) */
    float heldFor() const { return m_held ? m_time - m_pressAt : 0.0f; }

    // What the body shows.
    /** @return the element the jumps' times below are of (-1 none yet) */
    int jumpElement() const { return m_jumpElement; }
    /** @return a jump's take-off came (its time; -1 none in the element on now) */
    float takeoffAt( int sub ) const { return m_takeoff[sub]; }
    /** @return a jump's touchdown (its time; -1 not yet) */
    float landAt( int sub ) const { return m_landed[sub]; }
    /** @return the spin turns now (entered, not left) */
    bool spinning() const { return m_spinning; }
    /** @return the spin's speed (revolutions a second) */
    float spinRate() const { return m_rate; }
    /** @return the spin's position now (0 .. 2: a combination's camel, sit, upright; a single spin's variation 1) */
    int spinStage() const { return m_stage; }
    /** @return when the spin was entered (-1 none) */
    float spinFrom() const { return m_spinFrom; }
    /** @return when the spin ended (-1 not yet) */
    float spinTo() const { return m_spinTo; }
    /** @return how far the spin has travelled off its centre (0 centred .. 1 wandering) */
    float travel() const { return m_travel; }
    /** @return a spiral is held now */
    bool spiral() const { return m_spiral; }
    /** @return the last step (left 0, right 1) and when (-1 none) */
    int lastStep() const { return m_stepSide; }
    /** @return ... its time */
    float lastStepAt() const { return m_stepAt; }
    /** @return ... it was an accent's double (a twizzle) */
    bool lastStepAccent() const { return m_stepAccent; }
    /** @return the closing pose was struck (its time; -1 not yet) */
    float finalAt() const { return m_finalAt; }
    /** @return the step sequence's run of hits now */
    int combo() const { return m_combo; }
    /** @return falls so far */
    int falls() const { return m_falls; }
    /** @return the last ring judged (-1 none) */
    int lastJudged() const { return m_lastJudged; }

private:
    /**
     * @brief A ring is over.
     * @param[in] i        the ring
     * @param[in] v        its verdict (NONE: missed)
     * @param[in] err      seconds the input came before it
     */
    void judge( int i, CueVerdictE v, float err );
    /**
     * @brief An element's rings are all over: what it showed.
     * @param[in] e  the element
     */
    void finish( int e );
    /**
     * @brief Moves the rest of an element's rings by the real take-off's offset.
     * @param[in] from  the first ring to move
     * @param[in] by    seconds
     */
    void shiftRest( int from, float by );

    FsTimelineS             m_tl;               ///< the programme
    std::vector<FsVerdictS> m_verdicts;         ///< per ring
    std::vector<bool>       m_judged;           ///< per ring: over
    std::vector<FsResultS>  m_results;          ///< per element
    float                   m_time = 0.0f;      ///< seconds into the programme
    int                     m_first = 0;        ///< the first ring not over
    bool                    m_held = false;     ///< the action held
    float                   m_pressAt = -1.0f;  ///< when it went down
    float                   m_takeoff[2] = { -1.0f, -1.0f };   ///< the element's jumps: take-off
    float                   m_landed[2] = { -1.0f, -1.0f };    ///< ... touchdown
    int                     m_jumpElement = -1; ///< the element those are of
    bool                    m_spinning = false; ///< a spin turns
    float                   m_rate = 0.0f;      ///< its revolutions a second
    float                   m_revs = 0.0f;      ///< ... so far
    int                     m_stage = 0;        ///< its position
    float                   m_spinFrom = -1.0f; ///< entered
    float                   m_spinTo = -1.0f;   ///< left
    int                     m_spinElement = -1; ///< the element those are of
    float                   m_travel = 0.0f;    ///< off centre
    bool                    m_spiral = false;   ///< a spiral held
    int                     m_stepSide = -1;    ///< the last step
    float                   m_stepAt = -1.0f;   ///< ... when
    bool                    m_stepAccent = false;   ///< ... a double
    float                   m_finalAt = -1.0f;  ///< the closing pose
    int                     m_combo = 0;        ///< the run of hits
    int                     m_falls = 0;        ///< falls
    int                     m_lastJudged = -1;  ///< the last ring over
};

/** @brief Simulated hands: the demo's, the computer skaters' and the checks' (a timing error, misses, or idle). */
struct FsPilotS
{
    float m_error = 0.03f;    ///< the timing's spread (s; a normal spread, or uniform within +-m_error)
    bool  m_uniform = false;  ///< uniform within +-m_error (the checks' coarse player)
    float m_miss = 0.0f;      ///< the chance a ring is not pressed at all
    bool  m_idle = false;     ///< presses nothing
};

/** @brief The simulated hands at work: what they plan for the rings coming, what they press in a step. */
class FsPilot
{
public:
    /**
     * @param[in] p     how the hands are
     * @param[in] seed  their randomness
     */
    void begin( const FsPilotS &p, unsigned seed );

    /**
     * @brief The hands for the next step.
     * @param[in] perf  the performer (its rings and clock)
     * @param[in] dt    the step
     * @return the hands
     */
    FsHandsS hands( const FsPerformer &perf, float dt );

private:
    /** @brief A planned input. */
    struct ActS
    {
        float m_at;     ///< when (s of the programme)
        int   m_kind;   ///< 0 press, 1 release, 2 left, 3 right, 4 second
    };
    FsPilotS          m_p;              ///< how the hands are
    Rng               m_rng{ 1 };       ///< their randomness
    std::vector<ActS> m_acts;           ///< planned
    std::vector<bool> m_planned;        ///< per ring
    bool              m_hold = false;   ///< the action held now
};

// ---- The judges ----

/** @brief The marks of one programme. */
struct FsScoreS
{
    float m_tes = 0.0f;          ///< technical score: the elements' sum
    float m_pcs = 0.0f;          ///< programme components, factored
    float m_comp[3] = {};        ///< ... each (skating skills, composition, presentation), the panel's mean 0 .. 10
    float m_deductions = 0.0f;   ///< the falls' (positive: subtracted)
    float m_total = 0.0f;        ///< the segment's score
    float m_base = 0.0f;         ///< the base values' sum
    int   m_falls = 0;           ///< falls
};

/**
 * @param[in] seg     the segment
 * @param[in] female  women's
 * @return the factor of the programme components (the short programme's lower than the free skating's)
 */
float componentFactor( FsSegmentE seg, bool female );

/**
 * @brief Nine judges' marks of a number, the highest and the lowest struck, the rest's mean.
 * @param[in] marks  nine marks
 * @return the trimmed mean
 */
float trimmedMean( const float marks[9] );

/**
 * @brief The panel marks a programme: each element's grade of execution from its execution (nine judges, -5 .. +5,
 *        trimmed), the base value with its reductions (under-rotated 80 %, a downgrade one turn less), the components
 *        from the rings' accuracy, one point off for each fall.
 * @param[in]     perf    the performance (its rings' verdicts and the elements' results)
 * @param[in]     female  women's (the factor)
 * @param[in,out] rng     the judges' views
 * @param[out]    out     the elements' results with their marks
 * @return the marks
 */
FsScoreS judgeProgram( const FsPerformer &perf, bool female, Rng &rng, std::vector<FsResultS> &out );

/**
 * @brief A whole programme without a window: a performer and simulated hands (the computer skaters, the checks).
 * @param[in]     elements    the elements
 * @param[in]     music       the piece
 * @param[in]     seg         the segment
 * @param[in]     difficulty  the windows
 * @param[in]     pilot       the hands
 * @param[in]     female      women's
 * @param[in]     seed        the hands' and the judges' randomness
 * @param[out]    results     the elements' results (may be null)
 * @return the marks
 */
FsScoreS simulateProgram( const std::vector<FsElementS> &elements, int music, FsSegmentE seg, int difficulty,
                          const FsPilotS &pilot, bool female, unsigned seed, std::vector<FsResultS> *results = nullptr );

// ---- The competition ----

/** @brief One skater of the field. */
struct FsSkaterS
{
    std::string m_name;          ///< shown name
    std::string m_nation;        ///< three letters ("" the players)
    int         m_human = -1;    ///< the player (0, 1), -1 the computer
    float       m_skill = 0.5f;  ///< the computer's: 0 .. 1
    float       m_score[2] = { -1.0f, -1.0f };   ///< per segment (below 0: not yet)
    FsScoreS    m_marks[2];      ///< ... the marks
    std::string m_best;          ///< the hardest element landed ("3Lz+3T")
    int         m_order[2] = {}; ///< the start order in each segment
};

/**
 * @brief A computer skater's programme of a segment, marked.
 * @param[in]  s           the skater
 * @param[in]  seg         the segment
 * @param[in]  female      women's
 * @param[in]  difficulty  the field's windows
 * @param[in]  seed        its luck
 * @param[out] best        the hardest jump element landed clean
 * @return the marks
 */
FsScoreS computerProgram( const FsSkaterS &s, FsSegmentE seg, bool female, int difficulty, unsigned seed, std::string &best );

/**
 * @param[in] difficulty  0 .. 2
 * @param[in] rank        0 the field's best .. count - 1
 * @param[in] count       the computer skaters
 * @return a computer skater's skill
 */
float fieldSkill( int difficulty, int rank, int count );

}   // namespace coldgold
