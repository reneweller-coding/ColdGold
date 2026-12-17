"""Letters the banners of the ice halls into one atlas: assets/textures/hall/banners.png (src/IceHall.cpp hangs them on
the stands' fronts and from the roof).

    python tools/make_hall_banners.py [--preview out.png]

Everything is drawn, nothing painted: the sponsors are made up (no real brand), the game's own font (Barlow, assets/fonts)
letters them. The atlas is 2048 x 384: 24 banners of 512 x 64 (8 : 1), four to a row, six rows, in this order (IceHall.cpp
knows the same layout): 20 sponsors, then WELTCUP, WINTERSPIELE, EISARENA, FAIR PLAY. Each is drawn at twice its size and
scaled down; its border colour runs to the cell's edge so that the mipmaps bleed nothing of the neighbours into it.

@author Rene Weller
"""
import argparse
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
FONT = os.path.join( ROOT, "assets", "fonts", "Barlow-Regular.ttf" )
OUT = os.path.join( ROOT, "assets", "textures", "hall", "banners.png" )
W, H, S = 512, 64, 2
COLS, ROWS = 4, 6

# text, small text, background, text, accent, style
BANNERS = [
    ( "KRYOVA", "ENERGIE FÜR DEN WINTER", ( 14, 52, 110 ), ( 255, 255, 255 ), ( 90, 200, 255 ), "flake" ),
    ( "EISWERK SÜD", "", ( 236, 238, 242 ), ( 20, 40, 90 ), ( 210, 40, 46 ), "stripe" ),
    ( "FROSTRAUM", "BÄDER & WELLNESS", ( 18, 120, 140 ), ( 255, 255, 255 ), ( 255, 220, 120 ), "split" ),
    ( "GLISSANDO", "SPORT", ( 220, 46, 40 ), ( 255, 255, 255 ), ( 30, 30, 36 ), "chevron" ),
    ( "NORDHANG", "VERSICHERUNG", ( 28, 44, 70 ), ( 245, 245, 250 ), ( 196, 160, 60 ), "stripe" ),
    ( "HALLENBAU BRANDT", "", ( 240, 190, 40 ), ( 30, 30, 34 ), ( 30, 30, 34 ), "checker" ),
    ( "SILBERKUFE", "", ( 40, 44, 52 ), ( 232, 236, 242 ), ( 150, 160, 176 ), "flake" ),
    ( "RIMEX", "WERKZEUG", ( 255, 255, 255 ), ( 200, 40, 40 ), ( 30, 30, 34 ), "split" ),
    ( "EISBÄR BROT", "", ( 120, 80, 50 ), ( 250, 244, 232 ), ( 250, 244, 232 ), "stripe" ),
    ( "LUMINA", "STROM", ( 250, 214, 60 ), ( 40, 36, 20 ), ( 40, 36, 20 ), "chevron" ),
    ( "AUREA BANK", "", ( 16, 70, 60 ), ( 244, 238, 220 ), ( 214, 176, 70 ), "stripe" ),
    ( "POLARFUCHS", "REISEN", ( 236, 120, 40 ), ( 255, 255, 255 ), ( 30, 40, 70 ), "split" ),
    ( "TANNENWALD", "HOLZ & BAU", ( 30, 84, 52 ), ( 240, 244, 236 ), ( 190, 150, 90 ), "stripe" ),
    ( "SNÖRIA", "MILCH AUS DEN BERGEN", ( 255, 255, 255 ), ( 30, 80, 170 ), ( 30, 80, 170 ), "flake" ),
    ( "VANTARO", "MOBIL", ( 20, 20, 26 ), ( 255, 255, 255 ), ( 60, 200, 120 ), "chevron" ),
    ( "KRISTALL QUELLE", "", ( 170, 214, 236 ), ( 16, 50, 100 ), ( 255, 255, 255 ), "flake" ),
    ( "ARKTIS LOGISTIK", "", ( 60, 66, 76 ), ( 255, 255, 255 ), ( 240, 140, 30 ), "split" ),
    ( "FIRNLICHT", "KAFFEE", ( 90, 50, 40 ), ( 255, 240, 220 ), ( 230, 170, 80 ), "stripe" ),
    ( "GLETSCHERQUELL", "", ( 24, 90, 150 ), ( 255, 255, 255 ), ( 200, 230, 255 ), "flake" ),
    ( "BLAUE STUNDE", "BÜROTECHNIK", ( 226, 232, 244 ), ( 24, 44, 120 ), ( 24, 44, 120 ), "checker" ),
    ( "WELTCUP", "WORLD CUP", ( 12, 30, 80 ), ( 255, 255, 255 ), ( 214, 170, 60 ), "stripe" ),
    ( "WINTERSPIELE", "WINTER GAMES", ( 250, 250, 252 ), ( 20, 40, 100 ), ( 214, 170, 60 ), "flake" ),
    ( "EISARENA", "ICE ARENA", ( 20, 60, 140 ), ( 255, 255, 255 ), ( 255, 255, 255 ), "chevron" ),
    ( "FAIR PLAY", "", ( 30, 120, 70 ), ( 255, 255, 255 ), ( 250, 214, 60 ), "split" ),
]


def font( px ):
    return ImageFont.truetype( FONT, int( px ) )


def flake( d, cx, cy, r, col, width ):
    """A six-armed snow crystal."""
    for k in range( 6 ):
        a = k * math.pi / 3
        ex, ey = cx + r * math.cos( a ), cy + r * math.sin( a )
        d.line( [( cx, cy ), ( ex, ey )], fill=col, width=width )
        for t in ( 0.5, 0.75 ):
            bx, by = cx + r * t * math.cos( a ), cy + r * t * math.sin( a )
            for s in ( -1, 1 ):
                b = a + s * math.pi / 3.2
                d.line( [( bx, by ), ( bx + r * 0.28 * math.cos( b ), by + r * 0.28 * math.sin( b ) )], fill=col, width=width )


def banner( entry ):
    text, small, bg, fg, accent, style = entry
    w, h = W * S, H * S
    img = Image.new( "RGB", ( w, h ), bg )
    d = ImageDraw.Draw( img )
    pad = 0.0
    if style == "stripe":
        d.rectangle( [0, h - 9 * S, w, h], fill=accent )
        d.rectangle( [0, 0, w, 4 * S], fill=accent )
    elif style == "split":
        d.polygon( [( w * 0.78, 0 ), ( w, 0 ), ( w, h ), ( w * 0.70, h )], fill=accent )
    elif style == "chevron":
        for k in range( 5 ):
            x = w * 0.70 + k * 34 * S
            d.polygon( [( x, 0 ), ( x + 18 * S, 0 ), ( x + 36 * S, h / 2 ), ( x + 18 * S, h ), ( x, h )], fill=accent )
    elif style == "checker":
        s = 8 * S
        for ix in range( 0, 5 ):
            for iy in range( 0, h // s ):
                if ( ix + iy ) % 2 == 0:
                    d.rectangle( [w - ( ix + 1 ) * s, iy * s, w - ix * s, ( iy + 1 ) * s], fill=accent )
                    d.rectangle( [ix * s, iy * s, ( ix + 1 ) * s, ( iy + 1 ) * s], fill=accent )
    elif style == "flake":
        flake( d, 36 * S, h / 2, 26 * S, accent, 3 * S )
        flake( d, w - 36 * S, h / 2, 26 * S, accent, 3 * S )
        pad = 40 * S
    f = font( ( 40 if not small else 32 ) * S )
    tw = f.getlength( text )
    x = ( w - tw ) / 2
    if style == "split" or style == "chevron":
        x = ( w * 0.66 - tw ) / 2 + 8 * S
    ty = h * ( 0.40 if small else 0.50 )
    d.text( ( x, ty ), text, font=f, fill=fg, anchor="lm" )
    if small:
        f2 = font( 15 * S )
        sw = f2.getlength( small )
        x2 = x + ( tw - sw ) / 2
        d.text( ( x2, h * 0.76 ), small, font=f2, fill=fg, anchor="lm" )
    img = img.resize( ( W, H ), Image.LANCZOS )
    # The border colour runs to the edge (no bleeding of the neighbours through the mipmaps).
    d = ImageDraw.Draw( img )
    d.rectangle( [0, 0, W - 1, H - 1], outline=bg, width=1 )
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--preview", default=None )
    args = ap.parse_args()
    atlas = Image.new( "RGB", ( W * COLS, H * ROWS ), ( 0, 0, 0 ) )
    for i, entry in enumerate( BANNERS ):
        atlas.paste( banner( entry ), ( ( i % COLS ) * W, ( i // COLS ) * H ) )
    os.makedirs( os.path.dirname( OUT ), exist_ok=True )
    atlas.save( OUT, optimize=True )
    print( "%d banners -> %s" % ( len( BANNERS ), OUT ) )
    if args.preview:
        atlas.save( args.preview )
    return 0


if __name__ == "__main__":
    sys.exit( main() )
