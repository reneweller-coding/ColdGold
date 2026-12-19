#!/usr/bin/env python3
"""
retarget_bvh.py - BVH motion onto the Quaternius skeleton ("Universal Animation Library" rig: root, pelvis, spine_01 ..,
thigh_l ..) that Cold Gold, Dark Concordance 1-3 and Evergreen Open load by bone name, written as a GLB animation
library like anim_library2.glb (its skeleton, its "A_TPose", the clips beside it).

Sources (found by their joint names):
  soma      Kimodo's SOMA skeleton, exported with --bvh --bvh_standard_tpose (30 fps, cm)
  cmu       the CMU database in the MotionBuilder-friendly conversion (cgspeed, 120 fps)
  100style  100STYLE (60 fps, cm)

How (per frame):
  1. The source's forward kinematics. Each mapped target bone takes the turn its source bone makes in the world away
     from a reference pose: the source's rest pose with every bone swung onto the direction the target bone has in its
     T-pose (so CMU's splayed rest legs and any A-pose arms line up), the twist kept against a world axis. The turn
     put onto the target's T-pose is the target bone's world rotation; bones without a source follow their parent.
  2. The hips move as the source's, scaled by the ratio of the leg lengths (thigh + shin), facing +z at the start.
  3. The feet: the source's contacts are found (a foot low against the floor both feet share, and slow). In every
     frame with a plant the lower planted sole goes to y = 0 (the hips' height eased between plants: the source's
     floor may drift, its feet disagree); planted feet are held where they stand on average, at most a few
     centimetres from the source's foot (no skating, a real pivot kept); no sole below the floor; the legs reach their
     feet by two-bone IK, the knee always bending forward, the hips sinking (at most 3 cm) where a leg is too short.
     Lying, the trunk stays a body's half thickness above the floor.
  4. Hands: Kimodo's own fingers, else a hand of anim_library2.glb ("relaxed", "half", "fist"), per side if wanted.
  5. Loops: the best pair of poses within the range is found and the end blended into the start.
The game puts the clips onto its bodies by the world turns of each bone from the file's own A_TPose (Skin.cpp), so
the clips carry the rotations of every bone and the translations of root and pelvis. Every clip's source, licence
and (Kimodo) prompt go into its glTF animation's extras. Each clip's checks are printed (--report: as JSON): planted
feet sliding and hovering, soles under the floor, knees bending backwards, over-stretched elbows, how deep the trunk
goes, the hips' sink, a loop's seam.

Commands (run with python -I: the BVH files are untrusted data; this re-enables only the user's site-packages):
  python -I tools/retarget_bvh.py build tools/anim_library3.json assets/models/quaternius/anim_library3.glb
         [--only Name,Name] [--sheets DIR] [--report FILE]   the library from its list (see that file)
  python -I tools/retarget_bvh.py info FILE.bvh   the skeleton and the profile it is read with
  python -I tools/retarget_bvh.py list FILE.glb   the clips of a library
--only keeps the library's other clips (read back from the file); --sheets draws stick-figure sheets (front, side).

Needs numpy, scipy (and Pillow for the sheets).
"""

import sys

if sys.flags.isolated:  # python -I: no script folder or cwd on the path; the user's own packages are trusted
    import site

    _p = site.getusersitepackages()
    if _p not in sys.path:
        sys.path.append(_p)

import argparse
import json
import math
import os
import struct

import numpy as np
from scipy.spatial.transform import Rotation

# ----------------------------------------------------------------------------------------------------------------------
# Quaternions (x, y, z, w), vectorised over leading axes
# ----------------------------------------------------------------------------------------------------------------------


def qmul(a, b):
    ax, ay, az, aw = np.moveaxis(np.asarray(a, dtype=np.float64), -1, 0)
    bx, by, bz, bw = np.moveaxis(np.asarray(b, dtype=np.float64), -1, 0)
    return np.stack(
        [
            aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz,
        ],
        axis=-1,
    )


def qinv(q):
    q = np.array(q, dtype=np.float64)
    q[..., :3] *= -1.0
    return q


def qrot(q, v):
    q = np.asarray(q, dtype=np.float64)
    v = np.asarray(v, dtype=np.float64)
    u, w = q[..., :3], q[..., 3:4]
    t = 2.0 * np.cross(u, v)
    return v + w * t + np.cross(u, t)


def qnorm(q):
    return q / np.linalg.norm(q, axis=-1, keepdims=True)


def qbetween(u, v):
    """The shortest turn taking direction u onto v."""
    u = u / np.linalg.norm(u, axis=-1, keepdims=True)
    v = v / np.linalg.norm(v, axis=-1, keepdims=True)
    d = np.sum(u * v, axis=-1, keepdims=True)
    c = np.cross(u, v)
    q = np.concatenate([c, 1.0 + d], axis=-1)
    # Opposite directions: half a turn about any axis across u.
    bad = (1.0 + d[..., 0]) < 1e-8
    if np.any(bad):
        ax = np.cross(u[bad], np.array([1.0, 0.0, 0.0]))
        small = np.linalg.norm(ax, axis=-1) < 1e-6
        ax[small] = np.cross(u[bad][small], np.array([0.0, 1.0, 0.0]))
        q[bad] = np.concatenate([ax / np.linalg.norm(ax, axis=-1, keepdims=True), np.zeros((ax.shape[0], 1))], -1)
    return qnorm(q)


def qslerp(a, b, t):
    a = np.asarray(a, dtype=np.float64)
    b = np.array(b, dtype=np.float64)
    t = np.asarray(t, dtype=np.float64)[..., None]
    d = np.sum(a * b, axis=-1, keepdims=True)
    b = np.where(d < 0.0, -b, b)
    d = np.abs(d)
    theta = np.arccos(np.clip(d, -1.0, 1.0))
    s = np.sin(theta)
    near = s < 1e-6
    wa = np.where(near, 1.0 - t, np.sin((1.0 - t) * theta) / np.where(near, 1.0, s))
    wb = np.where(near, t, np.sin(t * theta) / np.where(near, 1.0, s))
    return qnorm(wa * a + wb * b)


def qfrommat(m):
    return Rotation.from_matrix(m).as_quat()


def qcontinuous(q):
    """Flips signs along the first axis (time) so that neighbouring keys interpolate the short way."""
    q = np.array(q)
    for f in range(1, q.shape[0]):
        d = np.sum(q[f] * q[f - 1], axis=-1)
        q[f][d < 0.0] *= -1.0
    return q


def qangle(q):
    return 2.0 * np.arccos(np.clip(np.abs(q[..., 3]), 0.0, 1.0))


def ry(angle):
    return np.array([0.0, math.sin(angle / 2.0), 0.0, math.cos(angle / 2.0)])


# ----------------------------------------------------------------------------------------------------------------------
# BVH
# ----------------------------------------------------------------------------------------------------------------------


class Bvh:
    """A BVH file: its hierarchy and its frames."""

    def __init__(self, path):
        self.path = path
        text = open(path, encoding="utf-8", errors="replace").read()
        head, sep, motion = text.partition("MOTION")
        if not sep:
            raise ValueError(f"{path}: no MOTION section")
        tok = head.split()
        self.names, self.parents, self.offsets, self.channels = [], [], [], []
        self.ends = {}  # joint -> offset of its End Site
        stack, pending, i = [], None, 0
        while i < len(tok):
            t = tok[i]
            if t in ("ROOT", "JOINT"):
                self.names.append(tok[i + 1])
                self.parents.append(stack[-1] if stack and stack[-1] >= 0 else -1)
                self.offsets.append(np.zeros(3))
                self.channels.append([])
                pending = len(self.names) - 1
                i += 2
            elif t == "End":
                pending = -2 - stack[-1]
                i += 2
            elif t == "{":
                stack.append(pending)
                i += 1
            elif t == "}":
                stack.pop()
                i += 1
            elif t == "OFFSET":
                v = np.array([float(x) for x in tok[i + 1 : i + 4]])
                if stack[-1] >= 0:
                    self.offsets[stack[-1]] = v
                else:
                    self.ends[-2 - stack[-1]] = v
                i += 4
            elif t == "CHANNELS":
                n = int(tok[i + 1])
                self.channels[stack[-1]] = tok[i + 2 : i + 2 + n]
                i += 2 + n
            else:
                i += 1
        self.offsets = np.array(self.offsets)
        lines = motion.strip().splitlines()
        nframes = int(lines[0].split(":")[1])
        self.dt = float(lines[1].split(":")[1])
        data = np.array(" ".join(lines[2:]).split(), dtype=np.float64)
        width = sum(len(c) for c in self.channels)
        nframes = min(nframes, data.size // max(width, 1))
        self.data = data[: nframes * width].reshape(nframes, width)
        self.index = {n: k for k, n in enumerate(self.names)}

    @property
    def frames(self):
        return self.data.shape[0]

    def local(self):
        """Local rotations (F, J, 4) and translations (F, J, 3); position channels replace the offset."""
        F, J = self.frames, len(self.names)
        lq = np.zeros((F, J, 4))
        lq[..., 3] = 1.0
        lt = np.repeat(self.offsets[None], F, axis=0)
        col = 0
        for j, ch in enumerate(self.channels):
            rot_axes, rot_cols = "", []
            for c in ch:
                kind = c.lower()
                if kind.endswith("position"):
                    lt[:, j, "xyz".index(kind[0])] = self.data[:, col]
                elif kind.endswith("rotation"):
                    rot_axes += kind[0].upper()
                    rot_cols.append(col)
                col += 1
            if rot_axes:
                lq[:, j] = Rotation.from_euler(rot_axes, self.data[:, rot_cols], degrees=True).as_quat()
        return lq, lt

    def rest(self):
        """World rotations and positions of the rest pose (all rotations zero, the offsets)."""
        J = len(self.names)
        q = np.zeros((J, 4))
        q[:, 3] = 1.0
        p = np.zeros((J, 3))
        for j in range(J):
            if self.parents[j] >= 0:
                p[j] = p[self.parents[j]] + self.offsets[j]
            else:
                p[j] = self.offsets[j]
        return q, p


def fk(parents, lq, lt):
    """World rotations and positions from local ones, (F, J, .)."""
    F, J = lq.shape[0], lq.shape[1]
    gq = np.zeros_like(lq)
    gp = np.zeros_like(lt)
    for j in range(J):
        p = parents[j]
        if p < 0:
            gq[:, j] = lq[:, j]
            gp[:, j] = lt[:, j]
        else:
            gq[:, j] = qmul(gq[:, p], lq[:, j])
            gp[:, j] = gp[:, p] + qrot(gq[:, p], lt[:, j])
    return qnorm(gq), gp


# ----------------------------------------------------------------------------------------------------------------------
# Source profiles: target bone -> (source joint, the joint (or "end") its direction points to)
# ----------------------------------------------------------------------------------------------------------------------

SIDES = (("l", "Left"), ("r", "Right"))


def _profile_cmu():
    m = {"pelvis": ("Hips", None), "Head": ("Head", None)}
    m.update({"spine_01": ("LowerBack", "Spine"), "spine_02": ("Spine", "Spine1"), "spine_03": ("Spine1", "Neck1"),
              "neck_01": ("Neck1", "Head")})
    for s, S in SIDES:
        m.update({f"clavicle_{s}": (f"{S}Shoulder", f"{S}Arm"), f"upperarm_{s}": (f"{S}Arm", f"{S}ForeArm"),
                  f"lowerarm_{s}": (f"{S}ForeArm", f"{S}Hand"), f"hand_{s}": (f"{S}Hand", f"{S}HandIndex1"),
                  f"thigh_{s}": (f"{S}UpLeg", f"{S}Leg"), f"calf_{s}": (f"{S}Leg", f"{S}Foot"),
                  f"foot_{s}": (f"{S}Foot", f"{S}ToeBase"), f"ball_{s}": (f"{S}ToeBase", "end")})
    feet = {s: (f"{S}Foot", f"{S}ToeBase") for s, S in SIDES}
    return dict(name="cmu", map=m, hips="Hips", feet=feet, legs={s: (f"{S}UpLeg", f"{S}Leg", f"{S}Foot") for s, S in SIDES},
                fingers=False)


def _profile_100style():
    m = {"pelvis": ("Hips", None), "Head": ("Head", None)}
    m.update({"spine_01": ("Chest", "Chest2"), "spine_02": ("Chest2", "Chest4"), "spine_03": ("Chest4", "Neck"),
              "neck_01": ("Neck", "Head")})
    for s, S in SIDES:
        m.update({f"clavicle_{s}": (f"{S}Collar", f"{S}Shoulder"), f"upperarm_{s}": (f"{S}Shoulder", f"{S}Elbow"),
                  f"lowerarm_{s}": (f"{S}Elbow", f"{S}Wrist"), f"hand_{s}": (f"{S}Wrist", "end"),
                  f"thigh_{s}": (f"{S}Hip", f"{S}Knee"), f"calf_{s}": (f"{S}Knee", f"{S}Ankle"),
                  f"foot_{s}": (f"{S}Ankle", f"{S}Toe"), f"ball_{s}": (f"{S}Toe", "end")})
    feet = {s: (f"{S}Ankle", f"{S}Toe") for s, S in SIDES}
    return dict(name="100style", map=m, hips="Hips", feet=feet, legs={s: (f"{S}Hip", f"{S}Knee", f"{S}Ankle") for s, S in SIDES},
                fingers=False)


def _profile_soma():
    m = {"pelvis": ("Hips", None), "Head": ("Head", None)}
    m.update({"spine_01": ("Spine1", "Spine2"), "spine_02": ("Spine2", "Chest"), "spine_03": ("Chest", "Neck1"),
              "neck_01": ("Neck2", "Head")})
    for s, S in SIDES:
        m.update({f"clavicle_{s}": (f"{S}Shoulder", f"{S}Arm"), f"upperarm_{s}": (f"{S}Arm", f"{S}ForeArm"),
                  f"lowerarm_{s}": (f"{S}ForeArm", f"{S}Hand"), f"hand_{s}": (f"{S}Hand", f"{S}HandMiddle1"),
                  f"thigh_{s}": (f"{S}Leg", f"{S}Shin"), f"calf_{s}": (f"{S}Shin", f"{S}Foot"),
                  f"foot_{s}": (f"{S}Foot", f"{S}ToeBase"), f"ball_{s}": (f"{S}ToeBase", f"{S}ToeEnd")})
        for f in ("Index", "Middle", "Ring", "Pinky"):
            t = f.lower()
            m.update({f"{t}_01_{s}": (f"{S}Hand{f}1", f"{S}Hand{f}2"), f"{t}_02_{s}": (f"{S}Hand{f}2", f"{S}Hand{f}3"),
                      f"{t}_03_{s}": (f"{S}Hand{f}3", f"{S}Hand{f}4")})
        m.update({f"thumb_01_{s}": (f"{S}HandThumb1", f"{S}HandThumb2"),
                  f"thumb_02_{s}": (f"{S}HandThumb2", f"{S}HandThumb3"),
                  f"thumb_03_{s}": (f"{S}HandThumb3", f"{S}HandThumbEnd")})
    feet = {s: (f"{S}Foot", f"{S}ToeBase") for s, S in SIDES}
    return dict(name="soma", map=m, hips="Hips", feet=feet, legs={s: (f"{S}Leg", f"{S}Shin", f"{S}Foot") for s, S in SIDES},
                fingers=True)


def profile_of(bvh):
    names = set(bvh.names)
    if {"LeftHandThumb1", "LeftShin", "Spine1", "Neck2"} <= names:
        return _profile_soma()
    if {"LowerBack", "LeftUpLeg", "LHipJoint"} <= names:
        return _profile_cmu()
    if {"Chest4", "LeftCollar", "LeftAnkle"} <= names:
        return _profile_100style()
    raise ValueError(f"{bvh.path}: unknown skeleton ({', '.join(bvh.names[:8])} ...)")


# ----------------------------------------------------------------------------------------------------------------------
# glTF
# ----------------------------------------------------------------------------------------------------------------------

_COMP = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8, 5122: np.int16, 5120: np.int8}
_WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_gltf(path):
    data = open(path, "rb").read()
    if data[:4] == b"glTF":
        off, js, binary = 12, None, b""
        while off < len(data):
            clen, ctype = struct.unpack("<II", data[off : off + 8])
            chunk = data[off + 8 : off + 8 + clen]
            off += 8 + clen
            if ctype == 0x4E4F534A:
                js = json.loads(chunk)
            elif ctype == 0x004E4942:
                binary = chunk
        return js, [binary]
    js = json.loads(data)
    base = os.path.dirname(path)
    return js, [open(os.path.join(base, b["uri"]), "rb").read() for b in js["buffers"]]


def accessor(js, bufs, i):
    a = js["accessors"][i]
    bv = js["bufferViews"][a["bufferView"]]
    dt = np.dtype(_COMP[a["componentType"]])
    w = _WIDTH[a["type"]]
    start = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
    stride = bv.get("byteStride", 0) or dt.itemsize * w
    raw = bufs[bv.get("buffer", 0)]
    if stride == dt.itemsize * w:
        out = np.frombuffer(raw, dtype=dt, count=a["count"] * w, offset=start).reshape(a["count"], w)
    else:
        out = np.stack([np.frombuffer(raw, dtype=dt, count=w, offset=start + k * stride) for k in range(a["count"])])
    return out.astype(np.float64)


class Target:
    """The Quaternius skeleton of a library (anim_library2.glb): its joints and the T-pose of its "A_TPose"."""

    def __init__(self, path):
        js, bufs = read_gltf(path)
        skin = js["skins"][0]
        self.nodes = skin["joints"]
        self.names = [js["nodes"][n].get("name", f"joint{n}") for n in self.nodes]
        self.index = {n: k for k, n in enumerate(self.names)}
        node_parent = {}
        for k, nd in enumerate(js["nodes"]):
            for c in nd.get("children", []):
                node_parent[c] = k
        pos = {n: k for k, n in enumerate(self.nodes)}
        self.parents = [pos.get(node_parent.get(n, -1), -1) for n in self.nodes]
        J = len(self.nodes)
        self.lt = np.array([js["nodes"][n].get("translation", [0, 0, 0]) for n in self.nodes], dtype=np.float64)
        self.lq = np.array([js["nodes"][n].get("rotation", [0, 0, 0, 1]) for n in self.nodes], dtype=np.float64)
        self.clips = {}
        for a in js.get("animations", []):
            self.clips[a.get("name", "")] = a
        self.js, self.bufs = js, bufs
        tp = self.clips.get("A_TPose")
        if tp is None:
            raise ValueError(f"{path}: no A_TPose")
        lq, lt = self.clip_local("A_TPose", 0.0)
        self.lq, self.lt = lq, lt  # the T-pose is the skeleton's rest from here on
        gq, gp = fk(self.parents, lq[None], lt[None])
        self.gq, self.gp = gq[0], gp[0]
        self.children = [[c for c in range(J) if self.parents[c] == j] for j in range(J)]

    def clip_local(self, name, time):
        """A clip's local rotations and translations at a time (the rest where a channel is missing)."""
        a = self.clips[name]
        lq, lt = self.lq.copy(), self.lt.copy()
        pos = {n: k for k, n in enumerate(self.nodes)}
        for ch in a["channels"]:
            node = ch["target"].get("node")
            if node not in pos:
                continue
            smp = a["samplers"][ch["sampler"]]
            t = accessor(self.js, self.bufs, smp["input"])[:, 0]
            v = accessor(self.js, self.bufs, smp["output"])
            k = int(np.clip(np.searchsorted(t, time, side="right") - 1, 0, len(t) - 1))
            if ch["target"]["path"] == "rotation":
                lq[pos[node]] = v[k]
            elif ch["target"]["path"] == "translation":
                lt[pos[node]] = v[k]
        return lq, lt

    def clip_length(self, name):
        a = self.clips[name]
        return max(accessor(self.js, self.bufs, s["input"])[-1, 0] for s in a["samplers"])

    def j(self, name):
        return self.index[name]

    def chain_ok(self, names):
        return all(n in self.index for n in names)


# Which child gives a target bone its direction.
def target_dir_child(t, b):
    name = t.names[b]
    want = {
        "spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "neck_01", "neck_01": "Head",
    }
    if name in want:
        return t.j(want[name])
    side = name[-2:]
    base = name[:-2]
    nxt = {"clavicle": "upperarm", "upperarm": "lowerarm", "lowerarm": "hand", "hand": "middle_01",
           "thigh": "calf", "calf": "foot", "foot": "ball", "ball": "ball_leaf"}
    if base in nxt and nxt[base] + side in t.index:
        return t.j(nxt[base] + side)
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        for k, n in (("01", "02"), ("02", "03"), ("03", "04_leaf")):
            if base == f"{f}_{k}" and f"{f}_{n}{side}" in t.index:
                return t.j(f"{f}_{n}{side}")
    return None


def frame_of(d, s):
    """A rotation matrix whose first column is d, the second s made square to it."""
    e1 = d / np.linalg.norm(d)
    s = s - np.dot(s, e1) * e1
    e2 = s / np.linalg.norm(s)
    return np.stack([e1, e2, np.cross(e1, e2)], axis=1)


def twist_axis(d):
    for a in (np.array([0.0, 0.0, 1.0]), np.array([0.0, 1.0, 0.0]), np.array([1.0, 0.0, 0.0])):
        if abs(np.dot(d / np.linalg.norm(d), a)) < 0.7:
            return a
    return np.array([0.0, 0.0, 1.0])


# ----------------------------------------------------------------------------------------------------------------------
# Retargeting
# ----------------------------------------------------------------------------------------------------------------------


def resample(lq, lt, src_dt, fps, start, end):
    """Local data cut to [start, end] seconds and resampled to fps."""
    F = lq.shape[0]
    length = (F - 1) * src_dt
    start = max(0.0, start or 0.0)
    end = length if end is None or end <= 0 else min(end, length)
    n = int(math.floor((end - start) * fps + 1e-6)) + 1
    t = start + np.arange(n) / fps
    x = np.clip(t / src_dt, 0, F - 1)
    i0 = np.floor(x).astype(int)
    i1 = np.minimum(i0 + 1, F - 1)
    w = x - i0
    q = qslerp(lq[i0], lq[i1], np.repeat(w[:, None], lq.shape[1], axis=1))
    p = lt[i0] * (1 - w)[:, None, None] + lt[i1] * w[:, None, None]
    return q, p


def smooth1d(x, sigma):
    """Gaussian smoothing along the first axis (edges held)."""
    if sigma <= 0:
        return x
    r = max(1, int(3 * sigma))
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2)
    k /= k.sum()
    pad = np.concatenate([np.repeat(x[:1], r, 0), x, np.repeat(x[-1:], r, 0)], 0)
    out = np.zeros_like(x)
    for i, kv in enumerate(k):
        out += kv * pad[i : i + x.shape[0]]
    return out


def smooth_quats(q, sigma):
    """Smooths rotations along time (F, J, 4) by averaging the sign-continuous quaternions."""
    if sigma <= 0:
        return q
    return qnorm(smooth1d(qcontinuous(q), sigma))


def contacts_of(heights, speeds, fps, h_thr, v_thr):
    """Boolean per frame: low and slow, short gaps filled and short touches dropped."""
    c = (heights < h_thr) & (speeds < v_thr)
    c = c.copy()
    n = len(c)
    # fill short gaps, then drop short islands
    for want, short in ((False, 3), (True, 3)):
        i = 0
        while i < n:
            if c[i] == want:
                k = i
                while k < n and c[k] == want:
                    k += 1
                inner = i > 0 and k < n
                if k - i <= short and (inner or not want):
                    c[i:k] = not want
                i = k
            else:
                i += 1
    return c


def segments(mask):
    out, i, n = [], 0, len(mask)
    while i < n:
        if mask[i]:
            k = i
            while k < n and mask[k]:
                k += 1
            out.append((i, k))
            i = k
        else:
            i += 1
    return out


class Clip:
    """A retargeted clip: local rotations (F, J, 4), local translations (F, J, 3), at fps."""

    def __init__(self, name, fps, lq, lt, loop, meta, contacts=None, report=None):
        self.name, self.fps, self.lq, self.lt, self.loop, self.meta = name, fps, lq, lt, loop, meta
        self.contacts = contacts or {}
        self.report = report or {}

    @property
    def frames(self):
        return self.lq.shape[0]


def hand_pose(target, library, clip, time):
    """Finger rotations (local) taken from a library clip: {joint: quaternion}."""
    lq, _ = library.clip_local(clip, time)
    out = {}
    for j, n in enumerate(target.names):
        if any(n.startswith(f) for f in ("index_", "middle_", "ring_", "pinky_", "thumb_")) and n in library.index:
            out[j] = lq[library.j(n)]
    return out


# Hands taken from clips of anim_library2.glb (its fingers, relative to the hand): an open, slightly curled hand and
# a fist.
HAND_CLIPS = {"relaxed": ("Walk_Carry_Loop", 0.0), "half": ("NinjaJump_Idle_Loop", 0.0), "fist": ("Idle_No_Loop", 0.0)}


def mirror_name(n):
    if n.endswith("_l"):
        return n[:-2] + "_r"
    if n.endswith("_r"):
        return n[:-2] + "_l"
    return n


def mirror_q(q):
    """A world turn mirrored across the x = 0 plane (S R S)."""
    q = np.array(q)
    q[..., 1] *= -1.0
    q[..., 2] *= -1.0
    return q


class Retargeter:
    def __init__(self, target, library=None):
        self.t = target
        self.library = library or target
        T = target
        self.pelvis, self.root = T.j("pelvis"), T.j("root")
        self.leg = {s: (T.j(f"thigh_{s}"), T.j(f"calf_{s}"), T.j(f"foot_{s}")) for s in ("l", "r")}
        self.ball = {s: T.j(f"ball_{s}") for s in ("l", "r")}
        self.toe = {s: T.j(f"ball_leaf_{s}") for s in ("l", "r")}
        L = lambda a, b: np.linalg.norm(T.gp[a] - T.gp[b])
        self.leg_len = L(self.leg["l"][0], self.leg["l"][1]) + L(self.leg["l"][1], self.leg["l"][2])
        # The soles in the T-pose: points under the heel, the ball and the toe tip, on the floor below the lowest joint.
        self.floor_t = 0.0
        self.sole = {}
        for s in ("l", "r"):
            foot, ball, toe = self.leg[s][2], self.ball[s], self.toe[s]
            pa, pb, pt = T.gp[foot], T.gp[ball], T.gp[toe]
            heel = np.array([pa[0], 0.0, pa[2] - 0.05])
            self.sole[s] = [(foot, heel), (ball, np.array([pb[0], 0.0, pb[2]])), (toe, np.array([pt[0], 0.0, pt[2]]))]

    # -- the soles' lowest point per frame
    def sole_height(self, gq, gp, s):
        hs = []
        for j, pt in self.sole[s]:
            d = qrot(qmul(gq[:, j], qinv(self.t.gq[j])[None]), (pt - self.t.gp[j])[None])
            hs.append(gp[:, j, 1] + d[:, 1])
        return np.min(np.stack(hs, 1), 1)

    def run(self, spec, motion_root, fps=30):
        T = self.t
        path = spec["src"] if os.path.isabs(spec["src"]) else os.path.join(motion_root, spec["src"])
        bvh = Bvh(path)
        prof = profile_of(bvh)
        lq, lt = bvh.local()
        lq, lt = resample(lq, lt, bvh.dt, fps, spec.get("start"), spec.get("end"))
        lq = smooth_quats(lq, spec.get("smooth", 0.0))
        F = lq.shape[0]
        gq, gp = fk(bvh.parents, lq, lt)
        rq, rp = bvh.rest()
        S = bvh.index
        hips = S[prof["hips"]]

        # Facing +z at the reference frame (the hips' forward, on the floor).
        fwd = qrot(gq[:, hips], np.array([0.0, 0.0, 1.0]))
        ref = spec.get("face_at", 0.0)  # seconds; negative: from the end
        k = int(np.clip(round(ref * fps) + (F - 1 if ref < 0 else 0), 0, F - 1))
        yaw = math.atan2(fwd[k, 0], fwd[k, 2]) + math.radians(spec.get("turn", 0.0))
        turn = ry(-yaw)
        gq = qnorm(qmul(turn[None, None], gq))
        gp = qrot(turn[None, None], gp)

        # Corrections: the source's rest swung onto the target's T-pose bone directions.
        cmap = {}
        for b, tn in enumerate(T.names):
            if tn not in prof["map"]:
                continue
            sj, sto = prof["map"][tn]
            if sj not in S:
                continue
            j = S[sj]
            if sto is None:
                cmap[b] = (j, np.array([0.0, 0.0, 0.0, 1.0]))
                continue
            if sto == "end":
                if j not in bvh.ends:
                    continue
                ds = bvh.ends[j]
            elif sto in S:
                ds = rp[S[sto]] - rp[j]
            else:
                continue
            tc = target_dir_child(T, b)
            if tc is None or np.linalg.norm(ds) < 1e-6:
                cmap[b] = (j, np.array([0.0, 0.0, 0.0, 1.0]))
                continue
            dt = T.gp[tc] - T.gp[b]
            ax = twist_axis(dt)
            C = frame_of(dt, ax) @ frame_of(ds, ax).T
            cmap[b] = (j, qfrommat(C))

        J = len(T.names)
        tq = np.zeros((F, J, 4))
        for b in range(J):
            p = T.parents[b]
            if b in cmap:
                j, c = cmap[b]
                delta = qmul(gq[:, j], qmul(qinv(rq[j]), qinv(c))[None])
                tq[:, b] = qmul(delta, T.gq[b][None])
            elif p >= 0:
                tq[:, b] = qmul(qmul(tq[:, p], qinv(T.gq[p])[None]), T.gq[b][None])
            else:
                tq[:, b] = T.gq[b][None]
        tq = qnorm(tq)

        # The hips: the source's, scaled by the legs.
        sl = prof["legs"]["l"]
        src_leg = np.linalg.norm(rp[S[sl[1]]] - rp[S[sl[0]]]) + np.linalg.norm(rp[S[sl[2]]] - rp[S[sl[1]]])
        scale = self.leg_len / src_leg
        hp = gp[:, hips] * scale
        origin = hp[k].copy()
        pel = np.zeros((F, 3))
        pel[:, 0] = hp[:, 0] - origin[0] + T.gp[self.pelvis][0]
        pel[:, 2] = hp[:, 2] - origin[2] + T.gp[self.pelvis][2]
        pel[:, 1] = hp[:, 1]
        place = spec.get("place", "origin")
        if place == "inplace":
            drift = smooth1d(pel[:, [0, 2]], spec.get("drift_sigma", 0.75) * fps)
            pel[:, [0, 2]] -= drift - drift[k]

        # The source's contacts: a foot low and slow. Low against the floor both feet share (their lowest ankle and
        # toe over the clip), so that a foot that never really touches down is not taken for planted.
        contacts = {}
        feet = {s: (S[prof["feet"][s][0]], S[prof["feet"][s][1]]) for s in ("l", "r")}
        lo_a = min(np.percentile(gp[:, feet[s][0], 1], 2) for s in ("l", "r")) * scale
        lo_t = min(np.percentile(gp[:, feet[s][1], 1], 2) for s in ("l", "r")) * scale
        for s in ("l", "r"):
            a, toe = feet[s]
            ha = gp[:, a, 1] * scale
            ht = gp[:, toe, 1] * scale
            va = np.linalg.norm(np.gradient(gp[:, a], axis=0), axis=1) * scale * fps
            vt = np.linalg.norm(np.gradient(gp[:, toe], axis=0), axis=1) * scale * fps
            low = np.minimum(ha - lo_a, ht - lo_t)
            slow = np.where(ha - lo_a < ht - lo_t, va, vt)
            contacts[s] = contacts_of(low, slow, fps, spec.get("contact_height", 0.035), spec.get("contact_speed", 0.2))
        if spec.get("no_contacts"):
            contacts = {s: np.zeros(F, bool) for s in ("l", "r")}

        # Hands: the source's fingers (Kimodo has them), else a hand of a library clip ("relaxed", "fist"); per side
        # as {"l": ..., "r": ...}.
        hands = spec.get("hands", "source" if prof["fingers"] else "relaxed")
        if not isinstance(hands, dict):
            hands = {"l": hands, "r": hands}
        fingers = {}
        for s in ("l", "r"):
            h = hands.get(s, "relaxed")
            if h == "source" and prof["fingers"]:
                continue
            if h == "source":
                h = "relaxed"
            clip, at = HAND_CLIPS.get(h, (h.split("@")[0], float((h.split("@") + ["0"])[1])))
            pose = hand_pose(T, self.library, clip, at)
            fingers.update({j: q for j, q in pose.items() if T.names[j].endswith("_" + s)})
        if fingers:
            for b in range(J):
                p = T.parents[b]
                if b in fingers:
                    tq[:, b] = qmul(tq[:, p], fingers[b][None])
                elif p >= 0 and _under(T, b, fingers):
                    tq[:, b] = qmul(qmul(tq[:, p], qinv(T.gq[p])[None]), T.gq[b][None])
            tq = qnorm(tq)

        if spec.get("mirror"):
            idx = [T.j(mirror_name(n)) for n in T.names]
            delta = qmul(tq, qinv(T.gq)[None])
            delta = mirror_q(delta)[:, idx]
            tq = qnorm(qmul(delta, T.gq[None]))
            pel[:, 0] = 2 * T.gp[self.pelvis][0] - pel[:, 0]
            contacts = {"l": contacts["r"], "r": contacts["l"]}

        if spec.get("loop"):
            tq, pel, contacts = self.make_loop(tq, pel, contacts, spec, fps)
            F = tq.shape[0]

        tq, pel, report = self.plant(tq, pel, contacts, spec, fps)
        if spec.get("loop"):  # the seam: how far any joint jumps from the last frame to the first (want ~0)
            _, gpw = self.fk_world(tq, pel)
            report["seam"] = round(float(np.max(np.linalg.norm(gpw[0] - gpw[-1], axis=-1))), 4)
        lqo, lto = self.to_local(tq, pel)
        report.update(source=prof["name"], scale=round(float(scale), 4), frames=int(F),
                      contacts={s: [list(map(int, x)) for x in segments(contacts[s])] for s in ("l", "r")})
        meta = {k: v for k, v in spec.items() if k in ("source", "licence", "note", "src")}
        # A Kimodo clip's prompt and seed (kimodo_batch.py leaves them beside the BVH files).
        pj = os.path.join(os.path.dirname(path), "prompt.json")
        if os.path.exists(pj):
            pr = json.load(open(pj, encoding="utf-8"))
            meta["prompt"] = " ".join(pr.get("texts", []))
            meta["seed"] = pr.get("seed")
            meta["model"] = pr.get("model")
        return Clip(spec["name"], fps, lqo, lto, bool(spec.get("loop")), meta, contacts, report)

    # -- loops: the best pair of poses in the range, the end blended into the start
    def make_loop(self, tq, pel, contacts, spec, fps):
        F = tq.shape[0]
        lo = int(spec.get("loop_min", 3.0) * fps)
        hi = min(F - 1, int(spec.get("loop_max", 8.0) * fps))
        blend = int(spec.get("loop_blend", 0.6) * fps)
        gq, gp = self.fk_world(tq, pel)
        rel = gp - gp[:, self.pelvis : self.pelvis + 1]
        rel[..., 1] += gp[:, self.pelvis : self.pelvis + 1, 1]  # the hips' height counts, their place on the floor not
        vel = np.gradient(gp, axis=0) * fps
        best, pair = None, None
        for a in range(blend, F - lo):
            for b in range(a + lo, min(F, a + hi + 1)):
                if (b - a) % 51 == 0:  # raylib would land the last sample on the end key (see write_glb)
                    continue
                d = np.mean(np.linalg.norm(rel[a] - rel[b], axis=-1)) + 0.15 * np.mean(np.linalg.norm(vel[a] - vel[b], axis=-1))
                d += 0.002 * abs((b - a) / fps - spec.get("loop_length", 6.0))
                if best is None or d < best:
                    best, pair = d, (a, b)
        if pair is None:
            raise ValueError(f"{spec['name']}: too short for a loop")
        a, b = pair
        out_q = tq[a : b + 1].copy()
        out_p = pel[a : b + 1].copy()
        n = b - a
        for i in range(max(0, n - blend), n + 1):
            w = (i - (n - blend)) / blend
            w = w * w * (3 - 2 * w)
            src = a - (n - i)  # the frames before the start, so that the end becomes the start
            out_q[i] = qslerp(out_q[i], tq[src], np.full(tq.shape[1], w))
            shift = pel[a] - pel[src]  # the hips' path continues into the start's place
            out_p[i] = out_p[i] * (1 - w) + (pel[src] + shift) * w
        c = {s: contacts[s][a : b + 1].copy() for s in contacts}
        self.loop_info = (a / fps, b / fps, float(best))
        return out_q, out_p, c

    def fk_world(self, tq, pel):
        """Positions of every joint: the pelvis where it is put, the rest hanging on it at the T-pose's lengths."""
        T = self.t
        F, J = tq.shape[0], tq.shape[1]
        gp = np.zeros((F, J, 3))
        for b in range(J):
            p = T.parents[b]
            if b == self.pelvis:
                gp[:, b] = pel
            elif p < 0:
                gp[:, b] = T.gp[b]
            else:
                gp[:, b] = gp[:, p] + qrot(qmul(tq[:, p], qinv(T.gq[p])[None]), (T.gp[b] - T.gp[p])[None])
        return tq, gp

    # -- feet on the floor
    def plant(self, tq, pel, contacts, spec, fps):
        T = self.t
        F = tq.shape[0]
        report = {}
        tq = tq.copy()
        pel = pel.copy()
        _, gp = self.fk_world(tq, pel)
        sole = {s: self.sole_height(tq, gp, s) for s in ("l", "r")}
        # The floor: in every frame with a planted foot, the lower planted sole goes to y = 0 (the source's own floor
        # may drift, or its feet disagree by a few centimetres), between them the hips' height is eased across;
        # without any plant, the clip's lowest sole.
        low = np.where(contacts["l"] & contacts["r"], np.minimum(sole["l"], sole["r"]),
                       np.where(contacts["l"], sole["l"], np.where(contacts["r"], sole["r"], np.nan)))
        if np.all(np.isnan(low)):
            lift = np.full(F, -float(np.min(np.minimum(sole["l"], sole["r"]))))
        else:
            k = np.arange(F)
            ok = ~np.isnan(low)
            lift = -smooth1d(np.interp(k, k[ok], low[ok]), spec.get("floor_sigma", 0.15) * fps)
        lift = lift + spec.get("lift", 0.0)
        pel[:, 1] += lift
        gp[..., 1] += lift[:, None]
        for s in ("l", "r"):
            sole[s] = sole[s] + lift
        report["lift"] = [round(float(lift.min()), 4), round(float(lift.max()), 4)]
        # Lying on the floor: the trunk's joints stay a body's half thickness above it (the body is thicker than the
        # source's where they differ); the hips rise by what is missing, smoothly.
        trunk = [(T.j(n), h) for n, h in (("pelvis", 0.10), ("spine_01", 0.10), ("spine_02", 0.10), ("spine_03", 0.10),
                                           ("neck_01", 0.08), ("Head", 0.09))]
        need = np.max(np.stack([h - gp[:, j, 1] for j, h in trunk], 1), 1)
        need = np.maximum(need, 0.0)
        if np.any(need > 0):
            need = np.maximum(smooth1d(need, 2.0), need)
            pel[:, 1] += need
            gp[..., 1] += need[:, None]
            for s in ("l", "r"):
                sole[s] = sole[s] + need
        report["trunk_lift_max"] = round(float(need.max()), 4)
        if spec.get("no_ik"):
            report.update(self.measure(tq, pel, contacts, fps))
            return tq, pel, report

        # Where each ankle should be.
        goal = {}
        weight = {}
        for s in ("l", "r"):
            foot = self.leg[s][2]
            g = gp[:, foot].copy()
            w = np.zeros(F)
            segs = segments(contacts[s])
            held = [np.mean(g[a:b, [0, 2]], axis=0) for a, b in segs]
            # A loop's plant across its seam is one plant: the foot stands in the same spot at the end and the start.
            if spec.get("loop") and len(segs) > 1 and segs[0][0] == 0 and segs[-1][1] == F:
                (a0, b0), (a1, b1) = segs[0], segs[-1]
                both = np.mean(np.concatenate([g[a0:b0, [0, 2]], g[a1:b1, [0, 2]]]), axis=0)
                held[0] = held[-1] = both
            reach = spec.get("plant_reach", 0.03)
            for (a, b), h in zip(segs, held):
                # Held where it stands on average, but never more than a few centimetres from where the source's foot
                # is: a foot that really pivots or shifts on the floor keeps its motion (no leg pulled straight).
                d = h[None] - g[a:b][:, [0, 2]]
                n = np.linalg.norm(d, axis=1, keepdims=True)
                d *= np.minimum(1.0, reach / np.maximum(n, 1e-9))
                g[a:b, 0] += d[:, 0]
                g[a:b, 2] += d[:, 1]
                g[a:b, 1] -= sole[s][a:b]  # the lowest sole point on the floor
                w[a:b] = 1.0
            # ease in and out of a plant over a few frames
            ramp = max(1, int(0.12 * fps))
            w = np.clip(smooth1d(w, ramp / 2.0) * 1.0, 0.0, 1.0)
            w = np.maximum(w, contacts[s].astype(float))
            gp_held = g.copy()
            g = gp[:, foot] * (1 - w)[:, None] + gp_held * w[:, None]
            # nothing below the floor
            under = sole[s] + (g[:, 1] - gp[:, foot, 1])
            g[:, 1] -= np.minimum(under, 0.0)
            goal[s], weight[s] = g, w

        # The hips sink where a leg cannot reach.
        sink = np.zeros(F)
        for s in ("l", "r"):
            hip = gp[:, self.leg[s][0]]
            d = np.linalg.norm(goal[s] - hip, axis=1)
            sink = np.maximum(sink, d - 0.995 * self.leg_len)
        sink = np.clip(sink, 0.0, spec.get("max_sink", 0.03))  # beyond that the leg stretches and the foot hovers
        if np.any(sink > 0):
            sink = np.maximum(smooth1d(sink, 2.0), sink)
            pel[:, 1] -= sink
        report["sink_max"] = round(float(sink.max()), 4)
        _, gp = self.fk_world(tq, pel)
        for s in ("l", "r"):
            tq = self.two_bone(tq, gp, s, goal[s])
            _, gp = self.fk_world(tq, pel)
        report.update(self.measure(tq, pel, contacts, fps))
        return tq, pel, report

    def two_bone(self, tq, gp, s, goal):
        """Thigh and calf turned so that the ankle reaches the goal; the foot keeps its turn in the world."""
        T = self.t
        hip_j, knee_j, ank_j = self.leg[s]
        a, b, c = gp[:, hip_j], gp[:, knee_j], gp[:, ank_j]
        la = np.linalg.norm(T.gp[knee_j] - T.gp[hip_j])
        lb = np.linalg.norm(T.gp[ank_j] - T.gp[knee_j])
        to = goal - a
        dist = np.linalg.norm(to, axis=1)
        d = np.clip(dist, abs(la - lb) + 1e-4, la + lb - 1e-4)
        u = to / np.maximum(dist, 1e-9)[:, None]
        # The knee bends to where it points now, a little forward of that (the hips' forward): a straight or slightly
        # over-stretched leg that must bend (the hips sink) bends forward, never backwards.
        fwd = qrot(tq[:, self.pelvis], qrot(qinv(T.gq[self.pelvis]), np.array([0.0, 0.0, 1.0]))[None])
        fwd = fwd - np.sum(fwd * u, axis=1, keepdims=True) * u
        side = b - a
        side = side - np.sum(side * u, axis=1, keepdims=True) * u + 0.06 * fwd
        n = np.linalg.norm(side, axis=1)
        side = np.where((n < 1e-4)[:, None], fwd, side)
        v = side / np.linalg.norm(side, axis=1, keepdims=True)
        cos_a = np.clip((la * la + d * d - lb * lb) / (2 * la * d), -1, 1)
        knee = a + u * (la * cos_a)[:, None] + v * (la * np.sqrt(1 - cos_a**2))[:, None]
        r1 = qbetween(b - a, knee - a)
        foot_world = tq[:, ank_j].copy()
        tq = tq.copy()
        # thigh and everything on it turn by r1 (in the world)
        for j in self._below(hip_j):
            tq[:, j] = qmul(r1, tq[:, j])
        nb = knee
        nc = a + qrot(r1, c - a)
        g2 = a + u * d[:, None]
        r2 = qbetween(nc - nb, g2 - nb)
        for j in self._below(knee_j):
            tq[:, j] = qmul(r2, tq[:, j])
        # the foot keeps its turn
        fix = qmul(foot_world, qinv(tq[:, ank_j]))
        for j in self._below(ank_j):
            tq[:, j] = qmul(fix, tq[:, j])
        return qnorm(tq)

    def _below(self, j):
        T = self.t
        out = []
        for b in range(len(T.names)):
            k = b
            while k >= 0 and k != j:
                k = T.parents[k]
            if k == j:
                out.append(b)
        return out

    def measure(self, tq, pel, contacts, fps):
        """Checks: feet sliding while planted, soles under the floor, knees bending backwards, elbows over-stretched."""
        T = self.t
        _, gp = self.fk_world(tq, pel)
        out = {}
        slide, under = 0.0, 0.0
        for s in ("l", "r"):
            foot = self.leg[s][2]
            for a, b in segments(contacts[s]):
                if b - a > 1:
                    pts = gp[a:b, foot][:, [0, 2]]
                    slide = max(slide, float(np.max(np.linalg.norm(pts - pts[0], axis=1))))
            sh = self.sole_height(tq, gp, s)
            under = min(under, float(np.min(sh)))
            if np.any(contacts[s]):
                out["hover_max"] = round(max(out.get("hover_max", 0.0), float(np.max(sh[contacts[s]]))), 4)
        out["slide_max"] = round(slide, 4)
        out["sole_min"] = round(under, 4)
        # Knees: the knee in front of the hip-ankle line (the shin's forward).
        back = 0
        for s in ("l", "r"):
            h, k, a = (gp[:, j] for j in self.leg[s])
            fwd = qrot(tq[:, self.pelvis], qrot(qinv(T.gq[self.pelvis]), np.array([0.0, 0.0, 1.0]))[None])
            line = a - h
            line /= np.linalg.norm(line, axis=1, keepdims=True)
            off = (k - h) - np.sum((k - h) * line, axis=1, keepdims=True) * line
            bent = np.linalg.norm(off, axis=1) > 0.03
            back += int(np.sum(bent & (np.sum(off * fwd, axis=1) < -0.01)))
        out["knees_backwards"] = back
        # Elbows: the forearm turned against the upper arm's bend (hyperextended) by more than 10 degrees.
        hyper = 0
        for s in ("l", "r"):
            u, l, h = T.j(f"upperarm_{s}"), T.j(f"lowerarm_{s}"), T.j(f"hand_{s}")
            rel = qmul(qinv(qmul(tq[:, u], qinv(T.gq[u])[None])), qmul(tq[:, l], qinv(T.gq[l])[None]))
            hyper += int(np.sum(qangle(rel) > math.radians(175)))
        out["elbow_flips"] = hyper
        # The deepest any joint of the trunk and head goes (lying on the floor: above about 0.08).
        trunk = [T.j(n) for n in ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "Head")]
        out["trunk_min"] = round(float(np.min(gp[:, trunk, 1])), 4)
        return out

    def to_local(self, tq, pel):
        T = self.t
        F, J = tq.shape[0], tq.shape[1]
        lq = np.zeros_like(tq)
        lt = np.repeat(T.lt[None], F, axis=0)
        for b in range(J):
            p = T.parents[b]
            lq[:, b] = tq[:, b] if p < 0 else qmul(qinv(tq[:, p]), tq[:, b])
        # the pelvis's place under the root (the root stays in its rest)
        r = self.root
        lt[:, self.pelvis] = qrot(qinv(T.gq[r])[None], pel - T.gp[r][None])
        return qcontinuous(qnorm(lq)), lt


def _under(T, b, fingers):
    k = T.parents[b]
    while k >= 0:
        if k in fingers:
            return True
        k = T.parents[k]
    return False


# ----------------------------------------------------------------------------------------------------------------------
# Writing the library
# ----------------------------------------------------------------------------------------------------------------------


def write_glb(path, target, clips, asset_extras=None):
    """The skeleton (its T-pose as the rest), "A_TPose" and the clips; rotations of every joint, translations of root
    and pelvis. A channel that never changes gets two keys. raylib samples every 17 ms and, past the last key's start,
    wrongly returns the second key: a clip is never a whole number of 17 ms steps long (make_loop() and fix_length())."""
    T = target
    J = len(T.names)
    blob = bytearray()
    accessors, views = [], []

    def add(arr, typ, minmax=False):
        arr = np.ascontiguousarray(arr, dtype=np.float32)
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": arr.nbytes})
        blob.extend(arr.tobytes())
        a = {"bufferView": len(views) - 1, "componentType": 5126, "count": int(arr.shape[0]), "type": typ}
        if minmax:
            a["min"] = [float(x) for x in np.atleast_1d(arr.min(axis=0))]
            a["max"] = [float(x) for x in np.atleast_1d(arr.max(axis=0))]
        accessors.append(a)
        return len(accessors) - 1

    nodes = []
    for b in range(J):
        nodes.append({"name": T.names[b], "translation": [float(x) for x in T.lt[b]],
                      "rotation": [float(x) for x in qnorm(T.lq[b])]})
        kids = T.children[b]
        if kids:
            nodes[-1]["children"] = kids
    roots = [b for b in range(J) if T.parents[b] < 0]
    nodes.append({"name": "Armature", "children": roots})
    ibm = []
    for b in range(J):
        m = np.eye(4)
        m[:3, :3] = Rotation.from_quat(T.gq[b]).as_matrix()
        m[:3, 3] = T.gp[b]
        ibm.append(np.linalg.inv(m).T.reshape(-1))  # column-major
    skin = {"name": "Armature", "joints": list(range(J)), "inverseBindMatrices": add(np.array(ibm), "MAT4")}

    animations = []
    tpose = Clip("A_TPose", 30, np.repeat(T.lq[None], 2, 0), np.repeat(T.lt[None], 2, 0), False,
                 {"note": "the T-pose of anim_library2.glb (the reference the games retarget from)"})
    for clip in [tpose] + list(clips):
        F = clip.frames
        times = np.arange(F) / clip.fps
        tin = add(times[:, None], "SCALAR", True)
        tin2 = add(np.array([[0.0], [times[-1]]]), "SCALAR", True)
        samplers, channels = [], []
        for b in range(J):
            for path_, data, typ in (("rotation", clip.lq[:, b], "VEC4"), ("translation", clip.lt[:, b], "VEC3")):
                if path_ == "translation" and T.parents[b] >= 0 and T.names[b] != "pelvis":
                    continue
                const = np.allclose(data, data[:1], atol=1e-6)
                out = add(data[[0, -1]] if const else data, typ)
                samplers.append({"input": tin2 if const else tin, "output": out, "interpolation": "LINEAR"})
                channels.append({"sampler": len(samplers) - 1, "target": {"node": b, "path": path_}})
        anim = {"name": clip.name, "samplers": samplers, "channels": channels}
        if clip.meta:
            anim["extras"] = clip.meta
        animations.append(anim)

    gl = {
        "asset": {"version": "2.0", "generator": "Cold Gold tools/retarget_bvh.py"},
        "scene": 0,
        "scenes": [{"nodes": [J]}],
        "nodes": nodes,
        "skins": [skin],
        "animations": animations,
        "accessors": accessors,
        "bufferViews": views,
        "buffers": [{"byteLength": len(blob)}],
    }
    if asset_extras:
        gl["asset"]["extras"] = asset_extras
    js = json.dumps(gl, separators=(",", ":")).encode("utf-8")
    while len(js) % 4:
        js += b" "
    while len(blob) % 4:
        blob.append(0)
    total = 12 + 8 + len(js) + 8 + len(blob)
    with open(path, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, total))
        f.write(struct.pack("<II", len(js), 0x4E4F534A))
        f.write(js)
        f.write(struct.pack("<II", len(blob), 0x004E4942))
        f.write(bytes(blob))


def fix_length(clip):
    """Drops the last frame of a one-shot whose length is a whole number of raylib's 17 ms steps (see write_glb)."""
    if not clip.loop and (clip.frames - 1) % 51 == 0 and clip.fps == 30:
        clip.lq, clip.lt = clip.lq[:-1], clip.lt[:-1]
    return clip


# ----------------------------------------------------------------------------------------------------------------------
# Stick-figure sheets (a quick look before the game's own pictures)
# ----------------------------------------------------------------------------------------------------------------------


def sheet(target, clip, path, columns=8):
    from PIL import Image, ImageDraw

    T = target
    tq = np.zeros_like(clip.lq)
    gp = np.zeros_like(clip.lt)
    for b in range(len(T.names)):
        p = T.parents[b]
        if p < 0:
            tq[:, b] = clip.lq[:, b]
            gp[:, b] = clip.lt[:, b]
        else:
            tq[:, b] = qmul(tq[:, p], clip.lq[:, b])
            gp[:, b] = gp[:, p] + qrot(tq[:, p], clip.lt[:, b])
    F = clip.frames
    picks = np.linspace(0, F - 1, columns).round().astype(int)
    W, H, pad = 190, 260, 10
    img = Image.new("RGB", (columns * W, 2 * H + 30), (248, 248, 244))
    dr = ImageDraw.Draw(img)
    dr.text((6, 4), f"{clip.name}  {F} frames {F / clip.fps:.2f} s  {'loop' if clip.loop else ''}  "
                    f"{json.dumps(clip.report.get('slide_max'))} slide, sole {clip.report.get('sole_min')}", fill=(0, 0, 0))
    skip = ("index_", "middle_", "ring_", "pinky_", "thumb_")
    for c, f in enumerate(picks):
        for row, (ax, sign) in enumerate(((0, 1.0), (2, 1.0))):  # from the front (its left on our right), from its right
            ox, oy = c * W + W // 2, 30 + row * H + H - 24
            cx = np.mean(gp[:, T.j("pelvis"), ax])
            sc = 105.0

            def P(v):
                return (ox + sign * (v[ax] - cx) * sc, oy - v[1] * sc)

            dr.line([(c * W + pad, oy), ((c + 1) * W - pad, oy)], fill=(120, 160, 120), width=2)
            for b in range(len(T.names)):
                p = T.parents[b]
                if p < 0 or T.names[p] == "root" or any(T.names[b].startswith(s) for s in skip):
                    continue
                n = T.names[b]
                col = (40, 90, 200) if n.endswith("_l") else (200, 50, 40) if n.endswith("_r") else (30, 30, 30)
                dr.line([P(gp[f, p]), P(gp[f, b])], fill=col, width=3)
            for s in ("l", "r"):
                if s in clip.contacts and len(clip.contacts[s]) == F and clip.contacts[s][f]:
                    x, y = P(gp[f, T.j(f"foot_{s}")])
                    dr.ellipse([x - 5, y - 5, x + 5, y + 5], outline=(0, 150, 0), width=2)
            dr.text((c * W + 6, 30 + row * H + 4), f"{f / clip.fps:.2f}s {'front' if row == 0 else 'side'}", fill=(90, 90, 90))
    img.save(path)


# ----------------------------------------------------------------------------------------------------------------------
# Commands
# ----------------------------------------------------------------------------------------------------------------------


def cmd_build(args):
    spec = json.load(open(args.spec, encoding="utf-8"))
    repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))  # the game's folder (tools/..)
    tgt_path = os.path.join(repo, spec.get("target", "assets/models/quaternius/anim_library2.glb"))
    target = Target(tgt_path)
    rt = Retargeter(target)
    fps = spec.get("fps", 30)
    root = spec.get("motion_root", "G:/Tools/Motion")
    only = {n for n in (args.only or "").split(",") if n}
    clips, report = [], {}
    defaults = spec.get("defaults", {})
    for c in spec["clips"]:
        if only and c["name"] not in only:
            continue
        cs = dict(defaults, **c)
        src = spec.get("sources", {}).get(cs.get("source"))
        if src:  # the source's name and licence travel with the clip (the glTF animation's extras)
            cs["source"], cs["licence"] = src["name"], src["licence"]
        clip = fix_length(rt.run(cs, root, fps))
        if getattr(rt, "loop_info", None) and cs.get("loop"):
            clip.report["loop"] = [round(x, 3) for x in rt.loop_info]
            rt.loop_info = None
        clips.append(clip)
        report[clip.name] = clip.report
        print(f"{clip.name:28s} {clip.frames:4d} f  {json.dumps(clip.report)}", flush=True)
        if args.sheets:
            os.makedirs(args.sheets, exist_ok=True)
            sheet(target, clip, os.path.join(args.sheets, clip.name + ".png"), args.columns)
    if only and os.path.exists(args.out) and not args.replace:
        # Keep the library's other clips: read them back.
        old = Library(args.out)
        keep = [old.clip(n) for n in old.names if n not in only and n != "A_TPose"]
        names = [c["name"] for c in spec["clips"]]
        clips = sorted(keep + clips, key=lambda k: names.index(k.name) if k.name in names else 1e9)
    extras = {"about": spec.get("about", ""), "sources": spec.get("sources", {})}
    write_glb(args.out, target, clips, extras)
    print(f"wrote {args.out}: {len(clips)} clips, {os.path.getsize(args.out) / 1e6:.2f} MB")
    if args.report:
        json.dump(report, open(args.report, "w", encoding="utf-8"), indent=1)


class Library:
    """A library written by write_glb, read back clip by clip (its own frames, not raylib's)."""

    def __init__(self, path):
        self.t = Target(path)
        self.names = list(self.t.clips)

    def clip(self, name):
        T = self.t
        a = T.clips[name]
        tin = None
        for s in a["samplers"]:
            t = accessor(T.js, T.bufs, s["input"])[:, 0]
            if tin is None or len(t) > len(tin):
                tin = t
        F = len(tin)
        fps = round((F - 1) / tin[-1]) if F > 1 and tin[-1] > 0 else 30
        lq = np.repeat(T.lq[None], F, 0)
        lt = np.repeat(T.lt[None], F, 0)
        for ch in a["channels"]:
            s = a["samplers"][ch["sampler"]]
            v = accessor(T.js, T.bufs, s["output"])
            if len(v) != F:
                v = np.repeat(v[:1], F, 0)
            (lq if ch["target"]["path"] == "rotation" else lt)[:, ch["target"]["node"]] = v
        return Clip(name, fps, lq, lt, name.endswith("_Loop") or "_Loop" in name, a.get("extras", {}))


def cmd_info(args):
    b = Bvh(args.bvh)
    print(f"{args.bvh}: {len(b.names)} joints, {b.frames} frames at {1 / b.dt:.1f} fps ({b.frames * b.dt:.1f} s)")
    try:
        print("profile:", profile_of(b)["name"])
    except ValueError as e:
        print(e)
    for j, n in enumerate(b.names):
        print(f"  {j:3d} {n:22s} parent {b.parents[j]:3d} offset {np.round(b.offsets[j], 3)} {' '.join(b.channels[j])}")


def cmd_list(args):
    lib = Library(args.glb)
    for n in lib.names:
        c = lib.clip(n)
        print(f"  {n:30s} {c.frames:4d} frames {c.frames / c.fps:6.2f} s  {json.dumps(c.meta, ensure_ascii=False)[:120]}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    b = sub.add_parser("build")
    b.add_argument("spec")
    b.add_argument("out")
    b.add_argument("--only")
    b.add_argument("--replace", action="store_true", help="with --only: write only those clips")
    b.add_argument("--sheets")
    b.add_argument("--report")
    b.add_argument("--columns", type=int, default=8)
    i = sub.add_parser("info")
    i.add_argument("bvh")
    li = sub.add_parser("list")
    li.add_argument("glb")
    args = ap.parse_args()
    {"build": cmd_build, "info": cmd_info, "list": cmd_list}[args.cmd](args)


if __name__ == "__main__":
    main()
