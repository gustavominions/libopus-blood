#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
sed -i 's/CFLAGS  += -O2 -g/CFLAGS  += -O3 -march=native -g/' "$tmp/native/Makefile.unix"
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O3 -march=native -DOPUS_BUILD -DENABLE_QEXT -DUSE_ALLOCA -I"$tmp/native/include" -I"$tmp/native/celt" -I"$tmp/native/silk" "$test_dir/silk_resample_bench.c" "$tmp/native/libopus.a" -lm -o "$tmp/c.bin"
build() {
    mkdir "$tmp/$2"
    cp "$1/package.blood" "$tmp/$2/"
    cp -R "$1/src" "$tmp/$2/"
    cp "$test_dir/silk_resample_bench.blood.in" "$tmp/$2/main.blood"
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2.bin")
}
build "$root" port
if [ "$#" -ge 2 ]; then build "$(cd "$2" && pwd)" base; fi
python3 - "$tmp" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

root=sys.argv[1]
repeats=int(os.environ.get("REPEATS","5"))
if repeats<3:
    raise SystemExit("use at least three repeats")
names=["c","port"]
if os.path.exists(f"{root}/base.bin"):
    names.insert(1,"base")
for a,b in ((8,12),(8,16),(8,24),(8,48),(8,96),(12,16),(12,24),(12,48),(12,96),(16,24),(16,48),(16,96),(12,8),(16,8),(16,12),(24,8),(24,12),(24,16),(48,8),(48,12),(48,16),(96,16)):
    for ms in (1,10,20):
        times={name:[] for name in names}
        hashes=set()
        for i in range(repeats):
            for name in names[i%len(names):]+names[:i%len(names)]:
                before=resource.getrusage(resource.RUSAGE_CHILDREN)
                out=subprocess.check_output([f"{root}/{name}.bin",str(a),str(b),str(ms)],text=True).strip()
                after=resource.getrusage(resource.RUSAGE_CHILDREN)
                hashes.add(out)
                times[name].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
        if len(hashes)!=1:
            raise SystemExit("checksum mismatch")
        med={name:statistics.median(times[name]) for name in names}
        print(a,b,ms,med,"native_speed",round(med["c"]/med["port"],3),"exact",flush=True)
PY
