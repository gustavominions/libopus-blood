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
flags=
fixed=
defs=
if [ "${FIXED:-0}" = 1 ]; then flags=-DFIXED_POINT; fixed=FIXED_POINT=1; fi
if [ "${RES24:-0}" = 1 ]; then test "${FIXED:-0}" = 1; flags="$flags -DENABLE_RES24"; defs=ENABLE_RES24; fi
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
cc -O2 $flags -DOPUS_BUILD -DUSE_ALLOCA -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/src" "$test_dir/projection.c" "$opus/libopus.a" -lm -o "$tmp/ctl"
mkdir -p "$tmp/blood/tests"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
"$tmp/ctl" > "$tmp/blood/tests/upstream_projection_tests.blood"
cd "$tmp/blood"
blood test --release -k "native projection"
