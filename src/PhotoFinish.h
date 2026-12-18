/**
 * @file PhotoFinish.h
 * @brief The photo finish: when two finish within a close margin, the game shows a short slow replay at the line from the
 *        side, then the "Zielfoto" - a line-scan picture (one column of the replay at the line for each frame, the way a
 *        real finish camera builds its picture). Both are skippable.
 *
 * How a sport takes part (speed skating is the example):
 *  1. Keep the last seconds of the athletes' poses while the race runs (a small ring of copies, with a time).
 *  2. When the race is over and two finishers are within `PhotoFinishMargin` seconds, remember a CloseFinishS and return it
 *     once from Sport::takeCloseFinish().
 *  3. Sport::replayAt( c, t ) puts the scene into the state `t` seconds into the recorded window (a copy of the poses, the
 *     camera at the line from the side: set camera() and finishLinePoint() to the line's middle) and the sport's draw()
 *     leaves its HUD out until replayAt( c, -1 ) ends the replay. The real state of the sport is never touched.
 * The game does the rest: it stops the sport's clock, runs the replay at slow motion, collects the columns, shows the
 * picture and hands the sport back.
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Input.h"
#include "Ui.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace coldgold
{

/** @brief Two finishes closer than this (s) are a photo finish. */
constexpr float PhotoFinishMargin = 0.10f;

/** @brief What a sport says of a close finish. */
struct CloseFinishS
{
    float       m_margin = 0.0f;        ///< the gap between the two (s)
    std::string m_nameA;                ///< the one in front
    std::string m_nameB;                ///< the other
    float       m_timeA = 0.0f;         ///< his time (s)
    float       m_timeB = 0.0f;         ///< the other's time (s)
    float       m_span = 1.5f;          ///< the replay's length in the sport's own time (s)
    float       m_scanFrom = 0.8f;      ///< the picture's columns are taken from this replay time ...
    float       m_scanTo = 1.2f;        ///< ... to this one (s into the span)
    float       m_stretch = 8.0f;       ///< pixels one column takes in the picture (the speed's look: 1 .. 14)
};

/** @brief The photo finish in progress. */
class PhotoFinish
{
public:
    /** @brief Where it is. */
    enum class StageE : int
    {
        NONE,     ///< not running
        REPLAY,   ///< the slow replay at the line
        PHOTO     ///< the Zielfoto stands on the screen
    };

    ~PhotoFinish() { clear(); }

    /**
     * @brief Begins it.
     * @param[in] info  what the sport reported
     * @param[in] demo  the computer plays: it goes on by itself
     */
    void begin( const CloseFinishS &info, bool demo );

    /** @return it is running (the sport's clock stands still) */
    bool active() const { return m_stage != StageE::NONE; }

    /** @return where it is */
    StageE stage() const { return m_stage; }

    /** @return seconds into the replay's span (the sport's own time) */
    float time() const { return m_time; }

    /** @return what the sport reported (the replay's window, the two, the margin) */
    const CloseFinishS &info() const { return m_info; }

    /** @return the replay's speed against the real clock */
    static float speed() { return 0.30f; }

    /**
     * @brief One frame: the replay runs, a press skips it, the picture waits for a press.
     * @param[in] in   the controls
     * @param[in] dt   seconds (real)
     */
    void update( const InputS &in, float dt );

    /**
     * @brief Takes the line's column of the frame just drawn (after EndDrawing, as a screenshot is taken); only in the
     *        replay and only inside the scan's span.
     * @param[in] cam   the camera the frame was drawn with
     * @param[in] line  the finish line's middle (world)
     */
    void capture( const Camera3D &cam, Vector3 line );

    /**
     * @brief The overlay: the replay's badge, or the Zielfoto.
     * @param[in] ui       text
     * @param[in] s        the settings (the button's name)
     * @param[in] gamepad  a gamepad is there
     */
    void draw( const Ui &ui, const SettingsS &s, bool gamepad );

    /** @return how many columns the picture has so far */
    int columns() const;

    /** @brief Ends it at once (the picture is thrown away). */
    void end();

private:
    /** @brief Frees the picture. */
    void clear();

    /** @brief Builds the texture from the columns taken. */
    void build();

    StageE                     m_stage = StageE::NONE;   ///< where it is
    CloseFinishS               m_info;                   ///< what is shown
    float                      m_time = 0.0f;            ///< seconds into the span
    float                      m_stageTime = 0.0f;       ///< seconds in this stage
    bool                       m_demo = false;           ///< goes on by itself
    std::vector<unsigned char> m_strips;                 ///< the columns, RGBA, band-height pixels each
    int                        m_band = 0;               ///< the columns' height
    Texture2D                  m_photo = {};             ///< the picture
    bool                       m_built = false;          ///< the texture exists
};

}   // namespace coldgold
