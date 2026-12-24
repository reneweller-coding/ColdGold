/**
 * @file Renderer.h
 * @brief The shaders and the per-frame light: sky, sun, fog, the jumper's shadow on the snow, the hill's lines.
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"
#include "MeshBuilder.h"

#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace coldgold
{

/** @brief One floodlight's beam. */
struct BeamS
{
    Vector3 m_from;            ///< the lamp head (the cone's tip)
    Vector3 m_to;              ///< where its middle meets the ground
    float   m_radius = 8.0f;   ///< its radius there (m)
};

/** @brief Surface modes of the lit shader. */
enum class SurfaceE : int
{
    PLAIN = 0,   ///< vertex colours, lit
    HILL = 1,    ///< the landing hill: snow and paint
    SNOW = 3,    ///< snow-covered terrain
    BODY = 4,    ///< the jumper's suit
    GLOW = 5,    ///< lamps: their own light, no fog
    PISTE = 6,   ///< a groomed race piste (uv: along, across; uv2.x: half width)
    ICE = 7,     ///< the bob channel's ice (uv: along, angle; uv2: radius, the lip's distance from the floor's middle)
    SHEET = 8,   ///< a curling sheet (uv: metres along from the near hack, across)
    GHOST = 9,   ///< a recorded run: pale, glassy, see-through
    /**
     * Trees swaying in the wind (uv2: offset from the foot, y the height up the trunk). A forest built with addTree()
     * (Props.h) is drawn cell by cell: its near trees as shapes, the farther ones as pictures (their vertex colours'
     * alpha 0.25, uv into the baked pictures); other vertices of the mesh (alpha 1) are drawn plain.
     */
    TREE = 10,
    FAN = 11,    ///< a spectator's body, instanced (Crowd.h: its own vertex stage)
    IMPOSTOR = 12,  ///< a far spectator's picture, instanced (Crowd.h)
    HELMET = 13,    ///< a helmet: its colour, decals in the suit's colours (setSuit())
    /** Buildings, huts, start houses, towers, stands: vertex colours, lit, with the fine detail of the material their
     *  colour suggests (brown wood, grey concrete or steel, painted metal, white snow). Numbered after the crowd's
     *  modes (FAN 11, IMPOSTOR 12, HELMET 13). */
    BUILT = 14,
    /** Boards, banners, flags: a cell of the lettered atlas (Boards.h; uv into it, uv2.x its left and right summed:
     *  mirrored back on the far side, 0 a flag's own mirror image). */
    SIGN = 15,
    SCREEN = 16   ///< a video wall or a lit banner: its picture (Renderer::drawScreen()) shining on its own
};

/**
 * @brief The colour grading of a light, as a broadcast grades its pictures: the look of the time of day and the
 *        weather (a cool blue morning, a neutral noon, a golden evening, a deep blue night, a flat grey snowfall).
 *        The composite applies it after the tone curve; with all at their defaults the picture stays as drawn.
 */
struct GradeS
{
    Vector3 m_lift = { 0.0f, 0.0f, 0.0f };   ///< added to the dark parts (their tint), fading out towards white
    Vector3 m_gain = { 1.0f, 1.0f, 1.0f };   ///< the bright parts' tint (a factor)
    float   m_saturation = 1.0f;             ///< the colours' strength (1 as drawn)
    float   m_contrast = 1.0f;               ///< round the middle grey (1 as drawn, below flatter)
    float   m_vignette = 0.16f;              ///< how much darker the corners are (0 none)
};

/** @brief The light of a scene. */
struct LightS
{
    Vector3 m_sunDir = { -0.20f, 0.60f, 0.78f };         ///< towards the sun: from the side (normalized on use)
    Vector3 m_sunColor = { 1.02f, 0.95f, 0.84f };        ///< sun
    Vector3 m_skyAmbient = { 0.46f, 0.55f, 0.72f };      ///< light from above
    Vector3 m_groundAmbient = { 0.40f, 0.40f, 0.45f };   ///< light from below (snow)
    Vector3 m_fogColor = { 0.66f, 0.75f, 0.88f };        ///< haze
    float   m_fogDensity = 0.00032f;                     ///< per metre
    Vector3 m_zenith = { 0.20f, 0.40f, 0.78f };          ///< sky overhead
    Vector3 m_horizon = { 0.64f, 0.75f, 0.90f };         ///< sky at the horizon
    float   m_night = 0.0f;                              ///< 1: stars, the floodlights only light the arena
    float   m_clouds = 0.0f;                             ///< 0 a few clouds .. 1 overcast
    float   m_snow = 1.0f;                               ///< how much snow falls (the flakes around the camera)
    float   m_shadow = 1.0f;                             ///< how dark the jumper's shadow is
    float   m_wind = 0.3f;                               ///< how much the trees sway (0 calm .. 1 storm, 2 a gale)
    float   m_gale = 0.0f;                               ///< a storm's wind (m/s): the flakes drive along it in gusts,
                                                         ///< snow drifts over the ground, the haze thickens and thins
    float   m_bank = 0.0f;                               ///< fog lying in the valley (its density at the floor)
    float   m_cloudShadow = 0.0f;                        ///< shadows of drifting clouds on the ground (0 .. 1)
    Vector3 m_moonDir = { 0.55f, 0.32f, 0.55f };         ///< towards the moon (normalized on use)
    float   m_moon = -1.0f;                              ///< its age in its cycle (0 new, 0.5 full; below 0: none)
    float   m_aurora = 0.0f;                             ///< northern lights in a clear night (0 none .. 1 bright)
    float   m_alpenglow = 0.0f;                          ///< the evening's pink on the far snow facing the sun (0 .. 1)
    GradeS  m_grade;                                     ///< the picture's colour grading
};

/** @brief The kinds of transition when the camera cuts (Renderer::wipe()). */
enum class WipeE : int
{
    NONE = 0,        ///< no transition running
    CUT = 1,         ///< the camera cut: a quick wipe behind a thin band
    REPLAY_IN = 2,   ///< into the replay: the stinger, a broad band with the broadcaster's mark
    REPLAY_OUT = 3   ///< back to the live picture: the stinger
};

/**
 * @brief A transition running: the new picture comes in from the left behind a slanted seam, the last frame before
 *        the cut stays on its right until the seam has crossed.
 */
struct WipeS
{
    WipeE m_kind = WipeE::NONE;   ///< what it is
    float m_edge = 0.0f;          ///< where the seam crosses the middle height (share of the width, from the left)
    float m_slant = 0.0f;         ///< its lean: at the top this much further right than at the middle (of the width)
    float m_half = 0.0f;          ///< half the width of the band that hides it (share of the width)
    float m_t = 0.0f;             ///< how far it has run (0 .. 1)
};

/** @brief The kinds of light and weather: lightPreset()'s argument. */
enum WeatherE : int
{
    W_DAY = 0,        ///< sunny
    W_SUNSET = 1,     ///< evening sun
    W_NIGHT = 2,      ///< floodlights
    W_SNOW = 3,       ///< overcast, snowing
    W_CHANGING = 4,   ///< sun and clouds, their shadows drifting over the snow
    W_FOG = 5,        ///< sunny above fog lying in the valley
    W_BLIZZARD = 6,   ///< a snowstorm: snow driven by gusts, little to see, snow drifting over the ground
    W_SUNRISE = 7,    ///< sunrise: a low sun from the other side, a pink and orange sky, long shadows
    WeatherKinds = 8
};

/** @brief The mountains painted round the horizon: Renderer::setPanorama()'s argument. */
enum PanoramaE : int
{
    P_NONE = -1,       ///< none (an arena, a test)
    P_ALPINE = 0,      ///< the high Alps: glaciated granite peaks, dark rock faces, forests below the snow line
    P_PREALPS = 1,     ///< the gentle foothills: rounded snowy summits, long forested ridges, hamlets
    P_DOLOMITES = 2,   ///< pale limestone towers, spires and walls over snowy scree
    P_VALLEY = 3,      ///< a broad valley with villages and a frozen river, mountains behind
    P_NORDIC = 4,      ///< low fells of the north under endless spruce forests
    // The resort pool's (Resort.h; tools/paint_resorts.py paints them):
    P_CITY = 5,           ///< a big city's skyline in winter: towers, a television tower, snowy parkland
    P_FJORD = 6,          ///< steep snowy mountains out of dark water, red wooden houses at the shore
    P_LAPLAND = 7,        ///< smooth treeless fells, snow-laden spruces like ghosts, frozen lakes, a pink glow
    P_JAPAN = 8,          ///< forested ridges white with snow, a conical volcano, mist, thatched farms
    P_ROCKIES = 9,        ///< broad pyramids of layered grey rock, endless pine forest, a frozen river
    P_NORDICLAKE = 10,    ///< a frozen forest lake, a long dark shore of spruce, low hills, cabins
    P_PLATEAU = 11,       ///< a dry high plateau: ochre mesas dusted with snow, steppe, far white peaks
    P_DUSK = 12,          ///< pale limestone spires at dusk in the pink alpenglow
    P_TATRA = 13,         ///< a compact range of sharp granite ridges, dwarf pine, wooden huts
    P_CARPATHIANS = 14,   ///< long wide wooded ridges, rime-white beech and spruce, villages in the folds
    P_PYRENEES = 15,      ///< a dry rugged wall of ochre rock, open barren slopes, stone villages
    P_KOREA = 16,         ///< layer upon layer of rounded granite hills, bare forest, mist between
    P_TIANSHAN = 17,      ///< glaciated peaks over a wide brown steppe, spruce belts in the side valleys
    P_JURA = 18,          ///< long softly rolling forested ridges and pastures, far Alpine peaks
    P_COASTRANGE = 19,    ///< glaciated coast peaks over dense rainforest, an inlet at the foot
    Panoramas = 20
};

/**
 * @brief Where a panorama's foot stands (Renderer::setPanorama()'s groundY): seen from the eye, in every direction the
 *        highest the venue's terrain reaches up the view, the lowest of those carried out to the panorama's ring.
 *        Everywhere else the terrain's rim stands higher and hides the foot (which dissolves into the haze anyway).
 * @param[in] eye     where the venue is mostly seen from
 * @param[in] reach   how far out the terrain goes (m)
 * @param[in] height  the terrain's height at (x, z)
 * @return the height of the foot (m)
 */
float panoramaGround( Vector3 eye, float reach, const std::function<float( float, float )> &height );

/**
 * @brief The weather of one competition in a series (tour, season, winter games, the day's challenge).
 * @param[in] own   the place's own (a floodlit night stays night)
 * @param[in] seed  the competition's (0: the place's own weather)
 * @return a WeatherE
 */
int eventWeather( int own, unsigned seed );

/**
 * @param[in] kind  a WeatherE
 * @return its name ("Nebel im Tal" / "valley fog")
 */
const char *weatherName( int kind );

/**
 * @return the storm's push on the falling snow now (m/s, gusting; the light drawn last; none but in a storm)
 */
Vector3 stormDrift();

/**
 * @brief The light of a hill's competition. A clear night has a moon in some phase and now and then northern lights:
 *        a competition of a series its own (the seed eventWeather() saw last), else the day's.
 * @param[in] kind  day, sunset, night, overcast
 * @return its light
 */
LightS lightPreset( int kind );

/** @brief Draws with the game's shaders. */
class Renderer
{
public:
    /** @brief Compiles the shaders. */
    void init();

    /** @return the frame keeps light above white (HDR: the post-processing's tone curve brings it back) */
    bool hdr() const { return m_hdr && m_toTarget; }

    /** @brief Frees them. */
    void shutdown();

    /**
     * @brief The graphics' quality (the options; medium on the Steam Deck).
     * @param[in] level  0 low (no shadow map, no post-processing), 1 medium (a smaller shadow map, cheaper ambient
     *                   occlusion, mirrors at a quarter, drawn at 0.9 of the screen's size without multisampling), 2 high (4 samples a pixel)
     */
    void setQuality( int level );
    /** @return real shadows are on */
    bool shadows() const { return m_shadowsOn; }
    /** @return the post-processing is on */
    bool post() const { return m_postOn; }
    /** @return the casters are being drawn into the shadow map */
    bool inShadowPass() const { return m_inShadowPass; }
    /**
     * @param[in] p  a point
     * @return it lies where the shadow map is (a caster there matters)
     */
    bool inShadowArea( Vector3 p ) const { return Vector3Distance( p, m_shadowFocus ) < m_shadowRadius * 1.2f; }

    /**
     * @brief The shadow map for this frame: the casters drawn from the sun into a depth map round a point; the lit
     *        shaders darken what lies behind them. Call before begin(); the casters go through draw() and
     *        drawSkinned() (the ground, the snow, the ice and the lamps cast nothing and are left out).
     * @param[in] focus    the middle of the shadowed area
     * @param[in] radius   its half size (m)
     * @param[in] light    the light (the sun's direction)
     * @param[in] casters  draws the scene
     */
    void shadowPass( Vector3 focus, float radius, const LightS &light, const std::function<void()> &casters );

    /**
     * @brief Mirrored ice for this frame: the scene drawn once more, reflected at the ice's plane, into a picture of
     *        half the frame's size (a quarter on medium; none on low). Ice drawn afterwards that lies in that plane
     *        shows it, a little blurred, faded by Fresnel (strong at a grazing view): SurfaceE::SHEET, SurfaceE::ICE
     *        and anything drawn between setIce( true ) and setIce( false ). Elsewhere the ice keeps mirroring the
     *        sky and the lamps only. Call after shadowPass() and before begin(), with begin()'s camera.
     * @param[in] camera  this frame's view (the one begin() gets)
     * @param[in] point   a point on the ice's surface
     * @param[in] normal  its normal (up for flat ice; the bob channel's floor under the sled)
     * @param[in] light   the light
     * @param[in] time    seconds (as begin()'s)
     * @param[in] scene   draws what the ice mirrors through draw() and drawSkinned(), as for the shadow pass: the
     *                    ice itself and the ghosts are left out, what lies below the ice is cut away
     * @param[in] reach   a mirror that is a plane only near its point (the bob channel's floor under the sled): how
     *                    far round the point it mirrors (m); the figures and small things further off, the trees,
     *                    the crowd and the open snow are left out (they could only show where the ice curves away
     *                    from the plane). 0: a flat sheet, everything in view
     */
    void reflectionPass( const Camera3D &camera, Vector3 point, Vector3 normal, const LightS &light, float time,
                         const std::function<void()> &scene, float reach = 0.0f );
    /** @return the mirror image is being drawn (reflectionPass()'s scene) */
    bool inReflectionPass() const { return m_inMirrorPass; }
    /** @return the wide shadow cascade's casters are being drawn (inShadowPass() too) */
    bool inFarPass() const { return m_inFarPass; }
    /**
     * @return a shadow map, the TV picture or the frame's picture is being drawn: what the pass's own view cannot see
     *         may be left out (see inPassView()); in the mirror nothing is culled this way
     */
    bool cullsPass() const { return m_cullOn; }
    /** @return the height of the picture being drawn (pixels): the TV picture's while it is drawn, else the frame's */
    int targetHeight() const { return m_inTvPass && m_tv.id > 0 ? m_tv.texture.height : GetRenderHeight(); }
    /**
     * @brief Whether a sphere is inside the view of the pass being drawn (shadow map, TV picture or the frame; true when
     *        cullsPass() is false). The crowd uses it to hand its graphics card only the spectators such a pass can show.
     * @param[in] centre  the sphere's middle
     * @param[in] radius  its radius
     */
    bool inPassView( Vector3 centre, float radius ) const;

    /**
     * @brief A lit program of another part (the crowd's instanced bodies and pictures): from now on it gets the
     *        uniforms of the light, the shadows and the mirror as the scenery's programs do, those set before too.
     * @param[in] s  the program (its fragment stage the lit one, LitFs)
     */
    void addLitProgram( const Shader &s );

    /**
     * @brief The live TV picture for the venues' video walls (VideoWall.h): the scene seen from a TV camera, drawn
     *        small (320 x 180) into a picture of its own without the post-processing, every second frame on high,
     *        every fourth on medium, never on low; what the camera cannot see is left out. Call before begin(), after
     *        shadowPass() (the picture has the frame's shadows).
     * @param[in] camera  the TV camera
     * @param[in] light   the light
     * @param[in] time    seconds (as begin()'s)
     * @param[in] scene   draws the scene through draw() and drawSkinned()
     * @param[in] now     draw it this frame whatever the rate (its wall has just come into sight)
     */
    void tvPass( const Camera3D &camera, const LightS &light, float time, const std::function<void()> &scene,
                 bool now = false );
    /** @return the TV picture is being drawn (tvPass()'s scene) */
    bool inTvPass() const { return m_inTvPass; }
    /** @brief No new TV picture this frame, but the last one is still wanted (its wall is out of sight). */
    void tvKeep() { m_tvFresh = 0; }
    /** @return the last TV picture (id 0: none, the graphics are low or no venue asked for one lately) */
    Texture2D tvPicture() const { return m_tvFresh < 8 && m_tvOn ? m_tv.texture : Texture2D{}; }

    /**
     * @brief A picture shining on a panel of its own (SurfaceE::SCREEN): a video wall (its pixels show up close) or
     *        a lit banner. Not in the shadow map.
     * @param[in] mesh       the panel (uv over the picture, its top at v = 1 as a render texture's)
     * @param[in] picture    the picture
     * @param[in] transform  model matrix
     */
    void drawScreen( const Mesh &mesh, const Texture2D &picture, const Matrix &transform = MatrixIdentity() );

    /**
     * @brief Everything drawn until it is turned off again is glossy ice (a rink, an oval drawn in its own colours):
     *        the sun's glint, the sky, and the mirror image of reflectionPass() where it lies in its plane.
     * @param[in] on  on
     */
    void setIce( bool on );

    /**
     * @brief The race piste's near-field structure (long fine ski tracks) for a fast sport: it streams past under the
     *        camera. Every frame it is off again unless asked for: call it in draw() (SpeedFeel.h: snowStreaks()).
     * @param[in] amount  0 none .. 1
     */
    void setSnowStreaks( float amount );

    /**
     * @brief How much the piste has been skied on: the tracks along its middle, their edges thrown up, places scraped to
     *        the ice. Every frame it is a little again unless told: a sport calls it in draw() (more with every starter).
     * @param[in] amount  0 freshly groomed .. 1 the end of a long race
     */
    void setSnowWear( float amount );
    /**
     * @brief The snow lies on a scaffold's ramp in a city, not on a mountain: no needles, no rock, little wind.
     * @param[in] on  it does (false at every frame's start)
     */
    void setSnowBuilt( bool on );

    /**
     * @brief The speed's radial blur for this frame.
     * @param[in] amount  0 none .. 1 strong
     */
    void setMotionBlur( float amount ) { m_blurAmount = clampf( amount, 0.0f, 1.0f ); }

    /**
     * @brief Depth of field for the next frame only: sharp at the distance, blurred before and behind it.
     * @param[in] distance  the sharp distance from the camera (m)
     * @param[in] aperture  how strongly the rest blurs (0: all sharp; 1: strong)
     */
    void setFocus( float distance, float aperture )
    {
        m_focusDist = std::max( distance, 0.3f );
        m_aperture = clampf( aperture, 0.0f, 2.0f );
    }

    /**
     * @brief Where fog can lie this frame (else none): the valley floor and how high it reaches.
     * @param[in] floorY     the fog's floor (m)
     * @param[in] thickness  its height scale (m)
     */
    void setFogBank( float floorY, float thickness )
    {
        m_bankY = floorY;
        m_bankH = std::max( thickness, 1.0f );
        m_bankOn = true;
    }

    /**
     * @brief The mountains painted round the horizon for this frame (else none; set it before shadowPass(),
     *        reflectionPass() and begin(), as each view of a split screen does): a distant layer in front of the sky
     *        and behind all the scenery, lit by the light (the evening's alpenglow, the moon at night), faded into the
     *        haze (overcast, snowfall) and standing in the valley's fog. Its foot dissolves into the haze, so the far
     *        terrain's rim hides it: nothing floats.
     * @param[in] id       a PanoramaE (P_NONE: none)
     * @param[in] groundY  the height of its foot (m): at or a little below the rim of the venue's far terrain
     * @param[in] turn     turned round the vertical (radians): which part of it stands where
     */
    void setPanorama( int id, float groundY, float turn = 0.0f );

    /** @brief A still picture (the photo mode): no blur from speed. */
    void setStill( bool still ) { m_still = still; }

    /** @brief Nothing was drawn for a while (the menu's picture covered it): the next view is no cut from the last. */
    void forgetCamera() { m_camKnown = false; }

    /**
     * @brief The next begin() shows a replay (the sport's slow motion): a change between the live picture and the
     *        replay is a cut with the broadcast's stinger, wherever the cameras are. Set before each begin() that
     *        shows a replay; end() takes it back.
     * @param[in] on  a replay
     */
    void setReplay( bool on ) { m_replayNow = on; }

    /** @return this frame's transition (begin() finds the cuts: a camera that jumps, turns or zooms at once) */
    const WipeS &wipe() const { return m_wipe; }

    /** @return the frame shows a replay (setReplay() before its begin()) */
    bool replay() const { return m_replayWas; }

    /**
     * @brief Split screen: the next begin() .. end() draws into this part of the screen only, with its own aspect.
     *        Set before each view's begin(); end() returns to the whole screen.
     * @param[in] area  the part of the screen (pixels, from its top left)
     * @param[in] more  another view follows in this frame: the shadow map made for this one serves it too
     */
    void setView( Rectangle area, bool more )
    {
        m_view = area;
        m_viewMore = more;
    }

    /** @brief The last frame's picture once more over the screen, as it was before anything was drawn over it. */
    void recomposite();

    /**
     * @brief How bright the floodlights are at night (1 full; the curling park's softer).
     * @param[in] level  0 .. 1
     */
    void setLampLevel( float level );

    /**
     * @brief How bright the snow is drawn (1 as lit; less keeps sunlit snow from burning out, so its texture shows).
     * @param[in] level  0 .. 1
     */
    void setSnowExposure( float level );

    /**
     * @brief Starts a 3D frame: the clip planes, the light's uniforms, the sky.
     * @param[in] camera  the view
     * @param[in] light   the light
     * @param[in] time    seconds (clouds, the crowd)
     */
    void begin( const Camera3D &camera, const LightS &light, float time );

    /** @brief Ends the 3D frame. */
    void end();

    /**
     * @brief The jumper's shadow for the following draws.
     * @param[in] pos       his centre
     * @param[in] axis      along his skis
     * @param[in] size      half length, half width (m)
     * @param[in] strength  0 none .. 1 black
     */
    void setShadow( Vector3 pos, Vector3 axis, Vector2 size, float strength );

    /**
     * @brief Whom the picture is about, for the photo mode's focus: setShadow() sets it to the shadow's athlete (none
     *        without a shadow); a sport whose shadow lies on the ground far below him names him after it.
     * @param[in] pos  his centre
     */
    void setSubject( Vector3 pos )
    {
        m_subject = pos;
        m_hasSubject = true;
    }

    /**
     * @brief How far the last picture's athlete is from a camera, along its view.
     * @param[in] camera     the camera
     * @param[in] otherwise  the answer when there is none, or he is not in front of it (m)
     * @return the distance (m)
     */
    float subjectDistance( const Camera3D &camera, float otherwise ) const;

    /**
     * @brief The hill's lines.
     * @param[in] k       K point (m)
     * @param[in] hs      hill size (m)
     * @param[in] target  the line to beat (m; 0 none)
     * @param[in] glow    its glow 0..1
     */
    void setMarks( float k, float hs, float target, float glow );

    /**
     * @brief At night: the box the floodlights light (outside it the world is dark).
     * @param[in] x0         start along the hill
     * @param[in] x1         end along the hill
     * @param[in] halfWidth  half its width
     * @param[in] falloff    over how many metres the light fades out (0: the hills' wide default)
     */
    void setLampZone( float x0, float x1, float halfWidth, float falloff = 0.0f );

    /**
     * @brief At night: the floodlights one by one, so that each lights a pool of its own on the ground and every figure
     *        near the camera throws a faint shadow away from each of them. The nearest to the view count (none on low);
     *        farther off the light is even, as setLampZone() says. Each frame anew, after begin().
     * @param[in] floods  the lamps: the head, where its light's middle meets the ground, its radius there
     */
    void setFloods( const std::vector<BeamS> &floods );

    /**
     * @brief The athlete's suit (and the decals of the helmet drawn after it, SurfaceE::HELMET).
     * @param[in] a        main
     * @param[in] b        second
     * @param[in] c        legs
     * @param[in] design   the layout: 0 the players' own, 1 .. 12 a nation's (suitDesign() in Nations.h)
     * @param[in] accent   the design's accent
     */
    void setSuit( Color a, Color b, Color c, int design = 0, Color accent = { 245, 245, 245, 255 } );

    /**
     * @brief Draws a mesh with the lit shader.
     * @param[in] mesh       the mesh
     * @param[in] mode       its surface
     * @param[in] transform  model matrix
     * @param[in] tint       colour factor
     */
    void draw( const Mesh &mesh, SurfaceE mode, const Matrix &transform = MatrixIdentity(), Color tint = WHITE );

    /**
     * @brief Everything drawn until it is turned off again is seen from both of its sides (a thin sheet, a pennant):
     *        the back faces are not culled for it. The rest of the scene is drawn with the back faces culled, after the
     *        sky as after the forests, so that the order of the draws never decides what shows: a face must be wound
     *        counter-clockwise seen from where it is meant to be seen (MeshBuilder). The boards, banners and flags
     *        (SurfaceE::SIGN) are two-sided by themselves.
     * @param[in] on  on
     */
    void setTwoSided( bool on );

    /**
     * @brief Draws a skinned mesh (the jumper's body).
     * @param[in] mesh       the mesh (bind pose)
     * @param[in] material   its material (the albedo texture)
     * @param[in] bones      skin matrices
     * @param[in] count      how many
     * @param[in] transform  model matrix
     */
    void drawSkinned( const Mesh &mesh, const Material &material, const Matrix *bones, int count,
                      const Matrix &transform );

    /**
     * @brief Everything drawn until it is turned off again is a ghost: see-through, behind nothing it hides.
     * @param[in] on  on
     */
    void setGhost( bool on );

    /** @return the camera position of the frame */
    Vector3 cameraPosition() const { return m_camPos; }
    /** @return the camera of the view being drawn (begin()'s) */
    const Camera3D &camera() const { return m_cam; }
    /** @return the light of the view being drawn (begin()'s) */
    const LightS &light() const { return m_light; }
    /** @return the time of the last begin() (seconds; what moves in the scenery moves with it) */
    float time() const { return m_time; }
    /**
     * @brief Something see-through for the end of this view's scene (end() draws it first, after everything solid and
     *        the sport's own particles): the smoke of a chimney the scenery draws among its solids. Only the frame's
     *        own picture takes it (asked in the shadow, mirror or TV pass it is dropped).
     * @param[in] fn  draws it (inside the 3D pass, with camera())
     */
    void later( std::function<void()> fn )
    {
        if ( !m_inShadowPass && !m_inMirrorPass && !m_inTvPass ) m_later.push_back( std::move( fn ) );
    }

private:
    Shader   m_lit = {};       ///< scenery
    std::unordered_map<std::string, std::array<int, 3>> m_uniforms;       ///< uniform(): its locations (m_lit, m_skin,
                                                                          ///< m_litTree)
    /** @brief A program of addLitProgram() and its uniforms' locations. */
    struct ExtraS
    {
        Shader                               m_shader;   ///< the program
        std::unordered_map<std::string, int> m_at;       ///< its locations by name
    };
    std::vector<ExtraS> m_extra;   ///< addLitProgram()'s
    std::unordered_map<std::string, std::pair<int, std::vector<unsigned char>>> m_values;   ///< every uniform's last
                                                                                            ///< value (type, bytes)
    Shader   m_skin = {};      ///< the jumper
    Shader   m_sky = {};       ///< sky dome
    Material m_litMat = {};    ///< scenery material
    Material m_skyMat = {};    ///< sky material
    Mesh     m_dome = {};      ///< sky sphere
    int      m_litMode = -1;   ///< uniform locations
    int      m_skinMode = -1;
    int      m_skinKnee = -1;     ///< ... the body's knee height (kneeY)
    float    m_kneeNow = -1.0f;   ///< the value it holds
    Vector3  m_camPos = {};     ///< this frame's camera
    bool     m_ready = false;   ///< compiled
    bool     m_ghost = false;   ///< drawing a ghost

    // The shadow map.
    Shader          m_depth = {};        ///< depth only
    Shader          m_depthSkin = {};    ///< ... skinned
    Material        m_depthMat = {};     ///< its material
    int             m_depthMode = -1;    ///< its mode uniform (the crowd's bounce)
    RenderTexture2D m_shadowMap = {};    ///< the depth map
    int             m_shadowRes = 2048;  ///< its size
    Matrix          m_lightVP{};         ///< the sun's view and projection
    Vector3         m_shadowFocus{};     ///< the shadow map's middle
    std::vector<BeamS> m_floodList;   ///< setFloods(): all of the venue's
    std::vector<std::pair<Vector3, Vector3>> m_shadowBodies;   ///< the figures in it, from the feet to the head
    float           m_shadowRadius = 0.0f;   ///< its half size
    bool            m_shadowsOn = true;  ///< the options allow it
    bool            m_shadowValid = false;   ///< made this frame
    bool            m_inShadowPass = false;  ///< drawing the casters
    RenderTexture2D m_farMap = {};       ///< the wide cascade: the far trees and stands
    Matrix          m_farVP{};           ///< its sun's view and projection
    float           m_farRadius = 300.0f;    ///< its half size (m)
    int             m_farEvery = 4;      ///< drawn every so many frames
    bool            m_farNow = false;    ///< drawn in this frame
    int             m_farAge = 0;        ///< frames since it was drawn
    bool            m_farValid = false;  ///< it holds this scene's casters
    Vector3         m_farCentre{};       ///< where it was drawn round (before keeping to its texels)
    Vector3         m_farSun{};          ///< ... the sun's direction then
    Vector3         m_lastEye{};         ///< the last frame's camera (where the wide cascade goes)
    Vector3         m_lastAhead{ 1.0f, 0.0f, 0.0f };   ///< ... its view

    // The post-processing.
    int             m_quality = 2;       ///< setQuality()'s level
    float           m_scale = 1.0f;      ///< the frame's size against the screen's (medium draws it smaller, the composite stretches it)
    Shader          m_ao = {};           ///< the ambient occlusion from the depth, at half the size
    Shader          m_aoBlur = {};       ///< ... blurred along the surfaces
    RenderTexture2D m_aoA = {};          ///< the occlusion (r) and the distance (g), half the size
    RenderTexture2D m_aoB = {};          ///< ... blurred one way
    Matrix          m_proj{};            ///< this frame's projection (the occlusion's way back to the view)
    Shader          m_shaft = {};        ///< the sun's shafts: a radial blur towards it
    Shader          m_air = {};          ///< the floodlights' cones in the falling snow (AirFs)
    RenderTexture2D m_shaftA = {};       ///< the shafts, a quarter of the size
    RenderTexture2D m_shaftB = {};       ///< ... smoothed
    Vector4         m_sunFlare{};        ///< the sun on the screen (uv), the flare's strength, the shafts' strength
    RenderTexture2D m_mirror = {};       ///< the mirrored scene (reflectionPass())
    Vector4         m_mirrorPlane{};     ///< its plane: the normal, minus its distance from the origin
    bool            m_mirrorValid = false;   ///< made this frame
    bool            m_inMirrorPass = false;  ///< drawing it
    float           m_mirrorReach = 0.0f;    ///< see reflectionPass() (0: everything in view)
    Vector3         m_mirrorPoint{};         ///< ... its point
    bool            m_ice = false;       ///< see setIce()
    bool            m_twoSided = false;  ///< see setTwoSided()
    bool            m_backDebug = false; ///< COLDGOLD_BACKFACES=1: nothing culled, what is seen from behind magenta
    Matrix          m_mirrorVP{};        ///< the mirror pass's reflection, view and projection
    std::unordered_map<unsigned, Vector4> m_bounds;   ///< meshes' bounding spheres (centre, radius) by their vao
    bool            m_inFarPass = false; ///< drawing the wide cascade's casters
    Shader          m_down = {};         ///< down to a quarter
    Shader          m_bright = {};       ///< the frame's brightest parts and the lamps down to a quarter (the bloom)
    bool            m_hdr = false;       ///< the frame's target holds light above white (half floats)
    Shader          m_blur = {};         ///< a blur in one direction
    Shader          m_composite = {};    ///< onto the screen
    RenderTexture2D m_scene = {};        ///< the frame
    RenderTexture2D m_ms = {};           ///< the frame drawn multisampled (its depth a multisampled texture)
    unsigned        m_msColor = 0;       ///< ... its colour (a render buffer)
    Shader          m_depthResolve = {}; ///< ... its depth into m_scene's
    int             m_msSamples = 0;     ///< samples a pixel (0: no multisampling)
    int             m_msWanted = 4;      ///< what the quality asks for (4 high, 2 medium, 0 low)
    int             m_msMade = -1;       ///< what the targets were made for
    RenderTexture2D m_lampsRt = {};      ///< the lamps alone (the frame's depth: hidden ones stay hidden)
    RenderTexture2D m_glowA = {};        ///< the lamps and the brightest light, at a quarter
    RenderTexture2D m_glowB = {};        ///< ... blurred
    int             m_rtW = 0, m_rtH = 0;   ///< the targets' size
    bool            m_postOn = true;     ///< the options allow it
    bool            m_toTarget = false;  ///< this frame goes into m_scene
    bool            m_glowNow = false;   ///< this frame's lamps glow (night)
    float           m_airNow = 0.0f;     ///< this frame's floodlit snow in the air (0 none: no night, no snow)
    float           m_blurAmount = 0.0f; ///< the speed's blur this frame
    float           m_focusDist = 10.0f; ///< see setFocus()
    Vector3         m_subject{};         ///< see setSubject()
    bool            m_hasSubject = false; ///< is there one
    float           m_aperture = 0.0f;   ///< see setFocus() (reset after each frame)
    bool            m_depthTex = false;  ///< the frame's depth is a texture (the depth of field can read it)
    bool            m_still = false;     ///< see setStill()
    Rectangle       m_view{};            ///< see setView() (zero size: the whole screen)
    bool            m_viewMore = false;  ///< see setView()
    float           m_bankY = 0.0f;      ///< see setFogBank()
    float           m_bankH = 20.0f;     ///< see setFogBank()
    bool            m_bankOn = false;    ///< see setFogBank() (this frame only)
    float           m_time = 0.0f;       ///< the last begin()'s time (the shadow pass's swaying trees)
    bool            m_composited = false;   ///< the last frame went through composite()
    float           m_lastBlur = 0.0f;      ///< its motion blur
    float           m_lastAperture = 0.0f;  ///< its depth of field
    float           m_night = 0.0f;      ///< this frame's night (a stronger glow)
    Vector3         m_fog = {};          ///< this frame's haze (the target's clear colour)
    GradeS          m_grade;             ///< this frame's colour grading (the light's, tinted by the place's haze)
    Matrix          m_lastProj{};        ///< the last frame's projection (its ambient occlusion, for holding it)

    // The transitions when the camera cuts (see wipe()).
    RenderTexture2D m_held = {};         ///< the last picture before the cut, as it was on the screen
    bool            m_holding = false;   ///< the composite is drawing into m_held
    bool            m_heldOk = false;    ///< m_held holds the picture before this transition's cut
    WipeS           m_wipe;              ///< this frame's transition
    double          m_wipeStart = 0.0;   ///< when it began (the clock, not the sport's: a slow motion keeps its pace)
    bool            m_camKnown = false;  ///< the last frame's camera is known
    Vector3         m_camEye{};          ///< ... where it was
    Vector3         m_camStep{};         ///< ... how far it had moved in that frame
    Vector3         m_camAhead{};        ///< ... where it looked
    float           m_camFovy = 45.0f;   ///< ... its field of view
    bool            m_replayNow = false; ///< see setReplay() (this frame)
    bool            m_replayWas = false; ///< the last frame showed a replay

    // The panorama (setPanorama()).
    Shader    m_pano = {};          ///< its program
    Material  m_panoMat = {};       ///< its material (the painting in the diffuse map)
    Mesh      m_panoRing = {};      ///< a ring round the eye: unit radius, the painting 0 .. 1 up, a skirt below it
    Texture2D m_panoTex = {};       ///< the painting loaded
    int       m_panoLoaded = -1;    ///< which one m_panoTex holds (PanoramaE)
    bool      m_panoHalf = false;   ///< ... at half its size (low quality)
    int       m_panoId = -1;        ///< this frame's (P_NONE: none)
    float     m_panoY = 0.0f;       ///< ... its foot's height
    float     m_panoTurn = 0.0f;    ///< ... how far it is turned (radians)

    // The surfaces' fine detail.
    unsigned m_detailTex = 0;   ///< the tiles of the materials, layers of one array texture (0: none)

    /** @brief Loads the detail's tiles (assets/textures/world/detail.png, the layers one below the other). */
    void loadDetail();
    /** @brief The detail's tiles bound for the lit programs, how many looks they take as the quality asks. */
    void bindDetail();

    // The boards.
    Texture2D m_boards = {};   ///< the lettered boards, banners and flags (Boards.h)

    /** @brief Loads the boards' atlas (assets/textures/world/boards.png). */
    void loadBoards();
    /** @brief ... bound for the lit programs. */
    void bindBoards();

    // The random numbers of the lit programs' noise.
    unsigned m_noiseTex = 0;   ///< 256 x 256 of them, repeating

    /**
     * @brief The floodlights that count for a view set for the lit programs (setFloods()).
     * @param[in] camera  the view, being drawn
     */
    void placeFloods( const Camera3D &camera );

    /** @brief Fills them (one byte each, the same at every start) and binds them for the lit programs. */
    void loadNoise();
    /** @brief ... bound for the lit programs. */
    void bindNoise();

    /**
     * @brief The panorama round the eye, behind the scenery (after the sky; nothing if none was set).
     * @param[in] eye  its middle
     */
    void drawPanorama( Vector3 eye );

    /** @brief A lamp drawn this frame, drawn again for the glow. */
    struct LampDrawS
    {
        Mesh   m_mesh;        ///< the mesh
        Matrix m_transform;   ///< where
        Color  m_tint;        ///< its colour
    };
    std::vector<LampDrawS> m_lampDraws;   ///< this frame's lamps
    std::vector<std::function<void()>> m_later;   ///< see later()
    Camera3D               m_cam{};               ///< see camera()
    LightS                 m_light{};             ///< see light()

    // The TV picture (tvPass()).
    RenderTexture2D m_tv = {};            ///< the picture
    bool            m_tvOn = false;       ///< it holds one
    bool            m_inTvPass = false;   ///< drawing it
    int             m_tvCalls = 0;        ///< tvPass() calls (every few draw)
    int             m_tvFresh = 99;       ///< frames since the last tvPass() call
    bool            m_tvOwed = false;     ///< its turn came in a frame with the wide shadow cascade: draw it next frame
    Vector4         m_tvView[6] = {};     ///< the TV camera's frustum (what it cannot see is left out)
    bool            m_cullOn = false;     ///< a shadow map, the TV picture or the frame is being drawn: m_cullView is its view
    Vector4         m_cullView[6] = {};   ///< that view's frustum planes (a, b, c, d: inside where ax + by + cz + d >= 0)

    // The forests (SurfaceE::TREE, Props.h).
    Shader                             m_litTree = {};       ///< the lit program with the cut-outs (TREES)
    Shader                             m_depthTree = {};     ///< ... the depth program
    int                                m_litTreeMode = -1;   ///< their mode uniforms
    int                                m_depthTreeMode = -1;
    Material                           m_litTreeMat = {};        ///< the lit tree program's material (the pictures)
    Material                           m_depthTreeMat = {};      ///< ... the depth one's
    Texture2D                          m_treeAtlas = {};         ///< branches, tops, bark (assets/textures/trees)
    RenderTexture2D                    m_treePictures = {};      ///< each kind's far picture, baked from its shape
    std::vector<Mesh>                  m_treeShapes;             ///< the kinds' near shapes (drawn as instances)
    Material                           m_treeMat = {};           ///< the lit material for instances
    Material                           m_treeDepthMat = {};      ///< ... the shadow pass's
    int                                m_treeLocs[2][32] = {};   ///< their shaders' locations (the matrix an attribute)
    std::vector<std::vector<Matrix>>   m_treeNear;               ///< this draw's near trees, per kind
    std::vector<std::pair<int, int>>   m_treeRanges;             ///< this draw's far pictures (first vertex, count)
    std::vector<std::pair<int, int>>   m_treeSolid;   ///< ... those cast whole (the shadow map away from the focus)
    std::vector<std::pair<float, int>> m_treeOrder;   ///< this draw's cells in view, front to back
    std::vector<std::pair<float, const PlacedS *>> m_treeNearAt;   ///< ... its near trees, front to back
    Vector3 m_treeSun{ 0.0f, 1.0f, 0.0f };                         ///< towards the sun (the shadow pass's order)
    Vector3 m_treeEye{};                                           ///< the camera the forests' looks are picked for
    Vector2 m_treeBand{ 55.0f, 70.0f };                            ///< near trees hand over to pictures between
    Vector2 m_treeBandNow{ 55.0f, 70.0f };                         ///< ... in the pass being drawn

    /** @brief The trees' atlas loaded, their shapes built, their far pictures baked. */
    void initTrees();
    /**
     * @brief The camera the forests' looks (near shapes, far pictures) are picked for from now on.
     * @param[in] eye   its place
     * @param[in] band  where the near shapes hand over to the pictures (m)
     */
    void treeLooks( Vector3 eye, Vector2 band );
    /**
     * @brief draw() itself (draw() measures the forests' share of the GPU's time around it).
     * @param[in] mesh       the mesh
     * @param[in] mode       its surface
     * @param[in] transform  model matrix
     * @param[in] tint       colour factor
     */
    void drawUnmeasured( const Mesh &mesh, SurfaceE mode, const Matrix &transform, Color tint );
    /**
     * @brief A forest's mesh: cell by cell, what the view holds, near trees as instances of their shapes, the others
     *        as pictures (a mesh not built in parts whole).
     * @param[in] mesh       the mesh
     * @param[in] transform  model matrix (the identity: the cells are in the world)
     * @param[in] tint       colour factor
     */
    void drawForest( const Mesh &mesh, const Matrix &transform, Color tint );
    /** @brief The scene's culling: the back faces culled, unless two-sided (setTwoSided()) or the windings' test. */
    void sceneCulling();
    /**
     * @brief Draws ranges of a mesh's vertices as DrawMesh() draws all of them.
     * @param[in] mesh       the mesh
     * @param[in] material   its material
     * @param[in] transform  model matrix
     * @param[in] ranges     first vertex and count of each
     */
    void drawRanges( const Mesh &mesh, const Material &material, const Matrix &transform,
                     const std::vector<std::pair<int, int>> &ranges );

    /**
     * @brief (Re)makes the shadow map.
     * @param[in] size  its width and height
     */
    void makeShadowMap( int size );
    /**
     * @brief The casters drawn into a depth map from the sun.
     * @param[in] map      the map
     * @param[in] focus    its middle
     * @param[in] radius   its half size (m)
     * @param[in] away     how far the sun's camera is from the focus (m; it sees twice as far)
     * @param[in] sun      towards the sun
     * @param[in] casters  draws them
     * @return the sun's view and projection
     */
    Matrix drawDepthMap( const RenderTexture2D &map, Vector3 focus, float radius, float away, Vector3 sun,
                         const std::function<void()> &casters );
    /** @brief The render targets at the window's size. */
    void ensureTargets();
    /**
     * @brief Every program drawn once, small, into targets of the frame's formats: a driver finishes a program on its
     *        first draw, which would stall the frame where it first appears (the sun's shafts the first time the sun
     *        comes into view, a lamp's glow, the first mirrored ice).
     */
    void warmUp();
    /**
     * @brief The multisampled frame (m_ms) as the quality asks, if the driver can.
     * @param[in] w  width
     * @param[in] h  height
     */
    void makeMultisample( int w, int h );
    /** @brief ... freed. */
    void freeMultisample();
    /** @brief The multisampled frame resolved into m_scene's texture and depth (m_scene stays bound). */
    void resolveMultisample();
    /** @brief The glow and the picture onto the screen. */
    void composite();
    /**
     * @brief Finds a cut between the last frame's camera and this one's and starts its transition: the last frame
     *        composited once more into m_held, which the composite shows on the far side of the seam.
     * @param[in] camera  this frame's view
     */
    void watchCut( const Camera3D &camera );
    /** @brief Advances the transition running (m_wipe for this frame). */
    void runWipe();
    /** @brief The ambient occlusion of the frame into m_aoA (half the size, blurred). */
    void occlusion();
    /**
     * @param[in] mesh  a mesh
     * @return its bounding sphere in its own space: the centre, the radius (below 0: unknown, no vertices kept)
     */
    const Vector4 &meshBounds( const Mesh &mesh );
    /**
     * @param[in] mesh       a mesh
     * @param[in] transform  where it is drawn
     * @return the radius of its bounding sphere there (huge when unknown)
     */
    float meshRadius( const Mesh &mesh, const Matrix &transform );
    /**
     * @param[in] p       a point (a figure's foot)
     * @param[in] radius  how far round it the figure reaches (m)
     * @return what stands there can show in the mirror pass's picture (in the mirrored view, not far)
     */
    bool inMirrorView( Vector3 p, float radius ) const;
    /** @brief The shadow map of this frame (if one was made) for the lit shaders. */
    void bindShadows();
    /** @brief ... and away again. */
    void unbindShadows();
    /**
     * @brief The light's uniforms of the lit shaders and the sky.
     * @param[in] eye    where the view is seen from (the mirror pass: the mirrored eye)
     * @param[in] light  the light
     * @param[in] time   seconds
     */
    void lightUniforms( Vector3 eye, const LightS &light, float time );
    /**
     * @brief The sky dome round the eye, behind everything.
     * @param[in] eye  its middle
     */
    void drawSky( Vector3 eye );
    /**
     * @brief The sun's shafts of the frame (a quarter of the size).
     * @return the target that holds them
     */
    const RenderTexture2D &sunShafts();
    /**
     * @brief The floodlights' light in the falling snow (night): the lamps alone, blurred, carried down in widening
     *        cones into the shafts' first target (the sun's shafts are not drawn at night).
     */
    void snowAir();

    /**
     * @brief Sets a uniform on both lit programs.
     * @param[in] name   uniform name
     * @param[in] value  value
     * @param[in] type   SHADER_UNIFORM_...
     */
    void uniform( const char *name, const void *value, int type );
};

}   // namespace coldgold
