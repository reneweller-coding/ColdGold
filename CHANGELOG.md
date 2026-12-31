# Änderungen

Die neueste Version steht oben. Die Versionsnummer steht in `CMakeLists.txt` (`project( ColdGold VERSION … )`) und unten rechts im Hauptmenü.

## 0.6.0 – Bereit für itch.io und GitHub

- **Mitwirkende:** eine Seite in den Optionen nennt alle Beteiligten, die Lizenzen und was mit KI erzeugt ist; ausführlich in
  `CREDITS.txt`, das jetzt beiden Archiven beiliegt, zusammen mit einer Anleitung für Spieler (Deutsch und Englisch).
- **Windows-Paket:** ein Zip zum Auspacken und Starten (`Deploy/build_release.ps1`). Das Spiel findet seine Dateien auch in
  Ordnern mit fremden Buchstaben (Manifest auf UTF-8), und die Datei nennt Name, Version und Urheber.
- **Paketprüfung:** `Deploy/test_package.ps1` und `.sh` packen die Archive in einen Ordner mit fremden Buchstaben aus und starten
  sie dort unsichtbar.
- **Filme:** das Spiel nimmt sich selbst auf, Bild für Bild und mit dem Ton dazu, ohne dass etwas zu hören ist
  (`src/Recorder.h`); `tools/trailer.py` macht daraus Trailer und Gameplay-Video in 1920 × 1080 mit 60 Bildern je Sekunde.
- **Bilder und Texte** für itch.io, GitHub und YouTube (`tools/store_card.py`, `docs/store/itch.md`, `docs/RELEASE_NOTES.md`);
  neue englische README, die bisherige steht als Handbuch in `docs/HANDBUCH.md`.
- Die Texte sprechen jetzt überall von 23 Sportarten, so wie das Menü sie zählt (die Nordische Kombination ist ein Wettkampf
  des Skispringens).
- **Lizenz:** der Quellcode steht unter MIT (`LICENSE`); Figuren, Bewegungen, Bilder, Musik, Stimmen und Schrift haben eigene
  Bedingungen (`LICENSE-ASSETS.md`).
- **Shorttrack:** die Fernsehkamera (zu zweit, in der Vorführung und als dritte Ansicht) bleibt bei den eigenen Läufern und
  denen in ihrer Nähe, rückt so nah heran, wie es geht, und folgt ihnen auch nach dem Ziel. Vorher zielte sie auf die Mitte
  des ganzen Feldes, die Läufer waren winzig und im Ziel war nur Eis zu sehen.

## 0.5.1 – Schneller, vor allem nachts

- **Flutlicht:** Bäume bekommen es an ihren Eckpunkten statt in jedem Pixel, Lampen außerhalb des Bildes zählen nicht mehr mit,
  und die Schleife über die Lampen kommt ohne Sprünge aus (die kosteten auf dem Steam Deck mehr als das Licht selbst).
- **Schnee:** das Rauschen (Körnung, Flecken, Fels, Spuren) kommt aus einer kleinen Zufallstextur statt aus vier Sinusrechnungen
  je Aufruf. Einzelne Flecken liegen dadurch an anderer Stelle, das Aussehen bleibt.
- **Schatten:** vier Nachbarpunkte der Schattenkarte werden mit einem Zugriff gelesen.
- Die Videowand zeigt nachts die Lichtkreise ihrer eigenen Kamera statt die des letzten Bildes.

## 0.5.0 – Schnee, der nach Schnee aussieht

- **Belichtung wie beim Fotografieren:** sonniger Schnee liegt knapp unter Weiß, damit man seine Formen sieht; reines Weiß
  bleibt den Glanzlichtern. Schatten sind heller und blauer, weil dort der ganze Himmel auf den Schnee scheint.
- **Formen von ein bis zwanzig Metern:** Windrippel, Verwehungen und Kuhlen im Gelände, dazu glatte Windkruste, die gegen das
  Licht glänzt. Vorher gab es nur feine Körnung und die Form des Hangs, dazwischen nichts.
- **Benutzte Pisten:** alte Spuren in der Mitte, glatt gefahrene, eisige Stellen, am Rand hinausgeschobener, klumpiger Schnee.
  Mit jedem Lauf und jeder Runde wird die Piste stärker ausgefahren. Im Wald liegen Nadeln und Zweige.
- **Spuren in allen Schneesportarten** (`src/SkiTracks.cpp`): jeder Ski und jedes Board hinterlässt eine Rille mit beschatteter
  und beleuchteter Kante, auch die der Gegner; sie bleiben liegen, bis der Ort wechselt. Auch die Anfahrt der Aerials hat jetzt welche.
- **Felsen statt grauem Schleier:** steile Hänge zeigen gebrochenen Fels mit Schnee auf den Absätzen (vor allem Slopestyle).
- **Bäume:** gemalte Zweige und Wipfel mit Schnee (`tools/make_trees.py`, FLUX.2 auf dem eigenen Rechner). Bisher lagen dort nur
  gezeichnete Platzhalter: daher das Zickzack der jungen Tannen und die Schatten wie von Palmen.
- **Talboden der Schanzen:** die fernen Berge steigen allmählich aus ihm auf; bisher standen sie als senkrechte Klippe an seinem Rand
  (im Auslauf als gerade Kante vor dem Himmel zu sehen).
- **Bewegungsunschärfe:** Bäume und Zäune verwischen gleichmäßig statt mehrfach nebeneinander zu stehen, nahe Dinge stärker als
  ferne; die Berge bleiben scharf.
- **Flutlicht:** jeder Mast wirft seinen eigenen, warmen Lichtkreis, dazwischen ist es dunkler und kälter, und jeder Athlet hat
  mehrere schwache Schatten wie in einem echten Stadion. In allen Nachtrennen stehen die Lichtkegel im Dunst. Auf „niedrig“
  bleibt das Licht gleichmäßig. In den Bürotürmen der Städte leuchten einzelne Räume statt ganzer oranger Bänder.
  An den Schanzen beleuchten die letzten Masten auch den Auslauf.
- **Dunst im Tal:** im Auslauf der Schanzen lag bei Abendsonne eine gerade Grenze quer über dem Schnee, darüber Dunst, darunter
  keiner.
- **Fotomodus:** scharf ist jetzt der Athlet; bisher war es der Blickpunkt der Kamera, oft einige Meter vor ihm (Biathlon,
  Langlauf, Boardercross, Eisschnelllauf, Skeleton).
- **Erster Start:** in seltenen Fällen fehlten beim allerersten Start alle Athleten und Zuschauer, weil sich zwei gleichzeitige
  Ladevorgänge störten. Sie beginnen jetzt nacheinander.
- **Messung des Schnees** (`tools/snow_look.py`, im ctest `schnee_kurz`): schlägt an, wenn der Schnee wieder flach weiß wird.

## 0.4.0 – Ein Menü für alle Sportarten

- **Hauptmenü und Hierarchie:** Weiter, Einzelwettkampf, Karriere, Weltcup-Saison, Winterspiele, Winterabend, Tagesaufgaben,
  Athlet, Optionen. Die Sportarten stehen als Bildkacheln in sechs Spalten; vorher musste man sich in einem einzigen langen
  Menü mit links/rechts durch alle Disziplinen tippen, und jede hatte eine andere Reihenfolge.
- **Jede Sportseite gleich:** Start, Ort, Wettbewerb, Schwierigkeit, Spieler, Training, Erste Schritte, Tagesaufgabe immer an
  derselben Stelle; Ort und Wettbewerb sind getrennt. Rechts der Ort mit deinen Medaillen und die Bedienung in wenigen Zeilen
  mit Tastensymbolen statt einer langen, winzigen Hinweiszeile. Dahinter ein Bild der Sportart.
- **Optionen in vier Gruppen:** Bild, Ton, Steuerung, Spielhilfen. Erfolge und Statistik liegen jetzt beim Athleten.
- **Tagesaufgaben auf einer Seite:** alle Sportarten mit Ort und Stand von heute.
- **Medaillen je Ort:** Gold, Silber und Bronze für den besten Platz an jedem Ort und auf jeder Schwierigkeit, zu sehen auf der
  Sportseite, in der Ortsliste und auf den Kacheln. Frühere Ergebnisse zählen nicht nach.
- **Ergebnistafeln einheitlich:** eine gemeinsame Tabelle (`src/ResultBoard.cpp`) für alle Ranglisten: dieselben Spalten,
  Zeilenhöhen und Farben, die eigene Zeile hervorgehoben, Fußzeilen mit Tastensymbolen auf dunklem Grund. Skicross und
  Snowboardcross zeigen alle 32 Fahrer in zwei Tabellen mit erreichter Runde und Bestzeit, der Shorttrack, wie weit man kam.
- **Knie im Skischuh, alle Skisportarten:** die Regel aus 0.3.8 gilt jetzt auch in Slalom, Parallelslalom, Skicross, Aerials,
  Buckelpiste und beim Skibergsteigen. Beim Skaten (Biathlon, Langlauf) gehen die Knie mit den Ski im V mit, beim Skispringen
  stehen sie im Flug über den Ski und nicht mehr weit nach außen gebogen.
- **Anschub von Bob und Skeleton:** der Laufschritt stammt aus Bewegungsaufnahmen eines Läufers
  (`src/StrideCurves.h`); die Fersen gehen zum Gesäß, der Fuß rollt ab, das Becken arbeitet mit.
- **Eiskunstlauf:** die Frisuren folgen der Kopfform jedes Körpers; bei der Athletin stach die Stirn durch die Haare.
- **Keine springenden Füße und Arme:** setzt eine Haltung einen stehenden Fuß woanders hin (Startschritte, neue Elemente im
  Eiskunstlauf), gleitet er hinüber statt in einem Bild 7 bis 10 cm zu springen (`Motion`). Im Slalom wechselt der vordere Ski
  fließend statt schlagartig an jedem Tor, und der Schlag gegen die Stange schwingt aus (er brach ab, sobald der Fahrer vorbei war). Beim Skaten schwingt die Hand tiefer an der Hüfte vorbei; dicht an der Schulter
  klappte der Ellbogen dort bei jedem Stockschub um. Ein fast gestrecktes Knie oder ein fast gestreckter Ellbogen bleibt auf
  seiner Seite, und der Ellbogen einer Hand, die etwas hält (im Shorttrack das Eis), geht höchstens so schnell herum, wie ein
  Arm sich dreht. Aktionen im Takt kommen weiter sofort; nur was kein Körper in einem Bild kann, wird kurz
  verteilt.
- **Abstoß am Start (Abfahrt, Riesenslalom):** das Knie des abstoßenden Beins steht nicht mehr seitlich heraus wie bei einem
  Frosch; der Ski kantet auf. **Cork 720 in der Buckelpiste:** die angehockten Knie klappen nicht mehr falsch herum (die Ski
  lagen zwischen Brust und Oberschenkeln).
- **Stöcke beim Jubeln:** sie gehen am Kopf vorbei; im Ziel der Abfahrt lief einer durch den Hals.
- **Bewegungs-Prüfstand** (`tools/motion_bench.py`): zeigt jede Sportart von vier Seiten und misst Knie, Füße und Rucke.
- **Behoben:** in Abfahrt und Riesenslalom saß die Skibrille vor dem Mund statt vor den Augen (seit den neuen Köpfen); beide
  tragen jetzt die gemeinsame Brille der anderen Sportarten. Hinweise, die in einer Sprache länger sind, werden
  kleiner statt über ihren Kasten zu ragen (Riesenslalom, Skicross, Snowboardcross, Aerials, Biathlon, Langlauf).
  Die Einblendung unten links weicht nach oben aus, wo ein Hinweis oder der Rhythmusbalken steht. Die Weltcup-Saison nannte im Menü 20 Rennen, es sind 24.

## 0.3.8 – Knie im Skischuh

- **Knie in der Kurvenfahrt (Abfahrt, Riesenslalom):** das Knie steht jetzt dort, wo der Skischuh das Schienbein hält: nach vorn
  geneigt, quer zum Ski aufrecht, über dem Ski. Aufgekantete Ski nehmen die Knie mit in die Kurve; die Haltung legt sie nur noch
  ein paar Grad weiter hinein. Vorher drückte die Kurvenlage die Knie 10 bis 13 cm quer zum Ski nach innen, das Schienbein stand
  15 bis 25 Grad schief im Schuh, und von hinten sah man zwischen Ober- und Unterschenkel einen Knick von 50 bis 65 Grad, als
  wären die Knie nach hinten gedrückt (je stärker die Kurvenlage, desto deutlicher). Das Knie beugt sich damit auch wieder näher
  an seinem Scharnier (in starken Kurven 17 bis 30 Grad daneben statt 38 bis 52).

## 0.3.7 – Knie über den Zehen, Schultern

- **Knie über den Zehen:** beim Jubeln (die Hüften sinken, die Füße bleiben auf den Ski) beugen sich die Knie über die Zehen,
  in die Richtung, in die der Fuß auf dem Schnee zeigt; vorher in die Richtung, in die der Oberschenkel lehnte, und stand die
  Hüfte über einem Fuß, gingen beide Knie zur Seite (in der Siegerkamera beim Skispringen nach links). Auch die Haltungen auf
  Ski im V (Auslauf, Abbremsen) beugen jedes Knie über seinen Ski.
- **Grundhaltung der MetaHuman-Athleten:** ihre Ruhepose steht jetzt genau wie die der Bewegungsbibliotheken. Ausgerichtet an der
  eigenen Haltung des MetaHuman (der Kopf hinter dem Becken) stand der ganze Körper 10 Grad nach hinten gekippt, und jede
  Bewegung mit ihm: beim Jubeln lehnte der Oberkörper zurück, die Arme waren an den Schultern nach hinten gedreht, die Beine
  nach vorn. Die Füße behalten ihre eigene Stellung, flach auf der Sohle.
- **Pflug:** im Schneepflug stehen die Knie über den nach innen gedrehten Zehen, nicht mehr weit darüber hinaus nach innen (auf der
  Flugschanze am Ende des Jubels sah das aus, als zögen beide Knie zur Seite).
- **Scharnier-Drehung zurückgenommen:** die Drehung der Oberschenkel in der Hüfte aus 0.3.6 verdrehte das Gesäß von Bild zu Bild
  (die Figur wackelte) und hob die Knie in der Kurvenfahrt an; die Beine werden wieder wie bis 0.3.5 gestellt.
- **Schultern:** der Körper der MetaHuman-Athleten wird nicht mehr am Kragen abgeschnitten (er reicht unter den Hals des Kopfes);
  der Schnitt hatte neben dem Hals den Rand der Schultern aufgerissen, gezackt zu sehen, wenn die Arme nach vorn gehen.

## 0.3.6 – Knie

- **Knie als Scharnier:** ein Knie beugt sich immer in seinem Scharnier: wird es zur Seite gedrückt (in eine Kurve, beim
  Abbremsen, beim Jubeln mit den Ski im V), dreht sich der Oberschenkel in der Hüfte mit, und das Schienbein folgt
  (`SkinModel::reach()`). Vorher bog sich das Knie quer zu seinem Scharnier und schien in der Kurvenfahrt nach innen zu
  rutschen; das gilt für alle Körper, auch Zuschauer und Trainer.
- **Becken:** das Becken-Gelenk der MetaHuman-Athleten liegt wie bei den Quaternius-Körpern knapp unter den Hüftgelenken. Die
  Sportarten stellen das Becken auf eine Höhe über dem Schnee: höher über den Hüften, sanken die Hüften um 3 cm, die Knie
  beugten sich rund 15 Grad mehr und knickten im Auslauf beim Jubeln zur Seite.
- **Knie:** die Knie der MetaHuman-Athleten beugen sich rund, wo ihre Gelenke sind (die Haut um jedes Knie neu gewichtet); vorher
  knickte ein gebeugtes Knie ein, und die Kniescheibe rutschte aufs Schienbein, am stärksten in der Abfahrtshocke und beim Jubeln.
- **Kniestreifen:** der Streifen des Anzugs sitzt auf dem Knie jedes Körpers (`SkinModel` merkt sich die Kniehöhe, der Shader legt
  den Streifen dorthin); bei den neuen Körpern lag er auf dem Oberschenkel.

## 0.3.5 – MetaHuman-Athleten

- **Neue Körper:** Athletin und Athlet sind jetzt MetaHumans (Epic Games): natürliche Proportionen, ein Gesicht mit Haut, Augen, die schauen
  und blinzeln, und Brauen; ein Mann (europäisch) und eine Frau. Auf dem Skelett der Bewegungsbibliotheken, so dass alle Haltungen, Stürze,
  Reaktionen und Clips unverändert laufen; Kopf und Körper in einem Netz mit einer Textur (rund 23 000 Dreiecke), Stiefel als Hülle,
  der Anzug weiter vom Shader gemalt. `docs/KOERPER.md` beschreibt, wie sie gebaut werden (`tools/export_metahuman.py` in Unreal,
  `tools/make_athlete_mh.py` in Blender). `COLDGOLD_BODY=quaternius` zeigt die alten Körper.
- **Anzug:** die Schulternaht des Ärmels sitzt näher am Körper (schmalere Schultern), und der Streifen auf dem Ärmel liegt an der Stelle, wo der Arm der neuen Körper in der T-Pose verläuft.

## 0.3.4 – Bewegungen und Helm

- **Reaktionen nach dem Lauf mit Bewegungsdaten:** Jubel (Arme hoch, Faust, Fäuste zum Himmel, Freudensprung), Klatschen, Winken (vier Arten), Kopf hängen lassen und Schulterzucken kommen aus der dritten Bewegungsbibliothek (`anim_library3.glb`: KI-erzeugt mit Kimodo, CMU-Mocap, 100STYLE); der Oberkörper aus dem Clip, die Beine bei der Sportart, Ski, Brett und Kufen an den Füßen, die Rechtshänder-Clips für die linke Hand gespiegelt. Die Hände am Helm, der Stockschlag und der Blick zur Tafel bleiben von Hand.
- **Siegerehrung:** Der Sieger jubelt in zwei Folgen von Clips (Arme hoch, Fäuste zum Himmel, Faustpumpen, Winken mit beiden Armen), der Zweite und der Dritte winken mit dem äußeren Arm, dazwischen stehen sie stolz bzw. beschwingt. **Einzug der Nationen:** wer nichts trägt, winkt im Gehen. **Trainer am Rand:** stehen mit verschränkten Armen, die Hände in den Hüften oder in den Taschen, reiben sich die Hände in der Kälte, klatschen und jubeln mit; der Trainer auf der Bank klatscht und jubelt die Wertung mit Clips.
- **Neuer Rennhelm und neue Brille:** eine Schale über dem Schädel von der Stirn bis zum Nacken mit Ohrenklappen, Futter und Kinnriemen (Streifen und Nationsabzeichen wie bisher), die Brille eng an den Augen mit Gummiband; sie wird im Ziel nach vorn und hoch auf die Stirn geschoben statt in den Helm hinein.
- `SkinModel::mirror()` und `layerLimb()` (eine Bewegung spiegeln, einen Arm auf eine andere Pose legen); `--pose 10 --item ERGEBNIS --drill SAMEN` zeigt eine Reaktion nach dem Lauf; `docs/ANIMATIONEN.md` sagt, wo welcher Clip steht. Die Quellen und Lizenzen (100STYLE CC BY 4.0, CMU, KI-generiert) stehen in der README unter Lizenzen; auf Steam sind die KI-erzeugten Bewegungen in der Inhaltsumfrage anzugeben.

## 0.3.3 – Nachträge

- **Stürze im Langlauf:** Biathlon und Nordische Kombination: in der Hocke zu schnell durch eine scharfe Abfahrtskurve heißt Sturz (seitlich, aufstehen, weiter); die Warnung „Scharfe Kurve – aufrichten!“ kommt vorher, aufrecht geht es mit Schrittwechseln. Langlauf-Sprint: ein verfehlter Überholring dicht hinter einem anderen verhakt die Ski. Skibergsteigen: schnell quer in den Tiefschnee am Rand oder mit verdrehten Ski nach dem Kicker gelandet. Alle mit der Sturzphysik an der Figur.
- **Hallen:** Tafel und Überflug sagen bei Eisschnelllauf, Shorttrack, Curling, Eisstock und Eiskunstlauf in Hallen „in der Halle“ statt eines Wetters; unter dem Dach kein Zufallswetter mehr.
- **Big Air an Bergschanzen:** Die Tribünen folgen dem Hang in kurzen Stücken, statt unten als graue Wand vor der Kamera zu stehen; die Fernsehkamera steht auf einem Turm hinter der Tribüne und hält die Sicht über Publikum, Fans und Kampfrichterturm frei, auch in Wiederholung und Auslauf; die Flutlichtmasten stehen hinter den Tribünen.
- **Rückseiten:** Die Hütten am Natureis (Eisschnelllauf, Shorttrack, Curling, Eiskunstlauf) haben Giebel und Dachunterseite, statt offen zu sein; die Freestyle-Ski (Aerials, Buckelpiste) sind an beiden Enden geschlossen. Mit `COLDGOLD_BACKFACES=1` an allen Orten von Eisschnelllauf, Shorttrack, Aerials, Buckelpiste, Skibergsteigen, Langlauf-Sprint und Snowboardcross geprüft.
- **Sprachen:** neue Texte übersetzt; französische Ordnungszahlen („1re manche“, „1er salto“), „weiter ins Finale“ auf Französisch und Italienisch richtig. Die Sprachprüfung auf dem Deck meldet ehrlich, dass sie den Anteil nur neben dem Quellcode zählt.

## 0.3.2 – Zwischenstand (Runde 6)

- **Parallelslalom:** gelegentlicher Absturz zwischen zwei Läufen behoben (die Leute am Rand folgten einem Läufer, den es in dem Moment nicht gab).
- **Neue Sprachen: Französisch, Italienisch und Norwegisch** (Optionen → Sprache, `--lang fr|it|no`): Menüs, Anleitungen, HUD, Orte und Pisten übersetzt, Zahlen mit Dezimalkomma; die Stimmen bleiben deutsch bzw. englisch. `tools/lang_extract.py` findet alle Texte und meldet fehlende Übersetzungen; die Prüfung `core` verlangt vollständige Menüs und Anleitungen; `sweep.py render --langs` zeichnet Menüs und HUD in den neuen Sprachen.
- **Teamgefühle:** Bei der Siegerehrung der Teamformate stehen die Teams Arm in Arm und klatschen sich ab; Parallelslalom: nach dem Duell Handschlag; Curling: nach dem letzten End umarmen sich die Sieger, dann Handschlag der Teams.
- **Schlittenstürze:** Der gekippte Bob rutscht auf der Seite an der Bande entlang (Eissplitter, Kratzen), bis er steht; der Rodler fliegt vom Schlitten, steht auf und winkt. Skeleton stürzt wie bisher nicht, schrammt nur die Bande.
- **Wiederholung nach Big Air, Halfpipe und Slopestyle:** der höchste Sprung mit Fernsehkamera, Drohne oder Seilkamera (Kamerataste), Superzeitlupe am höchsten Punkt, überspringbar.
- **Leben am Rand:** Biathlon mit Kampfrichtern am Schießstand und Trainern am Spektiv; Starter und Trainer im Langlauf-Sprint und Skibergsteigen.
- **Wetter der Orte:** Die neueren Sportarten zeigen auf der Tafel, im Überflug, in der Siegerehrung und beim Karriere-Schnee das Licht ihres Ortes (Nachtslalom „Flutlicht“ statt „sonnig“).
- **Rückseiten:** Slopestyle-Wand und Box vollständig, Spalt zwischen Fahrbahn und Gelände geschlossen (Big Air, Slopestyle), Big-Air-Stadtrampen ohne Schneevorhang am Gerüst, Halfpipe mit durchgehendem Coping, Eisstock-Hütten mit Dachunterseite.
- **Schnee:** Landungen in Big Air, Slopestyle und Halfpipe werfen einen Schneekranz auf, Abschwung im Ziel, Kantenspray beim Speed-Check; Pulver bei Schneefall nicht mehr grau.
- **Store:** neue Bilder und Trailer (Snowboardcross, Slopestyle, Eiskunstlauf, Sturz, Kiss & Cry, Drohne, Eröffnung), Texte mit 26 Sportarten; `COLDGOLD_REPLAY_CAM` wählt die erste Wiederholungskamera.
- **Gesichter aus der Nähe:** Augen mit Iris schauen in die Kamera, Lider blinzeln, Augenbrauen in der Haarfarbe. Athletinnen und Athleten verschieden groß und kräftig (nach dem Namen, immer gleich).
- **Ausrüstung:** Skibrillen mit verspiegeltem Glas (im Ziel auf den Helm geschoben, bei der Siegerehrung auf der Mütze), Visier für Bob, Rodeln, Skeleton; Bindungen an allen Skiern, Snowboard-Bindung mit Highback und Ratschen, Stöcke mit Griff, Schlaufe und Teller, Gewehr mit Diopter und Tunnelkorn, Kufen mit Profil. Siegerehrung: Medaille mit Relief am Band, neuer Blumenstrauß. Monobob mit eigener Einsitzer-Schale; Snowboardcross-Fahrer mit der Bewegungsschicht.
- **Kiss & Cry** bei Aerials, Big Air, Halfpipe und Slopestyle: Bank mit Trainer, die Wertung kommt, dann die Reaktion.
- **Echte Stürze** auch in Halfpipe, Slopestyle, Snowboardcross, Buckelpiste und Shorttrack; **Gefühle im Ziel** auch in Buckelpiste, Slalom, Parallelslalom, Snowboardcross, Eisschnelllauf, Shorttrack, Biathlon, Langlauf-Sprint und Skibergsteigen.
- **Leben am Rand** auch in Slalom, Parallelslalom, Ski- und Snowboardcross und am Bobstart; La-Ola bei neuer Führung. **Ski- und Snowboardcross-Wiederholung** mit Drohne, Seilkamera und Superzeitlupe.
- **Korea und China** als eigene Nationen: Flaggen, Team-Anzüge, Fans, Athleten und Teamnamen. Die Gastnationen (Niederlande, Ungarn, Slowakei, Spanien, Andorra, Großbritannien, Australien) tragen ihre Flagge statt der deutschen.
- **Nationenstärke** mit Zufall: Skispringen Österreich und Norwegen, Eisschnelllauf die Niederlande, Shorttrack Korea, China und Kanada meist vorn; auch bei den Rivalen der Karriere.
- **Nordische Kombination:** Bestzeit wieder im Lauf und im Menü; alte Loipen-Rekorde gelten auf den acht alten Schanzen.
- **Curling:** den letzten Stein des ersten Ends lost eine Münze aus (auch zu zweit und im Winterabend).
- **Eisstockschießen:** der Computer streut auf Einsteiger und Normal deutlich mehr; das Zielschießen-Feld ist dort schwächer.
- **Neu: Eiskunstlauf** (`--sport 27`) – ein Programm auf dem Takt der Musik: Sprünge (Toeloop bis Axel, einfach bis vierfach, Kombinationen) mit Halten und Loslassen am Ring, Pirouetten mit Rhythmus und Positionswechsel, Schrittfolge mit Kombo, Choreo mit Spirale und Mond, Schlusspose. Programmwahl mit Basiswerten und Musik, Kurzprogramm und Kür, neun Richter, Komponenten, Kiss & Cry mit Trainer, Blumen und Plüschtiere aufs Eis; 15 Eisflächen mit Preisrichtertisch und Videowürfel; Kostüm mit fliegendem Rock, Haar, Schlittschuhe mit Zacke. Training „Sprung und Pirouette ×10“, Erste Schritte, Tagesaufgabe, drei Erfolge, Winterspiele, Saison, Karriere (Kalender 4), Winterabend; Prüfung `figureskating`.
- **Eiskunstlauf-Musik:** vier eigene Programmstücke (ACE-Step): „Eiswalzer“ im Dreivierteltakt, „Gipfelsturm“ (dramatische Kür), „Tango der Nacht“, „Glasklang“ (modernes Klavier), dazu „Funkenflug“ für das Kür-Häppchen im Winterabend; Taktbeginn auf den Dateien gemessen.
- **Spielstätten geprüft:** Rückseiten werden überall gleich verworfen (vorher hing es von der Zeichenreihenfolge ab): verschwundene Netze, Zäune, Torflaggen, Dächer, Bahnränder, Matten und Startgatter an vielen Spielstätten sind wieder da. Ski, Snowboards, Bobschale und Mützen nicht mehr innen nach außen. Big Air: der Fahrer beim Trick-Ansagen sichtbar, die Kamera nicht mehr in der Starthütte. Biathlon-Staffel: richtige Einblendung. Prüfungen der Flächen ohne Fenster (Anlauf jeder Schanze, Hilfsfunktionen); `COLDGOLD_BACKFACES=1` färbt von hinten gesehene Flächen magenta, `COLDGOLD_SWEEP_PLACES=all` rendert jeden Ort.
- **Neu: Snowboardcross** – Skicross-Strecken mit Snowboardern, Start mit Zug, Paddeln und Pumpen im Takt, zwölf eigene Strecken, Team (`--sport 25`).
- **Neu: Slopestyle** – Rail, Box, Wallride und drei Kicker, Linie wählen, Ringe im Takt, Gesamteindruck der Richter, 14 Parks (`--sport 26`).
- **Neu: Monobob und Doppelsitzer** als Formate auf allen Bahnen; **Teamsprint** mit Übergabe am Ring auf allen Sprint-Strecken.
- Winterspiele (großes Programm), Saison, Karriere (Kalender Version 3), Winterabend (Slopestyle), Statistik und vier Erfolge für die neuen Sportarten; Prüfungen `sbx` und `slopestyle`.
- **Abend- und Morgenlicht:** Schnee im Schatten kühl blauviolett, im Licht warm rosa-orange (vorher bräunlich).
- **Flutlicht im Schneefall:** Lichtkegel unter den Lampen, darin glitzernde Flocken (Grafik mittel und hoch).
- **Lebendige Orte:** Gondeln und Sessel fahren, Kaminrauch, Pistenraupe (nachts mit Licht), TV-Hubschrauber bei Flutlicht und in den Winterspielen.
- **Schnee und Eis:** Schneefontäne beim Abschwingen im Ziel, Kantenspray beim Carven, Eisspäne und Kufenkratzer beim Eisschnelllauf und Shorttrack, Eisstaub in den Bobkurven.
- **Wiederholung:** Drohne und Seilkamera, die Kamerataste wechselt die Kamera; Superzeitlupe um Absprung, Landung und Ziellinie (Skispringen, Abfahrt, Riesenslalom, Bob, Skeleton, Rodeln).
- **Echte Stürze:** der Körper überschlägt sich mit dem Schwung des Laufs, rutscht, verliert manchmal einen Ski, bleibt liegen, steht auf und zeigt, dass alles in Ordnung ist (Abfahrt, Riesenslalom, Skicross, Skispringen, Aerials, Big Air); die Zeitlupe zeigt den Sturz.
- **Gefühle nach dem Lauf:** Arme hoch, Faust, Freudensprung, Hände am Helm, Klatschen, Winken; Kopf hängen lassen, Schulterzucken, Stocktippen – je nach Ergebnis (Abfahrt, Riesenslalom, Skispringen, Skicross).
- **Leben am Rand:** Starter, Trainer, Fahnenschwenker mit flatterndem Tuch und Pistenarbeiter in der Abfahrt; La-Ola-Welle bei Rekord oder neuer Führung (Abfahrt, Skispringen).
- **Eisschnelllauf und Shorttrack:** flacher Rücken, Armschwung als Pendel im Schritttakt (der Arm der Abdruckseite nach hinten über den Rücken), Shorttrack tiefer mit der Hand am Eis.
- **Buckelpiste:** ruhiger Oberkörper, tiefer in den Knien, die Hände vor dem Körper. **Alpin:** Hände vor dem Körper statt neben den Knien, das Innenknie in der Kurve zur Brust, kompakterer Slalom.
- **Biathlon:** Gewehr mit beiden Händen ab- und aufnehmen, Riemenmanschette liegend, stehend die Hüfte zur Scheibe; Atem sichtbar, beim Luftanhalten still; Rückstoß durch die Schulter. **Langlauf** (Biathlon, Sprint, Kombination): Doppelstock auf schnellen, leicht fallenden Stücken.
- **Rodeln:** Paddeln weit vorgebeugt. **Rodeln, Skeleton, Bob:** das Lenken deutlicher sichtbar, die Köpfe unter der Kurvenlast.
- **Snowboard:** Grabs mit der Hand an der Kante, Ausholen gegen die Drehung. **Skibergsteigen:** Spitzkehre mit den Schultern voraus.
- **Skispringen:** neue Landekamera seitlich am Aufsprunghang zeigt den Telemark, bei eigenen Sprüngen mit kurzer Zeitlupe.
- **Bewegungsschicht für alle Athleten:** weiche Übergänge zwischen den Haltungen, Nachschwingen von Oberkörper und Armen, Einfedern bei Landungen, Gewicht über dem Standbein, ruhiger Blick in Kurven und zum Ziel; Füße, Ski, Kufen und Griffe bleiben, wo sie hingehören. `COLDGOLD_MOTION=0` schaltet sie zum Vergleich aus.
- **Winterabend „Gleichzeitig, wo möglich“:** Skicross und Shorttrack (neu im Abend, je ein Lauf) mit allen Spielern im geteilten Bild, Eisschnelllauf paarweise, Curling und Eisstock zu zweit gegeneinander; Punkte aus der echten Reihenfolge.
- **Karriere: Wachs nach Wetter und Schneetemperatur** (kalt, universal, warm, nass) vor Rennen auf Schnee; passend schneller, daneben langsamer; Tipp für Einsteiger, im Ergebnis angezeigt.
- **Karriere: Trainingslager** zwischen den Saisons – drei Übungen der eigenen Sportarten mit Ziel, jede hebt die Fertigkeit (`--career camp`).
- **Geister austauschen** (Optionen): eigene Bestläufe als `.cgghost` exportieren, geprüfte Dateien aus `ghosts/import` als „Geist: Name“ mitfahren lassen (Abfahrt, Riesenslalom, Bob, Skeleton, Rodeln, Skispringen).
- Demo: Curling und Eisstock beenden ihr Spiel in Serien von selbst.
- **Bob, Skeleton, Rodeln: wieder mit dem Stick lenken** (Standard): sanft gegen das Schaukeln lenken, nicht dagegen kämpfen; je ruhiger die Linie, desto schneller (Schaukeln kostet Tempo, auf Profi mehr). Der Takt-Tipp vor jeder Kurve bleibt als Wahl im Menü der Sportart („Steuerung: Stick / Takt“, `sled_steer`). Erste Schritte für beide Steuerungen; Prüfung `bob` mit einem groben Stick-Spieler (Mittelfeld auf Einsteiger und Normal, ohne Sturz; wer nichts tut, ist deutlich langsamer).
- **Schanzen:** auf den acht neuen Schanzen fehlten im Anlauf die linke Spur und die Innenseite der linken Wand (gespiegelte Flächen waren falsch herum gewickelt und wurden weggeschnitten).
- **Shorttrack-Fotofinish:** zwei innerhalb einer Zehntel um Sieg, Weiterkommen, Medaille oder mit einem Spieler – Zeitlupe an der Linie und Zielfoto, auch mit bis zu vier Spielern.
- **Rückblick nach jedem Wettkampf:** 3–6 Standbilder in 12–25 s (weitester Sprung, Telemark, knappstes Finish, letzte Kurve, höchster Flug …), Option „Rückblick nach dem Wettkampf“ (Standard an), `--recap`. Standbilder der Rückblicke ohne HUD.
- **Steam Deck OLED:** 90 Bilder/s gleichmäßig. Unter gamescope (Steams Spielmodus) taktet das Spiel nur über die Uhr; die eigene Bildsynchronisation blockierte dort bei etwa 58 Bildern/s. 89,89 Hz gelten als 90. Gemessen: 90, 60, 45, 40 und 30 Bilder/s auf die Hundertstel-Millisekunde.
- **Akku-Schätzung** auch auf dem Deck OLED, das Ladung, Strom und Spannung statt Energie und Leistung meldet (sie wäre dort nie erschienen).
- **Augenbrauen:** zwei fehlende Haar-Texturen der Grundfiguren ergänzt; die Brauen waren weiß und sahen in Nahaufnahmen wie leere Augen aus.
- `BENCH` nennt die Bildrate des Laufs (`--fps-cap`), nicht die gespeicherte.
- Prüfung `bild_kurz`: Menüs und vier Sportarten werden frisch gerendert und jedes Bild für sich geprüft.
- Intern: der Renderer ist in acht Dateien nach Aufgaben geteilt (Kern, Zeichnen, Wälder, Licht, Vorab-Durchgänge, Nachbearbeitung, Renderziele, GPU-Zeiten); Bild und Tempo unverändert.

## 0.3.0 – Das große Update: mehr Sportarten, mehr Orte, klarere Steuerung

Was sich seit 0.2.0 für Spieler geändert hat (die Einzelheiten stehen in den Blöcken 0.2.1 bis 0.2.8 darunter):

- **Drei neue Sportarten:** Langlauf-Sprint, Snowboard Big Air und Snowboard Halfpipe; dazu Team-Formate (Teamspringen, Skicross-Team, Teamverfolgung, Mixed-Staffel) mit eigener Siegerehrung. Damit gibt es 23 Sportarten und dazu den Partymodus.
- **Zwölf bis sechzehn Orte je Sportart**, jeder in einem Ort des Ortspools mit eigenem Panorama, Dorf, Licht und Wetter; Hallen und Natureis für Eisschnelllauf, Shorttrack, Curling und Eisstockschießen. Alte Rekorde bleiben erhalten.
- **Klare Steuerung statt Hämmern:** in fast jeder Sportart eine Aufgabe je Abschnitt als schließender Ring um die Taste („Perfekt!/Gut/Zu früh/Zu spät“); Nebenhandlungen übernimmt auf Einsteiger das Spiel (Option „Hilfen“). **Erste Schritte** (geführte Tutorials) für jede Sportart.
- **Tempogefühl** (Verfolgerkamera, Sichtfeld, Schneeschlieren, Unschärfe) und **Zielfoto** in den schnellen Sportarten.
- **Fernsehbild:** Eröffnungsfeier, neue Siegerehrung, Athletenkarte, Zwischenzeiten, Rückblick am Ende von Spielen und Saison, dynamische Musik.
- **Karriere** mit Kalender über alle Sportarten, Rivalen, Schlagzeilen und Sponsorenzielen; **Winterabend** für bis zu vier Spieler an einem Gerät; alle Sportarten auch in Winterspielen, Weltcup-Saison und Tagesaufgabe.
- **Optionen:** Bildrate (30 bis 90 oder unbegrenzt), HUD-Größe, Hilfen; sicheres Speichern mit Sicherungsdatei und Absturzprotokoll.
- Nach der Prüfrunde: Die Athletenkarte weicht Tabellen auf dem Bildschirm aus (etwa der Startliste im Skicross) und stellt sich darüber. Die Fernsehkamera bei den Aerials steht im Flug tiefer und näher am Knoll, so dreht sich der Springer vor dem Himmel statt vor dem Schattenhang. Die neuen Musikstücke (Spannungsschleife, Siegerthema, Eröffnung) sind erzeugt; `make_music.py --check` behandelt die Stücke, die nur einmal laufen, nicht als Schleifen.
- Entwicklerhilfen aus der Entwicklungszeit (Umgebungsvariablen `ALPINE_CAM`, `ALPINE_BOT`, `COLDGOLD_JUMPCAM`, `COLDGOLD_PARTYSPORTS`, `COLDGOLD_PARTYFAST`) sind entfernt.

## 0.2.9 – Feinschliff 2

- **Eröffnungsfeier**: ein richtiges Stadion statt beiger Blöcke: neun Ränge mit Holzstufen, Stahlstützen, farbigen Sitzschalen, Treppen, Geländern, Rückwand mit Lichtband, Banner und Werbetafeln (erfundene Firmen), Nationalflaggen und Wimpelketten auf dem Rand, Flutlichtmasten mit Lampenfeldern; rund tausend Zuschauer (die Zuschauerstufen der Grafikeinstellung greifen wie sonst). Der Flammenturm ist ein Stahlgitterturm auf einer Holzbühne mit Treppe, goldener Feuerschale mit Lichtkranz und zwei schlanken Lichtmasten dahinter. Auf dem Feld liegt Schnee mit einem markierten Einmarschweg (blaues Band mit Goldkanten, Platz und Flagge je Nation), der gestrichelten Fackelstrecke und einem Schneeflockenzeichen in der Mitte. Lampenschein am Abend und in der Nacht. Die Feier dauert jetzt gut 50 Sekunden (längerer Flug über das Stadion mit dem Feuerwerk).
- **Feuerwerk** (Eröffnung und nächtliche Siegerehrung) neu: Raketen mit Schweif, Pfingstrosen, Ringe, Weiden, Doppelkugeln, Knisterkugeln und Palmen in mehreren Farben, ein Finale mit Salve, Himmelsblitz bei jedem Schuss; Teilchenzahl nach Grafikstufe begrenzt (`--graphics 1/0` weniger).
- **Zwischenzeiten** auch im **Biathlon** (Schießstand-Einfahrt und -Ausfahrt, in der Nordischen Kombination die Runden), im **Skicross** (an drei Punkten, mit dem Platz im Lauf und dem Abstand zum Führenden) und im **Eisschnelllauf** (Zwischenzeit nach 100/200/300 m und jede Runde, gegen den Paarpartner oder die beste Zeit bisher). Das Banner passt seine Breite dem Text an. Skibergsteigen zeigt seine Wechsel-Zwischenzeiten (geprüft).
- **Musik**: drei neue Stücke (ACE-Step): „race_build“ (angespannte Schleife unter dem Lauf), „winner“ (Siegerthema nach dem Sieg des Spielers) und „opening“ (Eröffnungsfeier); fehlen sie, bleibt es bei der alten Musik.

## 0.2.8 – Karriere mit Tiefe, Winterabend, alle Sportarten in allen Modi

- **Neue Sportarten überall:** Langlauf-Sprint, Big Air, Halfpipe und die Team-Formate (Teamspringen, Skicross-Team, Teamverfolgung, Mixed-Staffel) in Winterspielen, Weltcup-Saison, Tagesaufgabe, Karriere und Statistik; Kurzformen (Sprint: Prolog und Finale; Big Air, Halfpipe: nur das Finale). Siebzehn neue Erfolge.
- **Karriere:** Kalender über alle Sportarten, der von Land zu Land reist; Haupt- und Nebensportarten; acht Fertigkeiten mit Trainingsschwerpunkt; Rivalen mit Bilanz und Ergebnisliste; Schlagzeilen („Schnee-Anzeiger“, DE/EN); Sponsorenziele mit vier neuen Ausrüstungen; Rückblick am Saisonende; der Name des Athleten auch in Eisschnelllauf, Shorttrack, Curling und Eisstock. Alte Spielstände laden weiter.
- **Siegerehrung der Teamformate** (Teamspringen, Skicross-Team, Teamverfolgung, Mixed-Staffel, Curling).
- **Winterabend:** Partymodus für bis zu vier Spieler an einem Gerät, Punktetabelle, Joker, Siegerehrung (`--party N`).
- Prüfungen `career` (Kalender, Rivalen, Ziele, Speichern, alte Datei) und `party`.

## 0.2.7 – Feinschliff

- **Snowboard Big Air**: in der Luft steht die Kamera seitlich auf Höhe des Fahrers (der Hintergrund sind Stadion, Türme oder Hügel statt des schwarzen Himmels), ein Schnitt vom Anlauf dorthin; Landung und Auslauf von der Schulter des Hügels aus (nie im Hang, nie hinter der Zielwand); die Wertung erscheint schon rund zwei Sekunden nach der Landung, der Fahrer rollt hinter der Karte aus.
- **Halfpipe**: der Flutlichtmast und der Kameraturm neben dem fliegenden Fahrer werden ausgeblendet; bei Schneefall hellerer Schnee; der Code ohne `const_cast` und ohne tote Matrix.
- **Eisschnelllauf**: der Zeitturm zeigt die Rennuhr (auch in der Zielfoto-Wiederholung) statt „000.00“, die Ziffern richtig herum. Die Bahnwahl (Eisschnelllauf und Shorttrack) listet die Bahnen; die Strecke wählt man auf der Zeile mit links/rechts (Platznummern und Rekorde unverändert).
- **Shorttrack**: aufrechtere Haltung und weniger Schräglage in den Kurven, die Kamera etwas tiefer (aus der Höhe sah es wie Kriechen aus).
- **Parallelslalom**: nach dem Ziel ein Schnitt auf eine Kamera hinter dem Zielbogen, nicht mehr durch dessen Pfosten.
- **Skispringen**: die Flutlichtschanzen (Stadtlicht u. a.) sind im Auslauf nicht mehr flach weiß ausgeleuchtet.
- **Biathlon und Langlauf-Sprint**: die grünen Spurzweige sind kleiner und heller und blenden nahe der Kamera aus.
- **Eisstockschießen**: bei Freiluftbahnen zu Beginn jeder Kehre ein Überblick tief hinter der Abspielstelle über die Bahn auf Dorf, Wald und Berge.
- **Skibergsteigen**: „Nächtlicher Jäger“ ist ein Nachtrennen mit Stirnlampen und dunklerem Schnee; Erste Schritte kürzer.
- Die Region „Koreanisches Bergland“ heißt jetzt „Japanisches Hügelland“ (das Spiel hat kein Korea).

## 0.2.6 – Fernsehbild und Zeremonien für alle Sportarten

- **Siegerehrung** überarbeitet: Kranfahrt, Blick an den Flaggen hoch, Schnitte auf Bronze, Silber, Gold/Spieler, Blumen, Feuerwerk bei Nacht; **Teamformate** mit zwei bis drei Athleten je Stufe (`--podium --podium-team N`).
- **Eröffnungsfeier** der Winterspiele (46 s, überspringbar): Stadion des Gastgeberortes, Einmarsch der Nationen, Fackelläufer, Feuer und Feuerwerk, Flug über die Berge mit den Wettkämpfen (`--opening`).
- **Rückblick** (30–60 s) am Ende der Winterspiele und der Saison aus Standbildern der besten Momente (Rekord, Sieg, Fotofinish, perfekter Takt, Tempo) mit Fernsehschnitten (`--highlights`).
- **Athletenkarte** zu Beginn jedes Rennens und **Zwischenzeiten** gegen den Führenden (grün/rot) in Abfahrt, Riesenslalom, Bob/Skeleton/Rodeln, Langlauf-Sprint, Skibergsteigen über `Broadcast` (`tvAthleteCard`, `SplitBoard`).
- **Dynamische Musik** (ruhig, wachsend, Stoß beim Fotofinish, helle Siegermusik; `--race-test`), ohne neue Aufnahmen.
- **Rumble-Vokabular** `haptic()` in allen Sportarten gleich; Rekord und Sieg über die Fanfare.

## 0.2.5 – Freestyle: Aerials und Buckelpiste mit Ringen, vierzehn Orte und fünfzehn Pisten

- **Aerials einfach**: der Sprung wird vorher grob gewählt (Salti, Schrauben, DD); der Anlauf läuft von selbst (Trainer-Tempo); der Absprung ist ein Ring an der Kante (auch auf dem Schnee), die Schrauben kommen durch Halten mit Zähler, die Landung ist ein zweiter Ring („Perfekt!/Gut/Zu früh/Zu spät“). Auf Einsteiger drehen die Schrauben und die Landung von selbst. Wertung (Luft, Form, Landung mal DD) und Ablauf unverändert.
- **Aerials: vierzehn Orte** in Orten des Ortspools (Flutlichtwiese, Parkterrasse, Fjordkante, Eisgrat, Tempelhang u. a.), je mit eigenem Anlauf, Landehang, Kickergröße, Licht und Tribünen; die ersten drei bleiben; Spalte Ort in der Ortswahl.
- **Buckelpiste**: alle zwei Buckel ein Ring für die Knie (kein feiner Stick, die Linie fährt der Skifahrer), Sprungpaar vor dem Lauf wählen, an jeder Schanze ein Ring für Absprung und einer für die Landung; ein guter Takt macht schneller; auf Einsteiger laufen die Knie von selbst. **Fünfzehn Pisten** (220–275 m, 24,5–30°, Buckelabstand 3,0–4,2 m) in Orten des Ortspools; die ersten drei bleiben.
- Tempogefühl auf der Buckelpiste (sanft: Sichtfeld, Schwanken, Rütteln, Spuren, leichte Unschärfe); Erste Schritte für beide; Rumble nur für Spieler, in der Demo nie.
- Prüfung `freestyle`: jeder Ort und jede Piste mit grobem Spieler (±0,12 s) auf Einsteiger und Normal, Mittelfeld auf Normal, wer nichts tut bleibt deutlich dahinter.

## 0.2.4 – Skicross und Skibergsteigen: zwölf Strecken, Ringe statt Hämmern

- **Skicross: zwölf Strecken** (vorher drei) in zwölf Orten des Pools, mit eigenem Licht: Wellenrodeo, Bermenbahn, Kanyonflug, Stufenleiter, Waldpfad (schmal), Flutlichtrampe (Nacht in der Stadt), Gletscherbreite (lang und breit), Fjordkante, Nebelgrat; die ersten drei bleiben und haben nun auch einen Ort. Die Ortswahl hat die Spalte Ort; das Dorf, die Lifte und die Bäume sind die des Ortes.
- **Skicross: eine Aufgabe je Abschnitt**: Start, Wellen, Vorspringen, Überholen im Windschatten und der Hechtsprung ins Ziel sind je ein Tipp im Ring um die Aktionstaste („Perfekt!/Gut/Zu früh/Zu spät“); Linie, Hocke und Bremsen hält der Fahrer von selbst, Stick und Trigger sind nur noch Zugabe. Auf Einsteiger laufen Stockschub, Pumpen, Vorspringen, Überholen und Hechtsprung von selbst (Option „Hilfen“).
- **Skicross: Teamformat** als Platz „… · Team“ zu jeder Strecke: Nationen zu drei Fahrern (du mit zwei Computerkollegen), Mannschaftswertung aus den Weltcuppunkten der Plätze.
- **Skicross: Zielfoto** bei weniger als einer Zehntelsekunde Abstand (Wiederholung am Ziel und Zielfoto), Tempogefühl (Kurvenneigung der Kamera, Pistenspuren, Unschärfe je Grafikstufe), Erste Schritte (DE/EN).
- **Skibergsteigen: zwölf Strecken** (vorher drei) in zwölf Orten: Gipfelgrat (Bootpack), Langer Atem (lange Fellanstiege), Steilkante, Nächtlicher Jäger (Stirnlampen), Stadtsprint, Sonnenkar, Eisrinne, Karwand, Fjellrücken; mit dem Dorf und dem Panorama des Ortes.
- **Skibergsteigen: einfachere Wechsel**: eine Spitzkehre hat einen Ring, jeder Wechsel zwei, alle auf der Aktionstaste (das Dazwischen läuft von selbst); auf Einsteiger tippt das Spiel sie selbst. Die Abfahrt fährt bei neutralem Stick die Tore und die Hocke selbst. Erste Schritte (DE/EN).
- **Rumble** nur für Menschen (Gatter, Landungen, Kontakte, Wechsel); in der Demo nie.
- Prüfungen `skicross` und `skimo`: alle Strecken, Teamformat, und ein simulierter grober Spieler (nur an den gezeigten Ringen, ±0,13 s, nie am Stick) auf Einsteiger und Normal – kommt ins Ziel, auf Normal im Mittelfeld; wer nichts tut, ist deutlich schlechter.

## 0.2.3 – Snowboard: Big Air und Halfpipe

- **Snowboard Big Air**: vierzehn Anlagen (fünf Gerüstrampen in Städten bei Nacht, neun Kicker in Orten des Ortspools), drei Läufe, die zwei besten in verschiedenen Richtungen zählen, Quali und Finale, fünf Richter. Der Trick wird vorher grob gewählt (Richtung, Drall, Art, Griff); Absprung und Landung sind Ringe, die Drehung läuft, solange die Taste gehalten wird, und wird zum Ziel hin langsamer; der Zähler zeigt die Drehung beim Loslassen.
- **Snowboard Halfpipe**: vierzehn Superpipes (Wände 5,6–6,9 m, Tag, Nacht, Schneefall, Abendrot, Nebel), Tricks vorher planen, Pumpen im Takt unten, Absprung am Rand, ein Lauf von fünf oder sechs Tricks wird als Ganzes gewertet; Quali und Finale, der beste Lauf zählt.
- **Der Snowboarder**: Figur auf dem Brett (regular/goofy), weite Kleidung, Helm und Brille, vier Brettgrafiken, sechs Griffe.
- Auf Einsteiger lässt das Spiel die Drehung los, landet und greift; Erste Schritte für beide; Tempogefühl auf der Rampe und in der Pipe; Rumble nur für Spieler.
- Prüfung `snowboard` (Trickwerte, Richter, Drehung, Zählregel, jede Anlage mit grobem Spieler, Computerfahrer).

## 0.2.2 – Curling und Eisstockschießen: viele Orte, klare Steuerung

- **Curling: sechzehn Bahnen** (vorher vier) in Orten des Ortspools: Stahlhallen (Metropol-Arena, Nordstadt-Dom), alte Holzhallen (Val Marmotte, Torre Pallida, Estany Blau), kleine Vereinshallen (Almrausch, Hemlock Inlet, Bukový Hřeben) und Natureis unter freiem Himmel (Bergsee Silberjoch, Flutlichtbahn Ytterhavn, Kaamos-Bahn, Dorfbahn Eagle Ridge). Jede Bahn hat ihr eigenes Eis (Geschwindigkeit und Drall), ihr Publikum und ihr Licht; die Ortswahl hat die Spalte Ort. Die ersten vier bleiben.
- **Eisstockschießen: fünfzehn Orte** (vorher drei): Dorfweiher, Seen und Fjord in Orten des Pools (Wiesen und Bauernhäuser, Moos und Birken, Tannenwald, Gletschersee, Morgenlicht), eine Flutlichtbahn mit Hütte und Glühweinstand, Winterbahnen unter Dach (Holzhalle, Vereinshalle) und zwei weitere Zielschießen. Eigenes Eis je Ort (Geschwindigkeit, Wellen); Rekorde je Ort unter ihrem festen Schlüssel.
- **Curling: eine Aufgabe je Abschnitt**: der Skip schlägt Schüsse vor (ins Haus, Guard, Rauswurf), Pfeil links/rechts wählt, kein feiner Stickwinkel mehr; das Gewicht ist ein Ring um die Aktionstaste mit „Perfekt!/Gut/Zu früh/Zu spät“ auf der Marke der Nadel; gewischt wird auf Zuruf des Skips durch Halten, auf Einsteiger machen es die Kehrer von selbst (Option „Hilfen“). Auf Einsteiger und Normal hat der Spieler den letzten Stein des ersten Ends.
- **Eisstockschießen: eine Aufgabe je Abschnitt**: der Moar schlägt Würfe vor (legen, Schuss, Daube schieben), die Linie rastet ein; beim Ausholen schließt sich ein Ring, losgelassen wird im Takt, das Gewicht rastet auf der Marke ein (auf Einsteiger weiter, Option „Hilfen“). Der Computer auf Normal trifft etwas genauer.
- **Erste Schritte** für Curling und Eisstockschießen (30–60 s, überspringbar, beim ersten Start angeboten, im Menü wiederholbar; `--tutorial --play --sport 3` / `--sport 19`).
- **Rumble** nur für Menschen: Wurf, „Perfekt!“, Steinstöße, Wischen; in der Demo nie.
- Prüfung `curling` und `eisstock`: alle Orte (Namen, Schlüssel, Orte, Hallenarten, Eis) und ein simulierter grober Spieler (erster Vorschlag, Tippen ±0,15 s, Wischen auf Zuruf mit Reaktionszeit) auf Einsteiger, Normal und Profi; wer nichts tut, verliert deutlich.

## 0.2.1 – Eis: dreizehn Orte, Teamverfolgung, Überholen ohne Stick

- **Eisschnelllauf und Shorttrack: je dreizehn Orte** in Orten des Ortspools (Stahlhallen, alte Holzhallen, Vereinshallen, Natureis unter freiem Himmel mit Dorf und Panorama; Tag und Nacht, kleine und große Tribünen). Die Ortswahl hat die Spalte Ort und Nation; ein Platz ist Ort mal Strecke, die alten Plätze (nur die Strecke) laufen auf dem klassischen Oval weiter, die Rekorde bleiben je Strecke. Die Eisgeschwindigkeit hängt am Ort (Stahlhalle schnell, Natureis langsam, dünne Luft in der Höhe schnell).
- **Teamverfolgung** im Eisschnelllauf: drei Läufer, Windschatten, der Wechsel vorn mit dem Ring auf der Aktionstaste; gegen ein Computerteam, gewertet der Dritte.
- **Überholen ohne Stick** im Massenstart und Shorttrack: ein Ring um die Aktionstaste, wenn man hinter einem Langsameren steckt; gut getimt gibt es einen Schub, auf Einsteiger geschieht es im Takt von selbst. Im Shorttrack hält der Läufer seine Linie selbst, nimmt nur so viel Innenlinie, wie die Kufen tragen, und fährt nicht auf.
- **Erste Schritte** für den Shorttrack, den Massenstart und die Teamverfolgung.
- **Shorttrack**: Tempogefühl wie im Eisschnelllauf (Verfolgerkamera, Unschärfe, Kufenkratzen, Rütteln bei Berührungen).
- **Zielfoto, Fehler behoben**: der graue Kasten (die Entfernungstafel an der Linie) steht nicht mehr im Bild, der Zeitnahmeturm zeigt statt eines leeren rosa Rechtecks eine Anzeige mit Ziffern.
- Prüfung `skating`: Teamverfolgung (Zeiten, Wechsel, Beine), grober Spieler im Shorttrack und im Massenstart mit dem Überholring.

## 0.2.0 – große Runde: spielbar, verständlich, schnell

- **Erste Schritte**: ein geführtes Tutorial für jede Sportart (zuerst Slalom und Eisschnelllauf). Beim ersten Start einer Sportart fragt das Spiel „Ja / Später / Nie“; im Menü der Sportart steht „Erste Schritte“, solange es für sie eines gibt. Das Spiel wartet oder läuft langsamer, bis du den Schritt gemacht hast. Tab beendet es jederzeit. Zum Ansehen: `--tutorial`.
- **Takt-Hinweis**: der Ring, der sich um das Tastensymbol schließt, und das Wort („Perfekt!“, „Gut“, „Zu früh“, „Zu spät“, „Andere Seite!“) sind jetzt überall dasselbe; Slalom und Eisschnelllauf nutzen es, die Fenster hängen an der Schwierigkeit.
- **Hilfen**: neue Option „Hilfen: auf Einsteiger / immer / aus“. Nebenhandlungen, die ein Spieler sonst per zweiter Taste erledigt, übernimmt das Spiel auf Einsteiger von selbst; im Eisschnelllauf ist das die Kufe im Ziel.
- **Tempogefühl**: gemeinsame Verfolgerkamera (Sichtfeld wächst mit dem Tempo, Wiegen im Takt, Rütteln an Unebenheiten, Kurvenneigung), Unschärfe-Kurve und Pistenspuren, die mit dem Tempo vorbeiziehen. Der Eisschnelllauf nutzt sie mit unverändertem Aussehen.
- **Zielfoto**: bei einem Zieleinlauf unter 0,10 s eine Zeitlupe an der Linie und danach das Linienscan-Bild; überspringbar. Zuerst im Eisschnelllauf (`--photo-finish` zum Ansehen).
- **HUD-Größe** 90 bis 130 % in den Optionen; die Menüs passen sich an. Die Optionen stehen in zwei Spalten.
- **Versionsnummer** im Hauptmenü, dieses Änderungsprotokoll.
- **Speichern**: Einstellungen und Karriere werden zuerst in eine Hilfsdatei geschrieben und dann umbenannt; eine Sicherung (`.bak`) bleibt liegen und wird gelesen, wenn die Hauptdatei kaputt ist. Bei einem Absturz schreibt das Spiel ein Protokoll in den Datenordner.
- **Platz für mehr Orte**: die festen Grenzen für Schanzen, Pisten, Bahnen und Anlagen sind auf mindestens 20 angehoben; die Ortswahl scrollt und zeigt bei vielen Orten Name, Ort, Länge und Bestzeit.
- **Neue Sportarten als Gerüst**: Langlauf-Sprint, Snowboard Big Air, Snowboard Halfpipe (noch ohne Spiel, nicht in Saison, Spielen und Karriere).
- **Skispringen: 16 Schanzen**: acht neue in Orten des Ortspools – Fjordkante (über einem Fjord), Stadtlicht (Stadt bei Nacht), Tannenforst (Wald im Schneefall), Nordlicht und Seekönig (Flugschanzen, Lappland und zugefrorener See), Kirschhang (Hügelstadt), Steppenfels (Hochplateau), Granitzahn (Tatra). Die ersten acht bleiben, wie sie waren. Orte bringen Panorama, Dorf mit Hotels und Liften auf ebenen Absätzen am Hang, Wald, Wasser im Tal, Licht und Wetter; die Ortswahl hat eine Spalte Ort. Die Tagesaufgabe wählt aus allen 16 (der Hang eines Datums kann sich dadurch geändert haben).
- **Nordische Kombination**: zu jeder Schanze eine eigene Loipe im selben Ort (16 Kombinationen, die Loipe wird beim ersten Mal aus ihrem Wert gesucht: keine zu enge Kurve, kein Schnee über der Spur). Das Feld des Laufs richtet sich nach einem Läufer, der den Takt grob hält. Bestzeiten der Kombination zählen jetzt je Schanze.
- **Skispringen: eine Aufgabe je Abschnitt**: der Absprung ist ein Ring um das Tastensymbol mit „Perfekt!/Gut/Zu früh/Zu spät“, der Telemark ebenso (Einsteiger und Normal). Auf Einsteiger öffnet das Spiel das V, hält Spur und Körper und setzt den Telemark zur Not selbst (Option „Hilfen“); auf Normal reicht ein voller Stickausschlag, kein feiner Winkel.
- **Langlauf der Kombination**: der Takt als Ring mit Wort; auf Einsteiger wählt das Spiel die Seite des Stoßes.
- **Erste Schritte** für Skispringen und Nordische Kombination (30–60 s, überspringbar, beim ersten Start angeboten, im Menü wiederholbar; `--tutorial --play`, `--tutorial --nordic`).
- **Rumble** beim Springen nur für Menschen: Absprung (knackig bei perfektem, dumpf bei schwachem), Anlauf, Telemark, Landungsstärke, Sturz; im Lauf der Takt. Tempogefühl: Pistenspuren im Flug und weniger Unschärfe je Grafikstufe (aus auf niedrig).
- Prüfung `jumping`: 16 Schanzen mit Orten, Loipen der Kombination und ein simulierter grober Spieler (Ring-Takt ±0,12 s, nur volle Stickausschläge): auf Einsteiger und Normal ohne Sturz auf jeder Schanze, im Mittelfeld; wer nichts tut, wird deutlich schlechter. Dasselbe für den Langlauf.
- **Alpin (Abfahrt, Riesenslalom, Slalom, Parallelslalom)**: je zwölf Orte. Die Abfahrt hat sechs neue Pisten (Adlerhorst, Nebelzeder, Steinpass, Nordlicht, Granitkamm, Rosenzinne), der Riesenslalom fährt auf denselben zwölf Bergen mit eigener Länge, Torzahl und Torabstand, der Slalom acht neue Hänge, der Parallelslalom zehn neue. Jeder neue Ort liegt in einem Ort des Ortspools (Panorama, Dorf mit Hotels und Liften auf einer Ebene neben dem Ziel, Wald mit Baumgrenze, Schneefarbe, Licht) und hat Nacht-, Nebel-, Abend- oder Morgenlicht nach seinem Ort; in der Ortswahl gibt es eine Spalte Ort und Nation.
- **Abfahrt: lesbare Steuerung**: eine Linienführung hält die Spur, du wählst mit dem Stick nur die Seite (zum nächsten Tor hin); ein Pfeil unten im Bild zeigt die Seite des nächsten Tors. Auf Einsteiger (und mit „Hilfen: immer“) hält die Hilfe die Linie ganz, geht auf den Geraden von selbst in die Hocke, nimmt oben herum etwas Tempo heraus und fängt dich am Netz ab (die Ski schleifen am Zaun, statt dass der Lauf endet); in der Luft darf der Fahrer etwas mehr nachsteuern.
- **Riesenslalom: Takt statt Stick-Winkel**: der Fahrer carvt die Linie selbst, du tippst die Aktionstaste, wenn du ein Tor passierst (Ring um das Tastensymbol, „Perfekt!/Gut/Zu früh/Zu spät“); ohne Tippen rutscht er, das Tempo regelt er selbst.
- **Erste Schritte** auch für Abfahrt, Riesenslalom und Parallelslalom.
- **Tempogefühl** in Abfahrt und Riesenslalom über die gemeinsame Verfolgerkamera (Neigung in Kurven, Rütteln bei Landung, Netz, verpasstem Tor und Sturz), Unschärfe und Pistenspuren je nach Grafikstufe (aus auf niedrig); im Slalom und Parallelslalom leiser. Das Gamepad rüttelt bei Kantenrattern, Landungen, Tippen im Takt, Netz und Toren.
- **Zielfoto im Parallelslalom** bei einem Duell unter 0,10 s.
- Prüfung `downhill`: ein simulierter grober Spieler fährt jede Abfahrt und jeden Riesenslalom auf Einsteiger und Normal ohne Sturz und ohne verpasstes Tor; wer nichts tut, wird nicht Mittelfeld. Der Slalom-Check läuft über alle zwölf Hänge.
- Intern: `Game.cpp` ist in acht Dateien nach Aufgaben geteilt.
- **Bildrate** 90, 45 und 40 zusätzlich; der Bildschirmtakt bleibt an, wenn er die Rate ganzzahlig teilt, sonst gleichmäßiger Uhrtakt. `--pace` misst die Gleichmäßigkeit.
- **Akku-Schätzung** am Steam Deck („Akku ≈ 2:40 h“) in den Optionen, in der Pause und neben der Bilderanzeige.
- **Prüfwerkzeuge**: `--soak` (Dauerlauf mit Speicher- und OpenGL-Zählung), `--fuzz` (Zufallsspieler, Hänger und ungültige Zahlen), `--sweep` mit `tools/sweep.py` (Bildvergleich).
- **Skicross**: Zurück verlässt jetzt auch einen laufenden Lauf (bisher nur der Zuschauer; gefunden vom Zufallsspieler).
- **Steam Input**: Vorlage für die Controller-Belegung des Decks und Aktionsmanifest unter `Deploy/steam_input/`, Anleitung in `docs/STEAM.md`.
- **Bob, Skeleton, Rodeln: vierzehn Bahnen** auf denselben Strecken für alle drei: acht neue (Adlerkreisel mit dem großen Kreisel, Nebelrinne als Natureisbahn mit niedrigen Wänden, Tannenzwinge kurz und technisch, Polarbogen mit langen schnellen Bögen unter Flutlicht, Zedernschlucht, Lichtermeer zwischen Hochhäusern, Mesaschuss in dünner Luft, Fjordglut). Jede liegt in einem Ort des Ortspools (Panorama, Dorf mit Hotels und Liften am Start und am Ziel, Wald mit Baumgrenze, Licht); die sechs alten haben auch einen Ort bekommen, Namen, Verlauf und Rekorde bleiben. Die Ortswahl zeigt die Spalte Ort und Nation.
- **Bob, Skeleton, Rodeln: Takt statt Stick**: Anschieben und jede Kurve sind ein Tipp in einem Ring um das Tastensymbol („Perfekt!/Gut/Zu früh/Zu spät“); der Pilot lenkt und dämpft das Schaukeln selbst, du gibst den Moment. Je genauer der Tipp, desto ruhiger die Linie; ohne Tipp schaukelt und bremst der Schlitten. Das Einsteigen ist automatisch, auf Einsteiger („Hilfen“) kippt der Bob nicht. Stick und Lenkseile lenken nur noch zusätzlich.
- **Erste Schritte** für Bob, Skeleton und Rodeln (Start, Anschieben, Einsteigen, die ersten Kurven).
- **Tempogefühl** in Bob, Skeleton und Rodeln: tiefe, dichte Kamera über die gemeinsame Verfolgerkamera (Sichtfeld wächst mit dem Tempo, Neigung mit der Wand, Stoß bei jedem Kurveneingang und jeder Wand), Unschärfe ab etwa 45 km/h und Kratzer im Eis, die am Kanal vorbeiziehen, je nach Grafikstufe (aus auf niedrig); Wind und Kufen folgen dem Tempo. Das Gamepad rüttelt bei Anschub, Einsteigen, Kurve, Wand, Sturz und Ziel, nie in der Vorführung.
- Prüfung `bob`: mindestens zwölf Bahnen mit eigenem Ort, ein simulierter grober Spieler (Tipps ±0,14 s daneben, kein Stick) kommt in allen drei Sportarten auf Einsteiger und Normal ohne Sturz ins Ziel und landet im Feld; wer nichts tut, ist 20–30 % langsamer.
- **Biathlon: fünfzehn Stadien**: zwölf neue, jedes in einem Ort des Ortspools (Polarmorgen, Sternenhain, Gipfelrunde, Nebelwiese, Fjordkante, Granitpass, Zederhöhe, Schneeglocke, Stadtschleife, Hochmesa, Buchenkamm, Regenwaldrunde) mit Panorama, Dorf, Wald, Stadion mit Schießstand, eigenem Umriss, eigener Rundenlänge, eigenen Anstiegen und eigenem Wetter (Flutlichtnächte, Nebel, Schneefall); die Ortswahl hat eine Spalte Ort. Die ersten drei bleiben.
- **Biathlon: eine Aufgabe je Abschnitt**: der Lauf ist wie in der Kombination ein Ring mit Wort; am Schießstand schließt sich ein Ring im ruhigen Moment des Atems, Schuss im Ring trifft. Einsteiger: das Spiel legt das Fadenkreuz auf die Scheibe und hält die Luft an, geht bergab selbst in die Hocke; Normal: das Kreuz sitzt nahe der Scheibe, der Stick darf nachführen, die Luft hältst du; Profi: zielen wie bisher.
- **Mixed-Staffel** (drei Orte): vier Etappen, eine oder alle läufst du, drei Reserve-Patronen je Schießen, die Wechselzone als Ring um die Aktionstaste.
- **Biathlon: Erste Schritte** (Takt, Schießstand, ein Schuss) und Tempogefühl in den Abfahrten (Verfolgerkamera, Unschärfe, Pistenspuren), Rumble nur für Menschen: Schuss (Treffer und Fehler verschieden), Wechsel.
- **Biathlon: kürzere Ladezeit**: das Gelände wird nicht mehr für jeden Punkt gegen alle 975 Loipenstücke gerechnet, sondern in Gittern; das Stadion steht nach etwa 60 statt 180 ms, bis zum zweiten Bild vergehen etwa 470 statt 640 ms; auf dem PC 1,41 statt 1,62 ms je Bild.
- **Langlauf-Sprint**: eine richtige Sportart mit vierzehn Strecken von 1,2 bis 1,8 km in Orten des Ortspools; Qualifikation gegen die Uhr, Viertel-, Halbfinale und Finale zu sechst, Windschatten, Überholen per Tipp im Ring (ohne Stick), Ausfallschritt im Ziel, Zielfoto, Erste Schritte; die Computerläufer fahren die Läufe des Spielers wirklich mit.
- Prüfung `biathlon`: Stadien und Orte, Reserve-Patronen und Atem, Staffel, Sprintstrecken, und ein simulierter grober Spieler (Ring ±0,12 s, nie ein feiner Stickwinkel) läuft auf Einsteiger und Normal jedes Stadion und jede Sprintstrecke zu Ende und liegt im Mittelfeld; wer nichts tut, kommt nie ins Ziel.
