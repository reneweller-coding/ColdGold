# Bewegungsbibliothek 3 (`anim_library3.glb`)

35 Bewegungen für das Quaternius-Skelett, das Cold Gold, Dark Concordance 1–3 und Evergreen Open benutzen: Jubel,
Winken, Klatschen, Stolpern, Stürze und Aufstehen, Enttäuschung und Zuschauer, die warten. Die Datei hat dasselbe
Skelett und dieselbe `A_TPose` wie `anim_library2.glb`; die Spiele setzen sie wie die beiden anderen Bibliotheken mit
`SkinModel::addClips()` nach Knochennamen auf ihre Körper. **Noch in keiner Sportart eingebaut.** Ansehen am Springer:

    ColdGold.exe --pose 9 --clip Cheer_ArmsUp [--angle 160] [--clip-at 1.5]

(`--clip-file` wählt eine andere Bibliothek; mit `--shot-every S` zeigt jedes Bild den Clip genau S Sekunden weiter.)

## Die Clips

Schleifen enden auf `_Loop` (letztes Bild = erstes). Die Zeit ist die Länge in Sekunden (30 Schlüsselbilder je Sekunde).

| Clip | s | Quelle | Herkunft |
|---|---|---|---|
| `Cheer_ArmsUp` | 4,5 | Kimodo | Arme im V hoch, jubeln, langsam senken |
| `Cheer_JumpJoy` | 4,0 | Kimodo | zweimal vor Freude in die Luft, Arme oben |
| `Cheer_FistPump` | 3,5 | Kimodo | rechte Faust mehrmals hoch (rechte Hand als Faust) |
| `Cheer_FistsSky` | 4,0 | Kimodo | beide Fäuste zum Himmel, Kopf zurück (Fäuste) |
| `Clap_Loop` | 2,2 | Kimodo | klatschen vor der Brust |
| `Wave_Crowd` | 4,0 | Kimodo | mit der rechten Hand hoch ins Publikum winken |
| `Wave_BothArms` | 4,0 | Kimodo | mit beiden Armen über dem Kopf winken |
| `Wave_Hello` | 2,4 | CMU 141_16 | kurzes Hallo-Winken, rechte Hand (die Person steht x-beinig, wie in der Aufnahme) |
| `Wave_LeftHand` | 5,4 | CMU 143_25 | Winken mit der linken Hand |
| `Shrug` | 3,0 | Kimodo | Schulterzucken, Handflächen offen |
| `Shrug_Small` | 2,2 | CMU 141_21 | kleines Schulterzucken |
| `Sad_HeadDown` | 4,0 | Kimodo | enttäuscht, den Kopf hängen lassen (die Arme hängen; „Hände in die Hüften“ hat Kimodo übergangen) |
| `Sad_HeadShake` | 4,0 | Kimodo | langsam den Kopf schütteln, Schultern fallen |
| `Stumble_Catch` | 4,0 | Kimodo | gehen, stolpern, ein paar schnelle Schritte, gefangen |
| `Stumble_Fall_GetUp` | 6,0 | Kimodo | stolpern, auf Knie und Hände fallen, abrollen, aufstehen |
| `Fall_Forward` | 3,7 | CMU 90_16 | nach vorn aufs Gesicht fallen, liegen bleiben |
| `Fall_Backward` | 2,8 | CMU 90_18 | Boden weggezogen, rückwärts hinfallen |
| `Fall_Slip` | 3,4 | CMU 90_17 | ausrutschen (Bananenschale), auf dem Rücken |
| `GetUp_Kneel` | 4,0 | Kimodo | von Händen und Knien aufstehen |
| `GetUp_Back` | 5,0 | Kimodo | aus der Rückenlage aufsetzen und aufstehen |
| `GetUp_Back_Mocap` | 6,7 | CMU 140_09 | aus der Rückenlage aufstehen |
| `GetUp_Front` | 6,9 | CMU 140_01 | aus der Bauchlage aufstehen |
| `GetUp_Side` | 8,5 | CMU 140_03 | aus der Seitenlage aufstehen |
| `Idle_Weight_Loop` | 3,9 | Kimodo | warten, Gewicht von Fuß zu Fuß |
| `Idle_Cold_Loop` | 3,4 | Kimodo | in der Kälte die Hände reiben |
| `Idle_ArmsCrossed_Loop` | 6,1 | Kimodo | mit verschränkten Armen zuschauen |
| `Idle_LookAround_Loop` | 7,0 | Kimodo | zuschauen, sich langsam umsehen |
| `Idle_Neutral_Loop` | 6,1 | 100STYLE Neutral | ruhig stehen |
| `Idle_Elated_Loop` | 3,9 | 100STYLE Elated | beschwingt, wippend |
| `Idle_Depressed_Loop` | 5,2 | 100STYLE Depressed | niedergeschlagen |
| `Idle_Proud_Loop` | 3,8 | 100STYLE Proud | stolz, Brust raus |
| `Idle_Akimbo_Loop` | 6,3 | 100STYLE Akimbo | Hände in den Hüften (Trainer) |
| `Idle_ArmsFolded_Loop` | 6,4 | 100STYLE ArmsFolded | Arme verschränkt |
| `Idle_HandsInPockets_Loop` | 6,1 | 100STYLE HandsInPockets | Hände in den Taschen |
| `Idle_Old_Loop` | 6,7 | 100STYLE Old | älterer Zuschauer |

Die Kimodo-Clips sind je eine von drei Varianten, die beste nach den Kontaktbögen; die englischen Prompts stehen in
`tools/kimodo_prompts.json` und in jeder Animation der GLB-Datei (`extras`). Bei den CMU-Aufstehern endet die Person
leicht gebückt mit breiten Beinen, wie im Original: zum Weiterspielen in einen Idle überblenden.

## Quellen und Lizenzen

- **Kimodo (18 Clips: Cheer_*, Clap_Loop, Wave_Crowd, Wave_BothArms, Shrug, Sad_*, Stumble_*, GetUp_Kneel, GetUp_Back,
  Idle_Weight/Cold/ArmsCrossed/LookAround):** **KI-generiert** mit NVIDIA Kimodo (Modell Kimodo-SOMA-RP-v1.2, NVIDIA
  Open Model License; Code Apache-2.0; als Text-Encoder Llama-3-8B-Instruct, Meta Llama 3 Community License), lokal
  erzeugt am 19.12.2026, von Hand ausgewählt und nachbearbeitet. **Auf Steam in der Inhaltsumfrage als KI-generierter
  Inhalt anzugeben**, z. B.: „Einige Animationen (Jubel, Winken, Stolpern und Aufstehen, wartende Zuschauer) wurden
  mit einem lokal laufenden Text-zu-Bewegung-Modell erzeugt und von Hand ausgewählt.“ Das Spiel enthält weder Kimodo
  noch Llama, nur die erzeugten Bewegungen.
- **CMU Motion Capture Database (9 Clips: Wave_Hello, Wave_LeftHand, Shrug_Small, Fall_*, GetUp_Back_Mocap,
  GetUp_Front, GetUp_Side):** frei für jeden Zweck, BVH-Fassung von Bruce Hahne (cgspeed). Dank erwünscht: „The data
  used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF
  EIA-0196217.“ Die Rohdaten nicht als Daten weiterverkaufen.
- **100STYLE (8 Clips: Idle_Neutral … Idle_Old):** **CC BY 4.0, Nennung Pflicht:** I. Mason, S. Starke, T. Komura,
  „Real-Time Style Modelling of Human Locomotion via Feature-Wise Transformations and Local Motion Phases“ (2022),
  Datensatz 100STYLE (Zenodo 8127870), lizenziert unter CC BY 4.0; verändert: auf das Quaternius-Skelett übertragen,
  geschnitten, zu Schleifen gemacht. Diese Nennung gehört in die Credits, sobald die Clips im Spiel sind.

Die Rohdaten liegen außerhalb des Spiels in `G:\Tools\Motion` (siehe dessen `README.md`).

## Werkzeuge

| Werkzeug | Zweck |
|---|---|
| `tools/retarget_bvh.py` | BVH (Kimodo-SOMA mit Standard-T-Pose, CMU in der MotionBuilder-Fassung, 100STYLE) → Quaternius. Jeder Knochen übernimmt die Drehung seines Quellknochens in der Welt weg von einer Referenzpose (die Ruhepose der Quelle, jeder Knochen auf die Richtung der Quaternius-T-Pose geschwenkt, die Verdrehung gegen eine Weltachse gehalten); die Hüfte bewegt sich wie die der Quelle, nach Beinlänge skaliert, zu Beginn nach +z blickend. Danach die Füße: Bodenkontakte der Quelle (Fuß tief und langsam) werden gefunden, die Sohlen auf y = 0 gesetzt, stehende Füße festgehalten (kein Rutschen), keine Sohle unter dem Boden, Beine per Zwei-Knochen-IK (Knie immer nach vorn), die Hüfte sinkt, wo ein Bein zu kurz ist; liegend bleibt der Rumpf eine halbe Körperdicke über dem Boden. Der Boden folgt Bild für Bild der tieferen stehenden Sohle (die Quelle ist sich über ihren Boden nicht immer einig), gehaltene Füße bleiben höchstens 3 cm von dem der Quelle entfernt (ein echtes Drehen auf dem Fuß bleibt). Schleifen: das ähnlichste Posenpaar im Bereich, das Ende in den Anfang geblendet. Finger: Kimodos eigene, sonst eine Hand aus `anim_library2.glb` (`relaxed`, `half`, `fist`, auch je Seite). Schreibt die GLB mit Herkunft und Lizenz je Clip. Mit `python -I` starten (die BVH-Dateien sind fremde Daten). |
| `tools/anim_library3.json` | die Liste der Clips: Quelle, Ausschnitt, Schleife, Hände, Blickrichtung |
| `tools/kimodo_prompts.json`, `tools/kimodo_batch.py`, `tools/kimodo_clips.sh` | die Kimodo-Prompts; erzeugt alle in einem Lauf (Modell einmal geladen, drei Varianten je Prompt) nach `G:\Tools\Motion\generated\coldgold`, immer über die GPU-Karte |
| `tools/clip_sheets.py` | Kontaktbögen am Springer des Spiels: je Clip ein Bild mit acht Momenten von vorn (160°) und von der Seite (75°), verstecktes Fenster, eigenes APPDATA |

Neu bauen:

    python G:\Tools\Games\gpu_card.py run --label "Kimodo: Cold Gold" -- wsl -e bash -c 'bash /mnt/g/Tools/Games/SkiJump/tools/kimodo_clips.sh'
    python -I tools/retarget_bvh.py build tools/anim_library3.json assets/models/quaternius/anim_library3.glb --report work/anim3.json
    python tools/clip_sheets.py G:\Tools\Motion\sheets\anim_library3 [--only Name,Name] [--female]

`build` gibt je Clip Prüfwerte aus (`--report` als JSON). In der jetzigen Datei bei allen 35: keine Sohle unter dem
Boden, kein Knie nach hinten, kein überstrecktes Ellbogengelenk, die Hüfte höchstens 3 cm abgesenkt, Schleifennähte
≤ 2 mm, der Rumpf liegend ≥ 7,6 cm über dem Boden; stehende Füße rutschen nicht (0 mm in allen Steh-Clips; beim
Aufstehen schleifen Füße bis 32 cm über den Boden, wie in der Quelle) und schweben nicht (≤ 3 mm, nur `Shrug_Small`
1,8 cm: dort sind sich die beiden Füße der CMU-Aufnahme über den Boden uneins). Die Kontaktbögen liegen in `G:\Tools\Motion\sheets\anim_library3` (drei auch am Körper der Athletin,
`*.female.png`).

## Wo sie passen könnten (noch nicht eingebaut)

- **Gefühle im Ziel (`Cheer.h`):** ARMS_UP → `Cheer_ArmsUp`, FIST_PUMP → `Cheer_FistPump`, SKY → `Cheer_FistsSky`,
  CLAP → `Clap_Loop`, WAVE → `Wave_Crowd`/`Wave_Hello`/`Wave_LeftHand`, HEAD_DOWN → `Sad_HeadDown`, HELMET_SAD →
  `Sad_HeadShake`, SHRUG → `Shrug`/`Shrug_Small`. Auf Ski, Brett oder Kufen nur der Oberkörper mit
  `SkinModel::layer()` über die Beine der Sportart (wie Cheer es heute hält); HOP → `Cheer_JumpJoy` nur ohne
  Sportgerät (Siegerehrung, Kiss & Cry).
- **Siegerehrung (`Ceremony`):** beim Aufruf `Wave_Crowd`/`Wave_BothArms`, der Sieger `Cheer_FistsSky` oder
  `Cheer_JumpJoy`, die anderen `Clap_Loop`, wartend auf dem Podest `Idle_Proud_Loop`; Einzug bei der Eröffnung:
  `Wave_Crowd` als Oberkörper über `Walk_Loop`.
- **Fans in der ersten Reihe (`CrowdKit.cpp`, die Liste der Idle-Clips):** `Idle_Cold_Loop`,
  `Idle_HandsInPockets_Loop`, `Idle_LookAround_Loop`, `Idle_ArmsCrossed_Loop`, `Idle_Old_Loop`, nach einem guten Lauf
  `Clap_Loop`, `Wave_BothArms`, `Idle_Elated_Loop`.
- **Leben am Rand (`Sideline.h`):** Trainer `Clap_Loop`, `Cheer_ArmsUp` bei einem guten Lauf, `Idle_Akimbo_Loop` und
  `Idle_ArmsFolded_Loop` beim Warten; Kampfrichter und Helfer `Idle_Cold_Loop`, `Idle_HandsInPockets_Loop`.
- **Stürze (`Tumble.h`):** das Aufstehen auf ebenem Boden aus `GetUp_Back`, `GetUp_Front`, `GetUp_Side` oder
  `GetUp_Kneel` (die Ski mit `carry()` an den Füßen oder vorher abgeschnallt), die Geste „alles gut“ aus `Wave_Hello`;
  `Stumble_Catch` für einen Beinahe-Sturz zu Fuß (Curling, Eisstock), `Fall_Slip` für Ausrutscher auf dem Eis.
- **Eisstock und Eiskunstlauf:** Zuschauer und Trainer statt `Idle_FoldArms_Loop` (`EisstockPeople.cpp`,
  `FigSkate.cpp`) auch `Idle_ArmsFolded_Loop`, `Idle_Akimbo_Loop`, `Idle_Cold_Loop`.

Laden wie die anderen Bibliotheken in `Figure::load()`, nur die gebrauchten Clips mit Namen (dann liegen sie nach dem
ersten Start im Festplatten-Cache). Dieselbe Datei passt ohne Änderung in Dark Concordance 1–3 und Evergreen Open.
