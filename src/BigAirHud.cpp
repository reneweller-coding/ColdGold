/**
 * @file BigAirHud.cpp
 * @brief Big air's display, its guide text, its menu entry and its "Erste Schritte".
 * @author Rene Weller
 */
#include "BigAir.h"

#include "BigAirInternal.h"
#include "Broadcast.h"
#include "Lang.h"
#include "ResultBoard.h"

namespace coldgold
{

namespace
{

/**
 * @param[in] t  a trick
 * @param[in] g  the rider is goofy
 * @return "Frontside" or "Backside" for a spin, "" for a flip
 */
const char *sideWord( const BoardTrickS &t, bool g )
{
    return t.m_family == BoardFamilyE::FLIP ? "" : t.m_dir * ( g ? -1 : 1 ) > 0 ? "Frontside" : "Backside";
}

/**
 * @param[in] f  a family
 * @return its name
 */
const char *familyWord( BoardFamilyE f )
{
    return f == BoardFamilyE::SPIN ? L( "Drehung", "Spin" ) : f == BoardFamilyE::CORK ? "Cork" : L( "Salto", "Flip" );
}

}   // namespace

void BigAir::drawPick( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 215 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color good = goodColor(), bad = badColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings ), cam = cameraName( c.m_gamepad, c.m_settings );
    const float pw = 760 * s, ph = 340 * s, px = w * 0.5f - pw * 0.5f, py = h - ph - 28 * s;
    ui.panel( { px, py, pw, ph }, glass );
    const bool safe = bigAirSafe( m_trick, m_difficulty );
    float      y = py + 14 * s;
    ui.text( trickName( m_trick, m_goofy[m_human] ), px + pw * 0.5f, y, 32 * s, accent, AlignE::CENTER );
    y += 44 * s;
    ui.text( safe ? L( "sicher", "safe" ) : L( "riskant", "risky" ), px + pw - 24 * s, py + 16 * s, 20 * s, safe ? good : bad, AlignE::RIGHT );
    // The four choices, each with the button that changes it.
    const float c0 = px + 28 * s, c1 = px + 250 * s;
    auto        row = [&]( const std::string &label, float yy ) { ui.text( label, c0, yy, 20 * s, dim ); };
    row( std::string( L( "Richtung", "Direction" ) ) + "  (" + ( c.m_gamepad ? "\xE2\x97\x80 \xE2\x96\xB6" : "\xE2\x86\x90 \xE2\x86\x92" ) + ")", y );
    {
        const bool left = m_trick.m_dir > 0;
        ui.text( m_trick.m_family == BoardFamilyE::FLIP ? L( "R\xC3\xBC" "ckw\xC3\xA4rts", "Backward" ) : L( "Links herum", "Turn left" ), c1, y, 22 * s, left ? accent : dim );
        ui.text( m_trick.m_family == BoardFamilyE::FLIP ? L( "Vorw\xC3\xA4rts", "Forward" ) : L( "Rechts herum", "Turn right" ), c1 + 220 * s, y, 22 * s, left ? dim : accent );
        const std::string sw = sideWord( m_trick, m_goofy[m_human] );
        if ( !sw.empty() ) ui.text( sw, px + pw - 24 * s, y + 2 * s, 18 * s, dim, AlignE::RIGHT );
    }
    y += 38 * s;
    row( std::string( L( "Drall", "Turn" ) ) + "  (" + ( c.m_gamepad ? "\xE2\x96\xB2 \xE2\x96\xBC" : "\xE2\x86\x91 \xE2\x86\x93" ) + ")", y );
    {
        float x = c1;
        for ( int d : bigAirDegrees( m_trick.m_family ) )
        {
            const bool me = d == m_trick.m_degrees;
            ui.text( std::to_string( d ), x, y + ( me ? 0.0f : 3.0f * s ), me ? 24 * s : 18 * s, me ? accent : dim );
            x += ( me ? 64.0f : 52.0f ) * s;
        }
    }
    y += 38 * s;
    row( std::string( L( "Art", "Style" ) ) + "  (" + cam + ")", y );
    {
        float x = c1;
        for ( int f = 0; f < 3; ++f )
        {
            const bool me = f == static_cast<int>( m_trick.m_family );
            ui.text( familyWord( static_cast<BoardFamilyE>( f ) ), x, y, 22 * s, me ? accent : dim );
            x += 140 * s;
        }
    }
    y += 38 * s;
    row( std::string( L( "Griff", "Grab" ) ) + "  (" + second + ")", y );
    ui.text( grabName( m_trick.m_grab ), c1, y, 22 * s, accent );
    y += 40 * s;
    // How hard it is: a bar, and what counts.
    const float dd = trickDifficulty( m_trick ) / 40.0f;
    DrawRectangleRec( { c0, y, pw - 56 * s, 12 * s }, { 60, 70, 90, 220 } );
    DrawRectangleRec( { c0, y, ( pw - 56 * s ) * dd, 12 * s }, safe ? good : accent );
    ui.text( std::string( L( "Schwierigkeit ", "Difficulty " ) ) + number( trickDifficulty( m_trick ), 0 ) + " / 40", c0, y + 16 * s, 18 * s, dim );
    y += 44 * s;
    std::string rule = L( "Es z\xC3\xA4hlen die zwei besten L\xC3\xA4ufe in verschiedenen Richtungen.", "Your two best runs in different directions count." );
    const int   taken = m_event.directionTaken( m_human );
    if ( taken >= 0 && m_event.attempt() > 0 )
        rule = L( "Dein bester Lauf ging die andere Richtung: dreh jetzt anders herum f\xC3\xBC" "r die zweite Wertung.",
                  "Your best run went the other way: turn the other way now for the second score." );
    ui.text( rule, px + pw * 0.5f, y, 19 * s, ink, AlignE::CENTER );
    ui.text( act + L( ": los", ": go" ), px + pw * 0.5f, y + 28 * s, 24 * s, accent, AlignE::CENTER );
}

void BigAir::drawAirHud( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 190 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const Color good = goodColor();
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    const CueWindowS  win = cueWindow( m_difficulty );
    const Vector2     cueAt = { w * 0.5f, h * 0.60f };

    // The ring at the lip (the take-off) or at the landing.
    CueS cue;
    cue.m_centre = cueAt;
    cue.m_scale = s * 1.35f;
    cue.m_lead = win.m_lead + 0.25f;
    cue.m_perfect = win.m_perfect;
    cue.m_late = win.m_good;
    if ( m_phase == PhaseE::INRUN )
    {
        const float lead = untilLip();
        if ( lead < cue.m_lead + 0.6f && !m_popTapped )
        {
            cue.m_until = lead;
            drawCue( cue );
            drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
            ui.text( act + L( " dr\xC3\xBC" "cken und gedr\xC3\xBC" "ckt halten: das Brett dreht", " press and hold: the board turns" ), w * 0.5f, cueAt.y + 62 * s, 22 * s, ink,
                     AlignE::CENTER );
        }
        else
            drawCueGlyph( ui, cueAt, s * 1.35f, act, false, 80.0f );
    }
    else if ( m_phase == PhaseE::AIR && !m_air.touched() && m_air.left() < cue.m_lead + 0.2f && !m_air.landTapped() )
    {
        cue.m_until = m_air.left();
        drawCue( cue );
        drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
        ui.text( act + L( ": Landung", ": landing" ), w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
    }
    if ( m_popVerdict != CueVerdictE::NONE ) drawCueVerdict( ui, m_popVerdict, m_popAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_air.landVerdict() != CueVerdictE::NONE ) drawCueVerdict( ui, m_air.landVerdict(), m_air.verdictAge(), cueAt.x, cueAt.y - 90 * s, s * 1.2f );
    if ( m_phase != PhaseE::AIR ) return;

    // The counter: what the turn will be if the button is let go now, against the turn wanted; the grab beside it.
    const Vector2 o = { w * 0.5f - 130 * s, h - 118 * s };
    const float   rad = 66 * s;
    const float   target = m_air.target(), pred = m_air.predicted();
    const float   frac = target > 0.0f ? clampf( pred / target, 0.0f, 1.2f ) : 1.0f;
    DrawCircleV( o, rad + 14 * s, glass );
    DrawRing( o, rad - 9 * s, rad, -90.0f, 270.0f, 64, { 60, 70, 90, 230 } );
    DrawRing( o, rad - 9 * s, rad, -90.0f, -90.0f + 360.0f * std::min( frac, 1.0f ), 64, frac > 1.03f ? badColor() : ( m_air.releaseNow() ? good : accent ) );
    ui.text( number( std::max( pred, 0.0f ), 0 ), o.x, o.y - 24 * s, 34 * s, ink, AlignE::CENTER );
    ui.text( "/ " + number( target, 0 ), o.x, o.y + 12 * s, 20 * s, dim, AlignE::CENTER );
    if ( target > 0.0f )
    {
        const bool holding = m_air.rate() > 30.0f;
        std::string hint = m_air.releaseNow() ? std::string( L( "LOS LASSEN!", "LET GO!" ) ) : holding ? std::string( L( "weiter halten", "keep holding" ) ) : act + L( " halten", " held" );
        if ( m_assistLand && !holding && m_air.rot() > 10.0f ) hint = L( "die Hilfe landet f\xC3\xBC" "r dich", "the assist lands for you" );
        ui.text( hint, o.x, o.y + rad + 22 * s, 20 * s, m_air.releaseNow() ? good : ink, AlignE::CENTER );
    }
    const Vector2 g = { w * 0.5f + 130 * s, h - 118 * s };
    DrawCircleV( g, rad + 14 * s, glass );
    drawCueGlyph( ui, { g.x, g.y - 22 * s }, s, second, m_air.grabAmount() > 0.5f || m_air.grabHeld() > 0.0f, 70.0f );
    const float bw = 100 * s;
    DrawRectangleRec( { g.x - bw * 0.5f, g.y + 18 * s, bw, 10 * s }, { 60, 70, 90, 230 } );
    DrawRectangleRec( { g.x - bw * 0.5f, g.y + 18 * s, bw * clampf( m_air.grabHeld() / 0.7f, 0.0f, 1.0f ), 10 * s }, m_air.grabHeld() >= 0.45f ? good : accent );
    ui.text( grabName( m_trick.m_grab ), g.x, g.y + 36 * s, 20 * s, ink, AlignE::CENTER );
}

void BigAir::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const RecordS     rec = c.m_settings.best( "bigair", venueName() );
    if ( m_replay.on() )
    {
        drawReplayBadge( ui, act + L( ": weiter", ": go on" ) + "    " + cameraName( c.m_gamepad, c.m_settings ) +
                                 L( ": Kamera", ": camera" ) );
        return;
    }

    // The venue, the round, the run, the player.
    ui.panel( { 24 * s, 24 * s, 460 * s, 84 * s }, glass );
    ui.text( std::string( "Big Air \xC2\xB7 " ) + venueName(), 40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_event.roundName( m_jumpRound ) + L( "  \xC2\xB7  Lauf ", "  \xC2\xB7  run " ) + std::to_string( m_jumpAttempt + 1 ) + "/" + std::to_string( m_event.spec( m_jumpRound ).m_attempts );
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    // The trick called, the line to beat and what counts.
    if ( m_phase != PhaseE::RESULT && !( m_phase == PhaseE::OUTRUN && m_phaseTime > 1.4f ) )
    {
        ui.panel( { w - 404 * s, 24 * s, 380 * s, 84 * s }, glass );
        ui.text( trickName( m_trick, m_goofy[m_human] ), w - 214 * s, 30 * s, 24 * s, ink, AlignE::CENTER );
        const float cut = m_event.cutLine( m_jumpRound ), lead = m_event.leader();
        std::string line = L( "Zwei beste Wertungen, verschiedene Richtungen", "Best two scores, different directions" );
        ui.text( line, w - 214 * s, 64 * s, 18 * s, accent, AlignE::CENTER );
        std::string info;
        if ( cut > 0.0f )
            info = std::string( L( "Weiter ab ", "To go on: " ) ) + number( cut, 1 );
        else if ( lead > 0.0f )
            info = std::string( L( "F\xC3\xBChrung ", "Lead " ) ) + number( lead, 1 );
        if ( rec.m_points > 0.0f ) info += std::string( info.empty() ? "" : "  \xC2\xB7  " ) + L( "Rekord ", "Record " ) + number( rec.m_points, 1 );
        if ( !info.empty() ) ui.text( info, w - 214 * s, 86 * s, 16 * s, dim, AlignE::CENTER );
    }

    switch ( m_phase )
    {
    case PhaseE::PICK:
        if ( m_demo )
            ui.text( trickName( m_trick, m_goofy[m_human] ), w * 0.5f, hgt - 90 * s, 34 * s, accent, AlignE::CENTER );
        else
            drawPick( c );
        break;
    case PhaseE::INRUN:
    case PhaseE::AIR:
        drawAirHud( c );
        if ( m_phase == PhaseE::INRUN )
            ui.text( number( m_v * 3.6f, 0 ) + " km/h", 40 * s, hgt - 56 * s, 26 * s, ink );
        break;
    case PhaseE::OUTRUN:
        drawAirHud( c );
        break;
    case PhaseE::RESULT:
    {
        // The kiss and cry first (or the rider getting up after a fall): the score in a lower third.
        if ( KissCry::shown( m_kissT, m_kissLen ) )
        {
            KissCry::drawPanel( ui, m_kissT, number( m_score.m_points, 1 ),
                                std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) +
                                    ( m_run.m_fall ? L( " \xC2\xB7 Sturz", " \xC2\xB7 fall" ) : "" ),
                                m_newBest && !m_demo,
                                m_demo ? std::string() : std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": weiter", ": continue" ) );
            break;
        }
        const float pw = 440 * s, tw = 620 * s, gap = 20 * s, ph = 520 * s;
        const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f + 16 * s;
        const TvReveal reveal( "bigair:card", { px, py, pw, ph } );
        drawBoardJudges( ui, { px, py, pw, ph }, m_score, trickName( m_run.m_done, m_goofy[m_human] ) + ( m_run.m_done.m_degrees != m_run.m_called.m_degrees ? "  (" + std::string( L( "angesagt ", "called " ) ) + trickName( m_run.m_called, m_goofy[m_human], false ) + ")" : "" ), m_newBest && !m_demo );
        // What the judges saw.
        std::string note;
        if ( m_run.m_fall )
            note = L( "Sturz", "Fall" );
        else
        {
            note = m_run.m_spinErr < 12.0f ? std::string( L( "Landung sauber", "clean landing" ) ) : number( m_run.m_spinErr, 0 ) + L( "\xC2\xB0 schief gelandet", "\xC2\xB0 off the line" );
            if ( m_run.m_grabLate ) note += L( "  \xC2\xB7  Griff zu sp\xC3\xA4t gel\xC3\xB6st", "  \xC2\xB7  grab let go too late" );
        }
        note += "  \xC2\xB7  " + std::string( m_run.m_pop > 0.9f ? L( "Absprung perfekt", "perfect pop" ) : L( "Absprung schwach", "weak pop" ) );
        ui.text( note, px + pw * 0.5f, py + ph - 34 * s, 17 * s, m_run.m_fall ? bad : dim, AlignE::CENTER );
        const int me = m_event.athleteOf( m_human );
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
        else if ( m_event.round() > m_jumpRound )
        {
            const bool on = !m_event.out( m_human );
            line = on ? std::string( L( "Weiter: ", "On to " ) ) + m_event.roundName( m_event.round() ) : std::string( L( "Ausgeschieden", "Out" ) );
            col = on ? good : bad;
        }
        else if ( me >= 0 )
            line = std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) + L( " bisher", " so far" );
        ui.text( line, px + pw * 0.5f, py + ph + 12 * s, 28 * s, col, AlignE::CENTER );
        m_event.draw( ui, { px + pw + gap, py, tw, ph }, m_event.finished() ? m_event.rounds() : m_jumpRound,
                      m_event.finished() ? L( "Ergebnis", "Result" ) : m_event.roundName( m_jumpRound ) );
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
        break;
    }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The guide, the menu entry, the tutorial.

std::string BigAir::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    switch ( m_phase )
    {
    case PhaseE::PICK:
        return L( "Links/rechts: die Drehrichtung \xC2\xB7 hoch/runter: wie weit \xC2\xB7 ", "Left/right: which way to turn \xC2\xB7 up/down: how far \xC2\xB7 " ) + act +
               L( ": los", ": go" );
    case PhaseE::INRUN: return act + L( " genau dr\xC3\xBC" "cken, wenn sich der Ring schlie\xC3\x9Ft, und halten", " exactly as the ring closes, and hold it" );
    case PhaseE::AIR:
        if ( m_air.releaseNow() ) return L( "Jetzt loslassen!", "Let go now!" );
        if ( m_air.left() < 1.0f && !m_air.landTapped() ) return act + L( " tippen, wenn sich der Ring schlie\xC3\x9Ft: die Landung", " tap as the ring closes: the landing" );
        if ( m_air.rate() > 30.0f ) return second + L( " halten: der Griff \xC2\xB7 loslassen, wenn der Z\xC3\xA4hler das Ziel zeigt", " held: the grab \xC2\xB7 let go when the counter shows the turn" );
        return act + L( " halten: das Brett dreht", " held: the board turns" );
    default: return "";
    }
}

float BigAir::guideTimeScale() const
{
    if ( m_phase == PhaseE::INRUN ) return untilLip() < 0.6f ? 0.45f : 1.0f;
    if ( m_phase == PhaseE::AIR && ( m_air.releaseNow() || m_air.left() < 0.7f ) ) return 0.5f;
    return 1.0f;
}

namespace
{

/** @return the places' count */
int bigAirInfoPlaces() { return bigAirPlaces(); }

/**
 * @param[in] place  a venue
 * @return its name
 */
std::string bigAirInfoName( int place ) { return bigAirPlaceName( place ); }

/**
 * @param[in] place  a venue
 * @return its resort and nation for the picker
 */
std::string bigAirInfoResort( int place )
{
    const BigAirVenueS &v = bigAirVenues()[static_cast<size_t>( std::clamp( place, 0, bigAirPlaces() - 1 ) )];
    const ResortS      &r = resortByKey( v.m_resort );
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

/**
 * @param[in] place  a venue
 * @return its own light (WeatherE): the city ramps' floodlit nights
 */
int bigAirInfoLight( int place )
{
    return bigAirVenues()[static_cast<size_t>( std::clamp( place, 0, bigAirPlaces() - 1 ) )].m_light;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> bigAirInfoMake( SportContextS &c, int place ) { return std::make_unique<BigAir>( c, place ); }

/**
 * @param[in] s      the settings (the record)
 * @param[in] place  the venue
 * @return the menu's line on it
 */
std::string bigAirInfoLine( const SettingsS &s, int place )
{
    const BigAirVenueS &v = bigAirVenues()[static_cast<size_t>( std::clamp( place, 0, bigAirPlaces() - 1 ) )];
    const RecordS       rec = s.best( "bigair", v.m_name );
    std::string         line = std::string( v.note() ) + L( " \xC2\xB7 drei L\xC3\xA4ufe, zwei Wertungen \xC2\xB7 Quali und Finale", " \xC2\xB7 three runs, two scores \xC2\xB7 qualification and final" );
    if ( rec.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 Rekord ", " \xC2\xB7 record " ) ) + number( rec.m_points, 1 );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string bigAirInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s ), second = secondName( gamepad, s );
    return std::string( L( "vor dem Lauf: Richtung, Drall, Art, Griff w\xC3\xA4hlen \xC2\xB7 ", "before the run: pick direction, turn, style, grab \xC2\xB7 " ) ) + act +
           L( " am Ring dr\xC3\xBC" "cken und halten: Drehung, loslassen am Ziel \xC2\xB7 ", " at the ring and hold: turn, let go at the target \xC2\xB7 " ) + second +
           L( " halten: Griff \xC2\xB7 am zweiten Ring ", " held: grab \xC2\xB7 at the second ring " ) + act + L( ": Landung", ": the landing" );
}

/** @return big air's "Erste Schritte": the menu, the ring at the lip, the turn, the grab, the landing's ring, the judges */
const TutorialS *bigAirTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Big Air";
        tut.m_nameEn = "First steps: big air";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time, bool freeze = false )
        {
            TutorialStepS s;
            s.m_de = de;
            s.m_en = en;
            s.m_show = show;
            s.m_done = done;
            s.m_input = in;
            s.m_slow = slow;
            s.m_time = time;
            s.m_freeze = freeze;
            tut.m_steps.push_back( s );
        };
        step( "Willkommen am Absprung! Mit {left} und {right} w\xC3\xA4hlst du die Drehrichtung, mit hoch und runter wie weit sich das Brett dreht. {action}: los.",
              "Welcome to the top! {left} and {right} pick which way you turn, up and down how far the board turns. {action}: go.", "pick", "go", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Unten schlie\xC3\x9Ft sich ein Ring um {action}. Dr\xC3\xBC" "cke genau dann, wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 und halte die Taste gedr\xC3\xBC" "ckt.",
              "Down the ramp a ring closes round {action}. Press exactly as it closes \xE2\x80\x93 and keep the button held.", "ring", "pop", TutInputE::NONE, 0.30f, 0.0f );
        step( "In der Luft dreht das Brett, solange du {action} h\xC3\xA4ltst. Der Z\xC3\xA4hler zeigt, wie weit es dreht, wenn du jetzt loslassen w\xC3\xBC" "rdest.",
              "In the air the board turns as long as you hold {action}. The counter shows the turn you would get if you let go now.", "spin", "target", TutInputE::NONE, 0.8f, 0.0f );
        step( "Lass los, wenn der Z\xC3\xA4hler das Ziel zeigt! Dann stoppt die Drehung von selbst.", "Let go when the counter shows the target! The turn stops by itself.", "target", "",
              TutInputE::NONE, 0.35f, 3.0f );
        step( "Halte {second}: der Griff. Eine Weile halten, das gibt Stilpunkte.", "Hold {second}: the grab. Hold it a while for style points.", "grab", "grabbed", TutInputE::NONE, 0.7f, 0.0f );
        step( "Der zweite Ring: tippe {action}, wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 das ist die Landung.", "The second ring: tap {action} as it closes \xE2\x80\x93 that is the landing.", "landring",
              "landtap", TutInputE::NONE, 0.30f, 0.0f );
        step( "F\xC3\xBCnf Richter geben Punkte; der h\xC3\xB6" "chste und der niedrigste fallen weg. Von drei L\xC3\xA4ufen z\xC3\xA4hlen die zwei besten in verschiedenen Richtungen. Viel Erfolg!",
              "Five judges give points; the highest and the lowest are struck. Of three runs the best two in different directions count. Good luck!", "result", "", TutInputE::NONE, 1.0f, 9.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

const SportInfoS &bigAirInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_BIGAIR;
        i.m_nameDe = "Snowboard Big Air";
        i.m_nameEn = "Snowboard Big Air";
        i.m_placeDe = "Anlage";
        i.m_placeEn = "Venue";
        i.m_placeCount = bigAirInfoPlaces;
        i.m_placeName = bigAirInfoName;
        i.m_placeResort = bigAirInfoResort;
        i.m_make = bigAirInfoMake;
        i.m_info = bigAirInfoLine;
        i.m_help = bigAirInfoHelp;
        i.m_suite = "snowboard";
        i.m_check = checkBigAir;
        i.m_tutorial = bigAirTutorial;
        i.m_placeLight = bigAirInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
