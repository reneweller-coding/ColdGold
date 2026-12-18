/**
 * @file SnowboardCross.cpp
 * @brief Snowboard cross: its venues (the ski cross courses under their own names, light and weather), the rider's body
 *        from the heat's numbers, its menu entry, its "Erste Schritte" and its checks. The sport itself is ski cross's
 *        (SkiCross.cpp with the board on: SxHeat::setBoard(), the riders drawn with SnowboardBody).
 * @author Rene Weller
 */
#include "SnowboardCross.h"

#include "AlpineVenue.h"
#include "Lang.h"
#include "SkiCross.h"
#include "SkiCrossRacer.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace coldgold
{

namespace
{

/** @brief What a snowboard cross venue changes of the ski cross course it lies on. */
struct VenueS
{
    const char *m_name;     ///< its name (the records' key)
    const char *m_course;   ///< the ski cross course it rides
    int         m_light;    ///< its light (WeatherE)
    const char *m_noteDe;   ///< a line about it
    const char *m_noteEn;   ///< ... in English
};

/**
 * @brief The venues, one on each ski cross course (only ever appended: the records are keyed by the name). The same
 *        rollers, berms and jumps in another light: the classic in the evening, the long glacier course above a sea of
 *        fog, the forest track and the city's ramp under floodlights.
 */
const VenueS Venues[] = {
    { "Kantenkamm", "Schneegrat", W_SUNSET,
      "1,2 km \xC2\xB7 der Klassiker im Abendlicht \xC2\xB7 drei gro\xC3\x9F" "e Spr\xC3\xBC" "nge",
      "1.2 km \xC2\xB7 the classic in the evening light \xC2\xB7 three big jumps" },
    { "Wolkenbrett", "Gipfelsprung", W_DAY,
      "1,3 km \xC2\xB7 lang und schnell \xC2\xB7 vier riesige Spr\xC3\xBC" "nge in der Sonne",
      "1.3 km \xC2\xB7 long and fast \xC2\xB7 four huge jumps in the sun" },
    { "Morgenwelle", "Nachtfalter", W_SUNRISE,
      "1,1 km \xC2\xB7 enge Kurven, viele Wellen \xC2\xB7 Morgenrot",
      "1.1 km \xC2\xB7 tight turns, many rollers \xC2\xB7 sunrise" },
    { "Pumpbahn", "Wellenrodeo", W_DAY,
      "1,0 km \xC2\xB7 Wellen ohne Ende \xC2\xB7 zum Pumpen gebaut",
      "1.0 km \xC2\xB7 rollers without end \xC2\xB7 built for pumping" },
    { "Kurvenrausch", "Bermenbahn", W_SNOW,
      "1,0 km \xC2\xB7 hohe Steilkurven \xC2\xB7 im Schneefall",
      "1.0 km \xC2\xB7 high banked turns \xC2\xB7 in falling snow" },
    { "Canyonritt", "Kanyonflug", W_SUNSET,
      "1,1 km \xC2\xB7 f\xC3\xBC" "nf gro\xC3\x9F" "e Spr\xC3\xBC" "nge \xC2\xB7 Abendsonne",
      "1.1 km \xC2\xB7 five big jumps \xC2\xB7 evening sun" },
    { "Stufenwerk", "Stufenleiter", W_CHANGING,
      "1,2 km \xC2\xB7 sechs Stufen bergab \xC2\xB7 Wolken und Sonne",
      "1.2 km \xC2\xB7 six step-downs \xC2\xB7 clouds and sun" },
    { "Laternenwald", "Waldpfad", W_NIGHT,
      "1,0 km \xC2\xB7 schmal zwischen B\xC3\xA4umen \xC2\xB7 Flutlicht",
      "1.0 km \xC2\xB7 narrow between the trees \xC2\xB7 floodlights" },
    { "Neonkanal", "Flutlichtrampe", W_NIGHT,
      "1,1 km \xC2\xB7 Flutlicht \xC2\xB7 zwischen den H\xC3\xA4usern der Stadt",
      "1.1 km \xC2\xB7 floodlights \xC2\xB7 between the city's houses" },
    { "Firnfeld", "Gletscherbreite", W_FOG,
      "1,2 km \xC2\xB7 breit und lang \xC2\xB7 \xC3\xBC" "ber dem Nebelmeer",
      "1.2 km \xC2\xB7 wide and long \xC2\xB7 above a sea of fog" },
    { "Fjordwind", "Fjordkante", W_SNOW,
      "1,1 km \xC2\xB7 \xC3\xBC" "ber dem Meer \xC2\xB7 Schneetreiben",
      "1.1 km \xC2\xB7 above the sea \xC2\xB7 driving snow" },
    { "Sonnengrat", "Nebelgrat", W_DAY,
      "1,1 km \xC2\xB7 steil und technisch \xC2\xB7 klare Sicht",
      "1.1 km \xC2\xB7 steep and technical \xC2\xB7 a clear view" } };

/** @return how many places snowboard cross has: the venues, then the same in the team format */
int sbxPlaces()
{
    return 2 * static_cast<int>( snowboardCrossCourses().size() );
}

/**
 * @param[in] place  a place
 * @return its venue
 */
const SxCourseSpecS &sbxSpec( int place )
{
    const std::vector<SxCourseSpecS> &all = snowboardCrossCourses();
    return all[static_cast<size_t>( std::clamp( place, 0, sbxPlaces() - 1 ) ) % all.size()];
}

/**
 * @param[in] place  a place
 * @return its name
 */
std::string sbxPlaceName( int place )
{
    const int count = static_cast<int>( snowboardCrossCourses().size() );
    return std::string( sbxSpec( place ).m_name ) + ( place >= count ? L( "  \xC2\xB7  Team", "  \xC2\xB7  Team" ) : "" );
}

/**
 * @param[in] place  a place
 * @return its resort and nation for the place chooser's column
 */
std::string sbxResort( int place )
{
    const ResortS *r = alpineResort( sbxSpec( place ).m_resort );
    return r ? resortColumn( *r ) : std::string();
}

/**
 * @param[in] place  a place
 * @return its venue's own light (WeatherE), the team format's too
 */
int sbxLight( int place )
{
    return static_cast<int>( sbxSpec( place ).m_light );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> sbxMake( SportContextS &c, int place )
{
    return makeCrossSport( c, place, true );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  a venue
 * @return the menu's line on it
 */
std::string sbxLine( const SettingsS &s, int place )
{
    const bool           team = place >= static_cast<int>( snowboardCrossCourses().size() );
    const SxCourseSpecS &spec = sbxSpec( place );
    std::string line = team ? std::string( L( "Team: drei Fahrer je Nation, Punkte aus den L\xC3\xA4ufen  \xC2\xB7  ",
                                              "Team: three riders a nation, points from the heats  \xC2\xB7  " ) ) +
                                  spec.note()
                            : std::string( spec.note() );
    const RecordS rec = s.best( "sbx", team ? spec.key() + " Team" : spec.key() );
    if ( rec.m_time > 0.0f ) line += std::string( L( "  \xC2\xB7  Bestzeit ", "  \xC2\xB7  best time " ) ) + raceClock( rec.m_time );
    if ( rec.m_points > 0.0f )
        line += std::string( L( "  \xC2\xB7  bester Platz ", "  \xC2\xB7  best place " ) ) + std::to_string( static_cast<int>( rec.m_points ) );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string sbxHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return act + L( " im Ring: Start, Wellen, Vorsprung, \xC3\x9C" "berholen, Brett ins Ziel  \xC2\xB7  ",
                    " in the ring: start, rollers, pre-jump, pass, board throw  \xC2\xB7  " ) +
           ( gamepad ? std::string( L( "Stick/Trigger: Linie, Hocke, Bremse (nur wenn du willst)", "stick/triggers: line, crouch, brake (only if you like)" ) )
                     : std::string( L( "Pfeile: Linie, Hocke, Bremse (nur wenn du willst)", "arrows: line, crouch, brake (only if you like)" ) ) );
}

/** @return snowboard cross' "Erste Schritte": the start's beat, the paddles, the rollers, the pre-jump, the pass, the line */
const TutorialS *sbxTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Snowboardcross";
        tut.m_nameEn = "First steps: snowboard cross";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Willkommen am Start! Vier Fahrer, die H\xC3\xA4nde an den Griffen des Gatters. {action}: los geht's.",
              "Welcome to the start! Four riders, their hands on the gate's bars. {action}: off we go.", "intro", "", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Der Starter z\xC3\xA4hlt drei T\xC3\xB6ne, beim vierten f\xC3\xA4llt das Gatter. Tippe {action}, wenn sich der Ring schlie\xC3\x9Ft: der Zug an den Griffen.",
              "The starter counts three beeps, the gate drops on the fourth. Tap {action} as the ring closes: the pull on the bars.", "gate_cue", "go",
              TutInputE::NONE, 0.5f, 0.0f );
        step( "Danach dreimal Paddeln mit den H\xC3\xA4nden im Schnee und zweimal Pumpen \xC3\xBC" "ber die ersten Wellen: jeder Punkt unten ist ein Tipp im Takt. "
              "Auf Einsteiger l\xC3\xA4uft das von selbst.",
              "Then three paddles with the hands in the snow and two pumps over the first waves: every dot below is a tap on the beat. On Beginner it runs "
              "by itself.",
              "go", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Wellen! Vor jeder Wellenfolge schlie\xC3\x9Ft sich ein Ring. Ein Tipp darin, und der Fahrer dr\xC3\xBC" "ckt das Brett in jedes Wellental.",
              "Rollers! A ring closes before every stretch of them. One tap in it and the rider presses the board into every trough.", "rollers_cue",
              "pump_tap", TutInputE::NONE, 0.4f, 0.0f );
        step( "Vor jeder Kante schlie\xC3\x9Ft sich wieder ein Ring: Tipp = vorspringen, dann fliegst du flach und schnell.",
              "Another ring before every lip: tap to pre-jump, and you fly low and fast.", "lip_cue", "jump_tap", TutInputE::NONE, 0.4f, 0.0f );
        step( "Hinter einem Fahrer ziehst du im Windschatten. Kommt der Ring: Tipp = ausscheren und vorbei. Daneben getippt kostet Tempo.",
              "Behind a rider you ride his slipstream. When the ring comes, tap to pull out and pass. A wrong tap costs speed.", "pass_cue", "pass_tap",
              TutInputE::NONE, 0.5f, 0.0f );
        step( "Linie, Hocke und Bremsen macht der Fahrer von selbst. Wer will: {stick} w\xC3\xA4hlt die Spur, die Trigger geben Hocke und Bremse.",
              "The rider keeps the line, crouches and brakes by himself. If you like: {stick} picks the lane, the triggers crouch and brake.", "", "",
              TutInputE::NONE, 1.0f, 6.0f );
        step( "Kurz vor dem Ziel noch ein Ring: Tipp = das Brett \xC3\xBC" "ber die Linie werfen.", "One more ring before the line: tap to throw the board across it.",
              "lunge_cue", "lunge_tap", TutInputE::NONE, 0.4f, 0.0f );
        step( "Die ersten zwei jedes Laufs kommen weiter: Achtelfinale, Viertelfinale, Halbfinale, Finale. Viel Erfolg!",
              "The first two of every heat go through: 1/8 final, quarter, semi, final. Good luck!", "finish", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

/**
 * @param[in] a  from
 * @param[in] b  to
 * @param[in] t  0 .. 1
 * @return between them
 */
Vector3 mix3( Vector3 a, Vector3 b, float t )
{
    return Vector3Lerp( a, b, clampf( t, 0.0f, 1.0f ) );
}

}   // namespace

const std::vector<SxCourseSpecS> &snowboardCrossCourses()
{
    static const std::vector<SxCourseSpecS> all = []
    {
        std::vector<SxCourseSpecS> out;
        for ( const VenueS &v : Venues )
            for ( const SxCourseSpecS &spec : skiCrossCourses() )
                if ( std::string( spec.m_name ) == v.m_course )
                {
                    // The same pieces; its own name, light, the land round it (the seed: hills, forest, the dressing).
                    SxCourseSpecS s = spec;
                    s.m_name = v.m_name;
                    s.m_noteDe = v.m_noteDe;
                    s.m_noteEn = v.m_noteEn;
                    s.m_light = v.m_light;
                    s.m_seed = spec.m_seed + 200u;
                    s.m_version = 1;
                    out.push_back( s );
                }
        return out;
    }();
    return all;
}

BoardPoseS boardCrossPose( const SxPoseInS &in, bool goofy )
{
    // The rider's frame: x left, y up, z the way his chest faces; the nose of the board (the way he rides) is +x for a
    // regular rider, -x for a goofy one. His front hand is the one on the nose's side.
    const float side = goofy ? -1.0f : 1.0f;
    const int   front = goofy ? 1 : 0, back = 1 - front;
    const float tuck = clampf( in.m_tuck, 0.0f, 1.0f ), comp = clampf( in.m_comp, 0.0f, 1.0f ), air = clampf( in.m_air, 0.0f, 1.0f );

    // The race stance: low on the board, the shoulders opened down the course, the eyes over the front shoulder; the
    // crouch (the "tuck" of a skier) goes lower and pulls the arms in; a roller or a landing folds the legs.
    BoardLookS l;
    l.m_goofy = goofy;
    l.m_twist = 0.55f + 0.25f * tuck;
    l.m_headTurn = 1.15f;
    l.m_flex = clampf( lerpf( 0.16f, 0.42f, in.m_stance ) + 0.28f * tuck + 0.42f * comp, 0.0f, 1.0f );
    l.m_arms = 0.25f + 0.45f * tuck;
    l.m_lean = 0.06f + 0.20f * tuck;
    if ( air > 0.0f )
    {
        l.m_arms = lerpf( l.m_arms, 0.0f, air );
        l.m_flex = std::max( l.m_flex, 0.42f * air );
    }
    BoardPoseS p = poseOf( l );
    const float hip = p.m_pelvis.y;

    // The hands of the race stance: the front one low ahead over the nose, the back one by the back knee (the balance of a
    // rider in a pack); out wide in the air (poseOf's).
    const float race = ( 1.0f - air ) * clampf( in.m_stance, 0.0f, 1.0f );
    p.m_hand[front] = mix3( p.m_hand[front], { side * 0.48f, hip + 0.18f - 0.10f * tuck, 0.30f }, race );
    p.m_hand[back] = mix3( p.m_hand[back], { -side * 0.16f, hip + 0.10f - 0.08f * tuck, 0.34f }, race );

    // In the gate: crouched behind the bars, both hands on them ahead towards the nose, rocking with the cadence; the
    // shoulders turned square to the course.
    if ( in.m_gate > 0.0f )
    {
        const float g = clampf( in.m_gate, 0.0f, 1.0f ), rock = clampf( in.m_rock, -1.0f, 1.0f );
        BoardLookS  gl = l;
        gl.m_flex = 0.50f + 0.16f * rock;
        gl.m_twist = 1.05f;
        gl.m_headTurn = 1.25f;
        gl.m_lean = 0.18f + 0.12f * rock;
        BoardPoseS gp = poseOf( gl );
        gp.m_pelvis.x += side * ( 0.04f + 0.10f * rock );
        for ( int h = 0; h < 2; ++h )
        {
            gp.m_hand[h] = { side * 0.64f, 0.92f, h == front ? 0.26f : -0.20f };
            gp.m_elbow[h] = { 0.0f, -0.8f, h == front ? 0.5f : -0.5f };
        }
        gp.m_fist = 0.9f;
        p = mixBoardPose( p, gp, g );
    }

    // The pull out of the gate: the hands drag the body over the bars and let go behind the hips.
    if ( in.m_pull >= 0.0f && in.m_pull < 0.8f )
    {
        const float u = clampf( in.m_pull / 0.8f, 0.0f, 1.0f ), w = std::sin( u * Pi );
        p.m_pelvis.x += side * 0.16f * w;
        p.m_lean += 0.35f * w;
        p.m_twist = lerpf( p.m_twist, side * 1.0f, w );
        for ( int h = 0; h < 2; ++h )
        {
            const Vector3 bar = { side * ( 0.64f - 0.30f * u ), 0.92f - 0.25f * u, h == front ? 0.26f : -0.20f };
            const Vector3 behind = { -side * 0.30f, hip + 0.05f, h == front ? 0.30f : -0.12f };
            p.m_hand[h] = mix3( p.m_hand[h], mix3( bar, behind, smooth01( u ) ), w + ( u < 0.5f ? 1.0f - w : 0.0f ) );
        }
    }

    // A paddle: both hands reach ahead to the snow beside the nose, push back along it past the feet and swing up again;
    // the rider folds deep over the board and turns his shoulders down the course.
    if ( in.m_pole >= 0.0f && in.m_pole < 1.0f )
    {
        const float u = clampf( in.m_pole, 0.0f, 1.0f );
        const float down = smooth01( u / 0.25f ) * ( 1.0f - smooth01( ( u - 0.70f ) / 0.30f ) );
        const float along = u < 0.25f ? lerpf( 0.10f, 0.62f, smooth01( u / 0.25f ) ) : lerpf( 0.62f, -0.20f, smooth01( ( u - 0.25f ) / 0.45f ) );
        p.m_pelvis.y -= 0.16f * down;
        p.m_pelvis.x -= side * 0.06f * down;
        p.m_lean += 0.95f * down;
        p.m_nod -= 0.35f * down;   // (the head up: the eyes stay on the course)
        p.m_twist = lerpf( p.m_twist, side * 1.0f, down );
        for ( int h = 0; h < 2; ++h )
        {
            const Vector3 snow = { side * along, 0.10f, h == front ? 0.34f : -0.26f };
            p.m_hand[h] = mix3( p.m_hand[h], snow, down );
            p.m_elbow[h] = mix3( p.m_elbow[h], { 0.0f, 0.5f, h == front ? 0.6f : -0.6f }, down );
        }
    }

    // A pump over the start's waves: the knees fold as the board rides over the crest and push it down its back.
    if ( in.m_skate >= 0.0f && in.m_skate < 1.0f )
    {
        const float u = clampf( in.m_skate, 0.0f, 1.0f ), w = std::sin( u * Pi );
        p.m_pelvis.y -= 0.16f * w;
        p.m_pelvis.z -= 0.05f * w;
        p.m_lean += 0.15f * w;
        p.m_hand[front] = p.m_hand[front] + Vector3{ side * 0.10f * w, -0.10f * w, 0.05f * w };
    }

    // A stumble after a hard landing or a bump: the arms flail.
    if ( in.m_wobble > 0.0f )
    {
        const float w = clampf( in.m_wobble, 0.0f, 1.0f );
        for ( int h = 0; h < 2; ++h )
        {
            const float ph = in.m_time * ( h == 0 ? 13.0f : 11.0f );
            p.m_hand[h] = p.m_hand[h] + Vector3{ 0.08f * std::cos( ph ) * w, 0.30f * std::sin( ph ) * w, 0.12f * std::sin( ph * 0.7f ) * w };
        }
    }

    // Through the line first: upright, both arms up.
    if ( in.m_cheer > 0.0f )
    {
        const float c = clampf( in.m_cheer, 0.0f, 1.0f );
        p.m_pelvis.y = lerpf( p.m_pelvis.y, 0.84f, c );
        p.m_lean = lerpf( p.m_lean, 0.0f, c );
        p.m_hand[0] = mix3( p.m_hand[0], { 0.30f, 1.95f, 0.10f }, c );
        p.m_hand[1] = mix3( p.m_hand[1], { -0.30f, 1.95f, 0.10f }, c );
        p.m_elbow[0] = mix3( p.m_elbow[0], { 0.8f, 0.0f, -0.3f }, c );
        p.m_elbow[1] = mix3( p.m_elbow[1], { -0.8f, 0.0f, -0.3f }, c );
        p.m_fist = std::max( p.m_fist, c );
    }

    // Down: sprawled beside the board.
    if ( in.m_fall > 0.0f )
    {
        BoardLookS fl = l;
        fl.m_fall = true;
        p = mixBoardPose( p, poseOf( fl ), clampf( in.m_fall, 0.0f, 1.0f ) );
    }
    return p;
}

void snowboardCrossCheck( VerdictS &v )
{
    std::printf( "\n=== Snowboard cross ===\n" );
    const std::vector<SxCourseSpecS> &specs = snowboardCrossCourses();
    std::set<std::string>             names, skiNames;
    for ( const SxCourseSpecS &s : skiCrossCourses() ) skiNames.insert( s.m_name );
    for ( const SxCourseSpecS &s : specs )
    {
        v.fail( !names.insert( s.m_name ).second, std::string( "sbx: two venues share the name " ) + s.m_name, 0.0f );
        v.fail( skiNames.count( s.m_name ) > 0, std::string( "sbx: a venue has a ski cross course's name " ) + s.m_name, 0.0f );
        v.fail( !alpineResort( s.m_resort ), std::string( "sbx: a venue without its resort " ) + s.m_name, 0.0f );
    }
    std::printf( "%zu venues\n", specs.size() );
    v.fail( specs.size() < 12 || specs.size() != sizeof( Venues ) / sizeof( Venues[0] ), "sbx: not every venue found its course (or fewer than 12)",
            static_cast<float>( specs.size() ) );
    // Two venues under different light (the first and the last under floodlights).
    int night = 0;
    for ( const SxCourseSpecS &s : specs ) night += s.m_light == W_NIGHT;
    v.fail( night < 2, "sbx: fewer than two venues under floodlights", static_cast<float>( night ) );
    crossCourseChecks( specs, true, v );
}

const SportInfoS &snowboardCrossInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SNOWBOARDCROSS;
        i.m_nameDe = "Snowboardcross";
        i.m_nameEn = "Snowboard cross";
        i.m_placeDe = "Strecke";
        i.m_placeEn = "Course";
        i.m_placeCount = sbxPlaces;
        i.m_placeName = sbxPlaceName;
        i.m_placeResort = sbxResort;
        i.m_make = sbxMake;
        i.m_info = sbxLine;
        i.m_help = sbxHelp;
        i.m_suite = "sbx";
        i.m_check = snowboardCrossCheck;
        i.m_tutorial = sbxTutorial;
        i.m_placeLight = sbxLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
