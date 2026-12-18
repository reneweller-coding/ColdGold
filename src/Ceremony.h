/**
 * @file Ceremony.h
 * @brief The victory ceremony after a competition, on a medal plaza of its own in the competition's light: the first
 *        three in their suits with their start numbers on the podium, the winner's arms up, medals glinting on their
 *        chests, their nations' flags rising on three poles, the crowd cheering, the fanfare, the camera slowly
 *        circling in; a television insert names them and marks the players' places. About fifteen seconds, any
 *        button ends it. Every discipline uses it: a team format (a relay, a team pursuit, the ski jumping teams) puts
 *        two or three athletes of one nation on each step. At night the sky fills with fireworks, and the three get
 *        their flowers. The camera cranes down from above, looks up at the rising flags, then cuts to the bronze, the
 *        silver and the gold (or the player) in turn.
 *
 *        The same class also stages the opening ceremony of the winter games (CeremonyS::m_opening, Opening.cpp).
 * @author Rene Weller
 */
#pragma once

#include "Audio.h"
#include "Fans.h"
#include "Figure.h"
#include "Fireworks.h"
#include "Input.h"
#include "LightBeams.h"
#include "Motion.h"
#include "Race.h"
#include "Renderer.h"
#include "Snowfall.h"
#include "Ui.h"

#include <memory>
#include <string>
#include <vector>

namespace coldgold
{

/** @brief What a ceremony celebrates. */
struct CeremonyS
{
    PodiumS     m_podium;                  ///< the first three
    std::string m_title;                   ///< what was won and where ("Skispringen \xC2\xB7 Silberkamm")
    int         m_weather = 0;             ///< the competition's light (WeatherE)
    bool        m_female = false;          ///< a women's competition
    OutfitS     m_players[2];              ///< the players' looks
    int         m_places[2] = { 0, 0 };    ///< the players' places (0: not in it)
    int         m_bibs[3] = { 0, 0, 0 };   ///< the three's start numbers (0: no bib)
    int         m_team = 1;                ///< athletes on each step (1 an individual event, 2 .. 3 a team's members)
    bool        m_mixed = false;           ///< a team of a man and a woman (the mixed relay)
    unsigned    m_seed = 1u;               ///< its randomness (the names of a team's members, the fireworks)
    int         m_discipline = -1;         ///< the sport (DisciplineE): the skiers and boarders wear their goggles up

    // The opening ceremony of the games (m_opening): the parade, the flame, the flight over the venues.
    bool                     m_opening = false;   ///< the opening ceremony, not a victory ceremony
    std::vector<std::string> m_nations;           ///< the nations in the parade (three letters, the host last)
    std::string              m_host;              ///< the host resort's name
    int                      m_hostResort = 0;    ///< its number in the resort pool (its mountains stand behind the stadium)
    std::vector<std::string> m_venues;            ///< the venues of the games' events, shown on the flight over them
};

/** @return the ground of the ceremonies' plaza: flat in the middle, hills and mountains round it (a mesh to draw) */
Mesh ceremonyGround();

/**
 * @param[in] x  across
 * @param[in] z  along
 * @return the plaza's ground height there
 */
float ceremonyGroundAt( float x, float z );

/** @return the font with the umlauts for the signs painted into pictures */
const Font &ceremonySignFont();

/**
 * @brief Text into a picture, heavier than the font (drawn a few times, a little apart).
 * @param[in,out] image   the picture
 * @param[in]     text    UTF-8
 * @param[in]     x       its middle
 * @param[in]     y       its top
 * @param[in]     size    its height (pixels)
 * @param[in]     color   its colour
 * @param[in]     weight  how far the copies lie apart (pixels)
 */
void ceremonyPaintText( Image &image, const std::string &text, float x, float y, float size, Color color, float weight );

class Opening;

/** @brief The victory ceremony. */
class Ceremony
{
public:
    static constexpr float Length = 15.5f;   ///< how long a victory ceremony lasts (s)

    /**
     * @brief Builds the plaza and dresses the three.
     * @param[in] c       what it celebrates
     * @param[in] figure  the bodies
     */
    Ceremony( const CeremonyS &c, const Figure &figure );
    ~Ceremony();
    Ceremony( const Ceremony & ) = delete;
    Ceremony &operator=( const Ceremony & ) = delete;

    /**
     * @brief On by a frame: the three, the flags, the crowd, the camera, the sound.
     * @param[in]     in      the controls (a button ends it)
     * @param[in]     figure  the bodies and their clips
     * @param[in,out] audio   the fanfare, the crowd
     * @param[in]     dt      seconds
     * @return it goes on (false: over or skipped)
     */
    bool update( const InputS &in, const Figure &figure, Audio &audio, float dt );

    /**
     * @brief Draws it (BeginDrawing has been called).
     * @param[in,out] r        the renderer
     * @param[in]     ui       text
     * @param[in]     figure   the bodies
     * @param[in]     quality  the graphics level
     * @param[in]     hint     how to go on ("A: weiter")
     */
    void draw( Renderer &r, const Ui &ui, const Figure &figure, int quality, const std::string &hint );

private:
    /** @brief One of the athletes on the podium (a team's members stand together on their step). */
    struct AthleteS
    {
        int                 m_rank = 0;      ///< the step: 0 first .. 2 third
        Vector3             m_hand{};        ///< where the bouquet is held (model space)
        OutfitS             m_outfit;        ///< suit, bib
        int                 m_body = 0;      ///< 0 male, 1 female
        Vector3             m_at{};          ///< where the feet stand
        Matrix              m_world = MatrixIdentity();   ///< ... as the model matrix, with the athlete's height
        float               m_clip = 0.0f;   ///< seconds into the idle clip
        std::vector<Matrix> m_bones;         ///< this frame's skin matrices
        Matrix              m_hatAt{};       ///< the cap on the head (model space)
        Matrix              m_headAt{};      ///< the head's frame at the cap's middle (the goggles pushed up on it)
        Vector3             m_medal{};       ///< the medal's middle (model space, for its glint)
        Matrix              m_medalAt{};     ///< the medal's frame on the chest (model space)
        Motion              m_motion;        ///< the motion layer
        int                 m_flowers = 1;   ///< the hand that holds the flowers (0 left, 1 right; -1 none)
    };

    CeremonyS          m_c;                 ///< what it celebrates
    AthleteS           m_athletes[9];       ///< the athletes, step by step (m_per to a step)
    int                m_per = 1;           ///< athletes on each step
    int                m_n = 0;             ///< athletes on the podium
    float              m_length = Length;   ///< how long this one lasts (s)
    std::unique_ptr<Opening> m_opening;     ///< the opening ceremony's staging (the victory ceremony's code stays idle)
    LightS             m_light;             ///< the light
    Fans               m_fans;              ///< the cheering fans beside the podium
    Snowfall           m_snow;              ///< falling snow round the camera
    std::vector<BeamS> m_beams;             ///< the floodlights' beams (at night)
    Mesh               m_ground = {};       ///< the plaza and the hills and mountains round it
    float              m_panoramaY = 0.0f;   ///< the foot of the mountains painted beyond (Renderer::setPanorama())
    Mesh               m_props = {};        ///< the podium, the backdrop's frame, the poles, the stands, the masts
    Mesh               m_trees = {};        ///< the forest round the plaza
    Mesh               m_lamps = {};        ///< the floodlights' lamps
    std::vector<SpectatorS> m_spectators;   ///< the spectators in the stands (dressed by m_fans)
    Mesh               m_cap = {};          ///< a cap (unit sphere)
    Mesh               m_disc = {};         ///< a medal: a disc with a raised rim and middle, the loop for the ribbon
    /** @brief A point on a body's chest that goes with its skin (the bones and weights of the body's nearest point). */
    struct ChestPointS
    {
        Vector3       m_at{};          ///< in the rest pose
        unsigned char m_bone[4]{};     ///< its bones
        float         m_weight[4]{};   ///< ... and their weights
    };
    std::vector<ChestPointS> m_ribbon[2];       ///< each body's ribbon on its chest: quads of four points
    std::vector<Color>       m_ribbonColor[2];  ///< ... each quad's colour (the event's blue, a gold stripe)
    ChestPointS              m_medalPin[2][3];  ///< where the medal hangs on each body: its middle, above it, beside it
    Mesh               m_bouquet = {};      ///< the flowers: roses and gerberas in cellophane, the stems in the fist
    Mesh               m_goggles = {};      ///< the goggles up on the cap (the skiing and boarding sports)
    bool               m_wearGoggles = false;   ///< ... worn
    Texture2D          m_backdrop = {};     ///< the screen behind the podium: the event's name
    Texture2D          m_numbers = {};      ///< the podium's numbers
    Texture2D          m_glint = {};        ///< a medal's glint (a small star)
    Camera3D           m_cam = {};          ///< the circling camera
    float              m_time = 0.0f;       ///< seconds since it began
    float              m_bright = 1.0f;     ///< how bright the unlit signs and flags are drawn in this light
    bool               m_started = false;   ///< the fanfare has sounded

    /** @brief A piece of confetti (when a player has won). */
    struct BitS
    {
        Vector3 m_pos;     ///< where
        Vector3 m_vel;     ///< how it drifts
        float   m_spin;    ///< its turning (rad)
        Color   m_color;   ///< its colour
    };
    std::vector<BitS> m_bits;   ///< the confetti

    Fireworks m_show;   ///< the fireworks at night (the winner's nation's colours among them), a finale at the end

    /** @brief Builds the plaza's meshes. */
    void buildPlaza();
    /** @brief Paints the backdrop, the numbers and the glint. */
    void buildTextures();
    /**
     * @brief Builds the medal, its ribbon on each body's chest and the bouquet.
     * @param[in] figure  the bodies (the ribbon follows their chests)
     */
    void buildMedals( const Figure &figure );
    /**
     * @brief Poses one of the athletes.
     * @param[in] figure  the bodies
     * @param[in] k       its number in m_athletes
     * @param[in] dt      seconds
     */
    void pose( const Figure &figure, int k, float dt );
    /**
     * @brief A team's member on its step (Embrace.h): arm in arm with the neighbours, the free arm up or waving, a
     *        high five with them when the camera comes to their step.
     * @param[in]     m  the body
     * @param[in]     k  its number in m_athletes
     * @param[in,out] p  in: the idle clip's pose; out: the team's
     */
    void poseTeam( const SkinModel &m, int k, std::vector<Transform> &p );
    /**
     * @brief The fireworks and the confetti by a frame.
     * @param[in] dt  seconds
     */
    void updateEffects( float dt );
    /** @brief The camera at this moment. */
    void updateCamera();
    /**
     * @brief The scene (into the shadow map or the picture).
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     * @param[in]     shadow  the shadow map's pass (the casters only)
     */
    void drawScene( Renderer &r, const Figure &figure, bool shadow );
    /** @brief The unlit pieces: the backdrop, the numbers, the flags, the ribbons, the glints, the confetti. */
    void drawSigns();
    /**
     * @brief The television insert.
     * @param[in] ui    text
     * @param[in] hint  how to go on
     */
    void drawInsert( const Ui &ui, const std::string &hint ) const;
};

}   // namespace coldgold
