#!/usr/bin/env python3
"""
kimodo_batch.py - many Kimodo text-to-motion clips with one model load (runs in WSL, ~/kimodo-venv).

    python kimodo_batch.py PROMPTS.json OUTDIR [--only name,name] [--steps 100]

PROMPTS.json is a list of jobs:
    {"name": "arms_up", "texts": ["A person ..."], "durations": [4.5], "samples": 3, "seed": 11}
Several texts in one job are generated one after the other and stitched (Kimodo's multi-prompt).
Each job writes OUTDIR/<name>/<name>_00.bvh ... (SOMA skeleton, the standard T-pose as rest pose, 30 fps) and
OUTDIR/<name>/prompt.json with what made it. Jobs whose folder already holds every BVH are skipped.

Start it through the GPU card (one GPU job on the machine; Kimodo needs about 17 GB):
    python G:\\Tools\\Games\\gpu_card.py run --label "Kimodo: Cold Gold" -- wsl -e bash -c 'bash .../kimodo_clips.sh'
"""

import argparse
import json
import os
import sys
import time

import torch

from kimodo import load_model
from kimodo.exports.bvh import save_motion_bvh
from kimodo.skeleton import SOMASkeleton30, global_rots_to_local_rots
from kimodo.tools import seed_everything


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prompts")
    ap.add_argument("outdir")
    ap.add_argument("--only", default="")
    ap.add_argument("--model", default="Kimodo-SOMA-RP-v1.2")
    ap.add_argument("--steps", type=int, default=100)
    args = ap.parse_args()

    jobs = json.load(open(args.prompts, encoding="utf-8"))
    only = {n for n in args.only.split(",") if n}
    if only:
        jobs = [j for j in jobs if j["name"] in only]

    def done(job):
        d = os.path.join(args.outdir, job["name"])
        return all(os.path.exists(os.path.join(d, f"{job['name']}_{i:02d}.bvh")) for i in range(job.get("samples", 1)))

    jobs = [j for j in jobs if not done(j)]
    if not jobs:
        print("nothing to do")
        return
    device = "cuda:0" if torch.cuda.is_available() else "cpu"
    t0 = time.time()
    model, resolved = load_model(args.model, device=device, default_family="Kimodo", return_resolved_name=True)
    print(f"model {resolved} on {device} in {time.time() - t0:.0f} s, fps {model.fps}", flush=True)
    skeleton = model.skeleton
    if isinstance(skeleton, SOMASkeleton30):
        skeleton = skeleton.somaskel77.to(device)

    for job in jobs:
        t1 = time.time()
        name, texts = job["name"], job["texts"]
        durations = job.get("durations", [4.0] * len(texts))
        frames = [int(round(d * model.fps)) for d in durations]
        samples = job.get("samples", 1)
        seed_everything(job.get("seed", 1))
        # Always lists: a lone string with multi_prompt would be taken once per sample and chained into one motion.
        out = model(
            list(texts),
            list(frames),
            constraint_lst=[],
            num_denoising_steps=args.steps,
            num_samples=samples,
            multi_prompt=True,
            num_transition_frames=5,
            post_processing=True,
            return_numpy=True,
        )
        d = os.path.join(args.outdir, name)
        os.makedirs(d, exist_ok=True)
        n = int(out["posed_joints"].shape[0])
        for i in range(n):
            joints_pos = torch.from_numpy(out["posed_joints"][i]).to(device)
            joints_rot = torch.from_numpy(out["global_rot_mats"][i]).to(device)
            local = global_rots_to_local_rots(joints_rot, skeleton)
            save_motion_bvh(os.path.join(d, f"{name}_{i:02d}.bvh"), local, joints_pos[:, skeleton.root_idx, :],
                            skeleton=skeleton, fps=model.fps, standard_tpose=True)
        meta = dict(job, model=resolved, fps=model.fps, steps=args.steps, generated=time.strftime("%Y-%m-%d %H:%M"))
        json.dump(meta, open(os.path.join(d, "prompt.json"), "w", encoding="utf-8"), indent=1)
        print(f"{name}: {n} samples, {sum(frames)} frames, {time.time() - t1:.0f} s", flush=True)
    print(f"all done in {time.time() - t0:.0f} s")


if __name__ == "__main__":
    sys.exit(main())
