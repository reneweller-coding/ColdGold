/**
 * @file JumpTutorial.cpp
 * @brief "Erste Schritte" for ski jumping and for the Nordic combined (see Tutorial.h). Ski jumping is not a Sport of the
 *        registry, its jump runs in the Game: the Game reports the moments below every frame they hold (a step that is not
 *        shown yet waits for its event, which a frame carries only once), and the steps slow the clock where the player has
 *        to act.
 *
 * The events the game reports for the jumping: "gate" (on the bar), "green" (the start light is green), "inrun",
 * "takeoff_near" (the last seconds before the edge), "takeoff" (once: the jump is made), "air" (in the air), "v_open",
 * "landing_near" (the snow comes closer), "telemark_set", "landed", "fell". For the cross-country race (the Biathlon
 * class in the Nordic combined): "race_ready", "skiing", "stroke", "stroke_ok".
 * @author Rene Weller
 */
#include "Tutorial.h"

namespace coldgold
{

namespace
{

/** @brief Adds a step. */
void add( TutorialS &t, const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
{
    TutorialStepS s;
    s.m_de = de;
    s.m_en = en;
    s.m_show = show;
    s.m_done = done;
    s.m_input = in;
    s.m_slow = slow;
    s.m_time = time;
    t.m_steps.push_back( s );
}

/** @brief The jump's steps, from the bar to the snow (both tutorials begin with them). */
void jumpSteps( TutorialS &t, bool nordic )
{
    if ( nordic )
        add( t, "Nordische Kombination: erst ein Sprung, dann der Langlauf. Je weiter du springst, desto fr\xC3\xBC" "her l\xC3\xA4ufst du los.",
             "Nordic combined: a jump first, then the cross-country race. The further you jump, the earlier you start the race.", "gate", "green",
             TutInputE::NONE, 1.0f, 0.0f );
    else
        add( t, "Willkommen auf der Schanze! Der Springer sitzt auf dem Balken. Warte, bis die Ampel gr\xC3\xBCn wird.",
             "Welcome to the hill! The jumper sits on the bar. Wait for the start light to turn green.", "gate", "green", TutInputE::NONE, 1.0f, 0.0f );
    add( t, "Gr\xC3\xBCn! {action} dr\xC3\xBC" "cken: er schiebt sich ab. Die Hocke im Anlauf \xC3\xBC" "bernimmt der Springer.",
         "Green! Press {action}: he pushes off. The tuck in the in-run is his own business.", "green", "inrun", TutInputE::ACTION, 1.0f, 0.0f );
    add( t, "Gleich kommt die Kante. Ein Ring schlie\xC3\x9Ft sich: {action} im richtigen Moment dr\xC3\xBC" "cken, wenn er gr\xC3\xBCn leuchtet. Das ist der Absprung.",
         "The edge is coming. A ring closes: press {action} at the right moment, when it glows green. That is the take-off.", "takeoff_near",
         "takeoff", TutInputE::ACTION, 0.3f, 0.0f );
    add( t, "Das Wort zeigt, wie genau du warst: 'Perfekt!' tr\xC3\xA4gt am weitesten. Zu fr\xC3\xBC" "h oder zu sp\xC3\xA4t gibt weniger Schwung.",
         "The word shows how exact you were: 'Perfect!' carries furthest. Too early or too late gives less lift.", "takeoff", "", TutInputE::NONE,
         0.7f, 4.0f );
    add( t, "In der Luft: {stick} zur\xC3\xBC" "ckziehen und halten, bis das V offen ist. Auf Einsteiger macht das Spiel das f\xC3\xBC" "r dich.",
         "In the air: pull the {stick} back and hold it until the V is open. On beginner the game does it for you.", "air", "v_open",
         TutInputE::NONE, 0.5f, 0.0f );
    add( t, "Halte den K\xC3\xB6rper waagerecht: kippt er, lehne dich mit {left} oder {right} dagegen. Ein voller Ausschlag gen\xC3\xBC" "gt. Auf Einsteiger h\xC3\xA4lt das Spiel ihn gerade.",
         "Keep the body level: if it tips, lean against it with {left} or {right}. A full push is enough. On beginner the game holds it level.",
         "air", "", TutInputE::NONE, 0.6f, 5.0f );
    add( t, "Gleich ist der Boden da. Der Ring zeigt den Telemark: {action} dr\xC3\xBC" "cken, wenn er gr\xC3\xBCn ist. Auf Einsteiger setzt ihn das Spiel zur Not selbst.",
         "The snow is coming. The ring shows the telemark: press {action} when it is green. On beginner the game sets it if you do not.",
         "landing_near", "telemark_set", TutInputE::ACTION, 0.3f, 0.0f );
    add( t, nordic ? "Gelandet! Weiter geht's mit der Wertung und dem Start zum Langlauf." : "Gelandet! Weite und Haltungsnoten stehen gleich im Ergebnis.",
         nordic ? "Landed! The result follows, then the start of the cross-country race." : "Landed! The distance and the style marks come with the result.",
         "landed", "", TutInputE::NONE, 1.0f, 4.0f );
}

}   // namespace

const TutorialS *jumpTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Skispringen";
        tut.m_nameEn = "First steps: ski jumping";
        jumpSteps( tut, false );
        return tut;
    }();
    return &t;
}

const TutorialS *nordicTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Nordische Kombination";
        tut.m_nameEn = "First steps: Nordic combined";
        jumpSteps( tut, true );
        add( tut, "Der Langlauf: {action} startet. Du l\xC3\xA4ufst zeitversetzt, wie du gesprungen bist.",
             "The race: {action} starts it. You start as late as your jump says.", "race_ready", "skiing", TutInputE::ACTION, 1.0f, 0.0f );
        add( tut, "Schwinge den {stick} nach links, dann nach rechts \xE2\x80\x93 jedes Mal, wenn der Ring sich schlie\xC3\x9Ft. Der Takt z\xC3\xA4hlt, nicht das Tempo.",
             "Swing the {stick} to the left, then to the right \xE2\x80\x93 each time the ring closes. The beat counts, not the speed.", "skiing", "stroke_ok",
             TutInputE::NONE, 0.7f, 0.0f );
        add( tut, "'Perfekt!' im gr\xC3\xBCnen Fenster. Schneller dr\xC3\xBC" "cken bringt nichts: zu fr\xC3\xBC" "he St\xC3\xB6\xC3\x9F" "e verpuffen und treiben den Puls.",
             "'Perfect!' in the green window. Pushing faster gets you nothing: early pushes fizzle and raise the pulse.", "stroke_ok", "", TutInputE::NONE,
             0.8f, 5.0f );
        add( tut, "Bei \xC2\xBB\xC3\x9C" "bers\xC3\xA4uert\xC2\xAB oder hohem Puls: einen Takt aussetzen. Bergab {stick} zur\xC3\xBC" "ck: Hocke, der Puls sinkt.",
             "On a high pulse: skip a beat. Downhill, {stick} back: the tuck brings the pulse down.", "skiing", "", TutInputE::NONE, 1.0f, 6.0f );
        return tut;
    }();
    return &t;
}

}   // namespace coldgold
