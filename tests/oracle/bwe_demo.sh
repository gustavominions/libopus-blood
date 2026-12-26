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
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
opus="$tmp/native"
python3 "$root/tools/pack_models.py" "$model" "$tmp/weights.bin" --model bbwenet
tar -xzf "$model" -C "$opus" dnn/bbwenet_data.c dnn/bbwenet_data.h
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DENABLE_OSCE -DENABLE_OSCE_BWE -DDISABLE_LACE -DDISABLE_NOLACE -DDISABLE_DEBUG_FLOAT \
    -DOPUS_BUILD -DUSE_ALLOCA -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ \
    -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/src" \
    "$opus/dnn/bwe_demo.c" "$opus/dnn/osce.c" "$opus/dnn/bbwenet_data.c" "$opus/dnn/osce_features.c" "$opus/dnn/nndsp.c" \
    "$opus/dnn/nnet.c" "$opus/dnn/nnet_default.c" "$opus/dnn/parse_lpcnet_weights.c" "$opus/dnn/freq.c" \
    "$opus/dnn/burg.c" "$opus/dnn/lpcnet_tables.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/bwe_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.bwe_demo.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p = pathlib.Path(sys.argv[1])
rng = random.Random(737)
src = p/"input.pcm"
a = p/"native.pcm"
b = p/"blood.pcm"
count = 0
for n in (0, 1, 319, 320, 321, 640, 961, 32000):
    data = bytearray()
    x = 0
    for i in range(n):
        x = (3*x+rng.randrange(-32000, 32000))//4
        data += struct.pack("<h", x if i//320%7 else 0)
    if n%2:
        data += b"\x01"
    src.write_bytes(data)
    subprocess.run([p/"oracle", src, a], check=True)
    subprocess.run([p/"port", src, b, p/"weights.bin"], check=True)
    assert a.read_bytes() == b.read_bytes()
    assert b.stat().st_size == 1920*(n//320)
    count += b.stat().st_size//2
print(count, "bwe_demo output samples match native exactly")
PY
