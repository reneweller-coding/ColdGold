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
#include <map>

namespace coldgold
{

namespace
{

constexpr int   MaxKept = 12;        ///< moments kept
constexpr int   MaxShown = 8;        ///< moments in a reel
constexpr float IntroLen = 3.2f;     ///< the title card's seconds
constexpr float OutroLen = 5.0f;     ///< the closing card's seconds
constexpr float Cooldown = 5.0f;     ///< seconds before the same kind is kept again
constexpr int   MaxEvent = 10;       ///< a competition's moments kept
constexpr int   RecapShown = 6;      ///< moments in a competition's recap
constexpr float RecapIntro = 2.4f;   ///< its title card's seconds
constexpr float RecapOutro = 3.4f;   ///< its closing card's seconds
constexpr float RecapCooldown = 3.0f;   ///< seconds before a competition keeps the same kind again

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
    case HighlightE::BEST: return L( "Bestleistung", "Best result" );
    case HighlightE::SCENE: return L( "Szene", "Moment" );
    }
    return "";
}

/**
 * @param[in] k  a kind
 * @return how much a competition's recap wants it (0 the most)
 */
int recapRank( HighlightE k )
{
    switch ( k )
    {
    case HighlightE::RECORD: return 0;
    case HighlightE::PHOTO: return 1;
    case HighlightE::BEST: return 2;
    case HighlightE::WIN: return 3;
    case HighlightE::SCENE: return 4;
    case HighlightE::PERFECT: return 5;
    case HighlightE::FAST: return 6;
    }
    return 7;
}

/** @return the steady clock (s; not raylib's: the checks without a window note moments too) */
float steadyNow()
{
    return std::chrono::duration<float>( std::chrono::steady_clock::now().time_since_epoch() ).count();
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
    // (The pictures go with the last copy of their moments: a reel running keeps its own.)
    m_items.clear();
    m_pending.clear();
    for ( float &t : m_last ) t = -99.0f;
}

void HighlightLog::beginEvent( bool on )
{
    m_event.clear();
    m_best.clear();
    m_lastSaid.clear();
    for ( float &t : m_lastEvent ) t = -99.0f;
    for ( PendingS &p : m_pending ) p.m_event = false;
    m_pending.erase( std::remove_if( m_pending.begin(), m_pending.end(), []( const PendingS &p ) { return !p.m_session; } ),
                     m_pending.end() );
    m_eventOn = on;
}

bool HighlightLog::beats( float score ) const
{
    const auto it = m_best.find( m_who );
    return m_eventOn && ( it == m_best.end() || score > it->second );
}

void HighlightLog::note( HighlightE kind, const std::string &value, const std::string &label )
{
    if ( !m_enabled ) return;
    const int   k = static_cast<int>( kind );
    const float now = steadyNow();
    // The session's moments as they always were: one note a frame, each kind not again within a few seconds.
    bool sessionWaits = false;
    for ( const PendingS &p : m_pending ) sessionWaits = sessionWaits || p.m_session;
    const bool session = !sessionWaits && now - m_last[k] >= Cooldown;
    if ( session ) m_last[k] = now;
    // The competition's: a win is told by its result there, not kept twice.
    const bool event = m_eventOn && kind != HighlightE::WIN && now - m_lastEvent[k] >= RecapCooldown;
    if ( event ) m_lastEvent[k] = now;
    if ( !session && !event ) return;
    PendingS p;
    p.m_kind = kind;
    p.m_value = value;
    p.m_label = label;
    p.m_who = m_who;
    p.m_score = kind == HighlightE::PHOTO ? -1000.0f : 0.0f;   // the photo finish's replay at the line is the better picture
    p.m_session = session;
    p.m_event = event;
    m_pending.push_back( p );
}

void HighlightLog::noteEvent( HighlightE kind, const std::string &label, const std::string &value, float score,
                              const std::string &who, const std::string &stays )
{
    if ( !m_enabled || !m_eventOn ) return;
    const std::string whose = who.empty() ? m_who : who;
    // A best result or a closest finish only when it beats the one kept (it then takes its place); the rest not too
    // often.
    if ( kind == HighlightE::BEST || kind == HighlightE::PHOTO )
    {
        const auto it = m_best.find( kind == HighlightE::BEST ? whose : std::string( "\x01photo" ) );
        if ( it != m_best.end() && it->second >= score )
        {
            // Not better: a record told with it (the demo keeps none) is not the competition's result either.
            for ( PendingS &q : m_pending )
                if ( kind == HighlightE::BEST && q.m_kind == HighlightE::RECORD && q.m_who == whose ) q.m_event = false;
            return;
        }
    }
    else
    {
        // (Not again soon in the same words: two moments of one kind may follow each other closely, a flight's top and
        // its landing.)
        const float now = steadyNow();
        const auto  it = m_lastSaid.find( label );
        if ( it != m_lastSaid.end() && now - it->second < RecapCooldown ) return;
        m_lastSaid[label] = now;
    }
    PendingS p;
    p.m_kind = kind;
    p.m_label = label;
    p.m_value = value;
    p.m_who = whose;
    p.m_score = score;
    p.m_stays = stays;
    p.m_event = true;
    if ( m_pending.size() < 8 ) m_pending.push_back( p );   // (a frame never drawn takes no more)
}

void HighlightLog::keepEvent( const HighlightS &item )
{
    m_event.push_back( item );
    // Too many: the least telling (by the recap's rank, the oldest) goes.
    while ( static_cast<int>( m_event.size() ) > MaxEvent )
    {
        size_t worst = 0;
        for ( size_t i = 1; i < m_event.size(); ++i )
        {
            const int a = recapRank( m_event[i].m_kind ), b = recapRank( m_event[worst].m_kind );
            if ( a > b || ( a == b && m_event[i].m_at < m_event[worst].m_at ) ) worst = i;
        }
        m_event.erase( m_event.begin() + static_cast<long>( worst ) );
    }
}

void HighlightLog::grab( const std::string &title, float time )
{
    if ( m_pending.empty() ) return;
    const std::vector<PendingS> pending = std::move( m_pending );
    m_pending.clear();
    if ( std::none_of( pending.begin(), pending.end(), []( const PendingS &p ) { return p.m_session || p.m_event; } ) ) return;
    m_clock = time;
    const int      w = GetRenderWidth(), h = GetRenderHeight();
    unsigned char *pixels = rlReadScreenPixels( w, h );
    if ( !pixels ) return;
    Image shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    ImageResize( &shot, 640, std::max( 1, 640 * h / std::max( 1, w ) ) );
    // One picture for the frame's notes, shared by their moments; it is freed with the last of them.
    Texture2D *still = new Texture2D( LoadTextureFromImage( shot ) );
    UnloadImage( shot );
    SetTextureFilter( *still, TEXTURE_FILTER_BILINEAR );
    std::shared_ptr<const void> keep( still,
                                      []( Texture2D *t )
                                      {
                                          if ( t->id > 0 ) UnloadTexture( *t );
                                          delete t;
                                      } );
    auto moment = [&]( const PendingS &p, bool session )
    {
        HighlightS item;
        item.m_kind = p.m_kind;
        item.m_title = title;
        item.m_value = p.m_value;
        item.m_label = session ? std::string() : p.m_label;   // (the session's reel names the kind, as it always did)
        item.m_who = p.m_who;
        item.m_score = p.m_score;
        item.m_stays = p.m_stays;
        item.m_at = time;
        item.m_still = *still;
        item.m_keep = keep;
        return item;
    };
    for ( const PendingS &p : pending )
    {
        if ( !p.m_session ) continue;
        m_items.push_back( moment( p, true ) );
        // Too many: the least valuable (the last kind, the oldest) goes.
        while ( static_cast<int>( m_items.size() ) > MaxKept )
        {
            size_t worst = 0;
            for ( size_t i = 1; i < m_items.size(); ++i )
                if ( m_items[i].m_kind > m_items[worst].m_kind ||
                     ( m_items[i].m_kind == m_items[worst].m_kind && m_items[i].m_at < m_items[worst].m_at ) )
                    worst = i;
            m_items.erase( m_items.begin() + static_cast<long>( worst ) );
        }
    }
    if ( !m_eventOn ) return;
    // The competition keeps one moment of the frame (the most telling). Its result is one moment a player: a better one
    // (a best result, a record) takes the place of the one kept before; so does a closer finish.
    const PendingS *pick = nullptr;
    for ( const PendingS &p : pending )
    {
        if ( !p.m_event ) continue;
        if ( p.m_kind == HighlightE::BEST || p.m_kind == HighlightE::PHOTO )
        {
            const std::string key = p.m_kind == HighlightE::BEST ? p.m_who : std::string( "\x01photo" );
            const auto        it = m_best.find( key );
            if ( it != m_best.end() && it->second >= p.m_score ) continue;
            m_best[key] = p.m_score;
        }
        if ( p.m_kind == HighlightE::BEST || p.m_kind == HighlightE::RECORD || p.m_kind == HighlightE::PHOTO )
        {
            const bool result = p.m_kind != HighlightE::PHOTO;
            auto       replaced = [&]( const HighlightS &e )
            {
                return result ? ( e.m_kind == HighlightE::BEST || e.m_kind == HighlightE::RECORD ) && e.m_who == p.m_who
                              : e.m_kind == HighlightE::PHOTO;
            };
            // (One that has words of its own for itself stays, in them: a telemark is still one.)
            for ( HighlightS &e : m_event )
                if ( replaced( e ) && !e.m_stays.empty() )
                {
                    e.m_kind = HighlightE::SCENE;
                    e.m_label = e.m_stays;
                    e.m_stays.clear();
                }
            m_event.erase( std::remove_if( m_event.begin(), m_event.end(), replaced ), m_event.end() );
        }
        if ( !pick || recapRank( p.m_kind ) < recapRank( pick->m_kind ) ) pick = &p;
    }
    if ( pick ) keepEvent( moment( *pick, false ) );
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
        Texture2D *still = new Texture2D( LoadTextureFromImage( image ) );
        UnloadImage( image );
        item.m_still = *still;
        item.m_keep = std::shared_ptr<const void>( still,
                                                   []( Texture2D *p )
                                                   {
                                                       if ( p->id > 0 ) UnloadTexture( *p );
                                                       delete p;
                                                   } );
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
    const float len = pick.empty() ? 0.0f : clampf( 40.0f / static_cast<float>( pick.size() ), 5.0f, 7.0f );
    lay( pick, IntroLen, len, OutroLen );
}

HighlightReel::HighlightReel( const std::vector<HighlightS> &moments, const std::string &title, const std::vector<std::string> &recap,
                              bool who )
    : m_recap( recap ), m_title( title ), m_who( who )
{
    // The competition's most telling moments (a record, the closest finish, the result first; of a kind the better, then
    // the later ones), three to six of them in twelve to twenty-five seconds; one a player that says the same and three of
    // a kind at most, so that it does not show one picture over and over.
    std::vector<const HighlightS *> all;
    for ( const HighlightS &h : moments ) all.push_back( &h );
    std::stable_sort( all.begin(), all.end(),
                      []( const HighlightS *a, const HighlightS *b )
                      {
                          const int ra = recapRank( a->m_kind ), rb = recapRank( b->m_kind );
                          if ( ra != rb ) return ra < rb;
                          return a->m_score != b->m_score ? a->m_score > b->m_score : a->m_at > b->m_at;
                      } );
    std::vector<const HighlightS *> pick;
    std::map<std::string, int>      said;
    int                             ofKind[HighlightKinds] = {};
    for ( const HighlightS *h : all )
    {
        if ( static_cast<int>( pick.size() ) >= RecapShown ) break;
        const std::string words = ( h->m_label.empty() ? std::string( kindName( h->m_kind ) ) : h->m_label ) + "\x01" + h->m_who;
        int              &k = ofKind[static_cast<int>( h->m_kind )];
        if ( said[words] >= 1 || k >= 3 ) continue;
        ++said[words];
        ++k;
        pick.push_back( h );
    }
    const float len = pick.empty() ? 0.0f : clampf( 16.0f / static_cast<float>( pick.size() ), 3.0f, 4.5f );
    lay( pick, RecapIntro, len, RecapOutro );
}

void HighlightReel::lay( std::vector<const HighlightS *> pick, float intro, float perCard, float outro )
{
    // (Sorted best first: the very best is the first; it closes the reel, the others come in the order they happened.)
    const HighlightS *best = pick.empty() ? nullptr : pick.front();
    std::stable_sort( pick.begin(), pick.end(), []( const HighlightS *a, const HighlightS *b ) { return a->m_at < b->m_at; } );
    if ( best )
    {
        pick.erase( std::find( pick.begin(), pick.end(), best ) );
        pick.push_back( best );
    }
    // The reel keeps copies: their pictures live as long as it does, whatever the log forgets meanwhile.
    m_items.clear();
    for ( const HighlightS *h : pick ) m_items.push_back( *h );
    float at = 0.0f;
    m_cards.push_back( { -1, at, intro, 0 } );
    at += intro;
    for ( size_t i = 0; i < m_items.size(); ++i )
    {
        m_cards.push_back( { static_cast<int>( i ), at, perCard, static_cast<int>( i ) + 1 } );
        at += perCard;
    }
    m_cards.push_back( { -1, at, outro, -1 } );
    at += outro;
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
            const HighlightS *h = m_cards[i].m_item >= 0 ? &m_items[m_cards[i].m_item] : nullptr;
            if ( h && h->m_kind <= HighlightE::WIN ) audio.fanfare( h->m_kind == HighlightE::WIN );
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
    if ( card->m_item >= 0 )
    {
        const HighlightS &m = m_items[card->m_item];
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
        // (A recap's lower third says whose it was with two players; the title card has named the competition.)
        const std::string head = m.m_label.empty() ? std::string( kindName( m.m_kind ) ) : m.m_label;
        const std::string detail = m_who && !m.m_who.empty() ? m.m_who + "  \xC2\xB7  " + m.m_title : m.m_title;
        drawLowerThird( ui, in, head, detail, std::to_string( card->m_number ) );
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
        if ( card->m_number == 0 && !m_title.empty() )
        {
            // A competition's recap: its title under the word.
            ui.text( "COLD GOLD", w * 0.5f, h * 0.30f, 22 * s, fade( Gold, a ), AlignE::CENTER );
            ui.text( L( "R\xC3\xBC" "ckblick", "Recap" ), w * 0.5f, h * 0.36f, 96 * s, fade( Ink, a ), AlignE::CENTER );
            const float size = std::min( 30 * s, 30 * s * ( w - 120 * s ) / std::max( 1.0f, ui.width( m_title, 30 * s ) ) );
            ui.text( m_title, w * 0.5f, h * 0.36f + 112 * s, size, fade( Dim, a ), AlignE::CENTER );
            DrawRectangleRec( { w * 0.5f - 200 * s * a, h * 0.36f + 104 * s, 400 * s * a, 3 * s }, Gold );
        }
        else if ( card->m_number == 0 )
        {
            ui.text( "COLD GOLD", w * 0.5f, h * 0.30f, 22 * s, fade( Gold, a ), AlignE::CENTER );
            ui.text( "Highlights", w * 0.5f, h * 0.36f, 96 * s, fade( Ink, a ), AlignE::CENTER );
            ui.text( L( "Die besten Momente", "The best moments" ), w * 0.5f, h * 0.36f + 112 * s, 30 * s, fade( Dim, a ), AlignE::CENTER );
            DrawRectangleRec( { w * 0.5f - 200 * s * a, h * 0.36f + 104 * s, 400 * s * a, 3 * s }, Gold );
        }
        else
        {
            ui.text( m_title.empty() ? L( "Bilanz", "Summary" ) : L( "Ergebnis", "Result" ), w * 0.5f, h * 0.22f, 52 * s, fade( Ink, a ),
                     AlignE::CENTER );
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
