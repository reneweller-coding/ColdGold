"""Listens to the spoken lines (tools/make_voices.py's takes in work/voice) with Whisper and compares what it hears with
the text: a take that rambles, swallows a word, says another number or speaks another language shows up, and its key
goes to work/voice/redo_<language>.txt, ready for `make_voices.py --redo`. Taken from Dark Concordance's
tools/check_voices.py.

    G:\\Tools\\Text2Video\\venv\\Scripts\\python.exe tools\\check_voices.py [--lang de] [--below 0.75] [--only KEY ...]

Whisper writes numbers as digits, the texts spell them out: the digits it hears are spelled out the same way
(make_voices.german / english) before the letters are compared, so "138" heard for "hundertachtunddreissig" counts,
"183" does not. Needs faster-whisper (Text2Video's venv has it, the model large-v3-turbo in the Hugging Face cache)
and CUDA 12's cuBLAS and cuDNN 9 (miniforge's nvidia packages). One GPU user at a time: through tools/gpu_queue.py.
"""
import argparse
import difflib
import os
import re
import sys
import unicodedata

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_voices  # noqa: E402  (the lines, their texts, the number words)

NVIDIA = r"G:\Tools\miniforge3\Lib\site-packages\nvidia"


def letters(text, lang):
    """Lower case letters only, every number spelled out, umlauts kept."""
    text = unicodedata.normalize("NFKC", text).lower().replace("\u00df", "ss")
    text = re.sub(r"(?<=\d)[.,](?=\d)", " komma " if lang == "de" else " point ", text)
    spell = make_voices.german if lang == "de" else make_voices.english
    if lang == "en":   # ordinals as Whisper writes them: "21st place"
        text = re.sub(r"(\d+)(st|nd|rd|th)\b", lambda m: " " + make_voices.english_ordinal(int(m.group(1))) + " "
                      if 1 <= int(m.group(1)) <= 39 else m.group(0), text)
    text = re.sub(r"\d+", lambda m: " " + spell(int(m.group(0))) + " " if int(m.group(0)) < 1000 else m.group(0), text)
    text = text.replace("\u00df", "ss").replace(" and ", " ")
    return re.sub(r"[^a-z\u00e4\u00f6\u00fc]+", "", text)


def likeness(text, heard, lang):
    want, got = letters(text, lang), letters(heard, lang)
    if not want:
        return 1.0
    return difflib.SequenceMatcher(None, want, got, autojunk=False).ratio()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lang", nargs="*", default=list(make_voices.LANGS))
    ap.add_argument("--below", type=float, default=0.75, help="a take whose likeness to its text is lower is redone")
    ap.add_argument("--only", nargs="*", default=[], help="only these keys (the redo lists stay)")
    a = ap.parse_args()
    os.environ.setdefault("HF_HUB_OFFLINE", "1")   # the model is in the cache; asking the hub hangs without a network
    from faster_whisper import WhisperModel
    make_voices.below_normal()
    for sub in ("cublas", "cudnn"):   # its CTranslate2 is built for CUDA 12; the system has CUDA 13 only
        lib = os.path.join(NVIDIA, sub, "bin")
        if os.path.isdir(lib):
            os.add_dll_directory(lib)
            os.environ["PATH"] = lib + os.pathsep + os.environ["PATH"]
    model = WhisperModel("large-v3-turbo", device="cuda", compute_type="int8_float16")
    jobs = make_voices.inventory()
    for lang in a.lang:
        bad, n = [], 0
        for (l, key), (who, text) in sorted(jobs.items()):
            raw = os.path.join(make_voices.WORK, l, key + ".wav")
            if l != lang or not os.path.exists(raw) or (a.only and key not in a.only):
                continue
            segments, _ = model.transcribe(raw, language=lang, beam_size=1, vad_filter=False,
                                           condition_on_previous_text=False, without_timestamps=True)
            heard = " ".join(s.text.strip() for s in segments)
            like = likeness(text, heard, lang)
            if re.fullmatch(r"n\d+|place_\d+", key) and letters(text, lang) != letters(heard, lang):
                like = min(like, 0.5)   # a number is right or wrong: "hundertachtundvierzig" is not 138
            n += 1
            if like < a.below:
                bad.append(key)
                print("%.2f  %-18s %s\n      heard: %s" % (like, key, text, heard), flush=True)
        if not a.only:
            with open(os.path.join(make_voices.WORK, "redo_%s.txt" % lang), "w", encoding="utf-8") as f:
                f.write("\n".join(bad) + ("\n" if bad else ""))
        print("%s: %d of %d below %.2f" % (lang, len(bad), n, a.below), flush=True)


if __name__ == "__main__":
    main()
