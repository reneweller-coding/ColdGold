"""Speaks Cold Gold's stadium announcer and television commentator with Qwen3-TTS (local, G:\\Tools\\VoiceLab), in
German and English: the fixed lines of tools/voice_lines.json and the parts the game composes its calls from (the
numbers 0-300, the places 1-30, the nations, the medals, the disciplines' names). Taken from Dark Concordance's
tools/make_voices.py.

    design   a voice per speaker and language from its description in tools/voices.json (VoiceDesign 1.7B; original
             voices, no real person), a few takes where the speaker has a pitch range, the one nearest its middle
             kept -> tools/voices/<speaker>_<language>.flac and .txt (kept, so later lines keep the voice)
    speak    every line cloned from that voice (Base 1.7B) -> work/voice/<language>/<key>.wav, again when its length
             does not fit its text (the model rambles or breaks off now and then)
    encode   trimmed (the parts the game joins tightly), the speaker's effect (loudspeaker, broadcast), all at one
             loudness, a peak limiter, OGG Vorbis mono -> assets/voice/<language>/<key>.ogg

    set PYTHONNOUSERSITE=1
    G:\\Tools\\VoiceLab\\env-qwen\\python.exe tools\\make_voices.py [--lang de] [--who pa] [--only KEY ...] [--force]
        [--redo] [--encode-only] [--list] [--levels]

--redo speaks again what tools/check_voices.py (Whisper) put into work/voice/redo_<language>.txt. --levels measures
every OGG (length, loudness, peak) and exits with 1 when one is silent, clipped, cut or too long for its text.
One GPU user at a time: start the GPU steps through tools/gpu_queue.py. Needs ffmpeg with libvorbis on the PATH.
"""
import argparse
import collections
import glob
import json
import os
import sys

import numpy as np
import soundfile as sf
from scipy.signal import butter, sosfilt

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_music  # noqa: E402  (loudness and encoding)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MODELS = r"G:\Tools\VoiceLab\models"
REFS = os.path.join(ROOT, "tools", "voices")
WORK = os.path.join(ROOT, "work", "voice")
OUT = os.path.join(ROOT, "assets", "voice")
LANGS = {"de": "German", "en": "English"}

VOICE_LUFS = -16.0   # the game sets the voices' level against the crowd; the files all alike
QUALITY = 5          # OGG Vorbis, mono 24 kHz: ~70 kbit/s (q3 added audible quantisation noise)
PEAK_DB = -3.0       # before encoding (Vorbis overshoots by up to a decibel)
BATCH = 16           # lines per generation (sorted by length, so a batch ends together)
CANDIDATES = 4       # takes of a voice with a pitch range

# The game's nations (src/Nations.cpp): "aus ..." for the start, "... für ..." for the medals.
NATIONS = {
    "GER": (("aus Deutschland", "Deutschland"), ("from Germany", "Germany")),
    "AUT": (("aus \u00d6sterreich", "\u00d6sterreich"), ("from Austria", "Austria")),
    "SLO": (("aus Slowenien", "Slowenien"), ("from Slovenia", "Slovenia")),
    "ITA": (("aus Italien", "Italien"), ("from Italy", "Italy")),
    "FRA": (("aus Frankreich", "Frankreich"), ("from France", "France")),
    "NOR": (("aus Norwegen", "Norwegen"), ("from Norway", "Norway")),
    "FIN": (("aus Finnland", "Finnland"), ("from Finland", "Finland")),
    "SWE": (("aus Schweden", "Schweden"), ("from Sweden", "Sweden")),
    "JPN": (("aus Japan", "Japan"), ("from Japan", "Japan")),
    "SUI": (("aus der Schweiz", "die Schweiz"), ("from Switzerland", "Switzerland")),
    "POL": (("aus Polen", "Polen"), ("from Poland", "Poland")),
    "CZE": (("aus Tschechien", "Tschechien"), ("from Czechia", "Czechia")),
    "USA": (("aus den USA", "die USA"), ("from the United States", "the United States")),
    "CAN": (("aus Kanada", "Kanada"), ("from Canada", "Canada")),
}
MEDALS = {"gold": ("Gold f\u00fcr %s!", "Gold for %s!"), "silver": ("Silber f\u00fcr %s!", "Silver for %s!"),
          "bronze": ("Bronze f\u00fcr %s!", "Bronze for %s!")}
# The disciplines by their number (DisciplineE in src/Sport.h; 7 and 10 are the winter games and the season).
DISCIPLINES = {
    0: ("Skispringen", "Ski jumping"), 1: ("Abfahrt", "Downhill"), 2: ("Zweierbob", "Two-man bobsleigh"),
    3: ("Curling", "Curling"), 4: ("Riesenslalom", "Giant slalom"), 5: ("Skeleton", "Skeleton"),
    6: ("Biathlon", "Biathlon"), 8: ("Nordische Kombination", "Nordic combined"), 9: ("Rodeln", "Luge"),
    11: ("Slalom", "Slalom"), 12: ("Parallelslalom", "Parallel slalom"), 13: ("Skicross", "Ski cross"),
    14: ("Eisschnelllauf", "Speed skating"), 15: ("Shorttrack", "Short track"), 16: ("Aerials", "Aerials"),
    17: ("Buckelpiste", "Moguls"), 18: ("Skibergsteigen", "Ski mountaineering"), 19: ("Eisstockschie\u00dfen", "Ice stock"),
}
# What the voice is given to say where the plain text goes wrong (checked with Whisper on short takes): the English voice
# turned "ten" into "thank you" and "Kehre" into "Kara"; the subtitles keep the plain text.
SPOKEN = {("en", "n10"): "Ten.", ("en", "pa_kehre"): "Kair-uh"}
# The parts the game joins into one call: trimmed tightly (it puts its own short pauses between them).
TIGHT_PREFIX = ("n", "place_", "nat_", "pa_point", "pa_metres", "pa_seconds", "pa_minute", "pa_points",
                "pa_hundredths", "pa_ahead", "pa_behind", "pa_bib", "pa_split", "pa_end", "pa_kehre", "pa_run",
                "pa_next", "disc_")

DE_UNITS = ["null", "eins", "zwei", "drei", "vier", "f\u00fcnf", "sechs", "sieben", "acht", "neun", "zehn", "elf",
            "zw\u00f6lf", "dreizehn", "vierzehn", "f\u00fcnfzehn", "sechzehn", "siebzehn", "achtzehn", "neunzehn"]
DE_TENS = ["", "", "zwanzig", "drei\u00dfig", "vierzig", "f\u00fcnfzig", "sechzig", "siebzig", "achtzig", "neunzig"]
EN_UNITS = ["zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve",
            "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"]
EN_TENS = ["", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"]
EN_ORD = {1: "first", 2: "second", 3: "third", 4: "fourth", 5: "fifth", 6: "sixth", 7: "seventh", 8: "eighth",
          9: "ninth", 10: "tenth", 11: "eleventh", 12: "twelfth", 13: "thirteenth", 14: "fourteenth",
          15: "fifteenth", 16: "sixteenth", 17: "seventeenth", 18: "eighteenth", 19: "nineteenth", 20: "twentieth",
          30: "thirtieth"}


def german(n):
    """A number 0-999 in German words, as an announcer says it ("hundertachtunddrei\u00dfig")."""
    if n < 20:
        return DE_UNITS[n]
    if n < 100:
        t, u = divmod(n, 10)
        return DE_TENS[t] if u == 0 else ("ein" if u == 1 else DE_UNITS[u]) + "und" + DE_TENS[t]
    h, r = divmod(n, 100)
    head = "hundert" if h == 1 else DE_UNITS[h] + "hundert"
    return head if r == 0 else head + german(r)


def english(n):
    """A number 0-999 in British English words ("one hundred and thirty-eight")."""
    if n < 20:
        return EN_UNITS[n]
    if n < 100:
        t, u = divmod(n, 10)
        return EN_TENS[t] if u == 0 else EN_TENS[t] + "-" + EN_UNITS[u]
    h, r = divmod(n, 100)
    return EN_UNITS[h] + " hundred" + ("" if r == 0 else " and " + english(r))


def english_ordinal(n):
    if n in EN_ORD:
        return EN_ORD[n]
    t, u = divmod(n, 10)
    return EN_TENS[t] + "-" + EN_ORD[u]


def inventory():
    """Every line: {(language, key): (speaker, text)}."""
    lines = json.load(open(os.path.join(ROOT, "tools", "voice_lines.json"), encoding="utf-8"))
    out = {}

    def add(key, who, de, en):
        out[("de", key)] = (who, de)
        out[("en", key)] = (who, en)

    for who in ("pa", "tv"):
        for key, (de, en) in lines[who].items():
            add(key, who, de, en)
    for n in range(301):
        add("n%d" % n, "pa", german(n), english(n))
    for n in range(1, 31):
        add("place_%d" % n, "pa", "Platz " + german(n), english_ordinal(n) + " place")
    for code, ((de_from, de_for), (en_from, en_for)) in NATIONS.items():
        add("nat_" + code, "pa", de_from, en_from)
        for medal, (de, en) in MEDALS.items():
            add("%s_%s" % (medal, code), "pa", de % de_for, en % en_for)
    for n, (de, en) in DISCIPLINES.items():
        add("disc_%d" % n, "pa", de, en)
    return out


def tight(key):
    return key.startswith(TIGHT_PREFIX)


def below_normal():
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)


def plausible(wav, sr, text):
    """Whether a take's length fits its text (German and English run at about 12-16 characters a second; a single
    short word takes at least a third of a second)."""
    seconds = len(wav) / sr
    return max(0.25, len(text) / 30.0) <= seconds <= len(text) / 7.0 + 1.2


def pitch(wav, sr):
    """The median pitch of a voice (Hz)."""
    import librosa
    x = librosa.resample(np.asarray(wav, dtype=np.float32), orig_sr=sr, target_sr=16000)
    f0, _, _ = librosa.pyin(x, fmin=60, fmax=500, sr=16000, frame_length=1024)
    return float(np.nanmedian(f0)) if np.any(np.isfinite(f0)) else 1.0


def design(voices, langs, whos):
    """A voice per speaker and language that has none yet."""
    need = [(v, lang) for v in voices for lang in langs if (not whos or v in whos) and
            not os.path.exists(os.path.join(REFS, "%s_%s.flac" % (v, lang)))]
    if not need:
        return
    import torch
    from qwen_tts import Qwen3TTSModel
    model = Qwen3TTSModel.from_pretrained(os.path.join(MODELS, "Qwen3-TTS-12Hz-1.7B-VoiceDesign"), device_map="cuda:0",
                                          dtype=torch.bfloat16, attn_implementation="sdpa")
    os.makedirs(REFS, exist_ok=True)
    todo = [(v, lang, voices[v]["design"][lang]) for v, lang in need for _ in range(CANDIDATES)]
    takes = collections.defaultdict(list)
    for attempt in range(3):
        again = []
        for i in range(0, len(todo), BATCH):
            batch = todo[i:i + BATCH]
            wavs, sr = model.generate_voice_design(text=[d[2] for d in batch],
                                                   instruct=[voices[d[0]]["describe"] for d in batch],
                                                   language=[LANGS[d[1]] for d in batch])
            for d, wav in zip(batch, wavs):
                if plausible(wav, sr, d[2]) or attempt == 2:
                    takes[d].append((wav, sr))
                else:
                    again.append(d)
        todo = again
    for (v, lang, text), got in sorted(takes.items()):
        lo, hi = voices[v]["pitch"]
        heard = [(pitch(w, r), w, r) for w, r in got]
        f0, wav, sr = min(heard, key=lambda h: abs(np.log(h[0] / np.sqrt(lo * hi))))
        print("  %s %s: %s Hz, kept %.0f" % (v, lang, " ".join("%.0f" % h[0] for h in heard), f0), flush=True)
        sf.write(os.path.join(REFS, "%s_%s.flac" % (v, lang)), wav, sr)
        with open(os.path.join(REFS, "%s_%s.txt" % (v, lang)), "w", encoding="utf-8") as f:
            f.write(text + "\n")
    del model
    torch.cuda.empty_cache()


def speak(jobs, langs, whos, only, force):
    """Every line that has no take yet, cloned from its speaker's voice."""
    groups = collections.defaultdict(list)
    for (lang, key), (v, text) in jobs.items():
        if lang not in langs or (whos and v not in whos) or (only and key not in only):
            continue
        raw = os.path.join(WORK, lang, key + ".wav")
        if force and os.path.exists(raw):
            os.remove(raw)
        if not os.path.exists(raw):
            groups[(v, lang)].append((key, SPOKEN.get((lang, key), text)))
    if not groups:
        return
    import torch
    from qwen_tts import Qwen3TTSModel
    model = Qwen3TTSModel.from_pretrained(os.path.join(MODELS, "Qwen3-TTS-12Hz-1.7B-Base"), device_map="cuda:0",
                                          dtype=torch.bfloat16, attn_implementation="sdpa")
    total = sum(len(g) for g in groups.values())
    done = 0
    for (v, lang), lines in sorted(groups.items()):
        ref = os.path.join(REFS, "%s_%s.flac" % (v, lang))
        if not os.path.exists(ref):
            print("no voice for", v, lang)
            continue
        prompt = model.create_voice_clone_prompt(ref_audio=ref,
                                                 ref_text=open(ref[:-5] + ".txt", encoding="utf-8").read().strip())
        os.makedirs(os.path.join(WORK, lang), exist_ok=True)
        lines.sort(key=lambda l: len(l[1]))
        for i in range(0, len(lines), BATCH):
            todo = lines[i:i + BATCH]
            for attempt in range(4):
                if not todo:
                    break
                said = [t for _, t in todo]
                wavs, sr = model.generate_voice_clone(text=said, language=[LANGS[lang]] * len(said),
                                                      voice_clone_prompt=prompt * len(said),
                                                      max_new_tokens=int(12 * (len(max(said, key=len)) / 6.0 + 4)))
                again = []
                for (key, text), wav in zip(todo, wavs):
                    if plausible(wav, sr, text) or attempt == 3:
                        sf.write(os.path.join(WORK, lang, key + ".wav"), wav, sr)
                        done += 1
                    else:
                        again.append((key, text))
                todo = again
            print("%d/%d  %s %s" % (done, total, v, lang), flush=True)
    del model
    torch.cuda.empty_cache()


def _run(loud, end):
    """How many frames the last (or first) island of loud frames has (frames less than 40 ms apart belong together)."""
    k = 1
    seq = loud[::-1] if end else loud
    while k < len(seq) and abs(seq[k] - seq[k - 1]) <= 8:
        k += 1
    return k


def trim(x, sr, close):
    """Off with the silence before and after: 30 ms kept before and 120 ms after a line, 12 ms and 40 ms around a part
    the game joins to others; the edges faded over 5 ms (no click where the game cuts in)."""
    hop = int(0.005 * sr)
    frames = np.array([np.sqrt(np.mean(x[i:i + hop] ** 2) + 1e-12) for i in range(0, max(1, len(x) - hop), hop)])
    loud = np.where(20.0 * np.log10(frames / frames.max()) > (-38.0 if close else -42.0))[0]
    if not len(loud):
        return x
    # A short island of sound far from the rest at either end is the model's stray breath or click: dropped.
    gap, island = int(0.25 / 0.005), int(0.15 / 0.005)
    while len(loud) > 1 and loud[-1] - loud[-2] >= gap and _run(loud, True) <= island:
        loud = loud[:len(loud) - _run(loud, True)]
    while len(loud) > 1 and loud[1] - loud[0] >= gap and _run(loud, False) <= island:
        loud = loud[_run(loud, False):]
    before, after = (0.012, 0.04) if close else (0.03, 0.12)
    x = x[max(0, loud[0] * hop - int(before * sr)):min(len(x), (loud[-1] + 1) * hop + int(after * sr))].copy()
    k = min(len(x) // 4, int(0.005 * sr))
    ramp = 0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, k))
    x[:k] *= ramp
    x[-k:] *= ramp[::-1]
    return x


def denoise(x, sr):
    """Spectral gate before any effect. The TTS leaves a faint hiss in the gaps between its words (15-25 dB under the
    speech, not digital silence), so the noise's spectrum is taken from exactly those gap frames (more than 14 dB under
    the speech's level, above the digital silence), subtracted Wiener-style with a little over-subtraction down to a
    floor of -30 dB, the gain smoothed over time and frequency so nothing warbles; then a gentle downward expander
    on what is left (3:1 below 18 dB under the speech) so the pauses end up clean without eating soft consonants."""
    from scipy.ndimage import uniform_filter, uniform_filter1d
    from scipy.signal import istft, stft
    n, hop = 1024, 256
    _, _, z = stft(x, sr, nperseg=n, noverlap=n - hop)
    power = np.abs(z) ** 2
    energy = 10.0 * np.log10(power.sum(axis=0) + 1e-18)
    speech = np.percentile(energy, 90)
    gaps = np.where((energy < speech - 14.0) & (energy > speech - 70.0))[0]
    if len(gaps) < 3:
        gaps = np.argsort(energy)[:max(2, len(energy) // 10)]
    noise = power[:, gaps].mean(axis=1, keepdims=True) * 2.0
    gain = np.clip(1.0 - noise / np.maximum(power, 1e-18), 10.0 ** (-30.0 / 20.0), 1.0)
    gain = uniform_filter(gain, size=(3, 3))
    _, y = istft(z * gain, sr, nperseg=n, noverlap=n - hop)
    y = y[:len(x)]
    if len(y) < len(x):
        y = np.pad(y, (0, len(x) - len(y)))
    block = int(0.02 * sr)
    env = 10.0 * np.log10(uniform_filter1d(y ** 2, size=block) + 1e-14)
    ref = np.percentile(env, 90)
    below = np.clip(env - (ref - 18.0), -28.0, 0.0)   # dB under the threshold
    return y * 10.0 ** (uniform_filter1d(below, size=block) * 2.0 / 20.0)   # 3:1, up to 56 dB deep


def loudspeaker(x, sr):
    """The stadium's loudspeakers, clean: the rumble off below 120 Hz, a little presence around 2.5 kHz, and two very
    quiet, short echoes from the stands (70 and 140 ms) so the voice sits in the stadium without smearing the words.
    No saturation of any kind (the game adds its own reverb)."""
    y = sosfilt(butter(2, 120.0, btype="high", fs=sr, output="sos"), x)
    y = y + 0.25 * sosfilt(butter(2, [1800.0, 3600.0], btype="band", fs=sr, output="sos"), y)
    out = np.concatenate([y, np.zeros(int(0.25 * sr))])
    for delay, level in ((0.07, 0.10), (0.14, 0.05)):
        d = int(delay * sr)
        out[d:d + len(y)] += level * y
    return out


def broadcast(x, sr):
    """A commentator's microphone, clean: the rumble off below 90 Hz and a very gentle compressor (2:1 above -10 dB,
    10 ms attack, 150 ms release; most lines never reach it)."""
    y = sosfilt(butter(2, 90.0, btype="high", fs=sr, output="sos"), x)
    env, att, rel = 0.0, np.exp(-1.0 / (0.01 * sr)), np.exp(-1.0 / (0.15 * sr))
    gain = np.empty_like(y)
    thr = 10.0 ** (-10.0 / 20.0) * max(1e-6, float(np.max(np.abs(y))))
    for i, s in enumerate(np.abs(y).tolist()):
        env = att * env + (1.0 - att) * s if s > env else rel * env + (1.0 - rel) * s
        gain[i] = 1.0 if env <= thr else (thr * (env / thr) ** 0.5) / env
    return y * gain


def limit(x, sr, ceiling):
    """A peak limiter: the gain dips around a peak (20 ms, smoothly) instead of the whole line getting quieter."""
    from scipy.ndimage import maximum_filter1d, minimum_filter1d, uniform_filter1d
    w = int(0.02 * sr) | 1
    gain = np.minimum(1.0, 10.0 ** (ceiling / 20.0) / np.maximum(maximum_filter1d(np.abs(x), size=w), 1e-9))
    return x * uniform_filter1d(minimum_filter1d(gain, size=w), size=w)


def encode(jobs, voices, langs, only, force):
    """The takes with their speaker's effect, levelled, as OGG Vorbis."""
    n = 0
    for (lang, key), (v, text) in sorted(jobs.items()):
        raw = os.path.join(WORK, lang, key + ".wav")
        out = os.path.join(OUT, lang, key + ".ogg")
        if lang not in langs or not os.path.exists(raw) or (only and key not in only):
            continue
        if not force and os.path.exists(out) and os.path.getmtime(out) >= os.path.getmtime(raw):
            continue
        x, sr = sf.read(raw, dtype="float64")
        x = trim(denoise(x, sr), sr, tight(key))
        for fx in voices[v].get("fx", []):
            x = globals()[fx](x, sr)
        for _ in range(2):   # the limiter takes a little loudness, the second pass gives it back
            x = limit(x * 10.0 ** (min(14.0, VOICE_LUFS - make_music.lufs(x, sr)) / 20.0), sr, PEAK_DB)
        make_music.encode(x.astype(np.float32), sr, out, QUALITY)
        n += 1
    print("encoded", n, flush=True)


def noise_floor(x, sr):
    """The pauses' level in dBFS: the mean level of the 20 ms frames more than 22 dB under the speech (the 90th
    percentile of the frames); a line without a real pause (only soft speech) has none and gives -120."""
    hop = int(0.02 * sr)
    n = len(x) // hop
    if n < 3:
        return -120.0
    frames = 20.0 * np.log10(np.sqrt((x[:n * hop].reshape(n, hop) ** 2).mean(axis=1) + 1e-14))
    pauses = frames[frames < np.percentile(frames, 90) - 22.0]
    return float(pauses.mean()) if len(pauses) else -120.0


def levels(jobs, langs):
    """Every OGG measured: missing, silent, clipped, or too short or too long for its text fails."""
    bad, n, seconds = [], 0, 0.0
    for (lang, key), (v, text) in sorted(jobs.items()):
        if lang not in langs:
            continue
        path = os.path.join(OUT, lang, key + ".ogg")
        if not os.path.exists(path):
            bad.append("%s/%s missing" % (lang, key))
            continue
        x, sr = make_music.decode(path)
        x = x.mean(axis=1)
        n += 1
        seconds += len(x) / sr
        level, peak = make_music.lufs(x[:, None], sr), make_music.peak_db(x)
        problems = []
        if level < VOICE_LUFS - 6.0:
            problems.append("quiet %.1f LUFS" % level)
        if peak > -1.0:
            problems.append("peak %.1f dBFS" % peak)
        floor = noise_floor(x, sr)
        if floor > -55.0:
            problems.append("noise floor %.1f dB" % floor)
        if not plausible(x, sr, text):
            problems.append("%.2f s for %d letters" % (len(x) / sr, len(text)))
        if problems:
            bad.append("%s/%s (%s): %s" % (lang, key, text, ", ".join(problems)))
    for b in bad:
        print(b)
    print("%d files, %.0f s, %d with problems" % (n, seconds, len(bad)))
    return not bad


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--lang", nargs="*", default=list(LANGS), help="only these languages")
    ap.add_argument("--who", nargs="*", default=[], help="only these speakers (pa, tv)")
    ap.add_argument("--only", nargs="*", default=[], help="only these keys")
    ap.add_argument("--force", action="store_true", help="speak the chosen lines again")
    ap.add_argument("--redo", action="store_true", help="speak again what work/voice/redo_<language>.txt lists")
    ap.add_argument("--list", action="store_true", help="only count the lines per speaker")
    ap.add_argument("--design-only", action="store_true", help="only design the missing voices")
    ap.add_argument("--encode-only", action="store_true", help="only encode the takes there are")
    ap.add_argument("--levels", action="store_true", help="only measure the OGG files")
    a = ap.parse_args()
    voices = {k: v for k, v in json.load(open(os.path.join(ROOT, "tools", "voices.json"), encoding="utf-8")).items()
              if k != "_"}
    jobs = inventory()
    if a.list:
        for lang in a.lang:
            count = collections.Counter(v for (l, _), (v, _) in jobs.items() if l == lang)
            chars = collections.Counter()
            for (l, _), (v, t) in jobs.items():
                if l == lang:
                    chars[v] += len(t)
            print(lang, ", ".join("%s %d lines %d characters" % (v, count[v], chars[v]) for v in sorted(count)))
        return
    if a.levels:
        sys.exit(0 if levels(jobs, a.lang) else 1)
    below_normal()
    if a.redo:
        for lang in a.lang:
            path = os.path.join(WORK, "redo_%s.txt" % lang)
            keys = [k.strip() for k in open(path, encoding="utf-8") if k.strip()] if os.path.exists(path) else []
            print("redo %s: %d lines" % (lang, len(keys)), flush=True)
            if keys:
                speak(jobs, [lang], a.who, keys, True)
                encode(jobs, voices, [lang], keys, True)
        return
    if not a.encode_only:
        design(voices, a.lang, a.who)
        if a.design_only:
            return
        speak(jobs, a.lang, a.who, a.only, a.force)
    encode(jobs, voices, a.lang, a.only, a.force or a.encode_only and bool(a.only))


if __name__ == "__main__":
    main()
