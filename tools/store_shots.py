#!/usr/bin/env python3
"""Cold Gold: the store screenshots.

Renders a curated set of striking 1920x1080 pictures (chosen sports, venues, weather and moments) with hidden game runs
into dist/store/ (dist/ is not in git).

  python tools/store_shots.py [--out dist/store] [--exe PATH] [--clean] [--only NAME,NAME] [--lang de|en] [--size 1920x1080]
  python tools/store_shots.py --scout NAME [--scout-every 3] [--scout-length 60]    (a series of one scene, to find its moment)
  python tools/store_shots.py --list

--clean takes the picture in the game's photo mode, which hides the HUD, the television bands and the broadcast logo
(the game freezes at the moment, the picture is saved from the free camera's first frame, which is the sport's own camera).
The game has no separate switch for a clean view, so this is it; scenes that are no sport scene (menus, ceremonies) stay as
they are. Every run is hidden and uses its own settings folder; nothing of yours is touched or saved.

Each scene is (file name, game arguments, game second of the picture, clean possible[, environment]). The seconds are
game time: the demo plays the same run every time, so a moment found with --scout comes again. Adjust the table when a
sport changes. The environment holds the game's switches for looking at things (COLDGOLD_FALL: the athlete falls after
so many seconds; COLDGOLD_REPLAY_CAM: the replay's first camera).
"""
import argparse
import shutil
import sys
from pathlib import Path

from store_common import ROOT, clear_dir, data_folder, find_exe, run_game

# (name, arguments, second, clean-capable[, environment])
SCENES = [
    ("jump_night_flight", ["--play", "--demo", "--hill", "9", "--weather", "2"], 9.0, True),
    ("jump_flying_hill", ["--play", "--demo", "--hill", "2"], 15.0, True),
    ("downhill_sunset", ["--sport", "1", "--demo", "--weather", "1"], 24.0, True),
    ("giant_slalom_sunset", ["--sport", "4", "--demo", "--hill", "5"], 15.0, True),
    ("slalom_night", ["--sport", "11", "--demo", "--weather", "2"], 9.0, True),
    ("skicross", ["--sport", "13", "--demo", "--hill", "3"], 18.0, True),
    ("aerials", ["--sport", "16", "--demo", "--hill", "2"], 11.6, True),
    ("ski_mountaineering_start", ["--sport", "18", "--demo", "--hill", "2"], 3.0, True),
    ("biathlon_night_stadium", ["--sport", "6", "--demo", "--hill", "4"], 3.0, True),
    ("cross_country_sprint", ["--sport", "21", "--demo", "--hill", "3"], 6.0, True),
    ("big_air_night", ["--sport", "22", "--demo", "--hill", "0"], 8.4, True),
    ("halfpipe", ["--sport", "23", "--demo", "--hill", "2"], 9.0, True),
    ("bobsleigh_start", ["--sport", "2", "--demo", "--hill", "3"], 6.0, True),
    ("luge_night_start", ["--sport", "9", "--demo", "--hill", "9"], 3.0, True),
    ("speed_skating_hall", ["--sport", "14", "--demo", "--hill", "6"], 6.0, True),
    ("short_track_sunset", ["--sport", "15", "--demo", "--hill", "12"], 9.0, True),
    ("curling", ["--sport", "3", "--demo", "--hill", "5"], 3.0, True),
    ("eisstock", ["--sport", "19", "--demo", "--hill", "5"], 9.0, True),
    ("team_podium", ["--podium", "--podium-team", "3"], 3.0, False),
    ("title_menu", [], 3.0, False),
    # Round 6: the new sports, a fall, a celebration (kiss and cry), the drone's replay, the opening.
    ("snowboard_cross", ["--sport", "25", "--demo", "--hill", "0"], 9.0, True),
    ("slopestyle_sunrise", ["--sport", "26", "--demo", "--hill", "5"], 42.0, True),
    ("figure_skating_glacier_lake", ["--sport", "27", "--demo", "--hill", "9"], 12.0, True),
    ("downhill_fall", ["--sport", "1", "--demo", "--hill", "0"], 14.0, True, {"COLDGOLD_FALL": "10"}),
    ("kiss_and_cry_celebration", ["--sport", "27", "--demo", "--hill", "0"], 72.0, True),
    ("replay_drone_jump", ["--play", "--demo", "--hill", "9", "--weather", "2", "--replay"], 39.0, False, {"COLDGOLD_REPLAY_CAM": "drone"}),
    ("opening_ceremony", ["--opening"], 40.0, False),
]


def scene_env(env, scene):
    """The game's environment for a scene: the common one with the scene's own switches."""
    return dict(env, **scene[4]) if len(scene) > 4 else env


def one(exe, env, data, scene, args, out, clean):
    name, game_args, second, can_clean = scene[:4]
    env = scene_env(env, scene)
    log = out / f"_{name}.log"
    target = out / f"{name}.png"
    photos = data / "photos"
    base = ["--size", args.size, "--graphics", "2", "--lang", args.lang, *game_args]
    if clean and can_clean:
        clear_dir(photos)
        code = run_game(exe, [*base, "--photo-at", second, "--quit-after", second + 4.0], env, log=log, timeout=300)
        got = sorted(photos.glob("*.png"))
        if got:
            shutil.copyfile(got[-1], target)
    else:
        code = run_game(exe, [*base, "--screenshot", target, "--shot-at", second, "--quit-after", second + 3.0], env, log=log, timeout=300)
    ok = target.exists()
    print(f"{name:26s} exit {code:3d}  {'ok' if ok else 'NO PICTURE'}")
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--out", default=str(ROOT / "dist" / "store"))
    ap.add_argument("--exe", default=None)
    ap.add_argument("--clean", action="store_true", help="HUD-free pictures from the photo mode")
    ap.add_argument("--only", default="", help="comma-separated scene names")
    ap.add_argument("--lang", default="en", choices=["de", "en"])
    ap.add_argument("--size", default="1920x1080")
    ap.add_argument("--list", action="store_true")
    ap.add_argument("--scout", default="", help="a series of this scene instead of the one picture")
    ap.add_argument("--scout-every", type=float, default=3.0)
    ap.add_argument("--scout-length", type=float, default=60.0)
    args = ap.parse_args()
    if args.list:
        for s in SCENES:
            print(f"{s[0]:26s} at {s[2]:5.1f} s  {' '.join(s[1])}")
        return 0
    exe = find_exe(args.exe)
    env, data = data_folder()
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    if args.scout:
        scene = next((s for s in SCENES if s[0] == args.scout), None)
        if not scene:
            sys.exit("unknown scene (see --list)")
        folder = out / "scout"
        folder.mkdir(exist_ok=True)
        run_game(exe, ["--size", args.size, "--graphics", "2", "--lang", args.lang, *scene[1], "--screenshot", folder / f"{scene[0]}.png",
                       "--shot-at", args.scout_every, "--shot-every", args.scout_every, "--quit-after", args.scout_length],
                 scene_env(env, scene), log=folder / f"_{scene[0]}.log", timeout=1200)
        print("series in", folder)
        return 0
    names = [n for n in args.only.split(",") if n]
    failed = [s[0] for s in SCENES if (not names or s[0] in names) and not one(exe, env, data, s, args, out, args.clean)]
    if failed:
        print("FAILED:", ", ".join(failed))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
