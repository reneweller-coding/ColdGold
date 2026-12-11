# Publikum und Teamanzüge (Zweig crowd-suits)

Für den Abschnitt **Grafik und Ton** (ersetzt dort den Satz „Die Fans vorne sind animierte Figuren, die jubeln, wenn es
weit geht.“):

- **Publikum:** Alle Zuschauer, die Fans an den Banden wie die vollen Tribünen, sind der Grundkörper der Athleten in
  Winterkleidung: gefütterte Jacke in sechs Schnitten (einfarbig, Brustband, zweifarbige Passe, Ärmelstreifen,
  Skianzug, Norwegermuster), Hose, Handschuhe und Stiefel, Bommel- oder Strickmütze mit Schal im selben Garn, manchmal
  die Landesfarben auf den Wangen; dazu Fahnen, Banner, hochgehaltene Schals in Landesfarben und Handys. Sie stehen
  herum, plaudern, telefonieren, verschränken die Arme gegen die Kälte, klatschen, jubeln mit den Armen oben, hüpfen,
  schwenken Fahnen, halten Banner und Schals hoch und filmen mit dem Handy. Ab und zu läuft eine La-Ola-Welle durch
  eine Tribüne; nach einem weiten Sprung oder einer Bestzeit hüpfen sie, und wo der Athlet vorbeifährt, jubeln sie
  lauter.
- Die Zuschauer kommen in drei Stufen, alle aus derselben, in eine Textur gebackenen Animation: nah der volle Körper,
  weiter weg ein auf ein Zehntel der Dreiecke vereinfachter, hunderte in einem Zeichenaufruf, in der Ferne Bilder aus
  acht Richtungen und zwei Blickhöhen, mit ein paar Bildern jeder Bewegung und von ihren Normalen beleuchtet wie die
  Körper (Sonne, Schatten, Flutlicht, Nebel). Die Stufe richtet sich nach der Größe am Bildschirm; ein Wechsel dauert
  eine Drittelsekunde, beide Stufen über ein Rastermuster überblendet.
- **Teamanzüge:** Jede Nation hat ihren Anzug: Deutschland schwarz mit Winkel in Gold und Rot, Österreich rot mit
  weißem Band, Slowenien blau mit Schärpe, Italien azurblau mit weißen Seitenteilen, Frankreich mit der Trikolore auf
  der Brust, Norwegen, Finnland und Schweden mit dem nordischen Kreuz, Japan mit der roten Scheibe, die Schweiz mit dem
  Kreuz, Polen weiß und rot, Tschechien mit dem blauen Keil, die USA mit Streifen, Kanada rot mit weißer Passe – mit
  Nähten an den Kanten und am Schnitt und leichtem Lycraglanz; die Helme mit Streifen und Seitenblitz. Die
  Computerathleten tragen sie in jeder Sportart (Siegerehrung, Parallelslalom, Skicross, Eislauf, Skibergsteigen, der
  Curling-Gegner), die Spieler ihr Design aus der **Ausrüstung**.

Für die Tabelle der Grafikstufen (Spalte „mittel“: statt „weniger animierte Zuschauer“):

| Stufe | Zuschauer |
|---|---|
| hoch | bis 80 volle und 900 vereinfachte Körper, der Rest als Bilder |
| mittel | bis 48 volle und 500 vereinfachte Körper |
| niedrig | bis 24 volle und 250 vereinfachte Körper |

Für die Entwicklerhinweise (bei `COLDGOLD_GPU_TIMES`):

| Umgebungsvariable | |
|---|---|
| `COLDGOLD_CROWD_LOD=0\|1\|2` | alle Zuschauer in einer Stufe (voll, vereinfacht, Bild), zum Vergleichen |
| `COLDGOLD_CROWD_WAVE=s` | die erste La-Ola-Welle nach so vielen Sekunden |
| `COLDGOLD_CROWD_ATLAS=pfad.png` | schreibt die drei Bildebenen der fernen Zuschauer (`pfad_1.png` …) |
