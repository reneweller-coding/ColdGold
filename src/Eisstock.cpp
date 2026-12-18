/**
 * @file Eisstock.cpp
 * @brief Eisstockschießen: its places, the course of a Mannschaftsspiel and of a Zielschießen (who throws, the count,
 *        the records), the guide, the podium, its entry for the menu and its checks.
 * @author Rene Weller
 */
#include "Eisstock.h"

#include "AlpineVenue.h"
#include "IceHall.h"
#include "Resort.h"

#include "Achievements.h"
#include "Commentary.h"

#include "Athletes.h"
#include "EisstockLook.h"
#include "Lang.h"
#include "Physics.h"
#include "Race.h"
#include "Rumble.h"
#include "Steam.h"
#include "Tutorial.h"

#include <algorithm>
#include <chrono>
#include <set>

namespace coldgold
{

using namespace eisstock;

namespace
{

/** @brief The clubs the computer's team plays for, by place. */
const char *const Clubs[3] = { "EC Almrausch", "ESV Kirchdorf", "EC Almrausch" };

/**
 * @brief The Zielschiessen's rivals by the difficulty: their form, the range it is drawn from, times the best level's
 *        errors (withErrors()). On the beginner's the field of a village's open shooting, on the normal a club's, on the
 *        pro the masters'.
 */
constexpr float ZielForms[3][2] = { { 3.0f, 4.2f }, { 1.8f, 2.8f }, { 0.9f, 1.6f } };

/**
 * @param[in] f  the field
 * @return the Daube on its Mittelkreuz
 */
IceBodyS daubeOn( const FieldS &f )
{
    IceBodyS d;
    d.m_pos = f.cross();
    d.m_radius = DaubeR;
    d.m_mass = DaubeMass;
    d.m_mu = DaubeMu;
    d.m_team = -1;
    return d;
}

/**
 * @param[in] place    the place
 * @param[in] scoring  the count (the points differ: the records are kept apart)
 * @return the records' key of a place (plain letters; the classic count's with a suffix)
 */
std::string recordKey( int place, int scoring )
{
    // The first three keep the keys their records were kept under; the others use their venue's stable key.
    const char *const keys[3] = { "Bergsee", "Dorfweiher", "Zielschiessen" };
    const int         p = std::clamp( place, 0, static_cast<int>( eisstockVenues().size() ) - 1 );
    const EisVenueS  &v = eisstockVenues()[static_cast<size_t>( p )];
    return std::string( p < 3 ? keys[p] : v.m_key ) +
           ( scoring == static_cast<int>( EisScoringE::CLASSIC ) && !v.m_target ? "Klassisch" : "" );
}

// ---- The entry for the menu ----

/** @return how many places ice stock sport has */
int eisstockInfoPlaces()
{
    return static_cast<int>( eisstockVenues().size() );
}

/**
 * @param[in] place  one of them
 * @return its name
 */
std::string eisstockInfoPlaceName( int place )
{
    const EisVenueS &v = eisstockVenues()[std::clamp( place, 0, eisstockInfoPlaces() - 1 )];
    return L( v.m_name, v.m_nameEn );
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> eisstockInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Eisstock>( c, place );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  the place
 * @return the menu's line on it: what it is, the record
 */
std::string eisstockInfoLine( const SettingsS &s, int place )
{
    const EisVenueS &v = eisstockVenues()[std::clamp( place, 0, eisstockInfoPlaces() - 1 )];
    std::string      line = L( v.m_note, v.m_noteEn );
    const float      best = s.best( "eisstock", recordKey( place, s.m_eisScoring ) ).m_points;
    if ( v.m_target )
    {
        line += L( " \xC2\xB7 vier Durchg\xC3\xA4nge zu sechs Versuchen", " \xC2\xB7 four rounds of six throws" );
        if ( best > 0.0f )
            line += L( "  \xC2\xB7  Bestwert ", "  \xC2\xB7  best " ) + std::to_string( static_cast<int>( best ) );
        return line;
    }
    line += s.m_players > 1 ? L( " \xC2\xB7 6 Kehren zu zweit", " \xC2\xB7 6 Kehren, two players" )
                            : L( " \xC2\xB7 6 Kehren gegen den Computer", " \xC2\xB7 6 Kehren against the computer" );
    const int games = static_cast<int>( s.stat( "eisstock:games" ) );
    if ( games > 0 )
        line += "  \xC2\xB7  " + std::to_string( static_cast<int>( s.stat( "eisstock:wins" ) ) ) +
                L( " Siege in ", " wins in " ) + std::to_string( games ) + L( " Spielen", " games" );
    if ( best > 0.0f )
        line += L( "  \xC2\xB7  Rekord ", "  \xC2\xB7  record " ) + std::to_string( static_cast<int>( best ) ) +
                L( " Stockpunkte", " points" );
    return line;
}

/**
 * @param[in] place  one of them
 * @return its resort and nation for the place chooser's column (empty for the classic three)
 */
std::string eisstockInfoResort( int place )
{
    const EisVenueS &v = eisstockVenues()[static_cast<size_t>( std::clamp( place, 0, eisstockInfoPlaces() - 1 ) )];
    return v.m_resort[0] ? resortColumn( resortByKey( v.m_resort ) ) : std::string();
}

/**
 * @param[in] place  one of them
 * @return its own light (WeatherE): the village pond's fairy lights at night, the halls plain day
 */
int eisstockInfoLight( int place )
{
    return eisstockVenues()[static_cast<size_t>( std::clamp( place, 0, eisstockInfoPlaces() - 1 ) )].m_light;
}

/**
 * @param[in] place  one of them
 * @return it is a stock hall (the lakes, ponds and village rinks are outdoors)
 */
bool eisstockInfoIndoor( int place )
{
    const int hall = eisstockVenues()[static_cast<size_t>( std::clamp( place, 0, eisstockInfoPlaces() - 1 ) )].m_hall;
    return hall >= 0 && hall != static_cast<int>( HallKindE::OPEN_AIR );
}

/** @return ice stock sport's "Erste Schritte": the Moar's suggestions, holding the action, letting go as the ring closes */
const TutorialS *eisstockTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Eisstockschie\xC3\x9F" "en";
        tut.m_nameEn = "First steps: ice stock sport";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, float slow, float time )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_slow = slow;
            s.m_time = time;
            tut.m_steps.push_back( s );
        };
        step( "Der Moar schl\xC3\xA4gt dir W\xC3\xBCrfe vor: einen Stock legen, einen Schuss oder die Daube wegschieben. {left} / {right} w\xC3\xA4hlt einen aus \xE2\x80\x93 die gelbe Marke auf dem Eis zeigt die Linie.",
              "The Moar suggests throws: place a stock, a Schuss, or push the Daube away. {left} / {right} chooses one \xE2\x80\x93 the yellow mark on the ice shows the line.",
              "aim", "pick", 1.0f, 0.0f );
        step( "{action} halten: der Stock schwingt zur\xC3\xBC" "ck.", "Hold {action}: the stock swings back.", "", "swing", 1.0f, 0.0f );
        step( "Lass {action} los, wenn sich der Ring um die Taste schlie\xC3\x9Ft \xE2\x80\x93 dann steht der Schwung auf der wei\xC3\x9F" "en Marke am Bogen.",
              "Let go of {action} as the ring round the button closes \xE2\x80\x93 then the swing is on the white tick of the arc.",
              "swing", "travel", 0.5f, 0.0f );
        step( "Gr\xC3\xBCn und 'Perfekt!' hei\xC3\x9Ft: genau getroffen. Zu fr\xC3\xBC" "h loslassen wirft zu kurz, zu sp\xC3\xA4t zu weit.",
              "Green and 'Perfect!' means on the mark. Letting go early throws short, late throws too far.", "travel", "", 1.0f, 5.0f );
        step( "Je n\xC3\xA4her ein Stock an der Daube liegt, desto besser: ein Punkt f\xC3\xBCr jeden Stock, der n\xC3\xA4her liegt als der beste des Gegners. Sechs Kehren \xE2\x80\x93 viel Erfolg!",
              "The nearer a stock lies to the Daube the better: a point for each stock nearer than the opponent's best. Six Kehren \xE2\x80\x93 good luck!",
              "settle", "", 1.0f, 7.0f );
        return tut;
    }();
    return &t;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string eisstockInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s );
    return std::string( gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
           L( ": Wurf w\xC3\xA4hlen   \xC2\xB7   ", ": choose the throw   \xC2\xB7   " ) + act +
           L( " halten: ausholen   \xC2\xB7   loslassen, wenn sich der Ring schlie\xC3\x9Ft: werfen",
              " held: swing back   \xC2\xB7   let go as the ring closes: throw" );
}

// ---- The checks ----

/**
 * @param[in] team  whose
 * @param[in] gap   its distance from the Daube on the far cross (m, edge to edge)
 * @param[in] side  the angle round the Daube (rad)
 * @return a stock lying there
 */
IceBodyS stockNear( int team, float gap, float side )
{
    IceBodyS s;
    s.m_team = team;
    s.m_pos = fieldFor( 1 ).cross() + Vector2{ std::cos( side ), std::sin( side ) } * ( gap + StockR + DaubeR );
    return s;
}

/**
 * @brief The rules of the count, collisions, the computer's games and the Zielschießen's points, without a window.
 * @param[in,out] v  the verdict
 */
void eisstockCheck( VerdictS &v )
{
    std::printf( "\n=== Eisstock ===\n" );

    // The weight drill: the right hold is perfect, one a fifth short or a quarter long, or none, is not.
    {
        const DrillTryS right = Eisstock::simulateDrill( 1.0f ), shortOne = Eisstock::simulateDrill( 0.8f ), longOne = Eisstock::simulateDrill( 1.25f ),
                        none = Eisstock::simulateDrill( 0.0f );
        std::printf( "weight drill: right %s | 0.8 x %s | 1.25 x %s | let go at once %s\n", right.m_text.c_str(), shortOne.m_text.c_str(),
                     longOne.m_text.c_str(), none.m_text.c_str() );
        v.fail( !right.m_perfect, "eisstock drill: the right weight is not perfect", right.m_value );
        v.fail( shortOne.m_perfect || longOne.m_perfect, "eisstock drill: a wrong weight is perfect", shortOne.m_value );
        v.fail( none.m_perfect || none.m_quality > 0.05f, "eisstock drill: no weight does not score badly", none.m_value );
    }
    const FieldS far = fieldFor( 1, EisScoringE::CLASSIC );

    // The count, both ways: the official one (IER 451: a point for each stock nearer than the other team's best, four at
    // most) and the classic one (3 for the best stock, 2 for each further one, at most 9). Same stocks, same winners.
    for ( const EisScoringE scoring : { EisScoringE::CLASSIC, EisScoringE::OFFICIAL } )
    {
        const bool   classic = scoring == EisScoringE::CLASSIC;
        const FieldS field = fieldFor( 1, scoring );
        auto count = [&]( std::vector<IceBodyS> stocks )
        {
            stocks.insert( stocks.begin(), daubeOn( field ) );
            return countKehre( stocks, field );
        };
        const KehreS a = count( { stockNear( 0, 0.05f, 3.1f ), stockNear( 0, 0.2f, 0.5f ), stockNear( 0, 0.45f, -1.0f ),
                                  stockNear( 1, 0.3f, 2.0f ) } );
        const KehreS b =
            count( { stockNear( 0, 0.02f, 3.1f ), stockNear( 0, 0.1f, 1.5f ), stockNear( 0, 0.15f, -1.5f ),
                     stockNear( 0, 0.25f, 0.0f ), stockNear( 1, 0.4f, 2.4f ), stockNear( 1, 0.6f, -2.4f ) } );
        const KehreS c =
            count( { stockNear( 0, 0.2f, 3.0f ), stockNear( 1, 0.2f, 0.0f ), stockNear( 0, 0.1f + 1.4f, 1.6f ) } );
        const KehreS d = count( { stockNear( 1, 0.3f, 3.0f ), stockNear( 1, 0.5f, 1.0f ) } );
        const KehreS e =
            count( { stockNear( 0, 0.1f, 0.0f ), stockNear( 0, 0.3f, 1.4f ), stockNear( 1, 0.3f, -1.4f ) } );
        const KehreS g = count( { stockNear( 0, 0.0f, 3.1f ), stockNear( 1, 0.0f, 0.0f ) } );
        // A Daube near the back line: a stock beyond the line does not count, however near.
        std::vector<IceBodyS> edge{ daubeOn( field ) };
        edge[0].m_pos = { field.m_x1 - 0.08f, 0.0f };
        IceBodyS out, in;
        out.m_team = 0;
        out.m_pos = { field.m_x1 + StockR + 0.02f, 0.0f };
        in.m_team = 1;
        in.m_pos = { field.m_x1 - 0.7f, 0.0f };
        edge.push_back( out );
        edge.push_back( in );
        const KehreS h = countKehre( edge, field );
        // (The stocks that count: a 2, b 4, d 2, e 1, h 1.)
        const int    pa = classic ? 5 : 2, pb = classic ? 9 : 4, pd = classic ? 5 : 2, pe = classic ? 3 : 1, ph = classic ? 3 : 1;
        const bool   ok = a.m_team == 0 && a.m_points == pa && b.m_team == 0 && b.m_points == pb && c.m_team < 0 &&
                          c.m_tie && c.m_points == 0 && d.m_team == 1 && d.m_points == pd && e.m_team == 0 &&
                          e.m_points == pe && g.m_tie && g.m_points == 0 && h.m_team == 1 && h.m_points == ph &&
                          kehreMax( scoring ) == ( classic ? 9 : 4 );
        std::printf(
            "count (%s): %d+%d, %d+%d (all four), tie %s, alone %d, equal further stock %d, touching both %s, "
            "beyond the line %d: %s\n",
            classic ? "classic" : "official", a.m_team, a.m_points, b.m_team, b.m_points, c.m_tie ? "yes" : "no",
            d.m_points, e.m_points, g.m_tie ? "tie" : "no tie", h.m_team, ok ? "ok" : "WRONG" );
        v.fail( !ok, std::string( "eisstock: the Kehre is counted wrong (" ) + ( classic ? "classic)" : "official)" ),
                static_cast<float>( a.m_points ) );
    }

    // Who throws next: the team that does not lie best; while nothing lies in the field, the same team again.
    {
        std::vector<IceBodyS> b{ daubeOn( far ) };
        const int             none[2] = { 0, 0 }, one[2] = { 1, 0 }, full[2] = { 4, 2 };
        const int             first = nextTeam( b, far, none, -1, 1 );
        const int             again = nextTeam( b, far, one, 0, 0 );
        b.push_back( stockNear( 0, 0.3f, 3.0f ) );
        const int other = nextTeam( b, far, one, 0, 0 );
        b.push_back( stockNear( 1, 0.1f, 0.0f ) );
        const int  back = nextTeam( b, far, full, 1, 0 );
        const bool ok = first == 1 && again == 0 && other == 1 && back == 1;
        std::printf( "order: Anspiel %d, short stock: again %d, then the other %d, out of stocks: %d: %s\n", first,
                     again, other, back, ok ? "ok" : "WRONG" );
        v.fail( !ok, "eisstock: the order of the throws is wrong", static_cast<float>( first ) );
    }

    // Collisions: a head-on hit hands the momentum on and makes no energy; the light Daube flies off.
    IceS even;
    even.m_waves = 0.0f;
    even.m_rough = 0.0f;
    {
        IceBodyS a, b;
        a.m_pos = { 10.0f, 0.0f };
        a.m_vel = { 5.0f, 0.0f };
        b.m_pos = { 10.0f + 2.0f * StockR + 0.02f, 0.0f };
        std::vector<IceBodyS> two{ a, b };
        float                 before = 0.0f, momentum = 0.0f, energy = 0.0f, kept = 0.0f;
        for ( int k = 0; k < 240; ++k )
        {
            before = two[0].m_vel.x;
            stepIce( two, even, PhysicsStep, nullptr );
            if ( two[1].m_vel.x > 0.0f )
            {
                momentum = ( two[0].m_vel.x + two[1].m_vel.x ) / before;
                energy = ( two[0].m_vel.x * two[0].m_vel.x + two[1].m_vel.x * two[1].m_vel.x ) / ( before * before );
                kept = two[0].m_vel.x / before;
                break;
            }
        }
        IceBodyS d = daubeOn( far ), s;
        s.m_pos = d.m_pos - Vector2{ StockR + DaubeR + 0.02f, 0.0f };
        s.m_vel = { 2.0f, 0.0f };
        std::vector<IceBodyS> pair{ d, s };
        float                 daubeSpeed = 0.0f, pairEnergy = 0.0f;
        for ( int k = 0; k < 240 && daubeSpeed == 0.0f; ++k )
        {
            stepIce( pair, even, PhysicsStep, nullptr );
            if ( pair[0].m_vel.x > 0.0f )
            {
                daubeSpeed = pair[0].m_vel.x;
                pairEnergy = ( DaubeMass * daubeSpeed * daubeSpeed + StockMass * Vector2LengthSqr( pair[1].m_vel ) ) /
                             ( StockMass * 4.0f );
            }
        }
        std::printf(
            "hits: stock on stock momentum %.3f, energy %.3f, the thrower keeps %.0f %%; the Daube off at %.2f m/s "
            "from 2 m/s, energy %.2f\n",
            momentum, energy, kept * 100.0f, daubeSpeed, pairEnergy );
        v.fail( momentum < 0.97f || momentum > 1.01f, "eisstock: a head-on hit loses or makes momentum", momentum );
        v.fail( energy > 1.0f || energy < 0.6f, "eisstock: a head-on hit makes or loses too much energy", energy );
        v.fail( daubeSpeed < 2.0f || pairEnergy > 1.0f, "eisstock: the Daube does not fly off the stock sensibly",
                daubeSpeed );
    }

    // A Schuss: a stock lying at the Daube is knocked out of the field; the weight of a placed stock is right.
    {
        std::vector<IceBodyS> b{ daubeOn( far ), stockNear( 1, 0.05f, 3.14f ) };
        IceBodyS              shot = launched( solveHit( b[1].m_pos, 9.5f, 1, even ), 1, 0 );
        b.push_back( shot );
        settleIce( b, even, PhysicsStep );
        tidyField( b, far );
        const bool knocked = b[1].m_dead;
        float      miss = 0.0f, drift = 0.0f;
        for ( Vector2 t : { far.cross() - Vector2{ 0.3f, 0.0f }, far.cross() + Vector2{ 1.5f, 0.8f },
                            Vector2{ far.m_x0 + 0.5f, -1.0f } } )
            miss =
                std::max( miss, Vector2Distance( runAloneIce( launched( solvePlace( t, 1, even ), 1, 0 ), even ), t ) );
        // On the lake's ice a stock aimed straight at the Daube with the even ice's weight wanders off a little.
        IceS lake;
        lake.m_seed = eisstockVenues()[0].m_seed;
        lake.m_waves = eisstockVenues()[0].m_waves;
        lake.m_rough = lake.m_waves;
        float most = 0.0f, sum = 0.0f;
        for ( int k = 0; k < 7; ++k )
        {
            const Vector2 t = far.cross() + Vector2{ 0.0f, -0.9f + 0.3f * k };
            const Vector2 end = runAloneIce( launched( solvePlace( t, 1, even ), 1, 0 ), lake );
            most = std::max( most, Vector2Distance( end, t ) );
            sum += Vector2Distance( end, t );
            drift = std::max( drift, std::fabs( end.y - t.y ) );
        }
        // The swing's scale: three quarters of it reach the field's back line, the Daube about two thirds.
        const float daubeAt = swingForSpeed( std::sqrt( 2.0f * StockMu * Gravity * ( Reach - ReleaseAhead ) ) );
        float       inverse = 0.0f;
        for ( float p = 0.0f; p <= 1.0f; p += 0.05f )
            inverse = std::max( inverse, std::fabs( swingForSpeed( speedForSwing( p ) ) - p ) );
        std::printf(
            "Schuss %s; placed stocks miss %.3f m on even ice; the lake's ice: drift across %.2f m, off by %.2f m "
            "at most, %.2f m on average; the Daube at %.0f %% of the swing\n",
            knocked ? "clears the stock" : "FAILS", miss, drift, most, sum / 7.0f, daubeAt * 100.0f );
        v.fail( !knocked, "eisstock: a Schuss does not clear a stock off the Daube", 0.0f );
        v.fail( miss > 0.12f, "eisstock: a placed stock misses its spot on even ice (m)", miss );
        v.fail( drift < 0.03f || most > 1.2f, "eisstock: the ice's irregularities are not small but felt (m)", drift );
        v.fail( daubeAt < 0.55f || daubeAt > 0.72f || inverse > 0.002f, "eisstock: the swing's scale is off", daubeAt );
    }

    // Whole games, the computer against itself on the lake: six Kehren, every stock thrown, counted right.
    {
        IceS lake;
        lake.m_seed = eisstockVenues()[0].m_seed;
        lake.m_waves = eisstockVenues()[0].m_waves;
        lake.m_rough = lake.m_waves;
        // Three games: the best against the easy and against the best, both on the official count; and once more the
        // best against the easy on the classic one.
        for ( int pair = 0; pair < 3; ++pair )
        {
            const EisScoringE scoring = pair == 2 ? EisScoringE::CLASSIC : EisScoringE::OFFICIAL;
            const auto        t0 = std::chrono::steady_clock::now();
            const MatchS      m = playMatch( 2, pair == 1 ? 2 : 0, 31u + pair, lake, scoring );
            const float  ms = std::chrono::duration<float, std::milli>( std::chrono::steady_clock::now() - t0 ).count();
            int          sum = 0;
            bool         allThrown = true;
            for ( int k = 0; k < 6; ++k )
            {
                sum += m.m_points[k][0] + m.m_points[k][1];
                allThrown = allThrown && m.m_thrown[k][0] == 4 && m.m_thrown[k][1] == 4;
            }
            std::printf( "game %s (%s): %d Kehren %d:%d (", pair == 1 ? "best against best" : "best against easy",
                         scoring == EisScoringE::CLASSIC ? "classic" : "official", m.m_kehren, m.m_score[0], m.m_score[1] );
            for ( int k = 0; k < 6; ++k ) std::printf( "%s%d:%d", k ? " " : "", m.m_points[k][0], m.m_points[k][1] );
            std::printf(
                "), placed %d, Schuss %d, Daube moved %d, Daube back %d, nearest %.3f m, overlap %.4f m, %.0f ms\n",
                m.m_kinds[0], m.m_kinds[1], m.m_kinds[2], m.m_resets, m.m_nearest, m.m_overlap, ms );
            v.fail( m.m_kehren != 6, "eisstock: a game has not six Kehren", static_cast<float>( m.m_kehren ) );
            v.fail( !allThrown, "eisstock: not every stock was thrown in a Kehre", 0.0f );
            v.fail( !m.m_valid, "eisstock: a Kehre's points are not what the count gives (0 .. 4, or 0, 3, 5, 7, 9)", 0.0f );
            v.fail( sum != m.m_score[0] + m.m_score[1], "eisstock: the score and the Kehren differ",
                    static_cast<float>( sum ) );
            v.fail( m.m_score[0] + m.m_score[1] < 4, "eisstock: hardly any points in a whole game",
                    static_cast<float>( sum ) );
            v.fail( m.m_overlap > 0.01f, "eisstock: stocks rest inside each other (m)", m.m_overlap );
            v.fail( m.m_nearest > 0.5f, "eisstock: the computer never gets near the Daube (m)", m.m_nearest );
            v.fail( ms > 20000.0f, "eisstock: the computer's game takes too long (ms)", ms );
            if ( pair != 1 )
                v.fail( m.m_score[0] <= m.m_score[1], "eisstock: the best computer does not beat the easy one",
                        static_cast<float>( m.m_score[0] ) );
        }
    }

    // The venues, and the coarse human against the computer on every level (the Moar's first suggestion, the weight let go up
    // to 0.15 s off the mark), and one who does nothing useful.
    {
        const std::vector<EisVenueS> &venues = eisstockVenues();
        const int                     n = static_cast<int>( venues.size() );
        std::printf( "\nEisstock venues: %d\n", n );
        v.fail( n < 12, "eisstock: fewer than 12 venues", static_cast<float>( n ) );
        std::set<std::string> names, keys, resorts;
        int                   halls[4] = {}, targets = 0;
        for ( int i = 0; i < n; ++i )
        {
            const EisVenueS &e = venues[static_cast<size_t>( i )];
            if ( !names.insert( e.m_name ).second ) v.fail( true, std::string( "eisstock: venue name twice: " ) + e.m_name, static_cast<float>( i ) );
            if ( !keys.insert( e.m_key ).second ) v.fail( true, std::string( "eisstock: venue key twice: " ) + e.m_key, static_cast<float>( i ) );
            targets += e.m_target ? 1 : 0;
            if ( i < 3 ) continue;
            v.fail( e.m_hall < 0 || e.m_hall > 3, std::string( "eisstock: venue without a hall kind: " ) + e.m_name, static_cast<float>( i ) );
            v.fail( resortIndex( e.m_resort ) < 0, std::string( "eisstock: venue in an unknown resort: " ) + e.m_name, static_cast<float>( i ) );
            if ( !resorts.insert( e.m_resort ).second ) v.fail( true, std::string( "eisstock: two venues in one resort: " ) + e.m_resort, static_cast<float>( i ) );
            if ( e.m_hall >= 0 && e.m_hall < 4 ) ++halls[e.m_hall];
            v.fail( e.m_pace < 0.9f || e.m_pace > 1.1f || e.m_waves > 1.3f, std::string( "eisstock: ice out of range: " ) + e.m_name, e.m_pace );
        }
        std::printf( "  halls: %d old wood, %d club, %d open air; %d Zielschiessen places\n", halls[0], halls[2], halls[3], targets );
        v.fail( halls[0] + halls[1] + halls[2] < 2 || halls[3] < 6, "eisstock: not every kind of venue is there", static_cast<float>( n ) );
        // Every venue's ice: a placed stock is brought where it is aimed within the ice's own wander.
        for ( int i = 0; i < n; ++i )
        {
            const EisVenueS &e = venues[static_cast<size_t>( i )];
            IceS             ice;
            ice.m_seed = e.m_seed;
            ice.m_waves = e.m_waves;
            ice.m_rough = e.m_waves;
            ice.m_pace = e.m_pace;
            float miss = 0.0f;
            for ( Vector2 t : { far.cross() - Vector2{ 0.3f, 0.0f }, far.cross() + Vector2{ 1.5f, 0.8f } } )
                miss = std::max( miss, Vector2Distance( runAloneIce( launched( solvePlace( t, 1, ice ), 1, 0 ), ice ), t ) );
            v.fail( miss > 0.12f, std::string( "eisstock: a placed stock misses its spot on " ) + e.m_name + " (m)", miss );
        }
        const IceS lakeIce = [&]
        {
            IceS ice;
            ice.m_seed = venues[0].m_seed;
            ice.m_waves = venues[0].m_waves;
            ice.m_rough = venues[0].m_waves;
            return ice;
        }();
        // The computer's skill: its placed stocks (on even ice, aimed at the Daube's front) miss by more on the easier
        // levels.
        float spread[3] = {};
        {
            const FieldS  f = fieldFor( 1 );
            const Vector2 touch = f.cross() - Vector2{ StockR + DaubeR, 0.0f };
            const IceS    flat = [] { IceS i; i.m_waves = 0.0f; i.m_rough = 0.0f; return i; }();
            const ThrowS  plan = solvePlace( touch, 1, flat );
            Rng           rng( 4242 );
            for ( int level = 0; level < 3; ++level )
            {
                for ( int k = 0; k < 60; ++k )
                    spread[level] += Vector2Distance( runAloneIce( launched( withErrors( plan, level, rng ), 1, 0 ), flat ), touch ) / 60.0f;
            }
            std::printf( "  the computer's placed stocks miss by %.2f m (beginner), %.2f m (normal), %.2f m (pro)\n", spread[0], spread[1], spread[2] );
            v.fail( spread[0] < 0.6f || spread[1] < 0.3f || spread[0] < 1.5f * spread[1] || spread[1] < 1.5f * spread[2],
                    "eisstock: the computer is not clearly less exact on the easier levels (m)", spread[1] );
            v.fail( spread[2] > 0.35f, "eisstock: the pro computer is not exact (m)", spread[2] );
        }
        const int games = 16;
        float     shares[3] = {};
        for ( int level = 0; level < 3; ++level )
        {
            int wins = 0, ties = 0, idleWins = 0;
            float mine = 0.0f, theirs = 0.0f, idleMine = 0.0f, idleTheirs = 0.0f;
            for ( int g = 0; g < games; ++g )
            {
                const MatchS m = playHumanMatch( level, 91u + static_cast<unsigned>( g ) * 11u, lakeIce, EisScoringE::OFFICIAL, false, level == 0 );
                wins += m.m_score[0] > m.m_score[1] ? 1 : 0;
                ties += m.m_score[0] == m.m_score[1] ? 1 : 0;
                mine += static_cast<float>( m.m_score[0] );
                theirs += static_cast<float>( m.m_score[1] );
                if ( g < 4 )
                {
                    const MatchS z = playHumanMatch( level, 91u + static_cast<unsigned>( g ) * 11u, lakeIce, EisScoringE::OFFICIAL, true, level == 0 );
                    idleWins += z.m_score[0] > z.m_score[1] ? 1 : 0;
                    idleMine += static_cast<float>( z.m_score[0] );
                    idleTheirs += static_cast<float>( z.m_score[1] );
                }
            }
            const char *names3[3] = { "beginner", "normal", "pro" };
            std::printf( "  coarse human, %-8s: %2d of %2d won, %d drawn, %.1f : %.1f points a game;  doing nothing: %d of 4 won, %.1f : %.1f\n", names3[level],
                         wins, games, ties, mine / games, theirs / games, idleWins, idleMine / 4.0f, idleTheirs / 4.0f );
            const std::string tag = std::string( "eisstock: a coarse human on " ) + names3[level] + " ";
            const float       share = ( static_cast<float>( wins ) + 0.5f * static_cast<float>( ties ) ) / static_cast<float>( games );
            shares[level] = share;
            // The beginner's computer is beaten most of the time, the normal one often (not always), the pro is the
            // harder rival.
            if ( level == 0 ) v.fail( share < 0.70f, tag + "wins too few games (share)", share );
            if ( level == 1 ) v.fail( share < 0.45f || share > 0.95f, tag + "is not competitive (share of games won)", share );
            if ( level == 2 ) v.fail( share >= shares[1] || share > 0.6f, tag + "beats the pro as easily as the normal computer (share)", share );
            v.fail( idleWins > 0 || idleMine >= mine / games * 4.0f, tag + ": doing nothing does as well as playing", idleMine );
            // A sloppy player (letting go up to 0.3 s off) still has his chances on the beginner's and the normal level.
            if ( level < 2 )
            {
                float sloppy = 0.0f;
                for ( int g = 0; g < 12; ++g )
                {
                    const MatchS m = playHumanMatch( level, 57u + static_cast<unsigned>( g ) * 13u, lakeIce, EisScoringE::OFFICIAL, false, level == 0, 0.3f );
                    sloppy += ( m.m_score[0] > m.m_score[1] ? 1.0f : m.m_score[0] == m.m_score[1] ? 0.5f : 0.0f ) / 12.0f;
                }
                std::printf( "  sloppy human (0.3 s off), %-8s: %.0f %% of the games won\n", names3[level], sloppy * 100.0f );
                v.fail( sloppy < ( level == 0 ? 0.6f : 0.3f ), std::string( "eisstock: a sloppy human on " ) + names3[level] + " has no chance (share)", sloppy );
            }
        }
    }

    // The Zielschießen: rings by the steel ring's outline, the Zielstock's rule, the computer's four Durchgänge.
    {
        auto at = [&]( float d )
        {
            IceBodyS s;
            s.m_pos = far.cross() + Vector2{ 0.0f, d };
            return s;
        };
        const int r0 = ringPoints( far.cross(), at( 0.0f ) ), r1 = ringPoints( far.cross(), at( 0.23f ) );
        const int r2 = ringPoints( far.cross(), at( 0.5f ) ), r3 = ringPoints( far.cross(), at( 1.0f ) );
        const int r4 = ringPoints( far.cross(), at( 1.5f ) );
        // The Zielstock: not hit 0, hit and staying 2, both out 5, it out and the own stock staying 10.
        const ZielTaskS       knock = zielTask( 1, 0 );
        std::vector<IceBodyS> b = zielBodies( knock );
        IceBodyS              own;
        own.m_pos = far.cross();
        b.push_back( own );
        const int miss = zielPoints( knock, b );
        b[1].m_hit = true;
        const int stays = zielPoints( knock, b );
        b[1].m_pos.y = -FieldHalf - 0.5f;
        const int ten = zielPoints( knock, b );
        b.back().m_pos.x = far.m_x1 + 1.0f;
        const int  five = zielPoints( knock, b );
        const bool ok =
            r0 == 10 && r1 == 10 && r2 == 8 && r3 == 4 && r4 == 0 && miss == 0 && stays == 2 && ten == 10 && five == 5;
        std::printf( "Zielschiessen: rings %d %d %d %d %d, Zielstock %d %d %d %d: %s\n", r0, r1, r2, r3, r4, miss,
                     stays, ten, five, ok ? "ok" : "WRONG" );
        v.fail( !ok, "eisstock: the Zielschiessen's points are wrong", static_cast<float>( r1 ) );
        IceS lake;
        lake.m_seed = eisstockVenues()[2].m_seed;
        lake.m_waves = eisstockVenues()[2].m_waves;
        lake.m_rough = lake.m_waves;
        Rng rng( 77 );
        int rounds[2][4] = {};
        // The computer's field: its form scales the best level's errors (the difficulty picks the forms, the middle of
        // each range here); the coarse human (the task's throw, let go up to 0.15 s off the mark) on each difficulty.
        float forms[3] = {};
        for ( int d = 0; d < 3; ++d ) forms[d] = 0.5f * ( ZielForms[d][0] + ZielForms[d][1] );
        int         field[3] = {}, human[3] = {};
        Rng         hand( 515 );
        const float slips[3] = { 0.0f, 0.0015f, 0.003f };
        for ( int round = 0; round < 4; ++round )
            for ( int k = 0; k < 6; ++k )
            {
                const ZielTaskS task = zielTask( round, k );
                const ThrowS    plan = planZiel( task, lake );
                for ( int level : { 2, 0 } )
                {
                    std::vector<IceBodyS> bodies = zielBodies( task );
                    bodies.push_back( launched( level == 2 ? plan : withErrors( plan, 0, rng ), 1, 0 ) );
                    settleIce( bodies, lake, PhysicsStep );
                    rounds[level == 2 ? 0 : 1][round] += zielPoints( task, bodies );
                }
                for ( int f = 0; f < 3; ++f )
                    for ( int rep = 0; rep < 3; ++rep )
                    {
                        std::vector<IceBodyS> bodies = zielBodies( task );
                        bodies.push_back( launched( withErrors( plan, 2, rng, forms[f] ), 1, 0 ) );
                        settleIce( bodies, lake );
                        field[f] += zielPoints( task, bodies );
                        // The human's throw on that difficulty: the hold off by up to 0.15 s, snapped within the window.
                        const float tau = swingTau( f ), reach = cueWindow( f ).m_perfect * ( f == 0 ? 1.5f : 1.0f );
                        const float star = holdFor( swingForSpeed( plan.m_speed ), tau ), e = hand.range( -0.15f, 0.15f );
                        const float held = std::fabs( e ) <= reach ? star : ( star - e ) + ( e > 0.0f ? reach : -reach );
                        ThrowS      t = plan;
                        t.m_speed = speedForSwing( swingAt( std::max( held, 0.0f ), tau ) );
                        std::vector<IceBodyS> mine = zielBodies( task );
                        mine.push_back( launched( t, 1, 0, hand.normal() * slips[f] ) );
                        settleIce( mine, lake );
                        human[f] += zielPoints( task, mine );
                    }
            }
        std::printf( "Zielschiessen, the field and the coarse human (mean of three) on beginner: %d (form %.1f) / %d, normal: %d (form %.1f) / %d, "
                     "pro: %d (form %.2f) / %d\n",
                     field[0] / 3, forms[0], human[0] / 3, field[1] / 3, forms[1], human[1] / 3, field[2] / 3, forms[2], human[2] / 3 );
        v.fail( human[0] <= field[0] || human[1] <= field[1], "eisstock: a coarse human does not outshoot the beginner's or the normal field",
                static_cast<float>( human[1] - field[1] ) / 3.0f );
        v.fail( field[2] * 5 < human[2] * 4, "eisstock: the pro's Zielschiessen field is no rival for a coarse human", static_cast<float>( field[2] ) / 3.0f );
        const int best = rounds[0][0] + rounds[0][1] + rounds[0][2] + rounds[0][3];
        const int easy = rounds[1][0] + rounds[1][1] + rounds[1][2] + rounds[1][3];
        std::printf(
            "Zielschiessen of the computer: without errors %d (%d %d %d %d), the easy level %d (%d %d %d %d) of 240\n",
            best, rounds[0][0], rounds[0][1], rounds[0][2], rounds[0][3], easy, rounds[1][0], rounds[1][1],
            rounds[1][2], rounds[1][3] );
        v.fail( best < 130 || best > 240, "eisstock: the computer's Zielschiessen without errors is off",
                static_cast<float>( best ) );
        for ( int round = 0; round < 4; ++round )
            v.fail( rounds[0][round] < 20, "eisstock: the computer cannot do a Durchgang",
                    static_cast<float>( round + 1 ) );
        v.fail( easy > best, "eisstock: the easy computer shoots better than the best", static_cast<float>( easy ) );
    }
}

}   // namespace

const std::vector<EisVenueS> &eisstockVenues()
{
    constexpr int WOOD = static_cast<int>( HallKindE::OLD_WOOD ), CLUB = static_cast<int>( HallKindE::CLUB ),
                  OPEN = static_cast<int>( HallKindE::OPEN_AIR );
    // Never rename or reorder: the saved place is the number, the records follow the keys. The first three are the classic
    // places (the mountain lake, the village pond, the Zielschiessen), then the resorts' rinks and halls.
    static const std::vector<EisVenueS> venues = {
        { "Bergsee", "Mountain lake", "Natureis auf dem zugefrorenen See \xC2\xB7 Sonne",
          "natural ice on the frozen lake \xC2\xB7 sunshine", W_DAY, false, false, 1.0f, 11u, "bergsee" },
        { "Dorfweiher", "Village pond", "Lichterketten, H\xC3\xBCtte und Gl\xC3\xBChwein \xC2\xB7 Nacht",
          "fairy lights, a hut and mulled wine \xC2\xB7 night", W_NIGHT, true, false, 0.7f, 23u, "dorfweiher" },
        { "Zielschie\xC3\x9F"
          "en",
          "Target shooting", "Ringe und Zielstock am Bergsee \xC2\xB7 Sonne und Wolken",
          "rings and a Zielstock on the mountain lake \xC2\xB7 sun and clouds", W_CHANGING, false, true, 0.8f, 11u, "zielschiessen" },
        { "Dorfbahn Almrausch", "Almrausch village rink", "Natureis am Dorfrand \xC2\xB7 Sonne, Wiesen und Bauernh\xC3\xA4user",
          "natural ice at the edge of the village \xC2\xB7 sun, meadows and farmhouses", W_DAY, false, false, 0.9f, 31u,
          "dorfbahn_almrausch", "almrausch", OPEN, 0.45f, 0.99f },
        { "Moarbahn Kaltenmoos", "Coldmoss Moar rink", "Moos und Birken am Weiher \xC2\xB7 Schneefall",
          "moss and birches by the pond \xC2\xB7 snowfall", W_SNOW, false, false, 1.1f, 32u, "moarbahn_kaltenmoos", "kaltenmoos", OPEN, 0.35f, 0.96f },
        { "Weiher Les Sapins", "The Firs pond", "kleiner Weiher im Tannenwald \xC2\xB7 Sonne und Wolken",
          "a small pond in the fir wood \xC2\xB7 sun and clouds", W_CHANGING, false, false, 1.0f, 33u, "weiher_sapins", "les_sapins", OPEN, 0.3f, 0.98f },
        { "Stockhalle Torre Pallida", "Pale Tower stock hall", "Winterbahn in der Holzhalle \xC2\xB7 fast ebenes Eis",
          "a winter lane in a timber hall \xC2\xB7 almost even ice", W_DAY, false, false, 0.25f, 34u, "stockhalle_pallida", "torre_pallida", WOOD, 0.55f, 1.03f },
        { "Seebahn Koivuranta", "Birch Shore lake rink", "Morgenlicht auf dem See \xC2\xB7 sehr kalt, tr\xC3\xA4ges Eis",
          "morning light on the northern lake \xC2\xB7 very cold, sluggish ice", W_SUNRISE, false, false, 1.2f, 35u, "seebahn_koivuranta", "koivuranta", OPEN, 0.3f, 0.93f },
        { "Gl\xC3\xBChweinbahn Skaln\xC3\xA1 Hala", "Mulled wine rink Rocky Pasture", "Flutlicht, H\xC3\xBCtte und Gl\xC3\xBChwein \xC2\xB7 Nacht",
          "floodlights, a hut and mulled wine \xC2\xB7 night", W_NIGHT, false, false, 0.8f, 36u, "gluehweinbahn_skalna", "skalna_hala", OPEN, 0.6f, 0.99f, true },
        { "Fjordbahn Bl\xC3\xA5" "fjell", "Blue Fell fjord rink", "Eis am Fjordufer \xC2\xB7 klare Luft, leichte Wellen",
          "ice on the fjord shore \xC2\xB7 clear air, light ripples", W_DAY, false, false, 0.9f, 37u, "fjordbahn_blaafjell", "blaafjell", OPEN, 0.3f, 1.0f },
        { "Stockhalle Bukov\xC3\xBD H\xC5\x99" "eben", "Beech Ridge stock hall", "schlichte Halle, ein Eisfeld f\xC3\xBCr den Verein",
          "a plain hall, one lane for the club", W_DAY, false, false, 0.3f, 38u, "stockhalle_bukovy", "bukovy_hreben", CLUB, 0.3f, 1.02f },
        { "Weiher Zlata Dolina", "Golden Valley pond", "Abendsonne \xC3\xBC" "ber dem Dorfweiher",
          "evening sun over the village pond", W_SUNSET, false, false, 0.8f, 39u, "weiher_zlata", "zlata_dolina", OPEN, 0.4f, 0.98f, true },
        { "Zielschie\xC3\x9F" "en Val Marmotte", "Target shooting Marmot Valley", "Ringe und Zielstock in der alten Halle",
          "rings and a Zielstock in the old hall", W_DAY, false, true, 0.3f, 40u, "ziel_marmotte", "val_marmotte", WOOD, 0.5f, 1.02f },
        { "Gletscherbahn Gletschertal", "Glacier Valley rink", "Wolken und Sonne \xC3\xBC" "ber dem Gletschersee",
          "sun and clouds over the glacier lake", W_CHANGING, false, false, 1.0f, 41u, "gletscherbahn", "gletschertal", OPEN, 0.3f, 1.04f },
        { "Zielschie\xC3\x9F" "en Cima Rosada", "Target shooting Rose Peak", "Ringe und Zielstock im Abendrot",
          "rings and a Zielstock in the afterglow", W_SUNSET, false, true, 0.7f, 42u, "ziel_cima_rosada", "cima_rosada", OPEN, 0.4f, 0.99f },
    };
    return venues;
}

const SportInfoS &eisstockInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_EISSTOCK;
        i.m_nameDe = "Eisstockschie\xC3\x9F"
                     "en";
        i.m_nameEn = "Ice stock sport";
        i.m_placeDe = "Bewerb";
        i.m_placeEn = "Event";
        i.m_placeCount = eisstockInfoPlaces;
        i.m_placeName = eisstockInfoPlaceName;
        i.m_placeResort = eisstockInfoResort;
        i.m_tutorial = eisstockTutorial;
        i.m_placeLight = eisstockInfoLight;
        i.m_placeIndoor = eisstockInfoIndoor;
        i.m_make = eisstockInfoMake;
        i.m_info = eisstockInfoLine;
        i.m_help = eisstockInfoHelp;
        i.m_suite = "eisstock";
        i.m_check = eisstockCheck;
        return i;
    }();
    return info;
}

DrillTryS judgeWeightDrill( float error, float target )
{
    // The stock's centre touches the Daube's edge when it lies a stock's and a Daube's radius short of its middle:
    // within half a metre of that is perfect.
    DrillTryS t;
    t.m_value = std::fabs( error );
    t.m_perfect = std::fabs( error ) <= 0.5f;
    t.m_quality = clampf( 1.0f - std::fabs( error ) / 4.0f, 0.0f, 1.0f );
    const std::string where = std::string( "  \xC2\xB7  " ) + L( "Daube bei ", "Daube at " ) + number( target, 0 ) + " m";
    t.m_text = t.m_perfect ? std::string( L( "Am Daube  \xC2\xB7  ", "At the Daube  \xC2\xB7  " ) ) + number( std::fabs( error ), 1 ) + " m" + where
                           : number( std::fabs( error ), 1 ) + ( error < 0.0f ? L( " m zu kurz", " m short" ) : L( " m zu weit", " m too far" ) ) + where;
    return t;
}

DrillTryS Eisstock::simulateDrill( float factor )
{
    // A lone stock on the lake's ice, thrown straight with the weight a hold of the right time (times the factor) gives.
    const EisVenueS &spec = eisstockVenues()[0];
    IceS             ice;
    ice.m_seed = spec.m_seed;
    ice.m_waves = spec.m_waves;
    ice.m_rough = spec.m_waves;
    const float target = EisstockDrillAt[4];
    IceBodyS    daube = daubeOn( fieldFor( 1 ) );
    daube.m_pos = { target, 0.0f };
    const float touch = target - StockR - DaubeR;
    const float right = solvePlace( { touch, 0.0f }, 1, ice ).m_speed;
    const float tau = swingTau( 1 );
    ThrowS      t;
    t.m_aim = 0.0f;
    t.m_speed = speedForSwing( swingAt( holdFor( swingForSpeed( right ), tau ) * factor, tau ) );
    std::vector<IceBodyS> bodies = { daube, launched( t, 1, 0 ) };
    settleIce( bodies, ice );
    return judgeWeightDrill( bodies[1].m_pos.x - touch, target );
}

void Eisstock::updateDrill( bool press, float dt )
{
    // The summary waits for a press (the demo presses by itself); else a look at the verdict, then the next throw.
    if ( m_book.m_summary )
    {
        m_book.tick( dt );
        if ( ( press || ( m_demo && m_book.m_summaryTime > 5.0f ) ) && m_book.m_summaryTime > 0.8f )
        {
            m_book.restart();
            startKehre();
        }
        return;
    }
    if ( m_book.tick( dt ) ) startKehre();
}

Eisstock::Eisstock( SportContextS &c, int place )
{
    m_place = std::clamp( place, 0, static_cast<int>( eisstockVenues().size() ) - 1 );
    m_spec = eisstockVenues()[m_place];
    m_target = m_spec.m_target;
    m_drill = c.m_drill;
    if ( m_drill ) m_target = false;   // the drill is thrown on the team lane, whatever the place
    m_scoring = c.m_settings.m_eisScoring == static_cast<int>( EisScoringE::CLASSIC ) ? EisScoringE::CLASSIC : EisScoringE::OFFICIAL;
    m_audio = &c.m_audio;
    m_difficulty = std::clamp( c.m_settings.m_difficulty, 0, 2 );
    m_players = std::clamp( c.m_settings.m_players, 1, 2 );
    if ( m_drill ) m_players = 1;
    m_demo = c.m_launch.m_demo;
    m_closeup = c.m_launch.m_closeup;
    m_event = c.m_event;
    m_female = c.m_settings.m_female;
    m_ice.m_seed = m_spec.m_seed;
    m_ice.m_waves = m_spec.m_waves;
    m_ice.m_rough = m_spec.m_waves;
    m_ice.m_pace = m_spec.m_pace;
    const int weather = weatherOf( c, m_spec.m_light );
    if ( m_spec.m_hall >= 0 )
    {
        // A hall or the resort's lake round the lane: the lane's middle is the rink's.
        HallSpecS spec;
        spec.m_kind = static_cast<HallKindE>( m_spec.m_hall );
        spec.m_rinkKind = RinkKindE::EISSTOCK;
        spec.m_rink = rinkOf( RinkKindE::EISSTOCK );
        spec.m_rink.m_centre = { 0.5f * ( NearSill + FarSill ), 0.0f };
        spec.m_name = L( m_spec.m_name, m_spec.m_nameEn );
        spec.m_seed = m_spec.m_seed;
        spec.m_resort = resortIndex( m_spec.m_resort );
        spec.m_boards = false;   // the lane has its own sills and banks
        spec.m_iceMesh = false;
        spec.m_fill = m_spec.m_fill;
        spec.m_night = weather == W_NIGHT;
        spec.m_quality = std::clamp( c.m_settings.m_graphics, 0, 2 );
        m_hall = std::make_unique<IceHall>();
        m_hall->build( spec );
        m_light = m_hall->light( m_hall->indoor() ? -1 : weather );
        m_zone = m_hall->lampZone();
    }
    else
        m_light = lightPreset( weather );
    if ( m_light.m_night > 0.5f && m_spec.m_village )
    {
        // No floodlights at the pond: warm, softer light from the hut's side and the fairy lights.
        m_light.m_sunDir = { 0.35f, 0.55f, -0.75f };
        m_light.m_sunColor = { 0.80f, 0.70f, 0.56f };
    }
    // The demo plays the same game each time (its pictures can be compared); a game of the players varies.
    m_rng.reseed( m_demo ? 9173u + m_place : static_cast<unsigned>( GetTime() * 1000.0 ) + 9173u );
    if ( c.m_weatherSeed ) m_rng.reseed( c.m_weatherSeed + m_place );   // a day's challenge: the same field
    buildGear();
    buildScene();
    newGame();
}

Eisstock::~Eisstock()
{
    for ( Mesh *m : { &m_ground, &m_iceMesh, &m_iceRest, &m_paint, &m_props, &m_lamps, &m_trees, &m_stockBase,
                      &m_stockCap, &m_stockMark, &m_daube, &m_cap } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_fans.unload();
    if ( m_audio )
    {
        m_audio->setStone( 0.0f );
        m_audio->setSweep( 0.0f );
    }
}

void Eisstock::newGame()
{
    m_score[0] = m_score[1] = 0;
    m_tens = m_award = 0;
    for ( auto &k : m_kehrePoints ) k[0] = k[1] = 0;
    m_kehre = 0;
    m_attempt = 0;
    m_counted = false;
    m_record = false;
    m_lastPoints = -1;
    m_aimOf[0] = m_aimOf[1] = 0.0f;
    // The people: the player's own body first in the own team, mixed teams.
    for ( int t = 0; t < 2; ++t )
        for ( int k = 0; k < 4; ++k )
        {
            EisPersonS &p = m_people[t][k];
            p.m_team = m_target ? ( t == 1 ? 2 : std::min( k, 1 ) ) : t;
            p.m_slot = k;
            p.m_body = t == 0 ? ( k % 2 == 0 ? ( m_female ? 1 : 0 ) : ( m_female ? 0 : 1 ) ) : ( k + 1 ) % 2;
            p.m_shown = !m_target || ( t == 0 && k < m_players ) || ( t == 1 && k == 0 );
            p.m_cheer = 0.0f;
        }
    if ( m_target )
    {
        // The players, then the computer's field: invented athletes, their form by the difficulty.
        m_field.clear();
        for ( int h = 0; h < m_players; ++h )
        {
            ShooterS s;
            s.m_name = m_demo ? std::string( "Computer" ) : Race::humanName( h, m_players );
            s.m_human = h;
            m_field.push_back( s );
        }
        const std::vector<AthleteS> rivals =
            pickAthletes( m_female, 5, static_cast<unsigned>( m_rng.below( 100000 ) ) );
        for ( const AthleteS &a : rivals )
        {
            ShooterS s;
            s.m_name = a.m_name;
            s.m_nation = a.m_nation;
            s.m_form = m_rng.range( ZielForms[m_difficulty][0], ZielForms[m_difficulty][1] );
            m_field.push_back( s );
        }
        m_shooter = 0;
        m_task = zielTask( 0, 0 );
        m_taskPlanned = false;
    }
    startKehre();
}

void Eisstock::startKehre()
{
    m_resetDaube = false;
    m_deadNow = 0;
    if ( m_target )
    {
        m_dir = 1;
        m_task = zielTask( m_kehre, m_attempt );
        m_bodies = zielBodies( m_task );
        beginThrow();
        return;
    }
    // The Kehren go to and fro: the odd ones to the far field, the even ones back; the Anspiel changes too.
    m_dir = m_kehre % 2 == 0 ? 1 : -1;
    m_bodies = { daubeOn( field() ) };
    if ( m_drill )
    {
        // The Daube where this try asks the stock to stop.
        m_dir = 1;
        m_drillAt = EisstockDrillAt[m_book.m_series.count() % DrillTries];
        m_bodies[0].m_pos = { m_drillAt, 0.0f };
    }
    m_thrown[0] = m_thrown[1] = 0;
    m_lastTeam = -1;
    m_lie = KehreS{};
    for ( auto &team : m_people )
        for ( EisPersonS &p : team ) p.m_speed = 0.0f;
    m_cut = true;
    m_snapAll = true;
    beginThrow();
}

int Eisstock::humanUp() const
{
    if ( m_demo ) return -1;
    if ( m_target ) return m_field[m_shooter].m_human;
    if ( m_players > 1 ) return m_team;
    return m_team == 0 ? 0 : -1;
}

bool Eisstock::computerThrows() const
{
    return humanUp() < 0;
}

EisPersonS &Eisstock::thrower()
{
    return m_people[std::clamp( m_throwerTeam, 0, 1 )][std::clamp( m_throwerSlot, 0, 3 )];
}

std::string Eisstock::teamName( int team ) const
{
    if ( m_players > 1 ) return Race::humanName( team, 2 );
    if ( team == 0 ) return Race::humanName( 0, 1 );
    if ( m_place < 3 ) return Clubs[m_place];
    // The new places: the local club ("EC" for Eisclub or "ESV" for the sports club in turns), after its resort.
    const ResortS &r = resortByKey( m_spec.m_resort );
    return std::string( m_place % 2 ? "EC " : "ESV " ) + L( r.m_nameDe.c_str(), r.m_nameEn.c_str() );
}

void Eisstock::beginThrow()
{
    m_phase = PhaseE::AIM;
    m_phaseTime = 0.0f;
    m_swing = SwingE::READY;
    m_swingTime = 0.0f;
    m_swingP = 0.0f;
    m_arm = 0.1f;
    m_armed = false;
    m_current = -1;
    m_path.clear();
    m_cut = true;
    const FieldS f = field();
    if ( m_target )
    {
        m_team = std::clamp( m_field[m_shooter].m_human, 0, 1 );
        m_throwerTeam = 0;
        m_throwerSlot = m_team;
    }
    else
    {
        m_team = std::max( 0, nextTeam( m_bodies, f, m_thrown, m_lastTeam, m_kehre % 2 ) );
        m_throwerTeam = m_team;
        m_throwerSlot = std::clamp( m_thrown[m_team], 0, 3 );
    }
    if ( computerThrows() )
    {
        if ( m_target )
        {
            if ( !m_taskPlanned ) m_taskPlan = planZiel( m_task, m_ice );
            m_taskPlanned = true;
            m_plan.m_throw = withErrors( m_taskPlan, 2, m_rng, 0.8f );
            m_plan.m_kind = m_task.m_kind == ZielE::RINGS ? 0 : 1;
            m_plan.m_target = m_task.m_stock ? m_task.m_stockAt : m_task.m_rings;
        }
        else if ( m_drill )
        {
            // The demo of the weight drill: the weight that stops a stock at the Daube, with the best level's errors.
            const Vector2 touch = { m_drillAt - StockR - DaubeR, 0.0f };
            m_plan.m_throw = withErrors( solvePlace( touch, 1, m_ice ), 2, m_rng );
            m_plan.m_kind = 0;
            m_plan.m_target = touch;
        }
        else
        {
            // The look ahead (a few dozen throws played out: 15 to 200 ms, the more stocks lie, the longer) would stall
            // the picture: it runs on a worker thread with copies of the ice, the plan is taken while the thrower
            // settles (planReady()).
            m_planLevel = m_demo && m_team == 0 ? 2 : m_difficulty;
            m_planning = std::async( std::launch::async,
                                     [bodies = m_bodies, f, dir = m_dir, team = m_team, a = m_thrown[0],
                                      b = m_thrown[1], level = m_planLevel, ice = m_ice]()
                                     {
                                         const int counts[2] = { a, b };
                                         return planSearch( bodies, f, dir, team, counts, level, ice );
                                     } );
            return;
        }
        m_holdFor = holdFor( swingForSpeed( m_plan.m_throw.m_speed ), swingTau( m_difficulty ) );
    }
    else
    {
        // The player: the Moar's suggestions (the best throw of each kind), the line snapped to the one chosen; the weight
        // drill has none, the Zielschiessen one (the task's best throw).
        m_aim.m_aim = m_aimOf[std::clamp( humanUp(), 0, 1 )];
        m_options.clear();
        m_option = 0;
        m_cueVerdict = CueVerdictE::NONE;
        if ( m_target )
        {
            if ( !m_taskPlanned ) m_taskPlan = planZiel( m_task, m_ice );
            m_taskPlanned = true;
            PlanS p;
            p.m_throw = m_taskPlan;
            p.m_kind = m_task.m_kind == ZielE::RINGS ? 0 : 1;
            p.m_target = m_task.m_stock ? m_task.m_stockAt : m_task.m_rings;
            m_options.push_back( p );
            m_aim.m_aim = p.m_throw.m_aim;
        }
        else if ( !m_drill )
            m_optionsPlanning = std::async( std::launch::async,
                                            [bodies = m_bodies, f, dir = m_dir, team = m_team, a = m_thrown[0], b = m_thrown[1],
                                             ice = m_ice]()
                                            {
                                                const int counts[2] = { a, b };
                                                return rankPlans( bodies, f, dir, team, counts, 1, ice );
                                            } );
    }
}

bool Eisstock::optionsReady()
{
    if ( !m_optionsPlanning.valid() ) return true;
    if ( m_optionsPlanning.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return false;
    const std::vector<PlanS> ranked = m_optionsPlanning.get();
    // The best of all first, then the best of each kind (placed, a Schuss, the Daube moved), then a second placed stock.
    m_options.clear();
    m_option = 0;
    auto has = [&]( const PlanS &c )
    {
        for ( const PlanS &o : m_options )
            if ( o.m_kind == c.m_kind && Vector2Distance( o.m_target, c.m_target ) < 0.2f ) return true;
        return false;
    };
    m_options.push_back( ranked.front() );
    const size_t most = m_difficulty == 2 ? 5 : 4;
    for ( int kind : { 0, 1, 2, 0, 0 } )
    {
        if ( m_options.size() >= most ) break;
        for ( const PlanS &c : ranked )
            if ( c.m_kind == kind && !has( c ) && c.m_value > ranked.front().m_value - 1.0f )
            {
                m_options.push_back( c );
                break;
            }
    }
    m_aim.m_aim = m_options[0].m_throw.m_aim;
    return true;
}

float Eisstock::optionSwing() const
{
    return m_options.empty() ? 0.0f : swingForSpeed( m_options[static_cast<size_t>( m_option )].m_throw.m_speed );
}

float Eisstock::optionHold() const
{
    return holdFor( optionSwing(), swingTau( m_difficulty ) );
}

bool Eisstock::planReady()
{
    if ( !m_planning.valid() ) return true;
    if ( m_planning.wait_for( std::chrono::seconds( 0 ) ) != std::future_status::ready ) return false;
    m_plan = m_planning.get();
    m_plan.m_throw = withErrors( m_plan.m_throw, m_planLevel, m_rng );
    m_holdFor = holdFor( swingForSpeed( m_plan.m_throw.m_speed ), swingTau( m_difficulty ) );
    TraceLog( LOG_INFO, "EISSTOCK: %s plans a %s at %.2f %.2f, speed %.2f m/s", teamName( m_team ).c_str(),
              m_plan.m_kind == 0   ? "placed stock"
              : m_plan.m_kind == 1 ? "Schuss"
                                   : "push on the Daube",
              m_plan.m_target.x, m_plan.m_target.y, m_plan.m_throw.m_speed );
    return true;
}

void Eisstock::release()
{
    const bool cpu = computerThrows();
    ThrowS     t = cpu ? m_plan.m_throw : m_aim;
    float      slip = 0.0f;
    if ( !cpu )
    {
        // The player's weight is the backswing; the line slips a little on the harder levels.
        t.m_speed = speedForSwing( m_swingP );
        m_aimOf[std::clamp( humanUp(), 0, 1 )] = m_aim.m_aim;
        const float slips[3] = { 0.0f, 0.0015f, 0.003f };
        slip = m_rng.normal() * slips[m_difficulty];
        rumble( 0.1f, 0.3f, 0.12f );
    }
    IceBodyS s = launched( t, m_dir, m_team, slip );
    s.m_player = m_throwerSlot;
    s.m_yaw = m_dir > 0 ? 0.0f : Pi;   // the grip's bend points the way it goes
    m_bodies.push_back( s );
    m_current = static_cast<int>( m_bodies.size() ) - 1;
    commentary().go( GoE::QUIET );   // the brass band only between the Kehren
    const Vector2 held = { m_inHand.m12, m_inHand.m14 };
    m_releaseShift =
        Vector2Length( held - m_bodies[m_current].m_pos ) < 1.5f ? held - m_bodies[m_current].m_pos : Vector2{};
    m_phase = PhaseE::TRAVEL;
    m_phaseTime = 0.0f;
    m_accum = 0.0f;
    chips( onIce( m_bodies[m_current].m_pos, 0.02f ), 10, 1.2f );
    TraceLog( LOG_INFO, "EISSTOCK: at %.1f s %s throws: line %+.2f m, swing %.0f %%, %.2f m/s", m_clock,
              teamName( m_team ).c_str(), t.m_aim, m_swingP * 100.0f, Vector2Length( m_bodies[m_current].m_vel ) );
}

void Eisstock::settled()
{
    for ( IceBodyS &b : m_bodies ) b.m_vel = { 0.0f, 0.0f };
    m_phase = PhaseE::SETTLE;
    m_phaseTime = 0.0f;
    if ( m_drill )
    {
        // The stock against where it would touch the Daube; the Daube may have been pushed on by a long one.
        const DrillTryS t = judgeWeightDrill( m_bodies[m_current].m_pos.x - ( m_drillAt - StockR - DaubeR ), m_drillAt );
        m_book.add( t );
        if ( t.m_perfect )
        {
            m_cheer = 1.0f;
            rumble( 0.0f, 0.4f, 0.12f );
        }
        return;
    }
    if ( m_target )
    {
        const int pts = zielPoints( m_task, m_bodies );
        ShooterS &s = m_field[m_shooter];
        s.m_rounds[m_kehre] += pts;
        s.m_total += pts;
        m_lastPoints = pts;
        if ( pts >= 10 && s.m_human >= 0 && ++m_tens >= 3 ) m_award |= 2;
        if ( pts >= 8 )
        {
            m_cheer = 1.0f;
            m_people[0][std::clamp( s.m_human, 0, 1 )].m_cheer = 1.0f;
            if ( s.m_human >= 0 ) commentary().react( ReactE::ES_GOOD, 0.6f );
        }
        TraceLog( LOG_INFO, "EISSTOCK: Durchgang %d Versuch %d: %s %d points", m_kehre + 1, m_attempt + 1,
                  s.m_name.c_str(), pts );
        return;
    }
    const FieldS f = field();
    int          dead = 0;
    for ( const IceBodyS &b : m_bodies ) dead += b.m_dead ? 1 : 0;
    m_resetDaube = tidyField( m_bodies, f );
    m_deadNow = -dead;
    for ( const IceBodyS &b : m_bodies ) m_deadNow += b.m_dead ? 1 : 0;
    const int before = m_lie.m_team;
    m_lie = countKehre( m_bodies, f );
    ++m_thrown[m_team];
    m_lastTeam = m_team;
    // The team that has the best stock now (or knocked the other's away) is glad.
    const bool mine = m_lie.m_team == m_team;
    if ( mine && ( before != m_team || m_lie.m_best[m_team] < 0.15f ) )
    {
        for ( EisPersonS &p : m_people[m_team] ) p.m_cheer = 1.0f;
        m_cheer = std::max( m_cheer, before != m_team && before >= 0 ? 0.9f : 0.6f );
    }
    const IceBodyS &s = m_bodies[m_current];
    // The commentator on the stock (the players' more often than the computer's): stocks knocked away, right at
    // the Daube, the best stock now, out of the field.
    const float chance = humanUp() >= 0 ? 0.7f : 0.35f, gap = gapTo( s, m_bodies[0] );
    if ( m_deadNow > 0 )
        commentary().react( ReactE::ES_HIT, chance );
    else if ( !s.m_dead && gap < 0.25f )
        commentary().react( ReactE::ES_DAUBE, chance );
    else if ( mine && before != m_team && before >= 0 )
        commentary().react( ReactE::ES_LIES, chance * 0.8f );
    else if ( s.m_dead )
        commentary().react( ReactE::ES_LONG, chance * 0.6f );
    TraceLog( LOG_INFO, "EISSTOCK: Kehre %d stock %d (%s) at %.2f %.2f%s, %.2f m from the Daube; best: %s", m_kehre + 1,
              m_thrown[0] + m_thrown[1], teamName( m_team ).c_str(), s.m_pos.x, s.m_pos.y, s.m_dead ? " (dead)" : "",
              gapTo( s, m_bodies[0] ), m_lie.m_team >= 0 ? teamName( m_lie.m_team ).c_str() : "nobody" );
}

void Eisstock::afterSettle()
{
    if ( m_target )
    {
        // The other player shoots the same attempt; then the computer's field; then the next attempt.
        if ( !m_demo && m_shooter + 1 < m_players )
        {
            ++m_shooter;
            m_bodies = zielBodies( m_task );
            beginThrow();
            return;
        }
        rivalsShoot();
        m_shooter = 0;
        if ( ++m_attempt >= 6 )
        {
            m_phase = PhaseE::COUNT;
            m_phaseTime = 0.0f;
            commentary().between( true );
            return;
        }
        m_task = zielTask( m_kehre, m_attempt );
        m_taskPlanned = false;
        m_bodies = zielBodies( m_task );
        beginThrow();
        return;
    }
    const FieldS f = field();
    if ( nextTeam( m_bodies, f, m_thrown, m_lastTeam, m_kehre % 2 ) >= 0 )
    {
        beginThrow();
        return;
    }
    // The Kehre is over: count it.
    m_count = countKehre( m_bodies, f );
    if ( m_count.m_team == 0 && m_count.m_stocks >= 4 ) m_award |= 1;   // all four stocks nearer than the other's best
    if ( m_count.m_team >= 0 )
    {
        m_kehrePoints[m_kehre][m_count.m_team] = m_count.m_points;
        m_score[m_count.m_team] += m_count.m_points;
        m_cheer = 1.0f;
        for ( EisPersonS &p : m_people[m_count.m_team] ) p.m_cheer = 1.0f;
    }
    m_phase = PhaseE::COUNT;
    m_phaseTime = 0.0f;
    // The announcer: the Kehre and its points; the commentator: decided.
    commentary().end( m_kehre + 1, true, m_count.m_team >= 0 ? m_count.m_points : 0 );
    commentary().react( ReactE::ES_KEHRE, 0.5f );
    commentary().between( true );
    TraceLog( LOG_INFO, "EISSTOCK: at %.1f s Kehre %d: %s %d, score %d:%d", m_clock, m_kehre + 1,
              m_count.m_team >= 0 ? teamName( m_count.m_team ).c_str() : "nobody", m_count.m_points, m_score[0],
              m_score[1] );
}

void Eisstock::afterCount()
{
    m_attempt = 0;
    if ( ++m_kehre >= ( m_target ? 4 : 6 ) )
    {
        m_kehre = m_target ? 3 : 5;
        m_phase = PhaseE::OVER;
        m_phaseTime = 0.0f;
        m_cheer = 1.0f;
        m_cut = true;
        return;
    }
    if ( m_target ) m_taskPlanned = false;
    startKehre();
}

void Eisstock::rivalsShoot()
{
    if ( !m_taskPlanned ) m_taskPlan = planZiel( m_task, m_ice );
    m_taskPlanned = true;
    for ( ShooterS &s : m_field )
    {
        if ( s.m_human >= 0 ) continue;
        std::vector<IceBodyS> b = zielBodies( m_task );
        b.push_back( launched( withErrors( m_taskPlan, 2, m_rng, s.m_form ), 1, 0 ) );
        settleIce( b, m_ice );
        const int pts = zielPoints( m_task, b );
        s.m_rounds[m_kehre] += pts;
        s.m_total += pts;
    }
}

std::vector<int> Eisstock::standings() const
{
    std::vector<int> order( m_field.size() );
    for ( size_t i = 0; i < order.size(); ++i ) order[i] = static_cast<int>( i );
    // IER 531: the points, then the fourth Durchgang, the third, the second.
    std::stable_sort( order.begin(), order.end(),
                      [&]( int a, int b )
                      {
                          const ShooterS &x = m_field[a], &y = m_field[b];
                          if ( x.m_total != y.m_total ) return x.m_total > y.m_total;
                          for ( int r = 3; r >= 1; --r )
                              if ( x.m_rounds[r] != y.m_rounds[r] ) return x.m_rounds[r] > y.m_rounds[r];
                          return false;
                      } );
    return order;
}

void Eisstock::gameOver( SportContextS &c )
{
    if ( m_counted ) return;
    m_counted = true;
    c.m_audio.cowbells( 4.0f );
    if ( m_demo ) return;
    if ( m_target )
    {
        // The record: the best total of a player.
        for ( const ShooterS &s : m_field )
        {
            if ( s.m_human < 0 ) continue;
            RecordS &rec = c.m_settings.record( "eisstock", recordKey( m_place, 0 ) );
            if ( s.m_total > rec.m_points )
            {
                rec.m_points = static_cast<float>( s.m_total );
                m_record = true;
                steamScore( "eisstock:" + recordKey( m_place, 0 ), s.m_total, false );
            }
        }
        c.m_settings.count( "eisstock:target" );
        return;
    }
    if ( m_players > 1 ) return;
    c.m_settings.count( "eisstock:games" );
    if ( m_score[0] > m_score[1] ) c.m_settings.count( "eisstock:wins" );
    for ( const auto &k : m_kehrePoints )
        if ( k[0] == kehreMax( m_scoring ) ) c.m_settings.count( "eisstock:nines" );
    RecordS &rec = c.m_settings.record( "eisstock", recordKey( m_place, static_cast<int>( m_scoring ) ) );
    if ( m_score[0] > rec.m_points )
    {
        rec.m_points = static_cast<float>( m_score[0] );
        m_record = true;
        steamScore( "eisstock:" + recordKey( m_place, static_cast<int>( m_scoring ) ), m_score[0], false );
    }
}

void Eisstock::frame( SportContextS &c, const InputS &in, float dt )
{



    m_clock += dt;
    m_phaseTime += dt;
    // The achievements the throws earned (the count and the shots have no settings at hand).
    if ( m_award != 0 )
    {
        if ( ( m_award & 1 ) != 0 ) unlockAchievement( c.m_settings, "EISSTOCK_FULL" );
        if ( ( m_award & 2 ) != 0 ) unlockAchievement( c.m_settings, "EISSTOCK_TEN" );
        m_award = 0;
    }
    if ( in.m_back )
    {
        m_done = true;
        return;
    }
    const bool           cpu = computerThrows();
    const bool           press = in.m_jump.m_action || in.m_accept;
    std::vector<IceHitS> hits;
    m_fast = 1.0f;
    m_cueAge += dt;
    m_assisted = assist( c, AssistE::SECOND );
    if ( m_tutPending )
    {
        tutorialEvent( c, m_tutPending );
        m_tutPending = nullptr;
    }

    switch ( m_phase )
    {
    case PhaseE::AIM:
        if ( cpu )
        {
            // The Moar shows the line, the thrower takes it (once the plan is there: a few frames at most).
            if ( !planReady() ) break;
            m_aim.m_aim = approach( m_aim.m_aim, m_plan.m_throw.m_aim, 3.5f, dt );
            if ( m_phaseTime > ( m_demo ? 1.0f : 1.6f ) )
            {
                m_phase = PhaseE::SWING;
                m_phaseTime = 0.0f;
                m_swing = SwingE::BACK;
                m_swingTime = 0.0f;
            }
            break;
        }
        // The Moar's suggestions: left and right choose between them (the line snaps to the one chosen; the drill throws
        // straight, the Zielschiessen has its task's one).
        if ( !m_drill )
        {
            if ( !optionsReady() ) break;
            if ( m_options.size() > 1 && ( in.m_left || in.m_right ) )
            {
                const int n = static_cast<int>( m_options.size() );
                m_option = ( m_option + ( in.m_right ? 1 : n - 1 ) ) % n;
                tutorialEvent( c, "pick" );
            }
            m_aim.m_aim = approach( m_aim.m_aim, m_options[static_cast<size_t>( m_option )].m_throw.m_aim, 7.0f, dt );
        }
        if ( in.m_jump.m_action )
        {
            tutorialEvent( c, "pick" );
            m_armed = true;
            m_phase = PhaseE::SWING;
            m_phaseTime = 0.0f;
            m_swing = SwingE::BACK;
            m_swingTime = 0.0f;
        }
        break;
    case PhaseE::SWING: break;
    case PhaseE::TRAVEL:
    {
        m_fast = m_demo ? 2.2f : cpu ? ( in.m_hold ? 6.0f : 1.9f ) : ( in.m_hold && m_phaseTime > 0.8f ? 4.0f : 1.4f );
        if ( m_closeup && m_phaseTime < 2.0f ) m_fast = 1.0f;
        m_accum += dt * m_fast;
        int guard = 0;
        while ( m_accum >= PhysicsStep && guard++ < 2400 )
        {
            stepIce( m_bodies, m_ice, PhysicsStep, &hits );
            m_accum -= PhysicsStep;
        }
        if ( !anyMoving( m_bodies ) || m_phaseTime > 40.0f ) settled();
        break;
    }
    case PhaseE::SETTLE:
        if ( m_drill )
        {
            updateDrill( press, dt );
            break;
        }
        if ( m_phaseTime > ( m_demo ? 1.4f : cpu ? 2.0f : 2.8f ) || ( press && m_phaseTime > 0.4f ) ) afterSettle();
        break;
    case PhaseE::COUNT:
        if ( m_phaseTime > ( m_demo ? 3.5f : 7.0f ) || ( press && m_phaseTime > 1.0f ) )
        {
            afterCount();
            if ( m_phase == PhaseE::OVER ) gameOver( c );
        }
        break;
    case PhaseE::OVER:
        if ( press && m_phaseTime > 1.5f )
        {
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newGame();
        }
        if ( m_demo && m_phaseTime > 5.0f )
        {
            // The demo goes on by itself: a new game, or in a series (the games, a party evening) on to its standings.
            if ( m_event )
            {
                m_eventOver = true;
                m_done = true;
            }
            else
                newGame();
        }
        break;
    }
    if ( m_phase != PhaseE::COUNT && m_phase != PhaseE::OVER ) updateSwing( in, dt, cpu );

    // "Erste Schritte": the moments of a player's throw, told a frame after they happened (a step that has just appeared
    // does not take the event of the same frame).
    if ( m_phase != m_tutPhase )
    {
        m_tutPhase = m_phase;
        if ( !cpu || m_phase == PhaseE::SETTLE )
            switch ( m_phase )
            {
            case PhaseE::AIM: m_tutPending = "aim"; break;
            case PhaseE::SWING: m_tutPending = "swing"; break;
            case PhaseE::TRAVEL: m_tutPending = "travel"; break;
            case PhaseE::SETTLE: m_tutPending = "settle"; break;
            default: break;
            }
    }

    // The easy level's help: the path a lone stock would take on this line, with the weight the swing has now.
    m_path.clear();
    if ( !cpu && m_difficulty == 0 && ( m_phase == PhaseE::AIM || m_phase == PhaseE::SWING ) &&
         m_swing != SwingE::FOLLOW )
    {
        ThrowS t = m_aim;
        t.m_speed = m_phase == PhaseE::AIM ? std::sqrt( 2.0f * StockMu * Gravity * ( ( m_drill ? m_drillAt : Reach ) - ReleaseAhead ) )
                                           : speedForSwing( m_swingP );
        runAloneIce( launched( t, m_dir, 0 ), m_ice, &m_path );
    }

    // Sound and the crowd: the stocks rumble over the ice, steel clacks on steel, the rubber Daube thuds.
    float fastest = 0.0f;
    for ( const IceBodyS &b : m_bodies )
        if ( !b.m_dead ) fastest = std::max( fastest, Vector2Length( b.m_vel ) );
    c.m_audio.setStone( clampf( fastest / 7.0f, 0.0f, 1.0f ) * 0.75f );
    c.m_audio.setSweep( 0.0f );
    float strongest = 0.0f;
    bool  daube = false;
    for ( const IceHitS &h : hits )
    {
        if ( h.m_b < 0 )
        {
            c.m_audio.thump( clampf( h.m_strength / 6.0f, 0.1f, 0.6f ) );
            continue;
        }
        if ( h.m_strength > strongest )
        {
            strongest = h.m_strength;
            daube = m_bodies[h.m_a].m_team < 0 || m_bodies[h.m_b].m_team < 0;
        }
        const Vector2 at = ( m_bodies[h.m_a].m_pos + m_bodies[h.m_b].m_pos ) * 0.5f;
        if ( h.m_strength > 0.8f )
            chips( onIce( at, 0.04f ), static_cast<int>( std::min( 4.0f + h.m_strength * 3.0f, 24.0f ) ),
                   0.4f + 0.25f * h.m_strength );
    }
    if ( strongest > 0.05f )
    {
        c.m_audio.clack( clampf( strongest / ( daube ? 9.0f : 5.0f ), 0.05f, 1.0f ) );
        if ( daube && strongest > 1.5f && !m_target ) commentary().react( ReactE::ES_DAUBEMOVE, 0.5f );
        if ( !m_demo && humanUp() >= 0 ) rumble( 0.2f + 0.5f * clampf( strongest / 6.0f, 0.0f, 1.0f ), 0.5f, 0.2f );
        if ( strongest > 4.0f ) m_cheer = std::max( m_cheer, 0.8f );
    }
    m_cheer = std::max( 0.0f, m_cheer - 0.3f * dt );
    if ( m_hall ) m_hall->update( c.m_figure, m_cheer, m_cam.position, dt );
    c.m_audio.setCrowd( m_spec.m_village ? 0.4f : 0.25f, m_cheer );
    c.m_audio.setWind( m_spec.m_village ? 0.05f : 0.12f, 0.2f );
    c.m_audio.setSkis( 0.0f, 1.0f );

    // The chips fall.
    for ( size_t i = 0; i < m_chips.size(); )
    {
        m_chipLife[i] -= dt;
        m_chipVel[i].y -= Gravity * dt;
        m_chips[i] = m_chips[i] + m_chipVel[i] * dt;
        if ( m_chipLife[i] <= 0.0f || m_chips[i].y < 0.0f )
        {
            m_chips[i] = m_chips.back();
            m_chipVel[i] = m_chipVel.back();
            m_chipLife[i] = m_chipLife.back();
            m_chips.pop_back();
            m_chipVel.pop_back();
            m_chipLife.pop_back();
        }
        else
            ++i;
    }
    if ( m_releaseShift.x != 0.0f || m_releaseShift.y != 0.0f )
        m_releaseShift = Vector2Length( m_releaseShift ) < 0.002f ? Vector2{} : m_releaseShift * std::exp( -dt * 9.0f );

    updatePeople( c.m_figure, dt );
    updateCamera( dt );
    m_fans.update( c.m_figure, m_cheer, m_cam.position, dt );
    m_snowfall.update( m_cam.position, m_light.m_snow, { 0.2f, 0.0f, 0.1f }, dt );
}

std::string Eisstock::guide( const SportContextS &c ) const
{
    if ( m_demo || computerThrows() ) return "";
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    switch ( m_phase )
    {
    case PhaseE::AIM:
        if ( m_target )
            return act + L( " halten: ausholen \xE2\x80\x93 loslassen, wenn sich der Ring schlie\xC3\x9Ft", " held: swing back \xE2\x80\x93 let go as the ring closes" );
        return std::string( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) +
               L( " links/rechts: einen Wurf des Moars w\xC3\xA4hlen \xE2\x80\x93 dann ", " left/right: choose a throw of the Moar \xE2\x80\x93 then " ) +
               act + L( " halten, der Arm holt aus", " held, the arm swings back" );
    case PhaseE::SWING:
        if ( m_swing == SwingE::BACK )
            return L( "Loslassen, wenn sich der Ring um die Taste schlie\xC3\x9Ft: dann steht der Schwung auf der wei\xC3\x9F" "en Marke",
                      "Let go as the ring round the button closes: then the swing is on the white tick" );
        return "";
    case PhaseE::TRAVEL:
        return L( "Der Stock gleitet von allein \xE2\x80\x93 kleine Wellen im Natureis lenken ihn ein wenig ab",
                  "The stock slides on its own \xE2\x80\x93 small waves in the natural ice push it aside a little" );
    case PhaseE::SETTLE:
        if ( m_target )
            return L( "Gewertet wird der innerste Ring, den der Stahlring des Stocks erreicht",
                      "The innermost ring the stock's steel ring reaches counts" );
        if ( m_scoring == EisScoringE::OFFICIAL )
            return L( "Jeder Stock, der n\xC3\xA4her an der Daube liegt als der beste der anderen, z\xC3\xA4hlt einen Punkt (h\xC3\xB6" "chstens vier)",
                      "Every stock nearer the Daube than the others' best counts a point (four at most)" );
        return L(
            "3 Punkte f\xC3\xBCr den besten Stock an der Daube, 2 f\xC3\xBCr jeden weiteren, "
            "der besser liegt als der beste der anderen",
            "3 points for the best stock at the Daube, 2 for every further one nearer than the others' best" );
    default: return "";
    }
}

float Eisstock::guideTimeScale() const
{
    // The backswing slower while the guide explains it.
    return m_phase == PhaseE::SWING && m_swing == SwingE::BACK && !computerThrows() ? 0.6f : 1.0f;
}

PodiumS Eisstock::podium() const
{
    PodiumS p;
    if ( m_target )
    {
        const std::vector<int> order = standings();
        for ( int k = 0; k < 3 && k < static_cast<int>( order.size() ); ++k )
        {
            const ShooterS &s = m_field[order[k]];
            p.m_name[k] = s.m_name;
            p.m_nation[k] = s.m_nation;
            p.m_human[k] = s.m_human;
            p.m_count = k + 1;
        }
        return p;
    }
    // The points; equal points: the Kehren won; equal still: a draw, nobody on top.
    int won[2] = {};
    for ( const auto &k : m_kehrePoints )
        for ( int t = 0; t < 2; ++t ) won[t] += k[t] > 0 ? 1 : 0;
    const int lead = m_score[0] != m_score[1] ? ( m_score[0] > m_score[1] ? 0 : 1 )
                     : won[0] != won[1]       ? ( won[0] > won[1] ? 0 : 1 )
                                              : -1;
    if ( lead < 0 ) return p;
    for ( int k = 0; k < 2; ++k )
    {
        const int t = k == 0 ? lead : 1 - lead;
        p.m_name[k] = teamName( t );
        p.m_human[k] = t == 0 || m_players > 1 ? t : -1;
    }
    p.m_count = 2;
    return p;
}

int Eisstock::humanPlace( int human ) const
{
    if ( m_target )
    {
        const std::vector<int> order = standings();
        for ( size_t k = 0; k < order.size(); ++k )
            if ( m_field[order[k]].m_human == human ) return static_cast<int>( k ) + 1;
        return 0;
    }
    const PodiumS p = podium();
    if ( p.m_count == 0 ) return 1;   // a draw: both first
    return p.m_human[0] == human ? 1 : 2;
}

}   // namespace coldgold
