"""Paints the pictures behind the world's textures with FLUX.2 (locally, in WSL): the mountain panoramas round the
venues and the tiles of the surfaces' fine detail (snow, groomed piste, ice, wood, rock, painted metal, concrete).

    python tools/paint_world.py [--force NAME ...] [--dry]

The paintings land in tools/raw/world/<name>.jpg (kept: tools/make_world_textures.py turns them into the game's
textures, and runs again without the GPU). Existing paintings are skipped; --force paints them again.

The GPU is shared with other game sessions: this waits until it is quiet (no G:/Tools/Games/GPU_BELEGT.txt, no
GPU_PAUSE.txt, at least 24000 MB free) for more than a minute, takes the card (gpu_card.py writes and checks the flag),
paints everything in one run (the model loads once) and lets the card go again.

No text and no logos are asked for (FLUX spells badly); nothing real: no brands, persons or real places.

@author Rene Weller
"""
import argparse
import json
import os
import subprocess
import sys
import time

ROOT = os.path.dirname( os.path.dirname( os.path.abspath( __file__ ) ) )
RAW = os.path.join( ROOT, "tools", "raw", "world" )
GAMES = "G:/Tools/Games"
FLUX = "/mnt/g/Tools/Games/DarkConcordance/tools/flux_wsl.py"
NEED_MB = 24000
QUIET_S = 62

# The panoramas: three paintings each (three seeds), joined round the full circle by make_world_textures.py. The
# mountains stand in the lower part against a plain blue sky (it is keyed out: the game's own sky shows instead).
PANO = ( "Very wide panoramic landscape photograph, {what}, seen from far away, the range stretching across the whole "
         "width of the picture, its foot along the bottom edge, the peaks reaching about halfway up, above them a "
         "plain clear cloudless deep blue sky, bright winter morning light from the left, crisp air, soft haze on the "
         "most distant ridges, natural colours, highly detailed, no people, no foreground, no text, no logos" )
PANORAMAS = {
    "alpine": "a high Alpine mountain range in deep winter: jagged glaciated granite peaks and sharp ridges, steep dark "
              "rock faces streaked with snow, glaciers and wide snowfields above the snow line, dark green conifer "
              "forests on the lower slopes and in the valleys",
    "prealps": "the gentle snowy foothills of the Alps in winter: rounded snow-covered summits and long soft ridges, "
               "dark conifer forests covering most of the lower slopes, open snowy alpine meadows, tiny distant farm "
               "hamlets with snowy roofs on the lowest slopes, hazy blue ranges far behind",
    "dolomites": "pale limestone mountains like the Dolomites in winter: tall vertical rock towers, spires and "
                 "battlements, sheer pale grey and ochre cliffs, snow on every ledge and in the gullies, wide snowy "
                 "scree slopes below them, dark conifer forests at their feet",
    "valley": "a broad Alpine valley in winter: snow-capped mountains rising on both sides and far behind, forested "
              "slopes, small distant villages with church towers and chalets with snowy roofs on the lowest slopes, "
              "a frozen river winding through snowy fields",
    "nordic": "low rolling hills of a northern winter landscape: endless dark spruce forests frosted with snow, "
              "rounded white hilltops and fells, small frozen lakes between the hills, pale bluish distant fells",
}
PANO_SIZE = ( 2304, 576 )
PANO_SEEDS = ( 11, 23, 37 )

FLAT = ( "flat even diffuse lighting, no shadows, no perspective, seamless tileable texture, highly detailed, "
         "photographic, no objects, no text, no logos" )
TILES = {
    "snow": "Top-down orthographic close-up of a fresh fine-grained natural snow surface: tiny glittering ice crystals, "
            "soft shallow wind ripples and small dimples, pure white with faint cool blue-grey shading, " + FLAT,
    "groomed": "Top-down orthographic view of a freshly groomed ski piste: fine straight parallel corduroy ridges and "
               "grooves running vertically through the whole frame, compacted white snow with tiny crystals, no ski "
               "tracks, " + FLAT,
    "ice": "Top-down orthographic view of the smooth ice of a skating rink covered with countless fine white "
           "scratches and long curved skate blade marks crossing each other, frosty scuffs, pale bluish white, no "
           "markings, no reflections, " + FLAT,
    "wood": "Orthographic front view of weathered spruce wood planks standing vertically side by side, visible grain, "
            "knots, narrow dark gaps between the boards, warm mid brown, " + FLAT,
    "rock": "Orthographic front view of a rough grey granite rock face, cracks and fissures, fine crystalline grain, "
            "small lichen spots, " + FLAT,
    "metal": "Orthographic front view of a sheet of painted steel: neutral light grey paint with fine scratches, small "
             "chips showing darker metal, light scuffs and faint brush marks, " + FLAT,
    "concrete": "Orthographic front view of a weathered concrete wall: fine pores and small pits, faint horizontal "
                "formwork lines, subtle water stains, neutral grey, " + FLAT,
}
TILE_SEED = 5


def tasks():
    """Every painting: name, prompt, size, seed."""
    out = []
    for name, what in PANORAMAS.items():
        for k, seed in enumerate( PANO_SEEDS ):
            out.append( ( "pano_%s_%s" % ( name, "abc"[k] ), PANO.format( what=what ), PANO_SIZE, seed ) )
    for name, prompt in TILES.items():
        out.append( ( "tile_" + name, prompt, ( 1024, 1024 ), TILE_SEED ) )
    return out


def gpu_quiet():
    """No flag, no pause, enough memory free."""
    if os.path.exists( os.path.join( GAMES, "GPU_BELEGT.txt" ) ) or os.path.exists( os.path.join( GAMES, "GPU_PAUSE.txt" ) ):
        return False
    try:
        free = int( subprocess.run( ["nvidia-smi", "--query-gpu=memory.free", "--format=csv,noheader,nounits"],
                                    capture_output=True, text=True ).stdout.split()[0] )
    except Exception:  # noqa: BLE001  (no answer: not quiet)
        return False
    return free >= NEED_MB


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument( "--force", nargs="*", default=[] )
    ap.add_argument( "--dry", action="store_true", help="only write the task list" )
    args = ap.parse_args()
    os.makedirs( RAW, exist_ok=True )
    for name in args.force:
        path = os.path.join( RAW, name + ".jpg" )
        if os.path.exists( path ):
            os.remove( path )
    todo = [{ "prompt": p, "out": os.path.join( RAW, n + ".jpg" ).replace( "\\", "/" ), "width": s[0],
              "height": s[1], "seed": seed } for n, p, s, seed in tasks() if not os.path.exists( os.path.join( RAW, n + ".jpg" ) )]
    if not todo:
        print( "nothing to paint" )
        return 0
    spec = os.path.join( RAW, "tasks.json" )
    with open( spec, "w", encoding="utf-8" ) as f:
        json.dump( todo, f, indent=1 )
    print( "%d paintings to make" % len( todo ), flush=True )
    if args.dry:
        return 0
    sys.path.insert( 0, GAMES )
    import gpu_card
    while True:
        start = None
        while start is None or time.time() - start < QUIET_S:
            if gpu_quiet():
                start = start or time.time()
            else:
                start = None
            time.sleep( 3 )
        try:
            card = gpu_card.acquire( "Cold Gold tex-world (FLUX: Bergpanoramen, Detailtexturen)", timeout=60 )
        except TimeoutError:
            continue
        try:
            if not gpu_quiet_memory():
                print( time.strftime( "%H:%M:%S" ), "memory taken meanwhile, waiting again", flush=True )
                continue
            print( time.strftime( "%H:%M:%S" ), "GPU held, painting", flush=True )
            linux = "/mnt/" + spec[0].lower() + spec[2:].replace( "\\", "/" )
            cmd = "cd /tmp && ~/miniconda3/envs/flux/bin/python %s %s" % ( FLUX, linux )
            r = subprocess.run( ["wsl.exe", "-d", "Ubuntu-22.04", "--", "bash", "-c", cmd], creationflags=0x00004000 )
            print( time.strftime( "%H:%M:%S" ), "exit", r.returncode, flush=True )
        finally:
            card.release()
        break
    missing = [t["out"] for t in todo if not os.path.exists( t["out"] )]
    print( "missing:", missing if missing else "none", flush=True )
    return 0 if not missing else 1


def gpu_quiet_memory():
    """Enough memory free (the card is ours already)."""
    try:
        free = int( subprocess.run( ["nvidia-smi", "--query-gpu=memory.free", "--format=csv,noheader,nounits"],
                                    capture_output=True, text=True ).stdout.split()[0] )
    except Exception:  # noqa: BLE001
        return False
    return free >= NEED_MB


if __name__ == "__main__":
    sys.exit( main() )
