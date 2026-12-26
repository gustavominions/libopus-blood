#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/vectors"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$tmp/opus/include" -I"$tmp/opus/celt" -I"$tmp/opus/silk" -I"$tmp/opus/src" -I"$tmp/opus/dnn" "$tmp/opus/src/opus_demo.c" "$tmp/opus/libopus.a" -lm -o "$tmp/demo"
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p = pathlib.Path(sys.argv[1])
rng = random.Random(741)
x = 0
pcm = bytearray()
for _ in range(48000):
    x = (3*x + rng.randrange(-16000, 16001))//4
    pcm += struct.pack("<h", x)
source = p/"input.pcm"
source.write_bytes(pcm)
cases = [
    ("voip", 12000, 20), ("voip", 18000, 40), ("voip", 28000, 60),
    ("audio", 32000, 20), ("audio", 48000, 10), ("audio", 64000, 20),
    ("audio", 96000, 40), ("audio", 128000, 60),
    ("restricted-lowdelay", 64000, 2.5), ("restricted-lowdelay", 96000, 5),
    ("restricted-lowdelay", 128000, 10), ("restricted-lowdelay", 160000, 20),
]
for i, (app, bitrate, duration) in enumerate(cases, 1):
    base = p/"vectors"/f"testvector{i:02}"
    subprocess.run([p/"demo", "-e", app, "48000", "1", str(bitrate), "-framesize",
                    str(duration), source, base.with_suffix(".bit")], check=True)
    subprocess.run([p/"demo", "-d", "48000", "2", base.with_suffix(".bit"),
                    base.with_suffix(".dec")], check=True)
ref = p/"vectors/testvector12.dec"
alternate = p/"vectors/testvector12m.dec"
ref.rename(alternate)
ref.write_bytes(bytes(alternate.stat().st_size))
PY
if sh "$test_dir/run_vectors.sh" "$tmp/opus"; then
    echo "missing vectors accepted" >&2; exit 1
fi
for rate in 8000 12000 16000 24000 48000; do
    sh "$test_dir/run_vectors.sh" "$tmp/vectors" "$rate"
done
