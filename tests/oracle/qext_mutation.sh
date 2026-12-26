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
flags=-DENABLE_QEXT
defs='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
fixed=
if [ "${FIXED:-0}" = 1 ]; then
    flags="$flags -DFIXED_POINT"
    fixed=FIXED_POINT=1
fi
if [ "${RES24:-0}" = 1 ]; then
    test "${FIXED:-0}" = 1
    flags="$flags -DENABLE_RES24"
    defs="$defs ENABLE_RES24"
fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/qext_mutation.c" "$tmp/opus/libopus.a" -lm -o "$tmp/native"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/qext_mutation.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusEncoder.new(/OpusFixedEncoder.new(/;s/OpusDecoder.new_rate(/OpusFixedDecoder.new_rate(/;s/OpusEncScratch.new()/OpusFixedEncScratch.new()/;s/OpusScratch.new()/OpusFixedScratch.new()/;s/let decoded=\[0f32;23040\]/let decoded=[0i16;23040]/;s/decoded.fill(-12345.0)/decoded.fill(-12345)/;s/d.decode_float(/d.decode(/;/for v in decoded\[\.\.end\]/d;s/decoded\[end\]!= -12345.0/decoded[end]!= -12345/' "$tmp/blood/main.blood"
fi
if [ "${RES24:-0}" = 1 ]; then
    sed -i 's/OpusFixedEncoder.new(/OpusFixedEncoder.new_res24(/;s/OpusFixedDecoder.new_rate(/OpusFixedDecoder.new_res24(/;s/let decoded=\[0i16;23040\]/let decoded=[0i32;23040]/;s/d.decode(/d.decode24(/' "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
if [ "${ASAN:-0}" = 1 ]; then
    blood build opus.main --release --asan -o "$tmp/port"
else
    blood build opus.main --release -o "$tmp/port"
fi
"$tmp/port" > "$tmp/mutations"
"$tmp/native" < "$tmp/mutations"
