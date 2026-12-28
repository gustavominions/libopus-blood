#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "opus_private.h"

static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

static uint64_t mix(uint64_t h, uint64_t x)
{
    return (h ^ x) * UINT64_C(1099511628211);
}

static unsigned put_size(uint8_t *data, unsigned n)
{
    if (n < 252) {
        data[0] = n;
        return 1;
    }
    data[0] = 252 + (n & 3);
    data[1] = (n - data[0]) / 4;
    return 2;
}

static void large_packets(void)
{
    static const unsigned counts[] = {1,2,3,6,12,24,48,49,63};
    static const unsigned pads[] = {0,1,253,254,255,256,508,509,1023,4063,4064,4065,4096,8127,8128,8129,16384,65535};
    static const unsigned lens[] = {0,1,251,252,253,254,255,256,1274,1275,1276};
    uint8_t data[160000] = {0};
    uint64_t hash = UINT64_C(14695981039346656037);
    unsigned accepted = 0;
    for (unsigned a = 0; a < sizeof(counts)/sizeof(*counts); a++)
    for (unsigned b = 0; b < sizeof(pads)/sizeof(*pads); b++)
    for (unsigned c = 0; c < sizeof(lens)/sizeof(*lens); c++)
    for (unsigned vbr = 0; vbr < 2; vbr++)
    for (unsigned self = 0; self < 2; self++) {
        unsigned count = counts[a], pad = pads[b], base = lens[c], pos = 2, total = 0;
        memset(data, 0, sizeof(data));
        data[0] = 0x83;
        data[1] = count | 64 | (vbr << 7);
        unsigned left = pad;
        while (left >= 255) {
            data[pos++] = 255;
            left -= 254;
        }
        data[pos++] = left;
        for (unsigned k = 0; k < count; k++) {
            unsigned n = vbr && (k & 1) ? base/2 : base;
            total += n;
            if ((vbr && k+1 < count) || (self && k+1 == count))
                pos += put_size(data+pos,n);
        }
        unsigned len = pos+total+pad;
        for (unsigned cut = 0; cut < 5; cut++) {
            unsigned used = cut < 3 ? len+cut-1 : cut == 3 ? pos+total+pad/2 : pos-1;
            opus_int16 sizes[48];
            int offset; const unsigned char *padding;
            opus_int32 consumed, p;
            int n = opus_packet_parse_impl(data, used, self, NULL, NULL, sizes, &offset, &consumed, &padding, &p);
            hash = mix(hash, n > 0 ? n : 0);
            if (n < 0) continue;
            accepted++;
            hash = mix(hash, offset);
            hash = mix(hash, consumed);
            hash = mix(hash, p);
            for (int k = 0; k < n; k++) hash = mix(hash,sizes[k]);
        }
    }
    printf("%llu %u\n", (unsigned long long)hash, accepted);
}

int main(void)
{
    uint8_t data[2048];
    uint32_t rng = 0x8d12e579;
    uint64_t hash = UINT64_C(14695981039346656037);
    unsigned accepted = 0;
    for (unsigned i = 0; i < 12000; i++) {
        unsigned len = i < 10000 ? next(&rng) % 80 : next(&rng) % 2048;
        for (unsigned j = 0; j < len; j++) data[j] = (uint8_t)next(&rng);
        for (int self = 0; self < 2; self++) {
            opus_int16 sizes[48];
            int offset; const unsigned char *padding;
            opus_int32 consumed, pad;
            int count = opus_packet_parse_impl(data, len, self, NULL, NULL, sizes, &offset, &consumed, &padding, &pad);
            hash = mix(hash, count > 0 ? count : 0);
            if (count < 0) continue;
            accepted++;
            hash = mix(hash, offset);
            hash = mix(hash, consumed);
            hash = mix(hash, pad);
            for (int k = 0; k < count; k++) hash = mix(hash, sizes[k]);
        }
    }
    printf("%llu %u\n", (unsigned long long)hash, accepted);
    large_packets();
}
