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
native=${NATIVE:-scalar}
bench=${BENCH:-codec}
flags=-O2
defs=
case "$bench" in
    codec|multistream) ;;
    surround|surround_decode) defs=ENABLE_QEXT ;;
    bundled) test "${FIXED:-0}" = 1 ;;
    reset) ;;
    projection|projection_shared) defs=OPUS_AMBISONICS_MAX_ORDER=12 ;;
    *) echo "bench must be codec, projection, projection_shared, multistream, surround, surround_decode, bundled or reset" >&2; exit 1 ;;
esac
if [ "${RECOVERY:-0}" = 1 ]; then test "$bench" = projection || test "$bench" = multistream; fi
if [ "$bench" = projection_shared ]; then
    test "${FIXED:-0}" = 0
fi
fixture="$bench"
if [ "${QEXT_LOSS:-0}" != 0 ]; then test "${QEXT_MATRIX:-0}" = 1; fi
if [ "${DECODE_MATRIX:-0}" = 1 ]; then
    test "${CELT_MATRIX:-0}" = 1 || test "${QEXT_MATRIX:-0}" = 1
fi
if [ "${QEXT_MATRIX:-0}" = 1 ]; then test "${QEXT96:-0}" = 1; test "$bench" = codec; fi
if [ "${CELT_MATRIX:-0}" = 1 ]; then
    test "$bench" = codec; test "${QEXT96:-0}" = 0; fixture=qext96
fi
if [ "${QEXT96:-0}" = 1 ]; then
    test "$bench" = codec || test "$bench" = reset
    defs="$defs ENABLE_QEXT"
    if [ "$bench" = codec ]; then fixture=qext96; fi
fi
if [ "${QEXT48:-0}" = 1 ]; then
    test "$bench" = multistream || test "$bench" = projection
    test "${QEXT96:-0}" = 0
    defs="$defs ENABLE_QEXT"
fi
if [ "${QEXT_ACTIVE:-0}" = 1 ]; then
    test "${QEXT48:-0}" = 1
fi
case "$native" in
    scalar)
        if [ "${QEXT96:-0}" = 1 ] || [ "${CELT_MATRIX:-0}" = 1 ]; then
            sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__' "$tmp/opus/Makefile.unix"
        fi
        ;;
    tuned|avx2)
        flags="-O3 -march=native -ffp-contract=off"
        sed -i "s/CFLAGS  += -O2 -g/CFLAGS  += $flags -g/" "$tmp/opus/Makefile.unix"
        ;;
    *) echo "native must be scalar, tuned or avx2" >&2; exit 1 ;;
esac
if [ "$native" = avx2 ]; then
    test "$(uname -m)" = x86_64
    grep -qw avx2 /proc/cpuinfo
    grep -qw fma /proc/cpuinfo
    defs="$defs OPUS_X86_MAY_HAVE_SSE OPUS_X86_MAY_HAVE_SSE2 OPUS_X86_MAY_HAVE_SSE4_1 OPUS_X86_MAY_HAVE_AVX2 OPUS_X86_PRESUME_SSE OPUS_X86_PRESUME_SSE2 OPUS_X86_PRESUME_SSE4_1 OPUS_X86_PRESUME_AVX2"
    sed -i 's/^CINCLUDES = /CINCLUDES = . /;s/^SRCS_C = .*/& $(CELT_SOURCES_SSE) $(CELT_SOURCES_SSE2) $(CELT_SOURCES_SSE4_1) $(CELT_SOURCES_AVX2) $(SILK_SOURCES_SSE4_1) $(SILK_SOURCES_AVX2)/' "$tmp/opus/Makefile.unix"
    if [ "${FIXED:-0}" = 1 ]; then
        sed -i 's/^SRCS_C = .*/& $(SILK_SOURCES_FIXED_SSE4_1)/' "$tmp/opus/Makefile.unix"
    else
        sed -i 's/^SRCS_C = .*/& $(SILK_SOURCES_FLOAT_AVX2)/' "$tmp/opus/Makefile.unix"
    fi
fi
if [ "${FIXED:-0}" = 1 ]; then
    defs="$defs ENABLE_RES24"
    sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$tmp/opus/Makefile.unix"
    make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
else
    make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
fi
source="$test_dir/${fixture}_bench.c"
if [ "${VBR:-0}" = 1 ]; then
    test "$bench" = projection || test "$bench" = projection_shared || test "$bench" = multistream
    sed 's/OPUS_SET_VBR(0)/OPUS_SET_VBR(1)/' "$source" >"$tmp/vbr_bench.c"
    source="$tmp/vbr_bench.c"
fi
if [ "${MIXED:-0}" = 1 ]; then
    test "$bench" = multistream
    flags="$flags -DORACLE_MIXED"
fi
if [ "${QEXT_ACTIVE:-0}" = 1 ]; then flags="$flags -DORACLE_QEXT_ACTIVE"; fi
cc $flags -I"$tmp/opus/include" -I"$tmp/opus/src" -I"$tmp/opus/celt" -I"$tmp/opus/silk" "$source" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
if [ "$bench" = projection_shared ] && [ "$native" = avx2 ]; then
    mkdir "$tmp/ref"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/ref"
    sed -i "s/CFLAGS  += -O2 -g/CFLAGS  += $flags -g/" "$tmp/ref/Makefile.unix"
    make -s -C "$tmp/ref" -f Makefile.unix -j"${JOBS:-4}" CDEFINES=OPUS_AMBISONICS_MAX_ORDER=12 libopus.a
    cc $flags -I"$tmp/ref/include" -I"$tmp/ref/src" -I"$tmp/ref/celt" -I"$tmp/ref/silk" "$source" "$tmp/ref/libopus.a" -lm -o "$tmp/reference"
fi
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/${fixture}_bench.blood.in" "$tmp/blood/main.blood"
if [ "${MIXED:-0}" = 1 ]; then sed -i 's/let coupled=0u64/let coupled=channels\/4/' "$tmp/blood/main.blood"; fi
if [ "${VBR:-0}" = 1 ]; then sed -i 's/vbr:false/vbr:true/' "$tmp/blood/main.blood"; fi
if [ "${FIXED:-0}" = 1 ]; then
    case "$bench" in
        codec|reset) sed -i 's/OpusEncoder.new(/OpusFixedEncoder.new_res24(/;s/OpusDecoder.new_rate(/OpusFixedDecoder.new_res24(/;s/OpusEncoder.new_qext(rate,ch,app)/OpusFixedEncoder.new_qext(rate,ch,app,true)/;s/OpusDecoder.new_qext(rate,ch)/OpusFixedDecoder.new_qext(rate,ch,true)/;s/OpusEncScratch/OpusFixedEncScratch/;s/OpusScratch/OpusFixedScratch/' "$tmp/blood/main.blood" ;;
        surround_decode) sed -i 's/OpusMultiDecoder.new_surround(rate,ch,1)/OpusFixedMultiDecoder.new_surround_qext(rate,ch,1,true)/' "$tmp/blood/main.blood" ;;
        surround) sed -i 's/OpusMultiEncoder.new_surround(rate,ch,1,.LowDelay)/OpusFixedMultiEncoder.new_surround_qext(rate,ch,1,.LowDelay,true)/' "$tmp/blood/main.blood" ;;
        multistream) sed -i 's/OpusMultiEncoder.new(/OpusFixedMultiEncoder.new_res24(/;s/OpusMultiDecoder.new_rate(/OpusFixedMultiDecoder.new_res24(/' "$tmp/blood/main.blood" ;;
        projection) sed -i 's/OpusProjectionEncoder.new_extended/OpusFixedProjectionEncoder.new_extended_res24/;s/OpusProjectionDecoder.new_extended/OpusFixedProjectionDecoder.new_extended_res24/' "$tmp/blood/main.blood" ;;
    esac
fi
if [ "${QEXT48:-0}" = 1 ]; then
    if [ "${FIXED:-0}" = 1 ]; then
        case "$bench" in
            multistream) sed -i 's/OpusFixedMultiEncoder.new_res24(48000,channels,channels-coupled,coupled,mapping,.LowDelay)/OpusFixedMultiEncoder.new_qext(48000,channels,channels-coupled,coupled,mapping,.LowDelay,true)/;s/OpusFixedMultiDecoder.new_res24(48000,channels,channels-coupled,coupled,mapping)/OpusFixedMultiDecoder.new_qext(48000,channels,channels-coupled,coupled,mapping,true)/' "$tmp/blood/main.blood" ;;
            projection) sed -i 's/OpusFixedProjectionEncoder.new_extended_res24(48000,channels,.LowDelay)/OpusFixedProjectionEncoder.new_extended_qext(48000,channels,.LowDelay,true)/;s/OpusFixedProjectionDecoder.new_extended_res24(48000,channels)/OpusFixedProjectionDecoder.new_extended_qext(48000,channels,true)/' "$tmp/blood/main.blood" ;;
        esac
        if [ "${QEXT_ACTIVE:-0}" = 0 ]; then sed -i '/let dec=match/a\    if !enc.set_qext(false) {return 2}' "$tmp/blood/main.blood"; fi
    else
        case "$bench" in
            multistream) sed -i 's/OpusMultiEncoder.new(/OpusMultiEncoder.new_qext(/;s/OpusMultiDecoder.new_rate(/OpusMultiDecoder.new_qext(/' "$tmp/blood/main.blood" ;;
            projection) sed -i 's/OpusProjectionEncoder.new_extended(/OpusProjectionEncoder.new_extended_qext(/;s/OpusProjectionDecoder.new_extended(/OpusProjectionDecoder.new_extended_qext(/' "$tmp/blood/main.blood" ;;
        esac
        if [ "${QEXT_ACTIVE:-0}" = 0 ]; then sed -i '/let dec=match/a\    enc.set_qext(false)' "$tmp/blood/main.blood"; fi
    fi
    if [ "${QEXT_ACTIVE:-0}" = 1 ]; then sed -i 's/channels\*32000/channels*128000/' "$tmp/blood/main.blood"; fi
fi
if [ "${BLOOD_PARALLEL:-0}" = 1 ]; then
    test "$bench" = projection || test "$bench" = projection_shared || test "$bench" = multistream || test "$bench" = bundled || test "$bench" = surround || test "$bench" = surround_decode
    sed -i 's/pub fn main()/priv fn run()/;s/std.sys.Env}/std.sys.Env,std.tasks.Tasks}/;s/dec.decode_float(/dec.decode_float_parallel(/;s/dec.decode24(/dec.decode24_parallel(/;s/dec.decode(/dec.decode_parallel(/;s/dec.decode_fec_float(/dec.decode_fec_float_parallel(/;s/dec.decode_fec24(/dec.decode_fec24_parallel(/;s/dec.decode_fec(/dec.decode_fec_parallel(/;s/enc.encode_float(/enc.encode_float_parallel(/;s/enc.encode24(/enc.encode24_parallel(/;s/enc.encode(/enc.encode_parallel(/;s/enc.encode_into(/enc.encode_parallel_into(/;s/enc.encode24_into(/enc.encode24_parallel_into(/;s/enc.encode_float_into(/enc.encode_float_parallel_into(/' "$tmp/blood/main.blood"
    printf '\npub fn main()->u8 needs {std.sys.Stdio,std.sys.Env} fails {std.sys.IoError} {provide {std.tasks.PoolTasks} {run()?}}\n' >> "$tmp/blood/main.blood"
fi
if [ "${BLOOD_PGO:-0}" = 1 ]; then
    test "$bench" = codec
    mkdir "$tmp/profile"
    (cd "$tmp/blood"; blood build opus.main --release --pgo="generate=$tmp/profile" -o "$tmp/train")
    export LLVM_PROFILE_FILE="$tmp/profile/%p.profraw"
    if [ "${QEXT96:-0}" = 1 ]; then
        "$tmp/train" celt96 encode 2.5 impulse >/dev/null
        "$tmp/train" celt96 encode 10 ramp >/dev/null
        "$tmp/train" celt96 encode 20 noise >/dev/null
        "$tmp/train" celt96 decode 2.5 ramp >/dev/null
        "$tmp/train" celt96 decode 10 noise >/dev/null
        "$tmp/train" celt96 decode 20 impulse >/dev/null
    elif [ "${CELT_MATRIX:-0}" = 1 ]; then
        "$tmp/train" celt48 encode 2.5 noise 48000 2 512000 0 >/dev/null
        "$tmp/train" celt48 encode 20 impulse 48000 2 256000 9 >/dev/null
        "$tmp/train" celt48 decode 10 ramp 48000 1 128000 0 >/dev/null
    else
        for mode in silk hybrid celt; do
            "$tmp/train" "$mode" encode >/dev/null
            "$tmp/train" "$mode" decode >/dev/null
        done
    fi
    "${LLVM_PROFDATA:-llvm-profdata}" merge -o "$tmp/profile/merged.profdata" "$tmp/profile/"*.profraw
    unset LLVM_PROFILE_FILE
    (cd "$tmp/blood"; blood build opus.main --release --pgo="use=$tmp/profile/merged.profdata" -o "$tmp/port")
else
    (cd "$tmp/blood"; blood build opus.main --release -o "$tmp/port")
fi
python3 - "$tmp" "$native" "$bench" <<'PY'
import os
from pathlib import Path
import statistics
import struct
import subprocess
import sys
import time
import resource

root, native_mode, bench = sys.argv[1:]
cpu = os.environ.get("CPU")
prefix = ["taskset", "-c", cpu] if cpu else []
repeats = int(os.environ.get("REPEATS", "5"))
if repeats < 3:
    raise SystemExit("use at least three repeats")

print(f"native build: {native_mode}, fixed: {os.environ.get('FIXED', '0')}, blood parallel: {os.environ.get('BLOOD_PARALLEL', '0')}, vbr: {os.environ.get('VBR', '0')}, qext96: {os.environ.get('QEXT96', '0')}, qext matrix: {os.environ.get('QEXT_MATRIX', '0')}, decode matrix: {os.environ.get('DECODE_MATRIX', '0')}, celt matrix: {os.environ.get('CELT_MATRIX', '0')}, qext loss: {os.environ.get('QEXT_LOSS', '0')}, qext48: {os.environ.get('QEXT48', '0')}, qext active: {os.environ.get('QEXT_ACTIVE', '0')}, blood pgo: {os.environ.get('BLOOD_PGO', '0')}, blood cpu: {os.environ.get('BLOOD_CPU', 'default')}, recovery: {os.environ.get('RECOVERY', '0')}, mixed: {os.environ.get('MIXED', '0')}", flush=True)
print("mode action format frames native_ms blood_ms blood/native checksum native_cpu_ms blood_cpu_ms cpu_ratio", flush=True)
if bench == "codec" and os.environ.get("QEXT96") == "1":
    if os.environ.get("QEXT_MATRIX") == "1":
        profiles = (
            (48000, 2, "2.5", 512000, "noise"),
            (48000, 2, "10", 512000, "noise"),
            (48000, 2, "20", 512000, "impulse"),
            (96000, 2, "2.5", 256000, "noise"),
            (96000, 2, "2.5", 512000, "noise"),
            (96000, 2, "5", 512000, "noise"),
            (96000, 2, "10", 256000, "impulse"),
            (96000, 2, "10", 512000, "noise"),
            (96000, 2, "20", 256000, "noise"),
            (96000, 2, "20", 512000, "noise"),
            (96000, 2, "20", 512000, "impulse"),
            (96000, 1, "20", 256000, "noise"),
        )
        loss = int(os.environ.get("QEXT_LOSS", "0"))
        if not 0 <= loss <= 100:
            raise SystemExit("QEXT_LOSS must be between 0 and 100")
        action = "decode" if os.environ.get("DECODE_MATRIX") == "1" else "encode"
        cases = [("celt96", action, f"{d}/{signal}/{rate}/{ch}/{bps}/9/{loss}") for rate, ch, d, bps, signal in profiles]
    else:
        cases = [("celt96", a, d + "/" + s) for a in ("encode", "decode") for d, s in (("2.5", "noise"), ("10", "impulse"), ("20", "noise"), ("20", "ramp"))]
elif bench == "codec" and os.environ.get("CELT_MATRIX") == "1":
    profiles = (
        (2, "2.5", 64000, 0, "noise"),
        (2, "2.5", 128000, 0, "noise"),
        (2, "2.5", 256000, 0, "noise"),
        (2, "2.5", 512000, 0, "noise"),
        (2, "2.5", 512000, 0, "impulse"),
        (2, "2.5", 64000, 9, "noise"),
        (2, "2.5", 512000, 9, "noise"),
        (2, "5", 64000, 0, "ramp"),
        (2, "10", 128000, 0, "noise"),
        (2, "10", 512000, 9, "noise"),
        (2, "20", 128000, 0, "noise"),
        (2, "20", 512000, 9, "impulse"),
        (1, "2.5", 128000, 0, "noise"),
        (1, "20", 128000, 0, "noise"),
    )
    if os.environ.get("DECODE_MATRIX") == "1":
        cases = [("celt48", "decode", f"{d}/{signal}/48000/{ch}/{bps}/{co}") for ch, d, bps, co, signal in profiles]
    else:
        cases = [("celt48", "encode", f"{d}/{signal}/48000/{ch}/{bps}/{co}") for ch, d, bps, co, signal in profiles]
        cases += [("celt48", "decode", f"{d}/{signal}/48000/{ch}/{bps}/{co}") for ch, d, bps, co, signal in (profiles[1], profiles[4], profiles[11], profiles[13])]
elif bench == "reset":
    profiles = ("96000",) if os.environ.get("QEXT96") == "1" else ("16000", "48000")
    for rate in profiles:
        Path(root,f"packet-{rate}").write_bytes(subprocess.check_output([f"{root}/native",rate,"packet"]))
    cases = [(p, a, "16") for p in profiles for a in ("decode", "reset")]
elif bench == "surround_decode":
    cases = [
        ("6/48000", "60/normal", "16"),
        ("8/48000", "10/normal", "16"),
        ("8/48000", "20/normal", "16"),
        ("8/48000", "60/normal", "float"),
        ("8/96000", "20/normal", "24"),
        ("8/96000", "120/normal", "16"),
        ("8/48000", "20/loss", "16"),
        ("8/96000", "120/loss", "24"),
    ]
elif bench == "surround":
    cases = [
        ("6/48000", "20/vbr", "16"),
        ("8/48000", "2.5/vbr", "16"),
        ("8/96000", "5/vbr", "16"),
        ("8/48000", "10/vbr", "16"),
        ("8/48000", "20/vbr", "16"),
        ("8/48000", "60/vbr", "16"),
        ("8/48000", "120/cbr", "24"),
        ("8/96000", "20/vbr", "float"),
        ("8/96000", "120/vbr", "16"),
    ]
elif bench == "bundled":
    cases = [(p, a, "24") for p in ("8", "12", "16", "32") for a in ("10", "20", "40")]
elif bench == "projection_shared":
    profile = "sequence" if os.environ.get("PROJECTION_SEQUENCE") == "1" else "large"
    cases = [(profile, "decode", f) for f in ("16", "24", "float")]
    shared_impl = "reference" if native_mode == "avx2" else "native"
    shared_corpus = subprocess.check_output(prefix + [f"{root}/{shared_impl}", profile, "packet", "16"])
    _, _, size, packets = struct.unpack_from("<4I", shared_corpus)
    pos = 16 + size
    unique = set()
    for _ in range(packets):
        length, = struct.unpack_from("<I", shared_corpus, pos)
        pos += 4
        unique.add(shared_corpus[pos:pos + length])
        pos += length
    if packets != (32 if profile == "sequence" else 1) or len(unique) != packets or pos != len(shared_corpus):
        raise SystemExit("invalid shared corpus")
    print(f"shared corpus: {packets} distinct packets", flush=True)
elif bench == "codec":
    cases = [(p, a, "-") for p in ("silk", "hybrid", "celt") for a in ("encode", "decode")]
else:
    actions = ("loss", "fec_fallback") if os.environ.get("RECOVERY") == "1" else ("encode", "decode")
    profiles = ("small", "compact", "medium", "large") if os.environ.get("COMPACT") == "1" else ("small", "medium", "large")
    cases = [(p, a, f) for p in profiles for a in actions for f in ("16", "24", "float")]
for profile, action, fmt in cases:
    values = {"native": [], "port": []}
    cpu_values = {"native": [], "port": []}
    digest = {}
    args = [profile, action] if bench in ("codec", "bundled", "reset") else [profile, action, fmt]
    packet_data = None
    if bench == "projection_shared":
        packet_data = shared_corpus
        verify = [profile, "verify", fmt]
        checks = [subprocess.check_output(prefix + [f"{root}/{impl}"] + verify, input=packet_data) for impl in (shared_impl, "port")]
        if checks[0] != checks[1]:
            raise SystemExit(f"full pcm mismatch: {profile} {fmt}")
        print(f"verified {shared_impl} full pcm/range digest: {profile} {fmt} 32 frames", flush=True)
        if native_mode == "avx2":
            avx = subprocess.check_output(prefix + [f"{root}/native"] + verify, input=packet_data)
            if avx.split()[1] != checks[0].split()[1]:
                raise SystemExit(f"avx2 range mismatch: {profile} {fmt}")
            print(f"avx2 full pcm/range digest: {'exact' if avx == checks[0] else 'range-only'}", flush=True)
            shared_expected = subprocess.check_output(prefix + [f"{root}/reference"] + args, input=packet_data).decode().strip()
    if bench in ("surround", "surround_decode"):
        args = profile.split("/") + action.split("/") + [fmt]
        if bench == "surround_decode":
            packet_args = args.copy()
            packet_args[3] = "packet"
            packet_data = subprocess.check_output([f"{root}/native"] + packet_args)
    if bench == "reset":
        args += [f"{root}/packet-{profile}"]
    if profile in ("celt96", "celt48"):
        args += fmt.split("/")
        if action == "decode":
            packet_args = args.copy()
            packet_args[1] = "packet"
            packet_data = subprocess.check_output([f"{root}/native"] + packet_args)
            args[1] = "decode_packet"
    for i in range(repeats):
        for impl in (("native", "port") if i % 2 == 0 else ("port", "native")):
            usage = resource.getrusage(resource.RUSAGE_CHILDREN)
            start_cpu = usage.ru_utime + usage.ru_stime
            start = time.perf_counter()
            cmd = prefix + [f"{root}/{impl}"] + args
            out = subprocess.check_output(cmd, input=packet_data).decode().strip()
            values[impl].append((time.perf_counter() - start) * 1000)
            usage = resource.getrusage(resource.RUSAGE_CHILDREN)
            cpu_values[impl].append((usage.ru_utime + usage.ru_stime - start_cpu) * 1000)
            if impl in digest and digest[impl] != out:
                raise SystemExit("unstable checksum")
            digest[impl] = out
    exact = digest["native"] == digest["port"]
    status = "exact" if exact else "different"
    if bench == "projection_shared" and native_mode == "avx2" and digest["port"] != shared_expected:
        raise SystemExit(f"shared reference mismatch: {profile} {fmt}")
    if (bench in ("surround", "surround_decode") or (bench == "projection_shared" and native_mode == "avx2")) and not exact and digest["native"].split()[1:] == digest["port"].split()[1:]:
        status = "range-only"
    if bench == "reset" and digest["native"].split()[0] != digest["port"].split()[0]:
        raise SystemExit(f"duration/range mismatch: {profile} {action}")
    if not exact and native_mode != "avx2" and status != "range-only":
        raise SystemExit(f"checksum mismatch: {profile} {action} {fmt}")
    if bench == "codec":
        expected = {"silk": (64, 0, 0), "hybrid": (0, 64, 0), "celt": (0, 0, 64), "celt96": (0, 0, 64), "celt48": (0, 0, 64)}[profile]
        for value in digest.values():
            if tuple(map(int, value.split()[1:])) != expected:
                raise SystemExit("unexpected codec mode")
        frames = 2048 if action == "encode" else 16384
    elif bench == "surround_decode":
        frames = 2048 if int(action.split("/")[0]) <= 20 else 512
    elif bench == "surround":
        duration = float(action.split("/")[0])
        frames = 2048 if duration <= 5 else 1024 if duration <= 20 else 160
    elif bench == "projection_shared":
        frames = 128
    elif bench == "bundled":
        frames = 512
    elif bench == "reset":
        frames = 65536 if action == "reset" else 4096
    else:
        frames = {"small": 512, "compact": 512, "medium": 128, "large": 32}[profile]
    native, port = (statistics.median(values[k]) for k in ("native", "port"))
    native_cpu, port_cpu = (statistics.median(cpu_values[k]) for k in ("native", "port"))
    print(f"{profile} {action} {fmt} {frames} {native:.2f} {port:.2f} {port/native:.3f} {status} {native_cpu:.2f} {port_cpu:.2f} {port_cpu/native_cpu:.3f}", flush=True)
PY
