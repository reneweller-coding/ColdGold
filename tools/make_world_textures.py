"""Turns the paintings of tools/paint_world.py into the textures of the game's world.

    python tools/make_world_textures.py [--only panoramas|detail] [--names NAME ...]

Panoramas: tools/raw/world/pano_<name>_a.jpg and _b.jpg (each a wide painting of a mountain range against a blue sky)
become assets/textures/world/pano_<name>.png, the full circle round the horizon:
  - the sky keyed out (alpha), column by column from the top down to the mountains' outline, its blue taken out of the
    outline's pixels and the transparent sky filled with the mountains' own colour (the mipmaps bleed no blue);
  - the second painting's colours matched to the first's, the two joined end to end and round (A, B, A again): each
    seam where their outlines and colours match best, their outlines bent to meet over the seam and cross-faded;
  - cut to the band from the highest peak down, its height set so the peaks rise to the angle the venue type wants
    (the game draws its pixels square on a ring round the eye).

Detail: tools/raw/world/tile_<name>.jpg (snow, groomed, ice, wood, rock, metal, concrete) become the layers of
assets/textures/world/detail.png (512 x 512 each, one below the other): r, g the slope of the surface's fine relief
(a normal map's x and y, from the brightness as a height), b its brightness around 0.5. Seamless (opposite edges
cross-faded). A tile not painted yet is made procedurally, so the game always finds its layers. Two more layers lie
below them, always made here: drifts (snow the wind has worked: ripples, small drifts, hollows; the wind along x; a its
crust) and worn (a piste many have skied on: tracks along y with their thrown-up edges; a the scraped, icy places).

    python tools/make_world_textures.py --only drifts      (these two alone, the painted ones as they are)

@author Rene Weller
"""
import argparse
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
RAW = os.path.join( ROOT, "tools", "raw", "world" )
OUT = os.path.join( ROOT, "assets", "textures", "world" )

# name: how high its peaks rise above its foot (degrees), how wide the circle is drawn (pixels)
PANORAMAS = { "alpine": 15.0, "prealps": 10.0, "dolomites": 15.0, "valley": 12.0, "nordic": 8.0,
              # the resort pool's (tools/paint_resorts.py)
              "city": 7.0, "fjord": 14.0, "lapland": 9.0, "japan": 13.0, "rockies": 14.0, "nordiclake": 7.0,
              "plateau": 8.0, "dusk": 15.0, "tatra": 14.0, "carpathians": 10.0, "pyrenees": 12.0, "korea": 11.0,
              "tianshan": 13.0, "jura": 10.0, "coastrange": 14.0 }
PANO_WIDTH = 4096
# Paintings with a hazy or coloured sky at the horizon (pale mist, a pink dusk, a rosy dawn) need a looser wand than
# the plain blue one: name: (how little blue still counts as sky, how smooth the sky is).
KEY = { "dusk": ( -0.35, 0.03 ), "carpathians": ( 0.012, 0.04 ), "city": ( 0.010, 0.03 ) }
FOOT = 0.6   # how much of a painting's mountains (from the highest peak down) the panorama keeps

# The detail's layers in the order the shader reads them: name, how strong its relief is.
LAYERS = [ ( "snow", 2.0 ), ( "groomed", 3.0 ), ( "ice", 1.5 ), ( "wood", 3.5 ), ( "rock", 4.0 ), ( "metal", 1.5 ),
           ( "concrete", 2.5 ) ]
TILE = 512


# ------------------------------------------------------------------------------------------------------------ tools

def blur( a, sigma ):
    """Gaussian blur with wrap-around (the tiles repeat), per channel, via the FFT."""
    h, w = a.shape[:2]
    fy = np.fft.fftfreq( h )[:, None]
    fx = np.fft.rfftfreq( w )[None, :]
    kernel = np.exp( -2.0 * ( np.pi * sigma ) ** 2 * ( fx * fx + fy * fy ) )
    if a.ndim == 2:
        return np.fft.irfft2( np.fft.rfft2( a ) * kernel, s=( h, w ) )
    return np.stack( [np.fft.irfft2( np.fft.rfft2( a[..., c] ) * kernel, s=( h, w ) ) for c in range( a.shape[2] )],
                     axis=-1 )


def seamless( a, band ):
    """Cross-fades each edge's last `band` pixels into the opposite edge and crops them: the result tiles."""
    def axis0( x ):
        n = x.shape[0]
        t = np.linspace( 0.0, 1.0, band, endpoint=False )[:, None, None]
        out = x[: n - band].copy()
        out[:band] = x[n - band:] * ( 1.0 - t ) + x[:band] * t
        return out
    a = axis0( a )
    return np.swapaxes( axis0( np.swapaxes( a, 0, 1 ) ), 0, 1 )


def periodic_noise( size, sigma, rng ):
    """White noise blurred round (it tiles), scaled to -1 .. 1."""
    n = blur( rng.standard_normal( ( size, size ) ), sigma )
    return n / max( np.abs( n ).max(), 1e-9 )


# ------------------------------------------------------------------------------------------------------------ detail

def procedural( name ):
    """A tile made without a painting: a grey picture (0 .. 1) of the material."""
    rng = np.random.default_rng( sum( map( ord, name ) ) * 104729 )
    s = TILE
    y, x = np.mgrid[0:s, 0:s] / s
    if name == "snow":
        return 0.5 + 0.30 * periodic_noise( s, 1.2, rng ) + 0.25 * periodic_noise( s, 6.0, rng )
    if name == "groomed":
        ridges = 0.5 + 0.5 * np.sin( 2 * np.pi * 18 * ( x + 0.004 * periodic_noise( s, 20.0, rng ) ) )
        return 0.35 + 0.35 * ridges + 0.15 * periodic_noise( s, 1.5, rng )
    if name == "ice":
        img = Image.new( "L", ( s * 3, s * 3 ), 128 )
        d = ImageDraw.Draw( img )
        for _ in range( 260 ):
            cx, cy = rng.uniform( s, 2 * s, 2 )
            r = rng.uniform( 0.6, 3.0 ) * s
            a0 = rng.uniform( 0, 2 * np.pi )
            span = rng.uniform( 0.05, 0.25 )
            pts = [( cx + r * np.cos( a0 + span * t ) - r * np.cos( a0 ), cy + r * np.sin( a0 + span * t ) - r * np.sin( a0 ) )
                   for t in np.linspace( 0, 1, 24 )]
            d.line( pts, fill=int( rng.uniform( 150, 215 ) ), width=1 )
        big = np.asarray( img, dtype=np.float64 ) / 255.0
        tile = sum( big[j * s:( j + 1 ) * s, i * s:( i + 1 ) * s] for j in range( 3 ) for i in range( 3 ) ) / 9.0
        return tile + 0.05 * periodic_noise( s, 3.0, rng )
    if name == "wood":
        grain = np.sin( 2 * np.pi * ( 24 * x + 2.0 * periodic_noise( s, 30.0, rng ) ) )
        planks = ( ( x * 5 ) % 1.0 < 0.02 ).astype( float )
        return 0.5 + 0.18 * grain + 0.1 * periodic_noise( s, 2.0, rng ) - 0.35 * planks
    if name == "rock":
        return 0.5 + 0.35 * periodic_noise( s, 8.0, rng ) + 0.2 * periodic_noise( s, 2.0, rng )
    if name == "metal":
        return 0.5 + 0.08 * periodic_noise( s, 1.0, rng ) + 0.06 * periodic_noise( s, 14.0, rng )
    return 0.5 + 0.15 * periodic_noise( s, 1.0, rng ) + 0.15 * periodic_noise( s, 10.0, rng )   # concrete


def layer( name, strength ):
    """One layer of detail.png: r, g the relief's slope, b the brightness around 0.5."""
    raw = os.path.join( RAW, "tile_%s.jpg" % name )
    if os.path.exists( raw ):
        img = np.asarray( Image.open( raw ).convert( "RGB" ), dtype=np.float64 ) / 255.0
        img = seamless( img, img.shape[0] // 8 )
        img = np.asarray( Image.fromarray( ( img * 255 ).astype( np.uint8 ) ).resize( ( TILE, TILE ), Image.LANCZOS ),
                          dtype=np.float64 ) / 255.0
        lum = img @ np.array( [0.2126, 0.7152, 0.0722] )
        source = "painted"
    else:
        lum = procedural( name )
        source = "procedural"
    # The light baked into the picture (its large scale) taken out: only the fine detail stays.
    lum = lum - blur( lum, TILE / 10.0 )
    sd = max( lum.std(), 1e-6 )
    bright = np.clip( 0.5 + lum / ( 6.0 * sd ), 0.0, 1.0 )
    # The relief: the brightness as a height (bright stands up), its slopes the normal's x and y.
    height = blur( lum / sd, 0.8 )
    dx = ( np.roll( height, -1, axis=1 ) - np.roll( height, 1, axis=1 ) ) * 0.5
    dy = ( np.roll( height, -1, axis=0 ) - np.roll( height, 1, axis=0 ) ) * 0.5
    n = np.stack( [-dx * strength * 0.25, -dy * strength * 0.25, np.ones_like( height )], axis=-1 )
    n /= np.linalg.norm( n, axis=-1, keepdims=True )
    out = np.stack( [n[..., 0] * 0.5 + 0.5, n[..., 1] * 0.5 + 0.5, bright, np.ones_like( bright )], axis=-1 )
    print( "  %-9s %s" % ( name, source ) )
    return ( np.clip( out, 0, 1 ) * 255 + 0.5 ).astype( np.uint8 )


def relief( height, bright, extra ):
    """A layer from a height in pixels of the tile: r, g the slope (-1 .. 1), b the brightness, a the layer's own mask."""
    dx = ( np.roll( height, -1, axis=1 ) - np.roll( height, 1, axis=1 ) ) * 0.5
    dy = ( np.roll( height, -1, axis=0 ) - np.roll( height, 1, axis=0 ) ) * 0.5
    top = np.percentile( np.hypot( dx, dy ), 99.0 )
    out = np.stack( [0.5 - 0.5 * dx / top, 0.5 - 0.5 * dy / top, bright, extra], axis=-1 )
    return ( np.clip( out, 0, 1 ) * 255 + 0.5 ).astype( np.uint8 )


def stretched_noise( size, along, across, rng ):
    """periodic_noise() longer along x than across it."""
    fy = np.fft.fftfreq( size )[:, None]
    fx = np.fft.rfftfreq( size )[None, :]
    kernel = np.exp( -2.0 * np.pi ** 2 * ( ( along * fx ) ** 2 + ( across * fy ) ** 2 ) )
    n = np.fft.irfft2( np.fft.rfft2( rng.standard_normal( ( size, size ) ) ) * kernel, s=( size, size ) )
    return n / n.std()


def warped( a, by_x, by_y ):
    """A tiling picture pulled about (pixels), read bilinearly."""
    s = a.shape[0]
    y, x = np.mgrid[0:s, 0:s]
    fx, fy = x + by_x, y + by_y
    x0, y0 = np.floor( fx ).astype( int ), np.floor( fy ).astype( int )
    tx, ty = fx - x0, fy - y0
    at = lambda j, i: a[j % s, i % s]
    return ( at( y0, x0 ) * ( 1 - tx ) + at( y0, x0 + 1 ) * tx ) * ( 1 - ty ) + \
           ( at( y0 + 1, x0 ) * ( 1 - tx ) + at( y0 + 1, x0 + 1 ) * tx ) * ty


def drifts():
    """Snow the wind has worked: long ripples with a steep lee, soft drifts among them, smooth hollows."""
    rng = np.random.default_rng( 20261224 )
    s = TILE
    soft = stretched_noise( s, 46.0, 30.0, rng )
    ripple = stretched_noise( s, 17.0, 4.6, rng )
    small = stretched_noise( s, 7.0, 2.2, rng )
    # The crests sharpened (the wind cuts them), and all of it leaning downwind: gentle on one side, steep on the other.
    ripple = 1.6 - np.abs( ripple ) * 1.6
    ripple = np.where( ripple > 0, ripple, ripple * 0.35 )
    where = np.clip( 0.5 + 0.55 * stretched_noise( s, 40.0, 40.0, rng ), 0.06, 1.0 )     # some places blown, some smooth
    height = 9.0 * soft + ( 2.7 * ripple + 0.8 * small ) * where
    height = warped( height, -0.55 * height, 5.0 * stretched_noise( s, 30.0, 30.0, rng ) )
    height = blur( height, 0.9 )
    low = height - blur( height, 26.0 )
    bright = np.clip( 0.5 + 0.16 * low / low.std(), 0, 1 )
    crust = np.clip( 0.5 + 0.30 * stretched_noise( s, 34.0, 18.0, rng ) + 0.10 * ripple * where, 0, 1 )
    print( "  drifts    made" )
    return relief( height, bright, crust )


def worn():
    """A piste many have skied on: pairs of tracks, mostly down it (y), their edges thrown up, some places scraped."""
    rng = np.random.default_rng( 1224 )
    s, up = TILE, 2
    n = s * up
    cut = Image.new( "L", ( n, n ), 0 )
    berm = Image.new( "L", ( n, n ), 0 )
    dc, db = ImageDraw.Draw( cut ), ImageDraw.Draw( berm )
    for _ in range( 54 ):
        x0, y0 = rng.uniform( 0, n, 2 )
        length = rng.uniform( 0.7, 1.6 ) * n
        lean, swing = rng.normal( 0.0, 0.07 ), rng.uniform( 0.01, 0.075 ) * n     # a skier's turns, wide or short
        turns, phase = length / ( rng.uniform( 0.5, 1.3 ) * n ), rng.uniform( 0, 2 * np.pi )
        depth = rng.uniform( 90, 255 )
        gap = rng.uniform( 14, 26 )
        t = np.linspace( 0.0, 1.0, 90 )
        way = 2 * np.pi * turns * t + phase
        throw = 5.0 * np.sin( way )     # the snow lies outside the turn
        for side in ( 0.0, gap ):
            px, py = x0 + side + lean * t * length + swing * np.sin( way ), y0 + t * length
            for ox in ( -n, 0, n ):
                for oy in ( -n, 0 ):
                    for i in range( len( t ) - 1 ):
                        a, b = ( px[i] + ox, py[i] + oy ), ( px[i + 1] + ox, py[i + 1] + oy )
                        if max( a[0], b[0] ) < -9 or min( a[0], b[0] ) > n + 9 or b[1] < 0 or a[1] > n:
                            continue
                        # It fades in and out, and bites deepest in the turn.
                        deep = int( depth * np.sin( np.pi * ( t[i] + 0.005 ) ) ** 0.6 * ( 0.45 + 0.55 * abs( np.sin( way[i] ) ) ) )
                        db.line( [( a[0] + throw[i], a[1] ), ( b[0] + throw[i + 1], b[1] )], fill=deep, width=5 )
                        dc.line( [a, b], fill=deep, width=6 )
    def small( img ):
        return np.asarray( img.resize( ( s, s ), Image.BOX ), dtype=np.float64 ) / 255.0
    cut, berm = small( cut ), small( berm )
    chop = periodic_noise( s, 2.2, rng ) * np.clip( 0.4 + 0.9 * periodic_noise( s, 22.0, rng ), 0, 1 )
    waves = stretched_noise( s, 34.0, 20.0, rng )
    height = blur( -2.6 * cut + 1.5 * berm * ( 1.0 - cut ) + 1.6 * chop + 1.5 * waves, 0.8 )
    ice = np.clip( 0.5 + 0.34 * stretched_noise( s, 16.0, 40.0, rng ), 0, 1 )
    bright = np.clip( 0.52 - 0.26 * cut + 0.14 * berm + 0.10 * chop, 0, 1 )
    print( "  worn      made" )
    return relief( height, bright, ice )


def make_drifts():
    """The two made layers put (again) below the seven others."""
    path = os.path.join( OUT, "detail.png" )
    strip = np.asarray( Image.open( path ).convert( "RGBA" ) )[: TILE * len( LAYERS )]
    Image.fromarray( np.concatenate( [strip, drifts(), worn()], axis=0 ), "RGBA" ).save( path, optimize=True )


def make_detail():
    print( "detail:" )
    strip = np.concatenate( [layer( name, strength ) for name, strength in LAYERS] + [drifts(), worn()], axis=0 )
    Image.fromarray( strip, "RGBA" ).save( os.path.join( OUT, "detail.png" ), optimize=True )


# -------------------------------------------------------------------------------------------------------- panoramas

def key_sky( img, blue_min=0.06, grad_max=0.03 ):
    """The sky of a painting keyed out: alpha (1 the mountains), the outline per column (its row). The sky is what
    reaches the top edge through smooth, blue pixels (a magic wand: the mountains' outline is an edge it cannot cross);
    of the rest only what stands on the ground stays (a cloud floating in the sky goes)."""
    from scipy import ndimage
    h, w, _ = img.shape
    smooth = ndimage.gaussian_filter( img, ( 1, 1, 0 ) )
    grad = ( np.abs( np.diff( smooth, axis=0, append=smooth[-1:] ) ) +
             np.abs( np.diff( smooth, axis=1, append=smooth[:, -1:] ) ) ).sum( axis=-1 )
    blue = img[..., 2] - np.maximum( img[..., 0], img[..., 1] )
    grad[:, :2] = grad[:, -2:] = 0.0   # the picture's own edges are no outline
    labels, _ = ndimage.label( ( grad < grad_max ) & ( blue > blue_min ) )
    sky = np.isin( labels, np.unique( labels[:4][labels[:4] > 0] ) )
    sky = ndimage.binary_closing( sky, iterations=2 )
    sky[:2] = True   # the top edge is sky (as asked for)
    labels, _ = ndimage.label( ~sky )
    mountain = np.isin( labels, np.unique( labels[-1][labels[-1] > 0] ) )
    # The outline: per column the first row of the mountains; the edge a little soft.
    outline = np.where( mountain.any( axis=0 ), np.argmax( mountain, axis=0 ), h - 1 ).astype( np.float64 )
    alpha = ndimage.gaussian_filter( mountain.astype( np.float64 ), 0.6 )
    alpha = np.where( mountain, np.maximum( alpha, 0.5 ), alpha * 0.8 )
    rows = np.arange( h )[:, None]
    alpha[rows > outline[None, :] + 2] = 1.0
    return np.clip( alpha, 0.0, 1.0 ), outline


def decontaminate( img, outline ):
    """The outline's pixels take the colour from a little below (no sky blue in them), the sky above it the
    mountains' own colour (mipmaps bleed no blue into the edge)."""
    h, w, _ = img.shape
    out = img.copy()
    cols = np.arange( w )
    o = np.clip( outline.astype( int ), 0, h - 1 )
    inside = np.clip( o + 3, 0, h - 1 )
    for d in range( 0, 3 ):
        r = np.clip( o + d, 0, h - 1 )
        out[r, cols] = img[inside, cols]
    for r in range( h ):
        above = r < o - 1
        out[r, above] = out[np.clip( o - 1, 0, h - 1 ), cols][above]
    return out


def outline_cost( oa, ob, ca, cb ):
    """How badly two stretches of outline (rows) and lower colours (mean per column) match."""
    return np.mean( np.abs( oa - ob ) ) + 120.0 * np.mean( np.abs( ca - cb ) )


def blend_seam( a, aa, oa, b, ba, ob ):
    """Two stretches of equal width cross-faded, their outlines bent to meet: each column's mountain stretched
    between the foot and the outline blended from both."""
    h, wid, _ = a.shape
    t = 0.5 - 0.5 * np.cos( np.linspace( 0.0, np.pi, wid ) )
    o = oa * ( 1 - t ) + ob * t
    rows = np.arange( h, dtype=np.float64 )
    out = np.zeros_like( a )
    alpha = np.zeros( ( h, wid ) )
    for x in range( wid ):
        cols = []
        for img, al, src in ( ( a, aa, oa ), ( b, ba, ob ) ):
            # The output's row r takes the source's row where it lies as far between the foot and the outline.
            k = ( h - 1 - src[x] ) / max( h - 1 - o[x], 1.0 )
            sr = np.clip( h - 1 - ( h - 1 - rows ) * k, 0, h - 1 )
            i0 = np.floor( sr ).astype( int )
            i1 = np.minimum( i0 + 1, h - 1 )
            f = ( sr - i0 )[:, None]
            col = img[i0, x] * ( 1 - f ) + img[i1, x] * f
            av = al[i0, x] * ( 1 - f[:, 0] ) + al[i1, x] * f[:, 0]
            cols.append( ( col, av ) )
        out[:, x] = cols[0][0] * ( 1 - t[x] ) + cols[1][0] * t[x]
        alpha[:, x] = cols[0][1] * ( 1 - t[x] ) + cols[1][1] * t[x]
    return out, alpha, o


def value_noise( n, freq, rng ):
    """Smooth periodic value noise: a random grid of freq x freq, interpolated (smoothstep) to n x n."""
    g = rng.uniform( -1.0, 1.0, ( freq, freq ) )
    t = np.arange( n ) * freq / n
    i0 = np.floor( t ).astype( int ) % freq
    i1 = ( i0 + 1 ) % freq
    f = t - np.floor( t )
    f = f * f * ( 3 - 2 * f )
    a = g[i0][:, i0] * ( 1 - f )[None, :] + g[i0][:, i1] * f[None, :]
    b = g[i1][:, i0] * ( 1 - f )[None, :] + g[i1][:, i1] * f[None, :]
    return a * ( 1 - f )[:, None] + b * f[:, None]


def ridged( n, rng, base, octaves, gain=2.0 ):
    """Ridged multifractal (Musgrave): sharp crests, rougher where the crests stand high."""
    total, weight = np.zeros( ( n, n ) ), np.ones( ( n, n ) )
    amp, freq, norm = 1.0, base, 0.0
    for _ in range( octaves ):
        sig = 1.0 - np.abs( value_noise( n, freq, rng ) )
        sig = sig * sig * weight
        weight = np.clip( sig * gain, 0.0, 1.0 )
        total += sig * amp
        norm += amp
        amp *= 0.5
        freq *= 2
    return total / norm


# A rendered stand-in per type: highest peak (m), sharpness, snow line and tree line (shares of the peak), rock colour.
RENDERED = { "alpine": ( 2600, 1.0, 0.24, 0.15, ( 0.46, 0.45, 0.49 ) ),
             "dolomites": ( 2400, 1.25, 0.34, 0.16, ( 0.76, 0.71, 0.63 ) ),
             "prealps": ( 1500, 0.5, 0.26, 0.26, ( 0.45, 0.44, 0.46 ) ),
             "valley": ( 1900, 0.8, 0.26, 0.18, ( 0.46, 0.45, 0.48 ) ),
             "nordic": ( 950, 0.3, 0.36, 0.5, ( 0.46, 0.45, 0.47 ) ) }


def rendered_panorama( name, rise ):
    """A stand-in while no painting exists: the ring of mountains rendered from a fractal height field round the
    venue (voxel space: per direction the samples from near to far, each above the highest so far showing), its
    snow, rock and forest lit from the left, the far ones paler in the haze."""
    peak, sharp, snowl, treel, rock = RENDERED[name]
    n, cell = 2048, 40.0
    rng = np.random.default_rng( sum( map( ord, name ) ) * 7919 )
    hgt = ridged( n, rng, 8, 8 ) ** ( 0.8 + 0.6 * sharp ) * ( 0.6 + 0.6 * ( value_noise( n, 4, rng ) * 0.5 + 0.5 ) ) * peak
    yy, xx = np.mgrid[0:n, 0:n]
    c0 = n / 2
    hgt *= np.clip( ( np.hypot( xx - c0, yy - c0 ) * cell - 5000.0 ) / 9000.0, 0.0, 1.0 ) ** 0.7
    gy, gx = np.gradient( hgt, cell )
    nrm = np.stack( [-gx, np.ones_like( hgt ), -gy], -1 )
    nrm /= np.linalg.norm( nrm, axis=-1, keepdims=True )
    sun = np.array( [-0.7, 0.45, -0.3] ) / np.linalg.norm( [-0.7, 0.45, -0.3] )
    lit = np.clip( nrm @ sun, 0.0, 1.0 ) * 0.85 + 0.22
    slope = 1.0 - nrm[..., 1]
    noise = value_noise( n, 128, rng ) * 0.6 + value_noise( n, 512, rng ) * 0.4
    snow = np.clip( ( hgt - peak * snowl - noise * peak * 0.08 ) / 120.0, 0, 1 ) * np.clip( 1.0 - ( slope - 0.42 ) * 4.0, 0, 1 )
    forest = np.clip( ( peak * treel + noise * 100.0 - hgt ) / 80.0, 0, 1 ) * np.clip( 1.0 - ( slope - 0.35 ) * 4.0, 0, 1 )
    col = np.array( rock )[None, None, :] * ( 0.85 + 0.3 * noise[..., None] )
    col = col * ( 1 - forest[..., None] ) + np.array( [0.16, 0.24, 0.19] ) * forest[..., None]
    col = col * ( 1 - snow[..., None] ) + np.array( [0.95, 0.96, 1.0] ) * snow[..., None]
    col = col * lit[..., None]
    w = PANO_WIDTH
    top, bottom = rise * 1.25, -2.0   # degrees: the rows' angles, square pixels round the circle
    h = int( round( ( top - bottom ) * w / 360.0 ) )
    az = np.arange( w ) / w * 2 * np.pi
    rows = np.radians( np.linspace( top, bottom, h ) )
    angs, cols = [], []
    for d in np.geomspace( 5500.0, 38000.0, 900 ):
        px, py = ( c0 + np.cos( az ) * d / cell ) % n, ( c0 + np.sin( az ) * d / cell ) % n
        i0, j0 = px.astype( int ), py.astype( int )
        fx, fy = px - i0, py - j0
        i1, j1 = ( i0 + 1 ) % n, ( j0 + 1 ) % n
        hh = ( hgt[j0, i0] * ( 1 - fx ) * ( 1 - fy ) + hgt[j0, i1] * fx * ( 1 - fy ) + hgt[j1, i0] * ( 1 - fx ) * fy +
               hgt[j1, i1] * fx * fy )
        c = col[j0, i0] * ( 1 - fx )[:, None] + col[j0, i1] * fx[:, None]
        a = 1.0 - np.exp( -d / 24000.0 )
        angs.append( np.arctan2( hh - 120.0 - d * d / ( 2 * 6.371e6 ), d ) )
        cols.append( c * ( 1 - a ) + np.array( [0.70, 0.78, 0.90] ) * a )
    angs = np.maximum.accumulate( np.array( angs ), axis=0 )
    cols = np.array( cols )
    rgb, alpha = np.zeros( ( h, w, 3 ) ), np.zeros( ( h, w ) )
    for r, th in enumerate( rows ):
        mask = angs >= th
        rgb[r] = cols[np.argmax( mask, axis=0 ), np.arange( w )]
        alpha[r] = mask.any( axis=0 )
    # Cut above the highest peak.
    used = np.where( alpha.max( axis=1 ) > 0 )[0]
    first = max( int( used[0] ) - 4, 0 ) if len( used ) else 0
    return np.clip( rgb[first:], 0, 1 ), alpha[first:]


def make_panorama( name, rise ):
    paths = [os.path.join( RAW, "pano_%s_%s.jpg" % ( name, k ) ) for k in "abcd"]
    paths = [p for p in paths if os.path.exists( p )]
    if not paths:
        rgb, alpha = rendered_panorama( name, rise )
        out = np.concatenate( [rgb, alpha[..., None]], axis=-1 )
        Image.fromarray( ( np.clip( out, 0, 1 ) * 255 + 0.5 ).astype( np.uint8 ), "RGBA" ).save(
            os.path.join( OUT, "pano_%s.png" % name ), optimize=True )
        print( "  %-9s rendered (not painted yet)" % name )
        return
    # All at the height of the smallest (a painting may have been made larger); keyed; the colours of the others
    # matched to the first's (mean and spread per channel over the mountains).
    ims = [Image.open( p ).convert( "RGB" ) for p in paths]
    hh = min( im.height for im in ims )
    imgs = [np.asarray( im.resize( ( round( im.width * hh / im.height ), hh ), Image.LANCZOS ), dtype=np.float64 ) / 255.0
            for im in ims]
    blue_min, grad_max = KEY.get( name, ( 0.06, 0.03 ) )
    keys = [key_sky( img, blue_min, grad_max ) for img in imgs]
    m0 = keys[0][0] > 0.5
    for img, ( al, _ ) in zip( imgs[1:], keys[1:] ):
        mk = al > 0.5
        for c in range( 3 ):
            s0, sk = imgs[0][..., c][m0], img[..., c][mk]
            img[..., c] = np.clip( ( img[..., c] - sk.mean() ) * ( s0.std() / max( sk.std(), 1e-6 ) ) + s0.mean(), 0, 1 )
    imgs = [decontaminate( img, ol ) for img, ( _, ol ) in zip( imgs, keys )]
    h = hh
    seam = 320
    lows = [( img * al[..., None] )[h // 2:].mean( axis=0 ).mean( axis=-1 ) for img, ( al, _ ) in zip( imgs, keys )]

    def best( o1, l1, o2, l2 ):
        """Where the end of one painting meets the start of the next best: (its end column, the next one's start)."""
        w1, w2 = len( o1 ), len( o2 )
        found, cost = ( w1, 0 ), 1e18
        for e in range( w1 - w1 // 5, w1 + 1, 8 ):
            for s in range( 0, w2 // 5, 8 ):
                c = outline_cost( o1[e - seam:e], o2[s:s + seam], l1[e - seam:e], l2[s:s + seam] )
                if c < cost:
                    found, cost = ( e, s ), c
        return found, cost

    # Round the circle: each painting's end into the next one's start, the last one's into the first's.
    n = len( imgs )
    ends, starts, costs = [0] * n, [0] * n, []
    for k in range( n ):
        nxt = ( k + 1 ) % n
        ( ends[k], starts[nxt] ), c = best( keys[k][1], lows[k], keys[nxt][1], lows[nxt] )
        costs.append( c )
    rgb_parts, alpha_parts = [], []
    for k in range( n ):
        nxt = ( k + 1 ) % n
        a0, a1, b0 = starts[k], ends[k], starts[nxt]
        rgb_parts.append( imgs[k][:, a0 + seam:a1 - seam] )
        alpha_parts.append( keys[k][0][:, a0 + seam:a1 - seam] )
        sr, sa, _ = blend_seam( imgs[k][:, a1 - seam:a1], keys[k][0][:, a1 - seam:a1], keys[k][1][a1 - seam:a1],
                                imgs[nxt][:, b0:b0 + seam], keys[nxt][0][:, b0:b0 + seam], keys[nxt][1][b0:b0 + seam] )
        rgb_parts.append( sr )
        alpha_parts.append( sa )
    rgb = np.concatenate( rgb_parts, axis=1 )
    alpha = np.concatenate( alpha_parts, axis=1 )
    total = rgb.shape[1]
    # The band from just above the highest peak down to FOOT of the mountains' height (the lowest slopes stand behind
    # the venue's far terrain anyway); its height so the highest peaks rise `rise` degrees above the foot.
    rows = np.where( alpha.max( axis=1 ) > 0.02 )[0]
    top = max( int( rows[0] ) - 6, 0 )
    bottom = top + int( ( h - top ) * FOOT )
    rgb, alpha = rgb[top:bottom], alpha[top:bottom]
    peak = np.percentile( ( alpha > 0.5 ).sum( axis=0 ), 99.5 )
    height = int( round( rgb.shape[0] * ( rise / 360.0 * PANO_WIDTH ) / max( peak / total * PANO_WIDTH, 1.0 ) ) )
    out = np.concatenate( [rgb, alpha[..., None]], axis=-1 )
    img = Image.fromarray( ( np.clip( out, 0, 1 ) * 255 + 0.5 ).astype( np.uint8 ), "RGBA" )
    img = img.resize( ( PANO_WIDTH, max( height, 16 ) ), Image.LANCZOS )
    img.save( os.path.join( OUT, "pano_%s.png" % name ), optimize=True )
    squash = ( rise / 360.0 ) / max( peak / total, 1e-6 )
    print( "  %-9s %d paintings, seams %s, %d px round, peaks %.0f px, squashed to %.2f -> %d x %d" %
           ( name, n, " / ".join( "%.0f" % c for c in costs ), total, peak, squash, img.width, img.height ) )


def make_panoramas( names=None ):
    print( "panoramas:" )
    for name, rise in PANORAMAS.items():
        if names and name not in names:
            continue
        make_panorama( name, rise )


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--only", choices=["panoramas", "detail", "drifts"], default=None )
    ap.add_argument( "--names", nargs="*", default=None, help="only these panoramas (default: all)" )
    args = ap.parse_args()
    os.makedirs( OUT, exist_ok=True )
    if args.only in ( None, "detail" ):
        make_detail()
    if args.only == "drifts":
        make_drifts()
    if args.only in ( None, "panoramas" ):
        make_panoramas( args.names )
    return 0


if __name__ == "__main__":
    sys.exit( main() )
