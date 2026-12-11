/**
 * @file Broadcast.cpp
 * @brief The television's graphics: lower thirds, the bug, the bands of the cuts and the stinger, the tables.
 * @author Rene Weller
 */
#include "Broadcast.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Renderer.h"

#include <rlgl.h>

#include <unordered_map>

namespace coldgold
{

namespace
{

// The package's colours: the HUD's night-blue glass, its gold, its white and grey ink.
constexpr Color Navy = { 10, 18, 34, 210 };     ///< the panels
constexpr Color Deep = { 6, 12, 26, 240 };      ///< the bands
constexpr Color Gold = { 255, 196, 40, 255 };   ///< the accent
constexpr Color Ink = { 250, 250, 252, 255 };   ///< the big lines
constexpr Color Dim = { 190, 200, 215, 255 };   ///< the small lines
constexpr Color Live = { 230, 40, 40, 255 };    ///< the red of "live"

constexpr float ThirdIn = 0.45f;    ///< seconds a lower third takes to come in
constexpr float ThirdOut = 0.30f;   ///< ... to go

/** @brief What a lower third says. */
struct ThirdS
{
    std::string m_title;    ///< the big line
    std::string m_detail;   ///< the small line
    std::string m_tag;      ///< the gold box ("" none)

    /**
     * @param[in] o  another
     * @return it is the same lower third (its small line may change while it stands: a place, a gap)
     */
    bool same( const ThirdS &o ) const { return m_title == o.m_title && m_tag == o.m_tag; }
};

/** @brief A table building up (TvReveal). */
struct TableS
{
    unsigned long m_frame = 0;   ///< the frame it was drawn last
    float         m_age = 0.0f;  ///< seconds since it came up
};

/** @brief The broadcast's state. */
struct TvS
{
    unsigned long m_frame = 1;      ///< tvFrame()'s count
    float         m_dt = 0.0f;      ///< this frame's seconds
    ThirdS        m_asked;          ///< tvLowerThird()'s this frame
    unsigned long m_askedFrame = 0; ///< ... the frame it was asked in
    ThirdS        m_insert;         ///< tvInsert()'s
    float         m_insertLeft = 0.0f;   ///< ... seconds it still stands
    ThirdS        m_shown;          ///< the lower third on the screen (or going)
    float         m_in = 0.0f;      ///< ... how far in (0 gone .. 1 standing)
    bool          m_any = false;    ///< ... there is one
    float         m_bug = 0.0f;     ///< the bug's fade (0 .. 1)
    ThirdS        m_slate;          ///< the slate going (its title and detail)
    float         m_slateAge = -1.0f;   ///< ... seconds since the discipline loaded (below 0: none)
    std::unordered_map<const void *, TableS> m_tables;   ///< the tables by their owner
};

TvS g_tv;   ///< the broadcast

/**
 * @param[in] c  a colour
 * @param[in] a  a factor for its alpha
 * @return the colour, fainter
 */
Color fade( Color c, float a )
{
    c.a = static_cast<unsigned char>( static_cast<float>( c.a ) * clampf( a, 0.0f, 1.0f ) );
    return c;
}

/**
 * @brief A band slanted like the wipe's seam, over the screen's whole height.
 * @param[in] seamTop     where the seam meets the top edge (pixels)
 * @param[in] seamBottom  ... the bottom edge
 * @param[in] from        the band's left side, from the seam (pixels; negative left)
 * @param[in] to          its right side
 * @param[in] color       its colour
 */
void slab( float seamTop, float seamBottom, float from, float to, Color color )
{
    const float   h = static_cast<float>( GetScreenHeight() );
    const Vector2 tl = { seamTop + from, 0.0f }, tr = { seamTop + to, 0.0f };
    const Vector2 bl = { seamBottom + from, h }, br = { seamBottom + to, h };
    DrawTriangle( tl, bl, br, color );
    DrawTriangle( tl, br, tr, color );
}

/**
 * @brief The broadcaster's mark: a gold disc with "CG" in it.
 * @param[in] ui      text
 * @param[in] centre  its middle
 * @param[in] radius  its size
 * @param[in] a       its alpha
 */
void mark( const Ui &ui, Vector2 centre, float radius, float a )
{
    DrawCircleV( centre, radius, fade( Gold, a ) );
    DrawRing( centre, radius * 0.80f, radius * 0.88f, 0.0f, 360.0f, 36, fade( { 16, 22, 34, 255 }, a * 0.6f ) );
    const float size = radius * 1.05f;
    ui.text( "CG", centre.x, centre.y - size * 0.52f, size, fade( { 16, 22, 34, 255 }, a ), AlignE::CENTER, false );
}

/**
 * @brief The rewind sign of a replay: two triangles pointing back.
 * @param[in] at    its left edge, middle height
 * @param[in] size  its height
 * @param[in] c     its colour
 */
void rewind( Vector2 at, float size, Color c )
{
    for ( int k = 0; k < 2; ++k )
    {
        const float x = at.x + static_cast<float>( k ) * size * 0.55f;
        const float tip = x + size * 0.6f;
        DrawTriangle( { x, at.y }, { tip, at.y + size * 0.5f }, { tip, at.y - size * 0.5f }, c );
    }
}

/**
 * @brief The bug in the corner: the mark and "LIVE" with its red light, or in a replay "WIEDERHOLUNG".
 * @param[in] ui       text
 * @param[in] a        its fade
 * @param[in] replay   a replay is shown
 * @param[in] counter  the frame counter is under it
 */
void drawBug( const Ui &ui, float a, bool replay, bool counter )
{
    if ( a <= 0.01f ) return;
    const float       s = Ui::scale();
    const float       w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const std::string word = replay ? L( "WIEDERHOLUNG", "REPLAY" ) : "LIVE";
    const float       bh = 30 * s, size = 17 * s;
    const float       tw = ui.width( word, size ) + ( replay ? 44 : 30 ) * s;
    const float       x1 = w - 22 * s, y = h - ( counter ? 44 : 22 ) * s - bh;
    ui.panel( { x1 - tw, y, tw, bh }, fade( Navy, a * 0.85f ) );
    if ( replay )
        rewind( { x1 - tw + 10 * s, y + bh * 0.5f }, 11 * s, fade( Gold, a ) );
    else
    {
        const float blink = std::fmod( static_cast<float>( GetTime() ), 1.4f ) < 1.0f ? 1.0f : 0.35f;
        DrawCircleV( { x1 - tw + 14 * s, y + bh * 0.5f }, 5 * s, fade( Live, a * blink ) );
    }
    ui.text( word, x1 - 9 * s, y + ( bh - size ) * 0.5f - 1 * s, size, fade( Ink, a ), AlignE::RIGHT, false );
    mark( ui, { x1 - tw - 6 * s - bh * 0.5f, y + bh * 0.5f }, bh * 0.5f, a * 0.95f );
}

/**
 * @brief The band over a cut's seam: a thin dark one with a gold edge; for the replay a broad one with the mark and
 *        its word, in the package's stripes.
 * @param[in] ui    text
 * @param[in] wipe  the transition
 */
void drawWipe( const Ui &ui, const WipeS &wipe )
{
    if ( wipe.m_kind == WipeE::NONE ) return;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    // The seam where the composite has it: at the top the lean further right, at the bottom as far left.
    const float top = ( wipe.m_edge + wipe.m_slant ) * w, bottom = ( wipe.m_edge - wipe.m_slant ) * w;
    const float half = wipe.m_half * w;
    rlDrawRenderBatchActive();
    if ( wipe.m_kind == WipeE::CUT )
    {
        slab( top, bottom, -half, half, Deep );
        slab( top, bottom, half - 4 * s, half, Gold );
        slab( top, bottom, -half, -half + 1.5f * s, fade( Ink, 0.6f ) );
        return;
    }
    // The stinger: gold ahead, the deep blue body with a lighter stripe, white and gold lines trailing.
    slab( top, bottom, half - 26 * s, half, Gold );
    slab( top, bottom, -half + 18 * s, half - 26 * s, { Deep.r, Deep.g, Deep.b, 255 } );
    slab( top, bottom, half - 64 * s, half - 52 * s, { 40, 70, 130, 255 } );
    slab( top, bottom, -half + 8 * s, -half + 14 * s, fade( Ink, 0.85f ) );
    slab( top, bottom, -half, -half + 4 * s, Gold );
    // The mark and the word where the seam crosses the middle, upright.
    const float       cx = ( top + bottom ) * 0.5f - 10 * s, cy = h * 0.5f;
    const std::string word = wipe.m_kind == WipeE::REPLAY_IN ? L( "WIEDERHOLUNG", "REPLAY" ) : "LIVE";
    const float       size = 40 * s, tw = ui.width( word, size );
    mark( ui, { cx - tw * 0.5f - 12 * s, cy }, 30 * s, 1.0f );
    ui.text( word, cx - tw * 0.5f + 30 * s, cy - size * 0.55f, size, Ink, AlignE::LEFT, false );
    ui.text( "COLD GOLD", cx - tw * 0.5f + 32 * s, cy + size * 0.48f, 15 * s, Gold, AlignE::LEFT, false );
}

}   // namespace

void tvFrame( float dt )
{
    ++g_tv.m_frame;
    g_tv.m_dt = dt;
    g_tv.m_insertLeft -= dt;
    if ( g_tv.m_slateAge >= 0.0f ) g_tv.m_slateAge += dt;
}

void drawSlate( const Ui &ui, const std::string &title, const std::string &detail )
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    // The night-blue card with the package's stripes slanting through its left side, the mark, the title in white,
    // the weather and the event under it, the red light of "gleich live" below.
    DrawRectangleGradientV( 0, 0, static_cast<int>( w ) + 1, static_cast<int>( h ) + 1, { 14, 26, 50, 255 },
                            { 4, 8, 18, 255 } );
    const float top = w * 0.20f, bottom = w * 0.11f;
    slab( top, bottom, 0.0f, 26 * s, Gold );
    slab( top, bottom, 40 * s, 52 * s, { 40, 70, 130, 255 } );
    slab( top, bottom, -22 * s, -16 * s, fade( Ink, 0.85f ) );
    const float x = w * 0.30f, y = h * 0.42f;
    mark( ui, { x - 70 * s, y + 28 * s }, 46 * s, 1.0f );
    ui.text( "COLD GOLD", x, y - 34 * s, 20 * s, Gold, AlignE::LEFT, false );
    ui.text( title, x, y - 8 * s, 54 * s, Ink, AlignE::LEFT, false );
    ui.text( detail, x, y + 54 * s, 24 * s, Dim, AlignE::LEFT, false );
    DrawCircleV( { x + 7 * s, y + 116 * s }, 6 * s, Live );
    ui.text( L( "GLEICH LIVE", "LIVE IN A MOMENT" ), x + 22 * s, y + 105 * s, 20 * s, Ink, AlignE::LEFT, false );
}

void tvSlate( const std::string &title, const std::string &detail )
{
    g_tv.m_slate = { title, detail, "" };
    g_tv.m_slateAge = 0.0f;
}

void tvReset()
{
    g_tv.m_slateAge = -1.0f;
    g_tv.m_insertLeft = 0.0f;
    g_tv.m_askedFrame = 0;
    g_tv.m_any = false;
    g_tv.m_in = 0.0f;
    g_tv.m_bug = 0.0f;
    g_tv.m_tables.clear();
}

void tvLowerThird( const std::string &title, const std::string &detail, const std::string &tag )
{
    g_tv.m_asked = { title, detail, tag };
    g_tv.m_askedFrame = g_tv.m_frame;
}

void tvInsert( const std::string &title, const std::string &detail, const std::string &tag, float seconds )
{
    g_tv.m_insert = { title, detail, tag };
    g_tv.m_insertLeft = seconds;
}

void drawLowerThird( const Ui &ui, float in, const std::string &title, const std::string &detail,
                     const std::string &tag )
{
    if ( in <= 0.0f ) return;
    const float s = Ui::scale();
    const float h = static_cast<float>( GetScreenHeight() );
    // The gold box (or bar) drops in first, the panel opens from it to the right, the text fades in last; going, the
    // same backwards. The whole slides a little from the left.
    const float box = smooth01( in / 0.4f ), open = smooth01( ( in - 0.2f ) / 0.6f );
    const float words = smooth01( ( in - 0.55f ) / 0.45f );
    const float tagW = tag.empty() ? 8 * s : 58 * s;
    const float lw = std::max( { ui.width( title, 28 * s ), ui.width( detail, 17 * s ), 220 * s } ) + 34 * s;
    const float lx = 24 * s - ( 1.0f - box ) * 30 * s, ly = h - 132 * s, lh = 66 * s;
    rlDrawRenderBatchActive();
    BeginScissorMode( static_cast<int>( lx ), static_cast<int>( ly - 4 * s ),
                      static_cast<int>( tagW + lw * open + 2 ), static_cast<int>( lh + 8 * s ) );
    ui.panel( { lx + tagW - 8 * s, ly, lw + 8 * s, lh }, fade( Navy, open ) );
    DrawRectangleRec( { lx + tagW, ly + lh - 3 * s, lw * 0.35f, 3 * s }, fade( Gold, open ) );
    ui.text( title, lx + tagW + 16 * s, ly + 6 * s, 28 * s, fade( Ink, words ) );
    ui.text( detail, lx + tagW + 16 * s, ly + 39 * s, 17 * s, fade( Dim, words ) );
    rlDrawRenderBatchActive();
    EndScissorMode();
    DrawRectangleRec( { lx, ly, tagW, lh }, fade( Gold, box ) );
    if ( !tag.empty() )
        ui.text( tag, lx + tagW * 0.5f, ly + 14 * s, 34 * s, fade( { 16, 22, 34, 255 }, box ), AlignE::CENTER, false );
}

void tvOverlay( const Ui &ui, const Renderer &r, bool bug, bool counter )
{
    TvS        &t = g_tv;
    const float dt = t.m_dt;
    // The lower third wanted now: one asked for this frame, else an insert still standing.
    const bool   asked = t.m_askedFrame == t.m_frame;
    const bool   want = asked || t.m_insertLeft > 0.0f;
    const ThirdS next = asked ? t.m_asked : t.m_insert;
    if ( t.m_any && ( !want || !next.same( t.m_shown ) ) )
    {
        // Another or none: the one shown goes first.
        t.m_in -= dt / ThirdOut;
        if ( t.m_in <= 0.0f )
        {
            t.m_in = 0.0f;
            t.m_any = false;
        }
    }
    else if ( want )
    {
        t.m_shown = next;
        t.m_any = true;
        t.m_in = std::min( 1.0f, t.m_in + dt / ThirdIn );
    }
    if ( t.m_any ) drawLowerThird( ui, t.m_in, t.m_shown.m_title, t.m_shown.m_detail, t.m_shown.m_tag );
    // The bug fades in with the broadcast and away where there is none.
    t.m_bug = approach( t.m_bug, bug ? 1.0f : 0.0f, 6.0f, dt );
    drawBug( ui, t.m_bug, r.replay(), counter );
    drawWipe( ui, r.wipe() );
    if ( t.m_slateAge >= 0.0f )
    {
        // The slate after the load: it stands a moment, then the stinger wipes it off to the right ("LIVE"). Its
        // right part is cut at the seam's middle; the broad band hides the cut, as it leans less than it is wide.
        const float p = ( t.m_slateAge - 0.25f ) / 0.8f;
        if ( p >= 1.0f )
        {
            t.m_slateAge = -1.0f;
            return;
        }
        WipeS wipe;
        wipe.m_kind = WipeE::REPLAY_OUT;
        wipe.m_slant = 0.09f;
        wipe.m_half = 0.19f;
        const float u = 2.0f * clampf( p, 0.0f, 1.0f ) - 1.0f, reach = wipe.m_slant + wipe.m_half + 0.02f;
        wipe.m_edge = p <= 0.0f ? -reach : lerpf( -reach, 1.0f + reach, 0.5f + 0.5f * u * ( 0.3f + 0.7f * u * u ) );
        const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
        const int   cut = std::max( 0, static_cast<int>( wipe.m_edge * w ) );
        if ( cut < static_cast<int>( w ) )
        {
            rlDrawRenderBatchActive();
            BeginScissorMode( cut, 0, static_cast<int>( w ) - cut, static_cast<int>( h ) + 1 );
            drawSlate( ui, t.m_slate.m_title, t.m_slate.m_detail );
            rlDrawRenderBatchActive();
            EndScissorMode();
        }
        if ( p > 0.0f ) drawWipe( ui, wipe );
    }
}

TvReveal::TvReveal( const void *id, Rectangle area ) : m_area( area )
{
    TableS &t = g_tv.m_tables[id];
    if ( t.m_frame + 1 < g_tv.m_frame )
        t.m_age = 0.0f;   // not drawn in the last frame: it comes up anew
    else if ( t.m_frame != g_tv.m_frame )
        t.m_age += g_tv.m_dt;
    t.m_frame = g_tv.m_frame;
    const float p = t.m_age / 0.65f;
    if ( p >= 1.0f ) return;
    // Built up from the top down behind a gold line, slid in a little from the left.
    const float s = Ui::scale();
    m_front = smooth01( p );
    m_active = true;
    const float slide = ( 1.0f - m_front ) * 36 * s;
    rlDrawRenderBatchActive();
    BeginScissorMode( static_cast<int>( area.x - slide - 8 * s ), static_cast<int>( area.y - 8 * s ),
                      static_cast<int>( area.width + 16 * s ), static_cast<int>( ( area.height + 16 * s ) * m_front ) );
    rlPushMatrix();
    rlTranslatef( -slide, 0.0f, 0.0f );
}

TvReveal::~TvReveal()
{
    if ( !m_active ) return;
    rlDrawRenderBatchActive();
    rlPopMatrix();
    EndScissorMode();
    const float s = Ui::scale();
    const float slide = ( 1.0f - m_front ) * 36 * s;
    const float y = m_area.y - 8 * s + ( m_area.height + 16 * s ) * m_front;
    DrawRectangleRec( { m_area.x - slide, y - 1.5f * s, m_area.width, 3 * s }, fade( Gold, 1.0f - m_front * m_front ) );
}

}   // namespace coldgold
