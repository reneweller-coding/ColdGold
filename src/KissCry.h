/**
 * @file KissCry.h
 * @brief The kiss and cry at the bottom of a judged run ("Kiss & Cry"): a low platform beside the finish area with a
 *        bench, a backdrop in the venue's colours, flower boxes and a monitor for the marks; the coach sits on the bench
 *        in a team jacket, the athlete beside him. While the score comes in they both look up at the board, then the
 *        coach reacts (both arms up at a great score, clapping at a good one, a hand on the athlete's shoulder at a poor
 *        one) and the athlete with the feelings after the run (Cheer.h, seated).
 *
 * The sport places it once, clear of its course, its stands and its cameras, and shows it for the first seconds of its
 * result: the camera cuts to it (camera()), the athlete's body is posed seated on its frame (seat(), benchPlan()), the
 * score's lower third stands over it; the full result tables come after (KissCry::Show) or at a button.
 *
 * @author Rene Weller
 */
#pragma once

#include "Cheer.h"
#include "Figure.h"
#include "Motion.h"
#include "Renderer.h"
#include "Sideline.h"
#include "Ui.h"

#include <raylib.h>

namespace coldgold
{

/** @brief The kiss and cry of one venue. */
class KissCry
{
public:
    KissCry() = default;
    KissCry( const KissCry & ) = delete;
    KissCry &operator=( const KissCry & ) = delete;
    ~KissCry();

    static constexpr float ScoreAt = 1.6f;   ///< the score comes in so many seconds after the cut (s)
    static constexpr float Show = 4.6f;      ///< ... and the result's tables take over then (s)

    /**
     * @brief Places it (the meshes are built at the first draw).
     * @param[in] floor   the floor under the bench's middle (world)
     * @param[in] face    which way the two on the bench look (horizontal; towards the course, the camera's side)
     * @param[in] seed    the venue's own (the backdrop's colours, the coach)
     * @param[in] ground  the surface's height (the platform stands on it)
     * @param[in] context ... its data (kept)
     */
    void place( Vector3 floor, Vector3 face, unsigned seed, MotionGroundF ground, const void *context );

    /** @return placed */
    bool placed() const { return m_placed; }

    /**
     * @brief Moves the coach on.
     * @param[in] figure  the bodies
     * @param[in] t       seconds since the cut to the bench (below 0: not shown; he waits)
     * @param[in] mood    the score: -1 poor .. 1 great
     * @param[in] camera  where the camera is
     * @param[in] dt      seconds
     */
    void update( const Figure &figure, float t, float mood, Vector3 camera, float dt );

    /**
     * @brief Draws the platform, the bench, the backdrop and the coach.
     * @param[in,out] r       the renderer
     * @param[in]     figure  the bodies
     */
    void draw( Renderer &r, const Figure &figure ) const;

    /** @brief Frees the meshes. */
    void unload();

    /**
     * @brief The athlete's frame on the bench (a figure's frame: its floor, x to its left, z the way it looks): the
     *        sport poses its body seated in it (benchPlan()).
     * @return the frame
     */
    Matrix seat() const { return m_seat; }

    /**
     * @brief The television camera on the two: from before the platform, a little above, pushing in slowly.
     * @param[in] t  seconds since the cut
     * @return the camera
     */
    Camera3D camera( float t ) const;

    /**
     * @param[in] t    seconds since the cut to the bench (below 0: not shown)
     * @param[in] len  how long it is shown (after a fall: until the athlete has got up)
     * @return the result's tables are held back now (the kiss and cry is shown)
     */
    static bool shown( float t, float len = Show ) { return t >= 0.0f && t < len; }

    /**
     * @brief The kiss and cry's lower third while it is shown: its name, then the score as it comes in (popping) and
     *        the place it gives, the button that goes on to the tables.
     * @param[in] ui      the HUD
     * @param[in] t       seconds since the cut
     * @param[in] score   the score as the sport writes it ("83,9")
     * @param[in] place   the place it gives ("Platz 4 bisher"), may be empty
     * @param[in] best    a new personal best
     * @param[in] hint    the button's line ("Leertaste: weiter"), may be empty
     * @param[in] title   its title (the finish area of a sport without a bench: "Im Ziel")
     */
    static void drawPanel( const Ui &ui, float t, const std::string &score, const std::string &place, bool best,
                           const std::string &hint, const std::string &title = "Kiss & Cry" );

    /**
     * @brief What a run was worth to the athlete, from its place and a best (the reaction's choice and the coach's mood).
     * @param[in] place  the place the score gives (1 the lead)
     * @param[in] best   a personal best or a record
     * @param[in] fell   the run ended in a fall
     * @param[out] mood  the coach's mood: -1 poor .. 1 great
     * @return the result for Cheer::start()
     */
    static CheerResultE resultOf( int place, bool best, bool fell, float &mood );

private:
    /** @brief Builds the meshes (once, with a window). */
    void build();

    Sideline      m_coach;                     ///< the coach on the bench
    Mesh          m_props = {};                ///< the platform, the bench, the backdrop, the flowers, the monitor
    Mesh          m_glow = {};                 ///< the lit strip and the monitor's screen
    bool          m_built = false;             ///< the meshes are built
    bool          m_placed = false;            ///< placed
    Matrix        m_frame = MatrixIdentity();  ///< the platform's frame (its floor's middle, z the way they look)
    Matrix        m_seat = MatrixIdentity();   ///< the athlete's seat (see seat())
    unsigned      m_seed = 1u;                 ///< the venue's own
    MotionGroundF m_ground = nullptr;          ///< the surface
    const void   *m_groundOf = nullptr;        ///< ... its data
};

}   // namespace coldgold
