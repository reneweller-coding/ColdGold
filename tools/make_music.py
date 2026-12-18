r"""Makes Cold Gold's music: tools/music.json -> the AudioGenerator's soundtrack mode (ACE-Step 1.5, local on the GPU)
-> work/music, then
  - every loop cue's takes levelled to the same loudness, chained into one loop (take 1, take 2: each take whole bars
    long, the next one coming in under an equal-power crossfade of whole beats before the bar line) and written as
    OGG Vorbis (quality 4) to assets/music/<cue>.ogg. The game decodes that one file and plays it looping, so the
    takes alternate without a gap and without leaving the beat;
  - every stinger's takes (the results and podium jingles) levelled, their silent start cut off and their end faded,
    as assets/music/<cue>.ogg and <cue>_2.ogg (the game picks one of them).
Taken from Earthshine's tools/make_music.py (which took it from Grave Prix's).

    G:\Tools\PythonSkripts\AudioGenerator\venv\Scripts\python.exe tools\make_music.py [--encode-only] [--force]
        [--work DIR] [--check]

The generator runs below normal priority. Needs numpy, scipy and soundfile (the AudioGenerator's venv has them) and
ffmpeg with libvorbis on the PATH. One GPU user at a time: run it through tools/gpu_queue.py. --encode-only and
--check use the CPU only.

--check reports every file: its length, loudness (LUFS) and peak, the longest quiet stretch when it loops (a hole)
and the step at the wrap; it exits with 1 when a file is silent, clipped or has a hole.
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile

import numpy as np
import soundfile as sf
from scipy.signal import lfilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SPECS = ("music.json", "music2.json", "music3.json")
AUDIOGEN = r"G:\Tools\PythonSkripts\AudioGenerator"

# The music sits under the crowd, the wind and the voices; the menus' a little louder (nothing else plays there), the
# loudspeakers' music between the runs as loud (it comes from far, over the crowd; it steps back under the announcer),
# the jingles a step above.
LUFS = {"title": -18.0, "games": -19.0, "ceremony": -18.0, "jingle_podium": -17.0, "jingle_results": -18.0,
        "pa_stadium": -17.5, "pa_brass": -17.5, "pa_night": -17.5,
        "winner": -17.0, "opening": -18.0,
        "fs_waltz": -18.0, "fs_drama": -18.0, "fs_tango": -18.0, "fs_piano": -18.0, "fs_short": -18.0}
LUFS_BOSS = -17.5
LUFS_DEFAULT = -20.0
PEAK_DB = -1.0
FORCE = False
XFADE = 1.5          # seconds the next take takes to come in (rounded to whole beats, 1..2 s)
SILENT_DB = 20.0     # a take's end is silent where it stays this far under the take's level
MICRO = 0.010        # the join of a cut take into its own start: crossfaded over this long (no click)


def kweight(x, fs):
    """BS.1770 K-weighting: a high shelf (+4 dB above ~1.7 kHz) and a high pass at ~38 Hz."""
    g, q, fc = 3.999843853973347, 0.7071752369554196, 1681.974450955533
    a = 10.0 ** (g / 40.0)
    w0 = 2.0 * np.pi * fc / fs
    alpha = np.sin(w0) / (2.0 * q)
    c, s = np.cos(w0), 2.0 * np.sqrt(a) * alpha
    b1 = [a * ((a + 1) + (a - 1) * c + s), -2 * a * ((a - 1) + (a + 1) * c), a * ((a + 1) + (a - 1) * c - s)]
    a1 = [(a + 1) - (a - 1) * c + s, 2 * ((a - 1) - (a + 1) * c), (a + 1) - (a - 1) * c - s]
    q, fc = 0.5003270373238773, 38.13547087602444
    w0 = 2.0 * np.pi * fc / fs
    alpha = np.sin(w0) / (2.0 * q)
    b2 = [1.0, -2.0, 1.0]
    a2 = [1.0 + alpha, -2.0 * np.cos(w0), 1.0 - alpha]
    return lfilter(b2, a2, lfilter(b1, a1, x, axis=0), axis=0)


def lufs(x, fs):
    """Integrated loudness (BS.1770-4: 400 ms blocks, 75 % overlap, absolute and relative gate)."""
    y = kweight(x, fs)
    block, hop = int(0.4 * fs), int(0.1 * fs)
    if len(y) < block:
        block = hop = len(y)
    power = np.array([np.mean(y[i:i + block] ** 2, axis=0).sum() for i in range(0, len(y) - block + 1, hop)])
    loud = -0.691 + 10.0 * np.log10(np.maximum(power, 1e-12))
    power = power[loud > -70.0]
    if not len(power):
        return -70.0
    rel = -0.691 + 10.0 * np.log10(power.mean()) - 10.0
    gated = power[-0.691 + 10.0 * np.log10(power) > rel]
    return -0.691 + 10.0 * np.log10(gated.mean())


def peak_db(x):
    return 20.0 * np.log10(max(1e-9, float(np.max(np.abs(x)))))


def encode(data, fs, path, quality):
    """Writes OGG Vorbis through ffmpeg."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    fd, tmp = tempfile.mkstemp(suffix=".wav")
    os.close(fd)
    try:
        sf.write(tmp, data.astype(np.float32), fs, subtype="FLOAT")
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", str(quality),
                        path], check=True, creationflags=0x08000000 if os.name == "nt" else 0)
    finally:
        os.remove(tmp)


def decode(path):
    """Reads an OGG back as the game hears it (through ffmpeg: soundfile's Vorbis may be missing)."""
    fd, tmp = tempfile.mkstemp(suffix=".wav")
    os.close(fd)
    try:
        subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", path, "-c:a", "pcm_f32le", tmp], check=True,
                       creationflags=0x08000000 if os.name == "nt" else 0)
        x, fs = sf.read(tmp, dtype="float32", always_2d=True)
    finally:
        os.remove(tmp)
    return x, fs


def nice_run(cmd, cwd, log):
    """Runs the generator below normal priority, its output into a log file."""
    env = dict(os.environ, PYTHONUTF8="1")
    flags = 0x08004000 if os.name == "nt" else 0   # BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW
    with open(log, "w", encoding="utf-8") as out:
        r = subprocess.run(cmd, cwd=cwd, env=env, stdout=out, stderr=subprocess.STDOUT, creationflags=flags)
    if r.returncode:
        sys.exit("generator failed (%d), see %s" % (r.returncode, log))


def below_normal():
    """Runs this process below normal priority (the machine is shared)."""
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetPriorityClass(ctypes.windll.kernel32.GetCurrentProcess(), 0x00004000)
    else:
        try:
            os.nice(10)
        except OSError:
            pass


def block_db(x, fs, sec=0.05):
    """The level of every `sec` block (mono, dBFS RMS)."""
    mono = x.mean(axis=1)
    w = max(1, int(sec * fs))
    b = len(mono) // w
    if b == 0:
        return np.array([-120.0]), w
    rms = np.sqrt(np.mean(mono[:b * w].reshape(b, w) ** 2, axis=1) + 1e-12)
    return 20.0 * np.log10(rms), w


def music_end(x, fs):
    """Where the music stops: the end of the last 50 ms block within SILENT_DB of the take's level."""
    db, w = block_db(x, fs)
    whole = 20.0 * np.log10(np.sqrt(np.mean(x.mean(axis=1) ** 2)) + 1e-12)
    loud = np.nonzero(db > whole - SILENT_DB)[0]
    return len(x) if not len(loud) else min(len(x), (int(loud[-1]) + 1) * w)


def bar_length(cue, take, n, fs):
    """A take's bar in samples, on the file's own grid: its length over its whole bars (the generator cuts takes to
    whole bars; the manifest's count, else the count the measured tempo gives)."""
    bpm = float(take.get("bpm_measured") or cue.get("bpm") or 120.0)
    beats = int(str(cue.get("timesig", "4")).split("/")[0] or 4)
    bars = int(take.get("bars") or 0) or max(1, int(round(n / (fs * 60.0 / bpm * beats))))
    return n / bars, bars, beats


def seam_jumps(x):
    """True where the end does not meet the start: a jump well above the take's own steps at its end."""
    jump = float(np.max(np.abs(x[-1] - x[0])))
    steps = np.max(np.abs(np.diff(x[-2048:], axis=0)), axis=1)
    return jump > 0.01 and jump > 4.0 * float(np.percentile(steps, 99))


class Take:
    """One take made ready for the chain: `src` the whole file (levelled), `body` the part that plays (whole bars from
    the start), `runin` where its run-in ends in `src` (a bar line it can come in at: the run-in is the X samples
    before it, and the samples after it carry over into the body's start for MICRO s)."""

    def __init__(self, src, body_len, runin, beat, bar, note):
        self.src, self.n, self.runin, self.beat, self.bar, self.note = src, body_len, runin, beat, bar, note

    @property
    def body(self):
        return self.src[:self.n]

    def run_in(self, x):
        """The X samples before the run-in's bar line."""
        return self.src[self.runin - x:self.runin]

    def carry(self, k):
        """What follows the run-in's bar line (the start, where that is the take's own end)."""
        rest = self.src[self.runin:self.runin + k] if self.runin < len(self.src) else self.src[:k]
        if len(rest) < k:
            rest = np.concatenate([rest, np.zeros((k - len(rest), self.src.shape[1]), np.float32)])
        return rest

    def scale(self, g):
        self.src = self.src * np.float32(g)


def tidy(x, fs, cue, take):
    """One take as a loop of whole bars. A take that plays to its end stays whole; one whose song ends early (silence
    after it) is cut at the bar line before its ending. The run-in (how the take comes in under the one before) ends
    at the body's end where that is loud enough into the bar line, else at an earlier 4-bar line that is (a take
    whose last bar thins out before its ending would come in through a hole)."""
    bar, bars, beats = bar_length(cue, take, len(x), fs)
    beat = bar / beats
    end = music_end(x, fs)
    tail = len(x) - end
    if tail <= 0.25 * fs:
        keep, note = bars, "whole"
        if seam_jumps(x):
            # the generator's seam does not meet: a 3 ms dip on both sides instead of a click
            d = int(0.003 * fs)
            ramp = (0.5 - 0.5 * np.cos(np.linspace(0.0, np.pi, d)))[:, None].astype(np.float32)
            x = x.copy()
            x[:d] *= ramp
            x[-d:] *= ramp[::-1]
            note = "whole, seam dipped"
        n = len(x)
    else:
        # the bar line before the ending (music that runs a little past a bar line is that bar's last note dying)
        keep = max(1, min(bars, int(np.floor(end / bar + 0.15))))
        n = int(round(keep * bar))
        note = "cut to %d of %d bars (silent %.2f s)" % (keep, bars, tail / fs)
    whole = 20.0 * np.log10(np.sqrt(np.mean(x[:n].mean(axis=1) ** 2)) + 1e-12)
    lines = [keep] + [b for b in range(4 * ((keep - 1) // 4), 3, -4)]
    runin, best = n, -200.0
    for b in lines:
        e = n if b == keep else int(round(b * bar))
        db, _ = block_db(x[max(0, e - int(0.3 * fs)):e], fs)   # the quietest 50 ms before the bar line
        lvl = float(np.min(db))
        if lvl > best:
            runin, best = e, lvl
        if lvl > whole - 18.0:
            runin = e
            break
    if runin != n:
        note += ", runs in at bar %d" % int(round(runin / bar))
    return Take(x, n, runin, beat, bar, note)


def chain(takes, fs):
    """The takes as one loop: each body plays whole; over its last X samples it fades out (cos) while the next take's
    run-in fades in (sin), so the next take is at full level on its first downbeat. The last take leads into the
    first: the file loops seamlessly. The run-in's continuation crosses the bar line into the next start over MICRO
    s. Returns (the loop, the crossfade in beats)."""
    beat = min(t.beat for t in takes)
    nbeats = max(1, int(round(XFADE * fs / beat)))
    while nbeats > 1 and nbeats * beat > 2.0 * fs:
        nbeats -= 1
    while nbeats * beat < 1.0 * fs and nbeats < 8:
        nbeats += 1
    total = sum(t.n for t in takes)
    out = np.zeros((total, takes[0].src.shape[1]), np.float32)
    k = int(MICRO * fs)
    ramp = np.linspace(1.0, 0.0, k, dtype=np.float32)[:, None]
    pos = 0
    for i, take in enumerate(takes):
        nxt = takes[(i + 1) % len(takes)]
        x = int(round(min(nbeats * beat, 0.45 * take.n, 0.9 * nxt.runin)))
        t = (np.arange(x, dtype=np.float64) + 0.5) / x
        fout = np.cos(0.5 * np.pi * t)[:, None].astype(np.float32)
        fin = np.sin(0.5 * np.pi * t)[:, None].astype(np.float32)
        body, n = take.body, take.n
        out[pos:pos + n - x] += body[:n - x]
        out[pos + n - x:pos + n] += body[n - x:] * fout + nxt.run_in(x) * fin
        # the run-in's continuation over the bar line fades out while the next start fades in
        at = (pos + n) % total
        seg = nxt.carry(k) * ramp
        first = min(k, total - at)
        out[at:at + first] += seg[:first]
        if first < k:
            out[:k - first] += seg[first:]
        pos += n
    pos = 0
    for take in takes:
        m = min(k, take.n)
        out[pos:pos + m] -= take.body[:m] * ramp[:m]
        pos += take.n
    return out, nbeats


def target(cue):
    if cue in LUFS:
        return LUFS[cue]
    return LUFS_BOSS if cue.endswith("boss") or cue in ("boss", "final") else LUFS_DEFAULT


def stinger(x, fs):
    """A jingle made ready: its silent start cut off (10 ms kept), its quiet end cut 0.3 s after the last sound, the
    last 0.25 s faded out."""
    db, w = block_db(x, fs, 0.01)
    whole = 20.0 * np.log10(np.sqrt(np.mean(x.mean(axis=1) ** 2)) + 1e-12)
    loud = np.nonzero(db > whole - 30.0)[0]
    if not len(loud):
        return x
    a = max(0, int(loud[0]) * w - int(0.01 * fs))
    b = min(len(x), (int(loud[-1]) + 1) * w + int(0.3 * fs))
    x = x[a:b].copy()
    k = min(len(x) // 4, int(0.25 * fs))
    x[-k:] *= (0.5 + 0.5 * np.cos(np.linspace(0.0, np.pi, k)))[:, None].astype(np.float32)
    return x


def stingers():
    """The cues every spec of SPECS plays once (a jingle, a theme): --check does not loop them."""
    ids = set()
    for name in SPECS:
        with open(os.path.join(ROOT, "tools", name), encoding="utf-8") as f:
            ids.update(c["id"] for c in json.load(f)["cues"] if c.get("type") == "stinger")
    return ids


def check(path, loop):
    """A file as the game hears it: its length, loudness and peak; for a loop the longest stretch under -45 dBFS
    across two passes (a hole) and the step at the wrap against the file's own steps. Returns (a line, a problem)."""
    x, fs = decode(path)
    level, peak = lufs(x, fs), peak_db(x)
    bad = []
    if level < -35.0:
        bad.append("silent")
    if peak > -0.1 or float(np.mean(np.abs(x) > 0.995)) > 1e-4:
        bad.append("clipped")
    line = "%6.1f s, %6.1f LUFS, peak %5.1f dBFS" % (len(x) / fs, level, peak)
    if loop:
        two = np.concatenate([x, x[:int(5 * fs)]])
        db, w = block_db(two, fs)
        quiet = db < -45.0
        run = best = 0
        for q in quiet[int(0.5 * fs / w):]:   # the very start is allowed to rise
            run = run + 1 if q else 0
            best = max(best, run)
        jump = float(np.max(np.abs(x[-1] - x[0])))
        steps = float(np.percentile(np.max(np.abs(np.diff(x[:20000], axis=0)), axis=1), 99))
        line += ", longest hole %.2f s, wrap step %.4f (steps %.4f)" % (best * w / fs, jump, steps)
        if best * w / fs > 0.5:
            bad.append("hole")
    return line + ("  <-- " + ", ".join(bad) if bad else ""), bool(bad)


def main():
    global FORCE
    ap = argparse.ArgumentParser()
    ap.add_argument("--encode-only", action="store_true", help="only level and encode what work/music holds")
    ap.add_argument("--force", action="store_true", help="encode again even where the OGG is newer")
    ap.add_argument("--spec", action="append", help="generate only this spec of tools/ (repeatable)")
    ap.add_argument("--work", default=os.path.join(ROOT, "work", "music"),
                    help="the generator's output (a worktree reads its main checkout's work/music)")
    ap.add_argument("--check", action="store_true", help="only report how assets/music/*.ogg loop")
    args = ap.parse_args()
    FORCE = args.force
    out = os.path.join(ROOT, "assets", "music")
    if args.check:
        failed = False
        for name in sorted(os.listdir(out)):
            if name.endswith(".ogg"):
                cue = name[:-4].rsplit("_", 1)[0] if name[:-4].rsplit("_", 1)[-1].isdigit() else name[:-4]
                line, bad = check(os.path.join(out, name), cue not in stingers() and not name.startswith("jingle"))
                failed = failed or bad
                print("%-22s %s" % (name, line), flush=True)
        sys.exit(1 if failed else 0)
    below_normal()
    work = args.work
    os.makedirs(work, exist_ok=True)
    if not args.encode_only:
        for name in args.spec or SPECS:
            nice_run([os.path.join(AUDIOGEN, "venv", "Scripts", "python.exe"), "main.py", "--soundtrack",
                      os.path.join(ROOT, "tools", name), "--soundtrack-out", work], AUDIOGEN,
                     os.path.join(work, "gen_%s.log" % name[:-5]))
    found = sorted(d for d in os.listdir(work) if os.path.isfile(os.path.join(work, d, "manifest.json")))
    if not found:
        sys.exit("no manifest.json under " + work)
    total = 0
    for src, cue in [(os.path.join(work, d), c) for d in found
                     for c in json.load(open(os.path.join(work, d, "manifest.json"), encoding="utf-8"))["cues"]]:
        files = cue["levels"][0]["files"]
        path = os.path.join(out, "%s.ogg" % cue["id"])
        sources = [os.path.join(src, f) for f in files]
        newest = max(os.path.getmtime(s) for s in sources)
        if cue.get("type") == "stinger":
            shown = []
            for t, source in enumerate(sources[:2]):
                take = os.path.join(out, "%s%s.ogg" % (cue["id"], "" if t == 0 else "_%d" % (t + 1)))
                if not FORCE and os.path.isfile(take) and os.path.getmtime(take) >= os.path.getmtime(source):
                    shown.append("t%d =" % (t + 1))
                else:
                    x, fs = sf.read(source, dtype="float32", always_2d=True)
                    x = stinger(x, fs)
                    gain = min(target(cue["id"]) - lufs(x, fs), PEAK_DB - peak_db(x))
                    encode(x * np.float32(10.0 ** (gain / 20.0)), fs, take, 4)
                    shown.append("t%d %.1f s %+.1f dB" % (t + 1, len(x) / fs, gain))
                total += os.path.getsize(take)
            print("%-14s %s" % (cue["id"], ", ".join(shown)), flush=True)
            continue
        stale = [os.path.join(out, "%s_%d.ogg" % (cue["id"], t)) for t in range(2, 9)]
        if not FORCE and os.path.isfile(path) and os.path.getmtime(path) >= newest and \
                not any(os.path.isfile(s) for s in stale):
            total += os.path.getsize(path)
            print("%-12s =" % cue["id"])
            continue
        takes, notes = [], []
        fs = None
        for t, source in enumerate(sources):
            x, fs_t = sf.read(source, dtype="float32", always_2d=True)
            if fs is None:
                fs = fs_t
            elif fs_t != fs:
                sys.exit("%s: takes at different rates" % cue["id"])
            meta = cue["takes"][t] if t < len(cue.get("takes", [])) else {}
            take = tidy(x, fs, cue, meta)
            gain = target(cue["id"]) - lufs(take.body, fs)
            take.scale(10.0 ** (gain / 20.0))
            takes.append(take)
            notes.append("t%d %+.1f dB %s" % (t + 1, gain, take.note))
        loop, nbeats = chain(takes, fs)
        over = peak_db(loop) - PEAK_DB
        if over > 0.0:
            loop *= np.float32(10.0 ** (-over / 20.0))
        encode(loop, fs, path, 4)
        for s in stale:
            if os.path.isfile(s):
                os.remove(s)
        total += os.path.getsize(path)
        print("%-12s %5.1f s, %d beats crossfade%s; %s" % (cue["id"], len(loop) / fs, nbeats,
                                                         ", -%.1f dB peak" % over if over > 0 else "",
                                                         "; ".join(notes)), flush=True)
    print("music: %.1f MB in %s" % (total / 1e6, out))


if __name__ == "__main__":
    main()
