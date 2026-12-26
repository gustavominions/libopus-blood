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
python3 "$root/tools/pack_models.py" "$model" "$tmp/weights.bin" --model pitchdnn --model fargan --model dred_rdovae_dec
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -DOPUS_BUILD -DUSE_ALLOCA \
    -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/src" \
    "$opus/dnn/fargan_demo.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cc -O2 -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" "$test_dir/fargan_debug.c" "$opus/libopus.a" -lm -o "$tmp/debug"
"$tmp/debug" > "$tmp/debug.raw"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/fargan_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.fargan_demo.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p = pathlib.Path(sys.argv[1])
rng = random.Random(1137)
src = p/"input.pcm"
a = p/"native.out"
b = p/"blood.out"
features = synthesis = 0
for n in (0, 1, 159, 160, 161, 320, 480, 1600, 32000):
    data = bytearray()
    x = 0
    for i in range(n):
        x = (3*x+rng.randrange(-32000, 32000))//4
        data += struct.pack("<h", 0 if i//160%7 == 0 else x)
    src.write_bytes(data)
    subprocess.run([p/"oracle", "-features", src, a], check=True)
    subprocess.run([p/"port", "-features", src, b, p/"weights.bin"], check=True)
    assert a.read_bytes() == b.read_bytes()
    assert b.stat().st_size == 80*(n//160)
    features += b.stat().st_size//4
    if n >= 320:
        xn = p/"native.pcm"
        yn = p/"blood.pcm"
        subprocess.run([p/"oracle", "-fargan-synthesis", a, xn], check=True)
        subprocess.run([p/"port", "-fargan-synthesis", a, yn, p/"weights.bin"], check=True)
        assert xn.read_bytes() == yn.read_bytes()
        assert yn.stat().st_size == 320*(n//160)
        synthesis += yn.stat().st_size//2

subprocess.run([p/"oracle", "-dred-decoding", p/"debug.raw", a], check=True)
subprocess.run([p/"port", "-dred-decoding", p/"debug.raw", b, p/"weights.bin"], check=True)
assert a.read_bytes() == b.read_bytes()
assert b.stat().st_size == 16*sum((2, 4, 10, 26, 50))*2*20*4
debug = b.stat().st_size//4
for x in (struct.pack(">III", 16, 2, 1)+b"\0", struct.pack(">III", 0, 3, 1)+b"\0",
          struct.pack(">III", 0, 52, 1)+b"\0", struct.pack(">III", 0, 2, 0),
          struct.pack(">III", 0, 2, 100001), struct.pack(">III", 0, 2, 4)+b"\0"):
    src.write_bytes(x)
    result = subprocess.run([p/"port", "-dred-decoding", src, b, p/"weights.bin"])
    assert result.returncode != 0
print(features, "feature values,", synthesis, "synthesized samples,", debug,
      "debug dred feature values match native exactly")
PY
