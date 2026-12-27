#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
defs='ENABLE_QEXT CUSTOM_MODES ENABLE_OPUS_CUSTOM_API'
flags=-DENABLE_QEXT
if [ -n "${MODEL:-}" ]; then
    python3 "$root/tools/pack_models.py" "$MODEL" "$tmp/weights_blob.bin" --model pitchdnn --model fargan --model plc --model dred_rdovae_enc --model dred_rdovae_dec
    tar -xzf "$MODEL" -C "$tmp/opus" --wildcards 'dnn/*.c' 'dnn/*.h'
    sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$tmp/opus/Makefile.unix"
    sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$tmp/opus/Makefile.unix"
    flags="$flags -DENABLE_DRED"
fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/opus/include" -I"$tmp/opus/celt" -I"$tmp/opus/silk" -I"$tmp/opus/src" -I"$tmp/opus/dnn" "$tmp/opus/src/opus_demo.c" "$tmp/opus/libopus.a" -lm -o "$tmp/oracle"
if [ -z "${MODEL:-}" ]; then
    mkdir "$tmp/standard"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/standard"
    make -s -C "$tmp/standard" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='CUSTOM_MODES ENABLE_OPUS_CUSTOM_API' libopus.a
    for mode in TRAINING_DATA EVAL; do
        cc -O2 -DENABLE_OSCE_$mode -I"$tmp/standard/include" -I"$tmp/standard/celt" -I"$tmp/standard/silk" -I"$tmp/standard/src" -I"$tmp/standard/dnn" "$tmp/standard/src/opus_demo.c" "$tmp/standard/libopus.a" -lm -o "$tmp/standard_$mode"
        cc -O2 $flags -DENABLE_OSCE_$mode -I"$tmp/opus/include" -I"$tmp/opus/celt" -I"$tmp/opus/silk" -I"$tmp/opus/src" -I"$tmp/opus/dnn" "$tmp/opus/src/opus_demo.c" "$tmp/opus/libopus.a" -lm -o "$tmp/oracle_$mode"
    done
fi
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/opus_demo.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.demo.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import pathlib
import random
import struct
import subprocess
import sys

p=pathlib.Path(sys.argv[1])
r=random.Random(737)
src=p/'input.pcm'
a=p/'oracle.out'
b=p/'port.out'
count=0
exact=0
maxerr={2:0,3:0,4:0}
min_snr=1000.0
packet_diffs=0
import math

def check_pcm(a,b,fmt,tag):
    global exact,min_snr
    x=a.read_bytes();y=b.read_bytes()
    assert len(x)==len(y),(tag,len(x),len(y))
    if x==y: exact+=1;return
    size=3 if fmt=="-24" else 4 if fmt=="-f32" else 2
    if size==4:
        xx=struct.unpack("<"+"f"*(len(x)//4),x);yy=struct.unpack("<"+"f"*(len(y)//4),y)
        xx=[u*8388608 for u in xx];yy=[v*8388608 for v in yy]
    else:
        xx=[int.from_bytes(x[i:i+size],"little",signed=True) for i in range(0,len(x),size)]
        yy=[int.from_bytes(y[i:i+size],"little",signed=True) for i in range(0,len(y),size)]
    diff=[u-v for u,v in zip(xx,yy)]
    err=max(map(abs,diff),default=0)
    maxerr[size]=max(maxerr[size],err)
    energy=sum(u*u for u in xx)
    err2=sum(v*v for v in diff)
    snr=10*math.log10((energy+1)/(err2+1))
    min_snr=min(min_snr,snr)
    assert snr>=(25 if (p/'weights_blob.bin').exists() else 45),(tag,snr)

def pcm(rate,ch,fmt,frames):
    samples=[r.randrange(-16000,16001) for _ in range(frames*ch)]
    if fmt=='-16':
        src.write_bytes(struct.pack('<'+'h'*len(samples),*samples))
    elif fmt=='-24':
        src.write_bytes(b''.join((v*256+r.randrange(0,256)).to_bytes(3,'little',signed=True) for v in samples))
    else:
        src.write_bytes(struct.pack('<'+'f'*len(samples),*(v/32768. for v in samples)))

def compare(args,model=False):
    global count,exact,packet_diffs
    ap=[str(p/'oracle'),*args]
    bp=[str(p/'port'),*args,'-qext_build']
    if model:
        bp+=['-weights',str(p/'weights_blob.bin')]
    c=subprocess.run(ap+[str(src),str(a)],capture_output=True,timeout=30)
    d=subprocess.run(bp+[str(src),str(b)],capture_output=True,timeout=30)
    assert c.returncode==d.returncode==0,(args,c.stderr,d.stderr)
    if args[0]=='-e':
        if a.read_bytes()==b.read_bytes(): exact+=1
        else:
            packet_diffs+=1
            def lengths(data):
                pos=0
                out=[]
                while pos<len(data):
                    n=struct.unpack_from(">I",data,pos)[0]
                    assert pos+8+n<=len(data)
                    pos+=8+n
                    out.append(n)
                return out
            al=lengths(a.read_bytes())
            bl=lengths(b.read_bytes())
            assert len(al)==len(bl) and [n==0 for n in al]==[n==0 for n in bl],args
            assert '-cbr' not in args or al==bl,args
            cross=p/'cross.pcm'
            res=subprocess.run([str(p/'oracle'),'-d',args[2],args[3],str(b),str(cross)],capture_output=True,timeout=30)
            assert res.returncode==0,(args,res.stderr)
    else: check_pcm(a,b,'-24' if '-24' in args else '-f32' if '-f32' in args else '-16',args)
    count+=1

def decode(args):
    global count
    x=p/'decoded-a.pcm'
    y=p/'decoded-b.pcm'
    c=subprocess.run([str(p/'oracle'),'-d',*args,str(a),str(x)],capture_output=True,timeout=30)
    d=subprocess.run([str(p/'port'),'-d',*args,'-qext_build',str(b),str(y)],capture_output=True,timeout=30)
    assert c.returncode==d.returncode==0,(args,c.stderr,d.stderr)
    check_pcm(x,y,'-24' if '-24' in args else '-f32' if '-f32' in args else '-16',args)
    count+=1

for rate in [8000,12000,16000,24000,48000,96000]:
    for ch in [1,2]:
        for fmt in ['-16','-24','-f32']:
            for app in ['restricted-lowdelay','voip','audio']:
                if rate==96000 and app!='restricted-lowdelay':
                    continue
                pcm(rate,ch,fmt,rate//50*4+rate//100)
                ext=['-qext'] if rate==96000 else []
                compare(['-e',app,str(rate),str(ch),'64000','-cbr',fmt,'-complexity','7',*ext])
                decode([str(rate),str(ch),fmt])
            if rate!=96000:
                for duration in ['2.5','10','20','60','120']:
                    app='restricted-lowdelay' if duration in ['2.5','10'] else 'audio'
                    pcm(rate,ch,fmt,rate//50*4+rate//100)
                    compare([app,str(rate),str(ch),'64000','-cbr',fmt,'-complexity','7','-framesize',duration])
for rate in [8000,16000,48000]:
    for ch in [1,2]:
        for seconds in [.15,2.1]:
            pcm(rate,ch,'-16',int(rate*seconds))
            for mode in [['-e'],[]]:
                compare([*mode,'audio',str(rate),str(ch),'48000','-cbr','-delayed-decision','-framesize','20'])
lf=p/'loss.txt'
lf.write_text('0\n1\n0\n1\n1\n0\n0\n0\n1\n0\n0\n0\n0\n')
if not (p/'weights_blob.bin').exists():
    for rate in [8000,16000,48000]:
        for ch in [1,2]:
            pcm(rate,ch,'-16',rate*2)
            opts=[['-sweep','1000','-sweep_max','80000'],['-random_fec','-loss','20'],['-sweep','-1000'],
                  ['-loss','20','-random_fec','-inbandfec','-sweep','500','-sweep_max','80000'],
                  ['-lossfile',str(lf),'-loss','15','-inbandfec']]
            for opt in opts:
                compare(['-e','audio',str(rate),str(ch),'64000','-cbr',*opt,'-enc_loss'])
                compare(['audio',str(rate),str(ch),'64000','-cbr',*opt])
    pcm(48000,2,'-16',48000)
    compare(['-e','audio','48000','2','96000','-cbr','-loss','20','-enc_loss'])
    decode(['48000','2','-lossfile',str(lf)])
    saved_state=r.getstate()
    for raw in [b'1 0 +1 -2 0\xff1 1', b'1+1-1 0 2x 1', b'1 - 1 0 + 1 1', b'1\v0\f1\r0\t1\n', b'0x1 1 1']:
        lf.write_bytes(raw)
        pcm(48000,2,'-16',48000)
        compare(['-e','restricted-lowdelay','48000','2','96000','-cbr','-lossfile',str(lf),'-enc_loss'])
    r.setstate(saved_state)
else:
    for rate in [16000,48000,96000]:
        for ch in [1,2]:
            pcm(rate,ch,'-16',rate*30//50)
            compare(['-e','audio',str(rate),str(ch),'128000','-dred','100','-loss','20','-complexity','9','-qext'],model=True)
            if rate!=96000:
                x=p/'dred-a.pcm'
                y=p/'dred-b.pcm'
                args=['-d',str(rate),str(ch),'-loss','20']
                c=subprocess.run([str(p/'oracle'),*args,str(b),str(x)],capture_output=True,timeout=30)
                d=subprocess.run([str(p/'port'),*args,'-qext_build','-weights',str(p/'weights_blob.bin'),str(b),str(y)],capture_output=True,timeout=30)
                assert c.returncode==d.returncode==0,(args,c.stderr,d.stderr)
                check_pcm(x,y,'-16',args)
                count+=1
def layout(data):
    out=[]
    while data:
        size=struct.unpack_from('>I',data)[0]
        pkt=data[8:8+size]
        assert len(pkt)==size and size>0
        toc=pkt[0]
        frames=1 if toc&3==0 else 2 if toc&3!=3 else pkt[1]&63
        out.append((toc>>2,frames))
        data=data[8+size:]
    return out

if not (p/'weights_blob.bin').exists():
    for rate in [16000,48000]:
        for ch in [1,2]:
            for flag in ['-silk8k_test','-silk12k_test','-silk16k_test','-silk_bw_switch_test',
                         '-hybrid24k_test','-hybrid48k_test','-celt_test','-celt_hq_test','-random_framesize']:
                for bitrate in [32000,128000]:
                    pcm(rate,ch,'-16',rate*2)
                    compare(['-e','audio',str(rate),str(ch),str(bitrate),flag])
                    assert layout(a.read_bytes())==layout(b.read_bytes()),(rate,ch,bitrate,flag)
if not (p/'weights_blob.bin').exists():
    for rate in [8000,16000,48000]:
        for ch in [1,2]:
            pcm(rate,ch,'-16',rate*3)
            opts=[('TRAINING_DATA',['-silk_random_switching',str(n)]) for n in [1,7,31]]
            opts += [('EVAL',flags) for flags in [['-osce_test_bitrate_switching'],['-osce_test_mode_switching'],
                     ['-osce_test_bitrate_switching','-osce_test_mode_switching']]]
            for mode,flags in opts:
                args=['-e','audio',str(rate),str(ch),'24000','-framesize','20',*flags]
                for prefix,extra in [('standard_',[]),('oracle_',['-qext_build'])]:
                    c=subprocess.run([str(p/(prefix+mode)),*args,str(src),str(a)],capture_output=True,timeout=30)
                    d=subprocess.run([str(p/'port'),*args,*extra,str(src),str(b)],capture_output=True,timeout=30)
                    assert c.returncode==d.returncode==0 and c.stdout==d.stdout,(args,prefix,c.stderr,d.stderr)
                    assert a.read_bytes()==b.read_bytes(),(args,prefix)
                    count+=1;exact+=1
    r=random.Random(4)
    pcm(8000,1,'-16',24000)
    args=['-e','audio','8000','1','24000','-framesize','20','-osce_test_bitrate_switching']
    for prefix,extra in [('standard_',[]),('oracle_',['-qext_build'])]:
        c=subprocess.run([str(p/(prefix+'EVAL')),*args,str(src),str(a)],capture_output=True,timeout=30)
        d=subprocess.run([str(p/'port'),*args,*extra,str(src),str(b)],capture_output=True,timeout=30)
        assert c.returncode==d.returncode==0 and a.read_bytes()==b.read_bytes(),(args,prefix,c.stderr,d.stderr)
        count+=1;exact+=1
        x=p/'decoded-a.pcm'
        y=p/'decoded-b.pcm'
        c=subprocess.run([str(p/(prefix+'EVAL')),'-d','8000','1',str(a),str(x)],capture_output=True,timeout=30)
        d=subprocess.run([str(p/'port'),'-d','8000','1',*extra,str(a),str(y)],capture_output=True,timeout=30)
        assert c.returncode==d.returncode==0,(prefix,c.stderr,d.stderr)
        check_pcm(x,y,'-16',prefix)
        count+=1
print(count,'native opus_demo outputs,',exact,'exact,',packet_diffs,'different interoperable packet streams; max pcm error',maxerr,'min snr',round(min_snr,2))
PY
