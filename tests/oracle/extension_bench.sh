#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cc -O3 -march=native -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" "$test_dir/extension_bench.c" "$opus/src/extensions.c" -o "$tmp/native"
build() {
    source=$1
    name=$2
    mkdir "$tmp/$name"
    cp "$source/package.blood" "$tmp/$name/"
    cp -R "$source/src" "$tmp/$name/"
    cp "$test_dir/extension_bench.blood.in" "$tmp/$name/main.blood"
    (cd "$tmp/$name"; blood build opus.main --release -o "$tmp/$name.bin")
}
build "$root" port
if [ "$#" = 2 ]; then build "$(cd "$2" && pwd)" baseline; fi
python3 - "$tmp" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

p = sys.argv[1]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
impls = ["native", "port.bin"]
if os.path.exists(f"{p}/baseline.bin"):
    impls.insert(0, "baseline.bin")
for i, name in enumerate(["single", "repeated", "padded", "parse padded"]):
    times = {k: [] for k in impls}
    hashes = set()
    for r in range(repeats):
        for k in (impls if r % 2 == 0 else impls[::-1]):
            a = resource.getrusage(resource.RUSAGE_CHILDREN)
            hashes.add(subprocess.check_output(prefix+[f"{p}/{k}", str(i)]))
            b = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[k].append(1000*(b.ru_utime+b.ru_stime-a.ru_utime-a.ru_stime))
    if len(hashes) != 1:
        raise SystemExit("checksum mismatch")
    print(name, {k: round(statistics.median(v), 2) for k, v in times.items()}, hashes.pop().decode().strip(), flush=True)
PY
