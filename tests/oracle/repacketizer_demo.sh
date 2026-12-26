#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$tmp/native/include" "$tmp/native/src/repacketizer_demo.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/repacketizer_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.repacketizer.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(521832)
count=0
for cfg,groups in [(16,[1,2,3,4,6,8,12,16,24,48]),(17,[1,2,3,4,6,8,12,24]),(18,[1,2,3,4,6,12]),(19,[1,2,3,6])]:
    for stereo in [0,1]:
        for cbr in [0,1]:
            b=bytearray()
            for i in range(48):
                data=bytes([(cfg<<3)|(stereo<<2)])+r.randbytes(17 if cbr else 1+(i*17)%101)
                b+=struct.pack('>II',len(data),r.getrandbits(32))+data
            src=p/'input.bit'
            src.write_bytes(b)
            for merge in groups:
                for split in [False,True]:
                    args=['-merge',str(merge)]+(['-split'] if split else [])
                    native=p/'native.bit'
                    blood=p/'blood.bit'
                    subprocess.run([str(p/'oracle'),*args,str(src),str(native)],check=True,capture_output=True)
                    subprocess.run([str(p/'port'),*args,str(src),str(blood)],check=True,capture_output=True)
                    assert native.read_bytes()==blood.read_bytes(), (cfg,stereo,cbr,merge,split)
                    count+=1
for code in [1,2,3]:
    for stereo in [0,1]:
        b=bytearray()
        for i in range(48):
            toc=(16<<3)|(stereo<<2)|code
            if code==1:
                data=bytes([toc])+r.randbytes(34)
            elif code==2:
                data=bytes([toc,7])+r.randbytes(23)
            else:
                data=bytes([toc,3])+r.randbytes(51)
            b+=struct.pack('>II',len(data),r.getrandbits(32))+data
        src.write_bytes(b)
        for merge in [1,2,4,8,12,16]:
            for split in [False,True]:
                args=['-merge',str(merge)]+(['-split'] if split else [])
                subprocess.run([str(p/'oracle'),*args,str(src),str(native)],check=True,capture_output=True)
                subprocess.run([str(p/'port'),*args,str(src),str(blood)],check=True,capture_output=True)
                assert native.read_bytes()==blood.read_bytes(), (code,stereo,merge,split)
                count+=1
for data in [b'\x00',struct.pack('>II',1501,0),struct.pack('>II',3,0)+b'\x80',struct.pack('>II',0,0)]:
    src.write_bytes(data)
    res=subprocess.run([str(p/'port'),str(src),str(blood)],capture_output=True)
    assert res.returncode!=0
print(count,'native repacketizer demo outputs exact; 4 malformed records rejected')
PY
