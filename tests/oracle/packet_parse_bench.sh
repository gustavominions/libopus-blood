#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/blood"
cc -O3 -march=native -ffunction-sections -fdata-sections -DOPUS_BUILD -DUSE_ALLOCA \
    -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" \
    -c "$opus/src/opus.c" -o "$tmp/opus.o"
cc -O3 -march=native -DOPUS_BUILD -DUSE_ALLOCA \
    -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" \
    -Wl,--gc-sections "$test_dir/packet_parse_bench.c" "$tmp/opus.o" -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/packet_parse_bench.blood.in" "$tmp/blood/main.blood"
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
cases = [(0,1048576),(32,1048576),(254,1048576),(1024,524288),(4096,262144),
         (8192,262144),(16384,262144),(65535,131072),(262144,32768),(1048576,8192)]
print("padding packets native_cpu_ms blood_cpu_ms blood/native checksum", flush=True)
for pad, cycles in cases:
    samples = {"native": [], "port": []}
    hashes = {}
    for i in range(repeats):
        for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            out = subprocess.check_output(prefix + [f"{root}/{impl}",str(pad),str(cycles)],text=True).strip()
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            if impl in hashes and hashes[impl] != out:
                raise SystemExit("unstable checksum")
            hashes[impl] = out
            samples[impl].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
    if hashes["native"] != hashes["port"]:
        raise SystemExit("checksum mismatch")
    native, port = (statistics.median(samples[k]) for k in ("native","port"))
    print(f"{pad} {cycles} {native:.3f} {port:.3f} {port/native:.3f} {hashes['port']}",flush=True)
PY
