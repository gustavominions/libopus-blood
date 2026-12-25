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
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="ENABLE_OPUS_CUSTOM_API CUSTOM_MODES" libopus.a
flags=
if [ "${LOOKAHEAD:-0}" = 1 ]; then flags=-DORACLE_LOOKAHEAD; fi
cc -O2 $flags -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/src" -I"$opus/celt" -I"$opus/silk" "$test_dir/fixed_tonality.c" "$opus/libopus.a" -lm -o "$tmp/tonality"
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/float_tonality.blood.in" "$tmp/blood/main.blood"
if [ "${LOOKAHEAD:-0}" = 1 ]; then sed -i 's/ORACLE_LOOKAHEAD:bool=false/ORACLE_LOOKAHEAD:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/tonality" < "$tmp/values"
