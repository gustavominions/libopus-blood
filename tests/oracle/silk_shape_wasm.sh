#!/bin/sh
set -eu
test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp -R "$root/src" "$root/package.blood" "$tmp/"
cp "$test_dir/silk_shape_wasm.blood.in" "$tmp/main.blood"
cat >"$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({version:"preview1",args:["opus"],returnOnExit:true});
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module,wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
cd "$tmp"
blood build opus.main --release -o "$tmp/native"
"$tmp/native" > "$tmp/expected"
blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 100
cmp "$tmp/expected" "$tmp/actual"
if [ -n "${ARM64_CC:-}" ]; then
    BLOOD_CC="$ARM64_CC" blood build opus.main --release --target linux-arm64 -o "$tmp/arm"
    "${QEMU_AARCH64:-qemu-aarch64}" -L "${ARM64_SYSROOT:?set the arm64 runtime sysroot}" "$tmp/arm" > "$tmp/arm-values"
    cmp "$tmp/expected" "$tmp/arm-values"
fi
printf '100 warped silk encoder scenarios match\n'
