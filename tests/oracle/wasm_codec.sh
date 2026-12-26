#!/bin/sh
set -eu

test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
mkdir "$tmp/blood"
cp "$root/package.blood" "$tmp/blood/"
cp -R "$root/src" "$tmp/blood/"
cat >"$tmp/run.mjs" <<'JS'
import fs from "node:fs";
import { WASI } from "node:wasi";
const wasi = new WASI({ version: "preview1", args: ["codec"], returnOnExit: true });
const module = await WebAssembly.compile(fs.readFileSync(process.argv[2]));
const instance = await WebAssembly.instantiate(module, wasi.getImportObject());
process.exitCode = wasi.start(instance);
JS
native_build() {
    if [ -n "${ARM64_CC:-}" ]; then
        BLOOD_CC="$ARM64_CC" blood build opus.main --release --target linux-arm64 -o "$tmp/native"
    else
        blood build opus.main --release -o "$tmp/native"
    fi
}

native_run() {
    if [ -n "${ARM64_CC:-}" ]; then
        "${QEMU_AARCH64:-qemu-aarch64}" -L "${ARM64_SYSROOT:?set the arm64 runtime sysroot}" "$tmp/native"
    else
        "$tmp/native"
    fi
}

cd "$tmp/blood"
for mode in float fixed16 fixed24; do
    cp "$test_dir/wasm_codec.blood.in" main.blood
    if [ "$mode" != float ]; then
        sed -i 's/OpusEncoder.new(/OpusFixedEncoder.new(/g; s/OpusEncScratch.new()/OpusFixedEncScratch.new()/g; s/OpusDecoder.new_rate(/OpusFixedDecoder.new_rate(/g; s/OpusScratch.new()/OpusFixedScratch.new()/g' main.blood
    fi
    if [ "$mode" = fixed24 ]; then
        sed -i 's/OpusFixedEncoder.new(/OpusFixedEncoder.new_res24(/; s/OpusFixedDecoder.new_rate(/OpusFixedDecoder.new_res24(/; s/Vec<i16>/Vec<i32>/; s/0i16/0i32/g; s/\.to_i16()}/<<8|(seed\&255).to_i32()}/; s/v.to_i32().to_u32()/v.to_u32()/; s/e.encode(/e.encode24(/g; s/d.decode(/d.decode24(/g' main.blood
    fi
    native_build
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    native_run > "$tmp/expected"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 3
    printf '%s: native/wasm checksums match\n' "$mode"
done
cp "$test_dir/wasm_projection.blood.in" main.blood
native_build
blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
BLOOD_THREADS=4 native_run > "$tmp/expected"
node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 2
printf 'fixed projection: native/wasm checksums match\n'
cp "$test_dir/wasm_projection_encode.blood.in" main.blood
native_build
blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
BLOOD_THREADS=4 native_run > "$tmp/expected"
node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 2
printf 'float projection encoder: native/wasm checksums match\n'

sed 's/OpusProjectionEncoder.new_extended(/OpusFixedProjectionEncoder.new_extended_res24(/' "$test_dir/wasm_projection_encode.blood.in" > main.blood
native_build
blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
BLOOD_THREADS=4 native_run > "$tmp/expected"
node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 2
printf 'fixed projection encoder: native/wasm checksums match\n'
for mode in float fixed; do
    if [ "$mode" = float ]; then
        sed 's/OpusProjectionEncoder.new_extended(48000,ch,.LowDelay)/OpusMultiEncoder.new_surround(48000,ch,255,.LowDelay)/' "$test_dir/wasm_projection_encode.blood.in" > main.blood
    else
        sed 's/OpusProjectionEncoder.new_extended(48000,ch,.LowDelay)/OpusFixedMultiEncoder.new_surround_res24(48000,ch,255,.LowDelay)/' "$test_dir/wasm_projection_encode.blood.in" > main.blood
    fi
    native_build
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    BLOOD_THREADS=4 native_run > "$tmp/expected"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 2
    printf '%s multistream encoder: native/wasm checksums match\n' "$mode"
done

for mode in fixed16 fixed24; do
    cp "$test_dir/custom_fixed_float.blood.in" main.blood
    if [ "$mode" = fixed24 ]; then
        sed -i 's/RES24:bool=false/RES24:bool=true/' main.blood
    fi
    native_build
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    native_run > "$tmp/expected"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 200
    printf '%s custom float: native/wasm checksums match\n' "$mode"
done
for mode in projection multistream; do
    cp "$test_dir/wasm_qext_projection.blood.in" main.blood
    if [ "$mode" = multistream ]; then
        sed -i 's/OpusProjectionEncoder.new_extended_qext(48000,ch,.LowDelay)/OpusMultiEncoder.new_surround_qext(48000,ch,255,.LowDelay)/; s/OpusProjectionDecoder.new_extended_qext(48000,ch)/OpusMultiDecoder.new_surround_qext(48000,ch,255)/' main.blood
    fi
    native_build
    blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
    BLOOD_THREADS=4 native_run > "$tmp/expected"
    node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
    diff -u "$tmp/expected" "$tmp/actual"
    test "$(wc -l < "$tmp/actual")" = 2
    printf 'float qext %s: native/wasm checksums match\n' "$mode"
done
cp "$test_dir/qext96_fixed_mdct.blood.in" main.blood
native_build
blood build opus.main --release --target wasm32-wasip1 -o "$tmp/codec.wasm"
native_run > "$tmp/expected"
node --no-warnings "$tmp/run.mjs" "$tmp/codec.wasm" > "$tmp/actual"
diff -u "$tmp/expected" "$tmp/actual"
test "$(wc -l < "$tmp/actual")" = 64
printf 'qext96 fixed mdct: native/wasm checksums match\n'
