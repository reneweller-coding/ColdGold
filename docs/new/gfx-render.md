# gfx-render: Text für das README

## Abschnitt „Optionen“, Tabelle der Grafikstufen (ersetzt die drei Zeilen)

| Stufe | |
|---|---|
| hoch | echte Schatten aus zwei Schattenkarten (scharf um den Athleten 2048², weit über 600 m 1024²), 4-fache Kantenglättung (Multisampling), Umgebungsverdeckung, Sonnenstrahlen, Spiegelungen auf dem Eis in halber Auflösung, nachts Leuchthöfe um Lampen, Bewegungsunschärfe bei Tempo |
| mittel | dasselbe gröber: Schattenkarten 1024² und 512², 2-fache Kantenglättung, Umgebungsverdeckung mit weniger Proben, Eisspiegelung in Viertelauflösung, weniger animierte Zuschauer |
| niedrig | ohne Schattenkarte und Nachbearbeitung, nur der weiche Schatten des Athleten |

## Abschnitt „Grafik und Ton“, Punkt „Licht“ (ersetzt ihn)

- Licht: Das Bild entsteht in Halbfließkomma (HDR) und wird mit einer weichen Tonkurve auf den Bildschirm gebracht;
  was heller als Weiß ist (Sonne, Glanz auf Schnee und Eis, Lampen), blüht auf. Zwei Schattenkarten aus
  Sonnenrichtung: eine scharfe um den Athleten und eine weite über einige hundert Meter, damit auch ferne Bäume und
  Tribünen Schatten werfen. Umgebungsverdeckung dunkelt Ecken und den Schnee unter Bäumen, Tribünen, Athleten und
  Schlitten ab. Steht die Sonne im Bild, fallen Strahlen durch die Bäume, und die Linse zeigt einen leichten Reflex.
  Curling-Rink und Bobbahn spiegeln Athleten, Steine und Lampen. Kanten werden echt geglättet (Multisampling, auf
  „hoch“ vierfach) und zusätzlich mit FXAA. Nachts Flutlichtzonen mit Leuchthöfen, in klaren Nächten der Mond in
  seiner Phase mit blassem Licht auf dem Schnee, manchmal Nordlichter; bei Abendsonne glühen die fernen verschneiten
  Hänge rosarot. Nebel nach Wetter, Nebelbänke im Tal, Wolkenschatten, Bewegungsunschärfe bei hohem Tempo,
  Tiefenunschärfe in Zeitlupe und Fotomodus.

## Abschnitt „Leistung“ (ein Satz dazu)

Mit der Umgebungsvariable `COLDGOLD_GPU_TIMES=1` gibt das Spiel beim Beenden zusätzlich die Zeit des Grafikchips je
Arbeitsschritt aus (Schatten, weite Schatten, Spiegelung, Szene, Kantenglättung, Umgebungsverdeckung, Strahlen,
Leuchthöfe, Bild), gemittelt über alle Bilder.
