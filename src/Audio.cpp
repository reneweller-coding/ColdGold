/**
 * @file Audio.cpp
 * @brief The synthesised sound, mixed in the audio thread (stereo, 44.1 kHz).
 *
 * The mix is kept quiet on purpose: the crowd talks under everything, the air only roars in the flight, the cheer
 * and the applause are the loudest things, and a soft limiter catches the peaks.
 *
 * @author Rene Weller
 */
#include "Audio.h"
#include "Rumble.h"

#include <raylib.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace coldgold
{

namespace
{

constexpr int   Rate = 44100;              ///< samples per second
constexpr float TwoPi = 6.28318530718f;    ///< 2 pi
constexpr int   Voices = 18;               ///< voices of the crowd
constexpr int   Claps = 40;                ///< claps that can sound at once
constexpr int   Bells = 6;                 ///< cowbells that can ring at once
constexpr int   Block = 32;                ///< samples per control step

/** @brief What the game asks for; the audio thread reads it. */
struct ParamsS
{
    std::atomic<float> m_wind{ 0.0f };          ///< air 0..1
    std::atomic<float> m_windBright{ 0.0f };    ///< its pitch 0..1
    std::atomic<float> m_skis{ 0.0f };          ///< skis 0..1
    std::atomic<float> m_ice{ 0.0f };           ///< ice track (1) or snow (0)
    std::atomic<float> m_murmur{ 0.0f };        ///< crowd talking
    std::atomic<float> m_cheer{ 0.0f };         ///< crowd cheering
    std::atomic<float> m_volume{ 0.8f };        ///< master
    std::atomic<int>   m_beeps{ 0 };            ///< requested short beeps (a counter)
    std::atomic<int>   m_goBeeps{ 0 };          ///< requested go beeps
    std::atomic<int>   m_thumps{ 0 };           ///< requested landings
    std::atomic<float> m_thumpStrength{ 0.0f }; ///< the last landing's strength
    std::atomic<float> m_bells{ 0.0f };         ///< seconds of cowbells asked for
    std::atomic<float> m_stone{ 0.0f };         ///< a curling stone rolling 0..1
    std::atomic<float> m_sweep{ 0.0f };         ///< brooms on the ice 0..1
    std::atomic<int>   m_clacks{ 0 };           ///< requested stone hits
    std::atomic<float> m_clackStrength{ 0.0f }; ///< the last hit's strength
    std::atomic<float> m_music{ 0.0f };         ///< the title music 0..1
    std::atomic<int>   m_fanfares{ 0 };         ///< requested fanfares (a counter)
    std::atomic<int>   m_fanfareKind{ 0 };      ///< the last one's kind (0 a record, 1 a win, 2 a photo finish)
    std::atomic<int>   m_scrapes{ 0 };          ///< requested blade scrapes (a counter)
    std::atomic<float> m_scrapeStrength{ 0.0f };///< the last one's strength
    std::atomic<float> m_scrapePan{ 0.0f };     ///< ... its side (-1 left .. 1 right)
    std::atomic<int>   m_swishes{ 0 };          ///< requested swishes (something streaming past)
    std::atomic<float> m_swishStrength{ 0.0f }; ///< the last one's strength
    std::atomic<float> m_swishPan{ 0.0f };      ///< ... its side
};

ParamsS g_params;   ///< shared with the audio thread

/** @brief A state variable filter (topology preserving, after Andrew Simper): band and low pass at once. */
struct SvfS
{
    float m_ic1 = 0.0f, m_ic2 = 0.0f;              ///< state
    float m_a1 = 0.0f, m_a2 = 0.0f, m_a3 = 0.0f;   ///< coefficients
    float m_low = 0.0f;                            ///< the last low-pass output

    /**
     * @brief Sets the filter.
     * @param[in] fc  centre / cut-off (Hz)
     * @param[in] q   quality
     */
    void set( float fc, float q )
    {
        fc = std::fmin( std::fmax( fc, 20.0f ), Rate * 0.45f );
        const float g = std::tan( 3.14159265f * fc / Rate );
        const float k = 1.0f / q;
        m_a1 = 1.0f / ( 1.0f + g * ( g + k ) );
        m_a2 = g * m_a1;
        m_a3 = g * m_a2;
    }

    /**
     * @brief Filters a sample.
     * @param[in] v0  input
     * @return the band-pass output (the low-pass one is in m_low)
     */
    float run( float v0 )
    {
        const float v3 = v0 - m_ic2;
        const float v1 = m_a1 * m_ic1 + m_a2 * v3;
        const float v2 = m_ic2 + m_a2 * m_ic1 + m_a3 * v3;
        m_ic1 = 2.0f * v1 - m_ic1;
        m_ic2 = 2.0f * v2 - m_ic2;
        m_low = v2;
        return v1;
    }
};

/** @brief Pink noise from white (Paul Kellet's filter). */
struct PinkS
{
    float m_b[7] = {};   ///< state

    /**
     * @brief The next sample.
     * @param[in] w  white noise -1..1
     * @return pink noise, about -1..1
     */
    float run( float w )
    {
        m_b[0] = 0.99886f * m_b[0] + w * 0.0555179f;
        m_b[1] = 0.99332f * m_b[1] + w * 0.0750759f;
        m_b[2] = 0.96900f * m_b[2] + w * 0.1538520f;
        m_b[3] = 0.86650f * m_b[3] + w * 0.3104856f;
        m_b[4] = 0.55000f * m_b[4] + w * 0.5329522f;
        m_b[5] = -0.7616f * m_b[5] - w * 0.0168980f;
        const float out = m_b[0] + m_b[1] + m_b[2] + m_b[3] + m_b[4] + m_b[5] + m_b[6] + w * 0.5362f;
        m_b[6] = w * 0.115926f;
        return out * 0.11f;
    }
};

/** @brief One voice of the crowd: a buzzing source through two vowel formants, speaking in syllables. */
struct VoiceS
{
    float m_phase = 0.0f;       ///< source phase
    float m_f0 = 150.0f;        ///< pitch now
    float m_base = 150.0f;      ///< the voice's own pitch
    float m_vib = 0.0f;         ///< vibrato phase
    SvfS  m_f1, m_f2;           ///< formants
    float m_form1 = 500.0f;     ///< first formant now (Hz)
    float m_form2 = 1500.0f;    ///< second formant now (Hz)
    float m_want1 = 500.0f;     ///< first formant target
    float m_want2 = 1500.0f;    ///< second formant target
    float m_pitchWant = 150.0f; ///< pitch target
    float m_amp = 0.0f;         ///< envelope
    float m_ampWant = 0.0f;     ///< its target
    float m_timer = 0.0f;       ///< seconds left in the syllable
    float m_left = 0.7f;        ///< pan gains
    float m_right = 0.7f;
};

/** @brief One clap of the applause. */
struct ClapS
{
    float m_amp = 0.0f;      ///< envelope
    float m_decay = 0.99f;   ///< per sample
    SvfS  m_band;            ///< its colour
    float m_left = 0.7f;     ///< pan gains
    float m_right = 0.7f;
};

/** @brief A struck cowbell. */
struct BellS
{
    float m_freq = 0.0f;   ///< pitch
    float m_p1 = 0.0f;     ///< partial phases
    float m_p2 = 0.0f;
    float m_amp = 0.0f;    ///< envelope
    float m_left = 0.7f;   ///< pan gains
    float m_right = 0.7f;
};

/** @brief A note of the music: a bell (the tune), a pad (the chords), a plucked bass or a brass voice (fanfares). */
struct ToneS
{
    int   m_kind = 0;        ///< 0 bell, 1 pad, 2 bass, 3 brass
    float m_freq = 0.0f;     ///< pitch (Hz)
    float m_phase = 0.0f;    ///< oscillator phase (cycles)
    float m_phase2 = 0.0f;   ///< a slightly detuned second oscillator
    float m_age = -1.0f;     ///< seconds since it began (below 0: silent)
    float m_len = 0.0f;      ///< how long it is held (s)
    float m_gain = 0.0f;     ///< loudness
    float m_lp = 0.0f;       ///< low-pass state
    bool  m_song = true;     ///< part of the title music (else a fanfare)
};

/** @brief A note of a fanfare, in its own time. */
struct FanfareNoteS
{
    float m_at;     ///< seconds from its start
    int   m_midi;   ///< pitch
    float m_len;    ///< held (s)
    float m_gain;   ///< loudness
};

/**
 * @param[in] midi  a MIDI note number
 * @return its frequency (Hz)
 */
float midiHz( int midi )
{
    return 440.0f * std::pow( 2.0f, static_cast<float>( midi - 69 ) / 12.0f );
}

// The title music: a calm tune in E minor, 84 beats a minute, eight eighths a bar, sixteen bars looped. The chords
// change once a bar (E minor, C, G, D ...); -1 is a rest (the bell rings on).
constexpr float SongEighth = 60.0f / 84.0f / 2.0f;   ///< seconds of an eighth
constexpr int   SongBars = 16;                        ///< bars until it repeats
const int SongTune[SongBars][8] = {
    { 71, -1, 76, -1, 79, 78, 76, -1 }, { 76, -1, 79, -1, 84, -1, 83, 81 }, { 83, -1, -1, -1, 74, -1, 79, -1 },
    { 78, -1, 81, -1, 78, 76, 74, -1 }, { 76, -1, 83, -1, 81, 79, 78, -1 }, { 79, -1, 76, -1, 72, -1, 76, 79 },
    { 81, -1, 84, -1, 83, 81, 79, -1 }, { 78, -1, -1, -1, 75, -1, -1, -1 }, { 79, -1, -1, 76, 79, -1, 84, -1 },
    { 83, -1, 81, 79, 74, -1, -1, -1 }, { 81, -1, -1, 78, 81, -1, 86, -1 }, { 83, -1, -1, -1, 79, -1, 76, -1 },
    { 88, -1, 86, -1, 84, -1, 83, -1 }, { 86, -1, 83, -1, 79, -1, 83, -1 }, { 84, -1, 83, 81, 76, -1, 81, -1 },
    { 83, -1, -1, -1, -1, -1, -1, -1 } };
/// The chord of each bar: three notes for the pad and the bass's root.
const int SongChords[SongBars][4] = {
    { 52, 55, 59, 40 }, { 48, 52, 55, 36 }, { 50, 55, 59, 43 }, { 50, 54, 57, 38 }, { 52, 55, 59, 40 },
    { 48, 52, 55, 36 }, { 48, 52, 57, 45 }, { 51, 54, 59, 47 }, { 48, 52, 55, 36 }, { 50, 55, 59, 43 },
    { 50, 54, 57, 38 }, { 52, 55, 59, 40 }, { 48, 52, 55, 36 }, { 50, 55, 59, 43 }, { 48, 52, 57, 45 },
    { 51, 54, 59, 47 } };

/// A record: a rising call and a held major chord.
const std::vector<FanfareNoteS> RecordFanfare = {
    { 0.00f, 67, 0.14f, 1.0f }, { 0.15f, 72, 0.14f, 1.0f }, { 0.30f, 76, 0.14f, 1.0f }, { 0.45f, 79, 1.20f, 1.0f },
    { 0.45f, 72, 1.20f, 0.7f }, { 0.45f, 64, 1.20f, 0.7f }, { 0.45f, 48, 1.20f, 0.8f } };
/// A win: three calls, then the chord, a step down and home again.
const std::vector<FanfareNoteS> WinFanfare = {
    { 0.00f, 72, 0.12f, 1.0f }, { 0.14f, 72, 0.12f, 1.0f }, { 0.28f, 72, 0.12f, 1.0f }, { 0.42f, 79, 0.60f, 1.0f },
    { 0.42f, 76, 0.60f, 0.7f }, { 0.42f, 48, 0.60f, 0.8f }, { 1.05f, 77, 0.30f, 1.0f }, { 1.05f, 72, 0.30f, 0.7f },
    { 1.05f, 53, 0.30f, 0.8f }, { 1.38f, 79, 0.30f, 1.0f }, { 1.38f, 74, 0.30f, 0.7f }, { 1.38f, 55, 0.30f, 0.8f },
    { 1.72f, 84, 1.40f, 1.0f }, { 1.72f, 79, 1.40f, 0.7f }, { 1.72f, 76, 1.40f, 0.7f }, { 1.72f, 48, 1.40f, 0.9f } };

/// A photo finish: a tense stab on a minor chord, a step up, and a held, unresolved fifth.
const std::vector<FanfareNoteS> PhotoSting = {
    { 0.00f, 62, 0.30f, 1.0f }, { 0.00f, 65, 0.30f, 0.7f }, { 0.00f, 50, 0.30f, 0.9f }, { 0.36f, 63, 0.30f, 1.0f },
    { 0.36f, 66, 0.30f, 0.7f }, { 0.36f, 51, 0.30f, 0.9f }, { 0.78f, 69, 1.10f, 1.0f }, { 0.78f, 62, 1.10f, 0.7f },
    { 0.78f, 45, 1.10f, 0.9f } };

/** @brief The synthesiser (audio thread only). */
struct SynthS
{
    uint32_t m_seed = 22222u;
    float    m_wind = 0, m_bright = 0, m_skis = 0, m_ice = 0, m_murmur = 0, m_cheer = 0, m_volume = 0.8f;
    PinkS    m_pinkL, m_pinkR, m_pinkC, m_pinkD;
    SvfS     m_windL, m_windR, m_buffet, m_hiss, m_snow, m_rumble, m_bedL, m_bedR, m_crowdLpL, m_crowdLpR, m_thumpLp;
    float    m_gust = 1.0f, m_gustWant = 1.0f, m_gustTimer = 0.0f;
    float    m_clickTimer = 0.0f, m_clickAmp = 0.0f, m_clickPhase = 0.0f;
    VoiceS   m_voices[Voices];
    ClapS    m_claps[Claps];
    int      m_nextClap = 0;
    BellS    m_bells[Bells];
    int      m_nextBell = 0;
    float    m_bellLeft = 0.0f, m_bellTimer = 0.0f;
    float    m_beepPhase = 0.0f, m_beepAmp = 0.0f, m_beepFreq = 880.0f, m_beepLeft = 0.0f;
    float    m_thumpPhase = 0.0f, m_thumpAmp = 0.0f, m_thumpNoise = 0.0f;
    float    m_stone = 0.0f, m_sweep = 0.0f, m_sweepPhase = 0.0f, m_stoneFlutter = 0.0f;
    float    m_clackAmp = 0.0f, m_clackPhase = 0.0f;
    SvfS     m_stoneLp, m_sweepBp, m_clackBp, m_scrapeBp, m_scrapeLp, m_swishBp;
    float    m_scrapeAmp = 0.0f, m_scrapeAge = 0.0f, m_scrapeL = 0.7f, m_scrapeR = 0.7f;   ///< a blade's scrape
    float    m_swishAmp = 0.0f, m_swishAge = 0.0f, m_swishL = 0.7f, m_swishR = 0.7f;       ///< a swish
    int      m_scrapesSeen = 0, m_swishesSeen = 0;
    int      m_beepsSeen = 0, m_goSeen = 0, m_thumpsSeen = 0, m_clacksSeen = 0, m_fanfaresSeen = 0;
    ToneS    m_tones[24];
    int      m_nextTone = 0;
    float    m_musicGain = 0.0f;   ///< the title music's fade
    float    m_songT = 0.0f;       ///< where the title music is (s)
    int      m_songStep = -1;      ///< its last eighth played
    float    m_fanfareT = -1.0f;   ///< where a fanfare is (s; below 0: none)
    size_t   m_fanfareNext = 0;    ///< its next note
    const std::vector<FanfareNoteS> *m_fanfare = nullptr;   ///< which
    int      m_count = 0;
    bool     m_ready = false;

    /** @return white noise -1..1 */
    float noise()
    {
        m_seed ^= m_seed << 13;
        m_seed ^= m_seed >> 17;
        m_seed ^= m_seed << 5;
        return static_cast<float>( m_seed ) / 2147483648.0f - 1.0f;
    }

    /** @return 0..1 */
    float uniform() { return 0.5f * ( noise() + 1.0f ); }

    /**
     * @brief Pan gains for a place.
     * @param[in]  pan    -1 left .. 1 right
     * @param[out] left   gain
     * @param[out] right  gain
     */
    static void panned( float pan, float &left, float &right )
    {
        const float a = ( pan + 1.0f ) * 0.25f * 3.14159265f;
        left = std::cos( a );
        right = std::sin( a );
    }

    /** @brief First use: the filters that do not move, the voices' own pitches. */
    void setup()
    {
        m_hiss.set( 3800.0f, 1.4f );
        m_snow.set( 1300.0f, 0.7f );
        m_rumble.set( 90.0f, 0.7f );
        m_buffet.set( 140.0f, 0.7f );
        m_bedL.set( 650.0f, 0.5f );
        m_bedR.set( 720.0f, 0.5f );
        m_crowdLpL.set( 2600.0f, 0.7f );
        m_crowdLpR.set( 2600.0f, 0.7f );
        m_thumpLp.set( 500.0f, 0.7f );
        m_stoneLp.set( 170.0f, 0.9f );
        m_sweepBp.set( 2600.0f, 0.9f );
        m_clackBp.set( 2400.0f, 3.0f );
        m_scrapeLp.set( 5200.0f, 0.7f );
        for ( int i = 0; i < Voices; ++i )
        {
            VoiceS &v = m_voices[i];
            // Men and women, low and high.
            v.m_base = i % 3 == 0 ? 190.0f + 60.0f * uniform() : 100.0f + 50.0f * uniform();
            v.m_f0 = v.m_pitchWant = v.m_base;
            v.m_phase = uniform();
            v.m_vib = uniform();
            v.m_timer = 0.3f * uniform();
            panned( -0.9f + 1.8f * uniform(), v.m_left, v.m_right );
            v.m_f1.set( v.m_form1, 6.0f );
            v.m_f2.set( v.m_form2, 8.0f );
        }
        m_ready = true;
    }

    /**
     * @brief A voice begins its next syllable: talk, a pause, or a long cheering vowel.
     * @param[in,out] v  the voice
     */
    void syllable( VoiceS &v )
    {
        // Vowels by their two formants: a, e, i, o, u.
        static const float vowels[5][2] = {
            { 780.0f, 1250.0f }, { 520.0f, 1850.0f }, { 320.0f, 2250.0f }, { 520.0f, 900.0f }, { 360.0f, 800.0f } };
        const bool cheering = uniform() < m_cheer * 0.95f;
        int        k = static_cast<int>( uniform() * 4.999f );
        if ( cheering )
        {
            // "Aaah", "ooh", "hey": long, loud, high.
            k = uniform() < 0.5f ? 0 : ( uniform() < 0.6f ? 3 : 1 );
            v.m_timer = 0.4f + 1.0f * uniform();
            v.m_ampWant = 0.6f + 0.4f * uniform();
            v.m_pitchWant = v.m_base * ( 1.45f + 0.45f * uniform() );
        }
        else
        {
            v.m_timer = 0.07f + 0.22f * uniform();
            v.m_ampWant = uniform() < 0.32f ? 0.0f : 0.3f + 0.6f * uniform();
            v.m_pitchWant = v.m_base * ( 0.9f + 0.25f * uniform() );
        }
        v.m_want1 = vowels[k][0] * ( 0.92f + 0.16f * uniform() );
        v.m_want2 = vowels[k][1] * ( 0.92f + 0.16f * uniform() );
    }

    /** @brief The control step: parameters, filters, syllables. */
    /**
     * @brief Starts a note.
     * @param[in] kind  0 bell, 1 pad, 2 bass, 3 brass
     * @param[in] midi  pitch
     * @param[in] len   held (s)
     * @param[in] gain  loudness
     * @param[in] song  part of the title music (it fades with it)
     */
    void tone( int kind, int midi, float len, float gain, bool song )
    {
        ToneS &t = m_tones[m_nextTone];
        m_nextTone = ( m_nextTone + 1 ) % 24;
        t = ToneS{};
        t.m_kind = kind;
        t.m_freq = midiHz( midi );
        t.m_age = 0.0f;
        t.m_len = len;
        t.m_gain = gain;
        t.m_song = song;
        t.m_phase = uniform();
        t.m_phase2 = uniform();
    }

    /**
     * @brief The music's sequencer, once a control step: the title tune when asked for, a fanfare when one is.
     * @param[in] dt  seconds of the step
     */
    void music( float dt )
    {
        const int fanfares = g_params.m_fanfares;
        if ( fanfares != m_fanfaresSeen )
        {
            m_fanfaresSeen = fanfares;
            m_fanfare = g_params.m_fanfareKind == 1 ? &WinFanfare : g_params.m_fanfareKind == 2 ? &PhotoSting : &RecordFanfare;
            m_fanfareT = 0.0f;
            m_fanfareNext = 0;
        }
        if ( m_fanfare && m_fanfareT >= 0.0f )
        {
            m_fanfareT += dt;
            while ( m_fanfareNext < m_fanfare->size() && ( *m_fanfare )[m_fanfareNext].m_at <= m_fanfareT )
            {
                const FanfareNoteS &n = ( *m_fanfare )[m_fanfareNext++];
                tone( 3, n.m_midi, n.m_len, 0.10f * n.m_gain, false );
            }
            if ( m_fanfareNext >= m_fanfare->size() && m_fanfareT > 4.0f ) m_fanfareT = -1.0f;
        }
        // The title music fades in and out; under a fanfare it steps back.
        const float want = g_params.m_music * ( m_fanfareT >= 0.0f ? 0.3f : 1.0f );
        m_musicGain += ( want - m_musicGain ) * ( 1.0f - std::exp( -dt / ( want > m_musicGain ? 1.2f : 0.5f ) ) );
        if ( g_params.m_music < 0.01f && m_musicGain < 0.003f )
        {
            m_songT = 0.0f;   // from the beginning next time
            m_songStep = -1;
            return;
        }
        m_songT += dt;
        const int step = static_cast<int>( m_songT / SongEighth ) % ( SongBars * 8 );
        if ( step == m_songStep ) return;
        m_songStep = step;
        const int bar = step / 8, at = step % 8;
        const int note = SongTune[bar][at];
        if ( note >= 0 ) tone( 0, note, 1.2f, 0.065f, true );
        if ( at == 0 )
            for ( int k = 0; k < 3; ++k ) tone( 1, SongChords[bar][k], 8.0f * SongEighth, 0.020f, true );
        if ( at == 0 || at == 4 ) tone( 2, SongChords[bar][3], 3.0f * SongEighth, 0.075f, true );
    }

    /**
     * @param[in] dt  seconds of a sample
     * @return the music's sample (mono)
     */
    float musicSample( float dt )
    {
        float out = 0.0f;
        for ( ToneS &t : m_tones )
        {
            if ( t.m_age < 0.0f ) continue;
            t.m_age += dt;
            t.m_phase += dt * t.m_freq;
            t.m_phase -= std::floor( t.m_phase );
            float s = 0.0f, env = 0.0f;
            switch ( t.m_kind )
            {
            case 0:   // a bell: a sine with two soft overtones, struck and ringing away
                env = std::fmin( 1.0f, t.m_age / 0.004f ) * std::exp( -t.m_age / 0.55f );
                s = std::sin( TwoPi * t.m_phase ) + 0.25f * std::sin( 2.0f * TwoPi * t.m_phase ) +
                    0.08f * std::sin( 3.0f * TwoPi * t.m_phase );
                if ( t.m_age > 3.0f ) t.m_age = -1.0f;
                break;
            case 1:   // a pad: two detuned triangles, softened, slowly in and out
            {
                t.m_phase2 += dt * t.m_freq * 1.0045f;
                t.m_phase2 -= std::floor( t.m_phase2 );
                const float tri = 2.0f * std::fabs( 2.0f * t.m_phase - 1.0f ) - 1.0f;
                const float tri2 = 2.0f * std::fabs( 2.0f * t.m_phase2 - 1.0f ) - 1.0f;
                t.m_lp += ( tri + tri2 - t.m_lp ) * 0.12f;
                s = t.m_lp;
                env = std::fmin( 1.0f, t.m_age / 0.45f ) *
                      ( t.m_age < t.m_len ? 1.0f : std::exp( -( t.m_age - t.m_len ) / 0.35f ) );
                if ( t.m_age > t.m_len + 2.0f ) t.m_age = -1.0f;
                break;
            }
            case 2:   // a plucked bass
                env = std::fmin( 1.0f, t.m_age / 0.006f ) * std::exp( -t.m_age / 0.45f );
                s = std::sin( TwoPi * t.m_phase ) + 0.3f * ( 2.0f * std::fabs( 2.0f * t.m_phase - 1.0f ) - 1.0f );
                if ( t.m_age > t.m_len + 1.0f ) t.m_age = -1.0f;
                break;
            default:   // brass: two saws, their brightness following the breath
            {
                t.m_phase2 += dt * t.m_freq * 1.003f;
                t.m_phase2 -= std::floor( t.m_phase2 );
                env = std::fmin( 1.0f, t.m_age / 0.03f ) *
                      ( t.m_age < t.m_len ? 1.0f - 0.15f * std::fmin( 1.0f, t.m_age / 0.4f )
                                          : 0.85f * std::exp( -( t.m_age - t.m_len ) / 0.12f ) );
                const float saw = ( 2.0f * t.m_phase - 1.0f ) + ( 2.0f * t.m_phase2 - 1.0f );
                const float fc = 500.0f + 2600.0f * env;
                t.m_lp += ( saw - t.m_lp ) * ( 1.0f - std::exp( -TwoPi * fc * dt ) );
                s = t.m_lp;
                if ( t.m_age > t.m_len + 1.0f ) t.m_age = -1.0f;
                break;
            }
            }
            out += s * env * t.m_gain * ( t.m_song ? m_musicGain : 1.0f );
        }
        return out;
    }

    void control()
    {
        const float dt = static_cast<float>( Block ) / Rate;
        auto        ease = [dt]( float &v, float want, float tau ) { v += ( want - v ) * ( 1.0f - std::exp( -dt / tau ) ); };
        music( dt );
        ease( m_wind, g_params.m_wind, 0.08f );
        ease( m_bright, g_params.m_windBright, 0.15f );
        ease( m_skis, g_params.m_skis, 0.05f );
        ease( m_ice, g_params.m_ice, 0.1f );
        ease( m_murmur, g_params.m_murmur, 0.8f );
        ease( m_cheer, g_params.m_cheer, 0.25f );
        ease( m_volume, g_params.m_volume, 0.1f );
        ease( m_stone, g_params.m_stone, 0.12f );
        ease( m_sweep, g_params.m_sweep, 0.06f );
        const int clacks = g_params.m_clacks;
        if ( clacks != m_clacksSeen )
        {
            m_clacksSeen = clacks;
            m_clackAmp = 0.10f + 0.30f * g_params.m_clackStrength;
            m_clackPhase = 0.0f;
        }

        const int scrapes = g_params.m_scrapes, swishes = g_params.m_swishes;
        if ( scrapes != m_scrapesSeen )
        {
            m_scrapesSeen = scrapes;
            m_scrapeAmp = 0.08f + 0.22f * g_params.m_scrapeStrength;
            m_scrapeAge = 0.0f;
            panned( g_params.m_scrapePan, m_scrapeL, m_scrapeR );
        }
        if ( swishes != m_swishesSeen )
        {
            m_swishesSeen = swishes;
            m_swishAmp = 0.05f + 0.22f * g_params.m_swishStrength;
            m_swishAge = 0.0f;
            panned( g_params.m_swishPan, m_swishL, m_swishR );
        }
        m_gustTimer -= dt;
        if ( m_gustTimer <= 0.0f )
        {
            m_gustTimer = 0.2f + 0.5f * uniform();
            m_gustWant = 0.75f + 0.5f * uniform();
        }
        ease( m_gust, m_gustWant, 0.25f );
        const float fc = 260.0f + 1500.0f * m_bright * m_bright;
        m_windL.set( fc, 0.8f );
        m_windR.set( fc * 1.08f, 0.8f );

        for ( VoiceS &v : m_voices )
        {
            v.m_timer -= dt;
            if ( v.m_timer <= 0.0f ) syllable( v );
            ease( v.m_form1, v.m_want1, 0.03f );
            ease( v.m_form2, v.m_want2, 0.03f );
            ease( v.m_f0, v.m_pitchWant, 0.06f );
            v.m_f1.set( v.m_form1, 5.0f );
            v.m_f2.set( v.m_form2, 7.0f );
        }

        const int beeps = g_params.m_beeps, go = g_params.m_goBeeps, thumps = g_params.m_thumps;
        if ( beeps != m_beepsSeen )
        {
            m_beepsSeen = beeps;
            m_beepFreq = 880.0f;
            m_beepLeft = 0.14f;
        }
        if ( go != m_goSeen )
        {
            m_goSeen = go;
            m_beepFreq = 1320.0f;
            m_beepLeft = 0.5f;
        }
        if ( thumps != m_thumpsSeen )
        {
            m_thumpsSeen = thumps;
            m_thumpAmp = 0.15f + 0.25f * g_params.m_thumpStrength;
            m_thumpNoise = m_thumpAmp;
            m_thumpPhase = 0.0f;
        }
        const float bells = g_params.m_bells.exchange( 0.0f );
        if ( bells > 0.0f ) m_bellLeft = std::fmax( m_bellLeft, bells );
    }

    /**
     * @brief One stereo sample.
     * @param[out] outL  left
     * @param[out] outR  right
     */
    void sample( float &outL, float &outR )
    {
        if ( m_count++ % Block == 0 ) control();
        const float dt = 1.0f / Rate;
        const float n = noise(), n2 = noise();
        float       L = 0.0f, R = 0.0f;

        // The air: band-passed pink noise in two slightly different bands, a low buffeting when it is strong.
        const float air = m_wind * m_wind * m_gust;
        if ( air > 1e-5f )
        {
            const float wl = m_windL.run( m_pinkL.run( n ) );
            const float wr = m_windR.run( m_pinkR.run( n2 ) );
            m_buffet.run( n );
            const float buffet = m_buffet.m_low * 3.9f * m_wind * m_wind * m_wind;
            L += ( wl * 3.9f + buffet ) * air;
            R += ( wr * 3.9f + buffet ) * air;
        }

        // The skis: a soft hiss in the ice track with its joints, a shush on the snow, a low rumble under both.
        if ( m_skis > 1e-4f )
        {
            const float hiss = m_hiss.run( n ) * ( 0.16f * m_ice );
            const float shush = m_snow.run( m_pinkC.run( n2 ) ) * ( 1.1f * ( 1.0f - m_ice ) );
            m_rumble.run( n2 );
            const float rumble = m_rumble.m_low * 1.9f;
            float       click = 0.0f;
            if ( m_ice > 0.5f )
            {
                m_clickTimer -= dt;
                if ( m_clickTimer <= 0.0f )
                {
                    m_clickTimer = 1.0f / ( 2.0f + 16.0f * m_skis );
                    m_clickAmp = 0.12f * ( 0.4f + 0.6f * uniform() );
                    m_clickPhase = 0.0f;
                }
                m_clickPhase += dt;
                click = std::sin( TwoPi * 1600.0f * m_clickPhase ) * m_clickAmp * std::exp( -m_clickPhase / 0.004f );
            }
            const float s = ( hiss + shush + rumble + click ) * m_skis;
            L += s;
            R += s;
        }

        // The crowd: the voices, a bed of murmur under them, all a little muffled by the distance.
        const float talk = m_murmur * 0.33f + m_cheer * 0.20f;
        if ( talk > 1e-5f )
        {
            float cl = 0.0f, cr = 0.0f;
            const float gain = talk / std::sqrt( static_cast<float>( Voices ) );
            for ( VoiceS &v : m_voices )
            {
                v.m_amp += ( v.m_ampWant - v.m_amp ) * 0.003f;
                if ( v.m_amp < 1e-4f && v.m_ampWant <= 0.0f ) continue;
                v.m_vib += 5.3f * dt;
                const float f = v.m_f0 * ( 1.0f + 0.012f * std::sin( TwoPi * v.m_vib ) );
                v.m_phase += f * dt;
                v.m_phase -= std::floor( v.m_phase );
                const float source = ( 2.0f * v.m_phase - 1.0f ) * 0.7f + n * 0.25f;
                const float voice = ( v.m_f1.run( source ) + 0.6f * v.m_f2.run( source ) ) * v.m_amp * gain;
                cl += voice * v.m_left;
                cr += voice * v.m_right;
            }
            const float bed = ( m_murmur * 0.14f + m_cheer * 0.12f );
            cl += m_bedL.run( m_pinkD.run( n ) ) * bed;
            cr += m_bedR.run( m_pinkD.run( n2 ) ) * bed;
            m_crowdLpL.run( cl );
            m_crowdLpR.run( cr );
            L += m_crowdLpL.m_low;
            R += m_crowdLpR.m_low;
        }

        // Applause: many single claps, more the louder they cheer.
        if ( m_cheer > 0.05f && uniform() < m_cheer * m_cheer * 260.0f * dt )
        {
            ClapS &c = m_claps[m_nextClap];
            m_nextClap = ( m_nextClap + 1 ) % Claps;
            c.m_amp = ( 0.20f + 0.24f * uniform() ) * m_cheer;
            c.m_decay = std::exp( -1.0f / ( ( 0.006f + 0.008f * uniform() ) * Rate ) );
            c.m_band.set( 900.0f + 1500.0f * uniform(), 1.1f );
            panned( -0.9f + 1.8f * uniform(), c.m_left, c.m_right );
        }
        for ( ClapS &c : m_claps )
        {
            if ( c.m_amp < 1e-4f ) continue;
            const float s = c.m_band.run( n ) * c.m_amp;
            c.m_amp *= c.m_decay;
            L += s * c.m_left;
            R += s * c.m_right;
        }

        // Cowbells: strikes here and there while they ring.
        if ( m_bellLeft > 0.0f )
        {
            m_bellLeft -= dt;
            m_bellTimer -= dt;
            if ( m_bellTimer <= 0.0f )
            {
                m_bellTimer = 0.05f + 0.16f * uniform();
                BellS &b = m_bells[m_nextBell];
                m_nextBell = ( m_nextBell + 1 ) % Bells;
                b.m_freq = 540.0f + 220.0f * uniform();
                b.m_amp = 0.015f + 0.025f * uniform();
                panned( -0.8f + 1.6f * uniform(), b.m_left, b.m_right );
            }
        }
        for ( BellS &b : m_bells )
        {
            if ( b.m_amp < 1e-5f ) continue;
            b.m_p1 += dt * b.m_freq;
            b.m_p2 += dt * b.m_freq * 1.44f;
            const float s = ( std::sin( TwoPi * b.m_p1 ) + 0.8f * std::sin( TwoPi * b.m_p2 ) +
                              0.3f * std::sin( TwoPi * b.m_p1 * 2.76f ) ) *
                            b.m_amp;
            b.m_amp *= std::exp( -dt / 0.25f );
            L += s * b.m_left;
            R += s * b.m_right;
        }

        // The start signal.
        if ( m_beepLeft > 0.0f || m_beepAmp > 1e-4f )
        {
            m_beepLeft -= dt;
            m_beepAmp += ( ( m_beepLeft > 0.01f ? 0.09f : 0.0f ) - m_beepAmp ) * 0.004f;
            m_beepPhase += dt * m_beepFreq;
            const float s = std::sin( TwoPi * m_beepPhase ) * m_beepAmp;
            L += s;
            R += s;
        }

        // The landing: a low thud and the snow.
        if ( m_thumpAmp > 1e-4f )
        {
            m_thumpPhase += dt * 55.0f;
            m_thumpLp.run( n );
            const float s = std::sin( TwoPi * m_thumpPhase ) * m_thumpAmp + m_thumpLp.m_low * m_thumpNoise * 1.2f;
            m_thumpAmp *= std::exp( -dt / 0.16f );
            m_thumpNoise *= std::exp( -dt / 0.25f );
            L += s;
            R += s;
        }

        // Curling: the granite's low rumble over the pebbled ice (it flutters a little), the brooms' strokes, the hit of
        // stone on stone.
        if ( m_stone > 1e-4f )
        {
            m_stoneFlutter += dt * ( 7.0f + 9.0f * m_stone );
            m_stoneLp.run( n );
            const float s = m_stoneLp.m_low * 2.6f * m_stone * ( 0.8f + 0.2f * std::sin( TwoPi * m_stoneFlutter ) );
            L += s;
            R += s;
        }
        if ( m_sweep > 1e-4f )
        {
            m_sweepPhase += dt * 4.2f;
            const float stroke = 0.35f + 0.65f * std::fabs( std::sin( 3.14159265f * m_sweepPhase ) );
            const float s = m_sweepBp.run( n2 ) * 0.55f * m_sweep * stroke;
            L += s * 0.8f;
            R += s;
        }
        if ( m_clackAmp > 1e-4f )
        {
            m_clackPhase += dt;
            const float knock = ( std::sin( TwoPi * 1150.0f * m_clackPhase ) + 0.6f * std::sin( TwoPi * 2730.0f * m_clackPhase ) ) *
                                    std::exp( -m_clackPhase / 0.03f ) +
                                m_clackBp.run( n ) * 1.5f * std::exp( -m_clackPhase / 0.006f );
            const float s = knock * m_clackAmp;
            m_clackAmp *= m_clackPhase > 0.25f ? 0.0f : 1.0f;
            L += s;
            R += s;
        }

        // A skate's push: the blade rasping over the ice, a bright scrape dropping in pitch over a fifth of a second.
        if ( m_scrapeAmp > 1e-4f )
        {
            m_scrapeAge += dt;
            m_scrapeBp.set( 4200.0f * std::exp( -m_scrapeAge / 0.12f ) + 1100.0f, 1.6f );
            const float grain = 0.6f + 0.4f * std::sin( TwoPi * 90.0f * m_scrapeAge );
            const float s = m_scrapeBp.run( n ) * m_scrapeAmp * grain * std::fmin( 1.0f, m_scrapeAge / 0.01f );
            m_scrapeAmp *= std::exp( -dt / 0.07f );
            L += s * m_scrapeL;
            R += s * m_scrapeR;
        }
        // Something streaming past: a breath of noise rising and falling over a third of a second.
        if ( m_swishAmp > 1e-4f )
        {
            m_swishAge += dt;
            const float shape = std::sin( 3.14159265f * std::fmin( 1.0f, m_swishAge / 0.45f ) );
            m_swishBp.set( 500.0f + 1500.0f * shape, 0.7f );
            const float s = m_swishBp.run( n2 ) * m_swishAmp * shape;
            if ( m_swishAge > 0.45f ) m_swishAmp = 0.0f;
            L += s * m_swishL;
            R += s * m_swishR;
        }

        // The music, in the middle.
        const float m = musicSample( dt );
        L += m;
        R += m;

        // Master and a soft limiter.
        outL = std::tanh( L * m_volume * 1.2f ) * 0.85f;
        outR = std::tanh( R * m_volume * 1.2f ) * 0.85f;
    }
};

SynthS g_synth;   ///< audio thread state

/**
 * @brief Fills the stream (the audio thread).
 * @param[out] buffer  float samples, stereo interleaved
 * @param[in]  frames  how many frames
 */
void fill( void *buffer, unsigned int frames )
{
    SynthS &s = g_synth;
    if ( !s.m_ready ) s.setup();
    float *out = static_cast<float *>( buffer );
    for ( unsigned int i = 0; i < frames; ++i ) s.sample( out[2 * i], out[2 * i + 1] );
}

}   // namespace

bool Audio::init()
{
    InitAudioDevice();
    if ( !IsAudioDeviceReady() ) return false;
    SetAudioStreamBufferSizeDefault( 1024 );
    AudioStream stream = LoadAudioStream( Rate, 32, 2 );
    SetAudioStreamCallback( stream, fill );
    PlayAudioStream( stream );
    m_ready = true;
    return true;
}

void Audio::shutdown()
{
    if ( !m_ready ) return;
    CloseAudioDevice();
    m_ready = false;
}

void Audio::setWind( float amount, float brightness )
{
    g_params.m_wind = amount;
    g_params.m_windBright = brightness;
}

void Audio::setSkis( float amount, float ice )
{
    g_params.m_skis = amount;
    g_params.m_ice = ice;
}

void Audio::setCrowd( float murmur, float cheer )
{
    g_params.m_murmur = murmur;
    g_params.m_cheer = cheer;
}

void Audio::beep( bool go )
{
    if ( go )
        ++g_params.m_goBeeps;
    else
        ++g_params.m_beeps;
}

void Audio::thump( float strength )
{
    g_params.m_thumpStrength = strength;
    ++g_params.m_thumps;
}

void Audio::setStone( float amount )
{
    g_params.m_stone = amount;
}

void Audio::setSweep( float amount )
{
    g_params.m_sweep = amount;
}

void Audio::clack( float strength )
{
    g_params.m_clackStrength = strength;
    ++g_params.m_clacks;
}

void Audio::scrape( float strength, float pan )
{
    g_params.m_scrapeStrength = strength;
    g_params.m_scrapePan = pan;
    ++g_params.m_scrapes;
}

void Audio::swish( float strength, float pan )
{
    g_params.m_swishStrength = strength;
    g_params.m_swishPan = pan;
    ++g_params.m_swishes;
}

void Audio::cowbells( float seconds )
{
    g_params.m_bells = seconds;
}

void Audio::setMusic( bool on )
{
    g_params.m_music = on ? 1.0f : 0.0f;
}

void Audio::fanfare( bool win )
{
    g_params.m_fanfareKind = win ? 1 : 0;
    ++g_params.m_fanfares;
    haptic( win ? HapticE::WIN : HapticE::RECORD );   // the pad says it too (a no-op where the pads are off: demo, option)
}

void Audio::sting()
{
    g_params.m_fanfareKind = 2;
    ++g_params.m_fanfares;
}

bool Audio::renderMusic( const std::string &file )
{
    // The title music for 24 seconds, a record fanfare over it at 10 s, a win at 17 s; the levels second by second.
    Audio       a;
    const float length = 24.0f;
    const int   frames = static_cast<int>( length * Rate );
    std::vector<float> buf( static_cast<size_t>( frames ) * 2 );
    a.setVolume( 0.8f );
    a.setWind( 0.0f, 0.0f );
    a.setSkis( 0.0f, 0.0f );
    a.setCrowd( 0.0f, 0.0f );
    a.setMusic( true );
    int done = 0;
    while ( done < frames )
    {
        const int n = std::min( 256, frames - done );
        auto      at = [&]( float s ) { return done <= static_cast<int>( s * Rate ) && done + n > static_cast<int>( s * Rate ); };
        if ( at( 10.0f ) ) a.fanfare( false );
        if ( at( 17.0f ) ) a.fanfare( true );
        fill( buf.data() + static_cast<size_t>( done ) * 2, static_cast<unsigned>( n ) );
        done += n;
    }
    a.setMusic( false );
    std::printf( "second  rms dBFS  peak dBFS\n" );
    for ( int s = 0; s < static_cast<int>( length ); ++s )
    {
        double sum = 0.0;
        float  peak = 0.0f;
        for ( int i = s * Rate * 2; i < ( s + 1 ) * Rate * 2; ++i )
        {
            sum += static_cast<double>( buf[i] ) * buf[i];
            peak = std::fmax( peak, std::fabs( buf[i] ) );
        }
        std::printf( "%4d   %7.1f   %7.1f\n", s, 20.0 * std::log10( std::sqrt( sum / ( Rate * 2.0 ) ) + 1e-9 ),
                     20.0 * std::log10( peak + 1e-9 ) );
    }
    std::vector<short> pcm( buf.size() );
    for ( size_t i = 0; i < buf.size(); ++i )
        pcm[i] = static_cast<short>( std::fmax( -1.0f, std::fmin( 1.0f, buf[i] ) ) * 32767.0f );
    Wave w = {};
    w.frameCount = static_cast<unsigned>( frames );
    w.sampleRate = Rate;
    w.sampleSize = 16;
    w.channels = 2;
    w.data = pcm.data();
    return ExportWave( w, file.c_str() );
}

void Audio::setVolume( float v )
{
    g_params.m_volume = v;
}

bool Audio::renderTest( const std::string &file )
{
    // A jump as the game drives the sound: the menu, the gate, the inrun, the flight, the landing, the cheer.
    Audio       a;
    const float length = 22.0f;
    const int   frames = static_cast<int>( length * Rate );
    std::vector<float> buf( static_cast<size_t>( frames ) * 2 );
    a.setVolume( 0.8f );
    int done = 0;
    while ( done < frames )
    {
        const float t = static_cast<float>( done ) / Rate;
        auto        ramp = []( float t0, float t1, float t ) { return std::fmin( 1.0f, std::fmax( 0.0f, ( t - t0 ) / ( t1 - t0 ) ) ); };
        float wind = 0.03f, bright = 0.2f, skis = 0.0f, ice = 0.0f, murmur = 0.35f, cheer = 0.0f;
        if ( t < 3.0f ) murmur = 0.2f;
        if ( t >= 4.0f && t < 9.0f )
        {
            const float r = ramp( 4.0f, 9.0f, t );
            skis = 0.55f * r;
            ice = 1.0f;
            wind = 0.05f + 0.25f * r;
            bright = 0.35f;
        }
        if ( t >= 9.0f && t < 14.0f )
        {
            const float r = ramp( 9.0f, 14.0f, t );
            wind = 0.25f + 0.45f * r;
            bright = 0.5f + 0.4f * r;
            cheer = 0.8f * r * r;
        }
        if ( t >= 14.0f )
        {
            const float r = ramp( 14.0f, 20.0f, t );
            skis = 0.5f * ( 1.0f - r );
            wind = 0.05f + 0.15f * ( 1.0f - r );
            cheer = 1.0f - 0.4f * r;
        }
        a.setWind( wind, bright );
        a.setSkis( skis, ice );
        a.setCrowd( murmur, cheer );
        if ( done == static_cast<int>( 3.2f * Rate ) ) a.beep( true );
        if ( done == static_cast<int>( 14.0f * Rate ) )
        {
            a.thump( 0.6f );
            a.cowbells( 4.0f );
        }
        const int n = std::min( 256, frames - done );
        fill( buf.data() + static_cast<size_t>( done ) * 2, static_cast<unsigned>( n ) );
        done += n;
    }
    // Each source alone, held for three seconds, its level over the last two.
    {
        struct PartS
        {
            const char *m_name;
            float       m_wind, m_bright, m_skis, m_ice, m_murmur, m_cheer;
        };
        const PartS parts[] = { { "murmur 0.35", 0, 0, 0, 0, 0.35f, 0 },   { "skis ice 0.55", 0, 0, 0.55f, 1, 0, 0 },
                                { "skis snow 0.5", 0, 0, 0.5f, 0, 0, 0 },  { "wind 0.3", 0.3f, 0.35f, 0, 0, 0, 0 },
                                { "wind 0.7", 0.7f, 0.9f, 0, 0, 0, 0 },    { "cheer 1", 0, 0, 0, 0, 0.35f, 1.0f },
                                { "silence", 0, 0, 0, 0, 0, 0 } };
        std::vector<float> part( static_cast<size_t>( 3 * Rate ) * 2 );
        for ( const PartS &p : parts )
        {
            a.setWind( p.m_wind, p.m_bright );
            a.setSkis( p.m_skis, p.m_ice );
            a.setCrowd( p.m_murmur, p.m_cheer );
            fill( part.data(), static_cast<unsigned>( 3 * Rate ) );
            double sum = 0.0;
            for ( size_t i = static_cast<size_t>( Rate ) * 2; i < part.size(); ++i ) sum += static_cast<double>( part[i] ) * part[i];
            std::printf( "%-14s %7.1f dBFS\n", p.m_name, 10.0 * std::log10( sum / ( part.size() - Rate * 2.0 ) + 1e-18 ) );
        }
    }
    // The levels of the scripted jump, second by second.
    std::printf( "second  rms dBFS  peak dBFS\n" );
    for ( int s = 0; s < static_cast<int>( length ); ++s )
    {
        double sum = 0.0;
        float  peak = 0.0f;
        for ( int i = s * Rate * 2; i < ( s + 1 ) * Rate * 2; ++i )
        {
            sum += static_cast<double>( buf[i] ) * buf[i];
            peak = std::fmax( peak, std::fabs( buf[i] ) );
        }
        const double rms = std::sqrt( sum / ( Rate * 2.0 ) );
        std::printf( "%4d   %7.1f   %7.1f\n", s, 20.0 * std::log10( rms + 1e-9 ), 20.0 * std::log10( peak + 1e-9 ) );
    }
    std::vector<short> pcm( buf.size() );
    for ( size_t i = 0; i < buf.size(); ++i )
        pcm[i] = static_cast<short>( std::fmax( -1.0f, std::fmin( 1.0f, buf[i] ) ) * 32767.0f );
    Wave w = {};
    w.frameCount = static_cast<unsigned>( frames );
    w.sampleRate = Rate;
    w.sampleSize = 16;
    w.channels = 2;
    w.data = pcm.data();
    return ExportWave( w, file.c_str() );
}

}   // namespace coldgold

// The generated music and voices beside the synthesised sound (Soundtrack, Commentary): the ducking under a fanfare and
// the offline render of both together.
#include "Soundtrack.h"
#include "Commentary.h"
#include "Config.h"
#include "Lang.h"
#include "Sport.h"

#include <string>

namespace coldgold
{

int Audio::fanfares() const
{
    return g_params.m_fanfares;
}

bool Audio::renderCast( const std::string &file )
{
    // 10 ms blocks: 480 frames of the broadcast (48 kHz) and 441 of the synthesiser (44.1 kHz), which is resampled.
    constexpr int   Out = 48000, Step = 480, SynthBlock = 441;
    constexpr float Half = 100.0f;   // seconds per language
    Soundtrack &b = soundtrack();
    const bool      own = !b.ready();
    if ( own ) b.init( false );
    Commentary &c = commentary();
    c.setLogging( true );
    SettingsS s;
    Audio     a;
    a.setVolume( s.m_volume );
    const int          frames = static_cast<int>( 2.0f * Half ) * Out;
    std::vector<float> cast( static_cast<size_t>( frames ) * 2 ), synth( static_cast<size_t>( frames ) * 2 );
    std::vector<float> sb( SynthBlock * 2 );
    float              prevL = 0.0f, prevR = 0.0f;
    PodiumS            podium;   // the jump's: the player second (German) or not on it (English)
    podium.m_count = 3;
    PodiumS gold;   // the ceremony's
    gold.m_count = 3;
    const char *nations[3] = { "", "NOR", "SUI" };
    for ( int k = 0; k < 3; ++k ) gold.m_nation[k] = nations[k];
    gold.m_human[0] = 0;
    size_t logged = 0;
    for ( int done = 0; done < frames; done += Step )
    {
        const float t = static_cast<float>( done ) / Out, t1 = static_cast<float>( done + Step ) / Out;
        const bool  en = t >= Half;
        const float h = en ? t - Half : t, h1 = h + ( t1 - t );
        auto        at = [&]( float x ) { return h <= x && h1 > x; };
        if ( at( 0.0f ) ) setLanguage( en ? LangE::EN : LangE::DE );
        // The script: what the game would do at these moments.
        const SceneE scene = h < 6.0f ? SceneE::MENU : h < 16.0f ? SceneE::GAMES : h < 86.0f ? SceneE::EVENT : SceneE::CEREMONY;
        if ( at( 6.0f ) ) c.games( 0, 6, false, D_DOWNHILL, nullptr );
        if ( at( 16.0f ) ) c.enter( D_JUMP, W_DAY, 0 );
        if ( at( 21.0f ) ) c.startNumber( 11, "NOR" );
        if ( at( 25.0f ) )
        {
            c.go( GoE::LIGHT );
            a.beep( true );
        }
        if ( at( 29.0f ) ) c.react( ReactE::TAKEOFF );
        if ( at( 31.0f ) ) c.react( ReactE::AIR );
        if ( at( 33.0f ) )
        {
            a.thump( 0.7f );
            a.cowbells( 3.0f );
            c.react( ReactE::TELEMARK );
        }
        if ( at( 36.0f ) )
        {
            c.finish( en ? 121.0f : 138.5f, UnitE::METRES, en ? 9 : 1, 50, en ? BestE::NONE : BestE::HILL );
            if ( !en ) a.fanfare( false );
        }
        if ( at( 46.0f ) ) c.startNumber( 7, "" );
        if ( at( 48.0f ) )
        {
            c.go( GoE::COURSE );
            a.beep( true );
        }
        if ( at( 53.0f ) ) c.split( en ? 0.37f : -0.12f );
        if ( at( 56.0f ) ) c.react( ReactE::FAST );
        if ( at( 59.0f ) ) c.finish( en ? 115.8f : 112.34f, UnitE::TIME, en ? 12 : 3, 30, en ? BestE::NONE : BestE::TIME, en ? 2.1f : 0.08f );
        if ( at( 66.0f ) )
        {
            for ( int k = 0; k < 3; ++k ) podium.m_human[k] = !en && k == 1 ? 0 : -1;
            c.competitionOver( podium );
        }
        if ( at( 72.0f ) ) c.enter( D_EISSTOCK, W_DAY, 0 );
        if ( at( 75.0f ) )
        {
            a.clack( 0.8f );
            c.react( ReactE::ES_HIT );
        }
        if ( at( 77.5f ) ) c.end( 3, true, 2 );
        if ( at( 80.0f ) ) c.enter( D_SKICROSS, W_NIGHT, 0 );
        if ( at( 81.0f ) ) c.round( RoundE::FINAL );
        if ( at( 84.0f ) ) c.react( ReactE::OVERTAKE );
        if ( at( 86.0f ) )
        {
            a.fanfare( true );
            c.ceremony( gold );
        }
        // The synthesiser's scene: the crowd at the venues, the inrun, the flight, the downhill run.
        const bool venue = h >= 16.0f;
        float      wind = venue ? 0.03f : 0.0f, bright = 0.2f, skis = 0.0f, ice = 0.0f, cheer = 0.0f;
        if ( h >= 25.5f && h < 29.0f )
        {
            skis = 0.55f * ( h - 25.5f ) / 3.5f;
            ice = 1.0f;
            wind = 0.05f + 0.2f * ( h - 25.5f ) / 3.5f;
        }
        if ( h >= 29.0f && h < 33.0f )
        {
            wind = 0.3f + 0.4f * ( h - 29.0f ) / 4.0f;
            bright = 0.6f;
            cheer = 0.6f * ( h - 29.0f ) / 4.0f;
        }
        if ( h >= 33.0f && h < 40.0f ) cheer = 1.0f - 0.1f * ( h - 33.0f );
        if ( h >= 48.0f && h < 59.0f )
        {
            skis = 0.4f;
            wind = 0.4f;
            bright = 0.5f;
        }
        if ( h >= 59.0f && h < 64.0f ) cheer = 0.8f;
        if ( h >= 86.0f ) cheer = h < 86.6f ? 0.6f : 1.0f;
        a.setWind( wind, bright );
        a.setSkis( skis, ice );
        a.setCrowd( venue ? ( h >= 86.0f ? 0.3f : 0.35f ) : 0.0f, cheer );

        c.frame( scene, s, false, a, static_cast<float>( Step ) / Out );
        b.settle();
        b.mix( cast.data() + static_cast<size_t>( done ) * 2, Step );
        fill( sb.data(), SynthBlock );
        for ( int j = 0; j < Step; ++j )
        {
            // One sample late, so the block's last sample has its right neighbour.
            const float x = static_cast<float>( j ) * SynthBlock / Step - 1.0f;
            const int   i = static_cast<int>( std::floor( x ) );
            const float f = x - static_cast<float>( i );
            const float l0 = i < 0 ? prevL : sb[2 * i], r0 = i < 0 ? prevR : sb[2 * i + 1];
            synth[( static_cast<size_t>( done ) + j ) * 2] = l0 + ( sb[2 * ( i + 1 )] - l0 ) * f;
            synth[( static_cast<size_t>( done ) + j ) * 2 + 1] = r0 + ( sb[2 * ( i + 1 ) + 1] - r0 ) * f;
        }
        prevL = sb[2 * ( SynthBlock - 1 )];
        prevR = sb[2 * ( SynthBlock - 1 ) + 1];
        for ( ; logged < c.log().size(); ++logged ) std::printf( "%6.2f s  %s\n", t, c.log()[logged].c_str() );
    }
    c.setLogging( false );
    c.log().clear();
    b.music( "" );
    if ( own ) b.shutdown();
    // The levels second by second: the synthesiser alone, the music and voices alone, both; clipped samples.
    std::printf( "second  synth rms  cast rms  cast peak  total rms  total peak\n" );
    int clipped = 0;
    auto db = []( double v ) { return 20.0 * std::log10( v + 1e-9 ); };
    for ( int sec = 0; sec < static_cast<int>( 2.0f * Half ); ++sec )
    {
        double ss = 0.0, cs = 0.0, ts = 0.0;
        float  cp = 0.0f, tp = 0.0f;
        for ( size_t i = static_cast<size_t>( sec ) * Out * 2; i < static_cast<size_t>( sec + 1 ) * Out * 2; ++i )
        {
            const float tot = cast[i] + synth[i];
            ss += static_cast<double>( synth[i] ) * synth[i];
            cs += static_cast<double>( cast[i] ) * cast[i];
            ts += static_cast<double>( tot ) * tot;
            cp = std::fmax( cp, std::fabs( cast[i] ) );
            tp = std::fmax( tp, std::fabs( tot ) );
            if ( std::fabs( tot ) >= 0.999f ) ++clipped;
        }
        const double n = Out * 2.0;
        std::printf( "%4d   %8.1f  %8.1f  %8.1f  %9.1f  %9.1f\n", sec, db( std::sqrt( ss / n ) ), db( std::sqrt( cs / n ) ), db( cp ),
                     db( std::sqrt( ts / n ) ), db( tp ) );
    }
    std::printf( "clipped samples: %d\n", clipped );
    std::vector<short> pcm( cast.size() );
    for ( size_t i = 0; i < cast.size(); ++i )
        pcm[i] = static_cast<short>( std::fmax( -1.0f, std::fmin( 1.0f, cast[i] + synth[i] ) ) * 32767.0f );
    Wave w = {};
    w.frameCount = static_cast<unsigned>( frames );
    w.sampleRate = Out;
    w.sampleSize = 16;
    w.channels = 2;
    w.data = pcm.data();
    return ExportWave( w, file.c_str() ) && clipped == 0;
}

bool Audio::renderRace( const std::string &file )
{
    // The dynamic score of one race, as the game would drive it: calm before the start, the run building with what happens
    // in it (a fast stretch, a flight, a pass), a photo finish's stab, a record, the player's win. Same mixer, 10 ms blocks.
    constexpr int   Out = 48000, Step = 480, SynthBlock = 441;
    constexpr float Length = 60.0f;
    Soundtrack &b = soundtrack();
    const bool  own = !b.ready();
    if ( own ) b.init( false );
    Commentary &c = commentary();
    c.setLogging( true );
    SettingsS s;
    s.m_commentary = false;   // the music alone
    Audio a;
    a.setVolume( s.m_volume );
    const int          frames = static_cast<int>( Length ) * Out;
    std::vector<float> cast( static_cast<size_t>( frames ) * 2 ), synth( static_cast<size_t>( frames ) * 2 );
    std::vector<float> sb( SynthBlock * 2 );
    float              prevL = 0.0f, prevR = 0.0f;
    PodiumS            podium;
    podium.m_count = 3;
    for ( int k = 0; k < 3; ++k ) podium.m_human[k] = k == 0 ? 0 : -1;
    setLanguage( LangE::DE );
    for ( int done = 0; done < frames; done += Step )
    {
        const float t = static_cast<float>( done ) / Out, t1 = static_cast<float>( done + Step ) / Out;
        auto        at = [&]( float x ) { return t <= x && t1 > x; };
        if ( at( 0.5f ) ) c.enter( D_DOWNHILL, W_DAY, 0 );
        if ( at( 8.0f ) )
        {
            c.go( GoE::COURSE );
            a.beep( true );
        }
        if ( at( 17.0f ) ) c.react( ReactE::FAST );
        if ( at( 24.0f ) ) c.react( ReactE::AIR );
        if ( at( 31.0f ) ) c.react( ReactE::OVERTAKE );
        if ( at( 38.0f ) ) c.react( ReactE::PHOTO );
        if ( at( 44.0f ) )
        {
            c.finish( 112.3f, UnitE::TIME, 1, 30, BestE::TIME );
            a.fanfare( false );
        }
        if ( at( 49.0f ) )
        {
            c.competitionOver( podium );
            a.fanfare( true );
        }
        a.setWind( t > 8.0f && t < 44.0f ? 0.3f : 0.03f, 0.3f );
        a.setSkis( t > 8.0f && t < 44.0f ? 0.4f : 0.0f, 0.0f );
        a.setCrowd( 0.3f, t > 44.0f ? 0.9f : 0.3f );
        c.frame( SceneE::EVENT, s, false, a, static_cast<float>( Step ) / Out );
        b.settle();
        b.mix( cast.data() + static_cast<size_t>( done ) * 2, Step );
        fill( sb.data(), SynthBlock );
        for ( int j = 0; j < Step; ++j )
        {
            const float x = static_cast<float>( j ) * SynthBlock / Step - 1.0f;
            const int   i = static_cast<int>( std::floor( x ) );
            const float f = x - static_cast<float>( i );
            const float l0 = i < 0 ? prevL : sb[2 * i], r0 = i < 0 ? prevR : sb[2 * i + 1];
            synth[( static_cast<size_t>( done ) + j ) * 2] = l0 + ( sb[2 * ( i + 1 )] - l0 ) * f;
            synth[( static_cast<size_t>( done ) + j ) * 2 + 1] = r0 + ( sb[2 * ( i + 1 ) + 1] - r0 ) * f;
        }
        prevL = sb[2 * ( SynthBlock - 1 )];
        prevR = sb[2 * ( SynthBlock - 1 ) + 1];
    }
    c.setLogging( false );
    c.log().clear();
    b.music( "" );
    if ( own ) b.shutdown();
    std::printf( "second  music rms  total rms  total peak   (0 calm .. 8 go .. 17 fast .. 24 air .. 31 pass .. 38 photo .. 44 record .. 49 win)\n" );
    int  clipped = 0;
    auto db = []( double v ) { return 20.0 * std::log10( v + 1e-9 ); };
    for ( int sec = 0; sec < static_cast<int>( Length ); ++sec )
    {
        double cs = 0.0, ts = 0.0;
        float  tp = 0.0f;
        for ( size_t i = static_cast<size_t>( sec ) * Out * 2; i < static_cast<size_t>( sec + 1 ) * Out * 2; ++i )
        {
            const float tot = cast[i] + synth[i];
            cs += static_cast<double>( cast[i] ) * cast[i];
            ts += static_cast<double>( tot ) * tot;
            tp = std::fmax( tp, std::fabs( tot ) );
            if ( std::fabs( tot ) >= 0.999f ) ++clipped;
        }
        const double n = Out * 2.0;
        std::printf( "%4d   %8.1f  %8.1f  %8.1f\n", sec, db( std::sqrt( cs / n ) ), db( std::sqrt( ts / n ) ), db( tp ) );
    }
    std::printf( "clipped samples: %d\n", clipped );
    std::vector<short> pcm( cast.size() );
    for ( size_t i = 0; i < cast.size(); ++i )
        pcm[i] = static_cast<short>( std::fmax( -1.0f, std::fmin( 1.0f, cast[i] + synth[i] ) ) * 32767.0f );
    Wave w = {};
    w.frameCount = static_cast<unsigned>( frames );
    w.sampleRate = Out;
    w.sampleSize = 16;
    w.channels = 2;
    w.data = pcm.data();
    return ExportWave( w, file.c_str() ) && clipped == 0;
}

}   // namespace coldgold
