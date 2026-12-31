#!/usr/bin/env python3
"""Cold Gold: the pictures with the game's name on them, for GitHub, itch.io and YouTube, all from the game's own shots.

  python tools/store_card.py [--shots dist/store_clean] [--out dist/store_art]

  social-preview.jpg   1280 x 640, under 1 MB: what GitHub shows when the project is linked (also copied to docs/)
  cover.png             630 x 500: itch.io's cover, the painting (docs/art/painting.jpg) with the name
  banner.png, background.jpg   the head and the ground of the itch.io page
  thumb_trailer.jpg, thumb_gameplay.jpg   1280 x 720: YouTube
  end_<lang>.png       1920 x 1080: the trailer's last picture (tools/trailer.py calls card() itself)

--shots is a folder of pictures without the game's display (tools/store_shots.py --clean). The grounds that are always
needed lie in docs/art, so card() works without a run of the game.
"""
import argparse
import shutil
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "docs" / "art"
INK, SOFT, GOLD, NIGHT = (240, 245, 252), (196, 210, 230), (255, 196, 64), (8, 16, 34)
SPORTS = 23   # as the game's menu counts them (sportCount() in GameMenu.cpp)
WORDS = {
    "en": ("%d winter sports, no button-mashing" % SPORTS, "Windows  \u00b7  Linux  \u00b7  Steam Deck"),
    "de": ("%d Wintersportarten, kein Tastenh\u00e4mmern" % SPORTS, "Windows  \u00b7  Linux  \u00b7  Steam Deck"),
}


def font(size):
    return ImageFont.truetype(str(ROOT / "assets" / "fonts" / "Barlow-Regular.ttf"), round(size))


def fill(picture, w, h, focus=(0.5, 0.5)):
    """A picture cut to w x h round its focus."""
    im = picture if isinstance(picture, Image.Image) else Image.open(picture)
    im = im.convert("RGB")
    scale = max(w / im.width, h / im.height)
    im = im.resize((max(w, round(im.width * scale)), max(h, round(im.height * scale))), Image.LANCZOS)
    x, y = round((im.width - w) * focus[0]), round((im.height - h) * focus[1])
    return im.crop((x, y, x + w, y + h))


def shade(im, left=0.0, bottom=0.0, all_over=0.0):
    """Night falls over a picture: from the left, from below, or everywhere (0 .. 1), so that words stand on it."""
    w, h = im.size
    mask = Image.new("L", (w, h))
    px = mask.load()
    for y in range(h):
        down = bottom * max(0.0, (y / h - 0.45) / 0.55)
        for x in range(w):
            across = left * max(0.0, 1.0 - max(0.0, x / w - 0.25) / 0.45)
            px[x, y] = round(255 * min(1.0, max(all_over, down, across)))
    return Image.composite(Image.new("RGB", (w, h), NIGHT), im, mask)


def logo(width):
    """The name: the medal with the jumper and COLD GOLD under it."""
    im = Image.open(ART / "logo.png").convert("RGBA")
    return im.resize((round(width), round(width * im.height / im.width)), Image.LANCZOS)


def put(im, sprite, x, y):
    """A sprite with a soft shadow under it."""
    glow = Image.new("L", im.size, 0)
    glow.paste(sprite.getchannel("A"), (round(x), round(y)))
    glow = glow.filter(ImageFilter.GaussianBlur(sprite.width * 0.02)).point(lambda v: round(v * 0.7))
    im.paste(Image.new("RGB", im.size, NIGHT), (0, 0), glow)
    im.paste(sprite, (round(x), round(y)), sprite)


def words(im, x, y, text, size, ink=INK, anchor="la"):
    d = ImageDraw.Draw(im)
    d.text((x, y), text, font=font(size), fill=ink, anchor=anchor, stroke_width=max(1, round(size / 40)), stroke_fill=ink)


def card(w=1920, h=1080, lang="en", line=""):
    """The films' last picture; with a line in gold instead of the platforms also their first one."""
    im = shade(fill(ART / "ground.jpg", w, h), all_over=0.55, bottom=0.8)
    mark = logo(w * 0.46)
    put(im, mark, (w - mark.width) / 2, h * 0.16)
    say, runs = WORDS.get(lang, WORDS["en"])
    words(im, w / 2, h * 0.68, say, h * 0.052, INK, "mm")
    words(im, w / 2, h * 0.77, line or runs, h * 0.034, GOLD, "mm")
    if not line:
        words(im, w / 2, h * 0.84, "reneweller-coding.itch.io/cold-gold", h * 0.028, SOFT, "mm")
    return im


def cover():
    """itch.io's cover: the painted jumper before the sun, the name below."""
    w, h = 630, 500
    im = shade(fill(ART / "painting.jpg", w, h, (0.5, 0.05)), bottom=0.72)
    mark = Image.open(ART / "logo.png").convert("RGBA")
    mark = mark.crop((0, round(mark.height * 0.42), mark.width, mark.height))   # without the medal: the painting has its jumper
    mark = mark.resize((540, round(540 * mark.height / mark.width)), Image.LANCZOS)
    put(im, mark, (w - mark.width) / 2, h - mark.height - 18)
    return im


def framed(im, picture, x, y, w, h, focus=(0.5, 0.5)):
    d = ImageDraw.Draw(im)
    d.rectangle((x - 3, y - 3, x + w + 2, y + h + 2), fill=INK)
    im.paste(fill(picture, w, h, focus), (x, y))


def social(shots):
    """GitHub's picture: the name and what the game is on the left, four sports along the right."""
    w, h = 1280, 640
    im = shade(fill(shots / "giant_slalom_sunset.png", w, h, (0.6, 0.4)), left=0.93)
    mark = logo(500)
    put(im, mark, 40, 34)
    words(im, 60, 290, "%d winter sports in one game" % SPORTS, 36)
    y = 348
    for line in ("Rhythm and timing instead of button-mashing", "Career, World Cup season, Winter Games", "Party evenings for up to four players", "Athletes that fall, cheer and get up again"):
        words(im, 60, y, line, 24, SOFT)
        y += 36
    words(im, 60, 556, "Windows  \u00b7  Linux  \u00b7  Steam Deck", 24, GOLD)
    for i, (name, focus) in enumerate((("jump_night_flight", (0.5, 0.45)), ("bobsleigh_start", (0.6, 0.7)), ("biathlon_night_stadium", (0.5, 0.6)))):
        framed(im, shots / (name + ".png"), 640 + i * 206, 484, 192, 120, focus)
    return im


def thumb(picture, line, box=(0.0, 0.0, 1.0)):
    """A YouTube thumbnail: a strong moment (the box: left, top and width of the part shown), the name, one line that is
    still legible on a phone."""
    w, h = 1280, 720
    im = Image.open(picture).convert("RGB")
    im = im.crop(tuple(round(v) for v in (box[0] * im.width, box[1] * im.height, (box[0] + box[2]) * im.width, (box[1] + box[2]) * im.height)))
    im = shade(fill(im, w, h), left=0.72)
    mark = logo(620)
    put(im, mark, 30, 150)
    d = ImageDraw.Draw(im)
    f = font(58)
    wide = d.textlength(line, font=f)
    d.rounded_rectangle((56, 500, 56 + wide + 56, 590), 14, fill=GOLD)
    d.text((56 + 28, 545), line, font=f, fill=NIGHT, anchor="lm", stroke_width=1, stroke_fill=NIGHT)
    return im


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--shots", default=str(ROOT / "dist" / "store_clean"))
    ap.add_argument("--out", default=str(ROOT / "dist" / "store_art"))
    args = ap.parse_args()
    shots, out = Path(args.shots), Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    preview = out / "social-preview.jpg"
    social(shots).save(preview, quality=94, subsampling=0)
    if preview.stat().st_size > 1000000:
        sys.exit("the social preview is over GitHub's 1 MB")
    shutil.copyfile(preview, ROOT / "docs" / "social-preview.jpg")
    cover().save(out / "cover.png")
    thumb(shots / "jump_flying_hill.png", "Trailer", (0.09, 0.27, 0.55)).save(out / "thumb_trailer.jpg", quality=92)
    thumb(shots / "skicross.png", "Gameplay").save(out / "thumb_gameplay.jpg", quality=92)
    mark = Image.open(ART / "logo.png").convert("RGBA")
    mark.resize((800, round(800 * mark.height / mark.width)), Image.LANCZOS).save(out / "banner.png", optimize=True)
    shade(fill(shots / "giant_slalom_sunset.png", 2560, 1600).filter(ImageFilter.GaussianBlur(5)), all_over=0.62, bottom=0.95).save(out / "background.jpg", quality=86)
    for lang in WORDS:
        card(1920, 1080, lang).save(out / f"end_{lang}.png")
    print("pictures in", out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
