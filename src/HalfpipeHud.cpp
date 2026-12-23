/**
 * @file HalfpipeHud.cpp
 * @brief The halfpipe's display, its guide text, its menu entry and its "Erste Schritte".
 * @author Rene Weller
 */
#include "Halfpipe.h"

#include "Broadcast.h"
#include "Lang.h"
#include "ResultBoard.h"

namespace coldgold
{

void Halfpipe::drawPlan( SportContextS &c )
{
    Ui         &ui = c.m_ui;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const Color glass = { 10, 18, 34, 215 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 }, accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings ), cam = cameraName( c.m_gamepad, c.m_settings );
    const int   n = static_cast<int>( m_plan.size() );
    const float cw = 112 * s, pw = std::max( 760.0f * s, static_cast<float>( n ) * cw + 60 * s ), ph = 330 * s, px = w * 0.5f - pw * 0.5f, py = h - ph - 28 * s;
    ui.panel( { px, py, pw, ph }, glass );
    ui.text( L( "Dein Lauf: sechs Tricks planen", "Your run: plan the hits" ), px + pw * 0.5f, py + 12 * s, 28 * s, accent, AlignE::CENTER );
    const float x0 = px + ( pw - static_cast<float>( n ) * cw ) * 0.5f;
    for ( int i = 0; i < n; ++i )
    {
        const SlotS &sl = m_plan[static_cast<size_t>( i )];
        const float  x = x0 + static_cast<float>( i ) * cw, y = py + 56 * s;
        const bool   me = i == m_cursor;
        ui.panel( { x + 4 * s, y, cw - 8 * s, 150 * s }, me ? Color{ 255, 196, 40, 70 } : Color{ 30, 40, 64, 160 } );
        ui.text( std::to_string( i + 1 ) + ".", x + cw * 0.5f, y + 6 * s, 18 * s, dim, AlignE::CENTER );
        ui.text( sl.m_degrees > 0 ? std::to_string( sl.m_degrees ) : std::string( L( "Gerade", "Straight" ) ), x + cw * 0.5f, y + 32 * s, sl.m_degrees > 0 ? 30 * s : 22 * s, me ? accent : ink, AlignE::CENTER );
        ui.text( sl.m_degrees > 0 ? ( sl.m_dir > 0 ? L( "links herum", "turn left" ) : L( "rechts herum", "turn right" ) ) : "", x + cw * 0.5f, y + 76 * s, 16 * s, dim, AlignE::CENTER );
        ui.text( grabName( sl.m_grab ), x + cw * 0.5f, y + 104 * s, 20 * s, ink, AlignE::CENTER );
        const BoardTrickS t = { BoardFamilyE::SPIN, sl.m_dir, sl.m_degrees, sl.m_grab };
        DrawRectangleRec( { x + 14 * s, y + 134 * s, cw - 28 * s, 8 * s }, { 60, 70, 90, 220 } );
        DrawRectangleRec( { x + 14 * s, y + 134 * s, ( cw - 28 * s ) * trickDifficulty( t ) / 30.0f, 8 * s }, me ? accent : Color{ 160, 190, 230, 255 } );
    }
    const float y = py + 222 * s;
    ui.text( std::string( c.m_gamepad ? L( "Stick links/rechts", "Stick left/right" ) : L( "Pfeile links/rechts", "Arrows left/right" ) ) + L( ": Trick w\xC3\xA4hlen  \xC2\xB7  hoch/runter: wie weit  \xC2\xB7  ", ": pick a hit  \xC2\xB7  up/down: how far  \xC2\xB7  " ) +
                 second + L( ": Griff  \xC2\xB7  ", ": grab  \xC2\xB7  " ) + cam + L( ": Richtung", ": direction" ),
             px + pw * 0.5f, y, 18 * s, dim, AlignE::CENTER );
    ui.text( L( "Je weiter der Drall, desto mehr z\xC3\xA4hlt er \xE2\x80\x93 aber jeder Sturz beendet den Lauf. Eine bunte Mischung (Richtung, Griffe) bringt Punkte.",
                "The bigger the turn, the more it counts \xE2\x80\x93 but a fall ends the run. A good mix (directions, grabs) earns points." ),
             px + pw * 0.5f, y + 28 * s, 17 * s, dim, AlignE::CENTER );
    ui.text( act + L( ": los", ": go" ), px + pw * 0.5f, y + 62 * s, 26 * s, accent, AlignE::CENTER );
}

void Halfpipe::drawHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), hgt = static_cast<float>( GetScreenHeight() );
    const Color       glass = { 10, 18, 34, 170 }, ink = { 250, 250, 252, 255 }, dim = { 190, 200, 215, 255 };
    const Color       good = goodColor(), bad = badColor(), accent = { 255, 196, 40, 255 };
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    const RecordS     rec = c.m_settings.best( "halfpipe", venueName() );
    if ( m_replay.on() )
    {
        drawReplayBadge( ui, act + L( ": weiter", ": go on" ) + "    " + cameraName( c.m_gamepad, c.m_settings ) +
                                 L( ": Kamera", ": camera" ) );
        return;
    }
    const CueWindowS  win = cueWindow( m_difficulty );

    ui.panel( { 24 * s, 24 * s, 480 * s, 84 * s }, glass );
    ui.text( std::string( "Halfpipe \xC2\xB7 " ) + venueName(), 40 * s, 32 * s, 28 * s, ink );
    std::string sub = m_event.roundName( m_runRound ) + L( "  \xC2\xB7  Lauf ", "  \xC2\xB7  run " ) + std::to_string( m_runAttempt + 1 ) + "/" + std::to_string( m_event.spec( m_runRound ).m_attempts );
    if ( m_players > 1 ) sub = Race::humanName( m_human, m_players ) + "  \xC2\xB7  " + sub;
    ui.text( sub, 40 * s, 70 * s, 20 * s, accent );

    if ( m_phase != PhaseE::RESULT )
    {
        ui.panel( { w - 404 * s, 24 * s, 380 * s, 84 * s }, glass );
        ui.text( std::string( L( "Das Beste z\xC3\xA4hlt \xC2\xB7 ", "The best run counts \xC2\xB7 " ) ) + number( static_cast<float>( m_spec.wall() ), 1 ) + " m", w - 214 * s, 36 * s, 20 * s, accent, AlignE::CENTER );
        const float cut = m_event.cutLine( m_runRound ), lead = m_event.leader();
        std::string info;
        if ( cut > 0.0f )
            info = std::string( L( "Weiter ab ", "To go on: " ) ) + number( cut, 1 );
        else if ( lead > 0.0f )
            info = std::string( L( "F\xC3\xBChrung ", "Lead " ) ) + number( lead, 1 );
        if ( rec.m_points > 0.0f ) info += std::string( info.empty() ? "" : "  \xC2\xB7  " ) + L( "Rekord ", "Record " ) + number( rec.m_points, 1 );
        ui.text( info, w - 214 * s, 70 * s, 18 * s, dim, AlignE::CENTER );
    }

    if ( m_phase == PhaseE::PLAN )
    {
        if ( m_demo )
            ui.text( L( "Der Computer f\xC3\xA4hrt", "The computer rides" ), w * 0.5f, hgt - 90 * s, 34 * s, accent, AlignE::CENTER );
        else
            drawPlan( c );
        return;
    }
    if ( m_phase == PhaseE::RIDE )
    {
        // The hits as a row of boxes: planned, done, the one on now.
        const int   n = m_hitsWanted;
        const float bw = 64 * s, x0 = w * 0.5f - static_cast<float>( n ) * bw * 0.5f;
        for ( int i = 0; i < n; ++i )
        {
            const SlotS &sl = m_plan[static_cast<size_t>( i )];
            const bool   done = i < static_cast<int>( m_hits.size() ), now = i == m_hit && !m_fell;
            const Color  fill = done ? ( m_hits[static_cast<size_t>( i )].m_fall ? Color{ 160, 40, 40, 200 } : Color{ 40, 120, 70, 210 } ) : now ? Color{ 255, 196, 40, 120 } : Color{ 30, 40, 64, 170 };
            ui.panel( { x0 + static_cast<float>( i ) * bw + 3 * s, 120 * s, bw - 6 * s, 44 * s }, fill );
            ui.text( std::to_string( done ? m_hits[static_cast<size_t>( i )].m_done.m_degrees : sl.m_degrees ), x0 + ( static_cast<float>( i ) + 0.5f ) * bw, 128 * s, 22 * s, now ? accent : ink, AlignE::CENTER );
        }
        // The pump's ring at the bottom, the take-off's ring at the lip, the counter and the grab in the air.
        const Vector2 cueAt = { w * 0.5f, hgt * 0.60f };
        CueS          cue;
        cue.m_centre = cueAt;
        cue.m_scale = s * 1.35f;
        cue.m_lead = win.m_lead + 0.25f;
        cue.m_perfect = win.m_perfect;
        cue.m_late = win.m_good;
        if ( m_leg == LegE::DOWN && !m_pumped && !m_fell )
        {
            const float lead = untilBottom();
            if ( lead < cue.m_lead + 0.2f )
            {
                cue.m_until = lead;
                drawCue( cue );
                drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
                ui.text( act + L( " tippen: pumpen", " tap: pump" ), w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
            }
        }
        else if ( m_leg == LegE::UP && !m_popTapped && !m_fell && m_hit < m_hitsWanted )
        {
            const float lead = untilLip();
            if ( lead < cue.m_lead + 0.2f )
            {
                cue.m_until = lead;
                drawCue( cue );
                drawCueGlyph( ui, cueAt, s * 1.35f, act, true, 80.0f );
                ui.text( act + L( " dr\xC3\xBC" "cken und halten: der Absprung", " press and hold: the take-off" ), w * 0.5f, cueAt.y + 62 * s, 22 * s, ink, AlignE::CENTER );
            }
        }
        if ( m_pumpVerdict != CueVerdictE::NONE && m_pumpAge < 1.2f ) drawCueVerdict( ui, m_pumpVerdict, m_pumpAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
        if ( m_popVerdict != CueVerdictE::NONE && m_popAge < 1.2f ) drawCueVerdict( ui, m_popVerdict, m_popAge, cueAt.x, cueAt.y - 90 * s, s * 1.2f );
        if ( m_leg == LegE::AIR )
        {
            const Vector2 o = { w * 0.5f - 130 * s, hgt - 118 * s };
            const float   rad = 66 * s, target = m_air.target(), pred = m_air.predicted();
            const float   frac = target > 0.0f ? clampf( pred / target, 0.0f, 1.2f ) : 1.0f;
            const Color   gl = { 10, 18, 34, 190 };
            DrawCircleV( o, rad + 14 * s, gl );
            DrawRing( o, rad - 9 * s, rad, -90.0f, 270.0f, 64, { 60, 70, 90, 230 } );
            DrawRing( o, rad - 9 * s, rad, -90.0f, -90.0f + 360.0f * std::min( frac, 1.0f ), 64, frac > 1.03f ? bad : ( m_air.releaseNow() ? good : accent ) );
            ui.text( number( std::max( pred, 0.0f ), 0 ), o.x, o.y - 24 * s, 34 * s, ink, AlignE::CENTER );
            ui.text( "/ " + number( target, 0 ), o.x, o.y + 12 * s, 20 * s, dim, AlignE::CENTER );
            if ( target > 0.0f )
                ui.text( m_air.releaseNow() ? std::string( L( "LOS LASSEN!", "LET GO!" ) ) : act + L( " halten", " held" ), o.x, o.y + rad + 22 * s, 20 * s, m_air.releaseNow() ? good : ink, AlignE::CENTER );
            const Vector2 g = { w * 0.5f + 130 * s, hgt - 118 * s };
            DrawCircleV( g, rad + 14 * s, gl );
            drawCueGlyph( ui, { g.x, g.y - 22 * s }, s, second, m_air.grabAmount() > 0.5f, 70.0f );
            const float gw = 100 * s;
            DrawRectangleRec( { g.x - gw * 0.5f, g.y + 18 * s, gw, 10 * s }, { 60, 70, 90, 230 } );
            DrawRectangleRec( { g.x - gw * 0.5f, g.y + 18 * s, gw * clampf( m_air.grabHeld() / 0.7f, 0.0f, 1.0f ), 10 * s }, m_air.grabHeld() >= 0.45f ? good : accent );
            ui.text( grabName( slot().m_grab ), g.x, g.y + 36 * s, 20 * s, ink, AlignE::CENTER );
            ui.text( number( m_apex, 1 ) + " m", w * 0.5f, hgt - 40 * s, 22 * s, dim, AlignE::CENTER );
        }
        return;
    }
    // The kiss and cry first (or the rider getting up after a fall): the score in a lower third.
    if ( KissCry::shown( m_kissT, m_kissLen ) )
    {
        KissCry::drawPanel( ui, m_kissT, number( m_score.m_points, 1 ),
                            std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) +
                                ( m_fell ? L( " \xC2\xB7 Sturz", " \xC2\xB7 fall" ) : "" ),
                            m_newBest && !m_demo,
                            m_demo ? std::string() : std::string( actionName( c.m_gamepad, c.m_settings ) ) + L( ": weiter", ": continue" ) );
        return;
    }
    // The result: the judges' marks, the hits, the standings.
    const float pw = 440 * s, tw = 620 * s, gap = 20 * s, ph = 520 * s;
    const float px = w * 0.5f - ( pw + gap + tw ) * 0.5f, py = hgt * 0.5f - ph * 0.5f + 16 * s;
    const TvReveal reveal( "halfpipe:card", { px, py, pw, ph } );
    drawBoardJudges( ui, { px, py, pw, ph }, m_score, std::to_string( static_cast<int>( m_hits.size() ) ) + L( " von ", " of " ) + std::to_string( m_hitsWanted ) + L( " Tricks", " hits" ), m_newBest && !m_demo );
    {
        // The hits' list under the marks.
        float y = py + ph - 100 * s;
        std::string line;
        for ( const BoardRunS &r : m_hits ) line += std::to_string( r.m_done.m_degrees ) + ( r.m_fall ? "! " : " " );
        ui.text( line, px + pw * 0.5f, y, 20 * s, m_fell ? bad : ink, AlignE::CENTER );
        ui.text( m_fell ? std::string( L( "Sturz: der Lauf endet", "Fall: the run ends" ) ) : std::string( L( "alle Tricks gestanden", "every hit landed" ) ), px + pw * 0.5f, y + 30 * s, 18 * s, m_fell ? bad : dim, AlignE::CENTER );
    }
    const int   me = m_event.athleteOf( m_human );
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
    else if ( m_event.round() > m_runRound )
    {
        const bool on = !m_event.out( m_human );
        line = on ? std::string( L( "Weiter: ", "On to " ) ) + m_event.roundName( m_event.round() ) : std::string( L( "Ausgeschieden", "Out" ) );
        col = on ? good : bad;
    }
    else if ( me >= 0 )
        line = std::string( L( "Platz ", "Place " ) ) + std::to_string( m_event.place( m_human ) ) + L( " bisher", " so far" );
    ui.text( line, px + pw * 0.5f, py + ph + 12 * s, 28 * s, col, AlignE::CENTER );
    m_event.draw( ui, { px + pw + gap, py, tw, ph }, m_event.finished() ? m_event.rounds() : m_runRound, m_event.finished() ? L( "Ergebnis", "Result" ) : m_event.roundName( m_runRound ) );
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

std::string Halfpipe::guide( const SportContextS &c ) const
{
    const std::string act = actionName( c.m_gamepad, c.m_settings ), second = secondName( c.m_gamepad, c.m_settings );
    if ( m_phase == PhaseE::PLAN ) return L( "Links/rechts: einen Trick w\xC3\xA4hlen \xC2\xB7 hoch/runter: wie weit er dreht \xC2\xB7 ", "Left/right: pick a hit \xC2\xB7 up/down: how far it turns \xC2\xB7 " ) + act + L( ": los", ": go" );
    if ( m_phase != PhaseE::RIDE ) return "";
    if ( m_leg == LegE::AIR )
    {
        if ( m_air.releaseNow() ) return L( "Jetzt loslassen!", "Let go now!" );
        return second + L( " halten: der Griff \xC2\xB7 ", " held: the grab \xC2\xB7 " ) + act + L( " halten: die Drehung", " held: the turn" );
    }
    if ( m_leg == LegE::UP ) return act + L( " genau dr\xC3\xBC" "cken, wenn sich der Ring am Rand schlie\xC3\x9Ft, und halten", " exactly as the ring at the lip closes, and hold" );
    return act + L( " tippen, wenn sich der Ring unten schlie\xC3\x9Ft: das Pumpen gibt die H\xC3\xB6he", " tap as the ring at the bottom closes: the pump gives the height" );
}

float Halfpipe::guideTimeScale() const
{
    if ( m_phase != PhaseE::RIDE ) return 1.0f;
    if ( m_leg == LegE::DOWN && !m_pumped && untilBottom() < 0.6f ) return 0.45f;
    if ( m_leg == LegE::UP && !m_popTapped && untilLip() < 0.6f ) return 0.45f;
    if ( m_leg == LegE::AIR && m_air.releaseNow() ) return 0.5f;
    return 1.0f;
}

namespace
{

/** @return the places' count */
int pipeInfoPlaces() { return pipePlaces(); }

/**
 * @param[in] place  a pipe
 * @return its name
 */
std::string pipeInfoName( int place ) { return pipePlaceName( place ); }

/**
 * @param[in] place  a pipe
 * @return its resort and nation for the picker
 */
std::string pipeInfoResort( int place )
{
    const PipeVenueS &v = pipeVenues()[static_cast<size_t>( std::clamp( place, 0, pipePlaces() - 1 ) )];
    const ResortS    &r = resortByKey( v.m_resort );
    return std::string( resortName( r ) ) + ", " + r.m_nation;
}

/**
 * @param[in] place  a pipe
 * @return its own light (WeatherE)
 */
int pipeInfoLight( int place )
{
    return pipeVenues()[static_cast<size_t>( std::clamp( place, 0, pipePlaces() - 1 ) )].m_light;
}

/**
 * @param[in] c      the context
 * @param[in] place  where
 * @return the discipline
 */
std::unique_ptr<Sport> pipeInfoMake( SportContextS &c, int place ) { return std::make_unique<Halfpipe>( c, place ); }

/**
 * @param[in] s      the settings (the record)
 * @param[in] place  the pipe
 * @return the menu's line on it
 */
std::string pipeInfoLine( const SettingsS &s, int place )
{
    const PipeVenueS &v = pipeVenues()[static_cast<size_t>( std::clamp( place, 0, pipePlaces() - 1 ) )];
    const RecordS     rec = s.best( "halfpipe", v.m_name );
    std::string       line = std::string( v.note() ) + " \xC2\xB7 " + number( v.m_length, 0 ) + " m, " + L( "Wand ", "wall " ) + number( v.wall(), 1 ) + " m, " + std::to_string( v.m_hits ) +
                       L( " Tricks \xC2\xB7 Quali und Finale", " hits \xC2\xB7 qualification and final" );
    if ( rec.m_points > 0.0f ) line += std::string( L( " \xC2\xB7 Rekord ", " \xC2\xB7 record " ) ) + number( rec.m_points, 1 );
    return line;
}

/**
 * @param[in] gamepad  a gamepad is there
 * @param[in] s        the settings (the bindings)
 * @return the menu's line on the controls
 */
std::string pipeInfoHelp( bool gamepad, const SettingsS &s )
{
    const std::string act = actionName( gamepad, s ), second = secondName( gamepad, s );
    return std::string( L( "vor dem Lauf die Tricks planen \xC2\xB7 ", "plan the hits before the run \xC2\xB7 " ) ) + act +
           L( " tippen am unteren Ring: pumpen \xC2\xB7 am Rand-Ring dr\xC3\xBC" "cken und halten: Drehung, loslassen am Ziel \xC2\xB7 ", " at the ring at the bottom: pump \xC2\xB7 at the ring at the lip press and hold: turn, let go at the target \xC2\xB7 " ) +
           second + L( " halten: Griff", " held: grab" );
}

/** @return the halfpipe's "Erste Schritte": the plan, the pump, the lip, the turn, the grab, the judges */
const TutorialS *halfpipeTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Halfpipe";
        tut.m_nameEn = "First steps: halfpipe";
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
        step( "Willkommen in der Halfpipe! Du planst deine Tricks: {left}/{right} w\xC3\xA4hlt einen aus, hoch und runter, wie weit er dreht. {action}: los.",
              "Welcome to the halfpipe! You plan your hits: {left}/{right} picks one, up and down how far it turns. {action}: go.", "plan", "go", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Das Brett f\xC3\xA4hrt von allein die W\xC3\xA4nde hoch. Unten schlie\xC3\x9Ft sich ein Ring: tippe {action}, wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 das pumpt und gibt H\xC3\xB6he.",
              "The board rides up the walls by itself. At the bottom a ring closes: tap {action} as it closes \xE2\x80\x93 that pumps and gives height.", "pump", "pumped", TutInputE::NONE, 0.30f, 0.0f );
        step( "Am Rand der Wand schlie\xC3\x9Ft sich der zweite Ring: dr\xC3\xBC" "cke {action} und halte es \xE2\x80\x93 so springst du ab und das Brett dreht.",
              "At the lip of the wall the second ring closes: press {action} and hold it \xE2\x80\x93 that is the take-off, and the board turns.", "lip", "air", TutInputE::NONE, 0.30f, 0.0f );
        step( "Der Z\xC3\xA4hler zeigt die Drehung. Lass {action} los, wenn er das Ziel zeigt. Mit {second} gehst du in den Griff.",
              "The counter shows the turn. Let go of {action} when it shows the target. {second} takes the grab.", "air", "landed", TutInputE::NONE, 0.7f, 0.0f );
        step( "Weiter so: unten pumpen, oben abspringen. Sechs Tricks, danach bewerten f\xC3\xBCnf Richter den ganzen Lauf; der beste Lauf z\xC3\xA4hlt.",
              "Carry on: pump at the bottom, take off at the top. Six hits, then five judges mark the whole run; the best run counts.", "result", "", TutInputE::NONE, 1.0f, 8.0f );
        return tut;
    }();
    return &t;
}

}   // namespace

const SportInfoS &halfpipeInfo()
{
    static const SportInfoS info = []
    {
        SportInfoS i;
        i.m_discipline = D_HALFPIPE;
        i.m_nameDe = "Snowboard Halfpipe";
        i.m_nameEn = "Snowboard Halfpipe";
        i.m_placeDe = "Rinne";
        i.m_placeEn = "Pipe";
        i.m_placeCount = pipeInfoPlaces;
        i.m_placeName = pipeInfoName;
        i.m_placeResort = pipeInfoResort;
        i.m_make = pipeInfoMake;
        i.m_info = pipeInfoLine;
        i.m_help = pipeInfoHelp;
        i.m_suite = "snowboard";
        i.m_check = checkHalfpipe;
        i.m_tutorial = halfpipeTutorial;
        i.m_placeLight = pipeInfoLight;
        return i;
    }();
    return info;
}

}   // namespace coldgold
