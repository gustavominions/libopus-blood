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
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights_blob_dred_decode.bin" --model pitchdnn --model fargan --model plc --model dred_rdovae_dec
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$opus/include" -I"$opus/dnn" -I"$opus/celt" "$test_dir/dred_decode.c" "$opus/libopus.a" -lm -o "$tmp/native"
cc -O2 -I"$opus/include" -I"$opus/dnn" -I"$opus/celt" "$test_dir/celt_neural.c" "$opus/libopus.a" -lm -o "$tmp/resample"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_decode.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/native" > records.bin
blood run --release opus.main
cp "$test_dir/celt_neural.blood.in" main.blood
blood run --release opus.main > "$tmp/values"
"$tmp/resample" weights_blob_dred_decode.bin < "$tmp/values"
