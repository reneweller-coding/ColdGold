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
rückt zur Seite). Gewertet wird nach jeder Kehre: Die Mannschaft mit dem Stock am nächsten an der Daube bekommt
**3 Punkte**, dazu **2 für jeden weiteren Stock**, der näher liegt als der beste des Gegners – höchstens 9. Gleich weit
liegende beste Stöcke geben keinem einen Punkt. Bei Punktgleichstand nach sechs Kehren entscheiden die gewonnenen
Kehren, sonst ist es unentschieden.

Gegen den Computer oder zu zweit (Mannschaft gegen Mannschaft an einem Gerät; wer dran ist, steht unten). Der **Moar**
(Mannschaftsführer) spielt als Erster an, läuft dann zum Zielfeld und hält, während seine Mannschaft wirft, hinter dem
Feld geduckt die Hand über die Linie; die anderen warten mit ihren Stöcken hinter der Abspielstelle und jubeln, wenn ihr
Stock die Bestlage holt. Taktisch geht es ums **Setzen** (an die Daube, daneben, als Vorlage davor), den **Schuss**
(einen gegnerischen Stock aus dem Feld räumen) und das **Verschieben der Daube** zu den eigenen Stöcken – der Computer
spielt alle drei, je nach Schwierigkeit genauer oder ungenauer.

Der Wurf ist ein **Pendelschwung**: Mit dem Stick die Linie wählen (ein gelbes Kreuz mit Nadel auf dem Eis, der Moar
zeigt dorthin), dann die Aktion **halten** – der Arm holt aus, der Stock steigt hinter dem Werfer hoch, erst schnell,
oben immer langsamer. **Loslassen** schwingt ihn nach vorn: Der Werfer macht den Ausfallschritt und setzt den Stock tief
übers Eis ab. **Je weiter hinten, desto härter**: Etwa zwei Drittel des Ausholens bringen den Stock zur Daube, ganz
oben ist der Schuss. Ein schmaler Bogen neben dem Werfer zeigt, wie weit der Stock schon oben ist (vorn das Feld, die
Daube als Strich, oben der Schuss). Gewischt wird nicht; der Stock gleitet von allein, und kleine Wellen und raue
Stellen im Natureis lenken ihn ein paar Zentimeter ab – immer an denselben Stellen der Bahn.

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

| | Tastatur (Standard) | Gamepad / Steam Deck (Standard) |
|---|---|---|
| Eisstock: Linie wählen | ←/→ oder A/D | linker Stick links/rechts (fein in der Mitte) |
| Eisstock: ausholen (halten), werfen (loslassen) | Leertaste halten / loslassen | A halten / loslassen (oder rechter Trigger) |
| Eisstock: Stock schneller laufen lassen, weiter | Leertaste halten / drücken | A halten / drücken |

| Bewerb | Charakter |
|---|---|
| Bergsee | Natureis auf dem zugefrorenen Bergsee in der Sonne, Klubhütte am Ufer, eine zweite Bahn daneben; das unruhigste Eis |
| Dorfweiher | nachts auf dem Dorfweiher: Lichterketten über der Bahn, Glühweinhütte, Häuser und Kirche mit erleuchteten Fenstern |
| Zielschießen | Ringe und Zielstock am Bergsee, Sonne und ziehende Wolken |

Ein Mannschaftsspiel dauert etwa sieben Minuten, ein Zielschießen allein etwa fünf. Die Statistik zählt Spiele, Siege
und Kehren mit 9 Punkten; als Rekord bleiben die meisten Stockpunkte eines Spiels pro Ort und der beste Wert im
Zielschießen (`record:eisstock:Bergsee:points`, `record:eisstock:Zielschiessen:points`).

Zum Anschauen: `--sport 19 --hill 0|1|2` (Bergsee, Dorfweiher, Zielschießen), mit `--demo` spielt der Computer, mit
`--closeup` bleibt die Kamera beim Wurf nah am Werfer und zeigt beim Zielen den Moar von nah.

Prüfungen (`eisstock`): die Wertung (3 + 2 je weiterem Stock bis 9, Gleichstand, ungültige Stöcke jenseits der Linie),
die Reihenfolge der Würfe, Stöße (Impuls erhalten, keine Energie dazu, die leichte Daube fliegt davon), ein Schuss räumt
einen Stock von der Daube, gesetzte Stöcke treffen auf glattem Eis ihr Ziel, die Wellen im Eis lenken nur wenig ab, zwei
ganze Computerspiele über sechs Kehren (jeder Stock geworfen, Punkte stimmen, kein Stock liegt im anderen, der beste
Computer schlägt den schwächsten), die Punkte des Zielschießens und die vier Durchgänge des Computers.

Leistung (Entwicklungsrechner, 1280 × 800, mittlere Bildzeit): Bergsee 2,4 / 2,3 / 1,4 ms, Dorfweiher 2,6 / 2,9 /
2,0 ms, Zielschießen 1,9 ms (hoch / mittel / niedrig).

---

*Hinweise für die Zusammenführung (nicht für die README):* Die Eisfläche der Bahn (`m_iceMesh`, dazu die Farbe
`m_paint`) liegt flach bei y = 0 und wird mit `SurfaceE::SHEET` gezeichnet (die uv-Werte liegen um 100 m versetzt,
damit der SHEET-Shader keine Curling-Markierungen malt). Die Spiegelungen des Renderers lassen sich in
`Eisstock::draw` (`src/EisstockScene.cpp`, Kommentar „the call site for the renderer's mirror reflections“) für diese
Ebene einschalten. Rekorde werden nicht in `m_recordLog` geschrieben, weil dessen Seite Zeiten zeigt.
