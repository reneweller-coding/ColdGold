# Cold Gold

Ein Wintersport-Spiel in C++20 auf raylib, für Windows, Linux und das Steam Deck, auf Deutsch und Englisch: Skispringen
und Skifliegen, Abfahrt, Riesenslalom, Biathlon, Bob, Skeleton und Curling – einzeln, als Tournee über vier Schanzen
oder als Winterspiele mit Medaillenspiegel, allein oder zu zweit abwechselnd an einem Gerät. Leicht zu spielen, schwer
zu meistern; Schanzen, Pisten, Bahnen, Athleten und Optik sind eigene Entwürfe. Statt Tastenhämmern gibt es Rhythmus:
Anschieben, Abstoßen und Skaten gelingen im Takt, nicht durch schnelles Drücken.

## Spielmodi

| Modus | |
|---|---|
| Training | Skispringen ohne Wertung gegen andere, alle Sprünge der Sitzung im Blick; dazu Trainingsschleifen für einzelne Fertigkeiten (siehe unten) |
| Wettkampf | zwei Durchgänge gegen ein Feld aus Computerspringern |
| Teamspringen | acht Nationen mit je vier Springern, zwei Durchgänge, die Punkte des Teams zählen; du springst für Deutschland einen (mit zwei Spielern zwei) oder alle vier (im Menü mit links/rechts umschalten) |
| Nordische Kombination | ein Wettkampfsprung, dann ein Verfolgungsrennen auf der Biathlon-Loipe ohne Schießstand (Gundersen: jeder Punkt Rückstand eine Sekunde später am Start, höchstens drei Minuten); wer zuerst im Ziel ist, gewinnt |
| Tournee | vier Schanzen hintereinander, die Punkte zählen zusammen |
| Tagesaufgabe | jeden Tag eine Schanze mit festem Wind und fester Unruhe (aus dem Datum, für alle gleich), Schwierigkeit Normal: drei Versuche zählen, der beste gegen 30 Computerspringer in denselben Bedingungen; die letzten Tage stehen am Start |
| Rennen | Abfahrt, Biathlon: ein Lauf; Riesenslalom, Bob, Skeleton: zwei Läufe – gegen ein Feld, dessen Stärke von der Schwierigkeit abhängt |
| Winterspiele | sieben Wettbewerbe nacheinander, Medaillen nach Nationen (etwa 40 Minuten) |
| Weltcup-Saison | zehn Rennen in allen Sportarten (zweimal Skispringen und Abfahrt, Riesenslalom, Biathlon, Rodeln, Bob, Skeleton, Curling), Weltcuppunkte nach Platz (100, 80, 60 …), eine Gesamtwertung gegen zehn Allrounder; die Punkte schalten Ausrüstungen frei |
| Zwei Spieler | in jedem Modus abwechselnd an einem Gerät; beim Curling gegeneinander |

Dazu läuft auf Wunsch die eigene Bestleistung als **Geist** mit (die Bestzeit in den Rennen, der Rekordsprung auf jeder
Schanze), und nach jedem Lauf gibt es eine **Zeitlupe** mit Fernsehkameras: beim Skispringen neben dem Schanzentisch,
an einem Seil über dem Aufsprunghang mitfahrend und mit langem Objektiv am K-Punkt, scharf auf den Springer und mit
unscharfem Hintergrund. Im Wettkampf blendet das Fernsehen am Start eine Bauchbinde ein (Startnummer, Name, Nation,
Durchgang, Platz, Rückstand in Punkten), nach dem Absprung das Anlauftempo und nach der Landung den Abstand zur grünen
Linie (Führung, Schanzenrekord oder K-Punkt).

**Fotomodus** (F9 oder die Ansicht-Taste, beim Skispringen auch im Pausenmenü): Alles steht still, die Kamera kreist
frei um den Athleten – Stick bzw. Pfeile drehen, rechter Stick, Bild ↑/↓ oder Mausrad ändern den Abstand, die Trigger
bzw. +/− zoomen, die Kamerataste schaltet die Tiefenunschärfe (aus, leicht, stark). Die Aktionstaste speichert das Bild
ohne Einblendungen als PNG im Spieleordner unter `photos/` (Windows `%APPDATA%\ColdGold\photos`).

**Wetter:** Jeder Ort hat sein Licht (Sonne, Abendsonne, Flutlicht, Schneefall); dazu kommen wechselhaftes Wetter, bei
dem Wolkenschatten über den Schnee ziehen, und Nebel, der im Tal um den Auslauf liegt. In Tournee, Weltcup-Saison,
Winterspielen und Tagesaufgabe bringt jeder Wettkampf sein eigenes Wetter mit (Flutlichtorte bleiben Nacht).

### Trainingsschleifen

Eine Fertigkeit zehnmal hintereinander, ohne Anlauf von oben, ohne Rennen drumherum: Nach jedem Versuch steht das
Urteil in der Liste links, der nächste Versuch beginnt nach einem kurzen Blick von selbst. Nach dem zehnten zeigt eine
Übersicht alle Versuche, den besten, den Schnitt und wie viele perfekt waren; **A** beginnt eine neue Serie, zurück
ins Menü geht es mit **B** (Tastatur: Esc, beim Skispringen über die Pause). Gewertet, gespeichert oder gezählt wird
dabei nichts; die Anleitung bleibt aus (die Schleifen sagen selbst, was zu tun ist), die Uhr läuft in Echtzeit.

| Schleife | Menü | Ablauf | perfekt |
|---|---|---|---|
| Absprung ×10 | Skispringen → **Training** mit links/rechts | der Springer startet drei Sekunden vor der Kante mit dem Tempo eines ganzen Anlaufs; nach dem Absprung ein kurzer Blick in den Flug | im perfekten Fenster (Abstand zum besten Moment in Sekunden) |
| Landung ×10 | Skispringen → **Training** mit links/rechts | du übernimmst im Flug, 2,5 s vor dem Schnee (V offen, Körper gerade); den Körper gerade halten und den Telemark setzen | sauberer Telemark (0,28–0,65 s vor dem Schnee) |
| Start ×10 | Bob → **Training** | nur das Anschieben bis zum Einsteigen, danach die Startzeit | jeder Schritt im grünen Fenster |
| Schießen ×10 | Biathlon → **Training** | gleich auf der Matte, mit dem Puls einer Ankunft; liegend und stehend im Wechsel, je fünf Schuss | fünf Treffer |

Der Absprung durch Loslassen (Option) gilt auch in der Absprungschleife.

## Skispringen

Vier Dinge machst du bei jedem Sprung:

1. **Anlauf:** Halte mit dem Stick (links/rechts) das Gleichgewicht in der Spur. Die Rillen ziehen die Ski von selbst
   zur Mitte zurück, das Rütteln der Spur schiebt sie hinaus. Neben der Mitte bremsen die Ski, und wer schief
   abspringt, fliegt schief los.
2. **Absprung:** Drücke **A** an der Kante. Ein Fenster von mehreren Bildern (Normal: 80 ms) zählt als perfekt, davor
   und danach wird der Absprung schwächer. Der Balken zeigt das Fenster grün, und auf dem Schanzentisch ist es
   aufgemalt: Gelb heißt noch gut, Grün perfekt, und das Grün leuchtet auf, solange deine Füße darauf stehen.
   Mit der Option **Absprung: Loslassen** hältst du **A** im Anlauf gedrückt (gleich vom Start an oder später), der
   Springer geht tiefer in die Hocke, und abgesprungen wird im Moment des Loslassens – mit demselben Fenster wie beim
   Drücken. Ein kurzes Antippen an der Kante zählt ebenfalls (sein Loslassen ist der Absprung); das Antippen, mit dem
   du losfährst, springt dagegen nicht ab, erst ein Halten von einem Moment macht das Loslassen scharf.
3. **Flug:** Zieh den Stick zurück, um die Ski zum **V** zu öffnen (etwa 0,3 s). Parallele Ski tragen weniger, ein spät
   geöffnetes V kostet Meter. Danach hältst du den Körper mit links/rechts gerade: Der Absprung dreht ihn etwas zur
   Seite, Böen und die Unruhe des Flugs kippen ihn weiter. Schräg verliert er Auftrieb und treibt seitlich ab. Die
   Kamera neigt sich mit, das Gamepad brummt, wenn er zu kippen droht. In der Luft läuft die Zeit sanft etwas
   langsamer (Option **Zeitlupe im Flug**: aus, leicht 0,8-fach, stark 0,65-fach): Der Flug dauert länger, an Physik
   und Weiten ändert das nichts.
4. **Landung:** Drücke **A** kurz vor dem Schnee für den Telemark. Zu spät heißt beidbeinig oder Sturz, zu früh
   kostet Auftrieb und damit Weite.

Gegenwind (grün) strömt den Hang hinauf und trägt dich weiter, Rückenwind (rot) drückt dich herunter. Am Start hast du
nach Grün zehn Sekunden. Wer auf eine gute Böe wartet, fliegt weiter. Gewertet wird wie im Wettkampf: Weitenpunkte,
fünf Haltungsrichter (der höchste und der niedrigste Wert fallen weg) und Windpunkte.

Zuschaltbar in den **Optionen**:

- **Anleitung** (anfangs an, jede Sportart beim ersten Mal): Beim Sprung steht oben, was gerade zu tun ist, und an
  den drei Schlüsselstellen (Kante, V öffnen, Landung) läuft das Spiel in Zeitlupe, bis du es getan hast. Nach dem
  ersten gestandenen Sprung mit Absprung und V ist sie fürs Skispringen erledigt. Genauso führt sie durch den Bobstart
  (im Takt statt hämmern) und die Fahrt (warnt, wenn der Bob an der Wand zu hoch steigt), durch Biathlon (Laufrhythmus,
  Puls, Zielen und Luftanhalten, am Schießstand etwas langsamer) und Curling (Besen, Gewicht mit langsamerer Nadel,
  Wischen) – bis du die Sportart einmal beendet hast. Wieder einschalten setzt alle zurück.
- **Absprung: Drücken / Loslassen** (anfangs Drücken): wie oben unter Absprung beschrieben. Die Physik bleibt
  dieselbe, die tiefere Hocke ist nur zu sehen; die Hilfetexte und der Absprung-Balken sagen dann „loslassen“.
- **Luke selbst wählen** (anfangs aus): Am Start wählst du mit vor/zurück eine tiefere Luke. Jede Luke ist 0,45 m
  tiefer und kostet den besten Springer 3–5 m. Dafür gibt es Ausgleichspunkte (etwas mehr, als die Meter wert sind),
  aber nur, wenn du trotzdem 95 % der Hill Size erreichst, wie bei der Lukenwahl der Trainer im Weltcup. Bei starkem
  Gegenwind schützt eine tiefere Luke außerdem vor zu weiten Sprüngen.
- **Geist der Bestleistung:** Der Rekordsprung auf der Schanze fliegt als gläserne Figur neben dir, gleichzeitig vom
  Abstoß an.
- **Ansicht im Flug** (im Hauptmenü oder während des Sprungs mit C/Y): hinter dem Springer, Fernsehkamera oder
  **Helmkamera** aus Sicht des Springers, mit dem Hang vor den Skispitzen. Sie neigt sich voll mit ihm.

### Gyro am Steam Deck

Das Gleichgewicht im Flug lässt sich auch durch Neigen des Decks halten: In Steam für Cold Gold die
Controller-Einstellungen öffnen und den Gyro als Joystick auf den **linken Stick** legen (Ausgabe nur links/rechts,
Aktivierung „immer an“ oder per Berührung des rechten Trackpads). Das Spiel selbst braucht dafür nichts, es sieht nur
den Stick. Am Deck ausprobiert ist diese Einstellung noch nicht; die genauen Bezeichnungen hängen von der
Steam-Version ab.

### Schanzen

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

Die Tournee führt über Lichterberg, Silberkamm, Talblick und Adlerwand.

## Abfahrt

Aus der Starthütte: **A** öffnet den Startstab, dann schiebst du im Takt an (die Leiste zeigt das grüne Fenster; zu
früh verpufft, zu spät schiebt schwächer). Danach lenkst du mit dem Stick durch die Tore, **A** gehalten bringt dich in
die Hocke, Stick zurück bremst. Ein verpasstes Tor kostet zwei Sekunden, zu hartes Aufkommen nach einem Sprung oder ein
Ausflug in die Netze beendet den Lauf. Drei Zwischenzeiten zeigen den Abstand zur Bestzeit.

Die Sprünge sind echte Kanten: Die Piste läuft in einen flachen Absprung, dahinter fällt der Hang steil ab und wird
unter dem Flug noch steiler. Je schneller du ankommst, desto weiter fliegst du (etwa 30–70 m); die Weite wird nach der
Landung eingeblendet. Je höher das Tempo, desto tiefer und näher folgt die Kamera, Schneestaub streift an der Linse
vorbei, und die Piste mit ihren Eisplatten und Fichtenzweigen am Rand rauscht unter dir durch.

| Piste | Länge | Computer | Charakter |
|---|---|---|---|
| Teufelsgrat | 3,6 km | 1:54 | drei Sprünge, der Klassiker |
| Lärchenhang | 3,4 km | 1:46 | breit und flüssig, zwei Sprünge, im Abendlicht, zum Einfahren |
| Eisnadel | 3,4 km | 1:55 | steil, schmal, vier Sprünge, im Schneetreiben |
| Mondscheinpiste | 3,4 km | 1:48 | Nachtrennen unter Flutlicht, zwei Sprünge |
| Gletscherpfeil | 4,4 km | 2:16 | die längste: Gleiten und Schuss, drei Sprünge |
| Steilwand | 3,4 km | 1:58 | sehr steil, enge Kurven, fünf Sprünge |

Die Pisten sind so lang und schnell wie echte Weltcup-Abfahrten, keine kürzer als 3,4 km (Spitzen um 150–160 km/h). „Computer“ ist der
saubere Lauf des Computerfahrers; das Feld liegt je nach Schwierigkeit darüber oder knapp darunter.

Auf **Einsteiger** liegt in Abfahrt und Riesenslalom die **Ideallinie** als blasses Band auf dem Schnee: die Spur des
Computerfahrers, durch alle Tore und unter den Sprüngen hindurch. Wer genau darauf fährt, verdeckt sie mit sich selbst.

## Riesenslalom

Auf denselben Hängen, aber 1,35 km kurz, mit 47 Toren abwechselnd links und rechts, ohne Sprünge und langsamer
(bis etwa 80 km/h). Zwei Läufe; ein verpasstes Tor kostet drei Sekunden. Der Computerfahrer braucht etwa 1:16–1:18.

| Bahn | Länge | Kurven | Computer | Charakter |
|---|---|---|---|---|
| Wolfsschlucht | 1,6 km | 16 | 0:59 | im Wald |
| Kristallbahn | 1,6 km | 15 | 0:59 | schnell, mit dem großen Kreisel, im Abendlicht |
| Nordkehre | 1,6 km | 18 | 1:02 | enge, technische Kurven unter Flutlicht |
| Teufelskehren | 1,7 km | 14 | 1:00 | sechs Haarnadelkurven, im Schneetreiben |
| Sonnenbahn | 1,6 km | 14 | 0:57 | weite schnelle Kurven, die schnellste (135 km/h) |
| Mitternachtsbahn | 1,6 km | 19 | 1:04 | ein Labyrinth aus Wechselkurven unter Flutlicht |

Wie echte Bahnen: die engen Kurven oben, wo der Bob noch langsam ist, weite Kurven und längere Geraden weiter unten,
höchstens etwa 4,5 g; keine Bahn ist kürzer als 1,6 km. Geänderte Bahnen und Pisten führen eigene Bestzeiten und
Geister, die der früheren Fassungen bleiben getrennt erhalten.

## Bob

Zwei Läufe im Zweierbob. Am Start schiebt die Mannschaft im Laufschritt-Takt an: **A** im grünen Fenster der Leiste,
nicht schneller – wer zu früh drückt, verschenkt den Schritt. Nach 50 m springen Pilot und Bremser hinein. Dann hältst
du mit dem Stick die Linie: Wer in den Kurven schaukelt, verliert Zeit, und wer zu hoch über die Kante fährt, kippt.

Wie echte Bahnen: die engen Kurven oben, wo der Bob noch langsam ist, weite Kurven und längere Geraden weiter unten,
höchstens etwa 4,5 g. Bestzeiten und Geister der kürzeren Bahnen und Pisten von Version 0.1 werden getrennt geführt.

## Skeleton

Dieselben Bahnen, bäuchlings und mit dem Kopf voran auf dem Schlitten: allein anlaufen (im Takt), aufspringen, dann
mit kleinen Gewichtsverlagerungen lenken. Etwas langsamer als der Bob (Computer etwa 1:00–1:04), die Kamera liegt
knapp über dem Eis.

## Rodeln

Auf denselben Bahnen wie Bob und Skeleton, mit den Füßen voran auf dem Rücken. Am Start sitzt du auf dem Schlitten
und paddelst mit den Händen auf dem Eis – im Takt (**A**, wenn der Strich im Grünen ist), nicht hämmern; nach etwa
16 m legst du dich zurück. Gelenkt wird wie beim Skeleton mit kleinen Bewegungen, Bandenkontakt kostet Zeit, kippen
kann der Schlitten nicht. Flach und mit den Füßen voran ist der Rodler der schnellste der drei (Computer etwa 58–65 s,
Spitze 125–135 km/h). Zwei Läufe, eigene Bestzeiten und Geister.

## Biathlon

Ein Super-Sprint: drei Runden zu 750 m, dazwischen liegend und stehend je fünf Schuss. Gelaufen wird im
Skating-Rhythmus: **links und rechts abwechselnd im Takt** (die Leiste zeigt das Fenster; dieselbe Seite zweimal heißt
Stolpern, zu früh verpufft die Kraft). Bergauf wird der Takt kürzer, und der Puls steigt – über 188 wird es sauer, bis
er wieder unter 170 ist. Am Schießstand zielt der Stick durch das Zielfernrohr, das mit dem Puls schwankt; die zweite
Taste (**X**, Shift) hält kurz die Luft an und beruhigt das Bild, danach zittert es stärker. Jeder Fehlschuss
bedeutet eine Strafrunde von 75 m.

| Ort | Charakter |
|---|---|
| Hochmoor | sanfte Wellen, Wintersonne |
| Fichtental | lange Anstiege, unter Flutlicht |
| Gamsalm | steil und kurvig, im Schneetreiben |

Ein sauberes Rennen des Computerläufers dauert knapp sechs Minuten.

## Curling

Gegen den Computer oder zu zweit; die Zahl der Ends (2, 4, 6 oder 8) wählst du im Menü, bei Gleichstand gibt es ein
Zusatzend. Vier Steine pro Team und End. Der Skip am anderen Ende hält seinen Besen dorthin, wohin du zielst:
**Stick links/rechts** verschiebt ihn, **hoch/runter** wechselt den Drall (im Uhrzeigersinn curlt der Stein nach rechts,
sonst nach links, und zwar umso stärker, je langsamer er wird). **A** startet die Nadel auf der Gewichtsskala (zu kurz,
Guard, Haus, zu weit, Takeout), ein zweites **A** legt das Gewicht fest, und der Werfer gleitet mit dem Stein aus dem
Hack. Solange der Stein läuft, wischst du mit **A gehalten**: Er läuft weiter und curlt weniger. Punkte gibt es für die
Steine, die näher am Button liegen als der beste des Gegners. Steine, die die Hog Line nicht überqueren, die
Seitenbande berühren oder hinter der Back Line landen, sind raus.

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
| Absprung perfekt (bei 60 Bildern/s) | ±110 ms (13 Bilder) | ±65 ms (8 Bilder) | ±32 ms (4 Bilder) |
| Absprung noch gut | ±310 ms | ±175 ms | ±95 ms |
| Zeitlupe kurz vor der Kante | ja (etwa halbe Geschwindigkeit) | nein | nein |
| Spur hält zur Mitte | stark | mittel | schwach |
| Unruhe im Flug | gering | mittel | hoch |
| Wind | ruhig | wechselnd | böig |
| Absprung-Balken und Zone auf dem Tisch | ja | ja | nein |
| Telemark-Hinweis | ja | nein | nein |

## Steuerung

| | Tastatur (Standard) | Gamepad / Steam Deck (Standard) |
|---|---|---|
| Lenken, Spur, Gleichgewicht im Flug, Zielen | ←/→ oder A/D | linker Stick links/rechts |
| V-Stil (zurück), Bremsen, Drall | ↑/↓ oder W/S | linker Stick vor/zurück |
| Aktion: Start, Absprung, Telemark, Hocke, Anschieben, Schuss, Wischen | Leertaste / Enter | A (oder rechter Trigger) |
| Zweite Taste: Luft anhalten | Shift | X (oder linker Trigger) |
| Hocke stufenlos (Abfahrt, Riesenslalom) | Aktion gehalten: volle Hocke | rechter Trigger: halb gedrückt halbe Hocke |
| Bremsen stufenlos (Abfahrt, Riesenslalom) | ↓ / S | linker Trigger, je weiter, desto stärker |
| Lenkseile (Bob, Skeleton, Rodeln, in der Fahrt) | ←/→ oder A/D | rechter Trigger zieht nach rechts, linker nach links (mit dem Stick zusammen) |
| Biathlon am Schießstand | Shift halten, Leertaste: Schuss | rechter Trigger halb (etwa 30–85 %): Luft anhalten, ganz durchgedrückt: ein Schuss; vor dem nächsten wieder unter die Hälfte lassen |
| Kamera, Zeitlupe | C | Y |
| Pause | Esc / P | Start |
| Zurück, Menü | Esc / Rücktaste | B |
| Vollbild | F11 / Alt+Enter | |
| Fotomodus | F9 (auch im Pausenmenü des Skispringens) | Ansicht-Taste (Select/Share/Minus), solange keine Aktion auf ihr liegt |

Die Tastatur lässt sich unter **Optionen → Tastenbelegung** umbelegen (eine schon vergebene Taste wird getauscht);
Pfeiltasten und Enter gehen immer. Die Hilfetexte nennen die gewählten Tasten.

Das Gamepad hat seine eigene Seite, **Optionen → Gamepad-Belegung**: Aktion, zweite Taste, Kamera, Pause und Zurück
lassen sich auf A, B, X, Y, LB, RB, Start oder Select legen (Auswählen, dann den neuen Knopf drücken; Esc oder das
Steuerkreuz bricht ab). Ein Knopf, den schon eine andere Aktion hat, wird getauscht, so behält jede Aktion einen.
Stick, Steuerkreuz und Trigger bleiben fest; der rechte Trigger ist zusätzlich immer die Aktion, der linke die zweite
Taste. „Standardbelegung“ stellt A, X, Y, Start und B wieder her.

Die Hilfetexte nennen die Knöpfe so, wie sie auf dem angeschlossenen Controller heißen (erkannt am Namen, den das
System meldet):

| Controller | unten | rechts | links | oben | Schultertasten | Trigger | Start / Select |
|---|---|---|---|---|---|---|---|
| Xbox und andere | A | B | X | Y | LB / RB | LT / RT | Start / Select |
| Steam Deck | A | B | X | Y | L1 / R1 | L2 / R2 | Start / Select |
| PlayStation (DualShock, DualSense, „Wireless Controller“) | Kreuz | Kreis | Quadrat | Dreieck | L1 / R1 | L2 / R2 | Options / Share |
| Nintendo (Pro Controller) | B | A | Y | X | L / R | ZL / ZR | Plus / Minus |

Belegt wird nach der Lage: „A“ in der Standardbelegung ist immer der untere Knopf, beim Nintendo-Controller heißt er
also B. Wer dort lieber mit A (rechts) bestätigt, legt die Aktion auf A; Zurück wandert dabei von selbst auf B.

Die Trigger sind analog: In Abfahrt und Riesenslalom ist der rechte die Hocke und der linke die Bremse, jeweils so weit,
wie sie gedrückt sind (Luftwiderstand und Haltung liegen dazwischen); im Eiskanal lenken sie wie die zwei Lenkseile
eines Schlittens; am Schießstand hält der rechte halb gedrückt die Luft an und schießt ganz durchgezogen. Beim
Skispringen und in den Menüs bleibt der rechte Trigger ein Druck auf die Aktion. Tasten und Knöpfe gehen überall weiter.

Den Takt kannst du fühlen, ohne auf die Leiste zu schauen: Beim Anschieben, Anlaufen und Paddeln im Eiskanal und im
Skating-Schritt des Biathlons tickt das Gamepad leicht, sobald das grüne Fenster aufgeht, und gibt einen etwas
kräftigeren Stoß, wenn du genau im Takt drückst. Das gilt nur für Spieler (nicht im Demo-Modus) und schweigt, wenn die
Vibration in den Optionen aus ist.

## Optionen

Lautstärke, Sprache (Deutsch/English), Grafik, Fenster oder Vollbild, Vibration, Gamepad-Totzone,
Gamepad-Empfindlichkeit, Geist der Bestleistung, Zeitlupe im Flug, Absprung durch Drücken oder Loslassen, Luke selbst
wählen, Anleitung beim Springen, Farben, Musik und Fanfaren, Bilder pro Sekunde, Tastenbelegung, Gamepad-Belegung und
die Erfolge.


**Gamepad-Totzone** (0–30 % in Schritten von 5, Standard 12 % wie bisher): So weit bleibt der linke Stick um die Mitte
ohne Wirkung; der Rest wird auf den vollen Weg gestreckt. Mehr hilft, wenn ein älterer Stick von selbst lenkt, weniger
macht ihn direkter. **Gamepad-Empfindlichkeit** (50–150 % in Schritten von 10, Standard 100 %): Über 100 % wirken schon
kleine Ausschläge stärker (bei 150 % gibt ein Viertel Ausschlag die Hälfte), unter 100 % wird der Stick um die Mitte
feiner (bei 50 % gibt die Hälfte ein Viertel); voller Ausschlag bleibt immer voll. Die Menüs folgen dem Stick
unabhängig von der Empfindlichkeit.

**Farben rot-grün-freundlich:** Statt Grün/Gelb/Rot für gut/mittel/schlecht nehmen alle Anzeigen Himmelblau, Gelb
und Zinnoberorange (die Palette von Okabe und Ito), auch die Absprungzone auf dem Tisch und die Linie zum Schlagen am
Hang. Gegen- und Rückenwind bleiben zusätzlich an der Pfeilrichtung und am Vorzeichen erkennbar. Die Grafik hat drei Stufen:

| Stufe | |
|---|---|
| hoch | echte Schatten aus einer Schattenkarte (2048²), nachts Leuchthöfe um Lampen, Bewegungsunschärfe bei Tempo, geglättete Kanten |
| mittel | dasselbe mit kleinerer Schattenkarte (1024²) und weniger animierten Zuschauern |
| niedrig | ohne Schattenkarte und Nachbearbeitung, nur der weiche Schatten des Athleten |

## Ausrüstung

Unter **Ausrüstung** (Hauptmenü, links/rechts) wählst du dein Design: Anzug, Helm und Ski. Zwei gibt es von Anfang an
(Klassik, Signal), die weiteren schalten Weltcuppunkte über alle Saisons frei: Nachtflug (150), Gletscher (300), Tanne
(500), Polarlicht (800), Lava (1200); das Weltcup-Gold nur ein Gesamtsieg. Das Design trägt Spieler 1 beim
Skispringen, in Abfahrt und Riesenslalom, im Biathlon und auf der Bahn (Curling spielt in Teamfarben).

## Statistik

Unter **Optionen → Statistik** steht, was du wie oft gemacht hast: Sprünge, gestandene Sprünge und Telemarks in
Prozent, perfekte Absprünge, die mittlere Weite, Wettkämpfe, Siege und Podestplätze, Tourneen; je Rennsport Rennen,
Siege und Podeste; Winterspiele und Medaillen; die Spielzeit. Dazu jeder Schanzenrekord und jede Bestzeit mit ihrem
Verlauf als kleine Linie (die letzten zehn Verbesserungen). Alles steht in der Einstellungsdatei (`stat:…`,
`recordlog:…`); der Demo-Modus zählt nicht mit.

## Erfolge

16 Erfolge, vom ersten gestandenen Sprung über „Null Fehler“ im Biathlon bis zum Medaillenspiegel der Winterspiele
(Übersicht unter **Optionen → Erfolge**). Sie stehen in der Einstellungsdatei und gehen, wenn das Spiel mit Steamworks
gebaut ist, auch an Steam. Was dafür noch fehlt, steht in [docs/STEAM.md](docs/STEAM.md).

## Bauen

Windows (Visual Studio 2026):

```powershell
.\build.ps1 -Test -Run
```

Linux (WSL, Steam Deck): `bash Deploy/build_linux.sh` baut, prüft und packt nach `dist/ColdGold-<Version>-linux-x86_64.tar.gz`.

raylib 5.5 liegt unter `third_party/raylib`, ein Build braucht also kein Netz. Das Spiel liegt danach in `bin/msvc`
bzw. `bin/linux`. Die Figur und ihre Bewegungen liest es aus `assets/` neben dem Programm, sonst aus dem Quellbaum.

Die Kommandozeile hat ein paar Helfer (Läufe mit Bild oder festem Ende öffnen ihr Fenster unsichtbar im Hintergrund):

| | |
|---|---|
| `--sim --check` | alle Prüfungen ohne Fenster (siehe unten); `--suite NAME` nur ein Teil |
| `--demo` | der Computer spielt (keine Erfolge, nichts wird gespeichert) |
| `--play`, `--hill N` | gleich an den Start, auf Schanze N |
| `--sport N` | gleich in die Abfahrt (1), den Bob (2), zum Curling (3), in den Riesenslalom (4), das Skeleton (5) oder den Biathlon (6); `--hill N` wählt dort Piste, Bahn oder Ort |
| `--compete`, `--team`, `--nordic`, `--tour`, `--games`, `--season`, `--daily` | gleich in einen Wettkampf, das Teamspringen, die Nordische Kombination, die Tournee, die Winterspiele, die Weltcup-Saison oder die Tagesaufgabe |
| `--drill N` | gleich in eine Trainingsschleife: Absprung (1) oder Landung (2); mit `--sport 2` bzw. `--sport 6` der Bobstart oder das Schießen |
| `--difficulty N` | Schwierigkeit 0 (Einsteiger) bis 2 (Profi) |
| `--tv`, `--helmet`, `--gate N` | Fernseh- bzw. Helmkamera im Flug; Lukenwahl an, N Luken tiefer |
| `--lang de\|en`, `--graphics N` | Sprache bzw. Grafikstufe (0–2) nur für diesen Lauf |
| `--screenshot datei.png --shot-at S` | ein Bild nach S Sekunden; mit `--shot-every T` eine Bildserie |
| `--quit-after S` | nach S Sekunden beenden |
| `--bench` | Bildzeiten messen und am Ende ausgeben (siehe Leistung) |
| `--replay`, `--closeup` | die Zeitlupe des Demo-Laufs; eine Kamera, die nah um den Athleten kreist |
| `--photo-at S`, `--weather N` | nach S Sekunden in den Fotomodus, die Kamera dreht sich selbst, ein Foto wird gespeichert; überall das Wetter N (0 Sonne, 1 Abendsonne, 2 Flutlicht, 3 Schneefall, 4 wechselhaft, 5 Nebel im Tal) |
| `--page N`, `--achievement ID` | eine Menüseite (1 Optionen, 2 Tasten, 3 Erfolge, 4 Statistik, 5 Gamepad); einen Erfolg zum Ansehen auslösen |
| `--pad xbox\|deck\|ps\|nintendo` | als wäre ein solches Gamepad angeschlossen: die Hilfetexte mit seinen Knopfnamen (zum Ansehen) |
| `--skeleton` | das Skelett der Figur und die Clips der Bewegungsbibliotheken |

Das Icon (eine Goldmedaille am Band, davor ein Springer im V) zeichnet `python tools/make_icon.py`. Die Steam-Bilder
entstehen mit `_SteamArt/make_steam_art.py compose ColdGold` wie bei den anderen Spielen.

## Prüfungen

`ctest --preset msvc` (oder `.\build.ps1 -Test`) führt sieben Prüfungen ohne Fenster aus; das Linux-Skript führt
sie vor dem Packen ebenfalls aus:

| Test | prüft |
|---|---|
| `jumping` | jede Schanze mit Computerspringern aller Stärken auf allen Schwierigkeiten: Weiten, Stürze, Punkte; das Absprungfenster mindestens drei Bilder, ohne V deutlich kürzer, die Spur ohne Eingriff ruhig, die Kosten einer Luke; der Absprung durch Loslassen (zur rechten Zeit losgelassen perfekt, tiefere Hocke beim Halten, das Antippen am Start springt nicht, ein kurzes Antippen an der Kante schon); die Trainingsschleifen (die Absprungschleife beginnt drei Sekunden vor der Kante und erreicht die Kante so schnell wie ein ganzer Anlauf, die Landungsschleife 2,5 s vor dem Schnee, ein Druck zur rechten Zeit ist perfekt bzw. ein sauberer Telemark; Bestwert, Schnitt und perfekte einer Serie); das Teamspringen (acht Teams, Summen, Namen), zwei Spieler im Wettkampf, die Kombination mit einem Durchgang |
| `downhill` | jede Piste und jeder Riesenslalom mit dem Computerfahrer: alle Tore, Zeit, Spitze, Zwischenzeiten |
| `bob` | jede Bahn: der Eiskanal kommt sich nirgends näher als 14 m, Bob, Skeleton und Rodeln kommen ohne Sturz ins Ziel, das Rodeln schneller als das Skeleton |
| `curling` | Draws treffen ihr Ziel, beide Drallrichtungen curlen gleich weit, Wischen trägt, ein Takeout räumt, Stöße erhalten den Impuls, Hog-Line und Zählung; dazu zwei ganze Computerspiele |
| `race` | das Rennfeld nach Schwierigkeit, zwei Spieler abwechselnd, Sturz, Wertung, Podest; der Wettkampf mit zwei Springern |
| `biathlon` | jede Runde: Länge, Steigung, Anstiege, Kurvenradien, der Schnee liegt nirgends über der Loipe, kein Weg durch die Banden; das Rennen des Computerläufers mit Puls und Zeit; das Kombinationsrennen und die Startabstände der Verfolgung |
| `settings` | Rekorde, Erfolge, Optionen (auch der Absprung durch Loslassen), Statistik, Rekordverläufe und die Ausrüstung überstehen Schreiben und Lesen; alte, nummerierte Rekorde finden ihre Schanze, Piste oder Bahn; die Gamepad-Belegung, Totzone und Empfindlichkeit kommen zurück, der Stick ab Werk wie bisher, die Controller-Arten und Knopfnamen |

Rekorde stehen in der Einstellungsdatei unter dem Namen der Schanze, Piste oder Bahn (`record:hill:Silberkamm:distance`).
Neue Strecken können also an jeder Stelle der Listen dazukommen.

Bis Version 0.1.0 hieß das Spiel **Weitflug**. Einstellungen, Rekorde, Erfolge und Geisterfahrten liegen jetzt unter
`%APPDATA%\ColdGold` (Linux: `~/.config/coldgold`). Gibt es dort noch keine, liest das Spiel einmal die alte Datei aus
`Weitflug` bzw. `weitflug` und speichert danach unter dem neuen Namen.

## Leistung

`powershell -File tools\bench.ps1` (Windows) bzw. `bash tools/bench.sh ./ColdGold` (Linux, Steam Deck) lässt jede
Disziplin mit dem Computer auf allen drei Grafikstufen laufen und gibt mittlere und langsame (95 %, 99 %) Bildzeiten
aus. Auf dem Entwicklungsrechner (1280 × 800) liegen alle Disziplinen auf „hoch“ zwischen 0,8 und 2,5 ms pro Bild.

Steam Deck (1280 × 800, gemessen am 9. 12. 2026, Grafikchip dabei voll ausgelastet), mittlere Bildzeit in ms:

| Disziplin | hoch | mittel | niedrig |
|---|---|---|---|
| Skispringen | 3,1 | 3,1 | 2,5 |
| Abfahrt | 3,2 | 3,6 | 2,8 |
| Bob | 3,8 | 3,7 | 2,4 |
| Curling | 3,0 | 2,9 | 1,6 |
| Biathlon | 2,6 | 2,5 | 2,0 |

Der Bildschirm des Decks zeigt 60 Bilder pro Sekunde (16,7 ms pro Bild); auch „hoch“ lässt also viel Luft und ist
dort voreingestellt.

## Grafik und Ton

- Die Athleten sind der Grundkörper von Quaternius (CC0) im Rennanzug, mit Helm, Brille und Ski. Die Bewegungen der
  Sportart (Hocke, Absprung, V-Stil, Telemark, Skating, Anlauf am Bob) werden aus der Physik heraus am Skelett
  gesetzt: Hüfte platzieren, Wirbelsäule drehen, Arme und Beine per Zwei-Knochen-IK. Darunter läuft ein
  Motion-Capture-Clip für die Lebendigkeit.
- Gelände, Schanze, Wald, Dorf und Publikum werden aus dem Schanzenprofil erzeugt, Pisten, Loipen und Eiskanäle aus
  ihrem Verlauf. Die Fans vorne sind animierte Figuren, die jubeln, wenn es weit geht.
- Licht: Das Bild entsteht in Halbfließkomma (HDR) und wird mit einer weichen Tonkurve auf den Bildschirm gebracht;
  was heller als Weiß ist (Sonne, Glanz auf Schnee und Eis, Lampen), blüht auf. Schattenkarte aus Sonnenrichtung um
  den Athleten, nachts Flutlichtzonen mit Leuchthöfen, Nebel nach Wetter, Nebelbänke im Tal, Wolkenschatten,
  Bewegungsunschärfe bei hohem Tempo, Tiefenunschärfe in Zeitlupe und Fotomodus, FXAA.
- Schnee: weiß in der Sonne, bläulich im Schatten, einzelne Kristalle funkeln je nach Blickwinkel, Raupenrillen am
  Aufsprunghang; Ski- und Sturzspuren bleiben für die Sitzung auf der Schanze. Aufgewirbelter Pulverschnee sind weiche
  Wolken, die im Gegenlicht aufleuchten, die Kufen im Eiskanal werfen Eissplitter. Eis spiegelt Himmel und Flutlicht.
  Bäume wiegen sich im Wind (Böen ziehen durch den Wald), Wolken ziehen mit ihm; nachts glitzern die Flocken im
  Flutlicht, und im Publikum blitzen Kameras, solange ein Springer in der Luft ist. Tempo zeigen außerdem die Kamera (tiefer, näher, sie vibriert mit der
  Fahrt), Schneestaub, der als Schlieren vorbeizieht, die Struktur von Schnee und Eis und die Banden der Bobbahn. Die Steuerung rumpelt am Gamepad (XInput unter Windows, evdev unter Linux).
- Der Ton ist vollständig synthetisiert: Fahrtwind, Ski in der Eisspur, das Publikum mit Jubel und Kuhglocken, das
  Startsignal, die Landung, die Schüsse. Dazu eine eigene ruhige Melodie im Menü (e-Moll, Glocken über Flächen und
  einem gezupften Bass, 16 Takte) und Blechbläser-Fanfaren für Rekorde, Bestzeiten und Siege; die Melodie tritt unter
  einer Fanfare zurück. Abschaltbar unter **Optionen → Musik und Fanfaren**; `--music-test datei.wav` rendert beides
  zum Anhören und gibt die Pegel aus.

## Code-Stil

Wie Sunstreak nach den CGVR-Richtlinien (`.clang-format`, 120 Spalten, Doxygen-Kommentare).

## Lizenzen

- raylib: zlib-Lizenz
- Barlow: SIL Open Font License (`assets/fonts/Barlow-OFL.txt`)
- Figuren und Animationen: Quaternius, CC0 (`assets/models/quaternius/LICENSE.txt`)
