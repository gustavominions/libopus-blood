#!/bin/sh
set -eu

model=$(realpath "${1:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

python3 "$root/tools/pack_models.py" "$model" "$tmp/lace.bin" --model lace
python3 "$root/tools/pack_models.py" "$model" "$tmp/nolace.bin" --model nolace
python3 "$root/tools/pack_models.py" "$model" "$tmp/dred.bin" --model pitchdnn --model dred_rdovae_enc
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/parallel_models.blood.in" "$tmp/main.blood"
cd "$tmp"
BLOOD_THREADS=${BLOOD_THREADS:-4} blood run --release opus.main
