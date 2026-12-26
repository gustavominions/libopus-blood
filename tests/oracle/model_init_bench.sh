#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
python3 "$root/tools/pack_models.py" "$model" "$tmp/weights.bin"
cc -O3 -march=native -DOPUS_BUILD -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/dnn" "$test_dir/model_lookup_bench.c" -o "$tmp/native"
build() {
    source=$1
    name=$2
    mkdir "$tmp/$name"
    cp "$source/package.blood" "$tmp/$name/"
    cp -R "$source/src" "$tmp/$name/"
    cp "$test_dir/model_init_bench.blood.in" "$tmp/$name/main.blood"
    (cd "$tmp/$name"; blood build opus.main --release -o "$tmp/$name.bin")
}
build "$root" port
if [ "$#" = 3 ]; then build "$(cd "$3" && pwd)" baseline; fi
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
impls = ["port.bin"]
if os.path.exists(f"{p}/baseline.bin"):
    impls.insert(0, "baseline.bin")
for mode in ("parse", "find", "load", "load-run"):
    cases = impls + ["native"] if mode == "find" else impls
    times = {k: [] for k in cases}
    hashes = set()
    for r in range(repeats):
        for k in (cases if r % 2 == 0 else cases[::-1]):
            a = resource.getrusage(resource.RUSAGE_CHILDREN)
            args = [] if k == "native" else [mode]
            hashes.add(subprocess.check_output(prefix+[f"{p}/{k}", f"{p}/weights.bin", *args]))
            b = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[k].append(1000*(b.ru_utime+b.ru_stime-a.ru_utime-a.ru_stime))
    if len(hashes) != 1:
        raise SystemExit("checksum mismatch")
    print(mode, {k: round(statistics.median(v), 2) for k, v in times.items()}, hashes.pop().decode().strip(), flush=True)
PY
