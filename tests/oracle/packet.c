#include <stdint.h>
#include <stdio.h>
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
}
