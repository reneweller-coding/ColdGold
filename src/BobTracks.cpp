/**
 * @file BobTracks.cpp
 * @brief The tracks of the three sled sports (bobsleigh, skeleton, luge), each in a resort of the pool (Resort.h), the
 *        place chooser's resort column, and "Erste Schritte" for the three.
 *
 * The first six tracks are the old ones: their names, layouts and versions stay as they are (the records are keyed by
 * them); they got a resort for their panorama, village and light. The tracks after them were added later and are only
 * ever appended to.
 * @author Rene Weller
 */
#include "Bob.h"

#include "AlpineVenue.h"
#include "Lang.h"
#include "Tutorial.h"

#include <algorithm>

namespace coldgold
{

const std::vector<BobTrackS> &bobTracks()
{
    // Version 2 (Cold Gold 0.2): about as long as real tracks (1.2 to 1.6 km, 14 to 17 curves, 50 to 60 s); laid out
    // so the channel never comes within 15 m of itself. Version 3: no short tracks, every one at least 1.6 km.
    // The fields after the English line: the resort, the walls' scale, whether the air is thin (new tracks only: the
    // old ones' times are the old records' basis).
    static const std::vector<BobTrackS> tracks = {
        { "Wolfsschlucht", "1,6 km \xC2\xB7 16 Kurven \xC2\xB7 im Wald",
          { { 70, 0, 0 }, { 0, 28, 95 }, { 45, 0, 0 }, { 0, 24, -140 }, { 30, 0, 0 }, { 0, 34, 85 }, { 60, 0, 0 },
            { 0, 21, -175 }, { 35, 0, 0 }, { 0, 27, 120 }, { 25, 0, 0 }, { 0, 30, -100 }, { 40, 0, 0 }, { 0, 38, 70 },
            { 35, 0, 0 }, { 0, 26, -150 }, { 50, 0, 0 }, { 0, 29, 110 }, { 30, 0, 0 }, { 0, 26, -95 }, { 40, 0, 0 },
            { 0, 26, 130 }, { 40, 0, 0 }, { 0, 31, -120 }, { 40, 0, 0 }, { 0, 30, 100 }, { 40, 0, 0 }, { 0, 30, -160 },
            { 40, 0, 0 }, { 0, 33, 90 }, { 40, 0, 0 }, { 0, 30, -80 }, { 80, 0, 0 }, { 140, 0, 0 } },
          0.122f, 0, 1, 2, "1.6 km \xC2\xB7 16 curves \xC2\xB7 in the forest", "kaltenmoos" },
        { "Kristallbahn", "1,6 km \xC2\xB7 schnell, mit dem gro\xC3\x9F" "en Kreisel \xC2\xB7 im Abendlicht",
          { { 80, 0, 0 }, { 0, 30, 90 }, { 50, 0, 0 }, { 0, 26, -120 }, { 40, 0, 0 }, { 0, 22, 215 }, { 45, 0, 0 },
            { 0, 32, -95 }, { 55, 0, 0 }, { 0, 28, 110 }, { 35, 0, 0 }, { 0, 25, -140 }, { 45, 0, 0 }, { 0, 40, 60 },
            { 40, 0, 0 }, { 0, 26, -160 }, { 40, 0, 0 }, { 0, 30, 100 }, { 40, 0, 0 }, { 0, 27, -85 }, { 40, 0, 0 },
            { 0, 26, 135 }, { 40, 0, 0 }, { 0, 30, -115 }, { 40, 0, 0 }, { 0, 35, 80 }, { 40, 0, 0 }, { 0, 30, -150 },
            { 40, 0, 0 }, { 0, 30, 95 }, { 100, 0, 0 }, { 140, 0, 0 } },
          0.125f, 1, 2, 2, "1.6 km \xC2\xB7 fast, with the big spiral \xC2\xB7 evening light", "gletschertal" },
        { "Nordkehre", "1,6 km \xC2\xB7 18 enge, technische Kurven \xC2\xB7 unter Flutlicht",
          { { 60, 0, 0 }, { 0, 18, 120 }, { 30, 0, 0 }, { 0, 17, -130 }, { 30, 0, 0 }, { 0, 20, 110 }, { 40, 0, 0 },
            { 0, 16, -150 }, { 25, 0, 0 }, { 0, 20, 140 }, { 35, 0, 0 }, { 0, 22, -100 }, { 35, 0, 0 }, { 0, 20, 160 },
            { 35, 0, 0 }, { 0, 21, -120 }, { 30, 0, 0 }, { 0, 20, 135 }, { 25, 0, 0 }, { 0, 26, -145 }, { 35, 0, 0 },
            { 0, 26, 125 }, { 30, 0, 0 }, { 0, 26, -130 }, { 40, 0, 0 }, { 0, 26, 150 }, { 40, 0, 0 }, { 0, 30, -110 },
            { 40, 0, 0 }, { 0, 30, 120 }, { 40, 0, 0 }, { 0, 30, -90 }, { 40, 0, 0 }, { 0, 33, 90 }, { 40, 0, 0 }, { 0, 33, -90 },
            { 90, 0, 0 }, { 140, 0, 0 } },
          0.118f, 2, 3, 3, "1.6 km \xC2\xB7 18 tight, technical curves \xC2\xB7 floodlights", "skogsvik" },
        { "Teufelskehren", "1,7 km \xC2\xB7 sechs Haarnadelkurven \xC2\xB7 im Schneetreiben",
          { { 70, 0, 0 }, { 0, 24, 190 }, { 50, 0, 0 }, { 0, 22, -200 }, { 60, 0, 0 }, { 0, 26, 120 }, { 40, 0, 0 },
            { 0, 20, -190 }, { 55, 0, 0 }, { 0, 24, 200 }, { 50, 0, 0 }, { 0, 30, -110 }, { 40, 0, 0 }, { 0, 26, 90 },
            { 45, 0, 0 }, { 0, 26, -180 }, { 55, 0, 0 }, { 0, 26, 185 }, { 45, 0, 0 }, { 0, 30, -100 }, { 40, 0, 0 },
            { 0, 30, 95 }, { 40, 0, 0 }, { 0, 30, -150 }, { 40, 0, 0 }, { 0, 30, 120 }, { 40, 0, 0 }, { 0, 30, -90 },
            { 90, 0, 0 }, { 140, 0, 0 } },
          0.125f, 3, 4, 2, "1.7 km \xC2\xB7 six hairpins \xC2\xB7 driving snow", "torre_pallida" },
        { "Sonnenbahn", "1,6 km \xC2\xB7 weite, schnelle Kurven \xC2\xB7 Mittagssonne",
          { { 90, 0, 0 }, { 0, 45, 80 }, { 45, 0, 0 }, { 0, 38, -110 }, { 35, 0, 0 }, { 0, 50, 95 }, { 40, 0, 0 },
            { 0, 36, -130 }, { 30, 0, 0 }, { 0, 42, 120 }, { 35, 0, 0 }, { 0, 40, -90 }, { 40, 0, 0 }, { 0, 48, 70 },
            { 30, 0, 0 }, { 0, 35, -100 }, { 40, 0, 0 }, { 0, 44, 85 }, { 40, 0, 0 }, { 0, 39, -105 }, { 40, 0, 0 },
            { 0, 46, 75 }, { 40, 0, 0 }, { 0, 37, -115 }, { 40, 0, 0 }, { 0, 43, 90 }, { 40, 0, 0 }, { 0, 41, -80 },
            { 90, 0, 0 }, { 140, 0, 0 } },
          0.122f, 0, 5, 2, "1.6 km \xC2\xB7 wide, fast curves \xC2\xB7 midday sun", "eisenbach" },
        { "Mitternachtsbahn", "1,6 km \xC2\xB7 ein Labyrinth aus 19 Wechselkurven \xC2\xB7 Flutlicht",
          { { 55, 0, 0 }, { 0, 17, -100 }, { 22, 0, 0 }, { 0, 16, 110 }, { 22, 0, 0 }, { 0, 18, -120 }, { 38, 0, 0 },
            { 0, 15, 140 }, { 22, 0, 0 }, { 0, 17, -150 }, { 42, 0, 0 }, { 0, 20, 100 }, { 28, 0, 0 }, { 0, 20, -110 },
            { 22, 0, 0 }, { 0, 20, 130 }, { 32, 0, 0 }, { 0, 22, -90 }, { 28, 0, 0 }, { 0, 20, 120 }, { 22, 0, 0 },
            { 0, 26, -135 }, { 28, 0, 0 }, { 0, 26, 115 }, { 32, 0, 0 }, { 0, 26, -140 }, { 40, 0, 0 }, { 0, 26, 125 },
            { 40, 0, 0 }, { 0, 26, -95 }, { 40, 0, 0 }, { 0, 30, 110 }, { 40, 0, 0 }, { 0, 30, -120 }, { 40, 0, 0 },
            { 0, 30, 130 }, { 40, 0, 0 }, { 0, 33, -150 }, { 90, 0, 0 }, { 140, 0, 0 } },
          0.118f, 2, 6, 3, "1.6 km \xC2\xB7 a maze of 19 switching curves \xC2\xB7 floodlights", "silberjoch" },

        // Round 5: eight more, each in a resort of the pool of its own (appended: never renamed or reordered).
        // A big Kreisel (a loop of 231 degrees) in the Rockies, the counter-curve straight after it.
        { "Adlerkreisel", "1,6 km \xC2\xB7 der gro\xC3\x9F" "e Kreisel \xC2\xB7 Rocky Mountains \xC2\xB7 Sonne",
          { { 80, 0, 0 }, { 0, 33, -72 }, { 42, 0, 0 }, { 0, 24, 231 }, { 1, 0, 0 }, { 0, 28, -114 },
            { 40, 0, 0 }, { 48, 0, 0 }, { 0, 28, -86 }, { 43, 0, 0 }, { 0, 29, 84 }, { 44, 0, 0 },
            { 0, 28, -78 }, { 50, 0, 0 }, { 0, 34, -108 }, { 35, 0, 0 }, { 0, 31, 93 }, { 50, 0, 0 },
            { 0, 36, -90 }, { 38, 0, 0 }, { 0, 30, 96 }, { 39, 0, 0 }, { 0, 33, -89 }, { 52, 0, 0 },
            { 0, 36, -105 }, { 46, 0, 0 }, { 0, 29, 96 }, { 43, 0, 0 }, { 0, 32, 103 }, { 45, 0, 0 },
            { 0, 31, -102 }, { 90, 0, 0 }, { 140, 0, 0 } },
          0.125f, 0, 7, 1, "1.6 km \xC2\xB7 the big spiral \xC2\xB7 Rocky Mountains \xC2\xB7 sun", "eagle_ridge", 1.0f, true },
        // A natural-ice track: wide, gentle curves, low walls, slower; in the fog of the Dolomites.
        { "Nebelrinne", "1,3 km \xC2\xB7 Natureisbahn mit niedrigen W\xC3\xA4nden \xC2\xB7 Nebel",
          { { 90, 0, 0 }, { 0, 46, 80 }, { 50, 0, 0 }, { 0, 42, -95 }, { 45, 0, 0 }, { 0, 50, 100 },
            { 55, 0, 0 }, { 0, 40, -90 }, { 40, 0, 0 }, { 0, 48, 85 }, { 50, 0, 0 }, { 0, 44, -105 },
            { 50, 0, 0 }, { 0, 52, 75 }, { 45, 0, 0 }, { 0, 42, -100 }, { 50, 0, 0 }, { 0, 48, 90 },
            { 50, 0, 0 }, { 0, 45, -80 }, { 100, 0, 0 }, { 140, 0, 0 } },
          0.108f, 5, 8, 1, "1.3 km \xC2\xB7 natural ice with low walls \xC2\xB7 fog", "campo_nebbia", 0.84f, true },
        // The short technical one: tight curves one after the other in the Jura's firs, the weather turning.
        { "Tannenzwinge", "1,2 km \xC2\xB7 kurz und technisch, 17 enge Kurven \xC2\xB7 wechselhaft",
          { { 60, 0, 0 }, { 0, 19, 110 }, { 25, 0, 0 }, { 0, 18, -125 }, { 28, 0, 0 }, { 0, 20, 100 },
            { 30, 0, 0 }, { 0, 17, -140 }, { 25, 0, 0 }, { 0, 19, 130 }, { 30, 0, 0 }, { 0, 21, -95 },
            { 28, 0, 0 }, { 0, 18, 120 }, { 28, 0, 0 }, { 0, 20, -135 }, { 30, 0, 0 }, { 0, 19, 105 },
            { 28, 0, 0 }, { 0, 22, -110 }, { 30, 0, 0 }, { 0, 20, 95 }, { 30, 0, 0 }, { 0, 21, -85 },
            { 30, 0, 0 }, { 0, 20, 125 }, { 28, 0, 0 }, { 0, 19, -110 }, { 30, 0, 0 }, { 0, 21, 100 },
            { 28, 0, 0 }, { 0, 20, -95 }, { 30, 0, 0 }, { 0, 22, 110 }, { 70, 0, 0 }, { 140, 0, 0 } },
          0.120f, 4, 9, 1, "1.2 km \xC2\xB7 short and technical, 17 tight curves \xC2\xB7 changeable", "les_sapins", 1.0f, true },
        // Long, fast sweepers under floodlights in the Lapland night.
        { "Polarbogen", "1,8 km \xC2\xB7 lange, schnelle B\xC3\xB6gen \xC2\xB7 Flutlicht in Lappland",
          { { 100, 0, 0 }, { 0, 58, 75 }, { 60, 0, 0 }, { 0, 52, -105 }, { 50, 0, 0 }, { 0, 62, 95 },
            { 55, 0, 0 }, { 0, 50, -120 }, { 60, 0, 0 }, { 0, 56, 85 }, { 50, 0, 0 }, { 0, 60, -100 },
            { 55, 0, 0 }, { 0, 54, 110 }, { 50, 0, 0 }, { 0, 58, -90 }, { 55, 0, 0 }, { 0, 64, 80 },
            { 50, 0, 0 }, { 0, 52, -115 }, { 55, 0, 0 }, { 0, 60, 85 }, { 110, 0, 0 }, { 140, 0, 0 } },
          0.128f, 2, 10, 1, "1.8 km \xC2\xB7 long, fast sweepers \xC2\xB7 floodlights in Lapland", "vaarakero", 1.0f, true },
        // A maze of switchbacks in the snow of the Japanese Alps, two long hairpins in the middle.
        { "Zedernschlucht", "1,5 km \xC2\xB7 Wechselkurven und zwei Haarnadeln \xC2\xB7 Schneefall",
          { { 70, 0, 0 }, { 0, 26, 90 }, { 20, 0, 0 }, { 0, 24, -90 }, { 30, 0, 0 }, { 0, 26, 150 },
            { 25, 0, 0 }, { 0, 24, -150 }, { 35, 0, 0 }, { 0, 30, 110 }, { 25, 0, 0 }, { 0, 28, -100 },
            { 40, 0, 0 }, { 0, 24, 175 }, { 40, 0, 0 }, { 0, 26, -170 }, { 35, 0, 0 }, { 0, 30, 120 },
            { 25, 0, 0 }, { 0, 28, -110 }, { 35, 0, 0 }, { 0, 30, 95 }, { 30, 0, 0 }, { 0, 28, -100 },
            { 35, 0, 0 }, { 0, 30, 90 }, { 60, 0, 0 }, { 0, 28, -100 }, { 40, 0, 0 }, { 0, 30, 110 },
            { 80, 0, 0 }, { 140, 0, 0 } },
          0.122f, 3, 11, 1, "1.5 km \xC2\xB7 switchbacks and two hairpins \xC2\xB7 snowfall", "yukigamine", 1.0f, true },
        // The city's night track between towers and a television tower, sodium lamps.
        { "Lichtermeer", "1,3 km \xC2\xB7 zwischen Hochh\xC3\xA4usern \xC2\xB7 Flutlicht",
          { { 70, 0, 0 }, { 0, 30, 90 }, { 40, 0, 0 }, { 0, 26, -110 }, { 35, 0, 0 }, { 0, 32, 100 },
            { 30, 0, 0 }, { 0, 24, -150 }, { 30, 0, 0 }, { 0, 30, 120 }, { 40, 0, 0 }, { 0, 28, -95 },
            { 35, 0, 0 }, { 0, 32, 130 }, { 30, 0, 0 }, { 0, 26, -120 }, { 40, 0, 0 }, { 0, 30, 100 },
            { 30, 0, 0 }, { 0, 28, -90 }, { 35, 0, 0 }, { 0, 30, 110 }, { 30, 0, 0 }, { 0, 26, -105 },
            { 35, 0, 0 }, { 0, 32, 95 }, { 30, 0, 0 }, { 0, 28, -85 }, { 75, 0, 0 }, { 140, 0, 0 } },
          0.120f, 2, 12, 1, "1.3 km \xC2\xB7 between the towers \xC2\xB7 floodlights", "metropol_nord", 1.0f, true },
        // The thin air of a high plateau: very fast, wide curves, the sun just up.
        { "Mesaschuss", "1,8 km \xC2\xB7 d\xC3\xBCnne Luft, weite Kurven, sehr schnell \xC2\xB7 Sonnenaufgang",
          { { 110, 0, 0 }, { 0, 60, 70 }, { 70, 0, 0 }, { 0, 55, -85 }, { 60, 0, 0 }, { 0, 65, 80 },
            { 70, 0, 0 }, { 0, 52, -95 }, { 60, 0, 0 }, { 0, 62, 75 }, { 70, 0, 0 }, { 0, 58, -90 },
            { 60, 0, 0 }, { 0, 66, 85 }, { 70, 0, 0 }, { 0, 55, -80 }, { 60, 0, 0 }, { 0, 60, 90 },
            { 70, 0, 0 }, { 0, 58, -85 }, { 60, 0, 0 }, { 0, 64, 70 }, { 80, 0, 0 }, { 140, 0, 0 } },
          0.126f, 7, 13, 1, "1.8 km \xC2\xB7 thin air, wide curves, very fast \xC2\xB7 sunrise", "mesa_alta", 1.0f, true },
        // The fjord's track at sunset: steady curves left and right down to the water.
        { "Fjordglut", "1,7 km \xC2\xB7 gleichm\xC3\xA4\xC3\x9F" "ige Kurven bis zum Wasser \xC2\xB7 Abendglut",
          { { 80, 0, 0 }, { 0, 36, 95 }, { 50, 0, 0 }, { 0, 32, -105 }, { 55, 0, 0 }, { 0, 40, 120 },
            { 40, 0, 0 }, { 0, 30, -135 }, { 45, 0, 0 }, { 0, 38, 100 }, { 50, 0, 0 }, { 0, 34, -110 },
            { 45, 0, 0 }, { 0, 36, 90 }, { 50, 0, 0 }, { 0, 32, -115 }, { 50, 0, 0 }, { 0, 38, 95 },
            { 50, 0, 0 }, { 0, 34, -95 }, { 50, 0, 0 }, { 0, 36, 105 }, { 50, 0, 0 }, { 0, 32, -90 },
            { 50, 0, 0 }, { 0, 38, 100 }, { 50, 0, 0 }, { 0, 34, -90 }, { 90, 0, 0 }, { 140, 0, 0 } },
          0.124f, 1, 14, 1, "1.7 km \xC2\xB7 steady curves down to the water \xC2\xB7 sunset glow", "ytterhavn", 1.0f, true },
    };
    return tracks;
}

const char *BobTrackS::note() const
{
    return m_noteEn ? L( m_note, m_noteEn ) : m_note;
}

std::string bobPlaceName( int discipline, int place )
{
    const int   tracks = static_cast<int>( bobTracks().size() );
    const int   i = std::max( place, 0 );
    std::string name = bobTracks()[static_cast<size_t>( i % tracks )].m_name;
    if ( i >= tracks && discipline == D_BOB ) name += "  \xC2\xB7  Monobob";
    if ( i >= tracks && discipline == D_LUGE ) name += L( "  \xC2\xB7  Doppelsitzer", "  \xC2\xB7  Doubles" );
    return name;
}

std::string bobPlaceResort( int track )
{
    const BobTrackS &t = bobTracks()[static_cast<size_t>( std::max( track, 0 ) ) % bobTracks().size()];   // (a format's place too)
    const ResortS   *r = alpineResort( t.m_resort );
    return r ? resortColumn( *r ) : std::string();
}

namespace
{

/** @brief Adds one step to a tutorial. */
void tutStep( TutorialS &t, const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow,
              float time )
{
    TutorialStepS s;
    s.m_de = de;
    s.m_en = en;
    s.m_show = show;
    s.m_done = done;
    s.m_input = in;
    s.m_slow = slow;
    s.m_time = time;
    t.m_steps.push_back( s );
}

/**
 * @brief The stick's version of a sled tutorial (the default control): the start's three steps of the taps' version, then
 *        the ride with the stick instead of the curves' taps.
 * @param[in] taps  the taps' version
 * @param[in] bob   the bob (it tips over the lip) rather than a skeleton or a luge (they scrape the wall)
 * @return the stick's version
 */
TutorialS stickVersion( const TutorialS &taps, bool bob )
{
    TutorialS tut = taps;
    tut.m_steps.resize( 3 );
    tutStep( tut,
             "Kurve voraus! Lenke mit dem Stick (oder den Pfeilen): sanft gegen das Schaukeln, nicht dagegen k\xC3\xA4mpfen.",
             "A curve ahead! Steer with the stick (or the arrows): gently against the rocking, don't fight it.", "curve", "steer",
             TutInputE::NONE, 0.4f, 0.0f );
    tutStep( tut,
             bob ? "Hoch in der Kurve ist richtig \xE2\x80\x93 nur kurz vor der Kante sanft zur\xC3\xBC" "cklenken, sonst kippt der Bob."
                 : "Hoch in der Kurve ist richtig \xE2\x80\x93 nur kurz vor der Kante sanft zur\xC3\xBC" "cklenken, sonst schl\xC3\xA4gt er an die Bande.",
             bob ? "High in a curve is right \xE2\x80\x93 only just before the lip steer gently back, or the bob tips over."
                 : "High in a curve is right \xE2\x80\x93 only just before the lip steer gently back, or he scrapes the wall.",
             "", "", TutInputE::NONE, 1.0f, 5.0f );
    tutStep( tut, "Je ruhiger die Linie, desto schneller. Fahr ins Ziel, zwei L\xC3\xA4ufe z\xC3\xA4hlen.",
             "The calmer the line, the faster. Ride on to the finish, two runs count.", "", "", TutInputE::NONE, 1.0f, 6.0f );
    return tut;
}

}   // namespace

const TutorialS *bobTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Bob";
        tut.m_nameEn = "First steps: bobsleigh";
        tutStep( tut, "Willkommen am Start! {action}: der Bob rollt an.", "Welcome to the start! {action}: the bob rolls off.", "start",
                 "go", TutInputE::ACTION, 1.0f, 0.0f );
        tutStep( tut,
                 "Anschieben: Um die Taste schlie\xC3\x9Ft sich ein Ring. Tippe {action}, genau wenn er zu ist \xE2\x80\x93 einmal pro Schritt, nicht schneller.",
                 "Pushing: a ring closes round the button. Tap {action} exactly as it closes \xE2\x80\x93 once a stride, no faster.", "push",
                 "pushed", TutInputE::NONE, 0.5f, 0.0f );
        tutStep( tut,
                 "'Perfekt!' hei\xC3\x9Ft volle Kraft. Das Einsteigen \xC3\xBC" "bernimmt die Crew selbst.",
                 "'Perfect!' is full power. The crew jumps in by itself.", "", "", TutInputE::NONE, 1.0f, 4.0f );
        tutStep( tut,
                 "Kurve voraus! Der Pilot lenkt \xE2\x80\x93 du gibst den Moment: {action} tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "A curve ahead! The pilot steers \xE2\x80\x93 you give the moment: tap {action} as the ring closes.", "curve", "tap",
                 TutInputE::NONE, 0.3f, 0.0f );
        tutStep( tut,
                 "Auf der Linie bleibt der Bob ruhig. Ohne Tipp schaukelt er und verliert Zeit.",
                 "On the line the bob stays calm. With no tap it rocks and loses time.", "", "", TutInputE::NONE, 1.0f, 5.0f );
        tutStep( tut, "Noch eine Kurve \xE2\x80\x93 etwas schneller. Tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "Another curve \xE2\x80\x93 a little faster. Tap as the ring closes.", "curve", "tap", TutInputE::NONE, 0.55f, 0.0f );
        tutStep( tut,
                 "Der Stick lenkt zus\xC3\xA4tzlich, wenn du willst \xE2\x80\x93 n\xC3\xB6tig ist er nicht. Fahr ins Ziel, zwei L\xC3\xA4ufe z\xC3\xA4hlen.",
                 "The stick steers on top if you like \xE2\x80\x93 it is not needed. Ride on to the finish, two runs count.", "", "",
                 TutInputE::NONE, 1.0f, 7.0f );
        return tut;
    }();
    static const TutorialS stick = stickVersion( t, true );
    return sledSteerStick() ? &stick : &t;
}

const TutorialS *skeletonTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Skeleton";
        tut.m_nameEn = "First steps: skeleton";
        tutStep( tut, "Willkommen am Start! {action}: der Fahrer l\xC3\xA4uft los.", "Welcome to the start! {action}: the slider sets off.",
                 "start", "go", TutInputE::ACTION, 1.0f, 0.0f );
        tutStep( tut,
                 "Anlauf: Um die Taste schlie\xC3\x9Ft sich ein Ring. Tippe {action}, genau wenn er zu ist \xE2\x80\x93 einmal pro Schritt, nicht schneller.",
                 "Sprint: a ring closes round the button. Tap {action} exactly as it closes \xE2\x80\x93 once a stride, no faster.", "push",
                 "pushed", TutInputE::NONE, 0.5f, 0.0f );
        tutStep( tut, "'Perfekt!' hei\xC3\x9Ft volle Kraft. Den Sprung aufs Brett macht der Fahrer selbst.",
                 "'Perfect!' is full power. The slider dives onto the sled by himself.", "", "", TutInputE::NONE, 1.0f, 4.0f );
        tutStep( tut,
                 "Kurve voraus! Der Fahrer lenkt mit Schultern und Knien \xE2\x80\x93 du gibst den Moment: {action} tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "A curve ahead! The slider steers with shoulders and knees \xE2\x80\x93 you give the moment: tap {action} as the ring closes.",
                 "curve", "tap", TutInputE::NONE, 0.3f, 0.0f );
        tutStep( tut,
                 "Auf der Linie gleitet er ruhig. Ohne Tipp schl\xC3\xA4gt er an die Bande \xE2\x80\x93 das kostet Zeit.",
                 "On the line he glides calmly. With no tap he scrapes the walls \xE2\x80\x93 that costs time.", "", "", TutInputE::NONE, 1.0f, 5.0f );
        tutStep( tut, "Noch eine Kurve \xE2\x80\x93 etwas schneller. Tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "Another curve \xE2\x80\x93 a little faster. Tap as the ring closes.", "curve", "tap", TutInputE::NONE, 0.55f, 0.0f );
        tutStep( tut,
                 "Der Stick lenkt zus\xC3\xA4tzlich, wenn du willst \xE2\x80\x93 n\xC3\xB6tig ist er nicht. Fahr ins Ziel, zwei L\xC3\xA4ufe z\xC3\xA4hlen.",
                 "The stick steers on top if you like \xE2\x80\x93 it is not needed. Ride on to the finish, two runs count.", "", "",
                 TutInputE::NONE, 1.0f, 7.0f );
        return tut;
    }();
    static const TutorialS stick = stickVersion( t, false );
    return sledSteerStick() ? &stick : &t;
}

const TutorialS *lugeTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Rodeln";
        tut.m_nameEn = "First steps: luge";
        tutStep( tut, "Willkommen am Start! {action}: abziehen an den Griffen.", "Welcome to the start! {action}: pull off at the handles.",
                 "start", "go", TutInputE::ACTION, 1.0f, 0.0f );
        tutStep( tut,
                 "Paddeln: Um die Taste schlie\xC3\x9Ft sich ein Ring. Tippe {action}, genau wenn er zu ist \xE2\x80\x93 ein Zug pro Takt, nicht schneller.",
                 "Paddling: a ring closes round the button. Tap {action} exactly as it closes \xE2\x80\x93 one stroke a beat, no faster.", "push",
                 "pushed", TutInputE::NONE, 0.5f, 0.0f );
        tutStep( tut, "'Perfekt!' hei\xC3\x9Ft volle Kraft. Danach legt sich der Fahrer von selbst zur\xC3\xBC" "ck.",
                 "'Perfect!' is full power. Then the luger lies back by himself.", "", "", TutInputE::NONE, 1.0f, 4.0f );
        tutStep( tut,
                 "Kurve voraus! Er lenkt mit Schulter und Waden \xE2\x80\x93 du gibst den Moment: {action} tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "A curve ahead! He steers with shoulder and calves \xE2\x80\x93 you give the moment: tap {action} as the ring closes.", "curve",
                 "tap", TutInputE::NONE, 0.3f, 0.0f );
        tutStep( tut,
                 "Auf der Linie gleitet er ruhig. Ohne Tipp schl\xC3\xA4gt er an die Bande \xE2\x80\x93 das kostet Zeit.",
                 "On the line he glides calmly. With no tap he scrapes the walls \xE2\x80\x93 that costs time.", "", "", TutInputE::NONE, 1.0f, 5.0f );
        tutStep( tut, "Noch eine Kurve \xE2\x80\x93 etwas schneller. Tippen, wenn der Ring sich schlie\xC3\x9Ft.",
                 "Another curve \xE2\x80\x93 a little faster. Tap as the ring closes.", "curve", "tap", TutInputE::NONE, 0.55f, 0.0f );
        tutStep( tut,
                 "Der Stick lenkt zus\xC3\xA4tzlich, wenn du willst \xE2\x80\x93 n\xC3\xB6tig ist er nicht. Fahr ins Ziel, zwei L\xC3\xA4ufe z\xC3\xA4hlen.",
                 "The stick steers on top if you like \xE2\x80\x93 it is not needed. Ride on to the finish, two runs count.", "", "",
                 TutInputE::NONE, 1.0f, 7.0f );
        return tut;
    }();
    static const TutorialS stick = stickVersion( t, false );
    return sledSteerStick() ? &stick : &t;
}

}   // namespace coldgold
