/**
 * @file Sport.h
 * @brief A discipline beside ski jumping (downhill, bobsleigh, curling): what the game hands it and what it does in a
 *        frame.
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Config.h"
#include "Figure.h"
#include "Input.h"
#include "Race.h"
#include "Renderer.h"
#include "Ui.h"

namespace coldgold
{

/** @brief What a discipline may use. */
struct SportContextS
{
    Renderer  &m_renderer;   ///< shaders
    Ui        &m_ui;         ///< text
    Audio     &m_audio;      ///< sound
    Figure    &m_figure;     ///< the athlete's body
    SettingsS &m_settings;   ///< settings and records
    const LaunchS &m_launch; ///< command line
    bool       m_gamepad;    ///< a gamepad is there (the hints name its buttons)
    bool       m_event = false;   ///< one competition of the winter games: after its result back to the game
};

/** @brief A discipline. */
class Sport
{
public:
    virtual ~Sport() = default;

    /**
     * @brief One frame: input and simulation.
     * @param[in,out] c   what the game hands over
     * @param[in]     in  the controls
     * @param[in]     dt  seconds
     */
    virtual void frame( SportContextS &c, const InputS &in, float dt ) = 0;

    /**
     * @brief Draws the frame (the 3D scene and the HUD; BeginDrawing has been called).
     * @param[in,out] c  what the game hands over
     */
    virtual void draw( SportContextS &c ) = 0;

    /** @return the player wants back to the menu */
    virtual bool done() const = 0;

    /** @return a competition of the winter games is over (its result seen) */
    virtual bool eventOver() const { return false; }

    /** @return its first three */
    virtual PodiumS podium() const { return {}; }

    /** @return the race (or game) went to its end: its podium counts (the achievements) */
    virtual bool finished() const { return false; }

    /**
     * @brief The guided play (with the option, until the player has finished this sport once): what to do now.
     * @param[in] c  the context (the keys' names)
     * @return the hint (empty: nothing to say)
     */
    virtual std::string guide( const SportContextS &c ) const
    {
        (void)c;
        return "";
    }

    /** @return the guided play's clock now (1 normal, below at its key moments: shooting, the weight) */
    virtual float guideTimeScale() const { return 1.0f; }
};

}   // namespace coldgold
