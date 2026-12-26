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
defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
flags=''
if [ "${QEXT:-0}" = 1 ]; then
    defs="$defs ENABLE_QEXT ENABLE_RES24"
    flags="-DENABLE_QEXT -DENABLE_RES24"
fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES="$defs" libopus.a
cc -O2 $flags -DFIXED_POINT -DDISABLE_FLOAT_API -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" "$test_dir/fixed_mdct.c" "$opus/libopus.a" -lm -o "$tmp/modes"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
if [ "${QEXT:-0}" = 1 ]; then
    sed 's/celt_fixed_mdct_new(celt_mode_view(mode,CELT_STATIC_MODE_TABLES))/celt_fixed_mdct_new_mode(celt_mode_view(mode,CELT_STATIC_MODE_TABLES),true)/' "$test_dir/fixed_mdct.blood.in" > "$tmp/blood/main.blood"
else
    cp "$test_dir/fixed_mdct.blood.in" "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/modes" < "$tmp/values"
