"""Paints the snowy conifers' pictures with FLUX.2 (local, in WSL) and lays them out as the trees' atlas.

    python tools/make_trees.py tasks     writes tools/trees_raw/tasks.json (the prompts)
    python tools/make_trees.py paint     waits for a quiet GPU, holds the GPU card, paints what is missing
    python tools/make_trees.py build     tools/trees_raw/*.jpg -> assets/textures/trees/branches.png

The branches, the dead twigs and the spruce tops are painted on a flat magenta background, which is keyed out here
(magenta is in nothing a tree has: not in green needles, not in white snow, not in brown or grey wood); the bark is
painted as a texture and made seamless across. The atlas (1024 x 1024, RGBA) holds:

    branch cards   512 x 256 each, the stem at the middle of the left edge, the tip to the right:
                   (0, 0) spruce A, (512, 0) spruce B, (0, 256) silver fir, (512, 256) dead spruce
    tree tops      256 x 512 each, the leader at the top: (0, 512) spruce, (384, 512) silver fir
    bark strips    128 x 512 each, seamless across: (256, 512) spruce, (640, 512) dead wood

Colours bleed into the transparent texels round each picture (push-pull), so the mipmaps do not fringe dark. The
renderer reads the atlas once (Renderer::init) and bakes the far trees' pictures from the near trees at run time.

The shared GPU rule: the card is taken with G:/Tools/Games/gpu_card.py (atomic, with a heartbeat; it waits its turn) and
given back at the end; with less than 24000 MB free, or a pause, it is given back at once and taken again later.

@author Rene Weller
"""
import json
import os
import random
import subprocess
import sys
import time

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, 'tools', 'trees_raw')
OUT = os.path.join(ROOT, 'assets', 'textures', 'trees')
GAMES = 'G:/Tools/Games'
FLUX = '/mnt/g/Tools/Games/DarkConcordance/tools/flux_wsl.py'
NEED_MB = 24000

NO_TEXT = ' No text, no letters, no numbers, no logo, no watermark, no signature.'
MAGENTA = (' The branch is isolated on a perfectly flat, solid, uniform bright magenta background (pure #FF00FF) that '
           'fills all the rest of the picture, with no shadow and no gradient on it. Even soft daylight from above, '
           'sharp focus, high detail, photorealistic.')

BRANCH = ('Studio photograph seen exactly from above: one single branch of a {kind} lying flat. The {stem} main stem '
          'starts at the middle of the left edge of the picture and runs straight to the right; many side twigs fan '
          'out from it to both sides, forming one long flat spray that is widest in the middle and pointed at its '
          'right tip, filling most of the picture. {needles}' + MAGENTA + NO_TEXT)

# name: (prompt, width, height, seed)
TASKS = {
    'spruce_a': (BRANCH.format(kind='Norway spruce tree', stem='brown woody',
                               needles='The twigs are densely covered with short dark green needles, and a thick layer '
                                       'of fresh white powder snow lies on top of them in soft clumps.'), 1024, 512, 11),
    'spruce_b': (BRANCH.format(kind='Norway spruce tree', stem='brown woody',
                               needles='The twigs are densely covered with short dark green needles, and fresh white '
                                       'snow lies on the twigs in a thinner layer, the green showing between the '
                                       'clumps.'), 1024, 512, 23),
    'spruce_c': (BRANCH.format(kind='Norway spruce tree', stem='brown woody',
                               needles='The twigs are densely covered with short dark green needles, and a thick layer '
                                       'of fresh white powder snow lies on top of them in soft clumps.'), 1024, 512, 37),
    'fir_a': (BRANCH.format(kind='silver fir tree', stem='grey-brown',
                            needles='The twigs carry flat sprays of soft, glossy dark green needles in two neat rows, '
                                    'and a layer of fresh white snow lies on top of them.'), 1024, 512, 41),
    'fir_b': (BRANCH.format(kind='silver fir tree', stem='grey-brown',
                            needles='The twigs carry flat sprays of soft, glossy dark green needles in two neat rows, '
                                    'and a layer of fresh white snow lies on top of them.'), 1024, 512, 53),
    'dead_a': (BRANCH.format(kind='dead, dry spruce tree without any needles', stem='grey weathered',
                             needles='Only thin bare brittle grey twigs, no needles at all, with a little fresh white '
                                     'snow lying along the twigs.'), 1024, 512, 61),
    'dead_b': (BRANCH.format(kind='dead, dry spruce tree without any needles', stem='grey weathered',
                             needles='Only thin bare brittle grey twigs, no needles at all, with a little fresh white '
                                     'snow lying along the twigs.'), 1024, 512, 67),
    'top_spruce': ('Photograph of the pointed top of a snow-covered Norway spruce tree, seen from the side at the same '
                   'height: the narrow cone of its top two metres with the thin upright leader shoot at the top centre, '
                   'short branches drooping under heavy white snow, dense dark green needles. The treetop is isolated on '
                   'a perfectly flat, solid, uniform bright magenta background (pure #FF00FF) that fills all the rest of '
                   'the picture. Even soft daylight, sharp focus, photorealistic.' + NO_TEXT, 512, 1024, 71),
    'top_fir': ('Photograph of the top of a snow-covered silver fir tree, seen from the side at the same height: a '
                'slightly rounded narrow cone with a short upright leader shoot at the top centre, flat layered '
                'branches carrying fresh white snow, dark green needles. The treetop is isolated on a perfectly flat, '
                'solid, uniform bright magenta background (pure #FF00FF) that fills all the rest of the picture. Even '
                'soft daylight, sharp focus, photorealistic.' + NO_TEXT, 512, 1024, 79),
    'bark_spruce': ('Seamless tileable texture, flat orthographic close-up of the bark of an old Norway spruce trunk: '
                    'thin grey-brown and reddish-brown scaly bark plates, small cracks, a few flecks of pale green '
                    'lichen, flat even lighting, no shadows, photorealistic, highly detailed, filling the whole '
                    'frame.' + NO_TEXT, 1024, 1024, 83),
    'bark_dead': ('Seamless tileable texture, flat orthographic close-up of the weathered silver-grey wood of a dead '
                  'tree trunk without bark: long vertical cracks and fine wood grain, a few dark knots, flat even '
                  'lighting, no shadows, photorealistic, highly detailed, filling the whole frame.' + NO_TEXT,
                  1024, 1024, 89),
}


def write_tasks():
    os.makedirs(RAW, exist_ok=True)
    tasks = [{'prompt': p, 'out': os.path.join(RAW, n + '.jpg').replace('\\', '/'), 'width': w, 'height': h,
              'seed': s} for n, (p, w, h, s) in TASKS.items()]
    with open(os.path.join(RAW, 'tasks.json'), 'w', encoding='utf-8') as f:
        json.dump(tasks, f, indent=1)
    print(len(tasks), 'tasks')


def own_game_running():
    """A Cold Gold of this checkout (or one named in TREES_GAME_PATHS) is running: no painting beside it."""
    mine = [ROOT.lower()] + [p.lower() for p in os.environ.get('TREES_GAME_PATHS', '').split(';') if p]
    out = subprocess.run(['powershell', '-NoProfile', '-Command',
                          'Get-Process ColdGold -ErrorAction SilentlyContinue | ForEach-Object { $_.Path }'],
                         capture_output=True, text=True).stdout.lower()
    return any(m.replace('/', '\\') in out.replace('/', '\\') for m in mine)


def paint():
    """Waits for the GPU card, takes it, paints, gives it back."""
    write_tasks()
    sys.path.insert(0, GAMES)
    import gpu_card
    while True:
        with gpu_card.hold('Cold Gold trees-venue: FLUX tree branches (tools/make_trees.py)') as card:
            # A marker for whoever must not start the game meanwhile (TREES_PAINT_MARK); a run that slipped in just
            # before it ends first.
            mark = os.environ.get('TREES_PAINT_MARK')
            if mark:
                open(mark, 'w').close()
            while own_game_running():
                time.sleep(2)
            if not card.is_ours() or not gpu_quiet_but_ours():
                if mark and os.path.exists(mark):
                    os.remove(mark)
                card.release()
                time.sleep(20 + random.randint(0, 20))
                continue
            print(time.strftime('%H:%M:%S'), 'GPU free, painting', flush=True)
            try:
                spec = '/mnt/' + RAW[0].lower() + RAW[2:].replace('\\', '/') + '/tasks.json'
                rc = subprocess.run(['wsl', '-d', 'Ubuntu-22.04', '--', '~/miniconda3/envs/flux/bin/python', FLUX,
                                     spec]).returncode
            finally:
                if mark and os.path.exists(mark):
                    os.remove(mark)
            print(time.strftime('%H:%M:%S'), 'painted, rc', rc, flush=True)
            return rc


def gpu_quiet_but_ours():
    """After taking the card: nobody paused, the memory still free."""
    if os.path.exists(os.path.join(GAMES, 'GPU_PAUSE.txt')):
        return False
    try:
        free = int(subprocess.run(['nvidia-smi', '--query-gpu=memory.free', '--format=csv,noheader,nounits'],
                                  capture_output=True, text=True).stdout.split()[0])
    except Exception:  # noqa: BLE001
        free = 0
    return free >= NEED_MB


# ---------------------------------------------------------------------------------------------------------------------
# The atlas.

def key_magenta(rgb):
    """Alpha from how magenta a pixel is, measured against the background and against its own brightness (so the branch's
    shadow on the background goes too). Only pixels with no magenta in them keep their colour; the edges take theirs from
    the needles beside them: what is left of a mixed pixel after taking the magenta out would be a red fringe."""
    f = rgb.astype(np.float32)
    r, g, b = f[..., 0], f[..., 1], f[..., 2]
    ground = np.median(np.concatenate([f[:6].reshape(-1, 3), f[-6:].reshape(-1, 3)]), axis=0)
    full = (min(ground[0], ground[2]) - ground[1]) / max(ground[0], ground[2])
    much = np.maximum(np.minimum(r, b) - g, 0.0) / np.maximum(np.maximum(r, b), 24.0) / full
    alpha = 1.0 - np.clip((much - 0.12) / 0.55, 0.0, 1.0)
    # The mixed ones: more red than any bark, or the ground's own colour shining through.
    clean = (much < 0.03) & (r < 1.45 * g + 12.0)
    return np.clip(push_pull(f * clean[..., None], clean.astype(np.float32)), 0, 255), alpha


def push_pull(rgb, alpha):
    """The colours of the opaque texels spread into the transparent ones (each level averages the one below it)."""
    h, w = alpha.shape
    levels = [(rgb * alpha[..., None], alpha.copy())]
    while min(levels[-1][1].shape) > 1:
        c, a = levels[-1]
        hh, ww = a.shape[0] // 2 * 2, a.shape[1] // 2 * 2
        c, a = c[:hh, :ww], a[:hh, :ww]
        c2 = (c[0::2, 0::2] + c[1::2, 0::2] + c[0::2, 1::2] + c[1::2, 1::2])
        a2 = (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2])
        levels.append((c2, a2))
    filled = levels[-1][0] / np.maximum(levels[-1][1], 1e-6)[..., None]
    for c, a in reversed(levels[:-1]):
        up = np.repeat(np.repeat(filled, 2, axis=0), 2, axis=1)
        up = np.pad(up, ((0, a.shape[0] - up.shape[0]), (0, a.shape[1] - up.shape[1]), (0, 0)), mode='edge')
        own = c / np.maximum(a, 1e-6)[..., None]
        filled = np.where((a > 1e-3)[..., None], own, up)
    return filled[:h, :w]


def cutout(name, size, anchor):
    """A keyed picture fitted into size (w, h): anchor 'left' puts its left end at the left edge, middle height;
    'bottom' its foot at the bottom, middle width. Returns RGBA as floats."""
    img = Image.open(os.path.join(RAW, name + '.jpg')).convert('RGB')
    rgb, alpha = key_magenta(np.asarray(img))
    # Only what is clearly part of the tree decides the bounds.
    ys, xs = np.nonzero(alpha > 0.5)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    if anchor == 'left':
        # The bare stem before the first twigs would leave a hole round the trunk: only a stub of it stays.
        wide = np.array([np.ptp(np.nonzero(col > 0.5)[0]) if (col > 0.5).any() else 0 for col in alpha[:, x0:x1].T])
        x0 += max(0, int(np.argmax(wide > 0.30 * wide.max())) - (x1 - x0) // 40)
    rgb, alpha = rgb[y0:y1, x0:x1], alpha[y0:y1, x0:x1]
    w, h = size
    margin = 6
    scale = min((w - 2 * margin) / rgb.shape[1], (h - 2 * margin) / rgb.shape[0])
    nw, nh = max(1, int(rgb.shape[1] * scale)), max(1, int(rgb.shape[0] * scale))
    nh = min(h - 2 * margin, int(nh * 1.25))   # a slim branch may be a little fuller than painted, a top a little taller
    # Scaled premultiplied, so no magenta-dark fringe comes in from the background.
    pm = np.concatenate([rgb * alpha[..., None], alpha[..., None] * 255.0], axis=2)
    pm_img = Image.fromarray(np.clip(pm, 0, 255).astype(np.uint8), 'RGBA')
    pm = np.asarray(pm_img.resize((nw, nh), Image.BOX if scale < 0.6 else Image.BICUBIC)).astype(np.float32)
    a = pm[..., 3] / 255.0
    a[a < 0.06] = 0.0   # (a thin rest has no colour worth dividing out)
    c = np.clip(pm[..., :3] / np.maximum(a, 1e-3)[..., None], 0, 255)
    out_c = np.zeros((h, w, 3), np.float32)
    out_a = np.zeros((h, w), np.float32)
    if anchor == 'left':
        ox, oy = margin, (h - nh) // 2
    else:
        ox, oy = (w - nw) // 2, h - margin - nh
    out_c[oy:oy + nh, ox:ox + nw] = c
    out_a[oy:oy + nh, ox:ox + nw] = a
    return push_pull(out_c, out_a), out_a


def greener(c):
    """A live branch's needles without the brown the painting gave their tips: round every branch it would draw a rim. The
    stem along the middle keeps its colour, and so does the snow (it has none)."""
    r, g, b = c[..., 0], c[..., 1], c[..., 2]
    top = np.maximum(c.max(axis=2), 1.0)
    brown = np.clip((r - 0.86 * g) / (0.25 * top), 0.0, 1.0) * np.clip(((top - c.min(axis=2)) / top - 0.12) / 0.15, 0.0, 1.0)
    h = c.shape[0]
    off = np.abs(np.arange(h) - h / 2)[:, None] / h
    brown *= np.clip((off - 0.03) / 0.04, 0.0, 1.0)
    want = np.stack([g * 0.70, g * 1.0, g * 0.66], axis=2)
    return c + (want - c) * brown[..., None]


def bark(name, size):
    """A bark strip (w, h) from the painted texture: scaled, cut, its left and right edges cross-faded."""
    w, h = size
    img = Image.open(os.path.join(RAW, name + '.jpg')).convert('RGB').resize((h, h), Image.LANCZOS)
    a = np.asarray(img).astype(np.float32)
    strip = a[:, : w + w // 2]
    # The last third of the extra columns fades over the first ones: the strip wraps without a seam.
    over = w // 2
    t = np.linspace(0.0, 1.0, over)[None, :, None]
    body = strip[:, :w].copy()
    body[:, :over] = strip[:, w:w + over] * (1.0 - t) + strip[:, :over] * t
    return body


def build():
    os.makedirs(OUT, exist_ok=True)
    atlas_c = np.zeros((1024, 1024, 3), np.float32)
    atlas_a = np.zeros((1024, 1024), np.float32)

    def put(x, y, c, a):
        atlas_c[y:y + c.shape[0], x:x + c.shape[1]] = c
        atlas_a[y:y + c.shape[0], x:x + c.shape[1]] = a

    pick = json.load(open(os.path.join(RAW, 'pick.json'), encoding='utf-8')) if os.path.exists(
        os.path.join(RAW, 'pick.json')) else {}
    cells = [(pick.get('spruce_a', 'spruce_a'), 0, 0), (pick.get('spruce_b', 'spruce_b'), 512, 0),
             (pick.get('fir', 'fir_a'), 0, 256), (pick.get('dead', 'dead_a'), 512, 256)]
    for name, x, y in cells:
        c, a = cutout(name, (512, 256), 'left')
        if not name.startswith('dead'):
            c = greener(c)
        put(x, y, c, a)
    for name, x in ((pick.get('top_spruce', 'top_spruce'), 0), (pick.get('top_fir', 'top_fir'), 384)):
        c, a = cutout(name, (256, 512), 'bottom')
        put(x, 512, c, a)
    for name, x in (('bark_spruce', 256), ('bark_dead', 640)):
        put(x, 512, bark(name, (128, 512)), np.ones((512, 128), np.float32))
    rgba = np.concatenate([np.clip(atlas_c, 0, 255), atlas_a[..., None] * 255.0], axis=2)
    Image.fromarray(np.round(rgba).astype(np.uint8), 'RGBA').save(os.path.join(OUT, 'branches.png'), optimize=True)
    print('wrote', os.path.join(OUT, 'branches.png'))


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'build'
    if cmd == 'tasks':
        write_tasks()
    elif cmd == 'paint':
        sys.exit(paint() or 0)
    else:
        build()
