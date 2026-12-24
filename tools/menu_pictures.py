#!/usr/bin/env python3
"""Cold Gold: the pictures behind the menu and of the sports' tiles (assets/textures/menu).

One picture of each sport and series, taken from the game itself in its photo mode (no HUD), 1280x800 as JPEG, and one
sheet of small ones for the tiles: at the row and column a sport has in SportGroups (src/Game.h).

  python tools/menu_pictures.py scout OUT_DIR [--only slalom,...] [--every 2] [--from 4] [--to 20]
                                            (a series of each scene as a contact sheet, to find its moment)
  python tools/menu_pictures.py render OUT_DIR [--only slalom,...]     (the chosen moments as PNG)
  python tools/menu_pictures.py build OUT_DIR                          (the PNGs into assets/textures/menu)

The runs are hidden and use their own settings folder (tools/store_common.py). The demo plays the same run every time, so
a moment found once comes again. render and scout need the graphics card (G:/Tools/Games/gpu_card.py run ...).
"""
import argparse
import math
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from store_common import ROOT, data_folder, find_exe, run_game

# name: (arguments, second, focus of the tile's cut: x, y in 0..1, its width as a share of the picture)
SCENES = {
    "jump": (["--play", "--demo", "--hill", "2"], 15.0, 0.51, 0.55, 0.42),
    "nordic": (["--sport", "21", "--demo", "--hill", "2"], 8.0, 0.47, 0.58, 0.45),
    "xcsprint": (["--sport", "21", "--demo", "--hill", "3"], 6.0, 0.46, 0.57, 0.45),
    "biathlon": (["--sport", "6", "--demo", "--hill", "4"], 3.0, 0.44, 0.57, 0.48),
    "skimo": (["--sport", "18", "--demo", "--hill", "0"], 25.5, 0.32, 0.62, 0.52),
    "downhill": (["--sport", "1", "--demo", "--weather", "1"], 24.0, 0.51, 0.48, 0.34),
    "giant": (["--sport", "4", "--demo", "--hill", "5"], 15.0, 0.52, 0.5, 0.4),
    "slalom": (["--sport", "11", "--demo", "--weather", "2"], 9.0, 0.53, 0.56, 0.4),
    "parallel": (["--sport", "12", "--demo", "--hill", "1"], 9.0, 0.6, 0.56, 0.68),
    "skicross": (["--sport", "13", "--demo", "--hill", "3"], 18.0, 0.68, 0.5, 0.64),
    "moguls": (["--sport", "17", "--demo", "--hill", "1"], 9.0, 0.51, 0.56, 0.42),
    "aerials": (["--sport", "16", "--demo", "--hill", "2"], 11.6, 0.52, 0.48, 0.42),
    "halfpipe": (["--sport", "23", "--demo", "--hill", "2"], 9.0, 0.52, 0.6, 0.55),
    "bigair": (["--sport", "22", "--demo", "--hill", "0"], 8.4, 0.62, 0.32, 0.42),
    "slopestyle": (["--sport", "26", "--demo", "--hill", "5"], 42.0, 0.54, 0.44, 0.36),
    "sbx": (["--sport", "25", "--demo", "--hill", "0"], 9.0, 0.52, 0.6, 0.52),
    "bob": (["--sport", "2", "--demo", "--hill", "3"], 6.0, 0.56, 0.62, 0.78),
    "skeleton": (["--sport", "5", "--demo", "--hill", "2"], 6.0, 0.475, 0.6, 0.42),
    "luge": (["--sport", "9", "--demo", "--hill", "9"], 3.0, 0.56, 0.6, 0.55),
    "speedskate": (["--sport", "14", "--demo", "--hill", "6"], 6.0, 0.4, 0.56, 0.45),
    "shorttrack": (["--sport", "15", "--demo", "--hill", "12"], 9.0, 0.62, 0.58, 0.62),
    "figureskating": (["--sport", "27", "--demo", "--hill", "4"], 25.5, 0.48, 0.58, 0.45),
    "curling": (["--sport", "3", "--demo", "--hill", "5"], 3.0, 0.38, 0.52, 0.6),
    "eisstock": (["--sport", "19", "--demo", "--hill", "5"], 9.0, 0.52, 0.42, 0.7),
    # The series: no photo mode there, the captions left out.
    "career": (["--podium", "--no-hud"], 13.0, 0.5, 0.5, 0.6),
    "season": (["--podium", "--no-hud", "--podium-team", "3"], 14.7, 0.5, 0.5, 0.6),
    "games": (["--opening", "--no-hud"], 41.5, 0.5, 0.5, 0.6),
    "party": (["--sport", "3", "--demo", "--hill", "2"], 20.5, 0.5, 0.5, 0.6),
}
# The sheet: the tiles' rows and columns (SportGroups in src/Game.h).
TILES = [["jump", "downhill", "moguls", "halfpipe", "bob", "speedskate"],
         ["nordic", "giant", "aerials", "bigair", "skeleton", "shorttrack"],
         ["xcsprint", "slalom", None, "slopestyle", "luge", "figureskating"],
         ["biathlon", "parallel", None, "sbx", None, "curling"],
         ["skimo", "skicross", None, None, None, "eisstock"]]
TILE = (256, 144)
SERIES = {"career", "season", "games"}
# Cuts of the big picture: left, top, width as shares (the backdrop's writing would stand behind the page's title).
CUTS = {"career": (0.0, 0.16, 0.84), "season": (0.14, 0.275, 0.72)}


def names_of(args):
    names = [n for n in args.only.split(",") if n] if args.only else list(SCENES)
    unknown = [n for n in names if n not in SCENES]
    if unknown:
        sys.exit("unknown: " + ", ".join(unknown))
    return names


def shot(exe, name, game_args, second, target, size, every=0.0, until=0.0):
    """One hidden run with a settings folder of its own (several run beside each other)."""
    env, data = data_folder(f"coldgold-menupic-{name}")
    (data / "settings.ini").write_text("ghost=0\n", encoding="utf-8")   # no ghost of an earlier run beside the athlete
    base = ["--size", size, "--graphics", "2", "--lang", "de", *game_args]
    log = target.with_suffix(".log")
    if every > 0.0:
        return run_game(exe, [*base, "--screenshot", target, "--shot-at", second, "--shot-every", every, "--quit-after", until], env, log=log)
    if name in SERIES:
        return run_game(exe, [*base, "--screenshot", target, "--shot-at", second, "--quit-after", second + 1.0], env, log=log)
    photos = data / "photos"
    if photos.exists():
        for f in photos.glob("*.png"):
            f.unlink()
    code = run_game(exe, [*base, "--photo-at", second, "--quit-after", second + 4.0], env, log=log)
    got = sorted(photos.glob("*.png"))
    if got:
        target.write_bytes(got[-1].read_bytes())
    return code


def scout(args):
    from PIL import Image, ImageDraw
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = find_exe(args.exe)

    def one(name):
        first, last = (args.first, args.last)
        for f in out.glob(f"{name}_*.png"):
            f.unlink()
        shot(exe, name, SCENES[name][0], first, out / f"{name}.png", "640x400", args.every, last)
        pics = sorted(out.glob(f"{name}_*.png"))
        cols = 4
        if not pics:
            print("no pictures:", name)
            return
        sheet = Image.new("RGB", (cols * 480, ((len(pics) + cols - 1) // cols) * 300), "black")
        for i, p in enumerate(pics):
            im = Image.open(p).convert("RGB").resize((480, 300), Image.LANCZOS)
            ImageDraw.Draw(im).text((6, 284), f"{name} {first + i * args.every:.1f} s", fill="yellow")
            sheet.paste(im, ((i % cols) * 480, (i // cols) * 300))
            p.unlink()
        sheet.save(out / f"sheet_{name}.jpg", quality=85)
        print(name, len(pics), flush=True)

    with ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(one, names_of(args)))


def render(args):
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = find_exe(args.exe)

    def one(name):
        a, second = SCENES[name][:2]
        code = shot(exe, name, a, second, out / f"{name}.png", "1920x1200" if name in CUTS else "1280x800")
        print(name, code, (out / f"{name}.png").exists(), flush=True)

    with ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(one, names_of(args)))


def build(args):
    from PIL import Image, ImageStat
    src = Path(args.out).resolve()
    dst = ROOT / "assets" / "textures" / "menu"
    dst.mkdir(parents=True, exist_ok=True)
    missing = []
    for name in names_of(args):
        p = src / f"{name}.png"
        if not p.exists():
            missing.append(name)
            continue
        im = Image.open(p).convert("RGB")
        if name in CUTS:
            x, y, w = CUTS[name]
            im = im.crop((round(x * im.width), round(y * im.height), round((x + w) * im.width), round((y + w) * im.height)))
        if im.size != (1280, 800):
            im = im.resize((1280, 800), Image.LANCZOS)
        im.save(dst / f"{name}.jpg", quality=86, optimize=True)
    sheet = Image.new("RGB", (TILE[0] * len(TILES[0]), TILE[1] * len(TILES)), (20, 32, 54))
    for r, row in enumerate(TILES):
        for c, name in enumerate(row):
            p = dst / f"{name}.jpg" if name else None
            if not p or not p.exists():
                continue
            im = Image.open(src / f"{name}.png" if (src / f"{name}.png").exists() else p).convert("RGB")
            _, _, fx, fy, share = SCENES[name]
            w = im.width * share
            h = w * TILE[1] / TILE[0]
            x = min(max(fx * im.width - w / 2, 0), im.width - w)
            y = min(max(fy * im.height - h / 2, 0), im.height - h)
            tile = im.resize(TILE, Image.LANCZOS, box=(x, y, x + w, y + h))
            # A dark one lighter: small, and half below its name's shade.
            mean = ImageStat.Stat(tile.convert("L")).mean[0]
            if mean < 118:
                gamma = max(0.55, math.log(118 / 255) / math.log(max(mean, 8) / 255))
                tile = tile.point([round(255 * (v / 255) ** gamma) for v in range(256)] * 3)
            sheet.paste(tile, (c * TILE[0], r * TILE[1]))
    sheet.save(dst / "tiles.jpg", quality=90, optimize=True)
    print(f"{len(list(dst.glob('*.jpg')))} pictures, {sum(f.stat().st_size for f in dst.glob('*.jpg')) / 1e6:.1f} MB; missing: {', '.join(missing) or 'none'}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["scout", "render", "build"])
    ap.add_argument("out")
    ap.add_argument("--exe", default=str(ROOT / "bin" / "msvc" / "ColdGold.exe"))
    ap.add_argument("--only", default="")
    ap.add_argument("--every", type=float, default=2.0)
    ap.add_argument("--from", dest="first", type=float, default=4.0)
    ap.add_argument("--to", dest="last", type=float, default=28.0)
    ap.add_argument("--jobs", type=int, default=3)
    args = ap.parse_args()
    {"scout": scout, "render": render, "build": build}[args.what](args)


if __name__ == "__main__":
    main()
