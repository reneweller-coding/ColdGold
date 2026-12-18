/**
 * @file Cue.cpp
 * @brief The timing cue: the closing ring, the key cap, the verdict word and the ground ring (see Cue.h).
 * @author Rene Weller
 */
#include "Cue.h"

#include "Career.h"
#include "Lang.h"
#include "MathUtil.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>

namespace coldgold
{

CueWindowS cueWindow( int difficulty )
{
    static const CueWindowS table[3] = { { 0.10f, 0.22f, 0.60f, 0.8f },
                                         { 0.08f, 0.17f, 0.50f, 0.8f },
                                         { 0.05f, 0.11f, 0.45f, 0.8f } };
    // A career's skill of the sport widens the windows a little (neutral outside a career race; Career.h).
    CueWindowS w = table[std::clamp( difficulty, 0, 2 )];
    const float k = careerBoost().m_cueWindow;
    w.m_perfect *= k;
    w.m_good *= k;
    return w;
}

CueVerdictE cueJudge( float until, const CueWindowS &w )
{
    const float d = std::fabs( until );
    if ( d <= w.m_perfect ) return CueVerdictE::PERFECT;
    if ( d <= w.m_good ) return CueVerdictE::GOOD;
    return until > 0.0f ? CueVerdictE::EARLY : CueVerdictE::LATE;
}

const char *cueWord( CueVerdictE v )
{
    switch ( v )
    {
    case CueVerdictE::PERFECT: return L( "Perfekt!", "Perfect!" );
    case CueVerdictE::GOOD: return L( "Gut", "Good" );
    case CueVerdictE::EARLY: return L( "Zu fr\xC3\xBC" "h", "Early" );
    case CueVerdictE::LATE: return L( "Zu sp\xC3\xA4t", "Late" );
    case CueVerdictE::WRONG_SIDE: return L( "Andere Seite!", "Other side!" );
    case CueVerdictE::SLIPPED: return L( "Ausgerutscht!", "Slipped!" );
    default: return "";
    }
}

Color cueColor( CueVerdictE v )
{
    switch ( v )
    {
    case CueVerdictE::PERFECT:
    case CueVerdictE::GOOD: return goodColor();
    case CueVerdictE::EARLY: return Color{ 255, 170, 50, 240 };
    case CueVerdictE::NONE: return Color{ 235, 240, 248, 230 };
    default: return badColor();
    }
}

void drawCue( const CueS &cue )
{
    const float k = cue.m_scale;
    const float close = clampf( cue.m_until / std::max( cue.m_lead, 0.05f ), 0.0f, 1.0f );
    const float target = cue.m_target * k, r = target + cue.m_spread * k * close;
    Color       c = { 255, 170, 50, 240 };
    if ( std::fabs( cue.m_until ) <= cue.m_perfect )
        c = goodColor();
    else if ( cue.m_until < -cue.m_late )
        c = badColor();
    c.a = static_cast<unsigned char>( 70.0f + 170.0f * ( 1.0f - close ) );
    DrawRing( cue.m_centre, r - 2.8f * k, r + 2.8f * k, 0.0f, 360.0f, 48, c );
    DrawRing( cue.m_centre, target - 1.8f * k, target + 1.8f * k, 0.0f, 360.0f, 48, Color{ 235, 240, 248, 140 } );
}

void drawCueGlyph( const Ui &ui, Vector2 centre, float k, const std::string &label, bool lit, float width )
{
    const bool  small = label.size() > 3;
    const float w = width * k, h = 34.0f * k;
    DrawRectangleRounded( { centre.x - w * 0.5f, centre.y - h * 0.5f, w, h }, 0.45f, 8,
                          lit ? Color{ 255, 255, 255, 235 } : Color{ 255, 255, 255, 30 } );
    const float size = ( small ? 17.0f : 26.0f ) * k;
    ui.text( label, centre.x, centre.y - size * 0.55f, size, lit ? Color{ 16, 20, 28, 255 } : Color{ 160, 172, 190, 220 },
             AlignE::CENTER, false );
}

void drawCueVerdict( const Ui &ui, CueVerdictE v, float age, float x, float y, float k )
{
    if ( v == CueVerdictE::NONE || age < 0.0f || age > 1.2f ) return;
    Color c = cueColor( v );
    c.a = static_cast<unsigned char>( 255.0f * clampf( 1.75f - age * 1.55f, 0.0f, 1.0f ) );
    ui.text( cueWord( v ), x, y - 10.0f * k * age, 31.0f * k, c, AlignE::CENTER );
}

void drawCueRing3D( float x, float z, float y, float until, float lead, bool hit,
                    const std::function<float( float, float )> &ground )
{
    // The ring closes in on the mark over the lead, then lies small and bright round it until the tap comes.
    const float close = clampf( until / std::max( lead, 0.05f ), 0.0f, 1.0f );
    const float radius = 0.30f + 1.7f * close;
    const float near = 1.0f - smooth01( ( until - lead ) / lead );
    float       alpha = ( 0.35f + 0.5f * ( 1.0f - close ) ) * near;
    Color       c = { 255, 200, 50, 255 };   // amber: it shows on white snow and on ice
    if ( until < 0.0f )
    {
        // The moment has come: it stays bright (a late tap is still taken), green after a good one.
        alpha = 0.55f + 0.35f * std::sin( -until * 14.0f );
        if ( hit ) c = goodColor();
    }
    c.a = static_cast<unsigned char>( clampf( alpha, 0.0f, 1.0f ) * 255.0f );
    constexpr int segments = 36;
    const float   w = 0.045f + 0.03f * ( 1.0f - close );
    rlDrawRenderBatchActive();
    rlDisableDepthMask();
    rlBegin( RL_QUADS );
    rlColor4ub( c.r, c.g, c.b, c.a );
    auto at = [&]( float a, float rr )
    {
        const float px = x + std::cos( a ) * rr, pz = z + std::sin( a ) * rr;
        const float py = ground ? std::max( ground( px, pz ), y - 0.3f ) : y;
        return Vector3{ px, py + 0.04f, pz };
    };
    for ( int i = 0; i < segments; ++i )
    {
        const float   a0 = 2.0f * Pi * i / segments, a1 = 2.0f * Pi * ( i + 1 ) / segments;
        const Vector3 q0 = at( a0, radius - w ), q1 = at( a0, radius + w ), q2 = at( a1, radius + w ), q3 = at( a1, radius - w );
        rlVertex3f( q0.x, q0.y, q0.z );
        rlVertex3f( q1.x, q1.y, q1.z );
        rlVertex3f( q2.x, q2.y, q2.z );
        rlVertex3f( q3.x, q3.y, q3.z );
    }
    rlEnd();
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
}

}   // namespace coldgold
