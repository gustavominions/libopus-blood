#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$tmp/opus/include" "$test_dir/codec_bench.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/codec_bench.blood.in" "$tmp/blood/main.blood"
(cd "$tmp/blood"; blood build opus.main --release -o "$tmp/port")
python3 - "$tmp" <<'PY'
import os
import statistics
import subprocess
import sys
import time

root = sys.argv[1]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")

print("mode action frames native_ms blood_ms blood/native", flush=True)
for profile in ("silk", "hybrid", "celt"):
    for action in ("encode", "decode"):
        values = {"native": [], "port": []}
        digest = {}
        for i in range(repeats):
            for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
                start = time.perf_counter()
                out = subprocess.check_output(prefix + [f"{root}/{impl}", profile, action], text=True).strip()
                values[impl].append((time.perf_counter() - start) * 1000)
                if impl in digest and digest[impl] != out:
                    raise SystemExit("unstable checksum")
                digest[impl] = out
        if digest["native"] != digest["port"]:
            raise SystemExit(f"checksum mismatch: {profile} {action}")
        modes = tuple(map(int, digest["port"].split()[1:]))
        if modes != {"silk": (64, 0, 0), "hybrid": (0, 64, 0), "celt": (0, 0, 64)}[profile]:
            raise SystemExit("unexpected codec mode")
        native, port = (statistics.median(values[k]) for k in ("native", "port"))
        frames = 2048 if action == "encode" else 16384
        print(f"{profile} {action} {frames} {native:.2f} {port:.2f} {port/native:.3f}", flush=True)
PY
