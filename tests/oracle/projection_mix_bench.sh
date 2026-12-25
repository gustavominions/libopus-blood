#!/bin/sh
set -eu

test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/projection_mix_bench.blood.in" "$tmp/main.blood"
(cd "$tmp"; blood build opus.main --release -o "$tmp/mix")
python3 - "$tmp/mix" <<'PY'
import os
import statistics
import subprocess
import sys
import time

cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")

values = {"scalar": [], "tile": []}
digest = set()
for i in range(repeats):
    for mode in (("scalar", "tile") if i % 2 == 0 else ("tile", "scalar")):
        start = time.perf_counter()
        out = subprocess.check_output(prefix + [sys.argv[1], mode], text=True).strip()
        values[mode].append((time.perf_counter() - start) * 1000)
        digest.add(out)
if len(digest) != 1:
    raise SystemExit("checksum mismatch")
scalar, tile = (statistics.median(values[k]) for k in ("scalar", "tile"))
print(f"169 channels, 64 x 960 samples: {scalar:.2f}ms scalar, {tile:.2f}ms tile, {scalar/tile:.2f}x, exact")
PY
