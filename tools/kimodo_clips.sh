#!/usr/bin/env bash
# Cold Gold's Kimodo clips (tools/kimodo_prompts.json) into G:\Tools\Motion\generated\coldgold, in WSL.
# Always through the GPU card, with no game running meanwhile (Kimodo takes about 17 GB of the card):
#   python G:\Tools\Games\gpu_card.py run --label "Kimodo: Cold Gold" -- wsl -e bash -c 'bash /mnt/g/.../tools/kimodo_clips.sh'
# Extra arguments go to kimodo_batch.py (--only name,name).
set -e
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source ~/kimodo-venv/bin/activate
M=/mnt/g/Tools/Motion
export HF_HOME=$M/models/hf HF_HUB_OFFLINE=1 TEXT_ENCODERS_DIR=$M/models/text_encoders
mkdir -p $M/generated/coldgold
# From the text encoders' folder, so the adapters' base "meta-llama/Meta-Llama-3-8B-Instruct" is found there.
cd $M/models/text_encoders
nvidia-smi --query-gpu=memory.used --format=csv,noheader
python "$here/kimodo_batch.py" "$here/kimodo_prompts.json" $M/generated/coldgold "$@"
