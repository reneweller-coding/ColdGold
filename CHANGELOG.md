# Änderungen

Die neueste Version steht oben. Die Versionsnummer steht in `CMakeLists.txt` (`project( ColdGold VERSION … )`) und unten rechts im Hauptmenü.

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
