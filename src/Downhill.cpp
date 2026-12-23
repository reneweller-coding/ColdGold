/**
 * @file Downhill.cpp
 * @brief The downhill: course, scenery, racer, camera, sound, HUD.
 * @author Rene Weller
 */
#include "Downhill.h"

#include "Boards.h"
#include "Broadcast.h"
#include "Commentary.h"
#include "GhostShare.h"
#include "Highlights.h"

#include "Career.h"
#include "Lang.h"
#include "ResultBoard.h"
#include "Steam.h"
#include "Physics.h"
#include "Puff.h"
#include "Props.h"
#include "Rumble.h"
#include "SpeedFeel.h"
#include "Tutorial.h"

#include <rlgl.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <unordered_map>

namespace coldgold
{

namespace
{

constexpr float Step = 1.0f / 240.0f;        ///< physics step (s)
constexpr float RacerMass = 90.0f;           ///< kg with the gear
constexpr float TuckDrag = 0.19f;            ///< Cd A in the tuck (m^2)
constexpr float UprightDrag = 0.58f;         ///< Cd A standing up (m^2)
bool            g_humanStep = false;         ///< the step being taken is the player's (a career's tuck skill counts only for him)

/** @return the tuck's drag area: the career's skill makes the player's a little smaller */
float tuckDrag()
{
    return g_humanStep ? TuckDrag * careerBoost().m_tuckDrag : TuckDrag;
}
constexpr float Friction = 0.032f;           ///< skis on hard snow
constexpr float NetMargin = 2.5f;            ///< the safety net beyond the piste's edge (m)
// A jump: the slope eases into a flat kicker, beyond its lip the ground drops away 16 degrees steeper and steepens on
// under the flight, so the racer flies 30 to 70 m (the faster the farther) and lands softly on the slope.
constexpr float JumpRunUp = 30.0f;           ///< the kicker before the lip (m)
constexpr float KickerSlope = 8.0f;          ///< its slope (degrees)
constexpr float LipDrop = 16.0f;             ///< the ground beyond the lip: this much steeper (degrees)
constexpr float LandingSlope = 27.0f;        ///< ... steepening to this over 45 m (degrees)
constexpr float LandingLength = 90.0f;       ///< the landing slope (m), then 60 m back into the course
constexpr float HardLanding = 9.5f;          ///< into the slope faster than this (m/s): a fall

}   // namespace

const std::vector<CourseS> &downhillCourses()
{
    // Version 2 (Cold Gold 0.2): about as long as real World Cup downhills (2.9 to 4.4 km, close to two minutes) and
    // as fast (a mean of 13 degrees or so, top speeds near 150 km/h). Version 3: no short courses (3.4 km at least),
    // and the jumps are real kickers (flights of 30 to 70 m).
    static const std::vector<CourseS> courses = {
        { "Teufelsgrat", "3,6 km \xC2\xB7 drei Spr\xC3\xBC" "nge \xC2\xB7 der Klassiker", 3600.0f, 12.5f, 17.0f, { 85.0f, 38.0f, 12.0f },
          { 360.0f, 160.0f, 60.0f }, 0, { 930.0f, 2020.0f, 2500.0f }, 1, 3, "3.6 km \xC2\xB7 three jumps \xC2\xB7 the classic", nullptr, "Hochalpen, AUT" },
        { "L\xC3\xA4rchenhang", "3,4 km \xC2\xB7 breit und fl\xC3\xBCssig \xC2\xB7 zum Einfahren", 3400.0f, 11.0f, 22.0f,
          { 110.0f, 30.0f, 6.0f }, { 420.0f, 180.0f, 66.0f }, 1, { 920.0f, 2030.0f }, 2, 3,
          "3.4 km \xC2\xB7 wide and flowing \xC2\xB7 to warm up", nullptr, "Voralpen, GER" },
        { "Eisnadel", "3,4 km \xC2\xB7 steil, schmal, vier Spr\xC3\xBC" "nge \xC2\xB7 im Schneetreiben", 3400.0f, 15.0f, 14.0f,
          { 70.0f, 45.0f, 18.0f }, { 300.0f, 125.0f, 50.0f }, 3, { 730.0f, 1650.0f, 2130.0f, 2780.0f }, 3, 3,
          "3.4 km \xC2\xB7 steep, narrow, four jumps \xC2\xB7 driving snow", nullptr, "Dolomiten, ITA" },
        { "Mondscheinpiste", "3,4 km \xC2\xB7 Nachtrennen unter Flutlicht \xC2\xB7 zwei Spr\xC3\xBC" "nge", 3400.0f, 12.5f, 16.0f,
          { 75.0f, 32.0f, 10.0f }, { 320.0f, 135.0f, 52.0f }, 2, { 1680.0f, 2850.0f }, 4, 3,
          "3.4 km \xC2\xB7 night race under floodlights \xC2\xB7 two jumps", nullptr, "Talstadt, SUI" },
        { "Gletscherpfeil", "4,4 km \xC2\xB7 die l\xC3\xA4ngste: Gleiten und Schuss \xC2\xB7 drei Spr\xC3\xBC" "nge", 4400.0f, 11.5f,
          19.0f, { 95.0f, 30.0f, 8.0f }, { 380.0f, 165.0f, 66.0f }, 0, { 450.0f, 1650.0f, 3630.0f }, 5, 3,
          "4.4 km \xC2\xB7 the longest: gliding and schuss \xC2\xB7 three jumps", nullptr, "Hochalpen, FRA" },
        { "Steilwand", "3,4 km \xC2\xB7 sehr steil, enge Kurven \xC2\xB7 f\xC3\xBC" "nf Spr\xC3\xBC" "nge", 3400.0f, 16.0f, 13.0f,
          { 60.0f, 48.0f, 20.0f }, { 250.0f, 105.0f, 44.0f }, 1, { 450.0f, 1150.0f, 1630.0f, 2140.0f, 2620.0f }, 6, 3,
          "3.4 km \xC2\xB7 very steep, tight curves \xC2\xB7 five jumps", nullptr, "Dolomiten, AUT" },
        // Round 5: six more mountains, each in a resort of the pool (Resort.h): its panorama, village, forest and light.
        { "Adlerhorst", "3,8 km \xC2\xB7 984 m Gef\xC3\xA4lle \xC2\xB7 breit und schnell \xC2\xB7 Rocky Mountains", 3800.0f, 11.5f, 21.0f,
          { 120.0f, 34.0f, 8.0f }, { 440.0f, 190.0f, 70.0f }, 0, { 600.0f, 1700.0f, 2900.0f }, 7, 1,
          "3.8 km \xC2\xB7 984 m drop \xC2\xB7 wide and fast \xC2\xB7 Rocky Mountains", "eagle_ridge", "", 1400.0f, 28.0f, 4.5f, 4.2f },
        { "Nebelzeder", "3,4 km \xC2\xB7 1038 m Gef\xC3\xA4lle \xC2\xB7 schmal im Zedernwald \xC2\xB7 Nebel", 3400.0f, 14.5f, 12.0f,
          { 55.0f, 42.0f, 16.0f }, { 270.0f, 115.0f, 48.0f }, 5, { 520.0f, 1380.0f, 2230.0f, 2900.0f }, 8, 1,
          "3.4 km \xC2\xB7 1038 m drop \xC2\xB7 narrow in the cedar forest \xC2\xB7 fog", "kasumidake", "", 1300.0f, 25.0f, 4.5f, 3.6f },
        { "Steinpass", "3,6 km \xC2\xB7 994 m Gef\xC3\xA4lle \xC2\xB7 f\xC3\xBCnf Spr\xC3\xBC" "nge \xC2\xB7 Pyren\xC3\xA4" "en", 3600.0f, 13.0f, 16.0f,
          { 90.0f, 36.0f, 14.0f }, { 330.0f, 150.0f, 58.0f }, 0, { 700.0f, 1450.0f, 2150.0f, 2900.0f, 3300.0f }, 9, 1,
          "3.6 km \xC2\xB7 994 m drop \xC2\xB7 five jumps \xC2\xB7 Pyrenees", "col_pierre_seche", "", 1350.0f, 27.0f, 4.5f, 4.0f },
        { "Nordlicht", "3,5 km \xC2\xB7 862 m Gef\xC3\xA4lle \xC2\xB7 Nachtrennen in Lappland \xC2\xB7 Flutlicht", 3500.0f, 11.8f, 19.0f,
          { 100.0f, 28.0f, 9.0f }, { 400.0f, 170.0f, 60.0f }, 2, { 1100.0f, 2300.0f }, 10, 1,
          "3.5 km \xC2\xB7 862 m drop \xC2\xB7 night race in Lapland \xC2\xB7 floodlights", "vaarakero", "", 1400.0f, 28.0f, 4.5f, 4.2f },
        { "Granitkamm", "3,7 km \xC2\xB7 1108 m Gef\xC3\xA4lle \xC2\xB7 steil, enge Kurven \xC2\xB7 Tatra", 3700.0f, 14.0f, 14.0f,
          { 70.0f, 46.0f, 20.0f }, { 290.0f, 120.0f, 50.0f }, 4, { 450.0f, 1250.0f, 2050.0f, 2850.0f }, 11, 1,
          "3.7 km \xC2\xB7 1108 m drop \xC2\xB7 steep, tight curves \xC2\xB7 Tatra", "skalna_hala", "", 1250.0f, 26.0f, 4.5f, 3.8f },
        { "Rosenzinne", "4,2 km \xC2\xB7 984 m Gef\xC3\xA4lle \xC2\xB7 lang, im Abendrot \xC2\xB7 Dolomiten", 4200.0f, 10.4f, 18.0f,
          { 105.0f, 32.0f, 10.0f }, { 410.0f, 170.0f, 64.0f }, 1, { 900.0f, 2100.0f, 3400.0f }, 12, 1,
          "4.2 km \xC2\xB7 984 m drop \xC2\xB7 long, in the evening glow \xC2\xB7 Dolomites", "cima_rosada", "", 1500.0f, 29.0f, 4.5f, 4.2f },
    };
    return courses;
}

CourseS giantSlalomCourse( const CourseS &downhill )
{
    CourseS c = downhill;
    c.m_length = downhill.m_gsLength;
    c.m_slope = clampf( downhill.m_slope - downhill.m_gsCut, 8.0f, 10.5f );
    c.m_width = downhill.m_width * 0.85f;
    c.m_amp[0] = downhill.m_amp[0] * 0.3f;
    c.m_amp[1] = downhill.m_amp[1] * 0.25f;
    c.m_amp[2] = 0.0f;
    c.m_jumps.clear();
    // Its line about it: the length and the number of gates (the notes live as long as the program).
    const int                       gates = static_cast<int>( ( c.m_length - 90.0f ) / downhill.m_gsGap ) + 1;
    static std::map<int, std::array<std::string, 2>> notes;
    std::array<std::string, 2> &n = notes[static_cast<int>( c.m_length ) * 100 + gates];
    if ( n[0].empty() )
    {
        // The English with a decimal point whatever the language (the translated ones find it as "# km · # gates ...").
        char km[16];
        std::snprintf( km, sizeof( km ), "%.2f", static_cast<double>( c.m_length / 1000.0f ) );
        n[0] = std::string( km ) + " km \xC2\xB7 " + std::to_string( gates ) + " Tore \xC2\xB7 zwei L\xC3\xA4ufe";
        n[1] = std::string( km ) + " km \xC2\xB7 " + std::to_string( gates ) + " gates \xC2\xB7 two runs";
        for ( char &ch : n[0] ) ch = ch == '.' ? ',' : ch;
    }
    c.m_note = n[0].c_str();
    c.m_noteEn = n[1].c_str();
    c.m_version = 1;
    return c;
}

namespace
{

/** @brief Adds one step to a tutorial. */
void tutStep( TutorialS &t, const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time,
              bool freeze = false )
{
    TutorialStepS s;
    s.m_de = de;
    s.m_en = en;
    s.m_show = show;
    s.m_done = done;
    s.m_input = in;
    s.m_slow = slow;
    s.m_time = time;
    s.m_freeze = freeze;
    t.m_steps.push_back( s );
}

}   // namespace

const TutorialS *downhillTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Abfahrt";
        tut.m_nameEn = "First steps: downhill";
        tutStep( tut, "Willkommen am Start! {action}: raus aus dem Starthaus.", "Welcome to the start! {action}: out of the gate.", "start", "go",
                 TutInputE::ACTION, 1.0f, 0.0f );
        tutStep( tut, "Anschieben: {action} im Rhythmus, etwa alle halbe Sekunde \xE2\x80\x93 nicht schneller, das bringt nichts.",
                 "Skate: {action} in a rhythm, about every half second \xE2\x80\x93 no faster, that gains nothing.", "go", "pushed", TutInputE::NONE, 0.6f, 0.0f );
        tutStep( tut, "Auf der Geraden in die Hocke: {action} gehalten. Hocke ist schnell, aber sie lenkt tr\xC3\xA4ger.",
                 "On a straight, tuck: hold {action}. Tucked is fast, but steers sluggishly.", "straight", "tucked", TutInputE::NONE, 0.6f, 0.0f );
        tutStep( tut, "Ein Tor! Halte {stick} zu seiner Seite, bis du durch bist. Die Linie f\xC3\xBChrt dich, du w\xC3\xA4hlst nur die Seite.",
                 "A gate! Hold {stick} towards its side until you are through. The line guides you, you only choose the side.", "gate", "passed",
                 TutInputE::NONE, 0.5f, 0.0f );
        tutStep( tut, "Ein Pfeil unten zeigt, auf welcher Seite das n\xC3\xA4" "chste Tor liegt. Ein verpasstes Tor kostet zwei Sekunden.",
                 "An arrow at the bottom shows which side the next gate lies on. A missed gate costs two seconds.", "", "", TutInputE::NONE, 1.0f, 6.0f );
        tutStep( tut, "Kuppe voraus: in der Hocke bleiben, der Fahrer stellt die Ski gerade und landet weich.",
                 "A crest ahead: stay tucked, the racer sets his skis straight and lands softly.", "jump", "", TutInputE::NONE, 0.7f, 5.0f );
        tutStep( tut, "Stick zur\xC3\xBC" "ck bremst, wenn es zu schnell wird. Fahr jetzt ins Ziel!",
                 "The stick back brakes when it gets too fast. Now ski on to the finish!", "", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

const TutorialS *giantTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Riesenslalom";
        tut.m_nameEn = "First steps: giant slalom";
        tutStep( tut, "Willkommen am Start! {action}: raus aus dem Starthaus.", "Welcome to the start! {action}: out of the gate.", "start", "go",
                 TutInputE::ACTION, 1.0f, 0.0f );
        tutStep( tut, "Vor jedem Tor schlie\xC3\x9Ft sich ein Ring. Tippe {action}, genau wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 du passierst das Tor.",
                 "A ring closes in front of every gate. Tap {action} exactly as it closes \xE2\x80\x93 as you pass the gate.", "turn", "tap", TutInputE::NONE, 0.35f, 0.0f );
        tutStep( tut, "Gr\xC3\xBCn und 'Perfekt!' hei\xC3\x9Ft: im Takt. Zu fr\xC3\xBC" "h oder zu sp\xC3\xA4t wird die Kurve weit, das n\xC3\xA4" "chste Tor ist in Gefahr.",
                 "Green and 'Perfect!' means on the beat. Early or late carries you wide and the next gate is at risk.", "", "", TutInputE::NONE, 1.0f, 6.0f );
        tutStep( tut, "Noch eins \xE2\x80\x93 etwas schneller. Antippen, wenn der Ring sich schlie\xC3\x9Ft.", "Another one \xE2\x80\x93 a little faster. Tap as the ring closes.", "turn", "tap",
                 TutInputE::NONE, 0.6f, 0.0f );
        tutStep( tut, "Und noch eins. Du h\xC3\xA4ltst nur den Takt, die Linie carvt der Fahrer selbst.",
                 "And one more. You only keep the beat, the racer carves the line himself.", "turn", "tap", TutInputE::NONE, 0.85f, 0.0f );
        tutStep( tut, "Ohne Tipp rutscht der Fahrer: das kostet Tempo. Das Tempo regelt er sonst selbst. Fahr weiter ins Ziel, zwei L\xC3\xA4ufe z\xC3\xA4hlen.",
                 "With no tap the racer skids and loses speed. He checks his speed himself. Carry on to the finish, two runs count.", "", "", TutInputE::NONE, 1.0f, 7.0f );
        return tut;
    }();
    return &t;
}

std::string downhillPlaceResort( int course )
{
    const CourseS &c = downhillCourses()[std::clamp( course, 0, static_cast<int>( downhillCourses().size() ) - 1 )];
    const ResortS *r = alpineResort( c.m_resort );
    return r ? resortColumn( *r ) : std::string( c.m_place );
}

const char *CourseS::note() const
{
    return m_noteEn ? L( m_note, m_noteEn ) : m_note;
}


float Downhill::slopeDegrees( float x ) const
{
    const float base = m_spec.m_slope;
    float       a = base + 8.0f * std::sin( x / 170.0f + 0.7f + m_spec.m_seed ) + 5.0f * std::sin( x / 63.0f + 2.1f );
    a = clampf( a, 7.0f, base + 16.0f );
    // Out of the start house: steep, easing into the course (gently, or the racer would hop where it flattens).
    if ( x < 65.0f ) a = lerpf( std::max( a, 27.0f ), a, smooth01( ( x - 35.0f ) / 30.0f ) );
    for ( float j : m_spec.m_jumps )
    {
        const float u = x - j;
        if ( u > -JumpRunUp && u <= 0.0f )
            a = lerpf( a, KickerSlope, smooth01( ( u + JumpRunUp ) / 18.0f ) );   // into the kicker: a compression
        else if ( u > 0.0f && u <= LandingLength )
            a = lerpf( KickerSlope + LipDrop, LandingSlope, std::min( u / 45.0f, 1.0f ) );   // beyond the lip
        else if ( u > LandingLength && u <= LandingLength + 60.0f )
            a = lerpf( LandingSlope, a, smooth01( ( u - LandingLength ) / 60.0f ) );   // out of the landing
    }
    // The finish: a last schuss, then the run-out flattens.
    if ( x > m_finish - 140.0f ) a = lerpf( a, 4.0f, smooth01( ( x - ( m_finish - 140.0f ) ) / 120.0f ) );
    if ( x > m_finish + 20.0f ) a = lerpf( 4.0f, -1.5f, smooth01( ( x - m_finish - 20.0f ) / 200.0f ) );
    return a;
}
std::string raceTime( float t )
{
    t = std::max( t, 0.0f );
    const int  minutes = static_cast<int>( t / 60.0f );
    const float rest = t - minutes * 60.0f;
    char        buf[32];
    std::snprintf( buf, sizeof( buf ), "%d:%05.2f", minutes, rest );
    std::string s = buf;
    if ( decimalComma() )
        for ( char &ch : s )
            if ( ch == '.' ) ch = ',';
    return s;
}

Downhill::Downhill( SportContextS &c, bool giant )
{
    m_index = std::clamp( c.m_settings.m_course, 0, static_cast<int>( downhillCourses().size() ) - 1 );
    m_giant = giant;
    m_gatePenalty = giant ? 3.0f : 2.0f;
    m_spec = giant ? giantSlalomCourse( downhillCourses()[m_index] ) : downhillCourses()[m_index];
    m_finish = m_spec.m_length;
    m_end = m_finish + 350.0f;
    m_resort = alpineResort( m_spec.m_resort );
    m_quality = std::clamp( c.m_settings.m_graphics, 0, 2 );
    m_light = m_resort ? resortLight( *m_resort, weatherOf( c, m_spec.m_light ) ) : lightPreset( weatherOf( c, m_spec.m_light ) );
    if ( m_spec.m_light == 0 && !m_resort ) m_light.m_sunDir = { 0.25f, 0.62f, 0.74f };
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_female = c.m_settings.m_female;
    m_ghostOn = c.m_settings.m_ghost;
    m_design = c.m_settings.m_design;
    m_event = c.m_event;
    m_oneRun = c.m_event && c.m_quick == 2;
    m_closeup = c.m_launch.m_closeup;
    m_closeAngle = c.m_launch.m_poseAngle;
    m_previewX = c.m_launch.m_demo && c.m_launch.m_gate > 0 ? 100.0f * static_cast<float>( c.m_launch.m_gate ) : 0.0f;
    configureHands( m_difficulty, assist( c, AssistE::BALANCE ) );
    m_autoTuck = assist( c, AssistE::TUCK );
    buildCourse();
    buildMeshes();
    reset();
    // The field's times come from the computer's own clean run on this course.
    // Until a player has a best run, the computer's run comes along as the ghost.
    Ghost computer;
    m_reference = simulate( m_index, &computer, m_giant ).m_time;
    // Its line, a pale band on the snow under it (also under its jumps): a guide for beginners.
    {
        std::vector<Vector3> path;
        GhostFrameS          g;
        for ( float t = 0.0f; computer.at( t, g ); t += 0.08f )
            if ( path.empty() || Vector3Distance( path.back(), { g.m_m.m12, 0.0f, g.m_m.m14 } ) > 0.8f )
                path.push_back( { g.m_m.m12, 0.0f, g.m_m.m14 } );
        MeshBuilder band;
        const Color pale = { 150, 200, 200, 255 };
        for ( size_t i = 1; i < path.size(); ++i )
        {
            const Vector3 a = path[i - 1], b = path[i];
            const Vector3 side = Vector3Normalize( Vector3CrossProduct( b - a, { 0, 1, 0 } ) ) * 0.30f;
            auto on = [&]( Vector3 p ) { return Vector3{ p.x, height( p.x, p.z ) + 0.03f, p.z }; };
            band.quad( on( a - side ), on( a + side ), on( b + side ), on( b - side ), pale );
        }
        if ( m_line.vertexCount ) UnloadMesh( m_line );
        m_line = band.build();
    }
    m_ghostMine = m_best.load( kind(), m_spec.key() );
    m_ownBest = m_ghostMine ? m_best.time() : 0.0f;
    if ( !m_ghostMine ) m_best = computer;
    ghostChosen( kind(), m_spec.key(), m_best, m_ghostFrom );   // a shared ghost chosen for this course takes its place
    newRace();
    commentary().raceStart( m_race, m_human );
}

void Downhill::newRace()
{
    m_race.start( m_giant && !m_oneRun ? 2 : 1, m_reference, m_difficulty, m_players, m_female, static_cast<unsigned>( m_rng.next() ) );
    m_human = 0;
    m_runIndex = 0;
    dress( 0 );
}

int Downhill::humanPlace( int human ) const
{
    return m_race.place( human );
}

int Downhill::bibOf( const std::string &name ) const
{
    const std::vector<RacerS> &field = m_race.field();
    for ( size_t i = 0; i < field.size(); ++i )
        if ( field[i].m_name == name ) return static_cast<int>( i ) + 1;
    return 0;
}

void Downhill::dress( int human )
{
    // Player one in red, player two in blue.
    const Color main = human == 0 ? Color{ 210, 30, 40, 255 } : Color{ 30, 90, 210, 255 };
    m_outfit.m_suitA = main;
    m_outfit.m_suitB = { 245, 245, 245, 255 };
    m_outfit.m_suitC = { 40, 40, 46, 255 };
    m_outfit.m_helmet = main;
    m_outfit.m_skis = { 235, 235, 240, 255 };
    m_outfit.m_female = m_female;
    m_outfit.m_alpine = true;
    // Player one in the look chosen (unlocked in the World Cup season).
    if ( human == 0 && m_design > 0 ) m_outfit = designOutfit( m_design, m_female, true );
    // The start number on a bib in the nation's colours (the players race for Germany).
    m_outfit.m_bib = std::max( m_race.racerOf( human ), 0 ) + 1;
    m_outfit.m_nation = "";
}

Downhill::Downhill( int course, bool giant )
{
    m_index = std::clamp( course, 0, static_cast<int>( downhillCourses().size() ) - 1 );
    m_giant = giant;
    m_gatePenalty = giant ? 3.0f : 2.0f;
    m_spec = giant ? giantSlalomCourse( downhillCourses()[m_index] ) : downhillCourses()[m_index];
    m_finish = m_spec.m_length;
    m_end = m_finish + 350.0f;
    buildCourse();
    reset();
}

DownhillRunS Downhill::simulate( int course, Ghost *ghost, bool giant )
{
    Downhill     d( course, giant );
    DownhillRunS r;
    r.m_length = d.m_finish;
    r.m_gates = static_cast<int>( d.m_gates.size() );
    d.leaveStart();
    // As the demo racer does it: pushes every 0.45 s over the first 30 m, steering at every physics step.
    for ( float t = 0.0f; d.m_run == RunE::RACE && d.m_time < 400.0f; t += Step )
    {
        float steer = 0.0f, tuck = 0.0f, brake = 0.0f;
        d.autoPilot( steer, tuck, brake );
        d.m_sinceSkate += Step;
        if ( d.m_pos.x < 30.0f && d.m_sinceSkate >= 0.6f ) d.skate();
        d.step( steer, tuck, brake );
        d.m_time += Step;
        r.m_topSpeed = std::max( r.m_topSpeed, Vector3Length( d.m_vel ) );
        d.judgeGates();
        if ( ghost )
            ghost->record(
                { d.m_time, d.m_pos.x, d.racerMatrix(), clampf( 0.35f + 0.65f * d.m_tuck, 0.0f, 1.0f ), d.m_lean } );
        if ( d.m_pos.x >= d.m_finish ) break;
    }
    if ( ghost ) ghost->finish( d.m_time + d.m_penalty );
    r.m_finished = d.m_run == RunE::RACE && d.m_pos.x >= d.m_finish;
    r.m_crashed = d.m_run == RunE::CRASHED;
    r.m_penalty = d.m_penalty;
    r.m_time = d.m_time + d.m_penalty;
    for ( const GateS &g : d.m_gates ) r.m_missed += g.m_result < 0;
    for ( int i = 0; i < 3; ++i ) r.m_splits[i] = d.m_splits[i];
    r.m_flights = d.m_flights;
    r.m_longest = d.m_longest;
    r.m_hardest = d.m_hardest;
    r.m_drop = d.courseY( 0.0f ) - d.courseY( d.m_finish );
    return r;
}

DownhillRunS Downhill::simulateHuman( int course, bool giant, const DownhillHumanS &h )
{
    Downhill     d( course, giant );
    DownhillRunS r;
    r.m_length = d.m_finish;
    r.m_gates = static_cast<int>( d.m_gates.size() );
    d.configureHands( h.m_difficulty, h.m_difficulty == 0 );
    d.leaveStart();
    Rng rng( 7000u + h.m_seed * 31u );
    // What he decided and when it reaches his hands.
    struct DueS
    {
        float m_at;      ///< when
        int   m_kind;    ///< 0 stick, 1 tuck, 2 tap
        float m_value;   ///< what
    };
    std::vector<DueS> due;
    std::vector<char> scheduled( d.m_gates.size(), 0 );
    float stick = 0.0f, tuckHeld = 0.0f, nextLook = 0.0f;
    for ( float t = 0.0f; d.m_run == RunE::RACE && d.m_time < 400.0f; t += Step )
    {
        const float now = d.m_time;
        const float speed = Vector3Length( d.m_vel );
        if ( !h.m_idle && now >= nextLook )
        {
            nextLook = now + 0.07f;
            const float delay = rng.range( h.m_delayLo, h.m_delayHi ) + rng.range( -h.m_error, h.m_error ) * 0.5f;
            if ( giant )
            {
                // He sees each gate coming and taps when he passes it, a reaction time late, an error either way.
                for ( size_t i = 0; i < d.m_gates.size(); ++i )
                {
                    const GateS &g = d.m_gates[i];
                    if ( scheduled[i] || g.m_x < d.m_pos.x ) continue;
                    if ( g.m_x - d.m_pos.x > 14.0f ) break;
                    scheduled[i] = 1;
                    if ( rng.uniform() < h.m_miss ) continue;
                    const float cross = ( g.m_x - d.m_pos.x ) / std::max( speed, 8.0f );
                    due.push_back( { now + cross + delay + rng.range( -h.m_error, h.m_error ), 2, 1.0f } );
                }
            }
            else
            {
                // A side of the stick towards the gate ahead (coarse: left, right or none), the tuck on the straights.
                float want = 0.0f;
                const int next = d.nextGate();
                if ( next >= 0 && d.m_gates[next].m_x - d.m_pos.x < 75.0f )
                {
                    const float dz = d.m_gates[next].m_z - d.m_pos.z;
                    want = dz > 2.0f ? 1.0f : dz < -2.0f ? -1.0f : 0.0f;
                }
                float s = 0.0f, tk = 0.0f, br = 0.0f;
                d.autoPilot( s, tk, br );
                due.push_back( { now + delay, 0, want } );
                due.push_back( { now + delay, 1, tk } );
            }
        }
        bool tap = false;
        for ( size_t i = 0; i < due.size(); )
        {
            if ( due[i].m_at <= now )
            {
                if ( due[i].m_kind == 0 ) stick = due[i].m_value;
                if ( due[i].m_kind == 1 ) tuckHeld = due[i].m_value;
                if ( due[i].m_kind == 2 ) tap = true;
                due.erase( due.begin() + static_cast<std::ptrdiff_t>( i ) );
            }
            else
                ++i;
        }
        float steer = 0.0f, tuck = 0.0f, brake = 0.0f;
        d.controls( stick, tuckHeld, 0.0f, tap, Step, steer, tuck, brake );
        d.m_sinceSkate += Step;
        if ( !h.m_idle && d.m_pos.x < 30.0f && d.m_sinceSkate >= 0.6f + rng.range( -h.m_error, h.m_error ) ) d.skate();
        g_humanStep = true;
        d.step( steer, tuck, brake );
        g_humanStep = false;
        d.m_time += Step;
        r.m_topSpeed = std::max( r.m_topSpeed, Vector3Length( d.m_vel ) );
        d.judgeGates();
        if ( d.m_pos.x >= d.m_finish ) break;
    }
    r.m_finished = d.m_run == RunE::RACE && d.m_pos.x >= d.m_finish;
    r.m_crashed = d.m_run == RunE::CRASHED;
    r.m_penalty = d.m_penalty;
    r.m_time = d.m_time + d.m_penalty;
    for ( const GateS &g : d.m_gates ) r.m_missed += g.m_result < 0;
    r.m_flights = d.m_flights;
    r.m_longest = d.m_longest;
    r.m_hardest = d.m_hardest;
    r.m_taps = d.m_taps;
    r.m_tapsGood = d.m_tapsGood;
    r.m_drop = d.courseY( 0.0f ) - d.courseY( d.m_finish );
    return r;
}

void Downhill::updateReplay( float dt )
{
    m_replayT += dt * 0.4f * m_director.pace( m_replayT );
    if ( m_replayT >= m_replayEnd || !m_tape.at( m_replayT, m_replayFrame ) )
    {
        m_replay = false;
        return;
    }
    // Television cameras beside the piste every 110 m, on alternate sides: the racer comes towards one and passes it.
    const Vector3 at = { m_replayFrame.m_m.m12, m_replayFrame.m_m.m13, m_replayFrame.m_m.m14 };
    const int     k = static_cast<int>( std::ceil( ( at.x + 15.0f ) / 110.0f ) );
    const float   cx = std::min( k * 110.0f, m_end - 2.0f );
    const float   side = k % 2 == 0 ? 1.0f : -1.0f;
    const float   cz = courseZ( cx ) + side * ( halfWidth( cx ) + 9.0f );
    const Vector3 eye = { cx, height( cx, cz ) + 4.5f, cz };
    m_replayCam.position = eye;
    m_replayCam.target = at + Vector3{ 0.0f, 0.8f, 0.0f };
    m_replayCam.up = { 0.0f, 1.0f, 0.0f };
    m_replayCam.fovy = clampf( 2.0f * std::atan( 3.0f / Vector3Distance( eye, at ) ) * RadToDeg, 6.0f, 55.0f );
    m_replayCam.projection = CAMERA_PERSPECTIVE;
    // The drone and the cable camera instead (the camera button changes between them; ReplayCam.h).
    if ( dt > 0.0f && Vector3Distance( at, m_replayAt ) > 0.02f ) m_replayHead = at - m_replayAt;
    m_replayAt = at;
    const auto ground = [this]( float x, float z ) { return height( x, z ); };
    if ( m_director.kind() == ReplayCamE::DRONE )
        m_replayCam = m_director.drone( at + Vector3{ 0.0f, 0.8f, 0.0f }, m_replayHead, ground, dt );
    else if ( m_director.kind() == ReplayCamE::CABLE )
        m_replayCam = m_director.cable( at + Vector3{ 0.0f, 0.8f, 0.0f }, m_replayHead, ground, dt );
}

void Downhill::leaveStart()
{
    m_run = RunE::RACE;
    m_runTime = 0.0f;
    m_vel = Vector3{ std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) } * 3.0f;
    m_pushes = 1;
    m_sinceSkate = 0.0f;
    if ( m_previewX > 0.0f )
    {
        // --gate N in the demo: the run begins N hundred metres down the course (to look at its middle and its finish).
        m_pos = { m_previewX, courseY( m_previewX ), courseZ( m_previewX ) };
        m_yaw = std::atan2( courseZ( m_previewX + 3.0f ) - courseZ( m_previewX ), 3.0f );
        m_vel = Vector3{ std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) } * ( m_giant ? 18.0f : 32.0f );
        m_pushes = 6;
        for ( GateS &g : m_gates )
            if ( g.m_x < m_previewX ) g.m_result = 1;
        m_gsAim = 0;
        while ( m_gsAim < static_cast<int>( m_gates.size() ) && m_gates[m_gsAim].m_x < m_previewX ) ++m_gsAim;
    }
}

void Downhill::skate()
{
    if ( m_pushes >= 6 || m_pos.x >= 35.0f ) return;
    // Skating out of the start in a rhythm: a push 0.45 to 0.8 s after the last gives all, one too early little.
    const float t = m_sinceSkate;
    const float q = t < 0.45f ? 0.2f : t > 0.8f ? clampf( 1.0f - ( t - 0.8f ) / 0.6f, 0.4f, 1.0f ) : 1.0f;
    m_vel = m_vel + Vector3{ std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) } * ( 0.9f * q );
    m_sinceSkate = 0.0f;
    ++m_pushes;
}

void Downhill::autoPilot( float &steer, float &tuck, float &brake ) const
{
    brake = 0.0f;
    if ( m_giant )
    {
        // Giant slalom: upright, round the next gate and already into the one after it when close; a little
        // speed off above 80 km/h.
        int next = -1;
        for ( size_t i = 0; i < m_gates.size(); ++i )
            if ( m_gates[i].m_result == 0 && m_gates[i].m_x > m_pos.x + 1.0f )
            {
                next = static_cast<int>( i );
                break;
            }
        float tx = m_pos.x + 25.0f, tz = courseZ( tx );
        if ( next >= 0 )
        {
            const GateS &g = m_gates[next];
            tx = g.m_x;
            tz = g.m_z;
            if ( next + 1 < static_cast<int>( m_gates.size() ) )
            {
                const GateS &h = m_gates[next + 1];
                const float  u = clampf( 1.0f - ( g.m_x - m_pos.x ) / 10.0f, 0.0f, 1.0f ) * 0.5f;
                tx = lerpf( g.m_x, h.m_x, u );
                tz = lerpf( g.m_z, h.m_z, u );
            }
        }
        float err = std::atan2( tz - m_pos.z, tx - m_pos.x ) - m_yaw;
        err = std::atan2( std::sin( err ), std::cos( err ) );
        steer = clampf( err * 3.5f - m_yawRate * 0.3f, -1.0f, 1.0f );
        tuck = 0.0f;
        brake = clampf( ( Vector3Length( m_vel ) - 22.0f ) / 4.0f, 0.0f, 0.6f );
        return;
    }
    float tx = m_pos.x + 30.0f, tz = courseZ( tx );
    for ( const GateS &g : m_gates )
        if ( g.m_result == 0 && g.m_x > m_pos.x + 3.0f )
        {
            if ( g.m_x - m_pos.x < 70.0f )
            {
                tx = g.m_x;
                tz = g.m_z;
            }
            break;
        }
    float err = std::atan2( tz - m_pos.z, tx - m_pos.x ) - m_yaw;
    err = std::atan2( std::sin( err ), std::cos( err ) );
    steer = clampf( err * 3.0f - m_yawRate * 0.35f, -1.0f, 1.0f );
    tuck = std::fabs( steer ) < 0.35f ? 1.0f : 0.0f;
}

int Downhill::nextGate() const
{
    for ( size_t i = 0; i < m_gates.size(); ++i )
        if ( m_gates[i].m_result == 0 && m_gates[i].m_x > m_pos.x + 1.0f ) return static_cast<int>( i );
    return -1;
}

void Downhill::configureHands( int difficulty, bool assisted )
{
    // The line guide: how much of the steering it does for the player. With the assist ("Hilfen": on the beginner's difficulty
    // or always) he only chooses a side of the piste; without it, and on normal, the player steers half himself, the pro all.
    static const float Help[3] = { 0.5f, 0.5f, 0.0f };
    m_difficulty = std::clamp( difficulty, 0, 2 );
    m_help = Help[m_difficulty];
    if ( assisted ) m_help = 1.0f;
    m_autoTuck = assisted;
}

void Downhill::controls( float stick, float tuck, float brake, bool tap, float dt, float &steer, float &tuckOut, float &brakeOut )
{
    const float speed = Vector3Length( m_vel );
    m_stickShown = approach( m_stickShown, stick, 12.0f, dt );
    m_verdictAge += dt;
    auto aimAt = [&]( float tx, float tz, float gain, float damp )
    {
        float err = std::atan2( tz - m_pos.z, tx - m_pos.x ) - m_yaw;
        err = std::atan2( std::sin( err ), std::cos( err ) );
        return clampf( err * gain - m_yawRate * damp, -1.0f, 1.0f );
    };
    if ( m_giant )
    {
        // The giant slalom's rhythm: the racer carves round one gate after another by himself; the tap on the beat of a gate (the
        // moment he passes it) sets his edge for the next one. A tap early or late moves the turn's moment, no tap leaves
        // him carving on round the old gate for 0.3 s more: wide, with a gate or two missed.
        const int          n = static_cast<int>( m_gates.size() );
        const CueWindowS   w = cueWindow( m_difficulty );
        const float        v = std::max( speed, 8.0f );
        while ( m_gsAim < n && m_pos.x > m_gates[m_gsAim].m_x + v * 0.3f )
        {
            // No tap for this gate: the edge was not set on the beat, the skis skid a little and the speed goes.
            ++m_gsAim;
            m_verdict = CueVerdictE::LATE;
            m_verdictAge = 0.0f;
            m_vel = m_vel * 0.975f;
            m_edgeBuzz = 1.0f;
        }
        m_gsUntil = 9.0f;
        if ( m_gsAim < n )
        {
            m_gsUntil = ( m_gates[m_gsAim].m_x - m_pos.x ) / v;
            if ( tap && m_gsUntil <= w.m_open )
            {
                m_verdict = cueJudge( m_gsUntil, w );
                m_verdictAge = 0.0f;
                m_tapAccepted = true;
                ++m_taps;
                if ( m_verdict == CueVerdictE::PERFECT || m_verdict == CueVerdictE::GOOD ) ++m_tapsGood;
                ++m_gsAim;
                m_gsUntil = m_gsAim < n ? ( m_gates[m_gsAim].m_x - m_pos.x ) / v : 9.0f;
            }
        }
        float tx = m_pos.x + 25.0f, tz = courseZ( tx );
        if ( m_gsAim < n )
        {
            tx = std::max( m_gates[m_gsAim].m_x, m_pos.x + 6.0f );
            tz = m_gates[m_gsAim].m_z;
        }
        steer = aimAt( tx, tz, 3.5f, 0.3f );
        tuckOut = 0.0f;
        brakeOut = std::max( brake, clampf( ( speed - 22.0f ) / 4.0f, 0.0f, 0.6f ) );
        return;
    }
    // The downhill: the guide holds the line of the piste ahead of the racer; the stick moves that line to one side (up to
    // 6 m) and, held towards the next gate, takes the line through it. The less help, the more the stick steers directly.
    // Before a crest and over it the guide looks further ahead: the skis are set for the flight's landing on the kicker.
    float look = 30.0f;
    for ( float j : m_spec.m_jumps )
        if ( m_pos.x > j - 60.0f && m_pos.x < j + 30.0f ) look = clampf( j + 55.0f - m_pos.x, 40.0f, 60.0f );
    float       tx = m_pos.x + look;
    const float room = std::max( 0.0f, halfWidth( tx ) - 4.0f );
    float       tz = courseZ( tx ) + stick * std::min( 6.0f, room );
    const int   next = nextGate();
    if ( next >= 0 && std::fabs( stick ) > 0.3f && m_help > 0.0f )
    {
        const GateS &g = m_gates[next];
        if ( g.m_x - m_pos.x < 75.0f && ( g.m_z - m_pos.z ) * stick > -1.5f )
        {
            tx = g.m_x;
            tz = g.m_z;
        }
    }
    const float guide = aimAt( tx, tz, 3.0f, 0.35f );
    steer = m_help <= 0.0f ? stick : clampf( guide + ( 1.0f - m_help ) * stick * 0.5f, -1.0f, 1.0f );
    if ( m_help > 0.0f )
    {
        // The piste's edge: close to the nets the guide steers back in, whatever the stick says.
        const float off = m_pos.z - courseZ( m_pos.x ), edge = halfWidth( m_pos.x ) - 2.0f;
        if ( std::fabs( off ) > edge )
            steer = clampf( steer - ( off > 0.0f ? 1.0f : -1.0f ) * ( std::fabs( off ) - edge ) * 0.6f, -1.0f, 1.0f );
    }
    // The tuck: held, or by itself (a little less deep) on the straights where the steering is calm.
    tuckOut = tuck;
    if ( m_autoTuck && !m_air && std::fabs( steer ) < 0.35f ) tuckOut = 1.0f;
    brakeOut = brake;
    // The beginner's help also takes the edge off the top speed (a gentle brake above 130 km/h): he is never faster than a
    // cautious racer, and his landings stay soft.
    if ( m_help >= 1.0f && !m_air ) brakeOut = std::max( brake, clampf( ( speed - 33.0f ) / 8.0f, 0.0f, 0.5f ) );
}

void Downhill::judgeGates()
{
    for ( GateS &g : m_gates )
        if ( g.m_result == 0 && m_pos.x >= g.m_x )
        {
            g.m_result = std::fabs( m_pos.z - g.m_z ) <= g.m_half + 0.4f ? 1 : -1;
            if ( g.m_result < 0 )
            {
                m_penalty += m_gatePenalty;
                m_gateMsg = 0.0f;
            }
        }
    const float at[3] = { 0.25f, 0.5f, 0.75f };
    if ( m_splitCount < 3 && m_pos.x >= m_finish * at[m_splitCount] )
    {
        m_splits[m_splitCount++] = m_time + m_penalty;
        m_splitShown = 0.0f;
    }
}

std::string Downhill::bestLine( const SettingsS &s ) const
{
    const float t = s.best( kind(), m_spec.key() ).m_time;
    return t > 0.0f ? std::string( L( "Bestzeit ", "Best time " ) ) + raceClock( t ) : std::string();
}

Downhill::~Downhill()
{
    for ( Mesh *m : { &m_piste, &m_sides, &m_far, &m_trees, &m_props, &m_lamps, &m_line, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_dressFinish.unload();
    m_dressStart.unload();
    m_fans.unload();
    m_tv.unload();
    m_sideline.unload();
}

void Downhill::buildCourse()
{
    const int n = static_cast<int>( m_end ) + 2;
    m_y.assign( n, 0.0f );
    m_z.assign( n, 0.0f );
    m_hw.assign( n, 0.0f );
    float       y = 0.0f;
    const float *amp = m_spec.m_amp, *per = m_spec.m_per;
    const float  z0 = amp[0] * std::sin( 0.4f ) + amp[1] * std::sin( 1.7f ) + amp[2] * std::sin( 0.3f );
    for ( int i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i );
        m_y[i] = y;
        y -= std::tan( slopeDegrees( x ) * DegToRad );
        // The line swings across the mountain; straight into the finish.
        const float calm = 1.0f - smooth01( ( x - ( m_finish - 220.0f ) ) / 200.0f );
        m_z[i] = ( amp[0] * std::sin( x / per[0] + 0.4f ) + amp[1] * std::sin( x / per[1] + 1.7f ) +
                   amp[2] * std::sin( x / per[2] + 0.3f ) - z0 ) *
                 calm;
        m_hw[i] = m_spec.m_width + 4.0f * std::sin( x / 190.0f ) + 16.0f * smooth01( ( x - m_finish + 40.0f ) / 60.0f );
    }
    m_gates.clear();
    if ( m_giant )
    {
        // The giant slalom: a gate every 25 to 29 m (the mountain's own), 6 m wide, alternately 3.6 to 4.2 m left and
        // right of the line (turns of about 20 m radius, as the racers carve them).
        bool red = true;
        int  k = 0;
        for ( float x = 50.0f; x < m_finish - 40.0f; x += m_spec.m_gsGap, ++k )
        {
            GateS g;
            g.m_x = x;
            g.m_z = courseZ( x ) + ( k % 2 == 0 ? m_spec.m_gsSwing : -m_spec.m_gsSwing );
            g.m_red = red;
            g.m_half = 3.0f;
            red = !red;
            m_gates.push_back( g );
        }
        return;
    }
    // Gates at the apexes of the turns, a little to their inside, and in the long straights.
    float last = 40.0f;
    bool  red = true;
    for ( int i = 60; i < static_cast<int>( m_finish ) - 40; ++i )
    {
        const float d0 = m_z[i] - m_z[i - 1], d1 = m_z[i + 1] - m_z[i];
        const bool  apex = ( d0 > 0.0f ) != ( d1 > 0.0f );
        const float x = static_cast<float>( i );
        bool        jumpNear = false;
        for ( float j : m_spec.m_jumps ) jumpNear = jumpNear || ( x > j - 50.0f && x < j + LandingLength + 40.0f );
        if ( jumpNear ) continue;
        if ( ( apex && x - last > 55.0f ) || x - last > 150.0f )
        {
            const float bend = m_z[i + 1] - 2.0f * m_z[i] + m_z[i - 1];   // its sign: the inside of the turn
            GateS       g;
            g.m_x = x;
            g.m_z = m_z[i] + ( bend > 0.0f ? 1.0f : -1.0f ) * m_hw[i] * ( apex ? 0.32f : 0.0f );
            g.m_red = red;
            red = !red;
            m_gates.push_back( g );
            last = x;
        }
    }
}

float Downhill::courseY( float x ) const
{
    if ( x < 0.0f ) return m_y[0] + ( -x ) * 0.55f;
    const float f = std::min( x, static_cast<float>( m_y.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_y[i], m_y[i + 1], f - i ) - std::max( 0.0f, x - f ) * 0.02f;
}

float Downhill::courseZ( float x ) const
{
    const float f = clampf( x, 0.0f, static_cast<float>( m_z.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_z[i], m_z[i + 1], f - i );
}

float Downhill::halfWidth( float x ) const
{
    const float f = clampf( x, 0.0f, static_cast<float>( m_hw.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_hw[i], m_hw[i + 1], f - i );
}

float Downhill::height( float x, float z ) const
{
    const float v = z - courseZ( x );
    const float hw = halfWidth( x ) + 2.0f;
    const float a = std::fabs( v );
    const float bowl = 0.0012f * std::min( a, hw ) * std::min( a, hw );
    const float y = courseY( x ) + bowl;
    if ( a <= hw ) return y;
    const float d = a - hw;
    const float rise = 0.12f * d + 0.0018f * std::min( d, 300.0f ) * std::min( d, 300.0f ) + 0.25f * std::max( 0.0f, d - 300.0f );
    const float hills = ( fbm( x * 0.004f + 2.0f, z * 0.004f - 1.0f ) - 0.5f ) * 700.0f * smooth01( ( d - 200.0f ) / 900.0f );
    const float bumps = ( fbm( x * 0.012f, z * 0.012f ) - 0.5f ) * 40.0f * smooth01( d / 80.0f );
    const float small = ( fbm( x * 0.05f, z * 0.05f ) - 0.5f ) * 4.0f * smooth01( d / 12.0f );
    float       h = y + rise + hills + bumps + small;
    if ( m_resort )
    {
        // The resort's village stands on a bench beside the run-out: the land there levels out (a few degrees along the
        // course, flat across), so chalets and hotels can sit on it.
        const float along = smooth01( ( x - ( m_finish + 20.0f ) ) / 50.0f ) * ( 1.0f - smooth01( ( x - ( m_finish + 480.0f ) ) / 90.0f ) );
        const float across = smooth01( ( d - 14.0f ) / 30.0f ) * ( 1.0f - smooth01( ( d - 330.0f ) / 120.0f ) );
        const float bench = courseY( x ) + 3.0f + 0.004f * std::min( d, 200.0f );
        h = lerpf( h, bench, along * across );
    }
    return h;
}

Vector3 Downhill::normal( float x, float z ) const
{
    const float e = 0.6f;
    const float dx = ( height( x + e, z ) - height( x - e, z ) ) / ( 2.0f * e );
    const float dz = ( height( x, z + e ) - height( x, z - e ) ) / ( 2.0f * e );
    return Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
}

void Downhill::buildMeshes()
{
    const Color snow = m_resort ? m_resort->m_snow : Color{ 244, 247, 252, 255 };
    // A strip's corner is asked for by up to six triangles (and its normal takes four height looks of three noises
    // each): the ground there is worked out once.
    struct GroundS
    {
        Vector3 m_p;   ///< the point on the ground
        Vector3 m_n;   ///< its normal
    };
    std::unordered_map<std::uint64_t, GroundS> ground;
    ground.reserve( 1u << 16 );
    auto vtx = [&]( MeshBuilder &mb, float x, float v, bool piste ) {
        std::uint32_t xBits, vBits;
        std::memcpy( &xBits, &x, sizeof xBits );
        std::memcpy( &vBits, &v, sizeof vBits );
        auto at = ground.find( ( static_cast<std::uint64_t>( xBits ) << 32 ) | vBits );
        if ( at == ground.end() )
        {
            const float z = courseZ( x ) + v;
            at = ground.emplace( ( static_cast<std::uint64_t>( xBits ) << 32 ) | vBits,
                                 GroundS{ { x, height( x, z ), z }, normal( x, z ) } ).first;
        }
        const Vector3 p = at->second.m_p, n = at->second.m_n;
        if ( piste )
            mb.vertex2( p, n, snow, { x, v }, { halfWidth( x ), 0.0f } );
        else
        {
            const float rock = smooth01( ( 0.78f - n.y ) / 0.18f );
            mb.vertex( p, n, mixColor( snow, { 110, 108, 114, 255 }, rock ) );
        }
    };
    // The piste and the snow beside it: strips along the course.
    MeshBuilder piste, sides;
    const float across[] = { -1.15f, -1.0f, -0.75f, -0.5f, -0.25f, 0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.15f };
    const float beside[] = { 3.0f, 6.0f, 10.0f, 16.0f, 25.0f, 38.0f, 55.0f, 80.0f, 110.0f, 145.0f, 185.0f };
    for ( float x = -60.0f; x < m_end - 2.0f; x += 2.0f )
    {
        const float x1 = x + 2.0f;
        for ( int j = 0; j + 1 < 11; ++j )
        {
            auto v = [&]( float px, int k ) { return across[k] * ( halfWidth( px ) + 2.0f ); };
            vtx( piste, x, v( x, j ), true );
            vtx( piste, x1, v( x1, j + 1 ), true );
            vtx( piste, x1, v( x1, j ), true );
            vtx( piste, x, v( x, j ), true );
            vtx( piste, x, v( x, j + 1 ), true );
            vtx( piste, x1, v( x1, j + 1 ), true );
        }
        for ( float side : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < 11; ++j )
            {
                auto v = [&]( float px, int k ) {
                    return side * ( halfWidth( px ) + 2.0f + beside[k] - 3.0f + ( k == 0 ? 0.3f : 0.0f ) );
                };
                const int a = side > 0 ? j : j + 1, b = side > 0 ? j + 1 : j;
                vtx( sides, x, v( x, a ), false );
                vtx( sides, x1, v( x1, b ), false );
                vtx( sides, x1, v( x1, a ), false );
                vtx( sides, x, v( x, a ), false );
                vtx( sides, x, v( x, b ), false );
                vtx( sides, x1, v( x1, b ), false );
            }
    }
    m_piste = piste.build();
    m_sides = sides.build();

    // The mountains around: a coarse grid of the same ground, sunk where the strips lie.
    MeshBuilder far;
    const float step = 60.0f;
    auto        farY = [&]( float x, float z ) {
        float y = height( x, z );
        if ( std::fabs( z - courseZ( x ) ) < halfWidth( x ) + 180.0f && x > -60.0f && x < m_end ) y -= 14.0f;
        return y;
    };
    // Each node of the grid belongs to up to four cells (six corners): its point, normal and colour are made once.
    struct NodeS
    {
        Vector3 m_p;   ///< the point
        Vector3 m_n;   ///< its normal
        Color   m_c;   ///< its colour
    };
    std::unordered_map<std::uint64_t, NodeS> nodes;
    nodes.reserve( 1u << 14 );
    auto node = [&]( float x, float z ) -> const NodeS &
    {
        std::uint32_t xBits, zBits;
        std::memcpy( &xBits, &x, sizeof xBits );
        std::memcpy( &zBits, &z, sizeof zBits );
        const std::uint64_t key = ( static_cast<std::uint64_t>( xBits ) << 32 ) | zBits;
        auto                at = nodes.find( key );
        if ( at != nodes.end() ) return at->second;
        NodeS         made;
        made.m_p = { x, farY( x, z ), z };
        made.m_n = normal( x, z );
        const float rock = smooth01( ( 0.82f - made.m_n.y ) / 0.2f );
        const float woods = smooth01( ( fbm( x * 0.002f, z * 0.002f ) - 0.45f ) * 6.0f ) *
                            smooth01( ( courseY( x ) + 200.0f - made.m_p.y ) / 150.0f );
        const Color c = mixColor( snow, { 58, 72, 66, 255 }, woods * 0.85f );
        made.m_c = mixColor( c, { 104, 102, 108, 255 }, rock * 0.8f );
        return nodes.emplace( key, made ).first->second;
    };
    for ( float x = -1500.0f; x < m_end + 1500.0f; x += step )
        for ( float z = -2800.0f; z < 2800.0f; z += step )
        {
            const float   xs[4] = { x, x + step, x + step, x };
            const float   zs[4] = { z, z, z + step, z + step };
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const NodeS &nd = node( xs[o], zs[o] );
                far.vertex( nd.m_p, nd.m_n, nd.m_c );
            }
        }
    m_far = far.build();
    // The mountains painted beyond them: their foot at the rim of these, seen from the middle of the course.
    m_panoramaY = panoramaGround(
        { m_finish * 0.5f, courseY( m_finish * 0.5f ) + 25.0f, courseZ( m_finish * 0.5f ) }, 2700.0f,
        [&]( float x, float z )
        { return x < -1500.0f || x > m_end + 1500.0f || std::fabs( z ) > 2800.0f ? -1e6f : height( x, z ); } );

    // The forest beside the nets. In a resort it is the resort's: its mix of trees, its density, no trees above its tree
    // line (the upper course of a high mountain runs over bare snow); round the finish and the start the resort's own
    // dressing (village, lifts, forest) takes over.
    Rng         rng( 991 + m_spec.m_seed * 17u );
    MeshBuilder trees;
    const float lineY = courseY( m_finish ) + ( m_resort ? m_resort->m_treeLine : 1e6f );
    const float cut = m_resort ? 0.40f + 0.30f * ( 1.0f - m_resort->m_treeDensity ) : 0.40f;
    for ( float x = -50.0f; x < m_end; x += 8.0f )
        for ( float side : { -1.0f, 1.0f } )
            for ( float v = 14.0f; v < 120.0f; v += 8.0f )
            {
                const float px = x + rng.range( -3.0f, 3.0f );
                const float pv = side * ( halfWidth( px ) + v + rng.range( -3.0f, 3.0f ) );
                const float pz = courseZ( px ) + pv;
                if ( fbm( px * 0.015f + 3.0f, pz * 0.015f ) < cut - 0.08f * smooth01( ( 40.0f - v ) / 30.0f ) ) continue;
                if ( px > m_finish - 30.0f && std::fabs( pv ) < halfWidth( px ) + 40.0f ) continue;   // the finish arena
                const float py = height( px, pz );
                if ( m_resort && ( py > lineY + 40.0f * ( fbm( px * 0.01f, pz * 0.01f ) - 0.5f ) ||
                                   ( px > m_finish - 560.0f && px < m_end + 20.0f ) || ( px > -200.0f && px < 380.0f ) ) )
                    continue;
                if ( m_resort )
                    addTree( trees, { px, py - 0.3f, pz }, rng.range( 8.0f, 19.0f ), rng, m_resort->m_mix );
                else
                    addTree( trees, { px, py - 0.3f, pz }, rng.range( 8.0f, 19.0f ), rng );
            }
    m_trees = trees.build();
    if ( m_resort )
    {
        AlpineAreaS a;
        a.m_ground = [this]( float x, float z ) { return height( x, z ); };
        a.m_courseZ = [this]( float x ) { return courseZ( x ); };
        a.m_courseY = [this]( float x ) { return courseY( x ); };
        a.m_halfWidth = [this]( float x ) { return halfWidth( x ); };
        const bool night = m_spec.m_light == W_NIGHT;
        a.m_from = m_finish - 640.0f;
        a.m_to = m_end + 20.0f;
        a.m_centreX = m_finish + 150.0f;
        a.m_radius = 620.0f;
        a.m_inner = 40.0f;
        a.m_arenaX = m_finish + 70.0f;
        a.m_arenaHalfX = 90.0f;
        a.m_arenaHalfZ = 60.0f;
        buildAlpineDressing( m_dressFinish, *m_resort, a, m_quality, night, m_spec.m_seed );
        a.m_from = -80.0f;
        a.m_to = 420.0f;
        a.m_centreX = 150.0f;
        a.m_radius = 520.0f;
        a.m_inner = 50.0f;
        a.m_arenaX = 0.0f;
        a.m_arenaHalfX = 30.0f;
        a.m_arenaHalfZ = 30.0f;
        buildAlpineDressing( m_dressStart, *m_resort, a, m_quality, night, m_spec.m_seed + 101u );
        const DressStatsS &f = m_dressFinish.stats(), &t = m_dressStart.stats();
        TraceLog( LOG_INFO, "DOWNHILL: %s dressing: finish %d houses %d hotels %d masts %d trees %d lamps; start %d houses %d hotels %d masts %d trees",
                  m_spec.m_name, f.m_houses, f.m_hotels, f.m_masts, f.m_trees, f.m_lamps, t.m_houses, t.m_hotels, t.m_masts, t.m_trees );
    }

    // Nets, gates, the start house, the finish arch and its stands.
    MeshBuilder props, signs;
    std::vector<SpectatorS> crowd;
    const Color netA = { 240, 100, 30, 255 }, netB = { 200, 40, 40, 255 }, post = { 60, 60, 66, 255 };
    const unsigned seed = m_spec.m_seed;
    for ( float x = 8.0f; x < m_finish + 40.0f; x += 5.0f )
        for ( float side : { -1.0f, 1.0f } )
            for ( int k = 0; k < 2; ++k )
            {
                const float off = halfWidth( x ) + NetMargin + k * 4.5f, off1 = halfWidth( x + 5.0f ) + NetMargin + k * 4.5f;
                const float za = courseZ( x ) + side * off, zb = courseZ( x + 5.0f ) + side * off1;
                const float ya = height( x, za ), yb = height( x + 5.0f, zb );
                const float tall = k == 0 ? 1.9f : 2.8f;
                // A net is seen from the piste and from beyond it: a sheet with two sides (a single face showed on
                // one side of the course only, with the back faces culled).
                props.sheet( { x, ya + 0.2f, za }, { x + 5.0f, yb + 0.2f, zb }, { x + 5.0f, yb + tall, zb },
                             { x, ya + tall, za }, k == 0 ? netA : netB );
                // Every 30 m a sponsor's banner tied to the inner net, a hand's breadth in front of it.
                const int n = static_cast<int>( ( x - 8.0f ) / 5.0f );
                if ( k == 0 && n % 6 == 2 )
                {
                    const float in = side * 0.04f;
                    addSign( signs, { x + 0.5f, ya + 0.55f, za - in }, { x + 4.5f, yb + 0.55f, zb - in },
                             { 0.0f, 1.0f, 0.0f },
                             signCell( SignE::SPONSOR, venueSponsor( seed, n / 6 + ( side > 0.0f ? 3 : 0 ) ) ) );
                }
                props.tube( { x, ya - 0.2f, za }, { x, ya + tall + 0.1f, za }, 0.04f, 4, post );
            }
    // At night floodlight masts beside the nets, in turn left and right, and how far their light reaches.
    MeshBuilder lamps;
    float       swing = 0.0f;
    for ( float zc : m_z ) swing = std::max( swing, std::fabs( zc ) );
    m_zone = { -80.0f, m_end + 80.0f, swing + 60.0f };
    if ( m_spec.m_light == 2 )
        for ( float x = 30.0f; x < m_finish + 60.0f; x += 55.0f )
        {
            const float side = static_cast<int>( x / 55.0f ) % 2 ? 1.0f : -1.0f;
            const float z = courseZ( x ) + side * ( halfWidth( x ) + NetMargin + 7.0f ), gy = height( x, z );
            props.tube( { x, gy - 0.5f, z }, { x, gy + 17.0f, z }, 0.18f, 6, { 128, 132, 142, 255 } );
            props.box( { x, gy + 17.2f, z }, { 0.9f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.25f }, { 70, 72, 80, 255 } );
            lamps.box( { x, gy + 17.2f, z - side * 0.27f }, { 0.8f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 0.02f }, { 255, 246, 220, 255 } );
            // Its beam: across the piste and a little down it.
            const float tx = x + 9.0f, tz = courseZ( tx ) - side * 2.0f;
            m_beams.push_back( { { x, gy + 17.0f, z - side * 0.4f }, { tx, height( tx, tz ), tz }, 8.0f } );
        }
    m_lamps = lamps.build();
    for ( const GateS &g : m_gates )
        for ( float side : { -1.0f, 1.0f } )
        {
            const float   z = g.m_z + side * g.m_half;
            const float   y = height( g.m_x, z );
            const Color   c = g.m_red ? Color{ 215, 30, 35, 255 } : Color{ 30, 70, 200, 255 };
            const Vector3 in = { 0.0f, 0.0f, -side };
            for ( float d : { 0.0f, 0.75f } )
            {
                const Vector3 b = { g.m_x, y - 0.2f, z + in.z * d };
                props.tube( b, b + Vector3{ 0, 1.9f, 0 }, 0.02f, 4, { 230, 230, 230, 255 } );
            }
            // The flag is seen from above the gate and from below it: a sheet with two sides.
            props.sheet( { g.m_x, y + 0.75f, z }, { g.m_x, y + 0.75f, z - side * 0.75f }, { g.m_x, y + 1.75f, z - side * 0.75f },
                         { g.m_x, y + 1.75f, z }, c );
        }
    std::vector<Vector3> startFans;
    {
        // The start: a wooden hut whose roof reaches out over the gate, the start wand at the racer's shins, a
        // corridor of boards down the first metres, flags, and the officials and fans beside it.
        const float   y = courseY( 0.0f ), z = courseZ( 0.0f );
        const Color   wood = { 150, 100, 64, 255 }, darkWood = { 100, 70, 48, 255 }, roof = { 62, 64, 74, 255 };
        const Color   red = { 200, 28, 38, 255 }, steel = { 70, 72, 80, 255 };
        const float   floorY = std::min( height( -8.0f, z ), y - 1.0f );
        props.box( { -8.0f, 0.5f * ( floorY + y + 3.6f ), z }, { 3.5f, 0, 0 }, { 0, 0.5f * ( y + 3.6f - floorY ), 0 },
                   { 0, 0, 5.0f }, wood );
        props.box( { -4.52f, y + 1.6f, z }, { 0.03f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 1.6f }, { 26, 26, 30, 255 } );
        props.box( { -4.52f, y + 2.6f, z - 3.3f }, { 0.03f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 1.2f }, { 70, 110, 150, 255 } );
        props.box( { -4.52f, y + 2.6f, z + 3.3f }, { 0.03f, 0, 0 }, { 0, 0.4f, 0 }, { 0, 0, 1.2f }, { 70, 110, 150, 255 } );
        // The floor of the gate, the roof over it on four posts, a red board with the clock under its eaves.
        props.box( { -2.0f, y - 0.1f, z }, { 2.5f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 2.2f }, { 238, 242, 248, 255 } );
        props.box( { -3.5f, y + 3.85f, z }, { 5.0f, 0, 0 }, { 0, 0.18f, 0 }, { 0, 0, 5.8f }, roof );
        for ( float side : { -1.0f, 1.0f } )
            props.tube( { 1.2f, height( 1.2f, z + side * 3.4f ) - 0.2f, z + side * 3.4f }, { 1.2f, y + 3.7f, z + side * 3.4f },
                        0.1f, 6, darkWood );
        props.box( { 1.25f, y + 3.4f, z }, { 0.06f, 0, 0 }, { 0, 0.32f, 0 }, { 0, 0, 3.3f }, red );
        props.box( { 1.32f, y + 3.4f, z }, { 0.02f, 0, 0 }, { 0, 0.2f, 0 }, { 0, 0, 0.9f }, { 20, 20, 24, 255 } );
        addSign( signs, { 1.36f, y + 3.1f, z + 2.4f }, { 1.36f, y + 3.1f, z - 2.4f }, { 0.0f, 0.6f, 0.0f },
                 signCell( SignE::BANNER, B_START ) );
        // The start wand between its two posts.
        for ( float side : { -1.0f, 1.0f } )
        {
            props.tube( { 0.45f, y - 0.1f, z + side * 0.7f }, { 0.45f, y + 0.75f, z + side * 0.7f }, 0.035f, 6, steel );
            props.cube( { 0.45f, y + 0.78f, z + side * 0.7f }, { 0.12f, 0.12f, 0.12f }, red );
        }
        props.tube( { 0.45f, y + 0.5f, z - 0.68f }, { 0.45f, y + 0.5f, z + 0.68f }, 0.015f, 6, { 230, 230, 235, 255 } );
        // The corridor: the sponsors' boards on both sides of the first metres, START at the gate.
        for ( float x = -1.0f; x < 26.0f; x += 2.0f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float wide = 2.4f + 0.12f * std::max( 0.0f, x - 2.0f );
                const float za = courseZ( x ) + side * wide;
                const float ya = height( x, za );
                // A board over two posts' gaps (its picture keeps its shape).
                if ( static_cast<int>( x + 1.0f ) % 4 == 0 )
                {
                    const float zc = courseZ( x + 4.0f ) + side * ( 2.4f + 0.12f * std::max( 0.0f, x + 2.0f ) );
                    addSign( signs, { x, ya + 0.05f, za }, { x + 4.0f, height( x + 4.0f, zc ) + 0.05f, zc },
                             { 0.0f, 0.95f, 0.0f },
                             signCell( SignE::SPONSOR, venueSponsor( seed + 1u, static_cast<int>( x + 1.0f ) / 4 +
                                                                                    ( side > 0.0f ? 1 : 0 ) ) ) );
                }
                props.tube( { x, ya - 0.1f, za }, { x, ya + 1.0f, za }, 0.03f, 4, steel );
                // Officials and fans beside the corridor, looking at the gate.
                if ( x < 14.0f && rng.uniform() < 0.8f )
                    for ( int row = 0; row < 2; ++row )
                    {
                        const float zz = za + side * ( 1.2f + row * 1.1f + rng.range( 0.0f, 0.4f ) );
                        const float xx = x + rng.range( 0.0f, 1.6f );
                        startFans.push_back( { xx, height( xx, zz ), zz } );
                    }
            }
        // The flags of the nations beside the hut.
        static const char *const Codes[] = { "AUT", "SUI", "ITA", "FRA", "NOR", "GER", "USA", "SLO" };
        for ( int i = 0; i < 4; ++i )
        {
            const float side = i < 2 ? -1.0f : 1.0f, x = -9.0f + ( i % 2 ) * 4.0f, zz = z + side * 7.0f;
            const float gy = height( x, zz );
            props.tube( { x, gy - 0.2f, zz }, { x, gy + 7.0f, zz }, 0.05f, 5, { 210, 210, 215, 255 } );
            addFlag( signs, { x, gy + 6.9f, zz }, { 1.0f, 0.0f, -0.3f * side }, 1.5f, Codes[( i + seed ) % 8],
                     x + seed );
        }
    }
    {
        // The finish arch, the stands on both sides of the run-out, the fans in front.
        const float x = m_finish, z = courseZ( x ), hw = halfWidth( x ) + 2.0f, y = courseY( x );
        props.cube( { x, y + 3.5f, z - hw }, { 1.2f, 7.0f, 1.2f }, { 210, 30, 40, 255 } );
        props.cube( { x, y + 3.5f, z + hw }, { 1.2f, 7.0f, 1.2f }, { 210, 30, 40, 255 } );
        props.cube( { x, y + 6.6f, z }, { 1.0f, 1.6f, 2.0f * hw + 1.2f }, { 230, 230, 235, 255 } );
        // On the arch's beam, on both faces: ZIEL in the middle, the timekeeper and the ski maker beside it.
        for ( float face : { -0.51f, 0.51f } )
        {
            const float len = 10.4f, half = 0.5f * len;
            addSign( signs, { x + face, y + 5.95f, z - half }, { x + face, y + 5.95f, z + half }, { 0.0f, 1.3f, 0.0f },
                     signCell( SignE::BANNER, B_FINISH ) );
            if ( hw > half + len )
                for ( float side : { -1.0f, 1.0f } )
                {
                    const float z0 = z + side * ( half + 0.2f ), z1 = z + side * ( half + 0.2f + len );
                    addSign( signs, { x + face, y + 5.95f, std::min( z0, z1 ) },
                             { x + face, y + 5.95f, std::max( z0, z1 ) }, { 0.0f, 1.3f, 0.0f },
                             signCell( SignE::BANNER, side < 0.0f ? B_TIMING : B_SKIS ) );
                }
        }
        for ( float side : { -1.0f, 1.0f } )
            for ( int r = 0; r < 10; ++r )
            {
                const float x0 = x + 15.0f, x1 = x + 120.0f;
                const float zz = z + side * ( 37.0f + r * 0.95f );
                const float top = std::max( height( x0, zz ), height( x1, zz ) ) + 0.45f * ( r + 1 );
                const float bottom = std::min( courseY( x0 ), courseY( x1 ) ) - 2.0f;
                props.box( { 0.5f * ( x0 + x1 ), 0.5f * ( top + bottom ), zz }, { 0.5f * ( x1 - x0 ), 0, 0 },
                           { 0, 0.5f * ( top - bottom ), 0 }, { 0, 0, 0.475f }, { 168, 168, 172, 255 } );
                // The fans' banners hung on the stand's front.
                if ( r == 0 )
                    for ( float bx = x0 + 4.0f; bx + 3.0f < x1; bx += 8.5f )
                        addSign( signs, { bx, top - 0.82f, zz - side * 0.49f },
                                 { bx + 2.6f, top - 0.82f, zz - side * 0.49f }, { 0.0f, 0.65f, 0.0f },
                                 signCell( SignE::FAN, static_cast<int>( bx * 0.37f ) + ( side > 0.0f ? 3 : 0 ) ) );
                for ( float px = x0 + 1.0f; px < x1 - 1.0f; px += 0.75f )
                    if ( rng.uniform() < 0.8f ) addSpectator( crowd, { px, top, zz }, { px - 15.0f, top, z }, rng );
            }
        m_fanSpots.clear();
        for ( float px = x + 12.0f; px < x + 70.0f; px += 3.5f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float zz = z + side * 35.6f;
                m_fanSpots.push_back( { px, height( px, zz ), zz } );
            }
    }
    m_props = props.build();
    m_signs = signs.build();
    // The finish fans look up the run-out, the start's at the gate.
    std::vector<Vector3> look;
    for ( const Vector3 &p : m_fanSpots ) look.push_back( { p.x - 25.0f, p.y, courseZ( m_finish ) } );
    for ( const Vector3 &p : startFans )
    {
        m_fanSpots.push_back( p );
        look.push_back( { 0.0f, courseY( 0.0f ) + 1.0f, courseZ( 0.0f ) } );
    }
    m_fans.build( m_fanSpots, 17 + m_spec.m_seed, look, crowd );

    // The TV: the video wall at the end of the run-out looking up the course (the stands see it, and the racer in
    // the last schuss), a crane beside the finish arch, cameramen beyond the nets down the course (the TV picture
    // comes from the one nearest the racer), photographers kneeling by the finish.
    {
        const float zc = courseZ( m_finish ), hw = halfWidth( m_finish );
        const float wx = m_finish + 150.0f;
        m_tv.wall( { wx, height( wx, zc ), zc }, { -1.0f, 0.0f, 0.0f }, 12.0f, 2.6f, m_spec.m_name );
        const float cx = m_finish + 6.0f, cz = zc - ( hw + NetMargin + 8.0f );
        m_tv.crane( { cx, height( cx, cz ), cz }, 7.5f, { m_finish - 30.0f, courseY( m_finish - 30.0f ), zc } );
        int k = 0;
        for ( float x = 160.0f; x < m_finish - 60.0f; x += 330.0f, ++k )
        {
            // On platforms between the two nets, high enough to see over the inner one.
            const float side = k % 2 ? 1.0f : -1.0f, z = courseZ( x ) + side * ( halfWidth( x ) + NetMargin + 2.2f );
            m_tv.cameraman( { x, height( x, z ), z }, { x - 40.0f, courseY( x - 40.0f ), courseZ( x - 40.0f ) }, 2.2f );
        }
        const float tx = m_finish - 20.0f, tz = courseZ( tx ) + ( halfWidth( tx ) + NetMargin + 2.2f );
        m_tv.cameraman( { tx, height( tx, tz ), tz }, { tx - 50.0f, courseY( tx - 50.0f ), courseZ( tx - 50.0f ) },
                        2.2f );
        for ( int i = 0; i < 5; ++i )
        {
            const float side = i % 2 ? 1.0f : -1.0f, x = m_finish + 3.0f + i * 1.6f;
            const float z = courseZ( x ) + side * ( halfWidth( x ) + NetMargin + 1.2f );
            m_tv.photographer( { x, height( x, z ), z },
                               { m_finish - 25.0f, courseY( m_finish - 25.0f ), courseZ( m_finish - 25.0f ) } );
        }
        m_tv.avoid( m_trees );
        m_tv.build();
    }

    // Life at the edge (Sideline.h): the starter beside the gate and a coach across from him; a coach on either side
    // of the run-out and a marshal waving a flag beside it, a course worker side-slipping the last slope's edge
    // between the runs. None of them on the piste.
    {
        m_sideline.clear();
        m_sideline.setGround( []( const void *d, float x, float z ) { return static_cast<const Downhill *>( d )->height( x, z ); },
                              this );
        const Color red = { 200, 40, 44, 255 }, blue = { 30, 70, 150, 255 }, orange = { 235, 120, 30, 255 };
        const float z0 = courseZ( 1.5f );
        m_sideline.add( SidelineE::STARTER, { 1.5f, 0.0f, z0 + 1.7f }, { 0.0f, courseY( 0.0f ), z0 }, 3u, red );
        m_sideline.add( SidelineE::COACH, { 4.5f, 0.0f, courseZ( 4.5f ) - 2.4f }, { 0.0f, courseY( 0.0f ), z0 }, 5u, blue );
        const float fz = courseZ( m_finish ), fw = halfWidth( m_finish );
        for ( int s = 0; s < 2; ++s )
        {
            const float side = s == 0 ? 1.0f : -1.0f, x = m_finish + 12.0f + 4.0f * s;
            m_sideline.add( SidelineE::COACH, { x, 0.0f, courseZ( x ) + side * ( halfWidth( x ) + 1.8f ) },
                            { m_finish - 20.0f, courseY( m_finish - 20.0f ), fz }, 11u + s, s == 0 ? blue : red );
        }
        const float mx = m_finish + 24.0f;
        m_sideline.add( SidelineE::FLAG, { mx, 0.0f, courseZ( mx ) + ( halfWidth( mx ) + 3.0f ) },
                        { m_finish - 30.0f, courseY( m_finish - 30.0f ), fz }, 21u, orange );
        const float wx = m_finish - 70.0f, wz = courseZ( wx ) + ( halfWidth( wx ) - 1.2f );
        m_sideline.add( SidelineE::WORKER, { wx, 0.0f, wz }, { wx + 30.0f, 0.0f, courseZ( wx + 30.0f ) + ( halfWidth( wx + 30.0f ) - 1.2f ) },
                        31u, orange );
        ( void )fw;
    }
}

void Downhill::reset()
{
    m_run = RunE::START;
    m_pos = { 0.0f, courseY( 0.0f ), courseZ( 0.0f ) };
    m_vel = { 0, 0, 0 };
    m_yaw = std::atan2( courseZ( 3.0f ) - courseZ( 0.0f ), 3.0f );
    m_yawRate = 0.0f;
    m_tuck = 0.0f;
    m_skid = 0.0f;
    m_lean = 0.0f;
    m_air = false;
    m_skiUp = normal( m_pos.x, m_pos.z );
    m_takeoffX = 0.0f;
    m_jumpLen = 0.0f;
    m_jumpMsg = -1.0f;
    m_flights = 0;
    m_longest = 0.0f;
    m_hardest = 0.0f;
    m_time = 0.0f;
    m_penalty = 0.0f;
    m_runTime = 0.0f;
    m_maxSpeed = 0.0f;
    m_pushes = 0;
    m_splitCount = 0;
    m_splitShown = -1.0f;
    m_board.begin();
    m_boardReady = false;
    m_gateMsg = -1.0f;
    m_newBest = false;
    m_lastMark = m_pos;
    m_landed = 99.0f;
    m_impact = 0.0f;
    m_pose.snap();
    m_pose.tumble().stop();
    m_pose.cheer().stop();
    m_breath.clear();
    m_breathEffort = 0.0f;
    m_suitSnow.clear();
    for ( GateS &g : m_gates ) g.m_result = 0;
    m_gsAim = 0;
    m_gsUntil = 9.0f;
    m_verdict = CueVerdictE::NONE;
    m_verdictAge = 9.0f;
    m_taps = 0;
    m_tapsGood = 0;
    m_stickShown = 0.0f;
    m_tapAccepted = false;
    m_edgeBuzz = 0.0f;
    m_netBrush = 0.0f;
    m_netWas = false;
    m_chase.reset();
    m_camPos = m_pos + Vector3{ -6.0f, 2.5f, 0.0f };
    m_camTarget = m_pos + Vector3{ 10.0f, -3.0f, 0.0f };
}

void Downhill::step( float steer, float tuckWant, float brake )
{
    const float dt = Step;
    m_tuck = approach( m_tuck, tuckWant * ( 1.0f - brake ), 6.0f, dt );
    const float speed = Vector3Length( m_vel );
    if ( m_run == RunE::CRASHED && m_pose.tumble().on() )
    {
        // The body's own fall (Tumble.h) carries the racer: where it slides, how fast, against the net.
        m_pose.tumble().at( m_runTime );
        m_pos = m_pose.tumble().spot();
        m_vel = m_pose.tumble().velocity();
        return;
    }
    if ( m_run == RunE::CRASHED )
    {
        // Tumbling to a stop; the safety net catches the body (it slides along it, not through).
        m_vel = m_vel * std::exp( -1.4f * dt );
        m_pos = m_pos + m_vel * dt;
        const float centre = courseZ( m_pos.x ), net = halfWidth( m_pos.x ) + NetMargin - 0.4f;
        if ( std::fabs( m_pos.z - centre ) > net && m_pos.x < m_finish + 40.0f )
        {
            const float side = m_pos.z > centre ? 1.0f : -1.0f;
            m_pos.z = centre + side * net;
            if ( m_vel.z * side > 0.0f ) m_vel.z *= -0.15f;
            m_vel.x *= std::exp( -2.5f * dt );
        }
        m_pos.y = std::max( m_pos.y + m_vel.y * dt, height( m_pos.x, m_pos.z ) );
        m_vel.y = 0.0f;
        return;
    }
    // Steering: quicker standing than tucked, slower the faster it goes; in the air the skis turn only a little.
    // Giant slalom skis turn more willingly than downhill skis.
    const float agile = m_giant ? 1.3f : 1.0f;
    const float rate = lerpf( 1.6f, 0.85f, m_tuck ) * agile * ( 1.0f / ( 1.0f + speed / 40.0f ) ) * ( m_air ? ( g_humanStep ? 0.5f : 0.25f ) : 1.0f );
    m_yawRate = approach( m_yawRate, steer * rate, 8.0f, dt );
    m_yaw += m_yawRate * dt;
    const Vector3 heading = { std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) };

    if ( m_air )
    {
        m_airTime += dt;
        const float drag = 0.5f * AirDensity * lerpf( UprightDrag, tuckDrag(), m_tuck ) * speed / RacerMass;
        m_vel = m_vel + ( Vector3{ 0.0f, -Gravity, 0.0f } - m_vel * drag ) * dt;
        m_pos = m_pos + m_vel * dt;
        const float ground = height( m_pos.x, m_pos.z );
        // The skis turn towards the slope below, as the racers hold them to land.
        m_skiUp = Vector3Normalize( approach3( m_skiUp, normal( m_pos.x, m_pos.z ), 3.0f, dt ) );
        if ( m_pos.y <= ground )
        {
            const Vector3 n = normal( m_pos.x, m_pos.z );
            const float   into = -Vector3DotProduct( m_vel, n );
            m_pos.y = ground;
            m_air = false;
            m_skiUp = n;
            m_jumpLen = m_pos.x - m_takeoffX;
            if ( m_jumpLen > 15.0f )
            {
                ++m_flights;
                m_longest = std::max( m_longest, m_jumpLen );
                m_hardest = std::max( m_hardest, into );
                m_jumpMsg = 0.0f;
                TraceLog( LOG_INFO, "DOWNHILL: %s flight from %.0f m: %.1f m, %.2f s, into the slope at %.1f m/s", m_spec.m_name,
                          m_takeoffX, m_jumpLen, m_airTime, into );
            }
            if ( into > HardLanding )
            {
                TraceLog( LOG_INFO, "DOWNHILL: %s fell landing at %.0f m", m_spec.m_name, m_pos.x );
                m_run = RunE::CRASHED;
                m_runTime = 0.0f;
                return;
            }
            // The legs take the landing; a hard one costs a little speed.
            m_vel = m_vel + n * into;
            m_vel = m_vel * ( 1.0f - 0.01f * into );
        }
        return;
    }

    const Vector3 n = normal( m_pos.x, m_pos.z );
    // Along the ground: gravity's share, the edges turning the velocity towards the skis, drag, friction.
    Vector3       h = heading - n * Vector3DotProduct( heading, n );
    h = Vector3Normalize( h );
    Vector3 v = m_vel - n * Vector3DotProduct( m_vel, n );
    const float sp = Vector3Length( v );
    if ( sp > 0.3f )
    {
        const Vector3 dir = v * ( 1.0f / sp );
        const float   cosA = clampf( Vector3DotProduct( dir, h ), -1.0f, 1.0f );
        const float   angle = std::acos( cosA );
        // The edges turn the velocity towards the skis (carving), quicker standing than tucked.
        const float grip = lerpf( 3.0f, 1.8f, m_tuck ) * agile * ( 1.0f + brake );
        const float turn = std::min( angle, grip * dt );
        Vector3     axis = Vector3CrossProduct( dir, h );
        if ( Vector3Length( axis ) > 1e-5f )
        {
            axis = Vector3Normalize( axis );
            v = Vector3RotateByAxisAngle( v, axis, turn );
        }
        // Sliding sideways burns speed.
        m_skid = approach( m_skid, clampf( ( angle - 0.12f ) / 0.6f, 0.0f, 1.0f ), 10.0f, dt );
        const float slip = std::sin( std::min( angle, 1.5f ) );
        v = v * ( 1.0f - ( 1.1f * slip * slip + 0.9f * brake ) * dt );
    }
    const Vector3 g = Vector3{ 0.0f, -Gravity, 0.0f };
    const Vector3 gt = g - n * Vector3DotProduct( g, n );
    const float   drag = 0.5f * AirDensity * lerpf( UprightDrag, tuckDrag(), m_tuck ) * sp * sp / RacerMass;
    const float   fric = Friction * ( g_humanStep ? careerBoost().m_glide : 1.0f ) * Gravity * std::max( 0.0f, n.y );   // a career's wax
    Vector3       dec = { 0, 0, 0 };
    if ( sp > 0.05f ) dec = v * ( -( drag + fric ) / sp );
    v = v + ( gt + dec ) * dt;
    if ( m_run == RunE::FINISHED ) v = v * std::exp( -0.55f * dt );   // braking after the line
    // Moving on. Where the ground falls away faster than gravity can follow (over a jump's lip), the racer flies: a
    // free fall from here would stay above the ground. (The course's gentle bends never do that, a lip always does.)
    Vector3     next = m_pos + v * dt;
    const float ground = height( next.x, next.z );
    const float freeY = m_pos.y + m_vel.y * dt - 0.5f * Gravity * dt * dt;
    if ( freeY > ground + 0.002f && sp > 12.0f )
    {
        m_air = true;
        m_airTime = 0.0f;
        m_takeoffX = m_pos.x;
    }
    else
    {
        next.y = ground;
        m_skiUp = normal( next.x, next.z );
    }
    m_vel = v;
    m_pos = next;
    // The lean into the turn, from the turn's sideways acceleration.
    m_lean = approach( m_lean, clampf( std::atan( sp * m_yawRate / Gravity ), -0.9f, 0.9f ), 8.0f, dt );

    // The nets.
    const float off = std::fabs( m_pos.z - courseZ( m_pos.x ) );
    if ( off > halfWidth( m_pos.x ) + NetMargin && m_pos.x < m_finish + 40.0f && g_humanStep && m_help >= 1.0f && !m_air )
    {
        // The beginner's help: the net holds him, the skis scrape along it and the speed is gone (a fall only without the help).
        const float side = m_pos.z > courseZ( m_pos.x ) ? 1.0f : -1.0f;
        m_pos.z = courseZ( m_pos.x ) + side * ( halfWidth( m_pos.x ) + NetMargin - 0.3f );
        if ( m_vel.z * side > 0.0f ) m_vel.z *= -0.2f;
        m_vel = m_vel * std::exp( -1.6f * dt );
        m_netBrush = 0.4f;
    }
    else if ( off > halfWidth( m_pos.x ) + NetMargin && m_pos.x < m_finish + 40.0f )
    {
        TraceLog( LOG_INFO, "DOWNHILL: %s into the nets at %.0f m", m_spec.m_name, m_pos.x );
        m_run = RunE::CRASHED;
        m_runTime = 0.0f;
        m_vel = m_vel * 0.3f;
    }
}

void Downhill::frame( SportContextS &c, const InputS &in, float dt )
{
    m_clock += dt;
    m_runTime += dt;
    m_sinceSkate += dt;
    float steer = in.m_jump.m_balance;
    // The right trigger tucks by its travel (half pressed half a tuck: the drag and the pose between upright and the
    // full tuck), the left one brakes by its travel; the action held is the full tuck, the stick back the brake.
    float tuck = std::max( in.m_holdButton ? 1.0f : 0.0f, in.m_triggerRight );
    float brake = std::max( clampf( in.m_jump.m_posture, 0.0f, 1.0f ), in.m_triggerLeft );
    bool  action = in.m_jump.m_action;
    // The slow motion of the run, from the result: any button ends it.
    if ( m_replay )
    {
        if ( in.m_camera )
            m_director.next();
        else if ( in.m_jump.m_action || in.m_back )
            m_replay = false;
        updateReplay( dt );
        action = false;
    }
    else if ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime > 1.2f && !m_tape.empty() &&
              ( in.m_camera || ( c.m_launch.m_replay && !m_replayShown ) ) )
    {
        m_replay = true;
        m_replayShown = true;
        m_replayEnd = m_clock - 0.5f;
        m_replayT = std::max( m_replayEnd - 12.0f, 0.0f );
        // A downhill's replay starts on the cable camera; the finish line in the super slow motion.
        m_director.start( ReplayCamE::CABLE, { m_finishClock } );
        m_replayAt = { m_replayFrame.m_m.m12, m_replayFrame.m_m.m13, m_replayFrame.m_m.m14 };
        updateReplay( 0.0f );
        action = false;
    }
    else if ( in.m_back )
        m_done = true;
    if ( c.m_launch.m_demo && !m_replay )
    {
        autoPilot( steer, tuck, brake );
        action = ( m_run == RunE::START && m_runTime > 1.0f ) ||
                 ( m_run == RunE::RACE && m_pos.x < 30.0f && m_sinceSkate >= 0.6f ) ||
                 ( m_run == RunE::FINISHED && m_runTime > 6.0f ) ||
                 ( m_run == RunE::CRASHED && m_runTime > std::max( 6.0f, m_pose.tumble().doneAt() + 1.0f ) );
    }

    // The player's hands become the skis' steering (the guide, the tuck by itself, the giant slalom's taps).
    if ( !c.m_launch.m_demo && !m_replay && m_run == RunE::RACE )
    {
        const bool tapped = in.m_jump.m_action && ( !m_giant || m_pos.x > 40.0f || m_gsAim > 0 );
        const float stickIn = steer, tuckIn = tuck, brakeIn = brake;
        controls( stickIn, tuckIn, brakeIn, tapped, dt, steer, tuck, brake );
    }

    // The tutorial's moments (Tutorial.h): the start, the first push, a straight to tuck on, a gate to take, a gate's beat and its tap.
    if ( c.m_tutor )
    {
        if ( m_run == RunE::START && m_runTime > 0.3f ) tutorialEvent( c, "start" );
        if ( m_run == RunE::RACE )
        {
            if ( m_pos.x > 3.0f ) tutorialEvent( c, "go" );
            if ( m_pushes >= 4 ) tutorialEvent( c, "pushed" );
            if ( m_pos.x > 40.0f )
            {
                const int next = nextGate();
                if ( m_giant )
                {
                    if ( m_gsAim < static_cast<int>( m_gates.size() ) && m_gsUntil < 0.9f ) tutorialEvent( c, "turn" );
                    if ( m_tapAccepted ) tutorialEvent( c, "tap" );
                }
                else
                {
                    float s0 = 0.0f, t0 = 0.0f, b0 = 0.0f;
                    autoPilot( s0, t0, b0 );
                    if ( t0 > 0.5f && !m_air && Vector3Length( m_vel ) > 15.0f ) tutorialEvent( c, "straight" );
                    if ( m_tuck > 0.7f ) tutorialEvent( c, "tucked" );
                    if ( next >= 0 && m_gates[next].m_x - m_pos.x < 80.0f ) tutorialEvent( c, "gate" );
                    for ( float j : m_spec.m_jumps )
                        if ( j - m_pos.x > 10.0f && j - m_pos.x < 90.0f ) tutorialEvent( c, "jump" );
                }
            }
            if ( m_pos.x > 5.0f && m_pos.x > m_finish - 5.0f ) tutorialEvent( c, "finish" );
            for ( const GateS &g : m_gates )
                if ( g.m_result > 0 && !m_giant ) tutorialEvent( c, "passed" );
        }
        if ( m_run == RunE::FINISHED ) tutorialEvent( c, "finish" );
    }
    m_tapAccepted = false;

    switch ( m_run )
    {
    case RunE::START:
        // Out of the start house: the first press opens the gate, more presses skate.
        if ( action )
        {
            leaveStart();
            m_rec.clear();
            m_tape.clear();
            m_poseTape.clear();
            c.m_audio.beep( true );
            commentary().go( GoE::COURSE );
            rumble( 0.25f, 0.2f, 0.15f );
        }
        break;
    case RunE::RACE:
        m_time += dt;
        if ( action && m_pushes < 6 && m_pos.x < 35.0f ) rumble( 0.0f, 0.25f, 0.1f );
        if ( action ) skate();
        break;
    case RunE::FINISHED:
    case RunE::CRASHED:
        if ( m_runTime > 1.2f && action )
        {
            // The other player's turn, or a new race once everybody is through.
            if ( m_race.finished() && m_event )
            {
                m_eventOver = true;   // the winter games go on with the medals
                m_done = true;
            }
            else if ( m_race.finished() )
                newRace();
            else
            {
                m_human = m_race.humanUp();
                m_runIndex = m_race.run();
                dress( m_human );
            }
            reset();
            if ( !m_done ) commentary().raceStart( m_race, m_human );
        }
        steer = 0.0f;
        break;
    }

    const RunE before = m_run;
    m_wasAir = m_air;
    m_brakeIn = brake;
    const float airBefore = m_airTime;
    if ( m_run != RunE::START )
    {
        m_accum += dt;
        while ( m_accum >= Step )
        {
            g_humanStep = true;
            step( steer, tuck, m_run == RunE::FINISHED ? 1.0f : brake );
            g_humanStep = false;
            m_accum -= Step;
        }
    }
    const float speed = Vector3Length( m_vel );
    if ( m_run == RunE::RACE && speed >= ( m_giant ? 22.0f : 33.4f ) && m_maxSpeed < ( m_giant ? 22.0f : 33.4f ) )
        commentary().react( ReactE::FAST, 0.6f );
    if ( m_run == RunE::RACE && m_jumpMsg == 0.0f && m_jumpLen > 40.0f )
    {
        commentary().react( ReactE::AIR, 0.6f );
        // A competition's recap keeps the longest jump of the run, as the skis come down.
        highlights().noteEvent( HighlightE::SCENE, L( "Weiter Sprung", "Big jump" ), number( m_jumpLen, 0 ) + " m", m_jumpLen );
    }
    m_maxSpeed = std::max( m_maxSpeed, speed );

    // The pad: a knock on landing, a buzz where the skis slide, a low hum at speed, a hard knock in a fall.
    if ( m_wasAir && !m_air )
    {
        rumble( clampf( 0.25f + airBefore * 0.35f, 0.25f, 0.95f ), 0.35f, 0.35f );
        m_chase.bump( clampf( 0.25f + airBefore * 0.4f, 0.25f, 0.9f ) );   // the picture shakes on the landing
    }
    // The giant slalom's taps: a light tick on the beat, a dull buzz when it is off; a skid with no tap is felt at once.
    if ( m_giant && m_verdictAge < 1.5f * dt && m_verdict != CueVerdictE::NONE )
    {
        if ( m_verdict == CueVerdictE::PERFECT || m_verdict == CueVerdictE::GOOD )
            rumble( 0.0f, 0.3f, 0.07f );
        else
            rumble( 0.45f, 0.2f, 0.14f );
    }
    if ( m_edgeBuzz > 0.0f )
    {
        rumble( 0.4f, 0.45f, 0.15f );
        m_chase.bump( 0.18f );
        m_edgeBuzz = 0.0f;
    }
    // A scrape along the net (the beginner's help): a knock, then the skis rattle against it.
    if ( m_netBrush >= 0.39f && !m_netWas )
    {
        rumble( 0.7f, 0.5f, 0.25f );
        m_chase.bump( 0.5f );
    }
    m_netWas = m_netBrush >= 0.39f;
    m_netBrush = std::max( 0.0f, m_netBrush - dt );
    // The legs take the landing: the longer the flight, the deeper (the body's spring).
    if ( m_wasAir && !m_air )
    {
        m_landed = 0.0f;
        m_impact = clampf( airBefore / 2.2f, 0.2f, 1.0f );
    }
    else
        m_landed += dt;
    // The skis' chatter: a low hum that grows with the speed, a buzz where the edges slide (and, in the giant slalom, where they bite).
    if ( m_run == RunE::RACE )
        rumbleHold( clampf( ( speed - 25.0f ) / 60.0f, 0.0f, 0.25f ),
                    std::max( m_skid * 0.45f, m_giant ? clampf( std::fabs( m_lean ) * 0.25f, 0.0f, 0.18f ) : 0.0f ) );
    // (COLDGOLD_FALL: down after so many seconds of the run, to look at the falls.)
    if ( m_run == RunE::RACE && tumbleForcedAt() >= 0.0f && m_runTime > tumbleForcedAt() && !m_replay )
    {
        m_run = RunE::CRASHED;
        m_runTime = 0.0f;
    }
    if ( before == RunE::RACE && m_run == RunE::CRASHED )
    {
        // The real fall: thrown with the run's speed (onto the back off a landing, over an edge in a turn, against
        // the net), sliding on the slope, held by the net.
        TumbleStartS ts;
        ts.m_frame = m_pose.world( racerMatrix() );
        ts.m_vel = m_vel;
        ts.m_side = m_lean > 0.05f ? -1.0f : 1.0f;
        ts.m_cause = m_landed < 0.05f ? TumbleCauseE::BACK : TumbleCauseE::EDGE;
        ts.m_gear = TumbleGearE::SKIS;
        ts.m_seed = static_cast<unsigned>( m_pos.x * 7.0f ) + static_cast<unsigned>( m_runIndex ) * 131u + 17u;
        ts.m_spin = clampf( Vector3Length( m_vel ) / 24.0f, 0.5f, 1.4f );
        m_pose.tumble().start(
            ts, []( const void *d, float x, float z ) { return static_cast<const Downhill *>( d )->height( x, z ); },
            this,
            []( const void *d, Vector3 p )
            {
                const Downhill *h = static_cast<const Downhill *>( d );
                if ( p.x > h->m_finish + 40.0f ) return Vector3{};
                const float centre = h->courseZ( p.x ), net = h->halfWidth( p.x ) + NetMargin - 0.3f;
                const float off = p.z - centre;
                return std::fabs( off ) <= net ? Vector3{} : Vector3{ 0.0f, 0.0f, ( off > 0.0f ? net : -net ) - off };
            } );
        haptic( HapticE::FALL );
        m_chase.bump( 1.0f );
        m_race.humanFinished( -1.0f );
        m_breathEffort = 0.9f;
        commentary().react( ReactE::FALL );
    }
    // The tape for the replay: the run and three seconds after it.
    if ( m_run == RunE::RACE || ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) &&
                                  m_runTime < ( m_run == RunE::CRASHED ? 6.0f : 3.0f ) ) )
    {
        m_tape.record( { m_clock, m_run == RunE::CRASHED ? m_runTime * 6.0f : 0.0f, racerMatrix(),
                         m_run == RunE::FINISHED ? 0.0f : clampf( 0.35f + 0.65f * m_tuck, 0.0f, 1.0f ),
                         m_run == RunE::CRASHED ? 1.0f : 0.0f } );
        // The body's state beside it, 45 times a second.
        if ( m_poseTape.empty() || m_clock - m_poseTape.back().m_t >= 1.0f / 45.0f )
            m_poseTape.push_back( { m_clock, bodyState() } );
    }
    if ( m_run == RunE::RACE )
    {
        const Matrix rm = racerMatrix();
        m_rec.record( { m_time, m_pos.x, rm, clampf( 0.35f + 0.65f * m_tuck, 0.0f, 1.0f ), m_lean } );
        const float at = m_best.timeAt( m_pos.x );
        m_ghostGapOk = m_ghostOn && at >= 0.0f;
        if ( m_ghostGapOk ) m_ghostGap = m_time - at;
    }

    // Gates, splits, the finish.
    if ( m_run == RunE::RACE )
    {
        const float penaltyBefore = m_penalty;
        judgeGates();
        if ( m_penalty > penaltyBefore )
        {
            rumble( 0.3f, 0.7f, 0.3f );
            m_chase.bump( 0.3f );
            commentary().react( ReactE::GATE );
        }
        // The television's split against the leader: his time at each point is his total in the shape of the best run's
        // (or the computer's reference run's) pace; the second run of the giant slalom has no leader to name.
        if ( !m_boardReady )
        {
            m_boardReady = true;
            const float lead = m_runIndex == 0 ? m_race.leaderAfter( 0 ) : 0.0f;
            const std::vector<int> order = m_race.standings();
            if ( lead > 0.0f && m_best.time() > 0.0f && !order.empty() )
                for ( int k = 0; k < m_board.points(); ++k )
                {
                    const float at = m_best.timeAt( m_finish * static_cast<float>( k + 1 ) / static_cast<float>( m_board.points() + 1 ) );
                    if ( at > 0.0f ) m_board.leader( k, lead * at / m_best.time(), m_race.field()[order[0]].m_name );
                }
        }
        m_board.player( m_pos.x / m_finish, m_time + m_penalty );
        // The announcer's split against the best run's (the giant slalom keeps none).
        if ( m_splitShown == 0.0f && m_splitCount > 0 )
        {
            const float ref = c.m_settings.best( kind(), m_spec.key() ).m_splits[m_splitCount - 1];
            if ( ref > 0.0f ) commentary().split( m_splits[m_splitCount - 1] - ref );
        }
        if ( m_pos.x >= m_finish )
        {
            m_run = RunE::FINISHED;
            m_finishClock = m_clock;
            m_runTime = 0.0f;
            m_breathEffort = 1.0f;
            const float total = m_time + m_penalty;
            TraceLog( LOG_INFO, "DOWNHILL: %s %.2f s (penalty %.1f), top %.1f km/h", m_spec.m_name, total, m_penalty,
                      m_maxSpeed * 3.6f );
            // A faster run than the ghost's becomes the ghost (not the demo's).
            if ( !c.m_launch.m_demo && ( m_ownBest <= 0.0f || total < m_ownBest ) )
            {
                m_rec.finish( total );
                m_rec.save( kind(), m_spec.key() );
                m_ownBest = total;
                if ( m_ghostFrom.empty() ) m_best = m_rec;   // a shared ghost stays the one raced against
                m_ghostMine = true;
            }
            // The record: the downhill's run, the giant slalom's two runs together.
            const int me = m_race.racerOf( m_human );
            m_race.humanFinished( total );
            const float sum = m_race.total( me );
            m_newBest = false;
            if ( m_race.done( me ) == m_race.runs() && sum > 0.0f )
            {
                RecordS &rec = c.m_settings.record( kind(), m_spec.key() );
                m_newBest = rec.m_time <= 0.0f || sum < rec.m_time;
                if ( m_newBest && !c.m_launch.m_demo && m_previewX <= 0.0f )
                {
                    c.m_audio.fanfare( false );
                    c.m_settings.logRecord( std::string( kind() ) + ":" + m_spec.key(), sum );
                }
                if ( m_newBest )
                {
                    rec.m_time = sum;
                    for ( int i = 0; i < 3; ++i ) rec.m_splits[i] = m_giant ? 0.0f : m_splits[i];
                    if ( !c.m_launch.m_demo ) steamScore( std::string( kind() ) + ":" + m_spec.key(), static_cast<int>( sum * 1000.0f ), true );
                }
            }
            c.m_audio.cowbells( 4.0f );
            haptic( HapticE::FINISH );
            commentary().raceFinish( m_race, m_human, m_newBest ? BestE::TIME : BestE::NONE );
            // The feelings after the run (Cheer.h), once the racer has stopped: a record, the lead, a medal's place,
            // a decent run or a poor one.
            const int place = m_race.place( m_human );
            if ( m_newBest || place == 1 ) m_fans.wave();   // the stands answer a record, a new leader, with a wave
            m_pose.cheer().start( m_newBest     ? CheerResultE::RECORD
                                  : place == 1  ? CheerResultE::WIN
                                  : place <= 3  ? CheerResultE::PODIUM
                                  : place <= 10 ? CheerResultE::GOOD
                                                : CheerResultE::POOR,
                                  static_cast<unsigned>( total * 100.0f ), true );
        }
    }
    if ( m_splitShown >= 0.0f ) m_splitShown += dt;
    if ( m_gateMsg >= 0.0f ) m_gateMsg += dt;
    if ( m_jumpMsg >= 0.0f ) m_jumpMsg += dt;

    // Tracks in the snow every 40 cm on the ground; spray where the skis slide.
    if ( !m_air && m_run != RunE::CRASHED && m_run != RunE::START && Vector3Distance( m_pos, m_lastMark ) > 0.4f )
    {
        const Matrix  mm = racerMatrix();
        const Vector3 left = { mm.m0, mm.m1, mm.m2 }, up = { mm.m4, mm.m5, mm.m6 };
        TrackS        t;
        t.m_left = m_pos + left * 0.12f + up * 0.03f;
        t.m_right = m_pos - left * 0.12f + up * 0.03f;
        t.m_skid = m_skid;
        m_tracks.push_back( t );
        if ( m_tracks.size() > 9000 ) m_tracks.erase( m_tracks.begin(), m_tracks.begin() + 1000 );
        m_lastMark = m_pos;
    }
    if ( !m_air && m_run != RunE::START && ( m_skid > 0.15f || m_run == RunE::CRASHED ) && speed > 5.0f )
        for ( int i = 0; i < 3; ++i )
        {
            SprayS s;
            s.m_pos = m_pos + Vector3{ m_rng.range( -0.3f, 0.3f ), 0.1f, m_rng.range( -0.3f, 0.3f ) };
            const Vector3 side = { -std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
            s.m_vel = m_vel * 0.5f + side * ( m_rng.range( -4.0f, 4.0f ) ) + Vector3{ 0.0f, m_rng.range( 1.0f, 3.5f ), 0.0f };
            s.m_life = m_rng.range( 0.4f, 0.9f );
            m_spray.push_back( s );
        }
    for ( SprayS &s : m_spray )
    {
        s.m_vel.y -= 7.0f * dt;
        s.m_vel = s.m_vel * std::exp( -2.0f * dt );
        s.m_pos = s.m_pos + s.m_vel * dt;
        s.m_life -= dt;
    }
    std::erase_if( m_spray, []( const SprayS &s ) { return s.m_life <= 0.0f; } );
    if ( m_spray.size() > 1200 ) m_spray.erase( m_spray.begin(), m_spray.begin() + 200 );

    // The body (AlpinePose): the run's state, or in the slow motion the state recorded with it; the ghost's from its
    // recorded tuck and lean.
    if ( m_replay != m_replayWas ) m_pose.snap();
    m_replayWas = m_replay;
    if ( m_replay )
    {
        auto it = std::upper_bound( m_poseTape.begin(), m_poseTape.end(), m_replayT,
                                    []( float t, const PoseFrameS &f ) { return t < f.m_t; } );
        if ( it != m_poseTape.begin() )
            m_pose.update( c.m_figure, ( it - 1 )->m_s, m_outfit, dt * 0.4f, &m_replayFrame.m_m );
    }
    else
    {
        const Matrix rm = racerMatrix();
        m_pose.update( c.m_figure, bodyState(), m_outfit, dt, &rm );
    }
    GhostFrameS g;
    if ( m_ghostOn && !m_replay && m_run == RunE::RACE && m_best.at( m_time, g ) )
    {
        AlpineStateS gs;
        gs.m_kind = m_giant ? AlpineKindE::GIANT : AlpineKindE::DOWNHILL;
        gs.m_speed = Vector3Length( m_vel );
        gs.m_tuck = clampf( ( g.m_a - 0.35f ) / 0.65f, 0.0f, 1.0f );
        gs.m_lean = g.m_b;
        gs.m_height = g.m_m.m13 - height( g.m_m.m12, g.m_m.m14 );
        m_ghostAir = gs.m_height > 0.35f ? m_ghostAir + dt : 0.0f;
        if ( m_ghostAir > 0.0f )
        {
            gs.m_phase = AlpinePhaseE::AIR;
            gs.m_time = m_ghostAir;
        }
        m_ghostPose.update( c.m_figure, gs, m_outfit, dt, &g.m_m );
    }
    else
        m_ghostPose.snap();
    // The hockey stop after the line throws a cloud of snow off the edges, ahead the way the racer still slides.
    if ( m_pose.spray() > 0.05f && !m_replay )
    {
        Vector3 at, away;
        m_pose.sprayAt( racerMatrix(), at, away );
        const Vector3 side = { -away.z, 0.0f, away.x };
        const int     n = static_cast<int>( 2.0f + 7.0f * m_pose.spray() );
        for ( int i = 0; i < n; ++i )
        {
            SprayS s;
            s.m_pos = at + side * m_rng.range( -0.9f, 0.9f ) + Vector3{ 0.0f, 0.08f, 0.0f };
            s.m_vel = away * ( speed * 0.7f + m_rng.range( 1.0f, 4.0f ) ) + side * m_rng.range( -2.5f, 2.5f ) +
                      Vector3{ 0.0f, m_rng.range( 1.5f, 4.5f ) * m_pose.spray(), 0.0f };
            s.m_life = m_rng.range( 0.6f, 1.3f );
            m_spray.push_back( s );
        }
    }
    // The finish's hockey stop throws its sheet of snow once; a hard carve sprays off the outside edge (SnowFx).
    if ( !m_replay )
    {
        if ( m_pose.spray() > 0.05f && !m_stopThrown )
        {
            Vector3 at, away;
            m_pose.sprayAt( racerMatrix(), at, away );
            m_fx.hockeyStop( at, m_vel );
            m_stopThrown = true;
        }
        else if ( m_pose.spray() < 0.01f )
            m_stopThrown = false;
        if ( !m_air && m_run == RunE::RACE )
        {
            const Vector3 side = { -std::sin( m_yaw ), 0.0f, std::cos( m_yaw ) };
            m_fx.carve( m_pos, side * ( m_lean > 0.0f ? -1.0f : 1.0f ), m_vel, clampf( ( std::fabs( m_lean ) - 0.15f ) / 0.55f, 0.0f, 1.0f ), dt );
        }
    }
    m_fx.update( dt );
    // The breath in the cold: deep, nervous breaths in the start house, none at speed, out of breath after the line
    // (and after a fall, once the racer lies still), slowing down while the result is read.
    {
        float effort = -1.0f;
        if ( m_run == RunE::START )
            effort = 0.5f;
        else if ( ( m_run == RunE::FINISHED || ( m_run == RunE::CRASHED && m_runTime > 1.5f ) ) && speed < 9.0f )
        {
            m_breathEffort = approach( m_breathEffort, 0.35f, 0.06f, dt );
            effort = m_breathEffort;
        }
        if ( m_replay ) m_breath.clear();
        Vector3 mouth, look;
        m_pose.mouth( racerMatrix(), mouth, look );
        m_breath.update( mouth, look, m_vel, m_replay ? -1.0f : effort, dt );
    }
    // A fall presses snow into the suit where the tumbling body meets the slope; it stays until the next run.
    if ( m_run == RunE::CRASHED && !m_replay )
        m_suitSnow.touch( c.m_figure.body( m_pose.body() ), m_pose.posed(), m_pose.world( racerMatrix() ),
                          [this]( float x, float z ) { return height( x, z ); }, dt );
    updateCamera( dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.4f, 0.0f, 0.2f }, dt );
    m_snowfall.stream( m_replay ? Vector3{} : m_vel, m_run == RunE::RACE ? clampf( ( speed - 12.0f ) / 28.0f, 0.0f, 1.0f ) : 0.0f );

    // The crowd at the finish and the sound.
    const float near = smooth01( ( m_pos.x - ( m_finish - 400.0f ) ) / 350.0f );
    const float want = m_run == RunE::FINISHED ? ( m_runTime < 4.0f ? 1.0f : 0.5f ) : 0.35f * near;
    m_cheer = approach( m_cheer, want, want > m_cheer ? 3.0f : 0.5f, dt );
    if ( m_run == RunE::RACE ) m_fans.react( m_pos, 0.7f );   // those the racer passes cheer harder
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    {
        // The people at the edge: the start's signal, the run's excitement where the racer passes, the workers out
        // between the runs.
        SidelineCueS sc;
        sc.m_focus = m_pos;
        sc.m_excite = m_run == RunE::FINISHED ? ( m_newBest || m_race.place( m_human ) <= 3 ? 1.0f : 0.5f )
                                              : m_run == RunE::RACE ? 0.6f : 0.0f;
        sc.m_signal = m_run == RunE::START ? 0.5f : m_run == RunE::RACE && m_pos.x < 40.0f ? 1.0f + m_runTime : -1.0f;
        sc.m_between = m_run != RunE::RACE;
        sc.m_wind = { 3.0f, 0.0f, 2.0f };
        m_sideline.update( c.m_figure, sc, m_cam.position, dt );
    }
    const float air = clampf( speed / 38.0f, 0.0f, 1.0f );
    c.m_audio.setWind( 0.06f + 0.72f * air * air, 0.3f + 0.6f * air );
    c.m_audio.setSkis( m_air || m_run == RunE::START ? 0.0f : clampf( speed / 30.0f, 0.0f, 1.0f ) * 0.45f + m_skid * 0.35f,
                       0.0f );
    c.m_audio.setCrowd( 0.1f + 0.4f * near, m_cheer );
}

Matrix Downhill::racerMatrix() const
{
    const Vector3 n = m_skiUp;
    const Vector3 heading = { std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) };
    Vector3       f = Vector3Normalize( heading - n * Vector3DotProduct( heading, n ) );
    Vector3       u = n;
    Vector3       l = Vector3CrossProduct( u, f );
    // Into the turn: the lean about the skis' axis (a fall's tumbling is the body's own, AlpinePose).
    const float   roll = -m_lean;
    const Vector3 u2 = u * std::cos( roll ) + l * std::sin( roll );
    const Vector3 l2 = l * std::cos( roll ) - u * std::sin( roll );
    u = u2;
    l = l2;
    f = Vector3CrossProduct( l, u );
    const Vector3 p = m_pos + u * 0.035f;
    Matrix        m = MatrixIdentity();
    m.m0 = l.x, m.m1 = l.y, m.m2 = l.z;
    m.m4 = u.x, m.m5 = u.y, m.m6 = u.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = p.x, m.m13 = p.y, m.m14 = p.z;
    return m;
}

AlpineStateS Downhill::bodyState() const
{
    AlpineStateS s;
    const float  speed = Vector3Length( m_vel );
    s.m_speed = speed;
    s.m_tuck = m_tuck;
    s.m_lean = m_lean;
    s.m_skid = m_skid;
    s.m_brake = m_brakeIn;
    s.m_kind = m_giant ? AlpineKindE::GIANT : AlpineKindE::DOWNHILL;
    s.m_landed = m_landed;
    s.m_impact = m_impact;
    s.m_time = m_runTime;
    switch ( m_run )
    {
    case RunE::START:
        s.m_phase = AlpinePhaseE::GATE;
        break;
    case RunE::FINISHED:
        s.m_phase = AlpinePhaseE::FINISH;
        s.m_best = m_newBest;
        s.m_slow = !m_newBest && m_race.place( m_human ) > 3;
        s.m_side = -1.0f;   // the stop turns the racer towards the camera beside the run-out
        break;
    case RunE::CRASHED:
        s.m_phase = AlpinePhaseE::FALL;
        s.m_side = m_lean > 0.05f ? -1.0f : 1.0f;   // thrown to the outside of the turn
        break;
    case RunE::RACE:
    default:
        if ( m_air )
        {
            s.m_phase = AlpinePhaseE::AIR;
            s.m_time = m_airTime;
            s.m_height = m_pos.y - height( m_pos.x, m_pos.z );
            s.m_sink = -Vector3DotProduct( m_vel, normal( m_pos.x, m_pos.z ) );
        }
        else
        {
            s.m_phase = AlpinePhaseE::RACE;
            // Pushing out of the start: the gate's explosion, then skating steps with the poles.
            if ( m_pushes > 0 && m_pos.x < 40.0f )
            {
                s.m_stroke = m_sinceSkate;
                s.m_strokes = m_pushes;
                s.m_moreStrokes = m_pushes < 6 && m_pos.x < 35.0f;
            }
            for ( float j : m_spec.m_jumps )
                if ( j >= m_pos.x ) s.m_toLip = std::min( s.m_toLip, ( j - m_pos.x ) / std::max( speed, 1.0f ) );
        }
        break;
    }
    return s;
}

void Downhill::updateCamera( float dt )
{
    const float   speed = Vector3Length( m_vel );
    Vector3       dir = speed > 2.0f ? Vector3Normalize( Vector3{ m_vel.x, 0.0f, m_vel.z } )
                                     : Vector3{ std::cos( m_yaw ), 0.0f, std::sin( m_yaw ) };
    const float   slope = courseY( m_pos.x + 6.0f ) - courseY( m_pos.x );
    // The faster, the lower and closer behind the racer and the wider the view: the snow rushes past right under the
    // lens and the edges of the picture stream outward.
    const float   fast = clampf( ( speed - 15.0f ) / 25.0f, 0.0f, 1.0f );
    Vector3       wantPos = m_pos - dir * lerpf( 4.3f, 3.2f, fast ) + Vector3{ 0.0f, lerpf( 1.8f, 1.2f, fast ), 0.0f };
    Vector3       wantTarget = m_pos + dir * 8.0f + Vector3{ 0.0f, slope * 0.9f - lerpf( 0.2f, 0.45f, fast ), 0.0f };
    float         wantFov = 58.0f + 28.0f * clampf( ( speed - 12.0f ) / 30.0f, 0.0f, 1.0f );
    // Over a jump the camera rises a little and looks down the landing slope with the racer.
    if ( m_air && m_run == RunE::RACE )
    {
        const float lift = smooth01( m_airTime / 0.35f );
        wantPos.y += 1.6f * lift;
        wantTarget.y -= 1.2f * lift;
    }
    // In the gate a TV camera down the slope looks up at the racer and the start hut; once out of the gate the
    // picture cuts to the view behind.
    const bool startCam = m_run == RunE::START || ( m_run == RunE::RACE && m_pos.x < 4.0f );
    if ( startCam )
    {
        wantPos = { 6.0f, courseY( 0.0f ) + 0.4f, courseZ( 6.0f ) + 1.4f };
        wantTarget = { m_pos.x - 1.0f, m_pos.y + 1.1f, m_pos.z };
        wantFov = 44.0f;
    }
    if ( m_run == RunE::FINISHED && m_runTime > 1.0f )
    {
        // Beside the run-out, turning with the racer, near enough to see the stop and the joy (or the disappointment).
        wantPos = m_pos + Vector3{ 4.2f, 1.5f, 4.0f };
        wantTarget = m_pos + Vector3{ 0.0f, 1.0f, 0.0f };
        wantFov = 42.0f;
    }
    if ( m_run == RunE::CRASHED )
    {
        // A fall: from the piste's side, looking at the racer sliding (towards the net and along it).
        const float   centre = courseZ( m_pos.x );
        const Vector3 in = { 0.0f, 0.0f, m_pos.z > centre ? -1.0f : 1.0f };
        wantPos = m_pos + in * 5.5f - dir * 2.5f + Vector3{ 0.0f, 2.4f, 0.0f };
        wantTarget = m_pos + Vector3{ 0.0f, 0.4f, 0.0f };
        wantFov = 46.0f;
    }
    // The camera is the shared chase camera (SpeedFeel.h): it follows tightly, opens its view with the speed, leans into the
    // turns and shakes on a landing, a knock at the net and a fall.
    const float rate = m_run == RunE::RACE ? 12.0f : 3.0f;
    ChaseWantS  want;
    want.m_pos = wantPos;
    want.m_target = wantTarget;
    want.m_fov = wantFov;
    want.m_rate = rate;
    want.m_posRate = rate;
    want.m_bank = m_run == RunE::RACE && !m_air ? clampf( m_lean * 0.22f, -0.2f, 0.2f ) : 0.0f;
    want.m_out = { -dir.z, 0.0f, dir.x };
    if ( startCam || startCam != m_startCam ) m_chase.reset();
    m_chase.update( want, dt );
    m_camPos = m_chase.camera().position;
    m_camTarget = m_chase.camera().target;
    m_camPos.y = std::max( m_camPos.y, height( m_camPos.x, m_camPos.z ) + 0.9f );
    m_fov = m_chase.fov();
    m_startCam = startCam;
    if ( m_closeup )
    {
        // --closeup: close round the racer at its height, to look at the motion from every side (--angle: from one
        // side only: 0 behind, 90 the left, 180 the front); it keeps up at any speed.
        const Vector3 left = { dir.z, 0.0f, -dir.x };
        const float   a = m_closeAngle != 0.0f ? m_closeAngle * DegToRad : m_clock * 0.45f;
        m_camTarget = m_pose.centre( racerMatrix() );
        m_camPos = m_pos + ( left * std::sin( a ) - dir * std::cos( a ) ) * 3.0f;
        // At the body's height on the snow; in the air it stays down there and looks up (the flight's height shows).
        const float ground = height( m_pos.x, m_pos.z );
        m_camPos.y =
            std::max( height( m_camPos.x, m_camPos.z ) + 0.5f, std::min( m_camTarget.y, ground + 1.3f ) + 0.3f );
        m_fov = 46.0f;
        m_cam.position = m_camPos;
        m_cam.target = m_camTarget;
        m_cam.up = { 0, 1, 0 };
        m_cam.fovy = m_fov;
        m_cam.projection = CAMERA_PERSPECTIVE;
        return;
    }
    // The skis chatter on the hard snow at speed: a fine, quick shake (more where they slide, none in the air).
    const float   s = 0.028f * clampf( ( speed - 8.0f ) / 32.0f, 0.0f, 1.0f ) * ( m_air ? 0.15f : 1.0f + 1.5f * m_skid );
    const Vector3 shake = { 0.0f, s * ( std::sin( m_clock * 47.0f ) + 0.6f * std::sin( m_clock * 83.0f + 2.0f ) ),
                            s * std::sin( m_clock * 31.0f + 1.0f ) };
    m_cam.position = m_camPos + shake;
    m_cam.target = m_camTarget + shake * 0.5f;
    m_cam.up = m_chase.camera().up;
    m_cam.fovy = m_fov;
    m_cam.projection = CAMERA_PERSPECTIVE;
}

void Downhill::draw( SportContextS &c )
{
    Renderer &r = c.m_renderer;
    const Color fog = { static_cast<unsigned char>( m_light.m_fogColor.x * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.y * 255 ),
                        static_cast<unsigned char>( m_light.m_fogColor.z * 255 ), 255 };
    ClearBackground( fog );
    r.setSnowExposure( 0.8f );   // the snow's texture shows, it rushes past
    const Matrix  rm = m_replay ? m_replayFrame.m_m : racerMatrix();
    const Vector3 up = { rm.m4, rm.m5, rm.m6 }, fwd = { rm.m8, rm.m9, rm.m10 };
    const float   h = m_replay ? rm.m13 - height( rm.m12, rm.m14 ) : m_pos.y - height( m_pos.x, m_pos.z );
    // The scene, drawn twice: into the shadow map (the casters), then the picture with the tracks, the spray, the snow.
    auto scene = [&]( bool shadow )
    {
    r.draw( m_far, SurfaceE::SNOW );
    r.draw( m_sides, SurfaceE::SNOW );
    r.draw( m_piste, SurfaceE::PISTE );
    r.draw( m_trees, SurfaceE::TREE );
    if ( m_resort )
    {
        m_dressFinish.draw( r );
        m_dressStart.draw( r );
    }
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    m_fans.draw( r, c.m_figure );
    m_pose.draw( r, c.m_figure, rm, m_outfit, m_replay && m_replayFrame.m_b < 0.5f ? nullptr : &m_suitSnow );
    m_tv.draw( r );
    m_sideline.draw( r, c.m_figure );
    if ( shadow ) return;

    // The ghost of the best run, alongside (posed in frame()).
    GhostFrameS g;
    if ( m_ghostOn && !m_replay && m_run == RunE::RACE && m_best.at( m_time, g ) )
    {
        r.setGhost( true );
        m_ghostPose.draw( r, c.m_figure, g.m_m, m_outfit );
        r.setGhost( false );
    }

    // The ideal line for beginners: a pale band on the snow, lit and shaded like it.
    if ( m_difficulty == 0 && !m_replay && m_run == RunE::RACE )
        r.draw( m_line, SurfaceE::PLAIN, MatrixIdentity(), colorBlind() ? Color{ 200, 220, 255, 255 } : WHITE );

    // The tracks: two thin grooves per point pair, a little darker than the snow; skidded ones wider.
    rlBegin( RL_QUADS );
    for ( size_t i = 1; i < m_tracks.size(); ++i )
    {
        const TrackS &a = m_tracks[i - 1], &b = m_tracks[i];
        if ( Vector3Distance( a.m_left, b.m_left ) > 1.5f ) continue;
        if ( Vector3DistanceSqr( b.m_left, m_cam.position ) > 220.0f * 220.0f ) continue;
        const unsigned char alpha = static_cast<unsigned char>( 55 + 70 * b.m_skid );
        rlColor4ub( 105, 120, 150, alpha );
        for ( int k = 0; k < 2; ++k )
        {
            const Vector3 p0 = k == 0 ? a.m_left : a.m_right, p1 = k == 0 ? b.m_left : b.m_right;
            Vector3       side = Vector3CrossProduct( Vector3Normalize( p1 - p0 ), { 0, 1, 0 } );
            side = side * ( 0.022f + 0.07f * b.m_skid );
            rlVertex3f( p0.x - side.x, p0.y, p0.z - side.z );
            rlVertex3f( p0.x + side.x, p0.y, p0.z + side.z );
            rlVertex3f( p1.x + side.x, p1.y, p1.z + side.z );
            rlVertex3f( p1.x - side.x, p1.y, p1.z - side.z );
        }
    }
    rlEnd();
    // The spray of the edges and the landings: soft powder clouds.
    beginPuffs();
    for ( const SprayS &s : m_spray )
    {
        const unsigned char a = static_cast<unsigned char>( clampf( s.m_life * 2.0f, 0.0f, 1.0f ) * 140.0f );
        drawPuff( m_cam, s.m_pos, 0.22f + 0.5f * clampf( 1.0f - s.m_life, 0.0f, 1.0f ), { 246, 249, 255, a }, Vector3Normalize( m_light.m_sunDir ) );
    }
    endPuffs();
    if ( !shadow )
    {
        m_fx.setQuality( c.m_settings.m_graphics );
        m_fx.draw( m_cam, m_light );
    }
    if ( !m_replay ) m_breath.draw( m_cam, m_light );
    if ( !shadow ) m_snowfall.draw( m_cam );
    // At night the floodlights' beams through the haze and the falling snow.
    drawBeams( m_beams, m_replay ? m_replayCam : m_cam, m_light, c.m_settings.m_graphics );
    };
    // Each course its own mountains beyond the valley.
    static constexpr int Panoramas[] = { P_ALPINE, P_PREALPS, P_DOLOMITES, P_PREALPS, P_ALPINE, P_DOLOMITES };
    if ( m_resort )
        r.setPanorama( m_resort->m_panorama, m_panoramaY, m_resort->m_panoramaTurn );
    else
        r.setPanorama( Panoramas[m_index % 6], m_panoramaY, 1.1f * m_index );
    r.shadowPass( Vector3{ rm.m12, rm.m13, rm.m14 } + fwd * 12.0f, 45.0f, m_light, [&]() { scene( true ); } );
    m_tv.capture( r, m_replay ? m_replayCam : m_cam, { rm.m12, rm.m13, rm.m14 }, m_light, m_clock,
                  [&]() { scene( true ); } );
    r.setReplay( m_replay );
    r.begin( m_replay ? m_replayCam : m_cam, m_light, m_clock );
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z );
    r.setMarks( m_finish, 0.0f, 0.0f, 0.0f );
    r.setShadow( Vector3{ rm.m12, rm.m13, rm.m14 } + up * 0.6f, fwd, { 1.1f + 0.04f * h, 0.45f + 0.03f * h },
                 0.55f * clampf( 1.0f - h / 30.0f, 0.3f, 1.0f ) );
    scene( false );
    // The speed smears the edges of the picture.
    // The blur and the tracks of the piste streaming past come in from a sensible speed; the lower quality tiers have less of them.
    if ( !m_replay && !m_closeup && m_run == RunE::RACE )
    {
        const float tier = c.m_settings.m_graphics >= 2 ? 1.0f : c.m_settings.m_graphics == 1 ? 0.6f : 0.0f;
        const float v = Vector3Length( m_vel );
        r.setMotionBlur( speedBlur( v, m_giant ? 12.0f : 16.0f, m_giant ? 24.0f : 44.0f, 1.0f ) * tier );
        r.setSnowStreaks( snowStreaks( v, m_giant ? 6.0f : 10.0f, m_giant ? 22.0f : 36.0f ) * ( m_giant ? 0.7f : 1.0f ) * ( c.m_settings.m_graphics >= 1 ? 1.0f : 0.0f ) );
    }
    // The super slow motion round the finish line smears what moves.
    if ( m_replay && c.m_settings.m_graphics >= 1 ) r.setMotionBlur( m_director.blur( m_replayT ) );
    r.end();
    if ( m_replay )
    {
        drawReplayBadge( c.m_ui, actionName( c.m_gamepad, c.m_settings ) + L( ": zur\xC3\xBC" "ck", ": back" ) + "    " +
                                     cameraName( c.m_gamepad, c.m_settings ) + L( ": Kamera", ": camera" ) );
        return;
    }
    drawHud( c );
}

void Downhill::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const RecordS rec = c.m_settings.best( kind(), m_spec.key() );
    const float   best = rec.m_time;

    ui.panel( { 24 * s, 24 * s, 400 * s, 84 * s }, glass );
    ui.text( std::string( m_giant ? L( "Riesenslalom \xC2\xB7 ", "Giant slalom \xC2\xB7 " ) : L( "Abfahrt \xC2\xB7 ", "Downhill \xC2\xB7 " ) ) +
                 m_spec.m_name,
             40 * s, 32 * s, 28 * s, ink );
    std::string sub = best > 0.0f ? std::string( L( "Bestzeit ", "Best time " ) ) + raceTime( best ) : L( "noch keine Bestzeit", "no best time yet" );
    if ( m_giant ) sub = runName( m_runIndex ) + "  \xC2\xB7  " + sub;
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    const float total = m_time + m_penalty;
    ui.panel( { w - 244 * s, 24 * s, 220 * s, 70 * s }, glass );
    ui.text( raceTime( total ), w - 134 * s, 30 * s, 48 * s, ink, AlignE::CENTER );
    if ( m_run == RunE::RACE || m_run == RunE::FINISHED )
        ui.text( number( Vector3Length( m_vel ) * 3.6f, 0 ) + " km/h", w * 0.5f, hgt - 70 * s, 40 * s, ink, AlignE::CENTER );

    // (The split times are the broadcast's banner now: SplitBoard, Broadcast.h.)
    if ( m_jumpMsg >= 0.0f && m_jumpMsg < 2.5f && m_run == RunE::RACE )
        ui.text( std::string( L( "Sprung ", "Jump " ) ) + number( m_jumpLen, 0 ) + " m", w * 0.5f, hgt * 0.215f, 40 * s, ink,
                 AlignE::CENTER );
    if ( m_gateMsg >= 0.0f && m_gateMsg < 2.0f )
        ui.text( std::string( L( "Tor verpasst  +", "Missed gate  +" ) ) + number( m_gatePenalty, 2 ) + " s", w * 0.5f, hgt * 0.3f,
                 40 * s, bad, AlignE::CENTER );

    if ( m_ghostGapOk && m_run == RunE::RACE && m_time > 2.0f )
    {
        // The gap to the ghost of the best run.
        ui.panel( { w - 244 * s, 100 * s, 220 * s, 44 * s }, glass );
        ui.text( ( !m_ghostFrom.empty() ? ghostLabel( m_ghostFrom ) : std::string( m_ghostMine ? L( "Bestlauf ", "Best run " ) : L( "Computer ", "Computer " ) ) ) +
                     number( m_ghostGap, 2, true ),
                 w - 134 * s, 106 * s, 26 * s,
                 m_ghostGap < 0.005f ? good : bad, AlignE::CENTER );
    }

    if ( m_run == RunE::START )
    {
        const std::string who = m_players > 1 ? Race::humanName( m_human, m_players ) + ":  " : "";
        const std::string go = who + act + L( ": Start  \xC2\xB7  dann im Takt ", ": go  \xC2\xB7  then in a rhythm " ) + act + L( ": anschieben", ": skate" );
        std::string keys, rule;
        if ( m_giant )
        {
            keys = L( "Jedes Tor: ", "Every gate: " ) + act + L( " tippen, wenn sich der Ring schlie\xC3\x9F" "t \xE2\x80\x93 der Fahrer carvt die Linie selbst",
                                                                 " tap as the ring closes \xE2\x80\x93 the racer carves the line himself" );
            rule = L( "Zu fr\xC3\xBC" "h oder zu sp\xC3\xA4t: weit, das Tor in Gefahr  \xC2\xB7  kein Tipp: Rutscher  \xC2\xB7  ein verpasstes Tor kostet drei Sekunden",
                      "Early or late: wide, the gate at risk  \xC2\xB7  no tap: a skid  \xC2\xB7  a missed gate costs three seconds" );
        }
        else
        {
            keys = ( c.m_gamepad ? L( "Stick zum n\xC3\xA4" "chsten Tor: Spur w\xC3\xA4hlen   \xC2\xB7   ", "Stick towards the next gate: take its line   \xC2\xB7   " ) +
                                       triggerName( true ) + L( " oder ", " or " ) + act + L( " halten: Hocke   \xC2\xB7   ", " held: tuck   \xC2\xB7   " ) +
                                       triggerName( false ) + L( ": bremsen", ": brake" )
                                 : L( "Pfeil zum n\xC3\xA4" "chsten Tor: Spur w\xC3\xA4hlen   \xC2\xB7   ", "Arrow towards the next gate: take its line   \xC2\xB7   " ) + act +
                                       L( " halten: Hocke   \xC2\xB7   Pfeil runter: bremsen", " held: tuck   \xC2\xB7   arrow down: brake" ) );
            rule = m_help >= 1.0f ? L( "Die Hilfe h\xC3\xA4lt die Linie, geht in die Hocke und f\xC3\xA4ngt dich am Netz ab  \xC2\xB7  ein verpasstes Tor: zwei Sekunden",
                                       "The help holds the line, tucks for you and catches you at the net  \xC2\xB7  a missed gate: two seconds" )
                   : m_help > 0.0f ? L( "Die Linie wird gehalten, du w\xC3\xA4hlst die Seite  \xC2\xB7  ein verpasstes Tor: zwei Sekunden",
                                        "The line is held, you choose the side  \xC2\xB7  a missed gate: two seconds" )
                                   : L( "Pro: der Stick lenkt allein  \xC2\xB7  ein verpasstes Tor: zwei Sekunden", "Pro: the stick steers alone  \xC2\xB7  a missed gate: two seconds" );
        }
        // The box as wide as its longest line.
        const float half = std::min( std::max( { 340 * s, 0.5f * ui.width( go, 30 * s ) + 34 * s, 0.5f * ui.width( keys, 20 * s ) + 34 * s, 0.5f * ui.width( rule, 19 * s ) + 34 * s } ), w * 0.5f - 12 * s );
        ui.panel( { w * 0.5f - half, hgt - 250 * s, 2.0f * half, 190 * s }, glass );
        ui.text( go, w * 0.5f, hgt - 236 * s, 30 * s, ink, AlignE::CENTER );
        ui.text( keys, w * 0.5f, hgt - 186 * s, 20 * s, dim, AlignE::CENTER );
        ui.text( rule, w * 0.5f, hgt - 152 * s, 19 * s, dim, AlignE::CENTER );
        const std::vector<int> order = m_race.standings();
        const float            lead = m_race.leaderAfter( 0 );
        if ( lead > 0.0f && !order.empty() )
            ui.text( std::string( L( "Zu schlagen: ", "To beat: " ) ) + raceClock( lead ) + "  (" + m_race.field()[order[0]].m_name +
                         ")",
                     w * 0.5f, hgt - 110 * s, 24 * s, accent, AlignE::CENTER );
    }
    // The player's cues on the course: the giant slalom's ring at the gate's beat (as in the slalom), the downhill's side of
    // the next gate and the tuck.
    if ( m_run == RunE::RACE && !c.m_launch.m_demo && !m_replay )
    {
        const float k = s;
        if ( m_giant )
        {
            const CueWindowS win = cueWindow( m_difficulty );
            const Vector2    mid = { w * 0.5f, hgt - 150 * s };
            DrawRectangleRounded( { mid.x - 130 * k, mid.y - 44 * k, 260 * k, 88 * k }, 0.3f, 8, { 10, 18, 34, 150 } );
            drawCueGlyph( ui, mid, k, act, m_gsUntil < win.m_lead, 84.0f );
            if ( m_gsAim < static_cast<int>( m_gates.size() ) )
            {
                CueS cue;
                cue.m_centre = mid;
                cue.m_scale = k;
                cue.m_until = m_gsUntil;
                cue.m_lead = win.m_lead;
                cue.m_perfect = win.m_perfect;
                cue.m_late = win.m_good;
                drawCue( cue );
                // The next gate's side: an arrow beside the cue.
                const float side = m_gates[m_gsAim].m_z > m_pos.z ? 1.0f : -1.0f, q = 9.0f * k;
                DrawTriangle( { mid.x + side * 110 * k, mid.y }, { mid.x + side * 98 * k, mid.y + q }, { mid.x + side * 98 * k, mid.y - q }, ink );
            }
            if ( m_verdict != CueVerdictE::NONE && m_verdictAge < 1.1f ) drawCueVerdict( ui, m_verdict, m_verdictAge, mid.x, mid.y - 84 * k, k );
        }
        else if ( m_help > 0.0f )
        {
            const int next = nextGate();
            if ( next >= 0 && m_gates[next].m_x - m_pos.x < 90.0f )
            {
                // Which side the next gate lies on, and the stick's: an arrow towards it, lit while the stick points there.
                const float side = m_gates[next].m_z > m_pos.z ? 1.0f : -1.0f, q = 11.0f * k;
                const Vector2 mid = { w * 0.5f, hgt - 118 * s };
                const bool held = m_stickShown * side > 0.4f;
                const Color col = held ? good : Color{ 235, 240, 248, 190 };
                DrawTriangle( { mid.x + side * 36 * k, mid.y }, { mid.x + side * 20 * k, mid.y + q }, { mid.x + side * 20 * k, mid.y - q }, col );
                ui.text( std::string( side < 0.0f ? L( "Tor links", "Gate left" ) : L( "Tor rechts", "Gate right" ) ) + "  \xC2\xB7  " + number( m_gates[next].m_x - m_pos.x, 0 ) + " m",
                         mid.x, mid.y - 12 * k, 20 * k, col, AlignE::CENTER );
            }
        }
    }
    // The result once the racer has stopped (the stop and the joy, or the fall and the slide, are seen first).
    // (After a fall the result waits until the racer is up again.)
    const float resultAt = m_run == RunE::FINISHED       ? 3.2f
                           : m_pose.tumble().on() ? std::min( m_pose.tumble().doneAt() - 0.3f, 14.0f )
                                                  : 2.6f;
    if ( ( m_run == RunE::FINISHED || m_run == RunE::CRASHED ) && m_runTime > resultAt )
    {
        const float pw = 420 * s, tw = 580 * s, gap = 24 * s, ph = 470 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f;
        const TvReveal reveal( "downhill:run", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        const float cx = px + pw * 0.5f;
        if ( m_players > 1 ) ui.text( Race::humanName( m_human, m_players ), cx, py + 16 * s, 26 * s, dim, AlignE::CENTER );
        if ( m_run == RunE::CRASHED )
        {
            ui.text( L( "Ausgeschieden", "Out" ), cx, py + 60 * s, 52 * s, bad, AlignE::CENTER );
            ui.text( L( "Sturz \xE2\x80\x93 der Fangzaun hat dich gehalten.", "A fall \xE2\x80\x93 the safety net caught you." ), cx,
                     py + 134 * s, 22 * s, dim, AlignE::CENTER );
        }
        else
        {
            const int me = m_race.racerOf( m_human );
            const bool both = m_giant && me >= 0 && m_race.field()[me].m_runs[1] > 0.0f;
            if ( m_giant )
                ui.text( runName( m_runIndex ) + "  " + raceClock( m_time + m_penalty ), cx, py + 50 * s,
                         36 * s, ink, AlignE::CENTER );
            else
                ui.text( raceClock( m_time + m_penalty ), cx, py + 54 * s, 64 * s, m_newBest ? accent : ink, AlignE::CENTER );
            if ( both )
                ui.text( std::string( L( "Gesamt ", "Total " ) ) + raceClock( m_race.field()[me].m_runs[0] + m_race.field()[me].m_runs[1] ), cx,
                         py + 92 * s, 36 * s, m_newBest ? accent : ink, AlignE::CENTER );
            if ( m_newBest ) ui.text( L( "NEUE BESTZEIT!", "NEW BEST TIME!" ), cx, py + 136 * s, 24 * s, accent, AlignE::CENTER );
            const int place = m_race.place( m_human );
            if ( place > 0 )
            {
                static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
                static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
                std::string line = std::string( L( "Platz ", "Place " ) ) + std::to_string( place );
                if ( place <= 3 && m_race.finished() ) line += "  \xC2\xB7  " + std::string( L( medalDe[place - 1], medalEn[place - 1] ) );
                ui.text( line, cx, py + 172 * s, 36 * s, place <= 3 ? accent : ink, AlignE::CENTER );
            }
            int passed = 0;
            for ( const GateS &g : m_gates ) passed += g.m_result > 0;
            ui.text( std::string( L( "Tore ", "Gates " ) ) + std::to_string( passed ) + " / " + std::to_string( m_gates.size() ),
                     cx, py + 236 * s, 22 * s, dim, AlignE::CENTER );
            ui.text( std::string( L( "Spitze ", "Top speed " ) ) + number( m_maxSpeed * 3.6f, 1 ) + " km/h", cx, py + 266 * s,
                     22 * s, dim, AlignE::CENTER );
        }
        m_race.draw( ui, { px + pw + gap, py, tw, ph }, m_race.finished() ? L( "Ergebnis", "Result" ) : L( "Zwischenstand", "Standings" ) );
        const std::string back = backName( c.m_gamepad, c.m_settings );
        std::string       next = m_race.finished()
                                     ? ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neues Rennen", ": new race" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" ) )
                                     : m_players > 1 && m_race.humanUp() != m_human
                                           ? act + ": " + Race::humanName( m_race.humanUp(), m_players ) + L( " ist dran", "'s turn" )
                                           : act + ": " + runName( m_race.run() );
        if ( !m_tape.empty() ) next += "    " + cameraName( c.m_gamepad, c.m_settings ) + L( ": Zeitlupe", ": replay" );
        drawBoardFoot( ui, next, w * 0.5f, py + ph + 14 * s, 26 * s );
    }
}

}   // namespace coldgold
