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
flags=
fixed=
defs=
if [ "${FIXED:-0}" = 1 ]; then flags=-DFIXED_POINT; fixed=FIXED_POINT=1; fi
if [ "${RES24:-0}" = 1 ]; then test "${FIXED:-0}" = 1; defs=ENABLE_RES24; fi
if [ "${RATE96:-0}" = 1 ]; then flags="$flags -DORACLE_RATE96"; defs="$defs ENABLE_QEXT"; fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/encoder_transitions.c" "$tmp/opus/libopus.a" -lm -o "$tmp/encode"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/encoder_transitions.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusEncoder/OpusFixedEncoder/g;s/OpusEncScratch/OpusFixedEncScratch/g' "$tmp/blood/main.blood"
fi
if [ "${RES24:-0}" = 1 ]; then
    sed -i 's/OpusFixedEncoder.new(/OpusFixedEncoder.new_res24(/' "$tmp/blood/main.blood"
fi
if [ "${RATE96:-0}" = 1 ]; then
    sed -i 's/\[8000u64,12000,16000,24000,48000\]/[96000u64]/' "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/encode" < "$tmp/values"
