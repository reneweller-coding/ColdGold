"""Writes the commentary's subtitle texts: assets/voice/<language>/subtitles.txt, one line per voice part,
"<key><TAB><text>", the text the part is spoken from (tools/make_voices.py's inventory). The game joins the parts of a
call into one subtitle, the way it joins their sounds.

    set PYTHONNOUSERSITE=1
    G:\\Tools\\VoiceLab\\env-qwen\\python.exe tools\\make_subtitles.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_voices  # noqa: E402  (the inventory of every line)


def main():
    inventory = make_voices.inventory()
    for lang in make_voices.LANGS:
        path = os.path.join(make_voices.OUT, lang, "subtitles.txt")
        keys = sorted(key for (l, key) in inventory if l == lang)
        with open(path, "w", encoding="utf-8", newline="\n") as out:
            for key in keys:
                text = " ".join(inventory[(lang, key)][1].split())
                out.write("%s\t%s\n" % (key, text))
        print("%s: %d texts -> %s" % (lang, len(keys), path))


if __name__ == "__main__":
    main()
