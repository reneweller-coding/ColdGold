"""Paints the panoramas of the resort pool (src/Resort.cpp) with FLUX.2, locally in WSL: fifteen more rings of
mountains, cities, coasts and plateaus besides the five of tools/paint_world.py, in the same format (three wide
paintings each against a plain blue sky; tools/make_world_textures.py keys the sky out, joins the three round the
circle and writes assets/textures/world/pano_<name>.png).

    python tools/paint_resorts.py [--force NAME ...] [--dry]
    python tools/make_world_textures.py --only panoramas

The paintings land in tools/raw/world/pano_<name>_<a|b|c>.jpg (kept in the repository). Existing ones are skipped;
--force NAME paints a panorama again (all three of it). The GPU rule of ROUND3 holds: this waits for a quiet card
(no GPU_BELEGT.txt, no GPU_PAUSE.txt, 24000 MB free for more than a minute), takes it through gpu_card.py, paints
everything in ONE run and lets the card go again.

No text, no logos, nothing real: no brands, persons or real places.

@author Rene Weller
"""
import argparse
import json
import os
import subprocess
import sys
import time

sys.path.insert( 0, os.path.dirname( os.path.abspath( __file__ ) ) )
import paint_world as pw   # noqa: E402  (the shared GPU waiting and the picture format)

LIGHT = "bright winter morning light from the left"
FOOT = ( "Very wide panoramic landscape photograph, {what}, seen from far away, the whole horizon stretching across the "
         "width of the picture, its foot along the bottom edge, the tops reaching about halfway up, above them a plain "
         "clear cloudless deep blue sky, {light}, crisp air, soft haze on the most distant parts, natural colours, "
         "highly detailed, no people, no foreground, no text, no logos, no signs" )

# The same without haze: for ranges whose ridges must stand sharp against the sky (the keying of the sky needs an
# outline, mist along the horizon would be taken for mountain).
FOOT_CLEAR = FOOT.replace( "soft haze on the most distant ridges", "every ridge crisp and sharply outlined against the sky, no mist, no fog, no haze anywhere" )
CLEAR = ( "korea", "jura", "lapland" )

# name: ( what, light ). Each is painted three times (three seeds) and joined round the circle.
PANORAMAS = {
    "city": ( "the skyline of a big city in winter seen across snowy parkland: dozens of modern glass and concrete "
              "towers of different heights, some old stone buildings and a slender television tower, snow dusting "
              "the roofs, bare snowy trees at the foot, a pale haze over the streets, no recognisable landmark",
              LIGHT ),
    "fjord": ( "a Scandinavian fjord coast in winter: steep rounded snow-covered mountains rising straight out of calm "
               "dark water, dark spruce and birch on the lower slopes, a few red and white wooden houses at the "
               "waterline, snowy islands in the water, pale distant headlands", LIGHT ),
    "lapland": ( "the rounded treeless fells of Lapland in deep winter: long smooth white domes and wide shoulders "
                 "covered in thick snow, strange snow-laden spruces standing like white ghosts on the lower slopes, "
                 "frozen lakes and flat bogs between the fells",
                 "soft low pale golden light from the left, the fells' slopes glowing faintly pink" ),
    "japan": ( "a Japanese-style alpine range in winter: steep forested ridges of cedar and beech white with snow, a "
               "perfectly conical snow-capped volcano among them, mist in the valleys, jagged snowy ridge lines far "
               "behind, tiny wooden farm houses with snowy thatched roofs on the lowest slopes", LIGHT ),
    "rockies": ( "Rocky-Mountain style peaks in winter: massive broad pyramids and long jagged ridges of grey layered "
                 "rock with snow in every gully, vast dark pine forests on the foothills, a wide snowy plain at the "
                 "foot with a frozen river", LIGHT ),
    "nordiclake": ( "a large frozen forest lake in the north in winter: a flat white ice surface across the bottom of "
                    "the picture, the far shore a long dark line of snow-laden spruce and pine forest, low rounded "
                    "hills behind it, a few small wooden cabins with smoking chimneys on the shore", LIGHT ),
    "plateau": ( "a dry high plateau in winter: flat-topped brown and ochre mesas and wide eroded ridges lightly "
                 "dusted with snow, pale steppe grass and scattered dark juniper at their feet, a thin air and very "
                 "clear distance, a far range of snow-covered peaks on the horizon", LIGHT ),
    "dusk": ( "a Dolomites-like range of pale limestone spires, towers and walls at dusk: the rock faces glowing pink "
              "and orange in the alpenglow, deep blue shadows in the gullies and over the snowy scree slopes, dark "
              "forests at the foot",
              "the last rosy orange alpenglow light from the left" ),
    "tatra": ( "the Tatra-like granite mountains in winter: a compact range of sharp rocky ridges, steep grey rock "
               "faces and saddles, wide snowfields and dwarf pine, dark spruce forests below and open snowy "
               "meadows with a few wooden huts at the foot", LIGHT ),
    "carpathians": ( "long, wide, rounded wooded ridges of the Carpathians in winter: endless beech and spruce forests "
                     "white with rime, bare grey-brown deciduous trees showing between the snow, open snowy mountain "
                     "pastures on the tops, villages with snowy roofs in the folds of the valleys", LIGHT ),
    "pyrenees": ( "the Pyrenees in winter: a steep, dry, rugged wall of grey and ochre rock ridges and rounded peaks "
                  "with snow in bands and gullies, open barren slopes with little forest, a few stone villages with "
                  "snowy roofs and a small stone chapel in the foothills", LIGHT ),
    "korea": ( "layer upon layer of rounded granite hills in winter, as in Korea: bare grey-brown deciduous forest "
               "and dark pines dusted with snow, pale granite domes among the forest, each ridge a little paler "
               "and bluer than the one in front of it", LIGHT ),
    "tianshan": ( "a high dry continental mountain range in winter: steep glaciated white peaks rising over a wide "
                  "brown steppe, dark spruce belts in the side valleys, long pale scree slopes, a huge open sky, "
                  "ridges of snow-covered rock behind each other", LIGHT ),
    "jura": ( "low, long, softly rolling forested ridges in winter, like the Jura: dark spruce forest and open "
              "snowy pasture with scattered old trees and stone walls, small farms with snowy broad roofs, wide "
              "snowy basins between the ridges, the highest ridge crowned by dark forest", LIGHT ),
    "coastrange": ( "maritime coast mountains of the Pacific north-west in winter: heavily glaciated steep peaks "
                    "streaked by waterfalls of ice, dense dark conifer rainforest up to the snow line, low clouds "
                    "caught on the ridges, an inlet of calm dark water at the foot", LIGHT ),
}
SEEDS = ( 101, 211, 307 )
RAW = pw.RAW


def tasks():
    """Every painting: name, prompt, size, seed."""
    out = []
    for name, ( what, light ) in PANORAMAS.items():
        for k, seed in enumerate( SEEDS ):
            out.append( ( "pano_%s_%s" % ( name, "abc"[k] ), ( FOOT_CLEAR if name in CLEAR else FOOT ).format( what=what, light=light ),
                         pw.PANO_SIZE, seed ) )
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--force", nargs="*", default=[] )
    ap.add_argument( "--dry", action="store_true" )
    args = ap.parse_args()
    os.makedirs( RAW, exist_ok=True )
    for name in args.force:
        for k in "abc":
            path = os.path.join( RAW, "pano_%s_%s.jpg" % ( name, k ) )
            if os.path.exists( path ):
                os.remove( path )
    todo = [{ "prompt": p, "out": os.path.join( RAW, n + ".jpg" ).replace( "\\", "/" ), "width": s[0], "height": s[1],
              "seed": seed } for n, p, s, seed in tasks() if not os.path.exists( os.path.join( RAW, n + ".jpg" ) )]
    if not todo:
        print( "nothing to paint" )
        return 0
    spec = os.path.join( RAW, "tasks_resorts.json" )
    with open( spec, "w", encoding="utf-8" ) as f:
        json.dump( todo, f, indent=1 )
    print( "%d paintings to make" % len( todo ), flush=True )
    if args.dry:
        return 0
    sys.path.insert( 0, pw.GAMES )
    import gpu_card
    while True:
        start = None
        while start is None or time.time() - start < pw.QUIET_S:
            if pw.gpu_quiet():
                start = start or time.time()
            else:
                start = None
            time.sleep( 3 )
        try:
            card = gpu_card.acquire( "Cold Gold resorts (FLUX: Panoramen der Orte)", timeout=60 )
        except TimeoutError:
            continue
        try:
            if not pw.gpu_quiet_memory():
                print( time.strftime( "%H:%M:%S" ), "memory taken meanwhile, waiting again", flush=True )
                continue
            print( time.strftime( "%H:%M:%S" ), "GPU held, painting", flush=True )
            linux = "/mnt/" + spec[0].lower() + spec[2:].replace( "\\", "/" )
            cmd = "cd /tmp && ~/miniconda3/envs/flux/bin/python %s %s" % ( pw.FLUX, linux )
            r = subprocess.run( ["wsl.exe", "-d", "Ubuntu-22.04", "--", "bash", "-c", cmd], creationflags=0x00004000 )
            print( time.strftime( "%H:%M:%S" ), "exit", r.returncode, flush=True )
        finally:
            card.release()
        break
    missing = [t["out"] for t in todo if not os.path.exists( t["out"] )]
    print( "missing:", missing if missing else "none", flush=True )
    return 0 if not missing else 1


if __name__ == "__main__":
    sys.exit( main() )
