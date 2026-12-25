#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

mkdir "$tmp/opus"
git -C "$opus" archive HEAD | tar -x -C "$tmp/opus"
opus="$tmp/opus"
defs="ENABLE_OPUS_CUSTOM_API CUSTOM_MODES ${RES24:+ENABLE_RES24}"
flags=
float_api=-DDISABLE_FLOAT_API
if [ "${QEXT96:-0}" = 1 ]||[ "${QEXT:-0}" = 1 ]; then defs="$defs ENABLE_QEXT"; fi
if [ "${QEXT:-0}" = 1 ]; then flags=-DORACLE_QEXT; fi
if [ "${ANALYSIS:-0}" = 1 ]||[ "${FLOAT:-0}" = 1 ]; then
    sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$opus/Makefile.unix"
    float_api=
fi
if [ "${ANALYSIS:-0}" = 1 ]; then flags="$flags -DORACLE_ANALYSIS"; fi
if [ "${FLOAT:-0}" = 1 ]; then flags="$flags -DORACLE_FLOAT"; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
cc -O2 $flags ${RES24:+-DENABLE_RES24} -DFIXED_POINT $float_api -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/silk/fixed" -I"$opus/src" "$test_dir/fixed_opus_encode.c" "$opus/libopus.a" -lm -o "$tmp/modes"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/fixed_opus_encode.blood.in" "$tmp/blood/main.blood"
if [ "${QEXT96:-0}" = 1 ]; then sed -i 's/ORACLE_RATE96:bool=false/ORACLE_RATE96:bool=true/;s/\[8000u64,12000,16000,24000,48000\]/[96000u64]/g' "$tmp/blood/main.blood"; fi
if [ -n "${RES24:-}" ]; then sed -i 's/ORACLE_RES24:bool=false/ORACLE_RES24:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${RESTRICTED:-0}" = 1 ]; then sed -i 's/ORACLE_RESTRICTED:bool=false/ORACLE_RESTRICTED:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${QEXT:-0}" = 1 ]; then sed -i 's/ORACLE_QEXT:bool=false/ORACLE_QEXT:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${ANALYSIS:-0}" = 1 ]; then sed -i 's/ORACLE_ANALYSIS:bool=false/ORACLE_ANALYSIS:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${FLOAT:-0}" = 1 ]; then sed -i 's/ORACLE_FLOAT:bool=false/ORACLE_FLOAT:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/modes" < "$tmp/values"
