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
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES='OPUS_AMBISONICS_MAX_ORDER=12' libopus.a
flags=
if [ "${VBR:-0}" = 1 ]; then flags=-DORACLE_VBR; fi
cc -O2 $flags -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" \
    -I"$opus/silk" -I"$opus/src" "$test_dir/projection_decode.c" "$opus/libopus.a" -lm -o "$tmp/multi"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/projection_hoa.blood.in" "$tmp/blood/main.blood"
if [ "${VBR:-0}" = 1 ]; then sed -i 's/vbr: false/vbr: true/' "$tmp/blood/main.blood"; fi
if [ "${BLOOD_PARALLEL:-0}" = 1 ]; then
    sed -i 's/pub fn main()/priv fn run()/;s/std.sys.Stdio }/std.sys.Stdio,std.tasks.Tasks }/;s/e.encode(/e.encode_parallel(/;s/e.encode24(/e.encode24_parallel(/;s/e.encode_float(/e.encode_float_parallel(/;s/d.decode_float(/d.decode_float_parallel(/' "$tmp/blood/main.blood"
    printf '\npub fn main()->u8 needs {std.sys.Stdio} fails {std.sys.IoError} {provide {std.tasks.PoolTasks} {run()?}}\n' >> "$tmp/blood/main.blood"
fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/packets"
"$tmp/multi" 28 < "$tmp/packets"
