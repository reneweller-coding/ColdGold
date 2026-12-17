/**
 * @file BiathlonTutorial.cpp
 * @brief "Erste Schritte" for biathlon: a few strides in the rhythm of the ring, the range, one shot, the finish. The
 *        first lap is shortened for it (Biathlon starts the tutorial 250 m before the range).
 * @author Rene Weller
 */
#include "Biathlon.h"

namespace coldgold
{

const TutorialS *biathlonTutorial()
{
    static const TutorialS t = []
    {
        TutorialS tut;
        tut.m_nameDe = "Erste Schritte: Biathlon";
        tut.m_nameEn = "First steps: biathlon";
        auto step = [&]( const char *de, const char *en, const char *show, const char *done, TutInputE in, float slow, float time )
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
        };
        step( "Willkommen im Stadion! {action}: los.", "Welcome to the stadium! {action}: go.", "race_ready", "go", TutInputE::ACTION, 1.0f, 0.0f );
        step( "Laufen hei\xC3\x9Ft Takt halten: {left} und {right} im Wechsel, immer dann, wenn sich der Ring schlie\xC3\x9Ft. Nicht schneller dr\xC3\xBC" "cken \xE2\x80\x93 im Takt.",
              "Skiing is keeping the beat: {left} and {right} in turn, each time the ring closes. Not faster \xE2\x80\x93 on the beat.", "skiing", "stroke", TutInputE::NONE, 0.5f,
              0.0f );
        step( "Gr\xC3\xBCn und 'Perfekt!' hei\xC3\x9Ft: genau im Takt. Zu fr\xC3\xBC" "h verpufft der Schritt, zu sp\xC3\xA4t l\xC3\xA4uft die Gleitphase aus.",
              "Green and 'Perfect!' means exactly on the beat. Too early wastes the push, too late lets the glide run out.", "", "", TutInputE::NONE, 1.0f, 6.0f );
        step( "Noch ein paar Schritte. Wenn der Puls hoch ist (rot), lauf etwas ruhiger.", "A few more strides. When the pulse is high (red), run a little calmer.", "skiing",
              "stroke_ok", TutInputE::NONE, 0.8f, 0.0f );
        step( "Gleich kommt der Schie\xC3\x9F" "stand. Der L\xC3\xA4ufer legt sich selbst auf die Matte.", "The range is coming. The athlete lies down on the mat by himself.",
              "range_near", "", TutInputE::NONE, 1.0f, 5.0f );
        step( "Auch beim Schie\xC3\x9F" "en z\xC3\xA4hlt der Takt: Der Ring zeigt den ruhigen Moment des Atems. {action}: Schuss, wenn er sich schlie\xC3\x9Ft. {second} halten: Luft anhalten.",
              "Shooting has a beat too: the ring shows the calm moment of the breath. {action}: fire as it closes. Hold {second}: hold your breath.", "range", "shot",
              TutInputE::NONE, 0.35f, 0.0f );
        step( "Ein Treffer l\xC3\xA4sst die Scheibe fallen. Jeder Fehler kostet eine Strafrunde von 75 Metern. Schie\xC3\x9F" " weiter.",
              "A hit drops the target. Every miss costs a penalty loop of 75 metres. Keep shooting.", "shot", "", TutInputE::NONE, 0.6f, 6.0f );
        step( "Das war's: der Rest ist ein Rennen. Lauf weiter ins Ziel.", "That is it: the rest is a race. Carry on to the finish.", "finish", "", TutInputE::NONE, 1.0f, 5.0f );
        return tut;
    }();
    return &t;
}

}   // namespace coldgold
