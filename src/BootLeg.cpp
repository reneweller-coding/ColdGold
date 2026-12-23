/**
 * @file BootLeg.cpp
 * @brief The leg in a ski boot: see BootLeg.h.
 * @author Rene Weller
 */
#include "BootLeg.h"

#include "MathUtil.h"
#include "Skin.h"

#include <raymath.h>

#include <cmath>

namespace coldgold
{

Vector3 bootKnee( Vector3 hip, Vector3 ankle, float thigh, float shin, Vector3 across, Vector3 ahead, float most )
{
    const Vector3 to = ankle - hip;
    const float   len = Vector3Length( to );
    if ( len < 1e-4f || thigh < 1e-4f || shin < 1e-4f ) return ahead;
    const Vector3 u = to / len;
    const float   d = clampf( len, std::fabs( thigh - shin ) + 1e-3f, thigh + shin - 1e-3f );
    const float   cosA = clampf( ( thigh * thigh + d * d - shin * shin ) / ( 2.0f * thigh * d ), -1.0f, 1.0f );
    const float   r = thigh * std::sqrt( 1.0f - cosA * cosA );   // the circle's radius
    Vector3       e1 = across - u * Vector3DotProduct( across, u );
    const float   s = Vector3Length( e1 );
    if ( s < 1e-3f || r < 1e-4f ) return ahead;
    e1 = e1 / s;
    const Vector3 e2 = Vector3CrossProduct( u, e1 );
    // The knee at hip + u*thigh*cosA + r*(c*e1 + n*e2), the foot at hip + u*d; dot( across, knee - foot ) = 0
    // gives c (a leg that cannot stand so comes as close as it can).
    // (A nearly straight leg has hardly a knee to put anywhere: it stays ahead.)
    const float limit = most * clampf( r / 0.16f, 0.25f, 1.0f );
    const float c = clampf( Vector3DotProduct( across, u ) * ( d - thigh * cosA ) / ( r * s ), -limit, limit );
    // The knee's side: ahead of the leg's line and over the ski. (Ahead alone does not tell it in a tuck, where the
    // line from the hip to the ankle runs along the ski: the shin folded to the wrong side, the skis before the chest.)
    const Vector3 over = ahead + Vector3CrossProduct( ahead, across ) * 0.6f;
    const float   n = std::sqrt( 1.0f - c * c ) * ( Vector3DotProduct( over, e2 ) >= 0.0f ? 1.0f : -1.0f );
    return e1 * c + e2 * n;
}

void reachInBoot( const SkinModel &m, std::vector<Transform> &pose, int thigh, int calf, int foot, Vector3 ankle, Vector3 across, Vector3 ahead )
{
    const Vector3 knee = bootKnee( pose[thigh].translation, ankle, Vector3Distance( pose[thigh].translation, pose[calf].translation ),
                                   Vector3Distance( pose[calf].translation, pose[foot].translation ), across, ahead, 0.55f );
    m.reach( pose, thigh, calf, foot, ankle, knee );
}

}   // namespace coldgold
