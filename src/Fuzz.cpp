/**
 * @file Fuzz.cpp
 * @brief The random player and the player who wants out.
 * @author Rene Weller
 */
#include "Fuzz.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

FuzzPad::FuzzPad( unsigned seed ) : m_rng( 0xF00Dull * ( seed + 1u ) + seed )
{
    // Half of the seeds play with a gamepad (its button names in the hints), half with the keyboard.
    m_gamepad = ( m_rng.next() & 1u ) != 0u;
}

void FuzzPad::stepHold( HoldS &h, float dt, bool smooth, bool digital )
{
    h.m_left -= dt;
    if ( h.m_left <= 0.0f )
    {
        // Mostly rest, often the full travel, sometimes anything between; held for a moment or for seconds.
        const float die = m_rng.uniform();
        if ( die < 0.35f )
            h.m_target = 0.0f;
        else if ( die < 0.70f || digital )
            h.m_target = m_rng.uniform() < 0.5f ? -1.0f : 1.0f;
        else
            h.m_target = m_rng.range( -1.0f, 1.0f );
        h.m_left = m_rng.uniform() < 0.3f ? m_rng.range( 0.03f, 0.12f ) : m_rng.range( 0.2f, 2.5f );
    }
    h.m_value = smooth ? h.m_value + ( h.m_target - h.m_value ) * std::min( 1.0f, dt * 9.0f ) : h.m_target;
}

InputS FuzzPad::next( float dt )
{
    ++m_frames;
    InputS in;
    in.m_gamepad = m_gamepad;
    stepHold( m_stickX, dt, false, false );
    stepHold( m_stickY, dt, false, false );
    stepHold( m_triggerL, dt, true, false );
    stepHold( m_triggerR, dt, true, false );
    in.m_jump.m_balance = std::clamp( m_stickX.m_value, -1.0f, 1.0f );
    in.m_jump.m_posture = std::clamp( m_stickY.m_value, -1.0f, 1.0f );
    in.m_triggerLeft = std::clamp( std::fabs( m_triggerL.m_value ), 0.0f, 1.0f );
    in.m_triggerRight = std::clamp( std::fabs( m_triggerR.m_value ), 0.0f, 1.0f );

    // The held buttons: the action (the tuck, the sweep) and the second one (the breath).
    m_actionHeld -= dt;
    m_altHeld -= dt;
    if ( m_actionHeld <= 0.0f && m_rng.uniform() < dt * 0.8f ) m_actionHeld = m_rng.range( 0.05f, 2.5f );
    if ( m_altHeld <= 0.0f && m_rng.uniform() < dt * 0.6f ) m_altHeld = m_rng.range( 0.05f, 2.0f );
    in.m_hold = in.m_holdButton = m_actionHeld > 0.0f || in.m_triggerRight > 0.5f;
    in.m_alt = m_altHeld > 0.0f || in.m_triggerLeft > 0.5f;

    // The taps: one every now and then, a burst of two or three now and then too.
    m_tapIn -= dt;
    if ( m_tapIn <= 0.0f )
    {
        m_tapIn = m_rng.uniform() < 0.2f ? m_rng.range( 0.0f, 0.05f ) : m_rng.range( 0.08f, 0.7f );
        const int die = m_rng.below( 100 );
        if ( die < 27 )
        {
            in.m_accept = in.m_jump.m_action = in.m_actionButton = true;
            in.m_hold = in.m_holdButton = true;
        }
        else if ( die < 38 )
            in.m_up = true;
        else if ( die < 49 )
            in.m_down = true;
        else if ( die < 60 )
            in.m_left = true;
        else if ( die < 71 )
            in.m_right = true;
        else if ( die < 79 )
            in.m_back = true;
        else if ( die < 83 )
            in.m_back = in.m_pause = true;   // Esc is both
        else if ( die < 87 )
            in.m_pause = true;
        else if ( die < 94 )
            in.m_camera = true;
        else
            in.m_jump.m_action = in.m_actionButton = true;   // the trigger's tap: an action without the menu's accept
    }
    // The menus' arrows are the keys too: a tap moves the balance and the posture for a frame.
    if ( in.m_left ) in.m_jump.m_balance = -1.0f;
    if ( in.m_right ) in.m_jump.m_balance = 1.0f;
    if ( in.m_up ) in.m_jump.m_posture = -1.0f;
    if ( in.m_down ) in.m_jump.m_posture = 1.0f;
    return in;
}

void FuzzPad::release()
{
    m_stickX = m_stickY = m_triggerL = m_triggerR = HoldS{};
    m_actionHeld = m_altHeld = 0.0f;
}

InputS FuzzPad::escape( const EscapeViewS &view, float dt )
{
    ++m_frames;
    InputS in;
    in.m_gamepad = m_gamepad;
    m_escapeIn -= dt;
    // The screen has not changed for a while: the next way out (back, pause, accept, in turn).
    if ( view.m_signature != m_escapeWhere )
    {
        m_escapeWhere = view.m_signature;
        m_escapeStill = 0.0f;
    }
    else
        m_escapeStill += dt;
    if ( m_escapeIn > 0.0f ) return in;
    m_escapeIn = 0.35f;
    if ( m_escapeStill > 1.5f )
    {
        m_escapeStill = 0.0f;
        m_escapeStep = ( m_escapeStep + 1 ) % 3;
    }
    auto tapBack = [&]() { in.m_back = true; };
    auto tapPause = [&]() { in.m_pause = true; };
    auto tapAccept = [&]() { in.m_accept = in.m_jump.m_action = in.m_actionButton = true; in.m_hold = in.m_holdButton = true; };
    if ( view.m_ceremony )
        tapAccept();
    else if ( view.m_paused )
    {
        // "To the menu" is the third entry.
        if ( view.m_pauseItem != 2 )
            in.m_down = true;
        else
            tapAccept();
    }
    else if ( view.m_overlay )
        m_escapeStep == 2 ? tapAccept() : tapBack();
    else if ( view.m_inGame )
    {
        switch ( m_escapeStep )
        {
        case 0: tapPause(); break;
        case 1: tapBack(); break;
        default: tapAccept(); break;
        }
    }
    else
        tapBack();
    return in;
}

}   // namespace coldgold
