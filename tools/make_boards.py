"""Letters the boards, banners and flags of the venues into one texture atlas: assets/textures/world/boards.png.

    python tools/make_boards.py [--preview out.png]

Everything here is drawn, nothing painted: the sponsors are fictional (names and logos made up for the game, no real
brand), the national flags are the real designs of the nations the game's fields come from (Nations.cpp), drawn from
their proportions. The game's own font (Barlow, assets/fonts) letters everything.

The atlas is 2048 x 2048, its cells in rows (Boards.cpp knows the same layout):
  y    0 .. 1023  32 sponsor boards, 512 x 128 (4 a row)
  y 1024 .. 1535   8 banners, 1024 x 128 (2 a row): start, finish, the event, timing, long sponsor banners
  y 1536 .. 1791  16 national flags, 192 x 128 (3:2; 10 a row), in Nations.cpp's order (its guests not)
  y 1792 .. 2047   8 fans' banners, 512 x 128 (4 a row): painted by hand on bed sheets
Each cell is drawn at twice its size and scaled down (smooth edges); its border colour runs to the cell's edge, so the
mipmaps bleed nothing of the neighbours into it.

@author Rene Weller
"""
import argparse
import math
import os
import random
import sys

from PIL import Image, ImageDraw, ImageFont, ImageFilter

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
FONT = os.path.join( ROOT, "assets", "fonts", "Barlow-Regular.ttf" )
OUT = os.path.join( ROOT, "assets", "textures", "world", "boards.png" )
S = 2   # drawn this much larger, then scaled down

NATIONS = ["GER", "AUT", "SLO", "ITA", "FRA", "NOR", "FIN", "SWE", "JPN", "SUI", "POL", "CZE", "USA", "CAN", "KOR", "CHN"]


def font( size ):
    return ImageFont.truetype( FONT, int( size ) )


def text_layer( size, text, px, fill, bold=0.0, spacing=0.0, italic=0.0, stroke=None ):
    """The text centred in a transparent layer of `size`: px high letters, bold (a stroke of its own colour),
    letter-spaced, slanted."""
    w, h = size
    layer = Image.new( "RGBA", ( w * 2, h ), ( 0, 0, 0, 0 ) )
    d = ImageDraw.Draw( layer )
    f = font( px )
    sw = int( round( px * bold ) )
    widths = [f.getlength( ch ) for ch in text]
    total = sum( widths ) + spacing * px * ( len( text ) - 1 )
    x = ( w * 2 - total ) / 2
    asc, desc = f.getmetrics()
    y = ( h - ( asc + desc ) ) / 2 + desc * 0.15
    for ch, cw in zip( text, widths ):
        if stroke:
            d.text( ( x, y ), ch, font=f, fill=stroke[0], stroke_width=sw + stroke[1], stroke_fill=stroke[0] )
        d.text( ( x, y ), ch, font=f, fill=fill, stroke_width=sw, stroke_fill=fill )
        x += cw + spacing * px
    if italic:
        layer = layer.transform( layer.size, Image.AFFINE, ( 1, italic, -italic * h / 2, 0, 1, 0 ), Image.BICUBIC )
    return layer.crop( ( w // 2, 0, w // 2 + w, h ) )


def fit_text( size, text, px, **kw ):
    """As text_layer, the letters made smaller until the text fits the width (with a margin)."""
    w, h = size
    while px > 8:
        layer = text_layer( size, text, px, **kw )
        box = layer.getbbox()
        if box is None or ( box[0] > w * 0.03 and box[2] < w * 0.97 ):
            return layer
        px *= 0.92
    return text_layer( size, text, px, **kw )


def paste( img, layer, dx=0, dy=0 ):
    img.alpha_composite( layer, ( int( dx ), int( dy ) ) )


# ------------------------------------------------------------------------------------------------------------ logos

def star( d, cx, cy, r, fill, points=5, inner=0.4, turn=-math.pi / 2 ):
    pts = []
    for k in range( points * 2 ):
        rr = r if k % 2 == 0 else r * inner
        a = turn + k * math.pi / points
        pts.append( ( cx + rr * math.cos( a ), cy + rr * math.sin( a ) ) )
    d.polygon( pts, fill=fill )


def logo( d, kind, cx, cy, r, c1, c2 ):
    """A sponsor's mark round (cx, cy), r its half size, in two colours."""
    if kind == "peak_skis":
        d.polygon( [( cx - r, cy + r * 0.5 ), ( cx - r * 0.15, cy - r * 0.8 ), ( cx + r * 0.25, cy - r * 0.1 ),
                    ( cx + r * 0.45, cy - r * 0.4 ), ( cx + r, cy + r * 0.5 )], fill=c1 )
        d.polygon( [( cx - r * 0.38, cy - r * 0.38 ), ( cx - r * 0.15, cy - r * 0.8 ), ( cx + r * 0.08, cy - r * 0.38 )],
                   fill=c2 )
        for s in ( -1, 1 ):
            d.line( [( cx - r * 0.9, cy + r * ( 0.75 + 0.12 * s ) ), ( cx + r * 0.9, cy + r * ( 0.75 - 0.12 * s ) )],
                    fill=c2, width=max( 2, int( r * 0.12 ) ) )
    elif kind == "drop":
        d.ellipse( [cx - r * 0.7, cy - r * 0.2, cx + r * 0.7, cy + r * 1.0], fill=c1 )
        d.polygon( [( cx - r * 0.62, cy + r * 0.15 ), ( cx, cy - r * 1.0 ), ( cx + r * 0.62, cy + r * 0.15 )], fill=c1 )
        d.polygon( [( cx - r * 0.5, cy + r * 0.55 ), ( cx - r * 0.1, cy + r * 0.05 ), ( cx + r * 0.1, cy + r * 0.3 ),
                    ( cx + r * 0.25, cy + r * 0.15 ), ( cx + r * 0.5, cy + r * 0.55 )], fill=c2 )
    elif kind == "waves":
        d.polygon( [( cx - r * 0.35, cy + r ), ( cx, cy + r * 0.1 ), ( cx + r * 0.35, cy + r )], fill=c1 )
        for k, rr in enumerate( ( 0.45, 0.75, 1.05 ) ):
            box = [cx - r * rr, cy + r * 0.1 - r * rr, cx + r * rr, cy + r * 0.1 + r * rr]
            d.arc( box, 210, 330, fill=c1, width=max( 2, int( r * 0.13 ) ) )
    elif kind == "hexagon":
        pts = [( cx + r * math.cos( a ), cy + r * math.sin( a ) ) for a in [math.pi / 6 + k * math.pi / 3 for k in range( 6 )]]
        d.polygon( pts, fill=c1 )
        d.polygon( [( cx - r * 0.35, cy - r * 0.55 ), ( cx - r * 0.1, cy - r * 0.55 ), ( cx - r * 0.1, cy + r * 0.55 ),
                    ( cx - r * 0.35, cy + r * 0.55 )], fill=c2 )
        d.polygon( [( cx - r * 0.05, cy ), ( cx + r * 0.35, cy - r * 0.55 ), ( cx + r * 0.6, cy - r * 0.55 ),
                    ( cx + r * 0.2, cy ), ( cx + r * 0.6, cy + r * 0.55 ), ( cx + r * 0.35, cy + r * 0.55 )], fill=c2 )
    elif kind == "hare":
        for s in ( -1, 1 ):
            d.ellipse( [cx + s * r * 0.3 - r * 0.17, cy - r * 1.0, cx + s * r * 0.3 + r * 0.17, cy - r * 0.05], fill=c1 )
        d.ellipse( [cx - r * 0.55, cy - r * 0.3, cx + r * 0.55, cy + r * 0.75], fill=c1 )
        for s in ( -1, 1 ):
            d.ellipse( [cx + s * r * 0.22 - r * 0.07, cy + r * 0.1, cx + s * r * 0.22 + r * 0.07, cy + r * 0.24], fill=c2 )
    elif kind == "aurora":
        for k, col in enumerate( ( c1, c2, c1 ) ):
            box = [cx - r * ( 1.1 - 0.2 * k ), cy - r * ( 0.6 - 0.25 * k ), cx + r * ( 1.1 - 0.2 * k ), cy + r * ( 1.6 - 0.25 * k )]
            d.arc( box, 200, 340, fill=col, width=max( 2, int( r * 0.14 ) ) )
        star( d, cx + r * 0.55, cy - r * 0.6, r * 0.18, c2 )
    elif kind == "wheat":
        d.line( [( cx, cy + r ), ( cx, cy - r * 0.9 )], fill=c1, width=max( 2, int( r * 0.1 ) ) )
        for k in range( 4 ):
            y = cy - r * 0.7 + k * r * 0.35
            for s in ( -1, 1 ):
                d.ellipse( [cx + s * r * 0.22 - r * 0.16, y - r * 0.11, cx + s * r * 0.22 + r * 0.16, y + r * 0.11], fill=c1 )
        d.ellipse( [cx - r * 0.12, cy - r * 1.0, cx + r * 0.12, cy - r * 0.72], fill=c1 )
    elif kind == "rails":
        d.ellipse( [cx - r, cy - r, cx + r, cy + r], outline=c1, width=max( 2, int( r * 0.14 ) ) )
        for s in ( -1, 1 ):
            d.line( [( cx + s * r * 0.15, cy - r * 0.55 ), ( cx + s * r * 0.6, cy + r * 0.75 )], fill=c1,
                    width=max( 2, int( r * 0.12 ) ) )
        for k in range( 3 ):
            y = cy - r * 0.3 + k * r * 0.35
            hw = r * ( 0.3 + 0.13 * k )
            d.line( [( cx - hw, y ), ( cx + hw, y )], fill=c2, width=max( 2, int( r * 0.08 ) ) )
    elif kind == "watch":
        d.ellipse( [cx - r * 0.85, cy - r * 0.7, cx + r * 0.85, cy + r * 1.0], outline=c1, width=max( 2, int( r * 0.14 ) ) )
        d.rectangle( [cx - r * 0.15, cy - r * 1.0, cx + r * 0.15, cy - r * 0.75], fill=c1 )
        d.line( [( cx, cy + r * 0.15 ), ( cx + r * 0.4, cy - r * 0.3 )], fill=c2, width=max( 2, int( r * 0.12 ) ) )
        d.ellipse( [cx - r * 0.1, cy + r * 0.05, cx + r * 0.1, cy + r * 0.25], fill=c2 )
    elif kind == "sun_ridge":
        d.pieslice( [cx - r * 0.7, cy - r * 0.6, cx + r * 0.7, cy + r * 0.8], 180, 360, fill=c2 )
        d.polygon( [( cx - r, cy + r * 0.6 ), ( cx - r * 0.4, cy - r * 0.05 ), ( cx - r * 0.05, cy + r * 0.35 ),
                    ( cx + r * 0.45, cy - r * 0.2 ), ( cx + r, cy + r * 0.6 )], fill=c1 )
    elif kind == "hut":
        d.polygon( [( cx - r, cy - r * 0.05 ), ( cx, cy - r * 0.95 ), ( cx + r, cy - r * 0.05 )], fill=c1 )
        d.rectangle( [cx - r * 0.7, cy - r * 0.05, cx + r * 0.7, cy + r * 0.85], fill=c2 )
        d.rectangle( [cx - r * 0.18, cy + r * 0.3, cx + r * 0.18, cy + r * 0.85], fill=c1 )
    elif kind == "sheep":
        for ( dx, dy ) in ( ( -0.5, 0 ), ( -0.2, -0.3 ), ( 0.2, -0.3 ), ( 0.5, 0 ), ( 0.2, 0.25 ), ( -0.2, 0.25 ), ( 0, 0 ) ):
            d.ellipse( [cx + dx * r - r * 0.35, cy + dy * r - r * 0.3, cx + dx * r + r * 0.35, cy + dy * r + r * 0.3], fill=c1 )
        d.ellipse( [cx + r * 0.65, cy - r * 0.25, cx + r * 1.05, cy + r * 0.2], fill=c2 )
        for dx in ( -0.4, 0.3 ):
            d.rectangle( [cx + dx * r - r * 0.06, cy + r * 0.4, cx + dx * r + r * 0.06, cy + r * 0.85], fill=c2 )
    elif kind == "spruce":
        for k in range( 3 ):
            y0 = cy - r * 0.95 + k * r * 0.45
            hw = r * ( 0.35 + 0.22 * k )
            d.polygon( [( cx, y0 ), ( cx - hw, y0 + r * 0.6 ), ( cx + hw, y0 + r * 0.6 )], fill=c1 )
        d.rectangle( [cx - r * 0.1, cy + r * 0.5, cx + r * 0.1, cy + r * 0.9], fill=c2 )
    elif kind == "lemon":
        d.ellipse( [cx - r * 0.85, cy - r * 0.5, cx + r * 0.85, cy + r * 0.75], fill=c1 )
        d.ellipse( [cx + r * 0.7, cy - r * 0.05, cx + r * 1.0, cy + r * 0.25], fill=c1 )
        d.polygon( [( cx - r * 0.1, cy - r * 0.45 ), ( cx + r * 0.2, cy - r * 1.0 ), ( cx + r * 0.65, cy - r * 0.85 ),
                    ( cx + r * 0.25, cy - r * 0.4 )], fill=c2 )
    elif kind == "road":
        d.ellipse( [cx - r, cy - r, cx + r, cy + r], fill=c1 )
        d.polygon( [( cx - r * 0.55, cy + r * 0.8 ), ( cx - r * 0.05, cy - r * 0.6 ), ( cx + r * 0.05, cy - r * 0.6 ),
                    ( cx + r * 0.55, cy + r * 0.8 )], fill=c2 )
        for k in range( 3 ):
            y = cy - r * 0.35 + k * r * 0.4
            d.line( [( cx, y ), ( cx, y + r * 0.18 )], fill=c1, width=max( 2, int( r * 0.06 ) ) )
    elif kind == "cone":
        d.ellipse( [cx - r * 0.55, cy - r * 0.9, cx + r * 0.55, cy + r * 0.9], fill=c1 )
        for k in range( 4 ):
            y = cy - r * 0.6 + k * r * 0.4
            d.line( [( cx - r * 0.45, y ), ( cx + r * 0.45, y + r * 0.2 )], fill=c2, width=max( 2, int( r * 0.07 ) ) )
            d.line( [( cx + r * 0.45, y ), ( cx - r * 0.45, y + r * 0.2 )], fill=c2, width=max( 2, int( r * 0.07 ) ) )
    elif kind == "medal":
        d.polygon( [( cx - r * 0.55, cy - r ), ( cx - r * 0.1, cy - r ), ( cx + r * 0.2, cy - r * 0.2 ),
                    ( cx - r * 0.25, cy - r * 0.2 )], fill=c2 )
        d.polygon( [( cx + r * 0.55, cy - r ), ( cx + r * 0.1, cy - r ), ( cx - r * 0.2, cy - r * 0.2 ),
                    ( cx + r * 0.25, cy - r * 0.2 )], fill=c2 )
        d.ellipse( [cx - r * 0.6, cy - r * 0.35, cx + r * 0.6, cy + r * 0.85], fill=c1 )
        star( d, cx, cy + r * 0.25, r * 0.32, c2 )
    elif kind == "flake":
        for k in range( 6 ):
            a = k * math.pi / 3
            x1, y1 = cx + r * math.cos( a ), cy + r * math.sin( a )
            d.line( [( cx, cy ), ( x1, y1 )], fill=c1, width=max( 2, int( r * 0.12 ) ) )
            for t in ( 0.55, 0.8 ):
                bx, by = cx + r * t * math.cos( a ), cy + r * t * math.sin( a )
                for s in ( -1, 1 ):
                    b = a + s * 0.7
                    d.line( [( bx, by ), ( bx + r * 0.22 * math.cos( b ), by + r * 0.22 * math.sin( b ) )], fill=c1,
                            width=max( 2, int( r * 0.08 ) ) )
        d.ellipse( [cx - r * 0.12, cy - r * 0.12, cx + r * 0.12, cy + r * 0.12], fill=c2 )
    elif kind == "rink":
        d.rounded_rectangle( [cx - r, cy - r * 0.55, cx + r, cy + r * 0.55], radius=r * 0.5, outline=c1,
                             width=max( 2, int( r * 0.13 ) ) )
        d.line( [( cx, cy - r * 0.55 ), ( cx, cy + r * 0.55 )], fill=c2, width=max( 2, int( r * 0.08 ) ) )
        d.ellipse( [cx - r * 0.2, cy - r * 0.2, cx + r * 0.2, cy + r * 0.2], outline=c2, width=max( 2, int( r * 0.07 ) ) )


# ---------------------------------------------------------------------------------------------------------- sponsors

# name, small line, logo, background, text, logo colours, style (bold, spacing, italic)
SPONSORS = [
    ( "FIRNWERK", "SKI", "peak_skis", ( 18, 36, 78 ), ( 245, 245, 250 ), ( ( 120, 180, 235 ), ( 245, 245, 250 ) ), ( 0.05, 0.08, 0.2 ) ),
    ( "GLETSCHERQUELL", "", "drop", ( 246, 248, 252 ), ( 20, 90, 170 ), ( ( 40, 140, 220 ), ( 246, 248, 252 ) ), ( 0.03, 0.02, 0.0 ) ),
    ( "BERGFUNK", "", "waves", ( 196, 30, 40 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 255, 255, 255 ) ), ( 0.06, 0.04, 0.15 ) ),
    ( "KALTSTAHL", "KANTEN", "hexagon", ( 46, 50, 58 ), ( 210, 214, 222 ), ( ( 210, 214, 222 ), ( 46, 50, 58 ) ), ( 0.05, 0.12, 0.0 ) ),
    ( "Schneehase", "", "hare", ( 120, 190, 235 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 60, 90, 140 ) ), ( 0.03, 0.0, 0.0 ) ),
    ( "NORDLICHT", "VERSICHERUNG", "aurora", ( 16, 54, 64 ), ( 240, 248, 246 ), ( ( 80, 230, 150 ), ( 190, 120, 240 ) ), ( 0.03, 0.10, 0.0 ) ),
    ( "Alpenkorn", "", "wheat", ( 250, 204, 52 ), ( 96, 54, 20 ), ( ( 140, 84, 30 ), ( 250, 204, 52 ) ), ( 0.035, 0.0, 0.0 ) ),
    ( "TALBAHN", "", "rails", ( 24, 120, 72 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 255, 220, 90 ) ), ( 0.06, 0.06, 0.0 ) ),
    ( "KRISTALLZEIT", "ZEITMESSUNG", "watch", ( 14, 14, 18 ), ( 250, 250, 250 ), ( ( 250, 250, 250 ), ( 230, 40, 40 ) ), ( 0.03, 0.08, 0.0 ) ),
    ( "SONNENGRAT", "", "sun_ridge", ( 236, 112, 26 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 255, 222, 90 ) ), ( 0.06, 0.05, 0.18 ) ),
    ( "Hüttenzauber", "TEE", "hut", ( 118, 72, 40 ), ( 248, 234, 206 ), ( ( 196, 56, 44 ), ( 248, 234, 206 ) ), ( 0.04, 0.0, 0.0 ) ),
    ( "WOLLHOF", "", "sheep", ( 244, 236, 220 ), ( 54, 46, 40 ), ( ( 255, 255, 255 ), ( 54, 46, 40 ) ), ( 0.05, 0.10, 0.0 ) ),
    ( "Blaufichte", "", "spruce", ( 250, 250, 250 ), ( 20, 82, 70 ), ( ( 30, 110, 120 ), ( 100, 70, 40 ) ), ( 0.035, 0.0, 0.0 ) ),
    ( "STEINBOCK", "LIMO", "lemon", ( 140, 196, 40 ), ( 255, 255, 255 ), ( ( 255, 232, 70 ), ( 40, 110, 30 ) ), ( 0.05, 0.03, 0.12 ) ),
    ( "VALERA", "MOTOREN", "road", ( 196, 200, 208 ), ( 24, 26, 34 ), ( ( 24, 26, 34 ), ( 196, 200, 208 ) ), ( 0.04, 0.16, 0.0 ) ),
    ( "Zirbenholz", "", "cone", ( 186, 128, 76 ), ( 255, 246, 228 ), ( ( 96, 56, 28 ), ( 236, 190, 120 ) ), ( 0.03, 0.0, 0.0 ) ),
    ( "COLD GOLD", "", "medal", ( 16, 30, 70 ), ( 236, 190, 70 ), ( ( 236, 190, 70 ), ( 160, 30, 40 ) ), ( 0.05, 0.12, 0.0 ) ),
    ( "WELTCUP", "", "flake", ( 250, 250, 252 ), ( 22, 70, 170 ), ( ( 22, 70, 170 ), ( 210, 36, 40 ) ), ( 0.06, 0.16, 0.0 ) ),
    ( "WINTERSPIELE", "", "flake", ( 22, 70, 170 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 245, 196, 36 ) ), ( 0.04, 0.10, 0.0 ) ),
    ( "EISWERK", "ARENA", "rink", ( 230, 242, 250 ), ( 18, 60, 110 ), ( ( 18, 60, 110 ), ( 210, 40, 50 ) ), ( 0.05, 0.10, 0.0 ) ),
]
# Their second faces: the same names in other colours (the boards change along a fence).
VARIANTS = [
    ( 0, ( 245, 245, 250 ), ( 18, 36, 78 ), ( ( 18, 36, 78 ), ( 120, 180, 235 ) ) ),
    ( 1, ( 20, 90, 170 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 20, 90, 170 ) ) ),
    ( 2, ( 255, 255, 255 ), ( 196, 30, 40 ), ( ( 196, 30, 40 ), ( 196, 30, 40 ) ) ),
    ( 5, ( 240, 248, 246 ), ( 16, 54, 64 ), ( ( 30, 160, 110 ), ( 130, 70, 190 ) ) ),
    ( 7, ( 255, 255, 255 ), ( 24, 120, 72 ), ( ( 24, 120, 72 ), ( 230, 170, 20 ) ) ),
    ( 9, ( 255, 244, 222 ), ( 216, 92, 20 ), ( ( 216, 92, 20 ), ( 245, 180, 40 ) ) ),
    ( 12, ( 20, 82, 70 ), ( 255, 255, 255 ), ( ( 140, 210, 190 ), ( 255, 255, 255 ) ) ),
    ( 13, ( 255, 255, 255 ), ( 104, 150, 30 ), ( ( 245, 205, 30 ), ( 60, 130, 30 ) ) ),
    ( 16, ( 236, 190, 70 ), ( 16, 30, 70 ), ( ( 16, 30, 70 ), ( 160, 30, 40 ) ) ),
    ( 17, ( 210, 36, 40 ), ( 255, 255, 255 ), ( ( 255, 255, 255 ), ( 255, 255, 255 ) ) ),
    ( 3, ( 210, 214, 222 ), ( 46, 50, 58 ), ( ( 46, 50, 58 ), ( 210, 214, 222 ) ) ),
    ( 8, ( 250, 250, 250 ), ( 14, 14, 18 ), ( ( 14, 14, 18 ), ( 230, 40, 40 ) ) ),
]


def board( size, name, small, mark, bg, fg, marks, style, banner=False ):
    """A sponsor's board: its colour, its mark on the left, its name (and a small line under it)."""
    w, h = size
    img = Image.new( "RGBA", size, bg + ( 255, ) )
    d = ImageDraw.Draw( img )
    bold, spacing, italic = style
    r = h * 0.30
    if banner:
        # A banner: the mark at both ends, the name in the middle, a thin line along top and bottom.
        for cx in ( h * 0.75, w - h * 0.75 ):
            logo( d, mark, cx, h * 0.5, r, *marks )
        d.rectangle( [0, h * 0.06, w, h * 0.09], fill=fg )
        d.rectangle( [0, h * 0.91, w, h * 0.94], fill=fg )
        area = ( int( w - h * 3.2 ), h )
        layer = fit_text( area, name, h * 0.56, fill=fg, bold=bold, spacing=spacing, italic=italic )
        paste( img, layer, h * 1.6, 0 )
        return img
    logo( d, mark, h * 0.62, h * 0.5, r, *marks )
    area = ( int( w - h * 1.35 ), h )
    if small:
        layer = fit_text( ( area[0], int( h * 0.72 ) ), name, h * 0.50, fill=fg, bold=bold, spacing=spacing, italic=italic )
        paste( img, layer, h * 1.15, h * 0.02 )
        sub = fit_text( ( area[0], int( h * 0.34 ) ), small, h * 0.20, fill=fg, bold=bold * 0.6, spacing=0.35 )
        paste( img, sub, h * 1.15, h * 0.62 )
    else:
        layer = fit_text( area, name, h * 0.58, fill=fg, bold=bold, spacing=spacing, italic=italic )
        paste( img, layer, h * 1.15, 0 )
    return img


def plain_banner( size, text, bg, fg, sub="", marks=None ):
    """Start, finish: big letters on a bright cloth, chequered ends."""
    w, h = size
    img = Image.new( "RGBA", size, bg + ( 255, ) )
    d = ImageDraw.Draw( img )
    sq = h / 4
    for end in ( 0, w - 2 * sq ):
        for i in range( 2 ):
            for j in range( 4 ):
                if ( i + j ) % 2 == 0:
                    d.rectangle( [end + i * sq, j * sq, end + ( i + 1 ) * sq, ( j + 1 ) * sq], fill=( 20, 20, 24 ) )
                else:
                    d.rectangle( [end + i * sq, j * sq, end + ( i + 1 ) * sq, ( j + 1 ) * sq], fill=( 250, 250, 250 ) )
    area = ( int( w - 4.6 * sq ), h )
    layer = fit_text( area, text, h * 0.64, fill=fg, bold=0.07, spacing=0.18 )
    paste( img, layer, 2.3 * sq, -h * 0.03 if not sub else -h * 0.12 )
    if sub:
        s = fit_text( ( area[0], int( h * 0.4 ) ), sub, h * 0.2, fill=fg, bold=0.03, spacing=0.5 )
        paste( img, s, 2.3 * sq, h * 0.62 )
    return img


# ------------------------------------------------------------------------------------------------------------- flags

def maple_leaf( cx, cy, scale ):
    """Canada's leaf (the flag's own outline, its little fillets as corners), centred."""
    path = [( -45, -863 ), ( 111, -98 ), ( 859, 151 ), ( -116, -320 ), ( 20, -73 ), ( 941, -762 ), ( -212, -99 ),
            ( -34, -79 ), ( 186, -572 ), ( -542, 115 ), ( -73, -38 ), ( -105, -247 ), ( -423, 454 ), ( -111, -57 ),
            ( 204, -1052 ), ( -327, 189 ), ( -91, -27 ), ( -332, -652 ), ( -332, 652 ), ( -91, 27 ), ( -327, -189 ),
            ( 204, 1052 ), ( -111, 57 ), ( -423, -454 ), ( -105, 247 ), ( -73, 38 ), ( -542, -115 ), ( 186, 572 ),
            ( -34, 79 ), ( -212, 99 ), ( 941, 762 ), ( 20, 73 ), ( -116, 320 ), ( 859, -151 ), ( 111, 98 ), ( -45, 863 )]
    x, y = 4890.0, 4430.0
    pts = [( x, y )]
    for dx, dy in path:
        x += dx
        y += dy
        pts.append( ( x, y ) )
    # The flag is 9600 x 4800 with the leaf's middle at 4800, 2400.
    return [( cx + ( px - 4800 ) * scale, cy + ( py - 2400 ) * scale ) for px, py in pts]


def flag( code, size ):
    w, h = size
    img = Image.new( "RGBA", size, ( 255, 255, 255, 255 ) )
    d = ImageDraw.Draw( img )
    white = ( 246, 246, 248 )

    def bands( cols, vertical=False ):
        n = len( cols )
        for i, c in enumerate( cols ):
            if vertical:
                d.rectangle( [w * i / n, 0, w * ( i + 1 ) / n, h], fill=c )
            else:
                d.rectangle( [0, h * i / n, w, h * ( i + 1 ) / n], fill=c )

    def nordic( bg, outer, inner, cols, rows, vx, hy, wo, wi ):
        """A Nordic cross on a field of cols x rows units: the vertical bar from vx, the horizontal from hy."""
        d.rectangle( [0, 0, w, h], fill=bg )
        ux, uy = w / cols, h / rows
        d.rectangle( [vx * ux, 0, ( vx + wo ) * ux, h], fill=outer )
        d.rectangle( [0, hy * uy, w, ( hy + wo ) * uy], fill=outer )
        if inner:
            o = ( wo - wi ) / 2
            d.rectangle( [( vx + o ) * ux, 0, ( vx + o + wi ) * ux, h], fill=inner )
            d.rectangle( [0, ( hy + o ) * uy, w, ( hy + o + wi ) * uy], fill=inner )

    if code == "GER":
        bands( [( 22, 22, 24 ), ( 221, 0, 0 ), ( 255, 206, 0 )] )
    elif code == "AUT":
        bands( [( 200, 16, 46 ), white, ( 200, 16, 46 )] )
    elif code == "SLO":
        bands( [white, ( 0, 92, 175 ), ( 237, 28, 36 )] )
        # The coat of arms over the white and the blue, towards the hoist: a blue shield edged red, the white
        # three-peaked mountain, two wavy lines of water, three golden stars.
        sx, sy, sw, sh = w * 0.20, h * 0.16, w * 0.15, h * 0.40
        shield = [( sx, sy ), ( sx + sw, sy ), ( sx + sw, sy + sh * 0.6 ), ( sx + sw * 0.5, sy + sh ), ( sx, sy + sh * 0.6 )]
        d.polygon( shield, fill=( 237, 28, 36 ) )
        e = sw * 0.07
        inner = [( sx + e, sy + e ), ( sx + sw - e, sy + e ), ( sx + sw - e, sy + sh * 0.6 - e * 0.3 ),
                 ( sx + sw * 0.5, sy + sh - e * 1.4 ), ( sx + e, sy + sh * 0.6 - e * 0.3 )]
        d.polygon( inner, fill=( 0, 92, 175 ) )
        base = sy + sh * 0.68
        d.polygon( [( sx + e, base ), ( sx + sw * 0.25, sy + sh * 0.45 ), ( sx + sw * 0.37, sy + sh * 0.53 ),
                    ( sx + sw * 0.5, sy + sh * 0.30 ), ( sx + sw * 0.63, sy + sh * 0.53 ), ( sx + sw * 0.75, sy + sh * 0.45 ),
                    ( sx + sw - e, base ), ( sx + sw * 0.5, sy + sh - e * 1.6 )], fill=white )
        for k in range( 2 ):
            y = base + sh * ( 0.06 + 0.08 * k )
            pts = [( sx + sw * ( 0.18 + 0.64 * t / 10 ), y + math.sin( t * math.pi / 2.5 ) * sh * 0.018 ) for t in range( 11 )]
            d.line( pts, fill=( 0, 92, 175 ), width=max( 1, int( sh * 0.035 ) ) )
        for ( fx, fy ) in ( ( 0.32, 0.12 ), ( 0.68, 0.12 ), ( 0.5, 0.21 ) ):
            star( d, sx + sw * fx, sy + sh * fy, sw * 0.075, ( 255, 221, 0 ), points=6, inner=0.5 )
    elif code == "ITA":
        bands( [( 0, 146, 70 ), white, ( 206, 43, 55 )], vertical=True )
    elif code == "FRA":
        bands( [( 0, 35, 149 ), white, ( 237, 41, 57 )], vertical=True )
    elif code == "NOR":
        nordic( ( 186, 12, 47 ), white, ( 0, 32, 91 ), 22, 16, 6, 6, 4, 2 )
    elif code == "FIN":
        nordic( white, ( 0, 47, 108 ), None, 18, 11, 5, 4, 3, 0 )
    elif code == "SWE":
        nordic( ( 0, 106, 167 ), ( 254, 204, 0 ), None, 16, 10, 5, 4, 2, 0 )
    elif code == "JPN":
        d.rectangle( [0, 0, w, h], fill=white )
        r = h * 0.3
        d.ellipse( [w / 2 - r, h / 2 - r, w / 2 + r, h / 2 + r], fill=( 188, 0, 45 ) )
    elif code == "SUI":
        d.rectangle( [0, 0, w, h], fill=( 218, 41, 28 ) )
        a = h * 0.6 / 32 * 6   # the cross's arm, as on the square flag, its height 0.6 of the field
        L = h * 0.6
        d.rectangle( [w / 2 - a / 2, h / 2 - L / 2, w / 2 + a / 2, h / 2 + L / 2], fill=white )
        d.rectangle( [w / 2 - L / 2, h / 2 - a / 2, w / 2 + L / 2, h / 2 + a / 2], fill=white )
    elif code == "POL":
        bands( [white, ( 220, 20, 60 )] )
    elif code == "CZE":
        bands( [white, ( 215, 20, 26 )] )
        d.polygon( [( 0, 0 ), ( w * 0.5, h * 0.5 ), ( 0, h )], fill=( 17, 69, 126 ) )
    elif code == "USA":
        red = ( 178, 34, 52 )
        for i in range( 13 ):
            d.rectangle( [0, h * i / 13, w, h * ( i + 1 ) / 13], fill=red if i % 2 == 0 else white )
        cw, ch = w * 0.4, h * 7 / 13
        d.rectangle( [0, 0, cw, ch], fill=( 60, 59, 110 ) )
        for row in range( 9 ):
            n = 6 if row % 2 == 0 else 5
            for k in range( n ):
                x = cw * ( ( 2 * k + 1 + ( 0 if row % 2 == 0 else 1 ) ) / 12 )
                y = ch * ( row + 1 ) / 10
                star( d, x, y, ch * 0.0616 * 0.8 * 1.0, white )
    elif code == "CAN":
        d.rectangle( [0, 0, w, h], fill=white )
        red = ( 216, 6, 33 )
        d.rectangle( [0, 0, w * 0.25, h], fill=red )
        d.rectangle( [w * 0.75, 0, w, h], fill=red )
        d.polygon( maple_leaf( w / 2, h / 2, h / 4800 ), fill=red )
    elif code == "KOR":
        taeguk( img, w, h )
    elif code == "CHN":
        d.rectangle( [0, 0, w, h], fill=( 238, 28, 37 ) )
        # On a field of 30 x 20: the large star at 5, 5, the four small ones round it, each with a tip towards it.
        ux, uy = w / 30, h / 20
        star( d, 5 * ux, 5 * uy, 3 * uy, ( 255, 222, 0 ) )
        for ( sx, sy ) in ( ( 10, 2 ), ( 12, 4 ), ( 12, 7 ), ( 10, 9 ) ):
            star( d, sx * ux, sy * uy, uy, ( 255, 222, 0 ), turn=math.atan2( 5 - sy, 5 - sx ) )
    return img


def taeguk( img, w, h ):
    """Korea's flag: the red and blue circle half the height across, divided along the diagonal from the upper hoist
    (the red swelling down on the hoist's side, the blue up on the fly's), and the four trigrams on the diagonals."""
    d = ImageDraw.Draw( img )
    d.rectangle( [0, 0, w, h], fill=( 246, 246, 248 ) )
    red, blue, black = ( 205, 46, 58 ), ( 0, 71, 160 ), ( 18, 18, 20 )
    cx, cy, r = w / 2, h / 2, h / 4
    n = math.hypot( 3, 2 )
    e1 = ( 3 / n, 2 / n )      # towards the lower fly
    e2 = ( 3 / n, -2 / n )     # towards the upper fly
    # The circle: per pixel (it is small), red above the diagonal, the two small circles on it.
    px = img.load()
    for y in range( int( cy - r ) - 1, int( cy + r ) + 2 ):
        for x in range( int( cx - r ) - 1, int( cx + r ) + 2 ):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            if dx * dx + dy * dy >= r * r:
                continue
            ax, ay = dx + r / 2 * e1[0], dy + r / 2 * e1[1]
            bx, by = dx - r / 2 * e1[0], dy - r / 2 * e1[1]
            if ax * ax + ay * ay < r * r / 4:
                c = red
            elif bx * bx + by * by < r * r / 4:
                c = blue
            else:
                c = red if e1[0] * dy - e1[1] * dx < 0 else blue
            px[x, y] = c + ( 255, )
    # The trigrams: three bars a twenty-fourth of the height deep, a quarter long, a quarter of the height from the circle.
    def bar( e, s0, s1, t0, t1 ):
        f = ( e[1], -e[0] )
        pts = []
        for ( s, t ) in ( ( s0, t0 ), ( s1, t0 ), ( s1, t1 ), ( s0, t1 ) ):
            pts.append( ( cx + e[0] * s + f[0] * t, cy + e[1] * s + f[1] * t ) )
        d.polygon( pts, fill=black )
    def trigram( e, sign, broken ):
        for k in range( 3 ):
            s0 = h * ( 3 / 8 + k / 16 )
            s1 = s0 + h / 24
            if sign < 0:
                s0, s1 = -s1, -s0
            if broken[k]:
                bar( e, s0, s1, -h / 8, -h / 96 )
                bar( e, s0, s1, h / 96, h / 8 )
            else:
                bar( e, s0, s1, -h / 8, h / 8 )
    trigram( e1, -1, ( False, False, False ) )   # geon, upper hoist
    trigram( e1, 1, ( True, True, True ) )       # gon, lower fly
    trigram( e2, 1, ( True, False, True ) )      # gam, upper fly
    trigram( e2, -1, ( False, True, False ) )    # ri, lower hoist


# ------------------------------------------------------------------------------------------------------- fans' cloth

FANS = [
    ( "HOPP HOPP!", ( 221, 0, 0 ), "GER" ),
    ( "ALLEZ!", ( 0, 35, 149 ), "FRA" ),
    ( "HEIA NORGE!", ( 186, 12, 47 ), "NOR" ),
    ( "FORZA!", ( 0, 146, 70 ), "ITA" ),
    ( "HEJA!", ( 0, 106, 167 ), "SWE" ),
    ( "GANBARE!", ( 188, 0, 45 ), "JPN" ),
    ( "GO GO GO!", ( 60, 59, 110 ), "USA" ),
    ( "HOPP SCHWIIZ!", ( 218, 41, 28 ), "SUI" ),
]


def fan_banner( size, text, colour, nation, rng ):
    """A bed sheet painted by hand: slightly crooked letters, a small flag in a corner, the cloth a little creased."""
    w, h = size
    img = Image.new( "RGBA", size, ( 244, 242, 236, 255 ) )
    d = ImageDraw.Draw( img )
    for _ in range( 7 ):
        x = rng.uniform( 0, w )
        d.line( [( x, 0 ), ( x + rng.uniform( -30, 30 ), h )], fill=( 226, 224, 218 ), width=int( rng.uniform( 2, 6 ) ) )
    f = flag( nation, ( int( h * 0.75 ), int( h * 0.5 ) ) )
    img.alpha_composite( f, ( int( h * 0.12 ), int( h * 0.25 ) ) )
    area = ( int( w - h * 1.1 ), h )
    layer = fit_text( area, text, h * 0.62, fill=colour, bold=0.045, spacing=0.06, italic=rng.uniform( -0.12, 0.12 ) )
    layer = layer.rotate( rng.uniform( -2.5, 2.5 ), resample=Image.BICUBIC )
    paste( img, layer, h * 1.0, 0 )
    return img


# -------------------------------------------------------------------------------------------------------- the atlas

def cell( img, size ):
    """Drawn at S times its size, scaled down."""
    return img.resize( size, Image.LANCZOS )


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--preview", default=None )
    args = ap.parse_args()
    atlas = Image.new( "RGBA", ( 2048, 2048 ), ( 128, 128, 128, 255 ) )
    bw, bh = 512, 128
    big = ( bw * S, bh * S )
    k = 0
    for name, small, mark, bg, fg, marks, style in SPONSORS:
        atlas.paste( cell( board( big, name, small, mark, bg, fg, marks, style ), ( bw, bh ) ), ( ( k % 4 ) * bw, ( k // 4 ) * bh ) )
        k += 1
    for i, bg, fg, marks in VARIANTS:
        name, small, mark, _, _, _, style = SPONSORS[i]
        atlas.paste( cell( board( big, name, small, mark, bg, fg, marks, style ), ( bw, bh ) ), ( ( k % 4 ) * bw, ( k // 4 ) * bh ) )
        k += 1
    assert k == 32, k
    # The banners.
    lw = 1024
    banners = [
        plain_banner( ( lw * S, bh * S ), "START", ( 210, 36, 40 ), ( 255, 255, 255 ) ),
        plain_banner( ( lw * S, bh * S ), "ZIEL", ( 22, 70, 170 ), ( 255, 255, 255 ), sub="FINISH" ),
        board( ( lw * S, bh * S ), "COLD GOLD WELTCUP", "", "medal", ( 16, 30, 70 ), ( 236, 190, 70 ),
               ( ( 236, 190, 70 ), ( 160, 30, 40 ) ), ( 0.05, 0.10, 0.0 ), banner=True ),
        board( ( lw * S, bh * S ), "KRISTALLZEIT", "", "watch", ( 14, 14, 18 ), ( 250, 250, 250 ),
               ( ( 250, 250, 250 ), ( 230, 40, 40 ) ), ( 0.03, 0.10, 0.0 ), banner=True ),
        board( ( lw * S, bh * S ), "FIRNWERK", "", "peak_skis", ( 18, 36, 78 ), ( 245, 245, 250 ),
               ( ( 120, 180, 235 ), ( 245, 245, 250 ) ), ( 0.05, 0.10, 0.2 ), banner=True ),
        board( ( lw * S, bh * S ), "GLETSCHERQUELL", "", "drop", ( 246, 248, 252 ), ( 20, 90, 170 ),
               ( ( 40, 140, 220 ), ( 246, 248, 252 ) ), ( 0.03, 0.04, 0.0 ), banner=True ),
        board( ( lw * S, bh * S ), "BERGFUNK", "", "waves", ( 196, 30, 40 ), ( 255, 255, 255 ),
               ( ( 255, 255, 255 ), ( 255, 255, 255 ) ), ( 0.06, 0.08, 0.15 ), banner=True ),
        board( ( lw * S, bh * S ), "WINTERSPIELE", "", "flake", ( 22, 70, 170 ), ( 255, 255, 255 ),
               ( ( 255, 255, 255 ), ( 245, 196, 36 ) ), ( 0.04, 0.12, 0.0 ), banner=True ),
    ]
    for i, b in enumerate( banners ):
        atlas.paste( cell( b, ( lw, bh ) ), ( ( i % 2 ) * lw, 1024 + ( i // 2 ) * bh ) )
    # The flags.
    fw, fh = 192, 128
    for i, code in enumerate( NATIONS ):
        f = flag( code, ( fw * S, fh * S ) )
        atlas.paste( cell( f, ( fw, fh ) ), ( ( i % 10 ) * fw, 1536 + ( i // 10 ) * fh ) )
    # The fans' banners.
    rng = random.Random( 7 )
    for i, ( text, colour, nation ) in enumerate( FANS ):
        b = fan_banner( ( bw * S, bh * S ), text, colour, nation, rng )
        atlas.paste( cell( b, ( bw, bh ) ), ( ( i % 4 ) * bw, 1792 + ( i // 4 ) * bh ) )
    os.makedirs( os.path.dirname( OUT ), exist_ok=True )
    atlas.convert( "RGB" ).save( OUT, optimize=True )
    print( "boards:", OUT )
    if args.preview:
        atlas.convert( "RGB" ).save( args.preview )
    return 0


if __name__ == "__main__":
    sys.exit( main() )
