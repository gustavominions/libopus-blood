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
opus="$tmp/opus"
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_dred_stream.bin" --model pitchdnn --model dred_rdovae_enc
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
flags=
if [ "${QEXT:-0}" = 1 ]; then flags=-DENABLE_QEXT; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="${flags#-D}" libopus.a
cc -O2 $flags -I"$opus/include" -I"$opus/src" -I"$opus/celt" "$test_dir/dred_packet.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_packet.blood.in" "$tmp/blood/main.blood"
if [ "${QEXT:-0}" = 1 ]; then sed -i 's/ORACLE_QEXT:bool=false/ORACLE_QEXT:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/native" < "$tmp/values"
