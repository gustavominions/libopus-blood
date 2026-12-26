#!/bin/sh
set -eu
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/recovery_bench.blood.in" "$tmp/main.blood"
(cd "$tmp"; blood build opus.main --release -o "$tmp/port")
BLOOD_THREADS=${BLOOD_THREADS:-4} python3 - "$tmp/port" <<'PY'
import os
import resource
import statistics
import subprocess
import sys
import time

binary = sys.argv[1]
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
print(f"workers: {os.environ['BLOOD_THREADS']}")
print("mode recovery serial_ms parallel_ms speedup serial_cpu_ms parallel_cpu_ms checksum")
for profile in ("medium", "large"):
    for action in ("loss", "fec"):
        times = {"serial": [], "parallel": []}
        cpu_times = {"serial": [], "parallel": []}
        digests = {}
        for i in range(repeats):
            modes = ("serial", "parallel") if i % 2 == 0 else ("parallel", "serial")
            for mode in modes:
                usage = resource.getrusage(resource.RUSAGE_CHILDREN)
                before = usage.ru_utime + usage.ru_stime
                start = time.perf_counter()
                digest = subprocess.check_output(prefix + [binary, profile, action, mode], text=True).strip()
                times[mode].append((time.perf_counter() - start) * 1000)
                usage = resource.getrusage(resource.RUSAGE_CHILDREN)
                cpu_times[mode].append((usage.ru_utime + usage.ru_stime - before) * 1000)
                if mode in digests and digest != digests[mode]:
                    raise SystemExit("unstable checksum")
                digests[mode] = digest
        if digests["serial"] != digests["parallel"]:
            raise SystemExit("checksum mismatch")
        serial, parallel = (statistics.median(times[k]) for k in ("serial", "parallel"))
        scpu, pcpu = (statistics.median(cpu_times[k]) for k in ("serial", "parallel"))
        print(f"{profile} {action} {serial:.2f} {parallel:.2f} {serial/parallel:.3f} {scpu:.2f} {pcpu:.2f} exact", flush=True)
PY
