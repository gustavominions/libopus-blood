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
cc -O2 -ffp-contract=off -I"$opus/celt" "$opus/src/qext_compare.c" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/qext_compare.blood" "$root/tools/compare_fft.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.qext_compare.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import math
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(937)
ref=p/'ref.pcm'
out=p/'out.pcm'
count=0

def dump(f,s,fmt):
    if fmt=='-s16':
        f.write_bytes(struct.pack('<'+'h'*len(s),*s))
    elif fmt=='-s24':
        f.write_bytes(b''.join((v*256).to_bytes(3,'little',signed=True) for v in s))
    else:
        f.write_bytes(struct.pack('<'+'f'*len(s),*(v/32768. for v in s)))

def check(args):
    global count
    a=subprocess.run([str(p/'oracle'),*args,str(ref),str(out)],capture_output=True)
    b=subprocess.run([str(p/'port'),*args,str(ref),str(out)],capture_output=True)
    assert a.returncode==b.returncode and a.stderr==b.stderr,(args,a.stderr,b.stderr)
    count+=1

for base in [48000,96000]:
    n=base//10
    x=[int(11000*math.sin(i*.14)+1500*math.sin(i*.024)) for i in range(n)]
    y=[int(9000*math.sin(i*.07)+1000*math.sin(i*.017)) for i in range(n)]
    for rate in [8000,12000,16000,24000,48000,96000]:
        if rate>base:
            continue
        for ch in [1,2]:
            for fmt in ['-s16','-s24','-f32']:
                dump(ref,[v for pair in zip(x,y) for v in pair],fmt)
                for gain,noise in [(1.,0),(.8,100),(0.,0)]:
                    samples=[]
                    for i in range(0,n,base//rate):
                        v=[int((x[i]+y[i])/2)] if ch==1 else [x[i],y[i]]
                        samples.extend(int(t*gain)+r.randrange(-noise,noise+1) for t in v)
                    dump(out,samples,fmt)
                    args=(['-48k'] if base==48000 else [])+(['-s'] if ch==2 else [])+[fmt,'-r',str(rate)]
                    check(args)
for ch in [1,2]:
    n=9600
    x=[r.randrange(-16000,16001) for _ in range(n*2)]
    dump(ref,x,'-s16')
    y=x if ch==2 else [int((x[2*i]+x[2*i+1])/2) for i in range(n)]
    skip=120
    offset=skip*ch
    dump(out,[0]*offset+y+[0]*(offset*ch-offset),'-s16')
    args=(['-s'] if ch==2 else [])+['-skip',str(skip)]
    check(args)
    check(args+['-thresholds','100','100','32768'])
    check(args+['-thresholds','0','0','-2'])
print(count,'native qext metric reports and exit codes exact')
PY
