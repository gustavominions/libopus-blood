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
flags=-O2
if [ "${BENCH:-0}" = 1 ]; then flags="-O3 -march=native"; fi
cc $flags -ffp-contract=off "$opus/src/opus_compare.c" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/opus_compare.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.compare.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import math
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(9871)
n=4800
def dump(f,s):
    f.write_bytes(struct.pack('<'+'h'*len(s),*s))
x=[int(9000*math.sin(i*.17)+1000*math.sin(i*.03)) for i in range(n)]
y=[int(8000*math.sin(i*.13)+2000*math.sin(i*.031)) for i in range(n)]
ref=p/'ref.pcm'
out=p/'out.pcm'
dump(ref,[v for pair in zip(x,y) for v in pair])
count=0
for rate in [8000,12000,16000,24000,48000]:
    for ch in [1,2]:
        for gain,noise in [(1.,0),(0.8,100),(0.3,500),(0.,0),(1.,5000)]:
            samples=[]
            for i in range(0,n,48000//rate):
                values=[int((x[i]+y[i])/2)] if ch==1 else [x[i],y[i]]
                samples.extend(int(v*gain)+r.randrange(-noise,noise+1) for v in values)
            dump(out,samples)
            args=(['-s'] if ch==2 else [])+['-r',str(rate),str(ref),str(out)]
            a=subprocess.run([str(p/'oracle'),*args],capture_output=True)
            b=subprocess.run([str(p/'port'),*args],capture_output=True)
            assert a.returncode==b.returncode and a.stderr==b.stderr,(rate,ch,gain,noise,a.stderr,b.stderr)
            count+=1
print(count,'native metric reports and exit codes exact')
import os
if os.environ.get('BENCH')=='1':
    import resource
    import statistics
    n=48000*3
    r=random.Random(12123)
    x=[r.randrange(-12000,12001) for _ in range(n*2)]
    y=[int(v*.9)+r.randrange(-100,101) for v in x]
    dump(ref,x)
    dump(out,y)
    times=[[],[]]
    digests=[set(),set()]
    prefix=['taskset','-c',os.environ['CPU']] if os.environ.get('CPU') else []
    for i in range(5):
        for j in (range(2) if i%2==0 else reversed(range(2))):
            before=resource.getrusage(resource.RUSAGE_CHILDREN)
            res=subprocess.run(prefix+[str(p/('oracle' if j==0 else 'port')),'-s',str(ref),str(out)],capture_output=True)
            after=resource.getrusage(resource.RUSAGE_CHILDREN)
            times[j].append(1000*(after.ru_utime+after.ru_stime-before.ru_utime-before.ru_stime))
            digests[j].add((res.returncode,res.stderr))
    assert len(digests[0])==1 and digests[0]==digests[1]
    native,port=map(statistics.median,times)
    print('48 kHz stereo, 3 seconds, cpu ms:',round(native,2),round(port,2),'speedup:',round(native/port,2))

PY
