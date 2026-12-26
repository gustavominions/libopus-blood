#!/bin/sh
set -eu
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/silk_excitation_bench.blood.in" "$tmp/main.blood"
(cd "$tmp"; blood build opus.main --release -o "$tmp/bench")
python3 - "$tmp/bench" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

exe=sys.argv[1]
repeats=int(os.environ.get("REPEATS","7"))
if repeats<3:
    raise SystemExit("use at least three repeats")
for n in (40,80,160,320):
    times={"scalar":[],"vector":[]}
    hashes=set()
    for r in range(repeats):
        for mode in (("scalar","vector") if r%2==0 else ("vector","scalar")):
            before=resource.getrusage(resource.RUSAGE_CHILDREN)
            hashes.add(subprocess.check_output([exe,str(n),mode],text=True).strip())
            after=resource.getrusage(resource.RUSAGE_CHILDREN)
            times[mode].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
    if len(hashes)!=1:
        raise SystemExit("checksum mismatch")
    a=statistics.median(times["scalar"])
    b=statistics.median(times["vector"])
    print(f"{n}: scalar {a:.2f} ms, vector {b:.2f} ms, {a/b:.2f}x, exact")
PY
