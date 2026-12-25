#!/usr/bin/env python3
import re
from pathlib import Path


def array(source, name):
    values = re.search(r"priv const " + name + r"[^=]*=\s*\[(.*?)\]", source, re.S).group(1)
    return [int(v) for v in values.split(",") if v.strip()]


def nearest(row, bits):
    lo, hi = 0, row[0]
    want = bits - 1
    for _ in range(6):
        mid = (lo + hi + 1) >> 1
        if row[mid] >= want:
            hi = mid
        else:
            lo = mid
    below = -1 if lo == 0 else row[lo]
    return lo if want - below <= row[hi] - want else hi


def emit(name, values):
    rows = ["    " + ",".join(map(str, values[i:i+32])) + ",\n"
            for i in range(0, len(values), 32)]
    return f"priv const {name}: [u8; {len(values)}] = [\n" + "".join(rows) + "]\n"


def main():
    root = Path(__file__).resolve().parents[1] / "src" / "codec"
    source = (root / "opus_tables.blood").read_text()
    offsets = sorted(set(array(source, "CELT_CACHE_INDEX50")) - {-1})
    cache = array(source, "CELT_CACHE_BITS50")
    mapping, pulses = [0] * len(cache), []
    for index, offset in enumerate(offsets):
        mapping[offset] = index
        row = cache[offset:offset+cache[offset]+1]
        pulses.extend(nearest(row, bits) for bits in range(257))
    text = "namespace opus\n\n"
    text += emit("CELT_PULSE_ROW", mapping) + "\n" + emit("CELT_PULSE_NEAREST", pulses)
    (root / "opus_celt_pulse_lookup.blood").write_text(text)


if __name__ == "__main__":
    main()
