#!/bin/sh
set -eu

test_dir=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$test_dir/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT HUP INT TERM
cp "$root/package.blood" "$tmp/"
cp -R "$root/src" "$tmp/"
cp "$test_dir/celt_log2_exhaust.blood.in" "$tmp/main.blood"
cd "$tmp"
blood build opus.main --release -o "$tmp/check"
"$tmp/check" "${1:-82}" "${2:-192}"
