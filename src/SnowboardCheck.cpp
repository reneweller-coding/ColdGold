/**
 * @file SnowboardCheck.cpp
 * @brief The snowboard checks (--sim --check --suite snowboard): the tricks and the judges, the turn in the air, every
 *        venue with a coarse human (a rider whose presses and releases are off the beat by up to 0.12 s and who only plays
 *        at the moments the screen shows), the computer rider, the competition's rule, and that doing nothing scores badly.
 * @author Rene Weller
 */
#include "BigAir.h"
#include "BigAirInternal.h"
#include "Halfpipe.h"

#include <cstdio>

namespace coldgold
{

namespace
{

/**
 * @param[in,out] v     the verdict
 * @param[in]     what  a name for the lines
 */
void checkTricksAndJudges( VerdictS &v )
{
    // The trick's table: harder tricks are worth more, the family counts, a flip's turns are whole.
    BoardTrickS a, b;
    a.m_degrees = 360;
    b.m_degrees = 1080;
    v.fail( trickDifficulty( b ) <= trickDifficulty( a ) + 8.0f, "snowboard: a 1080 is not worth much more than a 360", trickDifficulty( b ) );
    b = a;
    b.m_family = BoardFamilyE::CORK;
    v.fail( trickDifficulty( b ) <= trickDifficulty( a ), "snowboard: a cork is not harder than a spin", trickDifficulty( b ) );
    v.fail( trickDifficulty( BoardTrickS{ BoardFamilyE::SPIN, 1, 1620, GrabE::MELON } ) > 40.0f, "snowboard: difficulty over 40", 0.0f );
    BoardTrickS flip;
    flip.m_family = BoardFamilyE::FLIP;
    flip.m_degrees = 360;
    v.fail( trickName( flip, false, false ) != "Backflip", "snowboard: a back flip is not called Backflip", 0.0f );
    flip.m_dir = -1;
    v.fail( trickName( flip, false, false ) != "Frontflip", "snowboard: a front flip is not called Frontflip", 0.0f );
    a.m_dir = 1;
    v.fail( trickName( a, false, false ) != "Frontside 360" || trickName( a, true, false ) != "Backside 360", "snowboard: front and back side by stance", 0.0f );
    std::printf( "  tricks: 360 %.1f, 720 %.1f, 1080 %.1f, 540 cork %.1f, double back flip %.1f\n", trickDifficulty( BoardTrickS{ BoardFamilyE::SPIN, 1, 360, GrabE::MELON } ),
                 trickDifficulty( BoardTrickS{ BoardFamilyE::SPIN, 1, 720, GrabE::MELON } ), trickDifficulty( BoardTrickS{ BoardFamilyE::SPIN, 1, 1080, GrabE::MELON } ),
                 trickDifficulty( BoardTrickS{ BoardFamilyE::CORK, 1, 540, GrabE::MELON } ), trickDifficulty( BoardTrickS{ BoardFamilyE::FLIP, 1, 720, GrabE::MELON } ) );

    // The judges: the highest and the lowest of five struck, the mean of the middle three.
    Rng         rng( 5 );
    const float parts[4] = { 30.0f, 24.0f, 15.0f, 7.0f };
    const BoardScoreS s = scoreJudges( parts, rng );
    float             mid = 0.0f;
    for ( int j = 0; j < 5; ++j )
        if ( j != s.m_high && j != s.m_low ) mid += s.m_judge[j] / 3.0f;
    std::printf( "  judges %.1f %.1f %.1f %.1f %.1f -> %.1f (struck %d and %d)\n", s.m_judge[0], s.m_judge[1], s.m_judge[2], s.m_judge[3], s.m_judge[4], s.m_points,
                 s.m_high + 1, s.m_low + 1 );
    v.fail( std::fabs( mid - s.m_points ) > 0.1f, "snowboard: the judges' mean is not the middle three's", s.m_points );
    v.fail( s.m_judge[s.m_high] < s.m_judge[s.m_low], "snowboard: struck the wrong marks", 0.0f );
    BoardRunS clean;
    clean.m_called.m_degrees = clean.m_done.m_degrees = 720;
    clean.m_land = 1.0f, clean.m_pop = 1.0f, clean.m_grab = 0.8f, clean.m_height = 7.0f, clean.m_landed = true;
    BoardRunS fall = clean;
    fall.m_fall = true, fall.m_spinErr = 80.0f, fall.m_landed = false, fall.m_land = 0.3f;
    Rng       r1( 9 ), r2( 9 );
    const float good = judgeRun( clean, 8.5f, r1 ).m_points, bad = judgeRun( fall, 8.5f, r2 ).m_points;
    std::printf( "  a clean 720 with a grab: %.1f, a fall: %.1f\n", good, bad );
    v.fail( good < 70.0f || good > 95.0f, "snowboard: a clean 720 scores out of range", good );
    v.fail( bad > 36.0f, "snowboard: a fall scores too much", bad );
    BoardRunS big = clean;
    big.m_called.m_degrees = big.m_done.m_degrees = 1260;
    Rng r3( 9 );
    v.fail( judgeRun( big, 8.5f, r3 ).m_points <= good + 4.0f, "snowboard: a bigger trick does not score more", 0.0f );
}

/**
 * @brief The turn in the air: held, it climbs and eases off at the target; let go, it coasts a little.
 * @param[in,out] v  the verdict
 */
void checkSpin( VerdictS &v )
{
    for ( int diff = 0; diff < 3; ++diff )
    {
        // The counter shows what the turn would be if the button were let go now: letting go there lands on the target.
        SpinS s;
        float t = 0.0f;
        while ( s.m_rot + s.m_rate / SpinReleaseDecay < 720.0f && t < 6.0f )
        {
            spinStep( s, true, 720.0f, BoardFamilyE::SPIN, diff, 1.0f / 240.0f );
            t += 1.0f / 240.0f;
        }
        const float at = t;
        for ( int i = 0; i < 480; ++i ) spinStep( s, false, 720.0f, BoardFamilyE::SPIN, diff, 1.0f / 240.0f );
        // ... and 0.12 s late, whatever the level.
        SpinS late;
        for ( int i = 0; i < static_cast<int>( ( at + 0.12f ) * 240.0f ); ++i ) spinStep( late, true, 720.0f, BoardFamilyE::SPIN, diff, 1.0f / 240.0f );
        for ( int i = 0; i < 480; ++i ) spinStep( late, false, 720.0f, BoardFamilyE::SPIN, diff, 1.0f / 240.0f );
        std::printf( "  spin 720, level %d: counter reaches it after %.2f s, let go there %.1f, 0.12 s late %.1f degrees\n", diff, at, s.m_rot, late.m_rot );
        v.fail( std::fabs( s.m_rot - 720.0f ) > 8.0f, "snowboard: letting go at the counter does not land on the turn", s.m_rot );
        v.fail( at < 1.2f || at > 2.6f, "snowboard: a 720 takes the wrong time", at );
        v.fail( diff == 0 && std::fabs( late.m_rot - 720.0f ) > 36.0f, "snowboard: a beginner's late release is too far off", late.m_rot );
        v.fail( diff == 1 && std::fabs( late.m_rot - 720.0f ) > 50.0f, "snowboard: a late release is too far off", late.m_rot );
    }
}

/**
 * @brief The event's rule: the best two runs in different directions.
 * @param[in,out] v  the verdict
 */
void checkEventRule( VerdictS &v )
{
    BoardEvent e;
    const std::vector<BoardRoundS> rounds = { { "Quali", "Quali", 3, 2, 0 }, { "Finale", "Final", 3, 2, 12 } };
    e.start( rounds, 20, 1, false, 1, 4u,
             []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
             { return computerBoardRun( a, round, attempt, rng, what, dir, false ); } );
    e.humanScored( 80.0f, "a", 0 );
    e.humanScored( 85.0f, "b", 0 );
    e.humanScored( 60.0f, "c", 1 );
    const int me = e.athleteOf( 0 );
    std::printf( "  runs 80 (left), 85 (left), 60 (right): counted %.1f + %.1f = %.1f\n", e.counted( me, 0, 0 ), e.counted( me, 0, 1 ), e.total( me, 0 ) );
    v.fail( std::fabs( e.total( me, 0 ) - 145.0f ) > 0.01f, "snowboard: the best two in different directions are not 85 and 60", e.total( me, 0 ) );
}

/**
 * @brief One human at a level against the field: three runs, the places.
 * @param[in]  venue   the venue
 * @param[in]  diff    the difficulty
 * @param[in]  human   the hands
 * @param[in]  degrees the turns of his three runs
 * @param[in]  seed    luck
 * @param[out] landed  how many of his runs stood
 * @return his place among twenty after the qualification
 */
int humanPlace( int venue, int diff, const BoardHumanS &human, const int degrees[3], unsigned seed, int &landed )
{
    BoardEvent                     e;
    const std::vector<BoardRoundS> rounds = { { "Quali", "Quali", 3, 2, 0 }, { "Finale", "Final", 3, 2, 12 } };
    e.start( rounds, 20, 1, false, diff, seed,
             []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
             { return computerBoardRun( a, round, attempt, rng, what, dir, false ); } );
    Rng rng( seed * 3u + 1u );
    landed = 0;
    for ( int k = 0; k < 3; ++k )
    {
        BoardTrickS t;
        t.m_degrees = degrees[k];
        t.m_dir = k % 2 == 0 ? 1 : -1;
        t.m_grab = static_cast<GrabE>( k );
        const BoardRunS r = BigAir::simulate( venue, t, human, diff, diff == 0, seed * 17u + static_cast<unsigned>( k ) );
        const BoardScoreS sc = judgeRun( r, BigAirAmplitudeReach, rng );
        landed += r.m_landed ? 1 : 0;
        e.humanScored( sc.m_points, trickName( r.m_done, false ), trickDirection( r.m_done ) );
    }
    return e.place( 0 );
}

}   // namespace

void checkBigAir( VerdictS &v )
{
    std::printf( "\nSnowboard big air\n" );
    checkTricksAndJudges( v );
    checkSpin( v );
    checkEventRule( v );

    // Every venue: the kicker's numbers, a coarse human at the beginner's and the normal level, doing nothing.
    int night = 0;
    v.fail( bigAirPlaces() < 12, "big air: fewer than twelve venues", static_cast<float>( bigAirPlaces() ) );
    int   landedBeginner = 0, tried = 0, landedNormal = 0;
    float placeSum = 0.0f, idleSum = 0.0f, goodSum = 0.0f;
    for ( int i = 0; i < bigAirPlaces(); ++i )
    {
        const BigAirVenueS &ve = bigAirVenues()[static_cast<size_t>( i )];
        v.fail( resortIndex( ve.m_resort ) < 0, std::string( "big air: unknown resort in " ) + ve.m_name, 0.0f );
        if ( ve.m_style != BigAirStyleE::MOUNTAIN && ve.m_light == W_NIGHT ) ++night;
        float landing = 0, deck = 0, air = 0;
        BigAir::landingZone( i, landing, deck, air );
        const float lip = BigAir::lipSpeed( i );
        std::printf( "  %-17s lip %.1f m/s, flight %.2f s, comes down at x %.1f (the hill begins at %.1f, %.0f m long)\n", ve.m_name, lip, air, landing, deck, ve.m_landLen );
        v.fail( std::fabs( lip - ve.m_speed ) > 0.6f, std::string( "big air: the in-run does not give the speed: " ) + ve.m_name, lip );
        v.fail( air < 2.8f || air > 4.4f, std::string( "big air: the flight's time is out of range: " ) + ve.m_name, air );
        v.fail( landing < deck + 0.15f * ve.m_landLen || landing > deck + 0.70f * ve.m_landLen, std::string( "big air: a good jump does not land on the hill: " ) + ve.m_name,
                landing - deck );
        // The coarse human: off the beat by up to 0.12 s.
        BoardHumanS human;
        human.m_err = 0.12f;
        for ( int diff = 0; diff < 2; ++diff )
            for ( int k = 0; k < 4; ++k )
            {
                BoardTrickS t;
                t.m_degrees = diff == 0 ? 540 : 720;
                t.m_dir = k % 2 == 0 ? 1 : -1;
                const BoardRunS r = BigAir::simulate( i, t, human, diff, diff == 0, 100u + static_cast<unsigned>( i * 13 + k + diff * 5 ) );
                ( diff == 0 ? landedBeginner : landedNormal ) += r.m_landed ? 1 : 0;
                tried += diff == 0 ? 1 : 0;
            }
        // The places: the human with 540, 720 and 720 (normal) or 360, 540, 540 (beginner), and one that does nothing.
        const int normalTricks[3] = { 540, 720, 720 };
        int       landed = 0;
        const int place = humanPlace( i, 1, human, normalTricks, 40u + static_cast<unsigned>( i ), landed );
        BoardHumanS idle;
        idle.m_idle = true;
        int       idleLanded = 0;
        const int idlePlace = humanPlace( i, 1, idle, normalTricks, 40u + static_cast<unsigned>( i ), idleLanded );
        placeSum += static_cast<float>( place );
        idleSum += static_cast<float>( idlePlace );
        goodSum += static_cast<float>( landed );
        std::printf( "    normal: place %2d of 20 (%d of 3 landed); doing nothing: place %2d\n", place, landed, idlePlace );
        v.fail( idlePlace < 15, std::string( "big air: doing nothing places too well: " ) + ve.m_name, static_cast<float>( idlePlace ) );
        v.fail( place > 17 || place < 2, std::string( "big air: a coarse human is not mid-field on normal: " ) + ve.m_name, static_cast<float>( place ) );
    }
    std::printf( "  coarse human: beginner landed %d of %d, normal landed %d of %d; mean place %.1f, doing nothing %.1f\n", landedBeginner, tried, landedNormal, tried,
                 placeSum / static_cast<float>( bigAirPlaces() ), idleSum / static_cast<float>( bigAirPlaces() ) );
    v.fail( night < 3, "big air: fewer than three scaffold venues at night", static_cast<float>( night ) );
    v.fail( landedBeginner < tried * 95 / 100, "big air: the beginner's coarse human does not land nearly everything", static_cast<float>( landedBeginner ) );
    v.fail( landedNormal < tried * 80 / 100, "big air: the normal coarse human lands too few", static_cast<float>( landedNormal ) );
    v.fail( placeSum / static_cast<float>( bigAirPlaces() ) < 5.0f || placeSum / static_cast<float>( bigAirPlaces() ) > 14.0f, "big air: the coarse human's mean place is not mid-field",
            placeSum / static_cast<float>( bigAirPlaces() ) );
    // The computer rider (the demo's hands) on every venue.
    int demoLanded = 0, demoTried = 0;
    for ( int i = 0; i < bigAirPlaces(); ++i )
        for ( int k = 0; k < 3; ++k )
        {
            BoardTrickS t;
            t.m_degrees = k == 0 ? 540 : k == 1 ? 720 : 900;
            t.m_dir = k % 2 == 0 ? 1 : -1;
            BoardHumanS demo;
            demo.m_err = 0.035f;
            const BoardRunS r = BigAir::simulate( i, t, demo, 1, false, 500u + static_cast<unsigned>( i * 3 + k ) );
            ++demoTried;
            demoLanded += r.m_landed ? 1 : 0;
            v.fail( !r.m_landed, std::string( "big air: the computer fell on " ) + bigAirVenues()[static_cast<size_t>( i )].m_name, r.m_spinErr );
        }
    std::printf( "  the computer rider landed %d of %d\n", demoLanded, demoTried );
}

namespace
{

/**
 * @brief A human's qualification in a pipe: two runs against the field.
 * @param[in]  venue  the pipe
 * @param[in]  diff   the difficulty
 * @param[in]  human  the hands
 * @param[in]  seed   luck
 * @param[out] runs   the two runs
 * @return his place among twenty
 */
int pipePlace( int venue, int diff, const BoardHumanS &human, unsigned seed, PipeRunS runs[2] )
{
    BoardEvent                     e;
    const std::vector<BoardRoundS> rounds = { { "Quali", "Quali", 2, 1, 0 }, { "Finale", "Final", 3, 1, 12 } };
    e.start( rounds, 20, 1, false, diff, seed,
             []( const BoardAthleteS &a, int round, int attempt, Rng &rng, std::string &what, int &dir )
             { return computerBoardRun( a, round, attempt, rng, what, dir, true ); } );
    for ( int k = 0; k < 2; ++k )
    {
        runs[k] = Halfpipe::simulate( venue, Halfpipe::defaultPlan( diff, pipeVenues()[static_cast<size_t>( venue )].m_hits ), human, diff, diff == 0, seed * 11u + static_cast<unsigned>( k ) );
        e.humanScored( runs[k].m_score.m_points, "run", 0 );
    }
    return e.place( 0 );
}

}   // namespace

void checkHalfpipe( VerdictS &v )
{
    std::printf( "\nSnowboard halfpipe\n" );
    v.fail( pipePlaces() < 12, "halfpipe: fewer than twelve pipes", static_cast<float>( pipePlaces() ) );
    int   night = 0, day = 0, snowy = 0, sunset = 0;
    int   hitsMade = 0, hitsWanted = 0, landedBeginner = 0, tryBeginner = 0, landedNormal = 0, tryNormal = 0;
    float placeSum = 0.0f, idleSum = 0.0f;
    for ( int i = 0; i < pipePlaces(); ++i )
    {
        const PipeVenueS &ve = pipeVenues()[static_cast<size_t>( i )];
        v.fail( resortIndex( ve.m_resort ) < 0, std::string( "halfpipe: unknown resort in " ) + ve.m_name, 0.0f );
        v.fail( ve.wall() < 5.5f || ve.wall() > 7.5f, std::string( "halfpipe: the wall is out of range: " ) + ve.m_name, ve.wall() );
        v.fail( ve.m_length < 140.0f || ve.m_length > 200.0f, std::string( "halfpipe: the length is out of range: " ) + ve.m_name, ve.m_length );
        night += ve.m_light == W_NIGHT, day += ve.m_light == W_DAY, snowy += ve.m_light == W_SNOW, sunset += ve.m_light == W_SUNSET;
        BoardHumanS human;
        human.m_err = 0.12f;
        PipeRunS runs[2];
        const int place = pipePlace( i, 1, human, 70u + static_cast<unsigned>( i ), runs );
        BoardHumanS idle;
        idle.m_idle = true;
        PipeRunS    idleRuns[2];
        const int   idlePlace = pipePlace( i, 1, idle, 70u + static_cast<unsigned>( i ), idleRuns );
        BoardHumanS beginner = human;
        const PipeRunS b = Halfpipe::simulate( i, Halfpipe::defaultPlan( 0, ve.m_hits ), beginner, 0, true, 300u + static_cast<unsigned>( i ) );
        const PipeRunS n = Halfpipe::simulate( i, Halfpipe::defaultPlan( 1, ve.m_hits ), human, 1, false, 400u + static_cast<unsigned>( i ) );
        const PipeRunS demo = Halfpipe::simulate( i, Halfpipe::defaultPlan( 1, ve.m_hits ), BoardHumanS{ 0.03f, false, true, true }, 1, false, 500u + static_cast<unsigned>( i ) );
        int            demoLanded = 0;
        for ( const BoardRunS &h : demo.m_hits ) demoLanded += h.m_landed ? 1 : 0;
        for ( const BoardRunS &h : b.m_hits ) landedBeginner += h.m_landed ? 1 : 0;
        for ( const BoardRunS &h : n.m_hits ) landedNormal += h.m_landed ? 1 : 0;
        hitsMade += static_cast<int>( n.m_hits.size() ) + static_cast<int>( b.m_hits.size() );
        hitsWanted += 2 * ve.m_hits;
        tryBeginner += ve.m_hits;
        tryNormal += ve.m_hits;
        placeSum += static_cast<float>( place );
        idleSum += static_cast<float>( idlePlace );
        std::printf( "  %-13s %3.0f m wall %.1f m: beginner %zu hits %.1f pts, normal %zu hits (top %.1f m) %.1f pts -> place %2d; nothing: %.1f pts, place %2d; computer %zu hits %.1f pts\n",
                     ve.m_name, ve.m_length, ve.wall(), b.m_hits.size(), b.m_score.m_points, n.m_hits.size(), n.m_maxHeight, n.m_score.m_points, place, idleRuns[0].m_score.m_points,
                     idlePlace, demo.m_hits.size(), demo.m_score.m_points );
        v.fail( static_cast<int>( b.m_hits.size() ) < ve.m_hits || b.m_fell, std::string( "halfpipe: the beginner's coarse human does not finish his run: " ) + ve.m_name, static_cast<float>( b.m_hits.size() ) );
        v.fail( static_cast<int>( n.m_hits.size() ) < ve.m_hits - 1, std::string( "halfpipe: the normal coarse human gets too few hits: " ) + ve.m_name, static_cast<float>( n.m_hits.size() ) );
        v.fail( static_cast<int>( demo.m_hits.size() ) < ve.m_hits || demo.m_fell || demoLanded < ve.m_hits, std::string( "halfpipe: the computer rider does not land every hit: " ) + ve.m_name,
                static_cast<float>( demoLanded ) );
        v.fail( idlePlace < 14, std::string( "halfpipe: doing nothing places too well: " ) + ve.m_name, static_cast<float>( idlePlace ) );
        v.fail( n.m_maxHeight < 2.5f || n.m_maxHeight > 9.0f, std::string( "halfpipe: the airs' height is out of range: " ) + ve.m_name, n.m_maxHeight );
    }
    std::printf( "  coarse human: mean place %.1f, doing nothing %.1f; beginner landed %d of %d, normal %d of %d; %d day, %d night, %d snowfall, %d sunset pipes\n",
                 placeSum / static_cast<float>( pipePlaces() ), idleSum / static_cast<float>( pipePlaces() ), landedBeginner, tryBeginner, landedNormal, tryNormal, day, night, snowy, sunset );
    ( void )hitsMade;
    ( void )hitsWanted;
    v.fail( placeSum / static_cast<float>( pipePlaces() ) < 5.0f || placeSum / static_cast<float>( pipePlaces() ) > 15.0f, "halfpipe: the coarse human's mean place is not mid-field",
            placeSum / static_cast<float>( pipePlaces() ) );
    v.fail( landedNormal < tryNormal * 80 / 100, "halfpipe: the normal coarse human lands too few", static_cast<float>( landedNormal ) );
    v.fail( day < 3 || night < 3 || snowy < 2 || sunset < 2, "halfpipe: the pipes lack day, night, snow or sunset", 0.0f );
    // Pumping pays: perfect pumps give higher airs than none (the coarse human's errors apart).
    BoardHumanS exact;
    exact.m_err = 0.01f;
    BoardHumanS noPump;
    noPump.m_err = 0.01f;
    const PipeRunS withPump = Halfpipe::simulate( 0, Halfpipe::defaultPlan( 1, 6 ), exact, 1, false, 9u );
    BoardHumanS idleHuman;
    idleHuman.m_idle = true;
    const PipeRunS withoutPump = Halfpipe::simulate( 0, Halfpipe::defaultPlan( 1, 6 ), idleHuman, 1, false, 9u );
    std::printf( "  hits' heights pumped on the beat:" );
    for ( const BoardRunS &h : withPump.m_hits ) std::printf( " %.1f", h.m_height );
    std::printf( "  | not pumping:" );
    for ( const BoardRunS &h : withoutPump.m_hits ) std::printf( " %.1f", h.m_height );
    std::printf( " m\n" );
    v.fail( withPump.m_maxHeight < withoutPump.m_maxHeight + 0.8f, "halfpipe: pumping on the beat does not give higher airs", withPump.m_maxHeight - withoutPump.m_maxHeight );
}

}   // namespace coldgold
