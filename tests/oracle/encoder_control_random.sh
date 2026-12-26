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
if [ "${QEXT:-0}" = 1 ]; then test "${RATE96:-0}" = 0; defs="$defs ENABLE_QEXT"; flags="$flags -DENABLE_QEXT"; fi
if [ "${RATE96:-0}" = 1 ]; then defs="$defs ENABLE_QEXT"; flags="$flags -DORACLE_RATE96 -DENABLE_QEXT"; fi
make -s -C "$tmp/opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/opus/include" "$test_dir/encoder_control_random.c" "$tmp/opus/libopus.a" -lm -o "$tmp/encode"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/encoder_control_random.blood.in" "$tmp/blood/main.blood"
if [ "${FIXED:-0}" = 1 ]; then
    sed -i 's/OpusEncoder/OpusFixedEncoder/g;s/OpusEncScratch/OpusFixedEncScratch/g;s/OpusDecoder/OpusFixedDecoder/g;s/OpusScratch/OpusFixedScratch/g' "$tmp/blood/main.blood"
fi
if [ "${RES24:-0}" = 1 ]; then
    sed -i 's/OpusFixedEncoder.new(/OpusFixedEncoder.new_res24(/;s/OpusFixedDecoder.new_rate(/OpusFixedDecoder.new_res24(/' "$tmp/blood/main.blood"
fi
if [ "${RATE96:-0}" = 1 ]; then
    sed -i 's/\[8000u64,12000,16000,24000,48000\]/[96000u64]/;s/RANDOM_QEXT:bool=false/RANDOM_QEXT:bool=true/' "$tmp/blood/main.blood"
fi
if [ "${QEXT:-0}" = 1 ]; then
    sed -i 's/RANDOM_QEXT:bool=false/RANDOM_QEXT:bool=true/' "$tmp/blood/main.blood"
    if [ "${FIXED:-0}" = 1 ]; then
        res24=false
        if [ "${RES24:-0}" = 1 ]; then res24=true; fi
        sed -i "s/OpusFixedEncoder.new[^ (]*(rate,ch,application)/OpusFixedEncoder.new_qext(rate,ch,application,$res24)/;s/OpusFixedDecoder.new[^ (]*(rate,ch)/OpusFixedDecoder.new_qext(rate,ch,$res24)/" "$tmp/blood/main.blood"
    else
        sed -i 's/OpusEncoder.new(rate,ch,/OpusEncoder.new_qext(rate,ch,/;s/OpusDecoder.new_rate(rate,ch)/OpusDecoder.new_qext(rate,ch)/' "$tmp/blood/main.blood"
    fi
fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/encode" < "$tmp/values"
