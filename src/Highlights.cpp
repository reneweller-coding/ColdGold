/**
 * @file Highlights.cpp
 * @brief The highlight reel: the moments of a session and their montage.
 * @author Rene Weller
 */
#include "Highlights.h"

#include "Broadcast.h"
#include "Lang.h"
#include "MathUtil.h"

#include <rlgl.h>

#include <algorithm>
#include <chrono>

namespace coldgold
{

namespace
{

constexpr int   MaxKept = 12;        ///< moments kept
constexpr int   MaxShown = 8;        ///< moments in a reel
constexpr float IntroLen = 3.2f;     ///< the title card's seconds
constexpr float OutroLen = 5.0f;     ///< the closing card's seconds
constexpr float Cooldown = 5.0f;     ///< seconds before the same kind is kept again

const Color Gold = { 255, 196, 40, 255 };   ///< the broadcast's gold
const Color Ink = { 250, 250, 252, 255 };   ///< its white
const Color Dim = { 190, 200, 215, 255 };   ///< its grey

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

/** @return what a kind is called */
const char *kindName( HighlightE k )
{
    switch ( k )
    {
    case HighlightE::RECORD: return L( "Neuer Rekord", "New record" );
    case HighlightE::WIN: return L( "Sieg", "Victory" );
    case HighlightE::PHOTO: return L( "Fotofinish", "Photo finish" );
    case HighlightE::PERFECT: return L( "Perfekt!", "Perfect!" );
    case HighlightE::FAST: return L( "H\xC3\xB6" "chstes Tempo", "Top speed" );
    }
    return "";
}

/**
 * @brief The gold band of a cut sweeping over the picture, slanted like the broadcast's wipes.
 * @param[in] p  0 .. 1 how far across it has gone
 */
void cutBand( float p )
{
    if ( p <= 0.0f || p >= 1.0f ) return;
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const float edge = lerpf( -0.2f, 1.2f, smooth01( p ) ) * w, slant = 0.08f * w, half = 0.10f * w;
    auto        slab = [&]( float from, float to, Color c )
    {
        const Vector2 tl = { edge + slant + from, 0.0f }, tr = { edge + slant + to, 0.0f };
        const Vector2 bl = { edge - slant + from, h }, br = { edge - slant + to, h };
        DrawTriangle( tl, bl, br, c );
        DrawTriangle( tl, br, tr, c );
    };
    rlDrawRenderBatchActive();
    slab( -half, half, { 6, 12, 26, 245 } );
    slab( half - 18.0f, half, Gold );
    slab( -half, -half + 5.0f, fade( Ink, 0.8f ) );
}

}   // namespace

HighlightLog &highlights()
{
    static HighlightLog log;
    return log;
}

HighlightLog::~HighlightLog()
{
    clear();
}

void HighlightLog::clear()
{
    for ( HighlightS &h : m_items )
        if ( h.m_still.id > 0 ) UnloadTexture( h.m_still );
    m_items.clear();
    m_wanted = false;
    for ( float &t : m_last ) t = -99.0f;
}

void HighlightLog::note( HighlightE kind, const std::string &value )
{
    if ( !m_enabled || m_wanted ) return;
    const int k = static_cast<int>( kind );
    // (The steady clock, not raylib's: the checks without a window note moments too.)
    const float now = std::chrono::duration<float>( std::chrono::steady_clock::now().time_since_epoch() ).count();
    if ( now - m_last[k] < Cooldown ) return;
    m_last[k] = now;
    m_wanted = true;
    m_kind = kind;
    m_value = value;
}

void HighlightLog::grab( const std::string &title, float time )
{
    if ( !m_wanted ) return;
    m_wanted = false;
    m_clock = time;
    const int      w = GetRenderWidth(), h = GetRenderHeight();
    unsigned char *pixels = rlReadScreenPixels( w, h );
    if ( !pixels ) return;
    Image shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    ImageResize( &shot, 640, std::max( 1, 640 * h / std::max( 1, w ) ) );
    HighlightS item;
    item.m_kind = m_kind;
    item.m_title = title;
    item.m_value = m_value;
    item.m_at = time;
    item.m_still = LoadTextureFromImage( shot );
    SetTextureFilter( item.m_still, TEXTURE_FILTER_BILINEAR );
    UnloadImage( shot );
    m_items.push_back( item );
    // Too many: the least valuable (the last kind, the oldest) goes.
    while ( static_cast<int>( m_items.size() ) > MaxKept )
    {
        size_t worst = 0;
        for ( size_t i = 1; i < m_items.size(); ++i )
            if ( m_items[i].m_kind > m_items[worst].m_kind ||
                 ( m_items[i].m_kind == m_items[worst].m_kind && m_items[i].m_at < m_items[worst].m_at ) )
                worst = i;
        UnloadTexture( m_items[worst].m_still );
        m_items.erase( m_items.begin() + static_cast<long>( worst ) );
    }
}

void HighlightLog::sample( float time )
{
    clear();
    struct SampleS
    {
        HighlightE  m_kind;
        const char *m_title;
        const char *m_value;
        Color       m_a, m_b;
    };
    static const SampleS samples[] = {
        { HighlightE::PERFECT, "Skispringen \xC2\xB7 Silberkamm", "", { 70, 120, 190, 255 }, { 220, 232, 245, 255 } },
        { HighlightE::FAST, "Abfahrt \xC2\xB7 Teufelsgrat", "118 km/h", { 40, 70, 130, 255 }, { 200, 214, 232, 255 } },
        { HighlightE::PHOTO, "Skicross \xC2\xB7 Wolfsschlucht", "+0,02 s", { 120, 70, 90, 255 }, { 232, 214, 218, 255 } },
        { HighlightE::WIN, "Riesenslalom \xC2\xB7 L\xC3\xA4rchenhang", "1:52,31", { 30, 100, 90, 255 }, { 210, 236, 228, 255 } },
        { HighlightE::RECORD, "Skispringen \xC2\xB7 Bergsee", "138,5 m", { 90, 60, 150, 255 }, { 230, 220, 246, 255 } } };
    float t = time;
    for ( const SampleS &s : samples )
    {
        Image image = GenImageGradientLinear( 640, 400, 0, s.m_a, s.m_b );
        HighlightS item;
        item.m_kind = s.m_kind;
        item.m_title = s.m_title;
        item.m_value = s.m_value;
        item.m_at = t += 10.0f;
        item.m_still = LoadTextureFromImage( image );
        UnloadImage( image );
        m_items.push_back( item );
    }
}

HighlightReel::HighlightReel( const HighlightLog &log, const std::vector<std::string> &recap ) : m_recap( recap )
{
    // The best moments (kind first, then the later ones), in the order they happened, the very best last.
    std::vector<const HighlightS *> pick;
    for ( const HighlightS &h : log.items() ) pick.push_back( &h );
    std::stable_sort( pick.begin(), pick.end(), []( const HighlightS *a, const HighlightS *b )
                      { return a->m_kind != b->m_kind ? a->m_kind < b->m_kind : a->m_at > b->m_at; } );
    if ( static_cast<int>( pick.size() ) > MaxShown ) pick.resize( MaxShown );
    const HighlightS *best = pick.empty() ? nullptr : pick.front();
    std::stable_sort( pick.begin(), pick.end(), []( const HighlightS *a, const HighlightS *b ) { return a->m_at < b->m_at; } );
    if ( best )
    {
        pick.erase( std::find( pick.begin(), pick.end(), best ) );
        pick.push_back( best );
    }
    const float len = pick.empty() ? 0.0f : clampf( 40.0f / static_cast<float>( pick.size() ), 5.0f, 7.0f );
    float       at = 0.0f;
    m_cards.push_back( { nullptr, at, IntroLen, 0 } );
    at += IntroLen;
    int number = 0;
    for ( const HighlightS *h : pick )
    {
        m_cards.push_back( { h, at, len, ++number } );
        at += len;
    }
    m_cards.push_back( { nullptr, at, OutroLen, -1 } );
    at += OutroLen;
    m_length = at;
}

bool HighlightReel::update( const InputS &in, Audio &audio, float dt )
{
    m_time += dt;
    for ( size_t i = 0; i < m_cards.size(); ++i )
        if ( m_time >= m_cards[i].m_from && m_time < m_cards[i].m_from + m_cards[i].m_len && static_cast<int>( i ) != m_cut )
        {
            m_cut = static_cast<int>( i );
            // The cut: a whoosh; a record or a win gets its fanfare.
            audio.swish( 0.8f, 0.0f );
            if ( m_cards[i].m_h && m_cards[i].m_h->m_kind <= HighlightE::WIN ) audio.fanfare( m_cards[i].m_h->m_kind == HighlightE::WIN );
        }
    audio.setWind( 0.0f, 0.1f );
    audio.setSkis( 0.0f, 0.0f );
    audio.setCrowd( 0.1f, 0.4f );
    const bool skip = m_time > 1.0f && ( in.m_accept || in.m_back || in.m_pause || in.m_jump.m_action || in.m_camera );
    return !skip && m_time < m_length;
}

void HighlightReel::draw( const Ui &ui, const std::string &hint ) const
{
    const float s = Ui::scale();
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    ClearBackground( { 6, 12, 26, 255 } );
    const CardS *card = nullptr;
    for ( const CardS &c : m_cards )
        if ( m_time >= c.m_from && m_time < c.m_from + c.m_len ) card = &c;
    if ( !card ) return;
    const float u = m_time - card->m_from;
    if ( card->m_h )
    {
        const HighlightS &m = *card->m_h;
        // The still pushed slowly in (the slow motion's look), cropped to the screen's shape, with letterbox bars.
        const float      push = 1.0f + 0.12f * ( u / card->m_len );
        const float      aspect = w / h, sw = static_cast<float>( m.m_still.width ), sh = static_cast<float>( m.m_still.height );
        float            cw = sw, ch = sw / aspect;
        if ( ch > sh )
        {
            ch = sh;
            cw = sh * aspect;
        }
        cw /= push;
        ch /= push;
        const Rectangle src = { ( sw - cw ) * 0.5f, ( sh - ch ) * 0.5f, cw, ch };
        DrawTexturePro( m.m_still, src, { 0, 0, w, h }, { 0, 0 }, 0.0f, { 232, 232, 238, 255 } );
        DrawRectangleGradientV( 0, 0, static_cast<int>( w ), static_cast<int>( h * 0.18f ), { 0, 0, 0, 120 }, { 0, 0, 0, 0 } );
        DrawRectangleGradientV( 0, static_cast<int>( h * 0.55f ), static_cast<int>( w ), static_cast<int>( h * 0.45f ), { 0, 0, 0, 0 }, { 0, 0, 0, 190 } );
        DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( 0.06f * h ), BLACK );
        DrawRectangle( 0, static_cast<int>( 0.94f * h ), static_cast<int>( w ), static_cast<int>( 0.06f * h ) + 1, BLACK );
        // The replay tag, the lower third and the figure.
        drawReplayBadge( ui, hint );
        const float in = smooth01( ( u - 0.3f ) / 0.6f ) * smooth01( ( card->m_len - u ) / 0.4f );
        drawLowerThird( ui, in, kindName( m.m_kind ), m.m_title, std::to_string( card->m_number ) );
        if ( !m.m_value.empty() )
        {
            const float a = smooth01( ( u - 0.9f ) / 0.5f ) * smooth01( ( card->m_len - u ) / 0.4f );
            ui.text( m.m_value, w - 56 * s, h * 0.70f - ( 1.0f - a ) * 14 * s, 76 * s, fade( Gold, a ), AlignE::RIGHT );
        }
        // The flash at the cut.
        if ( u < 0.25f ) DrawRectangle( 0, 0, static_cast<int>( w ), static_cast<int>( h ), fade( WHITE, 0.55f * ( 1.0f - u / 0.25f ) ) );
        cutBand( u / 0.45f );
    }
    else
    {
        // The title and the closing card: the broadcast's night blue with its stripes.
        DrawRectangleGradientV( 0, 0, static_cast<int>( w ), static_cast<int>( h ), { 14, 26, 50, 255 }, { 4, 8, 18, 255 } );
        const float a = smooth01( u / 0.5f ) * smooth01( ( card->m_len - u ) / 0.4f );
        if ( card->m_number == 0 )
        {
            ui.text( "COLD GOLD", w * 0.5f, h * 0.30f, 22 * s, fade( Gold, a ), AlignE::CENTER );
            ui.text( "Highlights", w * 0.5f, h * 0.36f, 96 * s, fade( Ink, a ), AlignE::CENTER );
            ui.text( L( "Die besten Momente", "The best moments" ), w * 0.5f, h * 0.36f + 112 * s, 30 * s, fade( Dim, a ), AlignE::CENTER );
            DrawRectangleRec( { w * 0.5f - 200 * s * a, h * 0.36f + 104 * s, 400 * s * a, 3 * s }, Gold );
        }
        else
        {
            ui.text( L( "Bilanz", "Summary" ), w * 0.5f, h * 0.22f, 52 * s, fade( Ink, a ), AlignE::CENTER );
            for ( size_t i = 0; i < m_recap.size(); ++i )
            {
                const float la = smooth01( ( u - 0.3f - 0.25f * static_cast<float>( i ) ) / 0.4f ) * smooth01( ( card->m_len - u ) / 0.4f );
                ui.text( m_recap[i], w * 0.5f, h * 0.36f + 44 * s * static_cast<float>( i ), 30 * s, fade( i == 0 ? Gold : Ink, la ), AlignE::CENTER );
            }
        }
        ui.text( hint, w - 28 * s, h - 46 * s, 20 * s, fade( Dim, 0.8f ), AlignE::RIGHT );
        if ( u < 0.45f ) cutBand( u / 0.45f );
    }
    // In from black at the start, out at the end.
    const float black = std::max( 1.0f - smooth01( m_time / 0.5f ), smooth01( ( m_time - ( m_length - 0.6f ) ) / 0.6f ) );
    if ( black > 0.0f ) DrawRectangle( 0, 0, GetScreenWidth(), GetScreenHeight(), fade( BLACK, black ) );
}

}   // namespace coldgold
