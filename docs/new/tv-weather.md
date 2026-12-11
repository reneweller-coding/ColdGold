# Fernsehgrafik, Wetter und Bildrate (Zweig tv-weather)

## Für „Spielmodi“ (nach dem Absatz „Flug über die Anlage“)

**Fernsehbild:** Alle Sportarten laufen wie eine Übertragung. Unten rechts steht das Senderlogo (die goldene
CG-Plakette) mit „LIVE“ und rotem Licht, in der Zeitlupe „WIEDERHOLUNG“. Bauchbinden gleiten unten links herein und
wieder hinaus: zu Beginn Ort, Wetter und Ereignis, beim Skispringen der Springer mit Startnummer, Nation, Platz und
Rückstand. Schneidet die Kamera um, wischt das neue Bild hinter einem schmalen, schrägen Balken mit Goldkante über das
alte; in die Zeitlupe hinein und wieder heraus fährt der breite Stinger mit Plakette und „WIEDERHOLUNG“ bzw. „LIVE“
durchs Bild. Ergebnistabellen bauen sich hinter einer Goldlinie von oben auf. Während eine Sportart lädt, steht die
Sendetafel („gleich live“); der Stinger wischt sie in das erste Bild.

**Wetter:** Jeder Ort hat sein Licht (Sonne, Abendsonne, Flutlicht, Schneefall); dazu kommen wechselhaftes Wetter, bei
dem Wolkenschatten über den Schnee ziehen, Nebel, der im Tal um den Auslauf liegt, der **Schneesturm** (Böen treiben
den Schnee waagrecht als Schlieren durchs Bild, die Sicht schließt und öffnet sich, loser Schnee fegt in Fahnen über
den Boden, die Bäume biegen sich, kaum Schatten) und der **Sonnenaufgang** (tiefe Sonne von der anderen Seite,
rosa-orangener Himmel mit angestrahlten Wolken, lange blaue Schatten, Alpenglühen). In Tournee, Weltcup-Saison,
Winterspielen und Tagesaufgabe bringt jeder Wettkampf sein eigenes Wetter mit (Flutlichtorte bleiben Nacht).

## Für „Optionen“

In der Aufzählung nach „Grafik“: **Bildrate** (unbegrenzt, 60, 40 oder 30 Bilder pro Sekunde; auf dem Steam Deck bis
zur eigenen Wahl 60, sonst unbegrenzt). Gespeichert als `frame_rate` in der Einstellungsdatei.

## Für die Befehlszeile (`--weather N`)

| `--photo-at S`, `--weather N` | nach S Sekunden in den Fotomodus, die Kamera dreht sich selbst, ein Foto wird gespeichert; überall das Wetter N (0 Sonne, 1 Abendsonne, 2 Flutlicht, 3 Schneefall, 4 wechselhaft, 5 Nebel im Tal, 6 Schneesturm, 7 Sonnenaufgang) |

## Für „Grafik und Ton“ (Licht)

- Farbkorrektur wie beim Fernsehen, nach Tageszeit und Wetter: ein kühler blauer Morgen, ein neutraler Mittag, ein
  goldener Abend, eine tiefblaue Nacht, flaches Grau im Schneefall und im Sturm; der Dunst des Ortes färbt die Lichter
  leicht mit, so behält jeder Ort seinen Ton. Dazu eine leichte Vignette. Bei bedecktem Himmel (Schneefall, Sturm)
  werfen Bäume und Athleten nur noch schwache Schatten.

## Für „Leistung“

- Der Computer beim Eisstockschießen spielt seine Würfe jetzt auf einem eigenen Thread voraus (15–200 ms am
  Entwicklungsrechner, je mehr Stöcke liegen, desto länger); das Bild läuft dabei weiter, der Moar zeigt die Linie, sobald
  der Plan steht.
- Beim Laden einer Sportart (30–520 ms am Entwicklungsrechner) steht die Sendetafel statt eines eingefrorenen Menüs,
  und sie bleibt über den ersten Bildern stehen, in denen der Grafiktreiber noch einrichtet. Alle Shader werden beim
  Start einmal klein gezeichnet, damit der Treiber sie nicht erst mitten im Rennen fertigstellt (die Sonnenstrahlen,
  wenn die Sonne zum ersten Mal ins Bild kommt).
- Die Eisspiegelung im Bob zeigt nur noch den nahen Kanal (Wände, Schlitten, Mannschaft, Lampen bis 16 m um den
  Schlitten); Bäume, Publikum und freier Schnee bleiben draußen – sie könnten nur dort spiegeln, wo das Eis sich schon
  aus der Ebene wölbt.
