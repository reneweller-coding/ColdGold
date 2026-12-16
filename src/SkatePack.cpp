/**
 * @file SkatePack.cpp
 * @brief The pack race: physics for everybody, the computer's tactics, bodies touching, falls, the finish.
 * @author Rene Weller
 */
#include "SkatePack.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

void PackRace::start( const OvalS &o, bool shortTrack, float finishP, unsigned seed )
{
    m_oval = o;
    m_short = shortTrack;
    m_finishP = finishP;
    m_clock = 0.0f;
    m_sk.clear();
    m_ai.clear();
    m_down.clear();
    m_rng.reseed( seed );
    m_sprint = false;
}

void PackRace::add( const SkaterS &s, const PackAiS &ai )
{
    m_sk.push_back( s );
    m_ai.push_back( ai );
    m_down.push_back( -1.0f );
}

float PackRace::gripSpeed( const SkaterS &s ) const
{
    // How hard the blades can carve: leaning far over with the hand on the ice, less without it.
    const float a = ( m_short ? lerpf( 15.5f, 21.0f, s.m_handBlend ) : 40.0f ) * ( s.m_body == 1 ? 0.94f : 1.0f );
    return std::sqrt( a * ( m_oval.m_radius + std::max( s.m_d, 0.0f ) + 0.3f ) );
}

std::vector<int> PackRace::order() const
{
    std::vector<int> idx( m_sk.size() );
    for ( size_t i = 0; i < idx.size(); ++i ) idx[i] = static_cast<int>( i );
    std::stable_sort( idx.begin(), idx.end(),
                      [this]( int a, int b )
                      {
                          const SkaterS &x = m_sk[a], &y = m_sk[b];
                          if ( x.m_out != y.m_out ) return y.m_out;
                          const bool fx = x.m_finish >= 0.0f, fy = y.m_finish >= 0.0f;
                          if ( fx != fy ) return fx;
                          if ( fx ) return x.m_finish < y.m_finish;
                          return x.m_p > y.m_p;
                      } );
    return idx;
}

bool PackRace::allDone() const
{
    for ( const SkaterS &s : m_sk )
        if ( s.m_finish < 0.0f && !s.m_out ) return false;
    return true;
}

void PackRace::think( int i, const std::vector<int> &order )
{
    PackAiS       &ai = m_ai[i];
    const SkaterS &s = m_sk[i];
    const float    f = s.m_p / m_finishP;
    int            rank = 0;
    for ( size_t k = 0; k < order.size(); ++k )
        if ( order[k] == i ) rank = static_cast<int>( k );
    // The pace: easy early on, steadier in the middle, harder towards the end; all out from the attack on.
    const bool going = ( f > ai.m_attack && s.m_reserve > 0.15f * s.m_reserveMax ) || ( m_sprint && ai.m_sprinter );
    float      effort = f < m_slowShare ? m_paceEarly : f < 0.8f ? m_paceMid : m_paceLate;
    if ( going ) effort = 1.0f;
    if ( m_clock < 3.5f ) effort = 1.0f;   // off the line
    if ( s.m_reserve < 0.22f * s.m_reserveMax && f < 0.93f ) effort = std::min( effort, 0.62f );
    // The one ahead in its line.
    int   ahead = -1;
    float gap = 1e9f;
    for ( size_t j = 0; j < m_sk.size(); ++j )
    {
        const SkaterS &o = m_sk[j];
        if ( static_cast<int>( j ) == i || m_down[j] >= 0.0f || o.m_finish >= 0.0f || o.m_out ) continue;
        const float dp = o.m_p - s.m_p;
        if ( dp > 0.0f && dp < gap && std::fabs( o.m_d - s.m_d ) < 0.9f )
        {
            gap = dp;
            ahead = static_cast<int>( j );
        }
    }
    // In the slipstream: close up to a body length and a half, then sit there, no faster than the one ahead.
    if ( ahead >= 0 && !going )
    {
        if ( gap < 1.5f )
            effort = std::min( effort, m_ai[ahead].m_effort * 0.92f );
        else if ( gap > 2.5f && rank > 0 )
            effort = std::min( 1.0f, effort + ( m_short ? 0.18f : 0.08f ) );
    }
    if ( ahead >= 0 && gap < 1.3f && s.m_v >= m_sk[ahead].m_v - 0.1f && ai.m_passing != ahead ) effort = std::min( effort, 0.2f );
    // Short track: no faster than the next curve can be taken with the hand on the ice, at the line it takes.
    if ( m_short )
    {
        SkaterS probe = s;
        probe.m_d = ai.m_line;
        probe.m_handBlend = 1.0f;
        if ( s.m_v > gripSpeed( probe ) * 0.95f ) effort = std::min( effort, 0.15f );
    }
    // Going for the front: round the one ahead on the outside, if the outside is free.
    float line = ai.m_line;
    if ( going && ahead >= 0 && gap < 5.0f && ai.m_passing < 0 && m_rng.uniform() < 0.4f + 0.6f * ai.m_aggression )
    {
        const float out = m_sk[ahead].m_d + 1.1f;
        bool        free = out < m_oval.m_width - 0.5f;
        for ( size_t k = 0; k < m_sk.size() && free; ++k )
        {
            if ( static_cast<int>( k ) == i ) continue;
            free = !( std::fabs( m_sk[k].m_p - s.m_p ) < 2.2f && std::fabs( m_sk[k].m_d - out ) < 0.75f );
        }
        if ( free ) ai.m_passing = ahead;
    }
    if ( ai.m_passing >= 0 )
    {
        const SkaterS &o = m_sk[ai.m_passing];
        if ( s.m_p - o.m_p > 1.8f || m_down[ai.m_passing] >= 0.0f || o.m_finish >= 0.0f )
            ai.m_passing = -1;
        else
            line = std::max( line, o.m_d + 1.1f );
    }
    // Short track: wide on the straights, in to the blocks for the curve; the leader keeps the inside shut.
    if ( m_short && ai.m_passing < 0 )
    {
        const float t = trackOf( m_oval, s );
        const int   part = ovalPart( m_oval, t );
        if ( part % 2 == 0 )
        {
            const float end = part == 0 ? m_oval.m_straight : 2.0f * m_oval.m_straight + m_oval.curve();
            const float toCurve = end - t;
            if ( toCurve > 7.0f ) line += 1.1f;
        }
        if ( rank == 0 ) line = std::min( line, 0.45f );
    }
    // Mass start: the pack rides two or three wide on the inner lane; those further back a little out.
    if ( !m_short && ai.m_passing < 0 && !going ) line += 0.12f * std::min( rank, 8 ) * ( rank % 3 == 1 ? 1.0f : 0.4f );
    // Not across into someone beside: wait until the way over is clear.
    for ( size_t k = 0; k < m_sk.size(); ++k )
    {
        if ( static_cast<int>( k ) == i || m_down[k] >= 0.0f ) continue;
        const SkaterS &o = m_sk[k];
        const float    side = o.m_d - s.m_d, want = line - s.m_d;
        if ( std::fabs( o.m_p - s.m_p ) < 1.4f && side * want > 0.0f && std::fabs( side ) < std::fabs( want ) + 0.65f ) line = s.m_d;
    }
    ai.m_wantD = clampf( line, 0.3f, m_oval.m_width - 0.5f );
    ai.m_effort = clampf( effort, 0.1f, 1.0f );
}

void PackRace::step( const SkateInputS *humans, float dt, bool body, std::vector<PackEventS> &events )
{
    m_clock += dt;
    const int              n = static_cast<int>( m_sk.size() );
    const std::vector<int> ord = order();
    for ( int i = 0; i < n; ++i )
    {
        PackAiS &ai = m_ai[i];
        if ( m_sk[i].m_human >= 0 || m_sk[i].m_finish >= 0.0f ) continue;
        ai.m_think -= dt;
        if ( ai.m_think <= 0.0f )
        {
            think( i, ord );
            ai.m_think = 0.18f + 0.12f * m_rng.uniform();
        }
    }
    for ( int i = 0; i < n; ++i )
    {
        SkaterS    &s = m_sk[i];
        const float t = trackOf( m_oval, s );
        const float k = curveBlend( m_oval, t, m_short ? 2.5f : 6.0f, m_short ? 2.0f : 5.0f );
        const bool  done = s.m_finish >= 0.0f || s.m_out;
        SkateInputS in{};
        // Down: sliding out on the ice into the padding, up again after a while.
        if ( m_down[i] >= 0.0f )
        {
            m_down[i] += dt;
            s.m_stance = StanceE::FALL;
            skateMove( s, 0.0f, dt );
            s.m_d = std::min( m_oval.m_width + 0.2f, s.m_d + std::max( 0.4f, s.m_v * 0.6f ) * dt );
            advanceOnOval( s, m_oval, dt );
            if ( body ) updateBody( s, m_oval, false, dt );
            if ( m_down[i] > 2.8f )
            {
                m_down[i] = -1.0f;
                s.m_stance = StanceE::SKATE;
                s.m_stanceTime = 0.0f;
                s.m_v = 1.5f;
                s.m_stride = StrideS{};
            }
            continue;
        }
        if ( done )
        {
            if ( s.m_stance == StanceE::SKATE ) s.m_stance = StanceE::COAST, s.m_stanceTime = 0.0f;
        }
        else if ( s.m_human >= 0 )
        {
            // A player taps; the arms are on the back on the straights unless he sprints (the action held). On short
            // track in the curves the action held is the hand on the ice, as it comes (and the sprint).
            in = humans[s.m_human];
            s.m_stride.m_tap = true;
            in.m_sprint = in.m_hold;
            if ( !m_short || k < 0.5f ) in.m_hold = !in.m_sprint && k < 0.5f;
            if ( !inCurve( m_oval, t ) ) s.m_dLine = s.m_d;
        }
        else
        {
            const PackAiS &ai = m_ai[i];
            // Closing on the one just ahead in the same line: glide instead of pushing, every step (not only when it
            // thinks), so it does not run into its back.
            float effort = ai.m_effort;
            for ( int j = 0; j < n; ++j )
            {
                if ( j == i || j == ai.m_passing || m_down[j] >= 0.0f ) continue;
                const SkaterS &o = m_sk[j];
                const float    dp = o.m_p - s.m_p, closing = s.m_v - o.m_v;
                if ( dp > 0.0f && dp < 1.1f + 0.6f * std::max( 0.0f, closing ) && std::fabs( o.m_d - s.m_d ) < 0.75f && closing > -0.05f ) effort = 0.05f;
            }
            autoStride( s, effort, k, ai.m_spread, m_rng, in );
            in.m_hold = m_short ? curveBlend( m_oval, t, 5.0f, 1.0f ) > 0.2f : ( k < 0.5f && ai.m_effort < 0.92f );
        }
        // In someone's slipstream: straight behind, close.
        s.m_draft = 0.0f;
        for ( int j = 0; j < n; ++j )
        {
            if ( j == i || m_down[j] >= 0.0f ) continue;
            const float dp = m_sk[j].m_p - s.m_p;
            if ( dp > 0.3f && dp < 4.5f && std::fabs( m_sk[j].m_d - s.m_d ) < 0.85f )
                s.m_draft = std::max( s.m_draft, 1.0f - ( dp - 0.3f ) / 4.2f );
        }
        const float work = s.m_stance == StanceE::SKATE ? strideStep( s, in, k, dt ) : 0.0f;
        skateMove( s, work, dt );
        // Short track's curves: the blades carve deep, it costs speed.
        if ( m_short && k > 0.3f && s.m_stance == StanceE::SKATE ) s.m_v = std::max( 0.0f, s.m_v - 0.30f * k * dt );
        // Sideways.
        float want = 0.0f;
        if ( done )
            want = clampf( ( 1.5f - s.m_d ) * 0.3f, -0.4f, 0.4f );
        else if ( s.m_human >= 0 )
        {
            want = steerLateral( s, m_oval, in.m_steer, true );
            // Long track: without the stick the skater follows the pack by himself, in the lane of the one just ahead
            // (the slipstream) or else the inner lane.
            if ( !m_short && std::fabs( in.m_steer ) < 0.2f )
            {
                float target = 0.9f, gap = 14.0f;
                for ( int j = 0; j < n; ++j )
                {
                    if ( j == i || m_down[j] >= 0.0f || m_sk[j].m_finish >= 0.0f ) continue;
                    const float dp = m_sk[j].m_p - s.m_p;
                    if ( dp > 0.5f && dp < gap && std::fabs( m_sk[j].m_d - s.m_d ) < 2.6f )
                    {
                        gap = dp;
                        target = m_sk[j].m_d;
                    }
                }
                const float follow = clampf( ( target - s.m_d ) * 0.7f, -0.7f, 0.7f );
                want = inCurve( m_oval, t ) ? want + 0.7f * follow : follow;
            }
        }
        else
        {
            want = clampf( ( m_ai[i].m_wantD - s.m_d ) * 1.4f, -1.1f, 1.1f );
            // Never across into someone beside: hold the line until the way is clear.
            for ( int j = 0; j < n; ++j )
            {
                if ( j == i || m_down[j] >= 0.0f ) continue;
                const float side = m_sk[j].m_d - s.m_d;
                if ( std::fabs( m_sk[j].m_p - s.m_p ) < 1.3f && side * want > 0.0f && std::fabs( side ) < 0.85f ) want = 0.0f;
            }
        }
        s.m_dVel = approach( s.m_dVel, want, 6.0f, dt );
        s.m_d = clampf( s.m_d + s.m_dVel * dt, 0.12f, m_oval.m_width - 0.35f );
        // Short track: too fast for the curve slides out, far too fast goes down.
        if ( m_short && inCurve( m_oval, t ) && s.m_stance == StanceE::SKATE && !done )
        {
            const float lim = gripSpeed( s );
            if ( s.m_v > lim )
            {
                s.m_d += ( s.m_v - lim ) * 0.9f * dt;
                s.m_dVel = std::max( s.m_dVel, 0.0f );
                if ( s.m_v > lim * 1.09f )
                {
                    m_down[i] = 0.0f;
                    s.m_stance = StanceE::FALL;
                    s.m_stanceTime = 0.0f;
                    events.push_back( { 1, i, -1, s.m_v - lim } );
                }
            }
        }
        advanceOnOval( s, m_oval, dt );
        if ( body )
            updateBody( s, m_oval, in.m_hold, dt );
        else
            updateHold( s, m_oval, in.m_hold, dt );
        if ( s.m_human >= 0 && !done && s.m_lunge < 0.0f )
        {
            const float toGo = m_finishP - s.m_p;
            if ( ( in.m_press && toGo < 14.0f ) || ( s.m_autoLunge && toGo < 0.30f * std::max( s.m_v, 1.0f ) + 0.4f ) ) s.m_lunge = 0.0f;
        }
        if ( s.m_human < 0 && !done && s.m_lunge < 0.0f && m_finishP - s.m_p < 0.12f * std::max( s.m_v, 1.0f ) + 0.4f ) s.m_lunge = 0.0f;
        // Over the line: the leading blade's tip.
        const float lead = bladeLead( s );
        if ( !done && s.m_p + lead >= m_finishP )
        {
            const float over = s.m_p + lead - m_finishP;
            s.m_finish = m_clock - over / std::max( s.m_v, 1.0f );
            s.m_stance = StanceE::COAST;
            s.m_stanceTime = 0.0f;
        }
    }
    // Bodies touching: the one who moved into the other is at fault (sideways the one moving across, from behind the
    // one behind); they are pushed apart, or the one behind is held up.
    for ( int i = 0; i < n; ++i )
        for ( int j = i + 1; j < n; ++j )
        {
            SkaterS &a = m_sk[i], &b = m_sk[j];
            if ( m_down[i] >= 0.0f || m_down[j] >= 0.0f ) continue;
            if ( ( a.m_finish >= 0.0f ) != ( b.m_finish >= 0.0f ) ) continue;
            const float dp = b.m_p - a.m_p, dd = b.m_d - a.m_d;
            if ( std::fabs( dp ) > 0.95f || std::fabs( dd ) > 0.62f ) continue;
            const int   front = dp > 0.0f ? j : i, back = dp > 0.0f ? i : j;
            SkaterS    &f = m_sk[front], &bk = m_sk[back];
            const float toF = f.m_d > bk.m_d ? 1.0f : -1.0f;
            const float latB = bk.m_dVel * toF, latF = -f.m_dVel * toF;
            const float closing = bk.m_v - f.m_v;
            int         culprit = -1;
            float       strength = 0.0f;
            bool        across = false;
            if ( std::max( latB, latF ) > 0.3f )
            {
                culprit = latB > latF ? back : front;
                strength = std::max( latB, latF ) + 0.5f * std::max( 0.0f, closing );
                across = true;
            }
            else if ( closing > 0.4f )
            {
                culprit = back;
                strength = closing;
            }
            if ( std::fabs( dd ) > 0.25f )
            {
                const float mid = 0.5f * ( a.m_d + b.m_d ), half = 0.31f;
                a.m_d = mid - ( dd > 0.0f ? half : -half );
                b.m_d = mid + ( dd > 0.0f ? half : -half );
                a.m_dVel = b.m_dVel = 0.0f;
            }
            else
            {
                bk.m_p = f.m_p - 0.95f;
                bk.m_v = std::min( bk.m_v, std::max( 0.0f, f.m_v - 0.05f ) );
            }
            if ( strength > 0.2f )
            {
                const int other = culprit == back ? front : back;
                // Impeding: moving across into someone, or a real knock from behind (a touch is part of the racing).
                const bool impeding = culprit >= 0 && strength > ( across ? 0.7f : 1.1f );
                events.push_back( { impeding ? 2 : 0, culprit >= 0 ? culprit : back, culprit >= 0 ? other : front, strength } );
                // A hard knock on short track: the one hit may go down.
                if ( m_short && culprit >= 0 && strength > 1.0f && m_rng.uniform() < 0.6f * ( strength - 0.9f ) )
                {
                    m_down[other] = 0.0f;
                    m_sk[other].m_stance = StanceE::FALL;
                    m_sk[other].m_stanceTime = 0.0f;
                    events.push_back( { 1, other, culprit, strength } );
                }
            }
        }
}

}   // namespace coldgold
