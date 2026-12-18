/**
 * @file FigSkateRules.cpp
 * @brief Figure skating's rules: the elements' base values and names, the programmes, the beat grid, the timeline,
 *        the performer, the simulated hands and the judges.
 * @author Rene Weller
 */
#include "FigSkateRules.h"

#include "Lang.h"
#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

/** @brief The jumps' base values: toe loop, Salchow, loop, flip, Lutz, Axel; single to quadruple. */
constexpr float JumpBase[FsJumpKinds][4] = { { 0.40f, 1.30f, 4.20f, 9.50f },  { 0.40f, 1.30f, 4.30f, 9.70f },
                                             { 0.50f, 1.70f, 4.90f, 10.50f }, { 0.50f, 1.80f, 5.30f, 11.00f },
                                             { 0.60f, 2.10f, 5.90f, 11.50f }, { 1.10f, 3.30f, 8.00f, 12.50f } };

/** @brief The spins' base values by level B, 1 .. 4: upright, sit, camel, combination. */
constexpr float SpinBase[FsSpinKinds][5] = { { 1.0f, 1.2f, 1.5f, 1.9f, 2.4f },
                                             { 1.1f, 1.3f, 1.6f, 2.1f, 2.5f },
                                             { 1.1f, 1.4f, 1.8f, 2.3f, 2.6f },
                                             { 1.5f, 2.0f, 2.5f, 3.0f, 3.5f } };

/** @brief The step sequence's base value by level B, 1 .. 4. */
constexpr float StepsBase[5] = { 1.5f, 1.8f, 2.6f, 3.3f, 3.9f };

/** @brief The jumps' codes. */
constexpr const char *JumpCode[FsJumpKinds] = { "T", "S", "Lo", "F", "Lz", "A" };

/**
 * @param[in] v  a verdict
 * @return its share of a perfect ring: 1 perfect, 0.7 good, 0.3 early or late, 0 missed or the other side
 */
float quality( CueVerdictE v )
{
    switch ( v )
    {
    case CueVerdictE::PERFECT: return 1.0f;
    case CueVerdictE::GOOD: return 0.7f;
    case CueVerdictE::EARLY:
    case CueVerdictE::LATE: return 0.3f;
    default: return 0.0f;
    }
}

/**
 * @param[in] v  a verdict
 * @return it met its ring (perfect or good)
 */
bool hit( CueVerdictE v )
{
    return v == CueVerdictE::PERFECT || v == CueVerdictE::GOOD;
}

/**
 * @param[in] x  a mark
 * @return it to the nearest quarter point
 */
float quarter( float x )
{
    return std::round( x * 4.0f ) * 0.25f;
}

/**
 * @param[in] s  a German name beginning with a capital
 * @return it with a small first letter (the second jump of a combination: "+ dreifacher Toeloop")
 */
std::string lowerFirst( std::string s )
{
    if ( !s.empty() && s[0] >= 'A' && s[0] <= 'Z' ) s[0] = static_cast<char>( s[0] - 'A' + 'a' );
    return s;
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The elements.

float jumpBase( const FsJumpS &j )
{
    if ( j.m_turns <= 0 ) return 0.0f;
    return JumpBase[std::clamp( static_cast<int>( j.m_kind ), 0, FsJumpKinds - 1 )][std::clamp( j.m_turns, 1, 4 ) - 1];
}

float spinBase( FsSpinE s, int level )
{
    return SpinBase[std::clamp( static_cast<int>( s ), 0, FsSpinKinds - 1 )][std::clamp( level, 0, 4 )];
}

float stepsBase( int level )
{
    return StepsBase[std::clamp( level, 0, 4 )];
}

float choreoBase()
{
    return 3.0f;
}

float plannedBase( const FsElementS &e )
{
    switch ( e.m_kind )
    {
    case FsElemE::JUMP: return jumpBase( e.m_jump[0] );
    case FsElemE::COMBO: return jumpBase( e.m_jump[0] ) + jumpBase( e.m_jump[1] );
    case FsElemE::SPIN: return spinBase( e.m_spin, 4 );
    case FsElemE::STEPS: return stepsBase( 4 );
    case FsElemE::CHOREO: return choreoBase();
    }
    return 0.0f;
}

std::string jumpCode( const FsJumpS &j )
{
    return std::to_string( std::max( j.m_turns, 0 ) ) + JumpCode[std::clamp( static_cast<int>( j.m_kind ), 0, FsJumpKinds - 1 )];
}

std::string elementCode( const FsElementS &e, int level )
{
    const std::string lv = level < 0 ? std::string( "4" ) : level == 0 ? std::string( "B" ) : std::to_string( level );
    switch ( e.m_kind )
    {
    case FsElemE::JUMP: return jumpCode( e.m_jump[0] );
    case FsElemE::COMBO: return jumpCode( e.m_jump[0] ) + "+" + jumpCode( e.m_jump[1] );
    case FsElemE::SPIN:
    {
        static const char *const code[FsSpinKinds] = { "USp", "SSp", "CSp", "CCoSp" };
        return code[static_cast<int>( e.m_spin )] + lv;
    }
    case FsElemE::STEPS: return "StSq" + lv;
    case FsElemE::CHOREO: return "ChSq1";
    }
    return "";
}

std::string jumpName( const FsJumpS &j )
{
    static const char *const de[FsJumpKinds] = { "Toeloop", "Salchow", "Rittberger", "Flip", "Lutz", "Axel" };
    static const char *const en[FsJumpKinds] = { "toe loop", "Salchow", "loop", "flip", "Lutz", "Axel" };
    static const char *const timesDe[4] = { "Einfacher ", "Doppelter ", "Dreifacher ", "Vierfacher " };
    static const char *const timesEn[4] = { "Single ", "Double ", "Triple ", "Quad " };
    const int k = std::clamp( static_cast<int>( j.m_kind ), 0, FsJumpKinds - 1 ), t = std::clamp( j.m_turns, 1, 4 ) - 1;
    return std::string( L( timesDe[t], timesEn[t] ) ) + L( de[k], en[k] );
}

std::string elementName( const FsElementS &e )
{
    switch ( e.m_kind )
    {
    case FsElemE::JUMP: return jumpName( e.m_jump[0] );
    case FsElemE::COMBO:
    {
        std::string second = jumpName( e.m_jump[1] );
        if ( second.size() > 1 && second[0] >= 'A' && second[0] <= 'Z' ) second = lowerFirst( second );
        return jumpName( e.m_jump[0] ) + " + " + second;
    }
    case FsElemE::SPIN:
    {
        static const char *const de[FsSpinKinds] = { "Aufrechte Pirouette", "Sitzpirouette", "Waagepirouette", "Kombinationspirouette" };
        static const char *const en[FsSpinKinds] = { "Upright spin", "Sit spin", "Camel spin", "Combination spin" };
        return L( de[static_cast<int>( e.m_spin )], en[static_cast<int>( e.m_spin )] );
    }
    case FsElemE::STEPS: return L( "Schrittfolge", "Step sequence" );
    case FsElemE::CHOREO: return L( "Choreografische Sequenz", "Choreographic sequence" );
    }
    return "";
}

float jumpWindowScale( const FsJumpS &j )
{
    // From a single's generous windows to a quadruple Lutz's tight ones, by the base value (a triple Lutz about 1).
    return clampf( 1.30f - 0.05f * jumpBase( j ), 0.70f, 1.32f );
}

float jumpAirTime( const FsJumpS &j )
{
    static constexpr float Air[4] = { 0.42f, 0.52f, 0.63f, 0.71f };
    return Air[std::clamp( j.m_turns, 1, 4 ) - 1] + ( j.m_kind == FsJumpE::AXEL ? 0.04f : 0.0f );
}

// ---------------------------------------------------------------------------------------------------------------------
// The programmes.

const std::vector<FsSlotE> &segmentSlots( FsSegmentE seg )
{
    using S = FsSlotE;
    static const std::vector<FsSlotE> shortSlots = { S::COMBO, S::AXEL, S::SPIN, S::STEPS, S::SOLO, S::SPINCOMBO };
    static const std::vector<FsSlotE> freeSlots = { S::JUMP,  S::COMBO, S::SPIN,      S::AXEL,  S::STEPS,
                                                    S::COMBO, S::JUMP,  S::SPINCOMBO, S::CHOREO };
    static const std::vector<FsSlotE> snackSlots = { S::JUMP, S::SPIN, S::STEPS };
    return seg == FsSegmentE::SHORT ? shortSlots : seg == FsSegmentE::FREE ? freeSlots : snackSlots;
}

const std::vector<FsElementS> &slotOptions( FsSlotE slot )
{
    static const std::vector<std::vector<FsElementS>> lists = []
    {
        std::vector<std::vector<FsElementS>> l( 8 );
        auto list = [&]( FsSlotE s ) -> std::vector<FsElementS> & { return l[static_cast<size_t>( s )]; };
        for ( int t = 1; t <= 4; ++t )
            for ( int k = 0; k < FsJumpKinds; ++k )
            {
                FsElementS e;
                e.m_kind = FsElemE::JUMP;
                e.m_jump[0] = { static_cast<FsJumpE>( k ), t };
                list( FsSlotE::JUMP ).push_back( e );
                list( k == static_cast<int>( FsJumpE::AXEL ) ? FsSlotE::AXEL : FsSlotE::SOLO ).push_back( e );
                // The combinations: the jump, then a toe loop of as many turns (at most three) or, after a triple or
                // a quadruple, one fewer.
                const int most = std::min( t, 3 ), least = t >= 3 ? most - 1 : most;
                for ( int second = most; second >= least; --second )
                {
                    FsElementS c = e;
                    c.m_kind = FsElemE::COMBO;
                    c.m_jump[1] = { FsJumpE::TOE, second };
                    list( FsSlotE::COMBO ).push_back( c );
                }
            }
        for ( int s = 0; s < 3; ++s )
        {
            FsElementS e;
            e.m_kind = FsElemE::SPIN;
            e.m_spin = static_cast<FsSpinE>( s );
            list( FsSlotE::SPIN ).push_back( e );
        }
        FsElementS combo;
        combo.m_kind = FsElemE::SPIN;
        combo.m_spin = FsSpinE::COMBO;
        list( FsSlotE::SPINCOMBO ).push_back( combo );
        FsElementS steps;
        steps.m_kind = FsElemE::STEPS;
        list( FsSlotE::STEPS ).push_back( steps );
        FsElementS choreo;
        choreo.m_kind = FsElemE::CHOREO;
        list( FsSlotE::CHOREO ).push_back( choreo );
        for ( std::vector<FsElementS> &one : l )
            std::stable_sort( one.begin(), one.end(), []( const FsElementS &a, const FsElementS &b ) { return plannedBase( a ) < plannedBase( b ); } );
        return l;
    }();
    return lists[static_cast<size_t>( std::clamp( static_cast<int>( slot ), 0, 7 ) )];
}

float suggestionSkill( int difficulty )
{
    static constexpr float Skill[3] = { 0.24f, 0.55f, 0.84f };
    return Skill[std::clamp( difficulty, 0, 2 )];
}

std::vector<FsElementS> suggestedProgram( FsSegmentE seg, bool female, float skill )
{
    // The hardest solo jump a skater of that skill stands most days, as a base value: from a double toe loop to a
    // quadruple Lutz for the men, to a triple Lutz (the best of all: a triple Axel) for the women.
    const float s = clampf( skill, 0.0f, 1.0f );
    const float ceiling = female ? lerpf( 1.3f, 5.95f, smooth01( s / 0.9f ) ) + ( s > 0.96f ? 2.1f : 0.0f )
                                 : lerpf( 1.3f, 11.6f, std::pow( s, 1.35f ) );
    std::vector<FsElementS> out;
    int jumps = 0, combos = 0;
    for ( FsSlotE slot : segmentSlots( seg ) )
    {
        const std::vector<FsElementS> &opts = slotOptions( slot );
        float target = ceiling;
        switch ( slot )
        {
        case FsSlotE::AXEL:
            // The Axel: a single for beginners, the double, the triple for the best men.
            target = female ? ( s < 0.32f ? 1.1f : s < 0.97f ? 3.3f : 8.0f ) : ( s < 0.28f ? 1.1f : s < 0.66f ? 3.3f : 8.0f );
            break;
        case FsSlotE::JUMP:
        case FsSlotE::SOLO: target = ceiling * ( jumps++ == 0 ? 1.0f : 0.86f ); break;
        case FsSlotE::COMBO: target = ceiling * ( combos++ == 0 ? 1.5f : 1.3f ); break;
        case FsSlotE::SPIN: target = s < 0.35f ? 2.4f : s < 0.7f ? 2.5f : 2.6f; break;
        default: target = 99.0f; break;
        }
        // The hardest option within the target (the free skating's solo jumps are no Axels where an Axel slot follows).
        const FsElementS *pick = &opts.front();
        for ( const FsElementS &o : opts )
        {
            if ( slot == FsSlotE::JUMP && o.m_jump[0].m_kind == FsJumpE::AXEL && seg == FsSegmentE::FREE ) continue;
            if ( plannedBase( o ) <= target + 1e-3f ) pick = &o;
        }
        out.push_back( *pick );
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// The music.

const std::vector<FsMusicS> &fsMusic()
{
    // The programmes' own pieces first (tools/music3.json, ACE-Step: a waltz in three-four, a dramatic free skate, a
    // tango, a modern piano; then the short exhibition piece of the party's "Kür-Häppchen"), then the game's loops with a
    // clear beat (tools/music.json). The beats' phase measured on the files' onsets.
    static const std::vector<FsMusicS> list = {
        { "fs_waltz", "Eiswalzer", "Ice Waltz", 84.0f, 0.472f, 89.057f },
        { "fs_drama", "Gipfelsturm", "Summit Storm", 120.0f, 0.022f, 119.554f },
        { "fs_tango", "Tango der Nacht", "Night Tango", 116.0f, 0.371f, 75.732f },
        { "fs_piano", "Glasklang", "Glass Echo", 100.0f, 0.586f, 100.775f },
        { "fs_short", "Funkenflug", "Spark Flight", 104.0f, 0.253f, 45.674f },
        { "title", "Winterglanz", "Winter Glow", 96.0f, 0.030f, 80.000f },
        { "games", "Stolzer Bogen", "Proud Arc", 88.02f, 0.230f, 86.782f },
        { "race_build", "Sturmnacht", "Storm Night", 128.0f, 0.035f, 58.153f },
        { "pa_night", "Nachtlicht", "Night Light", 124.0f, 0.280f, 59.770f },
    };
    return list;
}

std::vector<float> beatGrid( const FsMusicS &m, float until )
{
    std::vector<float> out;
    const float period = 60.0f / std::max( m.m_bpm, 30.0f );
    for ( int loop = 0; static_cast<float>( loop ) * m.m_loop < until; ++loop )
        for ( float t = m.m_phase; t < m.m_loop - 0.3f * period; t += period ) out.push_back( static_cast<float>( loop ) * m.m_loop + t );
    return out;
}

// ---------------------------------------------------------------------------------------------------------------------
// The timeline.

FsTimelineS buildTimeline( const std::vector<FsElementS> &elements, int music, FsSegmentE segment, int difficulty )
{
    FsTimelineS tl;
    tl.m_elements = elements;
    tl.m_segment = segment;
    tl.m_music = std::clamp( music, 0, static_cast<int>( fsMusic().size() ) - 1 );
    const FsMusicS          &m = fsMusic()[static_cast<size_t>( tl.m_music )];
    const std::vector<float> grid = beatGrid( m, 400.0f );
    const CueWindowS         w = cueWindow( difficulty );
    tl.m_beat = 60.0f / m.m_bpm;
    // A slow piece takes fewer beats for an approach, a quick one more: the approaches last about as long in seconds.
    const int   slow = tl.m_beat > 0.62f ? -1 : tl.m_beat < 0.5f ? 1 : 0;
    const bool  snack = segment == FsSegmentE::SNACK;
    auto        at = [&]( int b ) { return grid[static_cast<size_t>( std::clamp( b, 0, static_cast<int>( grid.size() ) - 1 ) )]; };
    auto        add = [&]( float t, FsCueE kind, int element, int side, int sub, float scale )
    {
        FsCueS c;
        c.m_time = t;
        c.m_kind = kind;
        c.m_element = element;
        c.m_side = side;
        c.m_sub = sub;
        c.m_perfect = w.m_perfect * scale;
        c.m_good = w.m_good * scale;
        c.m_open = w.m_open;
        c.m_late = std::min( 2.0f * c.m_good, 0.42f );
        tl.m_cues.push_back( c );
        return static_cast<int>( tl.m_cues.size() ) - 1;
    };
    int b = 4;   // the opening pose: four beats
    for ( int e = 0; e < static_cast<int>( elements.size() ); ++e )
    {
        const FsElementS &el = elements[static_cast<size_t>( e )];
        FsSpanS           span;
        span.m_start = at( b );
        switch ( el.m_kind )
        {
        case FsElemE::JUMP:
        case FsElemE::COMBO:
        {
            const int   approach = 8 + slow;
            const float scale = jumpWindowScale( el.m_jump[0] );
            const float t0 = at( b + approach );
            const float l0 = t0 + jumpAirTime( el.m_jump[0] );
            add( t0, FsCueE::TAKEOFF, e, 0, 0, scale );
            add( l0, FsCueE::LAND, e, 0, 0, scale * 1.1f );
            span.m_core = t0;
            span.m_end = l0;
            if ( el.m_kind == FsElemE::COMBO )
            {
                // The second jump straight out of the first's landing: the rhythm of the combination.
                const float s2 = jumpWindowScale( el.m_jump[1] );
                const float t1 = l0 + 0.34f;
                const float l1 = t1 + jumpAirTime( el.m_jump[1] );
                add( t1, FsCueE::TAKEOFF, e, 0, 1, s2 );
                add( l1, FsCueE::LAND, e, 0, 1, s2 * 1.1f );
                span.m_end = l1;
            }
            b += approach + ( el.m_kind == FsElemE::COMBO ? 5 : 4 );
            break;
        }
        case FsElemE::SPIN:
        {
            const int approach = 6 + slow;
            const int beats = el.m_spin == FsSpinE::COMBO ? 12 : 8;
            const int e0 = b + approach;
            span.m_core = at( e0 );
            add( at( e0 ), FsCueE::ENTRY, e, 0, 0, 1.0f );
            for ( int k = 1; k <= beats; ++k ) add( at( e0 + k ), FsCueE::BEAT, e, ( k - 1 ) % 2, 0, 1.0f );
            // The changes of position between two beats: a combination's two, a single position's variation.
            const int changes = el.m_spin == FsSpinE::COMBO ? 2 : 1;
            for ( int k = 1; k <= changes; ++k )
            {
                const int after = el.m_spin == FsSpinE::COMBO ? 4 * k : 4;
                add( 0.5f * ( at( e0 + after ) + at( e0 + after + 1 ) ), FsCueE::CHANGE, e, 0, k, 1.1f );
            }
            add( at( e0 + beats + 1 ), FsCueE::EXIT, e, 0, 0, 1.2f );
            span.m_end = at( e0 + beats + 1 );
            b = e0 + beats + 1 + 3;
            break;
        }
        case FsElemE::STEPS:
        {
            const int approach = 4;
            const int beats = snack ? 8 : 16;
            const int s0 = b + approach;
            span.m_core = at( s0 );
            int side = 0;
            for ( int k = 0; k < beats; ++k )
            {
                add( at( s0 + k ), FsCueE::BEAT, e, side++ % 2, 0, 1.0f );
                // The phrase's last beat: an accent, a second step half a beat later (a twizzle).
                if ( k % 8 == 7 && k + 1 < beats )
                {
                    const int i = add( 0.5f * ( at( s0 + k ) + at( s0 + k + 1 ) ), FsCueE::BEAT, e, side++ % 2, 0, 1.0f );
                    tl.m_cues[static_cast<size_t>( i )].m_accent = true;
                }
            }
            span.m_end = at( s0 + beats - 1 );
            b = s0 + beats + 2;
            break;
        }
        case FsElemE::CHOREO:
        {
            const int c0 = b + 4;
            span.m_core = at( c0 );
            add( at( c0 ), FsCueE::SPIRAL_IN, e, 0, 0, 1.0f );
            add( at( c0 + 4 ), FsCueE::SPIRAL_OUT, e, 0, 0, 1.2f );
            for ( int k = 0; k < 6; ++k ) add( at( c0 + 6 + k ), FsCueE::BEAT, e, k % 2, 0, 1.0f );
            add( at( c0 + 13 ), FsCueE::SPIRAL_IN, e, 0, 1, 1.0f );
            add( at( c0 + 16 ), FsCueE::SPIRAL_OUT, e, 0, 1, 1.2f );
            span.m_end = at( c0 + 16 );
            b = c0 + 18;
            break;
        }
        }
        span.m_out = at( b );
        tl.m_spans.push_back( span );
    }
    // The closing pose on a beat after the glide out of the last element.
    const float fin = at( b + 3 );
    add( fin, FsCueE::FINAL, -1, 0, 0, 1.0f );
    tl.m_length = fin + 2.6f;
    std::stable_sort( tl.m_cues.begin(), tl.m_cues.end(), []( const FsCueS &a, const FsCueS &c ) { return a.m_time < c.m_time; } );
    // The rhythm's taps come close: each takes only up to half the way to its neighbours, so a tap is never another's.
    for ( size_t i = 0; i < tl.m_cues.size(); ++i )
    {
        FsCueS &c = tl.m_cues[i];
        if ( c.m_kind != FsCueE::BEAT ) continue;
        float before = 9.0f, after = 9.0f;
        for ( size_t j = i; j-- > 0; )
            if ( tl.m_cues[j].m_kind == FsCueE::BEAT )
            {
                before = c.m_time - tl.m_cues[j].m_time;
                break;
            }
        for ( size_t j = i + 1; j < tl.m_cues.size(); ++j )
            if ( tl.m_cues[j].m_kind == FsCueE::BEAT )
            {
                after = tl.m_cues[j].m_time - c.m_time;
                break;
            }
        c.m_open = std::min( c.m_open, 0.5f * before );
        c.m_late = std::min( c.m_late, 0.5f * after );
        c.m_good = std::min( c.m_good, std::min( c.m_open, c.m_late ) );
        c.m_perfect = std::min( c.m_perfect, c.m_good * 0.6f );
    }
    return tl;
}

// ---------------------------------------------------------------------------------------------------------------------
// The performer.

void FsPerformer::begin( const FsTimelineS &tl )
{
    *this = FsPerformer();
    m_tl = tl;
    m_verdicts.assign( tl.m_cues.size(), FsVerdictS{} );
    m_judged.assign( tl.m_cues.size(), false );
    m_results.assign( tl.m_elements.size(), FsResultS{} );
}

int FsPerformer::element() const
{
    for ( size_t e = 0; e < m_tl.m_spans.size(); ++e )
        if ( m_time >= m_tl.m_spans[e].m_start && m_time < m_tl.m_spans[e].m_out ) return static_cast<int>( e );
    return -1;
}

void FsPerformer::shiftRest( int from, float by )
{
    const int e = m_tl.m_cues[static_cast<size_t>( from )].m_element;
    for ( size_t i = static_cast<size_t>( from ) + 1; i < m_tl.m_cues.size(); ++i )
        if ( m_tl.m_cues[i].m_element == e && !m_judged[i] ) m_tl.m_cues[i].m_time += by;
}

void FsPerformer::judge( int i, CueVerdictE v, float err )
{
    const size_t k = static_cast<size_t>( i );
    m_judged[k] = true;
    m_verdicts[k].m_verdict = v;
    m_verdicts[k].m_err = err;
    m_verdicts[k].m_at = m_time;
    m_lastJudged = i;
    const int e = m_tl.m_cues[k].m_element;
    if ( e < 0 ) return;
    for ( size_t j = 0; j < m_tl.m_cues.size(); ++j )
        if ( m_tl.m_cues[j].m_element == e && !m_judged[j] ) return;
    finish( e );
}

void FsPerformer::step( float dt, const FsHandsS &h )
{
    m_time += dt;
    const bool press = h.m_hold && !m_held;
    bool       release = !h.m_hold && m_held;
    if ( press ) m_pressAt = m_time;
    bool usePress = press, useLeft = h.m_left, useRight = h.m_right, useSecond = h.m_second;

    // The spin turns on: its speed falls off slowly without the rhythm.
    if ( m_spinning )
    {
        m_revs += m_rate * dt;
        m_rate = std::max( 1.2f, m_rate - 0.05f * dt );
    }

    const int n = static_cast<int>( m_tl.m_cues.size() );
    // A spin or a spiral let go before its ring: it ends here (a spin's rings still to come are lost).
    if ( release && ( m_spinning || m_spiral ) )
        for ( int i = m_first; i < n; ++i )
        {
            const FsCueS &c = m_tl.m_cues[static_cast<size_t>( i )];
            if ( m_judged[static_cast<size_t>( i )] ) continue;
            // Only the first exit or spiral's end coming counts; once its ring is open the loop below takes it.
            const bool mineExit = c.m_kind == FsCueE::EXIT && m_spinning && m_spinElement == c.m_element;
            const bool mineOut = c.m_kind == FsCueE::SPIRAL_OUT && m_spiral;
            if ( ( mineExit || mineOut ) && m_time >= c.m_time - c.m_open ) break;
            if ( mineExit )
            {
                m_spinning = false;
                m_spinTo = m_time;
                release = false;
                for ( int j = m_first; j < n; ++j )
                    if ( !m_judged[static_cast<size_t>( j )] && m_tl.m_cues[static_cast<size_t>( j )].m_element == c.m_element && j != i )
                        judge( j, CueVerdictE::NONE, 0.0f );
                judge( i, CueVerdictE::EARLY, c.m_time - m_time );
                break;
            }
            if ( mineOut )
            {
                m_spiral = false;
                release = false;
                judge( i, CueVerdictE::EARLY, c.m_time - m_time );
                break;
            }
        }
    for ( int i = m_first; i < n; ++i )
    {
        if ( m_judged[static_cast<size_t>( i )] ) continue;
        const FsCueS &c = m_tl.m_cues[static_cast<size_t>( i )];
        if ( m_time < c.m_time - c.m_open - 2.0f ) break;
        if ( m_time < c.m_time - c.m_open ) continue;
        const float      until = c.m_time - m_time;
        const CueWindowS win = { c.m_perfect, c.m_good, c.m_open, 0.8f };
        const bool       expired = m_time > c.m_time + c.m_late;
        FsResultS       &r = m_results[static_cast<size_t>( std::max( c.m_element, 0 ) )];
        switch ( c.m_kind )
        {
        case FsCueE::TAKEOFF:
            if ( release && m_pressAt <= m_time - 0.05f )
            {
                judge( i, cueJudge( until, win ), until );
                release = false;
                m_jumpElement = c.m_element;
                if ( c.m_sub == 0 ) m_takeoff[1] = m_landed[1] = -1.0f;
                m_takeoff[c.m_sub] = m_time;
                m_landed[c.m_sub] = -1.0f;
                shiftRest( i, -until );
            }
            else if ( expired )
            {
                m_jumpElement = c.m_element;
                if ( c.m_sub == 0 ) m_takeoff[1] = m_landed[1] = -1.0f;
                if ( m_held )
                {
                    // Held through the ring: the take-off comes late, by itself.
                    judge( i, CueVerdictE::LATE, -c.m_late );
                    m_takeoff[c.m_sub] = m_time;
                    m_landed[c.m_sub] = -1.0f;
                    shiftRest( i, c.m_late );
                }
                else
                {
                    // Never loaded: the skater opens up into a single (or, a combination's second jump, leaves it out).
                    judge( i, CueVerdictE::NONE, 0.0f );
                    r.m_land[c.m_sub] = FsLandE::POPPED;
                    m_takeoff[c.m_sub] = c.m_sub == 0 ? m_time : -1.0f;
                    m_landed[c.m_sub] = c.m_sub == 0 ? m_time + 0.40f : -1.0f;
                    for ( int j = i + 1; j < n; ++j )
                        if ( !m_judged[static_cast<size_t>( j )] && m_tl.m_cues[static_cast<size_t>( j )].m_element == c.m_element &&
                             ( c.m_sub == 1 || m_tl.m_cues[static_cast<size_t>( j )].m_sub >= c.m_sub ) )
                        {
                            if ( m_tl.m_cues[static_cast<size_t>( j )].m_sub == 1 ) r.m_land[1] = FsLandE::POPPED;
                            judge( j, CueVerdictE::NONE, 0.0f );
                        }
                }
            }
            break;
        case FsCueE::LAND:
            if ( usePress || expired )
            {
                judge( i, usePress ? cueJudge( until, win ) : CueVerdictE::NONE, usePress ? until : 0.0f );
                usePress = false;
                m_landed[c.m_sub] = c.m_time;   // the blade comes down when it comes down; the press is the landing's quality
            }
            break;
        case FsCueE::ENTRY:
            if ( usePress )
            {
                const CueVerdictE v = cueJudge( until, win );
                judge( i, v, until );
                usePress = false;
                m_spinning = true;
                m_spinElement = c.m_element;
                m_spinFrom = m_time;
                m_spinTo = -1.0f;
                m_rate = 2.3f + 0.5f * quality( v );
                m_revs = 0.0f;
                m_stage = 0;
                m_travel = v == CueVerdictE::PERFECT ? 0.0f : 0.15f;
            }
            else if ( expired )
            {
                // Never entered: the spin is not skated.
                r.m_missed = true;
                for ( int j = i; j < n; ++j )
                    if ( !m_judged[static_cast<size_t>( j )] && m_tl.m_cues[static_cast<size_t>( j )].m_element == c.m_element )
                        judge( j, CueVerdictE::NONE, 0.0f );
            }
            break;
        case FsCueE::BEAT:
        {
            const bool tap = useLeft || useRight;
            if ( tap )
            {
                const int         side = useLeft && !useRight ? 0 : useRight && !useLeft ? 1 : c.m_side;
                const CueVerdictE v = side == c.m_side ? cueJudge( until, win ) : CueVerdictE::WRONG_SIDE;
                judge( i, v, until );
                useLeft = useRight = false;
                m_stepSide = side;
                m_stepAt = m_time;
                m_stepAccent = c.m_accent;
                m_combo = hit( v ) ? m_combo + 1 : 0;
                if ( m_spinning && m_spinElement == c.m_element )
                {
                    m_rate = clampf( m_rate + ( v == CueVerdictE::PERFECT ? 0.20f : hit( v ) ? 0.07f : -0.25f ), 1.2f, 4.4f );
                    m_travel = clampf( m_travel + ( v == CueVerdictE::PERFECT ? -0.06f : hit( v ) ? -0.02f : 0.07f ), 0.0f, 1.0f );
                }
            }
            else if ( expired )
            {
                judge( i, CueVerdictE::NONE, 0.0f );
                m_combo = 0;
                if ( m_spinning && m_spinElement == c.m_element )
                {
                    m_rate = clampf( m_rate - 0.45f, 1.2f, 4.4f );
                    m_travel = clampf( m_travel + 0.12f, 0.0f, 1.0f );
                }
            }
            break;
        }
        case FsCueE::CHANGE:
            if ( useSecond || expired )
            {
                const CueVerdictE v = useSecond ? cueJudge( until, win ) : CueVerdictE::NONE;
                judge( i, v, useSecond ? until : 0.0f );
                useSecond = false;
                // A combination changes its position anyway (a missed ring: late and without credit); a single
                // position's variation only when it is met.
                const FsElementS &el = m_tl.m_elements[static_cast<size_t>( c.m_element )];
                if ( m_spinning && ( el.m_spin == FsSpinE::COMBO || hit( v ) ) ) m_stage = std::min( m_stage + 1, 2 );
            }
            break;
        case FsCueE::EXIT:
            if ( release || expired )
            {
                judge( i, release ? cueJudge( until, win ) : CueVerdictE::NONE, release ? until : 0.0f );
                release = false;
                m_spinning = false;
                m_spinTo = m_time;
            }
            break;
        case FsCueE::SPIRAL_IN:
            if ( usePress || expired )
            {
                judge( i, usePress ? cueJudge( until, win ) : CueVerdictE::NONE, usePress ? until : 0.0f );
                m_spiral = usePress;
                usePress = false;
            }
            break;
        case FsCueE::SPIRAL_OUT:
            if ( ( release && m_spiral ) || expired )
            {
                judge( i, release && m_spiral ? cueJudge( until, win ) : CueVerdictE::NONE, release ? until : 0.0f );
                release = false;
                m_spiral = false;
            }
            break;
        case FsCueE::FINAL:
            if ( usePress || expired )
            {
                judge( i, usePress ? cueJudge( until, win ) : CueVerdictE::NONE, usePress ? until : 0.0f );
                usePress = false;
                m_finalAt = std::min( m_time, c.m_time + 0.05f );
            }
            break;
        }
    }
    while ( m_first < n && m_judged[static_cast<size_t>( m_first )] ) ++m_first;
    m_held = h.m_hold;
}

void FsPerformer::finish( int e )
{
    FsResultS        &r = m_results[static_cast<size_t>( e )];
    const FsElementS &el = m_tl.m_elements[static_cast<size_t>( e )];
    r.m_done = true;
    // The element's rings: their mean quality and the hits.
    std::vector<int> mine;
    for ( size_t i = 0; i < m_tl.m_cues.size(); ++i )
        if ( m_tl.m_cues[i].m_element == e ) mine.push_back( static_cast<int>( i ) );
    float sum = 0.0f;
    for ( int i : mine )
    {
        const CueVerdictE v = m_verdicts[static_cast<size_t>( i )].m_verdict;
        sum += quality( v );
        r.m_hits += hit( v ) ? 1 : 0;
        r.m_perfect += v == CueVerdictE::PERFECT ? 1 : 0;
    }
    r.m_cues = static_cast<int>( mine.size() );
    r.m_quality = mine.empty() ? 0.0f : sum / static_cast<float>( mine.size() );
    auto cueOf = [&]( FsCueE kind, int sub ) -> int
    {
        for ( int i : mine )
            if ( m_tl.m_cues[static_cast<size_t>( i )].m_kind == kind && m_tl.m_cues[static_cast<size_t>( i )].m_sub == sub ) return i;
        return -1;
    };

    switch ( el.m_kind )
    {
    case FsElemE::JUMP:
    case FsElemE::COMBO:
    {
        const int jumps = el.m_kind == FsElemE::COMBO ? 2 : 1;
        float     goe[2] = {};
        std::string code;
        r.m_base = 0.0f;
        for ( int j = 0; j < jumps; ++j )
        {
            const int    ti = cueOf( FsCueE::TAKEOFF, j ), li = cueOf( FsCueE::LAND, j );
            if ( ti < 0 || li < 0 ) continue;
            const FsCueS &tc = m_tl.m_cues[static_cast<size_t>( ti )], &lc = m_tl.m_cues[static_cast<size_t>( li )];
            const FsVerdictS &tv = m_verdicts[static_cast<size_t>( ti )], &lv = m_verdicts[static_cast<size_t>( li )];
            FsJumpS jump = el.m_jump[j];
            if ( r.m_land[j] == FsLandE::POPPED )
            {
                // Opened up: a single (nothing if a single was planned, or a combination's second jump).
                if ( j == 1 ) continue;
                jump.m_turns = jump.m_turns > 1 ? 1 : 0;
                r.m_turns[j] = jump.m_turns;
                r.m_base += jumpBase( jump );
                goe[j] = -1.5f;
                if ( jump.m_turns > 0 ) code += jumpCode( jump );
                continue;
            }
            if ( j == 1 ) r.m_second = true;
            // The take-off's timing: the rotations it gives.
            const float d = std::fabs( tv.m_err );
            int         under = 0;
            if ( tv.m_verdict == CueVerdictE::PERFECT || tv.m_verdict == CueVerdictE::GOOD )
                under = 0;
            else if ( d <= 1.6f * tc.m_good )
                under = 1;
            else if ( d <= 2.4f * tc.m_good )
                under = 2;
            else
                under = 3;
            // The landing's timing.
            FsLandE           land = FsLandE::CLEAN;
            const CueVerdictE v = lv.m_verdict;
            const float       e2 = std::fabs( lv.m_err );
            if ( v == CueVerdictE::NONE )
                land = FsLandE::FALL;
            else if ( v == CueVerdictE::EARLY )
                land = e2 <= 1.7f * lc.m_good ? FsLandE::TWOFOOT : FsLandE::FALL;
            else if ( v == CueVerdictE::LATE )
                land = e2 <= 1.7f * lc.m_good ? FsLandE::STEPOUT : FsLandE::FALL;
            // Short of rotation the landing is hard to hold.
            if ( under >= 2 && land == FsLandE::CLEAN && v != CueVerdictE::PERFECT ) land = FsLandE::STEPOUT;
            if ( under == 3 && ( land == FsLandE::STEPOUT || land == FsLandE::TWOFOOT ) && v != CueVerdictE::GOOD ) land = FsLandE::FALL;
            r.m_land[j] = land;
            r.m_under[j] = under;
            if ( under == 3 ) jump.m_turns -= 1;
            r.m_turns[j] = jump.m_turns;
            r.m_base += jumpBase( jump ) * ( under == 2 ? 0.8f : 1.0f );
            if ( land == FsLandE::FALL )
            {
                r.m_fall = true;
                goe[j] = -5.0f;
            }
            else
            {
                static constexpr float UnderCost[4] = { 0.0f, 1.2f, 2.0f, 2.8f };
                const float take = tv.m_verdict == CueVerdictE::PERFECT ? 1.6f : tv.m_verdict == CueVerdictE::GOOD ? 0.7f : 0.0f;
                const float down = land == FsLandE::CLEAN ? ( v == CueVerdictE::PERFECT ? 1.6f : 0.6f ) : land == FsLandE::STEPOUT ? -2.6f : -2.8f;
                const float flow = tv.m_verdict == CueVerdictE::PERFECT && v == CueVerdictE::PERFECT ? 0.8f : 0.0f;
                goe[j] = clampf( take + down + flow - UnderCost[under], -5.0f, 5.0f );
            }
            if ( !code.empty() ) code += "+";
            code += jumpCode( jump ) + ( under == 1 ? "q" : under == 2 ? "<" : under == 3 ? "<<" : "" );
        }
        r.m_goe = jumps == 2 && r.m_second ? 0.6f * std::min( goe[0], goe[1] ) + 0.4f * std::max( goe[0], goe[1] ) : goe[0];
        if ( r.m_fall ) r.m_goe = -5.0f;
        r.m_code = code.empty() ? std::string( "\xE2\x80\x93" ) : code;
        break;
    }
    case FsElemE::SPIN:
    {
        if ( r.m_missed )
        {
            r.m_base = 0.0f;
            r.m_code = elementCode( el, 0 ).substr( 0, elementCode( el, 0 ).size() - 1 ) + " \xE2\x80\x93";
            r.m_goe = 0.0f;
            break;
        }
        float beatSum = 0.0f;
        int   beats = 0, done = 0, changes = 0;
        for ( int i : mine )
        {
            const FsCueS     &c = m_tl.m_cues[static_cast<size_t>( i )];
            const CueVerdictE v = m_verdicts[static_cast<size_t>( i )].m_verdict;
            if ( c.m_kind == FsCueE::BEAT )
            {
                ++beats;
                beatSum += quality( v );
                done += v != CueVerdictE::NONE ? 1 : 0;
            }
            if ( c.m_kind == FsCueE::CHANGE && hit( v ) ) ++changes;
        }
        const float       acc = beats > 0 ? beatSum / static_cast<float>( beats ) : 0.0f;
        const CueVerdictE entry = m_verdicts[static_cast<size_t>( cueOf( FsCueE::ENTRY, 0 ) )].m_verdict;
        const int         xi = cueOf( FsCueE::EXIT, 0 );
        const CueVerdictE exit = xi >= 0 ? m_verdicts[static_cast<size_t>( xi )].m_verdict : CueVerdictE::NONE;
        int level = ( acc >= 0.55f ? 1 : 0 ) + ( acc >= 0.8f ? 1 : 0 ) + std::min( changes, el.m_spin == FsSpinE::COMBO ? 2 : 1 ) +
                    ( entry == CueVerdictE::PERFECT ? 1 : 0 );
        level = std::clamp( level, 0, 4 );
        if ( done * 2 < beats ) level = std::min( level, 1 );
        r.m_level = level;
        r.m_revs = m_spinElement == e ? m_revs : 0.0f;
        r.m_base = spinBase( el.m_spin, level );
        const float in = entry == CueVerdictE::PERFECT ? 0.5f : entry == CueVerdictE::GOOD ? 0.2f : -0.5f;
        const float out = exit == CueVerdictE::PERFECT ? 0.8f : exit == CueVerdictE::GOOD ? 0.3f : exit == CueVerdictE::LATE ? -0.5f : -1.0f;
        r.m_goe = clampf( ( acc - 0.6f ) * 5.0f + in + out - 1.5f * m_travel, -5.0f, 5.0f );
        r.m_code = elementCode( el, level );
        break;
    }
    case FsElemE::STEPS:
    {
        int longest = 0, run = 0;
        for ( int i : mine )
        {
            run = hit( m_verdicts[static_cast<size_t>( i )].m_verdict ) ? run + 1 : 0;
            longest = std::max( longest, run );
        }
        r.m_combo = longest;
        const float acc = r.m_quality;
        int         level = acc < 0.35f ? 0 : acc < 0.55f ? 1 : acc < 0.72f ? 2 : acc < 0.86f ? 3 : 4;
        if ( level == 4 && longest * 10 < r.m_cues * 6 ) level = 3;
        r.m_level = level;
        r.m_base = stepsBase( level );
        r.m_goe = clampf( ( acc - 0.62f ) * 7.0f + ( static_cast<float>( longest ) / std::max( 1, r.m_cues ) - 0.5f ), -5.0f, 5.0f );
        r.m_code = elementCode( el, level );
        break;
    }
    case FsElemE::CHOREO:
        r.m_missed = r.m_quality < 0.1f;
        r.m_base = r.m_missed ? 0.0f : choreoBase();
        r.m_goe = r.m_missed ? 0.0f : clampf( ( r.m_quality - 0.6f ) * 7.0f, -5.0f, 5.0f );
        r.m_code = r.m_missed ? std::string( "ChSq \xE2\x80\x93" ) : elementCode( el );
        break;
    }
    if ( r.m_fall ) ++m_falls;
}

// ---------------------------------------------------------------------------------------------------------------------
// The simulated hands.

void FsPilot::begin( const FsPilotS &p, unsigned seed )
{
    m_p = p;
    m_rng.reseed( seed * 2654435761u + 11u );
    m_acts.clear();
    m_planned.clear();
    m_hold = false;
}

FsHandsS FsPilot::hands( const FsPerformer &perf, float dt )
{
    const FsTimelineS &tl = perf.timeline();
    const float        now = perf.time() + dt;   // the step about to be made
    if ( m_planned.size() != tl.m_cues.size() ) m_planned.assign( tl.m_cues.size(), false );
    auto plan = [&]( float at, int kind )
    {
        const ActS a = { at, kind };
        m_acts.insert( std::upper_bound( m_acts.begin(), m_acts.end(), a, []( const ActS &x, const ActS &y ) { return x.m_at < y.m_at; } ), a );
    };
    for ( int i = perf.nextCue(); i < static_cast<int>( tl.m_cues.size() ); ++i )
    {
        const FsCueS &c = tl.m_cues[static_cast<size_t>( i )];
        if ( c.m_time > now + 1.0f ) break;
        if ( m_planned[static_cast<size_t>( i )] || perf.judged( i ) ) continue;
        const float lead = c.m_kind == FsCueE::TAKEOFF ? 0.8f : 0.4f;
        if ( now < c.m_time - lead ) continue;
        // A landing is known once its jump has left the ice, a combination's second take-off once the first is down.
        const bool mine = perf.jumpElement() == c.m_element;
        if ( c.m_kind == FsCueE::LAND && ( !mine || perf.takeoffAt( c.m_sub ) < 0.0f ) ) continue;
        if ( c.m_kind == FsCueE::TAKEOFF && c.m_sub == 1 && ( !mine || perf.landAt( 0 ) < 0.0f ) ) continue;
        m_planned[static_cast<size_t>( i )] = true;
        if ( m_p.m_idle || m_rng.uniform() < m_p.m_miss ) continue;
        const float err = m_p.m_uniform ? m_rng.range( -m_p.m_error, m_p.m_error ) : m_rng.normal() * m_p.m_error;
        const float at = c.m_time + err;
        switch ( c.m_kind )
        {
        case FsCueE::TAKEOFF:
            plan( std::max( now, c.m_time - 0.45f ), 0 );
            plan( at, 1 );
            break;
        case FsCueE::LAND:
        {
            plan( at, 0 );
            // In a combination the press is held into the second take-off.
            const bool combo = i + 1 < static_cast<int>( tl.m_cues.size() ) && tl.m_cues[static_cast<size_t>( i ) + 1].m_kind == FsCueE::TAKEOFF &&
                               tl.m_cues[static_cast<size_t>( i ) + 1].m_element == c.m_element;
            if ( !combo ) plan( at + 0.12f, 1 );
            break;
        }
        case FsCueE::ENTRY:
        case FsCueE::SPIRAL_IN: plan( at, 0 ); break;
        case FsCueE::EXIT:
        case FsCueE::SPIRAL_OUT: plan( at, 1 ); break;
        case FsCueE::BEAT: plan( at, c.m_side == 0 ? 2 : 3 ); break;
        case FsCueE::CHANGE: plan( at, 4 ); break;
        case FsCueE::FINAL:
            plan( at, 0 );
            plan( at + 0.2f, 1 );
            break;
        }
    }
    FsHandsS h;
    while ( !m_acts.empty() && m_acts.front().m_at <= now )
    {
        switch ( m_acts.front().m_kind )
        {
        case 0: m_hold = true; break;
        case 1: m_hold = false; break;
        case 2: h.m_left = true; break;
        case 3: h.m_right = true; break;
        default: h.m_second = true; break;
        }
        m_acts.erase( m_acts.begin() );
        // A press and its release in one step would never be seen: the release waits for the next step.
        if ( !m_acts.empty() && m_acts.front().m_kind == 1 && m_hold && !perf.held() ) break;
    }
    h.m_hold = m_hold;
    return h;
}

// ---------------------------------------------------------------------------------------------------------------------
// The judges.

float componentFactor( FsSegmentE seg, bool female )
{
    switch ( seg )
    {
    case FsSegmentE::SHORT: return female ? 1.33f : 1.67f;
    case FsSegmentE::FREE: return female ? 2.67f : 3.33f;
    default: return 1.0f;
    }
}

float trimmedMean( const float marks[9] )
{
    float lo = marks[0], hi = marks[0], sum = 0.0f;
    for ( int i = 0; i < 9; ++i )
    {
        lo = std::min( lo, marks[i] );
        hi = std::max( hi, marks[i] );
        sum += marks[i];
    }
    return ( sum - lo - hi ) / 7.0f;
}

FsScoreS judgeProgram( const FsPerformer &perf, bool female, Rng &rng, std::vector<FsResultS> &out )
{
    FsScoreS           s;
    const FsTimelineS &tl = perf.timeline();
    out = perf.results();
    for ( FsResultS &r : out )
    {
        s.m_base += r.m_base;
        if ( r.m_fall ) ++s.m_falls;
        if ( r.m_base <= 0.0f )
        {
            r.m_judged = 0.0f;
            r.m_score = 0.0f;
            continue;
        }
        // Nine judges see the same element a little differently; whole grades, the extremes struck.
        float marks[9];
        for ( float &m : marks ) m = clampf( std::round( r.m_goe + rng.normal() * 0.6f ), -5.0f, 5.0f );
        if ( r.m_fall )
            for ( float &m : marks ) m = -5.0f;
        r.m_judged = std::round( trimmedMean( marks ) * 100.0f ) / 100.0f;
        r.m_score = std::round( r.m_base * ( 1.0f + r.m_judged / 10.0f ) * 100.0f ) / 100.0f;
        s.m_tes += r.m_score;
    }
    // The components from the rings: all of them (skating skills), the rhythm's (composition), the rhythm, the closing
    // pose and the steps' runs (presentation); the falls cost.
    float all = 0.0f, rhythm = 0.0f, finalQ = 0.0f;
    int   nAll = 0, nRhythm = 0;
    for ( size_t i = 0; i < tl.m_cues.size(); ++i )
    {
        const float q = quality( perf.verdict( static_cast<int>( i ) ).m_verdict );
        all += q;
        ++nAll;
        const FsCueE k = tl.m_cues[i].m_kind;
        if ( k == FsCueE::BEAT || k == FsCueE::CHANGE || k == FsCueE::SPIRAL_IN || k == FsCueE::SPIRAL_OUT )
        {
            rhythm += q;
            ++nRhythm;
        }
        if ( k == FsCueE::FINAL ) finalQ = q;
    }
    const float A = nAll ? all / static_cast<float>( nAll ) : 0.0f, R = nRhythm ? rhythm / static_cast<float>( nRhythm ) : 0.0f;
    float       runs = 0.5f;
    int         skated = 0;
    for ( size_t e = 0; e < out.size(); ++e )
    {
        if ( tl.m_elements[e].m_kind == FsElemE::STEPS && out[e].m_cues > 0 ) runs = static_cast<float>( out[e].m_combo ) / static_cast<float>( out[e].m_cues );
        skated += out[e].m_base > 0.0f ? 1 : 0;
    }
    const float whole = out.empty() ? 1.0f : static_cast<float>( skated ) / static_cast<float>( out.size() );
    const float falls = static_cast<float>( s.m_falls );
    const float want[3] = { 1.5f + 8.3f * std::pow( A, 0.9f ) - 0.35f * falls,
                            1.5f + 8.3f * std::pow( R, 0.9f ) - 2.0f * ( 1.0f - whole ),
                            1.5f + 8.3f * std::pow( clampf( 0.55f * R + 0.25f * finalQ + 0.2f * runs, 0.0f, 1.0f ), 0.9f ) - 0.5f * falls };
    const float factor = componentFactor( tl.m_segment, female );
    for ( int k = 0; k < 3; ++k )
    {
        float marks[9];
        for ( float &m : marks ) m = clampf( quarter( want[k] + rng.normal() * 0.3f ), 0.25f, 10.0f );
        s.m_comp[k] = std::round( trimmedMean( marks ) * 100.0f ) / 100.0f;
        s.m_pcs += s.m_comp[k] * factor;
    }
    s.m_pcs = std::round( s.m_pcs * 100.0f ) / 100.0f;
    s.m_tes = std::round( s.m_tes * 100.0f ) / 100.0f;
    s.m_deductions = falls;
    s.m_total = std::max( 0.0f, s.m_tes + s.m_pcs - s.m_deductions );
    return s;
}

FsScoreS simulateProgram( const std::vector<FsElementS> &elements, int music, FsSegmentE seg, int difficulty,
                          const FsPilotS &pilot, bool female, unsigned seed, std::vector<FsResultS> *results )
{
    FsPerformer perf;
    perf.begin( buildTimeline( elements, music, seg, difficulty ) );
    FsPilot hands;
    hands.begin( pilot, seed );
    constexpr float dt = 1.0f / 120.0f;
    while ( !perf.over() ) perf.step( dt, hands.hands( perf, dt ) );
    Rng                    judges( seed * 7u + 3u );
    std::vector<FsResultS> out;
    const FsScoreS         s = judgeProgram( perf, female, judges, out );
    if ( results ) *results = out;
    return s;
}

// ---------------------------------------------------------------------------------------------------------------------
// The competition.

float fieldSkill( int difficulty, int rank, int count )
{
    static constexpr float Lo[3] = { 0.06f, 0.26f, 0.62f }, Hi[3] = { 0.70f, 0.92f, 1.0f };
    const int   d = std::clamp( difficulty, 0, 2 );
    const float f = count > 1 ? static_cast<float>( rank ) / static_cast<float>( count - 1 ) : 0.0f;
    return lerpf( Hi[d], Lo[d], std::pow( f, 0.85f ) );
}

FsScoreS computerProgram( const FsSkaterS &s, FsSegmentE seg, bool female, int difficulty, unsigned seed, std::string &best )
{
    const std::vector<FsElementS> elements = suggestedProgram( seg, female, s.m_skill );
    FsPilotS                      p;
    p.m_error = lerpf( 0.16f, 0.025f, clampf( s.m_skill, 0.0f, 1.0f ) );
    p.m_miss = lerpf( 0.05f, 0.0f, clampf( s.m_skill, 0.0f, 1.0f ) );
    std::vector<FsResultS> res;
    const FsScoreS         score = simulateProgram( elements, static_cast<int>( seed % fsMusic().size() ), seg, difficulty, p, female, seed, &res );
    best.clear();
    float top = -1.0f;
    for ( size_t e = 0; e < res.size(); ++e )
    {
        const FsElemE k = elements[e].m_kind;
        if ( ( k == FsElemE::JUMP || k == FsElemE::COMBO ) && !res[e].m_fall && res[e].m_base > top )
        {
            top = res[e].m_base;
            best = res[e].m_code;
        }
    }
    return score;
}

}   // namespace coldgold
