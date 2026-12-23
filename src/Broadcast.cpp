/**
 * @file Broadcast.cpp
 * @brief The television's graphics: lower thirds, the bug, the bands of the cuts and the stinger, the tables.
 * @author Rene Weller
 */
#include "Broadcast.h"

#include "Lang.h"
#include "MathUtil.h"
#include "Nations.h"
#include "Race.h"
#include "Renderer.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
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
    Rectangle     m_area{};      ///< where its panel lay then (the athlete card keeps out of it)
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
    float         m_lift = 0.0f;    ///< ... how far it has gone up to cover no panel (pixels)
    float         m_bug = 0.0f;     ///< the bug's fade (0 .. 1)
    ThirdS        m_slate;          ///< the slate going (its title and detail)
    float         m_slateAge = -1.0f;   ///< ... seconds since the discipline loaded (below 0: none)
    std::unordered_map<const void *, TableS> m_tables;   ///< the tables by their owner
    AthleteCardS  m_card;           ///< the athlete card
    float         m_cardDelay = 0.0f;   ///< ... seconds until it comes in
    float         m_cardLeft = 0.0f;    ///< ... seconds it still stands (0 none)
    float         m_cardIn = 0.0f;      ///< ... how far in (0 gone .. 1 standing)
    std::string   m_splitLabel;     ///< the split banner's point
    std::string   m_splitWho;       ///< ... the leader's name
    float         m_splitTime = 0.0f;   ///< ... the player's time
    float         m_splitRef = 0.0f;    ///< ... the leader's (0 none)
    float         m_splitAge = -1.0f;   ///< ... seconds since it came up (below 0: none)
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
    const std::string word = replay ? L( "WIEDERHOLUNG", "REPLAY" ) : L( "LIVE", "LIVE" );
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
    const std::string word = wipe.m_kind == WipeE::REPLAY_IN ? L( "WIEDERHOLUNG", "REPLAY" ) : L( "LIVE", "LIVE" );
    const float       size = 40 * s, tw = ui.width( word, size );
    mark( ui, { cx - tw * 0.5f - 12 * s, cy }, 30 * s, 1.0f );
    ui.text( word, cx - tw * 0.5f + 30 * s, cy - size * 0.55f, size, Ink, AlignE::LEFT, false );
    ui.text( "COLD GOLD", cx - tw * 0.5f + 32 * s, cy + size * 0.48f, 15 * s, Gold, AlignE::LEFT, false );
}

}   // namespace

void tvFrame( float dt )
{
    Ui::takePanels();   // (the last frame's, the television's own among them)
    ++g_tv.m_frame;
    g_tv.m_dt = dt;
    g_tv.m_insertLeft -= dt;
    if ( g_tv.m_slateAge >= 0.0f ) g_tv.m_slateAge += dt;
    if ( g_tv.m_splitAge >= 0.0f ) g_tv.m_splitAge += dt;
    if ( g_tv.m_cardDelay > 0.0f )
        g_tv.m_cardDelay -= dt;
    else if ( g_tv.m_cardLeft > 0.0f )
        g_tv.m_cardLeft -= dt;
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
    g_tv.m_cardDelay = g_tv.m_cardLeft = g_tv.m_cardIn = 0.0f;
    g_tv.m_splitAge = -1.0f;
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

/**
 * @brief How far a lower third goes up so that it covers no panel of the sport (a hint at the start, the rhythm's bar).
 * @param[in] ui      text
 * @param[in] t       what it says
 * @param[in] panels  the panels on the screen
 * @return above its usual place (pixels; 0 where there is no room above them)
 */
static float thirdLift( const Ui &ui, const ThirdS &t, const std::vector<Rectangle> &panels )
{
    const float s = Ui::scale(), h = static_cast<float>( GetScreenHeight() ), usual = h - 132 * s;
    const float wide = ( t.m_tag.empty() ? 8 * s : 58 * s ) + std::max( { ui.width( t.m_title, 28 * s ), ui.width( t.m_detail, 17 * s ), 220 * s } ) + 34 * s;
    Rectangle   at = { 24 * s, usual, wide, 66 * s };
    for ( int pass = 0; pass < 6; ++pass )
    {
        bool moved = false;
        for ( const Rectangle &p : panels )
            if ( CheckCollisionRecs( at, p ) )
            {
                at.y = p.y - 10 * s - at.height;
                moved = true;
            }
        if ( at.y < 0.42f * h ) return 0.0f;
        if ( !moved ) break;
    }
    return usual - at.y;
}

void drawLowerThird( const Ui &ui, float in, const std::string &title, const std::string &detail,
                     const std::string &tag, float lift )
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
    const float lx = 24 * s - ( 1.0f - box ) * 30 * s, ly = h - 132 * s - lift, lh = 66 * s;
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

int athleteAge( const std::string &name )
{
    unsigned h = 2166136261u;
    for ( unsigned char c : name ) h = ( h ^ c ) * 16777619u;
    return 18 + static_cast<int>( ( h >> 8 ) % 20u );
}

void tvAthleteCard( const AthleteCardS &card, float seconds, float delay )
{
    g_tv.m_card = card;
    g_tv.m_cardDelay = std::max( 0.0f, delay );
    g_tv.m_cardLeft = seconds;
    g_tv.m_cardIn = 0.0f;
}

void tvSplit( const std::string &label, float time, float reference, const std::string &who )
{
    g_tv.m_splitLabel = label;
    g_tv.m_splitWho = who;
    g_tv.m_splitTime = time;
    g_tv.m_splitRef = reference;
    g_tv.m_splitAge = 0.0f;
}

namespace
{

/**
 * @brief The athlete card (see tvAthleteCard()).
 * @param[in] ui      text
 * @param[in] in      how far it has come in 0 .. 1
 * @param[in] bottom  where its lower edge lies (pixels)
 * @param[in] c       what it says
 */
void drawAthleteCard( const Ui &ui, float in, float bottom, const AthleteCardS &c )
{
    if ( in <= 0.0f ) return;
    const float s = Ui::scale();
    const float box = smooth01( in / 0.4f ), open = smooth01( ( in - 0.2f ) / 0.6f ), words = smooth01( ( in - 0.55f ) / 0.45f );
    std::string line2 = c.m_nation.empty() ? std::string() : nation( c.m_nation ).m_code;
    if ( c.m_age > 0 ) line2 += ( line2.empty() ? "" : "  \xC2\xB7  " ) + std::to_string( c.m_age ) + L( " Jahre", " years" );
    if ( c.m_number > 0 ) line2 += ( line2.empty() ? "" : "  \xC2\xB7  " ) + std::string( L( "Startnummer ", "Bib " ) ) + std::to_string( c.m_number );
    const std::string &l3 = c.m_best, &l4 = c.m_standing;
    const int          rows = ( l3.empty() ? 0 : 1 ) + ( l4.empty() ? 0 : 1 );
    const float        lh = ( 82 + 22 * rows ) * s, tagW = 84 * s;
    const float        lw = std::max( { ui.width( c.m_name, 30 * s ), ui.width( line2, 18 * s ), ui.width( l3, 17 * s ),
                                        ui.width( l4, 17 * s ), ui.width( c.m_event, 15 * s ), 260 * s } ) + 36 * s;
    // A table on the screen (a heat's gates, a start list) stays readable: the card stands above it.
    for ( int pass = 0; pass < 4; ++pass )
    {
        bool moved = false;
        for ( const auto &[id, t] : g_tv.m_tables )
        {
            if ( t.m_frame + 1 < g_tv.m_frame ) continue;
            const Rectangle a = t.m_area;
            const bool      across = 24 * s < a.x + a.width + 8 * s && a.x - 8 * s < 24 * s + tagW + lw;
            const bool      up = bottom - lh < a.y + a.height + 8 * s && a.y - 8 * s < bottom;
            const float lifted = std::max( a.y - 10 * s, lh + 100 * s );
            if ( across && up && lifted < bottom )
            {
                bottom = lifted;
                moved = true;
            }
        }
        if ( !moved ) break;
    }
    const float        lx = 24 * s - ( 1.0f - box ) * 30 * s, ly = bottom - lh;
    rlDrawRenderBatchActive();
    BeginScissorMode( static_cast<int>( lx ), static_cast<int>( ly - 4 * s ), static_cast<int>( tagW + lw * open + 2 ),
                      static_cast<int>( lh + 8 * s ) );
    ui.panel( { lx + tagW - 8 * s, ly, lw + 8 * s, lh }, fade( Navy, open ) );
    DrawRectangleRec( { lx + tagW, ly + lh - 3 * s, lw * 0.35f, 3 * s }, fade( Gold, open ) );
    float y = ly + 8 * s;
    ui.text( c.m_event, lx + tagW + 16 * s, y, 15 * s, fade( Gold, words ) );
    ui.text( c.m_name, lx + tagW + 16 * s, y + 17 * s, 30 * s, fade( Ink, words ) );
    ui.text( line2, lx + tagW + 16 * s, y + 52 * s, 18 * s, fade( Dim, words ) );
    y += 76 * s;
    if ( !l3.empty() )
    {
        ui.text( l3, lx + tagW + 16 * s, y, 17 * s, fade( Ink, words ) );
        y += 22 * s;
    }
    if ( !l4.empty() ) ui.text( l4, lx + tagW + 16 * s, y, 17 * s, fade( Gold, words ) );
    rlDrawRenderBatchActive();
    EndScissorMode();
    // The gold box with the flag in it.
    DrawRectangleRec( { lx, ly, tagW, lh }, fade( Gold, box ) );
    if ( !c.m_nation.empty() )
    {
        const Texture2D &flag = flagTexture( c.m_nation );
        const float      fw = 60 * s, fh = 40 * s, fx = lx + ( tagW - fw ) * 0.5f, fy = ly + ( lh - fh ) * 0.5f;
        DrawRectangleRec( { fx - 2 * s, fy - 2 * s, fw + 4 * s, fh + 4 * s }, fade( { 16, 22, 34, 255 }, box ) );
        DrawTexturePro( flag, { 0, 0, static_cast<float>( flag.width ), static_cast<float>( flag.height ) },
                        { fx, fy, fw, fh }, { 0, 0 }, 0.0f, fade( WHITE, box ) );
    }
}

/**
 * @brief The split banner (see tvSplit()).
 * @param[in] ui  text
 * @param[in] t   the broadcast's state
 */
void drawSplit( const Ui &ui, const TvS &t )
{
    constexpr float Stand = 4.0f, Slide = 0.3f;
    if ( t.m_splitAge < 0.0f || t.m_splitAge > Stand ) return;
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() );
    const float in = smooth01( t.m_splitAge / Slide ) * smooth01( ( Stand - t.m_splitAge ) / Slide );
    const bool  has = t.m_splitRef > 0.0f;
    const float diff = t.m_splitTime - t.m_splitRef;
    // Wide enough for a long point's name and the leader's (a range, a heat position), the difference's box at the right.
    const std::string who = t.m_splitWho.empty() ? std::string( L( "gegen die Bestzeit", "against the best" ) ) : t.m_splitWho;
    const float       text = ui.width( t.m_splitLabel, 15 * s ) + ( has ? ui.width( "\xC2\xB7  " + who, 15 * s ) + 12 * s : 0.0f ) + 48 * s;
    const float       bw = std::max( ( has ? 440 : 300 ) * s, text + ( has ? 170 * s : 0.0f ) ), bh = 58 * s;
    const float bx = ( w - bw ) * 0.5f, by = 14 * s - ( 1.0f - in ) * ( bh + 20 * s );
    ui.panel( { bx, by, bw, bh }, fade( Navy, 0.95f ) );
    DrawRectangleRec( { bx, by, 7 * s, bh }, Gold );
    ui.text( t.m_splitLabel, bx + 20 * s, by + 6 * s, 15 * s, Gold );
    if ( has )
    {
        // Against whom: the leader's name beside the point's, in the quiet ink.
        ui.text( "\xC2\xB7  " + who, bx + 28 * s + ui.width( t.m_splitLabel, 15 * s ), by + 6 * s, 15 * s, Dim );
    }
    ui.text( raceClock( t.m_splitTime ), bx + 20 * s, by + 22 * s, 32 * s, Ink );
    if ( !has ) return;
    // The difference: green when ahead of the leader's time, red when behind, with a triangle pointing the way.
    const Color col = diff <= 0.0f ? goodColor() : badColor();
    const float cw = 150 * s, ch = 40 * s, cx = bx + bw - cw - 10 * s, cy = by + ( bh - ch ) * 0.5f;
    DrawRectangleRounded( { cx, cy, cw, ch }, 0.3f, 6, fade( col, 0.9f ) );
    const float tx = cx + 18 * s, ty = cy + ch * 0.5f, k = 8 * s;
    if ( diff <= 0.0f )
        DrawTriangle( { tx - k, ty + k * 0.7f }, { tx + k, ty + k * 0.7f }, { tx, ty - k * 0.8f }, { 12, 18, 30, 255 } );
    else
        DrawTriangle( { tx - k, ty - k * 0.7f }, { tx, ty + k * 0.8f }, { tx + k, ty - k * 0.7f }, { 12, 18, 30, 255 } );
    ui.text( number( diff, 2, true ), cx + cw - 12 * s, cy + 4 * s, 30 * s, { 12, 18, 30, 255 }, AlignE::RIGHT, false );
}

}   // namespace

SplitBoard::SplitBoard( int points ) : m_points( std::clamp( points, 1, 8 ) )
{
    begin();
}

void SplitBoard::begin()
{
    m_next = 0;
    m_time.assign( static_cast<size_t>( m_points ), 0.0f );
    m_who.assign( static_cast<size_t>( m_points ), std::string() );
    m_shown.assign( static_cast<size_t>( m_points ), false );
}

void SplitBoard::setLabel( int k, const std::string &label )
{
    if ( k < 0 || k >= m_points ) return;
    m_label.resize( static_cast<size_t>( m_points ) );
    m_label[static_cast<size_t>( k )] = label;
}

bool SplitBoard::reach( int k, float time, const std::string &extra )
{
    if ( k < 0 || k >= m_points || m_shown[static_cast<size_t>( k )] ) return false;
    m_shown[static_cast<size_t>( k )] = true;
    std::string label = static_cast<size_t>( k ) < m_label.size() && !m_label[static_cast<size_t>( k )].empty()
                            ? m_label[static_cast<size_t>( k )]
                            : std::string( L( "Zwischenzeit ", "Split " ) ) + std::to_string( k + 1 );
    if ( !extra.empty() ) label += "  \xC2\xB7  " + extra;
    tvSplit( label, time, m_time[static_cast<size_t>( k )], m_who[static_cast<size_t>( k )] );
    if ( m_time[static_cast<size_t>( k )] <= 0.0f ) m_time[static_cast<size_t>( k )] = time;
    return true;
}

void SplitBoard::leader( int k, float time, const std::string &who )
{
    if ( k < 0 || k >= m_points || time <= 0.0f ) return;
    m_time[k] = time;
    m_who[k] = who;
}

void SplitBoard::note( float progress, float time, const std::string &who )
{
    for ( int k = 0; k < m_points; ++k )
        if ( m_time[k] <= 0.0f && progress >= static_cast<float>( k + 1 ) / static_cast<float>( m_points + 1 ) && time > 0.0f )
        {
            m_time[k] = time;
            m_who[k] = who;
        }
}

int SplitBoard::player( float progress, float time, const std::string &extra )
{
    int passed = -1;
    while ( m_next < m_points && progress >= static_cast<float>( m_next + 1 ) / static_cast<float>( m_points + 1 ) )
    {
        const int k = m_next++;
        std::string label = static_cast<size_t>( k ) < m_label.size() && !m_label[static_cast<size_t>( k )].empty()
                                ? m_label[static_cast<size_t>( k )]
                                : std::string( L( "Zwischenzeit ", "Split " ) ) + std::to_string( k + 1 );
        if ( !extra.empty() ) label += "  \xC2\xB7  " + extra;
        // Nobody before him: he leads there, and the time stands alone (the next one will have him as its reference).
        tvSplit( label, time, m_time[k], m_who[k] );
        if ( m_time[k] <= 0.0f ) m_time[k] = time;
        passed = k;
    }
    return passed;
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
    // It keeps clear of the sport's panels: at once as it comes in, gliding up when one appears; down only the next time.
    const std::vector<Rectangle> panels = Ui::takePanels();
    if ( t.m_any )
    {
        const float lift = thirdLift( ui, t.m_shown, panels );
        if ( t.m_in < 0.2f && want ) t.m_lift = lift;
        else if ( lift > t.m_lift ) t.m_lift = approach( t.m_lift, lift, 12.0f, dt );
        drawLowerThird( ui, t.m_in, t.m_shown.m_title, t.m_shown.m_detail, t.m_shown.m_tag, t.m_lift );
    }
    // The athlete card: in after its delay, out for its last moments; it stands over a lower third that is up.
    {
        const bool cardOn = t.m_cardDelay <= 0.0f && t.m_cardLeft > 0.0f;
        t.m_cardIn = cardOn ? std::min( 1.0f, t.m_cardIn + dt / ThirdIn ) : std::max( 0.0f, t.m_cardIn - dt / ThirdOut );
        if ( cardOn && t.m_cardLeft < 0.4f ) t.m_cardIn = std::min( t.m_cardIn, t.m_cardLeft / 0.4f );
        const float s = Ui::scale(), h = static_cast<float>( GetScreenHeight() );
        const float low = h - 66 * s, high = h - 132 * s - 8 * s - t.m_lift;
        drawAthleteCard( ui, t.m_cardIn, lerpf( low, high, t.m_any ? t.m_in : 0.0f ), t.m_card );
    }
    drawSplit( ui, t );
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
    t.m_area = area;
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
