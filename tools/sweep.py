#!/usr/bin/env python3
"""Cold Gold: the visual regression sweep.

Renders a fixed set of pictures with the game's own `--sweep` mode into a folder, every discipline at two places
(start, middle, finish; one more run in English at 1280x720) and every menu page (German and English, 1280x800 and
1280x720). The runs are hidden (no window on the screen) and use their own settings folder, so nothing of yours is touched.

  python tools/sweep.py render OUT_DIR [--exe build/msvc/Release/ColdGold.exe] [--sets menus,downhill,...] [--langs fr,it,no]
  python tools/sweep.py compare REF_DIR NEW_DIR [--out report_dir] [--threshold 0.015]
  python tools/sweep.py update REF_DIR NEW_DIR      (the new pictures become the reference)
  python tools/sweep.py check OUT_DIR [--sets ...]  (a few sets, each picture checked by itself: the ctest bild_kurz)

`render --langs` renders the menus and each discipline's HUD run (start, middle, finish at 1280x720) in the translated
languages instead of German and English (the menus at both sizes); the English texts their tables lack are collected in
OUT_DIR/_lang_missing.tsv (language, text).

`render` runs one process per set (the menus, then each discipline), so a crash costs one set and the sweep goes on;
a set that crashed or wrote no pictures is listed at the end and makes the exit code 1.

`compare` is perceptual: both pictures are shrunk and blurred, so the shimmer of snow, a few pixels of text and the small
differences of a run (the crowds, the field) do not count; a picture counts as changed when more than THRESHOLD of its area
(default 3 %) differs clearly, or its mean difference is large. It writes report.csv and contact sheets of the changed,
new and missing pictures (reference, new, difference) into the report folder. Exit code 1 when something changed.
"""
import argparse
import csv
import os
import subprocess
import sys
import tempfile
from pathlib import Path

SETS = ["menus", "jump", "downhill", "giant", "bob", "skeleton", "luge", "curling", "biathlon", "slalom", "parallel", "skicross",
        "speedskate", "shorttrack", "aerials", "moguls", "skimo", "eisstock", "xcsprint", "bigair", "halfpipe", "sbx",
        "slopestyle", "figureskating"]


def render(args) -> int:
    out = Path(args.out_dir).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = Path(args.exe).resolve()
    appdata = Path(tempfile.gettempdir()) / "coldgold-sweep-appdata"
    (appdata / "ColdGold").mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, APPDATA=str(appdata), XDG_DATA_HOME=str(appdata), HOME=os.environ.get("HOME", str(appdata)))
    sets = args.sets.split(",") if args.sets else SETS
    langs = [l for l in getattr(args, "langs", "").split(",") if l] or [None]
    if langs != [None]:
        env["COLDGOLD_LANG_LOG"] = str(out / "_lang_missing.tsv")
    # Texts wider than the panel they stand on (Ui.cpp), collected over all sets.
    fit = out / "_too_wide.tsv"
    fit.unlink(missing_ok=True)
    env["COLDGOLD_FIT_LOG"] = str(fit)
    failed = []
    for lang in langs:
        for name in sets:
            before = len(list(out.glob("*.png")))
            tag = f"{name}_{lang}" if lang else name
            log = out / f"_{tag}.log"
            cmd = [str(exe), "--sweep", str(out), "--sweep-set", name, "--mute"] + (["--lang", lang] if lang else [])
            with open(log, "w", encoding="utf-8") as f:
                try:
                    r = subprocess.run(cmd, env=env, stdout=f, stderr=subprocess.STDOUT, timeout=args.timeout)
                    code = r.returncode
                except subprocess.TimeoutExpired:
                    code = -1
            made = len(list(out.glob("*.png"))) - before
            print(f"{tag:15s} exit {code:3d}  {made:3d} pictures new or rewritten")
            if code != 0 or made == 0:
                failed.append(tag)
    if fit.exists():
        print(len(fit.read_text(encoding="utf-8").splitlines()), "texts wider than their panel:", fit)
    if failed:
        print("FAILED sets:", ", ".join(failed))
    return 1 if failed else 0


def load_small(path: Path):
    """The picture as float RGB, shrunk 4x by averaging and blurred a little (what the eye compares)."""
    import numpy as np
    from PIL import Image
    from scipy.ndimage import gaussian_filter
    im = Image.open(path).convert("RGB")
    w, h = im.size
    im = im.resize((max(1, w // 4), max(1, h // 4)), Image.BOX)
    a = np.asarray(im, dtype=np.float32)
    return gaussian_filter(a, sigma=(1.2, 1.2, 0))


def compare(args) -> int:
    import numpy as np
    from PIL import Image, ImageDraw
    ref, new = Path(args.ref_dir), Path(args.new_dir)
    report = Path(args.out) if args.out else new / "_report"
    report.mkdir(parents=True, exist_ok=True)
    names_ref = {p.name for p in ref.glob("*.png")}
    names_new = {p.name for p in new.glob("*.png")}
    rows, changed = [], []
    for name in sorted(names_ref | names_new):
        if name not in names_ref:
            rows.append((name, "", "", "new"))
            changed.append((name, "new", 0.0))
            continue
        if name not in names_new:
            rows.append((name, "", "", "missing"))
            changed.append((name, "missing", 0.0))
            continue
        a, b = load_small(ref / name), load_small(new / name)
        if a.shape != b.shape:
            rows.append((name, "", "", "size"))
            changed.append((name, "size", 1.0))
            continue
        d = np.abs(a - b).max(axis=2)                 # the biggest channel difference per pixel, 0..255
        frac = float((d > 24.0).mean())               # the share of the picture that differs clearly
        mean = float(d.mean())
        status = "changed" if frac > args.threshold or mean > 6.0 else "same"
        rows.append((name, f"{frac:.4f}", f"{mean:.2f}", status))
        if status != "same":
            changed.append((name, status, frac))
    with open(report / "report.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["picture", "area_changed", "mean_difference", "status"])
        w.writerows(rows)
    print(f"{len(names_ref & names_new)} compared, {sum(1 for r in rows if r[3] == 'same')} same, {len(changed)} changed/new/missing")
    for name, status, frac in sorted(changed, key=lambda c: -c[2])[:40]:
        print(f"  {status:8s} {frac*100:5.1f} %  {name}")
    # The contact sheets: per changed picture three tiles, reference | new | difference (red where it differs), 12 to a sheet.
    tile_w, tile_h = 420, 262
    sheets = []
    cur, y = None, 0
    for name, status, _ in sorted(changed, key=lambda c: -c[2]):
        if cur is None or y + tile_h + 18 > cur.size[1]:
            cur = Image.new("RGB", (tile_w * 3, (tile_h + 18) * 4), (24, 24, 28))
            sheets.append(cur)
            y = 0
        dr = ImageDraw.Draw(cur)
        dr.text((6, y + 3), f"{status}: {name}", fill=(255, 220, 120))
        y += 18
        tiles = [None, None, None]
        if (ref / name).exists():
            tiles[0] = Image.open(ref / name).convert("RGB").resize((tile_w, tile_h))
        if (new / name).exists():
            tiles[1] = Image.open(new / name).convert("RGB").resize((tile_w, tile_h))
        if tiles[0] is not None and tiles[1] is not None:
            diff = np.abs(np.asarray(tiles[0], dtype=np.int16) - np.asarray(tiles[1], dtype=np.int16)).max(axis=2)
            heat = np.zeros((tile_h, tile_w, 3), dtype=np.uint8)
            heat[..., 0] = np.clip(diff * 3, 0, 255)
            heat[..., 1] = np.asarray(tiles[1].convert("L"), dtype=np.uint8) // 4
            tiles[2] = Image.fromarray(heat)
        for k, t in enumerate(tiles):
            if t is not None:
                cur.paste(t, (k * tile_w, y))
        y += tile_h
    for i, s in enumerate(sheets):
        s.save(report / f"changed_{i + 1:02d}.png")
    if sheets:
        print(f"contact sheets: {report}/changed_01.png ... ({len(sheets)})")
    return 1 if changed else 0


def update(args) -> int:
    ref, new = Path(args.ref_dir), Path(args.new_dir)
    ref.mkdir(parents=True, exist_ok=True)
    n = 0
    for p in new.glob("*.png"):
        (ref / p.name).write_bytes(p.read_bytes())
        n += 1
    print(f"{n} pictures copied into {ref}")
    return 0


def check(args) -> int:
    """A quick look without a reference: renders a few sets fresh and fails on a picture that is broken in itself - nearly
    one colour (black, white, a missing scene), far too dark or too bright, of the wrong size, or the same as the one
    before it (a frozen frame). It runs as the ctest `bild_kurz`; the full comparison against a reference stays `compare`."""
    import numpy as np
    from PIL import Image
    out = Path(args.out_dir).resolve()
    if out.exists():
        for f in out.glob("*.png"):
            f.unlink()
    code = render(args)
    pictures = sorted(out.glob("*.png"))
    bad = []
    last = None
    for p in pictures:
        im = Image.open(p).convert("RGB")
        a = np.asarray(im, dtype=np.float32) / 255.0
        lum = a @ np.array([0.2126, 0.7152, 0.0722], dtype=np.float32)
        mean, spread = float(lum.mean()), float(lum.std())
        size = p.stem.rsplit("_", 1)[-1] if p.stem.startswith("menu_") else ""
        reasons = []
        if spread < 0.03:
            reasons.append(f"nearly one colour (spread {spread:.3f})")
        if not 0.04 < mean < 0.96:
            reasons.append(f"brightness {mean:.2f}")
        if size and "x" in size and size != f"{im.width}x{im.height}":
            reasons.append(f"size {im.width}x{im.height}, wanted {size}")
        if last is not None and last.shape == a.shape and float(np.abs(last - a).mean()) < 1e-4:
            reasons.append("the same as the picture before")
        last = a
        if reasons:
            bad.append(f"{p.name}: " + "; ".join(reasons))
    for line in bad:
        print("BAD", line)
    print(f"{len(pictures)} pictures looked at, {len(bad)} bad")
    return 1 if code or bad or not pictures else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("render")
    r.add_argument("out_dir")
    r.add_argument("--exe", default="build/msvc/Release/ColdGold.exe")
    r.add_argument("--sets", default="")
    r.add_argument("--timeout", type=int, default=1800)
    r.add_argument("--langs", default="", help="translated languages to render instead of German and English (fr,it,no)")
    c = sub.add_parser("compare")
    c.add_argument("ref_dir")
    c.add_argument("new_dir")
    c.add_argument("--out", default="")
    c.add_argument("--threshold", type=float, default=0.03)
    u = sub.add_parser("update")
    u.add_argument("ref_dir")
    u.add_argument("new_dir")
    k = sub.add_parser("check")
    k.add_argument("out_dir")
    k.add_argument("--exe", default="build/msvc/Release/ColdGold.exe")
    k.add_argument("--sets", default="menus,jump,downhill,speedskate,bigair")
    k.add_argument("--timeout", type=int, default=600)
    args = ap.parse_args()
    return {"render": render, "compare": compare, "update": update, "check": check}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
