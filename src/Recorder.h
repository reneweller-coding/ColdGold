/**
 * @file Recorder.h
 * @brief A film of the game: evenly spaced pictures and the sound to them (for tools/film.py, never in a player's game).
 * @author Rene Weller
 *
 * Switched on by the environment only:
 *   COLDGOLD_STEP=0.016667    every picture is this many seconds of game time after the last, however long drawing it takes
 *   COLDGOLD_FILM=12,30       hands out the pictures from second 12 on, 30 seconds of them: raw RGBA on the error
 *                             stream, where ffmpeg reads them (nothing is written to the disk in between)
 *   COLDGOLD_WAV=file.wav     the sound of the same seconds; the mixer is pulled for one picture's length after every
 *                             picture, from a device that plays nowhere, so it fits to the sample and nothing is heard
 */
#pragma once

#include <string>
#include <vector>

namespace coldgold
{

/** @brief Hands out the pictures and the sound of a stretch of the game. */
class Recorder
{
public:
    /** @brief Reads the environment; takes the sound card's place, so make it before the game opens its sound. */
    Recorder();

    /** @return the fixed step in seconds, 0 when the game runs by the clock as always */
    float fixedStep() const { return m_step; }

    /** @return true when the film's last second is through */
    bool done() const { return m_length > 0.0 && m_time >= m_start + m_length; }

    /** @brief After every picture: hands it out when it belongs to the film, and pulls the sound to it. */
    void picture();

    /** @brief Writes the sound's file (16 bit, stereo); call it before the game closes its sound. */
    void write() const;

private:
    float              m_step = 0.0f;     ///< COLDGOLD_STEP
    double             m_start = 0.0;     ///< the film's first second
    double             m_length = 0.0;    ///< its length, 0 without a film
    double             m_time = 0.0;      ///< game time so far
    double             m_due = 0.0;       ///< sound frames that should have been pulled by now
    long long          m_pulled = 0;      ///< sound frames pulled
    std::string        m_wav;             ///< the sound's file, "" without
    std::vector<short> m_samples;         ///< left, right, left, ...
};

}   // namespace coldgold
