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
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
opus="$tmp/native"
kind=osce_decode
extra=
defs=-DDISABLE_BBWENET
if [ "${BWE:-0}" = 1 ]; then
    kind=bwe_decode
    extra="--model bbwenet"
    defs=-DENABLE_OSCE_BWE
fi
python3 "$root/tools/pack_models.py" "$model" "$tmp/blood/weights.bin" --model lace --model nolace $extra
tar -xzf "$model" -C "$opus" dnn/lace_data.c dnn/lace_data.h dnn/nolace_data.c dnn/nolace_data.h dnn/bbwenet_data.c dnn/bbwenet_data.h
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(OSCE_SOURCES)' "$opus/Makefile.unix"
sed -i "/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_OSCE $defs -DUSE_WEIGHTS_FILE -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc" "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$opus/include" -I"$opus/src" -I"$opus/celt" "$test_dir/$kind.c" "$opus/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/$kind.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/oracle" weights.bin > records.bin
blood run --release opus.main
