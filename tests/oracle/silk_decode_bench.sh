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
native="${NATIVE:-avx2}"
flags=-O2
defs=
fixed=
case "$native" in
    scalar) ;;
    tuned|avx2)
        flags="-O3 -march=native -ffp-contract=off"
        sed -i "s/CFLAGS  += -O2 -g/CFLAGS  += $flags -g/" "$tmp/native/Makefile.unix"
        ;;
    *) exit 2 ;;
esac
if [ "$native" = avx2 ]; then
    test "$(uname -m)" = x86_64
    grep -qw avx2 /proc/cpuinfo
    grep -qw fma /proc/cpuinfo
    defs='OPUS_X86_MAY_HAVE_SSE OPUS_X86_MAY_HAVE_SSE2 OPUS_X86_MAY_HAVE_SSE4_1 OPUS_X86_MAY_HAVE_AVX2 OPUS_X86_PRESUME_SSE OPUS_X86_PRESUME_SSE2 OPUS_X86_PRESUME_SSE4_1 OPUS_X86_PRESUME_AVX2'
    sed -i 's/^CINCLUDES = /CINCLUDES = . /;s/^SRCS_C = .*/& $(CELT_SOURCES_SSE) $(CELT_SOURCES_SSE2) $(CELT_SOURCES_SSE4_1) $(CELT_SOURCES_AVX2) $(SILK_SOURCES_SSE4_1) $(SILK_SOURCES_AVX2)/' "$tmp/native/Makefile.unix"
    if [ "${FIXED:-0}" = 1 ]; then
        sed -i 's/^SRCS_C = .*/& $(SILK_SOURCES_FIXED_SSE4_1)/' "$tmp/native/Makefile.unix"
    else
        sed -i 's/^SRCS_C = .*/& $(SILK_SOURCES_FLOAT_AVX2)/' "$tmp/native/Makefile.unix"
    fi
fi
if [ "${FIXED:-0}" = 1 ]; then fixed=FIXED_POINT=1; flags="$flags -DFIXED_POINT"; fi
if [ "${RES24:-0}" = 1 ]; then test "${FIXED:-0}" = 1; defs="$defs ENABLE_RES24"; flags="$flags -DENABLE_RES24"; fi
if [ "${QEXT96:-0}" = 1 ]; then defs="$defs ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES"; fi
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc $flags -I"$tmp/native/include" -I"$tmp/native/src" -I"$tmp/native/celt" -I"$tmp/native/silk" "$test_dir/silk_decode_bench.c" "$tmp/native/libopus.a" -lm -o "$tmp/c"
build() {
    mkdir "$tmp/$2"
    cp "$1/package.blood" "$tmp/$2/"
    cp -R "$1/src" "$tmp/$2/"
    cp "$test_dir/silk_decode_bench.blood.in" "$tmp/$2/main.blood"
    if [ "${FIXED:-0}" = 1 ]; then sed -i 's/OpusDecoder/OpusFixedDecoder/g;s/OpusScratch/OpusFixedScratch/g' "$tmp/$2/main.blood"; fi
    if [ "${RES24:-0}" = 1 ]; then sed -i 's/OpusFixedDecoder.new_rate(/OpusFixedDecoder.new_res24(/' "$tmp/$2/main.blood"; fi
    (cd "$tmp/$2"; blood build opus.main --release -o "$tmp/$2.bin")
}
build "$root" port
if [ "$#" -ge 2 ]; then build "$(cd "$2" && pwd)" base; fi
python3 - "$tmp" "$native" <<'PY'
import os
import resource
import statistics
import subprocess
import sys

root, native = sys.argv[1:]
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")
names = ["c", "port"]
if os.path.exists(f"{root}/base.bin"):
    names.insert(1, "base")
qext = os.environ.get("QEXT96") == "1"
force_stereo = os.environ.get("FORCE_STEREO") == "1"
for rate in ((8000,12000,16000) if qext else (8000,12000,16000,48000)):
    out_rate = 96000 if qext else rate
    for ch in ((2,) if force_stereo else (1,2)):
        for ms in (10, 20):
            path = f"{root}/packets"
            subprocess.check_call([f"{root}/c", "generate", str(rate), str(ch), str(ms), path, str(out_rate), str(int(force_stereo))])
            for loss in ("normal", "loss"):
                times = {name: [] for name in names}
                hashes = {}
                for i in range(repeats):
                    for name in names[i % len(names):] + names[:i % len(names)]:
                        cmd = [f"{root}/c", "decode", path, loss] if name == "c" else [f"{root}/{name}.bin", path, loss]
                        before = resource.getrusage(resource.RUSAGE_CHILDREN)
                        out = subprocess.check_output(cmd, text=True).strip()
                        after = resource.getrusage(resource.RUSAGE_CHILDREN)
                        if name in hashes and out != hashes[name]:
                            raise SystemExit("unstable checksum")
                        hashes[name] = out
                        times[name].append(1000 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime))
                if "base" in hashes and hashes["base"] != hashes["port"]:
                    raise SystemExit("baseline checksum mismatch")
                exact = len(set(hashes.values())) == 1
                if native == "scalar" and not exact:
                    raise SystemExit("native checksum mismatch")
                med = {name: statistics.median(times[name]) for name in names}
                label = (rate,out_rate,ch,ms,loss) if qext else (rate,ch,ms,loss)
                print(*label, med, "native_speed", round(med["c"]/med["port"], 3), "native_exact", exact, flush=True)
PY
