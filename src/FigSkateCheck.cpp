/**
 * @file FigSkateCheck.cpp
 * @brief Figure skating's checks (--sim --check --suite figureskating): the base values and the judges' arithmetic,
 *        the timelines on every piece of music, a perfect skater's levels, a coarse player (every ring up to 0.12 s
 *        off) placing mid-field on the beginner's and the normal difficulty with the suggested programme, a player
 *        doing nothing far behind, and plausible computer fields.
 * @author Rene Weller
 */
#include "FigSkate.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace coldgold
{

namespace
{

/**
 * @brief A competition of two segments for the checks: the computer field and one simulated player.
 * @param[in]  difficulty  the difficulty
 * @param[in]  female      women's
 * @param[in]  player      the player's hands
 * @param[in]  seed        the day
 * @param[out] field       the computer skaters' totals, best first
 * @return the player's total
 */
float competition( int difficulty, bool female, const FsPilotS &player, unsigned seed, std::vector<float> &field )
{
    constexpr int Others = 11;
    field.clear();
    for ( int k = 0; k < Others; ++k )
    {
        FsSkaterS s;
        s.m_skill = fieldSkill( difficulty, k, Others );
        std::string best;
        float       total = 0.0f;
        for ( FsSegmentE seg : { FsSegmentE::SHORT, FsSegmentE::FREE } )
            total += computerProgram( s, seg, female, difficulty, seed * 131u + static_cast<unsigned>( k ) * 17u + static_cast<unsigned>( seg ), best ).m_total;
        field.push_back( total );
    }
    std::sort( field.begin(), field.end(), std::greater<float>() );
    float mine = 0.0f;
    for ( FsSegmentE seg : { FsSegmentE::SHORT, FsSegmentE::FREE } )
        mine += simulateProgram( suggestedProgram( seg, female, suggestionSkill( difficulty ) ), static_cast<int>( seed % fsMusic().size() ), seg, difficulty,
                                 player, female, seed * 7u + static_cast<unsigned>( seg ) )
                    .m_total;
    return mine;
}

}   // namespace

void figSkateCheck( VerdictS &v )
{
    // The base values and the codes.
    v.fail( std::fabs( jumpBase( { FsJumpE::LUTZ, 3 } ) - 5.9f ) > 1e-4f, "figure: 3Lz base value", jumpBase( { FsJumpE::LUTZ, 3 } ) );
    v.fail( std::fabs( jumpBase( { FsJumpE::AXEL, 2 } ) - 3.3f ) > 1e-4f, "figure: 2A base value", jumpBase( { FsJumpE::AXEL, 2 } ) );
    v.fail( std::fabs( jumpBase( { FsJumpE::TOE, 4 } ) - 9.5f ) > 1e-4f, "figure: 4T base value", jumpBase( { FsJumpE::TOE, 4 } ) );
    v.fail( std::fabs( spinBase( FsSpinE::COMBO, 4 ) - 3.5f ) > 1e-4f, "figure: CCoSp4 base value", spinBase( FsSpinE::COMBO, 4 ) );
    v.fail( std::fabs( stepsBase( 4 ) - 3.9f ) > 1e-4f, "figure: StSq4 base value", stepsBase( 4 ) );
    FsElementS combo;
    combo.m_kind = FsElemE::COMBO;
    combo.m_jump[0] = { FsJumpE::LUTZ, 3 };
    combo.m_jump[1] = { FsJumpE::TOE, 3 };
    v.fail( std::fabs( plannedBase( combo ) - 10.1f ) > 1e-4f, "figure: 3Lz+3T base value", plannedBase( combo ) );
    v.fail( elementCode( combo ) != "3Lz+3T", "figure: combination code", 0.0f );
    for ( int s = 0; s < 8; ++s )
    {
        const std::vector<FsElementS> &o = slotOptions( static_cast<FsSlotE>( s ) );
        v.fail( o.empty(), "figure: a slot without options", static_cast<float>( s ) );
        for ( size_t i = 1; i < o.size(); ++i ) v.fail( plannedBase( o[i] ) < plannedBase( o[i - 1] ), "figure: options not by base value", static_cast<float>( s ) );
    }
    // The judges: the highest and the lowest struck.
    const float marks[9] = { -5.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 5.0f };
    v.fail( std::fabs( trimmedMean( marks ) - 1.0f ) > 1e-4f, "figure: trimmed mean", trimmedMean( marks ) );
    v.fail( std::fabs( componentFactor( FsSegmentE::FREE, false ) - 3.33f ) > 1e-3f, "figure: free skating factor (men)", componentFactor( FsSegmentE::FREE, false ) );

    // The timelines: in time order, of a sensible length on every piece.
    for ( int m = 0; m < static_cast<int>( fsMusic().size() ); ++m )
        for ( FsSegmentE seg : { FsSegmentE::SHORT, FsSegmentE::FREE, FsSegmentE::SNACK } )
        {
            const FsTimelineS tl = buildTimeline( suggestedProgram( seg, false, 0.6f ), m, seg, 1 );
            for ( size_t i = 1; i < tl.m_cues.size(); ++i ) v.fail( tl.m_cues[i].m_time < tl.m_cues[i - 1].m_time, "figure: rings out of order", static_cast<float>( i ) );
            const float lo = seg == FsSegmentE::SHORT ? 45.0f : seg == FsSegmentE::FREE ? 65.0f : 22.0f;
            const float hi = seg == FsSegmentE::SHORT ? 95.0f : seg == FsSegmentE::FREE ? 135.0f : 50.0f;
            std::printf( "  %-12s %-5s %5.1f s, %zu rings\n", fsMusic()[static_cast<size_t>( m )].m_cue,
                         seg == FsSegmentE::SHORT ? "short" : seg == FsSegmentE::FREE ? "free" : "snack", tl.m_length, tl.m_cues.size() );
            v.fail( tl.m_length < lo || tl.m_length > hi, "figure: programme length", tl.m_length );
        }

    // A perfect skater: every ring met, the spins and the steps at level 4, the score's arithmetic.
    {
        FsPilotS perfect;
        perfect.m_error = 0.0f;
        std::vector<FsResultS> res;
        const FsScoreS         s = simulateProgram( suggestedProgram( FsSegmentE::FREE, false, 0.9f ), 2, FsSegmentE::FREE, 1, perfect, false, 5u, &res );
        float                  tes = 0.0f;
        for ( const FsResultS &r : res )
        {
            if ( r.m_hits != r.m_cues ) std::printf( "  element %s: %d of %d rings\n", r.m_code.c_str(), r.m_hits, r.m_cues );
            v.fail( r.m_hits != r.m_cues, "figure: a perfect skater missed a ring", static_cast<float>( r.m_cues - r.m_hits ) );
            v.fail( r.m_fall, "figure: a perfect skater fell", 0.0f );
            v.fail( r.m_level > 0 && r.m_level < 4, "figure: a perfect skater's level below 4", static_cast<float>( r.m_level ) );
            v.fail( std::fabs( r.m_score - r.m_base * ( 1.0f + r.m_judged / 10.0f ) ) > 0.011f, "figure: element score arithmetic", r.m_score );
            tes += r.m_score;
        }
        std::printf( "perfect free skating (men): TES %.2f PCS %.2f total %.2f\n", s.m_tes, s.m_pcs, s.m_total );
        v.fail( std::fabs( tes - s.m_tes ) > 0.05f, "figure: TES is the elements' sum", tes );
        v.fail( std::fabs( s.m_total - ( s.m_tes + s.m_pcs - s.m_deductions ) ) > 0.011f, "figure: total arithmetic", s.m_total );
        v.fail( s.m_pcs < 85.0f, "figure: a perfect skater's components", s.m_pcs );
    }
    // A shaky skater falls now and then: a point off each.
    {
        FsPilotS shaky;
        shaky.m_error = 0.22f;
        int falls = 0;
        for ( unsigned seed = 1; seed <= 6; ++seed )
        {
            const FsScoreS s = simulateProgram( suggestedProgram( FsSegmentE::FREE, true, 0.6f ), 0, FsSegmentE::FREE, 1, shaky, true, seed );
            v.fail( std::fabs( s.m_deductions - static_cast<float>( s.m_falls ) ) > 1e-4f, "figure: a point off for each fall", s.m_deductions );
            falls += s.m_falls;
        }
        std::printf( "shaky skater: %d falls in six free skatings\n", falls );
        v.fail( falls == 0, "figure: a shaky skater never falls", 0.0f );
    }

    // The coarse player mid-field, the idle one far behind, the computer fields plausible.
    for ( int difficulty = 0; difficulty <= 2; ++difficulty )
        for ( bool female : { false, true } )
        {
            float placeSum = 0.0f, idleSum = 0.0f, coarseSum = 0.0f, topSum = 0.0f;
            constexpr int Days = 3;
            for ( unsigned day = 1; day <= Days; ++day )
            {
                FsPilotS coarse;
                coarse.m_error = 0.12f;
                coarse.m_uniform = true;
                std::vector<float> field;
                const float        mine = competition( difficulty, female, coarse, day * 101u + static_cast<unsigned>( difficulty ), field );
                int                place = 1;
                for ( float f : field ) place += f > mine ? 1 : 0;
                FsPilotS idle;
                idle.m_idle = true;
                std::vector<float> again;
                const float        nothing = competition( difficulty, female, idle, day * 101u + static_cast<unsigned>( difficulty ), again );
                placeSum += static_cast<float>( place );
                idleSum += nothing;
                coarseSum += mine;
                topSum += field.front();
                for ( size_t i = 0; i < field.size(); ++i ) v.fail( !( field[i] >= 0.0f ) || field[i] > 360.0f, "figure: a computer total out of range", field[i] );
                if ( day == 1 )
                    std::printf( "%s %-8s field %.1f .. %.1f, coarse player %.1f (place %d of 12), idle %.1f\n", female ? "women" : "men  ",
                                 difficulty == 0 ? "beginner" : difficulty == 1 ? "normal" : "pro", field.front(), field.back(), mine, place, nothing );
            }
            const float place = placeSum / Days;
            if ( difficulty < 2 ) v.fail( place < 3.0f || place > 10.0f, "figure: the coarse player not mid-field", place );
            v.fail( idleSum > 0.4f * coarseSum, "figure: doing nothing is not far behind", idleSum / std::max( coarseSum, 1.0f ) );
            if ( difficulty == 2 )
            {
                const float top = topSum / Days;
                v.fail( female ? ( top < 160.0f || top > 260.0f ) : ( top < 220.0f || top > 335.0f ), "figure: the best pro total implausible", top );
            }
        }
}

}   // namespace coldgold
