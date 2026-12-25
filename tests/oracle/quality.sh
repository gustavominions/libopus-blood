#!/bin/sh
set -eu

opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM

mkdir "$tmp/native"
git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
opus="$tmp/native"
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" CDEFINES="ENABLE_QEXT ENABLE_OPUS_CUSTOM_API CUSTOM_MODES" libopus.a
flags=
if [ "${RESTRICTED:-0}" = 1 ]; then flags=-DRESTRICTED; fi
cc -O2 $flags -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" \
    -I"$opus/silk" -I"$opus/src" "$test_dir/quality.c" "$opus/libopus.a" -lm -o "$tmp/multi"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/quality.blood.in" "$tmp/blood/main.blood"
if [ "${RESTRICTED:-0}" = 1 ]; then sed -i 's/ORACLE_RESTRICTED:bool=false/ORACLE_RESTRICTED:bool=true/' "$tmp/blood/main.blood"; fi
cd "$tmp/blood"
blood run --release opus.main > "$tmp/packets"
"$tmp/multi" < "$tmp/packets"
