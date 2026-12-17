/**
 * @file SkiCrossCourse.cpp
 * @brief The ski cross courses: their pieces, the line, the profile and the ground.
 * @author Rene Weller
 */
#include "SkiCrossCourse.h"

#include "Lang.h"

#include <algorithm>

namespace coldgold
{

namespace
{

/**
 * @brief A straight.
 * @param[in] length  m
 * @param[in] slope   degrees
 * @return the piece
 */
SxPieceS straight( float length, float slope )
{
    SxPieceS p;
    p.m_kind = SxPieceE::STRAIGHT;
    p.m_length = length;
    p.m_slope = slope;
    return p;
}

/**
 * @brief A banked turn.
 * @param[in] angle   degrees, positive to the left
 * @param[in] radius  m
 * @param[in] bank    the berm's bank in the middle (degrees)
 * @param[in] slope   degrees
 * @return the piece
 */
SxPieceS turn( float angle, float radius, float bank, float slope )
{
    SxPieceS p;
    p.m_kind = SxPieceE::TURN;
    p.m_turn = angle;
    p.m_radius = radius;
    p.m_bank = bank;
    p.m_slope = slope;
    return p;
}

/**
 * @brief Rollers.
 * @param[in] count   how many
 * @param[in] height  their height (m)
 * @param[in] slope   degrees
 * @return the piece
 */
SxPieceS rollers( int count, float height, float slope )
{
    SxPieceS p;
    p.m_kind = SxPieceE::ROLLERS;
    p.m_count = count;
    p.m_size = height;
    p.m_slope = slope;
    return p;
}

/**
 * @brief A step-down.
 * @param[in] drop   how much lower the landing is (m)
 * @param[in] slope  the course's slope after it (degrees)
 * @return the piece
 */
SxPieceS step( float drop, float slope )
{
    SxPieceS p;
    p.m_kind = SxPieceE::STEP;
    p.m_size = drop;
    p.m_slope = slope;
    return p;
}

/**
 * @brief A big jump.
 * @param[in] size   1 big, 1.2 huge
 * @param[in] slope  the course's slope after it (degrees)
 * @return the piece
 */
SxPieceS jump( float size, float slope )
{
    SxPieceS p;
    p.m_kind = SxPieceE::JUMP;
    p.m_size = size;
    p.m_slope = slope;
    return p;
}

/**
 * @brief A piece of a kind with its slope (the start, the finish).
 * @param[in] kind    the kind
 * @param[in] length  m (the finish straight)
 * @param[in] slope   degrees
 * @return the piece
 */
SxPieceS piece( SxPieceE kind, float length, float slope )
{
    SxPieceS p;
    p.m_kind = kind;
    p.m_length = length;
    p.m_slope = slope;
    return p;
}

constexpr float TrackHalf = 5.6f;   ///< the track's half width on the straights (m)
constexpr float TurnHalf = 6.6f;    ///< ... in the berms
constexpr float GateHalf = 6.2f;    ///< ... at the gate: four lanes side by side

}   // namespace

const std::vector<SxCourseSpecS> &skiCrossCourses()
{
    // Built like the World Cup's courses: about 1.1 to 1.3 km and 200 to 250 m down, a heat of 70 to 80 seconds; a
    // steep ramp out of the gate, then the features in turn: rollers to pump, berms to the left and right that throw
    // the line across the slope, step-downs and big jumps with long landings, a last jump into the finish straight.
    static const std::vector<SxCourseSpecS> courses = {
        { "Schneegrat",
          "1,2 km \xC2\xB7 der Weltcup-Klassiker \xC2\xB7 drei gro\xC3\x9F"
          "e Spr\xC3\xBC"
          "nge",
          "1.2 km \xC2\xB7 the World Cup classic \xC2\xB7 three big jumps",
          0,
          3u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            straight( 30.0f, 11.0f ),
            rollers( 3, 1.0f, 9.5f ),
            turn( 65.0f, 30.0f, 24.0f, 7.0f ),
            step( 2.0f, 9.5f ),
            straight( 35.0f, 9.5f ),
            turn( -110.0f, 25.0f, 30.0f, 5.0f ),
            rollers( 4, 0.9f, 9.0f ),
            jump( 1.0f, 9.5f ),
            straight( 30.0f, 9.5f ),
            turn( 105.0f, 25.0f, 30.0f, 5.0f ),
            straight( 25.0f, 9.5f ),
            step( 2.2f, 9.5f ),
            rollers( 3, 1.0f, 9.5f ),
            turn( -100.0f, 26.0f, 28.0f, 5.0f ),
            jump( 1.0f, 9.5f ),
            straight( 35.0f, 9.5f ),
            turn( 95.0f, 24.0f, 30.0f, 5.0f ),
            rollers( 5, 0.8f, 9.0f ),
            straight( 25.0f, 9.5f ),
            turn( -70.0f, 30.0f, 24.0f, 7.0f ),
            straight( 30.0f, 9.5f ),
            step( 2.0f, 9.5f ),
            rollers( 3, 0.9f, 9.0f ),
            turn( 60.0f, 32.0f, 22.0f, 7.0f ),
            jump( 1.0f, 9.0f ),
            piece( SxPieceE::FINISH, 70.0f, 5.0f ) },
          1,
          "silberjoch" },
        { "Gipfelsprung",
          "1,3 km \xC2\xB7 lang und schnell \xC2\xB7 vier riesige Spr\xC3\xBC"
          "nge",
          "1.3 km \xC2\xB7 long and fast \xC2\xB7 four huge jumps",
          4,
          7u,
          { piece( SxPieceE::START, 0.0f, 10.0f ),
            straight( 35.0f, 7.0f ),
            jump( 1.15f, 7.0f ),
            turn( -75.0f, 32.0f, 26.0f, 6.5f ),
            rollers( 4, 1.0f, 8.0f ),
            straight( 30.0f, 6.5f ),
            turn( 110.0f, 28.0f, 30.0f, 4.5f ),
            jump( 1.2f, 6.5f ),
            straight( 30.0f, 6.5f ),
            turn( -105.0f, 27.0f, 30.0f, 4.5f ),
            step( 2.5f, 6.0f ),
            rollers( 3, 1.1f, 6.0f ),
            straight( 30.0f, 6.0f ),
            turn( 100.0f, 28.0f, 30.0f, 4.5f ),
            jump( 1.2f, 6.5f ),
            straight( 35.0f, 6.5f ),
            turn( -90.0f, 30.0f, 28.0f, 5.5f ),
            rollers( 4, 0.9f, 7.0f ),
            straight( 35.0f, 6.0f ),
            turn( 70.0f, 34.0f, 24.0f, 6.5f ),
            step( 2.2f, 6.5f ),
            straight( 30.0f, 6.5f ),
            turn( -55.0f, 36.0f, 20.0f, 6.5f ),
            jump( 1.15f, 8.0f ),
            piece( SxPieceE::FINISH, 80.0f, 4.0f ) },
          1,
          "torre_pallida" },
        { "Nachtfalter",
          "1,1 km \xC2\xB7 Flutlicht \xC2\xB7 enge Kurven, viele Wellen",
          "1.1 km \xC2\xB7 floodlights \xC2\xB7 tight turns, many rollers",
          2,
          11u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            rollers( 3, 0.9f, 10.0f ),
            turn( -80.0f, 24.0f, 30.0f, 7.0f ),
            rollers( 4, 0.9f, 10.0f ),
            step( 1.8f, 10.0f ),
            turn( 115.0f, 22.0f, 32.0f, 6.0f ),
            straight( 25.0f, 11.0f ),
            jump( 0.95f, 10.0f ),
            turn( -110.0f, 22.0f, 32.0f, 6.0f ),
            rollers( 5, 0.8f, 9.0f ),
            turn( 105.0f, 23.0f, 32.0f, 6.0f ),
            step( 2.0f, 10.0f ),
            straight( 25.0f, 11.0f ),
            turn( -100.0f, 23.0f, 30.0f, 6.0f ),
            jump( 1.0f, 10.0f ),
            turn( 90.0f, 26.0f, 28.0f, 7.0f ),
            rollers( 4, 0.9f, 10.0f ),
            straight( 30.0f, 10.0f ),
            turn( -85.0f, 24.0f, 30.0f, 6.0f ),
            rollers( 3, 0.9f, 10.0f ),
            straight( 20.0f, 10.0f ),
            step( 1.8f, 10.0f ),
            turn( 70.0f, 28.0f, 26.0f, 7.0f ),
            jump( 0.95f, 9.0f ),
            piece( SxPieceE::FINISH, 60.0f, 6.0f ) },
          1,
          "almrausch" },
        // The courses after the first three (only ever appended: the records are keyed by name). Each lies in its own
        // resort of the pool, has its own light and its own character; the last numbers are the version, the resort, the
        // track's width against the usual (the narrow forest track, the broad glacier).
        { "Wellenrodeo",
          "1,0 km \xC2\xB7 Wellen ohne Ende \xC2\xB7 im Schneetreiben",
          "1.0 km \xC2\xB7 rollers without end \xC2\xB7 in driving snow",
          3,
          17u,
          { piece( SxPieceE::START, 0.0f, 11.0f ),
            straight( 25.0f, 10.0f ),
            rollers( 5, 1.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 70.0f, 30.0f, 26.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            rollers( 4, 1.1f, 9.5f ),
            straight( 20.0f, 9.5f ),
            turn( -110.0f, 26.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 6, 0.9f, 9.5f ),
            straight( 32.0f, 9.5f ),
            step( 2.0f, 9.5f ),
            straight( 32.0f, 9.5f ),
            turn( 95.0f, 26.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 4, 1.0f, 9.5f ),
            straight( 25.0f, 9.5f ),
            turn( -80.0f, 28.0f, 28.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 5, 0.9f, 9.0f ),
            straight( 32.0f, 9.0f ),
            jump( 1.0f, 9.0f ),
            piece( SxPieceE::FINISH, 70.0f, 5.0f ) },
          1,
          "kaltenmoos" },
        { "Bermenbahn",
          "1,0 km \xC2\xB7 hohe Steilkurven \xC2\xB7 Morgenrot",
          "1.0 km \xC2\xB7 high banked turns \xC2\xB7 sunrise",
          7,
          19u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            straight( 25.0f, 11.0f ),
            turn( 80.0f, 32.0f, 36.0f, 9.0f ),
            straight( 15.0f, 9.5f ),
            turn( -120.0f, 28.0f, 38.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            step( 2.0f, 9.0f ),
            straight( 32.0f, 9.0f ),
            turn( 110.0f, 28.0f, 38.0f, 8.0f ),
            straight( 20.0f, 9.0f ),
            rollers( 3, 1.0f, 9.0f ),
            straight( 32.0f, 9.0f ),
            turn( -100.0f, 30.0f, 36.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.0f, 9.0f ),
            straight( 32.0f, 9.0f ),
            turn( 90.0f, 28.0f, 36.0f, 8.0f ),
            straight( 20.0f, 9.0f ),
            turn( -85.0f, 30.0f, 34.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            rollers( 3, 0.9f, 8.5f ),
            straight( 32.0f, 8.5f ),
            turn( 60.0f, 34.0f, 30.0f, 8.0f ),
            piece( SxPieceE::FINISH, 70.0f, 6.0f ) },
          1,
          "val_marmotte" },
        { "Kanyonflug",
          "1,1 km \xC2\xB7 f\xC3\xBCnf gro\xC3\x9F"
          "e Spr\xC3\xBC"
          "nge \xC2\xB7 d\xC3\xBC"
          "nne Luft",
          "1.1 km \xC2\xB7 five big jumps \xC2\xB7 thin air",
          4,
          23u,
          { piece( SxPieceE::START, 0.0f, 10.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.2f, 8.0f ),
            straight( 32.0f, 8.0f ),
            turn( -70.0f, 34.0f, 28.0f, 7.0f ),
            straight( 25.0f, 8.0f ),
            jump( 1.15f, 8.0f ),
            straight( 32.0f, 8.0f ),
            turn( 95.0f, 30.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 5, 1.1f, 8.0f ),
            straight( 32.0f, 8.0f ),
            jump( 1.2f, 8.0f ),
            straight( 32.0f, 8.0f ),
            turn( -90.0f, 32.0f, 28.0f, 7.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.1f, 8.0f ),
            straight( 32.0f, 8.0f ),
            turn( 60.0f, 34.0f, 26.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            jump( 1.0f, 8.0f ),
            piece( SxPieceE::FINISH, 80.0f, 5.0f ) },
          1,
          "cedar_flats" },
        { "Stufenleiter",
          "1,2 km \xC2\xB7 sechs Stufen bergab \xC2\xB7 Sonne",
          "1.2 km \xC2\xB7 six step-downs \xC2\xB7 sunshine",
          0,
          29u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            straight( 25.0f, 10.0f ),
            step( 2.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 75.0f, 28.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            step( 2.0f, 9.5f ),
            straight( 32.0f, 9.5f ),
            rollers( 6, 1.2f, 9.5f ),
            straight( 32.0f, 9.5f ),
            turn( -100.0f, 26.0f, 32.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            step( 2.0f, 9.5f ),
            straight( 20.0f, 9.5f ),
            step( 2.0f, 9.5f ),
            straight( 32.0f, 9.5f ),
            turn( 95.0f, 26.0f, 32.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            step( 1.9f, 9.5f ),
            straight( 32.0f, 9.5f ),
            rollers( 6, 1.1f, 9.0f ),
            straight( 32.0f, 9.0f ),
            turn( -80.0f, 28.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            step( 2.0f, 9.0f ),
            straight( 20.0f, 9.0f ),
            jump( 1.0f, 9.0f ),
            piece( SxPieceE::FINISH, 70.0f, 5.0f ) },
          1,
          "skalna_hala" },
        { "Waldpfad",
          "1,0 km \xC2\xB7 schmal zwischen B\xC3\xA4umen \xC2\xB7 enge Kurven",
          "1.0 km \xC2\xB7 narrow between the trees \xC2\xB7 tight turns",
          3,
          31u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            rollers( 3, 0.9f, 10.5f ),
            straight( 32.0f, 10.5f ),
            turn( -85.0f, 22.0f, 30.0f, 8.0f ),
            straight( 25.0f, 10.5f ),
            turn( 100.0f, 22.0f, 32.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            rollers( 4, 0.8f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( -95.0f, 22.0f, 32.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            step( 1.8f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 90.0f, 24.0f, 30.0f, 8.0f ),
            straight( 20.0f, 10.5f ),
            turn( -100.0f, 22.0f, 32.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            rollers( 3, 0.9f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 85.0f, 24.0f, 30.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            jump( 0.95f, 10.0f ),
            straight( 20.0f, 9.0f ),
            turn( -60.0f, 26.0f, 28.0f, 8.0f ),
            piece( SxPieceE::FINISH, 60.0f, 6.0f ) },
          1,
          "skogsvik",
          0.82f },
        { "Flutlichtrampe",
          "1,1 km \xC2\xB7 Flutlicht \xC2\xB7 mitten in der Stadt",
          "1.1 km \xC2\xB7 floodlights \xC2\xB7 in the middle of the city",
          2,
          37u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            straight( 38.0f, 11.0f ),
            jump( 1.0f, 10.5f ),
            straight( 32.0f, 10.5f ),
            turn( 75.0f, 26.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 4, 0.9f, 10.0f ),
            straight( 32.0f, 10.0f ),
            step( 2.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( -100.0f, 25.0f, 32.0f, 7.0f ),
            straight( 25.0f, 10.5f ),
            rollers( 3, 1.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 90.0f, 25.0f, 32.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            jump( 1.1f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( -80.0f, 26.0f, 30.0f, 7.0f ),
            straight( 25.0f, 10.0f ),
            step( 1.8f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 70.0f, 28.0f, 28.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            jump( 0.95f, 9.0f ),
            piece( SxPieceE::FINISH, 60.0f, 6.0f ) },
          1,
          "metropol_nord" },
        { "Gletscherbreite",
          "1,2 km \xC2\xB7 breit und lang \xC2\xB7 hoch \xC3\xBC"
          "ber dem Tal",
          "1.2 km \xC2\xB7 wide and long \xC2\xB7 high above the valley",
          0,
          41u,
          { piece( SxPieceE::START, 0.0f, 9.0f ),
            straight( 45.0f, 7.0f ),
            turn( -50.0f, 45.0f, 22.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            jump( 1.1f, 6.5f ),
            straight( 40.0f, 6.5f ),
            turn( 65.0f, 50.0f, 22.0f, 6.0f ),
            straight( 38.0f, 6.0f ),
            rollers( 5, 1.0f, 7.5f ),
            straight( 40.0f, 6.5f ),
            turn( -70.0f, 50.0f, 24.0f, 6.0f ),
            straight( 38.0f, 6.0f ),
            jump( 1.2f, 6.5f ),
            straight( 40.0f, 6.5f ),
            turn( 60.0f, 48.0f, 22.0f, 6.0f ),
            straight( 38.0f, 6.0f ),
            step( 2.2f, 6.5f ),
            straight( 32.0f, 6.5f ),
            rollers( 4, 1.0f, 7.0f ),
            straight( 32.0f, 7.0f ),
            turn( -45.0f, 55.0f, 20.0f, 6.0f ),
            straight( 38.0f, 6.0f ),
            jump( 1.0f, 8.0f ),
            piece( SxPieceE::FINISH, 90.0f, 4.0f ) },
          1,
          "gletschertal",
          1.3f },
        { "Fjordkante",
          "1,1 km \xC2\xB7 \xC3\xBC" "ber dem Meer \xC2\xB7 Abendsonne",
          "1.1 km \xC2\xB7 above the sea \xC2\xB7 evening sun",
          1,
          43u,
          { piece( SxPieceE::START, 0.0f, 12.0f ),
            rollers( 3, 1.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 90.0f, 27.0f, 30.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.0f, 10.0f ),
            straight( 25.0f, 10.0f ),
            turn( -100.0f, 26.0f, 30.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            step( 2.2f, 10.0f ),
            straight( 32.0f, 10.0f ),
            rollers( 4, 0.9f, 9.5f ),
            straight( 32.0f, 9.5f ),
            turn( 95.0f, 27.0f, 30.0f, 7.0f ),
            straight( 25.0f, 9.5f ),
            jump( 1.05f, 9.5f ),
            straight( 32.0f, 9.5f ),
            turn( -85.0f, 27.0f, 28.0f, 7.0f ),
            straight( 38.0f, 7.0f ),
            rollers( 3, 1.0f, 9.0f ),
            straight( 32.0f, 9.0f ),
            step( 2.0f, 9.0f ),
            straight( 32.0f, 9.0f ),
            turn( 60.0f, 30.0f, 26.0f, 7.0f ),
            piece( SxPieceE::FINISH, 70.0f, 5.0f ) },
          1,
          "blaafjell" },
        { "Nebelgrat",
          "1,1 km \xC2\xB7 steil und technisch \xC2\xB7 im Nebel",
          "1.1 km \xC2\xB7 steep and technical \xC2\xB7 in the mist",
          5,
          47u,
          { piece( SxPieceE::START, 0.0f, 13.0f ),
            straight( 20.0f, 11.5f ),
            step( 2.2f, 11.0f ),
            straight( 32.0f, 11.0f ),
            turn( -80.0f, 24.0f, 32.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            rollers( 4, 1.0f, 10.5f ),
            straight( 32.0f, 10.5f ),
            turn( 110.0f, 24.0f, 32.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.0f, 10.5f ),
            straight( 32.0f, 10.5f ),
            turn( -105.0f, 24.0f, 32.0f, 8.0f ),
            straight( 20.0f, 10.5f ),
            rollers( 3, 0.9f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( 95.0f, 26.0f, 30.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            step( 2.0f, 10.0f ),
            straight( 32.0f, 10.0f ),
            turn( -70.0f, 28.0f, 28.0f, 8.0f ),
            straight( 38.0f, 8.0f ),
            jump( 1.0f, 9.5f ),
            straight( 25.0f, 9.5f ),
            turn( 50.0f, 30.0f, 26.0f, 8.0f ),
            piece( SxPieceE::FINISH, 60.0f, 6.0f ) },
          1,
          "kasumidake" },
    };
    return courses;
}

const char *SxCourseSpecS::note() const
{
    return L( m_noteDe, m_noteEn );
}

void SxCourse::build( const SxCourseSpecS &spec )
{
    m_spec = spec;
    layPieces();
    layLine();
    layTerrain();
}

void SxCourse::layPieces()
{
    std::vector<float> ang;   // degrees downhill, every metre from Back
    m_k.clear();
    m_bank.clear();
    m_hw.clear();
    m_wave.clear();
    m_zone.clear();
    m_lips.clear();
    m_rollerSpans.clear();
    auto push = [&]( float a, float k, float b, float hw, float w, SxZoneE z )
    {
        ang.push_back( a );
        m_k.push_back( k );
        m_bank.push_back( b );
        m_hw.push_back( z == SxZoneE::START || z == SxZoneE::FINISH ? hw : hw * m_spec.m_width );   // the broad and the narrow tracks
        m_wave.push_back( w );
        m_zone.push_back( static_cast<int>( z ) );
    };
    // The platform behind the gate: flat, as wide as the four lanes.
    for ( float s = Back; s < 0.0f; s += 1.0f ) push( 0.0f, 0.0f, 0.0f, GateHalf, 0.0f, SxZoneE::START );
    float prev = 0.0f;   // the slope where the last piece ended
    auto  here = [&]() { return static_cast<float>( ang.size() ) + Back; };
    for ( const SxPieceS &p : m_spec.m_pieces )
    {
        const float s0 = here();
        switch ( p.m_kind )
        {
        case SxPieceE::START:
            // Out of the gate over its edge, down a ramp of 27 degrees, easing into the course.
            for ( int x = 0; x < 32; ++x )
            {
                const float a = x < 2    ? lerpf( 8.0f, 27.0f, x / 2.0f )
                                : x < 15 ? 27.0f
                                         : lerpf( 27.0f, p.m_slope, smooth01( ( x - 15 ) / 17.0f ) );
                push( a, 0.0f, 0.0f, lerpf( GateHalf, TrackHalf, smooth01( x / 30.0f ) ), 0.0f, SxZoneE::START );
            }
            break;
        case SxPieceE::STRAIGHT:
            for ( int x = 0; x < static_cast<int>( p.m_length ); ++x )
                push( lerpf( prev, p.m_slope, smooth01( x / 10.0f ) ), 0.0f, 0.0f, TrackHalf, 0.0f, SxZoneE::PLAIN );
            break;
        case SxPieceE::TURN:
        {
            // The curvature eases in and out over ten metres (no sudden pull), the berm rises with it.
            const float ramp = 10.0f, k = 1.0f / p.m_radius * ( p.m_turn > 0.0f ? 1.0f : -1.0f );
            const int   n = static_cast<int>( std::fabs( p.m_turn ) * DegToRad * p.m_radius + ramp );
            for ( int x = 0; x < n; ++x )
            {
                const float xf = x + 0.5f;
                const float in = clampf( std::min( xf / ramp, ( n - xf ) / ramp ), 0.0f, 1.0f );
                push( lerpf( prev, p.m_slope, smooth01( x / 10.0f ) ), k * in,
                      ( k > 0.0f ? 1.0f : -1.0f ) * p.m_bank * smooth01( in ),
                      lerpf( TrackHalf, TurnHalf, smooth01( in ) ), 0.0f, SxZoneE::TURN );
            }
            break;
        }
        case SxPieceE::ROLLERS:
        {
            // Waves of one height in a row, each about ten metres long.
            const float len = 8.5f + 1.5f * p.m_size;
            const int   n = static_cast<int>( 4.0f + p.m_count * len );
            m_rollerSpans.push_back( { s0 + 3.0f, s0 + n + 1.0f } );
            for ( int x = 0; x < n; ++x )
            {
                const float t = ( x - 4.0f ) / len;
                const float w = x < 4 || t >= p.m_count ? 0.0f : p.m_size * 0.5f * ( 1.0f - std::cos( 2.0f * Pi * t ) );
                push( lerpf( prev, p.m_slope, smooth01( x / 10.0f ) ), 0.0f, 0.0f, TrackHalf, w, SxZoneE::ROLLERS );
            }
            break;
        }
        case SxPieceE::STEP:
        {
            // A small kicker, the lip, then a landing that steepens gently (a step-down is ridden fast: a flight of
            // ten to fifteen metres comes down on it softly), dropping by its height and more, easing back.
            const float f = p.m_size / 2.0f;
            const int   land = static_cast<int>( 24.0f * std::max( 0.8f, f ) );
            for ( int x = 0; x < 6; ++x )
                push( lerpf( prev, 5.0f, smooth01( x / 6.0f ) ), 0, 0, TrackHalf, 0, SxZoneE::KICKER );
            for ( int x = 0; x < 5; ++x )
                push( lerpf( 5.0f, -3.0f, ( x + 1 ) / 5.0f ), 0, 0, TrackHalf, 0, SxZoneE::KICKER );
            SxLipS lip;
            lip.m_s = here();
            for ( int x = 0; x < land; ++x )
                push( lerpf( 11.0f, 18.0f + 2.0f * f, std::min( 1.0f, ( x + 0.5f ) / ( land * 0.6f ) ) ), 0, 0,
                      TrackHalf, 0, SxZoneE::AIR );
            lip.m_land = here();
            m_lips.push_back( lip );
            for ( int x = 0; x < 12; ++x )
                push( lerpf( 18.0f + 2.0f * f, p.m_slope, smooth01( ( x + 1 ) / 12.0f ) ), 0, 0, TrackHalf, 0,
                      SxZoneE::PLAIN );
            break;
        }
        case SxPieceE::JUMP:
        {
            // The run-up flattens, the kicker curves up to its lip; beyond it the landing steepens from a gentle
            // knuckle to a long steep slope, as a flight's curve does: a pre-jumped flight comes down softly on it, a
            // full one far down, and a fast full one beyond it, hard, where the course eases again.
            const float f = p.m_size;
            const int   kick = static_cast<int>( 9.0f * f ), curve = static_cast<int>( 16.0f * f ),
                        steep = static_cast<int>( 24.0f * f );
            const float lipA = 7.0f + 3.0f * f, landA = 33.0f + 3.0f * ( f - 1.0f );
            const float hw = TrackHalf + 0.4f;
            for ( int x = 0; x < 10; ++x )
                push( lerpf( prev, 1.0f, smooth01( x / 10.0f ) ), 0, 0, hw, 0, SxZoneE::KICKER );
            for ( int x = 0; x < kick; ++x )
                push( lerpf( 1.0f, -lipA, ( x + 1.0f ) / kick ), 0, 0, hw, 0, SxZoneE::KICKER );
            SxLipS lip;
            lip.m_s = here();
            lip.m_big = true;
            for ( int x = 0; x < curve; ++x )
                push( lerpf( 10.0f, landA, ( x + 0.5f ) / curve ), 0, 0, hw, 0, SxZoneE::AIR );
            for ( int x = 0; x < steep; ++x ) push( landA, 0, 0, hw, 0, SxZoneE::AIR );
            lip.m_land = here();
            m_lips.push_back( lip );
            for ( int x = 0; x < 18; ++x )
                push( lerpf( landA, p.m_slope, smooth01( ( x + 1 ) / 18.0f ) ), 0, 0, lerpf( hw, TrackHalf, x / 18.0f ),
                      0, SxZoneE::PLAIN );
            break;
        }
        case SxPieceE::FINISH:
        {
            for ( int x = 0; x < static_cast<int>( p.m_length ); ++x )
                push( lerpf( prev, p.m_slope, smooth01( x / 10.0f ) ), 0, 0,
                      lerpf( TrackHalf, 8.0f, smooth01( ( x - p.m_length + 30.0f ) / 30.0f ) ), 0, SxZoneE::FINISH );
            m_finish = here();
            // The run-out flattens, then rises a little: everybody stops in front of the stands.
            for ( int x = 0; x < 95; ++x )
                push( lerpf( p.m_slope, x < 40 ? 3.0f : -6.0f, smooth01( ( x < 40 ? x : x - 40 ) / 40.0f ) ), 0, 0,
                      lerpf( 8.0f, 13.0f, smooth01( x / 20.0f ) ), 0, SxZoneE::FINISH );
            m_end = here() - 3.0f;
            break;
        }
        }
        prev = ang.empty() ? 0.0f : ang.back();
        (void)s0;
    }
    // The width changes smoothly.
    std::vector<float> hw = m_hw;
    for ( size_t i = 0; i < hw.size(); ++i )
    {
        float sum = 0.0f;
        int   n = 0;
        for ( int d = -4; d <= 4; ++d )
        {
            const int j = std::clamp( static_cast<int>( i ) + d, 0, static_cast<int>( hw.size() ) - 1 );
            sum += m_hw[j];
            ++n;
        }
        hw[i] = sum / n;
    }
    m_hw = hw;

    // The line in the plane and the height: the heading turns with the curvature, the height falls with the slope.
    const size_t n = ang.size();
    m_x.assign( n, 0.0f );
    m_z.assign( n, 0.0f );
    m_heading.assign( n, 0.0f );
    m_y.assign( n, 0.0f );
    float h = 0.0f, x = Back, z = 0.0f, y = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        m_x[i] = x;
        m_z[i] = z;
        m_heading[i] = h;
        m_y[i] = y + m_wave[i];
        const float hm = h - 0.5f * m_k[i];
        x += std::cos( hm );
        z += std::sin( hm );
        h -= m_k[i];
        y -= std::tan( ang[i] * DegToRad );
    }
    // The course round the world's middle across (the floodlights' zone is symmetric in z), the gate at x 0.
    float z0 = 1e9f, z1 = -1e9f, x0 = 1e9f, x1 = -1e9f;
    for ( size_t i = 0; i < n; ++i )
    {
        z0 = std::min( z0, m_z[i] );
        z1 = std::max( z1, m_z[i] );
    }
    const float zc = 0.5f * ( z0 + z1 );
    for ( float &v : m_z ) v -= zc;
    for ( size_t i = 0; i < n; ++i )
    {
        x0 = std::min( x0, m_x[i] );
        x1 = std::max( x1, m_x[i] );
    }
    m_bounds = { x0, x1, z0 - zc, z1 - zc };
    // The far ground: the plane through the course (least squares), so the mountain carries the course.
    double sxx = 0, sxz = 0, szz = 0, sx = 0, sz = 0, sy = 0, sxy = 0, szy = 0;
    for ( size_t i = 0; i < n; ++i )
    {
        const double px = m_x[i], pz = m_z[i], py = m_y[i];
        sxx += px * px, sxz += px * pz, szz += pz * pz, sx += px, sz += pz, sy += py, sxy += px * py, szy += pz * py;
    }
    // Solve [sxx sxz sx; sxz szz sz; sx sz n] (a b c) = (sxy szy sy).
    const double N = static_cast<double>( n );
    const double m[3][4] = { { sxx, sxz, sx, sxy }, { sxz, szz, sz, szy }, { sx, sz, N, sy } };
    double       a[3][4];
    for ( int r = 0; r < 3; ++r )
        for ( int c = 0; c < 4; ++c ) a[r][c] = m[r][c];
    for ( int c = 0; c < 3; ++c )
    {
        int piv = c;
        for ( int r = c + 1; r < 3; ++r )
            if ( std::fabs( a[r][c] ) > std::fabs( a[piv][c] ) ) piv = r;
        for ( int k = 0; k < 4; ++k ) std::swap( a[c][k], a[piv][k] );
        for ( int r = 0; r < 3; ++r )
        {
            if ( r == c || std::fabs( a[c][c] ) < 1e-12 ) continue;
            const double f = a[r][c] / a[c][c];
            for ( int k = 0; k < 4; ++k ) a[r][k] -= f * a[c][k];
        }
    }
    m_plane = { static_cast<float>( a[0][3] / a[0][0] ), static_cast<float>( a[1][3] / a[1][1] ),
                static_cast<float>( a[2][3] / a[2][2] ) };
}

void SxCourse::layLine()
{
    // In a berm a little inside its middle (the inside is short but flat, the outside steep but long), set up for it
    // from a little outside; straight over the jumps; spread at the gate; smoothed so it swings gently.
    const size_t       n = m_k.size();
    std::vector<float> raw( n, 0.0f );
    for ( size_t i = 0; i < n; ++i )
    {
        const float s = static_cast<float>( i ) + Back;
        float       want = 0.0f;
        const float k = sample( m_k, s ), ahead = sample( m_k, s + 14.0f );
        if ( std::fabs( k ) > 1e-4f )
            want = ( k > 0.0f ? 1.0f : -1.0f ) * 0.22f * halfWidth( s ) * std::min( 1.0f, std::fabs( k ) * 30.0f );
        else if ( std::fabs( ahead ) > 1e-4f )
            want = ( ahead > 0.0f ? -1.0f : 1.0f ) * 0.15f * halfWidth( s );
        raw[i] = want;
    }
    m_line.assign( n, 0.0f );
    for ( size_t i = 0; i < n; ++i )
    {
        float sum = 0.0f;
        int   c = 0;
        for ( int d = -8; d <= 8; ++d )
        {
            const int j = std::clamp( static_cast<int>( i ) + d, 0, static_cast<int>( n ) - 1 );
            sum += raw[j];
            ++c;
        }
        m_line[i] = sum / c;
    }
}

float SxCourse::ground( float s, float u ) const
{
    const float hw = halfWidth( s );
    const float uc = clampf( u, -hw, hw );
    // A slight crown, so the snow drains off the middle; in a berm the track rises towards the outside, gently at
    // its inside edge, ever steeper up to the wall.
    float       y = centreY( s ) - 0.01f * uc * uc;
    const float b = bank( s );
    if ( std::fabs( b ) > 0.05f )
    {
        const float o = b > 0.0f ? -uc : uc;
        const float tb = std::tan( std::fabs( b ) * DegToRad );
        auto        h = [&]( float t ) { return tb * 2.0f * hw * ( 0.35f * t + 0.65f * t * t ); };
        y += h( ( o + hw ) / ( 2.0f * hw ) ) - h( 0.5f );
    }
    return y;
}

SxZoneE SxCourse::zone( float s ) const
{
    const int i = std::clamp( static_cast<int>( s - Back ), 0, static_cast<int>( m_zone.size() ) - 1 );
    return static_cast<SxZoneE>( m_zone[i] );
}

const SxLipS *SxCourse::nextLip( float s ) const
{
    for ( const SxLipS &l : m_lips )
        if ( l.m_s > s ) return &l;
    return nullptr;
}

int SxCourse::nextTurn( float s, float within, float &dist ) const
{
    for ( float d = 0.0f; d < within; d += 2.0f )
    {
        const float k = curvature( s + d );
        if ( std::fabs( k ) > 0.01f )
        {
            dist = d;
            return k > 0.0f ? 1 : -1;
        }
    }
    dist = within;
    return 0;
}

Vector3 SxCourse::point( float s, float u, float lift ) const
{
    const Vector3 l = left( s );
    return { sample( m_x, s ) + l.x * u, ground( s, u ) + lift, sample( m_z, s ) + l.z * u };
}

Vector3 SxCourse::normal( float s, float u ) const
{
    const Vector3 t = tangent( s ), l = left( s );
    const float   ds = slopeS( s, u ), du = slopeU( s, u );
    return Vector3Normalize( Vector3{ 0.0f, 1.0f, 0.0f } - t * ds - l * du );
}

float SxCourse::locate( Vector3 p, float &s, float &u ) const
{
    const int n = static_cast<int>( m_x.size() );
    int       best = 0;
    float     bestD = 1e30f;
    for ( int i = 0; i < n; i += 4 )
    {
        const float d = ( m_x[i] - p.x ) * ( m_x[i] - p.x ) + ( m_z[i] - p.z ) * ( m_z[i] - p.z );
        if ( d < bestD )
        {
            bestD = d;
            best = i;
        }
    }
    for ( int i = std::max( 0, best - 4 ); i <= std::min( n - 1, best + 4 ); ++i )
    {
        const float d = ( m_x[i] - p.x ) * ( m_x[i] - p.x ) + ( m_z[i] - p.z ) * ( m_z[i] - p.z );
        if ( d < bestD )
        {
            bestD = d;
            best = i;
        }
    }
    // Onto the line through the sample: along its tangent, across its left.
    const float   sb = static_cast<float>( best ) + Back;
    const Vector3 t = tangent( sb ), l = left( sb );
    const Vector3 d = { p.x - m_x[best], 0.0f, p.z - m_z[best] };
    const float   along = Vector3DotProduct( d, t );
    s = clampf( sb + along, Back, static_cast<float>( n - 1 ) + Back );
    u = Vector3DotProduct( d, l );
    return std::max( 0.0f, std::fabs( sb + along - s ) );
}

std::vector<Vector3> SxCourse::middle() const
{
    std::vector<Vector3> out;
    for ( size_t i = 0; i < m_x.size(); ++i ) out.push_back( { m_x[i], m_y[i], m_z[i] } );
    return out;
}

float SxCourse::farHeight( float x, float z ) const
{
    // The plane through the course, hills on it that grow away from the course, and the valley's walls rising
    // beyond its sides.
    const float dx = std::max( { m_bounds.x - 120.0f - x, x - m_bounds.y - 120.0f, 0.0f } );
    const float dz = std::max( { m_bounds.z - 120.0f - z, z - m_bounds.w - 120.0f, 0.0f } );
    const float out = std::sqrt( dx * dx + dz * dz );
    const float hills = ( fbm( x * 0.0035f + 1.3f * m_spec.m_seed, z * 0.0035f - 2.0f ) - 0.5f ) *
                        ( 30.0f + 260.0f * smooth01( out / 900.0f ) );
    const float wall = 0.12f * dz + 0.00035f * dz * dz + 0.05f * dx;
    return m_plane.x * x + m_plane.y * z + m_plane.z + hills + wall;
}

void SxCourse::layTerrain()
{
    // A grid of 5 m round the course (180 m beyond its box, its edges on the far grid's 40 m): near the track the
    // ground meets the foot of its walls (under the track it lies below it), the ground between the legs is blended
    // from the course's heights round it, farther out it becomes the far ground.
    GridS      &g = m_grid;
    const float margin = 200.0f;
    g.m_step = 5.0f;
    g.m_x0 = std::floor( ( m_bounds.x - margin ) / 40.0f ) * 40.0f;
    g.m_z0 = std::floor( ( m_bounds.z - margin ) / 40.0f ) * 40.0f;
    const float x1 = std::ceil( ( m_bounds.y + margin ) / 40.0f ) * 40.0f,
                z1 = std::ceil( ( m_bounds.w + margin ) / 40.0f ) * 40.0f;
    g.m_nx = static_cast<int>( ( x1 - g.m_x0 ) / g.m_step ) + 1;
    g.m_nz = static_cast<int>( ( z1 - g.m_z0 ) / g.m_step ) + 1;
    g.m_h.assign( static_cast<size_t>( g.m_nx ) * g.m_nz, 0.0f );
    g.m_dist.assign( g.m_h.size(), 1e9f );
    // The course's heights every 3 m for the blend.
    struct SampleS
    {
        float x, z, y;
    };
    std::vector<SampleS> samples;
    for ( size_t i = 0; i < m_x.size(); i += 3 ) samples.push_back( { m_x[i], m_z[i], m_y[i] - 0.5f } );
    for ( int j = 0; j < g.m_nz; ++j )
        for ( int i = 0; i < g.m_nx; ++i )
        {
            const float x = g.m_x0 + i * g.m_step, z = g.m_z0 + j * g.m_step;
            float       s = 0.0f, u = 0.0f;
            const float beyond = locate( { x, 0.0f, z }, s, u );
            const float hw = halfWidth( s );
            const float edge = beyond > 0.5f ? std::sqrt( beyond * beyond + std::max( 0.0f, std::fabs( u ) - hw ) *
                                                                                std::max( 0.0f, std::fabs( u ) - hw ) )
                                             : std::fabs( u ) - hw;
            const float edgeY = ground( s, clampf( u, -hw, hw ) );
            float       wsum = 0.0f, ysum = 0.0f;
            for ( const SampleS &c : samples )
            {
                const float d2 = ( c.x - x ) * ( c.x - x ) + ( c.z - z ) * ( c.z - z );
                if ( d2 > 140.0f * 140.0f ) continue;
                const float w = 1.0f / ( ( d2 + 30.0f ) * ( d2 + 30.0f ) );
                wsum += w;
                ysum += w * c.y;
            }
            const float blend = wsum > 0.0f ? ysum / wsum : farHeight( x, z );
            float       h = 0.0f;
            if ( edge < 2.8f && beyond < 1.0f )
                h = edgeY - 2.5f;   // under the track and its walls
            else
            {
                const float nearY = lerpf( edgeY + 0.35f, blend, smooth01( ( edge - 4.0f ) / 24.0f ) );
                h = lerpf( nearY, farHeight( x, z ), smooth01( ( edge - 12.0f ) / 70.0f ) );
                // A little life in the snow away from the track.
                h += ( fbm( x * 0.04f, z * 0.04f ) - 0.5f ) * 2.0f * smooth01( ( edge - 8.0f ) / 20.0f );
            }
            // The grid's edge is the far ground exactly (the far grid joins it there).
            const float rim =
                std::min( { static_cast<float>( i ), static_cast<float>( j ), static_cast<float>( g.m_nx - 1 - i ),
                            static_cast<float>( g.m_nz - 1 - j ) } ) *
                g.m_step;
            h = lerpf( farHeight( x, z ), h, smooth01( rim / 30.0f ) );
            g.m_h[static_cast<size_t>( j ) * g.m_nx + i] = h;
            g.m_dist[static_cast<size_t>( j ) * g.m_nx + i] = beyond > 0.5f ? std::max( edge, 3.0f ) : edge;
        }
}

float SxCourse::terrain( float x, float z ) const
{
    const GridS &g = m_grid;
    const float  fx = ( x - g.m_x0 ) / g.m_step, fz = ( z - g.m_z0 ) / g.m_step;
    if ( fx < 0.0f || fz < 0.0f || fx >= g.m_nx - 1 || fz >= g.m_nz - 1 ) return farHeight( x, z );
    const int   i = static_cast<int>( fx ), j = static_cast<int>( fz );
    const float tx = fx - i, tz = fz - j;
    auto        at = [&]( int a, int b ) { return g.m_h[static_cast<size_t>( b ) * g.m_nx + a]; };
    return lerpf( lerpf( at( i, j ), at( i + 1, j ), tx ), lerpf( at( i, j + 1 ), at( i + 1, j + 1 ), tx ), tz );
}

}   // namespace coldgold
