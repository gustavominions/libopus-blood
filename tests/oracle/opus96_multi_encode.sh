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
flags='-DENABLE_QEXT -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -DUSE_ALLOCA'
case "${PRECISION:-float}" in
    float) fixed=0; mask=surround_mask ;;
    16) fixed=1; fixed_arg=FIXED_POINT=1; mask=fixed_surround; flags="$flags -DFIXED_POINT" ;;
    24) fixed=1; fixed_arg=FIXED_POINT=1; mask=fixed_surround; flags="$flags -DFIXED_POINT -DENABLE_RES24"; defs="$defs ENABLE_RES24" ;;
    *) exit 2 ;;
esac
make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" ${fixed_arg:-} CDEFINES="$defs" libopus.a
cc -O2 $flags -I"$tmp/native/include" "$test_dir/opus96_multi_encode.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
cc -O2 $flags -DSOURCE96 -I"$tmp/native/include" -I"$tmp/native/celt" -I"$tmp/native/src" "$test_dir/$mask.c" "$tmp/native/libopus.a" -lm -o "$tmp/mask"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/opus96_multi_encode.blood.in" "$tmp/blood/main.blood"
if [ "$fixed" = 1 ]; then sed -i 's/FIXED:bool=false/FIXED:bool=true/' "$tmp/blood/main.blood"; fi
if [ "${PRECISION:-float}" = 24 ]; then sed -i 's/RES24:bool=false/RES24:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/packets"
"$tmp/oracle" < "$tmp/packets"
sed -e 's/\[8000u64,12000,16000,24000,48000\]/[96000u64]/' \
    -e 's/celt_mode_new(48000,960)/celt_mode_new_qext(96000,1920)/' \
    -e 's/celt_fixed_mdct_new(celt_mode_view(mode,CELT_STATIC_MODE_TABLES))/celt_fixed_mdct_new_mode(celt_mode_view(mode,CELT_STATIC_MODE_TABLES),true)/' "$test_dir/$mask.blood.in" > main.blood
blood run --release opus.main > "$tmp/masks"
"$tmp/mask" < "$tmp/masks"
