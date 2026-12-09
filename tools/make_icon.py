"""Draws Cold Gold's icon: a ski jumper in the V, dark against a gold medal that hangs on its ribbon in the icy winter
sky, high above the white landing hill.

Writes res/coldgold.ico (16 to 256 px, the Windows program icon), res/coldgold.png (512 px) and
src/IconPng.h (a 128 px PNG as bytes: the window's icon on every platform).

    python tools/make_icon.py

@author Rene Weller
"""
import io
import math
import os

from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
S = 2048                # drawn this large, then scaled down smoothly


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))


def gradient(draw, box, stops):
    """A vertical gradient through (t, colour) stops inside box."""
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        t = (y - y0) / max(1, y1 - y0 - 1)
        for k in range(len(stops) - 1):
            if stops[k][0] <= t <= stops[k + 1][0]:
                u = (t - stops[k][0]) / (stops[k + 1][0] - stops[k][0])
                draw.line([(x0, y), (x1, y)], fill=lerp(stops[k][1], stops[k + 1][1], u))
                break


def thick(draw, a, b, width, fill):
    """A line with round ends."""
    draw.line([a, b], fill=fill, width=int(width))
    r = width / 2
    for p in (a, b):
        draw.ellipse((p[0] - r, p[1] - r, p[0] + r, p[1] + r), fill=fill)


def icon():
    img = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    scene = Image.new('RGBA', (S, S))
    d = ImageDraw.Draw(scene)

    # The winter sky: deep blue above, icy and pale towards the mountains.
    gradient(d, (0, 0, S, S), [(0.0, (10, 26, 74)), (0.42, (40, 98, 186)), (0.74, (150, 204, 238)),
                               (1.0, (214, 238, 252))])
    sx, sy, sr = int(S * 0.56), int(S * 0.47), int(S * 0.23)
    glow = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    ImageDraw.Draw(glow).ellipse((sx - sr * 1.6, sy - sr * 1.6, sx + sr * 1.6, sy + sr * 1.6), fill=(236, 246, 255, 95))
    scene.alpha_composite(glow.filter(ImageFilter.GaussianBlur(S * 0.06)))

    # The ribbon: two bands from the top edge down to the medal, white with an ice blue stripe.
    band = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    bd = ImageDraw.Draw(band)
    for top, bottom, shade in (((0.33, 0.45), (0.50, 0.585), 1.0), ((0.79, 0.67), (0.62, 0.535), 0.86)):
        quad = [(S * top[0], -S * 0.02), (S * top[1], -S * 0.02), (S * bottom[1], S * 0.27), (S * bottom[0], S * 0.27)]
        bd.polygon(quad, fill=tuple(int(c * shade) for c in (246, 250, 255)) + (255,))
        mid = lambda u, v: ((quad[0][0] * (1 - u) + quad[1][0] * u) * (1 - v) + (quad[3][0] * (1 - u) + quad[2][0] * u) * v,
                            -S * 0.02 * (1 - v) + S * 0.27 * v)
        bd.polygon([mid(0.36, 0), mid(0.64, 0), mid(0.64, 1), mid(0.36, 1)],
                   fill=tuple(int(c * shade) for c in (70, 150, 230)) + (255,))
    scene.alpha_composite(band)

    # The medal: gold, lit from above, a darker rim and a bright inner ring, a little loop where the ribbon holds it.
    medal = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    md = ImageDraw.Draw(medal)
    lr = S * 0.03
    md.ellipse((sx - lr, sy - sr - lr * 1.6, sx + lr, sy - sr + lr * 0.4), outline=(196, 138, 26, 255), width=int(S * 0.014))
    disc = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    gradient(ImageDraw.Draw(disc), (0, sy - sr, S, sy + sr), [(0.0, (255, 236, 150)), (0.5, (246, 196, 64)),
                                                               (1.0, (204, 138, 22))])
    mask = Image.new('L', (S, S), 0)
    ImageDraw.Draw(mask).ellipse((sx - sr, sy - sr, sx + sr, sy + sr), fill=255)
    medal.paste(disc, (0, 0), mask)
    md.ellipse((sx - sr, sy - sr, sx + sr, sy + sr), outline=(176, 112, 14, 255), width=int(S * 0.022))
    ir = sr * 0.80
    md.ellipse((sx - ir, sy - ir, sx + ir, sy + ir), outline=(255, 238, 168, 255), width=int(S * 0.008))
    scene.alpha_composite(medal)

    # Mountains far behind, a darker ridge before them.
    far = [(0, S * 0.80)]
    for i in range(13):
        x = S * i / 12
        far.append((x, S * (0.70 + 0.05 * math.sin(i * 1.9) + (0.04 if i % 2 else -0.02))))
    far += [(S, S * 0.80), (S, S), (0, S)]
    d.polygon(far, fill=(120, 136, 196))
    near = [(0, S * 0.86)]
    for i in range(9):
        x = S * i / 8
        near.append((x, S * (0.80 + 0.04 * math.sin(i * 2.7 + 1.0))))
    near += [(S, S), (0, S)]
    d.polygon(near, fill=(76, 92, 152))

    # The landing hill: white, falling away to the right, lines across it.
    hill = []
    for i in range(41):
        t = i / 40
        x = S * t
        y = S * (0.70 + 0.34 * (t * t * (3 - 2 * t)) ** 1.15)
        hill.append((x, y))
    d.polygon(hill + [(S, S), (0, S)], fill=(244, 248, 255))
    # The lines on the slope, across it: blue every ten metres, the red one at the hill size.
    for i, t in enumerate((0.42, 0.53, 0.64, 0.75, 0.86)):
        x = S * t
        y = S * (0.70 + 0.34 * (t * t * (3 - 2 * t)) ** 1.15)
        colour = (40, 90, 200) if i != 4 else (210, 40, 40)
        d.line([(x, y + S * 0.01), (x - S * 0.05, y + S * 0.14)], fill=colour, width=int(S * 0.009))

    # The jumper in the V, backlit: legs, body and arms almost along the skis, the helmet ahead, the yellow skis
    # from his boots forward and apart, catching the sun.
    P = lambda x, y: (S * x, S * y)
    body = (16, 22, 48)
    ski = (252, 202, 36)
    for width, colour in ((S * 0.040, body), (S * 0.024, ski)):
        thick(d, P(0.27, 0.655), P(0.86, 0.43), width, colour)
        thick(d, P(0.28, 0.665), P(0.83, 0.565), width, colour)
    thick(d, P(0.395, 0.60), P(0.545, 0.468), S * 0.040, body)    # one leg
    thick(d, P(0.405, 0.622), P(0.552, 0.488), S * 0.040, body)   # the other, a little apart
    d.ellipse((S * 0.37, S * 0.585, S * 0.43, S * 0.640), fill=body)   # the boots on the skis
    thick(d, P(0.55, 0.475), P(0.655, 0.405), S * 0.068, body)    # the back
    thick(d, P(0.645, 0.425), P(0.50, 0.522), S * 0.024, body)    # the arm along the body
    head = P(0.712, 0.368)
    hr = S * 0.043
    d.ellipse((head[0] - hr, head[1] - hr, head[0] + hr, head[1] + hr), fill=body)
    # The goggles' glint and a rim of light along the back.
    rim = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rim)
    rd.arc((head[0] - hr, head[1] - hr, head[0] + hr, head[1] + hr), 210, 330, fill=(255, 226, 170, 255),
           width=int(S * 0.008))
    rd.line([P(0.56, 0.446), P(0.648, 0.378)], fill=(255, 226, 170, 210), width=int(S * 0.007))
    rd.ellipse((head[0] + hr * 0.25, head[1] - hr * 0.05, head[0] + hr * 0.95, head[1] + hr * 0.45),
               fill=(255, 150, 50, 255))
    scene.alpha_composite(rim.filter(ImageFilter.GaussianBlur(S * 0.002)))

    # A rounded tile, as the family's icons.
    tile = Image.new('L', (S, S), 0)
    ImageDraw.Draw(tile).rounded_rectangle((0, 0, S - 1, S - 1), radius=int(S * 0.18), fill=255)
    img.paste(scene, (0, 0), tile)
    return img


def main():
    big = icon()
    os.makedirs(os.path.join(ROOT, 'res'), exist_ok=True)
    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    big.resize((256, 256), Image.LANCZOS).save(os.path.join(ROOT, 'res', 'coldgold.ico'), sizes=[(s, s) for s in sizes])
    big.resize((512, 512), Image.LANCZOS).save(os.path.join(ROOT, 'res', 'coldgold.png'))
    buf = io.BytesIO()
    big.resize((128, 128), Image.LANCZOS).save(buf, 'PNG', optimize=True)
    data = buf.getvalue()
    lines = ['/**', ' * @file IconPng.h', " * @brief The program's icon as a 128 px PNG (tools/make_icon.py writes it).",
             ' * @author Rene Weller', ' */', '#pragma once', '', 'namespace coldgold', '{', '',
             '/** @brief The PNG file. */', 'inline constexpr unsigned char IconPng[] = {']
    for i in range(0, len(data), 20):
        lines.append('    ' + ', '.join(str(b) for b in data[i:i + 20]) + ',')
    lines += ['};', '', '}   // namespace coldgold', '']
    open(os.path.join(ROOT, 'src', 'IconPng.h'), 'w', newline='\n').write('\n'.join(lines))
    print('icon:', len(data), 'bytes of PNG')


if __name__ == '__main__':
    main()
