/**
 * @file Training.cpp
 * @brief The training drills' series and their panels.
 * @author Rene Weller
 */
#include "Training.h"

#include "Lang.h"
#include "MathUtil.h"
#include "ResultBoard.h"

#include <algorithm>

namespace coldgold
{

namespace
{

const Color Ink = { 250, 250, 252, 255 };     ///< text
const Color Dim = { 190, 200, 215, 255 };     ///< secondary text
const Color Accent = { 255, 196, 40, 255 };   ///< highlight
const Color Glass = { 10, 18, 34, 170 };      ///< panels

/**
 * @brief The tries, one line each, numbered; the ones still to come as a dash.
 * @param[in] ui      text
 * @param[in] x       left
 * @param[in] y       top of the first line
 * @param[in] width   the lines' width
 * @param[in] row     a line's height
 * @param[in] series  the tries
 */
void drawRows( const Ui &ui, float x, float y, float width, float row, const DrillSeries &series )
{
    const float s = Ui::scale();
    const float size = 18 * s, room = width - 62 * s;
    for ( int i = 0; i < DrillTries; ++i )
    {
        const float ry = y + row * static_cast<float>( i );
        ui.text( std::to_string( i + 1 ) + ".", x + 38 * s, ry, size, Dim, AlignE::RIGHT );
        if ( i >= series.count() )
        {
            ui.text( "\xE2\x80\x93", x + 46 * s, ry, size, Dim );
            continue;
        }
        // A long verdict a little smaller, so it stays inside the panel.
        const DrillTryS &t = series.tries()[i];
        const float      fit = std::min( size, size * room / std::max( ui.width( t.m_text, size ), 1.0f ) );
        ui.text( t.m_text, x + 46 * s, ry + ( size - fit ) * 0.5f, fit, drillColor( t ) );
    }
}

}   // namespace

namespace
{

DrillTallyS g_tally;   ///< the tries since the last reset

}   // namespace

const DrillTallyS &drillTally()
{
    return g_tally;
}

void drillTallyReset()
{
    g_tally = DrillTallyS();
}

void drillTallyAdd( const DrillTryS &t )
{
    ++g_tally.m_tries;
    g_tally.m_good += t.m_perfect || t.m_quality >= 0.7f ? 1 : 0;
    g_tally.m_perfect += t.m_perfect ? 1 : 0;
}

int DrillSeries::perfect() const
{
    return static_cast<int>( std::count_if( m_tries.begin(), m_tries.end(), []( const DrillTryS &t ) { return t.m_perfect; } ) );
}

float DrillSeries::mean() const
{
    if ( m_tries.empty() ) return 0.0f;
    float sum = 0.0f;
    for ( const DrillTryS &t : m_tries ) sum += t.m_value;
    return sum / static_cast<float>( m_tries.size() );
}

int DrillSeries::best( bool lowest ) const
{
    int at = -1;
    for ( int i = 0; i < count(); ++i )
    {
        const float v = m_tries[i].m_value;
        if ( at < 0 || ( lowest ? v < m_tries[at].m_value : v > m_tries[at].m_value ) ) at = i;
    }
    return at;
}

Color drillColor( const DrillTryS &t )
{
    return t.m_perfect ? goodColor() : t.m_quality > 0.4f ? warnColor() : badColor();
}

void drawDrillList( const Ui &ui, float x, float y, float width, const std::string &title, const DrillSeries &series,
                    bool judged )
{
    const float s = Ui::scale();
    const float row = 25 * s, top = 70 * s;
    ui.panel( { x, y, width, top + row * DrillTries + 10 * s }, Glass );
    ui.text( title, x + 16 * s, y + 10 * s, 24 * s, Accent );
    const int now = std::clamp( series.count() + ( judged ? 0 : 1 ), 1, DrillTries );
    ui.text( std::string( L( "Versuch ", "Try " ) ) + std::to_string( now ) + L( " von ", " of " ) + std::to_string( DrillTries ),
             x + 16 * s, y + 40 * s, 18 * s, Dim );
    drawRows( ui, x, y + top, width, row, series );
}

void drawDrillSummary( const Ui &ui, const std::string &title, const DrillSeries &series, const std::string &best,
                       const std::string &mean, const std::string &perfect, const std::string &keys )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float pw = 640 * s, row = 25 * s, top = 64 * s;
    const float ph = top + row * DrillTries + 16 * s + 3 * 32 * s + 56 * s;
    const float px = w * 0.5f - pw * 0.5f, py = h * 0.5f - ph * 0.5f;
    ui.panel( { px, py, pw, ph }, { 10, 18, 34, 225 } );
    ui.text( title, w * 0.5f, py + 14 * s, 32 * s, Accent, AlignE::CENTER );
    drawRows( ui, px + 110 * s, py + top, pw - 220 * s, row, series );
    float ly = py + top + row * DrillTries + 16 * s;
    ui.text( best, w * 0.5f, ly, 24 * s, Ink, AlignE::CENTER );
    ly += 32 * s;
    ui.text( mean, w * 0.5f, ly, 24 * s, Ink, AlignE::CENTER );
    ly += 32 * s;
    ui.text( perfect, w * 0.5f, ly, 24 * s, series.perfect() > 0 ? goodColor() : Dim, AlignE::CENTER );
    drawBoardFoot( ui, keys, w * 0.5f, py + ph - 40 * s, 20 * s );
}

void drawDrillHud( const Ui &ui, const DrillBookS &book, const std::string &title, const std::string &listName, bool lowest,
                   const std::string &mean, const std::string &perfect, const std::string &keys, float top )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const DrillSeries &d = book.m_series;
    if ( book.m_summary && d.count() > 0 )
    {
        const DrillTryS &best = d.tries()[d.best( lowest )];
        drawDrillSummary( ui, title, d, std::string( L( "Bester Versuch: ", "Best try: " ) ) + best.m_text, mean,
                          perfect + ": " + std::to_string( d.perfect() ) + L( " von ", " of " ) + std::to_string( DrillTries ), keys );
        return;
    }
    drawDrillList( ui, 24 * s, top, 400 * s, listName, d, book.looking() );
    if ( book.looking() && d.count() > 0 )
    {
        // The verdict over the picture, fading in.
        const DrillTryS &t = d.tries().back();
        const float      a = clampf( book.m_look / 0.2f, 0.0f, 1.0f );
        ui.text( t.m_text, w * 0.5f, h * 0.22f, 40 * s, { drillColor( t ).r, drillColor( t ).g, drillColor( t ).b,
                 static_cast<unsigned char>( 255.0f * a ) }, AlignE::CENTER );
    }
}

}   // namespace coldgold
