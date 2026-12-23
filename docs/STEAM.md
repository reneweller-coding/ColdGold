# Cold Gold auf Steam

Was im Spiel vorbereitet ist und was du in Steamworks selbst tun musst. Auf diesem Rechner gibt es weder das
Steamworks-SDK noch eine App-ID: **der Steam-Zweig des Codes ist nie kompiliert und nie gegen Steam gelaufen.** Er ist
klein, steht an einer Stelle (`src/Steam.cpp`, zwischen `#ifdef COLDGOLD_STEAM` und `#else`) und folgt dem Muster der
SDK-Beispiele. Ohne das Flag wird nur der leere Zweig gebaut, das Spiel ist dann unverändert.

## Im Code vorbereitet

- `src/Steam.h/.cpp`: Start (`SteamAPI_Init`), Callbacks einmal pro Bild, Erfolge, Bestenlisten, Cloud-Abfrage.
- **Erfolge:** alle 64 (`src/Achievements.cpp`, die API-Namen stehen unten) gehen über `unlockAchievement()` an
  `steamUnlock()`. Erfolge, die vor dem Eintreffen der Steam-Statistik (`UserStatsReceived_t`) oder offline erreicht
  wurden, werden gemerkt und danach in einem Rutsch gesetzt und gespeichert; Steam behält jeden nur einmal
  (`GetAchievement` vor `SetAchievement`). Beim Start werden alle schon erreichten nachgereicht.
- **Bestenlisten:** jede neue persönliche Bestleistung (nicht in der Demo) wird mit `steamScore()` hochgeladen
  (`FindOrCreateLeaderboard` + `UploadLeaderboardScore`, Methode „beste behalten“). Die Liste legt das Spiel beim
  ersten Eintrag selbst an; eine vorher in Steamworks angelegte Liste mit gleichem Namen wird unverändert benutzt.
  Namen, Sortierung, Einheit:

  | Name | Sortierung | Wert |
  |---|---|---|
  | `hill:<Schanze>` | absteigend | Weite in Zentimetern |
  | `downhill:<Piste #Version>`, `giant:…`, `slalom:…`, `parallel:…`, `skicross:…` | aufsteigend | Zeit in Millisekunden |
  | `bob:<Bahn #Version>`, `skeleton:…`, `luge:…` | aufsteigend | Zeit in Millisekunden |
  | `biathlon:<Ort>`, `skimo:<Strecke>`, `speedskate:<Ort>`, `shorttrack:<Ort>` | aufsteigend | Zeit in Millisekunden |
  | `aerials:<Ort>`, `moguls:<Strecke>` | absteigend | Richterpunkte mal 100 |
  | `eisstock:<Ort>` (auch das Zielschießen) | absteigend | Punkte |
  | `career:season` | absteigend | Weltcup-Punkte der besten Karrieresaison |

  Die Version im Namen (`#2`) trennt Zeiten alter und neuer Streckenfassungen. `ColdGold.exe --steam-list` druckt
  alle Erfolge (tabulatorgetrennt, zum Einfügen in eine Tabelle) und diese Liste und sagt, ob Steam und die Cloud
  laufen; das geht auch ohne SDK.
- **Steam Cloud: Auto-Cloud** (keine Programmierung, nur die Einstellung unten). Es werden keine Remote-Storage-Aufrufe
  im Spiel gemacht, weil das Spiel seine Dateien ohnehin selbst im Datenordner liest und schreibt: `settings.ini`
  (Einstellungen, Rekorde, Erfolge, Statistik), `career1.txt` … `career3.txt` (die drei Karriere-Spielstände) und
  `ghosts/*.ghost` (Geisterfahrten). Steam lädt vor dem Start herunter und nach dem Beenden hoch. `steamCloudActive()`
  fragt nur ab, ob die Cloud für Konto und Spiel an ist (für `--steam-list`).
- Bauen mit Steam:
  `cmake --preset msvc -DCOLDGOLD_STEAM=ON -DSTEAMWORKS_SDK=C:/pfad/zum/steamworks_sdk/sdk`
  (Linux: `bash Deploy/build_linux.sh` mit denselben `-D`-Werten). `steam_api64.dll` bzw. `libsteam_api.so` wird
  neben das Programm kopiert.

## Was du tun musst

1. **App-ID:** Steamworks-Partnerkonto, App anlegen, die App-ID notieren. Zum lokalen Testen eine Textdatei
   `steam_appid.txt` mit nur der App-ID neben `ColdGold.exe` legen (nicht ins Paket für Kunden).
2. **SDK:** Steamworks-SDK von partner.steamgames.com laden und entpacken; der Ordner `sdk` (mit `public/steam/steam_api.h`)
   ist `STEAMWORKS_SDK`. Bauen wie oben. Beim ersten Bauen die Fehler des Steam-Zweigs melden: er wurde nie übersetzt.
3. **Erfolge eintragen:** Steamworks → App-Verwaltung → Statistiken und Erfolge → Erfolge. Für jede Zeile der Tabelle
   einen Erfolg mit dem **API-Namen** (genau so, Großbuchstaben) anlegen, den Anzeigenamen und die Beschreibung auf
   Deutsch und Englisch (Sprachen `german` und `english` hinzufügen), nicht versteckt, und zwei Symbole je Erfolg
   (erreicht und nicht erreicht, 256 × 256, farbig bzw. grau). Danach **veröffentlichen** (der Knopf „Publish“ der
   Statistik-Seite). Die Tabelle erzeugt `ColdGold.exe --steam-list` auch selbst.
4. **Bestenlisten:** nichts ist Pflicht, das Spiel legt sie an (siehe oben). Wer sie vorher selbst anlegen will (Namen
   prüfen, Anzeige festlegen): Steamworks → Statistiken und Erfolge → Bestenlisten, Name wie in der Tabelle, Sortierung
   und Anzeige wie dort („Zeit“ in Millisekunden bzw. „numerisch“), „Nutzer können Einträge ändern“ aus.
5. **Cloud (Auto-Cloud):** Steamworks → App-Verwaltung → Anwendung → Steam-Cloud: Byte-Kontingent 50 MB, Dateien pro
   Nutzer 500. Unter „Auto-Cloud“ Wurzelpfade eintragen:
   - Wurzel `WinAppDataRoaming`, Unterverzeichnis `ColdGold`, Muster `settings.ini`, Betriebssystem Windows.
   - Wurzel `WinAppDataRoaming`, Unterverzeichnis `ColdGold`, Muster `career*.txt`, Windows.
   - Wurzel `WinAppDataRoaming`, Unterverzeichnis `ColdGold/ghosts`, Muster `*.ghost`, Windows.
   - Für Linux/Steam Deck jeweils **Wurzel-Überschreibung**: Betriebssystem Linux, neue Wurzel `LinuxXdgConfigHome`,
     Pfad `ColdGold` durch `coldgold` ersetzen (das Spiel nutzt dort `~/.config/coldgold`, kleingeschrieben).
   - **Zu entscheiden:** `settings.ini` enthält auch Fenstergröße, Anzeigeart, Tastenbelegung und die Gamepad-Belegung. Mit
     der Cloud überschreiben sich PC und Deck darin gegenseitig. Wer das nicht will, lässt `settings.ini` aus der Cloud
     und teilt nur `career*.txt` und `ghosts/*.ghost` (dann bleiben aber auch die Rekorde und Erfolge pro Gerät; Erfolge
     und Bestenlisten sind ohnehin bei Steam).
6. **Depots und Veröffentlichung:** Depots für Windows und Linux (`dist/ColdGold-…-linux-x86_64.tar.gz`), Startoption
   (Windows `ColdGold.exe`, Linux `ColdGold`), Shop-Bilder aus `G:/Tools/Games/_SteamArt`.
7. **Steam-Deck-Prüfung:** Gamepad überall bedienbar, Vollbild beim ersten Start; die Bildzeiten auf dem Deck
   (`bash tools/bench.sh ./ColdGold`, Werte in der README).
8. **Prüfen, sobald es läuft:** Steam-Client an, Spiel aus Steam starten, `--achievement FIRST_JUMP` (Hinweis erscheint,
   der Erfolg steht in Steam), eine Bestzeit fahren (Liste erscheint im Steamworks-Menü), auf einem zweiten Rechner
   starten und die Cloud-Dateien vergleichen.

## Steam Input für das Steam Deck

Das Spiel liest das Gamepad **über raylib**, ruft die Steam-Input-API nicht auf und braucht sie auch nicht: Steam zeigt
ihm das Deck als Xbox-Pad (linker Stick, beide Trigger analog, A B X Y, Steuerkreuz, Schultertasten, Start/Select), und
das Spiel schreibt dann die Namen des Decks auf den Bildschirm (A B X Y, L1 R1, L2 R2). Zwei Dateien unter
`Deploy/steam_input/` bereiten das vor; beide schreibt `python tools/make_steam_input.py` neu (`--check` prüft sie nur).

| Datei | Wozu |
|---|---|
| `controller_neptune_coldgold.vdf` | **Vorlage für die Controller-Belegung des Decks**: linker Stick als linker Stick, Trigger analog (die Abfahrt, Slalom, Eisschnelllauf und Biathlon lesen ihren Weg, nicht nur „gedrückt“), A/B/X/Y, Steuerkreuz, L1/R1, Menü und Ansicht. **Trackpads, rechter Stick, Rücktasten und Gyro tun nichts** (das Spiel braucht sie nicht, Menüs gehen mit Steuerkreuz und Stick; wer will, legt die Maus auf das rechte Trackpad, es schadet nicht). Das ist die Datei, die am Deck wirkt. |
| `game_actions_APPID.vdf` | **Aktionsmanifest** mit den Aktionen des Spiels in Sätzen (Menü, Skispringen, Alpin, Skicross, Eiskanal, Laufen und Schlittschuh, Biathlon, Curling und Eisstock, Freestyle, Skibergsteigen), jede mit deutschem und englischem Text. Steam zeigt diese Namen in der Controller-Belegung (mit den Glyphen des Decks auf der Taste, auf der sie liegen) und in Community-Belegungen. Zur App-ID umbenennen (`game_actions_<App-ID>.vdf`) und in Steamworks unter *Steam Input* hochladen. Solange das Spiel die API nicht aufruft, schaltet es keine Sätze um; der Manifest-Text ist dann die lesbare Beschreibung, was jede Taste je nach Sportart tut. |

**Vorlage benutzen (Deck, als Nicht-Steam-Spiel oder später als Steam-Spiel):**

1. Die Datei auf das Deck kopieren, im Desktop-Modus nach `~/.steam/steam/controller_base/templates/` (der Name muss mit
   `controller_neptune_` anfangen und auf `.vdf` enden, so wie er ist).
2. Im Spielmodus: Cold Gold → Zahnrad → **Controller-Einstellungen** → **Belegung wählen** → **Vorlagen** → „Cold Gold“.
   Oder am PC in Steam: Bibliothek → Cold Gold → Controller → Belegung → Vorlagen (das Deck muss angeschlossen oder
   als Controller-Typ gewählt sein).
3. Bestätigen. Wenn die Taste im Spiel „A“ heißt und der linke Stick durch die Menüs geht, stimmt sie.

Ohne die Vorlage geht es auch: Steams eigene Vorlage „Gamepad“ belegt dasselbe. Die eigene hält nur fest, was das Spiel
erwartet (und dass ein Trackpad nicht ungewollt die Maus bewegt), und ist der Ort, an dem eine künftige Belegung
(zum Beispiel Rücktasten als zweite Aktionstaste) hineinkommt. **Nicht am Deck ausprobiert:** die Dateien folgen dem
Format von Steams eigenen Vorlagen (`controller_neptune_gamepad+mouse.vdf` im Steam-Ordner); wenn Steam eine ablehnt,
bitte `tools/make_steam_input.py` ansehen. Ein Gyro ist nicht Teil davon (siehe README, „Gyro am Steam Deck“, wer ihn
trotzdem will).

**Bildrate und Akku am Deck:** Der Bildschirm läuft mit 40, 45, 60 oder 90 Hz (Schnelleinstellungen → Bildwiederholrate,
Bilder pro Sekunde begrenzen). Die Option **Bildrate** (unbegrenzt, 90, 60, 45, 40, 30) sollte dazu passen: Teilt der
Bildschirmtakt die Rate ganzzahlig (90 auf 90 Hz, 45 auf 90 Hz, 30 oder 60 auf 60 Hz), bleibt der Bildschirmtakt
eingeschaltet und jedes Bild steht gleich lange; sonst (45 auf 60 Hz) schaltet das Spiel den Takt ab und taktet nur mit
der Uhr, statt abwechselnd ein und zwei Aufrufe zu zeigen. Unter *Optionen* steht rechts oben, wie lange der Akku beim
jetzigen Verbrauch reicht („Akku ≈ 2:40 h“; nur am Deck und nur im Akkubetrieb, ein gleitender Mittelwert über etwa
zwanzig Sekunden), ebenso in der Pause und neben der Bilderanzeige.

## Erfolge (API-Namen für Steamworks)

| API-Name | Name Deutsch | Name English | Beschreibung Deutsch | Description English |
|---|---|---|---|---|
| FIRST_JUMP | Abgehoben | Lift-off | Einen Sprung gestanden | Land a jump on your feet |
| K_POINT | Über den K-Punkt | Past the K point | Hinter dem K-Punkt gelandet und gestanden | Land beyond the K point and stay up |
| HILL_SIZE | Hill Size | Hill size | Hinter der Hill Size gestanden | Land beyond the hill size and stay up |
| FLYING_200 | Skiflieger | Ski flyer | 200 Meter weit gestanden | Land a 200-metre jump |
| PERFECT_JUMP | Lehrbuchsprung | Textbook jump | Perfekter Absprung und sauberer Telemark | A perfect take-off and a clean telemark |
| JUMP_WIN | Schanzensieg | Hill winner | Einen Skisprung-Wettkampf gewonnen | Win a ski jumping competition |
| TOUR_WIN | Tourneesieger | Tour winner | Die Tournee über vier Schanzen gewonnen | Win the four-hill tour |
| DOWNHILL_WIN | Abfahrtskönig | Downhill king | Ein Abfahrtsrennen gewonnen | Win a downhill race |
| GIANT_WIN | Torjäger | Gate keeper | Einen Riesenslalom gewonnen | Win a giant slalom |
| BOB_WIN | Eiskanal | Ice channel | Ein Bobrennen gewonnen | Win a bobsleigh race |
| SKELETON_WIN | Kopf voran | Head first | Ein Skeletonrennen gewonnen | Win a skeleton race |
| BIATHLON_WIN | Ausdauer | Stamina | Ein Biathlonrennen gewonnen | Win a biathlon race |
| BIATHLON_CLEAN | Null Fehler | Clean sheet | Ein Biathlonrennen ohne Fehlschuss | A biathlon race without a miss |
| CURLING_WIN | Hammer | Hammer | Ein Curlingspiel gewonnen | Win a curling game |
| GAMES_GOLD3 | Goldregen | Golden rain | Drei Goldmedaillen bei einmal Winterspielen | Three golds in one winter games |
| GAMES_HERO | Medaillenspiegel | Top of the table | Winterspiele an der Spitze des Medaillenspiegels beendet | Finish the winter games top of the medal table |
| SLALOM_WIN | Kurvenkönig | Turn king | Einen Slalom gewonnen | Win a slalom |
| SLALOM_CLEAN | Sauber durch | Clean through | Einen Slalomlauf ohne Stangenberührung | A slalom run without touching a pole |
| SLALOM_RHYTHM | Im Takt | On the beat | Neun von zehn Kanten eines Slalomlaufs im Takt | Nine of ten edges of a slalom run on the beat |
| PARALLEL_WIN | Duellsieger | Duel winner | Einen Parallelslalom gewonnen | Win a parallel slalom |
| PARALLEL_PHOTO | Fotofinish | Photo finish | Ein Duell mit weniger als 0,05 s Vorsprung gewonnen | Win a duel by less than 0.05 s |
| PARALLEL_CLEAN | Glatter Lauf | Smooth heat | Ein Duell ohne Stangenberührung gefahren | Ski a duel without touching a pole |
| SKICROSS_WIN | Cross-Champion | Cross champion | Ein Skicross-Turnier gewonnen | Win a ski cross cup |
| SKICROSS_PHOTO | Nase vorn | Nose ahead | Einen Lauf im Fotofinish als Erster beendet | Be first over the line in a photo finish |
| SPEEDSKATE_WIN | Eiskönig | Ice king | Ein Eisschnelllauf-Rennen gewonnen | Win a speed skating race |
| SPEEDSKATE_RHYTHM | Im Schritt | In stride | Neun von zehn Schritten im Takt (mindestens 20 Schritte) | Nine of ten pushes on the beat (at least 20 pushes) |
| SHORTTRACK_WIN | Pulkführer | Pack leader | Ein Shorttrack-Turnier gewonnen | Win a short track event |
| SHORTTRACK_CLEAN | Fairer Sieger | Fair winner | Einen Lauf ohne Strafe und Sturz gewonnen | Win a heat without a penalty or a fall |
| SHORTTRACK_COMEBACK | Aufholjagd | Comeback | Einen Lauf gewonnen, nachdem du Letzter warst | Win a heat after being last |
| AERIALS_WIN | Hoch hinaus | Sky high | Einen Aerials-Wettbewerb gewonnen | Win an aerials contest |
| AERIALS_STICK | Steht wie ein Baum | Stuck it | Eine Landung ohne Hand mit Richtersumme ab 24 | A landing without a hand and a judges' sum of 24 or more |
| AERIALS_TRIPLE | Dreifacher | Triple flip | Einen Dreifachsalto gestanden | Stand a triple somersault |
| MOGULS_WIN | Buckelkönig | Mogul master | Einen Buckelpisten-Wettbewerb gewonnen | Win a moguls contest |
| MOGULS_CLEAN | Wie auf Schienen | On rails | Einen Lauf ohne Sturz und ohne Patzer | A run without a fall or a stumble |
| MOGULS_AIRS | Luftakrobat | Air acrobat | Beide Sprünge eines Laufs gestanden | Stand both jumps of a run |
| SKIMO_WIN | Gipfelstürmer | Summit sprinter | Einen Skibergsteigen-Sprint gewonnen | Win a ski mountaineering sprint |
| SKIMO_CHANGE | Blitzwechsel | Quick change | Einen Wechsel perfekt gemeistert | Do a transition perfectly |
| SKIMO_CLEAN | Saubere Arbeit | Clean work | Alle Spitzkehren und Wechsel eines Laufs fehlerfrei | Every kick turn and transition of a run without a flaw |
| EISSTOCK_WIN | Stocksieger | Stock winner | Ein Eisstockspiel gewonnen | Win an Eisstock game |
| EISSTOCK_FULL | Volle Kehre | Full Kehre | Eine Kehre mit allen vier Stöcken näher an der Daube | A Kehre with all four stocks nearer the Daube |
| EISSTOCK_TEN | Dreimal Zehn | Three tens | Im Zielschießen dreimal zehn Punkte mit einem Stock | Three ten-point shots in the target shooting |
| XCSPRINT_WIN | Sprintkönig | Sprint king | Einen Langlauf-Sprint gewonnen | Win a cross-country sprint |
| XCSPRINT_FINAL | Im Finale | Into the final | Das Finale eines Langlauf-Sprints erreicht | Reach the final of a cross-country sprint |
| XCSPRINT_QUAL | Schnellster Prolog | Fastest prologue | Den Prolog eines Sprints als Schnellster beendet | Be the fastest of a sprint's prologue |
| BIGAIR_WIN | Himmelstürmer | Sky champion | Ein Big-Air-Finale gewonnen | Win a big air final |
| BIGAIR_STICK | Wie angeklebt | Glued to the snow | Einen Sprung mit fast perfekter Landung gestanden | Stand a jump with a near-perfect landing |
| BIGAIR_1080 | Dreimal rum | Three turns | Einen Dreifach-Dreher (1080) gestanden | Land a triple turn (1080) |
| HALFPIPE_WIN | Pipe-Meister | Pipe master | Ein Halfpipe-Finale gewonnen | Win a halfpipe final |
| HALFPIPE_ALLHITS | Alles gestanden | Every hit landed | Alle Tricks eines Halfpipe-Laufs gestanden | Land every hit of a halfpipe run |
| HALFPIPE_HIGH | Über die Kante | Over the lip | Einen Trick so hoch wie für die volle Amplitude | A hit as high as full amplitude needs |
| SBX_WIN | Brett vorn | Board first | Ein Snowboardcross-Finale gewonnen | Win a snowboard cross final |
| SBX_PHOTO | Um eine Brettlänge | By a board's length | Einen Snowboardcross-Lauf im Fotofinish als Erster beendet | Win a snowboard cross heat in a photo finish |
| SLOPESTYLE_WIN | Parkkönig | King of the park | Ein Slopestyle-Finale gewonnen | Win a slopestyle final |
| SLOPESTYLE_FULL | Volle Linie | Full line | Einen Slopestyle-Lauf auf der vollen Linie ohne Sturz gestanden | Ride a slopestyle run on the full line without a fall |
| FIGSKATE_CLEAN | Sauber gestanden | Clean skate | Ein Kurzprogramm oder eine Kür ohne Sturz, jeder Sprung sauber gelandet | Skate a short programme or a free skating with every jump landed clean |
| FIGSKATE_QUAD | Vierfach! | Quad! | Einen Vierfachsprung voll gedreht und sauber gelandet | Land a fully rotated quadruple jump clean |
| FIGSKATE_WIN | Gold auf dem Eis | Gold on the ice | Einen Eiskunstlauf-Wettbewerb gewonnen | Win a figure skating competition |
| TEAM_WIN | Mannschaftsgeist | Team spirit | Ein Team-Format gewonnen (Teamspringen, Skicross-Team, Teamverfolgung, Mixed-Staffel) | Win a team format (team jumping, ski cross team, team pursuit, mixed relay) |
| CAREER_GOAL | Zielstrebig | On target | Ein Sponsorenziel der Karriere erreicht | Reach a sponsor's goal in the career |
| CAREER_CUP | Gesamtweltcup-Sieger | Overall winner | In der Karriere einen Gesamtweltcup gewonnen | Win an overall World Cup in the career |
| CAREER_DUEL | Rivalenschreck | Rival tamer | Gegen einen Rivalen zehnmal vorn gelegen | Finish ahead of one rival ten times |
| PARTY_EVENING | Gastgeber | Host | Einen Winterabend bis zum Ende gespielt | Play a winter evening to its end |
| PARTY_FULL | Volles Haus | Full house | Einen Winterabend mit vier Spielern gespielt | Play a winter evening with four players |
| PARTY_JOKER | Joker gestochen | Joker trumps | Ein Ereignis mit dem Joker gewonnen | Win an event with the joker |

## Epic MetaHuman (Athleten)

Die Athletin und der Athlet sind MetaHumans (Epic Games, `docs/KOERPER.md`). Epic erlaubt seit Juni 2025 den Einsatz von
MetaHuman-Charakteren auch in anderen Engines und den Verkauf von Spielen damit; die Bedingungen (u. a. eine Umsatzgrenze von rund
einer Million US-Dollar, darüber gelten andere Konditionen) stehen in der MetaHuman-Lizenz und im Unreal-Engine-EULA. **Vor der
Veröffentlichung auf Steam den aktuellen Lizenztext lesen** und Epic Games in den Credits nennen.
