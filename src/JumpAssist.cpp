/**
 * @file JumpAssist.cpp
 * @brief The jump's helps and the windows of its cues (see JumpAssist.h).
 * @author Rene Weller
 */
#include "JumpAssist.h"

#include "Physics.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

JumpAssistS jumpAssist( const SettingsS &s, int difficulty )
{
    JumpAssistS a;
    a.m_v = assistOn( s, AssistE::SECOND, difficulty );
    a.m_level = assistOn( s, AssistE::BALANCE, difficulty );
    a.m_land = assistOn( s, AssistE::LAND, difficulty );
    return a;
}

JumpInputS assistedInput( const JumpInputS &in, const Jumper &j, const JumpAssistS &a )
{
    JumpInputS out = in;
    const PhaseE phase = j.phase();
    if ( phase == PhaseE::INRUN && a.m_level )
    {
        // The skis in the track: a gentle push back to the middle (the grooves do the rest).
        out.m_balance = clampf( in.m_balance - 2.5f * j.balance(), -1.0f, 1.0f );
    }
    else if ( phase == PhaseE::FLIGHT && j.tookOff() )
    {
        // The V opens a moment after the take-off, as a jumper feels the skis come up.
        if ( a.m_v && j.airTime() >= 0.08f && j.vOpen() < 1.0f ) out.m_posture = 1.0f;
        // The body is held level the way a good jumper does it (the same law the clean reference jump uses).
        if ( a.m_level ) out.m_balance = clampf( in.m_balance - ( 3.4f * j.tilt() + 0.38f * j.tiltRate() ), -1.0f, 1.0f );
        // The landing: set at the best moment, unless the player has set it already.
        if ( a.m_land && !j.landingPressed() && j.airTime() > 0.6f && j.timeToImpact() <= LandIdeal ) out.m_action = true;
    }
    return out;
}

CueWindowS takeoffCueWindow( int level )
{
    const DifficultyS &d = difficulty( level );
    return { d.m_takeoffPerfect, d.m_takeoffPerfect + 0.6f * d.m_takeoffSigma, 0.9f, 1.1f };
}

CueWindowS landingCueWindow()
{
    // The judges find no fault from 0.28 to 0.65 s before the snow: that is the good window round the best moment.
    const float good = 0.5f * ( CleanTelemarkEarly - CleanTelemarkLate );
    return { 0.8f * good, good, 1.0f, 1.0f };
}

CueVerdictE takeoffVerdict( TakeoffE t )
{
    switch ( t )
    {
    case TakeoffE::PERFECT: return CueVerdictE::PERFECT;
    case TakeoffE::GOOD_EARLY:
    case TakeoffE::GOOD_LATE: return CueVerdictE::GOOD;
    case TakeoffE::EARLY: return CueVerdictE::EARLY;
    case TakeoffE::LATE:
    case TakeoffE::MISSED: return CueVerdictE::LATE;
    default: return CueVerdictE::NONE;
    }
}

CueVerdictE landingVerdict( const JumpReportS &r )
{
    if ( r.m_landing == LandingE::NONE ) return CueVerdictE::NONE;
    if ( r.m_landingLead < 0.0f ) return CueVerdictE::LATE;   // never set
    // Seconds from the press to the best moment: positive when it came too early.
    const float until = r.m_landingLead - LandIdeal;
    return cueJudge( until, landingCueWindow() );
}

}   // namespace coldgold
