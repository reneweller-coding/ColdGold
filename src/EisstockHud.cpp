/**
 * @file EisstockHud.cpp
 * @brief Eisstockschießen's display: where the game is, the score and who lies best, the field from above, the
 *        swing's thin gauge, what to do now, the Kehren's board and the Zielschießen's standings.
 * @author Rene Weller
 */
#include "Eisstock.h"

#include "Broadcast.h"
#include "EisstockLook.h"
#include "Lang.h"
#include "Physics.h"

#include <algorithm>
#include <cstdio>

namespace coldgold
{

using namespace eisstock;

namespace
{

const Color Glass = { 10, 18, 34, 170 };      ///< the panels
const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< second text
const Color Accent = { 255, 196, 40, 255 };   ///< what matters now

/** @return a distance in centimetres for the screen ("12 cm") */
std::string centimetres( float metres )
{
    return std::to_string( static_cast<int>( std::lround( std::max( metres, 0.0f ) * 100.0f ) ) ) + " cm";
}

/** @return the Durchgang's name */
const char *roundName( int round )
{
    switch ( round )
    {
    case 0: return L( "Massen", "Placing" );
    case 1:
        return L( "Schie\xC3\x9F"
                  "en",
                  "Shooting" );
    case 2: return L( "Massen hinten", "Placing at the back" );
    default: return L( "Kombinieren", "Combination" );
    }
}

/**
 * @param[in] p  a backswing
 * @return the gauge's angle for it (degrees, as raylib's rings count them: from the screen's x towards its y)
 */
float gaugeAngle( float p )
{
    // The arm hangs down the screen (90 degrees) and swings back to the left and up (the thrower faces right).
    const float arm = -( 0.35f + 1.55f * clampf( p, 0.0f, 1.0f ) );
    const float deg = std::atan2( std::cos( arm ), std::sin( arm ) ) * RadToDeg;
    return deg < 0.0f ? deg + 360.0f : deg;
}

/** @return the backswing that slides a stock this far from the Abspielstelle */
float swingFor( float slide )
{
    return swingForSpeed( std::sqrt( 2.0f * StockMu * Gravity * std::max( slide - ReleaseAhead, 0.1f ) ) );
}

}   // namespace

std::string Eisstock::taskText() const
{
    const std::string mark = m_task.m_mark == ' ' ? std::string() : std::string( 1, m_task.m_mark );
    const bool        left = m_task.m_rings.y < 0.0f;
    switch ( m_task.m_kind )
    {
    case ZielE::RINGS:
        if ( m_task.m_rear )
            return left ? L( "In die hinteren Ringe links \xE2\x80\x93 so nah wie m\xC3\xB6glich an die Mitte",
                             "Into the rear rings on the left \xE2\x80\x93 as near the middle as you can" )
                        : L( "In die hinteren Ringe rechts \xE2\x80\x93 so nah wie m\xC3\xB6glich an die Mitte",
                             "Into the rear rings on the right \xE2\x80\x93 as near the middle as you can" );
        return L( "In die Ringe \xE2\x80\x93 so nah wie m\xC3\xB6glich an die Daube",
                  "Into the rings \xE2\x80\x93 as near the Daube as you can" );
    case ZielE::KNOCK:
        return std::string( L( "Zielstock ", "Zielstock " ) ) + mark +
               L( " aus dem Feld schie\xC3\x9F"
                  "en, der eigene bleibt drin: 10",
                  " out of the field, your own staying in: 10" );
    case ZielE::DEFLECT:
        return std::string( L( "Zielstock ", "Zielstock " ) ) + mark +
               L( " treffen, der eigene Stock in die Ringe", " hit, your own stock into the rings" );
    case ZielE::BRING:
        return std::string( L( "Zielstock ", "Zielstock " ) ) + mark +
               L( " in die Mitte bringen", " knocked into the middle" );
    case ZielE::CARRY:
        return std::string( L( "Zielstock ", "Zielstock " ) ) + mark +
               ( left ? L( " in die hinteren Ringe links bringen", " knocked into the rear rings on the left" )
                      : L( " in die hinteren Ringe rechts bringen", " knocked into the rear rings on the right" ) );
    }
    return "";
}

void Eisstock::drawGauge( float x, float y, float r ) const
{
    // A thin arc behind the pivot like the arm's way back; faint bands for short, the field and the Schuss (the hard
    // level only shows where the Daube is), the needle where the stock is now.
    const float front = swingFor( fieldFor( 1 ).m_x0 ), daube = swingFor( m_drill ? m_drillAt : Reach ), back = 0.75f;
    auto        arc = [&]( float p0, float p1, float w, Color col )
    {
        float s = gaugeAngle( p0 ), e = gaugeAngle( p1 );
        if ( e < s ) std::swap( s, e );
        DrawRing( { x, y }, r - w * 0.5f, r + w * 0.5f, s, e, 24, col );
    };
    arc( 0.0f, 1.0f, 3.0f * Ui::scale(), { 255, 255, 255, 60 } );
    if ( m_difficulty < 2 && !m_drill )
    {
        arc( front, back, 5.0f * Ui::scale(), { 70, 200, 120, 150 } );
        arc( back, 1.0f, 5.0f * Ui::scale(), { 230, 80, 60, 140 } );
    }
    auto tick = [&]( float p, float len, Color col )
    {
        const float   a = gaugeAngle( p ) * DegToRad;
        const Vector2 d = { std::cos( a ), std::sin( a ) };
        DrawLineEx( { x + d.x * ( r - len ), y + d.y * ( r - len ) }, { x + d.x * ( r + len ), y + d.y * ( r + len ) },
                    2.0f * Ui::scale(), col );
    };
    tick( daube, 9.0f * Ui::scale(), { 255, 220, 60, 230 } );
    // The weight of the throw chosen: the arm is to be let go as the swing reaches it.
    if ( !m_options.empty() && !computerThrows() )
    {
        tick( optionSwing(), 13.0f * Ui::scale(), { 255, 255, 255, 255 } );
        const float   ta = gaugeAngle( optionSwing() ) * DegToRad;
        const Vector2 d = { std::cos( ta ), std::sin( ta ) };
        DrawCircleV( { x + d.x * ( r + 16.0f * Ui::scale() ), y + d.y * ( r + 16.0f * Ui::scale() ) }, 4.0f * Ui::scale(), Accent );
    }
    if ( m_difficulty < 2 && !m_drill )
    {
        tick( front, 6.0f * Ui::scale(), { 200, 230, 210, 170 } );
        tick( back, 6.0f * Ui::scale(), { 200, 230, 210, 170 } );
    }
    const float   a = gaugeAngle( m_swingP ) * DegToRad;
    const Vector2 tip = { x + std::cos( a ) * ( r + 4.0f * Ui::scale() ),
                          y + std::sin( a ) * ( r + 4.0f * Ui::scale() ) };
    DrawLineEx( { x, y }, tip, 2.0f * Ui::scale(), { 255, 255, 255, 220 } );
    DrawCircleV( { x, y }, 3.5f * Ui::scale(), { 255, 255, 255, 220 } );
    DrawCircleV( tip, 5.0f * Ui::scale(), Accent );
}

void Eisstock::drawFieldMap( SportContextS &c, Rectangle rect ) const
{
    (void)c;
    // The field seen from above, the throw going up the screen (in both directions of play).
    const FieldS  f = field();
    const Vector2 cross = f.cross();
    const float   d = static_cast<float>( m_dir );
    const float   scale = rect.height / ( FieldLength + 1.2f );
    auto          map = [&]( Vector2 p )
    {
        const float along = ( p.x - cross.x ) * d, across = p.y * d;
        return Vector2{ rect.x + rect.width * 0.5f + across * scale, rect.y + rect.height * 0.5f - along * scale };
    };
    DrawRectangleRec( rect, { 214, 226, 238, 235 } );
    const Color     line = { 26, 44, 120, 255 };
    const Vector2   a = map( { f.m_x0, -FieldHalf } ), b = map( { f.m_x1, FieldHalf } );
    const Rectangle field = { std::min( a.x, b.x ), std::min( a.y, b.y ), std::fabs( b.x - a.x ),
                              std::fabs( b.y - a.y ) };
    DrawRectangleRec( field, { 236, 242, 250, 255 } );
    if ( m_target )
    {
        const float   radii[5] = { 1.3f, 1.0f, 0.7f, 0.4f, 0.1f };
        const Vector2 centres[3] = { cross,
                                     { f.m_x1 - 0.6f, -FieldHalf + 0.15f },
                                     { f.m_x1 - 0.6f, FieldHalf - 0.15f } };
        BeginScissorMode( static_cast<int>( field.x ), static_cast<int>( field.y ), static_cast<int>( field.width ) + 1,
                          static_cast<int>( field.height ) + 1 );
        for ( const Vector2 &cc : centres )
            for ( int k = 0; k < 5; ++k )
            {
                DrawCircleV( map( cc ), radii[k] * scale,
                             k % 2 ? Color{ 196, 212, 236, 255 } : Color{ 236, 242, 250, 255 } );
                DrawCircleLinesV( map( cc ), radii[k] * scale, line );
            }
        DrawCircleV( map( cross ), 0.1f * scale, { 226, 70, 60, 255 } );
        EndScissorMode();
        if ( m_task.m_stock ) DrawCircleLinesV( map( m_task.m_stockAt ), 0.15f * scale, { 170, 30, 36, 255 } );
    }
    DrawRectangleLinesEx( field, 1.5f, line );
    const Vector2 m = map( cross );
    DrawLineEx( { m.x - 0.175f * scale, m.y }, { m.x + 0.175f * scale, m.y }, 1.5f, { 22, 22, 28, 255 } );
    DrawLineEx( { m.x, m.y - 0.175f * scale }, { m.x, m.y + 0.175f * scale }, 1.5f, { 22, 22, 28, 255 } );
    BeginScissorMode( static_cast<int>( rect.x ), static_cast<int>( rect.y ), static_cast<int>( rect.width ),
                      static_cast<int>( rect.height ) );
    for ( size_t i = 0; i < m_path.size(); i += 2 ) DrawCircleV( map( m_path[i] ), 1.5f, { 30, 170, 90, 255 } );
    for ( const IceBodyS &s : m_bodies )
    {
        if ( s.m_dead ) continue;
        const Vector2 p = map( s.m_pos );
        if ( s.m_team < 0 )
        {
            DrawCircleV( p, DaubeR * scale + 1.0f, { 236, 192, 34, 255 } );
            DrawCircleV( p, DaubeR * scale * 0.5f, { 30, 30, 33, 255 } );
            continue;
        }
        const int t = std::clamp( s.m_team, 0, 2 );
        DrawCircleV( p, StockR * scale + 1.0f, { 70, 72, 80, 255 } );
        DrawCircleV( p, StockR * scale * 0.78f, CapColor[t] );
        DrawCircleV( p, StockR * scale * 0.22f, MarkColor[t] );
    }
    if ( m_phase == PhaseE::AIM || ( m_phase == PhaseE::SWING && m_swing == SwingE::BACK ) )
    {
        const Vector2 q = map( { cross.x, d * m_aim.m_aim } );
        DrawLineEx( { q.x - 6, q.y - 6 }, { q.x + 6, q.y + 6 }, 2.0f, { 20, 20, 24, 255 } );
        DrawLineEx( { q.x - 6, q.y + 6 }, { q.x + 6, q.y - 6 }, 2.0f, { 20, 20, 24, 255 } );
    }
    EndScissorMode();
    DrawRectangleLinesEx( rect, 1.0f, { 20, 26, 40, 255 } );
}

void Eisstock::drawBoard( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const bool        over = m_phase == PhaseE::OVER;
    const std::string next =
        over ? ( m_event ? act + L( ": weiter zur Wertung", ": on to the standings" )
                         : act + L( ": neues Spiel  \xC2\xB7  ", ": new game  \xC2\xB7  " ) +
                               backName( c.m_gamepad, c.m_settings ) + L( ": Men\xC3\xBC", ": menu" ) )
             : act + L( ": weiter", ": next" );
    if ( m_target )
    {
        // The standings: place, name, the four Durchgänge, the total.
        const std::vector<int> order = standings();
        const float            rowH = 34 * s, pw = 620 * s, ph = 120 * s + rowH * order.size() + 50 * s;
        const float            px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f + 30 * s;
        const TvReveal reveal( "eisstock:standings", { px, py, pw, ph } );
        ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
        const std::string title =
            over ? std::string( L( "Endstand Zielschie\xC3\x9F"
                                   "en",
                                   "Target shooting: final standings" ) )
                 : std::to_string( m_kehre + 1 ) + L( ". Durchgang: ", ". round: " ) + roundName( m_kehre );
        ui.text( title, w * 0.5f, py + 16 * s, 32 * s, Accent, AlignE::CENTER );
        const float colX = px + 330 * s;
        for ( int r = 0; r < 4; ++r )
            ui.text( std::to_string( r + 1 ), colX + r * 56 * s, py + 66 * s, 18 * s,
                     r == m_kehre && !over ? Accent : Dim, AlignE::CENTER );
        ui.text( L( "Ges.", "Total" ), colX + 4 * 56 * s + 20 * s, py + 66 * s, 18 * s, Dim, AlignE::CENTER );
        for ( size_t k = 0; k < order.size(); ++k )
        {
            const ShooterS &sh = m_field[order[k]];
            const float     y = py + 96 * s + k * rowH;
            const Color     col = sh.m_human >= 0 ? Accent : Ink;
            ui.text( std::to_string( k + 1 ) + ".", px + 24 * s, y, 22 * s, col );
            ui.text( sh.m_name + ( sh.m_nation.empty() ? "" : "  " + sh.m_nation ), px + 64 * s, y, 22 * s, col );
            for ( int r = 0; r <= std::min( m_kehre, 3 ); ++r )
                ui.text( std::to_string( sh.m_rounds[r] ), colX + r * 56 * s, y, 22 * s, sh.m_rounds[r] > 0 ? Ink : Dim,
                         AlignE::CENTER );
            ui.text( std::to_string( sh.m_total ), colX + 4 * 56 * s + 20 * s, y, 24 * s, Accent, AlignE::CENTER );
        }
        if ( over && m_record )
            ui.text( L( "Neuer Rekord!", "A new record!" ), w * 0.5f, py + ph - 70 * s, 22 * s, goodColor(),
                     AlignE::CENTER );
        ui.text( next, w * 0.5f, py + ph - 36 * s, 18 * s, Dim, AlignE::CENTER );
        return;
    }
    // The Kehren: who scored how much in each, the totals.
    const float pw = 200 * s + 6 * 50 * s + 90 * s, ph = 250 * s;
    const float px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f + 40 * s;
    const TvReveal reveal( "eisstock:kehren", { px, py, pw, ph } );
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
    std::string title;
    if ( over )
    {
        const PodiumS p = podium();
        if ( p.m_count == 0 )
            title = L( "Unentschieden", "A draw" );
        else if ( m_players > 1 )
            title = p.m_name[0] + L( " gewinnt!", " wins!" );
        else
            title = p.m_human[0] == 0 ? L( "Sieg!", "You win!" ) : L( "Niederlage", "Defeat" );
    }
    else if ( m_count.m_team < 0 )
        title = m_count.m_tie ? L( "Gleich weit \xE2\x80\x93 keine Punkte", "Equally near \xE2\x80\x93 no points" )
                              : L( "Keine Punkte", "No points" );
    else if ( m_players < 2 && m_count.m_team == 0 )
        title = L( "Du punktest ", "You score " ) + std::to_string( m_count.m_points );
    else
        title = teamName( m_count.m_team ) + L( " punktet ", " scores " ) + std::to_string( m_count.m_points );
    ui.text( title, w * 0.5f, py + 16 * s, 34 * s, over || m_count.m_team == 0 ? Accent : Ink, AlignE::CENTER );
    for ( int k = 0; k < 6; ++k )
        ui.text( std::to_string( k + 1 ), px + 200 * s + k * 50 * s + 25 * s, py + 72 * s, 18 * s,
                 k == m_kehre && !over ? Accent : Dim, AlignE::CENTER );
    ui.text( L( "Ges.", "Total" ), px + 200 * s + 6 * 50 * s + 45 * s, py + 72 * s, 18 * s, Dim, AlignE::CENTER );
    for ( int t = 0; t < 2; ++t )
    {
        const float y = py + 100 * s + t * 42 * s;
        DrawCircleV( { px + 26 * s, y + 13 * s }, 9 * s, CapColor[t] );
        DrawCircleV( { px + 26 * s, y + 13 * s }, 3 * s, MarkColor[t] );
        ui.text( teamName( t ), px + 44 * s, y, 24 * s, Ink );
        for ( int k = 0; k <= m_kehre; ++k )
            ui.text( std::to_string( m_kehrePoints[k][t] ), px + 200 * s + k * 50 * s + 25 * s, y, 24 * s,
                     m_kehrePoints[k][t] > 0 ? Ink : Dim, AlignE::CENTER );
        ui.text( std::to_string( m_score[t] ), px + 200 * s + 6 * 50 * s + 45 * s, y, 28 * s, Accent, AlignE::CENTER );
    }
    if ( !over && m_count.m_team >= 0 )
        ui.text( std::to_string( m_count.m_stocks ) +
                     ( m_scoring == EisScoringE::OFFICIAL
                           ? ( m_count.m_stocks == 1 ? L( " Stock z\xC3\xA4hlt: 1 Punkt", " stock counts: 1 point" )
                                                     : L( " St\xC3\xB6"
                                                          "cke z\xC3\xA4hlen: 1 Punkt je Stock",
                                                          " stocks count: 1 point each" ) )
                           : m_count.m_stocks == 1 ? L( " Stock z\xC3\xA4hlt: 3 Punkte", " stock counts: 3 points" )
                                                   : L( " St\xC3\xB6"
                                                        "cke z\xC3\xA4hlen: 3 + 2 je weiterer",
                                                        " stocks count: 3 + 2 for each further" ) ),
                 w * 0.5f, py + ph - 66 * s, 18 * s, Dim, AlignE::CENTER );
    if ( over && m_record )
        ui.text( L( "Neuer Rekord: ", "A new record: " ) + std::to_string( m_score[0] ) +
                     L( " Stockpunkte", " points" ),
                 w * 0.5f, py + ph - 66 * s, 20 * s, goodColor(), AlignE::CENTER );
    ui.text( next, w * 0.5f, py + ph - 36 * s, 18 * s, Dim, AlignE::CENTER );
}

void Eisstock::drillHud( SportContextS &c )
{
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string act = actionName( c.m_gamepad, c.m_settings ), back = backName( c.m_gamepad, c.m_settings );
    const std::string title = std::string( L( "Training: Gewicht ", "Training: weight " ) ) + "\xC3\x97" "10";
    ui.panel( { 24 * s, 24 * s, 340 * s, 84 * s }, Glass );
    ui.text( std::string( L( "Eisstock \xC2\xB7 ", "Ice stock \xC2\xB7 " ) ) + L( m_spec.m_name, m_spec.m_nameEn ), 40 * s, 32 * s, 26 * s, Ink );
    ui.text( title, 40 * s, 66 * s, 20 * s, Accent );
    if ( !m_book.m_summary )
    {
        // The target: how far, and what to do.
        ui.panel( { w * 0.5f - 250 * s, 24 * s, 500 * s, 60 * s }, Glass );
        ui.text( std::string( L( "Der Stock soll an der Daube liegen: ", "Stop the stock at the Daube: " ) ) + number( m_drillAt, 0 ) + " m", w * 0.5f, 40 * s, 24 * s, Ink,
                 AlignE::CENTER );
        const float by = h - 150 * s;
        if ( m_phase == PhaseE::AIM || m_phase == PhaseE::SWING )
        {
            ui.panel( { w * 0.5f - 340 * s, by + 30 * s, 680 * s, 80 * s }, Glass );
            ui.text( act + L( " halten: ausholen  \xC2\xB7  loslassen: werfen \xE2\x80\x93 die gelbe Marke am Bogen ist die Daube",
                              " held: swing back  \xC2\xB7  let go: throw \xE2\x80\x93 the yellow tick on the arc is the Daube" ),
                     w * 0.5f, by + 56 * s, 20 * s, Ink, AlignE::CENTER );
        }
        if ( m_phase == PhaseE::SWING )
        {
            const float gx = w * 0.5f + 230 * s, gy = by + 30 * s;
            ui.panel( { gx - 120 * s, gy - 90 * s, 170 * s, 150 * s }, { 10, 18, 34, 110 } );
            drawGauge( gx, gy, 62 * s );
        }
    }
    drawDrillHud( ui, m_book, title, L( "Abstand zur Daube", "Distance from the Daube" ), true,
                  std::string( L( "Im Schnitt: ", "Mean: " ) ) + number( m_book.m_series.mean(), 1 ) + " m",
                  L( "Zehnmal an der Daube", "At the Daube" ),
                  act + L( ": neue Serie    ", ": new series    " ) + back + L( ": Men\xC3\xBC", ": menu" ), 120 * s );
}

void Eisstock::drawHud( SportContextS &c )
{
    if ( m_drill )
    {
        drillHud( c );
        return;
    }
    Ui               &ui = c.m_ui;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string act = actionName( c.m_gamepad, c.m_settings );
    const bool        cpu = computerThrows();

    // Where and when.
    ui.panel( { 24 * s, 24 * s, 340 * s, 84 * s }, Glass );
    ui.text( std::string( L( "Eisstock \xC2\xB7 ", "Ice stock \xC2\xB7 " ) ) + L( m_spec.m_name, m_spec.m_nameEn ),
             40 * s, 32 * s, 26 * s, Ink );
    if ( m_target )
        ui.text( std::to_string( m_kehre + 1 ) + L( ". Durchgang \xC2\xB7 Versuch ", ". round \xC2\xB7 throw " ) +
                     std::to_string( std::min( m_attempt + 1, 6 ) ) + L( " von 6", " of 6" ),
                 40 * s, 66 * s, 20 * s, Accent );
    else
        ui.text(
            L( "Kehre ", "Kehre " ) + std::to_string( m_kehre + 1 ) +
                L( " von 6  \xC2\xB7  Stock ", " of 6  \xC2\xB7  stock " ) +
                std::to_string( std::min( m_thrown[0] + m_thrown[1] + ( m_phase == PhaseE::SETTLE ? 0 : 1 ), 8 ) ) +
                L( " von 8", " of 8" ),
            40 * s, 66 * s, 20 * s, Accent );

    // The score: both teams, their stocks left, the Daube beside the one lying best. The Zielschießen: the shooter.
    {
        const float pw = 380 * s, px = w * 0.5f - pw * 0.5f;
        ui.panel( { px, 24 * s, pw, 80 * s }, Glass );
        if ( m_target )
        {
            const ShooterS &sh = m_field[m_shooter];
            ui.text( sh.m_name, px + pw * 0.5f, 30 * s, 22 * s, Accent, AlignE::CENTER );
            ui.text( std::to_string( sh.m_total ) + L( " Punkte", " points" ) + "  \xC2\xB7  " + roundName( m_kehre ) +
                         " " + std::to_string( sh.m_rounds[m_kehre] ),
                     px + pw * 0.5f, 62 * s, 22 * s, Ink, AlignE::CENTER );
        }
        else
        {
            for ( int t = 0; t < 2; ++t )
            {
                const float cx = px + ( t == 0 ? 0.25f : 0.75f ) * pw;
                const bool  up = t == m_team && m_phase != PhaseE::COUNT && m_phase != PhaseE::OVER;
                ui.text( teamName( t ), cx, 28 * s, 19 * s, up ? Accent : Dim, AlignE::CENTER );
                ui.text( std::to_string( m_score[t] ), cx, 46 * s, 34 * s, Ink, AlignE::CENTER );
                for ( int k = m_thrown[t]; k < 4; ++k )
                    DrawCircleV( { cx - 27 * s + k * 18 * s, 94 * s }, 5 * s, CapColor[t] );
                if ( m_lie.m_team == t && m_phase != PhaseE::COUNT && m_phase != PhaseE::OVER )
                {
                    const Vector2 at = { cx + ( t == 0 ? -1.0f : 1.0f ) * 58 * s, 64 * s };
                    DrawCircleV( at, 8 * s, { 236, 192, 34, 255 } );
                    DrawCircleV( at, 4 * s, { 30, 30, 33, 255 } );
                }
            }
            ui.text( ":", px + pw * 0.5f, 46 * s, 34 * s, Dim, AlignE::CENTER );
        }
    }

    // The field from above.
    const float mapH = 300 * s, mapW = mapH * ( 2.0f * FieldHalf + 1.0f ) / ( FieldLength + 1.2f );
    drawFieldMap( c, { w - mapW - 24 * s, 24 * s, mapW, mapH } );

    // What to do now.
    const float by = h - 150 * s;
    switch ( m_phase )
    {
    case PhaseE::AIM:
    {
        ui.panel( { w * 0.5f - 340 * s, by, 680 * s, 112 * s }, Glass );
        if ( m_target ) ui.text( taskText(), w * 0.5f, by + 10 * s, 22 * s, Accent, AlignE::CENTER );
        if ( cpu )
        {
            ui.text( teamName( m_team ) + L( " w\xC3\xA4hlt die Linie \xE2\x80\xA6", " picks the line \xE2\x80\xA6" ),
                     w * 0.5f, by + 48 * s, 24 * s, Ink, AlignE::CENTER );
            break;
        }
        if ( m_options.empty() && !m_drill && !m_target )
        {
            ui.text( L( "Der Moar \xC3\xBC" "berlegt \xE2\x80\xA6", "The Moar thinks it over \xE2\x80\xA6" ), w * 0.5f, by + 48 * s, 24 * s, Ink, AlignE::CENTER );
            break;
        }
        if ( !m_target && m_options.size() > 1 )
        {
            // The Moar's suggestions as chips, the one chosen lit.
            ui.text( std::string( L( "Wurf w\xC3\xA4hlen: ", "Choose the throw: " ) ) + ( c.m_gamepad ? "Stick" : L( "Pfeile", "Arrows" ) ) + L( " links/rechts", " left/right" ),
                     w * 0.5f, by + 6 * s, 19 * s, Ink, AlignE::CENTER );
            const int   n = static_cast<int>( m_options.size() );
            const float cw = ( 680 * s - 40 * s ) / static_cast<float>( n );
            std::vector<std::string> names;
            for ( int i = 0; i < n; ++i )
            {
                // What the throw is, from where it lands against the Daube: a guard in front, a stock laid beside it, in
                // front of it, behind it; a Schuss at a stock; the Daube pushed on.
                const PlanS  &o = m_options[static_cast<size_t>( i )];
                const Vector2 rel = o.m_target - m_bodies[0].m_pos;
                const float   along = rel.x * static_cast<float>( m_dir ), lat = rel.y * static_cast<float>( m_dir ), aim = o.m_throw.m_aim;
                std::string   name;
                if ( o.m_kind == 2 )
                    name = L( "Daube schieben", "Push the Daube" );
                else if ( o.m_kind == 1 )
                    name = std::string( L( "Schuss ", "Shot " ) ) + ( aim > 0.18f ? L( "rechts", "right" ) : aim < -0.18f ? L( "links", "left" ) : L( "mitte", "centre" ) );
                else if ( along < -0.6f )
                    name = L( "Vorleger", "Guard" );
                else if ( std::fabs( lat ) > 0.15f )
                    name = lat > 0.0f ? L( "Legen rechts", "Place right" ) : L( "Legen links", "Place left" );
                else if ( along > 0.1f )
                    name = L( "Legen dahinter", "Place behind" );
                else
                    name = L( "An die Daube", "To the Daube" );
                names.push_back( name );
            }
            for ( int i = 1; i < n; ++i )
                for ( int j = 0; j < i; ++j )
                    if ( names[static_cast<size_t>( j )].compare( 0, names[static_cast<size_t>( i )].size(), names[static_cast<size_t>( i )] ) == 0 )
                    {
                        names[static_cast<size_t>( i )] += " 2";
                        break;
                    }
            for ( int i = 0; i < n; ++i )
            {
                const Rectangle box = { w * 0.5f - 340 * s + 20 * s + i * cw + 4 * s, by + 30 * s, cw - 8 * s, 34 * s };
                DrawRectangleRounded( box, 0.35f, 6, i == m_option ? Color{ 255, 196, 40, 235 } : Color{ 60, 72, 96, 200 } );
                ui.text( names[static_cast<size_t>( i )], box.x + box.width * 0.5f, box.y + 5 * s, 19 * s, i == m_option ? Color{ 20, 26, 40, 255 } : Ink, AlignE::CENTER, false );
            }
        }
        ui.text( act + L( " halten: ausholen  \xC2\xB7  loslassen, wenn sich der Ring schlie\xC3\x9Ft: werfen", " held: swing back  \xC2\xB7  let go as the ring closes: throw" ),
                 w * 0.5f, by + ( m_target || m_options.size() <= 1 ? 48 : 72 ) * s, 19 * s, Ink, AlignE::CENTER );
        if ( m_players > 1 )
            ui.text( ( m_target ? m_field[m_shooter].m_name : teamName( m_team ) ) + L( " ist dran", " to throw" ), w * 0.5f, by + 78 * s, 17 * s, Dim,
                     AlignE::CENTER );
        else if ( m_target || m_options.size() <= 1 )
            ui.text( L( "Je weiter der Stock zur\xC3\xBC" "ck schwingt, desto h\xC3\xA4rter \xE2\x80\x93 die wei\xC3\x9F" "e Marke am Bogen ist das Ziel",
                        "The further back the stock swings, the harder \xE2\x80\x93 the white tick on the arc is the aim" ),
                     w * 0.5f, by + 78 * s, 17 * s, Dim, AlignE::CENTER );
        if ( m_assisted )
            ui.text( L( "Hilfe: das Gewicht rastet auf der Marke ein", "Help: the weight snaps to the mark" ), w * 0.5f, by - 20 * s, 16 * s, Dim, AlignE::CENTER );
        break;
    }
    case PhaseE::SWING:
    {
        // The gauge beside the thrower, small and quiet.
        const float gx = w * 0.5f + 230 * s, gy = by + 30 * s;
        ui.panel( { gx - 120 * s, gy - 90 * s, 170 * s, 150 * s }, { 10, 18, 34, 110 } );
        drawGauge( gx, gy, 62 * s );
        ui.text( cpu ? teamName( m_team )
                     : ( m_swing == SwingE::BACK ? L( "loslassen!", "let go!" ) : L( "Wurf", "throw" ) ),
                 gx - 35 * s, gy + 32 * s, 18 * s, m_swing == SwingE::BACK && !cpu ? Accent : Dim, AlignE::CENTER );
        if ( !cpu && !m_options.empty() && m_swing == SwingE::BACK )
        {
            // The ring closes while the action is held: let go as it does (it comes to rest as the swing reaches the mark).
            const CueWindowS win = cueWindow( m_difficulty );
            CueS             cue;
            cue.m_centre = { w * 0.5f, by - 34 * s };
            cue.m_scale = s;
            cue.m_until = optionHold() - m_swingTime;
            cue.m_lead = std::max( optionHold(), 0.3f );
            cue.m_perfect = win.m_perfect;
            cue.m_late = win.m_good;
            drawCue( cue );
            drawCueGlyph( ui, cue.m_centre, s, act, true );
        }
        break;
    }
    case PhaseE::TRAVEL:
        ui.panel( { w * 0.5f - 260 * s, by + 40 * s, 520 * s, 60 * s }, Glass );
        ui.text( std::string( L( "Der Stock gleitet", "The stock slides" ) ) + "  \xC2\xB7  " + act +
                     L( " halten: schneller", " held: faster" ),
                 w * 0.5f, by + 56 * s, 22 * s, Ink, AlignE::CENTER );
        break;
    case PhaseE::SETTLE:
    {
        ui.panel( { w * 0.5f - 330 * s, by + 20 * s, 660 * s, 90 * s }, Glass );
        if ( m_target )
        {
            const int pts = std::max( m_lastPoints, 0 );
            ui.text( pts > 0 ? "+" + std::to_string( pts ) + L( " Punkte", " points" )
                             : std::string( L( "Keine Punkte", "No points" ) ),
                     w * 0.5f, by + 28 * s, 34 * s,
                     pts >= 8  ? goodColor()
                     : pts > 0 ? Accent
                               : Dim,
                     AlignE::CENTER );
            ui.text( taskText(), w * 0.5f, by + 74 * s, 18 * s, Dim, AlignE::CENTER );
            break;
        }
        std::string first;
        if ( m_lie.m_team >= 0 )
            first = std::string( L( "Bestlage: ", "Best: " ) ) + teamName( m_lie.m_team ) + "  \xC2\xB7  " +
                    centimetres( m_lie.m_best[m_lie.m_team] ) + L( " an der Daube", " from the Daube" );
        else
            first = m_lie.m_tie ? L( "Gleich weit an der Daube", "Equally near the Daube" )
                                : L( "Kein Stock im Feld", "No stock in the field" );
        ui.text( first, w * 0.5f, by + 28 * s, 26 * s, m_lie.m_team == 0 && m_players < 2 ? Accent : Ink,
                 AlignE::CENTER );
        std::string second;
        if ( m_deadNow > 0 )
            second = L( "Aus dem Feld \xE2\x80\x93 ung\xC3\xBCltig  ", "Out of the field \xE2\x80\x93 dead  " );
        if ( m_resetDaube )
            second += L( "Die Daube zur\xC3\xBC"
                         "ck aufs Mittelkreuz  ",
                         "The Daube back on the cross  " );
        const int nxt = nextTeam( m_bodies, field(), m_thrown, m_lastTeam, m_kehre % 2 );
        if ( nxt >= 0 ) second += "\xC2\xB7  " + teamName( nxt ) + L( " spielt", " to throw" );
        ui.text( second, w * 0.5f, by + 68 * s, 19 * s, Dim, AlignE::CENTER );
        break;
    }
    case PhaseE::COUNT:
    case PhaseE::OVER: drawBoard( c ); break;
    }
    // How the letting go met the mark.
    if ( !cpu && m_cueVerdict != CueVerdictE::NONE && !m_drill ) drawCueVerdict( ui, m_cueVerdict, m_cueAge, w * 0.5f, by - 100 * s, s );
}

}   // namespace coldgold
