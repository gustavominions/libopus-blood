#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
model=$(realpath "${2:?pass the pinned model archive}")
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
printf '%s  %s\n' a5177ec6fb7d15058e99e57029746100121f68e4890b1467d4094aa336b6013e "$model" | sha256sum -c -
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/opus" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
tar -xzf "$model" -C "$opus" --wildcards 'dnn/*.c' 'dnn/*.h'
sed -i '/^include opus_sources.mk/a include lpcnet_sources.mk\nOPUS_SOURCES += $(DNN_SOURCES) $(DEEP_PLC_SOURCES) $(DRED_SOURCES)' "$opus/Makefile.unix"
sed -i '/^CFLAGS := -DUSE_ALLOCA/a CFLAGS += -DENABLE_DRED -DENABLE_DEEP_PLC -DDISABLE_DEBUG_FLOAT -DHAVE_LRINTF -U__SSE__ -U__SSE2__ -U__AVX__ -U__AVX2__ -I. -Idnn -Isrc' "$opus/Makefile.unix"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" libopus.a
cc -O2 -I"$opus/include" -I"$opus/src" -I"$opus/celt" -I"$opus/dnn" -DENABLE_DRED "$test_dir/dred_mutation.c" "$opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/dred_mutation.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
if [ "${ASAN:-0}" = 1 ]; then
    blood build --release --asan opus.main -o "$tmp/port"
    ASAN_OPTIONS=detect_leaks=0 "$tmp/port" > "$tmp/values"
else
    blood run --release opus.main > "$tmp/values"
fi
"$tmp/native" < "$tmp/values"
