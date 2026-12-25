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
defs="ENABLE_OPUS_CUSTOM_API CUSTOM_MODES"
if [ "${STANDARD:-0}" != 1 ]; then defs="$defs ENABLE_QEXT"; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
cc -O2 -DORACLE_FLOAT -I"$opus/include" "$test_dir/fixed_opus_encode.c" "$opus/libopus.a" -lm -o "$tmp/encode"
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/float_celt_encode.blood.in" "$tmp/blood/main.blood"
if [ "${SILK:-0}" = 1 ]; then sed -i 's/ORACLE_SILK:bool=false/ORACLE_SILK:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${STANDARD:-0}" = 1 ]||[ "${RATE96:-0}" = 1 ]; then
    sed -i 's/ORACLE_WIDE:bool=false/ORACLE_WIDE:bool=true/' "$tmp/blood/main.blood"
fi
if [ "${RATE96:-0}" = 1 ]; then sed -i 's/ORACLE_RATE96:bool=false/ORACLE_RATE96:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/encode" < "$tmp/values"
