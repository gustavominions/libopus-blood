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
cc -O2 -ffp-contract=off "$opus/src/osce_compare.c" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/osce_compare.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.osce_compare.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import math
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(761)
ref=p/'ref.pcm'
out=p/'out.pcm'
count=0

def dump(path,x):
    path.write_bytes(struct.pack('<'+'h'*len(x),*x))

def signal(rate,n,kind):
    if kind==0:
        return [int(12000*math.sin(i*2*math.pi*1370/rate)) for i in range(n)]
    if kind==1:
        return [r.randrange(-20000,20001) for i in range(n)]
    if kind==2:
        return [10000 if i%173==0 else 0 for i in range(n)]
    return [0]*n

def check(args):
    global count
    a=subprocess.run([str(p/'oracle'),*args,str(ref),str(out)],capture_output=True)
    b=subprocess.run([str(p/'port'),*args,str(ref),str(out)],capture_output=True)
    assert a.returncode==b.returncode and a.stdout==b.stdout,(args,a.returncode,b.returncode,a.stdout,b.stdout,b.stderr)
    count+=1

for rx in [16000,32000,48000,96000]:
    for ry in [16000,32000,48000,96000]:
        for dur in [0.03,0.13]:
            for kind in range(4):
                x=signal(rx,int(rx*dur),kind)
                y=signal(ry,int(ry*dur),kind)
                dump(ref,x)
                for gain in [1,.7,0]:
                    dump(out,[int(gain*v) for v in y])
                    check(['-fs_ref',str(rx),'-fs_test',str(ry)])
for n in [0,1,239,240,481,6400,64000]:
    for kind in range(4):
        x=signal(48000,n,kind)
        dump(ref,x)
        for gain in [1,.8,0]:
            dump(out,[int(gain*v) for v in x])
            check(['-highband'])
            check(['-highband','-tau','0.1'])
        if n>120:
            dump(out,[0]*120+x)
            check(['-highband','-delay','120'])
            check(['-highband','-delay','-3'])
for n in [0,1,199,200,240,16000]:
    x=signal(16000,n,1)
    dump(ref,x);dump(out,x)
    check([])
    dump(out,[0]*30+x)
    check(['-delay','30'])
print(count,'native osce metric reports and exit codes exact')
PY
