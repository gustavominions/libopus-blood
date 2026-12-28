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
flags="-O3 -march=native -ffp-contract=off"
sed -i "s/CFLAGS  += -O2 -g/CFLAGS  += $flags -g/" "$tmp/opus/Makefile.unix"
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc $flags -I"$tmp/opus/include" -I"$tmp/opus/src" -I"$tmp/opus/celt" -I"$tmp/opus/silk" "$test_dir/pad_bench.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/pad_bench.blood.in" "$tmp/blood/main.blood"
(cd "$tmp/blood"; blood build opus.main --release -o "$tmp/port")
python3 - "$tmp" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

root = sys.argv[1]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "7"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
cases = [(32,32,1,1,"cbr"),(256,256,1,1,"cbr"),(200,128,3,1,"vbr"),
         (100,2048,48,1,"cbr"),(80,32,1,8,"cbr"),(80,32,1,32,"cbr"),
         (80,32,1,64,"cbr"),(80,32,1,169,"cbr"),(32,64,3,169,"vbr"),
         (64,4096,1,1,"cbr"),(64,16384,1,1,"cbr"),(64,65535,1,1,"cbr"),
         (64,262144,1,1,"cbr")]
print("payload padding frames streams mode native_cpu_ms blood_cpu_ms blood/native allocations",flush=True)
for args in cases:
    samples = {"native": [], "port": []}
    results = {}
    for i in range(repeats):
        for impl in (("native","port") if i % 2 == 0 else ("port","native")):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            out = subprocess.check_output(prefix + [f"{root}/{impl}",*map(str,args)],text=True).split()
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            if impl in results and results[impl] != out:
                raise SystemExit("unstable result")
            results[impl] = out
            samples[impl].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
    if results["native"][0] != results["port"][0]:
        raise SystemExit("checksum mismatch")
    native, port = (statistics.median(samples[k]) for k in ("native","port"))
    print(*args,f"{native:.3f} {port:.3f} {port/native:.3f} {results['port'][1]}",flush=True)
PY
