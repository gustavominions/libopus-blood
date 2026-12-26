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
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/opus_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.demo.main -o "$tmp/port")
for config in fixed res24 qext qextres24 analysis_res24; do
    mkdir "$tmp/$config"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/$config"
    flags='-DFIXED_POINT -DDISABLE_FLOAT_API'
    defs=
    case "$config" in *res24) flags="$flags -DENABLE_RES24"; defs="$defs ENABLE_RES24";; esac
    case "$config" in qext*) flags="$flags -DENABLE_QEXT"; defs="$defs ENABLE_QEXT";; esac
    c="$tmp/$config"
    if [ "$config" = analysis_res24 ]; then
        flags="-DFIXED_POINT -DENABLE_RES24"
        sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$c/Makefile.unix"
    fi
    make -s -C "$c" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
    cc -O2 $flags -I"$c/include" -I"$c/celt" -I"$c/silk" -I"$c/src" -I"$c/dnn" "$c/src/opus_demo.c" "$c/libopus.a" -lm -o "$tmp/native-$config"
done
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p = pathlib.Path(sys.argv[1])
loss = p/"loss"
loss.write_text("1\n1\n0\n0\n1\n0\n1\n1\n0\n0\n")
src = p/"input.pcm"
bit = p/"input.bit"
ignored = p/"ignored.bit"
expected = p/"native.pcm"
actual = p/"blood.pcm"
rng = random.Random(737)
count = 0
encoded = 0
native_bit = p/"native.bit"
port_bit = p/"port.bit"

def run(args):
    r = subprocess.run(args, capture_output=True)
    if r.returncode:
        raise RuntimeError((args, r.returncode, r.stderr.decode(errors="replace")))

for config in ("fixed", "res24", "qext", "qextres24", "analysis_res24"):
    native = p/f"native-{config}"
    flags = ["-fixed"]
    if config.endswith("res24"):
        flags.append("-res24")
    qext = config.startswith("qext")
    if qext:
        flags.append("-qext_build")
    cases = [
        (16000, 1, "voip", 16000, ["-inbandfec", "-loss", "25"]),
        (48000, 1, "audio", 32000, []),
        (48000, 2, "restricted-lowdelay", 128000, []),
        (48000, 2, "audio", 96000, ["-framesize", "60"]),
        (48000, 1, "restricted-lowdelay", 64000, ["-framesize", "2.5"]),
    ]
    if qext:
        cases += [(rate, ch, "restricted-lowdelay", 192000*ch, ["-qext"])
                  for rate in (48000, 96000) for ch in (1, 2)]
    for rate, ch, app, bitrate, enc in cases:
        state = [0]*ch
        pcm = bytearray()
        for i in range(rate*ch//2):
            c = i%ch
            state[c] = (3*state[c] + rng.randrange(-28000, 28001))//4
            pcm += struct.pack("<h", state[c])
        src.write_bytes(pcm)
        run([native, "-e", app, str(rate), str(ch), str(bitrate), *enc, src, bit])
        samples = struct.unpack("<"+"h"*(len(pcm)//2), pcm)
        enc_flags = flags + (["-analysis"] if config == "analysis_res24" else [])
        for fmt in ("-16", "-24", "-f32"):
            if fmt == "-24":
                src.write_bytes(b"".join(((v << 8) | rng.randrange(256)).to_bytes(3, "little", signed=True) for v in samples))
            elif fmt == "-f32":
                src.write_bytes(struct.pack("<"+"f"*len(samples), *(v/32768 for v in samples)))
            else:
                src.write_bytes(pcm)
            args = [app, str(rate), str(ch), str(bitrate), fmt, *enc]
            run([native, "-e", *args, src, native_bit])
            run([p/"port", "-e", *args, *enc_flags, src, port_bit])
            assert native_bit.read_bytes() == port_bit.read_bytes(), (config, args, "encode")
            encoded += 1
            run([native, *args, src, expected])
            run([p/"port", *args, *enc_flags, src, actual])
            assert expected.read_bytes() == actual.read_bytes(), (config, args, "roundtrip")
            encoded += 1
        data = bytearray(bit.read_bytes())
        at = 0
        while at < len(data):
            size = struct.unpack_from(">I", data, at)[0]
            data[at+4:at+8] = b"\0"*4
            at += 8+size
        assert at == len(data)
        ignored.write_bytes(data)
        rates = (8000, 12000, 16000, 24000, 48000) if rate != 96000 else (48000, 96000)
        for output_rate in rates:
            for channels in (1, 2):
                for fmt in ("-16", "-24", "-f32"):
                    base = ["-d", str(output_rate), str(channels), fmt]
                    for opts, inp in (([], bit), (["-ignore_extensions"], ignored),
                                      (["-lossfile", loss], bit)):
                        run([native, *base, *opts, inp, expected])
                        run([p/"port", *base, *opts, *flags, inp, actual])
                        assert actual.read_bytes() == expected.read_bytes(), (config, rate, ch, app, enc, base, opts)
                        count += 1
    print(config, count, "exact", flush=True)
print(count, "fixed opus_demo decoded outputs match native exactly")
print(encoded, "fixed opus_demo encoded/roundtrip outputs match native exactly")
PY
