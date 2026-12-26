#!/usr/bin/env python3
import re
from pathlib import Path


def i16(x):
    return ((x + 32768) & 65535) - 32768


def frac(a, b):
    return (16384 + i16(a) * i16(b)) >> 15


def cos(x):
    t = (4096 + x*x) >> 13
    return 1 + 32767 - t + frac(t, -7651 + frac(t, 8277 + frac(-626, t)))


def log2tan(s, c):
    ls, lc = s.bit_length(), c.bit_length()
    s <<= 15 - ls
    c <<= 15 - lc
    return ((ls - lc) << 11) + frac(s, frac(s, -2597) + 7932) - frac(c, frac(c, -2597) + 7932)


def emit(name, kind, values, width):
    lines = ["    " + ", ".join(map(str, values[i:i+width])) + ","
             for i in range(0, len(values), width)]
    return f"priv const {name}: [{kind}; {len(values)}] = [\n" + "\n".join(lines) + "\n]\n"


def main():
    root = Path(__file__).resolve().parents[1] / "src" / "codec"
    source = (root / "opus_celt_bands.blood").read_text()
    exp = re.search(r"priv const CELT_EXP2_TABLE8[^=]*=\s*\[(.*?)\]", source, re.S).group(1)
    table = [int(v) for v in exp.split(",") if v.strip()]
    steps = sorted({((table[q & 7] >> (14 - (q >> 3))) + 1)//2*2 for q in range(4, 65)})
    rows, values = [0] * 129, []
    for q in steps:
        rows[q//2] = len(values)
        for j in range(q+1):
            t = j*16384//q
            if j == 0:
                m, d, l = 32767, 0, 0
            elif j == q:
                m, d, l = 0, 32767, 0
            else:
                m, d = cos(t), cos(16384-t)
                l = log2tan(d, m)
            assert 0 <= m <= 65535 and 0 <= d <= 65535 and -32768 <= l <= 32767
            values.append(t | (m << 16) | (d << 32) | ((l & 65535) << 48))
    text = "namespace opus\n\n"
    text += emit("CELT_THETA_ROW", "u16", rows, 16) + "\n"
    text += emit("CELT_THETA_VALUE", "u64", values, 4)
    (root / "opus_celt_theta_table.blood").write_text(text)


if __name__ == "__main__":
    main()
