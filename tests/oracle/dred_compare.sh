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
cc -O2 -ffp-contract=off -I"$opus/celt" "$opus/dnn/dred_compare.c" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/dred_compare.blood" "$root/tools/compare_fft.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.dred_compare.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import os
import pathlib
import random
import resource
import statistics
import struct
import subprocess
import sys

p = pathlib.Path(sys.argv[1])
rng = random.Random(1138)
a = p/"ref.raw"
b = p/"test.raw"
count = 0

def call(args):
    global count
    x = subprocess.run([p/"oracle", *args, a, b], capture_output=True)
    y = subprocess.run([p/"port", *args, a, b], capture_output=True)
    assert (x.returncode, x.stderr) == (y.returncode, y.stderr), (args, x.stderr, y.stderr)
    count += 1

def dump(path, samples, fmt):
    if fmt == "-s16":
        path.write_bytes(struct.pack("<"+"h"*len(samples), *(max(-32768,min(32767,int(v))) for v in samples)))
    elif fmt == "-s24":
        path.write_bytes(b"".join(max(-8388608,min(8388607,int(v*256))).to_bytes(3,"little",signed=True) for v in samples))
    else:
        path.write_bytes(struct.pack("<"+"f"*len(samples), *(v/32768 for v in samples)))

for size in (800, 1600, 16000):
    for shape in ("noise", "periodic", "silent", "mixed"):
        x = [rng.randrange(-10000,10000) if shape == "noise" else 0 if shape == "silent"
             else (i%97-48)*200+(rng.randrange(-2000,2000) if shape == "mixed" else 0)
             for i in range(size)]
        for kind in ("same", "gain", "noise", "shift"):
            y = x if kind == "same" else [v*.7 for v in x] if kind == "gain" else [v+rng.randrange(-800,800) for v in x] if kind == "noise" else [0]*160+x
            for fmt in ("-s16", "-s24", "-f32"):
                dump(a,x,fmt)
                dump(b,y,fmt)
                args = ["-audio", fmt] + (["-skip","160"] if kind == "shift" else [])
                call(args)
                if fmt == "-s16" and size == 1600:
                    call(args+["-thresholds","100","100","1"])
                    call(args+["-thresholds","0","0","0"])
for length in (1,3,100):
    x = [rng.uniform(-3,3) for _ in range(length*20)]
    y = [v+rng.uniform(-.1,.1) for v in x]
    a.write_bytes(struct.pack("<"+"f"*len(x), *x))
    b.write_bytes(struct.pack("<"+"f"*len(y), *y))
    for args in (["-features"], ["-features","-thresholds","5","5","5"], ["-features","-thresholds","0.01","0.01","0.01"]):
        call(args)

a.write_bytes(bytes(80))
b.write_bytes(bytes(79))
call(["-features"])
a.write_bytes(bytes(800))
b.write_bytes(bytes(800))
call(["-audio"])
b.write_bytes(bytes(600))
call(["-audio"])
print(count, "dred compare metric reports and exit codes exact")

if os.environ.get("BENCH") == "1":
    length = 16000*30
    x = [(i%97-48)*200+rng.randrange(-900,900) for i in range(length)]
    y = [v+rng.randrange(-600,600) for v in x]
    dump(a,x,"-s16");dump(b,y,"-s16")
    times = {s: [] for s in ("oracle","port")}
    reports = set()
    for i in range(5):
        for s in (list(times) if i%2 == 0 else list(times)[::-1]):
            before = resource.getrusage(resource.RUSAGE_CHILDREN)
            result = subprocess.run([p/s,"-audio",a,b],capture_output=True,check=True)
            after = resource.getrusage(resource.RUSAGE_CHILDREN)
            times[s].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
            reports.add(result.stderr)
    assert len(reports) == 1
    print("30 second audio comparison, cpu ms", {s: round(statistics.median(v),2) for s,v in times.items()})
PY
