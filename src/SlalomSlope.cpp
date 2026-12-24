/**
 * @file SlalomSlope.cpp
 * @brief The slalom slope: ground, course setting, poles, scenery.
 * @author Rene Weller
 */
#include "SlalomSlope.h"

#include "Boards.h"
#include "Lang.h"
#include "Props.h"

#include <algorithm>
#include <cmath>

namespace coldgold
{

namespace
{

constexpr float PassGap = 0.32f;      ///< the computer's line passes a turning pole this far out (m, the feet's middle)
constexpr float Overshoot = 0.32f;    ///< ... aimed this much further out (it cuts its turns a little)
constexpr float FlushSwing = 0.68f;   ///< how far the line swings out beside a vertical's poles (m)
constexpr float PoleHeight = 1.85f;   ///< a slalom pole above the snow (m)
constexpr float Stiffness = 95.0f;    ///< the hinge's spring (1/s^2: about 1.5 swings a second)
constexpr float Damping = 3.2f;       ///< ... and its damping (1/s: a few wobbles)
constexpr float MaxTilt = 1.35f;      ///< a knocked pole lies down at most this far (rad)

/**
 * @brief Where the line between two extremes (two arcs) has come a share of the way across.
 * @param[in] f  the share (0..1)
 * @return the share of the way along
 */
float crossing( float f )
{
    f = clampf( f, 0.0f, 1.0f );
    return f < 0.5f ? std::sqrt( f * 0.5f ) : 1.0f - std::sqrt( ( 1.0f - f ) * 0.5f );
}

}   // namespace

const std::vector<SlopeSpecS> &slalomSlopes()
{
    // A World Cup slalom: 160 to 220 m of height, about half a kilometre, 55 to 70 gates, runs of 45 to 60 s.
    static const std::vector<SlopeSpecS> slopes = {
        { "Gamskar", "190 m H\xC3\xB6he \xC2\xB7 der Klassiker in der Sonne",
          "190 m drop \xC2\xB7 the classic in the sunshine", 190.0f, 20.5f, 4.0f, 0.42f, 19.0f, 6.0f, W_DAY, 0.45f,
          11, 1, nullptr, "Hochalpen, AUT" },
        { "Eiswand", "215 m \xC2\xB7 steil und eisig \xC2\xB7 wechselhaft",
          "215 m \xC2\xB7 steep and icy \xC2\xB7 sun and clouds", 215.0f, 23.5f, 5.0f, 0.55f, 17.0f, 4.0f, W_CHANGING,
          0.35f, 23, 1, nullptr, "Dolomiten, ITA" },
        { "Sternenkessel", "200 m \xC2\xB7 Nachtslalom unter Flutlicht vor 40 000 Fans",
          "200 m \xC2\xB7 night slalom under floodlights before 40,000 fans", 200.0f, 21.0f, 5.5f, 0.74f, 21.0f, 3.0f,
          W_NIGHT, 1.0f, 37, 1, nullptr, "Talstadt, SUI" },
        { "L\xC3\xA4rchenwald", "165 m \xC2\xB7 flach und fl\xC3\xBCssig \xC2\xB7 im Schneefall",
          "165 m \xC2\xB7 gentle and flowing \xC2\xB7 in falling snow", 165.0f, 18.0f, 3.0f, 0.30f, 20.0f, 8.0f, W_SNOW,
          0.3f, 51, 1, nullptr, "Voralpen, GER" },
        // Round 5: eight more slopes, each in a resort of the pool (its panorama, village, forest, snow and light).
        { "Granitrinne", "205 m \xC2\xB7 steil im Granit \xC2\xB7 Tatra", "205 m \xC2\xB7 steep in the granite \xC2\xB7 Tatra", 205.0f, 22.0f,
          4.5f, 0.48f, 16.0f, 5.0f, W_CHANGING, 0.4f, 83, 1, "skalna_hala" },
        { "Fjordhang", "170 m \xC2\xB7 weit \xC2\xB7 \xC3\xBC" "ber dem Fjord", "170 m \xC2\xB7 wide \xC2\xB7 above the fjord", 170.0f, 18.5f, 3.0f,
          0.35f, 21.0f, 7.0f, W_DAY, 0.35f, 89, 1, "blaafjell" },
        { "Polarflut", "195 m \xC2\xB7 Nachtslalom im Norden \xC2\xB7 Flutlicht", "195 m \xC2\xB7 night slalom in the north \xC2\xB7 floodlights",
          195.0f, 20.0f, 4.0f, 0.6f, 19.0f, 4.0f, W_NIGHT, 0.6f, 101, 1, "havrelund" },
        { "Mammutkamm", "218 m \xC2\xB7 die gr\xC3\xB6\xC3\x9F" "te H\xC3\xB6he \xC2\xB7 Rocky Mountains", "218 m \xC2\xB7 the biggest drop \xC2\xB7 Rocky Mountains",
          218.0f, 23.0f, 5.0f, 0.5f, 18.0f, 4.0f, W_CHANGING, 0.5f, 109, 1, "cedar_flats" },
        { "Pyren\xC3\xA4" "enwand", "185 m \xC2\xB7 im Abendlicht \xC2\xB7 Pyren\xC3\xA4" "en", "185 m \xC2\xB7 in the evening light \xC2\xB7 Pyrenees", 185.0f,
          21.0f, 3.5f, 0.4f, 17.0f, 6.0f, W_SUNSET, 0.4f, 127, 1, "estany_blau" },
        { "Nebelhang", "175 m \xC2\xB7 Nebel im Tal \xC2\xB7 Karpaten", "175 m \xC2\xB7 fog in the valley \xC2\xB7 Carpathians", 175.0f, 19.0f,
          3.2f, 0.33f, 20.0f, 8.0f, W_FOG, 0.3f, 139, 1, "jodlowa_polana" },
        { "Stadtslalom", "160 m \xC2\xB7 mitten in der Gro\xC3\x9F" "stadt \xC2\xB7 unter Flutlicht", "160 m \xC2\xB7 in the big city \xC2\xB7 under floodlights",
          160.0f, 19.5f, 3.0f, 0.5f, 22.0f, 3.0f, W_NIGHT, 0.9f, 157, 1, "metropol_nord" },
        { "Morgenrot", "198 m \xC2\xB7 erstes Licht \xC2\xB7 Hochalpen", "198 m \xC2\xB7 first light \xC2\xB7 High Alps", 198.0f, 21.5f, 4.2f,
          0.58f, 18.0f, 5.0f, W_SUNRISE, 0.45f, 179, 1, "val_marmotte" },
    };
    return slopes;
}

const std::vector<SlopeSpecS> &parallelSlopes()
{
    // Two courses side by side, a heat of 20 to 25 s.
    static const std::vector<SlopeSpecS> slopes = {
        { "Stadthang", "90 m H\xC3\xB6he \xC2\xB7 zwei Kurse nebeneinander \xC2\xB7 in der Abendsonne",
          "90 m drop \xC2\xB7 two courses side by side \xC2\xB7 in the evening sun", 90.0f, 19.5f, 3.0f, 0.5f, 20.0f,
          0.0f, W_SUNSET, 0.7f, 61, 1, nullptr, "Talstadt, SUI" },
        { "Flutlichtarena",
          "92 m \xC2\xB7 Parallel unter Flutlicht \xC2\xB7 volle Trib\xC3\xBC"
          "nen",
          "92 m \xC2\xB7 parallel under floodlights \xC2\xB7 packed stands", 92.0f, 20.5f, 3.5f, 0.6f, 20.0f, 0.0f,
          W_NIGHT, 1.0f, 73, 1, nullptr, "Gro\xC3\x9F" "stadt, GER" },
        // Round 5: ten more, short and quick, each in a resort of the pool.
        { "Altstadtkurs", "85 m \xC2\xB7 zwei Kurse am Stadtrand \xC2\xB7 sonnig", "85 m \xC2\xB7 two courses at the edge of town \xC2\xB7 sunny", 85.0f,
          19.0f, 3.0f, 0.5f, 20.0f, 0.0f, W_DAY, 0.6f, 191, 1, "eisenbach" },
        { "Seepromenade", "95 m \xC2\xB7 am See \xC2\xB7 Abendsonne", "95 m \xC2\xB7 by the lake \xC2\xB7 evening sun", 95.0f, 20.0f, 3.2f, 0.5f,
          20.0f, 0.0f, W_SUNSET, 0.7f, 193, 1, "lakefront_city" },
        { "Hafenhang", "88 m \xC2\xB7 Schneefall am Hafen \xC2\xB7 Fjord", "88 m \xC2\xB7 snowfall at the harbour \xC2\xB7 fjord", 88.0f, 19.5f,
          3.0f, 0.45f, 20.0f, 0.0f, W_SNOW, 0.5f, 197, 1, "ytterhavn" },
        { "Kuppelparallel", "98 m \xC2\xB7 Nacht unter der Kuppel \xC2\xB7 volle R\xC3\xA4nge", "98 m \xC2\xB7 night under the dome \xC2\xB7 packed stands", 98.0f,
          21.0f, 3.5f, 0.55f, 20.0f, 0.0f, W_NIGHT, 1.0f, 199, 1, "kitamachi_dome" },
        { "Silberstollen", "100 m \xC2\xB7 wechselhaft \xC2\xB7 Rocky Mountains", "100 m \xC2\xB7 changeable \xC2\xB7 Rocky Mountains", 100.0f, 20.5f,
          3.0f, 0.5f, 20.0f, 0.0f, W_CHANGING, 0.5f, 211, 1, "cedar_flats" },
        { "Winterwald", "82 m \xC2\xB7 im Schneewald \xC2\xB7 Japan", "82 m \xC2\xB7 in the snow forest \xC2\xB7 Japan", 82.0f, 18.0f, 2.8f,
          0.5f, 20.0f, 0.0f, W_SNOW, 0.4f, 223, 1, "fuyunomori" },
        { "Birkenufer", "90 m \xC2\xB7 Sonnenaufgang \xC2\xB7 Finnland", "90 m \xC2\xB7 sunrise \xC2\xB7 Finland", 90.0f, 19.5f, 3.0f, 0.5f, 20.0f,
          0.0f, W_SUNRISE, 0.45f, 227, 1, "koivuranta" },
        { "Dorfparallel", "86 m \xC2\xB7 mitten im Dorf \xC2\xB7 Nebel", "86 m \xC2\xB7 in the middle of the village \xC2\xB7 fog", 86.0f, 19.0f,
          3.0f, 0.5f, 20.0f, 0.0f, W_FOG, 0.55f, 229, 1, "gruenau" },
        { "Almwiese", "92 m \xC2\xB7 auf der Alm \xC2\xB7 sonnig", "92 m \xC2\xB7 on the alp \xC2\xB7 sunny", 92.0f, 20.0f, 3.0f, 0.5f, 20.0f,
          0.0f, W_DAY, 0.5f, 233, 1, "almrausch" },
        { "Mondparallel", "94 m \xC2\xB7 Mondnacht in der Tatra \xC2\xB7 Flutlicht", "94 m \xC2\xB7 moonlit night in the Tatra \xC2\xB7 floodlights",
          94.0f, 20.0f, 3.2f, 0.5f, 20.0f, 0.0f, W_NIGHT, 0.85f, 239, 1, "skalni_sedlo" },
    };
    return slopes;
}

const char *SlopeSpecS::note() const
{
    return L( m_note, m_noteEn );
}

SlalomSlope::~SlalomSlope()
{
    unloadMeshes();
}

void SlalomSlope::unloadMeshes()
{
    if ( !m_meshes ) return;
    for ( Mesh *m : { &m_piste, &m_sides, &m_far, &m_trees, &m_props, &m_lamps, &m_pole, &m_signs } )
        if ( m->vertexCount ) UnloadMesh( *m );
    m_dress.unload();
    m_fans.unload();
    m_tv.unload();
    m_people.unload();
    m_meshes = false;
}

void SlalomSlope::build( const SlopeSpecS &spec, bool parallel, int run, bool meshes, int quality )
{
    unloadMeshes();
    m_spec = spec;
    m_resortS = alpineResort( spec.m_resort );
    m_quality = std::clamp( quality, 0, 2 );
    m_parallel = parallel;
    sample();
    setRun( run );
    if ( meshes ) buildMeshes();
}

void SlalomSlope::setRun( int run )
{
    m_run = run;
    m_poles.clear();
    for ( int lane = 0; lane < lanes(); ++lane ) setCourse( lane );
}

float SlalomSlope::slopeDegrees( float x ) const
{
    const SlopeSpecS &s = m_spec;
    const float       seed = static_cast<float>( s.m_seed % 97u );
    // Rolls and dips of the slope, and its steep pitch.
    float       a = s.m_slope + 2.0f * std::sin( x / 47.0f + seed ) + 1.2f * std::sin( x / 19.0f + 2.0f * seed );
    const float u = ( x / m_finish - s.m_pitchAt ) / 0.11f;
    a += s.m_pitch * std::exp( -u * u );
    // Out of the start house: a short, steep ramp easing into the slope.
    if ( x < 20.0f ) a = lerpf( std::max( a, s.m_slope + 8.0f ), a, smooth01( x / 20.0f ) );
    // Into the finish the slope eases off; beyond the line the run-out flattens and rises a little, to stop on.
    if ( x > m_finish - 30.0f ) a = lerpf( a, std::min( a, 14.0f ), smooth01( ( x - ( m_finish - 30.0f ) ) / 26.0f ) );
    if ( x > m_finish ) a = lerpf( std::min( a, 14.0f ), -3.0f, smooth01( ( x - m_finish ) / 40.0f ) );
    return a;
}

void SlalomSlope::sample()
{
    // The finish line where the slope has dropped its height: found in a few rounds (the finish shapes the profile).
    m_finish = m_spec.m_drop / std::tan( m_spec.m_slope * DegToRad );
    for ( int round = 0; round < 8; ++round )
    {
        double y = 0.0;
        for ( float x = 0.0f; x < m_finish; x += 0.5f )
            y += std::tan( slopeDegrees( x + 0.25f ) * DegToRad ) * std::min( 0.5f, m_finish - x );
        m_finish *= m_spec.m_drop / static_cast<float>( y );
    }
    m_end = m_finish + 115.0f;
    const int n = static_cast<int>( m_end ) + 3;
    m_y.assign( n, 0.0f );
    m_z.assign( n, 0.0f );
    m_hw.assign( n, 0.0f );
    double      y = 0.0;
    const float phase = static_cast<float>( m_spec.m_seed % 13u );
    for ( int i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i );
        m_y[i] = static_cast<float>( y );
        y -= 0.5 *
             ( std::tan( slopeDegrees( x + 0.25f ) * DegToRad ) + std::tan( slopeDegrees( x + 0.75f ) * DegToRad ) );
        // The slope's line bends a little across the mountain; straight into the finish arena.
        const float calm = 1.0f - smooth01( ( x - ( m_finish - 120.0f ) ) / 100.0f );
        m_z[i] = m_spec.m_swing * ( std::sin( x / 150.0f + phase ) - std::sin( phase ) ) * calm;
        // The piste opens wide into the arena.
        m_hw[i] = m_spec.m_width + 1.5f * std::sin( x / 83.0f + phase ) +
                  16.0f * smooth01( ( x - m_finish + 25.0f ) / 45.0f );
    }
}

float SlalomSlope::courseY( float x ) const
{
    if ( x < 0.0f ) return m_y[0] + ( -x ) * 0.62f;
    // Beyond the finish arena the ground falls away into the valley, and across it rise the mountains opposite.
    const float f = std::min( x, static_cast<float>( m_y.size() - 2 ) );
    const int   i = static_cast<int>( f );
    const float u = std::max( 0.0f, x - f );
    return lerpf( m_y[i], m_y[i + 1], f - i ) - 0.16f * std::min( u, 700.0f ) + 0.45f * std::max( 0.0f, u - 1100.0f );
}

float SlalomSlope::courseZ( float x ) const
{
    const float f = clampf( x, 0.0f, static_cast<float>( m_z.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_z[i], m_z[i + 1], f - i );
}

float SlalomSlope::halfWidth( float x ) const
{
    const float f = clampf( x, 0.0f, static_cast<float>( m_hw.size() - 2 ) );
    const int   i = static_cast<int>( f );
    return lerpf( m_hw[i], m_hw[i + 1], f - i );
}

float SlalomSlope::height( float x, float z ) const
{
    // The piste a shallow bowl, the banks rising beside it into hills and mountains (as on the downhill's mountain).
    const float v = z - courseZ( x );
    const float hw = halfWidth( x ) + 2.0f;
    const float a = std::fabs( v );
    const float bowl = 0.0010f * std::min( a, hw ) * std::min( a, hw );
    const float y = courseY( x ) + bowl;
    if ( a <= hw ) return y;
    const float d = a - hw;
    // The banks rise gently: the slope lies on a wooded mountainside, ridges and gullies beside it, the high
    // mountains far off across the valley (no wall round the short slope).
    const float rise = 0.10f * d + 0.00025f * std::min( d, 800.0f ) * std::min( d, 800.0f );
    const float hills =
        ( fbm( x * 0.004f + 2.0f, z * 0.004f - 1.0f ) - 0.5f ) * 400.0f * smooth01( ( d - 300.0f ) / 900.0f );
    const float bumps = ( fbm( x * 0.012f, z * 0.012f ) - 0.5f ) * 40.0f * smooth01( d / 80.0f );
    const float small = ( fbm( x * 0.05f, z * 0.05f ) - 0.5f ) * 4.0f * smooth01( d / 12.0f );
    float       h = y + rise + hills + bumps + small;
    if ( m_resortS )
    {
        // The resort's village stands on a bench beside and beyond the finish arena: the land there levels out (a terrace
        // above the valley), so chalets and hotels can sit on it.
        const float along = smooth01( ( x - ( m_end + 5.0f ) ) / 50.0f ) * ( 1.0f - smooth01( ( x - ( m_end + 520.0f ) ) / 90.0f ) );
        const float across = smooth01( ( d - 12.0f ) / 30.0f ) * ( 1.0f - smooth01( ( d - 330.0f ) / 120.0f ) );
        const float level = courseY( m_end + 40.0f ) + 5.0f - 0.02f * ( x - m_end ) + 0.004f * std::min( d, 200.0f );
        h = lerpf( h, level, along * across );
    }
    return h;
}

Vector3 SlalomSlope::normal( float x, float z ) const
{
    const float e = 0.5f;
    const float dx = ( height( x + e, z ) - height( x - e, z ) ) / ( 2.0f * e );
    const float dz = ( height( x, z + e ) - height( x, z - e ) ) / ( 2.0f * e );
    return Vector3Normalize( Vector3{ -dx, 1.0f, -dz } );
}

float SlalomSlope::lineZ( int lane, float x ) const
{
    const std::vector<Vector2> &l = m_line[lane];
    if ( l.empty() ) return courseZ( x ) + laneOffset( lane );
    if ( x <= l.front().x ) return l.front().y;
    if ( x >= l.back().x ) return l.back().y;
    const auto    it = std::upper_bound( l.begin(), l.end(), x, []( float v, const Vector2 &p ) { return v < p.x; } );
    const size_t  i = static_cast<size_t>( it - l.begin() );
    const Vector2 a = l[i - 1], b = l[i];
    // Two arcs of one radius, out of one turn and into the next (half the way each).
    const float u = ( x - a.x ) / std::max( b.x - a.x, 1e-3f );
    const float s = u < 0.5f ? 2.0f * u * u : 1.0f - 2.0f * ( 1.0f - u ) * ( 1.0f - u );
    return lerpf( a.y, b.y, s );
}

void SlalomSlope::setCourse( int lane )
{
    std::vector<SlalomGateS> &gates = m_gates[lane];
    std::vector<TurnS>       &turns = m_turns[lane];
    std::vector<Vector2>     &line = m_line[lane];
    const float               off = laneOffset( lane );
    // The same setting on both parallel courses: the seed knows only the slope and the run.
    const unsigned seed = m_spec.m_seed * 7919u + static_cast<unsigned>( m_run ) * 104729u + ( m_parallel ? 31u : 0u );
    // How far the line swings out to each side: a little further where it is steep (turned further across, the
    // racers hold their speed); the turning poles in turn a metre or so either side of the middle.
    auto        amp = [&]( float x ) { return clampf( 1.0f + 0.02f * ( slopeDegrees( x ) - 18.0f ), 0.95f, 1.15f ); };
    const float top = 21.0f, bottom = m_finish - 16.0f;
    // 56 to 60 gates for the slalom (the World Cup's 55 to 70), a steady rhythm of about ten metres for the parallel.
    const int target = m_parallel
                           ? static_cast<int>( std::lround( ( bottom - top ) / 9.8f ) ) + 1
                           : 56 + static_cast<int>( ( m_spec.m_seed + static_cast<unsigned>( m_run ) * 3u ) % 5u );

    struct PlanS
    {
        FigureE m_figure;   ///< the figure
        int     m_gates;    ///< its closed gates
    };
    auto setting = [&]( float spacing )
    {
        Rng rng( seed );
        gates.clear();
        turns.clear();
        line.clear();
        std::vector<PlanS> plan;
        if ( m_parallel )
            plan = { { FigureE::DELAY, 0 } };
        else
        {
            plan = { { FigureE::HAIRPIN, 2 },
                     { FigureE::HAIRPIN, 2 },
                     { FigureE::HAIRPIN, 2 },
                     { FigureE::FLUSH, 3 },
                     { FigureE::FLUSH, rng.uniform() < 0.5f ? 4 : 3 },
                     { FigureE::DELAY, 0 },
                     { FigureE::DELAY, 0 } };
            for ( int i = static_cast<int>( plan.size() ) - 1; i > 0; --i )
                std::swap( plan[i], plan[rng.below( i + 1 )] );
        }
        // The setter's middle: the slope's line, wandering a little across (the parallel courses stay side by side).
        const float wanderA = m_parallel ? 0.0f : rng.range( 1.0f, 2.5f ), wanderP = rng.range( 0.0f, 6.28f );
        auto        centre = [&]( float x ) { return courseZ( x ) + off + wanderA * std::sin( x / 65.0f + wanderP ); };
        bool        red = rng.uniform() < 0.5f;
        auto        colour = [&]()
        {
            const bool c = m_parallel ? lane == 0 : red;
            red = !red;
            return c;
        };
        auto addPoles = [&]( SlalomGateS &g )
        {
            g.m_pole = static_cast<int>( m_poles.size() );
            for ( Vector2 p : { g.m_a, g.m_b } )
            {
                PoleS pole;
                pole.m_base = { p.x, height( p.x, p.y ), p.y };
                pole.m_red = g.m_red;
                pole.m_lane = lane;
                m_poles.push_back( pole );
            }
        };
        // An open gate at an extreme of the line: the turning pole inside it, the outside pole 4 to 6 m further out.
        auto open = [&]( float x, float z, int side, FigureE figure )
        {
            SlalomGateS g;
            g.m_a = { x, z - side * PassGap };
            g.m_b = { x, g.m_a.y + side * rng.range( 4.2f, 5.6f ) };
            g.m_side = side;
            g.m_red = colour();
            g.m_figure = figure;
            addPoles( g );
            gates.push_back( g );
            TurnS t;
            t.m_x = x;
            t.m_pole = g.m_a;
            t.m_dir = -side;
            t.m_gate = static_cast<int>( gates.size() ) - 1;
            turns.push_back( t );
            line.push_back( { x, z + side * Overshoot } );
        };
        line.push_back( { 0.0f, courseZ( 0.0f ) + off } );
        int   side = rng.uniform() < 0.5f ? 1 : -1;
        float ex = top, ez = centre( ex ) + side * amp( ex );
        open( ex, ez, side, FigureE::OPEN );
        int    since = 0, gap = 2 + rng.below( 3 );
        size_t next = 0;
        for ( ;; )
        {
            const bool    due = next < plan.size() && since >= gap;
            const FigureE f = due ? plan[next].m_figure : FigureE::OPEN;
            const int     n = due ? plan[next].m_gates : 0;
            const float   need = f == FigureE::OPEN ? spacing : f == FigureE::DELAY ? spacing * 1.7f : n * 6.3f + 10.0f;
            if ( ex + need > bottom ) break;
            if ( f == FigureE::OPEN || f == FigureE::DELAY )
            {
                const bool  delay = f == FigureE::DELAY;
                const float nx = ex + spacing * ( delay ? rng.range( 1.55f, 1.75f ) : rng.range( 0.93f, 1.07f ) );
                side = -side;
                ex = nx;
                ez = centre( nx ) + side * ( amp( nx ) + ( delay ? rng.range( 1.4f, 1.9f ) : 0.0f ) );
                open( ex, ez, side, f );
                if ( delay )
                {
                    since = 0;
                    gap = 3 + rng.below( 3 );
                    ++next;
                }
                else
                    ++since;
                continue;
            }
            // Closed gates in a row down the fall line: the racer comes from an extreme on `side`, crosses the first
            // away from it, swings out beside the poles between them (a tight turn round each pair), and leaves on
            // the side of the last crossing for an open gate. Each gate 5 to 5.6 m long, 0.8 m between them.
            const float c = rng.range( 5.9f, 6.3f ), len = c - 0.8f;
            const float zf = centre( ex + 8.0f );
            const float a0 = std::fabs( ez - zf );
            // Where the half cosines from the extreme before and to the turn after cross the poles' line.
            const float in = crossing( a0 / ( a0 + FlushSwing ) );
            const float first = ex + ( c * 0.5f / ( 1.0f - in ) ) * in;
            int         dir = -side;
            for ( int j = 0; j < n; ++j )
            {
                const float xc = first + j * c;
                SlalomGateS g;
                g.m_a = { xc - len * 0.5f, zf };
                g.m_b = { xc + len * 0.5f, zf };
                g.m_side = dir;
                g.m_closed = true;
                g.m_red = colour();
                g.m_figure = n == 2 ? FigureE::HAIRPIN : FigureE::FLUSH;
                addPoles( g );
                gates.push_back( g );
                if ( j + 1 < n )
                {
                    // The turn round the pair of poles between this gate and the next.
                    TurnS t;
                    t.m_x = xc + c * 0.5f;
                    t.m_pole = { xc + c * 0.5f, zf };
                    t.m_dir = -dir;
                    t.m_gate = static_cast<int>( gates.size() ) - 1;
                    turns.push_back( t );
                    line.push_back( { t.m_x, zf + dir * ( FlushSwing + Overshoot * 0.5f ) } );
                    dir = -dir;
                }
            }
            // Out of it to an open gate on the side of the last crossing.
            side = dir;
            const float last = first + ( n - 1 ) * c;
            const float a1 = amp( last + 8.0f );
            const float out = crossing( FlushSwing / ( FlushSwing + a1 ) );
            ex = last - c * 0.5f + ( c * 0.5f ) / std::max( out, 0.2f );
            ez = zf + side * a1;
            open( ex, ez, side, FigureE::OPEN );
            since = 0;
            gap = 3 + rng.below( 3 );
            ++next;
        }
        line.push_back( { m_finish + 40.0f, centre( m_finish ) } );
    };
    // The rhythm found so that the gates come to the number wanted.
    float        spacing = m_parallel ? 9.8f : 8.6f;
    const size_t poles = m_poles.size();
    for ( int round = 0; round < 14; ++round )
    {
        m_poles.resize( poles );
        setting( spacing );
        const int count = static_cast<int>( gates.size() );
        if ( std::abs( count - target ) <= 1 ) break;
        spacing *= clampf( static_cast<float>( count ) / static_cast<float>( target ), 0.9f, 1.1f );
        spacing = clampf( spacing, 7.6f, 12.0f );
    }
}

void SlalomSlope::knock( int pole, Vector2 dir, float strength )
{
    if ( pole < 0 || pole >= static_cast<int>( m_poles.size() ) ) return;
    PoleS &p = m_poles[pole];
    p.m_spin = p.m_spin + dir * strength;
}

void SlalomSlope::updatePoles( float dt )
{
    // A pole on its spring hinge: knocked down, it swings back up and wobbles out. Only the moving ones are stepped.
    const float h = std::min( dt, 1.0f / 30.0f );
    for ( PoleS &p : m_poles )
    {
        if ( std::fabs( p.m_tilt.x ) + std::fabs( p.m_tilt.y ) + std::fabs( p.m_spin.x ) + std::fabs( p.m_spin.y ) <
             1e-4f )
            continue;
        for ( int k = 0; k < 4; ++k )
        {
            const float s = h * 0.25f;
            p.m_spin = p.m_spin + ( p.m_tilt * -Stiffness - p.m_spin * Damping ) * s;
            p.m_tilt = p.m_tilt + p.m_spin * s;
            const float t = Vector2Length( p.m_tilt );
            if ( t > MaxTilt )
            {
                // Lying on the snow: it stops there, its swing outward gone.
                const Vector2 d = p.m_tilt * ( 1.0f / t );
                p.m_tilt = d * MaxTilt;
                const float out = Vector2DotProduct( p.m_spin, d );
                if ( out > 0.0f ) p.m_spin = p.m_spin - d * out;
            }
        }
        if ( Vector2Length( p.m_tilt ) < 0.002f && Vector2Length( p.m_spin ) < 0.01f )
            p.m_tilt = p.m_spin = { 0.0f, 0.0f };
    }
}

void SlalomSlope::setLamps( Renderer &r ) const
{
    r.setLampZone( m_zone.x, m_zone.y, m_zone.z, 45.0f );
    r.setFloods( m_floods );
    r.setMarks( m_finish, 0.0f, 0.0f, 0.0f );
}

void SlalomSlope::setPanorama( Renderer &r ) const
{
    // By the slope (its seed): the classic below glaciers, the icy wall under pale towers, the night arena above a
    // valley town, the gentle slope in the larches before the foothills; the parallel slopes in town and arena.
    if ( m_resortS )
    {
        r.setPanorama( m_resortS->m_panorama, m_panoramaY, m_resortS->m_panoramaTurn );
        return;
    }
    int id = P_ALPINE;
    switch ( m_spec.m_seed )
    {
    case 23: id = P_DOLOMITES; break;
    case 37:
    case 61: id = P_VALLEY; break;
    case 51:
    case 73: id = P_PREALPS; break;
    default: break;
    }
    r.setPanorama( id, m_panoramaY, 0.37f * static_cast<float>( m_spec.m_seed ) );
}

void SlalomSlope::drawScenery( Renderer &r, const Figure &figure, bool fans ) const
{
    if ( !m_meshes ) return;
    r.draw( m_far, SurfaceE::SNOW );
    r.draw( m_sides, SurfaceE::SNOW );
    r.draw( m_piste, SurfaceE::PISTE );
    r.draw( m_trees, SurfaceE::TREE );
    if ( m_resortS ) m_dress.draw( r );
    r.draw( m_props, SurfaceE::BUILT );
    r.draw( m_signs, SurfaceE::SIGN );
    r.draw( m_lamps, SurfaceE::GLOW );
    if ( fans )
    {
        m_fans.draw( r, figure );
        m_people.draw( r, figure );
    }
    m_tv.draw( r );
}

void SlalomSlope::drawPoles( Renderer &r, float x0, float x1 ) const
{
    if ( !m_meshes ) return;
    const Color red = { 220, 32, 36, 255 }, blue = { 30, 80, 215, 255 };
    for ( const PoleS &p : m_poles )
    {
        if ( p.m_base.x < x0 || p.m_base.x > x1 ) continue;
        Matrix      m = MatrixTranslate( p.m_base.x, p.m_base.y, p.m_base.z );
        const float t = Vector2Length( p.m_tilt );
        if ( t > 1e-4f )
        {
            // Leaning towards the tilt's direction: turned about the horizontal axis across it, at the hinge.
            const Vector3 axis = Vector3Normalize( Vector3{ p.m_tilt.y, 0.0f, -p.m_tilt.x } );
            m = MatrixMultiply( MatrixRotate( axis, t ), m );
        }
        r.draw( m_pole, SurfaceE::PLAIN, m, p.m_red ? red : blue );
    }
}

void SlalomSlope::buildMeshes()
{
    m_meshes = true;
    const Color snow = m_resortS ? m_resortS->m_snow : Color{ 244, 247, 252, 255 };
    auto        vtx = [&]( MeshBuilder &mb, float x, float v, bool piste )
    {
        const float   z = courseZ( x ) + v;
        const Vector3 p = { x, height( x, z ), z };
        const Vector3 n = normal( x, z );
        if ( piste )
            mb.vertex2( p, n, snow, { x, v }, { halfWidth( x ), 0.0f } );
        else
        {
            const float rock = smooth01( ( 0.78f - n.y ) / 0.18f );
            mb.vertex( p, n, mixColor( snow, { 110, 108, 114, 255 }, rock ) );
        }
    };
    // The piste and the snow beside it: strips along the slope, 2 m long, finer across where the racers are.
    MeshBuilder piste, sides;
    const float across[] = { -1.12f, -1.0f, -0.8f, -0.6f, -0.4f, -0.2f, 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f, 1.12f };
    const int   na = static_cast<int>( sizeof( across ) / sizeof( across[0] ) );
    const float beside[] = { 3.0f, 6.0f, 10.0f, 16.0f, 25.0f, 38.0f, 55.0f, 80.0f, 110.0f, 145.0f, 185.0f };
    for ( float x = -40.0f; x < m_end - 2.0f; x += 2.0f )
    {
        const float x1 = x + 2.0f;
        for ( int j = 0; j + 1 < na; ++j )
        {
            auto v = [&]( float px, int k ) { return across[k] * ( halfWidth( px ) + 2.0f ); };
            vtx( piste, x, v( x, j ), true );
            vtx( piste, x1, v( x1, j + 1 ), true );
            vtx( piste, x1, v( x1, j ), true );
            vtx( piste, x, v( x, j ), true );
            vtx( piste, x, v( x, j + 1 ), true );
            vtx( piste, x1, v( x1, j + 1 ), true );
        }
        for ( float side : { -1.0f, 1.0f } )
            for ( int j = 0; j + 1 < 11; ++j )
            {
                auto v = [&]( float px, int k )
                { return side * ( halfWidth( px ) + 2.0f + beside[k] - 3.0f + ( k == 0 ? 0.3f : 0.0f ) ); };
                const int a = side > 0 ? j : j + 1, b = side > 0 ? j + 1 : j;
                vtx( sides, x, v( x, a ), false );
                vtx( sides, x1, v( x1, b ), false );
                vtx( sides, x1, v( x1, a ), false );
                vtx( sides, x, v( x, a ), false );
                vtx( sides, x, v( x, b ), false );
                vtx( sides, x1, v( x1, b ), false );
            }
    }
    m_piste = piste.build();
    m_sides = sides.build();

    // The mountains around: a coarse grid of the same ground, sunk where the strips lie.
    MeshBuilder far;
    const float step = 60.0f;
    auto        farY = [&]( float x, float z )
    {
        float y = height( x, z );
        if ( std::fabs( z - courseZ( x ) ) < halfWidth( x ) + 180.0f && x > -40.0f && x < m_end ) y -= 12.0f;
        return y;
    };
    for ( float x = -1500.0f; x < m_end + 1500.0f; x += step )
        for ( float z = -2800.0f; z < 2800.0f; z += step )
        {
            const Vector3 p[4] = { { x, farY( x, z ), z },
                                   { x + step, farY( x + step, z ), z },
                                   { x + step, farY( x + step, z + step ), z + step },
                                   { x, farY( x, z + step ), z + step } };
            const int     order[6] = { 0, 2, 1, 0, 3, 2 };
            for ( int o : order )
            {
                const Vector3 n = normal( p[o].x, p[o].z );
                const float   rock = smooth01( ( 0.82f - n.y ) / 0.2f );
                const float   woods = smooth01( ( fbm( p[o].x * 0.002f, p[o].z * 0.002f ) - 0.45f ) * 6.0f ) *
                                    smooth01( ( courseY( p[o].x ) + 260.0f - p[o].y ) / 150.0f );
                const Color c = mixColor( snow, { 58, 72, 66, 255 }, woods * 0.85f );
                far.vertex( p[o], n, mixColor( c, { 104, 102, 108, 255 }, rock * 0.8f ) );
            }
        }
    m_far = far.build();
    // The mountains painted beyond them: their foot at the rim of these, seen from above the middle of the slope.
    const float mid = m_finish * 0.5f;
    m_panoramaY = panoramaGround(
        { mid, courseY( mid ) + 25.0f, courseZ( mid ) }, 2700.0f, [&]( float x, float z )
        { return x < -1500.0f || x > m_end + 1500.0f || std::fabs( z ) > 2800.0f ? -1e6f : height( x, z ); } );

    // The forest beside the slope (none in the finish arena). In a resort it is the resort's own: its mix, its density;
    // the village, lifts and the rest of its forest stand round the finish (ResortDressing).
    Rng         rng( 4243u + m_spec.m_seed * 17u );
    MeshBuilder trees;
    const float cut = m_resortS ? 0.38f + 0.30f * ( 1.0f - m_resortS->m_treeDensity ) : 0.38f;
    const float lineY = courseY( m_finish ) + ( m_resortS ? m_resortS->m_treeLine : 1e6f );
    for ( float x = -40.0f; x < m_end + 40.0f; x += 7.0f )
        for ( float side : { -1.0f, 1.0f } )
            for ( float v = 12.0f; v < 120.0f; v += 7.5f )
            {
                const float px = x + rng.range( -3.0f, 3.0f );
                const float pv = side * ( halfWidth( px ) + v + rng.range( -3.0f, 3.0f ) );
                const float pz = courseZ( px ) + pv;
                if ( fbm( px * 0.015f + 3.0f, pz * 0.015f ) < cut - 0.08f * smooth01( ( 40.0f - v ) / 30.0f ) )
                    continue;
                if ( px > m_finish - 60.0f * m_spec.m_crowd - 10.0f && std::fabs( pv ) < halfWidth( px ) + 46.0f )
                    continue;
                const float py = height( px, pz );
                if ( m_resortS && py > lineY + 30.0f * ( fbm( px * 0.01f, pz * 0.01f ) - 0.5f ) ) continue;
                if ( m_resortS )
                    addTree( trees, { px, py - 0.3f, pz }, rng.range( 8.0f, 18.0f ), rng, m_resortS->m_mix );
                else
                    addTree( trees, { px, py - 0.3f, pz }, rng.range( 8.0f, 18.0f ), rng );
            }
    m_trees = trees.build();
    if ( m_resortS )
    {
        AlpineAreaS a;
        a.m_ground = [this]( float x, float z ) { return height( x, z ); };
        a.m_courseZ = [this]( float x ) { return courseZ( x ); };
        a.m_courseY = [this]( float x ) { return courseY( x ); };
        a.m_halfWidth = [this]( float x ) { return halfWidth( x ); };
        a.m_from = -40.0f;
        a.m_to = m_end + 10.0f;
        a.m_centreX = m_end + 140.0f;
        a.m_radius = 600.0f;
        a.m_inner = 40.0f;
        a.m_free = 30.0f;
        a.m_arenaX = m_finish + 55.0f;
        a.m_arenaHalfX = 80.0f;
        a.m_arenaHalfZ = 28.0f + 40.0f * m_spec.m_crowd + ( m_parallel ? LaneGap : 0.0f );
        buildAlpineDressing( m_dress, *m_resortS, a, m_quality, night(), m_spec.m_seed );
        const DressStatsS &st = m_dress.stats();
        TraceLog( LOG_INFO, "SLALOM: %s dressing: %d houses %d hotels %d masts %d trees %d lamps", m_spec.m_name, st.m_houses, st.m_hotels,
                  st.m_masts, st.m_trees, st.m_lamps );
    }

    MeshBuilder             props, lamps, signs;
    std::vector<SpectatorS> crowd;
    const Color             steel = { 70, 72, 80, 255 }, white = { 240, 240, 244, 255 };
    const unsigned          seed = m_spec.m_seed;
    // Fences along both edges: low blue and white panels on the slope, advertising boards where the crowd stands.
    const float crowdFrom = m_finish - ( 110.0f + 260.0f * m_spec.m_crowd );
    for ( float x = 6.0f; x < m_finish + 6.0f; x += 4.0f )
        for ( float side : { -1.0f, 1.0f } )
        {
            const float off = halfWidth( x ) + 2.6f, off1 = halfWidth( x + 4.0f ) + 2.6f;
            const float za = courseZ( x ) + side * off, zb = courseZ( x + 4.0f ) + side * off1;
            const float ya = height( x, za ), yb = height( x + 4.0f, zb );
            const bool  boards = x > crowdFrom;
            const float tall = boards ? 1.0f : 1.2f;
            if ( boards )
                addSign( signs, { x, ya + 0.05f, za }, { x + 4.0f, yb + 0.05f, zb }, { 0.0f, tall - 0.05f, 0.0f },
                         signCell( SignE::SPONSOR,
                                   venueSponsor( seed, static_cast<int>( x / 8.0f ) + ( side > 0 ? 2 : 0 ) ) ) );
            else
                props.sheet( { x, ya + 0.05f, za }, { x + 4.0f, yb + 0.05f, zb }, { x + 4.0f, yb + tall, zb },
                             { x, ya + tall, za },
                             static_cast<int>( x / 4.0f ) % 2 ? Color{ 30, 80, 190, 255 } : white );
            props.tube( { x, ya - 0.2f, za }, { x, ya + tall + 0.05f, za }, 0.03f, 4, steel );
            // The crowd behind the boards down the last part of the slope, densest near the finish.
            if ( boards )
            {
                const float dense = smooth01( ( x - crowdFrom ) / 120.0f );
                const int   rows = 1 + static_cast<int>( 3.0f * m_spec.m_crowd * dense + 0.5f );
                for ( int row = 0; row < rows; ++row )
                    for ( float px = x; px < x + 4.0f; px += 0.8f )
                    {
                        if ( rng.uniform() > 0.45f + 0.5f * dense ) continue;
                        const float zz =
                            courseZ( px ) + side * ( halfWidth( px ) + 3.3f + row * 0.85f + rng.range( 0.0f, 0.3f ) );
                        const float   xx = px + rng.range( -0.3f, 0.3f );
                        const Vector3 feet = { xx, height( xx, zz ), zz };
                        addSpectator( crowd, feet, { xx - 12.0f, feet.y, courseZ( xx - 12.0f ) }, rng );
                    }
            }
        }
    // At a night slalom the fans pack the banks of the last pitch too, row above row up the slope beside it (as at
    // the great night races), their flares burning among them.
    if ( m_spec.m_crowd > 0.75f )
        for ( float x = m_finish - 190.0f; x < m_finish - 2.0f; x += 0.8f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float dense = smooth01( ( x - ( m_finish - 190.0f ) ) / 80.0f );
                const int   rows = 4 + static_cast<int>( 9.0f * dense );
                for ( int row = 0; row < rows; ++row )
                {
                    if ( rng.uniform() > 0.8f ) continue;
                    const float xx = x + rng.range( -0.25f, 0.25f );
                    const float zz =
                        courseZ( xx ) + side * ( halfWidth( xx ) + 7.2f + row * 0.9f + rng.range( 0.0f, 0.3f ) );
                    addSpectator( crowd, { xx, height( xx, zz ), zz }, { xx - 12.0f, height( xx, zz ), courseZ( xx - 12.0f ) },
                                  rng );
                }
            }
    // The parallel courses: a coloured line of dye between them, from the start to the finish.
    if ( m_parallel )
        for ( float x = 2.0f; x < m_finish + 1.0f; x += 2.0f )
        {
            const float za = courseZ( x ), zb = courseZ( x + 2.0f );
            const float ya = height( x, za ) + 0.025f, yb = height( x + 2.0f, zb ) + 0.025f;
            props.quad( { x, ya, za - 0.12f }, { x, ya, za + 0.12f }, { x + 2.0f, yb, zb + 0.12f },
                        { x + 2.0f, yb, zb - 0.12f }, { 40, 70, 180, 255 } );
        }

    std::vector<Vector3> fanSpots, fanLook;
    {
        // The start: a wooden hut whose roof reaches out over the gate (two side by side for the parallel slalom),
        // the start wand at the racer's shins, boards down the first metres, flags, officials and fans beside it.
        const float y = courseY( 0.0f ), z = courseZ( 0.0f );
        const Color wood = { 150, 100, 64, 255 }, darkWood = { 100, 70, 48, 255 }, roof = { 62, 64, 74, 255 };
        const Color red = { 200, 28, 38, 255 };
        const float floorY = std::min( height( -8.0f, z ), y - 1.0f );
        const float half = m_parallel ? 2.6f * LaneGap : 5.0f;
        props.box( { -8.0f, 0.5f * ( floorY + y + 3.6f ), z }, { 3.5f, 0, 0 }, { 0, 0.5f * ( y + 3.6f - floorY ), 0 },
                   { 0, 0, half }, wood );
        props.box( { -3.5f, y + 3.85f, z }, { 5.0f, 0, 0 }, { 0, 0.18f, 0 }, { 0, 0, half + 0.8f }, roof );
        for ( int lane = 0; lane < lanes(); ++lane )
        {
            const float zl = z + laneOffset( lane );
            props.box( { -4.52f, y + 1.6f, zl }, { 0.03f, 0, 0 }, { 0, 1.6f, 0 }, { 0, 0, 1.6f }, { 26, 26, 30, 255 } );
            props.box( { -2.0f, y - 0.1f, zl }, { 2.5f, 0, 0 }, { 0, 0.1f, 0 }, { 0, 0, 2.2f },
                       { 238, 242, 248, 255 } );
            props.box( { 1.25f, y + 3.4f, zl }, { 0.06f, 0, 0 }, { 0, 0.32f, 0 }, { 0, 0, 2.0f },
                       m_parallel ? ( lane == 0 ? red : Color{ 30, 70, 190, 255 } ) : red );
            addSign( signs, { 1.32f, y + 3.15f, zl + 2.0f }, { 1.32f, y + 3.15f, zl - 2.0f }, { 0.0f, 0.5f, 0.0f },
                     signCell( SignE::BANNER, B_START ) );
            for ( float s : { -1.0f, 1.0f } )
            {
                props.tube( { 0.45f, y - 0.1f, zl + s * 0.7f }, { 0.45f, y + 0.75f, zl + s * 0.7f }, 0.035f, 6, steel );
                props.cube( { 0.45f, y + 0.78f, zl + s * 0.7f }, { 0.12f, 0.12f, 0.12f }, red );
            }
            props.tube( { 0.45f, y + 0.5f, zl - 0.68f }, { 0.45f, y + 0.5f, zl + 0.68f }, 0.015f, 6,
                        { 230, 230, 235, 255 } );
        }
        for ( float s : { -1.0f, 1.0f } )
            props.tube( { 1.2f, height( 1.2f, z + s * half ) - 0.2f, z + s * half }, { 1.2f, y + 3.7f, z + s * half },
                        0.1f, 6, darkWood );
        for ( float x = -1.0f; x < 22.0f; x += 2.0f )
            for ( float s : { -1.0f, 1.0f } )
            {
                const float wide = ( m_parallel ? LaneGap + 2.6f : 2.4f ) + 0.14f * std::max( 0.0f, x - 2.0f );
                const float za = courseZ( x ) + s * wide;
                const float ya = height( x, za );
                if ( static_cast<int>( x + 1.0f ) % 4 == 0 )
                {
                    const float zc = courseZ( x + 4.0f ) + s * ( wide - 0.14f * std::max( 0.0f, x - 2.0f ) +
                                                                 0.14f * std::max( 0.0f, x + 2.0f ) );
                    addSign( signs, { x, ya + 0.05f, za }, { x + 4.0f, height( x + 4.0f, zc ) + 0.05f, zc },
                             { 0.0f, 0.95f, 0.0f },
                             signCell( SignE::SPONSOR, venueSponsor( seed + 1u, static_cast<int>( x + 1.0f ) / 4 +
                                                                                    ( s > 0.0f ? 1 : 0 ) ) ) );
                }
                props.tube( { x, ya - 0.1f, za }, { x, ya + 1.0f, za }, 0.03f, 4, steel );
                if ( x < 12.0f && rng.uniform() < 0.75f )
                {
                    const float zz = za + s * ( 1.3f + rng.range( 0.0f, 0.5f ) ), xx = x + rng.range( 0.0f, 1.6f );
                    fanSpots.push_back( { xx, height( xx, zz ), zz } );
                    fanLook.push_back( { 0.0f, y + 1.0f, z } );
                }
            }
        static const char *const Codes[] = { "NOR", "AUT", "SUI", "ITA", "SWE", "FRA", "SLO", "GER" };
        for ( int i = 0; i < 4; ++i )
        {
            const float s = i < 2 ? -1.0f : 1.0f, x = -9.0f + ( i % 2 ) * 4.0f, zz = z + s * ( half + 2.5f );
            const float gy = height( x, zz );
            props.tube( { x, gy - 0.2f, zz }, { x, gy + 7.0f, zz }, 0.05f, 5, { 210, 210, 215, 255 } );
            addFlag( signs, { x, gy + 6.9f, zz }, { 1.0f, 0.0f, -0.3f * s }, 1.5f, Codes[( i + seed ) % 8], x + seed );
        }
    }
    {
        // The finish: the arch over the line, the timing board, the stands on both sides of the run-out, at the
        // night slalom a great bowl of them round its end, flares and banners.
        const float x = m_finish, z = courseZ( x ), hw = halfWidth( x ) + 2.0f, y = courseY( x );
        const Color archRed = { 210, 30, 40, 255 };
        props.cube( { x, y + 3.6f, z - hw }, { 1.0f, 7.2f, 1.0f }, archRed );
        props.cube( { x, y + 3.6f, z + hw }, { 1.0f, 7.2f, 1.0f }, archRed );
        props.cube( { x, y + 6.8f, z }, { 1.0f, 1.6f, 2.0f * hw + 1.0f }, { 230, 230, 235, 255 } );
        props.cube( { x - 0.55f, y + 6.8f, z }, { 0.05f, 1.2f, 2.0f * hw - 4.0f }, { 20, 24, 40, 255 } );
        // Over it, facing the racers: ZIEL in the middle, the timekeeper on either side; behind, the event's.
        {
            const float len = 9.0f, half = 0.5f * len;
            addSign( signs, { x - 0.6f, y + 6.25f, z - half }, { x - 0.6f, y + 6.25f, z + half }, { 0.0f, 1.12f, 0.0f },
                     signCell( SignE::BANNER, B_FINISH ) );
            for ( float side : { -1.0f, 1.0f } )
                if ( hw - 2.0f > half + len )
                {
                    const float z0 = z + side * ( half + 0.3f ), z1 = z + side * ( half + 0.3f + len );
                    addSign( signs, { x - 0.6f, y + 6.25f, std::min( z0, z1 ) },
                             { x - 0.6f, y + 6.25f, std::max( z0, z1 ) }, { 0.0f, 1.12f, 0.0f },
                             signCell( SignE::BANNER, B_TIMING ) );
                }
            addSign( signs, { x + 0.51f, y + 6.15f, z - 5.2f }, { x + 0.51f, y + 6.15f, z + 5.2f },
                     { 0.0f, 1.3f, 0.0f }, signCell( SignE::BANNER, B_EVENT ) );
        }
        if ( m_parallel )
        {
            // The two lanes through the finish, red and blue, apart by a board.
            props.box( { x + 15.0f, height( x + 15.0f, z ) + 0.5f, z }, { 30.0f, 0, 0 }, { 0, 0.5f, 0 },
                       { 0, 0, 0.08f }, white );
            for ( int lane = 0; lane < 2; ++lane )
            {
                const float zl = z + laneOffset( lane );
                props.box( { x, y + 5.6f, zl }, { 0.6f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 2.5f },
                           lane == 0 ? Color{ 210, 40, 40, 255 } : Color{ 40, 80, 200, 255 } );
            }
        }
        // The TV: the video wall beside the finish looking up the slope, high over the stand it stands on (it shows
        // the live picture), a crane on the other side of the arch, cameramen on platforms beside the slope,
        // photographers kneeling by the arch.
        {
            const float wz = z + hw + 14.0f;
            m_tv.wall( { x + 40.0f, height( x + 40.0f, wz ), wz }, { -1.0f, 0.0f, 0.0f }, 11.0f, 5.2f, m_spec.m_name );
            const float cz = z - ( hw + 9.0f );
            m_tv.crane( { x + 6.0f, height( x + 6.0f, cz ), cz }, 7.5f,
                        { x - 40.0f, courseY( x - 40.0f ), courseZ( x - 40.0f ) } );
            int k = 0;
            for ( float share : { 0.3f, 0.62f } )
            {
                const float cx = m_finish * share, side = k++ % 2 ? 1.0f : -1.0f;
                const float pz = courseZ( cx ) + side * ( halfWidth( cx ) + 6.0f );
                m_tv.cameraman( { cx, height( cx, pz ), pz },
                                { cx - 30.0f, courseY( cx - 30.0f ), courseZ( cx - 30.0f ) }, 1.6f );
            }
            for ( int i = 0; i < 4; ++i )
            {
                const float px = x + 2.5f + ( i / 2 ) * 2.0f, pz = z + ( i % 2 ? 1.0f : -1.0f ) * ( hw + 1.4f );
                m_tv.photographer( { px, height( px, pz ), pz },
                                   { x - 25.0f, courseY( x - 25.0f ), courseZ( x - 25.0f ) } );
            }
            m_tv.avoid( m_trees );
            m_tv.build();
        }
        const int   rows = 6 + static_cast<int>( 10.0f * m_spec.m_crowd );
        const float x0 = x + 8.0f, x1 = m_end - 10.0f;
        for ( float side : { -1.0f, 1.0f } )
            for ( int r = 0; r < rows; ++r )
            {
                const float zz = z + side * ( hw + 6.0f + r * 0.95f );
                const float top = std::max( height( x0, zz ), height( x1, zz ) ) + 0.45f * ( r + 1 );
                const float bottom = std::min( courseY( x0 ), courseY( x1 ) ) - 2.0f;
                props.box( { 0.5f * ( x0 + x1 ), 0.5f * ( top + bottom ), zz }, { 0.5f * ( x1 - x0 ), 0, 0 },
                           { 0, 0.5f * ( top - bottom ), 0 }, { 0, 0, 0.475f }, { 150, 152, 160, 255 } );
                // The fans' banners hung on the stand's front.
                if ( r == 0 )
                    for ( float bx = x0 + 3.0f; bx + 3.0f < x1; bx += 8.0f )
                        addSign( signs, { bx, top - 0.82f, zz - side * 0.49f },
                                 { bx + 2.6f, top - 0.82f, zz - side * 0.49f }, { 0.0f, 0.65f, 0.0f },
                                 signCell( SignE::FAN, static_cast<int>( bx * 0.37f ) + ( side > 0.0f ? 3 : 0 ) ) );
                for ( float px = x0 + 0.5f; px < x1 - 0.5f; px += 0.75f )
                {
                    if ( rng.uniform() > 0.88f ) continue;
                    const Vector3 feet = { px, top, zz };
                    addSpectator( crowd, feet, { px - 15.0f, top, z }, rng );
                }
            }
        if ( m_spec.m_crowd > 0.75f )
        {
            // The bowl's end: stands across the run-out, facing up the slope.
            const float ze = hw + 6.0f;
            for ( int r = 0; r < rows; ++r )
            {
                const float xx = m_end - 6.0f + r * 0.95f;
                const float top = height( xx, z ) + 0.45f * ( r + 1 ) + 0.4f;
                props.box( { xx, 0.5f * ( top + courseY( xx ) - 2.0f ), z }, { 0.475f, 0, 0 },
                           { 0, 0.5f * ( top - courseY( xx ) + 2.0f ), 0 }, { 0, 0, ze }, { 150, 152, 160, 255 } );
                for ( float pz = z - ze + 0.5f; pz < z + ze - 0.5f; pz += 0.75f )
                    if ( rng.uniform() < 0.9f ) addSpectator( crowd, { xx, top, pz }, { xx - 30.0f, top, z }, rng );
            }
        }
        // The fans in front of the stands, looking up the run-out.
        for ( float px = x + 6.0f; px < x + 60.0f; px += 3.2f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float zz = z + side * ( hw + 3.6f );
                fanSpots.push_back( { px, height( px, zz ), zz } );
                fanLook.push_back( { px - 25.0f, height( px - 25.0f, z ), z } );
            }
    }
    // At night: floodlight masts down both sides, close enough for an even light on the piste, and the arena's;
    // red flares burning in the stands.
    float swing = 0.0f;
    for ( size_t i = 0; i < m_z.size(); ++i ) swing = std::max( swing, std::fabs( m_z[i] ) + m_hw[i] );
    m_zone = { -60.0f, m_end + 40.0f, swing + 30.0f };
    m_floods.clear();
    if ( night() )
    {
        for ( float x = 10.0f; x < m_end; x += 34.0f )
            for ( float side : { -1.0f, 1.0f } )
            {
                const float xx = x + ( side > 0.0f ? 17.0f : 0.0f );
                const float zz = courseZ( xx ) + side * ( halfWidth( xx ) + ( xx > m_finish ? 22.0f : 7.5f ) ),
                            gy = height( xx, zz );
                props.tube( { xx, gy - 0.5f, zz }, { xx, gy + 19.0f, zz }, 0.2f, 6, { 128, 132, 142, 255 } );
                props.box( { xx, gy + 19.2f, zz }, { 1.0f, 0, 0 }, { 0, 0.6f, 0 }, { 0, 0, 0.3f },
                           { 70, 72, 80, 255 } );
                lamps.box( { xx, gy + 19.2f, zz - side * 0.32f }, { 0.9f, 0, 0 }, { 0, 0.5f, 0 }, { 0, 0, 0.02f },
                           { 255, 246, 220, 255 } );
                const float tz = courseZ( xx ) + side * halfWidth( xx ) * 0.35f;
                m_floods.push_back( { { xx, gy + 19.2f, zz - side * 0.4f }, { xx + 3.0f, height( xx + 3.0f, tz ), tz }, 8.0f } );
            }
        if ( m_spec.m_crowd > 0.75f )
            for ( int i = 0; i < 26; ++i )
            {
                const float side = i % 2 ? 1.0f : -1.0f;
                const float px = m_finish + rng.range( 10.0f, m_end - m_finish - 12.0f );
                const float zz = courseZ( px ) + side * ( halfWidth( px ) + 2.0f + rng.range( 7.0f, 16.0f ) );
                const float py =
                    height( px, zz ) +
                    0.45f * ( ( std::fabs( zz - courseZ( px ) ) - halfWidth( px ) - 8.0f ) / 0.95f + 1.0f ) + 1.6f;
                lamps.cube( { px, py, zz }, { 0.18f, 0.25f, 0.18f }, { 255, 70, 40, 255 } );
            }
        if ( m_spec.m_crowd > 0.75f )
            for ( int i = 0; i < 18; ++i )
            {
                const float side = i % 2 ? 1.0f : -1.0f;
                const float px = m_finish - rng.range( 8.0f, 150.0f );
                const float zz = courseZ( px ) + side * ( halfWidth( px ) + 7.5f + rng.range( 1.0f, 8.0f ) );
                lamps.cube( { px, height( px, zz ) + 1.7f, zz }, { 0.16f, 0.22f, 0.16f }, { 255, 70, 40, 255 } );
            }
    }
    m_props = props.build();
    m_signs = signs.build();
    m_lamps = lamps.build();
    m_fans.build( fanSpots, 29u + m_spec.m_seed, fanLook, crowd );
    placePeople();

    // One slalom pole on its hinge: the black spring at the snow, the tube above it (white here, tinted when drawn).
    MeshBuilder pole;
    pole.tube( { 0.0f, -0.15f, 0.0f }, { 0.0f, 0.10f, 0.0f }, 0.028f, 8, { 30, 30, 34, 255 } );
    pole.tube( { 0.0f, 0.10f, 0.0f }, { 0.0f, PoleHeight, 0.0f }, 0.0165f, 8, WHITE );
    pole.tube( { 0.0f, PoleHeight - 0.01f, 0.0f }, { 0.0f, PoleHeight + 0.015f, 0.0f }, 0.017f, 8,
               { 200, 200, 200, 255 } );
    m_pole = pole.build();
}

// ---------------------------------------------------------------------------------------------------------------------
// The people at the edge.

void SlalomSlope::placePeople()
{
    // The starter beside the gate (between the two for the parallel slalom) and a coach across from him; a coach on
    // either side of the run-out; a marshal with a flag beside the slope's middle; a course worker on the slope's edge
    // above the finish, side-slipping between the runs. None of them on the piste.
    m_people.clear();
    m_people.setGround( []( const void *d, float x, float z ) { return static_cast<const SlalomSlope *>( d )->height( x, z ); },
                        this );
    const Color   red = { 200, 40, 44, 255 }, blue = { 30, 70, 150, 255 }, orange = { 235, 120, 30, 255 };
    const float   z0 = courseZ( 0.0f );
    const Vector3 gate = { 0.0f, courseY( 0.0f ), z0 };
    const float   side = m_parallel ? 0.0f : 2.1f;
    m_people.add( SidelineE::STARTER, { 1.1f, 0.0f, z0 + side }, gate, 3u + m_spec.m_seed, red );
    m_people.add( SidelineE::COACH, { 2.2f, 0.0f, z0 - ( m_parallel ? 2.6f * LaneGap - 1.0f : 2.4f ) }, gate,
                  5u + m_spec.m_seed, blue );
    const float fx = m_finish + 14.0f;
    for ( int s = 0; s < 2; ++s )
    {
        const float sd = s == 0 ? 1.0f : -1.0f, x = fx + 3.0f * s;
        m_people.add( SidelineE::COACH, { x, 0.0f, courseZ( x ) + sd * ( halfWidth( x ) - 1.0f ) },
                      { m_finish - 15.0f, courseY( m_finish - 15.0f ), courseZ( m_finish - 15.0f ) }, 11u + s + m_spec.m_seed,
                      s == 0 ? blue : red );
    }
    const float mx = m_finish * 0.55f;
    m_people.add( SidelineE::FLAG, { mx, 0.0f, courseZ( mx ) + halfWidth( mx ) + 2.2f },
                  { mx - 25.0f, courseY( mx - 25.0f ), courseZ( mx - 25.0f ) }, 21u + m_spec.m_seed, orange );
    const float wx = m_finish * 0.72f, wz = courseZ( wx ) - ( halfWidth( wx ) - 1.0f );
    m_people.add( SidelineE::WORKER, { wx, 0.0f, wz },
                  { wx + 30.0f, 0.0f, courseZ( wx + 30.0f ) - ( halfWidth( wx + 30.0f ) - 1.0f ) }, 31u + m_spec.m_seed,
                  orange );
}

void SlalomSlope::updatePeople( const Figure &figure, Vector3 focus, float excite, float signal, bool between,
                                Vector3 camera, float dt )
{
    SidelineCueS cue;
    cue.m_focus = focus;
    cue.m_excite = excite;
    cue.m_signal = signal;
    cue.m_between = between;
    cue.m_wind = { 1.5f, 0.0f, 2.0f };
    m_people.update( figure, cue, camera, dt );
}

}   // namespace coldgold
