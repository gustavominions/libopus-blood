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
fixture=repacketizer_bench
if [ "${UNPAD:-0}" = 1 ]; then fixture=unpad_bench; fi
cc $flags -I"$tmp/opus/include" "$test_dir/$fixture.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/$fixture.blood.in" "$tmp/blood/main.blood"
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
unpad = os.environ.get("UNPAD") == "1"
label = "native_copy_cpu_ms" if unpad else "native_cpu_ms"
print(f"case {label} blood_cpu_ms blood/native blood_allocations", flush=True)
for scenario in (("single", "multi", "vbr", "huge") if unpad else ("mono", "small", "vbr", "large")):
    times = {"native": [], "port": []}
    hashes = set()
    allocations = set()
    for i in range(repeats):
        for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            values = subprocess.check_output(prefix + [f"{root}/{impl}", scenario], text=True).split()
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[impl].append(1000 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime))
            hashes.add(values[0])
            if impl == "port":
                allocations.add(int(values[1]))
    if len(hashes) != 1 or len(allocations) != 1:
        raise SystemExit("checksum or allocation mismatch")
    native, port = (statistics.median(times[k]) for k in ("native", "port"))
    allocs = allocations.pop()
    if allocs != 0:
        raise SystemExit("allocation after warmup")
    print(f"{scenario} {native:.2f} {port:.2f} {port/native:.3f} {allocs}", flush=True)
PY
