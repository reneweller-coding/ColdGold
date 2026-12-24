#!/usr/bin/env python3
"""Cold Gold: does the snow look like snow? Pictures of every snow sport and light, and the contrast in their snow.

Snow easily turns into one flat white: too bright for the tone curve, lit from all sides, without any structure between
its grain and the hill's shape. This takes one picture of each scene (hidden, no HUD, the same moment every time) and
measures the snow in it.

  python tools/snow_look.py render OUT_DIR [--exe E] [--only jump,downhill] [--jobs 3]
  python tools/snow_look.py report OUT_DIR [--ref OLD_DIR]      (the numbers; with the older ones beside them)
  python tools/snow_look.py compare OLD_DIR NEW_DIR SHEET.jpg [--only ...]     (before and after, side by side)
  python tools/snow_look.py check OUT_DIR [--exe E] [--only ...]    (render a few and fail where the snow is flat; ctest)

The numbers: mid the snow's middle brightness (0..255), span between its 5 % darkest and 5 % brightest, white the share
that is nearly plain white (above 248), fine the change within 8 pixels (its grain and tracks), form the change between
patches of 8 pixels within 64 (ripples, drifts, tracks: the size that is easily missing).
render and check need the graphics card (G:/Tools/Games/gpu_card.py run ...).
"""
import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from store_common import ROOT, data_folder, find_exe, run_game

# name: (arguments, second)
SCENES = {
    "jump": (["--play", "--demo", "--hill", "2"], 15.0),
    "jump_out": (["--play", "--demo", "--hill", "0"], 19.0),
    "downhill": (["--sport", "1", "--demo", "--hill", "0"], 20.0),
    "giant": (["--sport", "4", "--demo", "--hill", "5"], 15.0),
    "slalom": (["--sport", "11", "--demo", "--hill", "0"], 9.0),
    "parallel": (["--sport", "12", "--demo", "--hill", "1"], 9.0),
    "skicross": (["--sport", "13", "--demo", "--hill", "3"], 18.0),
    "sbx": (["--sport", "25", "--demo", "--hill", "0"], 9.0),
    "moguls": (["--sport", "17", "--demo", "--hill", "1"], 9.0),
    "aerials": (["--sport", "16", "--demo", "--hill", "0"], 6.0),
    "bigair": (["--sport", "22", "--demo", "--hill", "0"], 5.0),
    "halfpipe": (["--sport", "23", "--demo", "--hill", "0"], 7.0),
    "slopestyle": (["--sport", "26", "--demo", "--hill", "0"], 9.0),
    "slopestyle_rock": (["--sport", "26", "--demo", "--hill", "5"], 42.0),
    "biathlon": (["--sport", "6", "--demo", "--hill", "0"], 12.0),
    "xcsprint": (["--sport", "21", "--demo", "--hill", "3"], 9.0),
    "skimo": (["--sport", "18", "--demo", "--hill", "0"], 25.5),
    # The other lights.
    "downhill_evening": (["--sport", "1", "--demo", "--hill", "0", "--weather", "1"], 20.0),
    "downhill_snowfall": (["--sport", "1", "--demo", "--hill", "0", "--weather", "3"], 20.0),
    "downhill_changing": (["--sport", "1", "--demo", "--hill", "0", "--weather", "4"], 20.0),
    "downhill_morning": (["--sport", "1", "--demo", "--hill", "0", "--weather", "7"], 20.0),
    "slalom_night": (["--sport", "11", "--demo", "--hill", "2"], 9.0),
    "jump_night": (["--play", "--demo", "--hill", "0", "--weather", "2"], 19.0),
}
# What check looks at, and the least form and span it accepts there and the most white.
CHECKED = {"jump_out": (1.8, 30.0, 0.02), "downhill": (3.2, 40.0, 0.02), "skimo": (3.5, 80.0, 0.02), "aerials": (3.5, 80.0, 0.02)}


def names_of(args, every):
    names = args.only.split(",") if args.only else list(every)
    unknown = [n for n in names if n not in SCENES]
    if unknown:
        sys.exit(f"unknown: {', '.join(unknown)} (known: {', '.join(SCENES)})")
    return names


def measure(path):
    """The snow's numbers in one picture (see the top), or None without enough snow."""
    import numpy as np
    from PIL import Image
    a = np.asarray(Image.open(path).convert("RGB")).astype(float)
    h = a.shape[0]
    a = a[int(h * 0.38):]
    light = a @ [0.2126, 0.7152, 0.0722]
    top, low = a.max(2), a.min(2)
    colour = (top - low) / np.maximum(top, 1.0)
    # Snow is pale, in the shade bluish; pale but dark is a building or a road.
    snow = ((light > 135) & (colour < 0.30)) | ((light > 60) & (colour < 0.55) & (a[:, :, 2] >= top - 1) & (a[:, :, 0] <= a[:, :, 1] + 6))
    values = light[snow]
    if values.size < 0.08 * light.size:
        return None

    def blocks(x, n):
        rows, cols = x.shape[0] // n * n, x.shape[1] // n * n
        return x[:rows, :cols].reshape(rows // n, n, cols // n, n).transpose(0, 2, 1, 3)

    fine = blocks(light, 8)
    whole = blocks(snow, 8).reshape(*fine.shape[:2], -1).mean(2) > 0.97
    grain = fine.reshape(*fine.shape[:2], -1).std(2)[whole]
    # The patches' means, each against the slope of its neighbourhood (a light falling off evenly is no structure).
    means, whole8 = blocks(fine.mean((2, 3)), 8), blocks(whole, 8)
    form = []
    y, x = np.mgrid[0:8, 0:8]
    plane = np.stack([np.ones(64), x.ravel(), y.ravel()], 1)
    for m, w in zip(means.reshape(-1, 64), whole8.reshape(-1, 64)):
        if w.sum() < 40:
            continue
        fit = np.linalg.lstsq(plane[w], m[w], rcond=None)[0]
        form.append(float((m[w] - plane[w] @ fit).std()))
    p5, p50, p95 = np.percentile(values, [5, 50, 95])
    return {"share": snow.mean(), "mid": p50, "span": p95 - p5, "white": float((values > 248).mean()),
            "fine": float(np.median(grain)) if grain.size else 0.0, "form": float(np.median(form)) if form else 0.0}


def render(args, names):
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = find_exe(args.exe)

    def one(name):
        game_args, second = SCENES[name]
        env, data = data_folder(f"coldgold-snow-{name}")
        (data / "settings.ini").write_text("ghost=0\n", encoding="utf-8")
        target = out / f"{name}.png"
        target.unlink(missing_ok=True)
        code = run_game(exe, [*game_args, "--no-hud", "--size", "1280x720", "--graphics", args.graphics, "--lang", "de", "--screenshot", target,
                              "--shot-at", second, "--quit-after", second + 0.5], env, timeout=200, log=out / f"{name}.log")
        print(f"{name:18} exit {code}", flush=True)
        return code == 0 and target.exists()

    with ThreadPoolExecutor(args.jobs) as pool:
        return all(list(pool.map(one, names)))


def report(folder, names, ref=None):
    keys = ("share", "mid", "span", "white", "fine", "form")
    print(f"{'scene':18}" + "".join(f"{k:>8}" for k in keys) + ("   |" + "".join(f"{k:>8}" for k in keys[1:]) + "  (before)" if ref else ""))

    def cells(m, which):
        return "".join(f"{100 * m[k]:7.1f}%" if k in ("share", "white") else f"{m[k]:8.2f}" if k in ("fine", "form") else f"{m[k]:8.0f}" for k in which)

    found = {}
    for name in names:
        path = Path(folder) / f"{name}.png"
        m = measure(path) if path.exists() else None
        found[name] = m
        if not m:
            print(f"{name:18}  {'no snow to speak of' if path.exists() else 'no picture'}")
            continue
        line = f"{name:18}" + cells(m, keys)
        old = Path(ref) / f"{name}.png" if ref else None
        if old and old.exists():
            o = measure(old)
            line += "   |" + cells(o, keys[1:]) if o else ""
        print(line)
    return found


def compare(old, new, sheet, names, width=900):
    from PIL import Image, ImageDraw
    pairs = [n for n in names if (Path(old) / f"{n}.png").exists() and (Path(new) / f"{n}.png").exists()]
    height = width * 9 // 16
    page = Image.new("RGB", (2 * width, len(pairs) * height))
    for i, n in enumerate(pairs):
        for k, folder in enumerate((old, new)):
            im = Image.open(Path(folder) / f"{n}.png").convert("RGB").resize((width, height), Image.LANCZOS)
            ImageDraw.Draw(im).text((8, 6), f"{n} {'vorher' if k == 0 else 'nachher'}", fill="red")
            page.paste(im, (k * width, i * height))
    page.save(sheet, quality=90)
    print(sheet, page.size)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["render", "report", "compare", "check"])
    ap.add_argument("out")
    ap.add_argument("more", nargs="*")
    ap.add_argument("--exe", default=str(ROOT / "bin" / "msvc" / "ColdGold.exe"))
    ap.add_argument("--only", default="")
    ap.add_argument("--ref", default="")
    ap.add_argument("--graphics", default="2")
    ap.add_argument("--jobs", type=int, default=3)
    args = ap.parse_args()
    if args.what == "compare":
        compare(args.out, args.more[0], args.more[1], names_of(args, SCENES))
        return
    names = names_of(args, CHECKED if args.what == "check" else SCENES)
    if args.what in ("render", "check") and not render(args, names):
        sys.exit("a run failed")
    found = report(args.out, names, args.ref or None)
    if args.what == "check":
        bad = []
        for n in names:
            form, span, white = CHECKED.get(n, (1.2, 30.0, 0.05))
            m = found[n]
            if not m or m["form"] < form or m["span"] < span or m["white"] > white:
                bad.append(n)
        if bad:
            sys.exit(f"flat snow: {', '.join(bad)}")


if __name__ == "__main__":
    main()
