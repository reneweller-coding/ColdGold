#!/usr/bin/env python3
"""Writes the Steam Input files of Cold Gold into Deploy/steam_input/.

  game_actions_APPID.vdf            the action manifest: the game's actions in sets (Menu, Jumping, Alpine ...), each
                                    with its German and English name. Steam shows these names (and the Steam Deck's own
                                    glyphs for the buttons they sit on) in the controller configurator, and a layout
                                    for the Deck can be made from them. Rename APPID to the game's App ID when there is one.
  controller_neptune_coldgold.vdf   a controller configuration template for the Steam Deck: the Deck's inputs as the
                                    virtual gamepad the game reads through raylib (what it has always read: left stick,
                                    both triggers analog, A B X Y, the d-pad, the bumpers, View and Menu). The trackpads,
                                    the right stick and the gyro do nothing: the game has no use for them.

The game itself does not call the Steam Input API; it reads the pad that Steam shows it. So the template is what takes
effect, the manifest is the readable description of what each control does in each kind of sport (and what a later
Steam Input API integration would switch between).

Run from the repository root:  python tools/make_steam_input.py [--check]
--check only validates the files that are there (braces, quotes, every action has a text in both languages).
"""
import re
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parent.parent / "Deploy" / "steam_input"

# --------------------------------------------------------------------------------------------------------------------
# The action sets. Per set: its names, then the actions by kind. A StickPadGyro action takes a whole stick (two axes),
# an AnalogTrigger action one trigger's travel, a Button action one press. (id, German, English) per action.
SETS = [
    ("Menu", "Menü", "Menu", {
        "stick": [("menu_move", "Im Menü bewegen (Stick)", "Move in the menu (stick)")],
        "button": [
            ("menu_up", "Nach oben (Steuerkreuz)", "Up (d-pad)"),
            ("menu_down", "Nach unten (Steuerkreuz)", "Down (d-pad)"),
            ("menu_left", "Wert verringern, zurück blättern (Steuerkreuz)", "Lower the value, previous page (d-pad)"),
            ("menu_right", "Wert erhöhen, weiter blättern (Steuerkreuz)", "Raise the value, next page (d-pad)"),
            ("menu_accept", "Bestätigen", "Accept"),
            ("menu_back", "Zurück", "Back"),
            ("menu_pause", "Pause", "Pause"),
            ("menu_photo", "Fotomodus", "Photo mode"),
        ],
    }),
    ("Jumping", "Skispringen", "Ski jumping", {
        "stick": [("jump_stick", "Gleichgewicht halten (links/rechts), V öffnen (zurück)",
                   "Keep the balance (left/right), open the V (pull back)")],
        "button": [
            ("jump_takeoff", "Absprung und Landung (Telemark)", "Take-off and landing (telemark)"),
            ("jump_view", "Ansicht und Wiederholung", "View and replay"),
            ("jump_pause", "Pause", "Pause"),
        ],
    }),
    ("Alpine", "Alpin", "Alpine", {
        "stick": [("alpine_steer", "Lenken (Abfahrt, Riesenslalom), Kantenwechsel antippen (Slalom)",
                   "Steer (downhill, giant slalom), tap the edge change (slalom)")],
        "trigger": [
            ("alpine_trigger_left", "Bremsen (Abfahrt), Linkskurve antippen (Slalom)", "Brake (downhill), tap a left turn (slalom)"),
            ("alpine_trigger_right", "Hocke, so tief wie gedrückt (Abfahrt), Rechtskurve antippen (Slalom)",
             "Tuck, as deep as pressed (downhill), tap a right turn (slalom)"),
        ],
        "button": [
            ("alpine_action", "Start im Takt, Hocke halten", "Start on the beat, hold the tuck"),
            ("alpine_view", "Ansicht und Wiederholung", "View and replay"),
            ("alpine_pause", "Pause", "Pause"),
        ],
    }),
    ("Skicross", "Skicross", "Ski cross", {
        "stick": [("cross_steer", "Lenken", "Steer")],
        "button": [
            ("cross_gate", "Start im Takt, Vorspringen vor der Kante", "Start on the beat, pre-jump at the edge"),
            ("cross_pump", "Wellen pumpen (halten und loslassen)", "Pump the rollers (hold and release)"),
            ("cross_view", "Zeitlupe des Zieleinlaufs", "Slow motion of the finish"),
            ("cross_pause", "Pause", "Pause"),
        ],
    }),
    ("Sliding", "Eiskanal", "Sliding", {
        "stick": [("slide_steer", "Linie halten (Bob), kleine Gewichtsverlagerungen (Skeleton, Rodeln)",
                   "Hold the line (bob), small shifts of weight (skeleton, luge)")],
        "button": [
            ("slide_push", "Anschieben im grünen Fenster", "Push in the green window"),
            ("slide_view", "Ansicht", "View"),
            ("slide_pause", "Pause", "Pause"),
        ],
    }),
    ("Skating", "Laufen und Schlittschuh", "Skating and striding", {
        "trigger": [
            ("skate_trigger_left", "Linker Abdruck antippen (Eisschnelllauf, Shorttrack)", "Tap the left push (speed skating, short track)"),
            ("skate_trigger_right", "Rechter Abdruck antippen", "Tap the right push"),
        ],
        "stick": [("skate_stick", "Linie ein wenig enger (nach links gehalten), Langlauf: im Takt links/rechts",
                   "The line a little tighter (held left), cross-country: left/right on the beat")],
        "button": [
            ("skate_sprint", "Sprint (halten), Kufe vor im Ziel", "Sprint (hold), the blade forward at the line"),
            ("skate_view", "Ansicht", "View"),
            ("skate_pause", "Pause", "Pause"),
        ],
    }),
    ("Shooting", "Biathlon", "Biathlon", {
        "stick": [("shoot_aim", "Zielen durch das Zielfernrohr (am Stand), Skaten links/rechts im Takt (Strecke)",
                   "Aim through the scope (at the range), skate left/right on the beat (course)")],
        "trigger": [("shoot_trigger", "Schuss (Trigger langsam durchziehen)", "Shoot (squeeze the trigger)")],
        "button": [
            ("shoot_fire", "Schuss, Skating-Schritt", "Shot, skating step"),
            ("shoot_breath", "Luft anhalten (beruhigt das Zielfernrohr)", "Hold the breath (steadies the scope)"),
            ("shoot_view", "Ansicht", "View"),
            ("shoot_pause", "Pause", "Pause"),
        ],
    }),
    ("Stones", "Curling und Eisstock", "Curling and Eisstock", {
        "stick": [("stone_aim", "Zielen (links/rechts), Drall wechseln (hoch/runter)", "Aim (left/right), change the turn (up/down)")],
        "button": [
            ("stone_weight", "Nadel starten und Gewicht festlegen, Ausholen", "Start the needle and fix the weight, the swing"),
            ("stone_sweep", "Wischen, solange der Stein läuft (halten)", "Sweep while the stone runs (hold)"),
            ("stone_view", "Ansicht", "View"),
            ("stone_pause", "Pause", "Pause"),
        ],
    }),
    ("Freestyle", "Freestyle und Snowboard", "Freestyle and snowboard", {
        "stick": [("trick_stick", "Richtung der Figur, Landung gerade halten", "Direction of the trick, keep the landing straight")],
        "button": [
            ("trick_tap", "Absprung, Figur antippen, Landung", "Take-off, tap the trick, landing"),
            ("trick_hold", "Figur halten (Knie im Takt, Grab)", "Hold the trick (knees on the beat, grab)"),
            ("trick_second", "Zweite Taste (Zusatzfigur)", "Second button (extra trick)"),
            ("trick_view", "Ansicht", "View"),
            ("trick_pause", "Pause", "Pause"),
        ],
    }),
    ("Skimo", "Skibergsteigen", "Ski mountaineering", {
        "trigger": [
            ("skimo_trigger_left", "Linker Schritt (im Takt)", "Left step (on the beat)"),
            ("skimo_trigger_right", "Rechter Schritt (im Takt)", "Right step (on the beat)"),
        ],
        "stick": [("skimo_stick", "Abfahrt lenken", "Steer the descent")],
        "button": [
            ("skimo_key_a", "Taste A in Spitzkehre und Wechsel (wenn der Ring schließt)", "Key A in a kick turn or a transition (when the ring closes)"),
            ("skimo_key_b", "Taste B in Spitzkehre und Wechsel", "Key B in a kick turn or a transition"),
            ("skimo_key_x", "Taste X in Spitzkehre und Wechsel", "Key X in a kick turn or a transition"),
            ("skimo_key_y", "Taste Y in Spitzkehre und Wechsel", "Key Y in a kick turn or a transition"),
            ("skimo_pause", "Pause", "Pause"),
        ],
    }),
]


def q(s: str) -> str:
    """A VDF string: in quotes, a quote or backslash escaped."""
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def manifest() -> str:
    t = []
    t.append("// Cold Gold: the Steam Input action manifest. Written by tools/make_steam_input.py, do not edit by hand.")
    t.append("// Rename this file to game_actions_<App ID>.vdf (the number Steamworks gives the game) and upload it in Steamworks")
    t.append("// under Steam Input; until then the controller template next to it is what a Steam Deck needs.")
    t.append('"In Game Actions"')
    t.append("{")
    t.append('\t"actions"')
    t.append("\t{")
    for name, de, en, kinds in SETS:
        t.append(f"\t\t{q(name)}")
        t.append("\t\t{")
        t.append(f'\t\t\t"title"\t\t"#Set_{name}"')
        if "stick" in kinds:
            t.append('\t\t\t"StickPadGyro"')
            t.append("\t\t\t{")
            for aid, _de, _en in kinds["stick"]:
                t.append(f"\t\t\t\t{q(aid)}")
                t.append("\t\t\t\t{")
                t.append(f'\t\t\t\t\t"title"\t\t"#Action_{aid}"')
                t.append('\t\t\t\t\t"input_mode"\t\t"joystick_move"')
                t.append("\t\t\t\t}")
            t.append("\t\t\t}")
        if "trigger" in kinds:
            t.append('\t\t\t"AnalogTrigger"')
            t.append("\t\t\t{")
            for aid, _de, _en in kinds["trigger"]:
                t.append(f'\t\t\t\t{q(aid)}\t\t"#Action_{aid}"')
            t.append("\t\t\t}")
        if "button" in kinds:
            t.append('\t\t\t"Button"')
            t.append("\t\t\t{")
            for aid, _de, _en in kinds["button"]:
                t.append(f'\t\t\t\t{q(aid)}\t\t"#Action_{aid}"')
            t.append("\t\t\t}")
        t.append("\t\t}")
    t.append("\t}")
    t.append('\t"localization"')
    t.append("\t{")
    for lang, idx in (("english", 2), ("german", 1)):
        t.append(f"\t\t{q(lang)}")
        t.append("\t\t{")
        for name, de, en, kinds in SETS:
            t.append(f'\t\t\t"Set_{name}"\t\t{q(de if idx == 1 else en)}')
            for kind in ("stick", "trigger", "button"):
                for aid, ade, aen in kinds.get(kind, []):
                    t.append(f'\t\t\t"Action_{aid}"\t\t{q(ade if idx == 1 else aen)}')
        t.append("\t\t}")
    t.append("\t}")
    t.append("}")
    return "\n".join(t) + "\n"


def binding_group(gid: int, mode: str, inputs: dict, extra: str = "") -> str:
    """One input group: its mode and, per input, the activator that outputs one virtual-gamepad button."""
    t = [f'\t"group"', "\t{", f'\t\t"id"\t\t"{gid}"', f'\t\t"mode"\t\t"{mode}"', '\t\t"inputs"', "\t\t{"]
    for name, (activator, binding) in inputs.items():
        t += [f"\t\t\t{q(name)}", "\t\t\t{", '\t\t\t\t"activators"', "\t\t\t\t{", f"\t\t\t\t\t{q(activator)}", "\t\t\t\t\t{",
              '\t\t\t\t\t\t"bindings"', "\t\t\t\t\t\t{"]
        if binding:
            t.append(f'\t\t\t\t\t\t\t"binding"\t\t{q(binding)}')
        t += ["\t\t\t\t\t\t}", "\t\t\t\t\t}", "\t\t\t\t}", "\t\t\t}"]
    t.append("\t\t}")
    if extra:
        t.append(extra)
    t.append("\t}")
    return "\n".join(t)


def template() -> str:
    t = []
    t.append("// Cold Gold: a Steam Deck controller configuration. Written by tools/make_steam_input.py, do not edit by hand.")
    t.append("// The Deck's inputs as the virtual gamepad the game reads: the left stick, the triggers (analog), A B X Y, the")
    t.append("// d-pad, the bumpers, View and Menu. Trackpads, the right stick, the back grips and the gyro are unused.")
    t.append('"controller_mappings"')
    t.append("{")
    t.append('\t"version"\t\t"3"')
    t.append('\t"title"\t\t"#Title"')
    t.append('\t"description"\t\t"#Description"')
    t.append('\t"controller_type"\t\t"controller_neptune"')
    t.append('\t"localization"')
    t.append("\t{")
    t.append('\t\t"english"\n\t\t{\n\t\t\t"Title"\t\t"Cold Gold"\n\t\t\t"Description"\t\t"For Cold Gold: the left stick steers and aims, the triggers are analog, A/B/X/Y and the d-pad as on an Xbox pad. Trackpads, right stick and gyro are not used."\n\t\t}')
    t.append('\t\t"german"\n\t\t{\n\t\t\t"Title"\t\t"Cold Gold"\n\t\t\t"Description"\t\t"Für Cold Gold: linker Stick zum Lenken und Zielen, die Trigger analog, A/B/X/Y und Steuerkreuz wie am Xbox-Pad. Trackpads, rechter Stick und Gyro werden nicht benutzt."\n\t\t}')
    t.append("\t}")
    full = lambda b: ("Full_Press", b)
    t.append(binding_group(0, "four_buttons", {"button_a": full("xinput_button A"), "button_b": full("xinput_button B"),
                                               "button_x": full("xinput_button X"), "button_y": full("xinput_button Y")}))
    t.append(binding_group(1, "dpad", {"dpad_north": full("xinput_button dpad_up"), "dpad_south": full("xinput_button dpad_down"),
                                       "dpad_east": full("xinput_button dpad_right"), "dpad_west": full("xinput_button dpad_left")},
                           '\t\t"settings"\n\t\t{\n\t\t\t"requires_click"\t\t"0"\n\t\t}'))
    # The left stick: a joystick (the game has its own dead zone option, so Steam's stays at its default); its click is the
    # left stick button (unused by the game, kept as on a pad).
    t.append(binding_group(2, "joystick_move", {"click": full("xinput_button JOYSTICK_LEFT")}))
    t.append(binding_group(3, "trigger", {}, '\t\t"settings"\n\t\t{\n\t\t\t"output_trigger"\t\t"1"\n\t\t}'))
    t.append(binding_group(4, "trigger", {}, '\t\t"settings"\n\t\t{\n\t\t\t"output_trigger"\t\t"2"\n\t\t}'))
    t.append(binding_group(5, "switches", {
        "button_escape": full("xinput_button start"), "button_menu": full("xinput_button select"),
        "left_bumper": full("xinput_button shoulder_left"), "right_bumper": full("xinput_button shoulder_right"),
        "button_back_left": full(""), "button_back_right": full(""), "button_back_left_upper": full(""),
        "button_back_right_upper": full("")}))
    # Trackpads and the right stick: present, bound to nothing (a mouse could be put on the right trackpad here).
    t.append(binding_group(6, "single_button", {"click": ("Soft_Press", "")}))
    t.append(binding_group(7, "joystick_move", {"click": full("")}))
    t.append('\t"preset"')
    t.append("\t{")
    t.append('\t\t"id"\t\t"0"')
    t.append('\t\t"name"\t\t"Default"')
    t.append('\t\t"group_source_bindings"')
    t.append("\t\t{")
    for gid, src in ((5, "switch active"), (0, "button_diamond active"), (1, "dpad active"), (2, "joystick active"),
                     (3, "left_trigger active"), (4, "right_trigger active"), (6, "left_trackpad inactive"),
                     (7, "right_joystick inactive")):
        t.append(f'\t\t\t"{gid}"\t\t"{src}"')
    t.append("\t\t}")
    t.append("\t}")
    t.append('\t"settings"')
    t.append("\t{")
    t.append('\t\t"left_trackpad_mode"\t\t"0"')
    t.append('\t\t"right_trackpad_mode"\t\t"0"')
    t.append("\t}")
    t.append("}")
    return "\n".join(t) + "\n"


def check(path: Path) -> list:
    """Problems of a VDF file: braces, quotes and (for the manifest) the texts."""
    text = path.read_text(encoding="utf-8")
    bad = []
    depth = 0
    for n, line in enumerate(text.splitlines(), 1):
        bare = line.split("//")[0]
        code = re.sub(r'"(\\.|[^"\\])*"', "", bare)
        if bare.count('"') % 2:
            bad.append(f"{path.name}:{n}: an odd number of quotes")
        depth += code.count("{") - code.count("}")
        if depth < 0:
            bad.append(f"{path.name}:{n}: a closing brace without an opening one")
    if depth != 0:
        bad.append(f"{path.name}: braces do not balance ({depth})")
    if path.name.startswith("game_actions"):
        used = set(re.findall(r'"#((?:Set|Action)_\w+)"', text))
        for lang in ("english", "german"):
            block = text[text.index(f'"{lang}"'):]
            have = set(re.findall(r'"((?:Set|Action)_\w+)"\s+"', block.split("}")[0]))
            for k in sorted(used - have):
                bad.append(f"{path.name}: {lang} lacks the text {k}")
    return bad


def main() -> int:
    if "--check" not in sys.argv:
        OUT.mkdir(parents=True, exist_ok=True)
        (OUT / "game_actions_APPID.vdf").write_text(manifest(), encoding="utf-8", newline="\n")
        (OUT / "controller_neptune_coldgold.vdf").write_text(template(), encoding="utf-8", newline="\n")
        print("written to", OUT)
    problems = []
    for f in sorted(OUT.glob("*.vdf")):
        problems += check(f)
    for p in problems:
        print("PROBLEM", p)
    print("ok" if not problems else f"{len(problems)} problems")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
