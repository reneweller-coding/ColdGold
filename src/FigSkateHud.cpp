/**
 * @file FigSkateHud.cpp
 * @brief Figure skating's display: the programme's choice, the rings on the music (on the screen and on the ice), the
 *        elements' lines, the spin's turns and the steps' combo, the kiss and cry's marks, the standings; the guide
 *        text, the menu entry and its "Erste Schritte".
 * @author Rene Weller
 */
#include "FigSkate.h"

#include "Commentary.h"
#include "Lang.h"
#include "MathUtil.h"
#include "Race.h"
#include "Resort.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

const Color Glass = { 10, 18, 34, 200 };     ///< the panels
const Color Ink = { 250, 250, 252, 255 };    ///< text
const Color Dim = { 170, 182, 200, 255 };    ///< quieter text
const Color Accent = { 255, 196, 40, 255 };  ///< what matters now

/**
 * @param[in] seg  a segment
 * @return its name
 */
const char *segmentName( FsSegmentE seg )
{
    switch ( seg )
    {
    case FsSegmentE::SHORT: return L( "Kurzprogramm", "Short programme" );
    case FsSegmentE::FREE: return L( "K\xC3\xBCr", "Free skating" );
    default: return L( "K\xC3\xBCr-H\xC3\xA4ppchen", "Free skate bite" );
    }
}

/**
 * @param[in] slot  a slot
 * @return what it is called in the choice
 */
const char *slotName( FsSlotE slot )
{
    switch ( slot )
    {
    case FsSlotE::JUMP: return L( "Sprung", "Jump" );
    case FsSlotE::AXEL: return "Axel";
    case FsSlotE::SOLO: return L( "Einzelsprung", "Solo jump" );
    case FsSlotE::COMBO: return L( "Kombination", "Combination" );
    case FsSlotE::SPIN: return L( "Pirouette", "Spin" );
    case FsSlotE::SPINCOMBO: return L( "Kombi-Pirouette", "Combo spin" );
    case FsSlotE::STEPS: return L( "Schrittfolge", "Step sequence" );
    default: return L( "Choreo-Sequenz", "Choreo sequence" );
    }
}

/**
 * @param[in] gamepad  a gamepad
 * @param[in] s        the settings (the keys)
 * @param[in] side     0 left, 1 right
 * @return what taps that side
 */
std::string sideKey( bool gamepad, const SettingsS &s, int side )
{
    if ( gamepad ) return triggerName( side == 1 );
    return keyName( s.m_keys[side == 0 ? KA_LEFT : KA_RIGHT] );
}

/**
 * @param[in] seg   a segment
 * @param[in] slot  its slot's index
 * @return the settings' key of the choice made there
 */
std::string choiceKey( FsSegmentE seg, int slot )
{
    return "figskate_" + std::to_string( static_cast<int>( seg ) ) + "_" + std::to_string( slot );
}

}   // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The choice.

void FigSkate::pickInput( SportContextS &c, const InputS &in )
{
    const FsSegmentE             seg = segment();
    const std::vector<FsSlotE>  &slots = segmentSlots( seg );
    std::vector<FsElementS>     &plan = m_plan[m_human][static_cast<int>( seg )];
    int                         &music = m_music[m_human][static_cast<int>( seg )];
    const int                    rows = static_cast<int>( slots.size() ) + 3;   // music, the slots, the suggestion, go
    // The settings keep the last choice of every slot (the first time: the suggestion).
    if ( m_phaseTime <= GetFrameTime() + 1e-4f && m_human == 0 )
        for ( size_t k = 0; k < slots.size() && k < plan.size(); ++k )
        {
            const int stored = static_cast<int>( c.m_settings.stat( choiceKey( seg, static_cast<int>( k ) ) ) + 0.5f ) - 1;
            const std::vector<FsElementS> &opts = slotOptions( slots[k] );
            if ( stored >= 0 && stored < static_cast<int>( opts.size() ) ) plan[k] = opts[static_cast<size_t>( stored )];
        }
    if ( in.m_up ) m_row = ( m_row + rows - 1 ) % rows;
    if ( in.m_down ) m_row = ( m_row + 1 ) % rows;
    const int dir = in.m_left ? -1 : in.m_right ? 1 : 0;
    if ( dir != 0 )
    {
        if ( m_row == 0 )
            music = ( music + dir + static_cast<int>( fsMusic().size() ) ) % static_cast<int>( fsMusic().size() );
        else if ( m_row <= static_cast<int>( slots.size() ) )
        {
            const size_t                   k = static_cast<size_t>( m_row - 1 );
            const std::vector<FsElementS> &opts = slotOptions( slots[k] );
            int                            at = 0;
            for ( size_t i = 0; i < opts.size(); ++i )
                if ( elementCode( opts[i] ) == elementCode( plan[k] ) ) at = static_cast<int>( i );
            at = std::clamp( at + dir, 0, static_cast<int>( opts.size() ) - 1 );
            plan[k] = opts[static_cast<size_t>( at )];
            if ( m_human == 0 ) c.m_settings.m_stats[choiceKey( seg, static_cast<int>( k ) )] = static_cast<float>( at + 1 );
        }
        c.m_audio.beep( false );
    }
    if ( in.m_jump.m_action && m_phaseTime > 0.35f )
    {
        if ( m_row == rows - 2 )
        {
            // The suggestion for the difficulty.
            plan = suggestedProgram( seg, m_female, suggestionSkill( m_difficulty ) );
            if ( m_human == 0 )
                for ( size_t k = 0; k < slots.size(); ++k ) c.m_settings.m_stats.erase( choiceKey( seg, static_cast<int>( k ) ) );
            m_row = rows - 1;
            c.m_audio.beep( false );
        }
        else
        {
            m_phase = PhaseE::INTRO;
            m_phaseTime = 0.0f;
            c.m_audio.beep( true );
            tutorialEvent( c, "go" );
        }
    }
}

void FigSkate::drawPick( SportContextS &c )
{
    Ui                          &ui = c.m_ui;
    const float                  s = Ui::scale();
    const float                  h = static_cast<float>( GetScreenHeight() );
    const FsSegmentE             seg = segment();
    const std::vector<FsSlotE>  &slots = segmentSlots( seg );
    const std::vector<FsElementS> &plan = m_plan[m_human][static_cast<int>( seg )];
    const int                    rows = static_cast<int>( slots.size() ) + 3;
    const float                  line = 31 * s, pw = 610 * s, ph = ( 150 + rows * 31 ) * s, px = 24 * s, py = std::max( 120 * s, h - ph - 24 * s );
    ui.panel( { px, py, pw, ph }, Glass );
    ui.text( std::string( segmentName( seg ) ) + L( "  \xC2\xB7  dein Programm", "  \xC2\xB7  your programme" ), px + 20 * s, py + 12 * s, 26 * s, Ink );
    ui.text( L( "hoch/runter w\xC3\xA4hlen, links/rechts \xC3\xA4ndern", "up/down to pick, left/right to change" ), px + 20 * s, py + 46 * s, 16 * s, Dim );
    float y = py + 78 * s;
    float total = 0.0f;
    for ( int r = 0; r < rows; ++r )
    {
        const bool me = r == m_row;
        if ( me ) DrawRectangleRounded( { px + 10 * s, y - 3 * s, pw - 20 * s, line - 2 * s }, 0.3f, 6, { 255, 196, 40, 46 } );
        const Color col = me ? Accent : Ink;
        if ( r == 0 )
        {
            const FsMusicS &m = fsMusic()[static_cast<size_t>( m_music[m_human][static_cast<int>( seg )] )];
            ui.text( L( "Musik", "Music" ), px + 24 * s, y, 19 * s, Dim );
            ui.text( std::string( me ? "\xE2\x80\xB9 " : "" ) + L( m.m_nameDe, m.m_nameEn ) + ( me ? " \xE2\x80\xBA" : "" ), px + 200 * s, y, 19 * s, col );
            ui.text( number( m.m_bpm, 0 ) + " BPM", px + pw - 24 * s, y, 17 * s, Dim, AlignE::RIGHT );
        }
        else if ( r <= static_cast<int>( slots.size() ) )
        {
            const FsElementS &e = plan[static_cast<size_t>( r - 1 )];
            const float       bv = plannedBase( e );
            total += bv;
            ui.text( slotName( slots[static_cast<size_t>( r - 1 )] ), px + 24 * s, y, 19 * s, Dim );
            std::string shown = elementCode( e ) + "  " + elementName( e );
            if ( ui.width( shown, 19 * s ) > 300 * s ) shown = elementCode( e );
            ui.text( std::string( me ? "\xE2\x80\xB9 " : "" ) + shown + ( me ? " \xE2\x80\xBA" : "" ), px + 200 * s, y, 19 * s, col );
            ui.text( number( bv, 2 ), px + pw - 24 * s, y, 18 * s, Ink, AlignE::RIGHT );
        }
        else if ( r == rows - 2 )
            ui.text( L( "Vorschlag f\xC3\xBCr deine Stufe \xC3\xBC" "bernehmen", "Take the suggestion for your level" ), px + 24 * s, y, 19 * s, col );
        else
            ui.text( std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": los!", ": go!" ), px + 24 * s, y, 21 * s, me ? Accent : Ink );
        y += line;
    }
    // The planned base value against the suggestion's: more is more risk.
    float suggested = 0.0f;
    for ( const FsElementS &e : suggestedProgram( seg, m_female, suggestionSkill( m_difficulty ) ) ) suggested += plannedBase( e );
    const float risk = total / std::max( suggested, 1.0f );
    const char *word = risk < 0.85f ? L( "sicher", "safe" ) : risk < 1.12f ? L( "ausgewogen", "balanced" ) : risk < 1.4f ? L( "riskant", "risky" ) : L( "sehr riskant", "very risky" );
    ui.text( std::string( L( "Basiswert ", "Base value " ) ) + number( total, 2 ) + "   \xC2\xB7   " + word, px + 24 * s, py + ph - 52 * s, 19 * s,
             risk < 1.12f ? goodColor() : risk < 1.4f ? warnColor() : badColor() );
    ui.text( L( "Schwerere Elemente: mehr Punkte, engere Ringe.", "Harder elements: more points, tighter rings." ), px + 24 * s, py + ph - 28 * s, 15 * s, Dim );
}

// ---------------------------------------------------------------------------------------------------------------------
// The rings.

void FigSkate::drawIceRing()
{
    // The next take-off or spin entry as a ring on the ice where the skater will be.
    const FsTimelineS &tl = m_perf.timeline();
    const float        t = m_perf.time();
    for ( int i = m_perf.nextCue(); i < static_cast<int>( tl.m_cues.size() ); ++i )
    {
        const FsCueS &cue = tl.m_cues[static_cast<size_t>( i )];
        if ( cue.m_time - t > 1.3f ) break;
        if ( m_perf.judged( i ) || ( cue.m_kind != FsCueE::TAKEOFF && cue.m_kind != FsCueE::ENTRY ) ) continue;
        Vector3       tan{};
        float         curve = 0.0f;
        const Vector3 at = pathAt( m_s + m_v * std::max( 0.0f, cue.m_time - t ), tan, curve );
        drawCueRing3D( at.x, at.z, 0.012f, cue.m_time - t, 1.3f, false );
        break;
    }
}

void FigSkate::drawRings( SportContextS &c )
{
    Ui                &ui = c.m_ui;
    const float        s = Ui::scale();
    const float        w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const FsTimelineS &tl = m_perf.timeline();
    const float        t = m_perf.time();
    const std::string  act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    const float        cx = w * 0.5f, cy = h - 120 * s;
    // The element on now: its name and base value over the rings, on glass (the ice behind is bright).
    const int e = m_perf.element();
    if ( e >= 0 )
    {
        const FsElementS &el = tl.m_elements[static_cast<size_t>( e )];
        const std::string name = elementName( el ) + "   " + number( plannedBase( el ), 2 );
        const float       tw = ui.width( name, 24 * s ) + 40 * s;
        ui.panel( { cx - tw * 0.5f, cy - 110 * s, tw, 36 * s }, { 10, 18, 34, 150 } );
        ui.text( name, cx, cy - 106 * s, 24 * s, Ink, AlignE::CENTER );
    }
    // The rings coming: the first one not over whose ring has begun to close, one beat at a time (and a spin's change
    // between its beats beside it).
    int  shown = 0;
    bool beat = false;
    for ( int i = m_perf.nextCue(); i < static_cast<int>( tl.m_cues.size() ) && shown < 2; ++i )
    {
        if ( m_perf.judged( i ) ) continue;
        const FsCueS &cue = tl.m_cues[static_cast<size_t>( i )];
        const float   until = cue.m_time - t;
        const float   lead = cue.m_kind == FsCueE::BEAT ? std::min( 0.8f, std::max( 0.45f, tl.m_beat * 1.4f ) ) : 0.9f;
        if ( until > lead ) break;
        if ( cue.m_kind == FsCueE::BEAT && beat ) continue;
        beat = beat || cue.m_kind == FsCueE::BEAT;
        CueS ring;
        ring.m_scale = s;
        ring.m_until = until;
        ring.m_lead = lead;
        ring.m_perfect = cue.m_perfect;
        ring.m_late = cue.m_good;
        const char *hint = "";
        std::string glyph = act;
        float       x = cx + ( shown == 1 ? 190 * s : 0.0f );
        switch ( cue.m_kind )
        {
        case FsCueE::TAKEOFF: hint = m_perf.held() ? L( "loslassen am Ring!", "let go on the ring!" ) : L( "dr\xC3\xBC" "cken und halten", "press and hold" ); break;
        case FsCueE::LAND: hint = L( "Landung", "landing" ); break;
        case FsCueE::ENTRY: hint = L( "dr\xC3\xBC" "cken und halten: Pirouette", "press and hold: spin" ); break;
        case FsCueE::EXIT: hint = L( "loslassen: Ausfahrt", "let go: exit" ); break;
        case FsCueE::CHANGE:
            glyph = second;
            hint = L( "Positionswechsel", "change position" );
            break;
        case FsCueE::SPIRAL_IN: hint = cue.m_sub == 0 ? L( "halten: Spirale", "hold: spiral" ) : L( "halten: Mond", "hold: spread eagle" ); break;
        case FsCueE::SPIRAL_OUT: hint = L( "loslassen", "let go" ); break;
        case FsCueE::FINAL: hint = L( "Schlusspose!", "closing pose!" ); break;
        case FsCueE::BEAT:
        {
            // Both sides' caps, the one to tap lit, the ring round it.
            const float dx = 62 * s;
            for ( int side = 0; side < 2; ++side )
                drawCueGlyph( ui, { x + ( side == 0 ? -dx : dx ), cy }, s, sideKey( c.m_gamepad, c.m_settings, side ), side == cue.m_side, 70.0f );
            x += cue.m_side == 0 ? -dx : dx;
            ring.m_centre = { x, cy };
            drawCue( ring );
            hint = cue.m_accent ? L( "Akzent!", "accent!" ) : "";
            if ( *hint ) ui.text( hint, x, cy + 40 * s, 18 * s, Accent, AlignE::CENTER );
            ++shown;
            continue;
        }
        }
        drawCueGlyph( ui, { x, cy }, s, glyph, true, 96.0f );
        ring.m_centre = { x, cy };
        drawCue( ring );
        ui.text( hint, x, cy + 40 * s, 18 * s, Accent, AlignE::CENTER );
        // The take-off's load: a bar filling while the action is held.
        if ( cue.m_kind == FsCueE::TAKEOFF && m_perf.held() )
        {
            const float f = clampf( m_perf.heldFor() / 0.35f, 0.0f, 1.0f );
            DrawRectangleRounded( { x - 40 * s, cy - 54 * s, 80 * s, 7 * s }, 1.0f, 4, { 40, 50, 70, 220 } );
            DrawRectangleRounded( { x - 40 * s, cy - 54 * s, 80 * s * f, 7 * s }, 1.0f, 4, Accent );
        }
        ++shown;
        if ( cue.m_kind != FsCueE::CHANGE ) break;
    }
    drawCueVerdict( ui, m_verdict, m_verdictAge, cx, cy - 66 * s, s );
    // The spin's turns and speed, the steps' combo.
    if ( m_perf.spinning() )
    {
        const float rate = m_perf.spinRate();
        const float px = cx + 300 * s, py = cy - 60 * s;
        ui.panel( { px, py, 170 * s, 58 * s }, { 10, 18, 34, 150 } );
        ui.text( std::string( L( "Tempo ", "Speed " ) ) + number( rate, 1 ) + L( " U/s", " rev/s" ), px + 85 * s, py + 6 * s, 18 * s,
                 rate > 3.0f ? goodColor() : rate > 2.2f ? Ink : warnColor(), AlignE::CENTER );
        const float f = clampf( ( rate - 1.2f ) / 3.0f, 0.0f, 1.0f );
        DrawRectangleRounded( { px + 35 * s, py + 36 * s, 100 * s, 7 * s }, 1.0f, 4, { 40, 50, 70, 220 } );
        DrawRectangleRounded( { px + 35 * s, py + 36 * s, 100 * s * f, 7 * s }, 1.0f, 4, rate > 3.0f ? goodColor() : Accent );
    }
    if ( e >= 0 && ( tl.m_elements[static_cast<size_t>( e )].m_kind == FsElemE::STEPS ) && m_perf.combo() > 1 )
        ui.text( std::string( L( "Kombo \xC3\x97", "Combo \xC3\x97" ) ) + std::to_string( m_perf.combo() ), cx + 300 * s, cy - 50 * s, 30 * s,
                 m_perf.combo() >= 8 ? goodColor() : Accent );
}

// ---------------------------------------------------------------------------------------------------------------------
// The display.

void FigSkate::drawHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    if ( m_drill && m_phase != PhaseE::SKATE && m_phase != PhaseE::PICK ) {}
    // The rink, the segment, the skater.
    ui.panel( { 24 * s, 24 * s, 520 * s, 84 * s }, Glass );
    ui.text( std::string( L( "Eiskunstlauf \xC2\xB7 ", "Figure skating \xC2\xB7 " ) ) + L( m_rink.m_nameDe, m_rink.m_nameEn ), 40 * s, 32 * s, 26 * s, Ink );
    std::string sub = std::string( segmentName( segment() ) ) + "  \xC2\xB7  " + ( m_female ? L( "Damen", "Women" ) : L( "Herren", "Men" ) );
    if ( m_players > 1 || m_phase != PhaseE::STANDINGS ) sub += "  \xC2\xB7  " + Race::humanName( m_human, m_players );
    ui.text( sub, 40 * s, 68 * s, 20 * s, Accent );

    switch ( m_phase )
    {
    case PhaseE::PICK:
        if ( m_demo )
            ui.text( elementCode( m_plan[m_human][static_cast<int>( segment() )].empty() ? FsElementS{} : m_plan[m_human][static_cast<int>( segment() )].front() ) + " \xE2\x80\xA6",
                     w * 0.5f, h - 90 * s, 30 * s, Accent, AlignE::CENTER );
        else
            drawPick( c );
        return;
    case PhaseE::INTRO:
    {
        // The name card as the skater glides to the start.
        const int me = m_order[static_cast<size_t>( std::min( m_turn, static_cast<int>( m_order.size() ) - 1 ) )];
        const FsSkaterS &sk = m_field[static_cast<size_t>( me )];
        const float a = smooth01( m_phaseTime / 0.4f );
        ui.panel( { w * 0.5f - 300 * s, h - 150 * s, 600 * s, 96 * s }, { 10, 18, 34, static_cast<unsigned char>( 200 * a ) } );
        ui.text( sk.m_name, w * 0.5f, h - 140 * s, 34 * s, Fade( Ink, a ), AlignE::CENTER );
        const FsMusicS &mu = fsMusic()[static_cast<size_t>( m_music[m_human][static_cast<int>( segment() )] )];
        ui.text( std::string( L( "Startnummer ", "Start number " ) ) + std::to_string( sk.m_order[std::min( m_seg, 1 )] + 1 ) + "  \xC2\xB7  " + L( "Musik: ", "Music: " ) +
                     L( mu.m_nameDe, mu.m_nameEn ),
                 w * 0.5f, h - 96 * s, 20 * s, Fade( Dim, a ), AlignE::CENTER );
        return;
    }
    case PhaseE::KISS: drawKiss( c ); return;
    case PhaseE::STANDINGS: drawStandings( c ); return;
    default: break;
    }

    // The drill: its list of tries, the verdict, the summary.
    if ( m_drill )
    {
        if ( !m_book.m_summary ) drawRings( c );
        drawDrillHud( ui, m_book, std::string( L( "Training: ", "Training: " ) ) + L( "Sprung und Pirouette \xC3\x97" "10", "Jump and spin \xC3\x97" "10" ),
                      L( "Ausf\xC3\xBChrung (GOE)", "Execution (GOE)" ), false,
                      std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 1, true ),
                      L( "Jeder Ring perfekt", "Every ring perfect" ),
                      std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": neue Serie    ", ": new series    " ) + backName( c.m_gamepad, c.m_settings ) +
                          L( ": Men\xC3\xBC", ": menu" ),
                      120 * s );
        return;
    }
    // The programme: the elements as chips (done ones in their colour), the running base value and execution.
    const FsTimelineS &tl = m_perf.timeline();
    {
        const int   n = static_cast<int>( tl.m_elements.size() );
        const float cw = 76 * s, gap = 6 * s, total = n * cw + ( n - 1 ) * gap, bx = w - 24 * s - total, by = 24 * s;
        ui.panel( { bx - 10 * s, by, total + 20 * s, 84 * s }, Glass );
        float tesNow = 0.0f;
        for ( int i = 0; i < n; ++i )
        {
            const FsResultS &r = m_perf.result( i );
            const float      x = bx + static_cast<float>( i ) * ( cw + gap );
            Color            col = { 60, 70, 90, 230 };
            if ( r.m_done ) col = r.m_fall || r.m_base <= 0.0f ? badColor() : r.m_goe > 0.5f ? goodColor() : r.m_goe > -1.0f ? Ink : warnColor();
            if ( i == m_perf.element() && !r.m_done ) col = Accent;
            DrawRectangleRounded( { x, by + 10 * s, cw, 7 * s }, 1.0f, 4, col );
            std::string code = r.m_done ? r.m_code : elementCode( tl.m_elements[static_cast<size_t>( i )] );
            if ( ui.width( code, 15 * s ) > cw ) code = code.substr( 0, 6 );
            ui.text( code, x + cw * 0.5f, by + 24 * s, 15 * s, r.m_done ? Ink : Dim, AlignE::CENTER );
            if ( r.m_done ) tesNow += r.m_base * ( 1.0f + clampf( r.m_goe, -5.0f, 5.0f ) / 10.0f );
        }
        ui.text( std::string( L( "Technik ca. ", "Technical about " ) ) + number( tesNow, 2 ), bx + total * 0.5f, by + 52 * s, 18 * s, Dim, AlignE::CENTER );
    }
    // The music's progress along the bottom, the elements marked on it.
    if ( m_phase == PhaseE::SKATE )
    {
        const float bx = w * 0.5f - 360 * s, bw = 720 * s, by = h - 30 * s;
        DrawRectangleRounded( { bx, by, bw, 6 * s }, 1.0f, 4, { 30, 40, 60, 200 } );
        DrawRectangleRounded( { bx, by, bw * clampf( m_perf.time() / std::max( tl.m_length, 1.0f ), 0.0f, 1.0f ), 6 * s }, 1.0f, 4, Accent );
        for ( const FsSpanS &sp : tl.m_spans ) DrawCircleV( { bx + bw * sp.m_core / std::max( tl.m_length, 1.0f ), by + 3 * s }, 4 * s, Ink );
        drawRings( c );
    }
    // The last element's line.
    if ( m_wordAge < 2.8f && !m_word.empty() )
    {
        const float a = 1.0f - smooth01( ( m_wordAge - 2.2f ) / 0.6f );
        ui.text( m_word, w * 0.5f, h * 0.20f - 10 * s * smooth01( m_wordAge / 0.3f ), 34 * s, Fade( m_wordColor, a ), AlignE::CENTER );
    }
    if ( m_phase == PhaseE::BOW )
        ui.text( L( "Die Richter werten \xE2\x80\xA6", "The judges are marking \xE2\x80\xA6" ), w * 0.5f, h - 80 * s, 26 * s, Ink, AlignE::CENTER );
}

void FigSkate::drawKiss( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float pw = 470 * s, px = w - pw - 24 * s, py = 120 * s;
    const int   n = static_cast<int>( m_results.size() );
    const float ph = ( 250 + 26 * n ) * s;
    ui.panel( { px, py, pw, ph }, Glass );
    ui.text( "Kiss & Cry", px + 20 * s, py + 12 * s, 30 * s, Accent );
    const FsTimelineS &tl = m_perf.timeline();
    float              y = py + 56 * s;
    // The elements one by one as the marks come in.
    const float in = m_phaseTime - 0.6f;
    for ( int i = 0; i < n; ++i )
    {
        if ( in < 0.18f * static_cast<float>( i ) ) break;
        const FsResultS &r = m_results[static_cast<size_t>( i )];
        ui.text( r.m_code, px + 24 * s, y, 18 * s, r.m_fall ? badColor() : Ink );
        ui.text( number( r.m_base, 2 ), px + 230 * s, y, 18 * s, Dim, AlignE::RIGHT );
        ui.text( number( r.m_judged, 2, true ), px + 330 * s, y, 18 * s, r.m_judged >= 0.0f ? goodColor() : warnColor(), AlignE::RIGHT );
        ui.text( number( r.m_score, 2 ), px + pw - 24 * s, y, 18 * s, Ink, AlignE::RIGHT );
        y += 26 * s;
        ( void )tl;
    }
    y = py + ph - 186 * s;
    if ( m_phaseTime > 2.0f )
    {
        ui.text( L( "Technik", "Technical" ), px + 24 * s, y, 20 * s, Dim );
        ui.text( number( m_score.m_tes, 2 ), px + pw - 24 * s, y, 20 * s, Ink, AlignE::RIGHT );
        y += 28 * s;
        ui.text( std::string( L( "Komponenten  ", "Components  " ) ) + number( m_score.m_comp[0], 2 ) + " / " + number( m_score.m_comp[1], 2 ) + " / " + number( m_score.m_comp[2], 2 ),
                 px + 24 * s, y, 18 * s, Dim );
        ui.text( number( m_score.m_pcs, 2 ), px + pw - 24 * s, y, 20 * s, Ink, AlignE::RIGHT );
        y += 28 * s;
        if ( m_score.m_deductions > 0.0f )
        {
            ui.text( L( "Abz\xC3\xBCge (St\xC3\xBCrze)", "Deductions (falls)" ), px + 24 * s, y, 20 * s, Dim );
            ui.text( "-" + number( m_score.m_deductions, 2 ), px + pw - 24 * s, y, 20 * s, badColor(), AlignE::RIGHT );
        }
        y += 34 * s;
    }
    if ( m_phaseTime > 2.8f )
    {
        const float pop = 1.0f + 0.25f * ( 1.0f - smooth01( ( m_phaseTime - 2.8f ) / 0.3f ) );
        ui.text( segmentName( segment() ), px + 24 * s, y + 6 * s, 22 * s, Ink );
        ui.text( number( m_score.m_total, 2 ), px + pw - 24 * s, y, 40 * s * pop, Accent, AlignE::RIGHT );
        y += 50 * s;
        if ( m_newBest ) ui.text( L( "Neue Bestleistung!", "New personal best!" ), px + pw * 0.5f, y, 20 * s, goodColor(), AlignE::CENTER );
        ui.text( std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": weiter", ": continue" ), w * 0.5f, h - 50 * s, 22 * s, Dim, AlignE::CENTER );
    }
}

void FigSkate::drawStandings( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::menuScale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const bool  two = m_segments.size() > 1;
    const bool  final = m_finished;
    const std::vector<int> order = standings( two && m_seg > 0 ? -1 : 0 );
    const int   n = static_cast<int>( order.size() );
    const float line = 34 * s, pw = 760 * s, ph = ( 130 + n * 34 ) * s, px = w * 0.5f - pw * 0.5f, py = std::max( 120 * s, h * 0.5f - ph * 0.5f + 30 * s );
    ui.panel( { px, py, pw, ph }, Glass );
    std::string title = final ? std::string( L( "Endstand", "Final result" ) ) : std::string( L( "Stand nach dem ", "Standings after the " ) ) + segmentName( segment() );
    ui.text( title, px + 24 * s, py + 14 * s, 30 * s, Accent );
    float y = py + 64 * s;
    const float colSp = px + pw - 250 * s, colFs = px + pw - 140 * s, colTot = px + pw - 24 * s;
    if ( two )
    {
        ui.text( "KP", colSp, y, 16 * s, Dim, AlignE::RIGHT );
        if ( m_seg > 0 ) ui.text( L( "K\xC3\xBCr", "FS" ), colFs, y, 16 * s, Dim, AlignE::RIGHT );
    }
    ui.text( L( "Punkte", "Points" ), colTot, y, 16 * s, Dim, AlignE::RIGHT );
    y += 26 * s;
    for ( int k = 0; k < n; ++k )
    {
        const FsSkaterS &sk = m_field[static_cast<size_t>( order[static_cast<size_t>( k )] )];
        const float      total = two && m_seg > 0 ? totalOf( order[static_cast<size_t>( k )] ) : sk.m_score[0];
        if ( total < 0.0f ) continue;
        const bool me = sk.m_human >= 0;
        if ( me ) DrawRectangleRounded( { px + 10 * s, y - 3 * s, pw - 20 * s, line - 4 * s }, 0.3f, 6, { 255, 196, 40, 50 } );
        const Color col = k < 3 && final ? Accent : me ? Accent : Ink;
        ui.text( std::to_string( k + 1 ) + ".", px + 50 * s, y, 20 * s, col, AlignE::RIGHT );
        ui.text( sk.m_name, px + 64 * s, y, 20 * s, me ? Accent : Ink );
        if ( !sk.m_nation.empty() ) ui.text( sk.m_nation, px + 330 * s, y, 17 * s, Dim );
        if ( !sk.m_best.empty() ) ui.text( sk.m_best, px + 400 * s, y, 15 * s, Dim );
        if ( two ) ui.text( number( sk.m_score[0], 2 ), colSp, y, 18 * s, Dim, AlignE::RIGHT );
        if ( two && m_seg > 0 && sk.m_score[1] >= 0.0f ) ui.text( number( sk.m_score[1], 2 ), colFs, y, 18 * s, Dim, AlignE::RIGHT );
        ui.text( number( total, 2 ), colTot, y, 20 * s, col, AlignE::RIGHT );
        y += line;
    }
    const std::string next = final ? ( m_eventMode ? L( ": weiter", ": continue" ) : L( ": neuer Wettkampf", ": new competition" ) ) : L( ": weiter zur K\xC3\xBCr", ": on to the free skating" );
    ui.text( std::string( actionName( c.m_gamepad, c.m_settings ) ) + next, w * 0.5f, py + ph - 40 * s, 22 * s, Dim, AlignE::CENTER );
}

void FigSkate::updateCube( SportContextS &c )
{
    // The video cube over the ice: the segment, the skater, the marks and the place, in the hall's own blue.
    if ( !m_hall || !m_hall->indoor() ) return;
    RenderTexture2D &cube = m_hall->cube();
    if ( cube.id == 0 ) return;
    const float w = static_cast<float>( cube.texture.width ), h = static_cast<float>( cube.texture.height );
    const int   me = m_order[static_cast<size_t>( std::min( m_turn, static_cast<int>( m_order.size() ) - 1 ) )];
    int         place = 1;
    const int   seg = std::min( m_seg, 1 );
    for ( const FsSkaterS &sk : m_field )
        if ( sk.m_score[seg] > m_score.m_total ) ++place;
    BeginTextureMode( cube );
    ClearBackground( { 8, 20, 52, 255 } );
    DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h * 0.2f ), { 20, 60, 140, 255 } );
    c.m_ui.text( std::string( L( "EISKUNSTLAUF \xC2\xB7 ", "FIGURE SKATING \xC2\xB7 " ) ) + segmentName( segment() ), w * 0.5f, h * 0.04f, h * 0.12f, Ink, AlignE::CENTER, false );
    c.m_ui.text( m_field[static_cast<size_t>( me )].m_name, w * 0.5f, h * 0.26f, h * 0.15f, Ink, AlignE::CENTER, false );
    c.m_ui.text( number( m_score.m_total, 2 ), w * 0.5f, h * 0.45f, h * 0.30f, Accent, AlignE::CENTER, false );
    c.m_ui.text( std::string( L( "Platz ", "Place " ) ) + std::to_string( place ) + "   \xC2\xB7   TES " + number( m_score.m_tes, 2 ) + "   PCS " + number( m_score.m_pcs, 2 ),
                 w * 0.5f, h * 0.80f, h * 0.10f, Dim, AlignE::CENTER, false );
    EndTextureMode();
}

std::string FigSkate::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    const std::string l = sideKey( c.m_gamepad, c.m_settings, 0 ), r = sideKey( c.m_gamepad, c.m_settings, 1 );
    switch ( m_phase )
    {
    case PhaseE::PICK: return std::string( L( "W\xC3\xA4hle deine Elemente oder nimm den Vorschlag. ", "Pick your elements or take the suggestion. " ) ) + act + L( ": los", ": go" );
    case PhaseE::SKATE:
    {
        const FsTimelineS &tl = m_perf.timeline();
        for ( int i = m_perf.nextCue(); i < static_cast<int>( tl.m_cues.size() ); ++i )
        {
            if ( m_perf.judged( i ) ) continue;
            switch ( tl.m_cues[static_cast<size_t>( i )].m_kind )
            {
            case FsCueE::TAKEOFF: return act + L( " dr\xC3\xBC" "cken und halten, am Ring loslassen: der Absprung", " press and hold, let go on the ring: the take-off" );
            case FsCueE::LAND: return act + L( " am zweiten Ring: die Landung", " on the second ring: the landing" );
            case FsCueE::ENTRY: return act + L( " am Ring dr\xC3\xBC" "cken und halten: die Pirouette", " on the ring, keep it held: the spin" );
            case FsCueE::BEAT: return l + " / " + r + L( " im Takt, abwechselnd", " on the beat, in turn" );
            case FsCueE::CHANGE: return second + L( " am Ring: Positionswechsel", " on the ring: change of position" );
            case FsCueE::EXIT: return act + L( " am Ring loslassen: die Ausfahrt", " let go on the ring: the exit" );
            case FsCueE::SPIRAL_IN: return act + L( " halten: Spirale, am Ring loslassen", " hold: spiral, let go on the ring" );
            case FsCueE::SPIRAL_OUT: return act + L( " am Ring loslassen", " let go on the ring" );
            case FsCueE::FINAL: return act + L( " auf den letzten Schlag: die Schlusspose", " on the last beat: the closing pose" );
            }
        }
        return "";
    }
    default: return "";
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The menu's entry.

namespace
{

/** @return how many rinks */
int fsInfoPlaces()
{
    return static_cast<int>( fsRinks().size() );
}

/**
 * @param[in] place  a rink
 * @return its name
 */
std::string fsInfoName( int place )
{
    const FsRinkS &r = fsRinks()[static_cast<size_t>( std::clamp( place, 0, fsInfoPlaces() - 1 ) )];
    return L( r.m_nameDe, r.m_nameEn );
}

/**
 * @param[in] place  a rink
 * @return its resort and nation
 */
std::string fsInfoResort( int place )
{
    const FsRinkS &r = fsRinks()[static_cast<size_t>( std::clamp( place, 0, fsInfoPlaces() - 1 ) )];
    const ResortS &res = resortByKey( r.m_resort );
    return L( res.m_nameDe.c_str(), res.m_nameEn.c_str() ) + std::string( ", " ) + res.m_nation;
}

/**
 * @param[in] place  a rink
 * @return its own light (WeatherE): an open-air stage's, a hall's plain day (the Star Hill Hall's night)
 */
int fsInfoLight( int place )
{
    return fsRinks()[static_cast<size_t>( std::clamp( place, 0, fsInfoPlaces() - 1 ) )].m_weather;
}

/**
 * @param[in] place  the rink
 * @return it is under a roof (natural ice on a lake is not)
 */
bool fsInfoIndoor( int place )
{
    return fsRinks()[static_cast<size_t>( std::clamp( place, 0, fsInfoPlaces() - 1 ) )].m_hall != HallKindE::OPEN_AIR;
}

/**
 * @param[in,out] c      the context
 * @param[in]     place  the rink
 * @return the sport
 */
std::unique_ptr<Sport> fsInfoMake( SportContextS &c, int place )
{
    return std::make_unique<FigSkate>( c, place );
}

/**
 * @param[in] s      the settings (the records)
 * @param[in] place  the rink
 * @return the menu's line on it
 */
std::string fsInfoLine( const SettingsS &s, int place )
{
    const FsRinkS &r = fsRinks()[static_cast<size_t>( std::clamp( place, 0, fsInfoPlaces() - 1 ) )];
    const char    *kind = r.m_hall == HallKindE::OPEN_AIR ? L( "Natureis", "natural ice" ) : r.m_hall == HallKindE::CLUB ? L( "Vereinshalle", "club rink" )
                          : r.m_hall == HallKindE::OLD_WOOD                                       ? L( "alte Halle", "old hall" )
                                                                                                  : L( "Arena", "arena" );
    std::string line = std::string( kind ) + L( " \xC2\xB7 Kurzprogramm und K\xC3\xBCr \xC2\xB7 neun Richter", " \xC2\xB7 short programme and free skating \xC2\xB7 nine judges" );
    const RecordS fs = s.best( "figureskating", r.m_key );
    if ( fs.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 beste K\xC3\xBCr ", " \xC2\xB7 best free skating " ) ) + number( fs.m_points, 2 );
    return line;
}

/**
 * @param[in] gamepad  a gamepad
 * @param[in] s        the settings
 * @return the menu's line on the controls
 */
std::string fsInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s ), second = secondName( gamepad, s );
    const std::string l = sideKey( gamepad, s, 0 ), r = sideKey( gamepad, s, 1 );
    return act + L( " halten, am Ring loslassen: Absprung \xC2\xB7 am Ring dr\xC3\xBC" "cken: Landung \xC2\xB7 Pirouette: ", " hold, let go on the ring: take-off \xC2\xB7 press on the ring: landing \xC2\xB7 spin: " ) +
           act + L( " halten, ", " held, " ) + l + "/" + r + L( " im Takt, ", " on the beat, " ) + second + L( " wechselt \xC2\xB7 Schritte: ", " changes \xC2\xB7 steps: " ) + l + "/" + r;
}

/** @return figure skating's "Erste Schritte": the choice, a jump, a spin, the steps, the closing pose, the marks */
const TutorialS *fsTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Eiskunstlauf";
        tut.m_nameEn = "First steps: figure skating";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float time, bool freeze = false )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_time = time;
            s.m_freeze = freeze;
            tut.m_steps.push_back( s );
        };
        step( "Willkommen auf dem Eis! Ein Programm ist eine Folge von Elementen auf die Musik. Alles geht nach Gef\xC3\xBChl f\xC3\xBC" "r den Takt \xE2\x80\x93 nichts mit Hauen.",
              "Welcome to the ice! A programme is a row of elements on the music. Everything is about the beat \xE2\x80\x93 no button-mashing.", "", "", TutInputE::ACTION, 0.0f, true );
        step( "Ein Sprung: Wenn sich der Ring schlie\xC3\x9Ft, {action} dr\xC3\xBC" "cken und halten (das Knie l\xC3\xA4" "dt) \xE2\x80\x93 und genau am Ring loslassen: der Absprung.",
              "A jump: as the ring closes, press and hold {action} (the knee loads) \xE2\x80\x93 and let go right on the ring: the take-off.", "takeoff_cue", "takeoff", TutInputE::NONE, 0.0f );
        step( "Die Drehungen kommen von selbst. Am zweiten Ring {action} tippen: die Landung auf einem Fu\xC3\x9F.",
              "The rotations happen by themselves. On the second ring tap {action}: the landing on one foot.", "land_cue", "landed", TutInputE::NONE, 0.0f );
        step( "Pirouette: am Ring {action} dr\xC3\xBC" "cken und halten. Dann {left} und {right} abwechselnd im Takt \xE2\x80\x93 das h\xC3\xA4lt das Tempo und die Mitte.",
              "Spin: press and hold {action} on the ring. Then {left} and {right} in turn on the beat \xE2\x80\x93 that keeps the speed and the centre.", "spin_cue", "beat", TutInputE::NONE, 0.0f );
        step( "Am Wechsel-Ring {second}: eine neue Position. Am letzten Ring {action} loslassen: die Ausfahrt.",
              "On the change ring {second}: a new position. On the last ring let go of {action}: the exit.", "change_cue", "exit", TutInputE::NONE, 0.0f );
        step( "Die Schrittfolge: {left} und {right} auf jeden Schlag, bei den Akzenten zweimal schnell. Je l\xC3\xA4nger die Kombo, desto h\xC3\xB6her die Stufe.",
              "The step sequence: {left} and {right} on every beat, twice quickly on the accents. The longer the combo, the higher the level.", "beat_cue", "", TutInputE::NONE, 6.0f );
        step( "Zum Schluss auf den letzten Schlag {action}: die Schlusspose.", "At the end, on the last beat, {action}: the closing pose.", "final", "", TutInputE::NONE, 3.0f );
        step( "Neun Richter werten jedes Element (-5 bis +5, die h\xC3\xB6" "chste und die niedrigste Note fallen weg), dazu die Komponenten. Jeder Sturz kostet einen Punkt. Viel Erfolg!",
              "Nine judges mark every element (-5 to +5, the highest and the lowest are struck), plus the components. Each fall costs a point. Good luck!", "result", "", TutInputE::NONE, 9.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

const SportInfoS &figSkateInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_FIGURESKATING;
        i.m_nameDe = "Eiskunstlauf";
        i.m_nameEn = "Figure skating";
        i.m_placeDe = "Eisfl\xC3\xA4" "che";
        i.m_placeEn = "Rink";
        i.m_placeCount = fsInfoPlaces;
        i.m_placeName = fsInfoName;
        i.m_placeResort = fsInfoResort;
        i.m_make = fsInfoMake;
        i.m_info = fsInfoLine;
        i.m_help = fsInfoHelp;
        i.m_suite = "figureskating";
        i.m_check = figSkateCheck;
        i.m_tutorial = fsTutorial;
        i.m_placeLight = fsInfoLight;
        i.m_placeIndoor = fsInfoIndoor;
        return i;
    }();
    return info;
}

}   // namespace coldgold
