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
cp "$root/tools/opus_custom_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.custom.main -o "$tmp/port")
for variant in float fixed float-qext fixed-qext fixed16 fixed16-qext; do
    mkdir "$tmp/$variant"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/$variant"
    defs='ENABLE_RES24 ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
    flags='-DENABLE_RES24'
    case "$variant" in fixed16*) defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'; flags='';; esac
    fixed=0
    case "$variant" in fixed*) fixed=1; flags="$flags -DFIXED_POINT";; esac
    case "$variant" in *-qext) defs="$defs ENABLE_QEXT"; flags="$flags -DENABLE_QEXT";; esac
    if [ "$fixed" = 1 ]; then
        make -s -C "$tmp/$variant" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
    else
        make -s -C "$tmp/$variant" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
    fi
    cc -O2 $flags -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$tmp/$variant/include" -I"$tmp/$variant/celt" "$tmp/$variant/celt/opus_custom_demo.c" "$tmp/$variant/libopus.a" -lm -o "$tmp/oracle-$variant"
done
python3 - "$tmp" <<'PY'
import pathlib
import math
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(192826)
count=0
def run(bin,args,src,dst):
    result=subprocess.run([str(bin),*args,str(src),str(dst)],capture_output=True)
    assert result.returncode==0,(bin.name,args,result.stderr.decode(errors='replace')[-600:])
for rate,frame,qext in [(8000,80,False),(12000,120,False),(16000,160,False),(24000,240,False),
                        (48000,120,False),(48000,480,False),(48000,960,False),(48000,360,True),
                        (96000,240,True),(96000,960,True),(96000,1920,True)]:
    for fixed in ["float","fixed","fixed16"]:
        native=p/('oracle-'+fixed+('-qext' if qext else ''))
        port=p/'port'
        portflags=(['-fixed'] if fixed!='float' else [])+(['-res16'] if fixed=='fixed16' else [])
        flags=['-qext'] if qext else []
        for channels in [1,2]:
            for fmt in [2,3,4]:
                src=p/'source.raw'
                data=bytearray()
                for i in range(frame*channels*12):
                    v=r.randrange(-32768,32768) if i%11==0 else r.randrange(-4096,4096)
                    if fmt==2: data+=struct.pack('<h',v)
                    elif fmt==3: data+=int(v*256+r.randrange(128)).to_bytes(3,'little',signed=True)
                    else: data+=struct.pack('<f',v/32768)
                src.write_bytes(data)
                common=[str(rate),str(channels),str(frame)]
                options=['-'+('f32' if fmt==4 else str(fmt*8)),*flags]
                nbit=p/'native.bit'; bbit=p/'blood.bit'
                cap=min(1100,max(24,frame*channels//(4 if qext else 8)))
                enc=['-e',*common,str(cap),*options,'-complexity','5']
                run(native,enc,src,nbit)
                run(port,enc+portflags,src,bbit)
                assert nbit.read_bytes()==bbit.read_bytes(),('packets',rate,frame,fixed,channels,fmt)
                for loss in [0,100,20]:
                    nraw=p/'native.raw'; braw=p/'blood.raw'
                    dec=['-d',*common,*options,'-loss',str(loss)]
                    run(native,dec,nbit,nraw)
                    run(port,dec+portflags,nbit,braw)
                    assert nraw.read_bytes()==braw.read_bytes(),('pcm',rate,frame,fixed,channels,fmt,loss)
                    count+=1
                nraw=p/'native.raw'; braw=p/'blood.raw'
                rt=[*common,str(cap),*options,'-complexity','5','-loss','20']
                run(native,rt,src,nraw)
                run(port,rt+portflags,src,braw)
                assert nraw.read_bytes()==braw.read_bytes(),('round trip',rate,frame,fixed,channels,fmt)
                count+=1
print(count,'native custom demo pcm comparisons and packet streams match')
stress=0
for qext,cases in [(False,[(48000,n) for n in [120,240,480,960]]),
                   (True,[(48000,n) for n in [360,480,960]]+[(96000,n) for n in [240,480,960,1920]])]:
    r=random.Random(405732)
    for rate,frame in cases:
        for channels in [1,2]:
            for fmt in [2,3]:
                data=bytearray()
                for j in range(64):
                    for i in range(frame*channels):
                        phase=j%13
                        if phase<2: v=0
                        elif phase<4: v=r.randrange(-32768,32768) if i%17==0 else 0
                        elif phase<6: v=(i*193%65536)-32768
                        elif phase<8: v=r.randrange(-2048,2048)
                        elif phase<10: v=r.randrange(-32768,32768)
                        else: v=round(math.sin(i*0.024)*math.sin(i*0.008)*12000)
                        if fmt==2: data+=int(v).to_bytes(2,'little',signed=True)
                        else: data+=int(v*256+r.randrange(128)).to_bytes(3,'little',signed=True)
                src=p/'source.raw'
                src.write_bytes(data)
                for fixed in ["float","fixed","fixed16"]:
                    native=p/('oracle-'+fixed+('-qext' if qext else ''))
                    portflags=(['-fixed'] if fixed!='float' else [])+(['-res16'] if fixed=='fixed16' else [])
                    common=[str(rate),str(channels),str(frame)]
                    options=['-'+str(fmt*8)]+(['-qext'] if qext else [])
                    for cap in sorted(set([max(12,frame*channels//16),max(20,frame*channels//8),max(32,frame*channels//4)])):
                        nbit=p/'native.bit'; bbit=p/'blood.bit'
                        enc=['-e',*common,str(cap),*options,'-complexity','5']
                        run(native,enc,src,nbit)
                        run(port,enc+portflags,src,bbit)
                        assert nbit.read_bytes()==bbit.read_bytes(),('stress packets',rate,frame,qext,fixed,channels,fmt,cap)
                        for loss in [0,5,20,50,80,100]:
                            nraw=p/'native.raw'; braw=p/'blood.raw'
                            dec=['-d',*common,*options,'-loss',str(loss)]
                            run(native,dec,nbit,nraw)
                            run(port,dec+portflags,nbit,braw)
                            assert nraw.read_bytes()==braw.read_bytes(),('stress pcm',rate,frame,qext,fixed,channels,fmt,cap,loss)
                            stress+=1
print(stress,'custom demo stress scenarios exact')
for data in [b'\x00',struct.pack('>II',3826,0),struct.pack('>II',5,0)+b'\x80']:
    src.write_bytes(data)
    res=subprocess.run([str(p/'port'),'-d','48000','1','480',str(src),str(p/'blood.raw')],capture_output=True)
    assert res.returncode!=0
print('3 malformed packet streams rejected')
dst=p/'blood.raw'
dst.write_bytes(b'keep')
for args in [['-e','48000','1','41','40'],['-e','48000','3','480','40'],['-e','48000','1','480','40','-complexity','11']]:
    res=subprocess.run([str(p/'port'),*args,str(src),str(dst)],capture_output=True)
    assert res.returncode!=0 and dst.read_bytes()==b'keep'
print('3 invalid modes or controls leave output untouched')
PY
