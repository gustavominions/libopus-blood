#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
test "$(sha256sum "$model" | cut -d' ' -f1)" = a5177ec6fb7d15058e99e57029746100121f68e4890b1467d4094aa336b6013e
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
opus="$tmp/native"
python3 "$root/tools/pack_models.py" "$model" "$tmp/weights.bin" --model pitchdnn
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
# only pin randomness, bound the run and avoid fclose(null).
sed 's/srand(getpid());/srand((unsigned)strtoul(getenv("DUMP_DATA_SEED"),NULL,10));/;s/seed = getpid();/seed = (unsigned)strtoul(getenv("DUMP_DATA_SEED"),NULL,10);/;s/maxCount = 20000;/maxCount = atoi(getenv("DUMP_DATA_COUNT"));/;s/fclose(f2);/if (f2) fclose(f2);/;s/rir_id = rand()%rirs.nb_rirs;/rir_id = rand()%rirs.nb_rirs; fprintf(stderr,"rir=%d\\n",rir_id);/' "$opus/dnn/dump_data.c" > "$tmp/oracle.c"
cc -O2 -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -DOPUS_BUILD -DUSE_ALLOCA \
    -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I"$opus" -I"$opus/include" -I"$opus/celt" -I"$opus/dnn" -I"$opus/silk" -I"$opus/src" \
    "$tmp/oracle.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
mkdir "$tmp/blood/tools"
cp "$root/tools/dump_data.blood" "$root/tools/compare_fft.blood" "$tmp/blood/tools/"
(cd "$tmp/blood"; blood build --release opus.tools.dump_data.main -o "$tmp/port")
python3 - "$tmp" <<'PY'
import os
import pathlib
import random
import statistics
import struct
import subprocess
import sys
import time

p = pathlib.Path(sys.argv[1])
rng = random.Random(1148)
for name in ('speech', 'noise'):
    data = [rng.randrange(-12000, 12000) for _ in range(650000)]
    if name == 'speech':
        data = [int(x * (i % 8000) / 8000) for i, x in enumerate(data)]
    (p / (name + '.pcm')).write_bytes(struct.pack('<%dh' % len(data), *data))
h = [0.0] * 16000
for i, v in [(0, 1.0), (24, .15), (350, -.2), (1100, .12), (4100, -.03)]:
    h[i] = v
(p / 'rir.f32').write_bytes(struct.pack('<16000f', *h))
(p / 'rir.txt').write_text(str(p / 'rir.f32') + '\n')
total = pcm_total = reverb = 0

def compare(mode, seed, count, bench=False):
    global total, pcm_total, reverb
    args = [str(p / 'speech.pcm')]
    if mode == 'ptrain':
        args.insert(0, str(p / 'noise.pcm'))
    if mode == 'train':
        args = [str(p / 'noise.pcm'), str(p / 'rir.txt'), *args]
    env = dict(os.environ, DUMP_DATA_SEED=str(seed), DUMP_DATA_COUNT=str(count))
    outputs = [None, None]
    times = [[], []]
    for trial in range(5 if bench else 1):
        for index in (trial % 2, 1 - trial % 2):
            exe = ('oracle', 'port')[index]
            f = p / (exe + '.f32')
            pcm = p / (exe + '.pcm')
            cmd = [str(p / exe), '-' + mode, *args, str(f)]
            if mode in ('train', 'btrain'):
                cmd.append(str(pcm))
            if index:
                cmd.append(str(p / 'weights.bin'))
            before = os.times()
            run = subprocess.run(cmd, env=env, capture_output=True, check=True)
            after = os.times()
            times[index].append(1000 * (after.children_user - before.children_user + after.children_system - before.children_system))
            output = (f.read_bytes(), pcm.read_bytes() if mode in ('train', 'btrain') else b'')
            if outputs[index] is not None:
                assert outputs[index] == output
            outputs[index] = output
            if not index and not trial:
                reverb += run.stderr.count(b'rir=')
    assert outputs[0] == outputs[1], (mode, seed)
    total += len(outputs[0][0])
    pcm_total += len(outputs[0][1])
    if bench:
        c, b = (statistics.median(t) for t in times)
        print(f'{mode}: native {c:.2f} ms, blood {b:.2f} ms, identical output')
    else:
        print(f'{mode} seed {seed}: exact {len(outputs[0][0])} feature bytes')

for mode, seeds in [('test', [123]), ('btest', [123]), ('ptest', [123]), ('btrain', [123, 8]),
                    ('ptrain', [123, 3]), ('train', [3, 6, 7, 123])]:
    for seed in seeds:
        compare(mode, seed, 2, os.getenv('BENCH') == '1')
assert reverb > 0
print(f'{total} feature bytes and {pcm_total} pcm bytes exact; {reverb} reverb cases')
PY
