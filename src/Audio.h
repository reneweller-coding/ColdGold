/**
 * @file Audio.h
 * @brief The sound, all synthesised, in stereo: the rush of the air (filtered pink noise with gusts), the skis in the
 *        ice track (a soft hiss, the joints of the track) and on the snow, the crowd as a choir of single voices that
 *        talk in syllables and cheer in long vowels, applause of many single claps, cowbells, the start signal and
 *        the landing.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace coldgold
{

/** @brief The game's sound. */
class Audio
{
public:
    /**
     * @brief Opens the audio device and starts the stream.
     * @return false without a device (the game runs silent)
     */
    bool init();

    /** @brief Stops it. */
    void shutdown();

    /**
     * @brief The rush of the air.
     * @param[in] amount      0..1 loudness
     * @param[in] brightness  0..1 how high it whistles
     */
    void setWind( float amount, float brightness );

    /**
     * @brief The skis on the track or the snow.
     * @param[in] amount  0..1 loudness (grows with the speed)
     * @param[in] ice     0 snow .. 1 the ice track
     */
    void setSkis( float amount, float ice );

    /**
     * @brief The crowd.
     * @param[in] murmur  0..1 their talking
     * @param[in] cheer   0..1 their roar and applause
     */
    void setCrowd( float murmur, float cheer );

    /**
     * @brief A start signal tone.
     * @param[in] go  the high, long one (green)
     */
    void beep( bool go );

    /**
     * @brief The skis hit the snow.
     * @param[in] strength  0..1
     */
    void thump( float strength );

    /**
     * @brief A curling stone rolls.
     * @param[in] amount  0..1 loudness (grows with its speed)
     */
    void setStone( float amount );

    /**
     * @brief Brooms sweep the ice.
     * @param[in] amount  0..1
     */
    void setSweep( float amount );

    /**
     * @brief Stone hits stone.
     * @param[in] strength  0..1
     */
    void clack( float strength );

    /**
     * @brief A skate's push: the blade rasping over the ice.
     * @param[in] strength  0..1
     * @param[in] pan       -1 left .. 1 right (the pushing foot's side)
     */
    void scrape( float strength, float pan );

    /**
     * @brief Something streaming past at speed (a post, the boards): a short breath of air.
     * @param[in] strength  0..1
     * @param[in] pan       -1 left .. 1 right
     */
    void swish( float strength, float pan );

    /**
     * @brief Cowbells ring for a while.
     * @param[in] seconds  how long
     */
    void cowbells( float seconds );

    /**
     * @brief The title music: a calm tune, faded in and out.
     * @param[in] on  it plays
     */
    void setMusic( bool on );

    /**
     * @brief A fanfare over everything.
     * @param[in] win  a win (else a record)
     */
    void fanfare( bool win );

    /** @brief A tense stab for a photo finish (the music steps back under it as under a fanfare; no pad knock). */
    void sting();

    /**
     * @brief Renders the title music with both fanfares into a WAV file and prints its levels.
     * @param[in] file  the WAV to write
     * @return the file was written
     */
    static bool renderMusic( const std::string &file );

    /**
     * @brief Master volume.
     * @param[in] v  0..1
     */
    void setVolume( float v );

    /**
     * @brief Renders a scripted jump's sound into a WAV file and prints its levels (to check the mix without
     *        listening).
     * @param[in] file  the WAV to write
     * @return the file was written
     */
    static bool renderTest( const std::string &file );

private:
    bool m_ready = false;   ///< the stream runs

public:
    /** @return the fanfares asked for so far (the generated music steps back under a new one) */
    int fanfares() const;

    /**
     * @brief Renders a broadcast offline as the game drives it, in German and then in English: the menus' music, the
     *        winter games' opening, a ski jump and a downhill run with the announcer's calls and the commentator's
     *        reactions over the synthesised crowd, wind and skis, a jingle, the loudspeakers' music of three venues,
     *        the victory ceremony; writes a WAV file (48 kHz) and prints what was said and the levels.
     * @param[in] file  the WAV to write
     * @return the file was written and nothing clipped
     */
    static bool renderCast( const std::string &file );

    /**
     * @brief Renders one race's dynamic score (the music alone: calm before the start, building during the run, the stings, the
     *        win) into a WAV file and prints the levels second by second.
     * @param[in] file  the WAV file
     * @return written and without clipped samples
     */
    static bool renderRace( const std::string &file );
};

}   // namespace coldgold
