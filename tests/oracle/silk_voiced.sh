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
    mkdir "$tmp/native"
    git -C "$opus" archive HEAD | tar -x -C "$tmp/native"
    fixed=
    flags='-DOPUS_BUILD -DUSE_ALLOCA'
    defs=
    if [ "$mode" != float ]; then fixed=FIXED_POINT=1; flags="$flags -DFIXED_POINT"; fi
    if [ "$mode" = fixed24 ]; then defs=ENABLE_RES24; flags="$flags -DENABLE_RES24"; fi
    make -s -C "$tmp/native" -f Makefile.unix -j"${JOBS:-4}" $fixed CDEFINES="$defs" libopus.a
    cc -O2 $flags -I"$tmp/native/include" -I"$tmp/native/src" -I"$tmp/native/celt" -I"$tmp/native/silk" "$test_dir/silk_voiced.c" "$tmp/native/libopus.a" -lm -o "$tmp/oracle"
    "$tmp/oracle" > "$tmp/blood/records.bin"
    cp "$test_dir/silk_voiced.blood.in" "$tmp/blood/main.blood"
    if [ "$mode" != float ]; then
        sed -i 's/OpusDecoder/OpusFixedDecoder/g;s/OpusScratch/OpusFixedScratch/g;s/d\.silk/d.state.silk/g;s/let d=OpusFixedDecoder.new(1)/let d=match OpusFixedDecoder.new(1) {.Some(v)=>v,_=>return 2}/' "$tmp/blood/main.blood"
    fi
    if [ "$mode" = fixed24 ]; then
        sed -i 's/OpusFixedDecoder.new_rate(/OpusFixedDecoder.new_res24(/' "$tmp/blood/main.blood"
    fi
    (cd "$tmp/blood" && blood run --release opus.main)
    if [ -n "${ARM64_CC:-}" ]; then
        (cd "$tmp/blood" && BLOOD_CC="$ARM64_CC" blood build opus.main --release --target linux-arm64 -o "$tmp/arm")
        (cd "$tmp/blood" && "${QEMU_AARCH64:-qemu-aarch64}" -L "${ARM64_SYSROOT:?set the arm64 runtime sysroot}" "$tmp/arm")
    fi
    if [ "${WASM:-0}" = 1 ]; then
        cap=$(($(wc -c < "$tmp/blood/records.bin")+1))
        sed -i "s/std.sys.Stdio,std.sys.Fs/std.sys.Stdio/;s@let records=std.sys.Fs.read(\"records.bin\")?@let input=std.sys.Stdio.read_all_bytes($cap)?\\n    let records=input.view_of()@" "$tmp/blood/main.blood"
        cat > "$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
        (cd "$tmp/blood" && blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm")
        node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" < "$tmp/blood/records.bin"
    fi
    echo "$mode: silk voiced oracle passed"
    rm -rf "$tmp/native"
done
