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
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_QEXT ENABLE_RES24' libopus.a
fixture=init_bench
if [ "${FIRST_FRAME:-0}" = 1 ]; then fixture=init_frame_bench; fi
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
first = os.environ.get("FIRST_FRAME") == "1"
print("rate mode" + (" frame" if first else "") + " constructors native_cpu_ms blood_cpu_ms blood/native blood_allocations", flush=True)
cases = [(r, m, f) for r in ("48", "96") for m in ("enc", "dec") for f in (("2.5", "20") if first else ("-",))]
for rate, mode, frame in cases:
    samples = {"native": [], "port": []}
    checksums = {}
    allocations = set()
    for i in range(repeats):
        for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            out = subprocess.check_output(prefix + [f"{root}/{impl}", rate, mode] + ([frame] if first else []), text=True).split()
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            elapsed = after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime
            samples[impl].append(1000 * elapsed)
            if impl in checksums and out[0] != checksums[impl]:
                raise SystemExit("unstable checksum")
            checksums[impl] = out[0]
            if impl == "port":
                allocations.add(int(out[1]))
    if checksums["native"] != checksums["port"] or len(allocations) != 1:
        raise SystemExit("checksum or allocation mismatch")
    native, port = (statistics.median(samples[k]) for k in ("native", "port"))
    count = (4096 if frame == "2.5" else 1024) if first else 65536
    label = f"{rate}k {mode}" + (f" {frame}" if first else "")
    print(f"{label} {count} {native:.2f} {port:.2f} {port/native:.3f} {allocations.pop()}", flush=True)
PY
