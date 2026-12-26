#!/bin/sh
set -eu
opus=$(cd "${1:?pass the pinned opus checkout}" && pwd)
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
test "$(git -C "$opus" rev-parse HEAD)" = 02ba31e11009478dfde4a0604f2e56a8cefd7548
git -C "$opus" diff --quiet HEAD
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
for mode in float fixed16 fixed24; do
    defs='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES'
    flags='-DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES'
    fixed=
    if [ "$mode" != float ]; then
        fixed=FIXED_POINT=1; flags="$flags -DFIXED_POINT"
    fi
    if [ "$mode" = fixed24 ]; then
        defs="$defs ENABLE_RES24"; flags="$flags -DENABLE_RES24"
    fi
    for format in plain qext; do
        dir="$tmp/native"
        mkdir "$dir"
        git -C "$opus" archive HEAD | tar -x -C "$dir"
        qdefs="$defs"; qflags="$flags"
        if [ "$format" = qext ]; then
            qdefs="$qdefs ENABLE_QEXT"; qflags="$qflags -DENABLE_QEXT"
        fi
        make -s -C "$dir" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$qdefs" libopus.a
        cc -O2 $qflags -I"$dir/include" -I"$dir/celt" "$test_dir/custom_error_flag.c" "$dir/libopus.a" -lm -o "$tmp/oracle"
        "$tmp/oracle" > "$tmp/expected"
        rm -rf "$dir"
        case "$mode" in
            float) cp "$test_dir/custom_error_flag.blood.in" "$tmp/blood/main.blood";;
            fixed16) cp "$test_dir/custom_error_flag_fixed.blood.in" "$tmp/blood/main.blood";;
            fixed24) sed 's/RES24:bool=false/RES24:bool=true/' "$test_dir/custom_error_flag_fixed.blood.in" > "$tmp/blood/main.blood";;
        esac
        count=10240
        if [ "$format" = qext ]; then
            sed -i 's/QEXT:bool=false/QEXT:bool=true/' "$tmp/blood/main.blood"
            count=4096
        fi
        (cd "$tmp/blood" && blood run --release opus.main) > "$tmp/actual"
        diff -u "$tmp/expected" "$tmp/actual"
        test "$(wc -l < "$tmp/actual")" = "$count"
        echo "$mode $format: $count custom decode statuses, ranges and flags match native"
    done
done
