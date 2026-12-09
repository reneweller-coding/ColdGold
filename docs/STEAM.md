# Cold Gold auf Steam

Was im Spiel vorbereitet ist und was für die Veröffentlichung noch von außen kommen muss.

## Im Code vorbereitet

- `src/Steam.h/.cpp`: Start (`SteamAPI_Init`), Callbacks einmal pro Bild, Erfolge, Bestenlisten.
  Ohne Steamworks-SDK tun die Funktionen nichts – das Spiel läuft genauso, Erfolge bleiben in der Einstellungsdatei.
- Bauen mit Steam:
  `cmake --preset msvc -DCOLDGOLD_STEAM=ON -DSTEAMWORKS_SDK=C:/pfad/zum/steamworks_sdk/sdk`
  (Linux: `bash Deploy/build_linux.sh` mit denselben `-D`-Werten). Die `steam_api64.dll` bzw. `libsteam_api.so`
  wird neben das Programm kopiert.
- **Nicht geprüft:** der Steam-Zweig (`#ifdef COLDGOLD_STEAM`) ist mangels SDK noch nie kompiliert worden.
- Erfolge, die schon vor Steam (oder offline) erreicht wurden, werden beim Start nachgereicht.
- Bestenlisten werden beim ersten Eintrag selbst angelegt (`FindOrCreateLeaderboard`):
  - `hill:<Schanze>` – Weite in Zentimetern, absteigend
  - `downhill:<Piste #Version>`, `giant:…`, `bob:<Bahn #Version>`, `skeleton:…` – Zeit in Millisekunden, aufsteigend
  - `biathlon:<Ort>` – Zeit in Millisekunden, aufsteigend
  Die Version im Namen (`#2`) trennt Zeiten alter und neuer Streckenfassungen.

## Erfolge (API-Namen für Steamworks)

| API-Name | Deutsch | English |
|---|---|---|
| FIRST_JUMP | Abgehoben | Lift-off |
| K_POINT | Über den K-Punkt | Past the K point |
| HILL_SIZE | Hill Size | Hill size |
| FLYING_200 | Skiflieger | Ski flyer |
| PERFECT_JUMP | Lehrbuchsprung | Textbook jump |
| JUMP_WIN | Schanzensieg | Hill winner |
| TOUR_WIN | Tourneesieger | Tour winner |
| DOWNHILL_WIN | Abfahrtskönig | Downhill king |
| GIANT_WIN | Torjäger | Gate keeper |
| BOB_WIN | Eiskanal | Ice channel |
| SKELETON_WIN | Kopf voran | Head first |
| BIATHLON_WIN | Ausdauer | Stamina |
| BIATHLON_CLEAN | Null Fehler | Clean sheet |
| CURLING_WIN | Hammer | Hammer |
| GAMES_GOLD3 | Goldregen | Golden rain |
| GAMES_HERO | Medaillenspiegel | Top of the table |

Beschreibungen stehen in `src/Achievements.cpp`.

## Was noch fehlt (Steamworks-Partnerkonto nötig)

1. App-ID und SDK; zum lokalen Testen eine `steam_appid.txt` mit der App-ID neben das Programm.
2. Die 16 Erfolge in Steamworks anlegen (API-Namen wie oben) mit Symbolen (256 × 256, erreicht/nicht erreicht).
3. Steam Cloud (Auto-Cloud): `%APPDATA%/ColdGold/` unter Windows, `~/.config/coldgold/` unter Linux –
   `settings.ini` (Einstellungen, Rekorde, Erfolge) und `ghosts/*.ghost` (Geisterfahrten).
4. Depots für Windows und Linux (`dist/ColdGold-…-linux-x86_64.tar.gz`), Shop-Bilder aus `G:/Tools/Games/_SteamArt`.
5. Steam-Deck-Prüfung: Gamepad überall bedienbar, Vollbild beim ersten Start; die Bildzeiten auf dem Deck
   (`bash tools/bench.sh ./ColdGold`, Werte in der README) liegen auf „hoch“ bei 2,6–3,8 ms.
