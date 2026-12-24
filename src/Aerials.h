/**
 * @file Aerials.h
 * @brief Freestyle aerials: an inrun, three kickers (single, double, triple), a landing hill of about 37 degrees, the
 *        judges' tower, in fourteen venues of the resort pool (floodlit hills, a city park, a fjord, the high Alps ...).
 *        The athlete picks a trick at the top (somersaults, twists, the degree of difficulty shown); the inrun runs by
 *        itself (the coach has set the speed). He taps the action button as a ring closes at the lip (the take-off), holds
 *        it while the twists are due (a counter shows them; automatic for beginners), and taps again as the second ring
 *        closes (opening up, the skis to the slope; automatic for beginners). The somersaults, the shapes and the landing's
 *        balance are the athlete's own. Five judges mark air (20 %), form (50 %) and landing (30 %); the middle three times
 *        the degree of difficulty are the points. The Olympic format: a qualification of two jumps, final 1 (twelve),
 *        final 2 (six).
 * @author Rene Weller
 */
#pragma once

#include "Cue.h"
#include "Fans.h"
#include "KissCry.h"
#include "FreestyleBody.h"
#include "FreestyleEvent.h"
#include "LightBeams.h"
#include "ResortDress.h"
#include "SkiTracks.h"
#include "Snowfall.h"
#include "Sport.h"
#include "Training.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief A body shape in the air. */
enum class ShapeE : int
{
    LAYOUT = 0,   ///< straight: the slowest flip, the only one that twists
    PIKE = 1,     ///< folded at the hips, the legs straight
    TUCK = 2      ///< the knees to the chest: the fastest flip
};

/** @brief A trick: flips, and per flip its shape and twists. */
struct AerialTrickS
{
    int    m_flips = 1;                                                   ///< 1 .. 3 back somersaults
    int    m_twists[3] = { 0, 0, 0 };                                     ///< full twists in each flip
    ShapeE m_shape[3] = { ShapeE::LAYOUT, ShapeE::LAYOUT, ShapeE::LAYOUT };   ///< each flip's shape (twisting ones: layout)
};

/**
 * @param[in] t  a trick
 * @return its code as the judges write it ("bLTF", "bFdFF")
 */
std::string trickCode( const AerialTrickS &t );

/**
 * @param[in] t  a trick
 * @return its name ("Full-Double Full-Full"; German and English alike, as the sport says them)
 */
std::string trickName( const AerialTrickS &t );

/**
 * @brief The degree of difficulty from the official FIS table (23 June 2023).
 * @param[in] t       a trick
 * @param[in] female  the women's column (it differs for the three-flip tricks)
 * @return the DD (2.050 for a back lay ... 4.425 for the full-double full-full, men)
 */
float trickDD( const AerialTrickS &t, bool female = false );

/** @return the tricks to call at the top, easiest first */
const std::vector<AerialTrickS> &aerialTricks();

/** @brief One kicker: its size by the number of flips. */
struct KickerS
{
    float m_height;   ///< the lip above the table (m)
    float m_angle;    ///< the lip's angle (degrees)
    float m_speed;    ///< the speed at the lip (m/s; the start is set for it)
    float m_spin;     ///< the flip's rate held in a layout (turns a second)
    float m_z;        ///< where it stands across (m)
};

/**
 * @param[in] flips  1 .. 3
 * @return its kicker
 */
const KickerS &kickerFor( int flips );

/** @brief One key of a venue's snow profile: (x, slope in degrees) pairs, eased between. */
struct AerialKeyS
{
    float m_x;       ///< along (m)
    float m_angle;   ///< the slope (degrees, falling)
};

/** @brief One venue: its resort, its light and the shape of its hill. */
struct AerialSiteS
{
    const char *m_name;        ///< shown name (the record's key: never renamed)
    const char *m_resort;      ///< the pool's resort (Resort.h)
    int         m_light;       ///< its weather (WeatherE)
    unsigned    m_seed;        ///< its own randomness
    float       m_inSlope;     ///< the inrun's slope (degrees)
    float       m_landSlope;   ///< the landing hill's slope (degrees)
    float       m_landLen;     ///< the landing hill's length (m)
    float       m_kickH;       ///< the kickers' height against the standard (1: the old three's)
    float       m_kickA;       ///< the lips' angle added to the standard (degrees)
    bool        m_masts;       ///< floodlight masts along the hill
    int         m_rows;        ///< the rows of the stands beside the outrun (0 none, 9 full)
    const char *m_noteDe;      ///< a line about it, German
    const char *m_noteEn;      ///< ... English

    /** @return the line in the language in use */
    const char *note() const;
};

/** @return the venues (appended only: the records are keyed by name) */
const std::vector<AerialSiteS> &aerialSites();

/**
 * @param[in] flips  1 .. 3
 * @param[in] site   a venue
 * @return that venue's kicker for this many somersaults (its height and lip angle scaled; speed and spin are the same)
 */
KickerS kickerAt( int flips, const AerialSiteS &site );

/** @brief Constants of the jump the checks look at. */
constexpr float LandingSlope = 37.0f;    ///< the landing hill (degrees)
constexpr float TwistRate = 850.0f;      ///< a twist's rate in a layout (degrees a second)
constexpr float OpenRate = 18.0f;        ///< the open body's own flip (degrees a second)

/**
 * @brief The flip rate held in a shape.
 * @param[in] spin   the kicker's layout rate (turns a second)
 * @param[in] shape  the shape
 * @return degrees a second
 */
float flipRate( float spin, ShapeE shape );

/** @brief The marks of one judge. */
struct AerialMarkS
{
    float m_air = 0.0f;       ///< 0 .. 2
    float m_form = 0.0f;      ///< 0 .. 5
    float m_landing = 0.0f;   ///< 0 .. 3

    /** @return the judge's total (0 .. 10) */
    float total() const { return m_air + m_form + m_landing; }
};

/** @brief A jump's score. */
struct AerialScoreS
{
    AerialMarkS m_marks[5];        ///< the five judges
    int         m_high = 0;        ///< the struck highest
    int         m_low = 0;         ///< the struck lowest
    float       m_sum = 0.0f;      ///< the middle three
    float       m_dd = 0.0f;       ///< the trick's DD
    float       m_points = 0.0f;   ///< sum times DD
};

/**
 * @brief The judges' sum: the highest and the lowest of five struck, the middle three summed, times the DD.
 * @param[in,out] s  the marks and the DD in; the sum and the points out
 */
void scoreAerial( AerialScoreS &s );

/** @brief What a jump showed (the judges' view and the checks'). */
struct AerialJumpS
{
    AerialTrickS m_done;                ///< the trick flown
    bool         m_landed = false;      ///< on the skis (with or without a hand down)
    bool         m_fall = false;        ///< fell
    bool         m_hand = false;        ///< a hand down on the landing
    float        m_pop = 0.0f;          ///< the take-off's quality 0 .. 1
    float        m_popOffset = 0.0f;    ///< the pop relative to the lip (s; below 0 early)
    float        m_height = 0.0f;       ///< the highest point above the lip (m)
    float        m_airTime = 0.0f;      ///< s
    float        m_landError = 0.0f;    ///< the skis' angle to the slope at the touchdown (degrees; above 0 over-rotated)
    float        m_twistError = 0.0f;   ///< a twist not finished at the touchdown (degrees)
    float        m_balanceMax = 0.0f;   ///< the landing's worst lean (0 .. 1, beyond: down)
    float        m_twistTiming = 0.0f;  ///< summed: how far the twists were from their flip's middle (in flips)
    int          m_breaks = 0;          ///< the flip stopped and started again upside down
    float        m_openLead = 0.0f;     ///< opened this long before the touchdown (s)
    float        m_shapeMix = 0.0f;     ///< summed: a flip's shape changed in it (share of the flip)
    CueVerdictE  m_popVerdict = CueVerdictE::NONE;    ///< the take-off tap's verdict
    CueVerdictE  m_openVerdict = CueVerdictE::NONE;   ///< the opening tap's verdict (the landing's ring)
    int          m_twistsHeld = 0;      ///< twists the hold gave (the counter)
};

/**
 * @brief The judges mark a jump (each with a view of his own).
 * @param[in]     j       the jump
 * @param[in]     dd      its DD
 * @param[in,out] rng     the judges' views
 * @param[in]     kicker  the kicker flown from (null: the standard one for the trick's flips)
 * @return the score
 */
AerialScoreS judgeAerial( const AerialJumpS &j, float dd, Rng &rng, const KickerS *kicker = nullptr );

/**
 * @brief Judges a try of the landing drill: the skis' angle to the slope at the touchdown.
 * @param[in] j  the jump
 * @return the try: its value the degrees off (over- or under-rotated), perfect inside the judges' six degrees
 */
DrillTryS judgeLandingDrill( const AerialJumpS &j );

/**
 * @brief A computer athlete's jump: its trick by its level (the finals ask for a little more), the judges' sum by its level and
 *        the day, now and then a fall.
 * @param[in]     a       the athlete
 * @param[in]     round   the round
 * @param[in,out] rng     its day
 * @param[out]    what    the trick's code
 * @param[in]     female  the women's field
 * @return its points
 */
float aerialComputerPoints( const FsAthleteS &a, int round, Rng &rng, std::string &what, bool female );

/** @brief How a simulated human plays a jump (the checks): only at the moments the screen shows, off by a little. */
struct AerialHumanS
{
    bool  m_plays = true;          ///< does anything at all (false: a player who does nothing)
    float m_popErr = 0.0f;         ///< the take-off tap this late (s; below 0 early)
    float m_openErr = 0.0f;        ///< the landing ring's tap this late
    bool  m_holds = true;          ///< holds the button for the twists
    float m_holdLate = 0.0f;       ///< ... pressing it this long after the take-off (s)
    bool  m_assistTwist = false;   ///< the twists are automatic (beginner's help)
    bool  m_assistLand = false;    ///< the opening up is automatic (beginner's help)
};

/** @brief Aerials. */
class Aerials : public Sport
{
public:
    /**
     * @brief A human with a given way of playing jumps a trick without drawing anything (the checks).
     * @param[in] place       which venue
     * @param[in] trick       the trick called
     * @param[in] human       how he plays
     * @param[in] difficulty  0 .. 2
     * @param[in] seed        the small errors
     * @return the jump
     */
    static AerialJumpS simulateHuman( int place, const AerialTrickS &trick, const AerialHumanS &human, int difficulty, unsigned seed );

    /**
     * @brief The computer jumps a trick in a venue without drawing anything (the checks).
     * @param[in] place  which venue
     * @param[in] trick  the trick (its kicker by its flips)
     * @param[in] skill  0 .. 1: how precise its timing is (1 the demo's)
     * @param[in] seed   its small errors
     * @return the jump
     */
    static AerialJumpS simulateAt( int place, const AerialTrickS &trick, float skill, unsigned seed );

    /** @return the speed at the lip, the start's place and the landing hill's end (the checks): the start x out */
    static float startOf( int place, int flips );

    /**
     * @brief The computer jumps a trick without drawing anything (the checks).
     * @param[in] trick  the trick (its kicker by its flips)
     * @param[in] skill  0 .. 1: how precise its timing is (1 the demo's)
     * @param[in] seed   its small errors
     * @return the jump
     */
    static AerialJumpS simulate( const AerialTrickS &trick, float skill, unsigned seed );

    /**
     * @brief The landing drill's try without a window: the computer pops and holds the flip, a player opens up this long
     *        after the moment that lands the skis on the slope.
     * @param[in] late  seconds after the right moment (below -1: never opens up)
     * @return the drill's judgement
     */
    static DrillTryS simulateDrill( float late );

    /**
     * @brief The flip integrated alone: the stick held back for a while in a shape, then let go.
     * @param[in] spin     the kicker's layout rate (turns a second)
     * @param[in] shape    the shape
     * @param[in] seconds  how long the stick is held
     * @param[in] after    seconds after it is let go
     * @return the rotation (degrees)
     */
    static float rotationOf( float spin, ShapeE shape, float seconds, float after );

    /**
     * @brief Builds the site.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  which venue
     */
    Aerials( SportContextS &c, int place );
    ~Aerials() override;

    void        frame( SportContextS &c, const InputS &in, float dt ) override;
    void        draw( SportContextS &c ) override;
    bool        done() const override { return m_done; }
    bool        eventOver() const override { return m_eventOver; }
    PodiumS     podium() const override { return m_event.podium(); }
    bool        finished() const override { return m_event.finished(); }
    int         humanPlace( int human ) const override { return m_event.finished() ? m_event.place( human ) : 0; }
    int         fieldSize() const override { return static_cast<int>( m_event.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    float       guideHeight() const override { return 0.30f; }
    Camera3D   *camera() override { return &m_cam; }
    int         activeHuman() const override { return m_human; }

private:
    /** @brief Where the jump is. */
    enum class PhaseE
    {
        PICK,      ///< at the top: the trick is called
        INRUN,     ///< down to the kicker
        AIR,       ///< flying
        LAND,      ///< the landing: balance
        OUTRUN,    ///< riding out (or sliding after a fall)
        RESULT     ///< the judges' marks
    };

    /** @brief Only the site and the physics (simulate()). */
    explicit Aerials( int place );

    // The site.
    int                m_place = 0;           ///< the venue
    AerialSiteS        m_site{};              ///< ... its table row
    const ResortS     *m_resort = nullptr;    ///< its resort
    AerialKeyS         m_keys[12] = {};       ///< the snow's profile: (x, slope) keys, eased between
    ResortDressing     m_dress;               ///< the resort's village, lifts and forest round the hill
    std::vector<float> m_y;                   ///< the snow's height along x, every 10 cm (inrun, table, landing, outrun)
    float              m_x0 = -96.0f;         ///< where m_y starts
    Mesh               m_snow = {};           ///< inrun, table, landing hill and outrun
    Mesh               m_sides = {};          ///< the snow beside them
    Mesh               m_far = {};            ///< the mountains
    float              m_panoramaY = 0.0f;    ///< the foot of the mountains painted beyond (Renderer::setPanorama())
    Mesh               m_trees = {};          ///< forest
    Mesh               m_props = {};          ///< kickers' boards, the tower, stands, masts, boards
    Mesh               m_signs = {};          ///< the sponsors' boards, the scoreboard's banner (SurfaceE::SIGN)
    Mesh               m_kickers = {};        ///< the three kickers' snow
    Mesh               m_lamps = {};          ///< floodlights
    std::vector<BeamS> m_floods;              ///< their beams
    Mesh               m_marks = {};          ///< dye lines on the snow
    Fans               m_fans;                ///< fans in front of the stands
    LightS             m_light;               ///< the light
    Snowfall           m_snowfall;            ///< flakes round the camera

    // The jumper.
    PhaseE       m_phase = PhaseE::PICK;   ///< where the jump is
    float        m_phaseTime = 0.0f;       ///< seconds in it
    int          m_pick = 0;               ///< the trick called (aerialTricks())
    AerialTrickS m_trick;                  ///< ... itself
    float        m_laneZ = 0.0f;           ///< its kicker's lane
    float        m_s = 0.0f;               ///< on the inrun: x
    float        m_v = 0.0f;               ///< ... speed along the snow
    float        m_startX = -80.0f;        ///< the start for this kicker
    Vector3      m_pos{};                  ///< the centre of mass in the air; the boots on the snow
    Vector3      m_vel{};                  ///< velocity
    float        m_flip = 0.0f;            ///< backward rotation from upright (degrees)
    float        m_flipRate = 0.0f;        ///< degrees a second
    float        m_twist = 0.0f;           ///< twist (degrees, above 0 to the left)
    float        m_twistGoal = 0.0f;       ///< the twists asked for so far (degrees)
    ShapeE       m_shape = ShapeE::LAYOUT; ///< the shape held
    float        m_shapeBlend[3] = { 1.0f, 0.0f, 0.0f };   ///< the shapes' shares in the pose
    bool         m_flipping = false;       ///< the stick is held back
    float        m_flip0 = 0.0f;           ///< the flip at the take-off
    float        m_popAt = -1.0f;          ///< seconds to the lip when the pop came (-1 none)
    bool         m_popped = false;         ///< the pop came
    float        m_crouch = 0.0f;          ///< the compression on the kicker (pose)
    float        m_airTime = 0.0f;         ///< seconds in the air
    float        m_toLand = 0.0f;          ///< seconds left to the touchdown (predicted)
    float        m_openAt = -1.0f;         ///< when the body last opened (air time)
    float        m_bal = 0.0f;             ///< the landing's lean fore and aft (1: down)
    float        m_side = 0.0f;            ///< ... sideways
    float        m_absorb = 0.0f;          ///< the landing's compression (pose)
    float        m_accum = 0.0f;           ///< physics time not stepped yet
    bool         m_popWait = false;        ///< a pop pressed, for the next physics step
    // The human's controls: a tap at the take-off ring, the button held for the twists, a tap at the landing ring.
    bool         m_humanCtl = false;       ///< the hands are a human's (taps, a hold) and not the computer's
    bool         m_gateHold = false;       ///< the button is held (the twists are due)
    bool         m_assistTwist = false;    ///< the twists are automatic (beginner's help)
    bool         m_assistLand = false;     ///< the opening up is automatic (beginner's help)
    bool         m_openCmd = false;        ///< the body has been told to open up
    bool         m_openWait = false;       ///< an opening tap, for the next physics step
    bool         m_popTapped = false;      ///< the take-off tap has come
    float        m_popAge = 9.0f;          ///< seconds since it
    float        m_openAge = 9.0f;         ///< seconds since the opening tap
    CueVerdictE  m_popVerdict = CueVerdictE::NONE;    ///< the take-off tap's verdict
    CueVerdictE  m_openVerdict = CueVerdictE::NONE;   ///< the landing ring's verdict
    bool         m_tutorialOn = false;     ///< a tutorial is on (the events are reported)
    bool         m_judged = false;         ///< the judges have just marked the jump (the frame hands it on)
    bool         m_landedNow = false;      ///< the skis have just touched the snow (the frame's knock and spray)
    float        m_yaw = 0.0f;             ///< the stop at the end of the outrun: turned across (rad)
    int          m_jumpRound = 0;          ///< the round this jump is in
    int          m_jumpAttempt = 0;        ///< ... its attempt
    /** @brief A puff of snow thrown up by the landing. */
    struct SprayS
    {
        Vector3 m_pos;    ///< position
        Vector3 m_vel;    ///< velocity
        float   m_life;   ///< seconds left
    };
    std::vector<SprayS> m_spray;           ///< the landing's snow
    SkiTracks    m_tracks;                 ///< the skis' tracks on the inrun, the landing hill and the outrun
    AerialJumpS  m_jump;                   ///< what this jump showed
    AerialScoreS m_score;                  ///< ... its marks
    float        m_twistMid[12] = {};      ///< each twist's middle (the flip's share when it was half done)
    int          m_twistCount = 0;         ///< twists done
    float        m_shapeLog[90][3] = {};   ///< seconds per 15 degrees of the flip and shape (the shapes flown)
    bool         m_flickArmed = true;      ///< the stick has come back to the middle since the last flick
    bool         m_popPending = false;     ///< left the lip without a pop: a late one may still come
    float        m_lipTime = 0.0f;         ///< seconds since the lip (a late pop)
    int          m_autoFlicks[3] = {};     ///< the computer's flicks given in each flip
    float        m_slide = 0.0f;           ///< a fall: the body sliding on the snow
    float        m_fallClock = -1.0f;      ///< seconds since a real fall began (Tumble.h; below 0: none)
    float        m_cheer = 0.0f;           ///< the crowd's mood
    float        m_clock = 0.0f;           ///< seconds since the site was built
    bool         m_newBest = false;        ///< this jump is the best here
    unsigned     m_jumps = 0;              ///< jumps done (the judges' and the computer's randomness)

    // The competition.
    FreestyleEvent m_event;              ///< the field, the rounds, the players' turns
    int            m_human = 0;          ///< the player jumping now
    int            m_players = 1;        ///< one or two players
    int            m_difficulty = 1;     ///< 0 easy .. 2 hard
    bool           m_female = false;     ///< women's or men's field
    bool           m_demo = false;       ///< the computer jumps
    bool           m_eventMode = false;  ///< one competition of the winter games
    bool           m_final = false;      ///< the party's short form: the final alone
    bool           m_eventOver = false;  ///< ... over
    bool           m_done = false;       ///< back to the menu
    bool           m_closeup = false;    ///< the camera orbits close
    bool           m_drill = false;      ///< the training drill: the landing ten times
    DrillBookS     m_book;               ///< its tries
    bool           m_drillJudged = false;   ///< this try has its verdict
    bool           m_drillOpen = false;     ///< the player has opened up (else the computer holds the flip)
    bool           m_drillSawBack = false;  ///< the stick has been pulled back (its release opens up too)
    int            m_view = 0;           ///< the view in the air (0 the side, 1 behind)
    OutfitS        m_outfit;             ///< the jumper's look
    SkierBody      m_body;               ///< the jumper's body
    KissCry        m_kiss;               ///< the kiss and cry at the end of the outrun
    float          m_kissT = -1.0f;      ///< seconds since the result began (the kiss and cry first; below 0: none)
    float          m_kissMood = 0.0f;    ///< the coach's mood at the score
    float          m_kissLen = KissCry::Show;   ///< the tables wait so long (after a fall: until the jumper is up)
    bool           m_kissCut = false;    ///< the body's next pose cuts to the bench
    Rng            m_rng{ 3141 };        ///< the judges' views
    float          m_demoPop = 0.0f;     ///< the demo's pop timing error this jump (s)

    // The camera.
    Camera3D m_cam = {};           ///< the camera
    Vector3  m_camPos{};           ///< smoothed position
    Vector3  m_camTarget{};        ///< smoothed target
    float    m_fov = 50.0f;        ///< smoothed field of view
    bool     m_camCut = true;      ///< the next frame cuts

    /** @return the venue's name */
    std::string venueName() const;
    /** @brief The drill's try: back on the inrun a second before the lip, at the kicker's speed. */
    void drillStart();
    /**
     * @brief The drill's hands for a physics step: the computer pops and holds the landing's balance; in the air the
     *        flip is held until the player opens up (the action, or the stick let go after it was pulled back).
     * @param[in]  in    the controls
     * @param[out] back  the stick back
     * @param[out] side  the stick across
     * @param[out] tuck  the tuck's button
     * @param[out] pike  the pike's button
     * @param[out] pop   the pop's press
     */
    void drillHand( const InputS &in, float &back, float &side, bool &tuck, bool &pike, bool &pop );
    /**
     * @brief The drill's frame: the touchdown judged, a look at the verdict, the next try or the summary.
     * @param[in] c       the context
     * @param[in] action  the action was pressed
     * @param[in] dt      seconds
     */
    void updateDrill( SportContextS &c, bool action, float dt );
    /**
     * @brief The drill's display: its name, the dial while in the air, the tries, the verdict, the summary.
     * @param[in,out] c  what the game hands over
     */
    void drillHud( SportContextS &c );
    /**
     * @brief The air's display: the flips, the dial of the body against the slope, the cue to open up.
     * @param[in,out] c  what the game hands over
     */
    void drawAirHud( SportContextS &c );
    /**
     * @brief The ring and its verdict: at the lip for the take-off, in the air for the opening up.
     * @param[in,out] c  what the game hands over
     */
    void drawCueHud( SportContextS &c );
    /** @brief Builds the snow's profile. */
    void buildProfile();
    /** @brief Builds the meshes. */
    void buildMeshes( int graphics );
    /** @brief The result begins: the kiss and cry (after a fall: the jumper getting up) before the tables. */
    void startResult();
    /**
     * @param[in] x  along
     * @return the snow's height on the jumping line (without the kickers)
     */
    float groundY( float x ) const;
    /**
     * @param[in] x  along
     * @return the snow's slope there (degrees, above 0 falling)
     */
    float slopeAt( float x ) const;
    /**
     * @param[in] x  along
     * @param[in] k  a kicker
     * @return the snow's height in the kicker's lane
     */
    float laneY( float x, const KickerS &k ) const;
    /**
     * @param[in] x  along
     * @param[in] k  a kicker
     * @return the slope in its lane (degrees, above 0 falling; the kicker rises: below 0)
     */
    float laneSlope( float x, const KickerS &k ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the terrain's height anywhere (the sides rise)
     */
    float terrainY( float x, float z ) const;
    /**
     * @brief Finds the start for a kicker: its speed at the lip.
     * @param[in] k  the kicker
     * @return x of the start
     */
    float startFor( const KickerS &k ) const;
    /**
     * @param[in] flips  1 .. 3
     * @return this venue's kicker for them
     */
    KickerS kick( int flips ) const;
    /** @return the seconds until the take-off ring's beat (positive: still to come) */
    float untilLip() const;
    /** @return the seconds until opening up would land the skis on the slope (the landing ring's beat) */
    float untilOpen() const;
    /**
     * @brief A human's taps this frame: the take-off, the opening up.
     * @param[in,out] c       what the game hands over
     * @param[in]     action  the action button went down
     */
    void taps( SportContextS &c, bool action );
    /**
     * @brief Tells the tutorial what is happening.
     * @param[in,out] c  what the game hands over
     */
    void reportTutorial( SportContextS &c );

    /** @brief A new competition. */
    void newEvent();
    /** @brief The next jump: the player up at the top. */
    void toTop();
    /** @brief Leaves the start. */
    void push();
    /**
     * @brief One physics step.
     * @param[in] back    the stick back 0 .. 1 (forward below 0)
     * @param[in] side    the stick across -1 .. 1
     * @param[in] tuck    the tuck held
     * @param[in] pike    the pike held
     * @param[in] pop     the pop came this step
     */
    void step( float back, float side, bool tuck, bool pike, bool pop );
    /** @brief The take-off at the lip. */
    void takeOff();
    /** @brief The touchdown: the landing's error, the balance begins (or a fall). */
    void touchDown();
    /** @brief The landing is over: the judges. */
    void judge();
    /**
     * @brief The computer's hands on the controls.
     * @param[out] back  the stick back
     * @param[out] side  the stick across
     * @param[out] tuck  the tuck
     * @param[out] pike  the pike
     * @param[out] pop   the pop now
     */
    void autopilot( float &back, float &side, bool &tuck, bool &pike, bool &pop );
    /** @brief Foresees the seconds to the touchdown (the centre of mass flown on). */
    void predict();
    /**
     * @brief Where the flip would end if the body opened now.
     * @return the flip at the touchdown (degrees)
     */
    float flipIfOpened() const;
    /** @return the flip the landing wants (the trick's flips, the skis parallel to the slope below) */
    float flipWanted() const;
    /** @return the flip in progress (0-based) by the rotation done */
    int flipIndex() const;
    /** @return the share of the current flip done (0 .. 1) */
    float flipShare() const;
    /** @return the jumper in the world */
    Matrix bodyMatrix() const;
    /**
     * @brief The body's pose for this moment.
     * @return the pose
     */
    SkierPoseS pose() const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );
    /**
     * @brief Dresses the jumper of a player.
     * @param[in] human  a player
     */
    void dress( int human );
};

/** @brief Aerials' places. */
int aerialPlaces();

/**
 * @param[in] place  a venue
 * @return its name
 */
std::string aerialPlaceName( int place );

/**
 * @param[in] place  a venue
 * @return its light (WeatherE)
 */
int aerialPlaceLight( int place );

}   // namespace coldgold
