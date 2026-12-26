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
python3 "$root/tools/pack_models.py" "$model" "$tmp/weights.bin" --model lossgen
tar -xzf "$model" -C "$tmp/opus" --wildcards 'dnn/lossgen_data.*'
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='ENABLE_QEXT CUSTOM_MODES ENABLE_OPUS_CUSTOM_API' libopus.a
c="$tmp/opus"
flags="-O2 -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__"
cc $flags -I"$c" -I"$c/include" -I"$c/celt" -I"$c/silk" -I"$c/src" -I"$c/dnn" \
    "$c/dnn/lossgen_demo.c" "$c/dnn/lossgen.c" "$c/dnn/lossgen_data.c" "$c/libopus.a" -lm -o "$tmp/oracle"
cc $flags -DENABLE_QEXT -DENABLE_LOSSGEN -I"$c" -I"$c/include" -I"$c/celt" -I"$c/silk" -I"$c/src" -I"$c/dnn" \
    "$c/src/opus_demo.c" "$c/dnn/lossgen.c" "$c/dnn/lossgen_data.c" "$c/libopus.a" -lm -o "$tmp/native_demo"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/opus_demo.blood" "$root/tools/lossgen_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.lossgen_demo.main -o "$tmp/port"; blood build --release opus.tools.demo.main -o "$tmp/blood_demo")
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
w=str(p/'weights.bin')
def run(exe,*args):
    return subprocess.check_output([str(p/exe),*map(str,args)],stderr=subprocess.DEVNULL)

for pct in [0,.1,1,2.5,5,10,20,30,50,75,90,100]:
    a=run('oracle',pct,10000)
    b=run('port',pct,10000,w)
    assert a==b,pct
print('120000 lossgen decisions exact')
r=random.Random(767)
x=[r.randrange(-16000,16001) for _ in range(16000*4)]
src=p/'input.pcm'
src.write_bytes(struct.pack('<'+'h'*len(x),*x))
count=0
for pct in [0,1,5,20,50,90]:
    for flags in [[],['-random_framesize'],['-random_fec'],['-random_framesize','-random_fec']]:
        args=['-e','audio','16000','1','32000','-sim_loss',str(pct),'-enc_loss',*flags]
        a=p/'native.bit'
        b=p/'blood.bit'
        run('native_demo',*args,src,a)
        run('blood_demo',*args,'-weights',w,src,b)
        assert a.read_bytes()==b.read_bytes(),(pct,flags)
        count+=1
print(count,'simulated-loss encoded streams exact')
PY
