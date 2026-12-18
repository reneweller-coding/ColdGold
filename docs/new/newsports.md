# Neue Sportarten und Formate (Runde 6, Zweig newsports)

Texte für das README (Abschnitte nach „Skicross“, „Snowboard Halfpipe“, „Bob“, „Rodeln“ und „Langlauf-Sprint“).

## Snowboardcross

Skicross mit Snowboardern: dieselben Strecken, Läufe zu viert, Achtelfinale bis Finale und dieselbe Kamera, aber auf dem Brett. Zwölf Strecken liegen auf den Skicross-Kursen (Snowboard- und Skicross teilen sich auch in Wirklichkeit die Kurse), jede mit eigenem Namen, Licht und Gelände: Kantenkamm im Abendlicht, Wolkenbrett, Morgenwelle im Morgenrot, Pumpbahn, Kurvenrausch im Schneefall, Canyonritt, Stufenwerk, Laternenwald und Neonkanal unter Flutlicht, Firnfeld über dem Nebelmeer, Fjordwind, Sonnengrat. Auf jeder Strecke gibt es auch das **Team** (drei Fahrer je Nation, Punkte aus den Läufen).

**Der Start** geht im Takt des Starters wie beim Skicross: drei Töne, beim vierten fällt das Gatter – der **Zug** an den Griffen –, danach **dreimal Paddeln** mit den Händen im Schnee und **zweimal Pumpen** über die ersten Wellen. Auf Einsteiger läuft alles nach dem Gatter von selbst.

**Die Fahrt**: Der Fahrer steht quer (regular oder goofy, wie im Big Air gewählt), tief in den Knien, das Brett in den Steilkurven auf der Kante. Wie beim Skicross gibt es Ringe für die Wellen (ein Tipp, dann drückt der Fahrer das Brett in jedes Wellental), den Vorsprung vor jeder Kante, das Überholen aus dem Windschatten und das Brett über die Ziellinie. Linie, Hocke und Bremse macht der Fahrer selbst; Stick und Trigger nur, wenn du willst. Ein bis vier Spieler gleichzeitig (geteilter Bildschirm), Training (zehnmal der Start), Zielfoto bei knappen Läufen.

| | |
|---|---|
| Start, Wellen, Vorsprung, Überholen, Ziel | Leertaste, wenn sich der Ring schließt |
| Linie, Hocke, Bremse (freiwillig) | Pfeile / Stick und Trigger |

Rekorde je Strecke: Bestzeit eines Laufs und bester Platz. `--sport 25 --hill N` (0 Kantenkamm … 11 Sonnengrat, 12 … 23 das Team).

## Slopestyle

Ein Lauf durch einen Park mit sechs Features, gewertet als Ganzes: erst drei **Jibs** (Rail, Box und Wallride, je Park in eigener Reihenfolge), dann **drei Kicker** steigender Größe. Vierzehn Parks in Orten des Ortspools: Gletscherpark, Rosengarten im Abendlicht, Moospark im Schneefall (gut zum Lernen), Adlerhorst, Nebelpark, Polarlicht im Morgenrot, Zedernhang, Tempelpark, Tafelberg, Felsenpark, Almpark und Fjordpark unter Flutlicht, Murmelbahn, Hallenhang. Unten im Ziel stehen Tribünen mit Fans, der Richterturm, das Zielbanner.

**Oben wählst du deine Linie**: sicher (50-50, Wallride, 360/540/720), mittel (Boardslide, Nose Press, Wallride 180 raus, 540/720/900) oder voll (Frontside 270 Lipslide, 270 auf Boardslide, Wallride 360 raus, 720/1080 und Cork 1080). Die Geschwindigkeit vor jedem Feature stellt der Fahrer selbst ein.

1. **Jib**: Leertaste, wenn sich der Ring am Anfang schließt (aufspringen; verpasst: am Feature vorbei). Auf dem Jib bei jedem Ring im Takt tippen – das hält das Brett im Gleichgewicht, sonst rutscht er ab. Am Ende der Ring zum Absprung.
2. **Kicker**: wie im Big Air – am Ring drücken und halten, das Brett dreht; loslassen, wenn der Zähler das Ziel zeigt; Shift halten für den Griff; am zweiten Ring die Landung.

Fünf Richter werten den Gesamteindruck (Schwierigkeit 40, Ausführung 30, Höhe 20, Stil 10); ein Sturz kostet viel. Qualifikation mit zwei Läufen, Finale der besten zehn mit drei Läufen, der beste Lauf zählt. Auf Einsteiger halten die Hilfen das Brett auf dem Jib, landen und greifen. Ein Spieler oder zwei (nacheinander).

| | |
|---|---|
| Linie | ←/→, Leertaste: los |
| Auf, Balance, Ab | Leertaste in den Ringen |
| Absprung und Drehung | Leertaste am Ring drücken und halten, am Ziel loslassen |
| Griff | Shift halten |
| Landung | Leertaste am zweiten Ring |

Rekord je Park: der beste Lauf. `--sport 26 --hill N` (0 Gletscherpark … 13 Fjordpark).

## Monobob (Format des Bobs)

In der Ortswahl des Bobs folgen nach den Bahnen dieselben Bahnen als **Monobob**: ein Pilot schiebt allein an (der Anschub bringt weniger, der Schlitten ist leichter) und lenkt wie im Zweierbob. Eigene Rekorde je Bahn, Ghost, zwei Läufe. `--sport 2 --hill 14 … 27`.

## Doppelsitzer (Format des Rodelns)

In der Ortswahl des Rodelns folgen nach den Bahnen die **Doppelsitzer**: zwei Rodler auf einem Schlitten, am Start sitzend hintereinander, beide ziehen ab und paddeln im Takt; dann liegt der obere auf dem unteren, der untere lenkt. Die Gegner sind Paare („Berger / Lindner“), das Podest zeigt Teams zu zweit. `--sport 9 --hill 14 … 27`.

## Teamsprint (Format des Langlauf-Sprints)

Nach den Sprint-Strecken folgen dieselben Strecken als **Teamsprint**: sechs Teams zu zweit, sechs Teilstrecken im Wechsel über den Stadionabschnitt der Runde. Jedes Team startet seine Teilstrecke mit seinem Rückstand auf das führende (Verfolgung); am Ziel schließt sich der Ring zur **Übergabe** – sauber getroffen spart sie bis zu vier Zehntel. Allein läufst du die Teilstrecken 1, 3 und 5, dein Partner (der Computer) die anderen; zu zweit wechseln sich die Spieler ab. Rekord je Strecke: die Zeit des Teams. `--sport 21 --hill N` (N ab der Zahl der Strecken).
