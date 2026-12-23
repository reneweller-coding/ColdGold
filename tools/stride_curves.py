#!/usr/bin/env python3
"""Cold Gold: the stride of a run, measured from motion capture, as tables for the push starts (src/StrideCurves.h).

The bob crew and the skeleton athlete push with their hands on the sled, so a whole clip cannot be played on them: the
hands and the ice decide where they are. What a clip knows better than a formula is how a running leg gets from one step
to the next: this tool cuts the takes into strides, averages them (left and right as one) and writes the foot's way
through the air, the foot's and the knee's angles and the hips' movements over the stride.

  python -I tools/stride_curves.py show TAKE.bvh [...]              (the strides found, their speed and curves)
  python -I tools/stride_curves.py write src/StrideCurves.h TAKE.bvh [...]

The takes: G:/Tools/Motion/unpacked/cmu-09-run (CMU subject 9, running; named in docs/ANIMATIONEN.md).
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from retarget_bvh import Bvh, fk  # noqa: E402

NAMES = {   # hips, thigh, shin, ankle, toe (left, right), chest, shoulders
    "100style": (["Hips"], ["LeftHip", "RightHip"], ["LeftKnee", "RightKnee"], ["LeftAnkle", "RightAnkle"], ["LeftToe", "RightToe"],
                 ["LeftShoulder", "RightShoulder"]),
    "cmu": (["Hips"], ["LeftUpLeg", "RightUpLeg"], ["LeftLeg", "RightLeg"], ["LeftFoot", "RightFoot"], ["LeftToeBase", "RightToeBase"],
            ["LeftArm", "RightArm"]),
}
STANCE, SWING, WHOLE = 9, 17, 17
SLOWEST = 3.0    # leg lengths a second: a real run
SHORTEST = 0.21  # of a stride on the ground


def smooth(x, n):
    k = np.hanning(n + 2)[1:-1]
    k /= k.sum()
    # Carried on beyond its ends as it goes there (a short take begins and ends in full run).
    a, b = min(n // 2, len(x) - 1), min(n - 1 - n // 2, len(x) - 1)
    pad = np.concatenate([2 * x[:1] - x[a:0:-1], x, 2 * x[-1:] - x[-2:-2 - b:-1]])
    return np.stack([np.convolve(pad[:, i], k, "valid") for i in range(x.shape[1])], 1)


def strides(path):
    b = Bvh(path)
    lq, lt = b.local()
    _, p = fk(b.parents, lq, lt)
    kind = next(k for k, v in NAMES.items() if all(n in b.index for n in v[3] + v[4]))
    hips, thigh, knee, ankle, toe, shoulder = ([b.index[n] for n in names] for names in NAMES[kind])
    leg = np.linalg.norm(p[0, thigh[0]] - p[0, knee[0]]) + np.linalg.norm(p[0, knee[0]] - p[0, ankle[0]])
    p = p / leg   # everything in leg lengths
    dt = b.dt
    n = max(3, int(round(0.5 / dt)) | 1)
    root = 0.5 * (p[:, thigh[0]] + p[:, thigh[1]])
    v = np.gradient(smooth(root, n), dt, axis=0)
    v[:, 1] = 0
    speed = np.linalg.norm(v, axis=1)
    fwd = v / np.maximum(speed, 1e-6)[:, None]
    left = np.stack([fwd[:, 2], np.zeros(len(fwd)), -fwd[:, 0]], 1)
    ground = np.percentile(np.minimum(p[:, toe[0], 1], p[:, toe[1], 1]), 3)
    way = lambda a: np.stack([(a * left).sum(1), a[:, 1], (a * fwd).sum(1)], 1)   # left, up, ahead
    out = []
    flat = [None, None]
    for k in range(2):
        d = way(p[:, toe[k]] - p[:, ankle[k]])
        flat[k] = np.degrees(np.arctan2(-d[:, 1], d[:, 2]))
    for k in range(2):
        t, a = p[:, toe[k]], p[:, ankle[k]]
        tv = np.linalg.norm(np.gradient(t, dt, axis=0)[:, [0, 2]], axis=1)
        down = (t[:, 1] - ground < 0.06) & (tv < 0.45 * speed)
        # Short gaps closed, short touches dropped.
        idx = np.flatnonzero(np.diff(down.astype(int)))
        runs, start = [], None
        for f in range(len(down)):
            if down[f] and start is None:
                start = f
            elif not down[f] and start is not None:
                if runs and start - runs[-1][1] < 0.06 / dt:
                    runs[-1][1] = f
                else:
                    runs.append([start, f])
                start = None
        runs = [r for r in runs if (r[1] - r[0]) * dt > 0.06]
        side = 1.0 if k == 0 else -1.0
        for (s0, e0), (s1, _) in zip(runs, runs[1:]):
            T = (s1 - s0) * dt
            # Straight on and at an even pace, both halves of the stride compared; fast enough for a run.
            half = (s0 + s1) // 2
            d0, d1 = ((root[y] - root[x])[[0, 2]] / ((y - x) * dt) for x, y in ((s0, half), (half, s1)))
            v0, v1 = np.linalg.norm(d0), np.linalg.norm(d1)
            turn = np.degrees(np.arccos(np.clip(d0 @ d1 / max(v0 * v1, 1e-9), -1, 1)))
            if not 0.35 < T < 1.1 or min(v0, v1) < 0.85 * max(v0, v1) or turn > 12 or 0.5 * (v0 + v1) < SLOWEST:
                continue
            if not SHORTEST < (e0 - s0) / (s1 - s0) < 0.40:
                continue   # the landing or the leaving missed
            rel = way(a - root)
            kn = way(p[:, knee[k]] - root)
            stand = np.linspace(s0, e0, STANCE)
            air = np.linspace(e0, s1, SWING)
            whole = np.linspace(s0, s1, WHOLE)
            f = np.arange(len(p))
            at = lambda c, x: np.interp(x, f, c)
            z = at(rel[:, 2], air)
            hipline, shline = way(p[:, thigh[0]] - p[:, thigh[1]]), way(p[:, shoulder[0]] - p[:, shoulder[1]])
            yaw = lambda q: np.degrees(np.arctan2(-q[:, 2], q[:, 0])) * side
            roll = np.degrees(np.arctan2(hipline[:, 1], np.hypot(hipline[:, 0], hipline[:, 2]))) * side
            # The knee's side: the bend's direction about the leg's axis, outward +.
            axis = rel - way(p[:, thigh[k]] - root)
            out.append({
                "T": T, "duty": (e0 - s0) / (s1 - s0), "speed": 0.5 * (v0 + v1), "land": rel[s0, 2], "off": rel[e0, 2],
                "stand_pitch": at(flat[k], stand), "stand_y": at(a[:, 1] - ground, stand),
                "air_z": (z - z[0]) / (z[-1] - z[0]), "air_y": at(a[:, 1] - ground, air), "air_pitch": at(flat[k], air),
                "air_x": at(rel[:, 0] * side, air), "stand_x": at(rel[:, 0] * side, stand), "knee_x": at((kn[:, 0] - way(p[:, thigh[k]] - root)[:, 0]) * side, whole),
                "hip_y": at(root[:, 1], whole) - at(root[:, 1], whole).mean(), "hip_yaw": at(yaw(hipline), whole), "hip_roll": at(roll, whole),
                "twist": at(yaw(shline) - yaw(hipline), whole)})
    return out, leg


def mean(all_, key):
    return np.median(np.stack([s[key] for s in all_]), 0)


def main():
    if len(sys.argv) < 3 or sys.argv[1] not in ("show", "write"):
        sys.exit(__doc__)
    takes = sys.argv[2:] if sys.argv[1] == "show" else sys.argv[3:]
    found = []
    for t in takes:
        s, leg = strides(t)
        found += s
        if s:
            print(f"{Path(t).name:28} {len(s):3} strides, {np.median([x['speed'] for x in s]):.2f} legs/s, T {np.median([x['T'] for x in s]):.2f} s, "
                  f"down {np.median([x['duty'] for x in s]):.2f}, lands {np.median([x['land'] for x in s]):+.2f}, leaves {np.median([x['off'] for x in s]):+.2f}")
        else:
            print(f"{Path(t).name:28} no strides")
    if not found:
        return
    curves = {k: mean(found, k) for k in ("stand_pitch", "stand_y", "stand_x", "air_z", "air_y", "air_x", "air_pitch", "knee_x", "hip_y", "hip_yaw", "hip_roll", "twist")}
    # The other leg does the same half a stride later: the rise repeats, the turns and the tilt come back mirrored.
    half = WHOLE // 2
    for k, sign in (("hip_y", 1), ("hip_yaw", -1), ("hip_roll", -1)):
        c = curves[k][:-1] - curves[k][:-1].mean()
        c = 0.5 * (c + sign * np.roll(c, -half))
        curves[k] = np.append(c, c[0])
    for k, c in curves.items():
        print(f"{k:12}", " ".join(f"{x:7.2f}" for x in c))
    if sys.argv[1] == "write":
        write(Path(sys.argv[2]), takes, found, curves)


def write(path, takes, found, c):
    def table(name, values, what):
        return f"inline constexpr float {name}[] = {{ {', '.join(f'{v:.4f}f' for v in values)} }};   ///< {what}\n"
    names = ", ".join(Path(t).stem for t in takes)
    text = f"""/**
 * @file StrideCurves.h
 * @brief A running stride measured from motion capture: written by tools/stride_curves.py, not by hand. The takes:
 *        CMU ({names}), {len(found)} strides, left and right as one.
 * @author Rene Weller
 */
#pragma once

namespace coldgold::stride
{{

// The foot on the ground, from its landing to its leaving (evenly spaced).
{table("StandPitch", np.radians(c["stand_pitch"] - c["stand_pitch"].min()), "the heel's rise above its lowest (rad)")}
// The foot in the air, from its leaving to the next landing.
{table("AirWay", c["air_z"], "the ankle's way ahead (0 where it left, 1 where it lands)")}{table("AirHeight", c["air_y"] - np.linspace(c["air_y"][0], c["air_y"][-1], SWING), "the ankle's height over the line from leaving to landing (leg lengths)")}{table("AirPitch", np.radians(c["air_pitch"] - c["stand_pitch"].min()), "the foot's angle, the toes down (rad)")}{table("AirSide", c["air_x"] - np.linspace(c["air_x"][0], c["air_x"][-1], SWING), "the ankle's way outward (leg lengths)")}
// The hips over the whole stride, from the landing of one foot to its next.
{table("HipHeight", c["hip_y"], "their rise (leg lengths)")}{table("HipYaw", np.radians(c["hip_yaw"] - c["hip_yaw"].mean()), "their turn, the landing leg's side back + (rad)")}{table("HipRoll", np.radians(c["hip_roll"] - c["hip_roll"].mean()), "their tilt, the landing leg's side up + (rad)")}
}}   // namespace coldgold::stride
"""
    path.write_text(text, encoding="utf-8", newline="\n")
    print("written", path)


if __name__ == "__main__":
    main()
