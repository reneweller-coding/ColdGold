# Texturen der Welt (Zweig tex-world)

Für den Abschnitt **Grafik und Ton** des README, als weitere Punkte:

- Bergpanoramen: Hinter dem fernen Gelände jedes Austragungsorts steht ringsum ein Alpenpanorama – Hochalpen
  mit Gletschern und Felswänden, sanfte Voralpen mit Wäldern, Dolomitentürme, ein breites Tal und ein nordisches
  Fjell. Jeder Ort hat seines (Schanzen, Pisten, Bobbahnen, Loipe, Eisflächen, Siegerehrung), sein
  Fuß steht genau am Rand der fernen Berge, so dass nichts schwebt. Das Panorama wird wie die Szene beleuchtet: rosa
  Alpenglühen am Abend, nachts nur der Mond auf dem Schnee, bei Schneefall und grauem Himmel bleiben nur blasse
  Umrisse im Dunst, bei Nebel im Tal ragen die Gipfel aus einem weißen Nebelmeer; Wolkenschatten ziehen auch über die
  fernen Hänge, und das Eis spiegelt die Berge.
- Oberflächen: Feine Struktur ohne eigene Texturkoordinaten, aus drei Richtungen aufgelegt (triplanar) und mit
  Reliefkarte: Schneekörnung, Raupenrillen auf Pisten und Aufsprunghang, Kratzer von Kufen und Schlittschuhen im Eis, Holz an
  Hütten und Starthäusern, Fels, wo der Schnee aufhört, Beton und lackiertes Metall an Türmen, Tribünen und Masten. Sie
  verblasst mit der Entfernung (dort würde sie nur flimmern).
- Banden, Transparente und Flaggen: Werbebanden erfundener Sponsoren (Firnwerk Ski, Gletscherquell, Bergfunk,
  Kristallzeit-Zeitmessung, Steinbock Limo, Hüttenzauber Tee …) entlang der Schanze, der Pisten, der Bobbahn, der Loipe
  und um die Eisflächen, jeder Ort mit seinen eigenen wenigen Sponsoren; START und ZIEL an den Bögen,
  Zeitmessungs-Banner an Kampfrichterturm und Anzeigetafel, Fan-Transparente an den Tribünen („Hopp Hopp!“, „Heia
  Norge!“, „Allez!“ …) und die Flaggen der Nationen auf ihren Masten. Alle Banden lesen sich von beiden Seiten richtig.

Für die Tabelle der Grafikstufen (Abschnitt **Optionen**):

| Stufe | zusätzlich |
|---|---|
| hoch | Oberflächenstruktur aus drei Richtungen, Panorama in voller Auflösung |
| mittel | Oberflächenstruktur aus der Hauptrichtung (ein Blick statt drei) |
| niedrig | ohne Oberflächenstruktur, Panorama in halber Auflösung |

Für den Abschnitt **Bauen**:

- `tools/paint_world.py` malt die Panoramen und die Strukturkacheln mit FLUX.2 (lokal in WSL, wartet auf eine freie
  GPU), `tools/make_world_textures.py` macht daraus `assets/textures/world/pano_*.png` und `detail.png` (Himmel
  ausgestanzt, ringsum nahtlos, Kacheln nahtlos mit Reliefkarte). Fehlt ein Bild, rendert es die Berge aus einem
  fraktalen Höhenfeld bzw. erzeugt die Kachel prozedural. `tools/make_boards.py` setzt Banden, Transparente und
  Flaggen in `assets/textures/world/boards.png` (Schrift Barlow, nichts gemalt).

Die Panoramen (je drei Bilder) und Strukturkacheln sind mit FLUX.2 gemalt; die Rohbilder liegen unter `tools/raw/world/`,
damit `tools/make_world_textures.py` ohne GPU neu laufen kann.
