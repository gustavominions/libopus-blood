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
if [ -n "${FLOAT:-}" ]||[ "${ANALYSIS:-0}" = 1 ]; then sed -i 's/ -DDISABLE_FLOAT_API//; /SILK_SOURCES += $(SILK_SOURCES_FIXED)/a OPUS_SOURCES += $(OPUS_SOURCES_FLOAT)' "$opus/Makefile.unix"; fi
hoa=
if [ "${HOA:-0}" = 1 ]; then hoa=OPUS_AMBISONICS_MAX_ORDER=12; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="ENABLE_OPUS_CUSTOM_API CUSTOM_MODES ${RES24:+ENABLE_RES24} $hoa" libopus.a
flags=
if [ "${ANALYSIS:-0}" = 1 ]; then flags=-DORACLE_ANALYSIS; fi
cc -O2 $flags ${RES24:+-DENABLE_RES24} ${INPUT16:+-DORACLE_INPUT16} -DFIXED_POINT ${FLOAT:+-DORACLE_FLOAT} -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/silk/fixed" -I"$opus/src" "$test_dir/fixed_multi_encode.c" "$opus/libopus.a" -lm -o "$tmp/modes"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/fixed_multi_encode.blood.in" "$tmp/blood/main.blood"
if [ -n "${RES24:-}" ]; then
    sed -i 's/ORACLE_RES24:bool=false/ORACLE_RES24:bool=true/' "$tmp/blood/main.blood"
    if [ -z "${INPUT16:-}" ]; then sed -i 's/ORACLE_INPUT24:bool=false/ORACLE_INPUT24:bool=true/' "$tmp/blood/main.blood"; fi
fi
if [ -n "${FLOAT:-}" ]; then sed -i 's/ORACLE_FLOAT:bool=false/ORACLE_FLOAT:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${ANALYSIS:-0}" = 1 ]; then sed -i 's/ORACLE_ANALYSIS:bool=false/ORACLE_ANALYSIS:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${HOA:-0}" = 1 ]; then sed -i 's/ORACLE_HOA:bool=false/ORACLE_HOA:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/modes" < "$tmp/values"
