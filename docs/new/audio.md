# Musik und Stimmen (für „Grafik und Ton“ und „Optionen“ im README)

## Grafik und Ton (ersetzt den letzten Punkt „Der Ton ist vollständig synthetisiert …“)

- Fahrtwind, Ski in der Eisspur, das Publikum mit Jubel und Kuhglocken, das Startsignal, die Landung, die Schüsse und
  die Blechbläser-Fanfaren für Rekorde und Siege sind synthetisiert. Musik und Stimmen sind lokal erzeugt und liegen
  als OGG unter `assets/music` und `assets/voice/de|en` (Werkzeuge in `tools/`, siehe unten).
- **Musik** (ACE-Step 1.5, instrumental, jede Schleife aus zwei Aufnahmen nahtlos im Takt verkettet):

  | Wo | Stück |
  |---|---|
  | Titelmenü | Hauptthema: Glockenspiel, Schlittenglocken, Streicher, Horn |
  | Winterspiele, Weltcup (Programm und Medaillenspiegel) | ruhig und stolz, Klavier-Ostinato, Streicher |
  | Siegerehrung | eine eigene, hymnenartige Bläser- und Streicherweise (keine echte Hymne) |
  | Stadion zwischen den Läufen | Pop-Rock aus den Lautsprechern; Eisstockschießen und Curling im Kurpark: bayerische Blasmusik; Nachtwettbewerbe (Flutlicht), Skicross, Shorttrack: kühler Elektro-Beat |
  | Ergebnis | ein kurzer Jingle für einen Podestplatz (Platz 2 und 3; der Sieg hat seine Fanfare) und einer für das Ergebnis |

  Die Stücke blenden ineinander über; unter einer Stimme tritt die Musik um 8 dB zurück, unter Fanfare und Jingle um
  10 dB. Die Stadionmusik spielt zwischen den Läufen: nach den Durchsagen zum Ergebnis, bis zum nächsten Start (bei
  Curling und Eisstock zwischen den Ends und Kehren). In der Demo spielt wie bisher keine Musik.
- **Stimmen** (Qwen3-TTS, eigene Stimmen nach Beschreibung, Deutsch und Englisch nach der Spielsprache):
  - der **Stadionsprecher** über die Lautsprecher, mit Echo von den Tribünen und Nachhall: Startnummer und Nation
    („Startnummer elf, aus Norwegen“), Start („Achtung! … Abfahrt frei!“, „Bahn frei!“, „Auf die Plätze! … Fertig!“),
    Zwischenzeiten („Zwischenzeit: zwölf Hundertstel vor“), Weiten, Zeiten und Punkte mit Platz („hundertachtunddreißig
    Komma fünf Meter, Platz eins“, „eine Minute zweiundfünfzig Komma drei vier, Platz drei“), Bestzeit, Bestweite,
    Schanzenrekord, Runden (Viertelfinale … Finale, letzte Runde), Ends und Kehren mit Punkten, die Eröffnung der
    Winterspiele, „Als Nächstes: Biathlon“, die Medaillen („Gold für Norwegen!“) und die Siegerehrung. Die Ansagen
    werden im Spiel aus gesprochenen Teilen zusammengesetzt (Zahlen 0–300, „Komma“, „Meter“, Plätze 1–30, Nationen);
  - die **Fernsehkommentatorin**: Sturz, Telemark, perfekter Absprung, Führung, Fehlschuss, fehlerfrei, Überholen,
    Fotofinish, Tor verpasst, Curling- und Eisstock-Rufe und 40 lebhafte Reaktionen je Sprache. Nie dieselbe zweimal
    hintereinander, neun Sekunden Pause nach einer Reaktion (dreieinhalb nach einem Schlüsselmoment), höchstens sechs
    in der Minute.
  - Namen werden nie gesprochen, nur Startnummer und Nation.
- `--audio-test datei.wav` schreibt neben dem synthetisierten Sprung `datei_cast.wav`: eine Übertragung in beiden
  Sprachen (Menü, Eröffnung, ein Sprung und ein Abfahrtslauf mit Durchsagen über Publikum und Wind, Jingle, die
  Stadionmusik dreier Orte, die Siegerehrung) und gibt Gesagtes und Pegel aus.

## Optionen (ergänzen)

| Option | |
|---|---|
| Musik und Fanfaren | an/aus (alle Musikstücke und Jingles) |
| Musiklautstärke | 0–100 % in Schritten von 10, Standard 70 % (unter der Gesamtlautstärke) |
| Kommentar (Stadionsprecher, Fernsehen) | an/aus |
| Lautstärke der Stimmen | 0–100 % in Schritten von 10, Standard 100 % |

## Werkzeuge (für „Bauen“)

| Werkzeug | |
|---|---|
| `tools/make_music.py` | `tools/music.json` → ACE-Step (AudioGenerator) → `assets/music/*.ogg`: Schleifen aus zwei Aufnahmen im Takt verkettet, Jingles in zwei Fassungen, alle auf eine Lautheit; `--check` misst Länge, Lautheit, Spitze und Löcher |
| `tools/make_voices.py` | `tools/voices.json` (Stimmbeschreibungen) und `tools/voice_lines.json` (Sätze) plus Zahlen, Plätze, Nationen, Medaillen, Sportarten → Qwen3-TTS (VoiceLab) → `assets/voice/de|en/*.ogg`; jede Aufnahme wird zuerst entrauscht (Spektral-Gate, kein Zischeln zwischen den Wörtern), dann kommen Hochpass, beim Stadionsprecher dazu zwei leise kurze Echos und beim Kommentator ein sehr sanfter Kompressor; keine Verzerrung. `--levels` misst jede Datei (Rauschboden in den Pausen ≤ −55 dB, Spitze ≤ −1 dBFS) |
| `tools/check_voices.py` | hört die Aufnahmen mit Whisper ab und schreibt, was neu gesprochen werden muss (`make_voices.py --redo`) |
| `tools/gpu_queue.py` | startet GPU-Arbeit erst, wenn die GPU frei ist (`GPU_BELEGT.txt`, 24 GB frei) |
