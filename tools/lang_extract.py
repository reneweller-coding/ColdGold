#!/usr/bin/env python3
"""Cold Gold: the texts for the other languages (French, Italian, Norwegian).

Every shown text is written in the code as L( "deutsch", "english" ) (src/Lang.h). The other languages translate the
English: lang/<code>.tsv holds "english<TAB>translation" lines, and L() looks the English up there at run time (falling
back to English when a line is missing). This tool finds the texts in the code:

  * L( "...", "..." ) with string literals (adjacent literals and \\x escapes are joined and decoded),
  * the tables the code hands to L() by their fields: pairs of literals beside each other in a table or a call
    ( "Abendsonne", "evening sun" ), assignments to an English field ( m_nameEn = "First steps: biathlon" ) and
    arrays of English texts ( const char *En[] = { ... } ),

and writes lang/strings.tsv (english, german, group, where), then reports per language what is missing and which lines
are no longer used.

  python tools/lang_extract.py              (writes lang/strings.tsv, prints the report)
  python tools/lang_extract.py --missing fr (also lists the English texts fr.tsv lacks, menus and tutorials first)
  python tools/lang_extract.py --stale      (lists the lines of the language files no text uses any more)
  python tools/lang_extract.py --batch B.txt [--group menu] [--file Curling.cpp] [--limit 120]
                                            (numbers the texts one of the languages lacks: "N|english|german", into B.txt)
  lang/extra.tsv lists by hand the texts the code builds at run time (english, german, group, where; their numbers as
  "#": "# km · # gates · two runs" translates "1.35 km · 47 gates · two runs", see src/Lang.cpp).

  python tools/lang_extract.py --merge T.txt --batch B.txt
                                            (T.txt has "N|french|italian|norwegian" lines for B.txt's numbers; "=" keeps
                                             the English, e.g. for a name; "-" leaves that language out)

Every run rewrites the language files in the order of lang/strings.tsv, under a "# File.cpp" line for the file a text
is first found in; lines no text uses any more stay at the end. A translation gets the spaces its English has at its
ends (the code joins texts from pieces), and one whose placeholders ({action}, %d) differ from the English is reported.

The group says where a text is shown: "menu" (the menus, the options, the pause and result pages, the career and the
party evening), "tutorial" (the first steps), "sport" (the HUD and lines of a discipline) and "table" (venue notes and
other tables found by the pair rule). Menus and tutorials must be complete in every language (the core check counts).
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LANGS = ["fr", "it", "no"]

# Files whose texts are menus (the game's frame: titles, options, pause, results, career, party, input names).
MENU_FILES = re.compile(r"^(Game(?!Jump)\w*|Input|Ui|Career\w*|Party|Achievements|SportRegistry|MultiPlayer|Ceremony|"
                        r"KissCry|Highlights|Nations|GhostShare|Tutorial|Weather|Season|Daily)\.(cpp|h)$")
# Files that are a discipline's tutorial.
TUTORIAL_FILES = re.compile(r"^\w*Tutorial\.(cpp|h)$")
# Files without shown texts of their own.
SKIP_FILES = {"Lang.h", "Lang.cpp", "Sim.cpp", "Fuzz.cpp", "CoreCheck.cpp"}
# Files whose literal pairs are names, not German and English (the athletes' first and last names).
NO_PAIR_FILES = {"Athletes.cpp"}
# Calls whose literal pairs are tutorial steps.
TUTORIAL_CALLS = {"step"}


def decode_literal(body: str) -> bytes:
    """The bytes of a C string literal's body (between the quotes)."""
    out = bytearray()
    i = 0
    simple = {"n": 10, "t": 9, "r": 13, "0": 0, "\\": 92, '"': 34, "'": 39, "a": 7, "b": 8, "f": 12, "v": 11, "?": 63}
    while i < len(body):
        c = body[i]
        if c != "\\":
            out += c.encode("utf-8")
            i += 1
            continue
        n = body[i + 1]
        if n == "x":
            j = i + 2
            while j < len(body) and body[j] in "0123456789abcdefABCDEF":
                j += 1
            out.append(int(body[i + 2:j], 16) & 0xFF)
            i = j
        elif n in "01234567" and not (n == "0" and (i + 2 >= len(body) or body[i + 2] not in "01234567")):
            j = i + 1
            while j < len(body) and j < i + 4 and body[j] in "01234567":
                j += 1
            out.append(int(body[i + 1:j], 8) & 0xFF)
            i = j
        else:
            out.append(simple.get(n, ord(n)))
            i += 2
    return bytes(out)


def tokens(src: str):
    """The tokens of a C++ source: ('s', text, line) for joined string literals, ('i', name, line), ('p', char, line)."""
    out = []
    i, line, n = 0, 1, len(src)
    while i < n:
        c = src[i]
        if c == "\n":
            line += 1
            i += 1
        elif c in " \t\r\f\v":
            i += 1
        elif src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            j = n if j < 0 else j + 2
            line += src.count("\n", i, j)
            i = j
        elif c == '"' or (c in "uUL" and src.startswith('"', i + 1)) or src.startswith('u8"', i):
            if c != '"':
                i = src.index('"', i)
            j = i + 1
            while src[j] != '"':
                j += 2 if src[j] == "\\" else 1
            raw = decode_literal(src[i + 1:j])
            if out and out[-1][0] == "s" and out[-1][3]:
                # Adjacent literals join (only whitespace or comments between them).
                prev = out.pop()
                out.append(("s", prev[1] + raw, prev[2], True))
            else:
                out.append(("s", raw, line, True))
            i = j + 1
            continue
        elif c == "R" and src.startswith('R"', i):
            m = re.match(r'R"([^(]*)\(', src[i:])
            end = src.index(")" + m.group(1) + '"', i)
            line += src.count("\n", i, end)
            out.append(("s", src[i + len(m.group(0)):end].encode("utf-8"), line, True))
            i = end + len(m.group(1)) + 2
            continue
        elif c == "'":
            j = i + 1
            while src[j] != "'":
                j += 2 if src[j] == "\\" else 1
            out.append(("p", "'", line, False))
            i = j + 1
            continue
        elif c.isalnum() or c == "_":
            j = i
            while j < n and (src[j].isalnum() or src[j] == "_"):
                j += 1
            out.append(("i", src[i:j], line, False))
            i = j
            continue
        else:
            out.append(("p", c, line, False))
            i += 1
            continue
        # Whitespace and comments keep a literal open for the next one to join.
    return out


def text(b: bytes) -> str:
    return b.decode("utf-8", errors="replace")


def looks_like_text(de: str, en: str) -> bool:
    """A pair of literals beside each other is a German/English pair when it reads like words, not like keys or names."""
    if de == en or not en or not de:
        return False
    if not re.search(r"[a-z]", en) or re.fullmatch(r"[a-z0-9_.\-/]+", en) or re.fullmatch(r"[a-z0-9_.\-/]+", de):
        return False
    if re.fullmatch(r"[A-Z0-9_]+", de) or re.fullmatch(r"[A-Z0-9_]+", en):
        return False
    # A pair of words of which one has a space or an umlaut, or an English word of a few letters, a capital and a space.
    return " " in en or " " in de or any(ord(ch) > 127 for ch in de)


def scan(path: Path, found: dict):
    src = path.read_text(encoding="utf-8-sig", errors="replace")
    toks = tokens(src)
    name = path.name
    base_group = "tutorial" if TUTORIAL_FILES.match(name) else "menu" if MENU_FILES.match(name) else "sport"

    def add(de, en, line, group):
        en_t, de_t = text(en), text(de) if de is not None else ""
        if not en_t.strip():
            return
        e = found.setdefault(en_t, {"de": de_t, "groups": set(), "where": []})
        if not e["de"]:
            e["de"] = de_t
        e["groups"].add(group)
        if len(e["where"]) < 4:
            e["where"].append(f"{name}:{line}")

    used = set()
    # 1. L( "de", "en" )
    for k in range(len(toks) - 5):
        t = toks[k]
        if t[0] == "i" and t[1] == "L" and toks[k + 1][1] == "(" and toks[k + 2][0] == "s" and toks[k + 3][1] == "," \
                and toks[k + 4][0] == "s" and toks[k + 5][1] == ")":
            if k > 0 and toks[k - 1][0] == "p" and toks[k - 1][1] in (".", ">"):
                continue
            add(toks[k + 2][1], toks[k + 4][1], t[2], base_group)
            used.update((k + 2, k + 4))
    # 2. Assignments to an English field: m_xxxEn = "..." (the German from the field before it, when it is assigned so).
    last_de = {}
    for k in range(len(toks) - 2):
        t = toks[k]
        if t[0] == "i" and toks[k + 1][1] == "=" and toks[k + 2][0] == "s" and k + 2 not in used:
            field = t[1]
            if re.search(r"(En|_en|En_)$", field) or field == "m_en":
                stem = re.sub(r"(En|_en|En_)$", "", field)
                de = last_de.get(stem + "De", last_de.get(stem, last_de.get("m_de" if field == "m_en" else "", None)))
                add(de, toks[k + 2][1], toks[k + 2][2], base_group)
                used.add(k + 2)
            else:
                last_de[field] = toks[k + 2][1]
    # 2b. A choice of texts: const char *titleDe = a ? "..." : "...";  const char *titleEn = a ? "..." : "...";
    #     (the English ones paired with the German variable's in their order).
    def expr_literals(k):
        """The literals of the expression after "name =" at k, up to its ";"."""
        out, m, depth = [], k + 2, 0
        while m < len(toks) and not (depth == 0 and toks[m][1] == ";"):
            if toks[m][0] == "p" and toks[m][1] in "([{":
                depth += 1
            elif toks[m][0] == "p" and toks[m][1] in ")]}":
                depth -= 1
            elif toks[m][0] == "s":
                out.append(m)
            m += 1
        return out
    choices = {}
    for k in range(len(toks) - 2):
        t = toks[k]
        if t[0] == "i" and toks[k + 1][1] == "=" and toks[k + 2][0] != "s" and re.search(r"(De|En)$", t[1]):
            lits = expr_literals(k)
            if lits and toks[k - 1][1] == "*":
                choices[t[1]] = lits
    for name_en, lits_en in choices.items():
        if not name_en.endswith("En"):
            continue
        lits_de = choices.get(name_en[:-2] + "De", [])
        for i, m in enumerate(lits_en):
            if m in used:
                continue
            de = toks[lits_de[i]][1] if len(lits_de) == len(lits_en) else None
            add(de, toks[m][1], toks[m][2], base_group)
            used.add(m)
        used.update(lits_de)

    # 3. Arrays of English texts: ... En[] = { "a", "b" } / en[N] = { ... }
    for k in range(len(toks) - 3):
        t = toks[k]
        german = t[0] == "i" and re.search(r"(^de$|De$|_de$|DE$)", t[1])
        if t[0] == "i" and (german or re.search(r"(^en$|En$|_en$|EN$)", t[1])) and toks[k + 1][1] == "[":
            j = k + 2
            while j < len(toks) and toks[j][1] != "]":
                j += 1
            if j + 2 < len(toks) and toks[j + 1][1] == "=" and toks[j + 2][1] == "{":
                depth, m = 0, j + 2
                while m < len(toks):
                    if toks[m][1] == "{":
                        depth += 1
                    elif toks[m][1] == "}":
                        depth -= 1
                        if depth == 0:
                            break
                    elif toks[m][0] == "s" and m not in used:
                        # The German array's texts are the other half (not pairs of their own).
                        if not german:
                            add(None, toks[m][1], toks[m][2], base_group)
                        used.add(m)
                    m += 1
    # 4a. Parallel rows: { "de 1", "de 2", ... }, { "en 1", "en 2", ... } of the same length pair up item by item.
    def brace_run(start):
        """The literals of { "a", "b", ... } starting at the brace, and the index after its closing brace."""
        if toks[start][0] != "p" or toks[start][1] != "{":
            return None, start
        run, m = [], start + 1
        while m < len(toks) and toks[m][0] == "s":
            run.append(m)
            if toks[m + 1][0] == "p" and toks[m + 1][1] == ",":
                m += 2
            else:
                m += 1
                break
        if len(run) < 2 or toks[m][0] != "p" or toks[m][1] != "}":
            return None, start
        return run, m + 1
    for k in range(len(toks) - 4):
        first, after = brace_run(k)
        if not first or any(m in used for m in first):
            continue
        # Only a pair of rows on its own ({ ..., { de }, { en }, 10 }), not two rows of a list of rows.
        if k >= 2 and toks[k - 1][1] == "," and toks[k - 2][1] == "}":
            continue
        if after + 1 < len(toks) and toks[after][1] == ",":
            second, end = brace_run(after + 1)
            if end + 1 < len(toks) and toks[end][1] == "," and toks[end + 1][1] == "{":
                continue
            if second and len(second) == len(first) and not any(m in used for m in second):
                des = [text(toks[m][1]) for m in first]
                ens = [text(toks[m][1]) for m in second]
                score = sum(de_score(d) - en_score(d) for d in des) + sum(en_score(e) - de_score(e) for e in ens)
                if score > 0 and any(d != e for d, e in zip(des, ens)):
                    for a, b in zip(first, second):
                        add(toks[a][1], toks[b][1], toks[a][2], "table" if base_group == "sport" else base_group)
                    used.update(first + second)

    # 4b. Rows of a name table: { "key", "Name deutsch", "English name", ... } (the key a lowercase identifier).
    # 4c. Lists of two-text rows: { "Links", "Left" }, { "Pause", "Pause" }, ... when one row is a sure pair.
    # 4d. A row's German and English lines apart from each other, with the same numbers and the same "·" parts:
    #     { "Wolfsschlucht", "1,6 km · 16 Kurven · im Wald", ..., 0.122f, "1.6 km · 16 curves · in the forest" }.
    group_t = "table" if base_group == "sport" else base_group
    rows3 = []   # (open brace index, direct literal indices, the enclosing brace)
    stack = []
    for m, t in enumerate(toks):
        if t[0] == "p" and t[1] == "{":
            stack.append((m, [], stack[-1][0] if stack else None))
        elif t[0] == "p" and t[1] == "}" and stack:
            rows3.append(stack.pop())
        elif t[0] == "s" and stack:
            stack[-1][1].append(m)
    rows3.sort()
    rows = [(start, lits) for start, lits, _ in rows3]
    for start, lits in rows if name not in NO_PAIR_FILES else []:
        if len(lits) >= 3 and lits[1] == lits[0] + 2 and lits[2] == lits[1] + 2 and not any(m in used for m in lits[:3]):
            key, de, en = (text(toks[m][1]) for m in lits[:3])
            if re.fullmatch(r"[a-z0-9_]+", key) and de != en and re.search(r"[A-Z]", de[:1] + en[:1]) \
                    and not re.fullmatch(r"[a-z0-9_]+", en):
                add(toks[lits[1]][1], toks[lits[2]][1], toks[lits[1]][2], group_t)
                used.update(lits[1:3])
    # 4c: the rows of one table that each begin with two texts; when one of them is a sure pair, all are pairs.
    def sure(a, b):
        de, en = text(toks[a][1]), text(toks[b][1])
        return looks_like_text(de, en) and en_score(en) + de_score(de) - en_score(de) - de_score(en) > 0
    tables = {}
    for start, lits, parent in rows3:
        # Exactly two texts at the row's head (a third right behind them makes it a row of a name and its lines).
        if parent is not None and len(lits) >= 2 and lits[0] == start + 1 and lits[1] == start + 3 \
                and (len(lits) == 2 or lits[2] != start + 5) and name not in NO_PAIR_FILES:
            tables.setdefault(parent, []).append((lits[0], lits[1]))
    for parent, pairs in tables.items():
        if len(pairs) < 2 or not any(sure(a, b) for a, b in pairs):
            continue
        for a, b in pairs:
            if a in used or b in used:
                continue
            de, en = text(toks[a][1]), text(toks[b][1])
            if de == en and re.fullmatch(r"[A-Za-z\u00c0-\u024f][^_]*", de) or looks_like_text(de, en) or single_words(de, en):
                add(toks[a][1], toks[b][1], toks[a][2], group_t)
                used.update((a, b))

    # 4. Pairs of literals beside each other in a table or a call: { "Bermenbahn", "1,0 km ...", "1.0 km ..." } or
    #    step( "de", "en", "event", ... ). In a run of literals the pair that reads most like German then English is
    #    taken (names and keys beside them are left out), then the next one (a name and its line: two pairs).
    k = 0 if name not in NO_PAIR_FILES else len(toks)
    while k < len(toks):
        if toks[k][0] != "s":
            k += 1
            continue
        run = [k]
        while run[-1] + 2 < len(toks) and toks[run[-1] + 1][1] == "," and toks[run[-1] + 2][0] == "s":
            run.append(run[-1] + 2)
        k = run[-1] + 1
        taken = set()
        relaxed = False
        while True:
            best, best_score = None, -1 if relaxed else 0
            for a, b in zip(run, run[1:]):
                if a in used or b in used or a in taken or b in taken:
                    continue
                de, en = text(toks[a][1]), text(toks[b][1])
                # Once a row has a sure pair, a pair of single words beside it is one too ("Gastgeber", "Host").
                same_word = de == en and re.fullmatch(r"[A-Z][a-z]+", de)
                if not looks_like_text(de, en) and not (relaxed and (single_words(de, en) or same_word)):
                    continue
                score = en_score(en) + de_score(de) - en_score(de) - de_score(en)
                if score > best_score:
                    best, best_score = (a, b), score
            if best is None:
                if taken and not relaxed:
                    relaxed = True
                    continue
                break
            a, b = best
            taken.update(best)
            # The call the pair is in, for the tutorial steps.
            group = "table" if base_group == "sport" else base_group
            depth, m = 0, a - 1
            while m >= 0:
                if toks[m][0] == "p" and toks[m][1] in ")}":
                    depth += 1
                elif toks[m][0] == "p" and toks[m][1] in "({":
                    if depth == 0:
                        if toks[m][1] == "(" and m > 0 and toks[m - 1][0] == "i" and toks[m - 1][1] in TUTORIAL_CALLS:
                            group = "tutorial"
                        break
                    depth -= 1
                m -= 1
            add(toks[a][1], toks[b][1], toks[a][2], group)
        used.update(taken)

    for start, lits in rows:
        free = [m for m in lits if m not in used]
        for i, a in enumerate(free):
            for b in free[i + 1:]:
                if a in used or b in used:
                    continue
                de, en = text(toks[a][1]), text(toks[b][1])
                digits = re.findall(r"\d+", de)
                if de == en or not digits or digits != re.findall(r"\d+", en) or de.count("·") != en.count("·") \
                        or " " not in de or " " not in en:
                    continue
                german = de_score(de) > en_score(de) and en_score(en) > 0 and en_score(en) >= de_score(en)
                if ("·" in de or german) and de_score(de) - en_score(de) >= de_score(en) - en_score(en):
                    add(toks[a][1], toks[b][1], toks[a][2], group_t)
                    used.update((a, b))


EN_WORDS = set("""the a an and of in on at to with under over is are by for from his her its it you your this that
then than as when each every one two three four five six more less no not all big long fast steep wide narrow high
low turns turn jump jumps floodlights floodlight sun sunshine evening morning snow snowfall fog mist night race run
hill between above below through without into out up down after before first last just only here there sea forest
city valley classic light lights clear view rollers driving falling air thin huge short new old cold warm wet dry
course track slope gate gates time points place round start finish best record""".split())
DE_WORDS = set("""der die das und im in mit unter über am ist ein eine einen zum zur den dem des vor bei nach auf aus
für von bis durch ohne zwischen hohe hoch lang lange schnell steil steile breit schmal enge kurven kurve sprung
sprünge flutlicht sonne abendsonne abendlicht morgenrot nebel schneefall schneetreiben nacht rennen schanze wald
stadt tal meer klassiker licht sicht wellen große großen kleine neue alte kalt warm nass trocken piste bahn strecke
tor tore zeit punkte platz start ziel bestzeit rekord wie wenn jeder jede alle mehr weniger nicht kein keine noch
erst dann sehr viele""".split())


def single_words(de: str, en: str) -> bool:
    """Two different words that read like words (a capital or a letter first, no key or code)."""
    word = r"[A-Za-z\u00c0-\u024f][A-Za-z\u00c0-\u024f'!.\-]*"
    return de != en and bool(re.fullmatch(word, de)) and bool(re.fullmatch(word, en)) and not re.fullmatch(r"[A-Z0-9_]+", de) \
        and not re.fullmatch(r"[a-z0-9_]+", de) and not re.fullmatch(r"[a-z0-9_]+", en)


def en_score(s: str) -> int:
    words = re.findall(r"[A-Za-zÀ-ɏ']+", s)
    return sum(1 for w in words if w.lower() in EN_WORDS) + 2 * len(re.findall(r"\d\.\d", s))


def de_score(s: str) -> int:
    words = re.findall(r"[A-Za-zÀ-ɏ']+", s)
    score = sum(1 for w in words if w.lower() in DE_WORDS) + 2 * len(re.findall(r"\d,\d", s))
    score += 2 * sum(1 for ch in s if ch in "äöüÄÖÜß")
    # German writes its nouns with a capital, also within a line.
    score += sum(1 for i, w in enumerate(words) if i > 0 and w[0].isupper() and not words[i - 1].endswith("."))
    return score


def escape(s: str) -> str:
    return s.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")


def unescape(s: str) -> str:
    out, i = [], 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            out.append({"n": "\n", "t": "\t", "r": "\r", "\\": "\\"}.get(s[i + 1], s[i + 1]))
            i += 2
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


def read_lang(path: Path) -> dict:
    """english -> translation of a language file (comments and empty lines skipped)."""
    table = {}
    if not path.exists():
        return table
    for raw in path.read_text(encoding="utf-8").split("\n"):
        # A comment has no tab (a pattern's key may begin with "#": "# km · # gates").
        if "\t" not in raw:
            continue
        parts = raw.split("\t")
        if len(parts) >= 2:
            table[unescape(parts[0])] = unescape(parts[1])
    return table


GROUP_ORDER = ["menu", "tutorial", "sport", "table"]


def group_of(e) -> str:
    return next(g for g in GROUP_ORDER if g in e["groups"])


def placeholders(s: str):
    return sorted(re.findall(r"\{[A-Za-z_]+\}", s)) + re.findall(r"%[-+#0-9.*hlzL]*[diouxXeEfgGcsp%]|#", s)


def with_ends(en: str, shown: str) -> str:
    """The translation with the English's spaces at its ends."""
    if shown == "=" or not en.strip(" "):
        return shown
    lead = en[:len(en) - len(en.lstrip(" "))]
    trail = en[len(en.rstrip(" ")):]
    return lead + shown.strip(" ") + trail


def write_lang(code: str, table: dict, found: dict, order: list):
    names = {"fr": "French", "it": "Italian", "no": "Norwegian (bokmaal)"}
    out = [f"# Cold Gold: the {names[code]} texts. english<TAB>translation; \"=\" keeps the English (a name).",
           "# tools/lang_extract.py lists what is missing and rewrites this file in the code's order."]
    section = None
    for en in order:
        if en not in table:
            continue
        where = found[en]["where"][0].split(":")[0]
        if where != section:
            out.append(f"# {where}")
            section = where
        out.append(escape(en) + "\t" + escape(with_ends(en, table[en])))
    stale = [en for en in table if en not in found]
    if stale:
        out.append("# not in the code any more")
        out += [escape(en) + "\t" + escape(table[en]) for en in sorted(stale)]
    (ROOT / "lang" / f"{code}.tsv").write_text("\n".join(out) + "\n", encoding="utf-8", newline="\n")


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--missing", metavar="CODE", help="list the English texts this language lacks")
    ap.add_argument("--stale", action="store_true", help="list the language files' lines no text uses")
    ap.add_argument("--group", help="with --missing: only this group (menu, tutorial, sport, table)")
    ap.add_argument("--file", help="with --missing/--batch: only texts from this source file (e.g. Curling.cpp)")
    ap.add_argument("--batch", help="the numbered list of missing texts to write (or, with --merge, to read)")
    ap.add_argument("--limit", type=int, default=120, help="with --batch: at most this many texts")
    ap.add_argument("--merge", help="translations N|fr|it|no of the --batch list's numbers to add")
    args = ap.parse_args()

    found = {}
    # The texts the code builds at run time, by hand: lang/extra.tsv (english<TAB>german<TAB>group<TAB>where; the numbers
    # of a text as "#", see src/Lang.cpp).
    extra = ROOT / "lang" / "extra.tsv"
    if extra.exists():
        for raw in extra.read_text(encoding="utf-8").split("\n"):
            parts = raw.split("\t")
            if len(parts) >= 4:
                e = found.setdefault(unescape(parts[0]), {"de": unescape(parts[1]), "groups": set(), "where": []})
                e["groups"].add(parts[2])
                e["where"].append(parts[3])
    for path in sorted((ROOT / "src").glob("*.cpp")) + sorted((ROOT / "src").glob("*.h")):
        # The checks' messages are not shown; the language code itself has no texts.
        if path.name in SKIP_FILES or path.name.endswith("Check.cpp"):
            continue
        scan(path, found)

    lines = ["# Cold Gold's texts (tools/lang_extract.py writes this file; do not edit). english<TAB>german<TAB>group<TAB>where"]
    for en in sorted(found, key=lambda s: (GROUP_ORDER.index(group_of(found[s])), s.lower(), s)):
        e = found[en]
        lines.append("\t".join([escape(en), escape(e["de"]), group_of(e), " ".join(e["where"])]))
    (ROOT / "lang").mkdir(exist_ok=True)
    (ROOT / "lang" / "strings.tsv").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")

    order = sorted(found, key=lambda s: (GROUP_ORDER.index(group_of(found[s])), found[s]["where"][0].split(":")[0],
                                         int((found[s]["where"][0].split(":") + ["0"])[1]), s))
    tables = {code: read_lang(ROOT / "lang" / f"{code}.tsv") for code in LANGS}
    problems = 0
    if args.merge:
        batch = {}
        for raw in Path(args.batch).read_text(encoding="utf-8").split("\n"):
            if raw.strip():
                n, en = raw.split("|")[:2]
                batch[n.strip()] = unescape(en)
        for raw in Path(args.merge).read_text(encoding="utf-8").split("\n"):
            if not raw.strip() or raw.startswith("#"):
                continue
            parts = raw.split("|")
            if len(parts) != 1 + len(LANGS) or parts[0].strip() not in batch:
                print("  bad line: " + raw)
                problems += 1
                continue
            en = batch[parts[0].strip()]
            for code, shown in zip(LANGS, parts[1:]):
                shown = unescape(shown.strip())
                if shown == "-" or not shown:
                    continue
                if shown != "=" and placeholders(shown) != placeholders(en):
                    print(f"  {code} placeholders differ: {en!r} -> {shown!r}")
                    problems += 1
                tables[code][en] = with_ends(en, shown)
    for code in LANGS:
        if tables[code] or (ROOT / "lang" / f"{code}.tsv").exists():
            write_lang(code, tables[code], found, order)

    counts = {g: sum(1 for e in found.values() if group_of(e) == g) for g in GROUP_ORDER}
    print(f"{len(found)} texts: " + ", ".join(f"{counts[g]} {g}" for g in GROUP_ORDER) + " -> lang/strings.tsv")
    for code in LANGS:
        table = tables[code]
        have = {g: sum(1 for en, e in found.items() if group_of(e) == g and en in table) for g in GROUP_ORDER}
        stale = [en for en in table if en not in found]
        total = sum(have.values())
        print(f"  {code}: {total}/{len(found)} ({100.0 * total / max(len(found), 1):.1f} %) - " +
              ", ".join(f"{g} {have[g]}/{counts[g]}" for g in GROUP_ORDER) + f"; {len(stale)} unused lines")
        if args.stale and stale:
            for en in stale:
                print("    unused: " + escape(en))
    if args.batch and not args.merge:
        lines = []
        for en in order:
            e = found[en]
            if all(en in tables[c] for c in LANGS) or (args.group and group_of(e) != args.group):
                continue
            if args.file and not any(w.startswith(args.file + ":") for w in e["where"]):
                continue
            lines.append(f"{len(lines) + 1}|{escape(en)}|{escape(e['de'])}")
            if len(lines) >= args.limit:
                break
        Path(args.batch).write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("\n".join(lines))
    if args.missing:
        table = read_lang(ROOT / "lang" / f"{args.missing}.tsv")
        for en in sorted(found, key=lambda s: (GROUP_ORDER.index(group_of(found[s])), found[s]["where"][0])):
            e = found[en]
            if en in table or (args.group and group_of(e) != args.group):
                continue
            if args.file and not any(w.startswith(args.file + ":") for w in e["where"]):
                continue
            print(f"{escape(en)}\t{escape(e['de'])}\t{group_of(e)}\t{' '.join(e['where'])}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
