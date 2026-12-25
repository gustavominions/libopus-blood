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
defs='ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
precision='-DFIXED_POINT'
if [ "${RES24:-1}" = 1 ]; then
    defs="$defs ENABLE_RES24"
    precision="$precision -DENABLE_RES24"
fi
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
for source in 48 96; do
    flags=''
    if [ "$source" = 96 ]; then flags='-DSOURCE96'; fi
    if [ "${IGNORE_EXTENSIONS:-0}" = 1 ]; then flags="$flags -DIGNORE_EXTENSIONS"; fi
    cc -O2 $precision -DENABLE_QEXT -DOUTPUT96 $flags -I"$tmp/native/include" "$test_dir/qext_decode.c" "$tmp/native/libopus.a" -lm -o "$tmp/source$source"
done
cc -O2 $precision -DENABLE_QEXT -I"$tmp/native/include" "$test_dir/qext_custom_decode.c" "$tmp/native/libopus.a" -lm -o "$tmp/custom"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cd "$tmp/blood"
cp "$test_dir/qext96_fixed_decode.blood.in" main.blood
if [ "${RES24:-1}" = 0 ]; then sed -i 's/let res24=true/let res24=false/' main.blood; fi
if [ "${IGNORE_EXTENSIONS:-0}" = 1 ]; then sed -i 's/let test_ignore=false/let test_ignore=true/' main.blood; fi
for source in 48 96; do
    "$tmp/source$source" > records.bin
    blood run --release opus.main
done
cp "$test_dir/qext_custom_fixed_decode.blood.in" main.blood
if [ "${RES24:-1}" = 0 ]; then sed -i 's/let res24=true/let res24=false/' main.blood; fi
"$tmp/custom" > records.bin
blood run --release opus.main
