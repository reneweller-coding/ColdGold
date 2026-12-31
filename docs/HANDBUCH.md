# Cold Gold – Handbuch

Wie das Spiel gemacht ist: Sportarten, Steuerung, Orte, Bauen, Prüfen, Messwerte. Die kurze Vorstellung auf Englisch steht
in der [README](../README.md), die Anleitung für Spieler in [README-player.txt](README-player.txt).

Ein Wintersport-Spiel in C++20 auf raylib, für Windows, Linux und das Steam Deck, auf Deutsch, Englisch, Französisch, Italienisch und Norwegisch,
mit **23 Sportarten**: Skispringen und Skifliegen (16 Schanzen, dazu die Nordische Kombination), Abfahrt, Riesenslalom, Slalom und
Parallelslalom (je 12 Pisten), Skicross (12), Aerials (14) und Buckelpiste (15), Biathlon (15 Stadien) und Langlauf-Sprint
(14), Snowboard Big Air und Halfpipe (je 14), Snowboardcross (12), Slopestyle (14), Skibergsteigen (12), Bob, Skeleton und Rodeln (14 Bahnen), Eisschnelllauf und
Shorttrack (je 13 Orte), Eiskunstlauf (15), Curling (16) und Eisstockschießen (15) – dazu Formate (Teamspringen,
Skicross-Team, Teamverfolgung, Mixed-Staffel, Teamsprint, Monobob, Doppelsitzer). Gespielt wird einzeln, als Tournee über vier Schanzen, als Winterspiele mit
Medaillenspiegel, als Weltcup-Saison, als Karriere über zehn Saisons oder im **Winterabend** (Partymodus für bis zu vier
Spieler an einem Gerät); allein oder zu zweit abwechselnd. Leicht zu spielen, schwer zu meistern; Schanzen, Pisten,
Bahnen, Athleten und Optik sind eigene Entwürfe. Statt Tastenhämmern gibt es Rhythmus und Timing: ein Ring schließt sich
um die Taste, und im richtigen Moment getippt oder losgelassen gelingt es; geführte „Erste Schritte“ erklären jede
Sportart.

## Spielmodi

| Modus | |
|---|---|
| Training | Skispringen ohne Wertung gegen andere, alle Sprünge der Sitzung im Blick; dazu Trainingsschleifen für einzelne Fertigkeiten (siehe unten) |
| Wettkampf | zwei Durchgänge gegen ein Feld aus Computerspringern |
| Teamspringen | acht Nationen mit je vier Springern, zwei Durchgänge, die Punkte des Teams zählen; du springst für Deutschland einen (mit zwei Spielern zwei) oder alle vier (im Menü mit links/rechts umschalten) |
| Nordische Kombination | ein Wettkampfsprung, dann ein Verfolgungsrennen auf der Loipe **desselben Ortes** (zu jeder der 16 Schanzen gehört eine eigene Loipe im Ortspool-Ort der Schanze, mit Panorama, Dorf und Wald; Gundersen: jeder Punkt Rückstand eine Sekunde später am Start, höchstens drei Minuten); wer zuerst im Ziel ist, gewinnt. Der Takt des Laufs ist ein Ring mit „Perfekt!/Gut/Zu früh/Zu spät“ |
| Tournee | vier Schanzen hintereinander, die Punkte zählen zusammen |
| Tagesaufgabe | jeden Tag eine Schanze mit festem Wind und fester Unruhe (aus dem Datum, für alle gleich), Schwierigkeit Normal: drei Versuche zählen, der beste gegen 30 Computerspringer in denselben Bedingungen; die letzten Tage stehen am Start. **Jede andere Sportart hat ihre eigene** (im Menü unter **Tagesaufgabe**, siehe unten) |
| Rennen | Abfahrt, Biathlon: ein Lauf; Riesenslalom, Slalom, Bob, Skeleton, Rodeln: zwei Läufe; Parallelslalom, Skicross, Shorttrack, Skibergsteigen, Aerials, Buckelpiste: Läufe oder Duelle bis zum Finale; Eisschnelllauf: im Paar auf der 400-m-Bahn; Curling, Eisstockschießen: ein Spiel – gegen ein Feld, dessen Stärke von der Schwierigkeit abhängt |
| Winterspiele | Medaillen nach Nationen, zwei Programme (im Menü unter **Programm**): *klassisch* mit zehn Wettbewerben (Skispringen, Abfahrt, Riesenslalom, Biathlon, Bob, Skeleton, Curling, Langlauf-Sprint, Big Air, Halfpipe; etwa eine Stunde) oder *groß* mit allen Sportarten und den vier Team-Formaten nacheinander (24 Wettbewerbe, etwa zwei Stunden) |
| Weltcup-Saison | 24 Rennen quer durch die Sportarten und Teams (zweimal Skispringen, dazu Abfahrt, Slalom, Riesenslalom, Skicross, Biathlon, Rodeln, Aerials, Bob, Eisschnelllauf, Skibergsteigen, Buckelpiste, Curling, Langlauf-Sprint, Big Air, Halfpipe, Skicross-Team, Teamverfolgung, Mixed-Staffel, Snowboardcross, Slopestyle, Monobob, Eiskunstlauf; Big Air und Halfpipe nur das Finale), Weltcuppunkte nach Platz (100, 80, 60 …), eine Gesamtwertung gegen zehn Allrounder; die Punkte schalten Ausrüstungen frei |
| Winterabend | bis zu vier Spieler reihum, fünf bis acht kurze Wettkämpfe, Punktetabelle, ein Joker je Spieler (Menü: **Winterabend**, siehe unten) |
| Karriere | ein Athlet durch zehn Saisons (Menü: **Karriere**, drei Spielstände, siehe unten) |
| Zwei Spieler | in jedem Modus abwechselnd an einem Gerät; beim Curling gegeneinander; Skicross und Parallelslalom gleichzeitig auf geteiltem Bildschirm, Eisschnelllauf und Shorttrack im selben Lauf |
| Bis zu vier Spieler | Skicross und Shorttrack: im Menü bei **Spieler** bis 4, alle gleichzeitig im selben Lauf, auf einem 2×2-Bildschirm mit je einem Viertel pro Spieler (siehe dort) |

Dazu läuft auf Wunsch die eigene Bestleistung als **Geist** mit (die Bestzeit in den Rennen, der Rekordsprung auf jeder
Schanze), und nach jedem Lauf gibt es eine **Zeitlupe** mit Fernsehkameras: beim Skispringen neben dem Schanzentisch,
an einem Seil über dem Aufsprunghang mitfahrend und mit langem Objektiv am K-Punkt, scharf auf den Springer und mit
unscharfem Hintergrund. Die **Kamerataste** wechselt in der Wiederholung die Kamera (Fernsehen, Drohne, Seilkamera); um Absprung, Landung und Ziellinie läuft eine Superzeitlupe. Im Wettkampf blendet das Fernsehen am Start eine Bauchbinde ein (Startnummer, Name, Nation,
Durchgang, Platz, Rückstand in Punkten), nach dem Absprung das Anlauftempo und nach der Landung den Abstand zur grünen
Linie (Führung, Schanzenrekord oder K-Punkt).

**Flug über die Anlage:** Vor dem ersten Start eines Ereignisses (aus dem Menü, bei den Winterspielen und in der Saison,
an jeder Schanze der Tournee) fliegt die Kamera wie im Fernsehen über die Anlage: beim Skispringen aus dem Tal über den
Aufsprunghang und den Anlauf zum Start und hinter den Springer auf dem Balken (6 s), in den anderen Sportarten aus der
Höhe in die Startkamera (5 s); eine Einblendung nennt Ort, Wetter und Ereignis. Jede Taste überspringt den Flug.

**Siegerehrung:** Nach einem Wettkampf mit Podest stehen die ersten drei in ihren Anzügen mit Startnummer und Mütze auf
dem Podest, Medaillen, die Flaggen steigen, die Fans jubeln, die Fanfare spielt; dein Platz ist in der Einblendung
markiert, und es gibt Konfetti, wenn du gewinnst (etwa 13 s). Beim Skispringen startet sie mit der Aktion (Leertaste, A)
auf dem Endstand, in den anderen Sportarten mit Shift bzw. X auf dem Endergebnis (oben eingeblendet); bei den
Winterspielen kommt sie von selbst vor dem Medaillenspiegel. Jede Taste beendet sie.

**Fotomodus** (F9 oder die Ansicht-Taste, beim Skispringen auch im Pausenmenü): Alles steht still, die Kamera kreist
frei um den Athleten – Stick bzw. Pfeile drehen, rechter Stick, Bild ↑/↓ oder Mausrad ändern den Abstand, die Trigger
bzw. +/− zoomen, die Kamerataste schaltet die Tiefenunschärfe (aus, leicht, stark). Die Aktionstaste speichert das Bild
ohne Einblendungen als PNG im Spieleordner unter `photos/` (Windows `%APPDATA%\ColdGold\photos`).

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
| Start ×10 | Bob → **Training** | nur das Anschieben bis zum Einsteigen, danach die Startzeit | jeder Tipp, wenn sich der Ring schließt |
| Schießen ×10 | Biathlon → **Training** | gleich auf der Matte, mit dem Puls einer Ankunft; liegend und stehend im Wechsel, je fünf Schuss | fünf Treffer |
| Slalom-Takt ×10 | Slalom → **Training** | nur die ersten sechs Tore eines Hangs, nach jedem Lauf zurück ins Starthaus; jede Kurve antippen, wenn sich der Ring am Tor schließt | alle sechs Taps im perfekten Fenster der Schwierigkeit (0,10 / 0,08 / 0,05 s); angezeigt der mittlere Abstand zum Takt in Millisekunden (ein ausgelassenes Tor zählt 0,5 s) |
| Start ×10 | Skicross → **Training** | das Gatter und die sechs Schläge des Starters (Zug, zwei Stockschübe, zwei Skatingschritte), danach das Urteil | alle sechs Schläge auf den Punkt (±0,05 s); angezeigt der Anteil in Prozent und das Tempo |
| Landung ×10 | Aerials → **Training** | der Computer springt ab und hält den Salto, du öffnest dich im richtigen Moment (**A** tippen, wenn sich der Ring schließt); die Landung hält der Computer | die Ski parallel zum Hang (±6°); angezeigt, wie viel Grad über- oder unterdreht |
| Buckel-Takt ×10 | Buckelpiste → **Training** | die ersten zehn Buckel der Piste, die Knie im Takt (A im Ring tippen, alle zwei Buckel); danach fährt der Computer weiter | 80 % Takt oder mehr ohne Stolperer; 0 % ist nie tippen |
| Anlauf ×10 | Eisschnelllauf → **Training** | die ersten 100 m nach dem Schuss, mit der Fehlstart-Regel; links und rechts antippen, wenn sich der Ring schließt | jeder Schritt (mindestens vier) im Takt; angezeigt die Zeit auf 100 m |
| Gewicht ×10 | Eisstockschießen → **Training** | ein Stock auf der Bahn, die Daube liegt jedes Mal woanders (9 bis 24 m); die Linie ist fest, nur das Ausholen zählt | der Stock bleibt innerhalb eines halben Meters an der Daube liegen; angezeigt, wie weit zu kurz oder zu weit |

Der Absprung durch Loslassen (Option) gilt auch in der Absprungschleife.

### Tagesaufgabe jeder Sportart

Im Menü jeder Sportart (außer Winterspielen, Weltcup-Saison und der Nordischen Kombination, die Teil des Skispringens
ist) steht unter **Tagesaufgabe** ein Rennen, das heute für alle Spieler dieselben Bedingungen hat: Der **Ort** (Piste,
Bahn, Hang, Strecke oder Bewerb), das **Wetter**, das **Starterfeld** der Computer (Namen, Stärke und Tagesform) und das
Geschlecht des Feldes ergeben sich aus dem Datum und der Sportart; Schwierigkeit Normal, ein Spieler. Es ist ein
ganzes Rennen oder Turnier der Sportart (Abfahrt: ein Lauf, Slalom: zwei Läufe, Skicross und Aerials: bis zum Finale
…); wenn es zu Ende ist, zählt der **Platz im Feld** als einer von **drei Versuchen** des Tages, der beste bleibt.
Weitere Rennen gehen, zählen aber nicht mehr (die Anzeige sagt „drei Versuche – jetzt außer Wertung“). Wer vorzeitig
aufgibt, hat keinen Versuch verbraucht. Die Einstellungen des Menüs (Ort, Schwierigkeit, Spielerzahl) bleiben, wie sie
waren. Beim Markieren des Eintrags zeigt das Menü rechts den Stand von heute und die letzten Tage (Datum, Ort, bester
Platz von wie vielen); die Werte stehen als `stat:daily:JJJJMMTT:dN:…` in der Einstellungsdatei (N die Sportart,
`tries`, `place`, `field`, `spot`; Einträge älter als gut ein Monat werden beim Speichern eines Versuchs entfernt). Die
Tagesaufgabe des Skispringens bleibt, wie sie war.

## Menü

Das Hauptmenü hat zehn Einträge: **Weiter** (die zuletzt gespielte Sportart oder Reihe), **Einzelwettkampf**, **Karriere**,
**Weltcup-Saison**, **Winterspiele**, **Winterabend**, **Tagesaufgaben**, **Athlet**, **Optionen** und **Beenden**.

- **Einzelwettkampf** zeigt alle Sportarten als Bildkacheln in sechs Spalten: *Nordisch*, *Alpin*, *Freestyle*, *Snowboard*,
  *Eiskanal*, *Eis*. Auf der Kachel stehen die Orte, an denen du schon Gold hast.
- **Jede Sportseite ist gleich aufgebaut:** Start, Ort, Wettbewerb, Schwierigkeit, Spieler, Training, Erste Schritte,
  Tagesaufgabe, dazu höchstens eine eigene Einstellung (Ansicht im Flug, Steuerung), zuletzt Zurück. Was es in einer Sportart
  nicht gibt, ist blass, die Reihenfolge bleibt. Rechts stehen der gewählte Ort mit deinen Medaillen und in drei, vier Zeilen
  mit Tastensymbolen, wie die Sportart geht. Der Hintergrund ist ein Bild der Sportart.
- **Ort und Wettbewerb** sind getrennt: links/rechts wechselt den Ort, die Zeile darunter das Format (Einzel, Team, Sprint,
  Staffel …). Die Aktionstaste auf dem Ort öffnet die Liste aller Orte mit Bestleistung und Medaillen.
- **Tagesaufgaben** zeigt alle Aufgaben des Tages auf einer Seite; **Athlet** sammelt Mann oder Frau, Ausrüstung, Erfolge und
  Statistik und zeigt die Figur; die **Optionen** haben vier Gruppen: Bild, Ton, Steuerung, Spielhilfen.
- **Zurück** (Esc, B) führt immer eine Stufe höher; die Pfadzeile oben sagt, wo du bist. Unten stehen die Tasten als Symbole.

**Medaillen je Ort:** Der beste Platz in einem beendeten Wettkampf gibt an seinem Ort Gold, Silber oder Bronze, für jede
Schwierigkeit einzeln (`medal:<Sportart>:<Ort>:<Schwierigkeit>` in der Einstellungsdatei). In Duellen gegen einen einzigen
Computer zählt nur der Sieg. Training, Erste Schritte, Tagesaufgaben, Winterabend und Vorführung geben keine.

**Bilder:** `assets/textures/menu/*.jpg` und `tiles.jpg` macht `tools/menu_pictures.py` aus dem Spiel selbst (Fotomodus). Fehlen
sie, dreht sich hinter dem Menü die Schanze wie früher.

## Skispringen

Pro Abschnitt des Sprungs gibt es **eine** klare Aufgabe; was daneben anfällt, übernimmt auf Einsteiger das Spiel (Option
**Hilfen**: auf Einsteiger / immer / aus):

1. **Anlauf:** Der Springer fährt in der Hocke; die Rillen halten die Ski in der Spur. Auf Normal und Profi gleichst du
   das Rütteln der Spur mit links/rechts aus (nur ein voller Ausschlag, kein Winkel nötig), auf Einsteiger hält das
   Spiel die Spur.
2. **Absprung (deine Aufgabe):** Kurz vor der Kante schließt sich ein **Ring** um das Tastensymbol: **A** drücken, wenn er
   grün leuchtet. Danach steht das Urteil da: **Perfekt!**, **Gut**, **Zu früh** oder **Zu spät**. Das perfekte Fenster
   (Einsteiger 110 ms, Normal 65 ms, Profi 32 ms je Seite; Profi ohne Ring) zählt am meisten, davor und danach wird der
   Absprung schwächer. Auf dem Schanzentisch ist das Fenster aufgemalt: Gelb heißt noch gut, Grün perfekt, und das Grün
   leuchtet auf, solange deine Füße darauf stehen.
   Mit der Option **Absprung: Loslassen** hältst du **A** im Anlauf gedrückt (gleich vom Start an oder später), der
   Springer geht tiefer in die Hocke, und abgesprungen wird im Moment des Loslassens – mit demselben Fenster wie beim
   Drücken. Ein kurzes Antippen an der Kante zählt ebenfalls (sein Loslassen ist der Absprung); das Antippen, mit dem
   du losfährst, springt dagegen nicht ab, erst ein Halten von einem Moment macht das Loslassen scharf.
3. **Flug:** Zieh den Stick zurück und halte ihn, bis die Ski zum **V** offen sind (etwa 0,3 s; ein Halten, kein
   Winkel). Parallele Ski tragen weniger, ein spät geöffnetes V kostet Meter. Danach hältst du den Körper gerade: Der
   Absprung dreht ihn etwas zur Seite, Böen und die Unruhe des Flugs kippen ihn weiter; lehn dich mit links/rechts
   dagegen, ein voller Ausschlag genügt. Schräg verliert er Auftrieb und treibt seitlich ab. Die Kamera neigt sich mit,
   das Gamepad brummt, wenn er zu kippen droht. **Auf Einsteiger öffnet das Spiel das V und hält den Körper gerade.**
   In der Luft läuft die Zeit sanft etwas langsamer (Option **Zeitlupe im Flug**: aus, leicht 0,8-fach, stark
   0,65-fach): Der Flug dauert länger, an Physik und Weiten ändert das nichts.
4. **Landung:** Ein zweiter Ring (Einsteiger und Normal) zeigt den besten Moment für den Telemark, 0,46 s vor dem
   Schnee: **A** drücken, wenn er grün ist. Zu spät heißt beidbeinig oder Sturz, zu früh kostet Auftrieb und damit
   Weite. **Auf Einsteiger setzt das Spiel den Telemark zur Not selbst**, wenn du nicht drückst.

Das Gamepad rüttelt nur bei einem Menschen am Steuer (nie in der Demo): ein knackiger Schlag beim perfekten Absprung, ein
dumpfer bei schlechtem, das feine Brummen des Anlaufs, ein Doppelschlag beim Telemark, ein kurzer fester Schlag bei
sauberer Landung, ein langer schwerer bei harter und der schwerste beim Sturz. Im Anlauf und im Flug ziehen auf
mittlerer und hoher Grafikstufe feine Pistenspuren am Rand vorbei und der Rand verwischt etwas (auf niedriger nicht).

Gegenwind (grün) strömt den Hang hinauf und trägt dich weiter, Rückenwind (rot) drückt dich herunter. Am Start hast du
nach Grün zehn Sekunden. Wer auf eine gute Böe wartet, fliegt weiter. Gewertet wird wie im Wettkampf: Weitenpunkte,
fünf Haltungsrichter (der höchste und der niedrigste Wert fallen weg) und Windpunkte.

Der Springer bewegt sich wie im Weltcup: Er sitzt auf dem Startbalken, die Hände am Balken, schaut einmal die Spur
hinunter und stößt sich mit den Händen ab; in der Anlaufspur geht er in die tiefe Hocke, der Rücken flach, die Arme
nach hinten am Körper. Am Tisch streckt er sich explosiv nach vorn, legt sich im Flug weit über die Ski im V, die Arme
eng am Körper, und landet im Telemark mit seitlich ausgebreiteten Armen (zu spät: auf beiden Füßen in der Hocke). Im
Auslauf richtet er sich auf, bremst im Pflug, stellt die Ski quer und jubelt nach einem guten Sprung mit erhobenen
Armen, winkt und hebt einen Ski; nach einem schwachen schüttelt er den Kopf. Ein Sturz wirft ihn herum und überschlägt
ihn, dann rutscht er auf dem Rücken und setzt sich auf.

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

### Erste Schritte (Skispringen und Nordische Kombination)

Im Menü des Skispringens gibt es **Erste Schritte: Skispringen** und **Erste Schritte: Nordische Kombination** (ein
geführter Sprung, bei der Kombination danach der Lauf; 30 bis 60 Sekunden). Beim ersten freien Sprung, beim ersten
Wettkampf und bei der ersten Nordischen Kombination fragt das Spiel „Ja / Später / Nie“. Die Hinweise erscheinen, wenn du
etwas tun musst (Ring am Absprung, V, Telemark, im Lauf der Ring des Taktes); das Spiel läuft dort langsamer. Tab beendet
es jederzeit. Zum Ansehen: `--tutorial --play` (Skispringen), `--tutorial --nordic` (Kombination).

### Gyro am Steam Deck

Das Gleichgewicht im Flug lässt sich auch durch Neigen des Decks halten: In Steam für Cold Gold die
Controller-Einstellungen öffnen und den Gyro als Joystick auf den **linken Stick** legen (Ausgabe nur links/rechts,
Aktivierung „immer an“ oder per Berührung des rechten Trackpads). Das Spiel selbst braucht dafür nichts, es sieht nur
den Stick. Am Deck ausprobiert ist diese Einstellung noch nicht; die genauen Bezeichnungen hängen von der
Steam-Version ab.

### Schanzen

Sechzehn Schanzen. Die ersten acht stehen für sich; **jede neue liegt in einem Ort des Ortspools** (Panorama, Dorf mit
Hotels und Liften auf ebenen Absätzen am Hang, Wald mit Baumgrenze, Schneefarbe, Licht und Wetter des Ortes). In der
Ortswahl (`--picker`) steht die Spalte Ort mit Nation.

| Schanze | Art | Ort | K-Punkt | HS |
|---|---|---|---|---|
| Talblick | Normalschanze | – | 95 m | 106 m |
| Silberkamm | Großschanze | – | 120 m | 137 m |
| Himmelsleiter | Flugschanze | – | 200 m | 235 m |
| Bergsee | Großschanze mit Gegenhang im Auslauf, Abendlicht | – | 115 m | 128 m |
| Lichterberg | Großschanze unter Flutlicht | – | 130 m | 145 m |
| Adlerwand | Flugschanze, bedeckter Himmel | – | 215 m | 250 m |
| Wiesenbühl | Mittelschanze zum Lernen | – | 75 m | 85 m |
| Polarstern | Flugschanze unter Flutlicht | – | 185 m | 215 m |
| Fjordkante | Großschanze über einem Fjord, Abendlicht | Ytterhavn, NOR | 120 m | 134 m |
| Stadtlicht | Normalschanze in der Stadt, unter Flutlicht zwischen Hochhäusern | Metropol Nord, GER | 100 m | 112 m |
| Tannenforst | Großschanze im dichten Fichtenwald, Schneefall | Skogsvik, SWE | 125 m | 140 m |
| Nordlicht | Flugschanze auf den Fjälls Lapplands, Morgenrot | Kaamosvaara, FIN | 205 m | 240 m |
| Seekönig | Flugschanze über einem zugefrorenen See, Sonne und Wolken | Koivuranta, FIN | 190 m | 222 m |
| Kirschhang | Normalschanze unter den Ziegeldächern und der Pagode einer Hügelstadt, Abend | Hoshigaoka, JPN | 90 m | 99 m |
| Steppenfels | Großschanze auf dem Hochplateau, trockene Luft, Mesas am Horizont | Mesa Alta, USA | 110 m | 123 m |
| Granitzahn | Mittelschanze unter scharfem Granit, Nebel im Tal | Skalna Hala, POL | 80 m | 90 m |

Die Namen der ersten acht, ihre Reihenfolge und damit Rekorde und Geister bleiben; neue Schanzen kommen nur am Ende dazu.

Jeder Aufsprunghang wird aus einem Referenzflug gebaut: Er folgt der Flugbahn eines perfekten Sprungs ein paar Meter
darunter. Deshalb passt der Hang immer zur Physik. Wer weit über die Hillsize fliegt, landet dort, wo der Hang flach
wird, und das wird gefährlich.

Die Tournee führt über Lichterberg, Silberkamm, Talblick und Adlerwand.

## Abfahrt

Aus der Starthütte: **A** öffnet den Startstab, dann schiebst du im Takt an (die Leiste zeigt das grüne Fenster; zu
früh verpufft, zu spät schiebt schwächer). Danach musst du keinen genauen Stick-Winkel treffen: Eine **Linienführung**
hält die Spur der Piste, und du **wählst nur die Seite**: Der Stick (oder der Pfeil) zum nächsten Tor hin nimmt die Linie
durch das Tor, ein Pfeil unten im Bild (mit Abstand) zeigt, auf welcher Seite es liegt. **A** gehalten (oder der rechte
Trigger, stufenlos) bringt dich in die Hocke, Stick zurück (oder der linke Trigger) bremst. Mit der Option „Hilfen“ (auf **Einsteiger**
oder immer) hält die Hilfe die Linie ganz, geht auf den Geraden von selbst in die Hocke, nimmt oberhalb von
etwa 120 km/h sanft das Tempo heraus und fängt dich am Netz ab: Die Ski schleifen am Zaun entlang und verlieren Tempo,
statt dass der Lauf endet. Ohne die Hilfe (**Normal**, oder „Hilfen: aus“) hält die Linienführung, den Stick setzt du selbst ein; auf **Profi** gibt es
keine Führung, der Stick lenkt allein. Ein verpasstes Tor kostet zwei Sekunden; zu hartes Aufkommen nach einem Sprung
oder ein Ausflug in die Netze beendet den Lauf (ohne Hilfe). Drei Zwischenzeiten zeigen den Abstand zur Bestzeit.

Die Sprünge sind echte Kanten: Die Piste läuft in einen flachen Absprung, dahinter fällt der Hang steil ab und wird
unter dem Flug noch steiler. Je schneller du ankommst, desto weiter fliegst du (etwa 30–70 m); die Weite wird nach der
Landung eingeblendet. Je höher das Tempo, desto tiefer und näher folgt die Kamera, Schneestaub streift an der Linse
vorbei, und die Piste mit ihren Eisplatten und Fichtenzweigen am Rand rauscht unter dir durch.

Der Fahrer bewegt sich wie ein Weltcup-Rennläufer. In der Starthütte steht er gebückt über dem Startstab, die Stöcke
dahinter eingesetzt, und wippt im Takt; dann reißt er sich über die Stöcke hinaus, die Beine schwingen nach hinten, und
er schiebt mit Schlittschuhschritten und beiden Stöcken an. Auf Tempo geht er in die tiefe **Hocke** (das „Ei“:
Oberschenkel waagrecht, Rücken flach, Hände vor dem Kinn, die Stöcke unter den Armen nach hinten), mit dem Trigger
stufenlos so tief, wie er gedrückt ist. In den Kurven kippt er nicht steif: Knie und Hüfte gehen nach innen, die Ski
stehen stärker auf der Kante als der Körper liegt, der Oberkörper bleibt aufrecht und schaut talwärts, das äußere Bein
ist lang, das innere kurz, die innere Hand geht nach vorn; beim Kantenwechsel tauchen die Beine zusammengefaltet unter
dem Körper durch. Vor einer Sprungkante drückt er den Absprung weg, in der Luft macht er sich klein, die Arme vorn,
streckt vor dem Aufsetzen die Beine und fängt die Landung in den Knien ab; kommt er viel zu steil herunter, rudern die
Arme. Nach dem Ziel bremst er quer in einer Schneewolke ab, richtet sich auf und reißt bei einer Bestzeit die Stöcke
hoch (und hebt danach einen Ski in die Kameras); nach einem schwachen Lauf lässt er den Kopf hängen. Ein Sturz wirft ihn
nach hinten zur Seite, er rutscht auf dem Rücken, dreht sich, das Fangnetz hält ihn, und er stützt sich schließlich auf
die Ellbogen. Die Ergebnistafel erscheint erst, wenn er steht.

| Piste | Länge | Computer | Charakter |
|---|---|---|---|
| Teufelsgrat | 3,6 km | 1:54 | drei Sprünge, der Klassiker |
| Lärchenhang | 3,4 km | 1:46 | breit und flüssig, zwei Sprünge, im Abendlicht, zum Einfahren |
| Eisnadel | 3,4 km | 1:55 | steil, schmal, vier Sprünge, im Schneetreiben |
| Mondscheinpiste | 3,4 km | 1:48 | Nachtrennen unter Flutlicht, zwei Sprünge |
| Gletscherpfeil | 4,4 km | 2:16 | die längste: Gleiten und Schuss, drei Sprünge |
| Steilwand | 3,4 km | 1:58 | sehr steil, enge Kurven, fünf Sprünge |
| Adlerhorst | 3,8 km | 1:49 | Eagle Ridge (CAN), Rocky Mountains: breit und schnell, 984 m Gefälle, drei Sprünge |
| Nebelzeder | 3,4 km | 1:52 | Kasumidake (JPN), Japanische Alpen: schmal im Zedernwald, Nebel, 1038 m Gefälle, vier Sprünge |
| Steinpass | 3,6 km | 1:55 | Col Pierre Sèche (FRA), Pyrenäen: fünf Sprünge, 994 m Gefälle |
| Nordlicht | 3,5 km | 1:44 | Vaarakero (SWE), Lappland: Nachtrennen unter Flutlicht und Polarlicht, 862 m Gefälle |
| Granitkamm | 3,7 km | 2:04 | Skalna Hala (POL), Tatra: steil, enge Kurven, 1108 m Gefälle, vier Sprünge, wechselhaft |
| Rosenzinne | 4,2 km | 2:10 | Cima Rosada (ITA), Dolomiten: lang, im Abendrot, 984 m Gefälle, drei Sprünge |

Die zwölf Pisten liegen in zwölf verschiedenen Orten (die ersten sechs behalten ihr altes Aussehen); die sechs neuen
haben je das Panorama, die Bäume (oberhalb der Baumgrenze fährst du über kahlen Schnee), das Dorf mit Hotels und Liften auf
einer Ebene neben dem Auslauf und das Licht ihres Ortes. In der Ortswahl steht Ort und Nation in einer eigenen Spalte.

Die Pisten sind so lang und schnell wie echte Weltcup-Abfahrten, keine kürzer als 3,4 km (Spitzen um 150–160 km/h). „Computer“ ist der
saubere Lauf des Computerfahrers; das Feld liegt je nach Schwierigkeit darüber oder knapp darunter.

Auf **Einsteiger** liegt in Abfahrt und Riesenslalom die **Ideallinie** als blasses Band auf dem Schnee: die Spur des
Computerfahrers, durch alle Tore und unter den Sprüngen hindurch. Wer genau darauf fährt, verdeckt sie mit sich selbst.

## Riesenslalom

Auf denselben Bergen wie die Abfahrt, aber nur 1,25–1,5 km lang, mit 45–49 Toren abwechselnd links und rechts, ohne Sprünge
und langsamer (bis etwa 80 km/h). Zwei Läufe, die Gesamtzeit zählt; ein verpasstes Tor kostet drei Sekunden. Der
Computerfahrer braucht je Lauf etwa 1:11–1:24. Der Fahrer hat kürzere Ski und gerade Stöcke; in großen Kurven streift die
innere Hand über den Schnee.

Gelenkt wird **im Takt der Tore, wie im Slalom, nur mit einer Taste**: Der Fahrer carvt die Linie um die Tore selbst, du
**tippst die Aktionstaste (A), genau wenn du ein Tor passierst**. Vor jedem Tor schließt sich unten im Bild ein Ring um das
Tastensymbol (grün, wenn das Tippen jetzt perfekt wäre), ein Pfeil daneben zeigt die Seite des Tors, danach steht das Urteil
(„Perfekt!“, „Gut“, „Zu früh“, „Zu spät“). Im Takt gelingt der Schwung sauber; zu früh oder zu spät läuft der Fahrer weit, und das
nächste Tor ist in Gefahr; **ohne Tippen rutscht er** (Tempo weg, am Pad ein Rütteln) und fährt erst eine Drittelsekunde
später um das nächste Tor. Das Tempo regelt der Fahrer selbst; Stick zurück oder der linke Trigger bremst zusätzlich. Der Stick muss nie
einen Winkel halten. Die Fenster hängen an der Schwierigkeit (0,10 / 0,08 / 0,05 s perfekt).

Die zwölf Berge sind die der Abfahrt; jeder hat seine eigene Länge, Torzahl und Torabstand (25–29 m):

| Berg | Länge | Tore | Computer (1 Lauf) | Ort |
|---|---|---|---|---|
| Teufelsgrat, Lärchenhang, Eisnadel, Mondscheinpiste, Gletscherpfeil, Steilwand | 1,35 km | 47 | 1:16–1:18 | wie in der Abfahrt |
| Adlerhorst | 1,40 km | 47 | 1:19 | Eagle Ridge (CAN) |
| Nebelzeder | 1,30 km | 49 | 1:13 | Kasumidake (JPN) |
| Steinpass | 1,35 km | 47 | 1:20 | Col Pierre Sèche (FRA) |
| Nordlicht | 1,40 km | 47 | 1:20 | Vaarakero (SWE), Nacht |
| Granitkamm | 1,25 km | 45 | 1:11 | Skalna Hala (POL) |
| Rosenzinne | 1,50 km | 49 | 1:24 | Cima Rosada (ITA) |

## Slalom

Kurze, schnelle Schwünge durch enge Tore, wie im Weltcup: zwei Läufe auf einem Hang mit 160–220 m Höhenunterschied,
jeder Lauf neu gesteckt mit 56–59 Toren, die Zeiten beider Läufe zählen zusammen. Die Tore sind einzelne Kippstangen,
abwechselnd rot und blau, in echten Figuren: offene Tore quer zum Hang, Verzögerungen weit außen, Haarnadeln (zwei
Vertikaltore) und Vertikalen (drei oder vier hintereinander in der Falllinie). Wer eine Stange auf der falschen Seite
umfährt oder sie zwischen die Ski bekommt, ist **eingefädelt** und disqualifiziert.

Du musst keine enge Linie mit dem Stick treffen: Der Läufer **carvt die Kurven selbst** auf einer guten Linie durch die
Tore. Deine Aufgabe ist der **Kantenwechsel im Takt der Tore**: Zu jeder Kurve tippst du ihre Seite an, mit einem
Stick-Ruck oder dem Steuerkreuz zur Seite, mit dem Pfeil auf der Tastatur oder mit dem Trigger der Kurvenseite
(linker Trigger Linkskurve, rechter Rechtskurve). Der Zeitpunkt entscheidet über die Linie: **im Takt** ist der Lauf
schnell und sauber („Perfekt!“, dazu ein kleiner Schub), **zu früh** schneidet die Kurve eng an und kostet Tempo, **zu
spät** läuft der Läufer weit hinaus, verliert Zeit und riskiert das Tor („Zu spät“). Wer gar nichts tippt, fährt
geradeaus am ersten Tor vorbei und scheidet aus. Der Stick (oder der gehaltene Pfeil) in die Kurve zieht sie nur etwas
enger, zurück etwas weiter; ein genauer Winkel ist nie nötig. Stick zurück oder Pfeil runter bremst (die Ski quer).

Der Takt liegt an den Toren und ist leise gezeigt: Ein Ring auf dem Schnee um die nächste Stange zieht sich zusammen,
und unten am Bildschirm zeigt ein kleiner Ring die Seite der nächsten Kurve und schließt sich auf den Moment zu (grün,
wenn ein Tippen jetzt perfekt wäre); danach steht kurz das Urteil darüber. Jedes Tippen tickt leicht im Gamepad, ein
gutes fester. Die Schwierigkeit bestimmt, wie viel dir abgenommen wird: auf **Einsteiger** ist das Zeitfenster weit, der
Läufer holt Verspätungen selbst wieder herein und es ist kaum möglich, ein Tor zu verfehlen, wenn du ungefähr im Takt
tippst; **Normal** verzeiht weniger; auf **Profi** fehlt die Hilfe fast ganz, das Fenster ist eng, und wer genau im Takt
tippt, gewinnt am meisten Tempo. Im Lauf blockt der Läufer die Stangen: Die äußere Hand kreuzt vor dem Körper hinüber
und schlägt die Stange weg, sie klappt auf ihrem Federgelenk zu Boden und schwingt hinter ihm wieder hoch. Der
Oberkörper bleibt zum Tal gedreht, die Beine kippen in die Kurve, der innere Arm sticht mit jedem Kantenwechsel den
Stock ein.

Das Feld: 30 Computerläufer und du (mit zwei Spielern ihr beide nacheinander, Startnummern 8 und 9). Der 1. Lauf geht
nach Startnummern, im 2. Lauf starten die besten 30 des ersten in umgekehrter Reihenfolge: der Dreißigste zuerst, der
Führende zuletzt. Wer im 1. Lauf ausscheidet oder nicht unter die besten 30 kommt, startet nicht mehr. Zwei
Zwischenzeiten zeigen den Abstand zum Führenden (im 2. Lauf beide Läufe zusammen), vor dem Start steht die Zeit, die
zum Sieg reicht. Nach jedem Lauf: Tore, Kurven im Takt, geblockte Stangen.

| Hang | Höhe | Tore (1./2. Lauf) | Computer | Charakter |
|---|---|---|---|---|
| Gamskar | 190 m | 57 / 59 | 51,1 / 52,4 s | der Klassiker in der Sonne |
| Eiswand | 215 m | 58 / 58 | 52,0 / 51,6 s | steil und eisig, wechselhaft |
| Sternenkessel | 200 m | 59 / 56 | 52,0 / 49,9 s | Nachtslalom unter Flutlicht vor 40 000 Fans: Tribünen rund um den Zielkessel, die Böschungen am Zielhang dicht voller Zuschauer, Bengalos |
| Lärchenwald | 165 m | 58 / 59 | 50,4 / 51,5 s | flach und flüssig, im Schneefall |
| Granitrinne | 205 m | 59 / 58 | 52,0 / 51,3 s | Skalna Hala (POL), Tatra: steil im Granit, wechselhaft |
| Fjordhang | 170 m | 60 / 58 | 52,9 / 50,8 s | Blåfjell (NOR): weit über dem Fjord, in der Sonne |
| Polarflut | 195 m | 58 / 61 | 50,8 / 52,8 s | Havrelund (SWE): Nachtslalom im Norden unter Flutlicht |
| Mammutkamm | 218 m | 59 / 58 | 52,2 / 52,5 s | Cedar Flats (USA), Rocky Mountains: die größte Höhe, wechselhaft |
| Pyrenäenwand | 185 m | 57 / 56 | 49,5 / 49,3 s | Estany Blau (FRA): im Abendlicht |
| Nebelhang | 175 m | 61 / 58 | 52,9 / 50,6 s | Jodłowa Polana (POL), Karpaten: Nebel im Tal |
| Stadtslalom | 160 m | 57 / 56 | 48,9 / 48,4 s | Metropol Nord (GER): mitten in der Großstadt unter Flutlicht, Fernsehturm und Hochhäuser |
| Morgenrot | 198 m | 59 / 57 | 52,4 / 50,9 s | Val Marmotte (FRA): erstes Licht in den Hochalpen |

„Computer“ ist der saubere Lauf des Computerläufers; die Besten des Felds liegen je nach Schwierigkeit bei etwa
49–55 s. Bestzeiten (beide Läufe zusammen) und der Geist des besten Laufs je Kurssetzung bleiben gespeichert; auf
**Einsteiger** liegt die Linie des Computers als blasses Band im Schnee. Die zwölf Hänge liegen in zwölf Orten mit eigenem
Panorama, Dorf, Wald, Schneefarbe und Licht; jeder hat seine eigene Kurssetzung. Der Tempo-Eindruck ist leiser als in der
Abfahrt: ein paar Pistenspuren ziehen vorbei, die Kamera bleibt ruhig.

## Parallelslalom

Zwei gleiche Kurse nebeneinander, rot und blau, je 21 Tore auf 90 m Höhe (ein Lauf etwa 22–24 s). Sechzehn im K.-o.:
Achtelfinale, Viertelfinale, Halbfinale, kleines Finale um Bronze und Finale. Jeder Lauf ist ein Duell Seite an Seite,
wer zuerst im Ziel ist, kommt weiter; scheiden beide aus, gewinnt, wer weiter kam. Drei rote Lichter, dann fallen die
Startklappen: **A** (Leertaste) beim Grün stößt dich ab; danach fährst du wie im Slalom: jede Kurve im Takt der Tore
antippen, der Läufer carvt sie selbst. Der Rivale fährt die ganze Zeit neben dir im Bild, oben steht
der Abstand in Sekunden. Zwischen den Läufen zeigt der Turnierbaum alle Duelle und Zeiten; am Ende stehen alle
sechzehn Plätze fest (die Verlierer jeder Runde nach ihrer Zeit).

**Zu zweit** fahrt ihr gleichzeitig auf geteiltem Bildschirm: Spieler 1 links (Tastatur oder erstes Gamepad), Spieler 2
rechts (zweites Gamepad; mit nur einem Gamepad fährt Spieler 1 auf der Tastatur und Spieler 2 mit dem Gamepad, ganz
ohne Gamepad Spieler 2 mit den Pfeilen und Strg rechts). Ihr seid auf 9 und 10 gesetzt und trefft euch frühestens im
Finale; bis dahin fährt jeder sein eigenes Duell auf seiner Bildschirmhälfte.

| Hang | Höhe | Tore | Computer | Charakter |
|---|---|---|---|---|
| Stadthang | 90 m | 21 | 22,7 s | zwei Kurse nebeneinander in der Abendsonne |
| Flutlichtarena | 92 m | 21 | 22,6 s | Parallel unter Flutlicht, volle Tribünen |
| Altstadtkurs | 85 m | 21 | 22,6 s | Eisenbach (SUI): zwei Kurse am Stadtrand, sonnig |
| Seepromenade | 95 m | 23 | 23,7 s | Lakefront City (USA): am See, Abendsonne |
| Hafenhang | 88 m | 21 | 22,5 s | Ytterhavn (NOR): Schneefall am Hafen |
| Kuppelparallel | 98 m | 21 | 22,5 s | Kitamachi Dome (JPN): Nacht unter der Kuppel, volle Ränge |
| Silberstollen | 100 m | 22 | 23,6 s | Cedar Flats (USA), Rocky Mountains: wechselhaft |
| Winterwald | 82 m | 21 | 22,4 s | Fuyunomori (JPN): im Schneewald |
| Birkenufer | 90 m | 22 | 23,1 s | Koivuranta (FIN): Sonnenaufgang |
| Dorfparallel | 86 m | 21 | 22,3 s | Grünau (GER): mitten im Dorf, Nebel |
| Almwiese | 92 m | 22 | 23,0 s | Almrausch (AUT): auf der Alm, sonnig |
| Mondparallel | 94 m | 22 | 23,4 s | Skalní Sedlo (CZE): Mondnacht in der Tatra, Flutlicht |

**Zielfoto:** Enden zwei Läufe im Duell mit weniger als 0,10 s Abstand (der Lauf entscheidet nach der Zeit), zeigt das Spiel eine
Zeitlupe an der Linie von der Seite, beide Läufer zu gleichen Laufzeiten, und danach das Linienscan-Bild; überspringbar
(`--photo-finish` zum Ansehen).

## Skicross

Vier auf einmal auf einer gebauten Strecke: aus dem Startgatter oben auf der Rampe, über Wellen, durch Steilkurven
nach links und rechts, über Stufen und große Sprünge, auf die Zielgerade. Ein Wettkampf wie im Weltcup: 32 Fahrer
(mit Namen und Nation), gesetzt in acht Läufe zu viert; die ersten zwei jedes Laufs kommen weiter – Achtelfinale,
Viertelfinale, Halbfinale, Finale. Die Dritten und Vierten der Halbfinals fahren das kleine Finale um die Plätze 5
bis 8, alle anderen werden nach der Runde, in der sie ausgeschieden sind, und ihrer Zeit platziert. Am Ende steht das
Podest und die ganze Rangliste. Du fährst jeden Lauf, in dem du startest; die anderen Läufe fahren die Computerfahrer
gegeneinander aus. Bist du raus, schaust du das Finale (oder überspringst es).

Die Fahrer sind **Kapseln** auf der Schneefläche (Achse in Fahrtrichtung, Radius für Schultern und Arme): Wo sich zwei
berühren – Schulter an Schulter oder Spitze auf Ende –, werden sie auseinandergeschoben, was sie aufeinander zu fuhren,
geht ihnen verloren, und der Stoß bleibt als Kontakt (Wackeln, Tempo, selten ein Sturz). Auch ein Pulk zu viert kann
nicht ineinander gefahren werden.

**Der Start:** Der Starter zählt drei Piepser, auf den vierten fällt das Gatter. Genau dann tippst du **A** (der Zug
an den Griffen; der Ring schließt sich auf dem vierten Ton), dann im selben Takt weiter: zweimal Stockschub, dreimal Skating. Die Leiste unten zeigt die Schläge,
jeder Druck wird bewertet (perfekt, gut, daneben); wer vor dem Fallen drückt, lehnt am Gatter und kommt zu spät weg.
Ein sauberer Start bringt gut zwei Sekunden auf einen ohne Rhythmus – und die bessere Position vor der ersten Kurve.

**Eine Aufgabe nach der anderen, jede mit einem Ring:** Um das Tastensymbol unten in der Mitte schließt sich ein Ring,
und das Wort darunter sagt, wofür der Tipp ist; getippt wird, wenn er sich schließt („Perfekt!“, „Gut“, „Zu früh“,
„Zu spät“). Linie, Hocke und Bremsen übernimmt der Fahrer von selbst – der Stick und die Trigger sind nur für den, der
selbst lenken will, nie nötig.

**Wellen pumpen:** Vor jeder Wellenreihe schließt sich ein Ring auf der ersten Kuppe. Ein Tipp darin, und der Fahrer
pumpt die ganze Reihe (die Beine drücken die Ski in jede Rückseite und schlucken die Vorderseite); ein perfekter Tipp
pumpt jede Welle, ein schiefer nur einen Teil, ohne Tipp bleiben die Beine weich. Richtig getimt gewinnst du Tempo (die
Anzeige meldet es nach jeder Wellenreihe).

**Vorspringen:** Vor der Kante eines Sprungs oder einer Stufe schließt sich ein Ring, gut zwei Zehntel vor der Kante:
Du gehst tief über die Kante, fliegst flach und landest weich im steilen Teil. Zu spät oder gar nicht: weiter Flug,
harte Landung – bei hohem Tempo bis hinter den Hang, dann kann es dich hinlegen.

**Überholen:** Hängst du im Windschatten eines Fahrers, kommt alle gut zwei Sekunden ein Ring. Ein Tipp darin zieht
dich mit einem Schub zur freien Seite an ihm vorbei (der Stick wählt die Seite, wenn du willst); daneben getippt kostet
Tempo, kein Tipp lässt dich hinten. **Hechtsprung:** kurz vor der Ziellinie noch ein Ring; ein Tipp schiebt den Fuß über
die Linie (ein paar Hundertstel). Sind zwei im Ziel keine zehn Hundertstel auseinander, gibt es das **Zielfoto**.

**Einsteiger:** Dort laufen Stockschübe und Skating nach dem Gatter, das Pumpen, das Vorspringen, das Überholen und der
Hechtsprung von selbst (Option „Hilfen“); es bleibt der Tipp am Gatter.

**Team:** Zu jeder Strecke gibt es einen Platz „… · Team“: dieselben Läufe, aber die Fahrer sind in Nationen zu je drei
eingeteilt – du (und deine Mitspieler) mit zwei Computerkollegen für Deutschland, sechs weitere Nationen mit drei, drei
mit zwei Fahrern, dazu fünf Einzelstarter. Am Ende zählen die Weltcuppunkte der Plätze (100, 80, 60 …) je Nation: die
Mannschaftswertung.

**Zwölf Strecken**, jede in einem eigenen Ort des Pools mit eigenem Licht: Schneegrat, Gipfelsprung, Nachtfalter,
Wellenrodeo (Wellen ohne Ende), Bermenbahn (hohe Steilkurven), Kanyonflug (fünf große Sprünge), Stufenleiter (sechs
Stufen), Waldpfad (schmal im Wald), Flutlichtrampe (Nacht in der Stadt), Gletscherbreite (lang und breit im
Hochgebirge), Fjordkante, Nebelgrat. Die Ortswahl zeigt den Ort mit Nation.

**Im Pulk:** Dicht hinter einem anderen auf seiner Linie hilft der Windschatten. Schulter an Schulter drücken sich die
Fahrer gegenseitig zur Seite; im engen Pulk kann einer stürzen, wer einem anderen auf die Skienden fährt, auch. Nach
einem Sturz steht man wieder auf und fährt weiter. In den Steilkurven ist innen kürzer, aber flacher; weiter oben hält
die Kurve dich bei Tempo. Wer innen fährt, macht die Tür zu – die Computerfahrer tun es auch, überholen, fahren im
Windschatten und machen ab und zu Fehler (zu spät vorgesprungen, eine Welle verpasst, ein Schlag daneben); wie stark
sie sind, hängt von der Schwierigkeit ab.

Die Kamera fährt tief hinter dir, je schneller, desto näher und weiter im Blickwinkel, mit den Fahrern vor dir im
Bild; Landungen und Kontakte schütteln sie. Nach dem Lauf zeigt **Y** (Tastatur: C) den Zieleinlauf in Zeitlupe, mit
langem Objektiv von einer Fernsehkamera an der Zielgeraden.

**Zwei Spieler** fahren im selben Lauf gegeneinander, auf geteiltem Bildschirm (Spieler 1 oben, Spieler 2 unten). Mit
zwei Gamepads hat jeder eins; mit einem Gamepad fährt Spieler 2 mit der Tastatur (Pfeile, Enter oder Strg rechts); ohne
Gamepad teilen sich beide die Tastatur (Spieler 1 die belegten Tasten, Spieler 2 Pfeile und Enter). Beide starten im
selben Achtelfinale und bleiben zusammen, solange beide weiterkommen. Die zwei Bilder werden ohne Schattenkarte und
Nachbearbeitung gezeichnet, damit das Steam Deck im Takt bleibt.

**Drei oder vier Spieler** fahren im selben Achtelfinale (vier füllen es ganz) auf einem **2×2-Bildschirm**: jeder hat sein
Viertel mit eigener Kamera, eigenem Display (Platz, Abstand, Tempo, Startrhythmus, die Kante mit dem Vorsprung-Fenster,
das Wellen-Signal) und einem Streifen in seiner Farbe (Spieler 1 rot, 2 blau, 3 grün, 4 gelb – Anzug und Helm). Mit drei
Spielern zeigt das vierte Viertel die Spitze des Laufs. Wer womit fährt, steht vor dem Start im Fenster der vier Gatter und
im Streifen oben in jedem Viertel: ein **Gamepad je Spieler** in der Reihenfolge der Spieler (Gamepad 1 bis 4, so wie
das Betriebssystem sie meldet), die **Tastatur** (alle Tasten, auch die Pfeile) für den ersten Spieler ohne Gamepad; wem
dann nichts mehr bleibt, dessen Fahrer steuert der **Computer**. Weiter kommen die ersten zwei jedes Laufs, wie immer; wer
noch im Rennen ist, fährt wieder zusammen mit den anderen. Die vier Bilder haben ein Viertel der Pixel, damit das Steam
Deck bei 60 Bildern pro Sekunde bleibt: kein Schatten, keine Nachbearbeitung.

| Strecke | Länge | Höhe | Lauf | Charakter |
|---|---|---|---|---|
| Schneegrat | 1,23 km | 245 m | etwa 1:12 | der Weltcup-Klassiker: Wellen, sieben Steilkurven, drei Stufen, drei große Sprünge |
| Gipfelsprung | 1,28 km | 249 m | etwa 1:15 | lang und schnell: vier riesige Sprünge, zwei Stufen, wechselhaftes Wetter |
| Nachtfalter | 1,14 km | 234 m | etwa 1:10 | unter Flutlicht: acht enge Kurven, viele Wellen, drei Stufen |

„Lauf“ ist die Zeit des Siegers eines Laufs unter Computerfahrern. Gespeichert werden je Strecke deine schnellste
Laufzeit und deine beste Platzierung im Wettkampf.

## Snowboardcross

Skicross mit Snowboardern: dieselben Strecken, Läufe zu viert, Achtelfinale bis Finale und dieselbe Kamera, aber auf dem Brett. Zwölf Strecken liegen auf den Skicross-Kursen (Snowboard- und Skicross teilen sich auch in Wirklichkeit die Kurse), jede mit eigenem Namen, Licht und Gelände: Kantenkamm im Abendlicht, Wolkenbrett, Morgenwelle im Morgenrot, Pumpbahn, Kurvenrausch im Schneefall, Canyonritt, Stufenwerk, Laternenwald und Neonkanal unter Flutlicht, Firnfeld über dem Nebelmeer, Fjordwind, Sonnengrat. Auf jeder Strecke gibt es auch das **Team** (drei Fahrer je Nation, Punkte aus den Läufen).

**Der Start** geht im Takt des Starters wie beim Skicross: drei Töne, beim vierten fällt das Gatter – der **Zug** an den Griffen –, danach **dreimal Paddeln** mit den Händen im Schnee und **zweimal Pumpen** über die ersten Wellen. Auf Einsteiger läuft alles nach dem Gatter von selbst.

**Die Fahrt**: Der Fahrer steht quer (regular oder goofy, wie im Big Air gewählt), tief in den Knien, das Brett in den Steilkurven auf der Kante. Wie beim Skicross gibt es Ringe für die Wellen (ein Tipp, dann drückt der Fahrer das Brett in jedes Wellental), den Vorsprung vor jeder Kante, das Überholen aus dem Windschatten und das Brett über die Ziellinie. Linie, Hocke und Bremse macht der Fahrer selbst; Stick und Trigger nur, wenn du willst. Ein bis vier Spieler gleichzeitig (geteilter Bildschirm), Training (zehnmal der Start), Zielfoto bei knappen Läufen.

| | |
|---|---|
| Start, Wellen, Vorsprung, Überholen, Ziel | Leertaste, wenn sich der Ring schließt |
| Linie, Hocke, Bremse (freiwillig) | Pfeile / Stick und Trigger |

Rekorde je Strecke: Bestzeit eines Laufs und bester Platz. `--sport 25 --hill N` (0 Kantenkamm … 11 Sonnengrat, 12 … 23 das Team).

## Aerials

Vor dem Sprung wählst du ihn grob aus (Stick oder Pfeile links/rechts durch eine kurze Liste, mit Salti, Schrauben und
Schwierigkeitsgrad DD), dann übernimmt der Anlauf: **er läuft von selbst**, der Trainer hat das Tempo für den Kicker
eingestellt (Einfach-, Doppel- oder Dreifach-Kicker, je nach Zahl der Salti höher und steiler). Drei Dinge entscheidest
du selbst, alle mit der Aktionstaste (**A**, Leertaste):

1. **Absprung**: ein Ring schließt sich an der Kante um die Taste – drücken, wenn er sich schließt („Perfekt!“, „Gut“,
   „Zu früh“, „Zu spät“); der Ring liegt auch auf dem Schnee an der Kante. Gedrückt halten, wenn der Sprung Schrauben hat.
2. **Schrauben**: solange du **hältst**, dreht der Springer seine Schrauben zur rechten Zeit mitten in ihrem Salto; ein
   Zähler zeigt, wie viele schon da sind, bei vollem Zähler „Loslassen!“. Wer früher loslässt, dreht weniger Schrauben
   (und bekommt deren DD).
3. **Landung**: ein zweiter Ring (auch auf dem Hang) zeigt, wann der Körper sich öffnet, die Ski parallel zum Hang –
   tippen, wenn er sich schließt. Zu früh geöffnet landest du unterdreht (auf den Spitzen), zu spät überdreht.

Der Salto, die Form (gestreckt, gehechtet, gehockt) und das Halten der Landung sind Sache des Springers. Auf **Einsteiger**
(Option „Hilfen“) drehen die Schrauben und die Landung von selbst, es bleibt der eine Tipp am Absprung. Fünf Richter
geben Luft (0–2, 20 %), Form (0–5, 50 %) und Landung (0–3, 30 %); die höchste und die niedrigste Note fallen weg, die
Summe der mittleren drei mal DD ergibt die Punkte. Gewertet wird der Sprung, der wirklich geflogen wurde.

| Sprung | Code | DD | Kicker |
|---|---|---|---|
| Back Lay / Back Full / Back Double Full | bL / bF / bdF | 2,050 / 2,300 / 2,900 | einfach |
| Lay-Tuck / Lay-Full / Full-Full / Full-Double Full | bLT / bLF / bFF / bFdF | 2,600 / 2,900 / 3,150 / 3,525 | doppelt |
| Lay-Tuck-Full / Lay-Full-Full / Full-Full-Full / Full-Double Full-Full | bLTF / bLFF / bFFF / bFdFF | 3,500 / 3,800 / 4,050 / 4,425 | dreifach |

Die DD stammen aus der offiziellen FIS-Tabelle („Aerial Jump Code and Degree of Difficulty Chart“, 23.06.2023). Die
Werte gelten für die Männer; bei den Frauen sind die Dreifach-Sprünge höher bewertet (bLTF 3,710, bLFF 4,028,
bFFF 4,293, bFdFF 4,690), und das Spiel nimmt für Athletinnen diese Spalte.

Ablauf wie bei Olympia: Qualifikation mit zwei Sprüngen (der bessere zählt), die besten zwölf ins Finale 1, die besten
sechs ins Finale 2; die Punkte beginnen in jeder Runde neu. Zu zweit springen die Spieler abwechselnd. **Y**/C wechselt
die Kamera in der Luft. Erste Schritte (30–60 s) erklären Ringe und Zähler; sie werden beim ersten Start angeboten.

Vierzehn Orte in Orten des Ortspools (die Ortswahl hat die Spalte Ort), jeder mit eigenem Anlaufgefälle, Landehang,
Kickergröße, Licht und Tribünen; die ersten drei sind die alten:

| Ort | Ortspool | Charakter |
|---|---|---|
| Lichterberg | Almrausch, AUT | Nachtspringen unter Flutlicht, 37° |
| Sonnwendhang | Cima Rosada, ITA | Abendsonne, 37° |
| Kristallkogel | Silberjoch, AUT | Pulverschnee und blauer Himmel, 37° |
| Parkterrasse | Lakefront City, USA | Schanze im Stadtpark, Hochhäuser hinter den Bäumen, 35° |
| Flutlichtwiese | Havrelund, SWE | Nachtspringen am Waldrand, 38°, große Kicker |
| Fjordkante | Ytterhavn, NOR | langer Landehang über dem Fjord, 36° |
| Eisgrat | Gletschertal, SUI | hochalpin auf 2150 m, steil (39°) und kurz |
| Nordlichthang | Kaamosvaara, FIN | Morgenrot über den Fjells, kleine Tribüne |
| Tempelhang | Hoshigaoka, JPN | Nachtspringen zwischen Tempeldächern |
| Adlerhorst | Eagle Ridge, CAN | große Kicker in den Rockies, 38° |
| Kupferkessel | Cedar Flats, USA | Wolkenschatten auf 2400 m |
| Tannengrund | Les Sapins, FRA | Nebel, sanfter, langer Landehang (34°) |
| Mesahang | Mesa Alta, USA | dünne Luft, Tafelberge am Horizont |
| Talwiese | Grünau, GER | Schneetreiben über dem Talstädtchen |

Der Anlauf fällt mit 23–26° gut 25 m; der Kampfrichterturm steht seitlich am Landehang, die Tribünen am Auslauf.
Flugzeit 3,0 s (einfach) bis 3,5 s (dreifach). Rekord: die meisten Punkte eines Sprungs je Ort
(`record:aerials:Lichterberg:points`).

## Buckelpiste

Die Buckel kommen im Takt, etwa drei in der Sekunde. **Alle zwei Buckel schließt sich ein Ring** um die Aktionstaste
(**A**, Leertaste); wer ihn im Takt tippt („Perfekt!“, „Gut“), dessen Knie gehen am ansteigenden Buckel hoch und strecken
sich in der Mulde – die Hüfte bleibt ruhig, die Beine arbeiten allein. Wer den Ring verpasst, kommt aus dem Takt, der Buckel
wirft ihn hoch, die Schwungnoten sinken. Jeder Tipp im Takt gibt etwas Tempo (die Zeitpunkte kommen aus der Uhr). Die Linie
fährt der Skifahrer selbst; der Stick wird nicht gebraucht. Auf **Einsteiger** (Option „Hilfen“) laufen die Knie von selbst.

Vor dem Lauf wählst du das **Sprungpaar** für die beiden Schanzen (Pfeile links/rechts, sechs Paare von Twister + Spread
Eagle bis Cork 720 + Back Full, mit DD). An jeder Schanze: ein Ring an der Kante für den **Absprung** (je genauer, desto
mehr Luft), der Trick läuft dann von selbst, und ein zweiter Ring in der Luft für die **Landung** (tippen, wenn er sich
schließt; ein Tipp kurz nach dem Aufsetzen zählt halb). Ein Trick braucht seine Zeit in der Luft: schwacher Absprung, und
der Rest der Drehung fehlt – mehr als 60° ist ein Sturz.

| Trick | DD |
|---|---|
| Twister / Spread Eagle / Iron Cross | 0,38 / 0,40 / 0,45 |
| 360 / Back Tuck | 0,50 / 0,53 |
| Back Full / Cork 720 | 0,73 / 0,88 |

Gewertet wie im Weltcup: fünf Richter für die Schwünge (60 %; Takt, ruhiger Oberkörper, Linie, Fehler), zwei für die
Sprünge (20 %; Note mal DD), dazu die Zeit gegen die Richtzeit (20 %; 16 Punkte bei der Richtzeit, 1,5 je Sekunde).
Ablauf: Qualifikation, Finale 1 (20), Finale 2 (12), Finale 3 (6). Zu zweit fahren die Spieler abwechselnd. **Y**/C
schaltet auf das lange Fernsehobjektiv von unten. Die Kamera weitet sich leicht mit dem Tempo und rüttelt bei Buckeln und
Landungen. Erste Schritte erklären den Takt-Ring und die Sprung-Ringe.

Fünfzehn Pisten in Orten des Ortspools (die Ortswahl hat die Spalte Ort); die ersten drei sind die alten:

| Piste | Ortspool | Länge | Neigung | Buckelabstand | Computer | Charakter |
|---|---|---|---|---|---|---|
| Buckelwand | Torre Pallida, ITA | 250 m | 28° | 3,5 m | 25,1 s | der Klassiker in der Sonne |
| Mondbuckel | Skogsvik, SWE | 235 m | 28,5° | 3,5 m | 23,6 s | Nachtrennen unter Flutlicht |
| Gamskar | Almrausch, AUT | 270 m | 27° | 3,5 m | 27,0 s | lang, im Schneetreiben |
| Birkenrinne | Koivuranta, FIN | 240 m | 26° | 3,2 m | 24,1 s | weiche Wellen im Morgenrot |
| Hexenkessel | Bukový Hřeben, CZE | 228 m | 29,5° | 3,0 m | 22,9 s | steil und eng, im Schneefall |
| Gletscherbuckel | Gletschertal, SUI | 262 m | 27,5° | 3,8 m | 26,2 s | weite Wellen unter Gletschern |
| Schneeeulenpiste | Vaarakero, SWE | 250 m | 25,5° | 3,6 m | 25,1 s | Nachtlauf in Lappland |
| Tempelwand | Yukigamine, JPN | 245 m | 28° | 3,4 m | 24,6 s | Pagoden am Hang, klare Luft |
| Felsensattel | Skální Sedlo, CZE | 255 m | 30° | 4,0 m | 25,6 s | lange Wellen, harter Fels |
| Zedernhang | Cedar Flats, USA | 270 m | 26,5° | 3,9 m | 27,0 s | Sonne und Wolken auf 2400 m |
| Küstennebel | Hemlock Inlet, USA | 235 m | 27° | 3,3 m | 23,6 s | Nebel über dem Regenwald |
| Sternenwand | Hoshigaoka, JPN | 230 m | 29° | 3,1 m | 23,1 s | Flutlicht über den Tempeldächern |
| Stadtbuckel | Metropol Nord, GER | 220 m | 25° | 3,6 m | 22,2 s | kurze Piste zwischen Hochhäusern |
| Rosenwand | Cima Rosada, ITA | 258 m | 28,5° | 3,5 m | 25,9 s | Abendglut auf rosa Fels |
| Weitblick | Mesa Alta, USA | 275 m | 24,5° | 4,2 m | 27,5 s | lang und flach, dünne Luft |

Die Buckel stehen in versetzten Reihen; die Schanzen liegen nach etwa einem Viertel und drei Vierteln. „Computer“ ist der
Lauf des Computerfahrers auf „Profi“ (Cork 720 oben, Back Full unten, um 91 Punkte); das Feld liegt je nach
Schwierigkeit darunter. Rekorde: die meisten Punkte und die schnellste Zeit je Piste (`record:moguls:Buckelwand:points`, `:time`).

## Bob

Zwei Läufe im Zweierbob auf vierzehn Bahnen, jede in einem Ort des Ortspools: sein Panorama, am Start und am Ziel ein
Dorf mit Hotels und Liften auf einer Ebene neben dem Eiskanal, Wald mit Baumgrenze, Schneefarbe und Licht; in der
Ortswahl steht eine Spalte Ort und Nation. Die ersten sechs sind die alten (Wolfsschlucht, Kristallbahn, Nordkehre,
Teufelskehren, Sonnenbahn, Mitternachtsbahn – Namen, Verlauf und Rekorde unverändert, sie haben nur einen Ort
bekommen), dazu acht neue:

| Bahn | Ort | Länge | Eigenart |
|---|---|---|---|
| Adlerkreisel | Eagle Ridge, CAN | 1,6 km | der große Kreisel (231°) mit der Gegenkurve gleich danach · Sonne |
| Nebelrinne | Campo Nebbia, ITA | 1,3 km | Natureisbahn: weite, sanfte Kurven, niedrige Wände, langsamer · Nebel im Tal |
| Tannenzwinge | Les Sapins, FRA | 1,2 km | kurz und technisch, 17 enge Kurven · wechselhaft |
| Polarbogen | Vaarakero, SWE | 1,8 km | lange, schnelle Bögen · Flutlicht in der Lappland-Nacht |
| Zedernschlucht | Yukigamine, JPN | 1,5 km | Wechselkurven und zwei Haarnadeln · Schneefall |
| Lichtermeer | Metropol Nord, GER | 1,3 km | zwischen Hochhäusern und Fernsehturm · Flutlicht, Natriumlampen |
| Mesaschuss | Mesa Alta, USA | 1,8 km | dünne Luft auf 2600 m (weniger Luftwiderstand), weite Kurven, sehr schnell · Sonnenaufgang |
| Fjordglut | Ytterhavn, NOR | 1,7 km | gleichmäßige Kurven bis zum Wasser · Abendglut |

**Steuerung – ein Tipp, kein Stick-Winkel.** Am Start schiebt die Mannschaft im Laufschritt-Takt an: um das Tastensymbol
schließt sich ein Ring, **A** tippen, wenn er zu ist („Perfekt!“, „Gut“, „Zu früh“, „Zu spät“; die Fenster hängen an
der Schwierigkeit, 0,10 / 0,08 / 0,05 s perfekt). Ein Tipp pro Schritt, nicht schneller – wer zu früh drückt, verschenkt
den Schritt; der Ring schließt sich mit dem Tempo schneller. Nach 50 m springen Pilot und Bremser von selbst hinein.
In der Fahrt lenkt der Pilot und dämpft das Schaukeln selbst; du gibst den Moment: vor jeder Kurve schließt sich wieder
ein Ring (ein Pfeil zeigt die Kurvenseite, dicht aufeinanderfolgende Kurven teilen sich einen Ring), **A** tippen, wenn
er zu ist. Je genauer, desto ruhiger die Linie; ohne Tipp schaukelt der Bob, schleift in der Kurve und verliert Zeit (wer
nach dem Start nichts tut, ist 20–30 % langsamer). Der Stick und die Lenkseile (Trigger) lenken zusätzlich, nötig sind sie nie. Auf Einsteiger
(Option **Hilfen**) hält der Pilot die Linie ohne Tipp etwas besser und der Bob kippt nicht über die Kante; auf Normal
fängt ihn der Pilot an der Kante noch ab, aber ein schlecht gesetzter Moment kostet Zeit.

Wie echte Bahnen: die engen Kurven oben, wo der Bob noch langsam ist, weite Kurven und längere Geraden weiter unten,
höchstens etwa 4,7 g. Bestzeiten und Geister der kürzeren Bahnen und Pisten von Version 0.1 werden getrennt geführt.
**Erste Schritte** (im Menü des Bobs, beim ersten Start gefragt) führen durch Start, Einsteigen und die ersten Kurven;
das Spiel läuft dabei langsam, bis du getippt hast.

**Tempogefühl** (Grafikstufe hoch, mittel, niedrig – auf niedrig aus): die Kamera liegt tief und dicht hinter dem Bob,
das Sichtfeld öffnet sich mit dem Tempo und neigt sich mit dem Bob die Wand hinauf, der Bildrand wird ab etwa 45 km/h
unscharf, Kratzer im Eis ziehen am Kanal vorbei, jede Kurve und jede Wand gibt der Kamera einen Stoß; Wind und
Kufengeräusch folgen dem Tempo und werden in der Kurve lauter. Das Gamepad rüttelt bei den Anschubschritten (kräftiger
im Takt), beim Einsteigen, in der Kurve (mit der Last), an der Wand, beim Sturz und im Ziel – nie in der Vorführung (`--demo`).

### Monobob

In der Ortswahl des Bobs folgen nach den Bahnen dieselben Bahnen als **Monobob**: ein Pilot schiebt allein an (der Anschub bringt weniger, der Schlitten ist leichter) und lenkt wie im Zweierbob. Eigene Rekorde je Bahn, Ghost, zwei Läufe. `--sport 2 --hill 14 … 27`.

## Skeleton

Dieselben vierzehn Bahnen, bäuchlings und mit dem Kopf voran auf dem Schlitten: allein anlaufen (im Takt – der Ring
schließt sich um die Taste), aufspringen, dann vor jeder Kurve tippen, wenn sich der Ring schließt; der Fahrer lenkt mit
Schultern und Knien selbst. Das Skeleton kippt nicht, Bandenkontakt kostet Zeit. Etwas langsamer als der Bob (Computer
etwa 0:52–1:07), die Kamera liegt knapp über dem Eis. Erste Schritte, Tempogefühl und Rütteln wie beim Bob.

## Rodeln

Auf denselben Bahnen wie Bob und Skeleton, mit den Füßen voran auf dem Rücken. Am Start sitzt du auf dem Schlitten
und paddelst mit den Händen auf dem Eis – im Takt (**A** tippen, wenn sich der Ring schließt), nicht hämmern; nach etwa
16 m legst du dich zurück. Gelenkt wird wie beim Skeleton: vor jeder Kurve der Tipp im Ring, Bandenkontakt kostet Zeit,
kippen kann der Schlitten nicht. Flach und mit den Füßen voran ist der Rodler der schnellste der drei (Computer etwa
51–65 s, Spitze 125–157 km/h). Zwei Läufe, eigene Bestzeiten und Geister, Erste Schritte wie beim Bob.

### Doppelsitzer

In der Ortswahl des Rodelns folgen nach den Bahnen die **Doppelsitzer**: zwei Rodler auf einem Schlitten, am Start sitzend hintereinander, beide ziehen ab und paddeln im Takt; dann liegt der obere auf dem unteren, der untere lenkt. Die Gegner sind Paare („Berger / Lindner“), das Podest zeigt Teams zu zweit. `--sport 9 --hill 14 … 27`.

## Biathlon

Ein Super-Sprint: drei Runden zu etwa 750 m, dazwischen liegend und stehend je fünf Schuss. Gelaufen wird im
Skating-Rhythmus: **links und rechts abwechselnd, wenn sich der Ring um das Tastensymbol schließt** („Perfekt!“, „Gut“,
„Zu früh“, „Zu spät“; die Leiste unten zeigt dasselbe Fenster; dieselbe Seite zweimal heißt Stolpern, zu früh verpufft die
Kraft). Bergauf wird der Takt kürzer, und der Puls steigt – über 188 wird es sauer, bis er wieder unter 170 ist.
Hocke (Stick zurück) bergab ist freiwillig; auf Einsteiger („Hilfen“) geht der Läufer von selbst in die Hocke und das Spiel
wählt die Seite jedes Stoßes, du gibst nur den Takt.

**Scharfe Abfahrtskurven:** In der Hocke trägt eine Kurve nur begrenzt (Einsteiger 4,6 m/s², Normal 3,8, Profi 3,5). Wer zu
schnell in der Hocke hineinfährt, stürzt: seitlich auf die Hüfte, rutscht aus, steht auf und läuft weiter (gut drei
Sekunden). Kommt eine solche Kurve, blinkt „Scharfe Kurve – aufrichten!“. Aufrecht nimmt der Läufer sie mit Schrittwechseln
und bremst nur so viel wie nötig. Etwa die Hälfte der Strecken hat solche Kurven (Nebelwiese, Buchenkamm, Stadtschleife
die meisten), die andere Hälfte keine. Die Computerläufer und die Einsteiger-Hocke richten sich vorher selbst auf. Das gilt
auch für die Nordische Kombination.

Am Schießstand gibt es eine Aufgabe: **schießen, wenn sich der Ring schließt**. Das Fadenkreuz schwankt mit dem Puls und
schwillt und ebbt mit dem Atem ab; im ruhigen Moment, an dem sich der Ring schließt, steht es fast still. Auf **Einsteiger**
legt das Spiel das Fadenkreuz selbst auf die Scheibe und hält die Luft an; auf **Normal** setzt es das Kreuz nahe der Scheibe
an (der Stick darf nachführen, muss aber nicht) und du hältst die zweite Taste (**X**, Shift), um die Luft anzuhalten; auf
**Profi** zielst du mit dem Stick selbst. Jeder Fehlschuss bedeutet eine Strafrunde von 75 m.

Zwölf neue Stadien liegen in Orten des Ortspools (Panorama, Dorf, Wald, Licht, Schneefarbe, Höhe passen zum Ort), jedes mit
eigener Rundenlänge, eigenem Umriss der Loipe, eigenen Anstiegen und eigenem Wetter; die ersten drei bleiben, wie sie
waren:

| Ort | Charakter |
|---|---|
| Hochmoor | sanfte Wellen, Wintersonne |
| Fichtental | lange Anstiege, unter Flutlicht |
| Gamsalm | steil und kurvig, im Schneetreiben |
| Polarmorgen (Kaamosvaara, FIN) | fast eben, weit, Morgenrot |
| Sternenhain (Havrelund, SWE) | lange Anstiege, Flutlicht unter Polarlicht |
| Gipfelrunde (Silberjoch, AUT) | steil und hart, Wintersonne |
| Nebelwiese (Campo Nebbia, ITA) | lange Anstiege, im Nebel |
| Fjordkante (Ytterhavn, NOR) | kompakt, Abendlicht am Fjord |
| Granitpass (Skalna Hala, POL) | steil und hart, wechselhaft |
| Zederhöhe (Cedar Flats, USA) | lange Anstiege in dünner Luft |
| Schneeglocke (Yukigamine, JPN) | kompakt, im Schneetreiben |
| Stadtschleife (Metropol Nord, GER) | fast eben, Flutlicht zwischen Hochhäusern |
| Hochmesa (Mesa Alta, USA) | sanfte Wellen auf der Hochebene |
| Buchenkamm (Bukový Hřeben, CZE) | lange Anstiege, Abendlicht |
| Regenwaldrunde (Hemlock Inlet, USA) | sanfte Wellen, Morgenrot |

Ein sauberes Rennen des Computerläufers dauert gut fünfeinhalb Minuten.

### Mixed-Staffel

Auf drei der Loipen (Hochmoor, Stadtschleife, Zederhöhe) gibt es die **Mixed-Staffel**: vier Etappen (zwei Frauen, dann zwei
Männer) zu je zwei Runden mit liegendem und stehendem Schießen. Im Biathlon-Menü stehen sie hinter den Stadien. Am Start
wählst du mit **links/rechts**, welche Etappe du läufst: die Schlussetappe (der Vorgabewert, etwa fünf Minuten), eine der
anderen oder **alle vier** (etwa 20 Minuten; nur dann zählt die Bestzeit). Die übrigen Etappen läuft deine Mannschaft im
Tempo der Feldmitte. Beim Schießen hat jede Scheibenreihe **drei Reserve-Patronen**, einzeln geladen (etwas länger); die
Etappe endet, wenn alle fünf Scheiben fallen oder acht Patronen verschossen sind, für jede stehende Scheibe gibt es eine
Strafrunde. Am Ende jeder Etappe außer der letzten kommt die **Wechselzone**: ein Ring schließt sich um die Aktionstaste, wenn
der Läufer die Linie erreicht; im Ring ist der Wechsel sauber, zu früh kostet ein Stolpern, nicht getippt einen Moment an der
Linie. Gegner sind Mannschaften der Nationen.

## Langlauf-Sprint

Eine Schleife von 1,2 bis 1,8 km im Stadion: die **Qualifikation** fährt jeder allein gegen die Uhr, die besten 24 von 30
kommen ins **Viertelfinale** (vier Läufe zu sechst), die ersten drei jedes Laufs ins **Halbfinale** (zwei Läufe), von dort
die ersten drei ins **Finale**. Die Platzierung entscheidet über die Setzung: Die Läufe sind im Schlangenmuster verteilt.
Gelaufen wird wie im Biathlon im Takt des Rings (links und rechts im Wechsel). Dazu:

- **Windschatten**: direkt hinter einem Läufer ist der Luftwiderstand um etwa 30 % kleiner; die Anzeige unten links sagt
  „Windschatten“. Du darfst dort bleiben, solange du willst.
- **Überholen per Tipp, ohne Stick**: sitzt du im Windschatten, schließt sich alle 2,4 s ein Ring um die Aktionstaste. Ein
  Tipp im Ring schleudert dich zur freien Seite am Läufer vorbei („Perfekt!“ mit viel, „Gut“ mit weniger Schwung); ein Tipp
  daneben ist ein Stolpern, kein Tipp lässt dich hinten. Ein Tipp setzt den Ring zurück, Hämmern bringt nichts. Klebst du
  dabei weniger als einen Meter hinter ihm, verhaken sich die Ski: **Sturz**, gut drei Sekunden, die anderen fahren außen
  herum.
- **Ausfallschritt im Ziel**: in den letzten 16 m schließt sich ein Ring; ein Tipp darin wirft den Stiefel vor und gewinnt
  Hundertstel (perfekt 0,07 s, gut 0,035 s). Auf Einsteiger („Hilfen“) macht das Spiel ihn, etwas schwächer.
- **Zielfoto** bei einem Abstand unter 0,10 s zwischen zwei der ersten vier (Zeitlupe an der Linie und das Linienscan-Bild).

Vierzehn Strecken, alle in Orten des Ortspools mit eigenem Umriss, eigener Länge, eigenem Anstieg und eigenem Wetter:
Birkenschleife (1,40 km, Koivuranta, Morgenrot), Lichtermeile (1,25 km, Metropol Nord, Flutlicht), Fichtenwand (1,55 km,
Skogsvik, Schneefall), Eisbachrunde (1,50 km, Eisenbach), Dolomitenkehre (1,60 km, Torre Pallida, 29 m Anstieg),
Zwergkiefer (1,45 km, Skalní Sedlo), Nordlichtlauf (1,70 km, Vaarakero, Flutlicht), Sonnenhang (1,35 km, Val Marmotte),
Zedernschleife (1,80 km, Eagle Ridge), Pagodenpfad (1,30 km, Kasumidake, Nebel), Seeufer (1,65 km, Havrelund, Abendlicht),
Steppenwind (1,75 km, Basin Crest), Hafenkante (1,20 km, Ytterhavn) und Moorpfad (1,50 km, Grünau, Schneefall). Die Bestzeit
jeder Strecke ist die der Qualifikation. Die Computerläufer fahren in den Läufen des Spielers wirklich mit (Takt, Windschatten,
Überholen), die anderen Läufe entscheidet die Zeit. Zu zweit wird abwechselnd gefahren. **Erste Schritte** (der Takt, der
Windschatten, ein Überholen, der Ausfallschritt) fahren die letzten 420 m eines Laufs gegen fünf etwas langsamere Läufer.
In Spielen, Saison, Karriere und Tagesaufgabe läuft der Sprint in der **Kurzform**: Prolog und Finale (die besten Spieler aus den ersten Zwölf des Prologs starten im Finale der Sechs); im Winterabend ein Lauf der Sechs.

### Teamsprint

Nach den Sprint-Strecken folgen dieselben Strecken als **Teamsprint**: sechs Teams zu zweit, sechs Teilstrecken im Wechsel über den Stadionabschnitt der Runde. Jedes Team startet seine Teilstrecke mit seinem Rückstand auf das führende (Verfolgung); am Ziel schließt sich der Ring zur **Übergabe** – sauber getroffen spart sie bis zu vier Zehntel. Allein läufst du die Teilstrecken 1, 3 und 5, dein Partner (der Computer) die anderen; zu zweit wechseln sich die Spieler ab. Rekord je Strecke: die Zeit des Teams. `--sport 21 --hill N` (N ab der Zahl der Strecken).

## Snowboard Big Air

Ein großer Kicker, drei Läufe, ein Trick je Lauf. Vierzehn Anlagen, alle in einem Ort des Ortspools: fünf **Gerüstrampen in Städten bei Nacht** (Stadionring im Flutlicht, Hochhausschlucht mit Leuchtreklame, Hafenkante mit Kränen und Containern, Kuppelplatz, Gleisfeld) und neun **Kicker am Berg** (Gipfelkante, Rosenspitz, Moosbuckel, Adlerkamm, Nebelgrat, Polarhang, Kupferpass, Sternhügel, Hochmesa) bei Sonne, Abendrot, Schneefall, Nebel und Morgenrot. Rampe, Lippe, Spalt und Landehang sind je Anlage anders (Tempo an der Kante 20,5–23,5 m/s, Flug rund drei bis vier Sekunden).

**Der Fahrer** steht quer auf dem Brett (regular oder goofy), in weiter Jacke und Hose, mit Helm und Brille; vier Brettgrafiken, keine Marken. Grabs und Drehungen sind von nah (`--closeup`) gut zu sehen.

**Vor dem Lauf** wählst du den Trick grob: Richtung (links/rechts herum), Drall (180° bis 1440°), Art (Drehung, Cork, Salto) und Griff (Melon, Indy, Stalefish, Tail, Nose, Method). Der Bildschirm sagt „sicher“ oder „riskant“. Danach:

1. **Absprung**: unten schließt sich ein Ring um die Aktionstaste. Drücken, wenn er sich schließt (Perfekt!/Gut/Zu früh/Zu spät), und **halten**: das Brett dreht.
2. **Drehung**: solange die Taste gedrückt ist, dreht das Brett, und es wird langsamer, je näher es dem Ziel kommt (auf Einsteiger am meisten). Der Zähler zeigt, wie weit es dreht, wenn du jetzt loslässt: loslassen, wenn er das Ziel zeigt. Landet das Brett zwischen zwei halben Drehungen schief, zählt die nächste.
3. **Griff**: zweite Taste halten, eine Weile, aber vor der Landung wieder los.
4. **Landung**: ein zweiter Ring, Aktionstaste tippen.

Fünf Richter geben Punkte (Schwierigkeit 40, Ausführung 30, Höhe 20, Stil 10); der höchste und der niedrigste fallen weg. Quali mit zwanzig, Finale mit zwölf; von den **drei Läufen zählen die zwei besten in verschiedenen Richtungen** (das Menü schlägt für den zweiten die andere Richtung vor).

Auf **Einsteiger** (Option „Hilfen“) beginnt das Menü mit einem sicheren Trick, das Spiel lässt die Drehung am Ziel los, landet für dich und greift selbst. Erste Schritte im Menü der Sportart; ein Spieler oder zwei (nacheinander), im Demo spielt der Computer.

| | |
|---|---|
| Trick wählen | ←/→ Richtung, ↑/↓ Drall, Kamera-Taste Art, Shift Griff; Leertaste: los |
| Absprung und Drehung | Leertaste am Ring drücken und halten, am Ziel loslassen |
| Griff | Shift halten |
| Landung | Leertaste am zweiten Ring |

Rekorde je Anlage: der beste Lauf. `--sport 22 --hill N` (0 Stadionring … 13 Hochmesa).

## Snowboard Halfpipe

Eine Superpipe mit Wänden von 5,6 bis 6,9 m in vierzehn Orten des Ortspools: Tag, Nacht, Schneefall, Abendrot, Nebel und Morgenrot, 150 bis 185 m lang, fünf oder sechs Tricks je Lauf (Silberrinne, Mondrinne, Flockenrinne, Abendrinne, Polarrinne, Adlerpipe, Zedernrinne, Gezeitenpipe, Nebelrinne, Yukirinne, Tafelpipe, Lichterrinne, Fjordpipe, Buchenrinne). Stände und Fans an beiden Rändern, Richterturm, Flutlicht.

**Vor dem Lauf** planst du die Tricks: je Platz Drall (0° bis 1080°), Richtung und Griff. Im Lauf fährt das Brett die Wände von selbst hinauf und hinunter; du hast zwei Aufgaben im Takt:

1. **Pumpen**: unten schließt sich ein Ring, die Aktionstaste tippen. Ein perfektes Pumpen gibt der nächsten Wand deutlich mehr Höhe.
2. **Absprung**: am Rand schließt sich der zweite Ring: Aktionstaste drücken und halten, das Brett dreht; am Ziel des Zählers loslassen, mit der zweiten Taste greifen. Die Landung entscheidet allein der Drehwinkel; ein Sturz beendet den Lauf.

Fünf Richter werten den ganzen Lauf: Höhe, Schwierigkeit, Ausführung und Vielfalt (Richtungen, Griffe, Drall); der höchste und der niedrigste fallen weg. Quali mit zwei Läufen, Finale mit drei Läufen, der beste Lauf zählt. Auf Einsteiger pumpt das Spiel notfalls selbst, lässt die Drehung los, landet und greift für dich.

| | |
|---|---|
| Plan | ←/→ Platz, ↑/↓ Drall, Kamera-Taste Richtung, Shift Griff; Leertaste: los |
| Pumpen | Leertaste, wenn sich der Ring unten schließt |
| Absprung, Drehung | Leertaste am Ring am Rand drücken und halten, am Ziel loslassen |
| Griff | Shift halten |

`--sport 23 --hill N` (0 Silberrinne … 13 Buchenrinne).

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

## Skibergsteigen

Der Sprint, seit 2026 olympisch: gut 75 Höhenmeter in einem Lauf von etwas über drei Minuten. Vom Start im Stadion
geht es mit Fellen unter den Ski den Hang hinauf – erst eine gerade Spur, dann Spitzkehren im Zickzack über die Flanke.
Im **Wechsel 1** kommen die Ski auf den Rucksack, zu Fuß geht es die in den Schnee getretenen Stufen des Bootpacks
hinauf, im **Wechsel 2** wieder in die Bindung, ein kurzer Anstieg über den Rücken, im **Wechsel 3** werden die Felle
abgerissen, und die Abfahrt führt durch Tore und über einen Kicker zurück ins Stadion.

Im Aufstieg zählt der **Takt**: Jeder Schritt (links und rechts im Wechsel) schiebt einen Ski vor. Der nächste muss
warten, bis der Ski ausgeglitten ist (die Leiste ist bis dahin rot; zu früh rutscht das Fell durch). Danach gilt: je
früher, desto schneller – und desto höher der Puls. Über 186 beginnt die **rote Zone**: Die Beine werden sauer, die
Schritte kürzer und langsamer, und das bleibt lange. Am Bootpack wird der Takt mit der Steilheit langsamer. Hämmern
bringt nichts, ein gleichmäßiger Rhythmus knapp unter der roten Zone alles.

**Spitzkehren** und **Wechsel** sind einfach: nur die Aktionstaste, und nur so oft, wie ein Ring da ist. Eine Spitzkehre
hat **einen** Ring (der Rest – Ski umsetzen, nachziehen – läuft von selbst), jeder Wechsel **zwei** (Wechsel 1: Ski lösen,
dann auf den Rucksack; Wechsel 2: Ski vom Rucksack, dann die Stiefel hinein; Wechsel 3: Felle ab, dann verstauen und die
Schuhe zu). Getippt wird, wenn sich der Ring um die Scheibe schließt (sein letzter Rest ist grün). Zu früh oder eine andere
Taste ist ein Patzer: Er kostet knapp eine Sekunde, und der Schritt kommt noch einmal. Übersprungen wird nichts. In der
Abfahrt stürzt, wer schnell (über 40 km/h) quer in den Tiefschnee am Pistenrand lenkt oder nach dem Kicker mit verdrehten
Ski landet; auf neutralem Stick fährt der Läufer sauber. Auf
**Einsteiger** tippt das Spiel die Spitzkehren und Wechsel von selbst (Option „Hilfen“); in der Abfahrt fährt der Läufer
bei neutralem Stick die Tore und die Hocke selbst, der Stick lenkt, wenn du willst. Ein Wechsel ganz ohne Fehler heißt
„Perfekter Wechsel!“. Zwölf Strecken in je einem eigenen Ort des Pools, vom Stadtsprint (kurz, viel Publikum) über lange
Fellanstiege (Langer Atem), Bootpack über den Grat (Gipfelgrat), steile Abfahrten (Steilkante) bis zum Rennen mit
Stirnlampen (Nächtlicher Jäger).

Das Gamepad tickt leicht, sobald der Ski ausgeglitten ist und der nächste Schritt kommen darf.

Ausgetragen wird wie im Weltcup: Die **Qualifikation** fährt jeder allein gegen die Uhr, die besten 30 von 36 kommen
ins **Viertelfinale** (fünf Läufe zu sechst), die ersten zwei jedes Laufs und die zwei schnellsten der übrigen
(**Lucky Loser**) ins **Halbfinale** (zwei Läufe), von dort ebenso sechs ins **Finale**. In den Läufen starten alle
sechs gleichzeitig; in den Spitzkehren gibt es nur eine Spur, überholt wird auf der breiten Startgeraden, am Bootpack
(zwei Stufenreihen), am Rücken, in den Wechseln und in der Abfahrt. Ein verpasstes Tor kostet 5 Sekunden. Die
Computerläufer haben je nach Schwierigkeit ihre Taktik: Die guten sprinten in die Spitzkehren, halten den Puls knapp
unter der roten Zone und geben am Rücken alles; auf **Einsteiger** gehen manche zu schnell an und werden oben sauer,
patzen öfter in den Wechseln und fahren unsauberer.

Zu zweit wird abwechselnd gefahren: jeder seine Qualifikation, und die Setzung verteilt die beiden auf verschiedene
Läufe. Kommen beide ins Finale, wird es zweimal gefahren – Spieler 2 gegen die aufgezeichnete Fahrt von Spieler 1
und den anderen.

| Strecke | Charakter |
|---|---|
| Kreuzjoch | Stadionkurs im Skigebiet neben dem Sessellift, Wintersonne, 74 Hm, drei Spitzkehren |
| Lärchenhang | Nachtsprint unter Flutlicht, 76 Hm, vier enge Spitzkehren |
| Firnkessel | hochalpin, steiler Bootpack mit 19 Hm, Abendsonne, 79 Hm, drei Spitzkehren |

Die Besten brauchen je nach Strecke und Schwierigkeit 3:04 bis 3:25. Die Bestzeit jeder Strecke wird gespeichert.

## Curling

Gegen den Computer oder zu zweit; die Zahl der Ends (2, 4, 6 oder 8) wählst du im Menü, bei Gleichstand gibt es ein
Zusatzend. Vier Steine pro Team und End. Jeder Stein hat **drei klare Aufgaben**, jede mit einer eigenen Eingabe:

1. **Schuss wählen** – der Skip am anderen Ende schlägt dir Schüsse vor (ins Haus, ein Guard davor, ein Stein
   rausschlagen; auf Profi mehr). **Pfeil links/rechts** (Stick links/rechts) wählt einen, der Skip hält seinen Besen
   dorthin und zeigt mit dem Arm den Drall (**hoch/runter** wechselt ihn: im Uhrzeigersinn curlt der Stein nach rechts,
   sonst nach links, umso stärker, je langsamer er wird). Ein feiner Stickwinkel ist nie nötig. **A** bestätigt.
2. **Gewicht** – die Nadel läuft die Skala hoch (zu kurz, Guard, Haus, zu weit, Takeout); die Marke des gewählten
   Schusses sitzt darauf, und ein **Ring schließt sich um die Taste**, wenn die Nadel sie erreicht. **A antippen**, wenn er
   sich schließt: „Perfekt!“ bedeutet genau das Gewicht der Marke, „Gut“ fast, „Zu früh“ ist zu leicht, „Zu spät“ zu hart.
   Dann gleitet der Werfer mit dem Stein aus dem Hack.
3. **Wischen** – solange der Stein läuft, ruft der Skip „Wischen!“, wenn er zu kurz zu werden droht, und „Stopp!“, wenn es
   reicht: **A gehalten**, solange er „Wischen!“ ruft; der Stein läuft weiter und curlt weniger. Auf **Einsteiger** (Option
   *Hilfen*) wischen die Kehrer auf Zuruf von selbst. Nie hämmern: halten, loslassen, fertig.

Punkte gibt es für die Steine, die näher am Button liegen als der beste des Gegners. Steine, die die Hog Line nicht
überqueren, die Seitenbande berühren oder hinter der Back Line landen, sind raus. Den letzten Stein des ersten Ends (den
„Hammer“) lost eine Münze aus; danach bekommt ihn das Team ohne Punkte, nach einem leeren End bleibt er.

Das Team spielt wie beim echten Curling: Der Werfer setzt sich in den Hack, zieht den Stein kurz zurück, stößt sich ab
und gleitet lang und tief auf dem Gleitfuß, das hintere Bein gestreckt, den Besen als Stütze in der freien Hand; kurz
vor der Hog Line dreht er den Griff (In-Turn von zehn, Out-Turn von zwei Uhr auf zwölf) und lässt los. Die zwei Wischer
laufen seitlich mit dem Stein, tief über den Besen gebeugt, und schrubben vor dem Laufring, solange **A gehalten**
wird; sonst halten sie die Besen über dem Eis und gehen mit. Im Haus übernimmt der Skip: Er zeigt vor dem Wurf mit dem
Besen das Ziel und mit dem Arm den Drall, ruft „Wischen!“, „Hart!“ oder „Stopp!“ und wischt hinter der T-Linie selbst.
Nach dem Stein jubeln oder ärgern sich beide Teams – Faust, Abklatschen oder Hände auf dem Kopf.

Die Schwierigkeit gilt auch hier: Auf **Einsteiger** zeigt eine grüne Linie den Weg des Steins und ein Ring, wo er ohne
weiteres Wischen liegen bleibt, die Nadel läuft langsam, das Fenster für „Perfekt!“ ist breit (0,10 s) und der Computer
spielt ungenauer. Auf **Profi** gibt es keine Hilfen, die Nadel ist schnell, „Perfekt!“ ist 0,05 s breit und der Computer
trifft.

**Sechzehn Bahnen** (Ortswahl: Name, Ort mit Nation, Charakter), jede in einem Ort des Ortspools und mit eigenem Eis:
die Geschwindigkeit des Eises (ein Stein gleichen Gewichts läuft weiter oder kürzer – die Marke auf der Skala rechnet
das ein) und der Drall (wie stark der Stein abdreht) gehören zur Bahn. Die ersten vier bleiben, wie sie waren; dazu
große **Stahlhallen** (Metropol-Arena: schnelles, gleichmäßiges Eis; Nordstadt-Dom), alte **Holzhallen** (Val Marmotte:
langsames Eis mit viel Drall; Torre Pallida; Estany Blau), kleine **Vereinshallen** (Almrausch, Hemlock Inlet, Bukový
Hřeben) und Bahnen unter freiem Himmel auf **Natureis** im Dorf und Gebirge des Ortes (Bergsee Silberjoch in dünner
Luft, die Flutlichtbahn Ytterhavn bei Nacht, die Kaamos-Bahn im Morgenlicht, die Dorfbahn Eagle Ridge im Schneefall).

| Bahn | Charakter |
|---|---|
| Bergsee | zugefrorener See im Abendlicht |
| Kurpark | Lichterketten und Flutlicht, nachts |
| Gletscherblick | Mittagssonne vor dem Gletscher |
| Hüttensee | kleine Bahn am Waldrand im Schneetreiben |
| Metropol-Arena, Nordstadt-Dom | große Stahlhallen, volle Ränge, sehr schnelles Eis mit wenig Drall |
| Holzhalle Val Marmotte, Halle Torre Pallida, Eishalle Estany Blau | alte Holzhallen unter Tonnengewölben, langsameres Eis, viel Drall |
| Curlingclub Almrausch, Clubhaus Hemlock Inlet, Halle Bukový Hřeben | kleine Vereinshallen mit ein paar Zuschauern, Eis mit viel Drall |
| Bergsee Silberjoch, Flutlichtbahn Ytterhavn, Kaamos-Bahn, Dorfbahn Eagle Ridge | Natureis unter freiem Himmel in Orten des Pools: Tag, Flutlicht, Morgenlicht, Schneefall |

## Eisschnelllauf

**Dreizehn Orte** (Ortswahl: Name, Ort mit Nation und Höhe, Bauart; jeder Ort mit jeder Strecke, die Rekorde gelten je Strecke,
die Eisgeschwindigkeit gehört zum Ort): das **Talring Eisenbach** (die klassische Freiluftbahn im Bergtal, unten beschrieben),
dazu große **Stahlhallen** (Nordkreuz-Arena in der Großstadt, die Kuppelhalle Kitamachi, die Halle Hoshigaoka) mit Lichtfeld
und Glaswand, alte **Holzhallen** unter Tonnengewölben (Skogsvik, Zlata Dolina), kleine **Vereinshallen** (Kaltenmoos,
Tidewater) und **Natureis** unter freiem Himmel: das Seeoval Havrelund bei Nacht auf dem zugefrorenen See, das Flutlichtoval
Lakefront zwischen Hochhäusern, das Fjordoval Blåfjell, das Gletscheroval Gletschertal und das Höhenoval Mesa Alta auf
2600 m – dort ist die Luft dünn und das Eis schnell; Natureis ist langsamer, Stahlhallen mit hartem Eis sind schneller.
Jede Halle hat ihre Tribünen mit eigenem Publikum, Banner und Anzeigewürfel; die Freiluftbahnen haben das Dorf, die Lifte
und das Panorama ihres Ortes. Die Ortswahl hat 78 Zeilen (Ort mal Strecke); die alten Plätze 0 bis 4 sind weiter die
Strecken auf dem Talring.

Der **Talring**: auf der 400-m-Freiluftbahn im Bergtal: zwei Bahnen zu 4 m, innen die Einlaufbahn, Gummiblöckchen in den Kurven,
Schneewälle, eine lange Tribüne an der Zielgeraden, Trainer im Innenraum, die nach jeder Runde die Zeit rufen. Die
Einzelstrecken werden **im Paar** gelaufen: jeder in seiner Bahn, auf der Gegengeraden wechseln beide jede Runde die
Bahn (wer von außen kommt, hat Vorfahrt – wer von innen kommt und gleichauf ist, muss zurückstecken). Damit beide gleich
weit laufen, startet bei 1000, 1500, 3000 und 5000 m einer der beiden versetzt. Das übrige Feld (acht Paare) läuft vor
und nach dir; die Zeiten zu schlagen stehen vor dem Start da.

Gelaufen wird **im Takt, wie im Slalom**: jeder Abdruck ist ein **Antippen** – **links und rechts abwechselnd** auf LT
und RT (Tastatur A/D oder Pfeil links/rechts). Ein Antippen startet einen ganzen Abdruck, der von allein ausläuft; wie
tief der Trigger in der ersten Zehntelsekunde kommt, so kräftig ist er (Tasten: voll). Unten im Feld steht die Taste der
**nächsten Seite** (LT/RT, A/D) mit einem **Ring, der sich auf sie schließt**; grün ist er, solange das Antippen im Takt
wäre. Darüber steht das Urteil zum letzten Abdruck: **Perfekt!**, **Gut**, **Zu früh** (die Kufe rutscht weg, wenn es
weit zu früh ist), **Zu spät** (der Abdruck wird schwächer) oder **Andere Seite!** (dieselbe Seite zweimal bringt nichts).
Die ersten Abdrücke sagt ein großes „Links!“ / „Rechts!“ an. Das Gamepad tickt, wenn das grüne Fenster aufgeht. Der Takt
wird mit dem Tempo schneller; wer wild tippt, gewinnt nichts – ein Abdruck zählt für die Zeit seit dem letzten. Die Fenster
hängen von der Schwierigkeit ab (Einsteiger weit, Profi eng).

In der **Kurve** hält der Läufer die Linie selbst: er übersetzt von allein auf der Innenbahn, und der **Takt der Antippen**
entscheidet das Tempo durch die Kurve. Aus dem Takt gerät er ein Stück **weit** (steht neben dem Ring; längerer Weg, verlorene
Zeit); auf Einsteiger und Normal kommt er nie über die Bahnlinie, auf Profi kann ein sehr schlechter Takt bis an sie tragen
(erst eine Warnung, dann disqualifiziert). Der Stick wird in der Paar-Strecke nicht gebraucht; nach links gehalten zieht er
die Linie ein wenig enger (zu eng trifft man die Blöckchen). Die **Arme**: die Hände liegen von allein auf dem Rücken;
die **Aktion gehalten** ist der **Sprint** – die Arme schwingen, mehr Kraft, die Kraftleiste („Kraft“) leert sich schneller;
sind die Beine leer, werden sie sauer. **Kurz vor dem Ziel** zeigt „Jetzt: Kufe vor!“ den Moment: die Aktion neu drücken,
und die Kufe fliegt über die Linie (auf Einsteiger tut der Läufer es von selbst). Ein Druck vor dem Startschuss ist ein
Fehlstart; beim zweiten ist man raus. Das Feld zeigt auch die Geschwindigkeit in km/h.

**Kamera und Tempo:** die Standard-Kamera folgt tief (etwa 1,2 m) und nah hinter dem Läufer, leicht nach außen versetzt;
das Bild weitet sich mit dem Tempo, schwankt mit dem Gewicht im Takt der Abdrücke und neigt sich in den Kurven. Die
Fernsehkamera (Kamerataste) fährt etwa einen Meter über dem Eis neben dem Paar am Innenrand mit, Banden und Tribünen
ziehen dahinter vorbei. Das Eis hat Kratzer und Schnittlinien früherer Läufer, die Trennlinie ist gestrichelt, die
Gummiblöcke und Entfernungstafeln ziehen dicht vorbei; jeder Abdruck wirft bei Tempo Eissplitter und Frostwölkchen auf, die
Kufe kratzt im Takt (links/rechts im Stereobild), der Wind wird mit dem Tempo lauter, an den Tafeln rauscht es vorbei.
Das Bild verwischt ab etwa 35 km/h zum Rand hin.

| Strecke | Charakter | Profizeit |
|---|---|---|
| 500 m | eine Gerade und eine Runde, unter Flutlicht | 34–38 s |
| 1000 m | 2½ Runden, versetzter Start, in der Sonne | 1:08–1:15 |
| 1500 m | 3¾ Runden, in der Abendsonne | 1:45–1:55 |
| 5000 m (Frauen 3000 m) | 12½ (7½) Runden – die Kraft einteilen | 6:05–6:30 (etwa 4:00) |
| Massenstart | 16 Runden im Feld, Flutlicht | 7:30–8:00 |
| Teamverfolgung | 8 Runden (Frauen 6) zu dritt im Windschatten gegen ein Team | etwa 3:45 (Frauen 3:00) |

Der **Massenstart**: vierzehn Läufer in zwei Reihen auf beiden Bahnen, sechzehn Runden im Pulk. Im Windschatten spart
man Kraft; der Läufer folgt dem Pulk von selbst. **Überholen ohne Stick:** steckst du hinter einem Langsameren, schließt
sich alle paar Sekunden ein **Ring um die Aktionstaste** („Ausscheren und vorbei!“); wer ihn im Takt antippt, den schert der
Läufer aus und zieht ihn am Vordermann vorbei, gut getimt („Perfekt!/Gut“) mit einem Schub, zu früh oder zu spät ohne ihn
(auf Einsteiger geschieht das von selbst im Takt). Wer will, darf mit dem Stick die Linie selbst wählen. Den
Schlusssprint fährt man mit gehaltener Aktion. Die Kamera sitzt etwas höher als im Paarlauf. Nach den Runden 4, 8 und 12 bekommen die ersten
drei über die Linie 3, 2 und 1 Sprintpunkte, im Schlusssprint gibt es 60, 40, 20, 10, 6 und 3. Gewertet wird nach
Punkten, danach nach dem Zieleinlauf.

Die **Teamverfolgung**: zwei Teams zu je drei Läufern, eins auf der Ziel-, eins auf der Gegengeraden gestartet, beide auf
der Innenbahn; du führst dein Team (zwei Läufer des Computers fahren hinter dir im Windschatten), gewertet wird der
**dritte Läufer** des Teams im Ziel. Vorn kostet es Kraft: nach etwa einer Runde erscheint der **Ring** („Wechsel: nach
hinten!“) auf der Aktionstaste; im Takt angetippt schert du aus, die Beine ruhen, du fällst hinter den Letzten zurück und
der Zweite führt – schlecht getimt wird der Wechsel holprig, und das Team verliert Windschatten und Tempo; tippt keiner,
ruft das Team den Wechsel nach einer halben Minute selbst, aber holprig. Die Computerteams wechseln von selbst. Wer nicht mehr
mitkommt, verliert für sein Team die Zeit. Zu zweit fahren die Spieler je ein Team gegeneinander.

Zu zweit laufen beide Spieler im selben Paar (Spieler 1 innen, Spieler 2 außen), mit einer Fernsehkamera, die beide
zeigt; im Massenstart beide im selben Feld. Zwei Gamepads: jeder eines; ein Gamepad: Spieler 1 mit dem Gamepad,
Spieler 2 mit der Tastatur; ohne Gamepad teilen sich beide die Tastatur (links A/D, W, Shift; rechts ←/→, ↑,
Shift rechts).

## Shorttrack

**Dreizehn Orte** (wie im Eisschnelllauf Hallen und Natureis, jeder mit jeder Strecke): der **Nachtring Eisenbach** (die
klassische Freiluftbahn, unten beschrieben), die Stahlhallen Kristallarena Lakefront, Kuppelhalle Fuyunomori und Arena
Yukigamine, die Holzhallen Jodłowa und Skální Sedlo, die Vereinshallen Les Sapins und Eagle Ridge und auf Natureis das
Seerink Koivuranta im Morgenlicht, das Dorfrink Almrausch, der Nachtrink Vaarakero, das Hochrink Cedar Flats (2400 m) und der
Stadtrink Grünau im Schneefall. Die Polster und Banner der Bahn sind überall dieselben, Halle, Publikum und Ort wechseln;
die Eisgeschwindigkeit hängt wie im Eisschnelllauf am Ort.

Der **Nachtring**: das 111,12-m-Oval einer Freiluft-Eisbahn bei Nacht: Banden mit dicken Polstern, sieben Blöckchen je Kurve,
Tribünen, Lichterketten. Ein Wettkampf geht über **Runden**: 500 m und 1000 m mit 32 Läufern – Vorläufe zu viert (die
ersten zwei weiter), Viertelfinale, Halbfinale (die ersten zwei ins Finale A, die anderen ins Finale B); 1500 m mit 24
Läufern – Vorläufe zu sechst (die ersten drei weiter), Halbfinale, Finale A und B. Am Ende hat jeder einen Platz.

Gelaufen wird wie beim Eisschnelllauf im Takt (LT/RT abwechselnd antippen, wenn sich der Ring schließt), dazu wählt der
**Läufer die Linie selbst**: er sucht die Innenlinie an den Blöcken, bleibt dicht hinter dem Vordermann im Windschatten und
nimmt in der Kurve nur so viel Innenlinie, wie die Kufen bei dem Tempo tragen. **Überholen ohne Stick:** steckst du hinter
einem Langsameren, schließt sich ein **Ring um die Aktionstaste**; im Takt angetippt schert der Läufer aus und zieht außen
vorbei (gut getimt mit einem Schub; auf Einsteiger von selbst). Wer will, wählt mit dem Stick selbst die Linie (außen
überholen, innen die Tür zumachen). Der Läufer fährt von allein nicht auf den Vordermann auf.
Mit der **Aktion gehalten** läuft man einen Sprint (mehr Kraft, die Kraftleiste leert sich schneller) und geht in der
Kurve die linke Hand aufs Eis – damit geht die Kurve enger und schneller; ohne Hand rutscht man bei zu viel Tempo nach
außen, und weit zu schnell liegt man in den Polstern. Wer seitlich in einen anderen hineinzieht oder von hinten auffährt, bekommt eine **Strafe wegen
Behinderung** und ist aus dem Lauf; wer dabei auf einem Weiterkommensplatz zu Fall gebracht wird, wird vom
Schiedsrichter weitergesetzt. Kurz vor dem Ziel zeigt „Jetzt: Kufe vor!“ den Moment für die Kufe (auf Einsteiger von selbst).

| Strecke | Runden | Profizeit |
|---|---|---|
| 500 m | 4½ | 40–42 s |
| 1000 m | 9 | etwa 1:25 |
| 1500 m | 13½, taktisch: lange langsam, dann sehr schnell | etwa 2:15 |

Zu zweit laufen beide Spieler im selben Lauf, solange beide weiterkommen.

Die Kamera ist die Verfolgerkamera des Eisschnelllaufs (tief hinter dem Läufer, Sichtfeld mit dem Tempo, Wiegen im
Takt, Rütteln bei Berührungen und Stürzen); ab etwa 30 km/h verwischt das Bild zum Rand, die Kufe kratzt im Takt.

**Drei oder vier Spieler** laufen im selben Vorlauf (alle Spieler kommen in einen Lauf und bleiben zusammen, solange sie
weiterkommen) auf einem **2×2-Bildschirm**: jeder hat sein Viertel mit einer Kamera hinter seinem Läufer, mit dem Streifen
in seiner Farbe und der Belegung (Spieler 1 rot, 2 blau, 3 grün, 4 gelb), dem Platz, dem Tempo, dem Rhythmus-Balken für
LT/RT (oder A/D) und der Kraftanzeige. Wo sich die vier Bilder treffen, stehen der Lauf und die Zeit; mit drei Spielern zeigt das
vierte Viertel die Fernsehkamera mit der Reihenfolge im Feld. Belegung wie beim Skicross: ein Gamepad je Spieler, die
Tastatur (A/D oder ←/→, W/S, Shift, alles zusammen) für den ersten ohne Gamepad, danach läuft der Computer für den
Spieler mit; die Belegung steht vor dem Start in jedem Viertel. Sind nur noch zwei Spieler im Lauf, schaltet das Bild
auf die gemeinsame Fernsehkamera. Die Viertel werden ohne Schattenkarte, Eisspiegelung und Nachbearbeitung gezeichnet.

## Eiskunstlauf

Ein Programm auf die Musik, gelaufen nur mit Timing: Jedes Element liegt auf dem Takt eines Stücks aus dem Spiel
(„Winterglanz“, „Stolzer Bogen“, „Sturmnacht“, „Nachtlicht“), die Ringe schließen sich auf den Schlägen. Kurzprogramm
(sechs Elemente: Kombination, Axel, Pirouette, Schrittfolge, Einzelsprung, Kombinationspirouette, etwa eine Minute) und
Kür (neun Elemente mit Choreo-Sequenz, eineinhalb Minuten); die Summe entscheidet. Damen und Herren, ein Spieler oder
zwei (nacheinander), ein Feld von Computerläufern nach der Schwierigkeit.

**Vor dem Lauf wählst du dein Programm**: je Platz das Element (alle sechs Sprünge – Toeloop, Salchow, Rittberger, Flip,
Lutz, Axel – einfach bis vierfach, Kombinationen mit Toeloop, aufrechte, Sitz- oder Waagepirouette) und die Musik; der
Basiswert steht daneben, schwerere Elemente geben mehr Punkte und engere Ringe. „Vorschlag“ nimmt das Programm für deine
Stufe. Das Spiel merkt sich deine Wahl.

1. **Sprung**: Leertaste drücken und halten, während sich der Ring schließt (das Knie lädt, beim Toeloop, Flip und Lutz
   greift die Zacke ins Eis), und genau am Ring loslassen – der Absprung. Die Drehungen kommen von selbst; am zweiten
   Ring tippen – die Landung (sauber, Stepout, beidfüßig, Sturz). Zu früh oder zu spät abgesprungen: unterdreht.
   Kombination: die Landung gedrückt halten und am nächsten Ring für den zweiten Sprung loslassen.
2. **Pirouette**: am Ring drücken und halten; dann A/D (Stick, Steuerkreuz oder LT/RT) abwechselnd im Takt – das hält
   Tempo und Mitte; am Wechsel-Ring Shift: neue Position (Waage – Sitz – aufrecht, Arme über den Kopf); am letzten Ring
   loslassen: die Ausfahrt.
3. **Schrittfolge**: A/D auf jeden Schlag, bei den Akzenten zweimal schnell (Twizzle); die Kombo bestimmt die Stufe.
4. **Choreo-Sequenz** (Kür): Spirale und Mond halten und am Ring loslassen, dazwischen Schritte im Takt.
5. **Schlusspose**: Leertaste auf dem letzten Schlag.

Neun Richter werten jedes Element (GOE −5 bis +5, höchste und niedrigste Note fallen weg, je Punkt 10 % des
Basiswerts), dazu drei Komponenten (Eislaufen, Komposition, Präsentation) aus der Genauigkeit der Rhythmus-Teile; jeder
Sturz kostet einen Punkt. Danach Kiss & Cry mit Trainer, die Noten kommen nacheinander. Nach einem schönen Programm
fliegen Blumen und Plüschtiere aufs Eis.

Fünfzehn Eisflächen: Kristallhalle Lakefront, Eispalast Eisenbach, Seebühne Havrelund (Natureis bei Nacht),
Kuppelhalle Kitamachi, Holzhalle Skogsvik, Patinoire Les Sapins, Dorfteich Almrausch, Arena Yukigamine, Eishalle Zlatá
Dolina, Gletschersee Gletschertal (Abendsonne), Stadtrink Grünau (Schneefall), Nordlicht-Arena, Eisclub Kaltenmoos,
Fjordbühne Blåfjell (Morgenrot), Sternenhalle Hoshigaoka – mit weißer Bande, Preisrichtertisch, Kiss & Cry.

| | |
|---|---|
| Programm wählen | ↑/↓ Platz, ←/→ Element oder Musik, Leertaste: los |
| Absprung | Leertaste halten, am Ring loslassen |
| Landung | Leertaste am zweiten Ring |
| Pirouette | Leertaste halten; A/D im Takt; Shift am Wechsel-Ring; am Ring loslassen |
| Schrittfolge | A/D im Takt |
| Spirale, Mond | Leertaste halten, am Ring loslassen |
| Schlusspose | Leertaste auf den letzten Schlag |
| Kamera | C (Fernsehen, nah, hoch) |

Training: „Sprung und Pirouette ×10“ im Wechsel. Auf dem Winterabend ein „Kür-Häppchen“ mit drei Elementen (gut
30 Sekunden). Rekord je Eisfläche: das beste Kurzprogramm und die beste Kür. `--sport 27 --hill N` (0 Kristallhalle
Lakefront … 14 Sternenhalle Hoshigaoka).

## Eisstockschießen

Zwei Mannschaften zu vier schießen ihre Stöcke auf einer Bahn aus Natureis zur **Daube**, dem kleinen Gummiring auf
dem Mittelkreuz des Zielfelds. Die Bahn folgt dem Regelbuch der IFI (IER, Natureis): 32 m zwischen den Anlaufschwellen,
die Zielfelder 3 m breit und 6 m lang, 24,5 m von der Abspielstelle bis zum Mittelkreuz. Ein Spiel hat **sechs
Kehren**, abwechselnd zum fernen und zurück zum nahen Feld; jeder Spieler hat einen Stock pro Kehre. Wer anspielt,
wechselt von Kehre zu Kehre.

Geworfen wird nicht abwechselnd, sondern wie im Regelbuch (IER 421): Es spielt immer die Mannschaft, die gerade
**nicht in Bestlage** liegt, bis sie es wieder tut oder keinen Stock mehr hat; liegt noch kein Stock im Feld (oder
liegen die besten beider gleich weit), spielt dieselbe Mannschaft nach. Stöcke, die das Zielfeld nicht berühren, sind
ungültig und kommen vom Eis; verlässt die Daube das Feld, wird sie wieder aufs Mittelkreuz gelegt (ein Stock darauf
rückt zur Seite). Gewertet wird nach jeder Kehre, und die **Wertung** wählst du im Menü (*Wertung: offiziell / klassisch*):
**offiziell** (Standard, IER 451/452) gibt der Mannschaft **einen Punkt für jeden Stock**, der der Daube näher liegt als
der beste des Gegners – höchstens 4; **klassisch** gibt **3 Punkte** für den Stock am nächsten an der Daube, dazu **2 für
jeden weiteren** Stock, der näher liegt als der beste des Gegners – höchstens 9. Gleich weit liegende beste Stöcke geben in
beiden keinem einen Punkt; die Rekorde beider Wertungen stehen getrennt. Bei Punktgleichstand nach sechs Kehren entscheiden die gewonnenen
Kehren, sonst ist es unentschieden.

Gegen den Computer oder zu zweit (Mannschaft gegen Mannschaft an einem Gerät; wer dran ist, steht unten). Der **Moar**
(Mannschaftsführer) spielt als Erster an, läuft dann zum Zielfeld und hält, während seine Mannschaft wirft, hinter dem
Feld geduckt die Hand über die Linie; die anderen warten mit ihren Stöcken hinter der Abspielstelle und jubeln, wenn ihr
Stock die Bestlage holt. Taktisch geht es ums **Setzen** (an die Daube, daneben, als Vorlage davor), den **Schuss**
(einen gegnerischen Stock aus dem Feld räumen) und das **Verschieben der Daube** zu den eigenen Stöcken – der Computer
spielt alle drei, je nach Schwierigkeit genauer oder ungenauer.

Der Wurf ist ein **Pendelschwung** und hat zwei klare Aufgaben: **Wurf wählen** – der Moar schlägt dir Würfe vor
(Stock legen, ein Schuss auf einen gegnerischen Stock, die Daube schieben; die Linie rastet auf den gewählten ein, ein
gelbes Kreuz mit Nadel auf dem Eis zeigt sie, der Moar steht dort); **Pfeil links/rechts** (Stick) wählt, nie ist ein feiner
Stickwinkel nötig. Dann die Aktion **halten** – der Arm holt aus, der Stock steigt hinter dem Werfer hoch, erst schnell,
oben immer langsamer – und **loslassen, wenn sich der Ring um die Taste schließt**: dann steht der Schwung auf der weißen
Marke des Bogens, „Perfekt!“ (±0,10 s auf Einsteiger, ±0,05 s auf Profi) ist genau das Gewicht des Wurfs, „Zu früh“ wirft
zu kurz, „Zu spät“ zu weit. Auf Einsteiger rastet das Gewicht auf der Marke etwas weiter ein (Option *Hilfen*).
**Loslassen** schwingt den Stock nach vorn: Der Werfer macht den Ausfallschritt und setzt ihn tief übers Eis ab. **Je weiter
hinten, desto härter**: Etwa zwei Drittel des Ausholens bringen den Stock zur Daube, ganz oben ist der Schuss. Ein schmaler
Bogen neben dem Werfer zeigt, wie weit der Stock schon oben ist (vorn das Feld, die Daube als Strich, oben der Schuss).
Gewischt wird nicht; der Stock gleitet von allein, und kleine Wellen und raue Stellen im Natureis lenken ihn ein paar
Zentimeter ab – immer an denselben Stellen der Bahn.

Auf **Einsteiger** steigt der Arm langsamer, eine grüne Punktlinie zeigt, wo der Stock mit der Linie und dem jetzigen
Schwung hinläuft, und der Computer streut stärker. Auf **Profi** steigt der Arm schnell, der Bogen zeigt nur noch die
Daube, die Linie verrutscht beim Abwurf ein wenig, und der Computer setzt und schießt genau.

### Zielschießen

Der zweite Bewerb (IER 502–506): allein gegen ein Feld von fünf Computerschützen (oder zu zweit abwechselnd, das Feld
schießt mit), vier Durchgänge zu sechs Versuchen auf einem Feld mit aufgemalten Ringen (10, 8, 6, 4, 2 Punkte; es
zählt der innerste Ring, den der Stahlring des Stocks erreicht), die Daube immer auf dem Mittelkreuz:

| Durchgang | Aufgabe |
|---|---|
| 1. Massen | den Stock in die mittleren Ringe, so nah wie möglich an die Daube |
| 2. Schießen | einen Zielstock (A–F) aus dem Feld schießen: getroffen 2, beide draußen 5, der eigene bleibt drin 10 |
| 3. Massen hinten | je drei Versuche in die hinteren Ringe links und rechts |
| 4. Kombinieren | Zielstock A und B treffen, der eigene Stock in die Ringe; G und H in die Mitte bringen; E und F in die hinteren Ringe bringen |

Höchstens 240 Punkte. Bei Gleichstand entscheidet der vierte, dann der dritte und zweite Durchgang. Nach jedem
Durchgang zeigt eine Tafel den Stand; der beste Gesamtwert bleibt als Rekord.

| Bewerb | Charakter |
|---|---|
| Bergsee | Natureis auf dem zugefrorenen Bergsee in der Sonne, Klubhütte am Ufer, eine zweite Bahn daneben; das unruhigste Eis |
| Dorfweiher | nachts auf dem Dorfweiher: Lichterketten über der Bahn, Glühweinhütte, Häuser und Kirche mit erleuchteten Fenstern |
| Zielschießen | Ringe und Zielstock am Bergsee, Sonne und ziehende Wolken |
| Dorfbahn Almrausch, Moarbahn Kaltenmoos, Weiher Les Sapins, Seebahn Koivuranta, Fjordbahn Blåfjell, Gletscherbahn Gletschertal | Natureis auf Dorfweihern, Seen und am Fjord in Orten des Pools: Wiesen und Bauernhäuser, Moos und Birken, Tannenwald, Morgenlicht, klare Luft, Gletschersee |
| Glühweinbahn Skalná Hala, Weiher Zlata Dolina | Flutlicht oder Abendsonne, Hütte mit Glühweinstand, Lichter, Zuschauer mit Tassen |
| Stockhalle Torre Pallida, Stockhalle Bukový Hřeben | die Winterbahn unter Dach (Holzhalle, Vereinshalle): fast ebenes Eis ohne Asphalt, schnell |
| Zielschießen Val Marmotte, Zielschießen Cima Rosada | Ringe und Zielstock in der alten Halle und im Abendrot |

Fünfzehn Orte: die drei klassischen und zwölf neue, jeder in einem Ort des Ortspools (Panorama, Dorf, Wald, Licht, Wetter; in der Ortswahl die Spalte
Ort) mit eigener Eisgüte (Geschwindigkeit und Wellen: Natureis ist langsam und unruhig, Hallenbahnen schneller und eben).
Ein Mannschaftsspiel dauert etwa sieben Minuten, ein Zielschießen allein etwa fünf. Die Statistik zählt Spiele, Siege
und Kehren mit voller Punktzahl (4 offiziell, 9 klassisch); als Rekord bleiben die meisten Stockpunkte eines Spiels pro Ort und der beste Wert im
Zielschießen (`record:eisstock:Bergsee:points`, `record:eisstock:Zielschiessen:points`; die klassische Wertung zählt unter `BergseeKlassisch` und `DorfweiherKlassisch`; die Wahl steht als `eis_scoring` in der Einstellungsdatei).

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
| Abfahrt: Seite wählen (Linienführung hält die Spur) | ← / → zum nächsten Tor | Stick zum nächsten Tor, nie ein genauer Winkel |
| Riesenslalom: Takt der Tore | Aktionstaste tippen, wenn sich der Ring schließt | A tippen |
| Hocke stufenlos (Abfahrt) | Aktion gehalten: volle Hocke | rechter Trigger: halb gedrückt halbe Hocke |
| Bremsen stufenlos (Abfahrt; im Riesenslalom zusätzlich) | ↓ / S | linker Trigger, je weiter, desto stärker |
| Bob, Skeleton, Rodeln: Anschieben und vor jeder Kurve | Aktionstaste tippen, wenn sich der Ring schließt | A tippen |
| Lenkseile (Bob, Skeleton, Rodeln, in der Fahrt, zusätzlich, nie nötig) | ←/→ oder A/D | rechter Trigger zieht nach rechts, linker nach links (mit dem Stick zusammen) |
| Biathlon am Schießstand | Leertaste: Schuss, wenn sich der Ring schließt; Shift halten: Luft anhalten (der Stick nur auf Profi, auf Normal zum Nachführen) | rechter Trigger halb (etwa 30–85 %): Luft anhalten, ganz durchgedrückt: ein Schuss; vor dem nächsten wieder unter die Hälfte lassen |
| Biathlon, Mixed-Staffel: Wechsel; Etappe am Start | Leertaste, wenn sich der Ring an der Linie schließt; ←/→ wählt die Etappe | A tippen; Steuerkreuz/Stick links-rechts wählt die Etappe |
| Langlauf-Sprint: Überholen im Windschatten, Ausfallschritt im Ziel | Leertaste, wenn sich der Ring schließt | A tippen |
| Big Air, Halfpipe: Absprung, Drehung, Landung, Pumpen | Leertaste am Ring drücken (und halten: drehen), Shift: Griff | A am Ring drücken und halten, X: Griff |
| Slalom, Parallelslalom: Kurve antippen (im Takt des Rings) | ← / → oder A / D, kurz | linker Stick kurz nach links/rechts, Steuerkreuz, oder der Trigger der Kurvenseite |
| Slalom, Parallelslalom: enger / weiter | Pfeil in die Kurve gehalten / Gegenrichtung | Stick in die Kurve gehalten / zurück (nie nötig) |
| Slalom, Parallelslalom: bremsen | ↓ / S | Stick zurück |
| Slalom: aus dem Starthaus; Parallelslalom: Abstoß beim Grün | Leertaste | A |
| Parallelslalom zu zweit, Spieler 2 ohne Gamepad | ←/→, ↓, Strg rechts oder Enter | – |
| Skicross, Shorttrack mit 3–4 Spielern: Belegung | der erste Spieler ohne Gamepad: alle Tasten und die Pfeile | ein Gamepad je Spieler (Gamepad 1–4), danach der Computer |
| Skicross: Linie (nur wenn du willst; sonst hält der Fahrer sie selbst) | ←/→ oder A/D | linker Stick |
| Skicross: Hocke (nur wenn du willst; schneller, weniger wendig) | ↑ / W | rechter Trigger, stufenlos |
| Skicross: Bremsen (nur wenn du willst) | ↓ / S | linker Trigger |
| Skicross: Start im Takt, Wellen, Vorspringen, Überholen, Hechtsprung: ein Tipp im Ring | Leertaste | A |
| Aerials: Sprung wählen, los | Pfeile, Leertaste | Stick links/rechts, A |
| Aerials: Absprung (Ring an der Kante), Landung (zweiter Ring) | Leertaste tippen | A tippen |
| Aerials: Schrauben | Leertaste gedrückt halten, bei vollem Zähler loslassen | A halten, loslassen |
| Buckelpiste: Sprungpaar wählen, los | Pfeile links/rechts, Leertaste | Stick links/rechts, A |
| Buckelpiste: Takt (Ring alle zwei Buckel), Absprung, Landung | Leertaste im Ring tippen | A im Ring tippen |
| Skibergsteigen: Schritte im Aufstieg und am Bootpack | ←/→ oder A/D im Wechsel (oder Leertaste im Takt) | LT/RT im Wechsel, oder Stick links/rechts, oder A im Takt |
| Skibergsteigen: Spitzkehre (ein Ring) | Leertaste | A |
| Skibergsteigen: Wechsel 1, 2 und 3 (je zwei Ringe) | Leertaste | A |
| Skibergsteigen: Abfahrt (nur wenn du willst: lenken, Hocke; sonst fährt der Läufer sie selbst) | ←/→, Leertaste gehalten | Stick, rechter Trigger (stufenlos) |
| Eisschnelllauf, Shorttrack: Abdruck links / rechts antippen, wenn sich der Ring schließt | A / D oder ← / → (ein Antippen, voll kräftig) | linker / rechter Trigger antippen, je tiefer in der ersten Zehntelsekunde, desto kräftiger |
| Eisschnelllauf (Massenstart), Shorttrack: überholen (Ring um die Taste) und in der Teamverfolgung der Wechsel nach hinten | Leertaste im Ring antippen | A im Ring antippen |
| Eisschnelllauf, Shorttrack: Linie selbst wählen (nur wer will; Eisschnelllauf im Paar: nur ein wenig enger, die Kurve läuft von selbst) | W / ↑ nach innen, S / ↓ nach außen | linker Stick links (innen) / rechts (außen) |
| Eisschnelllauf: Sprint (Arme schwingen, mehr Kraft); Shorttrack: Sprint, in der Kurve die Hand aufs Eis | Leertaste gehalten | A gehalten |
| Eisschnelllauf, Shorttrack: Kufe vor über die Ziellinie (wenn „Jetzt“ erscheint) | Leertaste neu drücken | A neu drücken |
| Eisstockschießen: Wurf des Moars wählen | ←/→ oder A/D | linker Stick links/rechts |
| Eisstockschießen: ausholen (halten), werfen (loslassen, wenn sich der Ring schließt) | Leertaste halten / loslassen | A halten / loslassen (oder rechter Trigger) |
| Curling: Schuss des Skips wählen, Drall wechseln | ←/→, ↑/↓ | Stick links/rechts, hoch/runter |
| Curling: Gewicht (Ring schließt sich), wischen (wenn der Skip ruft) | Leertaste antippen, Leertaste halten | A antippen, A halten |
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
eines Schlittens; am Schießstand hält der rechte halb gedrückt die Luft an und schießt ganz durchgezogen. Im
Eisschnelllauf und Shorttrack sind sie die beiden Abdrücke (je ein Antippen), im Slalom ein Antippen der Kurvenseite. Beim
Skispringen und in den Menüs bleibt der rechte Trigger ein Druck auf die Aktion. Tasten und Knöpfe gehen überall weiter.

Den Takt kannst du fühlen, ohne auf die Leiste zu schauen: Beim Anschieben, Anlaufen und Paddeln im Eiskanal und im
Skating-Schritt des Biathlons tickt das Gamepad leicht, sobald das grüne Fenster aufgeht, und gibt einen etwas
kräftigeren Stoß, wenn du genau im Takt drückst. Das gilt nur für Spieler (nicht im Demo-Modus) und schweigt, wenn die
Vibration in den Optionen aus ist.

## Optionen

Lautstärke, Sprache (Deutsch, English, Français, Italiano, Norsk), Grafik, Fenster oder Vollbild, Vibration, Gamepad-Totzone,
Gamepad-Empfindlichkeit, Geist der Bestleistung, Zeitlupe im Flug, Absprung durch Drücken oder Loslassen, Luke selbst
wählen, Anleitung beim Springen, **Hilfen**, **HUD-Größe**, Farben, Musik und Fanfaren, Musiklautstärke, Kommentar,
Lautstärke der Stimmen, Untertitel, Bildrate, Tastenbelegung und Gamepad-Belegung, verteilt auf die Seiten Bild, Ton,
Steuerung und Spielhilfen; dazu die Seite **Mitwirkende** (Beteiligte, Lizenzen, was mit KI erzeugt ist). Unten rechts in jedem Menü steht die Versionsnummer (aus dem
Projekt in `CMakeLists.txt`); was sich seit der letzten Version geändert hat, steht in `CHANGELOG.md`.

**Hilfen** (auf Einsteiger, immer, aus; Standard auf Einsteiger, `assist` in der Einstellungsdatei): Nebenhandlungen, die
du sonst mit der zweiten Taste oder einer feinen Eingabe machst, übernimmt das Spiel selbst. Auf Einsteiger tut es das
von allein, „immer“ auf jeder Stufe, „aus“ nie. Bisher gilt das für die Kufe im Ziel des Eisschnelllaufs; die anderen
Sportarten schließen sich an (`assist( c, AssistE::… )` in `Sport.h`).

**HUD-Größe** (90 bis 130 % in Schritten von 10, `hud_scale`): Zeit, Takt-Ring, Tafeln und Anzeigen im Spiel werden
kleiner oder größer (`Ui::scale()`). Die Menüs ändern sich nur wenig (höchstens 10 % größer), damit auch lange Listen bei
1280 × 720 und 1280 × 800 passen.

**Erste Schritte:** Jede Sportart kann ein geführtes Tutorial haben (bisher Slalom, Parallelslalom, Abfahrt, Riesenslalom, Eisschnelllauf – je nach Strecke mit Massenstart und Teamverfolgung – und Shorttrack). Beim ersten Start
einer Sportart fragt das Spiel „Erste Schritte? Ja / Später / Nie“; im Menü der Sportart steht der Eintrag „Erste
Schritte“, solange sie eines hat. Das Spiel zeigt Schritt für Schritt, was zu tun ist (mit den Namen deiner Tasten und
Knöpfe), läuft dabei langsamer oder wartet auf deine Eingabe; Tab (am Gamepad der rechte Stick-Druck) beendet es jederzeit.
Gemerkt wird pro Sportart (`tutorial:<Nummer>` in der Einstellungsdatei). `--tutorial --sport N` startet es zum Ansehen,
`--tutorial` allein zeigt die Frage.

**Zielfoto:** Laufen zwei im Eisschnelllauf weniger als 0,10 s auseinander ins Ziel, zeigt das Spiel eine Zeitlupe an der
Linie von der Seite und danach das Zielfoto, ein Linienscan-Bild wie bei einer echten Zielkamera mit Abstand und Zeiten;
die Aktion überspringt beides. (`--photo-finish` behandelt jedes Paar so, zum Ansehen.)

**Speichern:** Einstellungen und Karriere werden zuerst neben die Datei geschrieben, zurückgelesen und dann umbenannt; die
Datei davor bleibt als `settings.ini.bak` (Karriere: `.bak` neben dem Spielstand) liegen und wird gelesen, wenn die Hauptdatei
kaputt ist. Alle zwei Minuten wird zwischengespeichert. Stürzt das Spiel ab, schreibt es `crash.log` (Version, wo es war,
die letzten Zeilen des Protokolls, der Stapel) in den Datenordner; die Datei davor heißt `crash.prev.log`.

**Viele Orte:** Hat eine Sportart mehr als acht Orte, öffnet Enter auf dem Ortseintrag eine scrollende Liste mit allen
(Name, Ort, Daten, Bestleistung); Hoch/Runter wählt, Links/Rechts blättert. Die Statistik blättert mit Hoch/Runter.

**Ton:** Musik und Fanfaren schaltet alle Musikstücke und Jingles an oder aus; die Musiklautstärke geht von 0 bis
100 % in Schritten von 10 (Standard 70 %, unter der Gesamtlautstärke). Der Kommentar (Stadionsprecher und
Fernsehkommentatorin) lässt sich getrennt abschalten, die Lautstärke der Stimmen geht ebenfalls von 0 bis 100 %
(Standard 100 %). **Untertitel** (aus, `subtitles` in der Einstellungsdatei) schreiben die Worte der gerade gesprochenen
Ansage oder Kommentarzeile in einem Band unten ins Bild, deutsch oder englisch wie die Stimmen; die Texte stehen in
`assets/voice/<Sprache>/subtitles.txt` (`tools/make_subtitles.py` schreibt sie aus den Sprechtexten). Der Kommentar
spricht auch in der Demo, die dort wie ein Wettkampf angesagt wird (Startnummer, grünes Licht), nur ohne Musik.

**Bildrate** (unbegrenzt, 90, 60, 45, 40 oder 30 Bilder pro Sekunde; auf dem Steam Deck voreingestellt 60, sonst
unbegrenzt), gespeichert als `frame_rate` in der Einstellungsdatei. Der Bildschirm des Decks läuft mit 40, 45, 60 oder 90 Hz
(Schnelleinstellungen): Teilt sein Takt die Rate ganzzahlig, bleibt der Bildschirmtakt an und jedes Bild steht gleich
lang, sonst taktet das Spiel nur mit der Uhr (die Info-Zeile der Option sagt, was der Bildschirm hat und ob es passt).
**Akku** (nur am Deck, nur im Akkubetrieb): rechts oben in den Optionen, in der Pause und neben der Bilderanzeige steht
„Akku ≈ 2:40 h“, die Restzeit beim jetzigen Verbrauch (aus `/sys/class/power_supply/BAT1`, über etwa zwanzig Sekunden
gemittelt); am PC und wo das Gerät nichts meldet steht nichts.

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
| hoch | echte Schatten aus zwei Schattenkarten (scharf um den Athleten 2048², weit über 600 m 1024²), 4-fache Kantenglättung (Multisampling), Umgebungsverdeckung, Sonnenstrahlen, Spiegelungen auf dem Eis in halber Auflösung, nachts Leuchthöfe um Lampen, die Lichtkreise der zwölf nächsten Flutlichtmasten mit mehreren schwachen Schatten je Athlet, Bewegungsunschärfe bei Tempo; Oberflächenstruktur aus drei Richtungen, Panorama in voller Auflösung; bis 80 volle und 900 vereinfachte Zuschauer, der Rest als Bilder |
| mittel | die Akku-Stufe für das Steam Deck (rund 36–42 % weniger Rechenzeit des Grafikchips als „hoch“, bei 60 Hz etwa 1 W weniger): das Bild wird in 0,9 der Bildschirmgröße gezeichnet und aufgezogen (Oberfläche und Anzeigen bleiben scharf), ohne Multisampling (die Kantenglättung des Abschlusses bleibt), dasselbe gröber: Schattenkarten 1024² und 512², Umgebungsverdeckung mit weniger Proben, Eisspiegelung in Viertelauflösung; Oberflächenstruktur aus der Hauptrichtung (ein Blick statt drei); Bäume als Bilder schon ab 28 m; bis 40 volle und 400 vereinfachte Zuschauer
| niedrig | ohne Schattenkarte und Nachbearbeitung, nur der weiche Schatten des Athleten, Flutlicht gleichmäßig; ohne Oberflächenstruktur, Panorama in halber Auflösung, Videowand nur mit Namen; bis 24 volle und 250 vereinfachte Zuschauer |

### Schnee

Der Schnee entsteht im Shader (`src/Shaders.h`) aus drei Größen: Körnung und Rillen der Pistenraupe (Zentimeter), Windrippel,
Verwehungen und Kuhlen (ein bis zwanzig Meter, aus zwei Ebenen von `detail.png`) und der Form des Geländes. Sonniger Schnee
liegt knapp unter Weiß, damit diese Formen zu sehen sind; der Schatten ist vom Himmel blau. Dazu kommen Windkruste, die gegen
das Licht glänzt, eisige Stellen und alte Spuren auf der Piste, klumpiger Schnee am Rand, Nadeln und Zweige im Wald. Wie
stark eine Piste ausgefahren ist, sagt jede Sportart selbst (`Renderer::setSnowWear`): mit jedem Lauf und jeder Runde mehr.
Die Spuren der Ski und Boards zeichnet `src/SkiTracks.cpp` als Rillen, deren sonnennahe Wand im Schatten liegt.

### Sprachen

Das Spiel ist auf Deutsch und Englisch geschrieben; **Französisch, Italienisch und Norwegisch** (Bokmål) übersetzen den
englischen Text. Jede Zeile des Spiels steht im Code als `L( "deutsch", "english" )`; für die übrigen Sprachen schlägt
`L()` den englischen Text in einer Tabelle nach (`lang/fr.tsv`, `lang/it.tsv`, `lang/no.tsv`, eine Zeile
`english<TAB>übersetzung`, beim Bauen ins Programm eingebettet) und bleibt englisch, wo eine Zeile fehlt. Menüs,
Anleitungen, HUD, Orte, Bahnen und Pisten sind übersetzt (rund 2400 Texte je Sprache); Zahlen stehen mit Dezimalkomma.
Die Namen der Orte bleiben in ihrer Landessprache (Val Marmotte, Koivuranta, Hoshigaoka), Athleten heißen wie immer.
Stimmen und Untertitel des Kommentars bleiben englisch.

| Sprache | Option | Kommandozeile |
|---|---|---|
| Deutsch | Optionen → Sprache | `--lang de` |
| English | Optionen → Sprache | `--lang en` |
| Français | Optionen → Sprache | `--lang fr` |
| Italiano | Optionen → Sprache | `--lang it` |
| Norsk | Optionen → Sprache | `--lang no` |

Die Sprache wird in `settings.ini` gespeichert (`language=0` … `4`).

**Neue Texte übersetzen:** `python tools/lang_extract.py` findet alle Texte im Code (`L( "…", "…" )`, die Tabellen der
Orte und Hinweise, die Anleitungsschritte) und schreibt `lang/strings.tsv` (englisch, deutsch, Gruppe, Fundstelle); es
meldet je Sprache, was fehlt. `--missing fr` listet die fehlenden Texte, `--batch B.txt` nummeriert sie,
`--merge T.txt --batch B.txt` übernimmt Übersetzungen (`N|französisch|italienisch|norwegisch`, „=“ behält das Englische)
und schreibt die Sprachdateien in der Reihenfolge des Codes neu. Texte, die das Programm zur Laufzeit mit Zahlen baut,
stehen von Hand in `lang/extra.tsv`, die Zahlen als `#` („# km · # gates · two runs“); ein Text aus Teilen mit „ · “,
der als Ganzes fehlt, wird Teil für Teil übersetzt. Die Prüfung im `core`-Suite
verlangt: jede Sprachdatei eingebaut, kein englischer Text doppelt, Platzhalter (`{action}`, `%d`, `#`) und Leerzeichen
an den Enden wie im Englischen, Menüs und Anleitungen vollständig übersetzt; sie gibt den Anteil je Sprache aus.
`COLDGOLD_LANG_DIR=ordner` liest die Sprachdateien ohne neues Bauen aus einem Ordner, `COLDGOLD_LANG_LOG=datei` schreibt
jeden englischen Text, dem eine Übersetzung fehlt, einmal in die Datei.

## Karriere

Im Hauptmenü unter **Karriere** (öffnet die drei Spielstände). Ein Athlet spielt zehn Saisons, dann tritt er ab.

**Neuer Athlet:** Name (mit der Tastatur tippen; mit dem Gamepad links/rechts aus einer Namensliste), Nation, Körper,
Ausrüstung, **Hauptsportart** (oder Allrounder), bis zu zwei **Nebensportarten**, Schwierigkeit. Ein belegter Spielstand fragt vor
dem Überschreiben (zweite Taste: neu beginnen, dann Aktion = ja, Zurück = nein).

**Die Saison** ist ein Kalender über alle zwanzig Sportarten und die Team-Formate (Teamspringen, Skicross-Team,
Teamverfolgung, Mixed-Staffel), der **von Land zu Land reist**: die Rennen einer Nation folgen aufeinander, dann zieht der
Zirkus weiter (jede Saison beginnt in einem anderen Land; neben jedem Rennen steht die Nation des Ortes). Allrounder fahren
zwölf der zwanzig Sportarten (ein Fenster, das jede Saison weiterwandert) und zwei Team-Formate; ein Spezialist seine
Sportart sechsmal (dazu sein Team-Format), jede Nebensportart zweimal und zwei Gastrennen aus den anderen Sportarten.
Jede zweite Saison kommt eine **Weltmeisterschaft** dazu, jede vierte (Saison 4 und 8) die **Winterspiele**, beide in einer
Nation. Weltcup-Rennen geben Punkte (100, 80, 60 …), WM und Spiele Medaillen und Ranglistenpunkte. Die Orte kommen aus den
Ortspools der Sportarten. Alte Spielstände behalten ihren alten Kalender und laden unverändert.

**Fertigkeiten:** acht, je eine für eine Gruppe von Sportarten (Absprung, Abfahrtshocke, Ausdauer, Kantengriff, Startkraft,
Gleitgefühl, Luftgefühl, Fingerspitzen). Je Rennen 12 – 44 Erfahrung, je 150 eine Stufe (höchstens 8). Wirkung (immer klein, nur
für den Spieler): Absprungfenster, Hocke und Puls wie bisher, alle anderen machen die Zeitfenster der Ringe bis zu 30 % weiter.
Die Form skaliert sie (schlechter Tag −25 %, Topform +25 %). Zwischen den Rennen stellst du einen **Trainingsschwerpunkt**
ein (Zentrale, dritte Zeile): diese Fertigkeit wächst mit jedem Rennen ein Stück mit, auch wenn die Sportart nicht dran ist.
Kein Schleifen: das Training (zwei Durchgänge je Rennen) hebt nur die Form.

**Rivalen:** zehn benannte Computerathleten; in jeder Sportart sind drei davon deine Rivalen (sie liegen ihr etwas mehr). Nach
jedem Rennen zeigt ein Bildschirm die **Ergebnisliste** (die ersten Zehn mit Punkten, die Rivalen mit Punkt markiert, du
darunter, wenn du dahinter liegst), die **Duelle** der Sportart (Bilanz „du vor ihm : er vor dir“) und eine **Schlagzeile**
des „Schnee-Anzeigers“ (Vorlagen in beiden Sprachen: Sieg, Podium, Rivalenduell, Weltcup-Führung, Serie, Medaille, Ausfall,
Sponsorenziel …); die letzte steht als Streifen in der Zentrale.

**Sponsorenziele:** drei je Saison, aus dem Kalender gewählt (zum Beispiel „Unter die ersten 5 im Big Air“, „einen Rivalen in
drei Rennen schlagen“, „ein perfekter Absprung in drei Sprüngen hintereinander“, Siege, Podien, Podiumsserie). Die ersten vier
erreichten Ziele schalten je eine Ausrüstung frei (Frostbiss, Steinbock, Morgenrot, Kristall: Anzug und Brett in einem
Look, auch außerhalb der Karriere nutzbar), jedes weitere bringt Ranglistenpunkte.

**Die Zentrale** zeigt Kalender (mit Plätzen), Form, die wichtigsten Fertigkeiten, Sponsor, Rangliste, Wertung und sechs
Einträge: *Weiter*, *Training*, *Schwerpunkt*, *Ausrüstung*, *Ziele, Rivalen, Fertigkeiten* (drei Seiten: Ziele und Schlagzeilen,
alle Rivalen mit Bilanz, alle Fertigkeiten) und *Speichern und zum Menü*. Am Saisonende läuft der **Rückblick** (Standbilder
der besten Momente). Gespeichert wird nach jedem Rennen in `career1.txt` … `career3.txt`; Datei-Version 2 (neue Zeilen
`calver`, `sides`, `xp` mit acht Zahlen, `h2h`, `goal`, `news`; die alte Schreibweise lädt weiter, alte Spielstände behalten
den alten Kalender).

Der Name des Athleten steht in allen Sportarten statt „Du“ (auch Eisschnelllauf, Shorttrack, Curling, Eisstock).
Zum Ansehen: `--career slots|create|hub|huball|result|goals|season|retired` (mit einer erfundenen Athletin).

## Winterabend (Partymodus)

Im Hauptmenü unter **Winterabend**: bis zu vier Spieler an einem Gerät (Tastatur oder Gamepad, **reihum auf dem heißen
Stuhl**), fünf bis acht kurze Wettkämpfe aus den Sportarten: ein Sprung, ein Abfahrtslauf, ein Lauf (Riesenslalom, Bob, Skeleton,
Rodeln), ein Durchgang Aerials oder Buckelpiste (nur das Finale), ein Big-Air- oder Halfpipe-Lauf, ein Sprint-Lauf mit sechs Läufern,
500 m Eisschnelllauf, ein Curling-End, Eisstock. Zwischen den Wettkämpfen zeigt die Tabelle den Stand, den nächsten
Wettkampf mit einer kurzen lustigen Zeile und eine Zeile zum letzten. Zehn Punkte für den Besten, dann 7, 5, 3 (bei zwei bzw.
drei Spielern 10/5 und 10/6/3; gleiche Plätze teilen). **Joker:** jeder Spieler kann einmal im Abend doppelte Punkte für einen
Wettkampf setzen (Zeile in der Tabelle). Vor jedem Lauf nennt eine Karte in der Farbe des Spielers, wer dran ist; sein Name
steht in der Sportart statt „Du“. Am Ende die Siegerehrung (Podest mit den ersten drei) und die Endtabelle mit den Plätzen jedes
Wettkampfs. `--party N` öffnet die Einrichtung mit N Spielern, mit `--demo` spielt der Computer alle.

## Ausrüstung

Unter **Athlet → Ausrüstung** (links/rechts) wählst du dein Design: Anzug, Helm und Ski. Zwei gibt es von Anfang an
(Klassik, Signal), die weiteren schalten Weltcuppunkte über alle Saisons frei: Nachtflug (150), Gletscher (300), Tanne
(500), Polarlicht (800), Lava (1200); das Weltcup-Gold nur ein Gesamtsieg. Das Design trägt Spieler 1 beim
Skispringen, in Abfahrt und Riesenslalom, im Biathlon und auf der Bahn (Curling spielt in Teamfarben).

## Statistik

Unter **Athlet → Statistik** steht, was du wie oft gemacht hast: Sprünge, gestandene Sprünge und Telemarks in
Prozent, perfekte Absprünge, die mittlere Weite, Wettkämpfe, Siege und Podestplätze, Tourneen; je Rennsport Rennen,
Siege und Podeste; Winterspiele und Medaillen; die Spielzeit. Dazu jeder Schanzenrekord und jede Bestzeit mit ihrem
Verlauf als kleine Linie (die letzten zehn Verbesserungen). Alles steht in der Einstellungsdatei (`stat:…`,
`recordlog:…`); der Demo-Modus zählt nicht mit.

## Erfolge

64 Erfolge, vom ersten gestandenen Sprung über „Null Fehler“ im Biathlon bis zum Medaillenspiegel der Winterspiele
(Übersicht unter **Athlet → Erfolge**, auf vier Seiten; ←/→ blättert). Sie stehen in der Einstellungsdatei und gehen, wenn das Spiel mit Steamworks
gebaut ist, auch an Steam. Was dafür noch fehlt, steht in [STEAM.md](STEAM.md).

Die neun neueren Sportarten haben je einen Sieg und zwei bis drei Könnerstücke (ids wie die Steam-API-Namen, Großbuchstaben
und Unterstriche): `SLALOM_WIN`, `SLALOM_CLEAN` (ein Lauf ohne Stangenberührung), `SLALOM_RHYTHM` (neun von zehn Kanten im
Takt); `PARALLEL_WIN`, `PARALLEL_PHOTO` (ein Duell unter 0,05 s gewonnen), `PARALLEL_CLEAN`; `SKICROSS_WIN`,
`SKICROSS_PHOTO` (im Fotofinish Erster); `SPEEDSKATE_WIN`, `SPEEDSKATE_RHYTHM` (neun von zehn Abdrücken im Takt);
`SHORTTRACK_WIN`, `SHORTTRACK_CLEAN` (ein Lauf ohne Strafe und Sturz gewonnen), `SHORTTRACK_COMEBACK` (nach letztem
Platz gewonnen); `AERIALS_WIN`, `AERIALS_STICK` (Landung ohne Hand, Richtersumme ab 24), `AERIALS_TRIPLE`;
`MOGULS_WIN`, `MOGULS_CLEAN` (kein Sturz, kein Patzer), `MOGULS_AIRS` (beide Sprünge gestanden); `SKIMO_WIN`,
`SKIMO_CHANGE` (ein perfekter Wechsel), `SKIMO_CLEAN` (alle Spitzkehren und Wechsel eines Laufs fehlerfrei);
`EISSTOCK_WIN`, `EISSTOCK_FULL` (eine Kehre mit allen vier Stöcken näher an der Daube), `EISSTOCK_TEN` (im Zielschießen
dreimal zehn Punkte). Die Siege zählen am Ende eines Wettbewerbs, die Könnerstücke gleich im Moment; nicht in der Demo.

## Bauen

Windows (Visual Studio 2026):

```powershell
.\build.ps1 -Test -Run
```

Linux (WSL, Steam Deck): `bash Deploy/build_linux.sh` baut, prüft und packt nach `dist/ColdGold-<Version>-linux-x86_64.tar.gz`.

**Veröffentlichen:** `Deploy/build_release.ps1` packt für Windows nach `dist/ColdGold-<Version>-windows-x64.zip` (und ruft den
Linux-Bau; `-NoLinux`, `-NoBuild` lassen Teile weg). `Deploy/test_package.ps1 ZIP` und `Deploy/test_package.sh TAR.GZ` packen
die Archive in einen Ordner mit fremden Buchstaben aus und starten das Spiel dort unsichtbar, ohne den Quellbaum.
`Deploy/publish_release.ps1 [-DryRun]` macht daraus eine GitHub-Veröffentlichung mit dem Text aus `docs/RELEASE_NOTES.md`; der
Text der itch.io-Seite steht in `docs/store/itch.md`. `python tools/youtube_upload.py CLIENT_SECRET.json` lädt Trailer und
Gameplay-Video mit den Texten aus `docs/store/youtube.json` auf YouTube; die Anmeldung bestätigt man selbst im Browser. In beiden Archiven liegen `README.txt` (`docs/README-player.txt`) und
`CREDITS.txt`. Das Manifest (`res/coldgold.manifest`) stellt Windows auf UTF-8, damit jeder Ordnername geht.

raylib 5.5 liegt unter `third_party/raylib`, ein Build braucht also kein Netz. Das Spiel liegt danach in `bin/msvc`
bzw. `bin/linux`. Die Figur und ihre Bewegungen liest es aus `assets/` neben dem Programm, sonst aus dem Quellbaum.

Die Kommandozeile hat ein paar Helfer (Läufe mit Bild oder festem Ende öffnen ihr Fenster unsichtbar im Hintergrund):

| | |
|---|---|
| `--sim --check` | alle Prüfungen ohne Fenster (siehe unten); `--suite NAME` nur ein Teil |
| `--demo` | der Computer spielt (keine Erfolge, nichts wird gespeichert; der Kommentar spricht, ohne Musik) |
| `--commentary-log` | schreibt am Ende jede Zeile, die Ansager und Kommentatorin gesagt hätten, mit Zeit und Untertitel (für stille Läufe mit `--mute`; mit Untertitel-Option zeigt das Band sie auch) |
| `--play`, `--hill N` | gleich an den Start, auf Schanze N |
| `--sport N` | gleich in die Abfahrt (1), den Bob (2), zum Curling (3), in den Riesenslalom (4), das Skeleton (5), den Biathlon (6), das Rodeln (9), den Slalom (11), den Parallelslalom (12), das Skicross (13), den Eisschnelllauf (14), den Shorttrack (15), die Aerials (16), die Buckelpiste (17), das Skibergsteigen (18), das Eisstockschießen (19), den Langlauf-Sprint (21), Snowboard Big Air (22) oder die Halfpipe (23); `--hill N` wählt dort Piste, Bahn, Hang oder Ort (Abfahrt und Riesenslalom 0 Teufelsgrat … 11 Rosenzinne, Slalom 0 Gamskar … 11 Morgenrot, Parallelslalom 0 Stadthang … 11 Mondparallel, Eisstockschießen 0 Bergsee, 1 Dorfweiher, 2 Zielschießen, 3 bis 14 die Orte des Pools, Curling 0 bis 15, Biathlon 0 Hochmoor … 14 Regenwaldrunde, 15–17 die Mixed-Staffeln, Langlauf-Sprint 0 Birkenschleife … 13 Moorpfad); mit `--debug` beginnt der Biathlon 250 m vor dem Schießstand (jede Runde) und der Sprint auf den letzten 350 m, zum schnellen Ansehen |
| `--career NAME`, `--steam-list` | gleich in einen Bildschirm der Karriere (slots, create, hub, season, retired); druckt, was Steamworks braucht (Erfolge, Bestenlisten), und endet |
| `--compete`, `--team`, `--nordic`, `--tour`, `--games`, `--season`, `--daily` | gleich in einen Wettkampf, das Teamspringen, die Nordische Kombination, die Tournee, die Winterspiele, die Weltcup-Saison oder die Tagesaufgabe (mit `--sport N` die der Sportart N) |
| `--drill N` | gleich in eine Trainingsschleife: Absprung (1) oder Landung (2); mit `--sport N` die Schleife dieser Sportart (Bob 2, Biathlon 6, Slalom 11, Skicross 13, Eisschnelllauf 14, Aerials 16, Buckelpiste 17, Eisstockschießen 19; jede Zahl über 0 gilt) |
| `--item N` | im Menü gleich den N-ten Eintrag markieren (für Bilder) |
| `--difficulty N` | Schwierigkeit 0 (Einsteiger) bis 2 (Profi) |
| `--tv`, `--helmet`, `--gate N` | Fernseh- bzw. Helmkamera im Flug; Lukenwahl an, N Luken tiefer |
| `--lang de\|en`, `--graphics N` | Sprache bzw. Grafikstufe (0–2) nur für diesen Lauf |
| `--screenshot datei.png --shot-at S` | ein Bild nach S Sekunden; mit `--shot-every T` eine Bildserie |
| `--quit-after S` | nach S Sekunden beenden |
| `--bench` | Bildzeiten messen und am Ende ausgeben (siehe Leistung) |
| `--pace`, `--fps-cap N` | wie `--bench`, aber mit der gewählten Bildrate und dem Bildschirmtakt; die Zeile nennt Streuung (`sd`), längstes Bild (`max`), den Anteil ungleicher Bilder (`uneven`), Rate, Bildschirmtakt und ob er an ist; `--fps-cap` setzt die Rate nur für diesen Lauf |
| `--soak MINUTEN` | Dauerlauf: der Computer spielt jede Sportart der Reihe nach (je bis 150 s, bei jedem Umlauf der nächste Ort), Speicher, OpenGL-Objekte und Bildzeiten je Sportart in eine CSV (`--log datei.csv`, sonst `soak.csv` im Datenordner); am Ende der Trend je zehn Minuten (siehe Prüfwerkzeuge) |
| `--fuzz SEKUNDEN [Startwert]` | ein Zufallsspieler drückt alle Tasten und bewegt Sticks und Trigger durch die echten Menüs und Sportarten; findet Hänger (kein Weg ins Hauptmenü), ungültige Zahlen (Kamera, Springer) und Abstürze; Endwert 3 bei einem Fund |
| `--sweep ORDNER`, `--sweep-set NAME` | die festen Bilder für den Vergleich (siehe Prüfwerkzeuge); `NAME` nur ein Satz (`menus` oder der Name einer Sportart) |
| `--replay`, `--closeup`, `--angle A` | die Zeitlupe des Demo-Laufs; eine Kamera, die nah um den Athleten kreist (Biathlon, Abfahrt, Riesenslalom; beim Skispringen fest an ihm, den ganzen Sprung lang; beim Eisstockschießen nah am Werfer und beim Zielen beim Moar); mit `--angle A` fest aus einer Richtung (Abfahrt, Riesenslalom: 0 hinten, 90 links, 180 vorn; Skispringen: `--angle -1` kreist sie) |
| `--pose N`, `--angle A` | der Springer in einer festen Haltung aus der Nähe: 0 auf dem Balken, 1 Hocke, 2 Absprung, 3 Flug, 4 Telemark, 5 Stand, 6 Jubel, 7 Sturz, 8 tiefe Hocke; A ist die Blickrichtung in Grad (0 von hinten, 90 von rechts, 180 von vorn) |
| `--clip NAME`, `--clip-file F`, `--clip-at S` | mit `--pose`: ein Clip einer Bewegungsbibliothek am Springer, ohne Ski (Vorgabe `anim_library3.glb`); gehalten bei S Sekunden, sonst laufend, mit `--shot-every` zeigt jedes Bild den Clip um diesen Schritt weiter |
| `--ceremony`, `--flyover` | die Demo zeigt die Siegerehrung nach ihrem Wettkampf (bzw. drei Sekunden nach dem Endergebnis) und den Flug über die Anlage vor dem ersten Start (ohne sie lässt die Demo beides aus) |
| `--podium`, `--podium-team N`, `--opening`, `--highlights`, `--race-test datei.wav` | direkt in eine Siegerehrung (N Athleten je Stufe), die Eröffnungsfeier der Winterspiele oder den Rückblick (mit `--sport N --demo` aus echten Bildern der laufenden Sportart); die Musik eines Rennens als WAV mit Pegeln |
| `--photo-at S`, `--weather N` | nach S Sekunden in den Fotomodus, die Kamera dreht sich selbst, ein Foto wird gespeichert; überall das Wetter N (0 Sonne, 1 Abendsonne, 2 Flutlicht, 3 Schneefall, 4 wechselhaft, 5 Nebel im Tal, 6 Schneesturm, 7 Sonnenaufgang) |
| `--page N`, `--achievement ID` | eine Menüseite (0 Sportseite, 1 Optionen, 2 Tasten, 3 Erfolge, 4 Statistik, 5 Gamepad, 7 Hauptmenü, 8 Kacheln, 9 Tagesaufgaben, 10 Athlet, 11 Bild, 12 Ton, 13 Steuerung, 14 Spielhilfen, 15 Mitwirkende); einen Erfolg zum Ansehen auslösen (die Erfolgsseite öffnet auf seiner Seite) |
| `--pad xbox\|deck\|ps\|nintendo` | als wäre ein solches Gamepad angeschlossen: die Hilfetexte mit seinen Knopfnamen (zum Ansehen) |
| `--audio-test datei.wav` | schreibt neben dem synthetisierten Sprung `datei_cast.wav`: eine Übertragung in beiden Sprachen (Menü, Eröffnung, ein Sprung und ein Abfahrtslauf mit Durchsagen über Publikum und Wind, Jingle, die Stadionmusik dreier Orte, die Siegerehrung); gibt Gesagtes und Pegel aus |
| `--skeleton` | das Skelett der Figur und die Clips der Bewegungsbibliotheken |

Umgebungsvariablen für Entwickler (neben `COLDGOLD_GPU_TIMES`, siehe Leistung):

| Umgebungsvariable | |
|---|---|
| `COLDGOLD_CROWD_LOD=0\|1\|2` | alle Zuschauer in einer Stufe (voll, vereinfacht, Bild), zum Vergleichen |
| `COLDGOLD_CROWD_WAVE=s` | die erste La-Ola-Welle nach so vielen Sekunden |
| `COLDGOLD_CROWD_ATLAS=pfad.png` | schreibt die drei Bildebenen der fernen Zuschauer (`pfad_1.png` …) |
| `COLDGOLD_STEP=s`, `COLDGOLD_FILM=von,Länge`, `COLDGOLD_WAV=datei` | nimmt einen Film auf: fester Schritt je Bild, die Bilder roh auf der Fehlerausgabe (für ffmpeg), der Ton dazu in eine Datei, ohne dass etwas zu hören ist (`src/Recorder.h`; `tools/trailer.py` benutzt es) |
| `COLDGOLD_LOAD_TIMES=1` | druckt zu jedem Ladeschritt die Millisekunden seit dem Start (Fenster, Renderer, Figuren, Hügel, Zuschauer-Bausatz, Sportart betreten; siehe Leistung) |
| `COLDGOLD_BATTERY_DIR=ordner` | liest die Akku-Werte aus einem Ordner mit denselben Dateien statt aus `/sys/class/power_supply` (die Prüfungen und Bilder am PC) |
| `COLDGOLD_GPU_SLOW=ms` | mit `COLDGOLD_GPU_TIMES=2`: Schwelle für die Liste der langsamen Bilder (Standard 12) |
| `COLDGOLD_FUZZ_TRACE=1`, `COLDGOLD_FUZZ_ESCAPE=s` | zu `--fuzz`: druckt jeden neuen Bildschirm; Sekunden bis eine Eingabe als festgefahren zählt (Standard 40) |
| `COLDGOLD_SEED_SEARCH=1` | in den Prüfungen `biathlon` und `xcsprint`: sucht befahrbare Schleifen-Zufallszahlen für neue Orte |
| `SXTRACE=n`, `SXPROFILE=m` | in der Prüfung `skicross`: schreibt den n-ten Lauf mit (Flüge, Wände, Bremsen) bzw. das Gelände ab Meter m |

Das Icon (eine Goldmedaille am Band, davor ein Springer im V) zeichnet `python tools/make_icon.py`. Die Steam-Bilder
entstehen mit `_SteamArt/make_steam_art.py compose ColdGold` wie bei den anderen Spielen.

## Orte

Die Austragungsorte der Sportarten kommen aus einem gemeinsamen Pool (`src/Resort.h`): **38 erfundene Wintersportorte** in
den vierzehn Nationen des Spiels (Namen und Orte sind nicht echt, die Länder schon). Jeder Ort hat einen festen Schlüssel
(Rekorde und Speicherstände nennen ihn; er wird nie umbenannt, der Pool wächst nur), einen deutschen und englischen
Namen, eine Landschaft, ein Panorama, eine Höhe über dem Meer, sein übliches Wetter und Licht, die Farbe seines Schnees
und seiner nächtlichen Lampen. Die Höhe zählt: in dünner Luft gleitet es auf Eis und Schnee schneller (`glideFactor`,
rund 3 % bei 2000 m) und Ausdauer kostet mehr (`enduranceCost`, 1,18 bei 2400 m).

| Landschaft | Orte | Dorf |
|---|---|---|
| Hochalpen | Silberjoch (AUT), Gletschertal (SUI), Val Marmotte (FRA) | Chalets mit Balkon |
| Dolomiten | Torre Pallida, Cima Rosada (Abendrot), Campo Nebbia (alle ITA) | Chalets |
| Voralpen und Jura | Kaltenmoos (GER), Almrausch (AUT), Les Sapins (FRA), Zlata Dolina (SLO) | Höfe und Chalets |
| Talstadt | Eisenbach (SUI), Grünau (GER) | Chalets, Kirche |
| Nordischer Wald und See | Skogsvik, Havrelund (SWE), Koivuranta (FIN) | rote und gelbe Holzhäuser |
| Fjord | Blåfjell, Ytterhavn (NOR) | Holzhäuser am Wasser |
| Lappland | Kaamosvaara (FIN), Vaarakero (SWE) | wenige Holzhäuser, Geisterfichten |
| Tatra und Karpaten | Skalna Hala (POL), Skalní Sedlo, Bukový Hřeben (CZE), Jodłowa Polana (POL) | steile Holzhütten, Holzkirche |
| Pyrenäen | Col Pierre Sèche, Estany Blau (FRA) | Steinhäuser, Glockenturm |
| Rocky Mountains und Küste | Eagle Ridge (CAN), Cedar Flats, Hemlock Inlet (USA), Tidewater Peak (CAN) | Blockhäuser, Lodges, Silo |
| Japanische Alpen und Hügelland | Yukigamine, Kasumidake, Hoshigaoka, Fuyunomori (JPN) | Hallen mit geschwungenen Ziegeldächern, Pagode |
| Großstadt | Metropol Nord (GER), Lakefront City (USA), Kitamachi Dome (JPN) | Hochhäuser, Fernsehturm, Natriumlicht |
| Hochplateau | Mesa Alta, Basin Crest (USA) | Lodges, Scheune und Silo |

Die zwanzig Panoramen (`assets/textures/world/pano_*.png`; fünf alte und fünfzehn neue, gemalt mit
`tools/paint_resorts.py`) decken alle Landschaften ab. `ResortDressing` (`src/ResortDress.h`) kleidet die Umgebung jedes
Ortes an: Dorf, Hotels mit Werbetafeln, Liftlinien mit Masten, Seilen und Gondeln oder Sesseln, Wald mit der Baumart-
Mischung und der Baumgrenze des Ortes, Straßenlaternen und Flutlichtmasten, nachts mit beleuchteten Fenstern; eine
Strecke und der Kern der Anlage bleiben frei. Die Eishallen (`src/IceHall.h`: alte Holzhalle, moderne Stahlhalle,
Vereinshalle, dazu die Natureisbahn auf einem zugefrorenen See) bauen Dach, Lichtraster, Tribünen mit Publikum, Banden,
Transparente und einen Videowürfel um das Eis des Eisschnelllaufs, Shorttracks, Curlings und Eisstockschießens.

Die Vorschau zeigt Orte und Hallen, ohne das Spiel zu starten (Fenster unsichtbar, wenn `--quit-after` oder
`--screenshot` dabei sind):

    ColdGold --resort 7 --screenshot ort.png --shot-at 2 --shot-every 4 --quit-after 14   # Ort Nr. 7 (oder sein Schlüssel)
    ColdGold --resort all --screenshot orte.png --quit-after 600                          # alle Orte, ein Bild je Ort
    ColdGold --hall 1 --rink 0 --view 0 --screenshot halle.png --shot-at 2 --quit-after 4 # Halle 0 alt, 1 modern, 2 Verein, 3 See
    ColdGold --resort 3 --night --bench --quit-after 14                                   # Bildzeiten

## Werkzeuge

Bilder, Bäume, Musik und Stimmen sind lokal erzeugt und liegen fertig unter `assets/`; die Werkzeuge in `tools/` bauen
sie neu. Sie brauchen die lokalen Generatoren (FLUX.2 für Bilder, ACE-Step für Musik, Qwen3-TTS und Whisper für
Stimmen) und die gemeinsame GPU: vorher muss sie frei sein, `tools/gpu_queue.py` startet GPU-Arbeit erst dann
(`GPU_BELEGT.txt`, 24 GB frei). Ohne die Werkzeuge läuft das Spiel mit den vorhandenen Dateien.

| Werkzeug | |
|---|---|
| `tools/paint_world.py` | malt die Bergpanoramen und die Strukturkacheln mit FLUX.2 (lokal in WSL, wartet auf eine freie GPU); die Rohbilder liegen unter `tools/raw/world/` |
| `tools/make_world_textures.py` | macht daraus `assets/textures/world/pano_*.png` und `detail.png` (Himmel ausgestanzt, ringsum nahtlos, Kacheln nahtlos mit Reliefkarte); läuft ohne GPU neu. Fehlt ein Bild, rendert es die Berge aus einem fraktalen Höhenfeld bzw. erzeugt die Kachel prozedural |
| `tools/paint_resorts.py` | malt die fünfzehn Panoramen der Orte (Stadt, Fjord, Lappland, Japan, Rocky Mountains, Seen, Plateau, Dolomiten im Abendrot, Tatra, Karpaten, Pyrenäen, Hügelland, Tian Shan, Jura, Küstengebirge) mit FLUX.2, je drei Bilder; danach `make_world_textures.py --only panoramas --names ...` |
| `tools/make_hall_banners.py` | setzt die vierundzwanzig Hallentransparente in `assets/textures/hall/banners.png` (erfundene Geldgeber, Schrift Barlow) |
| `tools/make_boards.py` | setzt Banden, Transparente und Flaggen in `assets/textures/world/boards.png` (Schrift Barlow, nichts gemalt) |
| `tools/make_trees.py` | malt die Nadelbäume (Stamm und Rinde, Zweiglagen mit Nadeln und Schnee) mit FLUX.2 und legt sie zum Atlas zusammen; die Rohbilder und die Auswahl (`pick.json`) liegen unter `tools/trees_raw/` |
| `tools/make_music.py` | `tools/music.json` → ACE-Step → `assets/music/*.ogg`: Schleifen aus zwei Aufnahmen im Takt verkettet, Jingles in zwei Fassungen, alle auf eine Lautheit; `--check` misst Länge, Lautheit, Spitze und Löcher |
| `tools/make_voices.py` | `tools/voices.json` (Stimmbeschreibungen) und `tools/voice_lines.json` (Sätze) plus Zahlen, Plätze, Nationen, Medaillen, Sportarten → Qwen3-TTS → `assets/voice/de\|en/*.ogg`; jede Aufnahme wird zuerst entrauscht (Spektral-Gate), dann kommen Hochpass, beim Stadionsprecher zwei leise kurze Echos und beim Kommentator ein sehr sanfter Kompressor; `--levels` misst jede Datei (Rauschboden in den Pausen ≤ −55 dB, Spitze ≤ −1 dBFS) |
| `tools/check_voices.py` | hört die Aufnahmen mit Whisper ab und schreibt, was neu gesprochen werden muss (`make_voices.py --redo`) |
| `tools/menu_pictures.py` | nimmt die Bilder hinter dem Menü und auf den Sportkacheln im Spiel auf (`scout` sucht einen Augenblick, `render` macht die Bilder, `build` schreibt `assets/textures/menu`); über die GPU-Karte |
| `tools/snow_look.py` | nimmt jede Schneesportart bei gleichem Augenblick auf und misst den Schnee (Helligkeit, Umfang von dunkel bis hell, reines Weiß, Körnung, Formen von ein bis zwanzig Metern); `compare` stellt vorher und nachher nebeneinander, `check` läuft als Test `schnee_kurz` und schlägt an, wenn der Schnee flach weiß wird |
| `tools/stride_curves.py` | misst den Laufschritt aus Bewegungsaufnahmen (BVH) und schreibt ihn als Tabellen nach `src/StrideCurves.h` (Anlauf von Bob und Skeleton) |
| `tools/retarget_bvh.py` | überträgt BVH-Bewegungen (Kimodo, CMU, 100STYLE) auf das Quaternius-Skelett und schreibt `assets/models/quaternius/anim_library3.glb` aus `tools/anim_library3.json`; Kimodo-Clips mit `tools/kimodo_clips.sh` über die GPU-Karte, Kontaktbögen am Springer mit `tools/clip_sheets.py` (`--pose 9 --clip NAME`); alles in `docs/ANIMATIONEN.md` |

## Prüfungen

`ctest --preset msvc` (oder `.\build.ps1 -Test`) führt fünfzehn Prüfungen ohne Fenster aus; das Linux-Skript führt
sie vor dem Packen ebenfalls aus:

| Test | prüft |
|---|---|
| `jumping` | jede Schanze mit Computerspringern aller Stärken auf allen Schwierigkeiten: Weiten, Stürze, Punkte; das Absprungfenster mindestens drei Bilder, ohne V deutlich kürzer, die Spur ohne Eingriff ruhig, die Kosten einer Luke; der Absprung durch Loslassen (zur rechten Zeit losgelassen perfekt, tiefere Hocke beim Halten, das Antippen am Start springt nicht, ein kurzes Antippen an der Kante schon); die Trainingsschleifen (die Absprungschleife beginnt drei Sekunden vor der Kante und erreicht die Kante so schnell wie ein ganzer Anlauf, die Landungsschleife 2,5 s vor dem Schnee, ein Druck zur rechten Zeit ist perfekt bzw. ein sauberer Telemark; Bestwert, Schnitt und perfekte einer Serie); das Teamspringen (acht Teams, Summen, Namen), zwei Spieler im Wettkampf, die Kombination mit einem Durchgang; die Tagesaufgaben der Sportarten: Ort, Seed und Geschlecht stehen für ein Datum fest, verschiedene Sportarten und Tage geben verschiedene Werte, jede Sportart mit Tagesaufgabe liegt im Menü |
| `downhill` | jede Piste und jeder Riesenslalom mit dem Computerfahrer: alle Tore, Zeit, Spitze, Zwischenzeiten; mindestens zwölf Pisten mit eindeutigem Namen, ihr Ort im Pool, Gefälle ab 400 m (Riesenslalom 160–320 m, Lauf 62–90 s); ein grober Spieler (nur links, rechts oder nichts, Hocke an oder aus, jede Aktion 0,10–0,15 s nach dem Blick, im Riesenslalom jeder Tipp ±0,1 s und 4 % vergessen) kommt auf Einsteiger und Normal auf jeder Piste ohne Sturz und ohne verpasstes Tor ins Ziel und landet im Feld (Abfahrt Einsteiger etwa 112 %, Normal 107 %, Riesenslalom 105 % der Computerzeit); wer nach dem Start nichts tut, fährt langsamer oder verpasst Tore |
| `bob` | jede der vierzehn Bahnen: der Eiskanal kommt sich nirgends näher als 14 m, 1,2–1,8 km lang, jede in einem eigenen Ort des Pools (mit Ortsspalte), Bob, Skeleton und Rodeln kommen ohne Sturz ins Ziel, das Rodeln schneller als das Skeleton; ein grober Spieler (nur Tipps in den Ringen von Anschub und Kurven, jeder ±0,14 s daneben, 3 % vergessen, kein Stick) kommt in allen drei Sportarten auf Einsteiger und Normal auf jeder Bahn ohne Sturz ins Ziel und landet im Feld (Einsteiger etwa 103 %, Normal 104 % der Computerzeit); wer nach dem Start nichts tut, ist 20–30 % langsamer |
| `curling` | Draws treffen ihr Ziel, beide Drallrichtungen curlen gleich weit, Wischen trägt, ein Takeout räumt, Stöße erhalten den Impuls, Hog-Line und Zählung; dazu zwei ganze Computerspiele; alle sechzehn Bahnen (Orte, Hallenart, Eis: Draws treffen ihr Ziel, der Drall bleibt in der Spanne) und ein simulierter grober Spieler (erster Schussvorschlag des Skips, Tippen ±0,15 s, Wischen auf Zuruf mit Reaktionszeit): auf Einsteiger gewinnt er einen fairen Anteil der Spiele, auf Normal ist er konkurrenzfähig, wer nichts tut, verliert deutlich |
| `race` | das Rennfeld nach Schwierigkeit, zwei Spieler abwechselnd, Sturz, Wertung, Podest; der Wettkampf mit zwei Springern |
| `biathlon` | jede Runde: Länge, Steigung, Anstiege, Kurvenradien, der Schnee liegt nirgends über der Loipe, kein Weg durch die Banden; das Rennen des Computerläufers mit Puls und Zeit; das Kombinationsrennen und die Startabstände der Verfolgung; die 15 Stadien (eigener Ort des Pools je neues Stadion, Nächte, Nebel oder Schnee, verschiedene Umrisse), die Staffel (Etappenzeit, drei Orte), der Atem des Fadenkreuzes (am ruhigen Moment weniger Schwanken als auf dem Höhepunkt) und die Reserve-Patronen; ein grober Spieler (Takt des Rings ±0,12 s, Luft anhalten bei erscheinendem Ring, Schuss im Ring ±0,12 s, nie ein feiner Stickwinkel) läuft auf Einsteiger und Normal jedes Stadion zu Ende und liegt auf Normal im Mittelfeld (Fehlschüsse eingerechnet), wer nichts tut, kommt nie ins Ziel; Langlauf-Sprint: 14 Strecken (Länge 1,2–1,8 km, Kurven, Banden, Schnee), der Windschatten trägt weiter, die Stärke der Computerläufer trifft ihre Zeit, ein grober Spieler läuft jede Strecke zu Ende, liegt in der Qualifikation im Mittelfeld und qualifiziert sich meist, wer nichts tut, wird Letzter |
| `settings` | Rekorde, Erfolge (jede id einmal, in Großbuchstaben, mit deutschem und englischem Text, zwei bis drei je neuer Sportart und ein Sieg), Optionen (auch der Absprung durch Loslassen), Statistik, Rekordverläufe und die Ausrüstung überstehen Schreiben und Lesen; alte, nummerierte Rekorde finden ihre Schanze, Piste oder Bahn; die Gamepad-Belegung, Totzone und Empfindlichkeit kommen zurück, der Stick ab Werk wie bisher, die Controller-Arten und Knopfnamen |
| `slalom` | jeder Hang und beide Kurssetzungen: Höhe 160–220 m, 55–70 Tore, alle Figuren, der Computer kommt sauber durch; ein grober Spieler (nur volle Ausschläge, 0,15–0,25 s Reaktion, ±0,15 s neben dem Takt) kommt auf Einsteiger und Normal jede Strecke ohne ausgelassenes Tor hinunter, auf Profi meist, und liegt nur wenige Prozent hinter dem Computer, wer nichts tippt, kommt nie ins Ziel, die Bestzeit des Felds auf jeder Schwierigkeit 45–60 s je Lauf, beide Läufe zählen zusammen, der 2. Lauf in umgekehrter Reihenfolge der besten 30; Parallelslalom: beide Kurse gleich schnell, 20–25 s, der Turnierbaum vergibt alle sechzehn Plätze, zwei Spieler treffen sich frühestens im Finale; Trainingsschleife: ein Spieler genau im Takt hat auf jeder Schwierigkeit einen perfekten Versuch, ein sehr später (0,25–0,45 s) und einer, der nichts tippt, nicht |
| `skicross` | jede Strecke: Länge, Höhe und Laufzeiten auf jeder Schwierigkeit, jeder Lauf mit vier Platzierten und ohne Festgefahrene, der Turnierbaum eines ganzen Wettkampfs; kein Fahrer steckt im anderen, auch nicht in einem zusammengeschobenen Pulk; dass sich die Fertigkeiten lohnen: der Start im Takt, das Pumpen, das Vorspringen, der Windschatten; Startschleife: sechs Schläge genau auf dem Takt sind perfekt, 0,2 s zu spät und kein Druck nicht; drei und vier Spieler in einem Lauf, alle vier ins Ziel und gewertet |
| `skating` | jede Eisschnelllauf-Strecke (Männer und Frauen): die Zeit des besten Computerläufers im Profibereich, die Beine erst im Schlussspurt sauer, die Spanne des Feldes, die Rundenzahl, die Bahnwechsel, beide Bahnen gleich lang und der versetzte Start; der Massenstart mit 14 Läufern: Siegerzeit, Rundenzahl, alle gewertet, die Sprint- und Schlusspunkte (157) bei den Richtigen; Teamverfolgung: Zeit eines Teams allein, Wechsel je Runde; Shorttrack auf allen drei Strecken: ein ganzer Wettkampf aus Vorläufen bis zu den Finals, die Siegerzeit im Profibereich, die Runden ergeben die Strecke, jeder Läufer genau einmal platziert, es wird überholt, Stürze und Strafen in Grenzen; Startschleife: im Takt abgedrückt ist perfekt und auf 100 m schneller als ein Drittel Takt zu spät, ohne Abdruck kommt keiner an; **die Antippen des Spielers**: ein grober Spieler (nur Antippen, kein Stick, 0,125 s neben dem Takt, ein paar ausgelassene Takte) kommt auf jeder Strecke auf Einsteiger und Normal ohne Disqualifikation an und liegt auf Normal in der Mitte des Computerfeldes (Massenstart: im Pulk), einer im Takt (mit Sprint am Ende) auf den Paarstrecken weit vorn und vor dem groben, einer, der nichts tut, kommt nicht an, und auf Profi kann ein sehr schlechter Spieler nach einer Warnung disqualifiziert werden; Shorttrack mit drei und vier Spielern: alle im selben Vorlauf und zusammen, solange sie weiterkommen, jeder Läufer genau einmal platziert; ein grober Spieler im Shorttrack (Antippen, Hand und Ring im Takt, ohne Stick) kommt auf allen Strecken auf Einsteiger und Normal ohne Strafe und Sturz durch einen Vorlauf und liegt auf Normal im Mittelfeld |
| `snowboard` | Big Air und Halfpipe: die Trickwerte, die Richterwertung (höchste und niedrigste gestrichen, ein Sturz unter 36), die Drehung im Zähler (am Zähler losgelassen landet auf dem Ziel, 0,12 s zu spät bleibt nah dran), die Regel der zwei besten Läufe in verschiedenen Richtungen; je Anlage Tempo, Flugzeit und Landung des guten Sprungs, ein grober Spieler (Ring ±0,12 s, Loslassen ±0,12 s) landet auf Einsteiger und Normal fast alles und liegt auf Normal im Mittelfeld, wer nichts tut, wird Letzter; der Computerfahrer steht alle Sprünge; Halfpipe: vierzehn Rinnen (Wand, Länge, Tag/Nacht/Schnee/Abendrot), der Lauf eines groben Spielers kommt durch alle Tricks, das Pumpen im Takt gibt höhere Sprünge |
| `freestyle` | Aerials und Buckelpiste mit simuliertem grobem Spieler (Tippen nur an den Ringen, bis 0,12 s daneben): jeder der vierzehn Orte und fünfzehn Pisten, Einsteiger und Normal stehen fast alle Sprünge, auf Normal Mittelfeld in der Quali, wer nichts tut bleibt deutlich dahinter; außerdem Aerials: die DD-Tabelle (alle elf Sprünge gegen die FIS-Tabelle, Männer und Frauen), die Richtersumme (höchste und niedrigste gestrichen, Mitte mal DD), der gehaltene Salto dreht im Tempo seiner Form (abzüglich des Anlaufens), offen läuft er aus, der Computer steht alle elf Sprünge sauber; Buckelpiste: Länge 220–280 m und Neigung 24–31° jeder Piste, die Wertung (Schwünge, Sprünge mal DD, Zeitpunkte 0–20), der Computerfahrer kommt in 22–30 s ohne Fehler ins Ziel, steht beide Sprünge, bleibt im Takt; ein paar Hundertstel neben dem Takt kosten deutlich Schwungnoten; Landungsschleife (rechtzeitig öffnen perfekt, eine Viertelsekunde zu spät und nie nicht) und Buckelschleife (Knie im Takt perfekt auf jeder Piste, 0,12 s daneben und nie gehoben nicht) |
| `skimo` | die Höhe und Länge der Strecken, die Zeit der Besten auf jeder Strecke und Schwierigkeit, die Runden eines ganzen Wettkampfs, die jeden platzieren, der Computer kommt ins Ziel, die Wechsel lassen sich nicht überspringen |
| `eisstock` | die Wertung in beiden Arten (offiziell: ein Punkt je Stock bis 4; klassisch: 3 + 2 je weiterem Stock bis 9; Gleichstand, ungültige Stöcke jenseits der Linie), die Reihenfolge der Würfe, Stöße (Impuls erhalten, keine Energie dazu, die leichte Daube fliegt davon), ein Schuss räumt einen Stock von der Daube, gesetzte Stöcke treffen auf glattem Eis ihr Ziel, die Wellen im Eis lenken nur wenig ab, drei ganze Computerspiele über sechs Kehren (zwei offiziell, eines klassisch) (jeder Stock geworfen, Punkte stimmen, kein Stock liegt im anderen, der beste Computer schlägt den schwächsten), die Punkte des Zielschießens; alle fünfzehn Orte (Orte, Hallenart, Eis) und ein simulierter grober Spieler (erster Vorschlag des Moars, Loslassen ±0,15 s neben der Marke) auf Einsteiger, Normal und Profi: Einsteiger gewinnt einen fairen Anteil, Normal ist konkurrenzfähig, wer sofort loslässt, verliert deutlich; Gewichtsschleife: das richtige Ausholen bleibt an der Daube, ein Fünftel kürzer, ein Viertel länger oder sofort loslassen nicht |
| `resorts` | der Ortspool: eindeutige Schlüssel, bekannte Nationen, gültige Landschaft und Dorf, jede Panoramadatei da und von einem Ort gebraucht, jede Landschaft mit mindestens zwei Orten, die dünne Luft macht schneller und die Ausdauer teurer |
| `career` | drei ganze Karrieren (Allrounder, Skispringer, Bobfahrer) mit erfundenen Ergebnissen über zehn Saisons: Ruhestand nach der zehnten, Form, Stufen und Wirkungen in ihren Grenzen, Kalender mit WM und Spielen, jeder Ort gibt es, Speichern und Laden ergibt dieselbe Karriere |

Rekorde stehen in der Einstellungsdatei unter dem Namen der Schanze, Piste oder Bahn (`record:hill:Silberkamm:distance`).
Neue Strecken können also an jeder Stelle der Listen dazukommen.

Bis Version 0.1.0 hieß das Spiel **Weitflug**. Einstellungen, Rekorde, Erfolge und Geisterfahrten liegen jetzt unter
`%APPDATA%\ColdGold` (Linux: `~/.config/coldgold`). Gibt es dort noch keine, liest das Spiel einmal die alte Datei aus
`Weitflug` bzw. `weitflug` und speichert danach unter dem neuen Namen.

## Prüfwerkzeuge

Alle laufen im unsichtbaren Fenster, mit eigener Einstellungsdatei im Datenordner (`APPDATA` setzen, um deine zu schonen),
und speichern nichts.

- **Dauerlauf** `ColdGold --soak 60 --mute --log soak.csv`: jede der 20 Sportarten in der Demo, 150 s je Abschnitt, der Ort
  wechselt bei jedem Umlauf; je Abschnitt zwei Zeilen: `live` (Bildzeiten, Speicher und OpenGL-Objekte mitten im Lauf) und
  `idle` (drei Bilder nach dem Abbau: was die Sportart zurückgelassen hat). Wächst `idle` Umlauf für Umlauf, fehlt eine
  Freigabe; die letzte Zeile gibt den Trend je zehn Minuten ab dem zweiten Umlauf.
- **Zufallsspieler** `powershell -File tools\fuzz.ps1 -Seeds 20 -Seconds 180`: je Startwert ein Lauf (schneller als die
  Echtzeit, 30 Schritte je Sekunde); alle 40 s (oder nach 30 s ohne Bildwechsel) übernimmt ein Spieler, der nur ins
  Hauptmenü will (Zurück, Pause → „Zum Menü“, Bestätigen); kommt er in 40 s nicht an, ist es ein **Hänger**. Dazu die
  Prüfung auf ungültige Zahlen in Kamera und Springer. Ein Lauf kurz: `ColdGold --fuzz 20 7 --mute`; im ctest `fuzz_kurz`.
- **Bildvergleich** `python tools/sweep.py render ORDNER` (jede Sportart an zwei Orten: Start, Mitte, Ziel; dazu englisch
  bei 1280 × 720; jede Menüseite deutsch und englisch bei 1280 × 800 und 1280 × 720), dann
  `python tools/sweep.py compare REFERENZ ORDNER`: wahrnehmungsnah (verkleinert und weichgezeichnet; als verändert gilt, was
  auf mehr als 3 % der Fläche deutlich abweicht) mit `report.csv` und Kontaktbögen (Referenz | neu | Unterschied) der
  veränderten Bilder; `update` übernimmt die neuen als Referenz. Texte, die breiter sind als ihr Kasten oder das Fenster, schreibt
  das Spiel dabei nach `ORDNER/_too_wide.tsv` (Umgebungsvariable `COLDGOLD_FIT_LOG=DATEI`, `src/Ui.cpp`). Die Referenz von master liegt unter
  `G:\Tools\Games\SkiJump-sweep-ref\master`.
- **Bewegungs-Prüfstand** `python tools/motion_bench.py run ORDNER [--only slalom,bob] [--from S --every S --to S]`: lässt jede
  Sportart vom Computer fahren, sieht den Athleten von hinten, links, vorn und rechts an (ein Kontaktbogen je Sportart) und
  misst seine Gelenke in jedem Bild: wie weit ein gebeugtes Knie neben der Richtung des Fußes steht, wie weit ein Fuß am Boden
  rutscht, Rucke von Bild zu Bild und Knochen, die länger werden. `report ORDNER [--events]` wertet noch einmal aus. Das Spiel
  schreibt dafür mit gesetzter Umgebungsvariable `COLDGOLD_BENCH=DATEI.csv` (`src/MotionProbe.cpp`) und läuft dann mit festen
  60 Schritten je Sekunde.
- **Bildprüfung ohne Referenz** `python tools/sweep.py check ORDNER` (Menüs und vier Sportarten frisch gerendert, jedes Bild für sich: nicht einfarbig, nicht zu dunkel oder hell, richtige Größe, kein eingefrorenes Bild); im ctest `bild_kurz` (braucht Python 3 mit numpy und Pillow).
- **Schneeprüfung** `python tools/snow_look.py check ORDNER`: rendert Auslauf der Schanze, Abfahrt, Skibergsteigen und Aerials und
  misst den Schnee; fällt durch, wo ihm Formen oder Umfang fehlen oder er rein weiß wird. Im ctest `schnee_kurz` (braucht die
  Grafikkarte, Python 3 mit numpy und Pillow).
- **Store-Bilder und Trailer** `python tools/store_shots.py [--clean]` (rund 20 ausgesuchte Bilder in 1920 × 1080 nach
  `dist/store/`; `--clean` nimmt sie im Fotomodus ohne Einblendungen; `--scout NAME` zeigt eine Szene als Bildserie, um ihren
  Augenblick zu finden) und `python tools/trailer.py [--film gameplay]` (nimmt Szenen mit dem Ton des Spiels auf und setzt mit
  ffmpeg `dist/trailer.mp4` oder `dist/gameplay.mp4` zusammen, 1920 × 1080 mit 60 Bildern je Sekunde). Beide laufen mit
  unsichtbarem Fenster und eigenem Einstellungsordner; die Szenentabellen stehen oben in den Dateien. `python
  tools/store_card.py` macht aus den Bildern das Titelbild für itch.io, das Vorschaubild für GitHub
  (`docs/social-preview.jpg`), die YouTube-Vorschaubilder und die Schlusskarte. Die Texte (DE/EN) stehen in `docs/store/`.
- **Steam-Input-Dateien** `python tools/make_steam_input.py` (siehe `docs/STEAM.md`).

## Leistung

`powershell -File tools\bench.ps1` (Windows) bzw. `bash tools/bench.sh ./ColdGold` (Linux, Steam Deck) lässt jede
Disziplin mit dem Computer auf allen drei Grafikstufen laufen und gibt mittlere und langsame (95 %, 99 %) Bildzeiten
aus. Auf dem Entwicklungsrechner (1280 × 800) liegen alle Disziplinen auf „hoch“ zwischen 0,8 und 2,5 ms pro Bild.

Mit der Umgebungsvariable `COLDGOLD_GPU_TIMES=1` gibt das Spiel beim Beenden zusätzlich die Zeit des Grafikchips je
Arbeitsschritt aus (Schatten, weite Schatten, Spiegelung, Szene, Kantenglättung, Umgebungsverdeckung, Strahlen,
Leuchthöfe, Bild), gemittelt über alle Bilder; die Bäume stehen für sich (`trees`, `treesShadow`, `treesFar`), das
Fernsehbild der Videowand als `tv` und `treesTv`.

Beim Laden einer Sportart steht die Sendetafel statt eines eingefrorenen Menüs, und sie bleibt über den ersten Bildern
stehen, in denen der Grafiktreiber noch einrichtet. Alle Shader werden beim Start einmal klein gezeichnet, damit der
Treiber sie nicht erst mitten im Rennen fertigstellt. Die Eisspiegelung im Bob zeigt nur noch den nahen Kanal (Wände,
Schlitten, Mannschaft, Lampen bis 16 m um den Schlitten). Der Computer beim Eisstockschießen plant seine Würfe auf einem
eigenen Thread voraus; das Bild läuft dabei weiter, der Moar zeigt die Linie, sobald der Plan steht.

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

Nach der zweiten Grafikrunde (Umgebungsverdeckung, Sonnenstrahlen, Eisspiegelung, Multisampling, weite Schatten)
am 11. 12. 2026 auf „hoch“ gemessen, mittlere Bildzeit und die langsamsten 1 % in ms:

| Disziplin | Mittel | 99 % | | Disziplin | Mittel | 99 % |
|---|---|---|---|---|---|---|
| Skispringen | 6,0 | 7,2 | | Skicross | 6,0 | 6,8 |
| Skispringen (Flutlicht) | 6,1 | 7,4 | | Eisschnelllauf | 5,8 | 6,4 |
| Abfahrt | 6,4 | 7,7 | | Shorttrack | 5,9 | 6,5 |
| Bob | 8,0 | 10,3 | | Aerials | 5,0 | 6,5 |
| Curling | 6,7 | 7,7 | | Buckelpiste | 5,8 | 6,4 |
| Biathlon | 4,8 | 5,5 | | Skibergsteigen | 6,6 | 8,1 |
| Slalom | 5,0 | 5,6 | | Eisstockschießen | 5,1 | 6,5 |

Auch bei 90 Hz (11,1 ms) bleibt damit jede Disziplin im Takt; am knappsten ist der Bob mit seiner Eisspiegelung.

**Steam Deck am 15. 12. 2026 (1280 × 800, `--bench`, Grafikchip voll ausgelastet), „hoch“ gegen „mittel“**, mittlere
Bildzeit und die langsamsten 1 % in ms, dazu die Zeit des Grafikchips je Bild; „mittel“ braucht 33–43 % weniger:

| Disziplin | hoch Mittel | hoch 99 % | mittel Mittel | mittel 99 % | weniger |
|---|---|---|---|---|---|
| Skispringen | 6,71 | 7,68 | 3,94 | 4,81 | 41 % |
| Abfahrt | 6,41 | 7,38 | 4,08 | 4,83 | 36 % |
| Bob | 6,53 | 9,14 | 4,06 | 5,82 | 38 % |
| Curling | 6,48 | 7,55 | 4,10 | 5,27 | 37 % |
| Riesenslalom | 6,34 | 7,26 | 3,98 | 4,66 | 37 % |
| Skeleton | 6,26 | 8,89 | 3,92 | 5,64 | 37 % |
| Biathlon | 5,07 | 6,31 | 3,18 | 4,16 | 37 % |
| Rodeln | 6,32 | 8,55 | 3,90 | 5,34 | 38 % |
| Slalom | 5,70 | 6,37 | 3,61 | 4,01 | 37 % |
| Parallelslalom | 6,47 | 7,93 | 4,34 | 5,52 | 33 % |
| Skicross | 6,11 | 7,16 | 3,77 | 4,49 | 38 % |
| Eisschnelllauf | 6,11 | 7,43 | 3,98 | 5,07 | 35 % |
| Shorttrack | 7,11 | 9,97 | 4,36 | 6,28 | 39 % |
| Aerials | 5,10 | 6,43 | 3,26 | 4,48 | 36 % |
| Buckelpiste | 6,75 | 7,13 | 3,88 | 4,31 | 43 % |
| Skibergsteigen | 7,09 | 7,82 | 4,62 | 5,35 | 35 % |
| Eisstockschießen | 5,35 | 6,07 | 3,33 | 3,90 | 38 % |

Bei 60 Bildern pro Sekunde (der Voreinstellung des Decks) nimmt der Chip des Decks im Bob auf „hoch“ 5,7 W, auf „mittel“
4,9 W (Skibergsteigen 6,3 W und 5,3 W), gelesen aus `/sys/class/hwmon/hwmon7/power1_average`.

Der Bob zeichnet von nah nach fern (Schlitten, Wände, Tribünen, Wald, zuletzt Boden und Eis): was sie verdecken, wird nicht
erst schattiert und dann überdeckt. Das Bild bleibt gleich, die langsamsten 1 % im Bob fielen auf „hoch“ von 10,5 auf
9,1 ms (Skeleton 10,1 auf 8,9, Rodeln 9,6 auf 8,6), 1,9 ms unter den 11,1 ms eines 90-Hz-Bildes.

**Steam Deck am 24. 12. 2026 (1280 × 800, `--bench`, Grafikchip voll ausgelastet, „hoch“): 0.5.0 gegen 0.5.1**, mittlere
Bildzeit und die langsamsten 1 % in ms. Der neue Schnee und das Flutlicht von 0.5.0 hatten Zeit gekostet (die Buckelpiste
schaffte nachts keine 90 Bilder pro Sekunde mehr); 0.5.1 rechnet dasselbe Bild sparsamer:

| Disziplin | 0.5.0 Mittel | 0.5.0 99 % | 0.5.1 Mittel | 0.5.1 99 % | weniger |
|---|---|---|---|---|---|
| Skispringen | 7,54 | 10,07 | 6,75 | 9,04 | 10 % |
| Skispringen (Flutlicht) | 9,31 | 12,21 | 7,81 | 10,60 | 16 % |
| Abfahrt | 7,72 | 8,76 | 7,02 | 7,96 | 9 % |
| Bob | 7,85 | 9,30 | 7,00 | 7,83 | 11 % |
| Curling | 7,65 | 8,38 | 6,70 | 7,35 | 12 % |
| Riesenslalom | 7,91 | 9,02 | 7,12 | 8,04 | 10 % |
| Skeleton | 7,61 | 8,87 | 6,82 | 8,02 | 10 % |
| Biathlon | 6,53 | 7,51 | 6,07 | 6,97 | 7 % |
| Biathlon (Flutlicht) | 8,81 | 10,16 | 7,70 | 9,24 | 13 % |
| Rodeln | 7,58 | 10,52 | 7,23 | 9,74 | 5 % |
| Slalom | 7,86 | 8,48 | 7,41 | 7,97 | 6 % |
| Slalom (Flutlicht) | 8,25 | 9,04 | 7,66 | 8,27 | 7 % |
| Parallelslalom | 7,62 | 10,13 | 7,18 | 9,42 | 6 % |
| Skicross | 7,51 | 9,30 | 6,99 | 8,43 | 7 % |
| Eisschnelllauf | 7,47 | 8,38 | 6,93 | 7,83 | 7 % |
| Shorttrack | 8,08 | 10,23 | 7,57 | 9,46 | 6 % |
| Aerials | 8,28 | 10,04 | 7,28 | 8,63 | 12 % |
| Buckelpiste | 9,17 | 9,76 | 8,21 | 8,86 | 10 % |
| Buckelpiste (Flutlicht) | 11,49 | 12,28 | 10,07 | 10,69 | 12 % |
| Skibergsteigen | 8,56 | 9,54 | 7,78 | 9,03 | 9 % |
| Eisstockschießen | 5,96 | 6,61 | 5,49 | 6,13 | 8 % |
| Langlaufsprint | 6,57 | 7,29 | 6,15 | 7,19 | 6 % |
| Big Air | 5,13 | 8,30 | 4,72 | 7,31 | 8 % |
| Halfpipe | 6,39 | 9,44 | 5,93 | 8,81 | 7 % |
| Boardercross | 7,60 | 9,87 | 7,14 | 9,29 | 6 % |
| Slopestyle | 6,13 | 7,61 | 5,64 | 6,74 | 8 % |
| Eiskunstlauf | 6,37 | 8,18 | 5,99 | 7,93 | 6 % |

Damit bleibt jede Strecke auch in den langsamsten 1 % unter den 11,1 ms eines 90-Hz-Bildes; am knappsten ist die Buckelpiste
bei Nacht. Voreingestellt sind auf dem Deck 60 Bilder pro Sekunde (Optionen, „Bildrate“). Was es brachte, wurde mit
Shader-Varianten gemessen, in denen je ein Teil fehlt: die Lampenschleife (ohne `continue`, siehe `floodPools()` in
`src/Shaders.h`), das Rauschen aus einer Textur, die Bäume mit Flutlicht je Eckpunkt.

**Ladezeiten.** `COLDGOLD_LOAD_TIMES=1` zeigt, wohin sie gehen. Was nur von seinen Eingaben abhängt, liegt nach dem ersten
Start im Einstellungsordner unter `cache/` (unter einem Hash der Eingaben, ohne Datei oder bei einer beschädigten wird
es neu gemacht): die sechs Vereinfachungen der Zuschauerkörper und die zugeschnittenen Bewegungsclips der Figuren aus den
beiden Bibliotheken (14 MB); beim ersten Start laufen diese Arbeiten auf mehreren Threads nebeneinander. Gelände und
Abfahrtsstrecken rechnen jeden Gitterpunkt nur einmal. Steam Deck, Start bis die ersten Bilder des Menüs fertig sind,
und eine Sportart betreten (ohne das Menü schon geladen zu haben, also mit dem Zuschauer-Bausatz davor):

| | vorher | nachher (erster Start) | nachher (danach) |
|---|---|---|---|
| Start bis zum Menü | 3,18 s | 1,87 s | 1,19 s |
| davon Zuschauer-Bausatz (im ersten Bild) | 1,39 s | | 0,30 s |
| Abfahrt betreten (nach dem Menü) | 632 ms | | 256 ms |
| Riesenslalom betreten | 313 ms | | 130 ms |
| Biathlon / Skibergsteigen / Skicross betreten | 389 / 310 / 278 ms | | 394 / 311 / 273 ms |
| Bob / Skeleton / Rodeln / Slalom betreten | 207 / 201 / 207 / 186 ms | | 208 / 204 / 206 / 192 ms |
| alle übrigen Sportarten betreten | höchstens 130 ms | | höchstens 130 ms |

## Fernsehbild und Zeremonien

Alle Sportarten teilen sich die Präsentation (`Broadcast`, `Ceremony`, `Opening`, `Highlights`, `Rumble`):

- **Siegerehrung** (etwa 15 s): Kamerafahrt von oben herab aufs Podest, ein tiefer Blick an den steigenden Flaggen hoch, dann Schnitte auf Bronze, Silber und Gold (oder dich); die Drei tragen ihre Nationsanzüge, bekommen Blumen und Medaillen, nachts steigen Feuerwerksraketen. Bei Mannschaftsformaten (Teamspringen, Team-Verfolgung, Mixed-Staffel, Skicross-Team) stehen zwei bis drei Athleten einer Nation auf jeder Stufe, die Einblendung nennt das Team und seine Mitglieder. Musik: die eigene Fanfare und die Siegerehrungsmusik (keine echte Hymne). Vorschau: `--podium [--podium-team 1..3] [--weather N]`.
- **Eröffnungsfeier** der Winterspiele (46 s, jede Taste überspringt): Kranflug ins Stadion des Gastgeberortes (Abend oder Flutlicht, sein Panorama), Einmarsch der Nationen mit Flaggenträgern, der Fackelläufer die Treppe hinauf, das Feuer wird entzündet (Fanfare, Feuerwerk), Flug hoch über die Berge, während die Wettkämpfe genannt werden. Eigene Gestaltung, keine olympischen Zeichen. Vorschau: `--opening`.
- **Rückblick** (`--highlights`): am Ende der Winterspiele und der Weltcup-Saison ein Zusammenschnitt (30–60 s) der besten Momente der Sitzung: Rekorde, Siege, Fotofinishs, perfekte Takte, Spitzentempo. Das Spiel hält das Bild des Augenblicks fest, wenn der Kommentator ihn meldet; der Schnitt schiebt es langsam heran, mit Wiederholungs-Marke, Einblendung, Schnittband und Zahl, dann eine Bilanz. Jede Taste überspringt.
- **Athletenkarte**: zu Beginn jedes Rennens (Abfahrt, Riesenslalom, Slalom, Parallel, Bob, Skeleton, Rodeln, Skicross, Biathlon, Langlauf-Sprint, Eisschnelllauf, Shorttrack, Skibergsteigen) stellt dich das Fernsehen vor: Flagge, Name, Alter, Startnummer, Bestzeit des Ortes (Abfahrt, Riesenslalom, Bob, Skeleton, Rodeln) und der Weltcupstand in Saison und Karriere.
- **Zwischenzeiten** als Banner oben mit Differenz zum Führenden (grün vorn, rot hinten): Abfahrt, Riesenslalom, Bob/Skeleton/Rodeln, Langlauf-Sprint (der erste im Lauf ist der Führende) und Skibergsteigen (an den Wechseln). Eine Sportart meldet nur `SplitBoard::player()`.
- **Dynamische Musik**: vor dem Start ruhig, beim Start fast still, dann wächst die Stadionmusik mit dem Lauf und mit dem, was geschieht (Tempo, Flug, Überholen, knapp); ein Fotofinish bekommt einen Akkordstoß, Rekord und Sieg ihre Fanfare, nach einem Sieg spielt die Musik heller. Pegel prüfen: `--race-test datei.wav`.
- **Rumble** hat ein kleines Vokabular (`haptic()` in `Rumble.h`: Start, Absprung, perfekter Takt, Kontakt weich/hart, Landung weich/hart, Sturz, Ziel, Sieg, Rekord), in allen Sportarten gleich; nie in der Demo, nie bei ausgeschalteter Vibration.

## Grafik und Ton

- Die Athleten sind MetaHumans (Epic Games; ein Mann und eine Frau, `docs/KOERPER.md`) im Rennanzug, mit Rennhelm (Schale mit
  Ohrenklappen und Kinnriemen), Brille und Ski; die Grundkörper von Quaternius (CC0) bleiben als Rückfall
  (`COLDGOLD_BODY=quaternius`) und für ihr Skelett, auf dem alle Bewegungen laufen. Nach dem Lauf, bei der Siegerehrung und am Rand spielen Clips der dritten Bewegungsbibliothek
  (`docs/ANIMATIONEN.md`) über der Haltung der Sportart. Die Bewegungen der
  Sportart (Hocke, Absprung, V-Stil, Telemark, Skating, Anlauf am Bob) werden aus der Physik heraus am Skelett
  gesetzt: Hüfte platzieren, Wirbelsäule drehen, Arme und Beine per Zwei-Knochen-IK. Darunter läuft ein
  Motion-Capture-Clip für die Lebendigkeit.
- Details am Athleten und im Licht: Lätzchen über dem Anzug, vorn und hinten, mit Startnummer, Flagge und den Farben der
  Nation (Skispringen im Wettkampf, Abfahrt, Riesenslalom, Siegerehrung); in der Kälte sieht man den Atem (ruhig auf
  dem Balken und im Starthaus, schnell und groß nach der Landung und im Ziel); nach einem Sturz bleibt Schnee an den
  Stellen des Anzugs, mit denen du im Schnee lagst, bis zum nächsten Sprung oder Lauf; nachts zeichnen die Flutlichter
  weiche Lichtkegel in den Dunst und den fallenden Schnee.
- Gelände, Schanze, Wald, Dorf und Publikum werden aus dem Schanzenprofil erzeugt, Pisten, Loipen und Eiskanäle aus
  ihrem Verlauf.
- Wald: Fichten, Tannen, junge Fichten und hier und da eine abgestorbene Fichte, jede mit Stamm und Rinde, Lagen von
  Zweigen mit Nadeln und Schnee darauf (gemalt mit FLUX.2, `tools/make_trees.py`), oben eine Spitze mit dem
  Leittrieb. Von unten sieht man die dunkle Unterseite der Zweige ohne Schnee. In der Nähe stehen die Bäume als
  echte Formen da, weiter weg als Bild derselben Form, das beim Start aus ihr gerendert wird und sich zum Betrachter
  dreht; dazwischen gehen beide Punkt für Punkt ineinander über (auf „hoch“ bis 42 m, „mittel“ 28 m, „niedrig“
  21 m). Die Bäume wiegen sich weiter im Wind, und ihr Schatten ist ihr Umriss zur Sonne hin (um den Athleten mit
  den Lücken zwischen den Zweigen); die Zweige vor diesem Umriss liegen in der Sonne, die dahinter im Schatten.
- Bergpanoramen: Hinter dem fernen Gelände jedes Austragungsorts steht ringsum ein Alpenpanorama – Hochalpen
  mit Gletschern und Felswänden, sanfte Voralpen mit Wäldern, Dolomitentürme, ein breites Tal und ein nordisches
  Fjell. Jeder Ort hat seines, sein Fuß steht genau am Rand der fernen Berge, so dass nichts schwebt. Das Panorama
  wird wie die Szene beleuchtet: rosa Alpenglühen am Abend, nachts nur der Mond auf dem Schnee, bei Schneefall und
  grauem Himmel bleiben nur blasse Umrisse im Dunst, bei Nebel im Tal ragen die Gipfel aus einem weißen Nebelmeer;
  Wolkenschatten ziehen auch über die fernen Hänge, und das Eis spiegelt die Berge.
- Oberflächen: Feine Struktur ohne eigene Texturkoordinaten, aus drei Richtungen aufgelegt (triplanar) und mit
  Reliefkarte: Schneekörnung, Raupenrillen auf Pisten und Aufsprunghang, Kratzer von Kufen und Schlittschuhen im Eis,
  Holz an Hütten und Starthäusern, Fels, wo der Schnee aufhört, Beton und lackiertes Metall an Türmen, Tribünen und
  Masten. Sie verblasst mit der Entfernung (dort würde sie nur flimmern).
- Banden, Transparente und Flaggen: Werbebanden erfundener Sponsoren (Firnwerk Ski, Gletscherquell, Bergfunk,
  Kristallzeit-Zeitmessung, Steinbock Limo, Hüttenzauber Tee …) entlang der Schanze, der Pisten, der Bobbahn, der Loipe
  und um die Eisflächen, jeder Ort mit seinen eigenen wenigen Sponsoren; START und ZIEL an den Bögen,
  Zeitmessungs-Banner an Kampfrichterturm und Anzeigetafel, Fan-Transparente an den Tribünen („Hopp Hopp!“, „Heia
  Norge!“, „Allez!“ …) und die Flaggen der Nationen auf ihren Masten. Alle Banden lesen sich von beiden Seiten richtig.
- Publikum: Alle Zuschauer, die Fans an den Banden wie die vollen Tribünen, sind der Grundkörper der Athleten in
  Winterkleidung: gefütterte Jacke in sechs Schnitten (einfarbig, Brustband, zweifarbige Passe, Ärmelstreifen,
  Skianzug, Norwegermuster), Hose, Handschuhe und Stiefel, Bommel- oder Strickmütze mit Schal im selben Garn, manchmal
  die Landesfarben auf den Wangen; dazu Fahnen, Banner, hochgehaltene Schals in Landesfarben und Handys. Sie stehen
  herum, plaudern, telefonieren, verschränken die Arme gegen die Kälte, klatschen, jubeln mit den Armen oben, hüpfen,
  schwenken Fahnen, halten Banner und Schals hoch und filmen mit dem Handy. Ab und zu läuft eine La-Ola-Welle durch
  eine Tribüne; nach einem weiten Sprung oder einer Bestzeit hüpfen sie, und wo der Athlet vorbeifährt, jubeln sie
  lauter. Die Zuschauer kommen in drei Stufen, alle aus derselben, in eine Textur gebackenen Animation: nah der volle
  Körper, weiter weg ein auf ein Zehntel der Dreiecke vereinfachter, hunderte in einem Zeichenaufruf, in der Ferne
  Bilder aus acht Richtungen und zwei Blickhöhen, mit ein paar Bildern jeder Bewegung und von ihren Normalen beleuchtet
  wie die Körper (Sonne, Schatten, Flutlicht, Nebel). Die Stufe richtet sich nach der Größe am Bildschirm; ein Wechsel
  dauert eine Drittelsekunde, beide Stufen über ein Rastermuster überblendet.
- Teamanzüge: Jede Nation hat ihren Anzug: Deutschland schwarz mit Winkel in Gold und Rot, Österreich rot mit
  weißem Band, Slowenien blau mit Schärpe, Italien azurblau mit weißen Seitenteilen, Frankreich mit der Trikolore auf
  der Brust, Norwegen, Finnland und Schweden mit dem nordischen Kreuz, Japan mit der roten Scheibe, die Schweiz mit dem
  Kreuz, Polen weiß und rot, Tschechien mit dem blauen Keil, die USA mit Streifen, Kanada rot mit weißer Passe – mit
  Nähten an den Kanten und am Schnitt und leichtem Lycraglanz; die Helme mit Streifen und Seitenblitz. Die
  Computerathleten tragen sie in jeder Sportart (Siegerehrung, Parallelslalom, Skicross, Eislauf, Skibergsteigen, der
  Curling-Gegner), die Spieler ihr Design aus der **Ausrüstung**.
- Videowand und Kameras: Im Zielraum der großen Stätten steht eine Videowand mit dem Namen der Stätte darüber und
  zeigt das Live-Bild einer zweiten Kamera (320 × 180, auf „hoch“ jedes zweite, auf „mittel“ jedes vierte Bild, und nur
  solange eine Wand im Blick ist; auf „niedrig“ zeigt sie nur den Namen): am Auslauf der Schanze, am Ende des Auslaufs
  bei Abfahrt, Riesenslalom und Skicross, hoch über der Tribüne im Slalom-Zielraum, gegenüber der Tribüne im
  Biathlonstadion, hinter dem Ziel der Bob- und Rodelbahn und im Innenraum des Eisschnelllaufovals (dort statt der
  leeren Anzeigetafel). Das Bild kommt von der Kamera, die gerade am nächsten am Geschehen ist: Kamerakräne, deren
  Ausleger dem Athleten langsam folgen, und Kameraleute auf Stativen, an Piste und Bahn auf kleinen Gerüsten; die
  Regie schneidet um, wenn der Athlet an der nächsten vorbeikommt (nie zu einer, vor der Bäume stehen), und zoomt ihn
  auf etwa ein Drittel der Bildhöhe. Fotografen in orangen Westen knien mit langen weißen Objektiven am Ziel; nachts
  blitzt es dort, wenn der Athlet kommt.
- Licht: Das Bild entsteht in Halbfließkomma (HDR) und wird mit einer weichen Tonkurve auf den Bildschirm gebracht;
  was heller als Weiß ist (Sonne, Glanz auf Schnee und Eis, Lampen), blüht auf. Zwei Schattenkarten aus
  Sonnenrichtung: eine scharfe um den Athleten und eine weite über einige hundert Meter, damit auch ferne Bäume und
  Tribünen Schatten werfen. Umgebungsverdeckung dunkelt Ecken und den Schnee unter Bäumen, Tribünen, Athleten und
  Schlitten ab. Steht die Sonne im Bild, fallen Strahlen durch die Bäume, und die Linse zeigt einen leichten Reflex.
  Curling-Rink und Bobbahn spiegeln Athleten, Steine und Lampen. Kanten werden echt geglättet (Multisampling, auf
  „hoch“ vierfach) und zusätzlich mit FXAA. Nachts Flutlichtzonen mit Leuchthöfen, in klaren Nächten der Mond in
  seiner Phase mit blassem Licht auf dem Schnee, manchmal Nordlichter; bei Abendsonne glühen die fernen verschneiten
  Hänge rosarot. Nebel nach Wetter, Nebelbänke im Tal, Wolkenschatten, Bewegungsunschärfe bei hohem Tempo,
  Tiefenunschärfe in Zeitlupe und Fotomodus. Dazu eine Farbkorrektur wie beim Fernsehen, nach Tageszeit und Wetter: ein
  kühler blauer Morgen, ein neutraler Mittag, ein goldener Abend, eine tiefblaue Nacht, flaches Grau im Schneefall und im
  Sturm; der Dunst des Ortes färbt die Lichter leicht mit, so behält jeder Ort seinen Ton. Dazu eine leichte Vignette.
  Bei bedecktem Himmel (Schneefall, Sturm) werfen Bäume und Athleten nur noch schwache Schatten.
- Schnee: weiß in der Sonne, bläulich im Schatten, einzelne Kristalle funkeln je nach Blickwinkel, Raupenrillen am
  Aufsprunghang; Ski- und Sturzspuren bleiben für die Sitzung auf der Schanze. Aufgewirbelter Pulverschnee sind weiche
  Wolken, die im Gegenlicht aufleuchten, die Kufen im Eiskanal werfen Eissplitter. Eis spiegelt Himmel und Flutlicht.
  Bäume wiegen sich im Wind (Böen ziehen durch den Wald), Wolken ziehen mit ihm; nachts glitzern die Flocken im
  Flutlicht, und im Publikum blitzen Kameras, solange ein Springer in der Luft ist. Tempo zeigen außerdem die Kamera (tiefer, näher, sie vibriert mit der
  Fahrt), Schneestaub, der als Schlieren vorbeizieht, die Struktur von Schnee und Eis und die Banden der Bobbahn. Die Steuerung rumpelt am Gamepad (XInput unter Windows, evdev unter Linux).
- Fahrtwind, Ski in der Eisspur, das Publikum mit Jubel und Kuhglocken, das Startsignal, die Landung, die Schüsse und
  die Blechbläser-Fanfaren für Rekorde, Bestzeiten und Siege sind synthetisiert (`--music-test datei.wav` rendert
  Menümelodie und Fanfaren zum Anhören und gibt die Pegel aus). Musik und Stimmen sind lokal erzeugt und liegen als OGG
  unter `assets/music` und `assets/voice/de|en` (Werkzeuge siehe **Werkzeuge**); Schalter und Lautstärken unter
  **Optionen**.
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
    in der Minute;
  - Namen werden nie gesprochen, nur Startnummer und Nation.
- `--audio-test datei.wav` (siehe Kommandozeile) prüft das Zusammenspiel von Stimmen, Musik und Geräuschen.

## Code-Stil

Wie Sunstreak nach den CGVR-Richtlinien (`.clang-format`, 120 Spalten, Doxygen-Kommentare).

## Lizenzen

- raylib: zlib-Lizenz
- Barlow: SIL Open Font License (`assets/fonts/Barlow-OFL.txt`)
- Athletinnen und Athleten: MetaHuman (Epic Games, MetaHuman Creator in Unreal Engine 5.8, seit Juni 2025 auch außerhalb von Unreal erlaubt; `docs/KOERPER.md`)
- Skelett, Grundkörper, Figuren und Animationen: Quaternius, CC0 (`assets/models/quaternius/LICENSE.txt`)
- Dritte Bewegungsbibliothek (`anim_library3.glb`; im Spiel: die Reaktionen nach dem Lauf, die Siegerehrung, der Einzug, die Trainer am Rand): 100STYLE (I. Mason, S. Starke, T. Komura 2022), CC BY 4.0, verändert; CMU Graphics Lab Motion Capture Database (mocap.cs.cmu.edu, gefördert durch NSF EIA-0196217); KI-generiert mit NVIDIA Kimodo (auf Steam anzugeben). Einzelheiten in `docs/ANIMATIONEN.md`
