/**
 * @file FreestyleTutorial.cpp
 * @brief "Erste Schritte" of aerials and moguls (Tutorial.h): the menu of tricks, the ring at the lip, the twists' hold,
 *        the landing's ring, the judges; and the moguls' beat, the pair of jumps, the lip's and the landing's rings.
 * @author Rene Weller
 */
#include "Freestyle.h"

#include "Tutorial.h"

namespace coldgold
{

namespace
{

/**
 * @brief Adds a step to a tutorial.
 * @param[in,out] tut   the tutorial
 * @param[in]     de    its text, German
 * @param[in]     en    ... English
 * @param[in]     show  the event that makes it appear
 * @param[in]     done  the event that completes it
 * @param[in]     in    the press that completes it
 * @param[in]     slow  the clock's speed while it is shown
 * @param[in]     time  a message: done after this long
 */
void addStep( TutorialS &tut, const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
{
    TutorialStepS s;
    s.m_de = de;
    s.m_en = en;
    s.m_show = show;
    s.m_done = done;
    s.m_input = in;
    s.m_slow = slow;
    s.m_time = time;
    tut.m_steps.push_back( s );
}

}   // namespace

const TutorialS *aerialsTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Aerials";
        tut.m_nameEn = "First steps: aerials";
        addStep( tut,
                 "Willkommen am Start! Mit {left} und {right} w\xC3\xA4hlst du den Sprung: je mehr Salti und Schrauben, desto h\xC3\xB6her der Schwierigkeitsgrad (DD). "
                 "Der R\xC3\xBC" "ckw\xC3\xA4rtssalto mit Schraube ist ein guter Anfang. {action}: los.",
                 "Welcome to the start! {left} and {right} pick the trick: the more flips and twists, the higher its degree of difficulty (DD). "
                 "The back flip with a twist is a good start. {action}: go.",
                 "pick", "go", TutInputE::ACTION, 1.0f, 0.0f );
        addStep( tut,
                 "Die Anfahrt l\xC3\xA4uft von selbst \xE2\x80\x93 der Trainer hat das Tempo eingestellt. Unten schlie\xC3\x9Ft sich ein Ring um {action}: "
                 "dr\xC3\xBC" "cke genau dann, wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 und halte die Taste gedr\xC3\xBC" "ckt.",
                 "The inrun runs by itself \xE2\x80\x93 the coach has set the speed. Down the hill a ring closes round {action}: "
                 "press exactly as it closes \xE2\x80\x93 and keep the button held.",
                 "ring", "pop", TutInputE::NONE, 0.30f, 0.0f );
        addStep( tut,
                 "Solange du {action} h\xC3\xA4ltst, dreht die Schraube. Der Z\xC3\xA4hler zeigt, wie viele Schrauben schon da sind; der Salto l\xC3\xA4uft von selbst.",
                 "As long as you hold {action} the twist turns. The counter shows how many twists are done; the flip runs by itself.",
                 "twist", "twisted", TutInputE::NONE, 0.8f, 0.0f );
        addStep( tut, "Lass los, sobald der Z\xC3\xA4hler voll ist!", "Let go as soon as the counter is full!", "twisted", "", TutInputE::NONE, 0.5f, 2.5f );
        addStep( tut,
                 "Der zweite Ring ist die Landung: tippe {action}, wenn er sich schlie\xC3\x9Ft. Dann \xC3\xB6" "ffnet sich der K\xC3\xB6rper und die Ski gehen parallel zum Hang.",
                 "The second ring is the landing: tap {action} as it closes. The body opens up and the skis go parallel to the slope.",
                 "landring", "landtap", TutInputE::NONE, 0.30f, 0.0f );
        addStep( tut,
                 "F\xC3\xBCnf Richter geben Punkte f\xC3\xBC" "r Luft, Form und Landung; der h\xC3\xB6" "chste und der niedrigste fallen weg, der Rest z\xC3\xA4hlt mal Schwierigkeitsgrad. "
                 "Auf Einsteiger macht das Spiel Schrauben und \xC3\x96" "ffnen auf Wunsch allein. Viel Erfolg!",
                 "Five judges give points for air, form and landing; the highest and the lowest are struck, the rest count times the degree of difficulty. "
                 "On beginner the game does twists and opening up for you if you like. Good luck!",
                 "result", "", TutInputE::NONE, 1.0f, 9.0f );
        return tut;
    }();
    return &t;
}

const TutorialS *mogulsTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Buckelpiste";
        tut.m_nameEn = "First steps: moguls";
        addStep( tut,
                 "Willkommen im Starth\xC3\xA4uschen! Mit {left} und {right} w\xC3\xA4hlst du das Sprungpaar f\xC3\xBC" "r die beiden Schanzen \xE2\x80\x93 oben und unten. {action}: los.",
                 "Welcome to the start gate! {left} and {right} pick the pair of tricks for the two jumps \xE2\x80\x93 top and bottom. {action}: go.",
                 "pick", "go", TutInputE::ACTION, 1.0f, 0.0f );
        addStep( tut,
                 "Auf den Buckeln schlie\xC3\x9Ft sich alle zwei Buckel ein Ring um {action}. Tippe, wenn er sich schlie\xC3\x9Ft: dann gehen die Knie im Takt hoch und runter. "
                 "Die Linie f\xC3\xA4hrt der Skifahrer selbst.",
                 "On the bumps a ring closes round {action} every two bumps. Tap as it closes: then the knees go up and down in the beat. "
                 "The skier takes the line himself.",
                 "pair", "paired", TutInputE::NONE, 0.35f, 0.0f );
        addStep( tut,
                 "Jedes Tippen im Takt gibt ruhige H\xC3\xBC" "ften, gute Schwungnoten und mehr Tempo. Wer den Ring verpasst, kommt aus dem Takt.",
                 "Every tap in the beat gives quiet hips, good turn marks and more speed. Miss a ring and the knees fall out of step.",
                 "streak", "", TutInputE::NONE, 1.0f, 4.0f );
        addStep( tut,
                 "Vor der Schanze: der Ring an der Kante ist der Absprung. Tippe {action}, wenn er sich schlie\xC3\x9Ft \xE2\x80\x93 je genauer, desto mehr Luft.",
                 "Before the jump: the ring at the lip is the take-off. Tap {action} as it closes \xE2\x80\x93 the closer, the more air.",
                 "airring", "airpop", TutInputE::NONE, 0.30f, 0.0f );
        addStep( tut,
                 "In der Luft l\xC3\xA4uft der Trick von selbst. Ein zweiter Ring ist die Landung: tippe {action}, wenn er sich schlie\xC3\x9Ft.",
                 "In the air the trick runs by itself. A second ring is the landing: tap {action} as it closes.",
                 "landring", "landtap", TutInputE::NONE, 0.30f, 0.0f );
        addStep( tut,
                 "F\xC3\xBCnf Richter bewerten die Schw\xC3\xBCnge, zwei die Spr\xC3\xBCnge (mal Schwierigkeitsgrad), die Uhr gibt den Rest. Auf Einsteiger laufen die Knie von selbst. Viel Erfolg!",
                 "Five judges mark the turns, two the jumps (times their degree of difficulty), the clock gives the rest. On beginner the knees run by themselves. Good luck!",
                 "result", "", TutInputE::NONE, 1.0f, 9.0f );
        return tut;
    }();
    return &t;
}

}   // namespace coldgold
