# Die Körper der Athleten (`assets/models/athletes`)

Die Athletin und der Athlet sind **MetaHumans** (Epic Games, MetaHuman Creator in Unreal Engine 5.8): ein Mann
(Voreinstellung „Orlando“) und eine Frau (Voreinstellung „Celeste“), schlank, nackt gebaut (der Anzug kommt vom Shader).
Aus den Dateien der Engine wird mit `tools/make_athlete_mh.py` (Blender, nur CPU) je ein GLB mit dem Skelett der
Bewegungsbibliotheken (Quaternius-Knochennamen), so dass alle Clips (`anim_library*.glb`) und alle Haltungen der Sportarten
auf ihnen laufen. Ohne diese Dateien (oder mit `COLDGOLD_BODY=quaternius`) nimmt `Figure::load()` die Grundkörper von
Quaternius, mit denen das Spiel gebaut wurde.

Was in der Datei steckt:

- **Ein Netz „body“** (rund 23 000 Dreiecke): der Körper (LOD 1 des MetaHuman, ganz: sein Hals reicht unter den des Kopfes), der
  Kopf (LOD 1, nur die Haut), ein Stiefel als Hülle um alles unter 16 cm (11 mm nach außen), alles mit **einer** Textur (2048 × 1024: links
  die Farbe des Kopfes, rechts die des Körpers, je 1024 Pixel). Der Anzug-Shader (`Shaders.h`, Modus 4) malt den Körper nach
  der Lage jedes Punktes (Kopf und Hals behalten die Haut der Textur, der Rest wird Anzug, Handschuh und Stiefel), also
  braucht das Netz weder Anzug noch Handschuhe.
- **Zwei Augäpfel „eyes“** (eine UV-Kugel je Auge am Platz des MetaHuman-Auges, die Iris nach vorn, selbst gemalte Textur)
  und **Brauen „brows“** (die Haut der Brauenregion 0,7 mm nach außen, mit einer Textur im Umriss der Braue; die MetaHuman-Brauen
  sind Haar-Assets und nicht im Netz). `Face.cpp` dreht die Augen, lässt sie blinzeln und färbt die Brauen.
- **53 Knochen** (die 65 der Bibliotheken ohne die Endknochen): jede Gewichtsgruppe des MetaHuman (341 am Körper, 874 am Kopf mit
  den Gesichtsgelenken, Zwillings- und Korrekturknochen) ist zum nächsten Knochen darüber gelegt (ein Gesichtsgelenk zum Kopf,
  `spine_05` zu `spine_03`, `neck_02` zu `neck_01`). Das Gesicht bewegt sich also nicht, der Kopf dreht sich als Ganzes.
- **Knie, die sich beugen:** die Gewichte um jedes Knie neu, nach dem Abstand vom Gelenk entlang des Oberschenkels (der Übergang
  10 cm lang, seine Mitte 1,5 cm über dem Gelenk, wie bei den Quaternius-Körpern). Die eigenen Gewichte des MetaHuman blenden über
  18 cm, für seine Korrekturknochen am Knie, die das Spiel nicht hat: ohne sie knickte ein gebeugtes Knie ein, und die Kniescheibe
  rutschte aufs Schienbein.
- **Das Becken-Gelenk** wie bei den Quaternius-Körpern knapp unter den Hüftgelenken (Mann 2,2 cm, Frau 1,2 cm; beim MetaHuman
  liegt es 1 cm darüber): die Sportarten stellen das Becken auf eine Höhe über dem Schnee, die Hüften kommen so dorthin, wo
  die Haltungen sie brauchen.
- **Die T-Pose** der Bibliotheken als Ruhepose, genau so, wie sie dort steht (nicht an der eigenen Haltung des MetaHuman
  gemessen, der den Kopf hinter dem Becken trägt: sonst steht der Körper gekippt, und jede Bewegung mit ihm); nur die Füße
  behalten ihre Stellung, flach auf der Sohle. Jeder Knochen ist auf die Richtung der Bibliothek geschwenkt, die Handflächen
  nach unten; als Clip „A_TPose“ in der Datei, von ihr überträgt `SkinModel` alle Clips.
- **Die Maße der Quaternius-Körper**, auf die Haltungen, Helme, Mützen und der Shader abgestimmt sind: Scheitel 1,81 m (Frau 1,77),
  Knöchel 8,6 cm (Frau 7,1 cm) über der Sohle, die Sohle 9,5 cm (Frau 7,9 cm) unter dem Knöchel (die Stiefel werden dort
  abgeflacht: dunkel gemalt, sieht man es nicht), der Kopfdrehpunkt 21 cm unter dem Scheitel. Nur die Knie liegen tiefer
  (51,5 cm, Frau 48,7 cm, statt 54 cm): `SkinModel` merkt sich die Kniehöhe jedes Körpers, und der Anzug-Shader legt seinen
  Kniestreifen dorthin (`kneeY`).

Neu bauen (die Dateien von Epic bleiben außerhalb des Repositorys in `G:\Tools\MetaHuman`):

1. Unreal Engine 5.8 mit dem Plugin „MetaHuman Creator“ (Beta), ein leeres Blueprint-Projekt (`G:\Tools\MetaHuman\CGAthlet`); der
   Editor muss bei Epic angemeldet sein (Auto-Rigging und Texturen kommen aus Epics Cloud).
2. Im Content Browser *Hinzufügen → MetaHuman → MetaHuman-Charakter*, Voreinstellung wählen, **das Standard-Outfit entfernen**
   (sonst fehlen im Netz der Oberkörper und die Oberschenkel), *Gesamtes Rig erstellen*, *Texturquellen herunterladen*,
   Reiter *Zusammensetzen*: „UE Optimized“, Qualität High, Name (z. B. `Athlet_EU`), *Zusammensetzen* (braucht rund 10 GB
   freien Arbeitsspeicher), *Alles speichern*.
3. `tools/export_metahuman.py` kopieren, `NAME` setzen und in der Konsole des Editors mit `py "…"` ausführen.
4. `tools/make_athlete_mh.py` in Blender (siehe dessen Kopf).

Lizenz: MetaHuman-Charaktere dürfen seit Juni 2025 auch in anderen Engines eingesetzt werden (Epic, MetaHuman-Lizenz; die
Umsatzgrenze von rund einer Million US-Dollar und die Bedingungen vor einem Verkauf im Lizenztext nachlesen). Die Credits nennen
Epic Games.
