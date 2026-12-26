#!/bin/sh
set -eu

test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
kernel=${KERNEL:-queue}
case "$kernel" in queue|prepare) ;; *) exit 1 ;; esac
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
build() {
    source=$1
    name=$2
    mkdir "$tmp/$name"
    cp "$source/package.blood" "$tmp/$name/"
    cp -R "$source/src" "$tmp/$name/"
    cp "$test_dir/dred_${kernel}_bench.blood.in" "$tmp/$name/main.blood"
    (cd "$tmp/$name"; blood build opus.main --release -o "$tmp/$name.bin")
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
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
impls = ["baseline", "port"] if os.path.exists(f"{root}/baseline.bin") else ["port"]
times = {impl: [] for impl in impls}
hashes = set()
for i in range(repeats):
    for impl in (impls if i % 2 == 0 else impls[::-1]):
        before = resource.getrusage(resource.RUSAGE_CHILDREN)
        hashes.add(subprocess.check_output(prefix + [f"{root}/{impl}.bin"], text=True).strip())
        after = resource.getrusage(resource.RUSAGE_CHILDREN)
        times[impl].append(1000 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime))
if len(hashes) != 1:
    raise SystemExit("checksum mismatch")
print(f"dred {os.environ.get('KERNEL', 'queue')}, cpu ms")
for impl in impls:
    print(f"{impl}: {statistics.median(times[impl]):.2f}")
if len(impls) == 2:
    print(f"{statistics.median(times['baseline'])/statistics.median(times['port']):.2f}x, exact")
PY
