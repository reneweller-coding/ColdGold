# Änderungen

Die neueste Version steht oben. Die Versionsnummer steht in `CMakeLists.txt` (`project( ColdGold VERSION … )`) und unten rechts im Hauptmenü.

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
