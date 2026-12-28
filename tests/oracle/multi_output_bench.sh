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
    cp "$test_dir/multi_output_bench.blood.in" "$tmp/$2/main.blood"
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2.bin")
}
build "$root" port
if [ "$#" = 1 ]; then build "$(cd "$1" && pwd)" baseline; fi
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
impls = ["baseline", "port"] if os.path.exists(f"{root}/baseline.bin") else ["port"]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
cases = [(ch,"960",fmt,"wide") for ch in ("4","6","8","36","169") for fmt in ("16","24","float")]
cases += [(ch,"120",fmt,"mixed") for ch in ("8","36","169") for fmt in ("16","24","float")]
for ch, n, fmt, precision in cases:
    times = {name: [] for name in impls}
    hashes = set()
    for r in range(repeats):
        for name in (impls if r % 2 == 0 else impls[::-1]):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            hashes.add(subprocess.check_output(prefix + [f"{root}/{name}.bin",ch,n,fmt,precision], text=True).strip())
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[name].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
    if len(hashes) != 1:
        raise SystemExit(f"checksum mismatch: {ch} {n} {fmt} {precision}")
    med = [statistics.median(times[name]) for name in impls]
    ratio = f", {med[0]/med[1]:.2f}x" if len(med) == 2 else ""
    print(f"{ch} {n} {fmt} {precision}: " + ", ".join(f"{name} {value:.2f} ms" for name, value in zip(impls, med)) + ratio + ", exact",flush=True)
PY
