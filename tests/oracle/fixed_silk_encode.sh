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
make -s -C "$opus" -f Makefile.unix -j"${JOBS:-4}" FIXED_POINT=1 CDEFINES='ENABLE_OPUS_CUSTOM_API CUSTOM_MODES' libopus.a
cc -O2 -DFIXED_POINT -DDISABLE_FLOAT_API -DOPUS_BUILD -DUSE_ALLOCA -DENABLE_OPUS_CUSTOM_API -DCUSTOM_MODES -I"$opus/include" -I"$opus/celt" -I"$opus/silk" -I"$opus/silk/fixed" -I"$opus/src" "$test_dir/fixed_silk_encode.c" "$opus/libopus.a" -lm -o "$tmp/modes"
mkdir -p "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cp "$test_dir/fixed_silk_encode.blood.in" "$tmp/blood/main.blood"
cd "$tmp/blood"
blood run --release opus.main > "$tmp/values"
"$tmp/modes" < "$tmp/values"
if [ -n "${ARM64_CC:-}" ]; then
    BLOOD_CC="$ARM64_CC" blood build opus.main --release --target linux-arm64 -o "$tmp/arm"
    "${QEMU_AARCH64:-qemu-aarch64}" -L "${ARM64_SYSROOT:?set the arm64 runtime sysroot}" "$tmp/arm" > "$tmp/arm-values"
    cmp "$tmp/values" "$tmp/arm-values"
fi
if [ "${WASM:-0}" = 1 ]; then
    cat > "$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/wasm-values"
    cmp "$tmp/values" "$tmp/wasm-values"
fi
