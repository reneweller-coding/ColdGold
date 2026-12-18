#!/usr/bin/env python3
"""Cold Gold: the trailer.

Captures a scripted sequence of scenes with hidden game runs (a picture series per scene: --screenshot --shot-every),
cuts them to clips and, when ffmpeg is on the PATH, assembles dist/trailer.mp4 (60 to 90 seconds) with the game's own music
from assets/music. Without ffmpeg the picture series stay in dist/trailer_frames/<scene>/ for another editor.

  python tools/trailer.py [--out dist/trailer.mp4] [--exe PATH] [--size 1920x1080] [--lang en|de] [--only NAME,NAME]
                          [--keep-frames] [--fps 20] [--list]

How it works: the game's step is at most 0.05 s, so a picture every 0.05 game seconds (20 pictures a second) shows the scene
in real time; the clips are made at 20 fps and brought to 30 fps for the file. The demo plays the same run each time, so the
scene table (name, game arguments, start second, length in seconds[, environment]) can be tuned with
`tools/store_shots.py --scout NAME` (the scouts use the same arguments; the environment holds the game's switches for
looking at things, as in store_shots.py). Every run is hidden and uses its own settings folder.
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

from store_common import ROOT, clear_dir, data_folder, find_exe, run_game

# (name, game arguments, start second, length in seconds[, environment])
SCENES = [
    ("title", [], 2.0, 3.0),
    ("opening", ["--opening"], 37.5, 5.0),
    ("jump_night", ["--play", "--demo", "--hill", "9", "--weather", "2"], 6.0, 7.0),
    ("skicross", ["--sport", "13", "--demo", "--hill", "3"], 3.0, 5.0),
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
    ("replay_drone", ["--play", "--demo", "--hill", "9", "--weather", "2", "--replay"], 30.0, 5.0, {"COLDGOLD_REPLAY_CAM": "drone"}),
    ("curling", ["--sport", "3", "--demo", "--hill", "5"], 3.0, 4.0),
    ("celebration", ["--sport", "27", "--demo", "--hill", "0"], 69.5, 4.0),
    ("team_podium", ["--podium", "--podium-team", "3"], 1.0, 6.0),
]
MUSIC = ["title.ogg", "games.ogg"]   # in assets/music; the second one follows the first with a crossfade
FADE = 0.3   # seconds of dip to black at every cut


def capture(exe, env, scene, args, frames):
    name, game_args, start, length = scene[:4]
    env = dict(env, **scene[4]) if len(scene) > 4 else env
    folder = frames / name
    clear_dir(folder)
    step = 1.0 / args.fps
    run_game(exe, ["--size", args.size, "--graphics", "2", "--lang", args.lang, *game_args, "--screenshot", folder / "f.png",
                   "--shot-at", start, "--shot-every", step, "--quit-after", start + length + 0.3],
             env, log=frames / f"_{name}.log", timeout=1800)
    n = len(list(folder.glob("f_*.png")))
    print(f"{name:24s} {n:4d} pictures ({n / args.fps:.1f} s)")
    return n


def clip(ffmpeg, scene, args, frames, clips):
    name = scene[0]
    folder = frames / name
    n = min(len(list(folder.glob("f_*.png"))), int(scene[3] * args.fps))   # not more than the scene's length
    if n < 10:
        return None
    seconds = n / args.fps
    out = clips / f"{name}.mp4"
    vf = f"fps=30,scale={args.size.replace('x', ':')},format=yuv420p,fade=t=in:st=0:d={FADE},fade=t=out:st={max(0.0, seconds - FADE):.2f}:d={FADE}"
    subprocess.run([ffmpeg, "-y", "-v", "error", "-framerate", str(args.fps), "-i", str(folder / "f_%03d.png"), "-t", f"{n / args.fps:.3f}", "-vf", vf,
                    "-c:v", "libx264", "-crf", "17", "-preset", "medium", str(out)], check=True)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=str(ROOT / "dist" / "trailer.mp4"))
    ap.add_argument("--exe", default=None)
    ap.add_argument("--size", default="1920x1080")
    ap.add_argument("--lang", default="en", choices=["de", "en"])
    ap.add_argument("--fps", type=int, default=20, help="pictures per game second (the game's step is at most 0.05 s)")
    ap.add_argument("--only", default="")
    ap.add_argument("--keep-frames", action="store_true")
    ap.add_argument("--list", action="store_true")
    args = ap.parse_args()
    if args.list:
        for s in SCENES:
            print(f"{s[0]:24s} from {s[2]:5.1f} s for {s[3]:4.1f} s  {' '.join(s[1])}")
        print(f"total {sum(s[3] for s in SCENES):.0f} s")
        return 0
    exe = find_exe(args.exe)
    env, _ = data_folder("coldgold-trailer-appdata")
    out = Path(args.out).resolve()
    frames = out.parent / "trailer_frames"
    clips = out.parent / "trailer_clips"
    frames.mkdir(parents=True, exist_ok=True)
    clear_dir(clips)
    names = [n for n in args.only.split(",") if n]
    scenes = [s for s in SCENES if not names or s[0] in names]
    for s in scenes:
        capture(exe, env, s, args, frames)
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        print("ffmpeg not found: the picture series are in", frames)
        return 0
    made = [c for c in (clip(ffmpeg, s, args, frames, clips) for s in scenes) if c]
    if not made:
        sys.exit("no clips")
    listing = clips / "list.txt"
    listing.write_text("".join(f"file '{c.as_posix()}'\n" for c in made), encoding="utf-8")
    silent = clips / "silent.mp4"
    subprocess.run([ffmpeg, "-y", "-v", "error", "-f", "concat", "-safe", "0", "-i", str(listing), "-c", "copy", str(silent)], check=True)
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", str(silent)], capture_output=True, text=True)
    total = float(probe.stdout.strip())
    music = [ROOT / "assets" / "music" / m for m in MUSIC if (ROOT / "assets" / "music" / m).exists()]
    if music:
        inputs = [x for m in music for x in ("-i", str(m))]
        chain = "[1:a][2:a]acrossfade=d=4[m];" if len(music) > 1 else "[1:a]anull[m];"
        chain += f"[m]atrim=0:{total:.2f},afade=t=in:d=1.5,afade=t=out:st={max(0.0, total - 3.0):.2f}:d=3[a]"
        subprocess.run([ffmpeg, "-y", "-v", "error", "-i", str(silent), *inputs, "-filter_complex", chain, "-map", "0:v", "-map", "[a]",
                        "-c:v", "copy", "-c:a", "aac", "-b:a", "192k", "-shortest", str(out)], check=True)
    else:
        shutil.copyfile(silent, out)
    print(f"trailer: {out} ({total:.0f} s)")
    if not args.keep_frames:
        shutil.rmtree(frames, ignore_errors=True)
        shutil.rmtree(clips, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
