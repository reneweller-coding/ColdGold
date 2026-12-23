#!/usr/bin/env python3
"""Cold Gold: the motion test bench.

Runs every sport's demo hidden (COLDGOLD_BENCH, src/MotionProbe.cpp), looks at the athlete from behind, left, in front
and right, and measures from his joints, frame by frame:

  knee    how far the bent knee points away from the foot (degrees, about the leg's axis; + inward). A knee in a ski
          boot follows the boot: more than some 25 degrees looks broken.
  slide   how fast a foot moves over the ground while it stands on it (m/s), for the sports on foot
  jerks   frames in which a joint leaves its path by more than 7 cm at once (a jump in the motion)
  stretch how far a limb's length leaves its usual one (per cent; a joint torn off)

  python tools/motion_bench.py run OUT_DIR [--only slalom,...] [--exe PATH] [--jobs 5]     (needs the graphics card)
  python tools/motion_bench.py report OUT_DIR [--only ...] [--events]                      (measures again, no runs)

OUT_DIR gets NAME.csv, sheet_NAME.jpg (a row a moment, a column a side) and report.txt.
"""
import argparse
import csv
import math
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from store_common import ROOT, data_folder, find_exe, run_game

# name: (arguments, first picture, seconds between the moments, end, on foot)
RUNS = {
    "jump": (["--play", "--demo", "--hill", "1"], 3.0, 3.5, 25.0, False),
    "downhill": (["--sport", "1", "--demo"], 8.0, 3.0, 26.0, False),
    "giant": (["--sport", "4", "--demo"], 6.0, 2.1, 22.0, False),
    "slalom": (["--sport", "11", "--demo"], 6.0, 1.7, 20.0, False),
    "parallel": (["--sport", "12", "--demo"], 6.0, 1.7, 20.0, False),
    "skicross": (["--sport", "13", "--demo"], 5.0, 2.6, 24.0, False),
    "moguls": (["--sport", "17", "--demo"], 5.0, 2.1, 22.0, False),
    "aerials": (["--sport", "16", "--demo"], 6.0, 1.7, 20.0, False),
    "halfpipe": (["--sport", "23", "--demo"], 5.0, 2.1, 22.0, False),
    "bigair": (["--sport", "22", "--demo"], 4.0, 1.7, 18.0, False),
    "slopestyle": (["--sport", "26", "--demo"], 6.0, 2.6, 26.0, False),
    "sbx": (["--sport", "25", "--demo"], 5.0, 2.6, 24.0, False),
    "bob": (["--sport", "2", "--demo"], 3.0, 1.1, 14.0, True),
    "skeleton": (["--sport", "5", "--demo"], 3.0, 1.1, 14.0, True),
    "luge": (["--sport", "9", "--demo"], 2.0, 1.6, 14.0, False),
    "speedskate": (["--sport", "14", "--demo"], 5.0, 2.1, 22.0, False),
    "shorttrack": (["--sport", "15", "--demo"], 5.0, 2.1, 22.0, False),
    "figureskating": (["--sport", "27", "--demo"], 8.0, 3.1, 30.0, False),
    "curling": (["--sport", "3", "--demo"], 3.0, 2.6, 24.0, False),
    "eisstock": (["--sport", "19", "--demo"], 3.0, 2.6, 24.0, True),
    "biathlon": (["--sport", "6", "--demo"], 4.0, 3.1, 28.0, False),
    "xcsprint": (["--sport", "21", "--demo"], 5.0, 2.1, 22.0, False),
    "skimo": (["--sport", "18", "--demo"], 5.0, 2.6, 26.0, False),
}
JERK = 0.08   # m a picture and picture: at the bench's 60 pictures a second 30 g
JOINTS = ["pelvis", "neck_01", "Head", "thigh_l", "calf_l", "foot_l", "ball_l", "thigh_r", "calf_r", "foot_r", "ball_r", "upperarm_l",
          "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r"]
SOLES = ["sole_l", "sole_r"]
LIMBS = [("thigh_l", "calf_l"), ("calf_l", "foot_l"), ("thigh_r", "calf_r"), ("calf_r", "foot_r"), ("upperarm_l", "lowerarm_l"), ("lowerarm_l", "hand_l"),
         ("upperarm_r", "lowerarm_r"), ("lowerarm_r", "hand_r")]


def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def add(a, b, k=1.0):
    return (a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def length(a):
    return math.sqrt(dot(a, a))


def unit(a):
    n = length(a)
    return (a[0] / n, a[1] / n, a[2] / n) if n > 1e-9 else (0.0, 0.0, 0.0)


def share(values, p):
    v = sorted(values)
    return v[min(len(v) - 1, int(p * len(v)))] if v else float("nan")


def read(path):
    """The frames in stretches of the same figure without a gap: [(time, dt, {joint: point})]."""
    parts, last = [], None
    with open(path, newline="", encoding="utf-8") as f:
        for row in csv.DictReader(f):
            try:
                frame = int(row["frame"])
                at = {j: (float(row[j + "_x"]), float(row[j + "_y"]), float(row[j + "_z"])) for j in JOINTS + SOLES if j + "_x" in row}
                item = (float(row["time"]), float(row["dt"]), at)
            except (TypeError, ValueError):
                continue   # the last line, cut off
            if last is None or frame != last[0] + 1 or row["figure"] != last[1]:
                parts.append([])
            parts[-1].append(item)
            last = (frame, row["figure"])
    return [p for p in parts if len(p) > 8]


def in_hips(at):
    """The joints against the hips, in the hips' own frame (left, up the back, forward)."""
    p = at["pelvis"]
    left = unit(sub(at["thigh_l"], at["thigh_r"]))
    up = sub(at["neck_01"], p)
    up = unit(add(up, left, -dot(up, left)))
    fwd = cross(left, up)
    return {j: tuple(dot(sub(at[j], p), a) for a in (left, up, fwd)) for j in JOINTS}


def knee_twist(at, side):
    """The bent knee's direction against the foot's, about the axis from the ankle to the hip (degrees, + inward)."""
    hip, knee, ankle, ball = (at[n + side] for n in ("thigh_", "calf_", "foot_", "ball_"))
    axis = unit(sub(hip, ankle))
    k = sub(knee, ankle)
    bend = add(k, axis, -dot(k, axis))
    foot = sub(at.get("sole_" + side, ball), ankle)   # along the sole (an older record: towards the ball, 26 degrees down)
    toe = add(foot, axis, -dot(foot, axis))
    if length(bend) < 0.08 or length(toe) < 0.6 * length(foot):
        return None   # a straight leg, a foot more along the leg than across it (someone seated): nothing to tell
    b, t = unit(bend), unit(toe)
    angle = math.degrees(math.atan2(dot(cross(t, b), axis), dot(t, b)))
    # About an axis that points up, to the left is +: inward for the right leg.
    return angle if side == "r" else -angle


def measure(path, on_foot):
    parts = read(path)
    if not parts:
        return None
    twist, worst, slides, jerks, stretch = [], (0.0, 0.0, ""), [], [], (0.0, 0.0, "")
    usual = {l: share([length(sub(at[l[0]], at[l[1]])) for p in parts for _, _, at in p[::5]], 0.5) for l in LIMBS}
    for p in parts:
        for t, _, at in p:
            for side in "lr":
                a = knee_twist(at, side)
                if a is None:
                    continue
                twist.append(a)
                if abs(a) > abs(worst[0]):
                    worst = (a, t, side)
            for l in LIMBS:
                if usual[l] > 0.05:
                    off = abs(length(sub(at[l[0]], at[l[1]])) / usual[l] - 1.0) * 100.0
                    if off > stretch[0]:
                        stretch = (off, t, l[0])
        # The jerks: against the hips, what a joint's step differs from the mean of its neighbours' steps (told in the
        # world and turning with the hips, the smaller counts: a spin is no jerk).
        rel = [{j: sub(at[j], at["pelvis"]) for j in JOINTS} for _, _, at in p]
        own = [in_hips(at) for _, _, at in p]
        for i in range(2, len(p) - 2):
            for j in JOINTS[1:]:
                bend = min(length(sub(add(r[i + 1][j], r[i - 1][j]), add(r[i][j], r[i][j]))) for r in (rel, own))
                if bend > JERK and not (jerks and p[i][0] - jerks[-1][0] < 0.12):
                    jerks.append((p[i][0], j, bend))
        if on_foot:
            for side in "lr":
                y = [at["ball_" + side][1] for _, _, at in p]
                for i in range(12, len(p) - 12):
                    if y[i] > min(y[i - 12:i + 13]) + 0.02:
                        continue
                    a, b = p[i - 1][2]["ball_" + side], p[i + 1][2]["ball_" + side]
                    dt = p[i][1] + p[i + 1][1]
                    slides.append(math.hypot(b[0] - a[0], b[2] - a[2]) / max(dt, 1e-3))
    seconds = sum(dt for p in parts for _, dt, _ in p)
    return {"seconds": seconds, "mid": share(twist, 0.5), "p95": share([abs(a) for a in twist], 0.95), "worst": worst,
            "bad": 100.0 * sum(abs(a) > 25.0 for a in twist) / max(1, len(twist)), "slide": share(slides, 0.5) if slides else None,
            "jerks": jerks, "stretch": stretch}


def names_of(args):
    names = [n for n in args.only.split(",") if n] if args.only else list(RUNS)
    unknown = [n for n in names if n not in RUNS]
    if unknown:
        sys.exit("unknown: " + ", ".join(unknown))
    return names


def report(args):
    out = Path(args.out).resolve()
    lines = [f"{'sport':14} {'sec':>5} {'knee mid':>9} {'p95':>6} {'>25deg':>7} {'worst':>16} {'slide m/s':>10} {'jerks':>6} {'stretch':>16}"]
    for name in names_of(args):
        path = out / f"{name}.csv"
        m = measure(path, RUNS[name][4]) if path.exists() else None
        if not m:
            lines.append(f"{name:14} no figure seen")
            continue
        slide = "" if m["slide"] is None else f"{m['slide']:.2f}"
        worst = f"{m['worst'][0]:.0f} {m['worst'][2]} @{m['worst'][1]:.1f}"
        stretch = f"{m['stretch'][0]:.1f}% @{m['stretch'][1]:.1f}"
        lines.append(f"{name:14} {m['seconds']:5.1f} {m['mid']:9.1f} {m['p95']:6.1f} {m['bad']:6.1f}% {worst:>16} {slide:>10} {len(m['jerks']):6d} {stretch:>16}")
        if args.events:
            for t, j, d in m["jerks"][:12]:
                lines.append(f"{'':16}{t:6.2f} s  {j:11} {d * 100:.0f} cm")
    text = "\n".join(lines)
    (out / "report.txt").write_text(text + "\n", encoding="utf-8")
    print(text)


def run(args):
    from PIL import Image, ImageDraw
    out = Path(args.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = find_exe(args.exe)

    def one(name):
        game_args, first, every, last, _ = RUNS[name]
        first, every, last = args.first or first, args.every or every, args.last or last
        env, data = data_folder(f"coldgold-bench-{name}")
        (data / "settings.ini").write_text("ghost=0\n", encoding="utf-8")
        env["COLDGOLD_BENCH"] = str(out / f"{name}.csv")
        for f in out.glob(f"{name}_*.png"):
            f.unlink()
        code = run_game(exe, [*game_args, "--size", "520x520", "--graphics", "1", "--lang", "de", "--screenshot", out / f"{name}.png", "--shot-at", first,
                              "--shot-every", every, "--quit-after", last], env, timeout=200, log=out / f"{name}.log")
        pics = sorted(out.glob(f"{name}_*.png"))
        pics = pics[:len(pics) // 4 * 4]
        rows = len(pics) // 4
        if rows:
            sheet = Image.new("RGB", (4 * 330, rows * 330), "black")
            for i, p in enumerate(pics):
                im = Image.open(p).convert("RGB").resize((326, 326), Image.LANCZOS)
                if i % 4 == 0:
                    ImageDraw.Draw(im).text((6, 6), f"{name} {first + i // 4 * every:.1f} s", fill="yellow")
                sheet.paste(im, ((i % 4) * 330, (i // 4) * 330))
            sheet.save(out / f"sheet_{name}.jpg", quality=86)
        for p in out.glob(f"{name}_*.png"):
            p.unlink()
        print(f"{name:14} exit {code}, {rows} moments", flush=True)

    with ThreadPoolExecutor(args.jobs) as pool:
        list(pool.map(one, names_of(args)))
    report(args)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("what", choices=["run", "report"])
    ap.add_argument("out")
    ap.add_argument("--exe", default=str(ROOT / "bin" / "msvc" / "ColdGold.exe"))
    ap.add_argument("--only", default="")
    ap.add_argument("--jobs", type=int, default=5)
    ap.add_argument("--from", dest="first", type=float, default=0.0, help="the first moment (s); a closer look at a part of a run")
    ap.add_argument("--every", type=float, default=0.0, help="seconds between the moments (0.2 or more)")
    ap.add_argument("--to", dest="last", type=float, default=0.0)
    ap.add_argument("--events", action="store_true", help="list the jerks one by one")
    args = ap.parse_args()
    {"run": run, "report": report}[args.what](args)


if __name__ == "__main__":
    main()
