#!/usr/bin/env python3
"""Cold Gold: the two films for YouTube and the shop pages, from the game itself, with its own sound.

  python tools/trailer.py [--film trailer|gameplay] [--out FILE] [--exe PATH] [--size 1920x1080] [--lang en|de]
                          [--only NAME,NAME] [--reuse] [--fps 60] [--list]

  trailer    dist/trailer.mp4: some 80 seconds of short scenes, the game's music, the sounds of the sports under it
  gameplay   dist/gameplay.mp4: whole runs of several sports with the game's own sound and commentary; the chapters for
             the video's description are printed and written beside it (gameplay.txt)

How it works: every scene is a hidden run of the game by the computer player. COLDGOLD_STEP gives it a fixed step of one
picture's time, COLDGOLD_FILM and COLDGOLD_WAV make it hand out the pictures (straight to ffmpeg, nothing in between is
written to the disk) and the sound of the scene's seconds (src/Recorder.h). So the film is evenly spaced however long
drawing takes, and nothing is heard meanwhile. The computer plays the same run each time, so the tables below (name, game
arguments, start second, length in seconds[, environment]) can be tuned with `tools/store_shots.py --scout NAME`.
A card with the game's name closes both films (tools/store_card.py). Needs ffmpeg on the PATH; the runs have a settings
folder of their own. --reuse keeps clips that are already there and only cuts again.
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

from store_common import ROOT, data_folder, find_exe

# (name, game arguments, start second, length in seconds[, environment])
TRAILER = [
    ("title", [], 2.0, 3.0),
    ("opening", ["--opening"], 37.5, 5.0),
    ("jump_night", ["--play", "--demo", "--hill", "9", "--weather", "2"], 6.0, 7.0),
    ("skicross", ["--sport", "13", "--demo", "--hill", "3"], 6.0, 5.0),
    ("snowboard_cross", ["--sport", "25", "--demo", "--hill", "0"], 7.5, 5.0),
    ("downhill", ["--sport", "1", "--demo", "--weather", "1"], 3.0, 5.0),
    ("fall", ["--sport", "1", "--demo", "--hill", "0"], 11.5, 4.0, {"COLDGOLD_FALL": "10"}),
    ("slalom_night", ["--sport", "11", "--demo", "--weather", "2"], 3.0, 4.0),
    ("halfpipe", ["--sport", "23", "--demo", "--hill", "2"], 6.0, 5.0),
    ("slopestyle", ["--sport", "26", "--demo", "--hill", "5"], 40.0, 5.0),
    ("big_air", ["--sport", "22", "--demo", "--hill", "1"], 6.0, 5.0),
    ("figure_skating", ["--sport", "27", "--demo", "--hill", "9"], 9.5, 6.0),
    ("biathlon", ["--sport", "6", "--demo", "--hill", "4"], 3.0, 5.0),
    ("bobsleigh", ["--sport", "2", "--demo", "--hill", "3"], 3.0, 5.0),
    ("replay_drone", ["--play", "--demo", "--hill", "9", "--weather", "2", "--replay"], 34.0, 5.0, {"COLDGOLD_REPLAY_CAM": "drone"}),
    ("curling", ["--sport", "3", "--demo", "--hill", "5"], 3.0, 4.0),
    ("celebration", ["--sport", "27", "--demo", "--hill", "0"], 69.5, 4.0),
    ("team_podium", ["--podium", "--podium-team", "3"], 1.0, 6.0),
]
# Runs from the start to the result (of the biathlon only the range), one after the other: the chapters of the video.
GAMEPLAY = [
    ("jump", ["--play", "--demo", "--hill", "1"], 0.5, 48.0),
    ("downhill", ["--sport", "1", "--demo", "--hill", "1"], 0.5, 111.0),
    ("halfpipe", ["--sport", "23", "--demo", "--hill", "1"], 0.5, 44.0),
    ("biathlon", ["--sport", "6", "--demo", "--hill", "1"], 84.0, 62.0),
    ("bob", ["--sport", "2", "--demo", "--hill", "1"], 0.5, 66.0),
    ("skicross", ["--sport", "13", "--demo", "--hill", "3"], 0.5, 77.0),
    ("curling", ["--sport", "3", "--demo", "--hill", "5"], 0.5, 50.0),
    ("slalom", ["--sport", "11", "--demo", "--weather", "2"], 0.5, 58.0),
    ("figure", ["--sport", "27", "--demo", "--hill", "9"], 0.5, 76.0),
    ("shorttrack", ["--sport", "15", "--demo", "--hill", "3"], 0.5, 54.0),
]
CHAPTERS = {"jump": "Ski jumping: two jumps from the large hill", "downhill": "Downhill at sunset", "halfpipe": "Snowboard halfpipe",
            "biathlon": "Biathlon: at the shooting range", "bob": "Bobsleigh", "skicross": "Ski cross: a heat of four", "curling": "Curling",
            "slalom": "Slalom under floodlights", "figure": "Figure skating: the short programme", "shorttrack": "Short track, 500 m"}
MUSIC = ["title.ogg", "games.ogg"]   # the trailer's, in assets/music; the second one follows the first with a crossfade
FADE = 0.3   # seconds of dip to black at every cut
ENCODE = ["-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-b:a", "192k", "-ar", "48000", "-ac", "2"]


def ffmpeg(*args, **more):
    return subprocess.run(["ffmpeg", "-y", "-v", "error", *[str(a) for a in args]], check=True, **more)


def record(exe, env, scene, args, clips, fade):
    """One scene: the game's pictures through ffmpeg into a silent clip, then its sound to it."""
    name, game_args, start, length = scene[:4]
    out = clips / f"{name}.mp4"
    if args.reuse and out.exists():
        return out
    silent, wav = clips / f"{name}.silent.mp4", clips / f"{name}.wav"
    env = dict(env, **(scene[4] if len(scene) > 4 else {}), COLDGOLD_STEP=f"{1.0 / args.fps:.9f}", COLDGOLD_FILM=f"{start},{length}", COLDGOLD_WAV=str(wav))
    movie = subprocess.Popen(["ffmpeg", "-y", "-v", "error", "-f", "rawvideo", "-pixel_format", "rgba", "-video_size", args.size,
                              "-framerate", str(args.fps), "-i", "-", "-an", "-vf",
                              f"format=yuv420p,fade=t=in:st=0:d={fade},fade=t=out:st={length - fade:.3f}:d={fade}",
                              "-c:v", "libx264", "-crf", "17", "-preset", "veryfast", "-threads", "8", str(silent)], stdin=subprocess.PIPE)
    with open(clips / f"{name}.log", "w", encoding="utf-8") as log:
        code = subprocess.run([str(exe), "--size", args.size, "--graphics", "2", "--lang", args.lang, *game_args, "--quit-after", "100000"],
                              env=env, stdout=log, stderr=movie.stdin, timeout=1800).returncode
    movie.stdin.close()
    if movie.wait() or code or not wav.exists():
        sys.exit(f"{name}: the game returned {code}, see {clips / (name + '.log')}")
    ffmpeg("-i", silent, "-i", wav, "-map", "0:v", "-map", "1:a", "-c:v", "copy", "-af",
           f"afade=t=in:d={fade},afade=t=out:st={length - fade:.3f}:d={fade}", *ENCODE[4:], "-shortest", out)
    silent.unlink()
    wav.unlink()
    print(f"{name:24s} {seconds(out):5.1f} s", flush=True)
    return out


def seconds(path):
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(path)], capture_output=True, text=True)
    return float(probe.stdout.strip())


def still(picture, length, args, out):
    """A picture that stands for some seconds, silent."""
    png = out.with_suffix(".png")
    picture.save(png)
    ffmpeg("-loop", "1", "-framerate", args.fps, "-i", png, "-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo", "-t", length, "-vf",
           f"format=yuv420p,fade=t=in:st=0:d=0.5,fade=t=out:st={length - 0.7}:d=0.7", "-crf", "17", *ENCODE, out)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--film", default="trailer", choices=["trailer", "gameplay"])
    ap.add_argument("--out", default=None)
    ap.add_argument("--exe", default=None)
    ap.add_argument("--size", default="1920x1080")
    ap.add_argument("--lang", default="en", choices=["de", "en"])
    ap.add_argument("--fps", type=int, default=60, help="pictures per second (at least 20: the game's step is at most 0.05 s)")
    ap.add_argument("--only", default="")
    ap.add_argument("--reuse", action="store_true")
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args()
    trailer = args.film == "trailer"
    names = [n for n in args.only.split(",") if n]
    scenes = [s for s in (TRAILER if trailer else GAMEPLAY) if not names or s[0] in names]
    if args.list:
        for s in scenes:
            print(f"{s[0]:24s} from {s[2]:5.1f} s for {s[3]:4.1f} s  {' '.join(s[1])}")
        print(f"total {sum(s[3] for s in scenes):.0f} s")
        return 0
    if not shutil.which("ffmpeg"):
        sys.exit("ffmpeg is not on the PATH")
    from store_card import card
    exe = find_exe(args.exe)
    # The trailer cuts too fast for whole sentences and has its own music: its runs go without both. The ghost of the best
    # time would stand in front of the athlete in either film.
    env, data = data_folder(f"coldgold-{args.film}-appdata")
    (data / "settings.ini").write_text("ghost=0\n" + ("commentary=0\nmusic=0\n" if trailer else "commentary=1\nmusic=1\n"), encoding="utf-8")
    out = Path(args.out).resolve() if args.out else ROOT / "dist" / f"{args.film}.mp4"
    clips = ROOT / "work" / f"film_{args.film}"
    clips.mkdir(parents=True, exist_ok=True)
    w, h = (int(v) for v in args.size.split("x"))
    made = [record(exe, env, s, args, clips, FADE if trailer else 0.5) for s in scenes]
    if names:
        return 0
    if not trailer:
        made.insert(0, still(card(w, h, args.lang, "Gameplay"), 4, args, clips / "start.mp4"))
    made.append(still(card(w, h, args.lang), 5, args, clips / "end.mp4"))
    listing = clips / "list.txt"
    listing.write_text("".join(f"file '{c.as_posix()}'\n" for c in made), encoding="utf-8")
    joined = clips / "joined.mp4"
    ffmpeg("-f", "concat", "-safe", "0", "-i", listing, "-c:v", "copy", *ENCODE[4:], joined)
    total = seconds(joined)
    if trailer:
        music = [ROOT / "assets" / "music" / m for m in MUSIC]
        mix = (f"[1:a][2:a]acrossfade=d=4,atrim=0:{total:.2f},afade=t=in:d=1.0,afade=t=out:st={total - 3.0:.2f}:d=3,volume=0.9[m];"
               "[0:a]volume=0.5[s];[m][s]amix=inputs=2:duration=first:normalize=0,alimiter=limit=0.95,loudnorm=I=-15:TP=-1.5:LRA=11[a]")
        ffmpeg("-i", joined, "-i", music[0], "-i", music[1], "-filter_complex", mix, "-map", "0:v", "-map", "[a]", "-c:v", "copy", *ENCODE[4:],
               "-movflags", "+faststart", out)
    else:
        ffmpeg("-i", joined, "-c:v", "copy", "-af", "loudnorm=I=-16:TP=-1.5:LRA=14", *ENCODE[4:], "-movflags", "+faststart", out)
        at, lines = 4.0, []
        for s, clip in zip(scenes, made[1:]):
            # YouTube wants the first chapter at 0:00 and none under ten seconds: the start card belongs to the first run.
            stamp = int(at) if lines else 0
            lines.append(f"{stamp // 60}:{stamp % 60:02d} {CHAPTERS.get(s[0], s[0])}")
            at += seconds(clip)
        out.with_suffix(".txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
        print("\n".join(lines))
    print(f"{args.film}: {out} ({seconds(out):.0f} s, {out.stat().st_size / 1e6:.0f} MB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
