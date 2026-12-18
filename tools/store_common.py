"""Cold Gold: what store_shots.py and trailer.py share, the hidden game run with its own settings folder.

Every run opens its window invisibly (the game does so whenever --screenshot or --quit-after is given), writes into a
settings folder of its own (so your records and settings stay untouched) and ends by itself.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_EXE = ROOT / "build" / "msvc" / "Release" / "ColdGold.exe"


def find_exe(path):
    """The game's executable: the given one, else the Windows build, else the Linux one in bin/."""
    for p in ([Path(path)] if path else []) + [DEFAULT_EXE, ROOT / "bin" / "linux" / "ColdGold", ROOT / "bin" / "msvc" / "ColdGold.exe"]:
        if p.exists():
            return p.resolve()
    sys.exit("ColdGold executable not found (build it first, or pass --exe)")


def data_folder(name="coldgold-store-appdata"):
    """A settings folder of its own; returns (environment for the game, the game's data directory)."""
    base = Path(tempfile.gettempdir()) / name
    data = base / "ColdGold"
    data.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, APPDATA=str(base), XDG_DATA_HOME=str(base), XDG_CONFIG_HOME=str(base))
    return env, data


def run_game(exe, args, env, timeout=600, log=None):
    """One hidden run of the game; returns the exit code (-1 on a timeout)."""
    cmd = [str(exe), "--mute", *[str(a) for a in args]]
    out = open(log, "w", encoding="utf-8") if log else subprocess.DEVNULL
    try:
        return subprocess.run(cmd, env=env, stdout=out, stderr=subprocess.STDOUT, timeout=timeout).returncode
    except subprocess.TimeoutExpired:
        return -1
    finally:
        if log:
            out.close()


def clear_dir(path):
    """Empties a folder (creates it when it is missing)."""
    if path.exists():
        shutil.rmtree(path)
    path.mkdir(parents=True, exist_ok=True)
