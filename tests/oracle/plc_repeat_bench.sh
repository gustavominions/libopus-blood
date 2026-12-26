#!/bin/sh
set -eu
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
build() {
    mkdir "$tmp/$2"
    cp "$1/package.blood" "$tmp/$2/"
    cp -R "$1/src" "$tmp/$2/"
    cp "$test_dir/plc_repeat_bench.blood.in" "$tmp/$2/main.blood"
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2.bin")
}
build "$root" port
python3 - "$tmp" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

root = sys.argv[1]
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
impls = ["scalar", "simd"]
for pitch,n in (("17","120"),("120","960"),("240","960"),("480","1920"),("960","2160")):
    times = {name: [] for name in impls}
    hashes = set()
    for r in range(repeats):
        for name in (impls if r % 2 == 0 else impls[::-1]):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            hashes.add(subprocess.check_output([f"{root}/port.bin", pitch, n, name], text=True).strip())
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[name].append(1000 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime))
    if len(hashes) != 1: raise SystemExit(f"checksum mismatch: {pitch} {n}")
    med = [statistics.median(times[name]) for name in impls]
    print(f"{pitch}/{n}: scalar {med[0]:.2f} ms, simd {med[1]:.2f} ms, {med[0]/med[1]:.2f}x, exact")
PY
