#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/native" "$tmp/blood"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
flags=''
if [ "${QEXT:-0}" = 1 ]; then
    defs="$defs ENABLE_QEXT"
    flags=-DENABLE_QEXT
fi
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/native/include" -I"$tmp/native/celt" "$test_dir/celt_float_dynamic_mdct.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/celt_float_dynamic_mdct.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
"$tmp/oracle" > records.bin
blood run --release opus.main
