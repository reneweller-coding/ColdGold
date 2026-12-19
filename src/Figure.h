/**
 * @file Figure.h
 * @brief The jumper as a skinned figure: Quaternius' base body (CC0) in a race suit, helmet and goggles, the skis.
 *
 * The motion capture clips give the body its life (the breathing of the idle clip under everything); the postures of
 * the sport are set on the skeleton by hand, as the physics asks for them (FigurePose.cpp): seated on the bar, the
 * push-off, the deep tuck in the inrun, the explosive extension at the edge, the V in the air (it opens as the stick
 * is pulled back, the body lies down over it), the telemark or a landing on both feet, standing up and braking in the
 * outrun, the celebration, a fall.
 * The hips are placed and tipped, the spine bent, the head turned to where the eyes look, and the arms and legs
 * reach their targets by two-bone IK.
 *
 * @author Rene Weller
 */
#pragma once

#include "Face.h"
#include "Gear.h"
#include "Jumper.h"
#include "Motion.h"
#include "Renderer.h"
#include "Cheer.h"
#include "Skin.h"
#include "Tumble.h"

#include <string>
#include <vector>

namespace coldgold
{

/** @brief The jumper's looks. */
struct OutfitS
{
    Color m_suitA = { 30, 90, 200, 255 };      ///< suit, main
    Color m_suitB = { 240, 240, 245, 255 };    ///< suit, second
    Color m_suitC = { 20, 40, 110, 255 };      ///< suit, legs
    Color m_helmet = { 235, 235, 240, 255 };   ///< helmet
    Color m_skis = { 250, 200, 30, 255 };      ///< skis
    bool  m_female = false;                    ///< body
    bool  m_alpine = false;                    ///< alpine: short skis, poles, the tuck with the hands in front
    int         m_layout = 0;                  ///< the suit's layout (0 the players' own, 1 .. 12 a nation's)
    Color       m_accent = { 245, 245, 245, 255 };   ///< ... its accent
    int         m_bib = 0;                     ///< the start number on a bib over the suit (0: no bib)
    std::string m_nation;                      ///< the bib's nation, three letters ("": the players', Germany)
    LooksS      m_looks;                       ///< height, build, hair and blinks (from the name: looksOf())
};

class SuitSnow;

/** @brief The points of a look that no points unlock (a sponsor's reward in the career). */
constexpr int GoalLookPoints = 1000000000;

/** @brief A look the player wears: the World Cup season's points unlock them. */
struct DesignS
{
    const char *m_name;     ///< shown name
    const char *m_nameEn;   ///< ... in English
    Color       m_suitA;    ///< suit, body
    Color       m_suitB;    ///< suit, stripes
    Color       m_suitC;    ///< suit, legs
    Color       m_helmet;   ///< helmet
    Color       m_skis;     ///< skis
    int         m_points;   ///< World Cup points (over all seasons) that unlock it
    bool        m_winner;   ///< only for winning a season overall
};

/**
 * @brief Dresses an athlete in a nation's team suit (its layout, colours and helmet).
 * @param[in,out] o     the outfit (body, skis and bib stay)
 * @param[in]     code  the nation's three letters
 */
void nationOutfit( OutfitS &o, const std::string &code );

/** @brief How many looks there are. */
/// (The last four are the career sponsors' rewards: they are no points' and no season's, see Game::designUnlocked.)
constexpr int DesignCount = 12;

/**
 * @param[in] i  0 .. DesignCount - 1 (0: the classic look, the game's own)
 * @return the look
 */
const DesignS &design( int i );

/**
 * @brief An athlete's outfit in a look.
 * @param[in] i       the look
 * @param[in] female  the body
 * @param[in] alpine  short skis, poles
 * @return the outfit
 */
OutfitS designOutfit( int i, bool female, bool alpine );

/** @brief The skinned jumper. */
class Figure
{
public:
    /**
     * @brief Loads both bodies and the clips.
     * @param[in] assets  the assets folder
     * @return false if the bodies are missing
     */
    bool load( const std::string &assets );

    /** @brief Frees everything. */
    void unload();

    /**
     * @brief Poses the figure.
     * @param[in] pose    the body's look from the jump
     * @param[in] cheer   0..1 arms up
     * @param[in] outfit  which body
     * @param[in] dt      seconds
     * @param[in] world   where the jumper is drawn: the motion layer moves the posture (null: the posture as it is,
     *                    the motion layer's memory untouched: a ghost, the pose view)
     */
    void update( const PoseS &pose, float cheer, const OutfitS &outfit, float dt, const Matrix *world = nullptr );

    /**
     * @brief Draws it.
     * @param[in,out] r       the renderer
     * @param[in]     world   model to world (the ski frame: x left, y up, z forward along the skis)
     * @param[in]     outfit  colours, the bib
     * @param[in]     snow    the snow a fall has left on the suit (null: none)
     */
    void draw( Renderer &r, const Matrix &world, const OutfitS &outfit, const SuitSnow *snow = nullptr ) const;

    /**
     * @brief Where the eyes are, behind the goggles, and where the head looks (this frame's pose).
     * @param[in]  world  the figure's matrix
     * @param[out] eye    the eyes' position
     * @param[out] look   the head's forward direction
     */
    void eyes( const Matrix &world, Vector3 &eye, Vector3 &look ) const;

    /**
     * @brief Where the mouth is, under the goggles, and where the head looks (this frame's pose): the breath's clouds.
     * @param[in]  world  the figure's matrix
     * @param[out] mouth  the mouth's position
     * @param[out] look   the head's forward direction
     */
    void mouth( const Matrix &world, Vector3 &mouth, Vector3 &look ) const;

    /** @return this frame's pose, bone by bone in the model's space (the snow a fall leaves on the suit) */
    const std::vector<Transform> &posed() const { return m_posed; }

    /** @return the jumper's real fall (Tumble.h): the game starts it, PoseS::m_fallT shows it */
    Tumble &tumble() { return m_fall; }

    /** @return the jumper's feelings after the jump (Cheer.h): the game starts them, they show at rest */
    Cheer &cheerUp() { return m_cheerUp; }

    /**
     * @brief Where the body is drawn: the caller's frame, or a fall's own.
     * @param[in] world  the caller's frame
     * @return the frame the body is drawn in
     */
    const Matrix &shown( const Matrix &world ) const { return m_tumbling ? m_fallAt : world; }

    /** @return the body in use (0 male, 1 female) */
    int bodyIndex() const { return m_which; }

    /** @return the figure could be loaded */
    bool ready() const { return m_ready; }

    /**
     * @brief A body (the fans use them too).
     * @param[in] i  0 male, 1 female
     * @return the skinned model
     */
    const SkinModel &body( int i ) const { return m_body[i]; }

    /**
     * @brief The idle clip of a body.
     * @param[in] i  0 male, 1 female
     * @return its index
     */
    int idleClip( int i ) const { return m_idle[i]; }

    /**
     * @brief A clip of a body by its name.
     * @param[in] i     0 male, 1 female
     * @param[in] name  the clip (Idle_Loop, Sprint_Loop, Sitting_Idle_Loop, Jog_Fwd_Loop, Walk_Loop, Crouch_Idle_Loop,
     *                  Idle_FoldArms_Loop, Yes, and the crowd's Idle_Talking_Loop, Idle_TalkingPhone_Loop)
     * @return its index, or -1
     */
    int clip( int i, const char *name ) const { return m_body[i].clip( name ); }

    /** @return a round cap (a sphere of 0.135 m: the caps, the hoods and the bob's helmets are made of it) */
    const Mesh &helmet() const { return m_helmet; }

    /** @return the racing helmet that fits the athletes' heads (Gear.h gearHelmet(); draw it oriented with the head) */
    const Mesh &shell() const { return m_shell; }

    /**
     * @brief Shows a clip of a library on the body instead of the postures, without skis (the pose view's --clip: to
     *        look at a library's clips on the game's own figure).
     * @param[in] file  the library (models/quaternius/..., its A_TPose the reference like every library's)
     * @param[in] name  the clip
     * @return false if the clip is not there
     */
    bool previewClip( const std::string &file, const std::string &name );

    /**
     * @brief Where in the clip shown by previewClip() the next update() is.
     * @param[in] seconds  into the clip
     */
    void previewAt( float seconds ) { m_previewAt = seconds; }

private:
    SkinModel              m_body[2];                     ///< male, female
    bool                   m_ready = false;               ///< loaded
    int                    m_which = 0;                   ///< the body in use
    SkinState              m_state;                       ///< the idle clip
    int                    m_idle[2] = { -1, -1 };        ///< its index per body
    int                    m_tpose[2] = { -1, -1 };       ///< the T-pose clip per body (the symmetric base)
    std::vector<Transform> m_posed;                       ///< this frame's pose
    std::vector<Matrix>    m_bones;                       ///< skin matrices
    float                  m_time = 0.0f;                 ///< seconds
    Mesh                   m_ski = {};                    ///< one ski (binding at the origin, tip towards +z)
    Mesh                   m_helmet = {};                 ///< a round cap
    Mesh                   m_shell = {};                  ///< the racing helmet
    Mesh                   m_goggles = {};                ///< goggles
    Mesh                   m_pole = {};                   ///< a ski pole (along +y from the grip)
    Matrix                 m_poleL{}, m_poleR{};          ///< the poles in the model's space
    bool                   m_alpine = false;              ///< the last pose was alpine
    Matrix                 m_skiL{}, m_skiR{};            ///< the skis in the model's space
    Matrix                 m_helmetAt{}, m_gogglesAt{};   ///< helmet and goggles in the model's space
    float                  m_lift = 0.0f;                 ///< the goggles pushed up (at rest after the jump)
    Motion                 m_motion;                      ///< the motion layer (the jumper's, not a ghost's)
    Tumble                 m_fall;                        ///< a real fall (the game starts it, PoseS::m_fallT shows it)
    bool                   m_tumbling = false;            ///< ... shown now: drawn in its frame, m_fallAt
    Matrix                 m_fallAt = MatrixIdentity();   ///< ... the fall's frame in the world
    Cheer                  m_cheerUp;                     ///< the feelings after the jump
    bool                   m_cheering = false;            ///< ... shown now
    int                    m_preview[2] = { -1, -1 };     ///< previewClip(): its index per body (-1: the postures)
    float                  m_previewAt = 0.0f;            ///< ... the second shown

    /** @brief The bones the postures move, found once per body, and the measures taken from its T-pose. */
    struct RigS
    {
        bool    m_found = false;                    ///< looked up
        int     m_pelvis = -1;                      ///< pelvis
        int     m_spine[3] = { -1, -1, -1 };        ///< spine_01 .. spine_03
        int     m_neck = -1;                        ///< neck_01
        int     m_head = -1;                        ///< the head
        int     m_clavicle[2] = { -1, -1 };         ///< left, right
        int     m_upper[2] = { -1, -1 };            ///< upper arms
        int     m_lower[2] = { -1, -1 };            ///< forearms
        int     m_hand[2] = { -1, -1 };             ///< hands
        int     m_thigh[2] = { -1, -1 };            ///< thighs
        int     m_calf[2] = { -1, -1 };             ///< shins
        int     m_foot[2] = { -1, -1 };             ///< feet (the ankles)
        int     m_ball[2] = { -1, -1 };             ///< the balls of the feet
        int     m_finger[2][4][3] = {};             ///< index, middle, ring, pinky: three joints each
        int     m_thumb[2][3] = {};                 ///< the thumbs' joints
        float   m_arm = 0.547f;                     ///< shoulder to wrist (m)
        Vector3 m_hips = { 0.0f, 0.015f, 0.05f };   ///< the hip joints' middle seen from the pelvis bone
        Vector3 m_palm[2] = {};                     ///< each palm's normal in its hand bone's own frame
    };
    RigS m_rig[2];   ///< per body

    /**
     * @brief Finds a body's bones and measures its arms, hips and palms (once).
     * @param[in] i  0 male, 1 female
     */
    void findRig( int i );

    /**
     * @brief Sets the sport's posture on this frame's skeleton (FigurePose.cpp): hips, spine, head, legs, skis, arms,
     *        hands and the turn of a stop; a pure function of the look, so a replay or a ghost poses alike.
     * @param[in] pose   the body's look from the jump
     * @param[in] cheer  0..1 arms up
     */
    void posture( const PoseS &pose, float cheer );
};

}   // namespace coldgold
