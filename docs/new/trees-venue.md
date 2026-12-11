# Bäume, Videowand und Fernsehen (Zweig trees-venue)

Für den Abschnitt **Grafik und Ton** (statt des Satzes über den Wald in „Gelände, Schanze, Wald …“):

- Wald: Fichten, Tannen, junge Fichten und hier und da eine abgestorbene Fichte, jede mit Stamm und Rinde, Lagen von
  Zweigen mit Nadeln und Schnee darauf (gemalt mit FLUX.2, `tools/make_trees.py`), oben eine Spitze mit dem
  Leittrieb. Von unten sieht man die dunkle Unterseite der Zweige ohne Schnee. In der Nähe stehen die Bäume als
  echte Formen da, weiter weg als Bild derselben Form, das beim Start aus ihr gerendert wird und sich zum Betrachter
  dreht; dazwischen gehen beide Punkt für Punkt ineinander über (auf „hoch“ bis 42 m, „mittel“ 32 m, „niedrig“
  21 m). Die Bäume wiegen sich weiter im Wind, und ihr Schatten ist ihr Umriss zur Sonne hin (um den Athleten mit
  den Lücken zwischen den Zweigen); die Zweige vor diesem Umriss liegen in der Sonne, die dahinter im Schatten.
- Fernsehen: Im Zielraum der großen Stätten steht eine Videowand mit dem Namen der Stätte darüber und zeigt das
  Live-Bild einer zweiten Kamera (320 × 180, auf „hoch“ jedes zweite, auf „mittel“ jedes vierte Bild, und nur solange
  eine Wand im Blick ist; auf „niedrig“ zeigt sie nur den Namen): am Auslauf der Schanze, am Ende des Auslaufs bei
  Abfahrt, Riesenslalom und Skicross, hoch über der Tribüne im Slalom-Zielraum, gegenüber der Tribüne im
  Biathlonstadion, hinter dem Ziel der Bob- und Rodelbahn und im Innenraum des Eisschnelllaufovals (dort statt der
  leeren Anzeigetafel). Das Bild kommt von der Kamera, die gerade am nächsten am Geschehen ist: Kamerakräne, deren
  Ausleger dem Athleten langsam folgen, und Kameraleute auf Stativen, an Piste und Bahn auf kleinen Gerüsten; die
  Regie schneidet um, wenn der Athlet an der nächsten vorbeikommt (nie zu einer, vor der Bäume stehen), und zoomt ihn
  auf etwa ein Drittel der Bildhöhe. Fotografen in orangen Westen knien mit langen weißen Objektiven am Ziel; nachts
  blitzt es dort, wenn der Athlet kommt.

Für den Abschnitt **Leistung**, nach der Tabelle der zweiten Grafikrunde:

Mit `COLDGOLD_GPU_TIMES=1` stehen die Bäume in der Ausgabe für sich (`trees`, `treesShadow`, `treesFar`), das
Fernsehbild als `tv` und `treesTv`.
