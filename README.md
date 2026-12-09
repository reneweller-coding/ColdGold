# Cold Gold

Ein Wintersport-Spiel in C++20 auf raylib, für Windows, Linux und das Steam Deck: Skispringen und Skifliegen, dazu
Abfahrt, Bob und Curling. Das Spielprinzip lehnt sich an die Skisprung-Klassiker der 2000er an: leicht zu spielen, schwer zu
meistern. Schanzen, Pisten, Bahnen, Athleten und Optik sind eigene Entwürfe. Die Disziplin wählst du im Titelmenü.

Vier Dinge machst du bei jedem Sprung:

1. **Anlauf:** Halte mit dem Stick (links/rechts) das Gleichgewicht in der Spur. Neben der Mitte bremsen die Ski,
   und schief abzuspringen kostet Höhe.
2. **Absprung:** Drücke **A** an der Kante. Je näher am besten Moment (eine Spur vor der Kante), desto kräftiger der
   Absprung. Zu früh lässt dich nach hinten kippen, zu spät nach vorne.
3. **Flug:** Halte die Lage (Stick vor/zurück) im grünen Bereich. Nach dem Absprung sitzt der Körper zurück, also erst
   nach vorne drücken. Böen und die Unruhe des Flugs schieben ihn weiter herum. Ein sauberer V-Stil trägt weit.
4. **Landung:** Drücke **A** kurz vor dem Schnee für den Telemark. Zu spät heißt beidbeinig oder Sturz, zu früh
   kostet Auftrieb und damit Weite.

Gegenwind (grün) strömt den Hang hinauf und trägt dich weiter, Rückenwind (rot) drückt dich herunter. Am Start hast du
nach Grün zehn Sekunden. Wer auf eine gute Böe wartet, fliegt weiter. Gewertet wird wie im Wettkampf: Weitenpunkte,
fünf Haltungsrichter (der höchste und der niedrigste Wert fallen weg) und Windpunkte.

## Schanzen

| Schanze | Art | K-Punkt | HS |
|---|---|---|---|
| Talblick | Normalschanze | 95 m | 106 m |
| Silberkamm | Großschanze | 120 m | 137 m |
| Bergsee | Großschanze mit Gegenhang im Auslauf, Abendlicht | 115 m | 128 m |
| Lichterberg | Großschanze unter Flutlicht | 130 m | 145 m |
| Himmelsleiter | Flugschanze | 200 m | 235 m |
| Adlerwand | Flugschanze, bedeckter Himmel | 215 m | 250 m |
| Wiesenbühl | Mittelschanze zum Lernen | 75 m | 85 m |
| Polarstern | Flugschanze unter Flutlicht | 185 m | 215 m |

Jeder Aufsprunghang wird aus einem Referenzflug gebaut: Er folgt der Flugbahn eines perfekten Sprungs ein paar Meter
darunter. Deshalb passt der Hang immer zur Physik. Wer weit über die Hillsize fliegt, landet dort, wo der Hang flach
wird, und das wird gefährlich.

## Abfahrt

Aus der Starthütte: **A** öffnet den Startstab, ein paar weitere Drücke schieben an. Dann lenkst du mit dem Stick durch
die Tore, **A** gehalten bringt dich in die Hocke, Stick zurück bremst. Ein verpasstes Tor kostet zwei Sekunden, zu
hartes Aufkommen nach einem Sprung oder ein Ausflug in die Netze beendet den Lauf. Drei Zwischenzeiten zeigen den
Abstand zur Bestzeit.

| Piste | Länge | Computer | Charakter |
|---|---|---|---|
| Teufelsgrat | 3,6 km | 1:49 | drei Sprünge, der Klassiker |
| Lärchenhang | 2,9 km | 1:33 | breit und flüssig, im Abendlicht, zum Einfahren |
| Eisnadel | 3,4 km | 1:51 | steil, schmal, vier Sprünge, im Schneetreiben |
| Mondscheinpiste | 3,0 km | 1:33 | Nachtrennen unter Flutlicht, zwei Sprünge |
| Gletscherpfeil | 4,4 km | 2:16 | die längste: Gleiten und Schuss, drei Sprünge |
| Steilwand | 3,1 km | 1:49 | sehr steil, enge Kurven, fünf Sprünge |

Die Pisten sind etwa so lang und schnell wie echte Weltcup-Abfahrten (Spitzen um 150–160 km/h). „Computer“ ist der
saubere Lauf des Computerfahrers; das Feld liegt je nach Schwierigkeit darüber oder knapp darunter.

## Bob

Zwei Läufe im Zweierbob. Am Start schiebt die Mannschaft an: **A** immer wieder drücken, nach 50 m springen Pilot und
Bremser hinein. Dann hältst du mit dem Stick die Linie: Wer in den Kurven schaukelt, verliert Zeit, und wer zu hoch über
die Kante fährt, kippt.

| Bahn | Länge | Kurven | Computer | Charakter |
|---|---|---|---|---|
| Wolfsschlucht | 1,6 km | 16 | 0:59 | im Wald |
| Kristallbahn | 1,6 km | 15 | 0:59 | schnell, mit dem großen Kreisel, im Abendlicht |
| Nordkehre | 1,5 km | 16 | 0:56 | enge, technische Kurven unter Flutlicht |
| Teufelskehren | 1,7 km | 14 | 1:00 | sechs Haarnadelkurven, im Schneetreiben |
| Sonnenbahn | 1,6 km | 14 | 0:57 | weite schnelle Kurven, die schnellste (135 km/h) |
| Mitternachtsbahn | 1,4 km | 17 | 0:57 | ein Labyrinth aus Wechselkurven unter Flutlicht |

Wie echte Bahnen: die engen Kurven oben, wo der Bob noch langsam ist, weite Kurven und längere Geraden weiter unten,
höchstens etwa 4,5 g. Bestzeiten und Geister der kürzeren Bahnen und Pisten von Version 0.1 werden getrennt geführt.

## Curling

Vier Ends gegen den Computer, vier Steine pro Team und End. Der Skip am anderen Ende hält seinen Besen dorthin, wohin
du zielst: **Stick links/rechts** verschiebt ihn, **hoch/runter** wechselt den Drall (im Uhrzeigersinn curlt der Stein
nach rechts, sonst nach links, und zwar umso stärker, je langsamer er wird). **A** startet die Nadel auf der
Gewichtsskala (zu kurz, Guard, Haus, zu weit, Takeout), ein zweites **A** legt das Gewicht fest, und der Werfer gleitet
mit dem Stein aus dem Hack. Solange der Stein läuft, wischst du mit **A gehalten**: Er läuft weiter und curlt weniger.
Punkte gibt es für die Steine, die näher am Button liegen als der beste des Gegners. Steine, die die Hog Line nicht
überqueren, die Seitenbande berühren oder hinter der Back Line landen, sind raus.

Die Schwierigkeit gilt auch hier: Auf **Einsteiger** zeigt eine grüne Linie den Weg des Steins und ein Ring, wo er ohne
weiteres Wischen liegen bleibt, die Nadel läuft langsam und der Computer spielt ungenauer. Auf **Profi** gibt es keine
Hilfen, die Nadel ist schnell und der Computer trifft.

| Bahn | Charakter |
|---|---|
| Bergsee | zugefrorener See im Abendlicht |
| Kurpark | Lichterketten und Flutlicht, nachts |
| Gletscherblick | Mittagssonne vor dem Gletscher |
| Hüttensee | kleine Bahn am Waldrand im Schneetreiben |

## Schwierigkeit

| | Einsteiger | Normal | Profi |
|---|---|---|---|
| Absprung-Toleranz | ±75 ms | ±50 ms | ±34 ms |
| Unruhe im Flug | gering | mittel | hoch |
| Wind | ruhig | wechselnd | böig |
| Absprung-Balken | ja | ja | nein |
| Telemark-Hinweis | ja | nein | nein |

## Steuerung

| | Tastatur | Gamepad / Steam Deck |
|---|---|---|
| Spur halten | ←/→ oder A/D | linker Stick links/rechts |
| Lage im Flug | ↑/↓ oder W/S | linker Stick vor/zurück |
| Abfahrt, Absprung, Telemark | Leertaste / Enter | A (oder rechter Trigger) |
| Kamera wechseln | C | Y |
| Pause | Esc / P | Start |
| Vollbild | F11 / Alt+Enter | |

## Bauen

Windows (Visual Studio 2026):

```powershell
.\build.ps1 -Test -Run
```

Linux (WSL, Steam Deck):

    cmake --preset linux
    cmake --build --preset linux -j 8

raylib 5.5 liegt unter `third_party/raylib`, ein Build braucht also kein Netz. Das Spiel liegt danach in `bin/msvc`
bzw. `bin/linux`. Die Figur und ihre Bewegungen liest es aus `assets/` neben dem Programm, sonst aus dem Quellbaum.

Die Kommandozeile hat ein paar Helfer:

| | |
|---|---|
| `--sim --check` | alle Prüfungen ohne Fenster (siehe unten) |
| `--suite NAME` | mit `--sim` nur ein Teil: `jumping`, `downhill`, `bob`, `curling` oder `settings` |
| `--demo` | der Computer springt |
| `--play`, `--hill N` | gleich an den Start, auf Schanze N |
| `--sport N` | gleich in die Abfahrt (1), den Bob (2) oder zum Curling (3); `--hill N` wählt dort Piste bzw. Bahn |
| `--difficulty N` | Schwierigkeit 0 (Einsteiger) bis 2 (Profi) |
| `--screenshot datei.png --shot-at S` | ein Bild nach S Sekunden |
| `--skeleton` | das Skelett der Figur und die Clips der Bewegungsbibliotheken |

Das Icon (eine Goldmedaille am Band, davor ein Springer im V) zeichnet `python tools/make_icon.py`. Die Steam-Bilder
entstehen mit `_SteamArt/make_steam_art.py compose ColdGold` wie bei den anderen Spielen.

## Prüfungen

`ctest --preset msvc` (oder `.\build.ps1 -Test`) führt fünf Prüfungen ohne Fenster aus; das Linux-Skript führt
sie vor dem Packen ebenfalls aus:

| Test | prüft |
|---|---|
| `jumping` | jede Schanze mit Computerspringern aller Stärken auf allen Schwierigkeiten: Weiten, Stürze, Punkte |
| `downhill` | jede Piste mit dem Computerfahrer: kommt durch alle Tore ins Ziel, Zeit, Spitze, Zwischenzeiten |
| `bob` | jede Bahn: der Eiskanal kommt sich nirgends näher als 14 m, die Computermannschaft kommt ohne Sturz ins Ziel |
| `curling` | Draws treffen ihr Ziel, beide Drallrichtungen curlen gleich weit, Wischen trägt, ein Takeout räumt, Stöße erhalten den Impuls, Hog-Line und Zählung; dazu zwei ganze Computerspiele |
| `settings` | Rekorde überstehen Schreiben und Lesen; alte, nummerierte Rekorde finden ihre Schanze, Piste oder Bahn |

Rekorde stehen in der Einstellungsdatei unter dem Namen der Schanze, Piste oder Bahn (`record:hill:Silberkamm:distance`).
Neue Strecken können also an jeder Stelle der Listen dazukommen.

Bis Version 0.1.0 hieß das Spiel **Weitflug**. Einstellungen und Rekorde liegen jetzt unter `%APPDATA%\ColdGold`
(Linux: `~/.config/coldgold`). Gibt es dort noch keine, liest das Spiel einmal die alte Datei aus `Weitflug` bzw.
`weitflug` und speichert danach unter dem neuen Namen.

## Grafik und Ton

- Der Springer ist der Grundkörper von Quaternius (CC0) im Rennanzug, mit Helm, Brille und Ski. Die Bewegungen der
  Sportart (Hocke, Absprung, V-Stil, Telemark) werden aus der Physik heraus am Skelett gesetzt: Hüfte platzieren,
  Wirbelsäule drehen, Arme und Beine per Zwei-Knochen-IK. Darunter läuft ein Motion-Capture-Clip für die Lebendigkeit.
- Gelände, Schanze, Wald, Dorf und Publikum werden aus dem Schanzenprofil erzeugt, Pisten und Eiskanäle aus ihrem
  Verlauf. Die Fans vorne sind animierte Figuren, die jubeln, wenn es weit geht.
- Der Ton ist vollständig synthetisiert: Fahrtwind, Ski in der Eisspur, das Publikum mit Jubel und Kuhglocken, das
  Startsignal, die Landung.

## Code-Stil

Wie Sunstreak nach den CGVR-Richtlinien (`.clang-format`, 120 Spalten, Doxygen-Kommentare).

## Lizenzen

- raylib: zlib-Lizenz
- Barlow: SIL Open Font License (`assets/fonts/Barlow-OFL.txt`)
- Figuren und Animationen: Quaternius, CC0 (`assets/models/quaternius/LICENSE.txt`)
