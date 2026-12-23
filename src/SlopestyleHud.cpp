/**
 * @file SlopestyleHud.cpp
 * @brief Slopestyle's display (the line's menu, the six features, the rings, the turn's counter, the judges), its guide
 *        text, its menu entry and its "Erste Schritte".
 * @author Rene Weller
 */
#include "Slopestyle.h"

#include "AlpineVenue.h"
#include "Broadcast.h"
#include "Lang.h"
#include "ResultBoard.h"

namespace coldgold
{

namespace
{

/**
 * @param[in] line  a line
 * @return its name
 */
const char *lineName( int line )
{
    return line <= 0 ? L( "Sicher", "Safe" ) : line == 1 ? L( "Mittel", "Medium" ) : L( "Voll", "Full" );
}

/**
 * @param[in] k  a feature
 * @return its short name on the course's strip
 */
const char *featureWord( SlopeFeatureE k )
{
    switch ( k )
    {
    case SlopeFeatureE::RAIL: return "Rail";
    case SlopeFeatureE::BOX: return "Box";
    case SlopeFeatureE::WALL: return L( "Wand", "Wall" );
    default: return "Kicker";
    }
}

}   // namespace

void Slopestyle::drawPick( SportContextS &c )
{
    // The three lines side by side, the six tricks of each; left/right picks one.
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 215 }, ink = { 250, 250, 252, 255 }, dim = { 170, 180, 198, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const float       pw = 900 * s, ph = 330 * s, px = w * 0.5f - pw * 0.5f, py = h - ph - 24 * s;
    ui.panel( { px, py, pw, ph }, glass );
    ui.text( std::string( L( "Deine Linie  (links/rechts)", "Your line  (left/right)" ) ), px + pw * 0.5f, py + 12 * s, 26 * s, ink, AlignE::CENTER );
    const float colW = ( pw - 40 * s ) / 3.0f;
    for ( int l = 0; l < SlopeLines; ++l )
    {
        const bool  me = l == m_line;
        const float cx = px + 20 * s + colW * ( static_cast<float>( l ) + 0.5f );
        float       y = py + 52 * s;
        if ( me ) DrawRectangleRounded( { cx - colW * 0.5f + 6 * s, y - 4 * s, colW - 12 * s, 222 * s }, 0.08f, 6, { 255, 196, 40, 40 } );
        ui.text( lineName( l ), cx, y, 24 * s, me ? accent : ink, AlignE::CENTER );
        y += 34 * s;
        int k = 0;
        for ( const PieceS &p : m_pieces )
        {
            const std::string t = p.m_kind == SlopeFeatureE::KICKER ? trickName( slopeKickerTrick( l, k++ ), m_goofy[m_human], false )
                                                                    : std::string( L( slopeJibTrick( p.m_kind, l ).m_nameDe, slopeJibTrick( p.m_kind, l ).m_nameEn ) );
            ui.text( std::string( featureWord( p.m_kind ) ) + ": " + t, cx, y, 16 * s, me ? ink : dim, AlignE::CENTER );
            y += 30 * s;
        }
    }
    const char *risk = m_line == 0 ? L( "wenig Punkte f\xC3\xBC" "r die Schwierigkeit, wenig Risiko", "few points for difficulty, little risk" )
                       : m_line == 1 ? L( "solide Punkte, die Drehungen wollen sitzen", "solid points, the spins must be on time" )
                                     : L( "die meisten Punkte \xE2\x80\x93 jeder Ring muss sitzen", "the most points \xE2\x80\x93 every ring must be right" );
    ui.text( risk, px + pw * 0.5f, py + ph - 62 * s, 18 * s, dim, AlignE::CENTER );
    ui.text( act + L( ": los", ": go" ), px + pw * 0.5f, py + ph - 34 * s, 24 * s, accent, AlignE::CENTER );
}

void Slopestyle::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    const RecordS     rec = c.m_settings.best( "slopestyle", venueName() );
    if ( m_replay.on() )
    {
        drawReplayBadge( ui, actionName( c.m_gamepad, c.m_settings ) + L( ": weiter", ": go on" ) + "    " +
                                 cameraName( c.m_gamepad, c.m_settings ) + L( ": Kamera", ": camera" ) );
        return;
    }

    // The venue, the round, the run, the player.
    ui.panel( { 24 * s, 24 * s, 460 * s, 84 * s }, glass );
    ui.text( std::string( "Slopestyle \xC2\xB7 " ) + venueName(), 40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_event.roundName( m_round ) + L( "  \xC2\xB7  Lauf ", "  \xC2\xB7  run " ) + std::to_string( m_attempt + 1 ) + "/" +
                      std::to_string( m_event.spec( m_round ).m_attempts );
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    if ( m_phase == PhaseE::PICK )
    {
        if ( m_demo )
            ui.text( std::string( L( "Linie: ", "Line: " ) ) + lineName( m_line ), w * 0.5f, hgt - 90 * s, 34 * s, accent, AlignE::CENTER );
        else
            drawPick( c );
        return;
    }

    if ( m_phase != PhaseE::RESULT )
    {
        // The course's strip: the six features, what each gave, the one coming.
        const float bw = 92 * s, gap = 8 * s, total = 6 * bw + 5 * gap, bx = w - 24 * s - total, by = 24 * s;
        ui.panel( { bx - 10 * s, by, total + 20 * s, 110 * s }, glass );
        int k = 0;
        for ( int i = 0; i < 6; ++i )
        {
            const PieceS           &p = m_pieces[static_cast<size_t>( i )];
            const SlopeFeatureRunS &f = m_run.m_feature[i];
            const float             x = bx + static_cast<float>( i ) * ( bw + gap );
            Color                   col = { 60, 70, 90, 230 };
            if ( f.m_done ) col = f.m_skipped || f.m_fall ? badColor() : f.m_execution > 0.75f ? goodColor() : warnColor();
            if ( i == m_next && m_phase != PhaseE::RESULT ) col = accent;
            DrawRectangleRounded( { x, by + 10 * s, bw, 8 * s }, 1.0f, 4, col );
            ui.text( featureWord( p.m_kind ), x + bw * 0.5f, by + 24 * s, 17 * s, i == m_next ? ink : dim, AlignE::CENTER );
            const std::string t = p.m_kind == SlopeFeatureE::KICKER ? std::to_string( slopeKickerTrick( m_line, k++ ).m_degrees )
                                                                    : std::string( L( slopeJibTrick( p.m_kind, m_line ).m_nameDe, slopeJibTrick( p.m_kind, m_line ).m_nameEn ) );
            std::string shown = t;
            if ( shown.size() > 12 ) shown = shown.substr( 0, 11 ) + ".";
            ui.text( shown, x + bw * 0.5f, by + 50 * s, 14 * s, dim, AlignE::CENTER );
        }
        std::string info = std::string( L( "Linie ", "Line " ) ) + lineName( m_line );
        const float cut = m_event.cutLine( m_round ), lead = m_event.leader();
        if ( cut > 0.0f )
            info += std::string( L( "  \xC2\xB7  weiter ab ", "  \xC2\xB7  to go on: " ) ) + number( cut, 1 );
        else if ( lead > 0.0f )
            info += std::string( L( "  \xC2\xB7  F\xC3\xBChrung ", "  \xC2\xB7  lead " ) ) + number( lead, 1 );
        if ( rec.m_points > 0.0f ) info += std::string( L( "  \xC2\xB7  Rekord ", "  \xC2\xB7  record " ) ) + number( rec.m_points, 1 );
        ui.text( info, bx + total * 0.5f, by + 88 * s, 16 * s, dim, AlignE::CENTER );
    }

    // The ring: a jib's start, its balance beats and its end, a kicker's lip; in the air the landing (BoardAir).
    const CueWindowS win = cueWindow( m_difficulty );
    const Vector2    cueAt = { w * 0.5f, hgt * 0.62f };
    int              kind = 0;
    const float      until = nextRing( kind );
    CueS             cue;
    cue.m_centre = cueAt;
    cue.m_scale = s * 1.3f;
    cue.m_lead = kind == 2 ? SlopeBeat : win.m_lead + 0.25f;
    cue.m_perfect = win.m_perfect;
    cue.m_late = win.m_good;
    if ( kind != 0 && until < cue.m_lead + 0.4f && m_phase != PhaseE::RESULT )
    {
        const bool helped = kind == 2 && m_assist;
        cue.m_until = clampf( until, -0.3f, cue.m_lead );
        if ( !helped ) drawCue( cue );
        drawCueGlyph( ui, cueAt, s * 1.3f, helped ? std::string( "~" ) : act, !helped && until < 0.5f, 80.0f );
        const char *what = kind == 1 ? L( "Auf das Feature", "Onto the feature" )
                           : kind == 2 ? L( "Balance im Takt", "Balance on the beat" )
                           : kind == 3 ? L( "Absprung vom Feature", "Pop off" )
                                       : L( "Absprung \xE2\x80\x93 dann halten: das Brett dreht", "Take-off \xE2\x80\x93 then hold: the board turns" );
        ui.text( std::string( what ) + ( helped ? L( "  \xC2\xB7  automatisch", "  \xC2\xB7  automatic" ) : "" ), w * 0.5f, cueAt.y + 58 * s, 21 * s, ink,
                 AlignE::CENTER );
    }
    else if ( m_phase == PhaseE::AIR && !m_air.touched() && m_air.left() < win.m_lead + 0.45f && !m_air.landTapped() )
    {
        cue.m_until = m_air.left();
        cue.m_lead = win.m_lead + 0.25f;
        drawCue( cue );
        drawCueGlyph( ui, cueAt, s * 1.3f, act, true, 80.0f );
        ui.text( act + L( ": Landung", ": landing" ), w * 0.5f, cueAt.y + 58 * s, 21 * s, ink, AlignE::CENTER );
    }
    if ( m_verdict != CueVerdictE::NONE ) drawCueVerdict( ui, m_verdict, m_verdictAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_air.landVerdict() != CueVerdictE::NONE && ( m_phase == PhaseE::AIR || m_kick >= 0 ) )
        drawCueVerdict( ui, m_air.landVerdict(), m_air.verdictAge(), cueAt.x, cueAt.y - 90 * s, s * 1.2f );

    // On a jib: the board's balance as a bar that wobbles out from the middle.
    if ( m_phase == PhaseE::JIB )
    {
        const float bw = 260 * s, bx = w * 0.5f - bw * 0.5f, by = hgt * 0.62f + 92 * s;
        DrawRectangleRounded( { bx, by, bw, 12 * s }, 1.0f, 6, { 60, 70, 90, 230 } );
        const float off = clampf( m_balance, 0.0f, 1.0f ) * std::sin( m_clock * 7.0f ) * 0.5f;
        const Color col = m_balance < 0.4f ? goodColor() : m_balance < 0.75f ? warnColor() : badColor();
        DrawCircleV( { bx + bw * ( 0.5f + off ), by + 6 * s }, 11 * s, col );
        DrawRectangle( static_cast<int>( bx + bw * 0.5f - 1 ), static_cast<int>( by - 4 * s ), 2, static_cast<int>( 20 * s ), ink );
    }

    // In the air: the counter (the turn if the button were let go now, against the trick's) and the grab.
    if ( m_phase == PhaseE::AIR )
    {
        const Vector2 o = { w * 0.5f - 130 * s, hgt - 118 * s };
        const float   rad = 62 * s;
        const float   target = m_air.target(), pred = m_air.predicted();
        const float   frac = target > 0.0f ? clampf( pred / target, 0.0f, 1.2f ) : 1.0f;
        DrawCircleV( o, rad + 14 * s, glass );
        DrawRing( o, rad - 9 * s, rad, -90.0f, 270.0f, 64, { 60, 70, 90, 230 } );
        DrawRing( o, rad - 9 * s, rad, -90.0f, -90.0f + 360.0f * std::min( frac, 1.0f ), 64, frac > 1.03f ? badColor() : ( m_air.releaseNow() ? goodColor() : accent ) );
        ui.text( number( std::max( pred, 0.0f ), 0 ), o.x, o.y - 24 * s, 32 * s, ink, AlignE::CENTER );
        ui.text( "/ " + number( target, 0 ), o.x, o.y + 12 * s, 19 * s, dim, AlignE::CENTER );
        const bool  holding = m_air.rate() > 30.0f;
        std::string hint = m_air.releaseNow() ? std::string( L( "LOS LASSEN!", "LET GO!" ) ) : holding ? std::string( L( "weiter halten", "keep holding" ) ) : act + L( " halten", " held" );
        if ( m_assist && !holding && m_air.rot() > 10.0f ) hint = L( "die Hilfe landet f\xC3\xBC" "r dich", "the assist lands for you" );
        ui.text( hint, o.x, o.y + rad + 20 * s, 19 * s, m_air.releaseNow() ? goodColor() : ink, AlignE::CENTER );
        const Vector2 g = { w * 0.5f + 130 * s, hgt - 118 * s };
        DrawCircleV( g, rad + 14 * s, glass );
        drawCueGlyph( ui, { g.x, g.y - 22 * s }, s, second, m_air.grabAmount() > 0.5f || m_air.grabHeld() > 0.0f, 70.0f );
        const float bw = 100 * s;
        DrawRectangleRec( { g.x - bw * 0.5f, g.y + 18 * s, bw, 10 * s }, { 60, 70, 90, 230 } );
        DrawRectangleRec( { g.x - bw * 0.5f, g.y + 18 * s, bw * clampf( m_air.grabHeld() / 0.7f, 0.0f, 1.0f ), 10 * s }, m_air.grabHeld() >= 0.45f ? goodColor() : accent );
        ui.text( grabName( m_trick.m_grab ), g.x, g.y + 36 * s, 19 * s, ink, AlignE::CENTER );
        ui.text( trickName( m_trick, m_goofy[m_human] ), w * 0.5f, hgt * 0.30f, 30 * s, accent, AlignE::CENTER );
    }
    else if ( m_phase == PhaseE::RIDE || m_phase == PhaseE::JIB )
        ui.text( number( m_v * 3.6f, 0 ) + " km/h", 40 * s, hgt - 56 * s, 26 * s, ink );

    // The last feature's word.
    if ( m_wordAge < 2.4f && m_phase != PhaseE::RESULT )
    {
        Color col = m_wordColor;
        col.a = static_cast<unsigned char>( 255.0f * clampf( ( 2.4f - m_wordAge ) / 0.4f, 0.0f, 1.0f ) );
        ui.text( m_word, w * 0.5f, hgt * 0.22f, 32 * s, col, AlignE::CENTER );
    }

    if ( m_phase != PhaseE::RESULT ) return;
    // The kiss and cry first: the score in a lower third.
    if ( KissCry::shown( m_kissT ) )
    {
        KissCry::drawPanel( ui, m_kissT, number( m_score.m_points, 1 ),
                            std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) +
                                ( m_run.m_falls > 0 ? L( " \xC2\xB7 Sturz im Lauf", " \xC2\xB7 fall in the run" ) : "" ),
                            m_newBest && !m_demo,
                            m_demo ? std::string() : std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": weiter", ": continue" ) );
        return;
    }
    // The judges' card, the standings beside it.
    const float pw = 440 * s, tw = 620 * s, gap = 20 * s, ph = 520 * s;
    const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f + 16 * s;
    const TvReveal reveal( "slopestyle:card", { px, py, pw, ph } );
    drawBoardJudges( ui, { px, py, pw, ph }, m_score, std::string( L( "Linie ", "Line " ) ) + lineName( m_run.m_line ), m_newBest && !m_demo );
    std::string note = m_run.m_falls > 0 ? std::to_string( m_run.m_falls ) + L( " Sturz im Lauf", " fall in the run" ) : std::string( L( "ohne Sturz", "no fall" ) );
    int         clean = 0;
    for ( const SlopeFeatureRunS &f : m_run.m_feature ) clean += f.m_done && !f.m_fall && !f.m_skipped && f.m_execution > 0.75f;
    note += std::string( "  \xC2\xB7  " ) + std::to_string( clean ) + L( " von 6 sauber", " of 6 clean" );
    ui.text( note, px + pw * 0.5f, py + ph - 34 * s, 17 * s, m_run.m_falls > 0 ? badColor() : dim, AlignE::CENTER );
    std::string line;
    Color       col = ink;
    if ( m_event.finished() )
    {
        const int p = m_event.place( m_human );
        static const char *const medalDe[3] = { "Gold!", "Silber!", "Bronze!" };
        static const char *const medalEn[3] = { "Gold!", "Silver!", "Bronze!" };
        line = std::string( L( "Platz ", "Place " ) ) + std::to_string( p );
        if ( p >= 1 && p <= 3 ) line += "  \xC2\xB7  " + std::string( L( medalDe[p - 1], medalEn[p - 1] ) );
        col = p <= 3 ? accent : ink;
    }
    else if ( m_event.round() > m_round )
    {
        const bool on = !m_event.out( m_human );
        line = on ? std::string( L( "Weiter: ", "On to " ) ) + m_event.roundName( m_event.round() ) : std::string( L( "Ausgeschieden", "Out" ) );
        col = on ? goodColor() : badColor();
    }
    else
        line = std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) + L( " bisher", " so far" );
    ui.text( line, px + pw * 0.5f, py + ph + 12 * s, 28 * s, col, AlignE::CENTER );
    m_event.draw( ui, { px + pw + gap, py, tw, ph }, m_event.finished() ? m_event.rounds() : m_round,
                  m_event.finished() ? L( "Ergebnis", "Result" ) : m_event.roundName( m_round ) );
    const std::string back = backName( c.m_gamepad, c.m_settings );
    std::string       next;
    if ( m_event.finished() )
        next = m_eventMode ? act + L( ": weiter zur Wertung", ": on to the standings" ) : act + L( ": neuer Wettkampf", ": new competition" ) + "    " + back + L( ": Men\xC3\xBC", ": menu" );
    else
    {
        const int up = m_event.humanUp();
        next = act + ": " + ( m_players > 1 && up != m_human ? Race::humanName( up, m_players ) + L( " ist dran", "'s turn" ) : m_event.roundName( m_event.round() ) );
    }
    drawBoardFoot( ui, next, w * 0.5f, py + ph + 48 * s, 24 * s );
}

// ---------------------------------------------------------------------------------------------------------------------
// The guide, the menu entry, the tutorial.

std::string Slopestyle::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    int               kind = 0;
    const float       until = nextRing( kind );
    switch ( m_phase )
    {
    case PhaseE::PICK:
        return L( "Links/rechts: deine Linie (sicher, mittel, voll) \xC2\xB7 ", "Left/right: your line (safe, medium, full) \xC2\xB7 " ) + act + L( ": los", ": go" );
    case PhaseE::RIDE:
        if ( kind == 1 && until < 2.0f ) return act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: auf das Feature", " as the ring closes: onto the feature" );
        if ( kind == 4 && until < 2.0f ) return act + L( " am Ring dr\xC3\xBC" "cken und halten: Absprung und Drehung", " at the ring and hold: take-off and turn" );
        return L( "Die Geschwindigkeit f\xC3\xBC" "r jedes Feature stellt der Fahrer selbst ein.", "The rider sets his speed for each feature himself." );
    case PhaseE::JIB:
        if ( kind == 3 ) return act + L( " am letzten Ring: der Absprung vom Feature", " at the last ring: the pop off the feature" );
        return act + L( " im Takt: jeder Ring h\xC3\xA4lt das Brett im Gleichgewicht", " on the beat: every ring keeps the board level" );
    case PhaseE::AIR:
        if ( m_air.releaseNow() ) return L( "Jetzt loslassen!", "Let go now!" );
        if ( m_air.left() < 1.0f && !m_air.landTapped() ) return act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: die Landung", " tap as the ring closes: the landing" );
        if ( m_air.rate() > 30.0f ) return second + L( " halten: der Griff \xC2\xB7 loslassen, wenn der Z\xC3\xA4hler das Ziel zeigt", " held: the grab \xC2\xB7 let go when the counter shows the turn" );
        return act + L( " halten: das Brett dreht", " held: the board turns" );
    default: return "";
    }
}

float Slopestyle::guideTimeScale() const
{
    int         kind = 0;
    const float until = nextRing( kind );
    if ( kind != 0 && kind != 2 && until < 0.6f ) return 0.5f;
    if ( kind == 2 ) return 0.75f;
    if ( m_phase == PhaseE::AIR && ( m_air.releaseNow() || m_air.left() < 0.7f ) ) return 0.5f;
    return 1.0f;
}

std::string Slopestyle::bestLine( const SettingsS &s ) const
{
    const RecordS rec = s.best( "slopestyle", venueName() );
    return rec.m_points > 0.0f ? std::string( L( "Rekord ", "Record " ) ) + number( rec.m_points, 1 ) : std::string();
}

namespace
{

/** @return the places' count */
int slopeInfoPlaces()
{
    return static_cast<int>( slopestyleVenues().size() );
}

/**
 * @param[in] place  a venue
 * @return it
 */
const SlopestyleVenueS &slopeVenue( int place )
{
    return slopestyleVenues()[static_cast<size_t>( std::clamp( place, 0, slopeInfoPlaces() - 1 ) )];
}

/**
 * @param[in] place  a venue
 * @return its name
 */
std::string slopeInfoName( int place )
{
    return slopeVenue( place ).m_name;
}

/**
 * @param[in] place  a venue
 * @return its resort and nation for the picker
 */
std::string slopeInfoResort( int place )
{
    return resortColumn( resortByKey( slopeVenue( place ).m_resort ) );
}

/**
 * @param[in] place  a venue
 * @return its own light (WeatherE)
 */
int slopeInfoLight( int place )
{
    return slopeVenue( place ).m_light;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> slopeInfoMake( SportContextS &c, int place )
{
    return std::make_unique<Slopestyle>( c, place );
}

/**
 * @param[in] s      the settings (the record)
 * @param[in] place  the venue
 * @return the menu's line on it
 */
std::string slopeInfoLine( const SettingsS &s, int place )
{
    const SlopestyleVenueS &v = slopeVenue( place );
    const RecordS           rec = s.best( "slopestyle", v.m_name );
    std::string             line = std::string( v.note() ) + L( " \xC2\xB7 Quali zwei L\xC3\xA4ufe, Finale drei, der beste z\xC3\xA4hlt", " \xC2\xB7 qualification two runs, final three, the best counts" );
    if ( rec.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 Rekord ", " \xC2\xB7 record " ) ) + number( rec.m_points, 1 );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string slopeInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s ), second = secondName( gamepad, s );
    return std::string( L( "oben die Linie w\xC3\xA4hlen \xC2\xB7 ", "pick the line at the top \xC2\xB7 " ) ) + act +
           L( " im Ring: auf, im Takt, ab \xC2\xB7 am Kicker halten: Drehung \xC2\xB7 ", " in the ring: on, on the beat, off \xC2\xB7 at a kicker hold: the turn \xC2\xB7 " ) + second +
           L( ": Griff", ": grab" );
}

/** @return slopestyle's "Erste Schritte" */
const TutorialS *slopeTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Slopestyle";
        tut.m_nameEn = "First steps: slopestyle";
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
        step( "Willkommen im Park! Sechs Features: erst Rail, Box und Wand, dann drei Kicker. Mit {left} und {right} w\xC3\xA4hlst du deine Linie. {action}: los.",
              "Welcome to the park! Six features: first rail, box and wall, then three kickers. {left} and {right} pick your line. {action}: go.", "pick", "go",
              TutInputE::ACTION, 1.0f, 0.0f );
        step( "Vor jedem Jib schlie\xC3\x9Ft sich ein Ring. Tippe {action}, wenn er sich schlie\xC3\x9Ft: du springst auf.",
              "A ring closes before every jib. Tap {action} as it closes: you jump on.", "jib_cue", "go", TutInputE::NONE, 0.4f, 0.0f );
        step( "Auf dem Jib: {action} im Takt, bei jedem Ring. So bleibt das Brett im Gleichgewicht \xE2\x80\x93 sonst rutschst du ab.",
              "On the jib: {action} on the beat, at every ring. That keeps the board level \xE2\x80\x93 or you slip off.", "beat_cue", "beat_tap", TutInputE::NONE, 0.5f,
              0.0f );
        step( "Am Ende ein letzter Ring: der Absprung vom Feature.", "At the end one last ring: the pop off the feature.", "off_cue", "", TutInputE::NONE, 0.5f, 3.0f );
        step( "Am Kicker: {action} am Ring dr\xC3\xBC" "cken und halten \xE2\x80\x93 das Brett dreht, bis du losl\xC3\xA4sst. Lass los, wenn der Z\xC3\xA4hler das Ziel zeigt.",
              "At a kicker: press {action} at the ring and hold it \xE2\x80\x93 the board turns until you let go. Let go when the counter shows the target.",
              "lip_cue", "target", TutInputE::NONE, 0.4f, 0.0f );
        step( "Halte {second} f\xC3\xBC" "r den Griff, dann tippe {action} am Ring der Landung.", "Hold {second} for the grab, then tap {action} at the landing's ring.",
              "landring", "", TutInputE::NONE, 0.4f, 4.0f );
        step( "F\xC3\xBC" "nf Richter werten den ganzen Lauf: Schwierigkeit, Sauberkeit, H\xC3\xB6he, Stil. Ein Sturz kostet viel. Viel Erfolg!",
              "Five judges mark the whole run: difficulty, execution, amplitude, style. A fall costs a lot. Good luck!", "result", "", TutInputE::NONE, 1.0f, 8.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

const SportInfoS &slopestyleInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_SLOPESTYLE;
        i.m_nameDe = "Slopestyle";
        i.m_nameEn = "Slopestyle";
        i.m_placeDe = "Park";
        i.m_placeEn = "Park";
        i.m_placeCount = slopeInfoPlaces;
        i.m_placeName = slopeInfoName;
        i.m_placeResort = slopeInfoResort;
        i.m_make = slopeInfoMake;
        i.m_info = slopeInfoLine;
        i.m_help = slopeInfoHelp;
        i.m_suite = "slopestyle";
        i.m_check = slopestyleCheck;
        i.m_tutorial = slopeTutorial;
        i.m_placeLight = slopeInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
