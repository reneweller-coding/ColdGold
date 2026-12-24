/**
 * @file Biathlon.h
 * @brief Biathlon as a super sprint: three laps of about 900 m, shooting prone after the first and standing after
 *        the second, a 75 m penalty loop for every miss.
 *
 * The athlete follows the track by himself; the player skates him in a rhythm: shifting the weight from ski to ski
 * (the stick or the arrows left and right in turn) pushes off with the other leg. A push timed when the glide runs out
 * gives most; one too early is wasted and drives the pulse up, one too late lets the speed fall: no hammering, a
 * rhythm (quicker uphill, slower when fast). The stick back is the tuck downhill. Too hard for too long and he goes
 * sour. At the range the scope shows the five targets; the crosshair sways with the pulse, holding the breath calms it
 * for a few seconds.
 *
 * @author Rene Weller
 */
#pragma once

#include "Biathlete.h"
#include "Broadcast.h"
#include "BiathlonRange.h"
#include "Breath.h"
#include "LightBeams.h"
#include "VideoWall.h"
#include "Cue.h"
#include "Fans.h"
#include "ResortDress.h"
#include "Sideline.h"
#include "MeshBuilder.h"
#include "Race.h"
#include "Rng.h"
#include "Snowfall.h"
#include "SpeedFeel.h"
#include "Sport.h"
#include "Training.h"
#include "SkiTracks.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief A biathlon venue. */
struct BiathlonVenueS
{
    const char *m_name;     ///< shown name
    const char *m_note;     ///< one line about it
    const char *m_noteEn;   ///< ... in English
    int         m_light;    ///< lightPreset()
    unsigned    m_seed;     ///< the course's shape, forest, crowd
    float       m_hills;    ///< how high the climbs go (m)
    const char *m_resort = nullptr;   ///< the resort of the pool the loop lies in (null: the classic look)
    float       m_lapLen = 750.0f;    ///< one lap (m)
    int         m_shape = 0;          ///< which of the loop's outlines (0 the classic one; BiathlonVenues.cpp)
    float       m_wobble = 20.0f;     ///< how far the outline's points are shaken by the seed (m)
    bool        m_relay = false;      ///< the mixed relay on this venue's loop (a place of its own)
    int         m_base = -1;          ///< the relay: the number of the venue whose loop it is

    /** @return the line about it in the language in use */
    const char *note() const;
};

/** @brief The biathlon venues (the races; the relay places come after them in biathlonPlace()). */
const std::vector<BiathlonVenueS> &biathlonVenues();

/**
 * @param[in] shape  an outline's number
 * @return the control points of the loop beside the stadium straight (x along it, z away from the stands)
 */
std::vector<Vector2> biathlonOutline( int shape );

/** @return how many places the chooser offers: the venues, then the mixed relay on three of them */
int biathlonPlaceCount();

/**
 * @param[in] i  a place's number (clamped)
 * @return the place: a venue, or a relay on a venue's loop
 */
const BiathlonVenueS &biathlonPlace( int i );

/**
 * @param[in] i  a place's number
 * @return its resort and nation for the place chooser ("Birch Shore, FIN"), a dash for a classic venue
 */
std::string biathlonPlaceResort( int i );

/** @brief A computer race without a window (the check, the field's times). */
struct BiathlonRunS
{
    float m_lap = 0.0f;        ///< one lap (m)
    float m_climb = 0.0f;      ///< metres climbed per lap
    float m_maxGrade = 0.0f;   ///< the steepest metre (rise over run)
    float m_time = 0.0f;       ///< the race's time (s, clean shooting)
    float m_ski = 0.0f;        ///< of it on the skis
    float m_maxPulse = 0.0f;   ///< the highest pulse
    float m_meanSpeed = 0.0f;  ///< on the skis (m/s)
    bool  m_finished = false;  ///< over the line
    float m_snowAbove = 0.0f;  ///< with geometry: the most the snow rises above the groomed track (m)
    float m_minRadius = 0.0f;  ///< with geometry: the tightest bend (m)
    float m_crossing = 0.0f;   ///< with geometry: the closest the lap comes to a stadium banner off the straight (m)
    int   m_strokes = 0;       ///< a simulated human's pushes
    int   m_onBeat = 0;        ///< ... of them in the green window
    float m_sourTime = 0.0f;   ///< ... seconds he was gone sour
    int   m_shots = 0;         ///< a simulated human's shots
    int   m_hits = 0;          ///< ... of them hits (of the ten targets)
    int   m_shotsOnRing = 0;   ///< ... fired within the good window of the ring
    float m_rangeTime = 0.0f;  ///< ... seconds he spent at the range, penalty loops not counted
    int   m_place = 0;         ///< his place among the computer field (1 the winner)
    float m_bendLat = 0.0f;    ///< the most a skier in the tuck is pushed out in a downhill bend (m/s^2)
    int   m_hotBends = 0;      ///< bends of a lap that throw a skier in the tuck (above BendGrip)
};

/** @brief A simulated coarse human on the cross-country loop (the check): pushes where the ring closes, a little off. */
struct BiathlonHumanS
{
    int      m_difficulty = 1;      ///< 0 beginner, 1 normal, 2 pro (the timing window)
    unsigned m_seed = 1;            ///< his luck
    bool     m_idle = false;        ///< he does nothing at all
    bool     m_assist = false;      ///< the game picks the side of each push (the option "Hilfen" on the beginner's difficulty)
    float    m_error = 0.12f;       ///< how far off the beat he is at the worst (s)
    bool     m_range = false;       ///< he shoots too (the biathlon race); else the Nordic combined's whole laps
    bool     m_holds = true;        ///< he holds his breath when the ring appears
};

/** @brief Biathlon. */
class Biathlon : public Sport
{
public:
    /**
     * @brief The computer athlete's race (clean shooting), without drawing anything.
     * @param[in] venue     which venue
     * @param[in] geometry  also the snow under the track and the bends (slower)
     * @param[in] nordic    the Nordic combined's race (whole laps, no range)
     * @param[in] own       a venue of its own (the Nordic combined's, see JumpVenue.h) instead of the numbered one
     * @param[in] relayLeg  one leg of the mixed relay: two laps, a shooting after each, spare rounds
     * @return the race
     */
    static BiathlonRunS simulate( int venue, bool geometry = false, bool nordic = false, const BiathlonVenueS *own = nullptr,
                                  bool relayLeg = false );

    /**
     * @brief The race run by a simulated coarse human, without drawing anything: pushes on the beat, 0.12 s off at the
     *        worst, one side after the other, no tuck, a little calmer when the pulse is high; at the range he holds his
     *        breath when the ring appears and fires when it closes, 0.12 s off. The Nordic combined's race has no range.
     * @param[in] venue  the loop (see JumpVenue.h)
     * @param[in] human  who he is
     * @return the race
     */
    static BiathlonRunS simulateHuman( const BiathlonVenueS &venue, const BiathlonHumanS &human );

    /**
     * @brief The pace the biathlon field is set from: a coarse human's race (his shooting's misses taken out of it) divided by
     *        the middle of the field's spread, so that such a skier lands mid-field (the computer's own clean race runs no
     *        rhythm and is slower than anyone who keeps one).
     * @param[in] venue       the venue
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro (the field's spread and the timing window)
     * @return the reference time (s)
     */
    static float biathlonReference( const BiathlonVenueS &venue, int difficulty );

    /**
     * @brief The pace the Nordic combined's field is set from: the loop run by a skier who pushes within 0.12 s of the beat,
     *        divided by the middle of the field's spread, so that such a skier lands mid-field (the computer's own clean race
     *        runs no rhythm and is slower than anyone who keeps one).
     * @param[in] venue       the loop
     * @param[in] difficulty  0 beginner, 1 normal, 2 pro (the field's spread and the timing window)
     * @return the reference time (s)
     */
    static float nordicReference( const BiathlonVenueS &venue, int difficulty );

    /**
     * @brief Builds the venue.
     * @param[in,out] c  what the game hands over
     */
    explicit Biathlon( SportContextS &c );
    ~Biathlon() override;

    void frame( SportContextS &c, const InputS &in, float dt ) override;
    void draw( SportContextS &c ) override;
    int  humanPlace( int human ) const override;
    int  fieldSize() const override { return static_cast<int>( m_race.field().size() ); }
    std::string guide( const SportContextS &c ) const override;
    float       guideTimeScale() const override;
    bool done() const override { return m_done; }
    bool eventOver() const override { return m_eventOver; }
    PodiumS podium() const override { return m_race.podium(); }
    bool    finished() const override { return m_race.finished(); }

private:
    /** @brief Where the race is. */
    enum class PhaseE
    {
        START,     ///< at the start line
        SKI,       ///< on the lap
        ARRIVE,    ///< off the track onto the mat
        SHOOT,     ///< five shots
        LOOP,      ///< penalty loops
        RETURN,    ///< back onto the track
        TAG,       ///< the relay: the tag at the line, the next leg's athlete away
        FINISHED   ///< over the line
    };

    /** @brief A metre of the track. */
    struct PointS
    {
        Vector3 m_pos{};          ///< the middle of the track
        Vector3 m_fwd{};          ///< along it (level)
        float   m_grade = 0.0f;   ///< rise over run
    };

    int             m_index = 0;       ///< which venue
    BiathlonVenueS  m_spec{};          ///< the venue
    std::vector<PointS> m_lap;         ///< every metre of the lap (closed)
    std::vector<PointS> m_loop;        ///< every metre of the penalty loop (closed)
    float           m_lapLength = 900.0f;   ///< the lap (m)
    float           m_rangeAt = 860.0f;     ///< where the athletes leave the lap for the range
    float           m_rejoinAt = 885.0f;    ///< where they come back onto it
    Vector3         m_mat{};           ///< the player's mat
    Vector3         m_plates{};        ///< his target plate (50 m ahead of the mat)
    float           m_groundY = 0.0f;  ///< the stadium's height
    float           m_half = 63.0f;    ///< the stadium straight's half length (m)

    // The snow: heights on a grid (the mesh is made of it, ground() reads it the same way).
    std::vector<float> m_hf;           ///< heights, row by row (z), each row along x
    float           m_hfX0 = 0.0f;     ///< the grid's first x
    float           m_hfZ0 = 0.0f;     ///< ... first z
    float           m_hfCell = 2.5f;   ///< its spacing (m)
    int             m_hfNx = 0;        ///< points along x
    int             m_hfNz = 0;        ///< ... along z

    // Scenery.
    Mesh     m_ground = {};    ///< snow
    Mesh     m_track = {};     ///< the groomed lap and the penalty loop
    Mesh     m_trees = {};     ///< forest
    Mesh     m_stadium = {};   ///< stands, range, mats, target wall, start arch, fences
    Mesh     m_signs = {};     ///< the sponsors' boards along the straight, the arch's banners (SurfaceE::SIGN)
    Mesh     m_lamps = {};     ///< floodlights (at night)
    std::vector<BeamS> m_floods;   ///< their beams
    Mesh     m_disc = {};      ///< a target (a flat disc)
    Mesh     m_ski = {};       ///< a ski
    Mesh     m_pole = {};      ///< a pole (along -y from the fist)
    Mesh     m_rifle = {};     ///< the rifle (along +z from the butt plate)
    Mesh     m_strap = {};     ///< the sling (stretched between two points)
    Vector3  m_zone{};         ///< where the floodlights reach
    Fans     m_fans;           ///< animated fans in the stadium
    ResortDressing m_dress;    ///< the Nordic combined's resort: village, lifts and forest round the loop
    const ResortS *m_resort = nullptr;   ///< ... the resort (null: the classic forest)
    int            m_gfx = 2;            ///< the graphics level it was built for
    VideoWall m_tv;             ///< the video wall, the TV cranes and cameramen, the photographers
    Sideline  m_people;         ///< the starter and a coach at the line (Sideline.h)
    Sideline  m_rangePeople;    ///< the range's officials behind the mats, the coaches at their scopes beside it
    Snowfall m_snowfall;       ///< flakes around the camera
    LightS   m_light;          ///< the light

    // The athlete.
    PhaseE  m_phase = PhaseE::START;   ///< where the race is
    int     m_lapNo = 0;               ///< 0, 1, 2
    float   m_s = 0.0f;                ///< metres along the lap (or the loop)
    float   m_v = 0.0f;                ///< speed (m/s)
    float   m_pulse = 75.0f;           ///< heart rate (bpm)
    Breath  m_breathClouds;            ///< the breath clouds in the cold
    bool    m_sour = false;            ///< over the limit: weak until the pulse comes down
    float   m_effort = 0.0f;           ///< the work of the last seconds over full power (0 .. 1)
    float   m_sinceStroke = 1.0f;      ///< seconds since the last push-off
    int     m_side = 0;                ///< the ski the weight went onto last: -1 left, +1 right (0 none yet)
    int     m_strokes = 0;             ///< push-offs so far (the figure starts a stride with each)
    int     m_stickSide = 0;           ///< where the stick is: -1 left, +1 right, 0 middle
    float   m_quality = 0.0f;          ///< how well the last push was timed (0 .. 1)
    int     m_timing = 0;              ///< the last push: 0 on the beat, -1 early, 1 late, 2 the same ski twice
    float   m_flow = 0.0f;             ///< the rhythm held: good pushes in a row raise it (0 .. 1)
    float   m_power = 0.0f;            ///< the pushes' work, fading (W)
    float   m_push = 0.0f;             ///< the push's force now (N), fading
    float   m_strokeFlash = -1.0f;     ///< seconds since the last push (the HUD's flash)
    float   m_window = 0.14f;          ///< how exact the timing must be (s, by the difficulty)
    CueVerdictE m_cueStroke = CueVerdictE::NONE;   ///< how the last push met the beat (the word shown in the Nordic combined)
    bool    m_windowFelt = false;      ///< the pad has ticked for the window open now (once a stride)
    bool    m_closeup = false;         ///< --closeup: the camera close beside the athlete
    bool    m_tuck = false;            ///< downhill tuck
    float   m_fallT = -1.0f;           ///< a fall: the tuck too fast through a downhill bend; seconds since (below 0: none)
    float   m_fallV = 0.0f;            ///< ... the speed it began with
    int     m_falls = 0;               ///< falls in the race
    bool    m_bendWarn = false;        ///< in the tuck, a bend ahead that would throw him (the warning shown)
    float   m_time = 0.0f;             ///< the race clock
    float   m_phaseTime = 0.0f;        ///< seconds in the phase
    float   m_maxPulse = 0.0f;         ///< the race's highest pulse
    int     m_stage = 0;               ///< the shooting: 0 prone, 1 standing
    RangeS  m_rg;                      ///< the stage at the range (BiathlonRange.h)
    CueVerdictE m_shotVerdict = CueVerdictE::NONE;   ///< how the last shot met the ring
    float   m_shotAge = 9.0f;          ///< seconds since it
    int     m_misses = 0;              ///< misses in the race
    int     m_loopsLeft = 0;           ///< penalty loops still to ski
    bool    m_triggerArmed = true;     ///< the right trigger has come back below half since its last shot
    float   m_aiTimer = 0.0f;          ///< the computer's time on a target (the demo: when it fires)
    float   m_aiError = 0.0f;          ///< the computer's error in the ring's timing for this shot (s)
    float   m_ready = 2.75f;           ///< seconds at the mat before the rifle is at the cheek (getting down)
    float   m_upAt = -1.0f;            ///< the phase's time when he got up from the mat (-1 not yet)
    float   m_onMat = 0.0f;            ///< how far the figure is lifted onto the mat's top (m)
    Vector3 m_pos{};                   ///< the athlete's feet
    float   m_yaw = 0.0f;              ///< his heading
    Vector3 m_from{}, m_to{};          ///< a transfer (onto the mat, back onto the track)
    float   m_flash = -1.0f;           ///< seconds since the last shot (the muzzle and the result)
    bool    m_lastHit = false;         ///< it hit
    float   m_cheer = 0.0f;            ///< the crowd's mood

    // The athlete's figure.
    int       m_body = 0;                        ///< 0 male, 1 female
    SkiTracks m_tracks;                          ///< the skis' tracks in the snow
    Biathlete m_athlete;                         ///< the pose, the skis, the poles, the rifle
    Color     m_suit = { 30, 90, 210, 255 };     ///< the race suit

    // The race.
    Race  m_race;                  ///< the field and the turns
    SplitBoard m_board{ 4 };       ///< the television's split banners: the range's entries and exits, the Nordic combined's laps

    bool m_event = false;       ///< one competition of the winter games
    bool m_eventOver = false;   ///< ... over, its result seen
    float m_reference = 420.0f;    ///< the computer's clean race (s)
    int   m_human = 0;             ///< the player racing now
    int   m_players = 1;           ///< one or two
    int   m_difficulty = 1;        ///< the field's strength
    bool  m_female = false;        ///< women's or men's field
    bool  m_demo = false;          ///< the computer races
    bool  m_nordic = false;        ///< the Nordic combined's race: no shooting, a pursuit start
    int   m_laps = 3;              ///< laps of the race (2 in a relay leg)
    int   m_shootLaps = 2;         ///< laps that end at the range (the first ones)
    bool  m_tutorialOn = false;    ///< "Erste Schritte" runs: the first lap starts 250 m before the range
    bool  m_relay = false;         ///< the mixed relay: four legs of two laps, spare rounds, the tag zone
    int   m_leg = 0;               ///< the leg on now (0 .. 3)
    int   m_firstLeg = 3;          ///< the first leg the player skis
    int   m_lastLeg = 3;           ///< the last one (the relay's legs in between and before are the team mates')
    int   m_legChoice = 0;         ///< the start's choice: 0 the last leg, 1 the third, 2 the second, 3 the first, 4 all four
    float m_legRef = 300.0f;       ///< a leg of the computer (s)
    float m_mateLeg = 330.0f;      ///< a leg of the player's team mates (s)
    float m_tagLoss = 0.0f;        ///< what the tags cost so far (s)
    CueVerdictE m_tagVerdict = CueVerdictE::NONE;   ///< how the last tag met the ring
    float m_tagAge = 9.0f;         ///< seconds since it
    bool  m_tagged = false;        ///< the tag of this leg has been given
    float m_tagUntil = 9.0f;       ///< seconds until the athlete is at the line (the ring)
    Biathlete m_mate;              ///< the next leg's athlete waiting at the line, then away
    float m_mateS = 0.0f;          ///< his place along the lap (m)
    float m_mateV = 0.0f;          ///< his speed (m/s)
    float m_mateSince = 0.0f;      ///< seconds since his last push
    int   m_mateSide = 1;          ///< his last push's side
    int   m_mateStrokes = 0;       ///< his pushes
    float m_mateLat = 1.6f;        ///< how far he stands beside the track (m)
    float m_legStart = 0.0f;       ///< the race clock when the leg began
    float m_legTimes[4] = {};      ///< the legs' times (s; the team mates' are estimates)
    int   m_design = 0;            ///< player one's look
    NordicS m_pursuit;             ///< its starting order
    bool  m_newBest = false;       ///< the race was the best

    // The training drill: only a stage at the range, ten times (prone and standing in turn); the hits after each.
    bool        m_drill = false;       ///< the drill runs instead of the race
    DrillSeries m_drillSeries;         ///< its tries
    float       m_drillLook = -1.0f;   ///< seconds the last stage's hits have been shown (-1: the stage runs)
    float       m_lastShotAt = 0.0f;   ///< the race clock at the last shot (the drill: the stage's time)

    // View.
    ChaseCam m_chase;         ///< the low chase camera on the skis (SpeedFeel.h)
    bool     m_chaseOn = false;   ///< it was in use last frame
    Camera3D m_cam = {};      ///< the camera

public:
    Camera3D *camera() override { return &m_cam; }
    int       activeHuman() const override { return m_human; }

private:
    Vector3  m_camPos{};      ///< smoothed position
    Vector3  m_camTarget{};   ///< smoothed target
    float    m_fov = 60.0f;   ///< smoothed field of view
    float    m_clock = 0.0f;  ///< seconds since built
    bool     m_done = false;  ///< back to the menu
    Rng      m_rng{ 2024 };   ///< randomness

    /** @brief Sets up the split banners for a run (the points, their names, the leader's times). */
    void setupSplits();
    /**
     * @brief The athlete reaches a point of the race: the banner goes up (not in the drill).
     * @param[in] k  the point (see setupSplits())
     */
    void splitPoint( int k );

    /**
     * @brief Only the course and the athlete's physics (simulate()).
     * @param[in] venue  which venue
     */
    explicit Biathlon( int venue );

    /**
     * @brief Only the course and the athlete's physics of a venue that is not in the list (the Nordic combined's).
     * @param[in] spec  the venue
     */
    explicit Biathlon( const BiathlonVenueS &spec );

    /** @brief Lays out the lap, the penalty loop and the stadium. */
    void buildCourse();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /** @brief A new race: a new field, the first player up. */
    void newRace();
    /** @brief The athlete at the start line. */
    void reset();
    /** @brief The drill's next stage: on the mat at once, the pulse of an arrival, prone or standing in turn. */
    void drillStage( SportContextS &c );

    /**
     * @brief A stage at the range begins: how the crosshair is aimed (the difficulty and the option "Hilfen"), the rounds.
     * @param[in] c     the context (the option)
     * @param[in] wait  seconds until the first shot can go (getting down)
     */
    void beginRange( const SportContextS &c, float wait );

    /**
     * @brief A shot went off: the flash, the ring's word, sound, pad, commentary.
     * @param[in,out] c      the context
     * @param[in]     until  seconds from the shot to the ring's beat (positive: early)
     */
    void onShot( SportContextS &c, float until );

    /** @brief The relay: the legs the start's choice means, the first one up. */
    void chooseLegs();
    /** @brief The relay: the athlete's body for the leg on (two women, then two men). */
    void setLegBody();
    /**
     * @brief The relay: the tag is given.
     * @param[in,out] c      the context
     * @param[in]     until  seconds from the tap to the line (positive: early; below -0.05: not tapped, late)
     */
    void tagNow( SportContextS &c, float until );
    /**
     * @brief The relay: the next leg is the player's, the athlete there is away.
     * @param[in,out] c  the context
     */
    void nextLeg( SportContextS &c );
    /**
     * @brief The race is over for the player: the standings, the record, the cheering.
     * @param[in,out] c  the context
     */
    void finishRace( SportContextS &c );
    /**
     * @brief The relay's next athlete waiting at the line, then away.
     * @param[in] figure  the bodies
     * @param[in] dt      seconds
     */
    void updateMate( const Figure &figure, float dt );
    /**
     * @brief Draws one athlete: body, hat, skis, poles, rifle, sling.
     * @param[in,out] c       the context
     * @param[in]     a       his pose
     * @param[in]     body    0 male, 1 female
     * @param[in]     suit    the suit's colour
     * @param[in]     bib     the start number
     * @param[in]     rifle   he carries the rifle
     */
    void drawAthlete( SportContextS &c, const Biathlete &a, int body, Color suit, int bib, bool rifle,
                      const LooksS &looks = {} );

    /**
     * @param[in] s  metres along the lap (wraps)
     * @return the track there
     */
    PointS at( float s ) const;
    /**
     * @param[in] s  metres along the penalty loop (wraps)
     * @return the loop there
     */
    PointS atLoop( float s ) const;
    /**
     * @param[in] s     metres along the lap or the loop
     * @param[in] loop  the penalty loop
     * @return how the track turns there (rad per metre, + to the left; over a few metres)
     */
    float curveAt( float s, bool loop = false ) const;
    /** @return how hard a downhill bend may push the tuck out before the skis go (m/s^2, by the difficulty) */
    float bendGrip() const;
    /**
     * @param[in] seconds  how far ahead (at the speed now)
     * @return a downhill bend there would throw a skier in the tuck at this speed
     */
    bool hotAhead( float seconds ) const;
    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return the snow's height there
     */
    float ground( float x, float z ) const;
    /**
     * @param[in] x  world x
     * @param[in] z  world z
     * @return how far the point is outside the stadium's level ground (0 inside; m)
     */
    float outsideStadium( float x, float z ) const;
    /** @brief The snow's height grid: level in the stadium, exactly under the track along it, hills away from it. */
    void buildTerrain();

    /** @return when the next push should come after the last (s): quicker uphill and when slow */
    float beat() const;

    /**
     * @brief A push-off: the weight onto one ski, the other leg pushes; what it gives depends on its timing.
     * @param[in] side  the ski the weight goes onto: -1 left, +1 right
     */
    void stroke( int side );

    /**
     * @brief One physics step on the skis: the push fading, gravity along the slope, friction, the air; the heart.
     * @param[in] tuck   the downhill tuck
     * @param[in] grade  the slope (rise over run)
     * @param[in] dt     seconds
     */
    void ski( bool tuck, float grade, float dt );

    /**
     * @brief The computer's rhythm: a push on the beat (a little later when the pulse is high, calmer before the
     *        range), the tuck downhill.
     * @param[out] push  push now
     * @param[out] side  onto which ski
     * @param[out] tuck  the tuck
     */
    void autoSki( bool &push, int &side, bool &tuck ) const;

    /** @return the distance to the next shooting or to the finish (m) */
    float toGo() const;
    /** @return the hit radius of the stage (mm) */
    float hitRadius() const { return m_rg.radius(); }
    /**
     * @param[in] i  a target
     * @return its middle on the plate (mm)
     */
    static Vector2 target( int i ) { return RangeS::target( i ); }


    /**
     * @brief Poses the athlete: skating, the tuck, prone or standing at the range, standing at the finish.
     * @param[in] figure  the bodies and clips
     * @param[in] dt      seconds
     */
    void updateAthlete( const Figure &figure, float dt );

    /**
     * @brief The camera follows.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );

    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );

    /**
     * @brief The scope at the range: the plate, the five targets, the swaying crosshair.
     * @param[in,out] c      what the game hands over
     * @param[in]     inset  small in a corner (the close camera: the athlete stays in sight)
     */
    void drawScope( SportContextS &c, bool inset );

    /** @return the scope is up: the rifle at the cheek, the shots not yet over */
    bool scopeUp() const;

    /** @return seconds getting up from the mat takes (prone longer) */
    float upTime() const;
};

}   // namespace coldgold
