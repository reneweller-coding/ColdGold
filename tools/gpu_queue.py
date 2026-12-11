"""Runs GPU jobs when the GPU is free (one GPU user at a time across all sessions on this PC): waits until no
G:/Tools/Games/GPU_BELEGT.txt and no GPU_PAUSE.txt exist, no ColdGold.exe runs and nvidia-smi reports at least
24000 MB free, all of it for a whole minute; then takes the card (G:/Tools/Games/gpu_card.py: the flag made
atomically, a heartbeat, removed afterwards only if it is still ours), runs the commands one after the other below
normal priority and gives the card back. Taken from Grave Prix's tools/gpu_queue.py.

    python tools/gpu_queue.py <command> [args...] [";;" <command> [args...] ...]

The commands run in this order; one that fails stops the rest (its return code is this script's).
"""
import os
import subprocess
import sys
import time

GAMES_DIR = r"G:\Tools\Games"
FLAG = os.path.join(GAMES_DIR, "GPU_BELEGT.txt")
PAUSE = os.path.join(GAMES_DIR, "GPU_PAUSE.txt")
GAMES = ("coldgold.exe",)
FREE_MB = 24000
QUIET = 60.0
NO_WINDOW = 0x08000000 if os.name == "nt" else 0


def free_mb():
    """The GPU's free memory (MB; 0 when nvidia-smi does not answer)."""
    try:
        out = subprocess.run(["nvidia-smi", "--query-gpu=memory.free", "--format=csv,noheader,nounits"],
                             capture_output=True, text=True, timeout=30, creationflags=NO_WINDOW).stdout
        return int(out.split()[0])
    except (OSError, ValueError, IndexError, subprocess.SubprocessError):
        return 0


def games_running():
    out = subprocess.run(["tasklist"], capture_output=True, text=True, errors="replace",
                         creationflags=NO_WINDOW).stdout.lower()
    return any(g in out for g in GAMES)


def wait_quiet():
    """Returns once the GPU has been quiet for QUIET seconds."""
    quiet_since, said = None, 0.0
    while True:
        busy = os.path.exists(FLAG) or os.path.exists(PAUSE) or games_running() or free_mb() < FREE_MB
        now = time.time()
        if busy:
            quiet_since = None
            if now - said > 600:
                print("%s waiting for the GPU" % time.strftime("%H:%M"), flush=True)
                said = now
        elif quiet_since is None:
            quiet_since = now
        elif now - quiet_since >= QUIET:
            return
        time.sleep(10)


def main():
    args = sys.argv[1:]
    cmds, cur = [], []
    for a in args:
        if a == ";;":
            cmds.append(cur)
            cur = []
        else:
            cur.append(a)
    if cur:
        cmds.append(cur)
    if not cmds:
        sys.exit(__doc__)
    sys.path.insert(0, GAMES_DIR)
    import gpu_card
    while True:
        wait_quiet()
        label = "Cold Gold [audio]: %s" % " / ".join(os.path.basename(c[1] if len(c) > 1 else c[0]) for c in cmds)
        try:
            card = gpu_card.acquire(label, timeout=5, quiet=True)
        except TimeoutError:
            continue   # someone else was quicker: wait for the next quiet minute
        if free_mb() < FREE_MB:
            gpu_card.release(card)   # the memory went in the meantime (someone without the card)
            continue
        break
    print("%s GPU free, starting" % time.strftime("%H:%M"), flush=True)
    code = 0
    try:
        for cmd in cmds:
            gpu_card.wait_while_paused()
            flags = 0x08004000 if os.name == "nt" else 0   # BELOW_NORMAL_PRIORITY_CLASS | CREATE_NO_WINDOW
            p = subprocess.Popen(cmd, creationflags=flags)
            card.add_child_pid(p.pid)
            code = p.wait()
            print("%s done (%d): %s" % (time.strftime("%H:%M"), code, " ".join(cmd[:3])), flush=True)
            if code:
                break
    finally:
        gpu_card.release(card)
    sys.exit(code)


if __name__ == "__main__":
    main()
