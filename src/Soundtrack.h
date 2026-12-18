/**
 * @file Soundtrack.h
 * @brief The generated sound beside the synthesised one: the music (ACE-Step loops and jingles from assets/music) and
 *        the two voices (Qwen3-TTS lines from assets/voice/<de|en>), mixed in an audio stream of their own.
 *
 * The files are decoded in a worker thread (the game's frame never waits for a decoder), the mixing runs in the audio
 * thread: two music decks that crossfade from one loop into the next, a jingle deck, and one voice at a time, the
 * stadium announcer through the stadium's echo and reverb, the television commentator dry and close. The music steps
 * back under a voice, a jingle and a fanfare. Everything can be rendered offline into a WAV file (render()), with
 * the same mixer, to check levels and timing without listening.
 *
 * @author Rene Weller
 */
#pragma once

#include <string>
#include <vector>

namespace coldgold
{

/** @brief Who speaks. */
enum class SpeakerE : int
{
    PA = 0,   ///< the stadium announcer: over the loudspeakers, with the stadium's echo
    TV = 1    ///< the television commentator: close to the microphone
};

/** @brief A line to speak: parts of assets/voice/<language>/ played one after the other. */
struct LineS
{
    std::vector<std::string> m_parts;               ///< file names without ".ogg"; "" is a short pause
    SpeakerE                 m_speaker = SpeakerE::PA;   ///< who says it
    float                    m_delay = 0.0f;        ///< not before this many seconds from now
    float                    m_maxWait = 4.0f;      ///< dropped when it cannot begin within this long (after the delay)
    bool                     m_droppable = false;   ///< dropped at once when another line is speaking or waiting
    unsigned                 m_serial = 0;          ///< its number (not 0): speakingSerial() reports it while it is spoken
};

/** @brief The music and the voices (one per game; soundtrack() gives it). */
class Soundtrack
{
public:
    Soundtrack() = default;
    Soundtrack( const Soundtrack & ) = delete;
    Soundtrack &operator=( const Soundtrack & ) = delete;
    ~Soundtrack();

    /**
     * @brief Starts the decoder thread and the audio stream; or, offline, the decoder thread alone (mix() renders).
     * @param[in] device  play on the audio device (nothing starts when it is not open); false: offline
     */
    void init( bool device );

    /** @brief Stops the stream and the decoder thread (before the audio device closes). */
    void shutdown();

    /** @return the stream or the offline renderer runs */
    bool ready() const { return m_started; }

    /**
     * @brief A music loop, crossfaded from what plays now; the same one again goes on playing.
     * @param[in] cue  assets/music/<cue>.ogg; "" fades the music out
     */
    void music( const std::string &cue );

    /** @return the loop asked for last ("" none) */
    const std::string &cue() const { return m_cue; }

    /**
     * @brief A jingle once over everything (one of its takes, <cue>.ogg or <cue>_2.ogg); the music steps back.
     * @param[in] cue  its name
     */
    void jingle( const std::string &cue );

    /**
     * @brief Decodes a loop ahead, so it begins without delay when asked for.
     * @param[in] cue  its name
     */
    void prefetch( const std::string &cue );

    /**
     * @brief Says a line (in the language in use).
     * @param[in] line  its parts and who says it
     * @return false when it was dropped at once (a droppable line while another speaks)
     */
    bool say( const LineS &line );

    /** @return a line is speaking or waiting */
    bool speaking() const;

    /** @return the number (LineS::m_serial) of the line being spoken this moment; 0 none */
    unsigned speakingSerial() const;

    /**
     * @brief Where a loop is playing, to dance to its beat (figure skating): read once a frame, it lags the sound by no
     *        more than a mixing block.
     * @param[in] cue  the loop asked for with music()
     * @return seconds into its clip (it starts at 0 when it comes in and wraps when it loops); below 0 when that loop
     *         is not the one playing (not yet decoded, another one, no sound)
     */
    double musicSeconds( const std::string &cue ) const;
    /** @return the lines speaking or waiting */
    int pending() const;

    /** @return seconds since the last line ended (large when none has been said) */
    float quietFor() const;

    /**
     * @brief The music steps back for a while (a fanfare plays).
     * @param[in] seconds  how long
     */
    void duck( float seconds );

    /**
     * @brief How loud the music the race wants is (the dynamic score: calm before the start, building during the run):
     *        a gain on the music decks that it approaches over a second or so; the jingles and voices are not touched.
     * @param[in] level  0 .. 1
     */
    void setIntensity( float level );

    /**
     * @brief The levels.
     * @param[in] master  the game's volume 0..1
     * @param[in] music   the music's 0..1
     * @param[in] voice   the voices' 0..1
     */
    void setLevels( float master, float music, float voice );

    /** @brief The main thread's share, once a frame: frees what the audio thread is done with. */
    void update();

    /**
     * @brief Mixes the next frames (the audio thread, or the offline renderer).
     * @param[out] out     stereo float, interleaved
     * @param[in]  frames  how many
     */
    void mix( float *out, unsigned frames );

    /** @brief Offline: waits until the decoder thread has done everything asked of it. */
    void settle();

    /**
     * @param[in] cue  a music file's name
     * @return assets/music/<cue>.ogg exists (the pieces made for the broadcast are optional)
     */
    static bool hasMusic( const std::string &cue );

    /**
     * @param[in] key  a voice file's name
     * @return it exists in the language in use
     */
    static bool hasVoice( const std::string &key );

    /** @return the mixing rate (Hz) */
    static int rate();

private:
    struct Impl;
    Impl       *m_impl = nullptr;   ///< the threads' state
    bool        m_started = false;  ///< init() has run
    std::string m_cue;              ///< the loop asked for last
};

/** @return the game's broadcast */
Soundtrack &soundtrack();

}   // namespace coldgold
