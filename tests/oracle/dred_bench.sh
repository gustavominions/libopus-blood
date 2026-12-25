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
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$opus/include" "$test_dir/dred_bench.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_bench.blood.in" "$tmp/blood/main.blood"
(cd "$tmp/blood"; blood build opus.main --release -o "$tmp/port")
python3 - "$tmp" <<'PY'
import os
import statistics
import subprocess
import sys
import time

root = sys.argv[1]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")

values = {"native": [], "port": []}
digest = {}
for i in range(repeats):
    for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
        start = time.perf_counter()
        out = subprocess.check_output(prefix + [f"{root}/{impl}"], cwd=f"{root}/blood", text=True).strip()
        values[impl].append((time.perf_counter() - start) * 1000)
        if impl in digest and digest[impl] != out:
            raise SystemExit("unstable checksum")
        digest[impl] = out
if digest["native"] != digest["port"]:
    raise SystemExit("checksum mismatch")
native, port = (statistics.median(values[k]) for k in ("native", "port"))
print("mode frames native_scalar_ms blood_ms blood/native")
print(f"dred 1024 {native:.2f} {port:.2f} {port/native:.3f}")
PY
