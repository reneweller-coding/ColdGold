/**
 * @file XcSprintCheck.cpp
 * @brief The cross-country sprint's "Erste Schritte" and its checks (--sim --check --suite biathlon): the courses and their
 *        resorts, the loops (bends, snow, banners), the field's numbers, the draft, and a simulated coarse human through the
 *        whole tournament - one who pushes where the ring closes, 0.12 s off at the worst, never a fine stick angle - who must
 *        finish every course on the beginner's and the normal difficulty and land mid-field in the prologue, while one who does
 *        nothing does clearly worse.
 * @author Rene Weller
 */
#include "XcSprint.h"

#include "AlpineVenue.h"
#include "Resort.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>

namespace coldgold
{

const TutorialS *xcSprintTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Langlauf-Sprint";
        tut.m_nameEn = "First steps: cross-country sprint";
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
        step( "Willkommen zum Sprint! Du startest mit f\xC3\xBCnf anderen auf den letzten 420 Metern. {action}: los.",
              "Welcome to the sprint! You start with five others on the last 420 metres. {action}: go.", "race_ready", "go", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Laufen wie im Biathlon: {left} und {right} im Wechsel, wenn sich der Ring schlie\xC3\x9Ft.",
              "Skiing as in biathlon: {left} and {right} in turn as the ring closes.", "skiing", "stroke_ok", TutInputE::NONE, 0.5f, 0.0f );
        step( "Hinter einem L\xC3\xA4ufer sitzt du im Windschatten: weniger Luftwiderstand, du sparst Kraft. Bleib dort, solange du willst.",
              "Right behind a skier you sit in the draft: less drag, you save strength. Stay there as long as you like.", "draft", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Im Windschatten schlie\xC3\x9Ft sich ein zweiter Ring. {action}, wenn er sich schlie\xC3\x9Ft: du schie\xC3\x9Ft an dem L\xC3\xA4ufer vorbei. Zu fr\xC3\xBC" "h oder zu sp\xC3\xA4t stolperst du, ohne Taste bleibst du hinten.",
              "A second ring closes in the draft. {action} as it closes: you slingshot past the skier. Too early or too late you stumble, no tap keeps you behind.", "draft",
              "overtake", TutInputE::NONE, 0.4f, 0.0f );
        step( "Am Ziel: {action}, wenn sich der Ring an der Linie schlie\xC3\x9Ft. Der Ausfallschritt gewinnt Hundertstel \xE2\x80\x93 und die entscheiden das Foto.",
              "At the finish: {action} as the ring closes at the line. The lunge gains hundredths \xE2\x80\x93 and they decide the photo finish.", "lunge_near", "lunge",
              TutInputE::NONE, 0.35f, 0.0f );
        step( "Geschafft! Im Spiel kommen vorher die Qualifikation gegen die Uhr und die K.-o.-Runden bis zum Finale.",
              "Done! In the game the prologue against the clock and the knock-out heats up to the final come first.", "finish", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

namespace
{

/** @brief Looks for loop seeds that can be skied (COLDGOLD_SEED_SEARCH set). */
void searchSeeds()
{
    if ( !std::getenv( "COLDGOLD_SEED_SEARCH" ) ) return;
    for ( size_t i = 0; i < sprintCourses().size(); ++i )
    {
        SprintCourseS spec = sprintCourses()[i];
        for ( unsigned k = 0; k < 400; ++k )
        {
            spec.m_seed = sprintCourses()[i].m_seed + k;
            const SprintRunS r = XcSprint::simulate( spec, 1.0f, true );
            if ( r.m_snowAbove <= 0.0f && r.m_minRadius >= 13.0f && r.m_crossing >= 2.0f && r.m_maxGrade <= 0.19f && r.m_climb >= 4.0f &&
                 std::fabs( r.m_length - spec.m_length ) < 4.0f )
            {
                std::printf( "SEED %s %u (radius %.1f, climb %.1f, length %.0f)\n", spec.m_name, spec.m_seed, r.m_minRadius, r.m_climb, r.m_length );
                break;
            }
        }
    }
}

}   // namespace

void checkXcSprint( VerdictS &v )
{
    std::printf( "\n=== Cross-country sprint ===\n" );
    searchSeeds();
    const std::vector<SprintCourseS> &courses = sprintCourses();
    const int                         n = static_cast<int>( courses.size() );
    v.fail( n < 12, "sprint: fewer than twelve courses", static_cast<float>( n ) );
    std::set<std::string> names, resorts;
    std::set<int>         shapes;
    int                   night = 0, snowFog = 0;
    for ( int i = 0; i < n; ++i )
    {
        const SprintCourseS &c = courses[static_cast<size_t>( i )];
        v.fail( !names.insert( c.m_name ).second, std::string( c.m_name ) + ": the name is twice", static_cast<float>( i ) );
        const ResortS *r = alpineResort( c.m_resort );
        v.fail( !r, std::string( c.m_name ) + ": no resort of the pool", static_cast<float>( i ) );
        if ( !r ) continue;
        v.fail( !resorts.insert( r->m_key ).second, std::string( c.m_name ) + ": the resort is another course's", static_cast<float>( i ) );
        v.fail( !*c.m_note || !*c.m_noteEn, std::string( c.m_name ) + ": a line is missing", static_cast<float>( i ) );
        v.fail( c.m_length < 1200.0f || c.m_length > 1800.0f, std::string( c.m_name ) + ": the length is out of range (m)", c.m_length );
        shapes.insert( c.m_shape * 10000 + static_cast<int>( c.m_length / 50.0f ) );
        night += c.m_light == W_NIGHT ? 1 : 0;
        snowFog += c.m_light == W_SNOW || c.m_light == W_FOG ? 1 : 0;
        const SprintRunS run = XcSprint::simulate( c, 1.0f, true );
        std::printf( "%-15s %-22s loop %5.0f m  climb %4.1f m  steepest %4.1f %%  %6.1f s  pulse %3.0f  bend %5.1f m  banner %4.1f m  snow %+.2f  tuck %.1f m/s2\n", c.m_name,
                     alpineResort( c.m_resort ) ? resortColumn( *alpineResort( c.m_resort ) ).c_str() : "", run.m_length, run.m_climb, run.m_maxGrade * 100.0f, run.m_time,
                     run.m_maxPulse, run.m_minRadius, run.m_crossing, run.m_snowAbove, run.m_bendLat );
        v.fail( !run.m_finished, std::string( c.m_name ) + ": the computer skier does not finish", run.m_time );
        v.fail( std::fabs( run.m_length - c.m_length ) > 6.0f, std::string( c.m_name ) + ": the loop is not as long as it says (m)", run.m_length );
        v.fail( run.m_maxGrade > 0.22f, std::string( c.m_name ) + ": too steep (rise over run)", run.m_maxGrade );
        v.fail( run.m_climb < 4.0f, std::string( c.m_name ) + ": no climbs", run.m_climb );
        v.fail( run.m_time < 120.0f || run.m_time > 320.0f, std::string( c.m_name ) + ": the loop's time is out of range (s)", run.m_time );
        v.fail( run.m_maxPulse > 196.0f, std::string( c.m_name ) + ": the pulse goes too high", run.m_maxPulse );
        v.fail( run.m_snowAbove > 0.0f, std::string( c.m_name ) + ": the snow rises above the track (m)", run.m_snowAbove );
        v.fail( run.m_minRadius < 12.0f, std::string( c.m_name ) + ": a bend too tight (m)", run.m_minRadius );
        v.fail( run.m_crossing < 1.5f, std::string( c.m_name ) + ": the loop runs through the banners (m)", run.m_crossing );
    }
    v.fail( night < 2, "sprint: fewer than two floodlit courses", static_cast<float>( night ) );
    v.fail( snowFog < 1, "sprint: no fog or snow", static_cast<float>( snowFog ) );
    v.fail( shapes.size() < 10, "sprint: the loops do not differ enough", static_cast<float>( shapes.size() ) );

    // The draft: right behind another skier the same pushes carry further.
    {
        SprintBodyS a, b;
        a.m_v = b.m_v = 7.0f;
        for ( int k = 0; k < 120 * 20; ++k )
        {
            if ( a.m_sinceStroke > a.beat( 0.0f ) ) a.stroke( a.m_side == 1 ? -1 : 1, 0.0f, 0.12f, 1.0f );
            if ( b.m_sinceStroke > b.beat( 0.0f ) ) b.stroke( b.m_side == 1 ? -1 : 1, 0.0f, 0.12f, 1.0f );
            a.step( 1.0f / 120.0f, 0.0f, 1.0f, false );
            b.step( 1.0f / 120.0f, 0.0f, 0.7f, false );
        }
        std::printf( "draft: %.0f m in the open, %.0f m in the draft over 20 s\n", a.m_s, b.m_s );
        v.fail( b.m_s < a.m_s * 1.04f, "sprint: the draft gains nothing (m)", b.m_s - a.m_s );
    }

    // The field: the strength the computers get gives the time they are meant to run.
    for ( int i : { 0, n / 2, n - 1 } )
    {
        const float ref = XcSprint::reference( i, 1 );
        for ( float ratio : { 1.02f, 1.054f, 1.09f } )
        {
            const float level = XcSprint::levelFor( i, ratio, ref );
            const float time = XcSprint::simulate( courses[static_cast<size_t>( i )], level ).m_time;
            v.fail( std::fabs( time / ( ref * ratio ) - 1.0f ) > 0.02f, std::string( courses[static_cast<size_t>( i )].m_name ) + ": the field's time is off the strength's (share)", time / ( ref * ratio ) );
        }
    }

    // The coarse human through the tournament on every course, on the beginner's and the normal difficulty.
    static const char *const names3[3] = { "beginner", "normal", "pro" };
    constexpr int            Seeds = 4;
    for ( int d = 0; d < 2; ++d )
    {
        int   runs = 0, qualified = 0, finalists = 0, finishedAll = 0;
        float qualSum = 0.0f;
        int   idleRuns = 0, idleOut = 0;
        for ( int i = 0; i < n; ++i )
            for ( int k = 0; k < Seeds + 1; ++k )
            {
                const bool idle = k == Seeds;
                int        stage = 0, place = 0, qual = 0;
                XcSprint::playTournament( i, d, static_cast<unsigned>( 5 + 11 * k + 101 * d + 7 * i ), idle, stage, place, qual );
                if ( idle )
                {
                    ++idleRuns;
                    idleOut += stage == 0 && qual >= 28 ? 1 : 0;
                    continue;
                }
                SprintHumanS h;
                h.m_difficulty = d;
                h.m_seed = static_cast<unsigned>( 5 + 11 * k + 101 * d + 7 * i );
                finishedAll += XcSprint::simulateHuman( i, h ).m_finished ? 1 : 0;
                ++runs;
                qualified += qual <= 24 ? 1 : 0;
                finalists += stage >= 3 ? 1 : 0;
                qualSum += static_cast<float>( qual );
            }
        const float meanQual = qualSum / static_cast<float>( std::max( runs, 1 ) );
        std::printf( "sprint coarse human, %-8s: %3d of %3d finish the loop, mean place %4.1f of 30 in the prologue, %d%% qualify, %d%% reach the final\n", names3[d], finishedAll,
                     runs, meanQual, 100 * qualified / std::max( runs, 1 ), 100 * finalists / std::max( runs, 1 ) );
        std::printf( "sprint doing nothing, %-8s: %d of %d last in the prologue\n", names3[d], idleOut, idleRuns );
        const std::string tag = std::string( "sprint: a coarse human on " ) + names3[d] + " ";
        v.fail( finishedAll < runs, tag + "does not finish every course", static_cast<float>( runs - finishedAll ) );
        v.fail( meanQual < 6.0f || meanQual > 22.0f, tag + "is not mid-field in the prologue (mean place)", meanQual );
        v.fail( 100 * qualified / std::max( runs, 1 ) < 75, tag + "does not qualify often enough (%)", static_cast<float>( 100 * qualified / std::max( runs, 1 ) ) );
        v.fail( idleOut < idleRuns, "sprint: doing nothing is not last", static_cast<float>( idleOut ) );
    }

    // The team sprint (the places after the courses): six teams, six legs; the coarse human's team mid-field, doing nothing last.
    v.fail( sportInfo( D_XC_SPRINT )->m_placeCount() != 2 * n, "team sprint: the courses are not offered again as team sprints", 0.0f );
    for ( int d = 0; d < 2; ++d )
    {
        float sum = 0.0f;
        int   runs = 0, idleLast = 0;
        for ( int i = 0; i < n; ++i )
            for ( int k = 0; k < Seeds; ++k )
            {
                sum += static_cast<float>( XcSprint::playTeamSprint( i, d, static_cast<unsigned>( 3 + 13 * k + 97 * d + 5 * i ), false ) );
                ++runs;
                idleLast += XcSprint::playTeamSprint( i, d, static_cast<unsigned>( 3 + 13 * k + 97 * d + 5 * i ), true ) == 6 ? 1 : 0;
            }
        const float mean = sum / static_cast<float>( std::max( runs, 1 ) );
        std::printf( "team sprint coarse human, %-8s: mean place %.2f of 6 | doing nothing last %d of %d\n", names3[d], mean, idleLast, runs );
        v.fail( mean < 1.8f || mean > 5.0f, std::string( "team sprint: the coarse human's team is not mid-field on " ) + names3[d], mean );
        v.fail( idleLast < runs, "team sprint: doing nothing is not last", static_cast<float>( idleLast ) );
    }
}

}   // namespace coldgold
