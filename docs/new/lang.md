# README-Text "lang": Französisch, Italienisch, Norwegisch

Für den Lead: die Stellen im README, die sich ändern, und ein neuer Abschnitt.

## Einleitung (Zeile 3)

"… für Windows, Linux und das Steam Deck, auf Deutsch, Englisch, Französisch, Italienisch und Norwegisch, mit **23
Sportarten** …"

## Optionen (erster Satz)

Lautstärke, Sprache (Deutsch, English, Français, Italiano, Norsk), Grafik, …

## Neuer Abschnitt nach "Optionen": Sprachen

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

## Kommandozeile (Tabellenzeile)

| `--lang de\|en\|fr\|it\|no`, `--graphics N` | Sprache bzw. Grafikstufe (0–2) nur für diesen Lauf |

## Bildvergleich (Ergänzung)

`python tools/sweep.py render ORDNER --langs fr,it,no` zeichnet statt Deutsch und Englisch jede Menüseite und jede Sportart
(Start, Mitte, Ziel bei 1280 × 720) in den übersetzten Sprachen und sammelt fehlende Texte in `ORDNER/_lang_missing.tsv`.
