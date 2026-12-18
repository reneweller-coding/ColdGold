/**
 * @file Soundtrack.cpp
 * @brief The generated music and voices: a decoder thread, the mixer in an audio stream of its own (stereo, 48 kHz).
 *
 * How it sounds: the menus' music at its full level; the loudspeakers' music at the venues a step lower, gone while
 * a run is on; under a voice the music sinks by 8 dB, under a jingle or a fanfare by 10 dB, and comes back over
 * 0.7 s. The announcer's voice comes from the loudspeakers: three echoes from the far stands (0.1 to 0.36 s) and a
 * reverb of about two seconds, both wide; the commentator is dry in the middle. A soft limiter over everything.
 *
 * Threads: the game calls the public functions (the main thread); they become jobs for the decoder thread, which
 * reads the OGG files (raylib's LoadWave, kept in a cache) and hands finished clips to the mixer through a short
 * locked inbox; the audio thread only ever tries that lock. Clips the mixer is done with go back through the same
 * lock and are freed by update() in the main thread.
 *
 * @author Rene Weller
 */
#include "Soundtrack.h"

#include "Config.h"
#include "Lang.h"

#include <raylib.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

namespace coldgold
{

namespace
{

constexpr int   MixRate = 48000;       ///< the stream's rate (the music's own: no resampling)
constexpr float MusicGain = 0.62f;     ///< a loop's level in the mix (the files are levelled to about -19 LUFS)
constexpr float JingleGain = 0.75f;    ///< a jingle's
constexpr float VoiceGain = 0.95f;     ///< the voices' (the files are levelled to -16 LUFS)
constexpr float FadeIn = 1.2f;         ///< seconds a loop takes to come in
constexpr float FadeOut = 1.6f;        ///< ... and to go
constexpr float PartGap = 0.06f;       ///< seconds between the parts of a composed line
constexpr float PauseGap = 0.32f;      ///< seconds of a pause part ("")
constexpr float LineGap = 0.25f;       ///< seconds between two lines
constexpr int   MaxWaiting = 6;        ///< lines that can wait
constexpr size_t VoiceCache = 400;     ///< voice parts kept decoded
constexpr size_t MusicCache = 3;       ///< loops kept decoded

/** @brief A decoded sound: 16-bit samples, interleaved. */
struct ClipS
{
    std::vector<int16_t> m_data;           ///< the samples
    int                  m_channels = 1;   ///< 1 or 2
    int                  m_rate = MixRate; ///< its rate (Hz)
    unsigned             m_serial = 0;     ///< a line's number (the subtitles ask which one speaks); 0 none

    /** @return its frames */
    size_t frames() const { return m_data.size() / static_cast<size_t>( m_channels ); }
};

using ClipP = std::shared_ptr<const ClipS>;   ///< a clip, shared between the threads

/** @brief What the decoder thread hands the mixer. */
enum class CmdE : int
{
    MUSIC,    ///< a loop (or silence: no clip)
    JINGLE,   ///< a jingle
    LINE      ///< a line
};

/** @brief A command for the mixer. */
struct CmdS
{
    CmdE        m_kind = CmdE::MUSIC;          ///< what
    ClipP       m_clip;                        ///< the sound
    std::string m_name;                        ///< a loop's name
    SpeakerE    m_speaker = SpeakerE::PA;      ///< a line's speaker
    float       m_delay = 0.0f;                ///< a line's delay (s)
    float       m_maxWait = 4.0f;              ///< how long it may wait (s)
    bool        m_droppable = false;           ///< dropped when another line speaks or waits
};

/** @brief A job for the decoder thread. */
struct JobS
{
    CmdE                     m_kind = CmdE::MUSIC;     ///< what
    std::string              m_name;                   ///< a loop's or a jingle's name
    std::vector<std::string> m_paths;                  ///< a line's files ("" a pause)
    SpeakerE                 m_speaker = SpeakerE::PA; ///< a line's speaker
    float                    m_delay = 0.0f;           ///< a line's delay
    float                    m_maxWait = 4.0f;         ///< how long it may wait
    bool                     m_droppable = false;      ///< see LineS
    bool                     m_prefetch = false;       ///< a loop only decoded ahead
    unsigned                 m_serial = 0;             ///< a line's number
};

/** @brief A music deck: a clip, where it is, its fade. */
struct DeckS
{
    ClipP       m_clip;             ///< what plays
    double      m_pos = 0.0;        ///< where (frames of the clip)
    float       m_gain = 0.0f;      ///< the fade now
    float       m_target = 0.0f;    ///< where the fade goes
    bool        m_loop = true;      ///< it loops (a jingle does not)
    std::string m_name;             ///< the loop's name
    size_t      m_hash = 0;         ///< ... hashed (musicSeconds() compares it)
};

/** @brief A line waiting for its turn. */
struct WaitS
{
    ClipP    m_clip;                     ///< the line
    SpeakerE m_speaker = SpeakerE::PA;   ///< who
    double   m_start = 0.0;              ///< not before (mixer's clock, s)
    double   m_deadline = 0.0;           ///< dropped after (s)
};

/** @brief A comb filter with a damped feedback (Freeverb's). */
struct CombS
{
    std::vector<float> m_buf;   ///< the delay line
    size_t             m_at = 0;     ///< where
    float              m_store = 0.0f;   ///< the damping's state

    /**
     * @param[in] x  input
     * @return output
     */
    float run( float x )
    {
        const float y = m_buf[m_at];
        m_store = y * 0.62f + m_store * 0.38f;
        m_buf[m_at] = x + m_store * 0.885f;   // a stadium: about 1.8 s to die away
        if ( ++m_at >= m_buf.size() ) m_at = 0;
        return y;
    }
};

/** @brief An all-pass filter (Freeverb's). */
struct AllpassS
{
    std::vector<float> m_buf;   ///< the delay line
    size_t             m_at = 0;   ///< where

    /**
     * @param[in] x  input
     * @return output
     */
    float run( float x )
    {
        const float b = m_buf[m_at];
        m_buf[m_at] = x + b * 0.5f;
        if ( ++m_at >= m_buf.size() ) m_at = 0;
        return b - x;
    }
};

/** @brief The stadium: three echoes off the far stands and a reverb of about two seconds, left and right apart. */
struct StadiumS
{
    std::vector<float> m_echo;      ///< the echoes' delay line (0.5 s)
    size_t             m_at = 0;    ///< where
    CombS              m_comb[2][4];   ///< the reverb's combs, left and right
    AllpassS           m_pass[2][2];   ///< its all-passes
    float              m_lp = 0.0f;    ///< the echoes' darkening
    bool               m_ready = false;

    /** @brief The delay lines (Freeverb's lengths, at 48 kHz, the right side 25 samples longer). */
    void setup()
    {
        m_echo.assign( MixRate / 2, 0.0f );
        const int comb[4] = { 1693, 1759, 1621, 1547 };
        const int pass[2] = { 605, 241 };
        for ( int s = 0; s < 2; ++s )
        {
            for ( int k = 0; k < 4; ++k ) m_comb[s][k].m_buf.assign( static_cast<size_t>( comb[k] + 25 * s ), 0.0f );
            for ( int k = 0; k < 2; ++k ) m_pass[s][k].m_buf.assign( static_cast<size_t>( pass[k] + 25 * s ), 0.0f );
        }
        m_ready = true;
    }

    /**
     * @brief The stadium's answer to a sample of the voice.
     * @param[in]  x  the voice
     * @param[out] l  left
     * @param[out] r  right
     */
    void run( float x, float &l, float &r )
    {
        if ( !m_ready ) setup();
        m_echo[m_at] = x;
        const size_t n = m_echo.size();
        auto         tap = [&]( float s ) { return m_echo[( m_at + n - static_cast<size_t>( s * MixRate ) ) % n]; };
        const float  e1 = tap( 0.105f ), e2 = tap( 0.215f ), e3 = tap( 0.36f );
        if ( ++m_at >= n ) m_at = 0;
        m_lp += ( 0.30f * e1 + 0.12f * e3 - m_lp ) * 0.35f;   // the far echoes duller
        const float el = m_lp, er = 0.19f * e2 + 0.06f * e3;
        const float in = ( x + 0.5f * ( e1 + e2 ) ) * 0.015f;
        float       out[2] = { 0.0f, 0.0f };
        for ( int s = 0; s < 2; ++s )
        {
            for ( int k = 0; k < 4; ++k ) out[s] += m_comb[s][k].run( in );
            for ( int k = 0; k < 2; ++k ) out[s] = m_pass[s][k].run( out[s] );
        }
        l = el + out[0] * 2.6f;   // about 10 dB under the voice
        r = er + out[1] * 2.6f;
    }
};

/**
 * @param[in] path  an OGG (or WAV) file
 * @return it decoded, null when it is missing or broken
 */
ClipP decodeFile( const std::string &path )
{
    if ( path.empty() || !FileExists( path.c_str() ) ) return nullptr;
    Wave w = LoadWave( path.c_str() );
    if ( !w.data || w.frameCount == 0 || w.channels < 1 )
    {
        UnloadWave( w );
        return nullptr;
    }
    if ( w.sampleSize != 16 ) WaveFormat( &w, static_cast<int>( w.sampleRate ), 16, static_cast<int>( w.channels ) );
    auto clip = std::make_shared<ClipS>();
    clip->m_channels = static_cast<int>( std::min( w.channels, 2u ) );
    clip->m_rate = static_cast<int>( w.sampleRate );
    const int16_t *s = static_cast<const int16_t *>( w.data );
    clip->m_data.resize( static_cast<size_t>( w.frameCount ) * static_cast<size_t>( clip->m_channels ) );
    for ( size_t i = 0; i < w.frameCount; ++i )
        for ( int c = 0; c < clip->m_channels; ++c ) clip->m_data[i * clip->m_channels + c] = s[i * w.channels + c];
    UnloadWave( w );
    return clip;
}

/**
 * @param[in] clip  a clip
 * @param[in] pos   where (frames, between two)
 * @param[in] ch    which channel (a mono clip has one for both)
 * @return the sample there, linearly between its neighbours (-1..1)
 */
float sampleAt( const ClipS &clip, double pos, int ch )
{
    const size_t n = clip.frames();
    const size_t i = static_cast<size_t>( pos );
    const float  f = static_cast<float>( pos - static_cast<double>( i ) );
    const int    c = std::min( ch, clip.m_channels - 1 );
    const float  a = clip.m_data[std::min( i, n - 1 ) * clip.m_channels + c];
    const float  b = clip.m_data[std::min( i + 1, n - 1 ) * clip.m_channels + c];
    return ( a + ( b - a ) * f ) * ( 1.0f / 32768.0f );
}

}   // namespace

/** @brief The state of the three threads. */
struct Soundtrack::Impl
{
    // Shared.
    std::mutex          m_lock;                ///< guards the inbox and the trash
    std::vector<CmdS>   m_inbox;               ///< commands for the mixer
    std::vector<ClipP>  m_trash;               ///< clips the mixer is done with
    std::atomic<int>    m_lines{ 0 };          ///< lines asked for and not over yet
    std::atomic<float>  m_master{ 0.8f };      ///< levels
    std::atomic<float>  m_musicLevel{ 1.0f };
    std::atomic<float>  m_voiceLevel{ 1.0f };
    std::atomic<float>  m_duck{ 0.0f };        ///< seconds of ducking asked for
    std::atomic<float>  m_intensity{ 1.0f };   ///< the music's level the race wants (setIntensity())
    std::atomic<double> m_clock{ 0.0 };        ///< the mixer's clock (s)
    std::atomic<double> m_voiceEnd{ -100.0 };  ///< when the last line ended (mixer's clock)

    // The decoder thread.
    std::thread                  m_thread;      ///< it
    std::mutex                   m_jobLock;     ///< guards the jobs
    std::condition_variable      m_jobWake;     ///< a job came
    std::condition_variable      m_idleWake;    ///< the jobs are done
    std::deque<JobS>             m_jobs;        ///< waiting
    bool                         m_quit = false;      ///< stop
    bool                         m_working = false;   ///< a job is being done
    std::map<std::string, ClipP> m_voices;      ///< decoded voice parts
    std::deque<std::string>      m_voiceOrder;  ///< their order of decoding (the oldest go first)
    std::map<std::string, ClipP> m_loops;       ///< decoded loops and jingles
    std::deque<std::string>      m_loopOrder;   ///< their order
    unsigned                     m_seed = 0x5eedu;   ///< picks a jingle's take

    // The audio thread.
    std::vector<CmdS>  m_local;           ///< the commands being worked through
    std::vector<ClipP> m_localTrash;      ///< done with, not handed back yet
    DeckS              m_decks[2];        ///< the loops
    DeckS              m_jingle;          ///< the jingle
    ClipP              m_voice;           ///< the line speaking
    std::atomic<unsigned> m_nowSerial{ 0 };   ///< its number (0 none), for the game thread
    std::atomic<size_t>   m_loopHash{ 0 };    ///< the loop coming in or playing: its name hashed (0 none)
    std::atomic<double>   m_loopSec{ -1.0 };  ///< ... where it is (s into the clip)
    double             m_voicePos = 0.0;  ///< where in it (frames)
    SpeakerE           m_speaker = SpeakerE::PA;   ///< who
    WaitS              m_waiting[MaxWaiting];      ///< the lines waiting
    int                m_waitCount = 0;            ///< how many
    double             m_time = 0.0;      ///< the clock (s)
    double             m_nextLine = 0.0;  ///< no line before (s)
    float              m_duckGain = 1.0f; ///< the music's ducking now
    float              m_intGain = 1.0f;  ///< the race's level now (it follows m_intensity slowly)
    float              m_duckLeft = 0.0f; ///< seconds of a fanfare's ducking left
    StadiumS           m_stadium;         ///< the announcer's echo and reverb

    AudioStream m_stream{};          ///< the stream
    bool        m_streaming = false; ///< it plays

    /** @brief The decoder thread's loop. */
    void work();

    /**
     * @param[in] path  a voice part
     * @return it decoded (cached)
     */
    ClipP voicePart( const std::string &path );

    /**
     * @param[in] path  a loop or a jingle
     * @return it decoded (cached)
     */
    ClipP loop( const std::string &path );

    /**
     * @brief Hands a command to the mixer.
     * @param[in] cmd  it
     */
    void post( CmdS cmd )
    {
        std::lock_guard<std::mutex> g( m_lock );
        m_inbox.push_back( std::move( cmd ) );
    }

    /**
     * @brief The mixer: commands, then the frames.
     * @param[out] out     stereo, interleaved
     * @param[in]  frames  how many
     */
    void mix( float *out, unsigned frames );

    /**
     * @brief A command reaches the mixer.
     * @param[in,out] cmd  it (its clip moves on)
     */
    void take( CmdS &cmd );

    /**
     * @brief A line is over or dropped.
     * @param[in,out] clip  its clip (to the trash)
     */
    void lineDone( ClipP &clip )
    {
        if ( clip ) m_localTrash.push_back( std::move( clip ) );
        clip.reset();
        --m_lines;
    }
};

ClipP Soundtrack::Impl::voicePart( const std::string &path )
{
    const auto it = m_voices.find( path );
    if ( it != m_voices.end() ) return it->second;
    ClipP clip = decodeFile( path );
    if ( !clip ) return nullptr;
    m_voices[path] = clip;
    m_voiceOrder.push_back( path );
    while ( m_voiceOrder.size() > VoiceCache )
    {
        m_voices.erase( m_voiceOrder.front() );
        m_voiceOrder.pop_front();
    }
    return clip;
}

ClipP Soundtrack::Impl::loop( const std::string &path )
{
    const auto it = m_loops.find( path );
    if ( it != m_loops.end() ) return it->second;
    ClipP clip = decodeFile( path );
    if ( !clip ) return nullptr;
    m_loops[path] = clip;
    m_loopOrder.push_back( path );
    while ( m_loopOrder.size() > MusicCache )
    {
        m_loops.erase( m_loopOrder.front() );
        m_loopOrder.pop_front();
    }
    return clip;
}

void Soundtrack::Impl::work()
{
    for ( ;; )
    {
        JobS job;
        {
            std::unique_lock<std::mutex> g( m_jobLock );
            m_working = false;
            m_idleWake.notify_all();
            m_jobWake.wait( g, [this] { return m_quit || !m_jobs.empty(); } );
            if ( m_quit ) return;
            // A line first (it is late otherwise); a loop asked for is skipped when a later one replaces it.
            auto pick = std::find_if( m_jobs.begin(), m_jobs.end(), []( const JobS &j ) { return j.m_kind == CmdE::LINE; } );
            if ( pick == m_jobs.end() ) pick = m_jobs.begin();
            job = std::move( *pick );
            m_jobs.erase( pick );
            if ( job.m_kind == CmdE::MUSIC && !job.m_prefetch &&
                 std::any_of( m_jobs.begin(), m_jobs.end(), []( const JobS &j ) { return j.m_kind == CmdE::MUSIC && !j.m_prefetch; } ) )
                continue;
            m_working = true;
        }
        const std::string music = assetsDir() + "/music/";
        if ( job.m_kind == CmdE::MUSIC )
        {
            ClipP clip = job.m_name.empty() ? nullptr : loop( music + job.m_name + ".ogg" );
            if ( job.m_prefetch ) continue;
            CmdS cmd;
            cmd.m_kind = CmdE::MUSIC;
            cmd.m_clip = std::move( clip );
            cmd.m_name = job.m_name;
            post( std::move( cmd ) );
        }
        else if ( job.m_kind == CmdE::JINGLE )
        {
            // One of its takes, at random.
            m_seed = m_seed * 1664525u + 1013904223u;
            const std::string second = music + job.m_name + "_2.ogg";
            const bool        two = ( m_seed >> 16 ) % 2 == 1 && FileExists( second.c_str() );
            CmdS              cmd;
            cmd.m_kind = CmdE::JINGLE;
            cmd.m_clip = loop( two ? second : music + job.m_name + ".ogg" );
            if ( cmd.m_clip ) post( std::move( cmd ) );
        }
        else
        {
            // The parts one after the other with short gaps, at the first part's rate, mono.
            std::vector<ClipP> parts;
            int                rate = 0;
            for ( const std::string &p : job.m_paths )
            {
                ClipP c = p.empty() ? nullptr : voicePart( p );
                if ( c && rate == 0 ) rate = c->m_rate;
                if ( c || p.empty() ) parts.push_back( std::move( c ) );
            }
            if ( rate == 0 )
            {
                --m_lines;   // nothing of it exists
                continue;
            }
            auto line = std::make_shared<ClipS>();
            line->m_rate = rate;
            line->m_channels = 1;
            line->m_serial = job.m_serial;
            const size_t gap = static_cast<size_t>( PartGap * static_cast<float>( rate ) );
            for ( size_t k = 0; k < parts.size(); ++k )
            {
                if ( !parts[k] )
                {
                    line->m_data.insert( line->m_data.end(), static_cast<size_t>( PauseGap * static_cast<float>( rate ) ), int16_t( 0 ) );
                    continue;
                }
                const ClipS &c = *parts[k];
                const double step = static_cast<double>( c.m_rate ) / rate;
                const size_t n = static_cast<size_t>( static_cast<double>( c.frames() ) / step );
                for ( size_t i = 0; i < n; ++i )
                    line->m_data.push_back( static_cast<int16_t>( sampleAt( c, static_cast<double>( i ) * step, 0 ) * 32767.0f ) );
                if ( k + 1 < parts.size() && parts[k + 1] ) line->m_data.insert( line->m_data.end(), gap, int16_t( 0 ) );
            }
            CmdS cmd;
            cmd.m_kind = CmdE::LINE;
            cmd.m_clip = std::move( line );
            cmd.m_speaker = job.m_speaker;
            cmd.m_delay = job.m_delay;
            cmd.m_maxWait = job.m_maxWait;
            cmd.m_droppable = job.m_droppable;
            post( std::move( cmd ) );
        }
    }
}

void Soundtrack::Impl::take( CmdS &cmd )
{
    switch ( cmd.m_kind )
    {
    case CmdE::MUSIC:
    {
        // The same loop goes on; another comes in on the quieter deck while the louder one goes.
        DeckS *same = nullptr;
        for ( DeckS &d : m_decks )
            if ( d.m_clip && d.m_target > 0.0f && d.m_name == cmd.m_name ) same = &d;
        if ( same && cmd.m_clip ) break;
        for ( DeckS &d : m_decks ) d.m_target = 0.0f;
        if ( !cmd.m_clip ) break;
        DeckS &in = m_decks[0].m_gain <= m_decks[1].m_gain ? m_decks[0] : m_decks[1];
        if ( in.m_clip ) m_localTrash.push_back( std::move( in.m_clip ) );
        in.m_clip = std::move( cmd.m_clip );
        in.m_pos = 0.0;
        in.m_gain = 0.0f;
        in.m_target = 1.0f;
        in.m_loop = true;
        in.m_name = cmd.m_name;
        in.m_hash = std::hash<std::string>{}( cmd.m_name );
        break;
    }
    case CmdE::JINGLE:
        if ( m_jingle.m_clip ) m_localTrash.push_back( std::move( m_jingle.m_clip ) );
        m_jingle.m_clip = std::move( cmd.m_clip );
        m_jingle.m_pos = 0.0;
        m_jingle.m_gain = m_jingle.m_target = 1.0f;
        m_jingle.m_loop = false;
        break;
    case CmdE::LINE:
        if ( ( cmd.m_droppable && ( m_voice || m_waitCount > 0 ) ) || m_waitCount >= MaxWaiting )
        {
            lineDone( cmd.m_clip );
            break;
        }
        m_waiting[m_waitCount].m_clip = std::move( cmd.m_clip );
        m_waiting[m_waitCount].m_speaker = cmd.m_speaker;
        m_waiting[m_waitCount].m_start = m_time + cmd.m_delay;
        m_waiting[m_waitCount].m_deadline = m_time + cmd.m_delay + cmd.m_maxWait;
        ++m_waitCount;
        break;
    }
}

void Soundtrack::Impl::mix( float *out, unsigned frames )
{
    if ( m_lock.try_lock() )
    {
        std::swap( m_inbox, m_local );
        for ( ClipP &c : m_localTrash ) m_trash.push_back( std::move( c ) );
        m_localTrash.clear();
        m_lock.unlock();
    }
    for ( CmdS &c : m_local ) take( c );
    m_local.clear();
    const float duck = m_duck.exchange( 0.0f );
    if ( duck > 0.0f ) m_duckLeft = std::max( m_duckLeft, duck );

    const float dt = 1.0f / MixRate;
    const float master = m_master, musicLevel = m_musicLevel, voiceLevel = m_voiceLevel;
    for ( unsigned i = 0; i < frames; ++i )
    {
        // The next line when the last is over: the first waiting whose time has come; the stale ones are dropped.
        if ( !m_voice && m_time >= m_nextLine )
            for ( int k = 0; k < m_waitCount; )
            {
                WaitS &w = m_waiting[k];
                const bool stale = m_time > w.m_deadline;
                if ( !stale && m_time < w.m_start )
                {
                    ++k;
                    continue;
                }
                if ( stale )
                    lineDone( w.m_clip );
                else
                {
                    m_voice = std::move( w.m_clip );
                    m_nowSerial.store( m_voice->m_serial );
                    m_voicePos = 0.0;
                    m_speaker = w.m_speaker;
                }
                for ( int j = k; j + 1 < m_waitCount; ++j ) m_waiting[j] = std::move( m_waiting[j + 1] );
                m_waiting[--m_waitCount] = WaitS{};
                if ( m_voice ) break;
            }

        // The music: two decks, faded; ducked under a voice, a jingle and a fanfare.
        const bool  voiceOn = static_cast<bool>( m_voice );
        const float duckWant = std::min( { voiceOn ? 0.40f : 1.0f, m_jingle.m_clip ? 0.32f : 1.0f, m_duckLeft > 0.0f ? 0.32f : 1.0f } );
        m_duckGain += ( duckWant - m_duckGain ) * ( duckWant < m_duckGain ? dt / 0.08f : dt / 0.7f );
        if ( m_duckLeft > 0.0f ) m_duckLeft -= dt;
        float ml = 0.0f, mr = 0.0f;
        for ( DeckS &d : m_decks )
        {
            if ( !d.m_clip ) continue;
            d.m_gain = d.m_target > d.m_gain ? std::min( d.m_target, d.m_gain + dt / FadeIn ) : std::max( d.m_target, d.m_gain - dt / FadeOut );
            if ( d.m_gain <= 0.0f && d.m_target <= 0.0f )
            {
                m_localTrash.push_back( std::move( d.m_clip ) );
                d.m_clip.reset();
                d.m_name.clear();
                continue;
            }
            const ClipS &c = *d.m_clip;
            const float  g = d.m_gain * d.m_gain * MusicGain;   // the fade sounds even in its square
            ml += sampleAt( c, d.m_pos, 0 ) * g;
            mr += sampleAt( c, d.m_pos, 1 ) * g;
            d.m_pos += static_cast<double>( c.m_rate ) / MixRate;
            if ( d.m_pos >= static_cast<double>( c.frames() ) ) d.m_pos -= static_cast<double>( c.frames() );
        }
        // Where the loop coming in (or playing) is, for a sport that dances to its beat (musicSeconds()).
        {
            size_t hash = 0;
            double sec = -1.0;
            for ( const DeckS &d : m_decks )
                if ( d.m_clip && d.m_target > 0.0f )
                {
                    hash = d.m_hash;
                    sec = d.m_pos / static_cast<double>( std::max( d.m_clip->m_rate, 1 ) );
                }
            m_loopHash.store( hash, std::memory_order_relaxed );
            m_loopSec.store( sec, std::memory_order_relaxed );
        }
        // The race's level: it follows what is asked for slowly, so that the music swells and fades like a score.
        const float intWant = m_intensity;
        m_intGain += ( intWant - m_intGain ) * std::min( 1.0f, dt / 1.2f );
        ml *= m_duckGain * m_intGain;
        mr *= m_duckGain * m_intGain;
        if ( m_jingle.m_clip )
        {
            const ClipS &c = *m_jingle.m_clip;
            ml += sampleAt( c, m_jingle.m_pos, 0 ) * JingleGain;
            mr += sampleAt( c, m_jingle.m_pos, 1 ) * JingleGain;
            m_jingle.m_pos += static_cast<double>( c.m_rate ) / MixRate;
            if ( m_jingle.m_pos >= static_cast<double>( c.frames() ) )
            {
                m_localTrash.push_back( std::move( m_jingle.m_clip ) );
                m_jingle.m_clip.reset();
            }
        }

        // The voice: the announcer through the stadium, the commentator dry.
        float v = 0.0f;
        if ( m_voice )
        {
            const ClipS &c = *m_voice;
            v = sampleAt( c, m_voicePos, 0 ) * VoiceGain;
            m_voicePos += static_cast<double>( c.m_rate ) / MixRate;
            if ( m_voicePos >= static_cast<double>( c.frames() ) )
            {
                m_nowSerial.store( 0 );
                lineDone( m_voice );
                m_nextLine = m_time + LineGap;
                m_voiceEnd = m_time;
            }
        }
        float wl = 0.0f, wr = 0.0f;
        m_stadium.run( m_speaker == SpeakerE::PA ? v : 0.0f, wl, wr );
        float l = ml * musicLevel + ( v + wl ) * voiceLevel;
        float r = mr * musicLevel + ( v + wr ) * voiceLevel;
        l *= master;
        r *= master;
        // A soft limiter above 0.85.
        auto soft = []( float x )
        {
            const float a = std::fabs( x );
            return a < 0.85f ? x : std::copysign( 0.85f + 0.15f * std::tanh( ( a - 0.85f ) / 0.15f ), x );
        };
        out[2 * i] = soft( l );
        out[2 * i + 1] = soft( r );
        m_time += dt;
    }
    m_clock = m_time;
}

Soundtrack::~Soundtrack()
{
    shutdown();
}

namespace
{

/**
 * @brief The stream's callback (the audio thread).
 * @param[out] buffer  float stereo
 * @param[in]  frames  how many
 */
void streamFill( void *buffer, unsigned int frames )
{
    soundtrack().mix( static_cast<float *>( buffer ), frames );
}

}   // namespace

void Soundtrack::init( bool device )
{
    // Without the device it would only fill up: nothing mixes what is decoded (offline the renderer mixes).
    if ( m_started || ( device && !IsAudioDeviceReady() ) ) return;
    m_impl = new Impl();
    m_impl->m_thread = std::thread( [this] { m_impl->work(); } );
    if ( device )
    {
        m_impl->m_stream = LoadAudioStream( MixRate, 32, 2 );
        SetAudioStreamCallback( m_impl->m_stream, streamFill );
        PlayAudioStream( m_impl->m_stream );
        m_impl->m_streaming = true;
    }
    m_started = true;
}

void Soundtrack::shutdown()
{
    if ( !m_started ) return;
    if ( m_impl->m_streaming && IsAudioDeviceReady() )
    {
        StopAudioStream( m_impl->m_stream );
        UnloadAudioStream( m_impl->m_stream );
    }
    m_impl->m_streaming = false;
    {
        std::lock_guard<std::mutex> g( m_impl->m_jobLock );
        m_impl->m_quit = true;
    }
    m_impl->m_jobWake.notify_all();
    if ( m_impl->m_thread.joinable() ) m_impl->m_thread.join();
    delete m_impl;
    m_impl = nullptr;
    m_started = false;
    m_cue.clear();
}

void Soundtrack::music( const std::string &cue )
{
    if ( !m_started || cue == m_cue ) return;
    m_cue = cue;
    JobS job;
    job.m_kind = CmdE::MUSIC;
    job.m_name = cue;
    {
        std::lock_guard<std::mutex> g( m_impl->m_jobLock );
        m_impl->m_jobs.push_back( std::move( job ) );
    }
    m_impl->m_jobWake.notify_one();
}

void Soundtrack::jingle( const std::string &cue )
{
    if ( !m_started ) return;
    JobS job;
    job.m_kind = CmdE::JINGLE;
    job.m_name = cue;
    {
        std::lock_guard<std::mutex> g( m_impl->m_jobLock );
        m_impl->m_jobs.push_back( std::move( job ) );
    }
    m_impl->m_jobWake.notify_one();
}

void Soundtrack::prefetch( const std::string &cue )
{
    if ( !m_started || cue.empty() ) return;
    JobS job;
    job.m_kind = CmdE::MUSIC;
    job.m_name = cue;
    job.m_prefetch = true;
    {
        std::lock_guard<std::mutex> g( m_impl->m_jobLock );
        m_impl->m_jobs.push_back( std::move( job ) );
    }
    m_impl->m_jobWake.notify_one();
}

bool Soundtrack::say( const LineS &line )
{
    if ( !m_started || line.m_parts.empty() ) return false;
    if ( line.m_droppable && speaking() ) return false;
    const std::string dir = assetsDir() + "/voice/" + ( language() == LangE::EN ? "en/" : "de/" );
    JobS              job;
    job.m_kind = CmdE::LINE;
    for ( const std::string &p : line.m_parts ) job.m_paths.push_back( p.empty() ? "" : dir + p + ".ogg" );
    job.m_speaker = line.m_speaker;
    job.m_delay = line.m_delay;
    job.m_maxWait = line.m_maxWait;
    job.m_droppable = line.m_droppable;
    job.m_serial = line.m_serial;
    ++m_impl->m_lines;
    {
        std::lock_guard<std::mutex> g( m_impl->m_jobLock );
        m_impl->m_jobs.push_back( std::move( job ) );
    }
    m_impl->m_jobWake.notify_one();
    return true;
}

bool Soundtrack::speaking() const
{
    return pending() > 0;
}

unsigned Soundtrack::speakingSerial() const
{
    return m_started ? m_impl->m_nowSerial.load() : 0u;
}

double Soundtrack::musicSeconds( const std::string &cue ) const
{
    if ( !m_started || cue.empty() || m_impl->m_loopHash.load( std::memory_order_relaxed ) != std::hash<std::string>{}( cue ) ) return -1.0;
    return m_impl->m_loopSec.load( std::memory_order_relaxed );
}

int Soundtrack::pending() const
{
    return m_started ? std::max( 0, m_impl->m_lines.load() ) : 0;
}

float Soundtrack::quietFor() const
{
    if ( !m_started ) return 1e6f;
    if ( speaking() ) return 0.0f;
    return static_cast<float>( m_impl->m_clock - m_impl->m_voiceEnd );
}

void Soundtrack::duck( float seconds )
{
    if ( m_started ) m_impl->m_duck = seconds;
}

void Soundtrack::setIntensity( float level )
{
    if ( m_started ) m_impl->m_intensity = std::clamp( level, 0.0f, 1.0f );
}

void Soundtrack::setLevels( float master, float music, float voice )
{
    if ( !m_started ) return;
    m_impl->m_master = std::clamp( master, 0.0f, 1.0f );
    m_impl->m_musicLevel = std::clamp( music, 0.0f, 1.0f );
    m_impl->m_voiceLevel = std::clamp( voice, 0.0f, 1.0f );
}

void Soundtrack::update()
{
    if ( !m_started ) return;
    std::vector<ClipP> done;
    {
        std::lock_guard<std::mutex> g( m_impl->m_lock );
        done.swap( m_impl->m_trash );
    }
}

void Soundtrack::mix( float *out, unsigned frames )
{
    if ( !m_started )
    {
        std::fill( out, out + 2 * frames, 0.0f );
        return;
    }
    m_impl->mix( out, frames );
}

void Soundtrack::settle()
{
    if ( !m_started ) return;
    std::unique_lock<std::mutex> g( m_impl->m_jobLock );
    m_impl->m_idleWake.wait( g, [this] { return m_impl->m_jobs.empty() && !m_impl->m_working; } );
}

bool Soundtrack::hasVoice( const std::string &key )
{
    const std::string path = assetsDir() + "/voice/" + ( language() == LangE::EN ? "en/" : "de/" ) + key + ".ogg";
    return FileExists( path.c_str() );
}

bool Soundtrack::hasMusic( const std::string &cue )
{
    return FileExists( ( assetsDir() + "/music/" + cue + ".ogg" ).c_str() );
}

int Soundtrack::rate()
{
    return MixRate;
}

Soundtrack &soundtrack()
{
    static Soundtrack b;
    return b;
}

}   // namespace coldgold
