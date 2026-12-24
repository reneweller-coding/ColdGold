/**
 * @file BigAir.h
 * @brief Snowboard big air: one big kicker (a steel scaffold ramp in a city at night, or a hill's kicker in a resort of the
 *        pool), a gap, a landing hill; three runs, a trick each. The rider calls his trick before he drops in (which way to
 *        turn, how far, the grab), presses the action button as a ring closes at the lip and keeps it held while the board
 *        turns, lets go when the counter shows the wanted turn, holds the second button for the grab and taps the action
 *        button again as the landing's ring closes. Five judges mark difficulty, execution, amplitude and style (the
 *        highest and the lowest struck); the best two scores of the three runs in different directions count.
 *        Qualification of twenty, a final of twelve.
 * @author Rene Weller
 */
#pragma once

#include "Fans.h"
#include "KissCry.h"
#include "LightBeams.h"
#include "TrickReplay.h"
#include "ResortDress.h"
#include "Snowboard.h"
#include "SnowboardBody.h"
#include "SnowFx.h"
#include "Snowfall.h"
#include "SpeedFeel.h"
#include "Sport.h"
#include "SportRegistry.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a big air venue's surroundings are. */
enum class BigAirStyleE : int
{
    MOUNTAIN = 0,   ///< a kicker built on a hillside in a resort
    STADIUM = 1,    ///< a scaffold ramp over a stadium, stands on both sides of the landing
    TOWERS = 2,     ///< a scaffold ramp between high-rises, a square of fans
    HARBOUR = 3,    ///< a scaffold ramp on a quay, cranes and containers
    DOME = 4        ///< a scaffold ramp in front of a dome, a ring of lit banners
};

/** @brief One venue: its resort, its light, its kicker. */
struct BigAirVenueS
{
    const char  *m_name;       ///< its name (the record's key)
    const char  *m_resort;     ///< the pool's resort
    int          m_light;      ///< its weather (WeatherE)
    BigAirStyleE m_style;      ///< what surrounds it
    unsigned     m_seed;       ///< its own randomness
    float        m_speed;      ///< the speed at the lip (m/s)
    float        m_inAngle;    ///< the in-run's slope (degrees)
    float        m_lipAngle;   ///< the lip's angle (degrees)
    float        m_landAngle;  ///< the landing hill's slope (degrees)
    float        m_drop;       ///< the lip above the landing's top (m)
    float        m_landLen;    ///< the landing hill's length along x (m)
    const char  *m_noteDe;     ///< a line about it, German
    const char  *m_noteEn;     ///< ... English

    /** @return the line in the language in use */
    const char *note() const;
};

/** @return Snowboard Big Air: its entry for the menu, the game and the checks */
const SportInfoS &bigAirInfo();

/** @return the venues (appended only: the records are keyed by name) */
const std::vector<BigAirVenueS> &bigAirVenues();

/** @brief Big air. */
class BigAir : public Sport
{
public:
    /**
     * @brief A jump without a window: a rider with the given hands flies a trick (the checks).
     * @param[in] venue   which venue
     * @param[in] trick   the trick called
     * @param[in] human   how his hands are
     * @param[in] diff    the difficulty (0 .. 2)
     * @param[in] assist  the beginner's helps (the landing and the grab)
     * @param[in] seed    the small errors
     * @return what the jump showed
     */
    static BoardRunS simulate( int venue, const BoardTrickS &trick, const BoardHumanS &human, int diff, bool assist, unsigned seed );

    /**
     * @param[in] venue  which venue
     * @return the speed at the lip the in-run really gives (m/s)
     */
    static float lipSpeed( int venue );

    /**
     * @brief Where a good jump comes down.
     * @param[in]  venue    which venue
     * @param[out] landing  where the board touches down after a perfect take-off (x)
     * @param[out] deck     where the landing hill begins (x)
     * @param[out] air      the flight's time (s)
     */
    static void landingZone( int venue, float &landing, float &deck, float &air );

    /**
     * @brief Builds the site.
     * @param[in,out] c      what the game hands over
     * @param[in]     place  which venue
     */
    BigAir( SportContextS &c, int place );
    ~BigAir() override;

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
    /** @brief Where the run is. */
    enum class PhaseE
    {
        PICK,      ///< at the top: the trick is called
        INRUN,     ///< down the ramp to the lip
        AIR,       ///< flying (and the landing's ring)
        OUTRUN,    ///< landed, riding out
        RESULT     ///< the judges' marks
    };

    /** @brief Only the site and the physics (simulate()). */
    explicit BigAir( int place );

    // The site.
    int                m_place = 0;             ///< the venue
    BigAirVenueS       m_spec{};                ///< ... its table row
    const ResortS     *m_resort = nullptr;      ///< its resort
    std::vector<float> m_y;                     ///< the snow's height along x, every 10 cm
    float              m_x0 = -200.0f;          ///< where m_y starts
    float              m_xEnd = 0.0f;           ///< where it ends
    float              m_deck = 0.0f;           ///< where the landing hill begins (x)
    float              m_yLip = 0.0f;           ///< the lip's height
    float              m_yDeck = 0.0f;          ///< the landing hill's top
    float              m_startX = -80.0f;       ///< where the rider starts
    float              m_lipSpeed = 22.0f;      ///< the speed at the lip
    bool               m_scaffold = false;      ///< a steel ramp (else a hill's kicker)
    Mesh               m_snow = {};             ///< the lane: in-run, kicker, landing, outrun
    Mesh               m_sides = {};            ///< the ground beside it
    Mesh               m_far = {};              ///< the far terrain
    Mesh               m_steel = {};            ///< scaffold, stands, masts, boxes
    Mesh               m_signs = {};            ///< boards and banners
    Mesh               m_lamps = {};            ///< floodlights and lit windows
    std::vector<BeamS> m_floods;                ///< the floodlights' beams
    Mesh               m_marks = {};            ///< dye lines on the snow
    ResortDressing     m_dress;                 ///< the resort's village, lifts, forest, towers
    Fans               m_fans;                  ///< the crowd
    LightS             m_light;                 ///< the light
    Snowfall           m_snowfall;              ///< flakes round the camera
    float              m_panoramaY = 0.0f;      ///< the foot of the painted mountains
    int                m_gfx = 2;               ///< graphics tier
    unsigned           m_jumps = 0;             ///< runs done (the judges' randomness)

    // The rider.
    PhaseE       m_phase = PhaseE::PICK;       ///< where the run is
    float        m_phaseTime = 0.0f;           ///< seconds in it
    BoardTrickS  m_trick;                      ///< the trick called
    float        m_s = 0.0f;                   ///< on the ramp: x
    float        m_v = 0.0f;                   ///< speed along the snow
    Vector3      m_pos{};                      ///< in the air: the centre of mass; else the board on the snow
    Vector3      m_vel{};                      ///< velocity in the air
    BoardAir     m_air;                        ///< the turn, the grab, the landing's ring
    BoardPilot   m_pilot;                      ///< the computer's hands (the demo)
    float        m_popQ = 0.0f;                ///< the take-off's quality
    CueVerdictE  m_popVerdict = CueVerdictE::NONE;   ///< its word
    float        m_popAge = 9.0f;              ///< seconds since the word
    bool         m_popTapped = false;          ///< the take-off's press is made
    float        m_apex = 0.0f;                ///< the highest point above the lip so far
    float        m_airTime = 0.0f;             ///< seconds in the air
    float        m_distance = 0.0f;            ///< where the flight comes down
    float        m_accum = 0.0f;               ///< physics time not stepped yet
    float        m_crouch = 0.5f;              ///< the crouch (pose)
    float        m_absorb = 0.0f;              ///< the landing's compression
    float        m_slide = 0.0f;               ///< a fall: sliding
    float        m_fallClock = -1.0f;          ///< seconds since a real fall began (Tumble.h; below 0: none)
    bool         m_tapWait = false;            ///< a press waits for the next physics step
    bool         m_landedNow = false;          ///< the board has just touched down (the frame's knock)
    bool         m_apexNoted = false;          ///< this flight's top has been noted for the recap (Highlights.h)
    bool         m_popNoted = false;           ///< ... and its take-off
    bool         m_judged = false;             ///< the judges have just marked the run (the frame hands it on)
    bool         m_judgedRun = false;          ///< this run has been marked
    TrickReplay  m_replay;                     ///< the run's replay after it (TrickReplay.h) ...
    bool         m_replayed = false;           ///< ... shown for this run
    bool         m_pickFresh = true;           ///< the menu has just opened: it starts with the remembered trick
    bool         m_altWas = false;             ///< the second button was down last frame
    BoardRunS    m_run;                        ///< what the run showed
    BoardScoreS  m_score;                      ///< its marks
    bool         m_newBest = false;            ///< the run is the best here
    float        m_cheer = 0.0f;               ///< the crowd's mood
    float        m_clock = 0.0f;               ///< seconds since the site was built

    SnowFx       m_fx;                         ///< the landing's snow and the stop's in the finish (SnowFx.h)
    bool         m_braked = false;             ///< the stop in the finish has thrown its snow

    // The competition.
    BoardEvent m_event;                  ///< the field, the rounds, the players' turns
    int        m_human = 0;              ///< the player riding now
    int        m_players = 1;            ///< one or two players
    int        m_difficulty = 1;         ///< 0 beginner .. 2 pro
    bool       m_female = false;         ///< women's or men's field
    bool       m_demo = false;           ///< the computer rides
    bool       m_eventMode = false;      ///< one competition of the winter games
    int        m_quick = 0;              ///< the short form (Sport.h): the final alone (2: one run)
    bool       m_eventOver = false;      ///< ... over
    bool       m_done = false;           ///< back to the menu
    bool       m_closeup = false;        ///< the camera orbits close
    float      m_closeAngle = 0.0f;      ///< ... --angle: from one side only (degrees)
    bool       m_goofy[2] = { false, true };   ///< each player's stance
    bool       m_assistLand = false;     ///< the beginner's landing
    bool       m_assistGrab = false;     ///< the beginner's grab
    int        m_jumpRound = 0;          ///< the round this run is in
    int        m_jumpAttempt = 0;        ///< ... its run
    OutfitS    m_outfit;                 ///< the rider's look
    SnowboardBody m_body;                ///< the rider's body
    KissCry       m_kiss;                ///< the kiss and cry at the end of the outrun
    float         m_kissT = -1.0f;       ///< seconds since the result began (the kiss and cry first; below 0: none)
    float         m_kissMood = 0.0f;     ///< the coach's mood at the score
    float         m_kissLen = KissCry::Show;   ///< the tables wait so long (after a fall: until the rider is up)
    bool          m_kissCut = false;     ///< the body's next pose cuts to the bench
    Rng        m_rng{ 2718 };            ///< the judges' views
    Rng        m_lucky{ 99 };            ///< the computer rider's errors
    bool       m_tutorialOn = false;     ///< "Erste Schritte" is on

    // The camera.
    Camera3D m_cam = {};          ///< the camera
    ChaseCam m_chase;             ///< the in-run's chase camera
    Vector3  m_camPos{};          ///< smoothed position
    Vector3  m_camTarget{};       ///< smoothed target
    float    m_fov = 50.0f;       ///< smoothed field of view
    bool     m_camCut = true;     ///< the next frame cuts

    /** @return the venue's name */
    std::string venueName() const { return m_spec.m_name; }
    /** @brief Builds the snow's profile and the start. */
    void buildProfile();
    /** @brief The result begins: the kiss and cry (after a fall: the rider getting up) before the tables. */
    void startResult();
    /** @brief Builds the meshes. */
    void buildMeshes();
    /**
     * @param[in] x  along
     * @return the snow's height on the lane's line
     */
    float groundY( float x ) const;
    /**
     * @param[in] x  along
     * @return the snow's slope (degrees, above 0 falling)
     */
    float slopeAt( float x ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the terrain's height anywhere
     */
    float terrainY( float x, float z ) const;
    /**
     * @param[in] x  along
     * @return the lane's half width there
     */
    float halfWidth( float x ) const;
    /**
     * @brief The flight from a take-off, flown on in the same steps the real flight takes.
     * @param[in]  pos     the centre of mass
     * @param[in]  vel     the velocity
     * @param[out] time    seconds to the touchdown
     * @param[out] apex    the highest point above the lip
     * @param[out] landX   where the board touches down
     */
    void predictFlight( Vector3 pos, Vector3 vel, float &time, float &apex, float &landX ) const;

    /** @brief A new competition. */
    void newEvent();
    /** @brief The next run: the player up at the top. */
    void toTop();
    /** @brief Leaves the start. */
    void push();
    /**
     * @brief One physics step.
     * @param[in] c  the hands (the action button's press: the take-off's ring on the ramp, the landing's ring in the air)
     */
    void step( const BoardCtrlS &c );
    /** @brief The take-off at the lip. */
    void takeOff();
    /** @brief The touchdown. */
    void touchDown();
    /** @brief The run is over: the judges. */
    void judge();
    /** @return the demo's trick for this run */
    BoardTrickS demoTrick() const;
    /**
     * @param[in] c  the context
     * @return the trick the menu starts with
     */
    BoardTrickS defaultTrick( SportContextS &c ) const;
    /** @return the seconds until the lip */
    float untilLip() const;
    /** @return the rider in the world */
    Matrix bodyMatrix() const;
    /** @return the body's pose for this moment */
    BoardPoseS pose() const;
    /**
     * @brief The camera.
     * @param[in] dt  seconds
     */
    void updateCamera( float dt );
    /** The television camera's lateral position (signed by the side the rider's chest faces). */
    float sideZ( float side ) const;
    /** @return the rows of the stands on each side of the landing */
    int standRows() const;
    /**
     * @param[in] row  a row of the stands (0 nearest the lane)
     * @return its distance from the lane's middle (on either side)
     */
    float standZ( int row ) const;
    /**
     * @param[in] row  a row of the stands
     * @param[in] x    along
     * @return the height of its top there (a mountain's stands follow the slope; a city's stand level on the floor)
     */
    float standTop( int row, float x ) const;
    /**
     * @param[in] x  along
     * @param[in] z  across
     * @return the highest thing there a camera must look over: the ground, the stands, the judges' tower
     */
    float sightY( float x, float z ) const;
    /**
     * @param[in] x  along
     * @return the least height of a camera beside the stands there (a mountain's tower over the people), or far below
     */
    float cameraTower( float x ) const;
    /**
     * @param[in] pos     a camera's place
     * @param[in] target  what it looks at
     * @return the place raised so the view clears the stands, the tower and the banks on the way
     */
    Vector3 clearView( Vector3 pos, Vector3 target ) const;
    /**
     * @brief The menu's input: direction, turn, family, grab.
     * @param[in,out] c   the context
     * @param[in]     in  the controls
     */
    void pickInput( SportContextS &c, const InputS &in );
    /**
     * @brief Dresses the rider of a player.
     * @param[in] human  a player
     */
    void dress( int human );
    /**
     * @brief The HUD.
     * @param[in,out] c  what the game hands over
     */
    void drawHud( SportContextS &c );
    /**
     * @brief The trick's menu at the top of the ramp.
     * @param[in,out] c  what the game hands over
     */
    void drawPick( SportContextS &c );
    /**
     * @brief The ring at the lip, the turn's counter, the grab and the landing's ring.
     * @param[in,out] c  what the game hands over
     */
    void drawAirHud( SportContextS &c );
};

/** @return how many venues */
int bigAirPlaces();

/**
 * @brief The big air's checks (SnowboardCheck.cpp).
 * @param[in,out] v  the verdict
 */
void checkBigAir( VerdictS &v );

/**
 * @param[in] place  a venue
 * @return its name
 */
std::string bigAirPlaceName( int place );

}   // namespace coldgold
