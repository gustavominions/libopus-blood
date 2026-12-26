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
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_dred_stream.bin" --model pitchdnn --model dred_rdovae_enc
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
native=${NATIVE:-scalar}
flags="-O2"
case "$native" in
    scalar)
        sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
        sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
        defs=""
        ;;
    avx2)
        test "$(uname -m)" = x86_64
        grep -qw avx2 /proc/cpuinfo
        grep -qw fma /proc/cpuinfo
        flags="-O3 -march=native -ffp-contract=off"
        sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES) $(DNN_SOURCES_X86_RTCD) $(DNN_SOURCES_AVX2) $(DNN_SOURCES_SSE4_1) $(DNN_SOURCES_SSE2)' "$opus/Makefile.unix"
        sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -I. -Idnn -Isrc' "$opus/Makefile.unix"
        sed -i "s/CFLAGS  += -O2 -g/CFLAGS  += $flags -g/;s/^CINCLUDES = /CINCLUDES = . /;s/^SRCS_C = .*/& \$(CELT_SOURCES_SSE) \$(CELT_SOURCES_SSE2) \$(CELT_SOURCES_SSE4_1) \$(CELT_SOURCES_AVX2) \$(SILK_SOURCES_SSE4_1) \$(SILK_SOURCES_AVX2) \$(SILK_SOURCES_FLOAT_AVX2)/" "$opus/Makefile.unix"
        defs="OPUS_X86_MAY_HAVE_SSE OPUS_X86_MAY_HAVE_SSE2 OPUS_X86_MAY_HAVE_SSE4_1 OPUS_X86_MAY_HAVE_AVX2 OPUS_X86_PRESUME_SSE OPUS_X86_PRESUME_SSE2 OPUS_X86_PRESUME_SSE4_1 OPUS_X86_PRESUME_AVX2"
        ;;
    *) echo "native must be scalar or avx2" >&2; exit 1 ;;
esac
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
cc $flags -I"$opus/include" "$test_dir/dred_bench.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_bench.blood.in" "$tmp/blood/main.blood"
(cd "$tmp/blood"; blood build opus.main --release -o "$tmp/port")
python3 - "$tmp" "$native" <<'PY'
import os
import statistics
import subprocess
import sys
import resource

root, native_mode = sys.argv[1:]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")

values = {"native": [], "port": []}
digest = {}
for i in range(repeats):
    for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
        start = resource.getrusage(resource.RUSAGE_CHILDREN)
        out = subprocess.check_output(prefix + [f"{root}/{impl}"], cwd=f"{root}/blood", text=True).strip()
        end = resource.getrusage(resource.RUSAGE_CHILDREN)
        values[impl].append((end.ru_utime + end.ru_stime - start.ru_utime - start.ru_stime) * 1000)
        if impl in digest and digest[impl] != out:
            raise SystemExit("unstable checksum")
        digest[impl] = out
exact = digest["native"] == digest["port"]
if not exact and native_mode == "scalar":
    raise SystemExit("checksum mismatch")
native, port = (statistics.median(values[k]) for k in ("native", "port"))
print(f"native build: {native_mode}, blood cpu: {os.environ.get('BLOOD_CPU', 'default')}")
print("mode frames native_cpu_ms blood_cpu_ms blood/native checksum")
print(f"dred 1024 {native:.2f} {port:.2f} {port/native:.3f} {'exact' if exact else 'different'}")
PY
