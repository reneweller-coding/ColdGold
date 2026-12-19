#!/usr/bin/env python3
"""
clip_sheets.py - contact sheets of a motion library's clips on Cold Gold's own figure.

    python tools/clip_sheets.py OUTDIR [--lib anim_library3.glb] [--only Name,Name] [--frames 8] [--angles 160,75]
                                [--female] [--exe bin/msvc/ColdGold.exe]

For each clip the game runs once per angle in the pose view (--pose 9 --clip NAME, a hidden window, its own scratch
APPDATA so the player's settings stay untouched), one picture every (length / (frames - 1)) seconds of the clip; the
pictures go into OUTDIR/NAME.png: a row per angle, the clip's second under each picture. One game at a time.
Needs Pillow.
"""

import argparse
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

from PIL import Image, ImageDraw, ImageFont


def clips_of(glb):
    """(name, seconds, extras) of every animation in a GLB, from its JSON alone (the time accessors' max)."""
    data = open(glb, "rb").read()
    n = struct.unpack("<I", data[12:16])[0]
    js = json.loads(data[20 : 20 + n])
    out = []
    for a in js.get("animations", []):
        length = max(js["accessors"][s["input"]].get("max", [0.0])[0] for s in a["samplers"])
        out.append((a.get("name", ""), float(length), a.get("extras", {})))
    return out


def font(size):
    for f in ("arial.ttf", "DejaVuSans.ttf"):
        try:
            return ImageFont.truetype(f, size)
        except OSError:
            pass
    return ImageFont.load_default()


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    repo = os.path.dirname(here)
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out")
    ap.add_argument("--lib", default="anim_library3.glb")
    ap.add_argument("--only", default="")
    ap.add_argument("--frames", type=int, default=8)
    ap.add_argument("--angles", default="160,75")
    ap.add_argument("--female", action="store_true")
    ap.add_argument("--exe", default=os.path.join(repo, "bin", "msvc", "ColdGold.exe"))
    ap.add_argument("--size", default="720x810")
    args = ap.parse_args()

    lib = os.path.join(repo, "assets", "models", "quaternius", args.lib)
    only = {n for n in args.only.split(",") if n}
    clips = [c for c in clips_of(lib) if c[0] != "A_TPose" and (not only or c[0] in only)]
    os.makedirs(args.out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="clipsheets_")
    appdata = os.path.join(work, "appdata")
    os.makedirs(os.path.join(appdata, "ColdGold"), exist_ok=True)
    if args.female:
        with open(os.path.join(appdata, "ColdGold", "settings.ini"), "w", encoding="utf-8") as f:
            f.write("female=1\n")
    env = dict(os.environ, APPDATA=appdata)
    angles = [float(a) for a in args.angles.split(",")]
    W, H = (int(x) for x in args.size.split("x"))
    big, small = font(22), font(16)
    for name, length, extras in clips:
        step = length / max(1, args.frames - 1)
        rows = []
        for ang in angles:
            shot = os.path.join(work, f"{name}_{int(ang)}.png")
            cmd = [args.exe, "--pose", "9", "--clip", name, "--clip-file", args.lib, "--angle", str(ang),
                   "--size", args.size, "--mute", "--screenshot", shot, "--shot-at", "1.5", "--shot-every", f"{step:.4f}",
                   "--quit-after", f"{1.5 + step * args.frames + 0.5:.2f}"]
            subprocess.run(cmd, env=env, cwd=os.path.dirname(args.exe), stdout=subprocess.DEVNULL,
                           stderr=subprocess.DEVNULL, timeout=180)
            row = []
            for k in range(args.frames):
                p = shot.replace(".png", f"_{k:03d}.png")
                row.append(Image.open(p).convert("RGB") if os.path.exists(p) else Image.new("RGB", (W, H), "gray"))
            rows.append(row)
        # The figure fills the middle of the picture: a crop of it, scaled.
        cw, ch = int(W * 0.62), int(H * 0.92)
        tw, th = cw * 2 // 3, ch * 2 // 3
        sheet = Image.new("RGB", (tw * args.frames, 54 + th * len(rows)), (24, 26, 30))
        d = ImageDraw.Draw(sheet)
        src = extras.get("note") or extras.get("prompt") or ""
        d.text((10, 6), f"{name}   {length:.2f} s{'   loop' if '_Loop' in name else ''}", fill=(255, 255, 255), font=big)
        d.text((10, 32), (extras.get("source", "") + (": " + src if src else ""))[:170], fill=(190, 190, 190), font=small)
        for r, row in enumerate(rows):
            for k, im in enumerate(row):
                x0 = (W - cw) // 2
                y0 = (H - ch) // 2
                cell = im.crop((x0, y0, x0 + cw, y0 + ch)).resize((tw, th), Image.LANCZOS)
                sheet.paste(cell, (k * tw, 54 + r * th))
                d.text((k * tw + 6, 54 + r * th + 4), f"{k * step:.2f} s", fill=(20, 20, 20), font=small)
        path = os.path.join(args.out, name + (".female" if args.female else "") + ".png")
        sheet.save(path)
        print(f"{name}: {path}", flush=True)
    shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
